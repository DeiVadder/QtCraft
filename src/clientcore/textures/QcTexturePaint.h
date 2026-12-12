// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTextureSpec.h"

#include <QColor>

#include <algorithm>
#include <cmath>
#include <utility>

/*! \brief Pixel helpers shared by the texture patterns of QcTextureSynthesizer. */
namespace QcTexturePaint {

/*! Edge of a pattern's tile in pixels. */
inline constexpr int size = 16;

/*! Returns a fully transparent colour. */
inline QColor clear()
{
    return QColor(0, 0, 0, 0);
}

/*! Returns a well-mixed hash of pixel (\a x, \a y) under \a seed. */
inline quint32 hashPixel(quint32 seed, int x, int y)
{
    quint32 h = seed * 0x9E3779B1u ^ static_cast<quint32>(x) * 0x85EBCA77u ^ static_cast<quint32>(y) * 0xC2B2AE3Du;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h;
}

/*! Returns a uniform value in [-1, 1] for pixel (\a x, \a y) under \a seed. */
inline double noise(quint32 seed, int x, int y)
{
    return static_cast<double>(hashPixel(seed, x, y) & 0xFFFFu) / 32767.5 - 1.0;
}

/*! Returns \a color with its channels multiplied by \a factor (clamped) and alpha \a alpha. */
inline QColor scaled(const QColor &color, double factor, int alpha = 255)
{
    const auto channel = [factor](int value) { return std::clamp(static_cast<int>(std::lround(value * factor)), 0, 255); };
    return QColor(channel(color.red()), channel(color.green()), channel(color.blue()), alpha);
}

/*! Returns \a color brightened or darkened at pixel (\a x, \a y) by up to the variation of \a spec;
    \a salt gives a different noise for the same seed. */
inline QColor varied(const QcTextureSpec &spec, const QColor &color, int x, int y, quint32 salt = 0)
{
    return scaled(color, 1.0 + spec.variation * noise(spec.seed + salt, x, y));
}

/*! Returns pixel (\a x, \a y) of a glass pane under \a spec: a varied frame of the secondary
    colour, a white streak of alpha \a streakAlpha and the primary colour at alpha \a paneAlpha
    between. */
inline QColor glassPane(const QcTextureSpec &spec, int x, int y, int streakAlpha, int paneAlpha)
{
    const bool frame = x == 0 || y == 0 || x == size - 1 || y == size - 1;
    const bool streak = (x - y == 3 || x - y == 4) && x > 2 && x < 10;
    if (frame) {
        return varied(spec, spec.secondary, x, y, 5);
    }
    if (streak) {
        return QColor(255, 255, 255, streakAlpha);
    }
    return QColor(spec.primary.red(), spec.primary.green(), spec.primary.blue(), paneAlpha);
}

/*! Colour of the pixel (x, y) of a pattern; \c {color} is the varied primary colour every
    pattern starts from. */
using Painter = QColor (*)(const QcTextureSpec &spec, int x, int y, QColor color);
/*! A pattern and its painter, a row of the tables of the pattern files. */
using PatternPainter = std::pair<QcTextureSpec::Pattern, Painter>;

/*! Whether the pixel (x, y) belongs to the silhouette of an icon pattern under \c {spec}. */
using Shape = bool (*)(const QcTextureSpec &spec, int x, int y);

/*! Returns whether pixel (\a x, \a y) lies inside the tile and inside \a shape under \a spec. */
inline bool inShape(Shape shape, const QcTextureSpec &spec, int x, int y)
{
    return x >= 0 && y >= 0 && x < size && y < size && shape(spec, x, y);
}

/*! Returns whether pixel (\a x, \a y) of \a shape under \a spec is on its outline: inside, with
    a side neighbour outside. */
inline bool onOutline(Shape shape, const QcTextureSpec &spec, int x, int y)
{
    return inShape(shape, spec, x, y)
           && (!inShape(shape, spec, x - 1, y) || !inShape(shape, spec, x + 1, y) || !inShape(shape, spec, x, y - 1)
               || !inShape(shape, spec, x, y + 1));
}

/*! Returns the brightness factor of a rounded body lit from the upper left at offset (\a dx,
    \a dy) from its centre, \a radius its size: above 1 towards the upper left, below towards the
    lower right. */
inline double roundLight(double dx, double dy, double radius)
{
    return 1.0 - 0.2 * (dx + dy) / radius;
}

} // namespace QcTexturePaint
