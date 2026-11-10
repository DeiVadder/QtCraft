// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcChunk.h"
#include "worldgen/terrain/QcNoise.h"

#include <optional>

/*! \brief The rock of one column of an island of the end: end stone from \c {bottom} up to below
    \c {top}, the height of the first air above it. \qcfields */
struct QcEndColumn
{
    int bottom = 0;
    int top = 0;
};

/*! \brief The islands of end stone in the void of the end (decision E-1182): the main island around
    the origin, a dome of about 100 blocks radius with a ragged coast and a jagged underside that
    hangs down like a cone, as in the role model.

    Each column is a pure function of the seed and its position, so chunks fit together in any
    order of generation. The outer islands beyond 1000 blocks (stage 92.1) join here as a second
    shape beside the main island. Thread-safe. */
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

    /*! Returns the rock of the column \a x, \a z; none over the void. */
    [[nodiscard]] std::optional<QcEndColumn> columnAt(int x, int z) const;
    /*! Fills the columns of \a chunk with \a rock. */
    void fill(QcChunk &chunk, QcBlockId rock) const;

private:
    // The main island's rock of the column, if it lies on it.
    [[nodiscard]] std::optional<QcEndColumn> mainIslandAt(int x, int z) const;

    QcNoise m_coast;
    QcNoise m_surface;
    QcNoise m_underside;
};
