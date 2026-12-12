// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/flight/QcFlightSpline.h"

#include <algorithm>
#include <cmath>

namespace {

// One piece of the spline: from the value `v0` with the slope `m0` to `v1` with `m1`, `length`
// seconds long.
struct HermitePiece {
    double v0 = 0.0;
    double m0 = 0.0;
    double v1 = 0.0;
    double m1 = 0.0;
    double length = 1.0;

    // The piece's value at the share `s` of its length.
    [[nodiscard]] double at(double s) const
    {
        const double s2 = s * s;
        const double s3 = s2 * s;
        return (2.0 * s3 - 3.0 * s2 + 1.0) * v0 + (s3 - 2.0 * s2 + s) * length * m0 + (-2.0 * s3 + 3.0 * s2) * v1 + (s3 - s2) * length * m1;
    }

    // Its derivative over time at the share `s`.
    [[nodiscard]] double slopeAt(double s) const
    {
        const double s2 = s * s;
        const double perShare = (6.0 * s2 - 6.0 * s) * v0 + (3.0 * s2 - 4.0 * s + 1.0) * length * m0 + (-6.0 * s2 + 6.0 * s) * v1 + (3.0 * s2 - 2.0 * s) * length * m1;
        return perShare / length;
    }
};

// The piece `index` of the spline through `values` at `times`.
HermitePiece hermitePiece(std::span<const double> times, std::span<const double> values, qsizetype index)
{
    const auto at = static_cast<std::size_t>(index);
    return {.v0 = values[at],
            .m0 = QcFlightSpline::keySlope(times, values, index),
            .v1 = values[at + 1],
            .m1 = QcFlightSpline::keySlope(times, values, index + 1),
            .length = times[at + 1] - times[at]};
}

} // namespace

namespace QcFlightSpline {

qsizetype piece(std::span<const double> times, double seconds)
{
    const auto after = std::ranges::upper_bound(times, seconds);
    const qsizetype index = static_cast<qsizetype>(after - times.begin()) - 1;
    return std::clamp<qsizetype>(index, 0, static_cast<qsizetype>(times.size()) - 2);
}

double keySlope(std::span<const double> times, std::span<const double> values, qsizetype index)
{
    const qsizetype last = static_cast<qsizetype>(times.size()) - 1;
    const qsizetype before = std::max<qsizetype>(index - 1, 0);
    const qsizetype next = std::min<qsizetype>(index + 1, last);
    const auto b = static_cast<std::size_t>(before);
    const auto n = static_cast<std::size_t>(next);
    // A single key (or keys at one time) has no slope.
    const double span = times[n] - times[b];
    return span > 0.0 ? (values[n] - values[b]) / span : 0.0;
}

double value(std::span<const double> times, std::span<const double> values, double seconds)
{
    if (times.size() < 2) {
        return values.empty() ? 0.0 : values.front();
    }
    if (seconds <= times.front()) {
        return values.front();
    }
    if (seconds >= times.back()) {
        return values.back();
    }

    const qsizetype i = piece(times, seconds);
    const HermitePiece spline = hermitePiece(times, values, i);
    const double share = (seconds - times[static_cast<std::size_t>(i)]) / spline.length;
    return spline.at(share);
}

double slope(std::span<const double> times, std::span<const double> values, double seconds)
{
    if (times.size() < 2 || seconds < times.front() || seconds > times.back()) {
        return 0.0;
    }

    const qsizetype i = piece(times, seconds);
    const HermitePiece spline = hermitePiece(times, values, i);
    const double share = std::clamp((seconds - times[static_cast<std::size_t>(i)]) / spline.length, 0.0, 1.0);
    return spline.slopeAt(share);
}

QList<double> unwrapDegrees(std::span<const double> degrees)
{
    QList<double> unwrapped;
    unwrapped.reserve(static_cast<qsizetype>(degrees.size()));
    for (const double angle : degrees) {
        if (unwrapped.isEmpty()) {
            unwrapped.append(angle);
            continue;
        }
        const double previous = unwrapped.last();
        const double turns = std::round((previous - angle) / 360.0);
        unwrapped.append(angle + turns * 360.0);
    }
    return unwrapped;
}

} // namespace QcFlightSpline
