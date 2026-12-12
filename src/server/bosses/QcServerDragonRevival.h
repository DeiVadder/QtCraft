// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcCreatureKindId.h"
#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcVec3.h"
#include "server/bosses/QcDragonFight.h"

#include <QList>

#include <optional>

class QcServerBlocks;
struct QcCreature;
class QcServerDragonFight;
class QcServerExplosions;
class QcServerState;
struct QcBossArena;
struct QcDragonDefinition;

/*! \brief The revival of a beaten shade dragon (decision E-1380; the role model's respawn of the
    ender dragon), part of QcServerDragons, in the current dimension.

    When a crystal was placed (QcDragonFight::askRevival) in a beaten fight without a revival,
    and a crystal touches each of the four cells beside the exit portal
    (QcBossArena::revivalCells), those four begin it: the exit portal closes and the stages of
    QcRevivalStage run, saved in fight.json (QcDragonFight::Revival), only while players are in
    the dimension and the arena is loaded (the role model ticks it only with players near):
    \list
    \li Start: the four turn their beams to the middle, 128 over the origin (one tick).
    \li Preparing the pillars: preparingTicks.
    \li Summoning the pillars: every pillarTicks the four turn their beams to the top of the next
        pillar and one tick before the next turn its blocks are rebuilt
        (QcWorldGenerator::bossPillar) with a blast of pillarBlastPower on its top that breaks
        blocks and destroys a crystal still standing there; a fresh one comes onto it, untouchable
        (QcCreature::invulnerable) until the dragon comes.
    \li Summoning the dragon: the beams to the middle again; after summonTicks the four vanish
        in blasts of crystalBlastPower that break nothing, the pillars' crystals can be hurt
        again, a new dragon comes over the origin as the fight's dragon and every player within
        noticeReach of the origin sees it summoned (QcAdvancementTrigger::EntitySummoned).
    \endlist
    If one of the four is gone in between (destroyed), the revival ends and the portal opens
    again (the role model keeps it closed); the rebuilt pillars and their crystals stay. The
    beams reach the clients as QcCreature::beamTarget of each crystal: the four point at
    beamTarget(), the new pillars' crystals at beamMiddle. */
class QcServerDragonRevival
{
public:
    /*! The ticks of the stages (the role model's 100, 40 per pillar and 100). \qcshared */
    static constexpr int preparingTicks = 100;
    static constexpr int pillarTicks = 40;
    static constexpr int summonTicks = 100;
    /*! The power of the blast on a rebuilt pillar's top and of each of the four crystals at the
        end (the role model's 5 and 6). \qcshared */
    static constexpr double pillarBlastPower = 5.0;
    static constexpr double crystalBlastPower = 6.0;
    /*! Where the beams meet over the origin (the role model's 0, 128, 0). */
    static constexpr QcBlockPos beamMiddle{0, 128, 0};
    /*! How far from the origin players see the new dragon summoned (the role model's 192 of the
        boss bar). */
    static constexpr double noticeReach = 192.0;

    QcServerDragonRevival(QcServerState &state, QcServerBlocks &blocks, QcServerExplosions &explosions, QcServerDragonFight &fight);

    /*! Begins a revival when one is due and runs the one under way for a tick. */
    void tick();
    /*! Returns where the beams of the four crystals point now (over the origin, or the top of
        the pillar summoned); none without a revival. */
    [[nodiscard]] std::optional<QcBlockPos> beamTarget();

private:
    // The fight's dragon data and arena; null or none without a boss or an arena here.
    [[nodiscard]] const QcDragonDefinition *dragon() const;
    // The four crystals touching the revival cells of `arena`, by their persistent ids; none
    // unless every cell has one.
    [[nodiscard]] std::optional<QList<quint64>> crystalsOnPortal(const QcBossArena &arena, const QcDragonDefinition &dragon) const;
    void begin(const QcBossArena &arena, const QList<quint64> &crystals);
    // Whether every crystal that called the revival is still there.
    [[nodiscard]] bool crystalsStand(const QcDragonFight::Revival &revival) const;
    // Turns the beams of the crystals of `revival` and keeps its pillar crystals untouchable.
    void aim(const QcDragonFight::Revival &revival);
    // Ends the beams of the crystals of `revival` and lets its pillar crystals be hurt again.
    void release(const QcDragonFight::Revival &revival);
    // Points the beam of `crystal` at `target` (none for none); clients hear of a change.
    void setBeam(QcCreature &crystal, std::optional<QcBlockPos> target);
    void abort(const QcBossArena &arena);
    // One tick of the stage under way; the ticks in the stage after it.
    void step(const QcBossArena &arena, const QcDragonDefinition &dragon);
    void summonPillar(const QcBossArena &arena, const QcDragonDefinition &dragon, int ticks);
    void rebuildPillar(const QcBossArena &arena, const QcDragonDefinition &dragon, int index);
    // Destroys the crystals of kind `crystal` still standing at `feet` as by the blast at
    // `centre`.
    void destroyOldCrystals(QcCreatureKindId crystal, const QcVec3 &feet, const QcVec3 &centre);
    void summonDragon(int ticks);
    // The end: the four vanish in blasts, the new dragon comes.
    void finish();

    QcServerState &m_state;
    QcServerBlocks &m_blocks;
    QcServerExplosions &m_explosions;
    QcServerDragonFight &m_fight;
};
