// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/inventory/QcItemStack.h"

class QcServerState;

/*! \brief One use of an item that wears (decision E-864): a tool mining, a weapon hitting, a bow
    shooting.

    Unbreaking lets a use leave the durability with the chance of QcEnchanting::keepsDurability,
    drawn from the server's random generator. */
namespace QcToolWear {

/*! Returns \a tool after one use: one more damage, empty when that breaks it; unchanged for
    items without durability or when unbreaking keeps it (dice from \a state). */
[[nodiscard]] QcItemStack worn(QcServerState &state, const QcItemStack &tool);
/*! Returns whether unbreaking keeps \a stack from wearing by one use with the tools' chance
    (also wings gliding, decision E-1341; dice from \a state). */
[[nodiscard]] bool toolKeeps(QcServerState &state, const QcItemStack &stack);
/*! Returns whether unbreaking keeps a worn armour piece \a stack from wearing by a hit (dice
    from \a state). */
[[nodiscard]] bool armourKeeps(QcServerState &state, const QcItemStack &stack);
/*! Returns the worn armour piece \a piece after \a uses that wear it apart from hits (thorns,
    soul speed; decision E-1472): one more damage each unless armourKeeps, empty when that breaks
    it (dice from \a state); unchanged for items without durability. */
[[nodiscard]] QcItemStack wornArmour(QcServerState &state, const QcItemStack &piece, int uses);

} // namespace QcToolWear
