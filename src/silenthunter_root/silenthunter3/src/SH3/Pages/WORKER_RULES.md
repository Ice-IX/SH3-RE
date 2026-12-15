# Rules for the page-range workers (0x409430-0x490820)

These TUs come from the same static library (piece G) as Game.cpp. They are compiled with
SH3/build.json (`/O2 /Ob1 /MD /W3`, `/I ../Menubase/`, no /GS, no /EH). Put sources in
`SH3/Pages/` (build.json is found by walking up). Read `re/archive/docs/decomp-guide.md` and
`re/archive/docs/codegen-recipes.md` first.

## Ownership
* Each worker owns the TUs whose *anchor* lies in its range: the page constructor (see
  `MenuPages.h` and the table below), or, for a TU without a page class, its first function.
* Range boundaries are approximate. Find the exact TU boundaries from rdata order (each TU's
  .rdata/.data is contiguous and in link order), vtables, call structure and int3 padding.
  If a TU straddles your range edge, it belongs to the worker that owns its anchor. Note the
  final boundaries in your TU map.
* Files: `SH3/Pages/<TUName>.cpp` and optionally `SH3/Pages/<TUName>.h`. TU names are invented
  unless a `__FILE__` string says otherwise, e.g. `PageCareer.cpp` for the "Page career" class.
* **Do not edit** shared files: MenuPages.h, Game.h, Game.cpp, _pending_game_decls.h, MPMaster.h,
  build.json, input/Main/Timer/Window, Kernel.h or other engine headers, other projects
  (menubase, sh3commands, Mission...), or other workers' files. If you need a change there,
  list it in your report as a request. Declarations you need from classes owned by another
  worker go in your own `<TU>_ext.h` with a comment saying who owns them.
* The page class declared in MenuPages.h through MENU_PAGE_CLASS(...) is a placeholder. Define
  the real class in your own header and report the change, e.g. "replace
  MENU_PAGE_CLASS(CPageCareer...) with #include "Pages/PageCareer.h"".

## Method
* Annotate every function with `// FUNCTION: SH3 0x...` (or `// STUB:` plus a reason), in source
  order. Use `python re/archive/tools/sh3match.py <file>` (global binder) and require a full-length MATCH.
* Breadth first: match as many functions as you can, and don't spend hours on one.
* Globals defined by a TU must reproduce its .bss/.data layout (cl orders by name hash:
  `re/archive/tools/sh3_hashchain.py`, `re/archive/tools/sh3_bsslayout.py`). If that blocks you, keep them extern
  and note it.
* Write files with the Write/Edit tools. Don't commit.

## Report (hand back)
* A TU map table: TU file, code range, rdata/data ranges, anchor, and evidence.
* The sh3match summary line per TU.
* Requests for shared headers.
* Notable idioms and blockers.
* Also write the map to `SH3/Pages/TU_MAP_<range>.md`.

## Page constructors (anchors), from the factory table
ctor address, page name, TMenuRuntimeClass vtable:
40a6c0 torpedo · 410820 shell · 41fee0 barracks · 43d940 message · 44af80 foreground ·
44b020 background · 44b1b0 main · 44bfa0 game · 44d560 event camera · 44df30 career ·
44f420 career main · 450790 career new · 451110 career menu · 451c80 settings menu ·
4520d0 gameplay settings · 452550 SetPlayerName · 4532d0 settings · 453b60 audio settings ·
4543d0 single mission · 455040 final · 4565f0 fore · 456910 Logs · 45a0a0 uboat ·
462340 PatrolHist · 463970 CareerHist · 464800 Awards · 464dd0 UboatAces · 465840 PersFiles ·
465b30 Transfer · 466b70 Naval_Academy · 467000 Museum · 468670 Load_Career · 46bca0 Effects ·
46c2f0 Campaign · 46d570 Academy · 46f190 SaveInGame · 4708e0 Replay · 471220 LoadInMission ·
471ad0 Videosettings · 472370 credits · 472940 sel mission · 472d50 UboatUpgr ·
472fc0 ingame options · 4732c0 help · 473e20 navigation map · 473fc0 attack map ·
474680 interior · 4750c0 exterior · 4754a0 attack periscope · 475510 obs periscope · 4757d0 UZO ·
475870 binocular · 475e00 captain log · 4766e0 mission order · 477490 radio messages ·
477ca0 deckgun · 478a00 37mm gun · 478b70 20mm gun · 478d20 Console · 4793b0 recognition manual ·
47add0 gui event camera · 47b710 layout · 47f8b0 TDC · 4804e0 Gui Replay · 480670 status ·
480820 NetMain · 481170 NetLobby · 482620 NetSession · 485730 net sync · 486450 net final ·
486800 Spectator · 486970 net login · 486eb0 net session settings · 487430 net game settings ·
4879e0 net mission settings · 488270 com main · 48b7f0 ComLobby · 48d250 Group com status ·
48d5d0 net results · 48f010 net classament

## Shared state (read before starting; maintained by the SH3 agent)
* Game types: `../GameShared.h` (CGameSim incl. m_7e4/m_7ec/m_804/m_80c, CCareer at
  CGameSim+0x83c, CSlotDef/g_SlotDefs, CDummySlot, slot arrays). Include it; don't redefine.
* `../Game.h` includes `Pages/NetSettings.h` (CNetSettings, CNetStream, the INetSession/
  INetState/INetGame views and GetNetSession()). CGame's virtuals 27..36 are declared in
  vtable order (EnterGame, LeaveGame, ..., CreateControl, ...). m_page2a is CPageStatus*.
