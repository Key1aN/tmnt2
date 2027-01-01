#include "Compat/RwCompat/rpworld.h"
#include "Compat/RwCompat/rpcollis.h"
#include "Compat/RwCompat/rpskin.h"
#include "Compat/RwCompat/rptoon.h"
#include "Compat/RwCompat/rpuvanim.h"
#include "Compat/RwCompat/rppvs.h"
#include "Compat/RwCompat/rprandom.h"
#include "Compat/RwCompat/rplodatm.h"
#include "Compat/RwCompat/rpmatfx.h"
#include "Assets/RwMeshToGlb.hpp"
#include "Collision/BvhCollider.hpp"
#include "Render/RenderBackend.hpp"

#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

namespace {

std::mt19937 g_rng(0x544D4E54u);
RtDictSchema g_uvAnimSchema{"RpUVAnim", nullptr};

struct OwnedMeshPrim {
    opennexus::MeshHandle gpuMesh = 0;
    opennexus::TextureHandle gpuTex = 0;
    RpMaterial* mat = nullptr;
    opennexus::MeshDesc cpuBase;
    opennexus::MeshPrimitive sourcePrim;
    std::string materialName;
    float tint[4]{1.0f, 1.0f, 1.0f, 1.0f};
};

struct OwnedWorldData {
    opennexus::ConvertedMesh mesh;
    opennexus::BvhCollider bvh;
    std::vector<OwnedMeshPrim> gpuPrims;
    std::vector<RwV3d> vertices;
    std::vector<RpTriangle> rpTriangles;
    RpWorldSector sector{};
};

struct OwnedClumpData {
    int refCount = 1;
    opennexus::ConvertedMesh mesh;
    std::vector<OwnedMeshPrim> gpuPrims;
    std::vector<opennexus::VertexPNUC> scratchVerts;
};

void RwMatrixToColMajor(float out[16], const RwMatrix* m) {
    if (!m) {
        std::memset(out, 0, sizeof(float) * 16);
        out[0] = out[5] = out[10] = out[15] = 1.0f;
        return;
    }
    out[0]  = m->right.x; out[1]  = m->right.y; out[2]  = m->right.z; out[3]  = 0.0f;
    out[4]  = m->up.x;    out[5]  = m->up.y;    out[6]  = m->up.z;    out[7]  = 0.0f;
    out[8]  = m->at.x;    out[9]  = m->at.y;    out[10] = m->at.z;    out[11] = 0.0f;
    out[12] = m->pos.x;   out[13] = m->pos.y;   out[14] = m->pos.z;   out[15] = 1.0f;
}

opennexus::TextureHandle ResolveTextureHandle(const std::string& matName, RpMaterial* mat = nullptr) {
    if (mat && mat->texture && mat->texture->raster && mat->texture->raster->gpuHandle) {
        return mat->texture->raster->gpuHandle;
    }
    if (matName.empty()) return 0;
    if (RwTexture* tex = OnxRwCompat_FindTextureAnyDict(matName.c_str())) {
        if (tex->raster && tex->raster->gpuHandle) return tex->raster->gpuHandle;
    }
    return 0;
}

OwnedMeshPrim UploadPrim(const opennexus::MeshPrimitive& prim, opennexus::IRenderBackend* backend) {
    OwnedMeshPrim om;
    om.materialName = prim.materialName;
    om.sourcePrim = prim;
    om.tint[0] = prim.rgba[0] / 255.0f;
    om.tint[1] = prim.rgba[1] / 255.0f;
    om.tint[2] = prim.rgba[2] / 255.0f;
    om.tint[3] = prim.rgba[3] / 255.0f;

    const std::size_t vcount = prim.positions.size() / 3;
    om.cpuBase.vertices.resize(vcount);
    om.cpuBase.indices = prim.indices;
    for (std::size_t i = 0; i < vcount; ++i) {
        auto& v = om.cpuBase.vertices[i];
        v.pos[0] = prim.positions[i * 3 + 0];
        v.pos[1] = prim.positions[i * 3 + 1];
        v.pos[2] = prim.positions[i * 3 + 2];
        if (i * 3 + 2 < prim.normals.size()) {
            v.normal[0] = prim.normals[i * 3 + 0];
            v.normal[1] = prim.normals[i * 3 + 1];
            v.normal[2] = prim.normals[i * 3 + 2];
        }
        if (i * 2 + 1 < prim.uvs.size()) {
            v.uv[0] = prim.uvs[i * 2 + 0];
            v.uv[1] = prim.uvs[i * 2 + 1];
        }
        if (i * 4 + 3 < prim.colors.size()) {
            v.color[0] = prim.colors[i * 4 + 0] / 255.0f;
            v.color[1] = prim.colors[i * 4 + 1] / 255.0f;
            v.color[2] = prim.colors[i * 4 + 2] / 255.0f;
            v.color[3] = prim.colors[i * 4 + 3] / 255.0f;
        }
    }
    if (backend && !om.cpuBase.vertices.empty() && !om.cpuBase.indices.empty()) {
        om.gpuMesh = backend->CreateMesh(om.cpuBase);
    }
    om.gpuTex = ResolveTextureHandle(prim.materialName);
    return om;
}

} // namespace

