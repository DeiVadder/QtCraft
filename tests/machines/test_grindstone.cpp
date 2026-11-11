// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/gameplay/QcCrafting.h"
#include "common/gameplay/QcGrindstone.h"
#include "common/protocol/QcProtocol.h"
#include "fixtures/QcTestUtil.h"
#include "machines/QcEnchantingFixture.h"
#include "server/items/QcExperienceOrbManager.h"

#include <QRandomGenerator>
#include <QTemporaryDir>

using namespace Qt::StringLiterals;

namespace {

// `message` encoded and decoded again as the server sends it (`sender`).
template<typename T>
T roundTrip(const T &message, QcProtocol::Peer sender)
{
    const QcResult<QcMessage> decoded = QcProtocol::decode(QcProtocol::encode(QcMessage{message}), sender);
    if (!decoded) {
        qWarning() << "decode failed:" << decoded.error();
        return {};
    }
    return std::get<T>(*decoded);
}

} // namespace

// The grindstone (decisions E-1243 to E-1245): its rules (enchantments but curses go, a book
// left without any becomes a plain book, two items of a kind repair each other with the curses
// of both, the prior work starts afresh, the experience between half and all of the table
// costs), its block (values, recipe, floor, wall and ceiling), the messages on the wire and the
// screen through the protocol (grinding, refusals, quick moves, orbs at the grindstone).
class TestGrindstone : public QcEnchantingFixture
{
    Q_OBJECT

private:
    static constexpr int topSlot = QcMsg::MoveInventoryItem::machineInputSlot;
    static constexpr int bottomSlot = QcMsg::MoveInventoryItem::machineFuelSlot;

    const QcMsg::GrindstoneState &grindstoneState() const { return m_client->workstations.grindstoneState; }

    // A worn and named diamond sword with sharpness III and the curse of vanishing, through
    // an anvil three times.
    QcItemStack cursedSword() const
    {
        QcItemStack sword = stackOf("qtcraft:diamond_sword", {{u"qtcraft:sharpness"_s, 3}, {u"qtcraft:vanishing_curse"_s, 1}})
                                .withName(u"Edge"_s)
                                .withPriorWork(3);
        sword.damage = 100;
        return sword;
    }

    // An iron pickaxe with `damage` uses worn off and `enchantments`.
    QcItemStack pickaxe(int damage, QList<QcEnchantment> enchantments = {}) const
    {
        QcItemStack stack = stackOf("qtcraft:iron_pickaxe", std::move(enchantments));
        stack.damage = damage;
        return stack;
    }

    QcItemStack book(QList<QcEnchantment> enchantments) const { return stackOf("qtcraft:enchanted_book", std::move(enchantments)); }

    QcItemStack ground(const QcGrindstone::Inputs &inputs) const { return QcGrindstone::output(*m_content, inputs); }

    // A grindstone three blocks east of the player, opened through the protocol.
    QcBlockPos openGrindstone()
    {
        const QcBlockPos at = tablePos();
        putAt(at.offset(0, -1, 0), id("qtcraft:stone"));
        putAt(at, id("qtcraft:grindstone"));
        send(QcMsg::UseItem{at, QcBlockFace::West});
        ticks(1);
        return at;
    }

    // Puts `stack` into the player's inventory and from there into the grindstone's `slot`.
    void putIntoGrindstone(const QcItemStack &stack, int slot)
    {
        player().inventory.setSlot(20, stack);
        move(20, slot);
    }

    // The experience in orbs and already collected by the player.
    qint64 experienceGiven() { return m_server->entities().orbs().totalPoints() + player().experience.total(); }

