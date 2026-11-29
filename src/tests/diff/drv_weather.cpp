// drv_weather.cpp - the EnvSim weather cycle (STAGE3A_WORKPLAN 6.3b, item 4): SEnvMgr::RandomWeather on random
// geometry and dates, and the frame loop of EnvSim::Action (SEnvMgr::UpdateTime + SEnvMgr::Animate, the master's
// weather timer, the weather change with its random draws, the wind turning towards its target, the waves of the
// wind, the fog blend, GlobalWind::SetWind) iterated at fixed dt, in the vanilla rules and the three community-
// patch weather variants (H.sie bad weather + random first period, Stiebler's foggy storms, OneAlex's cycle).
// usage: drv_weather <image dir> <syms.txt> <out dir> [quick]
// Built once by VS2022 (run_diff.py build_imgdrv) and run against both builds; see drvcore.h.
//
// The objects are byte buffers at the offsets of EnvSim/SEnvMgr.h, SEnvMgrNet.h (EnvMissionInfo, the game
// root's fields), Clouds.h, Rain.h, Fog.h; the game root's sea surface (+0x35C, slot 0 Rebuild) and the default
// messenger (MessageNet g_defMessenger.m_p: Post, slot 1) are fakes of this driver.  The root's SYSTEMTIME
// (+0x82C: RandomWeather's season, the community patches' hour stamps) follows SEnvMgr::m_date after each frame,
// as the game clock would.  Kernel's RandomSeed sets the same seed in both runs (EnvSim draws through Random32).
#include "drvcore.h"
#include <stddef.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPInterface.h"

#define AT(type, p, off) (*(type *)((char *)(p) + (off)))

typedef void (__cdecl *FnSeed)(unsigned);
typedef unsigned (__cdecl *FnR32)();
typedef bool (DRV_THISCALL *FnUpdateTime)(void *, void *, float);
typedef void (DRV_THISCALL *FnAnimate)(void *, void *, float);
typedef void (DRV_THISCALL *FnRandomWeather)(void *, void *, double, double, unsigned);

static FnSeed RandomSeed;
static FnR32 Random32;
static FnUpdateTime UpdateTime;
static FnAnimate Animate;
static FnRandomWeather RandomWeather;
static float *s_vWind;
static unsigned char *g_gate;          // EnvSim g_cpEnvSim (CPEnvSimGate, 0x18 bytes)

// ---------------------------------------------------------------- fakes
static void *g_msgBuf;                 // the manager's CNSEnvMgrMsg: a Post of it is a weather change
static int g_posts, g_weatherPosts, g_rebuilds;
static bool __fastcall FakePost(void *self, void *edx, void *msg, float delay, unsigned r)
{
    (void)self; (void)edx; (void)delay; (void)r;
    g_posts++;
    if ((char *)msg >= (char *)g_msgBuf && (char *)msg < (char *)g_msgBuf + 0xE0)   // (IMessage * of the message: a base at an offset)
        g_weatherPosts++;
    return true;
}
static void __fastcall FakeUnexpected(void *self, void *edx)
{
    (void)self; (void)edx;
    printf("drv_weather: unexpected messenger call\n");
    fflush(stdout);
    exit(5);
}
static void __fastcall FakeRebuild(void *self, void *edx) { (void)self; (void)edx; g_rebuilds++; }
static void *g_msgrVtbl[18];
static void *g_msgr[2] = { g_msgrVtbl, 0 };
static void *g_waveVtbl[1] = { (void *)FakeRebuild };

// ---------------------------------------------------------------- the state
struct World {
    unsigned char mgr[0x500], root[0x900], posObj[0x2250], mission[0x27A0], foam[0x80], ships[0x400],
        shipList[0x40], clouds[0x170], msg[0xE0], tmsg[0x40], owner[0x540];
    float pos[0x20], cam[0x20];
    unsigned char *rain;
};
static World *W;

struct Run {
    const char *name;
    int variant;          // 0 vanilla, 1 H.sie bad weather + random first period, 2 Stiebler, 3 OneAlex
    float dt;
    double seconds;
    unsigned seed;
    int date[3];          // y m d
    float hour;
    double x, z;          // scene units (10 m): z * 8.3333e-5 = degrees of latitude
    float startWind, endWind, heading;
    float timer;          // m_fWeatherTimer at the start
};

