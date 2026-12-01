// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/items/QcItemSerializer.h"
#include "fixtures/QcPlayerUseFixture.h"
#include "server/signal/QcServerCircuits.h"
#include "server/weather/QcServerWeather.h"

#include <QDataStream>
#include <QTest>

using namespace Qt::StringLiterals;

// Package 101.5 through the server (decisions E-1535 to E-1543): glow lichen covers the sides it
// is placed on, drops a side whose block goes and spreads with bone meal; candles stack to four,
// light 3 each while lit, are lit by flint and steel and put out by hand; a candle on a whole cake
// makes a candle cake, which eaten becomes cake with a bite taken and drops the candle; glow ink
// makes a sign's text glow and an ink sac takes it off; the glow item frame carries its glow to
// the client; lightning meant for a place near a lightning rod strikes the rod, which gives a
// signal for 8 ticks.
class TestGlowAndCandles : public QcPlayerUseFixture
{
    Q_OBJECT

private:
    using Lines = QcSignText::Lines;

    // Air at `pos` on a dirt floor.
    void clearCell(QcBlockPos pos)
    {
        m_server->world().setBlock(pos, qcAirBlockId);
        m_server->world().setBlock(pos.offset(0, 1, 0), qcAirBlockId);
        m_server->world().setBlock(pos.offset(0, -1, 0), id("qtcraft:dirt"));
    }

    bool flagAt(QcBlockPos pos, const QString &name) const { return propertyAt(pos, name) == u"true"_s; }
    int lightAt(QcBlockPos pos) const { return m_content->state(*m_server->world().blockAt(pos)).light; }
    void use(QcBlockPos pos, QcBlockFace face = QcBlockFace::Up) { send(QcMsg::UseItem{pos, face}); }
    // Selects the last hotbar slot, which the tests leave empty.
    void holdNothing() { send(QcMsg::SelectHotbarSlot{QcInventory::hotbarSize - 1}); }
    const QcItemDefinition &itemNamed(const char *name) const { return m_content->item(item(name)); }

private slots:
    void cleanup() { closeWorld(); }

    void lichenCoversSidesAndDropsThem()
    {
        join();
        const QcBlockPos cell = m_feet.offset(2, 0, 0);
        const QcBlockPos wall = cell.offset(1, 0, 0);
        clearCell(cell);
        m_server->world().setBlock(wall, id("qtcraft:dirt"));

        hold(u"glow_lichen"_s, 4);
        use(wall, QcBlockFace::West);
        QCOMPARE(blockNameAt(cell), u"qtcraft:glow_lichen"_s);
        QVERIFY(flagAt(cell, u"east"_s));
        QVERIFY(!flagAt(cell, u"down"_s));
        // A second side on the same cell, the floor below it.
        use(cell.offset(0, -1, 0), QcBlockFace::Up);
        QVERIFY(flagAt(cell, u"east"_s));
        QVERIFY(flagAt(cell, u"down"_s));
        QCOMPARE(lightAt(cell), 7);

        // The wall goes: its side falls off, the floor's stays.
        holdNothing();
        mine(wall);
        ticks(2);
        QCOMPARE(blockNameAt(cell), u"qtcraft:glow_lichen"_s);
        QVERIFY(!flagAt(cell, u"east"_s));
        QVERIFY(flagAt(cell, u"down"_s));
    }

    void boneMealSpreadsLichen()
    {
        join();
        const QcBlockPos origin = m_feet.offset(-2, 0, 2);
        for (int dx = -2; dx <= 2; ++dx) {
            clearCell(origin.offset(dx, 0, 0));
        }
        m_server->world().setBlock(origin, state(u"glow_lichen[down=true]"_s));
        chat(u"/give bone_meal 8"_s);
        hold(u"bone_meal"_s, 1);
        const auto sides = [&] {
            int count = 0;
            for (int dx = -2; dx <= 2; ++dx) {
                const QcBlockPos pos = origin.offset(dx, 0, 0);
                for (const char *side : {"north", "east", "south", "west", "up", "down"}) {
                    count += blockNameAt(pos) == u"qtcraft:glow_lichen"_s && flagAt(pos, QString::fromLatin1(side)) ? 1 : 0;
                }
            }
            return count;
        };
        QCOMPARE(sides(), 1);
        use(origin, QcBlockFace::Up);
        ticks(1);
        QCOMPARE(sides(), 2);
    }

    void candlesStackLightAndGoOut()
    {
        join();
        const QcBlockPos cell = m_feet.offset(2, 0, 0);
        clearCell(cell);
        hold(u"red_candle"_s, 4);
        for (int amount = 1; amount <= 4; ++amount) {
            use(cell.offset(0, -1, 0));
            QCOMPARE(blockNameAt(cell), u"qtcraft:red_candle"_s);
            QCOMPARE(propertyAt(cell, u"amount"_s), QString::number(amount));
        }
        QCOMPARE(lightAt(cell), 0);

        hold(u"flint_and_steel"_s);
        use(cell);
        QVERIFY(flagAt(cell, u"lit"_s));
        // Three per candle, as in the reference.
        QCOMPARE(lightAt(cell), 12);

        holdNothing();
        use(cell);
        QVERIFY(!flagAt(cell, u"lit"_s));
        QCOMPARE(lightAt(cell), 0);
    }

