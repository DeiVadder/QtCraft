// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

class QAbstractListModel;
class QJSEngine;
class QQmlEngine;

// The URLs of item icons (QcItemIconProvider) as image://items/<item name>?g=<generation>, for C++
// and for QML as the singleton `ItemIcons` (decision E-650). The generation grows whenever the
// provider gets new icons, so QML's pixmap cache never shows an icon of earlier content or one asked
// for before the content arrived. It also carries the time the glint of enchanted icons runs on
// (ItemGlint.qml, decision E-1272), the world's. One instance per process, like the provider it
// describes.
class QcItemIconUrls : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(ItemIcons)
    QML_SINGLETON
    Q_PROPERTY(int generation READ generation NOTIFY generationChanged FINAL)
    Q_PROPERTY(float glintSeconds READ glintSeconds NOTIFY glintSecondsChanged FINAL)

public:
    static QcItemIconUrls *instance();
    static QcItemIconUrls *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    // The URL of the item's icon of the current generation; empty for an empty name.
    static QString url(const QString &itemName);
    // Calls `refresh` in `context`'s thread whenever the icons, and with them their URLs, change.
    template <typename Refresh>
    static void onNewIcons(const QObject *context, Refresh refresh)
    {
        connect(instance(), &QcItemIconUrls::generationChanged, context, std::move(refresh));
    }
    // Tells `model`'s views that the URLs in `iconRole` of all its rows change with new icons.
    static void followIcons(QAbstractListModel *model, int iconRole);

    int generation() const { return m_generation; }
    // QML passes the generation so that bindings follow generationChanged.
    Q_INVOKABLE QString source(const QString &itemName, int generation) const;
    // Called from the GUI thread after the provider's icons were replaced.
    void advance();
    // The glint's time in seconds (QcGlint::seconds), the world's of this frame: every icon
    // shimmers in step with the others and the world, and the test hook QTCRAFT_ANIMATION_TICK
    // holds it. Called from the GUI thread each frame.
    [[nodiscard]] float glintSeconds() const { return m_glintSeconds; }
    void setGlintSeconds(float seconds);

signals:
    void generationChanged();
    void glintSecondsChanged();

private:
    QcItemIconUrls() = default;

    int m_generation = 0;
    float m_glintSeconds = 0.0f;
};