    // The state name of the block at `pos` without the namespace.
    QString nameAt(QcBlockPos pos) const { return m_content->stateName(*m_server->world().blockAt(pos)).remove(u"qtcraft:"_s); }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    void everyEnchantmentButTheCursesGoes()
    {
        const QcItemStack made = ground({cursedSword(), {}});
        QCOMPARE(made.item, item("qtcraft:diamond_sword"));
        QCOMPARE(made.count, 1);
        QCOMPARE(made.damage, 100);
        QCOMPARE(made.name(), u"Edge"_s);
        QCOMPARE(made.enchantments(), (QList<QcEnchantment>{{u"qtcraft:vanishing_curse"_s, 1}}));
        // One anvil use stays for the curse it keeps, as in the reference.
        QCOMPARE(made.priorWork(), 1);
        // In the bottom slot it is the same.
        QCOMPARE(ground({QcItemStack{}, cursedSword()}), made);

        // Without curses the prior work starts at nothing.
        QcItemStack plain = stackOf("qtcraft:iron_sword", {{u"qtcraft:sharpness"_s, 2}}).withPriorWork(4);
        const QcItemStack fresh = ground({plain, {}});
        QVERIFY(fresh.enchantments().isEmpty());
        QCOMPARE(fresh.priorWork(), 0);
    }

    void aBookWithoutEnchantmentsBecomesAPlainBook()
    {
        const QcItemStack plain = ground({book({{u"qtcraft:unbreaking"_s, 3}}), {}});
        QCOMPARE(plain.item, item("qtcraft:book"));
        QCOMPARE(plain.count, 1);
        QVERIFY(plain.enchantments().isEmpty());

        // A curse keeps the book enchanted, with the curse alone.
        const QcItemStack cursed = ground({book({{u"qtcraft:binding_curse"_s, 1}, {u"qtcraft:sharpness"_s, 5}}), {}});
        QCOMPARE(cursed.item, item("qtcraft:enchanted_book"));
        QCOMPARE(cursed.enchantments(), (QList<QcEnchantment>{{u"qtcraft:binding_curse"_s, 1}}));
    }

    void twoItemsOfAKindRepairEachOther()
    {
        // 250 uses: 50 and 100 left plus 5 % (12) make 162, so 88 worn off.
        QCOMPARE(m_content->item(item("qtcraft:iron_pickaxe")).durability, 250);
        const QcItemStack made = ground({pickaxe(200, {{u"qtcraft:efficiency"_s, 2}}), pickaxe(150, {{u"qtcraft:vanishing_curse"_s, 1}})});
        QCOMPARE(made.item, item("qtcraft:iron_pickaxe"));
        QCOMPARE(made.count, 1);
        QCOMPARE(made.damage, 88);
        // The curses of both stay, nothing else.
        QCOMPARE(made.enchantments(), (QList<QcEnchantment>{{u"qtcraft:vanishing_curse"_s, 1}}));
        QCOMPARE(made.priorWork(), 1);

        // Never beyond the full durability; plain items repair too.
        QCOMPARE(ground({pickaxe(10), pickaxe(0)}).damage, 0);
        QCOMPARE(ground({pickaxe(240), pickaxe(240)}).damage, 250 - (10 + 10 + 12));

        // Curses of both, each once.
        const QcItemStack both = ground({pickaxe(0, {{u"qtcraft:vanishing_curse"_s, 1}}), pickaxe(0, {{u"qtcraft:vanishing_curse"_s, 1}, {u"qtcraft:binding_curse"_s, 1}})});
        QCOMPARE(both.enchantments(), (QList<QcEnchantment>{{u"qtcraft:vanishing_curse"_s, 1}, {u"qtcraft:binding_curse"_s, 1}}));
    }

