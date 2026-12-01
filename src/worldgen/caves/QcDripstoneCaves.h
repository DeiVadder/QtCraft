// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/worldgen/QcCaveBiomeDefinition.h"
#include "common/world/QcChunk.h"
#include "worldgen/caves/QcDripstoneCanvas.h"

#include <QList>

class QcCaveBiomes;
class QcContentRegistry;
class QcTerrainColumnGrid;

/*! \brief The dripstone of the cave biomes (decision E-1518), as \c {dripstone_caves} of the role
    model: in the cells of every cave biome with a \c {"dripstone"} object (QcCaveBiomes tells
    where they lie, decision E-1495) grow large dripstone (QcLargeDripstone), then dripstone
    clusters (QcDripstoneCluster), then pointed dripstone (QcDripstonePatch), each with the role
    model's number of tries per chunk at random cells of the whole height.

    A chunk decides from its own cells after the caves are carved, and every feature stays inside
    its chunk, so neighbouring chunks never wait for each other. Deterministic per seed and
    thread-safe. */
class QcDripstoneCaves
{
public:
    /*! The dripstone of the cave biomes of \a content found by \a biomes, for the world with
        \a seed. */
    QcDripstoneCaves(const QcContentRegistry &content, const QcCaveBiomes &biomes, quint64 seed);

    /*! Returns whether a cave biome of the content grows dripstone (in any generator version). */
    [[nodiscard]] bool any() const { return !m_biomes.isEmpty(); }

    /*! Grows the dripstone of \a chunk, whose caves are carved and whose terrain \a columns tell
        the surface and the cave biomes; nothing where no dripstone biome lies. */
    void build(QcChunk &chunk, const QcTerrainColumnGrid &columns) const;

    /*! Settles the pointed dripstone of \a chunk after the structures carved their corridors and
        rooms: a run of spikes that lost the solid block holding it disappears, one that lost its
        tip ends in a new tip; untouched runs stay as grown. \a columns tell the cave biomes. */
    void settle(QcChunk &chunk, const QcTerrainColumnGrid &columns) const;

private:
    // A run of pointed dripstone of one direction in a column: from `bottom` to `top`, both
    // included, pointing to `towards`.
    struct Run
    {
        int x = 0;
        int z = 0;
        int bottom = 0;
        int top = 0;
        QcBlockFace towards = QcBlockFace::Up;
    };

    // A cave biome that grows dripstone: its index in QcTerrainDefinitions::biomes, its blocks.
    struct Biome
    {
        int index = 0;
        QcDripstoneCanvas::Blocks blocks;
    };

    // Whether a column of `chunk` lies under the climate of any cave biome.
    [[nodiscard]] bool mayHold(const QcChunk &chunk, const QcTerrainColumnGrid &columns) const;
    // Whether the local cell `at` of `canvas`, the chunk at `pos`, lies in `biome`.
    [[nodiscard]] bool inBiome(const Biome &biome, QcChunkPos pos, QcBlockPos at, const QcDripstoneCanvas &canvas,
                               const QcTerrainColumnGrid &columns) const;
    void grow(QcChunk &chunk, const Biome &biome, const QcTerrainColumnGrid &columns) const;
    void settleColumn(QcChunk &chunk, int x, int z) const;
    void settleRun(QcChunk &chunk, const Run &run) const;

    const QcContentRegistry &m_content;
    const QcCaveBiomes &m_caveBiomes;
    quint64 m_seed = 0;
    QList<Biome> m_biomes; // NOLINT(qc-member-access): set only in the constructor
};
