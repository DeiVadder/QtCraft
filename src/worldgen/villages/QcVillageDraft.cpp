// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/villages/QcVillageDraft.h"

#include "common/content/villages/QcVillageLayoutParser.h"
#include "common/core/QcIntMath.h"
#include "worldgen/structures/QcSurfaceBlend.h"
#include "worldgen/terrain/QcNoise.h"
#include "worldgen/terrain/QcTerrainGenerator.h"
#include "worldgen/villages/QcBoardwalkPlanner.h"
#include "worldgen/villages/QcVillageRoads.h"

#include <algorithm>

namespace {

// Posts stand under a bridge's deck on a grid of this many blocks (decision E-841).
constexpr int bridgePostSpacing = 3;

} // namespace

int QcVillageDraft::turnsFacing(int fx, int fz)
{
    if (fz > 0) {
        return 0;
    }
    if (fx < 0) {
        return 1;
    }
    return fz < 0 ? 2 : 3;
}

QcXzRect QcVillageDraft::brush(std::pair<int, int> cell, int dx, int dz, bool square)
{
    const auto [x, z] = cell;
    if (square) {
        return {x - roadHalfWidth, z - roadHalfWidth, x + roadHalfWidth, z + roadHalfWidth};
    }
    // Across an axis run only.
    return {x - roadHalfWidth * std::abs(dz), z - roadHalfWidth * std::abs(dx), x + roadHalfWidth * std::abs(dz), z + roadHalfWidth * std::abs(dx)};
}

double QcVillageDraft::random()
{
    return qcPositionRandom(seeds.layout, region.x, nextRandom++, region.z);
}

double QcVillageDraft::variantRandom()
{
    return qcPositionRandom(seeds.variant, region.x, nextVariant++, region.z);
}

double QcVillageDraft::cropRandom()
{
    return qcPositionRandom(seeds.crop, region.x, nextCrop++, region.z);
}

bool QcVillageDraft::insideRadius(QcXzRect rect) const
{
    const int reach = region.radius;
    return rect.minX >= centreX - reach && rect.maxX <= centreX + reach && rect.minZ >= centreZ - reach && rect.maxZ <= centreZ + reach;
}

bool QcVillageDraft::touchesRoad(QcXzRect rect, int gap) const
{
    for (int z = rect.minZ - gap; z <= rect.maxZ + gap; ++z) {
        for (int x = rect.minX - gap; x <= rect.maxX + gap; ++x) {
            if (roadCells.contains(qcXzKey(x, z))) {
                return true;
            }
        }
    }
    return false;
}

void QcVillageDraft::markRoad(QcXzRect rect)
{
    for (int z = rect.minZ; z <= rect.maxZ; ++z) {
        for (int x = rect.minX; x <= rect.maxX; ++x) {
            roadCells.insert(qcXzKey(x, z));
        }
    }
    roads.append(rect);
}

void QcVillageDraft::addRoadCell(const QcTerrainGenerator &terrain, std::pair<int, int> cell, bool branch, std::optional<RoadLevel> level)
{
    const auto [x, z] = cell;
    const bool underPiece = std::ranges::any_of(pieces, [&](QcXzRect piece) { return piece.intersects({x, z, x, z}, 0); });
    if (underPiece || roadCells.contains(qcXzKey(x, z))) {
        return;
    }

    const QcTerrainColumn column = terrain.column(x, z);
    const bool water = column.height < terrain.seaLevel();
    // A cell of the brush beside a middle line on land that lies in water stays water: no road on
    // the bed with air cut above it, and the cell is left for a bridge whose middle line crosses
    // it later (decision E-907).
    if (!style->overWater && water && !(level && level->bridge)) {
        return;
    }

    roadCells.insert(qcXzKey(x, z));
    if (!style->overWater && style->bridge.deck != qcAirBlockId && water && level && level->bridge) {
        // A bridge over a river (decision E-841): a deck one block above the water, posts on a grid.
        const bool post = x % bridgePostSpacing == 0 && z % bridgePostSpacing == 0;
        plan.bridges.append({{x, level->y, z}, style->bridge.deck, post ? style->bridge.post : qcAirBlockId});
    } else if (!style->overWater) {
        const int ground = groundTop(terrain, x, z);
        const int y = level && std::abs(level->y - ground) <= 1 ? level->y : ground;
        (branch ? plan.branchRoads : plan.roads).append({x, y, z});
    } else {
        const QcBlockId block = branch ? plan.branchPathBlock : plan.pathBlock;
        plan.decks.append(QcBoardwalkPlanner::deck(terrain, style->stilts, {x, z}, block));
    }
}