    void whatTheGrindstoneRefuses()
    {
        // A stack of more than one, a plain item alone, two different items.
        QVERIFY(ground({QcItemStack{item("qtcraft:iron_pickaxe"), 2, 0}, {}}).isEmpty());
        QVERIFY(ground({stackOf("qtcraft:iron_sword"), {}}).isEmpty());
        QVERIFY(ground({pickaxe(10), stackOf("qtcraft:iron_sword")}).isEmpty());
        QVERIFY(ground({}).isEmpty());
        // Items without durability go together only as exact twins of an item that stacks, and
        // both come out; enchanted books stack to one, so two of them make nothing (1.21).
        QVERIFY(ground({book({{u"qtcraft:unbreaking"_s, 3}}), book({{u"qtcraft:unbreaking"_s, 3}})}).isEmpty());
        QVERIFY(ground({book({{u"qtcraft:binding_curse"_s, 1}}), book({{u"qtcraft:binding_curse"_s, 1}})}).isEmpty());
        const QcItemStack stick = stackOf("qtcraft:stick", {{u"qtcraft:sharpness"_s, 1}});
        QVERIFY(ground({stick, stackOf("qtcraft:stick", {{u"qtcraft:sharpness"_s, 2}})}).isEmpty());
        const QcItemStack twins = ground({stick, stick});
        QCOMPARE(twins.item, item("qtcraft:stick"));
        QCOMPARE(twins.count, 2);
        QVERIFY(twins.enchantments().isEmpty());
        // An enchanted book that stores nothing gives nothing, as in 1.21.
        QVERIFY(ground({book({}), {}}).isEmpty());
        // Nothing to take off: an item with only its curses and their prior work stays as it is.
        const QcItemStack once = ground({cursedSword(), {}});
        QVERIFY(ground({once, {}}).isEmpty());

        // Shift-clicks take what wears or carries enchantments.
        QVERIFY(QcGrindstone::accepts(*m_content, pickaxe(0)));
        QVERIFY(QcGrindstone::accepts(*m_content, book({})));
        QVERIFY(!QcGrindstone::accepts(*m_content, QcItemStack{item("qtcraft:dirt"), 1, 0}));
    }

    void theExperienceLiesBetweenHalfAndAllOfTheTableCosts()
    {
        // Sharpness III costs 23 at the table (1 + 11 × 2, as in the reference); the curse counts nothing.
        QCOMPARE(QcGrindstone::experienceOf(*m_content, {cursedSword(), {}}), 23);
        const QcEnchantmentDefinition *efficiency = m_content->enchantment(u"qtcraft:efficiency"_s);
        const QcEnchantmentDefinition *unbreaking = m_content->enchantment(u"qtcraft:unbreaking"_s);
        QVERIFY(efficiency && unbreaking);
        QCOMPARE(efficiency->lowestPower(2), 11);
        QCOMPARE(unbreaking->lowestPower(1), 5);
        // Both inputs count.
        QCOMPARE(QcGrindstone::experienceOf(*m_content, {pickaxe(0, {{u"qtcraft:efficiency"_s, 2}}), pickaxe(0, {{u"qtcraft:unbreaking"_s, 1}})}), 16);
        // Nothing to grind, nothing to gain.
        QCOMPARE(QcGrindstone::experienceOf(*m_content, {stackOf("qtcraft:iron_sword"), {}}), 0);
        QCOMPARE(QcGrindstone::experienceOf(*m_content, {book({{u"qtcraft:binding_curse"_s, 1}}), {}}), 0);

        // Half rounded up plus a share of it: 12 to 23 for 23.
        QCOMPARE(QcGrindstone::experienceDrop(23, 0.0), 12);
        QCOMPARE(QcGrindstone::experienceDrop(23, 0.9999), 23);
        QCOMPARE(QcGrindstone::experienceDrop(1, 0.5), 1);
        QCOMPARE(QcGrindstone::experienceDrop(0, 0.5), 0);
        QRandomGenerator random(1243);
        int lowest = 23;
        int highest = 0;
        for (int draw = 0; draw < 400; ++draw) {
            const int points = QcGrindstone::experienceDrop(23, random.generateDouble());
            lowest = std::min(lowest, points);
            highest = std::max(highest, points);
        }
        QCOMPARE(lowest, 12);
        QCOMPARE(highest, 23);
    }

