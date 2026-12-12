// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The blocks of the outer islands (package 92.2, decisions E-1360 to E-1363): the rules of chorus
// stems and flowers (what holds them, how stems join, how flowers grow), the purpur and end stone
// brick families with their recipes, the end rod's light and facing and the purpur pillar's axis.

#include "common/blockrules/QcBlockRules.h"
#include "common/blockrules/QcChorusSketch.h"
#include "common/content/registry/QcBaseContent.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/inventory/QcCrafting.h"
#include "fixtures/QcTestWorld.h"

#include <QHash>
#include <QRandomGenerator>
#include <QTest>

#include <algorithm>
#include <cstdlib>
#include <memory>

using namespace Qt::StringLiterals;

namespace {

using Cell = QcChorusSketch::Cell;

// A world for sketches: end stone below y 0, the given cells, air elsewhere.
QcChorusSketch::Look flatLook(QHash<QcBlockPos, Cell> cells = {})
{
    return [cells = std::move(cells)](QcBlockPos pos) { return cells.value(pos, pos.y < 0 ? Cell::Ground : Cell::Empty); };
}

// Draws that always give the same answer, a share of the bound (0: the lowest, 1: the highest).
QcChorusSketch::Draw always(double share)
{
    return [share](int bound) { return std::clamp(static_cast<int>(share * bound), 0, bound - 1); };
}

// Draws from a seeded generator.
QcChorusSketch::Draw seeded(quint32 seed)
{
    auto random = std::make_shared<QRandomGenerator>(seed);
    return [random](int bound) { return static_cast<int>(random->bounded(static_cast<quint32>(bound))); };
}

const QcChorusSketch::Grown *grownAt(const QcChorusSketch &sketch, QcBlockPos pos)
{
    const auto found = std::ranges::find(sketch.grown(), pos, &QcChorusSketch::Grown::pos);
    return found != sketch.grown().end() ? &*found : nullptr;
}

} // namespace

class TestChorusBlocks : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<QcContentRegistry> m_content;

    QcBlockId id(const QString &name) const
    {
        const std::optional<QcBlockId> found = m_content->blockId(u"qtcraft:"_s + name);
        if (!found) {
            QTest::qFail(qPrintable(u"no block "_s + name), __FILE__, __LINE__);
        }
        return found.value_or(qcAirBlockId);
    }
    QcBlockId state(const QString &name, const QString &property, const QString &value) const
    {
        return m_content->withProperty(id(name), property, value);
    }
    QcItemId item(const QString &name) const { return m_content->itemId(u"qtcraft:"_s + name).value_or(qcNoItem); }

    // The result and count of the recipe that a 3 x 3 grid of `rows` (characters for `key`) matches.
    std::pair<QString, int> crafted(const QStringList &rows, const QHash<QChar, QString> &key) const
    {
        QList<QcItemStack> grid(9);
        for (qsizetype row = 0; row < rows.size(); ++row) {
            for (qsizetype column = 0; column < rows[row].size(); ++column) {
                if (rows[row][column] != u' ') {
                    grid[row * 3 + column] = {item(key.value(rows[row][column])), 1, 0};
                }
            }
        }
        const std::optional<qsizetype> index = QcCrafting::match(*m_content, grid, 3);
        return index ? std::pair{m_content->recipes()[*index].resultItem, m_content->recipes()[*index].resultCount} : std::pair<QString, int>{};
    }

    // Where `block` goes when the face `face` of the block at `clicked` in `world` is clicked.
    std::optional<QcPlacedBlock> placed(const QcTestWorld &world, QcBlockId block, QcBlockPos clicked, QcBlockFace face) const
    {
        return QcBlockRules::placement(world, block, {.clicked = clicked, .face = face, .hit = {0.5, 0.5, 0.5}, .yaw = 0.0F, .pitch = 0.0F});
    }

