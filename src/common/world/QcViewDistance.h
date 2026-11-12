// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/*! \brief The view distances a player can set, in chunks: shared by the game's settings
    (QcGameSettings) and what content may ask for (camera flights, decision E-1290). */
namespace QcViewDistance {

/*! The shortest and the longest view distance, and that of a new setting. \qcshared */
inline constexpr int shortest = 2;
inline constexpr int longest = 16;
inline constexpr int standard = 8;

} // namespace QcViewDistance
