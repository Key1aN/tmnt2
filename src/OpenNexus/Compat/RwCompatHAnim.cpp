#include "Compat/RwCompat/rphanim.h"
#include "Assets/RwMeshToGlb.hpp"

#include <cmath>
#include <cstring>
#include <vector>

namespace {

void QuatToRwMatrix(RwMatrix& m, const float q[4], const float t[3]) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float xx = x * x, yy = y * y, zz = z * z;
    const float xy = x * y, xz = x * z, yz = y * z;
    const float wx = w * x, wy = w * y, wz = w * z;

    m.right = {1.0f - 2.0f * (yy + zz), 2.0f * (xy + wz),         2.0f * (xz - wy)};
    m.up    = {2.0f * (xy - wz),        1.0f - 2.0f * (xx + zz),  2.0f * (yz + wx)};
    m.at    = {2.0f * (xz + wy),        2.0f * (yz - wx),         1.0f - 2.0f * (xx + yy)};
    m.pos   = {t[0], t[1], t[2]};
    m.flags = rwMATRIXTYPEORTHONORMAL;
    m.pad1 = m.pad2 = m.pad3 = 0;
}

void SlerpQuat(float out[4], const float a[4], const float b[4], float t) {
    float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    float bx = b[0], by = b[1], bz = b[2], bw = b[3];
    if (dot < 0.0f) {
        dot = -dot;
        bx = -bx; by = -by; bz = -bz; bw = -bw;
    }
    if (dot > 0.9995f) {
        out[0] = a[0] + (bx - a[0]) * t;
        out[1] = a[1] + (by - a[1]) * t;
        out[2] = a[2] + (bz - a[2]) * t;
        out[3] = a[3] + (bw - a[3]) * t;
    } else {
        const float theta0 = std::acos(dot);
        const float theta = theta0 * t;
        const float sinTheta = std::sin(theta);
        const float sinTheta0 = std::sin(theta0);
        const float s0 = std::cos(theta) - dot * sinTheta / sinTheta0;
        const float s1 = sinTheta / sinTheta0;
        out[0] = s0 * a[0] + s1 * bx;
        out[1] = s0 * a[1] + s1 * by;
        out[2] = s0 * a[2] + s1 * bz;
        out[3] = s0 * a[3] + s1 * bw;
    }
    const float len = std::sqrt(out[0]*out[0] + out[1]*out[1] + out[2]*out[2] + out[3]*out[3]);
    if (len > 1e-6f) {
        out[0] /= len; out[1] /= len; out[2] /= len; out[3] /= len;
    }
}

} // namespace

RwBool RtAnimInitialize(void) { return rwTRUE; }
RwBool RpHAnimPluginAttach(void) { return rwTRUE; }

RtAnimAnimation* RtAnimAnimationStreamRead(RwStream* stream) {
    const RwUInt8* ptr = nullptr;
    RwUInt32 len = 0;
    if (!OnxRwCompat_ExtractChunk(stream, rwID_ANIMANIMATION, 0, ptr, len)) return nullptr;
    std::vector<uint8_t> chunk(ptr, ptr + len);
    auto* clip = new opennexus::AnimationClip{};
    opennexus::ConvertedMesh emptySkel;
    std::string err;
    if (!opennexus::RwMeshToGlb::ParseRtAnimAnimation(chunk, "anim", emptySkel, *clip, err)) {
        delete clip;
        return nullptr;
    }
    auto* anim = new RtAnimAnimation{};
    anim->typeID = 1;
    anim->duration = clip->duration;
    anim->numFrames = static_cast<RwInt32>(clip->channels.size());
    anim->internalClip = clip;
    return anim;
}

RwBool RtAnimAnimationDestroy(RtAnimAnimation* animation) {
    if (!animation) return rwFALSE;
    delete static_cast<opennexus::AnimationClip*>(animation->internalClip);
    delete animation;
    return rwTRUE;
}

