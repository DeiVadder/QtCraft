// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/camera/QcViewCamera.h"
#include "clientcore/figures/QcEntityPose.h"
#include "common/flight/QcFlightPath.h"

#include <QtGlobal>

#include <optional>
#include <utility>

/*! \brief Plays a camera flight on the client (decisions E-1294, E-1296), without a window or a
    player of its own: started at a tick, it tells for every tick and fraction of a tick where the
    figure is and where the camera of a view mode goes.

    The track's time follows the ticks at 20 a second, not the frames, so the same tick and
    fraction give the same view at any frame rate. The server's clock is the measure: resync()
    puts the playback back on the track's seconds the server reports when the two drift apart.
    A flight that holds stays at one moment (for pictures); a running one reaches the last
    waypoint and is finished there. Used by the game (QcFlightRun) and, through view(), by
    anything that plays a track by its own clock. */
class QcFlightPlayback
{
public:
    /*! The most the playback may drift from the server's seconds before resync() puts it back:
        two ticks. */
    static constexpr double resyncTolerance = 0.1;

    /*! Seconds before and after a moment over which turnRate() measures the turn of the track. */
    static constexpr double turnSpan = 0.25;

    /*! \brief What a frame of the flight shows: the track's sample, the figure's feet below its
        eye, the yaw the figure faces along its motion (\c {heading}) and how it glides there
        (decision E-1297), the camera of the view mode, whether the flight holds at one moment,
        whether it has reached its end and whether the figure wears wings in place of its chest
        piece (\c {wings}: the scenery of the menu and the credits, decision E-1668; the playback
        leaves it false). \qcfields */
    struct View
    {
        QcFlightSample sample;
        QcVec3 feet;
        double heading = 0.0;
        QcGlide glide;
        QcViewCamera::Placement camera;
        bool held = false;
        bool finished = false;
        bool wings = false;
    };

    /*! Starts \a path at tick \a tick, running or, with \a holdSeconds, held at that moment
        (clamped to the track). A flight that ran before is replaced. */
    void start(QcFlightPath path, quint64 tick, std::optional<double> holdSeconds);
    /*! Ends the flight. */
    void stop();
    /*! Puts a running flight at \a seconds of the track at tick \a tick when it is more than
        resyncTolerance away from them (the server's clock, decision E-1296). Returns whether it
        moved. */
    bool resync(double seconds, quint64 tick);
    /*! Returns whether a flight was started and not stopped (also once it reached its end). */
    [[nodiscard]] bool active() const { return path() != nullptr; }
    /*! Returns the track; null without a flight. */
    [[nodiscard]] const QcFlightPath *path() const { return m_path ? &*m_path : nullptr; }
    /*! Returns the moment the flight holds at; none while it runs. */
    [[nodiscard]] std::optional<double> holdSeconds() const { return m_holdSeconds; }

    /*! Returns the track's seconds at tick \a tick plus the fraction \a alpha of the next one,
        clamped to the track; 0 without a flight. */
    [[nodiscard]] double secondsAt(quint64 tick, double alpha) const;
    /*! Returns the share of the track flown at \a tick and \a alpha, 0..1. */
    [[nodiscard]] double progress(quint64 tick, double alpha) const;
    /*! Returns what the flight shows at \a tick and \a alpha for the view \a mode; none without a
        flight. */
    [[nodiscard]] std::optional<View> viewAt(quint64 tick, double alpha, QcCameraMode mode) const;
    /*! Returns what \a path shows at \a seconds for the view \a mode, by any clock. */
    [[nodiscard]] static View view(const QcFlightPath &path, double seconds, QcCameraMode mode);
    /*! Returns how fast the heading of \a path turns at \a seconds in degrees a second, positive
        to the right, measured over turnSpan before and after (within the track). */
    [[nodiscard]] static double turnRate(const QcFlightPath &path, double seconds);
    /*! Returns \a pose as the figure of \a view holds it: gliding along the track (decision
        E-1297; no stride, not on the ground, neither sneaking nor sprinting). */
    [[nodiscard]] static QcEntityPose figurePose(QcEntityPose pose, const View &view);

private:
    // The track's seconds at a tick; a running flight goes on from there at 20 ticks a second.
    struct Anchor
    {
        double seconds = 0.0;
        quint64 tick = 0;
    };

    void setPath(std::optional<QcFlightPath> path) { m_path = std::move(path); }
    void setHoldSeconds(std::optional<double> seconds) { m_holdSeconds = seconds; }
    [[nodiscard]] const Anchor &anchor() const { return m_anchor; }
    void setAnchor(Anchor anchor) { m_anchor = anchor; }

    std::optional<QcFlightPath> m_path;
    Anchor m_anchor;
    std::optional<double> m_holdSeconds;
};
