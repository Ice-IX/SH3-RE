// drv_motion.cpp - the SH3Sim motion steps of the differential-function harness (STAGE3A_WORKPLAN "6.3b results",
// x_motion.py).  Built once by VS2022 (drvcore.h), run against the VC7.1 and the VS2022 build of SH3Sim.act.
//
// usage: drv_motion <image dir> <syms.txt> <out dir> <steps>
//
// The units are zeroed byte buffers at their real sizes with the members at the header offsets (Sim/SimUnit.h,
// Sim/Hydro.h, SH3Sim/Submarine.cpp, Sim/Torpedo.h, Sim/Amun.h) and the image's own vftable at +0, set up as the
// Init members would (obj_Hydro::Init, unit_Ship::Init, SShip300::Init, SAirWing::Attach, unit_Submarine::Init,
// amun_Torpedo::Init: the same formulas, computed here once, so both builds start from the same bits).  Orders go
// through the units' virtual entry points (Message 0 rudder, OrderPropeller, OrderDepth); each step
// is the virtual Update (slot 23): obj_Hydro::Update -> CSimUnitBase::Update -> ComputeForces (obj_Hydro / unit_Ship /
// unit_Submarine: hydro forces, UpdateEngines, SAirWing::Act rudders and planes, tanks, depth keeping) -> the
// integrator -> ToTarget -> FromScene into the game record; amun_Torpedo::Update for the torpedo.
//
// The engine objects are the driver's: a CGameSim (+0xC4 scene -> +0x2240 world root with the floating origin,
// +0x2A8 the sea with slot 17 Height = this driver's analytic sea, +0x2D0 the sea grid read by _SimMan::WaveHeight
// (65 x 65 vertices, refreshed every step from a travelling two-component sine of the driver's own clock),
// +0x36C..+0x374 its scales, +0x818 no hit manager), a _SimMan (s_pSimMan) and the wave grid's vertical speeds
// (s_aWaves).  The sea is "flat" (all zero) or "waves" (1 m and 0.6 m components, 100 m / 75 m, periods from the
// deep-water dispersion).  The x87 control word is DoFrame's (_PC_64) before every call.
#include "drvcore.h"
#include <math.h>

static float g_zero = 0.0f, g_one = 1.0f;
static double g_time = 0.0;         // the sea's clock (s)
static int g_waves = 0;
static const double kPi = 3.14159265358979323846;
static const double kTile = 300.0;  // WaveHeight's tile: m_pGame+0x36C x 30 m (0x36C = 10)

struct WaveC { double a, kx, kz, w; };   // amplitude (m), wave numbers along x / z (per tile), angular frequency
static const WaveC kWaves[2] = { { 1.0, 3, 0, 0.0 }, { 0.6, 2, 3, 0.0 } };

static double WaveW(const WaveC &c)
{
    double k = 2 * kPi * sqrt(c.kx * c.kx + c.kz * c.kz) / kTile;
    return sqrt(9.81 * k);
}

// the analytic sea (metres): height and vertical speed at (x, z)
static double SeaM(double x, double z, double *vy)
{
    double h = 0, v = 0;
    if (g_waves)
        for (int i = 0; i < 2; i++) {
            double ph = 2 * kPi * (kWaves[i].kx * x + kWaves[i].kz * z) / kTile - WaveW(kWaves[i]) * g_time;
            h += kWaves[i].a * sin(ph);
            v -= kWaves[i].a * WaveW(kWaves[i]) * cos(ph);
        }
    if (vy)
        *vy = v;
    return h;
}

// CGameSim + 0x2A8, slot 17: the water height at (x, z) in scene units (the torpedo's and the propellers' check)
static float __fastcall SeaHeight(void *self, void *edx, float x, float z)
{
    (void)self; (void)edx;
    return (float)(SeaM(x * 10.0, z * 10.0, 0) * 0.1);
}
static void __fastcall SeaTrap(void *self, void *edx)
{
    (void)self; (void)edx;
    printf("drv_motion: unexpected call of a sea slot\n");
    fflush(stdout);
    exit(5);
}
static void *g_seaVtbl[18];

// ---------------------------------------------------------------- memory
static unsigned char *Alloc(size_t n)
{
    unsigned char *p = (unsigned char *)_aligned_malloc(n + 64, 16);
    memset(p, 0, n + 64);
    return p;
}
#define F(p, o) (*(float *)((unsigned char *)(p) + (o)))
#define D(p, o) (*(double *)((unsigned char *)(p) + (o)))
#define I(p, o) (*(int *)((unsigned char *)(p) + (o)))
#define P(p, o) (*(void **)((unsigned char *)(p) + (o)))
#define B(p, o) (*(unsigned char *)((unsigned char *)(p) + (o)))

// the engine objects
static unsigned char *g_game, *g_world, *g_simman, *g_seaObj;
static float *g_grid;               // 65 x 65 x 3
static float *g_aWaves;             // the image's s_aWaves (65 x 65)

