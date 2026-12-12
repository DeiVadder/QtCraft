// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "fixtures/QcServerTestFixture.h"
#include "server/bosses/QcServerDragonFight.h"
#include "server/core/QcServerState.h"
#include "server/dimensions/QcServerDimension.h"

#include <QList>
#include <QString>

// The server, raw client and helpers the tests of the fight in the End share (stage 91.1b,
// decisions E-1260 to E-1266): the dimensions by name, the dragon and its arena, a floor to stand
// on, the way into the End and a dragon that dies at once. Ticks are stepped by hand.
class QcEndFightFixture : public QcServerTestFixture
{
    Q_OBJECT

protected:
    inline static const QString endName = QStringLiteral("qtcraft:end");
    inline static const QString netherName = QStringLiteral("qtcraft:nether");
    inline static const QString overworldName = QStringLiteral("qtcraft:overworld");
    inline static const QString dragonName = QStringLiteral("qtcraft:shade_dragon");
    // Where the player stands in the End: on a floor of end stone far from the arena.
    static constexpr QcBlockPos endFeet{100, 60, 0};

    QcServerDimension &dimension(const QString &name)
    {
        QcResult<QcServerDimension *> opened = m_server->openDimension(name);
        if (!opened) {
            qFatal("the dimension does not open: %s", qPrintable(opened.error()));
        }
        return **opened;
    }

    QcServerDimension &end() { return dimension(endName); }

    // The raw client's player, in whichever dimension he is.
    QcServerClient &player()
    {
        for (const QString &name : {overworldName, endName, netherName}) {
            if (!dimension(name).entities().clients().empty()) {
                return *dimension(name).entities().clients().front();
            }
        }
        qFatal("the player is in no dimension");
        // MSVC does not take qFatal for noreturn in release builds (C4715).
        Q_UNREACHABLE();
    }

    const QcMobDefinition &dragonKind() const { return m_content->mobs()[*m_content->mobKind(dragonName)]; }
    const QcDragonDefinition &dragon() const { return *dragonKind().dragon; }

    // The arena the End's generator names for the dragon's exit portal.
    QcBossArena arena()
    {
        const std::optional<QcBossArena> found = end().world().generator().bossArena(id("qtcraft:end_portal"));
        if (!found) {
            qFatal("the End has no arena");
        }
        return *found;
    }

    // The creatures of `name` in the End.
    QList<const QcCreature *> inEnd(const QString &name)
    {
        QList<const QcCreature *> found;
        for (const QcCreature &mob : end().entities().creatures().mobs()) {
            if (m_content->mobs()[mob.type].name == name) {
                found.append(&mob);
            }
        }
        return found;
    }

    // A floor of `block` round `feet` in `world` with air above, its chunks loaded.
    void floor(QcServerWorld &world, QcBlockPos feet, const char *block)
    {
        for (int cx = -1; cx <= 1; ++cx) {
            for (int cz = -1; cz <= 1; ++cz) {
                world.loadChunk({feet.chunk().x + cx, feet.chunk().z + cz});
            }
        }
        for (int dx = -4; dx <= 4; ++dx) {
            for (int dz = -4; dz <= 4; ++dz) {
                QVERIFY(world.setBlock(feet.offset(dx, -1, dz), id(block)));
                for (int dy = 0; dy <= 3; ++dy) {
                    QVERIFY(world.setBlock(feet.offset(dx, dy, dz), qcAirBlockId));
                }
            }
        }
    }

    // Into the End onto a floor of end stone, in creative mode (the dragon does not end him).
    void goToEnd()
    {
        chat(QStringLiteral("/gamemode creative"));
        chat(QStringLiteral("/gamerule mobSpawning false"));
        floor(end().world(), endFeet, "qtcraft:end_stone");
        chat(QStringLiteral("/tp %1 %2 %3 in %4").arg(endFeet.x + 0.5).arg(endFeet.y).arg(endFeet.z + 0.5).arg(endName));
        idle(3);
        QCOMPARE(m_client->dimensions.last(), endName);
        QVERIFY(waitForArena());
    }

    // Whether the chunks of the End's arena are loaded (QcServerDragonFight::arenaChunks).
    bool arenaLoaded()
    {
        constexpr int radius = QcServerDragonFight::arenaChunkRadius;
        for (int x = -radius; x <= radius; ++x) {
            for (int z = -radius; z <= radius; ++z) {
                if (end().world().chunk({x, z}) == nullptr) {
                    return false;
                }
            }
        }
        return true;
    }

    // Steps ticks until the chunks of the End's arena are loaded with their creatures and the
    // fight began; whether they were within a few hundred.
    bool waitForArena()
    {
        for (int tick = 0; tick < 600; ++tick) {
            if (arenaLoaded() && end().fight().state().begun) {
                return true;
            }
            ticks(1);
        }
        return false;
    }

    // The one dragon of the End, without its mind so it stays above the podium; 0 for none or more.
    quint32 stillDragon()
    {
        const QList<const QcCreature *> dragons = inEnd(dragonName);
        if (dragons.size() != 1) {
            QcTestUtil::failCase(QStringLiteral("%1 dragons in the End").arg(dragons.size()));
            return 0;
        }
        const quint32 dragonId = dragons.constFirst()->id;
        chat(QStringLiteral("/mob %1 noai on").arg(dragonId));
        ticks(1);
        return dragonId;
    }

    // Kills the dragon `dragonId` (without a mind: its death runs at once) with the command and
    // lets it die; returns the experience dropped.
    qint64 killAndWait(quint32 dragonId)
    {
        const qint64 before = end().entities().orbs().totalPoints();
        chat(QStringLiteral("/mob %1 kill").arg(dragonId));
        const QcCreature *dying = end().entities().creatures().find(dragonId);
        if (!dying || !dying->deathRuns()) {
            QcTestUtil::failCase(QStringLiteral("the dragon %1 does not die").arg(dragonId));
            return 0;
        }
        ticks(QcServerDragonFight::deathTicks(dragonKind()) + 1);
        return end().entities().orbs().totalPoints() - before;
    }
};
