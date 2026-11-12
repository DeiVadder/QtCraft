// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/benchmark/QcBenchmarkResult.h"

class QcSettingsController;
class QQuickWindow;
struct QcFlightTrack;

// What a benchmark result records about the machine and the run (decision E-1312).
namespace QcBenchmarkMachineInfo {

// This machine: operating system, processor (QcBuildInfo::cpuName), logical cores, physical memory,
// the graphics adapter recorded last (QcGraphicsDevice), the game's version and commit.
[[nodiscard]] QcBenchmarkMachine current();
// The setup of a run of `track` with the view `camera`: the settings now and the size of the picture
// of `window` in pixels (0 x 0 without one).
[[nodiscard]] QcBenchmarkSetup setup(const QcFlightTrack &track, QcCameraMode camera, const QcSettingsController &settings,
                                     const QQuickWindow *window);

} // namespace QcBenchmarkMachineInfo
