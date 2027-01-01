// Unit tests for CommunityPatches/CommunityPatches.cpp (the communitypatches.ini loader), built with the
// original toolchain and CP_ENABLED.
// Cases: parsers, missing file, the shipped default file, an empty file, a partial file, malformed and
// out-of-range values, Enabled=0, every switch flipped, the SkipActs list, the user folder name, the live
// state cleared by Startup, the [Misc] section (and its old name [GWX]).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CommunityPatches.h"
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPShared.h"
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPInterface.h"
extern "C" const CPInterface* __cdecl CP_GetInterface();

using namespace CommunityPatches;

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static char g_dir[MAX_PATH];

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

static bool Same(const CommunityPatchOptions& a, const CommunityPatchOptions& b)
{
    return memcmp(&a, &b, sizeof(a)) == 0;
}

static void TestParsers()
{
    bool b; int i; float f; unsigned c; float fl[4]; int il[6];
    CHECK(ParseBool("1", &b) && b);
    CHECK(ParseBool("On", &b) && b);
    CHECK(ParseBool("YES", &b) && b);
    CHECK(ParseBool("false", &b) && !b);
    CHECK(ParseBool("off", &b) && !b);
    CHECK(!ParseBool("2", &b));
    CHECK(!ParseBool("", &b));
    CHECK(ParseInt("42", &i) && i == 42);
    CHECK(ParseInt("-7", &i) && i == -7);
    CHECK(ParseInt("0x3F310005", &i) && i == 0x3F310005);
    CHECK(ParseInt("059", &i) && i == 59);          // decimal, not octal
    CHECK(!ParseInt("12abc", &i));
    CHECK(!ParseInt("0x", &i));
    CHECK(!ParseInt("99999999999", &i));
    CHECK(ParseFloat("60.0", &f) && f == 60.0f);
    CHECK(ParseFloat("2e-4", &f) && f > 1.999e-4f && f < 2.001e-4f);
    CHECK(ParseFloat("-0.2588", &f) && f < -0.2587f && f > -0.2589f);
    CHECK(ParseFloat(".5", &f) && f == 0.5f);
    CHECK(ParseFloat("128", &f) && f == 128.0f);
    CHECK(!ParseFloat("1.0.0", &f));
    CHECK(!ParseFloat("e5", &f));
    CHECK(!ParseFloat("1e", &f));
    CHECK(!ParseFloat("1e999", &f));
    CHECK(ParseColor("0xbf1c1cff", &c) && c == 0xbf1c1cffu);
    CHECK(!ParseColor("0x1g", &c));
    CHECK(ParseList(kFloats, "150, 100 ,50", fl, 3) == 3 && fl[0] == 150.0f && fl[2] == 50.0f);
    CHECK(ParseList(kInts, "59,999, 250,999, 550,999", il, 6) == 6 && il[1] == 999 && il[4] == 550);
    CHECK(ParseList(kFloats, "1,2,3,4", fl, 3) < 0);   // too many
    CHECK(ParseList(kFloats, "1,x", fl, 2) < 0);
}

static void TestTable()
{
    int n;
    const OptionDesc* d = Options(&n);
    CHECK(n == 151);              // every key of communitypatches.ini.md plus the fix keys (2026-12-31: OneAlex's seven gone)
    for (int i = 0; i < n; i++) {
        CHECK(d[i].offset + d[i].size <= sizeof(CommunityPatchOptions));
        for (int j = 0; j < i; j++)
            if (strcmp(d[i].section, d[j].section) == 0 && strcmp(d[i].key, d[j].key) == 0) {
                printf("duplicate key [%s] %s\n", d[i].section, d[i].key);
                g_failures++;
            }
    }
}

