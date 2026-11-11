// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The perched phases of QcDragonBrain, its crystals' heal and what its parts touch (decision
// E-1231).

#include "server/bosses/QcDragonBrain.h"

#include "common/content/mobs/QcMobHitbox.h"
#include "server/core/QcServerWorld.h"

#include <QRandomGenerator>
#include <QSet>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

// The box in which `part` (a box of the dragon) touches a living body, if it touches at all.
std::optional<QcAabb> touchBox(const QcMobHitbox &part, const QcAabb &box)
{
    if (part.touch == QcMobHitbox::Touch::Bite) {
        const QcVec3 grow{QcDragonBrain::biteReach, QcDragonBrain::biteReach, QcDragonBrain::biteReach};
        return QcAabb{box.min - grow, box.max + grow};
    }
    if (part.touch == QcMobHitbox::Touch::Buffet) {
        const QcVec3 grow{QcDragonBrain::buffetReach, QcDragonBrain::buffetHeight, QcDragonBrain::buffetReach};
        const QcVec3 down{0.0, -QcDragonBrain::buffetHeight, 0.0};
        return QcAabb{box.min - grow + down, box.max + grow + down};
    }
    return std::nullopt;
}

} // namespace

void QcDragonBrain::scan(QcCreature &mob, const Context &context)
{
    QcDragonState &state = *mob.dragon;
    const std::optional<QcMobManager::PlayerView> near = playerNear(context, mob.motion.position, scanRange, scanHeight);
    if (near) {
        if (state.phaseTicks > scanTicks) {
            state.foe = near->entityId;
            state.enter(QcDragonPhase::Roaring);
            return;
        }
        // It turns its head towards him (the role model's turn while it scans).
        const QcVec3 to = near->position - mob.motion.position;
        const double goal = qRadiansToDegrees(std::atan2(to.x, -to.z));
        const double turn = std::clamp(std::remainder(goal - static_cast<double>(mob.yaw), 360.0), -100.0, 100.0);
        const double f = std::hypot(to.x, to.z) + 1.0;
        state.yawSpeed = state.yawSpeed * 0.8 + turn * 0.7 / std::min(f, 40.0) / f;
        mob.yaw = static_cast<float>(std::remainder(static_cast<double>(mob.yaw) + state.yawSpeed, 360.0));
        return;
    }
    if (state.phaseTicks < scanGiveUpTicks) {
        return;
    }
    // Nobody near: it charges the nearest player further off, or takes off.
    const std::optional<QcMobManager::PlayerView> far = playerNear(context, mob.motion.position, chargeRange);
    if (far) {
        state.enter(QcDragonPhase::Charging);
        state.foe = far->entityId;
        state.target = far->position;
        return;
    }
    state.enter(QcDragonPhase::TakingOff);
}

void QcDragonBrain::roar(QcCreature &mob)
{
    QcDragonState &state = *mob.dragon;
    if (state.phaseTicks == 0) {
        state.roarDue = true;
    }
    if (state.phaseTicks >= roarTicks) {
        state.enter(QcDragonPhase::Breathing);
    }
}

void QcDragonBrain::breathe(QcCreature &mob, const QcMobDefinition &definition, const Context &context)
{
    QcDragonState &state = *mob.dragon;
    const QcDragonDefinition &dragon = *definition.dragon; // NOLINT(bugprone-unchecked-optional-access): think() checked it
    if (state.phaseTicks == 0) {
        ++state.flames;
    }
    if (state.phaseTicks == breathCloudTick && context.launches) {
        // On the ground a little ahead of its head (the role model's head + 5/2 of the way it
        // looks): the first block down from the head's middle, the cloud on top of it; with no
        // block below, at the head.
        const QcVec3 head = headOf(mob, definition);
        const QcVec3 ahead = QcDragonFlight::facing(mob.yaw) * breathAhead;
        const QcVec3 at{head.x + ahead.x, head.y, head.z + ahead.z};
        const int x = static_cast<int>(std::floor(at.x));
        const int z = static_cast<int>(std::floor(at.z));
        int y = static_cast<int>(std::floor(at.y));
        while (y >= 0 && context.world.blockAt({x, y, z}).value_or(qcAirBlockId) == qcAirBlockId) {
            --y;
        }
        const double ground = y >= 0 ? y + 1.0 : std::floor(at.y) + 1.0;
        context.launches->append({mob.id, dragon.breath, {at.x, ground, at.z}, {}, QcProjectilePickup::Never, 1.0, true});
    }
    if (state.phaseTicks >= breathTicks) {
        state.enter(state.flames >= dragon.flames ? QcDragonPhase::TakingOff : QcDragonPhase::Scanning);
    }
}

