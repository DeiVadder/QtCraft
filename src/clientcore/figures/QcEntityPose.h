// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/physics/QcPose.h"

#include <optional>

/*! \brief How a gliding figure lies in the air (decision E-1297, QcGlidePose): \c {pitch} of its
    flight in degrees (positive climbs), \c {roll} the bank in degrees (positive to its right, into
    a right turn), \c {centre} the height of the middle of its body above its feet in metres and
    \c {amount} how far the glide has come in (0 upright, 1 fully lying). \qcfields */
struct QcGlide
{
    double pitch = 0.0;
    double roll = 0.0;
    double centre = 0.9;
    double amount = 1.0;
};

/*! \brief What the animator needs to know about an entity in one frame.

    Movement states come from the server; progress values are advanced by the client. */
struct QcEntityPose
{
    /*! Horizontal speed in m/s and the distance walked so far (drives the stride). \qcshared */
    double speed = 0.0;
    double walkDistance = 0.0;
    /*! Standing or walking on the ground. */
    bool onGround = true;
    /*! In water. */
    bool inWater = false;
    /*! Sneaking. */
    bool sneaking = false;
    /*! Sprinting. */
    bool sprinting = false;
    /*! Flying in creative mode (decision E-284); only the local player's view uses it so far. */
    bool flying = false;
    /*! Gliding (decision E-1297): the body lies along the flight (QcGlidePose::posed); none
        otherwise. A camera flight glides, and so do worn wings (decision E-1340). */
    std::optional<QcGlide> glide = {}; // NOLINT(readability-redundant-member-init): keeps aggregate initialisation warning-free
    /*! Sitting in a minecart (decision E-382): the legs point forward. */
    bool riding = false;
    /*! Driving a boat (decision E-920): sitting low with the thighs level, the hands on the
        paddle grips; \c {rowPhase} is the moment of the stroke (QcBoatModel::rowPhase), negative
        while the paddles rest. The figure faces the boat's way, the head the view. \qcshared */
    bool inBoat = false;
    double rowPhase = -1.0;
    /*! How the body holds itself (decision E-423): lying on its back (a villager in its bed,
        decision E-411) or sitting with the legs forward. */
    QcPose body = QcPose::Standing;
    /*! 0..1 while the right arm swings (mining, attacking, using), negative otherwise. */
    double swingProgress = -1.0;
    /*! The power of a launcher being drawn (decision E-425), 0..1: both arms aim along the view;
        negative when not drawing. */
    double drawProgress = -1.0;
    /*! 0..1 while the entity recoils from a hit, negative otherwise. */
    double hurtProgress = -1.0;
    /*! 0..1 while the entity falls over dying, negative otherwise. */
    double deathProgress = -1.0;
    /*! View pitch in degrees, positive looks up. */
    float headPitch = 0.0f;
    /*! Head turned against the body in degrees, positive to the entity's right (the character
        preview's gaze; 0 in the world, where the body follows the view). */
    float headYaw = 0.0f;
    /*! Walks with the arms stretched forward (zombies, QcMobDefinition::armsForward). */
    bool armsForward = false;
};
