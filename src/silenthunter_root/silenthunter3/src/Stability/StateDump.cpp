// StateDump.cpp -- communitypatches.ini [Debug] StateDump / StateDumpSeconds (StateDump.h; user guide
// docs/modernization/WP8_STATEDUMP.md; comparison re/tools/statedump_compare.py).
//
// The file is on branch SH3-Modernization only (the copy on SH3-Premodernization, 5249a30, was reverted there in
// 3c71e1a0): both of this branch's toolchains compile it (VS2022, and VC7.1 through re/tools/build_exe.py).  It is
// in the Stability folder because build_exe.py and vs/gen_projects.py compile every .cpp of that folder into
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
// The game objects are read through their own classes (game/GameSim.h, SimData/SimData.h,
// Mission/MisUnitsConfig.h, Kernel/Kernel.h, SH3Collisions/ColisionableObject.h, Sim/Submarine.h,
// EnvSim/SEnvMgr.h; ../MessageNet/ is on this folder's include path for GameSim.h's IMessageNet.h).  The keys
// follow the member names; the keys renamed when the offset views went (2026-12-17) are mapped back by
// re/tools/statedump_rules.py RENAMES, so older dumps still compare.  Everything is read inside __try: a dump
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
#include "../game/GameSim.h"            // CGameSim
#include "../SimData/SimData.h"         // CMission, CUnit, CUnitGroup
#include "../Mission/MisUnitsConfig.h"  // CMisUnitsConfig
#include "../SH3Collisions/ColisionableObject.h"   // ColisionableObject: the hull (COLOBJECT_CLASSID)
#include "../Sim/Submarine.h"           // unit_Submarine: the player's boat (CGuiDials::m_sub)
#include "../EnvSim/SEnvMgr.h"          // EnvSim (ENVSIM_CLASSID) and its SEnvMgr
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
int      s_beginMode;                   // the mode at StateDumpLoadBegin: a save load (3) ends in mode 0 (PageModes.cpp SetMode(0))
double   s_time;                        // game seconds since the end of the load
int      s_steps;                       // CGameSim::Action calls with game time since the end of the load
int      s_frames;                      // DoFrame calls since the end of the load
int      s_cmdMax;                      // [Debug] CommandLog: the line limit (0 = off)
int      s_cmdLines;                    // lines written to CommandLog.log
FILE    *s_cmdF;                        // CommandLog.log, opened on the first line
unsigned s_frame;                       // DoFrame calls since the start (every frame, not only in a run)
unsigned s_traceUntil;                  // CmdTrace: the last frame of per-frame lines
bool     s_captured;                    // the positions one second before the end are kept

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
    {"FixCareerSummaryShips", 1}, {"FixCloudDriftDirection", 1}, {"FixCoatingDisplay", 1},
    {"FixCollisionBoxRotation", 1},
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
    {"FixInteriorSwayInit", 0}, {"FixIntroVideoWindow", 1}, {"FixInteriorTextureEffects", 0}, {"FixKernelControllers", 1},
    {"FixLargeMessages", 0}, {"FixLateBindingIndex", 1}, {"FixLateWarQuit", 1}, {"FixLongOneLineText", 1}, {"FixLookoutDeadAhead", 1},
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
    {"FixScopeTargetPointer", 1}, {"FixSeaWindDirection", 1}, {"FixSearchlightFalloff", 1},
    {"FixSensorArcWrap", 1}, {"FixSensorDivisions", 1},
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
struct SdKept { const CUnit *unit; float t[3]; };
SdKept s_kept[kMaxKept];
int    s_nKept;

void KeepUnit(const CUnit *unit)
{
    const sObject *obj = unit ? unit->m_pObject : 0;
    if (!obj || s_nKept >= kMaxKept)
        return;
    s_kept[s_nKept].unit = unit;
    memcpy(s_kept[s_nKept].t, obj->world.t, sizeof(float) * 3);
    s_nKept++;
}

