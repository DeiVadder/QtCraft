// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/textures/QcTextureDropPatterns.h"

#include "clientcore/textures/QcTextureField.h"

#include <QColor>
#include <QPointF>

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <utility>

namespace {

using Pattern = QcTextureSpec::Pattern;
using namespace QcTexturePaint;

// How much darker the outline of an icon is than the colour inside it.
constexpr double outlineShade = 0.58;

bool orbShape(const QcTextureSpec &, int x, int y)
{
    return std::hypot(x - 7.5, y - 8.0) <= 5.4;
}

QColor paintOrb(const QcTextureSpec &spec, int x, int y, QColor color)
{
    if (!orbShape(spec, x, y)) {
        return clear();
    }
    if (onOutline(orbShape, spec, x, y)) {
        return scaled(spec.primary, outlineShade);
    }
    if (std::hypot(x - 5.6, y - 5.8) < 1.1) {
        return QcTextureField::mixed(spec.primary, QColor(255, 255, 255), 0.55);
    }

    // A soft-edged core a little below the middle.
    const double core = std::hypot(x - 8.3, y - 8.8) - 0.7 * noise(spec.seed, x / 2, y / 2);
    const QColor body = core < 2.4 ? varied(spec, spec.secondary, x, y, 3) : color;
    return scaled(body, roundLight(x - 7.5, y - 8.0, 7.0));
}

bool eyeShape(const QcTextureSpec &, int x, int y)
{
    const double dx = (x - 7.5) / 5.6;
    const double dy = (y - 8.0) / 5.0;
    return dx * dx + dy * dy <= 1.0;
}

// The upper left pixel of each of the four pupils (two by two pixels).
constexpr std::array<std::pair<int, int>, 4> pupils = {{{4, 6}, {10, 6}, {5, 10}, {9, 10}}};

QColor paintEye(const QcTextureSpec &spec, int x, int y, QColor color)
{
    if (!eyeShape(spec, x, y)) {
        return clear();
    }
    if (onOutline(eyeShape, spec, x, y)) {
        return scaled(spec.primary, outlineShade);
    }
    for (const auto &[left, top] : pupils) {
        if (x == left && y == top) {
            return QcTextureField::mixed(spec.primary, QColor(255, 255, 255), 0.7);
        }
        if (x - left >= 0 && x - left <= 1 && y - top >= 0 && y - top <= 1) {
            return varied(spec, spec.secondary, x, y, 3);
        }
    }
    return scaled(color, roundLight(x - 7.5, y - 8.0, 7.0));
}

// A heap with a round top on a flat bottom, widest at its foot.
bool powderShape(const QcTextureSpec &, int x, int y)
{
    if (y < 5 || y > 13) {
        return false;
    }
    return std::abs(x - 7.5) <= 6.4 * std::sqrt((y - 4.0) / 9.0);
}

QColor paintPowder(const QcTextureSpec &spec, int x, int y, QColor color)
{
    if (!powderShape(spec, x, y)) {
        return clear();
    }
    if (onOutline(powderShape, spec, x, y)) {
        return scaled(spec.primary, 0.66);
    }

    // Lit from the left; single grains a little darker or lighter.
    const double light = 1.0 - 0.18 * (x - 7.5) / 6.4 - 0.05 * (y - 9.0) / 4.0;
    const quint32 grain = hashPixel(spec.seed + 19, x, y);
    const double speck = grain % 5 == 0 ? 0.86 : (grain % 7 == 1 ? 1.12 : 1.0);
    return scaled(color, light * speck);
}

// The corners of the chip, in order round its edge.
constexpr std::array<QPointF, 6> chipCorners = {{{4.0, 13.5}, {2.0, 7.0}, {6.0, 2.0}, {11.5, 2.5}, {13.5, 8.0}, {9.5, 14.0}}};

// How far point (x, y) lies to the inner side of the line from a to b (scaled by its length).
double sideOf(QPointF a, QPointF b, double x, double y)
{
    return (b.x() - a.x()) * (y - a.y()) - (b.y() - a.y()) * (x - a.x());
}

bool shardShape(const QcTextureSpec &, int x, int y)
{
    for (std::size_t i = 0; i < chipCorners.size(); ++i) {
        if (sideOf(chipCorners[i], chipCorners[(i + 1) % chipCorners.size()], x, y) < 0.0) {
            return false;
        }
    }
    return true;
}

QColor paintShard(const QcTextureSpec &spec, int x, int y, QColor color)
{
    if (!shardShape(spec, x, y)) {
        return clear();
    }
    if (onOutline(shardShape, spec, x, y)) {
        return scaled(spec.primary, outlineShade);
    }

    // A ridge from the top corner to the bottom one parts a lighter facet (left) from a darker one.
    const QPointF top = chipCorners[2];
    const QPointF bottom = chipCorners[5];
    const double side = sideOf(top, bottom, x, y) / std::hypot(bottom.x() - top.x(), bottom.y() - top.y());
    if (std::abs(side) < 0.6) {
        return scaled(spec.secondary, 1.25);
    }
    return side < 0.0 ? scaled(color, 0.85 - 0.02 * (y - 8.0)) : varied(spec, spec.secondary, x, y, 3);
}

// A point of the strip: along runs from its lower left end to its upper right one.
QPointF stripPoint(int x, int y)
{
    const double dx = x - 7.5;
    const double dy = y - 7.5;
    return {(dx - dy) / std::numbers::sqrt2, (dx + dy) / std::numbers::sqrt2};
}

bool stripShape(const QcTextureSpec &spec, int x, int y)
{
    const QPointF point = stripPoint(x, y);
    // Ragged ends and a wavy, torn edge.
    const double length = 6.0 + 1.2 * noise(spec.seed + 23, static_cast<int>(std::lround(point.y())), 0);
    const double width = 2.4 + 0.5 * std::sin(1.3 * point.x() + static_cast<double>(spec.seed % 5)) + 0.5 * noise(spec.seed + 29, x, y);
    return std::abs(point.x()) <= length && std::abs(point.y()) <= width;
}

QColor paintStrip(const QcTextureSpec &spec, int x, int y, QColor color)
{
    if (!stripShape(spec, x, y)) {
        return clear();
    }
    if (onOutline(stripShape, spec, x, y)) {
        return scaled(spec.primary, outlineShade);
    }
    const QPointF point = stripPoint(x, y);
    const QColor skin = noise(spec.seed + 31, x / 2, y / 2) > 0.35 ? varied(spec, spec.secondary, x, y, 3) : color;
    return scaled(skin, 1.0 - 0.12 * point.y() / 2.4);
}

constexpr std::array<std::pair<Pattern, Painter>, 5> painters = {{
    {Pattern::Orb, paintOrb},
    {Pattern::Eye, paintEye},
    {Pattern::Powder, paintPowder},
    {Pattern::Shard, paintShard},
    {Pattern::Strip, paintStrip},
}};

} // namespace

QcTexturePaint::Painter qcDropPatternPainter(QcTextureSpec::Pattern pattern)
{
    for (const auto &[candidate, painter] : painters) {
        if (candidate == pattern) {
            return painter;
        }
    }
    return nullptr;
}
