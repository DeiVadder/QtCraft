// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/terrain/QcTerrainGenerator.h"

#include "worldgen/caves/QcAzaleaRoots.h"
#include "worldgen/caves/QcCaveBiomes.h"
#include "worldgen/caves/QcCaveDecorator.h"
#include "worldgen/caves/QcDripstoneCaves.h"
#include "worldgen/dungeons/QcDungeonGenerator.h"
#include "worldgen/mineshafts/QcMineshaftGenerator.h"
#include "worldgen/strongholds/QcStrongholdGenerator.h"
#include "worldgen/surface/QcSurfaceStructures.h"
#include "worldgen/terrain/QcClimateBiomes.h"
#include "worldgen/terrain/QcOreVeins.h"
#include "worldgen/terrain/QcTerrainColumnGrid.h"
#include "worldgen/terrain/QcTerrainMath.h"
#include "worldgen/terrain/QcTreeNests.h"
#include "worldgen/terrain/QcTreeShape.h"
#include "worldgen/towers/QcCoastalTowerGenerator.h"
#include "worldgen/villages/QcVillageGenerator.h"

#include <algorithm>
#include <array>
#include <cmath>

using QcTerrainMath::smoothstep;

namespace {

// Horizontal scales of the noise fields in blocks.
constexpr double continentScale = 900.0;
constexpr double detailScale = 160.0;
constexpr double hillScale = 48.0;
constexpr double ridgeScale = 240.0;
// Biome borders and coasts are bent by up to this many blocks.
constexpr double warpScale = 420.0;
constexpr double warpAmplitude = 140.0;
// Terraces form only in patches of about this size.
constexpr double terraceScale = 380.0;
// Ocean floor lies this far below sea level (before detail noise).
constexpr double oceanDepth = 12.0;
constexpr int featureMargin = QcTerrainColumnGrid::featureMargin;
// The runner-up biome's share of the heaviest's weight from which a column may lie close enough to
// a border for its ground to come from the other biome (decision E-858).
constexpr double nearBorderWeight = 0.05;

// Terraces: flat steps of `step` blocks with a cliff at the end of each.
double terraced(double height, int step)
{
    const double level = height / step;
    const double floor = std::floor(level);
    return (floor + smoothstep(0.97, 1.0, level - floor)) * step;
}

// The value that chooses the kind of a scattered vegetation plant at a column (decision E-814): the
// same over areas of about patchSize / 2 blocks with frayed borders, per column without a patch size.
double kindRandom(const QcTerrainDefinitions::Feature &feature, int x, int z)
{
    if (feature.patchSize < 4) {
        return qcPositionRandom(feature.seed, x, 2, z);
    }

    // Areas of one kind: cells of half the patch size, their borders bent by the patch noise.
    const int size = feature.patchSize / 2;
    const double warpX = feature.patches.noise2(x / 9.0 + 31.7, z / 9.0) * size * 0.5;
    const double warpZ = feature.patches.noise2(x / 9.0, z / 9.0 + 57.3) * size * 0.5;
    const int areaX = static_cast<int>(std::floor((x + warpX) / size));
    const int areaZ = static_cast<int>(std::floor((z + warpZ) / size));
    return qcPositionRandom(feature.seed, areaX, 2, areaZ);
}

} // namespace

