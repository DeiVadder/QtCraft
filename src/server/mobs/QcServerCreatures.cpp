// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/mobs/QcServerCreatures.h"

#include "common/gameplay/QcEffectRules.h"
#include "common/physics/QcPhysics.h"
#include "server/animals/QcPetOwners.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcPlayerHealth.h"
#include "server/gameplay/QcServerCombat.h"
#include "server/gameplay/QcServerEffects.h"
#include "server/mobs/QcMobCramming.h"
#include "server/projectiles/QcProjectileFlight.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

// The items of the armour `client` wears.
QList<QcItemId> wornBy(const QcServerClient &client)
{
    QList<QcItemId> worn;
    for (const QcItemStack &stack : client.equipment.stacks) {
        if (!stack.isEmpty()) {
            worn.append(stack.item);
        }
    }
    return worn;
}

// The pieces of armour `client` wears.
int armourPieces(const QcServerClient &client)
{
    return static_cast<int>(std::ranges::count_if(client.equipment.stacks, [](const QcItemStack &stack) { return !stack.isEmpty(); }));
}

} // namespace

QcServerCreatures::QcServerCreatures(QcServerState &state, QcServerSounds &sounds, QcPlayerHealth &health, QcServerBlocks &blocks,
                                     QcServerExplosions &explosions)
    : m_state(state)
    , m_sounds(sounds)
    , m_health(health)
    , m_villagers(state, sounds, blocks)
    , m_traits(state, sounds, blocks)
    , m_infestation(state, blocks)
    , m_spawners(state)
    , m_guardians(state, m_spawners)
    , m_crumbling(state, sounds, blocks)
    , m_drinking(state, sounds)
    , m_families(state, sounds)
    , m_hydras(state, blocks, sounds, explosions)
    , m_dragons(state, sounds, explosions, blocks)
{
}

QList<QcMobManager::PlayerView> QcServerCreatures::playerViews() const
{
    // Only fresh foes count: a pet takes up what its owner fought in the last few seconds.
    const quint64 now = m_state.clock().tick();
    const auto fresh = [now](quint32 foe, quint64 tick) { return now - tick <= foeTicks ? foe : 0; };
    QList<QcMobManager::PlayerView> players;
    for (const auto &client : m_state.clients()) {
        if (client->state == QcServerClient::State::Playing) {
            const QcItemStack &held = client->inventory.slot(client->inventory.selectedHotbarSlot());
            const QcVec3 velocity = client->motion.velocity;
            players.append({.entityId = client->id,
                            .position = client->motion.position,
                            .alive = client->hasBody(),
                            .targetable = !client->rules().invulnerable,
                            .look = QcProjectileFlight::direction(client->yaw, client->pitch),
                            .name = client->name,
                            .identity = QcPetOwners::keyOf(*client),
                            .hurtBy = fresh(client->foes.hurtBy, client->foes.hurtTick),
                            .struck = fresh(client->foes.struck, client->foes.struckTick),
                            .held = held.isEmpty() ? qcNoItem : held.item,
                            .worn = wornBy(*client),
                            .effects = &client->effects,
                            .health = client->health,
                            .speed = std::hypot(velocity.x, velocity.z),
                            .hurtTick = client->foes.hurtTick,
                            .struckTick = client->foes.struckTick,
                            .seated = m_state.entities().minecarts().ridden(client->id) != nullptr
                                      || m_state.entities().boats().drivenBy(client->id) != nullptr
                                      || m_state.entities().creatures().riddenBy(client->id) != nullptr,
                            .sightShare = QcEffectRules::sightShare(m_state.content(), client->effects.all(), armourPieces(*client))});
        }
    }
    return players;
}

