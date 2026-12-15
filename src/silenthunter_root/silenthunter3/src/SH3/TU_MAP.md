# SH3 project: translation units, 0x401000-0x403e00

The project is compiled with `/O2 /Ob1 /MD /W3`, without `/GS` and without `/EHsc` (see build.json).
The evidence for those flags:
* `/Ob1`: `CActLoader::~CActLoader` is called, not inlined, from WinMain, and `GetClientCenter` is
  called from `SetCapture`/`Update`.
* No `/EH`: `DoFrame` has a function-local static `sMaterial` but no EH frame.

The code was matched with `re/archive/tools/sh3match.py`.

| TU (file) | Code | Data | Name evidence |
|---|---|---|---|
| `input.cpp` | 0x401000-0x401650 (+ the `operator delete` copy at 0x401640) | .rdata 0x51da78-0x51dab0, .data 0x53b2b0 (`g_ActDirs`), .bss 0x543b10 (`g_StartDir`) | original (`.\input.cpp` __FILE__) |
| `Main.cpp` | 0x401690-0x4023d9; dynamic initializers 0x51a250-0x51a29a; atexit stubs 0x51bd90, 0x51bdb0, 0x51bdc0 | .rdata 0x51dab4-0x51dc23, .data 0x53b2b8-0x53b2d7 (literals "SilentHunter3"/"3D-Engine"), .bss 0x543c10-0x5447c7 + COMDAT statics 0x5447c8-0x544877 | original (`.\Main.cpp` __FILE__) |
| `Timer.cpp` | 0x4023e0-0x402527; initializer 0x51a2a0 | .rdata 0x51dc24-0x51dc2f (2^32, vtable 0x51dc28), .bss 0x544878-0x544997 (`g_Timer`) | **invented** |
| `Window.cpp` | 0x402530-0x402886 | .rdata 0x51dc30-0x51dc43 | **invented** |
| `Game.cpp` (in progress) | 0x402890-0x40975f (about 165 functions; the vtable of `CGame` is at 0x51ef38; 0x4093c0-0x40975f is the tail of vftable-only Serialize inlines of NetSettings.h with their CNetStream callees, tc8). It includes ~85 runtime-class factories at 0x406fb0-0x4082b0, from the template at `../Menubase/menuruntime.h` line 24. | .rdata 0x51dc48-~0x51f100; .data 0x53b2d8-~0x53bba8 (DMY_Soclu name/type tables); .bss 0x544998-0x5449b7 and 0x5462b8-0x54702b (dummy slot arrays) | **invented** (it includes menuruntime.h and SimExternalData.h; 0x403e00 is a SimExternalData.h inline emitted here) |

Notes on the boundaries:
* `operator delete` at 0x401640 is the inline function from the engine header. cl 13.10 emits it in
  every TU, and the linker kept input.cpp's copy. `CActLoader::~CActLoader` at 0x401650 is
  input.cpp's last function.
* `CExeDir::CExeDir` at 0x401690 is Main.cpp's first function. The order of the dynamic initializers
  (`g_ExeDir`, `g_GameInput`, `g_MainCfg`, then `g_Timer` from the next object) and the .bss layout
  support a separate Timer TU.
* `Window.cpp` has no globals. Its .rdata sits between Timer's and the game TU's.
* Game.cpp: so far only 0x402890-0x403e00 has been reconstructed. Its globals are still declared
  `extern` because their hash-ordered .bss/.data layout is pending, and so are 0x403e00-0x4093b1.
  Its menubase and sh3commands declarations are in `_pending_game_decls.h`. Those libraries still
  use their own pending headers, not Kernel.h.
  * It contains the message-name switch 0x402bb0. It takes its argument in **eax**: cl 13.10 gives
    static functions a custom register convention even without /GL (verified).
  * It contains a compiler `vector constructor iterator` (0x402ff0) and `operator new` = `EngAlloc(size,0,0)` (0x403de0).

