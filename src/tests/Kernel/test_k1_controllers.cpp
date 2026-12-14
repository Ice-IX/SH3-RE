// test_k1_controllers.cpp - hand tests of OUR rebuilt Kernel.dll for the key-framed controllers package
// K1 reviewed and fixed (docs/dll-rebuild/K1.md): sFloatController / sVectorController::ComputeValue
// (linear, step, Bezier), sFloatArrayController::ComputeValue and ::Reset (frame quantisation).
// Kernel.h client view, linked with our Kernel.lib, run next to our Kernel.dll (run_k1_tests.py).
// Expected values come from closed formulas (cubic Hermite, linear interpolation, the quantisation
// scale / offset / shorts computed exactly in double); no file, window or D3D device is created.
// Bit identity with the original is shown by emulation (K1.md), not here.
//
// Usage: test_k1_controllers.exe    exit status = number of failed checks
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

static bool dnear(double a, double b, double tol) { return fabs(a - b) <= tol; }

// cubic Hermite: p0 + m0 t + (3 (p1 - p0) - 2 m0 - m1) t^2 + (2 (p0 - p1) + m0 + m1) t^3
static double Hermite(double p0, double p1, double m0, double m1, double t)
{
    return p0 + m0 * t + (3 * (p1 - p0) - 2 * m0 - m1) * t * t + (2 * (p0 - p1) + m0 + m1) * t * t * t;
}

static void TestFloat()
{
    float v[4] = { 0.0f, 1.0f, 3.0f, 2.0f };
    float out = 0;
    sFloatController *c = new sFloatController((sRuntimeInstance **)0);
    c->keyCount = 4;
    c->keyValues = v;
    c->target = &out;

    // linear (flags 0)
    c->_unk_0x58 = 0;
    check(c->ComputeValue(1, 0.25f) && dnear(out, 1.5, 1e-6), "float linear: key 1, t 0.25");
    c->ComputeValue(2, 1.0f);
    check(out == 2.0f, "float linear: t 1 gives the next key");

    // step (flags 1): FixKernelControllers (stage 2, default on; no ini here) holds the key's value, the next
    // key's at t >= 1, and returns true (the original had no case: the target stayed untouched)
    c->_unk_0x58 = 1;
    out = 42.0f;
    check(c->ComputeValue(1, 0.5f) && out == 1.0f, "float step: holds key 1, returns true");
    check(c->ComputeValue(1, 1.0f) && out == 3.0f, "float step: t 1 gives the next key");

    // Bezier (flags 2) with the engine's default tangents
    c->_unk_0x58 = 2;
    bool ok = true;
    for (int key = 0; key < 3; key++)
        for (int i = 0; i <= 4; i++) {
            float t = i * 0.25f, m0, m1 = GetDefBezierTangents(v, 4, 1, key, &m0);
            c->ComputeValue(key, t);
            ok = ok && dnear(out, Hermite(v[key], v[key + 1], m0, m1, t), 2e-6);
        }
    check(ok, "float Bezier: cubic Hermite with GetDefBezierTangents' tangents");
    c->ComputeValue(1, 0.0f);
    check(out == 1.0f, "float Bezier: t 0 gives the key exactly");

    // Bezier with only two keys falls back to linear
    c->keyCount = 2;
    c->ComputeValue(0, 0.5f);
    check(out == 0.5f, "float Bezier with 2 keys: linear");
}

