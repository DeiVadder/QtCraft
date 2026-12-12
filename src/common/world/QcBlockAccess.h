// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/geometry/QcBlockPos.h"

#include <limits>
#include <optional>

class QcContentRegistry;

/*! \brief Read access to blocks, implemented by the server world and the client world mirror. */
class QcBlockAccess
{
public:
    virtual ~QcBlockAccess() = default;

    /*! Returns the block state at \a pos; std::nullopt when the chunk is not loaded. Positions
        above the world read air. */
    [[nodiscard]] virtual std::optional<QcBlockId> blockAt(QcBlockPos pos) const = 0;
    /*! Returns the content the block ids refer to. */
    virtual const QcContentRegistry &content() const = 0;
    /*! Returns whether a block light source may lie within \a reach blocks of \a pos; worlds
        with chunk palettes answer cheaply, the default always says yes. */
    virtual bool mayHaveLightSourceNear(QcBlockPos pos, int reach) const
    {
        Q_UNUSED(pos);
        Q_UNUSED(reach);
        return true;
    }
    /*! Returns the sections of the chunk \a chunk that may hold a block giving off particles
        (QcBlockDefinition::particles), bit \c i for section \c i; worlds that track it answer
        cheaply, the default says every section. */
    [[nodiscard]] virtual quint32 particleSectionsOf(QcChunkPos chunk) const
    {
        Q_UNUSED(chunk);
        return ~quint32{0};
    }
    /*! Returns the height at or below which the tops of blocks that bodies sink into (powder
        snow, QcSinkingDefinition) bear the body moving among them, as full blocks (decision
        E-1505): a view of a world for a body that treads on them (QcTreadingWorld) answers its
        feet; a world itself answers -infinity, bodies sink into every such block. */
    [[nodiscard]] virtual double treadHeight() const { return -std::numeric_limits<double>::infinity(); }
};
