// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/terrain/QcTerrainDefinitions.h"

#include "common/world/QcGeneratorVersion.h"

#include <algorithm>
#include <optional>

using namespace Qt::StringLiterals;

namespace {

using Biome = QcTerrainDefinitions::Biome;
using Feature = QcTerrainDefinitions::Feature;
using Ore = QcTerrainDefinitions::Ore;
using Pool = QcTerrainDefinitions::Pool;

// The resolved vegetation of one biome (decision E-814), applied by the constructor.
struct BiomeVegetation
{
    std::array<QcTerrainDefinitions::VegetationPatches, QcTerrainDefinitions::VegetationLayers> patches;
    // The features of the scattered plants with their densities per column.
    QList<std::pair<Feature, double>> scattered;
};

// Resolves block names of one registry and collects the warnings about them.
class Loader
{
public:
    explicit Loader(const QcContentRegistry &content)
        : m_content(content)
    {
    }

    QcBlockId resolve(const QString &name, QcBlockId fallback);
    std::optional<Pool> pool(const QcFeatureDefinition &definition, quint64 seed);
    Feature feature(const QcFeatureDefinition &definition, quint64 patchSeed);
    // `stone` and `water` are the fallbacks of the biome's own blocks.
    Biome biome(const QcBiomeDefinition &definition, QcBlockId stone, QcBlockId water);
    void warnSharedClimate(const QList<Biome> &biomes, const Biome &biome);
    // Warns about the fields a river or delta biome sets that do not apply to it (decisions E-840,
    // E-850).
    void warnRiverFields(const QcBiomeDefinition &definition)
    {
        if (definition.river && !definition.riverBiome.isEmpty()) {
            warn(u"River biome %1 names a river biome of its own, which is ignored"_s.arg(definition.name));
        }
        if (definition.river && definition.rarity > 0.0) {
            warn(u"River biome %1 has a rarity, which is ignored"_s.arg(definition.name));
        }
        if ((definition.river || definition.delta) && !definition.deltaBiome.isEmpty()) {
            warn(u"Biome %1 is no land biome and names a delta biome, which is ignored"_s.arg(definition.name));
        }
        if (definition.delta && (!definition.riverBiome.isEmpty() || definition.rarity > 0.0)) {
            warn(u"Delta biome %1 names a river biome or has a rarity, which is ignored"_s.arg(definition.name));
        }
        // Land biomes lay their surface patches too (decision E-1462); the water of a river has
        // no land.
        if (definition.river && !definition.surfacePatches.isEmpty()) {
            warn(u"River biome %1 has surface patches, which are ignored"_s.arg(definition.name));
        }
    }
    // The river (`kind` Biome::river, decision E-840) or delta biome (Biome::delta, decision E-850)
    // of every biome, -1 for river and delta biomes and without one: the one a land biome names
    // (`named`), else the terrain's (`fallback`), else the first.
    [[nodiscard]] QList<int> kindBiomes(const QList<Biome> &biomes, const QString &fallback, bool Biome::*kind,
                                        QString QcBiomeDefinition::*named);
    // The biomes with the river and delta biome of each land biome resolved (decisions E-840, E-850),
    // and warnings where the terrain's choices do not fit.
    [[nodiscard]] QList<Biome> withKinds(QList<Biome> biomes, const QcTerrainSettings &terrain);
    // Patches of solid blocks among `own` (decisions E-840, E-850; `where`: "underwater" or
    // "surface"); others are left out with a warning.
    [[nodiscard]] QList<std::pair<QcBlockId, double>> patches(const QcBiomeDefinition &definition, const QList<QcBlockShare> &shares,
                                                              QcBlockId own, const QString &where);
    // The vegetation layers of a biome (decision E-814): a feature for the scattered plants of each
    // layer with a density, placed after the biome's own features, and the patches.
    [[nodiscard]] BiomeVegetation vegetation(const QcBiomeDefinition &definition, quint64 seed);
    std::optional<Ore> ore(const QcOreDefinition &definition, QcBlockId stone, quint64 seed);
    void warn(const QString &warning) { m_warnings.append(warning); }
    // Warns when the terrain's `vegetationBiome` names no biome.
    void warnUnknownBiome(const QList<Biome> &biomes, const QString &vegetationBiome)
    {
        if (!vegetationBiome.isEmpty() && std::ranges::none_of(biomes, [&vegetationBiome](const Biome &biome) { return biome.name == vegetationBiome; })) {
            warn(u"Terrain names the unknown vegetation biome %1"_s.arg(vegetationBiome));
        }
    }
    [[nodiscard]] QStringList takeWarnings() { return std::exchange(m_warnings, {}); }

private:
    // The features a biome places (pools and unknown ones left out with a warning).
    [[nodiscard]] decltype(Biome::features) featuresOf(const QcBiomeDefinition &definition);
    // Whether the feature at this index is a giant tree (decision E-822) or a wide one (decision
    // E-1490).
    [[nodiscard]] bool isGiant(int feature) const;
    [[nodiscard]] bool isWide(int feature) const;

