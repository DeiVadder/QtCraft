// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/content/items/QcItemDefinition.h"
#include "common/gameplay/QcAdventureRules.h"
#include "common/protocol/QcMessages.h"
#include "server/dimensions/QcServerAnchors.h"

class QcBlockScreens;
class QcFireIgnition;
class QcPlayerHealth;
class QcServerAnimals;
class QcServerBlocks;
class QcServerBoats;
class QcServerCircuits;
class QcServerCrafting;
class QcServerExplosions;
class QcServerGolems;
class QcServerInventory;
class QcServerKitchen;
class QcServerMinecarts;
class QcServerPlants;
class QcServerPortals;
class QcServerSounds;
class QcServerStands;
struct QcServerWorkstations;
struct QcServerClient;
class QcServerState;

/*! \brief What players do to the world: mining blocks, using blocks and items (opening machines,
    toggling doors, switching levers, tilling, carving, lighting fire, placing blocks and
    building golems from them, scooping liquids) and using creatures (feeding, repairing golems,
    catching). */
class QcServerInteraction
{
public:
    /*! Ticks of slack (of 50 ms) when checking a client's claim that a block is broken (network
        jitter); at a slower tick rate the latest tick's real time counts as slack too, since the
        players' time only moves with the ticks (decision E-249). */
    static constexpr int miningToleranceTicks = 2;

    /*! \brief The parts of the server an interaction may hand on to. \qcfields */
    struct Parts
    {
        QcServerSounds &sounds;
        QcServerBlocks &blocks;
        QcServerInventory &inventory;
        QcServerCrafting &crafting;
        QcBlockScreens &screens;
        QcServerStands &stands;
        QcServerMinecarts &minecarts;
        QcServerBoats &boats;
        QcServerAnimals &animals;
        QcServerPlants &plants;
        QcPlayerHealth &health;
        QcServerCircuits &circuits;
        QcFireIgnition &ignition;
        QcServerPortals &portals;
        QcServerGolems &golems;
        QcServerKitchen &kitchen;
        QcServerWorkstations &workstations;
        QcServerExplosions &explosions;
    };

    QcServerInteraction(QcServerState &state, const Parts &parts);

    /*! Handles the claim of \a client that it broke the block at \a pos. */
    void finishMining(QcServerClient &client, QcBlockPos pos);
    /*! Returns the factor of the mining speed of \a client in \a state now: haste and mining
        fatigue (decision E-992) and, with the eyes under water, the slowdown that aqua affinity
        takes away (decision E-1473). */
    [[nodiscard]] static double miningFactor(const QcServerState &state, const QcServerClient &client);
    /*! Handles a use of the held item of \a client (\a message). */
    void useItem(QcServerClient &client, const QcMsg::UseItem &message);
    /*! \a client begins to mine \a target: a block that hops (the shade egg, decision E-1382)
        hops away instead, except in creative mode. Returns whether it did. */
    bool hitBlock(QcServerClient &client, QcBlockPos target);
    /*! Handles a use of \a client on the entity \a entityId. */
    void useEntity(QcServerClient &client, quint32 entityId);
    /*! While a player mines, the arm swings again every swing length (QcSwingSpeed of their status
        effects, decision E-881; simulated ticks only), in step with their own client's loop. */
    void swingWhileMining();
    /*! Returns the soul anchors and the beds that explode (decisions E-1112, E-1113). */
    QcServerAnchors &anchors() { return m_anchors; }

private:
    // The held item and the creature kind of a use on a creature, read before the use changes them,
    // for the adventure guide (decision E-923); empty when either is missing.
    struct UseOnEntity
    {
        QString item;
        QString entity;
    };
    UseOnEntity useOnEntity(const QcServerClient &client, quint32 entityId) const;
    // Fills a bottle or scoops with a bucket at `target`; a refusal sends the block and the
    // inventory again (the client may have predicted it). Whether it happened.
    bool takeLiquid(QcServerClient &client, QcBlockPos target, const QcItemDefinition &held);
    // Reports a use that did something to the adventure guide: on a creature, or of `held` on the
    // block `clicked` (read before the use changed it).
    void noteUse(QcServerClient &client, const UseOnEntity &use);
    void noteUse(QcServerClient &client, const QcItemDefinition *held, std::optional<QcBlockId> clicked);
    // Whether the player's mode lets the held item do `action` to the block at `pos` (adventure
    // allow-lists, decision E-735); false where no block is loaded.
    bool permits(const QcServerClient &client, QcAdventureRules::Action action, QcBlockPos pos) const;
    // Opens a machine, chest or crafting table, toggles a door, switches a lever, button or repeater,
    // eats cake or cooks on a campfire at `target`; false when the click is not such a use.
    bool useClickedBlock(QcServerClient &client, QcBlockPos target);
    // Opens the screen of the machine, storage, crafting table or workstation `clickedBlock` at
    // `target`; false when it has none or `client` does not reach it.
    bool openScreen(QcServerClient &client, QcBlockPos target, QcBlockId clickedBlock);
    // Lets the block `target` hop away if it hops and `client` reaches it; returns whether it hops.
    bool hop(const QcServerClient &client, QcBlockPos target);
    // Empties a liquid source into the held scooping item; false when nothing was taken.
    bool scoopLiquid(QcServerClient &client, QcBlockPos pos);
    // Fills a held glass bottle from the liquid at `pos`; the liquid stays.
    bool fillBottle(QcServerClient &client, QcBlockPos pos);
    void placeHeld(QcServerClient &client, const QcMsg::UseItem &message, const QcItemDefinition *held);
    // Whether the block may be placed: saplings need suitable ground, chests and machines room in
    // their manager and nobody may end up inside it.
    bool mayPlace(QcServerClient &client, QcBlockId state, QcBlockId placed, QcBlockPos target) const;
    void applyPlacement(QcServerClient &client, const QcItemDefinition &held, QcBlockId state, QcBlockPos target);
    // Resends the true blocks of a refused placement and the inventory.
    void rejectPlacement(QcServerClient &client, QcBlockPos target);

    QcServerState &m_state;
    // NOLINT(qc-member-access): references to the server's subsystems, which cannot be reassigned.
    Parts m_parts;
    QcServerAnchors m_anchors;
};