static CPPluginOptions g_opt;

static void SetGate(int variant)
{
    memset(&g_opt, 0, sizeof g_opt);
    g_opt.size = sizeof g_opt;
    g_opt.badWeatherMaxFogPeriods = 3.0f;
    g_opt.badWeatherMaxStormPeriods = 5.0f;
    g_opt.fixFoggyStormsMonthWrap = 1;
    g_opt.fixFoggyStormsRainTime = 0;
    g_opt.fixFoggyStormsCycleRewind = 1;
    g_opt.foggyStormsMinWind = 3.0f;
    g_opt.foggyStormsPolarMinWind = 7.5f;
    g_opt.foggyStormsRainFogHours = 72;
    g_opt.foggyStormsResetWind = 3.0f;
    g_opt.foggyStormsRainFogChanges = 2;
    g_opt.foggyStormsCalmWindMax = 3;
    g_opt.foggyStormsRerollWindMax = 15;
    unsigned char *g = g_gate;
    memset(g, 0, 0x18);
    if (variant == 0)
        return;
    AT(const CPPluginOptions *, g, 4) = &g_opt;
    if (variant == 1) {                    // [HSie] BadWeatherFix + RandomFirstWeatherPeriod
        g[1] = 1;
        g[2] = 1;
    } else if (variant == 2) {             // [Stiebler] FoggyStormsWeather (GWX), RandomFirstWeatherPeriod
        g[2] = 1;
        g[3] = 1;
        g[8] = 1;                          // FixFoggyStormsMonthWrap
        AT(float, g, 0xC) = 3.0f;
        AT(float, g, 0x10) = 7.5f;
        g[0x14] = 1;
    } else {                               // OneAlex: FoggyStormsVariant=1, ChangeHours=18, MinWind 0, Polar 5
        g_opt.foggyStormsVariant = 1;
        g_opt.foggyStormsChangeHours = 18;
        g_opt.foggyStormsMinWind = 0.0f;
        g_opt.foggyStormsPolarMinWind = 5.0f;
        g[3] = 1;
        g[0xA] = 1;
        g[0xB] = 1;
        AT(float, g, 0xC) = 0.0f;
        AT(float, g, 0x10) = 5.0f;
        g[0x14] = 1;
    }
}

static void SyncRootTime()
{
    unsigned short *st = (unsigned short *)(W->root + 0x82C);
    int *d = (int *)(W->mgr + 0x0C);
    st[0] = (unsigned short)d[0];
    st[1] = (unsigned short)d[1];
    st[2] = 0;
    st[3] = (unsigned short)d[2];
    st[4] = (unsigned short)d[3];
    st[5] = (unsigned short)d[4];
    st[6] = (unsigned short)d[5];
}