static void SeaGrid()
{
    // vertex (ix, iz) sits at x = (n + ix / 64 - 0.5) tiles (WaveHeight's index); the tile is periodic.  The same
    // sea as SeaM, separated: sin(a + b) with a of ix and b of iz and the time (fewer sines per step)
    static double sa[2][65], ca[2][65];
    static int init = 0;
    if (!init) {
        for (int c = 0; c < 2; c++)
            for (int ix = 0; ix < 65; ix++) {
                double a = 2 * kPi * kWaves[c].kx * (ix / 64.0 - 0.5);
                sa[c][ix] = sin(a);
                ca[c][ix] = cos(a);
            }
        init = 1;
    }
    for (int iz = 0; iz < 65; iz++) {
        double sb[2], cb[2], am[2], aw[2];
        for (int c = 0; c < 2; c++) {
            double b = 2 * kPi * kWaves[c].kz * (iz / 64.0 - 0.5) - WaveW(kWaves[c]) * g_time;
            sb[c] = sin(b);
            cb[c] = cos(b);
            am[c] = g_waves ? kWaves[c].a : 0.0;
            aw[c] = am[c] * WaveW(kWaves[c]);
        }
        for (int ix = 0; ix < 65; ix++) {
            double h = 0, vy = 0;
            for (int c = 0; c < 2; c++) {
                h += am[c] * (sa[c][ix] * cb[c] + ca[c][ix] * sb[c]);
                vy -= aw[c] * (ca[c][ix] * cb[c] - sa[c][ix] * sb[c]);
            }
            g_grid[(iz * 65 + ix) * 3 + 1] = (float)h;      // x 0x370 (0.2) x amplitude (0.5) x 10 = metres
            if (g_aWaves)
                g_aWaves[iz * 65 + ix] = (float)vy;
        }
    }
}

static void SetupEngine()
{
    for (int i = 0; i < 18; i++)
        g_seaVtbl[i] = (void *)SeaTrap;
    g_seaVtbl[17] = (void *)SeaHeight;
    g_game = Alloc(0x1000);
    unsigned char *scene = Alloc(0x2250);
    g_world = Alloc(0xC0);
    P(g_game, 0xC4) = scene;
    P(scene, 0x2240) = g_world;
    F(g_world, 0x5C) = 1234.5f;        // the floating origin (scene units): world root local.t
    F(g_world, 0x60) = 0.0f;
    F(g_world, 0x64) = -2345.25f;
    P(g_game, 0x2A8) = g_seaVtbl;
    g_seaObj = Alloc(0x40);
    g_grid = (float *)Alloc(65 * 65 * 12);
    P(g_seaObj, 0x38) = g_grid;
    P(g_game, 0x2D0) = g_seaObj;
    F(g_game, 0x36C) = 10.0f;
    F(g_game, 0x370) = 0.2f;
    F(g_game, 0x374) = 10.0f;
    P(g_game, 0x818) = 0;              // no hit manager
    g_simman = Alloc(0xE00);
    P(g_simman, 0x48) = g_game;
    F(g_simman, 0xDB8) = 1.0f;         // m_fWaves
    *(void **)DrvGlobal("SH3Sim!?s_pSimMan@CSimController@@2PAV_SimMan@@A", 4) = g_simman;
    *(float *)DrvGlobal("SH3Sim!?g_fWavesAmplitude@@3MA", 4) = 0.5f;     // Data/Cfg/Sim.cfg [Mech]
    *(float *)DrvGlobal("SH3Sim!?g_fWavesAttenuation@@3MA", 4) = 0.03f;
    g_aWaves = (float *)DrvGlobal("SH3Sim!s_aWaves", 65 * 65 * 4);
}

// ---------------------------------------------------------------- calls (virtual slots, thiscall as fastcall)
typedef void (__fastcall *FnUpdate)(void *, void *, float);
typedef int (__fastcall *FnMsg)(void *, void *, int, unsigned, unsigned);
typedef int (__fastcall *FnVf41)(void *, void *, float, int);
typedef void (__fastcall *FnVf43)(void *, void *, float, int);
static void *Slot(void *obj, int k) { return (*(void ***)obj)[k]; }

static unsigned g_fault;
static void Guard(void (*fn)(void *, float), void *obj, float a)
{
    __try {
        fn(obj, a);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_fault = GetExceptionCode();
        DrvFpu();
    }
}
static void CallUpdate(void *obj, float dt) { DrvFpu(); ((FnUpdate)Slot(obj, 23))(obj, 0, dt); }
static void CallRudder(void *obj, float a)
{
    unsigned u;
    memcpy(&u, &a, 4);
    DrvFpu();
    ((FnMsg)Slot(obj, 3))(obj, 0, 0, u, 0);
}
static void CallOrder(void *obj, float o) { DrvFpu(); ((FnVf41)Slot(obj, 41))(obj, 0, o, -1); }
static float g_dive;   // the second argument of OrderDepth
static void CallDepth(void *obj, float d) { DrvFpu(); ((FnVf43)Slot(obj, 43))(obj, 0, d, g_dive != 0); }

// ---------------------------------------------------------------- the units
struct Spec {
    const char *name;
    int kind;               // 0 hydro body, 1 ship, 2 submarine, 3 torpedo
    int waves;
    float speed;            // start speed (kn)
    float order;            // propeller order (-1..1; 0: none)
    float rudder;           // rudder order (deg)
    int steady;             // shafts start at the ordered rate
    float depth0, depth1;   // submarine: start keel depth (m, 0 surfaced) and the ordered depth (0 none); torpedo: start / run depth (m)
    int fast;               // OrderDepth's fast dive
    float gyro;             // torpedo: the gyro angle (deg)
    float heave, roll;      // hydro body: start offset (m) above the waterline, roll (deg)
};