    void theBlockHasTheRoleModelsValues()
    {
        const QcBlockDefinition &block = m_content->block(id("qtcraft:grindstone"));
        QVERIFY(block.opensGrindstone);
        QCOMPARE(block.hardness, 2.0);
        QCOMPARE(block.blast.resistance, 6.0);
        QCOMPARE(block.tool, u"pickaxe"_s);
        QVERIFY(block.toolLevel >= 1);
        QVERIFY(!block.opaque);
        // Wheel, axle bearings and legs all collide, as in the role model, in every attachment.
        for (const QString &attach : {u"floor"_s, u"ceiling"_s, u"north"_s}) {
            const std::optional<QcBlockId> state = m_content->stateId(u"qtcraft:grindstone[attach=%1,facing=north]"_s.arg(attach));
            QVERIFY(state);
            const QcBlockState &shape = m_content->state(*state);
            QCOMPARE(shape.collision.size(), 5);
            QCOMPARE(shape.collision, shape.boxes);
        }

        // Stick, stone slab, stick over two planks with a gap.
        QList<QcItemStack> grid(9);
        grid[0] = QcItemStack{item("qtcraft:stick"), 1, 0};
        grid[1] = QcItemStack{item("qtcraft:stone_slab"), 1, 0};
        grid[2] = QcItemStack{item("qtcraft:stick"), 1, 0};
        grid[3] = QcItemStack{item("qtcraft:oak_planks"), 1, 0};
        grid[5] = QcItemStack{item("qtcraft:spruce_planks"), 1, 0};
        const std::optional<qsizetype> recipe = QcCrafting::match(*m_content, grid, 3);
        QVERIFY(recipe);
        QCOMPARE(m_content->recipes()[*recipe].resultItem, u"qtcraft:grindstone"_s);
        QCOMPARE(m_content->recipes()[*recipe].resultCount, 1);
    }

    void itStandsOnTheFloorHangsOnWallsAndCeilings()
    {
        join();
        ticks(2);
        face(90.0f);
        ticks(1);
        hold(u"grindstone"_s, 3);

        // On the floor it turns where the player looks.
        const QcBlockPos floor = m_feet.offset(2, 0, 0);
        putAt(floor.offset(0, -1, 0), id("qtcraft:stone"));
        send(QcMsg::UseItem{floor.offset(0, -1, 0), QcBlockFace::Up});
        ticks(1);
        QCOMPARE(nameAt(floor), u"grindstone[attach=floor,facing=east]"_s);

        // On a wall it hangs towards the wall.
        const QcBlockPos wall = m_feet.offset(2, 0, 2);
        putAt(wall, id("qtcraft:stone"));
        send(QcMsg::UseItem{wall, QcBlockFace::West});
        ticks(1);
        QCOMPARE(nameAt(wall.offset(-1, 0, 0)), u"grindstone[attach=east,facing=east]"_s);

        // Under a ceiling it hangs from it.
        const QcBlockPos ceiling = m_feet.offset(2, 2, -2);
        putAt(ceiling, id("qtcraft:stone"));
        send(QcMsg::UseItem{ceiling, QcBlockFace::Down});
        ticks(1);
        QCOMPARE(nameAt(ceiling.offset(0, -1, 0)), u"grindstone[attach=ceiling,facing=east]"_s);
    }

