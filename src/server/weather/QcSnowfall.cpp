// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/weather/QcSnowfall.h"

#include "common/blockrules/QcBlockRules.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/core/QcServerState.h"
#include "server/weather/QcServerWeather.h"
#include "server/weather/QcWeatherCycle.h"

#include <cmath>

using namespace Qt::StringLiterals;

QcSnowfall::QcSnowfall(QcServerState &state, QcServerBlocks &blocks, const QcServerWeather &weather)
    : m_state(state)
    , m_blocks(blocks)
    , m_weather(weather)
    , m_layer(state.content().blockId(state.content().weather().snow.layer))
{
}

void QcSnowfall::tick()
{
    const int columns = m_state.content().weather().snow.columnsPerTick;
    const std::optional<QcBlockId> layer = m_layer;
    if (!layer || columns <= 0 || m_weather.state().rain < QcServerWeather::rainThreshold) {
        return;
    }
    // The columns, drawn from the seed and the weather's tick, apart from the strikes (QcServerWeather).
    QcWeatherCycle::Draws draws(m_state.info().seed, m_weather.state(), snowRandom);

    for (const auto &client : m_state.clients()) {
        if (client->state != QcServerClient::State::Playing) {
            continue;
        }

        const QcVec3 &position = client->motion.position;
        const int px = static_cast<int>(std::floor(position.x));
        const int pz = static_cast<int>(std::floor(position.z));
        for (int i = 0; i < columns; ++i) {
            const int x = px + draws.bounded(-reach, reach + 1);
            const int z = pz + draws.bounded(-reach, reach + 1);
            ++m_columns;
            m_layers += settle(x, z, *layer) ? 1 : 0;
        }
    }
}

bool QcSnowfall::settle(int x, int z, QcBlockId layer)
{
    const int top = m_weather.columnTop(x, z);
    const QcBlockPos pos{x, top + 1, z};
    if (top < 0 || !pos.isInsideWorldHeight() || !m_weather.isSnowingAt(pos)) {
        return false;
    }

    const QcServerWorld &world = m_state.world();
    const std::optional<QcBlockId> ground = world.blockAt({x, top, z});
    const QcContentRegistry &content = m_state.content();
    if (ground && content.isValidBlock(*ground) && fillCauldron({x, top, z}, *ground)) {
        return false;
    }
    if (world.blockAt(pos) != qcAirBlockId || !ground || !content.isValidBlock(*ground) || !content.state(*ground).opaque
        || !QcBlockRules::isSupported(world, pos, layer)) {
        return false;
    }

    m_blocks.setAndBroadcast(pos, layer);
    return world.blockAt(pos) == layer;
}

bool QcSnowfall::fillCauldron(QcBlockPos pos, QcBlockId block)
{
    const QcContentRegistry &content = m_state.content();
    const QcBlockDefinition &definition = content.block(block);
    const QcCauldronDefinition &cauldron = definition.cauldron;
    const QcBlockProperty *levels = definition.property(u"level"_s);
    if (!levels || (cauldron.snow.isEmpty() && cauldron.empty.isEmpty())) {
        return false;
    }

    // An empty cauldron becomes one of powder snow at its first level, one of powder snow grows.
    const qsizetype level = levels->values.indexOf(content.property(block, u"level"_s));
    std::optional<QcBlockId> next;
    if (!cauldron.empty.isEmpty() && level >= 0 && level + 1 < levels->values.size()) {
        next = content.withProperty(block, u"level"_s, levels->values[level + 1]);
    } else if (!cauldron.snow.isEmpty() && level == 0) {
        next = content.blockId(cauldron.snow);
    }
    if (next && m_state.random().generateDouble() < cauldronChance) {
        m_blocks.setAndBroadcast(pos, *next);
    }
    return true;
}
