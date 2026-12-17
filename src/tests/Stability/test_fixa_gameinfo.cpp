// test_fixa_gameinfo.cpp -- round 2 slice fix_a: sh3.exe's game/gameinfo.cpp with the stability fixes
// (STAB_ENABLED; gameinfo.cpp and FileManager's IniFile.cpp / CfgCrypt.cpp are included below, so the test sets
// [Stability] Enabled (s_stabEnabled: 0 = the original paths, 1 = the fixes)).  CGameInfo is plain zeroed memory
// with the members each function reads (as src/tests/game/gameinfo does); the files are fixtures written into the
// run folder (run_fixa_native.py: a fresh folder per run), GetUserPath answers that folder: never a real save.
//   GW-DeleteFiles: only <name>.* and crew_config_<name>.* are removed (1.4b: every file whose name contains
//       "<name>."); the working directory is restored when the folder holds no file;
//   GW-GetSavedFilesPerPatrol: only crew_config_<name>.cfg names that fit the 32-byte slot are listed, at most 100;
//       the working directory is restored and the count cleared when the folder is empty;
//   GW-CMsgList (CMsgList::Load): NbParam and Param%d are clamped to 0..7 (1.4b: a record of NbParam 9 writes
//       past m_param / m_val / m_ogg);
//   GW-LoadCrewFile: NrQual 0..3, BodyIdx 0..1, the head / body indices wrapped into the sets found on disk (1.4b: a
//       negative index stays, a set without nation folders divides by zero); in-range values unchanged;
//   SIM-214: ReadPatrolsFile's per-class lists stop at 20 entries and the sunk list at 100 (the counts kept);
//   SIM-201: ReInitPatrolsFile grows the patrol records to at least m_curPatrol + 1;
//   SIM-209 (B, FixDangerStateTest): CheckContactDistance tests the damage sums (on) or the pointers (off, 1.4b);
//   SIM-207 (A part): ~CMsgList frees the node FixMessageQueueOverflow's 1.4b path hides past m_count;
//   SIM-206: LoadCareerList stores a name only for a counted career folder;
//   SIM-210 (LoadMessageTemplates, LoadAces): Param%d <= 7, aces <= 40 with <= 100 values;
//   SIM-211: Serialize of a corrupt state (campaign mode, an undefined compartment, too many tube values);
//   SIM-218: CollectTgaFiles / FindHeadFiles / LoadCrewHeads over a fixture Data/Crew tree;
// Built and run by run_fixa_native.py.
// LINK:
// INCLUDE: ../../lib/include MessageNet Menubase game
#define FILEMANAGER_EXPORTS
#define FM_USE_INIFILE
#define FM_USE_TEXTFILE
#define FM_USE_BIGFILEMANAGER
#define FM_USE_STDFILE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <direct.h>
#include <windows.h>
static void *FakeAlloc(unsigned int n, char const *, int) { return calloc(1, n ? n : 1); }
static void FakeFree(void *p) { free(p); }
extern "C" void *fx_EngAlloc = (void *)FakeAlloc, *fx_EngFree = (void *)FakeFree;
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_EngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_EngFree")
// Kernel's sAutoList (thiscall members as __fastcall stand-ins: this in ecx, edx unused)
struct FxList { void *vt; FxList *next; FxList **pprev; };
static void __fastcall FxLink(FxList *self, void *, FxList **list)
{
    self->pprev = 0, self->next = 0;
    if (!list)
        return;
    self->next = *list;
    if (self->next)
        self->next->pprev = &self->next;
    *list = self;
    self->pprev = list;
}
static FxList *__fastcall FxCtor(FxList *self, void *, FxList **list) { FxLink(self, 0, list); return self; }
static void __fastcall FxRemove(FxList *self, void *)
{
    if (self->pprev) {
        *self->pprev = self->next;
        if (self->next)
            self->next->pprev = self->pprev;
    }
    self->next = 0, self->pprev = 0;
}
static void __fastcall FxDtor(FxList *self, void *) { FxRemove(self, 0); }   // (the VS2022 build calls Kernel's)
extern "C" void *fx_ListCtor = (void *)FxCtor, *fx_ListLink = (void *)FxLink, *fx_ListRemove = (void *)FxRemove,
                *fx_ListDtor = (void *)FxDtor;
#pragma comment(linker, "/alternatename:__imp_??1sAutoList@@UAE@XZ=_fx_ListDtor")
#pragma comment(linker, "/alternatename:__imp_??0sAutoList@@QAE@PAPAU0@@Z=_fx_ListCtor")
#pragma comment(linker, "/alternatename:__imp_?Link@sAutoList@@QAEXPAPAU1@@Z=_fx_ListLink")
#pragma comment(linker, "/alternatename:__imp_?Remove@sAutoList@@QAEXXZ=_fx_ListRemove")
#include "../../silenthunter_root/silenthunter3/src/FileManager/IniFile.cpp"
#include "../../silenthunter_root/silenthunter3/src/FileManager/CfgCrypt.cpp"
#include "../../silenthunter_root/silenthunter3/src/game/gameinfo.cpp"
#include "test_fixa_gameinfo_stubs.h"

