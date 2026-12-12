// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/*! \brief The glint of enchanted items (decision E-1270): the time the shimmer runs on; which
    stacks shimmer is QcGlintRule.

    The world draws the triangles of a shimmering item a second time with the glint shader
    (QcEntityMesh::glintIndices); the item icons of the screens lay the same shimmer over the icon
    (ItemGlint.qml). */
namespace QcGlint {

/*! The glint starts over after this many seconds: every layer of streaks of the glint shaders has
    moved by a whole number of its repeats by then, so the start over does not show. */
inline constexpr double periodSeconds = 64.0;

/*! Returns the glint's time at the animation time \a ticks (game ticks, unwrapped): seconds
    modulo periodSeconds, computed in double so that the float the shader gets stays exact; 0 for
    a time that is negative or not finite. */
[[nodiscard]] float seconds(double ticks);

} // namespace QcGlint
