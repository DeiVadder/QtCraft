// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/items/QcItemDefinition.h"
#include "common/geometry/QcBlockFace.h"
#include "server/items/QcItemEntityManager.h"
#include "server/plants/QcCavePlants.h"
#include "server/plants/QcVegetationSpread.h"

#include <QHash>
#include <QSet>

class QcServerBlocks;
class QcServerInventory;
class QcServerSounds;
struct QcServerClient;
class QcServerState;

/*! \brief Plants in the server tick: growing saplings and decaying leaves (QcPlantManager),
    random ticks of plants that grow upwards like sugar cane, of crops and soil (QcPlantGrowth),
    items that plant themselves (despawning saplings, seeds lying on free soil; decision E-294),
    and players tilling soil with a hoe (decision E-290), making paths with a shovel (decision
    E-406), bone meal on crops and saplings (decision E-426) and carving pumpkins with shears
    (decision E-472). */
class QcServerPlants
{
public:
    /*! Seeds (items placing a crop with \c {plantChance}) plant themselves once every this many
        ticks with that chance when they lie on soil with air above (decision E-294). */
    static constexpr int seedCheckTicks = 20;
    /*! Stages bone meal makes a crop grow, drawn evenly (the reference's 2 to 5). \qcshared */
    static constexpr int fertilizeStagesMin = 2;
    static constexpr int fertilizeStagesMax = 5;
    /*! Blocks bone meal adds to a plant that grows in a column, drawn evenly. \qcshared */
    static constexpr int fertilizeColumnMin = 1;
    static constexpr int fertilizeColumnMax = 3;

    QcServerPlants(QcServerState &state, QcServerSounds &sounds, QcServerBlocks &blocks, QcServerInventory &inventory);

    /*! Growing saplings, decaying leaves and random ticks (unless the game rule randomTicks is
        off). */
    void tick();
    /*! Items in the item phase of a tick: \a despawned saplings and, every seedCheckTicks, resting
        seeds plant themselves. */
    void plantItems(const QList<QcItemEntity> &despawned);
    /*! Tills the block \a target that \a client clicked on \a face when the \a held item \c {tills}
        and the block has \c {tillsInto}, on any face but the bottom, with air above, within reach.
        Returns \c false when the click is no tilling (then other uses of the item may follow). */
    bool till(QcServerClient &client, QcBlockPos target, QcBlockFace face, const QcItemDefinition *held);
    /*! Flattens the block \a target that \a client clicked on \a face into a path when the \a held
        item \c {flattens} and the block has \c {flattensInto} (decision E-406): only on its top
        face, with air above, within reach. Returns \c false when the click is no flattening. */
    bool flatten(QcServerClient &client, QcBlockPos target, QcBlockFace face, const QcItemDefinition *held);
    /*! Carves the block \a target that \a client clicked on \a face when the \a held item
        \c {carves} (shears) and the block has \c {carvesInto} (a pumpkin, decision E-472): the
        carved block faces the clicked side (on the top or bottom: the player), its \c {carveDrop}
        falls out of the clicked face and the shears wear by one. Returns \c false when the click is
        no carving. */
    bool carve(QcServerClient &client, QcBlockPos target, QcBlockFace face, const QcItemDefinition *held);
    /*! Strips the block \a target that \a client clicked when the \a held item \c {strips} (an
        axe) and the block has \c {strippedInto} (a log, decision E-753): the new block keeps the
        state properties both have (the axis), drops nothing, and the axe wears by one. Returns
        \c false when the click is no stripping. */
    bool strip(QcServerClient &client, QcBlockPos target, const QcItemDefinition *held);
    /*! Uses the \a held bone meal (an item that \c {fertilizes}, decision E-426) of \a client on
        the clicked block \a target within reach: a crop that is not ripe grows
        fertilizeStagesMin..Max stages at once, a sapling grows into its tree on the next tick
        with QcItemDefinition::fertilizeSaplingChance, a block that \c {growsVegetation} with air
        above grows the biome's grass and flowers around it (QcVegetationSpread, decision E-814),
        a block that is \c {overgrownBy} a neighbour turns into it and a plant whose \c {growth}
        takes bone meal adds fertilizeColumnMin..Max blocks (decision E-1044);
        each takes one item (not in creative mode). Returns \c false for other blocks (then other
        uses of the item may follow). */
    bool fertilize(QcServerClient &client, QcBlockPos target, const QcItemDefinition *held);
    /*! \a client picks the block \a target that \c {picks} (glow berries, decision E-1498).
        Returns whether it did. */
    bool pick(QcServerClient &client, QcBlockPos target) { return m_cave.pick(client, target); }
    /*! Grows the crop at \a pos by up to \a stages stages (not beyond ripe). Returns \c false
        when it is no crop or ripe already. */
    bool growCrop(QcBlockPos pos, int stages);

private:
    // Puts a despawning sapling item into the ground when there is room.
    void tryPlant(const QcItemEntity &item);
    // Lets resting seed items on free soil plant one of their stack.
    void plantSeeds();
    // Where a resting seed item plants this check: its own cell or a free one around it (each
    // rolling the chance), none of the cells already `planned`.
    std::optional<QcBlockPos> seedTarget(const QcItemEntity &item, QcBlockId crop, const QSet<QcBlockPos> &planned);
    // Bone meal on the block `clicked` (with the definition `block`) at `target`: false when
    // nothing grows.
    bool applyBoneMeal(QcBlockPos target, QcBlockId clicked, const QcBlockDefinition &block);
    // Bone meal on the sapling `clicked` at `target`: false for a fungus off its own nylium.
    bool fertilizeSapling(QcBlockPos target, QcBlockId clicked, const QcSaplingDefinition &sapling);
    // Bone meal on a block that grows vegetation: false without air above it.
    bool growVegetation(QcBlockPos target);
    // Bone meal on a block that is `overgrownBy` others: false with none of them around it.
    bool overgrow(QcBlockPos target, const QcBlockDefinition &block);
    // Bone meal on a plant that grows in a column: false when its tip cannot grow.
    bool growColumn(QcBlockPos target);
    // Bone meal on a block with the state `amount` (pink petals, decision E-1492): one more, a
    // full one drops one of its items.
    bool growAmount(QcBlockPos target, QcBlockId block);
    // Soil at `ground` with air above where `crop` may stand.
    bool isFreeSoil(QcBlockPos ground, QcBlockId crop) const;

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcServerBlocks &m_blocks;
    QcServerInventory &m_inventory;
    // Crop each self-planting seed item places.
    QHash<QcItemId, QcBlockId> m_seedCrops;
    QcVegetationSpread m_vegetation;
    QcCavePlants m_cave;
};
