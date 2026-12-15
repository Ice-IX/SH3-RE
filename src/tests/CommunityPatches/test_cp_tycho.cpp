// Unit tests for CommunityPatches/CPTycho.cpp (WP2: Tycho Sh3 Patch v3 constants, the GWX literal edits),
// built with the original toolchain and CP_ENABLED.  Checks: the vanilla option values equal the literals the
// hosts replaced (so the CP build without the ini draws exactly as sh3.exe), the shipped file gives GWX's
// values (INVENTORY.md "Tycho v3 and GWX", Layer 2b / 2c), and the pure helpers (paper colour, rhomb
// factor, needless element, loading-route text, screenshot format incl. the folder creation).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../../silenthunter_root/silenthunter3/src/CommunityPatches/CPTycho.h"

using namespace cp::tycho;

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_failures++; } } while (0)

static char g_dir[MAX_PATH];
static const char kFmt[] = "SH3Img@%u-%u-%u_%u.%u.%u_%u.bmp";   // MainWndProc's format

static bool Colors(const unsigned* a, const unsigned* b, int n) { return memcmp(a, b, n * sizeof(unsigned)) == 0; }
static bool Floats(const float* a, const float* b, int n) { return memcmp(a, b, n * sizeof(float)) == 0; }
static bool Ints(const int* a, const int* b, int n) { return memcmp(a, b, n * sizeof(int)) == 0; }

// The literals of sh3.exe 1.4b at each Tycho / GWX site (the second macro argument in the hosts).
static void TestVanillaEqualsLiterals()
{
    CommunityPatches::SetVanilla(g_cp);
    const CommunityPatchOptions::Tycho& t = g_cp.tycho;
    static const unsigned scaleLines[4] = { 0x11111177, 0x11111177, 0x11111133, 0x11111133 };
    static const unsigned scaleText[4] = { 0x222222ff, 0x222222ff, 0x222222ff, 0x222222ff };
    static const unsigned grid[4] = { 0x286c50ff, 0x32805a8c, 0x3c8a6450, 0x32805a8c };
    static const unsigned labels[3] = { 0x111111ff, 0x333333aa, 0x333333aa };
    static const unsigned draw[6] = { 0x881111fe, 0x881111fe, 0x881111fe, 0x881111fe, 0x881111fe, 0x33333322 };
    static const unsigned drawn[4] = { 0x55555588, 0x55555588, 0x55555588, 0x55555588 };
    static const int decimals[5] = { 1, 1, 1, 1, 0 };
    static const float marks[6] = { 8.0f, 5.0f, 5.0f, 12.0f, 8.0f, 12.0f };
    static const float reticle[7] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 1.0f };
    static const int path[6] = { 59, 690, 250, 690, 550, 690 };
    CHECK(t.mapBorderColor == 0x222222f0);
    CHECK(Colors(t.mapScaleLineColors, scaleLines, 4));
    CHECK(Colors(t.mapScaleTextColors, scaleText, 4));
    CHECK(t.equatorColor == 0xa0111177 && t.greenwichColor == 0x1111a077);
    CHECK(Colors(t.gridLineColors, grid, 4));
    CHECK(Colors(t.gridLabelColors, labels, 3));
    CHECK(Colors(t.toolDrawColors, draw, 6));
    CHECK(Colors(t.toolDrawnColors, drawn, 4));
    CHECK(t.toolHighlightColor == 0x333333dd && t.courseHighlightColor == 0x114411fe);
    CHECK(PaperColor(0) == (unsigned)-0x80 && PaperColor(1) == (unsigned)-0x80);
    CHECK(t.longLabelColor == 0xee && t.longLabelPos == 12.0f);
    CHECK(t.latLabelColor == 0xee && t.latLabelSetup == 6 && t.latLabelPos == 20.0f);
    CHECK(Ints(t.toolDecimals, decimals, 5));
    CHECK(RhombFactor() == 1.0f);
    CHECK(Floats(t.toolMarkSizes, marks, 6));
    CHECK(t.mapRenderLimit == 0x400);
    CHECK(NeedlessElementOf(t.navMapNeedlessElement, 4) == 4);
    CHECK(Floats(t.scopeReticleWidths, reticle, 7));
    CHECK(t.seaFoamMinWind == 9.0f);
    CHECK(t.upgradeNoneStringId == 0x1004);
    CHECK(Ints(g_cp.gwx.loadingPathDefault, path, 6));
    CHECK(strcmp(LoadingPathDefault("x"), "59,690, 250,690, 550,690") == 0);
    CHECK(strcmp(ScreenshotFormat(kFmt), kFmt) == 0 && ScreenshotFormat(kFmt) == kFmt);   // no folder: the literal
    unsigned colors[4] = { 0, 0, 0, 0 };
    GridLineColors(colors);
    CHECK(Colors(colors, grid, 4));
}

// The shipped dist/communitypatches.ini (GWX): Tycho's groups GWX applied, the rest vanilla.
static void TestShippedFile(const char* ini)
{
    CHECK(CommunityPatches::Load(ini, g_cp) == CommunityPatches::kLoaded);
    const CommunityPatchOptions::Tycho& t = g_cp.tycho;
    static const float reticle[7] = { 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f };
    static const int path[6] = { 59, 999, 250, 999, 550, 999 };
    CHECK(t.mapBorderColor == 0x222222f0);                          // vanilla in GWX
    CHECK(t.equatorColor == 0xbf1c1cff && t.greenwichColor == 0x1c1cbfff);
    CHECK(t.longLabelColor == 0x1c1cbfff && t.longLabelPos == 30.0f);
    CHECK(t.latLabelColor == 0xbf1c1cff && t.latLabelSetup == 9 && t.latLabelPos == 63.0f);
    CHECK(t.mapRenderLimit == 2048);
    CHECK(NeedlessElementOf(t.navMapNeedlessElement, 4) == 0);
    CHECK(Floats(t.scopeReticleWidths, reticle, 7));
    CHECK(t.seaFoamMinWind == 5.0f);
    CHECK(t.upgradeNoneStringId == 4100);
    CHECK(PaperColor(0) == 0xffffff80 && RhombFactor() == 1.0f);
    CHECK(Ints(g_cp.gwx.loadingPathDefault, path, 6));
    CHECK(strcmp(LoadingPathDefault("x"), "59,999, 250,999, 550,999") == 0);
    CHECK(strcmp(g_cp.gwx.screenshotFolder, "Screenshots\\") == 0);
}