static void Setup(const Run &r)
{
    unsigned char *rain = W->rain;
    memset(W, 0, sizeof *W);
    memset(rain, 0, 0xFAD0);
    W->rain = rain;
    unsigned char *m = W->mgr, *root = W->root;
    // the game root
    AT(void *, root, 0xC4) = W->posObj;
    AT(float *, W->posObj, 0x2240) = W->pos;
    W->pos[0x17] = (float)r.x;
    W->pos[0x19] = (float)r.z;
    AT(float *, root, 0x7F8) = W->cam;
    AT(void *, root, 0x7EC) = W->ships;
    AT(void *, root, 0x7E4) = W->mission;
    AT(void *, root, 0x79C) = W->shipList;           // EnvShipList, m_nCount 0 (the 10 s check walks nothing)
    AT(void *, root, 0x5F8) = W->foam;
    AT(void *, root, 0x35C) = g_waveVtbl;            // the embedded sea surface (IEnvWaveSurface)
    AT(float, root, 0x37C) = 1.0f;
    AT(float, root, 0x380) = 1.0f;
    // the mission's weather (EnvMissionInfo)
    AT(int, W->mission, 0x275C) = 1;                 // fog
    AT(int, W->mission, 0x2764) = 1;                 // clouds
    AT(int, W->mission, 0x2774) = (int)r.heading;
    AT(float, W->mission, 0x2778) = r.startWind;
    AT(int, W->mission, 0x2780) = 12;
    // the manager
    float t0 = r.hour * 3600.0f;
    AT(float, m, 0x08) = t0;
    int dv[7] = { r.date[0], r.date[1], r.date[2], (int)r.hour, (int)(r.hour * 60) % 60, 0, 0 };
    memcpy(m + 0x0C, dv, sizeof dv);
    memcpy(m + 0x28, dv, sizeof dv);
    memcpy(m + 0x44, dv, sizeof dv);
    AT(bool, m, 0x60) = false;                        // m_bUseControllersWeatherData: the mission's weather rules
    AT(float, m, 0x70) = (float)(r.x * 8.3333e-05 * 0.017453292);
    AT(float, m, 0x74) = (float)(r.z * 8.3333e-05 * 0.017453292);
    AT(float, m, 0x78) = 60.0f;
    AT(float, m, 0x7C) = t0;
    AT(float, m, 0xC4) = 2000.0f;
    AT(float, m, 0xC8) = 1800.0f;
    AT(float, m, 0xD0) = 1.0f;
    AT(float, m, 0xD8) = 10.0f;
    // WavesProperties (the constructor's wind keys 0 / 4 / 8 / 15 m/s, scene.dat-like values)
    for (int i = 0; i < 4; i++) {
        float *w = (float *)(m + 0x1A4 + i * 0x3C);
        static const float ws[4] = { 0.0f, 4.0f, 8.0f, 15.0f };
        w[0] = ws[i];
        w[1] = 0.5f + i * 0.75f; w[2] = 0.2f + i * 0.4f; w[3] = 0.5f + i * 0.75f; w[4] = 1.0f + i * 0.2f;
        w[5] = 1.0f + i; w[6] = 2.0f + i * 0.5f; w[7] = 0.3f + i * 0.1f;
        w[8] = 0.8f - i * 0.1f;
        AT(int, w, 0x24) = 2 + 2 * i;
        w[10] = 0.1f + i * 0.3f; w[11] = 0.5f + i * 0.5f; w[12] = 1.0f - i * 0.15f; w[13] = 0.05f * i;
        w[14] = 5.0f + i;
    }
    AT(float, m, 0x2B4) = 0.04f;                     // m_fFoamWindSpeed
    // FogTable: speed 1/300 per s, four types with their own parameters
    unsigned char *fog = m + 0x2B8;
    AT(int, fog, 0) = 1;
    AT(int, fog, 4) = 1;
    AT(float, fog, 8) = 1.0f / 300.0f;
    AT(float, fog, 0x10) = 1.0f;
    for (int i = 0; i < 4; i++) {
        float *p = (float *)(fog + 0x14 + i * 0x2C);
        p[0] = 0.5f / (1 + i); p[1] = 2.0f / (1 + i); p[2] = -0.004f; p[3] = 0.018f * (1 + i);
        p[4] = 0.9f - 0.1f * i; p[5] = 0.95f - 0.05f * i; p[6] = 2.0f; p[7] = 2.1f; p[8] = 0.3f; p[9] = 1.0f;
        p[10] = 0.25f * i;
    }
    // Clouds and Rain: their fields only (no textures: Clouds::Action, Rain::Action are not run)
    AT(void *, m, 0x388) = W->clouds;
    AT(void *, m, 0x390) = W->rain;
    AT(int, W->clouds, 0x54) = 1;
    AT(int, W->clouds, 0x68) = 1;
    AT(int, W->clouds, 0x80) = 1;
    for (int i = 0; i < 3; i++) {
        AT(float, W->clouds, 0x110 + i * 0xC + 4) = 1.0f - 0.3f * i;     // GlobalReflectionIntensity
        AT(float, W->clouds, 0x110 + i * 0xC + 8) = 0.6f + 0.15f * i;    // GlobalFresnel
    }
    AT(void *, m, 0x394) = root;
    AT(float, m, 0x3B0) = 0.5f;                      // WindHeadingChangeSpeed (deg/s)
    AT(float, m, 0x3B4) = 0.05f;                     // WindSpeedChangeSpeed (m/s per s)
    AT(float, m, 0x3B8) = r.timer;
    AT(int, m, 0x3C0) = 1;
    AT(float, m, 0x3C8) = r.heading;
    AT(float, m, 0x3CC) = r.startWind;
    AT(float, m, 0x3D0) = r.heading;
    AT(float, m, 0x3D4) = r.endWind;
    AT(float, m, 0x3DC) = 0.45f;
    AT(float, m, 0x3E0) = 15.0f;
    AT(void *, m, 0x400) = W->msg;
    AT(void *, m, 0x404) = W->tmsg;
    AT(void *, m, 0x40C) = W->owner;
    AT(int, W->owner, 0x53C) = 1;                    // EnvSim::m_nTimeScale (dt below is the scaled one)
    AT(bool, m, 0x4DB) = true;                       // m_bMaster (single player)
    g_msgBuf = W->msg;
    g_posts = g_weatherPosts = g_rebuilds = 0;
    SyncRootTime();
}

