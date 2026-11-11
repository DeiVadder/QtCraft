// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/recipes/QcLootTables.h"

#include "common/core/QcWeightedChoice.h"

#include <QRandomGenerator>

#include <algorithm>

void QcLootTables::add(QcLootTableDefinition table)
{
    const auto existing = m_index.constFind(table.name);
    if (existing != m_index.constEnd()) {
        m_tables[*existing] = std::move(table);
    } else {
        m_index.insert(table.name, m_tables.size());
        m_tables.append(std::move(table));
    }
}

const QcLootTableDefinition *QcLootTables::find(const QString &name) const
{
    const auto it = m_index.constFind(name);
    return it == m_index.constEnd() ? nullptr : &m_tables[*it];
}

QList<QcItemStack> QcLootTables::draw(const QcLootTableDefinition &table, quint64 seed, const ItemLookup &items, const Enchanter &enchanter)
{
    QRandomGenerator random(static_cast<quint32>(seed ^ (seed >> 32)));
    QList<QcItemStack> stacks;
    for (const QcLootTableDefinition::Pool &pool : table.pools) {
        // Weights add up as 64-bit numbers, as the draw of QRandomGenerator::bounded is one.
        const auto weightOf = [](const QcLootTableDefinition::Entry &entry) { return qint64{entry.weight}; };
        const qint64 total = qcWeightTotal(pool.entries, weightOf);
        const int rolls = pool.minRolls + static_cast<int>(random.bounded(static_cast<quint32>(pool.maxRolls - pool.minRolls + 1)));
        for (int roll = 0; roll < rolls && total > 0; ++roll) {
            const auto chosen = qcWeightedFind(pool.entries, static_cast<qint64>(random.bounded(static_cast<quint64>(total))), weightOf);
            const int count = chosen->minCount + static_cast<int>(random.bounded(static_cast<quint32>(chosen->maxCount - chosen->minCount + 1)));
            const std::optional<ItemInfo> item = chosen->item.isEmpty() ? std::nullopt : items(chosen->item);
            // Only an entry that enchants draws the enchantment's seed, so other tables draw as before.
            const quint32 enchantSeed = chosen->enchant ? random.generate() : 0;
            for (int left = count; item && left > 0;) {
                const int size = std::min(left, std::max(1, item->maxStack));
                const QcItemStack stack{item->id, size, 0};
                stacks.append(chosen->enchant && enchanter ? enchanter(stack, *chosen->enchant, enchantSeed) : stack);
                left -= size;
            }
        }
    }
    return stacks;
}

QList<QcItemStack> QcLootTables::scatter(const QList<QcItemStack> &stacks, int slotCount, quint64 seed)
{
    QList<QcItemStack> chest(std::max<qsizetype>(0, slotCount));
    QList<int> free;
    free.reserve(chest.size());
    for (int slot = 0; slot < static_cast<int>(chest.size()); ++slot) {
        free.append(slot);
    }
    QRandomGenerator random(static_cast<quint32>((seed >> 32) ^ seed ^ 0x9e3779b9u));
    for (const QcItemStack &stack : stacks) {
        if (free.isEmpty()) {
            break;
        }
        const qsizetype at = static_cast<qsizetype>(random.bounded(static_cast<quint32>(free.size())));
        chest[free[at]] = stack;
        free.removeAt(at);
    }
    return chest;
}

QList<QcItemDrop> QcLootTables::shownDrops(const QList<QcItemDrop> &drops) const
{
    QList<QcItemDrop> shown;
    for (const QcItemDrop &drop : drops) {
        if (drop.table.isEmpty()) {
            shown.append(drop);
            continue;
        }
        const QList<QcItemDrop> entries = tableDrops(drop);
        for (const QcItemDrop &entry : entries) {
            const bool listed = std::ranges::any_of(shown, [&entry](const QcItemDrop &known) { return known.item == entry.item; });
            if (!listed) {
                shown.append(entry);
            }
        }
    }
    return shown;
}

QList<QcItemDrop> QcLootTables::tableDrops(const QcItemDrop &drop) const
{
    QList<QcItemDrop> drops;
    const QcLootTableDefinition *table = find(drop.table);
    if (!table) {
        return drops;
    }
    for (const QcLootTableDefinition::Pool &pool : table->pools) {
        for (const QcLootTableDefinition::Entry &entry : pool.entries) {
            if (!entry.item.isEmpty()) {
                drops.append({.item = entry.item, .count = entry.minCount, .chance = drop.chance, .maxCount = entry.maxCount, .byPlayer = drop.byPlayer});
            }
        }
    }
    return drops;
}
