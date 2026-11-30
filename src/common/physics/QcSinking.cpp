// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/physics/QcSinking.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/physics/QcPhysics.h"

#include <cmath>

namespace {

// A box resting on a face does not reach into the cell beyond it.
constexpr double inset = 1e-3;

// The sinking of the block of `world` at `pos`, none where bodies do not sink.
std::optional<QcSinkingDefinition> sinkingAt(const QcBlockAccess &world, QcBlockPos pos)
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    const QcContentRegistry &content = world.content();
    if (!block || !content.isValidBlock(*block) || !content.block(*block).sinking.sinks()) {
        return std::nullopt;
    }
    return content.block(*block).sinking;
}

// The slower of the sinkings `a` and `b`.
std::optional<QcSinkingDefinition> slower(const std::optional<QcSinkingDefinition> &a, const std::optional<QcSinkingDefinition> &b)
{
    if (!a || !b) {
        return a ? a : b;
    }
    return b->speed < a->speed ? b : a;
}

} // namespace

namespace QcSinking {

std::optional<QcSinkingDefinition> inside(const QcBlockAccess &world, const QcAabb &box)
{
    const QcBlockPos low = QcPhysics::blockContaining(box.min + QcVec3{inset, inset, inset});
    const QcBlockPos high = QcPhysics::blockContaining(box.max - QcVec3{inset, inset, inset});
    std::optional<QcSinkingDefinition> found;
    for (int x = low.x; x <= high.x; ++x) {
        for (int y = low.y; y <= high.y; ++y) {
            for (int z = low.z; z <= high.z; ++z) {
                found = slower(found, sinkingAt(world, {x, y, z}));
            }
        }
    }
    return found;
}

bool sinksAt(const QcBlockAccess &world, const QcVec3 &point)
{
    return sinkingAt(world, QcPhysics::blockContaining(point)).has_value();
}

double verticalSpeed(const QcSinkingDefinition &sinking, double velocityY, bool climbs)
{
    if (climbs && sinking.climbSpeed > 0.0) {
        return sinking.climbSpeed;
    }
    return std::max(velocityY, -sinking.sinkSpeed);
}

} // namespace QcSinking
