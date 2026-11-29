// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/entitymeshes/QcProjectileMesher.h"

#include <QtMath>

#include <array>
#include <cmath>

namespace {

// One double-sided square: its corners at the tail, across, head and the other side across.
void emitSquare(QcEntityMesh &mesh, const std::array<QcVec3, 4> &corners, const QRectF &icon, QcEntityLight light)
{
    // Tail: bottom left of the icon; head: top right; `across` takes the top left.
    const std::array<std::pair<float, float>, 4> uvs = {{{static_cast<float>(icon.left()), static_cast<float>(icon.bottom())},
                                                         {static_cast<float>(icon.left()), static_cast<float>(icon.top())},
                                                         {static_cast<float>(icon.right()), static_cast<float>(icon.top())},
                                                         {static_cast<float>(icon.right()), static_cast<float>(icon.bottom())}}};
    std::array<QcEntityVertex, 4> quad;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        QcEntityVertex vertex = mesh.vertexAt(corners[i]);
        vertex.u = uvs[i].first;
        vertex.v = uvs[i].second;
        vertex.shade = 0.95f;
        vertex.skyLight = light.sky;
        vertex.blockLight = light.block;
        quad[i] = vertex;
    }
    mesh.addQuad(quad, true);
}

// The directions of a projectile turned by `placement`: along its flight, to its right and up
// from its shaft.
struct Axes
{
    QcVec3 forward;
    QcVec3 right;
    QcVec3 up;
};

Axes axesOf(const QcProjectileMesher::Placement &placement)
{
    const double y = qDegreesToRadians(placement.yaw);
    const double p = qDegreesToRadians(placement.pitch);
    return {{std::sin(y) * std::cos(p), std::sin(p), -std::cos(y) * std::cos(p)},
            {std::cos(y), 0.0, std::sin(y)},
            {-std::sin(y) * std::sin(p), std::cos(p), std::cos(y) * std::sin(p)}};
}

} // namespace

namespace QcProjectileMesher {

void append(QcEntityMesh &mesh, const Placement &placement, const QRectF &icon)
{
    const Axes axes = axesOf(placement);
    const double half = length * 0.5;
    const QcVec3 tail = placement.centre - axes.forward * half;
    const QcVec3 head = placement.centre + axes.forward * half;
    for (const QcVec3 &across : {axes.up, axes.right}) {
        emitSquare(mesh, {tail, placement.centre + across * half, head, placement.centre - across * half}, icon, placement.light);
    }
}

void appendFlames(QcEntityMesh &mesh, const Placement &placement, const QRectF &fire)
{
    const Axes axes = axesOf(placement);
    const QcVec3 tail = placement.centre - axes.forward * (flameLength * 0.5);
    const QcVec3 head = placement.centre + axes.forward * (flameLength * 0.5);
    // Sheets tilted to both sides of up, so that they cross along the shaft and stand clear of
    // the arrow's own squares (which lie in the planes of up and right).
    const double tilt = qDegreesToRadians(flameTilt);
    const QcEntityLight glow{placement.light.sky, 1.0f};
    const QRectF tips(fire.left(), fire.top(), fire.width(), fire.height() * flameTexture);
    for (const double side : {-1.0, 1.0}) {
        const QcVec3 rise = axes.up * std::cos(tilt) + axes.right * (side * std::sin(tilt));
        const QcVec3 low = rise * flameGap;
        const QcVec3 high = rise * flameAbove;
        // Corners in the order emitSquare maps the texture: bottom left, top left, top right,
        // bottom right.
        emitSquare(mesh, {tail + low, tail + high, head + high, head + low}, tips, glow);
    }
}

} // namespace QcProjectileMesher
