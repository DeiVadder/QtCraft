// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndPillars.h"

#include "common/core/QcWorldConstants.h"
#include "worldgen/end/QcEndBlocks.h"
#include "worldgen/terrain/QcNoise.h"

#include <QHash>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>
#include <tuple>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

// The places of the pillars on the circle, as the role model rounds 42 · cos and 42 · sin of
// 36° steps down (written out, so that no platform's rounding of sine and cosine moves a pillar).
constexpr std::array<std::pair<int, int>, QcEndPillars::count> places{{{42, 0},
                                                                       {33, 24},
                                                                       {12, 39},
                                                                       {-13, 39},
                                                                       {-34, 24},
                                                                       {-42, -1},
                                                                       {-34, -25},
                                                                       {-13, -40},
                                                                       {12, -40},
                                                                       {33, -25}}};

// Above this height the box around a pillar is cleared up to ten above its top.
constexpr int clearedAbove = 65;
// How far above its top the box around a pillar is cleared.
constexpr int clearedHeadroom = 10;
// The cage: five by five columns around the middle, four layers from the top of the pillar, the
// highest one closed. \qcshared
constexpr int cageReach = 2;
constexpr int cageLayers = 4;

// The size ranks 0 to 9, shuffled over the places by `seed`.
std::array<int, QcEndPillars::count> shuffledRanks(quint64 seed)
{
    std::array<int, QcEndPillars::count> ranks{};
    for (int i = 0; i < QcEndPillars::count; ++i) {
        ranks[static_cast<std::size_t>(i)] = i;
    }
    for (int i = QcEndPillars::count - 1; i > 0; --i) {
        const auto j = static_cast<std::size_t>(qcMixSeed(seed, static_cast<quint64>(i)) % static_cast<quint64>(i + 1));
        std::swap(ranks[static_cast<std::size_t>(i)], ranks[j]);
    }
    return ranks;
}

bool inCage(int dx, int dy, int dz)
{
    const bool inBox = std::abs(dx) <= cageReach && std::abs(dz) <= cageReach && dy >= 0 && dy < cageLayers;
    return inBox && (std::abs(dx) == cageReach || std::abs(dz) == cageReach || dy == cageLayers - 1);
}

// Where a pillar's blocks go: into a chunk or into a list.
using Put = std::function<void(QcBlockPos, QcBlockId)>;

// Sets the block of the world cell `at` when it lies in `chunk`.
void setIn(QcChunk &chunk, QcBlockPos at, QcBlockId block)
{
    const int localX = at.x - chunk.pos().x * QcWorld::chunkSize;
    const int localZ = at.z - chunk.pos().z * QcWorld::chunkSize;
    if (localX >= 0 && localX < QcWorld::chunkSize && localZ >= 0 && localZ < QcWorld::chunkSize && at.y >= 0 && at.y < QcWorld::worldHeight) {
        chunk.setBlock(localX, at.y, localZ, block);
    }
}

// One column of a pillar's box at `foot`: obsidian below `solidHeight`, air above the cleared
// height up to `top`.
void buildColumn(const Put &put, QcBlockPos foot, int solidHeight, int top, QcBlockId obsidian)
{
    for (int y = 0; y <= top; ++y) {
        if (y < solidHeight) {
            put({foot.x, y, foot.z}, obsidian);
        } else if (y > clearedAbove) {
            put({foot.x, y, foot.z}, qcAirBlockId);
        }
    }
}

// The obsidian of `pillar` and the cleared room around and above it.
void buildBody(const Put &put, const QcEndPillar &pillar, QcBlockId obsidian)
{
    const int top = std::min(pillar.height + clearedHeadroom, QcWorld::worldHeight - 1);
    for (int dx = -pillar.radius; dx <= pillar.radius; ++dx) {
        for (int dz = -pillar.radius; dz <= pillar.radius; ++dz) {
            const bool inside = dx * dx + dz * dz <= pillar.radius * pillar.radius + 1;
            buildColumn(put, {pillar.x + dx, 0, pillar.z + dz}, inside ? pillar.height : 0, top, obsidian);
        }
    }
}