QcTerrainGenerator::QcTerrainGenerator(std::shared_ptr<const QcContentRegistry> content, qint64 seed)
    : m_content(std::move(content))
    , m_seed(static_cast<quint64>(seed))
    , m_definitions(*m_content, static_cast<quint64>(seed))
    , m_caves(static_cast<quint64>(seed), m_content->worldgen().terrainSettings(), m_definitions, [this](int x, int z) { return column(x, z).height; })
    , m_deepRock(*m_content, m_definitions.stone, static_cast<quint64>(seed))
    , m_geodes(*this, *m_content, static_cast<quint64>(seed))
    , m_pools(m_content, m_definitions)
    , m_climate(static_cast<quint64>(seed), m_definitions.anyRare, m_content->worldgen().terrainSettings().biomeScale)
    , m_rivers(static_cast<quint64>(seed))
    , m_riverPieces(m_rivers)
    , m_valleys(m_climate, m_rivers, m_riverPieces)
    , m_deltas(static_cast<quint64>(seed), m_rivers, m_definitions.seaLevel, m_definitions.deltaShare)
    , m_coldEdges(m_definitions.coldEdges, static_cast<quint64>(seed))
    , m_ground(m_definitions, m_rivers, static_cast<quint64>(seed))
    , m_continentNoise(qcMixSeed(static_cast<quint64>(seed), 1))
    , m_detailNoise(qcMixSeed(static_cast<quint64>(seed), 2))
    , m_warpNoiseX(qcMixSeed(static_cast<quint64>(seed), 9))
    , m_warpNoiseZ(qcMixSeed(static_cast<quint64>(seed), 10))
    , m_hillNoise(qcMixSeed(static_cast<quint64>(seed), 11))
    , m_ridgeNoise(qcMixSeed(static_cast<quint64>(seed), 12))
    , m_terraceNoise(qcMixSeed(static_cast<quint64>(seed), 13))
    , m_overhangNoise(qcMixSeed(static_cast<quint64>(seed), 16))
{
    m_villages = std::make_unique<QcVillageGenerator>(*this, m_content, m_seed);
    m_dungeons = std::make_unique<QcDungeonGenerator>(*this, *m_content, m_seed);
    m_mineshafts = std::make_unique<QcMineshaftGenerator>(*this, *m_content, m_seed);
    m_strongholds = std::make_unique<QcStrongholdGenerator>(*this, *m_content, m_seed);
    m_surface = std::make_unique<QcSurfaceStructures>(*this, *m_villages, *m_content, m_seed);
    m_coastalTowers = std::make_unique<QcCoastalTowerGenerator>(*this, *m_content, m_seed);
    m_vegetationPatches = std::make_unique<QcVegetationPatchPlacer>(*this, m_definitions, m_seed);
    m_giantTrees = std::make_unique<QcGiantTreePlacer>(*this, m_definitions, m_seed);
    m_wideTrees = std::make_unique<QcGiantTreePlacer>(*this, m_definitions, m_seed, QcGiantTreePlacer::Kind::Wide);
    m_lakes = std::make_unique<QcSurfaceLakes>(*this, m_definitions, m_content);
    m_caveBiomes = std::make_unique<QcCaveBiomes>(m_definitions, m_content->worldgen().biomes());
    m_caveDecorator = std::make_unique<QcCaveDecorator>(*m_content, *m_caveBiomes, m_seed);
    m_dripstoneCaves = std::make_unique<QcDripstoneCaves>(*m_content, *m_caveBiomes, m_seed);
    m_azaleaRoots = std::make_unique<QcAzaleaRoots>(*this, *m_content, m_definitions, *m_caveBiomes, m_seed);
    m_warnings = m_definitions.warnings + m_villages->styles().warnings() + m_dungeons->planner().warnings()
                 + m_mineshafts->planner().warnings() + strongholds().warnings() + m_surface->planner().warnings() + m_coastalTowers->planner().warnings();
}

QcChunkFurnishing QcTerrainGenerator::furnishingIn(QcChunkPos pos) const
{
    QcChunkFurnishing furnishing = m_dungeons->furnishingIn(pos);
    furnishing.add(m_mineshafts->furnishingIn(pos));
    if (hasStrongholds()) {
        furnishing.add(strongholds().furnishingIn(pos));
    }
    furnishing.add(m_coastalTowers->furnishingIn(pos));
    furnishing.add(m_surface->furnishingIn(pos));
    if (const std::shared_ptr<const QcVillagePlan> village = m_villages->builtPlanFor(pos)) {
        furnishing.add(QcVillageGenerator::furnishingIn(pos, *village));
    }
    return furnishing;
}

QcStructureSites QcTerrainGenerator::structureSitesNear(QcBlockPos from, int reach) const
{
    QcStructureSites sites = m_surface->sitesNear(from, reach);
    sites.add(m_villages->sitesNear(from, reach));
    // Strongholds have no spawn area; planned here so that structureAt() knows them.
    if (hasStrongholds()) {
        strongholds().planNear(from, reach);
    }
    return sites;
}

std::optional<QcStructureSites> QcTerrainGenerator::plannedStructureSitesNear(QcBlockPos from, int reach) const
{
    std::optional<QcStructureSites> surface = m_surface->plannedSitesNear(from, reach);
    const std::optional<QcStructureSites> villages = m_villages->plannedSitesNear(from, reach);
    if (!surface || !villages) {
        return std::nullopt;
    }
    surface->add(*villages);
    return surface;
}

QcTerrainGenerator::~QcTerrainGenerator() = default;

void QcTerrainGenerator::setVersion(int version)
{
    QcWorldGenerator::setVersion(version);
    m_rivers.setSmoothRings(version >= 2);
    m_riverPieces.setVersion(version);
    m_deltas.setVersion(version);
    m_climate.setRuggednessSharpness(version >= 4 ? QcTerrainClimate::sharpnessVersion4 : QcTerrainClimate::sharpnessVersion1);
    m_valleys.setEnabled(version >= 4);
    m_definitions.setVersion(version);
    m_caves.setVersion(version);
    m_deepRock.setVersion(version);
    m_geodes.setVersion(version);
    m_caveDecorator->setVersion(version);
}

