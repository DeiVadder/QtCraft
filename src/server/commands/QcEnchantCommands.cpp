// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/commands/QcEnchantCommands.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/protocol/QcChatText.h"
#include "server/commands/QcCommandArguments.h"
#include "server/core/QcServerClient.h"
#include "server/core/QcServerState.h"

#include <algorithm>
#include <limits>

using namespace Qt::StringLiterals;

namespace {

constexpr const char *usage = QT_TRANSLATE_NOOP("QcServerMessages", "Usage: /enchant <enchantment> [level]");
constexpr const char *cannotGoOn = QT_TRANSLATE_NOOP("QcServerMessages", "%1 cannot go on the item in your hand");

// The line `key` whose first argument is the enchantment's name, shown in the player's language;
// `more` follow as plain arguments.
QcMsg::ChatMessage named(const QcContentRegistry &content, const char *key, const QcEnchantmentDefinition &definition, const QStringList &more = {})
{
    const QStringList arguments = QStringList{content.translations().translate(definition.translationKey, u"en"_s)} + more;
    QStringList contentKeys(arguments.size());
    contentKeys[0] = definition.translationKey;
    return QcChatText::message(key, arguments, contentKeys);
}

} // namespace

QcEnchantCommands::QcEnchantCommands(QcServerState &state)
    : m_state(state)
{
}

void QcEnchantCommands::addTo(QcCommandRegistry &registry)
{
    registry.addBuiltIn({.name = u"enchant"_s, .category = QcCommandCategory::Items, .needsPlayer = true, .minArguments = 1,
                         .usage = usage,
                         .description = QT_TRANSLATE_NOOP("QcServerMessages", "Enchants the item in your hand."),
                         .run = [this](const QcCommandContext &context) { enchant(context); }});
}

void QcEnchantCommands::enchant(const QcCommandContext &context) const
{
    const QcContentRegistry &content = m_state.content();
    const QcEnchantmentDefinition *definition = content.enchantment(QcCommandArguments::qualified(context.args[0]));
    if (!definition) {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "Unknown enchantment: %1"), {context.args[0]});
        return;
    }
    const std::optional<int> level = QcCommandArguments::count(context.args, 1, 1, 1, std::numeric_limits<int>::max());
    if (!level || context.args.size() > 2) {
        context.reply(usage);
        return;
    }
    // As in the reference, a level above the highest has an answer of its own.
    if (*level > definition->maxLevel) {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "%1 is higher than the highest level of %2 that enchantment has"),
                      {QString::number(*level), QString::number(definition->maxLevel)});
        return;
    }

    QcServerClient &player = context.player();
    const int slot = player.inventory.selectedHotbarSlot();
    const std::optional<QcItemStack> enchanted = enchantedWith(player.inventory.slot(slot), *definition, *level);
    if (!enchanted) {
        context.source.send(named(content, cannotGoOn, *definition));
        return;
    }
    player.inventory.setSlot(slot, *enchanted);
    context.source.send(
        named(content, QT_TRANSLATE_NOOP("QcServerMessages", "Enchanted the item in your hand with %1 %2"), *definition, {QString::number(*level)}));
}

std::optional<QcItemStack> QcEnchantCommands::enchantedWith(const QcItemStack &held, const QcEnchantmentDefinition &definition, int level) const
{
    const QcContentRegistry &content = m_state.content();
    // As in the reference, an enchantment already on the stack conflicts with itself.
    const auto conflicts = [&content, &definition](const QcEnchantment &present) {
        const QcEnchantmentDefinition *other = content.enchantment(present.name);
        return other && QcEnchanting::conflict(definition, *other);
    };
    if (held.isEmpty() || !QcEnchanting::appliesTo(definition, content.item(held.item)) || std::ranges::any_of(held.enchantments(), conflicts)) {
        return std::nullopt;
    }

    QcItemData data = held.itemData();
    data.enchantments = held.enchantments();
    data.enchantments.append({definition.name, level});
    return held.tryWithData(data);
}
