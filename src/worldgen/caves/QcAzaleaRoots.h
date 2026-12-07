// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcChunkPos.h"
#include "common/geometry/QcXzRect.h"
#include "worldgen/caves/QcCaveBiomes.h"

#include <QHash>
#include <QList>

#include <optional>

class QcChunk;
class QcContentRegistry;
class QcTerrainColumnGrid;
class QcTerrainGenerator;
struct QcTerrainDefinitions;
struct QcVillagePlan;

/*! \brief The trees that grow above the cave biomes from their ceilings (decision E-1496), as the
    role model's rooted azalea trees (the root system feature): about \c {perChunk} sites per
    chunk at a random column and height; from a site in a cave biome, below a ceiling at most
    \c {scanRange} blocks above it, a column of rooted dirt rises through the rock to dry land, the
    tree grows on top, and hanging roots hang from the ceiling around the column.

    Decided from the noise of the caves and the terrain columns alone, so every chunk a tree or
    its roots reach into sees the same sites. Thread-safe (only reads). */
class QcAzaleaRoots
{
public:
    /*! How far above a site its ceiling may lie (the role model's environment scan of 12). */
    static constexpr int scanRange = 12;
    /*! The tallest root column (the role model's 100). */
    static constexpr int maxColumn = 100;
    /*! Attempts to hang a root around the column, and how far from it they go sideways and up or
        down (the role model's 20, 3 and 2). \qcshared */
    static constexpr int hangingAttempts = 20;
    static constexpr int hangingRadius = 3;
    static constexpr int hangingSpan = 2;

    /*! \brief One tree with its roots: the site on the ceiling (the air cell below it), the
        lowest root block and the base of the tree (the cell above the top root block).
        \qcfields */
    struct Site
    {
        QcBlockPos ceiling;
        QcBlockPos base;
        int biome = 0;
    };

    /*! The trees of the cave biomes of \a content found by \a biomes in the world of
        \a generator with \a definitions, from \a seed. */
    QcAzaleaRoots(const QcTerrainGenerator &generator, const QcContentRegistry &content, const QcTerrainDefinitions &definitions,
                  const QcCaveBiomes &biomes, quint64 seed);

    /*! Returns the trees whose crowns or roots may reach into the chunk at \a pos, with the
        terrain \a columns around it (columns outside it come from the generator). */
    [[nodiscard]] QList<Site> sitesNear(QcChunkPos pos, const QcTerrainColumnGrid &columns) const;
    /*! Builds the trees reaching into \a chunk with its \a columns, none near \a village (may be
        null) or a surface structure. */
    void build(QcChunk &chunk, const QcTerrainColumnGrid &columns, const QcVillagePlan *village) const;

private:
    // A cave biome with trees, its blocks and feature resolved.
    struct Trees
    {
        double perChunk = 0.0;
        int feature = -1;
        QcBlockId root = qcAirBlockId;
        QcBlockId hanging = qcAirBlockId;
    };

    [[nodiscard]] QList<Site> sitesInChunk(QcChunkPos chunk, QcXzRect area, const QcTerrainColumnGrid &columns) const;
    [[nodiscard]] std::optional<Site> siteOfTry(int x, int z, int attempt, const QcTerrainColumnGrid &columns) const;
    [[nodiscard]] std::optional<Site> siteAt(QcBlockPos start, const QcTerrainColumn &column) const;
    [[nodiscard]] QcTerrainColumn columnAt(int x, int z, const QcTerrainColumnGrid &columns) const;
    void buildRoots(QcChunk &chunk, const Site &site, const Trees &trees) const;
    void hangRoots(QcChunk &chunk, const Site &site, const Trees &trees) const;

    const QcTerrainGenerator &m_generator;
    const QcTerrainDefinitions &m_definitions;
    const QcCaveBiomes &m_biomes;
    quint64 m_seed = 0;
    QHash<int, Trees> m_trees;
    double m_mostPerChunk = 0.0;
};
