// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

class QQuickWindow;

// The graphics adapter the game draws with (decision E-1312): recorded on the render thread when
// the window's QRhi is made (QcAppWindow, QcOffscreenRender) and read on the GUI thread by the
// benchmark. Guarded by a mutex.
namespace QcGraphicsDevice {

// The API and the adapter.
struct Info
{
    // "D3D11", "Metal", "Vulkan" ... (QRhi::backendName()).
    QString api;
    // The adapter's name from the driver ("NVIDIA GeForce RTX 3070").
    QString name;
};

// Records the adapter of a new QRhi.
void record(const Info &info);
// The adapter recorded last; empty strings before the first.
[[nodiscard]] Info current();
// Asks for GPU timestamps on `window` (not made yet; decision E-1315): the GPU time per frame of
// the debug display and the benchmark on every platform, without QSG_RHI_PROFILE.
void enableTimestamps(QQuickWindow &window);

} // namespace QcGraphicsDevice
