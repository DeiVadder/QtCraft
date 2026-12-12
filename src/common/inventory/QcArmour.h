// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/inventory/QcEquipment.h"

#include <QList>

#include <optional>

class QcContentRegistry;

/*! \brief Armour rules (decisions E-234, E-1116), pure so that the server's damage handling is
    testable on its own: every effective armour point takes 4 % off a hit up to 20 points (80 %);
    as in the reference game a hard hit pierces armour, toughness holds against that, and at
    least a fifth of the points always counts. Each hit wears every worn piece with durability by
    a quarter of the damage (at least 1), and a piece breaks at its durability. */
namespace QcArmour {

/*! The share of a hit each armour point takes off. */
inline constexpr double reductionPerPoint = 0.04;
/*! Armour points beyond this count take nothing more off. */
inline constexpr int maxEffectivePoints = 20;
/*! Damage per point of wear. */
inline constexpr double damagePerWear = 4.0;

/*! Returns the armour of \a item in \a content; null for items that are no armour or unknown. */
const QcArmourDefinition *of(const QcContentRegistry &content, QcItemId item);
/*! Returns whether \a stack may be worn in \a slot: one armour item of \a content made for that
    slot. */
bool fits(const QcContentRegistry &content, const QcItemStack &stack, QcEquipmentSlot slot);
/*! Returns the item an empty \a slot shows as a pale placeholder: the first armour item for it
    in the order of \a content (mods included); nothing when the content has none. */
[[nodiscard]] std::optional<QcItemId> placeholder(const QcContentRegistry &content, QcEquipmentSlot slot);
/*! Returns the item the HUD shows for armour points: the chest piece of \a content with the most
    points (the first of equals in content order); nothing without chest armour. */
[[nodiscard]] std::optional<QcItemId> pointsIcon(const QcContentRegistry &content);
/*! Returns the sum of the armour points of the items worn in \a equipment, as \a content defines
    them. */
int points(const QcContentRegistry &content, const QcEquipment &equipment);
/*! Returns the sum of the toughness of the items worn in \a equipment, as \a content defines
    them. */
[[nodiscard]] double toughness(const QcContentRegistry &content, const QcEquipment &equipment);
/*! Returns the share of a push the items worn in \a equipment hold back, as \a content defines
    them: their knockback resistance added up, at most 1. */
[[nodiscard]] double knockbackResistance(const QcContentRegistry &content, const QcEquipment &equipment);
/*! Returns what is left of a hit of \a damage against \a points armour points of \a toughness,
    by the reference's formula: the points count less by the damage over 2 + toughness / 4, but
    never less than a fifth of them nor more than maxEffectivePoints. */
[[nodiscard]] double reducedDamage(double damage, int points, double toughness);
/*! Returns the durability lost by every worn piece in a hit of \a damage (before the
    reduction). */
int wearOf(double damage);

} // namespace QcArmour
