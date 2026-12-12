// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/texturepatterns/QcTexturePattern.h"

#include <QColor>
#include <QHash>
#include <QString>
#include <QStringList>

#include <optional>
#include <utility>

/*! \brief Data description of a procedurally generated block/item texture. */
struct QcTextureSpec
{
    /*! What the texture shows; the colours, the seed and the bitmap fill it in. */
    using Pattern = QcTexturePattern;

    /*! Emblem and Icon only: up to 16 rows of up to 16 characters, top row first. \qcshared */
    static constexpr int maxBitmapRows = 16;
    static constexpr int maxPaletteEntries = 16;

    /*! The pattern. */
    Pattern pattern = Pattern::Noise;
    /*! The main colour. */
    QColor primary = QColor(128, 128, 128);
    /*! The second colour (seams, spots, contents). */
    QColor secondary = QColor(96, 96, 96);
    /*! How strongly the pixels vary around their colour, 0..1. */
    double variation = 0.15;
    /*! Varies the pixels and the placement of details; the same seed gives the same texture. */
    quint32 seed = 0;
    /*! Emblem and Icon: the rows of the picture, one character per pixel (QcTextureEmblem). The
        initialisers of this field and the next keep aggregate initialisations that leave them
        out free of -Wmissing-field-initializers. */
    QStringList bitmap = {};       // NOLINT(readability-redundant-member-init): see above
    /*! Emblem and Icon: the colour of each character of the bitmap. */
    QHash<QChar, QColor> palette = {}; // NOLINT(readability-redundant-member-init): see above
    /*! A texture over several blocks (decision E-791, "tiles"): its size in blocks and, for one
        of its tiles ("tile"), the column and row (from the top) this texture shows; without a
        tile the whole canvas is drawn shrunk into one block (an icon). \qcshared */
    int tilesWide = 1;
    int tilesHigh = 1;
    std::optional<std::pair<int, int>> tile = std::nullopt;
    /*! Where in its loop an animation frame lies (decision E-878): frame / frames, in [0, 1).
        The patterns that animate (fire, lava, water) move with it so the last frame leads
        seamlessly into the first; 0 paints the still texture. */
    double phase = 0.0;
    /*! Whether the picture is the base of a texture enlarged above 16 x 16 (QcTextureDetail,
        decision E-1000): a pattern may then add parts the 16 x 16 icon leaves out because they
        would be lost or crowded at one pixel, such as a sword's guard. The 16 x 16 picture stays
        unchanged. */
    bool detailed = false;
};

/*! Returns the pattern named \a name in the content ("planks", "log_side", ...); nothing for an
    unknown name. */
[[nodiscard]] std::optional<QcTextureSpec::Pattern> qcTexturePatternFromName(const QString &name);
