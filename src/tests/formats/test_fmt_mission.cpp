// test_fmt_mission.cpp -- T3 list 3 (file formats): SimData.dll's mission file (.mis: the campaign layers
// Campaign_SCR/RND/LND.mis, the single and multiplayer missions, the menu's patrol patterns), read by CMission::
// Deserialize (SIMDATA 0x10006ff0) and written by CMission::Serialize (0x100063e0, the mission editor's writer).
// Built by run_tests.py with the real SimData TUs (CSimData loads the unit database from the game folder first: the
// reader looks units up in it), MessageNet's ID manager and FileManager's CIniFile (plain C runtime only: no std::).
//
// Invariants, on every shipped .mis (SH3_GAME_DIR, else the Steam install; skipped when absent):
//   * load -> save -> load -> save: the two saved files are byte-identical (what the reader keeps, the writer
//     reproduces, and reading it back keeps the same);
//   * loading the same file twice and saving both gives identical bytes (the reader is deterministic).
//   * each layer of the editor's writer (SerializeLayer 1-4): load -> layer save -> load -> layer save identical.
// Teeth: the comparison must see a dropped unit: the first saved file with its first "[Unit 1]"'s Class line removed
// loads and saves to different bytes.
// Corrupted inputs (TEST_DECISIONS item 12, [Stability] CheckBrokenFiles): a cut file, random bytes, a missing file.
// 1.4b (the plain build; the stab build with the switch or Enabled off) loads each without an error: Deserialize
// returns true, the cut file's first half is taken.  With the fix (fmt_mission_stab) each is refused: Deserialize
// returns false, nothing of the file is taken (the mission is the one a missing file gives: header defaults, no
// units), and SH3Stability.log has a line naming the file.  Every shipped .mis loads with the fix and writes no line.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TVector.h"
#include "SimData.h"
#include "fmt_stab.h"

static int g_fail, g_findings, g_files;

// FileManager.cpp's progress callback, which CIniFile::CreateIniData asks for (none)
struct sVirtual;
void GetFileCallback(sVirtual **cb, unsigned int *param)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}

struct Buf {
    char *p;
    unsigned n;
    Buf() : p(0), n(0) {}
    ~Buf() { free(p); }
    bool operator==(const Buf &o) const { return n == o.n && (!n || memcmp(p, o.p, n) == 0); }
private:
    Buf(const Buf &);
    void operator=(const Buf &);
};

static void ReadAll(const char *path, Buf &b)
{
    free(b.p);
    b.p = 0;
    b.n = 0;
    FILE *f = fopen(path, "rb");
    if (!f)
        return;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    b.p = (char *)malloc(n + 1);
    b.n = (unsigned)fread(b.p, 1, n, f);
    b.p[b.n] = 0;
    fclose(f);
}

static void WriteAll(const char *path, const char *p, unsigned n)
{
    FILE *f = fopen(path, "wb");
    if (f) {
        fwrite(p, 1, n, f);
        fclose(f);
    }
}

// load `in`, save to `out`, read the saved bytes into `b`
static void LoadSave(const char *in, const char *out, Buf &b)
{
    CMission *m = new CMission();
    m->Deserialize(in);
    m->Serialize(out);
    delete m;
    ReadAll(out, b);
}

// one layer of the editor's writer (CMission::SerializeLayer, SIMDATA 0x10006450 / SaveLayer 0x1000b000: 1 random
// groups, 2 units / groups / notes / zones / objectives / triggers / events / ordnance, 3 map notes, 4 ordnance groups
// and units): load -> layer save -> load -> the same layer save, byte-identical
static int g_layers;
static void LayerRoundTrip(const char *path)
{
    for (int layer = 1; layer <= 4; layer++) {
        CMission *m = new CMission();
        m->Deserialize(path);
        m->SerializeLayer("l1.mis", (EEditedLayer)layer);
        delete m;
        m = new CMission();
        m->Deserialize("l1.mis");
        m->SerializeLayer("l2.mis", (EEditedLayer)layer);
        delete m;
        Buf a, b;
        ReadAll("l1.mis", a);
        ReadAll("l2.mis", b);
        g_layers++;
        if (!a.n || !(a == b)) {
            g_fail++;
            printf("FAIL %s: layer %d load-save-load-save differs (%u / %u bytes)\n", path, layer, a.n, b.n);
        }
    }
}