std::shared_ptr<const QcVillagePlan> QcTerrainGenerator::villageFor(QcChunkPos pos) const
{
    return m_villages->builtPlanFor(pos);
}

std::shared_ptr<const QcVillagePlan> QcTerrainGenerator::nearestVillage(QcBlockPos from, int reach) const
{
    return m_villages->nearest(from, reach);
}

QString QcTerrainGenerator::biomeName(int index) const
{
    return index >= 0 && index < m_definitions.biomes.size() ? m_definitions.biomes[index].name : QString();
}

double QcTerrainGenerator::biomeHeight(const Biome &biome, double rolling, double ridge, double terraces) const
{
    double height = biome.baseHeight + biome.heightVariation * ((1.0 - biome.ridges) * rolling + biome.ridges * ridge);
    if (biome.terraceHeight > 0 && terraces > 0.0) {
        height += (terraced(height, biome.terraceHeight) - height) * terraces;
    }
    return height;
}

QcRiverField::Point QcTerrainGenerator::warpedAt(int x, int z) const
{
    return {x + warpAmplitude * m_warpNoiseX.fractal2(x / warpScale, z / warpScale, 3),
            z + warpAmplitude * m_warpNoiseZ.fractal2(x / warpScale, z / warpScale, 3)};
}

int QcTerrainGenerator::biomeForClimate(const QcTerrainClimate::Point &climate) const
{
    return QcClimateBiomes::choose(m_definitions.biomes, climate);
}

double QcTerrainGenerator::continentOf(double warpedX, double warpedZ) const
{
    return 1.4 * m_continentNoise.fractal2(warpedX / continentScale, warpedZ / continentScale, 4);
}

double QcTerrainGenerator::continentAt(int x, int z) const
{
    const QcRiverField::Point warped = warpedAt(x, z);
    return continentOf(warped.x, warped.z);
}

QcTerrainGenerator::Blend QcTerrainGenerator::blend(const QcTerrainClimate::Point &climate, double rolling, double ridge, double terraces) const
{
    // Inverse-distance weighting in climate space blends heights smoothly across biome borders. All
    // biomes take part: the mountains' height reaches far into the lowland through their weight, and
    // a cut-off made the slopes there steep (decision E-824).
    double weightSum = 0.0;
    double landHeight = 0.0;
    double overhang = 0.0;
    double bestWeight = -1.0;
    // The nearest biome in climate space with the rarity left out.
    double nearestWeight = -1.0;
    int nearest = 0;
    Blend result;
    for (qsizetype i = 0; i < m_definitions.biomes.size(); ++i) {
        const Biome &biome = m_definitions.biomes[i];
        // River and delta biomes take the channels of rivers and their deltas, never a climate
        // (decisions E-840, E-850).
        if (!biome.byClimate()) {
            continue;
        }
        double weight = QcClimateBiomes::weight(biome, climate);
        if (weight > nearestWeight) {
            nearestWeight = weight;
            nearest = static_cast<int>(i);
        }
        weight *= QcClimateBiomes::rarityGate(biome, climate.rarity);
        weightSum += weight;
        landHeight += weight * biomeHeight(biome, rolling, ridge, terraces);
        overhang += weight * biome.overhang;
        if (weight > bestWeight) {
            result.runnerUpWeight = bestWeight;
            bestWeight = weight;
            result.biome = static_cast<int>(i);
        } else {
            result.runnerUpWeight = std::max(result.runnerUpWeight, weight);
        }
    }
    result.bestWeight = bestWeight;

    if (weightSum <= 0.0) {
        // Every biome is rare and the column lies outside the spots (only with mods, warned at load,
        // decision E-815): the nearest biome alone.
        const Biome &biome = m_definitions.biomes[nearest];
        result.biome = nearest;
        result.landHeight = biomeHeight(biome, rolling, ridge, terraces);
        result.overhang = biome.overhang;
        return result;
    }
    result.landHeight = landHeight / weightSum;
    result.overhang = overhang / weightSum;
    return result;
}

QcTerrainGenerator::Ground QcTerrainGenerator::groundAt(int x, int z) const
{
    // Bent coordinates for the large-scale maps, so biome borders and coasts meander (climateAt bends
    // the same way).
    const QcRiverField::Point warped = warpedAt(x, z);
    return groundOf(x, z, warped, withValley(x, z, warped, climateMaps().at(x, z, warped.x, warped.z)));
}

QcTerrainGenerator::Ground QcTerrainGenerator::baseGroundAt(int x, int z) const
{
    const QcRiverField::Point warped = warpedAt(x, z);
    return groundOf(x, z, warped, climateMaps().at(x, z, warped.x, warped.z));
}

