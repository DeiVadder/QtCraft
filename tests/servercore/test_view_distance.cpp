// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/physics/QcPhysics.h"
#include "common/world/QcViewDistance.h"
#include "fixtures/QcServerTestFixture.h"
#include "server/chunks/QcChunkStreaming.h"

#include <QSet>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;

// Long view distances on the server (decisions E-1320, E-1321): the chunks a client gets per tick
// grow with its view, and a client gets every chunk of its view once.
class TestViewDistance : public QcServerTestFixture
{
    Q_OBJECT

private slots:
    void theChunkBudgetGrowsWithTheView()
    {
        QCOMPARE(QcChunkStreaming::chunksPerTickFor(32, 1), 32);
        QCOMPARE(QcChunkStreaming::chunksPerTickFor(32, QcViewDistance::standard + 1), 32);
        // The usual views up to 16 chunks with their ring for meshing keep the base.
        QCOMPARE(QcChunkStreaming::chunksPerTickFor(32, 16 + 1), 32);
        QCOMPARE(QcChunkStreaming::chunksPerTickFor(32, QcViewDistance::longest + 1), 64);
        QCOMPARE(QcChunkStreaming::chunksPerTickFor(32, QcViewDistance::extreme + 1), 128);
        QCOMPARE(QcChunkStreaming::chunksPerTickFor(1, 0), 1);
    }

    // A long view gets its whole budget in one tick once enough of its chunks are there: the
    // chunks are loaded at once, so the count does not depend on the speed of the generation.
    void aLongViewGetsItsBudgetPerTick()
    {
        // The longest usual view distance of the game, hosted with its ring for meshing.
        m_viewDistance = QcViewDistance::longest + 1;
        QcServerConfig config;
        config.chunksPerTick = 8;
        join(config);
        QVERIFY(m_client->entityId != 0);
        const int budget = QcChunkStreaming::chunksPerTickFor(config.chunksPerTick, m_viewDistance);
        QCOMPARE(budget, 16);

        // Far more chunks around the player than the client has and one tick sends.
        const QcChunkPos centre = QcPhysics::chunkContaining(m_client->motion.position);
        const int around = 5;
        for (int dx = -around; dx <= around; ++dx) {
            for (int dz = -around; dz <= around; ++dz) {
                QVERIFY(m_server->world().loadChunk({centre.x + dx, centre.z + dz}));
            }
        }
        const qsizetype side = 2 * around + 1;
        QVERIFY(m_client->chunks.size() + budget < side * side);

        const qsizetype before = m_client->chunks.size();
        ticks(1);
        QCOMPARE(m_client->chunks.size() - before, qsizetype{budget});
    }

    // Every chunk of a view once, all of them within it.
    void aViewIsStreamedOnceAndWithin()
    {
        m_viewDistance = 3;
        join();
        const qsizetype side = 2 * m_viewDistance + 1;
        const qsizetype wanted = side * side;
        // Ticks by hand; the generation runs in the background, so the loop waits for its chunks.
        QVERIFY(QTest::qWaitFor([&] {
            ticks(1);
            return m_client->chunks.size() >= wanted;
        }, 30'000));
        ticks(5);

        const QSet<QcChunkPos> received(m_client->chunks.cbegin(), m_client->chunks.cend());
        QCOMPARE(m_client->chunks.size(), wanted);
        QCOMPARE(received.size(), wanted);
        const QcChunkPos centre = QcPhysics::chunkContaining(m_client->motion.position);
        QVERIFY(std::ranges::all_of(received, [&](QcChunkPos pos) { return qcChunkDistance(pos, centre) <= m_viewDistance; }));
    }
};

QTEST_GUILESS_MAIN(TestViewDistance)
#include "test_view_distance.moc"
