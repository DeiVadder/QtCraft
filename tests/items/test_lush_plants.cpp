// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcServerTestFixture.h"
#include "fixtures/QcTestUtil.h"

using namespace Qt::StringLiterals;

// The plants of the lush caves through the server (package 101.2, decisions E-1497 to E-1499):
// bone meal spreads moss, grows an azalea into an azalea tree on rooted dirt, hanging roots under
// rooted dirt, berries on cave vines and a big dripleaf from a small one; a hoe turns rooted dirt
// into dirt and drops hanging roots; glow berries are picked with the use button; a big dripleaf
// tilts after 10 ticks, drops after 10 more and rises after 100, as in the reference.
class TestLushPlants : public QcServerTestFixture
{
    Q_OBJECT

private:
    void hold(const char *name)
    {
        const int slot = slotOf(item(name));
        QVERIFY2(slot >= 0 && slot < 9, name);
        send(QcMsg::SelectHotbarSlot{slot});
    }

    void use(QcBlockPos pos, QcBlockFace face = QcBlockFace::Up) { send(QcMsg::UseItem{pos, face}); }

    [[nodiscard]] QcBlockId at(QcBlockPos pos) const { return *m_server->world().blockAt(pos); }
    [[nodiscard]] QString nameAt(QcBlockPos pos) const { return m_content->block(at(pos)).name; }
    [[nodiscard]] QString property(QcBlockPos pos, const QString &name) const { return m_content->property(at(pos), name); }

    // A stone ceiling over `top` with air below it down to `bottom` (both included).
    void openShaft(QcBlockPos bottom, QcBlockPos top)
    {
        for (int y = bottom.y; y <= top.y; ++y) {
            m_server->world().setBlock({bottom.x, y, bottom.z}, qcAirBlockId);
        }
        m_server->world().setBlock(top.offset(0, 1, 0), id("qtcraft:stone"));
    }

    // Bone meal on `pos` until `done`, at most `tries` times.
    template <typename Done>
    bool fertilizeUntil(QcBlockPos pos, Done done, int tries)
    {
        for (int attempt = 0; attempt < tries && !done(); ++attempt) {
            use(pos);
            ticks(2);
        }
        return done();
    }

private slots:
    void boneMealSpreadsMossOverStone()
    {
        join();
        chat(u"/give bone_meal 4"_s);
        hold("qtcraft:bone_meal");

        const QcBlockPos centre = m_feet.offset(2, -1, 2);
        for (int dx = -3; dx <= 3; ++dx) {
            for (int dz = -3; dz <= 3; ++dz) {
                m_server->world().setBlock(centre.offset(dx, 0, dz), id("qtcraft:stone"));
            }
        }
        m_server->world().setBlock(centre, id("qtcraft:moss_block"));
        use(centre);
        idle(2);

        int moss = 0;
        for (int dx = -2; dx <= 2; ++dx) {
            for (int dz = -2; dz <= 2; ++dz) {
                moss += nameAt(centre.offset(dx, 0, dz)) == u"qtcraft:moss_block"_s ? 1 : 0;
            }
        }
        // The role model's patch of radius 1 or 2 without corners: at least the cross of radius 1.
        QVERIFY2(moss >= 5, qPrintable(QString::number(moss)));
        QCOMPARE(nameAt(centre.offset(3, 0, 3)), u"qtcraft:stone"_s);
        QCOMPARE(countOf(item("qtcraft:bone_meal")), 3);
    }

    void azaleaGrowsIntoATreeOnRootedDirt()
    {
        join();
        chat(u"/give bone_meal 64"_s);
        hold("qtcraft:bone_meal");

        const QcBlockPos azalea = m_feet.offset(2, 0, 2);
        m_server->world().setBlock(azalea.offset(0, -1, 0), id("qtcraft:moss_block"));
        m_server->world().setBlock(azalea, id("qtcraft:azalea"));
        // Azaleas grow only with bone meal.
        ticks(400);
        QCOMPARE(nameAt(azalea), u"qtcraft:azalea"_s);

        QVERIFY(fertilizeUntil(azalea, [&] { return nameAt(azalea) != u"qtcraft:azalea"_s; }, 40));
        QCOMPARE(nameAt(azalea), u"qtcraft:oak_log"_s);
        QCOMPARE(nameAt(azalea.offset(0, -1, 0)), u"qtcraft:rooted_dirt"_s);
    }

    void rootedDirtGivesHangingRoots()
    {
        join();
        chat(u"/give bone_meal 4"_s);
        chat(u"/give wooden_hoe 1"_s);

        const QcBlockPos dirt = m_feet.offset(2, 3, 0);
        m_server->world().setBlock(dirt, id("qtcraft:rooted_dirt"));
        m_server->world().setBlock(dirt.offset(0, -1, 0), qcAirBlockId);
        hold("qtcraft:bone_meal");
        use(dirt, QcBlockFace::Down);
        QCOMPARE(nameAt(dirt.offset(0, -1, 0)), u"qtcraft:hanging_roots"_s);

        const QcBlockPos ground = m_feet.offset(-2, -1, 0);
        m_server->world().setBlock(ground, id("qtcraft:rooted_dirt"));
        hold("qtcraft:wooden_hoe");
        use(ground);
        QCOMPARE(nameAt(ground), u"qtcraft:dirt"_s);
        QVERIFY(droppedCount(item("qtcraft:hanging_roots")) >= 1);
    }