static void TestVector()
{
    float v[4][3] = { { 0, 1, -1 }, { 1, 3, 0 }, { 3, -2, 2 }, { 2, 0, 5 } };
    float out[3] = { 0, 0, 0 };
    sVectorController *c = new sVectorController((sRuntimeInstance **)0);
    c->keyCount = 4;
    c->keyValues = &v[0][0];
    c->target = out;

    c->_unk_0x58 = 0;
    c->ComputeValue(1, 0.5f);
    check(out[0] == 2.0f && out[1] == 0.5f && out[2] == 1.0f, "vector linear: key 1, t 0.5");

    c->_unk_0x58 = 2;
    bool ok = true;
    for (int key = 0; key < 3; key++)
        for (int i = 0; i <= 4; i++) {
            float t = i * 0.25f;
            c->ComputeValue(key, t);
            for (int k = 0; k < 3; k++) {
                float m0, m1 = GetDefBezierTangents(&v[0][0] + k, 4, 3, key, &m0);
                ok = ok && dnear(out[k], Hermite(v[key][k], v[key + 1][k], m0, m1, t), 4e-6);
            }
        }
    check(ok, "vector Bezier: per component cubic Hermite (stride 3 tangents)");
}

// one sFloatArrayController over caller-owned frames (never destroyed)
struct FA
{
    sFloatArrayController *c;
    short buf[2 * (4 + 8)];          // frames of width + 4 shorts: float scale, float offset, width shorts
    int width;
    unsigned short keys[2];
    float target[16];
};

static short *Fr(FA &f, int k) { return f.buf + k * (f.width + 4); }

static void MakeFA(FA &f, int width, unsigned char *mask, int flags)
{
    memset(&f, 0, sizeof(f));
    f.c = new sFloatArrayController((sRuntimeInstance **)0);
    f.c->keyCount = 2;
    f.c->keyValues = (float *)f.keys;
    f.c->target = f.target;
    f.c->_unk_0x58 = (unsigned char)flags;
    f.width = width;
    f.c->_unk_0x5c[0] = (int)f.buf;
    f.c->_unk_0x5c[1] = (int)mask;
    f.c->_unk_0x5c[2] = width;
    f.c->_unk_0x5c[3] = 2;
}

static float &FScale(FA &f, int k) { return *(float *)&Fr(f, k)[0]; }
static float &FOff(FA &f, int k) { return *(float *)&Fr(f, k)[2]; }

// Reset's quantisation of the values vals[0..n-1], exactly: scale = (hi - lo) * float(1/65534) rounded
// to float, mid = (hi + lo) / 2, inv = float(1 / scale), short = trunc((v - mid) * inv)
static bool QuantOK(FA &f, const float *vals, int n, const char *what)
{
    float lo = vals[0], hi = vals[0];
    for (int i = 0; i < n; i++) {
        lo = vals[i] < lo ? vals[i] : lo;
        hi = vals[i] > hi ? vals[i] : hi;
    }
    float scale = (float)(((double)hi - lo) * (double)(1.0f / 65534.0f));
    float mid = (float)(((double)hi + lo) * 0.5);
    float inv = (float)(1.0 / (double)scale);
    bool ok = FScale(f, 1) == scale && FOff(f, 1) == mid;
    bool off1 = false;
    for (int i = 0; i < n; i++) {
        short want = (short)(int)(((double)vals[i] - mid) * inv), got = Fr(f, 1)[4 + i];
#if defined(_MSC_VER) && _MSC_VER < 1400
        // VC7.1 only: FaInvScale's float result stays unrounded in st(0), so a short can be 1 off; 1.4b stores
        // inv as a float first (Kernel.dll 0x10005b97), as the VS2022 build does (exact there).
        if (got != want && (got == want + 1 || got == want - 1)) {
            off1 = true;
            continue;
        }
#endif
        ok = ok && got == want;
    }
    if (ok && off1)
        printf("  known (VC7.1): %s: a short 1 off (inv not rounded to float)\n", what);
    check(ok, what);
    return ok;
}

