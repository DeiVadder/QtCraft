// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcPlacedBlock.h"
#include "common/core/QcBlockFace.h"
#include "common/world/QcBlockAccess.h"

#include <array>
#include <optional>

class QRandomGenerator;

/*! \brief Blocks that cover sides of their cell (QcBlockSupport::Faces, glow lichen, decision
    E-1535), as the role model's multiface blocks: the boolean states \c {north}, \c {east},
    \c {south}, \c {west}, \c {up} and \c {down} name the sides covered, each lying on the full
    solid face of the block beside it.

    Placing one on a face adds that side to a cell that has the block already; a side whose
    block goes is dropped, the last one breaks the block. Bone meal spreads a side to the same
    cell, along the same plane or around an outer corner (the role model's MultifaceSpreader). */
namespace QcMultifaceRules {

/*! Returns the state property naming the side \a face of the cell ("north" … "up", "down"). */
[[nodiscard]] QString propertyOf(QcBlockFace face);
/*! Returns whether the block state \a id of \a world's content is a block of faces. */
[[nodiscard]] bool isMultiface(const QcBlockAccess &world, QcBlockId id);
/*! Returns whether the state \a id covers the side \a face of its cell. */
[[nodiscard]] bool covers(const QcBlockAccess &world, QcBlockId id, QcBlockFace face);
/*! Returns how many sides the state \a id covers. */
[[nodiscard]] int faceCount(const QcBlockAccess &world, QcBlockId id);
/*! Returns whether the block beside \a pos across \a face holds a side lying on it: a solid
    block whose face towards \a pos is full. An unloaded neighbour holds. */
[[nodiscard]] bool holds(const QcBlockAccess &world, QcBlockPos pos, QcBlockFace face);

/*! Returns where and in which state the block of faces \a block (any state of it) is placed when
    the player clicks \a face of the block at \a clicked: on the cell in front, covering the side
    towards the clicked block, added to the block that lies there already; std::nullopt when the
    clicked face holds nothing or the side is covered. */
[[nodiscard]] std::optional<QcPlacedBlock> placed(const QcBlockAccess &world, QcBlockId block, QcBlockPos clicked, QcBlockFace face);
/*! Returns whether the block of faces \a id at \a pos keeps at least one side held. */
[[nodiscard]] bool isHeld(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id);
/*! Returns \a id at \a pos without the sides that lost their hold. */
[[nodiscard]] QcBlockId heldState(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id);
/*! Returns the six faces in an order drawn by \a random, the same on every platform. */
[[nodiscard]] std::array<QcBlockFace, qcBlockFaceCount> shuffledFaces(QRandomGenerator &random);
/*! Returns the side the block of faces \a id at \a pos grows with bone meal, chosen by \a random
    as the role model does: a covered side, a direction across it, then the same cell, the
    neighbour on the same plane or the cell around the outer corner, the first that takes it;
    std::nullopt when none does. */
[[nodiscard]] std::optional<QcPlacedBlock> spread(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id, quint64 random);

} // namespace QcMultifaceRules
