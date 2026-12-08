// CPTycho.cpp -- Tycho Sh3 Patch v3 constants and the GWX literal edits (work package WP2,
// docs/community-patches/PLAN.md section 2, WP2.md).  No cross-package hooks: WP2's features read
// g_cp.tycho / g_cp.gwx in WP2's own files through the macros of CPTycho.h.
//
// Credit: Tycho (Sh3 Patch v3: map colours / label positions / tool digits and sizes / render limit /
// scope reticle / sea foam / upgrade-page string), the GWX team (their Tycho selection, the screenshot
// folder, the hidden loading-screen route).  Re-implemented from the documented constants (INVENTORY.md
// "Tycho v3 and GWX"); no patch bytes are copied.
//
// Created by WP3 as an empty TU; owned and filled in by WP2.
#ifdef CP_ENABLED
#include <stdio.h>
#include <string.h>
#include <direct.h>
#include "CPTycho.h"

namespace cp
{
namespace tycho
{

// Tycho: "map paper" opacity.  The nav / attack map views' terrain layer is drawn with the colour
// 0xffffff80 (`push -0x80`); Tycho's map edits the low byte (alpha) to 0xa0.
unsigned PaperColorOf(int alpha)
{
    return 0xffffff00u | ((unsigned)alpha & 0xffu);
}

unsigned PaperColor(int view)
{
    return PaperColorOf(g_cp.tycho.mapPaperOpacity[view ? 1 : 0]);
}

// Tycho: "ruler without scale rhombs".  CMapRuler::Draw steps along the line by (dx, dy) * (1.0 / d) *
// (size * scale); Tycho points the 1.0 at a constant 100000.0, so the first step lies far beyond the end of
// the line and no rhomb (nor its distance label) is drawn.  The final distance label stays.
float RhombFactorOf(bool rhombs)
{
    return rhombs ? 1.0f : CP_TYCHO_NO_RHOMB_FACTOR;
}

float RhombFactor()
{
    return RhombFactorOf(g_cp.tycho.rulerRhombs);
}

// Tycho (2048 group): "needless graphic element" of the nav map page, the 4 passed to
// BeginDrawPrimitive for the map background strip becomes 0.
int NeedlessElementOf(bool shown, int vanilla)
{
    return shown ? vanilla : 0;
}

// Tycho: upgrade-page "none" string id (UpgradeNoneStringId).  Not a patch bug: a guard against an ini value
// the language's menu file does not have (GetString returns NULL past the file's last id).
int StringIdOf(int id, bool exists, int vanilla)
{
    return exists ? id : vanilla;
}

// Tycho: Kriegsmarine grid line colours.  sh3.exe keeps them in g_MapGrid (a statically initialised
// table, written by nothing else but CMapGrid::Draw's bitmap-export branch, which restores them); the CP
// build writes the options into the table at each CMapGrid::Draw, which gives the same colours.
void GridLineColors(unsigned int* colors)
{
    for (int i = 0; i < 4; i++)
        colors[i] = g_cp.tycho.gridLineColors[i];
}

// GWX: the loading screen's default animated route (used when a mission's media.cfg has no [Loading]
// Path).  sh3.exe: "59,690, 250,690, 550,690"; GWX moved the three y values to 999 (the bottom of its 1080-high screen).
bool FormatLoadingPath(const int xy[6], char* out, int size)
{
    char buf[128];
    int n = sprintf(buf, "%d,%d, %d,%d, %d,%d", xy[0], xy[1], xy[2], xy[3], xy[4], xy[5]);
    if (n < 0 || n >= size)
        return false;
    memcpy(out, buf, n + 1);
    return true;
}

static char s_loadingPath[96];

const char* LoadingPathDefault(const char* vanilla)
{
    if (!FormatLoadingPath(g_cp.gwx.loadingPathDefault, s_loadingPath, sizeof(s_loadingPath)))
        return vanilla;
    return s_loadingPath;
}

// GWX: screenshots (F11) go to a folder.  GWX pointed the sprintf at a new format string with
// "Screenshots\" in front; the folder has to exist (SaveScreenshot's fopen fails silently otherwise), so
// ScreenshotFormat creates it first (INVENTORY: "Implementation should CreateDirectory it").
bool ScreenshotFormatOf(const char* folder, const char* format, char* out, int size, int nameRoom)
{
    int len = (int)strlen(folder);
    int flen = (int)strlen(format);
    int esc = 0;
    for (int i = 0; i < len; i++)
        esc += folder[i] == '%';
    if (len == 0 || len + nameRoom > 128 || len + esc + flen + 1 > size) {
        if (flen + 1 > size)
            flen = size - 1;
        memcpy(out, format, flen);
        out[flen] = 0;
        return false;
    }
    char* p = out;
    for (int i = 0; i < len; i++) {
        *p++ = folder[i];
        if (folder[i] == '%')
            *p++ = '%';
    }
    memcpy(p, format, flen + 1);
    return true;
}

// Creates every directory of `folder' (relative to the game folder or absolute); existing ones are kept.
static void MakeFolders(const char* folder)
{
    char path[260];
    int len = (int)strlen(folder);
    if (len >= (int)sizeof(path))
        return;
    for (int i = 0; i < len; i++) {
        char c = folder[i];
        if ((c == '\\' || c == '/') && i > 0 && folder[i - 1] != ':') {
            memcpy(path, folder, i);
            path[i] = 0;
            _mkdir(path);
        }
    }
    if (folder[len - 1] != '\\' && folder[len - 1] != '/')
        _mkdir(folder);
}

// MainWndProc's name buffer is char[128]; the formatted name ("SH3Img@" + seven %u of WORDs, six
// separators, ".bmp") takes at most 52 characters + the terminator.
static const int kScreenshotNameRoom = 53;
static char s_screenshotFormat[256];

const char* ScreenshotFormat(const char* vanilla)
{
    const char* folder = g_cp.gwx.screenshotFolder;
    if (!ScreenshotFormatOf(folder, vanilla, s_screenshotFormat, sizeof(s_screenshotFormat), kScreenshotNameRoom))
        return vanilla;
    MakeFolders(folder);
    return s_screenshotFormat;
}

} // namespace tycho
} // namespace cp
#endif
