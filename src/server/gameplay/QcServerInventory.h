// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"
#include "common/inventory/QcItemStack.h"
#include "common/inventory/QcSlotList.h"
#include "common/protocol/QcMessages.h"
#include "server/blockentities/QcBlockEntities.h"
#include "server/core/QcServerClient.h"
#include "server/machines/QcBlockScreens.h"
#include "server/machines/QcMachineRules.h"

#include <QList>
#include <QString>

#include <optional>

class QcBlockScreens;
class QcServerSounds;
class QcServerState;

namespace QcQuickMove {
struct Situation;
} // namespace QcQuickMove

/*! \brief Inventories of the players: moving items between the inventory, the crafting grid, armour
    slots and an open machine or chest or the input slot of the open stonecutter (decision E-785),
    throwing and dropping items, armour worn and taken off.

    Crafting itself is QcServerCrafting's. */
class QcServerInventory
{
public:
    /*! The first slot numbers of the crafting grid, the open machine and the equipment in
        QcMsg::MoveInventoryItem. \qcshared */
    static constexpr int craftingGridSlot = QcMsg::MoveInventoryItem::craftingGridSlot;
    static constexpr int machineSlot = QcMsg::MoveInventoryItem::machineInputSlot;
    static constexpr int equipmentSlot = QcMsg::MoveInventoryItem::equipmentSlot;
    /*! Speed of items thrown by a player. */
    static constexpr double throwSpeed = 6.0;

    QcServerInventory(QcServerState &state, QcBlockScreens &screens, QcServerSounds &sounds);

    /*! Sends \a client its inventory, crafting grid and armour; with a stonecutter open also its
        slots. */
    void send(QcServerClient &client);

    /*! Carries out \a move of \a client between slots. */
    void moveItem(QcServerClient &client, QcMsg::MoveInventoryItem move);
    /*! Carries out the shift-click \a move of \a client: moves the whole stack to where it
        belongs (QcQuickMove). */
    void quickMove(QcServerClient &client, QcMsg::QuickMoveItem move);
    /*! Throws out what \a message of \a client asks for. */
    void dropItem(QcServerClient &client, QcMsg::DropItem message);
    /*! Drops everything the player \a client carries (death without keepInventory), the open
        stonecutter's input and the open enchanting table's slots included. */
    void dropAll(QcServerClient &client);
    /*! Gives the open stonecutter's input and the open enchanting table's item and lapis
        (decision E-864) back to the player \a client like the crafting grid's items (what does
        not fit is thrown; catalogue items that do not fit are gone); the screen stays open and
        nothing is sent. */
    void returnScreenInputs(QcServerClient &client);
    /*! Closes the screen of a backpack open in the hand of \a client (decision E-833), for the
        player too; no other screen. The item in the locked slot keeps its contents, nothing else is
        touched. */
    void closeHeldScreen(QcServerClient &client);
    /*! Adds \a stack to the inventory of \a client; what does not fit is thrown (sending is left
        to the caller). */
    void giveOrThrow(QcServerClient &client, const QcItemStack &stack);
    /*! Spawns \a stack as an item entity thrown from the eyes of \a client along the view
        direction. */
    void throwFromPlayer(const QcServerClient &client, const QcItemStack &stack);
    /*! Turns one item of the selected stack of \a client into \a item (filled bucket, firefly in
        a bottle); what does not fit into the inventory is thrown. */
    void exchangeHeld(QcServerClient &client, const QString &item);
    /*! Changes what the player \a client wears to \a equipment (sending is left to the caller);
        others that see them get it with the next sync. */
    void setEquipment(QcServerClient &client, const QcEquipment &equipment);
    /*! Right click of \a client with armour: puts the held piece on, the one worn there goes
        into the hand. */
    void equipHeld(QcServerClient &client);
    /*! Takes over the \a equipment of \a client worn down by a hit (QcArmour::wear; \a broke: a
        piece broke) and tells the player and those who see them. */
    void equipmentWorn(QcServerClient &client, const QcEquipment &equipment, bool broke);
    /*! Wears the held tool of \a client by one use (a hoe tilling, flint and steel lighting
        fire), except in creative mode; a tool used up breaks. Tells the player. */
    void wearHeld(QcServerClient &client);

private:
    // Inventory, crafting grid and the open machine or chest (or the input slot of the open
    // stonecutter) as one slot list; `blockSlots` of the block's slots from machineSlot on are usable.
    struct OpenSlots
    {
        QcBlockEntities::Machine *machine = nullptr;
        std::optional<QcBlockScreens::OpenContainer> container;
        QcServerClient::Stonecutter *stonecutter = nullptr;
        QcServerClient::Enchanting *enchanting = nullptr;
        QcServerClient::Anvil *anvil = nullptr;
        QcServerClient::Smithing *smithing = nullptr;
        QcServerClient::Beacon *beacon = nullptr;
        QcServerClient::Grindstone *grindstone = nullptr;
        int blockSlots = 0;
        QcSlotList combined;

