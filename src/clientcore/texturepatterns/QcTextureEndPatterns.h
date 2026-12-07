// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTextureRelief.h"

#include <span>

/*! Returns the relief patterns of the end's plants (decision E-1366): the mottled stem and the
    petal cells of the chorus plants. */
[[nodiscard]] std::span<const QcTextureRelief::Entry> qcEndSurfaces();
