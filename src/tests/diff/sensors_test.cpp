// sensors_test.cpp - the sensor-detection differential test (STAGE3A_WORKPLAN "6.3b results", item 3).
//
// usage: sensors_test <out dir> <samples>     (run from a folder holding Data\Cfg\Sensors.cfg; the build's images on
//                                              the PATH)
// sh3.exe's Sensors/Sensors.cpp + SensorParams.cpp (the detection model) and this file are compiled by VC7.1 and
// by VS2022 with Sensors.cpp's own sh3.exe settings and linked against the same build's Kernel / Utils /
// FileManager / SimData (x_sensors.py); the callees are sensors_stubs.cpp.  Per sample (integer-exact random
// geometry, weather, crew, sensor set and Sensors.cfg factors, DrRng):
//   1. CSensorsCtl::Action(dt) on an initialised controller: the environment (g_fSensorLight / g_fSensorMoon /
//      g_fSensorWaves, the reference heading / angle, the own-speed divisor), UpdateSensorStates (heights, in or
//      out of the water, crew efficiency, damage, activation) and UpdateSensors -> Detect of the one target, with
//      every roll failing: table "sens.Action";
//   2. the detection rate of every sensor that reaches its roll: Detect again with roll k searched over the float
//      bit patterns (31 halvings) for the largest r with `chance >= r` (the other rolls +inf, no occluders, no
//      terrain), i.e. chance = rate * dt as the build's own compare sees it: table "sens.Detect chance";
//   3. the decision: Detect with rolls drawn from the generator, occluding units and the terrain test: the reports
//      (flags = the sensors that saw it, after occlusion; the contact's heading / speed): table "sens.Detect decision".
// Faked objects return stored values only (no float arithmetic in this file outside integer conversions and
// exact power-of-two scalings), so both builds' runs see the same bits.
#include <new>
#include "Sensors.h"
#include "sensors_fakes.h"
#include "diffrec.h"
extern float g_gaugeRecord2[0x2c];
extern float g_fSensorLight;

#define V(n) virtual void v##n() {}

struct SUnitEntryT {
    void* vt;
    SUnitEntryT* next;
    int pad;
    void* holder;
};

// SSubController's view (Sensors.cpp): IsKindOf +08, GetAllUnits +44, GetUnits +50, GetVisibility +98
struct FakeSub {
    V(00) V(04)
    virtual bool IsKindOf(unsigned int id) { return id == kind0 || id == kind1; }
    V(0c) V(10) V(14) V(18) V(1c) V(20) V(24) V(28) V(2c) V(30) V(34) V(38) V(3c) V(40)
    virtual SUnitEntryT* GetAllUnits() { return all; }
    V(48) V(4c)
    virtual SUnitEntryT* GetUnits() { return units; }
    V(54) V(58) V(5c) V(60) V(64) V(68) V(6c) V(70) V(74) V(78) V(7c) V(80) V(84) V(88) V(8c) V(90) V(94)
    virtual float GetVisibility(float* dir) { (void)dir; return vis; }
    unsigned char raw[0x500];
    unsigned kind0, kind1;
    float vis;
    SUnitEntryT* all;
    SUnitEntryT* units;
    float& F(int off) { return *(float*)((char*)this + off); }
    int& I(int off) { return *(int*)((char*)this + off); }
    void*& P(int off) { return *(void**)((char*)this + off); }
};

// the holder (SUnitHolder and CSensorsObj views): IsKindOf +08; +84 object data, +a4 unit, +b0 the radar's on flag
struct FakeHolder {
    V(00) V(04)
    virtual bool IsKindOf(unsigned int id) { return id == 0xe3515253 && sensorsNode; }
    unsigned char raw[0xc0];
    bool sensorsNode;
    void*& P(int off) { return *(void**)((char*)this + off); }
};

