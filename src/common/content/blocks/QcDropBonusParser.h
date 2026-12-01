// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcItemDrop.h"

#include <QString>

struct QcJsonFieldReader;

/*! \brief Reads the bonus of a drop (QcDropBonus, decisions E-1251, E-1252) for the block and
    creature parsers, the drops of a block and what a block drops with silk touch. */
namespace QcDropBonusParser {

/*! Returns the bonus at \a key (\c {"fortune"} or \c {"looting"}) of the drop that \a reader
    reads: the text \c {"ore"}, or an object with one of \c {"ore": true}, \c {"uniform": <factor>},
    \c {"rounded": <factor>} and \c {"binomial": <extra trials>} (with \c {"probability"}), and
    optionally
    \c {"chances"} (a list of chances by level), \c {"chancePerLevel"} and \c {"limit"}. A missing
    key gives an empty bonus; a wrong value fails \a reader. */
[[nodiscard]] QcDropBonus read(QcJsonFieldReader &reader, const QString &key);
/*! Returns \a drop with the bonus at \a key that \a reader reads (read()); a bonus with
    QcDropBonus::chances sets QcItemDrop::chance to their first entry, the chance at level 0. */
[[nodiscard]] QcItemDrop withBonus(QcItemDrop drop, QcJsonFieldReader &reader, const QString &key);
/*! Returns the drop of a block that \a reader reads from one entry of \c {"drops"}: \c {"item"}
    (qualified with \a packNamespace), \c {"count"}, \c {"chance"}, \c {"when"}, \c {"maxCount"},
    the bonus \c {"fortune"} (withBonus()), \c {"otherwise"} and \c {"withTool"}. */
[[nodiscard]] QcItemDrop blockDrop(QcJsonFieldReader &reader, const QString &packNamespace);
/*! Returns the item a block drops with silk touch (\c {"silkTouch"} of the block that \a reader
    reads, decision E-1250): \a ownItem for \c {true}, the name qualified with \a packNamespace
    for a text, empty when missing or \c {false}; another value fails \a reader. */
[[nodiscard]] QString silkTouchDrop(QcJsonFieldReader &reader, const QString &ownItem, const QString &packNamespace);

} // namespace QcDropBonusParser
