// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/gameplay/QcToolWear.h"

#include "common/enchanting/QcEnchanting.h"
#include "server/core/QcServerState.h"

namespace QcToolWear {

QcItemStack worn(QcServerState &state, const QcItemStack &tool)
{
    const QcContentRegistry &content = state.content();
    if (tool.isEmpty() || !content.isValidItem(tool.item) || content.item(tool.item).durability <= 0) {
        return tool;
    }
    if (toolKeeps(state, tool)) {
        return tool;
    }
    QcItemStack next = tool;
    if (++next.damage >= content.item(tool.item).durability) {
        return {};
    }
    return next;
}

bool toolKeeps(QcServerState &state, const QcItemStack &stack)
{
    const int unbreaking = QcEnchanting::levelOf(state.content(), stack, QcEnchantmentEffect::Unbreaking);
    return unbreaking > 0 && QcEnchanting::keepsDurability(unbreaking, state.random().generateDouble(), false);
}

bool armourKeeps(QcServerState &state, const QcItemStack &stack)
{
    const int unbreaking = QcEnchanting::levelOf(state.content(), stack, QcEnchantmentEffect::Unbreaking);
    return unbreaking > 0 && QcEnchanting::keepsDurability(unbreaking, state.random().generateDouble(), true);
}

QcItemStack wornArmour(QcServerState &state, const QcItemStack &piece, int uses)
{
    const QcContentRegistry &content = state.content();
    if (piece.isEmpty() || !content.isValidItem(piece.item) || content.item(piece.item).durability <= 0) {
        return piece;
    }
    QcItemStack next = piece;
    for (int use = 0; use < uses; ++use) {
        if (armourKeeps(state, next)) {
            continue;
        }
        if (++next.damage >= content.item(piece.item).durability) {
            return {};
        }
    }
    return next;
}

} // namespace QcToolWear