    const QcContentRegistry &m_content;
    QStringList m_warnings;
};

QcBlockId Loader::resolve(const QString &name, QcBlockId fallback)
{
    // An omitted optional block simply uses the fallback.
    if (name.isEmpty()) {
        return fallback;
    }
    const std::optional<QcBlockId> id = m_content.blockId(name);
    if (!id) {
        warn(u"World generation references unknown block '%1'"_s.arg(name));
        return fallback;
    }
    return *id;
}

std::optional<Pool> Loader::pool(const QcFeatureDefinition &definition, quint64 seed)
{
    Pool pool;
    pool.liquid = resolve(definition.trunkBlock, qcAirBlockId);
    pool.minY = std::max(definition.minY, definition.depth + 1);
    pool.maxY = definition.maxY;
    pool.attempts = definition.attempts;
    pool.chance = definition.chance;
    pool.radius = definition.radius;
    pool.depth = definition.depth;
    pool.seed = seed;
    pool.surface = definition.surface;
    pool.region = definition.region;
    pool.spacing = definition.spacing;
    pool.rim = definition.rimBlock.isEmpty() ? qcAirBlockId : resolve(definition.rimBlock, qcAirBlockId);

    for (const QString &biome : definition.biomes) {
        const auto found = std::ranges::find(m_content.worldgen().biomes(), biome, &QcBiomeDefinition::name);
        if (found != m_content.worldgen().biomes().end()) {
            pool.biomes.insert(static_cast<int>(found - m_content.worldgen().biomes().begin()));
        } else {
            warn(u"Pool %1 references unknown biome %2"_s.arg(definition.name, biome));
        }
    }
    if (pool.liquid == qcAirBlockId || pool.minY > pool.maxY) {
        return std::nullopt;
    }
    return pool;
}

Feature Loader::feature(const QcFeatureDefinition &definition, quint64 patchSeed)
{
    Feature feature;
    feature.shape.type = definition.type;
    feature.shape.trunk = resolve(definition.trunkBlock, qcAirBlockId);
    feature.shape.leaves = definition.leavesBlock.isEmpty() ? qcAirBlockId : resolve(definition.leavesBlock, qcAirBlockId);
    feature.shape.minHeight = definition.minHeight;
    feature.shape.maxHeight = definition.maxHeight;
    feature.shape.crown = QcTreeShape::crownOf(definition.shape).value_or(QcTreeShape::Crown::Round);
    std::tie(feature.shape.trunkX, feature.shape.trunkZ) = QcTreeShape::lyingTrunks(m_content, feature.shape.trunk);
    if (!definition.vinesBlock.isEmpty()) {
        feature.shape.vines = QcTreeShape::vinesOf(m_content, resolve(definition.vinesBlock, qcAirBlockId));
    }
    // The bee nest faces south like the role model's (decision E-1282).
    if (!definition.nestBlock.isEmpty()) {
        feature.shape.nest = m_content.withProperty(resolve(definition.nestBlock, qcAirBlockId), u"facing"_s, u"south"_s);
    }
    feature.shape.flowering = definition.floweringLeavesBlock.isEmpty() ? qcAirBlockId : resolve(definition.floweringLeavesBlock, qcAirBlockId);
    feature.shape.soil = definition.soilBlock.isEmpty() ? qcAirBlockId : resolve(definition.soilBlock, qcAirBlockId);
    feature.nearWater = definition.nearWater;
    feature.onWater = definition.onWater;
    feature.patchSize = definition.patchSize;
    feature.patches = QcNoise(patchSeed);
    for (const QString &ground : definition.groundBlocks) {
        feature.ground.insert(resolve(ground, qcAirBlockId));
    }
    return feature;
}

Biome Loader::biome(const QcBiomeDefinition &definition, QcBlockId stone, QcBlockId water)
{
    Biome biome;
    biome.name = definition.name;
    biome.temperature = definition.temperature;
    biome.humidity = definition.humidity;
    biome.ruggedness = definition.ruggedness;
    biome.rarity = definition.rarity;
    biome.spread = definition.spread;
    biome.baseHeight = definition.baseHeight;
    biome.heightVariation = definition.heightVariation;
    biome.ridges = definition.ridges;
    biome.terraceHeight = definition.terraceHeight;
    biome.overhang = definition.overhang;
    biome.steep = resolve(definition.steepBlock, qcAirBlockId);
    biome.steepSlope = definition.steepSlope;

    biome.surface = resolve(definition.surfaceBlock, stone);
    biome.subsurface = resolve(definition.subsurfaceBlock, biome.surface);
    biome.subsurfaceDepth = definition.subsurfaceDepth;
    biome.underwater = resolve(definition.underwaterBlock, biome.subsurface);
    biome.underwaterPatches = patches(definition, definition.underwaterPatches, biome.underwater, u"underwater"_s);
    biome.surfacePatches = patches(definition, definition.surfacePatches, biome.surface, u"surface"_s);
    biome.patchScale = definition.patchScale > 0.0 ? definition.patchScale : biome.patchScale;
    biome.patchDepth = definition.patchDepth;
    biome.firstVersion = definition.firstVersion;
    biome.lastVersion = definition.lastVersion;
    biome.beach = resolve(definition.beachBlock, biome.surface);
    biome.frozenWater = definition.frozenWaterBlock.isEmpty() ? water : resolve(definition.frozenWaterBlock, water);
    biome.frozenDepth = definition.frozenDepth;
    biome.snowLine = definition.snowLine;
    biome.snow = definition.snowBlock.isEmpty() ? biome.surface : resolve(definition.snowBlock, biome.surface);
    biome.river = definition.river;
    biome.delta = definition.delta;
    biome.cave = definition.cave.cave;
    biome.beeNests = definition.beeNests;

    // Giant trees are placed per cell (decision E-822): their density per column becomes the chance
    // of one in a whole cell.
    const decltype(Biome::features) placed = featuresOf(definition);
    for (const auto &[feature, density] : placed) {
        if (isGiant(feature)) {
            constexpr double cellArea = static_cast<double>(QcTerrainDefinitions::giantCell) * QcTerrainDefinitions::giantCell;
            biome.giants.append({feature, std::min(1.0, density * cellArea)});
        } else if (isWide(feature)) {
            constexpr double cellArea = static_cast<double>(QcTerrainDefinitions::wideCell) * QcTerrainDefinitions::wideCell;
            biome.wideTrees.append({feature, std::min(1.0, density * cellArea)});
        } else {
            biome.features.append({feature, density});
        }
    }
    return biome;
}

decltype(Biome::features) Loader::featuresOf(const QcBiomeDefinition &definition)
{
    decltype(Biome::features) features;
    for (const QcFeaturePlacement &placement : definition.features) {
        const auto it = std::ranges::find(m_content.worldgen().features(), placement.feature, &QcFeatureDefinition::name);
        if (it == m_content.worldgen().features().end()) {
            warn(u"Biome %1 references unknown feature %2"_s.arg(definition.name, placement.feature));
            continue;
        }
        if (it->type == QcFeatureDefinition::Type::Pool) {
            warn(u"Biome %1 lists the pool %2; pools are placed in every chunk"_s.arg(definition.name, placement.feature));
            continue;
        }
        features.append({static_cast<int>(it - m_content.worldgen().features().begin()), placement.density});
    }
    return features;
}

bool Loader::isGiant(int feature) const
{
    const QcFeatureDefinition &definition = m_content.worldgen().features()[feature];
    return definition.type == QcFeatureDefinition::Type::Tree && QcTreeShape::paramsOf(m_content, definition).giant();
}

bool Loader::isWide(int feature) const
{
    const QcFeatureDefinition &definition = m_content.worldgen().features()[feature];
    return definition.type == QcFeatureDefinition::Type::Tree && QcTreeShape::paramsOf(m_content, definition).wide();
}

void Loader::warnSharedClimate(const QList<Biome> &biomes, const Biome &biome)
{
    if (!biome.byClimate()) {
        return;
    }
    for (const Biome &other : biomes) {
        if (other.byClimate() && other.temperature == biome.temperature && other.humidity == biome.humidity && other.ruggedness == biome.ruggedness
            && other.rarity == biome.rarity) {
            warn(u"Biomes %1 and %2 share a climate point; only %1 can appear"_s.arg(other.name, biome.name));
        }
    }
}

QList<std::pair<QcBlockId, double>> Loader::patches(const QcBiomeDefinition &definition, const QList<QcBlockShare> &shares,
                                                    QcBlockId own, const QString &where)
{
    QList<std::pair<QcBlockId, double>> resolved;
    for (const QcBlockShare &patch : shares) {
        // Patches are ground: air, plants or liquids would leave holes or open water. A block one
        // sinks into (powder snow, decision E-1505) is ground too.
        const QcBlockId block = resolve(patch.block, own);
        const QcBlockDefinition &patchBlock = m_content.block(block);
        if ((!patchBlock.solid && !patchBlock.sinking.sinks()) || patchBlock.liquid) {
            warn(u"Biome %1 has the %2 patch %3, which is no solid block nor one to sink into; left out"_s.arg(definition.name, where, patch.block));
            continue;
        }
        resolved.append({block, patch.share});
    }
    return resolved;
}

QList<Biome> Loader::withKinds(QList<Biome> biomes, const QcTerrainSettings &terrain)
{
    if (!biomes.isEmpty() && std::ranges::none_of(biomes, &Biome::byClimate)) {
        // The climate then chooses none: every column takes the first biome.
        warn(u"Every biome is a river or delta biome; the climate chooses none"_s);
    }
    const QList<int> riverOf = kindBiomes(biomes, terrain.riverBiome, &Biome::river, &QcBiomeDefinition::riverBiome);
    const QList<int> deltaOf = kindBiomes(biomes, terrain.deltaBiome, &Biome::delta, &QcBiomeDefinition::deltaBiome);
    for (qsizetype i = 0; i < biomes.size(); ++i) {
        biomes[i].riverBiome = riverOf[i];
        biomes[i].deltaBiome = deltaOf[i];
    }
    if (terrain.deltas && (!terrain.rivers || std::ranges::none_of(biomes, &Biome::delta))) {
        warn(u"Terrain asks for deltas without rivers or a delta biome; none are made"_s);
    }
    return biomes;
}

QList<int> Loader::kindBiomes(const QList<Biome> &biomes, const QString &fallback, bool Biome::*kind, QString QcBiomeDefinition::*named)
{
    const QString label = kind == &Biome::river ? u"river"_s : u"delta"_s;
    const auto first = std::ranges::find_if(biomes, kind);
    int firstKind = first == biomes.end() ? -1 : static_cast<int>(first - biomes.begin());
    if (!fallback.isEmpty()) {
        const auto found = std::ranges::find(biomes, fallback, &Biome::name);
        if (found != biomes.end() && (*found).*kind) {
            firstKind = static_cast<int>(found - biomes.begin());
        } else {
            warn(u"Terrain names %1 as the %2 biome, which is no %2 biome"_s.arg(fallback, label));
        }
    }

    QList<int> kinds(biomes.size(), -1);
    const QList<QcBiomeDefinition> &definitions = m_content.worldgen().biomes();
    for (qsizetype i = 0; i < biomes.size() && i < definitions.size(); ++i) {
        const QString &name = definitions[i].*named;
        if (!biomes[i].byClimate() || name.isEmpty()) {
            kinds[i] = biomes[i].byClimate() ? firstKind : -1;
            continue;
        }
        const auto found = std::ranges::find(biomes, name, &Biome::name);
        const bool fits = found != biomes.end() && (*found).*kind;
        if (!fits) {
            warn(u"Biome %1 names %2 as its %3 biome, which is no %3 biome"_s.arg(biomes[i].name, name, label));
        }
        kinds[i] = fits ? static_cast<int>(found - biomes.begin()) : firstKind;
    }
    return kinds;
}

// The biome of a terrain without biome data: bare stone hills, which keep the game playable.
Biome fallbackBiome(QcBlockId stone)
{
    Biome fallback;
    fallback.name = u"qtcraft:fallback"_s;
    fallback.surface = fallback.subsurface = fallback.underwater = fallback.beach = stone;
    fallback.frozenWater = fallback.snow = stone;
    return fallback;
}

std::optional<Ore> Loader::ore(const QcOreDefinition &definition, QcBlockId stone, quint64 seed)
{
    Ore ore;
    ore.block = resolve(definition.block, qcAirBlockId);
    ore.replaces = resolve(definition.replaces, stone);
    ore.minY = definition.minY;
    ore.maxY = definition.maxY;
    ore.veins = definition.veinsPerChunk;
    ore.veinSize = definition.veinSize;
    ore.hidden = definition.hidden;
    ore.discardOnAir = definition.discardOnAir;
    ore.rarity = definition.rarity;
    ore.seed = seed;
    ore.inDeepslate = resolve(definition.deepslateBlock, qcAirBlockId);
    ore.deepRock = resolve(m_content.worldgen().terrainSettings().deepslate.block, qcAirBlockId);
    ore.peakY = definition.peakY;
    ore.firstVersion = definition.firstVersion;
    ore.lastVersion = definition.lastVersion;
    for (const QString &biome : definition.biomes) {
        const auto found = std::ranges::find(m_content.worldgen().biomes(), biome, &QcBiomeDefinition::name);
        if (found != m_content.worldgen().biomes().end()) {
            ore.biomes.insert(static_cast<int>(found - m_content.worldgen().biomes().begin()));
        } else {
            warn(u"Ore %1 references unknown biome %2"_s.arg(definition.name, biome));
        }
    }
    if (ore.block == qcAirBlockId) {
        return std::nullopt;
    }
    return ore;
}

BiomeVegetation Loader::vegetation(const QcBiomeDefinition &definition, quint64 seed)
{
    BiomeVegetation vegetation;
    const std::array<std::pair<const QcVegetationLayer *, QString>, QcTerrainDefinitions::VegetationLayers> layers{
        {{&definition.vegetation.grass, u"#grass"_s}, {&definition.vegetation.flowers, u"#flowers"_s}}};
    for (std::size_t index = 0; index < layers.size(); ++index) {
        const auto &[layer, suffix] = layers[index];
        QcVegetationTable::Resolved resolved = QcVegetationTable::resolve(m_content, *layer);
        for (const QString &unknown : std::as_const(resolved.unknown)) {
            warn(u"Biome %1 lists the unknown plant %2"_s.arg(definition.name, unknown));
        }
        for (const QString &notPlant : std::as_const(resolved.notPlants)) {
            warn(u"Biome %1 lists %2 among its plants, which is solid or a liquid"_s.arg(definition.name, notPlant));
        }
        if (resolved.table.isEmpty()) {
            continue;
        }

        vegetation.patches[index] = {resolved.table, layer->patches};
        if (layer->density > 0.0) {
            const quint64 salt = qcNameSalt(definition.name + suffix);
            Feature feature;
            feature.shape.type = QcFeatureDefinition::Type::Plant;
            feature.patchSize = layer->patchSize;
            feature.patches = QcNoise(qcMixSeed(seed, salt + 2));
            feature.seed = qcMixSeed(seed, salt + 1);
            feature.plants = std::move(resolved.table);
            vegetation.scattered.append({std::move(feature), layer->density});
        }
    }
    return vegetation;
}

QSet<QcBlockId> naturalGroundOf(const QList<QcTerrainDefinitions::Biome> &biomes, QcBlockId stone, QcBlockId water)
{
    QSet<QcBlockId> ground{stone};
    for (const QcTerrainDefinitions::Biome &biome : biomes) {
        // A cave biome (decision E-1495) has no ground of its own.
        if (!biome.inVersion || biome.cave) {
            continue;
        }
        for (const QcBlockId block : {biome.surface, biome.subsurface, biome.underwater, biome.beach, biome.steep, biome.snow}) {
            ground.insert(block);
        }
        const QList<std::pair<QcBlockId, double>> patches = biome.underwaterPatches + biome.surfacePatches;
        for (const auto &[block, share] : patches) {
            ground.insert(block);
        }
    }

    ground.remove(qcAirBlockId);
    ground.remove(water);
    return ground;
}

// Water and what it freezes to in `biomes` and at their cold edges (`ice`).
QSet<QcBlockId> waterKindsOf(const QList<QcTerrainDefinitions::Biome> &biomes, QcBlockId water, QcBlockId ice)
{
    QSet<QcBlockId> kinds{water, ice};
    for (const QcTerrainDefinitions::Biome &biome : biomes) {
        kinds.insert(biome.frozenWater);
    }
    kinds.remove(qcAirBlockId);
    return kinds;
}

// The chance of any of the trees `placed` per cell (giant or wide trees of a biome).
double cellChanceOf(const QList<std::pair<int, double>> &placed)
{
    double sum = 0.0;
    for (const auto &[feature, chance] : placed) {
        sum += chance;
    }
    return sum;
}

// The cold edges of the terrain settings with the ice resolved (decision E-858).
QcTerrainDefinitions::ColdEdges coldEdgesOf(Loader &loader, const QcColdEdgeSettings &settings, QcBlockId water)
{
    QcTerrainDefinitions::ColdEdges result;
    result.groundBlend = settings.groundBlend;
    if (settings.iceBlock.isEmpty()) {
        return result;
    }

    result.ice = loader.resolve(settings.iceBlock, water);
    result.byTemperature = true;
    result.temperature = settings.temperature;
    result.riverTemperature = settings.riverTemperature;
    result.ragged = settings.ragged;
    return result;
}

// The ores of the content resolved; seeds from their names (decision E-214).
QList<QcTerrainDefinitions::Ore> oresOf(Loader &loader, const QcContentRegistry &content, QcBlockId stone, quint64 seed)
{
    QList<QcTerrainDefinitions::Ore> ores;
    for (const QcOreDefinition &definition : content.worldgen().ores()) {
        if (!definition.dimension.isEmpty() && definition.dimension != QLatin1StringView(QcDimensionDefinition::overworldName)) {
            continue;
        }
        if (const std::optional<QcTerrainDefinitions::Ore> ore = loader.ore(definition, stone, qcMixSeed(seed, qcNameSalt(definition.name) + 4))) {
            ores.append(*ore);
        }
    }
    return ores;
}

// Whether the biome `definition` belongs to a dimension of its own.
bool isElsewhere(const QcBiomeDefinition &definition)
{
    return !definition.dimension.isEmpty() && definition.dimension != QLatin1StringView(QcDimensionDefinition::overworldName);
}

} // namespace

