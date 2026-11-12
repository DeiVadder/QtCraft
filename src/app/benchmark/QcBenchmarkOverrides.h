// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/camera/QcViewCamera.h"

class QcSettingsController;

// The settings a benchmark run holds for its length (decisions E-1314, E-1315): the view distance
// and the camera of the run, and no frame limit when it measures uncapped. Nothing of it is saved;
// restore() gives the player's values back, after the end of a run as after a cancelled one.
class QcBenchmarkOverrides
{
public:
    explicit QcBenchmarkOverrides(QcSettingsController &settings)
        : m_settings(settings)
    {
    }

    // Holds the run's view distance and camera, and lifts the frame limit when `uncapped`.
    void apply(int viewDistance, QcCameraMode camera, bool uncapped);
    // Gives the values from before apply() back; nothing without one.
    void restore();
    [[nodiscard]] bool active() const { return m_active; }

private:
    void setActive(bool active) { m_active = active; }

    QcSettingsController &m_settings;
    bool m_active = false;
    // The player's values before apply().
    int m_viewDistance = 0;
    QcCameraMode m_camera = QcCameraMode::FirstPerson;
};
