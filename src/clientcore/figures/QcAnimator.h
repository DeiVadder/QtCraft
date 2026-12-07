// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/figures/QcEntityPose.h"
#include "clientcore/player/QcHandTimers.h"
#include "common/content/mobs/QcModelDefinition.h"
#include "common/geometry/QcVec3.h"

#include <array>

/*! \brief Turns a pose into bone rotations for skeleton models and into the first-person hand
    motion.

    Pure functions of their inputs, so animations are deterministic and testable. */
namespace QcAnimator {

/*! \brief Rotation of a bone around its pivot in degrees.

    Positive pitch swings a hanging limb forward (towards the facing direction, -Z); positive
    roll lifts it outwards to the entity's right (+X); positive yaw turns it around the vertical
    towards the entity's right (the head looking aside). Applied in this order: pitch, roll, yaw.
    \qcfields */
struct BoneRotation
{
    double pitch = 0.0;
    double roll = 0.0;
    double yaw = 0.0;
};

/*! \brief The rotations of a skeleton model's bones and of its whole body in one frame. */
struct BodyPose
{
    /*! Indexed by QcBoneRole. */
    std::array<BoneRotation, 7> bones;
    /*! Whole-body rotation around \c {bodyPivot} (lying forward when swimming, flinching
        when hurt, falling over when dying) and a vertical offset (sinking when sneaking).
        \qcshared */
    double bodyPitch = 0.0;
    double bodyRoll = 0.0;
    QcVec3 bodyPivot;
    double bodyLift = 0.0;
    /*! Lean of the upper body (decision E-965): the torso and the arms with everything they carry
        turn forward by \c {torsoPitch} degrees around \c {torsoPivot} (the hips), the head moves
        with the neck but keeps its own rotation (level with the view), the legs stay upright.
        \c {bodyBack} moves the whole figure backwards (+Z) in metres, so the legs stand a little
        behind, under the bent body. \qcshared */
    double torsoPitch = 0.0;
    QcVec3 torsoPivot;
    double bodyBack = 0.0;
    /*! The arms aim (a drawn bow): like the head they ride on the leaning torso without turning
        with it, so they keep pointing along the view. */
    bool armsAimed = false;
    /*! Cape (decision E-240) against the back in degrees: its free end lifted backwards (0 hangs
        along the back, 90 points straight back) and swung to the entity's left. animateBody
        leaves them 0; QcCapeSwing gives them from the movement. \qcshared */
    double capeLift = 0.0;
    double capeSway = 0.0;
    /*! Worn wings (decision E-1344) about their hinges on the back: the rotation of the wing on
        the +X side, mirrored for the other (QcWingPose::of; animateBody sets it). */
    BoneRotation wings;

    /*! Returns the rotation of the bone \a role, read-only. */
    const BoneRotation &bone(QcBoneRole role) const { return bones[static_cast<std::size_t>(role)]; }
    /*! Returns the rotation of the bone \a role. */
    BoneRotation &bone(QcBoneRole role) { return bones[static_cast<std::size_t>(role)]; }

