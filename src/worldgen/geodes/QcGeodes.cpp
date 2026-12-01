// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/geodes/QcGeodes.h"

#include "common/blockrules/QcBuddingRules.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/core/QcWorldConstants.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

// The role model's amethyst_geode (GeodeConfiguration, Java 1.17 to 1.21): layer thicknesses,
// the crack and the chances.
constexpr double fillingLayer = 1.7;
constexpr double innerLayer = 2.2;
constexpr double middleLayer = 3.2;
constexpr double outerLayer = 4.2;
constexpr double crackChance = 0.95;
constexpr double baseCrackSize = 2.0;
constexpr int crackPointOffset = 2;
constexpr double placementChance = 0.35;
constexpr double buddingChance = 0.083;
constexpr int minWallDistance = 4;
constexpr int maxWallDistance = 6;
constexpr int minPoints = 3;
constexpr int maxPoints = 4;
constexpr int minPointOffset = 1;
constexpr int maxPointOffset = 2;
constexpr double noiseMultiplier = 0.05;
constexpr int invalidThreshold = 1;
// The noise of the role model has the scale 1/16 (NormalNoise, first octave -4).
constexpr double noiseScale = 16.0;
// Our gradient noise stays within about this bound.
constexpr double noiseBound = 1.1;
// The faces in the order of the role model's Direction.values(): down, up, north, south, west, east.
constexpr std::array<QcBlockFace, qcBlockFaceCount> budFaces{QcBlockFace::Down,  QcBlockFace::Up,   QcBlockFace::North,
                                                             QcBlockFace::South, QcBlockFace::West, QcBlockFace::East};

int cellIndex(int x, int y, int z)
{
    return (x * QcGeodes::Cells::size + y) * QcGeodes::Cells::size + z;
}

double inverseRoot(double value)
{
    return 1.0 / std::sqrt(value);
}

// The squared distance from the middle of the cell `cell` to `point`, as the role model's
// Vec3i.distSqr with the centre.
double distanceSquared(QcBlockPos cell, QcBlockPos point)
{
    const double dx = cell.x + 0.5 - point.x;
    const double dy = cell.y + 0.5 - point.y;
    const double dz = cell.z + 0.5 - point.z;
    return dx * dx + dy * dy + dz * dz;
}

} // namespace

// SplitMix64: the draws of one geode, in the order the role model draws them.
class QcGeodes::Random
{
public:
    explicit Random(quint64 seed)
        : m_state(seed)
    {
    }

