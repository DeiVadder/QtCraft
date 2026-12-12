// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/controllers/QcWorldLibraryController.h"
#include "app/hooks/QcFlightRun.h"
#include "app/rendering/QcRenderBridge.h"
#include "app/rendering/QcWorldView.h"
#include "app/session/QcSessionParts.h"
#include "app/settings/QcSettingsController.h"
#include "clientcore/meshing/QcMeshScheduler.h"
#include "clientcore/session/QcClientSession.h"
#include "fixtures/QcTestUtil.h"
#include "server/core/QcServerConfig.h"
#include "worldgen/generators/QcTestTerrainGenerator.h"
#include "worlds/QcLocalServerHost.h"

#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

constexpr int timeoutMs = 30000;
constexpr double heldSeconds = 30.0;

} // namespace

// A camera flight in the app (decisions E-1294 to E-1296): the run asks the in-process server for
// the base game's tour held at a moment, follows the flight the player state reports, and the render
// bridge takes the track's camera and field of view and draws no hand while it runs. Once the server
// ends the flight (/flight stop) the run stops showing it and the camera is the player's again.
class TestFlightView : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    QcSessionParts m_parts;
    std::unique_ptr<QcWorldLibraryController> m_library;
    std::unique_ptr<QcSettingsController> m_settings;
    std::unique_ptr<QcWorldView> m_view;
    std::unique_ptr<QcRenderBridge> m_render;
    QcFlightRun m_run;

    QcClientSession &session() const { return *m_parts.session; }

    // The flight of the run in a frame now.
    std::optional<QcFlightPlayback::View> frame(QcCameraMode mode)
    {
        return m_run.frame(session().prediction().flight(), session().tickCount(), 0.0, mode);
    }

    // Places the camera of a frame at `eye` in first person; no time passes for the widening.
    void placeCamera(const std::optional<QcFlightPlayback::View> &flight, const QcVec3 &eye)
    {
        m_render->setFlight(flight);
        m_render->placeCamera(eye, QcCameraMode::FirstPerson, 0.0, 0.0);
        m_render->updateHand(0.0, eye, QcCameraMode::FirstPerson);
    }

