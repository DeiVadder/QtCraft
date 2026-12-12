// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/texturepatterns/QcTextureEndPatterns.h"

#include "clientcore/textures/QcTextureField.h"

#include <algorithm>
#include <array>

namespace {

using namespace QcTextureField;
using Pattern = QcTextureSpec::Pattern;
using QcTexturePaint::scaled;
using QcTextureRelief::Entry;
using QcTextureRelief::Surface;

constexpr double tile = 16.0;

// Fleshy stem: muted flesh (primary) mottled with pale blotches (secondary) of many sizes and
// small pale flecks; between them dark veins wind in no direction and break off.
Surface paintMottledStem(const QcTextureSpec &spec, QPointF point)
{
    const Cell blotch = cellAt(spec.seed + 1, warped(spec.seed + 2, point, 8.0, 2.2), {4, 4, 0.95, false});
    const double radius = 1.6 + 1.4 * unit(blotch.id >> 4);
    const double pale = blotch.id % 4 == 0 ? 0.0 : 1.0 - smooth(0.45 * radius, radius, blotch.distance);
    const Cell small = cellAt(spec.seed + 3, warped(spec.seed + 4, point, 4.0, 0.9), {7, 7, 0.9, false});
    const double fleck = small.id % 4 == 0 ? 1.0 - smooth(0.15, 0.75, small.distance) : 0.0;

    const Cell vessel = cellAt(spec.seed + 5, warped(spec.seed + 6, point, 6.0, 1.8), {3, 3, 0.9, false});
    const double broken = smooth(-0.15, 0.3, noise(spec.seed + 7, point, 5.0));
    const double vein = (1.0 - smooth(0.05, 0.4, vessel.edge)) * broken * (1.0 - pale);
    const double cloud = fractal(spec.seed + 8, point, 6.0, 2);

    const double light = std::max(pale, 0.75 * fleck);
    const double height = 1.3 * light + 0.45 * cloud - 1.1 * vein;
    const QColor flesh = mixed(scaled(spec.primary, 0.92 + 0.18 * cloud), spec.secondary, 0.75 * light);
    return {height, mixed(flesh, scaled(spec.primary, 0.55), 0.8 * vein)};
}

// A bud of pale petals (primary) packed in cells, each domed and lightest in its middle, divided
// by thin lines (secondary) and darkening towards the rim of the face.
Surface paintPetalCells(const QcTextureSpec &spec, QPointF point)
{
    const Cell petal = cellAt(spec.seed + 1, warped(spec.seed + 2, point, 8.0, 1.4), {3, 3, 0.85, false});
    const double line = 1.0 - smooth(0.15, 0.65, petal.edge);
    const double dome = smooth(0.0, 2.2, petal.edge);
    const double toRim = std::min({point.x(), tile - point.x(), point.y(), tile - point.y()});
    const double rim = 1.0 - smooth(0.3, 2.6, toRim);
    const double grain = fractal(spec.seed + 3, point, 4.0, 2);

    const double height = 0.9 * dome + 0.2 * grain - 0.5 * rim;
    const QColor flesh = scaled(spec.primary, 0.9 + 0.06 * dome + 0.05 * grain + 0.06 * unit(petal.id));
    const QColor shaded = mixed(flesh, spec.secondary, 0.3 * (1.0 - dome));
    return {height, mixed(shaded, spec.secondary, std::max(0.85 * line, 0.75 * rim))};
}

constexpr std::array<Entry, 2> surfaces = {{
    {Pattern::MottledStem, paintMottledStem},
    {Pattern::PetalCells, paintPetalCells},
}};

} // namespace

std::span<const Entry> qcEndSurfaces()
{
    return surfaces;
}
