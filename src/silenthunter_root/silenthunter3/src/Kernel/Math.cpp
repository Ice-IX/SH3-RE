// Math.cpp - Kernel.dll's math TU (real name unknown; chosen name): Transform3D, the matrix /
// vector / quaternion helpers, Random*, fastsin/fastcos and sBiCubicEvaluator, 0x1000a250-0x1000c5af.
// (1.4b inlines Random32 into sRuntimeInstance's copy constructor.)  Status: re/archive/docs/kernel.md.

#include <math.h>
#include "KernelImpl.h"
#include "ArgLog.h"
// Exchanges two floats through integer registers (no x87 load/store).
static inline void Swap(float &a, float &b)
{
    int t = *(int *)&a;
    *(int *)&a = *(int *)&b;
    *(int *)&b = t;
}

// r = m * v (r may be v).  Not exported; Object.cpp's sCamera::Pick calls it, Transform3D::Inverse
// inlines it.
// FUNCTION: KERNEL 0x1000a250
void VectorRotate(float (&r)[3], float (&m)[3][3], float (&v)[3])
{
    float x = v[0] * m[0][0] + v[2] * m[0][2] + v[1] * m[0][1];
    float y = m[1][1] * v[1] + v[2] * m[1][2] + m[1][0] * v[0];
    r[2] = m[2][2] * v[2] + v[0] * m[2][0] + m[2][1] * v[1];
    r[0] = x;
    r[1] = y;
}

// FUNCTION: KERNEL 0x1000a2a0
void Transform3D::Init(bool rotation, bool translation)
{
    if (rotation) {
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                m[i][j] = i == j ? 1.0f : 0.0f;
    }
    if (translation)
        t[0] = t[1] = t[2] = 0.0f;
}

// rotation matrix entries (cos, sin, -sin, cos) per axis

// FUNCTION: KERNEL 0x1000a320
void Transform3D::Rotate(unsigned int axis, float angle, int mode)
{ SH3_ARGLOG(SH3ArgRec("Kernel!Transform3D::Rotate").T(this, 0, 48).U(0, axis).F(1, angle).U(2, mode));
    static int rotIdx[3][4] = { { 4, 5, 7, 8 }, { 0, 6, 2, 8 }, { 0, 1, 3, 4 } };
    if (axis <= 2) {
        Transform3D r;
        r.Init(true, false);
        float *f = &r.m[0][0];
        f[rotIdx[axis][3]] = (float)cos(angle);
        f[rotIdx[axis][0]] = f[rotIdx[axis][3]];
        f[rotIdx[axis][1]] = (float)sin(angle);
        f[rotIdx[axis][2]] = -f[rotIdx[axis][1]];
        if (mode)
            MatrixProduct(m, r.m, m);
        else
            MatrixProduct(m, m, r.m);
    }
}

#define PI 3.1415926f

// rotation order per AxisMode (modes 3-5 negate the angles)
static int axisOrder[6][3] = { { 0, 1, 2 }, { 1, 2, 0 }, { 2, 0, 1 }, { 0, 2, 1 }, { 1, 0, 2 }, { 2, 1, 0 } };

// x in double (SSE2 float policy): the original compares its x87 value with +-1 and passes it, stored as a float, to
// asin.  Near +-1 asin is steep: an argument that float evaluation rounds up to 1 gives PI / 2 where the original
// took asin(1 - 2^-24), 3.4e-4 rad less (ToRadAngles' recorded inputs, T2: Kernel K7's replay).  xf is volatile
// because VC7.1 (x87, no /Op) drops the cast to float otherwise and passes asin the unrounded value.
static inline float SafeAsin(double x)
{
    if (x >= 1.0)
        return PI / 2;
    if (x <= -1.0)
        return -PI / 2;
    volatile float xf = (float)x;
    return (float)asin(xf);
}

// FUNCTION: KERNEL 0x1000a3f0
void Transform3D::ToRadAngles(float (&angles)[3], AxisMode mode)
{ SH3_ARGLOG(SH3ArgRec("Kernel!Transform3D::ToRadAngles").T(this, 0, 48).U(1, mode));
    int *ax = axisOrder[mode];
    float &s = m[ax[2]][ax[0]];
    if (fabs(s) > 0.99999) {
        angles[ax[0]] = 0.0f;
        angles[ax[1]] = m[ax[2]][ax[0]] * (PI / 2);
        angles[ax[2]] = SafeAsin((double)m[ax[1]][ax[2]] * m[ax[2]][ax[0]]);
        if (m[ax[1]][ax[1]] < 0.0f)
            angles[ax[2]] = PI - angles[ax[2]];
    } else {
        // c in double: 1 - s * s cancels (the original's x87 s * s is exact); inv is a float in the original too
        double c = 1.0 - (double)s * s;
        c = c < 0.0 ? 0.0 : sqrt(c);
        float inv = (float)(-1.0 / c);
        angles[ax[0]] = SafeAsin((double)inv * m[ax[2]][ax[1]]);
        if (m[ax[2]][ax[2]] < 0.0f)
            angles[ax[0]] = PI - angles[ax[0]];
        angles[ax[1]] = SafeAsin(m[ax[2]][ax[0]]);
        angles[ax[2]] = SafeAsin((double)inv * m[ax[1]][ax[0]]);
        if (m[ax[0]][ax[0]] < 0.0f)
            angles[ax[2]] = PI - angles[ax[2]];
    }
    if (mode > 2) {
        angles[0] = -angles[0];
        angles[1] = -angles[1];
        angles[2] = -angles[2];
    }
}