// The iron bars around the top of `pillar`, each joined to the bars beside it.
void buildCage(const Put &put, const QcEndPillar &pillar, const QcEndBlocks &blocks)
{
    // One index runs through the box layer by layer, row by row.
    constexpr int side = 2 * cageReach + 1;
    for (int i = 0; i < cageLayers * side * side; ++i) {
        const int dy = i / (side * side);
        const int dx = (i / side) % side - cageReach;
        const int dz = i % side - cageReach;
        if (inCage(dx, dy, dz)) {
            const QcBlockId bars = blocks.bars(inCage(dx, dy, dz - 1), inCage(dx + 1, dy, dz), inCage(dx, dy, dz + 1), inCage(dx - 1, dy, dz));
            put({pillar.x + dx, pillar.height + dy, pillar.z + dz}, bars);
        }
    }
}

// The whole of `pillar` with `blocks`: its body, its cage and the seat of its crystal.
void buildPillar(const Put &put, const QcEndPillar &pillar, const QcEndBlocks &blocks)
{
    buildBody(put, pillar, blocks.pillar());
    if (pillar.caged) {
        buildCage(put, pillar, blocks);
    }
    put({pillar.x, pillar.height, pillar.z}, blocks.bedrock());
}

} // namespace

QcEndPillars::QcEndPillars(quint64 seed)
{
    const std::array<int, count> ranks = shuffledRanks(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_pillars"_s)));
    for (std::size_t i = 0; i < places.size(); ++i) {
        const int rank = ranks[i];
        m_pillars.append({places[i].first, places[i].second, 2 + rank / 3, lowestHeight + heightStep * rank, rank == 1 || rank == 2});
    }
}

QList<QcBlockPos> QcEndPillars::crystals() const
{
    QList<QcBlockPos> crystals;
    for (const QcEndPillar &pillar : m_pillars) {
        crystals.append(pillar.crystal());
    }
    return crystals;
}

void QcEndPillars::build(QcChunk &chunk, const QcEndBlocks &blocks) const
{
    const int minX = chunk.pos().x * QcWorld::chunkSize;
    const int minZ = chunk.pos().z * QcWorld::chunkSize;
    const QcXzRect area{minX, minZ, minX + QcWorld::chunkSize - 1, minZ + QcWorld::chunkSize - 1};
    for (const QcEndPillar &pillar : m_pillars) {
        if (!pillar.columns().grown(cageReach).intersects(area)) {
            continue;
        }
        buildPillar([&chunk](QcBlockPos at, QcBlockId block) { setIn(chunk, at, block); }, pillar, blocks);
    }
}

QList<QcPlacedBlock> QcEndPillars::rebuilt(int index, const QcEndBlocks &blocks) const
{
    if (index < 0 || index >= pillars().size()) {
        return {};
    }
    const QcEndPillar &pillar = pillars()[index];
    // The role model first removes every block within ten of the pillar's top, then builds it.
    QHash<QcBlockPos, QcBlockId> cells;
    const int low = std::max(0, pillar.height - rebuildReach);
    const int high = std::min(QcWorld::worldHeight - 1, pillar.height + rebuildReach);
    for (int y = low; y <= high; ++y) {
        for (int dx = -rebuildReach; dx <= rebuildReach; ++dx) {
            for (int dz = -rebuildReach; dz <= rebuildReach; ++dz) {
                cells.insert({pillar.x + dx, y, pillar.z + dz}, qcAirBlockId);
            }
        }
    }
    buildPillar([&cells](QcBlockPos at, QcBlockId block) { cells.insert(at, block); }, pillar, blocks);

    QList<QcPlacedBlock> placed;
    placed.reserve(cells.size());
    for (auto cell = cells.cbegin(); cell != cells.cend(); ++cell) {
        placed.append({cell.key(), cell.value()});
    }
    // In a fixed order, from the bottom up.
    std::ranges::sort(placed, [](const QcPlacedBlock &a, const QcPlacedBlock &b) {
        return std::tie(a.pos.y, a.pos.x, a.pos.z) < std::tie(b.pos.y, b.pos.x, b.pos.z);
    });
    return placed;
}
