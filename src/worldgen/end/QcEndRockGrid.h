// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcXzRect.h"
#include "worldgen/end/QcEndDensity.h"

#include <QList>

#include <optional>

class QcEndIslandField;

/*! \brief A run of rock in one column of the end: end stone from \c {bottom} up to below
    \c {top}, the height of the first air above it. \qcfields */
struct QcEndColumn
{
    int bottom = 0;
    int top = 0;
};

Q_DECLARE_TYPEINFO(QcEndColumn, Q_PRIMITIVE_TYPE);

/*! \brief The density of the outer islands in one column of blocks (decision E-1350): the
    corners of the four corner columns around it blended along x, then z, at every corner level;
    a block in between takes the blend of the levels below and above it. Rock where that is above
    zero. Empty when none of the four corner columns may hold rock. */
class QcEndRockColumn
{
public:
    /*! Builds an empty column: air from top to bottom. */
    QcEndRockColumn() = default;
    /*! Builds the column of the densities \a corners at its corner levels
        (QcEndDensity::lowestY up). */
    explicit QcEndRockColumn(const QcEndDensity::Levels &corners)
        : m_levels(corners)
    {
    }

    /*! Returns whether the column is air from top to bottom without asking each block. */
    [[nodiscard]] bool isEmpty() const { return !levels().has_value(); }
    /*! Returns the density of the block at height \a y; -1 outside the corner levels and in an
        empty column. */
    [[nodiscard]] double densityAt(int y) const;
    /*! Returns whether the block at height \a y is rock. */
    [[nodiscard]] bool solidAt(int y) const { return densityAt(y) > 0.0; }
    /*! Returns the highest run of rock; none in a column of air. */
    [[nodiscard]] std::optional<QcEndColumn> topRun() const;

private:
    // The densities at the corner levels; none in an empty column.
    [[nodiscard]] const std::optional<QcEndDensity::Levels> &levels() const { return m_levels; }

    std::optional<QcEndDensity::Levels> m_levels;
};

/*! \brief The corner columns of the role model's cells around a rectangle of columns, worked out
    once (decision E-1350), so that every column in it blends them without asking the density
    again: 3 × 3 for a chunk, 2 × 2 for a single column.

    When none of the corner columns may hold rock (QcEndDensity::mayHoldRock()) the grid keeps
    nothing and every column is empty; otherwise it works out all of them, so each column's
    blend is exact. */
class QcEndRockGrid
{
public:
    /*! Works out the corner columns around \a blocks from \a density and the island values of
        \a field, which covers them. */
    QcEndRockGrid(const QcEndDensity &density, const QcEndIslandField &field, QcXzRect blocks);

    /*! Returns whether every column of the grid is air. */
    [[nodiscard]] bool isEmpty() const { return m_corners.isEmpty(); }
    /*! Returns the column \a x, \a z, which lies in the rectangle of the grid. */
    [[nodiscard]] QcEndRockColumn columnAt(int x, int z) const;

private:
    // The corner column `x8`, `z8` in units of a cell's width, which lies around the rectangle.
    [[nodiscard]] const QcEndDensity::Levels &corner(int x8, int z8) const;

    // The corner columns row by row from the north-west one, `m_width` to a row; empty when none
    // may hold rock.
    QList<QcEndDensity::Levels> m_corners;
    int m_minX8 = 0;
    int m_minZ8 = 0;
    int m_width = 0;
};
