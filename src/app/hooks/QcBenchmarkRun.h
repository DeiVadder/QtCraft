// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/hooks/QcFrameProfile.h"
#include "app/hooks/QcPackSwitchHitch.h"
#include "common/geometry/QcVec3.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <array>
#include <functional>
#include <utility>

class QcGameInput;
class QcScreenState;
class QcSettingsController;
class QTimer;
struct QcSessionParts;

// What a benchmark of a camera flight measured (decision E-1311): the frame intervals in
// nanoseconds and the BENCH line; no frames when none were drawn.
struct QcBenchmarkMeasurement
{
    QList<qint64> frameNs;
    QString benchLine;
};

// Test hook (QTCRAFT_BENCHMARK=<seconds>): once playing and after a short warm-up, frame and
// server tick times are recorded, then the result is logged and the application quits.
// Benchmark scenarios: "sprint" sprints and jumps ahead, "walk" walks ahead, "stand" stands
// still, "light" stands while torches are placed and removed around the player (block light
// updates and remeshing), "liquids" stands while water and lava sources appear above the floor
// around the player, flood it and drain again (flow steps, liquid meshing).
// QTCRAFT_BENCHMARK_PACK_SWITCH=<ids> (comma-separated texture pack ids) switches these packs on at
// a third of the run and off again at two thirds, and logs the hitch of each switch (decision E-332).
// A benchmark of the run's camera flight (configureTrack(), decision E-1311) measures while the
// flight shows and hands its measurement on instead of quitting.
class QcBenchmarkRun : public QObject
{
    Q_OBJECT

public:
    QcBenchmarkRun(QcScreenState &screens, const QcSessionParts &parts, QcGameInput &input, const QcSettingsController &settings,
                   QObject *parent = nullptr);

    // `packSwitch`: the texture packs switched on and off during the run (none: no switch).
    void configure(int seconds, const QString &scenario, const QStringList &packSwitch = {});
    // A benchmark of the camera flight of the run (--benchmark, decision E-1311): measures from the
    // moment the flight shows until it ends or, with `seconds` above 0, for that long, then hands
    // the measurement to `finished` instead of quitting. `track` names the run in the log.
    void configureTrack(int seconds, const QString &track, std::function<void(const QcBenchmarkMeasurement &)> finished);
    // Forgets the track's benchmark (handed on or cancelled): the next world measures nothing.
    void clearTrack();
    // The flight of the run began (true) or stopped (false) to show: starts or ends a benchmark of
    // the track.
    void flightShown(bool showing);
    // Starts the measurement three seconds after the world became playable, when configured (not
    // for a track, which starts with its flight).
    void scheduleStart() const;
    // Time since the previous frame; called first in every frame.
    void recordFrame();
    // CPU time of the GUI thread in this frame (-1 if unknown), the time of its entity meshing and
    // of the character previews' meshing, and the render thread's samples (QcFrameMonitor collects
    // them while the benchmark runs).
    void recordGuiFrame(double guiCpuMs, qint64 entityNs, qint64 previewNs, const QList<QcRenderSample> &samples);
    bool isRunning() const { return m_running; }

private:
    void start();
    // The flight began to show: the measurement of the track starts.
    void startTrack();
    // Clears the samples and starts collecting them from the server, renderer and mesher.
    void resetMeasurement();
    void startStanding();
    void startWalking();
    // Four times a second a torch appears or vanishes on a ring around the player, so light
    // spreads and goes away again across section and chunk borders all the time.
    void startTorchRing();
    // Every half second a source appears four metres up on a ring around the player (every third
    // one lava) or an earlier one is taken away, so the floor floods and drains all the time.
    void startLiquidRing();
    // Turns away when stuck at a tree or cliff, so the walk keeps loading new chunks.
    void steer(QTimer *timer);
    // Switch number `index` (0 on, 1 off) of the packs of QTCRAFT_BENCHMARK_PACK_SWITCH.
    void switchPacks(int index);
    void finish();
    // Hands `measurement` to the track's receiver and forgets the track (clearTrack()).
    void handOn(const QcBenchmarkMeasurement &measurement);
    [[nodiscard]] const std::function<void(const QcBenchmarkMeasurement &)> &trackFinished() const { return m_trackFinished; }
    void setTrackFinished(std::function<void(const QcBenchmarkMeasurement &)> finished) { m_trackFinished = std::move(finished); }
    [[nodiscard]] const QString &track() const { return m_track; }
    void setTrack(const QString &track) { m_track = track; }
    // How long a run measures (0: a track's run until the flight ends).
    [[nodiscard]] int seconds() const { return m_seconds; }
    void setSeconds(int seconds) { m_seconds = seconds; }
    void setRunning(bool running) { m_running = running; }
    // The BENCH line for scripts/bench.sh, perf-check.sh and profile.sh.
    [[nodiscard]] QString benchLine(const QList<qint64> &sorted, double p99Ms) const;
    // "key=value" pairs of the entities at the end: creatures and item stacks on the server, items
    // in the player's inventory.
    QString entityPairs() const;
    // "key=value" pairs of the client session's tick punctuality (decision E-560).
    QString clientTickPairs() const;
    // "key=value" pairs of the client's memory at the end (decision E-813).
    QString memoryPairs() const;
    void logReport(const QList<qint64> &sorted, double p99Ms) const;

    QcScreenState &m_screens;
    const QcSessionParts &m_parts;
    QcGameInput &m_input;
    const QcSettingsController &m_settings;
    int m_seconds = 0;
    bool m_running = false;
    bool m_walk = true;
    bool m_sprint = true;
    bool m_light = false;
    bool m_liquids = false;
    QElapsedTimer m_frame;
    QcVec3 m_checkpoint;
    QList<qint64> m_frameNs;
    QcFrameProfile m_frameProfile;
    QStringList m_packSwitch;
    // The active packs before the first switch, restored by the second.
    QStringList m_packsBefore;
    // Since the start of the measurement, for the pack switches.
    QElapsedTimer m_clock;
    std::array<QcPackSwitchHitch, 2> m_switches;
    // The switch in progress (-1 before the first).
    int m_switch = -1;
    // Takes the measurement of a track's benchmark; empty for the other scenarios.
    std::function<void(const QcBenchmarkMeasurement &)> m_trackFinished;
    // The track's name; empty for the other scenarios.
    QString m_track;
    // Counts the measurements, so that the timer of an earlier one cannot end a later one.
    int m_measurements = 0;
};
