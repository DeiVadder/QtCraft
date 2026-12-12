// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/geometry/QcChunkPos.h"

class QcContentRegistry;
class QcServerWorld;

/*! \brief The lids of storage blocks (decision E-1221): a container with a state \c {lid}
    (\c {"closed"}, \c {"open"}; the shade chest) shows it open while anyone looks in.

    QcBlockScreens sets the state with the viewers; a chunk that arrives has every lid closed,
    since nobody looks into it yet. */
namespace QcContainerLids {

/*! Returns whether \a block of \a content is a container with a \c {lid} state. */
[[nodiscard]] bool hasLid(const QcContentRegistry &content, QcBlockId block);
/*! Returns \a block of \a content with its lid \a open (or closed); \a block itself when it has
    no lid. */
[[nodiscard]] QcBlockId withLid(const QcContentRegistry &content, QcBlockId block, bool open);
/*! Closes every open lid (blocks of \a content) in the chunk \a chunk of \a world, which just
    arrived. */
void closeAll(QcServerWorld &world, const QcContentRegistry &content, QcChunkPos chunk);

} // namespace QcContainerLids
