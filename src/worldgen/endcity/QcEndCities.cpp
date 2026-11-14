// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/endcity/QcEndCities.h"

#include "common/core/QcBlockFace.h"
#include "common/core/QcIntMath.h"
#include "worldgen/endcity/QcEndCityPlanner.h"
#include "worldgen/generators/QcWorldGenerator.h"
#include "worldgen/terrain/QcNoise.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using namespace Qt::StringLiterals;

namespace {

using Plan = QcEndCityPlan;
using PlanPointer = std::shared_ptr<const QcEndCityPlan>;

// The blocks a city reaches beyond its region at most: its reach around the start's chunk.
constexpr int reachBlocks = (Plan::reachChunks + 1) * QcWorld::chunkSize;
// The regions one /locate plans at most, on the tick thread: those of the empty ring cost
// nothing, so a search from the main island reaches past it.
constexpr qsizetype maxLocatedRegions = 160;
// The draws for a city's start; its pieces take their own.
constexpr quint64 siteSalt = 10387313;
// The seeds a demonstration world tries for a small city that fits.
constexpr quint64 demonstrationSeeds = 4000;
// The pieces of a demonstration city: enough for a tower with a bridge, few enough to stand
// beside the arrival.
constexpr qsizetype fewestDemonstrationPieces = 24;
constexpr qsizetype mostDemonstrationPieces = 48;
// The blocks of end stone under a demonstration city's first house.
constexpr int deckDepth = 3;
constexpr int deckMargin = 3;
// Where a demonstration city's ship floats (its own plan has none): this many blocks east of the
// city and above its first floor.
constexpr int demonstrationShipGap = 6;
constexpr int demonstrationShipRise = 2;

// The cell holding the point `at`.
QcBlockPos cellOf(const QcVec3 &at)
{
    return {static_cast<int>(std::floor(at.x)), static_cast<int>(std::floor(at.y)), static_cast<int>(std::floor(at.z))};
}

// The rectangle of columns of `box`.
QcXzRect columnsOf(const QcBlockBox &box)
{
    return {box.low.x, box.low.z, box.high.x, box.high.z};
}

// The smallest rectangle around `a` and `b`.
QcXzRect around(QcXzRect a, QcXzRect b)
{
    return {std::min(a.minX, b.minX), std::min(a.minZ, b.minZ), std::max(a.maxX, b.maxX), std::max(a.maxZ, b.maxZ)};
}

// The part of `a` inside `b` (they intersect).
QcXzRect within(QcXzRect a, QcXzRect b)
{
    return {std::max(a.minX, b.minX), std::max(a.minZ, b.minZ), std::min(a.maxX, b.maxX), std::min(a.maxZ, b.maxZ)};
}

// Whether a demonstration city of `plan` is small enough, has a fat tower with its chests and
// keeps clear of `keepClear`.
bool fitsAsDemonstration(const Plan &plan, QcXzRect keepClear)
{
    const bool chests = std::ranges::any_of(plan.pieces, [](const QcEndCityPiece &piece) { return piece.kind == QcEndCityPiece::Kind::FatTowerTop; });
    const bool bridge = std::ranges::any_of(plan.pieces, [](const QcEndCityPiece &piece) { return piece.kind == QcEndCityPiece::Kind::BridgePiece; });
    const bool ship = std::ranges::any_of(plan.pieces, [](const QcEndCityPiece &piece) { return piece.kind == QcEndCityPiece::Kind::Ship; });
    const bool whole = std::ranges::all_of(plan.pieces, [&plan](const QcEndCityPiece &piece) {
        const QcXzRect columns = columnsOf(piece.box());
        return plan.reach.contains(columns.minX, columns.minZ) && plan.reach.contains(columns.maxX, columns.maxZ);
    });
    const qsizetype count = plan.pieces.size();
    return chests && bridge && !ship && whole && count >= fewestDemonstrationPieces && count <= mostDemonstrationPieces
           && !plan.bounds.intersects(keepClear);
}

// Adds `placement` of a piece to `plan` with what its template furnishes inside the plan's reach:
// chests, shellwards, the contents of machines and the item frames.
void addPlacement(Plan &plan, QcStructurePlacement placement)
{
    const QcStructure &structure = placement.structure();
    for (const QcStructureDefinition::Loot &loot : structure.loot) {
        const QcBlockPos at = placement.toWorld(loot.at);
        if (plan.reach.contains(at.x, at.z)) {
            plan.chests.append({at, loot.table});
        }
    }
    for (const QcStructureDefinition::Mob &mob : structure.mobs) {
        const QcBlockPos at = cellOf(placement.toWorld(mob.at));
        if (plan.reach.contains(at.x, at.z)) {
            plan.sentries.append({at, mob.mob});
        }
    }
    for (QcStructureDefinition::Contents contents : structure.contents) {
        contents.at = placement.toWorld(contents.at);
        if (plan.reach.contains(contents.at.x, contents.at.z)) {
            plan.contents.append(std::move(contents));
        }
    }
    for (const QcStructureDefinition::Hanging &hanging : structure.hangings) {
        // Its wall too, so a frame at the edge of the reach does not hang where no wall comes.
        const QcStructureDefinition::Hanging frame = placement.toWorld(hanging);
        const QcFaceOffset out = qcFaceOffset(frame.face);
        const QcBlockPos wall = frame.at.offset(-out.dx, -out.dy, -out.dz);
        if (plan.reach.contains(frame.at.x, frame.at.z) && plan.reach.contains(wall.x, wall.z)) {
            plan.frames.append(frame);
        }
    }
    plan.placements.append(std::move(placement));
}

// The entries of `entries` whose cell lies in the chunk `pos`.
template<typename Entry>
QList<Entry> inChunk(const QList<Entry> &entries, QcChunkPos pos)
{
    QList<Entry> found;
    std::ranges::copy_if(entries, std::back_inserter(found), [pos](const Entry &entry) { return entry.at.chunk() == pos; });
    return found;
}

// Writes the cells of `deck` in `chunk` with `block`.
void writeDeck(QcChunk &chunk, const QcBlockBox &deck, QcBlockId block)
{
    const QcXzRect columns = QcXzRect::ofChunk(chunk.pos());
    for (int x = std::max(deck.low.x, columns.minX); x <= std::min(deck.high.x, columns.maxX); ++x) {
        for (int z = std::max(deck.low.z, columns.minZ); z <= std::min(deck.high.z, columns.maxZ); ++z) {
            for (int y = deck.low.y; y <= deck.high.y; ++y) {
                chunk.setBlock(x - columns.minX, y, z - columns.minZ, block);
            }
        }
    }
}

// Writes the templates of `city` that reach into `chunk`, in the order of its pieces (a later one
// overwrites an earlier one).
void writePlacements(QcChunk &chunk, const Plan &city)
{
    for (const QcStructurePlacement &placement : city.placements) {
        if (placement.overlaps(chunk.pos())) {
            placement.writeInto(chunk);
        }
    }
}

} // namespace

