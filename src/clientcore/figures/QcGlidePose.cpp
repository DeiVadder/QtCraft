// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/figures/QcGlidePose.h"

#include <QtMath>

#include <algorithm>
#include <cmath>

namespace QcGlidePose {

namespace {

// The gravity of a coordinated turn in m/s²: the bank looks right for the speed and turn rate a
// viewer sees, whatever the game's own gravity.
constexpr double turnGravity = 9.81;

double mix(double from, double to, double amount)
{
    return from + (to - from) * amount;
}

QcAnimator::BoneRotation mix(const QcAnimator::BoneRotation &from, const QcAnimator::BoneRotation &to, double amount)
{
    return {mix(from.pitch, to.pitch, amount), mix(from.roll, to.roll, amount), mix(from.yaw, to.yaw, amount)};
}

} // namespace

double heading(const QcVec3 &velocity, double fallback)
{
    if (std::hypot(velocity.x, velocity.z) < stillSpeed) {
        return fallback;
    }
    const double yaw = qRadiansToDegrees(std::atan2(velocity.x, -velocity.z));
    return yaw < 0.0 ? yaw + 360.0 : yaw;
}

QcGlide fromMotion(const QcVec3 &velocity, double turnRate, double centre)
{
    const double horizontal = std::hypot(velocity.x, velocity.z);
    QcGlide glide;
    glide.centre = centre;
    if (std::hypot(horizontal, velocity.y) < stillSpeed) {
        return glide;
    }
    glide.pitch = qRadiansToDegrees(std::atan2(velocity.y, horizontal));
    const double bank = qRadiansToDegrees(std::atan(horizontal * qDegreesToRadians(turnRate) / turnGravity));
    glide.roll = std::clamp(bank, -maxBank, maxBank);
    return glide;
}

double rampIn(double ticks)
{
    return std::clamp(ticks * ticks / 100.0, 0.0, 1.0);
}

QcAnimator::BodyPose posed(QcAnimator::BodyPose pose, const QcGlide &glide)
{
    const double amount = std::clamp(glide.amount, 0.0, 1.0);

    // The whole body: lying along the flight, nose down in a dive, banked into a turn (the role
    // model pitches it by -90 - xRot); a positive bodyRoll lifts the figure's right side.
    pose.bodyPivot = {0.0, bodyMiddle, 0.0};
    pose.bodyPitch = amount * (90.0 - std::clamp(glide.pitch, -90.0, 90.0));
    pose.bodyRoll = -amount * glide.roll;
    pose.bodyLift = amount * (glide.centre - bodyMiddle);
    pose.torsoPitch *= 1.0 - amount;
    pose.bodyBack *= 1.0 - amount;

    // The head raised to look ahead; arms back along the body and legs straight, a little spread.
    using enum QcBoneRole;
    pose.bone(Head) = mix(pose.bone(Head), {headRaise, 0.0, 0.0}, amount);
    pose.bone(RightArm) = mix(pose.bone(RightArm), {0.0, armSpread, 0.0}, amount);
    pose.bone(LeftArm) = mix(pose.bone(LeftArm), {0.0, -armSpread, 0.0}, amount);
    pose.bone(RightLeg) = mix(pose.bone(RightLeg), {0.0, legSpread, 0.0}, amount);
    pose.bone(LeftLeg) = mix(pose.bone(LeftLeg), {0.0, -legSpread, 0.0}, amount);
    return pose;
}

} // namespace QcGlidePose
