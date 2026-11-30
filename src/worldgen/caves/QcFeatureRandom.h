// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/terrain/QcNoise.h"

#include <algorithm>
#include <cmath>
#include <numbers>

/*! \brief A sequence of random draws from one seed for a feature of the world generator
    (decision E-1518): the same seed gives the same draws on every platform, as the draws of the
    role model's \c {RandomSource} for one feature. */
class QcFeatureRandom
{
public:
    /*! The draws of \a seed. */
    explicit QcFeatureRandom(quint64 seed)
        : m_seed(seed)
    {
    }

    /*! Returns the next draw, uniform in [0, 1). */
    double next()
    {
        constexpr double unit = 1.0 / 9007199254740992.0; // 2^-53
        return static_cast<double>(qcMixSeed(m_seed, m_count++) >> 11U) * unit;
    }
    /*! Returns a whole number uniform from \a low to \a high, both included. */
    int between(int low, int high) { return std::min(high, low + static_cast<int>(next() * (high - low + 1))); }
    /*! Returns a number uniform from \a low to \a high. */
    double uniform(double low, double high) { return low + next() * (high - low); }
    /*! Returns a draw of the standard normal distribution. */
    double gaussian()
    {
        const double first = 1.0 - next();
        const double second = next();
        return std::sqrt(-2.0 * std::log(first)) * std::cos(2.0 * std::numbers::pi * second);
    }
    /*! Returns a draw of the normal distribution with \a mean and \a deviation, clamped to
        \a low and \a high (\c {ClampedNormalFloat}). */
    double clampedNormal(double mean, double deviation, double low, double high)
    {
        return std::clamp(mean + gaussian() * deviation, low, high);
    }
    /*! Returns a draw of the normal distribution with \a mean and \a deviation rounded towards
        zero to a whole number and clamped to \a low and \a high (\c {ClampedNormalInt}). */
    int clampedNormalInt(double mean, double deviation, int low, int high)
    {
        return std::clamp(static_cast<int>(mean + gaussian() * deviation), low, high);
    }

private:
    quint64 m_seed = 0;
    quint64 m_count = 0;
};
