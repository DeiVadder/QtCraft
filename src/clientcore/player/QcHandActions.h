// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/player/QcClientSpyglass.h"
#include "clientcore/session/QcClientLauncher.h"
#include "clientcore/sound/QcSoundCue.h"
#include "common/gameplay/QcAdventureRules.h"
#include "common/geometry/QcAabb.h"
#include "common/geometry/QcBlockPos.h"
#include "common/physics/QcRaycast.h"
#include "common/protocol/QcMessages.h"

#include <QList>
#include <QString>

#include <functional>
#include <optional>

class QcClientEntities;
class QcClientGameMode;
class QcClientInventory;
class QcClientVitals;
class QcClientWorld;
class QcContentRegistry;
class QcPrediction;

/*! \brief What the local player's hand does: the block and the entity under the crosshair, mining
    the targeted block (survival progress and hit sounds, instant breaking in creative mode), using
    the held item on a block, an entity or itself, drawing and releasing a launcher
    (QcClientLauncher), raising and lowering a spyglass (QcClientSpyglass) and attacking.

    Sends its requests through the sender; the server decides and answers. The blocks a break or
    a placement is expected to set (QcBlockForecast) go to the predictor first, which shows them
    at once and numbers the request (decision E-853). What an action means for the arm and the
    screens it returns as a HandEffect, which the session applies. */
class QcHandActions
{
public:
    /*! Sends a request to the server. */
    using Sender = std::function<void(const QcMessage &message)>;
    /*! Plays a sound. */
    using Cue = std::function<void(const QcSoundCue &cue)>;
    /*! Shows the blocks an action is expected to set and returns the number the request carries
        (QcMsg::FinishMining::sequence, QcMsg::UseItem::sequence); 0 when nothing is predicted. */
    using Predictor = std::function<quint32(const QList<QcMsg::BlockUpdate> &blocks)>;

    /*! Mining strikes make a sound every this many ticks. */
    static constexpr int miningHitTicks = 4;
    /*! Melee reach of the player. */
    static constexpr double attackReach = 4.0;
    /*! While the use button is held, the use repeats every this many ticks (decision E-885). */
    static constexpr int useRepeatTicks = 4;

    /*! \brief What an action did beyond its requests, for the session to apply after them. */
    enum class HandEffect
    {
        /*! Nothing was done. */
        None,
        /*! Done without a visible effect (a launcher draws). */
        Handled,
        /*! The arm swings (a strike, a throw, a block broken at once). */
        Swing,
        /*! The arm makes the use motion. */
        Use,
        /*! Use motion; the player used a block, so a machine screen it opens shows again. */
        UsedBlock,
        /*! Use motion; the player used an entity, so a machine or trading screen it opens shows
            again. */
        UsedEntity,
        /*! Nothing was done because the mode forbids it (adventure allow-lists, decision E-735);
            the HUD says so. */
        Refused,
        /*! Use motion; the held firework rocket pushes the glide (decision E-1342): the session
            fires it in its tick core's next input (QcSessionCommand::FireRocket). */
        Rocket,
    };

    /*! \brief What the hand reads of the session: the predicted player, its items and the entity
        mirror.

        The session declares them before the hand, so they outlive it. */
    struct View
    {
        /*! The predicted player. */
        const QcPrediction &prediction;
        /*! The player's items. */
        const QcClientInventory &inventory;
        /*! The entity mirror. */
        const QcClientEntities &entities;
        /*! The player's health and status effects. */
        const QcClientVitals &vitals;
    };

    /*! \a view: what the hand reads of the player and the world; \a gameMode: the rules and the
        instant breaking of creative mode; \a send: how requests reach the server; \a cue: where
        the mining sounds go; \a predict: where predicted blocks go (all the session's, never
        empty). */
    QcHandActions(const View &view, QcClientGameMode &gameMode, Sender send, Cue cue, Predictor predict);

    /*! Returns the name of the dimension the player is in (where portal frames take inserts). */
    const QString &dimension() const { return m_dimension; }
    /*! The player is in the dimension named \a name (the session sets it before aiming). */
    void setDimension(const QString &name) { m_dimension = name; }

