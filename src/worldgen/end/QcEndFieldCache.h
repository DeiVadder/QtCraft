// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcChunkPos.h"
#include "worldgen/end/QcEndIslandField.h"

#include <QHash>
#include <QList>

#include <memory>
#include <mutex>

/*! \brief A bounded cache of the island fields of the end's regions, so that questions about
    single columns (their biome, their rock) do not find the islands of the cells around them
    anew each time (decision E-1350).

    It keeps up to \c {capacity} fields and drops the oldest when full. Thread-safe: chunk
    generation and the server ask it from several threads. */
class QcEndFieldCache
{
public:
    /*! How many fields it keeps. */
    static constexpr int capacity = 256;

    /*! Returns the field kept for the region \a region; null if it keeps none. */
    [[nodiscard]] std::shared_ptr<const QcEndIslandField> find(QcChunkPos region) const;
    /*! Keeps \a field for the region \a region and returns the field kept for it: \a field, or
        the one another thread kept first, which is the same. */
    std::shared_ptr<const QcEndIslandField> insert(QcChunkPos region, std::shared_ptr<const QcEndIslandField> field);

private:
    // Every thread that asks the end's islands about single columns (the server's generation pool
    // and tick thread, headless tools) hands the fields it built to the others under this mutex.
    mutable std::mutex m_mutex;
    // NOLINT(qc-member-access): the storage of the cache, only touched under m_mutex in find() and insert()
    QHash<QcChunkPos, std::shared_ptr<const QcEndIslandField>> m_fields;
    // The regions in the order they came in, the oldest first.
    // NOLINT(qc-member-access): the eviction order of the cache, only touched under m_mutex in insert()
    QList<QcChunkPos> m_order;
};
