// test_cam_invariants.cpp - invariants of sCamera's projection math in OUR rebuilt Kernel.dll, for either
// toolchain (VC7.1 x87, VS2022 /arch:SSE2); no emulator, no original DLL (run_cam_tests.py --inv-only).
// Kernel.h client view, linked with our Kernel.lib, run next to our Kernel.dll.  The camera is a zeroed
// buffer (members called directly, never virtually); no file, window or D3D device is created.
//
// For a grid of (znear, zfar) over the game's range (0.01-2, 1-20000, zfar >= 2 znear, plus the game's
// 0.03 / 2200 and 0.0225 / 15), after SetParameters:
//  I1  DrawBitmap's 2D quads (z = zNear * 1.0015, OTLENG_dx.CPP) lie inside the clip volume:
//      clip z = projZ * z + projZOffset > 0 and clip z / z < 1;
//  I2  a point at zFar maps to depth <= 1 (D3D clips z > w), up to FAR_ULPS float ulps of 1;
//  I3  projZ and projZOffset equal the double-precision reference q = zfar / (zfar - znear),
//      (1 - q) * zfar within REF_ULPS float ulps;
// after SetZRange(n, f) (depth range [(n + 1) / 2, (f + 1) / 2]) the same three with that range; and
//  I4  ViewportTo3D followed by ProjectToViewport gives the pixel back (centre offset 0).
// Teeth: the pre-fix formula of SetParameters (commit 66a611bd: q and (1 - q) * zfar in float, as
// VS2022 /arch:SSE2 compiled it) must violate I1 at znear 0.03 / zfar 2200 and I3 on the grid; if it
// did not, these invariants could not have caught that bug, and the run fails.
//
// Usage: test_cam_invariants.exe    exit status = number of failed checks
#include <windows.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "Kernel.h"

static int checks, fails, shown;

static void check(bool ok, const char *what)
{
    checks++;
    if (!ok) {
        fails++;
        if (shown++ < 40)
            printf("FAIL %s\n", what);
    }
}

enum { REF_ULPS = 4, FAR_ULPS = 2 };
static const double ULP1 = 1.0 / 8388608.0;     // float ulp of 1 (2^-23)

// float -> an integer that orders like the float (ulp distance = difference)
static int ford(float f)
{
    int i;
    memcpy(&i, &f, 4);
    return i < 0 ? (int)(0x80000000u - (unsigned int)i) : i;
}

static int ulps(float a, float b)
{
    double d = (double)ford(a) - (double)ford(b);
    return d < 0 ? (d < -1e9 ? 1000000000 : (int)-d) : (d > 1e9 ? 1000000000 : (int)d);
}

static __declspec(align(16)) unsigned char camraw[0x400];

static sCamera *NewCamera()
{
    memset(camraw, 0, sizeof(camraw));
    return (sCamera *)camraw;
}

// the quad depth of DrawBitmap (zNear * 1.0015f, stored to the vertex as a float)
static float QuadZ(float znear)
{
    volatile float z = znear * 1.0015f;
    return z;
}

struct Result { bool i1, i2, i3; double clip, dquad, dfar; int uq, uo; };

// I1-I3 for a projection (pz, po) of planes (zn, zf) and depth range [lo, hi]; reference (rq, ro) in double
static Result Evaluate(float pz, float po, float zn, float zf, double lo, double hi, double rq, double ro)
{
    Result r;
    float z = QuadZ(zn);
    r.clip = (double)pz * z + po - lo * z;        // the clip z above the range's near end (lo = 0: clip z)
    r.dquad = ((double)pz * z + po) / z;
    r.dfar = (double)pz + (double)po / zf;
    r.uq = ulps(pz, (float)rq);
    r.uo = ulps(po, (float)ro);
    r.i1 = r.clip > 0 && r.dquad < hi;
    r.i2 = r.dfar <= hi + FAR_ULPS * ULP1;
    r.i3 = r.uq <= REF_ULPS && r.uo <= REF_ULPS;
    return r;
}

