// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/textures/QcTextureMineralPatterns.h"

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

// Ore lies in a few clusters of a few nuggets each, as in a vein, not spread evenly.
constexpr int clusterCount = 3;
constexpr int nuggetsPerCluster = 4;

// How far `point` lies along the direction `turn` (radians) from `centre`: a face tilted that way.
double tiltOf(QPointF point, QPointF centre, double turn)
{
    const QPointF away = point - centre;
    return away.x() * std::cos(turn) + away.y() * std::sin(turn);
}

// A crystal of flat facets, each tilted its own way so the light differs from facet to facet;
// where facets meet, thin ridges catch the light, and finer steps cross the larger facets. Some
// facets are of the deeper tint (secondary).
Surface paintCrystalFacets(const QcTextureSpec &spec, QPointF point)
{
    const QPointF bent = warped(spec.seed + 2, point, 8.0, 0.7);
    const Cell facet = cellAt(spec.seed + 1, bent, {4, 4, 0.9, false});
    const Cell step = cellAt(spec.seed + 3, point, {8, 8, 0.85, false});

    const double tilt = 0.4 * tiltOf(bent, facet.centre, 2.0 * std::numbers::pi * unit(facet.id >> 4));
    const double ridge = 1.0 - smooth(0.0, 0.3, facet.edge);
    const double stair = 1.0 - smooth(0.0, 0.18, step.edge);
    const double height = tilt + 0.25 * stair + 0.35 * ridge;

    const QColor body = mixed(scaled(spec.primary, 0.84 + 0.32 * unit(facet.id)), spec.secondary, 0.6 * unit(facet.id >> 8));
    return {height, mixed(body, scaled(spec.primary, 1.4), std::max(0.5 * ridge, 0.12 * stair))};
}

// Rounded cobbles of different tones, domed from a dark mortar (secondary); a few are chipped.
Surface paintCobbles(const QcTextureSpec &spec, QPointF point)
{
    const Cell cobble = cellAt(spec.seed + 1, warped(spec.seed + 2, point, 8.0, 1.0), {4, 4, 0.8, false});
    const double rough = fractal(spec.seed + 3, point, 2.0, 3);
    const double dome = std::sqrt(smooth(0.0, 2.4, cobble.edge));
    const double mortar = 1.0 - smooth(0.3, 0.9, cobble.edge);
    const double chip = cobble.id % 5 == 0 ? smooth(0.3, 0.8, noise(spec.seed + 4, point, 2.0)) : 0.0;

    const double height = 1.5 * dome + 0.35 * rough - 0.7 * mortar - 0.5 * chip;
    const QColor stone = scaled(spec.primary, 0.8 + 0.34 * unit(cobble.id) + 0.16 * rough);
    return {height, mixed(stone, spec.secondary, 0.95 * mortar)};
}

// Slate: flat plates, each tilted a little, parted by thin straight cracks.
Surface slateAt(const QcTextureSpec &spec, QPointF point)
{
    const QPointF bent = warped(spec.seed + 2, point, 8.0, 1.2);
    const Cell plate = cellAt(spec.seed + 1, bent, {3, 3, 0.9, false});
    const double crack = 1.0 - smooth(0.04, 0.22, plate.edge);
    const double tilt = 0.1 * tiltOf(bent, plate.centre, 2.0 * std::numbers::pi * unit(plate.id >> 4));
    const double rough = fractal(spec.seed + 3, point, 2.0, 3);

    const double height = tilt + 0.35 * rough - 0.5 * crack;
    const QColor rock = scaled(spec.primary, 0.9 + 0.16 * unit(plate.id) + 0.16 * rough);
    return {height, mixed(rock, scaled(spec.primary, 0.6), 0.6 * crack)};
}

// How much ore lies at `point`: 0 in the rock, 1 in the middle of a nugget.
double nuggetAt(quint32 seed, QPointF point)
{
    const QPointF bent = warped(seed + 6, point, 4.0, 0.5);
    double ore = 0.0;
    for (int cluster = 0; cluster < clusterCount; ++cluster) {
        const QPointF centre = scattered(seed + 7, cluster);
        for (int index = 0; index < nuggetsPerCluster; ++index) {
            const quint32 id = QcTexturePaint::hashPixel(seed + 8, cluster, index);
            const double angle = 2.0 * std::numbers::pi * unit(id);
            const double reach = 1.6 * unit(id >> 8);
            const QPointF nugget = centre + QPointF(reach * std::cos(angle), reach * std::sin(angle));
            const double radius = 0.8 + 0.7 * unit(id >> 16);
            ore = std::max(ore, 1.0 - smooth(radius * 0.6, radius, length(wrappedOffset(bent, nugget))));
        }
    }
    return ore;
}

// Slate (primary) with nuggets of ore (secondary) standing out of it, their faces catching the
// light unevenly.
Surface paintEmbeddedOre(const QcTextureSpec &spec, QPointF point)
{
    const Surface rock = slateAt(spec, point);
    const double ore = nuggetAt(spec.seed, point);
    const double facet = noise(spec.seed + 9, point, 1.0);
    const QColor metal = scaled(spec.secondary, 0.85 + 0.3 * facet);
    return {rock.height * (1.0 - ore) + (1.4 + 0.3 * facet) * ore, mixed(rock.colour, metal, smooth(0.1, 0.6, ore))};
}

// A stone of small crystal grains, most in the body's tones, a few pale (secondary) or dark,
// with fine dark grain borders and a few pores.
Surface paintGranularStone(const QcTextureSpec &spec, QPointF point)
{
    const Cell grain = cellAt(spec.seed + 1, warped(spec.seed + 2, point, 4.0, 0.5), {13, 13, 0.9, false});
    const double kind = unit(grain.id);
    const QColor body = scaled(spec.primary, 0.92 + 0.16 * unit(grain.id >> 8));
    const QColor own = kind > 0.82 ? spec.secondary : (kind < 0.12 ? scaled(spec.primary, 0.72) : body);
    const double boundary = 1.0 - smooth(0.0, 0.12, grain.edge);
    const double cloud = fractal(spec.seed + 3, point, 8.0, 3);
    const Cell pit = cellAt(spec.seed + 4, point, {5, 5, 0.9, false});
    const double pore = pit.id % 7 == 0 ? 1.0 - smooth(0.25, 0.7, pit.distance) : 0.0;

    // Grains hardly stand out of the stone: the tone tells them, the relief comes from the clouds.
    const double height = 0.15 * smooth(0.0, 0.3, grain.edge) + 0.6 * cloud - 1.4 * pore + 0.1 * kind;
    return {height, mixed(scaled(own, 1.0 + 0.12 * cloud), scaled(spec.primary, 0.6), std::max(0.12 * boundary, 0.85 * pore))};
}

constexpr std::array<Entry, 4> surfaces = {{
    {Pattern::CrystalFacets, paintCrystalFacets},
    {Pattern::Cobbles, paintCobbles},
    {Pattern::EmbeddedOre, paintEmbeddedOre},
    {Pattern::GranularStone, paintGranularStone},
}};

} // namespace

std::span<const Entry> qcMineralSurfaces()
{
    return surfaces;
}
