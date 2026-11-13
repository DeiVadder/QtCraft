// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndChorus.h"

#include "common/content/blocks/QcPlacedBlock.h"
#include "common/core/QcWorldConstants.h"
#include "worldgen/terrain/QcNoise.h"

#include <QHash>

#include <algorithm>

#include <memory>
#include <optional>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

using Cell = QcChorusSketch::Cell;

// How far beyond its own chunk a plant reaches, in blocks: it stays within the chunks beside it.
constexpr int reach = QcChorusSketch::generatedSpread - 1;
static_assert(reach < QcWorld::chunkSize);

quint64 chunkSeed(quint64 seed, QcChunkPos pos)
{
    return qcMixSeed(seed, qcMixSeed(static_cast<quint64>(static_cast<qint64>(pos.x)), static_cast<quint64>(static_cast<qint64>(pos.z))));
}

// The rock a sketch of the chunk `source` sees (decision E-1364): end stone where the density of
// the outer islands is above zero (`grid`, which covers `area`) or a small island of a chunk beside
// it lies. The highlands lie beyond the empty ring, so the main island is never near. Outside
// `area` the sketch sees no room, so its answers do not depend on the chunk that asks.
class SketchRock
{
public:
    SketchRock(const QcEndRockGrid &grid, QList<QcEndSmallIsland> floating, QcChunkPos source)
        : m_grid(grid)
        , m_floating(std::move(floating))
        , m_area(QcXzRect::ofChunk(source).grown(reach + 1))
    {
    }

    // The cell `pos` as the sketch sees it; each column is blended once.
    [[nodiscard]] Cell at(QcBlockPos pos)
    {
        if (!pos.isInsideWorldHeight() || !m_area.contains(pos.x, pos.z)) {
            return Cell::Other;
        }
        if (column(pos.x, pos.z).solidAt(pos.y)) {
            return Cell::Ground;
        }
        const bool floats = std::ranges::any_of(std::as_const(m_floating), [pos](const QcEndSmallIsland &island) {
            const std::optional<QcEndColumn> part = island.columnAt(pos.x, pos.z);
            return part && pos.y >= part->bottom && pos.y < part->top;
        });
        return floats ? Cell::Ground : Cell::Empty;
    }

    // The height of the first air above the highest rock of the column `x`, `z`; none over the void.
    [[nodiscard]] std::optional<int> topAt(int x, int z)
    {
        std::optional<int> top;
        if (const std::optional<QcEndColumn> run = column(x, z).topRun()) {
            top = run->top;
        }
        for (const QcEndSmallIsland &island : std::as_const(m_floating)) {
            const std::optional<QcEndColumn> part = island.columnAt(x, z);
            if (part && (!top || part->top > *top)) {
                top = part->top;
            }
        }
        return top;
    }

private:
    // The density of the column `x`, `z`, blended on the first ask.
    [[nodiscard]] const QcEndRockColumn &column(int x, int z)
    {
        const quint64 key = (static_cast<quint64>(static_cast<quint32>(x)) << 32) | static_cast<quint32>(z);
        if (const auto found = m_columns.constFind(key); found != m_columns.cend()) {
            return *found;
        }
        return *m_columns.insert(key, m_grid.columnAt(x, z));
    }

    const QcEndRockGrid &m_grid;
    QList<QcEndSmallIsland> m_floating;
    QcXzRect m_area;
    QHash<quint64, QcEndRockColumn> m_columns; // NOLINT(qc-member-access): the cache of column(), used only there
};

// The joins of the stem at `pos` to the cells of its sketch: bit i for qcAllBlockFaces[i].
int joinsOf(const QcChorusSketch &sketch, QcBlockPos pos)
{
    int joined = 0;
    for (std::size_t face = 0; face < qcAllBlockFaces.size(); ++face) {
        const Cell cell = sketch.at(qcNeighbour(pos, qcAllBlockFaces[face]));
        const bool ground = qcAllBlockFaces[face] == QcBlockFace::Down && cell == Cell::Ground;
        if (cell == Cell::Stem || cell == Cell::Flower || ground) {
            joined |= 1 << face;
        }
    }
    return joined;
}

