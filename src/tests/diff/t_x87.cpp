// t_x87.cpp - X3 round 4 (STAGE3C_WORKPLAN section 10): the x87 float chains of the x86 build, on x64.
//
// The VS2022 x86 build is /arch:SSE2, but a function returns its float in ST0, and the compiler goes on with that
// value on the x87 stack: `fastcos(a) * r + x` is call / fmul / fadd / fstp, rounded to float once, at the store,
// after 53-bit steps (_PC_53, Modernization/FloatState.h).  x64 rounds every step to float.  The fix
// (Modernization/X87Float.h): x87float, float on x86 (the source unchanged) and double on x64, where the same
// steps in double and the one conversion at the store give the x86 bits.  The tables here are the expression forms
// of the game sites (one table per form, the sites named), written as the sites write them, so that the same
// source line is compiled by both architectures and compared bit for bit by run_diff_x64.py (zero tolerance).
// R() stands for the game's float-returning callee (fastcos, cos, RandomFloat, GetImpulseFactor, ...): not
// inlined, so x86 has its result in ST0 as the game has; the unrounded returners (SphereOverlap, Gauss,
// SimRandExpX87, ScreenToMapX, CReplayReader::GetTime) are written as the game writes them too.
// Whether x86 takes the x87 stack or SSE for an expression is the compiler's choice at each place: every form here
// was checked to compile (x86, dumpbin /disasm of t_x87.obj) to the x87 chain of its game sites (call, fmul / fadd
// ..., fstp).  SdSplashWave::Action's whole line compiles to SSE here (in SH3Sound.act its first part is an x87
// chain), so it is the form mad: its x87 part, the rest SSE on both architectures.
// Built for run_diff_x64.py only (SH3DIFF_X87, exe_main.cpp): run_diff.py's VC7.1 / VS2022 x86 pair does not
// build it.
#include "diffrec.h"
#include "../../silenthunter_root/silenthunter3/src/Modernization/X87Float.h"

static __declspec(noinline) float R(const float* p) { return *p; }
// the unrounded returners: x86 leaves the result in ST0 unrounded, x64 returns the double
static __declspec(noinline) x87float RetMul(const float* p) { return (x87float)R(p) * p[1]; }                  // Gauss
static __declspec(noinline) x87float RetSub(const float* p) { return p[1] - (x87float)R(p); }                  // SimRandExpX87
static __declspec(noinline) x87float RetAdd(const float* p) { return (x87float)p[0] + p[1] - p[2]; }           // SphereOverlap
static __declspec(noinline) x87float RetMad(const float* p) { return (x87float)p[0] * p[1] + p[2]; }           // ScreenToMapX
static __declspec(noinline) float RetSubSub(const float* p) { return (float)(p[0] - ((x87float)p[1] - p[2])); } // GetTime

// edge values mixed into the inputs (one in eight): signed zeros, subnormals, the float limits, infinities
static const unsigned kEdgeBits[] = { 0x00000000u, 0x80000000u, 0x00000001u, 0x807fffffu, 0x00800000u, 0x7f7fffffu,
                                      0xff7fffffu, 0x7f800000u, 0xff800000u, 0x3f800000u, 0xbf800000u, 0x3f000000u,
                                      0x33800000u, 0x4b000000u, 0x4b800000u, 0x3f7fffffu, 0x3f800001u };

static float In(DrRng& r, int k)
{
    if ((r.u32() & 7) == 0)
        return dr_bits_f(kEdgeBits[r.u32() % (sizeof kEdgeBits / sizeof kEdgeBits[0])]);
    switch (k & 3) {
    case 0: return dr_logf(r, -8, 8);           // the game's magnitudes
    case 1: return dr_logf(r, -30, 30);
    case 2: return dr_logf(r, -126, 127);       // any float (products may leave float's range: x87 and double keep them)
    default: return dr_bits_f((r.u32() & 0x807fffffu) | (r.u32() % 255u) << 23);   // any finite float, random bits
    }
}

typedef void (*FormFn)(const float* p, float* out);
struct Form {
    const char* name;
    int nin;
    FormFn fn;
};

