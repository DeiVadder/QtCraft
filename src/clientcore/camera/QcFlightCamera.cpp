// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/camera/QcFlightCamera.h"

#include <QtMath>

#include <algorithm>
#include <cmath>

namespace {

// The extra turn of the outside views against the figure's view: none behind, half a turn in
// front, three quarters to its right (as QcViewCamera::place).
double modeTurn(QcCameraMode mode)
{
    switch (mode) {
    case QcCameraMode::Front:
        return 180.0;
    case QcCameraMode::Side:
        return 270.0;
    case QcCameraMode::Behind:
    case QcCameraMode::FirstPerson:
        break;
    }
    return 0.0;
}

double wrapped(double degrees)
{
    const double turned = std::fmod(degrees, 360.0);
    return turned < 0.0 ? turned + 360.0 : turned;
}

} // namespace

namespace QcFlightCamera {

QcVec3 forward(double yaw, double pitch)
{
    const double y = qDegreesToRadians(yaw);
    const double p = qDegreesToRadians(pitch);
    return {std::sin(y) * std::cos(p), std::sin(p), -std::cos(y) * std::cos(p)};
}

QcViewCamera::Placement place(const QcFlightSample &sample, QcCameraMode mode)
{
    if (mode == QcCameraMode::FirstPerson) {
        return {sample.eye, static_cast<float>(sample.look.yaw), static_cast<float>(sample.look.pitch)};
    }

    // Behind, the camera keeps the figure's pitch; in front and beside it, only the orbit's.
    const double yaw = wrapped(sample.look.yaw + modeTurn(mode) + sample.orbit.yaw);
    const double basePitch = mode == QcCameraMode::Behind ? sample.look.pitch : 0.0;
    const double pitch = std::clamp(basePitch - sample.orbit.pitch, -maxPitch, maxPitch);
    const QcVec3 position = sample.eye - forward(yaw, pitch) * sample.distance;
    return {position, static_cast<float>(yaw), static_cast<float>(pitch)};
}

} // namespace QcFlightCamera
