// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/blockbehaviour/QcFlameParser.h"

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/content/registry/QcJsonFieldReader.h"

using namespace Qt::StringLiterals;

namespace QcFlameParser {

QcFlameDefinition parse(const QcBlockDefinition &block, QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcFlameDefinition flame;
    reader.nestedObject(u"flame"_s, [&](const QJsonObject &, QcJsonFieldReader &nested) {
        flame.lights = true;
        flame.perAmount = nested.boolean(u"perAmount"_s, false);
        flame.cake = nested.name(u"cake"_s, packNamespace);
        flame.eatsInto = nested.name(u"eatsInto"_s, packNamespace);

        const QcBlockProperty *lit = block.property(u"lit"_s);
        if (!lit || lit->values != QStringList{u"false"_s, u"true"_s}) {
            nested.fail(u"a block with a 'flame' needs the state 'lit': [false, true]"_s);
        } else if (flame.perAmount && !block.property(u"amount"_s)) {
            nested.fail(u"'perAmount' needs the state 'amount'"_s);
        }
    });
    return flame;
}

} // namespace QcFlameParser
