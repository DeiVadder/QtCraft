// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/session/QcSceneryFlight.h"

#include "app/controllers/QcPlayerController.h"
#include "app/controllers/QcScreenState.h"
#include "app/controllers/QcWorldLibraryController.h"
#include "app/debug/QcAppLogging.h"
#include "app/hooks/QcFlightRun.h"
#include "app/session/QcNewWorldSetup.h"
#include "app/session/QcSessionParts.h"
#include "app/session/QcSessionWiring.h"
#include "app/session/QcWorldStarter.h"
#include "app/settings/QcCharacterSettings.h"
#include "app/settings/QcSettingsController.h"
#include "clientcore/session/QcClientSession.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/flight/QcFlightTrack.h"
#include "worldgen/benchmark/QcBenchmarkWorlds.h"
#include "worldgen/generators/QcWorldGenerators.h"
#include "worlds/QcLocalServerHost.h"

#include <QTimer>

#include <utility>

using namespace Qt::StringLiterals;

QcSceneryFlight::QcSceneryFlight(const Parts &parts, std::function<void()> begin, std::function<void()> end, QObject *parent)
    : QObject(parent)
    , m_parts(parts)
    , m_begin(std::move(begin))
    , m_end(std::move(end))
{
    connect(&m_parts.screens, &QcScreenState::phaseChanged, this, &QcSceneryFlight::scheduleUpdate);
    connect(&m_parts.screens, &QcScreenState::startingChanged, this, &QcSceneryFlight::scheduleUpdate);
    connect(&m_parts.settings, &QcSettingsController::settingsChanged, this, &QcSceneryFlight::scheduleUpdate);
    // Mods switched in the menu: the menu's world is made again with the new content.
    connect(&m_parts.library, &QcWorldLibraryController::contentReset, this, [this] {
        setFailed(false);
        if (running()) {
            m_end();
        }
        scheduleUpdate();
    });
    connect(&m_parts.wiring, &QcSessionWiring::ticked, this, &QcSceneryFlight::ticked);
    connect(&m_parts.wiring, &QcSessionWiring::playing, this, &QcSceneryFlight::sessionPlaying);
    connect(&m_parts.player, &QcPlayerController::creditsChanged, this, &QcSceneryFlight::creditsChanged);
}

bool QcSceneryFlight::allowedInRun(bool scripted)
{
    if (const QString asked = qEnvironmentVariable("QTCRAFT_MENU_FLIGHT"); !asked.isEmpty()) {
        return asked == u"1"_s;
    }
    return !scripted;
}

bool QcSceneryFlight::usable(const QcFlightTrack &track, const QcContentRegistry &content)
{
    const QcFlightWorld &world = track.world;
    if (world.current) {
        return content.worldgen().dimension(world.dimension) != nullptr;
    }
    return world.prepared.isEmpty() ? QcWorldGenerators::isKnown(world.generator) : QcBenchmarkWorlds::isKnown(world.prepared);
}

const QcFlightTrack *QcSceneryFlight::trackFor(const QcContentRegistry &content, QcFlightScenery scenery)
{
    return qcSceneryTrack(content.flights(), scenery, [&content](const QcFlightTrack &track) { return usable(track, content); });
}

QcSceneryFlight::State QcSceneryFlight::stateFor(const Conditions &conditions)
{
    if (!conditions.allowed || !conditions.enabled || !conditions.inMenu || !conditions.hasTrack) {
        return State::Off;
    }
    return conditions.windowVisible ? State::Running : State::Paused;
}

void QcSceneryFlight::setAllowed(bool allowed)
{
    // The same value again changes nothing.
    if (allowed == m_allowed) {
        return;
    }
    m_allowed = allowed;
    scheduleUpdate();
}

void QcSceneryFlight::setWindow(QQuickWindow *window)
{
    if (this->window()) {
        disconnect(this->window(), nullptr, this, nullptr);
    }
    m_window = window;
    if (window) {
        connect(window, &QWindow::visibilityChanged, this, &QcSceneryFlight::scheduleUpdate);
    }
    scheduleUpdate();
}

QcSceneryFlight::Conditions QcSceneryFlight::conditions() const
{
    const QWindow::Visibility visibility = window() ? window()->visibility() : QWindow::Windowed;
    Conditions now{.allowed = allowed(),
                   .enabled = m_parts.settings.menuFlight(),
                   .inMenu = m_parts.screens.phase() == QcScreenState::Phase::Menu && !m_parts.screens.starting(),
                   .hasTrack = false,
                   .windowVisible = visibility != QWindow::Minimized && visibility != QWindow::Hidden};
    // Only then the content is asked for: it is loaded here if nothing loaded it yet (a run
    // without audio).
    now.hasTrack = now.allowed && now.enabled && now.inMenu && menuTrack() != nullptr;
    return now;
}

