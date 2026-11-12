// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/figures/QcAnimator.h"
#include "clientcore/figures/QcGlidePose.h"

#include <QTest>

#include <cmath>

using namespace Qt::StringLiterals;

namespace {

bool near(double a, double b, double tolerance = 1e-9)
{
    return std::abs(a - b) < tolerance;
}

// The figure of a camera flight or of elytra moving with `velocity`, turning by `turnRate`.
QcAnimator::BodyPose gliding(const QcVec3 &velocity, double turnRate = 0.0)
{
    QcEntityPose pose;
    pose.onGround = false;
    pose.flying = true;
    pose.glide = QcGlidePose::fromMotion(velocity, turnRate, 1.62);
    return QcAnimator::animateBody(pose, 1.0);
}

} // namespace

// The glide pose (decision E-1297): the role model's fall flying, the body along the flight, the
// head raised, arms back and legs straight, banked into turns.
class TestGlidePose : public QObject
{
    Q_OBJECT

private slots:
    void levelFlightLiesFlat()
    {
        const QcAnimator::BodyPose body = gliding({0.0, 0.0, -10.0});
        QVERIFY(near(body.bodyPitch, 90.0));
        QVERIFY(near(body.bodyRoll, 0.0));
        QVERIFY(near(body.bodyPivot.y, QcGlidePose::bodyMiddle));
        // The middle of the body on the flight's centre (the camera flight's eye).
        QVERIFY(near(body.bodyLift, 1.62 - QcGlidePose::bodyMiddle));

        using enum QcBoneRole;
        QVERIFY(near(body.bone(Head).pitch, QcGlidePose::headRaise));
        QVERIFY(near(body.bone(Head).yaw, 0.0));
        // Arms along the body, spread outwards (right to the right, left to the left).
        QVERIFY(near(body.bone(RightArm).pitch, 0.0));
        QVERIFY(near(body.bone(LeftArm).pitch, 0.0));
        QVERIFY(near(body.bone(RightArm).roll, QcGlidePose::armSpread));
        QVERIFY(near(body.bone(LeftArm).roll, -QcGlidePose::armSpread));
        // Legs straight and a little apart, less than the arms.
        QVERIFY(near(body.bone(RightLeg).pitch, 0.0));
        QVERIFY(near(body.bone(LeftLeg).pitch, 0.0));
        QVERIFY(near(body.bone(RightLeg).roll, QcGlidePose::legSpread));
        QVERIFY(near(body.bone(LeftLeg).roll, -QcGlidePose::legSpread));
        QVERIFY(QcGlidePose::legSpread > 0.0 && QcGlidePose::legSpread < QcGlidePose::armSpread);
    }

    void diveAndClimbPitchTheBody()
    {
        // 45 degrees down: the nose goes down by as much (the role model: -90 - xRot).
        const QcAnimator::BodyPose dive = gliding({0.0, -10.0, -10.0});
        QVERIFY(near(dive.bodyPitch, 135.0, 1e-6));
        // 30 degrees up: the nose comes up by as much.
        const double climbing = std::tan(qDegreesToRadians(30.0)) * 10.0;
        const QcAnimator::BodyPose climb = gliding({10.0, climbing, 0.0});
        QVERIFY(near(climb.bodyPitch, 60.0, 1e-6));
        // Straight up stands upright, straight down hangs head first.
        QVERIFY(near(gliding({0.0, 5.0, 0.0}).bodyPitch, 0.0, 1e-6));
        QVERIFY(near(gliding({0.0, -5.0, 0.0}).bodyPitch, 180.0, 1e-6));
        // The head stays raised against the body either way.
        QVERIFY(near(dive.bone(QcBoneRole::Head).pitch, QcGlidePose::headRaise));
        QVERIFY(near(climb.bone(QcBoneRole::Head).pitch, QcGlidePose::headRaise));
    }

    void turnsBankTheBody()
    {
        // A coordinated turn at 10 m/s and 30 degrees a second: tan bank = v * omega / g.
        const double expected = qRadiansToDegrees(std::atan(10.0 * qDegreesToRadians(30.0) / 9.81));
        const QcGlide right = QcGlidePose::fromMotion({0.0, 0.0, -10.0}, 30.0, 1.62);
        QVERIFY(near(right.roll, expected, 1e-9));
        // Banking right lowers the right side: a negative roll of the body (QcEntityMesher).
        QVERIFY(near(gliding({0.0, 0.0, -10.0}, 30.0).bodyRoll, -expected, 1e-9));
        QVERIFY(near(gliding({0.0, 0.0, -10.0}, -30.0).bodyRoll, expected, 1e-9));
        // A sharp turn at speed banks at most maxBank.
        QCOMPARE(QcGlidePose::fromMotion({0.0, 0.0, -40.0}, 180.0, 1.62).roll, QcGlidePose::maxBank);
        QCOMPARE(QcGlidePose::fromMotion({0.0, 0.0, -40.0}, -180.0, 1.62).roll, -QcGlidePose::maxBank);
        // Straight on: no bank.
        QCOMPARE(QcGlidePose::fromMotion({0.0, 0.0, -40.0}, 0.0, 1.62).roll, 0.0);
    }

    void headingFollowsTheMotion()
    {
        QVERIFY(near(QcGlidePose::heading({0.0, 0.0, -3.0}, 50.0), 0.0));
        QVERIFY(near(QcGlidePose::heading({3.0, 0.0, 0.0}, 50.0), 90.0));
        QVERIFY(near(QcGlidePose::heading({0.0, 0.0, 3.0}, 50.0), 180.0));
        QVERIFY(near(QcGlidePose::heading({-3.0, 0.0, 0.0}, 50.0), 270.0));
        // Straight down or at rest it keeps the given yaw, and a still glide lies level.
        QVERIFY(near(QcGlidePose::heading({0.0, -9.0, 0.0}, 50.0), 50.0));
        const QcGlide still = QcGlidePose::fromMotion({}, 90.0, 1.62);
        QCOMPARE(still.pitch, 0.0);
        QCOMPARE(still.roll, 0.0);
    }

    void rampsInLikeTheRoleModel()
    {
        QCOMPARE(QcGlidePose::rampIn(0.0), 0.0);
        QVERIFY(near(QcGlidePose::rampIn(5.0), 0.25));
        QCOMPARE(QcGlidePose::rampIn(10.0), 1.0);
        QCOMPARE(QcGlidePose::rampIn(40.0), 1.0);

        // Half way in: the body half pitched, the limbs half way from the falling pose.
        QcEntityPose pose;
        pose.onGround = false;
        const QcAnimator::BodyPose falling = QcAnimator::animateBody(pose, 1.0);
        QcGlide glide = QcGlidePose::fromMotion({0.0, 0.0, -10.0}, 0.0, QcGlidePose::bodyMiddle);
        glide.amount = 0.5;
        pose.glide = glide;
        const QcAnimator::BodyPose half = QcAnimator::animateBody(pose, 1.0);
        QVERIFY(near(half.bodyPitch, 45.0));
        const double rightLeg = falling.bone(QcBoneRole::RightLeg).pitch;
        QVERIFY(near(half.bone(QcBoneRole::RightLeg).pitch, rightLeg / 2.0));
        // Without a glide nothing changes.
        QVERIFY(near(falling.bodyPitch, 0.0));
    }
};

QTEST_GUILESS_MAIN(TestGlidePose)
#include "test_glide_pose.moc"
