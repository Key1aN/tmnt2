#pragma once

#include <vector>


/*
 * Enhanced Graphics: pure mesh processing for the water overlay (no RenderWare).
 * Welds the selected water triangles, finds the open boundary (shoreline),
 * subdivides large triangles so the shore / depth fields interpolate well, and
 * writes per-vertex shore proximity and a depth proxy.
 */
namespace WaterSurfaceMesh
{
    struct VERTEX
    {
        float m_x, m_y, m_z;
        float m_fShore;     /* 1 on the boundary, 0 at m_fShoreWidth or further */
        float m_fDeep;      /* 0 on the boundary, 1 at m_fDeepWidth or further  */
        float m_fU, m_fV;   /* v1.1.4: the stage material's own texture coordinates */
        float m_fLayer;     /* v1.1.4: 0 = no flow, n = flow source n-1           */
    };

    struct INPUT
    {
        std::vector<float> m_afTri;     /* 9 floats per triangle */
        std::vector<float> m_afUV;      /* 6 floats per triangle */
        std::vector<float> m_afLayer;   /* 1 float per triangle */
    };

    struct OUTPUT
    {
        std::vector<VERTEX>         m_aVertex;
        std::vector<unsigned short> m_aIndex;
        int                         m_nBoundaryEdge;
        int                         m_nSubdivide;   /* largest per-triangle segment count used */
        bool                        m_bCapped;      /* triangles dropped to stay under 65535 vertices */
    };

    void Begin(INPUT& rIn);
    void AddTriangle(INPUT& rIn, float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz);
    void AddTriangleUV(INPUT& rIn, const float* pPos9, const float* pUV6, float fLayer);
    int  TriangleCount(const INPUT& rIn);
    void Finish(const INPUT& rIn, OUTPUT& rOut,
                float fMaxEdge = 1.5f, float fShoreWidth = 1.2f, float fDeepWidth = 6.0f, int nMaxVertex = 60000);
};
