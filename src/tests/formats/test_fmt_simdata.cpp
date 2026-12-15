// test_fmt_simdata.cpp -- T3 list 3 (file formats): SimData.dll's unit database, the shipped .cfg files it reads at
// start-up and its own writer for them (the mission editor's): CSimData::Deserialize (SIMDATA 0x100145e0: DefSide.cfg,
// CargoDef.cfg, the platforms Data\{Sea,Submarine,Air,Land}\<X>\<X>.cfg with their .eqp / .sns, the roster
// Data\Roster\<Country>\<kind>\<Class>.cfg) and CSimData::Serialize (0x10013b10).  Built by run_tests.py with the
// real SimData TUs, MessageNet's ID manager and FileManager's CIniFile.
//
// Invariant (the game folder is SH3_GAME_DIR, else the Steam install; read only; skipped when absent):
//   load the shipped database -> save into w1 -> load w1 -> save into w2: every file of w1 and w2 byte-identical, and
//   the same files (what the reader keeps, the writer reproduces; the reader reads back what the writer wrote).
// Teeth: the tree comparison sees one appended line; a platform without its MaxSpeed line, loaded from w1 and saved
// into w3, comes out different.
// Safety: every save runs with the current folder inside this program's run folder (checked before each Serialize).
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FM_USE_INIFILE
#include "../FileManager/FileManager.h"
#include "TVector.h"
#include "SimData.h"

static int g_fail, g_findings;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// FileManager.cpp's progress callback, which CIniFile::CreateIniData asks for (none)
struct sVirtual;
void GetFileCallback(sVirtual **cb, unsigned int *param)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}

static char g_run[MAX_PATH];
static bool g_skipReported, g_lostReported;

// CSea::Save and CLand::Save (one function in 1.4b, SIMDATA 0x1000dc50) loop over the air groups with the loadout
// count: a sea or land unit with more loadouts than air groups reads past the list (the writer crashes on the first,
// Data\Sea\NATF).  Such units are left out of the saves (the same ones each time, so the comparison still holds).
static bool SkipsSea(CPlatform *p, int list)
{
    if (list == 0)
        return ((CSea *)p)->m_loadouts.size() > ((CSea *)p)->m_airGroups.size();
    if (list == 3)
        return ((CLand *)p)->m_loadouts.size() > ((CLand *)p)->m_airGroups.size();
    return false;
}

