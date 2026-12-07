// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/enchanting/QcGrindstone.h"

#include "common/content/registry/QcContentRegistry.h"

#include <algorithm>

namespace QcGrindstone {

namespace {

// Whether `enchantment` is a curse of `content`; unknown enchantments are none.
bool isCurse(const QcContentRegistry &content, const QcEnchantment &enchantment)
{
    const QcEnchantmentDefinition *definition = content.enchantment(enchantment.name);
    return definition && definition->curse;
}

// Whether `stack` alone goes through the grindstone: one item or book with any enchantment (an
// enchanted book that stores none gives nothing, as in the reference's 1.21).
bool grindsAlone(const QcItemStack &stack)
{
    return stack.count == 1 && !stack.enchantments().isEmpty();
}

// `first` with the curses of `second` it does not carry yet, as the reference merges them.
QcItemStack withCursesOf(const QcContentRegistry &content, const QcItemStack &first, const QcItemStack &second)
{
    QList<QcEnchantment> enchantments = first.enchantments();
    for (const QcEnchantment &enchantment : second.enchantments()) {
        const bool carried = std::ranges::any_of(enchantments, [&enchantment](const QcEnchantment &own) { return own.name == enchantment.name; });
        if (isCurse(content, enchantment) && !carried) {
            enchantments.append(enchantment);
        }
    }
    return first.withEnchantments(std::move(enchantments));
}

// What two stacks of the same item make before the enchantments go: a repair of items that wear,
// two of a kind of the others.
QcItemStack combined(const QcContentRegistry &content, const QcItemStack &first, const QcItemStack &second)
{
    if (first.item != second.item || first.count != 1 || second.count != 1) {
        return {};
    }
    const QcItemDefinition &item = content.item(first.item);
    QcItemStack merged = withCursesOf(content, first, second);
    if (item.durability <= 0) {
        // Without durability only exact twins of an item that stacks go together, and both come
        // out (the reference's 1.21 refuses an item whose stack size is below 2).
        return first == second && first.stackLimit(item.maxStack) >= 2 ? merged.withCount(2) : QcItemStack();
    }

    const int left = (item.durability - first.damage) + (item.durability - second.damage) + item.durability * repairBonusPercent / 100;
    merged.damage = std::max(item.durability - left, 0);
    return merged;
}

} // namespace

QcItemStack withoutEnchantments(const QcContentRegistry &content, const QcItemStack &stack)
{
    QList<QcEnchantment> curses = stack.enchantments();
    curses.removeIf([&content](const QcEnchantment &enchantment) { return !isCurse(content, enchantment); });
    const auto uses = static_cast<int>(curses.size());
    const bool emptyBook = curses.isEmpty() && content.isValidItem(stack.item) && content.item(stack.item).storesEnchantments;
    QcItemStack result = stack.withEnchantments(std::move(curses)).withPriorWork(uses);
    if (!emptyBook) {
        return result;
    }

    // An enchanted book left without enchantments becomes the book it was made from.
    const QString &name = content.item(stack.item).name;
    const auto plain = std::ranges::find_if(content.items(), [&name](const QcItemDefinition &item) { return item.enchantsInto == name; });
    if (plain != content.items().end()) {
        result.item = content.itemId(plain->name).value_or(result.item);
    }
    return result;
}

QcItemStack output(const QcContentRegistry &content, const Inputs &inputs)
{
    const QcItemStack &top = inputs[static_cast<std::size_t>(Slot::Top)];
    const QcItemStack &bottom = inputs[static_cast<std::size_t>(Slot::Bottom)];
    const bool valid = (top.isEmpty() || content.isValidItem(top.item)) && (bottom.isEmpty() || content.isValidItem(bottom.item));
    if (!valid || (top.isEmpty() && bottom.isEmpty())) {
        return {};
    }

    if (!top.isEmpty() && !bottom.isEmpty()) {
        const QcItemStack made = combined(content, top, bottom);
        return made.isEmpty() ? made : withoutEnchantments(content, made);
    }

    // A single stack that would come out as it went in (only curses, prior work already as
    // theirs) makes nothing: no idle grinding.
    const QcItemStack &single = top.isEmpty() ? bottom : top;
    if (!grindsAlone(single)) {
        return {};
    }
    const QcItemStack made = withoutEnchantments(content, single);
    return made == single ? QcItemStack() : made;
}

int experienceOf(const QcContentRegistry &content, const Inputs &inputs)
{
    if (output(content, inputs).isEmpty()) {
        return 0;
    }
    int experience = 0;
    for (const QcItemStack &stack : inputs) {
        for (const QcEnchantment &enchantment : stack.enchantments()) {
            const QcEnchantmentDefinition *definition = content.enchantment(enchantment.name);
            if (definition && !definition->curse) {
                experience += definition->lowestPower(enchantment.level);
            }
        }
    }
    return experience;
}

int experienceDrop(int experience, double roll)
{
    if (experience <= 0) {
        return 0;
    }
    const int half = (experience + 1) / 2;
    const double share = std::clamp(roll, 0.0, 1.0);
    return half + std::min(static_cast<int>(share * half), half - 1);
}

bool accepts(const QcContentRegistry &content, const QcItemStack &stack)
{
    if (stack.isEmpty() || !content.isValidItem(stack.item)) {
        return false;
    }
    const QcItemDefinition &item = content.item(stack.item);
    return item.durability > 0 || item.storesEnchantments || !stack.enchantments().isEmpty();
}

} // namespace QcGrindstone