static void TestMissingFile()
{
    CommunityPatchOptions o, v;
    memset(&o, 0x5a, sizeof(o));
    CHECK(Load(TempIni("..\\no_such_dir\\communitypatches.ini", ""), o) == kFileMissing);
    SetVanilla(v);
    CHECK(Same(o, v));
    CHECK(!o.general.enabled && !o.general.fileFound);
    CHECK(!o.hsie.realisticRepair && !o.hsie.oxygenSupply && !o.stiebler.camShip && !o.stiebler.minimumTC);
    CHECK(o.hsie.collisionDamageFactor == 1.0f && o.hsie.repairFactor == 1.0f);
    CHECK(o.tycho.equatorColor == 0xa0111177u && o.tycho.greenwichColor == 0x1111a077u);
    CHECK(o.tycho.mapRenderLimit == 1024 && o.tycho.seaFoamMinWind == 9.0f && o.tycho.mouseSlowdown == 1.0f);
    CHECK(o.tycho.navMapNeedlessElement && o.tycho.scopeReticleWidths[5] == 2.0f);
    CHECK(o.gwx.loadingPathDefault[1] == 690 && o.gwx.stopwatchActivationId == 0);
    CHECK(strcmp(o.gwx.userFolderName, "SH3") == 0 && o.gwx.screenshotFolder[0] == 0);
    CHECK(o.general.skipActs[0] == 0);
    CHECK(!IsActSkipped("hsie.act"));
}

static void CheckGwx(const CommunityPatchOptions& o)
{
    CHECK(o.general.enabled && o.general.fileFound);
    CHECK(o.hsie.realisticRepair && o.hsie.repairFactor == 60.0f);
    CHECK(o.hsie.woRangeInaccuracy && o.hsie.wpRangeInaccuracy && !o.hsie.snorkellingFix && !o.hsie.periscopesFix);
    CHECK(o.hsie.fogWarning && o.hsie.crashDiveBluesFix && o.hsie.externalTorpedoReload && o.hsie.internalTorpedoReload);
    CHECK(o.hsie.internalReloadMinDepth == 16.0f && o.hsie.snorkelSlowWind == 10.0f && o.hsie.snorkelStopWind == 15.0f);
    CHECK(o.hsie.oxygenSupply && o.hsie.o2RenewableFactor == 2.0f && o.hsie.o2BottledFactor == 2.5f);
    CHECK(o.hsie.dudImpact[0] == 0.25f && o.hsie.dudMagnetic[0] == 0.15f && o.hsie.dudMagnetic[2] == 0.02f);
    CHECK(o.hsie.nightVisionFactor == 0.5f && !o.hsie.nightVisionFix && !o.hsie.badWeatherFix);
    CHECK(o.hsie.badWeatherMaxFogPeriods == 3.0f && o.hsie.badWeatherMaxStormPeriods == 5.0f);
    CHECK(o.hsie.collisionDamageFactor == 8.0f && o.hsie.batteryFullDrain && o.hsie.pistolSwitchAllTubes);
    CHECK(o.hsie.fixWOKmRounding && o.hsie.fixReloadLockoutIndex && o.hsie.fixBdUHullMessage);
    CHECK(o.stiebler.camShip && o.stiebler.surrenderOption && o.stiebler.smokeOnHorizon && !o.stiebler.silentRunningSink);
    CHECK(!o.stiebler.shallowWaterAsdic && o.stiebler.reduceShipSighted && o.stiebler.changePatrolGrid);
    CHECK(o.stiebler.minimumTC && o.stiebler.minimumTCValue == 128.0f && o.stiebler.nullGridFix);
    CHECK(o.stiebler.weatherMeter && !o.stiebler.airTorpedoFido && !o.stiebler.radarOnTurms);
    CHECK(o.stiebler.asdicMinSurface[3] == 300.0f && o.stiebler.fixPatrolGridReplyTiming);
    // the parameters of FoggyStormsWeather: Stiebler's / GWX's weather (N3.md "Bad weather and Stiebler's weather")
    CHECK(o.stiebler.foggyStormsWeather && o.stiebler.foggyStormsMinWind == 3.0f);
    CHECK(o.stiebler.foggyStormsRainFogHours == 72 && o.stiebler.foggyStormsResetWind == 3.0f);
    CHECK(o.tycho.equatorColor == 0xbf1c1cffu && o.tycho.greenwichColor == 0x1c1cbfffu);
    CHECK(o.tycho.longLabelColor == 0x1c1cbfffu && o.tycho.latLabelSetup == 9 && o.tycho.latLabelPos == 63.0f);
    CHECK(o.tycho.mapRenderLimit == 2048 && !o.tycho.navMapNeedlessElement && o.tycho.seaFoamMinWind == 5.0f);
    CHECK(o.tycho.scopeReticleWidths[0] == 1.0f && o.tycho.scopeReticleWidths[1] == 0.0f);
    CHECK(o.tycho.mouseSlowdown == 2.0f && o.tycho.gridLineColors[0] == 0x286c50ffu);   // grid: vanilla in GWX
    CHECK(strcmp(o.gwx.screenshotFolder, "Screenshots\\") == 0 && o.gwx.loadingPathDefault[5] == 999);
    CHECK(o.gwx.stopwatchActivationId == 0x3F310005 && strcmp(o.gwx.userFolderName, "KC") == 0);
    CHECK(strcmp(o.general.skipActs, "hsie.act") == 0);
}

