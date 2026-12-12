// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/registry/QcBaseContent.h"
#include "common/flight/QcFlightPath.h"
#include "common/flight/QcFlightSpline.h"
#include "common/flight/QcFlightTrackParser.h"
#include "common/physics/QcPhysics.h"
#include "common/world/QcGeneratorVersion.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

#include <array>
#include <cmath>

using namespace Qt::StringLiterals;

// Camera flights in common (decisions E-1290, E-1291, E-1293): the spline (keys, continuity, ends,
// time), the track format with its refusals, the path's looks and the chunks loaded ahead, and the
// track of the base content.
class TestFlightTrack : public QObject
{
    Q_OBJECT

private:
    static QJsonObject parsed(const char *text) { return QJsonDocument::fromJson(QByteArray(text)).object(); }

    // A straight track east: 10 m/s for 4 s at height 80, then turning north.
    static QJsonObject eastTrack()
    {
        return parsed(R"({"name": "east", "world": {"seed": 42, "version": 1, "timeOfDay": 0.25, "weather": "rain"},
            "waypoints": [{"time": 0, "position": [0, 80, 0]}, {"time": 4, "position": [40, 80, 0], "fov": 90},
                          {"time": 8, "position": [40, 80, -40], "distance": 8, "orbit": [30, 20]}]})");
    }

    static QcFlightTrack track(const QJsonObject &json)
    {
        const QcResult<QcFlightTrack> result = QcFlightTrackParser::parseFlight(json, u"test"_s);
        if (!result) {
            qWarning() << result.error();
            return {};
        }
        return *result;
    }

    // The error of a track with `waypoints` (a JSON list) and `world` (a JSON object).
    static QString refusal(const QString &waypoints, const QString &world = uR"({"version": 1})"_s)
    {
        const QString text = uR"({"name": "bad", "world": %1, "waypoints": %2})"_s.arg(world, waypoints);
        const QcResult<QcFlightTrack> result = QcFlightTrackParser::parseFlight(QJsonDocument::fromJson(text.toUtf8()).object(), u"test"_s);
        return result ? QString() : result.error();
    }

