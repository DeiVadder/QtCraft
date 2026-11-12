// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/commands/QcMobCommands.h"

#include "common/physics/QcPhysics.h"
#include "common/physics/QcRaycast.h"
#include "server/commands/QcCommandArguments.h"
#include "server/core/QcServerClient.h"
#include "server/core/QcServerState.h"

#include <QtMath>

#include <cmath>
#include <limits>

using namespace Qt::StringLiterals;

namespace {

constexpr const char *usage = QT_TRANSLATE_NOOP("QcServerMessages", "Usage: /mob <nearest|looking|id|creature> noai <on|off> or /mob <nearest|looking|id|creature> kill");
// A blow that kills any creature (its parts taking a share of it included).
constexpr double deadlyBlow = 1.0e6;

} // namespace

QcMobCommands::QcMobCommands(QcServerState &state)
    : m_state(state)
{
}

void QcMobCommands::addTo(QcCommandRegistry &registry)
{
    registry.addBuiltIn({.name = u"mob"_s, .category = QcCommandCategory::Creatures,
                         .needsPlayer = true,
                         .minArguments = 2,
                         .usage = usage,
                         .description = QT_TRANSLATE_NOOP("QcServerMessages", "Takes a creature's mind away or gives it back, or kills it."),
                         .run = [this](const QcCommandContext &context) { mob(context); }});
}

void QcMobCommands::setNoAi(QcServerState &state, QcCreature &mob, bool noAi)
{
    mob.noAi = noAi;
    if (noAi) {
        // Kept for good, no longer only for a block it carries.
        state.entities().creatures().keep(mob, true);
        mob.keptForBlock = false;
    }
    mob.path.clear();
}

void QcMobCommands::mob(const QcCommandContext &context)
{
    const bool kills = context.args.size() == 2 && context.args[1] == u"kill"_s;
    const std::optional<bool> on = context.args.size() == 3 ? QcCommandArguments::toggle(context.args[2]) : std::nullopt;
    if (!kills && (context.args[1] != u"noai"_s || !on)) {
        context.reply(usage);
        return;
    }

    QcCreature *creature = target(context.player(), context.args[0]);
    if (!creature) {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "No creature found: %1"), {context.args[0]});
        return;
    }
    if (kills) {
        kill(context, *creature);
        return;
    }
    setNoAi(m_state, *creature, *on);
    const QString name = m_state.content().mobs()[creature->type].name;
    if (*on) {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "%1 %2 has no mind now"), {name, QString::number(creature->id)});
    } else {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "%1 %2 has its mind back"), {name, QString::number(creature->id)});
    }
}

void QcMobCommands::kill(const QcCommandContext &context, const QcCreature &creature)
{
    // A blow of the player without loot: a shade dragon dies as it does in a fight (decision E-1262).
    const QString name = m_state.content().mobs()[creature.type].name;
    const QString id = QString::number(creature.id);
    const QcServerClient &player = context.player();
    const quint32 victim = creature.id;
    if (m_state.entities().creatures().damage({.creature = victim, .damage = deadlyBlow, .from = player.motion.position, .attacker = player.id, .knockback = 0.0})) {
        m_state.entities().noteDeath(victim);
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "%1 %2 was killed"), {name, id});
        return;
    }
    const QcCreature *after = m_state.entities().creatures().find(victim);
    if (after && after->dragon && after->dragon->dying()) {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "%1 %2 is dying"), {name, id});
    } else {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "%1 %2 took no harm"), {name, id});
    }
}

QcCreature *QcMobCommands::target(const QcServerClient &client, const QString &word) const
{
    if (word == u"looking"_s) {
        return inView(client);
    }

    bool isId = false;
    const quint32 id = word.toUInt(&isId);
    if (isId) {
        return m_state.entities().creatures().find(id);
    }
    // A kind of creature names the nearest one of it at any distance (a dragon far over the island).
    const std::optional<QcCreatureKindId> kind = word == u"nearest"_s ? std::nullopt : m_state.content().mobKind(QcCommandArguments::qualified(word));
    if (word != u"nearest"_s && !kind) {
        return nullptr;
    }
    const QcCreature *best = nullptr;
    double nearest = kind ? std::numeric_limits<double>::max() : targetRange;
    for (const QcCreature &mob : m_state.entities().creatures().mobs()) {
        const double distance = (mob.motion.position - client.motion.position).length();
        if (!mob.dormant && distance <= nearest && (!kind || mob.type == *kind)) {
            nearest = distance;
            best = &mob;
        }
    }
    return best ? m_state.entities().creatures().find(best->id) : nullptr;
}

QcCreature *QcMobCommands::inView(const QcServerClient &client) const
{
    const double yaw = qDegreesToRadians(static_cast<double>(client.yaw));
    const double pitch = qDegreesToRadians(static_cast<double>(client.pitch));
    const QcVec3 direction{std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    const QcVec3 eye = client.motion.position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0};

    const QcCreature *best = nullptr;
    double nearest = targetRange;
    for (const QcCreature &mob : m_state.entities().creatures().mobs()) {
        const std::optional<QcAabb> box = mob.dormant ? std::nullopt : m_state.entities().boxOf(mob);
        const std::optional<double> distance = box ? QcRaycast::intersectBox(eye, direction, *box, nearest) : std::nullopt;
        if (distance && *distance < nearest) {
            nearest = *distance;
            best = &mob;
        }
    }
    return best ? m_state.entities().creatures().find(best->id) : nullptr;
}