static void TestPure()
{
    CHECK(PaperColorOf(0x80) == 0xffffff80);
    CHECK(PaperColorOf(0xa0) == 0xffffffa0);                       // Tycho's map value
    CHECK(PaperColorOf(0xff) == 0xffffffff);
    CHECK(RhombFactorOf(true) == 1.0f && RhombFactorOf(false) == 100000.0f);
    CHECK(NeedlessElementOf(true, 4) == 4 && NeedlessElementOf(false, 4) == 0);
    CHECK(StringIdOf(4200, true, 0x1004) == 4200 && StringIdOf(65000, false, 0x1004) == 0x1004);

    char buf[128];
    static const int v[6] = { 59, 690, 250, 690, 550, 690 };
    CHECK(FormatLoadingPath(v, buf, sizeof(buf)) && strcmp(buf, "59,690, 250,690, 550,690") == 0);
    static const int big[6] = { -2147483647 - 1, -2147483647 - 1, -2147483647 - 1, -2147483647 - 1,
                                -2147483647 - 1, -2147483647 - 1 };
    CHECK(FormatLoadingPath(big, buf, sizeof(buf)) && strlen(buf) == 6 * 11 + 7);
    CHECK(!FormatLoadingPath(v, buf, 24));                          // 24 characters + terminator do not fit
    CHECK(FormatLoadingPath(v, buf, 25));

    char out[256];
    CHECK(ScreenshotFormatOf("Screenshots\\", kFmt, out, sizeof(out), 53));
    CHECK(strcmp(out, "Screenshots\\SH3Img@%u-%u-%u_%u.%u.%u_%u.bmp") == 0);
    char name[128];
    sprintf(name, out, 31u, 12u, 1943u, 23u, 59u, 59u, 999u);
    CHECK(strcmp(name, "Screenshots\\SH3Img@31-12-1943_23.59.59_999.bmp") == 0);
    CHECK(!ScreenshotFormatOf("", kFmt, out, sizeof(out), 53) && strcmp(out, kFmt) == 0);
    CHECK(ScreenshotFormatOf("100%\\", kFmt, out, sizeof(out), 53) && strncmp(out, "100%%\\SH3Img@", 13) == 0);
    sprintf(name, out, 1u, 2u, 3u, 4u, 5u, 6u, 7u);
    CHECK(strcmp(name, "100%\\SH3Img@1-2-3_4.5.6_7.bmp") == 0);
    char longFolder[80];
    memset(longFolder, 'a', 75);
    longFolder[75] = 0;                                             // 75 + 53 = 128: fits exactly
    CHECK(ScreenshotFormatOf(longFolder, kFmt, out, sizeof(out), 53));
    longFolder[75] = 'a';
    longFolder[76] = 0;                                             // one more: the name could overflow
    CHECK(!ScreenshotFormatOf(longFolder, kFmt, out, sizeof(out), 53));
    sprintf(name, kFmt, 65535u, 65535u, 65535u, 65535u, 65535u, 65535u, 65535u);
    CHECK(strlen(name) + 1 == 53);                                  // the name room the exe reserves
}

// ScreenshotFormat creates the folder (nested, relative to the test's build folder, which is made the current
// directory: an absolute path there is longer than the 75 characters the exe's 128-character name buffer leaves
// for the folder in the VS2022 build folder or a worktree, and ScreenshotFormat rightly refuses it).
static void TestFolderCreation()
{
    CommunityPatches::SetVanilla(g_cp);
    char cwd[MAX_PATH];
    GetCurrentDirectoryA(sizeof(cwd), cwd);
    SetCurrentDirectoryA(g_dir);
    char base[MAX_PATH + 32], sub[MAX_PATH + 32];
    strcpy(base, "cp_tycho_shots\\");
    strcpy(sub, "cp_tycho_shots\\inner\\");
    RemoveDirectoryA(sub);
    RemoveDirectoryA(base);
    strcpy(g_cp.gwx.screenshotFolder, sub);
    const char* f = ScreenshotFormat(kFmt);
    CHECK(f != kFmt && strncmp(f, sub, strlen(sub)) == 0);
    DWORD a = GetFileAttributesA(sub);
    CHECK(a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY));
    CHECK(ScreenshotFormat(kFmt) == f);                             // existing folder: same result
    RemoveDirectoryA(sub);
    RemoveDirectoryA(base);
    strcpy(g_cp.gwx.screenshotFolder, "");
    SetCurrentDirectoryA(cwd);
}

int main(int argc, char** argv)
{
    GetModuleFileNameA(NULL, g_dir, sizeof(g_dir));
    char* sep = strrchr(g_dir, '\\');
    if (sep)
        sep[1] = 0;
    TestVanillaEqualsLiterals();
    TestShippedFile(argc > 1 ? argv[1] : "communitypatches.ini");
    TestPure();
    TestFolderCreation();
    if (g_failures)
        printf("%d failure(s)\n", g_failures);
    else
        printf("all tests passed\n");
    return g_failures ? 1 : 0;
}