## Function status (sh3match.py)
* Game.cpp: 149/154 (5 STUBs: 0x403020, 0x403580 first drafts; 0x409330 Activate, register rotation;
  0x404480 HandleEscape and 0x406530 AttachSlotModel, see below).
  * CGame is declared as `CGame : MenuItem, IGamePause` with its full member layout.
    The ctor (0x408d50), dtor (0x4083e0) and ??_G (0x4092a0) match, and so do InitMenus, Update,
    the timer proc, Enter/LeaveGame and all the slot-model functions.
  * Still open in 0x403e00-0x4093b1:
    * 0x4040f0 CGame::Action MATCHES. It needed `GetMultiplayerMaster` as `__forceinline`
      (MPMaster.h): with /Ob1, cl stops inlining the plain `inline` version partway through this
      large function. It also needed the `GetMultiplayerState()` inline (session ? GetState15 : NULL,
      whose slot 2 is the kind: 5 = in game, 9 = joining).
    * 0x404480 is not DrawOverlays. It is the Escape-key handler, renamed `CGame::HandleEscape`
      (exit prompt, career end-of-patrol text, quit from the main menu). STUB: the logic is
      complete, but the original loads g_pExitPrompt into edx where mine uses eax, and the
      registers rotate from there. A `switch` on g_5fd914 gives a jump table, so it is not that.
    * 0x406530 AttachSlotModel is written (CCareer::m_crewModels[2] of CCrewModelNames,
      0x7fb4 bytes at +0x1bc380; CSlotDef head/face/extra/dressed at +0xb0/+0xb4/+0xbc/+0xc0;
      CGameSim::CreateCrewModel at 0x4d7ce0). STUB: register allocation differs. The original keeps
      mode in ebx at first and the def later, keeps `this` spilled, and spills `extra` into the dead
      `officer` argument slot.
    * STUB (written, ~92% aligned with registers normalised; global register rotation of
      this/&m_menuIni remains): 0x4047b0 LoadMenus (worker J).  With it, 0x403e70 FindFont
      and 0x405b60 (CPageIniFile ??_G) now match.  Old note: 0x4047b0 LoadMenus (~1550 instructions). It is an ini-driven tree loader
      ("Main groups and pages", Type/Pos/NumItems/MaxNumItems/AllocationType/AllocationParameter,
      sscanf of '0x%X'). It has 19 EngAlloc'd menubase controls.
    * DONE: 0x405b80 CGame::CreateControl now matches (CMenuFontList::GetFont 0x403e50 is
      emitted with it).  Old note: 0x405b80 (~870 instructions, CGame vtable slot 33 at 0x51efec). It is the
      control factory override: `switch (type - 0x402)` over 18 types, EngAlloc + the menubase
      control constructors 0x4d4a70, 0x4d47a0, 0x4cf480, 0x4cec40, 0x4d4b70, 0x4d5010, 0x4d5250,
      0x4d5570, ... followed by per-type material/colour setup (0x4d0410/0x4d0450/0x4d04a0/
      0x4d0d40/0x4d0e00, the fonts of g_pMenuFonts).
      Both functions need constructor declarations for those menubase control classes in
      menucontrols.h (owned by menubase; those constructors are not written there yet).
    * 0x405b60 (??_G of a CIniFile-derived class).  (0x403ee0, the CNetSettings ctor, now
      matches: Game.h includes Pages/NetSettings.h, whose inline ctor is emitted here.)
    * 0x403e50/0x403e70 (CMenuFontList inlines) are emitted once 0x4047b0/0x405b80 exist.
    * DONE (2026-11-03, worker TQ): 0x4085d0/0x4085e0/0x4085f0/0x408600 (MenuItem inline virtuals
      GetInput, GetStrings, ResetAlpha, Reset) MATCH: menubase.h now defines GetInput/GetStrings/
      Reset in the class (with extern g_MenuInput/g_MenuStrings declared before MenuItem); guard
      and recheck clean apart from PageVideosettings' ordinal pin (re-tuned).  Also annotated and
      MATCH: 0x402ff0 `vector constructor iterator` (??_H), 0x403e00 StrDup
      (simdata\SimExternalData.h inline, already emitted), 0x4083b0 ??_GCMenuRuntimeClass.
      Game.cpp 322/328 -> 329/335.
  * Corrections found on the way:
    * 0x4032c0 is CGame::Message (slot 3).
    * GetOption() (0x4b27e0) takes no arguments; HasOption is (int, bool).
    * CDummySlot+0x30 is a model-name string, not a bool.
    * The equipment table g_SlotDefs starts at 0x5f6238 (model name first).
    * CGameSim derives from sObject.
    * CGame::OnSlotEvent's "requester" is the model library (HierarchySweep with CGame as finder).

  * .bss/.data names:
    * Scheme: readable base name, plus `_` and one letter and one digit when cl's hash order
      requires it (e.g. `g_pExitPrompt_r3`). The suffix is chosen with
      `re/archive/tools/sh3_hashchain.py pod|obj|data <bases in address order>` (prefix a base with `=`
      to keep it unsuffixed); `re/archive/tools/sh3_bsslayout.py` shows the resulting layout.
    * Done and verified in the real TU:
      * .bss PODs 0x544998-0x5449b7: g_pMenuFonts, g_pExitPrompt_r3, g_p5449a0_x3,
        g_pOverlay_e2, g_b5449a8_y9, g_bQuitGame, g_cmdStateColors, g_pGame.
      * .data 0x53b2d8-0x53bbab: the DMY name/type tables. They all fit with plain names and are
        defined with their original contents.
    * Solved with re/archive/tools/clorder.py (renaming in re/experiments/clorder/game_renaming_verified.json):
      * The 80 TMenuRuntimeClass statics have names with suffixes of one or two characters.
      * The four slot arrays are defined after the registry, in initializer order:
        g_SlotsCH_im, g_SlotsRA_cn, g_SlotsUZO12_p, g_SlotsUZO14.
      * All 84 dynamic initializers and their atexit destructors are annotated and match.
      * Other TUs reference the arrays under these names (0x409edf, 0x435c26, 0x4f9283).

