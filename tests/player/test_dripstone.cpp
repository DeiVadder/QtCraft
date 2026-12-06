// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcDripstoneRules.h"
#include "fixtures/QcPlayerUseFixture.h"
#include "server/plants/QcDripstoneGrowth.h"

using namespace Qt::StringLiterals;
using QcDripstoneRules::Thickness;

// Pointed dripstone (package 101.3, decisions E-1516, E-1517): the blocks from the data, spikes
// placed by a player that point the way the player looks and thicken towards their base, water,
// lava and mud above a stalactite dripping into a cauldron or drying, the growth of stalactite
// and stalagmite, a stalactite falling when its hold breaks, the stalagmite's harder landing and
// the lava bucket filling a cauldron that then sets bodies alight. Ticks are stepped by hand; the
// random draws of the growth are given.
class TestDripstone : public QcPlayerUseFixture
{
    Q_OBJECT

private:
    QcBlockId spike(QcBlockFace towards, Thickness thickness) const
    {
        return QcDripstoneRules::spikeState(*m_content, id("qtcraft:pointed_dripstone"), towards, thickness);
    }

    std::optional<Thickness> thicknessAt(QcBlockPos pos) const { return QcDripstoneRules::thickness(*m_content, *m_server->world().blockAt(pos)); }

    QcDripstoneGrowth growth() const { return QcDripstoneGrowth(m_content); }

    QcDripstoneGrowth::SetBlock setter()
    {
        return [this](QcBlockPos pos, QcBlockId block) {
            putAt(pos, block);
            return true;
        };
    }

    // A stalactite of one block two above `floor`, under a block of dripstone with `liquid`
    // above it; returns the stalactite's position.
    QcBlockPos stalactiteOver(QcBlockPos floor, const char *liquid)
    {
        putAt(floor.offset(0, 2, 0), spike(QcBlockFace::Down, Thickness::Tip));
        putAt(floor.offset(0, 3, 0), id("qtcraft:dripstone_block"));
        putAt(floor.offset(0, 4, 0), id(liquid));
        return floor.offset(0, 2, 0);
    }

    QString level(QcBlockPos pos) const { return propertyAt(pos, u"level"_s); }

private slots:
    void init()
    {
        join();
        chat(u"/gamemode survival"_s);
    }

    void blocksComeFromTheData()
    {
        const QcBlockDefinition &pointed = m_content->block(id("qtcraft:pointed_dripstone"));
        QVERIFY(pointed.dripstone.isSpike());
        QCOMPARE(pointed.dripstone.block, u"qtcraft:dripstone_block"_s);
        QCOMPARE(pointed.dripstone.clay, u"qtcraft:clay"_s);
        QCOMPARE(pointed.hardness, 1.5);
        QCOMPARE(pointed.landingDamage, 6.0);
        QCOMPARE(pointed.landingDamageMax, 6.0);
        QVERIFY(pointed.hasRandomTicks());
        QCOMPARE(m_content->block(id("qtcraft:dripstone_block")).hardness, 1.5);
        QVERIFY(!m_content->block(id("qtcraft:dripstone_block")).dripstone.isSpike());

        const QcCauldronDefinition &cauldron = m_content->block(id("qtcraft:cauldron")).cauldron;
        QCOMPARE(cauldron.lava, u"qtcraft:lava_cauldron"_s);
        QCOMPARE(cauldron.lavaBucket, u"qtcraft:lava_bucket"_s);

        // Four pieces make a block.
        const std::pair<QString, int> block = crafted({{0, u"pointed_dripstone"_s}, {1, u"pointed_dripstone"_s}, {3, u"pointed_dripstone"_s}, {4, u"pointed_dripstone"_s}}, 3);
        QCOMPARE(block.first, u"qtcraft:dripstone_block"_s);
        QCOMPARE(block.second, 1);
    }

