// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/structures/QcDungeonGenerator.h"

#include "common/core/QcIntMath.h"
#include "worldgen/terrain/QcNoise.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

#include <QSet>

#include <array>

QcDungeonGenerator::QcDungeonGenerator(const QcTerrainGenerator &terrain, const QcContentRegistry &content, quint64 seed)
    : m_terrain(terrain)
    , m_planner(terrain, content, seed)
    , m_seed(qcMixSeed(seed, 0x3802))
    , m_lootTable(content.worldgen().terrainSettings().dungeons.lootTable)
{
    m_rock.resize(static_cast<std::size_t>(content.stateCount()));
    m_liquid.resize(m_rock.size());
    for (std::size_t id = 0; id < m_rock.size(); ++id) {
        const QcBlockDefinition &block = content.block(static_cast<QcBlockId>(id));
        m_rock[id] = block.solid && block.opaque && block.tool == QStringLiteral("pickaxe");
        m_liquid[id] = block.liquid;
    }
}

std::shared_ptr<const QcDungeonPlan> QcDungeonGenerator::planOf(int regionX, int regionZ) const
{
    return m_plans.get(qcXzKey(regionX, regionZ), [&] { return m_planner.plan(regionX, regionZ); });
}

std::shared_ptr<const QcDungeonPlan> QcDungeonGenerator::builtPlanOf(int regionX, int regionZ) const
{
    const std::shared_ptr<const QcDungeonPlan> plan = planOf(regionX, regionZ);
    return plan && m_terrain.buildsStructure(plan->bounds) ? plan : nullptr;
}

QList<std::shared_ptr<const QcDungeonPlan>> QcDungeonGenerator::plansTouching(QcChunkPos pos) const
{
    QList<std::shared_ptr<const QcDungeonPlan>> plans;
    if (!m_planner.enabled()) {
        return plans;
    }
    const QcXzRect chunk = QcXzRect::ofChunk(pos);
    const QcXzRect regions = chunk.grown(m_planner.reach()).regions(m_planner.settings().regionSize);
    for (int rz = regions.minZ; rz <= regions.maxZ; ++rz) {
        for (int rx = regions.minX; rx <= regions.maxX; ++rx) {
            std::shared_ptr<const QcDungeonPlan> plan = planOf(rx, rz);
            if (plan && plan->touches(chunk)) {
                plans.append(std::move(plan));
            }
        }
    }
    return plans;
}

QList<std::shared_ptr<const QcDungeonPlan>> QcDungeonGenerator::builtPlansTouching(QcChunkPos pos) const
{
    QList<std::shared_ptr<const QcDungeonPlan>> plans = plansTouching(pos);
    plans.removeIf([this](const std::shared_ptr<const QcDungeonPlan> &plan) { return !m_terrain.buildsStructure(plan->bounds); });
    return plans;
}

void QcDungeonGenerator::build(QcChunk &chunk) const
{
    const QList<std::shared_ptr<const QcDungeonPlan>> plans = builtPlansTouching(chunk.pos());
    QcChunkCanvas canvas(chunk, m_seed);
    for (const std::shared_ptr<const QcDungeonPlan> &plan : plans) {
        build(canvas, *plan);
    }
}

QcBlockId QcDungeonGenerator::wallAt(QcBlockPos pos, bool floor) const
{
    const double moss = m_planner.settings().mossChance * (floor ? 2.0 : 1.0);
    return qcPositionRandom(m_seed, pos.x, pos.y, pos.z) < moss ? m_planner.blocks().moss : m_planner.blocks().wall;
}

