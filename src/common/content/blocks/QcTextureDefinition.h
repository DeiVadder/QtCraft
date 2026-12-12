// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QString>

/*! \brief Texture source as delivered by content packs.

    The server never decodes it; the client turns it into pixels. */
struct QcTextureDefinition
{
    /*! Texture name that blocks and items refer to. */
    QString name;
    /*! Procedural description (pattern, colours, seed), used when png is empty. */
    QJsonObject procedural;
    /*! Encoded PNG image supplied by a content pack. */
    QByteArray png;

    /*! The key of the procedural description that names a shader drawing the faces with this
        texture instead of its pixels (decision E-1545). */
    static constexpr QLatin1StringView shaderKey{"shader"};
    /*! The value of shaderKey for the starry depth of the End's portals (decision E-1545). */
    static constexpr QLatin1StringView starShader{"stars"};

    /*! Returns whether faces with this texture are drawn by the star shader (decision E-1545);
        its pixels remain for everything else (icons, particles, the map). */
    bool drawnAsStars() const { return procedural.value(shaderKey).toString() == starShader; }
};
