// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cmath>

/*! \brief Minimal double-precision vector for GUI-free code (QVector3D lives in QtGui). */
struct QcVec3
{
    /*! The components. \qcshared */
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    /*! Returns the sum with \a other. */
    constexpr QcVec3 operator+(const QcVec3 &other) const { return {x + other.x, y + other.y, z + other.z}; }
    /*! Returns the difference to \a other. */
    constexpr QcVec3 operator-(const QcVec3 &other) const { return {x - other.x, y - other.y, z - other.z}; }
    /*! Returns the vector scaled by \a factor. */
    constexpr QcVec3 operator*(double factor) const { return {x * factor, y * factor, z * factor}; }
    /*! Adds \a other and returns this vector. */
    constexpr QcVec3 &operator+=(const QcVec3 &other)
    {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }
    constexpr bool operator==(const QcVec3 &) const = default;

    /*! Returns the dot product with \a other. */
    constexpr double dot(const QcVec3 &other) const { return x * other.x + y * other.y + z * other.z; }
    /*! Returns the cross product with \a other (right-handed). */
    constexpr QcVec3 cross(const QcVec3 &other) const
    {
        return {y * other.z - z * other.y, z * other.x - x * other.z, x * other.y - y * other.x};
    }
    /*! Returns the length. */
    double length() const { return std::sqrt(dot(*this)); }
    /*! Returns whether all three coordinates are finite. */
    bool isFinite() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(z); }
    /*! Returns the vector scaled to length 1; the zero vector stays zero. */
    QcVec3 normalized() const
    {
        const double len = length();
        return len > 0.0 ? *this * (1.0 / len) : QcVec3{};
    }
};

/*! Returns the point the share \a t of the way from \a from to \a to (\a t outside 0..1
    extrapolates). */
constexpr QcVec3 qcLerp(const QcVec3 &from, const QcVec3 &to, double t)
{
    return from + (to - from) * t;
}

/*! Returns the distance from \a a to \a b along x and z (std::hypot), ignoring y. */
inline double qcHorizontalDistance(const QcVec3 &a, const QcVec3 &b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}
