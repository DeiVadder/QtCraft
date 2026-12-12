// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/blockbehaviour/QcSignalDefinition.h"
#include "common/world/QcDayCycle.h"
#include "fixtures/QcServerTestFixture.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/benchmark/QcBenchmarkGenerator.h"
#include "worldgen/benchmark/QcBenchmarkWorlds.h"
#include "worldgen/benchmark/QcFlyingMachine.h"
#include "worldgen/benchmark/QcHordeArena.h"
#include "worldgen/benchmark/QcMachineField.h"
#include "worldgen/generators/QcWorldGenerators.h"

#include <algorithm>

using namespace Qt::StringLiterals;

// The prepared benchmark worlds (decisions E-1331 to E-1333): the horde keeps its 1000 zombies in
// the arena at night, the machines wait for the day and then fly east, and the world type
// "benchmark" makes them from their names.
class TestBenchmarkWorlds : public QcServerTestFixture
{
    Q_OBJECT

private:
    // Joins a server on the prepared world `name`, creative, with the chunks within `radius` of the
    // origin loaded.
    void joinPrepared(const QString &name, int radius)
    {
        QcServerConfig config;
        config.generator = QString::fromLatin1(QcWorldGenerators::benchmark);
        config.generatorOptions = name;
        config.generatorVersion = QcGeneratorVersion::lastFrozen;
        config.defaultGameMode = QcGameMode::Creative;
        join(config, QcWorldGenerators::create(config.generator, m_content, 0, name, config.generatorVersion));
        loadAround({0, 0, 0}, radius);
    }

    // The zombies of the world.
    QList<const QcCreature *> zombies() const
    {
        const QcCreatureKindId zombie = *m_content->mobKind(u"qtcraft:zombie"_s);
        QList<const QcCreature *> found;
        for (const QcCreature &creature : m_server->entities().creatures().mobs()) {
            if (creature.type == zombie) {
                found.append(&creature);
            }
        }
        return found;
    }

    // How far east of `origin` the rear piston of a machine is now, looking along its row; -1 when
    // none is there.
    int travelled(QcBlockPos origin) const
    {
        for (int east = 0; east < 64; ++east) {
            const std::optional<QcBlockId> block = m_server->world().blockAt(origin.offset(east, 0, 0));
            if (block && m_content->block(*block).name == u"qtcraft:signal_piston"_s) {
                return east;
            }
        }
        return -1;
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    void theNamesAreKnown()
    {
        QCOMPARE(QcBenchmarkWorlds::names(), (QStringList{u"horde"_s, u"machines"_s}));
        QVERIFY(!QcBenchmarkWorlds::isKnown(u"end"_s));
        QVERIFY(!QcBenchmarkWorlds::plan(u"end"_s, *m_content));
        QVERIFY(QcWorldGenerators::checkOptions(QString::fromLatin1(QcWorldGenerators::benchmark), u"horde"_s, *m_content).has_value());
        QVERIFY(!QcWorldGenerators::checkOptions(QString::fromLatin1(QcWorldGenerators::benchmark), u"end"_s, *m_content).has_value());
        // Not a world type of the menu.
        QVERIFY(!QcWorldGenerators::types().contains(QString::fromLatin1(QcWorldGenerators::benchmark)));
    }

    void theHordeStandsInTheArenaAtNight()
    {
        const std::optional<QcBenchmarkPlan> horde = QcBenchmarkWorlds::plan(u"horde"_s, *m_content);
        QVERIFY(horde);
        QCOMPARE(horde->warnings, QStringList());
        QCOMPARE(horde->setup.mobs.size(), QcHordeArena::zombies);
        for (const QcWorldSetup::Mob &mob : horde->setup.mobs) {
            QCOMPARE(mob.mob, u"qtcraft:zombie"_s);
            QVERIFY(QcHordeArena::inside.contains(static_cast<int>(std::floor(mob.at.x)), static_cast<int>(std::floor(mob.at.z))));
        }
        QVERIFY(!horde->setup.daylightCycle);
        QVERIFY(!horde->setup.mobSpawning);
        QCOMPARE(horde->setup.timeOfDay, std::optional<double>(QcDayCycle::midnightTime));

        // The generated arena has its walls.
        const QcBenchmarkGenerator generator(*m_content, u"horde"_s);
        const QcBlockPos wall{QcHordeArena::inside.minX - 1, horde->groundTop() + 1, 0};
        const std::shared_ptr<QcChunk> chunk = generator.generate(wall.chunk());
        QCOMPARE(m_content->block(chunk->block(wall.localX(), wall.y, wall.localZ())).name, u"qtcraft:stone_bricks"_s);
    }

    void theHordeKeepsItsZombies()
    {
        joinPrepared(u"horde"_s, 3);
        ticks(200);
        const QList<const QcCreature *> horde = zombies();
        QCOMPARE(horde.size(), QcHordeArena::zombies);
        const auto outside = std::ranges::count_if(horde, [](const QcCreature *zombie) {
            return !QcHordeArena::inside.contains(static_cast<int>(std::floor(zombie->motion.position.x)), static_cast<int>(std::floor(zombie->motion.position.z)));
        });
        QCOMPARE(outside, 0);
        QCOMPARE(std::ranges::count_if(horde, [](const QcCreature *zombie) { return zombie->burnTicks > 0; }), 0);
    }

    void theMachinesWaitForTheDayAndFly()
    {
        const std::optional<QcBenchmarkPlan> field = QcBenchmarkWorlds::plan(u"machines"_s, *m_content);
        QVERIFY(field);
        QCOMPARE(field->warnings, QStringList());
        const QList<QcBlockPos> origins = QcMachineField::machineOrigins(field->groundTop());
        QCOMPARE(origins.size(), QcMachineField::machineCount);
        QCOMPARE(field->blockCount(), origins.size() * (QcFlyingMachine::parts().size() + QcFlyingMachine::starter().size()));

        joinPrepared(u"machines"_s, 4);
        ticks(60);
        for (const QcBlockPos &origin : origins) {
            QCOMPARE(travelled(origin), 0);
        }

        // The day sets every machine off at the sensors' next look at the sky.
        chat(u"/time set day"_s);
        ticks(QcSignalDefinition::daylightIntervalTicks + 2 + QcFlyingMachine::ticksPerBlock * 5 + 2);
        for (const QcBlockPos &origin : origins) {
            const int east = travelled(origin);
            QVERIFY2(east >= 5 && east <= 6, qPrintable(u"machine at %1 %2 %3 travelled %4"_s.arg(origin.x).arg(origin.y).arg(origin.z).arg(east)));
        }
    }
};

QTEST_GUILESS_MAIN(TestBenchmarkWorlds)
#include "test_benchmark_worlds.moc"
