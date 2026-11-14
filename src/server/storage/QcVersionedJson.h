// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcResult.h"

#include <QByteArray>
#include <QJsonObject>

/*! Returns the object in \a bytes, the content of the file \a fileName with a \c {version}
    field from 1 to \a newest; an error for broken JSON, no object or another version. */
[[nodiscard]] QcResult<QJsonObject> qcVersionedJson(const QByteArray &bytes, const char *fileName, int newest);
