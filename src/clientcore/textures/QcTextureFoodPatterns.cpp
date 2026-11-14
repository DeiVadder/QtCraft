// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/textures/QcTextureFoodPatterns.h"

#include "clientcore/textures/QcTextureField.h"

#include <QColor>

#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace {

using Pattern = QcTextureSpec::Pattern;
using namespace QcTexturePaint;

// How much darker the outline of an icon is than the colour inside it.
constexpr double outlineShade = 0.55;

// A cut of meat lying aslant: an ellipse turned by about 20 degrees whose reach wavers with the
// angle, so its edge is not a plain curve. Returns the distance from its centre, 1 on its edge.
double cutDistance(int x, int y)
{
    constexpr double turn = 0.35;
    const double dx = x - 7.5;
    const double dy = y - 8.0;
    const double along = (dx * std::cos(turn) + dy * std::sin(turn)) / 6.2;
    const double across = (dy * std::cos(turn) - dx * std::sin(turn)) / 4.4;
    const double angle = std::atan2(across, along);
    const double reach = 1.0 + 0.1 * std::sin(2.0 * angle + 1.0) - 0.08 * std::cos(3.0 * angle);
    return std::hypot(along, across) / reach;
}

// Whether a pixel of the cut lies on its upper side (where the steak carries its fat).
bool upperSide(int x, int y)
{
    constexpr double turn = 0.35;
    return (y - 8.0) * std::cos(turn) - (x - 7.5) * std::sin(turn) < -0.5;
}

bool cutShape(const QcTextureSpec &, int x, int y)
{
    return cutDistance(x, y) <= 1.0;
}

// Meat shaded like a rounded body, with thin streaks of fat (secondary) through it.
QColor meat(const QcTextureSpec &spec, int x, int y, QColor color)
{
    const double streak = std::sin(0.9 * x + 1.6 * y + static_cast<double>(spec.seed % 7));
    const QColor flesh = scaled(color, roundLight(x - 7.5, y - 8.0, 7.0));
    return std::abs(streak) < 0.14 ? QcTextureField::mixed(flesh, spec.secondary, 0.45) : flesh;
}

QColor paintSteak(const QcTextureSpec &spec, int x, int y, QColor color)
{
    if (!cutShape(spec, x, y)) {
        return clear();
    }
    if (onOutline(cutShape, spec, x, y)) {
        return scaled(upperSide(x, y) ? spec.secondary : spec.primary, outlineShade);
    }

    // A cap of fat along the upper edge.
    if (upperSide(x, y) && cutDistance(x, y) > 0.68) {
        return varied(spec, spec.secondary, x, y, 3);
    }
    return meat(spec, x, y, color);
}

QColor paintChop(const QcTextureSpec &spec, int x, int y, QColor color)
{
    if (!cutShape(spec, x, y)) {
        return clear();
    }
    if (onOutline(cutShape, spec, x, y)) {
        return scaled(spec.secondary, outlineShade);
    }

    // A round bone near the left end with marrow in its middle, and fat all around.
    const double bone = std::hypot(x - 4.5, y - 8.5);
    if (bone < 0.8) {
        return scaled(spec.primary, 0.7);
    }
    if (bone < 2.0) {
        return scaled(spec.secondary, 1.1);
    }
    if (cutDistance(x, y) > 0.74) {
        return varied(spec, spec.secondary, x, y, 3);
    }
    return meat(spec, x, y, color);
}

// A point of the drumstick in its own axes: along runs from the meat (upper right) towards the
// bone (lower left), across at right angles to it.
struct LegPoint
{
    double along;
    double across;
};

LegPoint legPoint(int x, int y)
{
    const double dx = x - 9.5;
    const double dy = y - 6.5;
    return {.along = (dy - dx) / std::numbers::sqrt2, .across = (dx + dy) / std::numbers::sqrt2};
}

// The meat: round at its top, tapering towards the bone.
bool isMeat(LegPoint point)
{
    if (point.along < -4.5 || point.along > 5.0) {
        return false;
    }
    if (point.along < 1.0) {
        const double t = (point.along - 1.0) / 5.5;
        return std::abs(point.across) <= 4.4 * std::sqrt(1.0 - t * t);
    }
    return std::abs(point.across) <= 4.4 - 0.75 * (point.along - 1.0);
}

// The bone: a shaft out of the meat ending in two knobs.
bool isBone(LegPoint point)
{
    const auto knob = [point](double side) { return std::hypot(point.along - 8.9, point.across - side) <= 1.2; };
    const bool shaft = point.along >= 4.0 && point.along <= 8.6 && std::abs(point.across) <= 0.9;
    return shaft || knob(1.1) || knob(-1.1);
}

bool drumstickShape(const QcTextureSpec &, int x, int y)
{
    const LegPoint point = legPoint(x, y);
    return isMeat(point) || isBone(point);
}

