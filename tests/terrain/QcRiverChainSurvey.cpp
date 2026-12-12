// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "terrain/QcRiverChainSurvey.h"

#include "worldgen/terrain/QcTerrainGenerator.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

using namespace Qt::StringLiterals;

namespace {

// Radii in blocks: the structure tensors of the river noise and the chain, the land round the
// line that tells whether it lies near a chain, and the water round valley land.
constexpr int riverRadius = 52;
constexpr int chainRadius = 100;
constexpr int nearChainRadius = 128;
constexpr int wetRadius = 48;
// Rivers run fully from a humidity of 0.22 (QcRiverField); a chain is ruggedness over 0.55, where
// the mountain biomes take over; valley land loses over a fifth of its ruggedness.
constexpr double humidFrom = 0.22;
constexpr double chainFrom = 0.55;
constexpr double valleyFrom = 0.2;
constexpr double alongTo = 30.0;
constexpr double acrossFrom = 60.0;
constexpr double valleyDistance = 96.0;

constexpr float unread = std::numeric_limits<float>::quiet_NaN();

} // namespace

QcRiverChainSurvey::Sums::Sums(int cells, const std::vector<double> &values)
    : m_cells(cells)
    , m_sums(static_cast<std::size_t>(cells + 1) * (cells + 1), 0.0)
{
    const auto index = [cells](int x, int z) { return static_cast<std::size_t>(z) * (cells + 1) + x; };
    for (int z = 0; z < cells; ++z) {
        for (int x = 0; x < cells; ++x) {
            const double value = values[static_cast<std::size_t>(z) * cells + x];
            m_sums[index(x + 1, z + 1)] = value + m_sums[index(x, z + 1)] + m_sums[index(x + 1, z)] - m_sums[index(x, z)];
        }
    }
}

double QcRiverChainSurvey::Sums::meanAround(int cx, int cz, int radius) const
{
    const int x0 = std::max(0, cx - radius);
    const int z0 = std::max(0, cz - radius);
    const int x1 = std::min(m_cells, cx + radius + 1);
    const int z1 = std::min(m_cells, cz + radius + 1);
    const auto sum = [this](int x, int z) { return m_sums[static_cast<std::size_t>(z) * (m_cells + 1) + x]; };
    return (sum(x1, z1) - sum(x0, z1) - sum(x1, z0) + sum(x0, z0)) / static_cast<double>((x1 - x0) * (z1 - z0));
}

QcRiverChainSurvey::QcRiverChainSurvey(const QcTerrainGenerator &generator, const QcRiverField &field, int reach, int step)
    : m_generator(generator)
    , m_reach(reach)
    , m_step(step)
    , m_cells(2 * reach / step)
    , m_seaLevel(generator.seaLevel())
    , m_grid(static_cast<std::size_t>(m_cells) * m_cells)
{
    // The mountain biome of versions 1 to 3 and the biomes of the chains from version 4 on
    // (decision E-1461).
    static const QSet<QString> mountainNames{u"qtcraft:mountains"_s,     u"qtcraft:windy_hills"_s,   u"qtcraft:windy_gravel_hills"_s,
                                             u"qtcraft:windy_wooded_hills"_s, u"qtcraft:mountain_meadow"_s, u"qtcraft:spruce_grove"_s,
                                             u"qtcraft:snow_slope"_s,     u"qtcraft:jagged_summit"_s, u"qtcraft:ice_summit"_s,
                                             u"qtcraft:stone_summit"_s};
    QSet<int> mountains;
    for (int biome = 0; !generator.biomeName(biome).isEmpty(); ++biome) {
        if (mountainNames.contains(generator.biomeName(biome))) {
            mountains.insert(biome);
        }
    }
    for (int cz = 0; cz < m_cells; ++cz) {
        for (int cx = 0; cx < m_cells; ++cx) {
            m_grid[static_cast<std::size_t>(cz) * m_cells + cx] = sample(cx * step - reach, cz * step - reach, field, mountains);
        }
    }

    // The land before the river only where the line or the valley statistics read it.
    for (int cz = 0; cz + 1 < m_cells; ++cz) {
        for (int cx = 0; cx + 1 < m_cells; ++cx) {
            Cell &cell = m_grid[static_cast<std::size_t>(cz) * m_cells + cx];
            const bool sign = cell.river > 0.0F;
            const bool crossed = sign != (at(cx + 1, cz).river > 0.0F) || sign != (at(cx, cz + 1).river > 0.0F);
            if (cell.inland && ((crossed && cell.humid && cell.built) || cell.share > valleyFrom)) {
                cell.ground = static_cast<float>(generator.landHeightAt(cx * step - reach, cz * step - reach));
            }
        }
    }
}

