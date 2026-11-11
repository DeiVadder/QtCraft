// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcEndPortalFixture.h"
#include "worldgen/strongholds/QcStrongholdBlocks.h"
#include "worldgen/strongholds/QcStrongholdRooms.h"

using namespace Qt::StringLiterals;

// When twelve eyes light a ring of end portal frames and when they do not (stage 90.2, decisions
// E-1201 and E-1202): the portal rooms of generated strongholds in all four turns light from
// their own frames; eleven eyes, a missing frame, a frame facing away, a frame out of reach and a
// filled frame light nothing; the ring replaces whatever its inside holds. Ticks by hand.
class TestEndPortalRings : public QcEndPortalFixture
{
    Q_OBJECT

private:
    using Plan = QcStrongholdPlan;

    // The frames of a portal room facing `facing`, as a stronghold plans them, moved so that the
    // middle of their ring lies at `middle`; none with an eye.
    QList<Plan::Frame> roomFrames(Plan::Side facing, QcBlockPos middle) const
    {
        Plan::Piece room;
        room.kind = Plan::Kind::PortalRoom;
        room.facing = facing;
        room.box = Plan::Piece::placed(Plan::Kind::PortalRoom, false, facing, {0, 0, 0});
        QList<Plan::Frame> frames = QcStrongholdRooms::framesOf(room, 7, 0.0);
        if (frames.size() != 12) {
            return {};
        }
        int sumX = 0;
        int sumZ = 0;
        for (const Plan::Frame &frame : std::as_const(frames)) {
            sumX += frame.at.x;
            sumZ += frame.at.z;
        }
        const QcBlockPos shift{middle.x - sumX / 12, middle.y - frames.constFirst().at.y, middle.z - sumZ / 12};
        for (Plan::Frame &frame : frames) {
            frame.at = frame.at.offset(shift.x, shift.y, shift.z);
        }
        return frames;
    }

    // Stands the player on a pillar of two stone blocks in the middle of the ring round `middle`,
    // within reach of every frame; the lower stone is inside the ring.
    void standAbove(QcBlockPos middle)
    {
        QVERIFY(m_server->world().setBlock(middle, id("qtcraft:stone")));
        QVERIFY(m_server->world().setBlock(middle.offset(0, 1, 0), id("qtcraft:stone")));
        chat(u"/tp %1 %2 %3"_s.arg(middle.x + 0.5).arg(middle.y + 2).arg(middle.z + 0.5));
        idle(2);
    }

    void joinWithEyes(int count)
    {
        m_content = QcTestUtil::loadContent();
        join();
        chat(u"/gamerule mobSpawning false"_s);
        holdEyes(count);
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    void strongholdRoomsLightInEveryTurn_data()
    {
        QTest::addColumn<int>("turn");
        QTest::newRow("north") << static_cast<int>(Plan::Side::North);
        QTest::newRow("east") << static_cast<int>(Plan::Side::East);
        QTest::newRow("south") << static_cast<int>(Plan::Side::South);
        QTest::newRow("west") << static_cast<int>(Plan::Side::West);
    }

    // The frames of a generated portal room, set as the stronghold's blocks set them, light when
    // the twelfth eye goes in, whichever way the room faces; the eleventh lights nothing.
    void strongholdRoomsLightInEveryTurn()
    {
        QFETCH(int, turn);
        joinWithEyes(12);
        const QcStrongholdBlocks::Resolved resolved = QcStrongholdBlocks::resolve(m_content->worldgen().terrainSettings().strongholds, *m_content);
        QVERIFY(resolved.blocks);
        const QcBlockPos middle = m_feet.offset(0, 0, -8);
        const QList<Plan::Frame> frames = roomFrames(static_cast<Plan::Side>(turn), middle);
        QCOMPARE(frames.size(), 12);
        for (const Plan::Frame &frame : frames) {
            QVERIFY(m_server->world().setBlock(frame.at, QcStrongholdBlocks::of(resolved.blocks->frames, frame.facing)));
        }
        standAbove(middle);
        for (const Plan::Frame &frame : frames) {
            QCOMPARE(portalCells(middle), 0);
            insert(frame.at);
            QVERIFY(hasEye(frame.at));
        }
        QCOMPARE(portalCells(middle), 9);
        QCOMPARE(countOf(item("qtcraft:shade_eye")), 0);
        QCOMPARE(dimension(overworldName()).portals().entries().size(), 1);
    }

    // The ring overwrites what lies inside it, as in the role model; a frame block inside keeps it
    // dark.
    void theRingReplacesItsInside()
    {
        joinWithEyes(2);
        const QcBlockPos middle = m_feet.offset(0, 0, -3);
        buildRing(middle, 3);
        QVERIFY(m_server->world().setBlock(middle.offset(-1, 0, -1), id("qtcraft:dirt")));
        QVERIFY(m_server->world().setBlock(middle.offset(1, 0, 0), id("qtcraft:cobblestone")));
        insert(frameOf(middle, 3));
        QCOMPARE(portalCells(middle), 9);

        const QcBlockPos other = m_feet.offset(0, 0, 3);
        buildRing(other, 0);
        setFrame(other, u"north"_s, true);
        insert(frameOf(other, 0));
        QVERIFY(hasEye(frameOf(other, 0)));
        QCOMPARE(portalCells(other), 0);
    }

    // An eye into one of two empty frames, a ring with a frame missing, a ring with one frame facing
    // away: the eye goes in and nothing lights.
    void incompleteRingsStayDark()
    {
        joinWithEyes(3);
        const QcBlockPos middle = m_feet.offset(0, 0, -3);

        buildRing(middle, 3);
        setFrame(frameOf(middle, 4), u"north"_s, false);
        insert(frameOf(middle, 3));
        QVERIFY(hasEye(frameOf(middle, 3)));
        QCOMPARE(portalCells(middle), 0);

        buildRing(middle, 3);
        QVERIFY(m_server->world().setBlock(frameOf(middle, 11), qcAirBlockId));
        insert(frameOf(middle, 3));
        QVERIFY(hasEye(frameOf(middle, 3)));
        QCOMPARE(portalCells(middle), 0);

        buildRing(middle, 3);
        setFrame(frameOf(middle, 7), u"north"_s, true);
        insert(frameOf(middle, 3));
        QVERIFY(hasEye(frameOf(middle, 3)));
        QCOMPARE(portalCells(middle), 0);
        QCOMPARE(countOf(item("qtcraft:shade_eye")), 0);
        QCOMPARE(dimension(overworldName()).portals().entries().size(), 0);
    }

    // Out of reach and into a frame that has its eye the use does nothing: the block and the eyes
    // in the hand stay as they are.
    void farOrFilledFramesTakeNothing()
    {
        joinWithEyes(2);
        const QcBlockPos far = m_feet.offset(0, 0, -12);
        buildRing(far, 3);
        insert(frameOf(far, 3));
        QVERIFY(!hasEye(frameOf(far, 3)));
        QCOMPARE(portalCells(far), 0);

        const QcBlockPos near = m_feet.offset(0, 0, -3);
        buildRing(near, 0);
        const QcBlockPos filled = frameOf(near, 3);
        const QcBlockId before = *m_server->world().blockAt(filled);
        insert(filled);
        QCOMPARE(*m_server->world().blockAt(filled), before);
        QCOMPARE(portalCells(near), 0);
        QCOMPARE(countOf(item("qtcraft:shade_eye")), 2);
    }
};

QTEST_GUILESS_MAIN(TestEndPortalRings)
#include "test_end_portal_rings.moc"