static void Ident(float *m) { memset(m, 0, 36); m[0] = m[4] = m[8] = 1.0f; }

// obj_Hydro::Init's start (Hydro.cpp) on a box hull: length, beam, gc height, fr ratio, surfaced displacement
// (t) and draught, submerged draught, (sub: the submerged displacement), the n hydro points
static void HydroInit(unsigned char *u, void *vt, float len, float beam, float gch, float frr, float disp_t,
                      float dr0, float dr1, float disp1_t, int npts, float drag_lr, float drag_ud, float drag_fr)
{
    P(u, 0) = vt;
    P(u, 0x2C) = Alloc(0xC0);           // the target sObject
    Ident(&F(P(u, 0x2C), 0x38));
    P(u, 0x44) = u;
    P(u, 0x48) = g_game;
    P(u, 0x4C) = 0;                     // no GameplaySettings: the realism switches' branches are skipped
    B(u, 0x50) = 1;                     // master
    Ident(&F(u, 0x8C));
    P(u, 0x130) = Alloc(0x100);         // the game record (SSimPos; [30] heading, [31] speed kn)
    F(u, 0x180) = gch;
    F(u, 0x184) = frr;
    F(u, 0x188) = len;
    F(u, 0x18C) = beam;
    B(u, 0x190) = 1;
    float mass = disp_t * 1016.047f;
    F(u, 0x17C) = mass;
    F(u, 0x58) = 1.0f / mass;
    // m_Coef[2] at +0x194: displacement (kg), draught (m), drag LR / UD / FR (x mass)
    F(u, 0x194) = mass;
    F(u, 0x198) = dr0;
    F(u, 0x19C) = drag_lr * mass;
    F(u, 0x1A0) = drag_ud * mass;
    F(u, 0x1A4) = drag_fr * mass;
    F(u, 0x1A8) = disp1_t > 0 ? disp1_t * 1016.047f : mass / dr0 * dr1;
    F(u, 0x1AC) = dr1;
    F(u, 0x1B0) = drag_lr * mass;
    F(u, 0x1B4) = drag_ud * mass;
    F(u, 0x1B8) = drag_fr * mass;
    // the box (SetBox) and the inverse inertia of a solid box
    float box[6] = { -beam * 0.5f, -gch, -len * 0.5f, beam * 0.5f, -gch + dr1, len * 0.5f };
    for (int i = 0; i < 3; i++) {
        F(u, 0x10C + 4 * i) = box[i];
        F(u, 0x118 + 4 * i) = box[3 + i];
        F(u, 0x124 + 4 * i) = box[3 + i] - box[i];
    }
    float s0 = F(u, 0x124), s1 = F(u, 0x128), s2 = F(u, 0x12C);
    memset(&F(u, 0x5C), 0, 36);
    F(u, 0x5C) = 12.0f / (s1 * s1 + s2 * s2);
    F(u, 0x5C + 16) = 12.0f / (s0 * s0 + s2 * s2);
    F(u, 0x5C + 32) = 12.0f / (s0 * s0 + s1 * s1);
    F(u, 0x8C + 0x28) = gch - dr0;      // m_Frame.t[1]: put on the water
    // the hydro points (HYD_PT: 5 floats each at +0x1CC)
    I(u, 0x294) = npts;
    float *q0 = &F(u, 0x1CC);
    if (npts == 1) {
        q0[0] = dr1;
        q0[1] = 0;
        q0[3] = 0;
        q0[2] = dr1 * 0.5f - gch;
        q0[4] = 1.0f;
    } else {
        float w = 1.0f / npts;
        for (int i = 0; i < npts; i++) {
            float *q = q0 + 5 * i;
            float f = 1.0f - (float)((i & 1) + i + 1) / ((npts - 2) / 2 + 2);
            q[0] = dr1;
            q[1] = i == 0 || i == npts - 1 ? 0 : ((i & 1) ? -beam : beam) * 0.25f;
            q[2] = dr1 * 0.5f - gch;
            q[3] = (f < 0 ? frr : 1.0f - frr) * f * len;
            q[4] = f > 0 ? w * frr * 2 : (f < 0 ? (1.0f - frr) * w * 2 : w);
        }
    }
}

// a fake attached part: CSimAttached / CSimRotLink with its damage value, axes and target
static unsigned char *Part(int a, int b, float *wpos)
{
    unsigned char *p = Alloc(0xC0);
    P(p, 0xA4) = &g_zero;
    P(p, 0xA8) = &g_one;
    I(p, 0xAC) = a;
    I(p, 0xB0) = b;
    if (wpos) {
        unsigned char *o = Alloc(0xC0);
        Ident(&F(o, 0x38));
        Ident(&F(o, 0x6C));
        F(o, 0x90) = wpos[0];
        F(o, 0x94) = wpos[1];
        F(o, 0x98) = wpos[2];
        P(p, 0x2C) = o;
    }
    return p;
}

