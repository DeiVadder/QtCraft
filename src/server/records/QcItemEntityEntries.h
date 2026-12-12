// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/protocol/QcStreamLimits.h"
#include "server/records/QcComponentFrames.h"
#include "server/records/QcEntityCodec.h"
#include "server/records/QcEntityRecord.h"

#include <QDataStream>
#include <QList>

#include <optional>

/*! \brief The list layout shared by the entities of a chunk that are stored by their item's name
    (boats, QcBoatCodec; item frames and paintings, QcHangingCodec): nothing for an empty list,
    else the count and per entry the item name, the order and the components. */
namespace QcItemEntityEntries {

/*! Writes \a entries to \a stream (nothing for none): per entry its item name, its order and
    the component \a component of QcEntityCodec::kindVersion, whose fields \a writeFields writes
    (called with the stream and the entity), then the kept components of the entity. */
template<typename Entity, typename WriteFields>
void write(QDataStream &stream, const QList<QcEntityRecord::Ordered<Entity>> &entries, QcEntityCodec::Component component,
           WriteFields writeFields)
{
    if (entries.isEmpty()) {
        return;
    }
    stream << static_cast<quint32>(entries.size());
    for (const auto &[entity, order] : entries) {
        stream << entity.item << order;
        QcComponentFrames::Writer components(stream, entity.kept.components);
        components.add(static_cast<quint16>(component), QcEntityCodec::kindVersion, [&](QDataStream &out) { writeFields(out, entity); });
        components.finish();
    }
}

/*! Returns the entries read from \a stream: none at its end, else the count and that many
    entries read by \a readEntry, which returns an engaged optional holding the entry or nothing
    for an entry dropped with a warning, and nothing for damaged data. Returns nothing for
    damaged data. */
template<typename Entity, typename ReadEntry>
[[nodiscard]] std::optional<QList<QcEntityRecord::Ordered<Entity>>> read(QDataStream &stream, ReadEntry readEntry)
{
    QList<QcEntityRecord::Ordered<Entity>> entries;
    if (stream.atEnd()) {
        return entries;
    }
    const std::optional<quint32> count = QcStreamLimits::readCount(stream, QcEntityCodec::maxPerChunk);
    if (!count) {
        return std::nullopt;
    }
    for (quint32 i = 0; i < *count; ++i) {
        const std::optional<std::optional<QcEntityRecord::Ordered<Entity>>> entry = readEntry();
        if (!entry) {
            return std::nullopt;
        }
        if (*entry) {
            entries.append(**entry);
        }
    }
    return entries;
}

} // namespace QcItemEntityEntries
