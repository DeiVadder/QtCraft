// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/terrain/QcCaveCarver.h"

#include "worldgen/terrain/QcTerrainColumnGrid.h"
#include "worldgen/terrain/QcTerrainDefinitions.h"
#include "worldgen/terrain/QcTerrainMath.h"

#include <algorithm>
#include <array>
#include <cmath>

using QcTerrainMath::smoothstep;

namespace {

constexpr double tunnelHorizontalScale = 56.0;
constexpr double tunnelVerticalScale = 36.0;
constexpr double cavernHorizontalScale = 90.0;
constexpr double cavernVerticalScale = 50.0;
// Tunnel width changes slowly along a tunnel: thin noodles to wide passages.
constexpr double tunnelWidthHorizontalScale = 96.0;
constexpr double tunnelWidthVerticalScale = 48.0;
// Size of the patches where caves may open to the surface.
constexpr double entranceScale = 80.0;
// Caverns stay deep underground.
constexpr int cavernMaxY = 50;
// Cave noise is evaluated on a lattice with this spacing and interpolated in between.
constexpr int caveLattice = 4;
constexpr int latticeColumns = QcWorld::chunkSize / caveLattice + 1;
constexpr int latticeRows = QcWorld::worldHeight / caveLattice + 1;

// Version 4 (decision E-1483): cheese caves larger than the caverns, up to just under the sea
// level, with pillars; noodles thin, where their toggle noise is positive.
constexpr double cheeseHorizontalScale = 120.0;
constexpr double cheeseVerticalScale = 44.0;
constexpr int cheeseMaxY = 58;
constexpr double cheeseThreshold = 0.28;
constexpr double pillarHorizontalScale = 14.0;
constexpr double pillarVerticalScale = 60.0;
constexpr double pillarThreshold = 0.55;
constexpr double noodleHorizontalScale = 48.0;
constexpr double noodleVerticalScale = 32.0;
constexpr double noodleToggleScale = 90.0;
constexpr double noodleThin = 0.03;
constexpr double noodleThick = 0.06;
constexpr int noodleMinY = 4;

// The cave fields, as indices into the field arrays. Up to version 3 the first four, from version
// 4 on all, the cavern field then being the cheese field.
constexpr int TunnelA = 0;
constexpr int TunnelB = 1;
constexpr int Cavern = 2;
constexpr int TunnelWidth = 3;
constexpr int Pillar = 4;
constexpr int NoodleA = 5;
constexpr int NoodleB = 6;
constexpr int NoodleToggle = 7;
constexpr int oldFieldCount = 4;
static_assert(NoodleToggle + 1 == QcCaveCarver::maxFields, "the lattice holds every cave field");

double trilinear(const std::array<double, 8> &corners, double fx, double fy, double fz)
{
    const double x00 = corners[0] + (corners[1] - corners[0]) * fx;
    const double x10 = corners[2] + (corners[3] - corners[2]) * fx;
    const double x01 = corners[4] + (corners[5] - corners[4]) * fx;
    const double x11 = corners[6] + (corners[7] - corners[6]) * fx;
    const double y0 = x00 + (x10 - x00) * fy;
    const double y1 = x01 + (x11 - x01) * fy;
    return y0 + (y1 - y0) * fz;
}

// The entrance threshold is the quantile of the entrance noise that gives the wanted share.
double entranceThreshold(const QcNoise &noise, double share)
{
    QList<double> samples;
    constexpr int grid = 64;
    samples.reserve(static_cast<qsizetype>(grid) * grid);
    for (int i = 0; i < grid; ++i) {
        for (int j = 0; j < grid; ++j) {
            samples.append(noise.noise2(i * 1.37, j * 1.37));
        }
    }

    std::ranges::sort(samples);
    const auto index = static_cast<qsizetype>((1.0 - share) * static_cast<double>(samples.size() - 1));
    return share >= 1.0 ? -2.0 : samples[std::clamp<qsizetype>(index, 0, samples.size() - 1)];
}

// Highest terrain column of the chunk.
int highestColumn(const QcTerrainColumnGrid &columns, int baseX, int baseZ)
{
    int maxHeight = 0;
    for (int lz = 0; lz < QcWorld::chunkSize; ++lz) {
        for (int lx = 0; lx < QcWorld::chunkSize; ++lx) {
            maxHeight = std::max(maxHeight, columns.at(baseX + lx, baseZ + lz).height);
        }
    }
    return maxHeight;
}

} // namespace

