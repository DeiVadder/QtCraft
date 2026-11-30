// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QStringList>

/*! \brief A block that grows crystal buds on its faces (decision E-1526, JSON \c {"budding"} of a
    block; the role model's budding amethyst): at a random tick it picks one of its six faces with
    \c {chance} and grows there.

    Into air in front of the face it puts the first of \c {stages} facing out of that face; a stage
    there facing that way becomes the next one, the last stays. The stages hang on the block behind
    their \c {facing} (QcBlockSupport::Attached). Server side only. */
struct QcBuddingDefinition
{
    /*! The bud blocks from the smallest to the full-grown one (\c {"stages"}); empty: the block
        grows nothing. */
    QStringList stages;
    /*! Chance that a random tick grows a bud (\c {"chance"}, 0 to 1; the role model one in 5). */
    double chance = 0.2;

    /*! Returns whether the block grows buds. */
    bool buds() const { return !stages.isEmpty(); }
};
