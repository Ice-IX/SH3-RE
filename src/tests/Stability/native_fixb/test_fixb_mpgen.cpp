// test_fixb_mpgen.cpp -- FixMpGeneratorScriptedLayer (MIS-17): CMissionGenerator::Generate (sh3.exe 0x4be820,
// Mission\MissionGenerator.cpp) loading made-up campaign layers through SimData's real CMission::Deserialize.
//
// 1.4b (Enabled=0, and the switch off): the third layer is s_aszCampaignLayers[2] = "/Campaign_SRC.mis" (the table
// at 0x52a560 in sh3.exe's .rdata, after /Campaign_RND.mis 0x52a360 and /Campaign_LND.mis 0x52a460, read by the loop
// 0x4be8b0..0x4be8e6), a file the game does not have: Deserialize of a missing
// file loads nothing from it.  The switch on: the third layer is Campaign_SCR.mis, the scripted layer careers load
// (docs/stability/GAMEPLAY_FIXES.md FixMpGeneratorScriptedLayer).  Each made-up layer sets [Mission] Title; the mission
// after the three loads carries the title of the last file that exists.  Generate is left (longjmp) at its first
// random number, the weather roll right after the layer loop.
#include "fixb_native.h"
#include <setjmp.h>
#include "MissionGenerator.h"

struct sVirtual;
void GetFileCallback(sVirtual **cb, unsigned int *param)     // FileManager.cpp's progress callback (none)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}

static jmp_buf g_stop;
static unsigned StopAtRandom(void) { longjmp(g_stop, 1); }

// the engine allocator (EngAlloc): malloc; the CMission Generate allocates is the first block it asks for
static CMission *g_mission;
static void *MpgenAlloc(unsigned size, const char *f, int l)
{
    (void)l;
    void *p = calloc(1, size);
    if (!g_mission && f && strstr(f, "MissionGenerator") && size == sizeof(CMission))
        g_mission = (CMission *)p;
    return p;
}
extern "C" void *fixb_pMpgenAlloc = (void *)MpgenAlloc;

static void Layer(const char *name, const char *title, bool make)
{
    char path[MAX_PATH], text[256];
    sprintf(path, "Data/Campaigns/Campaign/%s", name);
    if (!make) {
        DeleteFileA(path);
        return;
    }
    // ([EditorParams]: the last section of every mission file; without it [Stability] CheckBrokenFiles reads the
    //  layer as cut short, BROKEN-FILES)
    sprintf(text, "[Mission]\r\nTitle=%s\r\nYear=1941\r\nMonth=5\r\n\r\n[EditorParams]\r\nZoomIndex=0\r\n", title);
    WriteText(path, text);
}

static void Child(int enabled, int sw)
{
    bool fixed = enabled && sw;
    CreateDirectoryA("Data", 0);
    CreateDirectoryA("Data/Campaigns", 0);
    CreateDirectoryA("Data/Campaigns/Campaign", 0);
    Layer("Campaign_RND.mis", "RandomLayer", true);
    Layer("Campaign_LND.mis", "LandLayer", true);
    Layer("Campaign_SCR.mis", "ScriptedLayer", true);
    Layer("Campaign_SRC.mis", "", false);
    CMissionGenerator *g = (CMissionGenerator *)calloc(1, sizeof(CMissionGenerator));
    g->m_nEnabled = 1;
    g->m_nMissionType = 0;
    g->m_nMonth = 5;
    g->m_nYear = 1941;
    g->m_pTerrain = (CTerrainTiles *)calloc(1, 0x100);
    fixb_random = StopAtRandom;
    new CSimData();     // (an empty unit database: CSimData::ms_pstSimData, which CMission's constructor uses; the layers have no units)
    if (!setjmp(g_stop))
        g->Generate("out.mis");
    CHECK(g_mission != 0, "Generate created its mission and loaded the layers");
    if (!g_mission)
        return;
    printf("       the mission's title after the three layers: \"%s\"\n", g_mission->m_szTitle);
    if (fixed)
        CHECK(!strcmp(g_mission->m_szTitle, "ScriptedLayer"), "the switch on: the third layer is Campaign_SCR.mis");
    else
        CHECK(strcmp(g_mission->m_szTitle, "ScriptedLayer") != 0,
              "1.4b: the third layer is the missing Campaign_SRC.mis: Campaign_SCR.mis is not loaded");
}
