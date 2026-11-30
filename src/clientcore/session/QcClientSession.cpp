// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/session/QcClientSession.h"

#include "clientcore/debug/QcClientLogging.h"
#include "clientcore/tick/QcSessionLink.h"
#include "clientcore/tick/QcSessionThread.h"
#include "common/content/registry/QcSoundKeys.h"
#include "common/diagnostics/QcBuildInfo.h"
#include "common/physics/QcPhysics.h"
#include "common/protocol/QcChatText.h"
#include "common/protocol/QcProtocol.h"
#include "common/protocol/QcTransport.h"


#include <QCoreApplication>

#include <cmath>

using namespace Qt::StringLiterals;

QcClientSession::QcClientSession(std::unique_ptr<QcTransport> transport, QString playerName, QObject *parent)
    : QObject(parent)
    , m_playerName(std::move(playerName))
    , m_link(std::make_unique<QcSessionLink>(std::move(transport), [this](const QcSessionEvent &event) { onEvent(event); }))
{
    connectParts();
}

QcClientSession::QcClientSession(std::unique_ptr<QcSessionThread> thread, std::unique_ptr<QcTransport> transport, QString playerName)
    : m_playerName(std::move(playerName))
    , m_link(std::make_unique<QcSessionLink>(std::move(thread), std::move(transport),
                                             [this](const QcSessionEvent &event) { onEvent(event); }))
{
    connectParts();
}

void QcClientSession::connectParts()
{
    const auto send = [this](const QcMessage &message) { sendToServer(message); };
    m_gameMode.setSender(send);
    m_gameMode.setWishListener([this](bool wanted) { m_link->command({QcSessionCommand::SetFlight{wanted}}); });
    m_debug.setSender(send);
    m_trading.setSender(send);
    m_signEditor.setMessageSender(send);
    m_stonecutter.setSender(send);
    m_enchanting.setSender(send);
    m_anvil.setSender(send);
    m_smithing.setSender(send);
    m_grindstone.setSender(send);
    m_beacon.setSender(send);
    m_admin.setSender(send);
}

QcClientSession::~QcClientSession()
{
    // The core may still call back while it stops; the parts it calls must still be there.
    m_link.reset();
}

void QcClientSession::start(TickMode mode)
{
    const bool timer = mode != TickMode::Manual;
    const bool threaded = mode == TickMode::Threaded && QcSessionLink::threadWanted();
    const QcMsg::Hello hello{QcProtocol::version, m_playerName, m_appearance, QcBuildInfo::clientText(QCoreApplication::applicationName()).left(QcMsg::Hello::maxClientLength)};
    m_link->start({hello, timer}, threaded);
    m_helloSent = true;
}

QcTickTiming &QcClientSession::tickTiming() const
{
    return m_link->timing();
}

QcLinkStats &QcClientSession::linkStats() const
{
    return m_link->linkStats();
}

std::optional<QcRoundTripSummary> QcClientSession::latency() const
{
    return m_link->latency();
}

void QcClientSession::setIntent(const QcPlayerInput &intent)
{
    m_prediction.setIntent(intent);
    m_link->command({QcSessionCommand::SetIntent{m_prediction.intent()}});
    refreshTarget();
}

void QcClientSession::resetLatency()
{
    m_link->resetLatency();
}

void QcClientSession::resetCorrections()
{
    m_prediction.resetCorrections();
    m_link->command({QcSessionCommand::ResetCorrections{}});
}

void QcClientSession::disconnectFromServer()
{
    if (m_state == State::Disconnected) {
        return;
    }

    sendToServer(QcMsg::Disconnect{u"Client left"_s, {}, {}});
    m_link->command({QcSessionCommand::Close{}});
}

void QcClientSession::setState(State state)
{
    if (m_state == state) {
        return;
    }

    m_state = state;
    emit stateChanged(state);
}

