// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/textures/QcTextureFinishPatterns.h"

#include "clientcore/textures/QcTextureField.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {

using namespace QcTextureField;
using Pattern = QcTextureSpec::Pattern;
using QcTexturePaint::scaled;
using QcTextureRelief::Entry;
using QcTextureRelief::Surface;

constexpr double tile = 16.0;
// The veins of a leaf repeat this many pixels along the midrib.
constexpr double veinPitch = 4.0;

// Wax: soft, evenly lit, with drips running down (narrow across, long downwards), paler on their
// ridges and with a deeper tint (secondary) in the runnels between them.
Surface paintWax(const QcTextureSpec &spec, QPointF point)
{
    const double drip = noise(spec.seed + 1, warped(spec.seed + 2, point, 8.0, 0.6), QSizeF(2.0, 8.0));
    const double cloud = fractal(spec.seed + 3, point, 4.0, 2);
    const double ridge = smooth(0.2, 0.8, drip);
    const double runnel = 1.0 - smooth(-0.7, 0.0, drip);

    const double height = 0.5 * drip + 0.2 * cloud;
    const QColor body = mixed(scaled(spec.primary, 1.0 + 0.06 * cloud), scaled(spec.primary, 1.12), 0.5 * ridge);
    return {height, mixed(body, spec.secondary, 0.35 * runnel)};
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

constexpr std::array<Entry, 3> surfaces = {{
    {Pattern::Wax, paintWax},
    {Pattern::LeafVeins, paintLeafVeins},
    {Pattern::BrushedMetal, paintBrushedMetal},
}};

} // namespace

std::span<const Entry> qcFinishSurfaces()
{
    return surfaces;
}
