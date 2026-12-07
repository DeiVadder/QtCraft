// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcAdvancementNames.h"

#include <QString>

/*! \brief A tab of the adventure guide's tree view (advancement_tabs/<name>.json, decision
    E-1585): its name, the item shown as its icon, the translation key of its title and where it
    stands among the tabs.

    An advancement names its tab (QcAdvancementDefinition::tab) or takes its parent's; a root
    without one, and one naming a tab no pack has, lands in defaultTab(). A pack replaces a tab of
    an earlier pack by name. */
struct QcAdvancementTab
{
    /*! The longest qualified name of a tab and of its icon. */
    static constexpr int maxNameLength = qcAdvancementNameLength;
    /*! The lowest and the highest \c {order}. */
    static constexpr int maxOrder = 10000;

    /*! The qualified name (JSON \c {"name"}). */
    QString name;
    /*! The qualified name of the item shown as its icon (JSON \c {"icon"}). */
    QString icon;
    /*! The translation key of the title (JSON \c {"title"}, by default
        QcContentFields::translationKey() with the prefix \c {advancement_tab}). */
    QString titleKey;
    /*! Where it stands among the tabs, lower first (JSON \c {"order"}, default 0); equal orders
        keep the load order. */
    int order = 0;

    /*! Returns the tab of the advancements that name none and have no parent to take one from,
        and of those naming an unknown tab. */
    [[nodiscard]] static QString defaultTab() { return QStringLiteral("qtcraft:other"); }

    /*! Returns whether both describe the same tab. */
    bool operator==(const QcAdvancementTab &) const = default;
};