static char s_userPath[MAX_PATH];
char *GetUserPath() { return s_userPath; }
void GetFileCallback(sVirtual **cb, unsigned int *param) { *cb = 0; *param = 0; }
// CareerUtils.cpp's (sh3.exe 0x4415e0): the fixtures all have date / time 0
bool GetFileWriteTime(HANDLE, char *text, long *date, long *time)
{
    if (text)
        text[0] = 0;
    if (date)
        *date = 0;
    if (time)
        *time = 0;
    return true;
}

// MisContacts.cpp's CNetStream::ReadBytes (sh3.exe 0x4b36b0): n bytes, the sticky error past the end
bool CNetStream::ReadBytes(void *data, unsigned int n)
{
    if (error)
        return false;
    if (pos + n > size) {
        error = true;
        return false;
    }
    memcpy(data, buffer + pos, n);
    pos += n;
    return true;
}

static int s_failed, s_run;
static void Check(bool ok, const char *what)
{
    s_run++;
    if (getenv("FIXA_TRACE"))
        printf("check %d: %s\n", s_run, what), fflush(stdout);
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static void Touch(const char *name)
{
    FILE *f = fopen(name, "wb");
    fputs("x", f);
    fclose(f);
}
static bool Exists(const char *name) { return GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES; }
static CGameInfo *NewInfo() { return (CGameInfo *)calloc(1, sizeof(CGameInfo)); }

static void TestDeleteFiles()
{
    char home[MAX_PATH], cwd[MAX_PATH];
    _getcwd(home, sizeof home);
    const char *files[] = {"Hans.cfg", "Hans.sav", "crew_config_Hans.cfg", "OtherHans.cfg", "xHans.sav",
                           "crew_config_OtherHans.cfg"};
    for (int on = 0; on < 2; on++) {
        _mkdir("del");
        for (int i = 0; i < 6; i++) {
            char p[64];
            sprintf(p, "del/%s", files[i]);
            Touch(p);
        }
        s_stabEnabled = on;
        CGameInfo *gi = NewInfo();
        gi->DeleteFiles("del", "Hans");
        _getcwd(cwd, sizeof cwd);
        bool kept = Exists("del/OtherHans.cfg") && Exists("del/xHans.sav") && Exists("del/crew_config_OtherHans.cfg");
        bool gone = !Exists("del/Hans.cfg") && !Exists("del/Hans.sav") && !Exists("del/crew_config_Hans.cfg");
        if (on)
            Check(gone && kept && !strcmp(cwd, home), "GW-DeleteFiles on: Hans.*, crew_config_Hans.* removed, OtherHans.cfg, "
                  "xHans.sav, crew_config_OtherHans.cfg kept; cwd back");
        else
            Check(gone && !Exists("del/OtherHans.cfg") && !Exists("del/xHans.sav") && !strcmp(cwd, home),
                  "GW-DeleteFiles off (1.4b): every name containing \"Hans.\" removed, also OtherHans.cfg and xHans.sav");
        for (int i = 0; i < 6; i++) {
            char p[64];
            sprintf(p, "del/%s", files[i]);
            remove(p);
        }
        RemoveDirectoryA("del");
        free(gi);
    }
    // a folder without files: the working directory
    for (int on = 0; on < 2; on++) {
        _mkdir("empty");
        s_stabEnabled = on;
        CGameInfo *gi = NewInfo();
        gi->DeleteFiles("empty", "Hans");
        _getcwd(cwd, sizeof cwd);
        // (an empty folder still lists "." and "..": _findfirst succeeds, so both paths end in the folder's own chdir back)
        Check(!strcmp(cwd, home), on ? "GW-DeleteFiles on, an empty folder: cwd back" : "GW-DeleteFiles off, an empty folder: cwd back");
        _chdir(home);
        RemoveDirectoryA("empty");
        free(gi);
    }
}

static SPatrol *Patrols(CGameInfo *gi, int n)
{
    SPatrol *p = (SPatrol *)calloc(n, sizeof(SPatrol));
    gi->m_patrols[0] = p;
    gi->m_curCareer = 0;
    return p;
}

static void TestSavedFiles()
{
    char home[MAX_PATH], cwd[MAX_PATH];
    _getcwd(home, sizeof home);
    strcpy(g_PlayerName, "Hans");
    _mkdir("data"), _mkdir("data/Cfg"), _mkdir("data/Cfg/Careers"), _mkdir("data/Cfg/Careers/Hans");
    _mkdir("data/Cfg/Careers/Hans/1");
    Touch("data/Cfg/Careers/Hans/1/crew_config_Save A.cfg");
    Touch("data/Cfg/Careers/Hans/1/crew_config_Save B.cfg");
    Touch("data/Cfg/Careers/Hans/1/crew_config_a name far too long for the thirty-two byte slot.cfg");
    for (int on = 0; on < 2; on++) {
        // a .cfg that is not a crew_config_ name, only for the fixes: 1.4b cuts 12 characters off a 10-character name
        // and clears name[-4] (a stack write in front of its buffer; the VS2022 build stops there with /GS)
        if (on)
            Touch("data/Cfg/Careers/Hans/1/Save A.cfg");
        s_stabEnabled = on;
        CGameInfo *gi = NewInfo();
        SPatrol *p = Patrols(gi, 3);
        gi->GetSavedFilesPerPatrol(1);
        remove("data/Cfg/Careers/Hans/1/Save A.cfg");
        _getcwd(cwd, sizeof cwd);
        if (on) {
            bool a = false, b = false;
            for (int i = 0; i < p[1].m_nSaves; i++)
                a |= !strcmp(p[1].m_saves[i], "Save A"), b |= !strcmp(p[1].m_saves[i], "Save B");
            Check(p[1].m_nSaves == 2 && a && b && !strcmp(cwd, home),
                  "GW-GetSavedFilesPerPatrol on: the two crew_config_ saves only (not Save A.cfg, not the over-long name); cwd back");
        } else
            Check(p[1].m_nSaves == 3 && !strcmp(cwd, home),
                  "GW-GetSavedFilesPerPatrol off (1.4b): every .cfg listed (3, the long name past its slot)");
        free(p), free(gi);
    }
    // 120 saves: at most 100
    for (int i = 0; i < 120; i++) {
        char n[96];
        sprintf(n, "data/Cfg/Careers/Hans/1/crew_config_s%03d.cfg", i);
        Touch(n);
    }
    s_stabEnabled = 1;
    {
        CGameInfo *gi = NewInfo();
        SPatrol *p = Patrols(gi, 3);
        gi->GetSavedFilesPerPatrol(1);
        Check(p[1].m_nSaves == 100, "GW-GetSavedFilesPerPatrol on, 122 saves: 100 listed (m_saves holds 100)");
        free(p), free(gi);
    }
    // an empty patrol folder (only . and ..): the count
    _mkdir("data/Cfg/Careers/Hans/2");
    {
        CGameInfo *gi = NewInfo();
        SPatrol *p = Patrols(gi, 3);
        p[2].m_nSaves = 7;
        gi->GetSavedFilesPerPatrol(2);
        _getcwd(cwd, sizeof cwd);
        Check(p[2].m_nSaves == 0 && !strcmp(cwd, home), "GW-GetSavedFilesPerPatrol on, a patrol folder without saves: 0, cwd back");
        _chdir(home);
        free(p), free(gi);
    }
}

static void TestMsgList()
{
    const char *ini =
        "[Msg0]\r\nMsgId=5\r\nPriority=1\r\nTimeout=2\r\nNbParam=2\r\nParam0=1\r\nVal0=3\r\nMsgOgg00=a.ogg\r\nParam1=9\r\n"
        "Val1=4\r\nCrtDate=10\r\nCrtTime=20\r\n"
        "[Msg1]\r\nMsgId=6\r\nNbParam=12\r\nParam0=1\r\nParam8=1\r\nParam11=2\r\nCrtDate=11\r\nCrtTime=0\r\n";
    FILE *f = fopen("msgs.cfg", "wb");
    fputs(ini, f);
    fclose(f);
    s_stabEnabled = 1;
    CGameInfo *gi = NewInfo();
    static char game[0x10000], sim[0x10000];
    g_pGame = (CGame *)game;
    g_pGame->m_sim = (CGameSim *)sim;
    g_pGame->m_sim->m_gameInfo = gi;
    gi->m_msgLists[0].CMsgList::Load("msgs.cfg", 0);     // (qualified: the calloc'd list has no vtable)
    CMsgList &l = gi->m_msgLists[0];
    int n = 0, p0 = -1, p1 = -1;
    bool inRange = true;
    for (CMsgRecord *r = l.m_head; r && n < 8; r = (CMsgRecord *)r->next, n++) {
        inRange &= r->m_nParams >= 0 && r->m_nParams <= 7;
        for (int k = 0; k < r->m_nParams; k++)
            inRange &= r->m_param[k] >= 0 && r->m_param[k] <= 7;
        if (r->m_id == 5)
            p0 = r->m_nParams, p1 = r->m_param[1];
    }
    Check(n == 2 && inRange && p0 == 2 && p1 == 7,
          "GW-CMsgList on: NbParam 12 and Param1=9 clamped to 7 (both records loaded, every count within 0..7)");
}

static void Sets(CGameInfo *gi, int nations0, int nations1)
{
    gi->m_headSets[0].m_nNations = nations0, gi->m_headSets[1].m_nNations = nations1;
    for (int k = 0; k < 2; k++) {
        for (int j = 0; j < 20; j++)
            gi->m_headSets[k].m_nHeadTga[j] = 2;
        gi->m_headSets[k].m_nTga[0] = gi->m_headSets[k].m_nTga[1] = 4;
    }
}

// the empty posts 2..120 of a whole crew file (each record ends with Qual8, as the game's writer writes it): without
// them [Stability] CheckBrokenFiles (BROKEN-FILES, default on) reads the fixture as cut short and loads nothing
static void CrewTail(FILE *f)
{
    for (int i = 2; i < 121; i++)
        fprintf(f, "[CREW_MEMBER_%d]\r\nNrComp=-1\r\nQual8=No\r\n", i);
}

static void TestCrewFile()
{
    FILE *f = fopen("crew_bad.cfg", "wb");
    fputs("[CREW_MEMBER_0]\r\nNrComp=0\r\nType=1\r\nGrad=6\r\nNrQual=9\r\nHeadIdx=-1\r\nHeadTgaIdx=5\r\nBodyIdx=5\r\n"
          "BodyTgaIdx=9\r\n[CREW_MEMBER_1]\r\nNrComp=1\r\nGrad=2\r\nHeadIdx=4\r\nBodyIdx=1\r\n", f);
    CrewTail(f);
    fclose(f);
    f = fopen("crew_ok.cfg", "wb");
    fputs("[CREW_MEMBER_0]\r\nNrComp=0\r\nType=1\r\nGrad=7\r\nNrQual=2\r\nQualification0=3\r\nHeadIdx=2\r\n"
          "HeadTgaIdx=1\r\nBodyIdx=1\r\nBodyTgaIdx=3\r\n[CREW_MEMBER_1]\r\nNrComp=1\r\nGrad=2\r\nHeadIdx=4\r\nBodyIdx=1\r\nBodyTgaIdx=6\r\n", f);
    CrewTail(f);
    fclose(f);
    CGameInfo *gi = NewInfo();
    // on: out-of-range values of a crew file, and the crew set with no nation folder (1.4b: m_head % 0)
    s_stabEnabled = 1;
    Sets(gi, 3, 0);
    gi->LoadCrewFile(0, "crew_bad.cfg");
    SCrewRec &a = g_crew[0], &b = g_crew[1];
    Check(a.m_nQual == 3 && a.m_head == 2 && a.m_headTga == 1 && a.m_body == 1 && a.m_bodyTga == 1,
          "GW-LoadCrewFile on: NrQual 9 -> 3, HeadIdx -1 -> 2 (3 nations), HeadTgaIdx 5 -> 1, BodyIdx 5 -> 1, BodyTgaIdx 9 -> 1");
    Check(b.m_head == 0, "GW-LoadCrewFile on: no nation folder for the crew set: HeadIdx 0 (1.4b divides by zero)");
    // ordinary values: on = off
    int on[2][6], off[2][6];
    for (int sw = 0; sw < 2; sw++) {
        s_stabEnabled = sw;
        Sets(gi, 3, 3);
        gi->LoadCrewFile(0, "crew_ok.cfg");
        for (int i = 0; i < 2; i++) {
            int *v = sw ? on[i] : off[i];
            v[0] = g_crew[i].m_nQual, v[1] = g_crew[i].m_head, v[2] = g_crew[i].m_headTga, v[3] = g_crew[i].m_body;
            v[4] = g_crew[i].m_bodyTga, v[5] = g_crew[i].m_qual[0];
        }
    }
    Check(!memcmp(on, off, sizeof on) && on[0][0] == 2 && on[0][5] == 3 && on[0][1] == 2 && on[1][1] == 1 && on[1][4] == 2,
          "GW-LoadCrewFile: in-range crew values the same on and off (HeadIdx 4 of 3 -> 1, BodyTgaIdx 6 of 4 -> 2 both ways)");
    free(gi);
}

static void WriteText(const char *name, const char *text)
{
    FILE *f = fopen(name, "wb");
    fputs(text, f);
    fclose(f);
}

// SIM-214: the per-class lists of a [PATROL %03d] section hold 20 entries (m_warShipsSide[14][20] ...), the sunk list 100
static void TestPatrolLists()
{
    WriteText("patrols214.cfg", "[PATROL 000]\r\nPatrolNumber=1\r\nShipsSunkNb=150\r\nShipSunkName99=Last\r\n"
              "PatrolCraftSunkNb=21\r\nWarShipsSide0_19=2\r\nWarShipsSide0_20=7\r\n"
              "SupplyShipNb=21\r\nMerchantShipsSide0_20=6\r\nFighterAircraftNb=21\r\nAircraftSide0_20=5\r\n"
              "CorvetteSunkNb=1\r\nWarShipsSide1_0=1\r\n");
    int side[2][3], kept[2];
    char last[2][32];
    for (int on = 0; on < 2; on++) {
        s_stabEnabled = on;
        CGameInfo *gi = NewInfo();
        SPatrol *p = Patrols(gi, 1);
        g_patrolsIni.Destroy();
        g_patrolsIni.CreateIniData("patrols214.cfg");
        gi->ReadPatrolsFile(1, false);
        side[on][0] = p[0].m_warShipsSide[1][1], side[on][1] = p[0].m_merchantShipsSide[1][0], side[on][2] = p[0].m_aircraftSide[1][0];
        kept[on] = p[0].m_kills * 1000 + p[0].m_warShipsSunkByClass[0];
        strcpy(last[on], p[0].m_sunkShips[99].m_name);
        Check(p[0].m_warShipsSide[0][19] == 2 && p[0].m_warShipsSide[1][0] == 1, on ? "SIM-214 on: entries 0..19 read" : "SIM-214 off: entries 0..19 read");
        free(p), free(gi);
    }
    // (WarShipsSide0_20 lands on [1][0] in 1.4b and is then re-read by class 1; [1][1] is not re-read: CorvetteSunkNb 1)
    Check(side[0][1] == 6 && side[0][2] == 5, "SIM-214 off (1.4b): MerchantShipsSide0_20 / AircraftSide0_20 written into class 1's first entry");
    Check(side[1][0] == 0 && side[1][1] == 0 && side[1][2] == 0 && kept[1] == 150021 && !strcmp(last[1], "Last"),
          "SIM-214 on: no entry 20 (class 1 untouched); the stored counts 150 / 21 kept, sunk ship 99 read");
}

// SIM-201: ReInitPatrolsFile grows the patrol records to at least m_curPatrol + 1 (1.4b: m_nPatrols + 25, then
// ReadPatrolsFile(m_curPatrol) writes past them); the fixes only (the 1.4b path writes past the heap blocks)
static void TestPatrolGrowth()
{
    _mkdir("data"), _mkdir("data/cfg"), _mkdir("data/cfg/Careers"), _mkdir("data/cfg/Careers/Fx");
    WriteText("data/cfg/Careers/Fx/Patrols.cfg", "[INIT]\r\nPatrols=30\r\nSize=1\r\n[PATROL 029]\r\nPatrolNumber=30\r\n");
    s_stabEnabled = 1;
    CGameInfo *gi = NewInfo();
    gi->m_nPatrols = 1;
    for (int i = 0; i < 111; i++)
        gi->m_patrols[i] = new(__FILE__, __LINE__) SPatrol[1];
    gi->ReInitPatrolsFile("Fx");
    CIniFile check;
    check.CreateIniData("data/cfg/Careers/Fx/Patrols.cfg");
    int size = check.GetPrivateProfileInt("INIT", "Size", 0);
    Check(gi->m_curPatrol == 30 && size == 31 && gi->m_patrols[0][29].m_patrolNumber == 30 && gi->m_patrols[110][30].m_patrolNumber == 0,
          "SIM-201 on: 30 patrols with Size 1: the records grow to 31 (1.4b: 26), [INIT] Size 31, patrol 29 read");
    for (int i = 0; i < 111; i++)
        delete[] gi->m_patrols[i];
    free(gi);
}

// SIM-209 (category B, FixDangerStateTest, default 0): CheckContactDistance tested the damage pointers (always set),
// not the sums.  Plain-memory fakes: the source contact -> its unit instance -> selection target -> target object,
// and CGameSim::m_player, 500 m apart (scene units x 10).
template <class T> static void SetPtr(T *&p, void *v) { p = (T *)v; }
static int Danger(int sw, int comp0, int comp1, int a, int b, int flood)
{
    static char contact[0x400], inst[0x100], target[0x100], tobj[0x200], pobj[0x200], sim[0x10000];
    SetPtr(g_pSourceContact, contact);
    SetPtr(g_pSourceContact->m_pSubObj, inst);
    SetPtr(g_pSourceContact->m_pSubObj->m_selTarget, target);
    SetPtr(g_pSourceContact->m_pSubObj->m_selTarget->m_pObject, tobj);
    SetPtr(((CGameSim *)sim)->m_player, pobj);
    ((sObject *)tobj)->world.t[0] = 50.0f;
    ((sObject *)pobj)->world.t[0] = 0.0f;
    s_stabEnabled = 1;
    s_stabSw_FixDangerStateTest = sw;
    int comp[2] = {comp0, comp1};
    CGameInfo *gi = NewInfo();
    int r = gi->CheckContactDistance((CGameSim *)sim, flood, comp, &a, &b);
    free(gi);
    s_stabSw_FixDangerStateTest = 0;
    return r;
}

static void TestDangerState()
{
    Check(Danger(0, 0, 0, 0, 0, 0) == 1 && Danger(1, 0, 0, 0, 0, 0) == 0,
          "SIM-209: no damage, no flooding, a target at 500 m: off (1.4b) = danger, on = none");
    Check(Danger(0, 0, 0, 0, 3, 0) == 1 && Danger(1, 0, 0, 0, 3, 0) == 0,
          "SIM-209: only the B sum (3): off = danger, on = none (the early return of the sums)");
    Check(Danger(0, 0, 0, 2, 0, 0) == 1 && Danger(1, 0, 0, 2, 0, 0) == 1 && Danger(0, 1, 0, 0, 0, 1) == 1 &&
          Danger(1, 1, 0, 0, 0, 1) == 1 && Danger(0, 0, 0, 2, 0, 1) == 0 && Danger(1, 0, 0, 2, 0, 1) == 0,
          "SIM-209: an A sum, or a flooded compartment within 4500 m: danger both ways; flooding without compartments: none both ways");
}

// SIM-207 (A part): with FixMessageQueueOverflow off (1.4b's double decrement), a 21st message leaves a node past
// m_count; ~CMsgList frees it with the fixes on (1.4b keeps it linked: a leak at game exit)
static void TestMsgListDtor()
{
    for (int on = 0; on < 2; on++) {
        s_stabEnabled = on;
        s_stabSw_FixMessageQueueOverflow = 0;
        CMsgList *l = new CMsgList;
        for (int i = 0; i < 21; i++) {
            CMsgRecord *r = new(__FILE__, __LINE__) CMsgRecord;
            r->m_id = i + 1;
            l->Insert(r, 0, 0);
        }
        int count = l->m_count;
        l->~CMsgList();
        if (on)
            Check(count == 19 && l->m_head == 0, "SIM-207 on (switch off): the node hidden by the double decrement is freed by ~CMsgList");
        else
            Check(count == 19 && l->m_head != 0, "SIM-207 off (1.4b): a node stays linked after ~CMsgList");
        operator delete(l);
    }
}

// SIM-206: LoadCareerList keeps a name only for a folder with a career file (Careers_0.cfg); 1.4b copies every
// folder's name to names[last], so a folder without one replaces the name of the counted folder before it
static void TestCareerList()
{
    char keep[MAX_PATH];
    strcpy(keep, s_userPath);
    _mkdir("lcl"), _mkdir("lcl/data"), _mkdir("lcl/data/Cfg"), _mkdir("lcl/data/Cfg/Careers");
    _mkdir("lcl/data/Cfg/Careers/A"), _mkdir("lcl/data/Cfg/Careers/B"), _mkdir("lcl/data/Cfg/Careers/C");
    WriteText("lcl/data/Cfg/Careers/A/Careers_0.cfg", "x");
    WriteText("lcl/data/Cfg/Careers/A/Patrols.cfg", "[INIT]\r\nPatrols=1\r\nSize=26\r\n[PATROL 000]\r\nPatrolNumber=7\r\n");
    WriteText("lcl/data/Cfg/Careers/C/Careers_0.cfg", "x");
    sprintf(s_userPath, "%s\\lcl", keep);
    strcpy(g_PlayerName, "Nobody");
    int got[2], nb[2];
    for (int on = 0; on < 2; on++) {
        s_stabEnabled = on;
        CGameInfo *gi = NewInfo();
        gi->m_nPatrols = 26, gi->m_nCareerSlots = 26;
        for (int i = 0; i < 111; i++)
            gi->m_patrols[i] = new(__FILE__, __LINE__) SPatrol[26], gi->m_careers[i] = new(__FILE__, __LINE__) SCareer[26];
        gi->LoadCareerList();
        got[on] = gi->m_patrols[0][0].m_patrolNumber, nb[on] = g_nbCareer;
        for (int i = 0; i < 111; i++)
            delete[] gi->m_patrols[i], delete[] gi->m_careers[i];
        free(gi);
    }
    strcpy(s_userPath, keep);
    Check(nb[0] == 2 && nb[1] == 2, "SIM-206: two career folders counted (A, C; B has no Careers_0.cfg) both ways");
    Check(got[1] == 7 && got[0] == 0, "SIM-206: on reads A's Patrols.cfg as the first career; off (1.4b): B's name replaced A's, A not read");
}

// SIM-210 (parts): LoadMessageTemplates clamps Param%d to 7 (m_ogg[p][7]); LoadAces clamps Nb to 40 and NbVal to 100
static void TestTemplates()
{
    _mkdir("data"), _mkdir("data/cfg");
    WriteText("data/cfg/Message_CH.cfg", "[Msg0]\r\nMsgId=3\r\nParam0=9\r\nMsgOgg00=a\r\nMsgOgg06=g\r\nMsgOgg07=h\r\nParam1=2\r\nMsgOgg11=b\r\n");
    int p[2][2], n[2];
    char o[2][2][0x3c];
    for (int on = 0; on < 2; on++) {
        s_stabEnabled = on;
        CGameInfo *gi = NewInfo();
        if (on) {
            gi->LoadMessageTemplates(0);
            CMsgRecord &r = gi->m_msgTemplates[0][0];
            Check(r.m_id == 3 && r.m_param[0] == 7 && !strcmp(r.m_ogg[0][6], "g") && !strcmp(r.m_ogg[0][0], "a") && r.m_param[1] == 2
                  && !strcmp(r.m_ogg[1][1], "b") && r.m_nParams == 2,
                  "SIM-210 on: Param0=9 read as 7 (MsgOgg00..06 into m_ogg[0][0..6]; 1.4b writes MsgOgg07/08 past it into m_ogg[1])");
        }
        free(gi);
    }
    // aces: Nb 45 / NbVal 150 with the fixes; an ordinary file the same both ways
    WriteText("aces.cfg", "[INIT]\r\nNb=45\r\n[ITEM0]\r\nName=Prien\r\nNbVal=150\r\nTonnage149=5\r\nTonnage99=3\r\n[ITEM39]\r\nName=Last\r\n");
    WriteText("aces_ok.cfg", "[INIT]\r\nNb=2\r\n[ITEM0]\r\nName=Kretschmer\r\nNbVal=2\r\nDate1=1940\r\nTonnage1=7.5\r\n[ITEM1]\r\nName=Schepke\r\n");
    {
        s_stabEnabled = 1;
        CGameInfo *gi = NewInfo();
        g_basicIni_ey.Destroy();
        g_basicIni_ey.CreateIniData("aces.cfg");
        gi->LoadAces();
        Check(gi->m_nAces == 40 && gi->m_aceNbVal[0] == 100 && gi->m_aceTonnage[0][99] == 3.0f && !strcmp(gi->m_aceName[39], "Last"),
              "SIM-210 on: aces Nb 45 -> 40, NbVal 150 -> 100 (values 0..99 read)");
        free(gi);
    }
    for (int on = 0; on < 2; on++) {
        s_stabEnabled = on;
        CGameInfo *gi = NewInfo();
        g_basicIni_ey.Destroy();
        g_basicIni_ey.CreateIniData("aces_ok.cfg");
        gi->LoadAces();
        n[on] = gi->m_nAces;
        p[on][0] = gi->m_aceNbVal[0], p[on][1] = gi->m_aceDate[0][1];
        strcpy(o[on][0], gi->m_aceName[1]);
        o[on][1][0] = gi->m_aceTonnage[0][1] == 7.5f;
        free(gi);
    }
    Check(n[0] == 2 && n[1] == 2 && p[0][0] == 2 && p[1][0] == 2 && p[0][1] == 1940 && p[1][1] == 1940 && !strcmp(o[0][0], "Schepke")
          && !strcmp(o[1][0], "Schepke") && o[0][1][0] && o[1][1][0], "SIM-210: an ordinary aces file is read the same on and off");
}

// SIM-211: CGameInfo::Serialize reading a corrupt state: g_CampaignMode 5 -> 0, an undefined compartment
// (m_count -1) no write at m_compCrew[i][-1], 12 fore tubes / 3 aft tubes consumed into the last slot and the counts
// clamped (the rest of the stream stays aligned).  The stream is written by Serialize itself with the fixes off from a
// donor whose arrays run over into their neighbours (1.4b's write path).
static void TestSerialize()
{
    static unsigned char buf[0x4000];
    CGameInfo *donor = NewInfo();
    donor->m_tubeCounts[0] = 12, donor->m_tubeCounts[1] = 3;
    for (int i = 0; i < 10; i++)
        donor->m_foreTube[i] = 100 + i;
    donor->m_aftTubes[0] = 201, donor->m_aftTubes[1] = 202, donor->m_foreResIntern[0] = 300;
    donor->m_yearIdx = 7;
    g_startYear = 1941, g_CampaignMode = 5;
    MsgNet::CMsgStream ws;
    memset(&ws, 0, sizeof ws);
    ws.buffer = buf, ws.size = sizeof buf, ws.writing = true;
    s_stabEnabled = 0;
    donor->CGameInfo::Serialize(&ws);     // (qualified: the calloc'd object has no vtable)
    Check(!ws.error && g_CampaignMode == 0, "SIM-211: the donor stream written (12 + 3 tube values, campaign mode 5)");
    int sentinel[2], fore9[2], aft[2][2], res0[2], counts[2][2], year[2], idx[2];
    for (int on = 0; on < 2; on++) {
        s_stabEnabled = on;
        CGameInfo *gi = NewInfo();
        gi->m_comps[0][0].m_count = -1;
        memset(&gi->m_e0[1][0xfc], 'Z', 4);     // m_compCrew[0][-1]
        g_startYear = 0, g_CampaignMode = 0;
        MsgNet::CMsgStream rs;
        memset(&rs, 0, sizeof rs);
        rs.buffer = buf, rs.size = ws.pos;
        gi->CGameInfo::Serialize(&rs);
        memcpy(&sentinel[on], &gi->m_e0[1][0xfc], 4);
        fore9[on] = gi->m_foreTube[9], aft[on][0] = gi->m_aftTubes[0], aft[on][1] = gi->m_aftTubes[1];
        res0[on] = gi->m_foreResIntern[0], counts[on][0] = gi->m_tubeCounts[0], counts[on][1] = gi->m_tubeCounts[1];
        year[on] = g_startYear, idx[on] = gi->m_yearIdx;
        Check(g_CampaignMode == 0 && !rs.error && rs.pos == ws.pos, on ? "SIM-211 on: campaign mode 5 read as 0, the whole stream read"
                                                                         : "SIM-211 off: campaign mode 5 read as 0 (C9b: always), the whole stream read");
        free(gi);
    }
    Check(sentinel[1] == 0x5a5a5a5a && fore9[1] == 202 && aft[1][0] == 201 && aft[1][1] == 300 && res0[1] == 0 && counts[1][0] == 10
          && counts[1][1] == 2 && year[1] == 1941 && idx[1] == 7,
          "SIM-211 on: no write at m_compCrew[0][-1]; fore tubes 11, 12 into slot 9, aft tube 3 into slot 1, counts 10 / 2, the date after them read");
    Check(sentinel[0] == -1 && res0[0] == 300 && counts[0][0] == 12 && year[0] == 1941,
          "SIM-211 off (1.4b): m_compCrew[0][-1] = -1, the third aft tube lands in m_foreResIntern[0], counts kept");
    free(donor);
}

// SIM-218: the crew head / body folder scans (fixture tree data/Crew/... under the run folder's "heads")
static void TestHeads()
{
    char home[MAX_PATH], cwd[MAX_PATH];
    _getcwd(home, sizeof home);
    // CollectTgaFiles: 12 textures and a *_B.tga; m_tga[kind] holds 10
    _mkdir("tga");
    for (int i = 0; i < 12; i++) {
        char n[32];
        sprintf(n, "tga/t%02d.tga", i);
        Touch(n);
    }
    Touch("tga/t_B.tga");
    _chdir("tga");
    static char names[2][16][100];
    int count[2];
    for (int on = 0; on < 2; on++) {
        s_stabEnabled = on;
        count[on] = 0;
        CollectTgaFiles("tga", names[on], &count[on]);   // (a 16-slot buffer: room for 1.4b's 12)
    }
    _chdir(home);
    Check(count[1] == 10 && count[0] == 12 && !strcmp(names[1][9], names[0][9]),
          "SIM-218 CollectTgaFiles: 12 textures: on 10 (m_tga[kind][10]), off (1.4b) 12; the first 10 the same");
    // FindHeadFiles: a name that does not fit the 100-byte slot is skipped (on); a short one found both ways
    _mkdir("hf");
    Touch("hf/head.dat");
    char longName[120];
    strcpy(longName, "hf/");
    memset(longName + 3, 'n', 90);
    strcpy(longName + 93, ".tga");
    Touch(longName);
    _chdir("hf");
    char dat[2][300], tga[2][300];
    for (int on = 0; on < 2; on++) {
        s_stabEnabled = on;
        dat[on][0] = tga[on][0] = 0;
        FindHeadFiles("data/Crew/Head/POS/Germany/HPhones", dat[on], tga[on]);
    }
    _chdir(home);
    Check(!strcmp(dat[1], dat[0]) && strstr(dat[1], "/head.dat") && tga[1][0] == 0 && strlen(tga[0]) > 100,
          "SIM-218 FindHeadFiles: a 94-character texture name under a 34-character folder: on skipped, off (1.4b) writes 129 bytes");
    // LoadCrewHeads: 21 nation folders (20 kept), a body folder without a model (no stale name), 12 body textures (10),
    // the working directory back
    _mkdir("heads");
    _chdir("heads");
    const char *dirs[] = {"data", "data/Crew", "data/Crew/Head", "data/Crew/Head/POS", "data/Crew/HPhones", "data/Crew/Helmet",
                          "data/Crew/Helmet/POS", "data/Crew/Body", "data/Crew/Body/Body01", "data/Crew/Body/Body01/POS_TGA",
                          "data/Crew/Body/Body02"};
    for (int i = 0; i < 11; i++)
        _mkdir(dirs[i]);
    for (int i = 0; i < 21; i++) {
        char n[64];
        sprintf(n, "data/Crew/Head/POS/N%02d", i);
        _mkdir(n);
        sprintf(n, "data/Crew/Head/POS/N%02d/h.tga", i);
        Touch(n);
        sprintf(n, "data/Crew/Head/POS/N%02d/h.dat", i);
        Touch(n);
    }
    Touch("data/Crew/Body/Body01/body.dat");
    for (int i = 0; i < 12; i++) {
        char n[64];
        sprintf(n, "data/Crew/Body/Body01/POS_TGA/b%02d.tga", i);
        Touch(n);
    }
    char here[MAX_PATH];
    _getcwd(here, sizeof here);
    s_stabEnabled = 1;
    SHeadSet *set = (SHeadSet *)calloc(1, sizeof(SHeadSet));
    strcpy(set->m_dat[1], "stale.dat");
    LoadCrewHeads(set, false);
    _getcwd(cwd, sizeof cwd);
    Check(set->m_nNations == 20 && set->m_nHeadTga[19] == 1 && !strcmp(set->m_headDat[0], "data/Crew/Head/POS/N00/h.dat"),
          "SIM-218 LoadCrewHeads on: 21 nation folders: 20 kept (m_headTga[20]), each with its model and texture");
    Check(set->m_nTga[0] == 10 && !strcmp(set->m_dat[0], "data/Crew/Body/Body01/body.dat") && set->m_dat[1][0] == 0 && !strcmp(cwd, here),
          "SIM-218 LoadCrewHeads on: 12 body textures: 10; Body02 without a model: no stale name; the working directory back");
    free(set);
    _chdir(home);
}

static LONG WINAPI Crash(EXCEPTION_POINTERS *e)
{
    printf("crash at %p\n", e->ExceptionRecord->ExceptionAddress);
    void **sp = (void **)e->ContextRecord->Esp;
    for (int i = 0; i < 12; i++) printf(" %p", sp[i]);
    printf("\n"); fflush(stdout);
    return EXCEPTION_EXECUTE_HANDLER;
}

int main()
{
    if (getenv("FIXA_TRACE")) SetUnhandledExceptionFilter(Crash);
    GetCurrentDirectoryA(sizeof s_userPath, s_userPath);
    TestDeleteFiles();
    TestSavedFiles();
    TestMsgList();
    TestCrewFile();
    TestPatrolLists();
    TestPatrolGrowth();
    TestDangerState();
    TestMsgListDtor();
    TestCareerList();
    TestTemplates();
    TestSerialize();
    TestHeads();
    printf("test_fixa_gameinfo: %d checks, %d failed\n", s_run, s_failed);
    return s_failed ? 1 : 0;
}
