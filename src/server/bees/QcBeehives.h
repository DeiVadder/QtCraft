// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/gameplay/QcHiveBees.h"
#include "common/world/QcChunk.h"

#include <QHash>
#include <QList>
#include <QMap>

#include <optional>
#include <utility>
#include <vector>

class QcContentRegistry;

/*! \brief The bee nests and hives of the loaded chunks (decision E-1283): one entry per block
    with QcBlockDefinition::hiveBees and the bees resting inside it. The honey level is the
    block's property \c {honey_level}.

    Kept in step with the blocks by QcServerWorld like the beacons: a chunk that arrives gets an
    entry for each of its hives, a hive set gets one, a hive gone loses it. The bees of a hive that
    goes (broken, burnt, blown up) come out at once (takeReleased(), the role model's
    emergency); a hive taken whole with silk touch gives them to its item first (takeWhole()).
    The bees are saved with the chunk (QcBlockEntityRecord::Table::Hives). */
class QcBeehives
{
public:
    /*! \brief A hive block and the bees inside. \qcfields */
    struct Entry
    {
        QcBlockPos pos;
        QList<QcHiveBee> bees;

        bool operator==(const Entry &) const = default;
    };

    /*! \brief A bee that left a hive that is gone, at the hive's position. \qcfields */
    struct Release
    {
        QcBlockPos pos;
        QcHiveBee bee;
    };

    explicit QcBeehives(const QcContentRegistry &content);

    /*! Returns how many bees the state \a block houses; 0 when it is no hive. */
    int capacityOf(QcBlockId block) const
    {
        return static_cast<std::size_t>(block) < m_capacity.size() ? m_capacity[static_cast<std::size_t>(block)] : 0;
    }
    /*! Returns whether the state \a block is a nest or hive. */
    bool isHive(QcBlockId block) const { return capacityOf(block) > 0; }

    /*! The \a chunk at \a pos entered the world: an entry for each of its hives. */
    void noteChunk(QcChunkPos pos, const QcChunk &chunk);
    /*! The block at \a pos became \a block: a hive gets an entry (one that is there stays), any
        other block ends the entry at \a pos and lets its bees out (takeReleased()). */
    void noteBlock(QcBlockPos pos, QcBlockId block);
    /*! Forgets the entries of the chunk at \a pos (it left the world after it was saved, or is
        generated again). */
    void forgetChunk(QcChunkPos pos);
    /*! Returns the hives of the chunk at \a pos that hold bees, in position order, to be saved. */
    QList<Entry> savedOf(QcChunkPos pos) const;
    /*! Puts the saved bees of \a hives of \a chunk back where a hive still stands (the chunk
        arrived with noteChunk() before); bees beyond a hive's room (capacityOf() its block) are
        dropped. */
    void restore(const QList<Entry> &hives, const QcChunk &chunk);

    /*! Returns the entry at \a pos, or null when no hive stands there. */
    Entry *at(QcBlockPos pos);
    /*! Returns the entry at \a pos, or null when no hive stands there. */
    const Entry *at(QcBlockPos pos) const;
    /*! Returns the positions of every hive in position order (the hives tick in this order; kept
        in order, not sorted per call). */
    QList<QcBlockPos> positions() const;
    /*! Returns the positions of the hives in the chunk at \a pos. */
    QList<QcBlockPos> positionsIn(QcChunkPos pos) const { return m_hivesByChunk.value(pos); }
    /*! Returns the number of hives. */
    qsizetype size() const { return m_hives.size(); }

    /*! Takes the bees out of the hive at \a pos before its block goes with silk touch (decision
        E-1283): they leave with its item instead of coming out. Returns them (none for no
        hive). */
    [[nodiscard]] QList<QcHiveBee> takeWhole(QcBlockPos pos);
    /*! Returns the bees whose hive went since the last call, and forgets them. */
    [[nodiscard]] QList<Release> takeReleased() { return std::exchange(m_released, {}); }

private:
    // Notes that `bee` left the hive at `pos`, which went or shrank (takeReleased()).
    void release(QcBlockPos pos, const QcHiveBee &bee) { m_released.append({pos, bee}); }
    void addHive(QcBlockPos pos);
    void removeHive(QcBlockPos pos);

    // capacityOf() per block state id.
    std::vector<int> m_capacity;
    QMap<QcBlockPos, Entry> m_hives; // NOLINT(qc-member-access): changed in place by addHive(), removeHive(), forgetChunk() and takeWhole() only
    QHash<QcChunkPos, QList<QcBlockPos>> m_hivesByChunk; // NOLINT(qc-member-access): changed in place by addHive(), removeHive() and forgetChunk() only
    QList<Release> m_released;
};
