// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/caves/QcCaveDecorator.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/world/QcChunk.h"
#include "worldgen/terrain/QcTerrainColumnGrid.h"

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace {

// The salts of the random values of a cell, one per decision.
enum class Salt : int { FloorPlant = 1, FloorRoll, CeilingDeep, CeilingPlant, CeilingRoll, VineChance, VineLength, VineLit, ClayDeep, ClayPlant, ClayRoll, Facing };
// Returns \a seed with \a salt mixed in.
[[nodiscard]] constexpr quint64 salted(quint64 seed, Salt salt)
{
    return seed + static_cast<quint64>(salt);
}

// The patches of the covers are about this many blocks across and this many high.
constexpr double patchWidth = 7.0;
constexpr double patchHeight = 5.0;
// Dry clay grows dripleaves half as often as a pool (the role model's 0.05 and 0.1).
constexpr double dryClayPlants = 0.5;
// A ceiling cover is one block deep, two with this chance (the role model's depth 1 to 2).
constexpr double ceilingDeepChance = 0.5;

} // namespace

QcCaveDecorator::QcCaveDecorator(const QcContentRegistry &content, const QcCaveBiomes &biomes, quint64 seed)
    : m_content(content)
    , m_biomes(biomes)
    , m_seed(qcMixSeed(seed, 0xCA7E))
    , m_floorNoise(qcMixSeed(seed, 0xCA71))
    , m_ceilingNoise(qcMixSeed(seed, 0xCA72))
    , m_clayNoise(qcMixSeed(seed, 0xCA73))
    , m_poolNoise(qcMixSeed(seed, 0xCA74))
    , m_lichen(content, seed)
{
    const QList<QcBiomeDefinition> &definitions = content.worldgen().biomes();
    for (qsizetype i = 0; i < definitions.size(); ++i) {
        if (definitions[i].cave.cave) {
            m_resolved.insert(static_cast<int>(i), biomeOf(definitions[i].cave));
        }
    }
}

QcCaveDecorator::Plants QcCaveDecorator::plantsOf(const QcVegetationLayer &layer) const
{
    Plants plants;
    plants.density = layer.density;
    for (const QcWeightedBlockName &plant : layer.plants) {
        if (const std::optional<QcBlockId> block = m_content.blockId(plant.block)) {
            plants.plants.append({*block, plant.weight});
            plants.total += plant.weight;
        }
    }
    return plants;
}

QcCaveDecorator::Biome QcCaveDecorator::biomeOf(const QcCaveBiomeDefinition &cave) const
{
    const auto block = [this](const QString &name) { return name.isEmpty() ? qcAirBlockId : m_content.blockId(name).value_or(qcAirBlockId); };
    Biome biome;
    for (const QString &name : cave.replaces) {
        if (block(name) != qcAirBlockId) {
            biome.replaces.insert(block(name));
        }
    }
    biome.floor = block(cave.floor.block);
    biome.floorCover = cave.floor.cover;
    biome.floorPlants = plantsOf(cave.floor.plants);
    biome.ceiling = block(cave.ceiling.block);
    biome.ceilingCover = cave.ceiling.cover;
    biome.ceilingPlants = plantsOf(cave.ceiling.plants);
    biome.vine = block(cave.hanging.block);
    biome.litVine = block(cave.hanging.lit);
    biome.vineCeiling = block(cave.hanging.ceiling);
    biome.vineChance = cave.hanging.chance;
    biome.litChance = cave.hanging.litChance;
    biome.lengths = cave.hanging.lengths;
    biome.clay = block(cave.pools.block);
    biome.liquid = block(cave.pools.liquid);
    biome.clayCover = cave.pools.cover;
    biome.poolShare = cave.pools.pools;
    biome.clayDepth = cave.pools.depth;
    biome.clayPlants = plantsOf(cave.pools.plants);
    return biome;
}

bool QcCaveDecorator::covered(const QcNoise &noise, double cover, const Cell &cell) const
{
    // The noise spread over about [0, 1]: a cover takes the cells below its share.
    const double value = noise.fractal3(cell.x / patchWidth, cell.y / patchHeight, cell.z / patchWidth, 2);
    return std::clamp(0.5 + 1.25 * value, 0.0, 1.0) < cover;
}

void QcCaveDecorator::decorate(QcChunk &chunk, const QcTerrainColumnGrid &columns) const
{
    // The lichen first, as the role model's underground decoration before its vegetation.
    m_lichen.place(chunk, columns);
    if (m_resolved.isEmpty() || !m_biomes.any()) {
        return;
    }
    const int baseX = chunk.pos().x * QcWorld::chunkSize;
    const int baseZ = chunk.pos().z * QcWorld::chunkSize;
    for (int lz = 0; lz < QcWorld::chunkSize; ++lz) {
        for (int lx = 0; lx < QcWorld::chunkSize; ++lx) {
            decorateColumn(chunk, columns.at(baseX + lx, baseZ + lz), lx, lz);
        }
    }
}

