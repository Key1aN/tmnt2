#if defined(_MSC_VER)
#pragma float_control(precise, on)
#pragma fp_contract(off)
#endif

#include "Compat/RwMathTypes.hpp"
#include "Math/DetMath.hpp"

#include <cstring>

namespace {

using namespace opennexus::DetMath;

RwMatrix MakeRotationAxisMatrix(const RwV3d* axis, RwReal angleDeg) {
    RwV3d n = *axis;
    RwV3dNormalize(&n, &n);
    const float rad = angleDeg * (kPi / 180.0f);
    const float c = Cos(rad);
    const float s = Sin(rad);
    const float omc = 1.0f - c;

    RwMatrix m{};
    m.right = {c + n.x * n.x * omc,       n.x * n.y * omc + n.z * s, n.x * n.z * omc - n.y * s};
    m.up    = {n.y * n.x * omc - n.z * s, c + n.y * n.y * omc,       n.y * n.z * omc + n.x * s};
    m.at    = {n.z * n.x * omc + n.y * s, n.z * n.y * omc - n.x * s, c + n.z * n.z * omc};
    m.pos   = {0.0f, 0.0f, 0.0f};
    return m;
}

RwMatrix ApplyCombine(const RwMatrix& current, const RwMatrix& op, RwOpCombineType combine) {
    RwMatrix out{};
    if (combine == rwCOMBINEREPLACE) {
        return op;
    } else if (combine == rwCOMBINEPRECONCAT) {
        RwMatrixMultiply(&out, &op, &current);
        return out;
    } else {
        RwMatrixMultiply(&out, &current, &op);
        return out;
    }
}

} // namespace

RwReal RwV2dLength(const RwV2d* in) {
    return opennexus::DetMath::Sqrt(in->x * in->x + in->y * in->y);
}

RwReal RwV3dLength(const RwV3d* in) {
    return opennexus::DetMath::Sqrt(in->x * in->x + in->y * in->y + in->z * in->z);
}

RwReal RwV3dNormalize(RwV3d* out, const RwV3d* in) {
    const float len = RwV3dLength(in);
    if (len <= 1e-6f) {
        out->x = 0.0f;
        out->y = 0.0f;
        out->z = 0.0f;
        return 0.0f;
    }
    const float inv = 1.0f / len;
    out->x = in->x * inv;
    out->y = in->y * inv;
    out->z = in->z * inv;
    return len;
}

RwMatrix* RwMatrixSetIdentity(RwMatrix* matrix) {
    std::memset(matrix, 0, sizeof(RwMatrix));
    matrix->right.x = 1.0f;
    matrix->up.y = 1.0f;
    matrix->at.z = 1.0f;
    matrix->flags = 0x00020003u; // identity + orthogonal
    return matrix;
}

RwMatrix* RwMatrixUpdate(RwMatrix* matrix) {
    matrix->flags = 0;
    return matrix;
}

RwMatrix* RwMatrixMultiply(RwMatrix* out, const RwMatrix* a, const RwMatrix* b) {
    RwMatrix r{};
    r.right.x = a->right.x * b->right.x + a->right.y * b->up.x + a->right.z * b->at.x;
    r.right.y = a->right.x * b->right.y + a->right.y * b->up.y + a->right.z * b->at.y;
    r.right.z = a->right.x * b->right.z + a->right.y * b->up.z + a->right.z * b->at.z;

    r.up.x = a->up.x * b->right.x + a->up.y * b->up.x + a->up.z * b->at.x;
    r.up.y = a->up.x * b->right.y + a->up.y * b->up.y + a->up.z * b->at.y;
    r.up.z = a->up.x * b->right.z + a->up.y * b->up.z + a->up.z * b->at.z;

    r.at.x = a->at.x * b->right.x + a->at.y * b->up.x + a->at.z * b->at.x;
    r.at.y = a->at.x * b->right.y + a->at.y * b->up.y + a->at.z * b->at.y;
    r.at.z = a->at.x * b->right.z + a->at.y * b->up.z + a->at.z * b->at.z;

    r.pos.x = a->pos.x * b->right.x + a->pos.y * b->up.x + a->pos.z * b->at.x + b->pos.x;
    r.pos.y = a->pos.x * b->right.y + a->pos.y * b->up.y + a->pos.z * b->at.y + b->pos.y;
    r.pos.z = a->pos.x * b->right.z + a->pos.y * b->up.z + a->pos.z * b->at.z + b->pos.z;

    *out = r;
    return out;
}

