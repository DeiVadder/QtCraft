// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/models/QcWorldMapImageProvider.h"

#include "app/models/QcPixelImage.h"

#include <mutex>

QcWorldMapImageProvider::QcWorldMapImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

void QcWorldMapImageProvider::setImage(const QImage &image)
{
    const std::scoped_lock locker(m_mutex);
    m_image = image;
}

QImage QcWorldMapImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    Q_UNUSED(id)
    QImage image;
    {
        const std::scoped_lock locker(m_mutex);
        image = m_image;
    }
    // One pixel per cell.
    return QcPixelImage::served(image, QSize(1, 1), size, requestedSize);
}
