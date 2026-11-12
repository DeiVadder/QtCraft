// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/benchmark/QcBenchmarkOverrides.h"

#include "app/display/QcDisplaySettings.h"
#include "app/settings/QcSettingsController.h"

void QcBenchmarkOverrides::apply(int viewDistance, QcCameraMode camera, bool uncapped)
{
    // A second apply() keeps the values from before the first.
    if (!active()) {
        m_viewDistance = m_settings.viewDistance();
        m_camera = m_settings.cameraModeValue();
    }
    setActive(true);
    m_settings.overrideViewDistance(viewDistance);
    m_settings.overrideCameraMode(camera);
    m_settings.display()->holdUncapped(uncapped);
}

void QcBenchmarkOverrides::restore()
{
    if (!active()) {
        return;
    }
    setActive(false);
    m_settings.setViewDistance(m_viewDistance);
    m_settings.setCameraModeValue(m_camera);
    m_settings.display()->holdUncapped(false);
}
