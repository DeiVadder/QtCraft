// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/caves/QcAzaleaRoots.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/world/QcChunk.h"
#include "worldgen/terrain/QcAzaleaCrown.h"
#include "worldgen/terrain/QcNoise.h"
#include "worldgen/terrain/QcTerrainColumnGrid.h"
#include "worldgen/terrain/QcTerrainGenerator.h"
#include "worldgen/villages/QcVillagePlan.h"

#include <algorithm>
#include <cmath>

namespace {

// The salts of the random values of a site.
enum class Salt : int { Count = 1, SpotX, SpotZ, SpotY, Shape, Root, HangX, HangY, HangZ };
// Returns \a seed with \a salt mixed in.
[[nodiscard]] constexpr quint64 salted(quint64 seed, Salt salt)
{
    return seed + static_cast<quint64>(salt);
}
// The reach of a tree or its roots beyond its column.
constexpr int reach = std::max(QcAzaleaCrown::reach, QcAzaleaRoots::hangingRadius);
// The chance that a block of the root column spreads its rooted dirt into a neighbour.
constexpr double rootSpread = 0.3;

} // namespace

QcAzaleaRoots::QcAzaleaRoots(const QcTerrainGenerator &generator, const QcContentRegistry &content, const QcTerrainDefinitions &definitions,
                             const QcCaveBiomes &biomes, quint64 seed)
    : m_generator(generator)
    , m_definitions(definitions)
    , m_biomes(biomes)
    , m_seed(qcMixSeed(seed, 0xA2A1))
{
    const QList<QcBiomeDefinition> &biomeDefinitions = content.worldgen().biomes();
    const QList<QcFeatureDefinition> &features = content.worldgen().features();
    for (qsizetype i = 0; i < biomeDefinitions.size(); ++i) {
        const QcCaveTrees &trees = biomeDefinitions[i].cave.trees;
        const auto feature = std::ranges::find(features, trees.feature, &QcFeatureDefinition::name);
        if (!biomeDefinitions[i].cave.cave || trees.perChunk <= 0.0 || feature == features.end()) {
            continue;
        }
        Trees resolved;
        resolved.perChunk = trees.perChunk;
        resolved.feature = static_cast<int>(feature - features.begin());
        resolved.root = content.blockId(trees.root).value_or(qcAirBlockId);
        resolved.hanging = content.blockId(trees.hanging).value_or(qcAirBlockId);
        m_trees.insert(static_cast<int>(i), resolved);
        m_mostPerChunk = std::max(m_mostPerChunk, trees.perChunk);
    }
}

QcTerrainColumn QcAzaleaRoots::columnAt(int x, int z, const QcTerrainColumnGrid &columns) const
{
    return columns.contains(x, z) ? columns.at(x, z) : m_generator.column(x, z);
}

std::optional<QcAzaleaRoots::Site> QcAzaleaRoots::siteAt(QcBlockPos start, const QcTerrainColumn &column) const
{
    // The role model's environment scan: from an open cell up to the ceiling, which must lie in a
    // cave biome with trees.
    if (!m_generator.isCave(start.x, start.y, start.z, column)) {
        return std::nullopt;
    }
    QcBlockPos ceiling = start;
    for (int step = 0; step < scanRange && m_generator.isCave(ceiling.x, ceiling.y + 1, ceiling.z, column); ++step) {
        ceiling = ceiling.offset(0, 1, 0);
    }
    const int biome = m_biomes.at(column, ceiling.y);
    if (m_generator.isCave(ceiling.x, ceiling.y + 1, ceiling.z, column) || !m_trees.contains(biome)) {
        return std::nullopt;
    }

    // The root column through the rock up to dry land; another cave on the way ends the site.
    const int surface = column.height - 1;
    if (surface <= m_generator.seaLevel() || surface - ceiling.y > maxColumn || surface >= QcWorld::worldHeight - 12) {
        return std::nullopt;
    }
    for (int y = ceiling.y + 1; y <= surface; ++y) {
        if (m_generator.isCave(ceiling.x, y, ceiling.z, column)) {
            return std::nullopt;
        }
    }
    return Site{ceiling, {ceiling.x, surface + 1, ceiling.z}, biome};
}

QList<QcAzaleaRoots::Site> QcAzaleaRoots::sitesNear(QcChunkPos pos, const QcTerrainColumnGrid &columns) const
{
    QList<Site> sites;
    if (m_trees.isEmpty() || !m_biomes.any()) {
        return sites;
    }
    // The columns whose trees or roots may reach into the chunk.
    const QcXzRect area = QcXzRect::ofChunk(pos).grown(reach);
    for (int cz = pos.z - 1; cz <= pos.z + 1; ++cz) {
        for (int cx = pos.x - 1; cx <= pos.x + 1; ++cx) {
            sites.append(sitesInChunk({cx, cz}, area, columns));
        }
    }
    return sites;
}

QList<QcAzaleaRoots::Site> QcAzaleaRoots::sitesInChunk(QcChunkPos chunk, QcXzRect area, const QcTerrainColumnGrid &columns) const
{
    // The role model's one or two tries per chunk: the whole part of perChunk, the rest by chance.
    const double whole = std::floor(m_mostPerChunk);
    const double count = whole + (qcPositionRandom(salted(m_seed, Salt::Count), chunk.x, 0, chunk.z) < m_mostPerChunk - whole ? 1 : 0);
    QList<Site> sites;
    for (int i = 0; i < static_cast<int>(count); ++i) {
        const int x = chunk.x * QcWorld::chunkSize + static_cast<int>(qcPositionRandom(salted(m_seed, Salt::SpotX), chunk.x, i, chunk.z) * QcWorld::chunkSize);
        const int z = chunk.z * QcWorld::chunkSize + static_cast<int>(qcPositionRandom(salted(m_seed, Salt::SpotZ), chunk.x, i, chunk.z) * QcWorld::chunkSize);
        if (!area.contains(x, z)) {
            continue;
        }
        if (const std::optional<Site> site = siteOfTry(x, z, i, columns)) {
            sites.append(*site);
        }
    }
    return sites;
}

