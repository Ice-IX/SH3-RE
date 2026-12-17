// test_fmt_crew.cpp -- T5 (docs/modernization/TEST_PLAN.md): the crew record's round trip through sh3.exe's crew file
// (crew_config_<save>.cfg of an in-mission save, Crew_Career_<n>.cfg of a career; docs/stability/GROUNDWORK.md 2.2),
// with the real gameinfo.cpp (CGameInfo::SaveCrewFile 0x4e0cc0, LoadCrewFile 0x4e0770; SaveAcademyResults 0x4e0380,
// LoadAcademyResults 0x4e02c0) and FileManager's real CIniFile (IniFile.cpp, CfgCrypt.cpp), built by run_tests.py.
//
// Invariant: save -> clear -> load gives back every saved field of all 121 records (g_crew, SCrewRec: game/CrewRec.h),
// H.sie's state in record 1 included (GROUNDWORK 2.5: Type, Grad = BdU tonnage, HealthStatus, Rank, Renown, Patrols);
// a second save of the loaded records writes the same bytes.  Floats go through "%f" (6 decimals, GROUNDWORK 2.4 item
// 11): values on a 1/64 grid round-trip exactly, arbitrary ones within 5e-7.  The data are synthetic (no reference
// saves: TEST_PLAN T1), within the ranges the loader accepts.
// Teeth: a crew file with one key missing must fail the comparison; hostile values (NrQual 99, Grad 50) must be
// bounded (GW-LoadCrewFile, C9b: always); what the loader accepts silently is a FINDING (original behaviour).
// A crew file cut in half (TEST_DECISIONS item 12, [Stability] CheckBrokenFiles): 1.4b (the plain build; the stab
// build with the switch or Enabled off) loads it without a word, the missing records become empty posts; with the fix
// (fmt_crew_stab) LoadCrewFile takes nothing of it (the records keep what they held), StabCrewFileOk (the check the
// load pages make first, to show the load error) says no, and SH3Stability.log names the file.  Every crew file the
// game's writer wrote (the round trips) loads with the fix without a log line; a missing file is left to the game.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <direct.h>
#include "gameinfo_decls.h"
#include "fmt_stab.h"
bool StabCrewFileOk(const char *file, const char *action);    // game/gameinfo.cpp (BROKEN-FILES)

static int g_fail, g_findings;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static void Finding(const char *s) { g_findings++; printf("  FINDING: %s\n", s); }

// FileManager's GetUserPath (an import of sh3.exe): the test's run folder
static char *TestGetUserPath() { return (char *)"."; }
extern "C" void *fmt_pGetUserPath = (void *)&TestGetUserPath;
// FileManager.cpp's progress callback, which CIniFile::CreateIniData asks for (none)
struct sVirtual;
void GetFileCallback(sVirtual **cb, unsigned int *param)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}

static unsigned g_seed = 7;
static unsigned Rand() { g_seed = g_seed * 1103515245 + 12345; return g_seed >> 8; }
static float Grid() { return (float)((int)(Rand() % 20000) - 5000) / 64.0f; }   // exact in "%f"

static SCrewRec g_ref[121];

