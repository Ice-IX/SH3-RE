// CommunityPatches.h -- runtime options of the community patches built into sh3.exe (branch
// SH3-Community-Patches): H.sie V16B1 (with LGN1, Stiebler, Makman94, Rubini and the others he credits),
// Stiebler 4C (icons by SquareSteelBar), Tycho Sh3 Patch v3 and the GWX team's own edits.
//
// Compiled only into the community-patch build (build_cp.py defines CP_ENABLED); the byte-identical
// build of sh3.exe never sees this file's code.  Schema and semantics: docs/community-patches/
// communitypatches.ini.md; features: INVENTORY.md; work packages: PLAN.md.
//
// Rules for feature code (phase B):
//  * read options only through g_cp (filled once by CommunityPatches::Startup in WinMain, before the .act
//    plugins load); with communitypatches.ini missing or [General] Enabled=0 every switch is false and every
//    constant has its vanilla 1.4b value, so `if (g_cp.hsie.realisticRepair)` is the whole test;
//  * live state our plugins exchange with the exe goes through CP_SHARED (CPShared.h), never through
//    literal addresses.
#ifndef COMMUNITYPATCHES_H
#define COMMUNITYPATCHES_H

#define CP_OPTIONS_VERSION 3      // bumped whenever CommunityPatchOptions changes layout

struct CommunityPatchOptions
{
    struct General {
        bool enabled;               // master switch: false = vanilla (file missing, or Enabled=0)
        bool fileFound;             // communitypatches.ini exists (informational)
        bool reloadOnMissionLoad;   // re-read the gameplay sections at each LoadScene (not implemented yet)
        char skipActs[256];         // comma-separated .act names CActLoader does not load (StartupOnly)
        char logFile[260];          // optional log of parse warnings (relative to the game folder)
    } general;

    struct Hsie {                   // [HSie] H.sie V16B1
        bool  realisticRepair;      float repairFactor;
        bool  woRangeInaccuracy, wpRangeInaccuracy;
        bool  snorkellingFix;       float snorkelSlowWind, snorkelStopWind;  int snorkelDelaySeconds;
        bool  periscopesFix;        float periscopeBlurKnots, periscopeLowerKnots;
        bool  hydrophoneFix;
        bool  fogWarning;           float fogWarningMaxTC;
        bool  crashDiveBluesFix;
        bool  externalTorpedoReload; float extReloadSpeedCap;
        bool  internalTorpedoReload; float internalReloadMinDepth;
        bool  move1WOToBridge;
        bool  oxygenSupply;         float o2RenewableFactor, o2BottledFactor;
        bool  uTankerResupply;      int uTankerMinDays; float uTankerFuelFraction; int uTankerMaxTorpedoes;
        bool  bduMessages;          int bduHullMessageId;
        bool  warNewsNoTCDrop;
        bool  radarFix;
        bool  wolfpackMod, wolfpackLessReports;
        bool  torpedoFailure;
        float dudImpact[3];         // pre-1940, pre-1942, later
        float dudMagnetic[3];
        bool  dudShowMessage;
        bool  dieselDamageFix;      float dieselPdso, dieselPThreshold, dieselFactor[3], dieselExponent[3];
        bool  nightVisionFix;       float nightVisionFactor;
        bool  nightVisionInExe;     // 1 = the exe applies the night factor (Steam EnvSim); 0 = our EnvSim does
        bool  badWeatherFix;        float badWeatherMaxFogPeriods, badWeatherMaxStormPeriods;
        bool  randomFirstWeatherPeriod;
        float collisionDamageFactor;           // 1.0 = vanilla
        bool  batteryFullDrain;     float batteryMinDrainW;
        bool  pistolSwitchAllTubes;
        char  versionLabel[64];                // replaces the main menu's version text ("" = keep it)
        char  versionLabelSuffix[64];          // appended to the version text after a space ("" = nothing)
        // fixes of bugs in the patch (true = fixed; false = the patch's original behaviour)
        bool  fixWOKmRounding, fixReloadLockoutIndex, fixWolfpackDuplicateMarkers, fixBdUHullMessage;
        bool  fixUTankerDockText;
        bool  fixWolfpackForcedLaunch, fixWolfpackFirstReportAbort;
        bool  fixReloadDepthOwnBoat;    // SH3Sim.act only (CPPluginOptions::fixReloadDepthOwnBoat)
    } hsie;

