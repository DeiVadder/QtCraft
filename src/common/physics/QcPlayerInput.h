// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcVec3.h"

#include <QtGlobal>

#include <algorithm>
#include <cmath>

/*! \brief What the status effects of a player do to his steps (QcEffectRules::movement, decision
    E-992): QcEntityMotion::stepPlayer steps with them, alike on the client and on the server.
    \qcfields */
struct QcMovementEffects
{
    /*! Factor on his speed (speed, slowness). */
    float speed = 1.0f;
    /*! Factor on the velocity of his jump (jump boost). */
    float jump = 1.0f;
    /*! The fastest he falls in m/s (slow falling), 0 for no limit. */
    float maxFallSpeed = 0.0f;
    /*! The upward speed in m/s he is lifted towards (levitation, decision E-1212), 0 for none. */
    float rise = 0.0f;

    bool operator==(const QcMovementEffects &) const = default;
};

/*! \brief What the enchantments of a player's worn armour do to his steps (decision E-1474), and
    whether his boots tread on powder snow (decision E-1505), as in the role model;
    QcArmourEnchanting::movement reads them from the armour. \qcfields */
struct QcWornEnchantments
{
    /*! The share of the walking speed a player sneaks at without swift sneak, and the share
        swift sneak adds per level. \qcshared */
    static constexpr double sneakShare = 0.3;
    static constexpr double swiftSneakShare = 0.15;
    /*! The item tag of the blocks soul speed runs on (soul sand, soul soil). */
    static constexpr const char *soulSpeedTag = "qtcraft:soul_blocks";
    /*! The levels of depth strider on the boots, soul speed on the boots and swift sneak on the
        leggings. \qcshared */
    quint8 depthStrider = 0;
    quint8 soulSpeed = 0;
    quint8 swiftSneak = 0;
    /*! The item tag of boots that tread on powder snow (leather boots, decision E-1505). */
    static constexpr const char *treadTag = "qtcraft:treads_powder_snow";
    /*! The boots carry the tag \c {treadTag}: he stands on powder snow
        (QcPhysics::Steering::treads). Not an enchantment, but worn and read with them. */
    bool treadsPowderSnow = false;

    /*! Returns the share of the walking speed a sneaking player moves at: 0.3 + 0.15 × swift
        sneak, at most 1. */
    [[nodiscard]] double sneakingShare() const { return std::min(1.0, sneakShare + swiftSneakShare * swiftSneak); }
    /*! Returns the share of the way from moving in water to moving on the ground that depth
        strider gives: a third per level, at most all, half of it when not \a onGround. */
    [[nodiscard]] double waterGrip(bool onGround) const
    {
        const double grip = std::min(1.0, depthStrider / 3.0);
        return onGround ? grip : grip * 0.5;
    }
    /*! Returns the factor of the walking speed on soul sand and soul soil with soul speed, their
        own slowdown gone: 1.405 at level I and 0.105 more per level; 0 without soul speed. */
    [[nodiscard]] double soulSpeedFactor() const { return soulSpeed > 0 ? 1.405 + 0.105 * (soulSpeed - 1) : 0.0; }

    bool operator==(const QcWornEnchantments &) const = default;
};