const SdKept *Kept(const CUnit *unit)
{
    for (int i = 0; i < s_nKept; i++)
        if (s_kept[i].unit == unit)
            return &s_kept[i];
    return 0;
}

// every unit of the mission: the loose ones, then the members of each group, in the engine's order
template <class F> void ForEachUnit(CGameSim *sim, F &f)
{
    const CMission *mis = sim->m_mission;
    if (!mis)
        return;
    const TVector<CUnit *> &units = mis->m_units;
    for (long i = 0; i < units.m_size; i++)
        f(units.m_data[i], "unit.L", (int)i, -1);
    const TVector<CUnitGroup *> &groups = mis->m_groups;
    for (long g = 0; g < groups.m_size; g++) {
        const CUnitGroup *grp = groups.m_data[g];
        if (!grp)
            continue;
        const TVector<CUnit *> &m = grp->m_units;
        for (long k = 0; k < m.m_size; k++)
            f(m.m_data[k], "unit.G", (int)g, (int)k);
    }
}

struct KeepAll { void operator()(const CUnit *u, const char *, int, int) { KeepUnit(u); } };

struct DumpUnit {
    const CUnit *player;
    void operator()(const CUnit *u, const char *kind, int a, int b)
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
        PutS(K(p, "name"), u->m_pszName, 80);
        PutS(K(p, "class"), u->m_pszClass, 80);
        PutS(K(p, "country"), u->m_pszCountry, 80);
        PutI(K(p, "type"), u->m_eType);
        PutI(K(p, "side"), u->m_nSide);
        PutI(K(p, "commander"), u->m_nCommander);
        PutB(K(p, "player"), u == player);
        PutU(K(p, "flags"), u->m_nFlags);
        PutB(K(p, "spawned"), u->m_bSpawned);
        PutB(K(p, "in3d"), u->m_bPersistent);
        PutB(K(p, "grouped"), u->m_pGroup != 0);
        PutI(K(p, "waypoints"), u->m_waypoints.m_size);
        PutI(K(p, "waypoint"), u->m_nCurWaypoint);
        PutD(K(p, "rec.x"), u->m_dX);
        PutD(K(p, "rec.z"), u->m_dZ);
        PutF(K(p, "rec.y"), u->m_fY);
        PutF(K(p, "rec.heading"), u->m_fHeading);
        PutF(K(p, "rec.speed"), u->m_fSpeed);
        sObject *obj = u->m_pObject;
        PutB(K(p, "obj"), obj != 0);
        if (!obj)
            return;
        PutS(K(p, "obj.name"), obj->name, 80);
        PutB(K(p, "obj.visible"), obj->visible);
        const float *t = obj->world.t;
        PutF(K(p, "pos.x"), t[0]);
        PutF(K(p, "pos.y"), t[1]);
        PutF(K(p, "pos.z"), t[2]);
        const float *lt = obj->local.t;
        PutF(K(p, "local.x"), lt[0]);
        PutF(K(p, "local.y"), lt[1]);
        PutF(K(p, "local.z"), lt[2]);
        const float (*m)[3] = obj->world.m;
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
        // the damage model's controller (SH3Collisions)
        const ColisionableObject *hull = (const ColisionableObject *)obj->HFindByID(0, COLOBJECT_CLASSID, 3, 0);
        PutB(K(p, "hull.present"), hull != 0);
        if (hull) {
            PutF(K(p, "hull.max"), hull->m_fHitPoints);
            PutF(K(p, "hull.value"), hull->m_fHitPointsLeft);
            PutI(K(p, "hull.damageType"), hull->m_nDamageType);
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

void DumpEnv(CGameSim *sim)
{
    const SYSTEMTIME &st = sim->m_time;
    PutI("env.time.year", st.wYear); PutI("env.time.month", st.wMonth); PutI("env.time.day", st.wDay);
    PutI("env.time.hour", st.wHour); PutI("env.time.minute", st.wMinute); PutI("env.time.second", st.wSecond);
    PutI("env.time.ms", st.wMilliseconds);
    PutF("env.sim.seconds", sim->m_seconds);
    PutF("env.sim.hours", sim->m_hours);
    PutF("env.sim.precipitation", sim->m_precipitation);
    PutF("env.sim.fadeTime", sim->m_fadeTime);
    PutF("env.tc", GetTimeCompr((E_TimeCompr)0x12));
    // (CGameSim::m_worldOffset is not dumped: the game sets it only when the world origin moves under the player
    // and uses it right there; before the first move it is unset memory, which made two runs differ. WP8, 6.5)
    PutF("env.fog.above.start", sim->m_fogAbove.start); PutF("env.fog.above.end", sim->m_fogAbove.end);
    PutU("env.fog.above.color", sim->m_fogAbove.color);
    PutF("env.fog.under.start", sim->m_fogUnder.start); PutF("env.fog.under.end", sim->m_fogUnder.end);
    PutU("env.fog.under.color", sim->m_fogUnder.color);
    PutF("env.fog.distance", sim->m_fogDistance);
    const CSeaWaves &sea = sim->m_water.m_sea;
    PutF("env.sea.windSpeed", sea.m_windSpeed);
    for (int i = 0; i < 3; i++)
        PutF(KI("env.sea", "windDir", i), sea.m_windDir[i]);
    const CMission *mis = sim->m_mission;
    if (mis) {
        PutI("env.mission.fog", mis->m_nFog); PutI("env.mission.fogRand", mis->m_nFogRand);
        PutI("env.mission.clouds", mis->m_nClouds); PutI("env.mission.cloudsRand", mis->m_nCloudsRand);
        PutI("env.mission.precip", mis->m_nPrecipitation); PutI("env.mission.precipRand", mis->m_nPrecipitationRand);
        PutI("env.mission.windHeading", mis->m_nWindHeading);
        PutF("env.mission.windSpeed", mis->m_fWindSpeed);
        PutI("env.mission.windRand", mis->m_nWindRand);
        PutI("env.mission.weatherInterval", mis->m_nWeatherInterval);
        PutI("env.mission.seaType", mis->m_bSeaType);
    }
    const CMisUnitsConfig *muc = sim->m_units;
    if (muc) {
        PutI("mission.date", muc->m_nDate);
        PutI("mission.time", muc->m_nTime);
        PutF("mission.logicTimer", muc->m_fLogicTimer);
        PutI("mission.radioSteps", muc->m_nRadioReportSteps);
        PutI("mission.airSteps", muc->m_nAirTimer);
        PutI("mission.crewFit", muc->m_nCrewFit);
        PutI("mission.crewWounded", muc->m_nCrewWounded);
        PutI("mission.crewLost", muc->m_nCrewLost);
        PutB("mission.server", muc->m_bServer);
    }
    // EnvSim.act's manager (the weather it simulates; the exe's copies above are what it has passed on)
    const EnvSim *env = (const EnvSim *)sim->HFindByID(0, ENVSIM_CLASSID, 3, 1);
    PutB("env.envsim", env != 0);
    if (env) {
        const SEnvMgr &m = env->m_mgr;
        PutF("env.envsim.time", m.m_fTime);
        PutI("env.envsim.date.year", m.m_date.m_nYear); PutI("env.envsim.date.month", m.m_date.m_nMonth);
        PutI("env.envsim.date.day", m.m_date.m_nDay); PutI("env.envsim.date.hour", m.m_date.m_nHour);
        PutI("env.envsim.date.minute", m.m_date.m_nMinute); PutI("env.envsim.date.second", m.m_date.m_nSecond);
        PutI("env.envsim.date.zone", m.m_date.m_nZone);
        PutF("env.envsim.sunAltitude", m.m_fSunAltitude); PutF("env.envsim.sunAzimuth", m.m_fSunAzimuth);
        PutF("env.envsim.moonAltitude", m.m_fMoonAltitude); PutF("env.envsim.dayFraction", m.m_fDayFraction);
        PutF("env.envsim.sunLight", m.m_fSunLight);
        PutF("env.envsim.weatherTimer", m.m_fWeatherTimer);
        PutI("env.envsim.fog", m.m_nFogType); PutI("env.envsim.clouds", m.m_nCloudsType);
        PutI("env.envsim.precipitation", m.m_nPrecipitation);
        PutF("env.envsim.windHeading", m.m_fStartWindHeading); PutF("env.envsim.windSpeed", m.m_fStartWindSpeed);
        PutF("env.envsim.windHeadingTarget", m.m_fEndWindHeading);
        PutF("env.envsim.windSpeedTarget", m.m_fEndWindSpeed);
        PutF("env.envsim.minWind", m.m_fMinWindSpeed); PutF("env.envsim.maxWind", m.m_fMaxWindSpeed);
        PutF("env.envsim.season", m.m_fSeason);
        PutD("env.envsim.lon", m.m_dLon); PutD("env.envsim.lat", m.m_dLat);
        PutF("env.envsim.genTimer", m.m_fGenTimer); PutB("env.envsim.genActive", m.m_bGenActive);
        PutB("env.envsim.master", m.m_bMaster);
    }
    // the engine's random generator (Random32; put back to where it was)
    unsigned r = Random32();
    RandomSeed((r - 0x2aa01d31u) * InverseOdd(0x7ff8a3edu));
    PutU("env.random.next", r);
}

void DumpBoat(CGameSim *sim)
{
    const sObject *player = sim->m_player;
    PutB("boat.object", player != 0);
    if (player) {
        const float *t = player->world.t;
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
    const unit_Submarine *sub = (const unit_Submarine *)d->m_sub;   // the player's boat (as CGuiDials::Action)
    PutB("boat.sub", sub != 0);
    if (!sub)
        return;
    PutF("boat.sub.pitch", sub->m_Frame.r.m[1][2]);
    PutF("boat.sub.speed", sub->m_vBodyVel.v[2]);
    PutD("boat.sub.fuelCapacity", sub->m_Fuel.m_dCapacity);
    PutD("boat.sub.fuel", sub->m_Fuel.m_dLeft);
    PutI("boat.sub.engineMode[0]", sub->m_Motors.m_nMode[0]);
    PutI("boat.sub.engineMode[1]", sub->m_Motors.m_nMode[1]);
    PutD("boat.sub.batteryCapacity", sub->m_Battery.m_dCapacity);
    PutD("boat.sub.battery", sub->m_Battery.m_dLeft);
    const float *b1 = sub->m_Battery.m_pDamage, *b2 = sub->m_Battery.m_pDamage2;
    if (b1)
        PutF("boat.sub.battery1Damage", *b1);
    if (b2)
        PutF("boat.sub.battery2Damage", *b2);
    PutF("boat.sub.airPressure", sub->m_Air.m_fPressure);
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

void WorldDumpBody(CGameSim *sim)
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
    const CMisUnitsConfig *muc = sim->m_units;
    DumpUnit du;
    du.player = muc ? muc->m_pPlayerUnit : 0;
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
        WorldDumpBody((CGameSim *)sim);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool SafeKeep(void *sim)
{
    __try {
        KeepAll k;
        ForEachUnit((CGameSim *)sim, k);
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
    s_beginMode = mode;
    Reseed();
}

void StateDumpLoadEnd(int mode)
{
    if (!s_on || (mode != 0 && mode != 3))
        return;
    Reseed();
    s_state = kRunning;
    s_run++;
    s_mode = s_beginMode == 3 ? 3 : mode;     // the load ran in mode 3 even though it ends in mode 0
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