// `rows` points high; values ordered by field, z, x, y.
struct QcCaveCarver::Lattice
{
    int rows = 0;
    int fields = oldFieldCount;
    QList<double> values;

    qsizetype index(int field, int ix, int iy, int iz) const
    {
        return ((static_cast<qsizetype>(field) * latticeColumns + iz) * latticeColumns + ix) * rows + iy;
    }

    // The fields at a block of the chunk; the same corners and interpolation as isCave(), so both
    // agree.
    Fields at(int lx, int y, int lz) const
    {
        const int ix = lx / caveLattice;
        const int iy = y / caveLattice;
        const int iz = lz / caveLattice;
        const double fx = static_cast<double>(lx % caveLattice) / caveLattice;
        const double fy = static_cast<double>(y % caveLattice) / caveLattice;
        const double fz = static_cast<double>(lz % caveLattice) / caveLattice;
        Fields result{};
        for (int field = 0; field < fields; ++field) {
            std::array<double, 8> corners{};
            for (int corner = 0; corner < 8; ++corner) {
                corners[static_cast<std::size_t>(corner)] = values[index(field, ix + (corner & 1), iy + ((corner >> 1) & 1), iz + ((corner >> 2) & 1))];
            }
            result[static_cast<std::size_t>(field)] = trilinear(corners, fx, fy, fz);
        }
        return result;
    }
};

QcCaveCarver::QcCaveCarver(quint64 seed, const QcTerrainSettings &terrain, const QcTerrainDefinitions &definitions,
                           QcAquifers::SurfaceAt surfaceAt)
    : m_enabled(terrain.caves)
    , m_seaLevel(definitions.seaLevel)
    , m_bedrock(definitions.bedrock)
    , m_stone(definitions.stone)
    , m_tunnelWidth(terrain.caveTunnelWidth)
    , m_cavernThreshold(terrain.caveCavernThreshold)
    , m_liquid(definitions.caveLiquid)
    , m_liquidLevel(terrain.caveLiquidLevel)
    , m_roof(terrain.caveRoof)
    , m_tunnelNoiseA(qcMixSeed(seed, 5))
    , m_tunnelNoiseB(qcMixSeed(seed, 6))
    , m_cavernNoise(qcMixSeed(seed, 7))
    , m_tunnelWidthNoise(qcMixSeed(seed, 14))
    , m_entranceNoise(qcMixSeed(seed, 15))
    , m_cheeseNoise(qcMixSeed(seed, 1015))
    , m_pillarNoise(qcMixSeed(seed, 1016))
    , m_noodleNoiseA(qcMixSeed(seed, 1017))
    , m_noodleNoiseB(qcMixSeed(seed, 1018))
    , m_noodleToggleNoise(qcMixSeed(seed, 1019))
    , m_aquifers(seed, {.seaLevel = definitions.seaLevel, .water = definitions.water, .lava = definitions.caveLiquid, .lavaLevel = terrain.caveLiquidLevel},
                 std::move(surfaceAt))
{
    if (terrain.caveEntrances > 0.0) {
        m_entranceThreshold = entranceThreshold(m_entranceNoise, terrain.caveEntrances);
    }
}

int QcCaveCarver::fieldCount() const
{
    return m_noiseCaves ? maxFields : oldFieldCount;
}

