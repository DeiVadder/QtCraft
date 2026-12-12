// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndOuterIslands.h"

#include "common/core/QcIntMath.h"
#include "common/core/QcWorldConstants.h"

using namespace Qt::StringLiterals;

namespace {

// The densities above which a chunk is highlands, from which it is midlands and below which it
// is small islands. \qcshared
constexpr double highlandsAbove = 0.25;
constexpr double midlandsFrom = -0.0625;
constexpr double smallIslandsBelow = -0.21875;

} // namespace

QcEndOuterIslands::QcEndOuterIslands(quint64 seed)
    : m_islands(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_outer_islands"_s)))
    , m_density(seed)
{
}

std::shared_ptr<const QcEndIslandField> QcEndOuterIslands::regionField(QcChunkPos pos) const
{
    const QcChunkPos region{qcFloorDiv(pos.x, regionChunks), qcFloorDiv(pos.z, regionChunks)};
    if (std::shared_ptr<const QcEndIslandField> kept = m_regions.find(region)) {
        return kept;
    }
    // The region's columns and those of the chunks beside it.
    constexpr int side = regionChunks * QcWorld::chunkSize;
    constexpr int beside = QcWorld::chunkSize;
    const QcXzRect blocks{region.x * side - beside, region.z * side - beside, (region.x + 1) * side - 1 + beside,
                          (region.z + 1) * side - 1 + beside};
    return m_regions.insert(region, std::make_shared<const QcEndIslandField>(fieldFor(blocks)));
}

std::optional<QcEndColumn> QcEndOuterIslands::columnAt(const QcEndIslandField &field, int x, int z) const
{
    return rockFor(field, {x, z, x, z}).columnAt(x, z).topRun();
}

bool QcEndOuterIslands::withinTheRing(QcChunkPos pos)
{
    const qint64 ring = QcEndIslandField::emptyCells;
    return qint64{pos.x} * pos.x + qint64{pos.z} * pos.z <= ring * ring;
}

QcEndBiome QcEndOuterIslands::biomeOf(const QcEndIslandField &field, QcChunkPos pos)
{
    if (withinTheRing(pos)) {
        return QcEndBiome::Main;
    }
    // The island value at the middle of the chunk, in the role model's points of 8 blocks.
    const double density = QcEndDensity::islandDensity(field.heightAt(2 * pos.x + 1, 2 * pos.z + 1));
    if (density > highlandsAbove) {
        return QcEndBiome::Highlands;
    }
    if (density >= midlandsFrom) {
        return QcEndBiome::Midlands;
    }
    return density < smallIslandsBelow ? QcEndBiome::SmallIslands : QcEndBiome::Barrens;
}