    /*! Returns the block the player looks at (within reach); nothing without one. */
    const std::optional<QcRaycastHit> &target() const { return m_target; }
    /*! Returns the entity under the crosshair when it is closer than the targeted block; nothing
        without one. */
    std::optional<quint32> targetEntity() const { return m_targetEntity; }
    /*! Aims again in \a world (blocks of \a content) from the predicted eye along the intent;
        clearTarget() while there is no world. */
    void refreshTarget(const QcClientWorld &world, const QcContentRegistry &content);
    /*! Forgets the targeted block. */
    void clearTarget() { m_target.reset(); }

    /*! While \a mining, the targeted block is mined; progress runs from 0 to 1 and resets on
        target change. Releasing ends the pace of held instant breaking, so the next press breaks
        at once. */
    void setMining(bool mining);
    /*! Returns whether mining is requested (setMining()). */
    bool miningRequested() const { return m_miningRequested; }
    /*! Returns the progress of the mining, 0 to 1. */
    double miningProgress() const { return m_miningProgress; }
    /*! Returns whether a block is being mined (survival) right now. */
    bool isMining() const { return m_miningPos.has_value(); }
    /*! Once per tick after the prediction: aims again and advances or changes the mining in
        \a world with \a content. Returns Swing when a block broke at once (creative mode),
        Refused while the mode forbids mining the aimed block (adventure mode: no mining at all,
        no cracks or sounds). */
    HandEffect updateMining(const QcClientWorld &world, const QcContentRegistry &content);
    /*! The mining button was just pressed: in creative mode the aimed block of \a world (blocks
        of \a content) breaks now instead of at the next tick, at the pace of updateMining
        (decision E-853). Returns Swing when it broke. */
    HandEffect strike(const QcClientWorld &world, const QcContentRegistry &content);

    /*! Once per tick: the launcher's draw (items of \a content) and the cooldowns of throwing
        (\a serverTicks per tick). A draw whose launcher left the hand is cancelled, also towards
        the core, which slows the player while a draw runs (decision E-986). */
    void tickLauncher(const QcContentRegistry &content, double serverTicks);
    /*! A draw ends without the player's word: the server refused it or the player died. The
        button may stay held; only a new press draws again. */
    void dropDraw();
    /*! Returns the progress of the drawn launcher \a alpha into the tick, negative when none is
        drawn. */
    double drawProgress(double alpha) const { return m_launcher.progress(alpha); }
    /*! Returns whether the player looks through a spyglass (decision E-1529). */
    bool scoping() const { return spyglass().raised(); }
    /*! Returns the factor of the spyglass on the field of view (1 without one). */
    double zoom() const { return spyglass().zoom(); }

    /*! Uses the held item on the targeted entity, the block face or itself, in \a world with
        \a content. Returns None when nothing was used, Refused when the mode forbids the item to
        act on the block (food is eaten instead). */
    HandEffect use(const QcClientWorld &world, const QcContentRegistry &content);
    /*! The use button was pressed (after its first use()): from now on tickUse repeats the use
        until endUse (decision E-885). */
    void holdUse();
    /*! Returns whether the use button is held (holdUse()). */
    bool useHeld() const { return m_useHeld; }
    /*! Once per tick after the aim, in \a world with \a content: while the use button is held
        and no mining is wanted, uses the held item again every useRepeatTicks ticks, but only
        where a repeat is wanted (repeatsUse). Returns the effect of the use; None otherwise. */
    HandEffect tickUse(const QcClientWorld &world, const QcContentRegistry &content);
    /*! The use button released or cancelled (\a action): the repeats stop and a drawn launcher
        shoots or lets go (decision E-425); the server hears of it only while \a tell (the
        session plays). */
    void endUse(QcMsg::DrawLauncher::Action action, bool tell);
    /*! Hits the targeted entity. Returns Swing, or None without one. */
    HandEffect attack();
    /*! The mining button was just pressed with neither a block nor an entity in reach: the arm
        swings into the air and the server hears of it (QcMsg::SwingArm, decision E-1449). Only
        the press swings; holding the button adds no swings (decision E-1450). Returns Swing, or
        None when something is targeted or the mode does not interact (a spectator). */
    HandEffect swingIntoAir();

private:
    // The block mining is aimed at, none when the mode forbids mining it (`refused` then).
    struct Aimed
    {
        std::optional<QcBlockPos> block;
        bool refused = false;
    };

