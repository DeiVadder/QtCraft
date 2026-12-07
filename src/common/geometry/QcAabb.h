// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcVec3.h"

#include <algorithm>

/*! \brief Axis-aligned bounding box in world space (metres). */
struct QcAabb
{
    /*! The corner with the smallest coordinates. */
    QcVec3 min;
    /*! The corner with the largest coordinates. */
    QcVec3 max;

    constexpr bool operator==(const QcAabb &) const = default;

    /*! Returns the smallest box that holds this box and \a other. */
    constexpr QcAabb united(const QcAabb &other) const
    {
        return {{std::min(min.x, other.min.x), std::min(min.y, other.min.y), std::min(min.z, other.min.z)},
                {std::max(max.x, other.max.x), std::max(max.y, other.max.y), std::max(max.z, other.max.z)}};
    }
    /*! Returns the box shifted by \a delta. */
    constexpr QcAabb moved(const QcVec3 &delta) const { return {min + delta, max + delta}; }
    /*! Returns the box grown by \a distance on every side. */
    constexpr QcAabb grown(double distance) const
    {
        return {min - QcVec3{distance, distance, distance}, max + QcVec3{distance, distance, distance}};
    }
    /*! Returns the middle of the box. */
    constexpr QcVec3 centre() const { return (min + max) * 0.5; }
    /*! Returns the point of the box nearest to \a point (\a point itself inside). */
    constexpr QcVec3 nearestTo(const QcVec3 &point) const
    {
        return {std::clamp(point.x, min.x, max.x), std::clamp(point.y, min.y, max.y), std::clamp(point.z, min.z, max.z)};
    }
    /*! Returns whether \a point lies in the box (its faces count). */
    constexpr bool contains(const QcVec3 &point) const
    {
        return point.x >= min.x && point.x <= max.x && point.y >= min.y && point.y <= max.y && point.z >= min.z && point.z <= max.z;
    }
    /*! Returns the box grown on each axis in the direction of \a delta by its length: the space
        it sweeps through when moved by \a delta. */
    constexpr QcAabb expandedTowards(const QcVec3 &delta) const
    {
        QcAabb box = *this;
        (delta.x < 0.0 ? box.min.x : box.max.x) += delta.x;
        (delta.y < 0.0 ? box.min.y : box.max.y) += delta.y;
        (delta.z < 0.0 ? box.min.z : box.max.z) += delta.z;
        return box;
    }
    /*! Returns whether the box overlaps \a other (touching faces do not count). */
    constexpr bool intersects(const QcAabb &other) const
    {
        return min.x < other.max.x && max.x > other.min.x && min.y < other.max.y && max.y > other.min.y
               && min.z < other.max.z && max.z > other.min.z;
    }

    /*! Overlaps up to this depth are rounding from earlier clipped moves: they count as
        touching. */
    static constexpr double touchTolerance = 1e-7;

    /*! Returns the movement \a delta along X limited so this box does not enter \a obstacle. Only
        boxes that overlap on the two other axes can block; a box that already overlaps along the
        axis does not. Within touchTolerance a box counts as touching: a body that ended a clipped
        move a rounding error inside a fence post is still stopped by it, and one that slides along
        a wall a rounding error inside it is not stopped by the seam to the next block. */
    constexpr double clipX(const QcAabb &obstacle, double delta) const
    {
        if (apart(min.y, max.y, obstacle.min.y, obstacle.max.y) || apart(min.z, max.z, obstacle.min.z, obstacle.max.z)) {
            return delta;
        }
        return clipAlong(min.x, max.x, obstacle.min.x, obstacle.max.x, delta);
    }
    /*! Returns the movement \a delta along Y limited so this box does not enter \a obstacle, as
        clipX() does along X. */
    constexpr double clipY(const QcAabb &obstacle, double delta) const
    {
        if (apart(min.x, max.x, obstacle.min.x, obstacle.max.x) || apart(min.z, max.z, obstacle.min.z, obstacle.max.z)) {
            return delta;
        }
        return clipAlong(min.y, max.y, obstacle.min.y, obstacle.max.y, delta);
    }
    /*! Returns the movement \a delta along Z limited so this box does not enter \a obstacle, as
        clipX() does along X. */
    constexpr double clipZ(const QcAabb &obstacle, double delta) const
    {
        if (apart(min.x, max.x, obstacle.min.x, obstacle.max.x) || apart(min.y, max.y, obstacle.min.y, obstacle.max.y)) {
            return delta;
        }
        return clipAlong(min.z, max.z, obstacle.min.z, obstacle.max.z, delta);
    }

private:
    // Whether the spans low..high and the obstacle's otherLow..otherHigh on one axis at most touch
    // (within touchTolerance).
    static constexpr bool apart(double low, double high, double otherLow, double otherHigh)
    {
        return high <= otherLow + touchTolerance || low >= otherHigh - touchTolerance;
    }
    // The movement `delta` along one axis limited so the span low..high does not enter the
    // obstacle's span otherLow..otherHigh, as clipX() describes.
    static constexpr double clipAlong(double low, double high, double otherLow, double otherHigh, double delta)
    {
        if (delta > 0.0 && high <= otherLow + touchTolerance) {
            return std::min(delta, otherLow - high);
        }
        if (delta < 0.0 && low >= otherHigh - touchTolerance) {
            return std::max(delta, otherHigh - low);
        }
        return delta;
    }
};
