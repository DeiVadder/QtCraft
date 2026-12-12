// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcXzRect.h"

#include <vector>

class QcSimplexNoise;

/*! \brief The island function of the role model's end for a rectangle of columns (decision
    E-1350): which cells of 16 × 16 blocks bear an island, and the height value every point of
    8 × 8 blocks gets from the islands of the cells around it.

    A cell \c {o}, \c {p} bears an island when it lies more than 64 cells from the middle
    (\c {o² + p² > 4096}, the empty ring around the main island) and the simplex noise at the
    whole numbers \c {o}, \c {p} is below -0.9. An island adds 100 - distance · g at the points
    around it (distance in units of 8 blocks, g from 9 to 21 by the cell, clamped to -100 to
    80); a point takes the highest of the islands within 12 cells and -100 without one. The
    role model's term for the main island is left out: the main island is QcEndIslands' own.
    Built once per chunk or map; the queries are pure and thread-safe. */
class QcEndIslandField
{
public:
    /*! The cells within this distance of the middle never bear an island (the empty ring). */
    static constexpr int emptyCells = 64;
    /*! How many cells away an island still adds to a point. */
    static constexpr int reach = 12;
    /*! The height value of a point without islands, and the highest an island gives. \qcshared */
    static constexpr double lowest = -100.0;
    static constexpr double highest = 80.0;

    /*! Finds the islands of \a noise that reach into the columns \a blocks. */
    QcEndIslandField(const QcSimplexNoise &noise, QcXzRect blocks);

    /*! Returns the height value at the point \a x8, \a z8 in units of 8 blocks (a point of the
        role model's grid, x8 = x / 8 rounded towards zero); from lowest to highest. */
    [[nodiscard]] double heightAt(int x8, int z8) const;
    /*! Returns whether the cell \a o, \a p bears an island; false outside the field. */
    [[nodiscard]] bool bearsIsland(int o, int p) const;
    /*! Returns how many cells of the field bear an island. */
    [[nodiscard]] int islandCount() const { return m_count; }

private:
    // The cells the field holds.
    [[nodiscard]] QcXzRect cells() const { return m_cells; }
    // The x of the cells with an island in the row `p`, ascending; null outside the field.
    [[nodiscard]] const std::vector<int> *rowAt(int p) const;

    // The x of the cells with an island in each row of the field, ascending.
    std::vector<std::vector<int>> m_rows;
    QcXzRect m_cells;
    int m_count = 0;
};
