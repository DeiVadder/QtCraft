// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcBlockRules.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/world/QcChunk.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/caves/QcGlowLichen.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

#include <QTest>

#include <algorithm>
#include <array>
#include <cstdlib>

using namespace Qt::StringLiterals;

// The glow lichen of overworld version 4 (package 101.5, decision E-1536): every chunk tries 83 to
// 126 times (the reference's 104 to 157 for 320 blocks of height, scaled to 256) to grow lichen
// from a cave cell at least 13 blocks below the surface onto the ceiling or a wall of stone, tuff,
// granite, calcite or deepslate, and spreads it once with a chance of one half. Every covered side
// lies on a solid block; version 3 has none; a chunk grows the same every time. Fixed seeds plus
// one random seed per run (decision E-846); seed 710843805 has little cave room near the origin.
class TestGlowLichen : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    const qint64 m_randomSeed = QcTestUtil::randomSeed();
    static constexpr std::array<qint64, 4> fixedSeeds{7, 42, 20261017, 710843805};
    static constexpr int window = 4;
    // Open cells deep enough for lichen that a sample of chunks gathers: a try starts in one with
    // a chance of cells / (256 * 256) per chunk, so these give about 30 starts. A fixed window of
    // chunks may hold only a third of that and then grows too few cells to say anything.
    static constexpr int sampledCaveCells = 20000;

    // What the lichen of a window of chunks looks like.
    struct Census
    {
        int cells = 0;
        int sides = 0;
        int unheld = 0;
        int floors = 0;

        Census &operator+=(Census other)
        {
            cells += other.cells;
            sides += other.sides;
            unheld += other.unheld;
            floors += other.floors;
            return *this;
        }
    };

    QcBlockId lichen() const { return *m_content->blockId(u"qtcraft:glow_lichen"_s); }

    // Whether the side `face` of the cell (x, y, z) of `chunk` lies on a solid block; a side on the
    // chunk's border counts as held (its neighbour is not in the chunk).
    bool held(const QcChunk &chunk, int x, int y, int z, QcBlockFace face) const
    {
        const QcBlockPos beside = qcNeighbour({x, y, z}, face);
        if (beside.x < 0 || beside.z < 0 || beside.x >= QcWorld::chunkSize || beside.z >= QcWorld::chunkSize) {
            return true;
        }
        return m_content->block(chunk.block(beside.x, beside.y, beside.z)).solid;
    }

    // The lichen of the chunks around the origin, ring by ring until they hold enough cave room.
    struct Sample
    {
        Census census;
        int caveCells = 0;
        int chunks = 0;
    };

    Sample sample(const QcTerrainGenerator &generator) const
    {
        Sample sample;
        for (int ring = 0; ring < 8 && sample.caveCells < sampledCaveCells; ++ring) {
            const QList<QcChunkPos> ringChunks = ringAround(ring);
            for (const QcChunkPos pos : ringChunks) {
                const std::shared_ptr<QcChunk> chunk = generator.generate(pos);
                sample.census += countChunk(*chunk);
                sample.caveCells += caveCells(generator, *chunk);
                ++sample.chunks;
            }
        }
        return sample;
    }

    // The chunks at a distance of `ring` chunks (Chebyshev) from the origin.
    static QList<QcChunkPos> ringAround(int ring)
    {
        QList<QcChunkPos> positions;
        for (int cz = -ring; cz <= ring; ++cz) {
            for (int cx = -ring; cx <= ring; ++cx) {
                if (std::max(std::abs(cx), std::abs(cz)) == ring) {
                    positions.append({cx, cz});
                }
            }
        }
        return positions;
    }

    // The open cells of `chunk` deep enough below their column's surface for lichen to start in.
    int caveCells(const QcTerrainGenerator &generator, const QcChunk &chunk) const
    {
        const int depth = m_content->worldgen().terrainSettings().lichen.depth;
        int cells = 0;
        for (int z = 0; z < QcWorld::chunkSize; ++z) {
            for (int x = 0; x < QcWorld::chunkSize; ++x) {
                const int top = generator.column(chunk.pos().x * QcWorld::chunkSize + x, chunk.pos().z * QcWorld::chunkSize + z).height - depth;
                for (int y = 1; y <= std::min(top, QcWorld::worldHeight - 1); ++y) {
                    cells += chunk.block(x, y, z) == qcAirBlockId ? 1 : 0;
                }
            }
        }
        return cells;
    }

    Census census(const QcTerrainGenerator &generator) const
    {
        Census census;
        for (int cz = 0; cz < window; ++cz) {
            for (int cx = 0; cx < window; ++cx) {
                census += countChunk(*generator.generate({cx, cz}));
            }
        }
        return census;
    }

    Census countChunk(const QcChunk &chunk) const
    {
        Census census;
        for (int y = 1; y < QcWorld::worldHeight - 1; ++y) {
            for (int z = 0; z < QcWorld::chunkSize; ++z) {
                for (int x = 0; x < QcWorld::chunkSize; ++x) {
                    census += countCell(chunk, x, y, z);
                }
            }
        }
        return census;
    }

    // The census of the single cell (x, y, z) of `chunk`: empty unless it holds lichen.
    Census countCell(const QcChunk &chunk, int x, int y, int z) const
    {
        Census census;
        const QcBlockId id = chunk.block(x, y, z);
        if (!m_content->isSameBlock(id, lichen())) {
            return census;
        }
        ++census.cells;
        for (const QcBlockFace face : qcAllBlockFaces) {
            if (m_content->property(id, QcBlockRules::faceName(face)) != u"true"_s) {
                continue;
            }
            ++census.sides;
            census.unheld += held(chunk, x, y, z, face) ? 0 : 1;
            census.floors += face == QcBlockFace::Down ? 1 : 0;
        }
        return census;
    }

    // Whether the chunks `a` and `b` hold the same blocks.
    static bool same(const QcChunk &a, const QcChunk &b)
    {
        for (int y = 0; y < QcWorld::worldHeight; ++y) {
            for (int z = 0; z < QcWorld::chunkSize; ++z) {
                for (int x = 0; x < QcWorld::chunkSize; ++x) {
                    if (a.block(x, y, z) != b.block(x, y, z)) {
                        return false;
                    }
                }
            }
        }
        return true;
    }