QcTerrainGenerator::Ground QcTerrainGenerator::groundOf(int x, int z, QcRiverField::Point warped, const QcTerrainClimate::Point &climate) const
{
    // Rolling hills: broad swells with smaller hills on top, in [-1, 1].
    const double detail = std::clamp(1.6 * m_detailNoise.fractal2(x / detailScale, z / detailScale, 5), -1.0, 1.0);
    const double rolling = std::clamp(0.75 * detail + 0.6 * m_hillNoise.fractal2(x / hillScale, z / hillScale, 3), -1.0, 1.0);
    // Ridges: sharp crests where the noise crosses zero, in about [-0.6, 1]; the valleys between
    // them stay above the sea.
    double ridge = 0.0;
    if (m_definitions.anyRidges) {
        const double crest = 1.0 - std::min(1.0, 2.2 * std::abs(m_ridgeNoise.fractal2(x / ridgeScale, z / ridgeScale, 4)));
        ridge = 1.6 * crest * crest - 0.6 + 0.2 * detail;
    }
    const double terraces =
        m_definitions.anyTerraces ? smoothstep(-0.1, 0.15, m_terraceNoise.fractal2(x / terraceScale, z / terraceScale, 2)) : 0.0;

    Ground ground;
    ground.climate = climate;
    ground.blended = blend(climate, rolling, ridge, terraces);
    ground.continent = continentOf(warped.x, warped.z);
    ground.landFactor = smoothstep(-0.30, -0.05, ground.continent);
    const double oceanFloor = seaLevel() - oceanDepth + 5.0 * detail;
    ground.height = oceanFloor + (ground.blended.landHeight - oceanFloor) * ground.landFactor;
    return ground;
}

QcTerrainGenerator::Column QcTerrainGenerator::column(int x, int z) const
{
    const Ground ground = groundAt(x, z);
    const QcTerrainClimate::Point &climate = ground.climate;
    const Blend &blended = ground.blended;
    const double continent = ground.continent;
    Column result;
    result.biome = blended.biome;
    result.landFactor = ground.landFactor;
    double height = ground.height;
    if (m_definitions.rivers) {
        const RiverCut cut = riverCut(x, z, climate, height, blended.biome);
        height = cut.height;
        result.biome = cut.biome;
        result.riverBank = cut.bank;
        result.riverDistance = cut.river.distance;
        result.riverHalfWidth = cut.river.halfWidth;
        result.riverNearDistance = cut.river.nearDistance;
        result.riverNearHalfWidth = cut.river.nearHalfWidth;
        // River deltas (decision E-850) only in a band along the coasts.
        if (m_definitions.deltas && QcRiverDelta::mayReach(continent)) {
            if (const std::optional<DeltaCut> delta = deltaCut(x, z, continent, cut)) {
                height = delta->height;
                result.biome = delta->biome;
                result.riverBank = result.riverBank && delta->biome == cut.biome;
            }
        }
    }
    result.temperature = climate.temperature;
    result.humidity = climate.humidity;
    result.continent = continent;
    result.landBiome = blended.biome;
    // Only near a border can the jittered column lie in another biome: there the next biome's
    // weight comes close to the heaviest's (weights fall with the fourth power of the distance).
    const bool nearBorder = m_coldEdges.groundBlend() > 0 && blended.runnerUpWeight >= nearBorderWeight * blended.bestWeight;
    result.groundBiome = nearBorder ? Column::unresolvedGround : -1;
    result.height = std::clamp(static_cast<int>(std::lround(height)), 4, QcWorld::worldHeight - 8);
    result.exactHeight = height;
    // Overhangs fade out towards the coast and never reach down to the sea level, so no hollow
    // lies next to or under water.
    const double overhangAmplitude = std::min(blended.overhang * result.landFactor, static_cast<double>(result.height - seaLevel() - 3));
    result.overhang = overhangAmplitude < 1.0 ? 0.0 : overhangAmplitude;
    return result;
}

bool QcTerrainGenerator::isCave(int x, int y, int z) const
{
    if (!m_caves.enabled() || y <= 0) {
        return false;
    }
    return m_caves.isCave(x, y, z, column(x, z));
}

bool QcTerrainGenerator::isCave(int x, int y, int z, const Column &column) const
{
    return m_caves.enabled() && y > 0 && m_caves.isCave(x, y, z, column);
}