static void TestEmptyFile()
{
    CommunityPatchOptions o, g;
    CHECK(Load(TempIni("cp_empty.ini", "; nothing\n"), o) == kLoaded);
    CheckGwx(o);
    SetGwxDefaults(g);
    g.general.fileFound = true;
    CHECK(Same(o, g));
    CHECK(WarningCount() == 0);
}

static void TestShippedFile(const char* dist)
{
    CommunityPatchOptions o, g;
    if (GetFileAttributesA(dist) == INVALID_FILE_ATTRIBUTES) {
        printf("FAIL: %s not found\n", dist);
        g_failures++;
        return;
    }
    CHECK(Load(dist, o) == kLoaded);
    CheckGwx(o);
    SetGwxDefaults(g);
    g.general.fileFound = true;
    CHECK(Same(o, g));                  // the shipped file states exactly the defaults
    for (int i = 0; i < WarningCount(); i++)
        printf("warning: %s\n", Warning(i));
    CHECK(WarningCount() == 0);
    // and it names every key of the table
    int n;
    const OptionDesc* d = Options(&n);
    for (int k = 0; k < n; k++) {
        char buf[16];
        GetPrivateProfileStringA(d[k].section, d[k].key, "\x01", buf, sizeof(buf), dist);
        if (strcmp(buf, "\x01") == 0) {
            printf("FAIL: the shipped file lacks [%s] %s\n", d[k].section, d[k].key);
            g_failures++;
        }
    }
}

static void TestPartialFile()
{
    CommunityPatchOptions o;
    const char* p = TempIni("cp_partial.ini",
        "[HSie]\nRealisticRepair=0\nRepairFactor=120 ; slower\nTorpedoFailure=on\n"
        "[Tycho]\nEquatorColor=0x11223344\nScopeReticleWidths=0,0,0,0,0,0,0\n"
        "[General]\nSkipActs= hsie.act , other.ACT\n");
    CHECK(Load(p, o) == kLoaded);
    CHECK(!o.hsie.realisticRepair && o.hsie.repairFactor == 120.0f && o.hsie.torpedoFailure);
    CHECK(o.hsie.oxygenSupply && o.stiebler.camShip);                  // missing keys: GWX
    CHECK(o.tycho.equatorColor == 0x11223344u && o.tycho.scopeReticleWidths[0] == 0.0f);
    CHECK(o.tycho.greenwichColor == 0x1c1cbfffu);
    CHECK(WarningCount() == 0);
    CommunityPatchOptions save = g_cp;
    g_cp = o;
    CHECK(IsActSkipped("hsie.act") && IsActSkipped("HSIE.ACT") && IsActSkipped("Other.act"));
    CHECK(!IsActSkipped("SH3Sim.act") && !IsActSkipped("hsie"));
    g_cp = save;
}

