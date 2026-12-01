// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/caves/QcDripstoneCaves.h"

#include "common/blockrules/QcDripstoneRules.h"
#include "common/content/registry/QcContentRegistry.h"
#include "worldgen/caves/QcCaveBiomes.h"
#include "worldgen/caves/QcDripstoneCluster.h"
#include "worldgen/caves/QcDripstonePatch.h"
#include "worldgen/caves/QcFeatureRandom.h"
#include "worldgen/caves/QcLargeDripstone.h"
#include "worldgen/terrain/QcNoise.h"
#include "worldgen/terrain/QcTerrainColumnGrid.h"

#include <cstddef>
#include <optional>

namespace {

using QcDripstoneRules::Thickness;

// Tries per chunk of the role model's placed features, scaled by the share of its height range
// (-64 to 256) the world's 0 to 255 has (255 / 320), so as many fall into each block of cave.
// \qcshared
constexpr int minLargeTries = 8;
constexpr int maxLargeTries = 38;
constexpr int minClusterTries = 38;
constexpr int maxClusterTries = 77;
constexpr int minPatchTries = 153;
constexpr int maxPatchTries = 204;
// Spikes of one try of the pointed dripstone, and how far they lie from it (random_offset).
// \qcshared
constexpr int minPatchSpikes = 1;
constexpr int maxPatchSpikes = 5;
constexpr double spreadDeviation = 3.0;
constexpr int spreadReach = 10;
constexpr double riseDeviation = 0.6;
constexpr int riseReach = 2;

QcDripstoneCanvas::Blocks blocksOf(const QcContentRegistry &content, const QcCaveBiomeDefinition &cave)
{
    const QcTerrainSettings &terrain = content.worldgen().terrainSettings();
    const auto block = [&content](const QString &name) { return name.isEmpty() ? qcAirBlockId : content.blockId(name).value_or(qcAirBlockId); };
    QcDripstoneCanvas::Blocks blocks;
    blocks.dripstone = block(cave.dripstone.block);
    blocks.water = block(terrain.waterBlock);
    blocks.lava = block(terrain.caveLiquidBlock);
    blocks.stone = QSet<QString>(cave.replaces.cbegin(), cave.replaces.cend());

    const QcBlockId pointed = block(cave.dripstone.pointed);
    if (pointed == qcAirBlockId || !QcDripstoneRules::isSpike(content, pointed)) {
        return blocks;
    }
    for (std::size_t thickness = 0; thickness < blocks.spikes[0].size(); ++thickness) {
        blocks.spikes[0][thickness] = QcDripstoneRules::spikeState(content, pointed, QcBlockFace::Up, static_cast<Thickness>(thickness));
        blocks.spikes[1][thickness] = QcDripstoneRules::spikeState(content, pointed, QcBlockFace::Down, static_cast<Thickness>(thickness));
    }
    return blocks;
}

// A random local cell of the chunk over the whole height.
QcBlockPos randomCell(QcFeatureRandom &random)
{
    const int x = random.between(0, QcWorld::chunkSize - 1);
    const int z = random.between(0, QcWorld::chunkSize - 1);
    return {x, random.between(0, QcWorld::worldHeight - 1), z};
}

} // namespace

QcDripstoneCaves::QcDripstoneCaves(const QcContentRegistry &content, const QcCaveBiomes &biomes, quint64 seed)
    : m_content(content)
    , m_caveBiomes(biomes)
    , m_seed(qcMixSeed(seed, 1518))
{
    const QList<QcBiomeDefinition> &definitions = content.worldgen().biomes();
    for (qsizetype i = 0; i < definitions.size(); ++i) {
        const QcCaveBiomeDefinition &cave = definitions[i].cave;
        if (!cave.cave || cave.dripstone.block.isEmpty()) {
            continue;
        }
        Biome biome{static_cast<int>(i), blocksOf(content, cave)};
        if (biome.blocks.dripstone != qcAirBlockId && biome.blocks.spikes[0][0] != qcAirBlockId) {
            m_biomes.append(biome);
        }
    }
}

bool QcDripstoneCaves::mayHold(const QcChunk &chunk, const QcTerrainColumnGrid &columns) const
{
    const int baseX = chunk.pos().x * QcWorld::chunkSize;
    const int baseZ = chunk.pos().z * QcWorld::chunkSize;
    for (int lz = 0; lz < QcWorld::chunkSize; ++lz) {
        for (int lx = 0; lx < QcWorld::chunkSize; ++lx) {
            const QcCaveBiomes::Band band = m_caveBiomes.band(columns.at(baseX + lx, baseZ + lz));
            if (band.top >= band.bottom) {
                return true;
            }
        }
    }
    return false;
}

bool QcDripstoneCaves::inBiome(const Biome &biome, QcChunkPos pos, QcBlockPos at, const QcDripstoneCanvas &canvas,
                               const QcTerrainColumnGrid &columns) const
{
    if (!canvas.contains(at)) {
        return false;
    }
    const QcTerrainColumn &column = columns.at(pos.x * QcWorld::chunkSize + at.x, pos.z * QcWorld::chunkSize + at.z);
    return m_caveBiomes.at(column, at.y) == biome.index;
}

