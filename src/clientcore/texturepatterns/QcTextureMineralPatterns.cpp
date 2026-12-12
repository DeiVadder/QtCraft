// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/texturepatterns/QcTextureMineralPatterns.h"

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
// Ore lies in a few clusters of a few nuggets each, as in a vein, not spread evenly.
constexpr int clusterCount = 3;
constexpr int nuggetsPerCluster = 4;
// Roots and the finer fibres hanging through rooted soil.
constexpr int rootCount = 4;
constexpr int fibreCount = 6;
// Layers of flakes on a face of slate.
constexpr int flakeLayers = 3;

// How far `point` lies along the direction `turn` (radians) from `centre`: a face tilted that way.
double tiltOf(QPointF point, QPointF centre, double turn)
{
    const QPointF away = point - centre;
    return away.x() * std::cos(turn) + away.y() * std::sin(turn);
}

// How much of a round dot of `radius` (pixels) lies at `point` in a cell of `grid`: 0 outside,
// 1 in its middle. Only every `every`-th cell holds a dot; the dots never reach their cell's border.
double dotAt(quint32 seed, QPointF point, const Grid &grid, quint32 every, double radius)
{
    const Cell cell = cellAt(seed, point, grid);
    if (cell.id % every != 0) {
        return 0.0;
    }
    const double size = std::min(radius * (0.6 + 0.6 * unit(cell.id >> 8)), cell.distance + cell.edge);
    return 1.0 - smooth(0.55 * size, size, cell.distance);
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

// Small round cobbles of different sizes and tones, domed out of a dark mortar (secondary); a
// cobble is round where its neighbours leave room and only flattened where they press on it.
Surface paintCobbles(const QcTextureSpec &spec, QPointF point)
{
    const Cell cobble = cellAt(spec.seed + 1, warped(spec.seed + 2, point, 8.0, 0.5), {6, 6, 0.7, false});
    const double radius = std::min(1.2 + 0.35 * unit(cobble.id >> 4), 0.95 * (cobble.distance + cobble.edge));
    const double across = std::min(cobble.distance / radius, 1.0);
    const double dome = std::sqrt(1.0 - across * across);
    const double rough = fractal(spec.seed + 3, point, 2.0, 3);
    const double mortar = 1.0 - smooth(0.0, 0.22, dome);

    const double height = 1.3 * dome + 0.25 * rough;
    const QColor stone = scaled(spec.primary, 0.78 + 0.36 * unit(cobble.id) + 0.12 * rough + 0.1 * dome);
    return {height, mixed(stone, spec.secondary, 0.92 * mortar)};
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

// A coarse stone of mixed grains, coloured more than raised: clouds of the body's tone with
// irregular pale grains (secondary), dark specks and a fine salt of bright ones, no cell borders.
Surface paintGranularStone(const QcTextureSpec &spec, QPointF point)
{
    const QPointF bent = warped(spec.seed + 5, point, 4.0, 0.5);
    const double cloud = fractal(spec.seed + 1, point, 4.0, 3);
    const double pale = smooth(0.3, 0.55, noise(spec.seed + 2, bent, 1.0));
    const double dark = smooth(0.4, 0.65, noise(spec.seed + 3, bent, 2.0)) * smooth(0.0, 0.3, noise(spec.seed + 4, point, 1.0));
    const double salt = dotAt(spec.seed + 6, point, {16, 16, 0.9, false}, 3, 0.3);

    const double height = 0.35 * cloud + 0.08 * pale - 0.1 * dark + 0.04 * salt;
    const QColor body = mixed(scaled(spec.primary, 0.9 + 0.14 * cloud), spec.secondary, 0.65 * pale);
    const QColor speckled = mixed(body, scaled(spec.primary, 0.4), 0.8 * dark);
    return {height, mixed(speckled, scaled(spec.secondary, 1.25), 0.5 * salt)};
}

// Ash stone: a soft clouded body full of small pores of different sizes, with a few fragments
// of another stone (secondary) set into it.
Surface paintPorousStone(const QcTextureSpec &spec, QPointF point)
{
    const double cloud = fractal(spec.seed + 1, point, 4.0, 3);
    const double large = dotAt(spec.seed + 2, point, {8, 8, 0.9, false}, 2, 0.6);
    const double pore = std::max(large, dotAt(spec.seed + 3, point, {13, 13, 0.9, false}, 2, 0.35));
    const double fragment = dotAt(spec.seed + 4, warped(spec.seed + 5, point, 4.0, 0.6), {5, 5, 0.8, false}, 4, 1.1);

    const double height = 0.45 * cloud - 1.5 * pore + 0.4 * fragment;
    const QColor body = mixed(scaled(spec.primary, 0.9 + 0.16 * cloud), spec.secondary, 0.8 * smooth(0.2, 0.7, fragment));
    return {height, mixed(body, scaled(spec.primary, 0.45), 0.85 * pore)};
}

// Fine crystalline stone: tiny grains of slightly different tones, each tilted its own way, some
// greyer (secondary), many glinting.
Surface paintCrystallineStone(const QcTextureSpec &spec, QPointF point)
{
    const Cell grain = cellAt(spec.seed + 1, point, {16, 16, 0.9, false});
    const double tilt = 0.15 * tiltOf(point, grain.centre, 2.0 * std::numbers::pi * unit(grain.id >> 4));
    const double glint = grain.id % 5 == 0 ? 1.0 - smooth(0.0, 0.4, grain.distance) : 0.0;
    const double cloud = fractal(spec.seed + 2, point, 8.0, 2);
    const double grey = smooth(0.5, 1.0, unit(grain.id >> 12)) * smooth(-0.2, 0.4, cloud);

    const double height = tilt + 0.2 * cloud;
    const QColor body = mixed(scaled(spec.primary, 0.92 + 0.12 * unit(grain.id) + 0.05 * cloud), spec.secondary, 0.6 * grey);
    return {height, mixed(body, QColor(255, 255, 255), 0.7 * glint)};
}

// Slate split along its cleavage: thin flat flakes in a few layers, each flake wider than tall
// and lying over the ones below where it is present, so the face steps up a little at the
// chipped edge of a flake; cracks (secondary) part the flakes of one layer.
Surface paintSlateFlakes(const QcTextureSpec &spec, QPointF point)
{
    int top = 0;
    Cell flake = cellAt(spec.seed + 2, warped(spec.seed + 1, point, 2.0, 0.35), {3, 5, 0.8, false});
    for (int layer = 1; layer < flakeLayers; ++layer) {
        const quint32 seed = spec.seed + 10 * static_cast<quint32>(layer);
        const QPointF chipped = warped(seed + 1, warped(seed + 3, point, 8.0, 1.2), 2.0, 0.35);
        const Cell above = cellAt(seed + 2, chipped, {3, 5, 0.8, false});
        if (unit(above.id >> 4) < 0.5) {
            top = layer;
            flake = above;
        }
    }
    const double rough = fractal(spec.seed + 4, point, 2.0, 3);
    const double tilt = 0.04 * tiltOf(point, flake.centre, 2.0 * std::numbers::pi * unit(flake.id >> 8));
    const double crack = 1.0 - smooth(0.03, 0.2, flake.edge);

    const double height = 0.3 * top + tilt + 0.12 * rough - 0.25 * crack;
    const QColor stone = scaled(spec.primary, 0.88 + 0.14 * unit(flake.id) + 0.08 * rough + 0.04 * top);
    return {height, mixed(stone, spec.secondary, 0.4 * crack)};
}

// How much of a strand lies at `point`: `count` strands hang down through the tile at places
// scattered by `seed`, wandering sideways and broken off here and there, about `width` thick.
double strandAt(quint32 seed, QPointF point, int count, double width)
{
    double strand = 0.0;
    for (int index = 0; index < count; ++index) {
        const double x = scattered(seed, index).x() + 1.4 * noise(seed + 1, QPointF(2.3 * index, point.y()), QSizeF(8.0, 4.0));
        const double across = std::abs(std::remainder(point.x() - x, tile));
        const double thick = width * (0.7 + 0.6 * unit(QcTexturePaint::hashPixel(seed + 2, index, 0)));
        // A strand breaks off and starts again further down instead of running through the tile.
        const double present = smooth(-0.45, -0.05, noise(seed + 3, QPointF(4.0 * index, point.y()), QSizeF(4.0, 8.0)));
        strand = std::max(strand, present * (1.0 - smooth(0.4 * thick, thick, across)));
    }
    return strand;
}

// Soil (primary) in crumbs with thin dark roots (secondary) and finer fibres hanging through it,
// sunk a little into the soil so their lit edge does not read as a crack.
Surface paintRootedSoil(const QcTextureSpec &spec, QPointF point)
{
    const double crumb = fractal(spec.seed + 1, point, 2.0, 3);
    const double clod = fractal(spec.seed + 2, point, 8.0, 2);
    const double root = strandAt(spec.seed + 3, point, rootCount, 0.42);
    const double fibre = strandAt(spec.seed + 7, point, fibreCount, 0.2);

    const double height = 0.35 * crumb + 0.3 * clod + 0.2 * root + 0.1 * fibre;
    const QColor soil = scaled(spec.primary, 0.85 + 0.2 * clod + 0.15 * crumb);
    return {height, mixed(soil, spec.secondary, std::max(0.85 * root, 0.6 * fibre))};
}

constexpr std::array<Entry, 8> surfaces = {{
    {Pattern::CrystalFacets, paintCrystalFacets},
    {Pattern::Cobbles, paintCobbles},
    {Pattern::EmbeddedOre, paintEmbeddedOre},
    {Pattern::GranularStone, paintGranularStone},
    {Pattern::PorousStone, paintPorousStone},
    {Pattern::CrystallineStone, paintCrystallineStone},
    {Pattern::SlateFlakes, paintSlateFlakes},
    {Pattern::RootedSoil, paintRootedSoil},
}};

} // namespace

std::span<const Entry> qcMineralSurfaces()
{
    return surfaces;
}
