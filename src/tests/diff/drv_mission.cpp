// drv_mission.cpp - 6.3b target 5: the mission engine's fast-forward (MissionEngine.dll CMissionEngine::EvolveUnit /
// EvolveRandomGroupInstance as DoInitialEvolve calls them, with SimData's CWaypointList::UpdateRandomWaypoints and
// CMapPos::RandomizeWithDistance first), and the same functions stepped at a fixed dt as in play.
// usage: drv_mission <image dir> <syms.txt> <out dir> <units> <steps> <cw hex>
// Built once by VS2022 (run_diff.py build_imgdrv), run against both builds (x_mission.py).  See drvcore.h.
//
// Objects are byte buffers at the SimData.h offsets: CUnit (0xC8; CMapPos +0x08 m_dX, +0x10 m_dZ, +0x18 m_fY;
// CWaypointList at +0x20: TVector m_data +0x28, m_size +0x2C, m_nCurWaypoint +0x34; m_bSpawned +0x48;
// m_nCommander +0x60; m_pGroup +0x74; m_fHeading +0x78; m_fSpeed +0x7C; m_fRandomRadius +0x9C; m_bDeleteOnLastWaypoint +0xA0;
// entry / exit date and time +0xA4..+0xB0), CRandomUnitGroupInst (0x68; m_fHeading +0x50, m_fSpeed +0x54),
// CRandomUnitGroup (0xB8; m_bDeleteAtLastWP +0xA0), CWaypoint (0x34; m_fSpeed +0x20, m_fRadius +0x24,
// m_nJumpTo +0x28, m_nJumpChance +0x2C), CMissionEngine (0x58; m_nDate +0x34, m_nTime +0x38, m_nPrevDate /
// m_nPrevTime +0x3C / +0x40, m_pfnUnitRemoved +0x54).  No unit is deleted (no exit date reached,
// DeleteOnLastWaypoint off), so m_pMission stays null.
#include "drvcore.h"
#include <math.h>

typedef void(DRV_THISCALL *EvolveUnitFn)(void *eng, void *, void *unit, double dt);
typedef void(DRV_THISCALL *EvolveInstFn)(void *eng, void *, void *inst, void *group, double dt);
typedef void(DRV_THISCALL *VoidFn)(void *self, void *);
typedef void(DRV_THISCALL *RandomizeFn)(void *self, void *, float km);
typedef void(__cdecl *SeedFn)(unsigned);
typedef unsigned(__cdecl *Rand32Fn)();

static EvolveUnitFn pEvolveUnit;
static EvolveInstFn pEvolveInst;
static VoidFn pUpdateRandomWaypoints;
static RandomizeFn pRandomize;
static SeedFn pSeed;
static Rand32Fn pRand32;
static unsigned short g_cw = 0x037f;

template <class T> static T &At(unsigned char *p, unsigned off) { return *(T *)(p + off); }

struct Route {
    int n;                   // waypoints
    double x[16], z[16];
    float y[16], speed[16], radius[16];
    int jump[16], chance[16];
};

// one unit's route: a patrol line or loop in the North Atlantic (X -3000..3000 km, Z 3000..7000 km, 2 km per
// arc minute), legs of 5..200 km, ship speeds (2 and 8 kn among them) or aircraft speeds, a loop back with
// LoopProbability 100 / 50 / 0 at the last waypoint, some waypoints with a Radius
static void MakeRoute(DrRng &r, Route &rt, double &x0, double &z0, float &speed0, float &heading0, float &radius0,
                      bool air)
{
    static const float ship[] = { 2.0f, 8.0f, 5.0f, 6.5f, 7.0f, 9.0f, 10.0f, 12.3f, 15.0f, 20.0f, 3.5f, 8.0f, 2.0f };
    static const float plane[] = { 120.0f, 150.0f, 180.0f, 230.0f, 145.5f };
    const float *sp = air ? plane : ship;
    int ns = air ? 5 : 13;
    x0 = dr_grid(r, -3000000.0, 3000000.0, 4);
    z0 = dr_grid(r, 3000000.0, 7000000.0, 4);
    speed0 = sp[r.u32() % ns];
    heading0 = (float)r.range(0, 359);
    radius0 = (r.u32() & 3) == 0 ? (float)r.range(1, 20) : 0.0f;
    rt.n = r.range(0, 12);
    double x = x0, z = z0;
    for (int i = 0; i < rt.n; i++) {
        double leg = dr_grid(r, 5000.0, 200000.0, 2), a = r.range(0, 3599) * 0.1 * 3.14159265358979 / 180.0;
        x += floor(sin(a) * leg * 4.0) / 4.0;     // (exact quarter-metre grid: the same inputs to both builds)
        z += floor(cos(a) * leg * 4.0) / 4.0;
        rt.x[i] = x;
        rt.z[i] = z;
        rt.y[i] = air ? (float)r.range(100, 3000) : 0.0f;
        rt.speed[i] = sp[r.u32() % ns];
        rt.radius[i] = (r.u32() & 7) == 0 ? (float)r.range(1, 10) : 0.0f;
        rt.jump[i] = -1;
        rt.chance[i] = 0;
    }
    if (rt.n >= 2) {
        static const int ch[] = { 100, 100, 50, 0, 75 };
        rt.jump[rt.n - 1] = r.range(0, rt.n - 2);
        rt.chance[rt.n - 1] = ch[r.u32() % 5];
    }
}