void QcDragonBrain::heal(QcCreature &mob, const QcMobDefinition &definition, const Context &context)
{
    QcDragonState &state = *mob.dragon;
    const auto &kinds = context.world.content().mobs();
    const auto healer = std::ranges::find(context.mobs, state.crystal, &QcCreature::id);
    if (state.crystal != 0 && (healer == context.mobs.end() || !kinds[healer->type].crystal)) {
        state.crystal = 0;
    }
    if (state.crystal != 0 && ++state.healTicks >= healTicks) {
        state.healTicks = 0;
        const double points = definition.dragon->crystalHeal * healTicks * QcPhysics::tickDuration; // NOLINT(bugprone-unchecked-optional-access): think() checked it
        mob.health = std::min(definition.maxHealth, mob.health + points);
    }
    if (m_random.bounded(crystalLookChance) != 0) {
        return;
    }

    // The nearest crystal within reach of its body (the role model's box grown by 32).
    const double reach = definition.dragon->crystalReach; // NOLINT(bugprone-unchecked-optional-access): think() checked it
    const QcAabb box = QcPhysics::boxAt(mob.motion.position, definition.width, definition.height);
    const QcAabb around{box.min - QcVec3{reach, reach, reach}, box.max + QcVec3{reach, reach, reach}};
    double best = std::numeric_limits<double>::max();
    state.crystal = 0;
    for (const QcCreature &other : context.mobs) {
        const QcVec3 &at = other.motion.position;
        const bool inside = at.x >= around.min.x && at.x <= around.max.x && at.y >= around.min.y && at.y <= around.max.y && at.z >= around.min.z
                            && at.z <= around.max.z;
        if (kinds[other.type].crystal && inside && (at - mob.motion.position).length() < best) {
            best = (at - mob.motion.position).length();
            state.crystal = other.id;
        }
    }
}

void QcDragonBrain::touch(const QcCreature &mob, const QcMobDefinition &definition, const Context &context) const
{
    const QcDragonDefinition &dragon = *definition.dragon; // NOLINT(bugprone-unchecked-optional-access): think() checked it
    const bool flying = !mob.dragon->perched();
    const QList<QcAabb> boxes = QcMobHitboxes::boxes(definition.hitboxes, mob.motion.position, mob.yaw);
    QSet<quint32> touched;
    for (qsizetype i = 0; i < boxes.size(); ++i) {
        const QcMobHitbox &part = definition.hitboxes[i];
        const std::optional<QcAabb> reach = touchBox(part, boxes[i]);
        if (!reach) {
            continue;
        }
        const bool bites = part.touch == QcMobHitbox::Touch::Bite;
        const double damage = bites ? dragon.headDamage : flying ? dragon.wingDamage : 0.0;
        for (const QcMobManager::PlayerView &player : *context.players) {
            const QcAabb body = QcPhysics::boxAt(player.position, QcPhysics::playerWidth, QcPhysics::playerHeight);
            if (!player.alive || !player.targetable || !reach->intersects(body) || touched.contains(player.entityId) || !context.hits) {
                continue;
            }
            touched.insert(player.entityId);
            const QcVec3 away = QcVec3{player.position.x - mob.motion.position.x, 0.0, player.position.z - mob.motion.position.z}.normalized();
            const QcVec3 push = bites ? QcVec3{} : away * dragon.wingPush + QcVec3{0.0, 4.0, 0.0};
            context.hits->append({player.entityId, damage, push, 1.0, mob.type, mob.id});
        }
        const auto &kinds = context.world.content().mobs();
        for (const QcCreature &other : context.mobs) {
            const QcMobDefinition &kind = kinds[other.type];
            if (other.id == mob.id || other.dormant || kind.crystal || kind.dragon || touched.contains(other.id) || damage <= 0.0 || !context.creatureHits
                || !reach->intersects(QcPhysics::boxAt(other.motion.position, kind.width, kind.height))) {
                continue;
            }
            touched.insert(other.id);
            context.creatureHits->append({mob.id, other.id, damage, mob.motion.position, 1.0});
        }
    }
}
