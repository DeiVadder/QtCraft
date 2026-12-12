// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/terrain/QcNoise.h"

#include <array>

/*! \brief The 3D density of the outer islands of the end at the corners of the role model's
    cells (decision E-1350): the final density of the role model's end, rock where it is above
    zero.

    The density at \c {x}, \c {y}, \c {z} is the island density (value - 8) / 128 of the island
    function (QcEndIslandField::heightAt() at \c {x / 8}, \c {z / 8}) plus the base 3D noise,
    then slid at both ends of the role model's height range 0 to 128: above 56 it thins out
    towards -23.4375 at 312, below 32 towards -0.234375 at 4. The base noise is built like the
    role model's blended noise (\c {old_blended_noise} with the end's scales): a selector noise
    (QcNoise::fractal3(), three octaves on a lattice of 60 blocks, 120 in height) takes one of two
    limit noises (0.75 times QcNoise::fractal3(), six octaves on a lattice of 192 blocks) or blends
    them where it turns from one to the other. The corners lie every 8 blocks along x and z and
    every 4 blocks in height, as the role model's cells of the end; QcEndRockGrid interpolates
    between them. Thread-safe. */
class QcEndDensity
{
public:
    /*! The side of a cell along x and z and its height, in blocks. \qcshared */
    static constexpr int cellWidth = 8;
    static constexpr int cellHeight = 4;
    /*! The lowest and the highest corner whose cells may hold rock: below 4 the slide holds the
        density at -0.234375, and at 72 the top slide outweighs the highest density there can be
        (static_assert in the source). \qcshared */
    static constexpr int lowestY = 4;
    static constexpr int highestY = 72;
    /*! The lowest corner whose density may be above zero: at the corner below it the bottom
        slide outweighs the highest density there can be (static_assert in the source), so a run
        of rock reaches at least lowestRockY + 1 (decision E-1410). */
    static constexpr int lowestRockY = 12;
    /*! How many corners a column has from lowestY to highestY. */
    static constexpr int levelCount = (highestY - lowestY) / cellHeight + 1;

    /*! The densities of one column at its corners from lowestY up to highestY. */
    using Levels = std::array<double, levelCount>;

    /*! Builds the density of \a seed (the end's own seed). */
    explicit QcEndDensity(quint64 seed);

    /*! Returns the density at \a x, \a y, \a z, where the island function gives \a islandValue
        (QcEndIslandField::heightAt() of the point \a x / 8, \a z / 8). */
    [[nodiscard]] double at(double islandValue, int x, int y, int z) const;
    /*! Returns the densities of the corner column \a x, \a z at the corners from lowestY up,
        with the island value \a islandValue there. */
    [[nodiscard]] Levels cornerAt(double islandValue, int x, int z) const;
    /*! Returns whether the corner column with the island value \a islandValue may have a
        density above zero anywhere: false means every one of its corners is at most zero, for
        any base noise. */
    [[nodiscard]] static bool mayHoldRock(double islandValue);
    /*! Returns the role model's island density of the island value \a islandValue:
        (value - 8) / 128. */
    [[nodiscard]] static double islandDensity(double islandValue);
    /*! Returns \a density slid at the top and bottom of the height range at height \a y, as the
        role model's \c {slide} does. */
    [[nodiscard]] static double slid(double density, int y);

private:
    // The base 3D noise at x, y, z: within ±0.75 · 1.04.
    [[nodiscard]] double baseNoise(int x, int y, int z) const;

    QcNoise m_lower;
    QcNoise m_upper;
    QcNoise m_selector;
};
