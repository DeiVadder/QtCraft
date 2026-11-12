// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/mobs/QcMobHitbox.h"

#include "common/physics/QcPhysics.h"
#include "common/physics/QcRaycast.h"

#include <QtMath>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

// The cells of the blocks `box` reaches.
QList<QcBlockPos> cellsOf(const QcAabb &box)
{
    QList<QcBlockPos> cells;
    const QcBlockPos low = QcPhysics::blockContaining(box.min);
    const QcBlockPos high = QcPhysics::blockContaining(box.max);
    for (int x = low.x; x <= high.x; ++x) {
        for (int y = low.y; y <= high.y; ++y) {
            for (int z = low.z; z <= high.z; ++z) {
                cells.append({x, y, z});
            }
        }
    }
    return cells;
}

} // namespace

namespace QcMobHitboxes {

QList<QcAabb> boxes(const QList<QcMobHitbox> &hitboxes, const QcVec3 &feet, double yawDegrees)
{
    // Turned like the model (QcEntityMesher): north (-z) faces along the yaw.
    const double c = std::cos(qDegreesToRadians(yawDegrees));
    const double s = std::sin(qDegreesToRadians(yawDegrees));
    QList<QcAabb> result;
    result.reserve(hitboxes.size());
    for (const QcMobHitbox &part : hitboxes) {
        const QcVec3 turned{part.at.x * c - part.at.z * s, part.at.y, part.at.x * s + part.at.z * c};
        result.append(QcPhysics::boxAt(feet + turned, part.width, part.height));
    }
    return result;
}

std::optional<QcAabb> around(const QList<QcAabb> &boxes)
{
    if (boxes.isEmpty()) {
        return std::nullopt;
    }
    QcAabb all = boxes.first();
    for (const QcAabb &box : boxes) {
        all.min = {std::min(all.min.x, box.min.x), std::min(all.min.y, box.min.y), std::min(all.min.z, box.min.z)};
        all.max = {std::max(all.max.x, box.max.x), std::max(all.max.y, box.max.y), std::max(all.max.z, box.max.z)};
    }
    return all;
}

std::optional<Hit> along(const QList<QcAabb> &boxes, const QcVec3 &from, const QcVec3 &direction, double reach)
{
    std::optional<Hit> first;
    for (qsizetype i = 0; i < boxes.size(); ++i) {
        const std::optional<double> distance = QcRaycast::intersectBox(from, direction, boxes[i], reach);
        if (distance && (!first || *distance < first->distance)) {
            first = Hit{i, *distance};
        }
    }
    return first;
}

qsizetype nearest(const QList<QcAabb> &boxes, const QcVec3 &point)
{
    qsizetype best = -1;
    double bestDistance = std::numeric_limits<double>::max();
    for (qsizetype i = 0; i < boxes.size(); ++i) {
        const QcAabb &box = boxes[i];
        const QcVec3 inside{std::clamp(point.x, box.min.x, box.max.x), std::clamp(point.y, box.min.y, box.max.y),
                            std::clamp(point.z, box.min.z, box.max.z)};
        const double distance = (inside - point).length();
        if (distance < bestDistance) {
            best = i;
            bestDistance = distance;
        }
    }
    return best;
}

QList<QcBlockPos> bodyCells(const QList<QcMobHitbox> &hitboxes, const QList<QcAabb> &boxes)
{
    QList<QcBlockPos> cells;
    for (qsizetype i = 0; i < boxes.size() && i < hitboxes.size(); ++i) {
        if (hitboxes[i].breaks) {
            cells.append(cellsOf(boxes[i]));
        }
    }
    return cells;
}

} // namespace QcMobHitboxes
