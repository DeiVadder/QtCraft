// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/inventory/QcQuickMove.h"

#include "common/inventory/QcInventory.h"
#include "common/protocol/QcMessages.h"

namespace QcQuickMove {

namespace {

constexpr int gridSlot = QcMsg::MoveInventoryItem::craftingGridSlot;
constexpr int blockSlot = QcMsg::MoveInventoryItem::machineInputSlot;

QList<int> range(int first, int count)
{
    QList<int> result;
    for (int slot = first; slot < first + count; ++slot) {
        result.append(slot);
    }
    return result;
}

// Hotbar first, then the storage rows, like picking items up.
QList<int> wholeInventory()
{
    return range(0, QcInventory::slotCount);
}

QList<int> intoOpenBlock(const Situation &situation)
{
    if (situation.containerSlots > 0) {
        return range(blockSlot, situation.containerSlots);
    }
    if (situation.workstationSlot >= 0) {
        return {situation.workstationSlot};
    }
    QList<int> result;
    if (situation.brewing) {
        // The fuel of a stand is an ingredient too: the fuel slot first, as in the reference.
        if (situation.fuel) {
            result.append(QcMsg::MoveInventoryItem::machineFuelSlot);
        }
        if (situation.smeltable) {
            result.append(QcMsg::MoveInventoryItem::machineInputSlot);
        }
        if (situation.bottle) {
            result.append(range(QcMsg::MoveInventoryItem::machineOutputSlot, 3));
        }
        return result;
    }
    // Into the machine: what it can smelt goes into the input, fuel onto the fuel slot.
    if (situation.smeltable) {
        result.append(QcMsg::MoveInventoryItem::machineInputSlot);
    }
    if (situation.fuel) {
        result.append(QcMsg::MoveInventoryItem::machineFuelSlot);
    }
    return result;
}

} // namespace

QList<int> targets(int from, const Situation &situation)
{
    if (from >= gridSlot) {
        // From the crafting grid, the open block or an armour slot into the inventory.
        return situation.hotbarOnly ? range(0, QcInventory::hotbarSize) : wholeInventory();
    }
    if (from < 0 || from >= QcInventory::slotCount) {
        return {};
    }
    if (situation.containerSlots > 0 || situation.machineOpen) {
        return intoOpenBlock(situation);
    }
    if (situation.freeArmourSlot >= 0) {
        return {situation.freeArmourSlot};
    }
    // Between the hotbar and the storage rows.
    return from < QcInventory::hotbarSize ? range(QcInventory::hotbarSize, QcInventory::slotCount - QcInventory::hotbarSize)
                                          : range(0, QcInventory::hotbarSize);
}

} // namespace QcQuickMove
