// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcAabb.h"
#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcVec3.h"

#include <QList>

#include <optional>

/*! \brief One part of a creature's hitbox made of parts (\c {"hitboxes"}, decision E-1230; the
    shade dragon, like the role model's dragon parts): a box \c {width} wide and \c {height} high
    standing on \c {at}, a point relative to the creature's feet facing north (-z) that turns with
    its yaw; the box itself stays upright and square. \c {weak}: a hit there counts in full
    (QcDragonDefinition::partShare). \c {touch}: what the part does to living bodies it touches,
    \c {breaks}: whether it breaks the blocks it reaches and stops in those it cannot (the role
    model's head, neck and body; decision E-1263); both server side only, not sent. \qcfields */
struct QcMobHitbox
{
    /*! \brief What a part does to the living bodies it touches (\c {"touch"}; the shade dragon,
        decision E-1234). */
    enum class Touch : quint8 {
        /*! Nothing. */
        None,
        /*! It bites them (QcDragonDefinition::headDamage): the head and the neck. */
        Bite,
        /*! It pushes them away and, in flight, hurts them (QcDragonDefinition::wingPush and
            wingDamage): the wings. */
        Buffet,
    };

    QcVec3 at;
    double width = 1.0;
    double height = 1.0;
    bool weak = false;
    Touch touch = Touch::None;
    bool breaks = false;

    /*! The widest and highest part, and the widest and highest creature with hitboxes. */
    static constexpr double maxSize = 16.0;
    /*! The widest and highest creature without hitboxes. */
    static constexpr double maxPlainSize = 4.0;
    /*! The most parts of one creature. */
    static constexpr int maxParts = 16;

    bool operator==(const QcMobHitbox &) const = default;
};

/*! \brief Where the parts of a hitbox (QcMobHitbox) are and which of them a ray meets
    (decision E-1230); the same on the server (projectiles, blows) and the client (the
    crosshair). */
namespace QcMobHitboxes {

/*! \brief The part a ray meets first: its index in the list and the distance along the ray.
    \qcfields */
struct Hit
{
    qsizetype part = -1;
    double distance = 0.0;
};

/*! Returns the boxes of \a hitboxes for a creature with its feet at \a feet, turned by
    \a yawDegrees (0: north), in the order of the list. */
[[nodiscard]] QList<QcAabb> boxes(const QList<QcMobHitbox> &hitboxes, const QcVec3 &feet, double yawDegrees);
/*! Returns the box that holds all of \a boxes; none for an empty list. */
[[nodiscard]] std::optional<QcAabb> around(const QList<QcAabb> &boxes);
/*! Returns the first of \a boxes the ray from \a from along the unit vector \a direction meets
    within \a reach metres; none when it meets none. */
[[nodiscard]] std::optional<Hit> along(const QList<QcAabb> &boxes, const QcVec3 &from, const QcVec3 &direction, double reach);
/*! Returns the index of the box of \a boxes nearest to \a point (0 inside); -1 for none. */
[[nodiscard]] qsizetype nearest(const QList<QcAabb> &boxes, const QcVec3 &point);
/*! Returns the cells of blocks the \a boxes of the parts of \a hitboxes (in the same order) that
    break blocks reach (QcMobHitbox::breaks; the shade dragon's head, neck and body): those it
    breaks and those where it is in a wall (decisions E-1234, E-1263). A cell two parts reach
    comes once per part. */
[[nodiscard]] QList<QcBlockPos> bodyCells(const QList<QcMobHitbox> &hitboxes, const QList<QcAabb> &boxes);

} // namespace QcMobHitboxes
