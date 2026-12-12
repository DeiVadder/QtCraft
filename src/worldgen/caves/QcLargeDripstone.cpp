// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/caves/QcLargeDripstone.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>

namespace {

// The ranges of the role model's large_dripstone. \qcshared
constexpr double minHeightScale = 0.4;
constexpr double maxHeightScale = 2.0;
constexpr double minStalactiteBluntness = 0.3;
constexpr double maxStalactiteBluntness = 0.9;
constexpr double minStalagmiteBluntness = 0.4;
constexpr double maxStalagmiteBluntness = 1.0;
constexpr double maxWindSpeed = 0.3;
constexpr int minRadiusForWind = 4;
constexpr double minBluntnessForWind = 0.6;
// The share of the blocks of a column shortened a little, and to how much at least.
constexpr double shortenedShare = 0.2;
constexpr double shortestShare = 0.8;

// One column of large dripstone: its root at the rock, which way it points, its radius, the
// bluntness of its point and its height scale.
struct Spike
{
    QcBlockPos root;
    bool up = false;
    int radius = 0;
    double bluntness = 0.0;
    double scale = 0.0;
};

// The offset of a column bent by the wind: zero speed for none.
struct Wind
{
    int originY = 0;
    double x = 0.0;
    double z = 0.0;

    [[nodiscard]] QcBlockPos offset(QcBlockPos cell) const
    {
        const int below = originY - cell.y;
        return {cell.x + static_cast<int>(std::floor(x * below)), cell.y, cell.z + static_cast<int>(std::floor(z * below))};
    }
};

// The height of a column at `radius` from its middle (getDripstoneHeight of the role model).
double dripstoneHeight(double radius, double maxRadius, double scale, double minRadius)
{
    constexpr double shape = 0.384;
    const double at = std::max(radius, minRadius) / maxRadius * shape;
    const double height = scale * (0.75 * std::pow(at, 4.0 / 3.0) - std::pow(at, 2.0 / 3.0) - std::log(at) / 3.0);
    return std::max(height, 0.0) / shape * maxRadius;
}

int heightAt(const Spike &spike, double radius)
{
    return static_cast<int>(dripstoneHeight(radius, spike.radius, spike.scale, spike.bluntness));
}

// Whether a circle of `radius` around `centre` lies in rock (isCircleMostlyEmbeddedInStone).
bool embedded(const QcDripstoneCanvas &canvas, QcBlockPos centre, int radius)
{
    if (canvas.isFluidOrAir(centre)) {
        return false;
    }
    const double step = 6.0 / radius;
    const int count = static_cast<int>(std::ceil(2.0 * std::numbers::pi / step));
    for (int i = 0; i < count; ++i) {
        const double angle = i * step;
        const int dx = static_cast<int>(std::cos(angle) * radius);
        const int dz = static_cast<int>(std::sin(angle) * radius);
        if (canvas.isFluidOrAir(centre.offset(dx, 0, dz))) {
            return false;
        }
    }
    return true;
}

// The spike moved back into the rock, its radius halved where the rock is too narrow; none where
// it meets lava or finds no rock (moveBackUntilBaseIsInsideStoneAndShrinkRadiusIfNecessary).
std::optional<Spike> movedBack(const QcDripstoneCanvas &canvas, Spike spike, const Wind &wind)
{
    while (spike.radius > 1) {
        QcBlockPos cell = spike.root;
        const int steps = std::min(10, heightAt(spike, 0.0));
        for (int step = 0; step < steps; ++step) {
            if (canvas.isLava(cell)) {
                return std::nullopt;
            }
            if (embedded(canvas, wind.offset(cell), spike.radius)) {
                spike.root = cell;
                return spike;
            }
            cell = cell.offset(0, spike.up ? -1 : 1, 0);
        }
        spike.radius /= 2;
    }
    return std::nullopt;
}

void placeColumn(QcDripstoneCanvas &canvas, const Spike &spike, const Wind &wind, QcBlockPos start, int height)
{
    bool placed = false;
    const int limit = spike.up ? canvas.surface(start.x, start.z) : std::numeric_limits<int>::max();
    QcBlockPos cell = start;
    for (int step = 0; step < height && cell.y < limit; ++step) {
        const QcBlockPos at = wind.offset(cell);
        if (canvas.isFluidOrAir(at)) {
            placed = true;
            canvas.setDripstone(at);
        } else if (placed && canvas.isStone(at)) {
            break;
        }
        cell = cell.offset(0, spike.up ? 1 : -1, 0);
    }
}

void placeBlocks(QcDripstoneCanvas &canvas, const Spike &spike, const Wind &wind, QcFeatureRandom &random)
{
    for (int dx = -spike.radius; dx <= spike.radius; ++dx) {
        for (int dz = -spike.radius; dz <= spike.radius; ++dz) {
            const double distance = std::sqrt(static_cast<double>(dx * dx + dz * dz));
            if (distance > spike.radius) {
                continue;
            }
            int height = heightAt(spike, distance);
            if (height <= 0) {
                continue;
            }
            if (random.next() < shortenedShare) {
                height = static_cast<int>(height * random.uniform(shortestShare, 1.0));
            }
            placeColumn(canvas, spike, wind, spike.root.offset(dx, 0, dz), height);
        }
    }
}

// The wind of the two spikes: none unless both are wide and blunt enough.
Wind windFor(const Spike &stalactite, const Spike &stalagmite, int floor, QcFeatureRandom &random)
{
    const auto suitable = [](const Spike &spike) { return spike.radius >= minRadiusForWind && spike.bluntness >= minBluntnessForWind; };
    if (!suitable(stalactite) || !suitable(stalagmite)) {
        return {};
    }
    const double speed = random.uniform(0.0, maxWindSpeed);
    const double angle = random.uniform(0.0, std::numbers::pi);
    return {.originY = floor, .x = std::cos(angle) * speed, .z = std::sin(angle) * speed};
}

} // namespace

