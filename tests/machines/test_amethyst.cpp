// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/camera/QcFovEffect.h"
#include "clientcore/player/QcClientSpyglass.h"
#include "common/blockrules/QcBlockRules.h"
#include "common/physics/QcPhysics.h"
#include "common/world/QcLightVolume.h"
#include "fixtures/QcTestUtil.h"
#include "machines/QcEnchantingFixture.h"
#include "server/projectiles/QcProjectileManager.h"
#include "server/signal/QcMovingBlocks.h"

#include <QSet>
#include <QTest>

#include <cmath>

using namespace Qt::StringLiterals;

// Amethyst, tinted glass and the spyglass (package 101.4, decisions E-1528 to E-1531): budding
// amethyst grows buds through four stages on random ticks, the cluster drops four shards with a
// pickaxe (fortune multiplies them) and two otherwise, buds and budding amethyst drop nothing,
// pistons break budding amethyst and buds, a projectile makes amethyst chime, tinted glass keeps
// light out, the recipes, and the spyglass on the client. Ticks are stepped by hand.
class TestAmethyst : public QcEnchantingFixture
{
    Q_OBJECT

private:
    // The items of `name` the player holds or that lie in the world.
    int gathered(const char *name) { return countOf(item(name)) + droppedCount(item(name)); }

    // Places `block` (a state) east of the player, mines it with the held tool and returns how
    // many of `drop` came of it.
    int minedDrops(const QString &block, const char *drop)
    {
        const int before = gathered(drop);
        const QcBlockPos pos = tablePos();
        putAt(pos, state(block));
        mine(pos);
        ticks(1);
        return gathered(drop) - before;
    }

    // Holds a new `tool` with `enchantment` (level 1) and lets the client see it.
    void holdEnchanted(const QString &tool, const QString &enchantment)
    {
        hold(tool);
        chat(u"/enchant "_s + enchantment);
        ticks(2);
        QVERIFY(!player().inventory.selectedStack().enchantments().isEmpty());
    }

    QString nameAt(QcBlockPos pos) const { return m_content->block(*m_server->world().blockAt(pos)).name.section(u':', 1); }

private slots:
    void cleanup() { closeWorld(); }

    // A budding block in the air grows a bud on random ticks, which grows up to a cluster facing
    // out of the face it grows on.
    void buddingAmethystGrowsBudsToClusters()
    {
        QcServerConfig config;
        config.limits.randomTicksPerSection = 4096;
        config.limitsFromServer = true;
        buildArea(config);
        const QcBlockPos budding = at(6, 3, 6);
        putAt(budding, state(u"budding_amethyst"_s));
        QSet<QString> seen;
        std::optional<QcBlockPos> cluster;
        for (int tick = 0; tick < 2000 && !cluster; ++tick) {
            ticks(1);
            for (const QcBlockFace face : qcAllBlockFaces) {
                const QcBlockPos next = qcNeighbour(budding, face);
                const QString name = nameAt(next);
                if (name == u"air"_s) {
                    continue;
                }
                seen.insert(name);
                QCOMPARE(m_content->property(*m_server->world().blockAt(next), u"facing"_s), QcBlockRules::faceName(face));
                if (name == u"amethyst_cluster"_s) {
                    cluster = next;
                }
            }
        }
        QVERIFY(cluster);
        QVERIFY(seen.contains(u"small_amethyst_bud"_s));
        QCOMPARE(nameAt(budding), u"budding_amethyst"_s);
        // The cluster glows with 5, a small bud with 1.
        QCOMPARE(QcLightVolume::blockLightAt(m_server->world(), *cluster), 5);
        QCOMPARE(m_content->block(*m_content->blockId(u"qtcraft:small_amethyst_bud"_s)).lightLevel, 1);
        QCOMPARE(m_content->block(*m_content->blockId(u"qtcraft:large_amethyst_bud"_s)).lightLevel, 4);

        // Without its budding block behind it, the cluster falls off.
        chat(u"/setblock %1 %2 %3 air"_s.arg(budding.x).arg(budding.y).arg(budding.z));
        ticks(4);
        QCOMPARE(nameAt(*cluster), u"air"_s);
    }