    struct Stiebler {               // [Stiebler] Stiebler 4C
        bool  camShip;              int camShipFreeStrikes; float camShipRangeMarkerKm;
        bool  surrenderOption;      int surrenderScuttleMinutes;
        bool  smokeOnHorizon;       int smokeOnHorizonIntervalHours;
        bool  silentRunningSink;
        bool  shallowWaterAsdic;    float asdicDepthBands[3], asdicMinSurface[4];
        bool  reduceShipSighted;    int reduceShipSightedHours;
        bool  changePatrolGrid;     float changePatrolGridMaxDepth, changePatrolGridMinFuel, changePatrolGridDenyChance;
        int   changePatrolGridReplyHours;
        bool  minimumTC;            float minimumTCValue;
        bool  bduMessageImprovement;
        bool  nullGridFix;
        bool  weatherMeter;
        bool  airTorpedoFido;
        bool  radarOnTurms;
        bool  shipSpeedWind;
        bool  foggyStormsWeather;
        // EnvSim.act only (CPPluginOptions, CPEnvSim.cpp): the parameters of FoggyStormsWeather.  The defaults
        // are Stiebler's / GWX's weather; docs/community-patches/N3.md "Weather variants" has OneAlex's set
        int   foggyStormsVariant;           // 0 = Stiebler's rules, 1 = OneAlex's
        int   foggyStormsChangeHours;       // 0 = the mission's weather period; N = more than N game hours apart
        float foggyStormsMinWind;           // forced every frame (0 = not forced)
        float foggyStormsPolarMinWind;      // the random weather's minimum beyond 60 degrees latitude
        int   foggyStormsRainFogHours;      // variant 0: a storm may go on while rain fog began within this
        float foggyStormsResetWind;         // variant 0: the wind target when a storm is ended
        int   foggyStormsRainFogChanges;    // variant 1: rain fog is cleared from this many changes on
        int   foggyStormsCalmWindMax;       // variant 1: the wind target after clearing, 0..this
        int   foggyStormsRerollWindMax;     // variant 1: a wind above the maximum is re-rolled to 0..this
        bool  fixPatrolGridReplyTiming, fixPatrolGridOncePerPatrol, fixPatrolGridDialogTitle, fixMinimumTCGate,
              fixRadarOnTurmsPointer, fixSurrenderCrewTest, fixHotKeysInTextEntry, fixLanguageIndependentText;
        bool  fixPatrolGridTableTypo, fixNullGridPatrolData, fixSurrenderTimer, fixFidoMidnightWindow;
        bool  fixSpeechRepeat;      // SH3Sound.act only (CPPluginOptions::fixSpeechRepeat)
        bool  fixSpeechVoicePrefix; // SH3Sound.act only (CPPluginOptions::fixSpeechVoicePrefix, KRN-61)
        bool  fixFoggyStormsMonthWrap;  // EnvSim.act only (CPPluginOptions::fixFoggyStormsMonthWrap, COL-29)
        bool  fixFoggyStormsRainTime;   // EnvSim.act only (CPPluginOptions::fixFoggyStormsRainTime, COL-29 part 2)
        bool  fixFoggyStormsCycleRewind; // EnvSim.act only (CPPluginOptions::fixFoggyStormsCycleRewind)
    } stiebler;

    struct Tycho {                  // [Tycho] Tycho Sh3 Patch v3 (colours are 0xRRGGBBAA, stored unchanged)
        unsigned mapBorderColor, mapScaleLineColors[4], mapScaleTextColors[4], equatorColor, greenwichColor;
        unsigned gridLineColors[4], gridLabelColors[3], toolDrawColors[6], toolDrawnColors[4];
        unsigned toolHighlightColor, courseHighlightColor;
        int      mapPaperOpacity[2];
        unsigned longLabelColor;    float longLabelPos;
        unsigned latLabelColor;     int latLabelSetup; float latLabelPos;
        int      toolDecimals[5];
        bool     rulerRhombs;
        float    toolMarkSizes[6];
        int      mapRenderLimit;
        bool     navMapNeedlessElement;
        float    scopeReticleWidths[7];
        float    seaFoamMinWind;
        int      upgradeNoneStringId;
        float    mouseSlowdown;
    } tycho;

