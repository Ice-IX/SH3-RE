// Unit tests for CommunityPatches/CPInterface.cpp (package N1, docs/community-patches/N1.md): the plugin options
// (CPPluginOptions) mapped from the parsed communitypatches.ini, the exported CP_GetInterface and the live
// state's layout (CPLiveState = H.sie's .pdata block).  Built with the original toolchain and
// CP_ENABLED; this test exe exports CP_GetInterface itself, so CPFindInterface (the plugins'
// lookup, CPInterface.h) is tested against it as a plugin inside sh3.exe would find it.
// Cases: ini missing, Enabled=0, the shipped default file, every (plugin) switch flipped one at a time
// (exactly its field changes), every (plugin) number set to its own value, NightVisionInExe, the user folder
// name, the interface before and after start-up, Startup itself, the layout.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CommunityPatches.h"
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPShared.h"
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPInterface.h"

using namespace CommunityPatches;

extern "C" const CPInterface* __cdecl CP_GetInterface();
struct CGuiDials;
extern CGuiDials* g_pGuiDials;                  // stand-in: stub_exe_globals.cpp

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static char g_dir[MAX_PATH];
static const char* g_dist = "communitypatches.ini";    // the shipped file (argv[1])

static const char* TempIni(const char* name, const char* text)
{
    static char path[MAX_PATH + 64];
    sprintf(path, "%s%s", g_dir, name);
    FILE* f = fopen(path, "w");
    if (f) {
        fputs(text, f);
        fclose(f);
    }
    return path;
}

// The expected mapping: ini key -> its field in CPPluginOptions (the keys marked "(plugin)").
struct Map { const char* section; const char* key; unsigned offset; };
#define PO(f) (unsigned)offsetof(CPPluginOptions, f)
static const Map kSwitches[] = {
    { "HSie", "NightVisionFix", PO(nightVisionFix) },      // (with NightVisionInExe=0)
    { "HSie", "BadWeatherFix", PO(badWeatherFix) },
    { "HSie", "RandomFirstWeatherPeriod", PO(randomFirstWeatherPeriod) },
    { "Stiebler", "FoggyStormsWeather", PO(foggyStormsWeather) },
    { "HSie", "ExternalTorpedoReload", PO(externalTorpedoReload) },
    { "HSie", "InternalTorpedoReload", PO(internalTorpedoReload) },
    { "HSie", "WolfpackMod", PO(wolfpackSensor) },
    { "HSie", "BatteryFullDrain", PO(batteryFullDrain) },
    { "Stiebler", "ShipSpeedWind", PO(shipSpeedWind) },
    { "Stiebler", "ShallowWaterAsdic", PO(shallowWaterAsdic) },
    { "Stiebler", "SmokeOnHorizon", PO(smokeOnHorizonSpeech) },
    { "Stiebler", "AirTorpedoFido", PO(fidoSpeech) },
    { "Stiebler", "FixSpeechRepeat", PO(fixSpeechRepeat) },
    { "Stiebler", "FixSpeechVoicePrefix", PO(fixSpeechVoicePrefix) },
    { "Stiebler", "FixFoggyStormsMonthWrap", PO(fixFoggyStormsMonthWrap) },   // COL-29
    { "Stiebler", "FixFoggyStormsRainTime", PO(fixFoggyStormsRainTime) },     // COL-29 part 2
    { "Stiebler", "FixFoggyStormsCycleRewind", PO(fixFoggyStormsCycleRewind) },   // the cycle after an older save
    { "HSie", "FixReloadDepthOwnBoat", PO(fixReloadDepthOwnBoat) },
};
static const Map kNumbers[] = {
    { "HSie", "NightVisionFactor", PO(nightVisionFactor) },
    { "HSie", "BadWeatherMaxFogPeriods", PO(badWeatherMaxFogPeriods) },
    { "HSie", "BadWeatherMaxStormPeriods", PO(badWeatherMaxStormPeriods) },
    { "HSie", "CollisionDamageFactor", PO(collisionDamageFactor) },
    { "HSie", "InternalReloadMinDepth", PO(internalReloadMinDepth) },
    { "HSie", "BatteryMinDrainW", PO(batteryMinDrainW) },
    { "Stiebler", "FoggyStormsMinWind", PO(foggyStormsMinWind) },
    { "Stiebler", "FoggyStormsPolarMinWind", PO(foggyStormsPolarMinWind) },
    { "Stiebler", "FoggyStormsResetWind", PO(foggyStormsResetWind) },
};
// the whole-number parameters of [Stiebler] FoggyStormsWeather (FoggyStormsVariant is a byte: TestWeatherParams)
static const Map kWholeNumbers[] = {
    { "Stiebler", "FoggyStormsChangeHours", PO(foggyStormsChangeHours) },
    { "Stiebler", "FoggyStormsRainFogHours", PO(foggyStormsRainFogHours) },
    { "Stiebler", "FoggyStormsRainFogChanges", PO(foggyStormsRainFogChanges) },
    { "Stiebler", "FoggyStormsCalmWindMax", PO(foggyStormsCalmWindMax) },
    { "Stiebler", "FoggyStormsRerollWindMax", PO(foggyStormsRerollWindMax) },
};

