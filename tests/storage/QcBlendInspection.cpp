// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "storage/QcBlendInspection.h"

#include "common/geometry/QcBlockPos.h"
#include "worldgen/generators/QcWorldGenerator.h"

#include <QPainter>
#include <QSet>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

namespace {

using Column = QcBlendInspection::Column;

// The four neighbours of a column.
constexpr std::array<std::pair<int, int>, 4> neighbours{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};

// The column `x`, `z` (local) of the chunk `pos` in world coordinates.
Column worldColumn(QcChunkPos pos, int x, int z)
{
    return {pos.x * QcWorld::chunkSize + x, pos.z * QcWorld::chunkSize + z};
}

// The shape of the column `at` (world coordinates) of `shapes`; none outside them.
template<typename Shapes>
std::optional<QcColumnShape> shapeAt(const Shapes &shapes, Column at)
{
    const QcBlockPos pos{at.first, 0, at.second};
    const auto found = shapes.constFind(pos.chunk());
    return found == shapes.cend() ? std::nullopt : std::optional<QcColumnShape>{found->column(pos.localX(), pos.localZ())};
}

// The block at `at` of the chunk `pos` of `chunks`, the coordinates reaching one chunk beyond it;
// stone beyond the chunks, where nothing can be judged.
QcBlockId blockAround(const QcBlendInspection::Chunks &chunks, QcChunkPos pos, std::array<int, 3> at)
{
    const QcBlockPos world{pos.x * QcWorld::chunkSize + at[0], at[1], pos.z * QcWorld::chunkSize + at[2]};
    const auto found = chunks.constFind(world.chunk());
    return found == chunks.cend() ? QcBlockId{1} : (*found)->block(world.localX(), at[1], world.localZ());
}

// The colour of a column seen from above, lit from the north-west: `slope` is how much higher
// the ground lies than to the north-west.
QRgb colourOf(const QcColumnShape &shape, int slope)
{
    if (shape.water >= 0) {
        const int depth = std::clamp(shape.water - shape.ground, 0, 20);
        return qRgb(40, 90 - depth * 3, 220 - depth * 6);
    }
    const int light = std::clamp(60 + (shape.ground - 40) * 2 + slope * 12, 30, 250);
    return qRgb(light * 3 / 4, light, light / 2);
}

} // namespace

QcBlendInspection::QcBlendInspection(const Chunks &ring, const QcBlendField &field, Versions versions)
    : m_older(versions.older)
    , m_newer(versions.newer)
    , m_ring(ring)
{
    QcBlendSources sources;
    for (auto it = ring.cbegin(); it != ring.cend(); ++it) {
        m_olderChunks.insert(it.key(), m_older.generate(it.key()));
        m_newerChunks.insert(it.key(), m_newer.generate(it.key()));
        m_shapes.insert(it.key(), QcChunkShape(**it, m_older));
        m_olderShapes.insert(it.key(), QcChunkShape(*m_olderChunks.value(it.key()), m_older));
        m_newerShapes.insert(it.key(), QcChunkShape(*m_newerChunks.value(it.key()), m_newer));
        sources.insert(it.key(), {std::make_shared<const QcChunkShape>(*m_olderShapes.constFind(it.key())),
                                  std::make_shared<const QcChunkShape>(*m_newerShapes.constFind(it.key()))});
    }
    m_grid = std::make_unique<const QcBlendGrid>(field, sources, m_older.seaTop(), versions.seed);
    for (auto it = ring.cbegin(); it != ring.cend(); ++it) {
        inspectChunk(it.key(), field);
    }
    countNewFloating();
    m_findings.hardSeam = hardSeam();
    measureSteps(static_cast<int>(std::ceil(1.5 * m_findings.hardSeam / field.width())) + 3);
    countStrayWater();
}

