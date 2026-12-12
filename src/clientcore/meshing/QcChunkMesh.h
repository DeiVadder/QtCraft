// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/light/QcSectionLight.h"
#include "clientcore/meshing/QcBlockVertex.h"
#include "common/geometry/QcBlockPos.h"

#include <QList>

/*! \brief Triangle mesh of one chunk section.

    Opaque and translucent geometry are drawn in separate passes. Within the opaque pass the cut-out
    faces (leaves, plants, torches: QcRenderLayer::Cutout, texels discarded by alpha) have lists of
    their own, so the solid faces are drawn by a pipeline without \c {discard}, which lets the GPU
    reject hidden fragments before shading them (decision E-756). Translucent liquids (water) have
    lists of their own, apart from the other translucent faces (glass, ice), so a render mode can
    give water its own pipeline (decision E-390); today's renderer blends both in one back-to-front
    pass, within a section in the order the mesher emitted them (translucentRuns). The opaque faces
    towards the void below the world (the underside of the bottom layer, decision E-288) are kept
    apart: only a camera below y = 0 can see them, so the renderer skips them otherwise (one such
    face per column would otherwise add a draw call to every bottom section). The faces of the
    End's portals have lists of their own as well: they are drawn opaque with the star shader
    (decision E-1545).

    Vertex positions are relative to \c {origin}, the section's bottom north-west corner
    (decision E-883): from 0 to 16 along each axis, exact in a float wherever the section lies;
    the renderer places the origin relative to the camera (QcRenderOrigin). */
struct QcChunkMesh
{
    /*! The corner of the section in the world: chunk x * 16, section index * 16, chunk z * 16. */
    QcBlockPos origin;
    /*! Vertices of the solid opaque faces. */
    QList<QcBlockVertex> opaqueVertices;
    /*! Indices into opaqueVertices, three per triangle. */
    QList<quint32> opaqueIndices;
    /*! Vertices of the cut-out faces (leaves, plants, torches). */
    QList<QcBlockVertex> cutoutVertices;
    /*! Indices into cutoutVertices. */
    QList<quint32> cutoutIndices;
    /*! Vertices of the translucent faces other than water (glass, ice). */
    QList<QcBlockVertex> translucentVertices;
    /*! Indices into translucentVertices. */
    QList<quint32> translucentIndices;
    /*! Vertices of the translucent liquids (water). */
    QList<QcBlockVertex> waterVertices;
    /*! Indices into waterVertices. */
    QList<quint32> waterIndices;
    /*! Where water and the other translucent faces alternate in the order the mesher emitted
        them (cell by cell): index counts of runs, water first (possibly 0), then other
        translucent faces, and so on. Empty when that order is all water before all other
        translucent faces; drawing the runs in turn blends coplanar and overlapping faces exactly
        as one mixed list would. */
    QList<quint32> translucentRuns;
    /*! Vertices of the faces drawn with the star shader (QcSurfaceMaterial::Portal, decision
        E-1545): opaque, after the cut-out faces. */
    QList<QcBlockVertex> portalVertices;
    /*! Indices into portalVertices. */
    QList<quint32> portalIndices;
    /*! Vertices of the opaque faces towards the void below the world. */
    QList<QcBlockVertex> undersideVertices;
    /*! Indices into undersideVertices. */
    QList<quint32> undersideIndices;
    /*! Light of the section's cells (decision E-390), for shaders that read light per cell; set
        for every mesh that has faces when the input asks for it (QcMeshInput::sectionLight). */
    QcSectionLight light;

    /*! Returns whether the mesh has no faces in any list. */
    bool isEmpty() const
    {
        return opaqueIndices.isEmpty() && cutoutIndices.isEmpty() && translucentIndices.isEmpty() && waterIndices.isEmpty()
               && portalIndices.isEmpty() && undersideIndices.isEmpty();
    }
};
