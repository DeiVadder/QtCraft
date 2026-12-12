// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/enchanting/QcEnchanting.h"
#include "common/enchanting/QcEnchantingTable.h"
#include "common/enchanting/QcMending.h"
#include "common/gameplay/QcDropRolls.h"
#include "fixtures/QcTestUtil.h"
#include "machines/QcEnchantingFixture.h"
#include "server/projectiles/QcPlayerFishing.h"
#include "server/projectiles/QcProjectileManager.h"

#include <QRandomGenerator>

#include <cmath>

using namespace Qt::StringLiterals;

// The tool, loot and rod enchantments like the reference (decisions E-1250..E-1256): their values,
// silk touch per block group, fortune and looting distributions with fixed seeds, mending's
// repair order and amounts, lure's wait and the conflicts.
class TestToolEnchantments : public QcEnchantingFixture
{
    Q_OBJECT

private:
    static constexpr int draws = 20000;

    const QcEnchantmentDefinition &enchantment(const QString &name) const
    {
        const QcEnchantmentDefinition *found = m_content->enchantment(u"qtcraft:"_s + name);
        if (!found) {
            QcTestUtil::failCase(u"no enchantment "_s + name);
        }
        return *found;
    }

    const QcItemDrop &firstDrop(const char *block) const { return m_content->block(id(block)).drops.front(); }

    // The mean count of `drop` at `level` over `draws` draws with a fixed seed (0 when it does
    // not drop).
    static double meanCount(const QcItemDrop &drop, int level, quint32 seed)
    {
        QRandomGenerator random(seed);
        qint64 total = 0;
        for (int i = 0; i < draws; ++i) {
            total += QcDropRolls::drops(drop, level, random) ? QcDropRolls::count(drop, level, random) : 0;
        }
        return static_cast<double>(total) / draws;
    }

    static double shareDropped(const QcItemDrop &drop, int level, quint32 seed)
    {
        QRandomGenerator random(seed);
        int dropped = 0;
        for (int i = 0; i < draws; ++i) {
            dropped += QcDropRolls::drops(drop, level, random) ? 1 : 0;
        }
        return static_cast<double>(dropped) / draws;
    }

    // Holds a diamond pickaxe (or `tool`) with `enchantment` and lets the client see it.
    void holdEnchanted(const QString &tool, const QString &enchantmentName)
    {
        hold(tool);
        chat(u"/enchant "_s + enchantmentName);
        ticks(2);
        QVERIFY(QcEnchanting::levelOf(*m_content, player().inventory.selectedStack(), enchantment(enchantmentName).effect) > 0);
    }

    qsizetype silverfish() const
    {
        return std::ranges::count(m_server->mobs().mobs(), *m_content->mobKind(u"qtcraft:silverfish"_s), &QcCreature::type);
    }

    // The items of `name` the player holds or that lie in the world.
    int gathered(const char *name) { return countOf(item(name)) + droppedCount(item(name)); }

    // Places `block` east of the player, mines it with the held tool and returns how many of
    // `drop` the player has or sees lying around afterwards, compared with before.
    int minedDrops(const char *block, const char *drop)
    {
        const int before = gathered(drop);
        const QcBlockPos pos = tablePos();
        putAt(pos, id(block));
        mine(pos);
        ticks(1);
        return gathered(drop) - before;
    }

    // Mines gravel with the held tool and returns how much flint and gravel it gave.
    std::pair<int, int> minedGravel()
    {
        const int flint = gathered("qtcraft:flint");
        const int gravel = gathered("qtcraft:gravel");
        const QcBlockPos pos = tablePos();
        putAt(pos, id("qtcraft:gravel"));
        mine(pos);
        ticks(1);
        return {gathered("qtcraft:flint") - flint, gathered("qtcraft:gravel") - gravel};
    }

