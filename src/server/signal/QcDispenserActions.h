// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/geometry/QcBlockFace.h"
#include "common/inventory/QcEquipment.h"
#include "common/inventory/QcItemStack.h"
#include "server/machines/QcInventoryAccess.h"

#include <QList>

#include <functional>

class QcServerBlocks;
class QcServerSounds;
class QcSignalTable;
struct QcServerClient;
class QcServerState;

/*! \brief What Signal Dispensers and droppers do when their delay ends (decision E-345).

    Each picks one of its non-empty slots at random, from a generator seeded with the world's
    seed, the tick and its contents (so the same world plays the same, wherever and however the
    dispenser stands). A dropper facing a container puts the item into it like a hopper (all
    droppers of a step together, QcInventoryAccess::resolve), otherwise it throws it. A dispenser
    uses the item by its \c {dispense} action from the data (pour or take a liquid, put armour on
    a player or armour stand in front, light fire in front with flint and steel, shoot ammunition
    as its projectile, decision E-621; harvest a full hive with shears or a bottle, decision
    E-1283) and throws it out when the action fails (flint and steel stays) or the item has none,
    also in front of a container. Seeds are thrown, never planted: they plant themselves on
    farmland (decision E-294). Actions of one step that need the same cell all fail (no order
    decides). */
class QcDispenserActions
{
public:
    /*! Speed of a thrown item along the facing and, sideways, upwards (m/s). \qcshared */
    static constexpr double throwSpeed = 4.0;
    static constexpr double throwLift = 2.0;
    /*! Speed (m/s) of a shot projectile (the reference's 1.1 blocks a tick) and how far in front
        of the dispenser's middle it starts (just outside the front face). \qcshared */
    static constexpr double shotSpeed = 22.0;
    static constexpr double shotOffset = 0.7;

    /*! Puts the new equipment on a player. */
    using EquipPlayer = std::function<void(QcServerClient &, const QcEquipment &)>;
    /*! Lights fire at a position like flint and steel (QcFireIgnition::strike); false when
        nothing caught. */
    using Ignite = std::function<bool(QcBlockPos)>;
    /*! Harvests the full hive at a position with a tool (QcHiveHarvest::dispense); returns what
        it gave, empty when it harvested nothing. */
    using HarvestHive = std::function<QList<QcItemStack>(QcBlockPos, const QcItemStack &)>;

    QcDispenserActions(QcServerState &state, QcServerBlocks &blocks, QcServerSounds &sounds, const QcSignalTable &table);

    /*! Sets \a equip, called with the player and the new equipment when a dispenser puts armour
        on a player. */
    void setEquipPlayer(EquipPlayer equip) { m_equipPlayer = std::move(equip); }
    /*! Sets \a ignite, with which a dispenser lights fire with flint and steel. */
    void setIgnite(Ignite ignite) { m_ignite = std::move(ignite); }
    /*! Sets \a harvest, with which a dispenser with shears or a glass bottle harvests a full hive
        in front of it (decision E-1283). */
    void setHarvestHive(HarvestHive harvest) { m_harvestHive = std::move(harvest); }
    /*! Fires the dispensers at \a positions together; returns the work done. */
    qsizetype fire(const QList<QcBlockPos> &positions);

private:
    struct Shot
    {
        QcBlockPos dispenser;
        QcBlockFace facing = QcBlockFace::North;
        int slot = -1;
        QcItemStack unit;
    };

    // The shot of one dispenser, or nothing when it is empty or no dispenser.
    [[nodiscard]] std::optional<Shot> aim(QcBlockPos pos) const;
    // Droppers put their items into containers in front; returns the other shots.
    QList<Shot> insertDropped(const QList<Shot> &shots, QcInventoryAccess &access);
    // The filled item an empty one becomes when it takes `liquid`, or empty.
    QString filledBucket(QcItemId empty, QcBlockId liquid) const;
    // Applies the shots whose action needs a cell; returns those that fall back to throwing.
    QList<Shot> use(const QList<Shot> &shots, QcInventoryAccess &access);
    bool useOne(const Shot &shot, QcInventoryAccess &access);
    bool placeLiquid(const Shot &shot, QcInventoryAccess &access);
    bool scoopLiquid(const Shot &shot, QcInventoryAccess &access);
    bool equip(const Shot &shot, QcInventoryAccess &access);
    // Flint and steel lights the cell in front and wears by one (it breaks when used up).
    bool ignite(const Shot &shot, QcInventoryAccess &access);
    // Shears or a bottle harvest a full hive in front (decision E-1283): the bottle becomes a honey
    // bottle, the shears wear and the combs drop at the hive. False when nothing was harvested.
    bool harvestHive(const Shot &shot, QcInventoryAccess &access);
    // The tool of the shot wears by one in its slot (it breaks when used up).
    void wear(const Shot &shot, QcInventoryAccess &access);
    // Ammunition flies out as its projectile (decision E-621); false at the projectile limit.
    bool shoot(const Shot &shot, QcInventoryAccess &access);
    void throwItem(const Shot &shot, QcInventoryAccess &access);
    // The empty or filled item `name` takes the place of one unit in the dispenser's slot; what does
    // not fit is thrown out.
    void exchange(const Shot &shot, const QString &name, QcInventoryAccess &access);

    QcServerState &m_state;
    QcServerBlocks &m_blocks;
    QcServerSounds &m_sounds;
    const QcSignalTable &m_table;
    EquipPlayer m_equipPlayer;
    Ignite m_ignite;
    HarvestHive m_harvestHive;
};
