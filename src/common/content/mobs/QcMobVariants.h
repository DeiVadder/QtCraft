// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcCreatureKindId.h"

class QcContentRegistry;
class QRandomGenerator;

/*! \brief Kinds that are variants of another kind (QcMobVariant, decision E-1507; the screaming
    goat of the goat): which breed a kind belongs to and which kind a new creature of a breed
    comes as. */
namespace QcMobVariants {

/*! Returns the breed of the kind \a type in \a content: the kind it is a variant of, else \a type
    itself. Kinds of one breed breed with each other and do not ram each other. */
[[nodiscard]] QcCreatureKindId breedOf(const QcContentRegistry &content, QcCreatureKindId type);
/*! Returns whether a kind of \a content is a variant of \a type. */
[[nodiscard]] bool hasVariants(const QcContentRegistry &content, QcCreatureKindId type);
/*! Returns the kind a creature of the breed \a type in \a content comes as for the even draw
    \a draw in [0, 1): a variant of \a type while \a draw lies within the variants' chances (in the
    order of the content), else \a type. */
[[nodiscard]] QcCreatureKindId roll(const QcContentRegistry &content, QcCreatureKindId type, double draw);
/*! Returns the same for the kind \a type in \a content with a draw from \a random, which it
    takes only when \a type has variants (kinds without leave the sequence alone). */
[[nodiscard]] QcCreatureKindId roll(const QcContentRegistry &content, QcCreatureKindId type, QRandomGenerator &random);

} // namespace QcMobVariants
