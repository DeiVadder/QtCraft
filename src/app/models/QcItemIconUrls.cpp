// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/models/QcItemIconUrls.h"

#include <QAbstractListModel>
#include <QQmlEngine>

using namespace Qt::StringLiterals;

QcItemIconUrls *QcItemIconUrls::instance()
{
    static QcItemIconUrls urls;
    return &urls;
}

QcItemIconUrls *QcItemIconUrls::create(QQmlEngine *qmlEngine, QJSEngine *jsEngine)
{
    Q_UNUSED(qmlEngine)
    Q_UNUSED(jsEngine)

    // The process owns the instance; the engine must not delete it.
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

QString QcItemIconUrls::url(const QString &itemName)
{
    return instance()->source(itemName, instance()->generation());
}

void QcItemIconUrls::followIcons(QAbstractListModel *model, int iconRole)
{
    onNewIcons(model, [model, iconRole] {
        const int rows = model->rowCount();
        if (rows > 0) {
            emit model->dataChanged(model->index(0), model->index(rows - 1), {iconRole});
        }
    });
}

QString QcItemIconUrls::source(const QString &itemName, int generation) const
{
    if (itemName.isEmpty()) {
        return {};
    }
    return u"image://items/%1?g=%2"_s.arg(itemName).arg(generation);
}

void QcItemIconUrls::advance()
{
    ++m_generation;
    emit generationChanged();
}

void QcItemIconUrls::setGlintSeconds(float seconds)
{
    // The same time (a held animation tick, a paused world): no change to tell.
    if (seconds == m_glintSeconds) {
        return;
    }
    m_glintSeconds = seconds;
    emit glintSecondsChanged();
}
