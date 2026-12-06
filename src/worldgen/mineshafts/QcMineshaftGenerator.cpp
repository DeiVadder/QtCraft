// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/mineshafts/QcMineshaftGenerator.h"

#include "common/core/QcIntMath.h"
#include "worldgen/terrain/QcNoise.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

QcMineshaftGenerator::QcMineshaftGenerator(const QcTerrainGenerator &terrain, const QcContentRegistry &content, quint64 seed)
    : m_terrain(terrain)
    , m_planner(terrain, content, seed)
    , m_builder(m_planner.blocks(), m_planner.settings().maxPillar)
    , m_seed(qcMixSeed(seed, 0x3804))
{
}

std::shared_ptr<const QcMineshaftPlan> QcMineshaftGenerator::planOf(int regionX, int regionZ) const
{
    return m_plans.get(qcXzKey(regionX, regionZ), [&] { return m_planner.plan(regionX, regionZ); });
}

std::shared_ptr<const QcMineshaftPlan> QcMineshaftGenerator::builtPlanOf(int regionX, int regionZ) const
{
    const std::shared_ptr<const QcMineshaftPlan> plan = planOf(regionX, regionZ);
    return plan && m_terrain.buildsStructure(plan->bounds) ? plan : nullptr;
}

QList<std::shared_ptr<const QcMineshaftPlan>> QcMineshaftGenerator::plansTouching(QcChunkPos pos) const
{
    QList<std::shared_ptr<const QcMineshaftPlan>> plans;
    if (!m_planner.enabled()) {
        return plans;
    }
    const QcXzRect chunk = QcXzRect::ofChunk(pos);
    const QcXzRect regions = chunk.regions(m_planner.settings().regionSize);
    for (int rz = regions.minZ; rz <= regions.maxZ; ++rz) {
        for (int rx = regions.minX; rx <= regions.maxX; ++rx) {
            std::shared_ptr<const QcMineshaftPlan> plan = planOf(rx, rz);
            if (plan && plan->touches(chunk)) {
                plans.append(std::move(plan));
            }
        }
    }
    return plans;
}

QList<std::shared_ptr<const QcMineshaftPlan>> QcMineshaftGenerator::builtPlansTouching(QcChunkPos pos) const
{
    QList<std::shared_ptr<const QcMineshaftPlan>> plans = plansTouching(pos);
    plans.removeIf([this](const std::shared_ptr<const QcMineshaftPlan> &plan) { return !m_terrain.buildsStructure(plan->bounds); });
    return plans;
}

void QcMineshaftGenerator::build(QcChunk &chunk) const
{
    const QList<std::shared_ptr<const QcMineshaftPlan>> plans = builtPlansTouching(chunk.pos());
    for (const std::shared_ptr<const QcMineshaftPlan> &plan : plans) {
        m_builder.build(chunk, *plan);
    }
}

void QcMineshaftGenerator::buildEntrances(QcChunk &chunk) const
{
    const QList<std::shared_ptr<const QcMineshaftPlan>> plans = builtPlansTouching(chunk.pos());
    for (const std::shared_ptr<const QcMineshaftPlan> &plan : plans) {
        if (plan->entrance) {
            m_builder.buildEntrance(chunk, *plan->entrance);
        }
    }
}

quint64 QcMineshaftGenerator::lootSeed(QcBlockPos at) const
{
    return qcMixSeed(m_seed, static_cast<quint64>(qcPositionRandom(m_seed ^ 0x5eed, at.x, at.y, at.z) * 4294967296.0));
}

QcChunkFurnishing QcMineshaftGenerator::furnishingIn(QcChunkPos pos) const
{
    QcChunkFurnishing furnishing;
    const QcMineshaftSettings &settings = m_planner.settings();
    const QList<std::shared_ptr<const QcMineshaftPlan>> plans = builtPlansTouching(pos);
    for (const std::shared_ptr<const QcMineshaftPlan> &plan : plans) {
        for (const QcMineshaftPlan::Spawner &spawner : plan->spawners) {
            if (spawner.at.chunk() == pos) {
                furnishing.spawners.append({spawner.at, settings.mob});
            }
        }
        for (const QcBlockPos &cart : plan->carts) {
            if (cart.chunk() == pos) {
                furnishing.carts.append({cart, settings.cart, settings.lootTable, lootSeed(cart)});
            }
        }
        for (const QcMineshaftPlan::Room &room : plan->rooms) {
            if (room.placement.overlaps(pos)) {
                furnishing.add(room.placement.furnishingIn(pos, lootSeed(room.placement.origin())));
            }
        }
    }
    return furnishing;
}
