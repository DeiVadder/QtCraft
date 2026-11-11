// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/preview/QcCharacterPreviewRenderer.h"

#include "app/debug/QcAppLogging.h"
#include "app/preview/QcCharacterPreview.h"
#include "app/preview/QcPreviewAtlasCache.h"
#include "app/rendering/QcAtlasTexture.h"
#include "app/rendering/QcRenderPipelines.h"
#include "clientcore/entitymeshes/QcGlint.h"
#include "clientcore/textures/QcAtlasLayout.h"
#include "common/core/QcDowncast.h"
#include "common/physics/QcPhysics.h"


#include <algorithm>
#include <array>
#include <atomic>

using namespace Qt::StringLiterals;

namespace {

// Far enough that no fog reaches the figure.
constexpr float noFog = 1.0e4f;
constexpr float farPlane = 32.0f;

std::atomic<int> liveRenderers = 0;

} // namespace

QcCharacterPreviewRenderer::QcCharacterPreviewRenderer()
{
    ++liveRenderers;
}

QcCharacterPreviewRenderer::~QcCharacterPreviewRenderer()
{
    releaseResources();
    qCInfo(lcPreview) << "Character preview renderer released:" << --liveRenderers << "renderers," << QcPreviewAtlasCache::liveTextures()
                      << "atlas textures";
}

void QcCharacterPreviewRenderer::releaseResources()
{
    m_pipeline.reset();
    m_glintPipeline.reset();
    m_pipelineRenderPass.reset();
    m_bindings.reset();
    m_atlasTexture.reset();
    m_sampler.reset();
    m_uniforms.reset();
    m_buffers = {};
    m_origins.reset();
    m_uploadedMesh.reset();
    m_uploadedAtlasVersion = 0;
    m_pipelineFailed = false;
}

void QcCharacterPreviewRenderer::initialize(QRhiCommandBuffer *commandBuffer)
{
    Q_UNUSED(commandBuffer);
    if (m_rhi != rhi()) {
        releaseResources();
        m_rhi = rhi();
    }
    if (m_pipelineRenderPass && !m_pipelineRenderPass->isCompatible(renderTarget()->renderPassDescriptor())) {
        m_pipeline.reset();
        m_glintPipeline.reset();
        m_pipelineFailed = false;
    }

    if (!m_uniforms) {
        m_uniforms.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(QcRenderPipelines::FrameUniforms)));
        m_uniforms->create();
        m_sampler = QcAtlasTexture::createSampler(m_rhi);
    }
}

void QcCharacterPreviewRenderer::synchronize(QQuickRhiItem *item)
{
    const auto *preview = qcDowncast<QcCharacterPreview>(item);
    m_mesh = preview->m_mesh;
    m_camera = preview->m_viewCamera;
    m_glintSeconds = QcGlint::seconds(preview->m_seconds * QcPhysics::tickRate);
    if (preview->m_atlasVersion != m_atlasVersion) {
        m_atlasVersion = preview->m_atlasVersion;
        m_atlasLevels = preview->m_atlas;
        // The glint measures its streaks in atlas cells (glint.frag).
        m_atlasGrid = m_atlasLevels.isEmpty() ? QSize(1, 1) : QcAtlasLayout::gridOf(m_atlasLevels.back().size());
    }
}

void QcCharacterPreviewRenderer::prepare(QRhiResourceUpdateBatch *updates)
{
    if (!m_atlasTexture || m_uploadedAtlasVersion != m_atlasVersion) {
        std::shared_ptr<QRhiTexture> texture = QcPreviewAtlasCache::texture(m_rhi, m_atlasLevels, updates);
        if (texture != m_atlasTexture) {
            const bool first = !m_atlasTexture;
            m_atlasTexture = std::move(texture);
            if (first) {
                qCInfo(lcPreview) << "Character preview renderer ready:" << liveRenderers.load() << "renderers," << QcPreviewAtlasCache::liveTextures()
                                  << "atlas textures";
            }
            m_bindings.reset();
            m_pipeline.reset();
            m_glintPipeline.reset();
            m_pipelineFailed = false;
        }
        m_uploadedAtlasVersion = m_atlasVersion;
    }
    if (!m_atlasTexture) {
        return;
    }

    if (!m_bindings) {
        m_bindings.reset(m_rhi->newShaderResourceBindings());
        m_bindings->setBindings({
            QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage,
                                                     m_uniforms.get()),
            QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_atlasTexture.get(), m_sampler.get()),
        });
        m_bindings->create();
    }
    if (!m_pipeline && !m_pipelineFailed) {
        const QShader vertexShader = QcRenderPipelines::loadShader(u":/shaders/entity.vert.qsb"_s, lcPreview());
        m_pipeline = QcRenderPipelines::createEntityPipeline(m_rhi, renderTarget(), m_bindings.get(), vertexShader,
                                                             QcRenderPipelines::loadShader(u":/shaders/entity.frag.qsb"_s, lcPreview()));
        m_glintPipeline = QcRenderPipelines::createGlintPipeline(m_rhi, renderTarget(), m_bindings.get(), vertexShader,
                                                                 QcRenderPipelines::loadShader(u":/shaders/glint.frag.qsb"_s, lcPreview()));
        m_pipelineRenderPass.reset(renderTarget()->renderPassDescriptor()->newCompatibleRenderPassDescriptor());
        m_pipelineFailed = !m_pipeline;
    }
}