## Project directory of Game.cpp
* The relink work (re/archive/docs/sh3exe-link.md) shows that only input/Main/Timer/Window
  (0x401000-0x4028a0) were command-line objects. Game.cpp's code comes from a static library
  (piece G).
* No `__FILE__` of Game.cpp itself survives. Its includes are `../Menubase/menuruntime.h`
  (through `/I ../Menubase/`) and `e:\ubi_projects\silenthunter_root\silenthunter3\src\simdata\SimExternalData.h`
  (included from a header in src\simdata). Both only show that the project is a sibling of
  Menubase under silenthunter3\src.
* Conclusion: Game.cpp belongs to a separate library project, name unknown, compiled with the
  same flags (everything matches with SH3's build.json, including /Ob1). It stays in SH3/ until
  there is evidence for the directory name.

## CRT old names
OLDNAMES.lib was linked; sh3.exe imports only the underscored names, so sh3match cannot tell
the spellings apart.  The authority is the relink's OLDNAME_IMPORTS (re/archive/layouts/sh3exe.py),
validated by the exact import hint/name load order:
* cprintf, stricmp, strcmpi, getcwd: old names in every piece (Game.cpp cprintf,
  PageSetPlayerName stricmp, PageLoadInMission/PageSetPlayerName getcwd, input.cpp getcwd).
* chdir: old name only in piece E (input.cpp); piece G uses _chdir.
* _mkdir, _itoa, _strlwr: not in the table, so underscored.

## Header gaps (now fixed in Kernel/Kernel.h; SH3 uses Kernel.h)
`_pending_engine_decls.h` is gone. All SH3 TUs include Kernel.h, Utils.h, FileManager.h and Intro.h.
The Multiplayer.Master session interface is in `MPMaster.h`. Still missing: `GameplaySettings`+0x38
(Utils.h), read by `CreateCameraManager`.

* `sInput`:
  * Both arrays are `float`. The array at +0x004 holds the previous frame's state: `fcomp`
    compares the arrays, and they are copied with memcpy. Kernel.h has `int keys[256]`.
  * sh3.exe's derived class does not call an `sInput` constructor. Kernel.h declares an exported
    `sInput()`, which would be called.
  * The vptr store must be the derived class's only. We used `__declspec(novtable)` and pure virtuals.
* `sCamera`: sh3.exe reads ints at +0xc8 and +0xd0 (viewport top and bottom) for the FPS overlay.
* `PixelFormat`: value 9 is the "RGB, 3 bytes" format accepted by the screenshot code. `DataType`: value 1.
* `sRuntimeClass` slot 5 is called as `(0,0,0)` and returns an instance. On that instance, slot 3
  (`sVirtual::Message`) is called with `(0xab0220ba,0,0)`, and the result is used as an object with
  a slot 11 (+0x2c) "shutdown" method ("Multiplayer.Master" at exit).
* Kernel.h declares `operator new(unsigned,const char*,int)` as both `KERNEL_API` and inline; we
  only use the inline form.

## Shared declarations other agents may need
* `Game.h`: `CGame`, size 0x7a8, with the members Main.cpp calls, plus `extern CGame* g_pGame` (0x5449b0).
* `Main.cpp` globals:
  * They are reached via `extern`.
  * `g_bActivated` (0x543c1a) is read by 0x408c90, 0x4092c0, 0x4930e8 and 0x493532.
  * `g_bFS` (0x543c1b) is read by 0x4930f2 and 0x49353b.
  * The names were chosen so cl's hash-ordered .bss layout reproduces the addresses
    (`re/archive/tools/sh3_bssorder.py`). Renaming them breaks the match.

## Page-class TUs (0x4093c0-0x490820)
Per-range maps written by the page workers: Pages/TU_MAP_409430-41fe00.md (A),
Pages/TU_MAP_41fe00-43d800.md (B), Pages/TU_MAP_43d800-453000.md (C),
Pages/TU_MAP_453000-465a00.md (D), Pages/TU_MAP_465a00-473d00.md (E), Pages/TU_MAP_473d00-47f800.md (F), Pages/TU_MAP_47f800-490820.md (G).
All page TUs together: 499/563 annotated functions match.

| TU | code | sh3match |
|---|---|---|
| Pages/NetSettings.cpp | 0x409760-0x40a637 | 13/13 (tc8: 0x4093c0-0x40975f moved to Game.cpp) |
| Pages/PageTorpedo.cpp | 0x40a640-0x4107bf | 50/52 (UpdateRoom, Message, 0x40c4b0 unwritten) |
| Pages/PageShell.cpp | 0x4107c0-0x41288f | 10/11 (0x411190, Action unwritten) |
| Pages/PageBarracks.cpp | 0x412890-0x43d32f | 114/173 (Message 0x42f3e0, 0x435b30, 0x4378a0, Action, 0x43c010, the pre-ctor rest and the ctor unwritten) |
| Pages/PageMessage.cpp | 0x43d330-0x43dea4 | 14/14 |
| Pages/CareerUtils.cpp | 0x43deb0-0x4445cf | 32/34 (all functions written; 0x4445d0-0x44647f split off in pb25) |
| Pages/CampaignUtils.cpp | 0x4445d0-0x44647f | 8/8 (split from CareerUtils, name FITTED: ArrangeCrewForSide's object lacks FindFreeCrewSlot) |
| Pages/MenuUtils.cpp | 0x446480-0x448d4f | 32/33 |
| Pages/MenuMovie.cpp | 0x448d50-0x44aeef | 50/53 |
| Pages/PageBackground.cpp | 0x44aef0-0x44b1a9 | 8/8 |
| Pages/PageMain.cpp | 0x44b1b0-0x44bf2f | 5/5 |
| Pages/PageGame.cpp | 0x44bf30-0x44d55f | 8/9 |
| Pages/PageEventCamera.cpp | 0x44d560-0x44dc4f | 6/6 |
| Pages/PageCareer.cpp | 0x44dc50-0x44eaef | 8/9 |
| Pages/PageCareerMain.cpp | 0x44eaf0-0x45078f | 4/4 |
| Pages/PageCareerNew.cpp | 0x450790-0x45110f | 3/3 |
| Pages/PageCareerMenu.cpp | 0x451110-0x451c7f | 6/7 |
| Pages/PageSettingsMenu.cpp | 0x451c80-0x4520cf | 5/6 |
| Pages/PageGameplaySettings.cpp | 0x4520d0-0x45254f | 8/8 |
| Pages/PageSetPlayerName.cpp | 0x452550-~0x4532cf | 3/4 |
| Pages/PageSettings.cpp | 0x4532d0-0x453b5f | 6/7 |
| Pages/PageAudioSettings.cpp | 0x453b60-0x4543cf | 8/10 |
| Pages/PageSingleMission.cpp | 0x4543d0-0x454e1f | 7/10 |
| Pages/PageFinal.cpp | 0x454e20-0x4565ef | 6/9 |
| Pages/PageFore.cpp | 0x4565f0-0x45690f | 6/8 |
| Pages/PageLogs.cpp | 0x456910-0x456eaf | 5/6 |
| Pages/PageUboat.cpp | 0x456eb0-0x46233f | 60/73 (Message, SetupBoat STUBs) |
| Pages/PagePatrolHist.cpp | 0x462340-0x46396f | 5/8 |
| Pages/PageCareerHist.cpp | 0x463970-0x4647ff | 5/7 |
| Pages/PageAwards.cpp | 0x464800-0x464dcf | 4/7 |
| Pages/PageUboatAces.cpp | 0x464dd0-0x46583f | 4/7 |
| Pages/PagePersFiles.cpp | 0x465840-0x465b2f | 5/6 |
| Pages/PageTransfer.cpp | 0x465b30-0x466b6f | 6/9 |
| Pages/PageNavalAcademy.cpp | 0x466b70-0x466fff | 5/6 |
| Pages/PageMuseum.cpp | 0x467000-0x46866f | 18/24 |
| Pages/PageLoadCareer.cpp | 0x468670-0x46bc1f | 9/11 (UpdateInfo written, unannotated; Message unwritten) |
| Pages/PageEffects.cpp | 0x46bc20-0x46c2ef | 10/11 |
| Pages/PageCampaign.cpp | 0x46c2f0-0x46d56f | 7/8 |
| Pages/PageAcademy.cpp | 0x46d570-0x46f18f | 7/10 |
| Pages/PageSaveInGame.cpp | 0x46f190-0x4708bf | 18/19 |
| Pages/PageReplay.cpp | 0x4708c0-0x47121f | 10/11 |
| Pages/PageLoadInMission.cpp | 0x471220-0x471acf | 9/10 |
| Pages/PageVideosettings.cpp | 0x471ad0-0x47236f | 5/6 |
| Pages/PageCredits.cpp | 0x472370-0x47293f | 7/7 |
| Pages/PageSelMission.cpp | 0x472940-0x472d4f | 4/5 |
| Pages/PageUboatUpgr.cpp | 0x472d50-0x472fbf | 5/5 |
| Pages/PageIngameOptions.cpp | 0x472fc0-0x4732bf | 6/6 |
| Pages/PageHelp.cpp | 0x4732c0-0x47384f | 12/13 |
| Pages/PageNavigationMap.cpp | 0x473850-0x473fbf | 9/11 |
| Pages/PageAttackMap.cpp | 0x473fc0-0x47467f | 9/10 |
| Pages/PageInterior.cpp | 0x474680-0x4750bf | 16/18 |
| Pages/PageExterior.cpp | 0x4750c0-0x47549f | 11/11 |
| Pages/PageAttackPeriscope.cpp | 0x4754a0-0x47550f | 1/1 |
| Pages/PageObsPeriscope.cpp | 0x475510-0x47557f | 1/1 |
| Pages/PageUZO.cpp | 0x475580-0x47586f | 6/6 |
| Pages/PageBinocular.cpp | 0x475870-0x475dff | 9/9 |
| Pages/PageCaptainLog.cpp | 0x475e00-0x4766df | 8/8 (2 not reconstructed) |
| Pages/PageMissionOrder.cpp | 0x4766e0-0x47748f | 8/9 (4 not reconstructed) |
| Pages/PageRadioMessages.cpp | 0x477490-0x477c2f | 10/10 |
| Pages/PageDeckgun.cpp | 0x477c30-0x4789ff | 6/6 (3 not reconstructed) |
| Pages/Page37mmGun.cpp | 0x478a00-0x478b6f | 6/6 |
| Pages/Page20mmGun.cpp | 0x478b70-0x478d1f | 7/7 |
| Pages/PageConsole.cpp | 0x478d20-0x4793af | 10/10 |
| Pages/PageRecognitionManual.cpp | 0x4793b0-0x47adcf | 6/8 (~10 not reconstructed) |
| Pages/PageGuiEventCamera.cpp | 0x47add0-0x47b05f | 6/6 |
| Pages/PageLayout.cpp | 0x47b060-0x47f8af | 32/36 |
| Pages/PageTDC.cpp | 0x47f8b0-0x4804df | 13/14 |
| Pages/PageGuiReplay.cpp | 0x4804e0-0x4805ef | 4/4 |
| Pages/PageStatus.cpp | 0x4805f0-0x48077f | 8/8 |
| Pages/PageNetMain.cpp | 0x480780-0x480f6f | 5/8 |
| Pages/PageNetLobby.cpp | 0x480f70-0x48245f | 29/31 |
| Pages/PageNetSession.cpp | 0x482460-0x48541f | 54/58 |
| Pages/PageNetSync.cpp | 0x485420-0x48644f | 32/35 |
| Pages/PageNetFinal.cpp | 0x486450-0x4867ff | 6/6 |
| Pages/PageSpectator.cpp | 0x486800-0x48696f | 5/5 |
| Pages/PageNetLogin.cpp | 0x486970-0x486eaf | 9/10 |
| Pages/PageNetSessionSettings.cpp | 0x486eb0-0x48734f | 6/6 |
| Pages/PageNetGameSettings.cpp | 0x487350-0x4879df | 8/8 |
| Pages/PageNetMissionSettings.cpp | 0x4879e0-0x4881af | 7/7 |
| Pages/PageComMain.cpp | 0x4881b0-0x48b5df | 55/55 (real ATL 7.1 atlstr.h/atlrx.h; original TU built /Ob2, emulated by inline CAtlArray specializations) |
| Pages/PageComLobby.cpp | 0x48b5e0-0x48d1cf | 32/33 |
| Pages/GroupComStatus.cpp | 0x48d1d0-0x48d5cf | 5/6 |
| Pages/PageNetResults.cpp | 0x48d5d0-0x48f00f | 38/39 |
| Pages/PageNetClassament.cpp | 0x48f010-0x49080f | 35/36 |

Piece G ends at 0x49080f.  0x490810-0x4b26af is the Menu library (src/Menu, 15 TUs, worker AE;
see Menu/TU_MAP.md): RadioReports (with the CRadioReports ctor 0x490810 and g_pRadioReports,
moved there from PageNetClassament.cpp), PageLoading, SoundSM, SaveMsgs, MenuCtlFactory, MapGrid,
Gui/Dials, UnitPicker, NavMap, Menu, PeriscopePage, GunSight, ListModelCtl, TerrainPal, PeriscopeView.

Shared-header merges: Game.h includes Pages/NetSettings.h; MenuPages.h includes the real
headers of the A and C pages; g_pExitPrompt_r3 is `CPageMessage*` (PageMessage.h is
self-contained); SH3Commands::PostCommand (0x50f780), SetLanguage (0x50f850) and NotifyContextChanged
(0x50f630) are in _pending_game_decls.h; GameShared.h has CCareer m_1d9e4c, m_academyCourse,
m_281834, GetAcademyScore and CGameSim::m_7e4; g_541c5a is bool; IsTimeStopped returns bool;
CGame's new virtuals are declared in vtable order (27 EnterGame .. 36 GetCmdStateColors, checked
against 0x51ef68; slot 33 CreateControl = 0x405b80); m_page2a is CPageStatus*;
SH3Commands::GetCommandName (0x50f2f0); ICameraManager::Query (slot 3); CGameSim m_804, m_80c.
IsPageActive (0x402b00) stays BOOL: its body returns eax=1 but F's callers test al (unresolved).

## std::string members never inlined: precompiled header (finding, 2026-10-28)
sh3.exe calls every basic_string<char> member through msvcp71 imports (c_str, ctor, dtor,
operator=; e.g. 0x481010 logic_error::what = `add ecx,0xc; jmp [__imp_c_str]`, and game code
0x48c810 TListModel::GetRowText calls [__imp_c_str] while inlining vector::size).  Repro
(scratchpad strrepro): with /O2 /Ob1 /MD cl 13.10 inlines c_str whether or not the STL headers
are wrapped in pragmas; `#pragma inline_depth(0)` around the includes reproduces what() but not
GetRowText.  Compiling the SAME source with the STL headers in a precompiled header
(/Yc pch.h, then /Yu pch.h) reproduces both exactly: dllimport inline members whose definitions
come from a PCH are not inlined, while non-dllimport templates (vector) still are.  So piece G
was built with a PCH (StdAfx.h) holding the STL (and probably the engine headers: this would
also explain the Kernel "import caching" recipe, members always called through [__imp_]).
Reproducing it needs sh3match support for a per-project PCH step (build.json), see report.

## IMessageNet.h __FILE__
SH3/build.json has /I ../MessageNet/ and every SH3 file includes it as "IMessageNet.h", so its
__FILE__ is "../MessageNet/IMessageNet.h" (TObjectCreator::CreateObject): 0x485660 now matches.

## Phantom imports (relink scan, 2026-10-28)
Pages/ListModel.h includes <string> (pulling in <istream>/<ostream>): the relink's exact-order
phantom fit shows the resulting 52 MSVCP71 + MSVCR71 imports are REAL phantoms of the original
(adding them cuts the IAT mismatch 201 -> 104), so the include stays.  Only PageComMain's
KERNEL32/USER32 candidates look like artifacts (see below).

## Shared view consolidation (worker V, 2026-10-28)
* GameShared.h: `class CGameInfo` (typedef `CCareer`) is the one view of game/gameinfo.cpp's object
  (CGameSim+0x83c), with gameinfo.h's method names/signatures (ReleaseIDs, IsPlayerDetected, GetExamGrade,
  SavePatrolsSection, LoadCareerEquipment, ResetCareerEquipment, ...) and the fields of the former
  CCareerB/C/D/E/I/K/M/S/U, CCareerFiles, CTorpCareer and the local CGameInfo views; also SPatrol,
  SCareer, SCareerFlotilla, SFlotilla, SEquipCat, CMsgList, CLogText, CLogbook. gameinfo.h itself
  cannot be included (gameinfo_decls.h has its own CGame/SCrewRec/CGameSimView).
  CGameSim gained m_time (+0x82c), m_900/m_904, ResetMuseum 0x4d8a00, DrawMuseum 0x4d90f0.
  SCrewRec absorbed PageBarracks' CCrewRec. PageTorpedo_ext.h now includes GameShared.h.
