// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/gameplay/QcGameMode.h"
#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcVec3.h"

#include <QtGlobal>

#include <optional>

class QcBlockAccess;
struct QcPlayerInput;

namespace QcPhysics {
struct BodySize;
struct MoveResult;
struct Steering;
} // namespace QcPhysics

/*! \brief Kinematic state of an entity.

    Position is the centre of the bottom face (feet). The steps are the shared physics of server
    and client (QcPhysics.cpp). */
struct QcEntityMotion
{
    /*! The feet: the centre of the bottom face. */
    QcVec3 position;
    /*! Velocity in m/s. */
    QcVec3 velocity;
    /*! Standing on the ground after the last step. */
    bool onGround = false;
    /*! In a liquid, as the caller judged it before step(); stepPlayer() sets it itself from the
        cell 0.4 m above the feet. For a boat: it floats (QcBoatState). */
    bool inWater = false;
    /*! Inside a climbable block (ladder) during the last step. */
    bool climbing = false;
    /*! Inside a block that slows bodies (cobweb) during the last step; breaks a fall like a
        ladder. */
    bool slowed = false;
    /*! The cell of the block the body slid down the side of (honey) during the last step
        (QcWallSlide, decision E-1301), none when it did not slide; a slide breaks a fall like a
        ladder. */
    std::optional<QcBlockPos> slideWall;
    /*! Flying in creative mode (decision E-284): no gravity, up and down with jump and sneak;
        ends on landing. Only players fly this way; a spectator always flies (decision E-730). */
    bool flying = false;
    /*! Gliding with wings (decision E-1340, QcGlideFlight): the view steers, lift and drag follow
        from its pitch and the speed; ends on landing, in a liquid, while flying or levitating or
        without usable wings. A ladder keeps none from starting but does not end a glide, as in
        the role model. Only players glide. */
    bool gliding = false;
    /*! Ticks a firework rocket still pushes the glide (QcGlideFlight::boosted, decision E-1342);
        0 for none. */
    quint8 boostTicks = 0;

    /*! Advances any entity by one tick of \a dt seconds as \a steering wishes, a body of \a size
        among the blocks of \a world (a body that treads on powder snow stands on it, decision
        E-1505). The caller updates inWater before the call. Returns the
        move, whose blocked axes a walking creature reads (QcMobBehaviour); other bodies ignore
        it. */
    QcPhysics::MoveResult step(const QcPhysics::Steering &steering, QcPhysics::BodySize size, const QcBlockAccess &world, double dt);
    /*! Advances a player by one tick of \a dt seconds with \a input among the blocks of \a world.
        \a movement comes from the player's game mode (QcGameModes::Rules::movement): on foot a wish
        to fly is ignored and a flight ends; NoClip flies through blocks whatever the wish. Returns
        the move (the server reads a glider's blocked axes for the damage of hitting a wall,
        decision E-1343); a spectator's has no blocked axes. */
    QcPhysics::MoveResult stepPlayer(const QcPlayerInput &input, const QcBlockAccess &world, double dt, QcMovement movement);

    bool operator==(const QcEntityMotion &) const = default;

private:
    // The vertical velocity in air after one tick: levitation, or gravity, jumping and ladders.
    [[nodiscard]] double airVelocityY(const QcPhysics::Steering &steering, QcPhysics::BodySize size, const QcBlockAccess &world,
                                      double dt) const;
    // Takes over a move: the new position, standing on ground and the velocity blocked by walls.
    void applyMove(const QcPhysics::MoveResult &move);
    // One tick of gliding with wings (QcGlideFlight, decision E-1340): a rocket's push, the glide
    // of the view and the move; landing ends it.
    QcPhysics::MoveResult stepGliding(const QcPlayerInput &input, const QcBlockAccess &world, double dt);
    // One tick of creative flight towards `wish`.
    void stepFlying(const QcPlayerInput &input, const QcVec3 &wish, const QcBlockAccess &world, double dt);
    // One tick of a spectator's flight towards `wish` (decision E-730): like creative flight, at the
    // speed of input.flySpeed, through every block.
    void stepNoClip(const QcPlayerInput &input, const QcVec3 &wish, double dt);
    // Holds the feet within [QcWorld::lowestBody, QcWorld::highestBody] (decision E-883), the
    // centres of the outermost block columns of the world, and stops the velocity across it; the
    // same rule on server and client.
    void keepInsideWorld();
};
