// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/tick/QcSessionCore.h"

#include "common/enchanting/QcArmourEnchanting.h"
#include "common/gameplay/QcEffectRules.h"
#include "common/physics/QcGlideFlight.h"
#include "common/physics/QcPhysics.h"
#include "common/protocol/QcConnection.h"
#include "common/protocol/QcProtocol.h"
#include "common/protocol/QcTransport.h"

#include <QTimer>

#include <tuple>

QcSessionCore::QcSessionCore(std::unique_ptr<QcTransport> transport, Sink sink)
    : m_sink(std::move(sink))
    , m_timer(new QTimer(this))
    , m_pacer(static_cast<qint64>(QcPhysics::tickDuration * 1e9))
{
    if (transport) {
        attach(std::move(transport));
    }
    m_clock.start();
    m_now = [this] { return m_clock.nsecsElapsed(); };
    m_timer->setTimerType(Qt::PreciseTimer);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &QcSessionCore::onTimer);
}

QcSessionCore::~QcSessionCore()
{
    // Before the members the connection's signals reach (the sink) are gone.
    shutdown();
}

void QcSessionCore::attach(std::unique_ptr<QcTransport> transport)
{
    Q_ASSERT(!m_connection);
    m_connection = std::make_unique<QcConnection>(std::move(transport), QcProtocol::Peer::Server,
                                                  [this](QcMessage &&message) { onMessage(std::move(message)); });
    connect(m_connection.get(), &QcConnection::closed, this, &QcSessionCore::onClosed);
}

void QcSessionCore::moveAllToThread(QThread *thread)
{
    moveToThread(thread);
    if (m_connection) {
        Q_ASSERT(!m_connection->transport().keepsItsThread());
        m_connection->moveToThread(thread);
        m_connection->transport().moveToThread(thread);
    }
}

bool QcSessionCore::transportKeepsItsThread() const
{
    return m_connection && m_connection->transport().keepsItsThread();
}

void QcSessionCore::apply(const QcSessionCommand &command)
{
    if (command.isMirrored()) {
        ++m_mirroredApplied;
    }
    if (const auto *start = std::get_if<QcSessionCommand::Start>(&command.what)) {
        this->start(*start);
    } else if (const auto *intent = std::get_if<QcSessionCommand::SetIntent>(&command.what)) {
        m_prediction.setIntent(intent->intent);
    } else if (const auto *flight = std::get_if<QcSessionCommand::SetFlight>(&command.what)) {
        m_gameMode.setFlightWanted(flight->wanted);
    } else if (std::holds_alternative<QcSessionCommand::ResetCorrections>(command.what)) {
        m_prediction.resetCorrections();
    } else if (const auto *send = std::get_if<QcSessionCommand::Send>(&command.what)) {
        if (m_connection) {
            m_connection->send(send->message);
        }
        // In one step with the message: the next input already moves as the server will (E-986).
        if (const auto *draw = std::get_if<QcMsg::DrawLauncher>(&send->message)) {
            m_prediction.setUsingItem(draw->action == QcMsg::DrawLauncher::Action::Draw);
        }
    } else if (const auto *predicted = std::get_if<QcSessionCommand::PredictBlocks>(&command.what)) {
        m_blocks.predict(predicted->sequence, predicted->blocks);
    } else if (const auto *rocket = std::get_if<QcSessionCommand::FireRocket>(&command.what)) {
        m_prediction.fireRocket(rocket->flight);
    } else if (std::holds_alternative<QcSessionCommand::Close>(command.what) && m_connection) {
        m_connection->close();
    }
}

void QcSessionCore::start(const QcSessionCommand::Start &start)
{
    m_connection->send(start.hello);
    if (start.timer) {
        m_pacer.start(m_now());
        m_timer->start(static_cast<int>(QcPhysics::tickDuration * 1000.0));
    }
}

