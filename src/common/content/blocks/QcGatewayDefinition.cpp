// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/blocks/QcGatewayDefinition.h"

#include "common/content/registry/QcJsonFieldReader.h"

using namespace Qt::StringLiterals;

std::optional<QcGatewayDefinition> QcGatewayDefinition::parse(QcJsonFieldReader &reader, const QString &packNamespace)
{
    std::optional<QcGatewayDefinition> gateway;
    reader.nestedObject(u"gateway"_s, [&gateway, &packNamespace](const QJsonObject &, QcJsonFieldReader &nested) {
        const QcGatewayDefinition read{.frame = nested.name(u"frame"_s, packNamespace), .island = nested.name(u"island"_s, packNamespace)};
        nested.warnUnknownKeys({u"frame", u"island"});
        if (read.frame.isEmpty() || read.island.isEmpty()) {
            nested.fail(u"a 'gateway' needs a 'frame' and an 'island'"_s);
            return;
        }
        gateway = read;
    });
    return gateway;
}