static char g_files_list[256][MAX_PATH];
static int g_nList;

static void Walk(const char *dir)
{
    char pat[MAX_PATH];
    _snprintf(pat, sizeof pat, "%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        const char *n = fd.cFileName;
        if (!strcmp(n, ".") || !strcmp(n, ".."))
            continue;
        char full[MAX_PATH];
        _snprintf(full, sizeof full, "%s\\%s", dir, n);
        size_t l = strlen(n);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            Walk(full);
        else if (l > 4 && _stricmp(n + l - 4, ".mis") == 0 && g_nList < 256)
            strcpy(g_files_list[g_nList++], full);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

static void RoundTrip(const char *path, bool teeth)
{
    g_files++;
    Buf a, b, c;
    LoadSave(path, "a.mis", a);
    LoadSave("a.mis", "b.mis", b);
    LoadSave(path, "c.mis", c);
    if (!a.n) {
        g_fail++;
        printf("FAIL %s: nothing saved\n", path);
        return;
    }
    if (!(a == b)) {
        g_fail++;
        unsigned i = 0;
        while (i < a.n && i < b.n && a.p[i] == b.p[i])
            i++;
        printf("FAIL %s: load-save-load-save differs at byte %u of %u / %u: ...%.60s...\n", path, i, a.n, b.n,
               a.p + (i > 30 ? i - 30 : 0));
    }
    if (!(a == c)) {
        g_fail++;
        printf("FAIL %s: two loads of the same file save differently\n", path);
    }
    if (teeth) {
        char *u = strstr(a.p, "[Unit 1]");
        char *k = u ? strstr(u, "Class=") : 0;
        if (!k) {
            g_fail++;
            printf("FAIL teeth: no [Unit 1] Class in %s\n", path);
            return;
        }
        char *e = strchr(k, '\n');
        e = e ? e + 1 : a.p + a.n;
        FILE *f = fopen("t.mis", "wb");
        fwrite(a.p, 1, k - a.p, f);
        fwrite(e, 1, a.p + a.n - e, f);
        fclose(f);
        Buf d;
        LoadSave("t.mis", "d.mis", d);
        if (d == a) {
            g_fail++;
            printf("FAIL teeth: a unit without its Class saves like the original\n");
        } else
            printf("teeth: a unit without its Class is seen (%s)\n", path);
    }
}

#define CHECKF(c) do { if (!(c)) { g_fail++; printf("FAIL %s:%d (%s): %s\n", __FILE__, __LINE__, FmtMode(), #c); } } while (0)

// load `in` into a new mission, save it to `out`; returns Deserialize's result
static bool LoadSaveOk(const char *in, const char *out, Buf &b)
{
    CMission *m = new CMission();
    bool ok = m->Deserialize(in);
    m->Serialize(out);
    delete m;
    ReadAll(out, b);
    return ok;
}

static void Corrupted(const char *path)
{
    bool fixed = FmtFixed();
    Buf a, s, none;
    ReadAll(path, a);
    FmtLogClear();
    // the mission a missing file gives (1.4b and fixed: header defaults, no objects), saved
    bool okNone = LoadSaveOk("no_such_file.mis", "none_saved.mis", none);
    CHECKF(okNone == !fixed);
    CHECKF(FmtLogLines("no_such_file.mis") == (fixed ? 1 : 0));
    // a file cut in half (a partial write)
    WriteAll("cut.mis", a.p, a.n / 2);
    bool ok = LoadSaveOk("cut.mis", "cut_saved.mis", s);
    if (fixed) {
        CHECKF(!ok);
        CHECKF(s == none);                  // nothing of the cut file taken
        CHECKF(FmtLogLines("cut.mis") == 1);
    } else {
        CHECKF(ok && s.n && !(s == none));  // 1.4b: the first half is taken, no report
        CHECKF(FmtLogLines(0) == 0);
        printf("1.4b: %s cut in half loads without an error (Deserialize true; %u bytes saved back, from %u)\n", path,
               s.n, a.n);
    }
    // random bytes
    static char r[4096];
    unsigned x = 12345;
    for (unsigned i = 0; i < sizeof r; i++)
        r[i] = (char)((x = x * 1103515245 + 12345) >> 16);
    WriteAll("random.mis", r, sizeof r);
    ok = LoadSaveOk("random.mis", "random_saved.mis", s);
    CHECKF(ok == !fixed);
    CHECKF(s == none);
    CHECKF(FmtLogLines("random.mis") == (fixed ? 1 : 0));
    if (!fixed)
        printf("1.4b: 4096 random bytes and a missing .mis load as an empty mission without an error\n");
    // teeth of the check: the first half of the shipped file plus its own [EditorParams] tail loads again
    {
        const char *ep = strstr(a.p, "[EditorParams]");
        CHECKF(ep != 0);
        if (ep) {
            FILE *f = fopen("cut_ep.mis", "wb");
            fwrite(a.p, 1, a.n / 2, f);
            fputs("\r\n", f);
            fwrite(ep, 1, a.p + a.n - ep, f);
            fclose(f);
            ok = LoadSaveOk("cut_ep.mis", "cut_ep_saved.mis", s);
            CHECKF(ok && !(s == none));
            CHECKF(FmtLogLines("cut_ep.mis") == 0);
        }
    }
    if (fixed)
        FmtLogPrint();
}

int main()
{
    int parent = FmtStabMain();
    if (parent >= 0)
        return parent;
    printf("fmt_mission: %s\n", FmtMode());
    FmtLogClear();
    const char *env = getenv("SH3_GAME_DIR");
    char data[MAX_PATH];
    _snprintf(data, sizeof data, "%s\\data", env && *env ? env : "E:\\SteamLibrary\\steamapps\\common\\Silent Hunter 3");
    Walk(data);
    if (!g_nList) {
        printf("fmt_mission: SKIP: no .mis under %s\n", data);
        return 0;
    }
    // the unit database the mission's reader looks units up in (sides, roster, platforms): SimData's start-up load,
    // from the game folder (read only; the current folder goes back to the run folder before anything is written)
    char run[MAX_PATH];
    GetCurrentDirectoryA(sizeof run, run);
    CSimData *sim = new CSimData();
    if (!SetCurrentDirectoryA(data) || !SetCurrentDirectoryA("..")) {
        printf("fmt_mission: SKIP: cannot enter %s\n", data);
        return 0;
    }
    sim->Deserialize();
    SetCurrentDirectoryA(run);
    for (int i = 0; i < g_nList; i++) {
        RoundTrip(g_files_list[i], i == 0);
        LayerRoundTrip(g_files_list[i]);
    }
    // teeth for the layers: the campaign file has units, layer 1 (random groups) leaves them out, so a layer-1 save
    // differs from the full one
    {
        CMission *m = new CMission();
        m->Deserialize(g_files_list[0]);
        m->SerializeLayer("l1.mis", (EEditedLayer)1);
        m->Serialize("full.mis");
        delete m;
        Buf a, b;
        ReadAll("l1.mis", a);
        ReadAll("full.mis", b);
        if (a == b) {
            g_fail++;
            printf("FAIL teeth: the layer-1 save equals the full save\n");
        } else
            printf("teeth: the layer-1 save (%u bytes) differs from the full save (%u bytes)\n", a.n, b.n);
    }
    // no false alarm: every shipped .mis (and every file the round trips wrote) loaded without a log line
    CHECKF(FmtLogLines(0) == 0);
    Corrupted(g_files_list[0]);
    printf("fmt_mission: %d shipped .mis file(s), %d layer round trip(s), %d failure(s), %d finding(s)\n", g_files,
           g_layers, g_fail, g_findings);
    return g_fail ? 1 : 0;
}