// SShip300::Init on the engine record at e: hp, rpm, kn -> W, rad/s, m/s and C = P / ((v + 1) v^2)
static void EngineInit(unsigned char *e, float hp, float rpm, float kn, int nprops)
{
    float power = hp * 746.0f;
    F(e, 0x10) = power;
    F(e, 0x14) = rpm * 0.10471975f;
    float v = kn * 0.51499933f;
    F(e, 0x18) = v;
    F(e, 0x1C) = power / (((v < 0 ? -v : v) + 1) * v * v);
    P(e, 0x08) = Alloc(4 * nprops);
    float **dmg = (float **)Alloc(4 * nprops);
    for (int i = 0; i < nprops; i++)
        dmg[i] = &g_zero;
    P(e, 0x0C) = dmg;
    P(e, 0x00) = &g_one;               // running
    P(e, 0x04) = &g_zero;              // no damage
}

// unit_Ship::Init's rest: rudder (SAirWing at +0x2D4), the engine (+0x300), the propellers (+0x320)
static void ShipInit(unsigned char *u, float hp, float rpm, float kn, int nprops)
{
    float mass = F(u, 0x17C), len = F(u, 0x188), gch = F(u, 0x180), dr0 = F(u, 0x198);
    unsigned char *w = u + 0x2D4;
    P(w, 0) = Part(0, 2, 0);
    F(w, 0x08) = 0;
    F(w, 0x0C) = dr0 * 0.5f - gch;
    F(w, 0x10) = -len * 0.45f;
    F(w, 0x14) = 0.03f * mass;          // drag (SAirWing::Attach: x mass)
    F(w, 0x18) = 0.05f;                 // prop_fact
    F(w, 0x28) = 1.0f;                  // cos of the angle
    EngineInit(u + 0x300, hp, rpm, kn, nprops);
    F(u, 0x1A4) = F(u, 0x1B8) = F(u, 0x31C);    // the hull's FR drag = the engine's C
    unsigned char *recs = Alloc(0x20 * nprops);
    for (int i = 0; i < nprops; i++) {
        unsigned char *r = recs + 0x20 * i;
        P(r, 0x04) = u + 0x300;
        float wp[3] = { nprops > 1 ? (i ? 0.25f : -0.25f) : 0.0f, -0.5f, -len * 0.045f };
        P(r, 0x10) = Part(i ? 0 : 1, i ? 1 : 0, wp);
    }
    P(u, 0x320) = recs;
    I(u, 0x324) = nprops;
    F(u, 0x33C) = 2238000.0f;
}

// unit_Submarine::Init's rest (Submarine.cpp): fuel, the electric engine, battery, planes, the tanks and their
// flooding parts, compressed air, crush depth, pump, compressor
static void SubInit(unsigned char *u, float ehp, float erpm, float ekn)
{
    float mass = F(u, 0x17C), len = F(u, 0x188), frr = F(u, 0x184);
    float c0 = F(u, 0x194), c1 = F(u, 0x1A8), dr1 = F(u, 0x1AC);
    F(u, 0x348) = 1.0f;
    F(u, 0x34C) = 1.5f + dr1;
    F(u, 0x350) = 600.0f;
    F(u, 0x354) = 2.0f;
    float cd = F(u, 0x31C);
    double v = 10.0f * 0.51499933f, d = 8500.0f * 1853.9948f;
    D(u, 0x360) = D(u, 0x358) = (((v < 0 ? -v : v) + 1) * cd * v) * d;
    P(u, 0x36C) = &g_zero;
    EngineInit(u + 0x370, ehp, erpm, ekn, I(u, 0x324));
    F(u, 0x1B8) = F(u, 0x38C);          // submerged FR drag = the motors' C
    F(u, 0x384) = (float)pow(F(u, 0x380) / F(u, 0x310), 1.0f / 3) * F(u, 0x314);
    double bv = 4.0f * 0.51499933f, bd = 80.0f * 1853.9948f;
    float pe = (float)(bv * (((bv < 0 ? -bv : bv) + 1) * F(u, 0x38C) * bv));
    D(u, 0x3A0) = D(u, 0x398) = ((float)pow(pe / F(u, 0x380), 1.0f / 3) + 1) * pe / bv * bd;
    P(u, 0x3AC) = &g_zero;
    P(u, 0x3B0) = &g_zero;
    for (int k = 0; k < 2; k++) {       // the diveplanes (SAirWing at +0x3BC, +0x3E8)
        unsigned char *w = u + 0x3BC + 0x2C * k;
        P(w, 0) = Part(1, 2, 0);
        F(w, 0x10) = (k ? -0.45f : 0.4f) * len;
        F(w, 0x0C) = -1.0f;
        F(w, 0x14) = 0.005f * mass;
        F(w, 0x18) = k ? 0.05f : 0.0f;
        F(w, 0x28) = 1.0f;
    }
    // tanks: main ballast +0x41C, dive +0x430, trims +0x444 / +0x458 (volume, rate, level, order, blowing)
    F(u, 0x420) = 10000.0f;
    F(u, 0x434) = 1000.0f;
    F(u, 0x448) = 20.0f;
    F(u, 0x45C) = 20.0f;
    float *e = (float *)Alloc(4 * 20);
    I(u, 0x29C) = 4;
    P(u, 0x298) = e;
    e[3] = 0.1f;
    *(float **)(e + 4) = &F(u, 0x438);
    float h = (c1 - c0) * 0.1f;
    F(u, 0x43C) = 0.5f;
    F(u, 0x438) = 0.5f;
    F(u, 0x430) = h;
    mass -= h * 0.5f;
    for (int j = 0; j < 2; j++) {
        float *t = e + 5 * (1 + j);
        float f = (j ? 1.0f - frr : frr) * 0.1f;
        t[3] = f;
        t[2] = ((float)j - frr) * len * 0.4f;
        *(float **)(t + 4) = &F(u, 0x44C + j * 20);
        F(u, 0x450 + j * 20) = 0.5f;
        F(u, 0x44C + j * 20) = 0.5f;
        F(u, 0x444 + j * 20) = (c1 - c0) * f;
        mass -= F(u, 0x444 + j * 20) * 0.5f;
    }
    float *t = e + 15;
    t[3] = 1.0f;
    *(float **)(t + 4) = &F(u, 0x424);
    F(u, 0x41C) = c1 - c0;
    F(u, 0x17C) = mass;
    F(u, 0x47C) = 205.0f;
    F(u, 0x480) = 205.0f;
    F(u, 0x478) = F(u, 0x41C) / (205.0f / (80.0f * 0.09677637f + 1) - 1);
    F(u, 0x484) = 100.0f;
    P(u, 0x46C) = &g_zero;
    F(u, 0x470) = 180.0f * 0.09677637f + 1;
    F(u, 0x474) = 25.0f;
    P(u, 0x488) = &g_zero;
    F(u, 0x48C) = 205.0f;
    F(u, 0x490) = 1.0f / 6;
}

