// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcShapeCondition.h"
#include "common/geometry/QcAabb.h"

#include <QList>
#include <QString>

/*! \brief One part of a block shape: boxes, crossed planes and single planes that apply in the
    states where all its conditions hold. */
struct QcShapePart
{
    /*! Conditions on the block's state (\c {"when"}); empty: the part applies in every state. */
    QList<QcShapeCondition> when;
    /*! Boxes in block-local metres (0..1); they are drawn, targeted and, unless \c {collision}
        replaces them, collided with. */
    QList<QcAabb> boxes;
    /*! Plant planes, never collided with: a region drawn as two crossed diagonal planes
        (\c {"crosses"}: flowers, saplings), or a flat box drawn as one upright plane
        (\c {"planes"}, isPlane(): four in a "#" draw a crop, decision E-1430). */
    QList<QcAabb> crosses;
    /*! Collision boxes instead of \c {boxes} (fences reach 1.5 m, an open gate has none). */
    bool customCollision = false;
    /*! Collision boxes (\c {"collision"}, up to QcShapeDefinition::maxCollisionHeight high); used
        when \c {customCollision} is set. */
    QList<QcAabb> collision;
    /*! Boxes pointed at (aimed, outlined), neither drawn nor collided with: a wire too thin to
        hit gets a flat box over the whole cell (tripwire). Once a part of a state has them, only
        these boxes of all its parts are pointed at. */
    QList<QcAabb> target;
    /*! All faces of a block as drawn facing north: textureFaces of a part that sets none. */
    static constexpr quint8 allFaces = 0x3f;

    /*! Texture slot of the block used for the faces of these boxes; empty uses the face
        textures. "$<property>" takes the slot named by the state's value of that property (the
        lens colour of the signal indicator light, decision E-765). */
    QString texture;
    /*! The faces that show \c {texture} (\c {"faces"}), one bit per QcBlockFace of the shape as
        drawn facing north, so they turn with the block; the others keep the face textures (the
        front of a full nest or hive, decision E-1283). */
    quint8 textureFaces = allFaces;
    /*! Each face shows the whole texture stretched over it (torches) instead of the part of the
        texture where the face lies in the cell. */
    bool stretch = false;

    bool operator==(const QcShapePart &) const = default;

    /*! Returns whether \a box is a single upright plane: no width along exactly one of x and z,
        some height. Such an entry of \c {crosses} is drawn as that plane on both sides. */
    static constexpr bool isPlane(const QcAabb &box)
    {
        const bool flatX = !(box.min.x < box.max.x) && !(box.max.x < box.min.x);
        const bool flatZ = !(box.min.z < box.max.z) && !(box.max.z < box.min.z);
        return flatX != flatZ && box.min.y < box.max.y;
    }
};