// FUNCTION: KERNEL 0x1000a670
void Transform3D::SetRotation(float a, float b, float c, AxisMode mode)
{ SH3_ARGLOG(SH3ArgRec("Kernel!Transform3D::SetRotation").F(0, a).F(1, b).F(2, c).U(3, mode));
    float ang[3] = { a, b, c };
    int *ax = axisOrder[mode];
    if (mode > 2) {
        ang[0] = -a;
        ang[1] = -b;
        ang[2] = -c;
    }
    float s0 = ang[ax[0]] != 0.0f ? (float)sin(ang[ax[0]]) : 0.0f;
    float c0 = ang[ax[0]] != 0.0f ? (float)cos(ang[ax[0]]) : 1.0f;
    float s1 = ang[ax[1]] != 0.0f ? (float)sin(ang[ax[1]]) : 0.0f;
    float c1 = ang[ax[1]] != 0.0f ? (float)cos(ang[ax[1]]) : 1.0f;
    float s2 = ang[ax[2]] != 0.0f ? (float)sin(ang[ax[2]]) : 0.0f;
    float c2 = ang[ax[2]] != 0.0f ? (float)cos(ang[ax[2]]) : 1.0f;
    m[ax[0]][ax[0]] = c2 * c1;
    m[ax[0]][ax[1]] = s2 * c0 + c2 * (s0 * s1);
    m[ax[0]][ax[2]] = s2 * s0 - c2 * (c0 * s1);
    m[ax[1]][ax[0]] = -(s2 * c1);
    m[ax[1]][ax[1]] = c0 * c2 - s2 * s1 * s0;
    m[ax[1]][ax[2]] = s2 * s1 * c0 + s0 * c2;
    m[ax[2]][ax[0]] = s1;
    m[ax[2]][ax[1]] = -(s0 * c1);
    m[ax[2]][ax[2]] = c0 * c1;
}

// FUNCTION: KERNEL 0x1000a850
void Transform3D::Inverse(Transform3D &out)
{ SH3_ARGLOG(SH3ArgRec("Kernel!Transform3D::Inverse").T(this, 0, 48));
    if (&out != this)
        memcpy(out.m, m, sizeof(m));
    MatrixTranspose(out.m);
    out.t[0] = t[0] * -1.0f;
    out.t[1] = t[1] * -1.0f;
    out.t[2] = t[2] * -1.0f;
    VectorRotate(out.t, out.m, out.t);
}

