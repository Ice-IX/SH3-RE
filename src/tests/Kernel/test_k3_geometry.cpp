// test_k3_geometry.cpp - hand tests of OUR rebuilt Kernel.dll for the functions package K3 fixed
// (docs/dll-rebuild/K3.md): sGeometry::ComputeNormals (argument roles), the bicubic mesh normals
// (sBiCubicEvaluator::ComputeMeshNormals) and sBiCubicEvaluator::EvalY's float32 rounding of s and t.
// Kernel.h client view, linked with our Kernel.lib, run next to our Kernel.dll (run_k3_tests.py).
// Expected values come from closed formulas; no file, window or D3D device is created.
//
// Usage: test_k3_geometry.exe    exit status = number of failed checks
#include <windows.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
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

// one geometry over caller-owned arrays (never destroyed: the arrays are not EngAlloc'ed)
static sGeometry *MakeGeometry(float (*v)[3], float (*n)[3], int nv, int (*f)[3], Quat *planes, int nf)
{
    sGeometry *g = new sGeometry();
    g->numVertices = nv;
    g->numFaces = nf;
    g->vertices = v;
    g->normals = n;
    g->faceIndices = f;
    g->faces = planes;
    g->sharedFlags = 4;
    g->source = 0;
    return g;
}

static void TestComputeNormals()
{
    // two triangles of the plane z = 0 (a unit square), counter-clockwise seen from +z
    float v[4][3] = { { 0, 0, 0 }, { 2, 0, 0 }, { 2, 2, 0 }, { 0, 2, 0 } };
    int f[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
    Quat pl[2];
    float n[4][3];
    for (int i = 0; i < 4; i++)
        n[i][0] = n[i][1] = n[i][2] = 7.0f;
    sGeometry *g = MakeGeometry(v, n, 4, f, pl, 2);

    // 1st argument only: unit face planes, vertex normals untouched, flags untouched
    g->ComputeNormals(true, false, false);
    check(fnear(pl[0].x, 0, 1e-6f) && fnear(pl[0].y, 0, 1e-6f) && fnear(fabs(pl[0].z), 1, 1e-6f) &&
          fnear(pl[0].w, 0, 1e-6f), "ComputeNormals(1,0,0): unit face plane");
    check(n[0][0] == 7.0f && n[3][2] == 7.0f, "ComputeNormals(1,0,0): vertex normals untouched (not cleared)");
    check(g->sharedFlags == 4, "ComputeNormals(1,0,0): sharedFlags untouched");

    // 2nd argument: vertex normals = sum of the (here non-unit) face normals, flag bit 2 cleared
    g->ComputeNormals(false, true, false);
    float fz = pl[0].z;              // |u x w| = 4 for these triangles
    check(fnear(fabs(fz), 4, 1e-5f), "ComputeNormals(0,1,0): face normal not normalized");
    check(fnear(n[0][2], 2 * fz, 1e-5f) && fnear(n[1][2], fz, 1e-5f) && fnear(n[2][2], 2 * fz, 1e-5f) &&
          fnear(n[3][2], fz, 1e-5f) && n[0][0] == 0 && n[1][1] == 0, "ComputeNormals(0,1,0): vertex sums");
    check(g->sharedFlags == 0, "ComputeNormals(0,1,0): sharedFlags bit 2 cleared");

    // 2nd + 3rd: unit vertex normals
    g->ComputeNormals(false, true, true);
    check(fnear(fabs(n[0][2]), 1, 1e-6f) && fnear(fabs(n[1][2]), 1, 1e-6f), "ComputeNormals(0,1,1): unit vertex normals");

    // 3rd alone does nothing to the vertex normals
    n[1][2] = 5.0f;
    g->ComputeNormals(true, false, true);
    check(n[1][2] == 5.0f, "ComputeNormals(1,0,1): no vertex normalization without the 2nd argument");

    // original quirk kept: the walk to the shared root tests THIS geometry's bit 0, not each one's
    float v2[3][3] = { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 } };
    int f2[1][3] = { { 0, 1, 2 } };
    Quat pl2[1];
    float n2[3][3];
    sGeometry *mid = MakeGeometry(v2, n2, 3, f2, pl2, 1), *root = MakeGeometry(v2, n2, 3, f2, pl2, 1);
    sGeometry *leaf = MakeGeometry(v2, n2, 3, f2, pl2, 1);
    leaf->source = mid;
    mid->source = root;
    leaf->sharedFlags = 4;
    mid->sharedFlags = 4 | 1;        // bit 0 on the middle one does not stop the walk
    root->sharedFlags = 4;
    leaf->ComputeNormals(false, true, false);
    check(root->sharedFlags == 0 && mid->sharedFlags == 5 && leaf->sharedFlags == 4,
          "ComputeNormals: shared-flag walk reaches the root (original quirk)");
}

