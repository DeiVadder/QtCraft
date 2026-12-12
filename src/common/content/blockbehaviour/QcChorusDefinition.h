// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

/*! \brief A part of a chorus plant (decision E-1360, JSON \c {"chorus"} of a block): the plant's
    stem, which joins its six sides to the chorus around it and to its ground below, or its flower,
    which grows the plant by random ticks (QcChorusSketch) and turns into the stem it leaves; its
    state \c {age} runs from 0 to QcChorusSketch::deadAge, at which it grows no more.

    Both stay only where the rules of the role model hold them (QcChorusRules::isHeld); the ground
    is the block's \c {"ground"}. Server side only: the client learns nothing of it and the server
    corrects what it predicted. */
struct QcChorusDefinition
{
    /*! The stem block of the plant (\c {"plant"}; a stem names itself); empty for a block that is
        no chorus. */
    QString plant;
    /*! Whether the block is the plant's flower (\c {"flower"}) rather than its stem. */
    bool flower = false;
    /*! The sounds of a flower that grows the plant and of one that dies (\c {"growSound"},
        \c {"deathSound"}; the role model's chorus flower sounds, decision E-1393); empty names
        are silent. \qcshared */
    QString growSound;
    QString deathSound;

    /*! Returns whether the block is a part of a chorus plant. */
    bool isChorus() const { return !plant.isEmpty(); }
    /*! Returns whether the block is the stem of a chorus plant. */
    bool isStem() const { return isChorus() && !flower; }
    /*! Returns whether the block is the flower of a chorus plant. */
    bool isFlower() const { return isChorus() && flower; }
};