QcRiverChainSurvey::Cell QcRiverChainSurvey::sample(int x, int z, const QcRiverField &field, const QSet<int> &mountains) const
{
    const QcTerrainColumn column = m_generator.column(x, z);
    const QcTerrainClimate::Point climate = m_generator.baseClimateAt(x, z);
    Cell cell;
    cell.river = static_cast<float>(field.valueAt(x, z));
    cell.own = static_cast<float>(climate.ruggedness);
    cell.ground = unread;
    cell.inland = column.landFactor > 0.95;
    cell.humid = climate.humidity > humidFrom;
    cell.dry = column.exactHeight >= m_seaLevel + 1;
    cell.mountain = mountains.contains(column.landBiome);
    cell.built = column.riverHalfWidth > 0.0;
    cell.water = column.riverDistance < column.riverHalfWidth;
    // The valley only where rivers run at all and the land is rugged.
    if (climate.ruggedness > 0.0 && QcRiverField::strengthAt(climate) > 0.0) {
        cell.share = static_cast<float>(1.0 - m_generator.climateAt(x, z).ruggedness / climate.ruggedness);
    }
    return cell;
}

bool QcRiverChainSurvey::onLine(int cx, int cz) const
{
    const Cell &cell = at(cx, cz);
    // The ground is read where the sign changes on humid, inland land with a river built.
    return !std::isnan(cell.ground) && cell.humid && cell.built && cell.ground >= m_seaLevel + 1
           && ((cell.river > 0.0F) != (at(cx + 1, cz).river > 0.0F) || (cell.river > 0.0F) != (at(cx, cz + 1).river > 0.0F));
}

QcRiverChainSurvey::Sums QcRiverChainSurvey::sumsOf(bool (*test)(const Cell &)) const
{
    std::vector<double> values(m_grid.size());
    std::ranges::transform(m_grid, values.begin(), [test](const Cell &cell) { return test(cell) ? 1.0 : 0.0; });
    return {m_cells, values};
}

QcRiverChainSurvey::Tensor QcRiverChainSurvey::tensorOf(float Cell::*value) const
{
    const std::size_t size = m_grid.size();
    std::vector<double> xx(size, 0.0);
    std::vector<double> zz(size, 0.0);
    std::vector<double> xz(size, 0.0);
    for (int cz = 1; cz + 1 < m_cells; ++cz) {
        for (int cx = 1; cx + 1 < m_cells; ++cx) {
            const double gx = 0.5 * (at(cx + 1, cz).*value - at(cx - 1, cz).*value);
            const double gz = 0.5 * (at(cx, cz + 1).*value - at(cx, cz - 1).*value);
            const std::size_t i = static_cast<std::size_t>(cz) * m_cells + cx;
            xx[i] = gx * gx;
            zz[i] = gz * gz;
            xz[i] = gx * gz;
        }
    }
    return {Sums(m_cells, xx), Sums(m_cells, zz), Sums(m_cells, xz)};
}

QcRiverChainSurvey::Across QcRiverChainSurvey::acrossOf(const Tensor &tensor, int cx, int cz, int radius)
{
    // The dominant direction of the gradients round the cell.
    const double xx = tensor.xx.meanAround(cx, cz, radius);
    const double zz = tensor.zz.meanAround(cx, cz, radius);
    const double xz = tensor.xz.meanAround(cx, cz, radius);
    const double theta = 0.5 * std::atan2(2.0 * xz, xx - zz);
    return {std::cos(theta), std::sin(theta)};
}

double QcRiverChainSurvey::landHeight(int cx, int cz) const
{
    const int x = std::clamp(cx, 0, m_cells - 1) * m_step - m_reach;
    const int z = std::clamp(cz, 0, m_cells - 1) * m_step - m_reach;
    return m_generator.landHeightAt(x, z);
}

double QcRiverChainSurvey::valleyAt(int cx, int cz, Across river) const
{
    const double cells = valleyDistance / m_step;
    const double one = landHeight(static_cast<int>(std::lround(cx + cells * river.x)), static_cast<int>(std::lround(cz + cells * river.z)));
    const double other = landHeight(static_cast<int>(std::lround(cx - cells * river.x)), static_cast<int>(std::lround(cz - cells * river.z)));
    return 0.5 * (one + other) - at(cx, cz).ground;
}

