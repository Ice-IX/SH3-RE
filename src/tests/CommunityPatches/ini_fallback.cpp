// ini_fallback.cpp -- the harness of run_ini_fallback.py (TEST_PLAN.md T7: every communitypatches.ini option falls
// back to its documented default when it is missing, empty or invalid).
//
// It runs every reader of communitypatches.ini on the file next to this exe and prints one line per key and
// reader, "Section.Key@reader=value", in a canonical form the runner compares with the documentation (the comment
// of each key in dist/communitypatches.ini):
//   cp          CommunityPatches::Load (CommunityPatches.cpp, linked as it is): [General] [HSie] [Stiebler] [Tycho] [Misc]
//   stab        Stability.cpp's ReadSwitch (included as test_stab_exe_switch.cpp does, STAB_EXE): [Stability]
//   display     Modernization.cpp's ReadDisplaySection + ModCalc.cpp's ParseDisplayConfig: [Display]
//   statedump   StateDump.cpp's ReadSettings: StateDump, StateDumpSeconds, StateDumpPause, CommandLog
//   messagenet  MessageNet/MsgLog.h's MsgLogOpen: MessageLog
//   simdata     SimData/SimIdLog.h's SimIdLogOpen: MessageLog
//   kernel      Kernel/RandLog.cpp's Open: RandomLog
//   loadtimes   Kernel/LoadTimes.cpp's LtReadSettings: LoadTimeLog, LateBindingCheck
// The functions of the engine-bound files (Modernization.cpp, StateDump.cpp, MsgLog.h, SimIdLog.h, RandLog.cpp) are
// copied verbatim by the runner from the sources into the generated file at @EXTRACTED@ (the runner fails when one
// is not found), so the harness runs the game's code, not a copy kept here.
// FtolLog (vs/shared/ftol_compat.cpp, VS2022 images only) is tested black-box by the runner: argument "ftol" makes
// one out-of-range conversion and the runner looks for FtolLog.log.
//
// Arguments: <stab.txt> (lines "Name default": the [Stability] keys and their STAB_SWITCH defaults) | ftol
#define STAB_EXE
#include "@STABILITY_CPP@"
#include "@MODCALC_H@"
#include "@CP_H@"
#include <string.h>
#include <stdlib.h>
#include <math.h>

// Stability.cpp's StabFileSize imports FileManager's GetFileSize (not called here; as test_stab_exe_switch.cpp)
extern "C" void *g_fakeImp = 0;
#pragma comment(linker, "/alternatename:__imp_?GetFileSize@@YAJPAD@Z=_g_fakeImp")
// CommunityPatches::Startup (not called here) calls CPInterface.cpp's InterfaceStartup
namespace CommunityPatches { void InterfaceStartup() {} }

// ---- the state the copied functions use (declared as in their files) ----
namespace dsp {
using namespace mod;
static const char kIniName[] = "communitypatches.ini";
static struct { DisplayConfig cfg; } g;
@EXTRACTED_DISPLAY@
}

namespace sd {
bool     s_on;
int      s_seconds = 60;
bool     s_pause = true;
char     s_ini[MAX_PATH + 40];
int      s_cmdMax;
@EXTRACTED_STATEDUMP@
}

namespace MsgNet {
static int s_msgLog = -1;
static FILE *s_msgLogFile;
@EXTRACTED_MSGLOG@
}

namespace sim {
static int s_simIdLogOn = -1;
static FILE *s_simIdLogFile = 0;
@EXTRACTED_SIMIDLOG@
}

namespace krn {
int KrnRandLogOn = 0;
static FILE *s_f = 0;
static unsigned int s_max = 0;
static char s_buf[1 << 16];
@EXTRACTED_RANDLOG@
}

namespace lt {
static int s_logOn, s_check;
@EXTRACTED_LOADTIMES@
}

static char g_dir[MAX_PATH + 2];

static void ExeDir()
{
    DWORD n = GetModuleFileNameA(NULL, g_dir, MAX_PATH);
    g_dir[n] = 0;
    char* s = strrchr(g_dir, '\\');
    if (s)
        s[1] = 0;
}

static void Remove(const char* name)
{
    char p[MAX_PATH + 40];
    sprintf(p, "%s%s", g_dir, name);
    DeleteFileA(p);
}

static void PrintCp()
{
    using namespace CommunityPatches;
    char ini[MAX_PATH + 40];
    sprintf(ini, "%scommunitypatches.ini", g_dir);
    static CommunityPatchOptions o;
    int r = Load(ini, o);
    printf("@cp.result=%d\n", r);
    int n;
    const OptionDesc* d = Options(&n);
    for (int i = 0; i < n; i++) {
        const char* f = (const char*)&o + d[i].offset;
        printf("%s.%s@cp=", d[i].section, d[i].key);
        for (int k = 0; k < d[i].count; k++) {
            if (k)
                printf(",");
            switch (d[i].type) {
            case kBool: printf("%d", *(const bool*)f ? 1 : 0); break;
            case kInt: case kInts: printf("%d", ((const int*)f)[k]); break;
            case kFloat: case kFloats: printf("%.9g", ((const float*)f)[k]); break;
            case kColor: case kColors: printf("0x%08x", ((const unsigned*)f)[k]); break;
            case kString: printf("%s", f); break;
            }
        }
        printf("\n");
        // the option table itself (type, range, built-in GWX default), for the runner's comparison with the doc
        printf("@cpdesc.%s.%s=%d|%d|%.9g|%.9g|%s\n", d[i].section, d[i].key, d[i].type, d[i].count, d[i].lo, d[i].hi,
               d[i].gwx);
    }
    for (int w = 0; w < WarningCount(); w++)
        printf("@cp.warning=%s\n", Warning(w));
}