static void Fill(CGameInfo *gi)
{
    for (int i = 0; i < 121; i++) {
        SCrewRec &r = g_crew[i];
        memset(&r, 0, sizeof r);
        sprintf(r.name, i % 7 == 0 ? "" : "Matrose %d Mueller-%c", i, 'A' + i % 26);
        r.m_index = (int)(Rand() % 500);
        r.id = i % 5 == 0 ? -1 : (int)(Rand() % 40);
        r.m_type = (int)(Rand() % 3);
        r.m_grade = (int)(Rand() % 9);
        r.m_renown = Grid();
        r.m_patrols = (int)(Rand() % 60);
        r.m_morale = Grid();
        r.m_fatigue = Grid();
        r.m_healthStatus = (int)(Rand() % 3);
        r.m_wasWounded = (Rand() & 1) != 0;
        r.m_hitPoints = Grid();
        r.m_exp = Grid();
        r.m_rank = (int)(Rand() % 9);
        r.m_nQual = (int)(Rand() % 4);
        for (int k = 0; k < 3; k++)
            r.m_qual[k] = r.m_type && k < r.m_nQual ? (int)(Rand() % 9) : 0;
        r.m_special = r.m_type == 2 ? (int)(Rand() % 6) : 0;
        for (int k = 0; k < 9; k++)
            r.m_medalIdx[k] = (int)(Rand() % 12) - 1;
        int set = r.m_grade >= 6 ? 0 : 1;
        r.m_head = (int)(Rand() % gi->m_headSets[set].m_nNations);
        r.m_body = (int)(Rand() % 2);
        r.m_headTga = r.m_body ? (int)(Rand() % gi->m_headSets[set].m_nHeadTga[r.m_head]) : 0;
        r.m_bodyTga = (int)(Rand() % gi->m_headSets[set].m_nTga[r.m_body]);
        r.m_hasHelmet = (Rand() & 1) != 0;
        r.m_helmet = (int)(Rand() % 4);
        r.m_helmetTga = (int)(Rand() % 4);
        r.m_voice = (int)(Rand() % 5);
        r.m_prom = (Rand() & 1) != 0;
        for (int k = 0; k < 9; k++) {
            r.m_medal[k] = (Rand() & 1) != 0;
            r.m_qualFlag[k] = (Rand() & 1) != 0;
        }
    }
    // record 1 as H.sie V16B1 uses it in GWX careers (GROUNDWORK 2.5): no post, the BdU state in its fields
    SCrewRec &h = g_crew[1];
    h.name[0] = 0;
    h.id = -1;
    h.m_type = 4711;               // pending BdU reply id
    h.m_grade = 123456;            // BdU net tonnage (Grad is not bounded for record 1 without a post)
    h.m_healthStatus = 0x00030002; // wolfpack episode word
    h.m_rank = 19421;              // wolfpack day
    h.m_renown = 37.25f;           // oxygen deficit
    h.m_patrols = 19390;           // last tanker day
    h.m_nQual = 0;
    memcpy(g_ref, g_crew, sizeof g_ref);
}

