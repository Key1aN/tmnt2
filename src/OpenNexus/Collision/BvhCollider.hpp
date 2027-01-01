#pragma once

#include "Assets/RwMeshToGlb.hpp"
#include "Compat/RwMathTypes.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace opennexus {

// Exact match to src/Game/System/Map/MapAttribute.cpp
enum class SurfaceAttribute {
    Unknown = 0,
    Water,
    Snow,
    Slip,
    Magma,
    Death,
    Poison,
    Grass,
    Jump,
    MissJump,
    Damage,
    OneWay,
    Sand,
    Mesh,
    Dobon
};

inline constexpr uint32_t kCollCheckOneWay   = 1u << 0;
inline constexpr uint32_t kCollCheckWallJump = 1u << 1;

SurfaceAttribute SurfaceAttributeFromMaterialName(std::string_view name);
const char* SurfaceAttributeName(SurfaceAttribute attr);

struct BvhTriangle {
    RwV3d v0{};
    RwV3d v1{};
    RwV3d v2{};
    RwV3d normal{0.0f, 1.0f, 0.0f};
    RwRGBA color{255, 255, 255, 255};
    std::string materialName;
    SurfaceAttribute attribute = SurfaceAttribute::Unknown;
    uint32_t triangleIndex = 0;
};

struct CollisionHit {
    bool hit = false;
    float distance = 0.0f;
    float t = 0.0f;
    RwV3d point{};
    RwV3d normal{0.0f, 1.0f, 0.0f};
    RwRGBA color{255, 255, 255, 255};
    std::string materialName;
    SurfaceAttribute attribute = SurfaceAttribute::Unknown;
    uint32_t triangleIndex = 0;
};

class BvhCollider {
public:
    void Build(std::vector<BvhTriangle> triangles);
    void BuildFromMesh(const ConvertedMesh& mesh);

    bool IntersectLine(
        const RwV3d& start,
        const RwV3d& end,
        CollisionHit& outHit,
        uint32_t checkFlags = 0) const;

    bool IntersectSphere(
        const RwV3d& center,
        float radius,
        const RwV3d* velocity,
        uint32_t checkFlags,
        CollisionHit& outHit,
        CollisionHit* outWallJumpHit = nullptr) const;

    bool IntersectPoint(const RwV3d& point, float maxRadius, CollisionHit& outHit) const;

    void QueryAllLine(
        const RwV3d& start,
        const RwV3d& end,
        std::vector<CollisionHit>& outHits,
        uint32_t checkFlags = 0) const;

    void QueryAllSphere(
        const RwV3d& center,
        float radius,
        const RwV3d* velocity,
        uint32_t checkFlags,
        std::vector<CollisionHit>& outHits) const;

    void QueryAllPoint(
        const RwV3d& point,
        float maxRadius,
        std::vector<CollisionHit>& outHits) const;

    void QueryAllBox(
        const RwV3d& bmin,
        const RwV3d& bmax,
        std::vector<CollisionHit>& outHits) const;

    std::size_t TriangleCount() const { return m_triangles.size(); }
    std::size_t NodeCount() const { return m_nodes.size(); }
    const std::vector<BvhTriangle>& Triangles() const { return m_triangles; }
    std::map<SurfaceAttribute, std::size_t> CountByAttribute() const;

private:
    struct Node {
        RwV3d bmin{};
        RwV3d bmax{};
        int left = -1;
        int right = -1;
        uint32_t start = 0;
        uint32_t count = 0;
    };

    int BuildRecursive(uint32_t start, uint32_t count);
    void QuerySegment(int nodeIdx, const RwV3d& start, const RwV3d& dir, float segLen, uint32_t flags, CollisionHit& best) const;
    void QuerySphere(int nodeIdx, const RwV3d& center, float radius, const RwV3d* vel, uint32_t flags, CollisionHit& best, CollisionHit* bestWall) const;
    void QuerySegmentAll(int nodeIdx, const RwV3d& start, const RwV3d& dir, float segLen, uint32_t flags, std::vector<CollisionHit>& hits) const;
    void QuerySphereAll(int nodeIdx, const RwV3d& center, float radius, uint32_t flags, std::vector<CollisionHit>& hits) const;
    void QueryBoxAll(int nodeIdx, const RwV3d& bmin, const RwV3d& bmax, std::vector<CollisionHit>& hits) const;

    std::vector<BvhTriangle> m_triangles;
    std::vector<Node> m_nodes;
};

} // namespace opennexus