static void TestBadValues()
{
    CommunityPatchOptions o;
    const char* p = TempIni("cp_bad.ini",
        "[HSie]\nRealisticRepair=maybe\nRepairFactor=1000\nO2BottledFactor=abc\nNightVisionFactor=-3\n"
        "UTankerMinDays=0x7fffffff\n"
        "[Stiebler]\nAsdicMinSurface=1,2\nMinimumTCValue=\n"
        "[Tycho]\nEquatorColor=red\nMapRenderLimit=4096\nToolDecimals=1,1,1,1,9\n"
        "[Misc]\nUserFolderName=ABCDEFGHIJKLMNOPQRSTUVWXYZ\n");
    CHECK(Load(p, o) == kLoaded);
    CHECK(o.hsie.realisticRepair);                  // malformed: GWX default kept
    CHECK(o.hsie.repairFactor == 300.0f);           // clamped to the range
    CHECK(o.hsie.o2BottledFactor == 2.5f);
    CHECK(o.hsie.nightVisionFactor == 0.2f);
    CHECK(o.hsie.uTankerMinDays == 60);
    CHECK(o.stiebler.asdicMinSurface[0] == 100.0f && o.stiebler.asdicMinSurface[3] == 300.0f);
    CHECK(o.stiebler.minimumTCValue == 128.0f);    // empty value: malformed
    CHECK(o.tycho.equatorColor == 0xbf1c1cffu);
    CHECK(o.tycho.mapRenderLimit == 2048);
    CHECK(o.tycho.toolDecimals[4] == 3);
    CHECK(strcmp(o.gwx.userFolderName, "SH3") == 0);   // too long for the field: rejected, the vanilla folder
    CHECK(WarningCount() == 11);        // 5 malformed, 5 clamped, 1 invalid folder name
    for (int i = 0; i < WarningCount(); i++)
        CHECK(strstr(Warning(i), "communitypatches.ini [") == Warning(i));
}

// [Stiebler] FoggyStorms...: Stiebler's numbers set, then malformed values (the default stays) and values out of
// range (clamped).  The keys of OneAlex's removed variant are not options any more.
static void TestWeatherKeys()
{
    CommunityPatchOptions o;
    CHECK(Load(TempIni("cp_wx.ini",
        "[Stiebler]\nFoggyStormsWeather=1\nFoggyStormsMinWind=0\nFoggyStormsRainFogHours=48\n"
        "FoggyStormsResetWind=4.5\n"), o) == kLoaded);
    CHECK(WarningCount() == 0);
    CHECK(o.stiebler.foggyStormsWeather && o.stiebler.foggyStormsMinWind == 0.0f);
    CHECK(o.stiebler.foggyStormsRainFogHours == 48 && o.stiebler.foggyStormsResetWind == 4.5f);
    CHECK(Load(TempIni("cp_wx.ini",
        "[Stiebler]\nFoggyStormsMinWind=calm\nFoggyStormsRainFogHours=x\nFoggyStormsResetWind=3,0\n"), o) == kLoaded);
    CHECK(WarningCount() == 3);         // three malformed values: the defaults
    CHECK(o.stiebler.foggyStormsMinWind == 3.0f);
    CHECK(o.stiebler.foggyStormsRainFogHours == 72 && o.stiebler.foggyStormsResetWind == 3.0f);
    CHECK(Load(TempIni("cp_wx.ini",
        "[Stiebler]\nFoggyStormsMinWind=-1\nFoggyStormsRainFogHours=100000\nFoggyStormsResetWind=99\n"), o) == kLoaded);
    CHECK(WarningCount() == 3);         // three values out of range: clamped
    CHECK(o.stiebler.foggyStormsMinWind == 0.0f);
    CHECK(o.stiebler.foggyStormsRainFogHours == 720 && o.stiebler.foggyStormsResetWind == 15.0f);
}