static const OptionDesc* Find(const char* section, const char* key)
{
    int n;
    const OptionDesc* d = Options(&n);
    for (int i = 0; i < n; i++)
        if (strcmp(d[i].section, section) == 0 && strcmp(d[i].key, key) == 0)
            return &d[i];
    return 0;
}

static bool IsZeroFrom(const CPPluginOptions& p, unsigned from)
{
    for (unsigned i = from; i < sizeof(p); i++)
        if (((const unsigned char*)&p)[i])
            return false;
    return true;
}

static void CheckAllOff(const CPPluginOptions& p)
{
    CPPluginOptions z;
    memset(&z, 0, sizeof(z));
    z.size = sizeof(z);
    z.collisionDamageFactor = 1.0f;
    CHECK(memcmp(&p, &z, sizeof(p)) == 0);      // every switch / number 0, the factor 1.0, the name ""
}

static void TestMissingAndDisabled()
{
    CommunityPatchOptions o;
    CPPluginOptions p;
    memset(&p, 0x5a, sizeof(p));
    CHECK(Load(TempIni("..\\no_such_dir\\communitypatches.ini", ""), o) == kFileMissing);
    PluginOptionsOf(o, &p);
    CheckAllOff(p);
    // Enabled=0 with every (plugin) switch on in the file: still all off
    CHECK(Load(TempIni("cpi_off.ini", "[General]\nEnabled=0\n[HSie]\nExternalTorpedoReload=1\nWolfpackMod=1\n"
                       "CollisionDamageFactor=8\n[Stiebler]\nShipSpeedWind=1\n[Misc]\nUserFolderName=KC\n"), o) == kDisabled);
    memset(&p, 0x5a, sizeof(p));
    PluginOptionsOf(o, &p);
    CheckAllOff(p);
    // a parsed set with enabled = false (whatever else it holds) maps to all off
    SetGwxDefaults(o);
    o.general.enabled = false;
    PluginOptionsOf(o, &p);
    CheckAllOff(p);
}

