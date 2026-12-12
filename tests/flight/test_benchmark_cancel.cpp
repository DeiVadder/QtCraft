// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/benchmark/QcBenchmarkController.h"
#include "app/controllers/QcGameController.h"
#include "app/controllers/QcScreenState.h"
#include "app/hooks/QcFlightRun.h"
#include "app/hooks/QcStartupHooks.h"
#include "app/settings/QcSettingsController.h"
#include "clientcore/settings/QcGameSettings.h"
#include "common/world/QcGeneratorVersion.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

// The ways a benchmark run of the game ends without a result (decision E-1314): the pause menu,
// the loading screen left for the menu, a world that fails. Each gives the player's settings back
// and forgets the flight, so the next own world flies nothing; settings saved during a run keep the
// player's values. The run's world is not started: the test plays the screens' phases itself.
// A track of a prepared world or of the nether asks for its world (decisions E-1331, E-1335).
class TestBenchmarkCancel : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(m_data.isValid());
        qputenv("QTCRAFT_DATA_DIR", m_data.path().toUtf8());
    }

    void loadingLeftForTheMenu()
    {
        QcGameController game;
        prepare(game);
        QcScreenState &screens = *game.screens();
        screens.setPhase(QcScreenState::Phase::Loading);
        screens.setPhase(QcScreenState::Phase::Menu);

        QTRY_COMPARE(game.benchmark()->state(), QcBenchmarkController::State::Idle);
        verifyRestored(game);
        QVERIFY(!game.benchmark()->notice().isEmpty());
    }

    void pauseMenuCancels()
    {
        QcGameController game;
        prepare(game);
        QcScreenState &screens = *game.screens();
        screens.setPhase(QcScreenState::Phase::Loading);
        screens.setPhase(QcScreenState::Phase::Playing);
        QSignalSpy shown(game.benchmark(), &QcBenchmarkController::resultShown);
        screens.setOverlay(QcScreenState::Overlay::Pause);

        // The world is left and the page shows why.
        QTRY_COMPARE(game.phase(), QcScreenState::Phase::Menu);
        QTRY_COMPARE(shown.count(), 1);
        verifyRestored(game);
        QVERIFY(!game.benchmark()->notice().isEmpty());
    }

    void failedWorldKeepsItsError()
    {
        QcGameController game;
        prepare(game);
        QcScreenState &screens = *game.screens();
        QSignalSpy shown(game.benchmark(), &QcBenchmarkController::resultShown);
        screens.setPhase(QcScreenState::Phase::Loading);
        screens.setPhase(QcScreenState::Phase::Error, u"The world could not be made"_s);

        QTRY_COMPARE(game.benchmark()->state(), QcBenchmarkController::State::InWorld);
        verifyRestored(game);
        // Some event-loop turns later the error screen still stands, without the result page.
        QTest::qWait(50);
        QCOMPARE(game.phase(), QcScreenState::Phase::Error);
        QCOMPARE(game.statusText(), u"The world could not be made"_s);
        QCOMPARE(shown.count(), 0);
    }

    // A prepared world's track runs in the benchmark type with the world's name; a nether track
    // starts the overworld at its newest frozen version and the nether at the track's.
    void tracksAskForTheirWorld()
    {
        const QVariantMap horde = requestedWorld(u"horde_arena"_s);
        QCOMPARE(horde.value(u"generator"_s).toString(), u"benchmark"_s);
        QCOMPARE(horde.value(u"options"_s).toString(), u"horde"_s);
        QVERIFY(!horde.contains(u"dimensionVersions"_s));

        const QVariantMap nether = requestedWorld(u"nether_lava"_s);
        QCOMPARE(nether.value(u"startDimension"_s).toString(), u"qtcraft:nether"_s);
        QCOMPARE(nether.value(u"generatorVersion"_s).toInt(), QcGeneratorVersion::lastFrozen);
        QCOMPARE(nether.value(u"dimensionVersions"_s).toMap(), (QVariantMap{{u"qtcraft:nether"_s, 1}}));
    }

private:
    // The world setup a benchmark run of `track` asks for; the world itself is not started.
    static QVariantMap requestedWorld(const QString &track)
    {
        QcGameController game;
        disconnect(game.benchmark(), &QcBenchmarkController::worldRequested, &game, nullptr);
        QSignalSpy requested(game.benchmark(), &QcBenchmarkController::worldRequested);
        QcBenchmarkRequest request;
        request.track = track;
        const QcStatus started = game.benchmark()->start(request);
        if (!started) {
            qWarning() << started.error();
            return {};
        }
        return requested.isEmpty() ? QVariantMap() : requested.constFirst().at(2).toMap();
    }

    // The player's values, a run of the base game's tour with others, saved settings meanwhile.
    void prepare(QcGameController &game)
    {
        QcSettingsController &settings = *game.settings();
        settings.setViewDistance(playerView);
        settings.setCameraModeValue(QcCameraMode::FirstPerson);
        settings.saveSettings();
        // The test plays the world's phases itself.
        disconnect(game.benchmark(), &QcBenchmarkController::worldRequested, &game, nullptr);

        QcBenchmarkRequest request;
        request.track = u"overworld_tour"_s;
        request.camera = QcCameraMode::Behind;
        request.viewDistance = runView;
        const QcStatus started = game.benchmark()->start(request);
        QVERIFY2(started, started ? "" : qPrintable(started.error()));
        QCOMPARE(game.benchmark()->state(), QcBenchmarkController::State::Running);
        QVERIFY(game.flight()->wanted());
        QCOMPARE(settings.viewDistance(), runView);
        QCOMPARE(settings.cameraModeValue(), QcCameraMode::Behind);

        // Saved during the run: the player's values, not the run's.
        settings.saveSettings();
        const QcGameSettings saved = QcGameSettings::load(QcSettingsController::settingsPath());
        QCOMPARE(saved.viewDistance, playerView);
        QCOMPARE(saved.cameraMode, QcCameraMode::FirstPerson);
    }

    // The player's values are back and the flight is forgotten: the next world flies nothing.
    static void verifyRestored(QcGameController &game)
    {
        QCOMPARE(game.settings()->viewDistance(), playerView);
        QCOMPARE(game.settings()->cameraModeValue(), QcCameraMode::FirstPerson);
        QVERIFY(!game.flight()->wanted());
        QCOMPARE(game.flight()->phase(), QcFlightRun::Phase::Idle);
        QVERIFY(!game.flight()->reachedEnd());
        QVERIFY(!game.startup()->spawnColumn());
    }

    static constexpr int playerView = 9;
    static constexpr int runView = 4;
    QTemporaryDir m_data;
};

QTEST_MAIN(TestBenchmarkCancel)
#include "test_benchmark_cancel.moc"