QColor paintDrumstick(const QcTextureSpec &spec, int x, int y, QColor color)
{
    if (!drumstickShape(spec, x, y)) {
        return clear();
    }

    const bool meatPixel = isMeat(legPoint(x, y));
    if (onOutline(drumstickShape, spec, x, y)) {
        return scaled(meatPixel ? spec.primary : spec.secondary, meatPixel ? outlineShade : 0.62);
    }
    if (!meatPixel) {
        return scaled(varied(spec, spec.secondary, x, y, 3), roundLight(x - 5.0, y - 11.0, 6.0));
    }

    // Browned or mottled spots on the meat.
    const QColor shaded = scaled(color, roundLight(x - 9.0, y - 7.0, 6.0));
    return hashPixel(spec.seed + 13, x, y) % 7 == 0 ? scaled(shaded, 0.88) : shaded;
}

// Half the height of the fish's body at column x; negative beyond its ends.
double bodyHalfHeight(int x)
{
    const double t = (x - 8.5) / 5.5;
    return std::abs(t) >= 1.0 ? -1.0 : 3.3 * std::sqrt(1.0 - t * t);
}

bool isTail(int x, int y)
{
    if (x < 1 || x > 3) {
        return false;
    }
    const double offset = std::abs(y - 8.0);
    const bool notch = x == 1 && offset < 0.9;
    return offset <= (3.6 - x) * 0.95 + 0.7 && !notch;
}

bool isFin(int x, int y)
{
    const bool back = (y == 4 && x >= 6 && x <= 8) || (y == 3 && x == 7);
    const bool belly = y == 12 && (x == 8 || x == 9);
    return back || belly;
}

bool fishShape(const QcTextureSpec &, int x, int y)
{
    return std::abs(y - 8.0) <= bodyHalfHeight(x) || isTail(x, y) || isFin(x, y);
}

QColor paintFish(const QcTextureSpec &spec, int x, int y, QColor color)
{
    if (!fishShape(spec, x, y)) {
        return clear();
    }
    if (onOutline(fishShape, spec, x, y)) {
        return scaled(spec.primary, outlineShade);
    }
    if (x == 11 && y == 7) {
        return QColor(24, 22, 26);
    }

    // Tail and fins a little darker, a gill line behind the head, the belly in the secondary colour.
    if (isTail(x, y) || isFin(x, y) || (x == 10 && y >= 7 && y <= 9)) {
        return scaled(color, 0.82);
    }
    const QColor body = y >= 9 ? varied(spec, spec.secondary, x, y, 3) : color;
    return scaled(body, roundLight(0.0, y - 8.0, 5.0));
}

// The tuber lying aslant, rising to the right; returns the distance from its centre, 1 on its edge.
double tuberDistance(const QcTextureSpec &spec, int x, int y)
{
    constexpr double turn = -0.45;
    const double dx = x - 8.0;
    const double dy = y - 8.5;
    const double along = (dx * std::cos(turn) + dy * std::sin(turn)) / 6.2;
    const double across = (dy * std::cos(turn) - dx * std::sin(turn)) / 3.9;
    const double angle = std::atan2(across, along);
    return std::hypot(along, across) / (1.0 + 0.06 * std::sin(3.0 * angle + static_cast<double>(spec.seed % 5)));
}

bool tuberShape(const QcTextureSpec &spec, int x, int y)
{
    return tuberDistance(spec, x, y) <= 1.0;
}

QColor paintTuber(const QcTextureSpec &spec, int x, int y, QColor color)
{
    if (!tuberShape(spec, x, y)) {
        return clear();
    }
    if (onOutline(tuberShape, spec, x, y)) {
        return scaled(spec.primary, outlineShade);
    }
    if (hashPixel(spec.seed + 11, x, y) % 9 == 0 && tuberDistance(spec, x, y) < 0.8) {
        return varied(spec, spec.secondary, x, y, 3);
    }
    return scaled(color, roundLight(x - 8.0, y - 8.5, 7.0));
}

bool eggShape(const QcTextureSpec &, int x, int y)
{
    const double dy = y - 8.5;
    // Narrower towards the top.
    const double halfWidth = 4.5 * (dy < 0.0 ? 1.0 + 0.16 * dy / 6.0 : 1.0);
    const double dx = (x - 7.5) / halfWidth;
    return dx * dx + (dy / 6.0) * (dy / 6.0) <= 1.0;
}

QColor paintEgg(const QcTextureSpec &spec, int x, int y, QColor color)
{
    if (!eggShape(spec, x, y)) {
        return clear();
    }
    if (onOutline(eggShape, spec, x, y)) {
        return scaled(spec.primary, 0.72);
    }
    if (std::hypot(x - 5.7, y - 5.9) < 1.2) {
        return scaled(spec.primary, 1.12);
    }
    if (hashPixel(spec.seed + 17, x, y) % 10 == 0) {
        return varied(spec, spec.secondary, x, y, 3);
    }
    return scaled(color, roundLight(x - 7.5, y - 8.5, 9.0));
}

constexpr std::array<std::pair<Pattern, Painter>, 6> painters = {{
    {Pattern::Steak, paintSteak},
    {Pattern::Chop, paintChop},
    {Pattern::Drumstick, paintDrumstick},
    {Pattern::Fish, paintFish},
    {Pattern::Tuber, paintTuber},
    {Pattern::Egg, paintEgg},
}};

} // namespace

QcTexturePaint::Painter qcFoodPatternPainter(QcTextureSpec::Pattern pattern)
{
    for (const auto &[candidate, painter] : painters) {
        if (candidate == pattern) {
            return painter;
        }
    }
    return nullptr;
}