static void TestShipped(const char* dist)
{
    CommunityPatchOptions o;
    CPPluginOptions p;
    CHECK(Load(dist, o) == kLoaded);
    PluginOptionsOf(o, &p);
    CHECK(p.size == sizeof(CPPluginOptions));
    // GWX: NightVisionFix 0, BadWeatherFix 0, RandomFirstWeatherPeriod 1, FoggyStormsWeather 1
    CHECK(!p.nightVisionFix && !p.badWeatherFix && p.randomFirstWeatherPeriod && p.foggyStormsWeather);
    CHECK(p.nightVisionFactor == 0.5f && p.badWeatherMaxFogPeriods == 3.0f && p.badWeatherMaxStormPeriods == 5.0f);
    CHECK(p.collisionDamageFactor == 8.0f);
    CHECK(p.externalTorpedoReload && p.internalTorpedoReload && p.wolfpackSensor && p.batteryFullDrain);
    CHECK(p.shipSpeedWind && !p.shallowWaterAsdic);
    CHECK(p.internalReloadMinDepth == 16.0f && p.batteryMinDrainW == 22000.0f);
    CHECK(p.smokeOnHorizonSpeech && !p.fidoSpeech && p._reservedFm == 0);     // (IniParserFix: [Stability] now)
    CHECK(strcmp(p.userFolderName, "KC") == 0);
    for (unsigned i = PO(userFolderName) + 2; i < PO(fixSpeechRepeat); i++)
        CHECK(((unsigned char*)&p)[i] == 0);                    // the name's terminator and zero fill
    CHECK(p.fixSpeechRepeat == 1 && p.fixReloadDepthOwnBoat == 1 && p.fixSpeechVoicePrefix == 1 && p.fixFoggyStormsMonthWrap == 1);
    CHECK(p.fixFoggyStormsRainTime == 0 && p.fixFoggyStormsCycleRewind == 1 && p._padEnd[0] == 0);   // COL-29 part 2: off as shipped
    // the parameters of FoggyStormsWeather as shipped: Stiebler's / GWX's weather
    CHECK(p.foggyStormsVariant == 0 && p.foggyStormsChangeHours == 0 && p.foggyStormsMinWind == 3.0f);
    CHECK(p.foggyStormsPolarMinWind == 7.5f && p.foggyStormsRainFogHours == 72 && p.foggyStormsResetWind == 3.0f);
    CHECK(p.foggyStormsRainFogChanges == 2 && p.foggyStormsCalmWindMax == 3 && p.foggyStormsRerollWindMax == 15);
    CHECK(p._padSim[0] == 0 && p._padSim[1] == 0 && p._padFm == 0);
}

// One switch at a time against the shipped defaults: exactly its byte changes (0 <-> 1), nothing else.
static void TestSwitchesOneByOne()
{
    CommunityPatchOptions base;
    CPPluginOptions pb;
    CHECK(Load(TempIni("cpi_base.ini", "[HSie]\nNightVisionInExe=0\n"), base) == kLoaded);
    PluginOptionsOf(base, &pb);
    for (int i = 0; i < (int)(sizeof(kSwitches) / sizeof(kSwitches[0])); i++) {
        const Map& m = kSwitches[i];
        const OptionDesc* d = Find(m.section, m.key);
        CHECK(d && d->type == kBool);
        if (!d)
            continue;
        CommunityPatchOptions o = base;
        bool* b = (bool*)((char*)&o + d->offset);
        *b = !*b;
        CPPluginOptions p;
        PluginOptionsOf(o, &p);
        unsigned char want = *b ? 1 : 0;
        int changed = 0;
        for (unsigned k = 0; k < sizeof(p); k++)
            if (((unsigned char*)&p)[k] != ((unsigned char*)&pb)[k])
                changed++;
        if (((unsigned char*)&p)[m.offset] != want || changed != 1) {
            printf("FAIL: [%s] %s -> CPPluginOptions+%#x = %d (want %d), %d byte(s) changed\n", m.section, m.key,
                   m.offset, ((unsigned char*)&p)[m.offset], want, changed);
            g_failures++;
        }
    }
    // the (plugin) switches are the only ones that reach the plugins: every other bool of the table flipped
    int n;
    const OptionDesc* d = Options(&n);
    for (int k = 0; k < n; k++) {
        if (d[k].type != kBool || strcmp(d[k].key, "Enabled") == 0 || strcmp(d[k].key, "NightVisionInExe") == 0)
            continue;
        bool listed = false;
        for (int i = 0; i < (int)(sizeof(kSwitches) / sizeof(kSwitches[0])); i++)
            listed = listed || (strcmp(kSwitches[i].section, d[k].section) == 0 && strcmp(kSwitches[i].key, d[k].key) == 0);
        if (listed)
            continue;
        CommunityPatchOptions o = base;
        bool* b = (bool*)((char*)&o + d[k].offset);
        *b = !*b;
        CPPluginOptions p;
        PluginOptionsOf(o, &p);
        if (memcmp(&p, &pb, sizeof(p))) {
            printf("FAIL: [%s] %s changes the plugin options\n", d[k].section, d[k].key);
            g_failures++;
        }
    }
}

