// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/blockrules/QcChorusSketch.h"
#include "common/world/QcChunk.h"
#include "worldgen/end/QcEndBlocks.h"
#include "worldgen/end/QcEndIslands.h"
#include "worldgen/end/QcEndRockGrid.h"

#include <QList>

/*! \brief The chorus plants of the end's highlands (decision E-1364), as the role model's feature
    \c {chorus_plant} places them: in each chunk of the biome 0 to 4 plants, each in a random column
    of the chunk on the top of its rock (the density of the outer islands, QcEndRockGrid), grown
    whole by the rules of the flowers (QcChorusSketch::growPlant) up to 7 blocks from their first
    stem.

    Pure functions of the seed and the chunk: the plants of one chunk grow together in one sketch
    over the rock of the islands, so a chunk asks the chunks beside it for the plants that reach in
    and gets the same plants in any order of generation. Thread-safe. */
class QcEndChorus
{
public:
    /*! The biome the plants grow in (the role model's end_highlands). */
    static constexpr QcEndBiome biome = QcEndBiome::Highlands;
    /*! The most plants of one chunk (the role model's count 0 to 4). */
    static constexpr int mostPerChunk = 4;

    /*! Builds the plants of \a seed (the end's own seed). */
    explicit QcEndChorus(quint64 seed);

    /*! Returns the cells of the plants that start in the chunk \a source of \a islands, read
        with \a field (which covers the source and the chunks beside it); none outside the
        biome. */
    [[nodiscard]] QList<QcChorusSketch::Grown> plantsOf(const QcEndIslands &islands, const QcEndIslandField &field, QcChunkPos source) const;
    /*! Writes the stems and flowers of \a blocks of the plants that reach into \a chunk of
        \a islands, each stem joined to the cells of its plant. */
    void build(QcChunk &chunk, const QcEndIslands &islands, const QcEndBlocks &blocks) const;

private:
    // The plants of `source` in a sketch over the rock of `islands` (`grid` covers the columns the
    // plants reach and the one beyond), for `build()` to read.
    [[nodiscard]] QcChorusSketch sketchOf(const QcEndIslands &islands, const QcEndIslandField &field, const QcEndRockGrid &grid, QcChunkPos source) const;

    quint64 m_seed = 0;
};