// per-step record: (name, kind, table, object, offset).  Table 0 = weather.cycle (the clock, the weather, the
// wind in degrees and m/s: compared in ulps of each column's range), 1 = weather.unit (the values of magnitude
// <= ~6 that are differences of nearly equal terms or near zero: season, storm, fog blend, unit vectors, the
// sea's interpolated parameters; compared absolute).  The sea's large-wave harmonics (a 0.1 hysteresis that
// triggers IEnvWaveSurface::Rebuild) are in weather.sea, one row per rebuild.
struct Field { const char *name; char kind; int table; int obj; int off; };
enum { O_MGR, O_ROOT, O_CLOUDS, O_RAIN, O_FOAM, O_WIND, O_MISSION };
static const Field kFields[] = {
    { "m_fTime", 'f', 0, O_MGR, 0x08 }, { "m_date.day", 'i', 0, O_MGR, 0x14 }, { "m_date.hour", 'i', 0, O_MGR, 0x18 },
    { "m_fWeatherTimer", 'f', 0, O_MGR, 0x3B8 }, { "m_nCloudsType", 'i', 0, O_MGR, 0x3C0 },
    { "m_nPrecipitation", 'i', 0, O_MGR, 0x3C4 }, { "wind heading", 'f', 0, O_MGR, 0x3C8 },
    { "wind speed", 'f', 0, O_MGR, 0x3CC }, { "target heading", 'f', 0, O_MGR, 0x3D0 },
    { "target speed", 'f', 0, O_MGR, 0x3D4 }, { "m_fMinWindSpeed", 'f', 0, O_MGR, 0x3DC },
    { "fog current", 'i', 0, O_MGR, 0x2B8 }, { "fog target", 'i', 0, O_MGR, 0x2BC },
    { "mission clouds", 'i', 0, O_MISSION, 0x2764 }, { "mission precipitation", 'i', 0, O_MISSION, 0x276C },
    { "mission fog", 'i', 0, O_MISSION, 0x275C }, { "mission weather hours", 'i', 0, O_MISSION, 0x2780 },
    { "clouds change to", 'i', 0, O_CLOUDS, 0x68 }, { "clouds wind speed", 'f', 0, O_CLOUDS, 0x60 },
    { "foam wind", 'f', 0, O_FOAM, 0x78 },
    { "m_f3d8 (storm)", 'f', 1, O_MGR, 0x3D8 }, { "m_fSeason", 'f', 1, O_MGR, 0x3E4 },
    { "fog blend", 'f', 1, O_MGR, 0x2C4 }, { "fog scale", 'f', 1, O_MGR, 0x2C8 },
    { "clouds wind dir0", 'f', 1, O_CLOUDS, 0x58 }, { "clouds wind dir1", 'f', 1, O_CLOUDS, 0x5C },
    { "clouds wind angle", 'f', 1, O_CLOUDS, 0x164 }, { "clouds fog G", 'f', 1, O_CLOUDS, 0x70 },
    { "clouds fog A", 'f', 1, O_CLOUDS, 0x74 }, { "clouds fog B", 'f', 1, O_CLOUDS, 0x78 },
    { "rain target", 'f', 1, O_RAIN, 0x78 },
    { "sea scale x", 'f', 1, O_ROOT, 0x36C }, { "sea scale y", 'f', 1, O_ROOT, 0x370 },
    { "sea scale z", 'f', 1, O_ROOT, 0x374 }, { "sea normal", 'f', 1, O_ROOT, 0x388 },
    { "sea bump u", 'f', 1, O_ROOT, 0x37C }, { "sea bump v", 'f', 1, O_ROOT, 0x380 },
    { "sea bump amp", 'f', 1, O_ROOT, 0x384 }, { "sea fresnel", 'f', 1, O_ROOT, 0x3AC },
    { "sea large coef", 'f', 1, O_ROOT, 0x3DC }, { "sea speed", 'f', 1, O_ROOT, 0x3F4 },
    { "sea refl", 'f', 1, O_ROOT, 0x3BC }, { "sea refl bias", 'f', 1, O_ROOT, 0x3C0 },
    { "sea wind coef", 'f', 1, O_ROOT, 0x3C8 },
    { "GlobalWind x", 'f', 1, O_WIND, 0 }, { "GlobalWind y", 'f', 1, O_WIND, 4 }, { "GlobalWind z", 'f', 1, O_WIND, 8 },
};
static const int kNF = sizeof kFields / sizeof kFields[0];

