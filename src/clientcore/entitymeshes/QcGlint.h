// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/gameplay/QcItemStack.h"

class QcContentRegistry;

/*! \brief The glint of enchanted items (decision E-1270): which stacks shimmer and the time the
    shimmer runs on.

    The world draws the triangles of a shimmering item a second time with the glint shader
    (QcEntityMesh::glintIndices); the item icons of the screens lay the same shimmer over the icon
    (ItemGlint.qml). */
namespace QcGlint {

/*! The glint starts over after this many seconds: every layer of streaks of the glint shaders has
    moved by a whole number of its repeats by then, so the start over does not show. */
inline constexpr double periodSeconds = 64.0;

/*! Returns whether \a stack carries enchantments, or as an enchanted book stores them
    (QcItemStack::enchantments holds both); false for an empty stack. */
[[nodiscard]] bool enchanted(const QcItemStack &stack);

/*! Returns whether \a stack shimmers when drawn, as in the reference: it is enchanted(), or its
    item always glints (QcItemDefinition::glint of \a content, decision E-1273). */
[[nodiscard]] bool shows(const QcContentRegistry &content, const QcItemStack &stack);

/*! Returns the glint's time at the animation time \a ticks (game ticks, unwrapped): seconds
    modulo periodSeconds, computed in double so that the float the shader gets stays exact; 0 for
    a time that is negative or not finite. */
[[nodiscard]] float seconds(double ticks);

} // namespace QcGlint
