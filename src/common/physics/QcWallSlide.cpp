// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/physics/QcWallSlide.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/geometry/QcBlockBox.h"
#include "common/physics/QcPhysics.h"

#include <cmath>

namespace {

// Room for rounding, as in the role model.
constexpr double epsilon = 1e-7;

// Whether the body with its feet at `feet` slides down the block in `cell` with `collision`.
bool slidesAt(QcBlockPos cell, const QList<QcAabb> &collision, const QcVec3 &feet, double width)
{
    if (collision.isEmpty()) {
        return false;
    }
    const QcAabb &box = collision.constFirst();
    // Below the top of the block, not standing on it.
    if (feet.y > cell.y + box.max.y - epsilon) {
        return false;
    }
    // Off the middle by more than half the block's box and half the body: beside it.
    const double reachX = (box.max.x - box.min.x) * 0.5 + width * 0.5;
    const double reachZ = (box.max.z - box.min.z) * 0.5 + width * 0.5;
    const double dx = std::abs(cell.x + (box.min.x + box.max.x) * 0.5 - feet.x);
    const double dz = std::abs(cell.z + (box.min.z + box.max.z) * 0.5 - feet.z);
    return dx + epsilon > reachX || dz + epsilon > reachZ;
}

// Whether the body with its feet at `feet` slides down the block of `world` in `cell`.
bool slidesDown(const QcBlockAccess &world, QcBlockPos cell, const QcVec3 &feet, double width)
{
    const std::optional<QcBlockId> block = world.blockAt(cell);
    const QcContentRegistry &content = world.content();
    return block && content.isValidBlock(*block) && content.block(*block).slidesDown
           && slidesAt(cell, content.state(*block).collision, feet, width);
}

// The first cell of the layer `y` of `cells` the body slides down, if any.
std::optional<QcBlockPos> wallInLayer(const QcBlockAccess &world, const QcBlockBox &cells, int y, const QcVec3 &feet, double width)
{
    for (int x = cells.low.x; x <= cells.high.x; ++x) {
        for (int z = cells.low.z; z <= cells.high.z; ++z) {
            if (slidesDown(world, {x, y, z}, feet, width)) {
                return QcBlockPos{x, y, z};
            }
        }
    }
    return std::nullopt;
}

} // namespace

namespace QcWallSlide {

std::optional<QcBlockPos> wallBeside(const QcBlockAccess &world, const QcVec3 &feet, double width, double height)
{
    const QcAabb body = QcPhysics::boxAt(feet, width, height);
    const QcBlockBox cells{QcPhysics::blockContaining(body.min + QcVec3{epsilon, epsilon, epsilon}),
                           QcPhysics::blockContaining(body.max - QcVec3{epsilon, epsilon, epsilon})};
    for (int y = cells.low.y; y <= cells.high.y; ++y) {
        if (const std::optional<QcBlockPos> wall = wallInLayer(world, cells, y, feet, width)) {
            return wall;
        }
    }
    return std::nullopt;
}

QcVec3 slid(const QcVec3 &velocity)
{
    if (velocity.y < fastBelow) {
        const double ratio = slideSpeed / velocity.y;
        return {velocity.x * ratio, slideSpeed, velocity.z * ratio};
    }
    return {velocity.x, slideSpeed, velocity.z};
}

} // namespace QcWallSlide
