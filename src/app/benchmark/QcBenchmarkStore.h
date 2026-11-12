// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/benchmark/QcBenchmarkResult.h"
#include "common/core/QcResult.h"

#include <QList>
#include <QString>

// The saved benchmark results (decision E-1313): one JSON file per run in a folder, by default
// <data>/benchmarks. Files that cannot be read are skipped with a warning, never deleted.
class QcBenchmarkStore
{
public:
    // The store in `directory`.
    explicit QcBenchmarkStore(QString directory);
    // The store of the player's data folder (QcDataRoot): <data>/benchmarks.
    [[nodiscard]] static QcBenchmarkStore inDataRoot();

    // Writes `result` as <directory>/<result.fileName()> (creating the folder); returns its path.
    [[nodiscard]] QcResult<QString> save(const QcBenchmarkResult &result) const;
    // Writes `result` to the file `path` (any folder: --benchmark-result).
    [[nodiscard]] static QcStatus write(const QcBenchmarkResult &result, const QString &path);
    // The results of the folder, newest first.
    [[nodiscard]] QList<QcBenchmarkResult> results() const;
    // The result in the file `path`; none when it cannot be read (the reason in the log).
    [[nodiscard]] static std::optional<QcBenchmarkResult> read(const QString &path);

    [[nodiscard]] const QString &directory() const { return m_directory; }

private:
    QString m_directory;
};
