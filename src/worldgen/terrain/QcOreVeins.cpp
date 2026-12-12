// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/terrain/QcOreVeins.h"

#include "common/world/QcGeneratorVersion.h"
#include "worldgen/terrain/QcNoise.h"
#include "worldgen/terrain/QcTerrainColumnGrid.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace QcOreVeins {

namespace {

// The height of a vein's first cell for the random value `random` in [0, 1): even between the
// ore's heights, or from a triangle over them with its tip at the peak (inverse of its
// distribution function).
int startHeight(const QcTerrainDefinitions::Ore &ore, double random)
{
    if (ore.peakY < 0) {
        return ore.minY + static_cast<int>(random * (ore.maxY - ore.minY + 1));
    }

    const double low = ore.minY;
    const double high = ore.maxY + 1.0;
    const double peak = ore.peakY + 0.5;
    const double below = (peak - low) / (high - low);
    const double y = random < below ? low + std::sqrt(random * (high - low) * (peak - low))
                                    : high - std::sqrt((1.0 - random) * (high - low) * (high - peak));
    return std::clamp(static_cast<int>(std::floor(y)), ore.minY, ore.maxY);
}

} // namespace

Vein grown(const QcTerrainDefinitions::Ore &ore, int vein, QcChunkPos pos)
{
    static constexpr std::array<std::array<int, 3>, 6> directions{{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}};
    const auto random = [&](int salt) { return qcPositionRandom(ore.seed, pos.x, vein * 1024 + salt, pos.z); };

    Vein cells;
    cells.append({static_cast<int>(random(0) * QcWorld::chunkSize), startHeight(ore, random(1)), static_cast<int>(random(2) * QcWorld::chunkSize)});
    for (int step = 1, tries = 0; step < ore.veinSize && tries < 4 * ore.veinSize; ++tries) {
        const QcBlockPos from = cells[static_cast<qsizetype>(random(3 + tries * 2) * static_cast<double>(cells.size()))];
        const auto &direction = directions[static_cast<std::size_t>(random(4 + tries * 2) * 6.0)];
        const QcBlockPos next{from.x + direction[0], from.y + direction[1], from.z + direction[2]};
        if (next.x < 0 || next.x >= QcWorld::chunkSize || next.z < 0 || next.z >= QcWorld::chunkSize || next.y < ore.minY
            || next.y > ore.maxY || cells.contains(next)) {
            continue;
        }
        cells.append(next);
        ++step;
    }
    return cells;
}

namespace {

// Whether a face of the chunk-local `cell` inside the chunk touches air.
bool touchesAir(const QcChunk &chunk, QcBlockPos cell)
{
    static constexpr std::array<std::array<int, 3>, 6> faces{{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}};
    for (const auto &face : faces) {
        const int x = cell.x + face[0];
        const int y = cell.y + face[1];
        const int z = cell.z + face[2];
        const bool inside = x >= 0 && x < QcWorld::chunkSize && z >= 0 && z < QcWorld::chunkSize && y >= 0 && y < QcWorld::worldHeight;
        if (inside && chunk.block(x, y, z) == qcAirBlockId) {
            return true;
        }
    }
    return false;
}

// Whether a vein leaves out the chunk-local `cell`: next to air, always when the ore is hidden, else
// with its share `discardOnAir` by position (decision E-1488).
bool discards(const QcChunk &chunk, const QcTerrainDefinitions::Ore &ore, QcBlockPos cell)
{
    if ((!ore.hidden && ore.discardOnAir <= 0.0) || !touchesAir(chunk, cell)) {
        return false;
    }
    if (ore.hidden) {
        return true;
    }
    const int x = chunk.pos().blockX() + cell.x;
    const int z = chunk.pos().blockZ() + cell.z;
    return qcPositionRandom(qcMixSeed(ore.seed, 0xd15c), x, cell.y, z) < ore.discardOnAir;
}

// Whether the chunk `pos` gets the ore's veins: one chunk in about `rarity` (decision E-1488).
bool chunkGets(const QcTerrainDefinitions::Ore &ore, QcChunkPos pos)
{
    return ore.rarity <= 1 || qcPositionRandom(qcMixSeed(ore.seed, 0x4a7e), pos.x, 0, pos.z) * ore.rarity < 1.0;
}

// The block the ore puts into a cell holding `rock`; air where it leaves the cell alone (an ore
// block is never air, QcTerrainDefinitions).
QcBlockId oreFor(const QcTerrainDefinitions::Ore &ore, QcBlockId rock)
{
    if (rock == ore.replaces) {
        return ore.block;
    }
    return ore.inDeepslate != qcAirBlockId && rock == ore.deepRock ? ore.inDeepslate : qcAirBlockId;
}

} // namespace

void place(QcChunk &chunk, const QcTerrainDefinitions::Ore &ore, const Vein &cells)
{
    for (const QcBlockPos &cell : cells) {
        if (cell.y < 0 || cell.y >= QcWorld::worldHeight) {
            continue;
        }
        const QcBlockId block = oreFor(ore, chunk.block(cell.x, cell.y, cell.z));
        if (block != qcAirBlockId && !discards(chunk, ore, cell)) {
            chunk.setBlock(cell.x, cell.y, cell.z, block);
        }
    }
}

void placeAll(QcChunk &chunk, const QList<QcTerrainDefinitions::Ore> &ores, const QcTerrainColumnGrid &columns, int version)
{
    const QcChunkPos pos = chunk.pos();
    for (const QcTerrainDefinitions::Ore &ore : ores) {
        if (!QcGeneratorVersion::inRange(version, ore.firstVersion, ore.lastVersion) || !chunkGets(ore, pos)) {
            continue;
        }
        for (int vein = 0; vein < ore.veins; ++vein) {
            const Vein cells = grown(ore, vein, pos);
            const int startBiome = columns.at(pos.x * QcWorld::chunkSize + cells.first().x, pos.z * QcWorld::chunkSize + cells.first().z).biome;
            if (ore.biomes.isEmpty() || ore.biomes.contains(startBiome)) {
                place(chunk, ore, cells);
            }
        }
    }
}

} // namespace QcOreVeins
