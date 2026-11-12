// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/benchmark/QcBenchmarkComparison.h"

#include <QtGlobal>

#include <array>
#include <cmath>
#include <cstring>

namespace {

using Unit = QcBenchmarkMetric::Unit;
using Better = QcBenchmarkMetric::Better;

constexpr std::array<QcBenchmarkMetric, 15> table{{
    {"meanFps", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "Frame rate (mean)"), Unit::FramesPerSecond, Better::Higher, false},
    {"low1Fps", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "1 % low"), Unit::FramesPerSecond, Better::Higher, false},
    {"low01Fps", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "0.1 % low"), Unit::FramesPerSecond, Better::Higher, false},
    {"meanMs", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "Frame time (mean)"), Unit::Milliseconds, Better::Lower, false},
    {"p50Ms", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "Frame time (median)"), Unit::Milliseconds, Better::Lower, false},
    {"p95Ms", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "Frame time (95th percentile)"), Unit::Milliseconds, Better::Lower, false},
    {"p99Ms", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "Frame time (99th percentile)"), Unit::Milliseconds, Better::Lower, false},
    {"maxMs", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "Longest frame"), Unit::Milliseconds, Better::Lower, false},
    {"gui_cpu_avg_ms", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "CPU per frame, game thread"), Unit::Milliseconds, Better::Lower, true},
    {"render_cpu_avg_ms", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "CPU per frame, render thread"), Unit::Milliseconds, Better::Lower, true},
    {"gpu_avg_ms", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "GPU per frame"), Unit::Milliseconds, Better::Lower, true},
    {"tick_avg_ms", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "Server tick (mean)"), Unit::Milliseconds, Better::Lower, false},
    {"tick_worst_ms", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "Server tick (longest)"), Unit::Milliseconds, Better::Lower, false},
    {"peak_footprint_mb", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "Peak memory"), Unit::Megabytes, Better::Lower, true},
    {"client_chunks", QT_TRANSLATE_NOOP("QcBenchmarkComparison", "Chunks loaded at the end"), Unit::Count, Better::Neither, false},
}};

// The fields of the frame times by id.
std::optional<double> frameValue(const QcFrameTimeStats &frames, const char *id)
{
    static constexpr std::array<std::pair<const char *, double QcFrameTimeStats::*>, 8> fields{{
        {"meanFps", &QcFrameTimeStats::meanFps},
        {"low1Fps", &QcFrameTimeStats::low1Fps},
        {"low01Fps", &QcFrameTimeStats::low01Fps},
        {"meanMs", &QcFrameTimeStats::meanMs},
        {"p50Ms", &QcFrameTimeStats::p50Ms},
        {"p95Ms", &QcFrameTimeStats::p95Ms},
        {"p99Ms", &QcFrameTimeStats::p99Ms},
        {"maxMs", &QcFrameTimeStats::maxMs},
    }};
    for (const auto &[name, field] : fields) {
        if (std::strcmp(name, id) == 0) {
            return frames.*field;
        }
    }
    return std::nullopt;
}

} // namespace

namespace QcBenchmarkComparison {

std::span<const QcBenchmarkMetric> metrics()
{
    return table;
}

std::optional<double> value(const QcBenchmarkResult &result, const QcBenchmarkMetric &metric)
{
    if (const std::optional<double> frame = frameValue(result.frames, metric.id)) {
        return frame;
    }

    const auto found = result.bench.constFind(QString::fromLatin1(metric.id));
    if (found == result.bench.cend() || !std::isfinite(*found) || (metric.zeroUnknown && *found <= 0.0)) {
        return std::nullopt;
    }
    return *found;
}

Verdict verdict(QcBenchmarkMetric::Better better, double changePercent)
{
    if (better == Better::Neither) {
        return Verdict::None;
    }
    if (std::abs(changePercent) < samePercent) {
        return Verdict::Same;
    }
    const bool higher = changePercent > 0.0;
    return higher == (better == Better::Higher) ? Verdict::Better : Verdict::Worse;
}

QList<Row> rows(const QcBenchmarkResult &shown, const QcBenchmarkResult *other)
{
    QList<Row> found;
    for (const QcBenchmarkMetric &metric : table) {
        const std::optional<double> shownValue = value(shown, metric);
        if (!shownValue) {
            continue;
        }

        Row row;
        row.metric = &metric;
        row.value = *shownValue;
        row.other = other ? value(*other, metric) : std::nullopt;
        if (row.other && *row.other != 0.0) {
            row.changePercent = (*shownValue - *row.other) / *row.other * 100.0;
            row.verdict = verdict(metric.better, *row.changePercent);
        }
        found.append(row);
    }
    return found;
}

} // namespace QcBenchmarkComparison
