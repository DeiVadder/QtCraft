// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndPodium.h"

#include "common/core/QcWorldConstants.h"
#include "worldgen/end/QcEndBlocks.h"

#include <array>
#include <cstdlib>

namespace {

// The box the role model goes through: four columns around the middle, one layer below the
// portal and 32 above it. \qcshared
constexpr int reach = 4;
constexpr int above = 32;
// The squared distances (of whole cells, as the role model measures them) of the portal's inside
// and of its rim. \qcshared
constexpr double insideSquared = 2.5 * 2.5;
constexpr double rimSquared = 3.5 * 3.5;
// The column in the middle and the height of its torches above the portal.
constexpr int columnHeight = 4;
constexpr int torchHeight = 2;

// What stands in the cell `dx`, `dy`, `dz` from the middle of the portal; none outside the shape.
std::optional<QcBlockId> cellOf(int dx, int dy, int dz, const QcEndBlocks &blocks, std::optional<QcBlockId> portal)
{
    // The column stands over the middle of the portal.
    if (dx == 0 && dz == 0 && dy >= 0 && dy < columnHeight) {
        return blocks.bedrock();
    }
    // The cells of the torches beside the column: QcEndPodium::blocks lists them once, as torches.
    if (dy == torchHeight && std::abs(dx) + std::abs(dz) == 1) {
        return std::nullopt;
    }
    const int squared = dx * dx + dy * dy + dz * dz;
    const bool inside = squared < insideSquared;
    if (!inside && squared >= rimSquared) {
        return std::nullopt;
    }
    if (dy < 0) {
        return inside ? blocks.bedrock() : blocks.rock();
    }
    if (dy > 0) {
        return qcAirBlockId;
    }
    if (!inside) {
        return blocks.bedrock();
    }
    return portal.value_or(qcAirBlockId);
}

} // namespace

QcEndPodium::QcEndPodium(int floor)
    : m_floor(floor)
{
}

QList<QcPlacedBlock> QcEndPodium::blocks(const QcEndBlocks &states, std::optional<QcBlockId> portal) const
{
    QList<QcPlacedBlock> placed;
    // One index runs through the box layer by layer from below, row by row.
    constexpr int side = 2 * reach + 1;
    for (int i = 0; i < (above + 2) * side * side; ++i) {
        const int dy = i / (side * side) - 1;
        const int dx = (i / side) % side - reach;
        const int dz = i % side - reach;
        if (const std::optional<QcBlockId> block = cellOf(dx, dy, dz, states, portal); block && floor() + dy < QcWorld::worldHeight) {
            placed.append({{dx, floor() + dy, dz}, *block});
        }
    }

    // The torches hang on the four sides of the column, each on the face towards it.
    struct Torch {
        int dx;
        int dz;
        QcEndBlocks::Side wall;
    };
    static constexpr std::array<Torch, 4> torches{{{0, -1, QcEndBlocks::Side::South},
                                                   {1, 0, QcEndBlocks::Side::West},
                                                   {0, 1, QcEndBlocks::Side::North},
                                                   {-1, 0, QcEndBlocks::Side::East}}};
    for (const Torch &torch : torches) {
        placed.append({{torch.dx, floor() + torchHeight, torch.dz}, states.wallTorch(torch.wall)});
    }
    return placed;
}

QcBlockPos QcEndPodium::eggCell() const
{
    return {0, floor() + columnHeight, 0};
}

QList<QcBlockPos> QcEndPodium::revivalCells() const
{
    constexpr int out = 2;
    return {{out, floor() + 1, 0}, {0, floor() + 1, out}, {-out, floor() + 1, 0}, {0, floor() + 1, -out}};
}

QList<QcBlockPos> QcEndPodium::portalCells() const
{
    QList<QcBlockPos> cells;
    for (int dx = -reach; dx <= reach; ++dx) {
        for (int dz = -reach; dz <= reach; ++dz) {
            if (dx * dx + dz * dz < insideSquared && (dx != 0 || dz != 0)) {
                cells.append({dx, floor(), dz});
            }
        }
    }
    return cells;
}

void QcEndPodium::build(QcChunk &chunk, const QcEndBlocks &states) const
{
    const int baseX = chunk.pos().x * QcWorld::chunkSize;
    const int baseZ = chunk.pos().z * QcWorld::chunkSize;
    // Only the chunks around the middle hold a cell of the podium.
    if (baseX > reach || baseX + QcWorld::chunkSize <= -reach || baseZ > reach || baseZ + QcWorld::chunkSize <= -reach) {
        return;
    }
    const QList<QcPlacedBlock> placed = blocks(states);
    for (const QcPlacedBlock &block : placed) {
        const int x = block.pos.x - baseX;
        const int z = block.pos.z - baseZ;
        if (x >= 0 && x < QcWorld::chunkSize && z >= 0 && z < QcWorld::chunkSize && block.pos.y >= 0) {
            chunk.setBlock(x, block.pos.y, z, block.block);
        }
    }
}
