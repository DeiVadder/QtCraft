// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/items/QcEnchantmentSerializer.h"
#include "common/content/recipes/QcLootTableParser.h"
#include "common/content/registry/QcContentLoot.h"
#include "common/content/registry/QcContentParser.h"
#include "common/enchanting/QcAnvil.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/enchanting/QcEnchantingTable.h"
#include "common/enchanting/QcLootEnchanting.h"
#include "common/inventory/QcEquipment.h"
#include "common/protocol/QcProtocol.h"
#include "fixtures/QcTestUtil.h"
#include "machines/QcEnchantingFixture.h"
#include "server/storage/QcLoadWarnings.h"
#include "server/storage/QcSaveFile.h"
#include "server/storage/QcStackReader.h"

#include <QJsonArray>
#include <QSet>

using namespace Qt::StringLiterals;

// The rules of enchantments like the reference (decisions E-1240..E-1242): primary items, treasures
// and curses in the data, the table that never offers a treasure and takes one of a book's
// enchantments away, the anvil's costs, enchanted loot, and the curses of binding and vanishing.
class TestEnchantmentRules : public QcEnchantingFixture
{
    Q_OBJECT

private:
    static constexpr int chestSlot = QcMsg::MoveInventoryItem::equipmentSlot + static_cast<int>(QcEquipmentSlot::Chest);

    QcItemStack book(QList<QcEnchantment> enchantments) const { return stackOf("qtcraft:enchanted_book", std::move(enchantments)); }

    // The names of all enchantments the table draws for `stack` at `levels` over 300 seeds.
    QSet<QString> drawnNames(const QcItemStack &stack, int levels, bool withTreasure) const
    {
        QSet<QString> seen;
        for (quint32 seed = 0; seed < 300; ++seed) {
            const QList<QcEnchantment> drawn = QcEnchantingTable::enchantmentsFor(*m_content, stack, levels, seed, withTreasure);
            for (const QcEnchantment &enchantment : drawn) {
                seen.insert(enchantment.name);
            }
        }
        return seen;
    }

