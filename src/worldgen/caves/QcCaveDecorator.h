// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "worldgen/caves/QcCaveBiomes.h"
#include "worldgen/caves/QcGlowLichen.h"
#include "worldgen/terrain/QcNoise.h"

#include <QHash>
#include <QList>
#include <QSet>

class QcChunk;
class QcContentRegistry;
class QcTerrainColumnGrid;

/*! \brief Lays the covers, plants, hanging plants and clay pools of the cave biomes on the floors
    and ceilings of the caves of a chunk (decision E-1495), after the caves, their liquids, the
    dungeons and the mine shafts: moss and its plants on the floors, moss with cave vines and spore
    blossoms on the ceilings, patches of clay with pools and dripleaves, as the role model's
    vegetation patches of the lush caves. Before them the glow lichen grows in every cave from
    generator version 4 on (QcGlowLichen, decision E-1536).

    Each cell decides by noise and random values of its position alone, so a chunk decorates the
    same whatever its neighbours hold; a pool keeps off the chunk's border. Deterministic per seed
    and thread-safe. */
class QcCaveDecorator
{
public:
    /*! Decorates with the cave biomes of \a content found by \a biomes, from \a seed. */
    QcCaveDecorator(const QcContentRegistry &content, const QcCaveBiomes &biomes, quint64 seed);

    /*! Sets the world generator version to \a version (the glow lichen's). */
    void setVersion(int version) { m_lichen.setVersion(version); }
    /*! Decorates the caves of \a chunk, whose terrain \a columns tell the cave biomes. */
    void decorate(QcChunk &chunk, const QcTerrainColumnGrid &columns) const;

private:
    // A weighted plant table with its blocks resolved.
    struct Plants
    {
        double density = 0.0;
        QList<std::pair<QcBlockId, int>> plants;
        int total = 0;
    };
    // A cave biome with its blocks resolved.
    struct Biome
    {
        QSet<QcBlockId> replaces;
        QcBlockId floor = qcAirBlockId;
        double floorCover = 0.0;
        Plants floorPlants;
        QcBlockId ceiling = qcAirBlockId;
        double ceilingCover = 0.0;
        Plants ceilingPlants;
        QcBlockId vine = qcAirBlockId;
        QcBlockId litVine = qcAirBlockId;
        QcBlockId vineCeiling = qcAirBlockId;
        double vineChance = 0.0;
        double litChance = 0.0;
        QList<QcCaveHanging::Length> lengths;
        QcBlockId clay = qcAirBlockId;
        QcBlockId liquid = qcAirBlockId;
        double clayCover = 0.0;
        double poolShare = 0.0;
        int clayDepth = 3;
        Plants clayPlants;
    };
    // One cell of a chunk, in local coordinates, with its column's world coordinates.
    struct Cell
    {
        int lx = 0;
        int y = 0;
        int lz = 0;
        int x = 0;
        int z = 0;
    };

    [[nodiscard]] Plants plantsOf(const QcVegetationLayer &layer) const;
    [[nodiscard]] Biome biomeOf(const QcCaveBiomeDefinition &cave) const;
    // Whether the share `cover` of the cells is covered at `cell` by the patches of `noise`.
    [[nodiscard]] bool covered(const QcNoise &noise, double cover, const Cell &cell) const;
    // Decorates the cells of the column `lx`, `lz` of `chunk`, whose terrain is `column`.
    void decorateColumn(QcChunk &chunk, const QcTerrainColumn &column, int lx, int lz) const;
    void decorateFloor(QcChunk &chunk, const Biome &biome, const Cell &cell) const;
    void decorateCeiling(QcChunk &chunk, const Biome &biome, const Cell &cell) const;
    void layClay(QcChunk &chunk, const Biome &biome, const Cell &cell) const;
    [[nodiscard]] bool walledIn(const QcChunk &chunk, const Cell &cell) const;
    void hangVine(QcChunk &chunk, const Biome &biome, const Cell &cell) const;
    // Places a plant of `plants` at `cell` (air) by the random value `roll`: two-high plants
    // with their upper half, big dripleaves on their stems, facing a side chosen by position.
    void placePlant(QcChunk &chunk, const Plants &plants, const Cell &cell, double roll) const;
    void placeColumnPlant(QcChunk &chunk, QcBlockId head, const Cell &cell, const QString &facing) const;

    const QcContentRegistry &m_content;
    const QcCaveBiomes &m_biomes;
    quint64 m_seed = 0;
    QHash<int, Biome> m_resolved;
    QcNoise m_floorNoise;
    QcNoise m_ceilingNoise;
    QcNoise m_clayNoise;
    QcNoise m_poolNoise;
    QcGlowLichen m_lichen;
};