    quint64 next()
    {
        m_state += 0x9E3779B97F4A7C15ULL;
        quint64 z = m_state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    double unit() { return static_cast<double>(next() >> 11) * 0x1.0p-53; }
    int between(int low, int high) { return low + static_cast<int>(unit() * (high - low + 1)); }

private:
    quint64 m_state = 0;
};

// The thresholds of the sum of inverse distances: a cell is hollow from `filling` on, amethyst
// from `inner`, calcite from `middle`, basalt from `outer`; the crack opens from `crack`.
struct QcGeodes::Layers
{
    double filling = 0.0;
    double inner = 0.0;
    double middle = 0.0;
    double outer = 0.0;
    double crack = 0.0;
    bool cracked = false;
};

QcBlockId QcGeodes::Cells::at(QcBlockPos at) const
{
    const int x = at.x - corner.x;
    const int y = at.y - corner.y;
    const int z = at.z - corner.z;
    if (x < 0 || y < 0 || z < 0 || x >= size || y >= size || z >= size) {
        return untouched;
    }
    return blocks.at(cellIndex(x, y, z));
}

void QcGeodes::Cells::set(QcBlockPos at, QcBlockId block)
{
    const int x = at.x - corner.x;
    const int y = at.y - corner.y;
    const int z = at.z - corner.z;
    if (x >= 0 && y >= 0 && z >= 0 && x < size && y < size && z < size) {
        blocks[cellIndex(x, y, z)] = block;
    }
}

QcGeodes::QcGeodes(const QcTerrainGenerator &terrain, const QcContentRegistry &content, quint64 seed)
    : m_terrain(terrain)
    , m_seed(qcMixSeed(seed, 1525))
    , m_noise(qcMixSeed(seed, 1526))
{
    const QcTerrainSettings &settings = content.worldgen().terrainSettings();
    const QcGeodeSettings &geodes = settings.geodes;
    const auto block = [&content](const QString &name) { return name.isEmpty() ? qcAirBlockId : content.blockId(name).value_or(qcAirBlockId); };
    m_outer = block(geodes.outer);
    m_middle = block(geodes.middle);
    m_inner = block(geodes.inner);
    m_budding = block(geodes.budding);
    m_bedrock = block(settings.bedrockBlock);
    m_bedrockLayers = settings.bedrockLayers;
    m_rarity = geodes.rarity;
    m_minY = geodes.minY;
    m_maxY = geodes.maxY;
    for (const QString &stage : geodes.buds) {
        std::array<QcBlockId, qcBlockFaceCount> faces{};
        bool known = true;
        for (std::size_t face = 0; face < qcAllBlockFaces.size(); ++face) {
            const std::optional<QcBlockId> bud = QcBuddingRules::budFacing(content, stage, qcAllBlockFaces[face]);
            known = known && bud.has_value();
            faces[face] = bud.value_or(qcAirBlockId);
        }
        if (known) {
            m_buds.append(faces);
        }
    }
}

std::optional<QcBlockPos> QcGeodes::originIn(QcChunkPos pos) const
{
    if (inner() == qcAirBlockId || qcPositionRandom(mixedSeed(), pos.x, 0, pos.z) * m_rarity >= 1.0) {
        return std::nullopt;
    }
    // A place in the chunk (the role model's in_square) at an even height (uniform).
    const auto within = [&](int salt, int count) { return static_cast<int>(qcPositionRandom(mixedSeed(), pos.x, salt, pos.z) * count); };
    return QcBlockPos{pos.x * QcWorld::chunkSize + within(1, QcWorld::chunkSize), m_minY + within(2, m_maxY - m_minY + 1),
                      pos.z * QcWorld::chunkSize + within(3, QcWorld::chunkSize)};
}

std::optional<QcGeodes::Cells> QcGeodes::geodeOf(QcChunkPos pos) const
{
    const std::optional<QcBlockPos> origin = originIn(pos);
    if (!origin) {
        return std::nullopt;
    }
    Random random(qcMixSeed(mixedSeed(), (static_cast<quint64>(static_cast<quint32>(pos.x)) << 32) | static_cast<quint32>(pos.z)));

    // GeodeFeature.place: the points, the layer thresholds and whether the shell cracks.
    const int count = random.between(minPoints, maxPoints);
    const double share = static_cast<double>(count) / maxWallDistance;
    Layers layers{.filling = inverseRoot(fillingLayer),
                  .inner = inverseRoot(innerLayer + share),
                  .middle = inverseRoot(middleLayer + share),
                  .outer = inverseRoot(outerLayer + share)};
    layers.crack = inverseRoot(baseCrackSize + random.unit() / 2.0 + (count > 3 ? share : 0.0));
    layers.cracked = random.unit() < crackChance;
    QList<std::pair<QcBlockPos, int>> points;
    int invalid = 0;
    for (int point = 0; point < count; ++point) {
        const int dx = random.between(minWallDistance, maxWallDistance);
        const int dy = random.between(minWallDistance, maxWallDistance);
        const int dz = random.between(minWallDistance, maxWallDistance);
        const QcBlockPos at = origin->offset(dx, dy, dz);
        if (ruledOut(at) && ++invalid > invalidThreshold) {
            return std::nullopt;
        }
        points.append({at, random.between(minPointOffset, maxPointOffset)});
    }

    // The crack: three points in a column on one of four sides.
    QList<QcBlockPos> cracks;
    if (layers.cracked) {
        const int side = random.between(0, 3);
        const int far = count * 2 + 1;
        const int dx = side == 0 || side == 2 ? far : 0;
        const int dz = side == 1 || side == 2 ? far : 0;
        cracks = {origin->offset(dx, 7, dz), origin->offset(dx, 5, dz), origin->offset(dx, 1, dz)};
    }
    return fill(*origin, points, cracks, layers, random);
}

QcGeodes::Cells QcGeodes::fill(QcBlockPos origin, const QList<std::pair<QcBlockPos, int>> &points, const QList<QcBlockPos> &cracks, const Layers &layers,
                               Random &random) const
{
    constexpr qsizetype area = static_cast<qsizetype>(Cells::size) * Cells::size;
    Cells cells{.corner = origin.offset(-reach, -reach, -reach), .blocks = QList<QcBlockId>(area * Cells::size, Cells::untouched)};
    QList<QcBlockPos> budding;
    QList<QcBlockPos> hollow;
    // The cells in the order of their index: x, then y, then z, as the draws of the role model.
    for (qsizetype index = 0; index < cells.blocks.size(); ++index) {
        const auto x = static_cast<int>(index / area);
        const auto y = static_cast<int>(index / Cells::size % Cells::size);
        const auto z = static_cast<int>(index % Cells::size);
        const QcBlockPos cell = cells.corner.offset(x, y, z);
        const Layer layer = layerAt(cell, points, cracks, layers);
        if (layer == Layer::Outside) {
            continue;
        }

        QcBlockId block = layer == Layer::Hollow ? qcAirBlockId : (layer == Layer::Middle ? m_middle : m_outer);
        if (layer == Layer::Inner) {
            // GeodeFeature: the alternate inner layer, and only its cells may get buds.
            const bool alternate = random.unit() < buddingChance;
            block = alternate && m_budding != qcAirBlockId ? m_budding : inner();
            if (alternate && random.unit() < placementChance) {
                budding.append(cell);
            }
        }
        if (layer == Layer::Hollow) {
            hollow.append(cell);
        }
        cells.set(cell, block);
    }

    const QList<QcBlockPos> leaks = leaksOf(cells, hollow);
    for (const QcBlockPos &leak : leaks) {
        cells.set(leak, m_outer);
    }
    const QList<QcPlacedBlock> buds = budsOf(cells, budding, random);
    for (const QcPlacedBlock &bud : buds) {
        cells.set(bud.pos, bud.block);
    }
    return cells;
}

QcGeodes::Layer QcGeodes::layerAt(QcBlockPos cell, const QList<std::pair<QcBlockPos, int>> &points, const QList<QcBlockPos> &cracks,
                                  const Layers &layers) const
{
    double sum = 0.0;
    for (const auto &[point, offset] : points) {
        sum += inverseRoot(distanceSquared(cell, point) + offset);
    }
    // Far outside even with the most noise: the cell stays.
    const double noiseLimit = noiseBound * noiseMultiplier * static_cast<double>(points.size());
    if (sum + noiseLimit < layers.outer) {
        return Layer::Outside;
    }

    const double noise = m_noise.noise3(cell.x / noiseScale, cell.y / noiseScale, cell.z / noiseScale) * noiseMultiplier;
    sum += noise * static_cast<double>(points.size());
    double crack = 0.0;
    for (const QcBlockPos &point : cracks) {
        crack += inverseRoot(distanceSquared(cell, point) + crackPointOffset) + noise;
    }
    return layerOf(sum, crack, layers);
}

QcGeodes::Layer QcGeodes::layerOf(double sum, double crack, const Layers &layers)
{
    if (sum < layers.outer) {
        return Layer::Outside;
    }
    if ((layers.cracked && crack >= layers.crack && sum < layers.filling) || sum >= layers.filling) {
        return Layer::Hollow;
    }
    if (sum >= layers.inner) {
        return Layer::Inner;
    }
    return sum >= layers.middle ? Layer::Middle : Layer::Outer;
}

QList<QcPlacedBlock> QcGeodes::budsOf(const Cells &cells, const QList<QcBlockPos> &budding, Random &random) const
{
    QList<QcPlacedBlock> placed;
    if (buds().isEmpty()) {
        return placed;
    }
    // A random stage into the first free cell around the budding block, as the role model; a cell
    // an earlier bud took is not free.
    for (const QcBlockPos &cell : budding) {
        const auto &stage = buds().at(static_cast<qsizetype>(random.unit() * static_cast<double>(buds().size())));
        for (const QcBlockFace face : budFaces) {
            const QcBlockPos target = qcNeighbour(cell, face);
            const bool taken = std::ranges::any_of(placed, [target](QcPlacedBlock bud) { return bud.pos == target; });
            if (cells.at(target) != qcAirBlockId || taken) {
                continue;
            }
            const auto index = static_cast<std::size_t>(std::ranges::find(qcAllBlockFaces, face) - qcAllBlockFaces.begin());
            placed.append({target, stage[index]});
            break;
        }
    }
    return placed;
}

QList<QcBlockPos> QcGeodes::leaksOf(const Cells &cells, const QList<QcBlockPos> &hollow) const
{
    QList<QcBlockPos> leaks;
    for (const QcBlockPos &cell : hollow) {
        const bool open = std::ranges::any_of(qcAllBlockFaces, [&](QcBlockFace face) {
            const QcBlockPos next = qcNeighbour(cell, face);
            return cells.at(next) == Cells::untouched && liquidAt(next);
        });
        if (open) {
            leaks.append(cell);
        }
    }
    return leaks;
}

bool QcGeodes::ruledOut(QcBlockPos at) const
{
    return at.y < m_bedrockLayers || liquidAt(at);
}

bool QcGeodes::liquidAt(QcBlockPos at) const
{
    if (at.y < 0 || at.y >= QcWorld::worldHeight) {
        return false;
    }
    const QcTerrainColumn column = m_terrain.column(at.x, at.z);
    // Above the ground the sea (air is no hindrance), in the rock a cave filled with liquid.
    if (at.y >= column.height) {
        return at.y < m_terrain.seaLevel();
    }
    if (!m_terrain.caves().isCave(at.x, at.y, at.z, column)) {
        return false;
    }
    const QcAquifers::Fill fill = m_terrain.caves().aquifers().at(at.x, at.y, at.z);
    return !fill.wall && fill.block != qcAirBlockId;
}

void QcGeodes::build(QcChunk &chunk) const
{
    if (!enabled()) {
        return;
    }
    const QcChunkPos pos = chunk.pos();
    const int baseX = pos.x * QcWorld::chunkSize;
    const int baseZ = pos.z * QcWorld::chunkSize;
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            const std::optional<Cells> geode = geodeOf({pos.x + dx, pos.z + dz});
            if (geode) {
                write(chunk, *geode, baseX, baseZ);
            }
        }
    }
}

