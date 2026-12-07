// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/items/QcItemDefinition.h"
#include "common/gameplay/QcAdventureRules.h"
#include "common/gameplay/QcGameMode.h"
#include "common/geometry/QcBlockPos.h"
#include "common/protocol/QcMessages.h"

#include <optional>

class QcContentRegistry;
class QcServerCrafting;
class QcServerInventory;
class QcServerVehicles;
struct QcServerClient;
class QcServerState;

/*! \brief The game modes of the players (decisions E-282 to E-285): the mode of new players,
    changing a player's mode with the inventory set that belongs to it, the items of the creative
    catalogue and picking blocks with the middle mouse button. */
class QcServerGameModes
{
public:
    QcServerGameModes(QcServerState &state, QcServerInventory &inventory, QcServerCrafting &crafting, QcServerVehicles &vehicles);

    /*! Returns the mode of a player who joins the world for the first time: the server's setting
        (server.json, an unsaved world) or else the world's default. */
    QcGameMode defaultMode() const;
    /*! Puts the player \a client into \a mode. A mode of the other inventory set swaps the
        inventory and armour with the kept ones (a backpack open in the hand is closed and the
        crafting grid goes back into the old inventory first; decision E-283); a mode without
        flight ends a flight; a mode without a body leaves the minecart; leaving spectator mode
        stops the flight's momentum and lifts a player inside blocks out of them (decision
        E-730). Tells the player, sends the inventory and the player list again. Returns \c true
        when the inventory set was swapped. */
    bool setMode(QcServerClient &client, QcGameMode mode);
    /*! Applies to \a client what follows from its mode without changing it (frozen hunger);
        after joining. */
    static void applyRules(QcServerClient &client);
    /*! Sends \a client its mode; in adventure mode with the world's allow-lists \a adventure
        (decision E-735). */
    static void send(QcServerClient &client, const QcAdventureRules &adventure);
    /*! The world's allow-lists changed (/adventure): every playing adventure player gets them. */
    void sendAdventureRules() const;

    /*! Handles \a message (QcMsg::CreativeItem) of \a client: refused (the inventory is sent
        again) unless the player's mode has the item catalogue. */
    void creativeItem(QcServerClient &client, const QcMsg::CreativeItem &message);
    /*! Handles QcMsg::PickBlock of \a client for the block at \a pos: selects the block's item
        in the hotbar or swaps it in from the storage rows; in creative mode it comes from the
        catalogue when the inventory has none. */
    void pickBlock(QcServerClient &client, QcBlockPos pos);

    /*! Returns the item of \a content that stands for \a block: the block's own item, else one
        that places it (seeds for a crop), else its first drop. */
    [[nodiscard]] static std::optional<QcItemId> itemForBlock(const QcContentRegistry &content, QcBlockId block);

private:
    // A player who stops flying through blocks keeps no momentum; with the body inside blocks he
    // goes up to the nearest free place (QcSpectatorRules::freePlaceAbove). The client takes both
    // from the next state.
    void comeOutOfBlocks(QcServerClient &client) const;
    // A stack of a known item within its limits, of its data only the map id of a filled map
    // (decision E-823); empty for unknown items and no count.
    QcItemStack validStack(const QcItemStack &stack) const;
    void putIntoSlot(QcServerClient &client, int slot, const QcItemStack &stack) const;
    // Whether the armour slot took the stack (empty clears it).
    bool putIntoArmourSlot(QcServerClient &client, int slot, const QcItemStack &stack) const;
    // The hotbar slot a picked item goes to: the selected one when empty, else the first empty
    // one, else the selected one.
    static int pickTarget(const QcServerClient &client);

    QcServerState &m_state;
    QcServerInventory &m_inventory;
    QcServerCrafting &m_crafting;
    QcServerVehicles &m_vehicles;
};
