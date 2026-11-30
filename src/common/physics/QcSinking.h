// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blockbehaviour/QcSinkingDefinition.h"
#include "common/core/QcAabb.h"
#include "common/world/QcBlockAccess.h"

#include <optional>

/*! \brief Bodies in blocks they sink into (powder snow, decision E-1505), as the role model's
    PowderSnowBlock; shared by server and client (QcEntityMotion::step). */
namespace QcSinking {

/*! Returns the sinking of a block of \a world that \a box reaches into and bodies sink into (the
    slowest of them), none when it reaches into none. */
[[nodiscard]] std::optional<QcSinkingDefinition> inside(const QcBlockAccess &world, const QcAabb &box);
/*! Returns whether \a point lies in a block of \a world that bodies sink into (the client's view
    from eyes in powder snow). */
[[nodiscard]] bool sinksAt(const QcBlockAccess &world, const QcVec3 &point);
/*! Returns the vertical velocity of a body inside \a sinking whose physics gave it \a velocityY
    this tick: no faster down than its sink speed, and its climb speed when it \a climbs (it treads
    on the block and jumps or walks into a wall). */
[[nodiscard]] double verticalSpeed(const QcSinkingDefinition &sinking, double velocityY, bool climbs);

} // namespace QcSinking

/*! \brief The view of a world for a body that treads on blocks it would sink into (decision
    E-1505; QcPhysics::Steering::treads): the tops of such blocks at or below its feet, \a feet
    when it began to move, bear it as full blocks (QcBlockAccess::treadHeight); everything else is
    the world's. */
class QcTreadingWorld final : public QcBlockAccess
{
public:
    /*! A view of \a world for a body with its feet at the height \a feet. */
    QcTreadingWorld(const QcBlockAccess &world, double feet)
        : m_world(world)
        , m_feet(feet)
    {
    }

    [[nodiscard]] std::optional<QcBlockId> blockAt(QcBlockPos pos) const override { return m_world.blockAt(pos); }
    const QcContentRegistry &content() const override { return m_world.content(); }
    bool mayHaveLightSourceNear(QcBlockPos pos, int reach) const override { return m_world.mayHaveLightSourceNear(pos, reach); }
    [[nodiscard]] quint32 particleSectionsOf(QcChunkPos chunk) const override { return m_world.particleSectionsOf(chunk); }
    [[nodiscard]] double treadHeight() const override { return m_feet; }

private:
    const QcBlockAccess &m_world;
    double m_feet = 0.0;
};