static void StartSpeed(unsigned char *u, float kn)
{
    float mass = 1.0f / F(u, 0x58);
    F(u, 0xC0 + 8) = kn * mass * 0.51499933f;      // m_vP (identity rotation: along z)
    F(u, 0xF4 + 8) = F(u, 0xC8) * F(u, 0x58);
}

// ---------------------------------------------------------------- the run of one case
struct Col { const char *name; char kind; unsigned off; void *base; };

static bool IsSys(const char *n)
{
    static const char *k[] = { "thrust", "rudder", "shaft", "air", "ballast", "divetank", "trim", "drain",
                               "fuel", "plane", "ordered_depth", "switch_timer", "battery", "mode", "blow" };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++)
        if (!strncmp(n, k[i], strlen(k[i])))
            return true;
    return false;
}

static DrTable OpenTable(const Spec &s, const char *tag, const char *suffix, std::vector<Col> &cols, int sys,
                         bool engine)
{
    char name[160], spec[4096];
    sprintf(name, "sim.%s%s (dt %s)", s.name, suffix, tag);
    strcpy(spec, "I:step");
    for (size_t i = 0; i < cols.size(); i++)
        if (IsSys(cols[i].name) == (sys != 0))
            sprintf(spec + strlen(spec), " %c:%s", strchr("fdib", cols[i].kind) ? cols[i].kind : 'f', cols[i].name);
    if (engine)
        strcat(spec, " i:engine");     // the discrete: which engine drives the first propeller (0 diesel / 1 motors)
    strcat(spec, " u:fault");
    return dr_table(name, spec);
}

static void WriteRow(DrTable &t, int k, std::vector<Col> &cols, int sys, unsigned char *u, bool engine)
{
    dr_i(t, k);
    for (size_t i = 0; i < cols.size(); i++) {
        if (IsSys(cols[i].name) != (sys != 0))
            continue;
        unsigned char *p = (unsigned char *)cols[i].base + cols[i].off;
        switch (cols[i].kind) {
        case 'f': dr_f(t, *(float *)p); break;
        case 'd': dr_d(t, *(double *)p); break;
        case 'o': dr_f(t, (float)(*(double *)p - 12345.0)); break;
        case 'O': dr_f(t, (float)(*(double *)p + 23452.5)); break;
        case 'F': dr_f(t, (float)*(double *)p); break;
        case 's': dr_f(t, (float)sin(*(float *)p * (kPi / 180))); break;
        case 'c': dr_f(t, (float)cos(*(float *)p * (kPi / 180))); break;
        case 'S': dr_f(t, (float)sin(*(float *)p)); break;
        case 'C': dr_f(t, (float)cos(*(float *)p)); break;
        case 'i': dr_i(t, *(int *)p); break;
        case 'b': dr_b(t, *p != 0); break;
        }
    }
    if (engine)
        dr_i(t, P(P(u, 0x320), 0x04) == (void *)(u + 0x370) ? 1 : 0);
    dr_u(t, g_fault);
}

