// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/terrain/QcDeepRock.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/core/QcIntMath.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {

// Vein fields on a lattice of this spacing, interpolated in between (as the caves).
constexpr int veinLattice = 4;
constexpr int latticeColumns = QcWorld::chunkSize / veinLattice + 1;
// Noise scales: the toggle about 170 blocks across, the ribbons and gaps a few blocks wide
// (decision E-1485).
constexpr double toggleScale = 170.0;
constexpr double ridgeScale = 32.0;
constexpr double gapScale = 16.0;
// Our gradient noise spreads about half as wide as the reference's normal noise: the toggle and
// the gaps doubled, so their thresholds keep their meaning; the ridges as they are, which makes
// the ribbons about twice as thick as in the reference for our halved heights (decision E-1485).
constexpr double wideAmplitude = 2.0;
// The reference's thresholds; its edge of 20 blocks at half the height (decision E-1480).
constexpr double toggleThreshold = 0.4;
constexpr double edgeBlocks = 10.0;
constexpr double solidness = 0.7;
constexpr double ridgeWidth = 0.08;
constexpr double rawChance = 0.02;

constexpr int Toggle = 0;
constexpr int RidgeA = 1;
constexpr int RidgeB = 2;
constexpr int Gap = 3;
constexpr int fieldCount = 4;
using Fields = std::array<double, fieldCount>;

// Trilinear interpolation between the eight lattice values `value(dx, dy, dz)`.
template<typename Value>
double interpolated(const Value &value, double fx, double fy, double fz)
{
    const double x00 = std::lerp(value(0, 0, 0), value(1, 0, 0), fx);
    const double x10 = std::lerp(value(0, 1, 0), value(1, 1, 0), fx);
    const double x01 = std::lerp(value(0, 0, 1), value(1, 0, 1), fx);
    const double x11 = std::lerp(value(0, 1, 1), value(1, 1, 1), fx);
    return std::lerp(std::lerp(x00, x10, fy), std::lerp(x01, x11, fy), fz);
}

double clampedMap(double value, double fromLow, double fromHigh, double toLow, double toHigh)
{
    const double t = std::clamp((value - fromLow) / (fromHigh - fromLow), 0.0, 1.0);
    return toLow + t * (toHigh - toLow);
}

} // namespace

// `rows` points high from y 0; values ordered by field, z, x, y.
struct QcDeepRock::Lattice
{
    int rows = 0;
    QList<double> values;

    double at(int field, int lx, int y, int lz) const
    {
        const int ix = lx / veinLattice;
        const int iy = y / veinLattice;
        const int iz = lz / veinLattice;
        const auto value = [&](int dx, int dy, int dz) {
            return values[((static_cast<qsizetype>(field) * latticeColumns + iz + dz) * latticeColumns + ix + dx) * rows + iy + dy];
        };
        return interpolated(value, static_cast<double>(lx % veinLattice) / veinLattice, static_cast<double>(y % veinLattice) / veinLattice,
                            static_cast<double>(lz % veinLattice) / veinLattice);
    }
};

QcDeepRock::QcDeepRock(const QcContentRegistry &content, QcBlockId stone, quint64 seed)
    : m_seed(qcMixSeed(seed, 1020))
    , m_stone(stone)
    , m_toggle(qcMixSeed(seed, 1021))
    , m_ridgeA(qcMixSeed(seed, 1022))
    , m_ridgeB(qcMixSeed(seed, 1023))
    , m_gap(qcMixSeed(seed, 1024))
{
    const QcTerrainSettings &terrain = content.worldgen().terrainSettings();
    m_deepslate = content.blockId(terrain.deepslate.block).value_or(qcAirBlockId);
    m_top = terrain.deepslate.top;
    m_full = terrain.deepslate.full;
    m_positive = veinOf(content, terrain.positiveVeins);
    m_negative = veinOf(content, terrain.negativeVeins);
}

