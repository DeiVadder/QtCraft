// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The advancements of the content (decision E-923): parsing and validation, mods adding,
// replacing and switching off advancements by name, the requirement groups, the base tree, the
// content sync, the saved progress and the protocol message with its bounds; the tabs of the tree
// view (decision E-1585): parsing, mods adding tabs, the default tab, the content sync, and saved
// progress from before the tabs.

#include "common/content/loader/QcBaseContent.h"
#include "common/content/loader/QcContentPackLoader.h"
#include "common/content/registry/QcAdvancementParser.h"
#include "common/content/registry/QcAdvancementSerializer.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/content/registry/QcContentSerializer.h"
#include "common/gameplay/QcAdvancementProgress.h"
#include "common/protocol/QcProtocol.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

#include <array>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

void writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
}

QString writePack(const QString &root, const QString &id, const QList<std::pair<QString, QByteArray>> &files)
{
    const QString directory = QDir(root).filePath(id);
    writeFile(QDir(directory).filePath(u"pack.json"_s), u"{\"id\": \"%1\", \"version\": \"1.0.0\"}"_s.arg(id).toUtf8());
    for (const auto &[path, content] : files) {
        writeFile(QDir(directory).filePath(path), content);
    }
    return directory;
}

struct Loaded
{
    std::shared_ptr<QcContentRegistry> content;
    QStringList warnings;
};

// The base pack and then `packs` in that order, finished; only the warnings of the packs and finish().
Loaded load(const QStringList &packs)
{
    Loaded loaded{std::make_shared<QcContentRegistry>(), {}};
    if (!QcBaseContent::loadInto(*loaded.content)) {
        return loaded;
    }
    for (const QString &pack : packs) {
        const QcResult<QcLoadedPack> read = QcContentPackLoader::load(pack, *loaded.content);
        loaded.warnings += read ? read->warnings : QStringList{read.error()};
    }
    loaded.warnings += loaded.content->finish();
    return loaded;
}

bool anyContains(const QStringList &warnings, const QString &text)
{
    return std::ranges::any_of(warnings, [&text](const QString &warning) { return warning.contains(text); });
}

QcResult<QcAdvancementDefinition> parse(const QByteArray &json)
{
    return QcAdvancementParser::parseAdvancement(QJsonDocument::fromJson(json).object(), u"mymod"_s);
}

QcResult<QcMessage> roundTrip(const QcMessage &message)
{
    return QcProtocol::decode(QcProtocol::encode(message), QcProtocol::Peer::Server);
}

// Every advancement of the base game in 1.1.0 (before the tabs, dev 17d2a58) with its criteria,
// "<name>:<criterion>,<criterion>": what player files of that time hold.
constexpr std::array<const char *, 66> progressBeforeTabs{
    "adventure:log",
    "ancient_debris:ancient_debris",
    "archery:bow",
    "barter:barter",
    "bastion:bastion",
    "beacon:constructed",
    "beaconator:constructed",
    "bee_our_guest:harvested",
    "boat:ride",
    "bottled_breath:breath",
    "bread:bread",
    "breeding:bred",
    "brewing:potion",
    "bright_words:oak,spruce,birch,jungle,cherry,crimson,warped",
    "cave_explorer:lush_caves,dripstone_caves",
    "charred_skull:skull",
    "cooked_food:cooked_beef,cooked_porkchop,cooked_chicken,cooked_mutton,cooked_cod,cooked_salmon,baked_potato",
    "crafting_table:table",
    "crystal_clear:shard",
    "cutest_hunter:caught",
    "deep_down:deep",
    "diamond_armour:diamond_helmet,diamond_chestplate,diamond_leggings,diamond_boots",
    "diamonds:diamond",
    "ember_rod:ember_rod",
    "enchanter:enchant",
    "end_city:city",
    "enter_end:entered",
    "enter_end_gateway:entered",
    "enter_nether:entered",
    "farming:wooden_hoe,stone_hoe,iron_hoe,golden_hoe,diamond_hoe",
    "fortress:fortress",
    "full_anchor:full",
    "furnace:furnace",
    "high_flight:wings",
    "iron:iron",
    "iron_armour:iron_helmet,iron_chestplate,iron_leggings,iron_boots",
    "iron_pickaxe:pickaxe",
    "kill_dragon:killed",
    "kill_hydra:killed",
    "level_thirty:level",
    "map:map",
    "minecart:ride",
    "monster_hunter:zombie,skeleton,spider,cave_spider,husk,stray,drowned,witch,slime,silverfish",
    "mountain_top:high",
    "nether_biomes:nether_wastes,crimson_forest,warped_forest,soul_sand_valley,basalt_deltas",
    "netherite_armour:netherite_helmet,netherite_chestplate,netherite_leggings,netherite_boots",
    "next_brood:egg",
    "obsidian:obsidian",
    "potion_cocktail:speed,slowness,strength,weakness,regeneration,poison,fire_resistance,night_vision,invisibility,water_breathing",
    "respawn_dragon:summoned",
    "return_fireball:returned",
    "shelter:bed",
    "sniper_duel:skeleton",
    "soul_anchor:charge_1,charge_2,charge_3,charge_4",
    "sticky_situation:slid",
    "stone_age:stone",
    "stone_tools:pickaxe",
    "stronghold:stronghold",
    "summon_hydra:summoned",
    "take_aim:shot",
    "tame:tamed",
    "torch:torch",
    "trade:trade",
    "view_from_above:levitation",
    "village:village",
    "wooden_pickaxe:pickaxe",
};