static unsigned char *Obj(int o)
{
    switch (o) {
    case O_MGR: return W->mgr;
    case O_ROOT: return W->root;
    case O_CLOUDS: return W->clouds;
    case O_RAIN: return W->rain;
    case O_FOAM: return W->foam;
    case O_WIND: return (unsigned char *)s_vWind;
    default: return W->mission;
    }
}

static const int kEvents = 96, kRebuilds = 512;

static DrTable OpenFields(const char *prefix, const char *run, int table)
{
    char cols[8192] = "I:step";
    for (int i = 0; i < kNF; i++) {
        if (kFields[i].table != table)
            continue;
        strcat(cols, kFields[i].kind == 'f' ? " f:" : " i:");
        char *p = cols + strlen(cols);
        strcat(cols, kFields[i].name);
        for (; *p; p++)                             // spaces separate the .cols entries
            if (*p == ' ')
                *p = '_';
    }
    if (table == 0)
        strcat(cols, " i:weather_changes");
    char tname[256];
    sprintf(tname, "%s %s", prefix, run);
    return dr_table(tname, cols);
}

static void WriteFields(DrTable &t, int table, long k)
{
    dr_i(t, (int)k);
    for (int i = 0; i < kNF; i++)
        if (kFields[i].table == table) {
            unsigned v = AT(unsigned, Obj(kFields[i].obj), kFields[i].off);
            fwrite(&v, 4, 1, t.f);
        }
    if (table == 0)
        dr_i(t, g_weatherPosts);
}

