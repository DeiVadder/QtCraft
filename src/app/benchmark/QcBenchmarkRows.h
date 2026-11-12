// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/benchmark/QcBenchmarkComparison.h"
#include "app/benchmark/QcBenchmarkResult.h"

#include <QString>
#include <QVariantList>

#include <functional>

// The rows of the benchmark's result page (decision E-1313), as QML lists of maps: the texts in the
// player's language, the compared run's beside them.
namespace QcBenchmarkRows {

// The measured values of `shown` ("label", "value", "other", "change", "verdict":
// QcBenchmarkComparison::Verdict as int), compared with `other` when given.
[[nodiscard]] QVariantList measures(const QcBenchmarkResult &shown, const QcBenchmarkResult *other);
// What and where `shown` ran ("label", "value", "other", "differs"), beside `other` when given;
// `trackTitle` names a track.
[[nodiscard]] QVariantList details(const QcBenchmarkResult &shown, const QcBenchmarkResult *other,
                                   const std::function<QString(const QString &)> &trackTitle);
// One line for the list of saved runs: time, track and mean frame rate.
[[nodiscard]] QString runLine(const QcBenchmarkResult &result, const QString &trackTitle);
// Whether `a` and `b` ran with different VSync or frame limit (decision E-1315).
[[nodiscard]] bool pacingDiffers(const QcBenchmarkResult &a, const QcBenchmarkResult &b);
// A note for the page: the two runs differ in VSync or frame limit, or `shown` ran with one of
// them (its frame rate stops at the limit); empty when neither.
[[nodiscard]] QString pacingNote(const QcBenchmarkResult &shown, const QcBenchmarkResult *other);
// `value` in `unit` as the page shows it ("143.2 FPS", "6.98 ms").
[[nodiscard]] QString formatted(double value, QcBenchmarkMetric::Unit unit);

} // namespace QcBenchmarkRows