private slots:
    void initTestCase()
    {
        const QcResult<QcBaseContent::Loaded> loaded = QcBaseContent::load();
        QVERIFY(loaded.has_value());
        QCOMPARE(loaded->warnings, QStringList{});
        m_content = loaded->registry;
    }

    // Purpur and end stone bricks have their families; purpur has no wall, as in the role model.
    void theFamiliesHaveTheirParts()
    {
        for (const QString &part : {u"purpur_slab"_s, u"purpur_stairs"_s, u"end_stone_brick_slab"_s, u"end_stone_brick_stairs"_s,
                                    u"end_stone_brick_wall"_s}) {
            QVERIFY2(m_content->blockId(u"qtcraft:"_s + part), qPrintable(part));
        }
        QVERIFY(!m_content->blockId(u"qtcraft:purpur_wall"_s));
        QCOMPARE(m_content->block(id(u"purpur_block"_s)).hardness, 1.5);
        QCOMPARE(m_content->block(id(u"end_stone_bricks"_s)).hardness, 3.0);
    }

    // The recipes of the role model, smelting and the stonecutter.
    void recipesMakeTheBlocks()
    {
        QCOMPARE(crafted({u"pp"_s, u"pp"_s}, {{u'p', u"popped_chorus_fruit"_s}}), (std::pair{u"qtcraft:purpur_block"_s, 4}));
        QCOMPARE(crafted({u"s"_s, u"s"_s}, {{u's', u"purpur_slab"_s}}), (std::pair{u"qtcraft:purpur_pillar"_s, 1}));
        QCOMPARE(crafted({u"ee"_s, u"ee"_s}, {{u'e', u"end_stone"_s}}), (std::pair{u"qtcraft:end_stone_bricks"_s, 4}));
        QCOMPARE(crafted({u"r"_s, u"p"_s}, {{u'r', u"ember_rod"_s}, {u'p', u"popped_chorus_fruit"_s}}), (std::pair{u"qtcraft:end_rod"_s, 4}));
        QCOMPARE(crafted({u"bbb"_s}, {{u'b', u"purpur_block"_s}}), (std::pair{u"qtcraft:purpur_slab"_s, 6}));

        const QcSmeltingRecipe *popped = m_content->smeltingRecipe(u"smelting"_s, u"qtcraft:chorus_fruit"_s);
        QVERIFY(popped);
        QCOMPARE(popped->resultItem, u"qtcraft:popped_chorus_fruit"_s);
        const auto cuts = [this](const QString &input, const QString &result) {
            return std::ranges::any_of(m_content->stonecuttingRecipes(), [&](const QcSmeltingRecipe &recipe) {
                return recipe.inputItem == u"qtcraft:"_s + input && recipe.resultItem == u"qtcraft:"_s + result;
            });
        };
        QVERIFY(cuts(u"end_stone"_s, u"end_stone_bricks"_s));
        QVERIFY(cuts(u"end_stone"_s, u"end_stone_brick_wall"_s));
        QVERIFY(cuts(u"purpur_block"_s, u"purpur_pillar"_s));
    }

    // Chorus fruit is food that is always edible and teleports within 8 blocks, 16 tries, with a
    // cooldown of a second; its stems drop it half of the time.
    void chorusFruitIsFood()
    {
        const QcItemDefinition &fruit = m_content->item(item(u"chorus_fruit"_s));
        QCOMPARE(fruit.food, 4);
        QCOMPARE(fruit.saturation, 0.3);
        QVERIFY(fruit.alwaysEdible);
        QVERIFY(fruit.teleports);
        QCOMPARE(fruit.teleports->range, 8.0);
        QCOMPARE(fruit.teleports->attempts, 16);
        QCOMPARE(fruit.teleports->cooldownSeconds, 1.0);
        const QcBlockDefinition &stem = m_content->block(id(u"chorus_plant"_s));
        QCOMPARE(stem.drops.size(), 1);
        QCOMPARE(stem.drops.first().item, u"qtcraft:chorus_fruit"_s);
        QCOMPARE(stem.drops.first().chance, 0.5);
    }

    // An end rod shines at 14 and points out of the clicked face; on the end of one pointing the
    // same way it points back.
    void endRodsPointOutOfTheFace()
    {
        QcTestWorld world(*m_content);
        world.fillBox({-4, -1, -4}, {4, -1, 4}, id(u"stone"_s));
        world.set({0, 2, 0}, id(u"stone"_s));
        const QcBlockId rod = id(u"end_rod"_s);
        QCOMPARE(m_content->block(rod).lightLevel, 14);
        const auto facingOf = [this](const std::optional<QcPlacedBlock> &placement) {
            return placement ? m_content->property(placement->block, u"facing"_s) : QString();
        };
        QCOMPARE(facingOf(placed(world, rod, {1, -1, 1}, QcBlockFace::Up)), u"up"_s);
        QCOMPARE(facingOf(placed(world, rod, {0, 2, 0}, QcBlockFace::Down)), u"down"_s);
        QCOMPARE(facingOf(placed(world, rod, {0, 2, 0}, QcBlockFace::North)), u"north"_s);
        QCOMPARE(facingOf(placed(world, rod, {0, 2, 0}, QcBlockFace::East)), u"east"_s);

        world.set({3, 0, 3}, state(u"end_rod"_s, u"facing"_s, u"up"_s));
        const std::optional<QcPlacedBlock> onRod = placed(world, rod, {3, 0, 3}, QcBlockFace::Up);
        QVERIFY(onRod);
        QCOMPARE(onRod->pos, (QcBlockPos{3, 1, 3}));
        QCOMPARE(facingOf(onRod), u"down"_s);
        world.set({-3, 0, -3}, state(u"end_rod"_s, u"facing"_s, u"east"_s));
        QCOMPARE(facingOf(placed(world, rod, {-3, 0, -3}, QcBlockFace::Up)), u"up"_s);
    }

    // A purpur pillar lies along the axis of the clicked face.
    void purpurPillarsTakeTheAxis()
    {
        QcTestWorld world(*m_content);
        world.set({0, 0, 0}, id(u"stone"_s));
        const QcBlockId pillar = id(u"purpur_pillar"_s);
        const auto axisOf = [&](QcBlockFace face) {
            const std::optional<QcPlacedBlock> placement = placed(world, pillar, {0, 0, 0}, face);
            return placement ? m_content->property(placement->block, u"axis"_s) : QString();
        };
        QCOMPARE(axisOf(QcBlockFace::Up), u"y"_s);
        QCOMPARE(axisOf(QcBlockFace::East), u"x"_s);
        QCOMPARE(axisOf(QcBlockFace::South), u"z"_s);
    }

    // Chorus flowers are planted only on end stone (or on their stems), and every part needs its
    // hold as in the role model.
    void chorusHoldsOnlyOnEndStone()
    {
        QcTestWorld world(*m_content);
        world.set({0, 0, 0}, id(u"end_stone"_s));
        world.set({4, 0, 0}, id(u"stone"_s));
        world.set({8, 0, 0}, id(u"grass_block"_s));
        const QcBlockId flower = id(u"chorus_flower"_s);
        QVERIFY(placed(world, flower, {0, 0, 0}, QcBlockFace::Up));
        QVERIFY(!placed(world, flower, {4, 0, 0}, QcBlockFace::Up));
        QVERIFY(!placed(world, flower, {8, 0, 0}, QcBlockFace::Up));

        const QcBlockId stem = id(u"chorus_plant"_s);
        QVERIFY(QcBlockRules::isSupported(world, {0, 1, 0}, stem));
        QVERIFY(!QcBlockRules::isSupported(world, {4, 1, 0}, stem));
        QVERIFY(!QcBlockRules::isSupported(world, {0, 5, 0}, stem));

        // A stem beside a standing stem holds, unless stems lie above and below it.
        world.set({0, 1, 0}, stem);
        world.set({0, 2, 0}, stem);
        QVERIFY(QcBlockRules::isSupported(world, {1, 2, 0}, stem));
        world.set({1, 3, 0}, stem);
        world.set({1, 1, 0}, id(u"stone"_s));
        QVERIFY(!QcBlockRules::isSupported(world, {1, 2, 0}, stem));

        // A flower over air needs exactly one stem beside it and air on its other sides.
        QVERIFY(QcBlockRules::isSupported(world, {-1, 2, 0}, flower));
        world.set({-2, 1, 0}, id(u"end_stone"_s));
        world.set({-2, 2, 0}, stem);
        QVERIFY(!QcBlockRules::isSupported(world, {-1, 2, 0}, flower));
        QVERIFY(!QcBlockRules::isSupported(world, {0, 9, 0}, flower));
        QVERIFY(QcBlockRules::isSupported(world, {0, 3, 0}, flower));
    }

    // A stem joins the stems and flowers on all six sides and the end stone below it.
    void stemsJoinTheirPlant()
    {
        QcTestWorld world(*m_content);
        const QcBlockId stem = id(u"chorus_plant"_s);
        world.set({0, 0, 0}, id(u"end_stone"_s));
        world.set({0, 2, 0}, stem);
        world.set({1, 1, 0}, id(u"chorus_flower"_s));
        world.set({-1, 1, 0}, id(u"stone"_s));
        const QcBlockId joined = QcBlockRules::connectedState(world, {0, 1, 0}, stem);
        QCOMPARE(m_content->property(joined, u"down"_s), u"true"_s);
        QCOMPARE(m_content->property(joined, u"up"_s), u"true"_s);
        QCOMPARE(m_content->property(joined, u"east"_s), u"true"_s);
        QCOMPARE(m_content->property(joined, u"west"_s), u"false"_s);
        QCOMPARE(m_content->property(joined, u"north"_s), u"false"_s);
        // End stone beside a stem is no join, only below it.
        world.set({0, 1, 1}, id(u"end_stone"_s));
        QCOMPARE(m_content->property(QcBlockRules::connectedState(world, {0, 1, 0}, stem), u"south"_s), u"false"_s);
    }

    // A flower with room grows up, keeping its age and leaving a stem.
    void aFlowerGrowsUp()
    {
        QcChorusSketch sketch(flatLook());
        sketch.growFlower({0, 0, 0}, 2, always(0.0));
        QCOMPARE(sketch.grown().size(), 2);
        QCOMPARE(grownAt(sketch, {0, 0, 0})->cell, Cell::Stem);
        QCOMPARE(grownAt(sketch, {0, 1, 0})->cell, Cell::Flower);
        QCOMPARE(grownAt(sketch, {0, 1, 0})->age, 2);
    }

    // On five stems over end stone a flower never climbs on; on four it may (the role model's
    // height <= nextInt(5)).
    void tallColumnsStopClimbing()
    {
        QHash<QcBlockPos, Cell> column;
        for (int y = 0; y < 5; ++y) {
            column.insert({0, y, 0}, Cell::Stem);
        }
        QcChorusSketch onFive(flatLook(column));
        onFive.growFlower({0, 5, 0}, 0, always(1.0));
        QVERIFY(!grownAt(onFive, {0, 6, 0}) || grownAt(onFive, {0, 6, 0})->cell != Cell::Flower);

        column.remove({0, 4, 0});
        QcChorusSketch onFour(flatLook(column));
        onFour.growFlower({0, 4, 0}, 0, always(1.0));
        QVERIFY(grownAt(onFour, {0, 5, 0}));
        QCOMPARE(grownAt(onFour, {0, 5, 0})->cell, Cell::Flower);
    }

    // Without room above, a young flower branches out one stage older, an old one dies.
    void blockedFlowersBranchOrDie()
    {
        // A flower on a stem over end stone, with a roof two cells above it.
        const QHash<QcBlockPos, Cell> roofed{{{0, 0, 0}, Cell::Stem}, {{0, 3, 0}, Cell::Other}};
        QcChorusSketch young(flatLook(roofed));
        // Every try goes west (the last side): one branch, one stage older.
        young.growFlower({0, 1, 0}, 1, always(0.99));
        QCOMPARE(grownAt(young, {0, 1, 0})->cell, Cell::Stem);
        QCOMPARE(grownAt(young, {-1, 1, 0})->cell, Cell::Flower);
        QCOMPARE(grownAt(young, {-1, 1, 0})->age, 2);

        QcChorusSketch old(flatLook(roofed));
        old.growFlower({0, 1, 0}, 4, always(0.99));
        QCOMPARE(old.grown().size(), 1);
        QCOMPARE(grownAt(old, {0, 1, 0})->cell, Cell::Flower);
        QCOMPARE(grownAt(old, {0, 1, 0})->age, QcChorusSketch::deadAge);

        // A branch needs air below it: a roofed flower on the ground has none and dies.
        QcChorusSketch onGround(flatLook({{{0, 2, 0}, Cell::Other}}));
        onGround.growFlower({0, 0, 0}, 1, always(0.99));
        QCOMPARE(onGround.grown().size(), 1);
        QCOMPARE(grownAt(onGround, {0, 0, 0})->age, QcChorusSketch::deadAge);

        // A dead flower grows no more.
        QcChorusSketch dead(flatLook());
        dead.growFlower({0, 0, 0}, QcChorusSketch::deadAge, always(0.0));
        QVERIFY(dead.grown().isEmpty());
    }

    // A generated plant stays within 7 blocks of its first stem, ends in dead flowers and is the
    // same for the same draws.
    void generatedPlantsStayNear()
    {
        for (quint32 seed = 1; seed <= 40; ++seed) {
            QcChorusSketch sketch(flatLook());
            sketch.growPlant({0, 0, 0}, seeded(seed));
            QcChorusSketch again(flatLook());
            again.growPlant({0, 0, 0}, seeded(seed));
            QCOMPARE(sketch.grown().size(), again.grown().size());

            int flowers = 0;
            for (const QcChorusSketch::Grown &grown : sketch.grown()) {
                QVERIFY(std::abs(grown.pos.x) < QcChorusSketch::generatedSpread && std::abs(grown.pos.z) < QcChorusSketch::generatedSpread);
                QVERIFY(grown.pos.y >= 0);
                if (grown.cell == Cell::Flower) {
                    QCOMPARE(grown.age, QcChorusSketch::deadAge);
                    ++flowers;
                }
            }
            QVERIFY(sketch.grown().size() >= 3);
            QVERIFY(flowers >= 1);
        }
    }
};

QTEST_GUILESS_MAIN(TestChorusBlocks)
#include "test_chorus_blocks.moc"
