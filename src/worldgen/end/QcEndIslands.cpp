// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndIslands.h"

#include "common/core/QcWorldConstants.h"

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// How far the coast reaches out or in from the main radius, in blocks.
constexpr double coastSwing = 6.0;
// How much higher the top of the main island stands in its middle than at its coast.
constexpr double domeHeight = 9.0;
// How much the top rises and falls over the island.
constexpr double surfaceSwing = 2.5;
// The thickness of the rock in the middle of the island and at its coast.
constexpr double middleDepth = 52.0;
constexpr double coastDepth = 3.0;
// How much the underside hangs down or pulls up between neighbouring columns.
constexpr double undersideSwing = 7.0;

} // namespace

QcEndIslands::QcEndIslands(quint64 seed)
    : m_coast(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_coast"_s)))
    , m_surface(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_surface"_s)))
    , m_underside(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_underside"_s)))
{
}

std::optional<QcEndColumn> QcEndIslands::columnAt(int x, int z) const
{
    return mainIslandAt(x, z);
}

std::optional<QcEndColumn> QcEndIslands::mainIslandAt(int x, int z) const
{
    // Far from the middle there is nothing to compute.
    constexpr double reach = outerRadius;
    const double distance = std::hypot(static_cast<double>(x), static_cast<double>(z));
    if (distance >= reach) {
        return std::nullopt;
    }
    const double radius = std::min(mainRadius + coastSwing * m_coast.fractal2(x / 40.0, z / 40.0, 2), static_cast<double>(outerRadius));
    if (distance >= radius) {
        return std::nullopt;
    }

    // A flat dome on top, a cone of rock below that thins out towards the coast.
    const double share = distance / radius;
    const double top = coastTop + domeHeight * (1.0 - share * share) + surfaceSwing * m_surface.fractal2(x / 28.0, z / 28.0, 3);
    const double depth = coastDepth + middleDepth * std::pow(1.0 - share, 0.8) + undersideSwing * m_underside.fractal2(x / 10.0, z / 10.0, 2);
    const int topY = std::clamp(static_cast<int>(std::lround(top)), 2, QcWorld::worldHeight - 1);
    const int bottomY = std::clamp(topY - std::max(1, static_cast<int>(std::lround(depth))), 1, topY - 1);
    return QcEndColumn{bottomY, topY};
}

void QcEndIslands::fill(QcChunk &chunk, QcBlockId rock) const
{
    const int baseX = chunk.pos().x * QcWorld::chunkSize;
    const int baseZ = chunk.pos().z * QcWorld::chunkSize;
    for (int x = 0; x < QcWorld::chunkSize; ++x) {
        for (int z = 0; z < QcWorld::chunkSize; ++z) {
            const std::optional<QcEndColumn> column = columnAt(baseX + x, baseZ + z);
            if (!column) {
                continue;
            }
            for (int y = column->bottom; y < column->top; ++y) {
                chunk.setBlock(x, y, z, rock);
            }
        }
    }
}