void QcCharacterPreviewRenderer::uploadMesh(QRhiResourceUpdateBatch *updates)
{
    if (m_mesh == m_uploadedMesh) {
        return;
    }
    m_uploadedMesh = m_mesh;
    // The preview counts no uploaded bytes.
    static_cast<void>(m_buffers.uploadDynamic(m_rhi, updates, m_mesh.get()));
}

void QcCharacterPreviewRenderer::uploadUniforms(QRhiResourceUpdateBatch *updates)
{
    const QSize size = renderTarget()->pixelSize();
    const float aspect = size.height() > 0 ? static_cast<float>(size.width()) / static_cast<float>(size.height()) : 1.0f;
    // Relative to the camera like the world (decision E-883): the mesh's origin goes per draw.
    const QMatrix4x4 viewProjection = m_rhi->clipSpaceCorrMatrix() * m_camera.projectionMatrix(aspect, farPlane) * m_camera.viewRotation();
    const QcVec3 origin = m_mesh ? m_mesh->origin : QcVec3{};
    if (m_origins.size() == 0) {
        m_origin = m_origins.add(origin);
    }
    m_origins.move(m_origin, origin);
    const QVector3D drawCamera = m_origins.follow(m_camera.position);
    // The preview counts no uploaded bytes.
    static_cast<void>(m_origins.upload(m_rhi, updates));

    QcRenderPipelines::FrameUniforms uniforms{};
    std::copy_n(viewProjection.constData(), 16, uniforms.viewProjection);
    uniforms.params[0] = noFog;
    uniforms.params[1] = noFog * 2.0f;
    // Full daylight: as at noon in the open.
    uniforms.params[2] = 1.0f;
    uniforms.params[3] = QcRenderPipelines::minimumLight;
    uniforms.extra[0] = m_rhi->isClipDepthZeroToOne() ? 1.0f : 0.0f;
    uniforms.extra[1] = static_cast<float>(size.width());
    uniforms.extra[2] = static_cast<float>(size.height());
    uniforms.extra[3] = QcRenderPipelines::skyLightFloor;
    uniforms.drawCamera[0] = drawCamera.x();
    uniforms.drawCamera[1] = drawCamera.y();
    uniforms.drawCamera[2] = drawCamera.z();
    uniforms.atlas[0] = static_cast<float>(m_atlasGrid.width());
    uniforms.atlas[1] = static_cast<float>(m_atlasGrid.height());
    uniforms.animation[3] = m_glintSeconds;
    updates->updateDynamicBuffer(m_uniforms.get(), 0, sizeof(uniforms), &uniforms);
}

void QcCharacterPreviewRenderer::render(QRhiCommandBuffer *commandBuffer)
{
    QRhiResourceUpdateBatch *updates = m_rhi->nextResourceUpdateBatch();
    if (!m_atlasLevels.isEmpty() && !m_atlasLevels.front().isNull()) {
        prepare(updates);
        uploadMesh(updates);
        uploadUniforms(updates);
    }

    commandBuffer->beginPass(renderTarget(), Qt::transparent, {1.0f, 0}, updates);
    if (m_pipeline && m_buffers.indexCount > 0) {
        const QSize size = renderTarget()->pixelSize();
        commandBuffer->setGraphicsPipeline(m_pipeline.get());
        commandBuffer->setViewport(QRhiViewport(0, 0, static_cast<float>(size.width()), static_cast<float>(size.height())));
        commandBuffer->setShaderResources();
        const std::array<QRhiCommandBuffer::VertexInput, 2> inputs{QRhiCommandBuffer::VertexInput(m_buffers.vertices.get(), 0), m_origins.inputAt(m_origin, false)};
        commandBuffer->setVertexInput(0, static_cast<int>(inputs.size()), inputs.data(), m_buffers.indices.get(), 0, QRhiCommandBuffer::IndexUInt32);
        commandBuffer->drawIndexed(m_buffers.indexCount);
        // The glint indices follow the mesh's own (decision E-1270).
        if (m_glintPipeline && m_buffers.glintCount > 0) {
            commandBuffer->setGraphicsPipeline(m_glintPipeline.get());
            commandBuffer->setShaderResources();
            commandBuffer->setVertexInput(0, static_cast<int>(inputs.size()), inputs.data(), m_buffers.indices.get(), 0, QRhiCommandBuffer::IndexUInt32);
            commandBuffer->drawIndexed(m_buffers.glintCount, 1, m_buffers.indexCount);
        }
    }
    commandBuffer->endPass();
}