RwBool RpWorldPluginAttach(void) { return rwTRUE; }
RwBool RpCollisionPluginAttach(void) { return rwTRUE; }
RwBool RpSkinPluginAttach(void) { return rwTRUE; }
RwBool RpToonPluginAttach(void) { return rwTRUE; }
RwBool RpUVAnimPluginAttach(void) { return rwTRUE; }
RwBool RpPVSPluginAttach(void) { return rwTRUE; }
RwBool RpRandomPluginAttach(void) { return rwTRUE; }
RwBool RpLODAtomicPluginAttach(void) { return rwTRUE; }
RwBool RpMatFXPluginAttach(void) { return rwTRUE; }

RpWorld* RpWorldCreate(RwBBox* boundingBox) {
    auto* w = new RpWorld{};
    if (boundingBox) w->boundingBox = *boundingBox;
    w->internalWorld = new OwnedWorldData{};
    return w;
}

RwBool RpWorldDestroy(RpWorld* world) {
    if (!world) return rwFALSE;
    auto* ow = static_cast<OwnedWorldData*>(world->internalWorld);
    if (ow) {
        if (auto* backend = OnxRwCompat_GetRenderBackend()) {
            for (const auto& p : ow->gpuPrims) {
                if (p.gpuMesh) backend->DestroyMesh(p.gpuMesh);
            }
        }
        delete ow;
    }
    for (RwInt32 i = 0; i < world->numMaterials; ++i) delete world->materials[i];
    std::free(world->materials);
    std::free(world->clumps);
    std::free(world->lights);
    std::free(world->cameras);
    delete world;
    return rwTRUE;
}

RpWorld* RpWorldStreamRead(RwStream* stream) {
    const RwUInt8* ptr = nullptr;
    RwUInt32 len = 0;
    if (!OnxRwCompat_ExtractChunk(stream, rwID_WORLD, 0, ptr, len)) return nullptr;
    std::vector<uint8_t> chunk(ptr, ptr + len);
    auto* world = RpWorldCreate(nullptr);
    auto* ow = static_cast<OwnedWorldData*>(world->internalWorld);
    std::string err;
    auto* backend = OnxRwCompat_GetRenderBackend();

    if (opennexus::RwMeshToGlb::ParseRwWorld(chunk, "world", ow->mesh, err)) {
        std::vector<RpMaterial*> mats;
        for (const auto& prim : ow->mesh.primitives) {
            const RwInt16 matIdx = static_cast<RwInt16>(mats.size());
            auto* mat = new RpMaterial{};
            std::strncpy(mat->name, prim.materialName.c_str(), sizeof(mat->name) - 1);
            mat->color = {prim.rgba[0], prim.rgba[1], prim.rgba[2], prim.rgba[3]};
            mat->texture = OnxRwCompat_FindTextureAnyDict(prim.materialName.c_str());
            mats.push_back(mat);

            OwnedMeshPrim om = UploadPrim(prim, backend);
            om.mat = mat;
            if (!om.gpuTex && mat->texture && mat->texture->raster) {
                om.gpuTex = mat->texture->raster->gpuHandle;
            }
            ow->gpuPrims.push_back(std::move(om));

            // Append collision vertices & RpTriangle records in exact BvhCollider::BuildFromMesh order.
            for (std::size_t i = 0; i + 2 < prim.indices.size(); i += 3) {
                const uint32_t i0 = prim.indices[i], i1 = prim.indices[i + 1], i2 = prim.indices[i + 2];
                if ((i0 * 3 + 2) >= prim.positions.size() ||
                    (i1 * 3 + 2) >= prim.positions.size() ||
                    (i2 * 3 + 2) >= prim.positions.size()) {
                    continue;
                }
                const uint32_t baseV = static_cast<uint32_t>(ow->vertices.size());
                ow->vertices.push_back({prim.positions[i0 * 3], prim.positions[i0 * 3 + 1], prim.positions[i0 * 3 + 2]});
                ow->vertices.push_back({prim.positions[i1 * 3], prim.positions[i1 * 3 + 1], prim.positions[i1 * 3 + 2]});
                ow->vertices.push_back({prim.positions[i2 * 3], prim.positions[i2 * 3 + 1], prim.positions[i2 * 3 + 2]});
                RpTriangle rt{};
                rt.vertIndex[0] = static_cast<RwUInt16>(baseV & 0xFFFFu);
                rt.vertIndex[1] = static_cast<RwUInt16>((baseV + 1u) & 0xFFFFu);
                rt.vertIndex[2] = static_cast<RwUInt16>((baseV + 2u) & 0xFFFFu);
                rt.matIndex = matIdx;
                ow->rpTriangles.push_back(rt);
            }
        }
        if (!mats.empty()) {
            world->numMaterials = static_cast<RwInt32>(mats.size());
            world->materials = static_cast<RpMaterial**>(std::malloc(mats.size() * sizeof(RpMaterial*)));
            std::memcpy(world->materials, mats.data(), mats.size() * sizeof(RpMaterial*));
        }
        ow->sector.world = world;
        ow->sector.boundingBox = world->boundingBox;
        ow->sector.triangles = ow->rpTriangles.empty() ? nullptr : ow->rpTriangles.data();
        ow->sector.numTriangles = static_cast<RwInt32>(ow->rpTriangles.size());
        ow->bvh.BuildFromMesh(ow->mesh);
    }
    return world;
}