QcTerrainGenerator::OverhangBand QcTerrainGenerator::overhangBand(int x, int z, const Column &column) const
{
    const double amplitude = column.overhang;
    OverhangBand band;
    band.bottom = std::max(1, static_cast<int>(std::floor(column.height - amplitude)));
    const int end = std::min(QcWorld::worldHeight, static_cast<int>(std::ceil(column.height + amplitude)) + 1);
    band.size = std::min(end - band.bottom, maxOverhangBand);

    // A 3D noise reshapes the ground around the surface. Below the plain height it cuts hollows
    // under solid ground (overhanging cliffs, ledges, arches); above it, it only piles up blocks
    // without gaps, so nothing floats.
    bool stacked = true;
    std::array<bool, maxOverhangBand> &solid = band.solid;
    for (int i = 0; i < band.size; ++i) {
        const int y = band.bottom + i;
        const double density = (column.height - 0.5 - y) / amplitude + 3.0 * m_overhangNoise.fractal3(x / 16.0, y / 7.0, z / 16.0, 2);
        if (y < column.height - amplitude) {
            solid[static_cast<std::size_t>(i)] = true;
        } else if (y >= column.height + amplitude) {
            solid[static_cast<std::size_t>(i)] = false;
        } else if (y < column.height) {
            solid[static_cast<std::size_t>(i)] = density > 0.0;
        } else {
            stacked = stacked && density > 0.0;
            solid[static_cast<std::size_t>(i)] = stacked;
        }
    }
    return band;
}

int QcTerrainGenerator::groundTop(int x, int z, const Column &column) const
{
    if (column.overhang < 1.0) {
        return column.height - 1;
    }

    const OverhangBand band = overhangBand(x, z, column);
    for (int i = band.size - 1; i >= 0; --i) {
        if (band.solid[static_cast<std::size_t>(i)]) {
            return band.bottom + i;
        }
    }
    return band.bottom - 1;
}

void QcTerrainGenerator::fillColumn(QcChunk &chunk, int localX, int localZ, const Column &column) const
{
    const Biome &biome = m_definitions.biomes[column.ground()];
    const QcBlockId stone = m_definitions.stone;
    const QcBlockId bedrock = m_definitions.bedrock;
    const int bedrockLayers = m_definitions.bedrockLayers;
    const int worldX = chunk.pos().x * QcWorld::chunkSize + localX;
    const int worldZ = chunk.pos().z * QcWorld::chunkSize + localZ;
    const QcBlockId surface = m_ground.surface(column, worldX, worldZ);
    const QcBlockId subsurface = m_ground.subsurface(column, surface);
    const int patchDepth = m_ground.patchDepth(column, surface);
    const bool overhangs = column.overhang >= 1.0;
    const OverhangBand band = overhangs ? overhangBand(worldX, worldZ, column) : OverhangBand{.bottom = column.height};
    const int highest = overhangs ? band.bottom + band.size - 1 : column.height - 1;
    const auto solidAt = [&](int y) { return y < band.bottom || (y - band.bottom < band.size && band.solid[static_cast<std::size_t>(y - band.bottom)]); };

    // From the top down: the first solid block under air is the surface, the next ones the soil.
    int depth = -1;
    for (int y = highest; y >= 0; --y) {
        if (!solidAt(y)) {
            depth = -1;
            continue;
        }

        depth += 1;
        QcBlockId block = stone;
        if (depth < patchDepth) {
            block = surface;
        } else if (depth <= biome.subsurfaceDepth) {
            block = subsurface;
        }

        // Sand and gravel would fall into the hollows of an overhang band: rock instead.
        if (overhangs && block != stone && m_content->isValidBlock(block) && m_content->block(block).falls) {
            block = stone;
        }

        // Solid at the bottom, thinning out over the layers above.
        if (y == 0 || (y < bedrockLayers && qcPositionRandom(m_seed, worldX, y, worldZ) < static_cast<double>(bedrockLayers - y) / bedrockLayers)) {
            block = bedrock;
        }

        chunk.setBlock(localX, y, localZ, block);
    }

    const QcBlockId top = frozenWaterAt(worldX, worldZ, column);
    for (int y = column.height; y < seaLevel(); ++y) {
        chunk.setBlock(localX, y, localZ, y == seaLevel() - 1 ? top : m_definitions.water);
    }
}

QList<bool> QcTerrainGenerator::carvedColumns(const QcChunk &chunk, const QcTerrainColumnGrid &columns) const
{
    const QcChunkPos pos = chunk.pos();
    QList<bool> carved(static_cast<qsizetype>(QcWorld::chunkSize) * QcWorld::chunkSize);
    for (int lz = 0; lz < QcWorld::chunkSize; ++lz) {
        for (int lx = 0; lx < QcWorld::chunkSize; ++lx) {
            const int worldX = pos.x * QcWorld::chunkSize + lx;
            const int worldZ = pos.z * QcWorld::chunkSize + lz;
            const int top = groundTop(worldX, worldZ, columns.at(worldX, worldZ));
            carved[lz * QcWorld::chunkSize + lx] = top >= 0 && chunk.block(lx, top, lz) == qcAirBlockId;
        }
    }
    return carved;
}

