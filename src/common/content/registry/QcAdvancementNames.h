// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

/*! The longest name of an advancement, its parent, its icon, its tab, and of a criterion, in
    UTF-16 units: the content, the saved progress and the advancement message share it (decision
    E-1645). */
inline constexpr int qcAdvancementNameLength = 128;

/*! Returns whether \a name is not empty and at most qcAdvancementNameLength long, as the saved
    progress and the advancement message require of every name they keep. */
inline bool qcFitsAdvancementName(const QString &name)
{
    return !name.isEmpty() && name.size() <= qcAdvancementNameLength;
}