RpHAnimHierarchy* RpHAnimHierarchyCreateFromHierarchy(RpHAnimHierarchy* src, RpHAnimHierarchyFlag flags, RwInt32) {
    if (!src) return nullptr;
    auto* h = new RpHAnimHierarchy{};
    h->flags = flags;
    h->numNodes = src->numNodes;
    h->parentFrame = src->parentFrame;
    if (h->numNodes > 0) {
        h->pMatrixArray = new RwMatrix[static_cast<std::size_t>(h->numNodes)];
        h->pNodeInfo = new RpHAnimNodeInfo[static_cast<std::size_t>(h->numNodes)];
        h->pParentIndices = new RwInt32[static_cast<std::size_t>(h->numNodes)];
        h->pBindPose = new RwMatrix[static_cast<std::size_t>(h->numNodes)];
        std::memcpy(h->pNodeInfo, src->pNodeInfo, static_cast<std::size_t>(h->numNodes) * sizeof(RpHAnimNodeInfo));
        for (RwInt32 i = 0; i < h->numNodes; ++i) {
            h->pParentIndices[i] = src->pParentIndices ? src->pParentIndices[i] : -1;
            if (src->pBindPose) {
                h->pBindPose[i] = src->pBindPose[i];
                h->pMatrixArray[i] = src->pBindPose[i];
            } else {
                RwMatrixSetIdentity(&h->pBindPose[i]);
                RwMatrixSetIdentity(&h->pMatrixArray[i]);
            }
        }
    }
    return h;
}

RwBool RpHAnimHierarchyDestroy(RpHAnimHierarchy* hierarchy) {
    if (!hierarchy) return rwFALSE;
    if (hierarchy->parentFrame && hierarchy->parentFrame->hanimHierarchy == hierarchy) {
        hierarchy->parentFrame->hanimHierarchy = nullptr;
    }
    delete[] hierarchy->pMatrixArray;
    delete[] hierarchy->pNodeInfo;
    delete[] hierarchy->pParentIndices;
    delete[] hierarchy->pBindPose;
    delete hierarchy;
    return rwTRUE;
}

RpHAnimHierarchy* RpHAnimFrameGetHierarchy(RwFrame* frame) {
    return frame ? static_cast<RpHAnimHierarchy*>(frame->hanimHierarchy) : nullptr;
}

RpHAnimHierarchy* RpHAnimHierarchyAttach(RpHAnimHierarchy* hierarchy) { return hierarchy; }

RwMatrix* RpHAnimHierarchyGetMatrixArray(RpHAnimHierarchy* hierarchy) {
    return hierarchy ? hierarchy->pMatrixArray : nullptr;
}

RwInt32 RpHAnimIDGetIndex(RpHAnimHierarchy* hierarchy, RwInt32 ID) {
    if (!hierarchy || !hierarchy->pNodeInfo) return -1;
    for (RwInt32 i = 0; i < hierarchy->numNodes; ++i) {
        if (hierarchy->pNodeInfo[i].nodeID == ID) return i;
    }
    return -1;
}

RwBool RpHAnimHierarchySetCurrentAnim(RpHAnimHierarchy* hierarchy, RtAnimAnimation* anim) {
    if (!hierarchy) return rwFALSE;
    hierarchy->currentAnim = anim;
    hierarchy->currentTime = 0.0f;
    return rwTRUE;
}

RwBool RpHAnimHierarchySetCurrentAnimTime(RpHAnimHierarchy* hierarchy, RwReal time) {
    if (!hierarchy) return rwFALSE;
    hierarchy->currentTime = time;
    return rwTRUE;
}

RwBool RpHAnimHierarchyAddAnimTime(RpHAnimHierarchy* hierarchy, RwReal time) {
    if (!hierarchy) return rwFALSE;
    hierarchy->currentTime += time;
    if (hierarchy->currentAnim && hierarchy->currentAnim->duration > 0.0f) {
        while (hierarchy->currentTime > hierarchy->currentAnim->duration) {
            hierarchy->currentTime -= hierarchy->currentAnim->duration;
        }
    }
    return rwTRUE;
}

RwBool RpHAnimHierarchySetKeyFrameCallBacks(RpHAnimHierarchy*, RwInt32) { return rwTRUE; }