QcBlendInspection::Loose QcBlendInspection::looseIn(const Chunks &chunks, QcChunkPos pos, const QcWorldGenerator &generator)
{
    static constexpr std::array<std::array<int, 3>, 6> steps{{{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}}};
    Loose loose;
    const QcChunk &chunk = **chunks.constFind(pos);
    const QcChunkShape shape(chunk, generator);
    for (int z = 0; z < QcWorld::chunkSize; ++z) {
        for (int x = 0; x < QcWorld::chunkSize; ++x) {
            for (int y = shape.column(x, z).ground + 1; y <= chunk.highestNonAir(x, z); ++y) {
                const QcBlockId block = chunk.block(x, y, z);
                if (block == qcAirBlockId) {
                    continue;
                }
                const auto open = [&](std::array<int, 3> step) {
                    const QcBlockId next = blockAround(chunks, pos, {x + step[0], y + step[1], z + step[2]});
                    return next == qcAirBlockId || generator.isWaterBlock(next);
                };
                if (generator.isWaterBlock(block)) {
                    const auto isAir = [&](std::array<int, 3> step) { return blockAround(chunks, pos, {x + step[0], y, z + step[2]}) == qcAirBlockId; };
                    if (std::ranges::any_of(std::array{steps[0], steps[1], steps[2], steps[3]}, isAir)) {
                        loose.walls.append(worldColumn(pos, x, z));
                    }
                } else if (y > shape.column(x, z).ground + 1 && std::ranges::all_of(steps, open)) {
                    const QcBlockPos at{pos.x * QcWorld::chunkSize + x, y, pos.z * QcWorld::chunkSize + z};
                    loose.floating.append({at, block, generator.isWaterBlock(chunk.block(x, y - 1, z))});
                }
            }
        }
    }
    return loose;
}

void QcBlendInspection::inspectChunk(QcChunkPos pos, const QcBlendField &field)
{
    const Loose loose = looseIn(m_ring, pos, m_older);
    const Loose olderLoose = looseIn(m_olderChunks, pos, m_older);
    const Loose newerLoose = looseIn(m_newerChunks, pos, m_newer);
    m_findings.floating += static_cast<int>(loose.floating.size());
    m_findings.waterWalls += static_cast<int>(loose.walls.size());
    m_floaters.append(loose.floating);
    for (const Floater &floater : olderLoose.floating) {
        m_olderFloating.insert(floater.at);
        m_onWater.insert(floater.onWater ? floater.block : qcAirBlockId);
    }
    for (const Floater &floater : newerLoose.floating) {
        m_newerFloating.insert(floater.at);
        m_onWater.insert(floater.onWater ? floater.block : qcAirBlockId);
    }
    for (const Column &column : loose.walls) {
        mark(column, WaterWall);
    }
    m_findings.floatingInVersions += static_cast<int>(olderLoose.floating.size() + newerLoose.floating.size());
    m_findings.waterWallsInVersions += static_cast<int>(olderLoose.walls.size() + newerLoose.walls.size());
    compareEnds(pos, field);
}

void QcBlendInspection::compareEnds(QcChunkPos pos, const QcBlendField &field)
{
    const QcBlendField::Shares shares = field.sharesIn(pos);
    for (int z = 0; z < QcWorld::chunkSize; ++z) {
        for (int x = 0; x < QcWorld::chunkSize; ++x) {
            const float share = shares[static_cast<std::size_t>(QcBlendField::columnIndex(x, z))];
            bool same = true;
            if (share < 0.003F) {
                ++m_findings.innerColumns;
                same = sameButSealed(pos, {x, z}, false);
                m_findings.innerDifferent += same ? 0 : 1;
            } else if (share > 0.997F) {
                ++m_findings.outerColumns;
                same = sameButSealed(pos, {x, z}, true);
                m_findings.outerDifferent += same ? 0 : 1;
            }
            if (!same) {
                mark(worldColumn(pos, x, z), EndDifferent);
            }
        }
    }
}

void QcBlendInspection::countNewFloating()
{
    for (const Floater &floater : std::as_const(m_floaters)) {
        const QcBlendGrid::Cell &cell = *m_grid->cell(floater.at.x, floater.at.z);
        // Copied with its column, or on the water like what floats there in a version.
        const bool copied = cell.whole && (cell.newerSurface ? m_newerFloating : m_olderFloating).contains(floater.at);
        const bool likeAVersion = floater.onWater && m_onWater.contains(floater.block);
        if (!copied && !likeAVersion) {
            ++m_findings.floatingNew;
            mark({floater.at.x, floater.at.z}, Floating);
        }
    }
}

