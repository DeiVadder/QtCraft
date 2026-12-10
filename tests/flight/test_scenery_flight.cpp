// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/hooks/QcFlightRun.h"
#include "app/session/QcSceneryFlight.h"
#include "clientcore/settings/QcGameSettings.h"
#include "common/content/registry/QcBaseContent.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/flight/QcFlightTrackParser.h"

#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

Q_DECLARE_METATYPE(QcSceneryFlight::Conditions)
Q_DECLARE_METATYPE(QcSceneryFlight::State)

// The scenery flights (decisions E-1666 to E-1669): the track format's "scenery" and "current"
// world, which track the menu and the credits take, when the menu's flight runs or pauses, its
// setting, and how the run plays the scenery: from behind, on wings, round after round.
class TestSceneryFlight : public QObject
{
    Q_OBJECT

private:
    // The track or the error of `world` and `scenery` (JSON texts) with two waypoints.
    static QcResult<QcFlightTrack> parsed(const QString &world, const QString &scenery)
    {
        const QString text = uR"({"name": "scene", "world": %1, %2 "waypoints": [{"time": 0, "position": [0, 80, -60]},
                               {"time": 10, "position": [60, 80, 0]}]})"_s.arg(world, scenery);
        return QcFlightTrackParser::parseFlight(QJsonDocument::fromJson(text.toUtf8()).object(), u"test"_s);
    }

    // The error of a track that must be refused; empty when it is not.
    static QString refusal(const QString &world, const QString &scenery)
    {
        const QcResult<QcFlightTrack> track = parsed(world, scenery);
        return track ? QString() : track.error();
    }

    static QcFlightTrack named(const QString &name, QList<QcFlightScenery> scenery)
    {
        QcFlightTrack track;
        track.name = name;
        track.scenery = std::move(scenery);
        return track;
    }

    // A track of ten seconds in the world the player is in.
    static QcFlightTrack tenSeconds()
    {
        const QcResult<QcFlightTrack> track = parsed(uR"({"current": true, "dimension": "qtcraft:end"})"_s, uR"("scenery": ["credits"],)"_s);
        return track ? *track : QcFlightTrack{};
    }

