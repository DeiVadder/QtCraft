// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndBlocks.h"

#include "worldgen/generators/QcStateResolver.h"

#include <QString>

#include <iterator>

using namespace Qt::StringLiterals;

namespace {

QString flag(bool on)
{
    return on ? u"true"_s : u"false"_s;
}

} // namespace

QcEndBlocks::QcEndBlocks(const QcContentRegistry &content)
{
    QcStateResolver states(content, u"the end"_s, u"its islands keep air there"_s);
    m_rock = states.state(u"qtcraft:end_stone"_s);
    m_pillar = states.state(u"qtcraft:obsidian"_s);
    m_bedrock = states.state(u"qtcraft:bedrock"_s);
    for (int sides = 0; sides < std::ssize(m_bars); ++sides) {
        const QString state = u"qtcraft:iron_bars[north=%1,east=%2,south=%3,west=%4]"_s.arg(flag((sides & 1) != 0), flag((sides & 2) != 0),
                                                                                              flag((sides & 4) != 0), flag((sides & 8) != 0));
        m_bars[static_cast<std::size_t>(sides)] = states.state(state);
    }
    static constexpr std::array sides{"north", "east", "south", "west"};
    for (std::size_t side = 0; side < sides.size(); ++side) {
        m_torches[side] = states.state(u"qtcraft:torch[attach=%1]"_s.arg(QLatin1StringView(sides[side])));
    }
    m_warnings = states.warnings();
}

QcBlockId QcEndBlocks::bars(bool north, bool east, bool south, bool west) const
{
    const int index = (north ? 1 : 0) + (east ? 2 : 0) + (south ? 4 : 0) + (west ? 8 : 0);
    return m_bars[static_cast<std::size_t>(index)];
}

QcBlockId QcEndBlocks::wallTorch(Side side) const
{
    return m_torches[static_cast<std::size_t>(side)];
}
