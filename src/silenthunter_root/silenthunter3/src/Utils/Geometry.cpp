// Geometry.cpp - collision/geometry helpers in namespace utl (Utils.dll 0x10003e40-0x100055b0):
// 3x3 solver, point/segment/triangle distances, box/box (separating axes), sphere/box and
// sphere/mesh tests, bounding sphere/box of an object hierarchy.
#include <math.h>
#include <string.h>
#include "../Kernel/Kernel.h"
#include "UtilsMisc.h"
#include "utlObject.h"
#include "../Stability/Stability.h"

STAB_SWITCH(FixDegenerateCollisionFaces, 0)
STAB_SWITCH(FixOrbitCameraCentre, 1)
STAB_SWITCH(FixCollisionBoxRotation, 1)
// Transform3D::GetColumn is a header inline of Kernel.dll (0x100010d0) that cl declines to
// inline here: the original calls [__imp_] at both sites of IntersectBBwithBB and does not cache
// the import (codegen-recipes.md item 1).  Kernel.h's client view declares it out of line.
__declspec(noinline) inline void Transform3D::GetColumn(float (&v)[3], int col)
{
    v[0] = m[0][col];
    v[1] = m[1][col];
    v[2] = m[2][col];
}

void TransformPoint(float *out, Transform3D *tr, float *v);    // ObjectUtils.cpp

inline void TransformPointInl(float *out, Transform3D *tr, float *v)
{
    float x = tr->m[0][0] * v[0] + tr->m[0][1] * v[1] + tr->m[0][2] * v[2] + tr->t[0];
    float y = tr->m[1][0] * v[0] + tr->m[1][1] * v[1] + tr->m[1][2] * v[2] + tr->t[1];
    float z = tr->m[2][0] * v[0] + tr->m[2][1] * v[1] + tr->m[2][2] * v[2] + tr->t[2];
    out[2] = z;
    out[0] = x;
    out[1] = y;
}

