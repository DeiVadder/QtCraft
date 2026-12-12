// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/blocks/QcBlockHopping.h"

#include "common/core/QcWorldConstants.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/core/QcServerState.h"

QcBlockHopping::QcBlockHopping(QcServerState &state, QcServerBlocks &blocks)
    : m_state(state)
    , m_blocks(blocks)
{
}

bool QcBlockHopping::hops(QcBlockPos pos) const
{
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    return block && m_state.content().isValidBlock(*block) && m_state.content().block(*block).hops;
}

std::optional<QcBlockPos> QcBlockHopping::hop(QcBlockPos pos)
{
    // A block that hops is there; the check of the optional only spells that out.
    const std::optional<QcBlockId> there = m_state.world().blockAt(pos);
    if (!there || !hops(pos)) {
        return std::nullopt;
    }
    const QcBlockId block = *there;
    QRandomGenerator &random = m_state.random();
    // The role model's nextInt(16) - nextInt(16) and nextInt(8) - nextInt(8).
    const auto offset = [&random](int reach) { return random.bounded(reach + 1) - random.bounded(reach + 1); };
    for (int attempt = 0; attempt < tries; ++attempt) {
        const int dx = offset(horizontalReach);
        const int dy = offset(verticalReach);
        const QcBlockPos to = pos.offset(dx, dy, offset(horizontalReach));
        if (to.y < 0 || to.y >= QcWorld::worldHeight || m_state.world().blockAt(to) != qcAirBlockId) {
            continue;
        }
        m_blocks.setAndBroadcast(to, block);
        m_blocks.setAndBroadcast(pos, qcAirBlockId);
        return to;
    }
    return std::nullopt;
}
