// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/projectiles/QcServerLingering.h"

#include "common/physics/QcPhysics.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcServerEffects.h"

#include <QSet>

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
    for (const QcProjectile &cloud : projectiles.all()) {
        const QcProjectileDefinition *definition = m_state.content().projectile(cloud.type);
        if (!definition || !definition->linger || cloud.dormant) {
            continue;
        }
        clouds.insert(cloud.id);
        if (cloud.age >= definition->linger->waitSeconds) {
            apply(cloud, *definition->linger, definition->linger->radiusAt(cloud.age));
        }
    }
    // Only the clouds that are still there keep their bodies.
    m_next.removeIf([&clouds](const auto &entry) { return !clouds.contains(static_cast<quint32>(entry.key() >> 32U)); });
}

void QcServerLingering::apply(const QcProjectile &cloud, const QcLingerDefinition &linger, double radius)
{
    const QcStatusEffect effect{.name = linger.effect, .level = linger.level, .ticksLeft = 1, .strength = linger.strength};
    const QcVec3 &centre = cloud.motion.position;
    QList<quint32> creatures;
    for (const QcCreature &mob : m_state.entities().creatures().mobs()) {
        const std::optional<QcAabb> box = mob.dormant ? std::nullopt : m_state.entities().boxOf(mob);
        if (mob.id != cloud.shooter && box && inside(centre, radius, linger.height, *box, mob.motion.position)) {
            creatures.append(mob.id);
        }
    }
    for (const quint32 id : creatures) {
        if (due(cloud.id, id, linger.reapplySeconds)) {
            QcServerEffects::giveCreature(m_state.content(), m_state.entities().creatures(), id, effect);
        }
    }
    for (const auto &client : m_state.clients()) {
        const std::optional<QcAabb> box = client->hasBody() ? m_state.entities().boxOf(*client) : std::nullopt;
        if (client->id != cloud.shooter && box && inside(centre, radius, linger.height, *box, client->motion.position)
            && due(cloud.id, client->id, linger.reapplySeconds)) {
            QcServerEffects::givePlayer(m_state, *client, effect);
        }
    }
}

bool QcServerLingering::inside(const QcVec3 &centre, double radius, double height, const QcAabb &box, const QcVec3 &feet)
{
    const bool level = box.max.y >= centre.y && box.min.y <= centre.y + height;
    return level && std::hypot(feet.x - centre.x, feet.z - centre.z) <= radius;
}

bool QcServerLingering::due(quint32 cloud, quint32 body, double reapplySeconds)
{
    const quint64 now = m_state.clock().tick();
    const quint64 key = keyOf(cloud, body);
    if (m_next.value(key, 0) > now) {
        return false;
    }
    m_next.insert(key, now + static_cast<quint64>(std::lround(reapplySeconds / QcPhysics::tickDuration)));
    return true;
}