void QcSessionCore::onTimer()
{
    runDueTicks();
    if (!m_closed) {
        // Rounded up: a shot a little early would find nothing due and cost a wake-up.
        const qint64 untilNs = m_pacer.untilNextNs(m_now());
        m_timer->start(static_cast<int>((untilNs + 999'999) / 1'000'000));
    }
}

int QcSessionCore::runDueTicks()
{
    if (!m_playing || m_closed) {
        // Nothing would run: the punctuality counts from the first tick that plays.
        m_pacer.start(m_now());
        return 0;
    }

    const int due = m_pacer.take(m_now());
    for (int i = 0; i < due; ++i) {
        tick();
    }
    return due;
}

bool QcSessionCore::tick()
{
    if (!m_playing || m_closed) {
        return false;
    }

    // The round trip goes on being measured while the server pauses or the player is dead.
    if (const std::optional<QcMsg::LatencyProbe> probe = m_latency.due()) {
        m_connection->send(*probe);
    }

    QcSessionEvent::Ticked ticked;
    // A paused server takes no input (decision E-877): the player rests where the server has him.
    if (!m_vitals.isDead() && !m_serverPaused) {
        const std::shared_ptr<const QcContentRegistry> &content = m_blocks.content();
        m_prediction.setMovementEffects(content ? QcEffectRules::movement(*content, m_vitals.effects()) : QcMovementEffects{}, m_vitals.movementEpoch());
        const QcMovement movement = m_gameMode.rules().movement();
        const QcPlayerInput input = m_prediction.predict(*m_blocks.world(), m_gameMode.flightWanted(), movement, push(movement));
        if (!m_prediction.riding().isRiding()) {
            // A landing or a mode without flight ended the flight: the wish follows the state.
            m_gameMode.stepped(m_prediction.motion().flying);
        }
        m_connection->send(QcMsg::PlayerInput{input});
        m_linkStats.inputSent(input.sequence, m_now());
        ticked.predicted = true;
    } else {
        // No step: the interpolation between the last two ticks stands still (decision E-960).
        m_prediction.rest();
    }

    m_linkStats.setTraffic(m_connection->traffic());
    ticked.after = prediction();
    m_sink({std::move(ticked)});
    return true;
}

void QcSessionCore::onMessage(QcMessage &&message)
{
    if (m_closed) {
        return;
    }

    if (const auto *state = std::get_if<QcMsg::PlayerState>(&message)) {
        reconcile(*state);
        return;
    }
    // Answered here on the tick thread, so the round trip does not wait for a frame (decision E-848).
    if (const auto *ping = std::get_if<QcMsg::Ping>(&message)) {
        m_connection->send(QcMsg::Pong{ping->nonce});
        return;
    }
    // Taken on arrival, so the round trip does not include the wait for the next tick (decision E-886).
    if (const auto *echo = std::get_if<QcMsg::LatencyEcho>(&message)) {
        m_latency.echoed(echo->nonce);
        return;
    }

    // The core needs the blocks and the creatures that push the player only: an invalid message
    // closes the session (QcClientSession), and what changed the session takes from its own mirror.
    std::ignore = m_blocks.handle(message);
    m_pushBodies.apply(message);
    if (const auto *inventory = std::get_if<QcMsg::InventoryState>(&message); inventory && m_blocks.content()) {
        // Wings carry the next inputs while they still glide (decision E-1340).
        m_prediction.setWings(QcGlideFlight::usableWings(*m_blocks.content(), inventory->equipment.at(QcEquipmentSlot::Chest)));
        // So do the enchantments of the armour (decision E-1474).
        m_prediction.setWorn(QcArmourEnchanting::movement(*m_blocks.content(), inventory->equipment));
    }
    if (const auto *welcome = std::get_if<QcMsg::Welcome>(&message);
        welcome && welcome->restoredView && welcome->protocolVersion == QcProtocol::version) {
        // The session sets the same view; the core must not tick with the old one meanwhile.
        QcPlayerInput intent = m_prediction.intent();
        intent.yaw = welcome->yaw;
        intent.pitch = welcome->pitch;
        m_prediction.setIntent(intent);
    } else if (std::holds_alternative<QcMsg::DimensionChange>(message) && m_playing) {
        // No step into a world without chunks: the ticks wait for the place in the new dimension
        // (PlayerState, decision E-1002).
        m_playing = false;
    } else if (const auto *mode = std::get_if<QcMsg::GameMode>(&message)) {
        m_gameMode.setMode(mode->mode);
    } else if (const auto *pause = std::get_if<QcMsg::ServerPause>(&message)) {
        m_serverPaused = pause->paused;
    } else if (m_vitals.apply(message) == QcClientVitals::Change::Health && m_vitals.isDead()) {
        // A player comes back from death on the ground.
        m_gameMode.setFlightWanted(false);
    }
    m_sink({QcSessionEvent::Received{std::move(message)}});
}

void QcSessionCore::reconcile(const QcMsg::PlayerState &state)
{
    m_linkStats.acknowledged(state.lastInputSequence, m_now());
    const bool usingItemRefused = m_prediction.usingItemRefused(state);
    if (usingItemRefused) {
        m_prediction.setUsingItem(false);
    }
    // A player saved while flying flies on after joining (decision E-284).
    if (m_prediction.reconcile(state, m_blocks.world(), m_gameMode.rules().movement()) == QcPrediction::Reconciled::Placed) {
        m_gameMode.setFlightWanted(state.motion.flying);
    }
    if (m_blocks.world()) {
        m_playing = true;
    }
    m_sink({QcSessionEvent::Reconciled{state, prediction(), usingItemRefused}});
}

void QcSessionCore::onClosed()
{
    if (m_closed) {
        return;
    }

    m_closed = true;
    m_timer->stop();
    m_sink({QcSessionEvent::Closed{m_connection->lastError(), m_connection->transport().closedByPeer()}});
}

QcVec3 QcSessionCore::push(QcMovement movement) const
{
    // As the server does (QcServer::handleInput): a spectator has no body to push, a rider sits in
    // his cart.
    const std::shared_ptr<const QcContentRegistry> &content = m_blocks.content();
    if (!content || movement == QcMovement::NoClip || m_prediction.riding().isRiding()) {
        return {};
    }
    // The inputs not yet acknowledged are those sent during the last round trip: as many ticks
    // ahead of the creatures the server sent last is this input when it arrives there.
    const int lead = m_pushLeads ? static_cast<int>(m_prediction.pendingInputCount()) : 0;
    return m_pushBodies.pushOnPlayer(m_prediction.motion().position, *content, lead);
}

QcSessionEvent::Prediction QcSessionCore::prediction() const
{
    return {m_prediction, m_gameMode.flightWanted(), m_mirroredApplied};
}

void QcSessionCore::stop()
{
    m_timer->stop();
    m_closed = true;
}

void QcSessionCore::shutdown()
{
    stop();
    m_connection.reset();
}