bool QcBlendInspection::sameButSealed(QcChunkPos pos, std::pair<int, int> local, bool newer) const
{
    const auto [x, z] = local;
    const QcChunk &ring = *m_ring.value(pos);
    const QcChunk &fresh = *(newer ? m_newerChunks : m_olderChunks).value(pos);
    const QcWorldGenerator &generator = newer ? m_newer : m_older;
    const auto [worldX, worldZ] = worldColumn(pos, x, z);
    const QcBlendGrid::Cell &cell = *m_grid->cell(worldX, worldZ);
    const int sealedTop = std::min(cell.sealedTo, cell.height);
    for (int y = 0; y < QcWorld::worldHeight; ++y) {
        const QcBlockId block = ring.block(x, y, z);
        if (block == fresh.block(x, y, z)) {
            continue;
        }
        // Sealing turns air of a cave into ground, and only there.
        const bool sealed = y >= cell.sealedFrom && y <= sealedTop && fresh.block(x, y, z) == qcAirBlockId && generator.isNaturalGround(block);
        if (!sealed) {
            return false;
        }
    }
    return true;
}

int QcBlendInspection::hardSeam() const
{
    int seam = 0;
    for (auto it = m_olderShapes.cbegin(); it != m_olderShapes.cend(); ++it) {
        const QcChunkShape &newer = *m_newerShapes.constFind(it.key());
        for (int k = 0; std::cmp_less(k, QcBlendField::columnCount); ++k) {
            const int x = k % QcWorld::chunkSize;
            const int z = k / QcWorld::chunkSize;
            seam = std::max(seam, std::abs(it->column(x, z).ground - newer.column(x, z).ground));
        }
    }
    return seam;
}

void QcBlendInspection::measureSteps(int allowed)
{
    for (auto it = m_shapes.cbegin(); it != m_shapes.cend(); ++it) {
        for (int z = 0; z < QcWorld::chunkSize; ++z) {
            for (int x = 0; x < QcWorld::chunkSize; ++x) {
                const Column at = worldColumn(it.key(), x, z);
                const int here = it->column(x, z).ground;
                const int olderHere = shapeAt(m_olderShapes, at)->ground;
                const int newerHere = shapeAt(m_newerShapes, at)->ground;
                for (const auto &[stepX, stepZ] : {std::pair{1, 0}, std::pair{0, 1}}) {
                    const Column next{at.first + stepX, at.second + stepZ};
                    const std::optional<QcColumnShape> there = shapeAt(m_shapes, next);
                    if (!there) {
                        continue;
                    }
                    const int olderStep = std::abs(shapeAt(m_olderShapes, next)->ground - olderHere);
                    const int newerStep = std::abs(shapeAt(m_newerShapes, next)->ground - newerHere);
                    const int excess = std::abs(there->ground - here) - std::max(olderStep, newerStep);
                    m_findings.worstExcess = std::max(m_findings.worstExcess, excess);
                    if (excess > allowed) {
                        mark(at, Step);
                    }
                }
            }
        }
    }
}

void QcBlendInspection::countStrayWater()
{
    const auto wet = [](const Shapes &from, Column at) {
        const std::optional<QcColumnShape> shape = shapeAt(from, at);
        return shape && shape->water >= 0;
    };
    std::vector<Column> open;
    QSet<Column> dry;
    for (auto it = m_shapes.cbegin(); it != m_shapes.cend(); ++it) {
        for (int k = 0; std::cmp_less(k, QcBlendField::columnCount); ++k) {
            const Column at = worldColumn(it.key(), k % QcWorld::chunkSize, k / QcWorld::chunkSize);
            if (!wet(m_shapes, at)) {
                continue;
            }
            if (wet(m_olderShapes, at) || wet(m_newerShapes, at)) {
                open.push_back(at);
            } else {
                dry.insert(at);
                mark(at, WetOnly);
            }
        }
    }
    m_findings.wetButDry = static_cast<int>(dry.size());
    while (!open.empty()) {
        const auto [x, z] = open.back();
        open.pop_back();
        for (const auto &[stepX, stepZ] : neighbours) {
            if (const Column next{x + stepX, z + stepZ}; dry.remove(next)) {
                open.push_back(next);
            }
        }
    }
    m_findings.strayWater = static_cast<int>(dry.size());
}

void QcBlendInspection::mark(Column column, Mark kind)
{
    m_marks[column] = static_cast<unsigned char>(m_marks.value(column) | kind);
}

