// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcResult.h"

#include <QByteArray>
#include <QString>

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

    /*! The version of fight.json this version writes; a newer one is refused. */
    static constexpr int fileVersion = 1;
    /*! Ticks the fight's dragon may go unseen among the loaded creatures before the fight looks
        for another or brings a new one (the role model's 1200). */
    static constexpr int unseenTicks = 1200;

    /*! \brief What the fight keeps: whether it \c {begun}, whether its dragon was \c {everBeaten},
        whether it is \c {beaten} now (kept apart from \c {everBeaten} for a later revival of
        the dragon) and its \c {dragon} (QcCreature::uid, 0 for none known). \qcfields */
    struct State
    {
        bool begun = false;
        bool everBeaten = false;
        bool beaten = false;
        quint64 dragon = 0;
        bool operator==(const State &) const = default;
    };

    /*! Returns what the fight keeps. */
    [[nodiscard]] const State &state() const { return m_state; }
    /*! Notes that the dragon and its crystals came. */
    void begin();
    /*! Notes that its dragon is beaten: the exit portal is open, the first victory is past, and
        the fight knows no dragon. */
    void beat();
    /*! Notes \a uid (QcCreature::uid) as its dragon, seen now. */
    void adopt(quint64 uid);
    /*! Counts one tick: \a seen whether its dragon was among the loaded creatures. Returns
        whether another is to be found: after unseenTicks unseen, at once when none is known, and
        again every unseenTicks while none is found. */
    [[nodiscard]] bool lookedFor(bool seen);
    /*! Returns how often the fight changed since the start, for whether to save it. */
    [[nodiscard]] quint64 changes() const { return m_changes; }

    /*! Replaces what the fight keeps with \a state (a dimension that opens). */
    void restore(State state);
    /*! Returns the contents of fight.json. */
    [[nodiscard]] QByteArray bytes() const;
    /*! Returns the state in the fight.json \a bytes; an error for a file that is no JSON object of
        this kind. */
    [[nodiscard]] static QcResult<State> fromBytes(const QByteArray &bytes);
    /*! Returns the fight.json in \a directory; a fight that has not begun without error when there
        is none. */
    [[nodiscard]] static QcResult<State> read(const QString &directory);

private:
    void setState(State state);
    // Ticks its dragon went unseen in a row.
    [[nodiscard]] int unseen() const { return m_unseen; }
    void setUnseen(int ticks) { m_unseen = ticks; }

    State m_state;
    quint64 m_changes = 0;
    int m_unseen = 0;
};
