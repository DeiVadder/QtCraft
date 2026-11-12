// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/*! \brief The view distances a player can set, in chunks: shared by the game's settings
    (QcGameSettings), what content may ask for (camera flights, decision E-1290) and the limits of
    the server and the command lines (decision E-1320). */
namespace QcViewDistance {

/*! The shortest and the longest usual view distance, and that of a new setting. \qcshared */
inline constexpr int shortest = 2;
inline constexpr int longest = 32;
inline constexpr int standard = 8;
/*! The longest view distance at all, for strong computers and measurements (decision E-1320):
    reached in the settings only with "extreme view distance" switched on, or from the command
    line. The protocol carries view distances up to this (QcMsg::Welcome::maxViewDistance). */
inline constexpr int extreme = 64;

/*! Returns the longest view distance that can be set: extreme when \a extremeAllowed, else
    longest. */
[[nodiscard]] constexpr int longestFor(bool extremeAllowed)
{
    return extremeAllowed ? extreme : longest;
}

} // namespace QcViewDistance
