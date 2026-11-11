// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/inventory/QcAnvilController.h"
#include "app/inventory/QcBeaconController.h"
#include "app/inventory/QcEnchantingController.h"
#include "app/inventory/QcGrindstoneController.h"
#include "app/inventory/QcSmithingController.h"
#include "app/inventory/QcStonecutterController.h"

#include <QObject>
#include <QtQmlIntegration/qqmlintegration.h>

#include <memory>

class QcSettingsController;
struct QcSessionParts;

// The controllers of the workstation screens with slots of their own (GameController.workstations
// in QML, decision E-1245): the stonecutter (decision E-785), the enchanting table (E-864), the
// anvil (E-866), the smithing table (E-1115), the beacon (E-1142) and the grindstone (E-1244).
// The game controller owns them; the session wiring hands them the session's signals.
class QcWorkstationControllers : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QcStonecutterController *stonecutter READ stonecutter CONSTANT FINAL)
    Q_PROPERTY(QcEnchantingController *enchanting READ enchanting CONSTANT FINAL)
    Q_PROPERTY(QcAnvilController *anvil READ anvil CONSTANT FINAL)
    Q_PROPERTY(QcSmithingController *smithing READ smithing CONSTANT FINAL)
    Q_PROPERTY(QcBeaconController *beacon READ beacon CONSTANT FINAL)
    Q_PROPERTY(QcGrindstoneController *grindstone READ grindstone CONSTANT FINAL)

public:
    QcWorkstationControllers(const QcSessionParts &parts, const QcSettingsController &settings)
        : m_stonecutter(std::make_unique<QcStonecutterController>(parts, settings))
        , m_enchanting(std::make_unique<QcEnchantingController>(parts, settings))
        , m_anvil(std::make_unique<QcAnvilController>(parts))
        , m_smithing(std::make_unique<QcSmithingController>(parts))
        , m_beacon(std::make_unique<QcBeaconController>(parts, settings))
        , m_grindstone(std::make_unique<QcGrindstoneController>(parts))
    {
    }

    QcStonecutterController *stonecutter() const { return m_stonecutter.get(); }
    QcEnchantingController *enchanting() const { return m_enchanting.get(); }
    QcAnvilController *anvil() const { return m_anvil.get(); }
    QcSmithingController *smithing() const { return m_smithing.get(); }
    QcBeaconController *beacon() const { return m_beacon.get(); }
    QcGrindstoneController *grindstone() const { return m_grindstone.get(); }

private:
    std::unique_ptr<QcStonecutterController> m_stonecutter;
    std::unique_ptr<QcEnchantingController> m_enchanting;
    std::unique_ptr<QcAnvilController> m_anvil;
    std::unique_ptr<QcSmithingController> m_smithing;
    std::unique_ptr<QcBeaconController> m_beacon;
    std::unique_ptr<QcGrindstoneController> m_grindstone;
};
