// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockBox.h"
#include "common/geometry/QcBlockPos.h"

#include <algorithm>
#include <array>

/*! \brief One piece of an end city (decision E-1370): a template of the role model's end city
    (\c {base_floor}, \c {tower_piece}, \c {bridge_end}, …) placed at \c {origin}, turned \c {turns}
    quarter turns clockwise about that cell as the role model turns its templates (the pivot is the
    template's corner, so a turned piece reaches west or north of its origin).

    The planner (QcEndCityPlanner) places each piece relative to the one it grows from; the
    templates are the structures \c {end_city_<name>} of the content (QcEndCityTemplates). */
struct QcEndCityPiece
{
    /*! \brief The kinds of pieces, those of the role model's end city. */
    enum class Kind : quint8 {
        /*! The ground floor of a house. */
        BaseFloor,
        /*! The roof of a house of one floor. */
        BaseRoof,
        /*! The second floor of the city's first house. */
        SecondFloor1,
        /*! The second floor of the other houses. */
        SecondFloor2,
        /*! The roof of a house of two floors. */
        SecondRoof,
        /*! The third floor of the city's first house. */
        ThirdFloor1,
        /*! The third floor of the other houses, with the chests of a house. */
        ThirdFloor2,
        /*! The roof of a house of three floors. */
        ThirdRoof,
        /*! The foot of a tower, standing in the top floor of a house. */
        TowerBase,
        /*! One storey of a tower. */
        TowerPiece,
        /*! The crown of a tower. */
        TowerTop,
        /*! The doorway at either end of a bridge. */
        BridgeEnd,
        /*! A level stretch of a bridge. */
        BridgePiece,
        /*! A stretch of a bridge that climbs 4 blocks in 4. */
        BridgeSteepStairs,
        /*! A stretch of a bridge that climbs 4 blocks in 8. */
        BridgeGentleStairs,
        /*! The foot of a fat tower on top of a tower. */
        FatTowerBase,
        /*! One storey of a fat tower, where bridges leave. */
        FatTowerMiddle,
        /*! The crown of a fat tower, with chests. */
        FatTowerTop,
        /*! The ship hanging off a bridge, with the wings in a frame (decision E-1375). */
        Ship,
    };

    /*! \brief What a kind of piece is: the name of its template in the content and its size
        along x, y and z before turning (the role model's template sizes). \qcfields */
    struct Info
    {
        const char *name;
        int sizeX;
        int sizeY;
        int sizeZ;
    };

    /*! The kinds, indexed by Kind. */
    static constexpr std::array<Info, 19> infos{{
        {"end_city_base_floor", 10, 4, 10},
        {"end_city_base_roof", 12, 2, 12},
        {"end_city_second_floor_1", 12, 8, 12},
        {"end_city_second_floor_2", 12, 8, 12},
        {"end_city_second_roof", 14, 2, 14},
        {"end_city_third_floor_1", 14, 8, 14},
        {"end_city_third_floor_2", 14, 8, 14},
        {"end_city_third_roof", 16, 2, 16},
        {"end_city_tower_base", 7, 7, 7},
        {"end_city_tower_piece", 7, 4, 7},
        {"end_city_tower_top", 9, 5, 9},
        {"end_city_bridge_end", 5, 6, 2},
        {"end_city_bridge_piece", 5, 6, 4},
        {"end_city_bridge_steep_stairs", 5, 10, 4},
        {"end_city_bridge_gentle_stairs", 5, 10, 8},
        {"end_city_fat_tower_base", 13, 4, 13},
        {"end_city_fat_tower_middle", 13, 8, 13},
        {"end_city_fat_tower_top", 17, 6, 17},
        {"end_city_ship", 13, 24, 29},
    }};
    static_assert(infos.size() == static_cast<std::size_t>(Kind::Ship) + 1);

    /*! The kind of piece. */
    Kind kind = Kind::BaseFloor;
    /*! The cell the template's corner goes to. */
    QcBlockPos origin;
    /*! Quarter turns clockwise seen from above, 0 to 3. */
    int turns = 0;
    /*! The role model's generation depth of the piece's group: 0 for the pieces of the generator
        that made it until its group is taken, -1 for the first piece and the far end of a bridge,
        else the random number its group was given; a new group may only overlap pieces of its
        parent's group. */
    qint32 group = 0;
    /*! How deep in the recursion it was made, 0 for the first house, at most
        QcEndCityPlanner::maxDepth. */
    int depth = 0;

    /*! Returns the information of \a kind. */
    [[nodiscard]] static constexpr const Info &infoOf(Kind kind) { return infos.at(static_cast<std::size_t>(kind)); }
    /*! Returns \a offset turned \a turns quarter turns clockwise about the origin. */
    [[nodiscard]] static constexpr QcBlockPos turned(QcBlockPos offset, int turns)
    {
        switch (turns & 3) {
        case 1:
            return {-offset.z, offset.y, offset.x};
        case 2:
            return {-offset.x, offset.y, -offset.z};
        case 3:
            return {offset.z, offset.y, -offset.x};
        default:
            return offset;
        }
    }
    /*! Returns the cells the piece's template covers in the world. */
    [[nodiscard]] QcBlockBox box() const
    {
        const Info &info = infoOf(kind);
        const QcBlockPos far = turned({info.sizeX - 1, info.sizeY - 1, info.sizeZ - 1}, turns);
        return {{std::min(origin.x, origin.x + far.x), origin.y, std::min(origin.z, origin.z + far.z)},
                {std::max(origin.x, origin.x + far.x), origin.y + far.y, std::max(origin.z, origin.z + far.z)}};
    }
};
