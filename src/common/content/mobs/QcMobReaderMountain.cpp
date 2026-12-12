// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The creatures of the mountains of QcMobReader (decisions E-1505 to E-1507): "ram", "leap",
// "variantOf", "frostDamage" and "treadsSnow".

#include "common/content/mobs/QcMobReader.h"

using namespace Qt::StringLiterals;

namespace {

// "ram": {"minSeconds", "maxSeconds", "minDistance", "maxDistance", "prepareSeconds", "speed",
// "chargeSeconds", "knockback", "youngKnockback", "horn", "hornTag", "prepareSound", "impactSound",
// "hornSound"}.
QcRamDefinition parseRam(QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcRamDefinition ram;
    ram.minSeconds = reader.number(u"minSeconds"_s, ram.minSeconds, 0.5, 3600.0);
    ram.maxSeconds = reader.number(u"maxSeconds"_s, ram.maxSeconds, 0.5, 3600.0);
    ram.minDistance = reader.number(u"minDistance"_s, ram.minDistance, 0.5, 32.0);
    ram.maxDistance = reader.number(u"maxDistance"_s, ram.maxDistance, 0.5, 32.0);
    ram.prepareSeconds = reader.number(u"prepareSeconds"_s, ram.prepareSeconds, 0.0, 10.0);
    ram.speed = reader.number(u"speed"_s, ram.speed, 0.5, 30.0);
    ram.chargeSeconds = reader.number(u"chargeSeconds"_s, ram.chargeSeconds, 0.1, 10.0);
    ram.knockback = reader.number(u"knockback"_s, ram.knockback, 0.0, 10.0);
    ram.youngKnockback = reader.number(u"youngKnockback"_s, ram.youngKnockback, 0.0, 10.0);
    ram.horn = reader.name(u"horn"_s, packNamespace);
    ram.hornTag = reader.name(u"hornTag"_s, packNamespace);
    ram.prepareSound = reader.name(u"prepareSound"_s, packNamespace);
    ram.impactSound = reader.name(u"impactSound"_s, packNamespace);
    ram.hornSound = reader.name(u"hornSound"_s, packNamespace);
    if (reader.ok() && (ram.minSeconds > ram.maxSeconds || ram.minDistance > ram.maxDistance)) {
        reader.fail(u"'minSeconds' and 'minDistance' must not lie above 'maxSeconds' and 'maxDistance'"_s);
    }
    if (reader.ok() && !ram.horn.isEmpty() && ram.hornTag.isEmpty()) {
        reader.fail(u"a 'horn' breaks off only on the blocks of a 'hornTag'"_s);
    }
    return ram;
}

// "leap": {"minSeconds", "maxSeconds", "width", "height", "sound"}.
QcLeapDefinition parseLeap(QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcLeapDefinition leap;
    leap.minSeconds = reader.number(u"minSeconds"_s, leap.minSeconds, 0.5, 3600.0);
    leap.maxSeconds = reader.number(u"maxSeconds"_s, leap.maxSeconds, 0.5, 3600.0);
    leap.width = reader.integer(u"width"_s, leap.width, 1, 8);
    leap.height = reader.integer(u"height"_s, leap.height, 1, 8);
    leap.sound = reader.name(u"sound"_s, packNamespace);
    if (reader.ok() && leap.minSeconds > leap.maxSeconds) {
        reader.fail(u"'minSeconds' must not lie above 'maxSeconds'"_s);
    }
    return leap;
}

} // namespace

void QcMobReader::parseMountainTraits()
{
    m_reader.nestedObject(u"ram"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) { m_mob.ram = parseRam(nested, m_namespace); });
    m_reader.nestedObject(u"leap"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) { m_mob.leap = parseLeap(nested, m_namespace); });
    m_reader.nestedObject(u"variantOf"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_mob.variant.of = nested.name(u"kind"_s, m_namespace);
        m_mob.variant.chance = nested.number(u"chance"_s, 0.0, 0.0, 1.0);
        if (nested.ok() && (m_mob.variant.of.isEmpty() || m_mob.variant.of == m_mob.name)) {
            nested.fail(u"needs the 'kind' of another creature"_s);
        }
    });
    m_mob.frostDamage = m_reader.number(u"frostDamage"_s, 1.0, 0.0, 20.0);
    m_mob.treadsSnow = m_reader.boolean(u"treadsSnow"_s, false);
    if (m_reader.ok() && m_mob.ram.has_value() != (m_mob.ai == QcMobDefinition::Ai::Rammer)) {
        m_reader.fail(u"the rammer AI goes with 'ram' settings, and they with it"_s);
    }
    if (m_reader.ok() && m_mob.ram && (m_mob.hostile || m_mob.flying || m_mob.hover)) {
        m_reader.fail(u"the rammer AI is for peaceful walkers"_s);
    }
}
