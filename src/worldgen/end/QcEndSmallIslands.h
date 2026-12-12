// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"
#include "worldgen/end/QcEndOuterIslands.h"

#include <QList>

#include <optional>

/*! \brief One small floating island of the end (decision E-1352): discs of end stone hanging down
    from \c {top}, each layer one lower and narrower, as the role model's feature builds them.

    Layer \c {i} lies at \c {top.y - i} and holds the cells \c {dx}, \c {dz} with
    \c {|dx|, |dz| ≤ ⌈r⌉} and \c {dx² + dz² ≤ (r + 1)²} for its radius \c {r = radii[i]}.
    \qcfields */
struct QcEndSmallIsland
{
    QcBlockPos top = {};
    QList<double> radii = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out under -Wmissing-designated-field-initializers

    /*! Returns the rock of the column \a x, \a z; none outside the island. */
    [[nodiscard]] std::optional<QcEndColumn> columnAt(int x, int z) const;
};

/*! \brief The small floating islands of the end's small-island biome (decision E-1352): in one
    chunk of 14 on average, one island, with a chance of 1 in 4 a second, each in a random column
    of the chunk at a height from 55 to 70, with a radius of 4 to 6 that shrinks by 0.5 or 1.5 a
    layer down to 0.5, as in the role model. Pure functions of the seed and the chunk. */
class QcEndSmallIslands
{
public:
    /*! How far an island reaches from its middle column along x and z: its largest radius 6
        (cells with |dx|, |dz| ≤ ⌈r⌉). Less than a chunk, so it covers at most the chunks beside
        its own. */
    static constexpr int reach = 6;

    /*! Builds the islands of \a seed (the end's own seed). */
    explicit QcEndSmallIslands(quint64 seed);

    /*! Returns the islands that start in the chunk \a pos if it is of the small-island biome,
        which the caller checks. */
    [[nodiscard]] QList<QcEndSmallIsland> inChunk(QcChunkPos pos) const;

private:
    quint64 m_seed = 0;
};
