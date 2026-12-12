// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/models/QcTexturePackPreviewProvider.h"

#include "app/models/QcPixelImage.h"

#include <QUrl>

#include <mutex>

QcTexturePackPreviewProvider::QcTexturePackPreviewProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

void QcTexturePackPreviewProvider::setPreviews(QHash<QString, QImage> previews)
{
    const std::scoped_lock locker(m_mutex);
    m_previews = std::move(previews);
}

QImage QcTexturePackPreviewProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    QImage preview;
    {
        const std::scoped_lock locker(m_mutex);
        // The id may carry "?<generation>" so QML reloads a changed preview.
        preview = m_previews.value(QUrl::fromPercentEncoding(id.section(u'?', 0, 0).toUtf8()));
    }
    return QcPixelImage::served(preview, QSize(2, 1), size, requestedSize);
}