    void theMessagesSurviveTheWire()
    {
        const QcBlockPos at{3, 64, -7};
        QCOMPARE(roundTrip(QcMsg::OpenGrindstone{at}, QcProtocol::Peer::Server).pos, at);
        const QcMsg::GrindstoneState state{cursedSword(), pickaxe(5), ground({cursedSword(), {}})};
        const QcMsg::GrindstoneState copy = roundTrip(state, QcProtocol::Peer::Server);
        QCOMPARE(copy.top, state.top);
        QCOMPARE(copy.bottom, state.bottom);
        QCOMPARE(copy.output, state.output);
        QCOMPARE(roundTrip(QcMsg::GrindItem{state.output}, QcProtocol::Peer::Client).output, state.output);
        // Grinding comes only from clients, a close from both.
        QVERIFY(!QcProtocol::decode(QcProtocol::encode(QcMsg::GrindItem{}), QcProtocol::Peer::Server));
        QVERIFY(QcProtocol::decode(QcProtocol::encode(QcMsg::CloseGrindstone{}), QcProtocol::Peer::Server));
        QVERIFY(QcProtocol::decode(QcProtocol::encode(QcMsg::CloseGrindstone{}), QcProtocol::Peer::Client));
        QVERIFY(!QcProtocol::decode(QcProtocol::encode(QcMsg::GrindstoneState{}), QcProtocol::Peer::Client));
    }

    void theScreenGrindsThroughTheProtocol()
    {
        join();
        const QcBlockPos at = openGrindstone();
        QCOMPARE(m_client->workstations.grindstone, std::optional(at));
        putIntoGrindstone(cursedSword(), topSlot);
        QCOMPARE(grindstoneState().output, ground({cursedSword(), {}}));

        // An output the client did not see takes nothing.
        send(QcMsg::GrindItem{grindstoneState().output.withName(u"Other"_s)});
        QCOMPARE(grindstoneState().top, cursedSword());
        QCOMPARE(experienceGiven(), 0);

        send(QcMsg::GrindItem{grindstoneState().output});
        QCOMPARE(grindstoneState().top.enchantments(), (QList<QcEnchantment>{{u"qtcraft:vanishing_curse"_s, 1}}));
        QCOMPARE(grindstoneState().top.priorWork(), 1);
        QVERIFY(grindstoneState().bottom.isEmpty());
        // The sword ground once has nothing more to give.
        QVERIFY(grindstoneState().output.isEmpty());
        // Sharpness III: 12 to 23 points as orbs at the grindstone.
        const qint64 points = experienceGiven();
        QVERIFY2(points >= 12 && points <= 23, qPrintable(QString::number(points)));
        // Asking again, for the old output or the empty one, gives nothing more.
        const QcItemStack once = QcGrindstone::output(*m_content, {cursedSword(), {}});
        send(QcMsg::GrindItem{once});
        send(QcMsg::GrindItem{});
        QCOMPARE(experienceGiven(), points);
        QCOMPARE(grindstoneState().top, once);
        for (const QcExperienceOrb &orb : m_server->entities().orbs().orbs()) {
            QVERIFY(std::abs(orb.motion.position.x - (at.x + 0.5)) < 1.5 && std::abs(orb.motion.position.z - (at.z + 0.5)) < 1.5);
        }

        // Closing gives the sword back, with its curse.
        send(QcMsg::CloseGrindstone{});
        ticks(1);
        QCOMPARE(player().inventory.countOf(item("qtcraft:diamond_sword")), 1);
    }

    void twoPickaxesMergeOnTheScreen()
    {
        join();
        openGrindstone();
        putIntoGrindstone(pickaxe(200, {{u"qtcraft:efficiency"_s, 2}}), topSlot);
        putIntoGrindstone(pickaxe(150), bottomSlot);
        QCOMPARE(grindstoneState().output.damage, 88);
        send(QcMsg::GrindItem{grindstoneState().output});
        QCOMPARE(grindstoneState().top.damage, 88);
        QVERIFY(grindstoneState().top.enchantments().isEmpty());
        QVERIFY(grindstoneState().bottom.isEmpty());
        QVERIFY(experienceGiven() > 0);
    }