void QcServerCreatures::tick()
{
    const double dt = QcPhysics::tickDuration;
    const QList<QcMobManager::PlayerView> players = playerViews();
    m_state.entities().creatures().setGriefing(m_state.info().mobGriefing);
    const bool weather = m_state.current().definition().weather;
    m_state.entities().creatures().setWeather(weather ? m_state.info().weather.rain : 0.0, weather ? m_state.info().weather.thunder : 0.0);
    // Before the creatures move, which forgets who was hurt.
    m_infestation.tick();
    m_families.tick();
    m_dragons.burst();
    m_dragons.breakWalls();
    const QList<QcMobManager::PlayerHit> hits =
        m_state.entities().creatures().tick(m_state.world(), players, m_state.info().worldTime, dt, [this] { return m_state.entities().newId(); });
    m_villagers.apply();
    m_traits.apply();
    playAmbientSounds(dt);
    playWarnings();
    applyCreatureHits();
    applyCramming();
    applyPlayerHits(hits);
    m_spawners.tick();
    m_spawners.announceChanges();
    m_guardians.tick();
    m_crumbling.tick();
    m_drinking.tick();
    m_hydras.tick();
    m_dragons.tick();
}

void QcServerCreatures::applyPlayerHits(const QList<QcMobManager::PlayerHit> &hits)
{
    for (const QcMobManager::PlayerHit &hit : hits) {
        for (const auto &client : m_state.clients()) {
            if (client->id != hit.playerEntityId) {
                continue;
            }
            // The player's pets turn on the creature (decision E-480).
            if (hit.mob != 0) {
                client->foes.hurtBy = hit.mob;
                client->foes.hurtTick = m_state.clock().tick();
            }
            strike(*client, hit);
        }
    }
}

void QcServerCreatures::applyCreatureHits()
{
    const QList<QcMobManager::CreatureHit> hits = m_state.entities().creatures().takeCreatureHits();
    for (const QcMobManager::CreatureHit &hit : hits) {
        const QcCreature *attacker = m_state.entities().creatures().find(hit.attacker);
        const QcCreature *target = m_state.entities().creatures().find(hit.target);
        if (!attacker || !target) {
            continue;
        }
        const QString sound = m_state.content().mobs()[attacker->type].golem.attackSound;
        const QcVec3 at = target->motion.position + QcVec3{0.0, m_state.content().mobs()[target->type].height * 0.5, 0.0};
        if (QcServerCombat::hurtCreature(m_state, m_sounds, {.creature = hit.target, .damage = blowOf(hit.attacker, hit.damage), .from = hit.from, .knockback = hit.knockback, .lift = hit.lift}) && !sound.isEmpty()) {
            m_sounds.play(sound, at);
        }
    }
}

double QcServerCreatures::blowOf(quint32 creature, double damage) const
{
    const QcCreature *attacker = m_state.entities().creatures().find(creature);
    if (!attacker || !attacker->effects) {
        return damage;
    }
    return std::max(0.0, damage + QcEffectRules::attackBonus(m_state.content(), attacker->effects->all()));
}

void QcServerCreatures::strike(QcServerClient &client, const QcMobManager::PlayerHit &hit)
{
    const QcHurtWindow::Take take = m_health.damage(client, blowOf(hit.mob, hit.damage), hit.knockback, QcPlayerHealth::DamageKind::Blow, hit.mob);
    // A golem's blow throws higher than the usual push lifts.
    if (take == QcHurtWindow::Take::Fresh && hit.lift != 1.0 && hit.knockback.length() > 0.0) {
        client.motion.velocity.y = QcMobManager::knockbackLift * hit.lift;
        client.stateDirty = true;
    }
    // A ram pushes harder or softer than a blow.
    if (take == QcHurtWindow::Take::Fresh && hit.push != 1.0) {
        client.motion.velocity.x *= hit.push;
        client.motion.velocity.z *= hit.push;
        client.stateDirty = true;
    }

    // Thorns answer a blow that counts (decision E-1472).
    if (take != QcHurtWindow::Take::Ignored) {
        m_health.answerWithThorns(client, hit.mob);
    }

    // The effects of the blow (a cave spider's poison) only when the blow counts.
    if (take == QcHurtWindow::Take::Ignored || client.dead || !hit.mobType || !m_state.content().mobs().contains(*hit.mobType)) {
        return;
    }
    for (const QcStatusEffect &effect : m_state.content().mobs()[*hit.mobType].blowEffects) {
        QcServerEffects::givePlayer(m_state, client, effect);
    }
}