void QcTerrainGenerator::placeFeature(QcChunk &chunk, const Feature &feature, QcBlockPos base, double random, double nests) const
{
    QcTreeShape::buildInChunk(chunk, feature.shape, base, random, m_seed);
    if (version() >= QcTreeNests::firstVersion && QcTreeNests::chosen(nests, feature.seed, base)) {
        QcTreeNests::placeInChunk(chunk, feature.shape, base, random, m_seed);
    }
}

std::optional<int> QcTerrainGenerator::chosenFeature(const Column &column, int x, int z, Spot spot) const
{
    for (const auto &[featureIndex, density] : m_definitions.biomes[column.biome].features) {
        const Feature &feature = m_definitions.features[featureIndex];
        const Spot wanted = feature.onWater ? Spot::Water : (feature.nearWater ? Spot::Shore : Spot::Land);
        if (wanted != spot) {
            continue;
        }

        double localDensity = density;
        if (feature.patchSize > 0) {
            // Patches: dense where the noise is high, none where it is low; symmetric around 1, so
            // the average density stays about the same.
            const double patch = feature.patches.fractal2(x / static_cast<double>(feature.patchSize), z / static_cast<double>(feature.patchSize), 2);
            localDensity *= std::clamp(1.0 + 3.0 * patch, 0.0, 2.0);
        }
        if (qcPositionRandom(feature.seed, x, 0, z) < localDensity) {
            return featureIndex;
        }
    }
    return std::nullopt;
}

void QcTerrainGenerator::placeFeatureInColumn(QcChunk &chunk, const QcTerrainColumnGrid &columns, const QList<bool> &carved, int x,
                                              int z) const
{
    const Column &info = columns.at(x, z);
    if (m_definitions.biomes[info.biome].features.isEmpty()) {
        return;
    }
    if (info.height < seaLevel()) {
        placeFeatureOnWater(chunk, info, carved, x, z);
        return;
    }
    if (info.height - 1 < seaLevel()) {
        return;
    }

    // Ground at sea level only takes features that want water next to them, and only where a
    // neighbouring column is under water.
    const bool shore = info.height - 1 == seaLevel();
    const std::optional<int> featureIndex = chosenFeature(info, x, z, shore ? Spot::Shore : Spot::Land);
    if (!featureIndex) {
        return;
    }

    const Feature &feature = m_definitions.features[*featureIndex];
    const int baseX = chunk.pos().x * QcWorld::chunkSize;
    const int baseZ = chunk.pos().z * QcWorld::chunkSize;
    const auto waterBeside = [&] {
        return columns.at(x + 1, z).height - 1 < seaLevel() || columns.at(x - 1, z).height - 1 < seaLevel()
               || columns.at(x, z + 1).height - 1 < seaLevel() || columns.at(x, z - 1).height - 1 < seaLevel();
    };
    const bool inside = x >= baseX && x < baseX + QcWorld::chunkSize && z >= baseZ && z < baseZ + QcWorld::chunkSize;
    // Only trees reach into this chunk from a column outside it.
    if ((shore && !waterBeside()) || (!inside && feature.shape.type != QcFeatureDefinition::Type::Tree)) {
        return;
    }
    // A vegetation layer (decision E-814) chooses its plant here, and the plant's own ground counts.
    const QcVegetationTable::Plant *plant =
        feature.plants.isEmpty() ? nullptr : &feature.plants.pick(kindRandom(feature, x, z));
    const QSet<QcBlockId> &allowedGround = plant ? plant->ground : feature.ground;
    if (!allowedGround.isEmpty() && !allowedGround.contains(m_ground.surface(withGround(x, z, info), x, z))) {
        return;
    }

    // Skip columns whose ground was carved away by a cave opening. Inside the chunk the carving
    // itself tells (cheaper than the noise, recorded before pools and features changed blocks);
    // shores keep a lid, so ask the noise like the neighbours do.
    const int top = groundTop(x, z, info);
    const bool open = inside && !shore ? carved[(z - baseZ) * QcWorld::chunkSize + (x - baseX)] : isCave(x, top, z);
    if (open) {
        return;
    }

    if (plant) {
        if (top + 1 < QcWorld::worldHeight && chunk.block(x - baseX, top + 1, z - baseZ) == qcAirBlockId) {
            chunk.setBlock(x - baseX, top + 1, z - baseZ, plant->stateFor(qcPositionRandom(feature.seed, x, 3, z)));
        }
        return;
    }
    placeFeature(chunk, feature, {x, top + 1, z}, qcPositionRandom(feature.seed, x, 1, z), m_definitions.biomes[info.biome].beeNests);
}

