// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcChunk.h"
#include "worldgen/end/QcEndOuterIslands.h"
#include "worldgen/end/QcEndSmallIslands.h"
#include "worldgen/terrain/QcNoise.h"

#include <optional>

/*! \brief The islands of end stone in the void of the end: the main island around the origin
    (decision E-1182), a dome of about 100 blocks radius with a ragged coast and a jagged underside
    that hangs down like a cone, as in the role model; beyond an empty ring the outer islands of the
    role model's island function (QcEndOuterIslands, decision E-1350) and the small floating
    islands of their small-island biome (QcEndSmallIslands, decision E-1352).

    Each block is a pure function of the seed and its position, so chunks fit together in any
    order of generation. A map asks with one QcEndIslandField for all its columns (fieldFor());
    a chunk and the overloads without a field take that of the column's region
    (QcEndOuterIslands::regionField()). Thread-safe. */
class QcEndIslands
{
public:
    /*! The radius of the main island without its ragged coast. */
    static constexpr int mainRadius = 92;
    /*! The farthest the coast reaches: short of the arrival platform at x 98 to 102, so the
        arrival always stands over the void, as in the role model. */
    static constexpr int outerRadius = 97;
    /*! The height the main island's top sinks to at its coast. */
    static constexpr int coastTop = 56;

    /*! Builds the islands of \a seed (the end's own seed). */
    explicit QcEndIslands(quint64 seed);

    /*! Returns the field of the outer islands for the columns \a blocks and the chunks beside
        them, whose small islands may reach in. */
    [[nodiscard]] QcEndIslandField fieldFor(QcXzRect blocks) const;
    /*! Returns the highest run of rock of the column \a x, \a z; none over the void. */
    [[nodiscard]] std::optional<QcEndColumn> columnAt(int x, int z) const;
    /*! Returns the highest run of rock of the column \a x, \a z with the islands of \a field
        (which covers it); none over the void. */
    [[nodiscard]] std::optional<QcEndColumn> columnAt(const QcEndIslandField &field, int x, int z) const;
    /*! Returns the biome of the column \a x, \a z (that of its chunk). */
    [[nodiscard]] QcEndBiome biomeAt(int x, int z) const;
    /*! Returns the biome of the column \a x, \a z with the islands of \a field. */
    [[nodiscard]] static QcEndBiome biomeAt(const QcEndIslandField &field, int x, int z);
    /*! Returns the small islands that reach into the chunk \a pos with the islands of \a field. */
    [[nodiscard]] QList<QcEndSmallIsland> smallIslandsNear(const QcEndIslandField &field, QcChunkPos pos) const;
    /*! Fills the rock of the islands in \a chunk with \a rock. */
    void fill(QcChunk &chunk, QcBlockId rock) const;
    /*! Returns the outer islands beyond the empty ring. */
    [[nodiscard]] const QcEndOuterIslands &outer() const { return m_outer; }

private:
    // The main island's rock of the column, if it lies on it.
    [[nodiscard]] std::optional<QcEndColumn> mainIslandAt(int x, int z) const;
    // The main or an outer island's highest rock of the column, with the islands of `field`.
    [[nodiscard]] std::optional<QcEndColumn> groundAt(const QcEndIslandField &field, int x, int z) const;

    QcNoise m_coast;
    QcNoise m_surface;
    QcNoise m_underside;
    QcEndOuterIslands m_outer;
    QcEndSmallIslands m_small;
};