RpWorld* RpWorldRender(RpWorld* world) {
    if (!world || !world->internalWorld) return world;
    auto* backend = OnxRwCompat_GetRenderBackend();
    if (!backend) return world;
    auto* ow = static_cast<OwnedWorldData*>(world->internalWorld);
    opennexus::DrawMeshCmd cmd{};
    for (auto& p : ow->gpuPrims) {
        if (!p.gpuMesh) continue;
        cmd.mesh = p.gpuMesh;
        cmd.texture = ResolveTextureHandle(p.materialName, p.mat);
        if (!cmd.texture) cmd.texture = p.gpuTex;
        std::memcpy(cmd.tintRgba, p.tint, sizeof(p.tint));
        backend->DrawMesh(cmd);
    }
    return world;
}

RpWorld* RpWorldAddCamera(RpWorld* world, RwCamera* camera) {
    if (!world || !camera) return world;
    camera->world = world;
    world->cameras = static_cast<RwCamera**>(std::realloc(world->cameras, static_cast<std::size_t>(world->numCameras + 1) * sizeof(RwCamera*)));
    world->cameras[world->numCameras++] = camera;
    return world;
}
RpWorld* RpWorldRemoveCamera(RpWorld* world, RwCamera* camera) {
    if (!world || !camera) return world;
    camera->world = nullptr;
    for (RwInt32 i = 0; i < world->numCameras; ++i) {
        if (world->cameras[i] == camera) {
            world->cameras[i] = world->cameras[--world->numCameras];
            break;
        }
    }
    return world;
}
RpWorld* RpWorldAddLight(RpWorld* world, RpLight* light) {
    if (!world || !light) return world;
    world->lights = static_cast<RpLight**>(std::realloc(world->lights, static_cast<std::size_t>(world->numLights + 1) * sizeof(RpLight*)));
    world->lights[world->numLights++] = light;
    return world;
}
RpWorld* RpWorldRemoveLight(RpWorld* world, RpLight* light) {
    if (!world || !light) return world;
    for (RwInt32 i = 0; i < world->numLights; ++i) {
        if (world->lights[i] == light) {
            world->lights[i] = world->lights[--world->numLights];
            break;
        }
    }
    return world;
}
RpWorld* RpWorldForAllClumps(RpWorld* world, RpClumpCallBack fpCallBack, void* pData) {
    if (!world || !fpCallBack) return world;
    for (RwInt32 i = 0; i < world->numClumps; ++i) {
        if (!fpCallBack(world->clumps[i], pData)) break;
    }
    return world;
}
RpWorld* RpWorldForAllMaterials(RpWorld* world, RpMaterialCallBack fpCallBack, void* pData) {
    if (!world || !fpCallBack) return world;
    for (RwInt32 i = 0; i < world->numMaterials; ++i) {
        if (!fpCallBack(world->materials[i], pData)) break;
    }
    return world;
}
RpMaterial* RpWorldGetMaterial(const RpWorld* world, RwInt32 idx) {
    if (!world || idx < 0 || idx >= world->numMaterials) return nullptr;
    return world->materials[idx];
}
RwInt32 RpWorldGetNumMaterials(const RpWorld* world) { return world ? world->numMaterials : 0; }