void QcTerrainGenerator::placeFeatureOnWater(QcChunk &chunk, const Column &column, const QList<bool> &carved, int x, int z) const
{
    const int localX = x - chunk.pos().x * QcWorld::chunkSize;
    const int localZ = z - chunk.pos().z * QcWorld::chunkSize;
    if (localX < 0 || localX >= QcWorld::chunkSize || localZ < 0 || localZ >= QcWorld::chunkSize) {
        return;
    }
    // Like on land: nothing over ground a cave opening carved away.
    if (carved[localZ * QcWorld::chunkSize + localX]) {
        return;
    }

    const std::optional<int> featureIndex = chosenFeature(column, x, z, Spot::Water);
    if (!featureIndex) {
        return;
    }

    // The plant stands on the top water block (ice in a frozen biome is no water) in the air above it.
    const Feature &feature = m_definitions.features[*featureIndex];
    const QcBlockId surface = chunk.block(localX, seaLevel() - 1, localZ);
    if ((!feature.ground.isEmpty() && !feature.ground.contains(surface)) || chunk.block(localX, seaLevel(), localZ) != qcAirBlockId) {
        return;
    }
    placeFeature(chunk, feature, {x, seaLevel(), z}, qcPositionRandom(feature.seed, x, 1, z), 0.0);
}

void QcTerrainGenerator::placeFeatures(QcChunk &chunk, const QcTerrainColumnGrid &columns, const QList<bool> &carved,
                                       const QcVillagePlan *village, const QList<QcXzRect> &structures) const
{
    const int baseX = chunk.pos().x * QcWorld::chunkSize;
    const int baseZ = chunk.pos().z * QcWorld::chunkSize;
    // Trees reach featureMargin blocks from their trunk: none grows into a village, nor into a
    // surface structure, where it would be cut or left floating.
    const auto allowed = [&](int x, int z) {
        const QcXzRect trunk{x, z, x, z};
        return !(village && village->covers(x, z, featureMargin))
               && std::ranges::none_of(structures, [&](QcXzRect footprint) { return footprint.intersects(trunk, featureMargin); });
    };
    for (int z = baseZ - featureMargin; z < baseZ + QcWorld::chunkSize + featureMargin; ++z) {
        for (int x = baseX - featureMargin; x < baseX + QcWorld::chunkSize + featureMargin; ++x) {
            if (allowed(x, z)) {
                placeFeatureInColumn(chunk, columns, carved, x, z);
            }
        }
    }
    // Patches of one plant kind after the scattered plants (decision E-814).
    m_vegetationPatches->place(chunk, columns, carved, allowed);
}

QList<QcXzRect> QcTerrainGenerator::structureFootprintsNear(QcChunkPos pos, int margin, bool plantsOnBlend) const
{
    QList<QcXzRect> structures = plantsOnBlend ? m_surface->bareNear(pos, margin) : m_surface->footprintsNear(pos, margin);
    const QList<QcXzRect> towers = m_coastalTowers->footprintsNear(pos, margin);
    for (const QcXzRect &tower : towers) {
        structures.append({tower.minX, tower.minZ, tower.maxX, tower.maxZ});
    }
    // A lake lies inside its chunk: the chunks within the margin.
    const int reach = (margin + QcWorld::chunkSize - 1) / QcWorld::chunkSize;
    const QcXzRect area{pos.x * QcWorld::chunkSize, pos.z * QcWorld::chunkSize, pos.x * QcWorld::chunkSize + QcWorld::chunkSize - 1,
                                      pos.z * QcWorld::chunkSize + QcWorld::chunkSize - 1};
    for (int dz = -reach; dz <= reach; ++dz) {
        for (int dx = -reach; dx <= reach; ++dx) {
            if (const std::optional<QcSurfaceLakes::Site> lake = lakeIn({pos.x + dx, pos.z + dz}); lake && lake->footprint.intersects(area, margin)) {
                structures.append(lake->footprint);
            }
        }
    }
    return structures;
}

std::optional<QcSurfaceLakes::Site> QcTerrainGenerator::lakeIn(QcChunkPos pos) const
{
    std::optional<QcSurfaceLakes::Site> site = m_lakes->siteIn(pos);
    if (!site) {
        return site;
    }
    // Like the trees: none in or near a village, a surface structure or a coastal tower.
    const std::shared_ptr<const QcVillagePlan> village = m_villages->planFor(pos);
    const QList<QcXzRect> structures = m_surface->footprintsNear(pos, featureMargin);
    const QList<QcXzRect> towers = m_coastalTowers->footprintsNear(pos, featureMargin);
    if ((village && village->overlaps(pos, featureMargin)) || !structures.isEmpty() || !towers.isEmpty()
        || mineshaftEntranceNear(pos, site->footprint)) {
        return std::nullopt;
    }
    return site;
}

