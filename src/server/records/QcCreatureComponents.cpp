// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/records/QcCreatureComponents.h"

#include "common/inventory/QcItemStack.h"
#include "server/records/QcBarterCodec.h"
#include "server/records/QcEntityCodec.h"
#include "server/records/QcVillagerCodec.h"

#include <algorithm>
#include <tuple>
#include <utility>

namespace {

using Component = QcEntityCodec::Component;
using QcEntityCodec::kindVersion;
using QcEntityCodec::maxTypeName;

// The current versions of the creature components beyond Creature (Component::Effects, Laying).
constexpr quint16 effectsVersion = 1;
constexpr quint16 layingVersion = 1;
constexpr quint16 dragonVersion = 1;

// A component this version reads, by its id, with its reader (`read(stream, version)`).
QcComponentFrames::Known known(Component id, quint16 version, QcComponentFrames::FieldReader read)
{
    return {static_cast<quint16>(id), version, read};
}

// The reader of a component without data: being there sets the mark `field`.
auto mark(bool &field)
{
    return [&field](QDataStream &, quint16) {
        field = true;
        return true;
    };
}

// The reader of a component of one field as it stands.
auto field(auto &value)
{
    return [&value](QDataStream &in, quint16) {
        in >> value;
        return true;
    };
}

// The reader of a component that always reads: `value` takes what `readValue(stream)` returns.
auto readInto(auto &value, auto readValue)
{
    return [&value, readValue](QDataStream &in, quint16) {
        value = readValue(in);
        return true;
    };
}

// Writes a bee's record (decision E-1281).
void writeBee(QDataStream &out, const QcBeeRecord &bee)
{
    const QcBlockPos hive = bee.hive.value_or(QcBlockPos{});
    out << bee.hive.has_value() << static_cast<qint32>(hive.x) << static_cast<qint32>(hive.y) << static_cast<qint32>(hive.z) << bee.pollen
        << bee.stung << static_cast<qint32>(bee.cropsGrown) << static_cast<qint32>(bee.stayOutTicks);
}

// Reads what writeBee() wrote.
QcBeeRecord readBee(QDataStream &in)
{
    QcBeeRecord bee;
    bool hasHive = false;
    qint32 x = 0;
    qint32 y = 0;
    qint32 z = 0;
    qint32 crops = 0;
    qint32 stayOut = 0;
    in >> hasHive >> x >> y >> z >> bee.pollen >> bee.stung >> crops >> stayOut;
    bee.hive = hasHive ? std::optional<QcBlockPos>(QcBlockPos{x, y, z}) : std::nullopt;
    bee.cropsGrown = std::max(0, crops);
    bee.stayOutTicks = std::max(0, stayOut);
    return bee;
}

// Adds the components that set flags or a single field of the creature; returns `components`.
[[nodiscard]] QcComponentFrames::Writer &addMarks(QcComponentFrames::Writer &components, const QcMobManager::Stored &mob)
{
    if (mob.confined) {
        components.add(static_cast<quint16>(Component::Confined), kindVersion, [](QDataStream &) {});
    }
    if (mob.noAi) {
        components.add(static_cast<quint16>(Component::NoAi), kindVersion, [](QDataStream &) {});
    }
    if (mob.saddled) {
        components.add(static_cast<quint16>(Component::Saddle), kindVersion, [](QDataStream &) {});
    }
    if (mob.playerBuilt) {
        components.add(static_cast<quint16>(Component::Golem), kindVersion, [&mob](QDataStream &out) { out << mob.playerBuilt; });
    }
    if (mob.dragonPhase != QcDragonPhase::Circling || mob.dragonTicks != 0) {
        components.add(static_cast<quint16>(Component::Dragon), dragonVersion,
                       [&mob](QDataStream &out) { out << static_cast<quint8>(mob.dragonPhase) << mob.dragonTicks; });
    }
    if (mob.hydraCharge > 0) {
        components.add(static_cast<quint16>(Component::Hydra), kindVersion, [&mob](QDataStream &out) { out << mob.hydraCharge; });
    }
    // Only a creature whose laying timer runs (a timer below 0 is chosen anew when it wakes).
    if (mob.layTimer >= 0.0) {
        components.add(static_cast<quint16>(Component::Laying), layingVersion, [&mob](QDataStream &out) { out << mob.layTimer; });
    }
    if (!mob.name.isEmpty()) {
        components.add(static_cast<quint16>(Component::Name), kindVersion, [&mob](QDataStream &out) { out << mob.name; });
    }
    if (mob.hornsLost > 0) {
        components.add(static_cast<quint16>(Component::Horns), kindVersion, [&mob](QDataStream &out) { out << mob.hornsLost; });
    }
    if (mob.bee) {
        components.add(static_cast<quint16>(Component::Bee), kindVersion, [&mob](QDataStream &out) { writeBee(out, *mob.bee); });
    }
    if (mob.parentUid != 0) {
        components.add(static_cast<quint16>(Component::Family), kindVersion, [&mob](QDataStream &out) {
            const QcChunkPos chunk = mob.parentChunk.value_or(QcChunkPos{});
            out << mob.parentUid << mob.parentChunk.has_value() << static_cast<qint32>(chunk.x) << static_cast<qint32>(chunk.z);
        });
    }
    return components;
}

// Reads the family component: the kept parent's id (0 for none) and the chunk it was last in.
std::pair<quint64, std::optional<QcChunkPos>> readFamily(QDataStream &in)
{
    quint64 parentUid = 0;
    bool known = false;
    qint32 x = 0;
    qint32 z = 0;
    in >> parentUid >> known >> x >> z;
    return {parentUid, known ? std::optional<QcChunkPos>(QcChunkPos{x, z}) : std::nullopt};
}

// Where a dragon stood in its phases when it was saved: the phase and the ticks in it.
struct DragonMarks
{
    QcDragonPhase phase = QcDragonPhase::Circling;
    qint32 ticks = 0;
};

// Reads the dragon component; none for a phase this version does not know or negative ticks.
std::optional<DragonMarks> readDragon(QDataStream &in)
{
    quint8 phase = 0;
    qint32 ticks = 0;
    in >> phase >> ticks;
    if (phase > static_cast<quint8>(QcDragonPhase::Dying) || ticks < 0) {
        return std::nullopt;
    }
    return DragonMarks{static_cast<QcDragonPhase>(phase), ticks};
}

// Reads the tame component (owner, sitting, collar); nothing without an owner, since a tame
// creature without one (or whose owner could not be read) cannot be.
std::optional<QcTameState> readTame(QDataStream &in)
{
    QcTameState state;
    state.owner = QcComponentFrames::readText(in, maxTypeName).value_or(QString());
    in >> state.sitting >> state.collar;
    return state.owner.isEmpty() ? std::nullopt : std::optional<QcTameState>(state);
}

} // namespace