// SetParameters' projection before commit 66a611bd as VS2022 (/arch:SSE2) compiled it: every step rounded to float
static void PreFix(float zfar, float znear, float &pz, float &po)
{
    volatile float num = zfar - znear * 0.0f;
    volatile float den = zfar - znear;
    volatile float q = num / den;
    volatile float om = 1.0f - q;
    volatile float o = om * zfar;
    pz = q;
    po = o;
}

static int nzn, nzf;
static float zns[40], zfs[40];

static void Grid()
{
    for (int i = 0; i <= 24; i++)
        zns[nzn++] = (float)(0.01 * pow(200.0, i / 24.0));
    zns[nzn++] = 0.0225f;
    zns[nzn++] = 0.03f;
    for (int j = 0; j <= 29; j++)
        zfs[nzf++] = (float)pow(20000.0, j / 29.0);
    zfs[nzf++] = 15.0f;
    zfs[nzf++] = 2200.0f;
}

static void Report(const char *what, float zn, float zf, const Result &r)
{
    char s[400];
    sprintf(s, "%s znear %.9g zfar %.9g: quad clip z %.6g, quad depth %.9g, far depth 1%+.3g, projZ %d ulp, "
            "projZOffset %d ulp from the double reference%s%s%s", what, zn, zf, r.clip, r.dquad, r.dfar - 1, r.uq, r.uo,
            r.i1 ? "" : " [I1]", r.i2 ? "" : " [I2]", r.i3 ? "" : " [I3]");
    check(r.i1 && r.i2 && r.i3, s);
}

static void t_setparameters()
{
    int n = 0;
    double minmargin = 1e30, maxfar = -1e30;
    for (int i = 0; i < nzn; i++)
        for (int j = 0; j < nzf; j++) {
            float zn = zns[i], zf = zfs[j];
            if (zf < 2 * zn)
                continue;
            sCamera *c = NewCamera();
            c->SetParameters(0, 0, 1, 1, zf, zn, 1.0f, 0.75f, 0, 0);
            double rq = (double)zf / ((double)zf - zn), ro = (1.0 - rq) * zf;
            Result r = Evaluate(c->projZ, c->projZOffset, zn, zf, 0, 1, rq, ro);
            Report("SetParameters", zn, zf, r);
            double margin = r.clip / ((double)QuadZ(zn) * (1 - zn / QuadZ(zn)) * zf / (zf - zn));
            if (margin < minmargin)
                minmargin = margin;
            if (r.dfar > maxfar)
                maxfar = r.dfar;
            n++;
        }
    printf("SetParameters: %d (znear, zfar) points; smallest quad clip z / its exact value %.6f, largest far depth 1%+.3g\n",
           n, minmargin, maxfar - 1);
    float zs[2][2] = { { 0.03f, 2200.0f }, { 0.0225f, 15.0f } };
    for (int k = 0; k < 2; k++) {
        sCamera *c = NewCamera();
        c->SetParameters(0, 0, 1, 1, zs[k][1], zs[k][0], 1.0f, 0.75f, 0, 0);
        float z = QuadZ(c->zNear);
        printf("  znear %g zfar %g: projZ %.9g projZOffset %.9g; quad z %.9g -> clip z %.6g, depth %.9g\n", zs[k][0],
               zs[k][1], c->projZ, c->projZOffset, z, (double)c->projZ * z + c->projZOffset,
               ((double)c->projZ * z + c->projZOffset) / z);
    }
}

static void t_setzrange()
{
    static const float ranges[][2] = { { -1, 1 }, { 0, 1 }, { -1, 0.5f }, { -0.5f, 0.8f } };
    int n = 0;
    for (int k = 0; k < 4; k++)
        for (int i = 0; i < nzn; i++)
            for (int j = 0; j < nzf; j++) {
                float zn = zns[i], zf = zfs[j];
                if (zf < 2 * zn)
                    continue;
                sCamera *c = NewCamera();
                c->SetParameters(0, 0, 1, 1, zf, zn, 1.0f, 0.75f, 0, 0);
                c->SetZRange(ranges[k][0], ranges[k][1]);
                double lo = (ranges[k][0] + 1.0) * 0.5, hi = (ranges[k][1] + 1.0) * 0.5;
                double rq = (hi * zf - zn * lo) / ((double)zf - zn), ro = (hi - rq) * zf;
                Result r = Evaluate(c->projZ, c->projZOffset, zn, zf, lo, hi, rq, ro);
                char what[80];
                sprintf(what, "SetZRange(%g, %g)", ranges[k][0], ranges[k][1]);
                Report(what, zn, zf, r);
                n++;
            }
    printf("SetZRange: %d (range, znear, zfar) points\n", n);
}

