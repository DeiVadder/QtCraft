// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/benchmark/QcBenchmarkMachineInfo.h"

#include "app/display/QcDisplaySettings.h"
#include "app/display/QcGraphicsDevice.h"
#include "app/hooks/QcOffscreenRender.h"
#include "app/settings/QcRenderSettings.h"
#include "app/settings/QcSettingsController.h"
#include "common/core/QcProcessMemory.h"
#include "common/diagnostics/QcBuildInfo.h"
#include "common/flight/QcFlightTrack.h"

#include <QQuickWindow>
#include <QSysInfo>
#include <QThread>

#include <cmath>

namespace QcBenchmarkMachineInfo {

QcBenchmarkMachine current()
{
    QcBenchmarkMachine machine;
    machine.os = QSysInfo::prettyProductName();
    machine.cpu = QcBuildInfo::cpuName();
    if (machine.cpu.isEmpty()) {
        machine.cpu = QSysInfo::currentCpuArchitecture();
    }
    machine.cores = QThread::idealThreadCount();
    machine.memoryMb = QcProcessMemory::machineMb();
    const QcGraphicsDevice::Info device = QcGraphicsDevice::current();
    machine.gpu = device.name;
    machine.graphicsApi = device.api;
    machine.version = QcBuildInfo::version();
    machine.commit = QcBuildInfo::gitCommit();
    return machine;
}

QcBenchmarkSetup setup(const QcFlightTrack &track, QcCameraMode camera, const QcSettingsController &settings, const QQuickWindow *window)
{
    QcBenchmarkSetup setup;
    setup.track = track.name;
    setup.trackSeconds = track.duration();
    setup.camera = camera;
    const QcRenderOptions &render = settings.rendering()->options();
    setup.renderMode = render.mode;
    setup.quality = render.quality;
    setup.viewDistance = settings.viewDistance();
    if (window) {
        const double ratio = window->effectiveDevicePixelRatio();
        setup.width = static_cast<int>(std::lround(window->width() * ratio));
        setup.height = static_cast<int>(std::lround(window->height() * ratio));
    }
    // What paced the frames during the run, not the stored settings (decision E-1315): offscreen
    // frames come at the refresh rate unless the run lifted the limit.
    const QcDisplaySettings &display = *settings.display();
    setup.offscreen = QcOffscreenRender::requested();
    setup.vsync = setup.offscreen ? !display.uncappedHeld() : display.vsyncInEffect();
    setup.frameLimit = display.activeFrameLimit();
    return setup;
}

} // namespace QcBenchmarkMachineInfo