static void PrintStab(const char* list)
{
    printf("Stability.Enabled@stab=%d\n", ReadSwitch("Enabled", 1));
    FILE* f = fopen(list, "r");
    if (!f) {
        printf("@error=no switch list %s\n", list);
        return;
    }
    char name[128];
    int def;
    while (fscanf(f, "%127s %d", name, &def) == 2)
        printf("Stability.%s@stab=%d\n", name, StabSwitchRead(name, def));
    fclose(f);
}

static void PrintDisplay()
{
    using namespace mod;
    bool present = dsp::ReadDisplaySection();
    const DisplayConfig& c = dsp::g.cfg;
    static const char* const win[] = { "Auto", "Fullscreen", "Borderless", "Windowed" };
    static const char* const scale[] = { "Stretch", "Fit", "Native" };
    static const char* const fov[] = { "Vanilla", "HorPlus" };
    static const char* const filt[] = { "Linear", "Point" };
    printf("@display.present=%d\n@display.warnings=0x%x\n", present ? 1 : 0, c.warnings);
    printf("Display.Width@display=%d\n", c.width);
    printf("Display.Height@display=%d\n", c.height);
    printf("Display.WindowMode@display=%s\n", win[c.windowMode & 3]);
    printf("Display.RefreshRate@display=%d\n", c.refreshRate);
    printf("Display.UIScaleMode@display=%s\n", c.scaleMode >= 0 && c.scaleMode < 3 ? scale[c.scaleMode] : "?");
    printf("Display.UILayoutSize@display=%d,%d\n", c.layoutW, c.layoutH);
    printf("Display.LoadingLayoutSize@display=%d,%d\n", c.loadingW, c.loadingH);
    if (c.eventW == 0 && c.eventH == 0)
        printf("Display.EventCameraLayoutSize@display=Auto\n");
    else
        printf("Display.EventCameraLayoutSize@display=%d,%d\n", c.eventW, c.eventH);
    printf("Display.UIFilter@display=%s\n", filt[c.uiFilter & 1]);
    printf("Display.FOVMode@display=%s\n", fov[c.fovMode & 1]);
    printf("Display.AntiAliasing@display=%d\n", c.antiAliasing);
    printf("Display.SunHaloBrightness@display=%d\n", c.sunHalo);
}

static void PrintDebug()
{
    sprintf(sd::s_ini, "%scommunitypatches.ini", g_dir);
    sd::s_on = false; sd::s_seconds = 60; sd::s_pause = true; sd::s_cmdMax = 0;
    sd::ReadSettings();
    printf("Debug.StateDump@statedump=%d\n", sd::s_on ? 1 : 0);
    printf("Debug.StateDumpSeconds@statedump=%d\n", sd::s_seconds);
    printf("Debug.StateDumpPause@statedump=%d\n", sd::s_pause ? 1 : 0);
    printf("Debug.CommandLog@statedump=%d\n", sd::s_cmdMax);

    MsgNet::s_msgLog = -1;
    MsgNet::MsgLogOpen();
    printf("Debug.MessageLog@messagenet=%d\n", MsgNet::s_msgLog);
    if (MsgNet::s_msgLogFile)
        fclose(MsgNet::s_msgLogFile);
    MsgNet::s_msgLogFile = 0;
    Remove("MessageNet.log");

    sim::s_simIdLogOn = -1;
    sim::SimIdLogOpen();
    printf("Debug.MessageLog@simdata=%d\n", sim::s_simIdLogOn);
    if (sim::s_simIdLogFile)
        fclose(sim::s_simIdLogFile);
    sim::s_simIdLogFile = 0;
    Remove("SimDataIDs.log");

    krn::KrnRandLogOn = 0;
    krn::s_max = 0;
    krn::RandLogOpen();
    printf("Debug.RandomLog@kernel=%u\n", krn::KrnRandLogOn ? krn::s_max : 0u);
    if (krn::s_f)
        fclose(krn::s_f);
    krn::s_f = 0;
    Remove("RandomLog.log");

    lt::s_logOn = lt::s_check = -1;
    lt::LtReadSettings();
    printf("Debug.LoadTimeLog@loadtimes=%d\n", lt::s_logOn);
    printf("Debug.LateBindingCheck@loadtimes=%d\n", lt::s_check);
}

int main(int argc, char** argv)
{
    ExeDir();
    if (argc > 1 && strcmp(argv[1], "ftol") == 0) {
        // one conversion of a value outside the int range through the x87 helper (ftol_compat's _ftol2 path):
        // FtolLog=on makes the image open FtolLog.log next to the exe
        volatile double v = 1e20;
        volatile int i = (int)floor(v);
        printf("ftol %d\n", i);
        return 0;
    }
    PrintCp();
    PrintStab(argc > 1 ? argv[1] : "");
    PrintDisplay();
    PrintDebug();
    return 0;
}