void QcClientSession::onEvent(const QcSessionEvent &event)
{
    if (const auto *received = std::get_if<QcSessionEvent::Received>(&event.what)) {
        handleMessage(received->message);
    } else if (const auto *ticked = std::get_if<QcSessionEvent::Ticked>(&event.what)) {
        onTicked(*ticked);
    } else if (const auto *reconciled = std::get_if<QcSessionEvent::Reconciled>(&event.what)) {
        onReconciled(*reconciled);
    } else if (const auto *closed = std::get_if<QcSessionEvent::Closed>(&event.what)) {
        onClosed(*closed);
    }
}

void QcClientSession::onClosed(const QcSessionEvent::Closed &closed)
{
    const QString &error = closed.error;
    m_debug.closed();
    m_admin.closed();
    if (m_disconnectReason.isEmpty()) {
        m_disconnectReason = error.isEmpty() ? u"Connection closed"_s : error;
        setEnding(closed.byPeer || error.isEmpty() ? QcSessionEnding::PeerClosed : QcSessionEnding::Lost);
    }

    setState(State::Disconnected);
    emit disconnected(m_disconnectReason);
}

void QcClientSession::handleMessage(const QcMessage &message)
{
    if (m_state == State::Disconnected) {
        return;
    }

    // The boss bars only watch for a DimensionChange; the others handle it too.
    if (!m_bossBars.handle(message) && !handleConnectionMessage(message) && !handleWorldMessage(message) && !handlePlayerMessage(message)
        && !handleEntityMessage(message) && !handleMachineMessage(message) && !m_trading.handle(message)
        && !m_signEditor.handle(message) && !m_stonecutter.handle(message) && !m_enchanting.handle(message) && !m_anvil.handle(message) && !m_smithing.handle(message)
        && !m_beacon.handle(message) && !m_grindstone.handle(message)
        && !m_admin.receive(message)) {
        qCWarning(lcSession) << "Ignoring unexpected message type" << message.index();
    }
}

void QcClientSession::setCreditsShown(bool shown)
{
    // The same again (credits sent twice, closed twice) changes nothing.
    if (shown == m_creditsShown) {
        return;
    }
    m_creditsShown = shown;
    emit creditsChanged();
}

void QcClientSession::setEnding(QcSessionEnding ending)
{
    m_ending = ending;
}

void QcClientSession::closeWithError(const QString &reason, QcSessionEnding ending)
{
    m_disconnectReason = reason;
    setEnding(ending);
    m_link->command({QcSessionCommand::Close{}});
}

bool QcClientSession::handleConnectionMessage(const QcMessage &message)
{
    if (const auto *welcome = std::get_if<QcMsg::Welcome>(&message)) {
        onWelcome(*welcome);
    } else if (const auto *disconnect = std::get_if<QcMsg::Disconnect>(&message)) {
        m_disconnectMessage = *disconnect;
        closeWithError(QcChatText::display(*disconnect), QcSessionEnding::Refused);
    } else if (const auto *challenge = std::get_if<QcMsg::LoginChallenge>(&message)) {
        sendToServer(m_login.answer(*challenge));
    } else if (const auto *players = std::get_if<QcMsg::PlayerList>(&message)) {
        m_players = players->players;
        emit playersChanged();
    } else if (const auto *pause = std::get_if<QcMsg::ServerPause>(&message)) {
        m_serverPaused = pause->paused;
        if (!m_serverPaused) {
            m_entities.restartClock();
        }
        emit serverPauseChanged();
    } else if (const auto *credits = std::get_if<QcMsg::Credits>(&message)) {
        // Credits seen before end at once: the server waits for the answer to send him home.
        if (credits->show) {
            setCreditsShown(true);
        } else {
            sendToServer(QcMsg::Respawn{});
        }
    } else {
        return false;
    }
    return true;
}