static void TestNumbers()
{
    CommunityPatchOptions o;
    CHECK(Load(TempIni("cpi_num.ini", "[Misc]\nUserFolderName=\n"), o) == kLoaded);
    for (int i = 0; i < (int)(sizeof(kNumbers) / sizeof(kNumbers[0])); i++) {
        const OptionDesc* d = Find(kNumbers[i].section, kNumbers[i].key);
        CHECK(d && d->type == kFloat);
        if (d)
            *(float*)((char*)&o + d->offset) = 1.25f + (float)i;     // a value of its own
    }
    CPPluginOptions p;
    PluginOptionsOf(o, &p);
    for (int k = 0; k < (int)(sizeof(kNumbers) / sizeof(kNumbers[0])); k++) {
        float v = *(float*)((char*)&p + kNumbers[k].offset);
        if (v != 1.25f + (float)k) {
            printf("FAIL: [%s] %s -> CPPluginOptions+%#x = %g\n", kNumbers[k].section, kNumbers[k].key,
                   kNumbers[k].offset, v);
            g_failures++;
        }
    }
    CHECK(p.userFolderName[0] == 0 && IsZeroFrom(p, PO(userFolderName)) == !p.fixSpeechRepeat);   // "" = "SH3"
}

// The parameters of [Stiebler] FoggyStormsWeather reach EnvSim as parsed: every whole-number key with a value of
// its own, the variant byte, OneAlex's documented set, and the block with the switch off (numbers unchanged)
static void TestWeatherParams()
{
    CommunityPatchOptions o;
    CPPluginOptions p, pb;
    CHECK(Load(TempIni("cpi_wx.ini", ""), o) == kLoaded);
    PluginOptionsOf(o, &pb);
    for (int i = 0; i < (int)(sizeof(kWholeNumbers) / sizeof(kWholeNumbers[0])); i++) {
        const OptionDesc* d = Find(kWholeNumbers[i].section, kWholeNumbers[i].key);
        CHECK(d && d->type == kInt);
        if (!d)
            continue;
        CommunityPatchOptions c = o;
        *(int*)((char*)&c + d->offset) = 7 + i;
        PluginOptionsOf(c, &p);
        CHECK(*(int*)((char*)&p + kWholeNumbers[i].offset) == 7 + i);
        *(int*)((char*)&p + kWholeNumbers[i].offset) = *(int*)((char*)&pb + kWholeNumbers[i].offset);
        CHECK(memcmp(&p, &pb, sizeof(p)) == 0);         // nothing else changed
    }
    CommunityPatchOptions c = o;
    c.stiebler.foggyStormsVariant = 1;
    PluginOptionsOf(c, &p);
    CHECK(p.foggyStormsVariant == 1);
    p.foggyStormsVariant = 0;
    CHECK(memcmp(&p, &pb, sizeof(p)) == 0);
    c.stiebler.foggyStormsVariant = 7;                  // not from Load (it clamps to 0..1): Stiebler's rules
    PluginOptionsOf(c, &p);
    CHECK(p.foggyStormsVariant == 0);
    // OneAlex Extended's set (dist/communitypatches_onealex.ini)
    CHECK(Load(TempIni("cpi_wx.ini",
        "[Stiebler]\nFoggyStormsVariant=1\nFoggyStormsChangeHours=18\nFoggyStormsMinWind=0\n"
        "FoggyStormsPolarMinWind=5.0\n"), o) == kLoaded);
    PluginOptionsOf(o, &p);
    CHECK(p.foggyStormsWeather == 1 && p.foggyStormsVariant == 1 && p.foggyStormsChangeHours == 18);
    CHECK(p.foggyStormsMinWind == 0.0f && p.foggyStormsPolarMinWind == 5.0f);
    CHECK(p.foggyStormsRainFogChanges == 2 && p.foggyStormsCalmWindMax == 3 && p.foggyStormsRerollWindMax == 15);
    // the switch off: the numbers are passed on all the same (EnvSim ignores them)
    CHECK(Load(TempIni("cpi_wx.ini", "[Stiebler]\nFoggyStormsWeather=0\nFoggyStormsChangeHours=18\n"), o) == kLoaded);
    PluginOptionsOf(o, &p);
    CHECK(p.foggyStormsWeather == 0 && p.foggyStormsChangeHours == 18 && p.foggyStormsMinWind == 3.0f);
}