void QcDripstoneCaves::build(QcChunk &chunk, const QcTerrainColumnGrid &columns) const
{
    if (m_biomes.isEmpty() || !mayHold(chunk, columns)) {
        return;
    }
    for (const Biome &biome : m_biomes) {
        grow(chunk, biome, columns);
    }
}

void QcDripstoneCaves::grow(QcChunk &chunk, const Biome &biome, const QcTerrainColumnGrid &columns) const
{
    const QcChunkPos pos = chunk.pos();
    QcDripstoneCanvas canvas(chunk, m_content, biome.blocks, columns);
    const quint64 seed = qcMixSeed(qcMixSeed(m_seed, static_cast<quint32>(biome.index)), static_cast<quint32>(pos.x));
    QcFeatureRandom random(qcMixSeed(seed, static_cast<quint32>(pos.z)));
    // Each feature's tries in the order of the role model: the large dripstone first.
    const auto tries = [&](int least, int most, bool (*place)(QcDripstoneCanvas &, QcBlockPos, QcFeatureRandom &)) {
        const int count = random.between(least, most);
        for (int attempt = 0; attempt < count; ++attempt) {
            const QcBlockPos at = randomCell(random);
            if (canvas.isOpen(at) && inBiome(biome, pos, at, canvas, columns)) {
                place(canvas, at, random);
            }
        }
    };
    tries(minLargeTries, maxLargeTries, QcLargeDripstone::place);
    tries(minClusterTries, maxClusterTries, QcDripstoneCluster::place);

    const int patchTries = random.between(minPatchTries, maxPatchTries);
    for (int attempt = 0; attempt < patchTries; ++attempt) {
        const QcBlockPos from = randomCell(random);
        const int spikes = random.between(minPatchSpikes, maxPatchSpikes);
        for (int spike = 0; spike < spikes; ++spike) {
            const int dx = random.clampedNormalInt(0.0, spreadDeviation, -spreadReach, spreadReach);
            const int dz = random.clampedNormalInt(0.0, spreadDeviation, -spreadReach, spreadReach);
            const QcBlockPos at = from.offset(dx, random.clampedNormalInt(0.0, riseDeviation, -riseReach, riseReach), dz);
            if (canvas.isOpen(at) && inBiome(biome, pos, at, canvas, columns)) {
                QcDripstonePatch::place(canvas, at, random);
            }
        }
    }
}

void QcDripstoneCaves::settle(QcChunk &chunk, const QcTerrainColumnGrid &columns) const
{
    if (m_biomes.isEmpty() || !mayHold(chunk, columns)) {
        return;
    }
    for (int z = 0; z < QcWorld::chunkSize; ++z) {
        for (int x = 0; x < QcWorld::chunkSize; ++x) {
            settleColumn(chunk, x, z);
        }
    }
}

void QcDripstoneCaves::settleColumn(QcChunk &chunk, int x, int z) const
{
    int y = 1;
    while (y < QcWorld::worldHeight - 1) {
        const std::optional<QcBlockFace> towards = QcDripstoneRules::direction(m_content, chunk.block(x, y, z));
        if (!towards) {
            ++y;
            continue;
        }

        int top = y;
        while (top + 1 < QcWorld::worldHeight - 1 && QcDripstoneRules::direction(m_content, chunk.block(x, top + 1, z)) == towards) {
            ++top;
        }
        settleRun(chunk, {x, z, y, top, *towards});
        y = top + 1;
    }
}

void QcDripstoneCaves::settleRun(QcChunk &chunk, const Run &run) const
{
    const bool up = run.towards == QcBlockFace::Up;
    const int behind = up ? run.bottom - 1 : run.top + 1;
    if (!m_content.block(chunk.block(run.x, behind, run.z)).solid) {
        for (int y = run.bottom; y <= run.top; ++y) {
            chunk.setBlock(run.x, y, run.z, qcAirBlockId);
        }
        return;
    }

    // A merged tip needs the other spike's tip ahead; a cut run ends in a new tip.
    const int tipY = up ? run.top : run.bottom;
    const QcBlockId tip = chunk.block(run.x, tipY, run.z);
    const std::optional<QcBlockFace> ahead = QcDripstoneRules::direction(m_content, chunk.block(run.x, up ? tipY + 1 : tipY - 1, run.z));
    const bool merged = ahead && *ahead != run.towards;
    if (QcDripstoneRules::isTip(m_content, tip, run.towards, merged)) {
        return;
    }
    const int length = run.top - run.bottom + 1;
    for (int index = 0; index < length; ++index) {
        Thickness thickness = Thickness::Middle;
        if (index == length - 1) {
            thickness = merged ? Thickness::TipMerge : Thickness::Tip;
        } else if (index == length - 2) {
            thickness = Thickness::Frustum;
        } else if (index == 0) {
            thickness = Thickness::Base;
        }
        const int y = up ? run.bottom + index : run.top - index;
        chunk.setBlock(run.x, y, run.z, QcDripstoneRules::spikeState(m_content, tip, run.towards, thickness));
    }
}