bool QcClientSession::handleWorldMessage(const QcMessage &message)
{
    if (const auto *debug = std::get_if<QcMsg::ServerDebug>(&message)) {
        m_debug.receive(*debug);
        return true;
    }
    if (const auto *sound = std::get_if<QcMsg::SoundEvent>(&message)) {
        cue({sound->key, sound->position, sound->volume, sound->pitch, QcSoundCue::Origin::Server, m_tickCount});
        return true;
    }

    // Only a lightning strike needs the listener (its thunder).
    const bool lightning = std::holds_alternative<QcMsg::Lightning>(message);
    const QcVec3 eye = lightning ? playerMotion().position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0} : QcVec3{};
    const std::optional<QcWorldMirror::Change> change = m_worldMirror.handle(message, eye, m_tickCount);
    if (!change) {
        return false;
    }

    if (!change->error.isEmpty()) {
        closeWithError(change->error, QcSessionEnding::LocalError);
    } else if (change->contentReady) {
        emit contentReady();
    } else if (change->loaded) {
        emit chunkLoaded(*change->loaded);
    } else if (change->unloaded) {
        emit chunkUnloaded(*change->unloaded);
    } else if (change->dimensionChanged) {
        // Nothing of the old dimension is seen or aimed at any more (decision E-1002).
        m_entities.clear();
        m_hand.setMining(false);
        emit dimensionChanged();
    }
    for (const auto &[pos, previous] : change->blocks) {
        emit blockChanged(pos, previous);
    }
    for (const auto &[pos, previous] : change->rolledBack) {
        emit playerBlockChanged(pos, previous);
    }
    return true;
}

void QcClientSession::onVitalsChanged(QcClientVitals::Change change)
{
    switch (change) {
    case QcClientVitals::Change::Health:
        // A fresh hit tilts the view and flashes the own figure (decision E-971).
        if (m_vitals.hurt()) {
            m_animation.hurt(m_vitals.hurtFrom(), intent().yaw);
        }
        if (m_vitals.isDead()) {
            // A player comes back from death on the ground.
            m_hand.setMining(false);
            m_hand.dropDraw();
            m_gameMode.mirrorFlight(false);
        }
        emit healthChanged();
        break;
    case QcClientVitals::Change::Food:
        emit foodChanged();
        break;
    case QcClientVitals::Change::Experience:
        emit experienceChanged();
        break;
    case QcClientVitals::Change::Air:
        // A bubble that goes under water pops at the player's eyes (decision E-955).
        if (m_vitals.bubblePopped()) {
            cue({QString::fromLatin1(QcSoundKeys::playerBubblePop), playerMotion().position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0}, 1.0f, 1.0f,
                 QcSoundCue::Origin::Local, m_tickCount});
        }
        emit airChanged();
        break;
    case QcClientVitals::Change::Frost:
        emit frostChanged();
        break;
    case QcClientVitals::Change::None:
        break;
    }
}

bool QcClientSession::handlePlayerMessage(const QcMessage &message)
{
    if (const auto *inventory = std::get_if<QcMsg::InventoryState>(&message)) {
        if (!m_inventory.apply(*inventory, m_worldMirror.content().get())) {
            closeWithError(u"Server sent an invalid inventory"_s, QcSessionEnding::LocalError);
            return true;
        }
        emit inventoryChanged();
    } else if (const auto *open = std::get_if<QcMsg::OpenCrafting>(&message)) {
        emit craftingOpened(open->size);
    } else if (const auto *chat = std::get_if<QcMsg::ChatMessage>(&message)) {
        emit chatReceived(QcChatText::display(*chat, [this](const QString &key) {
            const std::shared_ptr<const QcContentRegistry> content = m_worldMirror.content();
            const QString text = content ? content->translations().translate(key, m_contentLanguage) : QString();
            return text == key ? QString() : text;
        }));
    } else if (const QcClientVitals::Change change = m_vitals.apply(message); change != QcClientVitals::Change::None) {
        onVitalsChanged(change);
    } else if (const auto *progress = std::get_if<QcMsg::AdvancementProgress>(&message)) {
        const QStringList reached = m_advancements.apply(*progress, m_worldMirror.content().get());
        emit advancementsChanged();
        for (const QString &advancement : reached) {
            emit advancementReached(advancement);
        }
    } else if (const auto *mode = std::get_if<QcMsg::GameMode>(&message)) {
        m_gameMode.setMode(mode->mode);
        m_gameMode.setAdventure(mode->adventure);
        emit gameModeChanged();
    } else {
        return false;
    }

    return true;
}

