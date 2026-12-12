// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/blending/QcBlendGrid.h"

#include "common/geometry/QcBlockPos.h"
#include "worldgen/terrain/QcNoise.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

namespace {

// Below and above these shares a column is copied whole from one version: the blend would differ
// from it by less than a block but for the greatest differences of height.
constexpr float wholeShare = 1.0F / 256.0F;
// The size of the patches of ground blocks.
constexpr double patchScale = 11.0;
// How much steeper than the versions' ground the blended ground may fall beside a bank.
constexpr int slopeSlack = 3;
// How far the ground under a kept tree may move to the tree's own ground.
constexpr int treePin = 2;

// The four neighbours of a column.
constexpr std::array<std::pair<int, int>, 4> neighbours{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
// A column and its four neighbours.
constexpr std::array<std::pair<int, int>, 5> aroundAndHere{{{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}}};

// A value from 0 to 1, in patches with frayed borders: below the share a column shows the new
// version's blocks.
class PatchChooser
{
public:
    explicit PatchChooser(quint64 seed)
        : m_seed(qcMixSeed(seed, 87))
        , m_noise(m_seed)
    {
    }

    bool showsNewer(int x, int z, float share) const
    {
        const double patch = 0.5 + 0.8 * m_noise.fractal2(x / patchScale, z / patchScale, 2);
        const double fray = 0.3 * (qcPositionRandom(m_seed, x, 0, z) - 0.5);
        return std::clamp(patch + fray, 0.0, 1.0) < share;
    }

private:
    quint64 m_seed;
    QcNoise m_noise;
};

int lerped(int from, int to, float share)
{
    return static_cast<int>(std::lround(from + (to - from) * static_cast<double>(share)));
}

// The column between `older` and `newer` at `share`, with the sea's surface at `seaTop`.
QcBlendGrid::Cell blended(const QcColumnShape &older, const QcColumnShape &newer, float share, int seaTop)
{
    QcBlendGrid::Cell cell;
    cell.share = share;
    cell.wetInVersion = older.water >= 0 || newer.water >= 0;
    const QcColumnShape &nearer = share < 0.5F ? older : newer;
    cell.staysDry = !cell.wetInVersion || (nearer.water < 0 && nearer.ground < seaTop);
    cell.olderGround = older.ground;
    cell.newerGround = newer.ground;
    cell.olderWater = older.water;
    cell.newerWater = newer.water;
    if (share < wholeShare || share > 1.0F - wholeShare) {
        const QcColumnShape &source = share < wholeShare ? older : newer;
        cell.whole = true;
        cell.newerSurface = share >= wholeShare;
        cell.height = source.ground;
        cell.water = source.water;
        return cell;
    }
    cell.height = lerped(older.ground, newer.ground, share);
    const int surface = lerped(older.surface(), newer.surface(), share);
    cell.water = surface > cell.height ? surface : -1;
    // Water of the other version that would stand in a hole below the sea: the hole stays dry.
    if (cell.staysDry && cell.water <= seaTop) {
        cell.water = -1;
    }
    return cell;
}

} // namespace

QcBlendGrid::QcBlendGrid(const QcBlendField &field, const QcBlendSources &sources, int seaTop, quint64 seed)
    : m_seaTop(seaTop)
{
    const PatchChooser patches(seed);
    for (auto it = sources.cbegin(); it != sources.cend(); ++it) {
        const QcChunkPos pos = it.key();
        const QcBlendField::Shares shares = field.sharesIn(pos);
        ChunkCells cells;
        for (int z = 0; z < QcWorld::chunkSize; ++z) {
            for (int x = 0; x < QcWorld::chunkSize; ++x) {
                const auto index = static_cast<std::size_t>(QcBlendField::columnIndex(x, z));
                Cell cell = blended(it->olderShape->column(x, z), it->newerShape->column(x, z), shares[index], seaTop);
                const bool newerPatch = patches.showsNewer(pos.x * QcWorld::chunkSize + x, pos.z * QcWorld::chunkSize + z, cell.share);
                cell.newerSurface = cell.whole ? cell.newerSurface : newerPatch;
                cells[index] = cell;
            }
        }
        m_cells.insert(pos, cells);
    }
    floodLowLand();
    // Banks only rise and water only falls, so this ends.
    do {
        settleWater();
    } while (raiseBanks() || relaxSlopes());
    keepTreesBesideWhole(sources);
    sealCaves();
}

const QcBlendGrid::Cell *QcBlendGrid::cell(int x, int z) const
{
    const QcBlockPos pos{x, 0, z};
    const auto found = cells().constFind(pos.chunk());
    return found == cells().cend() ? nullptr : &(*found)[static_cast<std::size_t>(QcBlendField::columnIndex(pos.localX(), pos.localZ()))];
}

QcBlendGrid::Cell *QcBlendGrid::cell(int x, int z)
{
    const QcBlockPos pos{x, 0, z};
    const auto found = cells().find(pos.chunk());
    return found == cells().end() ? nullptr : &(*found)[static_cast<std::size_t>(QcBlendField::columnIndex(pos.localX(), pos.localZ()))];
}

template<typename Visit>
void QcBlendGrid::eachCell(Visit visit)
{
    constexpr int columns = static_cast<int>(QcBlendField::columnCount);
    for (auto it = cells().begin(); it != cells().end(); ++it) {
        for (int i = 0; i < columns; ++i) {
            const int x = it.key().x * QcWorld::chunkSize + i % QcWorld::chunkSize;
            const int z = it.key().z * QcWorld::chunkSize + i / QcWorld::chunkSize;
            visit(x, z, (*it)[static_cast<std::size_t>(i)]);
        }
    }
}

void QcBlendGrid::floodLowLand()
{
    if (seaTop() < 0) {
        return;
    }
    std::vector<std::pair<int, int>> open;
    eachCell([this, &open](int x, int z, Cell &cell) {
        if (cell.whole ? cell.water >= seaTop() : !cell.staysDry && cell.height < seaTop()) {
            cell.water = cell.whole ? cell.water : std::max(cell.water, seaTop());
            open.emplace_back(x, z);
        }
    });
    while (!open.empty()) {
        const auto [x, z] = open.back();
        open.pop_back();
        for (const auto &[stepX, stepZ] : neighbours) {
            Cell *next = cell(x + stepX, z + stepZ);
            if (next != nullptr && !next->whole && !next->staysDry && next->height < seaTop() && next->water < seaTop()) {
                next->water = seaTop();
                open.emplace_back(x + stepX, z + stepZ);
            }
        }
    }
}

bool QcBlendGrid::raiseBanks()
{
    bool changed = false;
    eachCell([this, &changed](int x, int z, const Cell &column) {
        if (column.whole) {
            changed = (column.water >= 0 ? raiseBanksBeside(x, z, column.water) : banksAgainst(x, z, column.height)) || changed;
        } else if (column.water < 0) {
            changed = bankBeside(x, z) || changed;
        }
    });
    return changed;
}

bool QcBlendGrid::bankBeside(int x, int z)
{
    Cell &dry = *cell(x, z);
    const bool olderNearer = dry.share < 0.5F;
    const bool dryInNearer = (olderNearer ? dry.olderWater : dry.newerWater) < 0;
    const int nearerGround = olderNearer ? dry.olderGround : dry.newerGround;
    int highest = dry.height;
    for (const auto &[stepX, stepZ] : neighbours) {
        const Cell *next = std::as_const(*this).cell(x + stepX, z + stepZ);
        if (next == nullptr) {
            continue;
        }
        // Water the version with the larger share has as high against this column stays as it is.
        const int nearerWater = olderNearer ? next->olderWater : next->newerWater;
        const bool asInVersion = dryInNearer && nearerWater >= next->water && nearerWater > nearerGround;
        highest = asInVersion ? highest : std::max(highest, next->water);
    }
    if (highest == dry.height) {
        return false;
    }
    dry.height = highest;
    return true;
}

bool QcBlendGrid::relaxSlopes()
{
    std::vector<std::pair<int, int>> open;
    eachCell([&open](int x, int z, const Cell &column) {
        if (!column.whole) {
            open.emplace_back(x, z);
        }
    });
    bool changed = false;
    while (!open.empty()) {
        const auto [x, z] = open.back();
        open.pop_back();
        Cell &low = *cell(x, z);
        int floor = low.height;
        for (const auto &[stepX, stepZ] : neighbours) {
            if (const Cell *next = std::as_const(*this).cell(x + stepX, z + stepZ); next != nullptr) {
                const int versionStep = std::max(std::abs(next->olderGround - low.olderGround), std::abs(next->newerGround - low.newerGround));
                floor = std::max(floor, next->height - versionStep - slopeSlack);
            }
        }
        if (floor == low.height) {
            continue;
        }
        low.height = floor;
        low.water = low.water > floor ? low.water : -1;
        changed = true;
        for (const auto &[stepX, stepZ] : neighbours) {
            if (const Cell *next = std::as_const(*this).cell(x + stepX, z + stepZ); next != nullptr && !next->whole) {
                open.emplace_back(x + stepX, z + stepZ);
            }
        }
    }
    return changed;
}

bool QcBlendGrid::raiseBanksBeside(int x, int z, int water)
{
    bool changed = false;
    for (const auto &[stepX, stepZ] : neighbours) {
        Cell *next = cell(x + stepX, z + stepZ);
        if (next != nullptr && !next->whole && std::max(next->height, next->water) < water) {
            next->height = water;
            next->water = -1;
            changed = true;
        }
    }
    return changed;
}

bool QcBlendGrid::banksAgainst(int x, int z, int ground)
{
    bool changed = false;
    for (const auto &[stepX, stepZ] : neighbours) {
        Cell *next = cell(x + stepX, z + stepZ);
        if (next != nullptr && !next->whole && next->water > ground) {
            next->height = next->water;
            next->water = -1;
            changed = true;
        }
    }
    return changed;
}

std::optional<QcChunkShape::Root> QcBlendGrid::nearestRoot(const QcBlendSources &sources, bool newer, int x, int z)
{
    const QcChunkPos middle = QcBlockPos{x, 0, z}.chunk();
    std::optional<QcChunkShape::Root> nearest;
    int best = std::numeric_limits<int>::max();
    for (int around = 0; around < 9; ++around) {
        const auto source = sources.constFind(QcChunkPos{middle.x - 1 + around % 3, middle.z - 1 + around / 3});
        if (source == sources.cend()) {
            continue;
        }
        const QList<QcChunkShape::Root> &roots = (newer ? source->newerShape : source->olderShape)->roots();
        for (const QcChunkShape::Root &root : roots) {
            const int distance = (root.x - x) * (root.x - x) + (root.z - z) * (root.z - z);
            if (distance < best && distance <= QcChunkShape::crownReach * QcChunkShape::crownReach) {
                best = distance;
                nearest = root;
            }
        }
    }
    return nearest;
}

void QcBlendGrid::keepTreesBesideWhole(const QcBlendSources &sources)
{
    std::array<std::vector<QcChunkShape::Root>, 2> trees;
    eachCell([&](int x, int z, const Cell &whole) {
        const QcBlockPos pos{x, 0, z};
        const QcBlendSource &source = *sources.constFind(pos.chunk());
        const QcChunkShape &shape = whole.newerSurface ? *source.newerShape : *source.olderShape;
        if (!whole.whole || !shape.column(pos.localX(), pos.localZ()).isCrowned()) {
            return;
        }
        // The crown over the column and the crowns beside it that may hold on to it.
        for (const auto &[stepX, stepZ] : aroundAndHere) {
            if (const std::optional<QcChunkShape::Root> root = nearestRoot(sources, whole.newerSurface, x + stepX, z + stepZ)) {
                trees[whole.newerSurface ? 1 : 0].push_back(*root);
            }
        }
    });
    for (const bool newer : {false, true}) {
        for (const QcChunkShape::Root &root : trees[newer ? 1 : 0]) {
            keepTree(newer, root);
        }
    }
}

void QcBlendGrid::keepTree(bool newer, QcChunkShape::Root root)
{
    Cell *trunk = cell(root.x, root.z);
    if (trunk == nullptr || trunk->whole || trunk->water >= 0) {
        return;
    }
    (newer ? trunk->keepsNewerTree : trunk->keepsOlderTree) = true;
    // On its own ground, if that is near and no water beside it would stand against air then.
    int highestWater = -1;
    for (const auto &[stepX, stepZ] : neighbours) {
        const Cell *next = std::as_const(*this).cell(root.x + stepX, root.z + stepZ);
        highestWater = std::max(highestWater, next != nullptr ? next->water : -1);
    }
    if (highestWater <= root.ground && std::abs(trunk->height - root.ground) <= treePin) {
        trunk->height = root.ground;
    }
}

void QcBlendGrid::sealCaves()
{
    eachCell([this](int x, int z, const Cell &wet) {
        if (wet.water >= 0) {
            sealBeside(x, z, wet);
        }
    });
}

void QcBlendGrid::sealBeside(int x, int z, const Cell &wet)
{
    for (const auto &[stepX, stepZ] : neighbours) {
        // Two columns copied whole stand as their version made them.
        if (Cell *next = cell(x + stepX, z + stepZ); next != nullptr && !(wet.whole && next->whole)) {
            next->sealedFrom = std::min(next->sealedFrom, wet.height + 1);
            next->sealedTo = std::max(next->sealedTo, wet.water);
        }
    }
}

void QcBlendGrid::settleWater()
{
    std::vector<std::pair<int, int>> open;
    eachCell([this, &open](int x, int z, const Cell &wet) {
        if (!wet.whole && wet.water > seaTop()) {
            open.emplace_back(x, z);
        }
    });
    while (!open.empty()) {
        const auto [x, z] = open.back();
        open.pop_back();
        Cell &wet = *cell(x, z);
        const int before = wet.water;
        for (const auto &[stepX, stepZ] : neighbours) {
            const Cell *next = std::as_const(*this).cell(x + stepX, z + stepZ);
            if (next != nullptr && wet.water > seaTop()) {
                wet.water = std::max({seaTop(), std::min(wet.water, std::max(next->height, next->water))});
            }
        }
        if (wet.water <= wet.height) {
            wet.water = -1;
        }
        if (wet.water == before) {
            continue;
        }
        for (const auto &[stepX, stepZ] : neighbours) {
            const Cell *next = std::as_const(*this).cell(x + stepX, z + stepZ);
            if (next != nullptr && !next->whole && next->water > seaTop()) {
                open.emplace_back(x + stepX, z + stepZ);
            }
        }
    }
}
