// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcContentRegistry.h"
#include "worldgen/endcity/QcEndCityPiece.h"
#include "worldgen/structures/QcStructurePlacement.h"

#include <QStringList>

#include <array>
#include <memory>
#include <optional>

/*! \brief The templates of the pieces of end cities (decision E-1372): the structures
    \c {end_city_<name>} of the content, one per QcEndCityPiece::Kind, each of the size of the role
    model's template, so the planner's offsets fit them.

    A template the content lacks or with another size is a warning, and the cities are left out
    (complete() is false); only the ship may be missing (it comes with package 92.3b): its piece
    is then planned but writes nothing. Thread-safe once built. */
class QcEndCityTemplates
{
public:
    /*! Looks up the templates in \a content, which it keeps. */
    explicit QcEndCityTemplates(std::shared_ptr<const QcContentRegistry> content);

    /*! Returns whether every template but the ship's was found with its size. */
    [[nodiscard]] bool complete() const { return m_complete; }
    /*! Returns what could not be resolved. */
    [[nodiscard]] const QStringList &warnings() const { return m_warnings; }
    /*! Returns the template of \a piece placed in the world; none for a kind without one. */
    [[nodiscard]] std::optional<QcStructurePlacement> placementOf(const QcEndCityPiece &piece) const;

private:
    // Loads the template of `kind`; false when it is missing or has another size.
    bool load(QcEndCityPiece::Kind kind);

    // The content the templates come from.
    [[nodiscard]] const QcContentRegistry &content() const { return *m_content; }
    // Notes what could not be resolved.
    void warn(const QStringList &warnings) { m_warnings.append(warnings); }
    void warn(const QString &warning) { m_warnings.append(warning); }

    std::shared_ptr<const QcContentRegistry> m_content;
    std::array<std::shared_ptr<const QcStructure>, QcEndCityPiece::infos.size()> m_templates;
    QStringList m_warnings;
    bool m_complete = true;
};
