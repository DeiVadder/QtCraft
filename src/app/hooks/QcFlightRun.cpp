// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/hooks/QcFlightRun.h"

#include "app/debug/QcAppLogging.h"
#include "clientcore/session/QcClientSession.h"
#include "common/content/dimensions/QcDimensionDefinition.h"
#include "common/physics/QcPhysics.h"
#include "common/world/QcGeneratorVersion.h"
#include "worldgen/generators/QcWorldGenerators.h"

#include <QCoreApplication>

using namespace Qt::StringLiterals;

void QcFlightRun::configure(const QcFlightTrack &track, std::optional<double> holdSeconds)
{
    setScenery(false);
    setTrack(track);
    setHoldSeconds(holdSeconds);
    setReachedEnd(false);
    // A run may fly again (the benchmark from the menu): the next world asks anew.
    ownPlayback().stop();
    setPhase(Phase::Idle);
}

void QcFlightRun::configureScenery(const QcFlightTrack &track)
{
    configure(track, std::nullopt);
    setScenery(true);
}

void QcFlightRun::startCredits(const QcFlightTrack &track, quint64 tick)
{
    ownCredits().start(QcFlightPath(track), tick, std::nullopt);
    creditsShowing(true);
    qCInfo(lcStartup).noquote() << u"Flight %1 behind the credits from tick %2"_s.arg(track.name).arg(tick);
}

void QcFlightRun::stopCredits()
{
    if (!creditsShown()) {
        return;
    }
    ownCredits().stop();
    creditsShowing(false);
}

void QcFlightRun::creditsShowing(bool showing) const
{
    // The server's flight tells the game itself while it shows.
    if (phase() != Phase::Flying && m_showingChanged) {
        m_showingChanged(showing);
    }
}

QcCameraMode QcFlightRun::camera(QcCameraMode own) const
{
    return scenery() || creditsShown() ? QcCameraMode::Behind : own;
}

std::optional<QcFlightPlayback::View> QcFlightRun::creditsFrame(quint64 tick, double alpha)
{
    std::optional<QcFlightPlayback::View> view = credits().viewAt(tick, alpha, QcCameraMode::Behind);
    if (view && view->finished) {
        // Round and round while the credits last.
        ownCredits().start(*credits().path(), tick, std::nullopt);
        view = credits().viewAt(tick, alpha, QcCameraMode::Behind);
    }
    if (view) {
        view->wings = true;
    }
    return view;
}

void QcFlightRun::abandon()
{
    ownPlayback().stop();
    if (phase() == Phase::Asked || phase() == Phase::Flying) {
        setPhase(Phase::Over);
    }
}

void QcFlightRun::clear()
{
    setScenery(false);
    ownPlayback().stop();
    setTrack(std::nullopt);
    setHoldSeconds(std::nullopt);
    setReachedEnd(false);
    setPhase(Phase::Idle);
}

QVariantMap QcFlightRun::worldSetup() const
{
    if (!track()) {
        return {};
    }
    const QcFlightWorld &world = track()->world;
    QVariantMap setup{{u"generator"_s, world.generator}, {u"gameMode"_s, u"creative"_s}, {u"startDimension"_s, world.dimension}};
    // A prepared world (decision E-1331) is the benchmark type with the world's name as options.
    if (!world.prepared.isEmpty()) {
        setup.insert(u"generator"_s, QString::fromLatin1(QcWorldGenerators::benchmark));
        setup.insert(u"options"_s, world.prepared);
    }
    // The track's version is one of its dimension's series (decision E-1335): the overworld's
    // own, or that of the dimension, while the overworld takes its newest frozen one.
    if (world.dimension == QLatin1StringView(QcDimensionDefinition::overworldName)) {
        setup.insert(u"generatorVersion"_s, world.generatorVersion);
    } else {
        setup.insert(u"generatorVersion"_s, QcGeneratorVersion::lastFrozen);
        setup.insert(u"dimensionVersions"_s, QVariantMap{{world.dimension, world.generatorVersion}});
    }
    return setup;
}

