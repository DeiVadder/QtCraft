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
    connect(&m_parts.player, &QcPlayerController::creditsChanged, this, &QcSceneryFlight::creditsChanged);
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
    if (m_window) {
        disconnect(m_window, nullptr, this, nullptr);
    }
    m_window = window;
    if (window) {
        connect(window, &QWindow::visibilityChanged, this, &QcSceneryFlight::scheduleUpdate);
    }
    scheduleUpdate();
}

QcSceneryFlight::Conditions QcSceneryFlight::conditions() const
{
    const QWindow::Visibility visibility = m_window ? m_window->visibility() : QWindow::Windowed;
    return {.allowed = allowed(),
            .enabled = m_parts.settings.menuFlight(),
            .inMenu = m_parts.screens.phase() == QcScreenState::Phase::Menu && !m_parts.screens.starting(),
            .hasTrack = menuTrack() != nullptr,
            .windowVisible = visibility != QWindow::Minimized && visibility != QWindow::Hidden};
}

const QcFlightTrack *QcSceneryFlight::menuTrack() const
{
    // Not before the game's start has loaded the content: asking would load it here.
    if (!allowed() || !m_parts.library.loadedContent()) {
        return nullptr;
    }
    return qcSceneryTrack(m_parts.library.loadedContent()->flights(), QcFlightScenery::Menu);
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
    if (state == State::Off) {
        if (running()) {
            m_end();
        }
        return;
    }
    // Only from a menu without a world: a server being joined keeps its session elsewhere.
    if (!running() && !failed() && !m_parts.session.session) {
        start(*menuTrack());
    }
    setPaused(state == State::Paused);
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
    // The menu's world is silent and keeps no chat (decision E-1669).
    m_parts.wiring.setBackdrop(true);
    m_begin();
    m_parts.wiring.setBackdrop(false);
    parts.session->start();
    setRunning(true);
    qCInfo(lcGame).noquote() << u"Menu flight %1 starts"_s.arg(track.name);
}

void QcSceneryFlight::ticked()
{
    const QcClientSession *session = m_parts.session.session.get();
    if (running() && session && session->state() == QcClientSession::State::Playing && m_parts.flight.phase() == QcFlightRun::Phase::Idle) {
        m_parts.flight.worldPlaying(*m_parts.session.session);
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
    const QcFlightTrack *track = content ? qcSceneryTrack(content->flights(), QcFlightScenery::Credits) : nullptr;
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
    m_paused = false;
    setShownOnce(false);
    setRunning(false);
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
    if (paused == this->paused() || !m_parts.session.session) {
        return;
    }
    m_paused = paused;
    m_parts.session.session->requestPause(paused);
}