namespace QcCreatureComponents {

std::optional<Read> read(QDataStream &stream, QcMobManager::Stored mob, QcStackReader &stacks)
{
    const auto body = [&mob](QDataStream &in, quint16) {
        in >> mob.health >> mob.breedCooldown >> mob.growUp >> mob.bred;
        return true;
    };
    const auto villager = [&mob](QDataStream &in, quint16 version) {
        mob.villager = QcVillagerCodec::read(in, version);
        return mob.villager.has_value();
    };
    const auto effects = [&mob](QDataStream &in, quint16) {
        const std::optional<QList<QcStatusEffect>> read = QcStatusEffects::read(in);
        mob.effects = read.value_or(QList<QcStatusEffect>());
        return read.has_value();
    };
    QString carried;
    const auto carriedBlock = [&carried, &mob](QDataStream &in, quint16) {
        const std::optional<QString> read = QcComponentFrames::readText(in, maxTypeName);
        carried = read.value_or(QString());
        in >> mob.keptForBlock;
        return read.has_value();
    };
    const auto tame = [&mob](QDataStream &in, quint16) {
        mob.tame = readTame(in);
        return mob.tame.has_value();
    };
    const auto family = [&mob](QDataStream &in, quint16) {
        std::tie(mob.parentUid, mob.parentChunk) = readFamily(in);
        return mob.parentUid != 0;
    };
    const auto name = [&mob](QDataStream &in, quint16) {
        mob.name = QcComponentFrames::readText(in, QcItemData::maxNameLength).value_or(QString());
        return !mob.name.isEmpty();
    };

    const auto dragon = [&mob](QDataStream &in, quint16) {
        const std::optional<DragonMarks> marks = readDragon(in);
        if (marks) {
            mob.dragonPhase = marks->phase;
            mob.dragonTicks = marks->ticks;
        }
        return marks.has_value();
    };
    const auto bartered = [&mob, &stacks](QDataStream &in, quint16) {
        mob.barter = QcBarterCodec::read(in, stacks);
        return mob.barter.has_value();
    };
    std::optional<QcComponentFrames::ReadComponents> components =
        QcComponentFrames::read(stream, {known(Component::Creature, kindVersion, body), known(Component::Villager, QcVillagerCodec::version, villager),
                                         known(Component::Effects, effectsVersion, effects), known(Component::Carried, kindVersion, carriedBlock),
                                         known(Component::Confined, kindVersion, mark(mob.confined)), known(Component::Golem, kindVersion, field(mob.playerBuilt)),
                                         known(Component::Laying, layingVersion, field(mob.layTimer)), known(Component::Tame, kindVersion, tame),
                                         known(Component::NoAi, kindVersion, mark(mob.noAi)), known(Component::Family, kindVersion, family),
                                         known(Component::Name, kindVersion, name), known(Component::Saddle, kindVersion, mark(mob.saddled)),
                                         known(Component::Barter, kindVersion, bartered), known(Component::Hydra, kindVersion, field(mob.hydraCharge)),
                                         known(Component::Dragon, dragonVersion, dragon),
                                         known(Component::Bee, kindVersion, readInto(mob.bee, readBee)),
                                         known(Component::Horns, kindVersion, field(mob.hornsLost))});
    if (!components) {
        return std::nullopt;
    }
    return Read{std::move(mob), std::move(carried), std::move(*components)};
}

QcComponentFrames::Writer &write(QcComponentFrames::Writer &components, const QcMobManager::Stored &mob, const QcContentRegistry &content)
{
    components.add(static_cast<quint16>(Component::Creature), kindVersion,
        [&mob](QDataStream &out) { out << mob.health << mob.breedCooldown << mob.growUp << mob.bred; });
    if (mob.villager) {
        components.add(static_cast<quint16>(Component::Villager), QcVillagerCodec::version,
            [&mob](QDataStream &out) { QcVillagerCodec::write(out, *mob.villager); });
    }
    if (!mob.effects.isEmpty()) {
        components.add(static_cast<quint16>(Component::Effects), effectsVersion, [&mob](QDataStream &out) { QcStatusEffects::write(out, mob.effects); });
    }
    if (mob.carried != qcAirBlockId) {
        const QString state = content.stateName(mob.carried);
        components.add(static_cast<quint16>(Component::Carried), kindVersion, [&state, &mob](QDataStream &out) { out << state << mob.keptForBlock; });
    }
    QcComponentFrames::Writer &marked = addMarks(components, mob);
    if (mob.tame) {
        const QcTameState &tame = *mob.tame;
        marked.add(static_cast<quint16>(Component::Tame), kindVersion, [&tame](QDataStream &out) { out << tame.owner << tame.sitting << tame.collar; });
    }
    if (mob.barter) {
        const QcBarterState &barter = *mob.barter;
        marked.add(static_cast<quint16>(Component::Barter), kindVersion, [&barter, &content](QDataStream &out) { QcBarterCodec::write(out, barter, content); });
    }
    return marked;
}

} // namespace QcCreatureComponents
