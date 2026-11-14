// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/terrain/QcNoise.h"

#include <QtGlobal>

/*! \brief The climate maps of the terrain (decisions E-014, E-101, E-821): temperature, humidity,
    ruggedness and rarity of a column, read at coordinates bent a second time on a smaller scale so
    biome borders fray into lobes and tongues.

    Deterministic per seed and thread-safe. */
class QcTerrainClimate
{
public:
    /*! \brief The climate point of a column: temperature, humidity and ruggedness in [0, 1], and
        the rarity (decision E-821), 0 outside the spots of the rarity map and everywhere without
        \c {withRarity}. \qcfields */
    struct Point
    {
        double temperature = 0.5;
        double humidity = 0.5;
        double ruggedness = 0.0;
        double rarity = 0.0;
    };

    /*! Builds the climate maps from \a seed. \a withRarity: some biome is rare; otherwise the
        rarity map is not computed. \a biomeScale stretches the temperature, humidity, ruggedness
        and rarity maps (QcTerrainSettings::biomeScale); at 1 every point is exactly as without
        it. */
    QcTerrainClimate(quint64 seed, bool withRarity, double biomeScale = 1.0);

    /*! Returns the climate point of the column at \a x, \a z. \a warpedX, \a warpedZ: the
        column bent by the terrain's large-scale warp, shared with the coasts. */
    [[nodiscard]] Point at(int x, int z, double warpedX, double warpedZ) const;

    /*! The sharpness of the ruggedness map up to generator version 3: ruggedness is
        1 - sharpness * |noise|, so the chains are 2 / sharpness of the noise's range wide. */
    static constexpr double sharpnessVersion1 = 6.0;
    /*! The sharpness from generator version 4 on (decisions E-1440, E-1461): the chains are
        made of three bands of biomes (edge, slope, ridge), whose outer edge lies lower in
        ruggedness than that of the one mountain biome of version 3; narrower chains keep the
        mountains' share of the land. */
    static constexpr double sharpnessVersion4 = 7.0;
    /*! Sets the sharpness of the ruggedness map to \a sharpness (at first sharpnessVersion4,
        that of the current generator version); set before the maps are read, by the generator's
        version. */
    void setRuggednessSharpness(double sharpness) { m_ruggednessSharpness = sharpness; }

    /*! Returns the ruggedness noise with its sign at the terrain-warped point \a warpedX,
        \a warpedZ, without the climate's second bend (decision E-1440): its zero line runs along
        the crests of the chains, smoother than the frayed chains themselves, and its gradient
        points across them. */
    [[nodiscard]] double chainNoiseAt(double warpedX, double warpedZ) const;

private:
    [[nodiscard]] double ruggednessMapScale() const { return m_ruggednessScale; }

    bool m_withRarity = false;
    double m_ruggednessSharpness = sharpnessVersion4;
    double m_temperatureScale = 0.0;
    double m_humidityScale = 0.0;
    double m_ruggednessScale = 0.0;
    double m_rarityScale = 0.0;
    QcNoise m_temperatureNoise;
    QcNoise m_humidityNoise;
    QcNoise m_ruggednessNoise;
    QcNoise m_climateWarpNoiseX;
    QcNoise m_climateWarpNoiseZ;
    QcNoise m_rarityNoise;
};