static void TestNightVisionInExe()
{
    static const char* const kText[4] = {
        "[HSie]\nNightVisionFix=0\nNightVisionInExe=0\n", "[HSie]\nNightVisionFix=1\nNightVisionInExe=0\n",
        "[HSie]\nNightVisionFix=0\nNightVisionInExe=1\n", "[HSie]\nNightVisionFix=1\nNightVisionInExe=1\n" };
    for (int i = 0; i < 4; i++) {
        CommunityPatchOptions o;
        CPPluginOptions p;
        CHECK(Load(TempIni("cpi_nv.ini", kText[i]), o) == kLoaded);
        PluginOptionsOf(o, &p);
        CHECK(p.nightVisionFix == (i == 1 ? 1 : 0));    // EnvSim scales the fog only if the exe does not
    }
}

static void TestUserFolderName()
{
    CommunityPatchOptions o;
    CPPluginOptions p;
    // accepted: passed on as parsed (trimmed); the full 15 characters fit
    static const char* const kOk[][2] = { { "KC", "KC" }, { "  GWX3 ", "GWX3" }, { "ABCDEFGHIJKLMNO", "ABCDEFGHIJKLMNO" },
                                          { "My Saves", "My Saves" } };
    for (int i = 0; i < (int)(sizeof(kOk) / sizeof(kOk[0])); i++) {
        char text[64];
        sprintf(text, "[Misc]\nUserFolderName=%s\n", kOk[i][0]);
        CHECK(Load(TempIni("cpi_uf.ini", text), o) == kLoaded);
        memset(&p, 0x5a, sizeof(p));
        PluginOptionsOf(o, &p);
        if (strcmp(p.userFolderName, kOk[i][1])) {
            printf("FAIL: UserFolderName \"%s\" -> \"%s\"\n", kOk[i][0], p.userFolderName);
            g_failures++;
        }
    }
    // rejected (Load: "SH3" and a warning) and the vanilla name itself: "" (= the original "SH3")
    static const char* const kBad[] = { "ABCDEFGHIJKLMNOP", "ABCDEFGHIJKLMNOPQRSTUVWXYZ", "..\\Desktop", "C:\\x", "a/b",
                                        "..", ".", "a*", "", "SH3" };
    for (int k = 0; k < (int)(sizeof(kBad) / sizeof(kBad[0])); k++) {
        char text[64];
        sprintf(text, "[Misc]\nUserFolderName=%s\n", kBad[k]);
        CHECK(Load(TempIni("cpi_uf.ini", text), o) == kLoaded);
        CHECK(WarningCount() == (strcmp(kBad[k], "SH3") ? 1 : 0));
        memset(&p, 0x5a, sizeof(p));
        PluginOptionsOf(o, &p);
        bool empty = true;
        for (unsigned j = PO(userFolderName); j < PO(fixSpeechRepeat); j++)
            empty = empty && ((unsigned char*)&p)[j] == 0;
        if (!empty) {
            printf("FAIL: UserFolderName \"%s\" -> \"%.16s\"\n", kBad[k], p.userFolderName);
            g_failures++;
        }
    }
    // a parsed set that holds an invalid name (not from Load): "" as well
    SetGwxDefaults(o);
    strcpy(o.gwx.userFolderName, "..\\..\\x");
    PluginOptionsOf(o, &p);
    CHECK(p.userFolderName[0] == 0);
    memset(o.gwx.userFolderName, 'A', sizeof(o.gwx.userFolderName));     // unterminated
    PluginOptionsOf(o, &p);
    CHECK(p.userFolderName[0] == 0);
}