    struct Gwx {                    // [GWX] GWX edits beyond the three patches
        char  screenshotFolder[128];
        int   loadingPathDefault[6];
        int   stopwatchActivationId;
        char  userFolderName[16];
        bool  iniParserFix;         // [GWX] IniParserFix (FileManager, SH3Collisions, SimData, the exe: CPInterface.h)
    } gwx;
};

extern CommunityPatchOptions g_cp;

struct CPPluginOptions;             // CPInterface.h

namespace CommunityPatches
{
    enum LoadResult { kFileMissing = 0, kDisabled = 1, kLoaded = 2 };
    enum Type { kBool, kInt, kFloat, kColor, kString, kFloats, kInts, kColors };

    // One option: [section] key, its type / element count, its place in CommunityPatchOptions, the
    // value text used when the file exists but the key is missing (GWX) and when the feature is off
    // (vanilla), and the clamp range (lo > hi: none).
    struct OptionDesc {
        const char* section; const char* key; unsigned char type, count; unsigned short size; unsigned offset;
        const char* gwx; const char* vanilla; float lo, hi;
    };
    const OptionDesc* Options(int* count);

    void SetVanilla(CommunityPatchOptions& o);      // every feature off, vanilla constants
    void SetGwxDefaults(CommunityPatchOptions& o);  // what an empty communitypatches.ini gives
    int  Load(const char* iniPath, CommunityPatchOptions& o);   // LoadResult; never fails, never blocks
    void Startup(const char* exeDir);               // WinMain: g_cp from <exeDir>communitypatches.ini
    bool IsActSkipped(const char* fileName);        // [General] SkipActs (case-insensitive)
    // [GWX] UserFolderName: a name FileManager may use as one folder inside My Documents (after trimming:
    // 1..15 characters, none of \ / : * ? " < > | or a control character, not "." / "..", no ".."); Load
    // replaces a rejected value by the vanilla "SH3" (with a warning)
    bool ValidUserFolderName(const char* raw);
    void* LoadAct(const char* fileName);            // CActLoader: LoadLibraryA unless skipped (NULL then)
    // [GWX] IniParserFix on: s without leading / trailing spaces and tabs (in place); off or NULL: s unchanged.
    // For a name read from a game ini file that the exe looks up (SH3Commands::GetCommandID).
    char* TrimIniName(char* s);

    // Value parsers (pure; true = the whole text is a valid value).  Leading / trailing blanks and a
    // trailing `; comment` are ignored by Load before these are called.
    bool ParseBool(const char* s, bool* out);       // 0/1, true/false, on/off, yes/no
    bool ParseInt(const char* s, int* out);         // decimal or 0x hex, optional sign
    bool ParseFloat(const char* s, float* out);     // [+-]digits[.digits][e[+-]digits]
    bool ParseColor(const char* s, unsigned* out);  // 0xRRGGBBAA (or decimal)
    int  ParseList(int type, const char* s, void* out, int count);  // elements parsed (== count on success)

    int  WarningCount();                            // malformed / clamped values seen by the last Load
    const char* Warning(int i);

    // The plugin interface (CPInterface.h, CPInterface.cpp): the options our plugins see, from the parsed
    // options (pure; not enabled = every switch off, CollisionDamageFactor 1.0), and Startup's step that
    // fills them from g_cp and makes the exported CP_GetInterface return the interface.
    void PluginOptionsOf(const CommunityPatchOptions& o, CPPluginOptions* p);
    void InterfaceStartup();
}

// The CActLoader / WinMain hooks (SH3/input.h maps CP_STARTUP / CP_LOAD_ACT to these).
#define CP_STARTUP_IMPL(dir)    CommunityPatches::Startup(dir)
#define CP_LOAD_ACT_IMPL(name)  ((HMODULE)CommunityPatches::LoadAct(name))

#endif
