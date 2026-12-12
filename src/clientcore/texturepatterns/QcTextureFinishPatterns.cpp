// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/texturepatterns/QcTextureFinishPatterns.h"

#include "clientcore/textures/QcTextureField.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace {

using namespace QcTextureField;
using Pattern = QcTextureSpec::Pattern;
using QcTexturePaint::scaled;
using QcTextureRelief::Entry;
using QcTextureRelief::Surface;

constexpr double tile = 16.0;
// The veins of a leaf repeat this many pixels along the midrib.
constexpr double veinPitch = 4.0;
// Bubbles in a tile of honey, drips from the top of a candle.
constexpr int bubbleCount = 9;
constexpr int dripCount = 4;
// The white of a flame's core, a bubble's glint and a rod's sheen.
const QColor white(255, 250, 236);

// Wax: smooth and evenly lit, with faint lengthwise streaks; from a thin rim of molten wax along
// the top, round-ended drips of different lengths run down, raised and a little paler, with a
// soft shade (secondary) under their ends.
Surface paintWax(const QcTextureSpec &spec, QPointF point)
{
    const double cloud = fractal(spec.seed + 3, point, 8.0, 2);
    const double streak = noise(spec.seed + 2, point, QSizeF(4.0, 8.0));
    double drip = (1.0 - smooth(0.6, 1.2, point.y())) * smooth(0.0, 0.4, point.y());
    double shade = 0.0;
    for (int index = 0; index < dripCount; ++index) {
        const quint32 id = QcTexturePaint::hashPixel(spec.seed + 1, index, 0);
        const double width = 0.8 + 0.5 * unit(id);
        const double end = 1.2 + 2.6 * unit(id >> 8);
        const double across = std::abs(std::remainder(point.x() - scattered(spec.seed + 4, index).x(), tile));
        const double along = std::max(0.0, point.y() - end);
        const double reach = length(QPointF(across, along)) / width;
        drip = std::max(drip, (1.0 - smooth(0.6, 1.0, reach)) * smooth(0.0, 0.4, point.y()));
        shade = std::max(shade, smooth(0.9, 1.1, reach) * (1.0 - smooth(1.1, 1.8, reach)) * smooth(end - 0.5, end, point.y()));
    }

    const double height = 0.3 * drip + 0.08 * cloud + 0.04 * streak;
    const QColor body = mixed(scaled(spec.primary, 1.0 + 0.04 * cloud + 0.02 * streak), scaled(spec.primary, 1.1), 0.5 * drip);
    return {height, mixed(body, spec.secondary, 0.3 * shade)};
}

// A leaf: a raised midrib down the middle of the tile and paler veins slanting up from it in
// chevrons, the blade between them puckered, with darker patches (secondary).
Surface paintLeafVeins(const QcTextureSpec &spec, QPointF point)
{
    const QPointF bent = warped(spec.seed + 1, point, 8.0, 0.6);
    const double across = std::abs(std::remainder(bent.x() - 0.5 * tile, tile));
    const double phase = (0.5 * across + bent.y()) / veinPitch;
    const double vein = 1.0 - smooth(0.0, 0.12, std::abs(phase - std::round(phase)));
    const double midrib = 1.0 - smooth(0.2, 0.6, across);
    const double cloud = fractal(spec.seed + 2, point, 4.0, 2);
    const double patch = smooth(0.2, 0.8, fractal(spec.seed + 3, point, 8.0, 2));

    const double height = 0.35 * cloud - 0.4 * vein + 0.5 * midrib;
    const QColor blade = mixed(scaled(spec.primary, 0.92 + 0.12 * cloud), spec.secondary, 0.45 * patch);
    return {height, mixed(blade, scaled(spec.primary, 1.2), std::max(0.6 * vein, 0.75 * midrib))};
}

// Metal brushed along its length: fine long streaks, a few shallow dents and tarnish
// (secondary) in clouds.
Surface paintBrushedMetal(const QcTextureSpec &spec, QPointF point)
{
    const double brush = noise(spec.seed + 1, point, QSizeF(0.5, 8.0));
    const double fine = noise(spec.seed + 2, point, QSizeF(0.25, 4.0));
    const double tarnish = smooth(0.0, 0.7, fractal(spec.seed + 3, point, 8.0, 3));
    const Cell dent = cellAt(spec.seed + 4, point, {4, 4, 0.9, false});
    const double hollow = dent.id % 6 == 0 ? 1.0 - smooth(0.2, 1.2, dent.distance) : 0.0;

    const double height = 0.12 * brush + 0.06 * fine - 0.8 * hollow;
    const QColor metal = scaled(spec.primary, 0.95 + 0.1 * brush + 0.05 * fine);
    return {height, mixed(metal, spec.secondary, 0.6 * tarnish)};
}

