// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/projectiles/QcServerLingering.h"

#include "common/physics/QcPhysics.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcServerEffects.h"

#include <QSet>

#include <algorithm>
#include <cmath>

namespace {

// The key of `body` in the cloud `cloud`.
quint64 keyOf(quint32 cloud, quint32 body)
{
    return (static_cast<quint64>(cloud) << 32U) | body;
}

} // namespace

QcServerLingering::QcServerLingering(QcServerState &state)
    : m_state(state)
{
}

void QcServerLingering::leave(const QcProjectile &projectile, const QcProjectileDefinition &definition)
{
    if (!definition.leaves.isEmpty()) {
        m_left.append({.shooter = projectile.shooter,
                       .type = definition.leaves,
                       .position = projectile.motion.position,
                       .velocity = {},
                       .pickup = QcProjectilePickup::Never,
                       .transient = true});
    }
}

void QcServerLingering::tick()
{
    QcProjectileManager &projectiles = m_state.entities().projectiles();
    const QList<QcProjectileManager::Launch> left = std::exchange(m_left, {});
    for (const QcProjectileManager::Launch &cloud : left) {
        projectiles.launch(cloud, m_state.entities().newId());
    }
    const auto checkTicks = static_cast<quint64>(std::lround(QcLingerDefinition::checkSeconds / QcPhysics::tickDuration));
    if (m_state.clock().tick() % checkTicks != 0) {
        return;
    }

    QSet<quint32> clouds;
    for (QcProjectile &cloud : projectiles.editableAll()) {
        const QcProjectileDefinition *definition = m_state.content().projectile(cloud.type);
        if (!definition || !definition->linger || cloud.dormant) {
            continue;
        }
        clouds.insert(cloud.id);
        if (cloud.age >= definition->linger->waitSeconds) {
            apply(cloud, *definition->linger);
        }
    }
    // Only the clouds that are still there keep their bodies.
    QHash<quint64, quint64> times = next();
    setNext({});
    times.removeIf([&clouds](const auto &entry) { return !clouds.contains(static_cast<quint32>(entry.key() >> 32U)); });
    setNext(std::move(times));
}

void QcServerLingering::apply(QcProjectile &cloud, const QcLingerDefinition &linger)
{
    const quint32 spared = linger.sparesShooter ? cloud.shooter : 0;
    const bool byPlayer = std::ranges::any_of(m_state.clients(), [&cloud](const auto &client) { return client->id == cloud.shooter; });
    const quint32 giver = byPlayer ? cloud.shooter : 0;
    reachCreatures(cloud, linger, spared, giver);
    reachPlayers(cloud, linger, spared, giver);
}

void QcServerLingering::reachCreatures(QcProjectile &cloud, const QcLingerDefinition &linger, quint32 spared, quint32 giver)
{
    // Giving an effect may remove a creature from the list it was found in: give after the search.
    QList<std::pair<quint32, double>> creatures;
    for (const QcCreature &mob : m_state.entities().creatures().mobs()) {
        const std::optional<QcAabb> box = mob.dormant || mob.id == spared ? std::nullopt : m_state.entities().boxOf(mob);
        if (box && level(cloud.motion.position, linger, *box)) {
            creatures.append({mob.id, sideways(cloud.motion.position, mob.motion.position)});
        }
    }
    for (const auto &[id, distance] : std::as_const(creatures)) {
        if (reaches(cloud, linger, distance) && due(cloud.id, id, linger.reapplySeconds)) {
            for (const QcPotionEffect &effect : linger.effects) {
                QcServerEffects::giveCreature(m_state.content(), m_state.entities().creatures(), id, statusOf(linger, effect, giver));
            }
            cloud.shrunk -= linger.radiusOnUse;
        }
    }
}

void QcServerLingering::reachPlayers(QcProjectile &cloud, const QcLingerDefinition &linger, quint32 spared, quint32 giver)
{
    for (const auto &client : m_state.clients()) {
        const std::optional<QcAabb> box = client->hasBody() && client->id != spared ? m_state.entities().boxOf(*client) : std::nullopt;
        if (!box || !level(cloud.motion.position, linger, *box)) {
            continue;
        }
        if (reaches(cloud, linger, sideways(cloud.motion.position, client->motion.position)) && due(cloud.id, client->id, linger.reapplySeconds)) {
            for (const QcPotionEffect &effect : linger.effects) {
                QcServerEffects::givePlayer(m_state, *client, statusOf(linger, effect, giver));
            }
            cloud.shrunk -= linger.radiusOnUse;
        }
    }
}

bool QcServerLingering::reaches(const QcProjectile &cloud, const QcLingerDefinition &linger, double distance)
{
    // Each body reached shrinks the cloud (radiusOnUse): the ones after it need the smaller radius.
    return linger.lasts(cloud.age, cloud.shrunk) && distance <= linger.radiusAt(cloud.age, cloud.shrunk);
}

QcStatusEffect QcServerLingering::statusOf(const QcLingerDefinition &linger, const QcPotionEffect &effect, quint32 giver) const
{
    // An instant effect acts once at the cloud's strength; a lasting one for its time, at least
    // a tick.
    const QcEffectDefinition *kind = m_state.content().effect(effect.effect);
    const bool instant = kind && kind->instant;
    const int ticks = instant ? 1 : std::max(1, static_cast<int>(std::lround(effect.seconds / QcPhysics::tickDuration)));
    return {.name = effect.effect, .level = effect.level, .ticksLeft = ticks, .strength = instant ? linger.strength : 1.0, .giver = giver};
}

bool QcServerLingering::level(const QcVec3 &centre, const QcLingerDefinition &linger, const QcAabb &box)
{
    return box.max.y >= centre.y && box.min.y <= centre.y + linger.height;
}

double QcServerLingering::sideways(const QcVec3 &centre, const QcVec3 &feet)
{
    return std::hypot(feet.x - centre.x, feet.z - centre.z);
}

bool QcServerLingering::due(quint32 cloud, quint32 body, double reapplySeconds)
{
    const quint64 now = m_state.clock().tick();
    const quint64 key = keyOf(cloud, body);
    if (next().value(key, 0) > now) {
        return false;
    }
    // Taken out and put back, so the table is not shared and grows in place.
    QHash<quint64, quint64> times = next();
    setNext({});
    times.insert(key, now + static_cast<quint64>(std::lround(reapplySeconds / QcPhysics::tickDuration)));
    setNext(std::move(times));
    return true;
}
