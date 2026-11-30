// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

/*! \brief An item one looks through (the spyglass, decision E-1529; JSON \c {"spyglass"}), as the
    role model's spyglass: while the use button is held, in the first-person view, the field of
    view shrinks to \c {zoom} of the chosen one, the lens covers the view and the hand hides; the
    mouse turns the look an eighth as fast. It all happens on the client, which plays \c {useSound}
    when it raises the glass and \c {stopSound} when it lowers it. Reaches the client. */
struct QcSpyglassDefinition
{
    /*! Factor on the field of view (\c {"zoom"}, 0.01 to 1; the role model 0.1). */
    double zoom = 0.1;
    /*! The longest look in seconds (\c {"seconds"}, 1 to 3600; the role model 60): then the glass
        lowers by itself. */
    double seconds = 60.0;
    /*! The sounds of raising and lowering the glass (\c {"useSound"}, \c {"stopSound"}); empty
        names are silent. \qcshared */
    QString useSound;
    QString stopSound;

    bool operator==(const QcSpyglassDefinition &) const = default;
};
