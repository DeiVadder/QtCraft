// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/items/QcItemDefinition.h"

#include <optional>
#include <utility>

/*! \brief Looking through a spyglass on the client (decision E-1529, QcSpyglassDefinition): the
    use button held with a spyglass in the hand raises it, its release lowers it.

    Only the client knows of it: the view zooms by zoom(), the HUD shows the lens and the hand
    hides. A raised glass belongs to the hotbar slot it was raised in and lowers by itself when the
    glass leaves the hand, the slot changes or its QcSpyglassDefinition::seconds are over. */
class QcClientSpyglass
{
public:
    /*! Factor on the mouse look while a glass is raised: an eighth, as the role model's mouse
        handler while scoping. */
    static constexpr double lookFactor = 0.125;

    /*! Raises the spyglass \a held in the selected hotbar slot \a slot. Returns true when it was
        raised now (the hand plays QcSpyglassDefinition::useSound). */
    bool raise(const QcItemDefinition &held, int slot);
    /*! Lowers a raised glass. Returns the glass when one was raised (the hand plays its
        QcSpyglassDefinition::stopSound). */
    std::optional<QcSpyglassDefinition> lower();
    /*! One client tick with \a held in the selected hotbar slot \a slot: a glass that left the
        hand, whose slot is no longer selected or whose time is over lowers. Returns the glass when
        it lowered now. */
    std::optional<QcSpyglassDefinition> tick(const QcItemDefinition *held, int slot);

    /*! Returns whether a glass is raised. */
    bool raised() const { return state().has_value(); }
    /*! Returns the factor on the field of view: the raised glass's zoom, else 1. */
    double zoom() const { return state() ? state()->glass.zoom : 1.0; }

private:
    // A raised glass: what it is, the hotbar slot it was raised in and the ticks since.
    struct Raised
    {
        QcSpyglassDefinition glass;
        int slot = -1;
        int ticks = 0;
    };

    const std::optional<Raised> &state() const { return m_raised; }
    void setState(std::optional<Raised> raised) { m_raised = std::move(raised); }

    std::optional<Raised> m_raised;
};
