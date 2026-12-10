// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickWindow>

#include <functional>

class QcContentRegistry;
class QcFlightRun;
class QcPlayerController;
class QcScreenState;
class QcSessionWiring;
class QcSettingsController;
class QcWorldLibraryController;
class QcWorldStarter;
enum class QcFlightScenery : quint8;
struct QcFlightTrack;
struct QcSessionParts;

// The camera flights the game shows as scenery (decisions E-1666 to E-1669). Behind the main menu:
// an unsaved world of the content's menu track (QcFlightScenery::Menu), made from code and data
// like any new world, in which the server flies the player's own figure on wings along the track,
// round after round. It runs only in a run of the game that is not scripted (setAllowed()), while
// the setting is on, the main menu shows and the content has such a track; it pauses while the
// window is minimised or hidden, and draws at the frame limit of the menus. Its world makes no
// sound and no chat; starting any world or joining a server ends it first
// (QcGameController::stopSession()). Behind the credits: the content's credits track
// (QcFlightScenery::Credits) where the player waits, when he waits in the track's dimension. Lives
// in the GUI thread beside QcGameController, which owns it.
class QcSceneryFlight : public QObject
{
    Q_OBJECT

public:
    // What the menu's flight depends on: a run that is not scripted (`allowed`), the player's
    // setting (`enabled`), the main menu shown after the game's start (`inMenu`), a track of the
    // content (`hasTrack`) and a window neither minimised nor hidden (`windowVisible`).
    struct Conditions
    {
        bool allowed = false;
        bool enabled = true;
        bool inMenu = false;
        bool hasTrack = false;
        bool windowVisible = true;
    };
    // Whether the menu's flight is off, runs or pauses.
    enum class State { Off, Running, Paused };

    // What the scenery is made of; all of them outlive it.
    struct Parts
    {
        QcSessionParts &session;
        QcWorldStarter &worlds;
        QcFlightRun &flight;
        QcScreenState &screens;
        const QcSettingsController &settings;
        QcWorldLibraryController &library;
        QcSessionWiring &wiring;
        const QcPlayerController &player;
    };

    // `begin` wires a new session (QcGameController::beginSession), `end` ends the session and its
    // server (QcGameController::stopSession).
    QcSceneryFlight(const Parts &parts, std::function<void()> begin, std::function<void()> end, QObject *parent = nullptr);

    // Whether a run shows the menu's flight: one of the game, not a `scripted` one or a test;
    // QTCRAFT_MENU_FLIGHT=1 shows it there too (for pictures), 0 never.
    [[nodiscard]] static bool allowedInRun(bool scripted);
    // What the menu's flight does under `conditions`.
    [[nodiscard]] static State stateFor(const Conditions &conditions);
    // Whether the game can fly `track` of `content` as scenery (decision E-1666): its generator or
    // prepared world, or for one in the player's world its dimension, is known.
    [[nodiscard]] static bool usable(const QcFlightTrack &track, const QcContentRegistry &content);
    // The track of `content` shown as `scenery`; null without a usable one.
    [[nodiscard]] static const QcFlightTrack *trackFor(const QcContentRegistry &content, QcFlightScenery scenery);

    // Whether the run may show the menu's flight: not in tests and scripted runs (QcAppStartup).
    void setAllowed(bool allowed);
    // The window, whose visibility pauses the menu's flight.
    void setWindow(QQuickWindow *window);
    // The session ended (QcGameController::stopSession()): the menu's world is gone, the flight
    // behind the credits ends.
    void sessionStopped();
    // A flight of the run began (true) or stopped (false) to show (QcFlightRun::setShowingChanged).
    void flightShown(bool showing);
    // Whether the session is the menu's world.
    [[nodiscard]] bool running() const { return m_running; }

private:
    [[nodiscard]] Conditions conditions() const;
    // The content's track for the menu; null without one.
    [[nodiscard]] const QcFlightTrack *menuTrack() const;
    // Starts, pauses or ends the menu's flight as the conditions want; queued from the signals that
    // change them, so that a world never starts inside another one's emission.
    void update();
    void scheduleUpdate();
    // Makes the menu's world of `track` with the session joining it.
    void start(const QcFlightTrack &track);
    // Every tick of a session: the menu's world asks for its flight once it plays, and again after
    // each round; a refused flight ends the menu's world.
    void ticked();
    // The session plays: a pause wished before goes to the server now.
    void sessionPlaying();
    // Sends the wished pause to the server of the menu's world once it plays.
    void sendPause();
    // The credits show or end: their flight plays or stops.
    void creditsChanged();
    // The world shows behind the menu or the credits (QcScreenState::sceneryShown).
    void updateShown();
    void setRunning(bool running);
    void setPaused(bool paused);
    [[nodiscard]] bool paused() const { return m_paused; }
    [[nodiscard]] bool allowed() const { return m_allowed; }
    [[nodiscard]] bool shownOnce() const { return m_shownOnce; }
    void setShownOnce(bool shown) { m_shownOnce = shown; }
    [[nodiscard]] bool failed() const { return m_failed; }
    void setFailed(bool failed) { m_failed = failed; }
    [[nodiscard]] QQuickWindow *window() const { return m_window; }

    Parts m_parts; // NOLINT(qc-member-access): references set in the constructor only
    std::function<void()> m_begin;
    std::function<void()> m_end;
    QPointer<QQuickWindow> m_window;
    bool m_allowed = false;
    bool m_running = false;
    bool m_paused = false;
    // The menu's world has shown its flight: it stays shown between rounds.
    bool m_shownOnce = false;
    // The menu's world could not start; it is not tried again until the content changes.
    bool m_failed = false;
    bool m_updateQueued = false; // NOLINT(qc-member-access): read and written only in scheduleUpdate
};
