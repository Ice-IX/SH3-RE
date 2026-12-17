// test_kernel_calls.cpp - calls the side-effect-free exports of OUR rebuilt Kernel.dll (package K7,
// docs/dll-rebuild/K7.md).  Built against Kernel.h's client view (as sh3.exe is) and linked with our
// build's import library Kernel.lib; run next to our Kernel.dll and the toolchain's msvcr71.dll.
// No D3D device, window or file is created.
//
//  1. hand tests: expected values derived by hand or from closed formulas (math, vector / matrix /
//     quaternion, Random, fastsin/fastcos, EngAlloc/EngFree accounting, the runtime classes' list,
//     hash and association tables, finders, auto pointers, TGA decoding from memory, the bicubic
//     evaluator);
//  2. differential cases (argv[1]): run_tests.py emulated the ORIGINAL function (a copy of the
//     original DLL, re/tools/emucheck.py's emulator) on generated inputs; this program runs OUR
//     function natively on the same inputs and writes the results (argv[2]) for run_tests.py to
//     compare.  Case line: "<id> <function> <this> <n> <arg>..." with this/arg = "b<hex digits>"
//     (a buffer of 64 to 1024 bytes, usually 256; the pointer is buffer + 64), "n" (null pointer) or
//     "v<8 hex digits>" (a dword); "-" = no this.  Result line: "<id> <return dword> <this buffer>
//     <buffer>..." in hex.  The sCamera cases (run_cam_tests.py) run the projection members on a camera
//     buffer of 0x240 bytes (sCamera is 0x1DC bytes; members called directly, never virtually).
//
// Usage: test_kernel_calls.exe [CASES OUT]   exit status = number of failed hand tests (+ case errors)
#include <windows.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "Kernel.h"

static int checks, fails;

static void check(bool ok, const char *what)
{
    checks++;
    if (!ok) {
        fails++;
        printf("FAIL %s\n", what);
    }
}

static bool fnear(float a, float b, float tol) { return fabs(a - b) <= tol; }
static unsigned int fb(float f) { unsigned int u; memcpy(&u, &f, 4); return u; }
static float bf(unsigned int u) { float f; memcpy(&f, &u, 4); return f; }
static bool v3fnear(float *a, float x, float y, float z, float tol)
{
    return fnear(a[0], x, tol) && fnear(a[1], y, tol) && fnear(a[2], z, tol);
}

// Random32's generator (Math.cpp): seed = seed * 0x7ff8a3ed + 0x2aa01d31
static unsigned int lcg(unsigned int s) { return s * 0x7ff8a3edu + 0x2aa01d31u; }

// --------------------------------------------------------------------------- bytes, random
static void t_bytes()
{
    check(dwrev(0x11223344u) == 0x44332211u, "dwrev");
    check(wrev(0x1122) == 0x2211, "wrev");
    check(dwrev(dwrev(0xdeadbeefu)) == 0xdeadbeefu, "dwrev twice");

    unsigned char b[8] = { 'a', 'b', 'c', 'd', 'e', 'f', 'g', 0 };
    copyoverlap(b + 1, b, 4);           // rep movsb forwards: the first byte propagates
    check(memcmp(b, "aaaaafg", 8) == 0, "copyoverlap forward overlap");
    unsigned char c[8] = { 'a', 'b', 'c', 'd', 'e', 'f', 'g', 0 };
    copyoverlap(c, c + 2, 3);
    check(memcmp(c, "cdedefg", 8) == 0, "copyoverlap backward");
    copyoverlap(c, c + 1, 0);
    check(memcmp(c, "cdedefg", 8) == 0, "copyoverlap 0 bytes");

    unsigned int d[5] = { 1, 2, 3, 4, 5 };
    shiftright(d, 3);                   // d[1..3] = old d[0..2], d[0] kept
    check(d[0] == 1 && d[1] == 1 && d[2] == 2 && d[3] == 3 && d[4] == 5, "shiftright 3");
    shiftright(d, 0);
    check(d[0] == 1 && d[1] == 1 && d[2] == 2 && d[3] == 3 && d[4] == 5, "shiftright 0");
}

static void t_random()
{
    RandomSeed(0);
    check(Random32() == 0x2aa01d31u, "Random32 from seed 0");
    unsigned int s = 1234;
    RandomSeed(s);
    bool ok = true;
    for (int i = 0; i < 100; i++) {
        s = lcg(s);
        ok &= Random32() == s;
    }
    check(ok, "Random32 sequence (LCG 0x7ff8a3ed, 0x2aa01d31)");
}

// sintab (InitSinTable, a static initializer of the DLL) through fastsin/fastcos
static void t_fastsin()
{
    bool ok = true, sym = true, nodes = true;
    float worst = 0;
    for (int i = -2000; i <= 2000; i++) {
        float x = i * 0.005f;
        float e1 = (float)fabs(fastsin(x) - sin(x)), e2 = (float)fabs(fastcos(x) - cos(x));
        if (e1 > worst) worst = e1;
        if (e2 > worst) worst = e2;
        ok &= e1 < 3e-5f && e2 < 3e-5f;
        if (i)
            sym &= fb(fastsin(-x)) == (fb(fastsin(x)) ^ 0x80000000u) && fb(fastcos(-x)) == fb(fastcos(x));
    }
    // table nodes: f = k exactly, no interpolation (PI = 3.1415926f as in Math.cpp)
    for (int k = 0; k < 512; k++) {
        float x = k / (512 / (3.1415926f * 2));
        nodes &= fnear(fastsin(x), (float)sin(k * 2 * (3.1415926f * 2 / 1024)), 2e-6f);
    }
    check(ok, "fastsin/fastcos within 3e-5 of sin/cos on [-10, 10]");
    check(sym, "fastsin odd, fastcos even (bit exact)");
    check(nodes, "fastsin at the 512 table nodes");
    check(fastsin(0) == 0 && fastcos(0) == 1.0f, "fastsin(0) = 0, fastcos(0) = 1");
    if (worst >= 3e-5f)
        printf("  fastsin/fastcos worst error %g\n", worst);
}

// --------------------------------------------------------------------------- matrices
static void ref_product(float (&r)[3][3], float (&a)[3][3], float (&b)[3][3], bool transposeB)
{
    // the engine's convention: MatrixProduct(r, a, b): r[i][j] = sum_k b[i][k] * a[k][j]
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            r[i][j] = transposeB ? b[0][i] * a[0][j] + b[1][i] * a[1][j] + b[2][i] * a[2][j]
                                 : b[i][0] * a[0][j] + b[i][1] * a[1][j] + b[i][2] * a[2][j];
}

static bool m_eq(float (&a)[3][3], float (&b)[3][3], float tol)
{
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            if (!fnear(a[i][j], b[i][j], tol))
                return false;
    return true;
}

