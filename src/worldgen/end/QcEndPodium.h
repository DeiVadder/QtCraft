// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcPlacedBlock.h"
#include "common/world/QcChunk.h"

#include <QList>

#include <optional>

class QcEndBlocks;

/*! \brief The exit portal in the middle of the main island of the end (decision E-1184), shaped as
    the role model's: a round basin of bedrock with a rim of radius 3, end stone below the rim, a
    column of bedrock four blocks high in its middle with a torch on each side, and the room above
    cleared.

    The generator builds it empty (inactive); the dragon fight (decision E-1262) fills its
    middle with portal blocks once the dragon is beaten, from blocks() with a portal. */
class QcEndPodium
{
public:
    /*! Places the podium with the floor of its portal (the cells portal blocks fill) at height
        \a floor above the origin. */
    explicit QcEndPodium(int floor);

    /*! Returns the height of the portal's cells. */
    [[nodiscard]] int floor() const { return m_floor; }
    /*! Returns every block of the podium in world coordinates with \a states; with \a portal its
        middle is filled with that block (active), otherwise with air. */
    [[nodiscard]] QList<QcPlacedBlock> blocks(const QcEndBlocks &states, std::optional<QcBlockId> portal = std::nullopt) const;
    /*! Returns the cell on the top of its column, where the egg of the first victory over the
        dragon lies (decision E-1262). */
    [[nodiscard]] QcBlockPos eggCell() const;
    /*! Returns the four cells, two blocks out from the column on each side one above the rim,
        that a crystal must touch to revive the dragon (decision E-1380; the role model's boxes
        beside the portal): crystals on the middle of each edge of the rim. */
    [[nodiscard]] QList<QcBlockPos> revivalCells() const;
    /*! Returns the cells portal blocks fill when the portal opens. */
    [[nodiscard]] QList<QcBlockPos> portalCells() const;
    /*! Builds the inactive podium's blocks that lie in \a chunk with \a states. */
    void build(QcChunk &chunk, const QcEndBlocks &states) const;

private:
    int m_floor = 64;
};