// the forms; the game sites of each in the comment
static void F_mad(const float* p, float* o) { *o = (float)((x87float)R(p) * p[1] + p[2]); }               // MenuUtils, DrawingObjects, SonarCtl, Hedgehog, SdSplashWave
static void F_add_mul(const float* p, float* o) { *o = (float)(p[2] + (x87float)R(p) * p[1]); }           // SunHalo, Rain
static void F_mul3(const float* p, float* o) { *o = (float)((x87float)R(p) * p[1] * p[2]); }              // SphericalToCartesian, Animate, Particles, OnHit, CSensorsCtl::Action, ComputeDeckGunAim, ImpulseOnSurface ft, ElevationFor
static void F_neg_mul3(const float* p, float* o) { *o = (float)-((p[1] + 1.0f) * (x87float)R(p) * p[2]); } // ImpulseOnSurface / ImpulseBetween j
static void F_sub_mul(const float* p, float* o) { *o = (float)((p[1] - (x87float)R(p)) * p[2]); }         // obj_Hydro::Update, GetObjectHeading
static void F_add1_mul(const float* p, float* o) { *o = (float)(((x87float)R(p) + 1.0f) * p[1]); }        // ReportTargetRange
static void F_div_mul(const float* p, float* o) { *o = (float)(p[1] / ((x87float)R(p) * p[2])); }         // wpn_Cannon::Init
static void F_sum_sub_mul(const float* p, float* o) { *o = (float)((p[1] + p[2]) - (x87float)R(p) * p[3]); } // Navigate, SolveTDC
static void F_mul_sub(const float* p, float* o) { *o = (float)((x87float)R(p) * p[1] - p[2]); }           // CGameSim::Action
static void F_sub_add(const float* p, float* o) { *o = (float)((x87float)R(p) - p[1] + p[2]); }           // CPageFore::Message
static void F_mul_div(const float* p, float* o) { *o = (float)((x87float)R(p) * p[1] / p[2]); }           // DetectContact, SpotKey
static void F_mul_pdiv(const float* p, float* o) { *o = (float)(p[2] * ((x87float)R(p) / p[1])); }        // CSensorsCtl::Detect
static void F_ret_mul(const float* p, float* o) { *o = (float)(RetMul(p) * p[2]); }                      // CSeaWaves::Gauss / Init
static void F_ret_sub(const float* p, float* o) { *o = (float)(RetSub(p) * p[2]); }                      // SimRandExpX87() * k
static void F_ret_add(const float* p, float* o) { *o = (float)RetAdd(p); }                                // SphereOverlap (the callers)
static void F_ret_add_sub(const float* p, float* o) { *o = (float)(p[3] - RetAdd(p)); }                  // SphereOverlap (SH3ZonesCtrl)
static void F_ret_subsub(const float* p, float* o) { *o = RetSubSub(p); }                                 // CReplayReader::GetTime

static const Form kForms[] = {
    { "mad", 3, F_mad }, { "add_mul", 3, F_add_mul }, { "mul3", 3, F_mul3 }, { "neg_mul3", 3, F_neg_mul3 },
    { "sub_mul", 3, F_sub_mul }, { "add1_mul", 2, F_add1_mul }, { "div_mul", 3, F_div_mul },
    { "sum_sub_mul", 4, F_sum_sub_mul }, { "mul_sub", 3, F_mul_sub }, { "sub_add", 3, F_sub_add },
    { "mul_div", 3, F_mul_div }, { "mul_pdiv", 3, F_mul_pdiv },
    { "ret_mul", 3, F_ret_mul }, { "ret_sub", 3, F_ret_sub }, { "ret_add", 3, F_ret_add },
    { "ret_add_sub", 4, F_ret_add_sub }, { "ret_subsub", 3, F_ret_subsub },
};

void RunX87(int n)
{
    DrRng r(0x87F10A7u);
    for (unsigned i = 0; i < sizeof kForms / sizeof kForms[0]; i++) {
        const Form& f = kForms[i];
        char name[64], cols[96];
        sprintf(name, "x87.%s", f.name);
        cols[0] = 0;
        for (int j = 0; j < f.nin; j++)
            sprintf(cols + strlen(cols), "F:p%d ", j);
        strcat(cols, "f:ret");
        DrTable t = dr_table(name, cols);
        for (int k = 0; k < n; k++) {
            float p[4];
            for (int j = 0; j < 4; j++)
                p[j] = In(r, k + j);
            dr_fpu_game();
            float v;
            f.fn(p, &v);
            for (int j = 0; j < f.nin; j++)
                dr_f(t, p[j]);
            dr_f(t, v);
        }
        dr_close(t);
    }
    {   // ScreenToMapX passed on as a double (CMapView::SetCursor -> Center(double, double))
        DrTable t = dr_table("x87.ret_mad_double", "F:x F:scale F:off d:ret");
        for (int k = 0; k < n; k++) {
            float p[3];
            for (int j = 0; j < 3; j++)
                p[j] = In(r, k + j);
            dr_fpu_game();
            double v = RetMad(p);
            dr_f(t, p[0]); dr_f(t, p[1]); dr_f(t, p[2]); dr_d(t, v);
        }
        dr_close(t);
    }
    {   // SimRandExpX87() * k < t (Scan, RunGroups, SimAIShipAttack): the compare
        DrTable t = dr_table("x87.ret_sub_less", "F:p0 F:p1 F:p2 F:p3 b:ret");
        for (int k = 0; k < n; k++) {
            float p[4];
            for (int j = 0; j < 4; j++)
                p[j] = In(r, k + j);
            dr_fpu_game();
            bool v = (float)(RetSub(p) * p[2]) < p[3];
            dr_f(t, p[0]); dr_f(t, p[1]); dr_f(t, p[2]); dr_f(t, p[3]); dr_b(t, v);
        }
        dr_close(t);
    }
}
