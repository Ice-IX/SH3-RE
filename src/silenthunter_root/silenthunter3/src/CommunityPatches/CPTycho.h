// CPTycho.h -- Tycho Sh3 Patch v3 constants and the GWX team's literal edits in the CP build (work package
// WP2, docs/community-patches/PLAN.md section 2; WP2.md).  Credit: Tycho (Sh3 Patch v3, the map / scope /
// sea-foam / upgrade-page constants), the GWX team (screenshot folder, loading-screen route, their Tycho
// selection).
//
// Tycho's patch only changes immediate operands; here each such literal becomes the option it stands for.
// A host TU includes this header only under `#ifdef CP_ENABLED` and defines the vanilla forms of the macros
// it uses in its `#else` branch (each vanilla form expands to exactly the original tokens; see WP3.md, "the
// #include trap").  With communitypatches.ini missing or [General] Enabled=0, g_cp holds the vanilla values,
// so the CP forms give the vanilla constants too.
#ifndef CPTYCHO_H
#define CPTYCHO_H

#include "CommunityPatches.h"

namespace cp
{
namespace tycho
{
    // pure forms (unit-tested, src/tests/CommunityPatches/test_cp_tycho.cpp)
    unsigned PaperColorOf(int alpha);                   // tycho.map_paper_opacity: white, alpha 0x80..0xff
    float RhombFactorOf(bool rhombs);                   // tycho.map_ruler_no_rhombs: 1.0 or 100000.0
    int NeedlessElementOf(bool shown, int vanilla);     // tycho.map_needless_element: vanilla or 0
    // gwx.loading_map_path_y: "x,y, x,y, x,y" (the vanilla default's layout); false if it does not fit
    bool FormatLoadingPath(const int xy[6], char* out, int size);
    // gwx.screenshot_folder: folder + name format, '%' in the folder doubled; false (out = the format
    // alone) if the folder is empty or the result would not leave room for the formatted name
    bool ScreenshotFormatOf(const char* folder, const char* format, char* out, int size, int nameRoom);
    // a menu string id from the ini: the id if the menu file has that string, else the vanilla id
    int StringIdOf(int id, bool exists, int vanilla);

    // the g_cp forms the hosts call
    unsigned PaperColor(int view);                      // 0 = nav map, 1 = attack map
    float RhombFactor();
    void GridLineColors(unsigned int* colors);          // CMapGrid::m_colors[0..3] from GridLineColors
    const char* LoadingPathDefault(const char* vanilla);
    const char* ScreenshotFormat(const char* vanilla);  // creates the folder (once per call; _mkdir)
    int StringId(int id, int vanilla);                  // StringIdOf with the game's menu strings (CPTychoGame.cpp)
}
}

// A literal of Tycho's map: the option (g_cp.tycho.<field>); `vanilla` documents the original literal.
#define CP_TYCHO(field, vanilla)                (g_cp.tycho.field)
// A menu string id of Tycho's patch (the upgrade page's "none" entry): the option if the language's menu file
// has that string, else the vanilla id (an id past the file's end would give a NULL text and crash AddItem).
#define CP_TYCHO_STRING_ID(field, vanilla)      cp::tycho::StringId(g_cp.tycho.field, vanilla)
// Tycho: map paper opacity (AddMask's colour 0xffffff80 = push -0x80); view 0 = nav map, 1 = attack map.
#define CP_TYCHO_PAPER(view, vanilla)           ((int)cp::tycho::PaperColor(view))
// Tycho: ruler scale rhombs off = the step factor 1.0 of `dx / d` becomes 100000.0 (RhombFactorOf).  The option is
// tested inline, without a call while dx / d are live (docs/stability/FLOAT_RESTORE.md): rhombs on = the original.
#define CP_TYCHO_NO_RHOMB_FACTOR                100000.0f
#define CP_TYCHO_RHOMB(step)                    (g_cp.tycho.rulerRhombs ? (step) : (step) * CP_TYCHO_NO_RHOMB_FACTOR)
// Tycho: the nav map's "needless graphic element" (the 4 of BeginDrawPrimitive) -> 0.
#define CP_TYCHO_NEEDLESS(vanilla)              cp::tycho::NeedlessElementOf(g_cp.tycho.navMapNeedlessElement, vanilla)
// Tycho: the marker's hover / mark size (CMapTool's inlined constructor sets 8.0 in CMapMark's).
#define CP_TYCHO_MARK_SIZE(w, h)                (w) = (h) = g_cp.tycho.toolMarkSizes[0];
// Tycho: the Kriegsmarine grid line colours (sh3.exe: g_MapGrid's statically initialised table).
#define CP_TYCHO_GRID_COLORS(colors)            cp::tycho::GridLineColors(colors);
// GWX: the loading screen's default route ([Loading] Path of media.cfg).
#define CP_GWX_LOADING_PATH(vanilla)            cp::tycho::LoadingPathDefault(vanilla)
// GWX: the screenshot file name format with the folder in front.
#define CP_GWX_SCREENSHOT_FORMAT(vanilla)       cp::tycho::ScreenshotFormat(vanilla)

#endif