QcDeepRock::Vein QcDeepRock::veinOf(const QcContentRegistry &content, const QcOreVeinSettings &settings)
{
    const auto block = [&content](const QString &name) { return name.isEmpty() ? qcAirBlockId : content.blockId(name).value_or(qcAirBlockId); };
    Vein vein{.ore = block(settings.ore), .deepslateOre = block(settings.deepslateOre), .raw = block(settings.raw), .filler = block(settings.filler)};
    if (vein.ore != qcAirBlockId && vein.filler != qcAirBlockId) {
        vein.minY = settings.minY;
        vein.maxY = settings.maxY;
    }
    return vein;
}

void QcDeepRock::build(QcChunk &chunk) const
{
    if (!m_enabled) {
        return;
    }
    layer(chunk);
    lay(chunk);
}

void QcDeepRock::layer(QcChunk &chunk) const
{
    if (m_deepslate == qcAirBlockId) {
        return;
    }

    for (int y = 0; y < m_top; ++y) {
        layerSlice(chunk, y);
    }
}

void QcDeepRock::layerSlice(QcChunk &chunk, int y) const
{
    const int baseX = chunk.pos().x * QcWorld::chunkSize;
    const int baseZ = chunk.pos().z * QcWorld::chunkSize;

    // From the full height down all of it, above that thinning out linearly to the top.
    const double share = y <= m_full ? 1.0 : static_cast<double>(m_top - y) / (m_top - m_full);
    for (int lz = 0; lz < QcWorld::chunkSize; ++lz) {
        for (int lx = 0; lx < QcWorld::chunkSize; ++lx) {
            if (chunk.block(lx, y, lz) == m_stone && (share >= 1.0 || qcPositionRandom(m_seed, baseX + lx, y, baseZ + lz) < share)) {
                chunk.setBlock(lx, y, lz, m_deepslate);
            }
        }
    }
}

double QcDeepRock::noiseAt(int field, int x, int y, int z) const
{
    const std::array<const QcNoise *, fieldCount> noises{&m_toggle, &m_ridgeA, &m_ridgeB, &m_gap};
    static constexpr std::array<double, fieldCount> scales{toggleScale, ridgeScale, ridgeScale, gapScale};
    static constexpr std::array<double, fieldCount> amplitudes{wideAmplitude, 1.0, 1.0, wideAmplitude};
    const double scale = scales[static_cast<std::size_t>(field)];
    return amplitudes[static_cast<std::size_t>(field)] * noises[static_cast<std::size_t>(field)]->noise3(x / scale, y / scale, z / scale);
}

QcBlockId QcDeepRock::veinBlock(double toggle, double ridge, double gap, QcBlockPos at, QcBlockId rock) const
{
    const Vein &vein = toggle > 0.0 ? m_positive : m_negative;
    if (at.y < vein.minY || at.y > vein.maxY || (rock != m_stone && rock != m_deepslate)) {
        return qcAirBlockId;
    }

    // Thin out towards the band's ends, and only where the toggle is clearly on one side.
    const double edge = clampedMap(std::min(vein.maxY - at.y, at.y - vein.minY), 0.0, edgeBlocks, -0.2, 0.0);
    const double strength = std::abs(toggle);
    if (strength + edge < toggleThreshold || qcPositionRandom(m_seed + 1, at.x, at.y, at.z) > solidness || ridge >= ridgeWidth) {
        return qcAirBlockId;
    }

    const double richness = clampedMap(strength, 0.4, 0.6, 0.1, 0.3);
    if (qcPositionRandom(m_seed + 2, at.x, at.y, at.z) < richness && gap > -0.3) {
        if (qcPositionRandom(m_seed + 3, at.x, at.y, at.z) < rawChance && vein.raw != qcAirBlockId) {
            return vein.raw;
        }
        return rock == m_deepslate && vein.deepslateOre != qcAirBlockId ? vein.deepslateOre : vein.ore;
    }
    return vein.filler;
}