double QcCaveCarver::density(int field, int x, int y, int z) const
{
    switch (field) {
    case TunnelA:
        return m_tunnelNoiseA.noise3(x / tunnelHorizontalScale, y / tunnelVerticalScale, z / tunnelHorizontalScale);
    case TunnelB:
        return m_tunnelNoiseB.noise3(x / tunnelHorizontalScale, y / tunnelVerticalScale, z / tunnelHorizontalScale);
    case TunnelWidth:
        return m_tunnelWidthNoise.noise3(x / tunnelWidthHorizontalScale, y / tunnelWidthVerticalScale, z / tunnelWidthHorizontalScale);
    case Pillar:
        return m_pillarNoise.noise3(x / pillarHorizontalScale, y / pillarVerticalScale, z / pillarHorizontalScale);
    case NoodleA:
        return m_noodleNoiseA.noise3(x / noodleHorizontalScale, y / noodleVerticalScale, z / noodleHorizontalScale);
    case NoodleB:
        return m_noodleNoiseB.noise3(x / noodleHorizontalScale, y / noodleVerticalScale, z / noodleHorizontalScale);
    case NoodleToggle:
        return m_noodleToggleNoise.noise3(x / noodleToggleScale, y / noodleToggleScale, z / noodleToggleScale);
    default:
        break;
    }
    if (m_noiseCaves) {
        return m_cheeseNoise.fractal3(x / cheeseHorizontalScale, y / cheeseVerticalScale, z / cheeseHorizontalScale, 2);
    }
    return m_cavernNoise.fractal3(x / cavernHorizontalScale, y / cavernVerticalScale, z / cavernHorizontalScale, 2);
}

bool QcCaveCarver::tunnel(const Fields &values) const
{
    // Tunnels: where two noise fields are both near zero, a winding line; its width follows a
    // third, slow field from thin noodles to wide passages.
    const double width = m_tunnelWidth * (0.45 + 1.1 * smoothstep(-0.35, 0.35, values[TunnelWidth]));
    return std::abs(values[TunnelA]) < width && std::abs(values[TunnelB]) < width;
}

bool QcCaveCarver::carves(const Fields &values, int y) const
{
    // Caverns with pillars, fading out above the bedrock and towards their upper limit.
    const double threshold = m_cavernThreshold + 0.35 * (1.0 - smoothstep(3.0, 12.0, y))
                             + 0.35 * smoothstep(cavernMaxY - 16.0, static_cast<double>(cavernMaxY), y);
    const bool cavern = y < cavernMaxY && values[Cavern] > threshold;
    return tunnel(values) || cavern;
}

bool QcCaveCarver::carvesNoise(const Fields &values, int y) const
{
    return noiseKind(values, y) != Kind::Rock;
}

QcCaveCarver::Kind QcCaveCarver::noiseKind(const Fields &values, int y) const
{
    if (tunnel(values)) {
        return Kind::Tunnel;
    }

    // Cheese caves: large open caverns, fading out above the bedrock and under the sea level;
    // pillars of rock stand where their noise is high.
    const double threshold = cheeseThreshold + 0.4 * (1.0 - smoothstep(3.0, 10.0, y))
                             + 0.4 * smoothstep(cheeseMaxY - 14.0, static_cast<double>(cheeseMaxY), y);
    if (y < cheeseMaxY && values[Cavern] > threshold && values[Pillar] < pillarThreshold) {
        return Kind::Cavern;
    }

    // Noodles: two fields near zero again, but thin and only where their toggle is on.
    const double thickness = noodleThin + (noodleThick - noodleThin) * smoothstep(-0.5, 0.5, values[TunnelWidth]);
    const bool noodle = y >= noodleMinY && values[NoodleToggle] > 0.0 && std::abs(values[NoodleA]) < thickness
                        && std::abs(values[NoodleB]) < thickness;
    return noodle ? Kind::Noodle : Kind::Rock;
}

QcCaveCarver::Kind QcCaveCarver::kindAt(int x, int y, int z) const
{
    const Fields values = fieldsAt(x, y, z);
    if (m_noiseCaves) {
        return noiseKind(values, y);
    }
    if (tunnel(values)) {
        return Kind::Tunnel;
    }
    return carves(values, y) ? Kind::Cavern : Kind::Rock;
}

int QcCaveCarver::topAt(int height, int x, int z) const
{
    // Keep a solid lid under seas, lakes and beaches so water never pours into caves.
    if (height <= m_seaLevel + 1) {
        return height - 6;
    }

    const bool entrance = m_entranceNoise.noise2(x / entranceScale, z / entranceScale) > m_entranceThreshold;
    return entrance ? height - 1 : height - 1 - m_roof;
}

