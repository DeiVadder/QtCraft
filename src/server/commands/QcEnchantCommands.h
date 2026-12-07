// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/items/QcEnchantmentDefinition.h"
#include "common/inventory/QcItemStack.h"
#include "server/commands/QcCommandRegistry.h"

#include <optional>

class QcServerState;

/*! \brief /enchant (decision E-1241), for operators: puts an enchantment of the content on the
    stack in the player's hand, as in the reference, at level 1 or the level given. A level above
    the highest, an enchantment that does not apply, one already on the stack and one that
    conflicts with one on the stack are refused; an enchanted book takes any other. Replies name
    the enchantment in the player's language. */
class QcEnchantCommands
{
public:
    /*! Creates the commands for the server whose \a state they read and change. */
    explicit QcEnchantCommands(QcServerState &state);

    /*! Adds the commands of this group (see the class) to \a registry. */
    void addTo(QcCommandRegistry &registry);

private:
    void enchant(const QcCommandContext &context) const;
    // `held` with `definition` at `level` added; none when it may not go on the stack.
    [[nodiscard]] std::optional<QcItemStack> enchantedWith(const QcItemStack &held, const QcEnchantmentDefinition &definition, int level) const;

    QcServerState &m_state;
};
