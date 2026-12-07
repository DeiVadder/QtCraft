// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/settings/QcRenderSettings.h"

#include "app/debug/QcAppLogging.h"

// RenderSettings.Mode and Quality are cast to QcRenderOptions' enums and must keep their values.
static_assert(static_cast<int>(QcRenderSettings::Mode::Classic) == static_cast<int>(QcRenderOptions::Mode::Classic)
                  && static_cast<int>(QcRenderSettings::Mode::Realistic) == static_cast<int>(QcRenderOptions::Mode::Realistic),
              "RenderSettings.Mode follows QcRenderOptions::Mode");
static_assert(static_cast<int>(QcRenderSettings::Quality::Low) == static_cast<int>(QcRenderOptions::Quality::Low)
                  && static_cast<int>(QcRenderSettings::Quality::Medium) == static_cast<int>(QcRenderOptions::Quality::Medium)
                  && static_cast<int>(QcRenderSettings::Quality::High) == static_cast<int>(QcRenderOptions::Quality::High),
              "RenderSettings.Quality follows QcRenderOptions::Quality");

QcRenderSettings::QcRenderSettings(QObject *parent)
    : QObject(parent)
{
}

void QcRenderSettings::setMode(Mode mode)
{
    if (mode != Mode::Classic && mode != Mode::Realistic) {
        qCWarning(lcGame) << "Ignoring unknown render mode" << static_cast<int>(mode);
        return;
    }

    QcRenderOptions options = this->options();
    options.mode = static_cast<QcRenderOptions::Mode>(mode);
    setOptions(options);
}

void QcRenderSettings::setQuality(Quality quality)
{
    if (quality != Quality::Low && quality != Quality::Medium && quality != Quality::High) {
        qCWarning(lcGame) << "Ignoring unknown render quality" << static_cast<int>(quality);
        return;
    }

    QcRenderOptions options = this->options();
    options.quality = static_cast<QcRenderOptions::Quality>(quality);
    setOptions(options);
}

void QcRenderSettings::setExposure(double exposure)
{
    // The slider stays inside the range; anything else came from outside.
    if (!QcRenderOptions::isExposure(exposure)) {
        qCWarning(lcGame) << "Ignoring exposure" << exposure << "outside" << minExposure() << ".." << maxExposure();
        return;
    }

    QcRenderOptions options = this->options();
    options.exposure = exposure;
    setOptions(options);
}

void QcRenderSettings::load(QcRenderOptions options)
{
    setOptions(options);
}

void QcRenderSettings::setOptions(QcRenderOptions options)
{
    // The same value again changes nothing (the screen's boxes and slider set it on every move).
    if (options == this->options()) {
        return;
    }

    m_options = options;
    emit changed();
}