    void glowBerriesArePickedAndGrownWithBoneMeal()
    {
        join();
        chat(u"/give bone_meal 4"_s);
        const QcBlockPos vine = m_feet.offset(1, 2, 0);
        openShaft(vine, vine);
        m_server->world().setBlock(vine, id("qtcraft:cave_vines"));

        hold("qtcraft:bone_meal");
        use(vine, QcBlockFace::North);
        QCOMPARE(nameAt(vine), u"qtcraft:cave_vines_lit"_s);
        QCOMPARE(m_content->block(at(vine)).lightLevel, 14);

        // Picking with an empty hand turns it back and drops the berries.
        send(QcMsg::SelectHotbarSlot{8});
        use(vine, QcBlockFace::North);
        QCOMPARE(nameAt(vine), u"qtcraft:cave_vines"_s);
        QCOMPARE(droppedCount(item("qtcraft:glow_berries")), 1);
    }

    void caveVinesHangFromTheirKin()
    {
        join();
        const QcBlockPos top = m_feet.offset(-1, 3, -1);
        openShaft(top.offset(0, -2, 0), top);
        m_server->world().setBlock(top, id("qtcraft:cave_vines_lit"));
        m_server->world().setBlock(top.offset(0, -1, 0), id("qtcraft:cave_vines"));
        m_server->world().setBlock(top.offset(0, -2, 0), id("qtcraft:cave_vines_lit"));
        ticks(5);
        QCOMPARE(nameAt(top.offset(0, -2, 0)), u"qtcraft:cave_vines_lit"_s);
        QCOMPARE(nameAt(top.offset(0, -1, 0)), u"qtcraft:cave_vines"_s);
    }

    void smallDripleafGrowsIntoABigOne()
    {
        join();
        chat(u"/give bone_meal 4"_s);
        hold("qtcraft:bone_meal");

        const QcBlockPos base = m_feet.offset(2, 0, -2);
        m_server->world().setBlock(base.offset(0, -1, 0), id("qtcraft:clay"));
        const QcBlockId lower = m_content->withProperty(id("qtcraft:small_dripleaf"), u"half"_s, u"bottom"_s);
        m_server->world().setBlock(base, lower);
        m_server->world().setBlock(base.offset(0, 1, 0), m_content->withProperty(lower, u"half"_s, u"top"_s));
        for (int y = 2; y <= 6; ++y) {
            m_server->world().setBlock(base.offset(0, y, 0), qcAirBlockId);
        }
        use(base);

        // The role model's 2 to 5 blocks: stems under one head.
        int height = 0;
        while (height < 6 && nameAt(base.offset(0, height, 0)) == u"qtcraft:big_dripleaf_stem"_s) {
            ++height;
        }
        QCOMPARE(nameAt(base.offset(0, height, 0)), u"qtcraft:big_dripleaf"_s);
        QVERIFY2(height + 1 >= 2 && height + 1 <= 5, qPrintable(QString::number(height + 1)));
    }

    void bigDripleafTiltsWithTheTimesOfTheReference()
    {
        join();
        const QcBlockPos leaf = m_feet.offset(0, -1, 0);
        m_server->world().setBlock(leaf.offset(0, -1, 0), id("qtcraft:clay"));
        m_server->world().setBlock(leaf, id("qtcraft:big_dripleaf"));
        m_server->world().setBlock(leaf.offset(0, -2, 0), id("qtcraft:stone"));

        // The player settles on the leaf; its tilt starts at once.
        int tick = 0;
        while (tick < 40 && property(leaf, u"tilt"_s) == u"none"_s) {
            idle(1);
            ++tick;
        }
        QCOMPARE(property(leaf, u"tilt"_s), u"unstable"_s);

        const auto ticksUntil = [&](const QString &tilt) {
            int waited = 0;
            while (waited < 200 && property(leaf, u"tilt"_s) != tilt) {
                idle(1);
                ++waited;
            }
            return waited;
        };
        // Unstable for 10 ticks, partial for 10, full for 100 (the role model's).
        QCOMPARE(ticksUntil(u"partial"_s), 10);
        QCOMPARE(ticksUntil(u"full"_s), 10);
        // Full: the leaf has no collision, the player falls through.
        QVERIFY(m_content->state(at(leaf)).collision.isEmpty());
        // The player is below the leaf now and does not tilt it again.
        idle(10);
        QVERIFY(m_client->motion.position.y < leaf.y + 0.6875);
        QCOMPARE(ticksUntil(u"none"_s), 90);
    }
};

QTEST_GUILESS_MAIN(TestLushPlants)
#include "test_lush_plants.moc"
