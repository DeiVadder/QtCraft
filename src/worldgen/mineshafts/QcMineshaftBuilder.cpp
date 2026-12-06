// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/mineshafts/QcMineshaftBuilder.h"

#include <algorithm>
#include <array>
#include <cstdlib>

QcMineshaftBuilder::QcMineshaftBuilder(const QcMineshaftBlocks &blocks, int maxPillar)
    : m_blocks(blocks)
    , m_maxPillar(maxPillar)
{
}

void QcMineshaftBuilder::build(QcChunk &chunk, const QcMineshaftPlan &plan) const
{
    QcChunkCanvas canvas(chunk, 0);
    const QcXzRect area = QcXzRect::ofChunk(chunk.pos()).grown(1);

    placePillars(canvas, plan);
    placeNodeFloors(canvas, plan, area);
    placeCorridorFloors(canvas, plan, area);
    open(canvas, plan, area);
    for (const QcMineshaftPlan::Room &room : plan.rooms) {
        if (room.placement.overlaps(chunk.pos())) {
            room.placement.writeInto(chunk);
        }
    }
    for (const QcPlacedBlock &placed : plan.blocks) {
        canvas.set(placed.pos, placed.block);
    }
}

void QcMineshaftBuilder::buildEntrance(QcChunk &chunk, const QcMineshaftPlan::Entrance &entrance) const
{
    QcChunkCanvas canvas(chunk, 0);
    // The headframe's box above the ground's top is emptied of whatever grew or pooled there, the
    // ring around it of leaves and cacti, so one steps out onto the ground.
    for (int i = 0; i < 75; ++i) {
        const int dx = i % 5 - 2;
        const int dz = i / 5 % 5 - 2;
        const QcBlockPos cell = entrance.top.offset(dx, 1 + i / 25, dz);
        const bool box = std::abs(dx) <= 1 && std::abs(dz) <= 1;
        if (!box && (!canvas.holds(cell) || !m_blocks.isFoliage(canvas.at(cell)))) {
            continue;
        }
        canvas.set(cell, qcAirBlockId);
        seal(canvas, cell);
    }

    for (const QcBlockPos &cell : entrance.shaft) {
        canvas.set(cell, qcAirBlockId);
        seal(canvas, cell);
        // A plant that grew on the ground the tunnel opens goes with it (decisions E-1464, E-1557).
        const QcBlockPos above = cell.offset(0, 1, 0);
        if (entrance.clearsPlantAbove && canvas.holds(above) && canvas.at(above) != qcAirBlockId && m_blocks.isOpen(canvas.at(above))
            && !m_blocks.isLiquid(canvas.at(above))) {
            canvas.set(above, qcAirBlockId);
        }
    }
    for (const QcBlockPos &cell : entrance.lining) {
        plankIfOpen(canvas, cell);
    }
    for (const QcPlacedBlock &placed : entrance.blocks) {
        canvas.set(placed.pos, placed.block);
    }
}

void QcMineshaftBuilder::plankIfOpen(QcChunkCanvas &canvas, QcBlockPos cell) const
{
    if (canvas.holds(cell) && m_blocks.isOpen(canvas.at(cell))) {
        canvas.set(cell, m_blocks.planks);
    }
}

void QcMineshaftBuilder::placePillars(QcChunkCanvas &canvas, const QcMineshaftPlan &plan) const
{
    // Down from below an open floor cell while the cells are open; the floor gets its planks next.
    for (const QcBlockPos &floor : plan.pillars) {
        if (!canvas.holds(floor) || !m_blocks.isOpen(canvas.at(floor))) {
            continue;
        }
        for (int depth = 1; depth <= m_maxPillar; ++depth) {
            const QcBlockPos cell = floor.offset(0, -depth, 0);
            if (!cell.isInsideWorldHeight() || !m_blocks.isOpen(canvas.at(cell))) {
                break;
            }
            canvas.set(cell, m_blocks.post);
        }
    }
}

void QcMineshaftBuilder::placeNodeFloors(QcChunkCanvas &canvas, const QcMineshaftPlan &plan, QcXzRect area) const
{
    for (const QcMineshaftPlan::Node &node : plan.nodes) {
        const QcBlockPos c = node.centre;
        if (!area.intersects({c.x - node.half, c.z - node.half, c.x + node.half, c.z + node.half})) {
            continue;
        }
        const int side = 2 * node.half + 1;
        for (int i = 0; i < side * side; ++i) {
            plankIfOpen(canvas, c.offset(i % side - node.half, -1, i / side - node.half));
        }
    }
}

bool QcMineshaftBuilder::near(const QcMineshaftPlan::Corridor &corridor, QcXzRect area)
{
    const QcBlockPos first = corridor.cell(0);
    const QcBlockPos last = corridor.cell(corridor.length - 1);
    return area.intersects({std::min(first.x, last.x) - 1, std::min(first.z, last.z) - 1, std::max(first.x, last.x) + 1, std::max(first.z, last.z) + 1});
}

void QcMineshaftBuilder::placeCorridorFloors(QcChunkCanvas &canvas, const QcMineshaftPlan &plan, QcXzRect area) const
{
    // Corridors far from the chunk are skipped whole (a large mine shaft has hundreds).
    for (const QcMineshaftPlan::Corridor &corridor : plan.corridors) {
        if (!near(corridor, area)) {
            continue;
        }
        for (int i = 0; i < 3 * corridor.length; ++i) {
            plankIfOpen(canvas, corridor.cell(i / 3, i % 3 - 1).offset(0, -1, 0));
        }
    }
}

void QcMineshaftBuilder::open(QcChunkCanvas &canvas, const QcMineshaftPlan &plan, QcXzRect area) const
{
    // Nodes and corridors far from the chunk are skipped whole.
    QcMineshaftPlan near;
    for (const QcMineshaftPlan::Node &node : plan.nodes) {
        if (area.intersects({node.centre.x - node.half, node.centre.z - node.half, node.centre.x + node.half, node.centre.z + node.half})) {
            near.nodes.append(node);
        }
    }
    for (const QcMineshaftPlan::Corridor &corridor : plan.corridors) {
        if (QcMineshaftBuilder::near(corridor, area)) {
            near.corridors.append(corridor);
        }
    }

    // A liquid sealed beside one cell may be opened as another cell later: it ends open.
    near.forEachOpenCell([&](QcBlockPos cell) {
        if (!area.contains(cell.x, cell.z)) {
            return;
        }
        canvas.set(cell, qcAirBlockId);
        seal(canvas, cell);
    });
}

void QcMineshaftBuilder::seal(QcChunkCanvas &canvas, QcBlockPos cell) const
{
    constexpr std::array<std::array<int, 3>, 5> around{{{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}}};
    for (const auto &[dx, dy, dz] : around) {
        const QcBlockPos next = cell.offset(dx, dy, dz);
        if (!canvas.holds(next)) {
            continue;
        }
        // Sand and gravel above would fall in once a neighbour changes.
        const QcBlockId block = canvas.at(next);
        if (m_blocks.isLiquid(block) || (dy == 1 && m_blocks.falls(block))) {
            canvas.set(next, m_blocks.seal);
        }
    }
}