bool QcTerrainGenerator::mineshaftEntranceNear(QcChunkPos pos, QcXzRect footprint) const
{
    // A shaft's ladder runs from the ground's top down: through a lake it would let the liquid out.
    const QList<std::shared_ptr<const QcMineshaftPlan>> plans = m_mineshafts->plansTouching(pos);
    return std::ranges::any_of(plans, [&](const std::shared_ptr<const QcMineshaftPlan> &plan) {
        return plan->entrance && footprint.intersects({plan->entrance->top.x, plan->entrance->top.z, plan->entrance->top.x, plan->entrance->top.z}, featureMargin);
    });
}

std::shared_ptr<QcChunk> QcTerrainGenerator::generate(QcChunkPos pos) const
{
    auto chunk = std::make_shared<QcChunk>(pos);
    QcTerrainColumnGrid columns(*this, pos);
    for (int lz = 0; lz < QcWorld::chunkSize; ++lz) {
        for (int lx = 0; lx < QcWorld::chunkSize; ++lx) {
            fillColumn(*chunk, lx, lz, columns.at(pos.x * QcWorld::chunkSize + lx, pos.z * QcWorld::chunkSize + lz));
        }
    }

    // The deep rock (decision E-1481) after the caves: it turns the stone they leave, also the
    // walls of the aquifers, into deepslate, and its veins stay out of the caves.
    m_caves.carve(*chunk, columns);
    m_deepRock.build(*chunk);
    m_geodes.build(*chunk);
    const QList<bool> carved = carvedColumns(*chunk, columns);
    QcOreVeins::placeAll(*chunk, m_definitions.ores, columns, version());
    m_pools.placeInCaves(*chunk);
    // The dripstone of the cave biomes (decision E-1518) in the finished caves, before the
    // structures in them, so their corridors stay open.
    m_dripstoneCaves->build(*chunk, columns);
    // Dungeons and mine shafts after the cave pools, so their corridors open into finished caves.
    m_dungeons->build(*chunk);
    m_mineshafts->build(*chunk);
    if (hasStrongholds()) {
        strongholds().build(*chunk);
    }
    // Spikes whose rock or tip a corridor or room cut away fall or end in a new tip (E-1518).
    m_dripstoneCaves->settle(*chunk, columns);
    // The cave biomes on the finished caves, their corridors and rooms included (decision E-1495).
    m_caveDecorator->decorate(*chunk, columns);
    // The ground blended around surface structures (decision E-889) before the features, which
    // stand on the ground as built.
    m_surface->blend(*chunk);
    const QList<QcSurfaceStructures::Moved> moved = m_surface->blendedGround(columns, pos);
    for (const QcSurfaceStructures::Moved &column : moved) {
        columns.setHeight(column.x, column.z, column.top + 1);
    }
    // The village of the chunk's region: no features or surface pools there, its pieces last. None
    // near a surface structure or a coastal tower either (decisions E-630, E-605).
    const std::shared_ptr<const QcVillagePlan> village = m_villages->planFor(pos);
    // Trees of the margin columns stand up to featureMargin beyond the chunk and keep featureMargin
    // from a footprint: twice the margin, so each chunk a tree reaches decides it alike.
    const QList<QcXzRect> structures = structureFootprintsNear(pos, 2 * featureMargin, true);
    placeFeatures(*chunk, columns, carved, village.get(), structures);
    // Giant and wide trees after the small ones (decisions E-822, E-1490).
    m_giantTrees->build(*chunk, village.get());
    m_wideTrees->build(*chunk, village.get());
    // The trees above the cave biomes with their roots down to the caves (decision E-1496).
    m_azaleaRoots->build(*chunk, columns, village.get());
    if (const std::optional<QcSurfaceLakes::Site> lake = lakeIn(pos)) {
        m_lakes->carve(*chunk, *lake, columns);
    }
    // Mine shaft entrances over the trees, cacti and pools (none lies near a village).
    m_mineshafts->buildEntrances(*chunk);
    // Coastal towers over the trees and pools too (none lies near a village, an entrance or a
    // surface structure).
    m_coastalTowers->build(*chunk);
    // Surface structures over the terrain (no features or pools near them), never near a village.
    m_surface->build(*chunk);
    // The features keep off a village that is not built (a generator switch, decision E-1013).
    if (village && m_villages->built(village)) {
        m_villages->build(*chunk, *village);
    }

    for (int i = 0; i < QcWorld::sectionCount; ++i) {
        chunk->section(i).compact();
    }
    return chunk;
}
