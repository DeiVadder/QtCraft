// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/rendering/QcDrawOrigins.h"
#include "app/rendering/QcGpuMeshStore.h"
#include "clientcore/camera/QcCamera.h"
#include "clientcore/entitymeshes/QcEntityMesh.h"

#include <QImage>
#include <QQuickRhiItemRenderer>
#include <rhi/qrhi.h>

#include <memory>

// Render-thread side of QcCharacterPreview: draws the figure's mesh with the world's entity
// pipeline and shaders (QcRenderPipelines) over a transparent background, at full daylight and
// without fog, with the glint of the enchanted armour and the held item that glints (decision
// E-1270). Owns its GPU resources; the texture atlas it shares with the other previews
// (QcPreviewAtlasCache). Lives as long as the item (QML destroys hidden previews, E-231).
class QcCharacterPreviewRenderer : public QQuickRhiItemRenderer
{
public:
    QcCharacterPreviewRenderer();
    ~QcCharacterPreviewRenderer() override;
    QcCharacterPreviewRenderer(const QcCharacterPreviewRenderer &) = delete;
    QcCharacterPreviewRenderer &operator=(const QcCharacterPreviewRenderer &) = delete;

protected:
    void initialize(QRhiCommandBuffer *commandBuffer) override;
    void synchronize(QQuickRhiItem *item) override;
    void render(QRhiCommandBuffer *commandBuffer) override;

private:
    void releaseResources();
    // Atlas texture, bindings and pipeline, recreated when the atlas size or the target changes.
    void prepare(QRhiResourceUpdateBatch *updates);
    void uploadMesh(QRhiResourceUpdateBatch *updates);
    void uploadUniforms(QRhiResourceUpdateBatch *updates);

    QRhi *m_rhi = nullptr;
    std::unique_ptr<QRhiBuffer> m_uniforms;
    std::unique_ptr<QRhiSampler> m_sampler;
    std::shared_ptr<QRhiTexture> m_atlasTexture;
    std::unique_ptr<QRhiShaderResourceBindings> m_bindings;
    std::unique_ptr<QRhiGraphicsPipeline> m_pipeline;
    // The glint over the enchanted pieces, created with m_pipeline.
    std::unique_ptr<QRhiGraphicsPipeline> m_glintPipeline;
    std::unique_ptr<QRhiRenderPassDescriptor> m_pipelineRenderPass;
    // Creating the pipeline failed (logged once); tried again only after the target, the atlas or
    // the QRhi changed.
    bool m_pipelineFailed = false;
    // The mesh with its glint indices.
    QcGpuBuffers m_buffers;
    // The glint's time (QcGlint::seconds), from the figure's animation clock.
    float m_glintSeconds = 0.0f;
    // The mesh's origin, the one entry of the entity pipeline's binding 1.
    QcDrawOrigins m_origins;
    quint32 m_origin = 0;

    std::shared_ptr<const QcEntityMesh> m_mesh;
    std::shared_ptr<const QcEntityMesh> m_uploadedMesh;
    QcCamera m_camera;
    QList<QImage> m_atlasLevels;
    quint64 m_atlasVersion = 0;
    // The atlas's columns and rows (QcAtlasLayout::gridOf), taken with each new atlas.
    QSize m_atlasGrid{1, 1};
    quint64 m_uploadedAtlasVersion = 0;
};