// A flame without relief: its heat falls off softly from a white core a little below the middle
// over its colour (primary) to a warm rim (secondary), taller than wide, flickering faintly.
Surface paintSoftFlame(const QcTextureSpec &spec, QPointF point)
{
    const QPointF away = wrappedOffset(QPointF(0.5 * tile, 0.58 * tile), point);
    const double stretch = away.y() < 0.0 ? 1.5 : 1.1;
    const double reach = length(QPointF(away.x() / 0.8, away.y() / stretch));
    const double heat = 1.0 - smooth(0.0, 7.0, reach) + 0.05 * fractal(spec.seed + 1, point, 4.0, 2);

    const QColor glow = mixed(spec.secondary, spec.primary, smooth(0.1, 0.55, heat));
    return {0.0, mixed(glow, white, smooth(0.6, 0.95, heat))};
}

// A smooth pale rod (primary) lit along its length: one soft bright sheen across the tile, the
// far side shaded towards the secondary colour, a faint lengthwise grain.
Surface paintGlowRod(const QcTextureSpec &spec, QPointF point)
{
    const double sheen = 0.5 + 0.5 * std::cos(2.0 * std::numbers::pi * (point.x() - 5.0) / tile);
    const double grain = noise(spec.seed + 1, point, QSizeF(2.0, 8.0));

    const double height = 0.15 * sheen;
    const QColor rod = mixed(scaled(spec.primary, 0.94 + 0.08 * sheen + 0.02 * grain), spec.secondary, 0.35 * (1.0 - sheen));
    return {height, mixed(rod, white, 0.3 * smooth(0.75, 1.0, sheen))};
}

// Clear amber: deep and pale clouds between the two colours, with bubbles of different sizes,
// each with a bright rim and a glint at its top left. Keeps the alpha of its colours (the only
// relief pattern that does): bubbles are a little clearer, rims and glints more solid.
Surface paintAmberBubbles(const QcTextureSpec &spec, QPointF point)
{
    const double cloud = fractal(spec.seed + 1, point, 8.0, 3);
    double bubble = 0.0;
    double rim = 0.0;
    double glint = 0.0;
    for (int index = 0; index < bubbleCount; ++index) {
        const double radius = 0.35 + 0.85 * unit(QcTexturePaint::hashPixel(spec.seed + 2, index, 0));
        const QPointF away = wrappedOffset(scattered(spec.seed + 3, index), point);
        const double reach = length(away) / radius;
        bubble = std::max(bubble, 1.0 - smooth(0.85, 1.0, reach));
        rim = std::max(rim, smooth(0.6, 0.9, reach) * (1.0 - smooth(0.9, 1.05, reach)));
        glint = std::max(glint, 1.0 - smooth(0.0, 0.3, length(away / radius + QPointF(0.4, 0.4))));
    }

    QColor amber = mixed(spec.primary, spec.secondary, 0.5 + 0.5 * cloud);
    amber = mixed(amber, scaled(spec.primary, 1.15), 0.35 * bubble);
    amber = mixed(amber, white, 0.2 * rim);
    amber = mixed(amber, white, 0.8 * glint);
    // Bubbles let more light through, rims and glints less; opaque colours stay opaque.
    const double through = (1.0 - spec.primary.alphaF()) * (1.0 + 0.5 * bubble) * (1.0 - 0.8 * std::max(rim, glint));
    amber.setAlphaF(static_cast<float>(std::clamp(1.0 - through, 0.0, 1.0)));
    return {0.25 * cloud + 0.4 * bubble, amber};
}

// A dark shell (primary) mottled in clouds, with speckles of the secondary colour and of a pale
// violet grey, and a faint sheen of the secondary colour where the clouds are pale.
Surface paintSpeckledShell(const QcTextureSpec &spec, QPointF point)
{
    const double cloud = fractal(spec.seed + 1, point, 4.0, 3);
    const Cell speck = cellAt(spec.seed + 2, point, {8, 8, 0.9, false});
    const double size = std::min(0.3 + 0.4 * unit(speck.id >> 8), speck.distance + speck.edge);
    const double dot = speck.id % 2 == 0 ? 1.0 - smooth(0.4 * size, size, speck.distance) : 0.0;
    const double sheen = smooth(0.0, 0.8, fractal(spec.seed + 3, point, 8.0, 2));

    const QColor mottled = scaled(spec.primary, 1.1 + 0.5 * cloud);
    const QColor shell = mixed(mottled, scaled(spec.secondary, 0.75), 0.4 * sheen);
    const QColor fleck = speck.id % 3 == 0 ? mixed(spec.secondary, white, 0.35) : scaled(spec.secondary, 0.8);
    return {0.2 * cloud + 0.3 * dot, mixed(shell, fleck, 0.9 * dot)};
}

constexpr std::array<Entry, 7> surfaces = {{
    {Pattern::Wax, paintWax},
    {Pattern::LeafVeins, paintLeafVeins},
    {Pattern::BrushedMetal, paintBrushedMetal},
    {Pattern::SoftFlame, paintSoftFlame},
    {Pattern::GlowRod, paintGlowRod},
    {Pattern::AmberBubbles, paintAmberBubbles},
    {Pattern::SpeckledShell, paintSpeckledShell},
}};

} // namespace

std::span<const Entry> qcFinishSurfaces()
{
    return surfaces;
}