// The thresholds of a step, from the state before it (exactly, in doubles): the sea grid vertex each hydro point
// reads in _SimMan::WaveHeight (the 2^23 round to nearest of (u - round(u) + 0.5) x 64, u = x / 300 m; cells: a
// checksum of the indices) with the smallest distance of a point to a rounding boundary (m), and the submarine's
// air intake target (depth < m_fAirDepth) with depth - m_fAirDepth (m).  When the two builds' trajectories differ, these
// show at which step a decision first goes the other way and how close to its threshold the state was.
static double RoundHalfEven(double x) { double r = floor(x + 0.5); if (r - x == 0.5 && fmod(r, 2.0) != 0) r -= 1; return r; }
static void Decide(unsigned char *u, int kind, int &cells, float &cm, bool &air, float &am)
{
    float *R = &F(u, 0x8C), *t = &F(u, 0xB0), *q0 = &F(u, 0x1CC);
    int n = I(u, 0x294);
    double best = 1e30;
    unsigned sum = 0;
    for (int i = 0; i < n; i++) {
        float *p = q0 + 5 * i + 1;
        double w[3];
        for (int r = 0; r < 3; r++)
            w[r] = (double)R[3 * r] * p[0] + (double)R[3 * r + 1] * p[1] + (double)R[3 * r + 2] * p[2] + t[r];
        int idx[2];
        for (int a = 0; a < 2; a++) {
            double uu = w[a ? 2 : 0] / kTile;
            double f = (uu - RoundHalfEven(uu) + 0.5) * 64.0;
            double fi = RoundHalfEven(f);
            idx[a] = (int)fi;
            double m = fabs(fabs(f - fi) - 0.5) * kTile / 64.0;
            if (m < best)
                best = m;
        }
        sum = sum * 31 + (unsigned)(idx[1] * 65 + idx[0]);
    }
    cells = (int)sum;
    cm = (float)best;
    air = false;
    am = 0;
    if (kind == 2) {
        double depth = (double)F(u, 0x180) - t[1];
        air = depth < F(u, 0x34C);
        am = (float)(depth - F(u, 0x34C));
    }
}

