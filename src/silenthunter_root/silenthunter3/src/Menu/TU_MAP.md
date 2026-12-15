# Menu project: translation units, sh3.exe 0x490810-0x4b26af

Worker AE.  This range had no source and no TU map (relink gap member `G.gap_490820`).  It ends
where `Mission\MisContacts.cpp` starts (0x4b26b0).

## Project directory and flags
* **Directory `src/Menu`.**  The dials TU has the `__FILE__` string `../Menu\Gui\Dials.h`
  (0x528e88, EngAlloc in 0x4a1270/0x4a15f0).  That is `/I ../Menu` plus `#include "Gui\Dials.h"`
  from a file that is not itself in `Menu/` (otherwise the include resolves relative to the
  includer), so the dials TU is `Menu/Gui/Dials.cpp`.  The project dir is one level below `src`:
  the radio-reports TU reaches TVector as `../../../lib/include\TVector.h` (0x5264b0, TVector
  ctor line 23 at 0x490820), like Mission.
* **Flags** `/nologo /c /O2 /Ob2 /MD /W3` (build.json; **/Ob2, unlike SH3's /Ob1**, worker AH).
  No `/GS` (char-array frames without a cookie, e.g. 0x4ab0a0/0x4ab140), no `/EH` (CIniFile
  locals without EH frames, 0x4ab0a0).  /Ob2 evidence: MapTools ??_GCMapPoint 0x4ab320 inlines
  the out-of-line ~CMapPoint 0x4aa410 (codegen-recipes item 3: only /Ob2 does that); RadioReports
  IsSeaUnitClass 0x490920 inlines the plain IsWarshipOrSubClass 0x490900; Menu.cpp 0x4ad8b0
  inlines the plain SetCommandColor 0x4ad860.  No function that matched under /Ob1 was lost.
  Consequences: a plain function defined in the same TU may be inlined into its callers; where
  the original calls it, it is `__declspec(noinline)` (NavMap IsUntrackedType 0x4a5050, SaveMsgs
  `T(bool)` ctors) or lives in another TU (below).
* Includes: `../../../lib/include`, `../Menu`, `../Menubase/`, `../MessageNet/` (+ ATL/IE SDK as
  SH3).  The real engine headers are included by relative path (`../Kernel/Kernel.h`).
* TU file names are **invented** except `Gui/Dials.cpp` (from Dials.h).

## TU map

| TU | code | .rdata | .data | .bss | anchor | evidence |
|---|---|---|---|---|---|---|
| RadioReports.cpp | 0x490810-0x492e0f | 0x5264b0-0x52651f | - | 0x55408c-0x554097 | TVector ctor 0x490820 (TVector.h) | rdata: TVector.h string, COMDAT vtables 0x5264d0/0x5264e4 (also used by Mission), 57.2958, '%d %s', 'Sky'.  .bss 0x55408c (g_pRadioReports) is referenced by no PageNetClassament function, only by 0x490810 and the CRadioReports users; 0x554090/0x554094 by 0x491d00.  0x492e10 is in the next TU's vtable |
| PageLoading.cpp | 0x492e10-0x49427f | 0x526520-0x5267cb | - | 0x554098-0x55409f | CLoadingPage ctor 0x493160 | vtables 0x52652c ("Page loading", CLoadingPage) and 0x526690 (CPageLoadMenu "Intro", ctor 0x493670 from CGame's ctor); 0x492e10 = vtable 0x52652c slot; loading tga/cfg strings |
| SoundSM.cpp | 0x494280-0x4951ff | 0x5267cc-0x52699b | - | 0x5540a0-0x5543bb | SME action registrar ctor 0x494a70 | init 0x51b330 (XCU 0x53b188) constructs 0x5540a4 via 0x494a70, atexit 0x51c960; action vtables 0x5267cc-0x526838 (slots 0x494810/0x4948d0/0x494bb0/0x494d00); 'PlayNumber' 'PlayMsg' 'PlayExtMsg' 'HasExtMsg' 'UboatState'; music-state names ('Hunter', 'Prey', 'Stalker', 'InHarbor'...).  0x494280-0x4947b0 are called only from 0x4945c0/0x4947b0 and the 0x494810 slot |
| SaveMsgs.cpp | 0x495200-0x4960af | 0x52699c-0x526eaf | 0x53cc98-0x53cca7 | - | SaveMessages 0x495b80 | 'CSaveGameDataMsg', 'CSaveDifficultySettingsMsg', 'CSaveAIOfficersSettingsMsg'; CMessage+ISaveLoad vtable pairs 0x5269e8-0x526e9c; 3 TObjectCreator objects in .data (inits 0x51b350/0x51b370/0x51b390, XCU 0x53b18c-0x53b194, atexit 0x51c970/0x51c9a0/0x51c9d0); 0x495d10/0x495db0/0x495e70 are vtable slots (0x526d38/0x526db8/0x526e38) |
| MenuCtlFactory.cpp | 0x4960b0-0x49736f | 0x526eb0-0x52706f | 0x53cca8-0x53cd27 | - | CreateMenuTabRadio 0x496430 | the CreateMenu* factories (callers all over the pages); 'DATA/Menu/Data/...' strings; .data colour tables 0x53cca8/0x53cce8 of 0x496dc0/0x496f30 |
| MapGrid.cpp | 0x497370-0x4a107f | 0x527070-0x528e87 | 0x53cd28-0x53d06f | 0x5543bc-0x5543db | CMapGrid::GetName 0x49f980 | grid square name tables ('GA '...'FW ', .data 0x53cd40-0x53cfa4), g_pMapGrid 0x53cfa8, static object 0x53cfe8 (vtable 0x528af0, init 0x51b3b0 XCU 0x53b198, atexit 0x51ca00); constant tables 0x527070-0x527cf0 (0x49ca80/0x49cd30); float tables 0x528b18-0x528e80 |
| Gui/Dials.cpp | 0x4a1080-0x4a29bf | 0x528e88-0x528f77 | - | 0x5543dc | CGuiDials ctor 0x4a28b0 | '../Menu\Gui\Dials.h', 'Dial%d'..'SndStep', 'data/menu/cfg/Dials.cfg'; g_pGuiDials 0x5543dc |
| UnitPicker.cpp | 0x4a29c0-0x4a31cf | - (pooled constants only) | - | 0x5543e0-0x5543e7 | CUnitList ctor 0x4a29c0 | two singletons (0x5543e0 crew-order unit list, 0x5543e4 CUnitPicker) sharing the controller id 0x367c55e0 (0x4a2a90, 0x4a2b60, 0x4a2bc0, 0x4a2ca0); 0x4a2b60/0x4a2bc0 are used only by the picker.  A split at 0x4a2b60 or 0x4a2c30 is possible but unsupported |
| MapQuad.cpp | 0x4a31d0-0x4a356f | 0x528f78-0x528fcf | - | - | - | **split from NavMap (fableS4 / fableL5)**: MakeMapQuad 0x4a31d0 and WrapAngle 0x4a3530, called only from NavMap; its .rdata is the five map colours 0x528f78 (external constants NavMap reads), the unreferenced 14.377f 0x528fc8 and WrapAngle's -pi 0x528fcc (the only copy: a COMDAT constant lies behind its object's plain .rdata, so the colours in front of it are this object's, codegen-recipes item 186); sh3.exe's DrawAttackView 0x4a7190 was compiled without WrapAngle's body (the dead store in front of the call is kept, 2466 -> 1691 differing bytes once the body is out of NavMap's TU) and NavMap.obj starts with the inline AngleDiff 0x4a3570.  TU name invented; whether the two were a file of their own or the tail of UnitPicker.obj is not decidable from the image (no data, no import) |
| NavMap.cpp | 0x4a3570-0x4a9d1f | 0x528fd0-0x529407 | 0x53d070-0x53d077 ('00:00') | 0x5543e8-0x55452f | GetMapView 0x4a3880 | the map views (CMapView 'Base map' 0x529198, CAttackMapView 0x529260, CNavMapView 0x5292d8), colours, zoom, terrain/locations; .rdata ends with 0x4a9a60's doubles at 0x529404 |
| MapTools.cpp | 0x4a9d20-0x4ad4ff | 0x529408-0x5297d7 | - | 0x554530 (g_mapToolCount) | CMapTools ctor 0x4ad3a0 | **split from NavMap (AH)**: CNavMapView::ResetView 0x4a4d90 calls CMapTools::IsActive 0x4aad90 (`return m_cur != -1`) and Finish 0x4aad00 out of line; under /Ob2 one TU inlines both (it did before the split; both match after it).  Contents: sub type names 0x4a9d20/0x4a9d50 ('SSType%s', .rdata 0x529408), SSaveDate 0x4aa220-0x4aa3d0 ('rb' 0x529460), CMapPoint/CMapLabelPoint, the tools (Mark/Ruler/Range/Angle/Waypoint, vtables 0x529470-0x5296f0), CMapTools (CMessage+ISaveLoad, 'map' 0x529468), CEarthCoords::NormalizeCoords/FastDistanceTo copies 0x4ab1e0/0x4ab260.  Further splits at 0x4aa220/0x4aa3e0 are not excluded (no inlining evidence across them).  Declarations shared with NavMap: MapTools.h |
| Menu.cpp | 0x4ad500-0x4ae04f | 0x5297d8-0x5298bb | - | 0x554534 | CMenu ctor 0x4ae030 / dtor 0x4ad500 | 'Commands'/'Cmd%d'/'MnID'/'Page'/'GoBack' messages; g_pMenu 0x554534; GetItemCommand 0x4ad770, GetPageOfCommand 0x4ad7a0, CMenu::Update 0x4ad920; the ctor is last (calls later functions) |
| PeriscopePage.cpp | 0x4ae050-0x4aed3f | 0x5298bc-0x529973 | - | - | CPeriscopePage ctor 0x4ae880 | vtable 0x5298c0..0x52996c ("x0", 'X%g' from 0x4aecc4) |
| GunSight.cpp | 0x4aed40-0x4af1ff | 0x529974-0x5299a7 | 0x53d078-0x53d087 | 0x554538-0x5545e7 | CGunSight ctor 0x4aeeb0 | shell names 'AP_shell'..'SS_shell' (table in .data), function-local static 0x554538 (atexit 0x51ca10 registered by 0x4aef20) |
| ListModelCtl.cpp | 0x4af200-0x4afdcf | 0x5299a8-0x529bc3 | - | - | CListModelCtl ctor 0x4af200 | vtable 0x5299a8 (0x4af270..0x4af2f0), message/control vtables 0x5299e0-0x529bb8 (CNetChat ctor 0x4afa70, slots 0x4af3e0/0x4af420/0x4af5b0), ': %s' |
| TerrainPal.cpp | 0x4afdd0-0x4b004f | 0x529bc4-0x529be3 | - | - | 0x4afde0 | 'Data/Terrain/Pal/Terrain.act'; all four functions are called only from NavMap (0x4a39ef, 0x4a83df, 0x4a8e81, 0x4a9cee) |
| PeriscopeView.cpp | 0x4b0050-0x4b26af | 0x529be4-0x529c77 or -0x529c7b (-1000.0f at 0x529c78 has no reference) | - | 0x5545e8-0x554693 | CPeriscopeView ctor 0x4b0050 | called from the periscope page (ctor 0x4b0050, CPeriscopeKeys ctor 0x4b20e0, ...); '%*[^(](%f,%f)(%f,%f)(%f,%f)', '%03d', '%.1f\t%s'; head "-"/5.0f 0x529be4, colour table 0x529c0c, -1e10f 0x529c2c (plain .rdata); the .data {flag, name} table 0x53d088-0x53d0bf and its strings 0x529c80.. are MisContacts' (sh3exe-link.md 2026-11-11: only MisContacts code reads its neighbours); local static 0x5545e8 (atexit 0x51ca20 from 0x4b1c20) |

Method: `re/archive/tools/sh3_funcstarts.py` (real function starts: 16-aligned after int3, call targets,
code pointers; jump tables excluded), `sh3_gapscan.py` (per-function data references),
`sh3_rdatamap.py` (annotated .rdata/.data dump with referencing functions), `sh3_tucut.py` /
`sh3_datacut.py` (cut candidates; too noisy here because of pooled constants and COMDAT
vtables, so the boundaries above were set by hand from rdata order, vtable slots, .bss order and
call structure).  549 functions in total.

## Status (sh3match, worker AH + sub-workers, /Ob2)

| TU | result | notes |
|---|---|---|
| RadioReports.cpp | 30/32 | worker WQ: Update 0x491a60 (two merged calls with an `int id` each).  Worker BF: OnPatrolEnd 0x490db0, AreRadioReportsOn 0x491980, HasPendingReport 0x491a00, Report 0x491be0, PlayCrewSound 0x492800 (STUBs left: Update 0x491a60, AddContact 0x491f70 ~66%, SendContactReport 0x492a30).  Worker AZ: OnMissionStart 0x490b90, SendPatrolReport 0x491020, OnUnitKilled 0x4915d0 (its `CEarthCoords pos(x, z, y)` emits the CTypeID/CEarthCoords virtuals 0x490950-0x4909f0: the PLACEHOLDER is gone), ShowRadioMessage 0x4917d0, FormatContactReport 0x491d00 (.bss 0x554090/0x554094 defined here); STUBs with complete bodies: OnPatrolEnd 0x490db0, Update 0x491a60, PlayCrewSound 0x492800, SendContactReport 0x492a30, Report 0x491be0, 0x491980/0x491a00, AddContact 0x491f70 (worker BD, 53%).  Earlier: GetPatrolPortName 0x490b10 (worker AU); IsAngleBetween/IsSeaUnitClass, CEarthCoords::AngleTo 0x4909c0, BearingTo 0x490a10, IsBowAspect/IsSternAspect 0x490a70/0x490ac0 |
| PageLoading.cpp | 13/15 | worker BE: CLoadingPage::Start 0x493ce0 (FITTED colour scaling, see below).  CLoadingPage, CPageLoadMenu; 0x5540a0 is SoundSM's (cl writes namespace-scope .bss ahead of a function static's COMDAT .bss) |
| SoundSM.cpp | 16/16 | worker BJ: IsBaseFar 0x494be0.  Worker BH: CUboatStateAction::Execute 0x494d00 (music state tests). .bss = g_soundSMUnused 0x5540a0 (first plain .bss item, written only by CGame's ctor), g_SoundSMRegister 0x5540a4 + three function-local static char[MAX_PATH] (recipe 9) |
| SaveMsgs.cpp | 55/55 | also owns the initializers 0x51b350/0x51b370/0x51b390 and atexit dtors 0x51c970/0x51c9a0/0x51c9d0 |
| MenuCtlFactory.cpp | 21/22 | 22 functions (skeleton missed starts 0x496430 and 0x496bd0); 0x496f30 99% (scheduling) |
| MapGrid.cpp | 84/89 | worker BN: AppendSub 0x499280/0x49a4b0/0x49aa00 (`char buf[5]`).  Worker BD: AppendSub 0x4979d0/0x4982e0/0x498670/0x498c10/0x498ff0/0x499640/0x499b80, DrawNames 0x49fa90 (STUBs 0x499280/0x49a4b0/0x49aa00, see worker BD).  0x4a0000 is not a function (row loop / switch head inside 0x49fa90; its STUB annotation was removed).  0x49cfe0 is not a function (tail of 0x49cd30's switch); .bss/.data still extern except g_MapGrid.  AT: the sub-square label painters 0x49bb30-0x49c9c0 and the DrawLabelsAM / AN / AO / BF (0x49c3d0..0x49c810) parts; 0x49c270 95% (STUB) |
| Gui/Dials.cpp | 18/18 | logic-audit worker: CDial::SetAngle 0x4a14a0, CDial::Load 0x4a1790 (see "Logic audit").  Worker BE: CGuiDials::Action 0x4a1c40, CDial::Init 0x4a1270.  CGuiDials ctor 0x4a28b0: `m_values` cleared by a 64-iteration loop (cl turns it into `rep stosd` with `lea edi` first; memset puts `mov ecx` first).  Dials.h (EngAlloc lines 153/221) holds 7 of the matched functions |
| UnitPicker.cpp | 20/20 | no evidence for a split at 0x4a2b60/0x4a2c30: the picker calls FindOrderCtl 0x4a2b60/PickFilter 0x4a2bc0 directly and all 20 match as one TU |
| NavMap.cpp | 78/90 | worker BN: DrawContacts 0x4a6c20, DrawUnits 0x4a8990 (GetCursorX/Y), CMapView ctor 0x4a81b0 (`m_width = h`).  Worker BF-2: std::_Tree::_Min 0x4a4ff0, ??_GCDrawingPrimitive 0x4a9a20, ??_GCDrawingText 0x4a9a40 (with UpdateLayers 0x4a9190, STUB); every NavMap function now has a complete body.  Worker AX: 0x4a4a20, DrawSensorArcs 0x4a7ec0; worker AW: DrawGrid 0x4a4620, LoadConfig 0x4a5560, DrawRuler 0x4a5f20.  Map views; CMapView/CAttackMapView/CNavMapView layouts (+0xbc..0xdc drawing layers, +0xe0 Transform3D / CMapTools*), ctors 0x4a86a0/0x4a8840, their ??_G 0x4a8df0/0x4a8fa0/0x4a8fc0, Action/Draw, AddMask, contact labels 0x4a5110.  0x4a5210 is not a function (the fill path of 0x4a51f0, 75%).  0x4a81b0 CMapView ctor 90% (ebx regalloc) |
| MapTools.cpp | 95/99 | worker BH: CSubTypeList::Fill 0x4a9d50 824 -> 12 bytes (STUB). worker BF: CMapRange::OnMove 0x4aa860, CMapAngle::OnClick 0x4aa970, SetTool 0x4aac30, Finish 0x4aad00, ReadUnit 0x4ac5c0 (FUNCTION-annotated but DIFF since before worker BE), WriteUnit 0x4ac800 (STUBs left: 0x4a9d50, 0x4aa800, 0x4ab710, 0x4ad050).  Worker BE: CMapRange::Draw 0x4abb80, CMapAngle::Draw 0x4abf50; CMapWaypoint::Draw 0x4ad050 STUB (89%, complete body).  Worker AV: sub type list ??_G 0x4a9d20 (0x4a9d50 STUB), CMapMark::Draw 0x4aa650, the waypoint tool 0x4aaa40, 0x4ac460-0x4ace80 (0x4ac800 STUB), CEarthCoords::NormalizeCoords is an inline (COMDAT) definition.  CMapTools 0x4aab30-0x4ab1d0 incl. InstantSave/OnReceive/Save/Load, all tools' small virtuals, ctor 0x4ad3a0; CMapPoint (x,z,y)/text ctors 0x4ab2b0/0x4ab360 (SimData.h client CEarthCoords(double,double,float), worker AJ) |
| Menu.cpp | 8/9 | worker BH: CMenu::Update 0x4ad920.  Init 0x4ad510 STUB.  The ctor 0x4ae030 is last |
| PeriscopePage.cpp | 17/17 | worker BH: OnButton 0x4ae1b0 (the TU no longer includes PagesF_ext.h, see worker BH). worker BF: DrawView 0x4ae730, DrawBack 0x4aec40 (`g_pGame->m_cameraManager->Query`, not the PagesF_ext.h CameraManager() inline).  ??_G 0x4aecf0 needs /Ob2.  0x4ae1b0 unwritten (1104 bytes) |
| GunSight.cpp | 7/7 | |
| ListModelCtl.cpp | 31/32 | CNetChat (worker AU, ListModelCtl_ext.h): see below.  Action 0x4af420 STUB (77%, register assignment) |
| TerrainPal.cpp | 4/4 | worker BJ: Update 0x4aff00 |
| PeriscopeView.cpp | 34/35 | worker BN: CanZoomOut 0x4b1970 (PI 3.1415925f, float `v` for the negated term).  Worker BK: SaveScrollOrigin 0x4b0ca0.  Worker BF: CPeriscopeKeys::Draw 0x4b2340.  Worker AU, see below; DrawScale 0x4b1c20 (worker AX); CPeriscopeKeys::Action 0x4b2120 and IsActive 0x4b23e0 (worker AZ); UpdateViewport 0x4b0ae0 (worker BE).  STUBs: 0x4b0ca0 (zero cached in ebp), 0x4b1970 (x87 spill/fchs), 0x4b2340, UpdateDisplay 0x4b1000 (complete body, see worker AZ) |

Total 500 + 14 + 3 + 2 + 1 of 560 annotations (worker BN: NavMap +3, MapGrid +3, PeriscopeView +1; worker BK: PeriscopeView +1; worker BJ: SoundSM +1, TerrainPal +1; worker BH: Menu +1, PeriscopePage +1, SoundSM +1; worker BF-2: NavMap +3; worker BF: RadioReports +5, MapTools +6, PeriscopePage +2, PeriscopeView +1; worker BE: PageLoading +1, Dials +2, MapTools +2, PeriscopeView +1; worker BD: MapGrid +8, one bogus annotation 0x4a0000 removed; worker AZ: RadioReports +5, PeriscopeView +2; worker AX: NavMap +2, PeriscopeView +1; worker AW: NavMap +3; worker AP: NavMap +19; worker AT: MapGrid +14, NavMap +7, MapTools +3; worker AU: PeriscopeView +15, ListModelCtl +25, RadioReports +1, Dials +1; worker AV: MapTools +14, RadioReports +6).  `progress.py sh3exe`: 0 CONFLICT(s).

## Phantom import (FileManager, IAT fit)
`phantoms.py` on the compiled objects: **0 phantoms**.  0x4ab070 is `CMapTools::OnReceive`
(IMessage slot 12) = `Load(GetSaveLoadPath(), GetSaveLoadFile(), "map")` (vtable slot 0x18 is
Load 0x4ab140; 0x4ab030 InstantSave calls Save 0x4ab0a0).  In the compiled MapTools object the two
imports are adjacent (`... GetDefaultIDManager, GetSaveLoadPath, GetSaveLoadFile, ??1CIniFile,
SaveFile, ??0CIniFile, DeleteFileA`), so no reconstructed code produces the FileManager phantom
the IAT fit needs between them; the relink keeps it as a named guess (SetSaveLoadPath), now in
the **MapTools** member (it used to be attributed to NavMap).

## Requests (outside Menu\)
* SimData.h client view of CEarthCoords: add the inline ctor
  `CEarthCoords(double x, double z, float y) { m_dX = x; m_dZ = z; m_fY = y; }` (sh3.exe has it
  inline: MapTools 0x4ab2b0/0x4ab360 `new CEarthCoords(x, z, y)`).  Shared header: guard required.
* SH3/Pages/PagesK_ext.h: SSaveDateK is SSaveDate (MapTools.cpp) with `bool Read/Write(FILE*)`,
  `bool Load/Save(const char*)`; 0x4aa390 is `bool SSaveDate::Save(const char*)`.
* Mission/MisFight.cpp `GetTargetClassGroup(int)` 0x4a5080 is the name used (Sensors.cpp calls it
  `GetSensorClass(long)`; PageLayout's GetUnitCategory is a separate noinline copy at 0x47b6b0);
  Sensors.cpp `IsUntrackedType(long)` 0x4a5050 kept.
* Mission/Logging.cpp: 0x49f980 is `CMapGrid::GetName` (MapGrid.cpp, as MenuUtils).
* SH3/Pages/PeriscopePage.h should use Menu/Periscope.h (m_114 is char[8]; slots 32/33
  DrawBack/DrawView); SH3/Pages/ListModel.h: CListModelCtl::m_model is an IListModel*;
  PagesG_ext.h/PageLayout/MisCmd_decls CGuiDials: full layout in Menu/Gui/Dials.h.
* SH3/Game.cpp: CPageLoadMenu derives from MenuPage (not MenuItem).
* Done by the SH3 agent: PageBarracks_ext.h `int SaveMessages`, PagesC_ext.h float
  CreateMenuButtonColumn, PagesF_ext.h `int CMapTools::SetTool`, NavMap `CMapTools::Clear` name.
* AI_SM_Actions_decls.h: `InitUnitOrders` returns `bool` (0x4a2a00 sets al), declared `void`.

## NavMap idioms (worker AP)
* `#pragma pack(push, 4)` around CMapView: its doubles at +0x58 would otherwise 8-align the
  members after the vptr (MSVC pads the vfptr to the class alignment).
* DrawLib objects: NavMap.cpp has a client view (`class __declspec(dllimport) CDrawingBitmap`
  with an in-class `__declspec(noinline)` ctor, as Kernel.h's sMaterial).  cl then calls the
  imported ctor and re-stores the client's own vtable (0x529120 ...), which makes the local
  ??_GCDrawingBitmap 0x4a5e20 appear.  CDrawingLines/Primitive/Text (0x4a5e40, 0x4a9a20,
  0x4a9a40) follow the same pattern once AddBitmap 0x4a5a10 / 0x4a9190 are written.
* SetScreenRect is inlined into the view ctors (store order l, r, t, b; its Center call stays
  a vtable call, `call [vtable+0x28]` in CNavMapView's ctor).
* InitLayers 0x4a5440 is `__declspec(noinline)` (/Ob2 inlines it into the ctor otherwise);
  ~CNavMapView defined out of line so ??_GCNavMapView inlines it (an in-class body is not).
* `delete g_pTerrainPal` leaves an unreferenced ??_GCTerrainPal COMDAT with the bytes of
  ??_GCAttackMapView; it stays harmless only while CAttackMapView's ctor is compiled (the
  real ??_G then wins the binding).
* `m_b0 * (zoom * dt)` (Action 0x4a3ca0): cl keeps the operand order of the parenthesised
  product.  GetMapLabels/0x4a51f0 helper: `static __forceinline` (plain inline is not inlined).
* g_pMapBackground (0x554440, NavMap .bss) is `sMaterial* [9]` (the owner's type: the release
  loop 0x4a3820 needs a real array).  Request: SH3/Pages/PagesF_ext.h declare
  `extern sMaterial* g_pMapBackground[9];` and PageNavigationMap.cpp use `g_pMapBackground[0]`.
* MapTools.h: added `void CMapTools::Draw(sCamera*, float, float, float*, float*, float)`
  (0x4aabb0, still a STUB); only MapTools.cpp/NavMap.cpp include it (both rechecked).

## Worker AT (MapGrid / NavMap / MapTools)
* **`char buf[8]` forces the 8-aligned frame** (`and esp,-8`) of the MapGrid label painters
  (0x49bb30 etc.; "%d%d" never needs more).  `char buf[12]` gives a plain frame and caches
  sprintf in ebp.
* Value hoisting before an `if`: `int n = c + 1 + r * 2; if (r == 4 && c == 1) sprintf("0%d")
  else sprintf("%d%d", a, n);` (0x49bff0/0x49c0d0/0x49bd80) - the original computes n first.
* `lea [edi+esi]` operand order of `r + c` with a strength-reduced r: write `r * 3 + 1 + c` over
  r = 0..2 (0x49c9c0), not `r + c` over r = 1, 4, 7.
* MapGrid DrawLabelsAD (STUB, 95%): one `lea ecx,buf` scheduled earlier in the original;
  not an ordinal tie (0..63 typedef sweep in a harness), expression forms tried.
* NavMap: CNavMapView::OnCommand 0x4a4dd0 is a `switch (cmd) { case 0xb3: ... case 0xb5: case
  0xb6: case 0xb7: ... }` (an if-chain lays the 0xb3 block out first).  CNavMapView::Action
  0x4a4a80 matches with plain sInput::Input key tests; CMapTools::AddPointAt / CMapTool::NewPoint
  take `bool` (the caller passes al).
* LoadMapMaterials 0x4a8400 calls the /Ob2-inlined LoadMapMaterial 0x4a59a0 (w/h loaded before
  EngAlloc), reads the ini string into a temporary before sscanf, and the first loop's counter
  is its own block-scoped variable (slot sharing).  CreateMapViews 0x4a8e40 (STUB, 97%):
  eax/ecx/edx rotated, not ordinal (sh3_ordsweep 0..63 flat).
* DrawCoarseGrid 0x4a4ef0 (STUB, 86%: flags compare scheduled early) and AddBitmap 0x4a5a10
  (STUB, ~76%: mask-rectangle store order; the original negates with fchs+fadd where cl folds
  `-(a/b)+c` to fsubr) keep their best bodies.  AddBitmap's client CDrawingLines view makes
  ??_GCDrawingLines 0x4a5e40 match.
* cmdr_AIFight::GetSensor 0x4a50f0 (sh3.exe-side member of SH3Sim's fight commander; was the CSensorsObj view) is defined in NavMap.
* MapTools: CMapTools::Draw 0x4aabb0 is GetTool's `if (m_tools)` hoisted out of a goto
  (top-tested) loop with `int i = 0` before the test; CMapTool::Draw has real parameter types
  (sCamera*, float, float, float*, float*, float, bool).  CMapWaypoint now has
  m_nPatterns/m_patterns (SWaypointPattern[ ], 0x20 bytes: name, key, CWaypointList) and an
  out-of-line virtual dtor 0x4ac540 (delete[] with the element dtor inlined) + ??_G 0x4ac7a0.
  CMapMark::AddPoint 0x4ab6a0 matches now (was a vptr-store scheduling DIFF).
* Open MapTools: the waypoint tool (0x4ac800-0x4ad050) needs the unit's waypoint view
  (m_40 -> unit -> +0xf8 -> +0x28 list, 0x4c8840 insert); 0x4a9d20/0x4a9d50 (sub type list,
  sAutoList subclass vtable 0x529408); 0x4aaa40 (waypoint ctor helper).

## Worker AU (PeriscopeView / ListModelCtl / RadioReports / Dials)
* **PeriscopeView.cpp no longer includes PagesF_ext.h**: its CTDC view lacks IsTubeSelected/
  IsTubeReady/IsTubeBusy, so the TU includes Game.h/GameShared.h/_pending_game_decls.h/Utils.h/
  MenuUtils.h itself and declares its own CTDC/CSubTargeting views (ALIAS names
  `?IsTubeSelected@CTDC@@QAE_NH@Z` etc., as PagesG_ext.h).  CPeriscopeView now has its full
  0x204-byte layout (+0x04 viewport centre/half size, +0x30/+0x48 tube lamps, +0x8c tick table,
  +0xdc seven 0x20-byte label texts, +0x1bc digit strings, +0x1e0 compass ...).  Periscope.h
  still pads it (PeriscopePage only calls members).
* `static const Quat` up/down colours (0x529bec/0x529bfc) and the bearing colour table
  `s_bearingColors[4]` (0x529c0c, loop `for (int i ...)`: signed compare against the end) are
  TU-local .rdata.  The periscope-raised test is an inline helper (`h >= 0.0f`).
* x87 idioms: angle wrap 0x4b0ba0 only matches through an inline `WrapAngle` with early returns
  (the original reloads the parameter after each fcomp); UpdateTicks 0x4b1b50 reuses its float
  parameter (`scale = 1.0f / scale`); 57.295784f (not 57.29578f) for 0x528f34; atan(v[1]).
* `FindByID(id + 0x120000, m_page, true)`: the 'from' argument is the page (push ecx).
* `PostEvent(1000, 7, locked ? 1 : 0)` gives movzx-free setne; m_dialsLocked is stored after the if.
* ListModelCtl.cpp: **CNetChat** (0x4af3e0-0x4afdcf, ctor 0x4afa70, created by
  SH3/Pages/PageNetSession.cpp) = sRenderController + TSaveNetMsg<TSaveMsg<0x1a55>, 1> (the
  SaveMsgs.cpp templates, copied into ListModelCtl_ext.h) + INetTextSink (SH3/Pages/PageNetSync.h)
  + ISaveLoad; adds one virtual (slot 16, `return 0`, 3 args).  The chat lines are the
  PageNetSync CNetTextLine list; Serialize uses NetSettings.h's CNetStream helpers
  (CChatStream = PageNetSync_ext.h's CNetSyncStream).  All adjustor thunks and ??_G/??_E match.
* RadioReports: 0x491980/0x491a00 STUB (92%/88%): both put the `return false' block before
  `return true'; no if/return/ternary/&& form reproduced it.  The `patrol` local is reused for
  the string id in 0x490b10 (register esi).
* Not ordinal ties (0..63 sweeps flat): PeriscopeView 0x4b0ae0/0x4b0ca0, ListModelCtl 0x4af420,
  Dials 0x4a1270/0x4a28b0.  No ordinal pins added.
* Request: SH3/Pages/PageNetSession.cpp declares `struct CNetChat` (CNetChat(int) / virtual dtor):
  the class is `class CNetChat` (ListModelCtl_ext.h); the ctor name `??0CNetChat@@QAE@H@Z` matches.

## Worker AV (MapTools waypoint tool, RadioReports virtuals)
* **Inline (COMDAT) callee = no IPA register knowledge.**  cl 13.10 keeps a value in edx across a
  call to a plain function defined earlier in the same TU (it knows the callee's register use).
  For a COMDAT (`inline`, emitted out of line) callee it does not.  SWaypointPattern::Load 0x4ac460
  (index in edi, `first` in ebx, push ebx) matches only with `inline void CEarthCoords::
  NormalizeCoords()` (0x4ab1e0 stays out of line and still matches).  Check this whenever the
  original saves an extra callee-saved register around a call into the same TU.
* Waypoint tool: CMapWaypoint::m_40 is `sUnitContact**` (&g_pOwnContact; ctor 0x4ace80 takes it,
  CMapTools passes `(sUnitContact**)a`).  TU-local views: sUnitContact (+0x38 position, +0xf8
  holder), SWaypointHolder (+0x28 CUnit*).  New members: ReadUnit 0x4ac5c0, WriteUnit 0x4ac800,
  CopyToUnit 0x4ac8a0, DropReached 0x4ac9c0, Attach 0x4acc40, InsertPoint (vtable slot 16)
  0x4acaf0, plus the overrides Draw/NewPoint/OnClick/Hide/Save.  SWaypointPattern got its ctor
  (0x4aaa40, out of line for the new[] iterator) and Load(file) 0x4ac460.
* Idioms: `CEarthCoords* w = new CWaypoint(...); ... insert(n, (CWaypoint*)w)` (the cast's
  temporary makes the store to the insert argument slot sink to the call, 0x4ac8a0);
  `CMapPoint* next = 0; if (...) next = ...; if (!next) for (next = m_points; ...)` (0x4acb80);
  `while (... && p->m_obj != w) {...} if (r) {...}` (0x4ac9c0); pattern search
  `while (!list && i < n)` (0x4accf0); ctor: `SWaypointPattern* pat = &m_patterns[i];
  strcpy(pat->m_name = new char[..], name); char* cmd = ...; pat = &m_patterns[i]; pat->m_key =
  GetCommandID(cmd)` (0x4ace80); `!((float)w < d)` for `fild; fcomp; test ah,5; jnp`.
* STUBs: WriteUnit 0x4ac800 (TVector::clear stays a call here although CopyToUnit inlines it;
  spelled out by hand it inlines, but then the `return false` block moves to the end; 12 forms
  tried); CMapRange::Draw 0x4abb80 (98%: dx/dy stack slots swapped; not ordinal, names,
  declaration order or an array); sub type list 0x4a9d50 (CSubTypeList::Fill, ~31%: aggregate
  init scheduling and frame).  Same `return false`-before-`return true` layout as RadioReports
  0x491980/0x491a00: positive `&&` chains, `bool r`, nested ifs, else-returns, inline/noinline all
  give the true block first.
* Not ordinal ties (sh3_ordsweep 0..63 flat): 0x4abb80, 0x4ac460, 0x4ac800, 0x4ac9c0, 0x4acb80,
  0x4accf0, 0x4ace80.  No ordinal pins added.
* **PLACEHOLDER (not original)**: RadioReports stub 0x492a30 holds a local `CEarthCoords pos` so
  cl emits the inline CTypeID/CEarthCoords virtuals 0x490950-0x4909f0 and the COMDAT vtables
  0x5264d0/0x5264e4 (none of the written functions constructs one; the original's unwritten
  ones do, the vptr store being dead).  Remove it once a real function constructs a CEarthCoords.
* Still unwritten in MapTools: the Ruler/Angle/Waypoint Draw 0x4ab710/0x4abf50/0x4ad050
  (x87-heavy, same shape as 0x4abb80).  NavMap 0x4a4a20 (0x54-byte zeroing ctor, array new in
  0x4a7190) and 0x4a4ff0 (std::_Tree::_Min, ICF survivor called from Locations 0x50bdf0) only
  appear once 0x4a7190 (3376 bytes, uses a std::map) is written.

## Worker AX (NavMap / RadioReports / PeriscopeView)
* **Counts**: NavMap 69 -> 71/90 (0x4a4a20 STorpTrack ctor, 0x4a7ec0 DrawSensorArcs), PeriscopeView
  27 -> 28/35 (0x4b1c20 DrawScale), RadioReports 19/32 (two complete STUBs).  Relink OK, 0 CONFLICTs.
* **NavMap DrawAttackView 0x4a7190** (STUB, complete body): the attack-map torpedo track.  `STorpTrack`
  (0x54 bytes: turn centre, direction, start/mid/end points, radius, angles, sign) with an in-class
  `memset` ctor = 0x4a4a20 (MATCH; `mov ecx,0x15` before `mov edi` = memset, not a loop); `STorpTrack
  tracks[7]` goes through the vector constructor iterator 0x402ff0.  TU-local views of CTorpedo
  (virtuals +0x78/+0x80/+0x88/+0x90, +0x120), CTDC (+0x34, +0x88, +0x8c[2], +0x9c, +0xa0),
  CSubTargeting::GetSelectionB (+0x494 -> +0x134[2] tube offsets).  The spread fan's projection is an
  inline transform (not Project 0x4a7120).  The `%02d:%02d` buffer reuses `pts` (`(char*)pts`; the
  original shares the slot).  Remaining: frame 0x3f0 vs 0x3e8 and x87/register scheduling.
  0x4a4ff0 (_Tree::_Min) is not used by 0x4a7190 (no std::map there); 0x4a9190 iterates a map
  (0x509710 iterator increment), so _Min may come with it.
* **DrawSymbol 0x4a3eb0** (81%) / **DrawShape 0x4a61a0** (43%): `CMapView` members whose `this` is
  unused (ret 0x24), unit symbol (bitmap + selection halo + 5 labels + heading line) and rotated tga
  shape (sPoint quad).  The "not found" `char[400]` must be in an else-block (shares the frame with
  the CThickLine).  0x4a3eb0: the original puts `line` at the top of the frame; 0x4a61a0: the original
  zeroes vertex fields through xor-ed registers (as MakeMapQuad).
* **DrawSensorArcs 0x4a7ec0** MATCH: `if (a1 - a0 >= X) circle; else if ...; else {two arcs}` (the
  if-chain order decides the block layout); the min-range local is dead but kept by cl.  sUnitContact
  view gained +0xf4 sensors holder, +0x114 true info, +0x128 bool; CSensorsObj +0xfc mask; the
  CSensorParams struct is now defined (+0xb4 range, +0xc0/+0xc4 cos limits, +0xd8 active).
* **PeriscopeView DrawScale 0x4b1c20** MATCH: function-local `static sMaterial` (0x5545e8, guard
  0x554690, atexit 0x51ca20).  Tick loop: `int n = 1; for (int i = 0; i < 20; i++, n++)` with
  `n - n / 10 * 10 == 0` (`n % 10` gives idiv, `n / 10 * 10 == n` a cmp).
* **RadioReports**: ShowRadioMessage 0x4917d0 (STUB at the time; MATCH since worker AZ, see below).
  SendContactReport 0x492a30
  (STUB, complete; sim register) - it constructs no CEarthCoords, so the PLACEHOLDER moved into an
  unannotated `placeholder_492a30()` (not original).
* (Request done by worker AZ: MisUnitsConfig.h now declares `ShowRadioMessage(CGameSim*, CLogbook*,
  char*, bool, char*, char*)`.)
* Still unwritten: NavMap 0x4a66e0, 0x4a6c20 (DrawContacts: uses DrawSymbol/DrawShape, 0x47b6b0,
  0x467340), 0x4a8990, 0x4a9190 (+ ??_G 0x4a9a20/0x4a9a40 via CDrawingPrimitive/CDrawingText client
  views), 0x4a4ff0; all of MapGrid's list; PeriscopeView 0x4b1000, 0x4b2120; RadioReports 0x490b90,
  0x490db0, 0x491020, 0x4915d0, 0x491a60, 0x491d00, 0x491f70, 0x492800; MapTools 0x4abf50, 0x4ad050;
  Dials 0x4a1c40, 0x4a1790; PageLoading 0x493ce0.

## Worker AW (NavMap / MapGrid / MapTools / RadioReports)
* **NavMap +3**: DrawGrid 0x4a4620, LoadConfig 0x4a5560 (`m_zooms = new int[m_nZooms]`: the
  Kernel client `operator new[]` -> EngAlloc(size, 0, 0); a direct EngAlloc call gets other
  registers), DrawRuler 0x4a5f20 (matched as first written).
* **FITTED (not original), NavMap DrawGrid 0x4a4620**: `l / (double)sx`.  The original divides
  by sx twice (x and y loops); two float divisions by one variable make cl 13.10 CSE a reciprocal
  (`fld 1.0; fdiv sx` once, then fmul), the double form keeps the two fdivs.  The y start index
  reuses the x variable (`x0 = (int)(inv * m_mapBottom)`), and `(int)sy` is written at each use.
  The same reciprocal CSE blocks Center 0x4a9a60 (STUB, its divisors are cast likewise).
* New STUBs with bodies: MakeMapQuad 0x4a31d0 (returns the quad through an out reference, not
  by value: the original has no return value; store scheduling as MenuMovie 0x449330), DrawScale
  0x4a4480 (98%, two stack slots swapped), DrawTorpedoes 0x4a4820 (90%, was `DrawCompass`: it
  draws CGameInfoTorpedo::s_head, origin = scene +0xc4 -> +0x2240 root sector local.t), Center
  0x4a9a60 (~85%, x87 stack use; Center/Zoom now take `bool` (the original reads bytes; callers
  unchanged)), MapGrid AppendIrregularSquareBC / AppendIrregularSquareA (0x49ca80 / 0x49cd30) (~35%, band tables g_gridBandsA/B at
  0x527070/0x527c70, extern), MapTools CMapRuler::Draw 0x4ab710 (~55%, frame/slots),
  RadioReports CRadioReports::Report 0x491be0 (~95%, weather report; eax vs ecx/edx).
* Not ordinal ties (sh3_ordsweep 0..63 flat): 0x4a4820, 0x4a4480, 0x4a5560 (before the
  new[] form), 0x4a9a60, 0x491be0.
* RadioReports: 0x491be0 and 0x4917d0 (ShowRadioMessage) call CGameInfo::PostLogMessage
  0x4efb40, which SH3/GameShared.h's CGameInfo does not declare; Report uses a TU-local view
  `CGameInfoLogV` (wrong decorated name, so it can never MATCH until the header has it).  No
  function written here constructs a CEarthCoords yet: the 0x492a30 PLACEHOLDER stays.
* Requests: SH3/GameShared.h `class CGameInfo`: add
  `void PostLogMessage(const char* text, int cat, CGameSimView* sim, int idx, bool setVals, int* vals); // 0x4efb40`.
  SH3/Pages/PagesF_ext.h CMapView view: Center(double, double, bool, bool) and
  Zoom(bool, bool, bool) (virtual, so no binding impact).
* Still unwritten: NavMap 0x4a3eb0, 0x4a61a0, 0x4a66e0, 0x4a6c20, 0x4a7190 (+ 0x4a4a20,
  0x4a4ff0), 0x4a7ec0 (sensor arcs, acos + CThickLine arcs 0x447ef0/0x447dc0), 0x4a8990,
  0x4a9190 (UpdateLayers, called by Center), 0x4a9a20/0x4a9a40; MapGrid 0x4979d0, 0x4982e0,
  0x498670, 0x498c10, 0x499280, 0x499640, 0x499b80, 0x49a4b0, 0x49aa00 (long local-table
  initialisers like the 96% STUB 0x498ff0), 0x49fa90, 0x4a0000; MapTools 0x4abf50, 0x4ad050;
  PeriscopeView 0x4b1000, 0x4b1c20, 0x4b2120; RadioReports 0x490b90, 0x490db0, 0x491020,
  0x4915d0, 0x4917d0, 0x491a60, 0x491d00, 0x491f70, 0x492800, 0x492a30; Dials 0x4a1c40,
  0x4a1790; PageLoading 0x493ce0.

## Worker AZ (RadioReports / PeriscopeView; shared-header and ALIAS fixes)
* **Counts**: RadioReports 19 -> 24/32 (0x490b90, 0x491020, 0x4915d0, 0x4917d0, 0x491d00), PeriscopeView
  28 -> 30/35 (0x4b2120, 0x4b23e0).  Mission/MisEvTrigObj.h: CTDC::IsTubeSelected/IsTubeBusy return bool
  (alias-decisions.md, worker AZ); MisUnitsConfig.h: `ShowRadioMessage(CGameSim*, CLogbook*, char*, bool, char*, char*)`.
* **CGameSim +0x948 is the menu string getter** (`char* (*)(int)`, GetMenuString passed to the CGameSim ctor).
  `sprintf(msg, SIMSTR(0x1060), from, title, text)`: the string is the format, the rest are sprintf's
  arguments (0x4917d0, `#define SIMSTR` in RadioReports.cpp).  Called through the member at each use.
* **The mission state view SMissionStateV** (CGameSim::m_7ec) now has the patrol-report counters
  (+0x40..+0x54), the crew counts +0x78..+0x80, four CLogbooks +0x27b8/+0x27c8/+0x27d8/+0x27e8, the destroyed
  list +0x27f8 and the tonnage per category +0x2800.  Write `MSTATE(sim)->...` at each use: the original
  re-reads sim->m_7ec after every call.  Where it does not (one load kept over a loop), a local pointer.
* Idioms: `char* fmt = GetString(id);` before sprintf when the original calls GetString before reading
  the other arguments (0x490b90 m_64); date/time locals in the original order (date first, 0x490b90);
  `CEarthCoords pos(u->m_pos[0], u->m_pos[2], u->m_pos[1])` for two doubles of a float position (dead vptr
  and y stores, 0x4915d0); pointer locals kept in callee-saved registers (`pos`, `own`, 0x491d00).
* **bool predicates returned through eax**: a single `return a && b && ... && x > 0.5f;` (IsActive 0x4b23e0,
  CTDC::IsTubeBusy 0x4b6230).  The if/return-true/false form gives `mov al,1 / xor al,al`.  Not the fix
  for 0x491980/0x491a00 (tried).
* FormatContactReport 0x491d00: .bss 0x554090 (`static float s_lastSpeed = 0.0f`) and 0x554094
  (`static int s_lastBearing = 0`) are explicit-zero statics, after g_pRadioReports (bss) in definition order.
* STUBs (not ordinal ties, sh3_ordsweep 0..63 flat for 0x490db0/0x491a60): OnPatrolEnd 0x490db0 (22 bytes,
  registers in the kill-count loop), Update 0x491a60 (11 bytes, `mov ecx,&g_MenuStrings` before the push),
  PlayCrewSound 0x492800 (cross-jumped call tail), UpdateDisplay 0x4b1000 (strcpy of "-" not folded in the
  original, see its comment).  Update's second block needs a `goto` to reproduce the merged layout.
* Not written: RadioReports 0x491f70 (2192 bytes; contact sighting report, the same cross-jumped
  PostLogMessage tail as 0x492800), and all of NavMap 0x4a66e0/0x4a6c20/0x4a8990/0x4a9190, MapGrid,
  MapTools 0x4abf50/0x4ad050, Dials 0x4a1c40, PageLoading 0x493ce0.
* Names used for undefined Mission members: `CSubTargeting::SetObservedBearing(float)` 0x4b4510 and
  `bool CSubTargeting::SetObsBearing(float)` 0x4b4520 (tail jumps into CTDC 0x4b6c30 / 0x4b6690; MisContacts
  does not define them yet).  (Worker BD: now defined in Mission/MisContacts.cpp, both MATCH.)

## Worker BD (MapGrid AppendSub family, DrawNames, RadioReports AddContact)
* **Counts**: MapGrid 73/90 -> 81/89 (0x4979d0, 0x4982e0, 0x498670, 0x498c10, 0x498ff0 (was a 96% STUB),
  0x499640, 0x499b80, DrawNames 0x49fa90).  0x4a0000 was a bogus annotation (inside 0x49fa90's row loop),
  removed.  RadioReports stays 24/32 (AddContact 0x491f70 written as a complete-body STUB).
* **AppendSub tables**: local `int tX[n] = { count, ... }` tables indexed as `(tX + 1)[-(int)(y / -1.5f)]`
  (cl turns `double / float-constant` into a multiply by the double reciprocal).  cl lays the tables out
  in the frame by size (ascending), ties by name; declaration order is the order of their first
  immediate stores (stores from a register are the hoisted shared constants).
* **Where `int v = 0;` goes decides the prologue**: declared before the tables, cl copies `this` first and
  loads the shared count constant into ecx (0x4982e0, 0x498ff0, 0x498670, 0x499640, 0x499b80); declared
  after them, the constants go to eax/edx before `push esi` (0x4979d0, 0x498c10).  Try both.
* The bodies were generated by `re/archive/tools/mapgrid_appendsub_gen.py [+|-]<addr> ...` (stores, jump table,
  fmul constants; `+` forces `v` before the tables, `-` after).
* STUBs (complete bodies): 0x499280, 0x49a4b0, 0x49aa00 - cl overlaps the `_itoa` buffer `buf[8]` with the
  smallest local table when that table is <= 16 bytes (frame 8 bytes smaller); the original keeps buf at
  the top.  buf position, inner-block buf, v placement tried.
* DrawNames 0x49fa90 (`CMapGrid::DrawNames(double x0, double y0, double x1, double y1)`): row-name tests
  `y1 < top && y0 > bottom` with double constants (-38.1f/60.9f are float literals), g_pGridText literals in
  use order, then the square-prefix search and `switch (GetSquareIndex(m_prefix))`.  Matched as written.
* RadioReports AddContact 0x491f70 (`void CRadioReports::AddContact(sUnitContact*)`, the crew's contact
  reports 0x32a-0x331 and the radio report 0x330/0x1063): identical up to stack offsets through the
  0x10 branch; the frame is 4 bytes larger, and in the 0xc branch cl keeps c->m_class in ecx across the
  call to the local IsWarshipOrSubClass where the original reloads it.  Views added: sUnitContact::m_104
  (reported-flags), SMissionV::m_side (+0x5c).  Mission/MisContacts.cpp's caller view renamed from
  `SContactDisplay`/`g_pContactDisplay` to `CRadioReports`/`g_pRadioReports` (57/71 unchanged).
* Still unwritten: NavMap 0x4a9190/0x4a66e0/0x4a6c20/0x4a8990, MapTools 0x4abf50/0x4ad050, Dials 0x4a1c40,
  PageLoading 0x493ce0.

## Worker BE (PageLoading / Dials / MapTools / PeriscopeView)
* **Counts**: PageLoading 12 -> 13/15 (Start 0x493ce0), Dials 14 -> 16/18 (CGuiDials::Action 0x4a1c40,
  CDial::Init 0x4a1270), MapTools 87 -> 89/99 (CMapRange::Draw 0x4abb80, CMapAngle::Draw 0x4abf50),
  PeriscopeView 30 -> 31/35 (UpdateViewport 0x4b0ae0).  RadioReports 0x490db0 22 -> 20 byte diffs.  Relink OK,
  0 CONFLICTs.
* **x87 compare forms decide block layout and slot order**: `x >= c` gives `test ah,1; jne`, `x < c` gives
  `test ah,5; jp`, and `!(x < c)` gives `test ah,5; jnp`.  CMapRange/CMapAngle needed `if (!(d < 10.0f))`,
  `fastsin(a) >= 0.0f ? 1.0f : -1.0f`, `fastcos(m) >= 0.0f ? 8 : 0`.  The order of the two flag terms
  (`(dx > 0 ? 2 : 0) | (dy > 0 ? 0 : 8)`) also decides the dx/dy stack slots (the old "swapped slots" of
  0x4abb80).  0.0872665f is 0x3db2b8c7; the original's arc step is 0.08726646f (0x3db2b8c2).
* **Temporaries for a call result change scheduling**: `float spread = tdc->GetF5c(); m_values[33] = spread *
  57.295784f;` (Dials 0x4a1c40) and `float r = GetTargetRange(); t = GetTime() + r;` (call order).
  `x % 10` is idiv; the original's digits are `n - n / 10 * 10` with `n = b / 10` etc.; `__min(9, x)`.
* **PeriscopeView 0x4b0ae0**: no `sCamera* c` local; `((sCamera*)cam)->` at each use.
* **CDial::Init 0x4a1270** (Dials.h): `strcpy(m_name = new(__FILE__, __LINE__) char[...], name);` (the
  `new` stays on line 153; an empty line keeps the following lines in place).
* **FITTED (not original), PageLoading Start 0x493ce0**: `float *c = m_color; c[0..2] /= 255.0f;
  m_color[3] /= 255.0f;` -- the original scales rgb through a base register and alpha through its own
  (the plain array form caches sscanf differently).  The end-zone members are floats (`m_endX == -1.0f`
  compiles to the integer compare of the original).
* Dials.cpp declares TU-local views (CTorpedo, CTDC, CGunTargeting, CWeaponStations, CSubTargeting,
  CGameInfoTorpedo, SDials*V); `CTDC::IsWireGuided` and `CWeaponStations::IsSelectedWeaponManned` are
  declared `bool` (the caller tests al) -- see requests.
* STUB (complete body) CMapWaypoint::Draw 0x4ad050 (89%): the original stores `prev = p` between the
  fld of the fast-sqrt term and its fadd (d and prev share a stack slot); every order tried hoists the
  store or puts it after the fadd.  Not ordinal (sh3_ordsweep flat).  CMapRuler::Draw 0x4ab710 got the
  same flag/`!(d < 10)` fixes, still ~53% (frame).
* Tried without success: RadioReports 0x491a60 (id/strings temporaries), NavMap DrawScale 0x4a4480
  (declaration order, uv order).
* Requests: Mission/MisEvTrigObj `int CTDC::IsWireGuided(int)` 0x4b6940 and MisFight
  `int CWeaponStations::IsSelectedWeaponManned()` 0x4c04a0: the Dials caller tests `al` (bool view);
  new ALIAS 0x4b6940 (`QAEHH` vs `QAE_NH`).  Decide the name/type (alias-decisions.md).
* Still unwritten: NavMap 0x4a9190 (+ ??_G 0x4a9a20/0x4a9a40, _Min 0x4a4ff0), 0x4a66e0, 0x4a6c20, 0x4a8990.

## Worker BF (RadioReports / MapTools / PeriscopePage / PeriscopeView near misses)
* **Counts**: RadioReports 24 -> 29/32, MapTools 89 -> 95/99, PeriscopePage 14 -> 16/17, PeriscopeView 31 -> 32/35.
  Relink OK (expected failures=1), `progress.py sh3exe` 0 CONFLICTs.  No FITTED constructs, no ordinal pins.
* **"return false laid out before return true"** (old open item of AU/AV): write the checks as a nested
  assignment and test the result once: `bool bad = true; if (a && b && !(x >= c)) bad = y >= c; if (bad) return
  false; return true;` (0x491980, 0x491a00) or `CUnit* unit = 0; if (checks) unit = ...; if (!unit) return false;`
  (ReadUnit 0x4ac5c0, WriteUnit 0x4ac800).  Every if/return/&&/goto spelling of the checks gave the same layout.
  In ReadUnit the same change also lets /Ob2 inline the first `new CMapPoint(list, obj)`.
* **COMDAT callee for IPA**: `inline bool IsWarshipOrSubClass` (0x490900 still MATCHes as the COMDAT copy):
  AddContact 0x491f70 then reloads c->m_class after each call like the original (worker AV's rule).
* Temporaries: `int tons = a + b + c;` before sprintf (OnPatrolEnd 0x490db0, ms in ecx); one `int id` reused for
  three GetString indices (Report 0x491be0, indices in eax); the v[7] = -1 stores written before `sim`/buf
  (PlayCrewSound 0x492800, -1 in edx); cases 6-8 pass FormatContactReport's return value (`if (s = ...)`),
  which lets cl cross-jump the PostLogMessage tails.
* Loops/switch: CMapTools::SetTool case 2 `while (++m_cur != N) if (!m_tools[m_cur]) goto done; m_cur = -1;`
  (tail-merged with case 0); CMapRange::OnMove `goto top` (recipe 6) + `m_drag == a` operand order;
  CMapAngle::OnClick deletes the found point after the loop (keeps the null check); Finish 0x4aad00 spells the
  final EndTool with an unconditional `m_cur = -1` (MapTools.h's conditional EndTool is shared with NavMap and
  was left alone; possibly the original EndTool body).  CPeriscopeKeys::Draw: one `m_bar->m_state = 0` after
  the if.  PeriscopePage: `g_pGame->m_cameraManager->Query(...)` directly (the CameraManager() inline of
  PagesF_ext.h puts the vptr in eax).
* AddContact 0x491f70 (STUB, 1025 -> 760 diffs): the radio report's date reuses `date` (frame size now right),
  own-position pointer local before IsBowAspect.  Left: slot order (`this` next to v, time below date) and the
  0x40 branch registers; declaration order does not move them.
* Tried without success: MenuCtlFactory 0x496f30 (ordinal sweep flat, MoveTo argument forms), RadioReports Update
  0x491a60 (wrapper, temporaries, `m` reuse), ListModelCtl 0x4af420 (prev declaration/scope, for loop, base-class
  call), CMapRuler::OnClick 0x4aa800 (goto loop gives top test but aligned+threaded, 62 diffs; kept the 49 form),
  CMapWaypoint::Draw 0x4ad050 (dist/px/py order: IL-identical), TerrainPal 0x4aff00 (min forms), SoundSM 0x494be0
  (int/volatile/separate test of m_player), PageLoading 0x4935b0 (not retried).

## Worker BF-2 (NavMap unwritten functions; Task A ALIAS 0x4b6940)
(A different worker from the "Worker BF" section above; both ran at the same time.)
* **Counts**: NavMap 71 -> 74/90.  New MATCHes: std::_Tree<_Tmap_traits<int, CLocation*, ...>>::_Min 0x4a4ff0
  (comment annotation; it appears once the location multimap is iterated), ??_GCDrawingPrimitive 0x4a9a20 and
  ??_GCDrawingText 0x4a9a40 (client views with noinline ctors, as CDrawingBitmap/Lines).  NavMap has no
  placeholder bodies any more.
* **UpdateLayers 0x4a9190** (STUB, complete body): clears the "Locations" layer (its objects are unlinked into a
  local `sAutoList* old` list and deleted at the end), draws each land location of CTerrain::m_locations
  (game/Locations.h, now included) as a rotated tga CDrawingPrimitive, then the mission's location labels
  (unit class 0x197, +0xa4..0xb0 start/end date and time against CGameSim::m_time) as bitmap + CDrawingText.
  Compare forms that match: `!(x < c)`, `!(x > c)` (both loops).  `char file[MAX_PATH]` gives the frame.
  Open: the original stores the zero sPoint fields as **integers**.  At disp8 offsets it uses `mov [esp+x], 0`,
  and at disp32 offsets `xor eax/ecx/edx` plus register stores.  cl never does this for float `= 0` stores
  (checked: `*(int*)&f = 0` gives the register form).  The same pattern blocks MakeMapQuad 0x4a31d0 and
  DrawShape 0x4a61a0.  Writing every zero as an int store makes cl keep 0 in esi for the whole function, which is
  worse; the original's per-group eax/ecx/edx zeros are unexplained.  Also open: the w/h division scheduling
  (`/ (double)zoom` keeps the order) and the date term load order.
* **DrawTerrain 0x4a66e0** (STUB, same length, ~81% aligned): equator/Greenwich lines, the four scale bars (MakeMapQuad +
  DrawPrimitive) and the degree labels (MenuFont slot 2, `g_pMenuFonts->GetFont(4)` inlined here, while
  UpdateLayers calls 0x403e50; the CMenuFontList view now has the inline body).  The 2^23 trick is written
  in place (`*(int*)&step &= 0x7fffff`).  Open: stack slots of lonL/latB/sx/sy (the original shares sx with dLon).
  Separate u0/u1 temporaries help.
* **DrawContacts 0x4a6c20 / DrawUnits 0x4a8990** (STUBs, complete bodies; the same call and branch sequence as
  the original).  The sUnitContact view gained +0x04 next, +0x34 report time, +0x108 side, +0x110 marker flag,
  +0x120 vector length, +0x124 lifetime; SDisplayInfoV +0x04 the shape material.  TU-local declarations:
  SecondsBetween 0x4b83b0, IsLandType 0x467340, GetContactClass 0x47b6b0, g_pContactList, g_pSourceContact,
  g_pSim, g_MissionStartTime, and a GameplaySettings view (`m_bSwitch[8]` = NoMapUpdate) with a plain
  GetGameplaySettings declaration (jmp thunk).  A `bool naval` local is needed (byte store + dword push).
  Caching `own = g_pOwnContact` gives the merged tail pushes.  Open: register/slot allocation (DrawContacts),
  and DrawUnits' `kind != 0` arm is an int setne (the original tests al).
* Task A: see re/archive/docs/alias-decisions.md "Worker BF-2 (Task A: two bool returns)".  IsWireGuided and
  IsSelectedWeaponManned are bool.  Mission/MisFight.cpp IsSelectedWeaponManned 0x4c04a0 STUB -> MATCH.
* Not attempted (no time left): NavMap near misses 0x4a3eb0, 0x4a4480, 0x4a4820, 0x4a9a60, 0x4a7190, 0x4a61a0, 0x4a31d0.

## Worker BG (EndTool; integer zero stores = inline memset)
* **Counts**: NavMap 74 -> 75/90 (MakeMapQuad 0x4a31d0), MapTools 95/99 (unchanged; Finish 0x4aad00 now
  matches without its written-out EndTool).  `sh3recheck.py Menu`: 0 TUs with losses.  Relink OK (expected
  failures=1, <= 951), `progress.py` 0 CONFLICTs.  No FITTED constructs, no pins.
* **CMapTools::EndTool (MapTools.h)** is `if (m_cur != -1 && m_tools[m_cur]) m_tools[m_cur]->Deactivate();
  m_cur = -1;` (unconditional reset).  Finish 0x4aad00 and CancelTool 0x4aaf80 now call it.  Clear 0x4aafc0
  keeps the store conditional in the original: `if (m_cur != -1) EndTool();` (`if (IsActive())` and
  `Finish(true)` match too).  NavMap does not use EndTool.  Line counts kept with blank lines.
* **Zero sPoint fields stored from xor-ed registers = `memset(&p.su, 0, 24)`** (codegen-recipes.md 17, probes
  in re/experiments/zerostore).  cl expands a memset of 32 bytes or less as `xor r,r` plus register stores,
  with a fresh xor per memset (eax/ecx/edx as they free up).  Later float `= 0` stores in the same block reuse
  a live zero register, which explains the register z/u/v stores of the later vertices.  Applied to MakeMapQuad,
  DrawShape and UpdateLayers.  MakeMapQuad also needed `out = q;` at the end of **each** branch: cl
  tail-merges the copies and then pushes esi/edi in the prologue like the original.
* DrawShape 0x4a61a0 (STUB, 807 -> 710 diffs): instructions now identical, only stack offsets differ.  The
  original has one more 4-byte scalar slot: frame 0x2c0, list at 0x30, p at 0x40, buf[400] at 0x130, with
  CThickLine at the top of buf.  Tried: line scoped in the if, p/list order, `list[5]` (649 diffs but list
  lands at the wrong offset, reverted), `(float)` zoom.
* UpdateLayers 0x4a9190 (STUB, 1446/27 -> 337/2): open: the original divides w first (`fdiv st(1)`, stored at
  once) and interleaves the c/pts[0]/pts[1] memset runs.  `(double)zoom` must stay (removing it, an int or
  double zoom, `(float)(...)`, w/h placement or moving c after pts are all worse).
* Other Menu STUBs with xor-register runs (scanned): only MapTools 0x4a9d50, and that is char-array aggregate
  initialisation (string padding), a different mechanism.  Outside Menu, SH3/Pages/MenuMovie.cpp MakeQuad
  0x449330 probably needs both the memset form and the per-branch copy.
* Tried without success: DrawScale 0x4a4480 (renaming h/u0/u1/s changes nothing; still 9 bytes).

## Worker BH (last unwritten functions; Menu near misses)
* **Counts**: Menu 7 -> 8/9 (CMenu::Update 0x4ad920), PeriscopePage 16 -> 17/17 (OnButton 0x4ae1b0), SoundSM 14 -> 15/16
  (CUboatStateAction::Execute 0x494d00).  Every Menu function now has a body.  MapTools 0x4a9d50 824 -> 12 byte diffs.
  Relink OK (expected failures=1), `progress.py sh3exe` 0 CONFLICTs.  No FITTED constructs, no ordinal pins.
* **cl 13.10 splits a variable's live range**: one source variable can live in a register for one stretch and in its
  own stack home for another (Update 0x4ad920: `nav` is ebp for the SetCommandsColor calls and [esp+0x20] for the
  read at the end, both set together).  Two variables written for the two homes give a different allocation; one
  variable matches.  Also seen: `this` in ebp in a loop and re-read from its spill after a call block (Fill 0x4a9d50).
* **Inline accessors stop global caching**: with `GameInfo()` (an inline returning g_pGame->m_sim->m_pGameInfo) cl
  reloads g_pGame at every test of a long condition chain; spelled out (macros `SND_SIM`/`STATE`/`CAREER` over
  `g_pGame->m_sim->...`) cl keeps g_pGame in ecx and reloads it only on the paths that made a call, like the original
  (SoundSM 0x494d00).  Also: `if (...) return true;` chain (mov al,1 tail) rather than one `return a || b ...`.
* **Per-call local arrays**: Update passes a fresh `int cmds[] = {...}` in its own block to each SetCommandsColor call;
  cl packs the arrays (and scalars) into shared slots, which a single reused `int cmds[4]` does not reproduce (frame
  0x28).  The officers' orders are read through a sub-struct pointer (`SOfficerOrders* orders = &sim->m_7f0->m_nav`,
  `lea edi,[ai+0x48]`).  The binding loop needs `unsigned int id = m_cmdItem[i];` (strength-reduced pointer walk).
* **Declaration order of initialised arrays sets the schedule of their stores** (Fill 0x4a9d50): `int types[11]`
  declared before `char names[11][20]` (392 -> 12 bytes); `int n = 1946 - g_subAmmoCfg[types[j]].m_year[0];` before
  the `start` pointer gives the index-form load + lea of recipe 13 and the frame.
* x87: `!(depth < -15.0f)` as the last term of an && chain gives `test ah,5; jp <true>` (SoundSM "Stalker"/"Prey").
* PeriscopePage.cpp now includes Game.h/_pending_game_decls.h itself (like PeriscopeView.cpp) with its own CTDC view
  (+0x64 range, +0x68 AoB, +0x6c speed, +0x70 edit value, ApplyObservation 0x4b6c50), CSubTargeting
  (SetObservedBearing, FindContactInView), CGameInfoTorpedo (s_head/s_current) and an SPeriscopeViewP cast view of
  CPeriscopeView (+0x14, +0x18 tube states, +0x7c/+0x80, +0x1c4).  All 16 earlier matches kept.
  OnButton's switch cases 1, 2, 3 come before case 0 in the jump-table bodies (source order 1, 2, 3, 0).
* Names introduced: `void CPageRecognitionManual::ShowContact(sUnitContact*)` for 0x47a880 (not reconstructed in
  SH3/Pages/PageRecognitionManual.cpp; name invented).  Menu.cpp declares the CWeaponStations/CGunTargeting
  predicates 0x4c0680/0x4bc030/0x4bc060 `bool` (the caller tests al): three new ALIAS entries against Mission's `int`.
* Tried without success: DrawShape 0x4a61a0 (dead scalars to get the extra slot: `len`, unused local, `int over`; cl
  drops them), DrawTorpedoes 0x4a4820 (operand order, macro instead of GameScene(), double temporaries, org in the
  condition), MenuCtlFactory 0x496f30 (item temporaries, chained assignment, float px/fi), PageLoading 0x4935b0
  (`r * i`, `i / len`, `dx * (r * t)`: cl always CSEs or reassociates), ListModelCtl 0x4af420 (`char* buf = m_buf`),
  CMapRuler::OnClick 0x4aa800 (goto/if, for(;;)+goto, while(a): all 49 bytes or worse), Menu Init 0x4ad510 (separate
  `id` variable for MnID: worse), Fill 0x4a9d50 tail (j/k outside the loop, `++index`, swapped n/start: unchanged).
  Ordinal sweeps flat for 0x4ad920 (before the fix) and 0x4a9d50.
* Requests: Mission/MisFight.cpp `IsSelectedWeaponEnabled` 0x4c0680 and MisUnitsConfig.cpp `IsAAGunManned` 0x4bc030 /
  `IsGunManned` 0x4bc060 should return `bool` (SH3 callers test al; same decision as IsSelectedWeaponManned, worker
  BF-2).  SH3/Pages/PageRecognitionManual.cpp: name 0x47a880 `void ShowContact(sUnitContact*)` (or tell Menu the
  real name).  Not attempted: NavMap UpdateLayers 0x4a9190, 0x4a3eb0, 0x4a9a60, 0x4a7190, 0x4a66e0, 0x4a6c20, 0x4a8990;
  MapTools 0x4ab710/0x4ad050; MapGrid 0x499280/0x49a4b0/0x49aa00; PeriscopeView 0x4b0ca0/0x4b1970/0x4b1000; PageLoading
  0x493a10; RadioReports 0x491a60 (looked only)/0x491f70; SoundSM 0x494be0; TerrainPal 0x4aff00.

## Worker BI (Task A ALIASes; NavMap / MapTools near misses)
* **Counts unchanged**: NavMap 75/90, MapTools 95/99, Menu 8/9, RadioReports 29/32.  No FITTED constructs, no pins.
  `sh3recheck.py` (117 TUs): 0 with losses.  header_guard: no regressions.
* **Task A** (re/archive/docs/alias-decisions.md "Worker BI"): Mission's IsSelectedWeaponEnabled 0x4c0680, IsAAGunManned
  0x4bc030 and IsGunManned 0x4bc060 now return `bool` (`return a && b && c;`, still MATCH), so Menu.cpp's
  declarations agree.  RadioReports' `GetUnitDepth` 0x4b8010 is now Logging's definition name (was GetDiffB4);
  the declaration takes `struct SUnitSim*` (cast at the call).  MisEvTrigObj calls 0x491980 `AreRadioReportsOn`.
  Menu.cpp's IsFlagSet46a/HasPendingFlags 0x4e4180/0x4e41a0 stay `bool` against gameinfo's `int`: a request to
  the gameinfo owner (bool bodies verified by a probe).  SH3/Pages/PageRecognitionManual.cpp now declares
  `CPageRecognitionManual::ShowContact(sUnitContact*)` 0x47a880 (not reconstructed there).
* **Ordinal sweep** (`sh3_ordsweep.py`, N = 0..63) over NavMap 0x4a3eb0, 0x4a61a0, 0x4a4480, 0x4a4820, 0x4a9a60,
  0x4a9190: flat (75/90 and the same byte counts for every N).  None of these is an ordinal tie.
* Tried without success (all byte counts unchanged unless noted):
  * DrawScale 0x4a4480 (h/u1 slots swapped): new v0/v1 for the second pair, block-scoped u0/u1, `float s, h`,
    `-h + m_scrRight`; `h` declared after `s` or as int is worse (75/308).
  * DrawSymbol 0x4a3eb0 and DrawShape 0x4a61a0 (frame layout of `line`/scalars): hw/hh/over (and sw/sh/alpha/lx)
    declared at function scope, the not-found branch first as an early return, `buf` at function scope,
    a trivial `~CThickLine() {}` or a declared copy ctor, if/else `over`, `int zoom` local, list/p order.  The
    frame is insensitive to all of them.
  * DrawTorpedoes 0x4a4820 (the original computes the scene origin before loading the torpedo position):
    operand order, `org` declared outside the `if`, `pos` pointer, wx/wz temporaries; re-reading
    `t->m_target->parent` instead of `obj` is worse (266/237).
  * Center 0x4a9a60: all 16 combinations of {`double cx` local, direct m_58} x {cx + hw, hw + cx} x {`double cz`
    local, direct m_60} x {cz + hh, hh + cz}: 280 (cx), 291 (cz), 305/306 (no cx).  The original loads m_60 once
    and copies it (`fld st(0); fadd st(2)`), and adds hw from memory to the dying cx; cl keeps cx and copies hh.
  * UpdateLayers 0x4a9190: the c/pts[0]/pts[1] memsets moved ahead of the fields (826) or the x/y stores moved
    after all the constant fields (609).
  * MapTools Fill 0x4a9d50: `++m_count` before Link (181), `char* name`, `cls` outside the loop, head pointer local.
  * CMapWaypoint::Draw 0x4ad050: `dist = 0` before/after sx/sy (95), `prev = p` before `dist += d` (159).  Calling
    MapTools' own `CEarthCoords::FastDistanceTo` 0x4ab260 (the same bit trick) instead of the spelled-out
    distance is not inlined by /Ob2 (552).
  * CMapRuler::OnClick 0x4aa800: the `goto top` loop with `m_drag` cached, nested ifs, or duplicated tail (62/75).
* Not attempted: DrawTerrain 0x4a66e0, DrawContacts 0x4a6c20, DrawAttackView 0x4a7190, DrawUnits 0x4a8990
  (its DIFF line is bound to ~CNavMapView), CMapRuler::Draw 0x4ab710.

## Worker BJ (Menu near misses after the restart)
* **Counts**: SoundSM 15 -> 16/16 (CUboatStateAction::IsBaseFar 0x494be0), TerrainPal 3 -> 4/4 (CTerrainPal::Update
  0x4aff00).  All other TUs unchanged (NavMap 75/90, MapTools 95/99, RadioReports 29/32, PageLoading 13/15, MapGrid 81/89,
  PeriscopeView 32/35, Menu 8/9, MenuCtlFactory 21/22, ListModelCtl 31/32).  No FITTED constructs, no pins, no header edits.
* **A conditional expression keeps a callee-saved push inside its region** (IsBaseFar): `m_dist = base ?
  m_pos.DistanceTo(*base) : FLT_MAX;` puts `push ebx` at the start of the recompute block, with a `pop ebx` on each arm
  before the jump to the shared tail, like the original.  The if/else spelling of the same store pushes ebx in the common
  dominator (before the m_player compare).  Restructuring the control flow (bool flag, inverted test, early return) did
  not do it.
* **Recipe 5 with a pointer variable** (IsBaseFar): the guard `!*(pl = (void **)&sim->m_7ec) || ... ||
  !((CLogbookView *)*pl)->m_player` makes the later `LOGBOOK(sim)->m_player` compare reload both m_7ec and +0x88 like the
  original.  `*&sim->m_7ec` and a `CLogbookView *lb` local are CSE'd (no reload).  Final test `return range >= m_dist;`
  (`test ah,1; jne`), not `!(range < m_dist)`.
* **Index form instead of a hoisted row pointer** (TerrainPal Update): `pixels[dst + x] = ...` in the inner loop (cl
  strength-reduces it after the inner-loop guard, `lea edx,[edx+eax*4]` after `test ebp,ebp`); `unsigned int* p = pixels +
  dst; *p++ = ...` gave the ebx/ebp swap and branchy __min.
* **2^23 float trick through an int pointer** (DrawTerrain 0x4a66e0, still STUB): `int* pLon = (int*)&lonStep; *pLon &=
  0x7fffff;` keeps the mask before the ceil calls like the original; `*(int*)&lonStep &= ...` is sunk below them.  Only
  stack-slot assignment is left (frame 8 bytes smaller; `char buf[12]` in both loops gives 178 bytes but has no evidence,
  not kept).
* PageLoading LoadPath 0x493a10 (STUB): `float dx = ..., dy = ...; float len = __max(fabsf(dx), fabsf(dy));` matches the
  original's evaluation order (dx, dy, |dx| to memory), 290 -> 270 bytes.  Left: len and t2 live in memory in the original
  (the `len = |dx|` arm is an int copy); MaxF if/ternary/operand-order forms flat.
* Tried without success (byte counts unchanged unless noted):
  * MapTools Fill 0x4a9d50 (12): int locals for the type / year / name ctor arguments (A1-A3: 770-950), `char* name =
    names[j]` (962), ctor init-list / `char*` name / `sAutoList*` item, `++` forms, `j <= 10`, swapped `||` order (27),
    `year - *start == k`, j / k / index / `self` declared at the top.  The two diffs (reload order after the `new` block,
    store order of the two outer IVs) look like one swapped IV creation order; no spelling moved it.
  * NavMap DrawScale 0x4a4480 (9): combined/forward declarations of u0/u1/s (all orders), int height local, `0.5f / range`,
    operand orders of the h terms, h through a pointer.  Slot order is insensitive to declarations.
  * NavMap DrawShape 0x4a61a0: the original's frame has a 0x80-byte gap between p[] (ends 0x130) and the CThickLine
    (0x1b0, top of the frame, overlapping buf[400]) plus one extra scalar slot at 0x28; `__declspec(align(8/16))` on line
    (1004/1025), a bare block around line / line+p (710/918).
  * RadioReports Update 0x491a60 (11): `if (m <= 60 && (...)) return; if (on) ...` (68-76), `0x1065 + m_54`, `id +=`,
    `CMenuStrings*` / `CLogbook*` / `char*` temporaries (26-57), `this->`.
  * MenuCtlFactory 0x496f30 (5): `(x - dx) + i * w`, `w * i`, `(float)i * w`, px / py locals (px hoisted out of the loop: 89).
  * PeriscopeView CanZoomOut 0x4b1970: `-cos`, `-(float)(...)`, `(float)cos`, no outer cast: cl always folds `-(a) + b`
    to `b - a` (fsubrp); the original also loads the own speed onto the FPU (ours copies it as an int).
  * PeriscopeView SaveScrollOrigin 0x4b0ca0: `*&scale->name`, a `char**` name pointer, `scale` local before m_08,
    MenuItem* members m_08/m_0c/m_10: cl still caches 0 in ebp.
  * Menu Init 0x4ad510: a second `val = 0` (statement, comma expression, through a pointer) costs 440 bytes (0 in ebx).
  * MapGrid 0x499280/0x49a4b0/0x49aa00: `char buf[9/12/16]`, buf in the `if` block, the tables in an inner block: frame
    unchanged.  In the original tB (not tC) follows tA at 0x10 and buf is at 0xec.
* Not attempted: UpdateLayers 0x4a9190, DrawSymbol 0x4a3eb0, DrawTorpedoes 0x4a4820, Center 0x4a9a60, DrawAttackView
  0x4a7190, DrawContacts 0x4a6c20, DrawUnits 0x4a8990, RadioReports AddContact 0x491f70, MapTools 0x4ab710/0x4ad050/
  0x4aa800, PageLoading AddSegment 0x4935b0 (looked only), ListModelCtl 0x4af420.

## Worker BK (codegen-recipes item 20 on the Menu near misses)
* **Counts**: PeriscopeView 32 -> 33/35 (SaveScrollOrigin 0x4b0ca0).  All other TUs unchanged (NavMap 75/90, MapTools
  95/99, RadioReports 29/32, ListModelCtl 31/32, Menu 8/9, MenuCtlFactory 21/22).  No FITTED constructs, no pins, no
  dummy references left in the source, no header edits.  Line numbers kept everywhere (checked against the baseline).
* **SaveScrollOrigin 0x4b0ca0 MATCH: a CSE'd constant also competes for a callee-saved register.**  cl cached 0 in ebp
  (push ebp for every FindByID 0 argument, cmp against ebp).  Calibration: dropping any one zero reference (one
  `m_focusable = 0`, non-equivalent) frees ebp, so the zero temp was just above the threshold.  Equivalent form with one
  zero reference fewer: `m_barY = m_bar ? m_bar->m_y : 0;` instead of the if/else.  Then the only diff left was the
  name reload after the 1.0 stores (recipe 5): `sscanf(((MenuItem*)m_08)->name, ...)` while the test keeps
  `scale->name`.  Applies wherever the original pushes `push 0` immediates and ours pushes a register.
* **DrawUnits 0x4a8990 (STUB, structural fix)**: the `kind != 0` arm is an inlined bool helper:
  `static inline bool IsKindShown(sUnitContact*, bool distant)` with if/return statements (one line, line count kept)
  gives the original's `setne al; test al,al`.  The plain ternary gives an int setne, `(bool)` casts give `movzx; test
  eax`.  Left: eax/ecx/edx naming (own position, marker, fade; the fade spelling is irrelevant, 4 forms) and the original
  pushes `naval` before the nested GetSideColor call (an inline argument expression instead of the `naval` local loses
  the byte slot and shrinks the frame).  Note: the sh3match DIFF line of 0x4a8990 and 0x4a6c20 is bound to
  ~CNavMapView, so vary.py byte counts are meaningless for them; use `sh3_regdiff.py NavMap.cpp DrawUnits 4a8990`.
* **RadioReports AddContact 0x491f70 (STUB)**: `float dist` (was double): the original compares with float constants
  (`fcom dword ptr` 1000.0f/3000.0f), 760 -> 758 bytes.  The 0x40 branch is an argument-order / stack-home difference
  (MSTATE(sim) loaded after the SIMSTR call), not a callee-saved rank.
* **How item 20 behaved** (calibration with a store to an extern global or a removed reference, then equivalent forms):
  * Confirmed (+-1 reference flips, an equivalent form exists): SaveScrollOrigin (constant zero temp, see above).
  * ListModelCtl Action 0x4af420: **not a reference count.**  `this` in ebp / prev in ebx where the original has the
    reverse.  A dummy store of `prev`, `len`, `this` **or a constant** (`g_dummy = 0;`) anywhere inside the first loop
    gives the original allocation exactly (only the dummy differs); a dummy store after the loop does not.  So the
    trigger is "the loop contains a store to global memory", not one more reference.  Equivalent forms that add a real
    reference (per-branch `n = prev`, `if (!(n = prev)) break;`) put `this` in ebx but move `len` below `prev` (29/33
    bytes, not kept).  Tried without effect: continue form, for loop, nested ifs, goto-top loop, `0.0f` literals,
    `n->m_time = n->m_time - dt`, an INetTextSink cast for RemoveLine, unsigned total, `strcpy(m_buf, "")`; a
    `static inline` / `__forceinline` PruneLines helper is not inlined (cl keeps it out of line).
  * NavMap DrawContacts 0x4a6c20: the original keeps `anySource` in bl from the entry (live-range split with a stack
    home, loop entered by a jmp into the body); ours keeps it in memory.  +1 and +2 dummy references to anySource (in
    the loop or before it) and declaration order do not give it a register, so it is not a rank gap.
  * NavMap CMapView ctor 0x4a81b0: `width` (2 references) takes ebx; the original leaves it in its slot although ebx is
    free.  A dummy reference, an inline helper for `m_width = width` or for LoadConfig, `*&width`, a pointer to width and
    an earlier `m_width` store do not change it; only removing a reference (`LoadConfig(ini, m_width)`) frees ebx, and
    then the push reads the member instead of the argument (8 changed lines instead of 31, not kept).  So the original
    sees fewer than 2 references or a higher cost threshold; unresolved.
  * Menu Init 0x4ad510: the original stores `val = 0` four times (two via `mov eax,0`, two immediates).  Adding the
    missing store before MnID makes cl cache 0 in ebx (sprintf loses ebx, 443 bytes); dropping one zero reference outside
    the loop (CommandsNb default, `!*p`) does not undo it, nor does an inline `memset(&val, 0, 4)` for either store.
    Dropping the dead GoBack store instead (130 bytes, the code up to 0x1b7 then matches) loses that store.  Unresolved.
  * Not register-choice cases (item 20 does not apply): MenuCtlFactory 0x496f30 (`mov ecx,eax` before an fstp;
    item local, pointer, operand orders tried), MapTools Fill 0x4a9d50 (registers identical; reload / IV store order;
    `int t = types[j]`, `*start + k`, `k + *start` tried), RadioReports Update 0x491a60 (ecx load before a push).
* Not attempted (time): NavMap DrawTerrain 0x4a66e0, UpdateLayers 0x4a9190, DrawScale 0x4a4480, DrawTorpedoes 0x4a4820,
  0x4a3eb0, 0x4a9a60, 0x4a7190; PeriscopeView 0x4b1970, 0x4b1000; MapTools 0x4ab710, 0x4ad050, 0x4aa800; PageLoading
  0x4935b0 / 0x493a10; MapGrid 0x499280 / 0x49a4b0 / 0x49aa00 (frame layout, per the earlier notes not register choice).

## Logic audit of the remaining STUBs (worker BL, 2026-11-03)
* **Method.**  A script (scratch, not kept) compiled each TU once and compared, per STUB, the multisets of
  call targets (resolved to addresses through the progress jsons, the IAT and the relink map), .rdata
  literal *contents* (float/double/string), globals with their offsets, immediates, `[reg+disp]` field
  displacements, conditional-jump families (eq/signed/unsigned/parity); then aligned the instruction streams
  (registers and esp offsets normalized) and listed every place where one jcc is replaced by a different one.
  Everything it flagged was checked by hand against the disassembly.  "verified" below means: every constant,
  immediate, call target and argument, field, x87 compare mask and branch was accounted for; what remains
  is the listed codegen class.  Integer `<`/`<=` slips with the same constant would only show as a
  jcc-replace, and none was left unexplained.
* **Logic errors found and fixed (3).**
  * PeriscopeView CanZoomOut 0x4b1970: constant `1.9417475f` (0x3ff88b2f); the original's literal is
    0x3ff88b44 = `1.94175f` (0x524dbc).
  * NavMap DrawAttackView 0x4a7190: `SignOf` was `v >= 0 ? 1 : -1`; the original is `v < 0 ? -1 : 1`
    (`mov -1; test ah,5; jnp`, the NaN case gives +1).  The leg offset was `x < 0 ? 0 : PI`; the original is
    `x >= 0 ? PI : 0` (`test ah,1; jne`, NaN gives 0).  Both compares now emit the original's form.
* **New MATCHes (Dials 16 -> 18/18).**  CDial::Load 0x4a1790: `char sect[16]` (was 12; the frame) and the
  sound-name copy `int k = 0; while (*p) { if (*p++ == ',') break; snd[k++] = p[-1]; }` (the original re-reads
  `p[-1]`).  CDial::SetAngle 0x4a14a0: `DialExp` declared `inline` in Dials.h (a COMDAT callee, so cl does
  not keep `flags` in ecx across the call: worker AV's IPA rule; DialExp 0x4a11e0 still matches) and
  `*cmd = drag && !(flags & DIAL_CMDONDRAG) ? 0 : m_cmd;` (the zero comes from `xor eax,eax`).
* Not fixed (tried): GetName 0x49f980 `||` chain / if-else / negated forms (65 -> 70); CanZoomOut own-speed
  as an inline float helper or a double (no change / worse); DrawAttackView `float one` for the 1.0 fmul.

| STUB | function | logic | remaining difference class |
|---|---|---|---|
| 0x491a60 | RadioReports Update | verified | **MATCH** (worker WQ, two merged call sites) |
| 0x491f70 | RadioReports AddContact | verified (0x2138 vs 0x213c is the frame) | frame (+4) / slot / register |
| 0x492a30 | RadioReports SendContactReport | verified | CSE (original re-reads sim->m_7ec->+0x88) / register |
| 0x4935b0 | PageLoading AddSegment | verified | x87 CSE (r * t recomputed) |
| 0x493a10 | PageLoading LoadPath | verified | slot (len, t2 in memory) |
| 0x496f30 | MenuCtlFactory CreateMenuButtonRow | verified | scheduling (`mov ecx,eax` before fstp) |
| 0x499280 | MapGrid AppendSub | verified | **MATCH** (worker BN, `char buf[5]`) |
| 0x49a4b0 | MapGrid AppendSub | verified | **MATCH** (worker BN, `char buf[5]`) |
| 0x49aa00 | MapGrid AppendSub | verified | **MATCH** (worker BN, `char buf[5]`) |
| 0x49b860 | MapGrid DrawSubGrid (enabled 2026-11-10 seventh sweep; the stub_49b860 placeholder is gone) | verified (all 14 args, colours +0x14/+0x18/+0x1c, m_color +0x28; re-traced against the listing) | register / slot (y in the cntY slot, nX in the nx slot; 209 bytes) |
| 0x49c270 | MapGrid DrawLabels | verified | scheduling (`lea ecx,buf`) |
| 0x49ca80 | MapGrid AppendSub (band table) | verified (calls, jcc; table values via g_gridBandsA) | addressing (row pointer) / frame |
| 0x49cd30 | MapGrid AppendSub (band table) | verified (as 0x49ca80) | addressing (row pointer) / frame |
| 0x49f980 | MapGrid GetName | verified (constants 67/-36.45/101/0/24.5/11.3, n < 72/81/90/99, n > 89) | block layout (append block placement) |
| 0x4a3eb0 | NavMap DrawSymbol | verified | frame / slot |
| 0x4a4480 | NavMap DrawScale | verified | slot (h/u1 swapped) |
| 0x4a4820 | NavMap DrawTorpedoes | verified | scheduling |
| 0x4a4ef0 | NavMap DrawCoarseGrid | verified | scheduling |
| 0x4a51f0 | NavMap GetContactLabels | verified | register / argument passing |
| 0x4a5a10 | NavMap AddBitmap | verified | scheduling / x87 (fchs+fadd vs fsubr) |
| 0x4a61a0 | NavMap DrawShape | verified | frame / slot |
| 0x4a66e0 | NavMap DrawTerrain | verified | slot |
| 0x4a6c20 | NavMap DrawContacts | verified (names: GetContactClass = GetUnitCategory 0x47b6b0, g_pSim typed CGameSim) | **MATCH** (worker BN) |
| 0x4a7190 | NavMap DrawAttackView | **fixed** (2 compares), otherwise verified; one unexplained `fmul 1.0f` | frame / register / x87 |
| 0x4a81b0 | NavMap CMapView ctor | **fixed** (worker BN: +0x2c gets `h`, not `width`; the audit missed it) | **MATCH** |
| 0x4a8990 | NavMap DrawUnits | verified (same name aliases as DrawContacts) | **MATCH** (worker BN) |
| 0x4a8e40 | NavMap CreateMapViews | verified | register rotation (worker BO: 10 -> 6 bytes) |
| 0x4a9190 | NavMap UpdateLayers | verified (constants rechecked, worker BO) | scheduling (memset runs; w division fixed by worker BO) |
| 0x4a9a60 | NavMap Center | **fixed** (worker BO: the double 1/120000 constant), otherwise verified | x87 |
| 0x4a9d50 | MapTools CSubTypeList::Fill | verified | scheduling (IV store order) |
| 0x4aa800 | MapTools CMapRuler::OnClick | verified | loop rotation |
| 0x4ab710 | MapTools CMapRuler::Draw | verified (re-traced by worker BO: all args, compares, fields) | x87 operand order (frame fixed by worker BO) |
| 0x4ad050 | MapTools CMapWaypoint::Draw | verified | scheduling (store between fld and fadd; 95 -> 32 bytes, worker BO) |
| 0x4ad510 | Menu Init | verified | register (cached zero) |
| 0x4af420 | ListModelCtl CNetChat::Action | verified (`this+0x187` = `buf+0x188-1`) | register / addressing |
| 0x4b1000 | PeriscopeView UpdateDisplay | verified (all ten `strcpy(.., "-")` present; cl folds 3 of the word stores) | literal copy form (generic strcpy loop in the original) / register |
| 0x4b1970 | PeriscopeView CanZoomOut | **fixed** (1.94175f; worker BN: PI 3.1415925f, the audit missed it) | **MATCH** |

All 37 remaining STUBs were logic-verified at the time of the audit (none unverified).  Worker BN found two
misses (CMapView ctor, CanZoomOut PI), so "verified" is not proof; 30 STUBs are left after worker BN.

## Behaviour fixes (logic errors corrected)
Source changes that alter what the code computes, as opposed to codegen shape.  Each one was re-checked against
the vanilla disassembly (worker BM, 2026-11-03).  Literal values are the bit patterns in `sh3.exe.vanilla`.
* **PeriscopeView CanZoomOut 0x4b1970**: the time-to-target term used `1.9417475f` (0x3ff88b2f); the original
  multiplies by `1.94175f` (`fmul dword ptr [0x524dbc]` at 0x4b1b24, .rdata 0x524dbc = 0x3ff88b44).  The value
  written to TDC +0x70 was 1.3e-6 (relative) too small.
* **NavMap DrawAttackView 0x4a7190, SignOf**: was `v >= 0 ? 1 : -1`; the original is `v < 0 ? -1 : 1`
  (`mov [esp+x],-1; fcomp [0x51daac] (0.0f); test ah,5; jnp` skipping `mov [esp+x],1`, at 0x4a72b4/0x4a72cf
  tube offset, 0x4a732b/0x4a7335 track angle, 0x4a76c1/0x4a76cb sin term).  Differs only for NaN input
  (original +1, old source -1).
* **NavMap DrawAttackView 0x4a7190, leg offset**: was `x < 0 ? 0 : PI`; the original is `x >= 0 ? PI : 0`
  (`fcomp [0x51daac]; test ah,1; jne` to `fld [0x51daac]`, fall-through `fld [0x528e9c]` = 3.1415925f, at
  0x4a78db..0x4a78f0).  Differs only for NaN input (original 0, old source PI).
* **NavMap CMapView ctor 0x4a81b0, +0x2c (`m_width`)** (worker BN): was `m_width = width;`; the original
  stores the viewport height `h` from GetViewport (`mov eax,[esp+0x1c]` at 0x4a81e9 with two GetViewport
  arguments still on the stack = the `id` slot reused for `h`; `mov [esi+0x2c],eax` at 0x4a821a).  The ctor's
  `width` is only the LoadConfig map index ("Map%d").  LoadConfig overwrites +0x2c with PixPerUnit, so the
  difference shows only when `ini` is NULL.
* **PeriscopeView CanZoomOut 0x4b1970, PI** (worker BN): was `3.1415927f` (0x40490fdb); the original compares
  and subtracts with `3.1415925f` (`fcom`/`fld dword ptr [0x528e9c]` at 0x4b1a73/0x4b1a86, .rdata 0x528e9c =
  0x40490fda, the NavMap/MapTools literal).  1 ulp.
* **MapTools CMapRange::Draw 0x4abb80 / CMapAngle::Draw 0x4abf50, arc step** (worker BE): was `0.0872665f`
  (0x3db2b8c7); the original pushes `0.08726646f` (`push 0x3db2b8c2` at 0x4abde3 and 0x4ac223).  5 ulp; the
  same literal is used by NavMap 0x4a7190/0x4a7ec0.
* **PeriscopeView UpdateDisplay 0x4b1000 / CanRaise 0x4b1710, rad-to-deg** (worker AU): was `57.29578f`
  (0x42652ee1); the original's literal is `57.295784f` (`fmul dword ptr [0x528f34]` at 0x4b104c and 0x4b1896,
  .rdata 0x528f34 = 0x42652ee2).  1 ulp.
* **NavMap Center 0x4a9a60, map-units-to-degrees factor** (worker BO): the six range tests used the double
  literal `8.333333e-06` (0x3ee179ec91031bc8); the original multiplies by `fmul qword ptr [0x520aa0]` (8 times,
  e.g. at 0x4a9ab3), .rdata 0x520aa0 = 0x3ee179ec9cbd821e = 8.333333333333334e-06 = 1/120000.0 exactly as a
  double.  The old value was 4e-8 (relative) too small, so the +-180 / +-90 degree clamps fired at slightly
  different centres.  Now `8.333333333333334e-06`.  (The float uses elsewhere in NavMap, 0x528fec = 0x370bcf65,
  were right.)  Found by dumping every x87 .rdata operand of the Menu STUBs (scratch script) and comparing
  with the source literals: no other constant differs.
* Shape only (no behaviour change, listed because they look like fixes): Dials CDial::Load 0x4a1790
  `char sect[16]` (was 12; "Dial%d" with the dial indices used fits either, only the frame changed) and the
  `snd[k++] = p[-1]` copy loop (same result); CDial::SetAngle 0x4a14a0 ternary for the if/else and `inline
  DialExp`; RadioReports AddContact 0x491f70 `float dist` (was double: the original keeps the sqrt on the FPU
  and compares it with `fcom dword ptr [0x52650c]` = 1000.0f, so the compared value is the same); NavMap
  Center/Zoom `bool` parameters; `GetContactClass` -> `GetUnitCategory` (0x47b6b0, a rename).

## Worker BM (behaviour-fix list; near misses after the logic audit)
* **Counts unchanged** (no new MATCH): RadioReports 29/32, PageLoading 13/15, NavMap 75/90, all other TUs as before.
  No FITTED constructs, no pins, no header edits; line numbers kept (blank lines where a declaration moved).
* **DrawContacts 0x4a6c20** (STUB, 1075 -> 927 differing bytes, length 1296 -> 1271, the original's is 1270):
  * `anySource = anySource || source;` (was `if (anySource || source) anySource = true;`).  This gives the
    original's split range for the flag: `xor bl,bl` at entry, a jmp into the loop body, `mov bl,[esp+0x12]` on
    the back edge, and `mov [esp+0x12],bl` on the false path.  It also frees ebp in the prologue (m_78 was cached
    there).  Codegen-recipes item 20's counterexample "flag kept in bl from the entry" is this case: the cause is
    the assignment form, not a reference count.
  * The three `bool fill = source || c->m_bShowSensors;` locals are written inline as the GetContactLabels
    argument.  The original materializes them in bl (`xor bl,bl / mov bl,1`); a named bool got a stack byte.
  * `float dir[3]` is block-scoped in the two heading branches and in the own-boat block (there is no
    function-level array).  The original has the first branch's array at frame 0x28 and the shared one at 0x34;
    a function-level dir gave the two slots swapped, and a dir after the loop gave a frame 0xc larger.
  * Left: eax/ecx/edx rotations (the g_pOwnContact reload goes into ecx, a 6-byte mov instead of the
    original's `mov eax,[g]`, and the vtable temps), and the load order of the DrawVector arguments.  DrawUnits
    0x4a8990 has the same prologue rotation.  Its block-scoped dir did not help (806 -> 806/813).
* **RadioReports AddContact 0x491f70** (STUB, 758 -> 745): the radio report reuses `time` as well as `date`
  (`GetDateTimeFromSystemTime(.., &date, &time)`), so the frame is now 0x2138 like the original.  Left: the low
  slots (`this`, v, date/time) are 4 bytes lower than the original's, and the type/aspect slots are swapped.
* **PageLoading AddSegment 0x4935b0** (STUB, 56 -> 8): `m_path[..][0] = r * t * dx + x0; m_path[..][1] = r * i *
  dy + y0;`.  With `(float)i` spelled out in y, cl no longer CSEs `r * t`, and like the original it computes
  `fld st0 / fmul st2` and then `fmul st1`.  The expression is the same as the original's ((r * t) * d).  Left:
  the original does the fild of t before `1.0f / len` (ours afterwards).  Forms that also fix that,
  `t * (r * dy)` and `dx * (r * t)` (5 bytes), associate differently from the original's x87 sequence, so they
  were not kept.
* Tried without success:
  * DrawSymbol 0x4a3eb0: sw/sh/alpha/lx at the if-block scope, or `line` in its own block: identical code.  The
    original keeps `line` at the top of the frame (0x90..0x1a0) and does not overlap it with the dead scalars.
    Ours overlaps them, so this is lifetime packing, not scope.
  * MapGrid 0x499280: ours puts buf at frame 4, the tail of tA, overlapping it by lifetime.  The original
    orders tA, tB, tC and puts buf at the top (0xe4).  Not retried beyond analysis.
  * DrawScale 0x4a4480: h written in place of a variable (359 bytes, worse).  Slots: original u0 0, u1 4, s 8,
    h 0xc; ours u0 0, h 4, s 8, u1 0xc.
  * RadioReports Update 0x491a60: no `id` local, swapped operands, unsigned id, log pointer local (11-52).  The
    root is the register of the log pointer temp (original edx, ours ecx), which forces `mov ecx,edi` after
    `push esi`.
  * MenuCtlFactory 0x496f30: chained assignment / item temporary / cast / `w * i` (all 5 bytes).
* Not attempted (time): CMapView ctor 0x4a81b0, Menu Init 0x4ad510, MapGrid 0x49a4b0/0x49aa00, DrawShape
  0x4a61a0, DrawTerrain 0x4a66e0, CMapRuler::Draw 0x4ab710, 0x4ad050, UpdateLayers 0x4a9190, Fill 0x4a9d50,
  Center 0x4a9a60, CanZoomOut 0x4b1970.

## Worker BN (Menu near misses; item 20 note for DrawContacts)
* **Counts**: NavMap 75 -> 78/90, MapGrid 81 -> 84/89, PeriscopeView 33 -> 34/35.  Unchanged: PageLoading 13/15,
  MapTools 95/99, Menu 8/9.  30 STUBs left in Menu.  No FITTED constructs, no pins, no header edits (MapTools.h
  untouched); line numbers kept (every edit replaces the same number of lines).
* **DrawContacts 0x4a6c20 / DrawUnits 0x4a8990 MATCH: the own position comes from `GetCursorX()` /
  `GetCursorY()`** (0x4a5960/0x4a5980, `double x = g_pOwnContact->m_x; return MapToScreenX(x);`), inlined
  under /Ob2.  The `double` local of the helper is what moved the g_pOwnContact reload to eax and the vtable
  temps to the original's eax/edx order; writing that local in place
  (`double x = g_pOwnContact->m_x; ownX = MapToScreenX(x);`) gives the same bytes.  It also fixed DrawUnits'
  `naval` push order.  Lesson: when the original has a same-TU helper doing the same thing, try calling it
  (under /Ob2 it inlines, and its parameter/local copies change the IL).
* **CMapView ctor 0x4a81b0 MATCH (behaviour fix)**: `m_width = h;` (see "Behaviour fixes").  The "width in ebx"
  register note (worker BK, codegen-recipes item 20) was a misread: the original's `[esp+0x1c]` at 0x4a81e9 is read with two
  GetViewport arguments on the stack, i.e. the `id` slot that cl reuses for `h`.  A `volatile int width`
  parameter happened to give 1 byte (the slot offset), which is how it showed up.
* **MapGrid AppendSub 0x499280 / 0x49a4b0 / 0x49aa00 MATCH: `char buf[5]`** (was 8).  cl packs an 8-byte
  `buf` into the slot of a dead table (frame 8 bytes smaller); a 5-byte buf is not packed and goes to the top
  of the frame like the original's (0x49a4b0/0x49aa00 also match with 6 or 7; 0x499280 only with 5, so 5 is
  used for all three).  The tables' own order (tB/tC) followed automatically.  Renaming the tables does not
  change the layout (not a name hash).
* **CanZoomOut 0x4b1970 MATCH (behaviour fix)**: PI `3.1415925f` (see "Behaviour fixes") and
  `float v = (float)-(speed * cos(...)); *(float*)(tdc + 0x70) = v + dist / m_80 * 1.94175f;` (two statements on
  the original two lines).  With the negation in its own statement cl keeps `fchs` + `faddp` instead of folding
  to `fsubrp`; it also gives the original's aob spill and the own speed loaded with `fld`.  The PI mismatch
  showed up as the only relocation error once the bytes were equal.
* Tried without success:
  * PageLoading AddSegment 0x4935b0 (8): `r`/`t` declaration order, `r` / `t` outside the loop, implicit
    conversion, while loop, `1 / len`, `(1.0f / len)` inline in one or both lines (67), `t / len` / `i / len`
    forms (77), a pointer to the row (61), `r * t` in y (56).  The fild of t is placed before the fdiv only when
    `r * t` is CSE'd.
  * MapTools Fill 0x4a9d50 (12): a `types` pointer IV (976), a `names` row pointer (`nm += 20`, 930), `*start`
    first (817), `!=` loop test, `++index` / index in the for increment (22), a switch for the 4/5/8 test (18),
    `k + year` / `*start + k` in the item ctor, `++m_count`, the name ternary in a local (773).
  * NavMap DrawScale 0x4a4480 (9): separate v0/v1 for the second pair, `s` after BeginDrawPrimitive (312), u1
    before u0 (27); +1 dummy uses of h, s or u1 (31-36) move other slots.  Slots are not a reference count.
  * Menu Init 0x4ad510: a second `val = 0` in every spelling (separate `mn` variable, loop-level `val`, comma
    and chained forms, `val = cmd & 0`) caches 0 in ebx (29-42 instructions off); unchanged.
  * NavMap DrawTerrain 0x4a66e0: buf sizes 5/8/12/16 in each of the two loops (120-139 instructions off vs
    137); the frame difference is in the scalar slots (sx/sy, lonL/latB), not the bufs.
  * NavMap CreateMapViews 0x4a8e40 (10, not on the list): key in the loop, `i = 0` in the for, a string
    temporary; a `CIniFile*` local is worse (196).
* Looked at only (no attempt): CMapRuler::Draw 0x4ab710 (53%), CMapWaypoint::Draw 0x4ad050 (x87 scheduling),
  Center 0x4a9a60 (x87), DrawShape 0x4a61a0 (slots).  Not attempted: UpdateLayers 0x4a9190.
* Tool notes: vary.py byte counts are fine for 0x4a6c20/0x4a8990 once they match, but while they differ use
  `sh3_regdiff.py ... --regs` (the DIFF line binds to another function).  sh3_regdiff reads the original only up
  to the first `ret` near the end, so a function with an early `ret` shows a spurious "delete" tail.

## Worker BO (Menu STUBs, smallest first; constant audit)
* **Counts unchanged**: NavMap 78/90, MapTools 95/99, Menu 8/9, PageLoading 13/15 (no new MATCH).  No FITTED
  constructs, no pins, no header edits (MapTools.h untouched); line numbers kept everywhere (diffs are line-balanced).
* **Behaviour fix: Center 0x4a9a60** used the wrong double for 1/120000 (see "Behaviour fixes").  Method: every
  x87 `.rdata` operand and float `push` immediate of each Menu STUB in the original was dumped with its bits and
  compared with the source literals (DrawSymbol/DrawTorpedoes 0.3f/0.7f are `mov` immediates, checked; MapGrid
  GetName's 1.1111111405455043 is cl's reciprocal of the double 0.9f).  No other constant differs.  CMapRuler::Draw
  0x4ab710 was re-traced instruction by instruction (all call arguments, compare forms, fields): no logic error.
* **Byte counts mislead for x87 STUBs; score with `sh3_regdiff.py --nostack`.**  A change that fixes the frame or
  the operation order shifts every later stack offset, so vary.py's byte count goes up while the structure gets
  closer (CMapRuler::Draw: 500 -> 371 bytes but 31 -> 14 differing instructions; UpdateLayers 337 -> 347 bytes,
  102 -> 98 instructions).  Scratch runner used: like vary.py, scoring each variant by the number of `<`/`>`
  lines of sh3_regdiff --nostack.
* **Improvements (STUBs):**
  * CMapWaypoint::Draw 0x4ad050 95 -> 32 bytes: `float px = sx; sx = ...; float py = sy; sy = ...;` (each copy
    next to its own recompute) gives the original's interleaved int copies.  Left: `prev = p` between `fld d` and
    `fadd dist`, the `dist = 0` store before the sy fld, the final DrawLine's x push (dist/prev/temp forms flat).
  * CMapRuler::Draw 0x4ab710: frame and slots now right (14 instructions left).  The fast-sqrt input is its own
    variable (`float t2 = ...; float tick; *(unsigned*)&tick = (*(unsigned*)&t2 >> 1) + ...`, the original stores
    t2 and tick in different slots), `float px = sx0;` before stepX and `py` before stepY, `val += size` in the
    for increment (the original adds val after pos and before the test), steps written
    `(inv * dx) * (size * scale[0])`.  Left: cl evaluates `size * scale[0]` before `inv * dx` (the original the
    reverse); 7 parenthesisations / temporaries (`ux`, `sc`) tried, flat.
  * CreateMapViews 0x4a8e40 10 -> 6 bytes: `CMapView* v` set per case, `default: continue;`, one
    `g_mapViews[i] = v;` after the switch (the store tail's `mov ecx,[g_mapViews]` now matches).  Left: `lea` of key
    at the loop top and of &ini in case 0x25 use ecx (original eax/edx); case order, `int id`, if-chain, key/v
    scopes flat.
  * UpdateLayers 0x4a9190: `/ m_zooms[m_zoom]` (no zoom local, no `(double)` cast) gives the original's
    `fild; fdiv st(1)` for w.  Left: w stored at once and the three-way interleave of the c/pts[0]/pts[1] memsets
    (moving the memsets ahead of the fields, all five or three, is worse: 113-137).
* **Tried without success** (scored structurally unless noted):
  * PageLoading AddSegment 0x4935b0 (8 bytes): all 32 combinations of {t, i, (float)i} in x/y x definition order
    x `r * s` / `s * r`; double t / r / len; `f = i * (1 / len)`; `x0 + ...` order; a row pointer.  The fild of t
    never moves before the fdiv.
  * Center 0x4a9a60 (18 regdiff lines): the 16 {cx local, m_58} x {cz local, m_60} x operand-order forms: 17-18.
    The original keeps hh on the x87 stack for the whole function and adds hw from memory to the dying cx.
  * Menu Init 0x4ad510: a separate MnID variable, `val = 0u`, an `if (cmd) {...}` block instead of `continue`:
    all cache 0 in ebx (443-451 bytes).  The original's first two zero stores share a scratch `mov eax,0` (flags
    of `and esi,0xffff` still live), the later two are immediates.
  * Fill 0x4a9d50, DrawScale 0x4a4480: looked at only (restore order of this/k/j after the `new`; slot order).
  * DrawTerrain 0x4a66e0: not only slots: the first label loop also differs in registers (font call argument
    loads) and the original stores lonStep into dLon's slot; not attempted further.
* Not attempted (time): DrawShape 0x4a61a0, DrawSymbol 0x4a3eb0, DrawTorpedoes 0x4a4820, DrawCoarseGrid
  0x4a4ef0, GetContactLabels 0x4a51f0, AddBitmap 0x4a5a10, DrawAttackView 0x4a7190, CMapRuler::OnClick 0x4aa800 and
  the other TUs' STUBs.

## Worker WQ (Menu near misses; duplicated call sites)
* **Counts**: RadioReports 29 -> 30/32.  All other Menu TUs unchanged (NavMap 78/90, MapTools 95/99, Menu 8/9,
  PageLoading 13/15, ListModelCtl 31/32, MenuCtlFactory 21/22, PeriscopeView 34/35).  No pins, no header edits
  (MapTools.h untouched), no FITTED constructs in Menu.
* **RadioReports Update 0x491a60 MATCH**: the patrol-report block is written like the first (contact) block: `if (m > 60)
  { if (on) { int id = ..; ShowRadioMessage(..); } m_48 = ..; } else if (on && RandomInt(100) <= 5) { int id = ..;
  ShowRadioMessage(..); m_48 = ..; }`.  cl merges the two identical call sequences into one (the binary has a single
  call), but the IL had two, which moves the `ecx = &g_MenuStrings` load before the id push and the log-pointer
  `add ecx` before the string push (codegen-recipes item 20, "duplicated tails that cl merges").  The old goto form with
  one call was 11 bytes; two calls without the `int id` locals are 151.  Lesson: where the original has one call site
  reached from two branches, try writing the call in both branches.
* Tried without success:
  * CreateMapViews 0x4a8e40 (6): `g_mapViews[i] = v` per case (with break or continue: 10), an if-chain on an `int id` (43).
  * PageLoading AddSegment, MenuCtlFactory 0x496f30, Fill 0x4a9d50, DrawShape 0x4a61a0, Menu Init 0x4ad510,
    ListModelCtl 0x4af420, DrawScale 0x4a4480: looked at only (all heavily tried before; DrawShape's slot order: original
    over 3, b 4, a 8, hh 0xc, hw 0x10, y0 0x14, x1 0x18, x0 0x1c, dx 0x24, dz 0x2c; ours hw 4, b 8, dz 0xc, a 0x10, dx 0x14,
    hh 0x18).

## Worker W29A (item-29 re-audit of the +1 calibrations and FITTED constructs, 2026-11-04)
* **Counts unchanged** (NavMap 78/90, RadioReports 30/32, PageLoading 13/15, Menu 8/9, ListModelCtl 31/32, MapTools
  95/99). No header edits (MapTools.h untouched), no pins; line numbers kept.
* **NavMap DrawGrid 0x4a4620, FITTED `l / (double)sx` replaced.** The original converts the y cell count first, in its
  own statement: `fld sy; call ftol` at 0x4a473c..0x4a4740, before `fld sx; fdivr st(1)` (x0 / sx), with the int stored
  back into sy's argument slot and reused as the loop bound (ebx). Written `int ny = (int)sy; n = (int)(sx - ((int)(x0 /
  sx) * ny - x0) - 1.0f);` (same line), the plain float `l / sx` matches: the separate statement is also what keeps cl
  from sharing one reciprocal 1/sx between the two divisions. Swapping the multiply operands instead (`(int)sy *
  (int)(x0 / sx)`) does not (378 bytes), nor does `ny` used for the loop bound too (377). Still MATCH.
* Re-checked and kept (no real alternative found):
  * PageLoading Start 0x493ce0 `float *c = m_color` (FITTED): the original keeps the pushed sscanf addresses
    &m_color[0] (esi) and &m_color[3] (edi) and scales rgb as [esi], [esi+4], [esi+8] and alpha as [edi]
    (0x494071-0x4940a2). That is an address CSE, not a different variable; an rgb loop (`k < 3`) plus alpha, or a
    4-loop, are worse (498 bytes).
  * DrawContacts 0x4a6c20 `anySource = anySource || source;`: a source form, not a fit (the original's split range for
    the flag is what this statement compiles to); kept.
  * PageLoading AddSegment 0x4935b0 (8 bytes, STUB): the original fild's i once and multiplies `r * t` twice from the x87
    stack (0x493619 `fld st0; fmul st2`, 0x493631 `fmul st1`) for both x and y, so both rows read the same t and the
    same r; no other variable. The `(float)i` spelling in y remains the fit that blocks the r * t CSE.
* +1 calibrations re-examined with the item-29 lens:
  * RadioReports AddContact 0x491f70: in the 0xc branch the original holds `type` in ebx across the sprintf (used for
    `SIMSTR(type + 0x334)` at 0x4924ca and `v[1]` at 0x492519) and reloads `bearing`; ours holds bearing in ebx and
    reloads type. One dummy reference to type: 192 -> 76 regdiff lines, but then type outranks aspect (edi), i.e. the
    gap is less than one reference against aspect; +1 type +1 aspect: 120. The original's v[] stores and sprintf
    arguments read exactly the source's variables (v[3] = 0, v[4] = bearing from its own slot). Splitting `type = 1`
    per test (205) and `v[1] = type` before the sprintf (180): worse. Unresolved.
  * NavMap DrawScale 0x4a4480: slots original u0 0, u1 4, s 8, h 0xc. All four h reads (0x8c, 0xbd, 0x11a, 0x145) and
    the u0/u1 reads go to their own slots in the original too; u0/u1 are x87->int transfer slots (stored, then loaded
    into edx/ebp), so the frame rule for named locals does not order them. No misread.
  * NavMap DrawTerrain 0x4a66e0: the original reuses dead slots throughout (lonStep in dLon's 0x18, the masked latStep
    in iEnd's 0x0c, jEnd in x's 0x04, fLatStep in fLonStep's 0x14, j in i's 0x24, y in latT's 0x08) and its frame is
    8 bytes larger; besides slots, the label loops load x into edx before the pushes. No read of a wrong variable found.
  * Menu Init 0x4ad510: the three zero stores of the original all go to val's slot (frame 0x10: 0x4ad5cc, 0x4ad5dd with
    one push pending, 0x4ad623); no second variable. Unresolved as before.
  * ListModelCtl 0x4af420: the original's first loop has exactly our stores (`fst [esi+8]` for m_time) and calls; it
    spills `this` at entry (0x11). The "store inside the loop" trigger has no visible counterpart; unresolved.
  * CreateMapViews 0x4a8e40: eax/ecx/edx naming of `lea key` / `lea &ini` (scratch registers, not a rank or slot case).
  * Not re-attempted: DrawShape 0x4a61a0, CMapView ctor area (already MATCH), MapTools Fill 0x4a9d50.

## Emission order for fullcheck (2026-11-09, Pages PCH worker)

* **The library is not /Yu.** Its originals have the non-deferred `??_G` shape: ListModelCtl's ctor 0x4af200
  is followed directly by `??_G` 0x4af2c0, and each SaveMsgs ctor by `??_E` and `??_G` (re/archive/docs/pch-survey.md).
* **Gui/Dials.cpp, FITTED (ordering only):** CDial::Update is defined after its caller CGuiDials::Update,
  so the two blocks swap places. The FITTED note is at the end of the file, and the line count is kept.
  * Under /Ob2, cl compiles a caller right after its last-compiled callee.
  * CGuiDials::Load slips by one function, because it waits for the `??_H` it generates.
  * With the swap the order is 0x4a26c0, 0x4a2780, 0x4a2870, as in the original. A sweep of all 24 orders
    of the four tail functions found two other orders that also work.
  * Gui_Dials now passes fullcheck.
* **SoundSM is open.** The original has `?4CEarthCoords` 0x494a40, then the CSoundSMRegister ctor 0x494a70,
  then `??_GCUboatStateAction` 0x494bb0.
  * Defining IsBaseFar before the registrar ctor puts the `?4` (generated on its first use) in front of
    the ctor.
  * `??_GCUboatStateAction` still follows the stand-alone copy of the inline CUboatStateAction ctor,
    which our compile emits before the registrar ctor. The original inlines all the action ctors.
  * Tried: the ctor in-class, out-of-class inline before the registrar, and out-of-class inline after
    it; none gives the order. The source is unchanged.
* **SaveMsgs is open.** The original groups the inline virtuals of the three TSaveMsg instantiations by
  member: GetCreator/GetName x3, then OnReceive/OnSend x3, then GetObjectType x3. Our compile emits them
  class by class. This is not addressed.

## Worker NSW pass (2026-11-10)
* NavMap DrawTorpedoes 0x4a4820: MATCH (34 bytes before). Each origin component is read into a float local
  just before its own sum, origin first: `float o0 = org[0]; x = MapToScreenX((o0 + t[0]) * 10.0); float o2 = org[2];
  y = ...`. One local for o0 only leaves 11 bytes; both locals declared together are worse (255). Line count kept.
* DrawCoarseGrid 0x4a4ef0 (33 bytes, the zoom compare is scheduled one slot early): the flags expression inline in the
  call, in one statement, declared first or between r and l, as `<` with swapped arms: all unchanged; if/else is worse.

## Worker NM pass (2026-11-10): DrawCoarseGrid / DrawAttackView
* DrawCoarseGrid 0x4a4ef0: still 33 bytes. Original's int chain (cmp/setl/dec/and/add/or) issues one x87 slot
  later than ours, and at +0x9c it loads `mov edx,[esp+0x24]` before the fmul (ours after). All of these give the
  same 33 bytes: flags after sx/sy, between sx and sy, first, between l/t or t/b; `long` / `unsigned`; `flags = 0xf;
  flags |= ...`; a `bool` for the compare; m_zoom or m_84 copied to a local; `flags | 0xf` in the call; ox/oy
  locals. `0x30 + (lt) * 0x10` and if/else are worse (~170); l before r is worse (38).
* DrawAttackView 0x4a7190: **the two FITTED forms below were reverted by the coordinator** (no match, more byte
  diffs; kept here as measured leads only, NavMap.cpp is back to its previous state). Measured with them
  (2657 -> 2698 byte diffs; the byte count is not a good measure here, offsets shift.
  Structurally better: nostack-regdiff 665 -> 677 aligned, 116 -> 106 real hunks, 3307 -> 3339 of 3376 bytes):
  * `STorpTrack* t0 = tracks;` for every track-0 access (FITTED). The original stores the fire angle to
    tracks[0].angle, reloads it with `mov eax,[..]; push eax` for WrapAngle and stores the result back; with
    `tracks[0].` cl passes the value straight into the arg slot. Only the first two statements through t0 already
    gives the store; t1 for tracks[1] too is worse (110 hunks).
  * `CTorpedo* t = GetTorpedo(tube); CTorpedo* torp = t && t->IsKindOf(..) ? t : 0;` (FITTED; if/else is the
    same) gives the original's `je; mov [torp],ebx; jmp; mov [torp],0; mov ebx,[torp]`.
  * Frame slot map of the original (offsets from esp after `sub esp,0x3e8`), by aligning with our listing:
    0 tubes/a/turn/oz, 4 heading/step/(fabs a), 8 spread (byte +0xb), c side, 10 SignOf int temp/c/s/ox,
    14 len/course, 18 n/t, 1c torp, 20 stern, 24 nTracks, 28 tdc, 2c v[3], 38 origin[3], 44 tracks[7],
    290 pts, 2d8 line. Ours has 13 scalar slots, not 11: step and ox each get their own slot.
  * Registers: original edi = this, esi = tdc, ebx = 0 then tube then torp, ebp = stern; `n` is never in a
    register (`mov [n],eax` straight after CountSelected, `cmp [n],1`). Ours: ebx = tdc, esi = 0 then n,
    ebp = tube/torp, stern memory-only. Item 20: n outranks stern in ours.
  * No change to the frame (0x3f0): heading declared late (worse), `double step` (0x3f4), step before a,
    `int spread` (byte stores are kept by the original, so bool), `(float)fabs`, inline WrapAngle/AngleDiff
    (calls kept, +32 bytes, not kept: 116 hunks).
  * Also seen: the original keeps three products on the x87 stack for the mid point (`fsub st(2)` / `fsub st(1)`
    then two `fstp st(0)`). `double r = t0->radius` for the three mid lines is not it (ours then keeps r, not
    the products; 105 hunks, not kept). Next levers: the mid/end block form, n's register (make stern outrank n).

## Worker CJ (2026-11-10): DrawAttackView 0x4a7190 (NavMap 79, unchanged count; 2657 -> 2642 bytes)
* **Run time index (structure, evidence-based):** the original's last block is `xor ecx,ecx; test esi,esi; setne cl;
  fld [edx+ecx*4+0x8c]; ...; add ecx,0xb` with the `add` dead. `tdc->m_fParams[stern ? 12 : 11]` with a float array at
  CTDC+0x60 reproduces it (cl folds the +11 into the displacement and leaves the add); `m_fRunTime[stern != 0]`,
  `m_fParams[11 + (stern != 0)]` and `(&m_fTorpRunSpeed)[1 + ..]` do not. CTDC's view in NavMap.cpp now has a union of
  `m_fParams[13]` (+0x60) with the named m_fTorpRunSpeed / m_fRunTime. No behaviour change (index 11/12 = +0x8c/+0x90).
* **Track 0 mid/end (shape):** `mid = pos - radius * dir` and `end = len * perp(dir) + mid` are now written as a product
  pass followed by a sum pass (`mid[k] = radius * dir[k]; ... mid[k] = pos[k] - mid[k];`, `end[k] = ..*len; ...
  end[k] = end[k] + mid[k];`). This is the original's x87 shape: the first two products stay on the stack
  (`fsub st(2)` / `fsub st(1)`, two `fstp st(0)`) and the third is stored into mid[2] / end[2] and re-read. +26 aligned
  instructions, 2661 -> 2642 bytes. Not reached: the end[0] term (`fld s; fchs; fmul len` in the original, ours
  `fmul; fchs`; `len * -x`, `-(x * len)`, a negated local, `x = -d; x *= len` tried).
* **Registers (item 20 calibration, not applied):** one dummy reference to `stern` is enough to make it outrank n (n then
  stays in memory as in the original), but stern takes esi, not ebp, because the cached 0 still takes esi and tdc ebx
  (original: tdc esi, 0 / tube / torp ebx, stern ebp). +1..+3 dummy references to tdc, an if-form for tdc or tubes, and
  dropping the g_pOwnContact test (measurement) never give tdc esi. No code-neutral +1 for stern was found, so nothing kept.
* Spread loop: the original re-reads every pts[i][k] it has just stored (no forwarding) and counts n down in ebp;
  a `float* p = pts[i]` pointer gives the same code as the index form. Open.* `fmul [1.0f]` in the original's `pos[2] = side * 1.0 + origin[2]` (0x4a73fe): cl folds `side * 1.0f` in every
  spelling (local, const, inline, double), but `side * 10.0f * 0.1f` keeps it (the constants are combined after the
  x*1 identity; codegen-recipes.md item 36). In the real TU that form fixes the hunk but shifts the operand-order tie of
  the spread transform loop (x/y/p2 sums, item 11 ordinal ties): -8 aligned instructions, 2642 -> 2654 bytes. Not applied;
  apply together with a fix of the transform-loop order.

## 2026-11-10 fourth sweep (caller): parentheses sweep (codegen-recipes item 51)
A scanner over every non-MATCH function of the sh3.exe TUs (outside PageBarracks and the network pages) for redundant
parentheses: a left-associated `(a +- b) +- c` at the start of an expression, `a +- (b * c)`, `(a * b) op c`, a whole call
argument and a whole right-hand side in parentheses. 18 candidates (most in menucontrols, already checked by hB3), each
removed per function and singly:
* NavMap DrawCoarseGrid 0x4a4ef0 33 -> 27 (kept; still STUB): `(m_scrLeft + m_scrRight - (l + r) * sx) * 0.5f` and the y
  twin (the y line alone gives the gain; both written the same way). Left: the flags compare's slot in the x87 chain.
* No change or worse: MapTools CMapRuler::Draw 0x4ab710 (`(inv * dx)`), Locations 0x50c390, Sea 0x504b30, font 0x50e530,
  menucontrols DrawBitmapRotated 0x4cda70, MenuCheckBox::Draw 0x4d04d0, 0x4d2ae0, 0x4d3eb0.

## 2026-11-10 fifth sweep (caller): SoundSM and SaveMsgs emission order (measured, open)
* SoundSM (16/16; sh3.exe: ..., PlayNumber Execute, ??4CEarthCoords, ??0CSoundSMRegister, ??_GCUboatStateAction,
  IsBaseFar, Execute). Measured: the implicit `??4CEarthCoords` is generated right after its first user, so IsBaseFar
  defined before the register ctor (after PlayNumber's Execute) puts `??4` in front of the register ctor as in sh3.exe
  (IsBaseFar is then deferred and still follows). Left: `??_GCUboatStateAction` is emitted before the register ctor in
  every variant, because the user-declared ctor of CUboatStateAction is compiled as a standalone COMDAT (IL at its first
  use, the register ctor) before the register ctor, which is deferred by the implicit action ctors generated after it;
  that standalone ctor emits the vftable and `??_G`. Without the `new CUboatStateAction` line the rest of the TU is in
  sh3.exe's order (diagnostic). Tried, no change: user-declared `Name() {}` ctors for the four actions, the
  CUboatStateAction ctor out of line before the register ctor (plain or `inline`), `__forceinline`, `virtual
  ~CUboatStateAction()` defined at the end (plain or `inline`). A late inline called from that ctor is compiled right
  before it, after PlayNumber's Execute: the standalone ctor and the generated members (`??4CTypeID`, the implicit
  action ctors) have their IL at the TU end, ahead of the deferred register ctor. Lever still unknown: something that keeps the register
  ctor from being deferred, or defers the standalone CUboatStateAction ctor past it.
* SaveMsgs (40 order breaks) and game GameInfoSensor (20): in both originals the `TObjectCreator<..>` members
  GetCreator/GetName are the first functions of the object (SaveMsgs 0x495200..; GameInfoSensor 0x500c20, after the two
  runtime-class GetClassIDs), i.e. before every source function. Template members have their IL at the TU end, so either
  every source function is an end-phase function in the original (a /Yu PCH whose inline they all use, the page-TU
  pattern) or the creator's vftable is emitted early by a standalone template ctor (cl-emission-order.md "Template base
  ctor as the vftable trigger"). Not tried further (MessageNet headers are shared).

## 2026-11-10 fifth sweep (helper hA5): NavMap DrawCoarseGrid 0x4a4ef0 MATCH
NavMap 79 -> 80/90. Lines 1284-1287: `float r = (float)(m_mapRight * 8.333333e-06f);` and the same for l, t, b (FITTED
redundant casts, codegen-recipes item 56): the int flags chain then starts one x87 slot later as in sh3.exe. Partial:
r alone or r+l 13, l or b alone 29, t or t+b 27; `(int)` on flags, flags `| 0xf` in one statement (27), `(float)` around
sx (39).

## 2026-11-10 sixth sweep (caller): SoundSM and SaveMsgs emission order (measured, still open)
No source changed. Probes: a scratch compile of variant copies with the Menu flags (the TU's directory added as /I, so the
relative includes resolve), object COMDAT order against the progress addresses; marker functions (an in-place one, an
end-of-file one, and one deferred by a call to a function defined at the end) show which group each function is in.
* SoundSM, what the markers show: the implicit action ctors are generated after the register ctor, so the register ctor is
  deferred; the in-class `CUboatStateAction()` (and `??4CTypeID`) are compiled **in place at the end of the TU** (after
  an end-of-file marker, before a deferred marker listed at the top), and `??_GCUboatStateAction` follows that standalone
  ctor; the end phase is then `??4CEarthCoords`, the register ctor (sweep 1), IsBaseFar and Execute (sweep 2 when IsBaseFar
  is defined before the register ctor: it waits for `??4CEarthCoords`, which waits for `??4CTypeID`). So sh3.exe's order
  (`??4`, register ctor, `??_G`, IsBaseFar, Execute) needs `??_GCUboatStateAction` to be compiled in end sweep 1 after the
  register ctor, i.e. the standalone ctor deferred behind it, or `??_G` waiting for something compiled in sweep 1 after it.
* Variants measured (all with IsBaseFar moved before the register ctor unless noted): `__forceinline` ctor (unchanged);
  user-declared `Name() {}` ctors for the four DECLARE_SM_ACTION classes (only `??0CHasExtMsgAction` is still emitted
  standalone; all five `??_G` come in the end-of-TU group, before `??4CEarthCoords` and the register ctor: 4 breaks, the
  best so far, not kept: it is still wrong and invented); the same plus `__forceinline`; a `virtual ~CUboatStateAction()`
  defined at the end (`??_G` 39 -> 45 bytes: a user-declared dtor stores its own vptr, sh3.exe's `??_G` is the implicit
  dtor's shape, so the dtor is implicit); KERNEL_DEFER_OPERATORS with EngOperators.h after the classes, or a TU `operator
  new` early and `operator delete` after the register ctor (`??3` is compiled on demand before `??_G`, no effect on it;
  `??_GCTypeID` moves); a dead `(void)&CEarthCoords::operator=;` in the ctor (`??4` moves to the end-of-TU group, IsBaseFar
  and Execute come back to sweep 1, ctor and `??_G` follow Execute, the register ctor last: worse).
* SaveMsgs: under a /Yu PCH holding Kernel.h + IMessageNet.h (scratch StdAfx.h, the TU's first include replaced) the
  source functions (OnReceive/OnSend ...) are **still compiled in place first** and every template member follows them,
  so a PCH alone does not defer them (it would need a PCH inline in every source function, the page-TU pattern). An
  explicit `template class TObjectCreator<CSaveGameDataMsg, 0x1eb2>;` before OnReceive does not move the creator members
  either (template IL stays at the end). sh3.exe's per-creator order GetCreator, GetName (GetCreator first) is not the
  vftable's declaration order (GetType, GetName, CreateObject, vf03, GetCreator), so GetCreator is not emitted there as a
  vftable-only member: something in sh3.exe's source calls it directly. MisNet's 65 breaks are mostly the same
  TObjectCreator pairs (0x4c48d0-0x4c4aa0 in front of the Init functions), the same open question in the shared header.
* PageLoading AddSegment 0x4935b0 (8, unchanged): codegen-recipes item 56's redundant cast does not move the fild of t:
  `(float)(r * t)`, `(float)(r * i)`, both, `(float)(1.0f / len)`, `(float)(r * t * dx)`, `(float)(r * i * dy)`,
  `(float)(float)i`: all 8, identical code.


## 2026-11-10 seventh sweep (caller)
* **MapGrid DrawSubGrid 0x49b860 written**: the last placeholder body of sh3.exe (`stub_49b860() { menu_stub(..); }`)
  is replaced by the `#if 0` draft, re-traced against the listing (dx/dy, the padL/padT offsets, the two colour
  countdown loops, m_color reset to m_colors[0]); the annotation now sits on the definition, so it binds and every
  caller (DrawSquare, the DrawPart functions) still MATCHes. `x = x0` is declared before `y = y0` (the original loads
  x0 first; 211 -> 209 bytes). Still STUB: the original keeps cntY in edi from the entry and homes y in cntY's argument
  slot and nX in nx's slot; ours loads cntY at the loop and spills nX/dy into other homes. Measured, no effect: the
  four sum orders of nX/nY (canonicalized), `cntY--; if (!cntY)`, `cntY-- == 1`, a ternary colour store, while and
  count-down loops, `y = y - dy`, y updated before the colour test; +1/+2 dummy references of cntY, nX or x1
  (calibration only) move other values first.
* **SaveMsgs (55/55): order breaks 11 -> 8** with the new IMessageNet.h opt-in `MSGNET_CREATOR_GETCREATOR_FIRST`
  (ENGINE_HEADERS.md): template members get their IL in in-class declaration order, and every sh3.exe/EnvSim creator is
  emitted GetCreator, GetName, so GetCreator is declared before GetName in the original header (no direct caller exists:
  only the vftable slots reference these functions). The six creator annotations are reordered to the new emission
  order (sh3match binds identical copies in object order). Left: sh3.exe has all three creators before OnReceive (ours:
  after every source function, among the template members). Measured: the ctor as `Register(GetCreator())` defers the
  ctor but keeps the declaration order (not kept); GameInfoSensor with the opt-in: 6 -> 6 breaks (another set), not kept.
* **SoundSM (16/16): order breaks 2 -> 1.** The CUboatStateAction ctor is defined out of class `inline` right after the
  register ctor (FITTED): `??_GCUboatStateAction` then moves into the end phase. sh3.exe: `??4CEarthCoords`, register
  ctor, `??_G`, IsBaseFar, Execute; ours now `??_G`, `??4CEarthCoords`, register ctor, IsBaseFar, Execute. The same with
  IsBaseFar defined before the register ctor is worse (`??4CTypeID` and the ctor first, `??_G`, IsBaseFar, register ctor).
* Tooling: `re/archive/tools/sh3_variants.py` opens the TU in text mode, so on an LF file its restore writes CRLF (seen on
  PageEffects.cpp, restored from a byte backup). Use byte backups + cmp after it.

## 2026-11-10 eighth sweep (caller): SaveMsgs order, read against sh3.exe (no source change)
Our object (fresh compile, build/sw8/objorder.py) against the sh3.exe addresses: ours compiles the in-file CNetStream helpers
first, then OnReceive/OnSend x3 and **all three Serialize functions in place** (0x495d10, 0x495db0, 0x495e70), then the template
members (creators among them), the ctors, SaveMessages and CreateObject. sh3.exe: creators (GetCreator, GetName) x3, OnReceive/
OnSend x3, the TSaveMsg/TSaveNetMsg template members (GetObjectType, adjustors, ~TSaveNetMsg, `??_G`s), the TObjectCreator `??_G`s,
the ctors with their `??_E`/`??_G`, SaveMessages, CreateObject x3, and **only then the three Serialize functions**. So in sh3.exe
the Serialize functions are end-phase functions (after CreateObject, which waits for the ctors), and none of the stream helpers
they call is in the TU's range (ICF-folded into another TU's copies or emitted elsewhere): the helpers had their IL after the
Serialize functions in the original (a later header, or PCH inlines). The creators-first part is still unexplained; any lever
has to defer OnReceive/OnSend as well, since they follow the creators.

## 2026-11-11 ninth sweep (helper hB9)
NavMap 80 -> 81/90, PeriscopeView 34 -> 35/35. sh3recheck NavMap / PeriscopeView before and after: 0 lost; full sh3recheck 0
losses. No header changed, no logic change.
* **NavMap DrawScale 0x4a4480 MATCH (9 -> 0):** u0/u1 are one array `float u[2]` (sh3.exe keeps them in adjacent slots, u[0]
  below u[1]; as scalars cl put h between them). Look for this when two scalars used as a pair sit in adjacent slots in the
  original frame and the item-29 counts do not explain the order.
* **PeriscopeView UpdateDisplay 0x4b1000 MATCH (705 -> 0, 1207 bytes):** the "-" literal reaches strcpy through a local pointer,
  `const char* dash = "-"; strcpy(m_texts[k], dash);`. The strcpy intrinsic is expanded before the pointer's value is
  propagated, so cl emits the generic byte loop with the literal's address as an immediate (`mov eax,0x529be4`), as sh3.exe
  does; with the literal in the call it folds to a word store. A TU-local `static const char[]` gives the same code but moves
  the data into the TU's .rdata ahead of s_colorUp (3 functions lost their reloc match): the original is a literal.
* Measured, not kept: NavMap Center 0x4a9a60 (280): sh3.exe keeps m_58 / m_60 as consumable CSE temps on the x87 stack (`fadd
  [hw]` consumes cx for r; `fld st(0)` / `fsub st(1)` for t/b); a named `double` is never consumed by cl, and without it cl
  reloads the member (no CSE): nocx, comma, operand orders, an inline span helper (280-306). MapGrid DrawLabelsAD (16):
  argument forms of the sprintf (8 spellings) compile identically. MapTools CMapWaypoint::Draw 0x4ad050 (32): `dist = 0`
  before sx and `prev = p` before `dist += d` (sh3.exe's store slots): no / worse. PageLoading LoadPath 0x493a10 (270): out/
  prev/cur as scalar pairs: no.

## 2026-11-11 tenth sweep (helper hB10)
No Menu\ source kept changed (the kept changes are in menubase\, see its TU map); every variant run restored and
hash-checked. Measured dead ends (do not repeat):
* MapTools CMapRuler::Draw 0x4ab710 (371 B, mostly a 1-byte shift: sh3.exe computes the fast-sqrt `tick` in ecx, a 6-byte
  `add ecx,imm32`, ours in eax): six spellings of the bit trick (unsigned/int casts, a `ti` local, `/ 2`, a pointer, the
  constant first) and five forms of the step products (`stepX = inv * dx; stepX *= ..`, no parentheses, `(float)` casts,
  swapped factors) give identical code or worse. The loop body loads `stepX` before `px` (sh3.exe: px first, `fld [px] /
  fadd [stepX]`); `px = px + stepX`, `px = stepX + px`, and declaring the steps before / after px/py change nothing, so
  the commutative load order is not the declaration order (contrast menubase DrawFrame, where a CSE temp fixed it).
* MenuCtlFactory CreateMenuButtonRow 0x496f30 (5 B, `mov ecx,eax` before the `fstp [esp]` of the MoveTo x): a
  `MenuItem* b` local (two spellings), `(items[i] = ..)->MoveTo`, `x - dx + i * w`, `(float)i * w`: identical code.
* NavMap DrawTerrain 0x4a66e0 (196 B): frame_map shows 2 of 93 accesses in the original's slots and an 8-byte larger
  original frame (0x13c); the original shares sx with dLon/lonStep and puts lonR with x/jEnd, latT with y. Not attempted
  beyond the map (many interacting block scopes).
* frame_map overview of the largest DIFFs (accesses at the original offset): DrawShape 10/137, AddBitmap 67/86 (pos/crop
  SPLIT: candidates for item 64), UpdateLayers 109/122 (c/pts SPLIT), DrawSymbol 51/58, RadioReports AddContact 7/17,
  SendContactReport 5/5, MapGrid AppendIrregularSquareA 17/17 and AppendIrregularSquareBC 15/15 (their differences are not in the
  frame), MapRuler Draw 99/107.

## 2026-11-11 tenth sweep (caller): PeriscopeView emission order (measured, open)
* PeriscopeView 35/35 fails fullcheck at 0x4b1c20 only: our object has DrawScale after Update (end phase), sh3.exe in
  place between UpdateTicks and Draw (CPeriscopeKeys' ctor 0x4b20e0 references nothing, so it is in place in sh3.exe and
  so is DrawScale before it). Cause: DrawScale's function-local `static sMaterial s_material(..)` (guard 0x554690, atexit
  thunk 0x51ca20 = `mov ecx,0x5545e8; jmp [__imp_??1sMaterial]`). Probes (scratch, /O2 /Ob1 and /Ob2): a function with a
  local static that has a destructor is always deferred (it references its `$E` atexit thunk, compiled after the sweeps):
  dllimport / plain / virtual / inline / noinline dtors, `= M(1)` copy-init, two statics, the static in an inline,
  `static inline` or `__forceinline` helper (the helper and its users defer), a file-scope dynamic object before it, flags
  /EHsc /GX /Zi /Z7 /Gm /Gy- /GF: all deferred. Only /Og- compiles the thunk right after its function (code changes). Same
  open case as SH3Collisions DamageEffects::Explode. Deferring Draw..Update instead would need a FITTED late reference in
  seven functions (not done).

## 2026-11-11 eleventh sweep (helper hB11)
NavMap 81 -> 82/90 (DrawShape 0x4a61a0 MATCH), DrawSymbol 186 -> 6, AddBitmap 497 -> 24 bytes. sh3recheck NavMap before and
after each kept change: 0 lost; vftable_check on a fresh NavMap object: 0 mismatched slots. No header changed, no logic
change. SaveMsgs.cpp not touched (the caller's).
* **DrawShape 0x4a61a0 MATCH (710 -> 0), two frame pieces read from frame_map with the packer rules (items 64/67/69):**
  (1) sh3.exe's dx/dz sit at 0x30/0x38 with an unused dword between them: the scaled direction is one `float d[3]`
  (`d[k] = s * dir[k]`, d[1] dead; 710 -> 3, frame 10/137 -> 135/138, the original's one-dword-larger frame);
  (2) `char buf[128]` at function scope: sh3.exe has buf at 0x13c and the CThickLine at 0x1bc, i.e. not packed together
  (the old "line at the top of buf[400]" reading); a function-scope array is live over the whole function, so it keeps
  its own slot below the line (3 -> 0). buf[128/100/64] in the else block shrink the frame (worse). FITTED declarations.
* **DrawSymbol 0x4a3eb0 186 -> 6:** the same `char buf[128]` at function scope (sh3.exe buf at 0x20, line at 0xa0). Left:
  sh shares alpha's slot and alpha lx's (sh3.exe: sh with hh, alpha with lx). Measured, no help: alpha as an if/else, as
  the inline ternary, declared before sw; sh before sw; no lx / lx in the labels block (62); hw/hh and/or sw/sh as
  two-element arrays (12-49).
* **AddBitmap 0x4a5a10 497 -> 24:** sh3.exe negates the u offsets with `fchs` then `fadd u0` (cl folds `-(q) + u0` to a
  fsubr): `float du = -((x - m_scrLeft) / (r - x)); crop[2][2] = du + u0;` (and du2 for crop[3][0]) keeps the negation
  (size 1025 -> 1028, the original's). `(0.0f - q) + u0` gives 45; a positive local negated at the use folds again (321+);
  locals for the two v offsets as well: 25 (frame 92/92 but the crop[3][0] stores permute). Left (24): sh3.exe schedules
  the crop[0][3] fadd after two integer stores. Statement order (crop[0][3] after row 1, last), local positions (before pos
  / before crop), `v0 + q`, Rectangle operand orders: no better. The frame_map "pos/crop SPLIT" of the tenth sweep was the
  permuted array-element stores (item 64's split? case), not split variables.
* UpdateLayers 0x4a9190 (347, measured): the frame is the original's (109/122, the SPLITs are pts/c element stores of one
  line); the difference is the scheduling of the vertex initialisation (sh3.exe computes h right after w and interleaves
  the three memset zero stores of pts[0..2] with eax/ecx/edx). pts declared before c, w/h after c's init, explicit zero
  stores instead of the memsets (1448), c's init after the points (1336): no.
* DrawAttackView 0x4a7190 (2642): frame_map 35/224 with an 8-byte smaller original frame; not attempted further.
* GetContactLabels 0x4a51f0 (148): the late-fstp family (`fstp [esp+0x1c]` / `mov ecx,[esp+0x1c]` before the pushes,
  item 65), not attempted. CreateMapViews 0x4a8e40 (6): the lea registers of three address arguments, not attempted.

## 2026-11-11 eleventh sweep (caller): SaveMsgs as a /Yu user (measured, not kept)
Probe (scratch build/sw11/me/psm.py: Menu/StdAfx.h + StdAfx.cpp, a tu_options pch entry for SaveMsgs.cpp, the TU's includes
replaced by `#include "StdAfx.h"`; restored and hash-checked after every run):
* **Where a PCH inline's IL lands depends on the IL volume of the TU before it.** PCH = the define + Kernel.h + IMessageNet.h +
  GameplaySettings.h + two FITTED accessor inlines (GameSim, GetGameplaySettings): every source function still in place (the PCH
  IL came before OnReceive). Adding NetStream.h to the PCH: OnReceive/OnSend x3 (but AI OnSend) and the NetStream Serialize
  users deferred, i.e. the IL flush moved to between AI OnReceive and AI OnSend. A 10-statement pad function before OnReceive:
  unchanged; 100 or 400 statements: everything in place again (the flush moves *earlier* with more TU volume before it).
  Unused PCH headers (<algorithm>, <string>, <math.h>) change nothing. So the PCH-inline position is a volume threshold in the
  TU's own IL, not "the end of the TU".
* **Moving the TU's declarations (lines 14-167: CAIOfficersSettings .. the three message classes, plus CSaveStream) into the PCH
  defers every source function**: all three OnReceive/OnSend and all three Serialize now follow the template members, as the
  tenth sweep's reading requires. Not yet sh3.exe's order: the TSaveMsg/TSaveNetMsg members (GetObjectType, `??_E`, `??_G`) and
  the creators are compiled before the source functions (sh3.exe: creators, OnReceive/OnSend, then the TSaveMsg members), and the
  three Serialize follow OnSend directly (sh3.exe: after CreateObject). Adjacent descents 9 -> 12 (bound by the current
  annotations). Next lever: get the PCH flush after the template members (smaller TU volume, or the message templates' members
  waiting for a PCH inline such as SIDNet::IsNil), then Serialize into end sweep 2.

## 2026-11-11 twelfth sweep (helper hB12)
NavMap 82/90 unchanged (no new MATCH); DrawAttackView 0x4a7190 2642 -> 2465 byte diffs (exact identical instructions,
registers and esp offsets kept: 442 -> 659 of 872; the frame is now the original's 0x3e8, frame_map 35/224 -> 186/245),
DrawTerrain 0x4a66e0 196 -> 142 (exact 304 -> 319 of 419, frame size now the original's 0x13c). sh3recheck NavMap before
and after each kept change: 0 lost; vftable_check on a fresh NavMap object: 0 mismatched slots. No header changed, no
logic change in NavMap, TU line count and annotation lines unchanged. RadioReports untouched (measured only).
* **DrawAttackView, kept (all FITTED forms of the same behaviour, evidence from sh3.exe):**
  * Spread loop: sh3.exe re-reads every `pts[i][k]` it has just stored (0x4a759c-0x4a75d8: `fld len / fmul [esi-0x14] /
    fstp [esi-0x14]` ...). `Scale3(pts[i], pts[i], len); Add3(pts[i], tracks[0].mid, pts[i]);` (two inline pointer helpers
    defined on former blank lines) give that code and, as a side effect, the original frame size: the index form let cl
    forward the stores and keep a `len * dir[1]` CSE temp (tv1698) in an extra slot. A `float* p` for the scale pass only
    gives the same loop; `p` for all three passes forwards again (the tenth-sweep note "p gives the index form" was the
    all-p case).
  * `tracks[0].start[0] = tracks[0].start[1] = 0.0f` (sh3.exe stores the constant 0 at 0x4a7470 / 0x4a747c; origin[0/1]
    are 0 there): origin then has fewer references and moves above v as in sh3.exe (+44 exact).
  * `side * 10.0f * 0.1f` (item 36; the `fmul [1.0f]` at 0x4a73fe) and `(-s) * len` for end[0] (fchs before the fmul).
  * `CTorpedo* t = tdc->GetTorpedo(tube); CTorpedo* torp = t && t->IsKindOf(..) ? t : 0;` (sh3.exe stores torp per arm,
    0x4a724a / 0x4a7250; the `if (!torp || ..) torp = 0` form stores it before the test).
* **DrawAttackView, measured (not kept):** sh3.exe treats WrapAngle and AngleDiff as unknown callees: it stores
  tracks[0].angle before the WrapAngle call and pushes it from memory (0x4a7305), keeps the two AngleDiff calls in source
  order and spills `d` (`fcomp [esp+0x1c]`, 0x4a7657). In ours both are defined earlier in the TU and cl uses that (DSE
  of the store, the calls reordered with `d` on the x87 stack). Declared-only stand-ins (measurement) give exactly the
  original shape (+16 exact, size 3370). Probe (build/sw12 p1/q1/q2): `__declspec(noinline)`, a definition after the
  caller, an address-taken function, `static` all keep the knowledge; only a callee that is not defined in the TU loses it.
  So the original's DrawAttackView did not see the definitions, although 0x4a3530/0x4a3570 lie in NavMap's range (open:
  a separate helper TU, or ICF of another TU's copies; 0x4a5010 LerpVector is also called from Mission 0x4c3a92).
  Also no gain: `(float)fabs` / ternary abs for `a`, an `ang` local for the WrapAngle argument, noinline helpers,
  if/else forms of the torp test (t5 = t2).
* **DrawTerrain, kept:** `float u[2]` for the quad u pair (sh3.exe's 8-byte slot at 0x1c holds u, iEnd, latStep and the
  second loop's buf), the first loop's `char buf[8]` at block scope (its own 8-byte slot with i/j at 0x34), and `j0`/`i0`
  copies for the ceil results with `for (int j = j0; ..)` (FITTED). Left: lonStep/latStep pack with fLonStep/sy in our
  bottom group (sh3.exe: lonStep with sx/dLon, latStep with u), lonL/latB swapped, the DrawText scratch registers.
  Block scopes for the lon / lat label blocks: identical code.
* **RadioReports AddContact 0x491f70 (745, measured):** frame_map unusable (Ghidra cuts the original at 378 bytes; use
  the Pages TU map's wrapper that drops the bogus start); the differences are v[] / scalar slot assignments (sh3.exe has
  one more 4-byte slot below v) and the argument order of the `[esi+0x948]` string call. Not attempted further.
* Dead ends this sweep (do not repeat): see the measured lists above; DrawAttackView's leg loop (sh3.exe keeps k2 on the
  x87 stack, computes pos[2] into a spilled temp copied by `mov`, holds `&cur->dir` in ebp) and the spread transform's
  operand order were not attacked.

## 2026-11-11 thirteenth sweep (helper hB13)
MapGrid 84 -> 86/89 (GetName 0x49f980, AppendIrregularSquareA 0x49cd30 MATCH), AppendIrregularSquareBC 451 -> 160, DrawSubGrid 209 -> 133
(both now at the original size). sh3recheck MapGrid before and after each kept change: 0 lost; vftable_check on a fresh MapGrid
object: 0 mismatched slots. No header changed, no logic change; TU line count (2124, CRLF) and annotation lines unchanged (the
shorter loops are padded with blank lines). Only MapGrid.cpp changed in Menu\.
* **GetName 0x49f980 MATCH (65 -> 0):** the AppendSubSquare call is two arms of an if/else-if chain (`if (n < 72) A; else if
  (...) A; else if (n < 99) B; else C;`): cl merges the second arm into the first, which then sits right after the `n < 72`
  test (sh3.exe 0x49fa05). The old `goto append` form placed the block after the last test; `if (n < 72 || ...)` (70) and
  two `{ A; return name; }` blocks (65) do not. FITTED (identical arms, item 63's merge).
* **AppendIrregularSquareA 0x49cd30 MATCH (510 -> 0) / AppendIrregularSquareBC 0x49ca80 451 -> 160:** the seven/eight band tests are a loop
  over one row index, `int r = square - 0x4b; for (int i = 1; i < 8; i++) if (y > g_gridBandsA[r][i].top && !found) { id =
  ..[r][i - 1].id; d = ..[r][i - 1].top - y; found = true; }` (sh3.exe 0x49cab2: `shl edx,7 / fcomp [edx+tbl+0x10] / add
  edx,0x10`, one strength-reduced offset for every unrolled test). The loop needs the `int r` local: indexing with
  `square - 0x4b` directly re-derives the address per test (796 bytes), a row pointer or element pointer folds the table
  out of the displacements (616-632). The first `[0]` test stays outside the loop. Left in 0x49ca80: the "CF "/"CG " cases.
  **sh3.exe loads those two literals as dwords (0x49cc36 `mov edx,[0x528940]`) because they are also referenced from the
  .data name table** (g_gridNames 0x53cd40..0x53cfa8, entries 0x53cf4c/0x53cf50 point at them): probe (scratch, removed;
  Menu flags): `strcpy(m_name, "CF ")` is an immediate store, but once the same literal is in a `char* tbl[] = {.., "CF "}`
  initializer in the TU cl copies it with `mov eax,[literal] / mov [ecx+4],eax`. Fixing it needs g_gridNames (154 entries)
  defined in this TU (it is extern and defined nowhere in the tree: link-level, not done).
* **DrawSubGrid 0x49b860 209 -> 133:** `int cy = cntY;` (FITTED copy, on the `float y = y0;` line) for the row counter: sh3.exe
  loads cntY into edi at the entry (0x49b885) and homes y in cntY's argument slot. Left: nX = nx + (padL + padR) - 1 in
  sh3.exe (`lea ecx,[eax+edx]` first) and the x/dy/nX slots; six sum spellings, the bounds written in the loop tests, a cntX
  copy as well, nY before nX: no better (canonicalised or worse).
* Dead ends this sweep (do not repeat):
  * CreateMapViews 0x4a8e40 (6): case order, per-arm stores, id/string locals, if/else, `v = 0`, an `&ini` pointer (worse),
    key/v in the loop block, `for (int i`, `!= 0`, `> 0`, a key pointer, `new CMapView*[n]`: identical or worse.
  * CSubTypeList::Fill 0x4a9d50 (12): ctor argument forms (`*start + k`, a name local, `k + ..`, `!unit ?`): identical or worse.
  * DrawLabelsAD (16): six more sprintf spellings (`+ 1 + c % 3`, swapped sums, `char* p = buf`, `&buf[0]`, an `n`
    local): identical (item 72's lea tie).
  * PageLoading LoadPath 0x493a10 (270): the original frame is 8 bytes larger with t2 spilled (`fst [esp+0x3c]`) between cur
    and q, len in str's argument slot; len as if/else / adx-ady locals / no lim; t2 double, t3 forms, arrays p[2]/p[3] (cl
    scalarises them), a `float&` into an array: no change of the frame.
  * RadioReports SendContactReport 0x492a30 (623, 16 bytes short): sh3.exe reads c->m_side once (`mov ecx,[esi+0x108]`) and
    keeps sim in ebx; `int own/side` locals with `continue` (617), no `ms` local, `(void)sim`: the cached 1 in ebx stays.
  * CMenu::Init 0x4ad510 (122): sh3.exe stores val = 0 twice from `mov eax,0` before the MnID read; a second `val = 0` in six
    positions/forms (also in the call argument, via a separate `mn` variable, in a block) makes cl cache 0 in ebx (443).
  * MenuHorizListBox::Draw/Action, CreateMenuButtonRow: not re-attacked (earlier dead-end lists stand).

## 2026-11-11 fourteenth sweep (caller + helper hB14)
MapGrid 86 -> **87/89** (AppendIrregularSquareBC 0x49ca80 MATCH), RadioReports and NavMap unchanged (sh3recheck 0 losses).
* **MapGrid .data defined from sh3.exe's bytes (codegen-recipes item 86):** the three references to 0x53cd40 are MapGrid code
  (0x4978eb, 0x49baf8, 0x49ffd1). `char* g_gridNames[154]` on the former extern line (one line), and the rest of the run
  0x53cd28-0x53d017 in order (g_gridScaleX/Y, the pen/text pointers = CamMoveTo/CamLineTo/NoGridText, `g_pMapGrid =
  &g_MapGrid`, `g_grid53cfb0[7]` (FITTED name, no code references) before g_MapGrid). g_gridRowTop stays extern: in sh3.exe it
  follows the folded g_MapGrid, which only another folded initializer can do. The table's literals give sh3.exe's .rdata order
  and the "CF "/"CG " dword loads (AppendIrregularSquareBC MATCH); Draw 0x4a0e60 then needs `m_prefix[0] = 0;` (FITTED) for the
  tainted `""`. Line count 2124 CRLF unchanged.
* **RadioReports AddContact 0x491f70 (hB14): 2208 -> 2200 bytes (sh3.exe 2192), exact 502 -> 511:** the radio report's own
  `long date, time` (sh3.exe's second GetDateTimeFromSystemTime writes the dead `this` slot and F+8, 0x492716/0x4927ab), and
  FormatPosition reading through `c` (0x492681 `[edi+0x48]`).
* NavMap DrawAttackView re-read against sh3.exe by push depth (hB14): no logic difference; not changed.
Dead ends (hB14): AddContact declaration moves of op/aspect/speed/type (identical), no `op` (873), a `float spd` (894), no
`speed` (877), `int aspect = 0` first (769), op before speed (857).

## 2026-11-11 .rdata heads (link agent tasks)
* GunSight: `static const float s_fFive = 5.0f;` (0x529974; a COMDAT folds into 0x51fcec), both sites. g_szShellNames
  (.data 0x53d078-0x53d087, strings 0x529978-0x5299a7, no code reference) is a data-only object `GunSightNames.cpp` (name
  FITTED) after GunSight: cl emits a TU's .data initializer literals before its plain .rdata, so in one TU the strings would
  precede the 5.0f (codegen-recipes item 93). GunSight 7/7 MATCH; the layout placement is the link agent's.
* PeriscopeView: `static const char s_dash[] = "-"; extern const float g_periscopeHead5 = 5.0f;` (line 115, names FITTED;
  no code reads 0x529be8, so it needs external linkage) give the plain .rdata 0x529be4 dash, 5.0f, s_colorUp, s_colorDown,
  s_bearingColors exactly; UpdateDisplay's `dash = s_dash`. 35/35 MATCH.

## 2026-11-11 pin pass (counter_scope_search.py pinsweep, codegen-recipes item 94)
* **MapGrid DrawLabelsAD 0x49c270 MATCH** (339 bytes, 16 -> 0): the `lea ecx,buf` scheduling before the sprintf arguments
  follows the IL-local count: 4..6, 15..22, 25..40 zero-trip pins at the top, end or brace (measured alone). Kept MG_DL_PINS (30, FITTED
  `#define` on the blank line above the function, macro on the brace line; listed in re/archive/tools/data/pinned_matches/sh3exe.json).
  MapGrid 87 -> 88/89. DrawSubGrid 0x49b860: one outcome for every count.
* Screened, no MATCH: NavMap DrawAttackView (+2 identical instructions at brace 92..104), AddBitmap (lines mode too; a pin before the
  first statement changes the size: item 81's caller cost), UpdateLayers, DrawSymbol, DrawTerrain, CreateMapViews; MapTools Fill
  (10 bytes best, lines mode), CMapWaypoint::Draw, OnClick; PageLoading AddSegment (lines mode); ListModelCtl CNetChat::Action;
  MenuCtlFactory CreateMenuButtonRow (lines mode); Menu Init.

## 2026-11-11 pq1 pass (pinsweep `lines` mode, codegen-recipes item 94)
* NavMap CreateMapViews 0x4a8e40 and DrawSymbol 0x4a3eb0 (lines x 1..8, 12..24 step 4, 32, 40): 6 / 6 bytes at every variant (one
  outcome each); MenuCtlFactory CreateMenuButtonRow 0x496f30 (lines x the counts the pin pass skipped, 9..39): 5 bytes everywhere.

### tc6 pass (hB), 2026-11-11
* RadioReports SendContactReport 0x492a30 (STUB, 963 -> 979 = the original size; exact 158 -> 287/304, raw 59): (1) the
  mission name argument re-reads `((SMissionStateV*)sim->m_7ec)->m_mission->m_name` while `m` serves the position, as
  the sibling report in this TU writes it (sh3.exe reloads the chain after FormatPosition); (2) each class arm calls
  GetString into `fmt` before its own sprintf (sh3.exe: two sprintf heads, GetString first, cross-jumped at `call ebp`);
  (3) the enemy-side test is `IsEnemySideI(own, c->m_side)`, a FITTED inline of IsEnemySide's expression (sh3.exe loads
  c->m_side into ecx before the first compare, as for by-value arguments); this frees ebx for `sim` (no cached 1).
  Left: contacts-vector / `p` frame slots and the strcat copy registers. Measured: `m_10c > 0` also frees ebx but emits
  test/jle (not sh3.exe's cmp 1/jl), a loop-body `side` local 269/304.

## 2026-11-12 tc7 pass (caller): PeriscopeView and SoundSM emission order
* **PeriscopeView (35/35): fullcheck OK.** DrawScale 0x4b1c20 holds a local `static sMaterial` (atexit destructor), so it is an
  end-phase function in every form (synthetic probes: a local static with a destructor defers its function under /O2, /Og-, /GX,
  in a nested block, through an inline accessor, with a virtual or dllimport dtor; only a static without a destructor stays in
  place). sh3.exe has it in front of Draw, the CPeriscopeKeys ctor/Action/Draw/IsActive, Action and Update, so those were
  end-phase functions too: each now calls an empty inline `PV_Late()` (declared on the blank line above UpdateTicks, defined on
  the last line; FITTED, no code) on its opening-brace line, and DrawZoom (calls DrawScale/Update) follows. All 35 COMDATs
  byte-identical to the previous object.
* SoundSM (16/16, 1 order break, unchanged): with an empty late inline called from the out-of-class CUboatStateAction ctor
  (`SS_Late`, in place at the end) nothing moves; with a deferred one (`SS_Late2() { SS_Late3(); }`) `??4`, `??_G`, IsBaseFar,
  Execute come first and the register ctor last (it waits for the standalone ctor, which is listed after it); adding the
  deferred call to IsBaseFar/Execute or an in-place one to the register ctor: the same. Needed: the standalone ctor compiled
  before the register ctor but `??_G` after it, i.e. `??_G` waiting for a sweep-1 function after the register ctor while
  IsBaseFar/Execute stay behind it; `??_G`'s only callees are the implicit dtor and `??3` (a user-declared dtor changes its
  bytes). Open.

## 2026-11-12 tc8 pass (caller): SoundSM emission order solved
* **SoundSM (16/16): fullcheck OK.** `#define KERNEL_DEFER_OPERATORS` on line 1 and the client operators written after the class
  header, with `operator delete(void *p) { EngFree(p); SS_Late2(); }` (`SS_Late2() { SS_Late3(); }` on the last line, deferred):
  every `??_G` waits for `??3`, so `??_GCUboatStateAction` is compiled in end sweep 2 after `??4CEarthCoords` and the register ctor,
  then IsBaseFar, Execute (sh3.exe's order). All FITTED, no code (sh3recheck 0 losses; `??3` unchanged). Worse: operators at the TU
  end (`??_G` last), the CUboatStateAction ctor in-class (`??4` after the register ctor). codegen-recipes item 105.

## 2026-11-12 tc9 pass (caller): SaveMsgs creator order (measured, applied then reverted)
* Creator specialisations (ctor, GetCreator, GetName, operator delete with a late call) for the three messages, the default
  ctors defined after the bool ctors, Serialize on a three-level late chain, `SM_Late2` in TSaveMsg's operator delete: 9 -> 1
  order break in place, 55/55 MATCH. The last break is the TSaveMsg adjustor thunk order (in place C, E, D; probe copy D, C,
  E; sh3.exe E, D, C), unmoved by 31 in-place perturbations. Reverted (file hash-checked): the specialised ctors emit the
  creator vftables first, sh3.exe has them at 0x526b68/80/98 after the TSaveMsg vftables (codegen-recipes item 106).

## 2026-11-12 ord10 pass (caller): SaveMsgs emission order (measured in place, not kept)
* re/experiments/vftorder/mk_sm.py (+ spec_sm_late.py): item 107's specialisations + dead references in SaveMessages, Serialize on
  a 3-level late chain, the default ctors defined after the bool ctors, the creators' operator delete specialised: 55/55, in place
  2 breaks (0x495630, 0x495610): the TSaveMsg adjustor thunks C, E, D (sh3.exe E, D, C; probe copies D, C, E: heap tie) and the
  creators' `??_G` before the thunks (a 1-level late call in their operator delete interleaves them per message, 2 levels sends them
  after CreateObject). Applied only for the measurement and restored (hash-checked). codegen-recipes item 108.

## 2026-11-12 ord11 pass (caller): SaveMsgs emission order (applied, fullcheck OK)
* SaveMsgs.cpp passes fullcheck (55/55, order = address order in place, span 0x4960ac inside 0x4960b0); every function
  byte-identical (102 COMDATs, objcmp), all 55 bindings unchanged. Generator re/experiments/vftorder/mk_sm2.py (on mk_sm.py; in place
  with `p=2 c=3 r=4 d=4 z=5 mpad=17 pad=2 thunk_ann=True`): item 107's creator specialisations + dead references in SaveMessages, the
  creators' `operator delete` specialised (line 329) with a 3-level late call, TSaveMsg's `operator delete` 2 levels, the bool ctors and
  the two inline default ctors (defined after the bool ctors) 4 levels, Serialize 5; chains Lk_* declared on line 80 and defined on line
  472. The TSaveMsg adjustor-thunk tie (pointer order) is E, D, C in place only with 168-175 extra unused declarations: `#define
  SM_HEAP_PAD(n)` (10 declarations) on the former blank line 81, 17 invocations on the "message layers" comment line 82 and 2
  literal `Lpad_` declarations on line 80 (172, the window's centre; rescan in place with mk_sm2.py's mpad/pad if a later edit moves
  it). sh3match binds the three byte-identical thunks to their annotations in line order, so the annotation pairs at lines 293-298 now
  read 0x495610 (TSaveMsg<0x1eb4>, jmp 0x4958c0), 0x495620 (<0x1eb3>), 0x495630 (<0x1eb2>) = the emission order (they were 630, 610,
  620 = the old in-place emission C, E, D). All FITTED, no code; line count unchanged. sh3recheck 0 losses. codegen-recipes item 109.

### pb22 pass, 2026-11-12 (caller + helper hT; NavMap 82 -> 83/90)
* **NavMap DrawSymbol 0x4a3eb0 MATCH** (980): the selection sprite's half sizes reuse hw/hh (`hw = g_pMapBackground[5]->..;
  hh = ..;`) instead of new sw/sh locals: sh3.exe keeps that height in hh's frame slot and alpha in lx's. With it `buf[128]`
  moves into the else block (the FITTED function-scope buf retired). Same behaviour (hw/hh are not read after the block).
* MapTools CMapRuler::Draw 0x4ab710 closer (hT; exact 315 -> 321/348): steps written `(dx / d) * (size * scale[0])` (no `inv`),
  `for (float pos = tick, val = size; ..)`; left an add ecx/eax register tie. OnClick, Fill, CMapWaypoint::Draw measured only
  (hT report in the pb22 STATUS entry).

### pb23 pass (helper hT2), 2026-11-12 (MapTools 95 -> 96)
* **CMapRuler::Draw 0x4ab710 MATCH** (1066): `float px = sx0; float py = sy0;` after the tick computation instead of
  before stepX/stepY. cl orders the x87 operands of `px += stepX` by first definition (the later-defined variable is the
  `fld`), so sh3.exe's `fld px / fadd stepX` needs px defined after stepX (likewise py); the late copies also give
  sh3.exe's scratch registers (px edx, py eax after scale's last use, tick ecx: the `add ecx,imm32` byte). Measured: all
  24 orders of the four definitions and 6 declaration orders x 24 assignment orders (declaration order is irrelevant).
* CMapWaypoint::Draw 0x4ad050 closer (raw 32 -> 18, exact 263 -> 267/269): `float d = dx * dx + dz * dz + dy * dy;` and
  the final DrawLine's coordinates narrowed implicitly (item 97.1: sh3.exe's `mov prev,p` between `fld d` and `fadd`,
  the late `fld/fmul` of the y argument). Same values. Left: the `dist = 0` store before the sy fld (every order of
  sx/dist/sy/speed/color and both narrowings tried) and the final DrawLine's `fadd [ebp+4]` after the x push.
* Measured only: Fill 0x4a9d50 (reload order ebp/ebx/edi after the `new` block and the latch's ecx temp: type/start/n
  locals, k/j/index declarations, comparisons: unchanged or worse), OnClick 0x4aa800 (comma/for/do/goto/flag loop forms:
  the unrotated ones are aligned and drop the `a` test; sh3.exe keeps both unaligned and tested).

### pb24 pass, 2026-11-12 (caller; MapTools, menubase UpdateMouse measured)
* MapTools' 5 report entries emitted before a lower-addressed function (0x4aaa40, 0x4a9d20, 0x4aab90, 0x4ab1c0, 0x4ab4a0) predate
  pb23: pb23's only MapTools edit was CMapRuler::Draw's px/py definitions, and a copy of today's TU with that edit undone (px/py back
  before stepX) compiles its 153 functions in the identical order (copy compile, function COMDAT order compared). MapTools is
  96/99 (Fill, OnClick, CMapWaypoint::Draw), so no order fix this pass.
* Measured, open: Fill 0x4a9d50 (type local, `start` first, `n` from start, `j != 11`, item via `*start + k`: unchanged or worse),
  OnClick 0x4aa800, CMapWaypoint::Draw 0x4ad050; menubase/menumanagers.cpp UpdateMouse 0x4ca120 (sh3.exe tests `dragging` (bl) twice; every
  threaded form (`if (!dragging && ..) dragging = true; if (dragging)`, member re-reads, `== true`, `!= 0`, int) folds the second
  test: 192 bytes; the FITTED `> 0' stays).
