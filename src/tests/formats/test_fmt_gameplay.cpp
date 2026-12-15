// test_fmt_gameplay.cpp -- T3 list 3 (file formats): Utils.dll's realism settings, GameplaySettings.cfg (the shipped
// defaults Data/Cfg/GameplaySettings.cfg: [Easy] [Normal] [Hard] [Realistic], [RealismPercentage], [MiscSettings]; the
// player's copy <user path>/Data/Cfg/GameplaySettings.cfg: [Current], [MiscSettings]).  The real
// Utils/GameplaySettings.cpp and FileManager's CIniFile; GetUserPath is the run folder's "user".  Built by run_tests.py.
//
// Invariants:
//   * every shipped preset (SH3_GAME_DIR, else the Steam install, read only; skipped when absent): load -> save as
//     [Current] -> load: the same 17 switches; a second save is byte-identical;
//   * synthetic switches, percentages and AlwaysAutotargeting values: save -> load equal; a second save identical;
//   * Init on a first run (no player file) loads [Normal] of the defaults and writes it as the player's [Current]; on the
//     next run it loads [Current] back.
// Teeth: a player file without one switch line loads a different switch set; a changed autotargeting number differs.
// Corrupted inputs are reported (FINDING): a switch value that is not true/false, a short AlwaysAutotargeting list.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <direct.h>
#include "GameplaySettings.h"

static char *TestGetUserPath() { return (char *)"user"; }   // (not ".": the defaults are ./Data/Cfg/...)
extern "C" void *fmt_pGetUserPath = (void *)&TestGetUserPath;
struct sVirtual;
void GetFileCallback(sVirtual **cb, unsigned int *param)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}


// The load / save members are private (GameplaySettings.h): reached through member pointers taken in explicit
// template instantiations (which skip the access check), so the real functions are called under their own names.
template <class Tag, typename Tag::type M> struct Rob { friend typename Tag::type Get(Tag) { return M; } };
#define ROB(NAME, SIG) struct Tag##NAME { typedef SIG; friend type Get(Tag##NAME); }; \
    template struct Rob<Tag##NAME, &GameplaySettings::NAME>;
ROB(LoadSettings, void (GameplaySettings::*type)(char const *, char const *))
ROB(SaveSettings, void (GameplaySettings::*type)(char const *, char const *))
ROB(LoadSettingsPercentages, void (GameplaySettings::*type)())
ROB(SaveSettingsPercentages, void (GameplaySettings::*type)())
ROB(LoadMiscSettings, void (GameplaySettings::*type)())
ROB(SaveMiscSettings, void (GameplaySettings::*type)())
static void LoadSettings(GameplaySettings *g, const char *s, const char *f) { (g->*Get(TagLoadSettings()))(s, f); }
static void SaveSettings(GameplaySettings *g, const char *s, const char *f) { (g->*Get(TagSaveSettings()))(s, f); }
static void LoadPercent(GameplaySettings *g) { (g->*Get(TagLoadSettingsPercentages()))(); }
static void SavePercent(GameplaySettings *g) { (g->*Get(TagSaveSettingsPercentages()))(); }
static void LoadMisc(GameplaySettings *g) { (g->*Get(TagLoadMiscSettings()))(); }
static void SaveMisc(GameplaySettings *g) { (g->*Get(TagSaveMiscSettings()))(); }

static int g_fail, g_findings;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static const char *USER = "user/Data/Cfg/GameplaySettings.cfg";
static const char *DEF = "Data/Cfg/GameplaySettings.cfg";   // (the run folder's: the defaults the test writes)

static unsigned g_seed = 99;
static unsigned Rand() { g_seed = g_seed * 1103515245 + 12345; return g_seed >> 8; }

static long ReadAll(const char *path, char *buf, long cap)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    long n = (long)fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
}

static bool SameFile(const char *a, const char *b)
{
    static char x[65536], y[65536];
    long n = ReadAll(a, x, sizeof x), m = ReadAll(b, y, sizeof y);
    return n >= 0 && n == m && memcmp(x, y, n) == 0;
}

static void CopyFile2(const char *from, const char *to)
{
    static char x[65536];
    long n = ReadAll(from, x, sizeof x);
    FILE *f = fopen(to, "wb");
    if (f) {
        if (n > 0) fwrite(x, 1, n, f);
        fclose(f);
    }
}

