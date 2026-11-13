// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/entitymeshes/QcMeshRotation.h"
#include "clientcore/figures/QcAnimator.h"
#include "clientcore/figures/QcArmourLook.h"
#include "clientcore/figures/QcGlidePose.h"
#include "clientcore/figures/QcWingPose.h"

#include <QTest>

#include <algorithm>
#include <array>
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

// The humanoid's body bone (content/qtcraft/models/humanoid.json), which the wings hang from.
QcModelDefinition humanoidBody()
{
    QcModelBone body{.name = u"body"_s, .role = QcBoneRole::Body, .pivot = {0.0, 1.35, 0.0}, .boxes = {}};
    body.boxes.append({{-0.25, 0.7, -0.125}, {0.25, 1.35, 0.125}, u"torso"_s});
    return {.name = u"humanoid"_s, .bones = {body}};
}

// A point `p` of `wing` turned about its hinge by `rotation`, as the mesher turns it.
QcVec3 turned(const QcEntityMesher::Attachment &wing, const QcAnimator::BoneRotation &rotation, const QcVec3 &p)
{
    const double side = wing.wing > 0 ? 1.0 : -1.0;
    const QcEntityMesher::Rotate turn(rotation.pitch, side * rotation.roll, side * rotation.yaw);
    return wing.hinge + turn(p - wing.hinge);
}

// The angle in degrees between the broad face of `wing` turned by `rotation` and the back (whose
// normal is +Z): the angle between the box's +Z normal turned and +Z.
double tiltFromBack(const QcEntityMesher::Attachment &wing, const QcAnimator::BoneRotation &rotation)
{
    const QcVec3 normal = turned(wing, rotation, {0.0, 0.0, 1.0}) - turned(wing, rotation, {});
    return qRadiansToDegrees(std::acos(std::clamp(normal.z, -1.0, 1.0)));
}

// The four corners of the broad face of `wing` on the back's side, turned by `rotation`.
std::array<QcVec3, 4> faceCorners(const QcEntityMesher::Attachment &wing, const QcAnimator::BoneRotation &rotation)
{
    const QcAabb &box = wing.box;
    return {turned(wing, rotation, {box.min.x, box.min.y, box.min.z}), turned(wing, rotation, {box.max.x, box.min.y, box.min.z}),
            turned(wing, rotation, {box.min.x, box.max.y, box.min.z}), turned(wing, rotation, {box.max.x, box.max.y, box.min.z})};
}

