// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/mineshafts/QcMineshaftSite.h"

#include "worldgen/structures/QcDungeonGenerator.h"
#include "worldgen/structures/QcSurfaceStructures.h"
#include "worldgen/terrain/QcTerrainGenerator.h"
#include "worldgen/villages/QcVillageGenerator.h"
#include "worldgen/villages/QcVillagePlan.h"

#include <algorithm>

QcMineshaftSite::QcMineshaftSite(const QcTerrainGenerator &terrain, const QcMineshaftSettings &settings, int regionX, int regionZ)
    : m_terrain(terrain)
    , m_settings(settings)
    , m_columns(terrain)
{
    // The dungeons whose cells may lie in the region (QcDungeonGenerator::plansTouching by columns).
    const QcDungeonGenerator &dungeons = terrain.dungeons();
    if (!dungeons.planner().enabled()) {
        return;
    }
    const int x0 = regionX * settings.regionSize;
    const int z0 = regionZ * settings.regionSize;
    const QcXzRect region{x0, z0, x0 + settings.regionSize - 1, z0 + settings.regionSize - 1};
    const QcXzRect regions = region.grown(dungeons.planner().reach()).regions(dungeons.planner().settings().regionSize);
    for (int rz = regions.minZ; rz <= regions.maxZ; ++rz) {
        for (int rx = regions.minX; rx <= regions.maxX; ++rx) {
            const std::shared_ptr<const QcDungeonPlan> plan = dungeons.planOf(rx, rz);
            if (plan && plan->touches(region)) {
                m_dungeons.append(QcBlockBox{{plan->bounds.minX, plan->origin.y - 1, plan->bounds.minZ}, {plan->bounds.maxX, plan->origin.y + plan->sizeY, plan->bounds.maxZ}});
            }
        }
    }
}

const QcTerrainColumn &QcMineshaftSite::column(int x, int z)
{
    return m_columns.column(x, z);
}

bool QcMineshaftSite::cave(QcBlockPos pos)
{
    return m_columns.isCave(pos);
}

bool QcMineshaftSite::covered(int x, int z, int top)
{
    return top + m_settings.groundCover <= column(x, z).height;
}

bool QcMineshaftSite::pillarReachesGround(QcBlockPos floor)
{
    for (int depth = 1; depth <= m_settings.maxPillar; ++depth) {
        const QcBlockPos below = floor.offset(0, -depth, 0);
        if (below.y < 1) {
            return false;
        }
        if (!cave(below)) {
            return true;
        }
    }
    return false;
}

bool QcMineshaftSite::clearOfDungeons(QcBlockPos low, QcBlockPos high) const
{
    // One cell more around: liquid beside the corridors is sealed there.
    const QcBlockBox around{low.offset(-1, -1, -1), high.offset(1, 1, 1)};
    return std::ranges::none_of(m_dungeons, [&around](const QcBlockBox &box) { return box.intersects(around); });
}

bool QcMineshaftSite::awayFromSettlements(int x, int z, int margin) const
{
    const QcChunkPos chunk = QcBlockPos{x, 0, z}.chunk();
    const std::shared_ptr<const QcVillagePlan> village = m_terrain.villages().planFor(chunk);
    if (village && village->covers(x, z, margin)) {
        return false;
    }
    const QList<QcXzRect> structures = m_terrain.surfaceStructures().footprintsNear(chunk, margin);
    return std::ranges::none_of(structures, [x, z, margin](QcXzRect footprint) { return footprint.intersects({x, z, x, z}, margin); });
}

QcMineshaftSite::Verdict QcMineshaftSite::node(const QcMineshaftPlan::Node &node)
{
    const QcBlockPos c = node.centre;
    const int h = node.half;
    const int top = c.y + node.height;
    for (const auto &[dx, dz] : {std::pair{0, 0}, {-h, -h}, {h, -h}, {-h, h}, {h, h}}) {
        if (!covered(c.x + dx, c.z + dz, top)) {
            return {};
        }
    }
    if (!clearOfDungeons(c.offset(-h, -1, -h), c.offset(h, node.height, h))) {
        return {};
    }

    Verdict verdict{true, false};
    for (int dz = -h; dz <= h && !verdict.bridge; ++dz) {
        for (int dx = -h; dx <= h && !verdict.bridge; ++dx) {
            verdict.bridge = cave(c.offset(dx, -1, dz));
        }
    }
    // The pillar under the middle carries the planks; where the middle stands on ground, so do they.
    if (verdict.bridge && cave(c.offset(0, -1, 0)) && !pillarReachesGround(c.offset(0, -1, 0))) {
        return {};
    }
    return verdict;
}

bool QcMineshaftSite::roomFits(const QcMineshaftPlan::Node &node, int half, int height)
{
    const QcBlockPos c = node.centre;
    const int top = c.y + height;
    for (const auto &[dx, dz] : {std::pair{0, 0}, {-half, -half}, {half, -half}, {-half, half}, {half, half}}) {
        if (!covered(c.x + dx, c.z + dz, top)) {
            return false;
        }
    }
    if (!clearOfDungeons(c.offset(-half, -1, -half), c.offset(half, height, half))) {
        return false;
    }
    for (int dz = -half; dz <= half; ++dz) {
        for (int dx = -half; dx <= half; ++dx) {
            if (cave(c.offset(dx, -1, dz))) {
                return false;
            }
        }
    }
    return true;
}

QcMineshaftSite::Verdict QcMineshaftSite::corridor(const QcMineshaftPlan::Corridor &corridor)
{
    const QcBlockPos first = corridor.cell(0);
    const QcBlockPos last = corridor.cell(corridor.length - 1);
    const QcBlockPos low{std::min(first.x, last.x) - 1, std::min(first.y, last.y) - 1, std::min(first.z, last.z) - 1};
    const QcBlockPos high{std::max(first.x, last.x) + 1, std::max(first.y, last.y) + corridor.height(), std::max(first.z, last.z) + 1};
    if (!clearOfDungeons(low, high)) {
        return {};
    }

    Verdict verdict{true, false};
    for (int along = 0; along < corridor.length; ++along) {
        for (int lateral = -1; lateral <= 1; ++lateral) {
            const QcBlockPos lane = corridor.cell(along, lateral);
            if (!covered(lane.x, lane.z, lane.y + corridor.height())) {
                return {};
            }
            if (cave(lane.offset(0, -1, 0))) {
                verdict.bridge = true;
            }
        }
    }
    // Staircases stand on the ground; bridges need their pillars.
    if (corridor.stairs()) {
        return verdict.bridge ? Verdict{} : verdict;
    }
    for (const int along : corridor.supports) {
        for (const int lateral : {-1, 1}) {
            const QcBlockPos floor = corridor.cell(along, lateral).offset(0, -1, 0);
            if (cave(floor) && !pillarReachesGround(floor)) {
                return {};
            }
        }
    }
    return verdict;
}