    void wearBoundChestplate()
    {
        const QcItemStack chestplate = stackOf("qtcraft:iron_chestplate", {{u"qtcraft:binding_curse"_s, 1}});
        player().equipment.stacks[static_cast<std::size_t>(QcEquipmentSlot::Chest)] = chestplate;
        ticks(1);
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    void aTagWithoutNamespaceGetsThePacks()
    {
        // As in recipes and at the anvil: "#arrows" in pack qtcraft is "#qtcraft:arrows".
        const QJsonObject json{{u"name"_s, u"x"_s}, {u"effect"_s, u"vanishing"_s}, {u"items"_s, QJsonArray{u"#arrows"_s}},
                               {u"tableItems"_s, QJsonArray{u"#arrows"_s}}};
        const QcResult<QcEnchantmentDefinition> parsed = QcContentParser::parseEnchantment(json, u"qtcraft"_s);
        QVERIFY2(parsed.has_value(), qcErrorText(parsed).constData());
        QCOMPARE(parsed->items, QStringList{u"#qtcraft:arrows"_s});
        QCOMPARE(parsed->tableItems, QStringList{u"#qtcraft:arrows"_s});
        QVERIFY(QcEnchanting::appliesTo(*parsed, m_content->item(item("qtcraft:arrow"))));
        QVERIFY(QcEnchanting::isPrimaryItem(*parsed, m_content->item(item("qtcraft:arrow"))));
        QVERIFY(!QcEnchanting::appliesTo(*parsed, m_content->item(item("qtcraft:iron_helmet"))));
    }

    void theDataKnowsTreasuresCursesAndPrimaryItems()
    {
        const QcEnchantmentDefinition *binding = m_content->enchantment(u"qtcraft:binding_curse"_s);
        const QcEnchantmentDefinition *vanishing = m_content->enchantment(u"qtcraft:vanishing_curse"_s);
        QVERIFY(binding && vanishing);
        QVERIFY(binding->treasure && binding->curse && vanishing->treasure && vanishing->curse);
        QCOMPARE(binding->effect, QcEnchantmentEffect::Binding);
        QCOMPARE(vanishing->effect, QcEnchantmentEffect::Vanishing);
        QCOMPARE(QcAnvil::costPerLevel(*binding), 8);
        QVERIFY(!m_content->enchantment(u"qtcraft:sharpness"_s)->treasure);
        QCOMPARE(m_content->enchantment(u"qtcraft:sharpness"_s)->tableItems, QStringList{u"weapon"_s});
        QCOMPARE(m_content->enchantment(u"qtcraft:feather_falling"_s)->highestPower(1), 11);

        // A tag as an item kind, primary items of their own, the flags; bad kinds are refused.
        QJsonObject json{{u"name"_s, u"x"_s}, {u"effect"_s, u"vanishing"_s}, {u"items"_s, QJsonArray{u"#qtcraft:arrows"_s, u"armour"_s}},
                         {u"tableItems"_s, QJsonArray{u"armour_head"_s}}, {u"treasure"_s, true}, {u"curse"_s, true}};
        const QcResult<QcEnchantmentDefinition> parsed = QcContentParser::parseEnchantment(json, u"qtcraft"_s);
        QVERIFY2(parsed.has_value(), qcErrorText(parsed).constData());
        QCOMPARE(parsed->items, (QStringList{u"#qtcraft:arrows"_s, u"armour"_s}));
        QCOMPARE(parsed->tableItems, QStringList{u"armour_head"_s});
        QVERIFY(parsed->treasure && parsed->curse);
        QVERIFY(QcEnchanting::appliesTo(*parsed, m_content->item(item("qtcraft:arrow"))));
        QVERIFY(!QcEnchanting::isPrimaryItem(*parsed, m_content->item(item("qtcraft:iron_chestplate"))));
        QVERIFY(QcEnchanting::isPrimaryItem(*parsed, m_content->item(item("qtcraft:iron_helmet"))));
        json[u"tableItems"_s] = QJsonArray{u"spoon"_s};
        QVERIFY(!QcContentParser::parseEnchantment(json, u"qtcraft"_s).has_value());
        json[u"tableItems"_s] = QJsonArray{};
        QVERIFY(!QcContentParser::parseEnchantment(json, u"qtcraft"_s).has_value());

        // The content sync keeps all of it.
        QByteArray bytes;
        {
            QDataStream out(&bytes, QIODevice::WriteOnly);
            QcEnchantmentSerializer::write(out, {*parsed, *binding});
        }
        QDataStream in(bytes);
        QcContentRegistry registry;
        QVERIFY(QcEnchantmentSerializer::read(in, registry).has_value());
        QCOMPARE(registry.enchantments(), (QList<QcEnchantmentDefinition>{*parsed, *binding}));
        QVERIFY(QcProtocol::version >= 105u);
    }

    void theTableOffersNoTreasureAndOnlyPrimaryItems()
    {
        const QcItemStack plainBook{item("qtcraft:book"), 1, 0};
        const QSet<QString> fromTable = drawnNames(plainBook, 30, false);
        QVERIFY(!fromTable.contains(u"qtcraft:binding_curse"_s));
        QVERIFY(!fromTable.contains(u"qtcraft:vanishing_curse"_s));
        QVERIFY(fromTable.contains(u"qtcraft:sharpness"_s));
        // Enchanted loot with treasures may draw them.
        const QSet<QString> withTreasure = drawnNames(plainBook, 30, true);
        QVERIFY(withTreasure.contains(u"qtcraft:binding_curse"_s) || withTreasure.contains(u"qtcraft:vanishing_curse"_s));

        // Axes get sharpness only at the anvil, as in the reference.
        const QcItemStack axe = stackOf("qtcraft:iron_axe");
        QVERIFY(!drawnNames(axe, 30, false).contains(u"qtcraft:sharpness"_s));
        const QcAnvil::Result sharpened = QcAnvil::result(*m_content, axe, book({{u"qtcraft:sharpness"_s, 5}}), {});
        QCOMPARE(sharpened.output.enchantments(), (QList<QcEnchantment>{{u"qtcraft:sharpness"_s, 5}}));
        QVERIFY(drawnNames(stackOf("qtcraft:iron_sword"), 30, false).contains(u"qtcraft:sharpness"_s));
    }

    void theTableFollowsTheReference()
    {
        // With 15 shelves the bottom offer always costs 30, the top 2 to 10, the middle 6 to 21.
        for (quint32 seed = 0; seed < 200; ++seed) {
            const std::array<int, QcEnchantingTable::offerCount> costs = QcEnchantingTable::levelCosts(seed, 15, 10);
            QCOMPARE(costs[2], 30);
            QVERIFY(costs[0] >= 2 && costs[0] <= 10);
            QVERIFY(costs[1] >= 6 && costs[1] <= 21);
        }
        // The same seed gives the same offers.
        const QcItemStack pickaxe = stackOf("qtcraft:diamond_pickaxe");
        QCOMPARE(QcEnchantingTable::offers(*m_content, pickaxe, 15, 4711), QcEnchantingTable::offers(*m_content, pickaxe, 15, 4711));

        // A book's offer with several enchantments loses one of them.
        const QcItemStack plainBook{item("qtcraft:book"), 1, 0};
        int fuller = 0;
        for (quint32 seed = 0; seed < 300; ++seed) {
            const QcEnchantingTable::Offers offers = QcEnchantingTable::offers(*m_content, plainBook, 15, seed);
            for (int slot = 0; slot < QcEnchantingTable::offerCount; ++slot) {
                const QcEnchantingTable::Offer &offer = offers[static_cast<std::size_t>(slot)];
                const QList<QcEnchantment> all = QcEnchantingTable::enchantmentsFor(*m_content, plainBook, offer.levelCost, seed + static_cast<quint32>(slot));
                if (offer.levelCost > 0 && all.size() > 1) {
                    ++fuller;
                    QCOMPARE(offer.enchantments.size(), all.size() - 1);
                    QVERIFY(std::ranges::all_of(offer.enchantments, [&all](const QcEnchantment &e) { return all.contains(e); }));
                }
            }
        }
        QVERIFY(fuller > 0);
    }

    void theAnvilCostsAsTheReference()
    {
        const QcItemId pickaxeId = item("qtcraft:iron_pickaxe");
        const int durability = m_content->item(pickaxeId).durability;
        const QList<QcEnchantment> efficiency2{{u"qtcraft:efficiency"_s, 2}};
        const QcItemStack worn = QcItemStack{pickaxeId, 1, durability / 2}.withEnchantments(efficiency2);
        const QcItemStack fresh = QcItemStack{pickaxeId, 1, 0}.withEnchantments(efficiency2);

        // Item + item: repair 2, efficiency III at 1 per level.
        const QcAnvil::Result combined = QcAnvil::result(*m_content, worn, fresh, {});
        QCOMPARE(combined.levelCost, 2 + 3);
        QCOMPARE(combined.output.enchantments(), (QList<QcEnchantment>{{u"qtcraft:efficiency"_s, 3}}));
        QCOMPARE(combined.output.damage, 0);
        QCOMPARE(combined.output.priorWork(), 1);

        // Item + book: half price (unbreaking 2 per level becomes 1), no repair.
        const QcAnvil::Result fromBook = QcAnvil::result(*m_content, worn, book({{u"qtcraft:unbreaking"_s, 3}}), {});
        QCOMPARE(fromBook.levelCost, 3);
        QCOMPARE(fromBook.output.damage, worn.damage);
        // Book + book: protection III and III make IV at 1 per level.
        const QcAnvil::Result books = QcAnvil::result(*m_content, book({{u"qtcraft:protection"_s, 3}}), book({{u"qtcraft:protection"_s, 3}}), {});
        QCOMPARE(books.levelCost, 4);
        QCOMPARE(books.output.enchantments(), (QList<QcEnchantment>{{u"qtcraft:protection"_s, 4}}));
        // A curse from a book costs 8 / 2 per level.
        const QcAnvil::Result cursed = QcAnvil::result(*m_content, stackOf("qtcraft:iron_chestplate"), book({{u"qtcraft:binding_curse"_s, 1}}), {});
        QCOMPARE(cursed.levelCost, 4);
        // Renaming adds 1; prior work adds 2^n - 1 of both stacks.
        const QcAnvil::Result renamed = QcAnvil::result(*m_content, worn, book({{u"qtcraft:unbreaking"_s, 3}}), u"Digger"_s);
        QCOMPARE(renamed.levelCost, 4);
        QcItemData data = worn.itemData();
        data.priorWork = 3;
        const QcItemStack worked = *worn.tryWithData(data);
        QCOMPARE(QcAnvil::result(*m_content, worked, book({{u"qtcraft:unbreaking"_s, 3}}), {}).levelCost, 3 + 7);
        // Too expensive from 40 on (prior work 5 adds 31, the book 5 + 3, the renaming 1), a
        // rename alone never.
        data.priorWork = 5;
        const QcItemStack tired = *worn.tryWithData(data);
        QVERIFY(QcAnvil::result(*m_content, tired, book({{u"qtcraft:efficiency"_s, 5}, {u"qtcraft:unbreaking"_s, 3}}), u"Old"_s).isTooExpensive());
        QCOMPARE(QcAnvil::result(*m_content, tired, book({{u"qtcraft:efficiency"_s, 5}, {u"qtcraft:unbreaking"_s, 3}}), {}).levelCost, 39);
        QVERIFY(!QcAnvil::result(*m_content, tired, {}, u"Old"_s).isTooExpensive());
        // An enchantment that does not apply: nothing to do.
        QVERIFY(QcAnvil::result(*m_content, worn, book({{u"qtcraft:sharpness"_s, 1}}), {}).isEmpty());
    }

    void theAnvilChargesPerConflictAndNothingForUnfitting()
    {
        // A guard that conflicts with protection and feather falling (the content has no such pair).
        QcContentRegistry content = *m_content;
        QcEnchantmentDefinition guard = *content.enchantment(u"qtcraft:protection"_s);
        guard.name = u"qtcraft:test_guard"_s;
        guard.conflicts = {u"qtcraft:protection"_s, u"qtcraft:feather_falling"_s};
        content.registerEnchantment(guard);
        const QcItemStack boots = stackOf("qtcraft:iron_boots", {{u"qtcraft:protection"_s, 1}, {u"qtcraft:feather_falling"_s, 1}});

        // Unbreaking I from a book costs 1; the guard stays away and costs 1 per conflict.
        const QcAnvil::Result guarded = QcAnvil::result(content, boots, book({{u"qtcraft:test_guard"_s, 1}, {u"qtcraft:unbreaking"_s, 1}}), {});
        QCOMPARE(guarded.levelCost, 1 + 2);
        QCOMPARE(guarded.output.enchantments(), (boots.enchantments() + QList<QcEnchantment>{{u"qtcraft:unbreaking"_s, 1}}));
        // Sharpness does not fit boots: it stays away for free.
        const QcAnvil::Result sharp = QcAnvil::result(content, boots, book({{u"qtcraft:sharpness"_s, 1}, {u"qtcraft:unbreaking"_s, 1}}), {});
        QCOMPARE(sharp.levelCost, 1);
        QCOMPARE(sharp.output.enchantments(), guarded.output.enchantments());
    }

    void loadingWarnsOfEnchantmentsThatCannotWork()
    {
        // The game's content has none.
        QVERIFY(QcEnchanting::unknownTags(*m_content).isEmpty());
        QVERIFY(QcLootEnchanting::problems(*m_content).isEmpty());

        // A tag no item carries, and loot that enchants a stick.
        QcContentRegistry content = *m_content;
        QcEnchantmentDefinition typo = *content.enchantment(u"qtcraft:unbreaking"_s);
        typo.name = u"qtcraft:typo"_s;
        typo.items = {u"#qtcraft:arows"_s};
        content.registerEnchantment(typo);
        QCOMPARE(QcEnchanting::unknownTags(content).size(), 1);
        QVERIFY(QcEnchanting::unknownTags(content).constFirst().contains(u"#qtcraft:arows"_s));
        const QJsonObject entry{{u"item"_s, u"stick"_s}, {u"enchant"_s, u"random"_s}};
        const QJsonObject json{{u"name"_s, u"sticks"_s}, {u"pools"_s, QJsonArray{QJsonObject{{u"entries"_s, QJsonArray{entry}}}}}};
        const QcResult<QcLootTableDefinition> sticks = QcLootTableParser::parseLootTable(json, u"qtcraft"_s);
        QVERIFY2(sticks.has_value(), qcErrorText(sticks).constData());
        content.lootTables().add(*sticks);
        QCOMPARE(QcLootEnchanting::problems(content).size(), 1);
        QVERIFY(QcLootEnchanting::problems(content).constFirst().contains(u"qtcraft:sticks"_s));
    }

    void lootTablesGiveEnchantedBooks()
    {
        // "enchant" in a table: random or with levels; bad ones are refused.
        QJsonObject entry{{u"item"_s, u"book"_s}, {u"enchant"_s, u"random"_s}};
        QJsonObject table{{u"name"_s, u"t"_s}, {u"pools"_s, QJsonArray{QJsonObject{{u"entries"_s, QJsonArray{entry}}}}}};
        const QcResult<QcLootTableDefinition> random = QcLootTableParser::parseLootTable(table, u"qtcraft"_s);
        QVERIFY2(random.has_value(), qcErrorText(random).constData());
        QVERIFY(random->pools[0].entries[0].enchant && random->pools[0].entries[0].enchant->isRandom());
        entry[u"enchant"_s] = QJsonObject{{u"levels"_s, QJsonArray{5, 101}}};
        table[u"pools"_s] = QJsonArray{QJsonObject{{u"entries"_s, QJsonArray{entry}}}};
        QVERIFY(!QcLootTableParser::parseLootTable(table, u"qtcraft"_s).has_value());

        // The stronghold's library gives enchanted books of 30 levels, treasures included.
        int books = 0;
        QSet<QString> seen;
        for (quint64 seed = 1; seed < 400; ++seed) {
            const QList<QcItemStack> drawn = QcContentLoot::draw(*m_content, u"qtcraft:stronghold_library"_s, seed * 7919);
            for (const QcItemStack &stack : drawn) {
                if (stack.item == item("qtcraft:enchanted_book")) {
                    ++books;
                    QVERIFY(!stack.enchantments().isEmpty());
                    for (const QcEnchantment &enchantment : stack.enchantments()) {
                        seen.insert(enchantment.name);
                    }
                }
                QVERIFY(stack.item != item("qtcraft:book") || stack.enchantments().isEmpty());
            }
        }
        QVERIFY(books > 0);
        QVERIFY(seen.size() >= 4);
        QCOMPARE(QcContentLoot::draw(*m_content, u"qtcraft:dungeon_chest"_s, 77), QcContentLoot::draw(*m_content, u"qtcraft:dungeon_chest"_s, 77));

        // Enchanted at random: one enchantment that applies, at a level it has.
        for (quint32 seed = 0; seed < 100; ++seed) {
            const QcItemStack sword = QcLootEnchanting::enchant(*m_content, stackOf("qtcraft:iron_sword"), {}, seed);
            QCOMPARE(sword.enchantments().size(), 1);
            const QcEnchantmentDefinition *definition = m_content->enchantment(sword.enchantments().first().name);
            QVERIFY(definition && QcEnchanting::appliesTo(*definition, m_content->item(sword.item)));
            QVERIFY(sword.enchantments().first().level >= 1 && sword.enchantments().first().level <= definition->maxLevel);
        }
    }

    void cursesTravelAndAreSaved()
    {
        const QcItemStack sword = stackOf("qtcraft:iron_sword", {{u"qtcraft:vanishing_curse"_s, 1}, {u"qtcraft:sharpness"_s, 2}});
        QVERIFY(QcEnchanting::isCursed(*m_content, sword));
        QVERIFY(QcEnchanting::isCursed(*m_content, book({{u"qtcraft:binding_curse"_s, 1}})));
        QVERIFY(!QcEnchanting::has(*m_content, book({{u"qtcraft:vanishing_curse"_s, 1}}), QcEnchantmentEffect::Vanishing));
        QcMsg::AnvilState state;
        state.left = sword;
        const QcResult<QcMessage> back = QcProtocol::decode(QcProtocol::encode(state), QcProtocol::Peer::Server);
        QVERIFY(back.has_value());
        QCOMPARE(std::get<QcMsg::AnvilState>(*back).left, sword);

        QByteArray bytes;
        {
            QDataStream out(&bytes, QIODevice::WriteOnly);
            QcSaveFile::writeStack(out, sword, *m_content);
        }
        QDataStream in(bytes);
        QcLoadWarnings warnings;
        QCOMPARE(QcStackReader(*m_content, u"test"_s, warnings).read(in), sword);
    }

    void bindingKeepsTheArmourOn()
    {
        join();
        wearBoundChestplate();
        // Taking it off into the inventory is refused, and so is putting another piece there.
        move(chestSlot, 9);
        QVERIFY(!player().equipment.at(QcEquipmentSlot::Chest).isEmpty());
        player().inventory.add(stackOf("qtcraft:diamond_chestplate"), *m_content);
        ticks(1);
        move(serverSlotOf(item("qtcraft:diamond_chestplate")), chestSlot);
        QCOMPARE(player().equipment.at(QcEquipmentSlot::Chest).item, item("qtcraft:iron_chestplate"));
        // Shift-click does not take it off (quickMove), putting a piece on from the hand does
        // not swap it (equipHeld).
        send(QcMsg::QuickMoveItem{chestSlot});
        QCOMPARE(player().equipment.at(QcEquipmentSlot::Chest).item, item("qtcraft:iron_chestplate"));
        hold(u"diamond_chestplate"_s);
        send(QcMsg::ConsumeItem{});
        QCOMPARE(player().equipment.at(QcEquipmentSlot::Chest).item, item("qtcraft:iron_chestplate"));
        QCOMPARE(player().inventory.slot(player().inventory.selectedHotbarSlot()).item, item("qtcraft:diamond_chestplate"));

        // In creative mode it comes off.
        chat(u"/gamemode creative"_s);
        move(chestSlot, 20);
        QVERIFY(player().equipment.at(QcEquipmentSlot::Chest).isEmpty());
    }

    void vanishingIsGoneOnDeath()
    {
        QcServerConfig config;
        config.keepInventory = false;
        join(config);
        player().inventory.add(stackOf("qtcraft:iron_sword", {{u"qtcraft:vanishing_curse"_s, 1}}), *m_content);
        player().inventory.add(stackOf("qtcraft:iron_sword"), *m_content);
        player().inventory.add(stackOf("qtcraft:iron_axe", {{u"qtcraft:vanishing_curse"_s, 1}}), *m_content);
        wearBoundChestplate();
        chat(u"/kill"_s);
        ticks(2);
        // The plain sword and the bound chestplate drop, the vanishing items are gone.
        QCOMPARE(droppedCount(item("qtcraft:iron_sword")), 1);
        QCOMPARE(droppedCount(item("qtcraft:iron_axe")), 0);
        QCOMPARE(droppedCount(item("qtcraft:iron_chestplate")), 1);
    }

    void theEnchantCommandEnchantsTheHeldItem()
    {
        join();
        hold(u"iron_sword"_s);
        chat(u"/enchant sharpness 3"_s);
        const QcItemStack held = player().inventory.slot(player().inventory.selectedHotbarSlot());
        QCOMPARE(held.enchantments(), (QList<QcEnchantment>{{u"qtcraft:sharpness"_s, 3}}));
        // The reply names the enchantment in the player's language.
        QCOMPARE(m_client->chatLines.last(), u"Enchanted the item in your hand with Sharpness 3"_s);
        QCOMPARE(m_client->chatKeys.last().contentKeys.value(0), u"enchantment.qtcraft.sharpness"_s);
        // One that does not apply, an unknown one, one already there and a level above the
        // highest change nothing; the last has an answer of its own.
        chat(u"/enchant protection"_s);
        QCOMPARE(m_client->chatLines.last(), u"Protection cannot go on the item in your hand"_s);
        chat(u"/enchant spoon"_s);
        chat(u"/enchant sharpness 1"_s);
        QCOMPARE(m_client->chatLines.last(), u"Sharpness cannot go on the item in your hand"_s);
        chat(u"/enchant unbreaking 9"_s);
        QCOMPARE(m_client->chatLines.last(), u"9 is higher than the highest level of 3 that enchantment has"_s);
        QCOMPARE(player().inventory.slot(player().inventory.selectedHotbarSlot()), held);
        // A book takes any.
        hold(u"enchanted_book"_s);
        chat(u"/enchant binding_curse"_s);
        QCOMPARE(player().inventory.slot(player().inventory.selectedHotbarSlot()).enchantments(), (QList<QcEnchantment>{{u"qtcraft:binding_curse"_s, 1}}));
    }

    void theEnchantCommandIsForOperators()
    {
        join(notOperator());
        // Without /give: the sword goes into the selected hotbar slot.
        player().inventory.setSlot(player().inventory.selectedHotbarSlot(), stackOf("qtcraft:iron_sword"));
        ticks(1);
        chat(u"/enchant sharpness 3"_s);
        QVERIFY(m_client->chatLines.last().contains(u"Only operators"_s));
        QCOMPARE(player().inventory.slot(player().inventory.selectedHotbarSlot()), stackOf("qtcraft:iron_sword"));
    }
};

QTEST_GUILESS_MAIN(TestEnchantmentRules)
#include "test_enchantment_rules.moc"
