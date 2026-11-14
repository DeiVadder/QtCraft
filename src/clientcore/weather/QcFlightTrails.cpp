// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/weather/QcFlightTrails.h"

#include "clientcore/session/QcClientEntity.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/physics/QcEntityMotion.h"
#include "common/physics/QcPhysics.h"

#include <utility>

namespace {

// Where the rocket of the player moving as `player` is: behind the middle of the body.
QcVec3 rocketAt(const QcEntityMotion &player)
{
    const QcVec3 middle = player.position + QcVec3{0.0, 0.9, 0.0};
    const double speed = player.velocity.length();
    return speed > 0.01 ? middle - player.velocity * (QcFlightTrails::rocketBehind / speed) : middle;
}

} // namespace

QList<QcFlightTrails::Trail> QcFlightTrails::trailsOf(const QHash<quint32, QcClientEntity> &entities, const QcContentRegistry &content,
                                                      const QcEntityMotion &player)
{
    QList<Trail> trails;
    for (const QcClientEntity &entity : entities) {
        if (!entity.isProjectile() || !content.isValidItem(entity.item.item)) {
            continue;
        }
        if (const std::optional<QcParticleChance> &trail = content.item(entity.item.item).trail) {
            trails.append({trail->kind, entity.previousPosition, entity.position, trail->chance});
        }
    }
    if (player.gliding && player.boostTicks > 0) {
        const QcVec3 at = rocketAt(player);
        trails.append({QcParticleKind::FireworkSpark, at - player.velocity * QcPhysics::tickDuration, at, rocketSparksPerTick});
    }
    return trails;
}

std::optional<QcVec3> QcFlightTrails::burstOf(const QcEntityMotion &player)
{
    if (std::exchange(m_boost, player.boostTicks) > 0 && player.boostTicks == 0) {
        return rocketAt(player);
    }
    return std::nullopt;
}
