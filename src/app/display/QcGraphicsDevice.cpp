// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/display/QcGraphicsDevice.h"

#include <QQuickGraphicsConfiguration>
#include <QQuickWindow>

#include <mutex>

namespace {

struct Recorded
{
    // The render thread records the device when the QRhi exists; the GUI thread reads it for a
    // benchmark result. Both hand the info over under this mutex.
    std::mutex mutex;
    QcGraphicsDevice::Info info;
};

Recorded &recorded()
{
    static Recorded instance;
    return instance;
}

} // namespace

namespace QcGraphicsDevice {

void record(const Info &info)
{
    Recorded &store = recorded();
    const std::scoped_lock lock(store.mutex);
    store.info = info;
}

Info current()
{
    Recorded &store = recorded();
    const std::scoped_lock lock(store.mutex);
    return store.info;
}

void enableTimestamps(QQuickWindow &window)
{
    // Read when the scene graph makes its QRhi (QRhi::EnableTimestamps); the command buffer's
    // lastCompletedGpuTime() then says how long the GPU took for a frame.
    QQuickGraphicsConfiguration config = window.graphicsConfiguration();
    config.setTimestamps(true);
    window.setGraphicsConfiguration(config);
}

} // namespace QcGraphicsDevice
