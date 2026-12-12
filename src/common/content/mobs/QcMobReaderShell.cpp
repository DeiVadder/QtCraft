// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The creatures of the End of QcMobReader (decisions E-1210, E-1213): "shell", "hunts" and
// "lifeSeconds".

#include "common/content/mobs/QcMobReader.h"

#include "common/content/registry/QcContentFields.h"

using namespace Qt::StringLiterals;

namespace {

// "shell": {"closedArmour", "openSpeed", "peekChance", "peekShare", "minPeekSeconds",
// "maxPeekSeconds", "shotJitterSeconds", "fleeShare", "fleeChance", "openSound", "closeSound"}.
QcShellDefinition parseShell(QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcShellDefinition shell;
    shell.closedArmour = reader.number(u"closedArmour"_s, shell.closedArmour, 0.0, 30.0);
    shell.openSpeed = reader.number(u"openSpeed"_s, shell.openSpeed, 0.1, 20.0);
    shell.peekChance = reader.number(u"peekChance"_s, shell.peekChance, 0.0, 20.0);
    shell.peekShare = reader.number(u"peekShare"_s, shell.peekShare, 0.0, 1.0);
    shell.minPeekSeconds = reader.number(u"minPeekSeconds"_s, shell.minPeekSeconds, 0.05, 60.0);
    shell.maxPeekSeconds = reader.number(u"maxPeekSeconds"_s, shell.maxPeekSeconds, 0.05, 60.0);
    shell.shotJitterSeconds = reader.number(u"shotJitterSeconds"_s, shell.shotJitterSeconds, 0.0, 60.0);
    shell.fleeShare = reader.number(u"fleeShare"_s, shell.fleeShare, 0.0, 1.0);
    shell.fleeChance = reader.number(u"fleeChance"_s, shell.fleeChance, 0.0, 1.0);
    shell.openSound = reader.name(u"openSound"_s, packNamespace);
    shell.closeSound = reader.name(u"closeSound"_s, packNamespace);
    if (reader.ok() && shell.minPeekSeconds > shell.maxPeekSeconds) {
        reader.fail(u"'minPeekSeconds' must not exceed 'maxPeekSeconds'"_s);
    }
    return shell;
}

} // namespace

void QcMobReader::parseEndTraits()
{
    m_reader.nestedObject(u"shell"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) { m_mob.shell = parseShell(nested, m_namespace); });
    if (m_reader.ok() && m_mob.shell.has_value() != (m_mob.ai == QcMobDefinition::Ai::Shell)) {
        m_reader.fail(u"the shell AI goes with 'shell' settings, and they with it"_s);
    }
    if (m_reader.ok() && m_mob.shell && (m_mob.flying || m_mob.hover)) {
        m_reader.fail(u"the shell AI is for creatures that sit on a block"_s);
    }
    m_mob.hunts = QcContentFields::parseNames(u"hunts"_s, m_namespace, m_reader);
    if (m_reader.ok() && !m_mob.hunts.isEmpty() && m_mob.ai != QcMobDefinition::Ai::Neutral) {
        m_reader.fail(u"'hunts' goes with the neutral AI"_s);
    }
    m_mob.lifeSeconds = m_reader.number(u"lifeSeconds"_s, 0.0, 0.0, 86400.0);
}
