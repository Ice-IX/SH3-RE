// Unit tests for CommunityPatches/CommunityPatches.cpp (the communitypatches.ini loader), built with the
// original toolchain and CP_ENABLED.
// Cases: parsers, missing file, the shipped default file, an empty file, a partial file, malformed and
// out-of-range values, Enabled=0, every switch flipped, the SkipActs list, the user folder name, the live
// state cleared by Startup, [GWX] IniParserFix (its old name, every profile on, the Sensors.cfg re-read, the trim).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CommunityPatches.h"
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPShared.h"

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
    CHECK(n == 159);              // every key of communitypatches.ini.md plus the fix keys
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
    // the parameters of FoggyStormsWeather: Stiebler's / GWX's weather (N3.md "Weather variants")
    CHECK(o.stiebler.foggyStormsWeather && o.stiebler.foggyStormsVariant == 0 && o.stiebler.foggyStormsChangeHours == 0);
    CHECK(o.stiebler.foggyStormsMinWind == 3.0f && o.stiebler.foggyStormsPolarMinWind == 7.5f);
    CHECK(o.stiebler.foggyStormsRainFogHours == 72 && o.stiebler.foggyStormsResetWind == 3.0f);
    CHECK(o.stiebler.foggyStormsRainFogChanges == 2 && o.stiebler.foggyStormsCalmWindMax == 3);
    CHECK(o.stiebler.foggyStormsRerollWindMax == 15);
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
        "[GWX]\nUserFolderName=ABCDEFGHIJKLMNOPQRSTUVWXYZ\n");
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

// [Stiebler] FoggyStorms...: OneAlex's set as documented (N3.md "Weather variants", dist/communitypatches_onealex.ini),
// then malformed values (the default stays) and values out of range (clamped)
static void TestWeatherKeys()
{
    CommunityPatchOptions o;
    CHECK(Load(TempIni("cp_wx.ini",
        "[Stiebler]\nFoggyStormsWeather=1\nFoggyStormsVariant=1\nFoggyStormsChangeHours=18\nFoggyStormsMinWind=0\n"
        "FoggyStormsPolarMinWind=5.0\nFoggyStormsRainFogChanges=2\nFoggyStormsCalmWindMax=3\n"
        "FoggyStormsRerollWindMax=15\n"), o) == kLoaded);
    CHECK(WarningCount() == 0);
    CHECK(o.stiebler.foggyStormsWeather && o.stiebler.foggyStormsVariant == 1 && o.stiebler.foggyStormsChangeHours == 18);
    CHECK(o.stiebler.foggyStormsMinWind == 0.0f && o.stiebler.foggyStormsPolarMinWind == 5.0f);
    CHECK(o.stiebler.foggyStormsRainFogChanges == 2 && o.stiebler.foggyStormsCalmWindMax == 3);
    CHECK(o.stiebler.foggyStormsRerollWindMax == 15);
    CHECK(o.stiebler.foggyStormsRainFogHours == 72 && o.stiebler.foggyStormsResetWind == 3.0f);   // missing: GWX
    CHECK(Load(TempIni("cp_wx.ini",
        "[Stiebler]\nFoggyStormsVariant=OneAlex\nFoggyStormsChangeHours=1.5\nFoggyStormsMinWind=calm\n"
        "FoggyStormsPolarMinWind=\nFoggyStormsRainFogHours=x\nFoggyStormsResetWind=3,0\n"
        "FoggyStormsRainFogChanges=two\nFoggyStormsCalmWindMax=0x\nFoggyStormsRerollWindMax=15m\n"), o) == kLoaded);
    CHECK(WarningCount() == 9);         // nine malformed values: the defaults
    CHECK(o.stiebler.foggyStormsVariant == 0 && o.stiebler.foggyStormsChangeHours == 0);
    CHECK(o.stiebler.foggyStormsMinWind == 3.0f && o.stiebler.foggyStormsPolarMinWind == 7.5f);
    CHECK(o.stiebler.foggyStormsRainFogHours == 72 && o.stiebler.foggyStormsResetWind == 3.0f);
    CHECK(o.stiebler.foggyStormsRainFogChanges == 2 && o.stiebler.foggyStormsCalmWindMax == 3);
    CHECK(o.stiebler.foggyStormsRerollWindMax == 15);
    CHECK(Load(TempIni("cp_wx.ini",
        "[Stiebler]\nFoggyStormsVariant=2\nFoggyStormsChangeHours=-1\nFoggyStormsMinWind=-1\n"
        "FoggyStormsPolarMinWind=20\nFoggyStormsRainFogHours=100000\nFoggyStormsResetWind=99\n"
        "FoggyStormsRainFogChanges=0\nFoggyStormsCalmWindMax=16\nFoggyStormsRerollWindMax=-3\n"), o) == kLoaded);
    CHECK(WarningCount() == 9);         // nine values out of range: clamped
    CHECK(o.stiebler.foggyStormsVariant == 1 && o.stiebler.foggyStormsChangeHours == 0);
    CHECK(o.stiebler.foggyStormsMinWind == 0.0f && o.stiebler.foggyStormsPolarMinWind == 15.0f);
    CHECK(o.stiebler.foggyStormsRainFogHours == 720 && o.stiebler.foggyStormsResetWind == 15.0f);
    CHECK(o.stiebler.foggyStormsRainFogChanges == 1 && o.stiebler.foggyStormsCalmWindMax == 15);
    CHECK(o.stiebler.foggyStormsRerollWindMax == 0);
}

