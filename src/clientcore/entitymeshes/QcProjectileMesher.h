// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/entitymeshes/QcEntityMesh.h"
#include "clientcore/light/QcEntityLight.h"
#include "common/geometry/QcVec3.h"

#include <QRectF>

/*! \brief The model of a projectile (an arrow, decision E-425): the item's icon, which lies on
    its diagonal from the tail at the bottom left to the head at the top right, drawn as two
    crossed squares whose diagonals run along the flight, so the head points where it flies and
    the fletching shows from every side, like the reference's arrows. */
namespace QcProjectileMesher {

/*! Length of the drawn projectile from tail to head (m). */
inline constexpr double length = 0.5;

/*! \brief Where and how a projectile is drawn this frame: its centre, yaw and pitch (degrees, as
    players look) and its light. \qcfields */
struct Placement
{
    QcVec3 centre;
    double yaw = 0.0;
    double pitch = 0.0;
    QcEntityLight light;
};

/*! Appends the projectile at \a placement to \a mesh, cut from the atlas rectangle \a icon of its
    item's icon. */
void append(QcEntityMesh &mesh, const Placement &placement, const QRectF &icon);

/*! Length of the flames along a burning projectile's shaft (m): shorter than the projectile, so
    that its head and fletching show beyond them. */
inline constexpr double flameLength = 0.4;

/*! How far the flames of a burning projectile rise above its shaft (m). */
inline constexpr double flameAbove = 0.22;

/*! The gap between a burning projectile's shaft and the foot of its flames (m): just over half the
    shaft's thickness, so that the shaft shows whole beneath them. */
inline constexpr double flameGap = 0.025;

/*! The share of the fire texture the flames show, from the tips down: the dense foot of the
    texture is left out, so that the flames stay thin. */
inline constexpr double flameTexture = 0.8;

/*! How far each flame sheet leans to the side of the projectile's up (degrees). */
inline constexpr double flameTilt = 35.0;

/*! Appends the flames of a burning projectile at \a placement to \a mesh (decision E-1475): two
    thin crossed sheets of the fire texture at the atlas rectangle \a fire, turned with the
    projectile, flameLength long along its shaft, rising from flameGap to flameAbove above it and
    leaning flameTilt to either side, glowing; the projectile drawn by append() shows beneath and
    between them. */
void appendFlames(QcEntityMesh &mesh, const Placement &placement, const QRectF &fire);

} // namespace QcProjectileMesher
