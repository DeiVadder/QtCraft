// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QBuffer>
#include <QByteArray>
#include <QColor>
#include <QImage>

// Images for texture and map tests.
namespace QcTestImages {

// An RGBA image of `width` x `height` pixels, all of `colour`.
inline QImage filled(int width, int height, const QColor &colour)
{
    QImage image(width, height, QImage::Format_RGBA8888);
    image.fill(colour);
    return image;
}

// A square RGBA image of `size` pixels, all of `colour`.
inline QImage filled(int size, const QColor &colour)
{
    return filled(size, size, colour);
}

// The bytes of `image` as a PNG file.
inline QByteArray png(const QImage &image)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

} // namespace QcTestImages
