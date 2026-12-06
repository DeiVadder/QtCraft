// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/models/QcPixelImage.h"

namespace QcPixelImage {

QImage served(QImage image, QSize emptySize, QSize *size, const QSize &requestedSize)
{
    if (image.isNull()) {
        image = QImage(emptySize, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
    }
    if (size) {
        *size = image.size();
    }

    if (requestedSize.isValid() && !requestedSize.isEmpty()) {
        return image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::FastTransformation);
    }
    return image;
}

} // namespace QcPixelImage
