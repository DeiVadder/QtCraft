// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/terrain/QcSimplexNoise.h"

#include "worldgen/terrain/QcNoise.h"

#include <cmath>
#include <numbers>
#include <utility>

namespace {

// Skewing the square grid onto the triangle grid and back, for two dimensions. \qcshared
constexpr double skew = 0.5 * (std::numbers::sqrt3 - 1.0);
constexpr double unskew = (3.0 - std::numbers::sqrt3) / 6.0;

// The twelve gradient directions: the middles of the edges of a cube, of which two dimensions
// count (x and z here). \qcshared
constexpr std::array<std::pair<int, int>, 12> gradients{{{1, 1}, {-1, 1}, {1, -1}, {-1, -1}, {1, 0}, {-1, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0, 1}, {0, -1}}};

} // namespace

QcSimplexNoise::QcSimplexNoise(quint64 seed)
{
    std::array<quint8, 256> order{};
    for (std::size_t i = 0; i < order.size(); ++i) {
        order[i] = static_cast<quint8>(i);
    }
    // Fisher-Yates driven by the stateless mixing of the seed, the same on every platform.
    for (std::size_t i = order.size() - 1; i > 0; --i) {
        const auto j = static_cast<std::size_t>(qcMixSeed(seed, i) % (i + 1));
        std::swap(order[i], order[j]);
    }
    for (std::size_t i = 0; i < m_permutation.size(); ++i) {
        m_permutation[i] = order[i & 255];
    }
}

double QcSimplexNoise::corner(int hash, double x, double z)
{
    const double falloff = 0.5 - x * x - z * z;
    if (falloff < 0.0) {
        return 0.0;
    }
    const auto [gx, gz] = gradients[static_cast<std::size_t>(hash % 12)];
    const double squared = falloff * falloff;
    return squared * squared * (gx * x + gz * z);
}

double QcSimplexNoise::noise2(double x, double z) const
{
    // The triangle cell and the offsets from its three corners.
    const double skewed = (x + z) * skew;
    const int i = static_cast<int>(std::floor(x + skewed));
    const int j = static_cast<int>(std::floor(z + skewed));
    const double back = (i + j) * unskew;
    const double x0 = x - (i - back);
    const double z0 = z - (j - back);
    const int i1 = x0 > z0 ? 1 : 0;
    const int j1 = 1 - i1;
    const double x1 = x0 - i1 + unskew;
    const double z1 = z0 - j1 + unskew;
    const double x2 = x0 - 1.0 + 2.0 * unskew;
    const double z2 = z0 - 1.0 + 2.0 * unskew;

    const int ii = i & 255;
    const int jj = j & 255;
    const double sum = corner(permuted(ii + permuted(jj)), x0, z0) + corner(permuted(ii + i1 + permuted(jj + j1)), x1, z1)
        + corner(permuted(ii + 1 + permuted(jj + 1)), x2, z2);
    return 70.0 * sum;
}
