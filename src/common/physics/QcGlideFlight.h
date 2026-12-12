// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcVec3.h"

#include <QtGlobal>

class QcContentRegistry;
struct QcEntityMotion;
struct QcItemStack;
struct QcPlayerInput;

/*! \brief Gliding with wings (decision E-1340), as the role model's fall flying with elytra:
    lift and drag follow from the pitch of the view and the speed, a firework rocket pushes along
    the view. Shared by the server (authoritative) and the client's prediction
    (QcEntityMotion::stepPlayer).

    The equations are the role model's in blocks per tick (LivingEntity.updateFallFlyingMovement,
    FireworkRocketEntity.tick); the functions take and return velocities in m/s and run once per
    tick of QcPhysics::tickDuration. */
namespace QcGlideFlight {

/*! Downward acceleration while gliding in blocks per tick², and with slow falling while sinking
    (the role model's gravity 0.08 and 0.01). \qcshared */
inline constexpr double gravity = 0.08;
inline constexpr double slowGravity = 0.01;
/*! Share of the gravity a level view carries as lift (the role model's 0.75 x cos² pitch). */
inline constexpr double lift = 0.75;
/*! Share of a fall turned into forward speed per tick at a level view (0.1 x cos² pitch). */
inline constexpr double fallToSpeed = 0.1;
/*! Share of the horizontal speed turned into climb per tick at a view straight up, and how much
    more of it goes up than is taken from the speed (0.04 x sin pitch, 3.2). \qcshared */
inline constexpr double climbShare = 0.04;
inline constexpr double climbGain = 3.2;
/*! Share of the gap between the horizontal velocity and the view direction at the same speed
    closed per tick (0.1): the glide turns towards the view. */
inline constexpr double steer = 0.1;
/*! Share of the velocity kept per tick across and up and down (drag 0.99 and 0.98). \qcshared */
inline constexpr double keepAcross = 0.99;
inline constexpr double keepVertical = 0.98;

/*! A rocket's push per tick: it adds this much of the view direction and closes half the gap to
    rocketSpeed along the view, in blocks per tick (the role model's 0.1, 1.5 and 0.5).
    \qcshared */
inline constexpr double rocketPush = 0.1;
inline constexpr double rocketSpeed = 1.5;
inline constexpr double rocketCatchUp = 0.5;
/*! The longest flight duration a rocket may have (the role model's crafting gives 1 to 3). */
inline constexpr int maxRocketFlight = 3;

/*! Horizontal speed lost against a wall that hurts, in blocks per tick, and the health points per
    block per tick beyond it (the role model's kinetic damage 10 x loss - 3). \qcshared */
inline constexpr double harmlessLoss = 0.3;
inline constexpr double damagePerLoss = 10.0;
/*! A glide that sinks slower than this, in m/s (the role model's 0.5 blocks per tick), gathers no
    fall: the fall counts again from one block above the body (QcServerGliding). */
inline constexpr double softSink = 10.0;
/*! The height of a glider's eyes above his feet in metres (decision E-1345): the middle of the
    body lying along the flight (QcGlidePose::bodyMiddle), where the role model's lying box of
    0.6 m has its eyes at 0.4 m. The box keeps QcPhysics::playerHeight. */
inline constexpr double eyeHeight = 0.9;
/*! Ticks of gliding per point of wear of the wings (the role model's 20: one a second). */
inline constexpr int wearTicks = 20;

/*! Returns the look direction of a view of \a yaw and \a pitch in degrees (see QcCamera; pitch
    positive looks up), a unit vector. */
[[nodiscard]] QcVec3 lookOf(float yaw, float pitch);
/*! Returns \a velocity in m/s after one tick of gliding with the view \a yaw and \a pitch:
    gravity, lift, a fall turned into speed, speed turned into climb when looking up, the turn
    towards the view and drag. \a slowFalling (the effect) lowers the gravity while sinking. */
[[nodiscard]] QcVec3 glided(const QcVec3 &velocity, float yaw, float pitch, bool slowFalling);
/*! Returns \a velocity in m/s after one tick of a rocket's push along the view \a yaw and
    \a pitch. */
[[nodiscard]] QcVec3 boosted(const QcVec3 &velocity, float yaw, float pitch);
/*! Returns the ticks a rocket of \a flight (1 to maxRocketFlight) pushes: the role model's
    10 x (flight + 1) plus its mean random part of 5 (decision E-1342). */
[[nodiscard]] int boostTicks(int flight);
/*! Returns the damage of hitting a wall that cut the horizontal speed from \a before to \a after
    in m/s; 0 when it does not hurt. */
[[nodiscard]] double wallDamage(double before, double after);
/*! Returns whether \a motion glides in the tick of \a input: it wears usable wings
    (QcPlayerInput::wings), is in the air, out of liquids, not flying, climbing or levitating, and
    either glided before or asks to start (QcPlayerInput::glide) while falling. */
[[nodiscard]] bool glides(const QcEntityMotion &motion, const QcPlayerInput &input);
/*! Returns whether \a stack in the chest slot lets its wearer glide (as \a content defines it):
    wings (QcItemDefinition::glider) with more than one use left, as the role model's elytra that
    stop at the last point instead of breaking. */
[[nodiscard]] bool usableWings(const QcContentRegistry &content, const QcItemStack &stack);

} // namespace QcGlideFlight