QImage QcBlendInspection::panel(const Shapes &shapes, bool marked) const
{
    int minX = std::numeric_limits<int>::max();
    int minZ = std::numeric_limits<int>::max();
    int maxX = std::numeric_limits<int>::min();
    int maxZ = std::numeric_limits<int>::min();
    for (auto it = shapes.cbegin(); it != shapes.cend(); ++it) {
        minX = std::min(minX, it.key().x);
        minZ = std::min(minZ, it.key().z);
        maxX = std::max(maxX, it.key().x);
        maxZ = std::max(maxZ, it.key().z);
    }
    const int width = (maxX - minX + 1) * QcWorld::chunkSize;
    const int height = (maxZ - minZ + 1) * QcWorld::chunkSize;
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(qRgb(0, 0, 0));
    for (int z = 0; z < height; ++z) {
        for (int x = 0; x < width; ++x) {
            const Column at{minX * QcWorld::chunkSize + x, minZ * QcWorld::chunkSize + z};
            if (const std::optional<QcColumnShape> shape = shapeAt(shapes, at)) {
                const std::optional<QcColumnShape> lit = shapeAt(shapes, {at.first - 1, at.second - 1});
                image.setPixel(x, z, colourOf(*shape, lit ? std::clamp(shape->ground - lit->ground, -6, 6) : 0));
            }
        }
    }
    if (!marked) {
        return image;
    }
    static constexpr std::array<std::pair<Mark, QRgb>, 5> colours{
        {{WetOnly, qRgb(0, 255, 255)}, {Step, qRgb(255, 230, 0)}, {WaterWall, qRgb(255, 0, 255)}, {EndDifferent, qRgb(255, 128, 0)}, {Floating, qRgb(255, 0, 0)}}};
    for (auto it = m_marks.cbegin(); it != m_marks.cend(); ++it) {
        for (const auto &[kind, colour] : colours) {
            if ((it.value() & kind) != 0) {
                image.setPixel(it.key().first - minX * QcWorld::chunkSize, it.key().second - minZ * QcWorld::chunkSize, colour);
            }
        }
    }
    return image;
}

QImage QcBlendInspection::picture(int scale) const
{
    const QImage older = panel(m_olderShapes, false);
    const QImage ring = panel(m_shapes, true);
    const QImage newer = panel(m_newerShapes, false);
    constexpr int gap = 4;
    QImage out((older.width() * 3 + gap * 2) * scale, older.height() * scale, QImage::Format_RGB32);
    out.fill(qRgb(255, 255, 255));
    QPainter painter(&out);
    const QSize size = older.size() * scale;
    painter.drawImage(QRect{QPoint{0, 0}, size}, older);
    painter.drawImage(QRect{QPoint{(older.width() + gap) * scale, 0}, size}, ring);
    painter.drawImage(QRect{QPoint{(older.width() + gap) * 2 * scale, 0}, size}, newer);
    return out;
}

QStringList QcBlendInspection::marks(int most) const
{
    static constexpr std::array<std::pair<Mark, const char *>, 5> names{
        {{Floating, "floating"}, {WaterWall, "water wall"}, {Step, "step"}, {WetOnly, "wet only in the ring"}, {EndDifferent, "end differs"}}};
    QStringList lines;
    for (auto it = m_marks.cbegin(); it != m_marks.cend(); ++it) {
        QStringList kinds;
        for (const auto &[kind, name] : names) {
            if ((it.value() & kind) != 0) {
                kinds.append(QString::fromLatin1(name));
            }
        }
        const QcBlendGrid::Cell *cell = m_grid->cell(it.key().first, it.key().second);
        const QcColumnShape older = *shapeAt(m_olderShapes, it.key());
        const QcColumnShape newer = *shapeAt(m_newerShapes, it.key());
        const QcColumnShape ring = *shapeAt(m_shapes, it.key());
        lines.append(QStringLiteral("%1,%2 %3: share %4 older %5/%6 newer %7/%8 ring %9/%10 whole %11")
                         .arg(it.key().first)
                         .arg(it.key().second)
                         .arg(kinds.join(u", "))
                         .arg(cell->share, 0, 'f', 2)
                         .arg(older.ground)
                         .arg(older.water)
                         .arg(newer.ground)
                         .arg(newer.water)
                         .arg(ring.ground)
                         .arg(ring.water)
                         .arg(cell->whole ? 1 : 0));
    }
    std::ranges::sort(lines);
    return lines.mid(0, most);
}