static void Shipped()
{
    const char *env = getenv("SH3_GAME_DIR");
    char path[MAX_PATH];
    _snprintf(path, sizeof path, "%s\\data\\Cfg\\GameplaySettings.cfg",
              env && *env ? env : "E:\\SteamLibrary\\steamapps\\common\\Silent Hunter 3");
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        printf("shipped GameplaySettings.cfg: SKIP (absent)\n");
        return;
    }
    static const char *secs[] = { "Easy", "Normal", "Hard", "Realistic" };
    int distinct = 0, prev[17] = { -1 };
    for (int s = 0; s < 4; s++) {
        GameplaySettings *a = new GameplaySettings(), *b = new GameplaySettings();
        memset(a->m_bSwitch, 0x55, sizeof a->m_bSwitch);
        LoadSettings(a, secs[s], path);
        DeleteFileA("p1.cfg");
        DeleteFileA("p2.cfg");
        SaveSettings(a, "Current", "p1.cfg");
        LoadSettings(b, "Current", "p1.cfg");
        CHECK(memcmp(a->m_bSwitch, b->m_bSwitch, sizeof a->m_bSwitch) == 0);
        SaveSettings(b, "Current", "p2.cfg");
        CHECK(SameFile("p1.cfg", "p2.cfg"));
        int on = 0;
        for (int i = 0; i < 17; i++) {
            CHECK(a->m_bSwitch[i] == 0 || a->m_bSwitch[i] == 1);
            on += a->m_bSwitch[i];
        }
        distinct += memcmp(prev, a->m_bSwitch, sizeof prev) != 0;
        memcpy(prev, a->m_bSwitch, sizeof prev);
        printf("shipped [%s]: %d of 17 switches on; round trip ok\n", secs[s], on);
        // (no delete: the destructor saves into the player's file; the objects are left)
    }
    CHECK(distinct == 4);
    // the shipped percentages: read from the game folder (the current folder there for the load only: it reads,
    // never writes), then save -> load through the run folder's defaults
    char run[MAX_PATH], gdir[MAX_PATH];
    GetCurrentDirectoryA(sizeof run, run);
    _snprintf(gdir, sizeof gdir, "%s", env && *env ? env : "E:\\SteamLibrary\\steamapps\\common\\Silent Hunter 3");
    GameplaySettings *a = new GameplaySettings(), *b = new GameplaySettings();
    if (SetCurrentDirectoryA(gdir)) {
        LoadPercent(a);
        SetCurrentDirectoryA(run);
    }
    int sum = 0;
    for (int i = 0; i < 17; i++)
        sum += a->m_nPercent[i];
    printf("shipped [RealismPercentage]: the weights add up to %d\n", sum);
    CHECK(sum > 0);
    DeleteFileA(DEF);
    SavePercent(a);
    LoadPercent(b);
    CHECK(memcmp(a->m_nPercent, b->m_nPercent, sizeof a->m_nPercent) == 0);
    DeleteFileA(DEF);
}

static void Synthetic()
{
    for (int pass = 0; pass < 20; pass++) {
        GameplaySettings *a = new GameplaySettings(), *b = new GameplaySettings();
        for (int i = 0; i < 17; i++) {
            a->m_bSwitch[i] = Rand() & 1;
            a->m_nPercent[i] = (int)(Rand() % 200001) - 100000;
        }
        for (int i = 0; i < 5; i++)
            a->m_nAutoTargeting[i] = (int)(Rand() % 2000001) - 1000000;
        DeleteFileA(USER);
        DeleteFileA(DEF);
        SaveSettings(a, "Current", USER);
        SaveMisc(a);
        SavePercent(a);
        LoadSettings(b, "Current", USER);
        LoadMisc(b);
        LoadPercent(b);
        CHECK(memcmp(a->m_bSwitch, b->m_bSwitch, sizeof a->m_bSwitch) == 0);
        CHECK(memcmp(a->m_nPercent, b->m_nPercent, sizeof a->m_nPercent) == 0);
        CHECK(memcmp(a->m_nAutoTargeting, b->m_nAutoTargeting, sizeof a->m_nAutoTargeting) == 0);
        CopyFile2(USER, "u1.cfg");
        SaveSettings(b, "Current", USER);
        SaveMisc(b);
        CHECK(SameFile(USER, "u1.cfg"));
        // GetCurrentRealismPercentage: the weights of the switches that are on
        int sum = 0;
        for (int i = 0; i < 17; i++)
            if (a->m_bSwitch[i])
                sum += a->m_nPercent[i];
        CHECK(b->GetCurrentRealismPercentage() == sum);
        if (pass == 0) {
            // teeth 1: a player file without the first switch that is on
            int k = 0;
            while (k < 17 && !a->m_bSwitch[k])
                k++;
            static char buf[65536];
            long n = ReadAll("u1.cfg", buf, sizeof buf);
            char *p = strstr(buf, "LimitedBatteries=");
            static const char *names[] = { "LimitedBatteries=", "LimitedCompressedAir=", "LimitedO2=" };
            p = k < 3 ? strstr(buf, names[k]) : 0;
            if (!p) {
                // (the seed puts one of the first three on; otherwise use the file as it is and flip a value)
                p = strstr(buf, "=true");
                CHECK(p != 0);
            }
            char *e = strchr(p, '\n');
            FILE *f = fopen("t.cfg", "wb");
            fwrite(buf, 1, p - buf, f);
            if (e) fwrite(e + 1, 1, buf + n - e - 1, f);
            fclose(f);
            GameplaySettings *t = new GameplaySettings();
            LoadSettings(t, "Current", "t.cfg");
            CHECK(memcmp(t->m_bSwitch, a->m_bSwitch, sizeof a->m_bSwitch) != 0);
            // teeth 2: one autotargeting number changed
            p = strstr(buf, "AlwaysAutotargeting=");
            CHECK(p != 0);
            if (p) {
                p += strlen("AlwaysAutotargeting=");
                *p = *p == '1' ? '2' : '1';
                f = fopen(USER, "wb");
                fwrite(buf, 1, n, f);
                fclose(f);
                LoadMisc(t);
                CHECK(memcmp(t->m_nAutoTargeting, a->m_nAutoTargeting, sizeof a->m_nAutoTargeting) != 0);
            }
            printf("teeth: a missing switch line and a changed autotargeting number are seen\n");
        }
    }
}