static void TestFloatArray()
{
    // ComputeValue, no mask, linear: target[n] = (d1 s1 - d0 s0) t + d0 s0 + lerp(off0, off1, t)
    FA f;
    MakeFA(f, 3, 0, 0);
    f.keys[0] = 0;
    f.keys[1] = 1;
    FScale(f, 0) = 0.5f; FOff(f, 0) = 1.0f;
    FScale(f, 1) = 0.25f; FOff(f, 1) = -1.0f;
    short d0[3] = { 2, -4, 100 }, d1[3] = { 8, 4, -100 };
    memcpy(&Fr(f, 0)[4], d0, sizeof(d0));
    memcpy(&Fr(f, 1)[4], d1, sizeof(d1));
    f.c->_unk_0x48 = -1;
    bool ok = f.c->ComputeValue(0, 0.5f);
    for (int n = 0; n < 3; n++) {
        double a = d0[n] * 0.5, b = d1[n] * 0.25;
        ok = ok && dnear(f.target[n], (b - a) * 0.5 + a + 0.0, 1e-5);
    }
    check(ok, "float array linear: interpolated frames plus interpolated offset");

    // step (flags 1): frame of the key, its own offset; skipped when the key did not change
    f.c->_unk_0x58 = 1;
    f.c->ComputeValue(0, 0.75f);
    check(f.target[0] == 2.0f && f.target[1] == -1.0f && f.target[2] == 51.0f, "float array step");
    f.c->_unk_0x48 = 0;
    f.target[0] = 9.0f;
    check(!f.c->ComputeValue(0, 0.75f) && f.target[0] == 9.0f, "float array step: same key, false, no write");

    // mask: bits of the mask select the target floats (8 per byte)
    unsigned char mask[2] = { 0x05, 0x01 };     // floats 0, 2 and 8
    FA g;
    MakeFA(g, 3, mask, 1);
    g.keys[0] = 1;
    g.keys[1] = 0;
    FScale(g, 1) = 2.0f; FOff(g, 1) = 0.5f;
    short dm[3] = { 1, 2, 3 };
    memcpy(&Fr(g, 1)[4], dm, sizeof(dm));
    g.c->_unk_0x48 = -1;
    for (int i = 0; i < 16; i++)
        g.target[i] = -7.0f;
    g.c->ComputeValue(0, 0.0f);
    check(g.target[0] == 2.5f && g.target[2] == 4.5f && g.target[8] == 6.5f && g.target[1] == -7.0f &&
          g.target[3] == -7.0f && g.target[9] == -7.0f, "float array mask: selected floats only");

    // Reset with flags 0x80, no mask: key 0's frame (frame 1 here) is re-quantised from the target
    FA r;
    MakeFA(r, 5, 0, 0x80);
    r.keys[0] = 1;
    r.keys[1] = 0;
    float vals[5] = { 1.0f, -3.0f, 2.5f, 0.123f, 4.0f };
    memcpy(r.target, vals, sizeof(vals));
    r.c->Reset();
    QuantOK(r, vals, 5, "float array Reset: scale, offset and shorts (no mask)");
    check(r.c->_unk_0x48 == -1 && r.c->running, "float array Reset: key controller reset");

    // Reset with a mask: only the selected floats count and are quantised, in mask order
    unsigned char mask2[2] = { 0x15, 0x00 };   // floats 0, 2, 4
    FA q;
    MakeFA(q, 3, mask2, 0x80);
    q.keys[0] = 1;
    float t2[8] = { 0.5f, 100.0f, -1.25f, -100.0f, 3.0f, 0, 0, 0 };
    memcpy(q.target, t2, sizeof(t2));
    q.c->Reset();
    float sel[3] = { 0.5f, -1.25f, 3.0f };
    QuantOK(q, sel, 3, "float array Reset: masked floats only");

    // Reset without flag 0x80 leaves the frames alone
    FA s;
    MakeFA(s, 2, 0, 0);
    s.keys[0] = 1;
    FScale(s, 1) = 1.0f;
    Fr(s, 1)[4] = 7;
    s.target[0] = 5.0f;
    s.c->Reset();
    check(FScale(s, 1) == 1.0f && Fr(s, 1)[4] == 7, "float array Reset without 0x80: frames unchanged");
}

int main()
{
    TestFloat();
    TestVector();
    TestFloatArray();
    printf("test_k1_controllers: %d checks, %d failed\n", checks, fails);
    return fails;
}