struct Obj {
    unsigned char *p;          // the unit / instance
    unsigned char *wps[16];
    unsigned char *wplist[16];
};

static void BuildWaypoints(Obj &o, const Route &rt, unsigned listOff)
{
    for (int i = 0; i < rt.n; i++) {
        unsigned char *w = (unsigned char *)calloc(1, 0x40);
        At<double>(w, 0x08) = rt.x[i];
        At<double>(w, 0x10) = rt.z[i];
        At<float>(w, 0x18) = rt.y[i];
        At<float>(w, 0x20) = rt.speed[i];
        At<float>(w, 0x24) = rt.radius[i];
        At<int>(w, 0x28) = rt.jump[i];
        At<int>(w, 0x2C) = rt.chance[i];
        o.wps[i] = w;
    }
    unsigned char **data = (unsigned char **)calloc(16, sizeof(void *));
    for (int i = 0; i < rt.n; i++)
        data[i] = o.wps[i];
    At<int>(o.p, listOff + 0x04) = 16;            // m_grow
    At<unsigned char **>(o.p, listOff + 0x08) = data;
    At<int>(o.p, listOff + 0x0C) = rt.n;          // m_size
    At<int>(o.p, listOff + 0x10) = 16;            // m_capacity
    At<int>(o.p, listOff + 0x14) = 0;             // m_nCurWaypoint
}

static unsigned char *NewEngine()
{
    unsigned char *e = (unsigned char *)calloc(1, 0x60);
    At<int>(e, 0x34) = 19410601;
    At<int>(e, 0x38) = 1200;
    At<int>(e, 0x3C) = 19410601;
    At<int>(e, 0x40) = 1200;
    return e;
}

static unsigned char *NewUnit(double x, double z, float y, float speed, float heading, float radius)
{
    unsigned char *u = (unsigned char *)calloc(1, 0xC8);
    At<double>(u, 0x08) = x;
    At<double>(u, 0x10) = z;
    At<float>(u, 0x18) = y;
    At<bool>(u, 0x48) = true;          // m_bSpawned
    At<float>(u, 0x78) = heading;
    At<float>(u, 0x7C) = speed;
    At<float>(u, 0x9C) = radius;
    At<int>(u, 0xA4) = 19390101;
    At<int>(u, 0xA8) = 0;
    At<int>(u, 0xAC) = 19451231;
    At<int>(u, 0xB0) = 2359;
    At<bool>(u, 0xB4) = true;          // EvolveFromEntryDate
    return u;
}

static unsigned char *NewInst(double x, double z, float y, float speed, float heading)
{
    unsigned char *u = (unsigned char *)calloc(1, 0x68);
    At<double>(u, 0x08) = x;
    At<double>(u, 0x10) = z;
    At<float>(u, 0x18) = y;
    At<bool>(u, 0x48) = true;          // CMissEngineObj (+0x44) m_bSpawned
    At<float>(u, 0x50) = heading;
    At<float>(u, 0x54) = speed;
    return u;
}

