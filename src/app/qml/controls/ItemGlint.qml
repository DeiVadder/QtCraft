// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick

// The glint of an enchanted item over its icon (decision E-1272): the world's shimmer (glint.frag,
// built as item_glint.frag) added on the icon's drawn pixels, at the world's glint time
// (ItemIcons.glintSeconds), so every icon shimmers in step. ItemSlot creates it only for a stack
// that glints.
ShaderEffect {
    // The icon it lies on, the texture the shader reads.
    required property Image source
    // The glint's time in seconds (QcGlint::seconds), read by the shader.
    readonly property real seconds: ItemIcons.glintSeconds

    fragmentShader: "qrc:/shaders/item_glint.frag.qsb"
}
