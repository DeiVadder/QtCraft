// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/settings/QcRenderOptions.h"

#include <QLoggingCategory>
#include <QString>
#include <rhi/qrhi.h>

#include <memory>

// What the world renderer and the character preview share, so the preview draws figures exactly
// like the world: shader loading, the frame uniform block of the shaders and the entity pipeline.
namespace QcRenderPipelines {

// std140 layout of the Frame uniform block in the shaders.
struct FrameUniforms
{
    // Projection x the camera's rotation: the shaders take positions relative to the camera
    // (decision E-883), so cameraPosition, the camera in that space, is zero.
    float viewProjection[16];
    float cameraPosition[4];
    float fogColor[4];
    // x: fog start, y: fog end, z: daylight factor, w: minimum light
    float params[4];
    // x: 1 when clip-space depth runs from 0 to 1 (else -1 to 1); y, z: size of the output in
    // pixels (debug lines are drawn that many pixels wide, decision E-225); w: skyLightFloor.
    float extra[4];
    // The atlas for the block shader's filtering (decision E-721): x, y: its grid of cells
    // (QcAtlasLayout::grid), z: pixels per cell in the uploaded texture's largest level, w: most
    // samples along a slanted footprint (1: plain mip mapping).
    float atlas[4];
    // Animated textures (decision E-878): x: the time in ticks, wrapped where every animation of
    // the atlas starts over (QcTextureAtlas::animationCycleTicks); y: the gain of light sources and
    // lava in block.vert (1 in the classic mode, glowGain in the realistic one, decision E-899);
    // z: the number of moving lights in `lights` (0 in the classic mode, decision E-902); w: the
    // time of the enchanted items' glint in seconds (QcGlint::seconds, decision E-1270).
    float animation[4];
    // xyz: the camera's offset from the render anchor (QcDrawOrigins::follow, decision E-883), which
    // the block and entity shaders subtract from their draws' origins; w unused.
    float drawCamera[4];
    // The moving lights of the realistic mode (decision E-902), the first animation[2] of them:
    // xyz relative to the camera, w the level (0..15) plus 16 times the colour
    // (QcMovingLight::Colour).
    float lights[QcRenderOptions::maxMovingLights][4];
};
static_assert(sizeof(FrameUniforms) == 432);

// Light the shaders never go below (caves without sky light).
inline constexpr float minimumLight = 0.08f;
// More floor light per unit of sky light (decision E-723): in the open at night the floor is
// minimumLight + skyLightFloor, under trees a little less, in caves without sky light it stays at
// minimumLight. In daylight the sky light itself is brighter than the floor.
inline constexpr float skyLightFloor = 0.16f;

// A shader baked by qt_add_shaders (":/shaders/<name>.qsb"); invalid and logged in `category`
// (the renderer that needs it) when missing.
QShader loadShader(const QString &path, const QLoggingCategory &category);

// `pipeline` once created; null, with a message naming `what`, when that fails.
std::unique_ptr<QRhiGraphicsPipeline> created(std::unique_ptr<QRhiGraphicsPipeline> pipeline, const char *what);

// A pipeline, not yet created, for translucent overlays over the scene (debug lines, precipitation,
// the block outline): the baked shaders ":/shaders/<shader>.vert/.frag", `inputLayout`, depth test
// without depth write, the colour blended by the fragment's alpha. The caller sets the topology.
std::unique_ptr<QRhiGraphicsPipeline> alphaBlendedBase(QRhi *rhi, QRhiRenderTarget *target, QRhiShaderResourceBindings *bindings,
                                                       const QString &shader, const QRhiVertexInputLayout &inputLayout);

// A created pipeline that draws one triangle over the whole target (no vertex buffer: the vertex
// shader post.vert makes it from the vertex index) with the baked fragment shader `fragmentShader`
// (":/shaders/<name>.frag.qsb"), `bindings`, into `pass` with `sampleCount` samples; null when it
// cannot be created (the caller reports it).
std::unique_ptr<QRhiGraphicsPipeline> fullScreenPipeline(QRhi *rhi, const QString &fragmentShader, QRhiShaderResourceBindings *bindings,
                                                         QRhiRenderPassDescriptor *pass, int sampleCount = 1);

// The vertex input of section meshes (QcBlockVertex) and of entity meshes (QcEntityVertex), each
// with the draw's origin per instance at binding 1 (QcDrawOrigins, decision E-883).
QRhiVertexInputLayout blockLayout();
QRhiVertexInputLayout entityLayout();

// Entity meshes (QcEntityVertex) with depth test and write, back faces culled, drawn with the
// bindings of a frame uniform buffer (0) and the texture atlas (1); vertex input binding 1 takes
// the mesh's origin per instance (QcDrawOrigins, decision E-883).
std::unique_ptr<QRhiGraphicsPipeline> createEntityPipeline(QRhi *rhi, QRhiRenderTarget *target, QRhiShaderResourceBindings *bindings,
                                                           const QShader &vertexShader, const QShader &fragmentShader);

// Entity meshes that glow (QcBeamMesher, decision E-1143): like createEntityPipeline, but their
// colour is added to the target's (the fragment shader leaves out the fog's share) and they write
// no depth, so glows overlap without hiding each other.
std::unique_ptr<QRhiGraphicsPipeline> createGlowPipeline(QRhi *rhi, QRhiRenderTarget *target, QRhiShaderResourceBindings *bindings,
                                                         const QShader &vertexShader, const QShader &fragmentShader);

// The glint of enchanted items (decision E-1270): like createGlowPipeline, but blended
// premultiplied over the colour below (the shader's alpha covers it), drawn over the triangles of
// the same mesh drawn just before (depth test less or equal), so it shows only where they do.
std::unique_ptr<QRhiGraphicsPipeline> createGlintPipeline(QRhi *rhi, QRhiRenderTarget *target, QRhiShaderResourceBindings *bindings,
                                                          const QShader &vertexShader, const QShader &fragmentShader);

} // namespace QcRenderPipelines