    void spikesPointTheWayThePlayerLooks()
    {
        // Looking down onto the floor: stalagmites that thicken towards their base.
        const QcBlockPos floor = m_feet.offset(2, -1, 0);
        hold(u"pointed_dripstone"_s, 8);
        send(QcMsg::UseItem{.target = floor, .face = QcBlockFace::Up, .view = QcMsg::UseItem::View{0.0F, -60.0F}});
        QCOMPARE(QcDripstoneRules::direction(*m_content, *m_server->world().blockAt(floor.offset(0, 1, 0))), QcBlockFace::Up);
        QCOMPARE(thicknessAt(floor.offset(0, 1, 0)), Thickness::Tip);
        send(QcMsg::UseItem{.target = floor.offset(0, 1, 0), .face = QcBlockFace::Up, .view = QcMsg::UseItem::View{0.0F, -60.0F}});
        send(QcMsg::UseItem{.target = floor.offset(0, 2, 0), .face = QcBlockFace::Up, .view = QcMsg::UseItem::View{0.0F, -60.0F}});
        QCOMPARE(thicknessAt(floor.offset(0, 1, 0)), Thickness::Base);
        QCOMPARE(thicknessAt(floor.offset(0, 2, 0)), Thickness::Frustum);
        QCOMPARE(thicknessAt(floor.offset(0, 3, 0)), Thickness::Tip);

        // Looking up at a ceiling: a stalactite, which merges with the stalagmite's tip below.
        const QcBlockPos ceiling = floor.offset(0, 5, 0);
        putAt(ceiling, id("qtcraft:stone"));
        send(QcMsg::UseItem{.target = ceiling, .face = QcBlockFace::Down, .view = QcMsg::UseItem::View{0.0F, 60.0F}});
        QCOMPARE(QcDripstoneRules::direction(*m_content, *m_server->world().blockAt(ceiling.offset(0, -1, 0))), QcBlockFace::Down);
        QCOMPARE(thicknessAt(ceiling.offset(0, -1, 0)), Thickness::TipMerge);
        QCOMPARE(thicknessAt(floor.offset(0, 3, 0)), Thickness::TipMerge);

        // Without a hold either way it is not placed.
        const QcBlockPos side = m_feet.offset(-2, 0, 0).offset(0, 1, 0);
        QVERIFY(!QcDripstoneRules::placement(m_server->world(), id("qtcraft:pointed_dripstone"), side, 60.0F));
    }

    void waterDripsIntoACauldron()
    {
        const QcBlockPos pot = m_feet.offset(2, 0, 0);
        putAt(pot, m_content->withProperty(id("qtcraft:cauldron"), u"level"_s, u"0"_s));
        const QcBlockPos start = stalactiteOver(pot, "qtcraft:water");
        const QcDripstoneGrowth drops = growth();
        QVERIFY(drops.isStalactiteStart(m_server->world(), start));

        // A draw above the chance drips nothing; below it a level each, up to the full cauldron.
        QVERIFY(!drops.drip(m_server->world(), start, QcDripstoneGrowth::waterDripChance, setter()));
        for (const QString &expected : {u"1"_s, u"2"_s, u"3"_s}) {
            QVERIFY(drops.drip(m_server->world(), start, 0.0, setter()));
            QCOMPARE(level(pot), expected);
        }
        QVERIFY(!drops.drip(m_server->world(), start, 0.0, setter()));

        // Through the stalactite's tip, eleven blocks down at most and only through open cells.
        QCOMPARE(drops.cauldronBelow(m_server->world(), start, id("qtcraft:water")), std::nullopt);
        putAt(pot, m_content->withProperty(id("qtcraft:cauldron"), u"level"_s, u"0"_s));
        QCOMPARE(drops.cauldronBelow(m_server->world(), start, id("qtcraft:water")), pot);
        putAt(pot.offset(0, 1, 0), id("qtcraft:stone"));
        QCOMPARE(drops.cauldronBelow(m_server->world(), start, id("qtcraft:water")), std::nullopt);
    }

    void lavaFillsAnEmptyCauldronAndMudDries()
    {
        const QcBlockPos pot = m_feet.offset(2, 0, 0);
        putAt(pot, m_content->withProperty(id("qtcraft:cauldron"), u"level"_s, u"1"_s));
        const QcBlockPos start = stalactiteOver(pot, "qtcraft:lava");
        const QcDripstoneGrowth drops = growth();

        // Lava drips less often and only into an empty cauldron, which it fills at once.
        QVERIFY(!drops.drip(m_server->world(), start, 0.0, setter()));
        putAt(pot, m_content->withProperty(id("qtcraft:cauldron"), u"level"_s, u"0"_s));
        QVERIFY(!drops.drip(m_server->world(), start, QcDripstoneGrowth::lavaDripChance, setter()));
        QVERIFY(drops.drip(m_server->world(), start, QcDripstoneGrowth::lavaDripChance - 0.001, setter()));
        QCOMPARE(blockNameAt(pot), u"qtcraft:lava_cauldron"_s);
        QCOMPARE(level(pot), u"3"_s);

        // Mud above the block it hangs from dries into clay.
        putAt(start.offset(0, 2, 0), id("qtcraft:mud"));
        QVERIFY(drops.drip(m_server->world(), start, 0.0, setter()));
        QCOMPARE(blockNameAt(start.offset(0, 2, 0)), u"qtcraft:clay"_s);
    }

