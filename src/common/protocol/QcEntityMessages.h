// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// Protocol messages about entities: creatures, other players, dropped items, falling and sliding
// blocks, armour stands and minecarts.
// Part of the QcMessage variant (QcMessages.h).

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/content/mobs/QcAppearance.h"
#include "common/core/QcCreatureKindId.h"
#include "common/gameplay/QcHanging.h"
#include "common/gameplay/QcStandPose.h"
#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcVec3.h"
#include "common/inventory/QcEquipment.h"
#include "common/inventory/QcItemStack.h"
#include "common/physics/QcPose.h"
#include "common/world/QcEntityKind.h"

#include <QList>
#include <QString>

#include <algorithm>
#include <optional>

namespace QcMsg {

// Movement and action states of an entity, as bits of EntitySpawn/EntityMove::flags. The client
// animates from them.

/*! Flag bit: a swing of the right arm started this tick (mining, attacking, using). */
inline constexpr quint16 Swing = 1;
/*! Flag bit: the entity stands on the ground. */
inline constexpr quint16 OnGround = 2;
/*! Flag bit: the entity is in a liquid. */
inline constexpr quint16 InWater = 4;
/*! Flag bit: the entity sneaks. */
inline constexpr quint16 Sneaking = 8;
/*! Flag bit: the entity sprints. */
inline constexpr quint16 Sprinting = 16;
/*! On a boat the sprint bit tells that its driver paddles: his latest input pressed a key that
    paddles or turns (decision E-920); the paddles row. */
inline constexpr quint16 Rowing = Sprinting;
/*! A young animal (decision E-293): drawn at QcMsg::youngScale of its size. */
inline constexpr quint16 Young = 32;
/*! An animal in love after feeding: hearts above it. */
inline constexpr quint16 InLove = 64;
/*! On a player the love bit tells that he glides with wings (decision E-1340): his figure lies
    along his flight with the wings spread. */
inline constexpr quint16 Gliding = InLove;
/*! A player sitting in a minecart (decision E-382). */
inline constexpr quint16 Riding = 128;
/*! On fire (decision E-393): flames around the body. */
inline constexpr quint16 Burning = 256;
/*! The pose of a creature (QcPose, decision E-423): lying on its back (a villager in its bed,
    decision E-411) or sitting; neither for standing. \qcshared */
inline constexpr quint16 Lying = 512;
inline constexpr quint16 Sitting = 1024;
/*! A player drawing a bow (decision E-425): arms raised to aim in the third person. */
inline constexpr quint16 Drawing = 2048;
/*! On a creature with joints the drawing bit tells that its jaw is open (the shade dragon roaring
    or breathing, decision E-1237): QcMobJoint::gape turns its joints. */
inline constexpr quint16 Gaping = Drawing;
/*! A projectile stuck in a block: it no longer turns with its flight. */
inline constexpr quint16 Stuck = 4096;
/*! Under an invisibility effect (decision E-992): the body is not drawn, what it wears and holds
    is. */
inline constexpr quint16 Invisible = 8192;
/*! A creature wearing a saddle (decision E-1054): its QcMobPart::saddled parts are drawn. */
inline constexpr quint16 Saddled = 16384;
/*! On a projectile the saddle bit tells that a player can strike it (decision E-1053): the
    crosshair finds it. */
inline constexpr quint16 Deflectable = Saddled;
/*! On a bee the saddle bit tells that it carries pollen (decision E-1280): its saddle parts are
    the pollen. */
inline constexpr quint16 Pollen = Saddled;
/*! A charred hydra in its armour (decision E-1126): its QcMobPart::armour parts are drawn; while it
    charges the bit blinks. */
inline constexpr quint16 Armoured = 32768;

/*! Returns the flag bits of \a pose: Lying, Sitting or none for standing. */
inline quint16 poseFlags(QcPose pose)
{
    return pose == QcPose::Lying ? static_cast<quint16>(Lying) : pose == QcPose::Sitting ? static_cast<quint16>(Sitting) : quint16{0};
}
/*! Returns the pose the bits of \a flags carry; standing without Lying or Sitting. */
inline QcPose poseOf(quint16 flags)
{
    return (flags & Lying) != 0 ? QcPose::Lying : (flags & Sitting) != 0 ? QcPose::Sitting : QcPose::Standing;
}

/*! A creature in a shell (one with QcMobPart::lift boxes, decision E-1211) sends how far its shell
    is open as its pitch: shellPitch degrees when fully open, 0 when closed. */
inline constexpr float shellPitch = 90.0f;
/*! Returns how far open (0..1) the shell of a creature that sends \a pitch is. */
inline double shellOpenAt(float pitch)
{
    return std::clamp(static_cast<double>(pitch / shellPitch), 0.0, 1.0);
}

/*! A creature with joints (QcMobDefinition::joints, decision E-1237) sends how far it has settled
    on its perch as its pitch, on the scale of a shell: shellPitch degrees when it sits, 0 in
    flight. Returns that share (0..1) of \a pitch. */
inline double perchedAt(float pitch)
{
    return shellOpenAt(pitch);
}

/*! The size of a young animal relative to a grown one. */
inline constexpr double youngScale = 0.5;

/*! \brief Server -> client: an entity came into view, with its kind (decision E-365); a creature
    also names its type, an index into the content's mobs.

    Sent again for a known id when an item stack's count, a player's look or armour or a stand
    changes. */
struct EntitySpawn
{
    /*! The entity's id. */
    quint32 id = 0;
    /*! The entity's kind. */
    QcEntityKind kind = QcEntityKind::Player;
    /*! Players: their name; armour stands and creatures: their custom name (empty for none). */
    QString name;
    /*! The entity's position. */
    QcVec3 position;
    /*! Horizontal view angle in degrees. */
    float yaw = 0.0f;
    /*! Players and creatures: their health; experience orbs: their value (decision E-398);
        primed explosives: the ticks of their fuse left (decision E-604). */
    double health = 0.0;
    /*! The stack of an item entity; projectiles: the item they look like (an arrow); empty for
        the other kinds. */
    QcItemStack item;
    /*! Players: their chosen look; villagers: the look the server gives them (decision E-411);
        armour stands: only its cape counts (decision E-239). */
    QcAppearance appearance;
    /*! View pitch in degrees, entity flag bits (QcMsg::Swing …) and the item in the right hand.
        \qcshared */
    float pitch = 0.0f;
    quint16 flags = 0;
    QcItemId held = qcNoItem;
    /*! The held item glints (decision E-1275): its stack is enchanted, or the item always glints
        (QcItemDefinition::glint); \c {held} alone does not tell the enchantments. */
    bool heldGlints = false;
    /*! The block of a falling or moving block entity; air otherwise. */
    QcBlockId block = qcAirBlockId;
    /*! Players and armour stands: what they wear, so others draw it (decision E-234); empty for
        the rest. */
    QcEquipment equipment{};
    /*! Armour stands only: pose and what they show. */
    QcStandPose stand{};
    /*! Creatures only: index into the content's mobs (at most QcStreamLimits::maxDefinitions). */
    QcCreatureKindId creatureType{}; // NOLINT(readability-redundant-member-init): spawns built field by field leave it out (-Wmissing-field-initializers)
    /*! Item frames and paintings only (decision E-790): where they hang and what they show;
        \c {held} names their own item (the client finds a painting's motifs there), \c {item} is
        the stack a frame holds. */
    QcHanging hanging{};
    /*! Creatures only: where a crystal's beam points (decision E-1380, the dragon's revival);
        none for no beam. */
    std::optional<QcBlockPos> beamTarget{}; // NOLINT(readability-redundant-member-init): spawns built field by field leave it out (-Wmissing-field-initializers)
};

/*! \brief The state of one entity in EntityMoves; the fields as in EntitySpawn. */
struct EntityMove
{
    /*! The entity's id. */
    quint32 id = 0;
    /*! The entity's position. */
    QcVec3 position;
    /*! Horizontal view angle in degrees. */
    float yaw = 0.0f;
    /*! As EntitySpawn::health. */
    double health = 0.0;
    /*! Set in the tick the entity took damage (for a hurt flash). */
    bool hurt = false;
    /*! Set in the tick a blow struck the entity: an attack, a projectile, an explosion (not
        burning, drowning or suffocation); a squid leaves its ink cloud (decision E-974). */
    bool struck = false;
    /*! View pitch in degrees, entity flag bits (QcMsg::Swing …) and the item in the right hand.
        \qcshared */
    float pitch = 0.0f;
    quint16 flags = 0;
    QcItemId held = qcNoItem;
    /*! As EntitySpawn::heldGlints. */
    bool heldGlints = false;
};

/*! \brief Server -> client: positions of all visible entities that changed this tick, with the
    server's time of the tick (players' time, QcServerClock::playerTimeNs, in ms) for the
    client's interpolation buffer (decision E-271). */
struct EntityMoves
{
    /*! The entities that changed. */
    QList<EntityMove> moves;
    /*! The server's time of the tick in milliseconds (see the struct). */
    qint64 timeMs = 0;
};

/*! \brief Server -> client: the entity \c {id} left the player's view or died. */
struct EntityRemove
{
    /*! The entity's id. */
    quint32 id = 0;
    /*! The entity died (the client plays the death animation) rather than left the view. */
    bool died = false;
};

/*! \brief Client -> server: hit an entity with the held item. */
struct AttackEntity
{
    /*! The entity's id. */
    quint32 id = 0;
};

/*! \brief Client -> server: the left click hit nothing and the arm swings into the air (decision
    E-1449): the others see the swing, and the attack cooldown starts again as after a blow. */
struct SwingArm
{
};

/*! \brief Client -> server: use the held item on a creature (catch a firefly with an empty
    bottle) or on an armour stand (put on or take off armour or the held item; the server picks
    the body part from the player's view). */
struct UseEntity
{
    /*! The entity's id. */
    quint32 id = 0;
};

} // namespace QcMsg