private slots:
    void aCurrentWorldNamesNothingToMake()
    {
        const QcResult<QcFlightTrack> track = parsed(uR"({"current": true, "dimension": "qtcraft:end"})"_s, uR"("scenery": ["credits"],)"_s);
        QVERIFY2(track.has_value(), qPrintable(track ? QString() : track.error()));
        QVERIFY(track->world.current);
        QCOMPARE(track->world.dimension, u"qtcraft:end"_s);
        QCOMPARE(track->scenery, QList<QcFlightScenery>{QcFlightScenery::Credits});

        const QcResult<QcFlightTrack> versioned = parsed(uR"({"current": true, "version": 1})"_s, {});
        QVERIFY(!versioned);
        QVERIFY2(versioned.error().contains(u"'current'"_s), qPrintable(versioned.error()));
        // A world of its own still needs its frozen version.
        QVERIFY(!parsed(uR"({"seed": 3})"_s, {}));
    }

    void theSceneryFitsTheWorld()
    {
        QVERIFY(parsed(uR"({"version": 1})"_s, uR"("scenery": ["menu"],)"_s));
        const QStringList refused{refusal(uR"({"version": 1})"_s, uR"("scenery": ["credits"],)"_s),
                                  refusal(uR"({"current": true})"_s, uR"("scenery": ["menu"],)"_s),
                                  refusal(uR"({"version": 1})"_s, uR"("scenery": ["intro"],)"_s),
                                  refusal(uR"({"version": 1})"_s, uR"("scenery": "menu",)"_s)};
        for (const QString &error : refused) {
            QVERIFY2(error.contains(u"'scenery'"_s), qPrintable(error));
        }
        const QcResult<QcFlightTrack> plain = parsed(uR"({"version": 1})"_s, {});
        QVERIFY(plain);
        QVERIFY(plain->scenery.isEmpty());
    }

    void theLastTrackOfASceneryIsTaken()
    {
        const QList<QcFlightTrack> flights{named(u"base:tour"_s, {QcFlightScenery::Menu}), named(u"base:race"_s, {}),
                                           named(u"mod:tour"_s, {QcFlightScenery::Menu}), named(u"base:end"_s, {QcFlightScenery::Credits})};
        QCOMPARE(qcSceneryTrack(flights, QcFlightScenery::Menu)->name, u"mod:tour"_s);
        QCOMPARE(qcSceneryTrack(flights, QcFlightScenery::Credits)->name, u"base:end"_s);
        QCOMPARE(qcSceneryTrack(flights.mid(0, 2), QcFlightScenery::Credits), nullptr);
    }

    // A mod's track the game cannot fly is passed over (decision E-1666).
    void aTrackTheGameCannotFlyIsPassedOver()
    {
        const QcResult<QcBaseContent::Loaded> loaded = QcBaseContent::load();
        QVERIFY2(loaded.has_value(), qPrintable(loaded ? QString() : loaded.error()));
        const QcContentRegistry &content = *loaded->registry;
        const QcFlightTrack *menu = QcSceneryFlight::trackFor(content, QcFlightScenery::Menu);
        QVERIFY(menu);
        QVERIFY(QcSceneryFlight::usable(*menu, content));

        QcFlightTrack prepared = *menu;
        prepared.world.prepared = u"nowhere"_s;
        QVERIFY(!QcSceneryFlight::usable(prepared, content));
        prepared.world.prepared = u"horde"_s;
        QVERIFY(QcSceneryFlight::usable(prepared, content));
        QcFlightTrack generated = *menu;
        generated.world.generator = u"nowhere"_s;
        QVERIFY(!QcSceneryFlight::usable(generated, content));
        QcFlightTrack current = *QcSceneryFlight::trackFor(content, QcFlightScenery::Credits);
        QVERIFY(QcSceneryFlight::usable(current, content));
        current.world.dimension = u"mod:nowhere"_s;
        QVERIFY(!QcSceneryFlight::usable(current, content));

        // The base game's track stands in for the mod's that cannot be flown.
        prepared.world.prepared = u"nowhere"_s;
        prepared.name = u"mod:tour"_s;
        const QList<QcFlightTrack> flights{*menu, prepared};
        const QcFlightTrack *shown = qcSceneryTrack(flights, QcFlightScenery::Menu, [&content](const QcFlightTrack &track) {
            return QcSceneryFlight::usable(track, content);
        });
        QVERIFY(shown);
        QCOMPARE(shown->name, menu->name);
    }

    // Only a run of the game shows the menu's flight; QTCRAFT_MENU_FLIGHT overrides that.
    void theMenuFlightIsForRunsOfTheGame()
    {
        qunsetenv("QTCRAFT_MENU_FLIGHT");
        QVERIFY(QcSceneryFlight::allowedInRun(false));
        QVERIFY(!QcSceneryFlight::allowedInRun(true));
        qputenv("QTCRAFT_MENU_FLIGHT", "1");
        QVERIFY(QcSceneryFlight::allowedInRun(true));
        QVERIFY(QcSceneryFlight::allowedInRun(false));
        qputenv("QTCRAFT_MENU_FLIGHT", "0");
        QVERIFY(!QcSceneryFlight::allowedInRun(false));
        qunsetenv("QTCRAFT_MENU_FLIGHT");
    }

    void theBaseContentHasAMenuAndACreditsTrack()
    {
        const QcResult<QcBaseContent::Loaded> loaded = QcBaseContent::load();
        QVERIFY2(loaded.has_value(), qPrintable(loaded ? QString() : loaded.error()));
        const QList<QcFlightTrack> &flights = loaded->registry->flights();
        const QcFlightTrack *menu = qcSceneryTrack(flights, QcFlightScenery::Menu);
        QVERIFY(menu != nullptr);
        QCOMPARE(menu->name, u"qtcraft:overworld_tour"_s);
        QVERIFY(!menu->world.current);
        const QcFlightTrack *credits = qcSceneryTrack(flights, QcFlightScenery::Credits);
        QVERIFY(credits != nullptr);
        QVERIFY(credits->world.current);
        QCOMPARE(credits->world.dimension, u"qtcraft:end"_s);
        // As long as the credits rise (CreditsScreen.riseMs).
        QCOMPARE(credits->duration(), 40.0);
    }

    void theMenuFlightRunsOnlyInTheMenuOfAGameRun_data()
    {
        QTest::addColumn<QcSceneryFlight::Conditions>("conditions");
        QTest::addColumn<QcSceneryFlight::State>("expected");
        using State = QcSceneryFlight::State;
        const QcSceneryFlight::Conditions all{.allowed = true, .enabled = true, .inMenu = true, .hasTrack = true, .windowVisible = true};
        QTest::newRow("menu") << all << State::Running;
        QcSceneryFlight::Conditions changed = all;
        changed.windowVisible = false;
        QTest::newRow("window hidden") << changed << State::Paused;
        changed = all;
        changed.enabled = false;
        QTest::newRow("setting off") << changed << State::Off;
        changed = all;
        changed.allowed = false;
        QTest::newRow("scripted run") << changed << State::Off;
        changed = all;
        changed.inMenu = false;
        QTest::newRow("in a world") << changed << State::Off;
        changed.windowVisible = false;
        QTest::newRow("in a world, hidden") << changed << State::Off;
        changed = all;
        changed.hasTrack = false;
        QTest::newRow("no track") << changed << State::Off;
    }

    void theMenuFlightRunsOnlyInTheMenuOfAGameRun()
    {
        QFETCH(QcSceneryFlight::Conditions, conditions);
        QFETCH(QcSceneryFlight::State, expected);
        QCOMPARE(QcSceneryFlight::stateFor(conditions), expected);
    }

    void theSettingIsOnByDefaultAndStored()
    {
        QCOMPARE(QcGameSettings{}.menuFlight, true);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"settings.ini"_s);
        QCOMPARE(QcGameSettings::load(path).menuFlight, true);
        QcGameSettings settings;
        settings.menuFlight = false;
        QVERIFY(settings.save(path));
        QCOMPARE(QcGameSettings::load(path).menuFlight, false);
    }

    void theMenuSceneryIsSeenFromBehindOnWings()
    {
        QcFlightRun run;
        QCOMPARE(run.camera(QcCameraMode::FirstPerson), QcCameraMode::FirstPerson);
        const QcFlightTrack track = tenSeconds();
        run.configureScenery(track);
        QVERIFY(run.scenery());
        QCOMPARE(run.camera(QcCameraMode::FirstPerson), QcCameraMode::Behind);
        // The benchmark's or --flight's configuration ends the scenery.
        run.configure(track, std::nullopt);
        QVERIFY(!run.scenery());
        QCOMPARE(run.camera(QcCameraMode::Front), QcCameraMode::Front);
    }

    void theCreditsFlyRoundByTheSessionTicks()
    {
        QcFlightRun run;
        QList<bool> shown;
        run.setShowingChanged([&shown](bool showing) { shown.append(showing); });
        const QcFlightTrack track = tenSeconds();
        QVERIFY(!track.waypoints.isEmpty());
        constexpr quint64 start = 500;
        run.startCredits(track, start);
        QVERIFY(run.creditsShown());
        QCOMPARE(shown, QList<bool>{true});
        QCOMPARE(run.camera(QcCameraMode::FirstPerson), QcCameraMode::Behind);

        // The server's flight does not matter: none flies.
        const QcMsg::FlightStatus none;
        std::optional<QcFlightPlayback::View> view = run.frame(none, start + 60, 0.5, QcCameraMode::FirstPerson);
        QVERIFY(view.has_value());
        QVERIFY(view->wings);
        QCOMPARE(view->sample.seconds, 3.025);
        // At its end it starts again from its beginning.
        view = run.frame(none, start + 200, 0.0, QcCameraMode::FirstPerson);
        QVERIFY(view.has_value());
        QCOMPARE(view->sample.seconds, 0.0);
        view = run.frame(none, start + 220, 0.0, QcCameraMode::FirstPerson);
        QVERIFY(view.has_value());
        QCOMPARE(view->sample.seconds, 1.0);
        QVERIFY(!view->finished);

        run.stopCredits();
        QVERIFY(!run.creditsShown());
        QCOMPARE(shown, (QList<bool>{true, false}));
        QVERIFY(!run.frame(none, start + 240, 0.0, QcCameraMode::FirstPerson));
        // Stopped twice: told once.
        run.stopCredits();
        QCOMPARE(shown.size(), 2);
    }
};

QTEST_GUILESS_MAIN(TestSceneryFlight)
#include "test_scenery_flight.moc"