    // Kills a cow with one blow of the held item, or else with an arrow of the player, and
    // returns how much beef it left.
    int beefOfKill(bool byHand)
    {
        const int before = gathered("qtcraft:raw_beef");
        const QcVec3 at{m_feet.x + 2.5, static_cast<double>(m_feet.y), m_feet.z + 0.5};
        const quint32 cow = m_server->mobs().spawn(*m_content->mobKind(u"qtcraft:cow"_s), at, m_server->entities().newId());
        QcCreature *mob = m_server->mobs().find(cow);
        mob->noAi = true;
        mob->health = 0.5;
        if (byHand) {
            player().attackCooldown = 0.0;
            send(QcMsg::AttackEntity{cow});
        } else {
            const QcVec3 from = at + QcVec3{0.0, 1.0, 1.2};
            m_server->entities().projectiles().launch({player().id, u"qtcraft:arrow"_s, from, {0.0, 0.0, -25.0}, QcProjectilePickup::Never, 1.0},
                                                      m_server->entities().newId());
        }
        ticks(3);
        if (m_server->mobs().find(cow)) {
            QcTestUtil::failCase(u"the cow survived"_s);
        }
        return gathered("qtcraft:raw_beef") - before;
    }

    QcItemStack worn(const char *name, int damage, bool mending) const
    {
        QcItemStack stack = mending ? stackOf(name, {{u"qtcraft:mending"_s, 1}}) : stackOf(name);
        stack.damage = damage;
        return stack;
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    // Values of the reference (1.21): levels, weights, power ranges, items, treasure, conflicts.
    void valuesLikeTheReference()
    {
        struct Expected
        {
            const char *name;
            int maxLevel;
            int weight;
            int minPower;
            int perLevel;
            const char *items;
        };
        static constexpr std::array<Expected, 6> expected{{
            {"silk_touch", 1, 1, 15, 0, "digger"},
            {"fortune", 3, 2, 15, 9, "digger"},
            {"looting", 3, 2, 15, 9, "weapon"},
            {"mending", 1, 2, 25, 25, "durable"},
            {"luck_of_the_sea", 3, 2, 15, 9, "fishing_rod"},
            {"lure", 3, 2, 15, 9, "fishing_rod"},
        }};
        for (const Expected &one : expected) {
            const QcEnchantmentDefinition &definition = enchantment(QString::fromLatin1(one.name));
            QCOMPARE(definition.maxLevel, one.maxLevel);
            QCOMPARE(definition.weight, one.weight);
            QCOMPARE(definition.minPower, one.minPower);
            QCOMPARE(definition.powerPerLevel, one.perLevel);
            QCOMPARE(definition.powerSpread, 50);
            QCOMPARE(definition.items, QStringList{QString::fromLatin1(one.items)});
            QCOMPARE(definition.treasure, QByteArrayView(one.name) == "mending");
            QVERIFY(!definition.curse);
        }

        // Silk touch and fortune exclude each other; mending names infinity (package 95.4).
        QVERIFY(QcEnchanting::conflict(enchantment(u"silk_touch"_s), enchantment(u"fortune"_s)));
        QVERIFY(enchantment(u"mending"_s).conflicts.contains(u"qtcraft:infinity"_s));
        QVERIFY(!QcEnchanting::conflict(enchantment(u"looting"_s), enchantment(u"sharpness"_s)));

        // The kinds: a rod takes the rod enchantments, a pickaxe the mining ones, a sword looting.
        const QcItemDefinition &rod = m_content->item(item("qtcraft:fishing_rod"));
        QVERIFY(QcEnchanting::appliesTo(enchantment(u"lure"_s), rod));
        QVERIFY(QcEnchanting::appliesTo(enchantment(u"mending"_s), rod));
        QVERIFY(!QcEnchanting::appliesTo(enchantment(u"fortune"_s), rod));
        QVERIFY(QcEnchanting::appliesTo(enchantment(u"fortune"_s), m_content->item(item("qtcraft:iron_shovel"))));
        QVERIFY(!QcEnchanting::appliesTo(enchantment(u"silk_touch"_s), m_content->item(item("qtcraft:shears"))));
        QVERIFY(QcEnchanting::appliesTo(enchantment(u"looting"_s), m_content->item(item("qtcraft:iron_sword"))));
        QVERIFY(!QcEnchanting::appliesTo(enchantment(u"looting"_s), m_content->item(item("qtcraft:iron_axe"))));
    }

    // The table never offers mending, but offers the others for their items.
    void tableOffersAllButMending()
    {
        QSet<QString> pickaxe;
        QSet<QString> rod;
        for (quint32 seed = 0; seed < 400; ++seed) {
            const QList<QcEnchantment> forPickaxe = QcEnchantingTable::enchantmentsFor(*m_content, stackOf("qtcraft:diamond_pickaxe"), 30, seed, false);
            for (const QcEnchantment &one : forPickaxe) {
                pickaxe.insert(one.name);
            }
            const QList<QcEnchantment> forRod = QcEnchantingTable::enchantmentsFor(*m_content, stackOf("qtcraft:fishing_rod"), 30, seed, false);
            for (const QcEnchantment &one : forRod) {
                rod.insert(one.name);
            }
        }
        QVERIFY(pickaxe.contains(u"qtcraft:silk_touch"_s));
        QVERIFY(pickaxe.contains(u"qtcraft:fortune"_s));
        QVERIFY(!pickaxe.contains(u"qtcraft:mending"_s));
        QVERIFY(rod.contains(u"qtcraft:lure"_s));
        QVERIFY(rod.contains(u"qtcraft:luck_of_the_sea"_s));
        QVERIFY(!rod.contains(u"qtcraft:mending"_s));
    }

    // Silk touch per block group: ores, glass and panes, ice, bookshelves, grass, leaves,
    // glowstone, stone, the shade chest, an infested block; without it the usual drops.
    void silkTouchDropsTheBlockItself()
    {
        join();
        holdEnchanted(u"diamond_pickaxe"_s, u"silk_touch"_s);
        static constexpr std::array<std::pair<const char *, const char *>, 12> whole{{
            {"qtcraft:diamond_ore", "qtcraft:diamond_ore"},
            {"qtcraft:lapis_ore", "qtcraft:lapis_ore"},
            {"qtcraft:glass", "qtcraft:glass"},
            {"qtcraft:red_stained_glass_pane", "qtcraft:red_stained_glass_pane"},
            {"qtcraft:ice", "qtcraft:ice"},
            {"qtcraft:packed_ice", "qtcraft:packed_ice"},
            {"qtcraft:bookshelf", "qtcraft:bookshelf"},
            {"qtcraft:grass_block", "qtcraft:grass_block"},
            {"qtcraft:glowstone", "qtcraft:glowstone"},
            {"qtcraft:stone", "qtcraft:stone"},
            {"qtcraft:shade_chest", "qtcraft:shade_chest"},
            {"qtcraft:infested_stone", "qtcraft:stone"},
        }};
        // No experience from the ores (no orb right after each block), no creature from the
        // infested block.
        const qint64 experience = player().experience.total();
        const qsizetype silverfishBefore = silverfish();
        for (const auto &[block, drop] : whole) {
            QVERIFY2(minedDrops(block, drop) == 1, block);
            QVERIFY2(m_server->entities().orbs().orbs().isEmpty(), block);
        }
        QCOMPARE(player().experience.total(), experience);
        QCOMPARE(silverfish(), silverfishBefore);
        QCOMPARE(minedDrops("qtcraft:gravel", "qtcraft:flint"), 0);

        // Without silk touch: cobblestone, 8 obsidian, nothing from glass and packed ice, a
        // silverfish from the infested block.
        hold(u"iron_pickaxe"_s);
        ticks(2);
        QCOMPARE(minedDrops("qtcraft:infested_stone", "qtcraft:stone"), 0);
        QCOMPARE(silverfish(), silverfishBefore + 1);
        QCOMPARE(minedDrops("qtcraft:stone", "qtcraft:cobblestone"), 1);
        QCOMPARE(minedDrops("qtcraft:glass", "qtcraft:glass"), 0);
        QCOMPARE(minedDrops("qtcraft:packed_ice", "qtcraft:packed_ice"), 0);
        QCOMPARE(minedDrops("qtcraft:shade_chest", "qtcraft:obsidian"), 8);
    }

    // Leaves with a silk touch hoe; the axe digs too.
    void silkTouchTakesLeaves()
    {
        join();
        holdEnchanted(u"iron_hoe"_s, u"silk_touch"_s);
        QCOMPARE(minedDrops("qtcraft:oak_leaves", "qtcraft:oak_leaves"), 1);
    }

    // The reference's ore drops: means 1, 4/3, 7/4 and 11/5 times the count.
    void fortuneMultipliesOres()
    {
        const QcItemDrop &diamond = firstDrop("qtcraft:diamond_ore");
        static constexpr std::array<double, 4> factor{1.0, 4.0 / 3.0, 7.0 / 4.0, 11.0 / 5.0};
        for (int level = 0; level <= 3; ++level) {
            const double mean = meanCount(diamond, level, 7U + static_cast<quint32>(level));
            QVERIFY2(std::abs(mean - factor.at(static_cast<std::size_t>(level))) < 0.03, qPrintable(QString::number(mean)));
        }
        // Lapis: 4 to 9 (6.5), times the factor.
        QVERIFY(std::abs(meanCount(firstDrop("qtcraft:lapis_ore"), 3, 11) - 6.5 * 2.2) < 0.2);
    }

    // Uniform bonus with limits (glowstone at most 4, melon at most 9), binomial seeds, the
    // table bonus of gravel and leaves.
    void fortuneOnPlantsAndGravel()
    {
        QRandomGenerator random(5);
        const QcItemDrop &glowstone = firstDrop("qtcraft:glowstone");
        const QcItemDrop &melon = firstDrop("qtcraft:melon");
        int mostGlowstone = 0;
        int mostMelon = 0;
        for (int i = 0; i < draws; ++i) {
            mostGlowstone = std::max(mostGlowstone, QcDropRolls::count(glowstone, 3, random));
            mostMelon = std::max(mostMelon, QcDropRolls::count(melon, 3, random));
        }
        QCOMPARE(mostGlowstone, 4);
        QCOMPARE(mostMelon, 9);
        QVERIFY(std::abs(meanCount(melon, 0, 3) - 5.0) < 0.05);

        // Ripe carrots: 2 + Bin(3 + level, 4/7).
        const QList<QcItemDrop> &carrots = m_content->block(id("qtcraft:carrot_crop")).drops;
        const QcItemDrop &ripe = carrots.back();
        QVERIFY(std::abs(meanCount(ripe, 0, 13) - (2.0 + 3.0 * 4.0 / 7.0)) < 0.03);
        QVERIFY(std::abs(meanCount(ripe, 3, 17) - (2.0 + 6.0 * 4.0 / 7.0)) < 0.04);

        // Gravel: flint with 10 %, 14 %, 25 %, always; otherwise gravel (QcServerBlocks).
        const QcItemDrop &flint = firstDrop("qtcraft:gravel");
        QVERIFY(std::abs(shareDropped(flint, 0, 19) - 0.1) < 0.01);
        QVERIFY(std::abs(shareDropped(flint, 2, 23) - 0.25) < 0.01);
        QCOMPARE(shareDropped(flint, 3, 29), 1.0);
        QVERIFY(m_content->block(id("qtcraft:gravel")).drops.back().otherwise);

        // Oak saplings 5 % to 10 %, apples 0.5 % to 2.5 %.
        const QList<QcItemDrop> &oak = m_content->block(id("qtcraft:oak_leaves")).drops;
        QVERIFY(std::abs(shareDropped(oak.front(), 0, 31) - 0.05) < 0.006);
        QVERIFY(std::abs(shareDropped(oak.front(), 3, 37) - 0.1) < 0.008);
        QVERIFY(std::abs(shareDropped(oak.back(), 4, 41) - 0.025) < 0.004);
    }

    // Fortune III on a diamond ore in the server gives between 1 and 4 diamonds.
    void fortuneInTheServer()
    {
        join();
        hold(u"diamond_pickaxe"_s);
        chat(u"/enchant fortune 3"_s);
        // Silk touch does not join fortune.
        chat(u"/enchant silk_touch"_s);
        ticks(2);
        QCOMPARE(QcEnchanting::levelOf(*m_content, player().inventory.selectedStack(), QcEnchantmentEffect::Fortune), 3);
        QCOMPARE(QcEnchanting::levelOf(*m_content, player().inventory.selectedStack(), QcEnchantmentEffect::SilkTouch), 0);
        int total = 0;
        for (int i = 0; i < 12; ++i) {
            const int diamonds = minedDrops("qtcraft:diamond_ore", "qtcraft:diamond");
            QVERIFY(diamonds >= 1 && diamonds <= 4);
            total += diamonds;
        }
        QVERIFY(total > 12);
    }

    // Looting: one more of a common drop per level at most, 1 % more per level for a rare one.
    void lootingRaisesCreatureDrops()
    {
        const QList<QcItemDrop> &zombie = m_content->mobs()[*m_content->mobKind(u"qtcraft:zombie"_s)].drops;
        const QcItemDrop &flesh = zombie.front();
        QVERIFY(std::abs(meanCount(flesh, 0, 43) - 1.0) < 0.03);
        QVERIFY(std::abs(meanCount(flesh, 3, 47) - 2.5) < 0.05);
        const QcItemDrop &rare = zombie.back();
        QVERIFY(rare.byPlayer);
        QVERIFY(std::abs(shareDropped(rare, 0, 53) - 0.025) < 0.004);
        QVERIFY(std::abs(shareDropped(rare, 3, 59) - 0.055) < 0.006);

        // Sharpness and looting stack; a cow's beef: 1 to 3 plus 0 to 3 at looting III.
        const QList<QcItemDrop> &cow = m_content->mobs()[*m_content->mobKind(u"qtcraft:cow"_s)].drops;
        QRandomGenerator random(71);
        int most = 0;
        for (int i = 0; i < 200; ++i) {
            most = std::max(most, QcDropRolls::count(cow.back(), 3, random));
        }
        QCOMPARE(most, 6);
    }

    // Gravel mined in the server gives exactly one item, flint or itself (decision E-1252), about
    // one flint in ten; with fortune III always flint.
    void gravelGivesFlintOrItself()
    {
        join();
        hold(u"iron_shovel"_s);
        ticks(2);
        int flint = 0;
        for (int i = 0; i < 100; ++i) {
            const auto [flints, gravel] = minedGravel();
            QCOMPARE(flints + gravel, 1);
            flint += flints;
        }
        // 10 of 100 expected; none has odds 0.9^100, 30 is about seven deviations.
        QVERIFY2(flint > 0 && flint < 30, qPrintable(QString::number(flint)));

        hold(u"diamond_shovel"_s);
        chat(u"/enchant fortune 3"_s);
        ticks(2);
        QCOMPARE(QcEnchanting::levelOf(*m_content, player().inventory.selectedStack(), QcEnchantmentEffect::Fortune), 3);
        for (int i = 0; i < 20; ++i) {
            QCOMPARE(minedGravel(), std::make_pair(1, 0));
        }
    }

    // Looting through real kills (decision E-1253): a blow with a looting III sword raises a
    // cow's beef above the 3 it drops at most without looting; an arrow of the same player, the
    // sword in hand, gets none, as in the reference.
    void lootingCountsForBlowsByHandOnly()
    {
        join();
        hold(u"diamond_sword"_s);
        chat(u"/enchant looting 3"_s);
        ticks(2);
        QCOMPARE(QcEnchanting::levelOf(*m_content, player().inventory.selectedStack(), QcEnchantmentEffect::Looting), 3);
        // Half of the kills by hand give more than 3, so 40 all at 3 or less have odds 2^-40.
        constexpr int kills = 40;
        int mostByHand = 0;
        int byHand = 0;
        int byArrow = 0;
        for (int i = 0; i < kills; ++i) {
            const int hand = beefOfKill(true);
            const int arrow = beefOfKill(false);
            QVERIFY2(arrow >= 1 && arrow <= 3, qPrintable(QString::number(arrow)));
            QVERIFY2(hand >= 1 && hand <= 6, qPrintable(QString::number(hand)));
            mostByHand = std::max(mostByHand, hand);
            byHand += hand;
            byArrow += arrow;
        }
        QVERIFY(mostByHand > 3);
        // Means 3.5 and 2 a kill: 60 more expected, about nine deviations of the difference.
        QVERIFY2(byHand > byArrow + kills / 2, qPrintable(u"%1 by hand, %2 by arrow"_s.arg(byHand).arg(byArrow)));
    }

    // Mending: 2 durability per point, half the mended durability as cost, items chosen at
    // random, the rest as experience.
    void mendingRepairsBeforeExperience()
    {
        QRandomGenerator random(61);
        QcMending::Repair repaired = QcMending::repair(*m_content, {worn("qtcraft:iron_pickaxe", 10, true)}, 3, random);
        QCOMPARE(repaired.stacks.front().damage, 4);
        QCOMPARE(repaired.points, 0);
        repaired = QcMending::repair(*m_content, {worn("qtcraft:iron_pickaxe", 3, true)}, 5, random);
        QCOMPARE(repaired.stacks.front().damage, 0);
        QCOMPARE(repaired.points, 4);
        // Without mending nothing changes.
        repaired = QcMending::repair(*m_content, {worn("qtcraft:iron_pickaxe", 10, false), QcItemStack{}}, 5, random);
        QCOMPARE(repaired.stacks.front().damage, 10);
        QCOMPARE(repaired.points, 5);
        // Two worn items: points left after the first go to the second.
        repaired = QcMending::repair(*m_content, {worn("qtcraft:iron_pickaxe", 4, true), worn("qtcraft:iron_boots", 6, true)}, 10, random);
        QCOMPARE(repaired.stacks.at(0).damage, 0);
        QCOMPARE(repaired.stacks.at(1).damage, 0);
        QCOMPARE(repaired.points, 5);
        // Either is chosen first.
        int pickaxeFirst = 0;
        for (int i = 0; i < 200; ++i) {
            const QcMending::Repair one = QcMending::repair(*m_content, {worn("qtcraft:iron_pickaxe", 50, true), worn("qtcraft:iron_boots", 50, true)}, 1, random);
            pickaxeFirst += one.stacks.at(0).damage < 50 ? 1 : 0;
        }
        QVERIFY(pickaxeFirst > 60 && pickaxeFirst < 140);
    }

    // In the server: an orb repairs the held pickaxe and only the rest counts as experience.
    void orbsRepairHeldItems()
    {
        join();
        hold(u"iron_pickaxe"_s);
        const int slot = player().inventory.selectedHotbarSlot();
        player().inventory.setSlot(slot, worn("qtcraft:iron_pickaxe", 6, true));
        const qint64 before = player().experience.total();
        m_server->orbs().drop(7, player().motion.position, [this] { return m_server->entities().newId(); });
        for (int i = 0; i < 200 && !m_server->entities().orbs().orbs().isEmpty(); ++i) {
            ticks(1);
        }
        QVERIFY(m_server->entities().orbs().orbs().isEmpty());
        QCOMPARE(player().inventory.slot(slot).damage, 0);
        QCOMPARE(player().experience.total() - before, 4);
    }

    // Lure takes 5 s per level off the wait, down to 1 s.
    void lureShortensTheWait()
    {
        const QcFishingDefinition &rod = *m_content->item(item("qtcraft:fishing_rod")).fishing;
        QRandomGenerator plain(67);
        QRandomGenerator lured(67);
        for (int i = 0; i < 200; ++i) {
            const int wait = QcPlayerFishing::waitTicks(rod, false, plain);
            const int shorter = QcPlayerFishing::waitTicks(rod, false, lured, 3);
            const int expected = std::max(static_cast<int>(std::lround(QcEnchanting::lureShortestSeconds * QcPhysics::tickRate)),
                                          wait - static_cast<int>(std::lround(3 * QcEnchanting::lureSeconds * QcPhysics::tickRate)));
            QVERIFY(std::abs(shorter - expected) <= 1);
        }
    }
};

QTEST_GUILESS_MAIN(TestToolEnchantments)
#include "test_tool_enchantments.moc"
