// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/mobs/QcMobTraitsContent.h"

#include "common/content/registry/QcContentRegistry.h"

using namespace Qt::StringLiterals;

namespace {

// Whether a creature may carry the block as a single state: no block entity whose contents or timers
// would be lost (storage, machines, saplings, circuit parts) and no block of two cells (doors, beds).
bool carriable(const QcBlockDefinition &block)
{
    return block.containerSlots == 0 && !block.machine.isMachine() && !block.sapling.isSapling() && block.signal.kind == QcSignalKind::None
           && !block.door && !block.bed;
}

} // namespace

namespace QcMobTraitsContent {

Part<QcTameDefinition> resolveTame(const QcContentRegistry &content, const QcMobDefinition &mob)
{
    Part<QcTameDefinition> result{mob.tameable, {}};
    if (!result.value) {
        return result;
    }

    QcTameDefinition &tame = *result.value;
    tame.becomesType.reset();
    if (!tame.becomes.isEmpty()) {
        const std::optional<QcCreatureKindId> type = content.mobKind(tame.becomes);
        const bool tameKind = type && content.mobs()[*type].tameable;
        if (!tameKind) {
            result.warnings.append(u"mob '%1': '%2' is no tameable creature; a tamed one stays a '%1'"_s.arg(mob.name, tame.becomes));
        }
        tame.becomesType = tameKind ? type : std::nullopt;
    }
    for (const QStringList *names : {&tame.items, &tame.healItems, &tame.collarDyes}) {
        for (const QString &name : *names) {
            if (!content.itemId(name)) {
                result.warnings.append(u"mob '%1': unknown item '%2' for taming"_s.arg(mob.name, name));
            }
        }
    }
    return result;
}

QStringList checkStructurePets(const QcContentRegistry &content)
{
    QStringList warnings;
    for (const QcStructureDefinition &structure : content.worldgen().structures()) {
        for (const QcStructureDefinition::Mob &mob : structure.mobs) {
            const std::optional<QcCreatureKindId> type = mob.owner.isEmpty() ? std::nullopt : content.mobKind(mob.mob);
            if (!mob.owner.isEmpty() && (!type || !content.mobs()[*type].tameable)) {
                warnings.append(u"structure '%1': creature '%2' is not tameable; it has no owner"_s.arg(structure.name, mob.mob));
            }
        }
    }
    return warnings;
}

} // namespace QcMobTraitsContent

namespace {

// A creature whose crumbling names an unknown liquid or block does not crumble (decision E-593).
[[nodiscard]] QcMobTraitsContent::Part<QcCrumbleDefinition> resolveCrumbles(const QcContentRegistry &content, const QcMobDefinition &mob)
{
    QcMobTraitsContent::Part<QcCrumbleDefinition> result{mob.crumbles, {}};
    if (!result.value) {
        return result;
    }
    const std::optional<QcBlockId> liquid = content.blockId(result.value->liquid);
    if (!liquid || !content.block(*liquid).liquid || !content.blockId(result.value->body) || !content.blockId(result.value->head)) {
        result.warnings.append(u"mob '%1': crumbles at an unknown liquid or into an unknown block; it does not crumble"_s.arg(mob.name));
        result.value.reset();
    }
    return result;
}

// A potion whose item is unknown or not drunk is left out; a creature without potions does not
// drink (decisions E-623, E-1105).
[[nodiscard]] QcMobTraitsContent::Part<QcMobDrinkDefinition> resolveDrinks(const QcContentRegistry &content, const QcMobDefinition &mob)
{
    QcMobTraitsContent::Part<QcMobDrinkDefinition> result{mob.drinks, {}};
    if (!result.value) {
        return result;
    }
    QList<QcMobDrinkDefinition::Potion> known;
    for (QcMobDrinkDefinition::Potion potion : std::as_const(result.value->potions)) {
        const std::optional<QcItemId> item = content.itemId(potion.item);
        if (!item || !content.item(*item).drink) {
            result.warnings.append(u"mob '%1': no item '%2' to drink; it does not drink it"_s.arg(mob.name, potion.item));
            continue;
        }
        potion.itemId = *item;
        known.append(potion);
    }
    result.value->potions = known;
    if (known.isEmpty()) {
        result.value.reset();
    }
    return result;
}

[[nodiscard]] QcMobTraitsContent::Part<QcCarryDefinition> resolveCarries(const QcContentRegistry &content, const QcMobDefinition &mob)
{
    QcMobTraitsContent::Part<QcCarryDefinition> result{mob.carries, {}};
    if (!result.value) {
        return result;
    }

    QcCarryDefinition &carry = *result.value;
    carry.blockIds.clear();
    for (const QString &name : std::as_const(carry.blocks)) {
        const std::optional<QcBlockId> block = content.blockId(name);
        if (!block || !content.block(*block).hasItem || !content.itemId(name)) {
            result.warnings.append(u"mob '%1': no block '%2' with an item to carry"_s.arg(mob.name, name));
            continue;
        }
        if (!carriable(content.block(*block))) {
            result.warnings.append(u"mob '%1': block '%2' has a block entity or more than one cell and is not carried"_s.arg(mob.name, name));
            continue;
        }
        carry.blockIds.append(*block);
    }
    if (carry.blockIds.isEmpty()) {
        result.warnings.append(u"mob '%1': no block to carry; it carries none"_s.arg(mob.name));
        result.value.reset();
    }
    return result;
}

// A parent whose child is no creature, or one with a family of its own, has no family (decision
// E-839): children of children would multiply without end.
[[nodiscard]] QcMobTraitsContent::Part<QcFamilyDefinition> resolveFamily(const QcContentRegistry &content, const QcMobDefinition &mob)
{
    QcMobTraitsContent::Part<QcFamilyDefinition> result{mob.family, {}};
    if (!result.value) {
        return result;
    }
    const std::optional<QcCreatureKindId> child = content.mobKind(result.value->child);
    if (!child || content.mobs()[*child].family || content.mobs()[*child].flying || content.mobs()[*child].aquatic) {
        result.warnings.append(u"mob '%1': no creature on land '%2' without a family of its own to split into; it does not split"_s.arg(mob.name, result.value->child));
        result.value.reset();
        return result;
    }
    result.value->childType = *child;
    for (const QcItemDrop &drop : std::as_const(result.value->popDrops)) {
        if (!content.itemId(drop.item)) {
            result.warnings.append(u"mob '%1': unknown item '%2' among the drops of popped children"_s.arg(mob.name, drop.item));
        }
    }
    return result;
}

// Warnings for the names in `names` that `known` does not find: `what` says where they stand.
QStringList unknownNames(const QcMobDefinition &mob, const QStringList &names, const QString &what, const auto &known)
{
    QStringList warnings;
    for (const QString &name : names) {
        if (!known(name)) {
            warnings.append(u"mob '%1': %2 names nothing known as '%3'"_s.arg(mob.name, what, name));
        }
    }
    return warnings;
}

// Bartering and fear of blocks work on names at run time (decisions E-1081, E-1082): a typo would
// quietly do nothing, so it is told here.
QStringList checkGoldFolk(const QcContentRegistry &content, const QcMobDefinition &mob)
{
    const auto isItem = [&content](const QString &name) { return content.itemId(name).has_value(); };
    const auto isBlock = [&content](const QString &name) { return content.blockId(name).has_value(); };
    QStringList warnings;
    if (mob.barter) {
        const QcBarterDefinition &barter = *mob.barter;
        warnings.append(unknownNames(mob, barter.sparedBy, u"'sparedBy'"_s, isItem));
        warnings.append(unknownNames(mob, barter.loves, u"'loves'"_s, isItem));
        warnings.append(unknownNames(mob, barter.guards, u"'guards'"_s, isBlock));
        if (!barter.currency.isEmpty() && !isItem(barter.currency)) {
            warnings.append(u"mob '%1': no item '%2' as its 'currency'; it does not barter"_s.arg(mob.name, barter.currency));
        }
        if (!barter.table.isEmpty() && !content.lootTables().find(barter.table)) {
            warnings.append(u"mob '%1': no loot table '%2' to barter from; a barter gives nothing"_s.arg(mob.name, barter.table));
        }
    }
    if (mob.repellents) {
        warnings.append(unknownNames(mob, mob.repellents->blocks, u"'repelledBy'"_s, isBlock));
    }
    return warnings;
}

} // namespace