// the fields LoadCrewFile restores, compared with the saved ones; returns the number of differences
static int Compare(bool exactFloats, bool report)
{
    int bad = 0;
#define FLD(X) do { if (!(g_crew[i].X == g_ref[i].X)) { bad++; if (report && bad < 10) printf("  record %d: %s differs\n", i, #X); } } while (0)
#define FLT(X) do { float d = g_crew[i].X - g_ref[i].X; if (d < 0) d = -d; \
        if (exactFloats ? d != 0 : d > 5e-7f * (1 + (g_ref[i].X < 0 ? -g_ref[i].X : g_ref[i].X))) { bad++; \
            if (report && bad < 10) printf("  record %d: %s %.9g vs %.9g\n", i, #X, g_crew[i].X, g_ref[i].X); } } while (0)
    for (int i = 0; i < 121; i++) {
        if (strcmp(g_crew[i].name, g_ref[i].name)) {
            bad++;
            if (report && bad < 10) printf("  record %d: name \"%s\" vs \"%s\"\n", i, g_crew[i].name, g_ref[i].name);
        }
        FLD(m_index); FLD(id); FLD(m_type); FLD(m_grade); FLT(m_renown); FLD(m_patrols); FLT(m_morale);
        FLT(m_fatigue); FLD(m_healthStatus); FLD(m_wasWounded); FLT(m_hitPoints); FLT(m_exp); FLD(m_rank);
        FLD(m_nQual);
        for (int k = 0; k < g_ref[i].m_nQual && g_ref[i].m_type; k++) FLD(m_qual[k]);
        if (g_ref[i].m_type == 2) FLD(m_special);
        for (int k = 0; k < 9; k++) { FLD(m_medalIdx[k]); FLD(m_medal[k]); FLD(m_qualFlag[k]); }
        FLD(m_head); FLD(m_headTga); FLD(m_body); FLD(m_bodyTga); FLD(m_hasHelmet); FLD(m_helmet);
        FLD(m_helmetTga); FLD(m_voice); FLD(m_prom);
    }
#undef FLD
#undef FLT
    return bad;
}

static bool SameFile(const char *a, const char *b)
{
    FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
    bool same = fa && fb;
    while (same) {
        int x = fgetc(fa), y = fgetc(fb);
        if (x != y) same = false;
        if (x == EOF || y == EOF) break;
    }
    if (fa) fclose(fa);
    if (fb) fclose(fb);
    return same;
}

static void Scramble()
{
    memset(g_crew, 0x5a, 121 * sizeof(SCrewRec));
    for (int i = 0; i < 121; i++)
        g_crew[i].name[0] = 0;
}

static void TestCrewFile(CGameInfo *gi)
{
    Fill(gi);
    remove("crew_config_rt.cfg");
    gi->SaveCrewFile(0, "crew_config_rt.cfg");
    Scramble();
    gi->LoadCrewFile(0, "crew_config_rt.cfg");
    CHECK(Compare(true, true) == 0);
    // the loaded records written again: the same file
    remove("crew_config_rt2.cfg");
    gi->SaveCrewFile(0, "crew_config_rt2.cfg");
    CHECK(SameFile("crew_config_rt.cfg", "crew_config_rt2.cfg"));
    // arbitrary floats: within the "%f" resolution
    for (int i = 0; i < 121; i++) {
        g_crew[i].m_morale = (float)(Rand() % 100000) / 7777.0f;
        g_crew[i].m_exp = 1.0f / (float)(1 + Rand() % 1000);
        g_ref[i].m_morale = g_crew[i].m_morale;
        g_ref[i].m_exp = g_crew[i].m_exp;
    }
    remove("crew_config_rt.cfg");
    gi->SaveCrewFile(0, "crew_config_rt.cfg");
    Scramble();
    gi->LoadCrewFile(0, "crew_config_rt.cfg");
    CHECK(Compare(false, true) == 0);
    if (Compare(true, false))
        Finding("SaveCrewFile / LoadCrewFile: floats (Morale, Experience, Renown, Fatigue, HitPoints) are written "
                "with \"%f\": a save/load round trip rounds them to 6 decimals (GROUNDWORK 2.4 item 11)");
}

// Teeth and hostile input
static void TestTeeth(CGameInfo *gi)
{
    // a key missing from the file: the comparison must see it
    Fill(gi);
    remove("crew_config_rt.cfg");
    gi->SaveCrewFile(0, "crew_config_rt.cfg");
    {
        CIniFile ini("crew_config_rt.cfg", false);
        CHECK(ini.DeleteEntry("CREW_MEMBER_17", "Name"));      // (record 17 has a name)
        CHECK(ini.SaveFileAs("crew_config_rt.cfg"));
    }
    Scramble();
    gi->LoadCrewFile(0, "crew_config_rt.cfg");
    CHECK(Compare(true, false) != 0);
    // hostile values: bounded
    {
        Fill(gi);
        remove("crew_config_rt.cfg");
        gi->SaveCrewFile(0, "crew_config_rt.cfg");
        CIniFile ini("crew_config_rt.cfg", false);
        ini.SetPrivateProfileInt("CREW_MEMBER_3", "NrQual", 99, 0);
        ini.SetPrivateProfileInt("CREW_MEMBER_3", "Type", 1, 0);
        ini.SetPrivateProfileInt("CREW_MEMBER_4", "Grad", 50, 0);
        ini.SetPrivateProfileInt("CREW_MEMBER_4", "NrComp", 3, 0);
        CHECK(ini.SaveFileAs("crew_config_rt.cfg"));
        Scramble();
        g_crew[3].m_special = 0x1234;
        gi->LoadCrewFile(0, "crew_config_rt.cfg");
        CHECK(g_crew[3].m_nQual == 3);
        CHECK(g_crew[4].m_grade == 8);
        CHECK(g_crew[3].m_special == 0x1234 || g_ref[3].m_type == 2 || g_crew[3].m_type == 2);   // no overrun of m_qual
    }
    // a damaged file (cut in the middle): 1.4b accepts it, the missing records take the defaults; the fix refuses it
    {
        bool fixed = FmtFixed();
        CHECK(FmtLogLines(0) == 0);     // (no false alarm so far: every file above was whole)
        Fill(gi);
        remove("crew_config_rt.cfg");
        gi->SaveCrewFile(0, "crew_config_rt.cfg");
        FILE *f = fopen("crew_config_rt.cfg", "rb");
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        fseek(f, 0, SEEK_SET);
        char *b = (char *)malloc(n);
        fread(b, 1, n, f);
        fclose(f);
        f = fopen("crew_config_rt.cfg", "wb");
        fwrite(b, 1, n / 2, f);
        fclose(f);
        free(b);
        Scramble();
        static SCrewRec before[121];
        memcpy(before, g_crew, sizeof before);
        gi->LoadCrewFile(0, "crew_config_rt.cfg");
        if (fixed) {
            CHECK(memcmp(before, g_crew, sizeof before) == 0);     // nothing taken
            CHECK(FmtLogLines("crew_config_rt.cfg") == 1);
            CHECK(!StabCrewFileOk("crew_config_rt.cfg", "test"));
            CHECK(FmtLogLines("crew_config_rt.cfg") == 2);
            CHECK(StabCrewFileOk("no_such_crew.cfg", "test"));     // a missing file: left to the game
            FmtLogPrint();
        } else {
            CHECK(Compare(true, false) && g_crew[120].id == -1 && g_crew[120].name[0] == 0);
            CHECK(FmtLogLines(0) == 0);
            printf("1.4b (%s): a crew file cut in half is loaded without a report; the missing records become empty "
                   "posts (NrComp -1), the crew members are lost on the next save\n", FmtMode());
        }
        // cut inside the last record: its last key Qual8 missing
        {
            Fill(gi);
            remove("crew_config_rt.cfg");
            gi->SaveCrewFile(0, "crew_config_rt.cfg");
            CIniFile ini("crew_config_rt.cfg", false);
            CHECK(ini.DeleteEntry("CREW_MEMBER_120", "Qual8"));
            CHECK(ini.SaveFileAs("crew_config_rt.cfg"));
        }
        FmtLogClear();
        Scramble();
        memcpy(before, g_crew, sizeof before);
        gi->LoadCrewFile(0, "crew_config_rt.cfg");
        CHECK((memcmp(before, g_crew, sizeof before) == 0) == fixed);     // 1.4b: loaded (Qual8 as false)
        CHECK(FmtLogLines("Qual8") == (fixed ? 1 : 0));
        FmtLogClear();
        // the whole file again: loaded (with the fix too), no log line
        Fill(gi);
        remove("crew_config_rt.cfg");
        gi->SaveCrewFile(0, "crew_config_rt.cfg");
        Scramble();
        gi->LoadCrewFile(0, "crew_config_rt.cfg");
        CHECK(Compare(true, false) == 0);
        CHECK(StabCrewFileOk("crew_config_rt.cfg", "test"));
        CHECK(FmtLogLines(0) == 0);
    }
}

static void TestAcademy(CGameInfo *gi)
{
    _mkdir("data");
    _mkdir("data\\cfg");
    _mkdir("data\\cfg\\Careers");
    strcpy(g_PlayerName, "Kaleun");
    float res[5] = { 12.5f, -1.0f, 99.875f, 0.015625f, 47.0f };
    bool pass[5] = { true, false, true, true, false };
    for (int i = 0; i < 5; i++) {
        g_AcademyResults[i] = res[i];
        g_examPassed[i] = pass[i];
    }
    remove("data\\cfg\\NavalAcademy.log");
    gi->SaveAcademyResults();
    for (int i = 0; i < 5; i++) {
        g_AcademyResults[i] = 555.0f;
        g_examPassed[i] = !pass[i];
    }
    gi->LoadAcademyResults();
    for (int i = 0; i < 5; i++) {
        CHECK(g_AcademyResults[i] == res[i]);
        CHECK(g_examPassed[i] == pass[i]);
    }
}

int main()
{
    int parent = FmtStabMain();
    if (parent >= 0)
        return parent;
    printf("fmt_crew: %s\n", FmtMode());
    FmtLogClear();
    CGameInfo *gi = (CGameInfo *)calloc(1, sizeof(CGameInfo));     // the members used here only (no constructor)
    for (int s = 0; s < 2; s++) {
        gi->m_headSets[s].m_nNations = 4;
        for (int k = 0; k < 20; k++)
            gi->m_headSets[s].m_nHeadTga[k] = 3 + k % 2;
        gi->m_headSets[s].m_nTga[0] = 2;
        gi->m_headSets[s].m_nTga[1] = 5;
    }
    TestCrewFile(gi);
    TestTeeth(gi);
    TestAcademy(gi);
    remove("crew_config_rt.cfg");
    remove("crew_config_rt2.cfg");
    printf("fmt_crew: %d failure(s), %d finding(s)\n", g_fail, g_findings);
    return g_fail ? 1 : 0;
}
