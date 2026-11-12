// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/camera/QcFlightCamera.h"
#include "clientcore/camera/QcFlightPlayback.h"
#include "common/flight/QcFlightTrackParser.h"
#include "common/physics/QcPhysics.h"

#include <QJsonDocument>
#include <QTest>

#include <cmath>
#include <tuple>

using namespace Qt::StringLiterals;

// The client's playback of camera flights (decisions E-1294, E-1296): bound to ticks, not frames;
// back on the server's seconds when it drifts; held moments; the end; the cameras of the first and
// the third person around the figure.
class TestFlightPlayback : public QObject
{
    Q_OBJECT

private:
    static QcFlightPath path()
    {
        const QByteArray text = R"({"name": "loop", "world": {"version": 1},
            "waypoints": [{"time": 0, "position": [0, 90, 0], "distance": 6, "orbit": [0, 20]},
                          {"time": 3, "position": [30, 95, 0]}, {"time": 6, "position": [30, 90, 30], "orbit": [90, 10]}]})";
        return QcFlightPath(*QcFlightTrackParser::parseFlight(QJsonDocument::fromJson(text).object(), u"test"_s));
    }

    static bool near(const QcVec3 &a, const QcVec3 &b, double tolerance = 1e-9) { return (a - b).length() < tolerance; }