private slots:
    void splinePassesItsKeysAndHoldsTheEnds()
    {
        const std::array<double, 4> times{0.0, 1.0, 3.0, 4.0};
        const std::array<double, 4> values{0.0, 10.0, -5.0, 2.0};
        for (std::size_t i = 0; i < times.size(); ++i) {
            QCOMPARE(QcFlightSpline::value(times, values, times[i]), values[i]);
        }
        QCOMPARE(QcFlightSpline::value(times, values, -1.0), 0.0);
        QCOMPARE(QcFlightSpline::value(times, values, 9.0), 2.0);
        QCOMPARE(QcFlightSpline::slope(times, values, 9.0), 0.0);
        QCOMPARE(QcFlightSpline::piece(times, 0.5), 0);
        QCOMPARE(QcFlightSpline::piece(times, 3.0), 2);
        QCOMPARE(QcFlightSpline::piece(times, 4.0), 2);
        QCOMPARE(QcFlightSpline::piece(times, -2.0), 0);
    }

    void splineIsSmoothAtItsKeys()
    {
        // Uneven times: the slope must not jump at the inner keys, and the value must not either.
        const std::array<double, 5> times{0.0, 0.5, 2.0, 2.2, 5.0};
        const std::array<double, 5> values{0.0, 3.0, -1.0, 4.0, 4.0};
        constexpr double h = 1e-7;
        for (std::size_t i = 1; i + 1 < times.size(); ++i) {
            const double t = times[i];
            QVERIFY(std::abs(QcFlightSpline::value(times, values, t - h) - QcFlightSpline::value(times, values, t + h)) < 1e-5);
            const double before = QcFlightSpline::slope(times, values, t - h);
            const double after = QcFlightSpline::slope(times, values, t + h);
            QVERIFY2(std::abs(before - after) < 1e-4, qPrintable(u"slope jumps at key %1: %2 / %3"_s.arg(i).arg(before).arg(after)));
            QVERIFY(std::abs(before - QcFlightSpline::keySlope(times, values, static_cast<qsizetype>(i))) < 1e-4);
        }
        // A straight line stays straight, also with uneven times.
        const std::array<double, 3> uneven{0.0, 1.0, 4.0};
        const std::array<double, 3> line{0.0, 2.0, 8.0};
        QVERIFY(std::abs(QcFlightSpline::value(uneven, line, 2.5) - 5.0) < 1e-9);
        QVERIFY(std::abs(QcFlightSpline::slope(uneven, line, 2.5) - 2.0) < 1e-9);
    }

    void yawTurnsTheShortWay()
    {
        const std::array<double, 3> yaws{350.0, 10.0, 200.0};
        const QList<double> unwrapped = QcFlightSpline::unwrapDegrees(yaws);
        QCOMPARE(unwrapped, (QList<double>{350.0, 370.0, 200.0}));
    }

    void trackParsesWithDefaultsAndInheritance()
    {
        const QcFlightTrack flight = track(eastTrack());
        QCOMPARE(flight.name, u"test:east"_s);
        QCOMPARE(flight.world.seed, qint64{42});
        QCOMPARE(flight.world.generatorVersion, 1);
        QCOMPARE(flight.world.generator, u"terrain"_s);
        QCOMPARE(flight.world.weather, QcWeatherKind::Rain);
        QCOMPARE(flight.world.dimension, u"qtcraft:overworld"_s);
        QCOMPARE(flight.waypoints.size(), 3);
        QCOMPARE(flight.duration(), 8.0);
        QCOMPARE(flight.waypoints[0].fieldOfView, 70.0);
        // A waypoint takes what it leaves out from the one before.
        QCOMPARE(flight.waypoints[2].fieldOfView, 90.0);
        QCOMPARE(flight.waypoints[2].distance, 8.0);
        QCOMPARE(flight.waypoints[2].orbit.yaw, 30.0);
    }

    void speedGivesTheTime()
    {
        const QcFlightTrack flight = track(parsed(R"({"name": "s", "world": {"version": 2},
            "waypoints": [{"position": [0, 70, 0]}, {"speed": 5, "position": [30, 70, 40]}]})"));
        QCOMPARE(flight.waypoints.size(), 2);
        QCOMPARE(flight.waypoints[1].time, 10.0);
        QCOMPARE(flight.world.generatorVersion, 2);
    }

    void refusesBrokenTracks_data()
    {
        QTest::addColumn<QString>("waypoints");
        QTest::addColumn<QString>("world");
        QTest::addColumn<QString>("problem");
        // A world that is fine, so the waypoints are what fails.
        const QString v1 = uR"({"version": 1})"_s;
        const QString two = uR"([{"time": 0, "position": [0, 70, 0]}, {"time": 2, "position": [9, 70, 0]}])"_s;
        QTest::newRow("one waypoint") << uR"([{"time": 0, "position": [0, 70, 0]}])"_s << v1 << u"2 to"_s;
        QTest::newRow("no list") << u"7"_s << v1 << u"2 to"_s;
        QTest::newRow("time backwards") << uR"([{"time": 0, "position": [0, 70, 0]}, {"time": 0, "position": [1, 70, 0]}])"_s << v1 << u"later"_s;
        QTest::newRow("late start") << uR"([{"time": 1, "position": [0, 70, 0]}, {"time": 2, "position": [1, 70, 0]}])"_s << v1 << u"time"_s;
        QTest::newRow("no time") << uR"([{"time": 0, "position": [0, 70, 0]}, {"position": [1, 70, 0]}])"_s << v1 << u"'time' or 'speed'"_s;
        QTest::newRow("short position") << uR"([{"time": 0, "position": [0, 70]}, {"time": 1, "position": [1, 70, 0]}])"_s << v1 << u"3 numbers"_s;
        QTest::newRow("no position") << uR"([{"time": 0}, {"time": 1, "position": [1, 70, 0]}])"_s << v1 << u"position"_s;
        QTest::newRow("look and point") << uR"([{"time": 0, "position": [0, 70, 0], "look": [0, 0], "lookAt": [5, 5, 5]}, {"time": 1, "position": [1, 70, 0]}])"_s
                                        << v1 << u"not both"_s;
        QTest::newRow("steep look") << uR"([{"time": 0, "position": [0, 70, 0], "look": [0, 95]}, {"time": 1, "position": [1, 70, 0]}])"_s << v1 << u"pitch"_s;
        QTest::newRow("wide view") << uR"([{"time": 0, "position": [0, 70, 0], "fov": 170}, {"time": 1, "position": [1, 70, 0]}])"_s << v1 << u"fov"_s;
        QTest::newRow("open version") << two << uR"({"version": %1})"_s.arg(QcGeneratorVersion::lastFrozen + 1) << u"version"_s;
        QTest::newRow("no version") << two << uR"({"seed": 3})"_s << u"'version'"_s;
        // The versions count per dimension: each series has its own newest frozen version.
        QTest::newRow("nether version") << two << uR"({"version": %1, "dimension": "nether"})"_s.arg(QcGeneratorVersion::nether.lastFrozen + 1)
                                        << u"version"_s;
        QTest::newRow("end version") << two << uR"({"version": %1, "dimension": "end"})"_s.arg(QcGeneratorVersion::end.lastFrozen + 1)
                                     << u"version"_s;
        QTest::newRow("weather") << two << uR"({"version": 1, "weather": "snow"})"_s << u"weather"_s;
        // No more than a player can set without the extreme view distance (decision E-1320).
        QTest::newRow("view distance") << two << uR"({"version": 1, "viewDistance": 33})"_s << u"viewDistance"_s;
        QTest::newRow("broken seed") << two << uR"({"version": 1, "seed": 1.5})"_s << u"seed"_s;
        QTest::newRow("nan fov") << uR"([{"time": 0, "position": [0, 70, 0], "fov": "nan"}, {"time": 1, "position": [1, 70, 0]}])"_s
                                 << v1 << u"fov"_s;
        QTest::newRow("nan time") << uR"([{"time": 0, "position": [0, 70, 0]}, {"time": "nan", "position": [1, 70, 0]}])"_s
                                  << v1 << u"time"_s;
        QTest::newRow("fast") << uR"([{"time": 0, "position": [0, 70, 0]}, {"speed": 150, "position": [900, 70, 0]}])"_s
                              << v1 << u"speed"_s;
        QTest::newRow("speed first") << uR"([{"speed": 5, "position": [0, 70, 0]}, {"time": 1, "position": [1, 70, 0]}])"_s
                                     << v1 << u"speed"_s;
        QTest::newRow("no world") << two << u"5"_s << u"world"_s;
    }

    void refusesBrokenTracks()
    {
        QFETCH(QString, waypoints);
        QFETCH(QString, world);
        QFETCH(QString, problem);
        const QString error = refusal(waypoints, world);
        QVERIFY2(error.contains(problem), qPrintable(u"expected '%1' in '%2'"_s.arg(problem, error)));
        QVERIFY(error.contains(u"flight"_s));
    }

    void dimensionsHaveTheirSeries()
    {
        const QString json = uR"({"name": "n", "world": {"version": %1, "dimension": "nether", "viewDistance": 32},
            "waypoints": [{"time": 0, "position": [0, 70, 0]}, {"time": 1, "position": [1, 70, 0]}]})"_s;
        const QcFlightTrack nether = track(parsed(json.arg(QcGeneratorVersion::nether.lastFrozen).toUtf8().constData()));
        QCOMPARE(nether.world.dimension, u"qtcraft:nether"_s);
        QCOMPARE(nether.world.generatorVersion, QcGeneratorVersion::nether.lastFrozen);
        QCOMPARE(nether.world.viewDistance, 32);
    }

    void singleKeyAndOvershoot()
    {
        // A single key holds its value and has no slope.
        const std::array<double, 1> time{2.0};
        const std::array<double, 1> value{7.0};
        QCOMPARE(QcFlightSpline::keySlope(time, value, 0), 0.0);
        QCOMPARE(QcFlightSpline::value(time, value, 5.0), 7.0);
        QCOMPARE(QcFlightSpline::slope(time, value, 5.0), 0.0);
        // The spline overshoots between sharp keys; the sample stays within the ranges a track sets.
        const QcFlightPath path(track(parsed(R"({"name": "z", "world": {"version": 1},
            "waypoints": [{"time": 0, "position": [0, 70, 0], "fov": 30, "distance": 0.5}, {"time": 1, "position": [1, 70, 0], "fov": 110, "distance": 64},
                          {"time": 1.2, "position": [2, 70, 0], "fov": 30, "distance": 0.5}, {"time": 5, "position": [3, 70, 0]}]})")));
        for (int step = 0; step <= 500; ++step) {
            const QcFlightSample sample = path.at(static_cast<double>(step) * 0.01);
            QVERIFY(sample.fieldOfView >= QcFlightTrackParser::minFieldOfView && sample.fieldOfView <= QcFlightTrackParser::maxFieldOfView);
            QVERIFY(sample.distance >= QcFlightTrackParser::minDistance && sample.distance <= QcFlightTrackParser::maxDistance);
        }
    }

    void pathLooksAlongTheTrackOrAtItsPoint()
    {
        const QcFlightPath path(track(eastTrack()));
        QCOMPARE(path.duration(), 8.0);
        // East at the start: yaw 90, level.
        const QcFlightSample start = path.at(0.0);
        QVERIFY(std::abs(start.look.yaw - 90.0) < 1e-6);
        QVERIFY(std::abs(start.look.pitch) < 1e-6);
        // North at the end: yaw 0 (from 90 the short way back).
        const QcFlightSample end = path.at(8.0);
        QVERIFY(std::abs(end.look.yaw) < 1e-6 || std::abs(end.look.yaw - 360.0) < 1e-6);
        QCOMPARE(end.eye, (QcVec3{40.0, 80.0, -40.0}));
        // Outside the track the ends hold.
        QCOMPARE(path.at(99.0).eye, end.eye);
        QCOMPARE(path.at(-3.0).eye, start.eye);
        // The field of view, distance and orbit follow their keys.
        QCOMPARE(path.at(4.0).fieldOfView, 90.0);
        QCOMPARE(path.at(8.0).distance, 8.0);
        QCOMPARE(path.at(8.0).orbit.pitch, 20.0);

        const QcFlightTrack pointed = track(parsed(R"({"name": "p", "world": {"version": 1},
            "waypoints": [{"time": 0, "position": [0, 70, 0], "lookAt": [0, 60, 10]}, {"time": 2, "position": [0, 70, 1], "look": [270, -10]}]})"));
        const QcFlightPath at(pointed);
        QVERIFY(std::abs(at.at(0.0).look.yaw - 180.0) < 1e-6);
        QVERIFY(std::abs(at.at(0.0).look.pitch + 45.0) < 1e-6);
        QVERIFY(std::abs(at.at(2.0).look.yaw - 270.0) < 1e-6);
    }

    void sameMomentSameSample()
    {
        const QcFlightPath first(track(eastTrack()));
        const QcFlightPath second(track(eastTrack()));
        for (const double t : {0.0, 0.35, 1.0, 3.999, 4.0, 6.25, 8.0}) {
            const QcFlightSample a = first.at(t);
            const QcFlightSample b = second.at(t);
            QCOMPARE(a.eye, b.eye);
            QCOMPARE(a.look.yaw, b.look.yaw);
            QCOMPARE(a.velocity, b.velocity);
        }
        // The speed along the straight first part: about 10 m/s east.
        QVERIFY(first.at(2.0).velocity.x > 5.0);
    }

    void chunksAroundAPointRingByRing()
    {
        const QcFlightPath path(track(eastTrack()));
        QCOMPARE(path.preloadSeconds(), 6.0);
        const QcChunkPos centre = QcPhysics::chunkContaining(path.at(4.0).eye);
        QCOMPARE(path.chunksAround(4.0, 0), QList<QcChunkPos>{centre});
        // The square of the radius, each chunk once, the centre first and the rings outwards.
        const QList<QcChunkPos> around = path.chunksAround(4.0, 3);
        QCOMPARE(around.size(), 7 * 7);
        QCOMPARE(QSet<QcChunkPos>(around.begin(), around.end()).size(), around.size());
        QCOMPARE(around.first(), centre);
        int ring = 0;
        for (const QcChunkPos &chunk : around) {
            const int distance = std::max(std::abs(chunk.x - centre.x), std::abs(chunk.z - centre.z));
            QVERIFY(distance >= ring && distance <= 3);
            ring = distance;
        }
        QCOMPARE(QcPhysics::chunkContaining({-0.5, 0.0, 16.0}), (QcChunkPos{-1, 1}));
    }

    void baseContentHasTheOverworldTour()
    {
        const QcResult<QcBaseContent::Loaded> loaded = QcBaseContent::load();
        QVERIFY2(loaded.has_value(), qPrintable(loaded ? QString() : loaded.error()));
        const QcFlightTrack *tour = loaded->registry->flight(u"qtcraft:overworld_tour"_s);
        QVERIFY(tour != nullptr);
        QVERIFY(tour->world.generatorVersion <= QcGeneratorVersion::lastFrozen);
        QVERIFY(tour->duration() >= 30.0);
        for (const QString &warning : loaded->warnings) {
            QVERIFY2(!warning.contains(u"flight"_s), qPrintable(warning));
        }
    }
};

QTEST_GUILESS_MAIN(TestFlightTrack)
#include "test_flight_track.moc"