    void candleOnCakeIsEatenWithTheFirstBite()
    {
        join();
        const QcBlockPos cake = m_feet.offset(2, 0, 0);
        clearCell(cake);
        m_server->world().setBlock(cake, id("qtcraft:cake"));
        hold(u"blue_candle"_s, 2);
        use(cake);
        QCOMPARE(blockNameAt(cake), u"qtcraft:blue_candle_cake"_s);
        QCOMPARE(countOf(baseItem(u"blue_candle"_s)), 1);
        // Only on a whole cake.
        m_server->world().setBlock(cake, state(u"cake[bites=1]"_s));
        use(cake);
        QCOMPARE(blockNameAt(cake), u"qtcraft:cake"_s);
        m_server->world().setBlock(cake, id("qtcraft:blue_candle_cake"));

        hold(u"flint_and_steel"_s);
        use(cake);
        QVERIFY(flagAt(cake, u"lit"_s));
        QCOMPARE(lightAt(cake), 3);

        // A full player eats nothing; a hungry one takes the first piece and the candle drops.
        holdNothing();
        use(cake);
        QVERIFY(!flagAt(cake, u"lit"_s));
        use(cake);
        QCOMPARE(blockNameAt(cake), u"qtcraft:blue_candle_cake"_s);
        chat(u"/feed 4"_s);
        use(cake);
        QCOMPARE(blockNameAt(cake), u"qtcraft:cake"_s);
        QCOMPARE(propertyAt(cake, u"bites"_s), u"1"_s);
        QCOMPARE(m_client->food, 6);
        ticks(2);
        QCOMPARE(droppedCount(baseItem(u"blue_candle"_s)), 1);
    }

    void glowInkMakesSignsGlow()
    {
        join();
        hold(u"oak_sign"_s);
        const QcBlockPos sign = m_feet.offset(0, 0, -2);
        clearCell(sign);
        face(0.0f);
        use(sign.offset(0, -1, 0));
        send(QcMsg::EditSign{sign, Lines{u"Shine"_s}});
        QVERIFY(!m_server->world().signs().glowingAt(sign));

        hold(u"glow_ink_sac"_s, 2);
        use(sign, QcBlockFace::South);
        ticks(1);
        QVERIFY(m_server->world().signs().glowingAt(sign));
        QCOMPARE(countOf(baseItem(u"glow_ink_sac"_s)), 1);
        QVERIFY(m_client->signTexts.last().glowing);
        // Glowing already: nothing more is taken.
        use(sign, QcBlockFace::South);
        QCOMPARE(countOf(baseItem(u"glow_ink_sac"_s)), 1);

        hold(u"ink_sac"_s);
        use(sign, QcBlockFace::South);
        ticks(1);
        QVERIFY(!m_server->world().signs().glowingAt(sign));
        QVERIFY(!m_client->signTexts.last().glowing);
        QCOMPARE(m_server->world().signs().at(sign)->at(0), u"Shine"_s);
    }

    void glowItemFrameGlows()
    {
        join();
        const QcItemDefinition &glow = itemNamed("qtcraft:glow_item_frame");
        QVERIFY(glow.hangs && glow.hangs->glow);
        QVERIFY(itemNamed("qtcraft:item_frame").hangs && !itemNamed("qtcraft:item_frame").hangs->glow);
        QCOMPARE(itemNamed("qtcraft:glow_ink_sac").signInk, u"glow"_s);
        QCOMPARE(itemNamed("qtcraft:ink_sac").signInk, u"plain"_s);
        // The client gets the glow with the content.
        QByteArray bytes;
        QDataStream out(&bytes, QIODevice::WriteOnly);
        QcItemSerializer::write(out, glow);
        QDataStream in(bytes);
        const std::optional<QcItemDefinition> read = QcItemSerializer::read(in);
        QVERIFY(read && read->hangs && read->hangs->glow);
    }

    void lightningStrikesTheRodWhichGivesASignal()
    {
        buildArea();
        chat(u"/gamerule fireSpread false"_s);
        // A rod on a stone post with a lamp beside the post's top.
        put(5, 0, 5, u"stone"_s);
        put(5, 1, 5, u"stone"_s);
        put(5, 2, 5, u"lightning_rod[attach=floor]"_s);
        put(4, 0, 5, u"stone"_s);
        put(4, 1, 5, u"signal_lamp"_s);
        ticks(2);

        QcServerWeather &weather = m_server->systems().weather;
        const QcBlockPos rod = at(5, 2, 5);
        const QcBlockPos near{rod.x + 20, 0, rod.z - 30};
        QCOMPARE(weather.redirected(near), rod.offset(0, 1, 0));
        // Not while something stands above it.
        put(5, 4, 5, u"stone"_s);
        QCOMPARE(weather.redirected(near), near);
        put(5, 4, 5, u"air"_s);

        weather.strike(rod.offset(0, 1, 0));
        ticks(1);
        QVERIFY(flag(5, 2, 5, u"powered"_s));
        ticks(2);
        QVERIFY(isBlock(4, 1, 5, "signal_lamp_lit"));
        ticks(12);
        QVERIFY(!flag(5, 2, 5, u"powered"_s));
    }
};

QTEST_GUILESS_MAIN(TestGlowAndCandles)
#include "test_glow_and_candles.moc"
