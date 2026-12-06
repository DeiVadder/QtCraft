// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QImage>
#include <QSize>

// What the image providers of pixel pictures (maps, the world map, texture pack previews) share.
namespace QcPixelImage {

// `image` as QQuickImageProvider::requestImage serves it: a transparent picture of `emptySize` in
// place of a null one, its unscaled size in `*size` (when given, as Qt asks), and scaled to
// `requestedSize` (when valid and not empty) without smoothing, so the pixels stay sharp.
QImage served(QImage image, QSize emptySize, QSize *size, const QSize &requestedSize);

} // namespace QcPixelImage