bool QcClientSession::handleEntityMessage(const QcMessage &message)
{
    if (const auto *spawn = std::get_if<QcMsg::EntitySpawn>(&message)) {
        if (!m_entities.spawn(*spawn, m_worldMirror.content().get())) {
            closeWithError(u"Server sent an unknown entity type"_s, QcSessionEnding::LocalError);
        }
    } else if (const auto *moves = std::get_if<QcMsg::EntityMoves>(&message)) {
        m_entities.moves(*moves);
        m_worldMirror.addInk(*moves, m_entities.all(), m_tickCount);
    } else if (const auto *removed = std::get_if<QcMsg::EntityRemove>(&message)) {
        m_entities.remove(*removed);
    } else {
        return false;
    }
    return true;
}

void QcClientSession::onWelcome(const QcMsg::Welcome &welcome)
{
    if (welcome.protocolVersion != QcProtocol::version) {
        closeWithError(u"Server uses protocol version %1, this client %2"_s.arg(welcome.protocolVersion).arg(QcProtocol::version),
                       QcSessionEnding::ProtocolMismatch);
        return;
    }

    m_welcome = welcome;
    if (welcome.restoredView) {
        QcPlayerInput intent = m_prediction.intent();
        intent.yaw = welcome.yaw;
        intent.pitch = welcome.pitch;
        setIntent(intent);
    }

    setState(State::Loading);

    if (m_appearancePending) {
        m_appearancePending = false;
        sendToServer(QcMsg::SetAppearance{m_appearance});
    }
    m_debug.welcomed();
    m_admin.welcomed();
}

void QcClientSession::onReconciled(const QcSessionEvent::Reconciled &reconciled)
{
    if (m_state == State::Disconnected) {
        return;
    }

    adopt(reconciled.after);
    if (reconciled.usingItemRefused) {
        m_hand.dropDraw();
    }
    if (m_state == State::Loading && m_worldMirror.world()) {
        setState(State::Playing);
    }
}

void QcClientSession::adopt(const QcSessionEvent::Prediction &prediction)
{
    // Until the core has applied the session's latest wish to fly and reset of the corrections, the
    // session's own values are newer than the core's (other commands do not hold them back).
    const bool current = prediction.mirroredApplied >= m_link->mirroredGiven();
    m_prediction.mirror(prediction.prediction, current);
    if (current) {
        m_gameMode.mirrorFlight(prediction.flightWanted);
    }
}

void QcClientSession::tick()
{
    m_link->tick();
}

void QcClientSession::onTicked(const QcSessionEvent::Ticked &event)
{
    if (m_state != State::Playing || !m_worldMirror.world()) {
        adopt(event.after);
        return;
    }

    ++m_tickCount;
    m_worldMirror.tick(m_tickCount);
    // Spectators and the dead wake no spawner, as on the server (decision E-730).
    const bool awake = !isDead() && gameMode().mode() != QcGameMode::Spectator;
    m_worldMirror.tickSpawners(awake ? std::optional{playerMotion().position} : std::nullopt);
    m_entities.tickBy(serverSpeed());

    // A hotbar selection the server dropped is sent again (decision E-582).
    m_inventory.resendLostSelection();
    m_animation.tick(m_inventory.heldItem(), m_hand.isMining(), QcSwingSpeed::of(m_vitals.effects()), m_hand.drawProgress(1.0));
    m_hand.tickLauncher(*m_worldMirror.content(), m_worldMirror.timeSpeed());
    updateSounds();
    adopt(event.after);
    if (!event.predicted) {
        // Nothing to simulate while the server pauses or until it respawns the player; a rider
        // keeps the own motion (QcPrediction::mirror), so it rests here too (decision E-960).
        m_prediction.rest();
        emit ticked();
        return;
    }

    if (m_prediction.riding().ridesCart()) {
        m_prediction.followCart(m_entities, *m_worldMirror.content());
    } else if (m_prediction.riding().drivesBoat()) {
        rowingSounds();
    } else {
        const QcEntityMotion &motion = m_prediction.motion();
        const QcEntityMotion &previous = m_prediction.previousMotion();
        m_animation.stepped(previous, motion);
        const QList<QcSoundCue> steps = m_sounds.local().update(previous, motion, m_prediction.intent().sneak, *m_worldMirror.world());
        for (const QcSoundCue &step : steps) {
            cue(step);
        }
    }

    apply(m_hand.updateMining(*m_worldMirror.world(), *m_worldMirror.content()));
    if (!m_vitals.isDead()) {
        apply(m_hand.tickUse(*m_worldMirror.world(), *m_worldMirror.content()));
    }
    emit ticked();
}