static void TestInterface()
{
    // before start-up: no interface (a plugin looking it up gets NULL; plugins load after Startup)
    CHECK(CP_GetInterface() == 0);
    // Startup with no communitypatches.ini next to the "exe": everything off, the interface valid
    char dir[MAX_PATH + 32];
    sprintf(dir, "%s..\\no_such_dir\\", g_dir);
    Startup(dir);
    const CPInterface* cp = CP_GetInterface();
    CHECK(cp != 0);
    if (!cp)
        return;
    CHECK(cp->version == CP_INTERFACE_VERSION && cp->size == sizeof(CPInterface));
    CHECK(cp->options && cp->options->size == sizeof(CPPluginOptions));
    CHECK(cp->live == &g_cpLive && cp->live == &CP_SHARED);
    CheckAllOff(*cp->options);
    // the exe's dials pointer (stand-in g_pGuiDials, stub_exe_globals.cpp): its address, so the plugin sees
    // the current value; at 0x008 of the block (x64: 0x00c, after the 8-byte sh3simTorpedoes)
    CHECK(cp->live->guiDials == (void* const*)&g_pGuiDials);
    CHECK(*(void**)((char*)&g_cpLive + (sizeof(void*) == 4 ? 0x008 : 0x00c)) == (void*)&g_pGuiDials);
    g_pGuiDials = (CGuiDials*)0x5678;
    CHECK(*cp->live->guiDials == (void*)0x5678);
    g_pGuiDials = 0;
    for (unsigned i = 0; i < sizeof(CPLiveState); i++)
        if ((i < offsetof(CPLiveState, guiDials) || i >= offsetof(CPLiveState, guiDials) + sizeof(void*)) &&
            ((const unsigned char*)cp->live)[i]) {
            printf("FAIL: live state byte %#x not zero after Startup\n", i);
            g_failures++;
            break;
        }
    // the plugins' lookup through this exe's export table
    CHECK(GetProcAddress(GetModuleHandleA(NULL), CP_INTERFACE_EXPORT) == (FARPROC)CP_GetInterface);
    CHECK(CPFindInterface() == cp);
    CHECK(CPFindInterface() == cp);                 // cached
    // Startup with the shipped options: the same interface, the options refilled
    char exeDir[MAX_PATH + 32];
    sprintf(exeDir, "%sshipped\\", g_dir);
    CreateDirectoryA(exeDir, NULL);
    char ini[MAX_PATH + 64];
    sprintf(ini, "%scommunitypatches.ini", exeDir);
    CHECK(CopyFileA(g_dist, ini, FALSE));
    Startup(exeDir);
    CHECK(CP_GetInterface() == cp && cp->options->externalTorpedoReload && cp->options->collisionDamageFactor == 8.0f);
    CHECK(strcmp(cp->options->userFolderName, "KC") == 0);
    // what the exe writes, the plugins read at the same place (and vice versa)
    CP_SHARED.windSpeed = 17;
    CHECK(cp->live->windSpeed == 17);
    cp->live->sh3simTorpedoes = (void**)0x1234;
    CHECK(*(unsigned*)((char*)&g_cpLive + 0x004) == 0x1234);
    memset(&CP_SHARED, 0, sizeof(CP_SHARED));
}

// CPLiveState's offsets per architecture (CPInterface.h, D10): on x64 the pointers before 0x00c move every later
// field by 8, by 0x10 after wolfpackTargets (X4: the suite's x64 run)
#define LIVE_AT(x86) ((x86) + (sizeof(void*) == 4 ? 0 : (x86) > 0x174 ? 0x10 : (x86) >= 0x00c ? 8 : (x86) == 0x008 ? 4 : 0))