static void InitFirstRun()
{
    // defaults: [Normal] with switch 3 on only; [RealismPercentage] weights 1..17
    FILE *f = fopen(DEF, "wb");
    fputs("[Normal]\nLimitedFuel=true\n[RealismPercentage]\n", f);
    static const char *sw[17] = { "LimitedBatteries", "LimitedCompressedAir", "LimitedO2", "LimitedFuel",
        "RealisticVulnerability", "RealisticRepairTime", "RealisticShipSinkingTime", "ManualTargetingSystem",
        "NoMapUpdate", "RealisticSensors", "DudTorpedoes", "RealisticReload", "NoEventCamera", "NoExternalView",
        "NoStabilizeView", "NoNoiseMeter", "NoWeaponOfficerAssist" };
    for (int i = 0; i < 17; i++)
        fprintf(f, "%sRealismPercentage=%d\n", sw[i], i + 1);
    fputs("[MiscSettings]\nAlwaysAutotargeting=1,2,3,4,5\n", f);
    fclose(f);
    DeleteFileA(USER);
    GameplaySettings *a = new GameplaySettings();
    a->Init();
    CHECK(a->m_bSwitch[3] == 1 && a->m_bSwitch[0] == 0);
    CHECK(a->m_nPercent[16] == 17);
    CHECK(a->GetCurrentRealismPercentage() == 4);
    CHECK(GetFileAttributesA(USER) != INVALID_FILE_ATTRIBUTES);     // written as the player's [Current]
    GameplaySettings *b = new GameplaySettings();
    b->Init();                                                       // next run: [Current] and the misc defaults
    CHECK(memcmp(a->m_bSwitch, b->m_bSwitch, sizeof a->m_bSwitch) == 0);
    CHECK(b->m_nAutoTargeting[0] == 1 && b->m_nAutoTargeting[4] == 5);
}

static void Corrupted()
{
    FILE *f = fopen(USER, "wb");
    fputs("[Current]\nLimitedBatteries=yes\nLimitedO2=1\n[MiscSettings]\nAlwaysAutotargeting=7,8\n", f);
    fclose(f);
    GameplaySettings *a = new GameplaySettings();
    LoadSettings(a, "Current", USER);
    if (!a->m_bSwitch[0] && !a->m_bSwitch[2]) {
        g_findings++;
        printf("FINDING: a switch value other than true/false (\"yes\", \"1\") loads as off, without a warning\n");
    }
    LoadMisc(a);
    if (a->m_nAutoTargeting[0] == 7 && a->m_nAutoTargeting[1] == 8 && a->m_nAutoTargeting[2] == 0) {
        g_findings++;
        printf("FINDING: a short AlwaysAutotargeting list (\"7,8\") fills the missing numbers with 0, without a "
               "warning (not from the defaults)\n");
    }
}

int main()
{
    _mkdir("Data");
    _mkdir("Data/Cfg");
    _mkdir("user");
    _mkdir("user/Data");
    _mkdir("user/Data/Cfg");
    Shipped();
    Synthetic();
    InitFirstRun();
    Corrupted();
    printf("fmt_gameplay: %d failure(s), %d finding(s)\n", g_fail, g_findings);
    fflush(stdout);
    // (the static instance's destructor saves into the run folder's player file at exit)
    return g_fail ? 1 : 0;
}
