// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/figures/QcAnimator.h"
#include "clientcore/figures/QcEntityPose.h"
#include "common/geometry/QcVec3.h"

/*! \brief The glide pose of a humanoid figure (decision E-1297): lying along its flight like the
    role model's fall flying with elytra, the head raised to look ahead, the arms back along the
    body and a little spread, the legs straight and a little apart, banked into turns.

    Pure, so the angles are testable on their own. A camera flight drives it from its track
    (QcFlightPlayback); elytra (stage 93.2) drive it from the player's motion and rampIn(). */
namespace QcGlidePose {

/*! How far the head is raised against the lying body in degrees (the role model's head
    \c {xRot} of -45 degrees while fall flying). */
inline constexpr double headRaise = 45.0;
/*! How far the arms are spread from the body in degrees (the role model's arm bob reaches about
    6 degrees; wider, so the spread reads from behind). */
inline constexpr double armSpread = 8.0;
/*! How far the legs are spread from each other's line in degrees (nearly closed in the role
    model; a little apart, so the legs read as two from behind). */
inline constexpr double legSpread = 4.0;
/*! The steepest bank into a turn in degrees. */
inline constexpr double maxBank = 30.0;
/*! The height above the feet of the point the body turns about: the middle of a 1.8 m figure. */
inline constexpr double bodyMiddle = 0.9;
/*! Below this speed in m/s a flight has no direction of its own: level, without a heading of the
    motion. */
inline constexpr double stillSpeed = 0.05;

/*! Returns the yaw in degrees (0 north along -z, 90 east) a figure moving with \a velocity faces
    along its motion; \a fallback while it moves (nearly) straight up or down or not at all. */
double heading(const QcVec3 &velocity, double fallback);

/*! Returns the glide of a figure moving with \a velocity in m/s while its heading turns by
    \a turnRate degrees a second (positive to the right), the middle of its body \a centre metres
    above its feet: the pitch of the motion and the bank of a coordinated turn
    (tan bank = speed x turn rate / g), at most maxBank. */
QcGlide fromMotion(const QcVec3 &velocity, double turnRate, double centre);

/*! Returns how far a glide has come in after \a ticks of gliding, 0..1 (the role model's
    \c {clamp(t * t / 100, 0, 1)}: fully in after 10 ticks). */
double rampIn(double ticks);

/*! Returns \a pose turned into \a glide by its \c {amount}: the body pitched forward by
    90 degrees minus the glide's pitch about bodyMiddle and banked by its roll, lifted so that
    its middle lies \c {centre} metres above the feet, the head raised by headRaise against the
    body, the arms and legs straight along the body and spread by armSpread and legSpread. */
QcAnimator::BodyPose posed(QcAnimator::BodyPose pose, const QcGlide &glide);

} // namespace QcGlidePose
