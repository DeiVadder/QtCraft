// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/figures/QcAnimator.h"

struct QcEntityPose;

/*! \brief How worn wings hang and spread (decision E-1344), after the role model's elytra
    (ElytraModel.setupAnim): folded along the back with their lower ends a little back and out,
    further back and out while crouching, and spread out sideways in the plane of the back while
    gliding, folding back towards the rest in a steep dive.

    The angles are those of the wing on the figure's +X side about its hinge at the outer top corner
    of the back (QcAnimator::BoneRotation, applied pitch first, then roll, as the role model's
    ZYX order). Pitch turns about the shoulder line (X): negative pitch tilts the lower end away
    from the back, so the broad face leaves the back's plane by exactly that angle. Roll turns about
    the back's normal (Z), within the plane of the back like opening scissors: positive roll swings
    the lower end out to +X. The mesher mirrors roll and yaw for the other wing. Pure, so the angles
    are testable. */
namespace QcWingPose {

/*! The wings at rest, in degrees (the role model's 15 degrees back and out). \qcshared */
inline constexpr double restBack = 15.0;
inline constexpr double restOut = 15.0;
/*! The wings of a crouching figure (40 degrees back, 45 out). \qcshared */
inline constexpr double crouchBack = 40.0;
inline constexpr double crouchOut = 45.0;
/*! The wings spread in a glide: tilted 20 degrees from the back as in the role model and swung
    70 degrees out instead of its 90. They lie flat in the plane of the lying back and reach out
    sideways far beyond the arms like an aeroplane's; 20 degrees short of straight out their inner
    lower corners still reach in over the back (at 90 they start beside the shoulders and leave
    the back bare). \qcshared */
inline constexpr double spreadBack = 20.0;
inline constexpr double spreadOut = 70.0;

/*! Returns how far the wings of a glide whose flight has \a pitch degrees (positive climbs) are
    spread, 0..1: fully while level or climbing, folding as the flight steepens into a dive (the
    role model's 1 - (-y)^1.5 of the normalised velocity: QcGlide::pitch is the elevation of the
    velocity, QcGlidePose::fromMotion, so sin pitch is that y). */
[[nodiscard]] double spreadOf(double pitch);
/*! Returns the rotation of the +X wing of a figure in \a pose: spread by its glide (by the glide's
    amount and spreadOf()), else folded at rest or crouching. */
[[nodiscard]] QcAnimator::BoneRotation of(const QcEntityPose &pose);

} // namespace QcWingPose