/*! \brief Movement intent for one simulation tick, sent from client to server. */
struct QcPlayerInput
{
    /*! Numbers the inputs of a connection; the server acknowledges them (PlayerState). */
    quint32 sequence = 0;
    /*! Each in [-1, 1]; forward is along the view direction projected onto the ground. \qcshared */
    float forward = 0.0f;
    float strafe = 0.0f;
    /*! The player wants to jump (swim up, climb, fly up). */
    bool jump = false;
    /*! The player wants to sneak (fly down). */
    bool sneak = false;
    /*! The player wants to sprint. */
    bool sprint = false;
    /*! The player wants to fly (toggled by a double tap of jump); only granted where the game
        mode allows it, and dropped by the physics on landing. */
    bool flying = false;
    /*! Jump was pressed anew in this input (decision E-1340): in the air, falling, with usable
        wings, it starts a glide (QcGlideFlight::glides). The client sets it from the edge of
        \c {jump}; sent. */
    bool glide = false;
    /*! The flight duration (1 to QcGlideFlight::maxRocketFlight) of a firework rocket fired in
        this input to push the glide (decision E-1342), 0 for none. Sent; the server keeps it only
        when the player glides and holds such a rocket, which it takes. */
    quint8 rocket = 0;
    /*! The player wears wings that still glide (QcGlideFlight::usableWings), set like
        \c {effects} by the side that steps the input: the server from his chest slot, the client
        from the one the server told it. Never sent. */
    bool wings = false;
    /*! What the enchantments of his worn armour do to his steps (decision E-1474), set like
        \c {wings}. Never sent. */
    QcWornEnchantments worn = {}; // NOLINT(readability-redundant-member-init): keeps aggregate initialisation warning-free
    /*! A spectator's flight speed in tenths of the normal one (minFlySpeed to maxFlySpeed,
        normalFlySpeed by default), set with the mouse wheel (decision E-730); other modes ignore
        it. \qcshared */
    static constexpr quint8 minFlySpeed = 1;
    static constexpr quint8 normalFlySpeed = 10;
    static constexpr quint8 maxFlySpeed = 40;
    quint8 flySpeed = normalFlySpeed;
    /*! The view direction in degrees, see QcCamera for the convention. \qcshared */
    float yaw = 0.0f;
    float pitch = 0.0f;
    /*! The player holds an item in use (draws a bow) in this input (decision E-986): he moves at
        QcPhysics::usingItemFactor of his speed and does not sprint. Sent, and the server steps the
        input with it even when it knows of no draw, so that client and server agree on every
        input; it also slows a player it knows to draw when this is not set. */
    bool usingItem = false;
    /*! The count of the changes of what status effects do to the player's moving
        (QcMsg::PlayerHealth::movementEpoch) that this input was predicted with (decision E-992).
        Sent, and the server steps the input with the effects of that count (QcMovementEpochs), so
        an effect changes the move of the same input on both sides, however late the client hears
        of it. */
    quint16 movementEpoch = 0;
    /*! What the player's status effects do to this step, set by the side that steps the input:
        the client from those the server told it, the server by \c {movementEpoch}. Never sent. */
    QcMovementEffects effects = {}; // NOLINT(readability-redundant-member-init): keeps aggregate initialisation warning-free
    /*! The push of the creatures the player overlaps (decision E-882), a horizontal velocity in
        m/s added to his move, set like \c {effects} by the side that steps the input: the server
        from its creatures, the client from those it knows (QcPushBodies). Never sent. */
    QcVec3 push = {}; // NOLINT(readability-redundant-member-init): keeps aggregate initialisation warning-free

    /*! Returns whether this input sprints: the wish to, moving forward and no item in use
        (decision E-986). Sneaking is not looked at: a walker's sneak goes first in
        QcEntityMotion::stepPlayer, the server checks it for the figure, and a flyer's sneak only
        descends. */
    [[nodiscard]] bool sprints() const { return sprint && forward > 0.0f && !usingItem; }

    bool operator==(const QcPlayerInput &) const = default;
};

/*! Returns \a degrees wrapped into [0, 360), non-finite values give 0. Adding 360 to a tiny
    negative remainder of fmod rounds to exactly 360 in float; that case maps to 0, so the result
    is always below 360. */
[[nodiscard]] inline float qcWrappedYaw(float degrees)
{
    if (!std::isfinite(degrees)) {
        return 0.0f;
    }

    const float remainder = std::fmod(degrees, 360.0f);
    const float positive = remainder < 0.0f ? remainder + 360.0f : remainder;
    return positive >= 360.0f ? 0.0f : positive;
}