void QcCaveDecorator::decorateColumn(QcChunk &chunk, const QcTerrainColumn &column, int lx, int lz) const
{
    const int x = chunk.pos().x * QcWorld::chunkSize + lx;
    const int z = chunk.pos().z * QcWorld::chunkSize + lz;
    const QcCaveBiomes::Band band = m_biomes.band(column);
    // The cells of the caves, below the ground of the surface.
    const int top = std::min({band.top, column.height - 2, QcWorld::worldHeight - 3});
    for (int y = std::max(band.bottom, 2); y <= top; ++y) {
        const int index = chunk.block(lx, y, lz) == qcAirBlockId ? m_biomes.at(column, y) : -1;
        const auto biome = m_resolved.constFind(index);
        if (biome == m_resolved.constEnd()) {
            continue;
        }
        const Cell cell{lx, y, lz, x, z};
        if (biome->replaces.contains(chunk.block(lx, y - 1, lz))) {
            decorateFloor(chunk, *biome, cell);
        }
        if (biome->replaces.contains(chunk.block(lx, y + 1, lz))) {
            decorateCeiling(chunk, *biome, cell);
        }
    }
}

void QcCaveDecorator::decorateFloor(QcChunk &chunk, const Biome &biome, const Cell &cell) const
{
    if (biome.clay != qcAirBlockId && covered(m_clayNoise, biome.clayCover, cell)) {
        layClay(chunk, biome, cell);
        return;
    }
    if (biome.floor == qcAirBlockId || !covered(m_floorNoise, biome.floorCover, cell)) {
        return;
    }

    chunk.setBlock(cell.lx, cell.y - 1, cell.lz, biome.floor);
    if (qcPositionRandom(salted(m_seed, Salt::FloorPlant), cell.x, cell.y, cell.z) < biome.floorPlants.density) {
        placePlant(chunk, biome.floorPlants, cell, qcPositionRandom(salted(m_seed, Salt::FloorRoll), cell.x, cell.y, cell.z));
    }
}

