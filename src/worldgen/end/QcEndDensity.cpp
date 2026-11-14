// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndDensity.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// The slide at the top: from 1 at `topStart` down to 0 at `topEnd`, blending the density towards
// `topTarget`. The slide at the bottom: from 0 at `bottomStart` up to 1 at `bottomEnd`, blending
// it towards `bottomTarget`. The role model's end: height range 0 to 128, top 72 below its end
// to 184 above it, bottom 4 to 32 above its start. \qcshared
constexpr double topStart = 56.0;
constexpr double topEnd = 312.0;
constexpr double topTarget = -23.4375;
constexpr double bottomStart = 4.0;
constexpr double bottomEnd = 32.0;
constexpr double bottomTarget = -0.234375;

// The base 3D noise, built like the role model's blended noise: two limit noises, of which a
// selector noise takes one or blends them. The limit noises: their size, the side of their
// coarsest lattice in blocks and their octaves; the role model's coarsest octave has
// 1 / (684.412 · 0.25 / 2^15) ≈ 191.5 blocks and size 0.5 of a total of about 1. \qcshared
constexpr double limitAmplitude = 0.75;
constexpr double limitLattice = 192.0;
constexpr int limitOctaves = 6;
// The selector: the sides of its coarsest lattice along x and z and in height (the role model's
// main noise, 1 / (684.412 · 0.25 / 80 / 2^7) ≈ 59.8 and twice that in height), its octaves, and
// how steeply it turns from one limit noise to the other: its sum of 128 + 64 + 32, divided by 10
// and halved as in the role model. \qcshared
constexpr double selectorLattice = 60.0;
constexpr double selectorHeightLattice = 120.0;
constexpr int selectorOctaves = 3;
constexpr double selectorSteepness = 224.0 / 20.0;
// QcNoise::noise3 (improved Perlin noise) stays within ±1.04, and so do its normalised fractal
// sums and every blend of two of them; this bound leaves a margin.
constexpr double noiseBound = 1.1;
// The highest island value (QcEndIslandField::highest).
constexpr double highestValue = 80.0;

// The value a share `t` of the way from `a` to `b`, written out so every compiler rounds alike.
constexpr double blend(double t, double a, double b)
{
    return a + t * (b - a);
}

constexpr double islandDensityOf(double islandValue)
{
    return (islandValue - 8.0) / 128.0;
}

constexpr double slide(double density, int y)
{
    const auto height = static_cast<double>(y);
    const double top = std::clamp((topEnd - height) / (topEnd - topStart), 0.0, 1.0);
    const double upper = blend(top, topTarget, density);
    const double bottom = std::clamp((height - bottomStart) / (bottomEnd - bottomStart), 0.0, 1.0);
    return blend(bottom, bottomTarget, upper);
}

// The slides only pull the density down, so no corner above the highest or below the lowest may
// hold rock, however high the density was before.
constexpr double highestDensity = islandDensityOf(highestValue) + limitAmplitude * noiseBound;
static_assert(slide(highestDensity, QcEndDensity::highestY) < 0.0);
static_assert(slide(highestDensity, QcEndDensity::lowestY) < 0.0);
// The bottom slide leaves room for rock at a corner from lowestRockY up, not at the one below.
static_assert(slide(highestDensity, QcEndDensity::lowestRockY - QcEndDensity::cellHeight) <= 0.0);
static_assert(slide(highestDensity, QcEndDensity::lowestRockY) > 0.0);

} // namespace

QcEndDensity::QcEndDensity(quint64 seed)
    : m_lower(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_outer_lower"_s)))
    , m_upper(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_outer_upper"_s)))
    , m_selector(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_outer_selector"_s)))
{
}

double QcEndDensity::at(double islandValue, int x, int y, int z) const
{
    // The role model's sloped_cheese of the end: the island density plus the base 3D noise.
    return slid(islandDensity(islandValue) + baseNoise(x, y, z), y);
}

double QcEndDensity::baseNoise(int x, int y, int z) const
{
    const double selector = m_selector.fractal3(x / selectorLattice, y / selectorHeightLattice, z / selectorLattice, selectorOctaves);
    const double share = 0.5 + selectorSteepness * selector;
    // As in the role model, a limit noise the selector does not take is not worked out.
    const auto limit = [x, y, z](const QcNoise &noise) {
        return limitAmplitude * noise.fractal3(x / limitLattice, y / limitLattice, z / limitLattice, limitOctaves);
    };
    if (share <= 0.0) {
        return limit(m_lower);
    }
    if (share >= 1.0) {
        return limit(m_upper);
    }
    return blend(share, limit(m_lower), limit(m_upper));
}

QcEndDensity::Levels QcEndDensity::cornerAt(double islandValue, int x, int z) const
{
    Levels levels{};
    for (int i = 0; i < levelCount; ++i) {
        levels[static_cast<std::size_t>(i)] = at(islandValue, x, lowestY + i * cellHeight, z);
    }
    return levels;
}

bool QcEndDensity::mayHoldRock(double islandValue)
{
    return islandDensity(islandValue) + limitAmplitude * noiseBound > 0.0;
}

double QcEndDensity::islandDensity(double islandValue)
{
    return islandDensityOf(islandValue);
}

double QcEndDensity::slid(double density, int y)
{
    return slide(density, y);
}
