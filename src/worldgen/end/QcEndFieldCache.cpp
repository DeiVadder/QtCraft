// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndFieldCache.h"

std::shared_ptr<const QcEndIslandField> QcEndFieldCache::find(QcChunkPos region) const
{
    const std::scoped_lock lock(m_mutex);
    return m_fields.value(region);
}

std::shared_ptr<const QcEndIslandField> QcEndFieldCache::insert(QcChunkPos region, std::shared_ptr<const QcEndIslandField> field)
{
    const std::scoped_lock lock(m_mutex);
    if (const auto kept = m_fields.constFind(region); kept != m_fields.constEnd()) {
        return kept.value();
    }
    if (m_order.size() >= capacity) {
        m_fields.remove(m_order.takeFirst());
    }
    m_order.append(region);
    m_fields.insert(region, field);
    return field;
}