// the folders below the game's Data the writer saves into, created empty under `root`\Data
static void MirrorDirs(const char *src, const char *dst)
{
    CreateDirectoryA(dst, 0);
    char pat[MAX_PATH];
    _snprintf(pat, sizeof pat, "%s\\*", src);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.')
            continue;
        char s[MAX_PATH], d[MAX_PATH];
        _snprintf(s, sizeof s, "%s\\%s", src, fd.cFileName);
        _snprintf(d, sizeof d, "%s\\%s", dst, fd.cFileName);
        MirrorDirs(s, d);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

static void SaveInto(CSimData *sim, const char *game, const char *sub)
{
    char root[MAX_PATH], data[MAX_PATH], gdata[MAX_PATH];
    _snprintf(root, sizeof root, "%s\\%s", g_run, sub);
    CreateDirectoryA(root, 0);
    _snprintf(data, sizeof data, "%s\\Data", root);
    CreateDirectoryA(data, 0);
    static const char *kinds[] = { "Roster", "Sea", "Submarine", "Air", "Land", "Ordnance" };
    for (int i = 0; i < 6; i++) {
        char s[MAX_PATH], d[MAX_PATH];
        _snprintf(s, sizeof s, "%s\\data\\%s", game, kinds[i]);
        _snprintf(d, sizeof d, "%s\\%s", data, kinds[i]);
        MirrorDirs(s, d);
    }
    (void)gdata;
    SetCurrentDirectoryA(root);
    char cur[MAX_PATH];
    GetCurrentDirectoryA(sizeof cur, cur);
    if (_strnicmp(cur, g_run, strlen(g_run)) != 0) {          // never write anywhere else (the game folder above all)
        printf("FAIL: the current folder %s is not inside the run folder; no save\n", cur);
        exit(1);
    }
    // CSimData::Serialize (0x10013b10), its four calls; the platforms through CPlatformsLibrary::SavePlatforms' own
    // loop (0x1000ea50: per platform an ini of its file, Empty, Save, SaveFile), except the sea and land units
    // CSea::Save would crash on (see SkipsSea)
    sim->m_sides.Save();
    sim->m_cargo.Save();
    sim->m_roster.Save();
    TVector<void *> *ls[5] = { &sim->m_platforms.m_sea, &sim->m_platforms.m_submarines, &sim->m_platforms.m_air,
                               &sim->m_platforms.m_land, &sim->m_platforms.m_ordnance };
    int skipped = 0, lost = 0;
    for (int L = 0; L < 5; L++)
        for (int i = 0; i < ls[L]->size(); i++) {
            CPlatform *p = (CPlatform *)(*ls[L])[i];
            if (SkipsSea(p, L)) {
                skipped++;
                continue;
            }
            if (L == 0 || L == 3) {
                TVector<void *> &lo = L == 0 ? ((CSea *)p)->m_loadouts : ((CLand *)p)->m_loadouts;
                TVector<void *> &ag = L == 0 ? ((CSea *)p)->m_airGroups : ((CLand *)p)->m_airGroups;
                if (lo.size() < ag.size())
                    lost++;
            }
            char file[512];
            sprintf(file, "%s.cfg", p->m_szFile);
            CIniFile ini(file, false);
            ini.Empty();
            p->Save(&ini, "Unit");
            ini.SaveFile(true);
        }
    if (skipped && !g_skipReported) {
        g_skipReported = true;
        g_findings++;
        printf("FINDING: CSea::Save / CLand::Save (SIMDATA 0x1000dc50, 1.4b: count [+0x4c] = the loadouts, index [+0x70] = "
               "the air groups) read past the air-group list: %d shipped sea / land unit(s) with more loadouts than air "
               "groups would crash the writer (editor-only: sh3.exe never calls CSimData::Serialize); skipped here\n",
               skipped);
    }
    if (lost && !g_lostReported) {
        g_lostReported = true;
        g_findings++;
        printf("FINDING: the same loop saves only as many air groups as loadouts: %d shipped sea / land unit(s) with "
               "more air groups than loadouts lose the rest in a save\n", lost);
    }
    SetCurrentDirectoryA(g_run);
}

static CSimData *LoadFrom(const char *dir)
{
    CSimData *sim = new CSimData();
    if (!SetCurrentDirectoryA(dir))
        return 0;
    sim->Deserialize();
    SetCurrentDirectoryA(g_run);
    return sim;
}

// compares two trees file by file; returns the number of files, counts the differences
static int g_diffs;
static int CompareTrees(const char *a, const char *b, bool quiet)
{
    int n = 0;
    char pat[MAX_PATH];
    _snprintf(pat, sizeof pat, "%s\\*", a);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    do {
        if (fd.cFileName[0] == '.')
            continue;
        char pa[MAX_PATH], pb[MAX_PATH];
        _snprintf(pa, sizeof pa, "%s\\%s", a, fd.cFileName);
        _snprintf(pb, sizeof pb, "%s\\%s", b, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            n += CompareTrees(pa, pb, quiet);
            continue;
        }
        n++;
        FILE *fa = fopen(pa, "rb"), *fb = fopen(pb, "rb");
        bool same = fa && fb;
        while (same) {
            int ca = fgetc(fa), cb = fgetc(fb);
            if (ca != cb)
                same = false;
            if (ca == EOF || cb == EOF)
                break;
        }
        if (fa) fclose(fa);
        if (fb) fclose(fb);
        if (!same) {
            g_diffs++;
            if (!quiet && g_diffs <= 5)
                printf("  differs: %s\n", pb);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return n;
}

static bool FindFileWith(const char *dir, const char *key, char *out)
{
    char pat[MAX_PATH];
    _snprintf(pat, sizeof pat, "%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    bool found = false;
    do {
        if (fd.cFileName[0] == '.')
            continue;
        char p[MAX_PATH];
        _snprintf(p, sizeof p, "%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            found = FindFileWith(p, key, out);
        else {
            FILE *f = fopen(p, "rb");
            static char buf[1 << 16];
            size_t n = f ? fread(buf, 1, sizeof buf - 1, f) : 0;
            if (f) fclose(f);
            buf[n] = 0;
            if (strstr(buf, key)) {
                strcpy(out, p);
                found = true;
            }
        }
    } while (!found && FindNextFileA(h, &fd));
    FindClose(h);
    return found;
}

int main()
{
    const char *env = getenv("SH3_GAME_DIR");
    char game[MAX_PATH], gdata[MAX_PATH];
    _snprintf(game, sizeof game, "%s", env && *env ? env : "E:\\SteamLibrary\\steamapps\\common\\Silent Hunter 3");
    _snprintf(gdata, sizeof gdata, "%s\\data\\Roster", game);
    if (GetFileAttributesA(gdata) == INVALID_FILE_ATTRIBUTES) {
        printf("fmt_simdata: SKIP: no %s\n", gdata);
        return 0;
    }
    GetCurrentDirectoryA(sizeof g_run, g_run);
    char w1[MAX_PATH], w2[MAX_PATH], w3[MAX_PATH];
    _snprintf(w1, sizeof w1, "%s\\w1", g_run);
    _snprintf(w2, sizeof w2, "%s\\w2", g_run);
    _snprintf(w3, sizeof w3, "%s\\w3", g_run);

    setvbuf(stdout, 0, _IONBF, 0);
    CSimData *sim = LoadFrom(game);
    CHECK(sim != 0);
    if (!sim)
        return 1;
    SaveInto(sim, game, "w1");
    sim = LoadFrom(w1);
    SaveInto(sim, game, "w2");
    g_diffs = 0;
    int n1 = CompareTrees(w1, w2, false);
    int d12 = g_diffs;
    g_diffs = 0;
    int n2 = CompareTrees(w2, w1, true);
    printf("fmt_simdata: %d file(s) saved from the shipped database, %d saved again from them; %d differ\n", n1, n2,
           d12 + g_diffs);
    CHECK(n1 > 100);
    CHECK(n1 == n2 && d12 == 0 && g_diffs == 0);

    // teeth 1: the comparison sees an appended line
    char any[MAX_PATH];
    if (FindFileWith(w2, "MaxSpeed=", any)) {
        FILE *f = fopen(any, "ab");
        fputs("Teeth=1\n", f);
        fclose(f);
        g_diffs = 0;
        CompareTrees(w1, w2, true);
        CHECK(g_diffs == 1);
    } else
        CHECK(!"no platform file with MaxSpeed in w2");
    // teeth 2: a platform without its MaxSpeed line, loaded and saved again, differs
    char plat[MAX_PATH];
    if (FindFileWith(w1, "MaxSpeed=", plat)) {
        FILE *f = fopen(plat, "rb");
        static char buf[1 << 16];
        size_t n = fread(buf, 1, sizeof buf - 1, f);
        fclose(f);
        buf[n] = 0;
        char *k = strstr(buf, "MaxSpeed="), *e = strchr(k, '\n');
        f = fopen(plat, "wb");
        fwrite(buf, 1, k - buf, f);
        if (e)
            fputs(e + 1, f);
        fclose(f);
        sim = LoadFrom(w1);
        SaveInto(sim, game, "w3");
        g_diffs = 0;
        CompareTrees(w1, w3, true);
        printf("teeth: a platform without MaxSpeed (%s): %d file(s) differ after load-save\n", plat, g_diffs);
        CHECK(g_diffs >= 1);
    } else
        CHECK(!"no platform file with MaxSpeed in w1");
    printf("fmt_simdata: %d failure(s), %d finding(s)\n", g_fail, g_findings);
    return g_fail ? 1 : 0;
}