    void aBrokenGrindstoneAndLeavingGiveTheSlotsBack()
    {
        QTemporaryDir dir;
        QcServerConfig config;
        config.worldDirectory = dir.path();
        join(config);
        const QcBlockPos at = openGrindstone();
        putIntoGrindstone(cursedSword(), topSlot);
        QVERIFY(m_server->world().setBlock(at, qcAirBlockId));
        ticks(2);
        QVERIFY(!player().screen.grindstone.has_value());
        QVERIFY(!m_client->workstations.grindstone.has_value());
        QCOMPARE(countOf(item("qtcraft:diamond_sword")), 1);
        QCOMPARE(experienceGiven(), 0);

        // Leaving with the sword in the grindstone keeps it in the inventory.
        openGrindstone();
        move(slotOf(item("qtcraft:diamond_sword")), bottomSlot);
        QCOMPARE(grindstoneState().bottom, cursedSword());
        m_client->connection.close();
        QcTestUtil::pump();
        ticks(1);
        rejoin();
        QVERIFY(!player().screen.grindstone.has_value());
        QCOMPARE(countOf(item("qtcraft:diamond_sword")), 1);
        QCOMPARE(droppedCount(item("qtcraft:diamond_sword")), 0);
        // The world closes before its folder goes.
        m_client.reset();
        m_server.reset();
    }

    void spectatorsAndDeathEmptyTheSlots()
    {
        QcServerConfig config;
        config.keepInventory = false;
        join(config);
        openGrindstone();
        putIntoGrindstone(cursedSword(), topSlot);

        // A switch to spectator closes the screen and gives the sword back; a spectator's
        // grinding is refused.
        chat(u"/gamemode spectator"_s);
        ticks(1);
        QVERIFY(!player().screen.grindstone.has_value());
        QCOMPARE(countOf(item("qtcraft:diamond_sword")), 1);
        send(QcMsg::GrindItem{QcGrindstone::output(*m_content, {cursedSword(), {}})});
        ticks(1);
        QCOMPARE(experienceGiven(), 0);
        QCOMPARE(player().inventory.slot(slotOf(item("qtcraft:diamond_sword"))), cursedSword());
        chat(u"/gamemode survival"_s);
        ticks(1);

        // Death drops what lies in the slots; the sword with the curse of vanishing is gone.
        openGrindstone();
        move(slotOf(item("qtcraft:diamond_sword")), topSlot);
        putIntoGrindstone(pickaxe(30, {{u"qtcraft:efficiency"_s, 2}}), bottomSlot);
        QCOMPARE(grindstoneState().top, cursedSword());
        chat(u"/kill"_s);
        ticks(2);
        QVERIFY(!player().screen.grindstone.has_value());
        QCOMPARE(droppedCount(item("qtcraft:iron_pickaxe")), 1);
        QCOMPARE(droppedCount(item("qtcraft:diamond_sword")), 0);
        QCOMPARE(experienceGiven(), 0);
    }

    void onlyFittingItemsGoIn()
    {
        join();
        openGrindstone();
        player().inventory.setSlot(20, QcItemStack{item("qtcraft:dirt"), 4, 0});
        player().inventory.setSlot(21, book({{u"qtcraft:unbreaking"_s, 3}}));
        player().inventory.setSlot(22, pickaxe(30));
        // Dirt never goes in, neither by hand nor by shift-click.
        move(20, topSlot);
        send(QcMsg::QuickMoveItem{20});
        ticks(1);
        QCOMPARE(player().inventory.slot(20).item, item("qtcraft:dirt"));
        QVERIFY(grindstoneState().top.isEmpty());

        // Shift-clicks fill the top slot, then the bottom one.
        send(QcMsg::QuickMoveItem{21});
        send(QcMsg::QuickMoveItem{22});
        ticks(1);
        QCOMPARE(grindstoneState().top.item, item("qtcraft:enchanted_book"));
        QCOMPARE(grindstoneState().bottom.item, item("qtcraft:iron_pickaxe"));
        // A book and a pickaxe make nothing.
        QVERIFY(grindstoneState().output.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestGrindstone)
#include "test_grindstone.moc"