// dist/communitypatches_onealex.ini (next to the shipped file): no warning, every key of the table, and the
// weather parameters = OneAlex's set (N3.md "Weather variants")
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
    CHECK(o.stiebler.foggyStormsWeather && !o.hsie.badWeatherFix && o.hsie.randomFirstWeatherPeriod);
    CHECK(o.stiebler.foggyStormsVariant == 1 && o.stiebler.foggyStormsChangeHours == 18);
    CHECK(o.stiebler.foggyStormsMinWind == 0.0f && o.stiebler.foggyStormsPolarMinWind == 5.0f);
    CHECK(o.stiebler.foggyStormsRainFogChanges == 2 && o.stiebler.foggyStormsCalmWindMax == 3);
    CHECK(o.stiebler.foggyStormsRerollWindMax == 15);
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

// The live state (CP_SHARED) after Startup: zero except the dials pointer the exe sets (GwxCompat::Fill used
// to clear it; InterfaceStartup does now).  Its layout is test_cp_interface's TestLayout.
// [GWX] IniParserFix: on in every profile (no file, an empty file, Enabled=0); a file without the key reads its old
// name IniNewSectionFix; Startup reads Sensors.cfg again only when it is on (CP_ReloadSensorParams, counted by
// stub_exe_globals.cpp); TrimIniName trims only when it is on.
extern int g_cpReloadSensorParamsCalls;
static void TestIniParserFix()
{
    CommunityPatchOptions o;
    CHECK(Load(TempIni("..\\no_such_dir\\communitypatches.ini", ""), o) == kFileMissing && o.gwx.iniParserFix);
    CHECK(Load(TempIni("cp_ipf.ini", "; nothing\n"), o) == kLoaded && o.gwx.iniParserFix);
    CHECK(Load(TempIni("cp_ipf.ini", "[General]\nEnabled=0\n[GWX]\nIniParserFix=0\n"), o) == kDisabled && o.gwx.iniParserFix);
    CHECK(Load(TempIni("cp_ipf.ini", "[GWX]\nIniParserFix=0\n"), o) == kLoaded && !o.gwx.iniParserFix);
    CHECK(Load(TempIni("cp_ipf.ini", "[GWX]\nIniNewSectionFix=0\n"), o) == kLoaded && !o.gwx.iniParserFix);   // old name
    CHECK(Load(TempIni("cp_ipf.ini", "[GWX]\nIniNewSectionFix=1\n"), o) == kLoaded && o.gwx.iniParserFix);
    CHECK(Load(TempIni("cp_ipf.ini", "[GWX]\nIniParserFix=1\nIniNewSectionFix=0\n"), o) == kLoaded && o.gwx.iniParserFix);
    CHECK(Load(TempIni("cp_ipf.ini", "[GWX]\nIniParserFix=0\nIniNewSectionFix=1\n"), o) == kLoaded && !o.gwx.iniParserFix);
    CHECK(WarningCount() == 0);
    CHECK(Load(TempIni("cp_ipf.ini", "[GWX]\nIniNewSectionFix=maybe\n"), o) == kLoaded && o.gwx.iniParserFix);
    CHECK(WarningCount() == 1);                     // malformed (under the old name): the default kept
    // Startup: the sensor table read again with the switch on (no file: on), not with it off
    char dir[MAX_PATH + 32];
    sprintf(dir, "%sipf_dir\\", g_dir);
    CreateDirectoryA(dir, NULL);
    char ini[MAX_PATH + 64];
    sprintf(ini, "%scommunitypatches.ini", dir);
    DeleteFileA(ini);
    int calls = g_cpReloadSensorParamsCalls;
    Startup(dir);
    CHECK(g_cp.gwx.iniParserFix && g_cpReloadSensorParamsCalls == calls + 1);
    FILE* f = fopen(ini, "w");
    if (f) {
        fputs("[GWX]\nIniParserFix=0\n", f);
        fclose(f);
    }
    Startup(dir);
    CHECK(!g_cp.gwx.iniParserFix && g_cpReloadSensorParamsCalls == calls + 1);
    // TrimIniName (SH3Commands::GetCommandID's name): in place, spaces and tabs only, nothing when off
    char a[32];
    strcpy(a, " \tRise UZO\t ");
    CHECK(TrimIniName(a) == a && strcmp(a, " \tRise UZO\t ") == 0);    // (off: Startup above)
    g_cp.gwx.iniParserFix = true;
    CHECK(TrimIniName(a) == a && strcmp(a, "Rise UZO") == 0);
    strcpy(a, "Help");
    CHECK(strcmp(TrimIniName(a), "Help") == 0);
    strcpy(a, " \t ");
    CHECK(strcmp(TrimIniName(a), "") == 0);
    strcpy(a, "a\nb ");
    CHECK(strcmp(TrimIniName(a), "a\nb") == 0);                         // (only blanks: a newline stays)
    CHECK(TrimIniName(NULL) == NULL);
    DeleteFileA(ini);
    RemoveDirectoryA(dir);
}

