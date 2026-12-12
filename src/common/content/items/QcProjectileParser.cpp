// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/items/QcProjectileParser.h"

#include "common/content/effects/QcEffectDefinition.h"
#include "common/content/effects/QcPotionParser.h"
#include "common/content/registry/QcJsonFieldReader.h"

#include <QJsonArray>

using namespace Qt::StringLiterals;

namespace {

// One entry of "onHit". A type no row of QcHitEffect::types names is kept as written; the
// content's finish leaves it out with a warning (QcContentRegistry::resolveProjectiles). A damage
// entry without an amount deals the kind's `damage`.
QcHitEffect parseEffect(const QJsonObject &json, const QString &packNamespace, double damage, QcJsonFieldReader &reader)
{
    QcJsonFieldReader nested{json, reader.context + u" onHit"_s, {}};
    QcHitEffect effect;
    effect.type = nested.string(u"type"_s);
    effect.fields = json;
    if (effect.type.isEmpty() && nested.ok()) {
        nested.fail(u"every entry needs a 'type'"_s);
    }
    if (const std::optional<QcHitEffect::Type> type = QcHitEffect::typeNamed(effect.type); type && *type->numberKey) {
        const double fallback = effect.is(QcHitEffect::damage) ? damage : type->fallback;
        effect.number = nested.number(QString::fromLatin1(type->numberKey), fallback, type->low, type->high);
    }
    effect.sound = nested.name(u"sound"_s, packNamespace);
    // What an "effect" or "spawn" entry names, with its level or counts (decision E-450).
    if (effect.is(QcHitEffect::effect) || effect.is(QcHitEffect::spawn)) {
        const bool spawns = effect.is(QcHitEffect::spawn);
        effect.subject = nested.name(spawns ? u"mob"_s : u"effect"_s, packNamespace);
        if (effect.subject.isEmpty() && nested.ok()) {
            nested.fail(spawns ? u"a spawn entry needs a 'mob'"_s : u"an effect entry needs an 'effect'"_s);
        }
        effect.level = nested.integer(u"level"_s, 1, 1, QcEffectDefinition::maxLevel);
        effect.count = nested.integer(u"count"_s, 1, 1, 16);
        effect.groupChance = nested.number(u"groupChance"_s, 0.0, 0.0, 1.0);
        effect.groupCount = nested.integer(u"groupCount"_s, 4, 1, 16);
    }
    reader.adopt(nested);
    return effect;
}

// The "onHit" list; without one the arrow's damage (the kind's `damage`) and knockback.
QList<QcHitEffect> parseOnHit(const QString &packNamespace, double damage, QcJsonFieldReader &reader)
{
    const QJsonValue value = reader.json.value(u"onHit"_s);
    if (value.isUndefined()) {
        QcHitEffect hurt;
        hurt.type = QString::fromLatin1(QcHitEffect::damage);
        hurt.number = damage;
        QcHitEffect push;
        push.type = QString::fromLatin1(QcHitEffect::knockback);
        push.number = 1.0;
        return {hurt, push};
    }

    const QJsonArray list = value.toArray();
    if (!value.isArray() || list.size() > 16) {
        reader.fail(u"'onHit' must be an array of at most 16 effects"_s);
        return {};
    }
    QList<QcHitEffect> effects;
    for (const auto &entry : list) {
        if (!entry.isObject()) {
            reader.fail(u"every 'onHit' entry must be an object"_s);
            return {};
        }
        effects.append(parseEffect(entry.toObject(), packNamespace, damage, reader));
    }
    return effects;
}

// "seek": {"structure", "reach", "rise", "keepChance", "sound", "breakSound"} (decision E-1200).
std::optional<QcSeekDefinition> parseSeek(const QString &packNamespace, QcJsonFieldReader &reader)
{
    std::optional<QcSeekDefinition> found;
    reader.nestedObject(u"seek"_s, [&](const QJsonObject &, QcJsonFieldReader &nested) {
        QcSeekDefinition seek;
        seek.structure = nested.string(u"structure"_s);
        if (seek.structure.isEmpty()) {
            nested.fail(u"'structure' is required"_s);
        }
        seek.reach = nested.number(u"reach"_s, seek.reach, 1.0, 64.0);
        seek.rise = nested.number(u"rise"_s, seek.rise, 0.0, 32.0);
        seek.keepChance = nested.number(u"keepChance"_s, seek.keepChance, 0.0, 1.0);
        seek.sound = nested.name(u"sound"_s, packNamespace);
        seek.breakSound = nested.name(u"breakSound"_s, packNamespace);
        found = seek;
    });
    return found;
}

// The effects of a cloud: "effects" like a potion's, or one "effect" at "level" for a moment.
QList<QcPotionEffect> parseLingerEffects(const QJsonObject &json, const QString &packNamespace, QcJsonFieldReader &reader)
{
    if (json.contains(u"effects"_s)) {
        return QcPotionParser::parseEffects(json, reader, packNamespace);
    }
    QcPotionEffect effect;
    effect.effect = reader.name(u"effect"_s, packNamespace);
    effect.level = static_cast<int>(reader.number(u"level"_s, effect.level, 1.0, 10.0));
    if (effect.effect.isEmpty()) {
        reader.fail(u"'effect' or 'effects' is required"_s);
    }
    return {effect};
}

// "linger": {"radius", "growth", "height", "waitSeconds", "seconds", "reapplySeconds", "effect",
// "level" or "effects", "strength", "radiusOnUse", "sparesShooter", "bottle"} (decisions E-1233,
// E-1401, E-1402).
std::optional<QcLingerDefinition> parseLinger(const QString &packNamespace, QcJsonFieldReader &reader)
{
    std::optional<QcLingerDefinition> found;
    reader.nestedObject(u"linger"_s, [&](const QJsonObject &json, QcJsonFieldReader &nested) {
        QcLingerDefinition linger;
        linger.radius = nested.number(u"radius"_s, linger.radius, 0.1, 32.0);
        linger.growth = nested.number(u"growth"_s, linger.growth, -8.0, 8.0);
        linger.height = nested.number(u"height"_s, linger.height, 0.1, 8.0);
        linger.waitSeconds = nested.number(u"waitSeconds"_s, linger.waitSeconds, 0.0, 60.0);
        linger.seconds = nested.number(u"seconds"_s, linger.seconds, 0.05, 3600.0);
        linger.reapplySeconds = nested.number(u"reapplySeconds"_s, linger.reapplySeconds, 0.05, 60.0);
        linger.effects = parseLingerEffects(json, packNamespace, nested);
        linger.strength = nested.number(u"strength"_s, linger.strength, 0.0, 1.0);
        linger.radiusOnUse = nested.number(u"radiusOnUse"_s, linger.radiusOnUse, -8.0, 0.0);
        linger.sparesShooter = nested.boolean(u"sparesShooter"_s, linger.sparesShooter);
        linger.bottle = nested.name(u"bottle"_s, packNamespace);
        found = linger;
    });
    return found;
}

} // namespace

