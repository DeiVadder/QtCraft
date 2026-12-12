// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bosses/QcServerDragons.h"

#include "server/bosses/QcDragonBrain.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/explosions/QcServerExplosions.h"
#include "server/gameplay/QcServerCombat.h"

#include <algorithm>

namespace {

// The index of the weak part of `definition`'s hitboxes; -1 for none.
qsizetype weakPart(const QcMobDefinition &definition)
{
    const auto weak = std::ranges::find_if(definition.hitboxes, &QcMobHitbox::weak);
    return weak == definition.hitboxes.end() ? -1 : std::distance(definition.hitboxes.begin(), weak);
}

} // namespace

QcServerDragons::QcServerDragons(QcServerState &state, QcServerSounds &sounds, QcServerExplosions &explosions, QcServerBlocks &blocks)
    : m_state(state)
    , m_sounds(sounds)
    , m_explosions(explosions)
    , m_fight(state, sounds, blocks)
    , m_revival(state, blocks, explosions, m_fight)
{
}

void QcServerDragons::tick()
{
    for (QcCreature &mob : m_state.entities().creatures().editableMobs()) {
        if (mob.dragon && std::exchange(mob.dragon->roarDue, false)) {
            const QcMobDefinition &definition = m_state.content().mobs()[mob.type];
            m_sounds.play(definition.dragon->roarSound, mob.motion.position); // NOLINT(bugprone-unchecked-optional-access): only creatures of Ai::Dragon carry its state, their kinds its data
        }
    }
    m_fight.tick();
    m_revival.tick();
}

void QcServerDragons::burst()
{
    // A burst may kill a crystal near it, which comes in the same tick (it hurts the dragon it
    // healed, but bursts no more: an explosion destroyed it). Each crystal dies once, so the chain
    // ends after at most as many rounds as there were crystals.
    QcMobManager &creatures = m_state.entities().creatures();
    const auto &kinds = m_state.content().mobs();
    const qsizetype rounds = std::ranges::count_if(creatures.mobs(), [&](const QcCreature &mob) { return kinds[mob.type].crystal.has_value(); }) + 1;
    for (qsizetype round = 0; round < rounds; ++round) {
        const QList<QcMobManager::Burst> bursts = creatures.takeBursts();
        if (bursts.isEmpty()) {
            return;
        }
        for (const QcMobManager::Burst &next : bursts) {
            burst(next.crystal, next.position, next.power, next.attacker, next.byBlast);
        }
    }
}

void QcServerDragons::burst(quint32 crystal, const QcVec3 &position, double power, quint32 attacker, bool byBlast)
{
    QList<quint32> healed;
    for (const QcCreature &mob : m_state.entities().creatures().mobs()) {
        if (mob.dragon && mob.dragon->crystal == crystal) {
            healed.append(mob.id);
        }
    }
    for (const quint32 id : healed) {
        QcCreature *dragon = m_state.entities().creatures().find(id);
        if (!dragon) {
            continue;
        }
        const QcMobDefinition &definition = m_state.content().mobs()[dragon->type];
        dragon->dragon->crystal = 0;
        if (attacker != 0 && dragon->dragon->phase == QcDragonPhase::Circling) {
            dragon->dragon->strafe(attacker);
        }
        QcServerCombat::hurtCreature(m_state, m_sounds,
                                     {.creature = id,
                                      .damage = definition.dragon->crystalHurt, // NOLINT(bugprone-unchecked-optional-access): only creatures of Ai::Dragon carry its state
                                      .from = position,
                                      .attacker = attacker,
                                      .knockback = 0.0,
                                      .part = weakPart(definition),
                                      .blast = true});
    }
    if (!byBlast && power > 0.0) {
        m_explosions.explode({.centre = position, .power = power, .breaksBlocks = m_explosions.breaksBlocks(), .fire = false});
    }
}
