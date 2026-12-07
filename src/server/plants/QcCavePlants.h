// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/content/worldgen/QcCaveBiomeDefinition.h"
#include "common/geometry/QcBlockPos.h"

#include <QHash>
#include <QRandomGenerator>

class QcServerBlocks;
class QcServerSounds;
class QcServerState;
struct QcServerClient;

/*! \brief The plants of the lush caves on the server (decisions E-1498, E-1499), as in the role
    model: bone meal on moss spreads a patch of moss with its plants, on cave vines grows glow
    berries, under rooted dirt hanging roots, a small dripleaf becomes a big one and a big one
    grows a block; glow berries are picked by using the vine; the leaf of a big dripleaf tips
    under a player standing on it and rises again. */
class QcCavePlants
{
public:
    /*! The ticks a dripleaf's leaf stays in each tilt before the next (the role model's 10, 10 and
        100: unstable, partial, full; then it rises again). \qcshared */
    static constexpr int unstableTicks = 10;
    static constexpr int partialTicks = 10;
    static constexpr int fullTicks = 100;
    /*! The chance that a column of a moss patch grown by bone meal gets a plant (the role model's
        0.6). */
    static constexpr double patchPlantChance = 0.6;
    /*! The tallest and shortest big dripleaf a small one grows into (the role model's 2 to 5).
        \qcshared */
    static constexpr int dripleafMin = 2;
    static constexpr int dripleafMax = 5;

    QcCavePlants(QcServerState &state, QcServerBlocks &blocks, QcServerSounds &sounds);

    /*! Bone meal on the block \a target with the data \a block, whose \c {cavePlant.boneMeal}
        has a rule. Returns whether it grew anything (else the bone meal stays). */
    bool fertilize(QcBlockPos target, const QcBlockDefinition &block);
    /*! \a client picks the block at \a target if it \c {picks} (glow berries off a vine). Returns
        whether it did. */
    bool pick(QcServerClient &client, QcBlockPos target);
    /*! One game tick of the dripleaves: a leaf with a player standing on it starts to tip, the
        tipping ones go on. */
    void tick();

private:
    // Bone meal rules (QcBoneMealDefinition::Rule).
    bool spreadPatch(QcBlockPos target, const QcBoneMealDefinition &boneMeal);
    bool growBelow(QcBlockPos target, const QcBoneMealDefinition &boneMeal);
    bool growSmallDripleaf(QcBlockPos target, const QcBoneMealDefinition &boneMeal);
    bool growBigDripleaf(QcBlockPos target, const QcBlockDefinition &head);
    // Glow lichen grows a side (QcMultifaceRules::spread, decision E-1535).
    bool spreadFaces(QcBlockPos target);
    // One column of a moss patch at x, z around `origin`: the floor within reach turns into the
    // cover and may get a plant from `plants` (the role model's vegetation patch).
    bool patchColumn(QcBlockPos origin, int dx, int dz, const QcCaveCover &cover);
    // Builds a big dripleaf `height` blocks tall with the head `head` facing `facing` at `base`.
    void buildDripleaf(QcBlockPos base, int height, QcBlockId head, const QString &facing);
    // Whether a dripleaf may grow into `pos` (air or water).
    [[nodiscard]] bool roomAt(QcBlockPos pos) const;
    // Whether `pos` holds a state of the same block as `block`.
    [[nodiscard]] bool sameAt(QcBlockPos pos, QcBlockId block) const;
    // Starts the tilt of the leaves players stand on, and moves the tilting ones on.
    void startTilts();
    void setTilt(QcBlockPos pos, QcBlockId head, const QString &tilt, int ticks);

    QcServerState &m_state;
    QcServerBlocks &m_blocks;
    QcServerSounds &m_sounds;
    // The leaves that tip and the ticks left in their tilt.
    QHash<QcBlockPos, int> m_tilting;
};
