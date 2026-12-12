// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndIslands.h"

#include "common/core/QcWorldConstants.h"

#include <QVarLengthArray>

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

// The chunks of the small-island biome among `pos` and the chunks beside it: those whose small
// islands may reach into `pos`, as they reach less than a chunk from their middle column.
QVarLengthArray<QcChunkPos, 9> smallIslandChunksNear(const QcEndIslandField &field, QcChunkPos pos)
{
    static_assert(QcEndSmallIslands::reach < QcWorld::chunkSize);
    QVarLengthArray<QcChunkPos, 9> chunks;
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            const QcChunkPos beside{pos.x + dx, pos.z + dz};
            if (QcEndOuterIslands::biomeOf(field, beside) == QcEndBiome::SmallIslands) {
                chunks.append(beside);
            }
        }
    }
    return chunks;
}

// Writes the rock of columns into one chunk.
class RockWriter
{
public:
    RockWriter(QcChunk &chunk, QcBlockId rock)
        : m_chunk(chunk)
        , m_rock(rock)
        , m_columns(QcXzRect::ofChunk(chunk.pos()))
    {
    }

    // Fills the column `x`, `z` of the world with rock from the bottom of `column` up to below its
    // top; nothing without one.
    void write(int x, int z, std::optional<QcEndColumn> column) const
    {
        if (!column) {
            return;
        }
        for (int y = column->bottom; y < column->top; ++y) {
            m_chunk.setBlock(x - columns().minX, y, z - columns().minZ, m_rock);
        }
    }

    // Fills the blocks of `column`, the column `x`, `z` of the world, whose density is above zero.
    void write(int x, int z, const QcEndRockColumn &column) const
    {
        if (column.isEmpty()) {
            return;
        }
        for (int y = QcEndDensity::lowestY; y < QcEndDensity::highestY; ++y) {
            if (column.solidAt(y)) {
                m_chunk.setBlock(x - columns().minX, y, z - columns().minZ, m_rock);
            }
        }
    }

private:
    // The columns of the chunk in the world.
    [[nodiscard]] QcXzRect columns() const { return m_columns; }

    QcChunk &m_chunk;
    QcBlockId m_rock;
    QcXzRect m_columns;
};

} // namespace

QcEndIslands::QcEndIslands(quint64 seed)
    : m_coast(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_coast"_s)))
    , m_surface(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_surface"_s)))
    , m_underside(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_underside"_s)))
    , m_outer(seed)
    , m_small(seed)
{
}

QcEndIslandField QcEndIslands::fieldFor(QcXzRect blocks) const
{
    constexpr int beside = QcWorld::chunkSize;
    return outer().fieldFor({blocks.minX - beside, blocks.minZ - beside, blocks.maxX + beside, blocks.maxZ + beside});
}

std::optional<QcEndColumn> QcEndIslands::columnAt(int x, int z) const
{
    if (const std::optional<QcEndColumn> main = mainIslandAt(x, z)) {
        return main;
    }
    return columnAt(*outer().regionField(QcBlockPos{x, 0, z}.chunk()), x, z);
}

std::optional<QcEndColumn> QcEndIslands::columnAt(const QcEndIslandField &field, int x, int z) const
{
    std::optional<QcEndColumn> highest = groundAt(field, x, z);
    const QcChunkPos chunk = QcBlockPos{x, 0, z}.chunk();
    for (const QcChunkPos beside : smallIslandChunksNear(field, chunk)) {
        const QList<QcEndSmallIsland> islands = m_small.inChunk(beside);
        for (const QcEndSmallIsland &island : islands) {
            const std::optional<QcEndColumn> column = island.columnAt(x, z);
            if (column && (!highest || column->top > highest->top)) {
                highest = column;
            }
        }
    }
    return highest;
}

QcEndBiome QcEndIslands::biomeAt(int x, int z) const
{
    const QcChunkPos chunk = QcBlockPos{x, 0, z}.chunk();
    // The ring first: its chunks need no islands.
    if (QcEndOuterIslands::withinTheRing(chunk)) {
        return QcEndBiome::Main;
    }
    return QcEndOuterIslands::biomeOf(*outer().regionField(chunk), chunk);
}

QcEndBiome QcEndIslands::biomeAt(const QcEndIslandField &field, int x, int z)
{
    return QcEndOuterIslands::biomeOf(field, QcBlockPos{x, 0, z}.chunk());
}

QList<QcEndSmallIsland> QcEndIslands::smallIslandsNear(const QcEndIslandField &field, QcChunkPos pos) const
{
    QList<QcEndSmallIsland> nearby;
    for (const QcChunkPos beside : smallIslandChunksNear(field, pos)) {
        nearby.append(m_small.inChunk(beside));
    }
    return nearby;
}

std::optional<QcEndColumn> QcEndIslands::groundAt(const QcEndIslandField &field, int x, int z) const
{
    if (const std::optional<QcEndColumn> main = mainIslandAt(x, z)) {
        return main;
    }
    return outer().columnAt(field, x, z);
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
    const QcXzRect columns = QcXzRect::ofChunk(chunk.pos());
    const std::shared_ptr<const QcEndIslandField> field = outer().regionField(chunk.pos());
    // The chunk lies between 3 × 3 corner columns of the density: worked out once, not per column.
    const QcEndRockGrid outerRock = outer().rockFor(*field, columns);
    const QList<QcEndSmallIsland> floatingIslands = smallIslandsNear(*field, chunk.pos());
    const RockWriter writer(chunk, rock);
    for (int x = columns.minX; x <= columns.maxX; ++x) {
        for (int z = columns.minZ; z <= columns.maxZ; ++z) {
            writer.write(x, z, mainIslandAt(x, z));
            writer.write(x, z, outerRock.columnAt(x, z));
            for (const QcEndSmallIsland &island : floatingIslands) {
                writer.write(x, z, island.columnAt(x, z));
            }
        }
    }
}