QcTerrainDefinitions::QcTerrainDefinitions(const QcContentRegistry &content, quint64 seed)
{
    Loader loader(content);
    const QcTerrainSettings &terrain = content.worldgen().terrainSettings();
    seaLevel = terrain.seaLevel;
    stone = loader.resolve(terrain.stoneBlock, qcAirBlockId);
    water = loader.resolve(terrain.waterBlock, qcAirBlockId);
    bedrock = terrain.bedrockBlock.isEmpty() ? stone : loader.resolve(terrain.bedrockBlock, stone);
    caveLiquid = terrain.caveLiquidBlock.isEmpty() ? qcAirBlockId : loader.resolve(terrain.caveLiquidBlock, qcAirBlockId);
    bedrockLayers = terrain.bedrockLayers;
    rivers = terrain.rivers;

    // Seeds come from the names (decision E-214): new content leaves the other features and ores
    // where they were.
    for (const QcFeatureDefinition &definition : content.worldgen().features()) {
        const quint64 salt = qcNameSalt(definition.name);
        if (definition.type == QcFeatureDefinition::Type::Pool) {
            if (const std::optional<Pool> pool = loader.pool(definition, qcMixSeed(seed, salt + 3))) {
                pools.append(*pool);
            }
        }
        Feature feature = loader.feature(definition, qcMixSeed(seed, salt + 2));
        feature.seed = qcMixSeed(seed, salt + 1);
        features.append(feature);
    }

    coldEdges = coldEdgesOf(loader, terrain.coldEdges, water);
    for (const QcBiomeDefinition &definition : content.worldgen().biomes()) {
        Biome biome = loader.biome(definition, stone, water);
        biome.elsewhere = isElsewhere(definition);
        // With freezing by temperature the water of every biome may freeze where its column is cold
        // enough (decision E-858); a biome's own frozenWater names the block, the others take the ice.
        biome.frozenWater = coldEdges.byTemperature && biome.frozenWater == water ? coldEdges.ice : biome.frozenWater;
        BiomeVegetation vegetation = loader.vegetation(definition, seed);
        for (auto &[feature, density] : vegetation.scattered) {
            biome.features.append({static_cast<int>(features.size()), density});
            features.append(std::move(feature));
        }
        for (std::size_t layer = 0; layer < vegetation.patches.size(); ++layer) {
            maxPatchChance[layer] = std::max(maxPatchChance[layer], vegetation.patches[layer].patches.chance);
        }
        biome.patches = std::move(vegetation.patches);
        maxGiantChance = std::max(maxGiantChance, cellChanceOf(biome.giants));
        anyOverhangs = anyOverhangs || biome.overhang > 0;
        anyRidges = anyRidges || biome.ridges > 0.0;
        anyTerraces = anyTerraces || biome.terraceHeight > 0;
        // River biomes take no part in the climate's choice, their rarity included.
        anyRare = anyRare || (biome.byClimate() && biome.rarity > 0.0);
        loader.warnRiverFields(definition);
        loader.warnSharedClimate(biomes, biome);
        biomes.append(biome);
    }
    if (biomes.isEmpty()) {
        biomes.append(fallbackBiome(stone));
        loader.warn(u"No biomes defined; using a stone fallback"_s);
    }
    biomes = loader.withKinds(std::move(biomes), terrain);
    // Deltas need rivers and a delta biome.
    deltas = rivers && terrain.deltas && std::ranges::any_of(biomes, &Biome::delta);
    deltaShare = terrain.deltaShare;
    if (std::ranges::none_of(biomes, [](const Biome &biome) { return biome.byClimate() && biome.rarity <= 0.0; })) {
        // Outside the rarity spots no biome would have any weight; the terrain falls back to the
        // nearest biome (decision E-815).
        loader.warn(u"Every biome has a rarity; outside the rare spots the nearest biome is used"_s);
    }

    setVersion(QcGeneratorVersion::current);
    waterKinds = waterKindsOf(biomes, water, coldEdges.ice);
    loader.warnUnknownBiome(biomes, terrain.vegetationBiome);

    ores = oresOf(loader, content, stone, seed);
    warnings = loader.takeWarnings();
}

void QcTerrainDefinitions::setVersion(int version)
{
    // Wide trees come with the biomes of version 4 (decision E-1490): an older version asks no
    // column for them.
    maxWideChance = 0.0;
    for (Biome &biome : biomes) {
        biome.inVersion = biome.knownIn(version);
        if (biome.inVersion) {
            maxWideChance = std::max(maxWideChance, cellChanceOf(biome.wideTrees));
        }
    }
    naturalGround = naturalGroundOf(biomes, stone, water);
}
