// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/villages/QcTradeBooks.h"

#include "common/content/registry/QcContentRegistry.h"
#include "worldgen/terrain/QcNoise.h"

#include <algorithm>

namespace {

// Salts of the three draws of one book.
constexpr quint64 enchantmentSalt = 1;
constexpr quint64 levelSalt = 2;
constexpr quint64 priceSalt = 3;

} // namespace

QcTradeBooks::QcTradeBooks(const QcContentRegistry &content)
{
    for (const QcEnchantmentDefinition &definition : content.enchantments()) {
        if (definition.tradeable) {
            m_candidates.append(definition);
        }
    }
    std::ranges::sort(m_candidates, {}, &QcEnchantmentDefinition::name);
}

std::optional<QcTradeBooks::Book> QcTradeBooks::draw(quint64 seed) const
{
    if (candidates().isEmpty()) {
        return std::nullopt;
    }
    const auto count = static_cast<quint64>(candidates().size());
    const QcEnchantmentDefinition &chosen = candidates()[static_cast<qsizetype>(qcMixSeed(seed, enchantmentSalt) % count)];
    const int level = 1 + static_cast<int>(qcMixSeed(seed, levelSalt) % static_cast<quint64>(std::max(chosen.maxLevel, 1)));
    return Book{{chosen.name, level}, priceOf(level, chosen.treasure, qcMixSeed(seed, priceSalt))};
}

int QcTradeBooks::priceOf(int level, bool treasure, quint64 roll)
{
    const int spread = 5 + 10 * level;
    const int price = 2 + 3 * level + static_cast<int>(roll % static_cast<quint64>(spread));
    return std::min(treasure ? 2 * price : price, maxPrice);
}

int QcTradeBooks::demandOf(int price)
{
    return std::max(price / 5, 1);
}
