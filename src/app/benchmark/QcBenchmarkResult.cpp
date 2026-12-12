// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/benchmark/QcBenchmarkResult.h"

#include "app/debug/QcAppLogging.h"

#include <QJsonValue>

using namespace Qt::StringLiterals;

namespace {

QJsonObject machineJson(const QcBenchmarkMachine &machine)
{
    return {{u"os"_s, machine.os},
            {u"cpu"_s, machine.cpu},
            {u"cores"_s, machine.cores},
            {u"memoryMb"_s, machine.memoryMb},
            {u"gpu"_s, machine.gpu},
            {u"graphicsApi"_s, machine.graphicsApi},
            {u"version"_s, machine.version},
            {u"commit"_s, machine.commit}};
}

QcBenchmarkMachine machineFrom(const QJsonObject &object)
{
    QcBenchmarkMachine machine;
    machine.os = object.value(u"os"_s).toString();
    machine.cpu = object.value(u"cpu"_s).toString();
    machine.cores = object.value(u"cores"_s).toInt();
    machine.memoryMb = object.value(u"memoryMb"_s).toDouble();
    machine.gpu = object.value(u"gpu"_s).toString();
    machine.graphicsApi = object.value(u"graphicsApi"_s).toString();
    machine.version = object.value(u"version"_s).toString();
    machine.commit = object.value(u"commit"_s).toString();
    return machine;
}

QJsonObject setupJson(const QcBenchmarkSetup &setup)
{
    return {{u"track"_s, setup.track},
            {u"trackSeconds"_s, setup.trackSeconds},
            {u"camera"_s, QString::fromLatin1(QcViewCamera::name(setup.camera))},
            {u"renderMode"_s, QcRenderOptions::modeName(setup.renderMode)},
            {u"quality"_s, QcRenderOptions::qualityName(setup.quality)},
            {u"viewDistance"_s, setup.viewDistance},
            {u"width"_s, setup.width},
            {u"height"_s, setup.height},
            {u"vsync"_s, setup.vsync},
            {u"frameLimit"_s, setup.frameLimit},
            {u"offscreen"_s, setup.offscreen}};
}

// Unknown names keep the defaults: a result of a later game stays readable.
QcBenchmarkSetup setupFrom(const QJsonObject &object)
{
    QcBenchmarkSetup setup;
    setup.track = object.value(u"track"_s).toString();
    setup.trackSeconds = object.value(u"trackSeconds"_s).toDouble();
    setup.camera = QcViewCamera::fromName(object.value(u"camera"_s).toString()).value_or(QcCameraMode::Behind);
    setup.renderMode = QcRenderOptions::modeFromName(object.value(u"renderMode"_s).toString()).value_or(QcRenderOptions::Mode::Classic);
    setup.quality = QcRenderOptions::qualityFromName(object.value(u"quality"_s).toString()).value_or(QcRenderOptions::Quality::Medium);
    setup.viewDistance = object.value(u"viewDistance"_s).toInt();
    setup.width = object.value(u"width"_s).toInt();
    setup.height = object.value(u"height"_s).toInt();
    setup.vsync = object.value(u"vsync"_s).toBool();
    setup.frameLimit = object.value(u"frameLimit"_s).toInt();
    setup.offscreen = object.value(u"offscreen"_s).toBool();
    return setup;
}

} // namespace

QJsonObject QcBenchmarkResult::toJson() const
{
    QJsonObject values;
    for (auto it = bench.cbegin(); it != bench.cend(); ++it) {
        values.insert(it.key(), it.value());
    }
    return {{u"format"_s, format},
            {u"time"_s, time.toUTC().toString(Qt::ISODateWithMs)},
            {u"setup"_s, setupJson(setup)},
            {u"machine"_s, machineJson(machine)},
            {u"complete"_s, complete},
            {u"frames"_s, frames.toJson()},
            {u"bench"_s, values}};
}

std::optional<QcBenchmarkResult> QcBenchmarkResult::fromJson(const QJsonObject &object)
{
    if (object.value(u"format"_s).toInt() != format) {
        qCWarning(lcGame) << "Benchmark result: format" << object.value(u"format"_s).toVariant() << "is not" << format;
        return std::nullopt;
    }

    QcBenchmarkResult result;
    result.time = QDateTime::fromString(object.value(u"time"_s).toString(), Qt::ISODateWithMs);
    const std::optional<QcFrameTimeStats> frames = QcFrameTimeStats::fromJson(object.value(u"frames"_s).toObject());
    if (!result.time.isValid() || !frames) {
        qCWarning(lcGame) << "Benchmark result: no valid time or frame times";
        return std::nullopt;
    }

    result.frames = *frames;
    result.setup = setupFrom(object.value(u"setup"_s).toObject());
    result.machine = machineFrom(object.value(u"machine"_s).toObject());
    result.complete = object.value(u"complete"_s).toBool();
    const QJsonObject values = object.value(u"bench"_s).toObject();
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        if (it.value().isDouble()) {
            result.bench.insert(it.key(), it.value().toDouble());
        }
    }
    return result;
}

QMap<QString, double> QcBenchmarkResult::benchValues(const QString &line)
{
    QMap<QString, double> values;
    const QList<QStringView> pairs = QStringView(line).split(u' ', Qt::SkipEmptyParts);
    for (const QStringView pair : pairs) {
        const qsizetype equals = pair.indexOf(u'=');
        if (equals <= 0) {
            continue;
        }
        bool ok = false;
        const double value = pair.mid(equals + 1).toDouble(&ok);
        if (ok) {
            values.insert(pair.first(equals).toString(), value);
        }
    }
    return values;
}

QString QcBenchmarkResult::fileName() const
{
    return time.toUTC().toString(u"yyyyMMdd-HHmmss-zzz"_s) + u".json"_s;
}