static void TestLayout()
{
    CHECK(sizeof(CPLiveState) == (sizeof(void*) == 4 ? 0x2000 : 0x2010));
    CHECK(offsetof(CPLiveState, _reserved000) == 0x000 && offsetof(CPLiveState, sh3simTorpedoes) == 0x004);
    CHECK(offsetof(CPLiveState, windSpeed) == LIVE_AT(0x104) && offsetof(CPLiveState, extReloadWeatherBlocked) == LIVE_AT(0x110));
    CHECK(offsetof(CPLiveState, intReloadWeatherBlocked) == LIVE_AT(0x114) && offsetof(CPLiveState, missionFog) == LIVE_AT(0x118));
    CHECK(offsetof(CPLiveState, periscopeVibration) == LIVE_AT(0x138) && offsetof(CPLiveState, extReloadAbort) == LIVE_AT(0x140));
    CHECK(offsetof(CPLiveState, extTransferState) == LIVE_AT(0x144) && offsetof(CPLiveState, intReloadState) == LIVE_AT(0x158));
    CHECK(offsetof(CPLiveState, wolfpackTargets) == LIVE_AT(0x174) && offsetof(CPLiveState, smokeSpeechPending) == LIVE_AT(0x1002));
    CHECK(offsetof(CPLiveState, asdicMinSurface) == LIVE_AT(0x103b) && offsetof(CPLiveState, playerSpeedOrder) == LIVE_AT(0x1082));
    CHECK(offsetof(CPLiveState, fidoSpeechPending) == LIVE_AT(0x108a));
    // the plugin options: as CPInterface.h states them (4-byte packing)
    CHECK(offsetof(CPPluginOptions, nightVisionFix) == 4 && offsetof(CPPluginOptions, nightVisionFactor) == 8);
    CHECK(offsetof(CPPluginOptions, collisionDamageFactor) == 0x14 && offsetof(CPPluginOptions, externalTorpedoReload) == 0x18);
    CHECK(offsetof(CPPluginOptions, internalReloadMinDepth) == 0x20 && offsetof(CPPluginOptions, batteryMinDrainW) == 0x24);
    CHECK(offsetof(CPPluginOptions, smokeOnHorizonSpeech) == 0x28 && offsetof(CPPluginOptions, userFolderName) == 0x2c);
    CHECK(offsetof(CPPluginOptions, _reservedFm) == 0x2a);   // (was iniNewSectionFix / iniParserFix: the layout stays)
    CHECK(offsetof(CPPluginOptions, fixSpeechRepeat) == 0x3c && offsetof(CPPluginOptions, fixReloadDepthOwnBoat) == 0x3d);
    CHECK(offsetof(CPPluginOptions, fixSpeechVoicePrefix) == 0x3e && offsetof(CPPluginOptions, fixFoggyStormsMonthWrap) == 0x3f);
    CHECK(offsetof(CPLiveState, guiDials) == LIVE_AT(0x008));
    CHECK(offsetof(CPPluginOptions, fixFoggyStormsRainTime) == 0x40 && offsetof(CPPluginOptions, foggyStormsVariant) == 0x41);
    CHECK(offsetof(CPPluginOptions, fixFoggyStormsCycleRewind) == 0x42);
    CHECK(offsetof(CPPluginOptions, foggyStormsChangeHours) == 0x44 && offsetof(CPPluginOptions, foggyStormsMinWind) == 0x48);
    CHECK(offsetof(CPPluginOptions, foggyStormsPolarMinWind) == 0x4c && offsetof(CPPluginOptions, foggyStormsRainFogHours) == 0x50);
    CHECK(offsetof(CPPluginOptions, foggyStormsResetWind) == 0x54 && offsetof(CPPluginOptions, foggyStormsRainFogChanges) == 0x58);
    CHECK(offsetof(CPPluginOptions, foggyStormsCalmWindMax) == 0x5c && offsetof(CPPluginOptions, foggyStormsRerollWindMax) == 0x60);
    CHECK(sizeof(CPPluginOptions) == 0x64 && sizeof(CPInterface) == (sizeof(void*) == 4 ? 16 : 24));
}

int main(int argc, char** argv)
{
    GetModuleFileNameA(NULL, g_dir, sizeof(g_dir));
    char* sep = strrchr(g_dir, '\\');
    if (sep)
        sep[1] = 0;
    if (argc > 1)
        g_dist = argv[1];
    TestInterface();                    // first: CP_GetInterface before any Startup
    TestLayout();
    TestMissingAndDisabled();
    TestShipped(g_dist);
    TestSwitchesOneByOne();
    TestNumbers();
    TestWeatherParams();
    TestNightVisionInExe();
    TestUserFolderName();
    if (g_failures)
        printf("%d failure(s)\n", g_failures);
    else
        printf("all tests passed\n");
    return g_failures ? 1 : 0;
}
