// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/textures/QcTextureKitchenPatterns.h"

#include <QColor>

#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <utility>

namespace {

using Pattern = QcTextureSpec::Pattern;
using namespace QcTexturePaint;

// The red of the berries on the cake and of its jam.
QColor berry()
{
    return QColor(196, 40, 48);
}

QColor paintCakeTop(const QcTextureSpec &spec, int x, int y, QColor color)
{
    // Frosting (primary) with a slightly darker rim and a few berries.
    if (x == 0 || y == 0 || x == size - 1 || y == size - 1) {
        return scaled(color, 0.9);
    }
    const bool dot = (x % 5 == 2 && y % 5 == 2) || (x % 5 == 4 && y % 5 == 0 && x > 2 && y > 2);
    return dot && hashPixel(spec.seed + 3, x, y) % 3 != 0 ? berry() : color;
}

QColor paintCakeSide(const QcTextureSpec &spec, int x, int y, QColor color)
{
    // The cake is half a block tall: the upper half of the texture stays clear. Frosting (primary)
    // in the top two rows dripping down here and there, sponge (secondary) with a line of jam below.
    if (y < size / 2) {
        return clear();
    }
    const bool drip = y == size / 2 + 2 && hashPixel(spec.seed + 5, x, 0) % 3 == 0;
    if (y < size / 2 + 2 || drip) {
        return color;
    }
    if (y == size / 2 + 5) {
        return varied(spec, berry(), x, y, 9);
    }
    return varied(spec, spec.secondary, x, y, 7);
}

QColor paintCakeItem(const QcTextureSpec &spec, int x, int y, QColor color)
{
    // A whole cake seen from the front and a little above: a frosted top ellipse over a sponge band.
    const double dx = (x - 7.5) / 6.5;
    const double topY = (y - 6.5) / 2.5;
    if (dx * dx + topY * topY <= 1.0) {
        return (x == 5 || x == 10) && y == 6 ? berry() : color;
    }
    if (std::abs(dx) <= 1.0 && y > 6 && y <= 12) {
        return y == 9 ? berry() : varied(spec, spec.secondary, x, y, 7);
    }
    return clear();
}

QColor paintCampfireItem(const QcTextureSpec &spec, int x, int y, QColor color)
{
    // Two crossed logs (primary, ends in secondary) under a flame.
    const double slope = (x - 7.5) * 0.35;
    const bool across = x >= 1 && x <= 14;
    const bool logA = across && std::abs(y - 12.0 - slope) < 0.8;
    const bool logB = across && std::abs(y - 12.0 + slope) < 0.8;
    if (logA || logB) {
        return x <= 1 || x >= 14 ? spec.secondary : color;
    }

    const double flameWidth = (y - 2) * 0.45;
    if (y >= 2 && y <= 11 && std::abs(x - 7.5) <= flameWidth) {
        const bool core = std::abs(x - 7.5) <= flameWidth * 0.45 && y >= 6;
        return core ? QColor(255, 226, 120) : QColor(240, 128, 36);
    }
    return clear();
}

QColor paintLilyPad(const QcTextureSpec &spec, int x, int y, QColor color)
{
    // A round leaf with a narrow notch towards one corner and veins from its middle.
    const double dx = x - 7.5;
    const double dy = y - 7.5;
    const double distance = std::sqrt(dx * dx + dy * dy);
    if (distance > 7.3) {
        return clear();
    }

    constexpr double notch = std::numbers::pi / 4.0;
    const double angle = std::atan2(dy, dx);
    if (distance > 1.0 && std::abs(angle - notch) < 0.22) {
        return clear();
    }
    const double spokes = std::fmod(angle + std::numbers::pi, std::numbers::pi / 4.0);
    const bool vein = distance > 1.5 && distance < 6.5 && (spokes < 0.12 || spokes > std::numbers::pi / 4.0 - 0.12);
    if (vein || distance > 6.6) {
        return varied(spec, spec.secondary, x, y, 3);
    }
    return color;
}

// The outside of the knobbly fruit at pixel (x, y), a round body with five low lobes: clear around
// it, its dark rim (secondary) at its edge; unset inside, where each fruit paints its own.
std::optional<QColor> fruitOutline(const QcTextureSpec &spec, int x, int y)
{
    const double dx = x - 7.5;
    const double dy = y - 8.0;
    const double radius = 5.8 + 0.3 * std::cos(5.0 * std::atan2(dy, dx) + 4.7);
    const double depth = radius - std::sqrt(dx * dx + dy * dy);
    if (depth < 0.0) {
        return clear();
    }
    if (depth < 1.0) {
        return varied(spec, spec.secondary, x, y, 3);
    }
    return std::nullopt;
}

// Whether pixel (x, y) lies on one of the fruit's pale knobs: unset off the knobs, otherwise
// whether it lies in the knob's light (its top left), so a knob reads round.
std::optional<bool> knobAt(int x, int y)
{
    static constexpr std::array<std::array<double, 2>, 6> knobs = {{{5.0, 5.5}, {9.5, 5.0}, {11.0, 9.0}, {7.5, 9.0}, {4.5, 10.0}, {8.5, 12.0}}};
    for (const auto &[cx, cy] : knobs) {
        const double dx = x - cx;
        const double dy = y - cy;
        if (dx * dx + dy * dy <= 1.7) {
            return dx + dy < -0.4;
        }
    }
    return std::nullopt;
}

QColor paintKnobbedFruit(const QcTextureSpec &spec, int x, int y, QColor color)
{
    // A knobbly round fruit (primary) with pale knobs, a dark rim (secondary) and shade towards
    // the bottom right.
    if (const std::optional<QColor> outline = fruitOutline(spec, x, y)) {
        return *outline;
    }
    const std::optional<bool> knobLit = knobAt(x, y);
    if (knobLit) {
        return scaled(color, *knobLit ? 1.5 : 1.28);
    }
    return scaled(color, 1.06 - 0.03 * (x + y - 16));
}

QColor paintPoppedFruit(const QcTextureSpec &spec, int x, int y, QColor color)
{
    // The knobbly fruit (primary) burst open in its middle: a pale inside behind a jagged dark rim
    // (secondary), the skin peeled back around it.
    if (const std::optional<QColor> outline = fruitOutline(spec, x, y)) {
        return *outline;
    }
    const double dx = (x - 7.5) / 3.2;
    const double dy = (y - 7.0) / 2.6;
    const double fromMiddle = std::sqrt(dx * dx + dy * dy) + 0.12 * noise(spec.seed + 9, x, y);
    if (fromMiddle < 0.75) {
        return scaled(QColor(236, 220, 214), 1.02 - 0.08 * (dx + dy));
    }
    if (fromMiddle < 1.05) {
        return varied(spec, spec.secondary, x, y, 5);
    }
    return scaled(color, fromMiddle < 1.4 ? 1.25 : 1.05 - 0.03 * (x + y - 16));
}

constexpr std::array<std::pair<Pattern, Painter>, 7> painters = {{
    {Pattern::CakeTop, paintCakeTop},
    {Pattern::CakeSide, paintCakeSide},
    {Pattern::CakeItem, paintCakeItem},
    {Pattern::CampfireItem, paintCampfireItem},
    {Pattern::LilyPad, paintLilyPad},
    {Pattern::KnobbedFruit, paintKnobbedFruit},
    {Pattern::PoppedFruit, paintPoppedFruit},
}};

} // namespace

QcTexturePaint::Painter qcKitchenPatternPainter(QcTextureSpec::Pattern pattern)
{
    for (const auto &[candidate, painter] : painters) {
        if (candidate == pattern) {
            return painter;
        }
    }
    return nullptr;
}
