// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/benchmark/QcFrameTimeStats.h"

#include <QJsonValue>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

// The keys of the JSON object, in the order of the fields after `frames`.
constexpr std::array<double QcFrameTimeStats::*, 9> fields{
    &QcFrameTimeStats::seconds, &QcFrameTimeStats::meanMs,  &QcFrameTimeStats::p50Ms,
    &QcFrameTimeStats::p95Ms,   &QcFrameTimeStats::p99Ms,   &QcFrameTimeStats::maxMs,
    &QcFrameTimeStats::meanFps, &QcFrameTimeStats::low1Fps, &QcFrameTimeStats::low01Fps,
};
constexpr std::array<const char *, 9> keys{"seconds", "meanMs", "p50Ms", "p95Ms", "p99Ms", "maxMs", "meanFps", "low1Fps", "low01Fps"};

} // namespace

double QcFrameTimeStats::percentile(const QList<double> &sorted, double share)
{
    if (sorted.isEmpty()) {
        return 0.0;
    }

    // The upper rank floor(size * share), not the nearest rank: it matches the BENCH line's p99
    // (index size * 99 / 100) and so the earlier measurements. The small addition keeps a rank such as 300 * 0.99 at 297, as the integer form size * 99 / 100.
    const auto rank = static_cast<qsizetype>(std::floor(static_cast<double>(sorted.size()) * std::clamp(share, 0.0, 1.0) + 1e-9));
    return sorted[std::min(sorted.size() - 1, rank)];
}

double QcFrameTimeStats::lowFps(const QList<double> &sortedMs, double share)
{
    if (sortedMs.isEmpty()) {
        return 0.0;
    }

    const auto count = std::max<qsizetype>(1, static_cast<qsizetype>(std::floor(static_cast<double>(sortedMs.size()) * share + 1e-9)));
    double totalMs = 0.0;
    for (qsizetype i = sortedMs.size() - count; i < sortedMs.size(); ++i) {
        totalMs += sortedMs[i];
    }
    return totalMs > 0.0 ? static_cast<double>(count) * 1000.0 / totalMs : 0.0;
}

QcFrameTimeStats QcFrameTimeStats::of(const QList<qint64> &frameNs)
{
    QcFrameTimeStats stats;
    if (frameNs.isEmpty()) {
        return stats;
    }

    QList<qint64> sorted = frameNs;
    std::ranges::sort(sorted);
    QList<double> ms;
    ms.reserve(sorted.size());
    double totalMs = 0.0;
    for (const qint64 ns : std::as_const(sorted)) {
        ms.append(static_cast<double>(ns) / 1e6);
        totalMs += ms.constLast();
    }

    stats.frames = ms.size();
    stats.seconds = totalMs / 1000.0;
    stats.meanMs = totalMs / static_cast<double>(ms.size());
    stats.p50Ms = percentile(ms, 0.5);
    stats.p95Ms = percentile(ms, 0.95);
    stats.p99Ms = percentile(ms, 0.99);
    stats.maxMs = ms.constLast();
    stats.meanFps = totalMs > 0.0 ? static_cast<double>(ms.size()) * 1000.0 / totalMs : 0.0;
    stats.low1Fps = lowFps(ms, 0.01);
    stats.low01Fps = lowFps(ms, 0.001);
    return stats;
}

QJsonObject QcFrameTimeStats::toJson() const
{
    QJsonObject object{{u"frames"_s, static_cast<double>(frames)}};
    for (std::size_t i = 0; i < fields.size(); ++i) {
        object.insert(QLatin1StringView(keys[i]), this->*fields[i]);
    }
    return object;
}

std::optional<QcFrameTimeStats> QcFrameTimeStats::fromJson(const QJsonObject &object)
{
    QcFrameTimeStats stats;
    // A count of frames: a whole number, not negative and not absurdly large (a hand-edited file).
    constexpr double mostFrames = 1e12;
    const double frames = object.value(u"frames"_s).toDouble(-1.0);
    if (!std::isfinite(frames) || frames < 0.0 || frames > mostFrames || frames != std::floor(frames)) {
        return std::nullopt;
    }
    stats.frames = static_cast<qsizetype>(frames);

    for (std::size_t i = 0; i < fields.size(); ++i) {
        const double value = object.value(QLatin1StringView(keys[i])).toDouble(-1.0);
        if (value < 0.0 || !std::isfinite(value)) {
            return std::nullopt;
        }
        stats.*fields[i] = value;
    }
    return stats;
}
