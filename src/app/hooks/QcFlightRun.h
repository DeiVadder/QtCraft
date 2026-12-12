// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/camera/QcFlightPlayback.h"
#include "common/flight/QcFlightTrack.h"
#include "common/protocol/QcPlayerMessages.h"

#include <QVariantMap>

#include <array>
#include <functional>
#include <optional>
#include <utility>

class QcClientSession;

// The camera flight of the run (--flight <track>, --flight-at <seconds>; decisions E-1294 to
// E-1296): the world the track names, the start of the flight once the world plays (/flight start
// on the server) and the flight of every frame, which QcFrameDriver hands to the render bridge in
// place of the player's own camera and figure. The playback follows the server: it begins when the
// player state reports the flight, keeps to the server's seconds and stops when the server ends
// the flight or the track's end is reached; a refused start ends the run with code 1. It also plays
// the scenery flights (decisions E-1668, E-1669): the one behind the main menu as the server flies
// it, round after round, and the one behind the credits by the session's ticks alone.
class QcFlightRun
{
public:
    // Where the flight of the run is.
    enum class Phase {
        // No flight asked for (yet).
        Idle,
        // /flight start sent, the server has not answered.
        Asked,
        // The server flies the player; the playback runs.
        Flying,
        // The flight ended or was refused; the camera is the player's again.
        Over,
    };

    // Called with true when the flight begins to show and with false when it stops: the game hides
    // the HUD meanwhile (decision E-1296).
    void setShowingChanged(std::function<void(bool showing)> changed) { m_showingChanged = std::move(changed); }
    // The track to fly and, for pictures, the moment to hold at.
    void configure(const QcFlightTrack &track, std::optional<double> holdSeconds);
    // The flight behind the main menu (decision E-1669): as configure(), but at the track's end the
    // run is idle again (the next worldPlaying() starts it anew), a refused start only ends it, and
    // the figure glides on wings seen from behind (decision E-1668).
    void configureScenery(const QcFlightTrack &track);
    // Whether the run flies the main menu's scenery.
    [[nodiscard]] bool scenery() const { return m_scenery; }
    // Plays `track` behind the credits from the session's tick `tick` on, by the session's ticks and
    // without the server, from its beginning again at its end (decision E-1668).
    void startCredits(const QcFlightTrack &track, quint64 tick);
    // Ends the flight behind the credits.
    void stopCredits();
    // Whether the flight behind the credits plays.
    [[nodiscard]] bool creditsShown() const { return credits().active(); }
    // The view of the frames: from behind for the scenery of the menu and the credits, else `own`.
    [[nodiscard]] QcCameraMode camera(QcCameraMode own) const;
    // Whether the run flies a track.
    [[nodiscard]] bool wanted() const { return track().has_value(); }
    // The track of the run; none without one.
    [[nodiscard]] const std::optional<QcFlightTrack> &track() const { return m_track; }
    // The setup of the unsaved world the track names (QcGameController::startSingleplayer): its
    // generator (the benchmark type for a prepared world) and versions (the track's for its
    // dimension, decision E-1335), the creative mode and the dimension.
    [[nodiscard]] QVariantMap worldSetup() const;
    // The block column the player spawns above: the one of the first moment shown.
    [[nodiscard]] std::array<int, 2> spawnColumn() const;
    // The world plays: asks the server to fly the player along the track (once per run).
    void worldPlaying(QcClientSession &session);
    // The flight shown in this frame (`alpha`: the frame's fraction of a tick) for the view
    // `mode`; none without a running flight. Follows the flight the session's player state
    // reports (`flight`) at its tick `tick`.
    [[nodiscard]] std::optional<QcFlightPlayback::View> frame(const QcMsg::FlightStatus &flight, quint64 tick, double alpha, QcCameraMode mode);
    // The world ends under the flight (a benchmark run is cancelled, decision E-1314): the playback
    // stops and the run is over.
    void abandon();
    // Forgets the track (the benchmark run ended or was cancelled before its world played): the
    // playback stops, the next own world flies nothing.
    void clear();
    // Where the flight of the run is.
    [[nodiscard]] Phase phase() const { return m_phase; }
    // The playback, for its progress.
    [[nodiscard]] const QcFlightPlayback &playback() const { return m_playback; }
    // Whether the flight reached the track's end (not stopped by the server before).
    [[nodiscard]] bool reachedEnd() const { return m_reachedEnd; }

private:
    // The flight behind the credits at tick `tick` and the fraction `alpha` of the next one.
    [[nodiscard]] std::optional<QcFlightPlayback::View> creditsFrame(quint64 tick, double alpha);
    // Tells the game whether a flight shows (`showing`) when the server's flight does not.
    void creditsShowing(bool showing) const;
    [[nodiscard]] const QcFlightPlayback &credits() const { return m_credits; }
    QcFlightPlayback &ownCredits() { return m_credits; }
    void setScenery(bool scenery) { m_scenery = scenery; }
    // Follows the server's report `flight` on the track `flown` at tick `tick`: starts, resyncs or
    // stops the playback.
    void follow(const QcFlightTrack &flown, const QcMsg::FlightStatus &flight, quint64 tick);
    // Answers the server's first report `flight` after the start was asked for: starts the playback
    // of `flown` at tick `tick`, or ends the run when the server refused it.
    void answered(const QcFlightTrack &flown, const QcMsg::FlightStatus &flight, quint64 tick);
    void setPhase(Phase phase);
    void setTrack(const std::optional<QcFlightTrack> &track) { m_track = track; }
    void setReachedEnd(bool reached) { m_reachedEnd = reached; }
    // The moment the run holds at; none for a running flight.
    [[nodiscard]] std::optional<double> holdSeconds() const { return m_holdSeconds; }
    void setHoldSeconds(std::optional<double> seconds) { m_holdSeconds = seconds; }
    // The playback the run starts, moves and stops.
    QcFlightPlayback &ownPlayback() { return m_playback; }

    std::optional<QcFlightTrack> m_track;
    std::optional<double> m_holdSeconds;
    QcFlightPlayback m_playback;
    // The flight behind the credits, played by the client alone.
    QcFlightPlayback m_credits;
    Phase m_phase = Phase::Idle;
    std::function<void(bool showing)> m_showingChanged;
    // The starts the server had handled when the run asked for its flight.
    quint32 m_startsBefore = 0;
    bool m_reachedEnd = false;
    bool m_scenery = false;
};