static void DoRun(const Run &r, int quick)
{
    SetGate(r.variant);
    Setup(r);
    double secs = quick ? r.seconds / 10 : r.seconds;
    long steps = (long)(secs / r.dt + 0.5);
    long every = steps / 1500 > 0 ? steps / 1500 : 1;
    DrTable t = OpenFields("weather.cycle", r.name, 0);
    DrTable tu = OpenFields("weather.unit", r.name, 1);
    char tname[256];
    sprintf(tname, "weather.changes %s", r.name);
    // one row per weather change (the Post of the weather message): its frame, the new weather; timer_after is
    // the timer test's overshoot t - period (the margin of the timer decision, <= dt)
    DrTable te = dr_table(tname, "I:k i:frame i:clouds i:precipitation i:fog_target i:hours "
                                 "f:timer_after f:target_speed f:target_heading f:rain_target");
    sprintf(tname, "weather.sea %s", r.name);
    // one row per IEnvWaveSurface::Rebuild (UpdateWaves: |harmonics - stored| > 0.1): its frame and the value
    DrTable ts = dr_table(tname, "I:k i:frame f:harmonics f:wind_speed");
    int nev = 0, nreb = 0;
    RandomSeed(r.seed);
    __try {
        for (long k = 0; k < steps; k++) {
            int before = g_weatherPosts, rb = g_rebuilds;
            DrvFpu();
            UpdateTime(W->mgr, 0, r.dt);
            DrvFpu();
            Animate(W->mgr, 0, r.dt);
            DrvFpu();
            SyncRootTime();
            unsigned char *m = W->mgr;
            if (g_weatherPosts != before && nev < kEvents) {
                dr_i(te, nev); dr_i(te, (int)k); dr_i(te, AT(int, W->clouds, 0x68)); dr_i(te, AT(int, m, 0x3C4));
                dr_i(te, AT(int, m, 0x2BC)); dr_i(te, AT(int, W->mission, 0x2780));
                dr_f(te, AT(float, m, 0x3B8)); dr_f(te, AT(float, m, 0x3D4)); dr_f(te, AT(float, m, 0x3D0));
                dr_f(te, AT(float, W->rain, 0x78));
                nev++;
            }
            if (g_rebuilds != rb && nreb < kRebuilds) {
                dr_i(ts, nreb); dr_i(ts, (int)k); dr_f(ts, AT(float, W->root, 0x3D8)); dr_f(ts, AT(float, m, 0x3CC));
                nreb++;
            }
            if (k % every == every - 1 || k == steps - 1) {
                WriteFields(t, 0, k);
                WriteFields(tu, 1, k);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        printf("drv_weather: fault %08lx in %s\n", GetExceptionCode(), r.name);
        exit(6);
    }
    for (; nev < kEvents; nev++) {               // fixed row counts: unused rows -1 / 0
        dr_i(te, nev);
        for (int i = 0; i < 5; i++) dr_i(te, -1);
        for (int i = 0; i < 4; i++) dr_f(te, 0.0f);
    }
    for (; nreb < kRebuilds; nreb++) {
        dr_i(ts, nreb); dr_i(ts, -1); dr_f(ts, 0.0f); dr_f(ts, 0.0f);
    }
    dr_close(t);
    dr_close(tu);
    dr_close(te);
    dr_close(ts);
    printf("%s: %ld steps, %d changes, %d rebuilds; ", r.name, steps, g_weatherPosts, g_rebuilds);
}

// RandomWeather alone: random positions (all latitudes), dates, seeds
static void RandomWeatherTable(int n)
{
    DrRng rng(0x5EA5);
    DrTable t = dr_table("weather.RandomWeather", "D:x D:z U:seed I:month I:day f:season f:storm f:min_wind "
                                                  "f:max_wind i:clouds i:precipitation i:hours i:fogvar d:lon d:lat");
    SetGate(0);
    for (int k = 0; k < n; k++) {
        Run r = { "rw", 0, 1.0f, 0, 0, { 1941, 1, 1 }, 12.0f, 0, 0, 5, 5, 90, 0 };
        Setup(r);
        double x = dr_grid(rng, -2600000.0, 2600000.0, 4);
        double z = (k & 3) == 0 ? dr_grid(rng, -300000.0, 300000.0, 4) : dr_grid(rng, -1000000.0, 1000000.0, 4);
        unsigned seed = rng.u32();
        int month = rng.range(1, 12), day = rng.range(1, 31);
        AT(unsigned short, W->root, 0x82E) = (unsigned short)month;
        AT(unsigned short, W->root, 0x832) = (unsigned short)day;
        DrvFpu();
        RandomWeather(W->mgr, 0, x, z, seed);
        DrvFpu();
        unsigned char *m = W->mgr;
        dr_d(t, x); dr_d(t, z); dr_u(t, seed); dr_i(t, month); dr_i(t, day);
        dr_f(t, AT(float, m, 0x3E4)); dr_f(t, AT(float, m, 0x3D8)); dr_f(t, AT(float, m, 0x3DC));
        dr_f(t, AT(float, m, 0x3E0)); dr_i(t, AT(int, W->mission, 0x2764)); dr_i(t, AT(int, W->mission, 0x276C));
        dr_i(t, AT(int, W->mission, 0x2780)); dr_i(t, AT(int, W->mission, 0x2760));
        dr_d(t, AT(double, m, 0x3E8)); dr_d(t, AT(double, m, 0x3F0));
    }
    dr_close(t);
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: drv_weather <image dir> <syms.txt> <out dir> [quick]\n");
        return 2;
    }
    int quick = argc > 4 && !strcmp(argv[4], "quick");
    int rc = DrvLoad(argv[1], argv[2]);
    if (rc)
        return rc;
    dr_init(argv[3], quick);
    RandomSeed = (FnSeed)DrvSym("Kernel!?RandomSeed@@YAXI@Z");
    Random32 = (FnR32)DrvSym("Kernel!?Random32@@YAIXZ");
    UpdateTime = (FnUpdateTime)DrvSym("EnvSim!?UpdateTime@SEnvMgr@@QAE_NM@Z");
    Animate = (FnAnimate)DrvSym("EnvSim!?Animate@SEnvMgr@@QAEXM@Z");
    RandomWeather = (FnRandomWeather)DrvSym("EnvSim!?RandomWeather@SEnvMgr@@QAEXNNI@Z");
    s_vWind = (float *)DrvGlobal("EnvSim!?s_vWind@GlobalWind@@2PAMA", 12);
    g_gate = (unsigned char *)DrvGlobal("EnvSim!?g_cpEnvSim@@3UCPEnvSimGate@@A", 0x18);
    void **defm = (void **)DrvGlobal("MessageNet!?g_defMessenger@MsgNet@@3UCDefaultMessenger@1@A", 4);
    for (int i = 0; i < 18; i++)
        g_msgrVtbl[i] = (void *)FakeUnexpected;
    g_msgrVtbl[1] = (void *)FakePost;
    *defm = g_msgr;                                  // GetDefaultMessenger() returns the fake
    W = new World;
    W->rain = new unsigned char[0xFAD0];
    RandomWeatherTable(quick ? 2000 : 20000);
    // Dates with short weather periods (midsummer: max(0.1, 1 - w) * 96 h = 9.6 h) so that a run sees many changes;
    // the timer starts near the period where the rules leave it (vanilla; the community-patch variants start at 0:
    // H.sie's random first period).  The last run starts on 1 October with the timer at 46.5 h: RandomWeather's
    // period is 47 h in VC7.1 and 48 h in VS2022 on that day (weather.RandomWeather's hours flip).
    static const Run runs[] = {
        // name                    var dt          seconds  seed    date               hour   x        z (10 m)  wind  target hdg  timer
        { "vanilla 30Hz 12h",        0, 1.0f / 30,   43200, 0x1001, { 1941, 6, 20 },  6.0f, -150000,  660000, 4, 6,  90, 31000 },
        { "vanilla 1s 3d",           0, 1.0f,       259200, 0x1002, { 1942, 6, 12 }, 22.0f,  300000,  540000, 9, 3, 250, 20000 },
        { "vanilla 10s 20d",         0, 10.0f,     1728000, 0x1003, { 1943, 6, 1 },   0.0f, -400000,  760000, 12, 14, 10, 0 },
        { "hsie 30Hz 12h",           1, 1.0f / 30,   43200, 0x2001, { 1941, 6, 20 },  6.0f, -150000,  660000, 4, 6,  90, 0 },
        { "hsie 1s 3d",              1, 1.0f,       259200, 0x2002, { 1940, 12, 14 }, 12.0f, 100000, -600000, 2, 8, 180, 0 },
        { "hsie 10s 20d",            1, 10.0f,     1728000, 0x2003, { 1944, 12, 5 }, 18.0f,  600000, -660000, 14, 1, 300, 0 },
        { "stiebler 30Hz 12h",       2, 1.0f / 30,   43200, 0x3001, { 1942, 6, 25 },  3.0f, -200000,  720000, 15, 15, 45, 0 },
        { "stiebler 1s 3d",          2, 1.0f,       259200, 0x3002, { 1943, 7, 15 },  9.0f,   50000,  610000, 6, 12, 200, 0 },
        { "stiebler 10s 20d",        2, 10.0f,     1728000, 0x3003, { 1941, 6, 10 }, 14.0f, -500000,  800000, 10, 10, 330, 0 },
        { "onealex 30Hz 12h",        3, 1.0f / 30,   43200, 0x4001, { 1942, 8, 8 },  20.0f, -100000,  650000, 3, 3, 120, 0 },
        { "onealex 1s 3d",           3, 1.0f,       259200, 0x4002, { 1939, 10, 12 }, 1.0f,  250000,  580000, 7, 9, 270, 0 },
        { "onealex 10s 20d",         3, 10.0f,     1728000, 0x4003, { 1944, 1, 5 },  16.0f, -350000,  300000, 11, 5, 5, 0 },
        { "vanilla 10s 1 Oct",       0, 10.0f,      345600, 0x5001, { 1942, 10, 1 },  0.0f,  120000,  576000, 6, 8, 60, 167400 },
    };
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; i++)
        DoRun(runs[i], quick);
    printf("done\n");
    return 0;
}
