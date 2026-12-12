// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/registry/QcPortalSerializer.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/protocol/QcStreamLimits.h"

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace {

// Names and property values are short; the parser takes namespaced names.
constexpr qsizetype maxNameLength = 256;
// A content pack has a handful of portals.
constexpr quint32 maxPortals = 256;

} // namespace

namespace QcPortalSerializer {

void write(QDataStream &stream, const QList<QcPortalDefinition> &portals)
{
    stream << static_cast<quint32>(portals.size());
    for (const QcPortalDefinition &portal : portals) {
        stream << portal.name << portal.from << portal.to << portal.frame << portal.block << portal.insertProperty << portal.insertValue
               << static_cast<quint8>(portal.trigger) << portal.triggerItem << portal.facesInward;
    }
}

QcStatus read(QDataStream &stream, QcContentRegistry &registry)
{
    const std::optional<quint32> count = QcStreamLimits::readCount(stream, maxPortals);
    if (!count) {
        return qcError(u"Corrupt content: portal table"_s);
    }
    for (quint32 i = 0; i < *count; ++i) {
        QcPortalDefinition portal;
        quint8 trigger = 0;
        stream >> portal.name >> portal.from >> portal.to >> portal.frame >> portal.block >> portal.insertProperty >> portal.insertValue >> trigger
            >> portal.triggerItem >> portal.facesInward;
        const std::array<const QString *, 8> names{&portal.name,           &portal.from,        &portal.to,          &portal.frame,
                                                   &portal.block,          &portal.insertProperty, &portal.insertValue, &portal.triggerItem};
        const bool bounded = std::ranges::all_of(names, [](const QString *name) { return name->size() <= maxNameLength; });
        if (stream.status() != QDataStream::Ok || portal.name.isEmpty() || !bounded || trigger > static_cast<quint8>(QcPortalDefinition::Trigger::Item)) {
            return qcError(u"Corrupt content: portal %1"_s.arg(i));
        }
        portal.trigger = static_cast<QcPortalDefinition::Trigger>(trigger);
        registry.worldgen().registerPortal(std::move(portal));
    }
    return {};
}

} // namespace QcPortalSerializer