private slots:
    void boundToTicksNotFrames()
    {
        QcFlightPlayback playback;
        QVERIFY(!playback.active());
        QVERIFY(!playback.viewAt(5, 0.0, QcCameraMode::FirstPerson));
        playback.start(path(), 100, std::nullopt);
        QVERIFY(playback.active());
        QCOMPARE(playback.secondsAt(100, 0.0), 0.0);
        QCOMPARE(playback.secondsAt(120, 0.0), 1.0);
        QCOMPARE(playback.secondsAt(120, 0.5), 1.0 + 0.5 * QcPhysics::tickDuration);
        QCOMPARE(playback.progress(130, 0.0), 0.25);
        // Ticks before the start count as the start.
        QCOMPARE(playback.secondsAt(50, 0.0), 0.0);

        // The same tick and fraction give the same view, however many frames came in between.
        const QcFlightPlayback::View once = *playback.viewAt(142, 0.25, QcCameraMode::Behind);
        for (int frame = 0; frame < 50; ++frame) {
            std::ignore = playback.viewAt(130 + frame / 4, (frame % 4) / 4.0, QcCameraMode::Behind);
        }
        const QcFlightPlayback::View again = *playback.viewAt(142, 0.25, QcCameraMode::Behind);
        QCOMPARE(once.camera.position, again.camera.position);
        QCOMPARE(once.camera.yaw, again.camera.yaw);
        QCOMPARE(once.sample.fieldOfView, again.sample.fieldOfView);
        // And the same as any other playback of the track started at another tick.
        QcFlightPlayback other;
        other.start(path(), 7, std::nullopt);
        QCOMPARE(other.viewAt(49, 0.25, QcCameraMode::Behind)->camera.position, once.camera.position);
    }

    void followsTheServersClock()
    {
        QcFlightPlayback playback;
        playback.start(path(), 100, std::nullopt);
        // Within two ticks of the server's seconds it runs on by itself.
        QVERIFY(!playback.resync(1.0 + QcPhysics::tickDuration, 120));
        QCOMPARE(playback.secondsAt(120, 0.0), 1.0);
        // Further off (the client's ticks ran faster or slower), it goes to the server's seconds and
        // runs on from there.
        QVERIFY(playback.resync(1.5, 120));
        QCOMPARE(playback.secondsAt(120, 0.0), 1.5);
        QCOMPARE(playback.secondsAt(140, 0.0), 2.5);
        QVERIFY(playback.resync(0.25, 140));
        QCOMPARE(playback.secondsAt(150, 0.0), 0.75);
        // A held moment and no flight do not move.
        playback.start(path(), 0, 2.0);
        QVERIFY(!playback.resync(4.0, 10));
        QCOMPARE(playback.secondsAt(10, 0.0), 2.0);
        QVERIFY(playback.viewAt(10, 0.0, QcCameraMode::Behind)->held);
        playback.stop();
        QVERIFY(!playback.resync(4.0, 10));
    }

    void endsAndHolds()
    {
        QcFlightPlayback playback;
        playback.start(path(), 0, std::nullopt);
        QVERIFY(!playback.viewAt(119, 0.9, QcCameraMode::FirstPerson)->finished);
        const QcFlightPlayback::View end = *playback.viewAt(500, 0.0, QcCameraMode::FirstPerson);
        QVERIFY(end.finished);
        QCOMPARE(end.sample.eye, (QcVec3{30.0, 90.0, 30.0}));

        playback.start(path(), 0, 2.5);
        QCOMPARE(playback.holdSeconds(), std::optional<double>(2.5));
        QCOMPARE(playback.secondsAt(0, 0.0), 2.5);
        QCOMPARE(playback.secondsAt(9999, 0.7), 2.5);
        QVERIFY(!playback.viewAt(9999, 0.0, QcCameraMode::FirstPerson)->finished);
        // A held moment beyond the end holds at the end.
        playback.start(path(), 0, 60.0);
        QCOMPARE(playback.secondsAt(0, 0.0), 6.0);
        playback.stop();
        QVERIFY(!playback.active());
        QCOMPARE(playback.secondsAt(10, 0.0), 0.0);
    }

    void firstPersonSitsInTheEye()
    {
        const QcFlightPlayback::View view = QcFlightPlayback::view(path(), 1.5, QcCameraMode::FirstPerson);
        QCOMPARE(view.camera.position, view.sample.eye);
        QCOMPARE(view.camera.yaw, static_cast<float>(view.sample.look.yaw));
        QCOMPARE(view.camera.pitch, static_cast<float>(view.sample.look.pitch));
        QVERIFY(std::abs(view.sample.eye.y - view.feet.y - QcPhysics::eyeHeight(false)) < 1e-9);
    }

    void thirdPersonFollowsTheFigure()
    {
        for (const QcCameraMode mode : {QcCameraMode::Behind, QcCameraMode::Front, QcCameraMode::Side}) {
            for (const double t : {0.0, 1.7, 4.2, 6.0}) {
                const QcFlightPlayback::View view = QcFlightPlayback::view(path(), t, mode);
                const QcVec3 toEye = view.sample.eye - view.camera.position;
                // At the waypoints' distance, looking straight at the figure's eye.
                QVERIFY(std::abs(toEye.length() - view.sample.distance) < 1e-9);
                const QcVec3 looking = QcFlightCamera::forward(view.camera.yaw, view.camera.pitch);
                QVERIFY2(near(looking, toEye.normalized(), 1e-5), qPrintable(u"mode %1 at %2 s"_s.arg(QcViewCamera::name(mode)).arg(t)));
            }
        }
        // Behind at the start: the track looks east, the orbit raises the camera by 20 degrees.
        const QcFlightPlayback::View behind = QcFlightPlayback::view(path(), 0.0, QcCameraMode::Behind);
        QVERIFY(behind.camera.position.x < behind.sample.eye.x);
        QVERIFY(behind.camera.position.y > behind.sample.eye.y);
        QVERIFY(std::abs(behind.camera.pitch - (behind.sample.look.pitch - 20.0)) < 1e-4);
        // In front, the camera is ahead of the figure.
        QVERIFY(QcFlightPlayback::view(path(), 0.0, QcCameraMode::Front).camera.position.x > behind.sample.eye.x);
        // The orbit's yaw turns the camera around the figure at the last waypoint: from the side.
        const QcFlightPlayback::View turned = QcFlightPlayback::view(path(), 6.0, QcCameraMode::Behind);
        QVERIFY(std::abs(turned.camera.yaw - static_cast<float>(std::fmod(turned.sample.look.yaw + 90.0, 360.0))) < 1e-3);
    }

    void figureGlidesAlongTheTrack()
    {
        QcEntityPose walking;
        walking.speed = 4.0;
        walking.onGround = true;
        walking.sprinting = true;
        const QcFlightPlayback::View view = QcFlightPlayback::view(path(), 1.0, QcCameraMode::Behind);
        const QcEntityPose flying = QcFlightPlayback::figurePose(walking, view);
        QVERIFY(flying.flying);
        QVERIFY(!flying.onGround);
        QVERIFY(!flying.sprinting);
        QCOMPARE(flying.speed, 0.0);
        QCOMPARE(flying.headPitch, static_cast<float>(view.sample.look.pitch));
        QCOMPARE(flying.headYaw, 0.0f);

        // Decision E-1297: the figure lies along its motion, which climbs east here, with the
        // middle of its body on the track's eye.
        QVERIFY(flying.glide.has_value());
        QVERIFY(std::abs(view.heading - 90.0) < 15.0);
        QVERIFY(flying.glide->pitch > 0.0);
        QVERIFY(std::abs(flying.glide->centre - QcPhysics::eyeHeight(false)) < 1e-9);
        // From east the track turns south, to the right: the figure banks right.
        const QcFlightPlayback::View turning = QcFlightPlayback::view(path(), 3.5, QcCameraMode::Behind);
        QVERIFY(QcFlightPlayback::turnRate(path(), 3.5) > 5.0);
        QVERIFY(turning.glide.roll > 0.0);
        QVERIFY(turning.heading > 90.0 && turning.heading < 180.0);
    }
};

QTEST_GUILESS_MAIN(TestFlightPlayback)
#include "test_flight_playback.moc"