// Whether the chunk `pos` or one beside it lies in the biome of the plants (by `field`).
bool highlandsAround(const QcEndIslandField &field, QcChunkPos pos)
{
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (QcEndIslands::biomeAt(field, (pos.x + dx) * QcWorld::chunkSize, (pos.z + dz) * QcWorld::chunkSize) == QcEndChorus::biome) {
                return true;
            }
        }
    }
    return false;
}

// The stems and flowers of `sketch` (from `blocks`) that lie in the chunk `chunk`.
QList<QcPlacedBlock> placedIn(QcChunkPos chunk, const QcChorusSketch &sketch, const QcEndBlocks &blocks)
{
    QList<QcPlacedBlock> placed;
    for (const QcChorusSketch::Grown &grown : sketch.grown()) {
        const QcBlockPos at = grown.pos;
        if (at.chunk() != chunk || !at.isInsideWorldHeight()) {
            continue;
        }
        const QcBlockId block = grown.cell == Cell::Stem ? blocks.chorusStem(joinsOf(sketch, at)) : blocks.chorusFlower(grown.age);
        placed.append({at, block});
    }
    return placed;
}

} // namespace

QcEndChorus::QcEndChorus(quint64 seed)
    : m_seed(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_chorus"_s)))
{
}

QcChorusSketch QcEndChorus::sketchOf(const QcEndIslands &islands, const QcEndIslandField &field, const QcEndRockGrid &grid, QcChunkPos source) const
{
    if (QcEndIslands::biomeAt(field, source.x * QcWorld::chunkSize, source.z * QcWorld::chunkSize) != biome) {
        return QcChorusSketch([](QcBlockPos) { return Cell::Other; });
    }
    const auto rock = std::make_shared<SketchRock>(grid, islands.smallIslandsNear(field, source), source);
    QcChorusSketch sketch([rock](QcBlockPos pos) { return rock->at(pos); });

    // One number after another from the chunk's seed (stateless mixing per draw).
    const quint64 seed = chunkSeed(m_seed, source);
    quint64 drawn = 0;
    const QcChorusSketch::Draw draw = [seed, drawn](int bound) mutable {
        return static_cast<int>(qcMixSeed(seed, ++drawn) % static_cast<quint64>(bound));
    };

    const int count = draw(mostPerChunk + 1);
    for (int i = 0; i < count; ++i) {
        const int x = source.x * QcWorld::chunkSize + draw(QcWorld::chunkSize);
        const int z = source.z * QcWorld::chunkSize + draw(QcWorld::chunkSize);
        // On the top of the column's rock, where air lies over end stone.
        const std::optional<int> top = rock->topAt(x, z);
        if (!top) {
            continue;
        }
        const QcBlockPos origin{x, *top, z};
        if (sketch.at(origin) == Cell::Empty && sketch.at(origin.offset(0, -1, 0)) == Cell::Ground) {
            sketch.growPlant(origin, draw);
        }
    }
    return sketch;
}

QList<QcChorusSketch::Grown> QcEndChorus::plantsOf(const QcEndIslands &islands, const QcEndIslandField &field, QcChunkPos source) const
{
    const QcEndRockGrid grid = islands.outer().rockFor(field, QcXzRect::ofChunk(source).grown(reach + 1));
    return sketchOf(islands, field, grid, source).grown();
}

void QcEndChorus::build(QcChunk &chunk, const QcEndIslands &islands, const QcEndBlocks &blocks) const
{
    // The chunks beside it and the columns their plants reach, with the chunks beside those for
    // the small islands and the biomes.
    const QcXzRect columns = QcXzRect::ofChunk(chunk.pos());
    constexpr int margin = QcWorld::chunkSize + reach + 1;
    const QcEndIslandField field = islands.fieldFor(columns.grown(margin));
    if (!highlandsAround(field, chunk.pos())) {
        return;
    }
    // The rock of all nine sketches, worked out once: each column's blend is exact, so every sketch
    // sees the same rock as from any other chunk.
    const QcEndRockGrid grid = islands.outer().rockFor(field, columns.grown(margin));

    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            const QcChorusSketch sketch = sketchOf(islands, field, grid, {chunk.pos().x + dx, chunk.pos().z + dz});
            const QList<QcPlacedBlock> placedBlocks = placedIn(chunk.pos(), sketch, blocks);
            for (const QcPlacedBlock &placed : placedBlocks) {
                chunk.setBlock(placed.pos.x - columns.minX, placed.pos.y, placed.pos.z - columns.minZ, placed.block);
            }
        }
    }
}