// dist/communitypatches_onealex.ini (next to the shipped file): no warning, every key of the table, and the weather
// as OneAlex's EnvSim without its rework (that is the Night Surface Attack port's): no Stiebler weather, no H.sie
// bad-weather fix, H.sie's random first period
static void TestOneAlexProfile(const char* dist)
{
    char path[MAX_PATH + 32];
    strncpy(path, dist, MAX_PATH);
    path[MAX_PATH] = 0;
    char* ext = strrchr(path, '.');
    if (!ext || _stricmp(ext, ".ini") != 0)
        return;
    strcpy(ext, "_onealex.ini");
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        printf("note: %s not found, the OneAlex profile is not checked\n", path);
        return;
    }
    CommunityPatchOptions o;
    CHECK(Load(path, o) == kLoaded);
    for (int i = 0; i < WarningCount(); i++)
        printf("warning: %s\n", Warning(i));
    CHECK(WarningCount() == 0);
    int n;
    const OptionDesc* d = Options(&n);
    for (int k = 0; k < n; k++) {
        char buf[16];
        GetPrivateProfileStringA(d[k].section, d[k].key, "\x01", buf, sizeof(buf), path);
        if (strcmp(buf, "\x01") == 0) {
            printf("FAIL: the OneAlex profile lacks [%s] %s\n", d[k].section, d[k].key);
            g_failures++;
        }
    }
    CHECK(!o.stiebler.foggyStormsWeather && !o.hsie.badWeatherFix && o.hsie.randomFirstWeatherPeriod);
}

// dist/communitypatches_nygm.ini (next to the shipped file): no warning, every key of the table, and a few of
// NYGM's values that differ from GWX's (its exe's switches and sliders, its hsie.ini, its plugins).
static void TestNygmProfile(const char* dist)
{
    char path[MAX_PATH + 32];
    strncpy(path, dist, MAX_PATH);
    path[MAX_PATH] = 0;
    char* ext = strrchr(path, '.');
    if (!ext || _stricmp(ext, ".ini") != 0)
        return;
    strcpy(ext, "_nygm.ini");
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        printf("note: %s not found, the NYGM profile is not checked\n", path);
        return;
    }
    CommunityPatchOptions o;
    CHECK(Load(path, o) == kLoaded);
    for (int i = 0; i < WarningCount(); i++)
        printf("warning: %s\n", Warning(i));
    CHECK(WarningCount() == 0);
    int n;
    const OptionDesc* d = Options(&n);
    for (int k = 0; k < n; k++) {
        char buf[16];
        GetPrivateProfileStringA(d[k].section, d[k].key, "\x01", buf, sizeof(buf), path);
        if (strcmp(buf, "\x01") == 0) {
            printf("FAIL: the NYGM profile lacks [%s] %s\n", d[k].section, d[k].key);
            g_failures++;
        }
    }
    CHECK(!o.hsie.realisticRepair && !o.hsie.internalTorpedoReload && o.hsie.nightVisionFix);
    CHECK(o.hsie.nightVisionFactor == 0.35f && o.hsie.collisionDamageFactor == 1.0f);
    CHECK(o.stiebler.shallowWaterAsdic && o.stiebler.minimumTCValue == 64.0f);
    CHECK(!o.stiebler.foggyStormsWeather && !o.hsie.badWeatherFix && !o.hsie.randomFirstWeatherPeriod);
}

static void TestDisabled()
{
    CommunityPatchOptions o, v;
    CHECK(Load(TempIni("cp_off.ini", "[General]\nEnabled=0\nLogFile=cp.log\n[HSie]\nRealisticRepair=1\n"), o) == kDisabled);
    SetVanilla(v);
    CHECK(!o.general.enabled && o.general.fileFound && !o.hsie.realisticRepair);
    CHECK(strcmp(o.general.logFile, "cp.log") == 0);
    strcpy(v.general.logFile, "cp.log");
    v.general.fileFound = true;
    CHECK(Same(o, v));
}

