// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtGlobal>

/*! \brief How frozen a player or a creature is (decision E-1505), counted in game ticks, as the
    role model's ticksFrozen: in a block that freezes (powder snow, QcSinkingDefinition::freezes)
    the frost grows by one each tick up to fullTicks, out of it it thaws by thawPerTick. Fully
    frozen, the body takes a hit of frost every damageIntervalTicks. The HUD shows the frost as a
    rim of ice around the view (QcMsg::PlayerFrost). Not saved. */
class QcFrost
{
public:
    /*! The ticks to freeze fully: 7 s. */
    static constexpr int fullTicks = 140;
    /*! Frost that goes in each tick out of the freezing block. */
    static constexpr int thawPerTick = 2;
    /*! Ticks between two hits of frost while fully frozen. */
    static constexpr int damageIntervalTicks = 40;
    /*! The item tag of the armour that keeps its wearer from freezing (every piece of leather). */
    static constexpr const char *wardTag = "qtcraft:wards_off_frost";

    /*! Returns the frost, 0..fullTicks. */
    [[nodiscard]] int ticks() const { return m_ticks; }
    /*! Returns the share of full frost, 0..1. */
    [[nodiscard]] double share() const { return static_cast<double>(m_ticks) / fullTicks; }
    /*! Returns whether it is fully frozen. */
    [[nodiscard]] bool full() const { return m_ticks >= fullTicks; }
    /*! Thaws at once (respawn, a new game mode). */
    void reset();

    /*! Advances one tick \a freezing in a block that freezes or not; returns whether a hit of
        frost falls due in this tick. */
    [[nodiscard]] bool tick(bool freezing);

private:
    void setTicks(int ticks) { m_ticks = ticks; }
    // Ticks fully frozen since the last hit.
    int frozenTicks() const { return m_frozenTicks; }
    void setFrozenTicks(int ticks) { m_frozenTicks = ticks; }

    int m_ticks = 0;
    int m_frozenTicks = 0;
};