struct FakeWater {          // SWaterSurface (in the root object at +0x2a8): GetHeight +44
    V(00) V(04) V(08) V(0c) V(10) V(14) V(18) V(1c) V(20) V(24) V(28) V(2c) V(30) V(34) V(38) V(3c) V(40)
    virtual float GetHeight(float x, float z) { (void)x; (void)z; return h; }
    float h;
};
struct TRay;
struct FakeTerrain {        // STerrain: Intersect +3c
    V(00) V(04) V(08) V(0c) V(10) V(14) V(18) V(1c) V(20) V(24) V(28) V(2c) V(30) V(34) V(38)
    virtual int Intersect(float* from, float len, TRay* ray) { (void)from; (void)len; (void)ray; calls++; return hit; }
    int hit, calls;
};
struct FakeSmoke {          // SSmokeSource: GetHeight +70
    V(00) V(04) V(08) V(0c) V(10) V(14) V(18) V(1c) V(20) V(24) V(28) V(2c) V(30) V(34) V(38) V(3c)
    V(40) V(44) V(48) V(4c) V(50) V(54) V(58) V(5c) V(60) V(64) V(68) V(6c)
    virtual float GetHeight(int a) { (void)a; return h; }
    float h;
};

// SSensorCtl (Sensors.cpp's view): sController + Activate +40, GetArc +44, CanSee +50, Deactivate +58, Refresh +5c
struct FakeSensor : public sController {
    FakeSensor() : sController((sRuntimeInstance**)0) { nAct = nDeact = nRefresh = 0; }
    V(38) V(3c)
    virtual void Activate(int a, float dt) { (void)a; (void)dt; nAct++; }
    virtual void GetArc(float* from, float* to, bool* full) { *from = arcFrom; *to = arcTo; *full = arcFull; }
    V(48) V(4c)
    virtual bool CanSee(float bearing) { (void)bearing; return canSee; }
    V(54)
    virtual void Deactivate(float dt) { (void)dt; nDeact++; }
    virtual void Refresh() { nRefresh++; }
    unsigned char raw[0x80];          // +0x40 .. +0xc0
    float arcFrom, arcTo;
    bool arcFull, canSee;
    int nAct, nDeact, nRefresh;
    float& F(int off) { return *(float*)((char*)this + off); }
    int& I(int off) { return *(int*)((char*)this + off); }
    void*& P(int off) { return *(void**)((char*)this + off); }
};

struct Raw {
    unsigned char b[0x900];
    float& F(int off) { return *(float*)(b + off); }
    int& I(int off) { return *(int*)(b + off); }
    void*& P(int off) { return *(void**)(b + off); }
    void Zero() { memset(b, 0, sizeof b); }
};

static const int kTypes[6] = { SENSOR_VISUAL, SENSOR_RADAR, SENSOR_SONAR, SENSOR_HYDROPHONE, SENSOR_RADAR_WARNING,
                               SENSOR_RADIO_DF };

// a float k * 2^-sh, k in [lo, hi] (exact)
static float G(DrRng& r, int lo, int hi, int sh) { return (float)r.range(lo, hi) * (1.0f / (float)(1 << sh)); }
static float FB(unsigned u) { return dr_bits_f(u); }

struct World {
    CSensorsCtl* ctl;
    FakeSensor* sens[6];
    Raw sensNode[6];
    struct { float m_fFrom, m_fTo; } bArcs[6][2], aArcs[6][2];
    Raw root, crew, ownNode, ownBox, tgtNode, tgtBox, occNode[2], occBox[2], contact;
    FakeTerrain terrain;
    FakeSmoke smoke[2];
    FakeSub own, tgt, occ[2];
    FakeHolder holder;
    unsigned char ownUnit[0x100], tgtUnit[0x100], occUnit[2][0x100];
    SUnitEntryT eUnits, eAll[4];
    float props[3 * 8];
};

static CUnit* U(unsigned char* p) { return (CUnit*)p; }

