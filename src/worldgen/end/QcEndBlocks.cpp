// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndBlocks.h"

#include "common/blockrules/QcBlockRules.h"
#include "worldgen/generators/QcStateResolver.h"

#include <QString>
#include <QStringList>

#include <algorithm>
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
    for (int joined = 0; joined < std::ssize(m_chorusStems); ++joined) {
        QStringList joins;
        for (std::size_t face = 0; face < qcAllBlockFaces.size(); ++face) {
            joins.append(u"%1=%2"_s.arg(QcBlockRules::faceName(qcAllBlockFaces[face]), flag((joined & (1 << face)) != 0)));
        }
        m_chorusStems[static_cast<std::size_t>(joined)] = states.state(u"qtcraft:chorus_plant[%1]"_s.arg(joins.join(u',')));
    }
    for (std::size_t age = 0; age < m_chorusFlowers.size(); ++age) {
        m_chorusFlowers[age] = states.state(u"qtcraft:chorus_flower[age=%1]"_s.arg(age));
    }
    m_warnings = states.warnings();
}

QcBlockId QcEndBlocks::chorusStem(int joined) const
{
    return m_chorusStems[static_cast<std::size_t>(joined) % m_chorusStems.size()];
}

QcBlockId QcEndBlocks::chorusFlower(int age) const
{
    return m_chorusFlowers[static_cast<std::size_t>(std::clamp(age, 0, QcChorusSketch::deadAge))];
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
