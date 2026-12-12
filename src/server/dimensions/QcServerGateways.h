// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcPlacedBlock.h"
#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcVec3.h"
#include "common/world/QcEntityKind.h"

#include <QHash>
#include <QList>

#include <optional>

class QcServerBlocks;
class QcServerState;
class QcChunk;
struct QcGatewayDefinition;

/*! \brief End gateways in the server tick (decision E-1381; the role model's end gateway block
    and its block entity), part of QcServerPortals, in the current dimension.

    A player, creature, item or flying projectile whose body touches a gateway block
    (QcBlockDefinition::gateway, within touchMargin) goes at once to the gateway's far end
    (QcGatewayLinks), then neither it may use a gateway for entityRestTicks nor that gateway takes
    anyone for gatewayRestTicks. A gateway without a far end finds one the first time, as the role
    model: from searchDistance blocks out along the direction from the origin to the gateway it
    steps back by searchStep while the chunk there holds blocks and on outwards while it holds none,
    each at most searchSteps times; in that chunk the natural ground (QcWorldGenerator::
    isNaturalGround, end stone) with two cells above that are no full blocks nearest to the origin,
    else a small island (QcEndGateways::island) at height QcEndGateways::height; the tallest full
    block within tallestReach of it, exitAbove higher, gets the far gateway in its frame
    (QcEndGateways::frame), which leads back. Who goes through arrives on the tallest full block
    that is not of its frame within arrivalReach of the far gateway, below two over it, and a player
    gets the criterion QcAdvancementTrigger::EnteredBlock. */
class QcServerGateways
{
public:
    /*! Ticks one who went through may not use a gateway, and ticks a gateway takes no one after
        it took someone (the role model's portal cooldown of 300 and the gateway's 40).
        \qcshared */
    static constexpr int entityRestTicks = 300;
    static constexpr int gatewayRestTicks = 40;
    /*! The search for a far end: its start out from the origin, its step and the most steps
        each way (the role model's 1024, 16 and 16). \qcshared */
    static constexpr double searchDistance = 1024.0;
    static constexpr double searchStep = 16.0;
    static constexpr int searchSteps = 16;
    /*! The lowest height a far end's ground may lie at (the role model's 30). */
    static constexpr int lowestGround = 30;
    /*! How far round its ground the far gateway looks for the tallest block, and how high above
        it it stands (the role model's 16 and 10). \qcshared */
    static constexpr int tallestReach = 16;
    static constexpr int exitAbove = 10;
    /*! How far round a gateway who comes through it looks for ground (the role model's 5). */
    static constexpr int arrivalReach = 5;
    /*! How near a body must come to a gateway's cell to go through: touching counts, so that a
        player in the corner beside the frame can step in (the role model needs a jump or a
        pearl there). */
    static constexpr double touchMargin = 0.05;
    /*! The size of the box of an item or a projectile. */
    static constexpr double smallSize = 0.25;

    QcServerGateways(QcServerState &state, QcServerBlocks &blocks);

    /*! Carries those in gateways of the current dimension to their far ends. */
    void tick();
    /*! Returns the far end of the gateway at \a gateway, found or made now; none when no gateway
        stands there. */
    std::optional<QcBlockPos> exitOf(QcBlockPos gateway);
    /*! Returns where one who goes through a gateway whose far end is \a exit arrives: his feet in
        the middle of the cell; loads the chunks round \a exit first. */
    [[nodiscard]] QcVec3 arrivalAt(QcBlockPos exit);

private:
    // A gateway that a body `width` wide and `height` tall with its feet at `position` touches;
    // none for none.
    [[nodiscard]] std::optional<QcBlockPos> gatewayAt(const QcVec3 &position, double width, double height) const;
    // The first gateway in the layer `y` of the box from `low` to `high`, x before z; none for none.
    [[nodiscard]] std::optional<QcBlockPos> gatewayInLayer(int y, QcBlockPos low, QcBlockPos high) const;
    // The definition of the gateway at `cell`; null for none.
    [[nodiscard]] const QcGatewayDefinition *definitionAt(QcBlockPos cell) const;
    // Whether `id` may go through `gateway` now.
    [[nodiscard]] bool mayPass(quint32 id, QcBlockPos gateway) const;
    // Notes that `id` went through `gateway`.
    void passed(quint32 id, QcBlockPos gateway);
    // Where `id` arrives through `gateway`, noted as passed; none when it may not pass.
    std::optional<QcVec3> passage(quint32 id, QcBlockPos gateway);
    // A creature, item or projectile found in a gateway.
    struct Entering
    {
        QcEntityKind kind = QcEntityKind::Item;
        quint32 id = 0;
        QcBlockPos gateway;
    };

    void carryPlayers();
    // Carries the creatures, items and projectiles in gateways: all found first, then each
    // through by its id (a far end that loads chunks adds to their lists, decision E-1555).
    void carryEntities();
    // The creatures (but those that stay, QcEntityTravel::staysBehind), items and flying
    // projectiles in gateways.
    [[nodiscard]] QList<Entering> enteringEntities() const;
    // Puts the one of `entering` at `arrival`, if it is still there.
    void place(const Entering &entering, const QcVec3 &arrival);
    // Where the far end of `gateway` lies before it is built: the role model's tentative point.
    QcVec3 tentativeExit(QcBlockPos gateway);
    // Whether the chunk at `point` holds no block at all.
    bool emptyAt(const QcVec3 &point);
    // The natural ground nearest to the origin in `chunk` with room above it; none for none.
    [[nodiscard]] std::optional<QcBlockPos> groundIn(const QcChunk &chunk) const;
    // The natural ground with room above it nearest to the origin in the column `x`, `z` (inside
    // the chunk) of `chunk`, the lowest of equals; none for none.
    [[nodiscard]] std::optional<QcBlockPos> groundInColumn(const QcChunk &chunk, int x, int z) const;
    // The squared distance of the middle of `cell` from the origin.
    [[nodiscard]] static double originDistance(QcBlockPos cell);
    // The tallest full block that is not `skipped` within `reach` of `from`, from its height
    // down, the column of `from` left out; `from` itself for none (the role model's
    // findTallestBlock).
    [[nodiscard]] QcBlockPos tallest(QcBlockPos from, int reach, std::optional<QcBlockId> skipped) const;
    // The highest full block that is not `skipped` in the column of `top`, from its height down to
    // above `floor`; none for none.
    [[nodiscard]] std::optional<QcBlockPos> fullBelow(QcBlockPos top, int floor, std::optional<QcBlockId> skipped) const;
    // Loads the chunks within `reach` of `centre` sideways.
    void loadAround(QcBlockPos centre, int reach);
    // Whether the cell holds a full block.
    [[nodiscard]] bool full(QcBlockPos cell) const;
    // Sets `blocks` and tells the clients.
    void build(const QList<QcPlacedBlock> &blocks);

    QcServerState &m_state;
    QcServerBlocks &m_blocks;
    // NOLINT(qc-member-access): cooldowns changed only through passed() and read through mayPass().
    QHash<quint32, quint64> m_resting;
    // NOLINT(qc-member-access): changed only through passed() and read through mayPass().
    QHash<QcBlockPos, quint64> m_cooling;
};