QcCaveCarver::Fields QcCaveCarver::fieldsAt(int x, int y, int z) const
{
    const int lx = qcFloorDiv(x, caveLattice) * caveLattice;
    const int ly = qcFloorDiv(y, caveLattice) * caveLattice;
    const int lz = qcFloorDiv(z, caveLattice) * caveLattice;
    const double fx = static_cast<double>(x - lx) / caveLattice;
    const double fy = static_cast<double>(y - ly) / caveLattice;
    const double fz = static_cast<double>(z - lz) / caveLattice;
    Fields values{};
    for (int field = 0; field < fieldCount(); ++field) {
        std::array<double, 8> corners{};
        for (int corner = 0; corner < 8; ++corner) {
            corners[static_cast<std::size_t>(corner)] = density(field, lx + (corner & 1) * caveLattice, ly + ((corner >> 1) & 1) * caveLattice,
                                                   lz + ((corner >> 2) & 1) * caveLattice);
        }
        values[static_cast<std::size_t>(field)] = trilinear(corners, fx, fy, fz);
    }
    return values;
}

bool QcCaveCarver::isCave(int x, int y, int z, const QcTerrainColumn &column) const
{
    if (!m_enabled || y <= 0 || y > top(column, x, z)) {
        return false;
    }
    if (!m_noiseCaves) {
        return carves(fieldsAt(x, y, z), y);
    }
    if (!carvesNoise(fieldsAt(x, y, z), y)) {
        return false;
    }
    const QcAquifers::Fill fill = m_aquifers.at(x, y, z);
    return !fill.wall && (fill.block == qcAirBlockId || y <= m_liquidLevel || !spilled({x, y, z}));
}

bool QcCaveCarver::spilled(QcBlockPos at) const
{
    // The same test as sealLiquids(), from the noise alone.
    static constexpr std::array<std::array<int, 3>, 5> sides{{{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}}};
    return std::ranges::any_of(sides, [this, at](std::array<int, 3> side) {
        const QcBlockPos next{at.x + side[0], at.y + side[1], at.z + side[2]};
        if (next.y <= 0 || next.y > topAt(m_aquifers.surfaceAt(next.x, next.z), next.x, next.z) || !carvesNoise(fieldsAt(next.x, next.y, next.z), next.y)) {
            return false;
        }
        const QcAquifers::Fill fill = m_aquifers.at(next.x, next.y, next.z);
        return !fill.wall && fill.block == qcAirBlockId;
    });
}

QcCaveCarver::Lattice QcCaveCarver::lattice(QcChunkPos pos, int rows) const
{
    const int baseX = pos.x * QcWorld::chunkSize;
    const int baseZ = pos.z * QcWorld::chunkSize;
    Lattice lattice;
    lattice.rows = rows;
    lattice.fields = fieldCount();
    lattice.values.resize(static_cast<qsizetype>(lattice.fields) * latticeColumns * latticeColumns * rows);
    for (qsizetype i = 0; i < lattice.values.size(); ++i) {
        const int iy = static_cast<int>(i % rows);
        const int ix = static_cast<int>(i / rows % latticeColumns);
        const int iz = static_cast<int>(i / rows / latticeColumns % latticeColumns);
        const int field = static_cast<int>(i / rows / latticeColumns / latticeColumns);
        lattice.values[i] = density(field, baseX + ix * caveLattice, iy * caveLattice, baseZ + iz * caveLattice);
    }
    return lattice;
}

void QcCaveCarver::carveColumn(QcChunk &chunk, const Lattice &lattice, QcBlockPos columnTop) const
{
    for (int y = 1; y <= columnTop.y; ++y) {
        if (carves(lattice.at(columnTop.x, y, columnTop.z), y) && chunk.block(columnTop.x, y, columnTop.z) != m_bedrock) {
            // Deep down the caves hold lava lakes.
            chunk.setBlock(columnTop.x, y, columnTop.z, y <= m_liquidLevel ? m_liquid : qcAirBlockId);
        }
    }
}

void QcCaveCarver::carveNoiseColumn(QcChunk &chunk, const Lattice &lattice, const QcAquifers::Near &aquifers, QcBlockPos columnTop) const
{
    const int x = chunk.pos().x * QcWorld::chunkSize + columnTop.x;
    const int z = chunk.pos().z * QcWorld::chunkSize + columnTop.z;
    for (int y = 1; y <= columnTop.y; ++y) {
        if (!carvesNoise(lattice.at(columnTop.x, y, columnTop.z), y) || chunk.block(columnTop.x, y, columnTop.z) == m_bedrock) {
            continue;
        }
        if (const QcAquifers::Fill fill = aquifers.at(x, y, z); !fill.wall) {
            chunk.setBlock(columnTop.x, y, columnTop.z, fill.block);
        }
    }
}

