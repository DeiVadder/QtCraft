// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/benchmark/QcBenchmarkResult.h"

#include <QList>
#include <QtCore/qobjectdefs.h>
#include <QtQmlIntegration/qqmlintegration.h>

#include <optional>
#include <span>

// A value of a benchmark result that the result page shows and compares (decision E-1313): a field
// of the frame times or a key of the BENCH line, its label (translated in the context
// "QcBenchmarkComparison"), unit and which way is better.
struct QcBenchmarkMetric
{
    enum class Unit { FramesPerSecond, Milliseconds, Megabytes, Count };
    enum class Better { Higher, Lower, Neither };

    // A field of QcFrameTimeStats ("meanFps") or a key of the BENCH line ("gpu_avg_ms").
    const char *id = "";
    const char *label = "";
    Unit unit = Unit::Milliseconds;
    Better better = Better::Lower;
    // 0 means "not measured" (no thread CPU clock, no GPU timestamps): the row is left out.
    bool zeroUnknown = false;
};

// Compares two benchmark results value by value (decision E-1313). Known to QML as
// BenchmarkComparison, for its Verdict enum (the rows of GameController.benchmark.measures).
namespace QcBenchmarkComparison {
Q_NAMESPACE
QML_NAMED_ELEMENT(BenchmarkComparison)

// Changes smaller than this many percent count as the same.
inline constexpr double samePercent = 2.0;

// How a value compares with the other run's.
enum class Verdict { None, Same, Better, Worse };
Q_ENUM_NS(Verdict)

// One value of the shown run, the other run's and the change from the other to the shown one.
struct Row
{
    const QcBenchmarkMetric *metric = nullptr;
    double value = 0.0;
    std::optional<double> other;
    // (value - other) / other in percent; none without another run or when other is 0.
    std::optional<double> changePercent;
    Verdict verdict = Verdict::None;
};

// The values the result page shows, in their order.
[[nodiscard]] std::span<const QcBenchmarkMetric> metrics();
// The value `metric` of `result`; none when the result lacks it (or it was not measured).
[[nodiscard]] std::optional<double> value(const QcBenchmarkResult &result, const QcBenchmarkMetric &metric);
// How `changePercent` compares for a metric whose better side is `better`.
[[nodiscard]] Verdict verdict(QcBenchmarkMetric::Better better, double changePercent);
// The rows of `shown`, each compared with `other` when given: the metrics `shown` has.
[[nodiscard]] QList<Row> rows(const QcBenchmarkResult &shown, const QcBenchmarkResult *other);

} // namespace QcBenchmarkComparison
