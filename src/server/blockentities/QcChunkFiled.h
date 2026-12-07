// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcChunk.h"

#include <QHash>
#include <QList>

#include <algorithm>

/*! \brief Values of the type \a Value at block positions, filed by chunk so that a chunk's values
    are saved, unloaded and loaded with it (the block entity tables of signs, campfires, spawners
    and beacons).

    The positions of a chunk are kept in the order they were added; savedPositionsIn() and
    positions() sort them, for saves and for the stable order of random draws. */
template<typename Value>
class QcChunkFiled
{
public:
    /*! Returns the value at \a pos, or null. */
    const Value *find(QcBlockPos pos) const
    {
        const auto it = m_values.constFind(pos);
        return it != m_values.cend() ? &*it : nullptr;
    }
    /*! Returns the value at \a pos for changes, or null. */
    Value *find(QcBlockPos pos)
    {
        const auto it = m_values.find(pos);
        return it != m_values.end() ? &*it : nullptr;
    }
    /*! Returns the value at \a pos, or \a fallback where none is. */
    Value value(QcBlockPos pos, const Value &fallback = Value()) const { return m_values.value(pos, fallback); }
    /*! Returns whether a value is at \a pos. */
    bool contains(QcBlockPos pos) const { return m_values.contains(pos); }
    /*! Returns the number of values. */
    qsizetype size() const { return m_values.size(); }

    /*! Sets the value at \a pos to \a value; a new position is filed under its chunk. */
    void insert(QcBlockPos pos, const Value &value)
    {
        const auto it = m_values.find(pos);
        if (it != m_values.end()) {
            *it = value;
            return;
        }
        m_values.insert(pos, value);
        m_byChunk[pos.chunk()].append(pos);
    }
    /*! Removes the value at \a pos; returns whether one was there. */
    bool remove(QcBlockPos pos)
    {
        if (!m_values.remove(pos)) {
            return false;
        }
        const auto chunk = m_byChunk.find(pos.chunk());
        if (chunk != m_byChunk.end()) {
            chunk->removeOne(pos);
            if (chunk->isEmpty()) {
                m_byChunk.erase(chunk);
            }
        }
        return true;
    }
    /*! Removes the values of the chunk at \a pos. */
    void forgetChunk(QcChunkPos pos)
    {
        const QList<QcBlockPos> positions = m_byChunk.take(pos);
        for (const QcBlockPos &at : positions) {
            m_values.remove(at);
        }
    }
    /*! Removes every value. */
    void clear()
    {
        m_values.clear();
        m_byChunk.clear();
    }

    /*! Returns the positions in the chunk at \a pos in the order they were added. */
    QList<QcBlockPos> positionsIn(QcChunkPos pos) const { return m_byChunk.value(pos); }
    /*! Returns the positions in the chunk at \a pos in position order, the order of a save. */
    QList<QcBlockPos> savedPositionsIn(QcChunkPos pos) const
    {
        QList<QcBlockPos> positions = m_byChunk.value(pos);
        std::ranges::sort(positions);
        return positions;
    }
    /*! Returns the values in the chunk at \a pos in position order, the order of a save. */
    QList<Value> savedValuesIn(QcChunkPos pos) const
    {
        const QList<QcBlockPos> positions = savedPositionsIn(pos);
        QList<Value> values;
        values.reserve(positions.size());
        for (const QcBlockPos &at : positions) {
            values.append(m_values.value(at));
        }
        return values;
    }
    /*! Returns the values in the chunk at \a pos in position order and removes them. */
    QList<Value> takeChunk(QcChunkPos pos)
    {
        QList<Value> values = savedValuesIn(pos);
        forgetChunk(pos);
        return values;
    }
    /*! Returns every position in position order. */
    QList<QcBlockPos> positions() const
    {
        QList<QcBlockPos> positions = m_values.keys();
        std::ranges::sort(positions);
        return positions;
    }

private:
    QHash<QcBlockPos, Value> m_values; // NOLINT(qc-member-access): the table itself, changed in place by insert(), remove(), forgetChunk() and clear() only
    QHash<QcChunkPos, QList<QcBlockPos>> m_byChunk; // NOLINT(qc-member-access): the chunk index of m_values, kept in step by the same functions
};

/*! Returns \a positions in position order, each once (the changes a table reports to clients). */
[[nodiscard]] inline QList<QcBlockPos> qcSortedUnique(QList<QcBlockPos> positions)
{
    std::ranges::sort(positions);
    const auto [first, last] = std::ranges::unique(positions);
    positions.erase(first, last);
    return positions;
}
