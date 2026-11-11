// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/projectiles/QcSeekFlight.h"

#include "common/physics/QcPhysics.h"

#include <cmath>

namespace QcSeekFlight {

QcVec3 aimFor(const QcVec3 &start, const QcVec3 &place, const QcSeekDefinition &seek)
{
    const double dx = place.x - start.x;
    const double dz = place.z - start.z;
    const double distance = std::hypot(dx, dz);
    if (distance <= seek.reach) {
        return place;
    }
    return {start.x + dx / distance * seek.reach, start.y + seek.rise, start.z + dz / distance * seek.reach};
}

QcEntityMotion step(const QcEntityMotion &motion, const QcVec3 &target, double dt)
{
    // The role model's units: blocks per tick; a tick of another length scales the move only.
    const double ticks = dt / QcPhysics::tickDuration;
    const QcVec3 perTick = motion.velocity * QcPhysics::tickDuration;
    QcEntityMotion next = motion;
    next.position = motion.position + perTick * ticks;

    const double speed = std::hypot(perTick.x, perTick.z);
    const double dx = target.x - next.position.x;
    const double dz = target.z - next.position.z;
    const double distance = std::hypot(dx, dz);
    const double angle = std::atan2(dz, dx);
    double horizontal = speed + horizontalPull * (distance - speed);
    double vertical = perTick.y;
    if (distance < near) {
        horizontal *= slowing;
        vertical *= slowing;
    }
    const double towards = next.position.y < target.y ? climb : -climb;
    vertical += (towards - vertical) * verticalPull;

    const QcVec3 velocity{std::cos(angle) * horizontal, vertical, std::sin(angle) * horizontal};
    next.velocity = velocity * QcPhysics::tickRate;
    return next;
}

} // namespace QcSeekFlight