static void TestAllSwitchesFlipped()
{
    int n;
    const OptionDesc* d = Options(&n);
    static char text[16384];
    char section[32] = "";
    text[0] = 0;
    for (int i = 0; i < n; i++) {
        if (d[i].type != kBool || strcmp(d[i].key, "Enabled") == 0)
            continue;
        if (strcmp(section, d[i].section)) {
            strcpy(section, d[i].section);
            sprintf(text + strlen(text), "[%s]\n", section);
        }
        sprintf(text + strlen(text), "%s=%s\n", d[i].key, strcmp(d[i].gwx, "1") == 0 ? "0" : "1");
    }
    CommunityPatchOptions o, g;
    CHECK(Load(TempIni("cp_flip.ini", text), o) == kLoaded);
    SetGwxDefaults(g);
    for (int k = 0; k < n; k++) {
        if (d[k].type != kBool || strcmp(d[k].key, "Enabled") == 0)
            continue;
        bool got = *((bool*)&o + d[k].offset), def = *((bool*)&g + d[k].offset);
        if (got == def) {
            printf("FAIL: [%s] %s not flipped\n", d[k].section, d[k].key);
            g_failures++;
        }
    }
    CHECK(WarningCount() == 0);
}

// [Misc] (called [GWX] until 2026-11-29): a key missing from [Misc] is read from [GWX], so an older file keeps its
// settings; [Misc] wins when both have the key; a malformed old value warns under its own section's name.  The old
// [GWX] IniNewSectionFix / IniParserFix is no community-patch option any more ([Stability] IniParserFix:
// src/tests/Stability test_stab_exe_switch, src/tests/FileManager test_fm_inifile_parser).
static void TestMiscSection()
{
    CommunityPatchOptions o;
    CHECK(Load(TempIni("cp_misc.ini", "[Misc]\nUserFolderName=Mine\nStopwatchActivationId=0\n"), o) == kLoaded);
    CHECK(strcmp(o.gwx.userFolderName, "Mine") == 0 && o.gwx.stopwatchActivationId == 0);
    CHECK(strcmp(o.gwx.screenshotFolder, "Screenshots\\") == 0);       // missing in both: the GWX default
    CHECK(Load(TempIni("cp_misc.ini", "[GWX]\nUserFolderName=Old\nScreenshotFolder=Shots\\\n"
                       "LoadingPathDefault=1,2,3,4,5,6\nStopwatchActivationId=0\n"), o) == kLoaded);   // an old file
    CHECK(strcmp(o.gwx.userFolderName, "Old") == 0 && strcmp(o.gwx.screenshotFolder, "Shots\\") == 0);
    CHECK(o.gwx.loadingPathDefault[0] == 1 && o.gwx.loadingPathDefault[5] == 6 && o.gwx.stopwatchActivationId == 0);
    CHECK(WarningCount() == 0);
    CHECK(Load(TempIni("cp_misc.ini", "[Misc]\nUserFolderName=New\n[GWX]\nUserFolderName=Old\nStopwatchActivationId=0\n"),
               o) == kLoaded);
    CHECK(strcmp(o.gwx.userFolderName, "New") == 0 && o.gwx.stopwatchActivationId == 0);   // per key: [Misc] first
    CHECK(Load(TempIni("cp_misc.ini", "[Misc]\nUserFolderName=\n[GWX]\nUserFolderName=Old\n"), o) == kLoaded);
    CHECK(strcmp(o.gwx.userFolderName, "SH3") == 0);                   // present but empty in [Misc]: no fallback
    CHECK(Load(TempIni("cp_misc.ini", "[GWX]\nStopwatchActivationId=maybe\n"), o) == kLoaded);
    CHECK(o.gwx.stopwatchActivationId == 0x3F310005 && WarningCount() == 1);
    CHECK(WarningCount() == 1 && strstr(Warning(0), "communitypatches.ini [GWX] StopwatchActivationId") == Warning(0));
    // the other sections have no fallback
    CHECK(Load(TempIni("cp_misc.ini", "[GWX]\nShipSpeedWind=0\n"), o) == kLoaded && o.stiebler.shipSpeedWind);
    // Enabled=0: vanilla, whichever section the keys are in
    CHECK(Load(TempIni("cp_misc.ini", "[General]\nEnabled=0\n[GWX]\nUserFolderName=Old\n"), o) == kDisabled);
    CHECK(strcmp(o.gwx.userFolderName, "SH3") == 0);
    // every key of the table: the sections are General, HSie, Stiebler, Tycho and Misc (no [GWX] left)
    int n;
    const OptionDesc* d = Options(&n);
    int misc = 0;
    for (int k = 0; k < n; k++) {
        CHECK(strcmp(d[k].section, "GWX") != 0);
        misc += strcmp(d[k].section, "Misc") == 0;
    }
    CHECK(misc == 4);
}