        // Writes the block slots of the list back into the open stonecutter, enchanting table, anvil,
        // smithing table, beacon or grindstone.
        void storeWorkstationSlots() const;
    };

    OpenSlots openSlots(QcServerClient &client);
    // Writes the slot list back and sends it; when the armour slots or the machine refuse, nothing
    // changes and the client gets its unchanged slots again.
    void applyOpenSlots(QcServerClient &client, const OpenSlots &open);
    // Whether the armour slots of the slot list hold only armour made for them.
    bool armourFits(const QcServerClient &client, const QList<QcItemStack> &combined) const;
    // Whether the piece in `slot` carries the curse of binding and may not come off (decision E-1242).
    bool isBound(const QcServerClient &client, QcEquipmentSlot slot) const;
    // The armour slot a shift-clicked stack goes to, or -1.
    int freeArmourSlotFor(const QcServerClient &client, const QcItemStack &stack) const;
    // Where the shift-clicked stack in `slot` of `client`'s open slots may go (QcQuickMove).
    QcQuickMove::Situation quickMoveSituation(const QcServerClient &client, const OpenSlots &open, int slot) const;
    // `base` with what the open workstation (stonecutter, enchanting table, anvil, smithing
    // table, grindstone) takes of `stack`.
    QcQuickMove::Situation withWorkstation(const QcQuickMove::Situation &base, const OpenSlots &open, const QcItemStack &stack) const;
    // `base` with what the open `machine` (a furnace or a brewing stand) takes of `item`.
    QcQuickMove::Situation withMachine(const QcQuickMove::Situation &base, const QcBlockEntities::Machine &machine, QcItemId item) const;

    // Whether the open container takes its new slots: a backpack nothing with contents, a held one
    // its slots as the data of its item (decisions E-832, E-833).
    bool containerAccepts(const OpenSlots &open) const;
    // The enchanting table takes one item in its item slot and only lapis lazuli in its lapis slot,
    // the beacon one payment item in its payment slot (decision E-1142).
    bool workstationAccepts(const OpenSlots &open) const;
    // Whether the moved machine slots hold only fuel in the fuel slot and nothing new in the output.
    bool machineAccepts(const QcBlockEntities::Machine &machine, const QList<QcItemStack> &combined) const;
    // Tells the adventure guide of every potion `client` took out of the bottle slots of `machine`,
    // a brewing stand whose slots were `before` (decision E-1107).
    void noteBrewedTaken(QcServerClient &client, const QcBlockEntities::Machine &machine, const QList<QcItemStack> &before);
    // What makes `machine` a brewing stand; null for other machines.
    const QcBrewerDefinition *brewerOf(const QcBlockEntities::Machine &machine) const;

    QcServerState &m_state;
    QcBlockScreens &m_screens;
    QcServerSounds &m_sounds;
};
