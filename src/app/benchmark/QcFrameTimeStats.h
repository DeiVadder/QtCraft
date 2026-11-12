// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QJsonObject>
#include <QList>

#include <optional>

// The frame times of a benchmark run (decision E-1311): mean, median, 95th and 99th percentile and
// longest frame, the mean frame rate and the 1 % and 0.1 % lows (the mean frame rate of the slowest
// 1 % and 0.1 % of the frames, at least one frame each). A percentile is the value at index
// floor(n * p) of the sorted frames (the upper rank, at most the last), as the BENCH line computes
// its p99 (QcFrameProfile::percentile99).
struct QcFrameTimeStats
{
    qsizetype frames = 0;
    // The frames' total in seconds.
    double seconds = 0.0;
    double meanMs = 0.0;
    double p50Ms = 0.0;
    double p95Ms = 0.0;
    double p99Ms = 0.0;
    double maxMs = 0.0;
    double meanFps = 0.0;
    double low1Fps = 0.0;
    double low01Fps = 0.0;

    // The statistics of the frame intervals `frameNs` (nanoseconds, in any order); all zero for none.
    [[nodiscard]] static QcFrameTimeStats of(const QList<qint64> &frameNs);
    // The value of `sorted` (ascending) at index floor(size * share) (`share` 0..1, at most the
    // last value); 0 for no values.
    [[nodiscard]] static double percentile(const QList<double> &sorted, double share);
    // The mean frame rate of the slowest `share` of the frames `sortedMs` (ascending, milliseconds),
    // at least one frame; 0 for none.
    [[nodiscard]] static double lowFps(const QList<double> &sortedMs, double share);

    [[nodiscard]] QJsonObject toJson() const;
    // The statistics written by toJson(); none when a value is missing, negative or not finite, or
    // the frame count is no whole number up to 1e12.
    [[nodiscard]] static std::optional<QcFrameTimeStats> fromJson(const QJsonObject &object);

    friend bool operator==(const QcFrameTimeStats &, const QcFrameTimeStats &) = default;
};