static unsigned g_fault;
static void GuardedUnit(unsigned char *eng, unsigned char *u, double dt)
{
    __try { DrvFpu(g_cw); pEvolveUnit(eng, 0, u, dt); }
    __except (EXCEPTION_EXECUTE_HANDLER) { g_fault = GetExceptionCode(); }
}
static void GuardedInst(unsigned char *eng, unsigned char *u, unsigned char *grp, double dt)
{
    __try { DrvFpu(g_cw); pEvolveInst(eng, 0, u, grp, dt); }
    __except (EXCEPTION_EXECUTE_HANDLER) { g_fault = GetExceptionCode(); }
}
static void GuardedPrep(unsigned char *u, float radius)
{
    __try {
        DrvFpu(g_cw);
        pUpdateRandomWaypoints(u + 0x20, 0);           // CWaypointList base of CUnit at +0x20
        DrvFpu(g_cw);
        pRandomize(u, 0, radius);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { g_fault = GetExceptionCode(); }
}

// the state after a call: position (doubles), height, heading, speed (floats), the waypoint index, and the
// driver's own measure of the margin: seconds left to the current waypoint at the current speed
static void Record(DrTable &t, unsigned char *u, unsigned headOff, unsigned speedOff, unsigned listOff)
{
    dr_d(t, At<double>(u, 0x08));
    dr_d(t, At<double>(u, 0x10));
    dr_f(t, At<float>(u, 0x18));
    dr_f(t, At<float>(u, headOff));
    dr_f(t, At<float>(u, speedOff));
    int cur = At<int>(u, listOff + 0x14);
    dr_i(t, cur);
    dr_u(t, g_fault);
}

static const char *g_suffix = "";
static DrTable Table(const char *name, const char *cols)
{
    char n[300];
    sprintf(n, "%s%s", name, g_suffix);
    return dr_table(n, cols);
}

int main(int argc, char **argv)
{
    if (argc != 7 && argc != 8) {
        fprintf(stderr, "usage: drv_mission <image dir> <syms.txt> <out dir> <units> <steps> <cw hex>\n");
        return 2;
    }
    if (DrvLoad(argv[1], argv[2]))
        return 4;
    dr_init(argv[3], 0);
    int nunits = atoi(argv[4]), nsteps = atoi(argv[5]);
    g_cw = (unsigned short)strtoul(argv[6], 0, 16);
    if (argc == 8)
        g_suffix = argv[7];
    pEvolveUnit = (EvolveUnitFn)DrvSym("MissionEngine!?EvolveUnit@CMissionEngine@@*");
    pEvolveInst = (EvolveInstFn)DrvSym("MissionEngine!?EvolveRandomGroupInstance@CMissionEngine@@*");
    pUpdateRandomWaypoints = (VoidFn)DrvSym("SimData!?UpdateRandomWaypoints@CWaypointList@@QAEXXZ");
    pRandomize = (RandomizeFn)DrvSym("SimData!?RandomizeWithDistance@CMapPos@@QAEXM@Z");
    pSeed = (SeedFn)DrvSym("Kernel!?RandomSeed@@YAXI@Z");
    pRand32 = (Rand32Fn)DrvSym("Kernel!?Random32@@YAIXZ");
    const char *ocols = "d:x d:z f:y f:heading f:speed i:waypoint u:fault";
    char cols[1024];
    unsigned char *eng = NewEngine();
    unsigned char *grp = (unsigned char *)calloc(1, 0xB8);    // m_bDeleteAtLastWP (+0xA0) false
    // 1. the fast-forward of DoInitialEvolve: per unit RandomSeed(k), UpdateRandomWaypoints,
    //    RandomizeWithDistance(RandStartRadius), EvolveUnit(minutes * 60); ships and aircraft
    for (int kind = 0; kind < 2; kind++) {
        sprintf(cols, "I:unit D:x0 D:z0 F:speed0 I:nwp D:dt d:rx d:rz d:wp0x d:wp0z %s u:draws", ocols);
        DrTable t = Table(kind ? "me.EvolveUnit fast-forward (aircraft)" : "me.EvolveUnit fast-forward (ships)",
                             cols);
        DrRng r(0x5EED0000u + kind);
        for (int k = 0; k < nunits; k++) {
            Route rt;
            double x0, z0;
            float s0, h0, rad0;
            MakeRoute(r, rt, x0, z0, s0, h0, rad0, kind == 1);
            long minutes = r.range(60, 21 * 1440);
            double dt = minutes * 60;
            Obj o;
            o.p = NewUnit(x0, z0, 0.0f, s0, h0, rad0);
            BuildWaypoints(o, rt, 0x20);
            g_fault = 0;
            pSeed(0x1000u + k);
            GuardedPrep(o.p, rad0);
            double rx = At<double>(o.p, 0x08), rz = At<double>(o.p, 0x10);
            double w0x = rt.n ? At<double>(o.wps[0], 0x08) : 0.0, w0z = rt.n ? At<double>(o.wps[0], 0x10) : 0.0;
            GuardedUnit(eng, o.p, dt);
            unsigned draws = pRand32();          // the generator's next value: equal iff the same number of draws
            dr_i(t, k); dr_d(t, x0); dr_d(t, z0); dr_f(t, s0); dr_i(t, rt.n); dr_d(t, dt);
            dr_d(t, rx); dr_d(t, rz); dr_d(t, w0x); dr_d(t, w0z);
            Record(t, o.p, 0x78, 0x7C, 0x20);
            dr_u(t, draws);
        }
        dr_close(t);
    }
    // 2. the same for random-group instances (EvolveRandomGroupInstance, as EvolveRandomGroup's spawn replay)
    {
        sprintf(cols, "I:unit D:x0 D:z0 F:speed0 I:nwp D:dt %s u:draws", ocols);
        DrTable t = Table("me.EvolveRandomGroupInstance fast-forward", cols);
        DrRng r(0x5EED0002u);
        for (int k = 0; k < nunits; k++) {
            Route rt;
            double x0, z0;
            float s0, h0, rad0;
            MakeRoute(r, rt, x0, z0, s0, h0, rad0, (k & 7) == 7);
            if (rt.n >= 2 && rt.chance[rt.n - 1] == 0)
                rt.chance[rt.n - 1] = 100;
            long minutes = r.range(60, 21 * 1440);
            double dt = minutes * 60 + (k % 60) + (k % 1000) * 0.001;
            Obj o;
            o.p = NewInst(x0, z0, 0.0f, s0, h0);
            BuildWaypoints(o, rt, 0x20);
            g_fault = 0;
            pSeed(0x2000u + k);
            GuardedInst(eng, o.p, grp, dt);
            unsigned draws = pRand32();
            dr_i(t, k); dr_d(t, x0); dr_d(t, z0); dr_f(t, s0); dr_i(t, rt.n); dr_d(t, dt);
            Record(t, o.p, 0x50, 0x54, 0x20);
            dr_u(t, draws);
        }
        dr_close(t);
    }
    // 2b. the mechanism: instances without waypoints (only the straight-on branch, MissionEngine.cpp 313-315), and
    //     the driver's own x87 emulation of each build's instruction sequence (EMU71: rad = heading * 0.017453292f
    //     left in ST0; EMUVS: rad stored to a float local and reloaded): equal columns in both runs, compared with
    //     the images' results by x_mission.py
    {
        DrTable t = Table("me.straight-on mechanism", "I:unit F:speed F:heading D:dt D:EMU71X D:EMU71Z D:EMUVSX "
                          "D:EMUVSZ D:RAD71 F:RADVS d:x d:z");
        DrRng r(0x5EED0003u);
        for (int k = 0; k < nunits; k++) {
            static const float sp[] = { 2.0f, 8.0f, 5.0f, 6.5f, 12.3f, 150.0f, 230.0f };
            float s0 = sp[r.u32() % 7];
            float h0 = (float)r.range(0, 35999) * 0.01f;
            double dt = r.range(60, 21 * 1440) * 60.0;
            double x0 = dr_grid(r, -3000000.0, 3000000.0, 4), z0 = dr_grid(r, 3000000.0, 7000000.0, 4);
            Obj o;
            o.p = NewInst(x0, z0, 0.0f, s0, h0);
            Route rt;
            rt.n = 0;
            BuildWaypoints(o, rt, 0x20);
            GuardedInst(eng, o.p, grp, dt);
            static const float k1 = 0.51499933f, k2 = 0.017453292f;
            double ex71 = x0, ez71 = z0, exvs = x0, ezvs = z0;
            double rad71;
            float radvs;
            unsigned short cw = g_cw;
            __asm {
                fninit
                fldcw   cw
                fld     dword ptr s0
                fmul    dword ptr k1
                fmul    qword ptr dt
                fld     dword ptr h0
                fmul    dword ptr k2          ; VC7.1: rad stays in ST0
                fst     qword ptr rad71
                fld     st(0)
                fsin
                fmul    st, st(2)
                fadd    qword ptr ex71
                fstp    qword ptr ex71
                fcos
                fmul    st, st(1)
                fadd    qword ptr ez71
                fstp    qword ptr ez71
                fstp    st(0)
                fninit
                fldcw   cw
                fld     dword ptr s0
                fmul    dword ptr k1
                fmul    qword ptr dt
                fld     dword ptr h0
                fmul    dword ptr k2
                fstp    dword ptr radvs       ; VS2022: float rad = ... is rounded to 24 bits
                fld     dword ptr radvs
                fld     st(0)
                fsin
                fmul    st, st(2)
                fadd    qword ptr exvs
                fstp    qword ptr exvs
                fcos
                fmulp   st(1), st
                fadd    qword ptr ezvs
                fstp    qword ptr ezvs
                fninit
            }
            double *em[4] = { &ex71, &ez71, &exvs, &ezvs };
            for (int i = 0; i < 4; i++) {           // NormalizeCoords (exact differences)
                double lim = (i & 1) ? 10800000.0 : 21600000.0;
                if (*em[i] > lim) *em[i] -= 2 * lim;
                if (*em[i] < -lim) *em[i] += 2 * lim;
            }
            dr_i(t, k); dr_f(t, s0); dr_f(t, h0); dr_d(t, dt);
            dr_d(t, ex71); dr_d(t, ez71); dr_d(t, exvs); dr_d(t, ezvs); dr_d(t, rad71); dr_f(t, radvs);
            dr_d(t, At<double>(o.p, 0x08)); dr_d(t, At<double>(o.p, 0x10));
        }
        dr_close(t);
    }
    // 3. in play: EvolveUnit called every frame with the frame's dt (CMissionEngine::Evolve -> EvolveObjects),
    //    nsteps calls, every nsteps/400-th recorded.  On route: 6 units on closed loops (Loop 100 % back to the
    //    first waypoint) sized so that the loop is run about twice within the steps; straight on: 4 units without
    //    waypoints (3 ships, 1 aircraft)
    static const double dts[] = { 0.01, 1.0 / 30, 1.0 };
    static const char *dtn[] = { "0.01", "0.0333", "1" };
    for (int d = 0; d < 3; d++) {
        for (int straight = 0; straight < 2; straight++) {
            char tn[200];
            sprintf(tn, "me.EvolveUnit stepped %s (dt %s)", straight ? "straight on" : "on route", dtn[d]);
            sprintf(cols, "I:step I:unit %s", ocols);
            DrTable t = Table(tn, cols);
            DrRng r(0x5EED0010u + d * 2 + straight);
            int every = nsteps / 400 > 0 ? nsteps / 400 : 1;
            int nu = straight ? 4 : 6;
            for (int k = 0; k < nu; k++) {
                static const float ship[] = { 2.0f, 8.0f, 5.5f, 12.3f, 15.0f, 7.0f };
                bool air = k == nu - 1;
                float s0 = air ? 150.0f : ship[k];
                float h0 = (float)r.range(0, 35999) * 0.01f;
                double x0 = dr_grid(r, -3000000.0, 3000000.0, 4), z0 = dr_grid(r, 3000000.0, 7000000.0, 4);
                Route rt;
                rt.n = straight ? 0 : r.range(3, 6);
                double R = s0 * 0.515 * nsteps * dts[d] / (2.0 * rt.n + 1e-9) / 1.5;
                for (int i = 0; i < rt.n; i++) {
                    double a = 6.283185307179586 * i / rt.n + 0.3 * k;
                    rt.x[i] = x0 + floor(sin(a) * R * 4.0) / 4.0;
                    rt.z[i] = z0 + floor(cos(a) * R * 4.0) / 4.0;
                    rt.y[i] = air ? (float)r.range(100, 3000) : 0.0f;
                    rt.speed[i] = s0;
                    rt.radius[i] = 0.0f;
                    rt.jump[i] = -1;
                    rt.chance[i] = 0;
                }
                if (rt.n) {
                    rt.jump[rt.n - 1] = 0;
                    rt.chance[rt.n - 1] = 100;
                }
                Obj o;
                o.p = NewUnit(x0, z0, 0.0f, s0, h0, 0.0f);
                BuildWaypoints(o, rt, 0x20);
                g_fault = 0;
                pSeed(0x3000u + k);
                for (int s = 0; s < nsteps; s++) {
                    GuardedUnit(eng, o.p, dts[d]);
                    if (s % every == every - 1 || s == nsteps - 1) {
                        dr_i(t, s); dr_i(t, k);
                        Record(t, o.p, 0x78, 0x7C, 0x20);
                    }
                }
            }
            dr_close(t);
        }
    }
    printf("drv_mission: %d units, %d steps, cw %04x\n", nunits, nsteps, g_cw);
    return 0;
}
