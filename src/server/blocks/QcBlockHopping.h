// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"

#include <optional>

class QcServerBlocks;
class QcServerState;

/*! \brief Blocks that hop away when used or hit (QcBlockDefinition::hops; the shade egg,
    decision E-1382; the role model's dragon egg).

    A hop tries up to tries cells within horizontalReach blocks along x and z and verticalReach
    along y (each offset the difference of two draws, as in the role model) and moves the block
    to the first one that holds air in the world; there it falls like other falling blocks.
    Holds no state of its own, so the server makes one where it needs it. */
class QcBlockHopping
{
public:
    /*! The tries of a hop and how far it reaches (the role model's 1000, ±15 and ±7).
        \qcshared */
    static constexpr int tries = 1000;
    static constexpr int horizontalReach = 15;
    static constexpr int verticalReach = 7;

    QcBlockHopping(QcServerState &state, QcServerBlocks &blocks);

    /*! Returns whether the block at \a pos of the current dimension hops. */
    [[nodiscard]] bool hops(QcBlockPos pos) const;
    /*! Lets the block at \a pos hop when it hops; returns the cell it went to, none when it does
        not hop or found no free cell. */
    std::optional<QcBlockPos> hop(QcBlockPos pos);

private:
    QcServerState &m_state;
    QcServerBlocks &m_blocks;
};
