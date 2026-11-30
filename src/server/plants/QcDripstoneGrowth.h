// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcContentRegistry.h"
#include "common/world/QcBlockAccess.h"

#include <QRandomGenerator>

#include <functional>
#include <memory>
#include <optional>

/*! \brief The random ticks of pointed dripstone (decision E-1517), as \c {PointedDripstoneBlock}
    of the role model: only the first block of a stalactite (the one under the block it hangs from)
    acts.

    With a source of the dripstone's water or lava above the block it hangs from, a random tick
    drips it with waterDripChance or lavaDripChance through the stalactite's tip into the first
    cauldron below within dripReach blocks of free cells: a cauldron of water rises by a level, an
    empty one becomes its lava cauldron with lava; mud there dries into clay instead. A stalactite
    under the block of dripstone with a water source above that grows with growthChance at its
    tip, if it ends within growthReach blocks: half of the time the stalactite by a block, otherwise
    the stalagmite below within stalagmiteReach (or a new one on the floor there); tips that meet
    merge. The cauldron fills at once, not after the role model's delay of 50 ticks and the
    height. */
class QcDripstoneGrowth
{
public:
    /*! Sets a block and tells the clients; returns false when it could not be set. */
    using SetBlock = std::function<bool(QcBlockPos pos, QcBlockId block)>;

    /*! Chance per random tick that a stalactite grows (\c {GROWTH_PROBABILITY_PER_RANDOM_TICK}). */
    static constexpr double growthChance = 0.011;
    /*! Chances per random tick that it drips water and lava
        (\c {WATER_TRANSFER_PROBABILITY_PER_RANDOM_TICK}, \c {LAVA_…}). \qcshared */
    static constexpr double waterDripChance = 0.17578125;
    static constexpr double lavaDripChance = 0.05859375;
    /*! Blocks a growing stalactite may be long, and blocks below its tip the stalagmite or floor
        it raises may lie (\c {MAX_GROWTH_LENGTH}, \c {MAX_STALAGMITE_SEARCH_RANGE_WHEN_GROWING}).
        \qcshared */
    static constexpr int growthReach = 7;
    static constexpr int stalagmiteReach = 10;
    /*! Blocks a dripping stalactite may be long, and blocks below its tip a cauldron may stand
        (\c {MAX_SEARCH_LENGTH_BETWEEN_STALACTITE_TIP_AND_CAULDRON}, 11 both). */
    static constexpr int dripReach = 11;

    explicit QcDripstoneGrowth(std::shared_ptr<const QcContentRegistry> content);

    /*! Runs one random tick of the pointed dripstone \a block at \a pos of \a world with draws of
        \a random, setting blocks with \a setBlock. Returns \c true when it changed the world. */
    bool randomTick(const QcBlockAccess &world, QcBlockPos pos, QcBlockId block, QRandomGenerator &random, const SetBlock &setBlock) const;
    /*! Drips the liquid above the stalactite starting at \a pos of \a world for the draw \a draw
        in [0, 1): fills the cauldron below or dries the mud above with \a setBlock. Returns
        \c true when it did. */
    bool drip(const QcBlockAccess &world, QcBlockPos pos, double draw, const SetBlock &setBlock) const;
    /*! Grows the stalactite starting at \a pos of \a world (it must grow, the chance is drawn):
        its own tip with \a downward, otherwise the stalagmite below, setting blocks with
        \a setBlock. Returns \c true when it did. */
    bool grow(const QcBlockAccess &world, QcBlockPos pos, bool downward, const SetBlock &setBlock) const;
    /*! Returns whether \a pos of \a world holds the first block of a stalactite. */
    [[nodiscard]] bool isStalactiteStart(const QcBlockAccess &world, QcBlockPos pos) const;
    /*! Returns the tip of the spike at \a from of \a world in its direction within \a reach
        blocks, not a merged one; none when it ends further away or merges. */
    [[nodiscard]] std::optional<QcBlockPos> tipOf(const QcBlockAccess &world, QcBlockPos from, int reach) const;
    /*! Returns the cauldron below the tip \a tip of \a world that takes a drop of \a liquid: the
        first block below within dripReach of free cells. */
    [[nodiscard]] std::optional<QcBlockPos> cauldronBelow(const QcBlockAccess &world, QcBlockPos tip, QcBlockId liquid) const;
    /*! Returns the block the cauldron \a cauldron becomes with a drop of \a liquid; none when it
        takes none (full, of another content, no cauldron). */
    [[nodiscard]] std::optional<QcBlockId> filled(QcBlockId cauldron, QcBlockId liquid) const;

private:
    // Whether a drop falls through the block at `pos` (air, or a block without collision that is
    // no liquid).
    [[nodiscard]] bool dripsThrough(const QcBlockAccess &world, QcBlockPos pos) const;
    // Whether `block` is a source of the liquid named `name`.
    [[nodiscard]] bool isSourceOf(QcBlockId block, const QString &name) const;
    // Grows a tip at `tip` pointing to `towards` by one block: a new tip, or a merge with the tip
    // in front of it.
    bool growTip(const QcBlockAccess &world, QcBlockPos tip, QcBlockFace towards, const SetBlock &setBlock) const;
    // Grows the stalagmite below the stalactite tip `tip`, or starts one on the floor.
    bool growBelow(const QcBlockAccess &world, QcBlockPos tip, const SetBlock &setBlock) const;

    std::shared_ptr<const QcContentRegistry> m_content; // NOLINT(qc-member-access): pointer set only in the constructor
};