inline float Dot(float *a, float *b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// IntersectBBwithBB's dot products with the original's x87 summation order, (a[i]b[i] + a[j]b[j]) + a[k]b[k]
// (cl sorts the terms of one `+` chain by temp numbers, so the order is written as statements).
inline float DotOrd(float *a, float *b, int i, int j, int k)
{
    float s = a[i] * b[i];
    s += a[j] * b[j];
    s += a[k] * b[k];
    return s;
}

// FUNCTION: UTILS 0x10003e40
void VectorNegate(float *out, float *v)
{
    out[0] = -v[0];
    out[1] = -v[1];
    out[2] = -v[2];
}

// FUNCTION: UTILS 0x10003e60
void GrowBox(float (*bb)[3], float *p)
{
    if (p[0] < bb[0][0])
        bb[0][0] = p[0];
    else if (p[0] > bb[1][0])
        bb[1][0] = p[0];
    if (p[1] < bb[0][1])
        bb[0][1] = p[1];
    else if (p[1] > bb[1][1])
        bb[1][1] = p[1];
    if (p[2] < bb[0][2])
        bb[0][2] = p[2];
    else if (p[2] > bb[1][2])
        bb[1][2] = p[2];
}

// True when the three vertices of `face` lie all beyond +r or all beyond -r on one axis
// (`coord` holds that coordinate of every vertex, relative to the sphere centre).
// FUNCTION: UTILS 0x10003ee0
bool FaceOutside(sGeometry *geom, float *coord, int face, float r)
{
    int *f = geom->faceIndices[face];
    if (coord[f[0]] > r && coord[f[1]] > r && coord[f[2]] > r)
        return true;
    r = -r;
    if (coord[f[0]] < r && coord[f[1]] < r && coord[f[2]] < r)
        return true;
    return false;
}

// Finder used by ComputeBoundingBox: grows the box (in the root's space) by the
// geometry boxes of all visible sub-objects.
struct CBBoxFinder : public sVirtual
{
    sObject *m_pRoot;       // +0x04
    float    m_bb[2][3];    // +0x08

    // defined in front of ComputeBoundingBox, its only user: the vftable then follows
    // CBSphereFinder's and the floating constants in .rdata, as in the original
    CBBoxFinder(sObject *root);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
};

// FUNCTION: UTILS 0x10003f70
int CBBoxFinder::Message(int msg, unsigned int p1, unsigned int p2)
{
    sObject *obj = (sObject *)p1;
    if (obj && obj->geometry && obj->visible && obj->geometry->numFaces)
    {
        // GE-18 (B, FixCollisionBoxRotation): all eight corners of the sub-object's box; the original transforms
        // only the min and max corners, which bound the box only for rotations by multiples of 90 degrees.
        if (STAB_FIX(FixCollisionBoxRotation))
        {
            const float *gb[2] = { obj->geometry->bboxMin, obj->geometry->bboxMax };     // A2-CPK-12: no walk from bboxMin into bboxMax
            for (int k = 0; k < 8; k++)
            {
                float v[3], corner[3];
                corner[0] = gb[k & 1][0];
                corner[1] = gb[(k >> 1) & 1][1];
                corner[2] = gb[(k >> 2) & 1][2];
                TransformPoint(v, &obj->world, corner);
                VectorInverseTransform(v, m_pRoot->world, v);
                GrowBox(m_bb, v);
            }
            return 0;
        }
        for (int i = 0; i < 2; i++)
        {
            float v[3];
            TransformPoint(v, &obj->world, ((float (*)[3])obj->geometry->bboxMin)[i]);
            VectorInverseTransform(v, m_pRoot->world, v);
            GrowBox(m_bb, v);
        }
    }
    return 0;
}

// FUNCTION: UTILS 0x10003ff0
void VectorMAdd(float *out, float *a, float *dir, float t)
{
    out[0] = t * dir[0] + a[0];
    out[1] = t * dir[1] + a[1];
    out[2] = t * dir[2] + a[2];
}

// IntersectSphereMesh's scratch: vertex coordinates relative to the sphere centre.
static float s_z[1024];
static float s_y[1024];
static float s_x[1024];

namespace utl {

// FUNCTION: UTILS 0x10004030
bool Solve3x3System(float (&m)[3][3], float (&b)[3], float (&x)[3])
{
    float det = m[0][2] * m[1][0] * m[2][1] + m[2][2] * m[0][0] * m[1][1] + m[2][0] * m[0][1] * m[1][2]
              - m[2][0] * m[0][2] * m[1][1] - m[2][2] * m[0][1] * m[1][0] - m[0][0] * m[2][1] * m[1][2];
    if (fabs(det) < 1e-30)
        return false;
    det = 1.0f / det;
    x[0] = ((m[2][2] * m[1][1] - m[2][1] * m[1][2]) * b[0]
          + (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * b[2]
          + (m[0][2] * m[2][1] - m[2][2] * m[0][1]) * b[1]) * det;
    x[1] = ((m[0][2] * m[1][0] - m[0][0] * m[1][2]) * b[2]
          + (m[2][2] * m[0][0] - m[2][0] * m[0][2]) * b[1]
          + (m[2][0] * m[1][2] - m[2][2] * m[1][0]) * b[0]) * det;
    x[2] = ((m[2][0] * m[0][1] - m[0][0] * m[2][1]) * b[1]
          + (m[1][0] * m[2][1] - m[2][0] * m[1][1]) * b[0]
          + (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * b[2]) * det;
    return true;
}

// Distance from p to the segment [a,b]; `out` gets the closest point, `dir` (optional) the
// normalized direction from it to p.  Without `dir` the result is the SQUARED distance.
// FUNCTION: UTILS 0x10004150
float GetDistance(float (&a)[3], float (&b)[3], float (&p)[3], float (&out)[3], float (*dir)[3])
{
    float d[3], t, len2;
    t = 0.0f;
    d[0] = b[0] - a[0];
    d[1] = b[1] - a[1];
    d[2] = b[2] - a[2];
    len2 = (d[0] * d[0] + d[1] * d[1]) + d[2] * d[2];
    if (len2 > 0.0001f)
    {
        t = ((d[0] * p[0] + d[1] * p[1] + d[2] * p[2]) - (d[0] * a[0] + d[1] * a[1] + d[2] * a[2])) / len2;
        if (t < 0.0f)
            t = 0.0f;
        else if (t > 1.0f)
            t = 1.0f;
    }
    out[0] = d[0] * t + a[0];
    out[1] = d[1] * t + a[1];
    out[2] = d[2] * t + a[2];
    float v[3];
    v[0] = p[0] - out[0];
    v[1] = p[1] - out[1];
    v[2] = p[2] - out[2];
    if (dir)
        return Normalize(*dir, v);
    return (v[0] * v[0] + v[1] * v[1]) + v[2] * v[2];
}

// Distance from p to the triangle (a,b,c) with face plane `plane` (computed when null);
// `out` gets the closest point, `n` the direction from it to p.
// FUNCTION: UTILS 0x10004290
float GetDistance(float (&a)[3], float (&b)[3], float (&c)[3], float (&p)[3], float (&out)[3], float (&n)[3], Quat *plane)
{
    Quat pl;
    if (plane)
        pl = *plane;
    else
        ComputeFaceNormal(pl, a, b, c, true);
    float ac[3], ab[3], bc[3];
    ac[0] = c[0] - a[0];
    ac[1] = c[1] - a[1];
    ac[2] = c[2] - a[2];
    ab[0] = b[0] - a[0];
    ab[1] = b[1] - a[1];
    ab[2] = b[2] - a[2];
    bc[0] = c[0] - b[0];
    bc[1] = c[1] - b[1];
    bc[2] = c[2] - b[2];
    float nac[3], nab[3], nbc[3];
    Normalize(nac, ac);
    Normalize(nab, ab);
    Normalize(nbc, bc);
    float dist = pl.x * p[0]; dist += pl.y * p[1]; dist += pl.z * p[2]; dist += pl.w;   // the original's summation order (functional build)
    int region = 0;
    float t, q[3], u[3], w[3];

    t = -(nbc[0] * ab[0] + nbc[1] * ab[1] + nbc[2] * ab[2]);
    q[0] = nbc[0] * t;
    q[1] = nbc[1] * t;
    q[2] = nbc[2] * t;
    q[0] += b[0];
    q[1] += b[1];
    q[2] += b[2];
    u[0] = a[0] - q[0];
    u[1] = a[1] - q[1];
    u[2] = a[2] - q[2];
    w[0] = p[0] - q[0];
    w[1] = p[1] - q[1];
    w[2] = p[2] - q[2];
    if (u[0] * w[0] + u[1] * w[1] + u[2] * w[2] < 0.0f)
        region |= 1;

    t = (nac[0] * ab[0] + nac[1] * ab[1] + nac[2] * ab[2]);
    q[0] = nac[0] * t;
    q[1] = nac[1] * t;
    q[2] = nac[2] * t;
    q[0] += a[0];
    q[1] += a[1];
    q[2] += a[2];
    u[0] = b[0] - q[0];
    u[1] = b[1] - q[1];
    u[2] = b[2] - q[2];
    w[0] = p[0] - q[0];
    w[1] = p[1] - q[1];
    w[2] = p[2] - q[2];
    if (u[0] * w[0] + u[1] * w[1] + u[2] * w[2] < 0.0f)
        region |= 2;

    t = (nab[0] * ac[0] + nab[1] * ac[1] + nab[2] * ac[2]);
    q[0] = nab[0] * t;
    q[1] = nab[1] * t;
    q[2] = nab[2] * t;
    q[0] += a[0];
    q[1] += a[1];
    q[2] += a[2];
    u[0] = c[0] - q[0];
    u[1] = c[1] - q[1];
    u[2] = c[2] - q[2];
    w[0] = p[0] - q[0];
    w[1] = p[1] - q[1];
    w[2] = p[2] - q[2];
    if (u[0] * w[0] + u[1] * w[1] + u[2] * w[2] < 0.0f)
        region |= 4;

    float r;
    switch (region)
    {
    case 0:
        VectorMAdd(out, p, &pl.x, -dist);
        n[0] = pl.x;
        n[1] = pl.y;
        n[2] = pl.z;
        *(unsigned int *)&dist &= 0x7fffffff;
        return dist;
    case 1:
        r = GetDistance(b, c, p, out, &n);
        if (dist < 0.0f)
            VectorNegate(n, n);
        return r;
    case 2:
        r = GetDistance(a, c, p, out, &n);
        if (dist < 0.0f)
            VectorNegate(n, n);
        return r;
    case 3:
        n[0] = p[0] - c[0];
        n[1] = p[1] - c[1];
        n[2] = p[2] - c[2];
        out[0] = c[0];
        out[1] = c[1];
        out[2] = c[2];
        r = Normalize(n, n);
        if (dist < 0.0f)
            VectorNegate(n, n);
        return r;
    case 4:
        r = GetDistance(a, b, p, out, &n);
        if (dist < 0.0f)
            VectorNegate(n, n);
        return r;
    case 5:
        n[0] = p[0] - b[0];
        n[1] = p[1] - b[1];
        n[2] = p[2] - b[2];
        out[0] = b[0];
        out[1] = b[1];
        out[2] = b[2];
        r = Normalize(n, n);
        if (dist < 0.0f)
            VectorNegate(n, n);
        return r;
    case 6:
        n[0] = p[0] - a[0];
        n[1] = p[1] - a[1];
        n[2] = p[2] - a[2];
        out[0] = a[0];
        out[1] = a[1];
        out[2] = a[2];
        r = Normalize(n, n);
        if (dist < 0.0f)
            VectorNegate(n, n);
        return r;
    }
    return 0.0f;
}

// Oriented box test by separating axes (Eberly); each box is an AABB in its transform's space.
// FUNCTION: UTILS 0x10004850
bool IntersectBBwithBB(Transform3D &trA, float (&bbA)[2][3], Transform3D &trB, float (&bbB)[2][3])
{
    const float fCutoff = 0.999999f;
    bool bExistsParallelPair = false;
    int i;
    float akA[3][3], akB[3][3];
    for (i = 0; i < 3; i++)
    {
        trA.GetColumn(akA[i], i);
        trB.GetColumn(akB[i], i);
    }
    float afEA[3], afEB[3];
    afEA[0] = bbA[1][0] - bbA[0][0];
    afEA[1] = bbA[1][1] - bbA[0][1];
    afEA[2] = bbA[1][2] - bbA[0][2];
    afEA[0] *= 0.5f;
    afEA[1] *= 0.5f;
    afEA[2] *= 0.5f;
    afEB[0] = bbB[1][0] - bbB[0][0];
    afEB[1] = bbB[1][1] - bbB[0][1];
    afEB[2] = bbB[1][2] - bbB[0][2];
    afEB[0] *= 0.5f;
    afEB[1] *= 0.5f;
    afEB[2] *= 0.5f;
    float c[3];
    c[0] = afEB[0] + bbB[0][0];
    c[1] = afEB[1] + bbB[0][1];
    c[2] = afEB[2] + bbB[0][2];
    float cB[3];
    TransformPointInl(cB, &trB, c);
    float kD[3];
    kD[0] = cB[0] - c[0];
    kD[1] = cB[1] - c[1];
    kD[2] = cB[2] - c[2];

    float aafC[3][3];
    float aafAbsC[3][3];
    float afAD[3];
    float fR0, fR1, fR;
    float fR01;

    // axis A0
    for (i = 0; i < 3; i++)
    {
        aafC[0][i] = DotOrd(akA[0], akB[i], i ? 2 : 0, 1, i ? 0 : 2);
        aafAbsC[0][i] = (float)fabs(aafC[0][i]);
        if (aafAbsC[0][i] > fCutoff)
            bExistsParallelPair = true;
    }
    afAD[0] = DotOrd(akA[0], kD, 0, 2, 1);
    fR = (float)fabs(afAD[0]);
    fR1 = afEB[0] * aafAbsC[0][0] + afEB[1] * aafAbsC[0][1] + afEB[2] * aafAbsC[0][2];
    fR01 = afEA[0] + fR1;
    if (fR > fR01)
        return false;

    // axis A1
    for (i = 0; i < 3; i++)
    {
        aafC[1][i] = DotOrd(akA[1], akB[i], i ? 0 : 1, 2, i ? 1 : 0);
        aafAbsC[1][i] = (float)fabs(aafC[1][i]);
        if (aafAbsC[1][i] > fCutoff)
            bExistsParallelPair = true;
    }
    afAD[1] = DotOrd(akA[1], kD, 1, 2, 0);
    fR = (float)fabs(afAD[1]);
    fR1 = afEB[0] * aafAbsC[1][0] + afEB[1] * aafAbsC[1][1] + afEB[2] * aafAbsC[1][2];
    fR01 = afEA[1] + fR1;
    if (fR > fR01)
        return false;

    // axis A2
    for (i = 0; i < 3; i++)
    {
        aafC[2][i] = DotOrd(akA[2], akB[i], i ? 0 : 1, 2, i ? 1 : 0);
        aafAbsC[2][i] = (float)fabs(aafC[2][i]);
        if (aafAbsC[2][i] > fCutoff)
            bExistsParallelPair = true;
    }
    afAD[2] = DotOrd(akA[2], kD, 1, 2, 0);
    fR = (float)fabs(afAD[2]);
    fR1 = afEB[0] * aafAbsC[2][0] + afEB[1] * aafAbsC[2][1] + afEB[2] * aafAbsC[2][2];
    fR01 = afEA[2] + fR1;
    if (fR > fR01)
        return false;

    // axis B0
    fR = (float)fabs(DotOrd(akB[0], kD, 0, 2, 1));
    fR0 = afEA[0] * aafAbsC[0][0] + afEA[1] * aafAbsC[1][0] + afEA[2] * aafAbsC[2][0];
    fR01 = fR0 + afEB[0];
    if (fR > fR01)
        return false;

    // axis B1
    fR = (float)fabs(DotOrd(akB[1], kD, 2, 1, 0));
    fR0 = afEA[0] * aafAbsC[0][1] + afEA[1] * aafAbsC[1][1] + afEA[2] * aafAbsC[2][1];
    fR01 = fR0 + afEB[1];
    if (fR > fR01)
        return false;

    // axis B2
    fR = (float)fabs(DotOrd(akB[2], kD, 2, 1, 0));
    fR0 = afEA[0] * aafAbsC[0][2] + afEA[1] * aafAbsC[1][2] + afEA[2] * aafAbsC[2][2];
    fR01 = fR0 + afEB[2];
    if (fR > fR01)
        return false;

    if (bExistsParallelPair)
        return true;

    // axis A0xB0
    fR = (float)fabs(afAD[2] * aafC[1][0] - afAD[1] * aafC[2][0]);
    fR0 = afEA[1] * aafAbsC[2][0] + afEA[2] * aafAbsC[1][0];
    fR1 = afEB[1] * aafAbsC[0][2] + afEB[2] * aafAbsC[0][1];
    fR01 = fR0 + fR1;
    if (fR > fR01)
        return false;

    // axis A0xB1
    fR = (float)fabs(afAD[2] * aafC[1][1] - afAD[1] * aafC[2][1]);
    fR0 = afEA[1] * aafAbsC[2][1] + afEA[2] * aafAbsC[1][1];
    fR1 = afEB[0] * aafAbsC[0][2] + afEB[2] * aafAbsC[0][0];
    fR01 = fR0 + fR1;
    if (fR > fR01)
        return false;

    // axis A0xB2
    fR = (float)fabs(afAD[2] * aafC[1][2] - afAD[1] * aafC[2][2]);
    fR0 = afEA[1] * aafAbsC[2][2] + afEA[2] * aafAbsC[1][2];
    fR1 = afEB[0] * aafAbsC[0][1] + afEB[1] * aafAbsC[0][0];
    fR01 = fR0 + fR1;
    if (fR > fR01)
        return false;

    // axis A1xB0
    fR = (float)fabs(afAD[0] * aafC[2][0] - afAD[2] * aafC[0][0]);
    fR0 = afEA[0] * aafAbsC[2][0] + afEA[2] * aafAbsC[0][0];
    fR1 = afEB[1] * aafAbsC[1][2] + afEB[2] * aafAbsC[1][1];
    fR01 = fR0 + fR1;
    if (fR > fR01)
        return false;

    // axis A1xB1
    fR = (float)fabs(afAD[0] * aafC[2][1] - afAD[2] * aafC[0][1]);
    fR0 = afEA[0] * aafAbsC[2][1] + afEA[2] * aafAbsC[0][1];
    fR1 = afEB[0] * aafAbsC[1][2] + afEB[2] * aafAbsC[1][0];
    fR01 = fR0 + fR1;
    if (fR > fR01)
        return false;

    // axis A1xB2
    fR = (float)fabs(afAD[0] * aafC[2][2] - afAD[2] * aafC[0][2]);
    fR0 = afEA[0] * aafAbsC[2][2] + afEA[2] * aafAbsC[0][2];
    fR1 = afEB[0] * aafAbsC[1][1] + afEB[1] * aafAbsC[1][0];
    fR01 = fR0 + fR1;
    if (fR > fR01)
        return false;

    // axis A2xB0
    fR = (float)fabs(afAD[1] * aafC[0][0] - afAD[0] * aafC[1][0]);
    fR0 = afEA[0] * aafAbsC[1][0] + afEA[1] * aafAbsC[0][0];
    fR1 = afEB[1] * aafAbsC[2][2] + afEB[2] * aafAbsC[2][1];
    fR01 = fR0 + fR1;
    if (fR > fR01)
        return false;

    // axis A2xB1
    fR = (float)fabs(afAD[1] * aafC[0][1] - afAD[0] * aafC[1][1]);
    fR0 = afEA[0] * aafAbsC[1][1] + afEA[1] * aafAbsC[0][1];
    fR1 = afEB[0] * aafAbsC[2][2] + afEB[2] * aafAbsC[2][0];
    fR01 = fR0 + fR1;
    if (fR > fR01)
        return false;

    // axis A2xB2
    fR = (float)fabs(afAD[1] * aafC[0][2] - afAD[0] * aafC[1][2]);
    fR0 = afEA[0] * aafAbsC[1][2] + afEA[1] * aafAbsC[0][2];
    fR1 = afEB[0] * aafAbsC[2][1] + afEB[1] * aafAbsC[2][0];
    fR01 = fR0 + fR1;
    if (fR > fR01)
        return false;

    return true;
}

// Clamps the sphere centre into the box (`out` = closest box point).
// FUNCTION: UTILS 0x100050d0
bool IntersectSphereWithBB(float (&c)[3], float r, float (&bb)[2][3], float (&out)[3])
{
    float v;
    if (c[0] >= bb[0][0]) { if (c[0] <= bb[1][0]) v = c[0]; else v = bb[1][0]; } else v = bb[0][0]; out[0] = v;
    if (c[1] >= bb[0][1]) { if (c[1] <= bb[1][1]) v = c[1]; else v = bb[1][1]; } else v = bb[0][1]; out[1] = v;
    if (c[2] >= bb[0][2]) { if (c[2] <= bb[1][2]) v = c[2]; else v = bb[1][2]; } else v = bb[0][2]; out[2] = v;
    float dx = out[0] - c[0];
    float dy = out[1] - c[1];
    float dz = out[2] - c[2];
    return dx * dx + dy * dy + dz * dz < r * r;
}

// Sphere s (centre xyz, radius w, in the geometry's space) against a mesh of at most 1024
// vertices: faces whose three vertices all lie beyond the radius on one axis are skipped,
// the others are measured with the triangle GetDistance.  `dist` is in/out: only faces
// closer than its incoming value count; the closest one sets pt, n and dist.
// FUNCTION: UTILS 0x100051a0
bool IntersectSphereMesh(sGeometry *geom, Quat &s, float (&pt)[3], float (&n)[3], float &dist)
{
    STAB_RETV(!geom->faceIndices || !geom->vertices, false) if (geom->numVertices > 1024)     // KRN-12: a geometry stripped to its draw list (faces/vertices freed)
    {
        Trace("COLLIDER: too many triangles (found: %d, max allowed: %d", geom->numVertices, 1024);
        return false;
    }
    bool hit = false;
    int i;
    for (i = 0; i < geom->numVertices; i++)
    {
        s_x[i] = geom->vertices[i][0] - s.x;
        s_y[i] = geom->vertices[i][1] - s.y;
        s_z[i] = geom->vertices[i][2] - s.z;
    }
    for (i = 0; i < geom->numFaces; i++)
    {
        if (FaceOutside(geom, s_x, i, s.w) || FaceOutside(geom, s_y, i, s.w) || FaceOutside(geom, s_z, i, s.w))
            continue;
        float p[3], nn[3];
        int *f = geom->faceIndices[i];
        // GE-16 (B, FixDegenerateCollisionFaces): a zero-area face (or one with a zero plane) has no direction:
        // GetDistance would report it as the closest hit with a zero normal, and the push-back would do nothing.
        if (STAB_FIX(FixDegenerateCollisionFaces))
        {
            Quat &pl = ((Quat *)geom->faces)[i];
            float *va = geom->vertices[f[0]], *vb = geom->vertices[f[1]], *vc = geom->vertices[f[2]];
            float e1[3] = { vb[0] - va[0], vb[1] - va[1], vb[2] - va[2] };
            float e2[3] = { vc[0] - va[0], vc[1] - va[1], vc[2] - va[2] };
            float cx = e1[1] * e2[2] - e1[2] * e2[1];
            float cy = e1[2] * e2[0] - e1[0] * e2[2];
            float cz = e1[0] * e2[1] - e1[1] * e2[0];
            if (pl.x * pl.x + pl.y * pl.y + pl.z * pl.z < 1e-12f || cx * cx + cy * cy + cz * cz < 1e-20f)
                continue;
        }
        float d = GetDistance(geom->vertices[f[0]], geom->vertices[f[1]], geom->vertices[f[2]],
                              (float (&)[3])s, p, nn, &((Quat *)geom->faces)[i]);
        if (!(d >= dist))
        {
            dist = d;
            pt[0] = p[0];
            pt[1] = p[1];
            pt[2] = p[2];
            n[0] = nn[0];
            n[1] = nn[1];
            n[2] = nn[2];
            hit = true;
        }
    }
    return hit;
}

} // namespace utl

// Finder used by ComputeBoundingSphere: grows the sphere (in the root's space) by the
// geometry spheres of all visible sub-objects.
struct CBSphereFinder : public sVirtual
{
    sObject *m_pRoot;       // +0x04
    float    m_c[3];        // +0x08
    float    m_r;           // +0x14

    CBSphereFinder(sObject *root)
    {
        memset(m_c, 0, 16);     // centre and radius
        m_pRoot = root;
    }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
};

// Merges one sub-object's sphere into the running sphere (smallest sphere containing both;
// starts as radius 0 at the root's origin).  When the new sphere contains the old one, the
// geometry's sphere is copied as stored, i.e. not transformed into the root's space.
// FUNCTION: UTILS 0x10005340
int CBSphereFinder::Message(int msg, unsigned int p1, unsigned int p2)
{
    sObject *obj = (sObject *)p1;
    sGeometry *geom;
    if (!obj || (geom = obj->geometry) == 0 || !obj->visible || !geom->numFaces)
        return 0;
    float *sph = geom->center;      // centre + radius
    float v[3], dir[3];
    TransformPoint(v, &obj->world, sph);
    VectorInverseTransform(v, m_pRoot->world, v);
    float *c = m_c;
    v[0] -= c[0];
    v[1] -= c[1];
    v[2] -= c[2];
    float d = Normalize(dir, v);
    if (m_r > d + sph[3])
        return 0;
    if (d + m_r < sph[3])
    {
        // GE-17 (B, FixOrbitCameraCentre): the new sphere in the root's space (its transformed centre); the
        // original copies the geometry's sphere as stored, in the sub-object's own frame.
        if (STAB_FIX(FixOrbitCameraCentre))
        {
            c[0] += v[0];
            c[1] += v[1];
            c[2] += v[2];
            m_r = sph[3];
            return 0;
        }
        memcpy(c, sph, 16);
        return 0;
    }
    float r = (d + m_r + sph[3]) * 0.5f;
    d = r - m_r;
    m_r = r;
    VectorMAdd(c, c, dir, d);
    return 0;
}

namespace utl {

// FUNCTION: UTILS 0x10005460
void ComputeBoundingSphere(sObject *obj, float (&c)[3], float &r)
{
    if (!obj)
    {
        c[2] = 0;
        c[1] = 0;
        c[0] = 0;
        r = 0;
        return;
    }
    CBSphereFinder f(obj);
    obj->HierarchySweep(&f, 0, 1);
    c[0] = f.m_c[0];
    c[1] = f.m_c[1];
    c[2] = f.m_c[2];
    r = f.m_r;
}

} // namespace utl

inline CBBoxFinder::CBBoxFinder(sObject *root)
{
    m_pRoot = root;
    m_bb[0][2] = 0;
    m_bb[0][1] = 0;
    m_bb[0][0] = 0;
    m_bb[1][2] = 0;
    m_bb[1][1] = 0;
    m_bb[1][0] = 0;
}

namespace utl {

// Box of the visible geometry of obj's hierarchy in obj's space; it starts as the empty box
// at the origin, so it always contains obj's origin.
// FUNCTION: UTILS 0x100054f0
void ComputeBoundingBox(sObject *obj, float (&bb)[2][3])
{
    if (!obj)
    {
        bb[0][2] = 0;
        bb[0][1] = 0;
        bb[0][0] = 0;
        bb[1][2] = 0;
        bb[1][1] = 0;
        bb[1][0] = 0;
        return;
    }
    CBBoxFinder f(obj);
    obj->HierarchySweep(&f, 0, 1);
    bb[0][0] = f.m_bb[0][0];
    bb[0][1] = f.m_bb[0][1];
    bb[0][2] = f.m_bb[0][2];
    bb[1][0] = f.m_bb[1][0];
    bb[1][1] = f.m_bb[1][1];
    bb[1][2] = f.m_bb[1][2];
}

} // namespace utl
