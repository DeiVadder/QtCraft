// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/dimensions/QcPortalParser.h"
#include "fixtures/QcServerTestFixture.h"
#include "server/dimensions/QcServerDimension.h"
#include "worldgen/end/QcEndGenerator.h"
#include "worldgen/generators/QcVersionedGenerator.h"

#include <QJsonObject>

using namespace Qt::StringLiterals;

namespace {

const QString endName = u"qtcraft:end"_s;

// The base content with the nether's portal leading to the end by its fixed arrival, as the end
// portal of stage 90.2 will.
std::shared_ptr<QcContentRegistry> contentLeadingToTheEnd()
{
    std::shared_ptr<QcContentRegistry> content = QcTestUtil::loadContent();
    const QJsonObject portal{{u"name"_s, u"qtcraft:nether"_s},
                             {u"to"_s, endName},
                             {u"block"_s, u"qtcraft:nether_portal"_s},
                             {u"frame"_s, u"qtcraft:obsidian"_s},
                             {u"link"_s, QJsonObject{{u"type"_s, u"fixed"_s}}},
                             {u"back"_s, u"spawn"_s}};
    QcResult<QcPortalDefinition> parsed = QcPortalParser::parsePortal(portal, u"qtcraft"_s);
    if (!parsed) {
        qFatal("test portal does not parse: %s", qPrintable(parsed.error()));
    }
    content->worldgen().registerPortal(std::move(*parsed));
    return content;
}

} // namespace

// The end as a dimension of a world (stage 90.3, decision E-1180): it opens with its own generator
// series, travellers arrive on the platform of obsidian at 100/49/0 off the main island, and
// /tp ... in qtcraft:end takes a player to its pillars. Ticks are stepped by hand.
class TestEndDimension : public QcServerTestFixture
{
    Q_OBJECT

private:
    QcServerDimension &end()
    {
        QcResult<QcServerDimension *> opened = m_server->openDimension(endName);
        if (!opened) {
            qFatal("the end does not open: %s", qPrintable(opened.error()));
        }
        return **opened;
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
        m_content = QcTestUtil::loadContent();
    }

    // A new world counts the end in its own series; the server generates it with its generator.
    void theEndOpensWithItsOwnSeries()
    {
        join();
        QcServerDimension &dimension = end();
        QCOMPARE(dimension.generatorVersion(), QcGeneratorVersion::end.current);
        const auto &versioned = dynamic_cast<const QcVersionedGenerator &>(dimension.world().generator());
        QVERIFY(dynamic_cast<const QcEndGenerator *>(&versioned.base()));
        QCOMPARE(dimension.generatorVersion(), 1);
    }

    // Through a portal the traveller stands on a fresh platform of obsidian, five by five, with
    // room above it, off the coast of the main island.
    void travellersArriveOnThePlatform()
    {
        m_content = contentLeadingToTheEnd();
        join();
        chat(u"/gamemode creative"_s);
        chat(u"/gamerule mobSpawning false"_s);
        const QcBlockPos inner = m_feet.offset(0, 0, 3);
        for (int across = -1; across <= 2; ++across) {
            QVERIFY(m_server->world().setBlock(inner.offset(across, -1, 0), id("qtcraft:obsidian")));
            QVERIFY(m_server->world().setBlock(inner.offset(across, 3, 0), id("qtcraft:obsidian")));
        }
        for (int up = 0; up < 3; ++up) {
            QVERIFY(m_server->world().setBlock(inner.offset(-1, up, 0), id("qtcraft:obsidian")));
            QVERIFY(m_server->world().setBlock(inner.offset(2, up, 0), id("qtcraft:obsidian")));
        }
        QVERIFY(m_server->systems().portals.lightByFire(inner.offset(1, 1, 0)));
        chat(u"/tp %1 %2 %3"_s.arg(inner.x + 0.5).arg(inner.y).arg(inner.z + 0.5));
        idle(2);

        QCOMPARE(m_client->dimensions.last(), endName);
        QVERIFY((m_client->motion.position - QcVec3{100.5, 49.0, 0.5}).length() < 0.5);
        const QcServerDimension &there = end();
        for (int dx = -2; dx <= 2; ++dx) {
            for (int dz = -2; dz <= 2; ++dz) {
                QCOMPARE(there.world().blockAt({100 + dx, 48, dz}), id("qtcraft:obsidian"));
                QCOMPARE(there.world().blockAt({100 + dx, 49, dz}), qcAirBlockId);
            }
        }
        QVERIFY(there.portals().entries().isEmpty());
    }

    // /tp in the end lands on the pillars and the exit portal of the generator.
    void teleportingShowsThePillars()
    {
        QcServerConfig config;
        config.seed = 4711;
        join(config);
        chat(u"/gamemode creative"_s);
        const QcEndGenerator generator(m_content, config.seed);
        const QcEndPillar pillar = generator.pillars().pillars().first();
        chat(u"/tp %1 %2 %3 in qtcraft:end"_s.arg(pillar.x).arg(pillar.height + 1).arg(pillar.z));
        idle(2);
        QCOMPARE(m_client->dimensions.last(), endName);
        QcServerDimension &there = end();
        there.world().loadChunk(QcBlockPos{pillar.x, 0, pillar.z}.chunk());
        there.world().loadChunk({0, 0});
        QCOMPARE(there.world().blockAt({pillar.x, pillar.height, pillar.z}), id("qtcraft:bedrock"));
        QCOMPARE(there.world().blockAt({pillar.x, pillar.height - 1, pillar.z}), id("qtcraft:obsidian"));
        QCOMPARE(there.world().blockAt({0, generator.podium().floor(), 0}), id("qtcraft:bedrock"));
        QCOMPARE(there.world().blockAt({1, generator.podium().floor(), 0}), qcAirBlockId);
    }
};

QTEST_GUILESS_MAIN(TestEndDimension)
#include "test_end_dimension.moc"
