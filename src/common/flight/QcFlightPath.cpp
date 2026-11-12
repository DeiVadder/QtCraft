// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/flight/QcFlightPath.h"

#include "common/core/QcBlockPos.h"
#include "common/flight/QcFlightSpline.h"
#include "common/flight/QcFlightTrackParser.h"

#include <QtMath>

#include <algorithm>
#include <cmath>

namespace {

// The look along `direction`; none for a direction too short to tell.
std::optional<QcFlightLook> lookAlong(const QcVec3 &direction)
{
    const double horizontal = std::hypot(direction.x, direction.z);
    if (horizontal + std::abs(direction.y) < 1e-6) {
        return std::nullopt;
    }
    return QcFlightLook{qRadiansToDegrees(std::atan2(direction.x, -direction.z)), qRadiansToDegrees(std::atan2(direction.y, horizontal))};
}

} // namespace

QcFlightPath::QcFlightPath(const QcFlightTrack &track)
    : m_name(track.name)
    , m_preloadSeconds(track.preloadSeconds)
{
    for (const QcFlightWaypoint &waypoint : track.waypoints) {
        m_times.append(waypoint.time);
        m_channels[X].append(waypoint.position.x);
        m_channels[Y].append(waypoint.position.y);
        m_channels[Z].append(waypoint.position.z);
        m_channels[Fov].append(waypoint.fieldOfView);
        m_channels[Distance].append(waypoint.distance);
        m_channels[OrbitYaw].append(waypoint.orbit.yaw);
        m_channels[OrbitPitch].append(waypoint.orbit.pitch);
    }
    resolveLooks(track);
}

void QcFlightPath::resolveLooks(const QcFlightTrack &track)
{
    QList<double> yaws;
    QList<double> pitches;
    QcFlightLook last;
    for (qsizetype i = 0; i < track.waypoints.size(); ++i) {
        const QcFlightWaypoint &waypoint = track.waypoints[i];
        std::optional<QcFlightLook> look = waypoint.look;
        if (!look && waypoint.lookAt) {
            look = lookAlong(*waypoint.lookAt - waypoint.position);
        }
        if (!look) {
            const auto along = [this, i](Channel channel) { return QcFlightSpline::keySlope(times(), channels(channel), i); };
            look = lookAlong({along(X), along(Y), along(Z)});
        }
        // A waypoint that cannot tell keeps the look before it.
        last = look.value_or(last);
        yaws.append(last.yaw);
        pitches.append(last.pitch);
    }
    setChannels(Yaw, QcFlightSpline::unwrapDegrees(yaws));
    setChannels(Pitch, pitches);
}

double QcFlightPath::value(Channel channel, double seconds) const
{
    return QcFlightSpline::value(times(), channels(channel), seconds);
}

double QcFlightPath::slope(Channel channel, double seconds) const
{
    return QcFlightSpline::slope(times(), channels(channel), seconds);
}

QcFlightSample QcFlightPath::at(double seconds) const
{
    const double t = std::clamp(seconds, 0.0, duration());
    QcFlightSample sample;
    sample.seconds = t;
    sample.eye = {value(X, t), value(Y, t), value(Z, t)};
    sample.velocity = {slope(X, t), slope(Y, t), slope(Z, t)};
    const double yaw = std::fmod(value(Yaw, t), 360.0);
    sample.look = {yaw < 0.0 ? yaw + 360.0 : yaw, std::clamp(value(Pitch, t), -90.0, 90.0)};
    // The spline may overshoot between keys; the camera stays within the ranges a track may set.
    using namespace QcFlightTrackParser;
    sample.fieldOfView = std::clamp(value(Fov, t), minFieldOfView, maxFieldOfView);
    sample.distance = std::clamp(value(Distance, t), minDistance, maxDistance);
    sample.orbit = {value(OrbitYaw, t), value(OrbitPitch, t)};
    return sample;
}

QcChunkPos QcFlightPath::chunkOf(const QcVec3 &point)
{
    return QcBlockPos{static_cast<int>(std::floor(point.x)), 0, static_cast<int>(std::floor(point.z))}.chunk();
}

QList<QcChunkPos> QcFlightPath::chunksAround(double seconds, int radius) const
{
    const QcChunkPos centre = chunkOf(at(seconds).eye);
    QList<QcChunkPos> chunks{centre};
    for (int ring = 1; ring <= radius; ++ring) {
        for (int dx = -ring; dx <= ring; ++dx) {
            // The first and the last column of the ring whole, of the others the two ends.
            const int step = std::abs(dx) == ring ? 1 : 2 * ring;
            for (int dz = -ring; dz <= ring; dz += step) {
                chunks.append({centre.x + dx, centre.z + dz});
            }
        }
    }
    return chunks;
}