static void Setup(World& w, DrRng& r, SSensorParams* cfg, float& dt, int& nOcc)
{
    // ---- environment: the scene root, crew, terrain
    w.root.Zero();
    new (w.root.b + 0x2a8) FakeWater;
    ((FakeWater*)(w.root.b + 0x2a8))->h = G(r, -40, 40, 7);
    w.root.F(0x7a8) = G(r, 0, 64, 6);                 // sun light
    w.root.F(0x7ac) = G(r, 0, 64, 6);                 // moon light
    w.root.F(0x7c0) = G(r, 0, 8000, 2);               // visibility (0 .. 2000)
    w.terrain.hit = 0;
    w.terrain.calls = 0;
    w.root.P(0x818) = &w.terrain;
    w.crew.Zero();
    w.crew.F(0x6c) = G(r, 0, 16, 4);
    w.crew.F(0x70) = G(r, 0, 16, 4);
    w.crew.F(0x74) = G(r, 0, 16, 4);
    w.crew.F(0x7c) = G(r, 0, 16, 4);
    w.crew.F(0x98) = G(r, 0, 16, 4);
    w.crew.F(0x9c) = G(r, 0, 16, 4);
    w.root.P(0x83c) = (r.u32() & 15) ? &w.crew : 0;
    g_fSensorWaves = G(r, 1, 640, 7);
    *(int*)((char*)GetGameplaySettings() + 0x24) = (r.u32() & 3) != 0;    // realistic sensors
    static const float kDt[5] = { 0.01f, 1.0f / 30, 0.1f, 1.0f, 2.0f };
    dt = kDt[r.u32() % 5];
    for (int i = 0; i < 0x2c; i++)
        g_gaugeRecord2[i] = (r.u32() & 3) ? 0.0f : G(r, 0, 64, 6);
    // ---- Sensors.cfg factors: the loaded file's (half the samples) or random ones
    for (int i = 0; i < 6; i++) {
        SSensorParams& p = g_SensorParams[i];
        if (r.u32() & 1) {
            p = cfg[i];
            continue;
        }
        float* f = &p.m_fRangeFactor;
        for (int k = 0; k < 9; k++)
            f[k] = (r.u32() % 3) ? G(r, 0, 96, 6) : 0.0f;
        p.m_fTrackingModifier = (float)r.range(1, 600);
        p.m_fDecayTime = (float)r.range(1, 300);
        p.m_bUsesCrewEfficiency = (r.u32() & 1) != 0;
    }
    // ---- own unit
    memset(w.ownUnit, 0, sizeof w.ownUnit);
    CUnit* ou = U(w.ownUnit);
    int bx = r.range(-5000000, 5000000), bz = r.range(-3000000, 3000000);
    int oy = (r.u32() & 1) ? 0 : -r.range(0, 150);
    ou->m_dX = bx;
    ou->m_dZ = bz;
    ou->m_fY = (float)oy;
    ou->m_fHeading = G(r, 0, 359 * 16, 4);
    ou->m_nSide = 1;
    ou->m_eType = 100;
    w.ownNode.Zero();
    w.ownBox.Zero();
    w.ownNode.P(0x28) = &w.ownBox;
    // the column 2 of the node's rotation (GetObjectHeading: the reference angle of target elevations)
    w.ownNode.F(0x6c + 2 * 4) = G(r, -16, 16, 6);
    w.ownNode.F(0x6c + 5 * 4) = G(r, -16, 16, 6);
    w.ownNode.F(0x6c + 8 * 4) = -G(r, 48, 64, 6);
    w.ownNode.F(0x90) = (float)r.range(-400, 400) * 0.125f;
    w.ownNode.F(0x94) = (float)oy * 0.125f;
    w.ownNode.F(0x98) = (float)r.range(-400, 400) * 0.125f;
    memset(w.own.raw, 0, sizeof w.own.raw);
    w.own.kind0 = 0x2dd99997;
    w.own.kind1 = 0;
    w.own.P(0x2c) = &w.ownNode;
    w.own.F(0xb0) = 0;
    w.own.F(0xb4) = (float)oy;
    w.own.F(0xb8) = 0;
    w.own.P(0x130) = ou;
    w.own.F(0x2a8) = G(r, 0, 600, 6);                  // own speed (m/s): the own-speed factor
    w.own.F(0x318) = G(r, 0, 64, 5);
    w.own.I(0x324) = r.range(0, 2);
    // ---- the target
    memset(w.tgtUnit, 0, sizeof w.tgtUnit);
    CUnit* tu = U(w.tgtUnit);
    static const int kCls[][2] = { { 0, 13 }, { 100, 104 }, { 200, 203 }, { 300, 306 }, { 400, 408 }, { 0, 3 } };
    int ci = r.range(0, 5);
    tu->m_eType = r.range(kCls[ci][0], kCls[ci][1]);
    int span = (r.u32() & 1) ? 18000 : 3000;
    int dx = r.range(-span, span), dz = r.range(-span, span);
    int ty;
    if (tu->m_eType >= 100 && tu->m_eType <= 104)
        ty = (r.u32() & 1) ? 0 : -r.range(0, 200);
    else if (tu->m_eType >= 200 && tu->m_eType <= 203)
        ty = r.range(30, 3000);
    else
        ty = 0;
    tu->m_dX = (double)bx + dx;
    tu->m_dZ = (double)bz + dz;
    tu->m_fY = (float)ty;
    tu->m_fHeading = G(r, 0, 359 * 16, 4);
    tu->m_nSide = r.range(0, 2);
    tu->m_nCommander = (r.u32() % 32) ? 0 : 2;
    tu->m_pszClass = (char*)"Cls";
    tu->m_pszName = (char*)"Nam";
    tu->m_pszCountry = (char*)"Cou";
    w.tgtNode.Zero();
    w.tgtBox.Zero();
    w.tgtNode.P(0x28) = &w.tgtBox;
    w.tgtBox.F(0x74) = -G(r, 0, 160, 4);
    w.tgtBox.F(0x80) = G(r, 0, 320, 4);
    w.tgtNode.F(0x60) = (float)ty * 0.125f;
    w.tgtNode.F(0x90) = (float)dx * 0.125f;
    w.tgtNode.F(0x94) = (float)ty * 0.125f;
    w.tgtNode.F(0x98) = (float)dz * 0.125f;
    memset(w.tgt.raw, 0, sizeof w.tgt.raw);
    bool sub = tu->m_eType >= 100 && tu->m_eType <= 104;
    w.tgt.kind0 = sub ? 0x2dd99997 : 0;
    w.tgt.kind1 = (!sub && (r.u32() & 1)) ? 0x2e7a6593 : 0;
    w.tgt.vis = G(r, 0, 96, 6);
    w.tgt.P(0x2c) = &w.tgtNode;
    w.tgt.F(0x94) = G(r, -640, 640, 6);                 // velocity x / z: the visible width across the line
    w.tgt.F(0xac) = G(r, -640, 640, 6);
    w.tgt.F(0xb0) = (float)dx;
    w.tgt.F(0xb4) = (float)ty;
    w.tgt.F(0xb8) = (float)dz;
    w.tgt.F(0xf4) = G(r, -64, 64, 6);
    w.tgt.F(0xfc) = G(r, -64, 64, 6);
    w.tgt.F(0x124) = G(r, 0, 320, 4);
    w.tgt.F(0x12c) = G(r, 0, 128, 4);
    w.tgt.P(0x130) = tu;
    w.tgt.F(0x188) = G(r, 0, 128, 4);
    w.tgt.F(0x18c) = G(r, 0, 320, 4);
    w.tgt.F(0x2a8) = G(r, 0, 640, 6);
    w.tgt.F(0x314) = G(r, 0, 128, 6);
    w.tgt.F(0x318) = G(r, 0, 64, 5);
    int np = r.range(0, 3);
    for (int p = 0; p < np; p++)
        w.props[p * 8 + 3] = G(r, -192, 192, 6);        // SPropeller m_fSpeed (+0x0c)
    w.tgt.P(0x320) = w.props;
    w.tgt.I(0x324) = np;
    for (int k = 0; k < 2; k++) {
        w.smoke[k].h = G(r, 0, 640, 4);
        w.tgt.P(0x4a0 + 4 * k) = (r.u32() & 1) ? &w.smoke[k] : 0;
    }
    w.tgt.all = w.tgt.units = 0;
    memset(w.holder.raw, 0, sizeof w.holder.raw);
    w.holder.P(0x84) = &w.tgt;
    w.holder.P(0xa4) = tu;
    w.holder.raw[0xb0 - 4] = (r.u32() & 1) != 0;       // the target's radar on (RWR)
    w.holder.sensorsNode = (r.u32() & 3) != 0;
    w.eUnits.vt = 0;
    w.eUnits.next = 0;
    w.eUnits.holder = &w.holder;
    w.own.units = &w.eUnits;
    // ---- occluders (the decision pass only): units on the line of sight
    nOcc = r.range(0, 2);
    for (int k = 0; k < nOcc; k++) {
        memset(w.occUnit[k], 0, 0x100);
        CUnit* cu = U(w.occUnit[k]);
        int j = r.range(1, 3);
        int ox = dx * j / 4 + r.range(-60, 60), oz = dz * j / 4 + r.range(-60, 60);
        cu->m_eType = r.range(0, 13);
        cu->m_dX = (double)bx + ox;
        cu->m_dZ = (double)bz + oz;
        w.occNode[k].Zero();
        w.occBox[k].Zero();
        w.occNode[k].P(0x28) = &w.occBox[k];
        w.occBox[k].F(0x80) = G(r, 0, 480, 4);
        FakeSub& o = w.occ[k];
        memset(o.raw, 0, sizeof o.raw);
        o.kind0 = o.kind1 = 0;
        o.P(0x2c) = &w.occNode[k];
        o.F(0x94) = G(r, -640, 640, 6);
        o.F(0xac) = G(r, -640, 640, 6);
        o.F(0xb0) = (float)ox;
        o.F(0xb8) = (float)oz;
        o.P(0x130) = cu;
        o.F(0x188) = G(r, 0, 128, 4);
        o.F(0x18c) = G(r, 0, 320, 4);
    }
    w.eAll[0].holder = &w.own;
    w.eAll[1].holder = &w.tgt;
    for (int k = 0; k < nOcc; k++)
        w.eAll[2 + k].holder = &w.occ[k];
    for (int k = 0; k < 2 + nOcc; k++)
        w.eAll[k].next = k + 1 < 2 + nOcc ? &w.eAll[k + 1] : 0;
    // ---- the contact held already (none, or reported age seconds ago by some sensors)
    w.contact.Zero();
    g_sns.now = 100000;
    int cm = r.range(0, 3);
    if (cm == 0) {
        g_sns.contact = 0;
    } else {
        int age = r.range(0, 400);
        static const unsigned kFl[3] = { 2, 8, 0x40 };
        unsigned fl = (age > 2 && (r.u32() & 1)) ? 1 : kFl[r.u32() % 3];
        w.contact.I(0x34) = 100000 - age;
        w.contact.I(0x100) = fl;
        g_sns.contact = &w.contact;
    }
    // ---- the sensors
    for (int i = 0; i < 6; i++) {
        FakeSensor& s = *w.sens[i];
        memset(s.raw, 0, sizeof s.raw);
        int t = kTypes[i];
        s.I(0x48) = t;
        *((bool*)&s + 0x4c) = (r.u32() & 7) != 0;
        s.F(0x50) = (float)r.range(0, 1500);
        s.F(0x54) = (float)r.range(2000, 20000);
        s.F(0x58) = (float)-r.range(0, 300);
        s.F(0x5c) = (float)r.range(10, 3000);
        s.F(0x60) = (float)-r.range(0, 300);
        s.F(0x64) = (float)r.range(2, 40);
        s.F(0x68) = G(r, 0, 4096, 4);
        s.F(0x6c) = G(r, 1, 256, 6);
        s.F(0x70) = G(r, 8, 320, 4);
        bool active = t == SENSOR_RADAR || t == SENSOR_SONAR;
        s.F(0x74) = active ? G(r, 8, 64, 4) : 0.0f;
        s.F(0x78) = (float)r.range(1, 360);
        s.F(0x90) = (float)r.range(10, 360);
        s.I(0x98) = (r.u32() & 7) ? 3 : (int)(r.u32() & 3);
        for (int k = 0; k < 2; k++) {
            bool full = (r.u32() & 3) != 0;
            w.bArcs[i][k].m_fFrom = full ? 0.0f : (float)r.range(0, 359);
            w.bArcs[i][k].m_fTo = full ? 360.0f : (float)r.range(0, 359);
            full = (r.u32() & 3) != 0;
            w.aArcs[i][k].m_fFrom = full ? 0.0f : (float)r.range(0, 359);
            w.aArcs[i][k].m_fTo = full ? 360.0f : (float)r.range(0, 359);
        }
        s.P(0x9c) = w.bArcs[i];
        s.I(0xa0) = r.range(1, 2);
        s.P(0xa4) = w.aArcs[i];
        s.I(0xa8) = r.range(1, 2);
        s.arcFrom = (float)r.range(0, 359);
        s.arcTo = (float)r.range(0, 359);
        s.arcFull = (r.u32() & 1) != 0;
        s.canSee = (r.u32() & 7) != 0;
        s.nAct = s.nDeact = s.nRefresh = 0;
        Raw& n = w.sensNode[i];
        n.Zero();
        bool under = t == SENSOR_SONAR || t == SENSOR_HYDROPHONE;
        n.F(0x94) = under ? -G(r, 0, 256, 6) : G(r, -16, 256, 6);
        n.F(0x90) = G(r, -64, 64, 4);
        n.F(0x98) = G(r, -64, 64, 4);
        s.target = &n;
    }
}

