// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/worldgen/QcLichenParser.h"

#include "common/content/registry/QcContentFields.h"
#include "common/content/registry/QcJsonFieldReader.h"
#include "common/core/QcWorldConstants.h"

using namespace Qt::StringLiterals;

namespace QcLichenParser {

QcLichenSettings parseLichen(QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcLichenSettings lichen;
    lichen.block = reader.name(u"block"_s, packNamespace);
    lichen.on = QcContentFields::parseNames(u"on"_s, packNamespace, reader);
    lichen.minTries = reader.integer(u"minTries"_s, 0, 0, QcLichenSettings::maxTriesLimit);
    lichen.maxTries = reader.integer(u"maxTries"_s, lichen.minTries, lichen.minTries, QcLichenSettings::maxTriesLimit);
    lichen.minY = reader.integer(u"minY"_s, 0, 0, QcWorld::worldHeight - 1);
    lichen.maxY = reader.integer(u"maxY"_s, QcWorld::worldHeight - 1, lichen.minY, QcWorld::worldHeight - 1);
    lichen.depth = reader.integer(u"depth"_s, 0, 0, QcWorld::worldHeight - 1);
    lichen.range = reader.integer(u"range"_s, 1, 1, QcLichenSettings::maxRange);
    lichen.spread = reader.number(u"spread"_s, 0.0, 0.0, 1.0);
    lichen.ceilings = reader.boolean(u"ceilings"_s, true);
    lichen.walls = reader.boolean(u"walls"_s, true);
    if (reader.ok() && (lichen.block.isEmpty() || lichen.on.isEmpty())) {
        reader.fail(u"'block' and 'on' are required"_s);
    }
    return lichen;
}

} // namespace QcLichenParser