// Collision
RpWorld* RpCollisionWorldForAllIntersections(
    RpWorld* world,
    RpIntersection* intersection,
    RpIntersectionCallBackWorldTriangle callBack,
    void* data) {
    if (!world || !intersection || !callBack || !world->internalWorld) return world;
    auto* ow = static_cast<OwnedWorldData*>(world->internalWorld);
    std::vector<opennexus::CollisionHit> hits;

    if (intersection->type == rpINTERSECTLINE) {
        const auto& ln = intersection->t.line;
        ow->bvh.QueryAllLine(ln.start, ln.end, hits);
    } else if (intersection->type == rpINTERSECTSPHERE) {
        const auto& sp = intersection->t.sphere;
        ow->bvh.QueryAllSphere(sp.center, sp.radius, nullptr, 0, hits);
    } else if (intersection->type == rpINTERSECTPOINT) {
        ow->bvh.QueryAllPoint(intersection->t.point, 0.5f, hits);
    } else if (intersection->type == rpINTERSECTBOX) {
        ow->bvh.QueryAllBox(intersection->t.box.inf, intersection->t.box.sup, hits);
    }

    for (const auto& hit : hits) {
        const std::size_t triIdx = hit.triangleIndex;
        if (triIdx >= ow->rpTriangles.size()) continue;
        const std::size_t vBase = triIdx * 3u;
        if (vBase + 2u >= ow->vertices.size()) continue;

        RpCollisionTriangle ct{};
        ct.normal = hit.normal;
        ct.point = hit.point;
        ct.index = static_cast<RwInt32>(triIdx);
        ct.vertices[0] = &ow->vertices[vBase + 0u];
        ct.vertices[1] = &ow->vertices[vBase + 1u];
        ct.vertices[2] = &ow->vertices[vBase + 2u];
        const RwReal dist = (intersection->type == rpINTERSECTLINE) ? hit.t : hit.distance;
        if (!callBack(intersection, &ow->sector, &ct, dist, data)) {
            break;
        }
    }
    return world;
}

RpGeometry* RpCollisionGeometryForAllIntersections(
    RpGeometry* geometry,
    RpIntersection*,
    RpIntersectionCallBackGeometryTriangle,
    void*) {
    return geometry;
}

