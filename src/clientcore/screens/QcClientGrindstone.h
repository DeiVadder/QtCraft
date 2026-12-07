// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/screens/QcClientBlockScreen.h"

#include <QList>

/*! \brief The grindstone's screen the server opened for the local player (decision E-1244): its
    top and bottom slots and the output as the server last sent them (state()); the player takes
    the output.

    Items go in and out through the inventory's slot messages (the two slots are the machine's
    input and fuel slots while the screen is open). Part of QcClientSession; GUI-free. */
class QcClientGrindstone : public QcClientBlockScreenOf<QcMsg::OpenGrindstone, QcMsg::GrindstoneState, QcMsg::CloseGrindstone>
{
    Q_OBJECT

public:
    /*! Returns the top and bottom slots and the output, laid out like a machine's slots for the
        inventory model. */
    [[nodiscard]] QList<QcItemStack> slotStacks() const { return {state().top, state().bottom, state().output}; }
    /*! Asks the server for the output it last sent. Returns false when there is none. */
    bool grind();

protected:
    /*! Returns whether \a a and \a b have the same slots and output. */
    bool sameState(const QcMsg::GrindstoneState &a, const QcMsg::GrindstoneState &b) const override;
};
