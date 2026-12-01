// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcMultifaceRules.h"
#include "common/world/QcChunk.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/caves/QcGlowLichen.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

#include <QTest>

#include <array>

using namespace Qt::StringLiterals;

// The glow lichen of overworld version 4 (package 101.5, decision E-1536): every chunk tries 83 to
// 126 times (the reference's 104 to 157 for 320 blocks of height, scaled to 256) to grow lichen
// from a cave cell at least 13 blocks below the surface onto the ceiling or a wall of stone, tuff,
// granite, calcite or deepslate, and spreads it once with a chance of one half. Every covered side
// lies on a solid block; version 3 has none; a chunk grows the same every time. Fixed seeds plus
// one random seed per run (decision E-846).
class TestGlowLichen : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    const qint64 m_randomSeed = QcTestUtil::randomSeed();
    static constexpr std::array<qint64, 3> fixedSeeds{7, 42, 20261017};
    static constexpr int window = 4;

    // What the lichen of a window of chunks looks like.
    struct Census
    {
        int cells = 0;
        int sides = 0;
        int unheld = 0;
        int floors = 0;

        Census &operator+=(const Census &other)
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
                    const QcBlockId id = chunk.block(x, y, z);
                    if (!m_content->isSameBlock(id, lichen())) {
                        continue;
                    }
                    ++census.cells;
                    for (const QcBlockFace face : qcAllBlockFaces) {
                        if (m_content->property(id, QcMultifaceRules::propertyOf(face)) != u"true"_s) {
                            continue;
                        }
                        ++census.sides;
                        census.unheld += held(chunk, x, y, z, face) ? 0 : 1;
                        census.floors += face == QcBlockFace::Down ? 1 : 0;
                    }
                }
            }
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
        const Census found = census(generator);
        qInfo("seed %lld: %d lichen cells, %d sides, %d on floors", static_cast<long long>(seed), found.cells, found.sides, found.floors);

        // Caves are in every window of 16 chunks; the lichen of a few dozen tries finds them.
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
