// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtGlobal>

/*! Returns \a value divided by \a divisor, rounded towards negative infinity. */
constexpr int qcFloorDiv(int value, int divisor)
{
    const int quotient = value / divisor;
    return (value % divisor != 0 && ((value < 0) != (divisor < 0))) ? quotient - 1 : quotient;
}

/*! Returns \a value modulo \a divisor, for a positive divisor always in [0, divisor). */
constexpr int qcFloorMod(int value, int divisor)
{
    return value - qcFloorDiv(value, divisor) * divisor;
}

/*! Returns \a x and \a z packed into one key: \a x in the high 32 bits, the bits of \a z in the
    low 32 bits. Distinct pairs give distinct keys; a seed mixed from the key is the same on every
    platform. */
constexpr qint64 qcXzKey(int x, int z)
{
    return (static_cast<qint64>(x) << 32) | static_cast<qint64>(static_cast<quint32>(z));
}

/*! Returns the low 21 bits of \a x, \a y and \a z packed into one key (x highest): cells of a
    grid of a metre or more stay distinct within a world. The key is below 2^63. */
constexpr quint64 qcXyzKey(qint64 x, qint64 y, qint64 z)
{
    constexpr qint64 mask = (qint64{1} << 21) - 1;
    return (static_cast<quint64>(x & mask) << 42) | (static_cast<quint64>(y & mask) << 21) | static_cast<quint64>(z & mask);
}
