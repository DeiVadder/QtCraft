// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcResult.h"
#include "common/flight/QcFlightTrack.h"

#include <QJsonObject>
#include <QString>

/*! \brief Parses camera flights (flights/<name>.json, decision E-1290).

    A track is refused as a whole with the first problem: fewer than two or more than
    QcFlightTrack::maxWaypoints waypoints, a waypoint without time or speed, times that do not
    increase from 0, a position, look or point that is not a list of numbers, values out of their
    range (the view distance up to what a player can set, QcViewDistance), a missing generator
    version or one that is not frozen in the series of the track's dimension (a \c {"current"}
    world names none, decision E-1667), an unknown weather, a \c {speed} on the first waypoint, a
    \c {"scenery"} other than \c {"menu"} for a world of its own or \c {"credits"} for a
    \c {"current"} one (decision E-1666). */
namespace QcFlightTrackParser {

/*! The range of the field of view, in degrees. \qcshared */
inline constexpr double minFieldOfView = 30.0;
inline constexpr double maxFieldOfView = 110.0;
/*! The range of the third person's distance, in metres. \qcshared */
inline constexpr double minDistance = 0.5;
inline constexpr double maxDistance = 64.0;
/*! The fastest straight line a waypoint's \c {speed} gives, in metres a second. */
inline constexpr double maxSpeed = 100.0;
/*! The longest flight, in seconds. */
inline constexpr double maxDuration = 3600.0;

/*! Returns the track described by \a json, its name qualified with \a packNamespace, or the first
    problem found. */
[[nodiscard]] QcResult<QcFlightTrack> parseFlight(const QJsonObject &json, const QString &packNamespace);

} // namespace QcFlightTrackParser