private slots:
    void growsOnCeilingsAndWallsInVersion4_data()
    {
        QTest::addColumn<qint64>("seed");
        for (const qint64 seed : fixedSeeds) {
            QTest::addRow("seed %lld", static_cast<long long>(seed)) << seed;
        }
        QTest::addRow("random seed %lld", static_cast<long long>(m_randomSeed)) << m_randomSeed;
    }

    void growsOnCeilingsAndWallsInVersion4()
    {
        QFETCH(qint64, seed);
        QcTerrainGenerator generator(m_content, seed);
        generator.setVersion(QcGlowLichen::firstVersion);
        const Sample sampled = sample(generator);
        const Census &found = sampled.census;
        qInfo("seed %lld: %d chunks, %d cave cells, %d lichen cells, %d sides, %d on floors", static_cast<long long>(seed),
              sampled.chunks, sampled.caveCells, found.cells, found.sides, found.floors);

        // The lichen of about 30 starts in caves finds a wall or ceiling most of the time.
        QVERIFY2(sampled.caveCells >= sampledCaveCells, qPrintable(QString::number(sampled.caveCells)));
        QVERIFY2(found.cells >= 10, qPrintable(QString::number(found.cells)));
        QVERIFY(found.sides >= found.cells);
        QCOMPARE(found.unheld, 0);
        // Only a spread reaches a floor, and only now and then.
        QVERIFY2(found.floors * 4 <= found.sides, qPrintable(QString::number(found.floors)));
    }

    void noneBeforeVersion4()
    {
        QcTerrainGenerator generator(m_content, fixedSeeds[0]);
        generator.setVersion(QcGlowLichen::firstVersion - 1);
        QCOMPARE(census(generator).cells, 0);
    }

    void aChunkGrowsTheSameEveryTime()
    {
        QcTerrainGenerator first(m_content, m_randomSeed);
        QcTerrainGenerator second(m_content, m_randomSeed);
        for (const QcChunkPos pos : {QcChunkPos{0, 0}, QcChunkPos{-3, 5}}) {
            const std::shared_ptr<QcChunk> a = first.generate(pos);
            const std::shared_ptr<QcChunk> b = second.generate(pos);
            // Generated twice by the same generator too.
            const std::shared_ptr<QcChunk> c = first.generate(pos);
            QVERIFY(same(*a, *b));
            QVERIFY(same(*a, *c));
        }
    }
};

QTEST_GUILESS_MAIN(TestGlowLichen)
#include "test_glow_lichen.moc"
