// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/terrain/QcRiverField.h"

#include <QSet>
#include <QtGlobal>

#include <vector>

class QcTerrainGenerator;

// How the rivers of a window lie against the mountain chains (decision E-1440), measured as in the
// analysis of stage 100: the built river line is where the river noise changes sign between
// neighbouring cells of the grid, on humid land with a river built there; its angle to the chain
// axis comes from the structure tensors of the river noise (over about 100 blocks) and of the
// ruggedness without valleys (about 200 blocks).
struct QcRiverChainNumbers
{
    // Cells of the built river line, and of it in the mountain biome.
    qint64 line = 0;
    qint64 inMountains = 0;
    // Shares of the whole river line in the mountain biome within 30 degrees of the chain axis
    // (along it) and at least 60 degrees from it (across).
    double lengthwise = 0.0;
    double crossing = 0.0;
    // The longest stretch of the line in the mountain biome whose median angle is within 30
    // degrees, in blocks.
    double longestLengthwise = 0.0;
    // Mean height of the land (before the river) over the sea level where the line crosses a chain.
    double gorge = 0.0;
    // Share of the valley land (the valley takes over a fifth of the ruggedness) without river
    // water within 48 blocks.
    double dryValley = 0.0;
    // Mean height of the land 96 blocks either side over that at the line, along chains: the line
    // within 30 degrees of the chain axis where at least a quarter of the land within 128 blocks
    // is chain (ruggedness without valleys over 0.55).
    double valley96 = 0.0;
};

// Samples the window of `reach` blocks round the origin on a grid of `step` blocks.
class QcRiverChainSurvey
{
public:
    QcRiverChainSurvey(const QcTerrainGenerator &generator, const QcRiverField &field, int reach, int step);

    [[nodiscard]] QcRiverChainNumbers numbers() const;

private:
    // One cell of the grid; the land height only where a statistic reads it.
    struct Cell
    {
        // The river noise, the ruggedness without valleys, the valley's share of it and the land
        // height before the river (NaN where no statistic reads it).
        float river = 0.0F;
        float own = 0.0F;
        float share = 0.0F;
        float ground = 0.0F;
        // Inland (not a coast), humid enough for a full river, above the sea after the river.
        bool inland = false;
        bool humid = false;
        bool dry = false;
        bool mountain = false;
        // A river is built at the column, and its water lies there.
        bool built = false;
        bool water = false;
    };
    // A unit direction across a field at a cell, without sign.
    using Across = QcRiverField::Point;
    // Sums of a value over boxes of the grid (an integral image).
    class Sums
    {
    public:
        Sums(int cells, const std::vector<double> &values);
        // The mean over the box of radius `radius` cells round (cx, cz), clamped to the grid.
        [[nodiscard]] double meanAround(int cx, int cz, int radius) const;

    private:
        int m_cells = 0;
        std::vector<double> m_sums;
    };
    // The structure tensor of a field: sums of the products of its central differences.
    struct Tensor
    {
        Sums xx;
        Sums zz;
        Sums xz;
    };

    [[nodiscard]] const Cell &at(int cx, int cz) const { return m_grid[static_cast<std::size_t>(cz) * m_cells + cx]; }
    [[nodiscard]] bool onLine(int cx, int cz) const;
    [[nodiscard]] Tensor tensorOf(float Cell::*value) const;
    [[nodiscard]] static Across acrossOf(const Tensor &tensor, int cx, int cz, int radius);
    [[nodiscard]] Sums sumsOf(bool (*test)(const Cell &)) const;
    [[nodiscard]] Cell sample(int x, int z, const QcRiverField &field, const QSet<int> &mountains) const;
    // The land height before the river at the cell (cx, cz), clamped to the grid.
    [[nodiscard]] double landHeight(int cx, int cz) const;
    // The land 96 blocks either side across the river at (cx, cz) over the land at the line.
    [[nodiscard]] double valleyAt(int cx, int cz, Across river) const;
    // The length in blocks of the longest 8-connected stretch of `cells` (mask over the grid)
    // whose median angle (`angles`) is at most 30 degrees.
    [[nodiscard]] double longestAlong(const std::vector<bool> &cells, const std::vector<double> &angles) const;
    [[nodiscard]] double dryValleyShare() const;

    const QcTerrainGenerator &m_generator;
    int m_reach = 0;
    int m_step = 0;
    int m_cells = 0;
    int m_seaLevel = 0;
    std::vector<Cell> m_grid;
};