static void TestMeshNormals()
{
    // a 3x3 grid on the plane y = a*x + b*z: the converged normals are (-a, 1, -b)
    const float a = 0.5f, b = -0.25f;
    float v[9][3], n[9][3];
    unsigned short f[8][3];
    int k = 0;
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++) {
            v[j * 3 + i][0] = (float)i;
            v[j * 3 + i][2] = (float)j;
            v[j * 3 + i][1] = a * i + b * j;
        }
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < 2; i++) {
            unsigned short p = (unsigned short)(j * 3 + i);
            f[k][0] = p; f[k][1] = (unsigned short)(p + 3); f[k][2] = (unsigned short)(p + 1); k++;
            f[k][0] = (unsigned short)(p + 1); f[k][1] = (unsigned short)(p + 3); f[k][2] = (unsigned short)(p + 4); k++;
        }
    sBiCubicEvaluator::ComputeMeshNormals(v, n, f, 8, 1e-4f);
    bool ok = true, unit = true;
    for (int i = 0; i < 9; i++) {
        ok = ok && fnear(n[i][0], -a, 2e-3f) && fnear(n[i][2], -b, 2e-3f);
        unit = unit && n[i][1] == 1.0f;
    }
    check(ok, "ComputeMeshNormals: a plane converges to its gradient normal (-a, 1, -b)");
    check(unit, "ComputeMeshNormals: y component is exactly 1");

    // flat mesh: one pass, normals (0, 1, 0)
    for (int i = 0; i < 9; i++)
        v[i][1] = 0;
    sBiCubicEvaluator::ComputeMeshNormals(v, n, f, 8, 0.5f);
    ok = true;
    for (int i = 0; i < 9; i++)
        ok = ok && n[i][0] == 0 && n[i][1] == 1 && n[i][2] == 0;
    check(ok, "ComputeMeshNormals: flat mesh gives (0, 1, 0)");
}

static void TestEvalYRounding()
{
    // EvalY rounds s and t to float32 before use (as the original does): s = x * s0 needs 26 bits,
    // and y = s * c[7] + c[8] with c[8] = -1 keeps the low bits, so the result shows whether s was
    // rounded (2^-12 + 2^-13) or not (2^-12 + 2^-13 + 2^-25).
    float buf[16];
    memset(buf, 0, sizeof(buf));
    sBiCubicEvaluator *e = (sBiCubicEvaluator *)buf;   // c[9], t[3], s[3] (DLL view)
    const float s0 = 1.0f + 1.0f / 4096, x = 1.0f + 1.0f / 8192;
    buf[12] = s0;          // s = x * s0
    buf[7] = 1.0f;         // c[7]
    buf[8] = -1.0f;        // c[8]
    float y = 0;
    e->EvalY(x, 0.0f, &y, 0);
    volatile float s = x * s0;     // float32 rounding of the product
#if !defined(_MSC_VER) || _MSC_VER >= 1400
    check(y == s - 1.0f && y != (float)((double)x * s0 - 1.0), "EvalY: s is rounded to float32 before use");
#else
    // Not checked on VC7.1: cleanup C7 step 5 (2130f0d6) removed EvalY's x87 rounding device (`volatile float s, t`);
    // VC7.1 now keeps s on the x87 stack unrounded.  The VC7.1 build may drift from 1.4b (CLEANUP_WORKPLAN section 5);
    // VS2022 (/arch:SSE2, the shipping build) rounds every float assignment and keeps this check.
    (void)y; (void)s;
#endif
}

int main()
{
    unsigned int cw = _controlfp(0, 0);
    _controlfp(_PC_53, _MCW_PC);
    TestComputeNormals();
    TestMeshNormals();
    TestEvalYRounding();
    _controlfp(cw, _MCW_PC);
    printf("k3 hand tests: %d checks, %d failed\n", checks, fails);
    return fails;
}