static void t_roundtrip()
{
    int n = 0;
    for (int i = 0; i < nzn; i += 4)
        for (int j = 0; j < nzf; j += 3) {
            float zn = zns[i], zf = zfs[j];
            if (zf < 2 * zn)
                continue;
            sCamera *c = NewCamera();
            c->SetParameters(0.1f, 0.0f, 0.9f, 1.0f, zf, zn, 0.8f, 0.6f, 0, 0);
            float w = (float)(c->viewportRight - c->viewportLeft), h = (float)(c->viewportBottom - c->viewportTop);
            float zz[3] = { QuadZ(zn), (float)sqrt((double)zn * zf), zf * 0.999f };
            for (int k = 0; k < 3; k++)
                for (int m = 0; m < 3; m++) {
                    float in[3] = { w * (0.1f + 0.4f * m), h * (0.9f - 0.35f * m), zz[k] }, p[3], back[2];
                    c->ViewportTo3D(p, in);
                    bool ok = c->ProjectToViewport(back, p);
                    char s[300];
                    sprintf(s, "round trip znear %g zfar %g: pixel (%g, %g) z %g -> (%g, %g, %g) -> %s (%g, %g)", zn, zf,
                            in[0], in[1], in[2], p[0], p[1], p[2], ok ? "visible" : "NOT visible", back[0], back[1]);
                    check(ok && fabs(back[0] - in[0]) <= 1e-4 * (w + 1) && fabs(back[1] - in[1]) <= 1e-4 * (h + 1), s);
                    n++;
                }
        }
    printf("ViewportTo3D / ProjectToViewport: %d round trips\n", n);
}

static void t_teeth()
{
    int n = 0, v1 = 0, v3 = 0;
    for (int i = 0; i < nzn; i++)
        for (int j = 0; j < nzf; j++) {
            float zn = zns[i], zf = zfs[j];
            if (zf < 2 * zn)
                continue;
            float pz, po;
            PreFix(zf, zn, pz, po);
            double rq = (double)zf / ((double)zf - zn), ro = (1.0 - rq) * zf;
            Result r = Evaluate(pz, po, zn, zf, 0, 1, rq, ro);
            v1 += !r.i1;
            v3 += !r.i3;
            n++;
        }
    float pz, po;
    PreFix(2200.0f, 0.03f, pz, po);
    Result r = Evaluate(pz, po, 0.03f, 2200.0f, 0, 1, 2200.0 / (2200.0 - (double)0.03f),
                        (1.0 - 2200.0 / (2200.0 - (double)0.03f)) * 2200.0);
    printf("teeth: the pre-fix float formula violates I1 at %d and I3 at %d of %d points; at znear 0.03 zfar 2200: "
           "projZ %.9g projZOffset %.9g, quad clip z %.6g (I1 %s)\n", v1, v3, n, pz, po, r.clip,
           r.i1 ? "holds" : "violated");
    check(!r.i1, "teeth: I1 rejects the pre-fix formula at znear 0.03 zfar 2200");
    check(v3 > n / 4, "teeth: I3 rejects the pre-fix formula on the grid");
}

static void Section(const char *name, void (*fn)())
{
    int c0 = checks, f0 = fails;
    fn();
    printf("  -> %s: %d checks, %d failed\n", name, checks - c0, fails - f0);
}

int main()
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    printf("x87 control word (CRT view) %08x\n", _controlfp(0, 0));
    Grid();
    Section("SetParameters I1-I3", t_setparameters);
    Section("SetZRange I1-I3", t_setzrange);
    Section("round trip I4", t_roundtrip);
    Section("teeth (pre-fix formula rejected)", t_teeth);
    printf("invariants: %d checks, %d failed\n", checks, fails);
    return fails;
}