// FUNCTION: KERNEL 0x1000a900
void MatrixTranspose(float (&m)[3][3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!MatrixTranspose").P(0, m, sizeof(m)));
    Swap(m[0][1], m[1][0]);
    Swap(m[0][2], m[2][0]);
    Swap(m[1][2], m[2][1]);
}

// FUNCTION: KERNEL 0x1000a930
void MatrixProduct(float (&r)[3][3], float (&a)[3][3], float (&b)[3][3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!MatrixProduct").P(1, a, sizeof(a)).P(2, b, sizeof(b)));
    float tmp[3][3];
    float (*p)[3] = (&r == &a || &r == &b) ? tmp : r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            p[i][j] = b[i][0] * a[0][j] + b[i][1] * a[1][j] + b[i][2] * a[2][j];
    if (p == tmp)
        memcpy(r, tmp, sizeof(tmp));
}

// FUNCTION: KERNEL 0x1000a9d0
void MatrixProductWithTranspose(float (&r)[3][3], float (&a)[3][3], float (&b)[3][3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!MatrixProductWithTranspose").P(1, a, sizeof(a)).P(2, b, sizeof(b)));
    float tmp[3][3];
    float (*p)[3] = (&r == &a || &r == &b) ? tmp : r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            p[i][j] = b[0][i] * a[0][j] + b[1][i] * a[1][j] + b[2][i] * a[2][j];
    if (p == tmp)
        memcpy(r, tmp, sizeof(tmp));
}

// GetMatrix: second row per mode; [k + 2] gives the row preceding k

// FUNCTION: KERNEL 0x1000aa70
void GetMatrix(float (&m)[3][3], float (&a)[3], float (&b)[3], GetMatrixMode mode)
{
    static int matAxis[6] = { 2, 1, 2, 0, 1, 0 };
    int i = mode >> 1;
    int j = matAxis[mode];
    int swap = (0x19 >> mode) & 1;
    Normalize(m[i], a);
    VectorialProduct(m[j], *(swap ? &b : &m[i]), *(swap ? &m[i] : &b));
    Normalize(m[j], m[j]);
    int k = 5 - j - i;
    VectorialProduct(m[k - 2], m[matAxis[k]], m[matAxis[matAxis[k] + 2]]);
    MatrixTranspose(m);
}

// FUNCTION: KERNEL 0x1000ab30
void VectorInverseRotate(float (&r)[3], float (&m)[3][3], float (&v)[3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!VectorInverseRotate").P(1, m, sizeof(m)).P(2, v, sizeof(v)));
    float x = m[2][0] * v[2] + m[1][0] * v[1] + m[0][0] * v[0];
    float y = m[2][1] * v[2] + m[0][1] * v[0] + m[1][1] * v[1];
    r[2] = m[2][2] * v[2] + m[0][2] * v[0] + m[1][2] * v[1];
    r[0] = x;
    r[1] = y;
}

// FUNCTION: KERNEL 0x1000ab90
void VectorInverseTransform(float (&r)[3], Transform3D &tr, float (&v)[3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!VectorInverseTransform").P(1, &tr, 48).P(2, v, sizeof(v)));
    float x = v[0] - tr.t[0];
    float y = v[1] - tr.t[1];
    float z = v[2] - tr.t[2];
    r[0] = z * tr.m[2][0] + y * tr.m[1][0] + x * tr.m[0][0];
    r[1] = z * tr.m[2][1] + y * tr.m[1][1] + x * tr.m[0][1];
    r[2] = z * tr.m[2][2] + y * tr.m[1][2] + x * tr.m[0][2];
}

// FUNCTION: KERNEL 0x1000abf0
void VectorialProduct(float (&r)[3], float (&a)[3], float (&b)[3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!VectorialProduct").P(1, a, sizeof(a)).P(2, b, sizeof(b)));
    float tmp[3];
    float *p = (&r == &a || &r == &b) ? tmp : r;
    p[0] = b[1] * a[2] - b[2] * a[1];
    p[1] = b[2] * a[0] - a[2] * b[0];
    p[2] = a[1] * b[0] - b[1] * a[0];
    if (p != r) {
        r[0] = p[0];
        r[1] = p[1];
        r[2] = p[2];
    }
}

// FUNCTION: KERNEL 0x1000ac60
float Normalize(float (&r)[3], float (&v)[3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!Normalize").P(1, v, sizeof(v)));
    float len = (float)sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    float inv = len != 0.0f ? 1.0f / len : 1e38f;
    r[0] = inv * v[0];
    r[1] = inv * v[1];
    r[2] = inv * v[2];
    return len;
}

#include "FastMath.h"   // FastInvSqrt

// FUNCTION: KERNEL 0x1000acc0
void FastNormalize(float (&r)[3], float (&v)[3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!FastNormalize").P(1, v, sizeof(v)));
    float len2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    if (len2 > 1e-37f) {
        float inv = FastInvSqrt(len2);
        r[0] = inv * v[0];
        r[1] = inv * v[1];
        r[2] = inv * v[2];
    }
}


// FUNCTION: KERNEL 0x1000ad30
void GetNormalVector(float (&r)[3], float (&v)[3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!GetNormalVector").P(1, v, sizeof(v)));
    static int nextAxis[] = { 1, 2, 0, 1 };
    int i = 0;
    if (fabs(v[1]) < fabs(v[0]))
        i = 1;
    if (fabs(v[2]) < fabs(v[i]))
        i = 2;
    r[i] = v[nextAxis[i]];
    r[nextAxis[i]] = v[nextAxis[i + 1]];
    r[nextAxis[i + 1]] = -r[i];
    r[i] = 0.0f;
}

// FUNCTION: KERNEL 0x1000adb0
void ColorToVector(unsigned int color, float (&v)[3], bool normalize)
{
    float r = (float)(color >> 24);
    v[0] = r;
    float g = (float)((color >> 16) & 0xff);
    v[1] = g;
    float b = (float)((color >> 8) & 0xff);
    v[2] = b;
    if (normalize) {
        v[0] = r * (1.0f / 255.0f);
        v[1] = g * (1.0f / 255.0f);
        v[2] = b * (1.0f / 255.0f);
    }
}

// FUNCTION: KERNEL 0x1000ae50
void ColorToQuat(unsigned int color, Quat &q, bool normalize)
{
    ColorToVector(color, *(float (*)[3])&q, normalize);
    float a = (float)(color & 0xff);
    q.w = a;
    if (normalize)
        q.w = a * (1.0f / 255.0f);
}

// Engine colours are 32-bit RGBA, red in the top byte and alpha in the low byte (0xRRGGBBAA);
// ColorToVector/ColorToQuat unpack them to 0..1 floats (or 0..255 without normalize), QuatToColor
// packs them back with clamping.  Transform3D is a 3x3 rotation m (columns = the local axes in
// the parent frame) plus a translation t; Init(true, true) makes the identity.

#define COLORBYTE(x, sh) (STAB_SEL(!((x) >= 0.0f), (x) < 0.0f) ? 0 : (x) > 1.0f ? 0xffu << (sh) : FastFtoi((x) * 255.0f) << (sh))     // GE-27: NaN gives 0 (was stray bits)

// FUNCTION: KERNEL 0x1000aea0
unsigned int QuatToColor(Quat &q)
{
    return COLORBYTE(q.x, 24) | COLORBYTE(q.y, 16) | COLORBYTE(q.z, 8) | COLORBYTE(q.w, 0);
}

// projection plane per dominant normal axis: axes (pair[pair[i]], pair[pair[i] + 1])
static int axisPair[4] = { 2, 0, 1, 2 };

static inline float Cross2D(float (&a)[3], float (&b)[3], float (&p)[3], int u, int *ax)
{
    return (a[ax[1]] - p[ax[1]]) * (b[u] - p[u]) - (b[ax[1]] - p[ax[1]]) * (a[u] - p[u]);
}

static inline int Sign(float f)
{
    return f < 0.0f ? -1 : 1;
}

// FUNCTION: KERNEL 0x1000afe0
int PointInsideTriangleQuad(float (&a)[3], float (&b)[3], float (&c)[3], float (&p)[3], float (&n)[3], float (*d)[3])
{
    int i = fabs(n[1]) > fabs(n[0]);
    int *ax = fabs(n[2]) > fabs(n[i]) ? &axisPair[1] : &axisPair[axisPair[i]];
    int u = ax[0];
    int sign = Sign(n[3 - u - ax[1]]);
    float f = Cross2D(a, b, p, u, ax);
    if (f != 0.0f && Sign(f) != sign)
        return 0;
    f = Cross2D(b, c, p, u, ax);
    if (f != 0.0f && Sign(f) != sign)
        return 1;
    float (*last)[3] = &a;
    if (d) {
        f = Cross2D(*d, a, p, u, ax);
        last = d;
        if (f != 0.0f && Sign(f) != sign)
            return 3;
    }
    f = Cross2D(c, *last, p, u, ax);
    if (f != 0.0f && Sign(f) != sign)
        return 2;
    return -1;
}

// FUNCTION: KERNEL 0x1000b200
int PointInsideExtendedTriangleQuad(float (&a)[3], float (&b)[3], float (&c)[3], float (&p)[3], float (&n)[3], float dist, float (*d)[3])
{
    float *v[5];
    v[0] = a;
    v[1] = b;
    v[2] = c;
    v[3] = d ? *d : a;
    v[4] = a;
    int count = (d != 0) + 3;
    int i = fabs(n[1]) > fabs(n[0]);
    int *ax = fabs(n[2]) > fabs(n[i]) ? &axisPair[1] : &axisPair[axisPair[i]];
    int u = ax[0];
    int w = ax[1];
    int sign = -1;
    if (!(n[3 - w - u] < 0.0f))
        sign = 1;
    dist *= sign;
    for (i = 0; i < count; i++) {
        float *e0 = v[i];
        float *e1 = v[i + 1];
        float du = e0[u] - e1[u];
        float dv = e0[w] - e1[w];
        float f = (e0[ax[0]] - e1[ax[0]]) * p[ax[1]] - (e0[ax[1]] - e1[ax[1]]) * p[ax[0]] + e0[ax[1]] * e1[ax[0]] - e0[ax[0]] * e1[ax[1]];
        f = (float)(fabs(f) * f + (du * du + dv * dv) * fabs(dist) * dist);
        if (f != 0.0f && (f < 0.0f ? -1 : 1) != sign)
            return i;
    }
    return -1;
}

// FUNCTION: KERNEL 0x1000b3a0
bool PointInsideEqPolygon(float (*eq)[3], int n, float *p, float d)
{
    if (!n)
        return false;
    while (--n >= 0)
        if (eq[n][0] * p[0] + eq[n][1] * p[1] + d + eq[n][2] < 0.0f)
            return false;
    return true;
}

// FUNCTION: KERNEL 0x1000b3f0
bool PointInsideEqPolyhedron(Quat *pl, int n, float (&p)[3], float d)
{
    if (!n)
        return false;
    while (--n >= 0)
        if (pl[n].x * p[0] + pl[n].z * p[2] + p[1] * pl[n].y + pl[n].w >= d)
            return false;
    return true;
}

// FUNCTION: KERNEL 0x1000b450
float PointProjectionOnLine(float (&a)[3], float (&b)[3], float (&p)[3], bool unit)
{ SH3_ARGLOG(SH3ArgRec("Kernel!PointProjectionOnLine").P(0, a, sizeof(a)).P(1, b, sizeof(b)).P(2, p, sizeof(p)).U(3, unit));
    float d[3];
    d[0] = p[0] - a[0];
    d[1] = p[1] - a[1];
    d[2] = p[2] - a[2];
    if (unit)
        return d[0] * b[0] + d[1] * b[1] + d[2] * b[2];
    float e[3];
    e[0] = b[0] - a[0];
    e[1] = b[1] - a[1];
    e[2] = b[2] - a[2];
    return STAB_SEL((e[0] * e[0] + e[1] * e[1] + e[2] * e[2]) != 0.0f ? (d[0] * e[0] + d[1] * e[1] + d[2] * e[2]) / (e[0] * e[0] + e[1] * e[1] + e[2] * e[2]) : 0.0f, (d[0] * e[0] + d[1] * e[1] + d[2] * e[2]) / (e[0] * e[0] + e[1] * e[1] + e[2] * e[2]));     // GE-28: a == b
}

// FUNCTION: KERNEL 0x1000b4e0
void GetReflexionTransform(Quat &pl, Transform3D &tr)
{
    float *n = &pl.x;
    float d = pl.w * -2.0f;
    for (int i = 0; i < 3; i++) {
        float k = -n[i] - n[i];
        tr.m[i][0] = k * n[0];
        tr.m[i][1] = k * n[1];
        tr.m[i][2] = k * n[2];
        tr.m[i][i] += 1.0f;
        tr.t[i] = d * n[i];
    }
}

static inline float DotProduct(float (&a)[3], float (&b)[3])
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// FUNCTION: KERNEL 0x1000b580
void Reflect(float (&r)[3], float (&v)[3], float (&n)[3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!Reflect").P(1, v, sizeof(v)).P(2, n, sizeof(n)));
    float d = 2 * DotProduct(v, n);
    float t[3];
    t[0] = d * n[0];
    t[1] = d * n[1];
    t[2] = d * n[2];
    r[0] = v[0] - t[0];
    r[1] = v[1] - t[1];
    r[2] = v[2] - t[2];
}

// FUNCTION: KERNEL 0x1000b5e0
void GetLineFrom2Points(float (&l)[3], float (&a)[3], float (&b)[3])
{
    l[2] = a[0] * b[1] - a[1] * b[0];
    float x = a[1] - b[1];
    l[1] = b[0] - a[0];
    l[0] = x;
}

// FUNCTION: KERNEL 0x1000b610
void ComputeFaceNormal(Quat &pl, float (&a)[3], float (&b)[3], float (&c)[3], bool normalize)
{ SH3_ARGLOG(SH3ArgRec("Kernel!ComputeFaceNormal").P(1, a, sizeof(a)).P(2, b, sizeof(b)).P(3, c, sizeof(c)).U(4, normalize));
    float u[3], w[3];
    u[0] = a[0] - b[0];
    u[1] = a[1] - b[1];
    u[2] = a[2] - b[2];
    w[0] = a[0] - c[0];
    w[1] = a[1] - c[1];
    w[2] = a[2] - c[2];
    float (&n)[3] = *(float (*)[3])&pl;
    VectorialProduct(n, u, w);
    if (normalize)
        Normalize(n, n);
    pl.w = -(n[0] * a[0] + n[1] * a[1] + n[2] * a[2]);
}

// FUNCTION: KERNEL 0x1000b6b0
void QuatToMatrix(Quat &q, float (&m)[3][3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!QuatToMatrix").P(0, &q, 16));
    float x2 = q.x + q.x;
    float xx = x2 * q.x;
    float xy = x2 * q.y;
    float xz = x2 * q.z;
    float xw = x2 * q.w;
    float y2 = q.y + q.y;
    float yy = y2 * q.y;
    float yz = y2 * q.z;
    float yw = y2 * q.w;
    float z2 = q.z + q.z;
    float zz = z2 * q.z;
    float zw = z2 * q.w;
    m[0][0] = 1.0f - yy - zz;
    m[0][1] = zw + xy;
    m[0][2] = xz - yw;
    m[1][0] = xy - zw;
    m[1][1] = 1.0f - xx - zz;
    m[1][2] = yz + xw;
    m[2][0] = yw + xz;
    m[2][1] = yz - xw;
    m[2][2] = 1.0f - xx - yy;
}

static inline float SafeAcos(float x)
{
    if (x >= 1.0f)
        return 0.0f;
    if (x <= -1.0f)
        return PI;
    return (float)acos(x);
}

// FUNCTION: KERNEL 0x1000b770
void QuatToVersorAngle(Quat &va, Quat &q)
{ SH3_ARGLOG(SH3ArgRec("Kernel!QuatToVersorAngle").P(1, &q, 16));
    float s = 1.0f - q.w * q.w;
    s = s < 0.0f ? 0.0f : (float)sqrt(s);
    s = fabs(s) < 1e-5 ? 1.0f : 1.0f / s;
    va.x = s * q.x;
    va.y = s * q.y;
    va.z = s * q.z;
    va.w = 2 * SafeAcos(q.w);
}

// FUNCTION: KERNEL 0x1000b830
void VersorAngleToQuat(Quat &q, Quat &va)
{
    float s = fastsin(va.w * 0.5f);
    q.x = s * va.x;
    q.y = s * va.y;
    q.z = s * va.z;
    q.w = fastcos(va.w * 0.5f);
}

// FUNCTION: KERNEL 0x1000b8d0
void QuatProduct(Quat &r, Quat &a, Quat &b)
{ SH3_ARGLOG(SH3ArgRec("Kernel!QuatProduct").P(1, &a, 16).P(2, &b, 16));
    Quat tmp;
    Quat *p = (&r == &a || &r == &b) ? &tmp : &r;
    p->x = b.x * a.w + b.z * a.y + b.w * a.x - a.z * b.y;
    p->y = a.z * b.x + a.y * b.w + (a.w * b.y - b.z * a.x);
    p->z = a.z * b.w + (a.x * b.y + b.z * a.w - a.y * b.x);
    r.w = b.w * a.w - a.x * b.x - a.y * b.y - a.z * b.z;
    if (p != &r) {
        r.x = p->x;
        r.y = p->y;
        r.z = p->z;
    }
}

// (no nextQ table: MatrixToQuat picks i/j/k with immediates)

// FUNCTION: KERNEL 0x1000b990
void MatrixToQuat(float (&m)[3][3], Quat &q)
{ SH3_ARGLOG(SH3ArgRec("Kernel!MatrixToQuat").P(0, m, sizeof(m)));
    float tr = m[1][1] + m[0][0] + m[2][2];
    if (tr > 0.0) {
        float s = (float)sqrt(tr + 1.0f) * 0.5f;
        q.w = s;
        s = 0.25f / s;
        q.x = (m[1][2] - m[2][1]) * s;
        q.y = (m[2][0] - m[0][2]) * s;
        q.z = (m[0][1] - m[1][0]) * s;
        return;
    }
    float *v = &q.x;
    int j = 1, k = 2;
    int i = 0;
    if (m[1][1] > m[0][0]) {
        i = 1;
        j = 2;
        k = 0;
    }
    if (m[2][2] > m[i][i]) {
        i = 2;
        j = 0;
        k = 1;
    }
    float s = (float)sqrt(STAB_SEL(m[i][i] - m[j][j] - m[k][k] + 1.0f > 0.0f ? m[i][i] - m[j][j] - m[k][k] + 1.0f : 0.0f, m[i][i] - m[j][j] - m[k][k] + 1.0f));     // GE-28: no sqrt of a negative (mirrored / sheared matrices)
    v[i] = s * 0.5f;
    if (s != 0.0f)
        s = 0.5f / s;
    q.w = (m[j][k] - m[k][j]) * s;
    v[j] = (m[i][j] + m[j][i]) * s;
    v[k] = (m[i][k] + m[k][i]) * s;
}

// FUNCTION: KERNEL 0x1000bac0
void GetBezierCoefs(Quat &c, float p0, float p1, float t0, float t1)
{ SH3_ARGLOG(SH3ArgRec("Kernel!GetBezierCoefs").F(1, p0).F(2, p1).F(3, t0).F(4, t1));
    t1 = 2 * p0 - p1 - p1 + t0 + t1;
    c.z = t1;
    c.y = p1 - p0 - t0 - t1;
    c.x = t0;
    c.w = p0;
}

// FUNCTION: KERNEL 0x1000bb00
float GetDefBezierTangents(float *v, int n, int stride, int i, float *in)
{
    float *p = v + stride * i;
    if (i > 0)
        *in = (p[stride] - p[-stride]) * 0.5f;
    else
        *in = 2 * p[stride] - p[0] * 1.5f - p[2 * stride] * 0.5f;
    if (i + 2 < n)
        return (p[2 * stride] - p[0]) * 0.5f;
    return p[-stride] * 0.5f + p[stride] * 1.5f - 2 * p[0];
}
#ifdef _M_IX86  // X3 (stage 3c): 1.4b's __asm on x86; x64 (no inline asm) has the same two functions in C at the end of the file
// FUNCTION: KERNEL 0x1000bb90
void copyoverlap(void *dst, void *src, int n)
{
    __asm {
        mov esi, src
        mov edi, dst
        mov ecx, n
        rep movsb
    }
}
// FUNCTION: KERNEL 0x1000bbb0
void shiftright(uintptr_t *p, int n)
{
    __asm {
        mov ecx, n
        or ecx, ecx
        je done
        mov esi, p
    next:
        mov eax, [esi + ecx * 4 - 4]
        mov [esi + ecx * 4], eax
        dec ecx
        jne next
    done:
    }
}
#endif

extern unsigned int seed;     // defined in OTLENG_dx.CPP (.bss 0x10077514, inside that object's zero block)
#ifdef STAB_ENABLED     // [Debug] RandomLog (stage 3a WP8, RandLog.cpp): a hook in RandomSeed and Random32
extern "C" int KrnRandLogOn; extern "C" void __cdecl KrnRandLogDraw(unsigned int, void *); extern "C" void __cdecl KrnRandLogSeed(unsigned int, void *);
extern "C" void *_ReturnAddress(void);
#define KRN_RANDLOG(stmt)   stmt
#else                   // 1.4b's code (build_kernel.py --no-stability)
#define KRN_RANDLOG(stmt)
#endif

// FUNCTION: KERNEL 0x1000bbd0
void RandomSeed(unsigned int s)
{
    seed = s; KRN_RANDLOG(if (KrnRandLogOn) KrnRandLogSeed(s, _ReturnAddress()));
}

// FUNCTION: KERNEL 0x1000bbe0
unsigned int Random32()
{
    seed = seed * 0x7ff8a3ed + 0x2aa01d31; KRN_RANDLOG(if (KrnRandLogOn) KrnRandLogDraw(seed, _ReturnAddress()));
    return seed;
}

// FUNCTION: KERNEL 0x1000bc00
unsigned int dwrev(unsigned int x)
{
    unsigned char *b = (unsigned char *)&x;
    unsigned char t = b[0];
    b[0] = b[3];
    b[3] = t;
    t = b[1];
    b[1] = b[2];
    b[2] = t;
    return x;
}

// FUNCTION: KERNEL 0x1000bc30
unsigned short wrev(unsigned short x)
{
    unsigned char *b = (unsigned char *)&x;
    unsigned char t = b[0];
    b[0] = b[1];
    b[1] = t;
    return x;
}

// sine table over one period (512 steps) plus a wrap-around entry for the interpolation
static float sintab[513] = { 0 };     // 0x1006bdb0

// FUNCTION: KERNEL 0x1000bc50
int InitSinTable()
{
    for (int i = 0; i < 512; i++)
        sintab[i] = (float)sin(i * 2 * (PI * 2 / 1024));
    sintab[512] = sintab[0];
    return 0;
}

static int sintabInit = InitSinTable();

// sine of f / (512 / 2pi) by linear interpolation in sintab (0 <= f < 2^23)
static inline float SinLookup(float f)
{
    float t = f + 8388607.5f;
    unsigned int n = *(unsigned int *)&t & 0x7fffff;
    f -= n;
    n &= 0x1ff;
    float s0 = sintab[n];
    float s1 = sintab[n + 1];
    return s0 + (s1 - s0) * f;
}

// FUNCTION: KERNEL 0x1000bc90
float fastsin(float a)
{
    int sign = *(int *)&a & 0x80000000;
    a = SinLookup((float)(fabs(a) * (512 / (PI * 2)) + 512.0f));
    if (sign)
        a = -a;
    return a;
}

// FUNCTION: KERNEL 0x1000bd00
float fastcos(float a)
{
    return SinLookup((float)(fabs(a) * (512 / (PI * 2)) + 640.0f));
}

// sBiCubicEvaluator's data (Kernel.h declares the members only; no client instantiates it):
// the cubic height polynomial over the triangle in barycentric-like coordinates (s, t)
struct sBiCubicData
{
    float c[9];     // +0x00
    float t[3];     // +0x24  t = x * t[0] + z * t[1] + t[2]
    float s[3];     // +0x30  s = x * s[0] + z * s[1] + s[2]
};

static inline float InvY(float (&n)[3])
{
    return *(int *)&n[1] != 0x3f800000 ? 1.0f / n[1] : 1.0f;
}

// line through a and b in the xz plane: l[0] * x + l[1] * z + l[2]
static inline void Line2D(float (&l)[3], float (&a)[3], float (&b)[3])
{
    float c = a[0] * b[2] - b[0] * a[2];
    float y = b[0] - a[0];
    float x = a[2] - b[2];
    l[0] = x;
    l[1] = y;
    l[2] = c;
}

// FUNCTION: KERNEL 0x1000bd60
void sBiCubicEvaluator::SetTriangle(float (&p0)[3], float (&p1)[3], float (&p2)[3], float (&n0)[3], float (&n1)[3], float (&n2)[3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!sBiCubicEvaluator::SetTriangle").P(0, p0, 12).P(1, p1, 12).P(2, p2, 12).P(3, n0, 12).P(4, n1, 12).P(5, n2, 12));
    sBiCubicData *d = (sBiCubicData *)this;
    float y0 = p0[1];
    float y1 = p1[1];
    float y2 = p2[1];
    Line2D(d->t, p2, p0);
    Line2D(d->s, p0, p1);
    float inv = InvY(n0);
    float a0 = (n0[2] * d->s[0] - d->s[1] * n0[0]) * inv;
    float b0 = (n0[0] * d->t[1] - d->t[0] * n0[2]) * inv;
    inv = InvY(n1);
    float a1 = (n1[2] * d->s[0] - d->s[1] * n1[0]) * inv;
    float b1 = (n1[0] * d->t[1] - d->t[0] * n1[2]) * inv;
    inv = InvY(n2);
    float a2 = (n2[2] * d->s[0] - d->s[1] * n2[0]) * inv;
    float b2 = (n2[0] * d->t[1] - d->t[0] * n2[2]) * inv;
    float det = 1.0f / (p2[2] * p1[0] + d->s[2] + d->t[2] - p2[0] * p1[2]);
    d->t[0] *= det;
    d->t[1] *= det;
    d->t[2] *= det;
    d->s[0] *= det;
    d->s[1] *= det;
    d->s[2] *= det;
    d->c[0] = (y0 - y1) * 2 + a1 + a0;
    d->c[1] = b1 - b0;
    d->c[2] = y1 - y0 - a0 - d->c[0];
    d->c[3] = a2 - a0;
    d->c[4] = (y0 - y2) * 2 + b2 + b0;
    d->c[5] = y2 - y0 - b0 - d->c[4];
    d->c[6] = a0;
    d->c[7] = b0;
    d->c[8] = y0;
}

// FUNCTION: KERNEL 0x1000bf20
void sBiCubicEvaluator::EvalY(float x, float z, float *y, float (*n)[3])
{ SH3_ARGLOG(SH3ArgRec("Kernel!sBiCubicEvaluator::EvalY").T(this, 0, 60).F(0, x).F(1, z).P(2, y, 0).P(3, n, 0));
    sBiCubicData *d = (sBiCubicData *)this;
    float s = x * d->s[0] + z * d->s[1] + d->s[2];   // 1.4b keeps s and t
    float t = x * d->t[0] + z * d->t[1] + d->t[2];   // as float32 (rounded)
    // 3b (SSE2): the original computes every intermediate on the x87 stack at 64-bit precision (DoFrame sets PC 64);
    // double keeps them unrounded as there (float arithmetic would round each step)
    double ds = s, dt = t;
    if (n) {
        double f = (dt * d->c[0] * 1.5f + ds * d->c[1] + d->c[2]) * dt;
        (*n)[0] = (float)(ds * (d->c[3] * ds) + 2 * f + d->c[6]);
        f = (dt * d->c[3] + ds * d->c[4] * 1.5f + d->c[5]) * ds;
        double n2 = dt * (d->c[1] * dt) + 2 * f + d->c[7];
        (*n)[2] = (float)n2;
        double nx = -(d->t[0] * (double)(*n)[0]) - n2 * d->s[0];
        (*n)[2] = (float)(-(d->t[1] * (double)(*n)[0]) - n2 * d->s[1]);   // n[2] read as the unrounded x87 value (fst)
        (*n)[1] = 1.0f;
        (*n)[0] = (float)nx;
    }
    if (y)
        *y = (float)((dt * d->c[0] + ds * d->c[1] + d->c[2]) * (dt * dt) + (dt * d->c[3] + ds * d->c[4] + d->c[5]) * (ds * ds)
             + (dt * d->c[6] + ds * d->c[7] + d->c[8]));
}

// ComputeMeshNormals: the other two corners of a face, after corner k

// FUNCTION: KERNEL 0x1000c050
void sBiCubicEvaluator::ComputeMeshNormals(float (*v)[3], float (*n)[3], unsigned short (*f)[3], int nf, float tol)
{
    static int nextCorner[4] = { 1, 2, 0, 1 };
    int nv = 0;
    int i;
    for (i = 0; i < nf; i++) {
        if (f[i][0] > nv)
            nv = f[i][0];
        if (f[i][1] > nv)
            nv = f[i][1];
        if (f[i][2] > nv)
            nv = f[i][2];
    }
    nv++;
    unsigned short (*adj)[16] = new(__FILE__, __LINE__) unsigned short[nv][16];
    unsigned char *cnt = new(__FILE__, __LINE__) unsigned char[nv];
    memset(adj, 0xff, nv * sizeof(*adj));
    memset(cnt, 0, nv);
    for (i = 0; i < nf; i++) {
        for (int k = 0; k < 3; k++) {
            int j = f[i][k];
            if (!cnt[j]) {
                n[j][0] = 0.0f;
                n[j][1] = 1.0f;
                n[j][2] = 0.0f;
            }
            if (cnt[j] < 16) {
                adj[j][cnt[j]] = (unsigned short)i;
                cnt[j]++;
            }
        }
    }
    delete[] cnt;
    float tol2 = tol * tol;
    float maxd;
    do {
        maxd = 0.0f;
        for (i = 0; i < nv; i++) {
            // 1.4b's roundings (TEST_DECISIONS.md item 19, 2026-12-16): `volatile float` marks the values 1.4b
            // keeps as float32 stack slots (rounded at each store; the face loop 0x1000c2f2-0x1000c492) - under x87
            // (the VC7.1 build) VC7.1 would keep them in registers; `double` marks the values 1.4b keeps in x87
            // registers at 53 bits (fpcw 0x027f: sx and num, faddp st(2) at 0x1000c47e; bz, bx, db and the partial
            // sums) - under SSE2 (VS2022) a float would be rounded.  So both builds compute what 1.4b computes.
            double sx = 0.0f;
            double num = 0.0f;
            volatile float sz = 0.0f;
            int c;
            for (c = 0; c < 16; c++) {
                unsigned short face = adj[i][c];
                if (face == 0xffff)
                    break;
                unsigned short *fc = f[face];
                int k = 0;
                if (fc[0] != i) {
                    k = 1;
                    if (fc[1] != i)
                        k = 2;
                }
                int a = fc[nextCorner[k]];
                int b = fc[nextCorner[k + 1]];
                typedef double D;   // (0.0714285746f: 1.4b's float 1 / 14, 0x3d924925; VC7.1 folds (D)(1.0f / 14.0f)
                                    // to the double 1 / 14)
                D bz = (D)v[b][2] - v[i][2];
                D bx = (D)v[i][0] - v[b][0];
                D db = (D)v[i][2] * v[b][0] - (D)v[i][0] * v[b][2];
                volatile float az = (float)((D)v[i][2] - v[a][2]);
                volatile float ax = (float)((D)v[a][0] - v[i][0]);
                volatile float da = (float)((D)v[i][0] * v[a][2] - (D)v[i][2] * v[a][0]);
                volatile float ga = (float)((((D)az * n[b][2] - (D)ax * n[b][0]) + ((D)v[a][1] - v[i][1]) * 24.0f
                                     - ((D)az * n[a][2] - (D)ax * n[a][0]) * 11.0f) * (D)0.0714285746f);
                volatile float gb = (float)(((bx * n[a][0] - bz * n[a][2]) + ((D)v[b][1] - v[i][1]) * 24.0f
                                     - (bx * n[b][0] - bz * n[b][2]) * 11.0f) * (D)0.0714285746f);
                volatile float inv = (float)(-1.0f / ((D)v[b][2] * v[a][0] + da + db - (D)v[a][2] * v[b][0]));
                volatile float tz = (float)((bx * ga + (D)gb * ax) * inv);
                sx += ((D)gb * az + bz * ga) * inv;
                num += 1.0f;
                sz += tz;
            }
            if (c) {
                volatile float *ni = n[i];   // 1.4b reloads the stored (rounded) n[i] for d
                float ox = ni[0];
                float oy = ni[1];
                float oz = ni[2];
                volatile float r = (float)(1.0f / num);
                ni[1] = 1.0f;
                ni[0] = (float)(r * sx);
                ni[2] = sz * r;
                double ex = (double)ox - ni[0];
                double ey = (double)oy - ni[1];
                double ez = (double)oz - ni[2];
                double d = ez * ez + ex * ex; d += ey * ey;
                if (!(maxd > d))   // NaN-faithful: the original stores on NaN (test ah,41h / je)
                    maxd = (float)d;
            }
        }
    } while (maxd > tol2);
    delete[] adj;
}

// EngFree (its "Memory OK" literal is at 0x10056190, in Math's .rdata block).  It shares one body
// with the scalar operator delete (EngFree inlined) at 0x10001000 (ICF).
#include <stdlib.h>
#include <malloc.h>
// FUNCTION: KERNEL 0x10001000
void EngFree(void *p)
{
    if (p) {
        allocsize -= _msize(p);
        free(p);
    }
    if (!allocsize && WriteMessage) {
        WriteMessage("Memory OK");
        allocsize--;
    }
}

#ifndef _M_IX86
// X3 (stage 3c): copyoverlap and shiftright for x64, where cl has no inline asm (x86 keeps 1.4b's __asm above).
// copyoverlap: 1.4b's rep movsb is a forward byte copy (not memmove: for dst inside the source it repeats the
// pattern), n taken as an unsigned 32-bit count; __movsb is the same instruction.
// shiftright: p[i] = p[i - 1] for i = n down to 1, n an unsigned 32-bit count (0: nothing); its elements are
// pointer-sized (its one caller shifts sCamera's block pointers: 4 bytes on x86 as in 1.4b, 8 on x64).
// Checked 2026-12-18 (a test program, x86 and x64): both equal the asm on overlapping buffers, offsets -20..20, n 0..64.
#include <intrin.h>
void copyoverlap(void *dst, void *src, int n)
{
    __movsb((unsigned char *)dst, (const unsigned char *)src, (size_t)(unsigned int)n);
}

void shiftright(uintptr_t *p, int n)
{
    for (unsigned int i = (unsigned int)n; i != 0; i--)
        p[i] = p[i - 1];
}
#endif