QcDeepRock::Lattice QcDeepRock::lattice(QcChunkPos pos, int top) const
{
    const int baseX = pos.x * QcWorld::chunkSize;
    const int baseZ = pos.z * QcWorld::chunkSize;
    Lattice lattice;
    lattice.rows = top / veinLattice + 2;
    lattice.values.resize(static_cast<qsizetype>(fieldCount) * latticeColumns * latticeColumns * lattice.rows);
    for (qsizetype i = 0; i < lattice.values.size(); ++i) {
        const int y = static_cast<int>(i % lattice.rows) * veinLattice;
        const int x = baseX + static_cast<int>(i / lattice.rows % latticeColumns) * veinLattice;
        const int z = baseZ + static_cast<int>(i / lattice.rows / latticeColumns % latticeColumns) * veinLattice;
        const int field = static_cast<int>(i / lattice.rows / latticeColumns / latticeColumns);
        lattice.values[i] = noiseAt(field, x, y, z);
    }
    return lattice;
}

void QcDeepRock::lay(QcChunk &chunk) const
{
    const int top = std::max(m_positive.maxY, m_negative.maxY);
    if (top < 0) {
        return;
    }

    const Lattice fields = lattice(chunk.pos(), top);
    const int bottom = std::max(1, std::min(m_positive.minY, m_negative.minY));
    for (int y = bottom; y <= top; ++y) {
        laySlice(chunk, fields, y);
    }
}

void QcDeepRock::laySlice(QcChunk &chunk, const Lattice &lattice, int y) const
{
    const int baseX = chunk.pos().x * QcWorld::chunkSize;
    const int baseZ = chunk.pos().z * QcWorld::chunkSize;
    for (int lz = 0; lz < QcWorld::chunkSize; ++lz) {
        for (int lx = 0; lx < QcWorld::chunkSize; ++lx) {
            // Most cells lie where the toggle is too weak for any vein: decided before the other
            // fields are interpolated.
            const double toggle = lattice.at(Toggle, lx, y, lz);
            if (std::abs(toggle) < toggleThreshold) {
                continue;
            }
            const double ridge = std::max(std::abs(lattice.at(RidgeA, lx, y, lz)), std::abs(lattice.at(RidgeB, lx, y, lz)));
            const QcBlockId block = veinBlock(toggle, ridge, lattice.at(Gap, lx, y, lz), {baseX + lx, y, baseZ + lz}, chunk.block(lx, y, lz));
            if (block != qcAirBlockId) {
                chunk.setBlock(lx, y, lz, block);
            }
        }
    }
}

QcBlockId QcDeepRock::veinBlockAt(int x, int y, int z, QcBlockId rock) const
{
    if (!m_enabled) {
        return qcAirBlockId;
    }

    // The same lattice and interpolation as lay().
    const int lx = qcFloorDiv(x, veinLattice) * veinLattice;
    const int ly = qcFloorDiv(y, veinLattice) * veinLattice;
    const int lz = qcFloorDiv(z, veinLattice) * veinLattice;
    Fields fields{};
    for (int field = 0; field < fieldCount; ++field) {
        const auto value = [&](int dx, int dy, int dz) { return noiseAt(field, lx + dx * veinLattice, ly + dy * veinLattice, lz + dz * veinLattice); };
        const double fx = static_cast<double>(x - lx) / veinLattice;
        const double fy = static_cast<double>(y - ly) / veinLattice;
        const double fz = static_cast<double>(z - lz) / veinLattice;
        fields[static_cast<std::size_t>(field)] = interpolated(value, fx, fy, fz);
    }
    const double ridge = std::max(std::abs(fields[RidgeA]), std::abs(fields[RidgeB]));
    return veinBlock(fields[Toggle], ridge, fields[Gap], {x, y, z}, rock);
}
