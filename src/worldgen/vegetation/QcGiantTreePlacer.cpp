// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/vegetation/QcGiantTreePlacer.h"

#include "common/core/QcIntMath.h"
#include "common/world/QcChunk.h"
#include "worldgen/terrain/QcTerrainGenerator.h"
#include "worldgen/vegetation/QcCherryCrown.h"
#include "worldgen/vegetation/QcTreeNests.h"
#include "worldgen/vegetation/QcTreeShape.h"
#include "worldgen/villages/QcVillagePlan.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

static_assert(QcGiantTreePlacer::maxReach < QcTerrainDefinitions::giantCell, "a giant reaches only into the neighbouring cells");
static_assert(QcGiantTreePlacer::maxWideReach >= QcCherryCrown::reach, "a wide tree reaches no further than its placer looks");
// Highest difference of the ground under the four trunk blocks.
constexpr int maxStep = 1;

} // namespace

QcGiantTreePlacer::QcGiantTreePlacer(const QcTerrainGenerator &generator, const QcTerrainDefinitions &definitions, quint64 seed, Kind kind)
    : m_generator(generator)
    , m_definitions(definitions)
    , m_kind(kind)
    , m_seed(qcMixSeed(seed, qcNameSalt(kind == Kind::Giant ? u"#giant trees"_s : u"#wide trees"_s)))
    , m_shapeSeed(seed)
{
}

int QcGiantTreePlacer::cell() const
{
    return m_kind == Kind::Giant ? QcTerrainDefinitions::giantCell : QcTerrainDefinitions::wideCell;
}

const QList<std::pair<int, double>> &QcGiantTreePlacer::treesOf(int biome) const
{
    Q_ASSERT_X(biome >= 0 && biome < m_definitions.biomes.size(), "QcGiantTreePlacer::treesOf", "biome index out of range");
    const QcTerrainDefinitions::Biome &definition = m_definitions.biomes[biome];
    return m_kind == Kind::Giant ? definition.giants : definition.wideTrees;
}

double QcGiantTreePlacer::maxChance() const
{
    return m_kind == Kind::Giant ? m_definitions.maxGiantChance : m_definitions.maxWideChance;
}

std::optional<int> QcGiantTreePlacer::chosen(int biome, double roll) const
{
    double sum = 0.0;
    for (const auto &[feature, chance] : treesOf(biome)) {
        sum += chance;
        if (roll < sum) {
            return feature;
        }
    }
    return std::nullopt;
}

std::optional<int> QcGiantTreePlacer::baseHeight(int x, int z, const QcTerrainDefinitions::Feature &feature) const
{
    int lowest = QcWorld::worldHeight;
    int highest = 0;
    const int columns = width() * width();
    for (int trunk = 0; trunk < columns; ++trunk) {
        const int dx = trunk % width();
        const int dz = trunk / width();
        const QcTerrainColumn column = m_generator.column(x + dx, z + dz);
        if (column.height - 1 <= m_generator.seaLevel()) {
            return std::nullopt;
        }

        const int top = m_generator.groundTop(x + dx, z + dz, column);
        const bool groundOk = feature.ground.isEmpty() || feature.ground.contains(m_generator.surfaceBlockAt(x + dx, z + dz));
        if (!groundOk || m_generator.isCave(x + dx, top, z + dz, column)) {
            return std::nullopt;
        }
        lowest = std::min(lowest, top);
        highest = std::max(highest, top);
    }
    return highest - lowest <= maxStep ? std::optional(lowest + 1) : std::nullopt;
}

std::optional<QcGiantTreePlacer::Giant> QcGiantTreePlacer::giantIn(int cellX, int cellZ) const
{
    const double roll = qcPositionRandom(m_seed, cellX, 0, cellZ);
    // Most cells have no giant: decided before the climate of the spot is computed.
    if (roll >= maxChance()) {
        return std::nullopt;
    }

    // The spot leaves room for the second trunk row of a giant inside the cell.
    const int spots = cell() - width() + 1;
    const int x = cellX * cell() + static_cast<int>(qcPositionRandom(m_seed, cellX, 1, cellZ) * spots);
    const int z = cellZ * cell() + static_cast<int>(qcPositionRandom(m_seed, cellX, 2, cellZ) * spots);
    const std::optional<int> feature = chosen(m_generator.column(x, z).biome, roll);
    if (!feature) {
        return std::nullopt;
    }

    const std::optional<int> y = baseHeight(x, z, m_definitions.features[*feature]);
    if (!y || *y + QcTreeShape::height(m_definitions.features[*feature].shape, 1.0) + 4 >= QcWorld::worldHeight) {
        return std::nullopt;
    }
    return Giant{{x, *y, z}, *feature};
}

QList<QcGiantTreePlacer::Giant> QcGiantTreePlacer::giantsNear(QcChunkPos pos) const
{
    QList<Giant> giants;
    if (maxChance() <= 0.0) {
        return giants;
    }

    // Cells whose trees (base within the cell, crown up to the reach beyond its trunk) may reach the chunk.
    const auto first = [this](int chunk) { return qcFloorDiv(chunk * QcWorld::chunkSize - reach() - 1, cell()); };
    const auto last = [this](int chunk) { return qcFloorDiv((chunk + 1) * QcWorld::chunkSize + reach() - 1, cell()); };
    for (int cellZ = first(pos.z); cellZ <= last(pos.z); ++cellZ) {
        for (int cellX = first(pos.x); cellX <= last(pos.x); ++cellX) {
            if (std::optional<Giant> giant = giantIn(cellX, cellZ)) {
                giants.append(*giant);
            }
        }
    }
    return giants;
}

bool QcGiantTreePlacer::blocked(Giant giant, const QcVillagePlan *village, const QList<QcXzRect> &structures) const
{
    const QcXzRect trunk{giant.base.x, giant.base.z, giant.base.x + width() - 1, giant.base.z + width() - 1};
    if (village && village->covers(giant.base.x, giant.base.z, reach() + 1)) {
        return true;
    }
    return std::ranges::any_of(structures, [&](QcXzRect footprint) { return footprint.intersects(trunk, reach()); });
}

void QcGiantTreePlacer::build(QcChunk &chunk, const QcVillagePlan *village) const
{
    const QList<Giant> giants = giantsNear(chunk.pos());
    if (giants.isEmpty()) {
        return;
    }

    // Every structure within the reach of any of these giants, so each chunk of a giant decides alike.
    const QList<QcXzRect> structures = m_generator.structureFootprintsNear(chunk.pos(), 2 * reach() + 1, false);
    for (const Giant &giant : giants) {
        if (blocked(giant, village, structures)) {
            continue;
        }
        const QcTerrainDefinitions::Feature &feature = m_definitions.features[giant.feature];
        const double random = qcPositionRandom(feature.seed, giant.base.x, 1, giant.base.z);
        QcTreeShape::buildInChunk(chunk, feature.shape, giant.base, random, m_shapeSeed);
        // Giants have no nest block; a wide tree may get its nest (the role model's cherry_bees_005).
        const double nests = m_definitions.biomes[m_generator.column(giant.base.x, giant.base.z).biome].beeNests;
        if (feature.shape.nest != qcAirBlockId && QcTreeNests::chosen(nests, feature.seed, giant.base)) {
            static_cast<void>(QcTreeNests::placeInChunk(chunk, feature.shape, giant.base, random, m_shapeSeed));
        }
    }
}