static void RunCase(const Spec &s, float dt, int steps, const char *tag)
{
    unsigned char *u = Alloc(0x600);
    std::vector<Col> cols;
    g_waves = s.waves;
    g_time = 0.0;
    g_fault = 0;
    SeaGrid();
    char vtname[128];
    if (s.kind == 3) {
        // amun_Torpedo (0x120): scene units (10 m), the target object's local transform is the state
        P(u, 0) = DrvSym("SH3Sim!??_7amun_Torpedo@@6B@");
        unsigned char *o = Alloc(0xC0);
        Ident(&F(o, 0x38));
        F(o, 0x5C) = 2.0f;
        F(o, 0x60) = -s.depth0 * 0.1f;
        F(o, 0x64) = 3.0f;
        P(u, 0x2C) = o;
        P(u, 0x44) = u;
        P(u, 0x48) = g_game;
        B(u, 0x50) = 1;
        I(u, 0xA4) = 1024;
        F(u, 0xBC) = s.depth1 * 0.1f;               // m_fDepth: the run depth
        F(u, 0xC0) = 20.0f * 0.017453292f;          // max dive angle
        F(u, 0xEC) = 9.5f;                          // turn radius 95 m
        F(u, 0xF0) = 135.0f * 0.017453292f;
        F(u, 0xF4) = s.gyro * 0.017453292f;         // the course to steer (start heading 0)
        F(u, 0xFC) = s.speed * 0.051499933f;        // set speed (units/s)
        F(u, 0x100) = 1.0e6f;                       // range: no dud
        F(u, 0x110) = F(u, 0xFC) / F(u, 0xEC);
        F(u, 0x114 + 8) = 4.0f * 0.051499933f;      // launched at 4 kn
        cols.push_back(Col{ "t.x", 'f', 0x5C, o });
        cols.push_back(Col{ "t.y", 'f', 0x60, o });
        cols.push_back(Col{ "t.z", 'f', 0x64, o });
        for (int i = 0; i < 9; i++) {
            static const char *rn[9] = { "r00", "r01", "r02", "r10", "r11", "r12", "r20", "r21", "r22" };
            cols.push_back(Col{ rn[i], 'f', 0x38u + 4 * i, o });
        }
        static const char *tn[] = { "heading", "pitch", "v.x", "v.y", "v.z", "run", "timer" };
        static const unsigned to[] = { 0x108, 0x10C, 0x114, 0x118, 0x11C, 0x104, 0xF8 };
        for (int i = 0; i < 7; i++)
            cols.push_back(Col{ tn[i], 'f', to[i], u });
    } else {
        const char *cls = s.kind == 0 ? "obj_Hydro" : (s.kind == 1 ? "unit_Ship" : "unit_Submarine");
        sprintf(vtname, "SH3Sim!??_7%s@@6B@", cls);
        void *vt = DrvSym(vtname);
        if (s.kind == 2)        // a Type VIIC: 67 m x 6.2 m, 761 / 865 t (Init's tank sizes from the difference)
            HydroInit(u, vt, 67.0f, 6.2f, 3.0f, 0.6f, 761.0f, 4.7f, 6.4f, 865.0f, 6, 0.5f, 0.3f, 0.01f);
        else if (s.kind == 1)   // a 120 m freighter, 5,000 t
            HydroInit(u, vt, 120.0f, 16.0f, 5.0f, 0.5f, 5000.0f, 7.0f, 15.0f, 0.0f, 6, 0.5f, 0.3f, 0.01f);
        else                    // a 30 m floating body (a single hydro point pair set), 400 t
            HydroInit(u, vt, 30.0f, 8.0f, 2.0f, 0.5f, 400.0f, 2.5f, 6.0f, 0.0f, 4, 0.5f, 0.3f, 0.01f);
        if (s.kind >= 1) {
            if (s.kind == 2) {
                ShipInit(u, 2800.0f, 470.0f, 17.7f, 2);
                SubInit(u, 750.0f, 296.0f, 7.6f);
            } else
                ShipInit(u, 6000.0f, 120.0f, 15.5f, 1);
        }
        if (s.kind == 0) {
            F(u, 0x8C + 0x28) += s.heave;
            float a = s.roll * 0.017453292f;     // roll about z: rows of R
            F(u, 0x8C + 0) = cosf(a); F(u, 0x8C + 4) = -sinf(a);
            F(u, 0x8C + 12) = sinf(a); F(u, 0x8C + 16) = cosf(a);
        }
        if (s.kind == 2 && s.depth0 > 0) {      // submerged start: ballast flooded, on the motors
            F(u, 0x8C + 0x28) = F(u, 0x180) - s.depth0;
            F(u, 0x424) = F(u, 0x428) = 1.0f;
            F(u, 0x348) = 0.0f;
            I(u, 0x418) = 0;
            unsigned char *recs = (unsigned char *)P(u, 0x320);
            for (int i = 0; i < I(u, 0x324); i++) {
                P(recs + 0x20 * i, 0x04) = u + 0x370;
                I(u, 0x390 + 4 * i) = 1;
            }
            F(u, 0x58) = 1.0f / (F(u, 0x41C) + F(u, 0x17C));
        }
        StartSpeed(u, s.speed);
        if (s.kind >= 1) {
            if (s.order != 0)
                Guard(CallOrder, u, s.order);
            unsigned char *recs = (unsigned char *)P(u, 0x320);
            if (s.steady)
                for (int i = 0; i < I(u, 0x324); i++)
                    F(recs + 0x20 * i, 0x0C) = F(recs + 0x20 * i, 0x08);
            if (s.rudder != 0)
                Guard(CallRudder, u, s.rudder * 0.017453292f);
        }
        if (s.kind == 2 && s.depth1 > 0) {
            g_dive = (float)s.fast;
            Guard(CallDepth, u, s.depth1);
        }
        // (the momenta m_vP / m_vL are not columns: v and w are them times the inverse mass / inertia)
        static const char *fn[] = { "x", "y", "z", "vx", "vy", "vz", "wx", "wy", "wz",
                                    "r00", "r01", "r02", "r10", "r11", "r12", "r20", "r21", "r22",
                                    "bodyv.x", "bodyv.y", "bodyv.z", "invmass" };
        static const unsigned fo[] = { 0xB0, 0xB4, 0xB8, 0xF4, 0xF8, 0xFC, 0x100, 0x104, 0x108,
                                       0x8C, 0x90, 0x94, 0x98, 0x9C, 0xA0, 0xA4, 0xA8, 0xAC,
                                       0x2A0, 0x2A4, 0x2A8, 0x58 };
        for (int i = 0; i < 22; i++)
            cols.push_back(Col{ fn[i], 'f', fo[i], u });
        unsigned char *rec = (unsigned char *)P(u, 0x130);
        // the game record's doubles x / z less the floating origin (12345, -23452.5 m), as floats (o: exact
        // difference, then rounded to float, so its ulps are a float position's)
        cols.push_back(Col{ "record.x-origin", 'o', 0x08, rec });
        cols.push_back(Col{ "record.z-origin", 'O', 0x10, rec });
        cols.push_back(Col{ "record.y", 'f', 0x18, rec });
        cols.push_back(Col{ "record.heading.sin", 's', 0x78, rec });     // (degrees 0..360: as sine and cosine)
        cols.push_back(Col{ "record.heading.cos", 'c', 0x78, rec });
        if (s.kind >= 1) {
            unsigned char *recs = (unsigned char *)P(u, 0x320);
            cols.push_back(Col{ "thrust", 'f', 0x328, u });
            cols.push_back(Col{ "rudder", 'f', 0x2F4, u });
            for (int i = 0; i < I(u, 0x324); i++) {
                static const char *pn[2][4] = { { "shaft0.target", "shaft0.rate", "shaft0.angle.sin", "shaft0.angle.cos" },
                                                { "shaft1.target", "shaft1.rate", "shaft1.angle.sin", "shaft1.angle.cos" } };
                cols.push_back(Col{ pn[i][0], 'f', 0x08, recs + 0x20 * i });
                cols.push_back(Col{ pn[i][1], 'f', 0x0C, recs + 0x20 * i });
                cols.push_back(Col{ pn[i][2], 'S', 0x18, recs + 0x20 * i });     // (wrapped 0..2 pi: sine, cosine)
                cols.push_back(Col{ pn[i][3], 'C', 0x18, recs + 0x20 * i });
            }
        }
        if (s.kind == 2) {
            static const char *sn[] = { "air", "ballast", "ballast.order", "divetank", "divetank.order", "trimF",
                                        "trimR", "airpressure", "drain", "fuelUse", "planeF", "planeR",
                                        "planeF.order", "planeR.order", "ordered_depth", "switch_timer" };
            static const unsigned so[] = { 0x348, 0x424, 0x428, 0x438, 0x43C, 0x44C, 0x460, 0x480, 0x3A8, 0x368,
                                           0x3DC, 0x408, 0x3D8, 0x404, 0x418, 0x3B8 };
            for (int i = 0; i < 16; i++)
                cols.push_back(Col{ sn[i], 'f', so[i], u });
            cols.push_back(Col{ "fuel", 'F', 0x360, u });      // (doubles of float rates: compared as floats)
            cols.push_back(Col{ "battery", 'F', 0x3A0, u });
            cols.push_back(Col{ "mode0", 'i', 0x390, u });
            cols.push_back(Col{ "mode1", 'i', 0x394, u });
            cols.push_back(Col{ "blow.ballast", 'b', 0x42C, u });
            cols.push_back(Col{ "blow.dive", 'b', 0x440, u });
        }
    }
    // the tables: the kinematics (m, m/s, rad/s, the rotation, the record), the systems (engines, shafts,
    // rudder, planes, tanks, air, fuel, battery: N, rad/s, W, J, 0..1) with the discrete engine choice, and for the
    // cases with a threshold the decisions of every step (Decide)
    int nsys = 0;
    for (size_t i = 0; i < cols.size(); i++)
        if (IsSys(cols[i].name))
            nsys++;
    DrTable tk = OpenTable(s, tag, "", cols, 0, false);
    DrTable ts = nsys ? OpenTable(s, tag, " systems", cols, 1, s.kind >= 1 && s.kind <= 2) : tk;
    bool dec = s.kind <= 2 && (s.waves || s.kind == 2);
    DrTable td;
    char name[160];
    if (dec) {
        sprintf(name, "sim.%s decisions (dt %s)", s.name, tag);
        td = dr_table(name, "I:step i:cells f:cell_margin_m b:air_target f:air_margin_m");
    }
    int every = steps / 500 > 0 ? steps / 500 : 1;
    for (int k = 0; k < steps; k++) {
        g_time += dt;
        if (g_waves)
            SeaGrid();
        if (dec) {
            int cells;
            float cm, am;
            bool air;
            Decide(u, s.kind, cells, cm, air, am);
            dr_i(td, k); dr_i(td, cells); dr_f(td, cm); dr_b(td, air); dr_f(td, am);
        }
        if (!g_fault)
            Guard(CallUpdate, u, dt);
        if (k % every != every - 1 && k != steps - 1)
            continue;
        WriteRow(tk, k, cols, 0, u, false);
        if (nsys)
            WriteRow(ts, k, cols, 1, u, s.kind >= 1 && s.kind <= 2);
    }
    dr_close(tk);
    if (nsys)
        dr_close(ts);
    if (dec)
        dr_close(td);
}

