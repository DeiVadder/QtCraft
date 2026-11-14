// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcWorldLabel.h"
#include "worldgen/end/QcEndIslands.h"
#include "worldgen/endcity/QcEndCityPlan.h"
#include "worldgen/endcity/QcEndCityTemplates.h"
#include "worldgen/generators/QcChunkFurnishing.h"
#include "worldgen/generators/QcLocatedPlace.h"
#include "worldgen/generators/QcRegionPlans.h"

#include <memory>
#include <optional>

class QcWorldGenerator;

/*! \brief The end cities of the outer islands (decisions E-1370 to E-1374): placed like the role
    model's structure set \c {end_cities} (one city at most in each region of spacing × spacing
    chunks, at a chunk drawn twice and averaged in the first spacing − separation chunks of each
    axis), on the highlands or midlands where the lowest of the four corners of a square of 5
    blocks lies at least minimumHeight high, grown by QcEndCityPlanner from the templates of
    QcEndCityTemplates.

    The plans are made from the seed and the islands' density alone and cached by region
    (QcRegionPlans), so every chunk writes its own cells in any order with the same result; the
    chests, the shellwards on guard and /locate come from the plans. A demonstration world's end
    stands one fixed small city near the arrival (setDemonstration()). Thread-safe, after
    setDemonstration(). */
class QcEndCities
{
public:
    /*! The chunks between the corners of two regions (the role model's spacing 20). */
    static constexpr int spacing = 20;
    /*! The chunks a city keeps from the next region's (the role model's separation 11). */
    static constexpr int separation = 11;
    /*! The lowest top of the rock a city starts on (the role model's 60). */
    static constexpr int minimumHeight = 60;
    /*! The side of a region in blocks. */
    static constexpr int regionSize = spacing * QcWorld::chunkSize;
    /*! The word /locate takes. */
    static constexpr QStringView locatable = u"end_city";

    /*! Plans on \a islands, which outlive it, with the templates of \a content, the draws from
        \a seed (the end's own seed); \a owner filters which cities are built
        (QcWorldGenerator::buildsStructure). */
    QcEndCities(const QcWorldGenerator &owner, const QcEndIslands &islands, std::shared_ptr<const QcContentRegistry> content, quint64 seed);

    /*! Returns what could not be resolved. */
    [[nodiscard]] const QStringList &warnings() const { return templates().warnings(); }
    /*! Returns whether the content has the templates of the cities. */
    [[nodiscard]] bool enabled() const { return templates().complete(); }
    /*! Stands the demonstration city with its first house at \a start on a deck of end stone,
        clear of \a keepClear, with a ship floating east of it (decision E-1378). */
    void setDemonstration(QcBlockPos start, QcXzRect keepClear);

    /*! Returns the plan of the city whose first house stands at \a start turned \a turns, its
        pieces drawn from \a seed, with the templates of the content. */
    [[nodiscard]] std::shared_ptr<const QcEndCityPlan> planAt(QcBlockPos start, int turns, quint64 seed) const;
    /*! Returns the city of the region \a regionX, \a regionZ, planned once; null without one. */
    [[nodiscard]] std::shared_ptr<const QcEndCityPlan> planOf(int regionX, int regionZ) const { return plans().planOf(regionX, regionZ); }
    /*! Returns the built cities with a column in \a area. */
    [[nodiscard]] QList<std::shared_ptr<const QcEndCityPlan>> plansIn(QcXzRect area) const;
    /*! Returns plansIn() of \a area from the plans made so far, never planning; none while a
        region near it is not planned yet. */
    [[nodiscard]] std::optional<QList<std::shared_ptr<const QcEndCityPlan>>> plannedIn(QcXzRect area) const;
    /*! Writes the cells of the cities in \a chunk, a demonstration city's deck of \a deckBlock. */
    void build(QcChunk &chunk, QcBlockId deckBlock) const;
    /*! Returns the chests, the shellwards on guard, the contents of machines and the item frames
        in the chunk \a pos. */
    [[nodiscard]] QcChunkFurnishing furnishingIn(QcChunkPos pos) const;
    /*! Returns whether a shellward stands guard or an item frame hangs in the chunk \a pos. */
    [[nodiscard]] bool hasResidentsIn(QcChunkPos pos) const;
    /*! Returns whether a city holds the cell \a at, from the plans made so far; none while a
        region near it is not planned yet. */
    [[nodiscard]] std::optional<bool> plannedHolds(QcBlockPos at) const;
    /*! Returns the city nearest to \a from within about \a reach blocks. */
    [[nodiscard]] QcLocateResult nearest(QcBlockPos from, int reach) const;
    /*! Returns the sign of the demonstration city in the chunk \a pos. */
    [[nodiscard]] QList<QcWorldLabel> labelsIn(QcChunkPos pos) const;

private:
    // The start and turns of the city of a region, before its pieces.
    struct Site
    {
        QcBlockPos start;
        int turns = 0;
    };

    // Where the region's city starts, if it has one: on the islands high enough, in its biomes.
    [[nodiscard]] std::optional<Site> siteOf(int regionX, int regionZ) const;
    [[nodiscard]] std::shared_ptr<const QcEndCityPlan> planRegion(int regionX, int regionZ) const;
    // Adds a ship east of the demonstration city `plan`, whose own plan has none.
    void addDemonstrationShip(QcEndCityPlan &plan) const;
    // The top of the outer islands' rock at `x`, `z` minus one (the role model's first occupied
    // height); -1 over the void.
    [[nodiscard]] int groundAt(const QcEndIslandField &field, int x, int z) const;
    [[nodiscard]] const QcRegionPlans<QcEndCityPlan> &plans() const { return m_plans; }
    [[nodiscard]] const QcEndIslands &islands() const { return m_islands; }

    // The templates of the pieces.
    [[nodiscard]] const QcEndCityTemplates &templates() const { return m_templates; }
    // The seed the sites and plans are drawn from.
    [[nodiscard]] quint64 citySeed() const { return m_seed; }

    const QcWorldGenerator &m_owner;
    const QcEndIslands &m_islands;
    QcEndCityTemplates m_templates;
    QcRegionPlans<QcEndCityPlan> m_plans;
    quint64 m_seed = 0;
    quint64 m_lootSeed = 0;
};