RwMatrix* RwMatrixRotate(RwMatrix* matrix, const RwV3d* axis, RwReal angleDeg, RwOpCombineType combine) {
    const RwMatrix op = MakeRotationAxisMatrix(axis, angleDeg);
    *matrix = ApplyCombine(*matrix, op, combine);
    return matrix;
}

RwMatrix* RwMatrixScale(RwMatrix* matrix, const RwV3d* scale, RwOpCombineType combine) {
    RwMatrix op{};
    op.right.x = scale->x;
    op.up.y = scale->y;
    op.at.z = scale->z;
    *matrix = ApplyCombine(*matrix, op, combine);
    return matrix;
}

RwMatrix* RwMatrixTranslate(RwMatrix* matrix, const RwV3d* translation, RwOpCombineType combine) {
    RwMatrix op{};
    RwMatrixSetIdentity(&op);
    op.pos = *translation;
    *matrix = ApplyCombine(*matrix, op, combine);
    return matrix;
}

RwMatrix* RwMatrixInvert(RwMatrix* out, const RwMatrix* in) {
    const float det =
        in->right.x * (in->up.y * in->at.z - in->up.z * in->at.y) -
        in->right.y * (in->up.x * in->at.z - in->up.z * in->at.x) +
        in->right.z * (in->up.x * in->at.y - in->up.y * in->at.x);

    if (opennexus::DetMath::Fabs(det) < 1e-8f) {
        return RwMatrixSetIdentity(out);
    }
    const float invDet = 1.0f / det;

    RwMatrix r{};
    r.right.x =  (in->up.y * in->at.z - in->up.z * in->at.y) * invDet;
    r.right.y = -(in->right.y * in->at.z - in->right.z * in->at.y) * invDet;
    r.right.z =  (in->right.y * in->up.z - in->right.z * in->up.y) * invDet;

    r.up.x    = -(in->up.x * in->at.z - in->up.z * in->at.x) * invDet;
    r.up.y    =  (in->right.x * in->at.z - in->right.z * in->at.x) * invDet;
    r.up.z    = -(in->right.x * in->up.z - in->right.z * in->up.x) * invDet;

    r.at.x    =  (in->up.x * in->at.y - in->up.y * in->at.x) * invDet;
    r.at.y    = -(in->right.x * in->at.y - in->right.y * in->at.x) * invDet;
    r.at.z    =  (in->right.x * in->up.y - in->right.y * in->up.x) * invDet;

    r.pos.x = -(in->pos.x * r.right.x + in->pos.y * r.up.x + in->pos.z * r.at.x);
    r.pos.y = -(in->pos.x * r.right.y + in->pos.y * r.up.y + in->pos.z * r.at.y);
    r.pos.z = -(in->pos.x * r.right.z + in->pos.y * r.up.z + in->pos.z * r.at.z);

    *out = r;
    return out;
}

RwV3d* RwV3dTransformPoints(RwV3d* pointsOut, const RwV3d* pointsIn, RwInt32 numPoints, const RwMatrix* matrix) {
    for (RwInt32 i = 0; i < numPoints; ++i) {
        const RwV3d p = pointsIn[i];
        pointsOut[i].x = p.x * matrix->right.x + p.y * matrix->up.x + p.z * matrix->at.x + matrix->pos.x;
        pointsOut[i].y = p.x * matrix->right.y + p.y * matrix->up.y + p.z * matrix->at.y + matrix->pos.y;
        pointsOut[i].z = p.x * matrix->right.z + p.y * matrix->up.z + p.z * matrix->at.z + matrix->pos.z;
    }
    return pointsOut;
}

RwV3d* RwV3dTransformVectors(RwV3d* vectorsOut, const RwV3d* vectorsIn, RwInt32 numVectors, const RwMatrix* matrix) {
    for (RwInt32 i = 0; i < numVectors; ++i) {
        const RwV3d v = vectorsIn[i];
        vectorsOut[i].x = v.x * matrix->right.x + v.y * matrix->up.x + v.z * matrix->at.x;
        vectorsOut[i].y = v.x * matrix->right.y + v.y * matrix->up.y + v.z * matrix->at.y;
        vectorsOut[i].z = v.x * matrix->right.z + v.y * matrix->up.z + v.z * matrix->at.z;
    }
    return vectorsOut;
}
