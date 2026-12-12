// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>
#include <QtGlobal>

/*! The step of SplitMix64's counter (the golden ratio as a 64-bit fraction). */
inline constexpr quint64 qcGoldenGamma = 0x9E3779B97F4A7C15ull;

/*! Returns \a z mixed by SplitMix64's finaliser: every bit of the result depends on every bit of
    \a z, the same on every platform (decision E-1646). */
constexpr quint64 qcMix64(quint64 z)
{
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

/*! Returns the SplitMix64 value of the counter \a value: qcMix64() of \a value plus
    qcGoldenGamma. */
constexpr quint64 qcSplitMix64(quint64 value)
{
    return qcMix64(value + qcGoldenGamma);
}

/*! \brief A SplitMix64 generator: each next() advances \c {state} by qcGoldenGamma and returns
    it mixed by qcMix64(). */
struct QcSplitMix64
{
    /*! The counter; the seed before the first draw. */
    quint64 state = 0;

    /*! Returns the next value of the stream. */
    constexpr quint64 next()
    {
        state += qcGoldenGamma;
        return qcMix64(state);
    }
};

/*! Returns the top 53 bits of \a bits as a number in [0, 1): (\a bits >> 11) times 2^-53. */
constexpr double qcUnitDouble(quint64 bits)
{
    return static_cast<double>(bits >> 11) * 0x1.0p-53;
}

/*! Returns the 64-bit FNV-1a hash of the UTF-16 code units of \a text: stable across Qt versions
    and platforms, unlike qHash. */
inline quint64 qcFnv1aUtf16(const QString &text)
{
    quint64 hash = 0xCBF29CE484222325ull;
    for (const QChar unit : text) {
        hash = (hash ^ unit.unicode()) * 0x100000001B3ull;
    }
    return hash;
}
