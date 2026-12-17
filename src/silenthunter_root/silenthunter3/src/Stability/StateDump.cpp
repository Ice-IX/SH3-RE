// StateDump.cpp -- communitypatches.ini [Debug] StateDump / StateDumpSeconds (StateDump.h; user guide
// docs/modernization/WP8_STATEDUMP.md; comparison re/tools/statedump_compare.py).
//
// The same file is compiled into the VC7.1 build of SH3-Premodernization (v2.0 behaviour) and into the
// VS2022 build of SH3-Modernization (stage 3a), so that the two dumps of one save can be compared.  It is in
// the Stability folder because build_exe.py and vs/gen_projects.py compile every .cpp of that folder into
// sh3.exe in every build mode; it has nothing to do with the stage-2 fixes.
//
// Dump format (one file per run, one value per line, a stable order):
//     <key> <type> <value> [<hex bits>]
// type i = integer (decimal), u = unsigned (hex), b = bool (0 / 1), s = string ("..." with \\, \" and \xNN),
// f = float (%.9g, then the 8 hex digits of its bits), d = double (%.17g, then the 16 hex digits).
// The hex bits are the exact value (MSVCR71 and the UCRT print the decimal text of a few values differently:
// NaN, infinity, -0.0, ties); the compare tool reads them.  Lines starting with '#' and keys starting with
// "meta." are not compared.  No pointer is printed (addresses differ between runs): only whether it is set.
//
// The game objects are read through views at the offsets their headers assert (game/scene.h,
// SimData/SimData.h, Mission/MisUnitsConfig.h, Menu/Gui/Dials.cpp, game/gameinfo_decls.h, EnvSim/SEnvMgr.h):
// those headers need the game library's include path and declare conflicting views of the same classes, so
// this TU, like the CommunityPatches TUs, does not include them.  Everything is read inside __try: a dump
// can be incomplete ("error" line), it never takes the game down.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <math.h>
#include <stdarg.h>
#include "../Kernel/Kernel.h"           // sObject::HFindByID, Random32, RandomSeed
#include "../Utils/Utils.h"             // GetTimeCompr
#include "../Menu/Gui/GuiDials.h"       // g_pGuiDials
#include "Stability.h"                  // StabOn, StabSwitchRead
#include "StateDump.h"
#ifdef CP_ENABLED
#include "../CommunityPatches/CommunityPatches.h"
#endif
#ifdef MOD_ENABLED
#include "../Modernization/ModCalc.h"
#endif

#include "../game/CrewRec.h"         // SCrewRec, g_crew
extern int g_CampaignMode;              // 0x5f603c (game/gameinfo_decls.h): 0 II, 1 VII, 2 IX, 3 XXI
void StopTime(bool stop, bool force);   // 0x403f90 (SH3/Game.cpp): the pause key's time stop

