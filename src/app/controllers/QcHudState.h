// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/controllers/QcChatFeed.h"
#include "app/controllers/QcHeldMap.h"
#include "app/controllers/QcScreenState.h"
#include "app/debug/QcDebugHud.h"
#include "app/models/QcBossBarModel.h"
#include "app/models/QcWorldLabelModel.h"
#include "common/geometry/QcChunkPos.h"
#include "common/geometry/QcVec3.h"
#include "common/world/QcWorldLabel.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

class QcContentRegistry;
class QcSettingsController;
struct QcClientEntity;
struct QcSessionParts;

// HUD texts that change while playing (GameController.hud): what the crosshair points at with the
// mining progress, the time of day, the dial of a held compass or clock, the debug display and the
// chat lines (QcChatFeed).
class QcHudState : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(HudState)
    QML_UNCREATABLE("Provided by GameController.hud")
    Q_PROPERTY(double miningProgress READ miningProgress NOTIFY frameStateChanged FINAL)
    Q_PROPERTY(QString targetLabel READ targetLabel NOTIFY frameStateChanged FINAL)
    Q_PROPERTY(QString timeOfDay READ timeOfDay NOTIFY frameStateChanged FINAL)
    // The chat lines of the HUD, fading while the chat is closed (decision E-875).
    Q_PROPERTY(QcChatFeed *chat READ chat CONSTANT FINAL)
    // The dial of the held item (decision E-769), its needle or hand in degrees clockwise from the
    // top (QcDials) and the clock's time ("14:05").
    Q_PROPERTY(Dial dial READ dial NOTIFY dialChanged FINAL)
    Q_PROPERTY(double dialAngle READ dialAngle NOTIFY dialChanged FINAL)
    Q_PROPERTY(QString clockText READ clockText NOTIFY dialChanged FINAL)
    // The filled map in the hand (decision E-805).
    Q_PROPERTY(QcHeldMap *heldMap READ heldMap CONSTANT FINAL)
    // Labels floating in the world, drawn over it (decision E-222).
    Q_PROPERTY(QcWorldLabelModel *labels READ labels CONSTANT FINAL)
    // The debug display (decision E-225).
    Q_PROPERTY(QcDebugHud *debug READ debug CONSTANT FINAL)
    // The boss bars at the top of the screen (decision E-1127).
    Q_PROPERTY(QcBossBarModel *bossBars READ bossBars CONSTANT FINAL)
    // What shows behind the open screen (decision E-927, GameController.hudShown): the view's parts
    // (crosshair, the name of the block in view and of a newly selected item, the world labels, the
    // chat lines, a held map, the advancement toast) only while the view is free (no screen, or
    // the chat line); the world hint only without any screen.
    Q_PROPERTY(bool viewShown READ viewShown NOTIFY shownChanged FINAL)
    Q_PROPERTY(bool hintShown READ hintShown NOTIFY shownChanged FINAL)

public:
    // HudState.Dial in QML: what the held item shows.
    enum class Dial { None, Compass, Clock };
    Q_ENUM(Dial)

    QcHudState(const QcSessionParts &parts, const QcSettingsController &settings, QObject *parent = nullptr);

    double miningProgress() const { return m_miningProgress; }
    QString targetLabel() const { return m_targetLabel; }
    QString timeOfDay() const { return m_timeOfDay; }
    QcChatFeed *chat() const { return m_chat; }
    Dial dial() const { return m_dial; }
    double dialAngle() const { return m_dialAngle; }
    QString clockText() const { return m_clockText; }
    QcHeldMap *heldMap() const { return m_heldMap; }
    QcWorldLabelModel *labels() const { return m_labels; }
    QcDebugHud *debug() const { return m_debug; }
    QcBossBarModel *bossBars() const { return m_bossBars; }
    QcScreenState::HudShown hudShown() const { return m_hudShown; }
    bool viewShown() const;
    bool hintShown() const;
    // How much of the HUD shows (QcScreenState::hudShown, kept by QcGameController).
    void setHudShown(QcScreenState::HudShown shown);
    // Content name under the crosshair ("qtcraft:stone", "mob:qtcraft:pig") for the handbook key.
    QString targetName() const { return m_targetName; }

    // What the crosshair text shows for a targeted entity in `language` (decision E-874) and the
    // content name of a creature for the handbook key (empty for other kinds). Health only for
    // creatures and players; carts, item frames, paintings and armour stands show their item's name.
    struct EntityTarget
    {
        QString label;
        QString name;
    };
    [[nodiscard]] static EntityTarget entityTarget(const QcContentRegistry &content, const QcClientEntity &entity, const QString &language);

    // The session's target and mining progress, once per frame.
    void updateTarget();
    void updateTimeOfDay(double alpha);
    // The dial of the held compass or clock, once per frame.
    void updateDial(double alpha);
    void addChatLine(const QString &text);
    // Places the labels near the camera on the view, once per frame (empty while switched off).
    void updateLabels();
    // The session's boss bars, when they change (QcClientBossBars::changed), a session starts or
    // the content language changes; none without a session.
    void updateBossBars();

signals:
    void frameStateChanged();
    void dialChanged();
    void shownChanged();

private:
    // Without a signal: updateTarget() notifies with the label.
    void setTargetName(const QString &name) { m_targetName = name; }
    // Names of armour stands that show them, as labels above their heads.
    QList<QcWorldLabel> standLabels() const;
    // The session's world labels (while shown) and the stand names; without stand names no copy.
    const QHash<QcChunkPos, QList<QcWorldLabel>> &labelsToDraw();

    const QcSessionParts &m_parts;
    const QcSettingsController &m_settings;
    double m_miningProgress = 0.0;
    QString m_targetLabel;
    QString m_targetName;
    QString m_timeOfDay;
    QcChatFeed *m_chat = nullptr;
    Dial m_dial = Dial::None;
    double m_dialAngle = 0.0;
    QString m_clockText;
    QcHeldMap *m_heldMap = nullptr;
    QcWorldLabelModel *m_labels = nullptr;
    // The last merge of labelsToDraw and what it was made from.
    QHash<QcChunkPos, QList<QcWorldLabel>> m_mergedFrom;
    QList<QcWorldLabel> m_standLabels;
    QHash<QcChunkPos, QList<QcWorldLabel>> m_mergedLabels;
    QcDebugHud *m_debug = nullptr;
    QcBossBarModel *m_bossBars = nullptr;
    // Nothing is open at the start: the whole HUD (decision E-927).
    QcScreenState::HudShown m_hudShown = QcScreenState::HudShown::All;
};
