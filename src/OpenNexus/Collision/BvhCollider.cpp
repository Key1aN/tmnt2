#include "Collision/BvhCollider.hpp"

#include "Math/DetMath.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>

namespace opennexus {

namespace {

inline RwV3d Sub(const RwV3d& a, const RwV3d& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline RwV3d Add(const RwV3d& a, const RwV3d& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline RwV3d Scale(const RwV3d& a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float Dot(const RwV3d& a, const RwV3d& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline RwV3d Cross(const RwV3d& a, const RwV3d& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float Len(const RwV3d& v) { return DetMath::Sqrt(Dot(v, v)); }

RwV3d TriCentroid(const BvhTriangle& t) {
    return {(t.v0.x + t.v1.x + t.v2.x) / 3.0f,
            (t.v0.y + t.v1.y + t.v2.y) / 3.0f,
            (t.v0.z + t.v1.z + t.v2.z) / 3.0f};
}

bool AabbIntersectsSphere(const RwV3d& bmin, const RwV3d& bmax, const RwV3d& c, float r) {
    const float x = std::clamp(c.x, bmin.x, bmax.x);
    const float y = std::clamp(c.y, bmin.y, bmax.y);
    const float z = std::clamp(c.z, bmin.z, bmax.z);
    const float dx = c.x - x, dy = c.y - y, dz = c.z - z;
    return (dx * dx + dy * dy + dz * dz) <= (r * r);
}

bool AabbIntersectsAabb(const RwV3d& aMin, const RwV3d& aMax, const RwV3d& bMin, const RwV3d& bMax) {
    return (aMin.x <= bMax.x && aMax.x >= bMin.x) &&
           (aMin.y <= bMax.y && aMax.y >= bMin.y) &&
           (aMin.z <= bMax.z && aMax.z >= bMin.z);
}

bool AabbIntersectsSegment(const RwV3d& bmin, const RwV3d& bmax, const RwV3d& start, const RwV3d& dir, float tMax) {
    float t0 = 0.0f;
    float t1 = tMax;
    const float s[3] = {start.x, start.y, start.z};
    const float d[3] = {dir.x, dir.y, dir.z};
    const float mn[3] = {bmin.x, bmin.y, bmin.z};
    const float mx[3] = {bmax.x, bmax.y, bmax.z};

    for (int i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-8f) {
            if (s[i] < mn[i] || s[i] > mx[i]) return false;
        } else {
            const float inv = 1.0f / d[i];
            float a = (mn[i] - s[i]) * inv;
            float b = (mx[i] - s[i]) * inv;
            if (a > b) std::swap(a, b);
            t0 = std::max(t0, a);
            t1 = std::min(t1, b);
            if (t0 > t1) return false;
        }
    }
    return true;
}

// Möller–Trumbore ray-triangle intersection
bool RayTriangle(const RwV3d& orig, const RwV3d& dir, const BvhTriangle& tri, float& outT) {
    const RwV3d e1 = Sub(tri.v1, tri.v0);
    const RwV3d e2 = Sub(tri.v2, tri.v0);
    const RwV3d pvec = Cross(dir, e2);
    const float det = Dot(e1, pvec);
    if (std::fabs(det) < 1e-7f) return false;
    const float invDet = 1.0f / det;
    const RwV3d tvec = Sub(orig, tri.v0);
    const float u = Dot(tvec, pvec) * invDet;
    if (u < 0.0f || u > 1.0f) return false;
    const RwV3d qvec = Cross(tvec, e1);
    const float v = Dot(dir, qvec) * invDet;
    if (v < 0.0f || u + v > 1.0f) return false;
    const float t = Dot(e2, qvec) * invDet;
    if (t < 0.0f) return false;
    outT = t;
    return true;
}

RwV3d ClosestPointOnTriangle(const RwV3d& p, const RwV3d& a, const RwV3d& b, const RwV3d& c) {
    const RwV3d ab = Sub(b, a);
    const RwV3d ac = Sub(c, a);
    const RwV3d ap = Sub(p, a);
    const float d1 = Dot(ab, ap);
    const float d2 = Dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return a;

    const RwV3d bp = Sub(p, b);
    const float d3 = Dot(ab, bp);
    const float d4 = Dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return b;

    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        return Add(a, Scale(ab, d1 / (d1 - d3)));
    }

    const RwV3d cp = Sub(p, c);
    const float d5 = Dot(ab, cp);
    const float d6 = Dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return c;

    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        return Add(a, Scale(ac, d2 / (d2 - d6)));
    }

    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        return Add(b, Scale(Sub(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
    }

    const float denom = 1.0f / (va + vb + vc);
    const float v = vb * denom;
    const float w = vc * denom;
    return Add(a, Add(Scale(ab, v), Scale(ac, w)));
}

} // namespace

SurfaceAttribute SurfaceAttributeFromMaterialName(std::string_view name) {
    std::string lower;
    lower.reserve(name.size());
    for (char ch : name) lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));

    if (lower == "water")    return SurfaceAttribute::Water;
    if (lower == "snow")     return SurfaceAttribute::Snow;
    if (lower == "slip")     return SurfaceAttribute::Slip;
    if (lower == "magma")    return SurfaceAttribute::Magma;
    if (lower == "death")    return SurfaceAttribute::Death;
    if (lower == "poison")   return SurfaceAttribute::Poison;
    if (lower == "grass")    return SurfaceAttribute::Grass;
    if (lower == "jump")     return SurfaceAttribute::Jump;
    if (lower == "missjump") return SurfaceAttribute::MissJump;
    if (lower == "damage")   return SurfaceAttribute::Damage;
    if (lower == "oneway")   return SurfaceAttribute::OneWay;
    if (lower == "sand")     return SurfaceAttribute::Sand;
    if (lower == "mesh")     return SurfaceAttribute::Mesh;
    if (lower == "dobon")    return SurfaceAttribute::Dobon;
    return SurfaceAttribute::Unknown;
}

const char* SurfaceAttributeName(SurfaceAttribute attr) {
    switch (attr) {
    case SurfaceAttribute::Water:    return "water";
    case SurfaceAttribute::Snow:     return "snow";
    case SurfaceAttribute::Slip:     return "slip";
    case SurfaceAttribute::Magma:    return "magma";
    case SurfaceAttribute::Death:    return "death";
    case SurfaceAttribute::Poison:   return "poison";
    case SurfaceAttribute::Grass:    return "grass";
    case SurfaceAttribute::Jump:     return "jump";
    case SurfaceAttribute::MissJump: return "missjump";
    case SurfaceAttribute::Damage:   return "damage";
    case SurfaceAttribute::OneWay:   return "oneway";
    case SurfaceAttribute::Sand:     return "sand";
    case SurfaceAttribute::Mesh:     return "mesh";
    case SurfaceAttribute::Dobon:    return "dobon";
    default:                         return "unknown";
    }
}

void BvhCollider::Build(std::vector<BvhTriangle> triangles) {
    m_triangles = std::move(triangles);
    m_nodes.clear();
    if (!m_triangles.empty()) {
        m_nodes.reserve(m_triangles.size() * 2);
        BuildRecursive(0, static_cast<uint32_t>(m_triangles.size()));
    }
}

void BvhCollider::BuildFromMesh(const ConvertedMesh& mesh) {
    std::vector<BvhTriangle> tris;
    for (const auto& p : mesh.primitives) {
        const auto attr = SurfaceAttributeFromMaterialName(p.materialName);
        for (std::size_t i = 0; i + 2 < p.indices.size(); i += 3) {
            const uint32_t i0 = p.indices[i], i1 = p.indices[i + 1], i2 = p.indices[i + 2];
            if ((i0 * 3 + 2) >= p.positions.size() ||
                (i1 * 3 + 2) >= p.positions.size() ||
                (i2 * 3 + 2) >= p.positions.size()) {
                continue;
            }
            BvhTriangle t;
            t.v0 = {p.positions[i0 * 3], p.positions[i0 * 3 + 1], p.positions[i0 * 3 + 2]};
            t.v1 = {p.positions[i1 * 3], p.positions[i1 * 3 + 1], p.positions[i1 * 3 + 2]};
            t.v2 = {p.positions[i2 * 3], p.positions[i2 * 3 + 1], p.positions[i2 * 3 + 2]};
            RwV3d n = Cross(Sub(t.v1, t.v0), Sub(t.v2, t.v0));
            const float l = Len(n);
            t.normal = (l > 1e-6f) ? Scale(n, 1.0f / l) : RwV3d{0.0f, 1.0f, 0.0f};
            t.color = {p.rgba[0], p.rgba[1], p.rgba[2], p.rgba[3]};
            t.materialName = p.materialName;
            t.attribute = attr;
            t.triangleIndex = static_cast<uint32_t>(tris.size());
            tris.push_back(std::move(t));
        }
    }
    Build(std::move(tris));
}

int BvhCollider::BuildRecursive(uint32_t start, uint32_t count) {
    const int nodeIdx = static_cast<int>(m_nodes.size());
    m_nodes.emplace_back();

    RwV3d bmin = m_triangles[start].v0;
    RwV3d bmax = bmin;
    auto expand = [&](const RwV3d& p) {
        bmin.x = std::min(bmin.x, p.x); bmin.y = std::min(bmin.y, p.y); bmin.z = std::min(bmin.z, p.z);
        bmax.x = std::max(bmax.x, p.x); bmax.y = std::max(bmax.y, p.y); bmax.z = std::max(bmax.z, p.z);
    };
    for (uint32_t i = start; i < start + count; ++i) {
        expand(m_triangles[i].v0);
        expand(m_triangles[i].v1);
        expand(m_triangles[i].v2);
    }
    m_nodes[nodeIdx].bmin = bmin;
    m_nodes[nodeIdx].bmax = bmax;

    if (count <= 4) {
        m_nodes[nodeIdx].start = start;
        m_nodes[nodeIdx].count = count;
        return nodeIdx;
    }

    const float dx = bmax.x - bmin.x;
    const float dy = bmax.y - bmin.y;
    const float dz = bmax.z - bmin.z;
    const int axis = (dx >= dy && dx >= dz) ? 0 : (dy >= dz ? 1 : 2);

    const uint32_t mid = start + count / 2;
    std::nth_element(
        m_triangles.begin() + start,
        m_triangles.begin() + mid,
        m_triangles.begin() + start + count,
        [axis](const BvhTriangle& a, const BvhTriangle& b) {
            const RwV3d ca = TriCentroid(a), cb = TriCentroid(b);
            if (axis == 0) return ca.x < cb.x;
            if (axis == 1) return ca.y < cb.y;
            return ca.z < cb.z;
        });

    const int left = BuildRecursive(start, mid - start);
    const int right = BuildRecursive(mid, start + count - mid);
    m_nodes[nodeIdx].left = left;
    m_nodes[nodeIdx].right = right;
    return nodeIdx;
}

void BvhCollider::QuerySegment(
    int nodeIdx, const RwV3d& start, const RwV3d& dir, float segLen, uint32_t flags, CollisionHit& best) const {
    if (nodeIdx < 0) return;
    const auto& n = m_nodes[nodeIdx];
    const float tLimit = best.hit ? best.t : 1.0f;
    if (!AabbIntersectsSegment(n.bmin, n.bmax, start, dir, tLimit)) return;

    if (n.count > 0) {
        for (uint32_t i = n.start; i < n.start + n.count; ++i) {
            const auto& tri = m_triangles[i];
            if ((flags & kCollCheckOneWay) && tri.attribute == SurfaceAttribute::OneWay) continue;
            float t = 0.0f;
            if (RayTriangle(start, dir, tri, t) && t <= 1.0f && (!best.hit || t < best.t)) {
                best.hit = true;
                best.t = t;
                best.distance = t * segLen;
                best.point = Add(start, Scale(dir, t));
                best.normal = tri.normal;
                best.color = tri.color;
                best.materialName = tri.materialName;
                best.attribute = tri.attribute;
                best.triangleIndex = tri.triangleIndex;
            }
        }
        return;
    }

    QuerySegment(n.left, start, dir, segLen, flags, best);
    QuerySegment(n.right, start, dir, segLen, flags, best);
}

void BvhCollider::QuerySphere(
    int nodeIdx, const RwV3d& center, float radius, const RwV3d* vel, uint32_t flags,
    CollisionHit& best, CollisionHit* bestWall) const {
    if (nodeIdx < 0) return;
    const auto& n = m_nodes[nodeIdx];
    if (!AabbIntersectsSphere(n.bmin, n.bmax, center, radius)) return;

    if (n.count > 0) {
        const float wallCos = DetMath::Cos(135.0f * (DetMath::kPi / 180.0f));
        for (uint32_t i = n.start; i < n.start + n.count; ++i) {
            const auto& tri = m_triangles[i];
            const RwV3d pt = ClosestPointOnTriangle(center, tri.v0, tri.v1, tri.v2);
            const RwV3d diff = Sub(center, pt);
            const float dist = Len(diff);
            if (dist > radius) continue;

            if (!((flags & kCollCheckOneWay) && tri.attribute == SurfaceAttribute::OneWay)) {
                if (!best.hit || dist < best.distance) {
                    best.hit = true;
                    best.distance = dist;
                    best.point = pt;
                    best.normal = (dist > 1e-6f) ? Scale(diff, 1.0f / dist) : tri.normal;
                    best.color = tri.color;
                    best.materialName = tri.materialName;
                    best.attribute = tri.attribute;
                    best.triangleIndex = tri.triangleIndex;
                }
            }

            if (bestWall && ((flags & kCollCheckWallJump) || tri.attribute == SurfaceAttribute::Jump) && vel) {
                if (Dot(*vel, tri.normal) > wallCos && (!bestWall->hit || dist < bestWall->distance)) {
                    bestWall->hit = true;
                    bestWall->distance = dist;
                    bestWall->point = pt;
                    bestWall->normal = tri.normal;
                    bestWall->color = tri.color;
                    bestWall->materialName = tri.materialName;
                    bestWall->attribute = tri.attribute;
                    bestWall->triangleIndex = tri.triangleIndex;
                }
            }
        }
        return;
    }

    QuerySphere(n.left, center, radius, vel, flags, best, bestWall);
    QuerySphere(n.right, center, radius, vel, flags, best, bestWall);
}

bool BvhCollider::IntersectLine(
    const RwV3d& start, const RwV3d& end, CollisionHit& outHit, uint32_t checkFlags) const {
    outHit = CollisionHit{};
    if (m_nodes.empty()) return false;
    const RwV3d dir = Sub(end, start);
    const float segLen = Len(dir);
    QuerySegment(0, start, dir, segLen, checkFlags, outHit);
    return outHit.hit;
}

bool BvhCollider::IntersectSphere(
    const RwV3d& center, float radius, const RwV3d* velocity, uint32_t checkFlags,
    CollisionHit& outHit, CollisionHit* outWallJumpHit) const {
    outHit = CollisionHit{};
    if (outWallJumpHit) *outWallJumpHit = CollisionHit{};
    if (m_nodes.empty()) return false;
    QuerySphere(0, center, radius, velocity, checkFlags, outHit, outWallJumpHit);
    return outHit.hit;
}

bool BvhCollider::IntersectPoint(const RwV3d& point, float maxRadius, CollisionHit& outHit) const {
    return IntersectSphere(point, maxRadius, nullptr, 0, outHit, nullptr);
}

void BvhCollider::QuerySegmentAll(
    int nodeIdx, const RwV3d& start, const RwV3d& dir, float segLen, uint32_t flags,
    std::vector<CollisionHit>& hits) const {
    if (nodeIdx < 0) return;
    const auto& n = m_nodes[nodeIdx];
    if (!AabbIntersectsSegment(n.bmin, n.bmax, start, dir, 1.0f)) return;

    if (n.count > 0) {
        for (uint32_t i = n.start; i < n.start + n.count; ++i) {
            const auto& tri = m_triangles[i];
            if ((flags & kCollCheckOneWay) && tri.attribute == SurfaceAttribute::OneWay) continue;
            float t = 0.0f;
            if (RayTriangle(start, dir, tri, t) && t <= 1.0f) {
                CollisionHit h{};
                h.hit = true;
                h.t = t;
                h.distance = t * segLen;
                h.point = Add(start, Scale(dir, t));
                h.normal = tri.normal;
                h.color = tri.color;
                h.materialName = tri.materialName;
                h.attribute = tri.attribute;
                h.triangleIndex = tri.triangleIndex;
                hits.push_back(std::move(h));
            }
        }
        return;
    }

    QuerySegmentAll(n.left, start, dir, segLen, flags, hits);
    QuerySegmentAll(n.right, start, dir, segLen, flags, hits);
}

void BvhCollider::QuerySphereAll(
    int nodeIdx, const RwV3d& center, float radius, uint32_t flags,
    std::vector<CollisionHit>& hits) const {
    if (nodeIdx < 0) return;
    const auto& n = m_nodes[nodeIdx];
    if (!AabbIntersectsSphere(n.bmin, n.bmax, center, radius)) return;

    if (n.count > 0) {
        for (uint32_t i = n.start; i < n.start + n.count; ++i) {
            const auto& tri = m_triangles[i];
            if ((flags & kCollCheckOneWay) && tri.attribute == SurfaceAttribute::OneWay) continue;
            const RwV3d pt = ClosestPointOnTriangle(center, tri.v0, tri.v1, tri.v2);
            const RwV3d diff = Sub(center, pt);
            const float dist = Len(diff);
            if (dist > radius) continue;

            CollisionHit h{};
            h.hit = true;
            h.distance = dist;
            h.point = pt;
            h.normal = (dist > 1e-6f) ? Scale(diff, 1.0f / dist) : tri.normal;
            h.color = tri.color;
            h.materialName = tri.materialName;
            h.attribute = tri.attribute;
            h.triangleIndex = tri.triangleIndex;
            hits.push_back(std::move(h));
        }
        return;
    }

    QuerySphereAll(n.left, center, radius, flags, hits);
    QuerySphereAll(n.right, center, radius, flags, hits);
}

void BvhCollider::QueryBoxAll(
    int nodeIdx, const RwV3d& bmin, const RwV3d& bmax,
    std::vector<CollisionHit>& hits) const {
    if (nodeIdx < 0) return;
    const auto& n = m_nodes[nodeIdx];
    if (!AabbIntersectsAabb(n.bmin, n.bmax, bmin, bmax)) return;

    if (n.count > 0) {
        for (uint32_t i = n.start; i < n.start + n.count; ++i) {
            const auto& tri = m_triangles[i];
            RwV3d tmin{
                std::min({tri.v0.x, tri.v1.x, tri.v2.x}),
                std::min({tri.v0.y, tri.v1.y, tri.v2.y}),
                std::min({tri.v0.z, tri.v1.z, tri.v2.z})};
            RwV3d tmax{
                std::max({tri.v0.x, tri.v1.x, tri.v2.x}),
                std::max({tri.v0.y, tri.v1.y, tri.v2.y}),
                std::max({tri.v0.z, tri.v1.z, tri.v2.z})};
            if (!AabbIntersectsAabb(tmin, tmax, bmin, bmax)) continue;

            CollisionHit h{};
            h.hit = true;
            h.point = TriCentroid(tri);
            h.normal = tri.normal;
            h.color = tri.color;
            h.materialName = tri.materialName;
            h.attribute = tri.attribute;
            h.triangleIndex = tri.triangleIndex;
            hits.push_back(std::move(h));
        }
        return;
    }

    QueryBoxAll(n.left, bmin, bmax, hits);
    QueryBoxAll(n.right, bmin, bmax, hits);
}

void BvhCollider::QueryAllLine(
    const RwV3d& start, const RwV3d& end, std::vector<CollisionHit>& outHits, uint32_t checkFlags) const {
    outHits.clear();
    if (m_nodes.empty()) return;
    const RwV3d dir = Sub(end, start);
    const float segLen = Len(dir);
    QuerySegmentAll(0, start, dir, segLen, checkFlags, outHits);
    std::sort(outHits.begin(), outHits.end(), [](const CollisionHit& a, const CollisionHit& b) {
        return a.t < b.t;
    });
}

void BvhCollider::QueryAllSphere(
    const RwV3d& center, float radius, const RwV3d* /*velocity*/, uint32_t checkFlags,
    std::vector<CollisionHit>& outHits) const {
    outHits.clear();
    if (m_nodes.empty()) return;
    QuerySphereAll(0, center, radius, checkFlags, outHits);
    std::sort(outHits.begin(), outHits.end(), [](const CollisionHit& a, const CollisionHit& b) {
        return a.distance < b.distance;
    });
}

void BvhCollider::QueryAllPoint(
    const RwV3d& point, float maxRadius, std::vector<CollisionHit>& outHits) const {
    QueryAllSphere(point, maxRadius, nullptr, 0, outHits);
}

void BvhCollider::QueryAllBox(
    const RwV3d& bmin, const RwV3d& bmax, std::vector<CollisionHit>& outHits) const {
    outHits.clear();
    if (m_nodes.empty()) return;
    QueryBoxAll(0, bmin, bmax, outHits);
}

std::map<SurfaceAttribute, std::size_t> BvhCollider::CountByAttribute() const {
    std::map<SurfaceAttribute, std::size_t> counts;
    for (const auto& t : m_triangles) counts[t.attribute]++;
    return counts;
}

} // namespace opennexus