// Clump
RpClump* RpClumpStreamRead(RwStream* stream) {
    const RwUInt8* ptr = nullptr;
    RwUInt32 len = 0;
    if (!OnxRwCompat_ExtractChunk(stream, rwID_CLUMP, 0, ptr, len)) return nullptr;
    std::vector<uint8_t> chunk(ptr, ptr + len);
    auto* clump = new RpClump{};
    clump->frame = RwFrameCreate();
    auto* oc = new OwnedClumpData{};
    clump->internalData = oc;
    std::string err;
    auto* backend = OnxRwCompat_GetRenderBackend();

    if (opennexus::RwMeshToGlb::ParseRwClump(chunk, "clump", oc->mesh, err)) {
        std::vector<RpAtomic*> atomics;
        for (const auto& prim : oc->mesh.primitives) {
            auto* mat = new RpMaterial{};
            std::strncpy(mat->name, prim.materialName.c_str(), sizeof(mat->name) - 1);
            mat->color = {prim.rgba[0], prim.rgba[1], prim.rgba[2], prim.rgba[3]};
            mat->texture = OnxRwCompat_FindTextureAnyDict(prim.materialName.c_str());

            OwnedMeshPrim om = UploadPrim(prim, backend);
            om.mat = mat;
            if (!om.gpuTex && mat->texture && mat->texture->raster) {
                om.gpuTex = mat->texture->raster->gpuHandle;
            }
            oc->gpuPrims.push_back(std::move(om));

            auto* geom = new RpGeometry{};
            geom->numVertices = static_cast<RwInt32>(prim.positions.size() / 3);
            geom->numTriangles = static_cast<RwInt32>(prim.indices.size() / 3);
            geom->numMaterials = 1;
            geom->materials = static_cast<RpMaterial**>(std::malloc(sizeof(RpMaterial*)));
            geom->materials[0] = mat;
            if (!oc->mesh.skin.jointNodeIndices.empty()) {
                geom->skin = new RpSkin{};
                geom->skin->numBones = static_cast<RwInt32>(oc->mesh.skin.jointNodeIndices.size());
                geom->skin->internalSkin = &oc->mesh.skin;
            }
            auto* atomic = new RpAtomic{};
            atomic->frame = clump->frame;
            atomic->geometry = geom;
            atomics.push_back(atomic);
        }
        if (!atomics.empty()) {
            clump->numAtomics = static_cast<RwInt32>(atomics.size());
            clump->atomics = static_cast<RpAtomic**>(std::malloc(atomics.size() * sizeof(RpAtomic*)));
            std::memcpy(clump->atomics, atomics.data(), atomics.size() * sizeof(RpAtomic*));
        }
        // Attach HAnim hierarchy to clump root frame when skeletal data is present.
        if (!oc->mesh.nodes.empty()) {
            auto* hier = new RpHAnimHierarchy{};
            hier->numNodes = static_cast<RwInt32>(oc->mesh.nodes.size());
            hier->pMatrixArray = new RwMatrix[static_cast<std::size_t>(hier->numNodes)];
            hier->pNodeInfo = new RpHAnimNodeInfo[static_cast<std::size_t>(hier->numNodes)];
            hier->pParentIndices = new RwInt32[static_cast<std::size_t>(hier->numNodes)];
            hier->pBindPose = new RwMatrix[static_cast<std::size_t>(hier->numNodes)];
            hier->parentFrame = clump->frame;
            for (RwInt32 i = 0; i < hier->numNodes; ++i) {
                const auto& node = oc->mesh.nodes[static_cast<std::size_t>(i)];
                const float x = node.rotation[0], y = node.rotation[1], z = node.rotation[2], w = node.rotation[3];
                const float sx = node.scale[0], sy = node.scale[1], sz = node.scale[2];
                const float xx = x * x, yy = y * y, zz = z * z;
                const float xy = x * y, xz = x * z, yz = y * z;
                const float wx = w * x, wy = w * y, wz = w * z;
                RwMatrix local{};
                RwMatrixSetIdentity(&local);
                local.right = {(1.0f - 2.0f * (yy + zz)) * sx, (2.0f * (xy + wz)) * sx,        (2.0f * (xz - wy)) * sx};
                local.up    = {(2.0f * (xy - wz)) * sy,        (1.0f - 2.0f * (xx + zz)) * sy, (2.0f * (yz + wx)) * sy};
                local.at    = {(2.0f * (xz + wy)) * sz,        (2.0f * (yz - wx)) * sz,        (1.0f - 2.0f * (xx + yy)) * sz};
                local.pos   = {node.translation[0], node.translation[1], node.translation[2]};
                local.flags = rwMATRIXTYPENORMAL;
                hier->pBindPose[i] = local;
                hier->pMatrixArray[i] = local;
                hier->pParentIndices[i] = node.parentIndex;
                hier->pNodeInfo[i].nodeID = node.hanimNodeId;
                hier->pNodeInfo[i].nodeIndex = i;
                hier->pNodeInfo[i].pFrame = clump->frame;
            }
            RpHAnimHierarchyUpdateMatrices(hier);
            clump->frame->hanimHierarchy = hier;
        }
    }
    return clump;
}

RpClump* RpClumpClone(RpClump* clump) {
    if (!clump) return nullptr;
    auto* copy = new RpClump{};
    copy->frame = RwFrameCreate();
    if (clump->frame) {
        copy->frame->modelling = clump->frame->modelling;
        copy->frame->ltm = clump->frame->ltm;
    }
    copy->internalData = clump->internalData;
    if (copy->internalData) {
        static_cast<OwnedClumpData*>(copy->internalData)->refCount++;
    }

    RpHAnimHierarchy* clonedHier = nullptr;
    if (clump->frame && clump->frame->hanimHierarchy) {
        auto* srcHier = static_cast<RpHAnimHierarchy*>(clump->frame->hanimHierarchy);
        clonedHier = RpHAnimHierarchyCreateFromHierarchy(
            srcHier,
            static_cast<RpHAnimHierarchyFlag>(srcHier->flags),
            0);
        if (clonedHier) {
            clonedHier->parentFrame = copy->frame;
            if (clonedHier->pNodeInfo) {
                for (RwInt32 i = 0; i < clonedHier->numNodes; ++i) {
                    clonedHier->pNodeInfo[i].pFrame = copy->frame;
                }
            }
            copy->frame->hanimHierarchy = clonedHier;
        }
    }

    copy->numAtomics = clump->numAtomics;
    if (clump->numAtomics > 0) {
        copy->atomics = static_cast<RpAtomic**>(std::malloc(static_cast<std::size_t>(clump->numAtomics) * sizeof(RpAtomic*)));
        for (RwInt32 i = 0; i < clump->numAtomics; ++i) {
            auto* srcAt = clump->atomics[i];
            if (!srcAt) {
                copy->atomics[i] = nullptr;
                continue;
            }
            auto* dstAt = new RpAtomic{};
            dstAt->frame = copy->frame;
            dstAt->geometry = srcAt->geometry;
            dstAt->boundingSphere = srcAt->boundingSphere;
            dstAt->flags = srcAt->flags;
            dstAt->toonEnabled = srcAt->toonEnabled;
            dstAt->hierarchy = clonedHier;
            copy->atomics[i] = dstAt;
        }
    }
    return copy;
}

