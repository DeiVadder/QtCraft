// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/protocol/QcMessages.h"

class QcServerInventory;
class QcServerState;
struct QcServerClient;

/*! \brief Placing a creature from an item (QcItemDefinition::placesCreature; the shade crystal,
    decision E-1380; the role model's end crystal item).

    Used on a block of \c {placesOn} (obsidian, bedrock) whose cell above is air and whose two
    cells above hold no body, it places the creature with its feet in the middle of the cell above
    and takes the item (not in creative mode). In a dimension with a boss it asks the dragon fight
    to look for a revival (QcDragonFight::askRevival, the role model's tryRespawn). Holds no state
    of its own, so the server makes one where it needs it. */
class QcCrystalPlacing
{
public:
    QcCrystalPlacing(QcServerState &state, QcServerInventory &inventory);

    /*! Places the creature of the held item of \a client on the block \a message clicked. Returns
        false when the item places no creature; a refused placement (wrong block, no room, out of
        reach) still returns true. */
    bool place(QcServerClient &client, const QcMsg::UseItem &message);

private:
    // Whether the two cells from `feet` up are air and touch no player or creature.
    [[nodiscard]] bool isFree(QcBlockPos feet) const;

    QcServerState &m_state;
    QcServerInventory &m_inventory;
};
