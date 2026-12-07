// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/enchanting/QcLootEnchanting.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/enchanting/QcEnchantingTable.h"

#include <QRandomGenerator>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// Whether an entry's `enchant` can give `item` anything: one enchantment applies (random), or is
// one the table chooses for it (with levels, treasures only when the entry allows them).
bool acceptsAny(const QcContentRegistry &content, const QcItemDefinition &item, const QcLootTableDefinition::Enchant &enchant)
{
    return std::ranges::any_of(content.enchantments(), [&item, &enchant](const QcEnchantmentDefinition &definition) {
        if (enchant.isRandom()) {
            return QcLootEnchanting::randomCandidate(definition, item, enchant.options);
        }
        return (enchant.treasure || !definition.treasure) && QcEnchanting::isPrimaryItem(definition, item);
    });
}

// Whether `entry` enchants its item although no enchantment of its `enchant` can apply to it.
bool enchantsNothing(const QcContentRegistry &content, const QcLootTableDefinition::Entry &entry)
{
    const std::optional<QcItemId> id = entry.enchant ? content.itemId(entry.item) : std::nullopt;
    return id && !acceptsAny(content, content.item(QcEnchantingTable::enchantedItem(content, *id)), *entry.enchant);
}

// The warnings of `table`: one for each entry that enchants nothing.
QStringList tableProblems(const QcContentRegistry &content, const QcLootTableDefinition &table)
{
    QStringList warnings;
    for (const QcLootTableDefinition::Pool &pool : table.pools) {
        for (const QcLootTableDefinition::Entry &entry : pool.entries) {
            if (enchantsNothing(content, entry)) {
                warnings.append(u"loot table '%1': '%2' takes no enchantment; 'enchant' does nothing"_s.arg(table.name, entry.item));
            }
        }
    }
    return warnings;
}

} // namespace

namespace QcLootEnchanting {

QStringList problems(const QcContentRegistry &content)
{
    QStringList warnings;
    for (const QcLootTableDefinition &table : content.lootTables().all()) {
        warnings.append(tableProblems(content, table));
    }
    return warnings;
}

bool randomCandidate(const QcEnchantmentDefinition &enchantment, const QcItemDefinition &item, const QStringList &options)
{
    // Those left out of random loot come only from loot that names them (decision E-1470).
    const bool offered = options.isEmpty() ? enchantment.randomLoot : options.contains(enchantment.name);
    return offered && QcEnchanting::appliesTo(enchantment, item);
}

QList<QcEnchantment> randomEnchantment(const QcContentRegistry &content, const QcItemStack &stack, const QStringList &options, quint32 seed)
{
    if (stack.isEmpty() || !content.isValidItem(stack.item)) {
        return {};
    }
    const QcItemDefinition &item = content.item(QcEnchantingTable::enchantedItem(content, stack.item));
    QList<const QcEnchantmentDefinition *> candidates;
    for (const QcEnchantmentDefinition &definition : content.enchantments()) {
        if (randomCandidate(definition, item, options)) {
            candidates.append(&definition);
        }
    }
    if (candidates.isEmpty()) {
        return {};
    }
    QRandomGenerator random(seed);
    const QcEnchantmentDefinition *chosen = candidates[static_cast<qsizetype>(random.bounded(static_cast<quint32>(candidates.size())))];
    const int level = 1 + static_cast<int>(random.bounded(static_cast<quint32>(chosen->maxLevel)));
    return {{chosen->name, level}};
}

QcItemStack enchant(const QcContentRegistry &content, const QcItemStack &stack, const QcLootTableDefinition::Enchant &enchant, quint32 seed)
{
    if (stack.isEmpty() || !content.isValidItem(stack.item)) {
        return stack;
    }
    QList<QcEnchantment> enchantments;
    if (enchant.isRandom()) {
        enchantments = randomEnchantment(content, stack, enchant.options, seed);
    } else {
        QRandomGenerator random(seed);
        const int levels = enchant.minLevels + static_cast<int>(random.bounded(static_cast<quint32>(enchant.maxLevels - enchant.minLevels + 1)));
        enchantments = QcEnchantingTable::enchantmentsFor(content, stack, levels, random.generate(), enchant.treasure);
    }
    if (enchantments.isEmpty()) {
        return stack;
    }
    QcItemData data = stack.itemData();
    data.enchantments = enchantments;
    std::optional<QcItemStack> enchanted = stack.tryWithData(data);
    if (!enchanted) {
        return stack;
    }
    enchanted->item = QcEnchantingTable::enchantedItem(content, stack.item);
    return *enchanted;
}

} // namespace QcLootEnchanting