bool QcCaveDecorator::walledIn(const QcChunk &chunk, const Cell &cell) const
{
    // A pool cell keeps off the chunk's border, so its walls are known here.
    if (cell.lx < 1 || cell.lx > QcWorld::chunkSize - 2 || cell.lz < 1 || cell.lz > QcWorld::chunkSize - 2) {
        return false;
    }
    static constexpr std::array<std::pair<int, int>, 4> sides{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
    return std::ranges::all_of(sides, [&](std::pair<int, int> side) {
        const QcBlockDefinition &wall = m_content.block(chunk.block(cell.lx + side.first, cell.y - 1, cell.lz + side.second));
        return wall.opaque || wall.isWater();
    });
}

void QcCaveDecorator::layClay(QcChunk &chunk, const Biome &biome, const Cell &cell) const
{
    // The patch reaches `clayDepth` blocks into the floor, its bottom block by chance.
    for (int depth = 1; depth <= biome.clayDepth && cell.y - depth > 0; ++depth) {
        const bool last = depth == biome.clayDepth;
        if (!biome.replaces.contains(chunk.block(cell.lx, cell.y - depth, cell.lz))
            || (last && qcPositionRandom(salted(m_seed, Salt::ClayDeep), cell.x, cell.y, cell.z) >= 0.8)) {
            break;
        }
        chunk.setBlock(cell.lx, cell.y - depth, cell.lz, biome.clay);
    }

    // A pool: the top of the patch walled in by the patch and rock becomes the liquid.
    const bool pool = biome.liquid != qcAirBlockId && covered(m_poolNoise, biome.poolShare, cell) && walledIn(chunk, cell)
                      && chunk.block(cell.lx, cell.y - 2, cell.lz) == biome.clay;
    if (pool) {
        chunk.setBlock(cell.lx, cell.y - 1, cell.lz, biome.liquid);
    }
    const double chance = biome.clayPlants.density * (pool ? 1.0 : dryClayPlants);
    if (qcPositionRandom(salted(m_seed, Salt::ClayPlant), cell.x, cell.y, cell.z) < chance) {
        const Cell plant = pool ? Cell{cell.lx, cell.y - 1, cell.lz, cell.x, cell.z} : cell;
        placePlant(chunk, biome.clayPlants, plant, qcPositionRandom(salted(m_seed, Salt::ClayRoll), cell.x, cell.y, cell.z));
    }
}

void QcCaveDecorator::decorateCeiling(QcChunk &chunk, const Biome &biome, const Cell &cell) const
{
    if (biome.ceiling != qcAirBlockId && covered(m_ceilingNoise, biome.ceilingCover, cell)) {
        chunk.setBlock(cell.lx, cell.y + 1, cell.lz, biome.ceiling);
        const bool deep = qcPositionRandom(salted(m_seed, Salt::CeilingDeep), cell.x, cell.y, cell.z) < ceilingDeepChance;
        if (deep && biome.replaces.contains(chunk.block(cell.lx, cell.y + 2, cell.lz))) {
            chunk.setBlock(cell.lx, cell.y + 2, cell.lz, biome.ceiling);
        }
    }

    const bool vineCeiling = biome.vineCeiling == qcAirBlockId || chunk.block(cell.lx, cell.y + 1, cell.lz) == biome.vineCeiling;
    if (biome.vine != qcAirBlockId && vineCeiling && qcPositionRandom(salted(m_seed, Salt::VineChance), cell.x, cell.y, cell.z) < biome.vineChance) {
        hangVine(chunk, biome, cell);
        return;
    }
    if (qcPositionRandom(salted(m_seed, Salt::CeilingPlant), cell.x, cell.y, cell.z) < biome.ceilingPlants.density) {
        placePlant(chunk, biome.ceilingPlants, cell, qcPositionRandom(salted(m_seed, Salt::CeilingRoll), cell.x, cell.y, cell.z));
    }
}

void QcCaveDecorator::hangVine(QcChunk &chunk, const Biome &biome, const Cell &cell) const
{
    // The length: one of the weighted ranges, drawn evenly in it.
    int total = 0;
    for (const QcCaveHanging::Length &length : biome.lengths) {
        total += length.weight;
    }
    const double roll = qcPositionRandom(salted(m_seed, Salt::VineLength), cell.x, cell.y, cell.z);
    double left = roll * total;
    int length = 1;
    for (const QcCaveHanging::Length &range : biome.lengths) {
        left -= range.weight;
        if (left < 0.0) {
            const double within = (left + range.weight) / range.weight;
            length = range.min + std::min(range.max - range.min, static_cast<int>(within * (range.max - range.min + 1)));
            break;
        }
    }

    for (int i = 0; i < length && cell.y - i > 1 && chunk.block(cell.lx, cell.y - i, cell.lz) == qcAirBlockId; ++i) {
        const bool lit = qcPositionRandom(salted(m_seed, Salt::VineLit), cell.x, cell.y - i, cell.z) < biome.litChance;
        chunk.setBlock(cell.lx, cell.y - i, cell.lz, lit ? biome.litVine : biome.vine);
    }
}

void QcCaveDecorator::placePlant(QcChunk &chunk, const Plants &plants, const Cell &cell, double roll) const
{
    QcBlockId plant = qcAirBlockId;
    double left = roll * plants.total;
    for (const auto &[block, weight] : plants.plants) {
        left -= weight;
        if (left < 0.0) {
            plant = block;
            break;
        }
    }
    if (plant == qcAirBlockId) {
        return;
    }

    static constexpr std::array<QStringView, 4> sides{u"north", u"east", u"south", u"west"};
    const auto side = static_cast<std::size_t>(qcPositionRandom(salted(m_seed, Salt::Facing), cell.x, cell.y, cell.z) * 4.0) % 4;
    const QString facing = sides[side].toString();
    const QcBlockDefinition &definition = m_content.block(plant);
    if (definition.cavePlant.dripleaf.isHead()) {
        placeColumnPlant(chunk, plant, cell, facing);
        return;
    }
    if (definition.door) {
        if (chunk.block(cell.lx, cell.y + 1, cell.lz) == qcAirBlockId) {
            const QcBlockId lower = m_content.withProperty(m_content.withProperty(plant, u"facing"_s, facing), u"half"_s, u"bottom"_s);
            chunk.setBlock(cell.lx, cell.y, cell.lz, lower);
            chunk.setBlock(cell.lx, cell.y + 1, cell.lz, m_content.withProperty(lower, u"half"_s, u"top"_s));
        }
        return;
    }
    chunk.setBlock(cell.lx, cell.y, cell.lz, plant);
}

void QcCaveDecorator::placeColumnPlant(QcChunk &chunk, QcBlockId head, const Cell &cell, const QString &facing) const
{
    // A big dripleaf: one to five blocks tall (the role model's 0 to 4 stems under the head) as far
    // as there is room above its cell.
    const std::optional<QcBlockId> stem = m_content.blockId(m_content.block(head).cavePlant.dripleaf.stem);
    const int wanted = 1 + static_cast<int>(qcPositionRandom(salted(m_seed, Salt::Facing) + 1, cell.x, cell.y, cell.z) * 5.0);
    int height = 1;
    while (height < wanted && cell.y + height < QcWorld::worldHeight - 1 && chunk.block(cell.lx, cell.y + height, cell.lz) == qcAirBlockId) {
        ++height;
    }
    for (int dy = 0; dy + 1 < height && stem; ++dy) {
        chunk.setBlock(cell.lx, cell.y + dy, cell.lz, m_content.withProperty(*stem, u"facing"_s, facing));
    }
    chunk.setBlock(cell.lx, cell.y + height - 1, cell.lz, m_content.withProperty(head, u"facing"_s, facing));
}