std::array<int, 2> QcFlightRun::spawnColumn() const
{
    if (!track()) {
        return {0, 0};
    }
    const QcBlockPos cell = QcPhysics::blockContaining(QcFlightPath(*track()).at(holdSeconds().value_or(0.0)).eye);
    return {cell.x, cell.z};
}

void QcFlightRun::setPhase(Phase phase)
{
    const bool wasShowing = m_phase == Phase::Flying;
    m_phase = phase;
    const bool showing = phase == Phase::Flying;
    if (showing != wasShowing && m_showingChanged) {
        m_showingChanged(showing);
    }
}

void QcFlightRun::worldPlaying(QcClientSession &session)
{
    const std::optional<QcFlightTrack> &run = track();
    if (!run || phase() != Phase::Idle) {
        return;
    }
    const QcFlightTrack &flown = *run;
    const std::optional<double> hold = holdSeconds();

    setPhase(Phase::Asked);
    m_startsBefore = session.prediction().flight().starts;
    QString command = u"/flight start "_s + flown.name;
    if (hold) {
        // Every digit, so the server holds at exactly the moment asked for.
        command += u' ' + QString::number(*hold, 'g', 17);
    }
    session.sendChat(command);
    qCInfo(lcStartup).noquote() << u"Flight %1 asked for at tick %2%3"_s.arg(flown.name).arg(session.tickCount())
                                       .arg(hold ? u", held at %1 s"_s.arg(*hold) : QString());
}

void QcFlightRun::answered(const QcFlightTrack &flown, const QcMsg::FlightStatus &flight, quint64 tick)
{
    if (!flight.seconds) {
        // The server's reply in the chat says why; the run fails like a bad option, the menu's
        // scenery only stays without its flight.
        qCWarning(lcStartup).noquote() << u"Flight %1 refused by the server"_s.arg(flown.name);
        setPhase(Phase::Over);
        if (!scenery()) {
            QMetaObject::invokeMethod(qApp, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
        }
        return;
    }
    ownPlayback().start(QcFlightPath(flown), tick, holdSeconds());
    ownPlayback().resync(*flight.seconds, tick);
    setPhase(Phase::Flying);
    qCInfo(lcStartup).noquote() << u"Flight %1 started at tick %2, %3 s into the track"_s.arg(flown.name).arg(tick).arg(*flight.seconds);
}

void QcFlightRun::follow(const QcFlightTrack &flown, const QcMsg::FlightStatus &flight, quint64 tick)
{
    if (phase() == Phase::Asked && flight.starts != m_startsBefore) {
        answered(flown, flight, tick);
        return;
    }
    if (phase() != Phase::Flying) {
        return;
    }
    if (!flight.seconds) {
        // The server ended the flight (its end, /flight stop, death, another game mode); the
        // menu's scenery starts its next round.
        ownPlayback().stop();
        setPhase(scenery() ? Phase::Idle : Phase::Over);
        qCInfo(lcStartup).noquote() << u"Flight %1 ended by the server"_s.arg(flown.name);
        return;
    }
    ownPlayback().resync(*flight.seconds, tick);
}

std::optional<QcFlightPlayback::View> QcFlightRun::frame(const QcMsg::FlightStatus &flight, quint64 tick, double alpha, QcCameraMode mode)
{
    if (creditsShown()) {
        return creditsFrame(tick, alpha);
    }
    const std::optional<QcFlightTrack> &run = track();
    if (!run) {
        // Without a track the playback never starts.
        return std::nullopt;
    }
    const QcFlightTrack &flown = *run;

    follow(flown, flight, tick);
    std::optional<QcFlightPlayback::View> view = ownPlayback().viewAt(tick, alpha, mode);
    if (view && view->finished) {
        // At the end the camera is the player's again, where the track left him; the menu's scenery
        // is idle again and starts anew.
        qCInfo(lcStartup).noquote() << u"Flight %1 finished after %2 s"_s.arg(flown.name).arg(view->sample.seconds);
        setReachedEnd(true);
        ownPlayback().stop();
        setPhase(scenery() ? Phase::Idle : Phase::Over);
        return std::nullopt;
    }
    if (view) {
        view->wings = scenery();
    }
    return view;
}