void QcClientSession::rowingSounds()
{
    // The driver hears the boat splash down and the strokes of the paddle on the water (decision
    // E-920); on land it makes no steps.
    const std::optional<QcBoatState> &boat = m_prediction.boat();
    const std::optional<QcBoatState> &before = m_prediction.previousBoat();
    if (!boat || !before || !boat->motion.inWater) {
        return;
    }
    const QList<QcSoundCue> strokes = m_sounds.local().update(before->motion, boat->motion, false, *m_worldMirror.world());
    for (const QcSoundCue &stroke : strokes) {
        cue(stroke);
    }
}

void QcClientSession::cue(QcSoundCue cue)
{
    if (const std::optional<QcSoundCue> recorded = m_sounds.record(std::move(cue), m_tickCount)) {
        emit soundCue(*recorded);
    }
}

void QcClientSession::updateSounds()
{
    m_entities.stepSounds(*m_worldMirror.world(), [this](const QcSoundCue &step) { cue(step); });
    const QcVec3 eye = playerMotion().position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0};
    const double rain = m_worldMirror.weather().rainAt(static_cast<int>(std::floor(eye.y)));
    m_sounds.updateAmbience(*m_worldMirror.world(), eye, rain, m_tickCount, [this](const QcSoundCue &sound) { cue(sound); });
    m_sounds.updateBiomeAmbience(m_worldMirror.atmosphere().current(), eye, m_tickCount, [this](const QcSoundCue &sound) { cue(sound); });
    // Wing beats, the rocket's blast and the glide wind (decisions E-1394, E-1395).
    const QList<QcSoundCue> moved = m_motionSounds.update(playerMotion(), entities(), *m_worldMirror.content(), m_tickCount);
    for (const QcSoundCue &sound : moved) {
        cue(sound);
    }
    const QList<QcSoundCue> thunder = m_worldMirror.weather().tick(m_tickCount);
    for (const QcSoundCue &sound : thunder) {
        cue(sound);
    }
}

void QcClientSession::refreshTarget()
{
    m_hand.setDimension(m_worldMirror.dimension().name);
    if (m_worldMirror.world()) {
        m_hand.refreshTarget(*m_worldMirror.world(), *m_worldMirror.content());
    } else {
        m_hand.clearTarget();
    }
}

bool QcClientSession::useItem()
{
    if (m_state != State::Playing || m_vitals.isDead()) {
        return false;
    }
    return apply(m_hand.use(*m_worldMirror.world(), *m_worldMirror.content()));
}

bool QcClientSession::pressUse()
{
    // The hold is armed before the first use, so that a screen the use opens at once (cancelUse)
    // also ends the hold.
    if (m_state == State::Playing && !m_vitals.isDead()) {
        m_hand.holdUse();
    }
    return useItem();
}

bool QcClientSession::attack()
{
    if (m_state != State::Playing || m_vitals.isDead()) {
        return false;
    }
    return apply(m_hand.attack());
}

void QcClientSession::sendToServer(const QcMessage &message)
{
    m_link->command({QcSessionCommand::Send{message}});
}

void QcClientSession::setMining(bool mining)
{
    const bool pressed = mining && !m_hand.miningRequested();
    m_hand.setMining(mining);
    if (!pressed || m_state != State::Playing || m_vitals.isDead()) {
        return;
    }

    if (m_blockPrediction.isOn()) {
        apply(m_hand.strike(*m_worldMirror.world(), *m_worldMirror.content()));
    }
    // A press that reaches nothing swings into the air (decision E-1449).
    apply(m_hand.swingIntoAir());
}