void QcDungeonGenerator::build(QcChunkCanvas &canvas, const QcDungeonPlan &plan) const
{

    // The room: a shell around air.
    for (int dy = 0; dy < plan.sizeY; ++dy) {
        for (int dz = 0; dz < plan.sizeZ; ++dz) {
            for (int dx = 0; dx < plan.sizeX; ++dx) {
                const QcBlockPos cell = plan.origin.offset(dx, dy, dz);
                const bool shell = dy == 0 || dy == plan.sizeY - 1 || dx == 0 || dz == 0 || dx == plan.sizeX - 1 || dz == plan.sizeZ - 1;
                canvas.set(cell, shell ? wallAt(cell, dy == 0) : qcAirBlockId);
            }
        }
    }

    // The corridors: lined where they border no rock, then carved.
    const int floorY = plan.origin.y;
    for (const QcBlockPos &cell : plan.lining) {
        if (canvas.holds(cell) && !m_rock[static_cast<std::size_t>(canvas.at(cell))]) {
            canvas.set(cell, wallAt(cell, cell.y <= floorY));
        }
    }
    for (const QcDungeonPlan::Corridor &corridor : plan.corridors) {
        for (const QcBlockPos &feet : corridor.path) {
            canvas.set(feet, qcAirBlockId);
            canvas.set(feet.offset(0, 1, 0), qcAirBlockId);
        }
    }
    sealLiquids(canvas, plan);

    canvas.set(plan.spawner, m_planner.blocks().spawner);
    for (const QcPlacedBlock &placed : plan.chests) {
        canvas.set(placed.pos, placed.block);
    }
    for (const QcPlacedBlock &placed : plan.lights) {
        canvas.set(placed.pos, placed.block);
    }
}

void QcDungeonGenerator::sealLiquids(QcChunkCanvas &canvas, const QcDungeonPlan &plan) const
{
    QSet<QcBlockPos> carved;
    for (const QcDungeonPlan::Corridor &corridor : plan.corridors) {
        for (const QcBlockPos &feet : corridor.path) {
            carved.insert(feet);
            carved.insert(feet.offset(0, 1, 0));
        }
    }
    // Liquid of this chunk next to a carved cell (a pool where a corridor reaches a cave) becomes
    // wall: generated liquids stay still (it would flow into the corridor).
    constexpr std::array<std::array<int, 3>, 5> around{{{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}}};
    for (const QcBlockPos &cell : std::as_const(carved)) {
        for (const auto &[dx, dy, dz] : around) {
            const QcBlockPos next = cell.offset(dx, dy, dz);
            if (!canvas.holds(next) || carved.contains(next) || plan.inRoom(next)) {
                continue;
            }
            if (m_liquid[static_cast<std::size_t>(canvas.at(next))]) {
                canvas.set(next, wallAt(next, false));
            }
        }
    }
}

QcChunkFurnishing QcDungeonGenerator::furnishingIn(QcChunkPos pos) const
{
    QcChunkFurnishing furnishing;
    if (!m_planner.enabled()) {
        return furnishing;
    }

    // The room, and with it the spawner and the chests, lies inside its region (QcDungeonPlanner
    // keeps it off the region's edges): only the regions the chunk overlaps can furnish it.
    const QcXzRect regions = QcXzRect::ofChunk(pos).regions(m_planner.settings().regionSize);
    QList<std::shared_ptr<const QcDungeonPlan>> plans;
    for (int rz = regions.minZ; rz <= regions.maxZ; ++rz) {
        for (int rx = regions.minX; rx <= regions.maxX; ++rx) {
            if (std::shared_ptr<const QcDungeonPlan> plan = builtPlanOf(rx, rz)) {
                plans.append(std::move(plan));
            }
        }
    }
    for (const std::shared_ptr<const QcDungeonPlan> &plan : std::as_const(plans)) {
        if (plan->spawner.chunk() == pos) {
            furnishing.spawners.append({plan->spawner, plan->mob});
        }
        for (const QcPlacedBlock &chest : plan->chests) {
            if (chest.pos.chunk() == pos) {
                const quint64 seed = qcMixSeed(m_seed,
                    static_cast<quint64>(qcPositionRandom(m_seed ^ 0x5eed, chest.pos.x, chest.pos.y, chest.pos.z) * 4294967296.0));
                furnishing.chests.append({chest.pos, m_lootTable, seed});
            }
        }
    }
    return furnishing;
}
