// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/blending/QcBlendGrid.h"

#include <QHash>

#include <array>
#include <optional>
#include <utility>

/*! \brief Where the blocks standing on the ground of a ring's versions go (decisions E-1041,
    E-1560).

    A tree (QcChunkShape::Root) goes with the choice at its trunk and moves by the height its
    trunk moved, its crown with it, column by column (a tree the grid keeps,
    QcBlendGrid::Cell::keepsTree(), stays whatever the choice); small plants go with their own
    column, ice and water plants with the water. A block of a crown that would touch no block of
    its version and no ground where it goes is left out: trees whose trunks move apart tear their
    crowns, and a leaf torn off alone would float; so is one that floats in its version already.
    Works in world coordinates on every column of the ring, so a chunk can judge the columns
    beside its own. Each chunk is built on one thread: the moves of the crowns are remembered as
    they are found. */
class QcStandingMoves
{
public:
    /*! \brief How a block standing on the ground moves. \qcfields */
    struct Move
    {
        /*! The block is in the ring at all. */
        bool kept = false;
        /*! How far it moves up. */
        int shift = 0;
    };

    /*! Moves what stands in the columns of \a grid, the shapes of both versions in \a sources. */
    QcStandingMoves(const QcBlendSources &sources, const QcBlendGrid &grid);

    /*! Returns where the block \a y of the column \a x, \a z (world coordinates) of the version
        \a newer goes, a block above the ground that is neither air nor water: none when the ring
        leaves it out. */
    [[nodiscard]] std::optional<int> target(bool newer, int x, int z, int y) const;
    /*! Returns whether the block of the column \a x, \a z of the version \a newer that goes from
        the height \a fromTo .first to .second touches a block of its version or the ground there;
        one beside a column whose blocks are not known counts as touching. */
    [[nodiscard]] bool staysAttached(bool newer, int x, int z, std::pair<int, int> fromTo) const;

private:
    // The shape of the column `x`, `z` of the version `newer`; null outside the ring.
    [[nodiscard]] const QcColumnShape *shapeOf(bool newer, int x, int z) const;
    // Whether the ring's ground of the column `x`, `z` is solid at the height `y`.
    [[nodiscard]] bool isSolidGround(int x, int z, int y) const;
    // The move of the crown over the column `x`, `z`: its nearest trunk's.
    [[nodiscard]] Move crownMove(bool newer, int x, int z) const;

    const QcBlendSources &m_sources;
    const QcBlendGrid &m_grid;
    // The moves of the crowns found so far, by version and column.
    mutable std::array<QHash<std::pair<int, int>, Move>, 2> m_crowns;
};