void QcCaveCarver::carve(QcChunk &chunk, const QcTerrainColumnGrid &columns) const
{
    if (!m_enabled) {
        return;
    }

    const int baseX = chunk.pos().x * QcWorld::chunkSize;
    const int baseZ = chunk.pos().z * QcWorld::chunkSize;
    const int highest = highestColumn(columns, baseX, baseZ);
    const Lattice values = lattice(chunk.pos(), std::min(latticeRows, highest / caveLattice + 2));
    const std::optional<QcAquifers::Near> aquifers = m_noiseCaves ? std::optional(m_aquifers.near(chunk.pos(), highest)) : std::nullopt;
    for (int lz = 0; lz < QcWorld::chunkSize; ++lz) {
        for (int lx = 0; lx < QcWorld::chunkSize; ++lx) {
            const QcBlockPos columnTop{lx, top(columns.at(baseX + lx, baseZ + lz), baseX + lx, baseZ + lz), lz};
            if (aquifers) {
                carveNoiseColumn(chunk, values, *aquifers, columnTop);
            } else {
                carveColumn(chunk, values, columnTop);
            }
        }
    }
    if (aquifers) {
        sealLiquids(chunk, columns, *aquifers);
    }
}

bool QcCaveCarver::openAt(const QcChunk &chunk, const QcTerrainColumnGrid &columns, const QcAquifers::Near &aquifers, QcBlockPos at) const
{
    if (at.y <= 0 || at.y > top(columns.at(at.x, at.z), at.x, at.z)) {
        return false;
    }
    const int lx = at.x - chunk.pos().x * QcWorld::chunkSize;
    const int lz = at.z - chunk.pos().z * QcWorld::chunkSize;
    if (lx >= 0 && lx < QcWorld::chunkSize && lz >= 0 && lz < QcWorld::chunkSize) {
        return chunk.block(lx, at.y, lz) == qcAirBlockId;
    }

    // Beside the chunk: what its own carving puts there.
    if (!carvesNoise(fieldsAt(at.x, at.y, at.z), at.y)) {
        return false;
    }
    const QcAquifers::Fill fill = aquifers.at(at.x, at.y, at.z);
    return !fill.wall && fill.block == qcAirBlockId;
}

void QcCaveCarver::sealLiquids(QcChunk &chunk, const QcTerrainColumnGrid &columns, const QcAquifers::Near &aquifers) const
{
    for (int lz = 0; lz < QcWorld::chunkSize; ++lz) {
        for (int lx = 0; lx < QcWorld::chunkSize; ++lx) {
            sealColumn(chunk, columns, aquifers, lx, lz);
        }
    }
}

void QcCaveCarver::sealColumn(QcChunk &chunk, const QcTerrainColumnGrid &columns, const QcAquifers::Near &aquifers, int localX,
                              int localZ) const
{
    const QcAquifers::Settings &liquids = m_aquifers.settings();
    const int x = chunk.pos().x * QcWorld::chunkSize + localX;
    const int z = chunk.pos().z * QcWorld::chunkSize + localZ;
    static constexpr std::array<std::array<int, 3>, 5> sides{{{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}}};
    const int columnTop = top(columns.at(x, z), x, z);
    for (int y = m_liquidLevel + 1; y <= columnTop; ++y) {
        const QcBlockId block = chunk.block(localX, y, localZ);
        if (block != liquids.water && block != liquids.lava) {
            continue;
        }

        // The rock comes back as the rock below, else as stone (the deep rock follows the caves
        // and turns it into deepslate where it lies in the layer).
        const bool spills = std::ranges::any_of(sides, [&](std::array<int, 3> side) {
            return openAt(chunk, columns, aquifers, {x + side[0], y + side[1], z + side[2]});
        });
        if (spills) {
            const QcBlockId below = chunk.block(localX, y - 1, localZ);
            const bool solid = below != qcAirBlockId && below != liquids.water && below != liquids.lava;
            chunk.setBlock(localX, y, localZ, solid ? below : m_stone);
        }
    }
}