void QcServerCreatures::playAmbientSounds(double dt)
{
    for (const QcCreature &mob : m_state.entities().creatures().mobs()) {
        const QcMobDefinition &definition = m_state.content().mobs()[mob.type];
        if (!mob.dormant && !definition.ambientSound.isEmpty() && m_state.soundRandom().generateDouble() < dt / ambientSeconds) {
            m_sounds.play(definition.ambientSound, mob.motion.position + QcVec3{0.0, definition.height * 0.8, 0.0});
        }
    }
}

void QcServerCreatures::playLid(QcCreature &mob)
{
    if (!mob.shell || mob.shell->lid == 0) {
        return;
    }
    const int lid = std::exchange(mob.shell->lid, 0);
    const QcMobDefinition &definition = m_state.content().mobs()[mob.type];
    if (definition.shell) {
        const QString &sound = lid > 0 ? definition.shell->openSound : definition.shell->closeSound;
        if (!sound.isEmpty()) {
            m_sounds.play(sound, mob.motion.position + QcVec3{0.0, definition.height * 0.5, 0.0});
        }
    }
}

void QcServerCreatures::playRam(QcCreature &mob)
{
    if (!mob.ram || mob.ram->events == 0) {
        return;
    }
    const quint8 events = std::exchange(mob.ram->events, 0);
    const QcMobDefinition &definition = m_state.content().mobs()[mob.type];
    const QcVec3 head = mob.motion.position + QcVec3{0.0, definition.height * 0.7, 0.0};
    const auto play = [&](quint8 event, const QString &sound) {
        if ((events & event) != 0 && !sound.isEmpty()) {
            m_sounds.play(sound, head);
        }
    };
    if (definition.ram) {
        play(QcRamState::prepared, definition.ram->prepareSound);
        play(QcRamState::hit, definition.ram->impactSound);
        play(QcRamState::hornBroke, definition.ram->hornSound);
    }
    if (definition.leap) {
        play(QcRamState::leapt, definition.leap->sound);
    }

    // A horn that broke off falls as an item at the head.
    const std::optional<QcItemId> horn = definition.ram ? m_state.content().itemId(definition.ram->horn) : std::nullopt;
    if ((events & QcRamState::hornBroke) != 0 && horn) {
        m_state.entities().items().spawnScattered({*horn, 1, 0}, head, m_state.entities().newId());
    }
}

void QcServerCreatures::playWarnings()
{
    for (QcCreature &mob : m_state.entities().creatures().editableMobs()) {
        playLid(mob);
        playRam(mob);
        if (!mob.drifter || !mob.drifter->warns) {
            continue;
        }
        mob.drifter->warns = false;
        const QcMobDefinition &definition = m_state.content().mobs()[mob.type];
        if (!definition.archer.warnSound.isEmpty()) {
            m_sounds.play(definition.archer.warnSound, mob.motion.position + QcVec3{0.0, definition.height * 0.5, 0.0});
        }
    }
}

void QcServerCreatures::announceTeleports()
{
    m_traits.announceTeleports();
}

void QcServerCreatures::applyCramming()
{
    const QList<QcMobCramming::Hurt> hurt =
        QcMobCramming::apply(m_state.entities().creatures(), m_state.info().maxEntityCramming, m_state.clock().tick());
    int sounds = 0;
    for (const QcMobCramming::Hurt &one : hurt) {
        const QcMobDefinition &definition = m_state.content().mobs()[one.type];
        const QcVec3 centre = one.position + QcVec3{0.0, definition.height * 0.5, 0.0};
        if (sounds++ < crammingSoundsPerTick) {
            m_sounds.play(one.drops ? definition.deathSound : definition.hurtSound, centre);
        }
        if (one.drops) {
            m_state.entities().noteDeath(one.id);
            QcServerCombat::dropLoot(m_state, *one.drops, centre);
        }
    }
}