int main(int argc, char** argv)
{
    if (argc != 3) {
        printf("usage: sensors_test <out dir> <samples>\n");
        return 2;
    }
    dr_init(argv[1], 0);
    int n = atoi(argv[2]);
    static World w;
    SSensorParams cfg[6];
    memcpy(cfg, g_SensorParams, sizeof cfg);          // as SensorParams.cpp's g_SensorsConfig loaded them
    {   // the loaded Sensors.cfg table and GetSensorIndex / GetSensorParams
        DrTable t = dr_table("sens.SensorParams (Sensors.cfg)", "I:row f:range f:fog f:light f:waves f:speed "
                             "f:aspect f:enemy f:noise f:height f:tracking f:decay b:crew i:index");
        for (int i = 0; i < 6; i++) {
            dr_i(t, i);
            float* f = &cfg[i].m_fRangeFactor;
            for (int k = 0; k < 11; k++)
                dr_f(t, f[k]);
            dr_b(t, cfg[i].m_bUsesCrewEfficiency);
            dr_i(t, (int)(GetSensorParams(kTypes[i]) - g_SensorParams));
        }
        for (int ty = 0; ty < 64; ty++) {
            dr_i(t, 100 + ty);
            for (int k = 0; k < 11; k++)
                dr_f(t, 0.0f);
            dr_b(t, false);
            dr_i(t, GetSensorIndex(ty));
        }
        dr_close(t);
    }
    w.ctl = new CSensorsCtl((sRuntimeInstance**)0, 0);
    for (int i = 0; i < 6; i++) {
        w.sens[i] = new FakeSensor;
        w.ctl->m_sensors[i].Assign(w.sens[i], 0, 0, 0);
    }
    w.ctl->m_bInitialized = true;
    w.ctl->m_bNoSensors = false;
    w.ctl->m_pSub = (struct SSubController*)&w.own;
    w.ctl->m_pUnit = (struct SContactUnit*)w.ownUnit;
    w.ctl->m_pRootUnit = (struct SUnitObject*)w.root.b;
    char cols[4096];
    strcpy(cols, "I:sample f:light f:moon f:waves f:heading f:pitch f:fatigue");
    for (int i = 0; i < 6; i++) {
        char b[200];
        sprintf(b, " b:s%d.active f:s%d.eff f:s%d.damage f:s%d.height f:s%d.above i:s%d.act i:s%d.deact", i, i, i, i, i,
                i, i);
        strcat(cols, b);
    }
    strcat(cols, " i:rolls i:reports i:report.flags");
    DrTable ta = dr_table("sens.Action", cols);
    strcpy(cols, "I:sample i:rolls");
    for (int k = 0; k < 6; k++) {
        char b[100];
        sprintf(b, " i:k%d.type f:k%d.chance i:k%d.terrain", k, k, k);
        strcat(cols, b);
    }
    DrTable tc = dr_table("sens.Detect chance", cols);
    strcpy(cols, "I:sample I:occluders I:terrain");
    for (int k = 0; k < 6; k++) {
        char b[40];
        sprintf(b, " F:roll%d", k);
        strcat(cols, b);
    }
    strcat(cols, " i:rolls i:reports i:flags i:time f:heading f:speed f:dirx f:dirz i:type i:side i:group i:terrain.calls");
    DrTable td = dr_table("sens.Detect decision", cols);
    DrRng r(0x5E05);
    int detected = 0, reached = 0;
    for (int smp = 0; smp < n; smp++) {
        float dt;
        int nOcc;
        Setup(w, r, cfg, dt, nOcc);
        CSensorsCtl* c = w.ctl;
        // 1. Action: environment, sensor states, the detection pass with every roll failing
        g_sns.mode = 0;
        g_sns.searchK = -1;
        SnsReset();
        w.own.all = 0;
        dr_fpu_game();
        c->CSensorsCtl::Action(dt);
        int rolls = g_sns.nCalls;
        if (getenv("SNS_DUMP") && atoi(getenv("SNS_DUMP")) == smp) {     // diagnostics: one sample's inputs
            printf("dt %.9g light %.9g moon %.9g waves %.9g fatigue %.9g real %d\n", dt, g_fSensorLight, g_fSensorMoon,
                   g_fSensorWaves, c->m_fFatigue, *(int*)((char*)GetGameplaySettings() + 0x24));
            printf("tgt pos %.9g %.9g %.9g vel %.9g %.9g w %.9g %.9g type %d sub %d vis %.9g box %.9g %.9g base %.9g\n",
                   w.tgt.F(0xb0), w.tgt.F(0xb4), w.tgt.F(0xb8), w.tgt.F(0x94), w.tgt.F(0xac), w.tgt.F(0x12c),
                   w.tgt.F(0x124), U(w.tgtUnit)->m_eType, w.tgt.kind0 != 0, w.tgt.vis, w.tgtBox.F(0x74),
                   w.tgtBox.F(0x80), w.tgtNode.F(0x60));
            printf("tgt speed %.9g f318 %.9g n %d noise %.9g props %.9g %.9g %.9g smoke %.9g %.9g own speed %.9g pos.y %.9g\n",
                   w.tgt.F(0x2a8), w.tgt.F(0x318), w.tgt.I(0x324), w.tgt.F(0x314), w.props[3], w.props[11], w.props[19],
                   w.tgt.P(0x4a0) ? w.smoke[0].h : 0.0f, w.tgt.P(0x4a4) ? w.smoke[1].h : 0.0f, w.own.F(0x2a8),
                   w.own.F(0xb4));
            for (int i = 0; i < 6; i++) {
                FakeSensor& s = *w.sens[i];
                SSensorParams& p = g_SensorParams[i];
                printf("s%d type %d on %d act %d eff %.9g dmg %.9g h %.9g range %.9g..%.9g th %.9g..%.9g aspF %.9g "
                       "noiseF %.9g period %.9g power %.9g arc %.9g sweep %.9g\n", i, s.I(0x48), *((bool*)&s + 0x4c),
                       c->m_bSensorActive[i], c->m_fEfficiency[i], c->m_fMaxRange[i], s.F(0x80), s.F(0x50),
                       s.F(0x54), s.F(0x58), s.F(0x5c), s.F(0x68), s.F(0x6c), s.F(0x70), s.F(0x74), s.F(0x78),
                       s.F(0x90));
                printf("   prm range %.9g fog %.9g light %.9g waves %.9g speed %.9g aspect %.9g enemy %.9g noise %.9g "
                       "height %.9g track %.9g decay %.9g crew %d\n", p.m_fRangeFactor, p.m_fFogFactor,
                       p.m_fLightFactor, p.m_fWavesFactor, p.m_fSpeedFactor, p.m_fAspect, p.m_fEnemySpeed,
                       p.m_fNoiseFactor, p.m_fSensorHeightFactor, p.m_fTrackingModifier, p.m_fDecayTime,
                       p.m_bUsesCrewEfficiency);
            }
            printf("contact %p flags %d age %d\n", g_sns.contact, w.contact.I(0x100), 100000 - w.contact.I(0x34));
        }
        dr_i(ta, smp);
        dr_f(ta, g_fSensorLight);
        dr_f(ta, g_fSensorMoon);
        dr_f(ta, g_fSensorWaves);
        dr_f(ta, c->m_fUnitHeading);
        dr_f(ta, c->m_fCrewEfficiency);
        dr_f(ta, c->m_fFatigue);
        for (int i = 0; i < 6; i++) {
            dr_b(ta, c->m_bSensorActive[i]);
            dr_f(ta, c->m_fEfficiency[i]);
            dr_f(ta, c->m_fMaxRange[i]);
            dr_f(ta, w.sens[i]->F(0x80));
            dr_f(ta, w.sens[i]->F(0x94));
            dr_i(ta, w.sens[i]->nAct);
            dr_i(ta, w.sens[i]->nDeact);
        }
        dr_i(ta, rolls);
        dr_i(ta, g_sns.nUpd);
        dr_i(ta, g_sns.nUpd ? (int)g_sns.upd[0].flags : -1);
        // 2. the chance of each roll: the largest float r with a report
        sUnitContact* contact = (sUnitContact*)g_sns.contact;
        unsigned long now = g_sns.now;
        dr_i(tc, smp);
        dr_i(tc, rolls);
        reached += rolls;
        for (int k = 0; k < 6; k++) {
            int type = -1, terr = 0;
            unsigned lo = 0, hi = 0x7f800000u;      // invariant: lo reports (r = 0 reports when the roll is reached)
            if (k < rolls) {
                g_sns.mode = 0;
                g_sns.searchK = k;
                g_sns.searchR = 0.0f;
                SnsReset();
                w.terrain.calls = 0;
                dr_fpu_game();
                c->Detect((SSubController*)&w.tgt, contact, U(w.tgtUnit), (CSensorsObj*)&w.holder, now, dt);
                if (g_sns.nUpd) {
                    type = (int)g_sns.upd[0].flags;
                    terr = w.terrain.calls;
                    while (hi - lo > 1) {
                        unsigned mid = lo + (hi - lo) / 2;
                        g_sns.searchR = FB(mid);
                        SnsReset();
                        dr_fpu_game();
                        c->Detect((SSubController*)&w.tgt, contact, U(w.tgtUnit), (CSensorsObj*)&w.holder, now, dt);
                        if (g_sns.nUpd)
                            lo = mid;
                        else
                            hi = mid;
                    }
                } else {
                    type = 0;             // reached the roll, but no report even at r = 0
                }
            }
            dr_i(tc, type);
            dr_f(tc, k < rolls ? FB(lo) : 0.0f);
            dr_i(tc, terr);
        }
        // 3. the decision: rolls from the generator, occluders, terrain
        g_sns.mode = 1;
        for (int k = 0; k < 8; k++)
            g_sns.rolls[k] = (float)(r.u32() >> 8) * (1.0f / 16777216.0f);
        w.own.all = &w.eAll[0];
        w.terrain.hit = (r.u32() & 7) == 0;
        SnsReset();
        w.terrain.calls = 0;
        dr_fpu_game();
        c->Detect((SSubController*)&w.tgt, contact, U(w.tgtUnit), (CSensorsObj*)&w.holder, now, dt);
        detected += g_sns.nUpd != 0;
        dr_i(td, smp);
        dr_i(td, nOcc);
        dr_i(td, w.terrain.hit);
        for (int k = 0; k < 6; k++)
            dr_f(td, g_sns.rolls[k]);
        dr_i(td, g_sns.nCalls);
        dr_i(td, g_sns.nUpd);
        SnsUpdate u;
        memset(&u, 0, sizeof u);
        if (g_sns.nUpd)
            u = g_sns.upd[0];
        dr_i(td, (int)u.flags);
        dr_i(td, (int)u.time);
        dr_f(td, u.a);
        dr_f(td, u.b);
        dr_f(td, u.dirx);
        dr_f(td, u.dirz);
        dr_i(td, u.type);
        dr_i(td, u.side);
        dr_i(td, u.group);
        dr_i(td, w.terrain.calls);
        w.own.all = 0;
    }
    dr_close(ta);
    dr_close(tc);
    dr_close(td);
    printf("%d samples, %d rolls reached, %d detected in the decision pass\n", n, reached, detected);
    return 0;
}
