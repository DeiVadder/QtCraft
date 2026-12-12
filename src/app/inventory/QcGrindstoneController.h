// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

struct QcSessionParts;

// The grindstone's screen for QML (GameController.workstations.grindstone, decision E-1245):
// whether there is an output to take and grind(). The top, bottom and output slots themselves
// are rows of the inventory model (GameController.player.inventory); the server decides and
// sends everything back.
class QcGrindstoneController : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool open READ isOpen NOTIFY changed FINAL)
    // Whether there is an output to take.
    Q_PROPERTY(bool hasOutput READ hasOutput NOTIFY changed FINAL)
    // The handbook page of the screen's block (the screen's handbook button).
    Q_PROPERTY(QString handbookTarget READ handbookTarget CONSTANT FINAL)

public:
    explicit QcGrindstoneController(const QcSessionParts &parts, QObject *parent = nullptr);

    bool isOpen() const;
    bool hasOutput() const { return m_hasOutput; }
    void setHasOutput(bool hasOutput) { m_hasOutput = hasOutput; }
    static QString handbookTarget() { return QStringLiteral("qtcraft:grindstone"); }

    // Takes the output into the top slot.
    Q_INVOKABLE void grind() const;
    // The screen changed.
    void update();

signals:
    void changed();

private:
    const QcSessionParts &m_parts;
    bool m_hasOutput = false;
};
