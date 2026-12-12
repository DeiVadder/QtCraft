// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcResult.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>
#include <utility>

/*! \brief The stages of the dragon's revival (decision E-1380; the role model's respawn
    animation): it starts, the crystals call over the pillars, the pillars are rebuilt one by one
    and the dragon is summoned. */
enum class QcRevivalStage : quint8 {
    Start, // The four crystals turn their beams up (one tick).
    PreparingPillars, // Beams over the middle for preparingTicks.
    SummoningPillars, // One pillar rebuilt every pillarTicks, its crystal anew.
    SummoningDragon, // The beams over the middle again, then the dragon.
};

/*! \brief The state of a dimension's dragon fight (decision E-1261; the role model's dragon fight
    in the level data), kept in fight.json in the directory of the dimension.

    The dragon and its crystals are saved as creatures with their chunks (decision E-1231); the
    fight keeps what lies beyond them: whether it began (the dragon and the crystals came with the
    first player), whether its dragon was ever beaten (the egg and the experience of the first
    victory come once), whether it is beaten now (the exit portal is open) and which creature is
    its dragon (QcCreature::uid, the role model's dragon UUID): only that one's death wins it.
    Lives in the server's thread with its QcServerDimension. */
class QcDragonFight
{
public:
    /*! The file name in the directory of the dimension. */
    static constexpr auto fileName = "fight.json";

    /*! The version of fight.json this version writes (2: the end gateways and the revival); a
        newer one is refused. */
    static constexpr int fileVersion = 2;
    /*! Ticks the fight's dragon may go unseen among the loaded creatures before the fight looks
        for another or brings a new one (the role model's 1200). */
    static constexpr int unseenTicks = 1200;

    /*! \brief A revival of the dragon under way (decision E-1380): its \c {stage}, the
        \c {ticks} in it, the four \c {crystals} on the exit portal that called it and the
        \c {pillarCrystals} the rebuilt pillars got, untouchable until the dragon comes (each a
        QcCreature::uid). \qcfields */
    struct Revival
    {
        QcRevivalStage stage = QcRevivalStage::Start;
        int ticks = 0;
        QList<quint64> crystals;
        QList<quint64> pillarCrystals;
        bool operator==(const Revival &) const = default;
    };

    /*! \brief What the fight keeps: whether it \c {begun}, whether its dragon was \c {everBeaten},
        whether it is \c {beaten} now (its dragon is dead: the exit portal stands open unless a
        revival is under way), its \c {dragon}
        (QcCreature::uid, 0 for none known), how many end \c {gateways} its victories opened
        (decision E-1381) and its \c {revival} under way, if any. \qcfields */
    struct State
    {
        bool begun = false;
        bool everBeaten = false;
        bool beaten = false;
        quint64 dragon = 0;
        int gateways = 0;
        std::optional<Revival> revival = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
        bool operator==(const State &) const = default;
    };

    /*! Returns what the fight keeps. */
    [[nodiscard]] const State &state() const { return m_state; }
    /*! Notes that the dragon and its crystals came. */
    void begin();
    /*! Notes that its dragon is beaten: the exit portal is open, the first victory is past, and
        the fight knows no dragon. */
    void beat();
    /*! Notes that one more end gateway is open; returns how many are open now. */
    int openGateway();
    /*! Begins a revival called by the four \a crystals (QcCreature::uid); the fight stays beaten
        (the role model's dragonKilled) until the dragon comes. */
    void beginRevival(const QList<quint64> &crystals);
    /*! Sets the revival under way to \a stage after \a ticks in it. */
    void advanceRevival(QcRevivalStage stage, int ticks);
    /*! Notes \a uid (QcCreature::uid) as a crystal of a rebuilt pillar. */
    void addPillarCrystal(quint64 uid);
    /*! Ends the revival under way: \a summoned whether the dragon came (else a crystal on the
        portal was destroyed and the fight is beaten again). */
    void endRevival(bool summoned);
    /*! Asks that the next tick look for four crystals on the exit portal (a crystal was placed,
        the role model's tryRespawn); not saved. */
    void askRevival() { setRevivalAsked(true); }
    /*! Returns whether a look for a revival was asked since the last call, and forgets it. */
    [[nodiscard]] bool takeRevivalAsk() { return std::exchange(m_revivalAsked, false); }
    /*! Notes \a uid (QcCreature::uid) as its dragon, seen now. */
    void adopt(quint64 uid);
    /*! Counts one tick: \a seen whether its dragon was among the loaded creatures. Returns
        whether another is to be found: after unseenTicks unseen, at once when none is known, and
        again every unseenTicks while none is found. */
    [[nodiscard]] bool lookedFor(bool seen);
    /*! Returns how often the fight changed since the start, for whether to save it. */
    [[nodiscard]] quint64 changes() const { return m_changes; }

    /*! Replaces what the fight keeps with \a state (a dimension that opens). */
    void restore(const State &state);
    /*! Returns the contents of fight.json. */
    [[nodiscard]] QByteArray bytes() const;
    /*! Returns the state in the fight.json \a bytes; an error for a file that is no JSON object of
        this kind. */
    [[nodiscard]] static QcResult<State> fromBytes(const QByteArray &bytes);
    /*! Returns the fight.json in \a directory; a fight that has not begun without error when there
        is none. */
    [[nodiscard]] static QcResult<State> read(const QString &directory);

private:
    void setState(const State &state);
    // Ticks its dragon went unseen in a row.
    [[nodiscard]] int unseen() const { return m_unseen; }
    void setUnseen(int ticks) { m_unseen = ticks; }
    void setRevivalAsked(bool asked) { m_revivalAsked = asked; }

    State m_state;
    quint64 m_changes = 0;
    int m_unseen = 0;
    bool m_revivalAsked = false;
};
