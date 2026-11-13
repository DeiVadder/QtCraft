// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcChunk.h"
#include "worldgen/end/QcEndDensity.h"
#include "worldgen/end/QcEndFieldCache.h"
#include "worldgen/end/QcEndIslandField.h"
#include "worldgen/end/QcEndRockGrid.h"
#include "worldgen/terrain/QcSimplexNoise.h"

#include <optional>

/*! \brief The biomes of the end, assigned per chunk as in the role model (decision E-1351). */
enum class QcEndBiome : quint8 {
    /*! The main island and the empty ring around it: chunks within 64 of the middle. */
    Main,
    /*! The middles of the outer islands: the island value at the chunk above 40. */
    Highlands,
    /*! Their slopes: from 0 to 40. */
    Midlands,
    /*! Their edges: from -20 to below 0. */
    Barrens,
    /*! The void between them, with small floating islands: below -20. */
    SmallIslands,
};

/*! \brief The outer islands of the end beyond the empty ring (decision E-1350): their rock from
    the role model's 3D density (QcEndDensity on the corners of cells of 8 × 4 × 8 blocks,
    interpolated per block by QcEndRockGrid) and the biome of each chunk from the island
    function. Thread-safe; the fields of regionField() come from a bounded cache. */
class QcEndOuterIslands
{
public:
    /*! The side of a region of regionField(), in chunks. */
    static constexpr int regionChunks = 16;

    /*! Builds the outer islands of \a seed (the end's own seed). */
    explicit QcEndOuterIslands(quint64 seed);

    /*! Returns the field of islands for the columns \a blocks. */
    [[nodiscard]] QcEndIslandField fieldFor(QcXzRect blocks) const { return QcEndIslandField(m_islands, blocks); }
    /*! Returns a field that covers the chunk \a pos and the chunks beside it: the one of its
        region of regionChunks × regionChunks chunks, built once and kept in a bounded cache. Its
        answers for these chunks equal those of fieldFor() for any rectangle that covers them. */
    [[nodiscard]] std::shared_ptr<const QcEndIslandField> regionField(QcChunkPos pos) const;
    /*! Returns the density of the rock. */
    [[nodiscard]] const QcEndDensity &density() const { return m_density; }
    /*! Returns the corner columns around the columns \a blocks with the islands of \a field,
        which covers them. */
    [[nodiscard]] QcEndRockGrid rockFor(const QcEndIslandField &field, QcXzRect blocks) const { return {density(), field, blocks}; }
    /*! Returns the highest run of rock of the column \a x, \a z with the islands of \a field;
        none over the void. */
    [[nodiscard]] std::optional<QcEndColumn> columnAt(const QcEndIslandField &field, int x, int z) const;
    /*! Returns whether the chunk \a pos lies within 64 chunks of the middle, the main island
        and the empty ring, whose biome is QcEndBiome::Main. */
    [[nodiscard]] static bool withinTheRing(QcChunkPos pos);
    /*! Returns the biome of the chunk \a pos with the islands of \a field (which covers it). */
    [[nodiscard]] static QcEndBiome biomeOf(const QcEndIslandField &field, QcChunkPos pos);

private:
    QcSimplexNoise m_islands;
    QcEndDensity m_density;
    mutable QcEndFieldCache m_regions;
};