QcEndCities::QcEndCities(const QcWorldGenerator &owner, const QcEndIslands &islands, std::shared_ptr<const QcContentRegistry> content, quint64 seed)
    : m_owner(owner)
    , m_islands(islands)
    , m_templates(std::move(content))
    , m_plans(0, {})
    , m_seed(qcMixSeed(seed, siteSalt))
    , m_lootSeed(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_city_treasure"_s)))
{
    if (enabled()) {
        m_plans.setPlanner(regionSize, [this](int regionX, int regionZ) { return planRegion(regionX, regionZ); });
    }
}

void QcEndCities::setDemonstration(QcBlockPos start, QcXzRect keepClear)
{
    if (!enabled()) {
        return;
    }
    PlanPointer chosen;
    for (quint64 seed = 1; seed <= demonstrationSeeds && !chosen; ++seed) {
        PlanPointer plan = planAt(start, 0, seed);
        if (fitsAsDemonstration(*plan, keepClear)) {
            chosen = std::move(plan);
        }
    }
    if (!chosen) {
        return;
    }
    auto withDeck = std::make_shared<Plan>(*chosen);
    const QcBlockBox base = withDeck->pieces.constFirst().box();
    withDeck->deck = QcBlockBox{{base.low.x - deckMargin, base.low.y - deckDepth, base.low.z - deckMargin},
                                {base.high.x + deckMargin, base.low.y - 1, base.high.z + deckMargin}};
    withDeck->bounds = around(withDeck->bounds, columnsOf(*withDeck->deck));
    addDemonstrationShip(*withDeck);
    m_plans.keepClearOf(withDeck->bounds.grown(reachBlocks));
    m_plans.addDemonstration(std::move(withDeck));
}

void QcEndCities::addDemonstrationShip(QcEndCityPlan &plan) const
{
    const QcBlockBox base = plan.pieces.constFirst().box();
    QcEndCityPiece ship;
    ship.kind = QcEndCityPiece::Kind::Ship;
    ship.origin = {plan.bounds.maxX + demonstrationShipGap, base.low.y + demonstrationShipRise, base.low.z};
    ship.group = -1;
    std::optional<QcStructurePlacement> placement = templates().placementOf(ship);
    if (!placement) {
        return;
    }
    plan.pieces.append(ship);
    plan.bounds = around(plan.bounds, columnsOf(ship.box()));
    addPlacement(plan, std::move(*placement));
}

std::shared_ptr<const QcEndCityPlan> QcEndCities::planAt(QcBlockPos start, int turns, quint64 seed) const
{
    auto plan = std::make_shared<Plan>();
    plan->start = start;
    plan->turns = turns;
    plan->pieces = QcEndCityPlanner(qcMixSeed(citySeed(), seed)).plan(start, turns);
    const QcChunkPos chunk = start.chunk();
    const QcXzRect first = QcXzRect::ofChunk(chunk);
    constexpr int reach = Plan::reachChunks * QcWorld::chunkSize;
    plan->reach = {first.minX - reach, first.minZ - reach, first.maxX + reach, first.maxZ + reach};
    plan->bounds = columnsOf(plan->pieces.constFirst().box());
    for (const QcEndCityPiece &piece : std::as_const(plan->pieces)) {
        const QcXzRect columns = columnsOf(piece.box());
        if (columns.intersects(plan->reach)) {
            plan->bounds = around(plan->bounds, within(columns, plan->reach));
        }
        if (std::optional<QcStructurePlacement> placement = templates().placementOf(piece)) {
            addPlacement(*plan, std::move(*placement));
        }
    }
    return plan;
}

std::optional<QcEndCities::Site> QcEndCities::siteOf(int regionX, int regionZ) const
{
    // The role model's triangular spread: two draws averaged in each axis.
    const quint64 regionSeed = qcMixSeed(qcMixSeed(citySeed(), static_cast<quint32>(regionX)), static_cast<quint32>(regionZ));
    constexpr quint64 spread = spacing - separation;
    const auto draw = [regionSeed](quint64 index) { return static_cast<int>(qcMixSeed(regionSeed, index) % spread); };
    const QcChunkPos chunk{regionX * spacing + (draw(1) + draw(2)) / 2, regionZ * spacing + (draw(3) + draw(4)) / 2};
    const int turns = static_cast<int>(qcMixSeed(regionSeed, 5) % 4);
    if (QcEndOuterIslands::withinTheRing(chunk)) {
        return std::nullopt;
    }
    const std::shared_ptr<const QcEndIslandField> field = islands().outer().regionField(chunk);
    const QcEndBiome biome = QcEndOuterIslands::biomeOf(*field, chunk);
    if (biome != QcEndBiome::Highlands && biome != QcEndBiome::Midlands) {
        return std::nullopt;
    }

    // The lowest of the four corners of a square of 5 blocks, turned with the city.
    const QcXzRect columns = QcXzRect::ofChunk(chunk);
    const int x = columns.minX + 7;
    const int z = columns.minZ + 7;
    const QcBlockPos corner = QcEndCityPiece::turned({5, 0, 5}, turns);
    const int lowest = std::min({groundAt(*field, x, z), groundAt(*field, x, z + corner.z), groundAt(*field, x + corner.x, z),
                                 groundAt(*field, x + corner.x, z + corner.z)});
    if (lowest < minimumHeight) {
        return std::nullopt;
    }
    return Site{{x, lowest, z}, turns};
}

int QcEndCities::groundAt(const QcEndIslandField &field, int x, int z) const
{
    const std::optional<QcEndColumn> column = islands().outer().columnAt(field, x, z);
    return column ? column->top - 1 : -1;
}

std::shared_ptr<const QcEndCityPlan> QcEndCities::planRegion(int regionX, int regionZ) const
{
    const std::optional<Site> site = siteOf(regionX, regionZ);
    if (!site) {
        return nullptr;
    }
    const quint64 seed = qcMixSeed(qcMixSeed(citySeed(), static_cast<quint32>(regionX) + 1U), static_cast<quint32>(regionZ));
    const PlanPointer plan = planAt(site->start, site->turns, seed);
    return m_owner.buildsStructure(plan->bounds) ? plan : nullptr;
}

QList<std::shared_ptr<const QcEndCityPlan>> QcEndCities::plansIn(QcXzRect area) const
{
    QList<PlanPointer> plans = this->plans().plansIn(area.grown(reachBlocks));
    plans.removeIf([area](const PlanPointer &plan) { return !plan->touches(area); });
    return plans;
}

std::optional<QList<std::shared_ptr<const QcEndCityPlan>>> QcEndCities::plannedIn(QcXzRect area) const
{
    std::optional<QList<PlanPointer>> plans = this->plans().plannedIn(area.grown(reachBlocks));
    if (plans) {
        plans->removeIf([area](const PlanPointer &plan) { return !plan->touches(area); });
    }
    return plans;
}

void QcEndCities::build(QcChunk &chunk, QcBlockId deckBlock) const
{
    const QcXzRect columns = QcXzRect::ofChunk(chunk.pos());
    const QList<PlanPointer> cities = plansIn(columns);
    for (const PlanPointer &city : cities) {
        if (!city->reach.contains(columns.minX, columns.minZ)) {
            continue;
        }
        if (city->deck) {
            writeDeck(chunk, *city->deck, deckBlock);
        }
        writePlacements(chunk, *city);
    }
}

QcChunkFurnishing QcEndCities::furnishingIn(QcChunkPos pos) const
{
    QcChunkFurnishing furnishing;
    const QList<PlanPointer> cities = plansIn(QcXzRect::ofChunk(pos));
    for (const PlanPointer &city : cities) {
        for (const QcStructureDefinition::Loot &chest : city->chests) {
            if (chest.at.chunk() == pos) {
                furnishing.chests.append({chest.at, chest.table, QcChunkFurnishing::chestSeed(m_lootSeed, chest.at)});
            }
        }
        furnishing.residents.append(inChunk(city->sentries, pos));
        furnishing.contents.append(inChunk(city->contents, pos));
        furnishing.hangings.append(inChunk(city->frames, pos));
    }
    return furnishing;
}

bool QcEndCities::hasResidentsIn(QcChunkPos pos) const
{
    const QList<PlanPointer> cities = plansIn(QcXzRect::ofChunk(pos));
    return std::ranges::any_of(cities, [pos](const PlanPointer &city) {
        return std::ranges::any_of(city->sentries, [pos](const QcChunkFurnishing::Resident &sentry) { return sentry.at.chunk() == pos; })
               || std::ranges::any_of(city->frames, [pos](const QcStructureDefinition::Hanging &frame) { return frame.at.chunk() == pos; });
    });
}

std::optional<bool> QcEndCities::plannedHolds(QcBlockPos at) const
{
    const std::optional<QList<PlanPointer>> cities = plannedIn({at.x, at.z, at.x, at.z});
    if (!cities) {
        return std::nullopt;
    }
    return std::ranges::any_of(*cities, [at](const PlanPointer &city) { return city->holds(at); });
}

QcLocateResult QcEndCities::nearest(QcBlockPos from, int reach) const
{
    return plans().nearest(from, reach, maxLocatedRegions);
}

QList<QcWorldLabel> QcEndCities::labelsIn(QcChunkPos pos) const
{
    QList<QcWorldLabel> labels;
    for (const PlanPointer &city : plans().demonstrations()) {
        const QcBlockBox base = city->pieces.constFirst().box();
        const QcVec3 at{base.low.x + 5.0, base.low.y + 2.5, base.high.z + 2.5};
        if (cellOf(at).chunk() == pos) {
            labels.append({at, u"structure.qtcraft.end_city"_s, {}, true});
        }
        // The ship's sign hangs beside its hull, towards the city.
        for (const QcEndCityPiece &piece : city->pieces) {
            const QcBlockBox ship = piece.box();
            const QcVec3 side{ship.low.x - 1.5, ship.low.y + 9.5, (ship.low.z + ship.high.z) / 2.0 + 0.5};
            if (piece.kind == QcEndCityPiece::Kind::Ship && cellOf(side).chunk() == pos) {
                labels.append({side, u"structure.qtcraft.end_arrival.ship"_s, {}, true});
            }
        }
    }
    return labels;
}