std::optional<QcAzaleaRoots::Site> QcAzaleaRoots::siteOfTry(int x, int z, int attempt, const QcTerrainColumnGrid &columns) const
{
    // A random height in the band of the cave biomes of the column.
    const QcTerrainColumn column = columnAt(x, z, columns);
    const QcCaveBiomes::Band band = m_biomes.band(column);
    if (band.top < band.bottom) {
        return std::nullopt;
    }
    const int y = band.bottom + static_cast<int>(qcPositionRandom(salted(m_seed, Salt::SpotY), x, attempt, z) * (band.top - band.bottom + 1));
    return siteAt({x, y, z}, column);
}

void QcAzaleaRoots::buildRoots(QcChunk &chunk, const Site &site, const Trees &trees) const
{
    const int lx = site.base.x - chunk.pos().x * QcWorld::chunkSize;
    const int lz = site.base.z - chunk.pos().z * QcWorld::chunkSize;
    const auto inside = [](int x, int z) { return x >= 0 && x < QcWorld::chunkSize && z >= 0 && z < QcWorld::chunkSize; };
    for (int y = site.ceiling.y + 1; y < site.base.y; ++y) {
        if (inside(lx, lz)) {
            chunk.setBlock(lx, y, lz, trees.root);
        }
        // Now and then the roots spread into the rock beside the column.
        const double spread = qcPositionRandom(salted(m_seed, Salt::Root), site.base.x, y, site.base.z);
        if (spread >= rootSpread) {
            continue;
        }
        const int dx = static_cast<int>(spread / rootSpread * 3.0) - 1;
        const int dz = static_cast<int>(qcPositionRandom(salted(m_seed, Salt::Root) + 1, site.base.x, y, site.base.z) * 3.0) - 1;
        const QcBlockId beside = inside(lx + dx, lz + dz) ? chunk.block(lx + dx, y, lz + dz) : qcAirBlockId;
        if (beside != qcAirBlockId && m_definitions.naturalGround.contains(beside)) {
            chunk.setBlock(lx + dx, y, lz + dz, trees.root);
        }
    }
}

void QcAzaleaRoots::hangRoots(QcChunk &chunk, const Site &site, const Trees &trees) const
{
    // The role model's hanging roots: offsets of nextInt(3) - nextInt(3) sideways and
    // nextInt(2) - nextInt(2) up and down around the site, under a solid block.
    const auto offset = [this, &site](Salt salt, int attempt, int bound) {
        const double a = qcPositionRandom(salted(m_seed, salt), site.ceiling.x, attempt, site.ceiling.z);
        const double b = qcPositionRandom(salted(m_seed, salt) + 16, site.ceiling.x, attempt, site.ceiling.z);
        return static_cast<int>(a * bound) - static_cast<int>(b * bound);
    };
    for (int attempt = 0; attempt < hangingAttempts && trees.hanging != qcAirBlockId; ++attempt) {
        const QcBlockPos at = site.ceiling.offset(offset(Salt::HangX, attempt, hangingRadius), offset(Salt::HangY, attempt, hangingSpan), offset(Salt::HangZ, attempt, hangingRadius));
        const int lx = at.x - chunk.pos().x * QcWorld::chunkSize;
        const int lz = at.z - chunk.pos().z * QcWorld::chunkSize;
        if (lx < 0 || lx >= QcWorld::chunkSize || lz < 0 || lz >= QcWorld::chunkSize || at.y < 1 || at.y >= QcWorld::worldHeight - 1) {
            continue;
        }
        const QcBlockId above = chunk.block(lx, at.y + 1, lz);
        if (chunk.block(lx, at.y, lz) == qcAirBlockId && above != qcAirBlockId && m_definitions.naturalGround.contains(above)) {
            chunk.setBlock(lx, at.y, lz, trees.hanging);
        }
    }
}

void QcAzaleaRoots::build(QcChunk &chunk, const QcTerrainColumnGrid &columns, const QcVillagePlan *village) const
{
    const QList<Site> sites = sitesNear(chunk.pos(), columns);
    if (sites.isEmpty()) {
        return;
    }

    // Every structure within the reach of these trees, so each chunk of a tree decides alike.
    const QList<QcXzRect> structures = m_generator.structureFootprintsNear(chunk.pos(), 2 * reach + 1, false);
    for (const Site &site : sites) {
        const QcXzRect trunk{site.base.x, site.base.z, site.base.x, site.base.z};
        const bool blocked = (village && village->covers(site.base.x, site.base.z, reach))
                             || std::ranges::any_of(structures, [&](QcXzRect footprint) { return footprint.intersects(trunk, reach); });
        if (blocked) {
            continue;
        }
        const Trees &trees = m_trees[site.biome];
        buildRoots(chunk, site, trees);
        hangRoots(chunk, site, trees);
        const QcTerrainDefinitions::Feature &feature = m_definitions.features[trees.feature];
        const double random = qcPositionRandom(salted(m_seed, Salt::Shape), site.base.x, 1, site.base.z);
        QcTreeShape::buildInChunk(chunk, feature.shape, site.base, random, m_seed);
    }
}
