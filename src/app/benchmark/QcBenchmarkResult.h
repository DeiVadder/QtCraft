// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/benchmark/QcFrameTimeStats.h"
#include "clientcore/camera/QcViewCamera.h"
#include "clientcore/settings/QcRenderOptions.h"

#include <QDateTime>
#include <QJsonObject>
#include <QMap>
#include <QString>

#include <optional>

// The machine a benchmark ran on (decision E-1312): operating system, processor, its logical
// cores, the memory, the graphics adapter with its API, and the game's version and commit.
struct QcBenchmarkMachine
{
    QString os;
    QString cpu;
    int cores = 0;
    // Physical memory in MiB; 0 where the platform does not report it.
    double memoryMb = 0.0;
    QString gpu;
    QString graphicsApi;
    QString version;
    QString commit;

    friend bool operator==(const QcBenchmarkMachine &, const QcBenchmarkMachine &) = default;
};

// What a benchmark ran (decision E-1312): the track with its length, the view, and the settings
// that move the frame time (render mode and quality, view distance, the picture's size in pixels,
// VSync and the frame rate limit in effect during the run, 0 for none, decision E-1315; offscreen
// the refresh-rate pacing counts as VSync), and whether it drew offscreen (a test run, E-229: not
// comparable with a run in the window).
struct QcBenchmarkSetup
{
    // The qualified track name ("qtcraft:overworld_tour").
    QString track;
    double trackSeconds = 0.0;
    QcCameraMode camera = QcCameraMode::Behind;
    QcRenderOptions::Mode renderMode = QcRenderOptions::Mode::Classic;
    QcRenderOptions::Quality quality = QcRenderOptions::Quality::Medium;
    int viewDistance = 0;
    int width = 0;
    int height = 0;
    bool vsync = false;
    int frameLimit = 0;
    bool offscreen = false;

    friend bool operator==(const QcBenchmarkSetup &, const QcBenchmarkSetup &) = default;
};

// One run of the game's benchmark (decisions E-1310 to E-1313): when it ran, what and where, whether
// it flew the whole track, the frame times and every value of its BENCH line (QcBenchmarkRun: CPU
// time of the GUI and render threads, GPU time, server tick, memory, chunks). Saved as JSON in
// <data>/benchmarks/<UTC time>.json (QcBenchmarkStore).
struct QcBenchmarkResult
{
    // The format of the JSON file; a file of a newer format is not read.
    static constexpr int format = 1;

    QDateTime time;
    QcBenchmarkSetup setup;
    QcBenchmarkMachine machine;
    // The track was flown to its end (not cut short by --benchmark-seconds or ended by the server).
    bool complete = false;
    QcFrameTimeStats frames;
    // The numbers of the BENCH line by key ("gui_cpu_avg_ms" ...).
    QMap<QString, double> bench;

    [[nodiscard]] QJsonObject toJson() const;
    // The result written by toJson(); none for a file of another format or without its time or
    // frame times (the reason in the log).
    [[nodiscard]] static std::optional<QcBenchmarkResult> fromJson(const QJsonObject &object);
    // The numbers of a BENCH line ("BENCH key=value ..."): every pair whose value is a number.
    [[nodiscard]] static QMap<QString, double> benchValues(const QString &line);
    // The file name of the result: its UTC time with milliseconds ("20261112-191527-042.json").
    [[nodiscard]] QString fileName() const;

    friend bool operator==(const QcBenchmarkResult &, const QcBenchmarkResult &) = default;
};