RwBool RpClumpDestroy(RpClump* clump) {
    if (!clump) return rwFALSE;
    bool destroyShared = false;
    if (clump->internalData) {
        auto* oc = static_cast<OwnedClumpData*>(clump->internalData);
        if (--oc->refCount <= 0) {
            destroyShared = true;
            if (auto* backend = OnxRwCompat_GetRenderBackend()) {
                for (const auto& p : oc->gpuPrims) {
                    if (p.gpuMesh) backend->DestroyMesh(p.gpuMesh);
                }
            }
            delete oc;
        }
    }
    for (RwInt32 i = 0; i < clump->numAtomics; ++i) {
        if (clump->atomics[i]) {
            if (destroyShared && clump->atomics[i]->geometry) {
                auto* g = clump->atomics[i]->geometry;
                for (RwInt32 m = 0; m < g->numMaterials; ++m) delete g->materials[m];
                std::free(g->materials);
                delete g->skin;
                delete g->toonGeo;
                delete g;
            }
            delete clump->atomics[i];
        }
    }
    std::free(clump->atomics);
    if (clump->frame) {
        if (clump->frame->hanimHierarchy) {
            RpHAnimHierarchyDestroy(static_cast<RpHAnimHierarchy*>(clump->frame->hanimHierarchy));
            clump->frame->hanimHierarchy = nullptr;
        }
        RwFrameDestroy(clump->frame);
    }
    delete clump;
    return rwTRUE;
}

