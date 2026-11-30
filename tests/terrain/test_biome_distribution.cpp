// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcTestUtil.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

#include <QTest>

#include <array>

using namespace Qt::StringLiterals;

namespace {

// The bands of a mountain chain (decision E-1461) by the ruggedness of a biome's climate point:
// the lowland, the edge (windy hills), the slope (meadow, grove, snow slope) and the ridge (the
// summits), as indices into the sample arrays.
constexpr int Lowland = 0;
constexpr int Edge = 1;
constexpr int Slope = 2;
constexpr int Ridge = 3;
constexpr int Bands = 4;

int bandOf(double ruggedness)
{
    if (ruggedness >= 0.9) {
        return Ridge;
    }
    if (ruggedness >= 0.7) {
        return Slope;
    }
    return ruggedness >= 0.5 ? Edge : Lowland;
}

// Land columns on a 16-block grid within 1024 blocks of the origin.
struct BiomeSample
{
    int land = 0;
    // Land samples per band, the sum of their heights, and per biome name.
    std::array<int, Bands> bands{};
    std::array<double, Bands> heights{};
    QHash<QString, int> biomes;
    // Pairs of neighbouring land samples and those of them in different biomes.
    int pairs = 0;
    int borders = 0;

    void add(const BiomeSample &other)
    {
        land += other.land;
        for (int band = 0; band < Bands; ++band) {
            bands[band] += other.bands[band];
            heights[band] += other.heights[band];
        }
        for (auto it = other.biomes.cbegin(); it != other.biomes.cend(); ++it) {
            biomes[it.key()] += it.value();
        }
        pairs += other.pairs;
        borders += other.borders;
    }
    [[nodiscard]] double share(int band) const { return static_cast<double>(bands[band]) / land; }
    [[nodiscard]] int mountains() const { return bands[Edge] + bands[Slope] + bands[Ridge]; }
    [[nodiscard]] double meanHeight(int band) const { return bands[band] > 0 ? heights[band] / bands[band] : 0.0; }
};

constexpr int gridStep = 16;
constexpr int gridCells = 2 * 1024 / gridStep;

// Biome index per grid cell (row-major), -1 for water and coasts, and the height of each.
struct BiomeGrid
{
    QList<int> biomes;
    QList<int> heights;
};

BiomeGrid biomeGrid(const QcTerrainGenerator &generator)
{
    BiomeGrid grid;
    grid.biomes.fill(-1, static_cast<qsizetype>(gridCells) * gridCells);
    grid.heights.fill(0, grid.biomes.size());
    for (int i = 0; i < gridCells; ++i) {
        for (int j = 0; j < gridCells; ++j) {
            const QcTerrainGenerator::Column column = generator.column(-1024 + j * gridStep, -1024 + i * gridStep);
            const qsizetype cell = static_cast<qsizetype>(i) * gridCells + j;
            grid.biomes[cell] = column.landFactor > 0.99 ? column.biome : -1;
            grid.heights[cell] = column.height;
        }
    }
    return grid;
}

// Counts the land neighbours east and south of the cell (i, j) of `biome` and those in another biome.
void countBorders(const QList<int> &biomes, int i, int j, int biome, BiomeSample &result)
{
    const int east = j + 1 < gridCells ? biomes[static_cast<qsizetype>(i) * gridCells + j + 1] : -1;
    const int south = i + 1 < gridCells ? biomes[static_cast<qsizetype>(i + 1) * gridCells + j] : -1;
    for (const int other : {east, south}) {
        if (other >= 0) {
            ++result.pairs;
            result.borders += other != biome ? 1 : 0;
        }
    }
}

// The terrain of `seed` at generator `version`.
std::unique_ptr<QcTerrainGenerator> terrain(const std::shared_ptr<const QcContentRegistry> &content, qint64 seed, int version)
{
    auto generator = std::make_unique<QcTerrainGenerator>(content, seed);
    generator->setVersion(version);
    return generator;
}

} // namespace

// The climate map of the terrain (decision E-101): mountain ranges are common and biome borders are
// frayed; from generator version 4 on the chains fall into bands of their own biomes (decisions
// E-1460, E-1461). Pinned on several seeds plus one drawn per run (E-846).
class TestBiomeDistribution : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();

    [[nodiscard]] double ruggednessOf(const QString &name) const
    {
        for (const QcBiomeDefinition &biome : m_content->worldgen().biomes()) {
            if (biome.name == name) {
                return biome.ruggedness;
            }
        }
        return 0.0;
    }

    [[nodiscard]] BiomeSample sample(const QcTerrainGenerator &generator) const
    {
        const BiomeGrid grid = biomeGrid(generator);
        BiomeSample result;
        for (int i = 0; i < gridCells; ++i) {
            for (int j = 0; j < gridCells; ++j) {
                const qsizetype cell = static_cast<qsizetype>(i) * gridCells + j;
                const int biome = grid.biomes[cell];
                if (biome < 0) {
                    continue;
                }
                ++result.land;
                const QString name = generator.biomeName(biome);
                const int band = bandOf(ruggednessOf(name));
                ++result.bands[band];
                result.heights[band] += grid.heights[cell];
                ++result.biomes[name];
                countBorders(grid.biomes, i, j, biome, result);
            }
        }
        return result;
    }