* MPMaster.h IMultiplayerSession: 9 GetLocal, 10 Connect (short), 11 Shutdown, 12 GetGame,
  15 GetState (INetState*), 31 GetMode, 32 SetHost; NetSettings.h INetSession is a typedef of it.
  NetSettings.h INetGame (1-4 Login/CreateAccount/UpdateAccount/Logout, 9, 11-13, 15-17) and
  INetState (2 GetStatus, 3 GetError, 4 Command, 5-8, 11-21, 23 GetWriter), CNetRequest,
  CNetPlayerInfo replace the per-page views. Reconciled names: INetGame 16 is a status (callers
  compare it with 0, > 2, 5, >= 6), not IsHost; INetGame 4 is Logout(int) (GroupComStatus's
  "SetReady(1)"); INetState 2 GetStatus (= Game.cpp GetKind, G's IsBusy); INetState 3 returns the
  error code passed to GetNetErrorText (was "Leave"); INetState 4 is a command dispatcher
  (0 cancel, 1 connect, 2 login, 3 join, 4/5 create, 6 mission, 0x12f save, 0x130 replay).
* g_CrewData (PageBarracks_ext.h) stays local to PageBarracks.cpp: no TU defines the object,
  gameinfo.cpp and ~15 other TUs address the same range through separate globals (g_PlayerName,
  g_crew, g_AcademyResults, g_gameMode, ...), and the one-object form makes CareerUtils'
  InitCrewRanges worse (68% -> 51%, count unchanged).
* Caution: cl's stack-frame layout depends on the identifiers a TU has seen. Adding two
  union members to SCrewRec (for CareerUtils' CCrewRecU view) changed the frame of
  PageVideosettings' Message (0x471cd0), which does not use SCrewRec at all; that merge was
  reverted. Recheck every TU after editing a shared header.

## Piece E genuine objects (worker W, 2026-10-28)
* Main.cpp (11/11) now provides Main.obj's full .rdata/.data (relinked regions byte-identical):
  .data `g_szAppName[] = "SilentHunter3"`, `g_szWndClass[] = "3D-Engine"`; the leading
  4b000000 constant via an inline `RoundToUInt(float)` used by DoFrame; the "Engine Message"
  literal via an unreferenced `ShowEngineMessage(char*)` (removed by /OPT:REF in the link);
  `KERNEL_DEFER_OPERATORS` so Main.obj doesn't emit `operator new` (Game's copy 0x403de0 is
  the original's).  0x54469c is `g_MainCfg.m_szFileName` (CIniFile+4), not a global
  (PageNetMain.cpp updated).  g_crew is not Main's.
* SH3_FULL_MAIN=1 links; the remaining 16-byte .text shift is Main's empty IgnoreMessage, which
  the original folded (/OPT:ICF) into MenuGroup::OnClose 0x4c4d80: relink-layout side.
* input.cpp 13/14 (Update 0x4013d0 matches; CActLoader ctor 0x401000 still DIFF: register
  assignment and an unrotated loop), Timer.cpp 4/5 (CTimer ctor 0x4024c0: one scheduled mov).
PageComMain's KERNEL32/USER32 candidates all come from ATL's non-Unicode W-string thunks:
cstringt.h defines `__declspec(selectany) _AtlStringThunks _strthunks` (CompareStringW/
GetStringTypeExW/lstrcmpiW/CharLowerW/CharUpperW/GetEnvironmentVariableW thunks and their
*Fake A-fallbacks: lstrlen*, CharLower/UpperA, MultiByteToWideChar, wcscpy, CompareStringA, ...)
whenever _UNICODE is not defined, plus atlconv.h's _AtlGetThreadACPThunk (GetVersion) and
atlalloc's _resetstkoflw.  The original TU was not built _UNICODE: with /D_UNICODE /DUNICODE
(and CAtlRegExp<CAtlRECharTraitsA> spelled out) 0x488220 _AtlGetThreadACPThunk stops
matching (54/55).  So the source gives no basis to drop them; if the fit says they are absent,
the explanation is on the link side (e.g. /OPT:REF discarding the unreferenced _strthunks
COMDAT before its imports are counted), not in the includes.

## Piece E update (worker AV, 2026-10-28)
input.cpp 14/14: CActLoader ctor 0x401000 matches with `m_modules = new(__FILE__, __LINE__) HMODULE[m_count];`
through an inline dllimport `operator new[](unsigned, const char*, int)` declared on line 9 (inlining
it reproduces the register allocation) plus a top-tested `top: while (...) {...; goto top;}` count loop.
Phantom candidate for input.obj right after EngAlloc: Kernel's `??_U@YAPAXIPBDH@Z` (operator new[]
(size, file, line)), not in the IAT (relink agent informed).  SH3_FULL_INPUT relink then fails only
on the "" string COMDAT at 0x51da7c (needs a layout-side rebind).  Timer.cpp still 4/5 (CTimer ctor
0x4024c0: one scheduled `mov ecx,0x40`, ~90 variants tried).

## 2026-11-10 eighth sweep (helper hB8): LoadMenus 0x4047b0 (STUB, unchanged)
* Logic re-verified: sh3_audit differs only in string/table mapping (the switch table bytes, the 0x51dca8 name
  table, literals by address) and a jcc from the table; the CMenuProgressBar argument pushes are identical;
  a frame slot map (listing names aligned with the original's [esp+X]) maps every local to one slot.
* Allocation: the original keeps this in ebx (spilled to +0x20 at once, reloaded at the group-loop end), &m_menuIni
  in edi from the prologue and recomputed at the group-loop end (`lea edi,[ebx+0x670]`, 0x405a2e) so it is live
  into the next group's `ini = menuIni` (`mov esi,edi`, 0x404950); ours coalesces menuIni with ini in esi and
  rematerialises it from the this slot at the group head, so this takes edi and everything rotates.
* Dead ends (all code-identical to the base): no `menuIni` local (m_menuIni. everywhere), `ini = &m_menuIni`,
  `ini` assigned before the section sprintf, `LoadMenuKeySettings(menuIni)`; +1/+2/+4 dummy stores of menuIni or
  this at the group head (calibration) change only a few bytes and no register.

## 2026-11-11 tenth sweep (caller)
* **Game HandleEscape 0x404480 MATCH** (435 -> 0, 813 bytes; Game 329 -> 330/335). Two pieces, both read from sh3.exe:
  * `ShowGamePage(0x1a000000, IsPageActive(0x1a000000) ? false : true, 0.0f)` is a call per arm: sh3.exe 0x40471e pushes
    the shared 0.0f before the `je`, then `push 0` / `push 1` in the arms (the ninth sweep's ternary-argument form). FITTED
    spelling, same behaviour.
  * **bool return types.** `IsPageActive` 0x402b00 is `bool` (every caller tests `al`, e.g. 0x40471c; the body `return obj &&
    obj->IsKindOf(0x403) && ((MenuPage*)obj)->IsActive();` still MATCHes with sh3.exe's `mov eax,1` / `xor eax,eax`; every other
    TU already declared it bool, so the definition now has the decorated name the users reference). `IsPlayerHullAboveWater` 0x43deb0
    is bool too (CareerUtils.cpp/.h; caller 0x4045f1 `test al,al`; MATCH with `return a + b > 0.1f;`). No behaviour change: both
    return 0/1 in eax.
* A scan of all annotated int-returning functions whose sh3.exe callers test only `al` (build scratch boolscan) found
  nothing else with an effect (PageNavigationMap IsPeriscopeRaised: the caller already casts; MisUnitsConfig IsReloaded:
  its callers MATCH through a private bool view).
* Measured, not kept: SetupSlot 0x403580 (SetLight per arm: 347 bytes, size +4 against sh3.exe's), AttachSlotModel
  0x406530 (AttachModel per arm: worse), UpdateCrewButtons (PageLayout; zero/i ebx/ebp rank: +1/+2 calibration stores of i do not
  flip it).

## 2026-11-11 fourteenth sweep (caller)
* **Logic fix, AttachSlotModel 0x406530:** the model-1 branch passed (hands, body) to CGameSim::CreateCrewModel 0x4d7ce0; sh3.exe
  has one call shared by both branches (0x40690e), whose 5th argument is the uniforms/bodies entry (0x1c52d4/0x1c4b04 + head*100,
  uniforms[20]/[21]) and 6th the coats/hands entry (0x1cb15c/0x1ca98c, coats[20]/[21]) in both: now (body, hands) as in the
  model-0 branch. Still STUB (840): sh3.exe keeps mode in ebx and stores special = 1 as an immediate; ours caches 1 in esi.
