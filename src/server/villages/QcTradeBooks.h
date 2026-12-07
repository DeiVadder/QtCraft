// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/items/QcEnchantmentDefinition.h"
#include "common/inventory/QcItemStack.h"

#include <QList>

#include <optional>

class QcContentRegistry;

/*! \brief The enchanted books librarians sell (decisions E-1465, E-1466), like the reference's
    \c {EnchantBookForEmeralds}: one tradeable enchantment (QcEnchantmentDefinition::tradeable)
    chosen with equal chance, a level from 1 to its highest with equal chance, and a price of
    2 + 3 × level + rand(5 + 10 × level) emeralds, twice that for a treasure, at most maxPrice.

    The draw takes a seed (QcVillagerTrades: the villager's look and the offer's id) and mixes it
    with qcMixSeed, so it is the same on every Qt version; the candidates are sorted by name, so
    the order in which packs load does not change it. */
class QcTradeBooks
{
public:
    /*! \brief One book: the enchantment it stores and its price in emeralds. \qcfields */
    struct Book
    {
        QcEnchantment enchantment;
        int price = 0;

        bool operator==(const Book &) const = default;
    };

    /*! The highest price of a book (the reference caps it at a stack of emeralds). */
    static constexpr int maxPrice = 64;

    QcTradeBooks() = default;
    /*! Takes the tradeable enchantments of \a content. */
    explicit QcTradeBooks(const QcContentRegistry &content);

    /*! Returns whether there is no tradeable enchantment (then nothing is drawn). */
    bool isEmpty() const { return candidates().isEmpty(); }
    /*! Returns the tradeable enchantments, by name. */
    const QList<QcEnchantmentDefinition> &candidates() const { return m_candidates; }
    /*! Returns the book drawn with \a seed; none without a tradeable enchantment. */
    std::optional<Book> draw(quint64 seed) const;
    /*! Returns the price of a book with an enchantment of \a level, doubled for a \a treasure,
        with \a roll as the random part (taken modulo 5 + 10 × level). */
    static int priceOf(int level, bool treasure, quint64 roll);
    /*! Returns the price rise for demand of a book costing \a price: a fifth of it, at least 1
        (the reference's price multiplier 0.2 for books). */
    static int demandOf(int price);

private:
    QList<QcEnchantmentDefinition> m_candidates;
};
