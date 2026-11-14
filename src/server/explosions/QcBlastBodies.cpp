// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/explosions/QcBlastBodies.h"

#include "common/content/mobs/QcMobHitbox.h"
#include "common/gameplay/QcArmourEnchanting.h"
#include "server/core/QcServerState.h"
#include "server/explosions/QcBlastField.h"
#include "server/explosions/QcExplosionRays.h"
#include "server/gameplay/QcPlayerHealth.h"
#include "server/gameplay/QcServerCombat.h"

#include <QList>

#include <algorithm>

namespace {

// The middle of a box: distances and pushes are taken from there.
QcVec3 middleOf(const QcAabb &box)
{
    return (box.min + box.max) * 0.5;
}

// The impact of a blast of `power` at `centre` on a body and the part it strikes: the part with
// the strongest impact of a creature with a hitbox of parts (decision E-1230), else its box.
struct PartImpact
{
    double strength = 0.0;
    qsizetype part = -1;
};

PartImpact strongest(QcBlastField &field, const QcVec3 &centre, double power, const QList<QcAabb> &boxes)
{
    PartImpact best;
    for (qsizetype i = 0; i < boxes.size(); ++i) {
        const double distance = (middleOf(boxes[i]) - centre).length();
        const double strength = QcBlastBodies::impact(distance, power, QcExplosionRays::exposure(field, centre, boxes[i]));
        if (strength > best.strength) {
            best = {strength, i};
        }
    }
    return best;
}

} // namespace

QcBlastBodies::QcBlastBodies(QcServerState &state, QcServerSounds &sounds, QcPlayerHealth &health)
    : m_state(state)
    , m_sounds(sounds)
    , m_health(health)
{
}

double QcBlastBodies::impact(double distance, double power, double exposure)
{
    const double reach = QcExplosionRays::reachFactor * power;
    if (reach <= 0.0 || distance >= reach) {
        return 0.0;
    }
    return (1.0 - distance / reach) * std::clamp(exposure, 0.0, 1.0);
}

double QcBlastBodies::damageOf(double impact, double power)
{
    return (impact * impact + impact) / 2.0 * 7.0 * QcExplosionRays::reachFactor * power + 1.0;
}

QcBlastBodies::Hits QcBlastBodies::hurt(QcBlastField &field, const QcVec3 &centre, double power, std::optional<QcCreatureKindId> spares)
{
    Hits hits;
    hits.players = hurtPlayers(field, centre, power);
    hits.creatures = hurtCreatures(field, centre, power, spares);
    return hits;
}

int QcBlastBodies::hurtPlayers(QcBlastField &field, const QcVec3 &centre, double power)
{
    int hit = 0;
    for (const auto &client : m_state.clients()) {
        // Without a body (dead, a spectator, in the credits) nothing hurts or knocks him.
        if (!client->hasBody() || client->rules().invulnerable) {
            continue;
        }
        const std::optional<QcAabb> box = m_state.entities().boxOf(*client);
        if (!box) {
            continue;
        }

        const QcVec3 away = middleOf(*box) - centre;
        const double distance = away.length();
        if (distance >= QcExplosionRays::reachFactor * power) {
            continue;
        }
        const double strength = impact(distance, power, QcExplosionRays::exposure(field, centre, *box));
        if (strength <= 0.0) {
            continue;
        }

        ++hit;
        // Blast protection takes part of the push off (decision E-1472).
        const double pushed = QcArmourEnchanting::blastPushShare(m_state.content(), client->equipment);
        m_health.damage(*client, damageOf(strength, power), pushed > 0.0 ? away : QcVec3{}, QcPlayerHealth::DamageKind::Blast);
        if (client->hasBody()) {
            QcPlayerHealth::knock(*client, away, strength * blastKnockback * pushed);
        }
        m_health.sendHealth(*client);
    }
    return hit;
}

int QcBlastBodies::hurtCreatures(QcBlastField &field, const QcVec3 &centre, double power, std::optional<QcCreatureKindId> spares)
{
    // Hurting may remove a creature, so the blows are worked out first.
    QList<QcServerCombat::Blow> blows;
    for (const QcCreature &mob : m_state.entities().creatures().mobs()) {
        const QcMobDefinition &definition = m_state.content().mobs()[mob.type];
        // A creature of parts reaches as far as its widest part from its feet.
        const double size = definition.hitboxes.isEmpty() ? 0.0 : std::max(definition.width, definition.height);
        if (mob.dormant || mob.type == spares || (mob.motion.position - centre).length() >= QcExplosionRays::reachFactor * power + 2.0 + size) {
            continue;
        }
        const std::optional<QcAabb> box = m_state.entities().boxOf(mob);
        if (!box) {
            continue;
        }
        const QList<QcAabb> parts = definition.hitboxes.isEmpty() ? QList<QcAabb>{*box} : QcMobHitboxes::boxes(definition.hitboxes, mob.motion.position, mob.yaw);
        const PartImpact hit = strongest(field, centre, power, parts);
        if (hit.strength <= 0.0) {
            continue;
        }
        const qsizetype part = definition.hitboxes.isEmpty() ? -1 : hit.part;
        blows.append({.creature = mob.id,
                      .damage = damageOf(hit.strength, power),
                      .from = centre,
                      .knockback = hit.strength * blastKnockback,
                      .part = part,
                      .blast = true});
    }

    for (const QcServerCombat::Blow &blow : std::as_const(blows)) {
        QcServerCombat::hurtCreature(m_state, m_sounds, blow);
    }
    return static_cast<int>(blows.size());
}