// The live state (CP_SHARED) after Startup: zero except the dials pointer the exe sets (GwxCompat::Fill used
// to clear it; InterfaceStartup does now).  Its layout is test_cp_interface's TestLayout.
static void TestLiveStateCleared()
{
    memset(&CP_SHARED, 0x5a, sizeof(CP_SHARED));
    char dir[MAX_PATH + 32];
    sprintf(dir, "%s..\\no_such_dir\\", g_dir);
    Startup(dir);
    const unsigned char* p = (const unsigned char*)&CP_SHARED;
    for (unsigned i = 0; i < sizeof(CP_SHARED); i++)
        if ((i < offsetof(CPLiveState, guiDials) || i >= offsetof(CPLiveState, guiDials) + sizeof(void*)) && p[i]) {
            printf("FAIL: live state byte %#x not zero after Startup\n", i);
            g_failures++;
            break;
        }
    CHECK(CP_SHARED.asdicMinSurface == 0.0f && CP_SHARED.periscopeVibration == 0);
}

// ForceOff (a mod's requiresOff, the mod API's host): an on/off switch of the table turned off in g_cp, the
// file unchanged; the plugins see it after RefreshPluginOptions.  Not a switch, [General] and unknown keys are
// left alone.
static void TestForceOff()
{
    CommunityPatchOptions save = g_cp;
    InterfaceStartup();
    CHECK(Load(TempIni("cp_forceoff.ini", "[Stiebler]\nFoggyStormsWeather=1\nShallowWaterAsdic=1\n"
                                           "[HSie]\nNightVisionFix=0\n"), g_cp) == kLoaded);
    RefreshPluginOptions();
    const CPInterface* cp = CP_GetInterface();
    CHECK(cp && cp->options->foggyStormsWeather == 1);
    CHECK(ForceOff("Stiebler", "FoggyStormsWeather") == 1 && !g_cp.stiebler.foggyStormsWeather);
    CHECK(ForceOff("stiebler", "foggystormsweather") == 0);        // (already off; names as the ini: any case)
    CHECK(ForceOff("Stiebler", "ShallowWaterAsdic") == 1 && !g_cp.stiebler.shallowWaterAsdic);
    CHECK(ForceOff("HSie", "NightVisionFix") == 0);
    CHECK(ForceOff("HSie", "BadWeatherFix") == 0);                  // (its default: off)
    CHECK(ForceOff("Stiebler", "FoggyStormsMinWind") == -2);        // a number
    CHECK(ForceOff("Misc", "UserFolderName") == -2 && ForceOff("GWX", "UserFolderName") == -2);   // (the old name)
    CHECK(ForceOff("General", "Enabled") == -3 && g_cp.general.enabled);
    CHECK(ForceOff("Stability", "Enabled") == -1 && ForceOff("Stiebler", "NoSuchKey") == -1);
    {
        bool nvx = g_cp.hsie.nightVisionInExe;                      // (chooses where NightVisionFix runs: kept)
        CHECK(ForceOff("HSie", "NightVisionInExe") == -4 && g_cp.hsie.nightVisionInExe == nvx);
    }
    CHECK(ForceOff(0, "Enabled") == -1 && ForceOff("General", 0) == -1);
    CHECK(cp->options->foggyStormsWeather == 1);                    // the plugins' copy until it is refreshed
    RefreshPluginOptions();
    CHECK(cp->options->foggyStormsWeather == 0);
    CHECK(cp->size == sizeof(CPInterface) && cp->options->size == sizeof(CPPluginOptions));
    // a missing key whose default is on: FoggyStormsWeather's GWX default is 1
    CHECK(Load(TempIni("cp_forceoff2.ini", "[Stiebler]\nFoggyStormsMinWind=0\n"), g_cp) == kLoaded);
    CHECK(g_cp.stiebler.foggyStormsWeather && ForceOff("Stiebler", "FoggyStormsWeather") == 1);
    g_cp = save;
    InterfaceStartup();
}