void QcGeodes::write(QcChunk &chunk, const Cells &geode, int baseX, int baseZ) const
{
    // Only the cells inside the chunk and the world.
    const int fromX = std::max(geode.corner.x, baseX);
    const int toX = std::min(geode.corner.x + Cells::size, baseX + QcWorld::chunkSize);
    const int fromZ = std::max(geode.corner.z, baseZ);
    const int toZ = std::min(geode.corner.z + Cells::size, baseZ + QcWorld::chunkSize);
    for (int x = fromX; x < toX; ++x) {
        for (int z = fromZ; z < toZ; ++z) {
            writeColumn(chunk, geode, x - baseX, z - baseZ);
        }
    }
}

void QcGeodes::writeColumn(QcChunk &chunk, const Cells &geode, int x, int z) const
{
    // Bedrock stays (the role model's features_cannot_replace).
    const int worldX = chunk.pos().x * QcWorld::chunkSize + x;
    const int worldZ = chunk.pos().z * QcWorld::chunkSize + z;
    const int fromY = std::max(geode.corner.y, 0);
    const int toY = std::min(geode.corner.y + Cells::size, QcWorld::worldHeight);
    for (int y = fromY; y < toY; ++y) {
        const QcBlockId block = geode.at({worldX, y, worldZ});
        if (block != Cells::untouched && chunk.block(x, y, z) != m_bedrock) {
            chunk.setBlock(x, y, z, block);
        }
    }
}