RwBool RpHAnimHierarchyUpdateMatrices(RpHAnimHierarchy* hierarchy) {
    if (!hierarchy || !hierarchy->pMatrixArray || hierarchy->numNodes <= 0) return rwFALSE;
    const auto n = static_cast<std::size_t>(hierarchy->numNodes);
    std::vector<RwMatrix> locals(n);
    for (std::size_t i = 0; i < n; ++i) {
        if (hierarchy->pBindPose) {
            locals[i] = hierarchy->pBindPose[i];
        } else {
            RwMatrixSetIdentity(&locals[i]);
        }
    }

    auto* clip = hierarchy->currentAnim ? static_cast<opennexus::AnimationClip*>(hierarchy->currentAnim->internalClip) : nullptr;
    if (clip) {
        const float t = hierarchy->currentTime;
        for (const auto& ch : clip->channels) {
            if (ch.targetNode < 0 || ch.targetNode >= hierarchy->numNodes || ch.times.empty()) continue;
            std::size_t idx0 = 0;
            std::size_t idx1 = 0;
            float alpha = 0.0f;
            if (ch.times.size() > 1) {
                for (std::size_t k = 0; k + 1 < ch.times.size(); ++k) {
                    if (t >= ch.times[k] && t <= ch.times[k + 1]) {
                        idx0 = k;
                        idx1 = k + 1;
                        const float dt = ch.times[idx1] - ch.times[idx0];
                        alpha = dt > 1e-6f ? (t - ch.times[idx0]) / dt : 0.0f;
                        break;
                    }
                }
                if (t >= ch.times.back()) idx0 = idx1 = ch.times.size() - 1;
            }
            float q[4]{0, 0, 0, 1};
            if (idx1 * 4 + 3 < ch.rotations.size()) {
                SlerpQuat(q, &ch.rotations[idx0 * 4], &ch.rotations[idx1 * 4], alpha);
            }
            float pos[3]{0, 0, 0};
            if (idx1 * 3 + 2 < ch.translations.size()) {
                for (int c = 0; c < 3; ++c) {
                    pos[c] = ch.translations[idx0 * 3 + c] + (ch.translations[idx1 * 3 + c] - ch.translations[idx0 * 3 + c]) * alpha;
                }
            }
            QuatToRwMatrix(locals[static_cast<std::size_t>(ch.targetNode)], q, pos);
        }
    }

    // Propagate local -> model-space transforms parent-to-child.
    std::vector<uint8_t> computed(n, 0);
    auto eval = [&](auto&& self, std::size_t i) -> void {
        if (computed[i]) return;
        computed[i] = 1;
        const RwInt32 p = hierarchy->pParentIndices ? hierarchy->pParentIndices[i] : -1;
        if (p >= 0 && p < hierarchy->numNodes && static_cast<std::size_t>(p) != i) {
            self(self, static_cast<std::size_t>(p));
            RwMatrixMultiply(&hierarchy->pMatrixArray[i], &locals[i], &hierarchy->pMatrixArray[static_cast<std::size_t>(p)]);
        } else {
            hierarchy->pMatrixArray[i] = locals[i];
        }
    };
    for (std::size_t i = 0; i < n; ++i) {
        eval(eval, i);
    }
    return rwTRUE;
}

RwBool RpHAnimHierarchyBlend(RpHAnimHierarchy* outH, RpHAnimHierarchy* in1, RpHAnimHierarchy* in2, RwReal alpha) {
    if (!outH || !in1 || !in2 || !outH->pMatrixArray || !in1->pMatrixArray || !in2->pMatrixArray) return rwFALSE;
    const RwInt32 n = (outH->numNodes < in1->numNodes) ? outH->numNodes : in1->numNodes;
    const RwInt32 m = (n < in2->numNodes) ? n : in2->numNodes;
    for (RwInt32 i = 0; i < m; ++i) {
        const auto& a = in1->pMatrixArray[i];
        const auto& b = in2->pMatrixArray[i];
        auto& o = outH->pMatrixArray[i];
        o.right = {a.right.x + (b.right.x - a.right.x) * alpha, a.right.y + (b.right.y - a.right.y) * alpha, a.right.z + (b.right.z - a.right.z) * alpha};
        o.up    = {a.up.x    + (b.up.x    - a.up.x)    * alpha, a.up.y    + (b.up.y    - a.up.y)    * alpha, a.up.z    + (b.up.z    - a.up.z)    * alpha};
        o.at    = {a.at.x    + (b.at.x    - a.at.x)    * alpha, a.at.y    + (b.at.y    - a.at.y)    * alpha, a.at.z    + (b.at.z    - a.at.z)    * alpha};
        o.pos   = {a.pos.x   + (b.pos.x   - a.pos.x)   * alpha, a.pos.y   + (b.pos.y   - a.pos.y)   * alpha, a.pos.z   + (b.pos.z   - a.pos.z)   * alpha};
    }
    return rwTRUE;
}