bool QcLargeDripstone::place(QcDripstoneCanvas &canvas, QcBlockPos origin, QcFeatureRandom &random)
{
    const std::optional<QcDripstoneCanvas::Column> column = canvas.scan(origin, searchRange, QcDripstoneCanvas::Edge::BaseOrLava);
    if (!column || !column->floor || !column->ceiling || *column->ceiling - *column->floor - 1 < 4) {
        return false;
    }
    const int caveHeight = *column->ceiling - *column->floor - 1;
    const int widest = std::clamp(static_cast<int>(caveHeight * radiusToHeight), minRadius, roleModelMaxRadius);
    const int radius = std::min(random.between(minRadius, widest), maxRadius);

    // The middle moves away from the chunk's edges so the column fits.
    const int x = std::clamp(origin.x, radius, QcWorld::chunkSize - 1 - radius);
    const int z = std::clamp(origin.z, radius, QcWorld::chunkSize - 1 - radius);
    if (!canvas.isOpen({x, origin.y, z})) {
        return false;
    }

    // The bluntness drawn before the height scale, as the role model's makeDripstone.
    const double hangingBluntness = random.uniform(minStalactiteBluntness, maxStalactiteBluntness);
    const Spike stalactite{.root = {x, *column->ceiling - 1, z}, .up = false, .radius = radius, .bluntness = hangingBluntness,
                           .scale = random.uniform(minHeightScale, maxHeightScale)};
    const double standingBluntness = random.uniform(minStalagmiteBluntness, maxStalagmiteBluntness);
    const Spike stalagmite{.root = {x, *column->floor + 1, z}, .up = true, .radius = radius, .bluntness = standingBluntness,
                           .scale = random.uniform(minHeightScale, maxHeightScale)};
    const Wind wind = windFor(stalactite, stalagmite, *column->floor, random);

    const std::optional<Spike> hanging = movedBack(canvas, stalactite, wind);
    const std::optional<Spike> standing = movedBack(canvas, stalagmite, wind);
    if (hanging) {
        placeBlocks(canvas, *hanging, wind, random);
    }
    if (standing) {
        placeBlocks(canvas, *standing, wind, random);
    }
    return hanging || standing;
}
