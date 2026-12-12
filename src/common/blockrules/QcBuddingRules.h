// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/geometry/QcBlockFace.h"

#include <optional>

class QcContentRegistry;

/*! \brief How a budding block grows its buds (decision E-1526, QcBuddingDefinition), as the role
    model's \c {BuddingAmethystBlock.randomTick}: the server and the world generator place the
    same states. */
namespace QcBuddingRules {

/*! Returns the bud \a stage (a block name) of \a content facing out of \a face of the block it
    hangs on; none when the content lacks it. */
[[nodiscard]] std::optional<QcBlockId> budFacing(const QcContentRegistry &content, const QString &stage, QcBlockFace face);
/*! Returns what the cell holding \a there in front of \a face of a block with \a budding becomes
    when a bud grows there in \a content: the first stage in air, the next stage of a stage that
    faces out of \a face (the last one stays); none where nothing grows. */
[[nodiscard]] std::optional<QcBlockId> grownAt(const QcContentRegistry &content, const QcBuddingDefinition &budding, QcBlockId there,
                                               QcBlockFace face);

} // namespace QcBuddingRules
