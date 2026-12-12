// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/benchmark/QcBenchmarkStore.h"

#include "app/debug/QcAppLogging.h"
#include "common/core/QcDataRoot.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>

#include <algorithm>

using namespace Qt::StringLiterals;

QcBenchmarkStore::QcBenchmarkStore(QString directory)
    : m_directory(std::move(directory))
{
}

QcBenchmarkStore QcBenchmarkStore::inDataRoot()
{
    return QcBenchmarkStore(QDir(QcDataRoot::path()).filePath(u"benchmarks"_s));
}

QcStatus QcBenchmarkStore::write(const QcBenchmarkResult &result, const QString &path)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return qcError(u"Cannot write the benchmark result %1: %2"_s.arg(path, file.errorString()));
    }
    file.write(QJsonDocument(result.toJson()).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        return qcError(u"Cannot write the benchmark result %1: %2"_s.arg(path, file.errorString()));
    }
    return {};
}

QcResult<QString> QcBenchmarkStore::save(const QcBenchmarkResult &result) const
{
    if (!QDir().mkpath(directory())) {
        return qcError(u"Cannot create the folder %1 for benchmark results"_s.arg(directory()));
    }

    QString path = QDir(directory()).filePath(result.fileName());
    if (const QcStatus written = write(result, path); !written) {
        return qcError(written.error());
    }
    return path;
}

std::optional<QcBenchmarkResult> QcBenchmarkStore::read(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcGame).noquote() << u"Benchmark result %1 cannot be read: %2"_s.arg(path, file.errorString());
        return std::nullopt;
    }

    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (!document.isObject()) {
        qCWarning(lcGame).noquote() << u"Benchmark result %1 is no JSON object: %2"_s.arg(path, error.errorString());
        return std::nullopt;
    }
    std::optional<QcBenchmarkResult> result = QcBenchmarkResult::fromJson(document.object());
    if (!result) {
        qCWarning(lcGame).noquote() << u"Benchmark result %1 skipped"_s.arg(path);
    }
    return result;
}

QList<QcBenchmarkResult> QcBenchmarkStore::results() const
{
    QList<QcBenchmarkResult> found;
    const QDir folder(directory());
    const QStringList names = folder.entryList({u"*.json"_s}, QDir::Files);
    for (const QString &name : names) {
        if (std::optional<QcBenchmarkResult> result = read(folder.filePath(name))) {
            found.append(std::move(*result));
        }
    }
    std::ranges::sort(found, [](const QcBenchmarkResult &a, const QcBenchmarkResult &b) { return a.time > b.time; });
    return found;
}