* `../_pending_game_decls.h`: SH3Commands (PopContext, IsContextActive, PostCommand,
  SetLanguage, NotifyContextChanged, GetCommandName) and the MenuNotification enum. Don't
  declare your own copies.
* `g_pExitPrompt_r3` (0x54499c) is `CPageMessage*`; include `PageMessage.h` (self-contained).
* Page headers include only `menucontrols.h` (+ forward decls) so MenuPages.h can include them;
  foreign declarations go in your `<TU>_ext.h` / `PagesX_ext.h`, which only .cpp files include.
  Existing `PagesC_ext.h` .. `PagesG_ext.h` and `PageGame.h` (CMessageFinder, sweep/math helpers)
  can be reused; don't edit another worker's ext header, copy what you need.
* CRT spellings come from the relink's OLDNAME_IMPORTS (re/archive/layouts/sh3exe.py): use `cprintf`,
  `stricmp`, `strcmpi`, `getcwd` (old names) but `_chdir`, `_mkdir`, `_itoa` (underscored).
* Idioms that worked (see the per-range TU maps for more): `if (id - X == 0)` for lea/test in
  Message handlers, which `break` to one `return MenuGroup::Message(...)`; `int rank =
  g_PlayerRank + 0xa0;` before sprintf; `virtual ~X() {}` for the vptr re-store in ??_G (free
  pointer members with EngFree); file-static helpers get register conventions (make them
  non-static); qualified `item->MenuText::SetTextID(...)` for direct calls; MAX_PATH buffers;
  ICF-folded functions are annotated once at the folded address.
* Bash heredocs break on `'` and collapse `\`: write files with Write/Edit.

## Mandatory: shared engine header guard (decomp-guide.md, "Shared engine headers: mandatory guard")
Before editing any shared engine header (Kernel.h, Utils.h, IMessageNet.h, SimData.h,
FileManager.h, property.h, menucontrols.h, gameinfo.h), run
`python E:\SH3\re\archive\tools\header_guard.py --save`; after the edit run it again without arguments
(about 4 minutes). It must report no REGRESSION, otherwise revert the edit. (An unguarded
inline added to Kernel.h cost SimData 7.5 KB of matches.)  SH3's own GameShared.h / Game.h /
MenuPages.h edits additionally need the full SH3 sh3match comparison described above.

## Mandatory: relink test before reporting a Pages change as done
Run `python E:\SH3\re\archive\tests\test_relink_sh3exe.py` (from E:\SH3; unittest, about 1 minute) and confirm it is OK
(expected failures=1) at <= 951 differing bytes (or whatever the coordinator's current baseline
is).  Any new extern you introduce must resolve to a symbol another TU defines, under its
unified name (E:\SH3\re\archive\docs\alias-decisions.md); never invent address-named globals
(`g_5fcdfc`) for data that already has a name.
(2026-10-28 update) The header_guard baseline (re/progress/header_guard.json) was re-saved: the
Kernel layout is guarded in its all-blob form (4,511 differing bytes); the compiled Kernel
residue it also prints is informational and never a regression.  Usage unchanged: `--save`
before a shared-header edit, plain run after.
* Globals that no compiled TU defines (blob .bss/.data) are named for the relink in
  E:\SH3\re\archive\layouts\sh3exe.py DATA_NAMES (address -> decorated name; e.g.
  0x5fcdfc ?g_nOfficers@@3HA).  If your TU needs such a global under its unified name and the
  relink reports it unresolved, add one line there (address and exact decorated name) and
  rerun the relink test; never reference such a global under an invented name.

## Mandatory: process and output hygiene (C: ran out of space, 2026-10-28)
* Never start `python` without a script or `-c` (a bare REPL in a background task loops on
  errors and fills the log: two logs reached 8 GB).
* Cap the output of long or background commands: `| tail -n 200`, or redirect to a file under
  E:\SH3\build.
* If a compile failed with C1088 or "No space left on device" since about 15:00 on 2026-10-28,
  re-run it.
* Relink tests use tests/relinktmp.py (scratch under E:\SH3\build\relink\tmp, cleaned up).  If
  test_insertion_order_pinned fails with imports attributed to member G, capture the build
  directory listing and the concurrent jobs at that moment and report it (to the SH3 agent).
* D3D types: Kernel.dll's D3DX matches DirectX 9.0a, SDK at E:\tools\dxsdk_2003.
* mission_match.py no longer writes the progress json (its report goes to E:\SH3\build\mission_match);
  only sh3match.py records progress.
* The Edit tool writes LF lines into CRLF files (mixed endings compile fine); byte-replace scripts
  that assume CRLF can silently miss.  Empty `python - <<EOF` heredocs start a REPL: never.

## Precompiled header (2026-11-04)
The original page objects were compiled `/Yu`. SH3/build.json's "pch" block lists the Pages TUs
compiled `/YcStdAfx.h` + `/Yu`. The content of `Pages/StdAfx.h` (`../Game.h`, `PagesL_ext.h`) is FITTED.
`<algorithm>` between `PagesL_ext.h` and `<string>` is FITTED too (2026-11-09): it fixes the STL block order of
PageNetResults/PageNetClassament and changes no other user's order (Pages TU_MAP "Network pages", fourth pass).
* A user TU starts with `#include "StdAfx.h"  ` on line 1, with the old line-1 comment kept after it,
  so the line numbers stay the same.
* Add a TU to the users only when the PCH reproduces its original emission order and every match is
  kept (`python E:\SH3\build\sh3recheck.py SH3`).
* Under /Yu, `??_G` and every function that uses a PCH inline come after the TU's other functions.
  See re/archive/docs/cl-emission-order.md "??_G and late callees" and the PCH section of the TU maps.
