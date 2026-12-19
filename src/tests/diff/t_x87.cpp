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

// X3 round 5 (STAGE3C_WORKPLAN section 11): the virtual unrounded returners, x87float on x64, called through a base
// pointer the compiler cannot see through (as the game calls them: a vftable slot), with their bodies' last step as
// the game writes it, and their callers' chains as the game sites write them (the tables x87.v_*).  The functions
// themselves run on the real images in run_diff_x64.py's image cases (img_cases.x87_virtual_cases); CWaterObject::
// GetHeight (sh3.exe: no image case) and unit_Ship::GetLight (its scene lights) only here.
struct VSea { virtual x87float GetHeight(float x, float z) = 0; };                 // CWaterObject::GetHeight (slot 17)
struct VZone { virtual x87float GetHalfSize(int axis) = 0; };                     // CZone::GetHalfSize
struct VUnit {                                                                     // CSimUnit (slots 37, 38, 39)
    virtual x87float GetWetArea(float* dir, float lo, float hi) = 0;
    virtual x87float GetLight(float* dir) = 0;
    virtual x87float GetNoise() = 0;
};
struct VSeaImpl : VSea {
    float v, scale;
    virtual x87float GetHeight(float x, float z) { (void)x; (void)z; return (x87float)R(&v) * scale; }   // vertex y * ScaleY
};
struct VZoneImpl : VZone {
    float mn, mx;
    virtual x87float GetHalfSize(int axis) { if (axis < 3) return ((x87float)R(&mx) - mn) * 0.5f; return 0.0f; }
};
struct VUnitImpl : VUnit {
    float area, light, load;
    // CSimUnit::GetWetArea / GetLight (rounded: R) + the ship's part; unit_Ship::GetNoise: its load (rounded) + 1e-6
    virtual x87float GetWetArea(float* dir, float lo, float hi) { (void)lo; (void)hi; return (x87float)R(dir) + area; }
    virtual x87float GetLight(float* dir) { return (x87float)R(dir) + light; }
    virtual x87float GetNoise() { return (x87float)R(&load) + 1e-6f; }
};
static VSea* volatile g_vsea;
static VZone* volatile g_vzone;
static VUnit* volatile g_vunit;
static volatile bool g_vflag = true;     // the mast's object (CPeriscopeKeys::Action: obj ? .. : 0)
static __declspec(noinline) float FMin(float a, float b) { return a < b ? a : b; }                      // SimMin
static __declspec(noinline) float FClamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }  // SimClamp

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

// the virtual returners (X3 round 5): the returned value as a double, and the caller chains of the game sites
static void RunX87Virtual(int n, DrRng& r)
{
    VSeaImpl sea;
    VZoneImpl zone;
    VUnitImpl unit;
    g_vsea = &sea;
    g_vzone = &zone;
    g_vunit = &unit;
    DrTable ts = dr_table("x87.v_height", "F:v F:scale F:y F:k d:ret b:torpedo b:sensors f:periscope");
    DrTable tz = dr_table("x87.v_halfsize", "F:min F:max F:range F:aimy d:ret f:deckgun");
    DrTable tw = dr_table("x87.v_wetarea", "F:box F:area F:min d:ret f:vis");
    DrTable tl = dr_table("x87.v_light", "F:base F:light F:f F:pr d:ret f:aifight f:sensors");
    DrTable tn = dr_table("x87.v_noise", "F:load F:f F:pr d:ret f:aifight");
    for (int k = 0; k < n; k++) {
        float p[4];
        for (int j = 0; j < 4; j++)
            p[j] = In(r, k + j);
        dr_fpu_game();
        // CWaterObject::GetHeight: amun_Torpedo::Update's surface check, CSensorsCtl::UpdateSensorStates' mast
        // check, CPeriscopeKeys::Action's mark (* 4); the value passed on as a double
        sea.v = p[0];
        sea.scale = p[1];
        double hv = g_vsea->GetHeight(p[2], p[3]);
        bool torpedo = X87_STORED(p[2] - g_vsea->GetHeight(p[2], p[3])) >= 0;
        bool sensors = (float)(g_vsea->GetHeight(p[2], p[3]) * 10.0f) <= p[3];
        float periscope = (g_vflag ? (float)(g_vsea->GetHeight(p[2], p[3]) * 4.0f) : 0.0f) - p[3];
        dr_f(ts, p[0]); dr_f(ts, p[1]); dr_f(ts, p[2]); dr_f(ts, p[3]);
        dr_d(ts, hv); dr_b(ts, torpedo); dr_b(ts, sensors); dr_f(ts, periscope);
        // CBoxZone::GetHalfSize: ComputeDeckGunAim's aim height (AimDeckGunAtTarget1)
        zone.mn = p[0];
        zone.mx = p[1];
        double zv = g_vzone->GetHalfSize(1);
        float aim = (float)((x87float)g_vzone->GetHalfSize(1) * p[2] * 10.0f);     // (x86: fmul, fmul, fstp; then subss)
        float deckgun = p[3] - aim;
        dr_f(tz, p[0]); dr_f(tz, p[1]); dr_f(tz, p[2]); dr_f(tz, p[3]); dr_d(tz, zv); dr_f(tz, deckgun);
        // unit_Ship / unit_Submarine::GetWetArea: cmdr_AIFight::Detect's visible area
        unit.area = p[1];
        double wv = g_vunit->GetWetArea(&p[0], 0.0f, 1.0f);
        float vis = g_vunit->GetWetArea(&p[0], 0.0f, 1.0f) - p[2];
        dr_f(tw, p[0]); dr_f(tw, p[1]); dr_f(tw, p[2]); dr_d(tw, wv); dr_f(tw, vis);
        // unit_Ship::GetLight: cmdr_AIFight::Detect (SimMin(light * factor, 1) * pr), CSensorsCtl::Detect
        // (prob * (light / factor))
        unit.light = p[1];
        double lv = g_vunit->GetLight(&p[0]);
        float la = FMin(g_vunit->GetLight(&p[0]) * p[2], 1.0f) * p[3];
        float ls = (float)(p[3] * ((x87float)g_vunit->GetLight(&p[0]) / p[2]));
        dr_f(tl, p[0]); dr_f(tl, p[1]); dr_f(tl, p[2]); dr_f(tl, p[3]); dr_d(tl, lv); dr_f(tl, la); dr_f(tl, ls);
        // unit_Ship::GetNoise: cmdr_AIFight::Detect (SimClamp(noise * factor, 0, 1) * pr)
        unit.load = p[0];
        double nv = g_vunit->GetNoise();
        float na = FClamp(g_vunit->GetNoise() * p[1], 0.0f, 1.0f) * p[2];
        dr_f(tn, p[0]); dr_f(tn, p[1]); dr_f(tn, p[2]); dr_d(tn, nv); dr_f(tn, na);
    }
    dr_close(ts);
    dr_close(tz);
    dr_close(tw);
    dr_close(tl);
    dr_close(tn);
}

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
    RunX87Virtual(n, r);
}