    /*! Returns \a point of the bone \a role, already turned by the bone's own rotation around
        its pivot \a bonePivot, carried along by the lean of the upper body (torsoPitch): torso
        and arms turn with it, the head (and aiming arms, armsAimed) only moves with its pivot
        and keeps its rotation; the legs and bones without a role stay where they are. */
    QcVec3 leaned(QcBoneRole role, const QcVec3 &bonePivot, const QcVec3 &point) const;
    /*! Sneaking on the ground (decision E-965): the upper body leans forward by sneakLean around
        the hips, the figure moves back by sneakBack and down by sneakDrop. */
    void sneak();
    /*! On the back around a point just above the feet, the limbs straight, the head on the
        pillow; only the breath (\a idle) moves the arms. */
    void lieOnBack(double idle);
    /*! Driving a boat (decision E-920): the thighs level and forward, the arms reaching to the
        grips of the paddles at the moment \a rowPhase of a stroke (negative: resting paddles). */
    void rowBoat(double rowPhase);
    /*! Aiming a bow (decisions E-425, E-984): both arms point along the view of \a pose, turned
        with the head; the right one holds the bow out in its fist, the left one reaches across
        the chest to the string. */
    void aimBow(const QcEntityPose &pose);
};

/*! \brief Where the first-person arm and held item sit relative to their rest position, in the
    camera's frame (x right, y up, z backwards) in metres, and how far arm and item are turned
    together about the shoulder (degrees; QcHandSwing::Angles).

    \c {swing} (0..1) is how far the held item has turned from its rest placement to its swing
    placement (ItemLook::swing, decision E-831); the base content gives none, so arm and item
    swing as one rigid body (decision E-881). \c {roll} turns an arm holding an item about the
    fist and \c {reach} (0..1, how far into the strike) moves it as a whole towards the middle of
    the screen (QcEntityMesher::heldStrikeShift); \c {punch} (metres) moves the empty arm, and
    only it, forward as a whole: a fist strikes ahead, not just down. \c {aim} (0..1) is how far
    a launcher has come to its drawn placement (QcHoldDisplay::drawn, decision E-984).
    \qcfields */
struct HandPose
{
    QcVec3 offset;
    double pitch = 0.0;
    double yaw = 0.0;
    double roll = 0.0;
    double swing = 0.0;
    double reach = 0.0;
    double punch = 0.0;
    double aim = 0.0;

    /*! Brings the hand to a drawn launcher (decision E-984): \a progress (QcHandTimers::aim) of the
        way towards the middle of the screen, pulled back by \a draw (the draw's power, 0..1),
        trembling from a tenth of the draw on at \a time (seconds), less as the hand comes or
        goes; \a released is the part of the draw that was let go (0..1), by which the hand
        dips on its way back. */
    void holdDrawn(double draw, double progress, double released, double time);
};

/*! The right shoulder of the humanoid figure (its arm's pivot) above its feet; the left one
    mirrored. The rowing arms reach from there to the paddle grips. */
inline constexpr QcVec3 driverShoulder{0.35, 1.3, 0.0};

/*! How far a sneaking figure leans its upper body forward in degrees, moves backwards and sinks
    in metres (decision E-965). \qcshared */
inline constexpr double sneakLean = 28.0;
inline constexpr double sneakBack = 0.15;
inline constexpr double sneakDrop = 0.1;

/*! Share of a mining or attack swing at which the arm is highest and lowest. \qcshared */
inline constexpr double swingTop = 0.2;
inline constexpr double swingBottom = 0.6;

/*! Returns the height of a figure's swinging arm at \a progress (0..1): rises quickly to 1 at
    swingTop, strikes down to -1 at swingBottom, and settles back to 0 at the end. The
    first-person hand swings by QcHandSwing. */
double swingLift(double progress);

/*! Returns the bone rotations of a figure in \a pose; \a time is a free-running clock in seconds
    for idle motion. */
BodyPose animateBody(const QcEntityPose &pose, double time);

/*! Largest leg swing of legSwing() in degrees. */
inline constexpr double maxLegSwing = 32.0;
/*! Speed in m/s from which legSwing() swings the legs by maxLegSwing. */
inline constexpr double fullSwingSpeed = 1.5;
/*! Returns how a creature of static boxes walks (decision E-888): the legs' swing in degrees
    (positive moves the leg forward that QcBoxLegs gives phase 1), after \a walked metres at
    \a speed m/s on legs \a legLength metres long (as drawn). One stride cycle covers 1.8 leg
    lengths, so short legs step quickly; the swing grows with the speed up to maxLegSwing at
    fullSwingSpeed and more (QcBoxLegs::maxSwing narrows it where front and hind feet would
    meet). */
double legSwing(double walked, double speed, double legLength);

/*! Returns the hand of the own player in \a pose: its swingProgress swings it (the mining loop or a
    click's short swing, by \c {timers.mining}), \a timers switch the item, land and use (placing
    or eating: a click's swing too); \a time drives the breathing. */
HandPose animateHand(const QcEntityPose &pose, double time, const QcHandTimers &timers);

} // namespace QcAnimator