    void stalactiteAndStalagmiteGrow()
    {
        const QcBlockPos floor = m_feet.offset(2, 0, 0);
        const QcBlockPos start = stalactiteOver(floor, "qtcraft:water");
        const QcDripstoneGrowth growing = growth();

        // Its own tip a block down; then, with that block gone again, a new stalagmite on the
        // floor below.
        QVERIFY(growing.grow(m_server->world(), start, true, setter()));
        QCOMPARE(*m_server->world().blockAt(floor.offset(0, 1, 0)), spike(QcBlockFace::Down, Thickness::Tip));
        putAt(floor.offset(0, 1, 0), qcAirBlockId);
        QVERIFY(growing.grow(m_server->world(), start, false, setter()));
        QCOMPARE(*m_server->world().blockAt(floor), spike(QcBlockFace::Up, Thickness::Tip));

        // The stalagmite grows up to the stalactite's tip, and the two tips merge.
        QVERIFY(growing.grow(m_server->world(), start, false, setter()));
        QCOMPARE(*m_server->world().blockAt(floor.offset(0, 1, 0)), spike(QcBlockFace::Up, Thickness::Tip));
        QVERIFY(growing.grow(m_server->world(), start, false, setter()));
        QCOMPARE(*m_server->world().blockAt(floor.offset(0, 1, 0)), spike(QcBlockFace::Up, Thickness::TipMerge));
        QCOMPARE(*m_server->world().blockAt(start), spike(QcBlockFace::Down, Thickness::TipMerge));

        // Without water above it does not grow.
        putAt(start.offset(0, 2, 0), id("qtcraft:stone"));
        putAt(floor.offset(0, 1, 0), qcAirBlockId);
        QVERIFY(!growing.grow(m_server->world(), start, true, setter()));
    }

    void aStalactiteFallsWhenItsHoldBreaks()
    {
        const QcBlockPos holder = m_feet.offset(2, 3, 0);
        putAt(holder, id("qtcraft:dripstone_block"));
        putAt(holder.offset(0, -1, 0), spike(QcBlockFace::Down, Thickness::Frustum));
        putAt(holder.offset(0, -2, 0), spike(QcBlockFace::Down, Thickness::Tip));
        hold(u"wooden_pickaxe"_s);
        mine(holder);
        ticks(1);
        QVERIFY(!m_server->fallingBlocks().all().isEmpty());
        ticks(40);
        // A stalactite has no hold on the floor: it breaks into its item.
        QVERIFY(m_server->fallingBlocks().all().isEmpty());
        for (int dy = 0; dy <= 3; ++dy) {
            QVERIFY(!QcDripstoneRules::isSpike(*m_content, *m_server->world().blockAt(m_feet.offset(2, dy, 0))));
        }
    }

    void aStalagmiteMakesAFallHurtMore()
    {
        // A shaft three blocks deep onto the tip of a stalagmite: a fall of 3 5/16 blocks, which
        // alone would not hurt, counts 2.5 blocks more and twice: ceil((3.3125 + 2.5 - 3) * 2).
        chat(u"/tp %1 %2 %3"_s.arg(m_feet.x + 0.5).arg(m_feet.y).arg(m_feet.z + 0.5));
        idle(2);
        const double health = player().health;
        putAt(m_feet.offset(0, -5, 0), id("qtcraft:stone"));
        putAt(m_feet.offset(0, -4, 0), spike(QcBlockFace::Up, Thickness::Tip));
        for (int dy = -3; dy <= -1; ++dy) {
            putAt(m_feet.offset(0, dy, 0), qcAirBlockId);
        }
        idle(40);
        QCOMPARE(player().health, health - 6.0);
    }

    void aLavaBucketFillsAnEmptyCauldron()
    {
        const QcBlockPos pot = m_feet.offset(2, 0, 0);
        putAt(pot, m_content->withProperty(id("qtcraft:cauldron"), u"level"_s, u"0"_s));
        hold(u"lava_bucket"_s);
        send(QcMsg::UseItem{pot, QcBlockFace::West});
        ticks(1);
        QCOMPARE(blockNameAt(pot), u"qtcraft:lava_cauldron"_s);
        QCOMPARE(countOf(baseItem(u"bucket"_s)), 1);

        // The empty bucket takes it back.
        send(QcMsg::UseItem{pot, QcBlockFace::West});
        ticks(1);
        QCOMPARE(blockNameAt(pot), u"qtcraft:cauldron"_s);
        QCOMPARE(level(pot), u"0"_s);
        QCOMPARE(countOf(baseItem(u"lava_bucket"_s)), 1);
    }

    // The lava in a cauldron sets a body alight like lava, as heat (decision E-1552).
    void aLavaCauldronSetsAlight()
    {
        const QcBlockDefinition &pot = m_content->block(id("qtcraft:lava_cauldron"));
        QCOMPARE(pot.fire.setsAlightSeconds, 15);
        QVERIFY(pot.contactFire);
        QVERIFY(!m_client->burning);

        chat(u"/tp %1 %2 %3"_s.arg(m_feet.x + 0.5).arg(m_feet.y).arg(m_feet.z + 0.5));
        putAt(m_feet, id("qtcraft:lava_cauldron"));
        idle(2);
        QVERIFY(m_client->burning);
    }
};

QTEST_GUILESS_MAIN(TestDripstone)
#include "test_dripstone.moc"