quint32 QcClientSession::predictBlocks(const QList<QcMsg::BlockUpdate> &blocks)
{
    const quint32 sequence = m_blockPrediction.next(blocks);
    if (sequence == 0) {
        return 0;
    }

    // The core shows them too (its player walks against a placed block) before the request leaves.
    m_link->command({QcSessionCommand::PredictBlocks{sequence, blocks}});
    const QList<QcBlockMirror::Changed> changed = m_worldMirror.predict(sequence, blocks);
    for (const auto &[pos, previous] : changed) {
        emit playerBlockChanged(pos, previous);
    }
    return sequence;
}

bool QcClientSession::apply(QcHandActions::HandEffect effect)
{
    // The answers to the hand's requests arrive later (the transports deliver queued), so the
    // screens are marked before the server can open one.
    using HandEffect = QcHandActions::HandEffect;
    switch (effect) {
    case HandEffect::None:
        return false;
    case HandEffect::Handled:
        break;
    case HandEffect::Swing:
        m_animation.swing();
        break;
    case HandEffect::UsedEntity:
        m_machine.usedBlock();
        m_trading.usedEntity();
        m_animation.use();
        break;
    case HandEffect::UsedBlock:
        m_machine.usedBlock();
        m_animation.use();
        break;
    case HandEffect::Use:
        m_animation.use();
        break;
    case HandEffect::Rocket:
        // The rocket goes with the next input (decision E-1342).
        if (const QcItemDefinition *held = m_inventory.heldDefinition(*m_worldMirror.content())) {
            m_link->command({QcSessionCommand::FireRocket{static_cast<quint8>(held->rocketFlight)}});
        }
        m_animation.use();
        break;
    case HandEffect::Refused:
        if (m_refusals.report(m_tickCount)) {
            emit actionRefused();
        }
        return false;
    }
    return true;
}

void QcClientSession::setAppearance(const QcAppearance &appearance)
{
    m_appearance = appearance;
    if (m_state == State::Playing || m_state == State::Loading) {
        sendToServer(QcMsg::SetAppearance{appearance});
    } else if (m_state == State::Connecting && m_helloSent) {
        // Hello is on its way with the old look; send the new one once welcomed.
        m_appearancePending = true;
    }
}

bool QcClientSession::dropItem(bool wholeStack)
{
    if (m_state != State::Playing || m_vitals.isDead() || inventory().selectedStack().isEmpty()) {
        return false;
    }
    sendToServer(QcMsg::DropItem{wholeStack});
    return true;
}

void QcClientSession::closeCredits()
{
    // Closed twice (the animation ended as the player skipped) answers once.
    if (!m_creditsShown) {
        return;
    }
    setCreditsShown(false);
    sendToServer(QcMsg::Respawn{});
}

void QcClientSession::respawn()
{
    if (m_vitals.isDead()) {
        sendToServer(QcMsg::Respawn{});
    }
}

void QcClientSession::requestPause(bool paused)
{
    sendToServer(QcMsg::PauseRequest{paused});
}

void QcClientSession::sendChat(const QString &text)
{
    if (!text.trimmed().isEmpty()) {
        sendToServer(QcMsg::ChatInput{text.trimmed()});
    }
}

bool QcClientSession::handleMachineMessage(const QcMessage &message)
{
    const std::optional<QcClientMachineScreen::Change> change = m_machine.handle(message, m_worldMirror.content().get());
    if (!change) {
        return false;
    }

    switch (*change) {
    case QcClientMachineScreen::Change::Opened:
        emit machineOpened();
        break;
    case QcClientMachineScreen::Change::Changed:
        emit machineChanged();
        break;
    case QcClientMachineScreen::Change::Closed:
        emit machineClosed();
        break;
    case QcClientMachineScreen::Change::None:
        break;
    }
    return true;
}

void QcClientSession::closeMachine()
{
    if (!m_machine.closeLocally()) {
        return;
    }

    sendToServer(QcMsg::CloseMachine{});
    emit machineClosed();
}

void QcClientSession::selectHotbarSlot(int slot)
{
    m_inventory.selectHotbarSlot(slot);
    emit inventoryChanged();
}
