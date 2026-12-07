// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"
#include "server/entities/QcEntity.h"

#include <QString>

/*! \brief Whether a player may pick up a stuck projectile (decision E-425): as its item (shot
    from a survival player's ammunition), only to remove it (shot in creative mode, which used no
    item), or not at all (shot by a creature). */
enum class QcProjectilePickup : quint8 {
    /*! Picked up as its item. */
    Item,
    /*! Picked up only to remove it. */
    Remove,
    /*! Not picked up at all. */
    Never
};

/*! \brief A projectile flying or stuck in a block (decision E-425); QcProjectileManager moves,
    sticks and ages them.

    Its motion's velocity is the flight; yaw and pitch (degrees) point along it. */
struct QcProjectile : QcEntity
{
    /*! The kind of every entity of this type (QcEntity::as). */
    static constexpr QcEntityKind entityKind = QcEntityKind::Projectile;

    QcProjectile()
        : QcEntity(QcEntityKind::Projectile)
    {
    }

    /*! Name of its QcProjectileDefinition. */
    QString type;
    /*! The pitch in degrees (up positive), along the flight. */
    float pitch = 0.0f;
    /*! Seconds since it was shot, or since it stuck while \c {stuck}. */
    double age = 0.0;
    /*! Whether a player may pick it up when it is stuck. */
    QcProjectilePickup pickup = QcProjectilePickup::Item;
    /*! Damage of a hit is multiplied by this (a fully drawn bow: 1, more with power, decision
        E-1475). */
    double damageFactor = 1.0;
    /*! The level of punch of the bow that shot it (decision E-1475): its hit pushes further. Not
        saved. */
    int punch = 0;
    /*! The entity that shot it (not saved): it does not hit its shooter while it leaves him. */
    quint32 shooter = 0;
    /*! The entity a homing projectile (QcProjectileDefinition::homing, decision E-1212) steers
        towards; 0 for none. Not saved. */
    quint32 homingTarget = 0;
    /*! Whether it sticks in a block. */
    bool stuck = false;
    /*! The block it sticks in, and that block's state: it falls again when the block changes.
        \qcshared */
    QcBlockPos stuckIn;
    quint32 stuckState = 0;
    /*! Never saved (a fishing rod's bobber, decision E-503): left out of the chunk's records
        (QcEntityRecords), so it goes with its chunk. */
    bool transient = false;
    /*! Where a projectile that seeks a structure flies (QcSeekDefinition, decision E-1200); unused
        by a ballistic one. */
    QcVec3 target{};
    /*! The metres of radius a cloud (QcLingerDefinition) lost to the bodies it reached and to
        glass bottles (decisions E-1401, E-1402); 0 for any other projectile. Not saved: clouds
        are transient. */
    double shrunk = 0.0;
};