namespace QcMobTraitsContent {

// The kinds of the creatures it hunts (decision E-1213); a name without a creature is left out.
[[nodiscard]] static Part<QList<QcCreatureKindId>> resolveHunts(const QcContentRegistry &content, const QcMobDefinition &mob)
{
    Part<QList<QcCreatureKindId>> result{QList<QcCreatureKindId>{}, {}};
    for (const QString &prey : std::as_const(mob.hunts)) {
        if (const std::optional<QcCreatureKindId> kind = content.mobKind(prey)) {
            result.value->append(*kind);
        } else {
            result.warnings.append(u"creature '%1': unknown creature '%2' in 'hunts', left out"_s.arg(mob.name, prey));
        }
    }
    return result;
}

// The variant part of resolve(): the variant of `mob` with the kind it comes from, or none with
// a warning when `content` has no such kind (decision E-1507).
[[nodiscard]] static Part<QcMobVariant> resolveVariant(const QcContentRegistry &content, const QcMobDefinition &mob)
{
    Part<QcMobVariant> part{mob.variant, {}};
    if (mob.variant.of.isEmpty()) {
        return part;
    }
    part.value->ofKind = content.mobKind(mob.variant.of);
    if (!part.value->ofKind) {
        part.warnings.append(u"creature '%1': unknown creature '%2' in 'variantOf', left out"_s.arg(mob.name, mob.variant.of));
        part.value = QcMobVariant{};
    }
    return part;
}

Resolved resolve(const QcContentRegistry &content, const QcMobDefinition &mob)
{
    Part<QcTameDefinition> tame = resolveTame(content, mob);
    Part<QcCrumbleDefinition> crumbles = resolveCrumbles(content, mob);
    Part<QcMobDrinkDefinition> drinks = resolveDrinks(content, mob);
    Part<QcCarryDefinition> carries = resolveCarries(content, mob);
    Part<QcFamilyDefinition> family = resolveFamily(content, mob);
    const Part<QList<QcCreatureKindId>> hunts = resolveHunts(content, mob);
    const Part<QcMobVariant> variant = resolveVariant(content, mob);
    return {std::move(tame.value),
            std::move(crumbles.value),
            std::move(drinks.value),
            std::move(carries.value),
            std::move(family.value),
            hunts.value.value_or(QList<QcCreatureKindId>{}),
            variant.value.value_or(QcMobVariant{}),
            tame.warnings + crumbles.warnings + drinks.warnings + carries.warnings + family.warnings + hunts.warnings + variant.warnings
                + checkGoldFolk(content, mob)};
}

} // namespace QcMobTraitsContent
