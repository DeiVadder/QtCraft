// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockFace.h"
#include "common/world/QcChunk.h"

#include <QHash>
#include <QSet>

#include <array>
#include <optional>

class QcContentRegistry;
class QcTerrainColumnGrid;

/*! \brief The blocks the features of the dripstone caves (decision E-1518) read and write: one
    chunk in local coordinates, with the role model's tests of \c {DripstoneUtils}. A cell outside
    the chunk reads as rock that takes nothing, and writes there are dropped, so every feature
    stays inside its chunk. */
class QcDripstoneCanvas
{
public:
    /*! \brief The blocks of the dripstone caves, resolved once per generator. \qcfields */
    struct Blocks
    {
        QcBlockId dripstone = qcAirBlockId;
        QcBlockId water = qcAirBlockId;
        QcBlockId lava = qcAirBlockId;
        /*! The names of the rock the dripstone grows in (\c {BASE_STONE_OVERWORLD}). */
        QSet<QString> stone;
        /*! The pointed dripstone by direction (up, down) and thickness (QcDripstoneRules). */
        std::array<std::array<QcBlockId, 5>, 2> spikes{};
    };

    /*! \brief Where a column of open cells around a cell ends (\c {Column}): the rock at its
        floor and ceiling; none where the scan found no edge in reach. \qcfields */
    struct Column
    {
        std::optional<int> floor;
        std::optional<int> ceiling;
    };

    /*! What may end a column: any block that is no open cell, or only the rock dripstone grows
        on and lava (\c {isDripstoneBaseOrLava}). */
    enum class Edge : quint8 {
        /*! Any block that is neither air nor water. */
        Solid,
        /*! Rock, the block of dripstone or lava. */
        BaseOrLava,
    };

    /*! The cells of \a chunk with \a blocks of \a content; \a columns give the surface. */
    QcDripstoneCanvas(QcChunk &chunk, const QcContentRegistry &content, const Blocks &blocks, const QcTerrainColumnGrid &columns);

    /*! Returns whether the local cell \a at lies in the chunk, above the bottom layer. */
    [[nodiscard]] bool contains(QcBlockPos at) const;
    /*! Returns whether \a at is air or water (\c {isEmptyOrWater}). */
    [[nodiscard]] bool isOpen(QcBlockPos at) const;
    /*! Returns whether \a at is air, water or lava (\c {isEmptyOrWaterOrLava}). */
    [[nodiscard]] bool isFluidOrAir(QcBlockPos at) const;
    /*! Returns whether \a at is the rock the dripstone grows in. */
    [[nodiscard]] bool isStone(QcBlockPos at) const;
    /*! Returns whether \a at is rock or the block of dripstone (\c {isDripstoneBase}). */
    [[nodiscard]] bool isBase(QcBlockPos at) const;
    /*! Returns whether \a at is lava. */
    [[nodiscard]] bool isLava(QcBlockPos at) const;
    /*! Returns whether \a at is water. */
    [[nodiscard]] bool isWater(QcBlockPos at) const;
    /*! Returns the height of the terrain surface of the local column \a x, \a z. */
    [[nodiscard]] int surface(int x, int z) const;
    /*! Returns the column of open cells through \a from within \a reach blocks up and down, ended
        by \a edge (\c {Column.scan}); none when \a from is no open cell. */
    [[nodiscard]] std::optional<Column> scan(QcBlockPos from, int reach, Edge edge) const;

    /*! Sets \a at to the block of dripstone. */
    void setDripstone(QcBlockPos at);
    /*! Sets \a at to water. */
    void setWater(QcBlockPos at);
    /*! Turns the rock at \a at into the block of dripstone; returns whether it was rock
        (\c {placeDripstoneBlockIfPossible}). */
    bool replaceStone(QcBlockPos at);
    /*! Grows a spike of \a length blocks from \a start pointing to \a towards, its tip merged with
        \a merge, if the block behind \a start holds it (\c {growPointedDripstone}). */
    void growSpike(QcBlockPos start, QcBlockFace towards, int length, bool merge);

private:
    [[nodiscard]] QcBlockId at(QcBlockPos at) const;
    void set(QcBlockPos at, QcBlockId block);

    QcChunk &m_chunk;
    const QcContentRegistry &m_content;
    const Blocks &m_blocks;
    const QcTerrainColumnGrid &m_columns;
    // Whether a block is rock, by block, for the chunk.
    mutable QHash<QcBlockId, bool> m_stone; // NOLINT(qc-member-access): a cache read and filled only by isStone()
};