    [[nodiscard]] Aimed aimedForMining(const QcClientWorld &world, const QcContentRegistry &content) const;
    // Creative mode: breaks the aimed block when the pace allows (QcClientGameMode::nextInstantBreak).
    HandEffect breakInstantly(const QcClientWorld &world, std::optional<QcBlockPos> aimed);
    // Sends the end of a mining with the predicted break.
    void finishMining(const QcClientWorld &world, QcBlockPos pos);
    // The number of the predicted placement of the held item on `target`, aimed at `hit` inside it (0
    // when none is predicted).
    quint32 predictPlacement(const QcClientWorld &world, const QcContentRegistry &content, const QcRaycastHit &target, const QcVec3 &hit);
    // The blocks placing the held item on `target` at `hit` is forecast to set (empty: none forecast).
    [[nodiscard]] QList<QcMsg::BlockUpdate> placementForecast(const QcClientWorld &world, const QcContentRegistry &content, const QcRaycastHit &target,
                                                              const QcVec3 &hit) const;
    // Where `target` was hit, relative to its block and clamped into it.
    [[nodiscard]] static QcVec3 hitInside(const QcRaycastHit &target);
    // The living bodies a placed block must not enclose: the player's own and those of the players and
    // creatures the entity mirror shows.
    QList<QcAabb> livingBodies(const QcContentRegistry &content) const;
    // Whether the mode lets the held item do `action` to the block at `pos` (the same rule as the
    // server's, QcAdventureRules::permits); false where no block is loaded.
    bool permitted(const QcClientWorld &world, const QcContentRegistry &content, QcAdventureRules::Action action, QcBlockPos pos) const;
    // Whether a held use button repeats on what is aimed at now (decision E-885): a held item used on
    // a block that neither reacts to the use (screens, doors, levers) nor takes food, and only where
    // the placement of a block is forecast. Launchers, food (planting food too), buckets and bottles,
    // entities and the empty hand do not repeat.
    bool repeatsUse(const QcClientWorld &world, const QcContentRegistry &content) const;
    // Whether `item` is a rocket fired into the running glide (decision E-1342), whatever is aimed at.
    [[nodiscard]] bool firesRocket(const QcItemDefinition *item) const;
    // Draws the launcher `item` or throws it (decisions E-425, E-427) and returns how the hand
    // shows it.
    HandEffect useLauncher(const QcItemDefinition &item, const QcContentRegistry &content);
    // Raises the spyglass `item` while the use button is held (decision E-1529).
    HandEffect raiseSpyglass(const QcItemDefinition &item);
    // Uses the held `item` (none for an empty hand) with no block aimed at: a backpack opens, a
    // glass bottle fills from a cloud, anything else does nothing.
    HandEffect useInAir(const QcItemDefinition *item);
    // Plays the spyglass sound `key` at the player's eyes (decision E-1529).
    void cueSpyglass(const QString &key) const;
    // Uses the held item on the targeted entity; None when the entity does not take it.
    HandEffect useOnEntity(const QcContentRegistry &content, const QcItemDefinition *item);
    // Whether `item` goes into the frame block aimed at within reach of `eye` (a shade eye into an
    // end portal frame, decision E-1201) instead of being thrown.
    [[nodiscard]] bool insertsIntoFrame(const QcClientWorld &world, const QcContentRegistry &content, const QcItemDefinition *item,
                                        const QcVec3 &eye) const;

    // How requests reach the server.
    [[nodiscard]] const Sender &send() const { return m_send; }
    // The spyglass raised in the hand (decision E-1529).
    QcClientSpyglass &spyglass() { return m_spyglass; }
    const QcClientSpyglass &spyglass() const { return m_spyglass; }

    View m_view;
    QcClientGameMode &m_gameMode;
    Sender m_send;
    Cue m_cue;
    Predictor m_predict;
    std::optional<QcRaycastHit> m_target;
    std::optional<quint32> m_targetEntity;
    bool m_miningRequested = false;
    std::optional<QcBlockPos> m_miningPos;
    double m_miningProgress = 0.0;
    int m_miningTicks = 0;
    QcClientLauncher m_launcher;
    QcClientSpyglass m_spyglass;
    bool m_useHeld = false;
    int m_useTicks = 0;
    QString m_dimension;
};