void QcVillageDraft::start()
{
    plan.id = QcVillagePlan::regionId(region.x, region.z);
    plan.style = style->name;

    // Indices below the variant sequence's (which starts at 0).
    const QcVillageStyle::Road &road = QcVillageRoads::choose(style->roads, qcPositionRandom(seeds.variant, region.x, -1, region.z));
    const QcVillageStyle::Road &branch = QcVillageRoads::choose(style->branchRoads, qcPositionRandom(seeds.variant, region.x, -2, region.z));
    plan.pathBlock = road.block;
    plan.branchPathBlock = branch.block;
    pathStep = road.step;
    branchStep = branch.step;

    plan.foundation = style->foundation;
    if (style->overWater) {
        plan.stiltPost = style->stilts.post;
        plan.stiltSpacing = style->stilts.spacing;
    }
    counts.fill(0, style->pieces.size());
}

void QcVillageDraft::setLayout(Layout layout)
{
    shape = layout.shape;
    mainDirection = layout.mainDirection;
    winding = layout.winding;
    plan.winding = layout.winding;
    setLayoutKind(layout.shape->kind);
}

void QcVillageDraft::setLayoutKind(QcVillageLayout::Kind kind)
{
    plan.layout = QcVillageLayoutParser::kindName(kind);
}

int QcVillageDraft::nextArm() const
{
    return plan.runs.isEmpty() ? 0 : plan.runs.back().arm + 1;
}

void QcVillageDraft::addRun(const Road &run, int arm)
{
    const int endX = run.x + run.dx * (run.length - 1);
    const int endZ = run.z + run.dz * (run.length - 1);
    const QcXzRect first = brush({run.x, run.z}, run.dx, run.dz, true);
    const QcXzRect last = brush({endX, endZ}, run.dx, run.dz, true);
    roads.append({std::min(first.minX, last.minX), std::min(first.minZ, last.minZ), std::max(first.maxX, last.maxX), std::max(first.maxZ, last.maxZ)});
    plan.runs.append({run.x, run.z, run.dx, run.dz, run.length, arm, run.branch});
    plan.roadLength += run.length;
}

void QcVillageDraft::addStairs(const Stairs &laid)
{
    plan.decks.append(laid.flight);
    markRoad(laid.extent);
    stairs.append(laid.extent);
    plan.wetland.dry.append({laid.dry.minX, laid.dry.minZ, laid.dry.maxX, laid.dry.maxZ});
}

void QcVillageDraft::addJetty(const QList<QcVillagePlan::Deck> &decks, QcXzRect deck)
{
    plan.decks.append(decks);
    markRoad(deck);
}

const QcStructurePlacement &QcVillageDraft::addPiece(QcStructurePlacement piece, QcXzRect rect, const QList<QcVillageSpot> &spots,
                                                     const QList<QcBlockPos> &crops)
{
    plan.pieces.append(std::move(piece));
    pieces.append(rect);
    const QcStructurePlacement &placed = plan.pieces.back();
    for (const QcVillageSpot &spot : spots) {
        QList<QcVillagePlan::Spot> &list = spot.kind.isEmpty() ? plan.beds : plan.workstations;
        list.append(QcVillageSpot{placed.toWorld(spot.at), spot.kind});
    }
    for (const QcStructure::Mob &mob : placed.structure().mobs) {
        plan.mobs.append({mob.mob, placed.toWorld(mob.at), mob.confined, mob.noAi});
    }
    for (const QcBlockPos &cell : crops) {
        plan.fields.insert(placed.toWorld(cell));
    }
    return placed;
}

