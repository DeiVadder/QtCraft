// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/blockrules/QcChorusSketch.h"
#include "common/content/blocks/QcBlockDefinition.h"

#include <QStringList>

#include <array>

class QcContentRegistry;

/*! \brief The block states the generator of the end places (decision E-1181), looked up once by
    name in the content: the rock of the islands, the pillars, the exit portal, the cages
    and the chorus plants.

    A state the content lacks becomes air and is named in warnings. */
class QcEndBlocks
{
public:
    /*! Looks the states up in \a content. */
    explicit QcEndBlocks(const QcContentRegistry &content);

    /*! Returns the rock of the islands (end stone). */
    [[nodiscard]] QcBlockId rock() const { return m_rock; }
    /*! Returns the block of the pillars (obsidian). */
    [[nodiscard]] QcBlockId pillar() const { return m_pillar; }
    /*! Returns the block of the exit portal's basin and of the crystals' seats (bedrock). */
    [[nodiscard]] QcBlockId bedrock() const { return m_bedrock; }
    /*! Returns the iron bars joined to the sides \a north, \a east, \a south and \a west. */
    [[nodiscard]] QcBlockId bars(bool north, bool east, bool south, bool west) const;
    /*! The side of a torch where its wall stands. */
    enum class Side : quint8
    {
        /*! The wall stands north of the torch. */
        North,
        /*! The wall stands east of the torch. */
        East,
        /*! The wall stands south of the torch. */
        South,
        /*! The wall stands west of the torch. */
        West,
    };

    /*! Returns the torch hanging on the wall on side \a side of it. */
    [[nodiscard]] QcBlockId wallTorch(Side side) const;
    /*! Returns the chorus stem joined to the sides whose bits \a joined sets: bit \c i for the
        face \c {qcAllBlockFaces[i]} (decision E-1364). */
    [[nodiscard]] QcBlockId chorusStem(int joined) const;
    /*! Returns the chorus flower of \a age (0 to QcChorusSketch::deadAge). */
    [[nodiscard]] QcBlockId chorusFlower(int age) const;
    /*! Returns what could not be found. */
    [[nodiscard]] const QStringList &warnings() const { return m_warnings; }

private:
    QcBlockId m_rock = qcAirBlockId;
    QcBlockId m_pillar = qcAirBlockId;
    QcBlockId m_bedrock = qcAirBlockId;
    // Indexed by north + 2 east + 4 south + 8 west.
    std::array<QcBlockId, 16> m_bars{};
    std::array<QcBlockId, 4> m_torches{};
    std::array<QcBlockId, 64> m_chorusStems{};
    std::array<QcBlockId, QcChorusSketch::deadAge + 1> m_chorusFlowers{};
    QStringList m_warnings;
};
