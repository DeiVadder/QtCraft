// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcPlacedBlock.h"
#include "common/geometry/QcBlockFace.h"
#include "common/world/QcBlockAccess.h"

#include <optional>

class QcContentRegistry;

/*! \brief Pointed dripstone in a world (decision E-1516, blocks with QcBlockDefinition::dripstone),
    as \c {PointedDripstoneBlock} of the role model: which way a spike points, how thick each of its
    blocks is, what holds it and where it is placed.

    A spike points up (a stalagmite) or down (a stalactite) by its state \c {tip_direction}. Its
    blocks take their \c {thickness} from the blocks in front and behind: the last one is the tip
    (or the merged tip where it meets a tip pointing the other way), the one behind the tip the
    frustum, the first one the base and the others the middle. A block is held by a full solid face
    behind it or by pointed dripstone of the same direction there. A neighbour in a chunk that is
    not loaded never takes the hold away. */
namespace QcDripstoneRules {

/*! The thickness of a block of a spike, the values of its state \c {thickness}. */
enum class Thickness : quint8 {
    /*! The point (\c {"tip"}). */
    Tip,
    /*! The point that touches the point of a spike from the other side (\c {"tip_merge"}). */
    TipMerge,
    /*! The block behind the point (\c {"frustum"}). */
    Frustum,
    /*! A block between the frustum and the base (\c {"middle"}). */
    Middle,
    /*! The first block of a spike of three or more (\c {"base"}). */
    Base,
};

/*! Returns the name of \a thickness as its state value. */
[[nodiscard]] QString thicknessName(Thickness thickness);
/*! Returns whether \a id is pointed dripstone in \a content. */
[[nodiscard]] bool isSpike(const QcContentRegistry &content, QcBlockId id);
/*! Returns where the pointed dripstone \a id of \a content points (QcBlockFace::Up or
    QcBlockFace::Down); none for another block. */
[[nodiscard]] std::optional<QcBlockFace> direction(const QcContentRegistry &content, QcBlockId id);
/*! Returns the thickness of the pointed dripstone \a id of \a content; none for another
    block. */
[[nodiscard]] std::optional<Thickness> thickness(const QcContentRegistry &content, QcBlockId id);
/*! Returns the pointed dripstone \a spike of \a content (any state of it) pointing to
    \a towards with \a thickness. */
[[nodiscard]] QcBlockId spikeState(const QcContentRegistry &content, QcBlockId spike, QcBlockFace towards, Thickness thickness);
/*! Returns whether \a id of \a content is the tip (or, with \a merged, also the merged tip) of
    a spike pointing to \a towards. */
[[nodiscard]] bool isTip(const QcContentRegistry &content, QcBlockId id, QcBlockFace towards, bool merged);

/*! Returns the thickness a block of a spike at \a pos of \a world pointing to \a towards takes
    from its neighbours; \a merge lets it become a merged tip where it meets a tip from the other
    side (\c {calculateDripstoneThickness}). */
[[nodiscard]] Thickness thicknessAt(const QcBlockAccess &world, QcBlockPos pos, QcBlockFace towards, bool merge);
/*! Returns whether a spike pointing to \a towards may stand at \a pos of \a world: a full solid
    face behind it or pointed dripstone of the same direction there; a block behind in a chunk that
    is not loaded holds it. */
[[nodiscard]] bool isHeld(const QcBlockAccess &world, QcBlockPos pos, QcBlockFace towards);
/*! Returns whether the pointed dripstone \a id at \a pos of \a world still has its hold. */
[[nodiscard]] bool isHeld(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id);
/*! Returns the pointed dripstone \a id at \a pos with its thickness taken from \a world; a merged
    tip stays merged. Unchanged towards a chunk that is not loaded. */
[[nodiscard]] QcBlockId connectedState(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id);
/*! Returns the pointed dripstone \a spike placed at \a target of \a world by a player looking
    \a pitch degrees up (positive) or down: looking up it hangs down, looking down it stands up,
    and where that has no hold the other way round; none where neither holds it. Its tip merges
    with a tip in front of it. */
[[nodiscard]] std::optional<QcPlacedBlock> placement(const QcBlockAccess &world, QcBlockId spike, QcBlockPos target, float pitch);

} // namespace QcDripstoneRules