    // Clusters: 4 shards with a pickaxe, 2 by hand, more with fortune. Buds give nothing without
    // silk touch; budding amethyst never gives anything.
    void clustersDropShards()
    {
        buildArea();
        chat(u"/gamemode survival"_s);
        const QString cluster = u"amethyst_cluster[facing=up]"_s;
        QCOMPARE(minedDrops(cluster, "qtcraft:amethyst_shard"), 2);
        hold(u"iron_pickaxe"_s);
        QCOMPARE(minedDrops(cluster, "qtcraft:amethyst_shard"), 4);
        QCOMPARE(minedDrops(u"large_amethyst_bud[facing=up]"_s, "qtcraft:amethyst_shard"), 0);
        QCOMPARE(minedDrops(u"large_amethyst_bud[facing=up]"_s, "qtcraft:large_amethyst_bud"), 0);
        QCOMPARE(minedDrops(u"budding_amethyst"_s, "qtcraft:budding_amethyst"), 0);
        QCOMPARE(minedDrops(u"amethyst_block"_s, "qtcraft:amethyst_block"), 1);

        holdEnchanted(u"diamond_pickaxe"_s, u"fortune"_s);
        int total = 0;
        int most = 0;
        for (int i = 0; i < 30; ++i) {
            const int shards = minedDrops(cluster, "qtcraft:amethyst_shard");
            QCOMPARE(shards % 4, 0);
            total += shards;
            most = std::max(most, shards);
        }
        QVERIFY2(most > 4, qPrintable(u"fortune gave %1 shards in 30 clusters"_s.arg(total)));
    }

    // Silk touch takes clusters and buds, but never budding amethyst.
    void silkTouchTakesClustersAndBuds()
    {
        buildArea();
        chat(u"/gamemode survival"_s);
        const QString cluster = u"amethyst_cluster[facing=up]"_s;
        holdEnchanted(u"diamond_pickaxe"_s, u"silk_touch"_s);
        QCOMPARE(minedDrops(cluster, "qtcraft:amethyst_cluster"), 1);
        QCOMPARE(minedDrops(u"small_amethyst_bud[facing=up]"_s, "qtcraft:small_amethyst_bud"), 1);
        QCOMPARE(minedDrops(u"budding_amethyst"_s, "qtcraft:budding_amethyst"), 0);
    }

    // A piston breaks budding amethyst (nothing drops) and a bud in front of it; it pushes a
    // block of amethyst.
    void pistonsBreakBuddingAmethyst()
    {
        buildArea();
        put(3, 0, 8, u"lever[attach=floor]"_s);
        put(4, 0, 8, u"signal_piston[facing=east]"_s);
        put(5, 0, 8, u"budding_amethyst"_s);
        put(3, 0, 4, u"lever[attach=floor]"_s);
        put(4, 0, 4, u"signal_piston[facing=east]"_s);
        put(5, 0, 4, u"amethyst_block"_s);
        put(3, 0, 12, u"lever[attach=floor]"_s);
        put(4, 0, 12, u"signal_piston[facing=east]"_s);
        put(5, 0, 12, u"amethyst_cluster[facing=up]"_s);
        ticks(1);
        flip(3, 0, 8);
        flip(3, 0, 4);
        flip(3, 0, 12);
        ticks(QcMovingBlocks::moveTicks + 4);
        QVERIFY(!isBlock(5, 0, 12, "amethyst_cluster"));
        QVERIFY(!isBlock(6, 0, 12, "amethyst_cluster"));
        QVERIFY(!isBlock(5, 0, 8, "budding_amethyst"));
        QVERIFY(!isBlock(6, 0, 8, "budding_amethyst"));
        QCOMPARE(droppedCount(item("qtcraft:budding_amethyst")), 0);
        QVERIFY(isBlock(6, 0, 4, "amethyst_block"));
    }

