// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/mobs/QcMobDefinition.h"
#include "common/content/registry/QcJsonFieldReader.h"
#include "common/core/QcResult.h"

#include <QHash>
#include <QJsonObject>

#include <optional>

/*! \brief Reads one mob definition of a content pack: owns the definition being built and the
    reader of the mob's JSON object.

    The parts run in a fixed order, later parts check fields that earlier parts read (the AI
    checks \c {hostile}, the traits check the AI). The traits of creatures that teleport, carry
    blocks, are tamed, swim or guard a zone are read in QcMobReaderTraits.cpp. */
class QcMobReader
{
public:
    QcMobReader(const QJsonObject &json, const QString &packNamespace);

    /*! Returns the mob definition read from the JSON object, or the first error found. */
    [[nodiscard]] QcResult<QcMobDefinition> read();

private:
    void parseMobStats();
    void parseSpawn();
    void parseSpawnConditions(const QJsonObject &spawn, QcJsonFieldReader &spawnReader);
    void parseSpawnLimits(const QJsonObject &spawn, QcJsonFieldReader &spawnReader);
    void parseExtraSpawns(const QJsonObject &spawn, QcJsonFieldReader &spawnReader);
    void parseKeeping();
    void parseCatch(QcJsonFieldReader &catchReader);
    void parseMobModel();
    void parseVillager();
    void parseAi();
    void parseFighting();
    void parseHostileTraits();
    void parseMobSounds();
    // "family" and "hover" (decision E-839).
    void parseFamily();
    void checkWaterSpawns();

    // QcMobReaderTraits.cpp: "gaze", "teleport", "carries", "waterDamage", companions, water
    // creatures, milking, crumbling, guarding and drinking.
    void parseCreatureTraits();
    void parseCompanions();
    void parseNetherTraits();
    void parseGoldFolkTraits();
    void parseWaterAndMilk();
    void parseGuardian();

    // QcMobReaderBoss.cpp: "hydra" and "bossBar" (decisions E-1125, E-1127).
    void parseBoss();
    // QcMobReaderDragon.cpp: "dragon", "crystal" and "hitboxes" (decisions E-1230 to E-1232).
    void parseDragon();
    // QcMobReaderShell.cpp: "shell", "hunts" and "lifeSeconds" (decisions E-1210, E-1213).
    void parseEndTraits();
    // QcMobReaderMountain.cpp: "ram", "leap", "variantOf", "frostDamage" and "treadsSnow"
    // (decisions E-1505 to E-1507).
    void parseMountainTraits();
    // QcMobReaderJoints.cpp: "joints" (decision E-1237), returning the index of each name, and the
    // joint a model part names (-1 for none; nullopt after a failure).
    QHash<QString, int> parseJoints();
    std::optional<int> jointOf(const QJsonObject &part, const QHash<QString, int> &joints);

    const QJsonObject &m_json;
    const QString &m_namespace;
    QcJsonFieldReader m_reader;
    QcMobDefinition m_mob;
};
