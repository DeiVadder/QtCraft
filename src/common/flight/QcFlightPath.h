// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcChunkPos.h"
#include "common/core/QcVec3.h"
#include "common/flight/QcFlightTrack.h"

#include <QList>
#include <QString>

#include <array>
#include <utility>

/*! \brief Where a camera flight is at one moment (decision E-1291): the figure's eye, its speed,
    the view, the field of view and the third person's camera against the view. \qcfields */
struct QcFlightSample
{
    double seconds = 0.0;
    QcVec3 eye;
    QcVec3 velocity;
    QcFlightLook look;
    double fieldOfView = 70.0;
    double distance = 4.0;
    QcFlightLook orbit;
};

/*! \brief A camera flight ready to sample (decisions E-1291, E-1293): the waypoints of a track as
    splines over time, with the view of each waypoint resolved (given, towards a point or along the
    track).

    Pure and deterministic: the same seconds give the same sample on the server, the client and in
    tests. */
class QcFlightPath
{
public:
    /*! Seconds between two points of the track whose chunks are loaded ahead. */
    static constexpr double preloadStep = 0.5;

    /*! Builds the path of \a track (at least two waypoints of increasing time, as
        QcFlightTrackParser checks). */
    explicit QcFlightPath(const QcFlightTrack &track);

    /*! Returns the name of the track. */
    [[nodiscard]] const QString &name() const { return m_name; }
    /*! Returns the seconds of the whole flight. */
    [[nodiscard]] double duration() const { return times().isEmpty() ? 0.0 : times().last(); }
    /*! Returns the seconds of the track ahead of the figure whose chunks the server loads
        (decision E-1293). */
    [[nodiscard]] double preloadSeconds() const { return m_preloadSeconds; }
    /*! Returns where the flight is at \a seconds, clamped to the track (yaw in [0, 360); field of
        view and distance within the ranges of QcFlightTrackParser, which the spline may overshoot
        between keys). */
    [[nodiscard]] QcFlightSample at(double seconds) const;
    /*! Returns the chunks within \a radius chunks of the track's point at \a seconds: the chunk
        that holds it first, then ring by ring outwards, each once. */
    [[nodiscard]] QList<QcChunkPos> chunksAround(double seconds, int radius) const;
    /*! Returns the chunk that holds \a point. */
    [[nodiscard]] static QcChunkPos chunkOf(const QcVec3 &point);

private:
    // The values smoothed over time, one spline each.
    enum Channel : std::size_t { X, Y, Z, Yaw, Pitch, Fov, Distance, OrbitYaw, OrbitPitch, ChannelCount };

    // The value of `channel` at `seconds`, and its slope.
    [[nodiscard]] double value(Channel channel, double seconds) const;
    [[nodiscard]] double slope(Channel channel, double seconds) const;
    // Fills the yaw and pitch channels: each waypoint's look as given, towards its point, or
    // along the track (the slope of the position there).
    void resolveLooks(const QcFlightTrack &track);
    // The waypoints' times and the values of each channel at them.
    [[nodiscard]] const QList<double> &times() const { return m_times; }
    [[nodiscard]] const QList<double> &channels(Channel channel) const { return m_channels[channel]; }
    void setChannels(Channel channel, QList<double> values) { m_channels[channel] = std::move(values); }

    QString m_name;
    QList<double> m_times;
    std::array<QList<double>, ChannelCount> m_channels;
    double m_preloadSeconds = 0.0;
};
