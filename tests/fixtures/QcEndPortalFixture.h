// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "fixtures/QcServerTestFixture.h"
#include "server/dimensions/QcServerDimension.h"
#include "worldgen/generators/QcTestTerrainGenerator.h"

#include <QTest>

#include <array>

// The test terrain with one stronghold at `place`, as /locate stronghold names it.
class QcStrongholdTestTerrain : public QcTestTerrainGenerator
{
public:
    QcStrongholdTestTerrain(std::shared_ptr<const QcContentRegistry> content, QcBlockPos place)
        : QcTestTerrainGenerator(std::move(content))
        , m_place(place)
    {
    }

    QcLocateResult locate(QStringView kind, QcBlockPos from, int reach) const override
    {
        Q_UNUSED(from);
        if (kind != QStringLiteral("stronghold")) {
            return {std::nullopt, reach};
        }
        return {QcLocatedPlace{m_place, std::nullopt}, reach};
    }

private:
    QcBlockPos m_place;
};

// A server whose player holds shade eyes and builds rings of end portal frames (stage 90.2,
// decisions E-1200 to E-1205): the twelve frames round a 3 x 3 middle, each facing it.
class QcEndPortalFixture : public QcServerTestFixture
{
    Q_OBJECT

protected:
    // One frame block of a ring: where it stands round the middle and where it faces.
    struct RingSide
    {
        int dx = 0;
        int dz = 0;
        const char *facing = "south";
    };

    // The twelve frame blocks round a 3 x 3 middle, each facing it (corners left out).
    static constexpr std::array<RingSide, 12> ringSides{{{-1, -2, "south"},
                                                         {0, -2, "south"},
                                                         {1, -2, "south"},
                                                         {-1, 2, "north"},
                                                         {0, 2, "north"},
                                                         {1, 2, "north"},
                                                         {-2, -1, "east"},
                                                         {-2, 0, "east"},
                                                         {-2, 1, "east"},
                                                         {2, -1, "west"},
                                                         {2, 0, "west"},
                                                         {2, 1, "west"}}};

    static QString endName() { return QStringLiteral("qtcraft:end"); }
    static QString overworldName() { return QStringLiteral("qtcraft:overworld"); }

    const QcPortalDefinition &endPortal() const { return *m_content->worldgen().portal(QStringLiteral("qtcraft:end")); }

    QcServerDimension &dimension(const QString &name)
    {
        QcResult<QcServerDimension *> opened = m_server->openDimension(name);
        if (!opened) {
            qFatal("the dimension does not open: %s", qPrintable(opened.error()));
        }
        return **opened;
    }

    // Gives `count` shade eyes and selects them.
    void holdEyes(int count)
    {
        chat(QStringLiteral("/give shade_eye %1").arg(count));
        ticks(1);
        const int slot = slotOf(item("qtcraft:shade_eye"));
        QVERIFY(slot >= 0 && slot < QcInventory::hotbarSize);
        send(QcMsg::SelectHotbarSlot{slot});
    }

    // Sets the frame block at `pos` facing `facing`, with an eye or without.
    void setFrame(QcBlockPos pos, const QString &facing, bool eye)
    {
        const QString state = QStringLiteral("qtcraft:end_portal_frame[facing=%1,eye=%2]").arg(facing, eye ? QStringLiteral("true") : QStringLiteral("false"));
        const std::optional<QcBlockId> block = m_content->stateId(state);
        QVERIFY2(block, qPrintable(state));
        QVERIFY(m_server->world().setBlock(pos, *block));
    }

    // The ring round the middle `middle` at the height of the frames, an eye in every frame but
    // ringSides[`empty`], each facing the middle when `faces`, else south; the middle empty.
    void buildRing(QcBlockPos middle, int empty, bool faces = true)
    {
        for (int i = 0; i < std::ssize(ringSides); ++i) {
            const RingSide &side = ringSides.at(static_cast<std::size_t>(i));
            setFrame(middle.offset(side.dx, 0, side.dz), faces ? QString::fromLatin1(side.facing) : QStringLiteral("south"), i != empty);
        }
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) {
                QVERIFY(m_server->world().setBlock(middle.offset(dx, 0, dz), qcAirBlockId));
            }
        }
    }

    // The frame ringSides[`index`] of the ring round `middle`.
    static QcBlockPos frameOf(QcBlockPos middle, int index)
    {
        const RingSide &side = ringSides.at(static_cast<std::size_t>(index));
        return middle.offset(side.dx, 0, side.dz);
    }

    bool isEndPortal(QcBlockPos pos) const
    {
        const std::optional<QcBlockId> block = m_server->world().blockAt(pos);
        return block && m_content->block(*block).name == QStringLiteral("qtcraft:end_portal");
    }

    // The end portal cells of the 3 x 3 middle round `middle`: 9 when lit, 0 when dark.
    int portalCells(QcBlockPos middle) const
    {
        int count = 0;
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) {
                count += isEndPortal(middle.offset(dx, 0, dz)) ? 1 : 0;
            }
        }
        return count;
    }

    // Whether the frame block at `pos` holds an eye.
    bool hasEye(QcBlockPos pos) const { return m_content->property(*m_server->world().blockAt(pos), QStringLiteral("eye")) == u"true"; }

    // Puts an eye into the frame block at `frame` from where the player stands.
    void insert(QcBlockPos frame) { send(QcMsg::UseItem{frame, QcBlockFace::Up}); }
};