namespace
{
// ------------------------------------------------------------------ settings and run state
bool     s_on;                          // [Debug] StateDump
int      s_seconds = 60;                // [Debug] StateDumpSeconds
bool     s_pause = true;                // [Debug] StateDumpPause
char     s_dir[MAX_PATH + 2];           // the game folder (with a trailing separator)
char     s_ini[MAX_PATH + 40];          // <game folder>communitypatches.ini
const unsigned kSeed = 0x53483344;      // the fixed seed of a run ("SH3D")

enum { kIdle, kRunning };
int      s_state = kIdle;
int      s_run;                         // runs started in this session (the file number)
int      s_mode;                        // the multiplayer master's mode when the run started (0 new, 3 load)
double   s_time;                        // game seconds since the end of the load
int      s_steps;                       // CGameSim::Action calls with game time since the end of the load
int      s_frames;                      // DoFrame calls since the end of the load
int      s_cmdMax;                      // [Debug] CommandLog: the line limit (0 = off)
int      s_cmdLines;                    // lines written to CommandLog.log
FILE    *s_cmdF;                        // CommandLog.log, opened on the first line
unsigned s_frame;                       // DoFrame calls since the start (every frame, not only in a run)
unsigned s_traceUntil;                  // CmdTrace: the last frame of per-frame lines
bool     s_captured;                    // the positions one second before the end are kept

// ------------------------------------------------------------------ the views (offsets as asserted)
struct SdVec { long grow; void **data; long size; long capacity; };    // TVector (SimData/TVector.h)
template <class T> inline T &At(const void *p, unsigned off) { return *(T *)((const char *)p + off); }

// CGameSim (game/scene.h)
const unsigned kSimSeaWindSpeed = 0x2a8 + 0xb4 + 0x74;  // m_water (+0x2a8) .m_sea (+0xb4) .m_windSpeed (+0x74)
const unsigned kSimSeaWindDir   = 0x2a8 + 0xb4 + 0x8c;  // .m_windDir[3]
const unsigned kSimFogAbove = 0x7a8, kSimFogUnder = 0x7b4, kSimFogDistance = 0x7c0;
const unsigned kSimMission = 0x7e4, kSimUnits = 0x7ec, kSimPlayer = 0x7f8, kSim820 = 0x820;
const unsigned kSimSeconds = 0x824, kSimHours = 0x828, kSimTime = 0x82c, kSim848 = 0x848;
// CMission (SimData/SimData.h)
const unsigned kMisWeather = 0x275c, kMisGroups = 0x279c, kMisUnits = 0x27ac;
// CMisUnitsConfig (Mission/MisUnitsConfig.h)
const unsigned kMucDate = 0x14, kMucTime = 0x18, kMucLogicTimer = 0x1c, kMuc20 = 0x20, kMuc24 = 0x24;
// kMucCrewFit: three longs, the crew counts by health 0 fit / 1 wounded / 2 lost that CountCrewGrades (sh3 0x440180,
// called at 0x4bad8e / 0x4d8227) stores at +0x6c / +0x70 / +0x74 (MisUnitsConfig.h still names them m_nCampaignDay /
// Month / Year; labelled so here until 2026-12-16, TEST_DECISIONS.md item 8)
const unsigned kMucCrewFit = 0x6c, kMucPlayer = 0x88, kMucServer = 0x2c2c;
// CUnit (SimData/SimData.h, ENG_ASSERT_* there)
const unsigned kUnitX = 0x08, kUnitZ = 0x10, kUnitY = 0x18, kUnitWaypoints = 0x24, kUnitCurWp = 0x34;
const unsigned kUnitSpawned = 0x48, kUnitType = 0x4c, kUnitCountry = 0x50, kUnitClass = 0x54, kUnitName = 0x58;
const unsigned kUnitSide = 0x5c, kUnitCommander = 0x60, kUnitGroup = 0x74, kUnitHeading = 0x78, kUnitSpeed = 0x7c;
const unsigned kUnitPersistent = 0xb6, kUnitObject = 0xbc, kUnitFlags = 0xc0;
// CUnitGroup
const unsigned kGroupCategory = 0x1c, kGroupName = 0x20, kGroupUnits = 0x24, kGroupLeader = 0x34;
// sObject (Kernel/Kernel.h): local +0x38, world +0x6c (Transform3D: m[3][3], t[3] at +0x24)
const unsigned kObjName = 0x1c, kObjLocalT = 0x38 + 0x24, kObjWorldM = 0x6c, kObjWorldT = 0x6c + 0x24;
const unsigned kObjVisible = 0xaf;
// the hull controller of a unit's object (class 0x3420f55b: SH3Collisions' ColisionableObject, m_fHitPoints / m_fMaxHitPoints / m_nDamageType)
const unsigned kHullClass = 0x3420f55b, kHullMax = 0xb4, kHull = 0xb8, kHull170 = 0x170;
// the player boat (g_pGuiDials->m_sub, Submarine; Menu/Gui/Dials.cpp SDialsSubV)
// EnvSim's render controller (EnvSim/SEnvMgr.h): its SEnvMgr at +0x40
const unsigned kEnvSimClass = 0x31e14cee, kEnvMgr = 0x40;

// ------------------------------------------------------------------ output
FILE *s_f;

void Esc(const char *s, int max)
{
    fputc('"', s_f);
    for (int i = 0; s && s[i] && i < max; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\')
            fprintf(s_f, "\\%c", c);
        else if (c < 0x20 || c >= 0x7f)
            fprintf(s_f, "\\x%02x", c);
        else
            fputc(c, s_f);
    }
    fputc('"', s_f);
}
void PutS(const char *k, const char *v, int max = 260)
{
    fprintf(s_f, "%s s ", k);
    Esc(v, max);
    fputc('\n', s_f);
}
void PutI(const char *k, long v) { fprintf(s_f, "%s i %ld\n", k, v); }
void PutU(const char *k, unsigned long v) { fprintf(s_f, "%s u 0x%08lx\n", k, v); }
void PutB(const char *k, bool v) { fprintf(s_f, "%s b %d\n", k, v ? 1 : 0); }
void PutF(const char *k, float v)
{
    unsigned long bits;
    memcpy(&bits, &v, sizeof(bits));
    fprintf(s_f, "%s f %.9g 0x%08lx\n", k, (double)v, bits);
}
void PutD(const char *k, double v)
{
    unsigned long bits[2];
    memcpy(bits, &v, sizeof(bits));
    fprintf(s_f, "%s d %.17g 0x%08lx%08lx\n", k, v, bits[1], bits[0]);
}
// a key from a prefix and a suffix (keys are short: no overflow)
char s_key[256];
const char *K(const char *prefix, const char *name)
{
    _snprintf(s_key, sizeof(s_key) - 1, "%s.%s", prefix, name);
    s_key[sizeof(s_key) - 1] = 0;
    return s_key;
}
const char *KI(const char *prefix, const char *name, int i)
{
    _snprintf(s_key, sizeof(s_key) - 1, "%s.%s[%d]", prefix, name, i);
    s_key[sizeof(s_key) - 1] = 0;
    return s_key;
}

bool OpenOut(const char *name)
{
    char path[MAX_PATH + 64];
    _snprintf(path, sizeof(path) - 1, "%s%s", s_dir, name);
    path[sizeof(path) - 1] = 0;
    s_f = fopen(path, "w");
    return s_f != 0;
}

void Meta()
{
    fprintf(s_f, "# SH3 state dump (communitypatches.ini [Debug] StateDump; docs/modernization/WP8_STATEDUMP.md)\n");
    fprintf(s_f, "# line: <key> <type> <value> [<hex bits>]; re/tools/statedump_compare.py A B\n");
    PutS("meta.format", "statedump 1");
#if _MSC_VER >= 1900
    PutS("meta.compiler", "VS2022 (UCRT)");
#else
    PutS("meta.compiler", "VC7.1 (MSVCR71)");
#endif
    PutI("meta.msc_ver", _MSC_VER);
    PutS("meta.modes",
#ifdef CP_ENABLED
         "cp "
#endif
#ifdef MOD_ENABLED
         "mod "
#endif
         "stab");
    SYSTEMTIME t;
    GetLocalTime(&t);
    char buf[64];
    _snprintf(buf, sizeof(buf) - 1, "%04u-%02u-%02u %02u:%02u:%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
              t.wSecond);
    buf[sizeof(buf) - 1] = 0;
    PutS("meta.written", buf);
}

// ------------------------------------------------------------------ ini values
bool ParseOnOff(const char *s, bool def)
{
    while (*s == ' ' || *s == '\t')
        s++;
    if (!*s)
        return def;
    return StabSwitchValue(s, def ? 1 : 0) != 0;     // 1/0, on/off, true/false, yes/no (Stability.h's rules)
}

void ReadSettings()
{
    char buf[64];
    GetPrivateProfileStringA("Debug", "StateDump", "", buf, sizeof(buf), s_ini);
    s_on = ParseOnOff(buf, false);
    // the numbers: a value that is not an unsigned integer ("1.5", "10abc", "-5") keeps the default (StabUIntValue,
    // TEST_DECISIONS.md item 3); above the range: the top of the range
    unsigned int n;
    GetPrivateProfileStringA("Debug", "StateDumpSeconds", "", buf, sizeof(buf), s_ini);
    s_seconds = StabUIntValue(buf, &n) && n > 0 ? (n > 3600 ? 3600 : (int)n) : 60;
    GetPrivateProfileStringA("Debug", "StateDumpPause", "", buf, sizeof(buf), s_ini);
    s_pause = ParseOnOff(buf, true);
    GetPrivateProfileStringA("Debug", "CommandLog", "", buf, sizeof(buf), s_ini);
    s_cmdMax = StabUIntValue(buf, &n) ? (n > 2147483647u ? 2147483647 : (int)n) : 0;
}

#if defined(STAB_ENABLED) && defined(STAB_EXE)
// Every STAB_SWITCH of the sources and its default (re/tests/test_statedump.py keeps this list equal to the
// code's, as test_stab_switches.py does for the ini and the list of fixes).
struct SdSwitch { const char *name; int def; };
const SdSwitch kSwitches[] = {
    // BEGIN STAB SWITCHES
    {"AftReloadDragSlot", 1}, {"AutoEngageDefault", 1}, {"BoatInfoVariant", 1}, {"CareerReplayPlayback", 0},
    {"CheckBrokenFiles", 1}, {"ClampCameraZoom", 1}, {"DamagedRoomTubeIcons", 0}, {"DeleteWarningText", 1}, {"EmblemRenownCheck", 1},
    {"ExtraReservesCaption", 1}, {"FixAIAfterLoad", 1}, {"FixAftRoomCasualties", 1}, {"FixAllFlagModels", 1},
    {"FixAnimationEndDetection", 1}, {"FixAnyCompartmentFlooding", 1}, {"FixAswWaitAndListen", 0},
    {"FixAxisRotationReset", 1}, {"FixBarracksDisplay", 1}, {"FixBridgeDoubleClick", 1}, {"FixCalendarLeapDay", 1},
    {"FixCameraCycleSensorOnly", 0}, {"FixCareerFlotillaList", 1}, {"FixCareerStartEntry", 1},
    {"FixCareerStatusText", 1},
    {"FixCareerSummaryShips", 1}, {"FixCoatingDisplay", 1}, {"FixCollisionBoxRotation", 1},
    {"FixCollisionCrewReaction", 0}, {"FixContactAspectStern", 1}, {"FixContactRangeNoise", 0},
    {"FixContactSampleFields", 1},
    {"FixCrashDiveAlarm", 1}, {"FixCrewHoverZoom", 1}, {"FixCrewReportTimeout", 1}, {"FixCrewSoundVariant6", 1},
    {"FixCrewSwapCompartment", 1},
    {"FixDamageControlCasualties", 0}, {"FixDangerStateTest", 0}, {"FixDegenerateCollisionFaces", 0},
    {"FixDepartureBaseLookup", 1}, {"FixDeviceResetRetry", 0}, {"FixDismissToPool", 1}, {"FixDiveOfficerPost", 1},
    {"FixDudEffectRepeat", 1}, {"FixDuplicateItemRepair", 1}, {"FixEnvDateAfterLoad", 1}, {"FixExtAnimEmptyRange", 1},
    {"FixFastSecondClick", 0}, {"FixFlotillaBaseDocking", 0}, {"FixFlotillaLastDay", 1}, {"FixFreeHiring", 1},
    {"FixGlobalWindOnEffects", 1}, {"FixGridSquareNumbers", 1}, {"FixGunCrewFriendlyTargets", 1},
    {"FixGunLockKeepsType", 1}, {"FixHireOfficerPost", 1}, {"FixHudClockDate", 0}, {"FixIndicatorLamps", 1},
    {"FixInteriorSwayInit", 0}, {"FixInteriorTextureEffects", 0}, {"FixKernelControllers", 1},
    {"FixLargeMessages", 0}, {"FixLateWarQuit", 1}, {"FixLongOneLineText", 1}, {"FixLookoutDeadAhead", 1},
    {"FixLookoutSweepSpeed", 1}, {"FixMapGridDarkLines", 1},
    {"FixMapKeyScrollSpeed", 1},
    {"FixMapToolsNameRead", 1}, {"FixMapZoomSort", 1}, {"FixMedalExperienceSum", 0}, {"FixMedalHighlight", 1},
    {"FixMedalHitPoints", 1}, {"FixMediaKeyMouseLook", 1}, {"FixMenuBarDir", 1}, {"FixMessageQueueOverflow", 1},
    {"FixMineDepthBand", 0}, {"FixMissionTimeTrigger", 0},
    {"FixMpGeneratorScriptedLayer", 1}, {"FixMpGeneratorServiceDates", 1}, {"FixMpGeneratorShallowTest", 1},
    {"FixNetMissionLine", 1}, {"FixNetMultiBarrelShots", 1}, {"FixNewCareerCancel", 1},
    {"FixOfficerDropCompartment", 1}, {"FixOneFrameClick", 1}, {"FixOrbitCameraCentre", 1},
    {"FixPatrolReportRank", 1}, {"FixPlayerRankEvolution", 1}, {"FixPoolListBounds", 1},
    {"FixPortDropSelection", 1}, {"FixPortTorpedoLoadout", 0}, {"FixProfileScanKeepsRank", 1},
    {"FixPromotedOfficerPost", 1}, {"FixPromotionMarks", 1}, {"FixRadarModelLookup", 1},
    {"FixRadioFileLastLine", 1},
    {"FixRadioLineNoText", 1}, {"FixRadioQueueSkip", 0}, {"FixRealismEscape", 1}, {"FixReflectionClipRestore", 0},
    {"FixRefusedPortDays", 0}, {"FixRestMarkMorale", 1}, {"FixReturnOfficerFull", 1}, {"FixSaveExitFlag", 1},
    {"FixSaveKeepsCourse", 1}, {"FixSaveLastAttacker", 0}, {"FixSaveWindowMessages", 0}, {"FixSavedCrewReports", 1},
    {"FixScopeTargetPointer", 1}, {"FixSearchlightFalloff", 1}, {"FixSensorArcWrap", 1}, {"FixSensorDivisions", 1},
    {"FixSensorStationCount", 1}, {"FixShallowWaterLookAhead", 1},
    {"FixShipCmdShafts", 1}, {"FixSinglePointBuoyancy", 1},
    {"FixSinkingShipHydrophone", 1}, {"FixSnorkelPicture", 0}, {"FixSonarPingRanking", 1}, {"FixSpraySpeedRamp", 1},
    {"FixStarShellFlareCheck", 0}, {"FixStartYearBoatType", 1}, {"FixStateMachineVarBetween", 1},
    {"FixSubMarkerHeight", 0}, {"FixSunDeclination", 1}, {"FixSunkShipsReturn", 1}, {"FixSwapCrewCategory", 1},
    {"FixTdcEmptyTubeSpeed", 1}, {"FixToolTipFadeIn", 1}, {"FixTorpedoHitMorale", 1}, {"FixTorpedoStockLines", 1},
    {"FixTorpedoStockReroll", 0}, {"FixTrafficSkipAfterRemoval", 0}, {"FixWarOverCareerInfo", 1},
    {"FixWatchPlanFlakCheck", 1}, {"FixWaterCrossingDepth", 1}, {"FixWoundedBadge", 1}, {"FixWoundedCounter", 1},
    {"FixWoundedToBunks", 1}, {"FixZoneLinkRelink", 0}, {"FixZonesForceMultiplier", 0}, {"FlakPairRenownCheck", 1},
    {"IniParserFix", 1}, {"KeepPrePatrolPurchases", 1}, {"MissionBoatPreselect", 1}, {"PeriscopeNameLength", 1},
    {"PortTorpedoSwapRecord", 1}, {"SnorkelRefitTime", 1}, {"TowerDefaultGuns", 1}, {"TowerListHighlight", 1},
    // END STAB SWITCHES
};
#endif

#ifdef CP_ENABLED
void PutOption(const CommunityPatches::OptionDesc &d)
{
    using namespace CommunityPatches;
    char key[128];
    _snprintf(key, sizeof(key) - 1, "%s.%s", d.section, d.key);
    key[sizeof(key) - 1] = 0;
    const char *field = (const char *)&g_cp + d.offset;
    int n = d.type == kFloats || d.type == kInts || d.type == kColors ? d.count : 1;
    for (int i = 0; i < n; i++) {
        char k[160];
        if (n > 1)
            _snprintf(k, sizeof(k) - 1, "%s[%d]", key, i);
        else
            _snprintf(k, sizeof(k) - 1, "%s", key);
        k[sizeof(k) - 1] = 0;
        switch (d.type) {
        case kBool: PutB(k, *(const bool *)field); break;
        case kInt: case kInts: PutI(k, ((const int *)field)[i]); break;
        case kColor: case kColors: PutU(k, ((const unsigned *)field)[i]); break;
        case kFloat: case kFloats: PutF(k, ((const float *)field)[i]); break;
        default: PutS(k, field, d.size); break;
        }
    }
}
#endif

void IniDumpBody()
{
    PutS("meta.ini", s_ini);
    PutB("file.present", GetFileAttributesA(s_ini) != INVALID_FILE_ATTRIBUTES);
    // [General] .. [Misc]: the community-patch options as the game uses them (g_cp, after Startup)
#ifdef CP_ENABLED
    PutB("cp.compiled", true);
    PutB("cp.fileFound", g_cp.general.fileFound);
    int count = 0;
    const CommunityPatches::OptionDesc *opts = CommunityPatches::Options(&count);
    for (int i = 0; i < count; i++)
        PutOption(opts[i]);
    PutI("cp.warnings", CommunityPatches::WarningCount());
    for (int w = 0; w < CommunityPatches::WarningCount(); w++)
        PutS(KI("cp", "warning", w), CommunityPatches::Warning(w));
#else
    PutB("cp.compiled", false);
#endif
    // [Stability]: Enabled, and each switch: its own value (".switch") and whether the fix is on (Enabled too)
#if defined(STAB_ENABLED) && defined(STAB_EXE)
    int on = StabOn();
    PutB("Stability.Enabled", on != 0);
    for (int s = 0; s < (int)(sizeof(kSwitches) / sizeof(kSwitches[0])); s++) {
        int v = StabSwitchRead(kSwitches[s].name, kSwitches[s].def);
        char k[128];
        _snprintf(k, sizeof(k) - 1, "Stability.%s.switch", kSwitches[s].name);
        k[sizeof(k) - 1] = 0;
        PutB(k, v != 0);
        PutB(K("Stability", kSwitches[s].name), on && v);
    }
#endif
    // [Display]: parsed as Modernization.cpp's ReadDisplaySection parses it
#ifdef MOD_ENABLED
    {
        bool present = GetFileAttributesA(s_ini) != INVALID_FILE_ATTRIBUTES;
        static char buf[mod::kDisplayKeys][96];
        const char *values[mod::kDisplayKeys];
        for (int k = 0; k < mod::kDisplayKeys; k++) {
            values[k] = NULL;
            if (!present)
                continue;
            buf[k][0] = 0;
            GetPrivateProfileStringA(mod::kDisplaySection, mod::DisplayKeyAt(k).key, "\x01", buf[k], sizeof(buf[k]), s_ini);
            if (buf[k][0] != 1)
                values[k] = buf[k];
        }
        mod::DisplayConfig c;
        mod::ParseDisplayConfig(c, present, values);
        PutI("Display.Width", c.width); PutI("Display.Height", c.height);
        PutI("Display.WindowMode", c.windowMode); PutI("Display.RefreshRate", c.refreshRate);
        PutI("Display.UIScaleMode", c.scaleMode);
        PutI("Display.UILayoutSize[0]", c.layoutW); PutI("Display.UILayoutSize[1]", c.layoutH);
        PutI("Display.LoadingLayoutSize[0]", c.loadingW); PutI("Display.LoadingLayoutSize[1]", c.loadingH);
        PutI("Display.EventCameraLayoutSize[0]", c.eventW); PutI("Display.EventCameraLayoutSize[1]", c.eventH);
        PutI("Display.UIFilter", c.uiFilter); PutI("Display.FOVMode", c.fovMode);
        PutI("Display.AntiAliasing", c.antiAliasing); PutU("Display.warnings", c.warnings);
    }
#endif
    // [Debug]: this module's keys (other modules' keys: see raw.Debug below)
    PutB("Debug.StateDump", s_on);
    PutI("Debug.StateDumpSeconds", s_seconds);
    PutB("Debug.StateDumpPause", s_pause);
    // the file as it is: every key = value of every section, in file order
    static char names[0x8000], sec[0x8000];
    DWORD n = GetPrivateProfileSectionNamesA(names, sizeof(names), s_ini);
    for (const char *nm = names; n && *nm; nm += strlen(nm) + 1) {
        DWORD m = GetPrivateProfileSectionA(nm, sec, sizeof(sec), s_ini);
        for (const char *e = sec; m && *e; e += strlen(e) + 1) {
            const char *eq = strchr(e, '=');
            char k[200];
            int kl = eq ? (int)(eq - e) : (int)strlen(e);
            if (kl > 120)
                kl = 120;
            _snprintf(k, sizeof(k) - 1, "raw.%.60s.%.*s", nm, kl, e);
            k[sizeof(k) - 1] = 0;
            PutS(k, eq ? eq + 1 : "");
        }
    }
}

// ------------------------------------------------------------------ the world
// The positions of the unit objects one second before the end (the measured speed)
enum { kMaxKept = 4096 };
struct SdKept { const void *unit; float t[3]; };
SdKept s_kept[kMaxKept];
int    s_nKept;

const void *ObjOf(const void *unit) { return At<void *>(unit, kUnitObject); }

void KeepUnit(const void *unit)
{
    const void *obj = unit ? ObjOf(unit) : 0;
    if (!obj || s_nKept >= kMaxKept)
        return;
    s_kept[s_nKept].unit = unit;
    memcpy(s_kept[s_nKept].t, &At<float>(obj, kObjWorldT), sizeof(float) * 3);
    s_nKept++;
}

const SdKept *Kept(const void *unit)
{
    for (int i = 0; i < s_nKept; i++)
        if (s_kept[i].unit == unit)
            return &s_kept[i];
    return 0;
}

// every unit of the mission: the loose ones, then the members of each group, in the engine's order
template <class F> void ForEachUnit(void *sim, F &f)
{
    const void *mis = At<void *>(sim, kSimMission);
    if (!mis)
        return;
    const SdVec &units = At<SdVec>(mis, kMisUnits);
    for (long i = 0; i < units.size; i++)
        f(units.data[i], "unit.L", (int)i, -1);
    const SdVec &groups = At<SdVec>(mis, kMisGroups);
    for (long g = 0; g < groups.size; g++) {
        const void *grp = groups.data[g];
        if (!grp)
            continue;
        const SdVec &m = At<SdVec>(grp, kGroupUnits);
        for (long k = 0; k < m.size; k++)
            f(m.data[k], "unit.G", (int)g, (int)k);
    }
}

struct KeepAll { void operator()(const void *u, const char *, int, int) { KeepUnit(u); } };

struct DumpUnit {
    const void *player;
    void operator()(const void *u, const char *kind, int a, int b)
    {
        char p[64];
        if (b < 0)
            _snprintf(p, sizeof(p) - 1, "%s%d", kind, a);
        else
            _snprintf(p, sizeof(p) - 1, "%s%d.%d", kind, a, b);
        p[sizeof(p) - 1] = 0;
        if (!u) {
            PutB(K(p, "present"), false);
            return;
        }
        PutS(K(p, "name"), At<char *>(u, kUnitName), 80);
        PutS(K(p, "class"), At<char *>(u, kUnitClass), 80);
        PutS(K(p, "country"), At<char *>(u, kUnitCountry), 80);
        PutI(K(p, "type"), At<long>(u, kUnitType));
        PutI(K(p, "side"), At<long>(u, kUnitSide));
        PutI(K(p, "commander"), At<long>(u, kUnitCommander));
        PutB(K(p, "player"), u == player);
        PutU(K(p, "flags"), At<unsigned long>(u, kUnitFlags));
        PutB(K(p, "spawned"), At<bool>(u, kUnitSpawned));
        PutB(K(p, "in3d"), At<bool>(u, kUnitPersistent));
        PutB(K(p, "grouped"), At<void *>(u, kUnitGroup) != 0);
        PutI(K(p, "waypoints"), At<SdVec>(u, kUnitWaypoints).size);
        PutI(K(p, "waypoint"), At<long>(u, kUnitCurWp));
        PutD(K(p, "rec.x"), At<double>(u, kUnitX));
        PutD(K(p, "rec.z"), At<double>(u, kUnitZ));
        PutF(K(p, "rec.y"), At<float>(u, kUnitY));
        PutF(K(p, "rec.heading"), At<float>(u, kUnitHeading));
        PutF(K(p, "rec.speed"), At<float>(u, kUnitSpeed));
        const void *obj = ObjOf(u);
        PutB(K(p, "obj"), obj != 0);
        if (!obj)
            return;
        PutS(K(p, "obj.name"), At<char *>(obj, kObjName), 80);
        PutB(K(p, "obj.visible"), At<bool>(obj, kObjVisible));
        const float *t = &At<float>(obj, kObjWorldT);
        PutF(K(p, "pos.x"), t[0]);
        PutF(K(p, "pos.y"), t[1]);
        PutF(K(p, "pos.z"), t[2]);
        const float *lt = &At<float>(obj, kObjLocalT);
        PutF(K(p, "local.x"), lt[0]);
        PutF(K(p, "local.y"), lt[1]);
        PutF(K(p, "local.z"), lt[2]);
        const float (*m)[3] = (const float (*)[3])&At<float>(obj, kObjWorldM);
        static const char *const kM[9] = { "m00", "m01", "m02", "m10", "m11", "m12", "m20", "m21", "m22" };
        for (int i = 0; i < 9; i++)
            PutF(K(p, kM[i]), m[i / 3][i % 3]);
        // heading of the forward axis (column 2, as CGuiDials::Action: atan2(x, z) * -57.29...), degrees
        PutD(K(p, "heading"), atan2((double)m[0][2], (double)m[2][2]) * -57.295779513082323);
        const SdKept *k = Kept(u);
        PutB(K(p, "speed.measured"), k != 0);
        if (k) {
            double dx = (double)t[0] - k->t[0], dy = (double)t[1] - k->t[1], dz = (double)t[2] - k->t[2];
            PutD(K(p, "speed"), sqrt(dx * dx + dz * dz));      // scene units (10 m) per second, horizontal
            PutD(K(p, "speed.vertical"), dy);
        }
        sObject *o = (sObject *)obj;
        const void *hull = o->HFindByID(0, kHullClass, 3, 0);
        PutB(K(p, "hull.present"), hull != 0);
        if (hull) {
            PutF(K(p, "hull.max"), At<float>(hull, kHullMax));
            PutF(K(p, "hull.value"), At<float>(hull, kHull));
            PutI(K(p, "hull.state"), At<int>(hull, kHull170));
        }
    }
};

unsigned InverseOdd(unsigned a)           // a * x == 1 (mod 2^32), a odd (Newton)
{
    unsigned x = a;
    for (int i = 0; i < 5; i++)
        x *= 2 - a * x;
    return x;
}

void DumpEnv(void *sim)
{
    const SYSTEMTIME &st = At<SYSTEMTIME>(sim, kSimTime);
    PutI("env.time.year", st.wYear); PutI("env.time.month", st.wMonth); PutI("env.time.day", st.wDay);
    PutI("env.time.hour", st.wHour); PutI("env.time.minute", st.wMinute); PutI("env.time.second", st.wSecond);
    PutI("env.time.ms", st.wMilliseconds);
    PutF("env.sim.seconds", At<float>(sim, kSimSeconds));
    PutF("env.sim.hours", At<float>(sim, kSimHours));
    PutF("env.sim.m820", At<float>(sim, kSim820));
    PutF("env.sim.m848", At<float>(sim, kSim848));
    PutF("env.tc", GetTimeCompr((E_TimeCompr)0x12));
    // (CGameSim::m_worldOffset is not dumped: the game sets it only when the world origin moves under the player
    // and uses it right there; before the first move it is unset memory, which made two runs differ. WP8, 6.5)
    PutF("env.fog.above.start", At<float>(sim, kSimFogAbove)); PutF("env.fog.above.end", At<float>(sim, kSimFogAbove + 4));
    PutU("env.fog.above.color", At<unsigned>(sim, kSimFogAbove + 8));
    PutF("env.fog.under.start", At<float>(sim, kSimFogUnder)); PutF("env.fog.under.end", At<float>(sim, kSimFogUnder + 4));
    PutU("env.fog.under.color", At<unsigned>(sim, kSimFogUnder + 8));
    PutF("env.fog.distance", At<float>(sim, kSimFogDistance));
    PutF("env.sea.windSpeed", At<float>(sim, kSimSeaWindSpeed));
    for (int i = 0; i < 3; i++)
        PutF(KI("env.sea", "windDir", i), At<float>(sim, kSimSeaWindDir + 4 * i));
    const void *mis = At<void *>(sim, kSimMission);
    if (mis) {
        static const char *const kW[] = { "fog", "fogRand", "clouds", "cloudsRand", "precip", "precipRand",
                                          "windHeading" };
        for (int i = 0; i < 7; i++)
            PutI(K("env.mission", kW[i]), At<long>(mis, kMisWeather + 4 * i));
        PutF("env.mission.windSpeed", At<float>(mis, kMisWeather + 0x1c));
        PutI("env.mission.windRand", At<long>(mis, kMisWeather + 0x20));
        PutI("env.mission.weatherInterval", At<long>(mis, kMisWeather + 0x24));
        PutI("env.mission.seaType", At<unsigned char>(mis, kMisWeather + 0x28));
    }
    const void *muc = At<void *>(sim, kSimUnits);
    if (muc) {
        PutI("mission.date", At<long>(muc, kMucDate));
        PutI("mission.time", At<long>(muc, kMucTime));
        PutF("mission.logicTimer", At<float>(muc, kMucLogicTimer));
        PutI("mission.radioSteps", At<int>(muc, kMuc20));
        PutI("mission.airSteps", At<int>(muc, kMuc24));
        PutI("mission.crewFit", At<long>(muc, kMucCrewFit));             // CountCrewGrades: health 0
        PutI("mission.crewWounded", At<long>(muc, kMucCrewFit + 4));     // health 1
        PutI("mission.crewLost", At<long>(muc, kMucCrewFit + 8));        // health 2
        PutB("mission.server", At<bool>(muc, kMucServer));
    }
    // EnvSim.act's manager (the weather it simulates; the exe's copies above are what it has passed on)
    const void *env = ((sObject *)sim)->HFindByID(0, kEnvSimClass, 3, 1);
    PutB("env.envsim", env != 0);
    if (env) {
        const char *m = (const char *)env + kEnvMgr;
        PutF("env.envsim.time", At<float>(m, 0x08));
        static const char *const kD[] = { "year", "month", "day", "hour", "minute", "second", "zone" };
        for (int i = 0; i < 7; i++)
            PutI(K("env.envsim.date", kD[i]), At<int>(m, 0x0c + 4 * i));
        PutF("env.envsim.sunAltitude", At<float>(m, 0x80)); PutF("env.envsim.sunAzimuth", At<float>(m, 0x84));
        PutF("env.envsim.moonAltitude", At<float>(m, 0xa0)); PutF("env.envsim.dayFraction", At<float>(m, 0xc0));
        PutF("env.envsim.sunLight", At<float>(m, 0xe4));
        PutF("env.envsim.weatherTimer", At<float>(m, 0x3b8));
        PutI("env.envsim.fog", At<int>(m, 0x3bc)); PutI("env.envsim.clouds", At<int>(m, 0x3c0));
        PutI("env.envsim.precipitation", At<int>(m, 0x3c4));
        PutF("env.envsim.windHeading", At<float>(m, 0x3c8)); PutF("env.envsim.windSpeed", At<float>(m, 0x3cc));
        PutF("env.envsim.windHeadingTarget", At<float>(m, 0x3d0));
        PutF("env.envsim.windSpeedTarget", At<float>(m, 0x3d4));
        PutF("env.envsim.minWind", At<float>(m, 0x3dc)); PutF("env.envsim.maxWind", At<float>(m, 0x3e0));
        PutF("env.envsim.season", At<float>(m, 0x3e4));
        PutD("env.envsim.lon", At<double>(m, 0x3e8)); PutD("env.envsim.lat", At<double>(m, 0x3f0));
        PutF("env.envsim.genTimer", At<float>(m, 0x3f8)); PutB("env.envsim.genActive", At<bool>(m, 0x3fc));
        PutB("env.envsim.master", At<bool>(m, 0x4db));
    }
    // the engine's random generator (Random32; put back to where it was)
    unsigned r = Random32();
    RandomSeed((r - 0x2aa01d31u) * InverseOdd(0x7ff8a3edu));
    PutU("env.random.next", r);
}

void DumpBoat(void *sim)
{
    const void *player = At<void *>(sim, kSimPlayer);
    PutB("boat.object", player != 0);
    if (player) {
        const float *t = &At<float>(player, kObjWorldT);
        PutF("boat.pos.x", t[0]); PutF("boat.pos.y", t[1]); PutF("boat.pos.z", t[2]);
    }
    CGuiDials *d = g_pGuiDials;
    PutB("boat.dials", d != 0);
    if (!d)
        return;
    // the dials' value table (CGuiDials::Action, slot meanings in Menu/Gui/Dials.cpp): 0 depth, 1 speed, 2/3 shaft
    // rpm, 12 heading, 34 fuel fraction, 36..38 battery, 48..53 tube doors, ...; m_extra 0..5 tube states
    for (int i = 0; i < 64; i++)
        PutF(KI("boat", "dial", i), d->m_values[i]);
    for (int i = 0; i < 12; i++)
        PutF(KI("boat", "dialExtra", i), *(float *)&d->m_extra[i]);   // the int bits as before (dumps stay comparable)
    const char *sub = (const char *)d->m_sub;
    PutB("boat.sub", sub != 0);
    if (!sub)
        return;
    PutF("boat.sub.pitch", At<float>(sub, 0xa0));
    PutF("boat.sub.speed", At<float>(sub, 0x2a8));
    PutD("boat.sub.fuelCapacity", At<double>(sub, 0x358));
    PutD("boat.sub.fuel", At<double>(sub, 0x360));
    PutI("boat.sub.state390", At<int>(sub, 0x390));
    PutI("boat.sub.state394", At<int>(sub, 0x394));
    PutD("boat.sub.batteryCapacity", At<double>(sub, 0x398));
    PutD("boat.sub.battery", At<double>(sub, 0x3a0));
    const float *b1 = At<float *>(sub, 0x3ac), *b2 = At<float *>(sub, 0x3b0);
    if (b1)
        PutF("boat.sub.battery1Damage", *b1);
    if (b2)
        PutF("boat.sub.battery2Damage", *b2);
    PutF("boat.sub.m480", At<float>(sub, 0x480));
}

void DumpCrew()
{
    PutI("career.campaignMode", g_CampaignMode);
    for (int i = 0; i < 121; i++) {
        const SCrewRec &r = g_crew[i];
        if (!r.name[0] && r.id == -1)
            continue;
        char p[32];
        _snprintf(p, sizeof(p) - 1, "crew%d", i);
        p[sizeof(p) - 1] = 0;
        PutS(K(p, "name"), r.name, 0x34);
        PutI(K(p, "index"), r.m_index); PutI(K(p, "compartment"), r.id);
        PutF(K(p, "renown"), r.m_renown); PutI(K(p, "patrols"), r.m_patrols);
        PutI(K(p, "type"), r.m_type); PutI(K(p, "grade"), r.m_grade);
        PutF(K(p, "morale"), r.m_morale); PutF(K(p, "fatigue"), r.m_fatigue);
        PutI(K(p, "health"), r.m_healthStatus); PutB(K(p, "wasWounded"), r.m_wasWounded);
        PutF(K(p, "experience"), r.m_exp); PutI(K(p, "rank"), r.m_rank);
        PutI(K(p, "qualifications"), r.m_nQual); PutF(K(p, "hitPoints"), r.m_hitPoints);
    }
}

void WorldDumpBody(void *sim)
{
    PutI("meta.run", s_run);
    PutS("meta.start", s_mode == 3 ? "load" : "new");
    PutI("meta.seconds", s_seconds);
    PutU("meta.seed", kSeed);
    PutD("run.time", s_time);
    PutI("run.steps", s_steps);
    PutI("run.frames", s_frames);
    DumpEnv(sim);
    DumpBoat(sim);
    const void *muc = At<void *>(sim, kSimUnits);
    DumpUnit du;
    du.player = muc ? At<void *>(muc, kMucPlayer) : 0;
    ForEachUnit(sim, du);
    DumpCrew();
}

// __try needs a function without objects that have destructors
bool SafeIniDump()
{
    __try {
        IniDumpBody();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool SafeWorldDump(void *sim)
{
    __try {
        WorldDumpBody(sim);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool SafeKeep(void *sim)
{
    __try {
        KeepAll k;
        ForEachUnit(sim, k);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void Reseed()
{
    RandomSeed(kSeed);          // Kernel's Random32 (the game's and the plugins' own generator)
    srand(kSeed);               // the shared C runtime's rand (MSVCR71 / the UCRT)
}
}   // namespace

void StateDumpStartup(const char *exeDir)
{
    int n = exeDir ? (int)strlen(exeDir) : 0;
    if (n > MAX_PATH)
        n = MAX_PATH;
    memcpy(s_dir, exeDir, n);
    if (n && s_dir[n - 1] != '\\' && s_dir[n - 1] != '/')
        s_dir[n++] = '\\';
    s_dir[n] = 0;
    _snprintf(s_ini, sizeof(s_ini) - 1, "%scommunitypatches.ini", s_dir);
    s_ini[sizeof(s_ini) - 1] = 0;
    ReadSettings();
    if (!s_on || !OpenOut("statedump_ini.txt"))
        return;
    Meta();
    if (!SafeIniDump())
        fprintf(s_f, "error exception\n");
    fprintf(s_f, "end\n");
    fclose(s_f);
    s_f = 0;
}

bool StateDumpEnabled() { return s_on; }

bool CmdLogOn() { return s_cmdMax > 0 && s_cmdLines < s_cmdMax; }

void CmdLog(const char *fmt, ...)
{
    if (!CmdLogOn())
        return;
    if (!s_cmdF) {
        char path[MAX_PATH + 40];
        _snprintf(path, sizeof(path) - 1, "%sCommandLog.log", s_dir);
        path[sizeof(path) - 1] = 0;
        s_cmdF = fopen(path, "w");
        if (!s_cmdF) {
            s_cmdMax = 0;
            return;
        }
    }
    fprintf(s_cmdF, "f=%u ", s_frame);
    va_list a;
    va_start(a, fmt);
    vfprintf(s_cmdF, fmt, a);
    va_end(a);
    fputc('\n', s_cmdF);
    fflush(s_cmdF);
    s_cmdLines++;
}

void CmdTrace(int frames) { if (CmdLogOn()) s_traceUntil = s_frame + frames; }
bool CmdTraceOn() { return CmdLogOn() && s_frame <= s_traceUntil; }

bool StateDumpFrame(float *dt)
{
    s_frame++;
    if (s_cmdMax && s_frame % 30 == 0)
        CmdLog("tick dt=%g", *dt);
    if (!s_on || s_state != kRunning)
        return false;
    *dt = 0.01f;                // g_bRecord's fixed clock
    s_frames++;
    return true;
}

void StateDumpLoadBegin(int mode)
{
    if (!s_on || (mode != 0 && mode != 3))
        return;                 // single player only (mode 1 multiplayer, 2 replay)
    Reseed();
}

void StateDumpLoadEnd(int mode)
{
    if (!s_on || (mode != 0 && mode != 3))
        return;
    Reseed();
    s_state = kRunning;
    s_run++;
    s_mode = mode;
    s_time = 0.0;
    s_steps = 0;
    s_frames = 0;
    s_captured = false;
    s_nKept = 0;
}

void StateDumpScene(void *sim, float done)
{
    if (!s_on || s_state != kRunning || !sim || done <= 0.0f)
        return;
    s_time += done;
    s_steps++;
    if (!s_captured && s_time >= s_seconds - 1 - 0.005) {
        s_captured = true;
        if (!SafeKeep(sim))
            s_nKept = 0;
    }
    if (s_time < s_seconds - 0.005)
        return;
    s_state = kIdle;            // one dump per run; then the real clock and the input again
    char name[64];
    _snprintf(name, sizeof(name) - 1, "statedump_%d.txt", s_run);
    name[sizeof(name) - 1] = 0;
    if (OpenOut(name)) {
        Meta();
        if (!SafeWorldDump(sim))
            fprintf(s_f, "error exception\n");
        fprintf(s_f, "end\n");
        fclose(s_f);
        s_f = 0;
    }
    if (s_pause)
        StopTime(true, false);  // [Debug] StateDumpPause: the world stays as dumped, a save made now holds it (item 5)
}