int main(int argc, char **argv)
{
    if (argc != 5) {
        fprintf(stderr, "usage: drv_motion <image dir> <syms.txt> <out dir> <steps>\n");
        return 2;
    }
    int r = DrvLoad(argv[1], argv[2]);
    if (r)
        return r;
    dr_init(argv[3], 0);
    int steps = atoi(argv[4]);
    SetupEngine();
    static const Spec specs[] = {
        //  name                         kind waves speed order rudder steady d0  d1  fast gyro heave roll
        { "hydro body drop and roll",      0, 1,   0.0f, 0.0f,  0.0f, 0,  0,   0,  0,   0,  1.0f, 10.0f },
        { "hydro body drop and roll flat", 0, 0,   0.0f, 0.0f,  0.0f, 0,  0,   0,  0,   0,  1.0f, 10.0f },
        { "ship 0 kn full ahead",          1, 0,   0.0f, 1.0f,  0.0f, 0,  0,   0,  0,   0,  0,    0 },
        { "ship 8 kn rudder 20",           1, 1,   8.0f, 0.516f, 20.0f, 1, 0,  0,  0,   0,  0,    0 },
        { "ship 15 kn waves",              1, 1,  15.0f, 0.968f, 0.0f, 1, 0,   0,  0,   0,  0,    0 },
        { "sub surfaced 10 kn rudder -15", 2, 1,  10.0f, 0.565f, -15.0f, 1, 0, 0,  0,   0,  0,    0 },
        { "sub crash dive to 40 m",        2, 0,   8.0f, 0.452f, 0.0f, 1, 0,  40,  1,   0,  0,    0 },
        { "sub 30 m to 15 m on motors",    2, 0,   3.0f, 0.395f, 10.0f, 1, 30, 15, 0,   0,  0,    0 },
        { "torpedo 30 kn gyro 60",         3, 0,  30.0f, 0,     0,    0,  2,   5,  0,  60,  0,    0 },
        { "torpedo 40 kn gyro -30 waves",  3, 1,  40.0f, 0,     0,    0,  1,   3,  0, -30,  0,    0 },
        { "torpedo 44 kn gyro 90 deep",    3, 0,  44.0f, 0,     0,    0,  4,  12,  0,  90,  0,    0 },
    };
    static const float dts[2] = { 0.01f, 1.0f / 30 };
    static const char *tags[2] = { "0.01", "0.0333" };
    unsigned faults = 0;
    for (int d = 0; d < 2; d++)
        for (size_t i = 0; i < sizeof specs / sizeof specs[0]; i++) {
            RunCase(specs[i], dts[d], steps, tags[d]);
            faults += g_fault != 0;
        }
    printf("drv_motion: %d cases x %d steps, %u faulted\n", (int)(2 * sizeof specs / sizeof specs[0]), steps,
           faults);
    return 0;
}