// [Misc] UserFolderName: one folder inside My Documents, else the vanilla "SH3" with a warning.
static void TestUserFolderName()
{
    static const char* const kOk[] = { "KC", "SH3", "  GWX3  ", "a", "ABCDEFGHIJKLMNO", "My Saves", "x.y",
                                       ".hidden", "name.", "\xdcmlaut", "semi;colon", "a b-c_d (2)" };
    static const char* const kBad[] = { "", "   ", "ABCDEFGHIJKLMNOP", "a\\b", "a/b", "C:", "c:x", "a*", "a?",
                                        "\"q\"x", "a<b", "a>b", "a|b", ".", "..", "..x", "x..", "a..b", "a\tb",
                                        "a\x01" "b", "a\x1f", "a\x7f", "..\\..\\Windows", "\\\\server\\share" };
    for (int i = 0; i < (int)(sizeof(kOk) / sizeof(kOk[0])); i++)
        if (!ValidUserFolderName(kOk[i])) {
            printf("FAIL: UserFolderName \"%s\" rejected\n", kOk[i]);
            g_failures++;
        }
    for (int k = 0; k < (int)(sizeof(kBad) / sizeof(kBad[0])); k++)
        if (ValidUserFolderName(kBad[k])) {
            printf("FAIL: UserFolderName \"%s\" accepted\n", kBad[k]);
            g_failures++;
        }
    // through Load: accepted names are stored trimmed, rejected ones give "SH3" and one warning
    CommunityPatchOptions o;
    CHECK(Load(TempIni("cp_uf_ok.ini", "[Misc]\nUserFolderName=  GWX3  \n"), o) == kLoaded);
    CHECK(strcmp(o.gwx.userFolderName, "GWX3") == 0 && WarningCount() == 0);
    static const char* const kBadIni[] = { "[Misc]\nUserFolderName=\n", "[Misc]\nUserFolderName=..\\..\\x\n",
                                           "[Misc]\nUserFolderName=C:\\Games\n", "[Misc]\nUserFolderName=a/b\n",
                                           "[Misc]\nUserFolderName=.\n", "[Misc]\nUserFolderName=ABCDEFGHIJKLMNOP\n" };
    for (int j = 0; j < (int)(sizeof(kBadIni) / sizeof(kBadIni[0])); j++) {
        CHECK(Load(TempIni("cp_uf_bad.ini", kBadIni[j]), o) == kLoaded);
        CHECK(strcmp(o.gwx.userFolderName, "SH3") == 0 && WarningCount() == 1);
        CHECK(strstr(Warning(0), "UserFolderName: invalid folder name, SH3 used") != 0);
    }
}

int main(int argc, char** argv)
{
    GetModuleFileNameA(NULL, g_dir, sizeof(g_dir));
    char* sep = strrchr(g_dir, '\\');
    if (sep)
        sep[1] = 0;
    TestParsers();
    TestTable();
    TestMissingFile();
    TestEmptyFile();
    TestShippedFile(argc > 1 ? argv[1] : "communitypatches.ini");
    TestOneAlexProfile(argc > 1 ? argv[1] : "communitypatches.ini");
    TestNygmProfile(argc > 1 ? argv[1] : "communitypatches.ini");
    TestPartialFile();
    TestBadValues();
    TestWeatherKeys();
    TestDisabled();
    TestAllSwitchesFlipped();
    TestUserFolderName();
    TestMiscSection();
    TestLiveStateCleared();
    TestForceOff();
    if (g_failures)
        printf("%d failure(s)\n", g_failures);
    else
        printf("all tests passed\n");
    return g_failures ? 1 : 0;
}