// The rotation of the wings of a figure gliding level.
QcAnimator::BoneRotation levelGlide()
{
    QcEntityPose pose;
    pose.onGround = false;
    pose.glide = QcGlidePose::fromMotion({0.0, 0.0, -10.0}, 0.0, QcGlidePose::bodyMiddle);
    return QcWingPose::of(pose);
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

    // Worn wings (decision E-1344): folded back and out at rest, further while crouching, swept
    // out sideways in a glide, folding to their rest in a steep dive (the role model's elytra,
    // spread 70 instead of 90 degrees).
    void wingsFoldAndSpreadLikeTheRoleModel()
    {
        QcEntityPose pose;
        const QcAnimator::BoneRotation rest = QcWingPose::of(pose);
        QVERIFY(near(rest.pitch, -15.0));
        QVERIFY(near(rest.roll, 15.0));
        pose.sneaking = true;
        const QcAnimator::BoneRotation crouch = QcWingPose::of(pose);
        QVERIFY(near(crouch.pitch, -40.0));
        QVERIFY(near(crouch.roll, 45.0));
        QVERIFY(near(QcAnimator::animateBody(pose, 1.0).wings.roll, 45.0));

        // Level flight: fully spread.
        pose.sneaking = false;
        pose.onGround = false;
        pose.glide = QcGlidePose::fromMotion({0.0, 0.0, -10.0}, 0.0, QcGlidePose::bodyMiddle);
        const QcAnimator::BoneRotation spread = QcWingPose::of(pose);
        QVERIFY(near(spread.pitch, -QcWingPose::spreadBack));
        QVERIFY(near(spread.roll, QcWingPose::spreadOut));
        QVERIFY(near(spread.pitch, -20.0));
        QVERIFY(near(spread.roll, 70.0));
        // A shallow glide (10:1, the glide ratio) stays nearly fully spread.
        pose.glide = QcGlidePose::fromMotion({0.0, -1.0, -10.0}, 0.0, QcGlidePose::bodyMiddle);
        QVERIFY(QcWingPose::of(pose).roll > 67.0);
        // Half way into the glide: half way from the rest.
        pose.glide = QcGlidePose::fromMotion({0.0, 0.0, -10.0}, 0.0, QcGlidePose::bodyMiddle);
        pose.glide->amount = 0.5;
        QVERIFY(near(QcWingPose::of(pose).roll, 42.5));

        // A steep dive folds them back to the rest; straight down fully.
        pose.glide = QcGlidePose::fromMotion({0.0, -40.0, -1.0}, 0.0, QcGlidePose::bodyMiddle);
        const QcAnimator::BoneRotation dive = QcWingPose::of(pose);
        QVERIFY(dive.roll < 16.0 && dive.roll >= 15.0);
        QVERIFY(dive.pitch > -16.0 && dive.pitch <= -15.0);

        QCOMPARE(QcWingPose::spreadOf(30.0), 1.0);
        QCOMPARE(QcWingPose::spreadOf(0.0), 1.0);
        QVERIFY(near(QcWingPose::spreadOf(-90.0), 0.0));
        QVERIFY(near(QcWingPose::spreadOf(-30.0), 1.0 - std::pow(0.5, 1.5)));
    }

    // Spread in a glide, the wings lie flat like the role model's (decision E-1344): their broad
    // faces stay within the role model's 20-degree tilt of the back's plane, so up while the body
    // lies along the flight, and reach out sideways far beyond the arms, with their inner lower
    // corners still over the back.
    void glidingWingsLieFlatAndSpreadOut()
    {
        const QcModelDefinition model = humanoidBody();
        const QList<QcEntityMesher::Attachment> wings = QcArmourLook::wings(u"qtcraft:shade_wing"_s, model);
        QCOMPARE(wings.size(), 2);
        QCOMPARE(wings[0].wing, 1);
        QCOMPARE(wings[1].wing, -1);
        // Hinged at the outer top corners, mirrored; 10 x 20 x 2 like the role model's box: wide
        // across the back, long down it, thin away from it.
        QVERIFY(near(wings[0].hinge.x, -wings[1].hinge.x));
        QVERIFY(near(wings[0].hinge.y, 1.35));
        QVERIFY(wings[0].hinge.x > 0.25);
        const QcAabb &box = wings[0].box;
        QVERIFY(near(box.max.x - box.min.x, QcArmourLook::wingWidth));
        QVERIFY(near(box.max.y - box.min.y, QcArmourLook::wingLength));
        QVERIFY(near(box.max.z - box.min.z, QcArmourLook::wingThickness));

        const QcAnimator::BoneRotation spread = levelGlide();
        for (const QcEntityMesher::Attachment &wing : wings) {
            const double tilt = tiltFromBack(wing, spread);
            QVERIFY2(tilt < 25.0, qPrintable(QString::number(tilt)));
            // Every corner of the face stays close to the back (at most the tilt over its width).
            for (const QcVec3 &corner : faceCorners(wing, spread)) {
                QVERIFY(corner.z >= wing.hinge.z - 1e-9);
                QVERIFY(corner.z - wing.hinge.z < QcArmourLook::wingLength * std::sin(qDegreesToRadians(25.0)));
            }
        }

        // In the world, lying along a level flight, the broad faces look up.
        QcEntityPose pose;
        pose.onGround = false;
        pose.glide = QcGlidePose::fromMotion({0.0, 0.0, -10.0}, 0.0, QcGlidePose::bodyMiddle);
        const QcAnimator::BodyPose body = QcAnimator::animateBody(pose, 1.0);
        const QcEntityMesher::Rotate lying(-body.bodyPitch, body.bodyRoll);
        const QcVec3 up = lying(turned(wings[0], spread, {0.0, 0.0, 1.0}) - turned(wings[0], spread, {}));
        QVERIFY2(up.y > std::cos(qDegreesToRadians(25.0)), qPrintable(QString::number(up.y)));

        // Out sideways: the outer tip far beyond the spread arms (their hands near 0.6), mirrored.
        const std::array<QcVec3, 4> right = faceCorners(wings[0], spread);
        const std::array<QcVec3, 4> left = faceCorners(wings[1], spread);
        const auto byX = [](const QcVec3 &a, const QcVec3 &b) { return a.x < b.x; };
        const double tip = std::ranges::max_element(right, byX)->x;
        QVERIFY2(tip > 1.0, qPrintable(QString::number(tip)));
        QVERIFY(near(std::ranges::min_element(left, byX)->x, -tip));
        // The inner lower corner still reaches in over the back (half width 0.25), short of the spine.
        const double inner = std::ranges::min_element(right, byX)->x;
        QVERIFY2(inner < 0.25 && inner > 0.0, qPrintable(QString::number(inner)));
        // Nothing rises above the shoulders into the head.
        for (const QcVec3 &corner : right) {
            QVERIFY(corner.y <= wings[0].hinge.y + 1e-9);
        }
    }

    // At rest the wings hang flat on the back: within the role model's 15-degree tilt, down the
    // back from the shoulders, reaching in past the spine.
    void restingWingsHangFlatOnTheBack()
    {
        const QList<QcEntityMesher::Attachment> wings = QcArmourLook::wings(u"qtcraft:shade_wing"_s, humanoidBody());
        QCOMPARE(wings.size(), 2);
        const QcAnimator::BoneRotation rest = QcWingPose::of(QcEntityPose{});
        QVERIFY(near(tiltFromBack(wings[0], rest), 15.0, 1e-6));
        QVERIFY(near(tiltFromBack(wings[1], rest), 15.0, 1e-6));

        const std::array<QcVec3, 4> corners = faceCorners(wings[0], rest);
        const auto byX = [](const QcVec3 &a, const QcVec3 &b) { return a.x < b.x; };
        const auto byY = [](const QcVec3 &a, const QcVec3 &b) { return a.y < b.y; };
        QVERIFY(std::ranges::min_element(corners, byX)->x < 0.0);
        QVERIFY(std::ranges::max_element(corners, byX)->x < 0.6);
        QVERIFY(std::ranges::min_element(corners, byY)->y < 0.7);
    }
};

QTEST_GUILESS_MAIN(TestGlidePose)
#include "test_glide_pose.moc"