private slots:
    // Version 3 keeps its one mountain biome (decision E-1460): the same shares as before, and
    // none of the biomes of version 4.
    void version3KeepsItsMountains()
    {
        BiomeSample total;
        for (const qint64 seed : {1, 7, 42, 1234}) {
            total.add(sample(*terrain(m_content, seed, 3)));
        }
        const double mountainShare = static_cast<double>(total.biomes.value(u"qtcraft:mountains"_s)) / total.land;
        const double borderShare = static_cast<double>(total.borders) / total.pairs;
        qInfo("version 3: mountains %.3f of the land, borders %.3f of neighbouring samples", mountainShare, borderShare);
        // Measured: mountains 0.258 (0.197 before E-101), borders 0.122 (0.061 before).
        QVERIFY2(mountainShare > 0.22 && mountainShare < 0.32, qPrintable(QString::number(mountainShare)));
        QVERIFY2(borderShare > 0.075, qPrintable(QString::number(borderShare)));
        QCOMPARE(total.mountains(), total.biomes.value(u"qtcraft:mountains"_s));
    }

    // Version 4 (decision E-1461): the chains fall into an edge, a slope and a ridge band; the
    // summits are the smallest part, the old mountain biome is gone, and every mountain biome
    // appears.
    void version4SplitsTheChainsIntoBands()
    {
        BiomeSample total;
        for (const qint64 seed : {1, 7, 42, 1234}) {
            total.add(sample(*terrain(m_content, seed, 4)));
        }
        const double borderShare = static_cast<double>(total.borders) / total.pairs;
        qInfo("version 4: edge %.3f slope %.3f ridge %.3f, mountains %.3f of the land, borders %.3f", total.share(Edge), total.share(Slope),
              total.share(Ridge), static_cast<double>(total.mountains()) / total.land, borderShare);
        for (auto it = total.biomes.cbegin(); it != total.biomes.cend(); ++it) {
            if (bandOf(ruggednessOf(it.key())) != Lowland) {
                qInfo("  %-28s %.4f", qPrintable(it.key()), static_cast<double>(it.value()) / total.land);
            }
        }
        // Measured: edge 0.112, slope 0.102, ridge 0.046, all 0.259 (one biome 0.274 before, chain
        // sharpness 7 instead of 5).
        const double mountains = static_cast<double>(total.mountains()) / total.land;
        QVERIFY2(mountains > 0.18 && mountains < 0.30, qPrintable(QString::number(mountains)));
        QVERIFY2(total.share(Ridge) > 0.015 && total.share(Ridge) < 0.07, qPrintable(QString::number(total.share(Ridge))));
        QVERIFY(total.share(Ridge) < total.share(Slope));
        QVERIFY(total.share(Slope) > 0.05);
        QVERIFY(total.share(Edge) > 0.05);
        QCOMPARE(total.biomes.value(u"qtcraft:mountains"_s), 0);
        for (const QcBiomeDefinition &biome : m_content->worldgen().biomes()) {
            if (biome.dimension.isEmpty() && !biome.cave.cave && bandOf(biome.ruggedness) != Lowland && biome.firstVersion == 4) {
                QVERIFY2(total.biomes.value(biome.name) > 0, qPrintable(biome.name));
            }
        }
        QVERIFY2(borderShare > 0.075, qPrintable(QString::number(borderShare)));
    }

    // The bands rise towards the ridge on every seed (decision E-1461): the mean height of the
    // edge lies above the lowland, the slope above the edge, the ridge above the slope.
    void bandsRiseTowardsTheRidge()
    {
        for (const qint64 seed : {qint64{7}, qint64{42}, QcTestUtil::randomSeed()}) {
            const BiomeSample one = sample(*terrain(m_content, seed, 4));
            qInfo("seed %lld: heights lowland %.1f edge %.1f slope %.1f ridge %.1f (samples %d %d %d %d)", static_cast<long long>(seed),
                  one.meanHeight(Lowland), one.meanHeight(Edge), one.meanHeight(Slope), one.meanHeight(Ridge), one.bands[Lowland],
                  one.bands[Edge], one.bands[Slope], one.bands[Ridge]);
            for (int band = Edge; band < Bands; ++band) {
                // A band with only a handful of samples says little.
                if (one.bands[band] >= 10 && one.bands[band - 1] >= 10) {
                    QVERIFY2(one.meanHeight(band) > one.meanHeight(band - 1) + 4.0, qPrintable(u"seed %1 band %2"_s.arg(seed).arg(band)));
                }
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestBiomeDistribution)
#include "test_biome_distribution.moc"