    // An arrow hitting amethyst sounds its chime where it hits.
    void projectilesMakeAmethystChime()
    {
        buildArea();
        const QcBlockPos block = at(6, 0, 6);
        putAt(block, state(u"amethyst_block"_s));
        const QcVec3 from{block.x + 0.5, block.y + 4.0, block.z + 0.5};
        m_server->entities().projectiles().launch({player().id, u"qtcraft:arrow"_s, from, {0.0, -25.0, 0.0}, QcProjectilePickup::Never, 1.0},
                                                  m_server->entities().newId());
        ticks(6);
        QcTestUtil::pump();
        QVERIFY(m_client->sounds.contains(u"qtcraft:block.amethyst.chime"_s));
    }

    // Glowstone lights the cells beside glass, but none beside tinted glass.
    void tintedGlassKeepsLightOut()
    {
        buildArea();
        put(4, 1, 4, u"glowstone"_s);
        put(5, 1, 4, u"glass"_s);
        put(4, 1, 8, u"glowstone"_s);
        put(5, 1, 8, u"tinted_glass"_s);
        QCOMPARE(QcLightVolume::blockLightAt(m_server->world(), at(6, 1, 4)), 13);
        QCOMPARE(QcLightVolume::blockLightAt(m_server->world(), at(5, 1, 8)), 0);
        const QcBlockDefinition &tinted = m_content->block(*m_content->blockId(u"qtcraft:tinted_glass"_s));
        QCOMPARE(tinted.lightOpacity, 15);
        QVERIFY(!tinted.opaque);
    }

    // The recipes: four shards make a block, four shards around glass two tinted glass, two
    // shards over a copper ingot a spyglass.
    void recipesLikeTheReference()
    {
        const QString shard = u"amethyst_shard"_s;
        QCOMPARE(crafted({{0, shard}, {1, shard}, {2, shard}, {3, shard}}, 2), std::pair(u"qtcraft:amethyst_block"_s, 1));
        QCOMPARE(crafted({{1, shard}, {3, shard}, {4, u"glass"_s}, {5, shard}, {7, shard}}, 3), std::pair(u"qtcraft:tinted_glass"_s, 2));
        QCOMPARE(crafted({{1, shard}, {4, shard}, {7, u"copper_ingot"_s}}, 3), std::pair(u"qtcraft:spyglass"_s, 1));
        QCOMPARE(crafted({{1, shard}, {4, u"copper_ingot"_s}, {7, shard}}, 3), (std::pair<QString, int>{}));
    }

    // The spyglass zooms ten times while raised and lowers when the slot changes, the glass
    // leaves the hand or a minute is over.
    void spyglassZoomsOnTheClient()
    {
        const QcItemDefinition &glass = m_content->item(item("qtcraft:spyglass"));
        QVERIFY(glass.spyglass);
        QCOMPARE(glass.maxStack, 1);
        QcClientSpyglass spyglass;
        QVERIFY(!spyglass.raise(m_content->item(item("qtcraft:amethyst_shard")), 0));
        QVERIFY(spyglass.raise(glass, 2));
        QVERIFY(!spyglass.raise(glass, 2));
        QCOMPARE(spyglass.zoom(), 0.1);
        QcFovEffect fov;
        QCOMPARE(fov.target({.sprinting = true, .zoom = spyglass.zoom()}), 0.1);
        QVERIFY(!spyglass.tick(&glass, 2));
        QVERIFY(spyglass.tick(&glass, 3));
        QVERIFY(!spyglass.raised());
        QCOMPARE(spyglass.zoom(), 1.0);

        QVERIFY(spyglass.raise(glass, 0));
        QVERIFY(spyglass.tick(nullptr, 0));
        QVERIFY(spyglass.raise(glass, 0));
        const int minute = static_cast<int>(std::lround(glass.spyglass->seconds * QcPhysics::tickRate));
        for (int tick = 1; tick < minute; ++tick) {
            QVERIFY(!spyglass.tick(&glass, 0));
        }
        QVERIFY(spyglass.tick(&glass, 0));
        QVERIFY(!spyglass.lower());
    }
};

QTEST_GUILESS_MAIN(TestAmethyst)
#include "test_amethyst.moc"