const QcFlightTrack *QcSceneryFlight::menuTrack() const
{
    return trackFor(m_parts.library.content(), QcFlightScenery::Menu);
}

void QcSceneryFlight::scheduleUpdate()
{
    if (m_updateQueued) {
        return;
    }
    m_updateQueued = true;
    QTimer::singleShot(0, this, [this] {
        m_updateQueued = false;
        update();
    });
}

void QcSceneryFlight::update()
{
    const State state = stateFor(conditions());
    if (state == State::Off || failed()) {
        if (running()) {
            m_end();
        }
        return;
    }
    // Only from a menu without a world (a server being joined keeps its session elsewhere), and
    // not while the window is hidden.
    if (!running() && state == State::Running && !m_parts.session.session) {
        start(*menuTrack());
    }
    if (running()) {
        setPaused(state == State::Paused);
    }
}

void QcSceneryFlight::start(const QcFlightTrack &track)
{
    QcFlightRun &flight = m_parts.flight;
    flight.configureScenery(track);
    const QcWorldInfo world = QcNewWorldSetup::unsavedWorld(u"Menu"_s, QString::number(track.world.seed), flight.worldSetup());
    auto server = m_parts.worlds.startServer(m_parts.library.loadedContent(), world, {}, flight.spawnColumn());
    if (!server) {
        qCWarning(lcGame).noquote() << u"Menu flight %1: its world did not start: %2"_s.arg(track.name, server.error().status);
        flight.clear();
        setFailed(true);
        return;
    }

    QcSessionParts &parts = m_parts.session;
    parts.server = std::move(*server);
    parts.session = std::make_unique<QcClientSession>(parts.server->connectClient(), u"Player"_s);
    parts.session->setAppearance(m_parts.settings.character()->appearance());
    // The menu's world is silent, keeps no chat and leaves the menu's icons (decision E-1669).
    m_parts.wiring.setBackdrop(true);
    m_begin();
    parts.session->start();
    setRunning(true);
    qCInfo(lcGame).noquote() << u"Menu flight %1 starts"_s.arg(track.name);
}

void QcSceneryFlight::ticked()
{
    const QcClientSession *session = m_parts.session.session.get();
    if (!running() || !session || session->state() != QcClientSession::State::Playing) {
        return;
    }
    if (m_parts.flight.phase() == QcFlightRun::Phase::Idle) {
        m_parts.flight.worldPlaying(*m_parts.session.session);
    } else if (m_parts.flight.phase() == QcFlightRun::Phase::Over && !failed()) {
        // The server refused the flight: the world would only tick unseen. Ended outside the
        // session's own signal; not tried again until the content changes.
        qCWarning(lcGame).noquote() << u"Menu flight refused by the server; its world ends"_s;
        setFailed(true);
        scheduleUpdate();
    }
}

void QcSceneryFlight::sessionPlaying()
{
    if (paused()) {
        sendPause();
    }
}

void QcSceneryFlight::sendPause()
{
    const QcClientSession *session = m_parts.session.session.get();
    if (running() && session && session->state() == QcClientSession::State::Playing) {
        m_parts.session.session->requestPause(paused());
    }
}

void QcSceneryFlight::creditsChanged()
{
    const QcClientSession *session = m_parts.session.session.get();
    if (!m_parts.player.creditsShown() || !session) {
        m_parts.flight.stopCredits();
        return;
    }
    // The game's own tracks: a server sends none (decision E-1290). Only where the player waits.
    const std::shared_ptr<const QcContentRegistry> content = m_parts.library.loadedContent();
    const QcFlightTrack *track = content ? trackFor(*content, QcFlightScenery::Credits) : nullptr;
    if (track && track->world.dimension == session->worldMirror().dimension().name) {
        m_parts.flight.startCredits(*track, session->tickCount());
    }
}

void QcSceneryFlight::sessionStopped()
{
    m_parts.flight.stopCredits();
    if (!running()) {
        return;
    }
    // A start of another flight (the benchmark) has configured the run anew already.
    if (m_parts.flight.scenery()) {
        m_parts.flight.clear();
    }
    m_parts.wiring.setBackdrop(false);
    setShownOnce(false);
    setRunning(false);
    setPaused(false);
}

void QcSceneryFlight::flightShown(bool showing)
{
    if (showing && running()) {
        setShownOnce(true);
    }
    updateShown();
}

void QcSceneryFlight::updateShown()
{
    m_parts.screens.setSceneryShown((running() && shownOnce()) || m_parts.flight.creditsShown());
}

void QcSceneryFlight::setRunning(bool running)
{
    m_running = running;
    updateShown();
}

void QcSceneryFlight::setPaused(bool paused)
{
    // The same value again changes nothing.
    if (paused == this->paused()) {
        return;
    }
    m_paused = paused;
    sendPause();
}
