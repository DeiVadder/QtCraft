// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QList>

#include <span>

/*! \brief The spline of camera flights (decision E-1291): values at keys of increasing time joined
    by cubic Hermite pieces whose slopes are those of Catmull-Rom over the times (central
    differences, one-sided at both ends).

    The curve passes every key, its slope is continuous at the keys (no jolt of the camera), and
    before the first or after the last key it holds that key's value. */
namespace QcFlightSpline {

/*! Returns the index of the piece that holds \a seconds: the i with \a times [i] <= \a seconds <
    \a times [i + 1], clamped to the first and the last piece. \a times holds at least two keys of
    increasing time. */
[[nodiscard]] qsizetype piece(std::span<const double> times, double seconds);
/*! Returns the slope (per second) at key \a index of \a values over \a times: the central
    difference of the neighbours, the one-sided difference at the first and the last key; 0 for a
    single key. */
[[nodiscard]] double keySlope(std::span<const double> times, std::span<const double> values, qsizetype index);
/*! Returns the value of the spline through \a values at \a times at \a seconds; the first or last
    value outside the keys, the only value of a single key. */
[[nodiscard]] double value(std::span<const double> times, std::span<const double> values, double seconds);
/*! Returns the slope (per second) of the spline through \a values at \a times at \a seconds; 0
    outside the keys. */
[[nodiscard]] double slope(std::span<const double> times, std::span<const double> values, double seconds);
/*! Returns \a degrees with whole turns added, so that neighbours differ by at most 180 degrees and
    a yaw from 350 to 10 turns by 20 degrees, not back by 340. */
[[nodiscard]] QList<double> unwrapDegrees(std::span<const double> degrees);

} // namespace QcFlightSpline
