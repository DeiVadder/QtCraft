// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/enchanting/QcArmourEnchanting.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/inventory/QcEquipment.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace QcArmourEnchanting {

namespace {

// The enchantment that adds protection points against `cause` besides protection, and its
// points per level (the role model's enchantment protection factors).
struct CauseProtection
{
    std::optional<QcEnchantmentEffect> effect;
    int perLevel = 0;
};

CauseProtection protectionOf(Cause cause)
{
    switch (cause) {
    case Cause::Fall:
        return {QcEnchantmentEffect::FeatherFalling, 3};
    case Cause::Fire:
        return {QcEnchantmentEffect::FireProtection, 2};
    case Cause::Blast:
        return {QcEnchantmentEffect::BlastProtection, 2};
    case Cause::Projectile:
        return {QcEnchantmentEffect::ProjectileProtection, 2};
    case Cause::General:
        break;
    }
    return {};
}

quint8 levelByte(int level)
{
    return static_cast<quint8>(std::clamp(level, 0, 255));
}

} // namespace

int levelsWorn(const QcContentRegistry &content, const QcEquipment &equipment, QcEnchantmentEffect effect)
{
    int levels = 0;
    for (const QcItemStack &stack : equipment.stacks) {
        levels += QcEnchanting::levelOf(content, stack, effect);
    }
    return levels;
}

int protectionPoints(const QcContentRegistry &content, const QcEquipment &equipment, Cause cause)
{
    int points = levelsWorn(content, equipment, QcEnchantmentEffect::Protection);
    const CauseProtection special = protectionOf(cause);
    if (special.effect) {
        points += special.perLevel * levelsWorn(content, equipment, *special.effect);
    }
    return std::min(points, QcEnchanting::maxProtectionPoints);
}

int burnTicks(const QcContentRegistry &content, const QcEquipment &equipment, int ticks)
{
    const int levels = levelsWorn(content, equipment, QcEnchantmentEffect::FireProtection);
    if (levels <= 0 || ticks <= 0) {
        return ticks;
    }
    const double share = std::max(0.0, 1.0 - burnShorterPerLevel * levels);
    return static_cast<int>(std::floor(ticks * share));
}

double blastPushShare(const QcContentRegistry &content, const QcEquipment &equipment)
{
    return std::max(0.0, 1.0 - blastPushPerLevel * levelsWorn(content, equipment, QcEnchantmentEffect::BlastProtection));
}

bool thornsAnswer(int level, double roll)
{
    return level > 0 && roll < thornsChancePerLevel * level;
}

double thornsDamage(double roll)
{
    return 1.0 + std::floor(std::clamp(roll, 0.0, 0.999) * 4.0);
}

bool keepsAir(int level, double roll)
{
    return level > 0 && roll < static_cast<double>(level) / static_cast<double>(level + 1);
}

double miningFactor(const QcContentRegistry &content, const QcEquipment &equipment, bool submerged)
{
    if (!submerged || QcEnchanting::levelOf(content, equipment.at(QcEquipmentSlot::Head), QcEnchantmentEffect::AquaAffinity) > 0) {
        return 1.0;
    }
    return underwaterMiningShare;
}

QcWornEnchantments movement(const QcContentRegistry &content, const QcEquipment &equipment)
{
    const QcItemStack &feet = equipment.at(QcEquipmentSlot::Feet);
    return {.depthStrider = levelByte(QcEnchanting::levelOf(content, feet, QcEnchantmentEffect::DepthStrider)),
            .soulSpeed = levelByte(QcEnchanting::levelOf(content, feet, QcEnchantmentEffect::SoulSpeed)),
            .swiftSneak = levelByte(QcEnchanting::levelOf(content, equipment.at(QcEquipmentSlot::Legs), QcEnchantmentEffect::SwiftSneak)),
            .treadsPowderSnow = !feet.isEmpty() && content.isValidItem(feet.item)
                                && content.item(feet.item).tags.contains(QLatin1StringView(QcWornEnchantments::treadTag))};
}

} // namespace QcArmourEnchanting
