// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtGlobal>

#include <array>

/*! \brief Seeded 2D simplex noise (decision E-1350), the noise the role model asks at whole
    numbers for the outer islands of the end, where the gradient noise of QcNoise is always zero.

    Three corners of a skewed triangle grid each add a gradient (12 directions) faded with
    (0.5 - r²)⁴; the sum is scaled by 70, so the output lies within about [-1, 1]. Identical seeds
    give identical values on every platform. */
class QcSimplexNoise
{
public:
    /*! Builds the noise of \a seed. */
    explicit QcSimplexNoise(quint64 seed);

    /*! Returns the noise at \a x, \a z. */
    [[nodiscard]] double noise2(double x, double z) const;

private:
    // The contribution of one corner with gradient `hash` at the offset `x`, `z`.
    [[nodiscard]] static double corner(int hash, double x, double z);
    [[nodiscard]] int permuted(int index) const { return m_permutation[static_cast<std::size_t>(index & 511)]; }

    std::array<quint8, 512> m_permutation{};
};