RpClump* RpClumpRender(RpClump* clump) {
    if (!clump || !clump->internalData) return clump;
    auto* backend = OnxRwCompat_GetRenderBackend();
    if (!backend) return clump;
    auto* oc = static_cast<OwnedClumpData*>(clump->internalData);
    opennexus::DrawMeshCmd cmd{};
    if (clump->frame) {
        RwMatrixToColMajor(cmd.modelMatrix, RwFrameGetLTM(clump->frame));
    }

    // Optional CPU skinning when HAnim hierarchy matrices + SkinData are present.
    auto* hier = (clump->numAtomics > 0 && clump->atomics[0] && clump->atomics[0]->hierarchy)
        ? clump->atomics[0]->hierarchy
        : (clump->frame ? static_cast<RpHAnimHierarchy*>(clump->frame->hanimHierarchy) : nullptr);
    const bool hasSkin = hier && hier->pMatrixArray && !oc->mesh.skin.jointNodeIndices.empty() &&
                         oc->mesh.skin.inverseBindMatrices.size() >= oc->mesh.skin.jointNodeIndices.size() * 16;

    std::vector<float> skinMats;
    if (hasSkin) {
        const std::size_t numJoints = oc->mesh.skin.jointNodeIndices.size();
        skinMats.resize(numJoints * 16);
        for (std::size_t j = 0; j < numJoints; ++j) {
            const int nodeIdx = oc->mesh.skin.jointNodeIndices[j];
            float pose[16]{};
            if (nodeIdx >= 0 && nodeIdx < hier->numNodes) {
                RwMatrixToColMajor(pose, &hier->pMatrixArray[nodeIdx]);
            } else {
                RwMatrixToColMajor(pose, nullptr);
            }
            const float* ibm = &oc->mesh.skin.inverseBindMatrices[j * 16];
            float* dst = &skinMats[j * 16];
            for (int col = 0; col < 4; ++col) {
                for (int row = 0; row < 4; ++row) {
                    dst[col * 4 + row] =
                        pose[0 * 4 + row] * ibm[col * 4 + 0] +
                        pose[1 * 4 + row] * ibm[col * 4 + 1] +
                        pose[2 * 4 + row] * ibm[col * 4 + 2] +
                        pose[3 * 4 + row] * ibm[col * 4 + 3];
                }
            }
        }
    }

    for (auto& p : oc->gpuPrims) {
        if (!p.gpuMesh) continue;
        if (hasSkin && !p.sourcePrim.joints.empty() && !p.sourcePrim.weights.empty()) {
            const std::size_t vc = p.cpuBase.vertices.size();
            oc->scratchVerts.resize(vc);
            const std::size_t numJoints = oc->mesh.skin.jointNodeIndices.size();
            for (std::size_t i = 0; i < vc; ++i) {
                const auto& base = p.cpuBase.vertices[i];
                auto& dst = oc->scratchVerts[i];
                dst = base;
                if (i * 4 + 3 < p.sourcePrim.joints.size() && i * 4 + 3 < p.sourcePrim.weights.size()) {
                    float px = 0.0f, py = 0.0f, pz = 0.0f;
                    float totalW = 0.0f;
                    for (int k = 0; k < 4; ++k) {
                        const float w = p.sourcePrim.weights[i * 4 + k];
                        const uint8_t j = p.sourcePrim.joints[i * 4 + k];
                        if (w <= 0.0f || j >= numJoints) continue;
                        const float* m = &skinMats[static_cast<std::size_t>(j) * 16];
                        px += w * (m[0]*base.pos[0] + m[4]*base.pos[1] + m[8]*base.pos[2]  + m[12]);
                        py += w * (m[1]*base.pos[0] + m[5]*base.pos[1] + m[9]*base.pos[2]  + m[13]);
                        pz += w * (m[2]*base.pos[0] + m[6]*base.pos[1] + m[10]*base.pos[2] + m[14]);
                        totalW += w;
                    }
                    if (totalW > 1e-4f) {
                        dst.pos[0] = px / totalW;
                        dst.pos[1] = py / totalW;
                        dst.pos[2] = pz / totalW;
                    }
                }
            }
            backend->UpdateMeshVertices(p.gpuMesh, oc->scratchVerts);
        }
        cmd.mesh = p.gpuMesh;
        cmd.texture = ResolveTextureHandle(p.materialName, p.mat);
        if (!cmd.texture) cmd.texture = p.gpuTex;
        std::memcpy(cmd.tintRgba, p.tint, sizeof(p.tint));
        backend->DrawMesh(cmd);
    }
    return clump;
}

RwFrame* RpClumpGetFrame(const RpClump* clump) { return clump ? clump->frame : nullptr; }
RwInt32 RpClumpGetNumAtomics(const RpClump* clump) { return clump ? clump->numAtomics : 0; }
RpClump* RpClumpForAllAtomics(RpClump* clump, RpAtomicCallBack callback, void* pData) {
    if (!clump || !callback) return clump;
    for (RwInt32 i = 0; i < clump->numAtomics; ++i) {
        if (!callback(clump->atomics[i], pData)) break;
    }
    return clump;
}

RwFrame* RpAtomicGetFrame(const RpAtomic* atomic) { return atomic ? atomic->frame : nullptr; }
RpGeometry* RpAtomicGetGeometry(const RpAtomic* atomic) { return atomic ? atomic->geometry : nullptr; }
const RwSphere* RpAtomicGetBoundingSphere(const RpAtomic* atomic) { return atomic ? &atomic->boundingSphere : nullptr; }

RwInt32 RpGeometryGetNumMaterials(const RpGeometry* g) { return g ? g->numMaterials : 0; }
RpMaterial* RpGeometryGetMaterial(const RpGeometry* g, RwInt32 idx) {
    if (!g || idx < 0 || idx >= g->numMaterials) return nullptr;
    return g->materials[idx];
}
const RpGeometry* RpGeometryForAllMaterials(const RpGeometry* g, RpMaterialCallBack cb, void* pData) {
    if (!g || !cb) return g;
    for (RwInt32 i = 0; i < g->numMaterials; ++i) {
        if (!cb(g->materials[i], pData)) break;
    }
    return g;
}

RwTexture* RpMaterialGetTexture(const RpMaterial* m) { return m ? m->texture : nullptr; }
RpMaterial* RpMaterialSetTexture(RpMaterial* m, RwTexture* t) { if (m) m->texture = t; return m; }
RpMaterial* RpMaterialSetColor(RpMaterial* m, const RwRGBA* c) { if (m && c) m->color = *c; return m; }

