// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/textures/QcTextureCavePatterns.h"

#include <QColor>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

namespace {

using Pattern = QcTextureSpec::Pattern;
using namespace QcTexturePaint;

// The half width in pixels at the wide end and at the narrow end of each block of a spike, by
// its column of the canvas (tip, frustum, middle, base), as the collision boxes of the role model.
struct Taper
{
    double wide = 0.0;
    double narrow = 0.0;
};

constexpr std::array<Taper, 4> tapers = {{{3.2, 0.0}, {4.2, 3.0}, {5.2, 4.6}, {6.4, 5.4}}};
// The merged tip reaches the edge of its block with a small point.
constexpr Taper mergedTaper = {3.2, 0.9};

// How far a pixel is from the wide end of its block, 0 there and 1 at the narrow end: a block of
// row 0 points down, of row 1 up; an icon (no tile) shows the tip pointing up.
double towardsPoint(const QcTextureSpec &spec, int y)
{
    const bool up = !spec.tile || spec.tile->second == 1;
    return (up ? size - 1 - y : y) / static_cast<double>(size - 1);
}

QColor paintSpike(const QcTextureSpec &spec, int x, int y, QColor color, Taper taper)
{
    const double along = towardsPoint(spec, y);
    const double wobble = 0.35 * noise(spec.seed, 0, y / 3);
    const double half = taper.narrow + (taper.wide - taper.narrow) * std::pow(1.0 - along, taper.narrow == 0.0 ? 0.8 : 1.0);
    const double offset = x + 0.5 - size / 2.0 - wobble;
    if (std::abs(offset) > half || half < 0.3) {
        return clear();
    }

    // Grooves running along the spike, darker at its sides as on a round body.
    const double across = offset / std::max(half, 0.5);
    const bool groove = noise(spec.seed + 7, x, 0) > 0.45 || std::abs(across) > 0.82;
    const QColor body = groove ? varied(spec, spec.secondary, x, y, 3) : color;
    return scaled(body, 1.08 - 0.28 * across * across);
}

QColor paintDripstoneSpike(const QcTextureSpec &spec, int x, int y, QColor color)
{
    const std::size_t column = spec.tile ? static_cast<std::size_t>(spec.tile->first) : 0;
    return paintSpike(spec, x, y, color, tapers.at(std::min(column, tapers.size() - 1)));
}

QColor paintDripstoneMerge(const QcTextureSpec &spec, int x, int y, QColor color)
{
    return paintSpike(spec, x, y, color, mergedTaper);
}

constexpr std::array<std::pair<Pattern, Painter>, 2> painters = {{
    {Pattern::DripstoneSpike, paintDripstoneSpike},
    {Pattern::DripstoneMerge, paintDripstoneMerge},
}};

} // namespace

QcTexturePaint::Painter qcCavePatternPainter(QcTextureSpec::Pattern pattern)
{
    for (const auto &[candidate, painter] : painters) {
        if (candidate == pattern) {
            return painter;
        }
    }
    return nullptr;
}
