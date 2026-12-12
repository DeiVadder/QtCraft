// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcTestUtil.h"
#include "worldgen/end/QcEndGenerator.h"

#include <QTest>

#include <cstdlib>
#include <utility>

using namespace Qt::StringLiterals;

// The chorus plants of the end's highlands (package 92.2, decision E-1364): they start only in
// chunks of the highlands, on the rock of the islands, stay within 7 blocks of their first stem,
// end in dead flowers and are the same for the same seed in any order of generation. Fixed seeds
// plus a random one per run (decision E-846), in the log; QC_TEST_SEED sets it.
class TestEndChorus : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();

    // The chunks searched: a square of the outer islands, 24 x 24 chunks.
    static constexpr int firstChunk = 64;
    static constexpr int chunkSpan = 24;

    static qint64 randomSeed()
    {
        static const qint64 seed = QcTestUtil::randomSeed();
        return seed;
    }

    static void addSeeds()
    {
        QTest::addColumn<qint64>("seed");
        for (const qint64 seed : {qint64{1}, qint64{42}, qint64{20261113}, randomSeed()}) {
            QTest::addRow("seed %lld", static_cast<long long>(seed)) << seed;
        }
    }

    bool isChorus(QcBlockId block) const { return m_content->block(block).chorus.isChorus(); }

    // The chorus cells of a generated chunk, as text, for comparing.
    QStringList chorusOf(const QcEndGenerator &end, QcChunkPos pos) const
    {
        const std::shared_ptr<QcChunk> chunk = end.generate(pos);
        QStringList cells;
        for (int y = 0; y < QcWorld::worldHeight; ++y) {
            for (int z = 0; z < 16; ++z) {
                for (int x = 0; x < 16; ++x) {
                    const QcBlockId block = chunk->block(x, y, z);
                    if (isChorus(block)) {
                        cells.append(u"%1 %2 %3 %4"_s.arg(x).arg(y).arg(z).arg(m_content->stateName(block)));
                    }
                }
            }
        }
        return cells;
    }

private slots:
    // Plants start only in highland chunks, on rock, near their start, and end in dead flowers.
    void plantsGrowOnTheHighlands_data() { addSeeds(); }
    void plantsGrowOnTheHighlands()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end(m_content, seed);
        QVERIFY2(end.warnings().isEmpty(), qPrintable(end.warnings().join(u"; "_s)));
        int plantedChunks = 0;
        int highlandChunks = 0;
        for (int cx = firstChunk; cx < firstChunk + chunkSpan; ++cx) {
            for (int cz = firstChunk; cz < firstChunk + chunkSpan; ++cz) {
                const QcChunkPos source{cx, cz};
                const QcEndIslandField field = end.islands().fieldFor(QcXzRect::ofChunk(source).grown(16));
                const bool highlands = QcEndIslands::biomeAt(field, cx * 16, cz * 16) == QcEndChorus::biome;
                highlandChunks += highlands ? 1 : 0;
                const QList<QcChorusSketch::Grown> plants = end.chorus().plantsOf(end.islands(), field, source);
                if (plants.isEmpty()) {
                    continue;
                }
                if (++plantedChunks == 1) {
                    const QcBlockPos first = plants.first().pos;
                    qInfo("seed %lld: first plant at %d %d %d", static_cast<long long>(seed), first.x, first.y, first.z);
                }
                QVERIFY2(highlands, qPrintable(u"chorus in chunk %1 %2 outside the highlands"_s.arg(cx).arg(cz)));
                for (const QcChorusSketch::Grown &grown : plants) {
                    QVERIFY(grown.pos.x >= cx * 16 - 7 && grown.pos.x < cx * 16 + 23);
                    QVERIFY(grown.pos.z >= cz * 16 - 7 && grown.pos.z < cz * 16 + 23);
                    if (grown.cell == QcChorusSketch::Cell::Flower) {
                        QCOMPARE(grown.age, QcChorusSketch::deadAge);
                    }
                }
            }
        }
        qInfo("seed %lld: %d of %d highland chunks planted", static_cast<long long>(seed), plantedChunks, highlandChunks);
        // About four in five highland chunks get a plant (count 0 to 4, columns that may miss).
        QVERIFY(highlandChunks == 0 || plantedChunks > 0);
    }

    // A generated chunk has the same stems and flowers from a second generator of the seed that
    // generates the chunks in the opposite order.
    void chunksAreTheSameForTheSeed_data() { addSeeds(); }
    void chunksAreTheSameForTheSeed()
    {
        QFETCH(qint64, seed);
        QList<QcChunkPos> chunks;
        for (int cx = firstChunk + chunkSpan - 1; cx >= firstChunk; cx -= 3) {
            for (int cz = firstChunk; cz < firstChunk + chunkSpan; cz += 3) {
                chunks.append({cx, cz});
            }
        }

        const QcEndGenerator first(m_content, seed);
        QList<QStringList> forward;
        for (const QcChunkPos pos : std::as_const(chunks)) {
            forward.append(chorusOf(first, pos));
        }
        const QcEndGenerator second(m_content, seed);
        int cells = 0;
        for (qsizetype i = chunks.size() - 1; i >= 0; --i) {
            QCOMPARE(chorusOf(second, chunks.at(i)), forward.at(i));
            cells += static_cast<int>(forward.at(i).size());
        }
        qInfo("seed %lld: %d chorus cells", static_cast<long long>(seed), cells);
    }

    // Outside the outer islands (the main island and the ring round it) no chorus grows.
    void noChorusNearTheMainIsland()
    {
        const QcEndGenerator end(m_content, 1);
        for (int cx = -4; cx <= 4; ++cx) {
            QVERIFY(chorusOf(end, {cx, 0}).isEmpty());
        }
    }
};

QTEST_GUILESS_MAIN(TestEndChorus)
#include "test_end_chorus.moc"