QcResult<QcAdvancementTab> parseTab(const QByteArray &json)
{
    return QcAdvancementParser::parseTab(QJsonDocument::fromJson(json).object(), u"mymod"_s);
}

} // namespace

class TestAdvancementContent : public QObject
{
    Q_OBJECT

private slots:
    void parsesEveryField()
    {
        // "\u0023" is '#' in JSON: moc stops reading the file at a '#' inside a raw string.
        const QcResult<QcAdvancementDefinition> parsed = parse(R"({"name": "gem", "parent": "qtcraft:iron", "icon": "gem",
            "frame": "challenge", "hidden": true, "handbook": "item:gem",
            "criteria": {"a": {"trigger": "item_obtained", "conditions": {"item": "\u0023gems", "count": 3}},
                         "b": {"trigger": "location", "conditions": {"biome": "qtcraft:desert", "minY": 10, "maxY": 40}},
                         "c": {"trigger": "impossible"}},
            "requirements": [["a", "b"], ["c"]]})");
        QVERIFY2(parsed.has_value(), qPrintable(parsed ? QString() : parsed.error()));
        QCOMPARE(parsed->name, u"mymod:gem"_s);
        QCOMPARE(parsed->parent, u"qtcraft:iron"_s);
        QCOMPARE(parsed->icon, u"mymod:gem"_s);
        QCOMPARE(parsed->frame, QcAdvancementFrame::Challenge);
        QVERIFY(parsed->hidden);
        QCOMPARE(parsed->handbook, u"item:mymod:gem"_s);
        QCOMPARE(parsed->titleKey, u"advancement.mymod.gem"_s);
        QCOMPARE(parsed->descriptionKey, u"advancement.mymod.gem.description"_s);
        QCOMPARE(parsed->criteria.size(), 3);
        const QcAdvancementCriterion *a = parsed->criterion(u"a"_s);
        QVERIFY(a);
        QCOMPARE(a->trigger, QcAdvancementTrigger::ItemObtained);
        QCOMPARE(a->conditions.item, u"#mymod:gems"_s);
        QCOMPARE(a->conditions.count, 3);
        const QcAdvancementCriterion *b = parsed->criterion(u"b"_s);
        QCOMPARE(b->conditions.biome, u"qtcraft:desert"_s);
        QCOMPARE(b->conditions.minY, std::optional<int>(10));
        QCOMPARE(b->conditions.maxY, std::optional<int>(40));
        QCOMPARE(parsed->requirements, (QList<QStringList>{{u"a"_s, u"b"_s}, {u"c"_s}}));
    }

    void refusesBrokenFiles_data()
    {
        QTest::addColumn<QByteArray>("json");
        QTest::addColumn<QString>("reason");
        const QByteArray criteria = R"("criteria": {"a": {"trigger": "impossible"}})";
        QTest::newRow("no icon") << QByteArray(R"({"name": "x", )" + criteria + "}") << u"'icon' is required"_s;
        QTest::newRow("no criteria") << QByteArray(R"({"name": "x", "icon": "stick"})") << u"'criteria'"_s;
        QTest::newRow("unknown trigger") << QByteArray(R"({"name": "x", "icon": "stick", "criteria": {"a": {"trigger": "fly"}}})")
                                         << u"unknown trigger 'fly'"_s;
        QTest::newRow("foreign condition") << QByteArray(R"({"name": "x", "icon": "stick", "criteria": {"a": {"trigger": "block_placed",
                                                         "conditions": {"entity": "cow"}}}})")
                                           << u"has no condition 'entity'"_s;
        QTest::newRow("unknown frame") << QByteArray(R"({"name": "x", "icon": "stick", "frame": "epic", )" + criteria + "}") << u"unknown 'frame'"_s;
        QTest::newRow("bad handbook") << QByteArray(R"({"name": "x", "icon": "stick", "handbook": "page:x", )" + criteria + "}") << u"'handbook'"_s;
        QTest::newRow("requirement of nothing") << QByteArray(R"({"name": "x", "icon": "stick", "requirements": [["b"]], )" + criteria + "}")
                                                << u"'requirements'"_s;
        QTest::newRow("bad vehicle") << QByteArray(R"({"name": "x", "icon": "stick", "criteria": {"a": {"trigger": "ride_vehicle",
                                                   "conditions": {"vehicle": "horse"}}}})")
                                     << u"'vehicle'"_s;
        QTest::newRow("bad structure") << QByteArray(R"({"name": "x", "icon": "stick", "criteria": {"a": {"trigger": "location",
                                                     "conditions": {"structure": "temple"}}}})")
                                       << u"'structure'"_s;
    }

    void refusesBrokenFiles()
    {
        QFETCH(QByteArray, json);
        QFETCH(QString, reason);
        const QcResult<QcAdvancementDefinition> parsed = parse(json);
        QVERIFY(!parsed);
        QVERIFY2(parsed.error().contains(reason), qPrintable(parsed.error()));
    }

    void requirementsGroupAllAndAny()
    {
        QcResult<QcAdvancementDefinition> all = parse(R"({"name": "x", "icon": "stick", "criteria": {"a": {"trigger": "impossible"},
            "b": {"trigger": "impossible"}}})");
        QVERIFY(all);
        QVERIFY(!all->isDone({u"a"_s}));
        QVERIFY(all->isDone({u"a"_s, u"b"_s}));

        QcResult<QcAdvancementDefinition> any = parse(R"({"name": "x", "icon": "stick", "requirements": "any",
            "criteria": {"a": {"trigger": "impossible"}, "b": {"trigger": "impossible"}}})");
        QVERIFY(any);
        QVERIFY(any->isDone({u"b"_s}));
        QVERIFY(!any->isDone({}));

        QcResult<QcAdvancementDefinition> groups = parse(R"({"name": "x", "icon": "stick", "requirements": [["a", "b"], ["c"]],
            "criteria": {"a": {"trigger": "impossible"}, "b": {"trigger": "impossible"}, "c": {"trigger": "impossible"}}})");
        QVERIFY(groups);
        QVERIFY(!groups->isDone({u"a"_s, u"b"_s}));
        QVERIFY(groups->isDone({u"b"_s, u"c"_s}));
        QVERIFY(!groups->isDone({u"c"_s}));
        QVERIFY(!groups->isDone({u"unknown"_s, u"c"_s}));
    }

    void baseTreeLoadsWithoutWarnings()
    {
        const QcResult<QcBaseContent::Loaded> base = QcBaseContent::load();
        QVERIFY(base);
        QVERIFY2(base->warnings.isEmpty(), qPrintable(base->warnings.join(u'\n')));
        const QcAdvancementCatalog &advancements = base->registry->advancements();
        QVERIFY(advancements.items().size() >= 20 && advancements.items().size() <= 90);

        // One root; every advancement leads into the handbook and is translated in both languages.
        int roots = 0;
        for (const QcAdvancementDefinition &advancement : advancements.items()) {
            roots += advancement.parent.isEmpty() ? 1 : 0;
            QVERIFY2(!advancement.handbook.isEmpty(), qPrintable(advancement.name));
            QVERIFY(base->registry->translations().has(advancement.titleKey, u"de"_s));
            QVERIFY(base->registry->translations().has(advancement.descriptionKey, u"de"_s));
        }
        QCOMPARE(roots, 1);
        QCOMPARE(advancements.find(u"qtcraft:diamond_armour"_s)->frame, QcAdvancementFrame::Challenge);
    }

    void modsAddReplaceAndSwitchOff()
    {
        QTemporaryDir dir;
        const QString mod = writePack(dir.path(), u"guide"_s,
                                      {{u"advancements/furnace.json"_s, R"({"name": "qtcraft:furnace", "disabled": true})"},
                                       {u"advancements/crafting_table.json"_s, R"({"name": "qtcraft:crafting_table", "parent": "qtcraft:adventure",
                                           "icon": "qtcraft:crafting_table", "frame": "goal",
                                           "criteria": {"placed": {"trigger": "block_placed", "conditions": {"block": "qtcraft:crafting_table"}}}})"},
                                       {u"advancements/ruby.json"_s, R"({"name": "ruby", "parent": "qtcraft:iron", "icon": "qtcraft:stick",
                                           "handbook": "chapter:nothing", "criteria": {"x": {"trigger": "entity_killed", "conditions": {"entity": "dragon"}}}})"}});
        const Loaded loaded = load({mod});
        const QcAdvancementCatalog &advancements = loaded.content->advancements();

        QVERIFY(!advancements.find(u"qtcraft:furnace"_s));
        // The furnace's children hang on its parent now.
        QCOMPARE(advancements.find(u"qtcraft:iron"_s)->parent, u"qtcraft:stone_age"_s);
        QCOMPARE(advancements.find(u"qtcraft:cooked_food"_s)->parent, u"qtcraft:stone_age"_s);

        const QcAdvancementDefinition *table = advancements.find(u"qtcraft:crafting_table"_s);
        QCOMPARE(table->frame, QcAdvancementFrame::Goal);
        QCOMPARE(table->criteria.constFirst().trigger, QcAdvancementTrigger::BlockPlaced);

        QVERIFY(advancements.find(u"guide:ruby"_s));
        QVERIFY2(anyContains(loaded.warnings, u"the handbook has no entry 'chapter:guide:nothing'"_s), qPrintable(loaded.warnings.join(u'\n')));
        QVERIFY(anyContains(loaded.warnings, u"criterion 'x' names 'guide:dragon'"_s));
        QVERIFY(anyContains(loaded.warnings, u"no English text for 'advancement.guide.ruby'"_s));
    }

    void unknownParentsAndLoopsBecomeRoots()
    {
        QTemporaryDir dir;
        const QByteArray criteria = R"("criteria": {"a": {"trigger": "impossible"}})";
        const QString mod = writePack(dir.path(), u"loops"_s,
                                      {{u"advancements/a.json"_s, R"({"name": "a", "parent": "b", "icon": "qtcraft:stick", )" + criteria + "}"},
                                       {u"advancements/b.json"_s, R"({"name": "b", "parent": "a", "icon": "qtcraft:stick", )" + criteria + "}"},
                                       {u"advancements/c.json"_s, R"({"name": "c", "parent": "missing", "icon": "qtcraft:stick", )" + criteria + "}"}});
        const Loaded loaded = load({mod});
        const QcAdvancementCatalog &advancements = loaded.content->advancements();
        QVERIFY(anyContains(loaded.warnings, u"advancement 'loops:c': no parent 'loops:missing'"_s));
        QVERIFY(anyContains(loaded.warnings, u"its parents form a loop"_s));
        QVERIFY(advancements.find(u"loops:c"_s)->parent.isEmpty());
        // Exactly one of the loop becomes a root, the other hangs on it.
        QCOMPARE(advancements.find(u"loops:a"_s)->parent.isEmpty() + advancements.find(u"loops:b"_s)->parent.isEmpty(), 1);
    }

    void contentSyncCarriesTheTreeWithoutTriggers()
    {
        const QcResult<QcBaseContent::Loaded> base = QcBaseContent::load();
        QVERIFY(base);
        QByteArray bytes;
        QDataStream out(&bytes, QIODevice::WriteOnly);
        base->registry->writeTo(out);
        QDataStream in(bytes);
        const QcResult<QcContentRegistry> received = QcContentRegistry::readFrom(in);
        QVERIFY2(received, qPrintable(received ? QString() : received.error()));

        const QList<QcAdvancementDefinition> &sent = base->registry->advancements().items();
        const QList<QcAdvancementDefinition> &got = received->advancements().items();
        QCOMPARE(got.size(), sent.size());
        for (qsizetype i = 0; i < sent.size(); ++i) {
            QCOMPARE(got[i].name, sent[i].name);
            QCOMPARE(got[i].parent, sent[i].parent);
            QCOMPARE(got[i].icon, sent[i].icon);
            QCOMPARE(got[i].handbook, sent[i].handbook);
            QCOMPARE(got[i].frame, sent[i].frame);
            QCOMPARE(got[i].requirements, sent[i].requirements);
            QCOMPARE(got[i].criteria.size(), sent[i].criteria.size());
            QCOMPARE(got[i].criteria.constFirst().trigger, QcAdvancementTrigger::Impossible);
        }
    }

    void progressBytesKeepUnknownAdvancements()
    {
        QcAdvancementProgress progress;
        QVERIFY(progress.grant(u"qtcraft:iron"_s, u"iron"_s));
        QVERIFY(progress.grant(u"othermod:gone"_s, u"x"_s));
        QVERIFY(!progress.grant(u"othermod:gone"_s, u"x"_s));
        const std::optional<QcAdvancementProgress> read = QcAdvancementProgress::fromBytes(progress.bytes());
        QVERIFY(read);
        QCOMPARE(*read, progress);
        QCOMPARE(read->advancements(), (QStringList{u"othermod:gone"_s, u"qtcraft:iron"_s}));

        // A later format may append fields; they are left out.
        QByteArray later = progress.bytes();
        later.append("trailing");
        QCOMPARE(QcAdvancementProgress::fromBytes(later), progress);
        QVERIFY(!QcAdvancementProgress::fromBytes(QByteArray("\x00\x01\xff\xff\xff\xff", 6)));
    }

    void progressBoundsHold()
    {
        QcAdvancementProgress progress;
        for (int i = 0; i < QcAdvancementDefinition::maxCriteria; ++i) {
            QVERIFY(progress.grant(u"a"_s, QString::number(i)));
        }
        QVERIFY(!progress.grant(u"a"_s, u"one too many"_s));
        QVERIFY(!progress.grant(QString(QcAdvancementProgress::maxNameLength + 1, u'a'), u"x"_s));
    }

    void protocolMessageRoundTrips()
    {
        const QcMsg::AdvancementProgress message{true, {{u"qtcraft:iron"_s, {u"iron"_s}, true, true}, {u"qtcraft:map"_s, {}, false, false}}};
        const QcResult<QcMessage> decoded = roundTrip(message);
        QVERIFY(decoded);
        const auto *got = std::get_if<QcMsg::AdvancementProgress>(&*decoded);
        QVERIFY(got);
        QCOMPARE(got->reset, true);
        QCOMPARE(got->entries, message.entries);
        // Only the server sends it.
        QVERIFY(!QcProtocol::decode(QcProtocol::encode(message), QcProtocol::Peer::Client));
    }

    void protocolMessageBoundsHold()
    {
        QcMsg::AdvancementProgress tooMany;
        tooMany.entries = QList<QcMsg::AdvancementProgress::Entry>(QcMsg::AdvancementProgress::maxEntries + 1, {u"a"_s, {}, false, false});
        QVERIFY(!roundTrip(tooMany));

        QStringList criteria;
        for (int i = 0; i <= QcMsg::AdvancementProgress::maxCriteria; ++i) {
            criteria.append(QString::number(i));
        }
        QVERIFY(!roundTrip(QcMsg::AdvancementProgress{false, {{u"a"_s, criteria, false, false}}}));
        QVERIFY(!roundTrip(QcMsg::AdvancementProgress{false, {{QString(QcMsg::AdvancementProgress::maxNameLength + 1, u'a'), {}, false, false}}}));
        QVERIFY(!roundTrip(QcMsg::AdvancementProgress{false, {{QString(), {}, false, false}}}));
    }

    // A forged count of strings fails the read instead of reserving room for four billion of them
    // (QDataStream's own QStringList operator would abort the program).
    void forgedCountsFailTheRead()
    {
        constexpr quint32 forged = 0xfffffff0u;

        QByteArray frame;
        QDataStream message(&frame, QIODevice::WriteOnly);
        message.setVersion(QDataStream::Qt_6_8);
        message << static_cast<quint16>(QcMessage(QcMsg::AdvancementProgress{}).index()) << false << quint32{1} << u"qtcraft:iron"_s << forged;
        QVERIFY(!QcProtocol::decode(frame, QcProtocol::Peer::Server));

        QByteArray progress;
        QDataStream saved(&progress, QIODevice::WriteOnly);
        saved.setVersion(QDataStream::Qt_6_8);
        saved << quint16{1} << quint32{1} << u"qtcraft:iron"_s << forged;
        QVERIFY(!QcAdvancementProgress::fromBytes(progress));

        // The content sync: the criteria of an advancement, then a requirement group.
        for (const bool inGroup : {false, true}) {
            QByteArray content;
            QDataStream sync(&content, QIODevice::WriteOnly);
            sync.setVersion(QDataStream::Qt_6_8);
            sync << quint32{0} << quint32{1} << u"qtcraft:iron"_s << QString() << u"qtcraft:iron_ingot"_s << u"t"_s << u"d"_s << QString() << quint8{0}
                 << false << QString();
            if (inGroup) {
                sync << QStringList{u"iron"_s} << quint32{1} << forged;
            } else {
                sync << forged;
            }
            QDataStream in(content);
            in.setVersion(QDataStream::Qt_6_8);
            QcContentRegistry registry;
            QVERIFY2(!QcAdvancementSerializer::read(in, registry), inGroup ? "requirement group" : "criteria");
        }

        // A requirement group must name criteria of the advancement, as the parser makes them.
        const auto readsGroup = [](const QStringList &group) {
            QByteArray content;
            QDataStream sync(&content, QIODevice::WriteOnly);
            sync.setVersion(QDataStream::Qt_6_8);
            sync << quint32{0} << quint32{1} << u"qtcraft:iron"_s << QString() << u"qtcraft:iron_ingot"_s << u"t"_s << u"d"_s << QString() << quint8{0}
                 << false << QString();
            sync << QStringList{u"iron"_s} << quint32{1} << group;
            QDataStream in(content);
            in.setVersion(QDataStream::Qt_6_8);
            QcContentRegistry registry;
            return QcAdvancementSerializer::read(in, registry).has_value();
        };
        QVERIFY(readsGroup({u"iron"_s}));
        QVERIFY(!readsGroup({u"gold"_s}));
        QVERIFY(!readsGroup({}));
    }

    // The table of tabs in the content sync (decision E-1585): a forged count, and a tab without a
    // name.
    void forgedTabsFailTheRead()
    {
        constexpr quint32 forged = 0xfffffff0u;
        for (const bool named : {false, true}) {
            QByteArray content;
            QDataStream sync(&content, QIODevice::WriteOnly);
            sync.setVersion(QDataStream::Qt_6_8);
            if (named) {
                sync << quint32{1} << QString() << u"qtcraft:book"_s << u"t"_s << qint32{0};
            } else {
                sync << forged;
            }
            QDataStream in(content);
            in.setVersion(QDataStream::Qt_6_8);
            QcContentRegistry registry;
            QVERIFY2(!QcAdvancementSerializer::read(in, registry), named ? "tab without a name" : "tab count");
        }
    }

    // The conditions of the Nether branch (decisions E-1160 to E-1163) take names of the pack.
    void netherConditionsAreQualified()
    {
        const QcResult<QcAdvancementDefinition> parsed = parse(R"({"name": "x", "icon": "stick", "criteria": {
            "a": {"trigger": "location", "conditions": {"dimension": "nether", "structure": "bastion"}},
            "b": {"trigger": "changed_dimension", "conditions": {"dimension": "qtcraft:nether"}},
            "c": {"trigger": "entity_killed", "conditions": {"entity": "qtcraft:wailer", "projectile": "qtcraft:fireball"}},
            "d": {"trigger": "bartered", "conditions": {"entity": "qtcraft:tuskling", "item": "qtcraft:gold_ingot"}}}})");
        QVERIFY2(parsed.has_value(), qPrintable(parsed ? QString() : parsed.error()));
        QCOMPARE(parsed->criterion(u"a"_s)->conditions.dimension, u"mymod:nether"_s);
        QCOMPARE(parsed->criterion(u"a"_s)->conditions.structure, u"bastion"_s);
        QCOMPARE(parsed->criterion(u"b"_s)->trigger, QcAdvancementTrigger::ChangedDimension);
        QCOMPARE(parsed->criterion(u"c"_s)->conditions.projectile, u"qtcraft:fireball"_s);
        QCOMPARE(parsed->criterion(u"d"_s)->trigger, QcAdvancementTrigger::Bartered);
        QCOMPARE(parsed->criterion(u"d"_s)->conditions.item, u"qtcraft:gold_ingot"_s);
    }

    void minYAboveMaxYIsRefused()
    {
        const QcResult<QcAdvancementDefinition> parsed = parse(R"({"name": "x", "icon": "stick", "criteria": {"a": {"trigger": "location",
            "conditions": {"minY": 50, "maxY": 10}}}})");
        QVERIFY(!parsed);
        QVERIFY2(parsed.error().contains(u"'minY' is above 'maxY'"_s), qPrintable(parsed.error()));
    }

    void parsesTabs()
    {
        const QcResult<QcAdvancementTab> tab = parseTab(R"({"name": "magic", "icon": "wand"})");
        QVERIFY2(tab, qPrintable(tab ? QString() : tab.error()));
        QCOMPARE(tab->name, u"mymod:magic"_s);
        QCOMPARE(tab->icon, u"mymod:wand"_s);
        QCOMPARE(tab->titleKey, u"advancement_tab.mymod.magic"_s);
        QCOMPARE(tab->order, 0);
        const QcResult<QcAdvancementTab> ordered = parseTab(R"({"name": "x", "icon": "qtcraft:book", "order": -5, "title": "my.title"})");
        QVERIFY(ordered);
        QCOMPARE(ordered->order, -5);
        QCOMPARE(ordered->titleKey, u"my.title"_s);

        QVERIFY(!parseTab(R"({"icon": "qtcraft:book"})"));
        QVERIFY(parseTab(R"({"name": "x"})").error().contains(u"'icon' is required"_s));
        QVERIFY(!parseTab(R"({"name": "x", "icon": "qtcraft:book", "order": 10001})"));

        const QcResult<QcAdvancementDefinition> advancement = parse(R"({"name": "a", "tab": "magic", "icon": "qtcraft:stick",
            "criteria": {"a": {"trigger": "impossible"}}})");
        QVERIFY(advancement);
        QCOMPARE(advancement->tab, u"mymod:magic"_s);
    }

    // The base game's tabs in their order, translated, and the roots of each.
    void baseTabs()
    {
        const QcResult<QcBaseContent::Loaded> base = QcBaseContent::load();
        QVERIFY(base);
        const QcAdvancementCatalog &advancements = base->registry->advancements();
        QStringList names;
        for (const QcAdvancementTab &tab : advancements.tabs()) {
            names.append(tab.name);
            QVERIFY(base->registry->translations().has(tab.titleKey, u"de"_s));
        }
        QCOMPARE(names, (QStringList{u"qtcraft:overworld"_s, u"qtcraft:nether"_s, u"qtcraft:end"_s, u"qtcraft:adventure"_s,
                                     u"qtcraft:husbandry"_s, QcAdvancementTab::defaultTab()}));

        const auto tabOf = [&advancements](const char *name) { return advancements.find(u"qtcraft:"_s + QLatin1StringView(name))->tab; };
        QCOMPARE(tabOf("adventure"), u"qtcraft:overworld"_s);
        QCOMPARE(tabOf("obsidian"), u"qtcraft:overworld"_s);
        QCOMPARE(tabOf("enter_nether"), u"qtcraft:nether"_s);
        QCOMPARE(tabOf("beaconator"), u"qtcraft:nether"_s);
        QCOMPARE(tabOf("stronghold"), u"qtcraft:end"_s);
        QCOMPARE(tabOf("view_from_above"), u"qtcraft:end"_s);
        QCOMPARE(tabOf("trade"), u"qtcraft:adventure"_s);
        QCOMPARE(tabOf("sniper_duel"), u"qtcraft:adventure"_s);
        QCOMPARE(tabOf("cutest_hunter"), u"qtcraft:husbandry"_s);
        // Nothing of the base game in the default tab.
        QVERIFY(std::ranges::none_of(advancements.items(), [](const auto &advancement) { return advancement.tab == QcAdvancementTab::defaultTab(); }));
    }

    // A mod adds a tab between the base game's, gives its tree to it, hangs a step below a base
    // advancement (its tab), and leaves a root without a tab (the default tab); an unknown tab is a
    // warning and the default.
    void modsAddTabs()
    {
        QTemporaryDir dir;
        const QByteArray criteria = R"("criteria": {"a": {"trigger": "impossible"}})";
        const QString mod = writePack(dir.path(), u"magic"_s,
                                      {{u"advancement_tabs/spells.json"_s, R"({"name": "spells", "icon": "qtcraft:book", "order": 25})"},
                                       {u"lang/en.json"_s, R"({"advancement_tab.magic.spells": "Spells"})"},
                                       {u"advancements/first.json"_s, R"({"name": "first", "tab": "spells", "icon": "qtcraft:stick", )" + criteria + "}"},
                                       {u"advancements/second.json"_s, R"({"name": "second", "parent": "first", "icon": "qtcraft:stick", )" + criteria + "}"},
                                       {u"advancements/hot.json"_s, R"({"name": "hot", "parent": "qtcraft:enter_nether", "icon": "qtcraft:stick", )" + criteria + "}"},
                                       {u"advancements/lone.json"_s, R"({"name": "lone", "icon": "qtcraft:stick", )" + criteria + "}"},
                                       {u"advancements/lost.json"_s, R"({"name": "lost", "tab": "nowhere", "icon": "qtcraft:stick", )" + criteria + "}"}});
        const Loaded loaded = load({mod});
        const QcAdvancementCatalog &advancements = loaded.content->advancements();
        QCOMPARE(advancements.tabs()[2].name, u"magic:spells"_s);
        QCOMPARE(advancements.find(u"magic:first"_s)->tab, u"magic:spells"_s);
        QCOMPARE(advancements.find(u"magic:second"_s)->tab, u"magic:spells"_s);
        QCOMPARE(advancements.find(u"magic:hot"_s)->tab, u"qtcraft:nether"_s);
        QCOMPARE(advancements.find(u"magic:lone"_s)->tab, QcAdvancementTab::defaultTab());
        QCOMPARE(advancements.find(u"magic:lost"_s)->tab, QcAdvancementTab::defaultTab());
        QVERIFY2(anyContains(loaded.warnings, u"advancement 'magic:lost': no tab 'magic:nowhere'"_s), qPrintable(loaded.warnings.join(u'\n')));
        QVERIFY(!anyContains(loaded.warnings, u"advancement tab 'magic:spells'"_s));
    }

    // Content without any tab (a mod set without the base game) gets the default tab.
    void theDefaultTabIsAlwaysThere()
    {
        QcContentRegistry registry;
        QcAdvancementDefinition root;
        root.name = u"t:root"_s;
        root.icon = u"qtcraft:stick"_s;
        registry.advancements().add(root);
        // Warnings only about the empty content (no icon item, no texts).
        QVERIFY(!registry.advancements().resolve(registry).isEmpty());
        QCOMPARE(registry.advancements().tabs().size(), qsizetype{1});
        QCOMPARE(registry.advancements().tabs().constFirst().name, QcAdvancementTab::defaultTab());
        QCOMPARE(registry.advancements().find(u"t:root"_s)->tab, QcAdvancementTab::defaultTab());
    }

    void contentSyncCarriesTheTabs()
    {
        const QcResult<QcBaseContent::Loaded> base = QcBaseContent::load();
        QVERIFY(base);
        QByteArray bytes;
        QDataStream out(&bytes, QIODevice::WriteOnly);
        base->registry->writeTo(out);
        QDataStream in(bytes);
        const QcResult<QcContentRegistry> received = QcContentRegistry::readFrom(in);
        QVERIFY2(received, qPrintable(received ? QString() : received.error()));
        QCOMPARE(received->advancements().tabs(), base->registry->advancements().tabs());
        const QList<QcAdvancementDefinition> &sent = base->registry->advancements().items();
        for (qsizetype i = 0; i < sent.size(); ++i) {
            QCOMPARE(received->advancements().items()[i].tab, sent[i].tab);
        }
    }

    // A player file from before the tabs: every advancement it names is still there with the same
    // criteria, so the saved progress counts as before.
    void progressFromBeforeTheTabsStillCounts()
    {
        const QcResult<QcBaseContent::Loaded> base = QcBaseContent::load();
        QVERIFY(base);
        QcAdvancementProgress saved;
        for (const char *text : progressBeforeTabs) {
            const QString entry = QString::fromLatin1(text);
            const QString name = u"qtcraft:"_s + entry.section(u':', 0, 0);
            for (const QString &criterion : entry.section(u':', 1).split(u',')) {
                QVERIFY(saved.grant(name, criterion));
            }
        }
        const std::optional<QcAdvancementProgress> read = QcAdvancementProgress::fromBytes(saved.bytes());
        QVERIFY(read);

        const QcAdvancementCatalog &advancements = base->registry->advancements();
        QCOMPARE(advancements.items().size(), static_cast<qsizetype>(progressBeforeTabs.size()));
        for (const QString &name : read->advancements()) {
            const QcAdvancementDefinition *advancement = advancements.find(name);
            QVERIFY2(advancement, qPrintable(name));
            QVERIFY2(read->isDone(*advancement), qPrintable(name));
            QCOMPARE(read->criteria(name).size(), advancement->criteria.size());
        }
    }
};

QTEST_GUILESS_MAIN(TestAdvancementContent)
#include "test_advancement_content.moc"
