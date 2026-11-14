// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The boss of the End of QcMobReader (decisions E-1230 to E-1232): "dragon", "crystal" and
// "hitboxes".

#include "common/content/mobs/QcMobReader.h"

#include "common/content/registry/QcContentFields.h"

#include <QJsonArray>

using namespace Qt::StringLiterals;

namespace {

// "dragon": {"fireball", "fireballSpeed", "fireballRange", "breath", "flames", "crystalReach",
// "crystalHeal", "crystalHurt", "partShare", "perchedShare", "headDamage", "wingDamage",
// "wingPush", "roarSound", "crystals", "experience", "laterExperience", "deathSeconds", "deathRise",
// "exitPortal", "egg", "gateway", "spares"}.
QcDragonDefinition parseDragonFight(QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcDragonDefinition dragon;
    dragon.fireball = reader.name(u"fireball"_s, packNamespace);
    dragon.fireballSpeed = reader.number(u"fireballSpeed"_s, dragon.fireballSpeed, 0.5, 100.0);
    dragon.fireballRange = reader.number(u"fireballRange"_s, dragon.fireballRange, 1.0, 256.0);
    dragon.breath = reader.name(u"breath"_s, packNamespace);
    dragon.flames = static_cast<int>(reader.number(u"flames"_s, dragon.flames, 1.0, 16.0));
    dragon.crystalReach = reader.number(u"crystalReach"_s, dragon.crystalReach, 1.0, 128.0);
    dragon.crystalHeal = reader.number(u"crystalHeal"_s, dragon.crystalHeal, 0.0, 100.0);
    dragon.crystalHurt = reader.number(u"crystalHurt"_s, dragon.crystalHurt, 0.0, 1000.0);
    dragon.partShare = reader.number(u"partShare"_s, dragon.partShare, 0.0, 1.0);
    dragon.perchedShare = reader.number(u"perchedShare"_s, dragon.perchedShare, 0.0, 1.0);
    dragon.headDamage = reader.number(u"headDamage"_s, dragon.headDamage, 0.0, 1000.0);
    dragon.wingDamage = reader.number(u"wingDamage"_s, dragon.wingDamage, 0.0, 1000.0);
    dragon.wingPush = reader.number(u"wingPush"_s, dragon.wingPush, 0.0, 100.0);
    dragon.roarSound = reader.name(u"roarSound"_s, packNamespace);
    dragon.crystals = reader.name(u"crystals"_s, packNamespace);
    dragon.experience = reader.integer(u"experience"_s, dragon.experience, 0, 100000);
    dragon.laterExperience = reader.integer(u"laterExperience"_s, dragon.laterExperience, 0, 100000);
    dragon.deathSeconds = reader.number(u"deathSeconds"_s, dragon.deathSeconds, 0.05, 60.0);
    dragon.deathRise = reader.number(u"deathRise"_s, dragon.deathRise, 0.0, 20.0);
    dragon.exitPortal = reader.name(u"exitPortal"_s, packNamespace);
    dragon.egg = reader.name(u"egg"_s, packNamespace);
    dragon.gateway = reader.name(u"gateway"_s, packNamespace);
    dragon.spares = QcContentFields::parseNames(u"spares"_s, packNamespace, reader);
    if (reader.ok() && (dragon.fireball.isEmpty() || dragon.breath.isEmpty())) {
        reader.fail(u"'dragon' needs a 'fireball' and a 'breath'"_s);
    }
    return dragon;
}

// One entry of "hitboxes": {"at": [x, y, z], "width", "height", "weak", "touch": "none", "bite" or
// "buffet", "breaks"}.
std::optional<QcMobHitbox> parseHitbox(const QJsonValue &value, QcJsonFieldReader &reader)
{
    const QJsonObject json = value.toObject();
    const std::optional<QcVec3> at = QcContentFields::vectorField(json.value(u"at"_s), QcMobHitbox::maxSize);
    QcMobHitbox part;
    part.width = json.value(u"width"_s).toDouble(0.0);
    part.height = json.value(u"height"_s).toDouble(0.0);
    part.weak = json.value(u"weak"_s).toBool(false);
    part.breaks = json.value(u"breaks"_s).toBool(false);
    const QString touch = json.value(u"touch"_s).toString(u"none"_s);
    part.touch = touch == u"bite"_s ? QcMobHitbox::Touch::Bite : touch == u"buffet"_s ? QcMobHitbox::Touch::Buffet : QcMobHitbox::Touch::None;
    if (touch != u"none"_s && part.touch == QcMobHitbox::Touch::None) {
        reader.fail(u"a hitbox's 'touch' must be none, bite or buffet"_s);
        return std::nullopt;
    }
    const auto sized = [](double size) { return size > 0.0 && size <= QcMobHitbox::maxSize; };
    if (!value.isObject() || !at || !sized(part.width) || !sized(part.height)) {
        reader.fail(u"every 'hitboxes' entry needs 'at' (three numbers) and a 'width' and 'height' up to %1"_s.arg(QcMobHitbox::maxSize));
        return std::nullopt;
    }
    part.at = *at;
    return part;
}

} // namespace

void QcMobReader::parseDragon()
{
    m_reader.nestedObject(u"dragon"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_mob.dragon = parseDragonFight(nested, m_namespace);
    });
    if (m_reader.ok() && m_mob.dragon.has_value() != (m_mob.ai == QcMobDefinition::Ai::Dragon)) {
        m_reader.fail(u"the dragon AI goes with 'dragon' settings, and they with it"_s);
    }
    m_reader.nestedObject(u"crystal"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        QcCrystalDefinition crystal;
        crystal.blastPower = nested.number(u"blastPower"_s, crystal.blastPower, 0.0, 8.0);
        m_mob.crystal = crystal;
    });
    if (m_reader.ok() && m_mob.crystal.has_value() != (m_mob.ai == QcMobDefinition::Ai::Crystal)) {
        m_reader.fail(u"the crystal AI goes with 'crystal' settings, and they with it"_s);
    }
    // What the client needs for the healing beam (decision E-1392).
    m_mob.healsDragons = m_mob.crystal.has_value();
    m_mob.crystalReach = m_mob.dragon ? m_mob.dragon->crystalReach : 0.0;
    // Both move themselves: no paths, no hovering, no gravity.
    if (m_reader.ok() && (m_mob.dragon || m_mob.crystal) && (!m_mob.flying || m_mob.hover)) {
        m_reader.fail(u"the dragon and crystal AIs need 'flying': true and no 'hover'"_s);
    }

    const QJsonValue hitboxes = m_json.value(u"hitboxes"_s);
    const bool large = m_mob.width > QcMobHitbox::maxPlainSize || m_mob.height > QcMobHitbox::maxPlainSize;
    if (m_reader.ok() && hitboxes.isUndefined() && large) {
        m_reader.fail(u"a creature wider or taller than %1 needs 'hitboxes'"_s.arg(QcMobHitbox::maxPlainSize));
    }
    if (hitboxes.isUndefined() || !m_reader.ok()) {
        return;
    }
    const QJsonArray list = hitboxes.toArray();
    if (!hitboxes.isArray() || list.isEmpty() || list.size() > QcMobHitbox::maxParts) {
        m_reader.fail(u"'hitboxes' must be a list of 1 to %1 parts"_s.arg(QcMobHitbox::maxParts));
        return;
    }
    for (const QJsonValueConstRef entry : list) {
        const std::optional<QcMobHitbox> part = parseHitbox(entry, m_reader);
        if (!part) {
            return;
        }
        m_mob.hitboxes.append(*part);
    }
}