void QcVillageDraft::addThresholds(const QList<QcBlockPos> &steps)
{
    for (const QcBlockPos &at : steps) {
        if (!roadCells.contains(qcXzKey(at.x, at.z))) {
            roadCells.insert(qcXzKey(at.x, at.z));
            plan.thresholds.append(at);
            plan.branchRoads.append(at);
        }
    }
}

bool QcVillageDraft::nearPiece(QcXzRect rect) const
{
    for (qsizetype i = 0; i < pieces.size(); ++i) {
        const int gap = i == 0 ? std::max(pieceGap, plan.centreBlend) : pieceGap;
        if (rect.intersects(pieces[i], gap)) {
            return true;
        }
    }
    return false;
}

int QcVillageDraft::groundTop(const QcTerrainGenerator &terrain, int x, int z) const
{
    const int ground = terrain.column(x, z).height - 1;
    if (plan.centreBlend <= 0 || plan.pieces.isEmpty()) {
        return ground;
    }
    const QcStructurePlacement &centre = plan.pieces.front();
    if (QcSurfaceBlend::distanceTo(centre, x, z) == 0.0) {
        return centre.origin().y + centre.structure().groundLayer;
    }
    return QcSurfaceBlend(terrain).topAt(centre, plan.centreBlend, x, z, ground).value_or(ground);
}

void QcVillageDraft::coverArea()
{
    plan.minX = plan.maxX = centreX;
    plan.minZ = plan.maxZ = centreZ;
    QList<QcXzRect> covered = pieces + roads;
    // The centre's blended ground is the village's too: no tree grows on ground that moves.
    if (plan.centreBlend > 0 && !pieces.isEmpty()) {
        const QcXzRect centre = pieces.front();
        covered.append({centre.minX - plan.centreBlend, centre.minZ - plan.centreBlend, centre.maxX + plan.centreBlend, centre.maxZ + plan.centreBlend});
    }
    for (const QcXzRect rect : std::as_const(covered)) {
        plan.minX = std::min(plan.minX, rect.minX);
        plan.minZ = std::min(plan.minZ, rect.minZ);
        plan.maxX = std::max(plan.maxX, rect.maxX);
        plan.maxZ = std::max(plan.maxZ, rect.maxZ);
    }
    if (style->overWater && style->wetland.bottom != qcAirBlockId) {
        spreadWetland();
    }
}

void QcVillageDraft::spreadWetland()
{
    // The wetland spreads from the pieces and boardwalks, not from the stairs down to land.
    QcVillagePlan::Wetland &wetland = plan.wetland;
    wetland.settings = style->wetland;
    const QList<QcXzRect> covered = pieces + roads;
    for (const QcXzRect rect : covered) {
        if (!stairs.contains(rect)) {
            wetland.wet.append({rect.minX, rect.minZ, rect.maxX, rect.maxZ});
        }
    }

    // Its columns are part of the village: no trees or plants grow there (decision E-403).
    // The village stays inside its region, so its chunks need no other plan.
    const int reach = wetland.settings.reach();
    const int regionX0 = region.x * region.spacing;
    const int regionZ0 = region.z * region.spacing;
    plan.minX = std::max(regionX0, plan.minX - reach);
    plan.minZ = std::max(regionZ0, plan.minZ - reach);
    plan.maxX = std::min(regionX0 + region.spacing - 1, plan.maxX + reach);
    plan.maxZ = std::min(regionZ0 + region.spacing - 1, plan.maxZ + reach);
}
