// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcChunk.h"
#include "worldgen/generators/QcChunkFurnishing.h"
#include "worldgen/generators/QcPlanCache.h"
#include "worldgen/structures/QcCoastalTowerPlanner.h"

#include <memory>
#include <vector>

/*! \brief Builds the coastal towers of the terrain generator into its chunks (decision E-605): each
    chunk writes its own cells of the tower of every region it overlaps (a tower stays inside its
    region; QcCoastalTowerPlanner, plans cached by region), in any order with the same result.

    Under the footprint the foundation block fills everything that is not ground from below the
    floor down to the ground (at most \c {maxFoundation} blocks); above the floor the footprint
    is cleared (trees, plants) up to a few blocks over the structure, which is then written; no
    trees, plants or surface pools grow near a tower (footprintsNear()), so none is cut or left
    floating. The chests' loot and spawners of the structure come with furnishingIn().
    Thread-safe. */
class QcCoastalTowerGenerator
{
public:
    QcCoastalTowerGenerator(const QcTerrainGenerator &terrain, const QcContentRegistry &content, quint64 seed);

    /*! Returns the planner whose towers this generator builds. */
    const QcCoastalTowerPlanner &planner() const { return m_planner; }
    /*! Returns the tower of the region \a regionX, \a regionZ, planned once (null without one):
        the planner's, unless a neighbouring region's of higher priority stands closer than
        \c {minDistance} (decision E-857). */
    [[nodiscard]] std::shared_ptr<const QcCoastalTowerPlan> planOf(int regionX, int regionZ) const;
    /*! Returns planOf() of the region \a regionX, \a regionZ when the terrain builds it
        (QcWorldGenerator::buildsStructure with reachOf()), else null: what the chunks, their
        furnishing and /locate see. */
    [[nodiscard]] std::shared_ptr<const QcCoastalTowerPlan> builtPlanOf(int regionX, int regionZ) const;
    /*! Returns the columns the tower \a plan writes: its footprint and the doorstep beside it. */
    [[nodiscard]] static QcXzRect reachOf(const QcCoastalTowerPlan &plan) { return plan.footprint().grown(1); }
    /*! Returns the towers whose cells may lie in the chunk \a pos (their footprint or the
        doorstep beside it), built or not (planning). */
    QList<std::shared_ptr<const QcCoastalTowerPlan>> plansTouching(QcChunkPos pos) const;
    /*! Returns the plans of plansTouching() for \a pos that the terrain builds (builtPlanOf()). */
    QList<std::shared_ptr<const QcCoastalTowerPlan>> builtPlansTouching(QcChunkPos pos) const;
    /*! Returns the footprints of the towers within \a margin columns of the chunk \a pos: the
        terrain generator places no features and no surface pools there, like near surface
        structures. */
    QList<QcXzRect> footprintsNear(QcChunkPos pos, int margin) const;
    /*! Writes the cells of the towers touching \a chunk into it, with their foundations, cleared
        columns and the opening in front of the door. Builds after the terrain's features and
        surface pools, before the villages. */
    void build(QcChunk &chunk) const;
    /*! Returns the chests (with their loot tables and seeds) and spawners of the towers'
        structures in the chunk \a pos. */
    [[nodiscard]] QcChunkFurnishing furnishingIn(QcChunkPos pos) const;

private:
    // The planner's tower of a region before the spacing, planned once.
    [[nodiscard]] std::shared_ptr<const QcCoastalTowerPlan> plannedOf(int regionX, int regionZ) const;
    // Whether a neighbouring region's tower of higher priority comes closer than `minDistance`.
    bool crowded(const QcCoastalTowerPlan &plan) const;
    // The squared distance from a point to the nearest column of a region, both in doubled world
    // coordinates.
    [[nodiscard]] qint64 regionDistanceSquared(int regionX, int regionZ, int doubledX, int doubledZ) const;
    // The towers whose footprint lies within `margin` columns of the chunk.
    QList<std::shared_ptr<const QcCoastalTowerPlan>> plansNear(QcChunkPos pos, int margin) const;
    void build(QcChunk &chunk, const QcCoastalTowerPlan &plan) const;
    // Clears the column above the floor and fills it below the floor down to the ground.
    void prepareColumn(QcChunk &chunk, const QcCoastalTowerPlan &plan, int x, int z) const;

    const QcTerrainGenerator &m_terrain;
    QcCoastalTowerPlanner m_planner;
    quint64 m_seed = 0;
    // Per block state: ground a foundation stands on (solid, opaque, no liquid).
    std::vector<bool> m_ground;
    // Regions whose plans are kept at most; beyond, the cache starts over.
    static constexpr qsizetype cacheCapacity = 1024;
    // Plans after the spacing rule, and before it (what the neighbours compare).
    QcPlanCache<qint64, std::shared_ptr<const QcCoastalTowerPlan>> m_plans{cacheCapacity};
    QcPlanCache<qint64, std::shared_ptr<const QcCoastalTowerPlan>> m_planned{cacheCapacity};
};
