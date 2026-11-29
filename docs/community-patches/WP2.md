# WP2: Tycho v3 constants and the GWX literal edits (done)

Work package WP2 of [PLAN.md](PLAN.md) section 2: every `tycho.*` feature of [INVENTORY.md](INVENTORY.md) except
tycho.mouse_sensitivity (its site, CGameInput::Update in SH3/input.cpp, is WP7's), plus gwx.screenshot_folder,
gwx.loading_map_path_y and gwx.sea_foam (= tycho.sea_foam_min_wind with GWX's 5.0). Credit: Tycho (Sh3 Patch v3)
and the GWX team (their Tycho selection and own edits). Re-implemented from the documented constants; no patch
bytes are copied.

## Files
| file | content |
|---|---|
| `CommunityPatches/CPTycho.h` | the CP forms of the host macros (`CP_TYCHO`, `CP_TYCHO_PAPER`, `CP_TYCHO_RHOMB`, `CP_TYCHO_NEEDLESS`, `CP_TYCHO_MARK_SIZE`, `CP_TYCHO_GRID_COLORS`, `CP_GWX_LOADING_PATH`, `CP_GWX_SCREENSHOT_FORMAT`) and `cp::tycho` |
| `CommunityPatches/CPTycho.cpp` | `cp::tycho`: pure helpers (`PaperColorOf`, `RhombFactorOf`, `NeedlessElementOf`, `FormatLoadingPath`, `ScreenshotFormatOf`) and their g_cp forms |
| Menu/NavMap.cpp, Menu/MapTools.cpp, Menu/MapGrid.cpp, Menu/PeriscopeView.cpp, Menu/PageLoading.cpp, game/SeaFoam.cpp, game/Terrain.cpp, SH3/Pages/PageNavigationMap.cpp, SH3/Pages/PageUboat.cpp, SH3/Main.cpp | the literal at each site wrapped in the macro; one `#ifdef CP_ENABLED` block per file after the includes (`#include CPTycho.h` / the vanilla macro forms, then `#line`) |
| `src/tests/CommunityPatches/test_cp_tycho.cpp` | unit test (`run_tests.py` entry) |

## How it works
Tycho's patch only edits immediate operands, so each feature is the literal at its site replaced by the
option: `CP_TYCHO(field, vanilla)` is `g_cp.tycho.field` in the CP build and exactly the vanilla literal
otherwise. With the ini missing or `Enabled=0`, g_cp holds the vanilla values (`SetVanilla`), so the CP build
draws exactly as sh3.exe; the test checks every vanilla option value against the literal it replaces. All
options are read where the constant was used, so they act from the next draw / construction on
(MapRenderLimit: when the map views and the terrain are created, i.e. effectively at startup).

## Features
Each row: the site (INVENTORY va) -> our source; option; how checked. "Checked: site" = the operand at that va
disassembled in sh3.exe 1.4b equals the option's vanilla value and in GWX's sh3.exe the shipped
communitypatches.ini value (a read-only script over both images, 66 sites, 0 mismatches), and the source line is
the one that compiles to that instruction (instruction order / pushed argument position checked by hand).

### tycho.map_border_color, map_scale_lines_color, map_scale_text_color, map_equator_color, map_greenwich_color
- NavMap.cpp: CMapView::AddBitmap `lines->SetColor` (4a5dc5) `MapBorderColor`; CMapView::DrawGrid the two
  `color =` pairs (vertical loop 4a46d5 / 4a46de, horizontal 4a47b5 / 4a47be) `MapScaleLineColors[0..3]` = v-out,
  h-out, v-in, h-in; CMapView::DrawRuler the four WriteText colours (4a6044, 4a608f, 4a60fd, 4a614e)
  `MapScaleTextColors` = m, "M", km, "KM"; CMapView::DrawTerrain MoveTo2D (4a67b6 / 4a67df) `EquatorColor` /
  `GreenwichColor`. Checked: site.

### tycho.map_long_label_color / pos, map_lat_label_color / setup / pos
- NavMap.cpp CMapView::DrawTerrain: only the FIRST DrawText of each loop is edited by Tycho (top longitude
  row, left latitude column); the bottom / right rows keep vanilla. Longitude: the 5th argument (12.0, the
  push at 4a6a6d) `LongLabelPos`, colour 4a6a61 `LongLabelColor`. Latitude: the 4th argument (20.0, 4a6bad)
  `LatLabelPos`, the 7th (6, 4a6ba1) `LatLabelSetup`, colour 4a6b9c `LatLabelColor`. Checked: site (argument
  positions read from the push order).

### tycho.map_grid_colors, map_grid_label_colors
- MapGrid.cpp: sh3.exe keeps the line colours in g_MapGrid's statically initialised table (+0x14..+0x20); the
  CP build cannot initialise a static from an option (no dynamic initialisers, g_cp is read in WinMain), so
  `CP_TYCHO_GRID_COLORS(m_colors)` on CMapGrid::Draw's `{` line writes `GridLineColors` into the table on every
  draw. Nothing else writes the table (only Draw's own bitmap-export branch, which saves and restores it), and
  every reader is reached from Draw, so the colours equal a patched table. Labels: DrawGridLabel /
  DrawGridLabel2 / DrawSquareLabel WriteText colours `GridLabelColors[0..2]`. Checked: site; test (GridLineColors
  writes the four vanilla values with the vanilla options).

### tycho.map_tool_draw_colors, map_tool_drawn_colors, map_tool_highlight_color, map_course_highlight_color
- MapTools.cpp: the red `0x881111fe` of CMapMark / CMapRuler / CMapRange / CMapAngle / CMapWaypoint::Draw
  `ToolDrawColors[0..4]`, the line to the mouse (CMapWaypoint::Draw, 4ad361) `[5]`; the Deactivate colours of
  CMapTool (marker) `ToolDrawnColors[0]`, CMapRuler and CMapRange (one function in sh3.exe by ICF, 4aa8e2) `[1]`,
  CMapAngle `[2]`, CMapWaypoint `[3]`; CMapTool::Highlight and CMapWaypoint::Draw's `m_color == 0x333333dd` test
  (4aa522 / 4ad340, one key keeps the two in step) `ToolHighlightColor`; CMapWaypoint::Draw's first leg
  `CourseHighlightColor`. Checked: site.
- Note (not a fix, nothing changed): CMapTool's inlined constructor sets the initial colour 0x55555588, which
  Tycho does not edit; a tool's colour is the option's only after its first Deactivate (GWX keeps the vanilla
  colours, so there is no difference there).

### tycho.map_tool_decimals, map_ruler_no_rhombs, map_tool_mark_sizes
- MapTools.cpp: DrawValue's digits argument at the five sites `ToolDecimals[0..4]` (ruler start, ruler rhombs,
  ruler end, compass, protractor).
- Rhombs: Tycho redirects the `fld [1.0]` of `1.0 / d` (CMapRuler::Draw, 4ab958, shared by the x and y steps) to
  100000.0, so the first rhomb lies far beyond the line end and the rhomb loop does not run (the start and end
  labels stay). Ours: `CP_TYCHO_RHOMB(dx / d)` and `(dy / d)` multiply by `RhombFactorOf(RulerRhombs)` (1.0 /
  100000.0); the same steps up to float rounding. Checked: site (fld operand points at 1.0 in sh3.exe and GWX).
- Mark sizes: CMapRuler / CMapRange / CMapAngle constructors (one immediate stored to m_34 and m_38 each:
  `ToolMarkSizes[1..3]`), CMapWaypoint's m_34 / m_38 (`[4]` flag, `[5]` pole). The marker's 8.0 (4aa5eb) is the
  inlined CMapTool constructor inside CMapMark's; the header inline must not change, so `CP_TYCHO_MARK_SIZE` in
  CMapMark's constructor body stores `ToolMarkSizes[0]` into m_34 / m_38 after it (the other tools overwrite the
  base value anyway). Checked: site.

### tycho.map_paper_opacity
- NavMap.cpp: the AddMask colour `-0x80` (0xffffff80) in CNavMapView's (4a8910, `MapPaperOpacity[0]`) and
  CAttackMapView's (4a872b, `[1]`) constructor; `CP_TYCHO_PAPER` gives `0xffffff00 | alpha`. Checked: site; test
  (0x80 -> 0xffffff80 = the vanilla literal, 0xa0 -> 0xffffffa0).

### tycho.map_render_limit_2048, tycho.map_needless_element
- `MapRenderLimit`: CreateMapViews' `new CTerrainPal(maps, 0x400, 0x400)` (NavMap.cpp, 4a8e74 / 4a8e79) and
  CTerrain's `new CTerrainMaps(..., 1024, 1024)` (Terrain.cpp, 509002 / 509007). Read when those objects are
  created (StartupOnly in the schema).
- `NavMapNeedlessElement`: CPageNavigationMap::Draw's `BeginDrawPrimitive(g_pMapBackground[0], 4, false)` (4739e3)
  -> 0 when off (`CP_TYCHO_NEEDLESS`). Checked: site; test (GWX file -> 0).

### tycho.scope_reticle
- PeriscopeView.cpp CPeriscopeView::DrawScale: the width / height 1.0 of the five lines (4b1cb3 v-centre,
  4b1cf5 left v, 4b1d44 h-centre, 4b1d86 top h, 4b1dd9 stadimeter) and the tick widths 2.0 / 1.0 (4b1e61 / 4b1e6b)
  `ScopeReticleWidths[0..6]`. Checked: site (GWX: left v, top h, both tick widths 0).

### tycho.sea_foam_min_wind (= gwx.sea_foam)
- game/SeaFoam.cpp CSeaFoam ctor `m_minWind` (505117) `SeaFoamMinWind` (vanilla 9, Tycho 0, GWX 5). CSeaFoam is
  created by CWaterObject in the scene, after the options are loaded. Checked: site.

### tycho.upgrade_none_string_id
- SH3/Pages/PageUboat.cpp CPageUboat::FillEquipGroup `AddItemID(0x1004)` (45e32f; the other three 0x1004 of the
  file are not Tycho's) `UpgradeNoneStringId`. Checked: site.

### gwx.loading_map_path_y
- Menu/PageLoading.cpp CLoadingPage::Start: the default of `[Loading] Path` is `CP_GWX_LOADING_PATH(...)` ->
  `LoadingPathDefault`, the six ints of `[Misc] LoadingPathDefault` (was `[GWX]`) formatted as "x,y, x,y, x,y" (the vanilla
  string's layout; vanilla values give exactly "59,690, 250,690, 550,690"). Checked: test (vanilla and GWX text,
  buffer limits); site (the .rdata string in both images).

### gwx.screenshot_folder
- SH3/Main.cpp MainWndProc (F11): `sprintf(name, CP_GWX_SCREENSHOT_FORMAT("SH3Img@..."), ...)` ->
  `ScreenshotFormat`: folder + the vanilla format (a `%` in the folder doubled), after creating the folder and
  its parents with `_mkdir` (already imported by sh3.exe; INVENTORY: GWX needs the folder to exist).
- Difference from GWX: GWX's format string has a fixed "Screenshots\" and the folder must exist (otherwise
  SaveScreenshot's fopen fails silently); ours creates it. The name buffer is char[128] and the formatted name
  takes up to 52 characters, so a folder longer than 75 characters falls back to the game folder (GWX's fixed
  string cannot overflow). Not a patch bug, no Fix key.
- Checked: test (format text, the formatted name, `%`, the 75-character limit, the folder creation incl. a
  nested absolute path); site.

## Not done here
- tycho.mouse_sensitivity: CGameInput::Update is in SH3/input.cpp (WP7, PLAN section 2); `[Tycho] MouseSlowdown`
  is there for WP7.

## Checks
- Without CP_ENABLED: objhash of the ten host TUs vs build/objbase.json: identical (CPTycho.cpp compiles to the
  same empty object as WP3's stub); build_cp.py step 1 = 9914dace....
- CP build (private out dir): links, 0 unresolved; check_cp_compat.py; moved WP2 functions listed in the report.
- `src/tests/CommunityPatches/run_tests.py`: test_cp_tycho passes (with the others).