static void TestLiveStateCleared()
{
    memset(&CP_SHARED, 0x5a, sizeof(CP_SHARED));
    char dir[MAX_PATH + 32];
    sprintf(dir, "%s..\\no_such_dir\\", g_dir);
    Startup(dir);
    const unsigned char* p = (const unsigned char*)&CP_SHARED;
    for (unsigned i = 0; i < sizeof(CP_SHARED); i++)
        if ((i < 8 || i >= 12) && p[i]) {
            printf("FAIL: live state byte %#x not zero after Startup\n", i);
            g_failures++;
            break;
        }
    CHECK(CP_SHARED.asdicMinSurface == 0.0f && CP_SHARED.periscopeVibration == 0);
}

// [GWX] UserFolderName: one folder inside My Documents, else the vanilla "SH3" with a warning.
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
    CHECK(Load(TempIni("cp_uf_ok.ini", "[GWX]\nUserFolderName=  GWX3  \n"), o) == kLoaded);
    CHECK(strcmp(o.gwx.userFolderName, "GWX3") == 0 && WarningCount() == 0);
    static const char* const kBadIni[] = { "[GWX]\nUserFolderName=\n", "[GWX]\nUserFolderName=..\\..\\x\n",
                                           "[GWX]\nUserFolderName=C:\\Games\n", "[GWX]\nUserFolderName=a/b\n",
                                           "[GWX]\nUserFolderName=.\n", "[GWX]\nUserFolderName=ABCDEFGHIJKLMNOP\n" };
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
    TestPartialFile();
    TestBadValues();
    TestWeatherKeys();
    TestDisabled();
    TestAllSwitchesFlipped();
    TestUserFolderName();
    TestIniParserFix();
    TestLiveStateCleared();
    if (g_failures)
        printf("%d failure(s)\n", g_failures);
    else
        printf("all tests passed\n");
    return g_failures ? 1 : 0;
}