double QcRiverChainSurvey::longestAlong(const std::vector<bool> &cells, const std::vector<double> &angles) const
{
    std::vector<bool> seen(cells.size(), false);
    double longest = 0.0;
    for (std::size_t start = 0; start < cells.size(); ++start) {
        if (!cells[start] || seen[start]) {
            continue;
        }
        // The stretch of 8-connected cells from `start`, and its angles.
        std::vector<std::size_t> open{start};
        std::vector<double> stretch;
        seen[start] = true;
        while (!open.empty()) {
            const std::size_t i = open.back();
            open.pop_back();
            stretch.push_back(angles[i]);
            const int cx = static_cast<int>(i % m_cells);
            const int cz = static_cast<int>(i / m_cells);
            for (int dz = -1; dz <= 1; ++dz) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = cx + dx;
                    const int nz = cz + dz;
                    const std::size_t next = static_cast<std::size_t>(nz) * m_cells + nx;
                    if (nx >= 0 && nz >= 0 && nx < m_cells && nz < m_cells && cells[next] && !seen[next]) {
                        seen[next] = true;
                        open.push_back(next);
                    }
                }
            }
        }
        std::ranges::nth_element(stretch, stretch.begin() + static_cast<std::ptrdiff_t>(stretch.size() / 2));
        if (stretch[stretch.size() / 2] <= alongTo) {
            longest = std::max(longest, static_cast<double>(stretch.size() * m_step));
        }
    }
    return longest;
}

double QcRiverChainSurvey::dryValleyShare() const
{
    const Sums wet = sumsOf([](const Cell &cell) { return cell.water; });
    qint64 valley = 0;
    qint64 dry = 0;
    for (int cz = 0; cz < m_cells; ++cz) {
        for (int cx = 0; cx < m_cells; ++cx) {
            const Cell &cell = at(cx, cz);
            if (cell.share > valleyFrom && cell.inland && !std::isnan(cell.ground) && cell.ground >= m_seaLevel) {
                ++valley;
                dry += wet.meanAround(cx, cz, wetRadius / m_step) > 0.0 ? 0 : 1;
            }
        }
    }
    return valley > 0 ? static_cast<double>(dry) / static_cast<double>(valley) : 0.0;
}

QcRiverChainNumbers QcRiverChainSurvey::numbers() const
{
    const Tensor river = tensorOf(&Cell::river);
    const Tensor chain = tensorOf(&Cell::own);
    const Sums chains = sumsOf([](const Cell &cell) { return cell.own > chainFrom && cell.inland && cell.humid && cell.dry; });
    std::vector<bool> inMountains(m_grid.size(), false);
    std::vector<double> angles(m_grid.size(), 90.0);
    QcRiverChainNumbers numbers;
    qint64 along = 0;
    qint64 across = 0;
    qint64 valleys = 0;
    for (int cz = 1; cz + 1 < m_cells; ++cz) {
        for (int cx = 1; cx + 1 < m_cells; ++cx) {
            if (!onLine(cx, cz)) {
                continue;
            }
            ++numbers.line;
            const Across acrossRiver = acrossOf(river, cx, cz, riverRadius / m_step);
            const Across acrossChain = acrossOf(chain, cx, cz, chainRadius / m_step);
            const double cosine = std::clamp(std::abs(acrossRiver.x * acrossChain.x + acrossRiver.z * acrossChain.z), 0.0, 1.0);
            const double angle = std::acos(cosine) * 180.0 / std::numbers::pi;
            if (angle <= alongTo && chains.meanAround(cx, cz, nearChainRadius / m_step) >= 0.25) {
                ++valleys;
                numbers.valley96 += valleyAt(cx, cz, acrossRiver);
            }
            if (!at(cx, cz).mountain) {
                continue;
            }
            ++numbers.inMountains;
            const std::size_t i = static_cast<std::size_t>(cz) * m_cells + cx;
            inMountains[i] = true;
            angles[i] = angle;
            along += angle <= alongTo ? 1 : 0;
            if (angle >= acrossFrom) {
                ++across;
                numbers.gorge += at(cx, cz).ground - m_seaLevel;
            }
        }
    }
    const double line = static_cast<double>(std::max<qint64>(1, numbers.line));
    numbers.lengthwise = static_cast<double>(along) / line;
    numbers.crossing = static_cast<double>(across) / line;
    numbers.gorge /= static_cast<double>(std::max<qint64>(1, across));
    numbers.valley96 /= static_cast<double>(std::max<qint64>(1, valleys));
    numbers.longestLengthwise = longestAlong(inMountains, angles);
    numbers.dryValley = dryValleyShare();
    return numbers;
}
