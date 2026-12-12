// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/worldgen/QcGeodeParser.h"

#include "common/content/registry/QcContentFields.h"
#include "common/content/registry/QcJsonFieldReader.h"
#include "common/core/QcWorldConstants.h"

using namespace Qt::StringLiterals;

namespace QcGeodeParser {

QcGeodeSettings parseGeodes(QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcGeodeSettings geodes;
    geodes.outer = reader.name(u"outer"_s, packNamespace);
    geodes.middle = reader.name(u"middle"_s, packNamespace);
    geodes.inner = reader.name(u"inner"_s, packNamespace);
    geodes.budding = reader.name(u"budding"_s, packNamespace);
    geodes.buds = QcContentFields::parseNames(u"buds"_s, packNamespace, reader);
    geodes.rarity = reader.integer(u"rarity"_s, geodes.rarity, 1, 1000);
    geodes.minY = reader.integer(u"minY"_s, geodes.minY, 1, QcWorld::worldHeight - 1);
    geodes.maxY = reader.integer(u"maxY"_s, geodes.maxY, geodes.minY, QcWorld::worldHeight - 1);
    if (reader.ok() && (geodes.outer.isEmpty() || geodes.middle.isEmpty() || geodes.inner.isEmpty() || geodes.budding.isEmpty())) {
        reader.fail(u"'outer', 'middle', 'inner' and 'budding' are required"_s);
    }
    return geodes;
}

} // namespace QcGeodeParser
