// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/animals/QcGoatLeap.h"

#include "common/content/mobs/QcRamDefinition.h"
#include "common/physics/QcBodyFit.h"

#include <QRandomGenerator>

#include <algorithm>
#include <cmath>

namespace QcGoatLeap {

bool standsAt(const QcBlockAccess &world, const QcVec3 &feet, QcPhysics::BodySize size)
{
    if (QcBodyFit::overlapsBlocks(world, feet, size, QcBodyFit::Unloaded::Blocked)) {
        return false;
    }
    // A thin slab just under the feet must meet a block that carries the body.
    const double half = size.width * 0.5;
    const QcAabb below{.min = {feet.x - half, feet.y - 0.1, feet.z - half}, .max = {feet.x + half, feet.y, feet.z + half}};
    return QcBodyFit::overlapsBlocks(world, below, QcBodyFit::Unloaded::Clear);
}

QcVec3 arcVelocity(const QcVec3 &from, const QcVec3 &to)
{
    const double apex = std::max(from.y, to.y) + apexAbove;
    const double up = std::sqrt(2.0 * QcPhysics::gravity * (apex - from.y));
    const double down = std::sqrt(2.0 * QcPhysics::gravity * (apex - to.y));
    const double seconds = (up + down) / QcPhysics::gravity;
    const QcVec3 across{to.x - from.x, 0.0, to.z - from.z};
    return {across.x / seconds, up, across.z / seconds};
}

bool arcClear(const QcBlockAccess &world, const QcVec3 &from, const QcVec3 &velocity, const QcVec3 &to, QcPhysics::BodySize size)
{
    const double across = std::hypot(to.x - from.x, to.z - from.z);
    const double speed = std::hypot(velocity.x, velocity.z);
    if (speed <= 0.0) {
        return false;
    }

    // The samples start a step after the take-off and end above the landing place.
    const double seconds = across / speed;
    for (int sample = 1; sample < arcSamples; ++sample) {
        const double t = seconds * sample / arcSamples;
        const QcVec3 at = from + QcVec3{velocity.x * t, velocity.y * t - 0.5 * QcPhysics::gravity * t * t, velocity.z * t};
        if (QcBodyFit::overlapsBlocks(world, at, size, QcBodyFit::Unloaded::Blocked)) {
            return false;
        }
    }
    return true;
}

std::optional<QcVec3> find(const QcBlockAccess &world, const QcVec3 &feet, QcPhysics::BodySize size, const QcLeapDefinition &leap,
                           QRandomGenerator &random)
{
    const int floorX = static_cast<int>(std::floor(feet.x));
    const int floorY = static_cast<int>(std::floor(feet.y + 0.01));
    const int floorZ = static_cast<int>(std::floor(feet.z));
    for (int attempt = 0; attempt < tries; ++attempt) {
        const int dx = random.bounded(-leap.width, leap.width + 1);
        const int dz = random.bounded(-leap.width, leap.width + 1);
        const int dy = random.bounded(-leap.height, leap.height + 1);
        // The role model leaps at least a few blocks; a hop on the spot is no leap.
        if (std::abs(dx) + std::abs(dz) < 2) {
            continue;
        }

        const QcVec3 to{floorX + dx + 0.5, static_cast<double>(floorY + dy), floorZ + dz + 0.5};
        if (!standsAt(world, to, size)) {
            continue;
        }
        const QcVec3 velocity = arcVelocity(feet, to);
        if (arcClear(world, feet, velocity, to, size)) {
            return velocity;
        }
    }
    return std::nullopt;
}

} // namespace QcGoatLeap