RpLight* RpLightCreate(RwInt32 type) {
    auto* l = new RpLight{};
    l->type = static_cast<RpLightType>(type);
    return l;
}
RwBool RpLightDestroy(RpLight* l) { delete l; return rwTRUE; }
RpLight* RpLightSetFrame(RpLight* l, RwFrame* f) { if (l) l->frame = f; return l; }
RwFrame* RpLightGetFrame(const RpLight* l) { return l ? l->frame : nullptr; }
RpLight* RpLightSetColor(RpLight* l, const RwRGBAReal* c) { if (l && c) l->color = *c; return l; }

// Skin
RpSkin* RpSkinGeometryGetSkin(RpGeometry* g) { return g ? g->skin : nullptr; }
RpSkin* RpSkinAtomicGetSkin(RpAtomic* a) { return (a && a->geometry) ? a->geometry->skin : nullptr; }
RwUInt32 RpSkinGetNumBones(RpSkin* s) { return s ? static_cast<RwUInt32>(s->numBones) : 0; }
RpAtomic* RpSkinAtomicSetHAnimHierarchy(RpAtomic* a, RpHAnimHierarchy* h) { if (a) a->hierarchy = h; return a; }
RpHAnimHierarchy* RpSkinAtomicGetHAnimHierarchy(const RpAtomic* a) { return a ? a->hierarchy : nullptr; }

// Toon
RpToonInk* RpToonInkCreate(void) { return new RpToonInk{}; }
void RpToonInkDestroy(RpToonInk* ink) { delete ink; }
RpToonInk* RpToonInkSetName(RpToonInk* ink, const RwChar* name) {
    if (ink && name) std::strncpy(ink->name, name, sizeof(ink->name) - 1);
    return ink;
}
void RpToonInkSetColor(RpToonInk* ink, RwRGBA color) { if (ink) ink->color = color; }
void RpToonInkSetOverallThickness(RpToonInk* ink, RwReal t) { if (ink) ink->overallThickness = t; }
RpToonPaint* RpToonPaintCreate(void) { return new RpToonPaint{}; }
void RpToonPaintDestroy(RpToonPaint* p) { delete p; }
void RpToonPaintSetGradientTexture(RpToonPaint* p, RwTexture* t) { if (p) p->gradientTexture = t; }
RpToonGeo* RpToonGeometryGetToonGeo(RpGeometry* g) { return g ? g->toonGeo : nullptr; }
RpToonInk* RpToonGeoGetCreaseInk(const RpToonGeo* g) { return g ? g->creaseInk : nullptr; }
RpToonInk* RpToonGeoGetSilhouetteInk(const RpToonGeo* g) { return g ? g->silhouetteInk : nullptr; }
void RpToonGeoSetCreaseInk(RpToonGeo* g, RpToonInk* i) { if (g) g->creaseInk = i; }
void RpToonGeoSetSilhouetteInk(RpToonGeo* g, RpToonInk* i) { if (g) g->silhouetteInk = i; }
void RpToonGeoSetPaint(RpToonGeo* g, RpToonPaint* p) { if (g) g->paint = p; }
RpAtomic* RpToonAtomicEnable(RpAtomic* a) { if (a) a->toonEnabled = true; return a; }

// UVAnim / Dict / PVS / Random
RwBool RtDictDestroy(RtDict* dict) { delete dict; return rwTRUE; }
RtDict* RtDictSchemaStreamReadDict(RtDictSchema* schema, RwStream*) {
    auto* d = new RtDict{};
    d->schema = schema;
    return d;
}
void RtDictSchemaSetCurrentDict(RtDictSchema* schema, RtDict* dict) { if (schema) schema->currentDict = dict; }
RtDict* RtDictSchemaGetCurrentDict(RtDictSchema* schema) { return schema ? schema->currentDict : nullptr; }
RtDictSchema* RpUVAnimGetDictSchema(void) { return &g_uvAnimSchema; }
RwBool RpMaterialUVAnimExists(const RpMaterial*) { return rwFALSE; }
void RpMaterialUVAnimAddAnimTime(RpMaterial*, RwReal) {}
void RpMaterialUVAnimApplyUpdate(RpMaterial*) {}

RwBool RpPVSHook(RpWorld*) { return rwFALSE; }
void RpPVSUnhook(RpWorld*) {}
void RpPVSSetViewPosition(RpWorld*, RwV3d*) {}
void RpPVSQuery(RpWorld*, RwV3d*) {}

void RpRandomSeed(RwUInt32 seed) { g_rng.seed(seed); }
RwUInt32 RpRandom(void) { return static_cast<RwUInt32>(g_rng()); }