static void t_matrix()
{
    float a[3][3] = { { 1, 2, 3 }, { 4, 5, 6 }, { 7, 8, 10 } };
    float b[3][3] = { { -1, 0.5f, 2 }, { 3, -2, 1 }, { 0.25f, 4, -3 } };
    float r[3][3], e[3][3], c[3][3];
    MatrixProduct(r, a, b);
    ref_product(e, a, b, false);
    check(m_eq(r, e, 0), "MatrixProduct = b * a");
    memcpy(c, a, sizeof(c));
    MatrixProduct(c, c, b);
    check(m_eq(c, e, 0), "MatrixProduct in place (r == a)");
    memcpy(c, b, sizeof(c));
    MatrixProduct(c, a, c);
    check(m_eq(c, e, 0), "MatrixProduct in place (r == b)");
    MatrixProductWithTranspose(r, a, b);
    ref_product(e, a, b, true);
    check(m_eq(r, e, 0), "MatrixProductWithTranspose = b^T * a");
    memcpy(c, a, sizeof(c));
    MatrixProductWithTranspose(c, c, b);
    check(m_eq(c, e, 0), "MatrixProductWithTranspose in place");
    memcpy(c, a, sizeof(c));
    MatrixTranspose(c);
    check(c[0][1] == 4 && c[1][0] == 2 && c[2][0] == 3 && c[0][2] == 7 && c[1][2] == 8 && c[2][1] == 6 &&
          c[0][0] == 1 && c[1][1] == 5 && c[2][2] == 10, "MatrixTranspose");

    float v[3] = { 1, -2, 3 }, o[3];
    VectorInverseRotate(o, a, v);       // m^T v
    check(o[0] == 1 - 8 + 21 && o[1] == 2 - 10 + 24 && o[2] == 3 - 12 + 30, "VectorInverseRotate = m^T v");
    VectorInverseRotate(v, a, v);
    check(v[0] == 14 && v[1] == 16 && v[2] == 21, "VectorInverseRotate in place");

    Transform3D t(true);
    memcpy(t.m, a, sizeof(a));
    t.t[0] = 1; t.t[1] = 1; t.t[2] = 1;
    float p[3] = { 2, -1, 4 };
    VectorInverseTransform(o, t, p);    // m^T (p - t)
    check(o[0] == 1 - 8 + 21 && o[1] == 2 - 10 + 24 && o[2] == 3 - 12 + 30, "VectorInverseTransform");

    // Transform3D::Init / Rotate
    Transform3D u(false);
    memset(u.m, 0x55, sizeof(u.m));
    u.t[0] = u.t[1] = u.t[2] = 9;
    u.Init(true, false);
    check(u.m[0][0] == 1 && u.m[1][1] == 1 && u.m[2][2] == 1 && u.m[0][1] == 0 && u.m[2][0] == 0 &&
          u.t[0] == 9, "Transform3D::Init(true, false)");
    u.Init(false, true);
    check(u.t[0] == 0 && u.t[1] == 0 && u.t[2] == 0 && u.m[0][0] == 1, "Transform3D::Init(false, true)");
    static const int idx[3][4] = { { 4, 5, 7, 8 }, { 0, 6, 2, 8 }, { 0, 1, 3, 4 } };
    for (unsigned int axis = 0; axis < 3; axis++)
        for (int mode = 0; mode < 2; mode++) {
            Transform3D w(true);
            memcpy(w.m, b, sizeof(b));
            float rot[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
            float *f = &rot[0][0];
            f[idx[axis][0]] = f[idx[axis][3]] = (float)cos(0.3f);
            f[idx[axis][1]] = (float)sin(0.3f);
            f[idx[axis][2]] = -(float)sin(0.3f);
            if (mode)
                ref_product(e, rot, b, false);
            else
                ref_product(e, b, rot, false);
            w.Rotate(axis, 0.3f, mode);
            char what[64];
            sprintf(what, "Transform3D::Rotate axis %u mode %d", axis, mode);
            check(m_eq(w.m, e, 1e-5f), what);
        }
    Transform3D w(true);
    memcpy(w.m, b, sizeof(b));
    w.Rotate(3, 0.3f, 0);
    check(m_eq(w.m, b, 0), "Transform3D::Rotate axis 3: no change");

    // SetRotation / ToRadAngles round trip in all six axis orders
    for (int mode = 0; mode < 6; mode++) {
        Transform3D s1(true), s2(true);
        s1.SetRotation(0.3f, -0.7f, 1.1f, (AxisMode)mode);
        float ang[3];
        s1.ToRadAngles(ang, (AxisMode)mode);
        s2.SetRotation(ang[0], ang[1], ang[2], (AxisMode)mode);
        char what[64];
        sprintf(what, "SetRotation/ToRadAngles round trip, mode %d", mode);
        check(m_eq(s1.m, s2.m, 2e-6f), what);
        // a rotation matrix: rows orthonormal
        float n0 = s1.m[0][0] * s1.m[0][0] + s1.m[0][1] * s1.m[0][1] + s1.m[0][2] * s1.m[0][2];
        float d01 = s1.m[0][0] * s1.m[1][0] + s1.m[0][1] * s1.m[1][1] + s1.m[0][2] * s1.m[1][2];
        sprintf(what, "SetRotation orthonormal, mode %d", mode);
        check(fnear(n0, 1, 1e-6f) && fnear(d01, 0, 1e-6f), what);
    }
    Transform3D z(false);
    memset(z.m, 0x55, sizeof(z.m));
    z.SetRotation(0, 0, 0, (AxisMode)0);
    float id[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
    check(m_eq(z.m, id, 0), "SetRotation(0, 0, 0) = identity");

    // Inverse: m^T and -m^T t
    Transform3D s(true), inv(false);
    s.SetRotation(0.4f, 0.2f, -0.9f, (AxisMode)0);
    s.t[0] = 3; s.t[1] = -2; s.t[2] = 5;
    s.Inverse(inv);
    bool ok = true;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            ok &= fb(inv.m[i][j]) == fb(s.m[j][i]);
    check(ok, "Transform3D::Inverse rotation = transpose (bit exact)");
    float et[3];
    for (int i = 0; i < 3; i++)
        et[i] = -(inv.m[i][0] * s.t[0] + inv.m[i][1] * s.t[1] + inv.m[i][2] * s.t[2]);
    check(v3fnear(inv.t, et[0], et[1], et[2], 1e-5f), "Transform3D::Inverse translation = -m^T t");
    Transform3D self = s;
    self.Inverse(self);
    check(m_eq(self.m, inv.m, 0) && v3fnear(self.t, inv.t[0], inv.t[1], inv.t[2], 0), "Transform3D::Inverse in place");
}

// --------------------------------------------------------------------------- vectors
static void t_vector()
{
    float x[3] = { 1, 0, 0 }, y[3] = { 0, 1, 0 }, r[3];
    VectorialProduct(r, x, y);          // the engine's order: VectorialProduct(r, a, b) = b x a
    check(r[0] == 0 && r[1] == 0 && r[2] == -1, "VectorialProduct(r, x, y) = y x x = -z");
    float a[3] = { 1, 2, 3 }, b[3] = { -2, 0.5f, 4 };
    VectorialProduct(r, a, b);
    check(r[0] == 0.5f * 3 - 4 * 2 && r[1] == 4 * 1 - 3 * -2 && r[2] == 2 * -2 - 0.5f * 1, "VectorialProduct general");
    float c[3] = { 1, 2, 3 };
    VectorialProduct(c, c, b);
    check(c[0] == r[0] && c[1] == r[1] && c[2] == r[2], "VectorialProduct in place");

    float v[3] = { 3, 4, 0 };
    float len = Normalize(r, v);
    check(len == 5 && fnear(r[0], 0.6f, 1e-7f) && fnear(r[1], 0.8f, 1e-7f) && r[2] == 0, "Normalize (3,4,0)");
    float zero[3] = { 0, 0, 0 };
    len = Normalize(r, zero);
    check(len == 0 && r[0] == 0 && r[1] == 0 && r[2] == 0, "Normalize zero vector (1e38 * 0)");
    Normalize(v, v);
    check(fnear(v[0], 0.6f, 1e-7f), "Normalize in place");

    float w[3] = { 1, 2, 2 };
    float l2 = 9;
    int bits = 0x5f3485bd - ((int)fb(l2) >> 1);
    float inv = bf((unsigned int)bits);
    FastNormalize(r, w);
    check(r[0] == inv * 1 && r[1] == inv * 2 && r[2] == inv * 2, "FastNormalize = magic 0x5f3485bd inverse sqrt");
    check(fnear(r[0], 1.0f / 3, 0.02f), "FastNormalize approximately unit");
    float keep[3] = { 7, 7, 7 };
    FastNormalize(keep, zero);
    check(keep[0] == 7 && keep[1] == 7 && keep[2] == 7, "FastNormalize of zero leaves r unchanged");

    float g[3] = { 1, 2, 3 };
    GetNormalVector(r, g);
    check(r[0] == 0 && r[1] == 3 && r[2] == -2, "GetNormalVector (1,2,3) = (0,3,-2)");
    float g2[3] = { 5, 1, 9 };
    GetNormalVector(r, g2);              // smallest |component| is y: i = 1
    check(r[1] == 0 && r[2] == 5 && r[0] == -9, "GetNormalVector (5,1,9) = (-9,0,5)");
    float g3[3] = { 5, 9, -1 };
    GetNormalVector(r, g3);              // i = 2
    check(r[2] == 0 && r[0] == 9 && r[1] == -5, "GetNormalVector (5,9,-1) = (9,-5,0)");
}

// --------------------------------------------------------------------------- colours
static void t_color()
{
    float v[3];
    ColorToVector(0x80ff4020u, v, false);
    check(v[0] == 128 && v[1] == 255 && v[2] == 64, "ColorToVector raw");
    ColorToVector(0x80ff4020u, v, true);
    check(v[0] == 128 * (1.0f / 255) && v[1] == 255 * (1.0f / 255) && v[2] == 64 * (1.0f / 255), "ColorToVector normalized");
    Quat q;
    ColorToQuat(0x80ff4020u, q, false);
    check(q.x == 128 && q.y == 255 && q.z == 64 && q.w == 32, "ColorToQuat raw");
    ColorToQuat(0x80ff4020u, q, true);
    check(q.w == 32 * (1.0f / 255), "ColorToQuat normalized alpha");
    check(QuatToColor(q) == 0x80ff4020u, "QuatToColor(ColorToQuat(c)) = c");
    Quat k = { -1.0f, 2.0f, 0.25f, 1.0f };    // clamp low, clamp high, 63.75 -> 64, 255
    check(QuatToColor(k) == 0x00ff40ffu, "QuatToColor clamping and rounding");
    bool ok = true;
    for (unsigned int c = 0; c < 256; c++) {
        unsigned int col = c << 24 | (255 - c) << 16 | (c * 7 & 0xff) << 8 | (c ^ 0x5a);
        ColorToQuat(col, q, true);
        ok &= QuatToColor(q) == col;
    }
    check(ok, "QuatToColor/ColorToQuat round trip, 256 colours");
}

// --------------------------------------------------------------------------- geometry
static void t_geometry()
{
    float a[3] = { 0, 0, 0 }, b[3] = { 1, 0, 0 }, c[3] = { 0, 0, 1 }, n[3] = { 0, 1, 0 };
    float in[3] = { 0.2f, 0, 0.2f }, out[3] = { 2, 0, 2 }, d[3] = { 1, 0, 1 };
    check(PointInsideTriangleQuad(a, b, c, in, n, 0) == -1, "PointInsideTriangleQuad inside");
    check(PointInsideTriangleQuad(a, b, c, out, n, 0) != -1, "PointInsideTriangleQuad outside");
    float qin[3] = { 0.8f, 0, 0.8f };
    // quad a, b, d, c (d is the fourth corner after c)
    check(PointInsideTriangleQuad(a, b, d, qin, n, &c) == -1, "PointInsideTriangleQuad quad inside");
    check(PointInsideExtendedTriangleQuad(a, b, c, in, n, 0.0f, 0) == -1, "PointInsideExtendedTriangleQuad inside");
    float near_out[3] = { 0.55f, 0, 0.55f };     // 0.07 outside the hypotenuse
    check(PointInsideExtendedTriangleQuad(a, b, c, near_out, n, 0.0f, 0) != -1, "PointInsideExtendedTriangleQuad outside, dist 0");
    check(PointInsideExtendedTriangleQuad(a, b, c, near_out, n, 0.2f, 0) == -1, "PointInsideExtendedTriangleQuad within dist 0.2");

    float eq[2][3] = { { 1, 0, 0 }, { 0, 1, 0 } };     // x + d >= 0 and y + d >= 0
    float p[2] = { 0.5f, 0.5f }, pn[2] = { -0.5f, 0.5f };
    check(!PointInsideEqPolygon(eq, 0, p, 0), "PointInsideEqPolygon no edges = false");
    check(PointInsideEqPolygon(eq, 2, p, 0), "PointInsideEqPolygon inside");
    check(!PointInsideEqPolygon(eq, 2, pn, 0), "PointInsideEqPolygon outside");
    check(PointInsideEqPolygon(eq, 2, pn, 1), "PointInsideEqPolygon inside with offset");

    Quat cube[6] = { { 1, 0, 0, -1 }, { -1, 0, 0, -1 }, { 0, 1, 0, -1 }, { 0, -1, 0, -1 }, { 0, 0, 1, -1 }, { 0, 0, -1, -1 } };
    float pc[3] = { 0.5f, -0.5f, 0.9f }, po[3] = { 0.5f, -1.5f, 0 };
    check(!PointInsideEqPolyhedron(cube, 0, pc, 0), "PointInsideEqPolyhedron no planes = false");
    check(PointInsideEqPolyhedron(cube, 6, pc, 0), "PointInsideEqPolyhedron inside the cube");
    check(!PointInsideEqPolyhedron(cube, 6, po, 0), "PointInsideEqPolyhedron outside the cube");
    check(PointInsideEqPolyhedron(cube, 6, pc, -0.05f), "PointInsideEqPolyhedron margin 0.05 (z = 0.9 inside)");
    check(!PointInsideEqPolyhedron(cube, 6, pc, -0.2f), "PointInsideEqPolyhedron margin 0.2 (z = 0.9 outside)");

    float la[3] = { 0, 0, 0 }, lb[3] = { 2, 0, 0 }, lp[3] = { 1, 5, 0 };
    check(PointProjectionOnLine(la, lb, lp, false) == 0.5f, "PointProjectionOnLine segment parameter");
    check(PointProjectionOnLine(la, lb, lp, true) == 2.0f, "PointProjectionOnLine unit direction");

    Quat pl = { 0, 1, 0, -1 };          // plane y = 1
    Transform3D t(false);
    GetReflexionTransform(pl, t);
    check(t.m[0][0] == 1 && t.m[1][1] == -1 && t.m[2][2] == 1 && t.m[0][1] == 0 && t.m[1][0] == 0 &&
          t.t[0] == 0 && t.t[1] == 2 && t.t[2] == 0, "GetReflexionTransform (y = 1)");
    float rv[3] = { 1, -1, 0 }, rn[3] = { 0, 1, 0 }, rr[3];
    Reflect(rr, rv, rn);
    check(rr[0] == 1 && rr[1] == 1 && rr[2] == 0, "Reflect");
    float l[3], p0[3] = { 0, 0, 0 }, p1[3] = { 1, 1, 0 };
    GetLineFrom2Points(l, p0, p1);
    check(l[0] == -1 && l[1] == 1 && l[2] == 0, "GetLineFrom2Points");
    float p2[3] = { 2, 3, 0 }, p3[3] = { 4, 1, 0 };
    GetLineFrom2Points(l, p2, p3);      // l0 x + l1 y + l2 = 0 through both points
    check(l[0] * 2 + l[1] * 3 + l[2] == 0 && l[0] * 4 + l[1] * 1 + l[2] == 0, "GetLineFrom2Points through both points");

    Quat fn;
    ComputeFaceNormal(fn, a, b, c, true);
    check(fn.x == 0 && fn.y == 1 && fn.z == 0 && fn.w == 0, "ComputeFaceNormal (0,1,0)");
    float a2[3] = { 0, 2, 0 }, b2[3] = { 3, 2, 0 }, c2[3] = { 0, 2, 3 };
    ComputeFaceNormal(fn, a2, b2, c2, false);
    check(fn.x == 0 && fn.y == 9 && fn.z == 0 && fn.w == -18, "ComputeFaceNormal unnormalized, plane y = 2");
}

// --------------------------------------------------------------------------- quaternions
static void t_quat()
{
    float th = 0.8f;
    Quat q = { 0, 0, (float)sin(th / 2), (float)cos(th / 2) };
    float m[3][3];
    QuatToMatrix(q, m);
    // the engine's matrix for this quaternion (QuatToMatrix's formula): m[0][1] = +sin
    check(fnear(m[0][0], (float)cos(th), 1e-6f) && fnear(m[0][1], (float)sin(th), 1e-6f) &&
          fnear(m[1][0], -(float)sin(th), 1e-6f) && fnear(m[1][1], (float)cos(th), 1e-6f) && fnear(m[2][2], 1, 1e-6f) &&
          m[0][2] == 0 && m[2][0] == 0, "QuatToMatrix rotation about z");
    Quat back;
    MatrixToQuat(m, back);
    check(fnear(back.x, q.x, 1e-6f) && fnear(back.y, q.y, 1e-6f) && fnear(back.z, q.z, 1e-6f) && fnear(back.w, q.w, 1e-6f),
          "MatrixToQuat(QuatToMatrix(q)) = q (trace > 0)");
    // trace <= 0: rotation by pi about x, y, z
    for (int ax = 0; ax < 3; ax++) {
        Quat h = { 0, 0, 0, 0 };
        (&h.x)[ax] = 1;
        QuatToMatrix(h, m);
        MatrixToQuat(m, back);
        char what[64];
        sprintf(what, "MatrixToQuat half turn about axis %d", ax);
        check(fabs((&back.x)[ax]) == 1 && back.w == 0, what);
    }
    Quat one = { 0, 0, 0, 1 }, r;
    QuatProduct(r, q, one);
    check(r.x == q.x && r.y == q.y && r.z == q.z && r.w == q.w, "QuatProduct(q, 1) = q");
    QuatProduct(r, q, q);               // rotation by 2 theta about z
    check(fnear(r.z, (float)sin(th), 1e-6f) && fnear(r.w, (float)cos(th), 1e-6f) && r.x == 0 && r.y == 0, "QuatProduct q * q");
    Quat s = q;
    QuatProduct(s, s, q);
    check(s.x == r.x && s.y == r.y && s.z == r.z && s.w == r.w, "QuatProduct in place");
    Quat i = { 1, 0, 0, 0 }, j = { 0, 1, 0, 0 };
    QuatProduct(r, i, j);
    // QuatProduct(r, a, b) = a * b (Hamilton): i * j = k
    check(r.x == 0 && r.y == 0 && r.z == 1 && r.w == 0, "QuatProduct(i, j) = i * j = k");

    Quat va;
    QuatToVersorAngle(va, q);
    check(fnear(va.x, 0, 1e-6f) && fnear(va.y, 0, 1e-6f) && fnear(va.z, 1, 1e-5f) && fnear(va.w, th, 1e-5f), "QuatToVersorAngle");
    Quat q2;
    VersorAngleToQuat(q2, va);
    check(fnear(q2.z, q.z, 1e-4f) && fnear(q2.w, q.w, 1e-4f), "VersorAngleToQuat (fastsin/fastcos)");
    Quat ident = { 0, 0, 0, 1 };
    QuatToVersorAngle(va, ident);       // sin 0 < 1e-5: scale 1, angle 0
    check(va.x == 0 && va.y == 0 && va.z == 0 && va.w == 0, "QuatToVersorAngle identity");
}

// --------------------------------------------------------------------------- Bezier
static void t_bezier()
{
    Quat c;
    GetBezierCoefs(c, 2.0f, 5.0f, 1.0f, -1.0f);
    // f(s) = z s^3 + y s^2 + x s + w with f(0) = p0, f(1) = p1, f'(0) = t0, f'(1) = t1
    check(c.w == 2 && c.x == 1 && c.z == 2 * 2 - 5 - 5 + 1 - 1 && c.y == 5 - 2 - 1 - c.z, "GetBezierCoefs closed form");
    check(c.z + c.y + c.x + c.w == 5 && 3 * c.z + 2 * c.y + c.x == -1, "GetBezierCoefs f(1) = p1, f'(1) = t1");
    float v[8] = { 0, 1, 4, 9, 16, 0, 0, 0 }, in;
    check(GetDefBezierTangents(v, 5, 1, 2, &in) == 6 && in == 4, "GetDefBezierTangents middle");
    check(GetDefBezierTangents(v, 5, 1, 0, &in) == 2 && in == 0, "GetDefBezierTangents first");
    check(GetDefBezierTangents(v, 5, 1, 3, &in) == 8 && in == 6, "GetDefBezierTangents last but one");
    float w[12] = { 0, 9, 1, 9, 4, 9, 9, 9, 16, 9, 0, 0 };     // stride 2
    check(GetDefBezierTangents(w, 5, 2, 2, &in) == 6 && in == 4, "GetDefBezierTangents stride 2");
}

// --------------------------------------------------------------------------- bicubic evaluator
static void t_bicubic()
{
    float buf[16];
    sBiCubicEvaluator *e = (sBiCubicEvaluator *)buf;   // 0x3c bytes of coefficients (DLL view)
    float p0[3] = { 0, 2, 0 }, p1[3] = { 1, 2, 0 }, p2[3] = { 0, 2, 1 }, up[3] = { 0, 1, 0 };
    e->SetTriangle(p0, p1, p2, up, up, up);
    float y = 0, n[3] = { 9, 9, 9 };
    e->EvalY(0.25f, 0.25f, &y, &n);
    check(fnear(y, 2, 1e-6f) && fnear(n[0], 0, 1e-6f) && n[1] == 1 && fnear(n[2], 0, 1e-6f), "sBiCubicEvaluator flat patch");
    // the plane y = x + 0.5 z: its normal (-1, 1, -0.5), corners on the plane
    float q0[3] = { 0, 0, 0 }, q1[3] = { 1, 1, 0 }, q2[3] = { 0, 0.5f, 1 }, pn[3] = { -1, 1, -0.5f };
    e->SetTriangle(q0, q1, q2, pn, pn, pn);
    bool ok = true;
    for (int i = 0; i <= 4; i++)
        for (int j = 0; i + j <= 4; j++) {
            float x = i * 0.25f, z = j * 0.25f;
            e->EvalY(x, z, &y, 0);
            ok &= fnear(y, x + 0.5f * z, 1e-5f);
        }
    check(ok, "sBiCubicEvaluator reproduces a sloped plane");
    e->EvalY(0.2f, 0.3f, 0, &n);
    check(fnear(n[0], -1, 1e-5f) && n[1] == 1 && fnear(n[2], -0.5f, 1e-5f), "sBiCubicEvaluator plane normal");
    e->EvalY(0.2f, 0.3f, 0, 0);         // neither output: no effect
}

// --------------------------------------------------------------------------- memory accounting
static char *g_msg;
static int g_msgs;
static void __cdecl on_message(char *m) { g_msg = m; g_msgs++; }

static void t_alloc()
{
    int before = allocsize;
    check(EngAlloc(0, 0, 0) == 0 && allocsize == before, "EngAlloc(0) returns 0, no accounting");
    void *p = EngAlloc(100, __FILE__, __LINE__);
    check(p != 0 && allocsize == before + (int)_msize(p), "EngAlloc counts _msize");
    EngFree(p);
    check(allocsize == before, "EngFree uncounts");
    EngFree(0);
    check(allocsize == before, "EngFree(0)");
    // "Memory OK" when the count reaches 0 and a message sink is set; the count then becomes -1
    void (__cdecl *oldsink)(char *) = WriteMessage;
    WriteMessage = on_message;
    allocsize = 0;
    p = EngAlloc(16, 0, 0);
    EngFree(p);
    check(g_msgs == 1 && g_msg && strcmp(g_msg, "Memory OK") == 0 && allocsize == -1, "EngFree: Memory OK at zero");
    allocsize = 0;
    WriteMessage = 0;
    EngFree(0);                         // no sink: no message, the count stays 0
    check(g_msgs == 1 && allocsize == 0, "EngFree at zero without a sink");
    WriteMessage = oldsink;
    allocsize = before;
}

// --------------------------------------------------------------------------- runtime classes
static void t_virtual()
{
    sVirtual v;
    check(v.GetClassID() == 1 && v.IsKindOf(1) && !v.IsKindOf(2) && v.Message(1, 2, 3) == 0, "sVirtual (exported vftable)");
}

static void t_autolist()
{
    sAutoList *head = 0;
    sAutoList a(&head), b(&head), c(&head);
    check(head == &c && c.next == &b && b.next == &a && a.next == 0, "sAutoList links at the head");
    check(c.pprev == &head && b.pprev == &c.next && a.pprev == &b.next, "sAutoList back links");
    check(a.GetClassID() == 2 && a.IsKindOf(2) && a.IsKindOf(1) && !a.IsKindOf(3), "sAutoList class");
    check(a.SweepSubObjects(0, 0) == 0, "sAutoList::SweepSubObjects = 0");
    b.Remove();
    check(c.next == &a && a.pprev == &c.next && b.next == 0 && b.pprev == 0, "sAutoList::Remove middle");
    b.Remove();                         // not linked: no effect
    check(head == &c && c.next == &a, "sAutoList::Remove unlinked");
    sAutoList d((sAutoList **)0);
    check(d.next == 0 && d.pprev == 0, "sAutoList(0) unlinked");
    c.Remove();
    check(head == &a && a.pprev == &head, "sAutoList::Remove head");
    {
        sAutoList e(&head);
        check(head == &e && e.next == &a, "sAutoList scoped node");
    }
    check(head == &a && a.pprev == &head, "~sAutoList unlinks");
}

static void t_runtime_instance()
{
    sRuntimeInstance *list = 0;
    sRuntimeInstance a(&list), b(&list);
    check(list == &b && b.next == &a, "sRuntimeInstance links into the list");
    check(a.ID[0] == 0 && a.ID[1] == 0 && a.bindings == 0, "sRuntimeInstance zero IDs");
    check(a.GetClassID() == 4 && a.IsKindOf(4) && a.IsKindOf(2) && a.IsKindOf(1) && !a.IsKindOf(5), "sRuntimeInstance class");
    check(a.Clone() == 0 && a.GetRuntimeClass() == 0 && a.Load(0, 0) == 0 && a.GetData(0, 0) == 0, "sRuntimeInstance defaults");
    a.ID[0] = 0x111; a.ID[1] = 0x222;
    b.ID[0] = 0x333; b.ID[1] = 0x444;
    RandomSeed(77);
    sRuntimeInstance c(a);
    unsigned int r = lcg(77);
    check(c.ID[0] == 0x111 && c.ID[1] == ((0x222 ^ r) | 1) && c.next == 0 && c.pprev == 0, "sRuntimeInstance copy: new ID[1]");
    check(list->FindByID(0x111, 0x222, 0) == &a && list->FindByID(0x333, 0, 0) == &b &&
          list->FindByID(0x111, 0x999, 0) == 0, "sRuntimeInstance::FindByID");
    unsigned int id[2] = { 0x333, 0x444 };
    check(list->FindBypID(id, 0) == &b, "sRuntimeInstance::FindBypID");
    check(list->FindByID(0, 4, 0) == &b && list->FindByID(0, 2, 2) == &b && list->FindByID(0, 5, 2) == 0,
          "sRuntimeInstance::FindByID by class (mode 0 / 2)");
}

struct K7Class : sRuntimeClass
{
    sRuntimeInstance **lastList;
    unsigned int lastId0, lastId1;
    sRuntimeInstance made;
    K7Class(char *n) : sRuntimeClass(n, 7, (RuntimeCategory)2), lastList(0), lastId0(0), lastId1(0), made((sRuntimeInstance **)0) {}
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1)
    {
        lastList = list;
        lastId0 = id0;
        lastId1 = id1;
        return &made;
    }
};

static void t_runtime_class()
{
    sRuntimeClass *old = sRuntimeClass::list;
    {
        K7Class k((char *)"K7TestClass");
        check(sRuntimeClass::list == &k && k.next == old && k.version == 7 && k.category == 2, "sRuntimeClass registers");
        check(k.GetClassID() == 3 && k.IsKindOf(3) && k.IsKindOf(2) && !k.IsKindOf(4), "sRuntimeClass class");
        check(k.GetInfo() == 0 && k.Load(0, 0, 0) == 0 && k.GetData(0, 0, 0) == 0, "sRuntimeClass defaults");
        check(sRuntimeClass::GetRuntimeClass((char *)"k7testCLASS") == &k, "GetRuntimeClass case-insensitive");
        check(sRuntimeClass::GetRuntimeClass((char *)"nope") == 0 && sRuntimeClass::GetRuntimeClass(0) == 0,
              "GetRuntimeClass unknown / null");
        sRuntimeInstance *l = 0;
        check(sRuntimeClass::Create((char *)"K7TESTCLASS", &l, 5, 6) == &k.made && k.lastList == &l &&
              k.lastId0 == 5 && k.lastId1 == 6, "sRuntimeClass::Create calls CreateInstance");
        check(sRuntimeClass::Create((char *)"none", &l, 5, 6) == 0, "sRuntimeClass::Create unknown");
    }
    check(sRuntimeClass::list == old && sRuntimeClass::GetRuntimeClass((char *)"K7TestClass") == 0,
          "~sRuntimeClass unregisters");
}

static char *dupname(const char *s)
{
    char *p = (char *)EngAlloc((unsigned int)strlen(s) + 1, 0, 0);
    strcpy(p, s);
    return p;
}

struct K7Virtual : sVirtual
{
    static int deleted;
    virtual ~K7Virtual() { deleted++; }
};
int K7Virtual::deleted;

static void t_reftarget()
{
    int before = allocsize;
    {
        sRuntimeInstance *list = 0;
        sRefTarget a(&list), b(&list), c(&list);
        check(a.refcount == 0 && a.name == 0 && a.subObjects == 0 && a.controllers == 0, "sRefTarget constructor");
        check(a.GetClassID() == 5 && a.IsKindOf(5) && a.IsKindOf(4) && !a.IsKindOf(8), "sRefTarget class");
        a.name = dupname("alpha");
        b.name = dupname("beta");
        sRefTarget *head = (sRefTarget *)list;
        check(head->FindByName((char *)"alpha") == &a && head->FindByName((char *)"beta") == &b &&
              head->FindByName((char *)"gamma") == 0, "sRefTarget::FindByName (c has no name)");
        sStdNameFinder f((char *)"beta");
        check(f.Message(0, (unsigned int)&b, 0) == (int)&b && f.Message(0, (unsigned int)&a, 0) == 0 &&
              f.Message(0, (unsigned int)&c, 0) == 0, "sStdNameFinder::Message");
        sStdIDFinder g(0, 5, 2);
        check(g.id0 == 0 && g.id1 == 5 && g.mode == 2 && g.Message(0, (unsigned int)&a, 0) == (int)&a, "sStdIDFinder by kind");
        check(head->FindByID(0, 5, 2) == &c, "FindByID first sRefTarget");
        a.ID[0] = 42; a.ID[1] = 43;
        RandomSeed(5);
        sRefTarget d(a);
        unsigned int r = lcg(5);
        check(d.name != a.name && d.name && strcmp(d.name, "alpha") == 0 && d.ID[0] == 42 && d.ID[1] == ((43 ^ r) | 1) &&
              d.refcount == 0 && d.subObjects == 0 && d.controllers == 0, "sRefTarget copy constructor");

        // owned sub-objects: an sAutoPointer in the target's subObjects is reset when the target dies
        sRefTarget *t = new sRefTarget((sRuntimeInstance **)0);
        sAutoPointer ap;
        check(ap.Get() == 0 && ap.ref == (sRefTarget **)&ap.bindings, "sAutoPointer default");
        ap.Assign(t, 0, 0, 0);
        check(ap.Get() == t && (sRefTarget *)ap == t && t->subObjects == &ap, "sAutoPointer::Assign links into the target");
        sRefTarget *slot = 0;
        ap.Assign(t, (void **)&slot, 0, 0);
        check(slot == t && ap.Get() == t && t->subObjects == &ap && ap.next == 0, "sAutoPointer::Assign to a slot");
        t->refcount = 1;
        t->DeleteMe();                  // refcount 1 -> 0: deleted; ~sRefTarget -> ap.DeleteMe()
        check(slot == 0 && ap.Get() == 0 && ap.pprev == 0, "sRefTarget::DeleteMe resets its auto pointers");
        sRefTarget *t2 = new sRefTarget((sRuntimeInstance **)0);
        t2->refcount = 2;
        t2->DeleteMe();
        check(t2->refcount == 1, "sRefTarget::DeleteMe with refcount 2 keeps it");
        delete t2;
    }
    check(allocsize == before, "sRefTarget names freed (allocsize back)");
}

static void t_hashtable()
{
    int before = allocsize;
    {
        sHashTable h0(4, 0);
        check(h0.bits == 4 && h0.keyMode == 0 && h0.table != 0, "sHashTable(4, 0)");
        check(h0.HashFunc(0x1234) == ((0x1234 >> 2) & 15), "sHashTable::HashFunc");
        unsigned int id[2] = { 0x40, 0x99 };
        h0.Add(id, 0);
        sRuntimeInstance *e = h0.Find(id);  // mode 0: the entry itself, keyed by id[0]
        check(e && e->ID[0] == 0x40 && e->ID[1] == 0, "sHashTable mode 0 Add/Find");
        unsigned int other[2] = { 0x44, 0 };
        check(h0.Find(other) == 0, "sHashTable mode 0 Find missing");
        delete e;                        // (Clean would store through ID[1] = 0 in mode 0)
        check(h0.Find(id) == 0, "sHashTable entry deleted");
    }
    {
        sHashTable h1(30, 1);
        check(h1.bits == 20, "sHashTable bits capped at 20");
    }
    {
        sHashTable h2(3, 2);
        sRuntimeInstance inst((sRuntimeInstance **)0);
        unsigned int id[2] = { 0x80, 0x1 };
        h2.Add(id, &inst);
        check(h2.Find(id) == &inst && inst.bindings != 0, "sHashTable mode 2: value, entry in bindings");
        unsigned int id2[2] = { 0x84, 0x1 };
        check(h2.Find(id2) == 0, "sHashTable mode 2 Find missing");
        h2.Clean();
        check(inst.bindings == 0 && h2.Find(id) == 0, "sHashTable::Clean resets bindings");
    }
    {
        sHashTable h3(3, 3);
        sRuntimeInstance inst((sRuntimeInstance **)0);
        unsigned int key[2] = { 0x100, 0x200 }, same[2] = { 0x100, 0x200 }, diff[2] = { 0x100, 0x201 };
        h3.Add(key, &inst);
        check(h3.Find(same) == &inst && h3.Find(diff) == 0, "sHashTable mode 3: compares both words through the key");
    }                                    // ~sHashTable: Clean, free
    check(allocsize == before, "sHashTable frees everything");
}

static void t_assoc()
{
    int before = allocsize;
    sAssocTable *t = new sAssocTable;
    check(t->GetClassID() == 0x20 && t->IsKindOf(0x20) && t->IsKindOf(1), "sAssocTable class");
    check(t->Get(5) == 0, "sAssocTable empty");
    // keys colliding in one bucket (hash = xor of the bytes) and in different ones
    unsigned int keys[] = { 0x01000001, 0x00000000, 0x02000002, 0x00010001, 7, 0x12345678, 0x03000003, 0x00000101 };
    const int nk = sizeof(keys) / sizeof(keys[0]);
    for (int i = 0; i < nk; i++)
        t->Set(keys[i], 1000 + i);
    bool ok = true;
    for (int i = 0; i < nk; i++)
        ok &= t->Get(keys[i]) && *t->Get(keys[i]) == 1000u + i;
    check(ok, "sAssocTable Set/Get");
    check(t->Hash(0x01000001) == 0 && t->Hash(0x12345678) == (0x12 ^ 0x34 ^ 0x56 ^ 0x78), "sAssocTable::Hash");
    check(t->GetPtr(7) == (sVirtual *)1004 && t->GetPtr(8) == 0, "sAssocTable::GetPtr");
    t->Set(0x02000002, 55);
    check(*t->Get(0x02000002) == 55, "sAssocTable overwrite");
    t->Remove(0x01000001);
    check(t->Get(0x01000001) == 0 && *t->Get(0x00000000) == 1001 && *t->Get(0x02000002) == 55 &&
          *t->Get(0x03000003) == 1006 && *t->Get(0x00010001) == 1003 && *t->Get(0x00000101) == 1007, "sAssocTable::Remove keeps the others");
    t->Remove(0x01000001);
    // 40 more keys, 16 of them in bucket 0 (hash = xor of the bytes): it grows by 16 entries at a time
    ok = true;
    for (unsigned int i = 0; i < 40; i++)
        t->Set(0x10000010u + i * 0x01010000u, i);
    for (unsigned int i = 0; i < 40; i++)
        ok &= t->Get(0x10000010u + i * 0x01010000u) && *t->Get(0x10000010u + i * 0x01010000u) == i;
    check(ok, "sAssocTable bucket growth");
    // a key with bit 31 owns an sVirtual: deleted on overwrite, Remove and destruction
    K7Virtual::deleted = 0;
    t->Set(0x80000001u, (unsigned int)new K7Virtual);
    t->Set(0x80000001u, (unsigned int)new K7Virtual);
    check(K7Virtual::deleted == 1, "sAssocTable overwrite deletes the owned object");
    t->Remove(0x80000001u);
    check(K7Virtual::deleted == 2, "sAssocTable::Remove deletes the owned object");
    t->Set(0x80000002u, (unsigned int)new K7Virtual);
    delete t;
    check(K7Virtual::deleted == 3, "~sAssocTable deletes the owned objects");
    check(allocsize == before, "sAssocTable frees everything");
}

// --------------------------------------------------------------------------- TGA from memory
struct Img { int width, height, format, cmapEntries; unsigned char *cmap, *pixels; };   // DLL view of gliGenericImage

static int tga(unsigned char *out, int type, int bpp, int w, int h, int desc, int cmapLen)
{
    memset(out, 0, 18);
    out[1] = cmapLen ? 1 : 0;
    out[2] = (unsigned char)type;
    out[5] = (unsigned char)cmapLen;
    out[7] = cmapLen ? 24 : 0;
    out[12] = (unsigned char)w;
    out[14] = (unsigned char)h;
    out[16] = (unsigned char)bpp;
    out[17] = (unsigned char)desc;
    return 18;
}

static void t_tga()
{
    int before = allocsize;
    unsigned char f[256];
    // 24-bit, bottom-up (no vertical flag): rows reversed, BGR -> RGB
    int n = tga(f, 2, 24, 2, 2, 0, 0);
    unsigned char px24[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };   // file row 0 = bottom row
    memcpy(f + n, px24, sizeof(px24));
    Img *im = (Img *)gliReadTGA((char *)f);
    check(im && im->width == 2 && im->height == 2 && im->format == 2 && im->cmap == 0 && im->cmapEntries == 0, "gliReadTGA 24-bit header");
    if (im) {
        unsigned char want[] = { 9, 8, 7, 12, 11, 10, 3, 2, 1, 6, 5, 4 };
        check(memcmp(im->pixels, want, 12) == 0, "gliReadTGA 24-bit pixels (rows reversed, BGR -> RGB)");
        delete (gliGenericImage *)im;
    }
    // 32-bit top-down, horizontally mirrored
    n = tga(f, 2, 32, 2, 1, 0x30, 0);
    unsigned char px32[] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    memcpy(f + n, px32, sizeof(px32));
    im = (Img *)gliReadTGA((char *)f);
    check(im && im->format == 0, "gliReadTGA 32-bit header");
    if (im) {
        unsigned char want[] = { 7, 6, 5, 8, 3, 2, 1, 4 };
        check(memcmp(im->pixels, want, 8) == 0, "gliReadTGA 32-bit pixels (mirrored, BGR swap)");
        delete (gliGenericImage *)im;
    }
    // 16-bit 1555 -> 32-bit
    n = tga(f, 2, 16, 2, 1, 0x20, 0);
    unsigned short px16[] = { 0x7fff, 0x001f };
    memcpy(f + n, px16, sizeof(px16));
    im = (Img *)gliReadTGA((char *)f);
    check(im && im->format == 0, "gliReadTGA 16-bit header");
    if (im) {
        unsigned int *p = (unsigned int *)im->pixels;
        unsigned int w0 = 0xff000000u + ((0x7fff & 0x1f) << 19) + ((0x7fff & 0x3e0) << 6) + ((0x7fff >> 7) & 0xf8);
        unsigned int w1 = 0xff000000u + (0x1f << 19);
        check(p[0] == w0 && p[1] == w1, "gliReadTGA 16-bit expansion");
        delete (gliGenericImage *)im;
    }
    // 8-bit grey, RLE: one run packet of 3 + one raw packet of 1
    n = tga(f, 11, 8, 4, 1, 0x20, 0);
    unsigned char rle[] = { 0x82, 0x77, 0x00, 0x11 };
    memcpy(f + n, rle, sizeof(rle));
    im = (Img *)gliReadTGA((char *)f);
    check(im && im->format == 1 && im->width == 4, "gliReadTGA grey RLE header");
    if (im) {
        unsigned char want[] = { 0x77, 0x77, 0x77, 0x11 };
        check(memcmp(im->pixels, want, 4) == 0, "gliReadTGA grey RLE pixels");
        delete (gliGenericImage *)im;
    }
    // 24-bit RLE, a run crossing the row end (2x2, run of 3 then raw 1)
    n = tga(f, 10, 24, 2, 2, 0x20, 0);
    unsigned char rle24[] = { 0x82, 1, 2, 3, 0x00, 4, 5, 6 };
    memcpy(f + n, rle24, sizeof(rle24));
    im = (Img *)gliReadTGA((char *)f);
    check(im && im->format == 2, "gliReadTGA 24-bit RLE header");
    if (im) {
        unsigned char want[] = { 3, 2, 1, 3, 2, 1, 3, 2, 1, 6, 5, 4 };
        check(memcmp(im->pixels, want, 12) == 0, "gliReadTGA 24-bit RLE run across rows");
        delete (gliGenericImage *)im;
    }
    // colour-mapped: 2 BGR entries, indices
    n = tga(f, 1, 8, 3, 1, 0x20, 2);
    unsigned char map[] = { 10, 20, 30, 40, 50, 60, 1, 0, 1 };
    memcpy(f + n, map, sizeof(map));
    im = (Img *)gliReadTGA((char *)f);
    check(im && im->format == 3 && im->cmapEntries == 2, "gliReadTGA mapped header");
    if (im) {
        unsigned char wantMap[] = { 30, 20, 10, 60, 50, 40 }, wantPix[] = { 1, 0, 1 };
        check(memcmp(im->cmap, wantMap, 6) == 0 && memcmp(im->pixels, wantPix, 3) == 0, "gliReadTGA mapped colour map and indices");
        delete (gliGenericImage *)im;
    }
    // rejected: unsupported type, wrong depth, a colour map on a true-colour image
    n = tga(f, 4, 24, 1, 1, 0, 0);
    check(gliReadTGA((char *)f) == 0, "gliReadTGA rejects type 4");
    n = tga(f, 2, 8, 1, 1, 0, 0);
    check(gliReadTGA((char *)f) == 0, "gliReadTGA rejects 8-bit colour");
    n = tga(f, 2, 24, 1, 1, 0, 2);
    check(gliReadTGA((char *)f) == 0, "gliReadTGA rejects a colour map on type 2");
    n = tga(f, 1, 8, 1, 1, 0, 0);
    check(gliReadTGA((char *)f) == 0, "gliReadTGA rejects a mapped image without map");
    check(allocsize == before, "gliReadTGA / ~gliGenericImage free everything");
}

// --------------------------------------------------------------------------- differential cases
#define V3(x) (*(float (*)[3])(x))
#define M33(x) (*(float (*)[3][3])(x))
#define QT(x) (*(Quat *)(x))
#define T3D(x) (*(Transform3D *)(x))
#define PV3(x) ((float (*)[3])(x))
typedef unsigned int (*Wrap)(void *self, unsigned int *a);

static unsigned int w_MatrixTranspose(void *, unsigned int *a) { MatrixTranspose(M33(a[0])); return 0; }
static unsigned int w_MatrixProduct(void *, unsigned int *a) { MatrixProduct(M33(a[0]), M33(a[1]), M33(a[2])); return 0; }
static unsigned int w_MatrixProductWithTranspose(void *, unsigned int *a) { MatrixProductWithTranspose(M33(a[0]), M33(a[1]), M33(a[2])); return 0; }
static unsigned int w_VectorInverseRotate(void *, unsigned int *a) { VectorInverseRotate(V3(a[0]), M33(a[1]), V3(a[2])); return 0; }
static unsigned int w_VectorInverseTransform(void *, unsigned int *a) { VectorInverseTransform(V3(a[0]), T3D(a[1]), V3(a[2])); return 0; }
static unsigned int w_VectorialProduct(void *, unsigned int *a) { VectorialProduct(V3(a[0]), V3(a[1]), V3(a[2])); return 0; }
static unsigned int w_Normalize(void *, unsigned int *a) { return fb(Normalize(V3(a[0]), V3(a[1]))); }
static unsigned int w_FastNormalize(void *, unsigned int *a) { FastNormalize(V3(a[0]), V3(a[1])); return 0; }
static unsigned int w_GetNormalVector(void *, unsigned int *a) { GetNormalVector(V3(a[0]), V3(a[1])); return 0; }
static unsigned int w_ColorToVector(void *, unsigned int *a) { ColorToVector(a[0], V3(a[1]), (a[2] & 0xff) != 0); return 0; }
static unsigned int w_ColorToQuat(void *, unsigned int *a) { ColorToQuat(a[0], QT(a[1]), (a[2] & 0xff) != 0); return 0; }
static unsigned int w_QuatToColor(void *, unsigned int *a) { return QuatToColor(QT(a[0])); }
static unsigned int w_PointInsideTriangleQuad(void *, unsigned int *a)
{
    return (unsigned int)PointInsideTriangleQuad(V3(a[0]), V3(a[1]), V3(a[2]), V3(a[3]), V3(a[4]), PV3(a[5]));
}
static unsigned int w_PointInsideExtendedTriangleQuad(void *, unsigned int *a)
{
    return (unsigned int)PointInsideExtendedTriangleQuad(V3(a[0]), V3(a[1]), V3(a[2]), V3(a[3]), V3(a[4]), bf(a[5]), PV3(a[6]));
}
static unsigned int w_PointInsideEqPolygon(void *, unsigned int *a) { return PointInsideEqPolygon(PV3(a[0]), (int)a[1], (float *)a[2], bf(a[3])); }
static unsigned int w_PointInsideEqPolyhedron(void *, unsigned int *a) { return PointInsideEqPolyhedron((Quat *)a[0], (int)a[1], V3(a[2]), bf(a[3])); }
static unsigned int w_PointProjectionOnLine(void *, unsigned int *a) { return fb(PointProjectionOnLine(V3(a[0]), V3(a[1]), V3(a[2]), (a[3] & 0xff) != 0)); }
static unsigned int w_GetReflexionTransform(void *, unsigned int *a) { GetReflexionTransform(QT(a[0]), T3D(a[1])); return 0; }
static unsigned int w_Reflect(void *, unsigned int *a) { Reflect(V3(a[0]), V3(a[1]), V3(a[2])); return 0; }
static unsigned int w_GetLineFrom2Points(void *, unsigned int *a) { GetLineFrom2Points(V3(a[0]), V3(a[1]), V3(a[2])); return 0; }
static unsigned int w_ComputeFaceNormal(void *, unsigned int *a) { ComputeFaceNormal(QT(a[0]), V3(a[1]), V3(a[2]), V3(a[3]), (a[4] & 0xff) != 0); return 0; }
static unsigned int w_QuatToMatrix(void *, unsigned int *a) { QuatToMatrix(QT(a[0]), M33(a[1])); return 0; }
static unsigned int w_QuatToVersorAngle(void *, unsigned int *a) { QuatToVersorAngle(QT(a[0]), QT(a[1])); return 0; }
static unsigned int w_VersorAngleToQuat(void *, unsigned int *a) { VersorAngleToQuat(QT(a[0]), QT(a[1])); return 0; }
static unsigned int w_QuatProduct(void *, unsigned int *a) { QuatProduct(QT(a[0]), QT(a[1]), QT(a[2])); return 0; }
static unsigned int w_MatrixToQuat(void *, unsigned int *a) { MatrixToQuat(M33(a[0]), QT(a[1])); return 0; }
static unsigned int w_GetBezierCoefs(void *, unsigned int *a) { GetBezierCoefs(QT(a[0]), bf(a[1]), bf(a[2]), bf(a[3]), bf(a[4])); return 0; }
static unsigned int w_GetDefBezierTangents(void *, unsigned int *a) { return fb(GetDefBezierTangents((float *)a[0], (int)a[1], (int)a[2], (int)a[3], (float *)a[4])); }
static unsigned int w_copyoverlap(void *, unsigned int *a) { copyoverlap((void *)a[0], (void *)a[1], (int)a[2]); return 0; }
static unsigned int w_shiftright(void *, unsigned int *a) { shiftright((unsigned int *)a[0], (int)a[1]); return 0; }
static unsigned int w_dwrev(void *, unsigned int *a) { return dwrev(a[0]); }
static unsigned int w_wrev(void *, unsigned int *a) { return wrev((unsigned short)a[0]); }
static unsigned int w_fastsin(void *, unsigned int *a) { return fb(fastsin(bf(a[0]))); }
static unsigned int w_fastcos(void *, unsigned int *a) { return fb(fastcos(bf(a[0]))); }
static unsigned int w_Init(void *s, unsigned int *a) { ((Transform3D *)s)->Init((a[0] & 0xff) != 0, (a[1] & 0xff) != 0); return 0; }
static unsigned int w_Rotate(void *s, unsigned int *a) { ((Transform3D *)s)->Rotate(a[0], bf(a[1]), (int)a[2]); return 0; }
static unsigned int w_ToRadAngles(void *s, unsigned int *a) { ((Transform3D *)s)->ToRadAngles(V3(a[0]), (AxisMode)a[1]); return 0; }
static unsigned int w_SetRotation(void *s, unsigned int *a) { ((Transform3D *)s)->SetRotation(bf(a[0]), bf(a[1]), bf(a[2]), (AxisMode)a[3]); return 0; }
#ifndef ARGLOG_TEETH
static unsigned int w_Inverse(void *s, unsigned int *a) { ((Transform3D *)s)->Inverse(T3D(a[0])); return 0; }
#else
// TEST_PLAN T2's teeth (src/tests/replay/run_replay.py builds this copy with /DARGLOG_TEETH): a DELIBERATELY BROKEN
// Transform3D::Inverse, right while every translation component lies within +-1000 and wrong beyond (the input
// clamped, as a range-limited table would be).  The generated inputs (+-[0.125, 8)) never reach the bug; an input
// recorded in play (world positions of thousands of metres) must, so the replay of a recording fails this copy.
static unsigned int w_Inverse(void *s, unsigned int *a)
{
    Transform3D t = *(Transform3D *)s;
    for (int i = 0; i < 3; i++)
        t.t[i] = t.t[i] > 1000.0f ? 1000.0f : t.t[i] < -1000.0f ? -1000.0f : t.t[i];
    if (&T3D(a[0]) == (Transform3D *)s)
        *(Transform3D *)s = t;
    t.Inverse(T3D(a[0]));
    return 0;
}
#endif
static unsigned int w_SetTriangle(void *s, unsigned int *a)
{
    ((sBiCubicEvaluator *)s)->SetTriangle(V3(a[0]), V3(a[1]), V3(a[2]), V3(a[3]), V3(a[4]), V3(a[5]));
    return 0;
}
static unsigned int w_EvalY(void *s, unsigned int *a) { ((sBiCubicEvaluator *)s)->EvalY(bf(a[0]), bf(a[1]), (float *)a[2], PV3(a[3])); return 0; }
#define CAM(x) ((sCamera *)(x))
static unsigned int w_SetParameters(void *s, unsigned int *a)
{
    CAM(s)->SetParameters(bf(a[0]), bf(a[1]), bf(a[2]), bf(a[3]), bf(a[4]), bf(a[5]), bf(a[6]), bf(a[7]), bf(a[8]), bf(a[9]));
    return 0;
}
static unsigned int w_SetZRange(void *s, unsigned int *a) { CAM(s)->SetZRange(bf(a[0]), bf(a[1])); return 0; }
static unsigned int w_ProjectToViewport(void *s, unsigned int *a) { return (unsigned int)CAM(s)->ProjectToViewport((float *)a[0], V3(a[1])); }
static unsigned int w_ViewportTo3D(void *s, unsigned int *a) { CAM(s)->ViewportTo3D(V3(a[0]), V3(a[1])); return 0; }
static unsigned int w_Projection(void *s, unsigned int *a) { CAM(s)->Projection((float *)a[0], (float *)a[1], *(float *)a[2]); return 0; }

static const struct { const char *name; Wrap fn; } wraps[] = {
#define W(n) { #n, w_##n }
    W(MatrixTranspose), W(MatrixProduct), W(MatrixProductWithTranspose), W(VectorInverseRotate),
    W(VectorInverseTransform), W(VectorialProduct), W(Normalize), W(FastNormalize), W(GetNormalVector),
    W(ColorToVector), W(ColorToQuat), W(QuatToColor), W(PointInsideTriangleQuad), W(PointInsideExtendedTriangleQuad),
    W(PointInsideEqPolygon), W(PointInsideEqPolyhedron), W(PointProjectionOnLine), W(GetReflexionTransform),
    W(Reflect), W(GetLineFrom2Points), W(ComputeFaceNormal), W(QuatToMatrix), W(QuatToVersorAngle),
    W(VersorAngleToQuat), W(QuatProduct), W(MatrixToQuat), W(GetBezierCoefs), W(GetDefBezierTangents),
    W(copyoverlap), W(shiftright), W(dwrev), W(wrev), W(fastsin), W(fastcos),
    { "Transform3D::Init", w_Init }, { "Transform3D::Rotate", w_Rotate }, { "Transform3D::ToRadAngles", w_ToRadAngles },
    { "Transform3D::SetRotation", w_SetRotation }, { "Transform3D::Inverse", w_Inverse },
    { "sBiCubicEvaluator::SetTriangle", w_SetTriangle }, { "sBiCubicEvaluator::EvalY", w_EvalY },
    { "sCamera::SetParameters", w_SetParameters }, { "sCamera::SetZRange", w_SetZRange },
    { "sCamera::ProjectToViewport", w_ProjectToViewport }, { "sCamera::ViewportTo3D", w_ViewportTo3D },
    { "sCamera::Projection", w_Projection },
#undef W
};

enum { BUFMAX = 1024, OFS = 64, MAXARGS = 12 };

static bool unhex(const char *s, unsigned char *out, int n)
{
    for (int i = 0; i < n; i++) {
        unsigned int v;
        if (sscanf(s + 2 * i, "%2x", &v) != 1)
            return false;
        out[i] = (unsigned char)v;
    }
    return true;
}

static void puthex(FILE *f, const unsigned char *p, int n)
{
    fputc(' ', f);
    for (int i = 0; i < n; i++)
        fprintf(f, "%02x", p[i]);
}

static int run_cases(const char *in, const char *outp)
{
    FILE *fi = fopen(in, "r"), *fo = fopen(outp, "w");
    if (!fi || !fo) {
        printf("cannot open %s / %s\n", in, outp);
        return 1;
    }
    static char line[16384];
    static unsigned char bufs[MAXARGS + 1][BUFMAX];
    int blen[MAXARGS + 1];
    int ncases = 0, errors = 0;
    while (fgets(line, sizeof(line), fi)) {
        char *tok[MAXARGS + 4];
        int nt = 0;
        for (char *p = strtok(line, " \r\n"); p && nt < MAXARGS + 4; p = strtok(0, " \r\n"))
            tok[nt++] = p;
        if (nt < 4)
            continue;
        int nargs = atoi(tok[3]);
        Wrap fn = 0;
        for (int i = 0; i < (int)(sizeof(wraps) / sizeof(wraps[0])); i++)
            if (!strcmp(wraps[i].name, tok[1]))
                fn = wraps[i].fn;
        if (!fn || nargs > MAXARGS || nt != 4 + nargs) {
            printf("bad case line for %s\n", tok[1]);
            errors++;
            continue;
        }
        unsigned int a[MAXARGS] = { 0 };
        bool isbuf[MAXARGS + 1] = { false };
        void *self = 0;
        bool ok = true;
        for (int i = -1; i < nargs; i++) {
            const char *t = i < 0 ? tok[2] : tok[4 + i];
            unsigned char *b = bufs[i + 1];
            if (t[0] == 'b') {
                int n = (int)strlen(t + 1) / 2;
                ok &= n > OFS && n <= BUFMAX && unhex(t + 1, b, n);
                blen[i + 1] = n;
                isbuf[i + 1] = true;
                if (i < 0)
                    self = b + OFS;
                else
                    a[i] = (unsigned int)(b + OFS);
            } else if (t[0] == 'v' && i >= 0)
                ok &= sscanf(t + 1, "%x", &a[i]) == 1;
            else if (t[0] == 'n' || t[0] == '-')
                ;
            else
                ok = false;
        }
        if (!ok) {
            printf("bad case arguments for %s\n", tok[1]);
            errors++;
            continue;
        }
        unsigned int r = fn(self, a);
        fprintf(fo, "%s %08x", tok[0], r);
        for (int i = 0; i <= nargs; i++)
            if (isbuf[i])
                puthex(fo, bufs[i], blen[i]);
            else
                fputs(" -", fo);
        fputc('\n', fo);
        ncases++;
    }
    fclose(fi);
    fclose(fo);
    printf("differential cases: %d run, %d bad lines\n", ncases, errors);
    return errors;
}

int main(int argc, char **argv)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    unsigned int cw = _controlfp(0, 0);
    printf("x87 control word (CRT view) %08x, Kernel.dll at %p\n", cw, (void *)GetModuleHandleA("Kernel.dll"));
    t_bytes();
    t_random();
    t_fastsin();
    t_matrix();
    t_vector();
    t_color();
    t_geometry();
    t_quat();
    t_bezier();
    t_bicubic();
    t_alloc();
    t_virtual();
    t_autolist();
    t_runtime_instance();
    t_runtime_class();
    t_reftarget();
    t_hashtable();
    t_assoc();
    t_tga();
    printf("hand tests: %d checks, %d failed\n", checks, fails);
    int bad = fails;
    if (argc >= 3)
        bad += run_cases(argv[1], argv[2]);
    return bad;
}