namespace QcProjectileParser {

[[nodiscard]] QcResult<QcProjectileDefinition> parseProjectile(const QJsonObject &json, const QString &packNamespace)
{
    QcJsonFieldReader reader{json, u"projectile"_s, {}};
    QcProjectileDefinition projectile;
    projectile.name = reader.name(u"name"_s, packNamespace);
    if (projectile.name.isEmpty()) {
        return qcError(reader.ok() ? u"projectile: 'name' is required"_s : reader.error);
    }

    reader.context = u"projectile '%1'"_s.arg(projectile.name);
    projectile.item = reader.name(u"item"_s, packNamespace);
    if (projectile.item.isEmpty() && reader.ok()) {
        reader.fail(u"'item' is required"_s);
    }
    projectile.gravity = reader.number(u"gravity"_s, projectile.gravity, 0.0, 100.0);
    projectile.drag = reader.number(u"drag"_s, projectile.drag, 0.0, 50.0);
    projectile.waterDrag = reader.number(u"waterDrag"_s, projectile.waterDrag, 0.0, 50.0);
    projectile.damage = reader.number(u"damage"_s, projectile.damage, 0.0, 1000.0);
    projectile.size = reader.number(u"size"_s, projectile.size, 0.05, 2.0);
    projectile.despawnSeconds = reader.number(u"despawnSeconds"_s, projectile.despawnSeconds, 0.0, 3600.0);
    projectile.flightSeconds = reader.number(u"flightSeconds"_s, projectile.flightSeconds, 1.0, 3600.0);
    projectile.sticks = reader.boolean(u"sticks"_s, projectile.sticks);
    projectile.floats = reader.boolean(u"floats"_s, projectile.floats);
    projectile.deflectable = reader.boolean(u"deflectable"_s, projectile.deflectable);
    projectile.launchSound = reader.name(u"launchSound"_s, packNamespace);
    projectile.blastResistanceLimit = reader.number(u"blastResistanceLimit"_s, projectile.blastResistanceLimit, 0.0, 100.0);
    projectile.homing = reader.number(u"homing"_s, projectile.homing, 0.0, 1.0);
    projectile.onHit = parseOnHit(packNamespace, projectile.damage, reader);
    // The damage of the hit is that of the damage effects.
    projectile.damage = 0.0;
    for (const QcHitEffect &effect : std::as_const(projectile.onHit)) {
        projectile.damage += effect.is(QcHitEffect::damage) ? effect.number : 0.0;
    }
    projectile.seek = parseSeek(packNamespace, reader);
    projectile.linger = parseLinger(packNamespace, reader);
    projectile.leaves = reader.name(u"leaves"_s, packNamespace);
    if (reader.ok() && projectile.linger && (projectile.seek || !projectile.leaves.isEmpty())) {
        reader.fail(u"a lingering projectile neither seeks nor leaves another"_s);
    }
    projectile.hitSound = reader.name(u"hitSound"_s, packNamespace);
    projectile.stickSound = reader.name(u"stickSound"_s, packNamespace);
    if (!reader.ok()) {
        return qcError(reader.error);
    }
    return projectile;
}

} // namespace QcProjectileParser
