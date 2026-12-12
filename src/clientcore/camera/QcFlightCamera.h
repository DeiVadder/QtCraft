// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/camera/QcViewCamera.h"
#include "common/flight/QcFlightPath.h"

/*! \brief The camera of a camera flight (decision E-1294).

    In the first person it sits in the figure's eye and looks along the track's view. Every other
    view mode follows the figure from the outside, at the waypoints' distance and angle (orbit):
    behind it turned by the orbit's yaw and raised by its pitch, in front of it or beside it turned
    by another half or quarter turn. The camera always looks at the figure's eye; it does not pull
    in at walls (the track is laid out so that the camera stays free). */
namespace QcFlightCamera {

/*! The steepest pitch of the camera, in degrees. */
inline constexpr double maxPitch = 89.0;

/*! Returns where the camera of \a mode is for the flight's \a sample. */
[[nodiscard]] QcViewCamera::Placement place(const QcFlightSample &sample, QcCameraMode mode);
/*! Returns the unit vector a camera at \a yaw and \a pitch (degrees) looks along. */
[[nodiscard]] QcVec3 forward(double yaw, double pitch);

} // namespace QcFlightCamera