private slots:
    void initTestCase()
    {
        QcServerConfig config;
        config.viewDistance = 2;
        config.worldName = u"FlightView"_s;
        config.operators = {u"Pilot"_s};
        m_parts.server = std::make_unique<QcLocalServerHost>(config, m_content, std::make_unique<QcTestTerrainGenerator>(m_content));
        m_parts.session = std::make_unique<QcClientSession>(m_parts.server->connectClient(), u"Pilot"_s);
        session().start();
        QTRY_VERIFY_WITH_TIMEOUT(session().state() == QcClientSession::State::Playing && session().world(), timeoutMs);
        m_parts.meshes = std::make_unique<QcMeshScheduler>();
        m_library = std::make_unique<QcWorldLibraryController>();
        m_settings = std::make_unique<QcSettingsController>(m_parts, *m_library, nullptr);
        m_view = std::make_unique<QcWorldView>();
        m_parts.view = m_view.get();
        m_render = std::make_unique<QcRenderBridge>(m_parts, *m_settings);
    }

    void cleanupTestCase()
    {
        m_render.reset();
        m_parts.view = nullptr;
        m_view.reset();
        m_settings.reset();
        m_parts.meshes.reset();
        m_parts.session.reset();
        QVERIFY(m_parts.server->shutdown().has_value());
        m_parts.server.reset();
    }

    void theFlightTakesTheCameraUntilTheServerEndsIt()
    {
        const QcFlightTrack *track = m_content->flight(u"qtcraft:overworld_tour"_s);
        QVERIFY(track);
        session().sendChat(u"/gamemode creative"_s);
        QTRY_VERIFY_WITH_TIMEOUT(session().gameMode().rules().mayFly, timeoutMs);

        m_run.configure(*track, heldSeconds);
        QCOMPARE(m_run.phase(), QcFlightRun::Phase::Idle);
        m_run.worldPlaying(session());
        QCOMPARE(m_run.phase(), QcFlightRun::Phase::Asked);
        // Nothing is shown before the server reports the flight.
        std::optional<QcFlightPlayback::View> flight;
        QVERIFY(QTest::qWaitFor([&] { return (flight = frame(QcCameraMode::FirstPerson)).has_value(); }, timeoutMs));
        QCOMPARE(m_run.phase(), QcFlightRun::Phase::Flying);
        QVERIFY(flight->held);
        QCOMPARE(flight->sample.seconds, heldSeconds);
        QCOMPARE(session().prediction().flight().seconds, std::optional<double>(heldSeconds));

        // The track's camera and field of view replace the player's; no hand in first person.
        placeCamera(flight, QcVec3{0.0, 200.0, 0.0});
        const QcCamera &flown = m_view->camera();
        QCOMPARE(flown.position, flight->camera.position);
        QCOMPARE(flown.yaw, flight->camera.yaw);
        QCOMPARE(flown.pitch, flight->camera.pitch);
        QCOMPARE(flown.fieldOfView, static_cast<float>(flight->sample.fieldOfView));
        QVERIFY(!m_view->showsHand());
        // The held moment stays where it is, frame after frame.
        QTest::qWait(200);
        const std::optional<QcFlightPlayback::View> later = frame(QcCameraMode::FirstPerson);
        QVERIFY(later);
        QCOMPARE(later->sample.seconds, heldSeconds);
        QCOMPARE(later->feet, flight->feet);

        // The server ends it: the run shows no flight, the camera is the player's again.
        session().sendChat(u"/flight stop"_s);
        QVERIFY(QTest::qWaitFor([&] { return !frame(QcCameraMode::FirstPerson) && m_run.phase() == QcFlightRun::Phase::Over; }, timeoutMs));
        const QcVec3 eye{1.5, 80.0, -2.5};
        placeCamera(std::nullopt, eye);
        const QcCamera &free = m_view->camera();
        QCOMPARE(free.position, eye);
        QCOMPARE(free.yaw, session().intent().yaw);
        QCOMPARE(free.fieldOfView, static_cast<float>(m_settings->fieldOfView()));
        // A later report of the server starts nothing again.
        QVERIFY(!frame(QcCameraMode::Behind));
    }

    // The menu's scenery (decision E-1669): the figure flies on wings; when the server ends the
    // flight the run is ready for the next round instead of over.
    void theSceneryIsReadyAgainWhenTheServerEndsIt()
    {
        const QcFlightTrack *track = m_content->flight(u"qtcraft:overworld_tour"_s);
        QVERIFY(track);
        session().sendChat(u"/gamemode creative"_s);
        QTRY_VERIFY_WITH_TIMEOUT(session().gameMode().rules().mayFly, timeoutMs);

        m_run.configureScenery(*track);
        m_run.worldPlaying(session());
        std::optional<QcFlightPlayback::View> flight;
        QVERIFY(QTest::qWaitFor([&] { return (flight = frame(QcCameraMode::FirstPerson)).has_value(); }, timeoutMs));
        QVERIFY(flight->wings);
        QCOMPARE(m_run.camera(QcCameraMode::FirstPerson), QcCameraMode::Behind);

        session().sendChat(u"/flight stop"_s);
        QVERIFY(QTest::qWaitFor([&] { return !frame(QcCameraMode::FirstPerson) && m_run.phase() == QcFlightRun::Phase::Idle; }, timeoutMs));
        QVERIFY(m_run.scenery());
    }

    // At the end of its track the scenery's run is ready again too: a track of one second here,
    // while the server flies the whole tour.
    void theSceneryIsReadyAgainAtTheEndOfItsTrack()
    {
        const QcFlightTrack *tour = m_content->flight(u"qtcraft:overworld_tour"_s);
        QVERIFY(tour);
        QcFlightTrack shortTrack = *tour;
        shortTrack.waypoints = tour->waypoints.mid(0, 2);
        shortTrack.waypoints[1].time = 1.0;

        m_run.configureScenery(shortTrack);
        m_run.worldPlaying(session());
        QVERIFY(QTest::qWaitFor([&] { return frame(QcCameraMode::FirstPerson).has_value(); }, timeoutMs));
        QVERIFY(QTest::qWaitFor([&] { return !frame(QcCameraMode::FirstPerson) && m_run.phase() == QcFlightRun::Phase::Idle; }, timeoutMs));
        QVERIFY(m_run.reachedEnd());
        session().sendChat(u"/flight stop"_s);
        QTRY_VERIFY_WITH_TIMEOUT(!session().prediction().flight().seconds, timeoutMs);
    }

    // A flight the server refuses (a game mode that does not fly) leaves the scenery's run over,
    // which ends the menu's world (QcSceneryFlight); the game goes on.
    void aRefusedSceneryIsOver()
    {
        const QcFlightTrack *track = m_content->flight(u"qtcraft:overworld_tour"_s);
        QVERIFY(track);
        session().sendChat(u"/gamemode survival"_s);
        QTRY_VERIFY_WITH_TIMEOUT(!session().gameMode().rules().mayFly, timeoutMs);

        m_run.configureScenery(*track);
        m_run.worldPlaying(session());
        QCOMPARE(m_run.phase(), QcFlightRun::Phase::Asked);
        QVERIFY(QTest::qWaitFor([&] { return !frame(QcCameraMode::FirstPerson) && m_run.phase() == QcFlightRun::Phase::Over; }, timeoutMs));
        QVERIFY(m_run.scenery());
        QVERIFY(!m_run.reachedEnd());
    }
};

QTEST_MAIN(TestFlightView)
#include "test_flight_view.moc"
