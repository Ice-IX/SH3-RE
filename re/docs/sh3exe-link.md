# sh3.exe: recovered link structure

## Handover (2026-11-20, rdataA: `.rdata` from source: the `.rdata` group byte-identical to sh3.exe's (55,544 -> 0 differing bytes), PE `.rdata` 81,100 -> 538 bytes (only the IAT / INT slot order); test build in E:\SH3\build\fromsource2)

**Result.** `E:\SH3\build\fromsource2\sh3.exe` (+ `sh3.map`, `compare.json`, `link\`: order file, pull refs,
thunks.obj, link.rsp / log): PE `.rdata` vsize 0x1d0fe (sh3.exe's; was 0x1d10e), IMPORT / LOAD_CONFIG
directories 0x133bf4 / 0x133058 (sh3.exe's), every group of the section byte-identical (`.rdata`, `.rdata$r`,
sxdata, `.rtc`, `.xdata$x`, `.idata$2/$3/$6`) except `.idata$5` / `.idata$4`: 269 + 269 bytes, the slot order
inside 9 DLLs.  `.data` 281 -> 0 differing bytes, `.text` 62,590 -> 51,211 (the 25 DIFF rows' 49,446
non-address bytes, 771 IAT-slot operand bytes in MATCH functions, 87 outside functions); 3,966 rows by name
at their address, 2 by survivor, as before.  Header: only the timestamp differs.

**Recipe** (on top of opus-build1's; all off by default):
1. `fullarray.py A --rc .. --order CODEORDER --thunks thunks.obj --rdata-comdat`.
2. `fromsource_rdata_order.py A ORDER2 --prepend CODEORDER` -> link B with `--order ORDER2`; once more from B
   (the plain sections and new units are mapped only in a converted link); ORDER2 is then stable.
3. `fromsource_pull.py B none.json P1` -> link C with `--pull-refs P1`; repeat until it adds nothing (3 rounds).

**Findings (each measured in a private link):**
* **/ORDER places data COMDATs** (link 7.10, measured on a 3-object probe): ordered COMDATs of a group go in
  front of all its unordered contributions, in order-file order, whichever object's copy is kept.  A plain
  (non-COMDAT) section cannot be ordered, so `--rdata-comdat` (`fullarray.comdat_plain_rdata`, a FITTED link
  device) makes each object's plain `.rdata` a NODUPLICATES COMDAT led by its first symbol (a static one becomes
  `NAME$r_MEMBER`) and keeps it with `/INCLUDE` written into the object's own `.drectve`.  On the command line
  `/INCLUDE` loads the library member at the start of the link: the import order and the unordered code
  (piece C in front of the DrawLib thunks) moved.
* **The order** comes from sh3.exe's addresses (`fromsource_rdata_order.py`: references of the placed code and
  data, verified by content; 3,176 of 3,240 units by reference, 64 by content).  From msvcrt's plain scope
  tables 0x532e10 on nothing is ordered (msvcrt, atls, piece C, loadcfg keep link's order, which is sh3.exe's).
* **Content differences were source** (all address-only, every function as before):
  Game "Menu" literal (the ctor reads the type-name table 0x51dce8), Game's CPageIniFile (sh3.exe's vftable
  0x51e578 is `??_SCIniFile`, `new CIniFile`), MapGrid's -38.1 double (`g_gridLatMin` 0x528700, read by
  GetName / DrawNames / DrawGrid), PageComMain's plain arrays (second "Ubi.Com" 0x525db8, "user.dat", the
  charset), PageLoading's unread colour (0x526510), MapTools' plain section 0x529464 (5 degrees unread, "map",
  ","; it lies behind "rb" of SSaveDate::Load, in the middle of the object's range: MapTools.cpp may be two
  source files, CMapPoint .. being the second; the order device places it there).  diff_classes.md
  `rdata-exact`.
* **FITTED_ICF_NODES re-steered (coordinator-approved).** `new CIniFile` drops Game.obj's unreferenced 33-byte
  `??0CPageIniFile` node and moves `??_GCIniFile` in its section table: the default link's ICF array changed
  (unsteered with the old nodes 1,060,496 bytes; `SH3_FITTED_ICF=0` 9 flipped groups).  `icf_steer.py icf0 -
  --nodes 8 --hosts G.SH3_Game,G.SH3_Pages_PageNetLobby,G.Mission_MisNet,A.game_scene,
  B.sh3commands_InOutCmd_AI_SM_Actions --seeds 6`: 0 wrong after 352 evaluations (seed 1); old nodes
  (Game 85/2, NetLobby 116/0, 78/1, MisNet 89/0, scene 70/2, 34/0, 63/2, AI_SM_Actions 51/2) -> new (NetLobby
  39/0, 42/2, MisNet 35/0, 22/2, 80/1, scene 41/0, AI_SM_Actions 15/2, 7/1); real link 951 bytes, 13 groups,
  0 flipped; FITTED_ICF_ARRAY d56c5ce2.. -> 012646c0...  Without the change (CPageIniFile) the from-source
  link has the extra vftable: vsize 0x1d14e, 25,690 differing `.rdata` bytes even with it placed last.
* **Import pull order** (`--pull-refs`, `fullarray.pull_refs`, FITTED): the rounds and per-DLL counts of the
  from-source link were already sh3.exe's; inside a sweep the pull order is the insertion order, which
  thunks.obj (read with the command line) and our objects' first references got wrong in 36 places.  73
  undefined names moved / added in 10 objects (thunks.obj and nine members; one oldnames alias) make the
  hint/name table identical; the import thunks behind the ordered code then land at sh3.exe's addresses
  (the 29 vftable bytes and 143 of the 230 `.text` bytes outside functions).
* **Left: the IAT / INT order (269 + 269 bytes).** With the pull order identical, the qsort input still
  differs: linkorder's model reproduces our IAT exactly only when the 60 imports that are pulled and then
  discarded by /OPT:REF (`bad_cast`, msvcprt's iostream members, wcslen, ..) and the 18 null thunks are in the
  array; sh3.exe's discarded set and null-thunk places are not known (its hint/name table lists only the kept
  imports).  A local search over the null-thunk / discarded positions (`rdataA/tools/nullpos.py`, not kept)
  gets the model from 222 to 50 slots, with moves (null thunks earlier than their descriptor can load) that
  have no reference form; not applied.

## Handover (2026-11-19, opus-build1: sh3.exe linked ENTIRELY from compiled source, no original byte; every function at its sh3.exe address; test build in E:\SH3\build\fromsource)

**Result.** `E:\SH3\build\fromsource\sh3.exe` (1,331,200 bytes, md5 36ec289df14d80d531a36e401ce00bb3) + `sh3.map`,
linked by link 7.10.3077 with the layout's flags from the 159 compiled objects of fresh private objects of the
current tree (`BUILDTUS_OUT` private; every member `obj`, no blob, no gap member, no absolute filler), the real
msvcrt.lib / oldnames.lib / msvcprt.lib / atls.lib and the engine import libraries, and `.rsrc` compiled from the
new `SH3/sh3.rc` (rc.exe + cvtres) instead of the original's resource bytes. 0 unresolved, 0 LNK errors.
**All 3,968 annotated (address, name) rows are at sh3.exe's address**: 3,966 by name, 2 by their fold survivor
(`??2` 0x403de0 is `??_U` there, `TVector<CUnitGroup*>(long)` 0x4bc3c0 is `TVector<CEarthCoords*>(long)`:
identical bytes, link's /OPT:REF ICF keeps the other name). Entry point, image base, section table (but `.rdata`
virtual size +0x10 and `.rsrc` flags), subsystem, file size are sh3.exe's.

**Recipe** (all options are new and off by default; plain `fullarray.py OUT` is unchanged):
1. `fullarray.py A --rc ICONDIR` (ICONDIR holds `sh3.ico`: `tools/sh3_icon.py sh3.exe.vanilla ICONDIR\sh3.ico`).
2. `fromsource_order.py A order1` -> `fullarray.py B --rc .. --order order1`; `fromsource_order.py B order2 --thunks
   thunks.obj` -> `fullarray.py C --rc .. --order order2 --thunks thunks.obj`; repeat once or twice from the last
   link whose `.text$yc` was not yet ordered (this pass: fb -> fc -> fd -> fe -> ff, order7 from ff -> fi). The
   final order file, thunks.obj, link.rsp / link.log and `compare.json` are in `E:\SH3\build\fromsource\link`
   (link.rsp names private objects that were deleted). `tools/fromsource_compare.py ORIG BUILT MAP OUT.json`
   prints the comparison below.

**The link devices (FITTED link devices; no byte of the original enters the image):**
* `/ORDER` (`fromsource_order.py`): every report row below 0x517586 (the game code in front of the import
  thunks / msvcrt / atls.lib / piece C) and every `.text$yc` / `.text$yd` initializer of a non-tail TU, in sh3.exe's
  address order, each fold mate of the previous link next to its name, an unreported survivor in the place of the
  folded row with its bytes, unreported functions behind their predecessor. This replaces the exact array's
  open problems for the code: object / emission order breaks (16 members), the ICF survivor race (139 groups) and
  the padding they cause. The code from 0x517586 on stays in link's own order and lands right by itself.
* Static code COMDATs (34 in `.text`, the `$E` initializers in `.text$yc/$yd`) become externals
  `NAME$s_MEMBER` in the linked copies (`fullarray.externalize_statics`; /ORDER ignores statics, LNK4037).
* `thunks.obj` (generated by `--thunks`): the 139 import thunks sh3.exe has in the middle of `.text`
  (MessageNet / SimData / FileManager / movietex at 0x4d66c0, Utils at 0x50ecd4) as `jmp [__imp_X]` COMDATs, so
  /ORDER can place them (an import library's thunk lands behind all ordered code). Needs `/FORCE:MULTIPLE`: the
  import members define the thunk names too (LNK4006, ours kept). It carries `@feat.00` (without it link drops
  `__load_config_used`: no LOAD_CONFIG directory).
* `/FORCE:MULTIPLE` also settles CrewAI's four FITTED in-TU copies (`AngleTo`, `BearingTo`, `RelativeBearing`,
  `DistanceTo`, selection ANY) against the out-of-line definitions of RadioReports / MisTDC / CareerUtils: the
  first definer wins, which is sh3.exe's binding (CrewAI's calls at 0x4c0b6e / 0x4c0d53 / 0x4c28d5 go to 0x4909c0,
  checked). The link log's LNK4006 list holds only those four and the thunks. (`fullarray.py`'s rename of such a
  pair, which pointed CrewAI's calls at its own copy, is replaced under `--order` by a deferral; with
  /FORCE:MULTIPLE it is not reached.)
* The three alias names of fableL22 stay weak externals of the filler, each to the definition at the same
  sh3.exe address: `CTDC::Destroy` -> `CTargetPtr::~CTargetPtr` 0x4b6f80, `MenuFontMetrics::GetTextWidth` ->
  `CFontBase::GetTextWidth` 0x50ec20, `g_CrewData` -> `g_CrewRanges` 0x56e720 (alias-decisions.md). Not
  original bytes, but a source-level naming debt.

**Comparison with E:\SH3\vanilla\sh3.exe.vanilla:**

| item | sh3.exe | from source |
|---|---|---|
| file size | 1,331,200 | same |
| entry / image base / subsystem / stack, heap / linker 7.10 | 0x11761e / 0x400000 / GUI | same |
| TimeDateStamp | 0x42ae9b3e | link time (not patched) |
| `.text` VA / vsize / raw | 0x1000 / 0x11bf8a / 0x11c000 | same |
| `.rdata` VA / vsize / raw | 0x11d000 / 0x1d0fe / 0x1e000 | 0x11d000 / **0x1d10e** / 0x1e000 |
| `.data` (+`.bss`) VA / vsize / raw | 0x13b000 / 0xf6128 / 0x9000 | same |
| `.rsrc` VA / vsize / flags | 0x232000 / 0xc98 / 0x40000040 | same / same / **0xc0000040** (cvtres 7.10.2240) |
| IMPORT / LOAD_CONFIG / IAT / RESOURCE directories | 0x133bf4 / 0x133058 / 0x11d000+0xa74 / 0x232000 | **0x133c04 / 0x133070** / same / same |
| exports, base relocations | none | none |
| import DLLs (18) and their order, names per DLL (651) | | same sets, same counts |
| IAT slot order | | 8 DLLs identical; 10 permuted (357 of 651 slots elsewhere) |
| resources (icon 1, group 101, version 1) | | identical bytes |
| function addresses (3,968 rows) | | **all equal** (2 by survivor) |
| `.text` bytes differing | | 62,590: 49,447 non-address bytes in the 25 equal-length DIFF rows (+496 address operands there); 12,417 address operands in 2,033 MATCH functions (moved `.rdata` data, permuted IAT slots); 230 outside functions (thunk / CRT operands); 0 non-address bytes in any MATCH function |
| `.rdata` bytes differing | | 81,100: 34 objects' constants in another order or a few bytes more / fewer (`fullarray_rdata.py`, net +20, the same as the exact array); 65 of 98 report-referenced `.rdata` names moved; IAT permuted |
| `.data` bytes differing / names | | 281 (pointers to moved `.rdata`); 126 of 126 referenced `.data` names at sh3.exe's address; `.bss` same start and size |

**Left open (not original-byte matters):** `.rdata` order / size inside 34 objects and the IAT slot order (both
the exact array's known residue: emission order and import load order; `thunks.obj` moves 139 imports' load
point, 259 -> 357 slots), the `.rsrc` write flag, the timestamp / Rich header (the layout's post-link step is
not applied by fullarray.py), the 25 DIFF rows, the three aliases.

**Test readiness (for the user; run it only on a COPY of the game folder, replacing sh3.exe there).**
* *No risk expected from:* moved `.rdata` constants and the permuted IAT (every reference is resolved by link;
  the loader fills the IAT by name), the resource flag, the timestamp, the aliases and CrewAI's four copies
  (they resolve to the very addresses sh3.exe calls), the ordered layout (code and `.data` at sh3.exe's
  addresses).
* *Real risk:* the 25 equal-length DIFF functions (register / instruction-order variants checked equivalent, not
  byte-proven). Exercise: Barracks (PageBarracks: BuildQualPage, ShowPoolRange, ShowCrewPage, MoveToCareer,
  TryPromote, Message, SetCampaignMode, Action), career start / date advance (CareerUtils PrepareCareerStart,
  UpdateCareerDate), Load Career (FillList, Message), torpedo loading page (PageTorpedo Message), crew transfer
  (PageTransfer Message), the shell/main menu (PageShell Action, Game LoadMenus), U-boat page gun lists
  (FillGunLists), attack map view (NavMap DrawAttackView), menu input (CMenuInput::Update), air strikes
  (MisFight UpdateAirStrikes), random mission targets (MissionGenerator PickTargetGroup), player names in the
  3D view (PageGame DrawPlayerName), water (SeaFFT / SeaFFTInv) and terrain (TerUtils UpsampleHeights).
* *Breaks by design:* anything that patches sh3.exe by file offset or data address (GWX's patched exe, Hsie /
  SH3 Commander exe patches, trainers): code offsets match, `.rdata` and IAT offsets do not. Test vanilla
  first (no mods), then a saved career, a single mission, and multiplayer menus if available.

**Side effects.** New: `SH3/sh3.rc` (source tree; buildtus ignores it), `tools/sh3_icon.py`,
`tools/fromsource_order.py`, `tools/fromsource_compare.py`. Changed: `tools/fullarray.py` (`--rc`, `--order`,
`--thunks`, `compile_rc`, `externalize_statics`, the ANY-copy deferral; defaults unchanged). No layout, header,
TU, report or test change. test_fullarray 3 passed. Slip: two small edits of fullarray.py / fromsource_order.py
were made with `python -c` string replacement instead of the Edit tool (contents verified afterwards).

## Handover (2026-11-18, fableL23: link's ICF survivor rule studied to the end (`icf-rule.md`): the fold-flip wall is a blind redraw of 16 bits per promotion; it is steered by a FITTED link device, the layout's `FITTED_ICF_NODES` (the user's decision); 15 members promoted, 37 -> 52 full members at 951 bytes / 13 groups / 0 flipped; the exact array steered from 35 to 85 right groups, 83 of them confirmed in a real link)

**State.** Default build (`run_members_frozen.py OUT -` on fresh private objects of the final tree, and
test_relink_sh3exe on its own fresh objects): **951 bytes**, 13 fold groups original, 0 flipped, **52 full members**
(+ Sensors, WaterObject; then + PageCareer, PageCareerMenu, PageFinal, PageRecognitionManual, MenuCtlFactory, Menu,
GunSightNames, PeriscopeView, PlatformsInfo, MisEvTrigObj, MisTDC, ConfigureMan, TerrainMaps), with eight FITTED
steering nodes. Without the nodes (`SH3_FITTED_ICF=0`) the same link flips seven groups (1,064,550 bytes). From
source **1,026,345 / 1,163,146 = 88.24%** (1,021,924 spliced, 165,922 in full members; bound 1008000 kept).
progress.py 3942/3970, 0 CONFLICTs, 88 ALIAS (unchanged: no source file was edited this pass). fullcheck 132 OK
(unchanged). Full private recheck over all 171 TU files: 0 LOST / FAIL / MISBIND / REBIND. test_relink_sh3exe +
test_fullarray + test_section_order + test_partition + test_icf_steer + test_linkicf: 42 passed, 1 xfailed.

**1. The rule (item 1 of the brief; `docs/icf-rule.md` sections 1, 2).** Already modelled exactly
(`link710-icf.md`, `tools/linkicf.py`); what this pass adds by controlled links (4 objects, 360 nodes, real link ==
model in every variant): the survivor does not depend on symbol names, on the COMDAT selection type or on the
symbol-table order; it depends on the section-table order and on the object order (reversing the objects redraws 8
and 9 of 9 groups); **the sort sees keys only**, so two sections of equal key (relocation count, size) can be
exchanged with no effect on any other node, and any other change of the key sequence redraws every group. The
link command leaves no freedom (the image pins the load order); the only inputs the image does not pin are the
places of the sections that leave no bytes.

**2. The 13 pinned groups and fableL22's table (item 2; `icf-rule.md` section 3, with the table of keys,
survivors and folded copies).** Nine survivors are carves in blobs, three are functions of full members, one is
the CRT pair. The default set had them right because it was grown by searching for sets that sort right: a blind
draw has all 13 right once in 82,944. A promotion adds the member's nodes to the array, which is such a draw:
7.4 flips expected, 5 .. 10 seen. The model run on the real promoted link's array names exactly the flipped tags
in all five links tried; nothing in a flip is a property of the promoted object.

**3. The exact array (`icf-rule.md` section 4).** 5,980 nodes, 139 groups, 669 live copies, 241 bits in the
survivors; 35 ok / 62 race / 34 twin. The side-effect-free lever (exchange of equal keys inside an object) fixes
7 of 96 groups: 284 of the 669 copies are the only free node of their key in their object.

**4. Steering (item 3; `icf-rule.md` section 5).** Two FITTED levers, both verified through real links:
* *dead nodes in blobs* (`FITTED_ICF_NODES`, the device retired on 2026-11-11): **applied**, see 5;
* *the order of a member's own discarded COMDATs* (header permutation, the `FULL_SECTION_ORDER` class;
  `icf_steer.py BUILD MEMBERS --apply`): Locations 6 flipped -> 0, Sensors + WaterObject + Env 4 -> 0; needs about
  20 discarded nodes; link's LNK1243 rule (an associative section may not precede its parent: a function moves
  with its `.debug$F`). Not wired. On the exact array it took the verdicts from 35 / 62 / 34 to **83 / 30 / 18** in
  17 minutes of blind search, confirmed by a real link of 102 permuted objects (model == link in all 139 groups,
  fold-survivor differences of the report 71 -> 34); it then stalls. This is the lever for the day no blob is left.

**5. The applied device (layouts/sh3exe.py `FITTED_ICF_NODES`, `FITTED_ICF_ARRAY`; the user's decision relayed by
the coordinator).**
* Eight dead COMDATs in five blobs (`G.SH3_Game` 3, `G.SH3_Pages_PageNetLobby` 2, `G.Mission_MisNet` 1,
  `A.game_scene` 1, `B.sh3commands_SH3Commands` 1), found by `icf_steer.py OUT - --nodes 8 --hosts ..` in 1,125
  model evaluations (seed 1) for the 52-member set. (The 39-member set, applied and tested first, had eight
  other nodes, found in 1,145 evaluations, the same list on the frozen objects of the study and on fresh
  objects of the final tree; every set needs its own.) They encode which copy survives in the 13 groups (16.3
  bits); they are one of very many solutions and no evidence about the original. The compiled objects are
  linked untouched.
* **Fragility, and the guard.** The nodes fit one key sequence. They must be searched again when a full member
  is added or removed or a code COMDAT of the link's array (a full member's function, a carve, a CRT member)
  changes its size or relocation count. `test_fitted_icf_nodes_match_the_array` compares the array's fingerprint
  (`icf_steer.py DIR --fingerprint`) with the layout's `FITTED_ICF_ARRAY` and says what to do;
  `test_icf_survivors_with_fitted_nodes` (the former `..without..`) checks the 13 survivors. Edits to TUs that are
  not full members cannot change the array. The three regeneration steps stand above the dict in the layout.
* **Trials of other member sets** must link with `SH3_FITTED_ICF=0` and be steered anew: the nodes fit the
  default set only. `run_members.py`'s default list has the 15 new members.

**5a. The bulk trial and the candidates left out (leads; `icf-rule.md` 5.6 has the table).** 67 library
objects had no finding of their own in the exact array's checklist and were not members.
* **Do not link as members (2):** `A.game_font` (the pages call `MenuFontMetrics::GetTextWidth`, the alias
  name only font's blob defines: alias-decisions.md; or `SH3_FULL_HOME_ALIASES=1`), `G.Mission_MisUnits` (scene
  refers to the blob label `d_52a0cc` in its `.rdata` range: the lone -1000.0f; the full object must export it
  or scene must take its own copy).
* **In a fold group without an acceptable survivor (5):** `G.menubase_menubase`, `B.sh3commands_InOutCmd_MisCmd`,
  `B.sh3commands_InOutCmd_InOutCmd` (their `??_G` copies fold together; sh3.exe's copy is 0x517570 in
  AI_SM_Actions' range, blob code without a carve: an `ICF_CARVES` entry, or AI_SM_Actions as a member),
  `G.SH3_Pages_PageMessage`, `G.SH3_Pages_PageStatus` (`??_GMenuGroup` / `??_GCPageStatus`: the home is
  GroupComStatus, fableL1's first-definer table).
* **Add fold groups (40):** the 20 that add one group each (PageCareerHist, PageAwards, PageUboatAces,
  PagePersFiles, PageNavalAcademy, PageAcademy, PageUboatUpgr, PageIngameOptions, PageNavigationMap,
  PageAttackMap, PageAttackPeriscope, PageObsPeriscope, PageUZO, PageCaptainLog, PageConsole, PageTDC,
  PageNetSessionSettings, UnitPicker, SoundCmd, CameraCmd; also PageAudioSettings, MapGrid with `.rdata`
  events) make 19 groups / 28.4 bits and the search ends at 3 or 4 wrong (8 seeds * 3,000); the others add two
  to nine groups (SaveMsgs 9, GameInfoSensor 6, PageLoadInMission, PageNetSync, ListModelCtl, MisContacts 5,
  ..). Nothing is wrong with them: the search of `icf_steer.py` is reliable at 16 bits and not at 28. Leads: a
  better search (more nodes and hosts, restarts, or the direct lever: the order of the folded-away copies
  themselves, `icf-rule.md` 5.1), or carves that take a group out of the race, or promoting them a few at a
  time while the bit count stays near 20.
* **No fold group, but a `.rdata` shift of their own in the hybrid layout (7):** PageComMain (-16), PageLoading
  (+60), MisUnitsConfig (-8), Env (+4) (`fullarray_rdata.py` events in the exact array too), MapQuad (+100: the
  map colours NavMap's blob still holds, fableL5), ContactSettings (-16), SH3Commands (-8) (read from the
  steered link's map: the blobs' `d_<va>` labels give the shift along `.rdata`). With the folds steered such
  a trial is 64,954 bytes with the imports intact (50 slots by name) instead of a megabyte: each is a
  data-range item of the layout (`FULL_RDATA_HEAD`, `FULL_DATA_ANCHOR` class) or a missing / extra constant.

**6. Method notes.**
* `fullarray.py` (and anything else that loads the layout) compiles every TU into BUILDTUS_OUT. Trial objects
  (permuted, probe) are silently replaced unless the load is frozen: `tools/run_members_frozen.py` (new) is
  fableL22's `rmh.py`; the same three lines froze `fullarray.py` for 4's real link.
* A member that takes part in no fold group (Sensors, WaterObject) keeps the group count at 13 and is steered in
  about a thousand evaluations. A bulk set that adds groups is not: 60 candidates at once give 45 groups / 72.7
  bits, and 5,000 evaluations went from 29 to 15 wrong. Promote in stages.
* What steering does not touch: a candidate's own residue (import load order, `.rdata` / `.data` sizes). With the
  folds right it is visible instead of a megabyte of moved code.

**7. Side effects to know.** Layout: `FULL_MEMBERS` + 15, `FITTED_ICF_NODES` (8 nodes, the device's comment
rewritten), new `FITTED_ICF_ARRAY` (CRLF kept). Tools: `run_members.py` (default list + 15), new `icf_steer.py`,
`run_members_frozen.py`. Tests: test_relink_sh3exe.py (`_layout_value`, new
`test_fitted_icf_nodes_match_the_array`, `test_icf_survivors_without_fitted_nodes` renamed `..with..` and its
assertion that the layout has no node removed), new test_icf_steer.py (4 synthetic checks, no link). Docs: new
`icf-rule.md`. No source file, no report, no header.

## Handover (2026-11-18, fableL22: whole-member trials of objects whose names a blob used to define link now (`FULL_DEFINED_NAMES`; menucontrols links, 15 single-member trials re-run: every one flips fold groups); the exact-array link's alias names 6 -> 3; PageShell.obj and PageTransfer.obj in sh3.exe's order as /Yu objects (members with order breaks 17 -> 16); imports, MapTools / Game / CrewAI order, `.rdata` not solved; no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects after the last edit, and
test_relink_sh3exe): **951 bytes**, 13 fold groups original, 0 flipped, 37 full members (no promotion). From source
**1,024,718 / 1,163,146 `.text` bytes = 88.10%** (1,021,924 spliced, 98,066 in full members; bound 1008000 kept;
unchanged: no annotated function's bytes changed). progress.py 3942/3970, 1,024,210 bytes, 0 CONFLICTs, **88 ALIAS**
(91). fullcheck **132 OK** on fresh objects of the final tree; failing on emission order only: RadioReports, MisNet,
gameinfo, menucontrols (the fold twin, annotation kept). test_relink_sh3exe + test_fullarray + test_section_order +
test_partition: 32 passed, 1 xfailed. Full private recheck over all 171 TU files (two new PCH sources) after the last
source edit: 0 LOST / FAIL / MISBIND / REBIND, no report's order list differs from re/progress. Source, report,
layout, tool and test mtimes unchanged from the start of the recheck to the last test (snapshot of 1606 files).

The exact-array link (`fullarray.py`, private objects built from scratch): `fa0` at the start (after fableS19's last
edits), `fa1` after this pass's last edit.

| | start (`fa0`) | end (`fa1`) |
|---|---|---|
| unresolved names of the link (all aliases) | 6 | **3** (`CTDC::Destroy`, `MenuFontMetrics::GetTextWidth`, `g_CrewData`) |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` / `.data` / `.bss` (report) | +28 / -6 / -6 / 0 / -12 / -4 / 0 | same |
| `.rdata` (report) | +20 (was +28 at fableL21's end: fableS19's edits) | +20 (not worked on) |
| IAT slots that differ | 259 | 259 |
| load sequence: elements (sh3.exe 730) / in common order | 729 / 712 | 729 / 712 |
| names out of the original load order / objects | 10 / 5 | 10 / 5 (Game 5, PageGame 2, PageLoading 1, menubase 1, MenuUtils 1) |
| members with order breaks in the link | 17 | **16** |
| members without any finding (report checklist) | 100 of 159 | 102 |
| fold groups `ok` / `race` / `twin` / `unknown` | 39 / 67 / 32 / 9 | 39 / 64 / 35 / 9 |

**Per-object distance list (order breaks in the link), `fa0` -> `fa1`:** PageShell **1 -> 0**, PageTransfer
**1 -> 0**; CrewAI 17 -> 17, MapTools 6 -> 6, PageUboat 5 -> 5, Game 3 -> 3, PageTorpedo 2 -> 2, PageLoadCareer
2 -> 2, RadioReports 2 -> 2, NavMap 2 -> 2, MissionGenerator 2 -> 2, gameinfo 2 -> 2, PageGame 1 -> 1,
PageNetSession 1 -> 1, TerUtils 1 -> 1, MineFields 1 -> 1; MisNet 2 -> 3 and scene 0 -> 1 (not edited: fold
survivors inside the object, which come and go between two links, fableL19 / fableL21).

**1. The LNK2005 of whole-member trials (item 1 of the brief): `FULL_DEFINED_NAMES` (layouts/sh3exe.py, default on,
`SH3_FULL_DEFINED_NAMES=0` off).**
* *Cause.* `EXTRA_CARVES` offers the 1-byte `ret` 0x4c4d80 in MisNet's blob as a selection-ANY COMDAT named
  `MenuGroup::OnClose` (the survivor Main's `IgnoreMessage` folds into). menucontrols.obj defines that name out of
  line (NODUPLICATES); its report has no row for it (the address is inferred from the pages' `OnClose`), so the
  `FOLDED_CARVES` rename was never reached and the two definitions met.
* *Rule.* (a) A carve whose name a full object defines NODUPLICATES keeps its bytes under `$icf_<va>`; (b) a name
  any full object defines is not exported by a blob as a plain symbol (the blob keeps another report name of the
  address or `$icf_`), neither from the reports' name table nor through another full object's undefined reference.
  Both are inert on the default member set (such a pair cannot link at all).
* *Measured on a private copy of the layout before the real file was edited:* default set 951 bytes / 13 groups /
  0 flipped, the rule prints nothing; `G.menubase_menucontrols` links (0 unresolved, sh3.exe's file size). The
  real file is byte-identical to the measured copy; the default relink was repeated on the real layout (951).
  **Slip:** a first, narrower form of the rule stood in the real layout unmeasured for a few minutes at the start
  of the pass (removed on the coordinator's message, the file byte-identical to its backup at 03:00:31).
* *`run_members.py`'s `OnClose` tag* looks for the carve's old name: with menucontrols as a member the group is
  reported flipped although its survivor may be the same bytes (the name is `$icf_4c4d80` then). Not changed.

**Single-member trials (real `run_members.py` on frozen private objects, the layout with the rule), one extra
member each:**

| member | differing bytes | flipped groups | note |
|---|---|---|---|
| (default set) | 951 | 0 | 13 groups |
| menubase_menucontrols | 1,096,404 | 8 + 2 new | links now (was LNK2005) |
| Sensors_Sensors | 992,873 | 8 | fableL20: 8 |
| Mission_CampaignRadioMessages | 1,043,236 | 5 | fableL20: 5 |
| game_scene | 1,090,541 | 9 + 1 new | |
| InOutCmd_AI_SM_Actions | 1,091,979 | 6 + 3 new | fableL20: the same |
| game_SunHalo | 1,093,737 | 8 | |
| SH3_Pages_PageEffects | 1,098,083 | 9 + 2 new | fableL20: 9 + 2 |
| game_WaterObject | 1,099,109 | 9 | fableL20: 9 |
| game_Locations | 1,101,549 | 6 | |
| Menu_MapGrid | 1,123,209 | 8 | |
| game_MineFields | file +4,096 | 8 + new | |
| game_Terrain | file +4,096 | 10 + new | |
| Menu_ListModelCtl | file +4,096 | 10 + 3 new | |
| game_font | does not link | - | `MenuFontMetrics::GetTextWidth`: the blob's alias name (needs `SH3_FULL_HOME_ALIASES=1`) |

No trial is at 951 and none has fewer than five flipped groups: the fold-flip wall of every single promotion
since fableL12 stands, and it is not an object matter (the same objects have no finding in the exact array).

**2. Imports (item 2): nothing solved; three readings.**
* **MenuUtils (default full member): measured again through the real default relink on a private object, not
  applied.** `<math.h>` behind ParseIntList: the model has 9 names in 4 objects, MenuUtils.obj differs only in
  COMDAT order; the default build is **687,345 bytes** with it (`IsKindOf` and `MUList` flip), fableL16's number
  exactly. The position of the include has no second form (it must stand in front of SplitDegrees), so there is
  no neutral variant: the form waits for a default build whose fold survivors do not depend on MenuUtils.obj's
  section order.
* **PageGame's two names belong to MenuUtils or MenuMovie, not to PageGame.** sh3.exe loads `ProjectToViewport`
  and `VectorInverseTransform` between MenuUtils' `DrawPrimitive` (DrawMarker) and MenuMovie's `QuatToColor`
  (DrawLogText), last use first as DrawPlayerName uses them: a dropped COMDAT with DrawPlayerName's projection in
  MenuUtils.obj behind DrawMarker, or in front of MenuMovie's DrawLogText. No live function of either range calls
  the two imports. A helper of MenuUtils.h that PageGame's DrawPlayerName expands would also be a lead for that
  STUB row's esi / edi swap. Not built (MenuUtils is the blocked object above; the body is not known).
* **Game:** `_purecall` is in sh3.exe's place already (cl-emission-order.md, fableL22); only the five sAutoList
  slots are early. menubase: `??_GMenuTimerController` stands exactly where sh3.exe first names
  `GetClassID@sController`, so the only thing wrong is the standalone copy of the in-class constructor in front,
  which needs menubase.h (not edited, as briefed). PageLoading, the six msvcr71 phantoms: not opened.

**3. Order (item 3): PageShell and PageTransfer applied; the rest read (cl-emission-order.md, fableL22).**
* **PageShell.obj, PageTransfer.obj: the TU's own PCH** (SH3/build.json `tu_options`; new
  SH3/Pages/PageShell_pch.cpp = `<stdio.h>` + PageShell.h, PageTransfer_pch.cpp = PagesI_ext.h). FITTED like the
  other pages' PCH sets. `??_GCPageShell` behind HideInfo and `??_GCPageTransfer` behind Action as in sh3.exe;
  every section of both objects byte-identical to the plain compile's but for the dropped `operator new`; report
  order entries PageShell 1 -> 0, PageTransfer 1 -> 1 (the one left is `Refresh`, annotated at its fold survivor
  in another object's range; 0 breaks in the link). Neither is a default full member; the default relink was
  measured with both probe objects before the edit (951 / 13 / 0) and after.
* **PageLoadCareer, TerUtils, PageTorpedo, PageUboat:** the same recipe measured with several PCH boundaries, no
  form found (one or two functions off, or users deferred). **MapTools, Game:** read as count releases; CrewAI,
  NavMap, MissionGenerator, PageGame, PageNetSession: not opened.

**4. Aliases (item 4): 6 -> 3** (alias-decisions.md, fableL22): `CMenuFontList::Add` news font.cpp's `CFont` and
asks `IsLoaded()` (menumanagers.cpp; `Add` byte-identical); `CFontBase::ComputeLines` takes `unsigned short flags`
in font.h / font.cpp as its four callers declare it (byte-identical). Left: `GetTextWidth` (a shared view class in
menucontrols.h, twelve users, six default full members), `CTDC::Destroy`, `g_CrewData` (not started: 61 uses in
three TUs with DIFF rows). `.rdata`: not worked on.

**5. Method notes for the next pass.**
* A layout variant is measured without touching re/layouts by executing a private copy's text under the real
  file's path (`rmh.py`: `relink.load_layout` replaced, `buildtus.compile_one` returning frozen objects): a trial
  takes about ninety seconds, and a probe object is measured by copying it over the frozen one.
* The `??_G`-in-the-middle entries of page objects are a /Yu boundary question; try the page's own header as the
  last PCH header first (it was right for PageAudioSettings, PageShell; the ext header for PageTransfer).
* `fullarray_imports.py`'s "original neighbours" name the objects a misplaced name belongs between; PageGame's
  record had been read as "the head of PageGame" since fableL18.

**6. Side effects to know.** Source: menubase/menumanagers.cpp (lines 9, 585-586; 697 lines kept, LF),
game/font.h (line 101), game/font.cpp (line 194) (CRLF kept), SH3/build.json (two `tu_options` entries, 45 -> 49
lines), new SH3/Pages/PageShell_pch.cpp and PageTransfer_pch.cpp (the TU file count is 171; recheck and buildtus
compile them as empty TUs like the other PCH sources). Reports refreshed: menumanagers, font, PageShell,
PageTransfer. Link level: re/layouts/sh3exe.py (`FULL_DEFINED_NAMES`: one block and one helper in build_pieces,
one condition in the undefined-reference loop, the switch; CRLF kept). No header of lib/include, no Kernel.h,
NetStream.h, menubase.h, SimData.h, PageUboat.h; no tool, test or default member set change; no function body of a
DIFF row touched. Dropped COMDATs: PageShell.obj and PageTransfer.obj one less each (`operator new`).

## Handover (2026-11-18, fableL21: menucontrols.obj in sh3.exe's order (19 -> 0 order breaks in the exact-array link, `.rdata` +36 -> +28; report order entries 22 -> 3, the three are two out-of-range copies and one fold twin); CrewAI / MapTools read, not opened; imports, aliases, `.rdata` rest not worked on; no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects after the last source edit, and
test_relink_sh3exe): **951 bytes**, 13 fold groups original, 0 flipped, 37 full members (no promotion). From source
**1,024,718 / 1,163,146 `.text` bytes = 88.10%** (1,021,924 spliced, 98,066 in full members; bound 1008000 kept;
unchanged: this pass changed no annotated function's bytes). progress.py numbers: see STATUS.md (this pass adds no
MATCH and no ALIAS change; fableS19's PageUboat.h change during the pass resolved the two `TNodeList::GetAt` aliases).
fullcheck **132 OK** as before; failing on emission order only: RadioReports, MisNet, gameinfo, and menucontrols on
the fold twin alone (below). test_relink_sh3exe + test_fullarray + test_section_order + test_partition: 32 passed,
1 xfailed. Full private recheck over all 169 TU files after the last source edit, fableS19 held:
0 LOST / FAIL / MISBIND / REBIND; one report's order list differs from re/progress before the refresh
(PageBarracks 2 -> 3, the known cost below; refreshed).

The exact-array link (`fullarray.py`, private objects built from scratch): `fa0` at the start, `fa0b` re-taken
after fableS19 applied its PageUboat.h / `Message` change, `fa1` after this pass's last source edit.

| | start (`fa0`) | re-baseline (`fa0b`) | end (`fa1`) |
|---|---|---|---|
| unresolved names of the link (all aliases) | 8 | 6 (S19: the two `GetAt`) | 6 |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 | 1,331,200 |
| `.text` (report) | +12 | +44 | +28 |
| `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` / `.data` / `.bss` | -6 / -6 / 0 / -12 / -4 / 0 | same | same |
| `.rdata` (report) | +36 | +36 | **+28** (menucontrols' vftables are in sh3.exe's order: its span delta +20 is gone) |
| IAT slots that differ | 259 | 259 | 259 |
| load sequence: elements (sh3.exe 730) / in common order | 729 / 712 | 729 / 712 | 729 / 712 |
| names out of the original load order / objects | 10 / 5 | 10 / 5 | 10 / 5 (not worked on) |
| members with order breaks in the link | 20 | 18 | **17** (menucontrols 19 -> 0) |
| members without any `.text` entry or span delta (`rank.py`) | 48 of 159 | 47 | 45 (fold-survivor noise, fableL20) |
| fold groups `ok` / `race` / `twin` / `unknown` | - | 40 / 60 / 38 / 9 | 39 / 67 / 32 / 9 |

**Per-object distance list (order breaks in the link), `fa0b` -> `fa1`:** menucontrols **19 -> 0** (no entry of any
kind left for the object); CrewAI 16 -> 17 (not edited: fold survivors); MapTools 6 -> 6; PageUboat 6 -> 5 (S19);
Game 3 -> 3; MisNet 2 -> 2; RadioReports 2 -> 2; PageTorpedo 2 -> 2; gameinfo 2 -> 2; MissionGenerator 2 -> 2;
NavMap 2 -> 2; PageLoadCareer 2 -> 2; with 1: PageShell, PageGame, PageTransfer, TerUtils, PageNetSession,
MineFields (PageNetLobby / GameInfoSensor / scene come and go with the fold survivors between two links).

**1. menucontrols.obj (item 1 of the brief): applied.** Mechanisms: cl-emission-order.md, fableL21.
* *Natural:* the file is class by class in address order (every in-place function at its address rank; the control
  constructors in front of their classes' members, where their `__LINE__`s say); `~MenuStatBmpArray` behind its
  constructor; the six out-of-line `IsKindOf` and `MenuScrollText::SetText` are `inline` (emitted behind their
  constructor, in front of `??_G`); menucontrols.h: MenuRadio's copy constructor declared in front of `CloneItem`,
  `SetLabelText` / `SetLabelString` defined behind class MenuControl with `Text` first.
* *FITTED:* `MC_L1` (empty late inline) in `MenuLabel::Place`, `Layout` and the two MenuControl constructors;
  `MC_L2` (two-level chain) in `UpdateMenuTooltip`, `MenuGroup::Action`, CMenuRuntimeClass's constructor and `Find`;
  `MC_G_DELETE(MC_L1();)` in class MenuControl and MenuStaticText (menucontrols.h; the macro is empty unless
  `MENUCONTROLS_CPP` is defined, which only menucontrols.cpp does). Three dropped COMDATs more in the object
  (`MC_L1`, `MC_L2`, `MC_L2b`). None is large: nothing added to pinned_matches.
* *How the file was changed.* menucontrols.cpp's reorder is a **scripted permutation of whole line blocks**
  (coordinator's approval for this one file; `mcs.py` / `apply.py`, scratch): about 860 lines of function blocks
  moved into the file's blank pads, the pads in front of `__LINE__` users recomputed, the surplus blank lines (the
  pads the moved blocks used to stand behind) kept in front of the file's last function so the line count stays
  4185. Verified by script right before and after: the real file was the measured baseline (md5); the multiset of
  non-blank lines is unchanged but for 19 lines out (the three ListBox `Set*Bitmap` bodies in their four-line form
  and four banner comments of the old layout) and the three functions' compact form in; every `__LINE__` /
  `MENU_NEW` line keeps its number; LF, no NUL; one `os.replace` from a scratch temp file. The devices, the
  `inline`s, the destructor's move and the header were then done with the Edit tool and the real files compared
  byte for byte with the measured variant. sh3match 186/186, every COMDAT's bytes and relocation targets equal to
  the pre-edit object's.
* *anncheck:* 12 entries, expected: the annotations of the list at the top of the file (lines 38-50: header inlines
  and `??_G`, no function behind them) used to have `~MenuStatBmpArray`'s definition on line 52 as their "next code
  line"; every annotation that stands in front of a function binds the same line as before.
* *Known cost (fableS19's TU):* moving `SetLabelText` / `SetLabelString` inside menucontrols.h changes
  PageBarracks.obj's pointer-ordered `??_E` thunk batch (report order entries 2 -> 3, no function's bytes, bindcheck
  clean) and moves one unreported COMDAT of PageNetResults.obj (`vector::capacity`); the other header changes move
  nothing (object-by-object comparison of all 161 objects: code, COMDAT order, undefined externals).
* *Left:* `??_GMenuCheckBox` is byte-identical to `??_GMenuControl` and annotated at the same address 0x4d4320
  (line 44). The link folds it into the first copy as sh3.exe did (0 breaks in the exact array), sh3match and
  fullcheck count the second copy (one order entry; fullcheck's span is one 64-byte slot too long). Turning line 44
  into a plain comment would make the object pass fullcheck (133) at the price of one annotated function less in
  progress.py's totals; not done (a counting decision for the coordinator).
* *Promotion trial (one, real build, `run_members.py OUT G.menubase_menucontrols` on the post-edit objects):* the
  link stops with LNK2005, `MenuGroup::OnClose` is already defined by MisNet's blob (the fold home 0x4c4d80 lies in
  MisNet's range and the hybrid layout names it there). A layout matter (the name has to leave the blob, as
  FULL_OWN_NAMES does for other fold homes), not an object matter; not done.

**2. CrewAI, MapTools, PageUboat, Game, PageTorpedo, MisNet and the 1-2-break objects (item 2): not opened.**
CrewAI and MapTools were read (cl-emission-order.md, fableL21: MapTools' generated functions stand between the
file's functions from `Load` on; a /Yu compile through MapTools.h is not the picture; CrewAI's end phase of about
45 functions is not in file order). PageUboat was left to fableS19's edits. Game / PageTorpedo / MisNet: not read.

**3. Imports (item 3): read only.** Game's five names are the sAutoList virtuals of CMenuRuntimeClass's vftable:
ours names them (and `_purecall`) with `??1CMenuRuntimeClass`, the object's third COMDAT; sh3.exe names `_purecall`
between LoadFonts and AttachToSlots and the five behind CreateCameraManager, so two different vftables introduce
them there. Not solved. The six msvcr71 phantoms: not worked on.

**4. Aliases, `.rdata` (item 4): not worked on** beyond the table (6 aliases left: `CTDC::Destroy`, the four font
names, `g_CrewData`; `.rdata` +28).

**5. Method notes.** `mcb.py` / `mcs.py` (gone with the scratch directory, described in cl-emission-order.md) make
a file with `__LINE__` pads a permutation problem: blocks keyed by annotation address, pinned tails, pads
recomputed. Three compiles decide a variant; the header side needs an object-by-object comparison of every
includer, because /Yu objects reorder pointer-tied batches on any header text move (two of 161 here).

**6. Side effects to know.** Source: menubase/menucontrols.cpp (permutation + devices, 4185 lines kept),
menubase/menucontrols.h (lines 6-15 rearranged for the macro block, 64, 93-105 (the two inlines; 13 blank lines of
MenuGroup's pad taken out), 248, 369-370, 384-388, 568-580 (now blank); 582 lines kept, CRLF kept, every `MENU_NEW` line at its number). Reports refreshed: menucontrols,
PageBarracks. No build.json, layout, tool, test or default member set change; no lib/include, Kernel.h,
NetStream.h, menubase.h, SimData.h, PageUboat.h.

## Handover (2026-11-18, fableL20: MineFields.obj and AI_SM_Actions.obj in sh3.exe's order (fullcheck 130 -> 132 OK; AI_SM_Actions' `.rdata` is the image's); the exact-array link's alias names 15 -> 8; the per-object distance list; promotion trials unchanged (no trend); `.rdata` total, the 10 import names, menucontrols / RadioReports / gameinfo not solved; no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects after the last edit, and
test_relink_sh3exe): **951 bytes**, 13 fold groups original, 0 flipped, 37 full members (no promotion). From source
**1,024,718 / 1,163,146 `.text` bytes = 88.10%** (1,021,924 spliced, 98,066 in full members; bound 1008000 kept).
progress.py 3942/3970, 1,024,210 bytes, 0 CONFLICTs, **92 ALIAS** (97), 10 pinned (no annotated function's bytes
changed). fullcheck **132 OK**; failing on emission order only, all MATCH: RadioReports, MisNet, menucontrols,
gameinfo. test_relink_sh3exe + test_fullarray + test_section_order + test_partition: 32 passed, 1 xfailed. Full
private recheck over all 169 TU files after the last source edit: 0 LOST / FAIL / MISBIND / REBIND, no report's
order entries differ from re/progress (fableS19 was held; nothing but this pass's files changed during the checks).

The exact-array link (`fullarray.py`, private objects built from scratch): `fa0` at the start, `fa_end` after the
last edit. Section rows are the report's own column.

| | start (`fa0`) | end (`fa_end`) |
|---|---|---|
| unresolved names of the link (aliases / undefined at a known address / without an address) | 15 (15 / 0 / 0) | **8 (8 / 0 / 0)** |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` / `.data` / `.bss` (report) | +12 / -6 / -6 / 0 / -12 / -4 / 0 | same |
| `.rdata` (report) | +36 | +36 (AI_SM_Actions' four order events are gone; no object's net changed) |
| IAT slots that differ | 259 | 259 |
| load sequence: elements (sh3.exe 730) / in common order | 729 / 712 | 729 / 712 |
| names out of the original load order / objects | 10 / 5 | 10 / 5 (not worked on) |
| members with order breaks in the link (`fullarray_report.py`) | 20 | 19 (AI_SM_Actions 2 -> 0; MineFields 3 -> 1: the one left is a fold survivor inside the object, verdict `twin`) |
| members without any `.text` entry or span delta (`rank.py`, below) | 49 of 159 | 48 of 159 (noise of the fold survivors: 48, 49 and 54 in the three links in between) |
| fold groups `ok` / `race` / `twin` / `unknown` | 60 / 52 / 24 / 9 | 45 / 60 / 32 / 10 (44 / 57 / 36 / 10 and 67 / 53 / 17 / 10 in between: the survivors are redrawn by every node, fableL1) |

**1. Order (item 1 of the brief).** Mechanisms and probes: cl-emission-order.md, fableL20.
* **MineFields.obj: 4 real breaks -> 0.** Natural: `#include "../Kernel/Kernel.h"` in front of Locations.h (the
  exception classes' `??_G` then do not wait for the inline `operator delete`: `??_Gout_of_range` 0x50b660 is the
  object's first function), the two Clear in front of AddLine (address order). FITTED: `MF_L1` in
  `CMineItem::Place` (one walk late: the tree's node constructor 0x50b700 then stands between the two Place), dead
  references in the two Clear (`insert`) and in `CMineFields::Load` (a local map). The five helper inlines lost
  `static` (local COMDATs count in fullcheck's span, fableL17). 27/27, every reported function byte-identical.
* **AI_SM_Actions.obj: 2 breaks (and the walks fableL15 had measured) -> 0, and the object's `.rdata` is the
  image's.** FITTED: late-inline chains `A_L1` / `A_L2` / `A_L3` in ten functions, a class `operator delete` and
  a late call in DECLARE_SM_ACTION, an explicit instantiation that asks for OrdersQueue's vftable first. Natural
  (from the image's `.rdata`: `??_7OrdersQueue` between `"on"` and `"Str"`): OrdersQueue's constructor is an inline
  of the .cpp in front of IsKindOf. 29/29.
* **menucontrols (20), RadioReports, gameinfo: read, not solved** (the reading of menucontrols' original file from
  its `__LINE__`s and pads is in cl-emission-order.md; RadioReports and gameinfo need header changes this pass
  could not make: SimData.h, a precompiled gameinfo.h).
* **The per-object list.** `rank.py` over `report.json` (order breaks, size differences, copies kept here that
  the image has elsewhere / not at all, original functions folded or selected elsewhere, discarded, absent, span
  deltas). At `fa_end`: 48 members with nothing; about 45 with only a data span delta (boundaries and literal
  order); about 40 whose only entries are one or two fold survivors (array noise); the ones with real work:
  menucontrols 19 and CrewAI 16 order breaks, MapTools 6, PageUboat 6, Game 3, PageTorpedo 3, MisNet 3 (the
  device's remainder), RadioReports / NavMap / PageLoadCareer / MissionGenerator / gameinfo 2, PageShell / PageGame /
  PageTransfer / PageNetSession / TerUtils / GameInfoSensor / scene 1 (most of them objects with DIFF rows).

**2. Aliases (item 2): 15 -> 8.** alias-decisions.md, fableL20. Renames: `CGameInfoStream::ReadBytes` /
`WriteString` -> the definers' `CNetStream` names through a two-member view (gameinfo.cpp, no function body
touched), `GetSavePrompt` -> `GetMultiplayerValue` (PageNetSession.cpp). Fold twins defined where their class is:
`SSaveDate::~SSaveDate` (MapTools.cpp), `CChatLines::Clear` / `Get` (PageNetSession.cpp), `CReplayList::Remove`
(PageLoadInMission.cpp). Left: `TNodeList<..>::GetAt` x2 (a body changes PageUboat's DIFF `Message`), `CTDC::Destroy`,
the four font names, `g_CrewData`.

**3. `.rdata` (item 3): attributed, total unchanged.** `fullarray_rdata.py --events` net per object at `fa_end`:
PageBarracks +36 / PageMessage -36 and PageUboat -232 / PagePatrolHist +224 (boundaries), PageBackground +8,
PageTransfer +8, PageLoadCareer -8, PageComMain -16, RadioReports +4, PageLoading +60 and scene +80 against
menucontrols -72, MapGrid +8, MapTools -8, MisUnitsConfig -8, MisConsole -4, menumanagers +4, Terrain -8, Env +4,
MineFields -4, the head -4. A scan of every pooled literal of the link for its first definer in the image found
four that differ: 3.0f (image: first in PageBarracks' range 0x520640, ours MenuMovie: a PageBarracks DIFF row should
use it), the double 0x3e14000000000000 of PageTransfer's DIFF row (**not in the image at all**), -pi (MapQuad /
NavMap: the partition's boundary) and MisUnits' `".trace"` (fableL7). The two DIFF leads went to the structural
agent. **Method that worked on AI_SM_Actions and is open for the others:** read an object's range dword by dword
against the link's (vftables and paddings included): a vftable or literal that stands earlier in the image is a
function, or a dropped copy, compiled earlier. Terrain (`??_7CTerrainSector` between `"Ambient"` and 0.0025f in
the image, behind 0.04f in ours), Env (`"EndDate"` / `"StartDate"`), MapGrid (a one-slot vftable and a double) are
the next candidates.

**4. Imports (item 4): not worked on.** 10 names / 5 objects as before.

**5. Promotion trials (item 5), real build, single members on the final tree: no trend.** Sensors 8 flipped groups
(fableL12: 8), CampaignRadioMessages 5 (5), WaterObject 9 (9), PageEffects 9 + 2 new (9 + 2), AI_SM_Actions 6 + 3
new (1,091,979 bytes), MineFields 9 + new groups and a file 4,096 bytes longer. The trials run on the hybrid base,
whose node array is the blobs' and does not contain what this pass changed (objects that are spliced by address);
they cannot show the exact array getting closer. In the exact array itself the fold verdicts are redrawn by every
change (the table). **Neither is a usable progress measure**; what can be counted is the list of 1.

**6. Method notes for the next pass.**
* A relink or exact-array run takes about four minutes here; `probehook.py` (twenty lines: `buildtus.compile_one`
  replaced for the TUs that have a probe object) runs the real `run_members.py` / `fullarray.py` on objects of the
  tree copy before a real file is touched.
* A dead reference moves a function past template members, a late-inline chain past functions only.
* fullcheck's span counts local COMDATs: check the span, not only the order, when a row first passes.
* `E:\SH3\build\fableL20\scr` (gone): `op.py`, `dv.py`, `dw.py`, `rank.py`, `lit.py` (first definers of pooled
  literals), `pm.py` (private sh3match against re/progress, then the refresh), `chk.py` (real file against the
  measured copy and its backup, anncheck), `snap.py`, `recheck.py`, `fa.sh`, `rm.sh`.

**7. Side effects to know.** Source (line counts and line endings kept in all): game/MineFields.cpp (lines 4-5,
14, 50-52, 55, 73, 79, the two Clear moved from 306-322 to 117-133 with one device line each, 295, 341),
sh3commands/InOutCmd/AI_SM_Actions.h (lines 11, 19, 46, 66) and .cpp (lines 30, 35, 123, 168, 173, 176, 199, 256,
318, 327, 347, 359, 371, 386), game/gameinfo.cpp (5666, 5673-5674), SH3/Pages/PageNetSession.cpp (93, 405, 413, 455,
518), SH3/Pages/PageLoadInMission.cpp (102), Menu/MapTools.cpp (184). anncheck 0 mismatches in all. New dropped or
folded COMDATs in the exact array: MineFields.obj `MF_L1` and four external helpers (were local), AI_SM_Actions.obj
nine (`A_L*` x6, `A_T<OrdersQueue>::make`, the constructor's copy, `~InOutCmd`), MapTools.obj 1, PageNetSession.obj
2, PageLoadInMission.obj 1. No header of lib/include, no Kernel.h, NetStream.h, menubase.h, SimData.h; no
build.json, layout, tool, test or default member set change.

## Handover (2026-11-18, fableL19: scene.obj's vftables and imports are sh3.exe's (import names out of order 14 -> 10 in 6 -> 5 objects); the exact-array link has no name left without a definer but the 15 aliases (16 -> 15: `SetSecondsUntilReport` needs no SimData.h change); MisNet links as a whole member with `FULL_HOME_ALIASES` and is not promotable (fold flips, 1,080,466 bytes); `.rdata` +28 -> +36 (see 1.); Game / PageLoading / menubase / MenuUtils imports, the order objects and the aliases not done; no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects after the last edit, and
test_relink_sh3exe): **951 bytes**, 13 fold groups original, 0 flipped, 37 full members (no promotion). From source
**1,024,717 / 1,163,146 `.text` bytes = 88.10%** (1,021,923 spliced, 98,066 in full members; the +380 are fableS17's;
test bound 1008000 kept). progress.py 3942/3970, 1,024,210 bytes, 0 CONFLICTs, 97 ALIAS, 10 pinned (fableS17's
3941/3969 and 1,024,209 plus this pass's new annotation 0x4c4d80, a 1-byte body; no annotated function's bytes
changed here). fullcheck **130 OK**; failing on emission order only, all MATCH: RadioReports, MisNet,
menucontrols (all MATCH since fableS17, new on the list), gameinfo, MineFields, AI_SM_Actions.
test_relink_sh3exe + test_fullarray + test_section_order + test_partition: 32 passed, 1 xfailed. Full private
recheck over all 169 TU files after the last source edit: 0 LOST / FAIL / MISBIND / REBIND (source, report, layout
and tool mtimes unchanged from its start to the last test).

The exact-array link (`fullarray.py`, private `BUILDTUS_OUT` built from scratch): `fa0` at the start, `fa_end`
after the last edit. Section rows are the report's own column.

| | start (`fa0`) | end (`fa_end`) |
|---|---|---|
| unresolved names of the link (aliases / undefined at a known address / without an address) | 16 (15 / 1 / 0) | **15 (15 / 0 / 0)** |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` / `.data` / `.bss` (report) | +12 / -6 / -6 / 0 / -12 / -4 / 0 | same |
| `.rdata` (report) | +28 | **+36** (not an improvement of the total: see 1.) |
| IAT slots that differ | 259 | 259 |
| load sequence: elements (sh3.exe 730) / in common order (`fullarray_iat.py`) | 729 / 708 | 729 / **712** |
| names out of the original load order / objects (`fullarray_imports.py`) | 14 / 6 | **10 / 5** (Game 5, PageGame 2, PageLoading 1, menubase 1, MenuUtils 1) |
| order breaks in the link (`fullarray_report.py`): MisNet / scene | 3 / 0 | **1** / **1** (scene: the link keeps `??_GCSceneNode`, behind LoadScene, as the survivor of the pair; sh3.exe keeps the copy in front of it. A `twin` verdict, see 1.) |

**1. scene.obj (item 1 of the brief, and scene's four import names of item 3). Applied.** Mechanisms and probes:
cl-emission-order.md, fableL19.
* *What the image says.* A function's literals and vftables are emitted last use first. sh3.exe has
  `??_7CSceneNode` 0x52d988 inside LoadScene's literals (at its `new CSceneNode`) and `??_7CSceneSector` 0x52dde8
  inside Answer's, and loads Answer's imports as one list with `??0sSectorAlignedBox` at the place of the `new`:
  both functions were the first compiled users of those vftables, no constructor copy stood in front of them.
  fableL18 had read the first vftable one function early ("between CreateFigure's and LoadScene's literals").
* *The forms.* (a) natural: the helpers AddLoadError .. `CSiblingSwitch::Action` stand in the file between
  CreateFigure and LoadScene (157 whole lines moved up from behind Message): the place of CSiblingSwitch's
  constructor in the file is the place of its `??_G` among the deferred functions (0x4d7fc0), and the constructor
  itself is compiled in place as before. (b) natural: LoadObjectLibrary uses the helper `LoadLoggedQuiet` where
  its four lines were written out twice (byte-identical; without it the function is compiled in place after the
  move, which is how the written-out form showed). (c) FITTED: the constructors of CSceneNode (behind LoadScene)
  and CSceneSector (behind Answer) call an inline that closes a call cycle back to their user (`Sc_L3`, `Sc_L2`,
  argument 0, no code): c2 compiles the user first with the constructor expanded. fableL18's `Sc_L1` is gone.
  0x4d7fc0 is bound to `??_GCSiblingSwitch` (marker).
* *Measured.* 47/47 byte-identical, 0 order entries, fullcheck OK, every function, literal and vftable COMDAT
  equal to the unedited compile's; the vftables of the object in sh3.exe's order; the object's four import names
  in place. scene is not a default full member (the hybrid build splices its functions by address), so the
  default relink was measured right after the real edit: 951 / 13 groups.
* *What it costs in the exact array.* `??_GCSiblingSwitch` (in front of LoadScene) and `??_GCSceneNode` (behind
  it) are byte-identical, and the link keeps the second: LoadScene stands 32 bytes early there (one order break,
  verdict `twin`). With fableL18's form both copies stood in front of LoadScene and either survivor gave the
  image's layout. The survivor of a pair inside one object is the link's sort of the node array (fableL15); it is
  not decided by the source. If the next pass finds that the image cannot have had a copy behind LoadScene, the
  vftable position needs another explanation; nothing found here says so.
* **`.rdata` +28 -> +36.** scene's range now differs from the image's only by first-definer literals (the
  menucontrols.h path literal +76, `".trace"` +8, `","` -4, alignment). The boundary scene / gameinfo showed one
  dword only the image has, **-1000.0f at 0x52dea4**, referenced by nothing: gameinfo.obj's plain `.rdata` (the
  header constant five other objects have, fableL7). Applied as a FITTED `extern const float` (game/gameinfo.cpp
  line 18; every section of the object identical, 156/156, the four thunks in their old order on the real tree).
  With it the linked `g_gi52dea4` / `??_7CMsgRecord` are adjacent as in the image and the padding in front of
  `??_7CGameInfoMsg` (0x52ecf4) appears as in the image. Both are bytes sh3.exe has (+4, +4), and the report's
  total went up by exactly those 8: the surplus of the link sits elsewhere (the rows of fableL17's list) and was
  partly hidden by these two missing items. Stated plainly: the object ranges are closer to the image, the
  group's total is 8 bytes further from it.

**2. MisNet as a whole member (item 2).**
* **`SetSecondsUntilReport`: solved in MisNet.cpp alone, no SimData.h change.** SimData.h's `SIMDATA_API` is
  empty for clients, so the call through the real class `CUnitGroup` (line 528) already has the plain decorated
  name the import library's thunk defines (alias-decisions.md, fableL19). Every section of MisNet.obj identical,
  thunk batch included. The two earlier records were wrong about the header.
* **`MenuGroup::OnClose` and `??1SSaveDate`: who defines them.** Both are names of sh3.exe's 1-byte `ret` fold
  group, whose survivor 0x4c4d80 lies in MisNet's range (behind the last GetObjectType 0x4c4d70; in our object the
  empty late inline `MN_L1` stands at that place, unreferenced; the creators' `vf03` are the referenced copies).
  In the exact array `OnClose` is menubase.obj's own COMDAT and `??1SSaveDate` is one of the 15 aliases (no object
  defines it; PageSaveInGame / PageReplay call it). In the hybrid link the blobs that owned those COMDATs have
  them folded away, and MisNet as a blob exported every report name of 0x4c4d80: 64 pieces name the address as
  `??1SSaveDate`, 28 page members name `OnClose`. As an object MisNet defines only its own names.
* **`FULL_HOME_ALIASES` (layouts/sh3exe.py, opt-in `SH3_FULL_HOME_ALIASES=1`; relink.py `FullObj.aliases`).** For
  a name whose address lies in a full member that does not define it, the member's linked copy gets a weak
  ALIAS external onto its own symbol at that address (the form cl writes for `??_E` -> `??_G`); no node is added
  to the ICF array. It needs the address in the member's report: MisNet.cpp line 9 is an annotation for
  0x4c4d80 now (a comment line reused; the binder takes `vf03@TObjectCreator<CUpdateLogicMsg, 0x6f>`; 261/261,
  order entries unchanged; default relink with that row measured on private reports first: 951 / 13 groups).
  Off by default: the default member set has no such name, and the default relink with the edited layout and
  relink.py is 951 / 13 / 0 flipped.
* **Result: `run_members.py OUT G.Mission_MisNet SH3_FULL_HOME_ALIASES=1` links (0 unresolved, sh3.exe's file
  size) and differs in 1,080,466 bytes.** 35 fold groups instead of 13; the layout departs at 0x409770 already
  (+16 in the pages, the first of many survivor moves), seven of the thirteen pinned groups are reported flipped
  (OnClose, GetFont, Draw, Action, Refresh48f, ActionNL, RefreshSM) and MisNet's own template members
  (`GetType`, `GetRole`, `GetID`, `GetPhysicalDest`, `GetInterface`, `vf03`) form twelve groups whose survivors
  are not the image's. This is the fold-flip wall every single promotion since fableL12 hit; the three names were
  the smaller blocker. Not promoted, no test or default member set changed.

**3. Imports (item 3): scene done (above); the rest read, not solved.**
* Game's five names: `~CMenuRuntimeClass` is a header body no function of the object expands, so the cycle
  device does not reach it; the header inlines behind Resume (0x403de0 ..) stay a /Yu release point (fableL9).
* PageLoading: sh3.exe's `??1sCamera` is the object's first new Kernel name and the three vftables stand in front
  of Finish's literal, while `??_G` and the vftable's virtuals follow the constructor: a vftable user compiled at
  the head that did not request them. No form found (cl-emission-order.md, fableL19).
* menubase (not through menubase.h), MenuUtils (a default full member), the six msvcr71 phantoms, PageGame's two
  (fableS17's DrawPlayerName): not opened.

**4. Order (item 4) and data / aliases (item 5): not done.** MineFields, AI_SM_Actions' last two, RadioReports,
CrewAI, menucontrols (20 order entries in the link, all MATCH now), PageUboat: not opened. Of item 5 only the
gameinfo constant above. The 15 aliases stand as in the `fa_end` column (`g_CrewData` = `g_CrewRanges` first).

**5. Method notes for the next pass.**
* The end phase is one list in file order walked repeatedly, and a caller waits for every callee defined behind
  it (inline or not): read an object's deferred part as file order with wrap-arounds before assuming sweeps.
* A vftable inside a function's literals means "no constructor copy in front of this function"; the only source
  handle found for that is a call cycle with the constructor last in the file.
* A layout or report variant can be measured without touching re/progress: `SH3MATCH_PROGRESS=<private copy>`
  (the layout reads every report through it), with one report replaced.
* `fullarray_imports.py OUT --object M` and `--over` rewrite `OUT\imports.json`; keep a copy of the baseline's.
* `E:\SH3\build\fableL19\scr` (gone): `op.py` (sync / comp / ord / cmp / rd / syms on the 33-character tree
  copy), `dw.py` / `xr.py` (image dwords and references, named from the reports), `calls.py`, `uses.py`,
  `mapd.py` (two link maps, change points), `snap.py` (mtime snapshot around the final checks), `fa.sh`.

**6. Side effects to know.** Source: game/scene.cpp (lines 428-429 comments; 157 lines moved from 1088-1244 to
431-587; line 757 the CSceneNode constructor; LoadObjectLibrary's two loops, 6 lines each; line 1753; the tail:
annotation text, marker, last line a comment; 1790 lines as before, anncheck 0 mismatches), game/gameinfo.cpp
(line 18, a blank line used), Mission/MisNet.cpp (line 528; line 9 a new annotation on a comment line; anncheck's
one "mismatch" is that new address). New dropped COMDATs in the exact array: scene.obj `Sc_L2`, `Sc_L3` (was
`Sc_L1`); gameinfo.obj 4 bytes of plain `.rdata`. Link level: re/layouts/sh3exe.py (`FULL_HOME_ALIASES`, one
block in build_pieces, one line at the FullObj, the switch), re/tools/relink.py (`FullObj.aliases`). No header at
all, no build.json, no test file, no default member set change.

## Handover (2026-11-17, fableL18: the MisNet section-order device is wired (FITTED link device, the user's decision) and MisNet still cannot be a whole member (three names); import names out of order 20 -> 14 in 8 -> 6 objects (PageNetSession, MisEvTrigObj solved; PageGame, scene partly); the last name without an address is gone (unresolved 17 -> 16); gameinfo's thunks read as a /Yu object (not applied); order of MineFields / AI_SM_Actions / RadioReports / CrewAI / menucontrols / PageUboat, `.rdata`, the 15 aliases not done; no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects after the last edit, and
test_relink_sh3exe): **951 bytes**, 13 fold groups original, 0 flipped, 37 full members (no promotion). From source
**1,024,337 / 1,163,146 `.text` bytes = 88.07%** (1,021,543 spliced, 98,066 in full members; the +916 are
fableS16's `MenuCheckBox::Draw`; test bound 1008000 kept). progress.py 3940/3969, 1,023,829 bytes, 0 CONFLICTs,
98 ALIAS, 10 pinned (fableS16's numbers; this pass changed no annotated function's bytes). fullcheck **130 OK**;
failing on emission order only, all MATCH: RadioReports, MisNet (fullcheck reads the compiled object, not the
linked copy), MineFields, AI_SM_Actions, gameinfo. test_relink_sh3exe + test_fullarray + test_section_order +
test_partition: 32 passed, 1 xfailed. Full private recheck over all 169 TU files after the last source edit: 0 LOST
/ FAIL / MISBIND / REBIND (source mtimes unchanged from its start to the last test).

The exact-array link (`fullarray.py`, private `BUILDTUS_OUT` built from scratch): `fa0` at the start (before
fableS16's menucontrols edit landed), `fa_end` after this pass's last edit. Section rows are the report's own
column (fableL17: `.text` -4 and `.rdata` +20 there are 0 and +24 against the true groups).

| | start (`fa0`) | end (`fa_end`) |
|---|---|---|
| unresolved names of the link (aliases / undefined at a known address / without an address) | 17 (15 / 1 / 1) | **16 (15 / 1 / 0)** (`g_crewSkillsLoaded` gone) |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 |
| `.text` (report) | -4 (`size_diff` +3) | +12 (`size_diff` +14: fableS16's `MenuCheckBox::Draw` was 11 bytes short and is exact now, menucontrols `.text` -22 -> -6; nothing of this pass is live code) |
| `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` / `.data` / `.bss` (report) | -6 / -6 / 0 / -12 / -4 / 0 | same |
| `.rdata` (report) | +20 | **+28** (scene's range: its vftables stand in another order after the constructor moves and the padding between them is 8 bytes more; scene's own row -12 -> -4. Not resolved: the object's range still starts with the menucontrols.h path literal the image has elsewhere, fableL17) |
| IAT slots that differ | 259 | 259 |
| load sequence: elements (sh3.exe 730) / in common order (`fullarray_iat.py`) | 729 / 702 | 729 / **708** |
| names out of the original load order / objects (`fullarray_imports.py`) | 20 / 8 | **14 / 6** (Game 5, scene 4, PageGame 2, PageLoading 1, menubase 1, MenuUtils 1) |
| order breaks in the link (`fullarray_report.py`): MisNet / PageGame / PageNetSession | 10 / 2 / 1 | **3** (the device; what is left are 0x6f members and fold survivors, fableL16) / **1** / **0** |

**1. MisNet: the section-order device is wired (the user's decision, relayed during the pass). FITTED link device.**
* *What it is.* `layouts/sh3exe.py`: `FULL_SECTION_ORDER = {'G.Mission_MisNet': [the fourteen
  `??_E?$TMisNetMsg<N>` adjustor thunks in sh3.exe's address order 0x4c55b0 .. 0x4c5680]}` and
  `section_ordered(member, obj)`: a link that takes the object **whole** gets a copy below `RELINK_BUILD\secorder`
  in which the 40-byte headers of the listed sections are permuted among their own slots (`tools/permsec.py`).
  The compiled object in `BUILDTUS_OUT` is never touched; the hybrid splice (functions placed by address) never
  sees the copy. Called from the layout's full-member loop and from `tools/fullarray.py`. `SH3_SECTION_ORDER=0`
  turns it off. Reason for the device: cl's order of that batch is a hash of c1xx heap addresses (fableL16's
  stopping record), and link follows the section table (fableL17).
* *What guards it.* `permsec.check(compiled, copy, names)`, run by `section_ordered` at every build (it raises)
  and by `tests/test_section_order.py` (4 tests; one compile of MisNet.cpp, no link): same file length and symbol
  table; the multiset of sections (COMDAT symbol, header fields, bytes, relocation offsets / types / target names)
  is the compiled object's; every listed name is an adjustor thunk (`sub ecx, n / jmp`); no slot outside the listed
  ones changes; the listed order; the list is the object's own batch without 0x6f's thunk, in the match report's
  address order; MisNet is the only member listed.
* *Measured.* Default relink with the device in the layout: 951 bytes, 13 groups, 0 flipped (MisNet is not a
  default full member, so the device is inert there). Exact-array link: MisNet's order entries 10 -> 3.
* **MisNet as a whole member of the real build (`run_members.py OUT G.Mission_MisNet`): does not link, 3 unresolved
  names** (LNK1120). (i) `?SetSecondsUntilReport@CUnitGroupRT@@QAEXN@Z` (MisNet.obj itself and
  CampaignRadioMessages: the blob's name for SimData's import thunk; the object needs SimData.h's client view,
  fableL17). (ii) `?OnClose@MenuGroup@@UAEXXZ` (four page members) and (iii) `??1SSaveDate@@QAE@XZ` (about twenty
  members): fold survivors whose original copy lies in MisNet's range (0x4c4d80 and the OnClose group); as a blob
  MisNet defines those names for everybody, as an object it defines the bodies under its own names only. They
  need the layout's first-definer carves for a member that is itself the survivor's home, or the alias names
  resolved in source (`??1SSaveDate` is one of the 15). After that the fold flips of every single promotion since
  fableL12 are still to be expected. Not promoted; nothing of the default member set changed.
* fullcheck's MisNet row still reads the compiled object's order (the script is outside re/, not edited); the
  exact-array report reads the linked copy.

**2. Imports (item 1 of the brief): 20 -> 14 names, 8 -> 6 objects.** Rules and probes: cl-emission-order.md,
fableL18.
* **PageNetSession 3 -> 0 (FITTED).** The creator's constructor / destructor as explicit specialisations with the
  TU's late call, defined behind the message classes' members (lines 225 / 321). 61/61, 0 order entries.
* **MisEvTrigObj 1 -> 0.** `inline CObjective* FindObjective(CMission*, const char*)` at the head (line 7; name
  FITTED), used by DoObjectiveEvent and UpdateTriggers: both byte-identical. 19/19.
* **PageGame 3 -> 2 (FITTED).** A never-called inline that requests the three overlays' deleting destructors in
  front of Refresh (line 98): Refresh 0x44c1e0 is compiled in place. 17/18 as before, order entries 2 -> 1. Left:
  `ProjectToViewport` / `VectorInverseTransform` at the head of the object: an inline helper `DrawPlayerName`
  expands (that function is the object's DIFF row; a lead for the structural pass, not edited here).
* **scene 5 -> 4.** CSiblingSwitch's constructor in front of its `Action` (natural; the image's `.rdata` and the
  import order agree), CSceneNode's in front of LoadScene with a late call (`Sc_L1`, FITTED), 0x4d7fc0 bound to
  `??_GCSceneNode` (slot 0 of its vftable 0x52d988; binder marker). 47/47, 0 order entries, fullcheck OK. Left:
  CSceneSector's four names (no standalone copy of the constructor may be compiled in front of `Answer`; every
  form compiles one).
* **PageLoading (1), Game (5), the six msvcr71 phantoms: not solved.** PageLoading: three more forms measured
  (cl-emission-order.md). Game: `~CMenuRuntimeClass`'s five names belong behind CreateCameraManager, where sh3.exe
  also has the object's header inlines (0x403de0 ..): a /Yu release point; not searched. The phantoms: sh3.exe
  loads six msvcr71 names nothing imports in one run behind MapGrid's `_itoa`; ours are PageComMain's three and
  PageNetSession_pch's three, nine names early. Read: the carrier stood behind MapGrid in the link order, i.e. in
  the Menu library (its project has the ATL include path); a PCH-creating object of that project is the
  candidate. Not built, not measured.
* menubase (1) and MenuUtils (1) are fableL16's records (a shared header; a default full member).

**3. Order (item 2): gameinfo read, the others not opened.** gameinfo.obj as a /Yu user of gameinfo.h has
`??_ECGameInfoMsg`'s thunk behind `~CGameInfoMsg` as in sh3.exe (an adjustor thunk follows a destructor that is a
PCH inline); the three CGameInfo thunks need `~CGameInfo` as a PCH body that is compiled between RegisterIDs and
Insert, which no form gives (cl-emission-order.md, fableL18, with the costs). Not applied. MineFields,
AI_SM_Actions' last two, RadioReports, CrewAI, menucontrols, PageUboat: not opened.

**4. Data and names (item 3).** `g_crewSkillsLoaded` is PageBarracks.cpp's own `g_547084` (alias-decisions.md):
the link's one name without an address is gone. `.rdata`: not worked on (and +8 in the report's column, see the
table). The 15 aliases (`g_CrewData` = `g_CrewRanges` first) and `SetSecondsUntilReport`: not started.

**5. Method notes for the next pass.**
* `fullarray_imports.py OUT --over member=obj` rewrites `OUT\imports.json`; keep the baseline's text output.
* A report in re/progress must be refreshed (plain `sh3match.py TU`) right after a real edit that moves a
  binding: this pass's scene edit showed up as a REBIND and a fullcheck failure in fableS16's checks until then.
* `E:\SH3\build\fableL18\scr` (gone) had `op.py` (sync / comp / ord / cmp / imp on the 33-character tree copy),
  `pm.py` (sh3match into a private report directory, compared with re/progress) and `chk.py` (real file against
  its backup and against the measured copy, byte for byte): about 250 lines together.

**6. Side effects to know.** Source files touched (line counts kept except scene.cpp, +4 appended lines: the
binder marker and the late inline): SH3/Pages/PageGame.cpp (line 98), Mission/MisEvTrigObj.cpp (lines 7, 205,
291), SH3/Pages/PageNetSession.cpp (lines 225, 321), game/scene.cpp (line 3; the CSiblingSwitch constructor block
moved from 428 to 1214; the CSceneNode constructor from 1444 to 428; the tail), SH3/Pages/PageBarracks.cpp (line
10467, a declaration). anncheck: 0 mismatches in four; scene.cpp's 16 are the tail annotations, whose "next code
line" was the end of the file and is the marker now (bindings unchanged but the intended one). New dropped
COMDATs in the exact array: MisEvTrigObj.obj 1 (`FindObjective`), scene.obj 1 (`Sc_L1`). Link level:
re/layouts/sh3exe.py (`FULL_SECTION_ORDER`, `section_ordered`, one line in the full-member loop),
re/tools/permsec.py (`check`, docstring), re/tools/fullarray.py (one call), re/tests/test_section_order.py (new).
No header of lib/include, no Kernel.h, NetStream.h, menubase.h, SimData.h; no build.json; no default member set
change.

## Handover (2026-11-17, fableL17: the section groups read against the true image (only `.rdata` and `.bss` differed; `.bss` now has sh3.exe's start and length, the invented `g_LoadTime` is gone); `g_CrewQuota` is gameinfo's `g_crewSlotPos` (unresolved 18 -> 17); gameinfo's 0x4e1a10 binds by a documented tie-break; gameinfo's span; the MisNet layout device designed and measured (not wired); items 3 / 4 of the brief not done; no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects after the last edit, and
test_relink_sh3exe): **951 bytes**, 13 fold groups original, 0 flipped, 37 full members (no promotion). From source
**1,023,421 / 1,163,146 `.text` bytes = 87.99%** (1,020,627 spliced, 98,066 in full members; test_relink_sh3exe +
test_fullarray: 23 passed, 1 xfailed; the +10,592 are fableS15's Serialize rows; test bound 1002000 -> **1008000**, set at 1,012,829). progress.py
3939/3969, 1,022,913 bytes, 0 CONFLICTs, 98 ALIAS, 10 pinned (fableS15's numbers; this pass changed no annotated
function's bytes). fullcheck **130 OK**; failing on emission order only, all MATCH: RadioReports, MisNet,
MineFields, AI_SM_Actions and gameinfo (new on the list: all MATCH since fableS15; its span is exact, see 3.).
Full private recheck over all 169 TU files after the last source edit: 0 LOST / FAIL / MISBIND / REBIND (source
mtimes unchanged between its start and the tests).

The exact-array link (`fullarray.py`, private `BUILDTUS_OUT` built from scratch): `fa0` at the start, `fa1` after
fableS15's gameinfo.h / gameinfo.cpp change (the new baseline the coordinator asked for), `fa_end` after this
pass's last edit. **The group rows are read against the map of the default relink (which reproduces the image)
from this pass on; the report's own "original" column contains alignment on five rows (see 1.).**

| | start (`fa0`) | `fa1` | end (`fa_end`) |
|---|---|---|---|
| unresolved names of the link (aliases / undefined at a known address / without an address) | 18 (13 / 2 / 3) | 18 (15 / 2 / 1: fableS15 bound `CGameInfoStream::ReadBytes` / `WriteString`) | **17 (15 / 1 / 1)** (`g_CrewQuota` gone) |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 | 1,331,200 |
| `.text` / `.text$yc` / `.text$yd` / `.CRT$XCU` / `.data` against the true groups | 0 / 0 / 0 / 0 / 0 (the report prints -4 / -6 / 0 / -12 / -4: alignment and atls.lib's `.CRT$XCL`) | same | same |
| `.text$x` | -6 (the report's row; the group's last six bytes, in front of `.text$yc`'s 16-byte boundary) | same | same |
| `.rdata` against the true group (0x15628 bytes) | +24 (the report: +20) | +24 | +24 |
| `.bss`: start / length (sh3.exe 0x543b10 / 0xed618) | 0x543b10 / 0xed5e8 (-48; the report: -56) | same | **0x543b10 / 0xed618** (`g_StartDir` at 0x543b10 as in the image; it was at 0x543b18) |
| IAT slots that differ | 259 | 259 | 259 |
| load sequence: elements (sh3.exe 730) / in common order (`fullarray_iat.py`) | 729 / 702 | 729 / 702 | 729 / 702 |
| names out of the original load order / objects (`fullarray_imports.py`) | 20 / 8 | 20 / 8 | 20 / 8 (not worked on) |
| order breaks in the link (`fullarray_report.py`): gameinfo | 2 | 2 | 2 (the report's own entries 3 -> 2: the 0x4e1a10 binding) |

**1. The remaining section differences, attributed (item 2 of the brief).**
* *Method.* The default relink reproduces the image's layout, so its map's group table is sh3.exe's:
  compared line by line with the exact-array link's, only three groups differed at the start: `.text$x` (0x190
  against 0x18a: the group's tail in front of the next 16-byte boundary), `.rdata` (0x15628 against 0x15640)
  and `.bss` (0x8b08 / 0xed620 against 0x8b10 / 0xed5e8). `.text`, `.text$yc`, `.text$yd`, `.CRT$XCU` and `.data`
  had the image's length to the byte: the report's -4 / -6 / -12 / -4 are `sh3exe_partition.SECTIONS`' padded
  ranges (and atls.lib's 12 bytes of `.CRT$XCL`, fableL4). Per object: `tools`-less scratch scripts (object
  section sizes against the partition ranges; the image's dwords and rel32 that name an address).
* **link starts a section group at the strictest alignment of its contributions** (measured on two small
  objects; cl-data-order.md, new section). So sh3.exe's `.bss` does not start at 0x543b08 with an unreferenced
  8-byte variable of input.obj: `.data` ends at 0x543b04, SeaFFT.obj's `.bss` is 16-aligned (`movaps` buffers:
  without `__declspec(align(16))` `SeaFFT2D_SSE` is 221 bytes instead of 232), and the group starts at 0x543b10
  with `g_StartDir`. **Applied:** SH3/input.cpp line 8 without the invented `double g_LoadTime`;
  `layouts/sh3exe.py` `ALIGN_CAP` without the `.bss` cap of 8 (the blobs may be 16-aligned, the group then starts
  where the image's does); `sh3exe_partition.py` / `.json`: `.bss` (the group and piece E) from 0x543b10. Measured
  before applying with a private layout copy and input.cpp of a tree copy through the real default relink: 951
  bytes, 13 groups, `.bss` 0x8b10 / 0xed618; after applying: the same.
* **`.bss` -48 = three FITTED stand-ins, names and types unknown, nothing references them:**
  two 8-byte objects 0x564c80 / 0x564c88 behind CampaignRadioMessages' line buffer, with two `.data` pointers to
  them 0x53d130 -> 0x564c88, 0x53d134 -> 0x564c80 (16 bytes of `.bss`, 8 of `.data` that the 16-byte alignment in
  front of SeaFFT.obj's `.data` had swallowed; Mission/CampaignRadioMessages.cpp line 7; they may be the head of
  SM_Mission.obj's data instead) and 32 bytes 0x62fc98 - 0x62fcb8 behind TerrainMaps' `s_pTiles`
  (game/TerrainMaps.cpp line 12; or TerUtils.obj's head). With them `.bss` is the image's.
* **`.rdata` +24: not fixed, attributed per object** (`fullarray_rdata.py --events` on `fa0`, net bytes; pairs
  that only move a boundary are joined): PageBackground +8 (the 3.0f literal first named there, the image has it
  at 0x520640 in front of PageMessage's vftable: an earlier object's dead or DIFF code names it first),
  PageUboat / PagePatrolHist -8, PageTransfer +8, PageLoadCareer -8, PageComMain -16 (its literal order),
  RadioReports +4 (four floats 0x526510 only the image has, the TVector.h path literal earlier in ours),
  PageLoading +60 and scene +64 against menucontrols -72 (the `__FILE__` literal of menucontrols.h is the image's
  in menucontrols' range and ours in front of scene: first definer), MapGrid +8, MapTools -8, MisUnitsConfig -8
  (MisUnits' ".trace", fableL7), MisConsole -4, menumanagers +4, Terrain -8, Env +4, MineFields -4. All of them
  are literal order (which function, live or dropped, names a literal first) in objects with DIFF functions or an
  open emission order; none is a missing constant this pass could name.
* **The 2 names at a known address: `g_CrewQuota` solved** (alias-decisions.md, fableL17): a view of gameinfo's
  `g_crewSlotPos` from its first `.y` on (FITTED; CareerUtils.cpp / CampaignUtils.cpp lines 18-19,
  PageBarracks_ext.h lines 61 / 199, where `g_crewSlotPos` is gameinfo's object now instead of a view into
  `g_CrewData`). Every MATCH function of the three objects is byte-identical; the DIFF `CPageBarracks::Message`
  changes one byte (18237 differing bytes before and after). **`SetSecondsUntilReport` stays**: the original TU
  saw that one member of `CUnitGroup` without `dllimport`; inside MisNet.cpp that is not expressible (the class
  is complete and `SIMDATA_API` there). The 13 (now 15) aliases: not worked on.

**2. Housekeeping (item 1).** test_hybrid_build's bound is 1008000. **sh3match has a last tie-break**
(`resolve_ties`' `defined_here`: among exact candidates equal in every earlier key, the one whose
`Class::member(` definition stands 1 - 3 lines below the annotation wins): gameinfo's 0x4e1a10 binds
`?OnEvent2@CGameInfo` instead of `?OnEvent2@CGameEventListener`, the report's order entry 0x4db680 is gone. Full
recheck before and after (all 169 TUs, private report directories, compared address by address): that binding
and that order entry are the only differences.

**3. gameinfo.obj (all MATCH since fableS15; handed over during the pass).** fullcheck's span 0x5008d2 against
0x5003a0 was twelve local helper COMDATs (`static inline` / `static __forceinline`, expanded everywhere, dead at
link): without `static` (13 lines of gameinfo.cpp, every other COMDAT byte-identical and in the same order,
156/156) the object's walk ends where the member does. The row fails on order only: the four `??_E` adjustor
thunks (cl-emission-order.md, fableL17). Not solved.

**4. Imports and order (items 3 / 4): not done.** Nothing of PageGame, PageLoading, MisEvTrigObj, scene,
PageNetSession, Game's five names, the six msvcr71 phantoms, MineFields, AI_SM_Actions, CrewAI, menucontrols,
PageUboat was opened beyond reading fableL16's lines; the pass went into the data, the layout and the two
handed-over gameinfo items.

**5. MisNet: the layout device, designed and measured, NOT applied (item 5).**
* *What link needs.* link lays an object's COMDAT contributions out in **section-table order** (measured: see
  below), and cl writes MisNet.obj's fourteen `??_E?$TMisNetMsg<N>` adjustor thunks into consecutive section
  slots in an order that is a hash of heap addresses (fableL16).
* *The device (`tools/permsec.py`, a prototype kept in the tree, wired into nothing).* A rewrite of the compiled
  object that permutes the 40-byte section headers of a named list of COMDAT sections among their own slots and
  renumbers the symbol records and the associative aux records that name those slots. Each section keeps its
  bytes and relocations (they hang on the header); the symbol table keeps its order (so the import load order
  is untouched); the string table, the raw data and the file length do not change.
* *Measured.* Exact-array link with MisNet.obj rewritten for the order `77 71 70 7c 72 7b 78 7d 76 79 75 74 7a
  73` (class ids; 0x6f's thunk, which MisUnits.obj defines first, keeps its slot): the fourteen thunks stand at
  consecutive 16-byte steps in exactly that order, the object compared with the compiled one section by section
  is equal but for the order, 0 unresolved / LNK2005 changes. (Two wider variants, with the symbol records and
  the raw data moved as well, were built and are not needed.)
* *How it would be wired (proposal).* `layouts/sh3exe.py`: `FULL_SECTION_ORDER = {'G.Mission_MisNet': [the
  fourteen decorated names in sh3.exe's address order]}`, applied by the full-member builder to the object copy it
  links (never to `BUILDTUS_OUT`), marked FITTED with the stopping record as its reason; a test that (a) the
  rewritten object's multiset of (COMDAT symbol, bytes, relocation targets) is the compiled object's, (b) every
  listed name is an adjustor thunk (`sub ecx, n / jmp`: `permsec.thunks`), (c) the list is a permutation of the
  object's own batch. fullcheck would have to read the order from the rewritten object. MisNet.cpp's annotation
  lines 126-140 stay as they are (they bind by the compile's order).
* *What a whole-member promotion of MisNet then still needs.* (i) The device above. (ii) The object's other
  report entries are not breaks (0x6f members first defined by MisUnits.obj; three fold survivors bound under
  0x6f names): fullcheck must not count them, i.e. the row needs the exact-array report's view, not the
  emission-order list. (iii) `SetSecondsUntilReport@CUnitGroupRT` resolved (today a blob's name defines it; as a
  full member the object needs the real import name: SimData.h's client view). (iv) The default build must keep
  951 bytes / 13 groups with the member added: every single promotion tried since fableL12 flips fold groups
  (Sensors 8, CampaignRadioMessages 5, PageEffects 9 + 2, WaterObject 9), because the default build's survivors
  and import order are fitted to the present set of blobs.
* *Whole-member promotion of the now-exact objects in general.* 130 objects pass fullcheck and 37 are members;
  the other 93 are not blocked by their own code. What blocks them is the default build's model: (a) the fold
  survivors are a checksum of the whole node array (fableL1 / fableL15: 67 of 145 groups moved their survivor
  when three dead COMDATs changed), so a promotion that adds an object's dead and folded COMDATs to the array
  moves groups the fitted layout pins; (b) the IAT is reproduced by fitted phantoms whose positions assume the
  blobs. Promoting in bulk therefore means replacing the fit by the exact array, and that needs, from the
  `fa_end` column above: the 17 names (15 aliases are renames or one-class unifications across page objects, 1
  SimData view, `g_crewSkillsLoaded`), the import order (20 names in 8 objects, the six msvcr71 phantoms nine
  names early, 259 slots), `.rdata` (+24, literal order), the emission order of the objects that still fail
  (RadioReports, MisNet with the device, MineFields, AI_SM_Actions, gameinfo's thunks, CrewAI, menucontrols,
  PageUboat) and the 31 DIFF functions (their sizes are in `.text` already: 0 against the true group). None of
  it is a layout change; the set search of earlier passes (128,000 sets, fableC3) has nothing left to find on
  the fitted base.

**6. Method notes for the next pass.**
* Read section groups against the default relink's map, not against the report's "original" column.
* `E:\SH3\build\<name>\treeV_33chr` is not the real tree for gameinfo.obj's four thunks (cl-emission-order.md,
  fableL17): baseline and variant from the same copy, and the thunk order checked on the real tree after the edit.
* The layout module compiles every TU into `BUILDTUS_OUT` when it is loaded, so a probe object put there by hand
  is overwritten before the link. A probe link needs `buildtus.compile_one` replaced for the chosen TUs (this
  pass's `probehook.py`: twenty lines; the real `run_members.py` / `fullarray.py` imported behind it).
* fullcheck.py loads the layout with the default `RELINK_BUILD`; set a private one in the environment.

**7. Side effects to know.** Files touched: SH3/input.cpp (line 8), Mission/CampaignRadioMessages.cpp (lines 6-8:
one data line on a blank line), game/TerrainMaps.cpp (line 12), SH3/Pages/CareerUtils.cpp and CampaignUtils.cpp
(lines 18-19), SH3/Pages/PageBarracks_ext.h (lines 61, 199), game/gameinfo.cpp (13 lines lose `static`); line
counts kept in all. re/layouts/sh3exe.py (`ALIGN_CAP`, +3 comment lines), sh3exe_partition.py / .json (`.bss`
start). re/tools/sh3match.py (the tie-break), re/tools/permsec.py (new, unused by any layout).
re/tests/test_relink_sh3exe.py (bound). No header of lib/include, no Kernel.h, NetStream.h, menubase.h, SimData.h.
input.obj (a default full object) has 8 bytes of `.bss` less; CampaignRadioMessages.obj 16 of `.bss` and 8 of
`.data` more; TerrainMaps.obj 32 of `.bss` more; gameinfo.obj twelve external dead COMDATs instead of local ones.

## Handover (2026-11-17, fableL16: the exact-array link has sh3.exe's file size (1,331,200, with fableS14's two Serialize rows); unresolved names 23 -> 18; two fold groups get their owner from an out-of-line body; Game 7 -> 5 import names; MisNet's thunk batch is a heap hash (stopping record); MenuUtils / menubase measured and not applied; no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects after the last edit, and test_relink_sh3exe):
**951 bytes**, 13 fold groups original, 0 flipped, 37 full members (no promotion, no layout or test file changed).
From source **1,012,829 / 1,163,146 `.text` bytes = 87.08%** (1,010,035 spliced, 98,066 in full members; the +5,895
are fableS14's `CPageNetObject::Serialize`; **the test bound 1002000 was not raised by this pass**: 1,004,000 would
keep the usual 8 KB of room). progress.py 3938/3969, 1,012,321 bytes, 0 CONFLICTs, 96 ALIAS, 9 pinned (fableS14's
numbers; this pass changed no annotated function's bytes). test_relink_sh3exe + test_fullarray: 23 passed, 1 xfailed.
fullcheck **130 OK** as before; failing on emission order only, all MATCH: RadioReports, MisNet, MineFields,
AI_SM_Actions. Full private recheck over all 169 TU files after the last source edit: 0 LOST / FAIL / MISBIND /
REBIND.

The exact-array link (`fullarray.py`, private `BUILDTUS_OUT` built from scratch). `fa0` was taken after fableS14's
NetStream.h / PageBarracks change had landed (20:16), `fa_end` after this pass's last edit, with fableS14's later
gameinfo Serialize (3 bytes left) and MisNet NetSwap64 edits in the tree:

| | start (`fa0`) | end (`fa_end`) |
|---|---|---|
| unresolved names of the link (aliases / undefined at a known address / without an address) | 23 (13 / 2 / 8) | **18 (13 / 2 / 3)** |
| linked file size (sh3.exe 1,331,200) | 1,335,296 | **1,331,200** (`.text` ends at 0x11bf8a in both images) |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +156 / -6 / -6 / 0 / -12 | **-4** / -6 / -6 / 0 / -12 (fableS14's gameinfo Serialize: `size_diff` +162 -> +3) |
| `.rdata` / `.data` / `.bss` against sh3.exe | +20 / -4 / -56 | +20 / -4 / -56 |
| IAT slots that differ | 260 | **259** |
| load sequence: elements (sh3.exe 730) / in common order (`fullarray_iat.py`) | 729 / 700 | 729 / **702** |
| names out of the original load order / objects (`fullarray_imports.py`) | 22 / 8 | **20** / 8 (Game 7 -> 5) |
| order breaks in the link (`fullarray_report.py`): Game / AI_SM_Actions / gameinfo | 5 / 2 / 2 | **3** / 2 / 2 |
| fold groups of the link, `ok` / `race` / `twin` / `unknown` | 44 / 48 / 40 / 12 | 54 / 60 / 19 / 12 (noise of the node array, fableL15; what moved by source is in 2.) |

**1. The names without an address: 8 -> 3 (item 1).** `CMapTool::IsBusy { return false; }`, `Cancel {}`
(Menu/MapTools.h) and `CMapView::Draw(void *) {}`, `Release {}`, `GetRange { return 1; }` (NavMap.cpp's class) are
in-class bodies, as the image's base vftables 0x529488 / 0x529198 say (fableL15's lead). MapTools.obj has two
COMDATs more, NavMap.obj three; every other COMDAT of both objects is byte-identical and in the same order; the five
fold into the survivors sh3.exe's slots name (`IsBusy` -> 0x4c9a40 `ok`, `GetRange` -> 0x482d60 `ok`, `Draw` joins
the `ret 4` group). Left: `CGameInfoStream::ReadBytes` / `WriteString` (gameinfo's Serialize, fableS14's row) and
`g_crewSkillsLoaded` (PageBarracks data): both in files this pass was told not to edit.

**2. The three fold groups whose owner had no node (item 2): two solved by an out-of-line body, one read.**
A survivor that lies between two functions of an object's own text is a function defined there under a name no
earlier object defines (cl-emission-order.md, fableL16).
* **AI_SM_Actions 0x516bd0 (`ret 4`): `OrdersQueue::OnContextChanged` out of line behind Report** (natural;
  AI_SM_Actions.h one declaration on an existing line, .cpp one line + the annotation's comment). 29/29, order
  entries 2 as before; the group's verdict `unknown` -> `race` with `orig_keeps 0x516bd0 AI_SM_Actions` (the link
  keeps NavMap's new `Draw`: array-level).
* **gameinfo 0x4e1a10 (`xor al, al / ret 4`): `CGameInfo::OnEvent2` / `OnEvent3` out of line behind
  `GetValue1feaa0`** (natural; gameinfo.h one line, gameinfo.cpp: the closing brace of `GetValue1feaa0` joined to
  its statement to make room for the annotation, one definition line, the old comment annotation at the end of
  the file is a plain comment now; line count kept). No other dword or call of the image names 0x4e1a10 than the
  listener slots. The survivor is gameinfo.obj's in the link, as in sh3.exe. **The verdict stays `unknown` and
  the report's order entry 0x4db680 stays**, because sh3match binds the address to the byte-identical
  `?OnEvent2@CGameEventListener` (same first source line by its pattern, lower COMDAT index; no marker can
  separate the two): a report gap. gameinfo.obj's thunk order is unchanged in the real tree.
* **PageReplay 0x4708c0 (`~CReplayList`): read, not changed.** PageSingleMission (0x4547cd), PageLoadCareer
  (0x468c1d), PageReplay (0x470abd) and PageSaveInGame / PageLoadInMission (0x4714ad) call it; the survivor is the
  third object's, so the first two define the body under other names: three template instances of a node list
  where our source has `CMissionUnitList` and one `CReplayList` shared by PageLoadCareer through PageReplay.h.
  PageLoadCareer's list as a class of its own name would give PageReplay.obj its node; that renames `Get` /
  `Remove` / `Add` / `Clear` in a TU with open STUB rows, and PageReplay is a default full member whose group
  (`MUList`) the default build already has right. Not done.
* **The three unresolved of fableL15** (`TVector<CUnit*>(long)`, MineFields' two `.text$x` funclet pairs): not
  looked at.

**3. Order (item 3).**
* **MisNet: opened, the thunk batch is not reachable (stopping record in cl-emission-order.md).** 399 neutral
  padding amounts in front of `#include "MisNet.h"` give 399 different orders of the fifteen adjustor thunks: a
  hash of heap addresses. Nothing in MisNet's source was changed by this pass (fableS14 edited NetSwap64 during
  it; annotation lines 126-140 are as they were and bind: recheck 0 MISBIND). A whole-object link of MisNet needs
  a layout device that permutes the batch's sections.
* **Game.obj: `??_H` 0x402ff0 in place, report order entries 7 -> 6, import names 7 -> 5 (FITTED).** One
  never-called inline in front of AttachToSlots requests CDummySlot's implicit members and the vector iterators
  (Game.cpp line 768, a blank line before). Left of Game: the head (0x403e50, 0x403e00, 0x402890),
  `??_GCPageIniFile`, the constructor, the first slot table's atexit thunk, and `~CMenuRuntimeClass`'s five
  imports (an in-class body of menuruntime.h).
* **MineFields, AI_SM_Actions' last two, RadioReports: not solved.** AI_SM_Actions: the inline constructor
  defined between QueueOrder and Report moves nothing. RadioReports: `AngleTo` in class needs SimData.h, and a
  shared header's opt-in block is not neutral (fableL6's Kernel.h measurement, and menubase.h below): not
  measured on the real tree. MineFields: not opened beyond reading fableL15's record.

**4. Imports (item 4): two forms measured in the exact array and not applied.**
* **MenuUtils (a default full member): `<math.h>` behind ParseIntList.** Right in the exact array (701 common,
  257 slots, one name less); **the default build is 687,345 bytes with it** (import slots move, `IsKindOf` and
  `MUList` flip): the default build's fitted import order and survivors contain MenuUtils.obj's present symbol
  order. **This pass had the form in the real file from 20:39:48 to 20:43:28** (applied after the object
  comparison and before its relink; fableS14's relink test ran in that window and failed; restored
  byte-identically, default relink 951 confirmed twice afterwards). The form waits for a default build without
  that fit.
* **menubase: `MenuTimerController`'s constructor as an inline of menubase.cpp.** One name less in the model, every
  COMDAT of menubase.obj byte-identical; menubase.h without the body changes eight page objects (heap ties, one
  function's bytes). Not applicable through the shared header.
* PageGame, PageLoading, MisEvTrigObj, scene, PageNetSession, the six msvcr71 phantoms: read (one line each in
  cl-emission-order.md), not solved. CrewAI / menucontrols / PageUboat (item 4b) and data / aliases (item 5):
  not started.

**5. Method notes for the next pass.**
* Probe trees: root path of 33 characters (`E:\SH3\build\<name>\treeV_33chr`), else pointer-tied output differs.
* A variant goes into a real file only after its every-TU object comparison on such a tree and, if any default
  full member's object differs, never without a default relink that cannot be run on a copy: such forms are
  recorded, not applied.
* `fullarray_imports.py --over member=obj` measures a probe object's import order without a link.

**6. Side effects to know.** Files touched: Menu/MapTools.h (two lines), Menu/NavMap.cpp (three lines),
sh3commands/InOutCmd/AI_SM_Actions.h (one line), AI_SM_Actions.cpp (three lines), game/gameinfo.h (two lines),
game/gameinfo.cpp (three lines at 1219-1221, three comment lines at 5948-5950), SH3/Game.cpp (one line). Line
counts kept in all. SH3/Pages/MenuUtils.cpp is byte-identical to its state before the pass. No header of
lib/include, no Kernel.h, no layout, no test, no build.json changed. New dead or folded COMDATs in the exact array:
MapTools.obj 2, NavMap.obj 3, gameinfo.obj 2, AI_SM_Actions.obj 0 (one renamed), Game.obj 0 (four moved).

## Handover (2026-11-17, fableL15: Terrain and Locations in sh3.exe's order (fullcheck 128 -> 130 OK); the end phase read as walks over one list; the fold groups without a home classified; the 6 bytes of `.text` are padding; AI_SM_Actions 3 -> 2; no promotion; items 3 - 5 of the brief not done)

**State.** Default build (`run_members.py OUT -` on fresh private objects, and test_relink_sh3exe: 20 passed, 1 xfailed):
**951 bytes**, 13 fold groups original, 0 flipped, 37 full members (no promotion, no promotion search, no
layout file changed). From source **1,006,934 / 1,163,146 `.text` bytes = 86.57%** (1,004,140 spliced, 98,066 in
full members: unchanged, test bound 1002000 kept). progress.py 3937/3969, 1,006,426 bytes, 0 CONFLICTs, 96 ALIAS,
9 pinned (no annotated function's bytes changed). fullcheck **130 OK**
(+ Terrain, Locations); failing on emission order only, all MATCH: RadioReports (2), MisNet, MineFields,
AI_SM_Actions (2, was 3). test_fullarray 3 passed. Full private recheck over all 169 TU files after the last source
edit: 0 LOST / FAIL / MISBIND / REBIND. **Everything here was measured before fableS14's NetStream.h /
PageBarracks change (announced while the final tests ran): the exact-array rows need a new baseline after it.**

The exact-array link (`fullarray.py`, private `BUILDTUS_OUT` built from scratch), start (`fa0`) against end
(`fa_end`, fresh objects after the last edit):

| | start (`fa0`) | end (`fa_end`) |
|---|---|---|
| unresolved names of the link (aliases / undefined at a known address / without an address) | 23 (13 / 2 / 8) | 23 (13 / 2 / 8) |
| linked file size (sh3.exe 1,331,200) | 1,335,296 | 1,335,296 |
| `.rdata` / `.data` / `.bss` against sh3.exe | +20 / -4 / -56 | +20 / -4 / -56 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +588 / -6 / -6 / 0 / -12 | +588 / -6 / -6 / 0 / -12 |
| `.text` account: `size_diff` / kept here, original elsewhere / kept here, unreported / original here, folded elsewhere | 582 / 126 / 3091 / -2927 | 582 / 157 / 4560 / -4459 (fold races: the two sides mirror each other) |
| IAT slots that differ | 260 | 260 |
| load sequence: elements (sh3.exe 730) / in common order (`fullarray_iat.py`) | 729 / 700 | 729 / 700 |
| names out of the original load order / objects (`fullarray_imports.py`) | 22 / 8 | 22 / 8 |
| order breaks in the link (`fullarray_report.py`): Terrain / Locations | 3 / 1 | **0 / 0** (MineFields 6 -> 5, MisNet 11 -> 10, Game 5 -> 4, PageNetSession 2 -> 1, menucontrols 20 -> 19: objects this pass did not edit, read as fold survivors that moved) |
| fold groups of the link, `ok` / `race` / `twin` / `unknown` | 37 / 52 / 41 / 14 | 34 / 56 / 42 / 12 (see 1.: 67 of the 145 groups changed their survivor) |

**1. The fold groups without an original copy (item 1): classified; one was a binding, none is a body.**
Tool of the pass (scratch, gone; the method is five lines): for every name of a group take the original address
from independent evidence (relocation targets of byte-identical functions, and the image's dword at every slot of
a vftable whose address a matched constructor names), then ask who owns that address and whether that object has
a live copy in the group.
* **`race` (52 at the start): all 50 with evidence are array-level.** In every one the object that owns the
  original's address has a live copy in the link's group; only link's sort of the node array picks another
  object's. Nothing in the source decides them; they become original when the array is exact. This pass measured
  it without meaning to: between `fa0` and `fa_end` **67 of the 145 groups changed their survivor** (10 `race` ->
  `ok`, 8 `twin` -> `ok`, 14 `ok` -> `race`, 7 `ok` -> `twin`, 21 races to another wrong object; most of them in
  page objects no edit touched), although the node array changed only by Terrain's three dead COMDATs, the COMDAT
  order of Terrain / Locations and one function of AI_SM_Actions. The `ok` count (37 -> 34) is noise. Two have no
  relocation evidence (`??_GCPageAttackPeriscope`: sh3.exe keeps the twin at 0x475850 in PageUZO's range, and
  PageUZO.obj has a live copy, so array-level too; `??_EVoiceCmdClass`: not resolved).
* **`unknown` (14 at the start):**
  * *array-level, the verdict is a report gap (6):* `vf03@TObjectCreator<..>` (the 1-byte `ret`, original 0x4c4d80 in
    MisNet), `GetRole` (0x4c5e90, MisNet), `GetType@TObjectCreator<CUpdateLogicMsg>` (0x4c4d60, MisNet),
    `GetPhysicalDest` (0x4c5d00, MisNet), `Remove@TNodeList<CUboatName>` (0x456fb0, PageUboat), the tree `_Inc`
    (0x509710, Terrain). The owner has live copies; the address is not annotated, or is bound to a name another
    object defines first (Terrain's report binds `_Inc<LocationMap>`, whose first definer is NavMap.obj; the copies
    Terrain.obj contributes are the mine / net trees').
  * *the owner has no node of its own in the group (3; source-side, not fixed):* the 3-byte `ret 4` group survives
    at 0x516bd0 in AI_SM_Actions.obj, whose only member of the group is `InOutCmd::OnContextChanged`, a name
    MenuCmd.obj defines first (candidate: an `OnContextChanged` of OrdersQueue's own; cl-emission-order.md,
    fableL15); the 5-byte `xor al, al / ret 4` listener group survives at 0x4e1a10 in gameinfo.obj, where all three
    names are PageEffects.obj's first (gameinfo.obj must define another function with that body, or PageEffects.obj
    not these); `~CMissionUnitList` / `~CReplayList` survive at 0x4708c0 in PageReplay.obj, whose `~CReplayList`
    PageLoadCareer.obj defines first. In each the original object contributed a COMDAT under a name of its own.
  * *no relocation evidence (5):* `??_GCOrderAction` (was the binding below: **fixed**), `??_ECGroupComStatus`
    (the MenuGroup `??_G` group of fableL13: the survivor lies in GroupComStatus.obj and so does the original's
    0x48d590, but the reports bind that address as `??_GMenuGroup`, a name PageMessage.obj defines first: a report
    gap, array-level), `TVector<CUnit*>(long)` (MisFight / MissionGenerator: no byte-identical function names
    it, not resolved), the two `.text$x` funclet pairs of MineFields (not looked at).
* **Fixed here:** 0x516bb0 was bound to `??_GCAction@SME`, a COMDAT compiled at the head of AI_SM_Actions.obj that
  the link drops; the lump's `??_GCOrderAction` has the same bytes. A binder name marker (MineFields.cpp's form)
  binds the address to it: one order entry less, and the group has its home (verdict `twin` in `fa_end`: the link
  keeps another of the object's copies). `unknown` 14 -> 12 is this one and PageUboat's `Remove`, whose survivor
  moved to a reported name.
* **The 6 bytes of `.text` beyond the Serialize rows are padding, not code.** The report's unpadded account sums
  to `size_diff` exactly (+582: the other seven categories cancel to 0, `kept` +3217 against `folded / selected /
  discarded / absent / uncovered` -3217), and `.text` is +588: the 20 non-MATCH functions change their own
  16-byte padding by +10 (Serialize rows -3, the other 18 +13 for +3 bytes of code) and the rest of the padding
  gives -4 (not attributed per function). With the two Serialize functions matched `.text` is +12, under the page
  (sh3.exe's `.text` ends 118 bytes below it).

**2. Order (item 2).**
* **game/Terrain.cpp + Terrain.h: 38/38, 4 -> 0 (FITTED where marked), fullcheck OK.** GetClassID / IsKindOf of
  CTerrainSector and CLocationRef out of line at their addresses (natural); CLocationRef's constructor an inline
  of Terrain.cpp behind CTerrainSector's constructor and its `__forceinline` destructor on the file's last lines
  (FITTED: `??_GCLocationRef` behind `??_GCTerrainSector`); late chains `Ter_L1` (CTerrainSector constructor) and
  `Ter_L2` (`~CTerrain`, Clear, CreateSectors). fableL13's `??_G` one-level rule was not needed: the two `??_G`
  keep the `__forceinline` form. Lines: Terrain.h 179 as before, Terrain.cpp 995 -> 996 (two existing blank
  lines used, one line appended). Env, SunHalo, scene, NavMap, GameInfoSensor: the unedited compile's COMDAT
  sequence.
* **game/Locations.cpp: 17/17, 1 real break -> 0 (FITTED), fullcheck OK.** One dead reference in Clear
  (`if (0) insert(value_type(0, 0));`): Clear waits for the tree's `insert`. The report's two remaining entries
  are `.text$x` funclets (not breaks; MineFields has two of the same kind).
* **sh3commands/InOutCmd/AI_SM_Actions.cpp + .h: 29/29, 3 -> 2.** `OrdersQueue::IsKindOf` out of line in front of
  Reset (natural), the binder marker of 1. Left: `??_GOrdersQueue` / CreateInstance in front of Report. Measured
  (cl-emission-order.md): with fableL14's chains the whole tail and the action classes' lump are sh3.exe's; the
  group in front of Report is not reached in five more forms.
* **MineFields: measured, not applied** (the tail is reachable with the dead reference and a file reorder but for
  `CMineFields::Load`; the head, `??_Gout_of_range` first and the node constructor between the two Place, is
  not). **RadioReports: read, not applied**: `AngleTo` in class needs SimData.h's client view, which the engine
  DLLs' sources include as well (MissionEngine.cpp defines its own inline `AngleTo`): outside what a recheck of
  sh3.exe's TUs can clear, so the private-tree measurement of the brief was not run. Read with the walk model its
  three vector members need every function from IsAngleOutside on one walk late (about 25 devices): that object
  is a /Yu fit, as fableL5 said. **MisNet: not opened.**

**3. Not done.** Item 3 (Game.obj: LeaveGame, NetSettings, `??_GCPageIniFile`, `??_H`; the import objects PageGame,
PageLoading, menubase, MisEvTrigObj, MenuUtils; the six msvcr71 phantoms), item 4 (CrewAI, menucontrols,
PageUboat, gameinfo), item 5 (data, aliases): not started. The two handles this pass adds for them: the walk model
(a function that must stand behind a template member waits for it: a dead reference is enough) and the request
point of `??_G` (the constructor's definition).

**A lead for item 5, read at the end and not applied (it needs a full re-run): five of the eight names without an
address are base-class virtuals that have a body in sh3.exe.** The image's slots of `??_7CMapTool` 0x529488 and
`??_7CMapView` 0x529198 (read through the vftable address the matched constructors name) hold fold survivors, not
`__purecall`: `CMapTool::IsBusy` -> 0x4c9a40 (`xor al, al / ret`: `{ return false; }`), `CMapTool::Cancel` ->
0x4c4d80 (`ret`: `{}`), `CMapView::Draw(void *)` -> 0x516bd0 (`ret 4`: `{}`), `CMapView::Release` -> 0x4c4d80
(`{}`), `CMapView::GetRange` -> 0x482d60 (`mov eax, 1 / ret`: `{ return 1; }`). Menu/MapTools.h (included by
MapTools.cpp and NavMap.cpp only) and NavMap.cpp's own CMapView declare them without a body, so the link has
five undefined names. In-class bodies would make them COMDATs of MapTools.obj / NavMap.obj that fold as in the
image (23 -> 18 unresolved names expected; not compiled, not linked). Left of the eight:
`CGameInfoStream::ReadBytes` / `WriteString` (gameinfo's Serialize row, another scope) and `g_crewSkillsLoaded`
(PageBarracks data).

**4. Side effects to know.** Files touched: game/Terrain.h, game/Terrain.cpp, game/Locations.cpp,
sh3commands/InOutCmd/AI_SM_Actions.h (one line), sh3commands/InOutCmd/AI_SM_Actions.cpp. No header of lib/include,
no Kernel.h, no layout, no test file, no build.json changed. Terrain.obj has three dead 1-byte COMDATs more
(`Ter_L1`, `Ter_L2`, `Ter_L2b`: nodes of the exact array). Probe compiles on a tree copy differ from the real
tree's in the `__FILE__` literal of a header (an absolute path): sh3match on a copy reports CreateInstance of
AI_SM_Actions DIFF by one literal, an artefact.

## Handover (2026-11-17, fableL14: PageNetSession's two records reconciled by linking the PCH-creating object (IAT 278 -> 260 slots with `GetRowText` in the import form); ListModelCtl in sh3.exe's order (2 -> 0 report order entries; fullcheck 128 as after fableS13); RadioReports 3 -> 2; no promotion; items 2 - 5 of the brief not done)

**State.** Default build (`run_members.py OUT -` on fresh private objects, and test_relink_sh3exe: 20 passed, 1 xfailed):
**951 bytes**, 13 fold groups original, 0 flipped, 37 full members (no promotion, no promotion search). From source
**1,006,934 / 1,163,146 `.text` bytes = 86.57%** (1,004,140 spliced, 98,066 in full members: unchanged, bound 1002000
kept). progress.py 3937/3969, 1,006,426 bytes, 0 CONFLICTs, 96 ALIAS, 9 pinned (no annotated function's bytes
changed). fullcheck **128 OK** (as after fableS13; no row regressed); failing on emission order only, all MATCH: RadioReports (2 breaks,
was 3), MisNet, Terrain, MineFields, Locations, AI_SM_Actions. test_fullarray 3 passed. Full private recheck over
all 169 TU files after the last source edit: 0 LOST / FAIL / MISBIND / REBIND.

The exact-array link (`fullarray.py`, private `BUILDTUS_OUT` built from scratch), start (`fa0`) against end
(`fa_end`, fresh objects after the last edit):

| | start (`fa0`) | end (`fa_end`) |
|---|---|---|
| unresolved names of the link (aliases / undefined at a known address / without an address) | 23 (13 / 2 / 8) | 23 (13 / 2 / 8) |
| linked file size (sh3.exe 1,331,200) | 1,335,296 | 1,335,296 |
| `.rdata` / `.data` / `.bss` against sh3.exe | +20 / -4 / -56 | +20 / -4 / -56 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +588 / -6 / -6 / 0 / -12 | +588 / -6 / -6 / 0 / -12 |
| `.text` account: `size_diff` / kept here, original elsewhere / kept here, unreported / original here, folded elsewhere | 582 / 151 / 2965 / -2826 | 582 / 126 / 3091 / -2927 |
| IAT slots that differ | 278 | **260** |
| load sequence: elements (sh3.exe 730) / in common order (`fullarray_iat.py`) | 739 / 700 | **729** / 700 (the ten spurious msvcp71 names of L13's form are gone) |
| order breaks in the link (`fullarray_report.py`): ListModelCtl / RadioReports / PageNetSession | 2 / 2 / 2 | **0** / 2 / 2 (PageNetSession: fold survivors, its own order is clean; its `.text` span -96 -> +288 is survivors too) |
| names out of the original load order / objects (`fullarray_imports.py`) | 22 / 8 | 22 / 8 |
| fold groups of the link, `ok` / `race` / `twin` / `unknown` | 64 / 46 / 20 / 14 | **37** / 52 / 41 / 14 (see 1.: a regression of this metric) |

**1. PageNetSession (item 1b, the user's decision relayed during the pass): the reconciling form is applied.**
* *What it is.* PageNetSession.cpp is a /Yu user of everything through PagesH_ext.h (`PageNetSession_pch.h` gained
  one include): `TListModel<CNetPlayerInfo*>::GetRowText` is the 97-byte `c_str` import form and the object has no
  dead `<string>` COMDAT. **`PageNetSession_pch.obj`, the object that creates the precompiled header (a plain compile
  of the same header: 48 code COMDATs, all discarded, 55 msvcp71 references), is a member of the link behind
  PageNetSession.obj** (`layouts/sh3exe.py` `DATA_ONLY_MEMBERS`, an entry with empty ranges). Its discarded code makes
  link load the 52 msvcp71 names sh3.exe has at the net pages' place.
* *Measured before applying* (scratch layout copy and a wrapper around `fullarray.py`): member behind
  PageNetSession: IAT 260; member in front of it: IAT 260 (same load-sequence alignment, 700 of 730); section sizes
  equal to the baseline in both. Default relink with the layout change: 951 bytes, 13 groups, 0 flipped.
* *Source side.* `CNetSessionModel::FormatRow` calls the TU's existing empty late inline `NS_L1` (FITTED): with the
  full PCH GetSourceVersion 0x485070 waits for the PCH inline `NetStateS` and FormatRow must stay behind it.
  61/61, 0 order entries, every COMDAT of the report byte-identical to L13's form.
* *Layout side.* Three edits: the `DATA_ONLY_MEMBERS` entry; `_check_data_only` returns for an entry without
  ranges (the object has code, all of it dead); `link_chain` leaves a member without any section out of the hybrid
  build's chain (nothing of it is in the image; the exact-array link chains it as every object).
* *What it does not give.* 260 is the plain compile's count, not less: the six msvcr71 phantoms are still nine
  names early, and the load sequence has 729 of 730 elements. **The fold verdicts moved 64 -> 37 `ok`** (in both
  placements of the member: 37 / 40). The survivors are a checksum of the node array (fableL1) and moved the other
  way in L13 (42 -> 64 with the 278-slot form), so this is not evidence against the form, but the next pass
  should not read the `ok` count as progress or regress without separating it. `.text` total and every section
  size are unchanged.

**2. Order (item 1).**
* **Menu/ListModelCtl.cpp: 32/32, report order entries 2 -> 0 (FITTED).** fullcheck already passed this TU after
  fableS13 (128 OK then and now: **fullcheck orders only an object's COMDAT sections**, and the Menu project has no
  /Gy, so its out-of-line functions are not looked at); the object's real emission order, which the report's
  `emission_out_of_order` and the exact-array link see, had two breaks (0x4af690, 0x4af980: the template items
  and the constructor group behind RemoveLine). sh3.exe is three end
  sweeps behind `Clear`; three late-inline chains `LM_L1` / `LM_L2` / `LM_L3` (cl-emission-order.md, fableL14).
  Lines: one declaration on a blank line, six `{` lines, one line appended.
* **Menu/RadioReports.cpp: 32/32, 3 -> 2 (natural).** SimData.h (and the declarations that need it) is included
  behind the constructor and the four angle / class helpers: CTypeID's and CEarthCoords' virtuals come out there
  as in sh3.exe. Whole-line moves (anncheck 0 mismatches; the real file is byte-identical to the scripted move).
  Left: `??_G` 0x4909f0 (needs `AngleTo` in class in SimData.h) and the three TVector members.
* **AI_SM_Actions: measured, not applied** (the tail is reachable with late inlines, `IsKindOf` with an
  out-of-line definition; `??_GOrdersQueue` / CreateInstance in front of Report and the lump of the action
  classes are not: 3 breaks in every form). **Terrain, MineFields / Locations, MisNet: not opened.**

**3. Not done.** Item 2 (the 6 bytes of `.text` beyond the Serialize rows; classifying the `unknown` / `race`
groups: the 14 `unknown` survivors of `fa_end` are `vf03@TObjectCreator<CPNSTextMessage>` (34 folded),
`OnContextChanged@InOutCmd` in MenuCmd (10), `GetRole@TSaveNetMsg<..0x1a55>` in ListModelCtl (20),
`GetPhysicalDest@TNetMessage` in MisNet (10), `??_GCOrderAction` (12), `OnEvent3@CGameEventListener`,
`GetType@TObjectCreator<CUpdateLogicMsg>`, `~CMissionUnitList`, `Remove@TNodeList<CUboatName>`, the tree `_Inc`
in Terrain, `TVector<CUnit*>(long)`, `??_ECGroupComStatus`, two `.text$x` funclets of MineFields: listed, not
classified), item 3 (Game.obj, the import objects), item 4 (CrewAI, menucontrols, PageUboat, gameinfo), item 5
(data, aliases): not started.

**4. Side effects to know.** Files touched: Menu/ListModelCtl.cpp, Menu/RadioReports.cpp,
SH3/Pages/PageNetSession.cpp (two lines), SH3/Pages/PageNetSession_pch.h (one include, comment),
SH3/build.json (the comment of one `tu_options` entry), re/layouts/sh3exe.py (three edits, above). No header of
lib/include, no Kernel.h, no test file changed. `G.SH3_Pages_PageNetSession_pch` is a new member name in
`members.json` / the link's response file; `SH3_DATA_ONLY=0` removes it together with GunSightNames.

## Handover (2026-11-17, fableL13: the link's live bodies sh3.exe lacks are gone (`.text` +908 -> +588, what is left is the non-MATCH sizes); MapGrid and font in sh3.exe's order (fullcheck 125 -> 127); a destructor compiled on its own; PageNetSession is a /Yu object; no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects, and test_relink_sh3exe: 20 passed, 1 xfailed):
**951 bytes**, 13 fold groups original, 0 flipped, 37 full members (no promotion, no layout file changed, no
promotion search). From source **1,006,934 / 1,163,146 `.text` bytes = 86.57%** (1,004,140 spliced, 98,066 in full
members; the +396 is fableS13's MATCH bytes; test bound 1002000 kept). progress.py 3937/3969, 1,006,426 bytes, 0
CONFLICTs, 96 ALIAS, 9 pinned (this pass changed no annotated function). fullcheck
**127 OK** (+ MapGrid, font); failing on emission order only, all MATCH: RadioReports, MisNet, Terrain, MineFields,
Locations, AI_SM_Actions, and ListModelCtl (new on the list: all MATCH since fableS13 during this pass, not
opened). Full private recheck over all 169 TU files after the last source edit: 0 LOST / FAIL /
MISBIND / REBIND.

The exact-array link (`fullarray.py`), baseline at the start of the pass (`fa0`) against its end (`fa4`, fresh
objects after the last edit):

| | start (`fa0`) | end (`fa4`) |
|---|---|---|
| unresolved names of the link (aliases / undefined at a known address / without an address) | 23 (13 / 2 / 8) | 23 (13 / 2 / 8) |
| linked file size (sh3.exe 1,331,200) | 1,335,296 | 1,335,296 (`.text` is 470 bytes over the page now, see 1.) |
| `.rdata` / `.data` / `.bss` against sh3.exe | +20 / -4 / -56 | +20 / -4 / -56 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +908 / -6 / -6 / 0 / -12 | **+588** / -6 / -6 / 0 / -12 |
| `.text` account: other size (`size_diff`) / kept here, unreported / kept here, original elsewhere | 582 / 4567 / 140 | 582 / 2965 / 151 (the rest are fold races, mirrored by `orig_here_folded_elsewhere` -4094 -> -2826) |
| IAT slots that differ | 260 | **278** (the ten msvcp71 names of 2.; a regression of this pass) |
| load-sequence elements in common order (of 730) (`fullarray_iat.py`) | 700 | 700 |
| names out of the original load order / objects (`fullarray_imports.py`) | 22 / 8 | 22 / 8 |
| order breaks in the link (`fullarray_report.py`): MapGrid / font / PageNetSession | 1 / 1 / 0 | **0 / 0** / 2 (fold survivors: the object's own order is clean) |
| fold groups of the link, `ok` / `race` / `twin` / `unknown` | 42 / 49 / 36 / 15 | **64** / 46 / 20 / 14 |
| objects without a finding of their own (`checklist.md`) | 92 | **96** |

**1. The live bodies sh3.exe does not have (item 1 of the brief): all three gone, and three of the fold groups
without an original copy.** `.text` +908 -> +588; the 588 is `size_diff` 582 (the two Serialize rows +579, another
scope) + 6, so **with the two Serialize functions matched the link is back under the page (1,331,200)**; nothing
else of the surplus is this link's.
* **MapTools `~CMapTool` 38 + the `??_GCMapRuler` group 31 (Menu/MapTools.h + .cpp).** The three vftables of the
  ruler, range and angle tools have CMapTool's `??_G` 0x4abb40 in slot 0 (59 bytes, `~CMapTool` expanded). With
  implicit destructors each `??_G` is a 31-byte `call ~CMapTool` and the destructor is a live body. Natural fix:
  the three classes have empty out-of-line destructors (as CMapMark / CMapWaypoint have out-of-line ones); at /Ob2
  c2 expands their compiled bodies, `??_G` x3 are CMapTool's code and fold into 0x4abb40, the three destructors and
  `~CMapTool` are unreferenced. Where they stand in the file is unknown (dead COMDATs).
* **MapTools `CMapRange::OnClick` 91.** The range tool's slot is the ruler's function 0x4aa800, whose source is a
  FITTED (pinned) form; the unannotated twin had the plain loop and another size. It has the ruler's body now (86
  bytes, folds). **If the ruler's function is ever rewritten, the twin must follow** (comment in the source).
* **PageNetSession `TListModel<CNetPlayerInfo*>::GetRowText` 108 (SH3/build.json, Pages/PageNetSession_pch.h /
  _pch.cpp, PageNetSession.cpp's include lines): see 2.**
* **`??_GCPageStatus` group 31 + `??_GMenuGroup` 51 kept in PageMessage (Pages/PageStatus.cpp, GroupComStatus.cpp;
  FITTED).** Both classes' vftables have MenuGroup's `??_G` code 0x48d590 in slot 0, and sh3.exe has no 31-byte
  `call ~MenuGroup` deleting destructor anywhere. c2 expands the base destructor inside an implicit destructor
  inside `??_G` only when the implicit destructor was compiled on its own first (cl-emission-order.md, fableL13);
  one dead direct reference per TU stands in for the unknown use. `??_GMenuGroup`, `??_GCPageStatus` and
  `??_GCGroupComStatus` are one fold group with an original copy again.
* **`IsAirType` 0x467320 (Mission/MisEvTrigObj.h, one line).** The header's inline twin `IsMerchantClass` left
  PageMuseum's `IsAirType` unreferenced (dropped by the link) and a live twin in RadioReports' range. MisEvTrigObj
  calls `IsAirType` by name now (UpdateTonnageObjective / UpdateTonnageTrigger byte-identical: sh3.exe calls
  0x467320 there). RadioReports keeps its twin: AddContact needs the body visible (it changes without it), so in
  the original the predicate was a header inline that PageMuseum.obj defined first; which use made PageMuseum emit
  the four predicates (no caller in its range) is open.
* **Not surplus (checked):** `??_GCOrderMngInitAction` / `??_ECIsContactTarget` (the `call [__imp_~CGraphElem]`
  group survives in SM_Mission instead of AI_SM_Actions 0x516bb0), `~CMissionUnitList` / `~CReplayList`,
  `??_GCPageAttackPeriscope` (sh3.exe keeps the twin at 0x475850), the TVector<CEarthCoords*> / <CUnitGroup*>
  pair: fold races, the same bytes on both sides.

**2. PageNetSession.obj: the two records disagree, and the form applied is the one with the code right.**
* *Code:* all five list models' vftables (0x525210, 0x525654, 0x52619c, 0x526374, 0x526480) hold `GetRowText`
  0x48c810, the 97-byte body that calls `basic_string::c_str` through the msvcp71 import. A plain compile expands
  `c_str` (108 bytes); cl emits the import form only when basic_string is a class of a precompiled header.
* *Imports:* the link from the plain object had 260 IAT slots off; with `<vector>` precompiled and `<string>` in
  the TU's text (applied: every function of the report byte-identical, GetRowText 97 bytes and folded, the dead
  `<string>` COMDATs still in the object) it has **278**: the dead `operator>>` / `getline` / `operator<<` then
  call ten more msvcp71 members through imports (`size`, `operator[]`, eight `char_traits` functions), names no
  live code uses. With everything through PagesH_ext.h precompiled (the form of the other four models' objects;
  measured: byte-identical, needs one late-chain call in FormatRow) the object has no dead `<string>` COMDAT at
  all and the link is 333 slots off: the 52 msvcp71 names only discarded code references are then loaded by no
  object.
* *Reading:* sh3.exe's link loaded those 52 names (they follow `c_str` .. `operator=(const char *)` in the load
  sequence, i.e. the net pages' place) from discarded code compiled with basic_string in the TU's text, while the
  model's GetRowText was compiled with basic_string precompiled. One object cannot be both. The candidate that
  fits both: the pages were /Yu users of one header and the **PCH-creating object** (a `StdAfx.obj` with ATL and
  `<string>`, a plain compile of the header) was linked next to them; it would also carry the six msvcr71 phantoms
  the original has in one run (#343-348 of the model, behind `_itoa`): ours has six in one run too (`bad_cast` x3
  from PageNetSession's `use_facet`, `wcslen` / `_resetstkoflw` / `wcscpy` from PageComMain) but nine names earlier.
  Not built: it needs a library member without `.text` in the layout and a header set that emits no ATL module
  initializer (fableL3). **Until then the applied form is a stand-in: 10 spurious names instead of 55 missing.**

**3. Order (item 2): MapGrid and font solved; the others read with the new handle, not solved.**
* **Menu/MapGrid.cpp: 89/89, 1 -> 0.** Constructor and destructor as out-of-class `inline` definitions in front of
  `g_MapGrid`, destructor first: the global's atexit thunk uses the destructor directly, so it is compiled there,
  `??_GCMapGrid` 0x49ca60 follows it and the constructor follows `??_G` (two unreferenced COMDATs).
* **game/font.cpp: 20/20, 1 -> 0 (FITTED).** `~CFont` compiled on its own (a dead direct reference in Reload) and
  deferred (an empty late inline `Font_L1`): `??_GCFont` 0x50de30 follows it in the end phase, in front of the
  constructor. Lines unchanged (three `__LINE__` users).
* **Terrain** (measured, cl-emission-order.md): the two `__forceinline` destructor workarounds are "compiled on its
  own" as well, and the GetClassID / IsKindOf pair behind IsFlat comes out with it, but `??_G` moves along (sh3.exe:
  both at the head of the end phase) and CLocationRef's in-class constructor keeps its pair at the head; four PCH cut
  points do not change the count. **MineFields / Locations, AI_SM_Actions, RadioReports**: read as /Yu objects
  (items released between the TU's functions), no fit tried beyond fableL5 / fableL7's. **MisNet: not opened.**

**4. Not done.** Game.obj (LeaveGame, NetSettings, `??_GCPageIniFile`, `??_H`); the import objects PageGame,
PageLoading (one lead: `??1sCamera` is the object's first import, i.e. `~CLoadingPage` compiled on its own at the
head; with the in-class body and a dead reference `??_G` has the same bytes but moves to the head too), menubase,
MisEvTrigObj, MenuUtils; CrewAI, menucontrols, PageUboat, gameinfo: not opened.

**5. Side effects to know.** Shared files touched: Menu/MapTools.h (three destructor declarations on existing
lines), Mission/MisEvTrigObj.h (one line), SH3/build.json (one `tu_options` entry), game/font.cpp (four existing
lines), Menu/MapTools.cpp, Menu/MapGrid.cpp, Pages/PageStatus.cpp, Pages/GroupComStatus.cpp,
Pages/PageNetSession.cpp (include lines; the two opt-in macros moved into the new Pages/PageNetSession_pch.h).
New files: Pages/PageNetSession_pch.h, Pages/PageNetSession_pch.cpp. Kernel.h, lib/include and the layouts
untouched; no test file changed (bound 1002000 kept).

## Handover (2026-11-17, fableL12: the `.text` +892 is the link's true surplus (the old one-object Locations hid 832 bytes of it); Sensors, WaterObject, PageEffects, CampaignRadioMessages in sh3.exe's order (fullcheck 121 -> 125); no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects, and test_relink_sh3exe: 20 passed, 1 xfailed):
**951 bytes**, 13 fold groups original, 37 full members (no promotion, no layout file changed). From source
**1,006,538 / 1,163,146 `.text` bytes = 86.54%** (1,003,744 spliced, 98,066 in full members; the gain is fableS12's /
fableX13's MATCH bytes; test bound 996000 -> 1002000). progress.py 3936/3969, 1,006,030 bytes, 0 CONFLICTs, 96 ALIAS.
fullcheck **125 OK** (+ Sensors, WaterObject, PageEffects, CampaignRadioMessages); failing on emission order only, all
MATCH: RadioReports, MapGrid (new on the list: all MATCH since fableS12; 1 break), MisNet, Terrain, MineFields,
Locations, font (1), AI_SM_Actions. Full private recheck over all 168 TU files after the last source edit: 0 LOST /
FAIL / MISBIND / REBIND.

The exact-array link (`fullarray.py`), baseline at the start of the pass (`fa0`) against its end (`fa1`):

| | start (`fa0`) | end (`fa1`) |
|---|---|---|
| unresolved names of the link (aliases / undefined at a known address / without an address) | 23 (13 / 2 / 8) | 23 (13 / 2 / 8) |
| linked file size (sh3.exe 1,331,200) | 1,335,296 | 1,335,296 (see 1.) |
| `.rdata` / `.data` / `.bss` against sh3.exe | +20 / -4 / -56 | +20 / -4 / -56 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +892 / -6 / -6 / 0 / -12 | +908 / -6 / -6 / 0 / -12 (the 16 bytes are padding behind moved fold survivors; `size_diff` 584 -> 582 is the other agents') |
| IAT slots that differ | 260 | 260 |
| load-sequence elements in common order (of 730) (`fullarray_iat.py`) | 699 | **700** |
| names out of the original load order / objects (`fullarray_imports.py`) | 23 / 9 | **22 / 8** (WaterObject 1 -> 0) |
| order breaks in the link (`fullarray_report.py`): Sensors / WaterObject / PageEffects / CampaignRadioMessages / gameinfo | 3 / 2 / 4 / 1 / 3 | **0 / 0 / 0 / 0 / 2** |

**1. The `.text` +892 is attributed; it is not a regression and this pass could not remove it.**
* *Game.obj's COMDAT order is not it* (measured: a link with Game.cpp's functions back in their old order has
  `.text` +892 and the same file size to the byte; only the fold races move, kept / folded 3994 / 3632 -> 4949 / 4473).
  The total is independent of who survives a fold.
* *It is the Locations split, and the split is right.* In the one-object Locations.obj the location tree's
  `_Buynode` x2 (164 + 145), `_Insert` (396) and `insert` (98) folded into the mine tree's copies; sh3.exe keeps both
  sets (0x50cf80, 0x50d030, 0x50d0d0, 0x50d260 in Locations' range against 0x50bb10 .. in MineFields'), because they
  were two objects (fableL1's "Locations' `std::map` members with EH tables" and its `.text$x` -38: the two
  `__ehhandler` funclets). 803 bytes + 29 of padding = **832 = 892 - 60**, and `.text$x` -38 -> -6 is the pair of
  funclets. Since fableL2 the link had sh3.exe's file size by this cancellation.
* *What the +892 is* (`fa0`; `acct3.py`-style reading of `report.json`: no fold class of the reports is split or
  merged in the link, so the surplus is sizes and unreported bodies): non-MATCH functions of another size **+584**
  (`CPageNetObject::Serialize` 0x42b060 +420 and `CGameInfo::Serialize` 0x4fb440 +159 are 579 of it; 19 others
  -55 .. +60); live bodies sh3.exe does not have **+237** (PageNetSession `TListModel<CNetPlayerInfo*>::GetRowText`
  108: the `c_str` import form needs `<string>` in a PCH and that object is a plain compile; MapTools
  `CMapRange::OnClick` 91 and `~CMapTool` 38); fold groups without an original copy about **+120**
  (`??_GCMapRuler`, `??_GCPageStatus`, `??_GCOrderMngInitAction`, `~CMissionUnitList`); the rest is first-definer
  moves and padding. sh3.exe's `.text` ends 118 bytes below the page, so **1,331,200 needs the two Serialize
  functions (another scope, both recorded LOW) and about 200 bytes more**; nothing in the link's order can give it.

**2. Order: four objects solved, one improved (cl-emission-order.md, new section fableL12).** Whole-line moves and
one-line replacements; every function byte-identical (each object's COMDATs compared with the unedited compile);
each real file byte-identical to a scripted edit of the old file; anncheck mismatches only where an annotation now
binds a definition instead of a comment (Sensors 2, PageEffects 1, WaterObject 3).
* **Sensors/Sensors.cpp + Sensors.h: 12/12, 3 -> 0.** GetClassID / BeforeRender out of line at their addresses;
  the constructor block in front of Detect; the four helper inlines at the end of the file (Detect .. Action are
  the end phase); FITTED: `SensorsArr()` (requests the vector iterators, so `~CSensorsCtl` and the constructor are
  in place) and a late class `operator delete` (`??_G` heads the end phase). SensorParams.obj (default full
  member) has the same COMDAT sequence as before.
* **game/WaterObject.cpp + WaterObject.h: 26/26, 2 -> 0, import names 1 -> 0.** `FastInvSqrt` / `FastRcp` behind
  Render; GetClassID / IsKindOf as in-class bodies; the four helpers plain `inline` instead of `static inline` (a
  local COMDAT counts in fullcheck's span, as in Sea / font). scene.obj and Terrain.obj unchanged.
* **SH3/Pages/PageEffects.cpp + PageEffects.h + SH3/build.json: 13/13, 4 -> 0.** A /Yu user of the pages' StdAfx.h;
  Refresh out of line; FITTED late inline `PE_L1` for OnClose / Action / OnEvent. Game.obj, PageBarracks.obj,
  gameinfo.obj unchanged.
* **Mission/CampaignRadioMessages.cpp + .h: 14/14, 1 -> 0.** FITTED: the message's class `operator delete` on the
  late chain. The header is included by every Mission TU: all their objects have the COMDAT sequence of the
  baseline, MisNet's thunk batch included (names and bytes in order).
* **game/gameinfo.cpp: 154/156 as before, CheckDamageReports / CheckHullReports in place** (`DatedCrewReport`
  defined in front of them). Left: CountCareerFiles behind the listener's inline `OnEvent`, the adjustor thunks.

**3. Promotion (real build, singles on the 37-member base; none keeps 951 / 13 groups).** Sensors 992,873 bytes
(8 groups flip), CampaignRadioMessages 1,034,802 (5), PageEffects 1,074,698 (9 + 2 new), WaterObject 1,099,109 (9).

**4. Not done.** Game.obj (LeaveGame, NetSettings, `??_GCPageIniFile`, `??_H`): not opened. Imports of PageGame,
PageNetSession, PageLoading, menubase, MisEvTrigObj, MenuUtils: not opened. CrewAI (16), menucontrols (20),
PageUboat (6): listed with call edges, not worked on. Read and left, each with its measurement in
cl-emission-order.md: MapGrid, font, MineFields / Locations, AI_SM_Actions, Terrain; RadioReports and MisNet not
opened. The two handles this pass adds for them: an earlier request of a generated helper puts its first requester
in place, and a late class `operator delete` moves a `??_G` into the end phase.

**5. Side effects to know.** Shared files touched: Sensors/Sensors.h, game/WaterObject.h, SH3/Pages/PageEffects.h,
Mission/CampaignRadioMessages.h (one declaration on an existing line; line counts kept in all four), SH3/build.json
(one PCH user). tests/test_relink_sh3exe.py: bound 1002000. Kernel.h and the layouts untouched.

## Handover (2026-11-17, fableL11: the tail of an object is the head of its source file; scene.obj in sh3.exe's order (3 -> 0 breaks, fullcheck OK); Game 12 -> 7 import names; font 2 -> 1; Locations.obj is two objects; 283 -> 260 IAT slots; no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects): **951 bytes**, 13 fold groups original, 37
full members (no promotion, no layout file changed, no promotion search). From source **1,000,299 / 1,163,146 `.text`
bytes = 86.00%** (997,505 spliced, 98,066 in full members: unchanged, bound 996000 kept). progress.py 3933/3969,
999,791 bytes, 0 CONFLICTs, 96 ALIAS, 9 pinned (all unchanged: this pass changed no function). fullcheck **121 OK**
(+ `A.game_scene`); failing on emission order only, all MATCH: PageEffects, RadioReports, MisNet,
CampaignRadioMessages (1), Terrain, font (1), AI_SM_Actions, and the two halves of the old Locations
(`A.game_MineFields`, `A.game_Locations`: also a span difference each, see 3.). Full private recheck over all 168 TU
files after the last source edit: 0 LOST / FAIL / MISBIND / REBIND.

The exact-array link (`fullarray.py`), baseline at the start of the pass (`fa0`) against its end (`fa1`):

| | start (`fa0`) | end (`fa1`) |
|---|---|---|
| unresolved names of the link (aliases / undefined at a known address / without an address) | 23 (13 / 2 / 8) | 23 (13 / 2 / 8) |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | **1,335,296** (one page: the `.text` row) |
| `.rdata` / `.data` / `.bss` against sh3.exe | +20 / -4 / -56 | +20 / -4 / -56 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +60 / -38 / -6 / 0 / -12 | **+892** / **-6** / -6 / 0 / -12 |
| IAT slots that differ | 283 | **260** |
| load-sequence elements in common order (of 730) (`fullarray_iat.py`) | 694 | **699** |
| names out of the original load order / objects (`fullarray_imports.py`) | 28 / 9 | **23 / 9** (Game 12 -> 7) |
| order breaks in the link (`fullarray_report.py`): Game / scene / font / Locations | 4 / 3 / 2 / (one object) | 4 / **0** / **1** / MineFields 4 + Locations 1 |
| fold groups of the link, `ok` / `race` / `twin` (a checksum) | 51 / 50 / 26 | 60 / 48 / 20 |

**The `.text` row is a regression of this link and is not attributed.** +60 -> +892 is fold survivors
(`orig_here_folded_elsewhere` -4858 -> -3804 in the report's account; the per-member deltas moved in about twenty
page objects by 32 .. 128 bytes each, MineFields / Locations only +32 / -32). Candidates, not separated: Game.obj's
new COMDAT order (its inline virtuals and the 80 `??_G` are fold masters of the pages; the survivors are a checksum
of the node array, fableL1), the Locations split, and whatever fableX12 / fableS11 changed in shared headers during
the pass. `.text$x` -38 -> -6 is the split (the `__ehhandler` pairs of two objects). The default build is not
affected (951, 13 groups). First thing for the next pass: one `fullarray.py` run with Game.cpp's old order on a
scratch tree to see which change it is.

**1. The method (cl-emission-order.md, new section fableL11).** A function is end-phase when it stands in the file
in front of a function it calls. sh3.exe's tails (scene, Game, font) are not "late causes" per function: the class's
members are the *head* of the source file, constructor first, and the helper functions they call stand at the
bottom, so the helpers are compiled in place (first in the object) and the members come out in one or two sweeps.
The constructor's place shows in `??_GX` (directly behind the constructor in sh3.exe although the destructor is
compiled long before: the constructor is the first definition and fails sweep 1). The check is mechanical: list
the TU-internal call edges of the object (relocations) and see whether every function behind the in-place range
calls one in front of it.

**2. Applied (whole-line moves; every function byte-identical; anncheck 0 mismatches; each real file byte-identical
to a scripted reorder of the old file).**
* **game/scene.cpp: 47/47, 0 order entries, fullcheck OK.** Order: head, CGameSim's constructor, PlaceEquipment,
  CreateUnitObject, `~CGameSim` .. CreateFigure, CSiblingSwitch's inline constructor, LoadScene .. Message, then the
  helpers AddLoadError .. CheckVersion, the logging inlines, Load / LoadQuiet (`inline`, FITTED: vftable-only
  virtuals), Answer, CSceneSector's constructor. One prototype line (a former `//` filler line). Import names 5 as
  before but other ones: 4 are CSceneSector's constructor (compiled behind the helpers, sh3.exe behind Message's
  imports), 1 SetDefaultMaterial's (CSiblingSwitch's constructor is compiled in front of it now). Some comment lines
  stand at their old neighbours (cosmetic).
* **SH3/Game.cpp: 342/343 as before, 7 order entries as before, import names 12 -> 7.** The file starts with the
  constructor, Idle, Activate, `~CGame`, CloneItem .. IsKindOf (`inline`, FITTED), InitMenus .. GameTimerProc; one
  forward declaration on a blank line. The tail is sh3.exe's two sweeps now. Left (5 of the 7 names are
  `~CMenuRuntimeClass`'s, the head inlines): the header inlines behind Resume, `??_H`, `??_GCPageIniFile`, the four
  small virtuals in front of MenuItem's, the NetStream inlines behind Activate.
* **game/font.cpp + font.h: 20/20, 2 -> 1.** The text functions stand in the 947 blank lines in front of LoadFont
  (LoadFont's `__LINE__` users keep their lines; the file is 1137 lines), `FtoU` and `~CGlyph` behind Prev,
  `~CFont` an inline of the .cpp (font.h declares both destructors: MenuMovie / PageNetSync / all TUs rechecked).
  Left: `??_GCFont` in front of the constructor.
* **game/MineFields.cpp (new TU, name guessed) / game/Locations.cpp: 27/27 and 17/17.** sh3.exe has the shape
  "in-place functions, the trees' template members, end phase" twice (0x50b660-0x50cd3f, 0x50cd40-0x50d7df). The
  explicit instantiations of the one-object file are gone. No layout file changed (members come from the reports).

**3. Left in the split objects.** MineFields: the node constructor 0x50b700 between the two `Place`, `??_Gout_of_range`
first, `insert` / `erase` in front of the two `Clear`, `~CMineFields` in front of `Load`; Locations: `insert` /
`erase` in front of `Clear`, `_Max` 0x50cd90 behind the first constructor. In both, sh3.exe has the range forms of
`insert` / `erase` *inside* the template block (ours: deferred behind `Clear`): the instantiation order of the tree
classes, not tried. fullcheck's span: MineFields' object ends at 0x50cdb9 for 0x50cd40, Locations' at 0x50d7d1 for
0x50d7e0 (the fold twins counted on the wrong side).

**4. Game.obj as a /Yu object: what the deferred group adds (measured, not applied).** With the group defined
behind Resume, the PCH order Kernel.h, SimData.h, menuruntime.h and about 200 inline bodies in front of the PCH, the
object has `Resume | operator new, StrDup, GetFont, FindFont | GetMenuString` and `~CGame, CloneItem ..
Get5449ac, MenuItem's four` exactly: a PCH leaf is released per TU function *definition*, and leaves released
across deferred definitions come out as one lump. Open there: LeaveGame is in place once `operator delete` is
released (with `operator delete` late, `~CGame` falls into sweep 2: both cannot hold), GetMultiplayerMaster and the
CNetSettings constructor one function behind GetMenuString need NetSettings.h / MPMaster.h close behind
menuruntime.h. The plain form applied in 2. keeps the group in front of DetachAllSlots for LeaveGame.

**5. Not done.** PageGame, PageNetSession, PageLoading, menubase, MisEvTrigObj, MenuUtils, WaterObject: not opened.
CampaignRadioMessages' last break, RadioReports, AI_SM_Actions, MisNet: not opened. PageEffects and Terrain:
checked against the new rule, it does not explain them (cl-emission-order.md). Data and aliases: not started.
Candidates for the same reading among the non-all-MATCH files (order entries): CrewAI 16, menucontrols 22,
PageUboat 6, gameinfo 3.

**6. Side effects to know.** Shared files: game/font.h (two destructors declared instead of defined in class),
game/TU_MAP.md (one row). Function order of SH3/Game.cpp, game/scene.cpp, game/font.cpp changed (no line of a
function body, except the three `inline` keywords and their FITTED comments); game/Locations.cpp lost its mine /
net half to the new game/MineFields.cpp. tests/data/sh3exe_insertion_order.json: one entry (`SetRotation@Transform3D`
is inserted by `A.game_MineFields` now, was `A.game_Locations`: the split); no other test file changed. Evidence
for the refreshed pin: the import's position in the insertion order is unchanged (the fresh default relink's
`insertion_order.json` equals the old pin in all 651 entries except this entry's member name, and `early_refs` is
equal); its only referencer in the two objects is `CNetItem::Place` 0x50b690 (relocations of the compiled
objects), which lies in the mine object's range 0x50b660-0x50cd3f, so only the name of the owning member changed, not the order (the default build
is 951 bytes with 13 groups before and after).

## Handover (2026-11-17, fableL10: four source files in address order where the compiler does not explain the break; constructors and deleters dated by the import order (41 -> 28 names, 294 -> 283 IAT slots); CampaignRadioMessages 2 -> 1; no object's order solved, no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects, and test_relink_sh3exe: 20 passed, 1 xfailed):
**951 bytes**, 13 fold groups original, 37 full members (no promotion, no layout file changed, no promotion search).
From source **1,000,299 / 1,163,146 `.text` bytes = 86.00%** (997,505 spliced, 98,066 in full members; the gain is
fableX11's MATCH bytes; test bound 992000 -> 996000). progress.py 3933/3969, 999,791 bytes, 0 CONFLICTs, 96 ALIAS.
fullcheck **120 OK**; failing on emission order only, all MATCH: PageEffects, RadioReports, MisNet, **CampaignRadioMessages
(new on the list: 14/14 since fableX11; 1 break left)**, scene, Terrain, Locations, font, AI_SM_Actions. **No object is in
sh3.exe's order that was not before; items 3 (the order-only TUs, except CampaignRadioMessages) and 4 (Terrain's
twins, `.bss`, PageLoading, data names) were not started.**

The exact-array link (`fullarray.py`). `fa0` was made at the start; during the pass fableX11 changed
lib/include/TVector.h (`resize()` returns early), which moves `.text` (template members, fold survivors) and
MisNet's thunk batch, so **the `.text` row is not this pass's**; the import rows are per object and are (the
objects named in 1. - 3. are the only ones whose import order changed):

| | start (`fa0`, before the TVector.h change) | end (`fa3`) |
|---|---|---|
| unresolved names of the link (aliases / undefined at a known address / without an address) | 23 (13 / 2 / 8) | 23 (13 / 2 / 8) |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 |
| `.rdata` / `.data` / `.bss` against sh3.exe | +20 / -4 / -56 | +20 / -4 / -56 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +124 / -38 / -6 / 0 / -12 | +60 / -38 / -6 / 0 / -12 (TVector.h; not attributed further) |
| IAT slots that differ | 294 | **283** |
| load-sequence elements in common order (of 730) (`fullarray_iat.py`) | 681 | **694** |
| names out of the original load order / objects (`fullarray_imports.py`) | 41 / 12 | **28 / 9** (scene 12 -> 5, WaterObject 4 -> 1, NavMap, MisUnits, CampaignRadioMessages 1 -> 0) |
| order breaks in the link (`fullarray_report.py`): PageUboat / CrewAI / menucontrols / MissionGenerator / CampaignRadioMessages | 12 / 21 / 28 / 4 / 2 | **7 / 17 / 20 / 2 / 1** (Game 4, scene 3, WaterObject 2 unchanged; MisNet 8 -> 10 is the TVector.h thunk batch) |
| fold groups of the link, `ok` / `race` / `twin` (a checksum) | 53 / 51 / 23 | 51 / 50 / 26 |

A warning for the next baseline: **`fullarray.py` recompiles every TU into `BUILDTUS_OUT` when it loads the layout**;
objects put there beforehand (to link an older source state) are overwritten. A "before" link needs the old source.

**1. Source files in address order (item 1; cl-emission-order.md, new section fableL10).** A file whose definitions
stand in address order compiles every function in place (in sh3.exe a callee always precedes its caller), so a sort
repairs every break that is the file's order and none that is the compiler's. Applied with two limits: only inside
the object's in-place range (not behind the first deferred `??_G`: end-phase functions stay where their class has
them), and only between `__LINE__` users (no embedded line number moves). Whole-line moves, every function
byte-identical, anncheck 0 mismatches, each real file byte-identical to a scripted reorder of the old file:

| TU | blocks moved | report order entries |
|---|---|---|
| SH3/Pages/PageUboat.cpp (71/73) | 26 (the two DIFF functions were not moved) | 12 -> 6 |
| menubase/menucontrols.cpp (184/186) | 8, inside the gaps between its 15 `__LINE__` blocks, range < 0x4d4320 | 30 -> 22 |
| Mission/CrewAI.cpp (97/98) | 33, range < 0x4c2190 (the weapon stations head the file again) | 20 -> 16 |
| Mission/MissionGenerator.cpp (19/21) | 2 | 4 -> 2 |

Of the 33 reports with order entries: five one-entry page reports (PageAwards, PageUboatAces, PagePersFiles,
PageCareerHist, PageLoadInMission) are an ICF twin kept at another object's address, not a break (fullcheck passes
them); a sort changes nothing or makes it worse in gameinfo (3 -> 6), MisNet, Locations, AI_SM_Actions, Sensors,
TerUtils; the others have no pair in source order with reversed addresses (their breaks are generated functions,
template members and end-phase functions). What is left in the four files above is of that kind too (menucontrols:
the `IsKindOf` / `??_G` / `CloneItem` placement and the constructors' end phase; CrewAI: the task classes'
virtuals and functions sh3.exe defers and ours compiles in place; PageUboat: the head's list templates and
`??_GCPageUboat`).

**2. scene (item 2; applied, 12 -> 5 names, 47/47, 3 breaks as before).** The constructors of CSiblingSwitch,
CSceneNode and CSceneSector are inlines defined inside scene.cpp (in front of `CSiblingSwitch::Action`, in front
of `CSceneLoader::LoadFile`, behind `CSceneLoader::Answer`): sh3.exe imports each class's base slots and base
constructor at those points, not in front of the object's first function. `??_GCSceneSector` then follows Answer
as in sh3.exe (an implicit-destructor `??_G` stands in the deferred list at its class's first vftable user).
**scene.h is shared: Terrain.cpp's EditLocations 0x50a1d0 has CSceneNode's constructor inlined** (the first form,
a plain declaration, cost that function 15 bytes: caught by the full recheck), so the header keeps the in-class
body for everybody but scene.cpp (`SCENE_BODY`, the form of menubase.h's `MENUBASE_BODY`; scene.cpp defines
`SCENE_CPP`; same line count). Left: the three `??_G` / DrawMuseum names are the end phase itself. Game's 12 names
and 4 breaks: not worked on (fableL9's reading stands).

**3. Deleters and tails dated by the import order (applied, each one name or three; every function byte-identical).**
* WaterObject: the tail of Render is the inline `ResetWaterShaders(CWaterObject*)` at the head of the file (4 -> 1;
  with the vertex program as its parameter Render changes). Its 2 breaks are unchanged.
* NavMap: `delete m_drawing` is CMapView's in-class `FreeDrawing()`; MisUnits: `delete m_pEngine` is a free inline
  at the head (0 breaks kept). Names FITTED.
* CampaignRadioMessages: `SetReportTimer`, a wrapper compiled in front of ReportContacts (FITTED, shape unknown);
  and **the order, 2 -> 1**: sh3.exe is two end sweeps and the five report functions belong to the second, so
  they wait for something compiled in the first: a two-level late chain `CR_L2` / `CR_L1` (FITTED, MisUnits'
  `MU_L` device) on a padding line and the last line. Left: `??_GCCampaignRadioMsg` 0x4c88d0 in front of the
  constructor (sh3.exe: second sweep); it needs the destructor out of CampaignRadioMessages.h, a header
  MisUnitsConfig.h includes (every Mission TU, MisNet's thunk batch): not tried.

**4. MisNet's thunk batch moved with TVector.h, not with this pass** (measured on a copy: the header without the
early return gives the old order). The first full recheck showed 56 contradicted bindings; lines 126-140 of
MisNet.cpp are in the new in-place emission order (read from the object's symbols), 260/260, bindcheck clean, order
list 15 -> 17. Any further change of TVector.h (or of another header MisNet includes) needs that step again.

**5. Leads.**
* PageGame (another scope's DIFF function): `ProjectToViewport` / `VectorInverseTransform` are imported in front
  of CChildSweeper's in-class constructor, `FastNormalize` behind `CChildSweeper::Message`: the
  transform-and-project step of `DrawPlayerName` 0x44c860 is an inline compiled at the head of the object.
* MisEvTrigObj (`FindObjectiveByName` at the head), PageLoading, menubase (MenuTimerController's constructor:
  menubase.cpp has `__LINE__` pins and menubase.h is a heap-tie header), PageNetSession, MenuUtils (a default full
  member): as fableL8 left them.
* The common question of scene, CampaignRadioMessages, RadioReports, Terrain: generated functions and template
  members between the functions. Two readings now have a worked example each: end sweeps with late chains
  (CampaignRadioMessages: exact but for one `??_G`) and PCH-requested items (RadioReports, fableL5).

**6. Side effects to know.** Shared files touched: game/scene.h (three constructor declarations, one macro block in
the place of comment lines; line count kept), Mission/MisNet.cpp (15 annotation lines reordered), and the function
order of menubase/menucontrols.cpp, Mission/CrewAI.cpp, SH3/Pages/PageUboat.cpp, Mission/MissionGenerator.cpp (no
line of a function body changed). tests/test_relink_sh3exe.py: bound 996000. Full private recheck over all 167 TU
files after the scene.h fix and the MisNet annotations: 0 LOST / FAIL / MISBIND / REBIND; the TUs edited after it
(CampaignRadioMessages) rechecked singly.

## Handover (2026-11-17, fableL9: Game.cpp in sh3.exe's source order (17 -> 7 order entries); WaterObject's two helpers are plain engine classes; `ReadString`; 302 -> 294 IAT slots; no object's order solved, no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects, and test_relink_sh3exe: 20 passed, 1 xfailed):
**951 bytes**, 13 fold groups original, 37 full members (no promotion, no layout file changed, no promotion search).
From source **996,228 / 1,163,146 `.text` bytes = 85.65%** (993,434 spliced, 98,066 in full members: unchanged, bound
992000 kept). progress.py 3930/3969, 995,720 bytes, 0 CONFLICTs, 96 ALIAS, 9 pinned (all unchanged). fullcheck
**120 OK**; failing on emission order only, as at the start: PageEffects, RadioReports, MisNet, scene, Terrain,
Locations, font, AI_SM_Actions. **No object of the brief's list is in sh3.exe's order; items 2 (the small import
objects, MenuUtils' fold flip), 3 (the order-only TUs) and 4 (data) were not started**, except where noted below.

The exact-array link (`fullarray.py`), baseline at the start of the pass (`fa0`) against its end (`fa1`):

| | start (`fa0`) | end (`fa1`) |
|---|---|---|
| unresolved names of the link | 23 | 23 |
| .. aliases / undefined at a known address / without an address | 13 / 2 / 8 | 13 / 2 / 8 |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 |
| `.rdata` against sh3.exe | +28 | +20 (WaterObject +4 gone, Sea +16 -> +12, Game +4: the reordered literals) |
| `.data` / `.bss` against sh3.exe | -4 / -56 | -4 / -56 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +76 / -38 / -6 / 0 / -12 | **+124** / -38 / -6 / 0 / -12 (fold survivors, see 2.) |
| IAT slots that differ | 302 | **294** |
| load-sequence elements in common order (of 730) / objects with moved imports (`fullarray_iat.py`) | 675 / 19 | **681** / 19 |
| names out of the original load order / objects (`fullarray_imports.py`) | 47 / 12 | **41** / 12 (Game 13 -> 12, WaterObject 9 -> 4) |
| order breaks of Game / WaterObject in the link (`fullarray_report.py`) | 14 / 1 | **4** / 2 |
| objects without a finding of their own (`checklist.md`) | 89 | 89 |
| fold-survivor differences (array level; a checksum, fableL1) | 56 | 58 |

**1. Game.obj** (cl-emission-order.md, new section "Game.obj read from its three records").
* **Applied: Game.cpp's functions in sh3.exe's order.** Most of the 16 breaks were the order of the source file, not
  the compiler: whole-line moves only (the file has no `__LINE__` user; the result is byte-identical to a scripted
  reorder of the old file, anncheck 0 mismatches, 342 / 343 as before, the data definitions untouched). The report's
  order list is 17 -> 7: the header inlines at the head (three entries), `??_H`, `??_GCPageIniFile`, the constructor,
  and the first slot array's atexit thunk.
* **Applied: `CNetStream::ReadString` expands `ReadByteI`** (SH3/Pages/NetStream.h; `ReadByteI` is `__forceinline`
  as `WriteByteI` already was; same lines, same code in every user): WriteString 0x409660 now stands in front of
  ReadString 0x4096f0 as in sh3.exe. Shared header of the page PCH: full recheck clean, default build 951.
* **Read from the object's `.rdata`, imports and `.text$yd`, not applied** (each with its measurement in the doc):
  the four `CDummySlot` arrays are defined behind LoadFonts (`??_H` 0x402ff0, two import names and sh3.exe's thunk
  order all come out, but the initializer order contradicts it and the `.bss` names must be solved again: 127
  functions get relocation errors until then); the menu charset 0x51dde8 is the last named array of the plain
  section (LoadMenus is a DIFF function of another scope: its line was not touched); `~CNetSettings` and the
  IGamePause constructor were compiled at the head; `~CMenuRuntimeClass` in the header group behind Resume;
  `~CGame` is in place in sh3.exe and deferred in ours by its three generated `??_G` (an earlier trigger puts it in
  place: measured).
* **Game.obj is a /Yu object, and the header set is still open.** Nine PCH variants: with everything through
  MenuPages.h precompiled the inlines leave the head and are released between the functions, but spread over 40
  functions and with their users deferred; sh3.exe's picture needs the PCH order Kernel.h, SimExternalData.h,
  menuruntime.h, NetSettings.h and a header with bodies included behind Resume. Static objects of a PCH are not
  emitted by the /Yu object, so the registry is the TU's.

**2. WaterObject.obj** (same section). **Applied: `CWaterGeometry` / `CWaterProgram` are typedefs of `sGeometry` /
`sVertexProgram`** (game/WaterObject.h, one argument in WaterObject.cpp line 199). The import order proves that no
helper constructor was compiled in front of CWaterObject's, and both vftables are the client's local `??_S` copies.
Every function of WaterObject.cpp (25 / 26 as before) and Terrain.cpp (38 / 38) is byte-identical; the two local
`??_G` 0x501ea0 / 0x501ec0 follow the constructor in sh3.exe's order; the report's order list is 1 -> 2 only
because the break that was hidden behind the old one now shows (RenderHorizon and the destructor behind Render).
Side effect in the exact-array link, array-level: `.text` +76 -> +124 is fold survivors (Terrain.obj keeps three
template twins, +144; four command objects lose theirs); Game's `.rdata` row is +4 now (not attributed).
Left for WaterObject: GetClassID / IsKindOf between the constructor and the two `??_G` (a PCH lag as in SunHalo;
three PCH variants and a jump sweep did not give it), the tail of Render as an inline compiled at the head (three
imports), RenderHorizon / `~CWaterObject` in place.

**3. Two rules for the next pass.**
* **Atexit thunks are deferred**: the first array thunk of a class and every thunk of a template-class object wait
  for a destructor generated behind them, so `.text$yd` is a record of the definition order of the dynamic objects
  that `.text$yc` does not repeat.
* **A function that triggers a generated helper (non-virtual `??_G`, the thunk of a function static) is in place in
  sh3.exe and deferred in ours**: `~CGame`, `~CWaterObject`, RenderHorizon, scene's DrawMuseum. No compiler switch
  changes it (11 tried); an earlier trigger does, which is what a header inline with the same expression in the
  precompiled header would be.

**4. Not done.** scene (12 names, 3 breaks): not opened. PageGame, PageNetSession, PageLoading, menubase, MisUnits,
MisEvTrigObj, CampaignRadioMessages, NavMap, MenuUtils: not opened (MenuUtils' fold flip not studied). PageEffects,
RadioReports, MisNet, Terrain, Locations, font, AI_SM_Actions: not opened. Data (`.bss` -56, scene `.bss`,
PageLoading +60, `g_CrewData` / `g_CrewQuota`, the 8 names without an address): not started. A list that may pay
quickly: 33 reports have order entries, and in menucontrols (30), CrewAI (20), PageUboat (12) most breaks are pairs
compiled in source order with the addresses reversed, as Game's were (not all-MATCH TUs, so not in fullcheck).

**5. Side effects to know.** Shared headers touched: SH3/Pages/NetStream.h (two lines of ReadString, one keyword),
game/WaterObject.h (two class definitions -> typedefs, same line count, CRLF kept). Full private recheck over all
167 TU files after the last edit: 0 LOST / FAIL / MISBIND / REBIND, and no report's order list changed except
Game's and WaterObject's.

## Handover (2026-11-17, fableL8: the import order read from the objects (it is the compile order); 349 -> 302 IAT slots; three aliases; two `.rdata` heads; no order solved, no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects, and test_relink_sh3exe): **951 bytes**, 13 fold
groups original, 37 full members (no promotion, no layout file changed, no promotion search). From source **996,228 /
1,163,146 `.text` bytes = 85.65%** (993,434 spliced, 98,066 in full members: unchanged, test bound 992000 kept).
progress.py 3930/3969, 995,720 bytes, 0 CONFLICTs, ALIAS 99 -> 96. fullcheck **120 OK**; failing on emission order only,
all MATCH, as at the start: PageEffects, RadioReports, MisNet, scene, Terrain, Locations, font, AI_SM_Actions. **None
of the brief's order items is solved, and items 3 / 4 were only touched where the import order led to them.**

The exact-array link (`fullarray.py`), baseline at the start of the pass (`fa0`) against its end (`fa1`):

| | start (`fa0`) | end (`fa1`) |
|---|---|---|
| unresolved names of the link | 26 | **23** |
| .. aliases / undefined at a known address / without an address | 16 / 2 / 8 | **13** / 2 / 8 |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 |
| `.rdata` against sh3.exe | +20 | +28 (three events closed: MisUnits -8, CrewAI -4, MisNet +4 are gone; what is left is surplus) |
| `.data` / `.bss` against sh3.exe | -4 / -56 | -4 / -56 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +92 / -38 / -6 / 0 / -12 | +76 / -38 / -6 / 0 / -12 (`.text` moves with the other agents' function work) |
| IAT slots that differ | 349 | **302** |
| load-sequence elements in common order (of 730) / objects with moved imports (`fullarray_iat.py`) | 672 / 21 | 675 / 19 |
| names out of the original load order / objects, first-referencer model (`fullarray_imports.py`, new) | 50 / 14 | **47 / 12** |
| objects without a finding of their own (`checklist.md`) | 89 | 89 |
| fold-survivor differences (array level; a checksum, fableL1) | 55 | 56 |

**1. IAT order: what orders the imports of an object, and a tool that reads it.** (cl-emission-order.md, new section.)
* **An object's import order is its compile order.** c2 writes the symbol table as it compiles: each function's symbol,
  then the externals that function names first (inside one function in reverse order of first use); link inserts
  undefined externals in symbol-table order; sh3.exe's hint / name table is the load order. So the original's import
  sequence says, per object, in which order its functions were compiled, **including the COMDATs the linker
  discarded** (dead header inlines, local `??_G` of import classes). Where an object is not in sh3.exe's emission
  order its imports are not either, and the two findings are one.
* **`fullarray_iat.py` attributes a moved import to the wrong object**: it takes the first `Referenced in` line of
  link's log, and those lines are not in insertion order. `tools/fullarray_imports.py OUT` (new) walks the objects
  in link order and their symbol tables instead: per DLL the names out of the original order with the object, the
  code COMDAT that introduced each, and the original's neighbours; `--object X` lists one object's imports with the
  original sequence index; `--over member=obj` substitutes a probe object. It is the to-do list of the IAT:
  **Game 13, scene 12, WaterObject 9, PageGame 3, PageNetSession 3, and one each in PageLoading, menubase, MisUnits,
  MisEvTrigObj, CampaignRadioMessages, NavMap, MenuUtils** (47 names; the phantoms are as before: the six MSVCR71
  ones lie in a gap where their place is free, piece C's Kernel phantom #724 is missing). Imports first named by the
  CRT / ATL members are outside the model.
* **Applied** (every function byte-identical; 349 -> 302 slots):
  * `itoa`, the old CRT name, in PageCareerMain, PageSingleMission, PageAcademy and PageNetGameSettings: sh3.exe
    loads `_itoa` first at MapGrid.obj, behind its `fseek`, so no page object in front of it names `__imp___itoa`
    (MapGrid.cpp's `_itoa` is right as it is). The layout knew the symptom: PageCareerMain's `FULL_EARLY_REFS`
    exist to put MapGrid's imports in front of that page's `_itoa`; test_full_member_keeps_early_refs now checks
    the old name.
  * PageTorpedo: `CTorpedoNet::Unregister()` (in-class inline in front of the constructor, name FITTED), which
    OnClose has inlined: `SetNil` / `GetDefaultIDManager` stand in front of the constructor's imports in sh3.exe.
* **Measured, not applied: MenuUtils** (`(float)floor((double)a)` in SplitDegrees: same code, the original's order,
  two dead COMDATs less). MenuUtils is a default full member and the changed COMDAT set flips the default build
  (1,065,344 bytes with it, 951 without: measured twice). **Any change of the live or dead COMDAT set of a default
  full member needs the relink test before it is kept**; the other source changes of this pass were each checked
  that way.
* **Read, not solved** (each with its evidence in cl-emission-order.md): PageLoading (the destructor was compiled as
  its own function at the head: `??1sCamera` first and the vftable in front of Finish's literal agree), menubase
  (MenuTimerController's in-class constructor compiled in the end phase), MisEvTrigObj / MisUnits /
  CampaignRadioMessages / NavMap (a dropped COMDAT at the head names an import first), PageNetSession, and **Game:
  its header inlines lie behind Resume 0x403d90, a /Yu release point; two PCH probes left the 16 breaks as they are.
  Game.obj is the largest single item of the IAT (13 names) and of the order work.**
* **A warning about `buildtus.compile_one` wrappers** (fableL6's shortcut for links on an object snapshot): with
  `compile_one` patched to return existing objects, `run_members.py` gave 999,795 / 810,653 differing bytes on object
  sets for which the unpatched run gives 951 / 1,065,344. The objects were byte-identical (only `.debug$S` paths
  differ); the cause was not found. Singles and set searches run that way are not comparable with the real build.

**2. Aliases: 16 -> 13** (alias-decisions.md, new section, with the reason for each one left).
`CCrewMsgHandler::HandleMessage` -> `SubCmd::ExecuteCmd` (CrewAI), `FindNearestEx` with the definer's callback type
(MisFight.h, CrewAI), `SContact::Distance` -> `sUnitContact::DistanceTo` (gameinfo). Not renames, measured or read:
`ComputeLines` (the callers were compiled against a 16-bit parameter: 2 .. 3 bytes each), the font family (the class
is `font::CFont`: DrawLib.dll's import says so; a rename across about 40 TUs), the list fold twins (one class template
`TNodeList<T>` in six page objects: definitions the source lacks), `g_CrewData` / `g_CrewQuota` (the pages' view
contradicts gameinfo.obj's layout; the fix is in the pages), `CTDC::Destroy`, MisNet's `SetSecondsUntilReport`.
The 8 names without an address: not started.

**3. Data** (cl-data-order.md, fableL8 note).
* MisNet 0x52ab7c: the object's plain head is MisContacts.h's `kContactUnknown`. The include moves the thunk batch
  (13 bindings), the constant at the head of the file too (14); **defined on the last line of the file it moves
  nothing**: `g_mn52ab7c` there, FITTED stand-in for the include. A recipe for other heap-tied TUs: a plain constant
  heads the object's `.rdata` wherever it is defined.
* MissionGenerator 0x52a340: -1000.0f and a zero dword in front of the directory name; two `extern const float`,
  FITTED (the other reading, MisUnits' last literal plus section padding, is in the note).
* MisUnits ".trace" 0x52a0cc: it is the image's only copy and scene's constructor reads it; MisUnits.obj is its
  first definer, so that object compiles `strcat(x, ".trace")` first of all and drops it. Function not known.
* Not started: `.bss` -56, `g_CrewQuota`, scene `.bss` -9, the remaining `.rdata` rows (PageUboat / PagePatrolHist,
  PageLoadCareer, PageComMain, PageLoading +60, PageBackground, PageTransfer, MapGrid, MapTools, MisConsole,
  menucontrols / scene, WaterObject / SunHalo, Terrain: as in fableL7's list).

**4. Emission order: nothing from the brief's list was worked on** (font, PageEffects, RadioReports, Locations, MisNet,
`??_GMenuGroup`, scene / Terrain / AI_SM_Actions, the game library's PCH). What this pass adds is the witness: for
scene (12 names) and WaterObject (9) `fullarray_imports.py --object` gives the original compile order of every
function that names a new import, dropped ones included.

**5. Side effects to know.** SH3/Pages/PageSingleMission.cpp had three LF-only lines (129, 130, 206; another agent's)
that the Edit tool normalised to the file's CRLF when line 248 was edited; line count and every function unchanged.
Shared headers touched: Mission/MisFight.h (one parameter type), game/gameinfo_decls.h (one declaration moved),
SH3/Pages/PageTorpedo.h (one in-class inline); full recheck over all TUs: 0 LOST / FAIL / MISBIND / REBIND.

## Handover (2026-11-17, fableL7: the `.rdata` of the exact-array link read word by word; InOutCmd.cpp and the three Sea objects; nine alias names; no order solved, no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects, and test_relink_sh3exe: 20 passed, 1 xfailed):
**951 bytes**, 13 fold groups original, 37 full members (no promotion, no layout file changed; no promotion search was
run, as briefed). From source **996,228 / 1,163,146 `.text` bytes = 85.65%** (993,434 spliced, 98,066 in full members;
test bound 987000 -> 992000). progress.py 3929/3969 (+1: `CSeaWaves::Update` 0x504b30), 0 CONFLICTs, ALIAS 107 -> 99.
fullcheck **120 OK** (+ `A.game_TerrainMaps`, `B.sh3commands_InOutCmd_InOutCmd`, `A.game_SeaFoam`, `A.game_Sea`); failing
on emission order only, all MATCH: PageEffects (4 breaks), RadioReports, MisNet, scene (3), Terrain (4; all MATCH
since fableX8), Locations, font (2), AI_SM_Actions (**3**, was 5). **None of the brief's order items is solved.**

The exact-array link (`fullarray.py`, tools unchanged), a baseline made at the start of this pass (`fa0`) against its end
(`fa4`):

| | start (`fa0`) | end (`fa4`) |
|---|---|---|
| unresolved names of the link | 35 | **26** |
| .. aliases / undefined at a known address / without an address | 25 / 2 / 8 | **16** / 2 / 8 |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 |
| `.rdata` against sh3.exe | -92 | **+20** (see 1.) |
| `.data` / `.bss` against sh3.exe | -4 / -40 | -4 / **-56** (see 3.) |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +76 / -38 / -6 / 0 / -12 | unchanged |
| load-sequence elements in common order (of 730) / objects with moved imports / IAT slots that differ | 672 / 21 / 349 | unchanged (not worked on) |
| objects without a finding of their own (`checklist.md`) | 87 | 89 |
| fold-survivor differences (array level) | 56 | 66 (a checksum, fableL1: every changed object re-runs it) |

**1. `.rdata`: a new tool, and what it showed.** `tools/fullarray_rdata.py OUT [--events]` aligns the `.rdata` group of
the link against sh3.exe's dword by dword (pointers are one token) and prints every place where they part. The report's
per-member span deltas could not show this: the -92 was not "36 unattributed bytes" but about 300 events, most of them
the *order* of literals and vftables inside objects (i.e. the emission order, also of dropped functions), and a
handful of missing or surplus items. Applied, every function byte-identical (cl-data-order.md, new section):
* **Named float constants** (an object's plain `.rdata` heads its contribution): MisTDC's twelve at 0x529e88 (`-1e10f`
  and 10.0f are read by name at the sites sh3.exe reads the slots; the other ten FITTED `extern const`), CrewAI 4,
  MisConsole 2, ContactSettings 1, Sensors 2, PeriscopePage 1 (a default full member: `FULL_RDATA_HEAD` took the
  head, the build stays 951), SubCmd 6 (25.0f read by `ExecuteCmd`), MapQuad 16 bytes (fableL5's lead 0x528f68),
  MenuMovie's 0.25f 0x520af0 (read twice by `CMenuAnimScroll::Draw`). The unread ones are FITTED and marked: names,
  headers and the uses that folded are unknown.
* **Env.cpp**: "Data/Env/Env.cfg" is a named array (plain section, the object's first bytes), not the initializer's literal.
* **PlatformsInfo.cpp** news a plain `sMaterial` (sh3.exe stores PageLoading's `??_SsMaterial` 0x526640); the derived
  `sIconMaterial` gave the object a vftable sh3.exe does not have (-44 bytes, one dead `??_G` less).
* **The seven command objects take their class name from the global's definition** (`INOUTCMD_CLASS_NAME_ARG`, until
  now a FITTED opt-in of KeyCmd / CameraCmd): MenuCmd, SubCmd, MisCmd, SoundCmd, VoiceCmd, AI_SM_Actions. Piece B's
  `.rdata` now has no event at all except AI_SM_Actions' order.
* What `+20` is: the link now has more than sh3.exe in some objects and still less in others. Left, by the tool
  (`fa4`; pairs are one boundary): PageUboat / PagePatrolHist -8, PageLoadCareer -8, PageComMain -16, PageLoading +60
  (it emits vftables in another order and one more: `??_SCIniFile` is the first suspect), PageBackground +8,
  PageTransfer +8, MapGrid +8, MapTools -8, MisUnitsConfig / MisUnits -16 (MisUnits' ".trace" literal 0x52a0cc: a
  function that object compiles and drops; and MissionGenerator's -1000.0f 0x52a340, whose following string is
  8-aligned in sh3.exe), CrewAI -4, MisConsole -4, menucontrols / scene -8, WaterObject / SunHalo +4, Terrain -8 and
  six objects at +-4 (alignment). Most are in objects with DIFF functions or order breaks; none was attributed further.

**2. Two object splits, both decided by data.**
* **`sh3commands/InOutCmd/InOutCmd.cpp`** (new TU; member `B.sh3commands_InOutCmd_InOutCmd`, `.text` 0x517500-0x517590,
  4/4 MATCH, fullcheck OK): the InOutCmd base class was the tail of AI_SM_Actions.cpp. sh3.exe has AI_SM_Actions.obj's
  last literal in front of the InOutCmd vftable, and `CreateInstance` 0x516ae0 calls the constructor 0x517500 from in
  front of it (cl-emission-order.md, new section). sh3commands/TU_MAP.md has the row; AI_SM_Actions.cpp is 29/29 with
  3 breaks (the InOutCmd block and `??_GCAction@SME` at 0x516bb0 no longer count).
* **`game/SeaFoam.cpp` and `game/SeaFFT.cpp`** (new TUs; fableS7's lead). The foam class reads its own plain constants
  0.8f / 1.5f at 0x5309fc (0.25f unread: its only use is negated and folds), the wave code the pooled 1.5f: two
  objects, and **`CSeaWaves::Update` 0x504b30 is MATCH** without a change of its body (Sea.cpp 5/5, SeaFoam.cpp 3/3).
  The FFT is a third object: the foam table 0x62b588 is 8 mod 16 and the 16-aligned FFT buffers follow at 0x62f590,
  which one `.bss` section cannot give (SeaFFT.cpp 6/8: SeaFFT / SeaFFTInv as before). No layout file changed (the
  members come from the reports); `checklist.md` shows Sea `.data` -12 / SeaFFT `.data` +16 / SeaFoam `.bss` -8,
  which is the layout's fit of the old single range (`.data` 0x541cb0-0x541ce0 is SeaFFT's alone), not the objects.

**3. `.bss` -40 -> -56 is not a new defect.** As one object, Sea's `.bss` section was 16-aligned and its padding hid
16 bytes that objects in front of it lack (ConfigureMan -8, SunHalo -4, ..): the wave tables stood at 0x5ff180 by
accident. The wave object's section is 8-aligned as sh3.exe's must be (the foam table's address proves it), so the
tables now stand 8 low and the FFT buffers 16 low. The bytes are missing upstream, in piece A's earlier objects.

**4. Names: 9 aliases closed by using the definer's name** (every caller byte-identical; full recheck clean):
`CPage67K::Prepare` / `ReloadCrew` -> `CPageBarracks::ResetCrewState` / `ReloadOfficerFaces` (PagesK_ext.h's view;
PageCampaign and PageSaveInGame are default full members: the build stays 951); `CMsgZoneReached(int)` / `Set` ->
`CLocationReachedMsg(bool)` / `Init(SIDNet, SIDNet)` (MisEvTrigObj.h's view); `CWeaponStations(SContactObject*)` ->
`(sObject*)` (MisTargeting); the four `CGameI::GetObj..` names: Game.cpp defines the three functions as members of the
callers' view class (they do not use `this`; they belong in CGame once Game.h can take them). Left (16): the font
family (`MenuFontMetrics::GetTextWidth` in 13 objects, `CFontBase::ComputeLines` with `unsigned short`, `MenuFont`
ctor / `Load`: one shared menu header, heap-tie risk), the `TNodeList` / `CChatLines` / `CReplayList` family and
`??1SSaveDate` / `GetSavePrompt` (fold twins: definitions the source lacks, fableL1), `CTDC::Destroy` (= `~CTargetPtr`),
`SContact::Distance` and `FindNearestEx` (views in gameinfo / CrewAI, partly in non-MATCH bodies),
`CCrewMsgHandler::HandleMessage` (= `SubCmd::ExecuteCmd`), and `g_CrewData` = `g_CrewRanges` (the struct in
gameinfo.cpp: not started). Not started either: `g_CrewQuota`, `SetSecondsUntilReport`, the 8 names without an
address, IAT order (349 slots; the 21 objects).

**5. Emission order: measured, not solved** (cl-emission-order.md, new section; about 45 probe compiles).
* AI_SM_Actions: 5 -> 3 by the split. Its `.rdata` in sh3.exe also dates the dropped functions (the eight action
  constructors were compiled together between Report and `OrdersQueue::Execute`). As a /Yu object with the action
  classes precompiled and OrdersQueue on the TU side, the compile has sh3.exe's shape: one lump of generated
  functions in the middle of the TU, written at **the first use of a PCH inline** (an event, not fableL3's count:
  TU-side bodies do not move it). sh3.exe has three such events; which inlines its header held is open. Not applied.
* scene: Load / LoadQuiet through the late helpers (fableL6's lead) are byte-identical and end-phase, 4 breaks without
  a cause that defers the later functions; scene.h precompiled with 0 .. 1400 TU-side bodies: 6 / 8 / 7 / 4 / 3 breaks,
  never sh3.exe's order. Terrain (new on the list): template members between the TU's functions, i.e. a /Yu object as
  RadioReports. font, PageEffects, RadioReports, Locations, MisNet, `??_GMenuGroup`: not started. The open question is
  the game library's common precompiled header.
* TerrainMaps and Sea pass fullcheck through plain `inline` helpers (FloorDiv; FtoU / Rand01 / FtoB).

**6. Side effects to know.** Menu/Menu.cpp had two LF-only lines (365 / 366, another agent's) that the Edit tool
normalised to the file's CRLF when line 11 was edited; the line count and every function are unchanged. SH3/Game.cpp's
three `GetObj..` definitions changed their symbol names (same bytes, 342/343 as before).

## Handover (2026-11-17, fableL6: SunHalo.obj in sh3.exe's order as a /Yu object; scene.obj 9 -> 3 breaks from its `.rdata`; 79 singles and the set search re-run, no promotion)

**State.** Default build (`run_members.py OUT -` on fresh private objects): **951 bytes**, 13 fold groups original, 37 full
members (no promotion). From source 990,626 / 1,163,146 `.text` bytes = **85.17%** (987,832 spliced, 98,066 in full members;
the gain over fableL5's 987,294 is the other agents' MATCH bytes; test bound 983000 -> 987000). fullcheck **116 OK**
(+ `A.game_SunHalo`); failing on emission order only, all MATCH: PageEffects (4 breaks), RadioReports, MisNet, scene (3, was
9), Locations, font (2; span exact now) and AI_SM_Actions (5; all MATCH since fableS6, added by the coordinator during the
pass, read only).

The exact-array link (`fullarray.py`, tools unchanged), fableL5's end (`fa2`) against this pass's end (`fa1`):

| | start (fableL5 `fa2`) | end (`fa1`) |
|---|---|---|
| unresolved names of the link | 35 | 35 |
| .. aliases / undefined at a known address / without an address | 25 / 2 / 8 | 25 / 2 / 8 |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 |
| `.rdata` / `.data` / `.bss` against sh3.exe | -92 / -4 / -40 | -92 / -4 / -40 |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +76 / -38 / -6 / 0 / -12 | +76 / -38 / -6 / 0 / -12 |
| load-sequence elements in common order (of 730) / objects with moved imports | 672 / 21 | 672 / 21 |
| IAT slots that differ | 337 (fableL3's figure, carried by L4 / L5 as "not worked on") | **349** measured (not attributed: no baseline link was made at the start of the pass; neither SunHalo nor scene is among the 21 objects with moved imports) |
| objects without a finding of their own (`checklist.md`) | 86 | 87 (+ SunHalo) |

**1. SunHalo.obj: in sh3.exe's order (done; fullcheck OK, 12/12 byte-identical).** cl-emission-order.md, new section. The
object is a /Yu user with its own PCH (`game/SunHalo_pch.h` / `_pch.cpp`, game/build.json `tu_options`): Kernel.h,
FileManager.h, SunHalo.h and one never-called inline that news an sOcclusionQuery (FITTED: it makes the local
`??_GsOcclusionQuery` a PCH item, which comes out behind `operator delete`, i.e. behind the destructor, as sMaterial's
already does through Kernel.h's in-class constructor). scene.h and math.h are included behind the destructor; `FtoB` is a
plain `inline` (the 0x14 bytes of span). **Kernel.h itself must not be edited for this:** an `#ifdef` opt-in that every
other client skips (same lines, same tokens) flips the heap-tied thunk batches of SaveMsgs and MisNet (measured twice,
restored; full recheck clean).

**2. scene.obj: 9 -> 3 breaks (done; 47/47 byte-identical).** The object's `.rdata` in sh3.exe gives the compile order of
the vftables' first users (CSceneLoader, CUnitModel, CUnitInstance, CSkyController, CCrewFigure): the constructors of
CSkyController and CCrewFigure are inlines of scene.cpp defined behind CUnitInstance's constructor (WaterObject.h /
ConfigureMan.h only declare them), `~CUnitModel` is an in-class noinline destructor (`??_G` 0x4d68f0 in front of it), and
`~CUnitInstance` is an inline defined in front of `~CGameSim` (was at the end of scene.h). What is left is the end phase:
sh3.exe reads as four sweeps from `CSceneEngLoader::Load` on (each headed by its `??_G`, each in source order); the first
lead is Load / LoadQuiet written through the late inline helpers LoadLogged / LoadLoggedQuiet, whose bodies they have.
Tools for it (scratch, gone): the object's `.rdata` COMDATs located in the image with their referencing functions.

**3. font, PageEffects, AI_SM_Actions: measured / read, not solved** (cl-emission-order.md, same section).
* font: `FtoU` plain `inline` (applied: the object's span is the member's 0x50ecb4). Order: fableL4's two sweeps hold;
  the missing piece is a first user of CFont's vftable compiled in place while the constructor and Reload are depth 2.
* PageEffects: on copies, own PCH (PagesK_ext.h) + StartFade (inline) and Refresh (out of line) at the end of the file
  gives one break (OnClose and OnEvent stay in place); not applied.
* AI_SM_Actions (33/33): sh3.exe has `IsKindOf@OrdersQueue` 0x5168a0 in front of Reset, `??_GOrdersQueue` 0x516ab0 and
  CreateInstance 0x516ae0 between QueueOrder and Report, the register constructor 0x517130 between PeekOrder and the five
  order actions' Execute, and the InOutCmd block as constructor, IsKindOf, Action, `??_G` (ours: `??_G` in front of
  IsKindOf); 0x516ba0 / 0x516bb0 / 0x516bd0 are fold survivors (fableL2's note). Ours defers the register constructor to
  the end and emits CreateInstance / IsKindOf / `??_GOrdersQueue` behind the InOutCmd block. No probe compiled.
* RadioReports, Locations, MisNet, `??_GMenuGroup`: not started. MisNet's thunk batch did not move in this pass's three
  full rechecks (it does move with any Kernel.h edit).

**4. Promotion: none; the singles and the set search re-run on today's objects.** `run_members.py` on one object snapshot
(a wrapper that lets `buildtus.compile_one` return the already compiled private object: a link takes 57 s and 11 MB
instead of a full recompile). 79 singles (every fullcheck-OK non-member): 67 link at the original size, **none keeps the
13 groups**: Menu 2 flips (Draw, ActionNL), PageUboatUpgr 3, PageAudioSettings / PageConsole 4, ConfigureMan / SubCmd /
MisConsole / GroupComStatus / PageCareerNew / PageRecognitionManual 5; **SunHalo 8** (OnClose, SetFont, GetFont, Draw,
Action, ActionNL, RefreshSM, GetClassID), MapQuad 9. `icf_compose_search.py 30 6` over the 67: no zero set at depth 1 .. 6
(67 / 1,545 / 1,900 / 1,905 / 1,863 / 1,830 sets, 9,110 in all; best score 1: {ContactSettings, NetSettings, PageLayout},
{MisEvTrigObj, MisUnitsConfig, PageBackground}, {MisEvTrigObj, MisUnitsConfig, PageConsole, PeriscopeView,
PlatformsInfo}; none was linked for real, a score of 1 is a flip). This is fableC3's statement again on new objects: a new member's dead COMDATs re-run
every race. Nothing was promoted and no layout file changed.

**5. Not done:** the 36 unattributed `.rdata` bytes, `g_CrewQuota`, `SetSecondsUntilReport`, the aliases, IAT order.
Observed, not followed: `checklist.md` lists `A.game_scene` with `.bss -9` (fableL4: none; this pass changed no data
definition of scene.cpp).

## Handover (2026-11-16, fableL5: MapQuad.obj in front of NavMap.obj, with the map colours; RadioReports read as a /Yu object; no promotion, no order solved)

**State.** Default build (`run_members.py OUT -` on fresh private objects): **951 bytes**, 13 fold groups original, 37 full
members (no promotion). From source 987,294 / 1,163,146 `.text` bytes = **84.88%** (984,500 spliced, 98,066 in full members;
test bound 970000 -> 983000). fullcheck **115 OK** (+ `G.Menu_MapQuad`); failing on emission order only, all MATCH:
PageEffects, RadioReports, MisNet, scene, Locations, font, and SunHalo (all MATCH since another agent's work of these
hours). **None of the order items of this pass's brief is solved**; RadioReports is measured (below), the others were not
started. An interruption (session restart) fell into the pass; every final number here was re-measured after it.

The exact-array link (`fullarray.py`, tools unchanged), fableL4's end (`fa3`) against this pass's end (`fa2`):

| | start (fableL4 `fa3`) | end (`fa2`) |
|---|---|---|
| unresolved names of the link | 36 | **35** |
| .. aliases / undefined at a known address / without an address | 26 / 2 / 8 | 25 / 2 / 8 |
| linked file size (sh3.exe 1,331,200) | 1,331,200 | 1,331,200 |
| `.rdata` / `.data` / `.bss` against sh3.exe | -60 / -4 / -40 | **-92** / -4 / -40 (see the note) |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` / `.CRT$XCU` | +60 / -38 / -6 / 0 / -12 | +76 / -38 / -6 / 0 / -12 |
| phantoms / IAT slots that differ / load-sequence elements in common order | 60 of 61 / 337 / 672 of 730 | unchanged (not worked on) |
| objects without a finding of their own (`checklist.md`) | 85 | 86 (+ MapQuad) |

Note on `.rdata`: this pass's own change is **+4** (the 14.377f of MapQuad.cpp); the colours moved between two objects
with the same bytes. A link of the objects compiled at the start of the pass, with only the split applied, already gave
-92 with the colours moved, i.e. -96 before: the other 32 bytes against fableL4's -60 came with the other agents' edits
between the two passes and are **not attributed** (no baseline object set of fableL4's was kept). `.text` moves with the
other agents' function work.

**1. NavMap split: done (fableS5 owns DrawAttackView 0x4a7190).** `MakeMapQuad` 0x4a31d0 and `WrapAngle` 0x4a3530
are the new TU `Menu/MapQuad.cpp` (member `G.Menu_MapQuad`, `.text` 0x4a31d0-0x4a3570, 2/2 MATCH);
`G.Menu_NavMap` starts at the inline `AngleDiff` 0x4a3570. No layout file changed: the members come from the match reports
(`report_members`) and Menu/TU_MAP.md's rows. NavMap.cpp keeps its line numbers (two declarations on lines 471-475, blank
lines up to 607). DrawAttackView without any edit of its body: 2466 -> 1691 differing bytes (56 reloc errors); NavMap
85/88, the three DIFFs as before.

**2. The split has a consequence in `.rdata`, and it moved the map colours (codegen-recipes item 186).** `WrapAngle` is the
only user of -pi (0x528fcc, the only copy in sh3.exe), so that COMDAT constant is the front object's, and an object's plain
`.rdata` stands in front of its COMDAT constants: the bytes in front of 0x528fcc are the five map colours 0x528f78 (read by
NavMap's GetSideColor / GetUnitColor / DrawUnits) and an unreferenced 14.377f 0x528fc8. With the colours `static const` in
NavMap.cpp the link from source had -pi in front of them. The data alone would read more simply as "WrapAngle is in
NavMap.obj" (14.377 is twice UpdateLayers' 7.1885f, and a `static const float` whose only use is folded does stay in the
plain section: measured), but seven more in-TU forms of `WrapAngle` all give DrawAttackView the compiled-callee code that
sh3.exe does not have, so the code evidence stands and the colours are the front object's:
* MapQuad.cpp defines `kColorGreen` .. `kColorDark` as external constants and `extern const float g_528fc8 = 14.377f`
  (FITTED: name and user unknown); NavMap.cpp declares the colours on the same five lines. Every NavMap function is
  byte-identical. MapQuad.obj's `.rdata` is the image's 0x528f78-0x528fd0; in the exact-array link the run colours, 14.377,
  -pi, NavMap's first literal is sh3.exe's.
* **Open, and it weakens the reading:** nothing in MapQuad.obj uses the colours or the 14.377; a file that only defines
  them next to two helpers is an odd file. If a form is ever found that hides `WrapAngle`'s body inside NavMap's TU, undo
  the split and the colour move together.
* Leads (function bodies, not this pass's): 0x528f68 / 0x528f70 (3.0f, 0.0872665f, each with four zero bytes, unreferenced)
  between Dials.obj's last literal and the colours; 120000.0f 0x528fe8 between DrawSymbol's literal and DrawCoarseGrid's
  1 / 120000, referenced only by UpdateLayers (a function in 0x4a3eb0-0x4a4ef0 created it; `x / 120000.0f` does not).

**3. Promotion: none, measured.** `G.Menu_MapQuad` passes fullcheck and has the image's sections, but as a full member of
the default relink it flips 9 of the 13 fold groups (SetFont, GetFont, Draw, Action, Refresh478, RefreshSM, GetClassID,
IsKindOf, MUList; 1.1 M differing bytes from the shifts): its object adds nodes to the ICF array (Kernel.h's `??2` / `??3`
besides the two functions), fableC4's race. No other member became newly eligible in this pass, and no set search was run.

**4. Emission order: RadioReports measured, not applied; the rest not started** (cl-emission-order.md, new section).
* sh3.exe's RadioReports.obj is a /Yu object: `TVector<sUnitContact*>`'s constructor stands behind the first function,
  `resize` in the middle and `push_back` in the end block, which a plain compile cannot give (template members go to the
  end). A template member that a PCH inline requested is released between the TU's functions like a PCH inline, one item
  per TU function; one the TU alone needs stays at the end: that is the `resize` / `push_back` picture.
* `CEarthCoords::AngleTo` 0x4909c0 belongs to the contiguous on-demand group of CTypeID / CEarthCoords inline members: it
  is an in-class inline of the client header (with it in class the compile emits sh3.exe's run exactly, and 0x4909f0 is
  `??_GCEarthCoords` with `??_GCTypeID` folded into it). Not applied: SimData.h is every game TU's header and the group's
  place is not reproduced yet.
* Not reproduced: the TVector constructor *in front of* that group (in every probe the released list is the PCH's inlines,
  then the requested template members), and the group as one block after the fifth function (needs a count jump there).
  About 30 probe compiles; no variant changed a function's bytes. RadioReports.cpp is unchanged.
* PageEffects, font, Locations, scene, MisNet, `??_GMenuGroup`: not started. scene read once without a compile: sh3.exe has
  every source function in line order with the generated ones between them (DrawMuseum, Answer and the CGameSim
  constructor in place); ours defers those three (DrawMuseum: the known function-static atexit case of
  cl-emission-order.md) and four `??_G`.
* **SunHalo (all MATCH since fableX6, added to the list at the coordinator's request; read, no probe compiled):** sh3.exe
  is constructor 0x5037f0, `~CSunHalo` 0x5038f0, `??_GsOcclusionQuery` 0x503920, Render; ours emits `??_GsMaterial` (32
  bytes, not in sh3.exe's range: a fold twin of another object's copy) and `??_GsOcclusionQuery` right behind the
  constructor and the destructor behind them. That is the whole finding: one break (0x5038f0), and the object's code end
  0x504734 against the member's 0x504720 is the `??_GsMaterial` copy (fullcheck cannot know the fold removes it). In sh3.exe
  the constructor (`new sOcclusionQuery`) did not put `??_G` behind itself; the destructor's `delete m_query` did. First
  thing to try: which of the two (first compiled vftable user / first deleter, cl-emission-order.md "A destructor compiled
  after its in-place callers") wins when the class's inline constructor comes from Kernel.h's DLL view.

**5. Names: one alias.** `CGameSim::CreateCrewModel` (Game.cpp's view) is scene.cpp's `CreateFigure`: GameShared.h's
declaration and AttachSlotModel's two calls renamed (Game 342/343 as before; full recheck 0 LOST / REBIND, MisNet's thunk
batch did not move). Not done: `g_CrewQuota`, `SetSecondsUntilReport`, the 8 names without an address, the other 25
aliases, IAT order, first-definer rows, Locations' `std::map` pairs, surplus live code, and fableL4's two side notes
(PageTorpedo's order breaks, ShowCrewPage's reloc errors): none started.

## Handover (2026-11-15, fableL4: the G / A boundary; scene.obj's data is the image's; the link from source has sh3.exe's file size; what is left of the names)

**State.** Default build (`run_members.py OUT -` after the layout change, and test_relink_sh3exe on fresh private objects):
**951 bytes**, 13 fold groups original, 37 full members (no promotion; bound 970000 kept). fullcheck 114 OK; failing on
emission order only: PageEffects, RadioReports, scene, Locations, font (all MATCH) and MisNet. The exact-array link
(`fullarray.py`, tools unchanged) on this pass's objects, `fa0` at the start against `fa3` at the end:

| | start (`fa0`) | end (`fa3`) |
|---|---|---|
| unresolved names of the link | 78 | **36** |
| .. aliases / undefined at a known address / without an address | 32 / 31 / 15 | 26 / **2** / 8 |
| linked file size (sh3.exe 1,331,200) | 1,327,104 | **1,331,200** |
| `.rdata` / `.data` / `.bss` against sh3.exe | -1,676 / -500 / -1,640 | **-60 / -4 / -40** |
| `.text` / `.text$x` / `.text$yc` / `.text$yd` | +44 / -38 / -54 / -16 | +60 / -38 / **-6 / 0** |
| `.CRT$XCU` | -16 | -12 (these 12 bytes are atls.lib's three `.CRT$XCL` pointers, which the report's group counts on the original side only: per object the initializer counts are equal, 159 = 159) |
| phantoms / IAT slots that differ / load-sequence elements in common order | 60 of 61 / 337 / 672 of 730 | unchanged (not worked on) |
| objects without a finding of their own (`checklist.md`) | 81 | 85 |

(`.text` moves with the other agents' function work of the same hours.)

**1. Layout: the G / A boundary (done, `layouts/sh3exe.py`).** Piece A begins with scene.obj in every data section:
`.rdata` 0x52d588 (was the partition's 0x52d5f1), `.data` 0x53d250 (was 0x541c70), `.bss` 0x5661b0 (was 0x5fd920).
`DATA_OWNER_RANGES` gives scene `.data` 0x53d250-0x53d2d0 / `.bss` 0x5661b0-0x566898, gameinfo `.data` 0x53d2d0-0x541c70 /
`.bss` 0x566898-0x5fefb4 and Locations `.data` 0x541d24-0x541d48 (the type descriptor of `std::out_of_range`);
`DATA_OWNERS` gives 0x5fefbc (`g_bShowSensors`) to GameInfoSensor and 0x53cbb0 (`g_FadeQuadPtrs`) to PageEffects. The
report no longer shows menucontrols -18,976 / -620,404. The default build is byte-identical to the one before (951).
**gameinfo and scene do not become full members:** gameinfo has 3 non-MATCH functions; scene is all MATCH now (agent
S4) and fails on emission order (9 breaks).

**2. scene.obj's data (done, game/scene.cpp; every function byte-identical).** The layout of the object says which of its
"globals" are function statics (cl-data-order.md, new section; codegen-recipes item 185):
* plain `.data` 0x53d250: `g_unitFileExt[6]`, `g_ctlKeySize[8]`, `g_ctlTypeName[8]` (their strings are the first bytes of
  A's `.rdata`, last definition first);
* `s_interiorFiles[3][4]` 0x53d290 is LoadScene's static (its strings lie among that function's literals) and
  `s_quad[4]` 0x5666f0 / `s_quadPoints[4]` 0x53d2c0 are DrawMuseum's (between `s_statsBack` and `s_overlay`);
* plain `.bss` 0x5661b0: `g_ctlType` (uninitialised), then the zero-initialised group `g_bLoadErrors`, `g_szLoading[0x80]`,
  `g_szLoadErrors[0x400]`, `g_bNoLighting`, `g_bHideParticles`, `g_loadProgress`, `g_loadProgressMsg`, `g_bSceneDirty`;
* `g_triangleObject` 0x56688c, `g_bObjectUnlit` 0x566890, `g_bObjectFlag2` 0x566891 lie behind DrawMuseum's statics, so
  they are statics of `CSceneLoader::Answer`: declared there (one line of declarations in a function that was another
  agent's DIFF at the time; its bytes did not change; S4's file-static `g_bObjectUnlit` in front of `g_ctlType` had turned
  four functions DIFF through sh3match's intra-section check as soon as the block was defined).
* 0x53d2d0 `{ &g_bShowSensors, 0 }`, a table nothing references, is gameinfo.obj's first `.data` (`g_53d2d0`, type unknown).

**3. The other data that was missing.**
* **Game.cpp**: its plain `.rdata` 0x51dc48-0x51dde8 in definition order: `s_szMenuEditor`, `s_szFontsSection`,
  `s_szMainGroups`, `s_szSettings`, an int table nothing references (`s_51dc80`), and its own copy of the menu type names
  (`static const`, was an extern nobody defined). Three of them are `extern const` (FITTED) because `CGame::LoadMenus`
  (not MATCH) still spells the section names as literals: its owner should use the names and make them static.
* **Terrain.cpp / TerUtils.cpp**: the 1024-byte heights table is in sh3.exe twice (TerUtils 0x530ac0, Terrain 0x5314f0,
  unreferenced); it and its quantiser moved to the new header game/TerHeights.h, which both include (TerrainMaps and Env,
  which have no copy, do not). TerUtils.cpp keeps its line numbers (`__LINE__`).
* **MapGrid.cpp**: `g_gridRowTop[11]` 0x53d018 is defined: a dynamic initializer over the file static `g_grid53cfb0[7]`
  (the seven unreferenced doubles), which cl folds to static data behind `g_MapGrid`; the object's `.data` is the range's
  840 bytes.
* **PageEffects.cpp**: `sMaterial g_fadeMaterial(0xffff0050, 0, ..)` 0x547510, an object no code uses: the object's one
  initializer 0x51b2c0 and atexit thunk 0x51c8b0 (both annotated, MATCH: 13/13). There were not three initializers missing
  (fableL3's reading of -48 bytes): it is one of 42 bytes.
* **PageBackground.cpp**: `char g_maskFile[256] = "DATA/Menu/Data/mask512.tga"` 0x53cab0, the buffer Refresh passes (was a
  literal).
* **Game's "four sAutoPointer arrays" are not objects of their own**: 0x5468f8 / 0x54695c / 0x546da8 / 0x546e70 are the
  `dummy` members of `g_SlotsUZO12_p[8]` / `[9]` and `g_SlotsUZO14[8]` / `[10]` (Game.cpp, 100-byte `CDummySlot`s).
* **Views bound to the defining object** (declarations only, or the element spelled out in MATCH functions; every user
  byte-identical): PageLayout (`g_gaugeRecord[9]` / `[10]`), Sensors (`g_gaugeRecord2[4]`, `[6]`, `[40]`, `[41]`),
  PageTorpedo_ext.h (`g_maxAmmoPerSlot[0..3]`, `g_shellSlots`), PageLoadCareer (`g_BoatNames` + 6), PageUboat
  (`g_submarineCfg` + 0x18), PageBarracks and gameinfo_decls.h (`g_reportIdx`, the four slot members), PageBarracks_ext.h
  (`g_TypesCH` / `g_TypesRA` / `g_TypesUZO12`), `g_daysAtBase` / `g_awardedMedals` (members of gameinfo's `g_5f5fc8`:
  gameinfo, CampaignUtils, CareerUtils, PageCareerNew, PagesK_ext.h).

**4. Emission order.** PageAudioSettings is in sh3.exe's order (fullcheck OK): its own PCH of its first include
(`Pages/PageAudioSettings_pch.cpp`, SH3/build.json `tu_options`), `pow(10.0f, x)` in VolumeToAngle (the float overload is
a PCH inline: same code) and a TU inline behind Refresh (FITTED); 10/10, every function byte-identical. **Not solved,
measured:**
* **font** (20/20): sh3.exe's tail is two end sweeps: {`??_GCGlyph`, `??_GCFontBase`, GetLineHeight, GetLinesFit,
  `??_GCFont`} then {the CFont ctor, Reload, Seek, DrawString .. GetTextWidth}. With `CTextCursor::Reset`, `FtoU`, `~CGlyph`
  and `~CFont` defined inline at the end of the file one break is left (the ctor and Reload stay in place); what gives
  the second group its two-level late chain is open. Not it: `KERNEL_DEFER_OPERATORS` (LoadFont leaves its place), the
  class in the .cpp, an out-of-class inline destructor in front of the ctor (`??_G` then follows the ctor).
* **PageEffects** (13/13): sh3.exe is StartFade, Refresh, `??_GCGameEventListener`, ctor, thunk, `??_G`, dtor, OnOpen,
  OnClose, Action, OnEvent. Our ctor is deferred (first user of the implicit `~MenuPage` chain) and Refresh follows it.
  With the TU's own PCH (PagesK_ext.h) the middle run is right (`??_G` listener, ctor, Refresh, thunk, `??_G`, dtor,
  OnOpen) but OnClose / Action / OnEvent stay in place in front of it and Refresh is behind the ctor; the page PCH gives
  the same. A dead qualified destructor call in front of the ctor changes `??_GCPageEffects` (71 bytes): not usable.
* **RadioReports, Locations, scene, MisNet**: not started (MisNet's thunk batch did not move in this pass's three full
  rechecks).

**5. Not done.**
* **NavMap split** (agent S4's finding): MakeMapQuad 0x4a31d0 and WrapAngle 0x4a3530 belong to the object in front of
  NavMap (NavMap.obj starts at the inline AngleDiff 0x4a3570); moving them needs a layout piece split and a home TU, and
  DrawAttackView 0x4a7190 gains from it (S4: 2465 -> 1691 differing bytes on a scratch copy). Not started.
* **The 2 names at a known address:** `g_CrewQuota` 0x5fd6b4 (= `g_crewSlotPos` + 4; in PageBarracks_ext.h `g_crewSlotPos`
  is itself a macro into `g_CrewData`, and the page code needs the quota as an object of its own) and MisNet's
  `SetSecondsUntilReport@CUnitGroupRT` (fableL2).
* **The 26 aliases**, with `g_CrewData` = `g_CrewRanges` the structural one: the pages see one object from 0x56e720 on
  (their codegen needs it), gameinfo.cpp defines separate arrays there; the 64-byte alignment rule says at least part
  of the range is one struct (fableL3), so the real fix is one struct in gameinfo.cpp, not a rename.
* **The 8 names without an address** (NavMap's `CMapView` members, MapTools' `CMapTool` members, gameinfo's
  `CGameInfoStream`, `g_crewSkillsLoaded`): all referenced from non-MATCH code only.
* IAT ordering (337 slots), the first-definer rows, Locations' `std::map` pairs, `??_GMenuGroup`: not started; fableL1's /
  fableL2's notes stand.

**End-state checklist: rows that changed** (`fullarray_report.py` on `fa3`):

| object | what differs from sh3.exe when it is linked whole |
|---|---|
| `G.menubase_menucontrols` | 3 non-MATCH fn; order: 27 breaks; 1 alias (the data rows are gone: they were scene's and gameinfo's) |
| `A.game_scene` | order: 9 breaks (data: none) |
| `A.game_gameinfo` | 3 non-MATCH fn; order: 2 breaks; `g_CrewQuota`; 1 alias; the `OnEvent` fold row |
| `G.SH3_Game` | as before, less the `.rdata` rows (-364) and `s_MenuTypeNames_51dca8` |
| `G.Menu_MapGrid` | 1 non-MATCH fn; order: 1 break (data: none) |
| `G.SH3_Pages_PageEffects` | order: 4 breaks (data, `.text$yc`, `.text$yd`: none) |
| `G.SH3_Pages_PageBackground`, `G.SH3_Pages_PageAudioSettings`, `G.SH3_Pages_PageLayout` (views) | no finding of its own |
| `A.game_Terrain` / `A.game_TerUtils` | the `.rdata` -1,024 is gone (the table in both) |

## Handover (2026-11-15, fableL3: PageComMain as the /Yu object it was; gameinfo.obj owns the "unowned tail"; the data ranges of four more objects from source)

**State.** Default build (test_relink_sh3exe on fresh private objects): **951 bytes**, 13 fold groups original, 37 full members
(no layout file changed; none of the edited TUs is a default full member); from source 981,640 / 1,163,146 = 84.40% (bound
970000 kept). fullcheck 112 OK (PageComMain stays OK on the new
base; failing on order: PageAudioSettings, RadioReports, Locations, font: all MATCH from the other agents' rounds, and MisNet).
The exact-array link (`fullarray.py` and its report tools, unchanged) on this pass's objects, `fa0` at the start (after
fableL2 and the other agents' work up to then) against `fa2` at the end:

| | start (`fa0`) | end (`fa2`) |
|---|---|---|
| unresolved names of the link | 195 | **78** |
| .. aliases / undefined at a known address / without an address | 28 / 145 / 22 | 32 / **31** / 15 |
| linked file size (sh3.exe 1,331,200) | 1,302,528 | **1,327,104** |
| `.rdata` / `.data` / `.bss` against sh3.exe | -8,268 / -23,172 / -620,572 | **-1,676 / -500 / -1,640** |
| `.text` / `.text$yc` / `.text$yd` / `.CRT$XCU` | -52 / -54 / -16 / -16 | +28 / -54 / -16 / -16 |
| phantoms loaded (sh3.exe 61) | 76 | **60** (the one missing is piece C's Kernel.dll phantom, as before) |
| IAT slots that differ | 492 | **337** (KERNEL32 48 -> 2, USER32 22 -> 7, SimData 41 -> 4, MSVCR71 53 -> 27) |
| load-sequence elements in common order (of 730) | 665 | 672 (51 moved in 21 objects; PageComMain is out of the list) |

(`.text` and the alias count move with the other agents' edits of the same hours; four of the new aliases are views that now
have a defined object under them.)

**1. PageComMain.cpp is a /Yu user (done).** `SH3/build.json` gives the TU its own PCH (`Pages/PageComMain_pch.h` / `_pch.cpp`):
`<utility>`, atlbase.h, atlstr.h, atlrx.h, Kernel.h, FileManager.h. 55/55 MATCH, emission order 0 breaks, fullcheck OK, every
function byte-identical to the old compile. The evidence, all measured in this pass:
* **The IAT model excludes the 16 extra phantoms.** `fullarray_iat.original_sequence()` with one KERNEL32 or USER32 phantom added
  in its DLL's run costs 20 .. 163 slots (by position), 12 + 4 cost 97 .. 274. The MSVCR71 count is exact as well (6 in the
  round-1 run: 5 or 7 give no solution) but **their position inside the run is free** (every split of the six over the gaps
  329 .. 349 sorts to sh3.exe's IAT): the model says "three more MSVCR71 phantoms among the game objects besides PageNetSession's
  three", not "in PageComMain", and nothing about their names.
* **Only the /Yu object has sh3.exe's own import order.** The original sequence has `memmove, _strnicmp, _strlwr, strtol, free,
  malloc` (MSVCR71) and `InterlockedExchange, GetACP, GetLocaleInfoA, GetThreadLocale, GetVersionExA, RaiseException,
  SizeofResource, LockResource, LoadResource, FindResourceA, FindResourceExA, WideCharToMultiByte` (KERNEL32) at this object;
  the plain compile had `malloc, free` first and `WideCharToMultiByte`, `InitializeCriticalSection`, `DeleteCriticalSection`,
  `_except_handler3` early (fableL1's "moved" list); the /Yu object has exactly the original's order. So `_resetstkoflw` is not
  a name the original referenced (`_AtlVerifyStackAvailable` brings `_except_handler3`), and no A / W conversion was
  instantiated (they bring `lstrlenA/W`, `MultiByteToWideChar`).
* atlstr.h must be precompiled (cstringt.h's selectany `_strthunks` otherwise brings the string thunks), and atlrx.h too
  (`CAtlArray<INSTRUCTION>::GrowBuffer` 0x488b30 in front of `CAtlArray<void*>::GrowBuffer` 0x488bf0 comes naturally only then).
* **Emission order: the PCH "release point" is a merge by function count** (cl-emission-order.md, new section). sh3.exe's
  head (three code-page thunks, constructor, `AtlThrow`, ResetAlpha, two string-resource helpers, DecodeField) needs ATL at the
  head of the PCH, a header's worth of functions in front of it (`<utility>` fits; `<algorithm>` fits with other TU contents) and
  about 80 function bodies between ResetAlpha and DecodeField on the TU side: the ext headers are included there (FITTED), and
  ResetAlpha uses a file-local `FindComObject` (FindGameObjectL's body). Gone: the three ATL includes between the functions, the
  `CAutoVectorPtr<void*>::Free` specialisation with its two empty template statics, the explicit `GrowBuffer` instantiation,
  KERNEL_DEFER_OPERATORS / EngOperators.h at the end. Kept: RandomUnitL behind EncodeField and its no-code reference in Refresh,
  LoadSave behind Action.
* The object's `.data` is 44 bytes (the range's; was 112) and it has no `.bss`, no initializer, no `CComCriticalSection` code.
* The three MSVCR71 phantoms are kept in this object by one dead function (`CM_NameLenW`: `wcscpy`, `_resetstkoflw`, `wcslen`,
  FITTED, the names `layouts/sh3exe_phantoms.json` uses); the CStringW instantiation the old device dragged in (about 40 dead
  wide-string COMDATs) is gone. Where the three really were is open (any round-1 game object).

**2. Data: whose the "unowned tail" is, and four objects' ranges from source.**
* **The tail of G's `.data` / `.bss` is not G's.** The split gives a piece's trailing bytes to its last member (menucontrols),
  but the next objects in link order are piece A's first two, which the split left without a range: **scene.obj** (`.data`
  0x53d250-0x53d2d8, `.bss` 0x5661b8-0x566898: the loader strings, `g_quad`, DrawMuseum's two function statics) and
  **gameinfo.obj** (`.data` 0x53d2d8-0x541c70, `.bss` 0x566898-0x5fefb4, of which only the 19 CIniFile objects at the end were
  defined). Everything between `g_reportIdx` and `g_nbCareer` is gameinfo.obj's, whoever uses it (the Pages' crew pools, the
  player record, the submarine tables).
* **game/gameinfo.cpp defines it** (block at the end of the file; 204 code COMDATs byte-identical, all statuses kept): `.data`
  18,840 bytes equal to the image (`g_BoatNames[4][5][0x100]`, `g_OfficerFaces[52][256]`, `g_crewSlotPosDefault`, the eleven option
  variables), `.bss` 624,412 bytes with every symbol at its original address and the object's end at 0x5fefb4 (the member's).
  Method: zero-initialised definitions in address order (cl keeps the definition order for those; cl-data-order.md), `g_nbCareer`
  last. What the layout itself says about the source (cl aligns every object of 64 bytes or more to 8, measured):
  `g_subAmmoCfg` is **12** records and `g_shellSlots` 12 ints, `g_crewIdentity` **4 x 0x79** ints (the declarations in
  gameinfo_decls.h / GameShared.h / MapTools.cpp follow; code-neutral, full recheck), `g_submarineCfg[4]` fills 0x5fd330-0x5fd6b0
  (PageUboat's `g_UboatTypes` is a view from +0x18), `g_gaugeRecord` is 12 floats and `g_gaugeRecord2` 0x2c, and
  **`g_awardedMedals[9]` (72 bytes at 0x5f5fcc, not 8-aligned) is a member of a larger object**: defined inside a struct with
  `g_daysAtBase` (the smallest enclosing object; the real one is probably the whole player record from `g_PlayerName` on).
  Three stand-in types of other modules' structs (`CCrewRange`, `CCrewPool`, same names and sizes) and four `g_<address>`
  fillers are marked in the block.
* **SH3/Pages/PageBarracks.cpp**: the four crew name tables (`.data` 0x53bbb0-0x53cab0, 3,836 bytes equal to the image) and the
  rest of its `.bss` (0x547080-0x5471b8: `g_547080`, a 4-byte unknown, the file static, three training accumulators).
* **Menu/MapGrid.cpp**: its plain `.rdata` 0x527070-0x528928 (the two band tables, row steps / counts, fourteen index tables;
  6,328 bytes equal to the image, as float literals: every double is a widened float). `g_gridRowStep` starts one double
  earlier than its symbol (0x528690: the code indexes from 1). `tools/constcheck.py` compared a biased base (`table[r - 6]`:
  the reference points in front of the section) with an empty slice and reported CONST; fixed (the referenced symbol's own
  object is compared).
* **menubase/menucontrols.cpp**: `g_MenuTypeNames[20][16]` 0x52cb58 (the first bytes of its plain `.rdata`, which the split
  had given to menubase).
* **Open (31 names at a known address):** scene's 11 (three pointer tables in `.data` with two unnamed tables between them,
  the loader strings / flags, `g_quad`); Game.obj's four `sAutoPointer` arrays 0x5468f8 / 0x54695c / 0x546da8 / 0x546e70 (25,
  275, 50 and 132 elements: object arrays, i.e. dynamic initializers Game.cpp does not have); `g_gridRowTop` 0x53d018 (lies
  behind `g_MapGrid`, so it was a folded dynamic initializer: a plain array comes out in front; its 11 values are a
  permutation of `g_grid53cfb0`'s); **views into objects that now exist**, to be rewritten in their users: PageLayout
  `g_5fd854` / `g_5fd858` = `g_gaugeRecord[9]` / `[10]`; Sensors' four ranges = `g_gaugeRecord2[4]`, `[6]`, `[40]`, `[41]`;
  PageShell `g_566a30` .. `g_566a38` = `g_maxAmmoPerSlot[1..3]`; PageLoadCareer `g_SubTypeNames` = `g_BoatNames[v][k] + 6`;
  PageUboat `g_UboatTypes` = `g_submarineCfg` + 0x18; the Pages' `g_CrewQuota` = `g_crewSlotPos` + 4 (two views of one
  range that cannot both be right); `g_daysAtBase` / `g_awardedMedals` (members now); MisNet's `SetSecondsUntilReport`
  (fableL2). The four that became aliases: `g_566898` = `g_reportIdx`, `g_566a2c` = `g_maxAmmoPerSlot`, `g_566a3c` =
  `g_shellSlots`, `g_CrewData` = `g_CrewRanges`.
* Not done: Terrain / TerUtils `.rdata`, the five missing dynamic initializers (PageEffects 3 + its atexit destructor, one
  unattributed), items 3 to 5 of this pass's brief (emission order of font / PageCareerMenu / AI_SM_Actions / MisNet,
  `??_GMenuGroup`, the 28 aliases, the surplus live code): not started; fableL2's notes on them stand.

**Layout follow-up (not done: no layout file changed).** `fullarray_report.py` still prints menucontrols `.data` -18,976 /
`.bss` -620,404 and gameinfo `.data` +18,840 / `.bss` +618,632, scene `.bss` +341: that is the layout's attribution of the tail
(`split_piece` gives a piece's trailing bytes to its last member), not a defect of the objects. The split should end G's
`.data` at 0x53d250 and `.bss` at 0x5661b8 and give scene / gameinfo the ranges above (a `DATA_OWNER_RANGES`-style entry across
the G / A piece boundary); it matters as soon as gameinfo or scene is linked as a full member. `checklist.md` of `fa2` lists
82 objects without a finding of their own (fableL1: 59).

**End-state checklist: rows that changed** (all other rows of fableL1's / fableL2's tables stand):

| object | what differs from sh3.exe when it is linked whole |
|---|---|
| `G.SH3_Pages_PageComMain` | no finding of its own (was: 2 live functions, `.data` +68, `.bss` +50, 19 discarded-code references, 6 imports moved) |
| `A.game_gameinfo` | 4 non-MATCH fn; order: 3 breaks; data: none (was: 85 names no object defines); views `g_daysAtBase`, `g_awardedMedals` |
| `G.SH3_Pages_PageBarracks` | 9 non-MATCH fn; data: none of its own range (was `.data` -3,840, `.bss` -311); references Game's four `sAutoPointer` arrays and the views |
| `G.Menu_MapGrid` | data: `.data` -88 (`g_gridRowTop`); its `.rdata` tables are in (was -6,320) |
| `G.menubase_menubase` / `G.menubase_menucontrols` | `g_MenuTypeNames` defined (menucontrols); the tail that was attributed to menucontrols is scene's and gameinfo's |
| `A.game_scene` | 1 non-MATCH fn; order: 9 breaks; its 11 globals (above) |

## Handover (2026-11-15, fableL2: the link-driven source items applied; what the "first definer" rows really are; SME::CAction has no DeleteMe; PageComMain is a /Yu user)

**State.** Default build (`run_members.py OUT -` on fresh private objects, and test_relink_sh3exe): **951 bytes**, size equal,
13 fold groups original, 37 full members (no layout file changed; SensorParams, a default full member, now carries its
dynamic initializer and the build is unchanged). fullcheck 111 OK. The exact-array link (`fullarray.py`, same tools as
fableL1) on the final objects (`fa3`), against fableL1's `fa2` numbers:

| | fableL1 (`fa2`) | now (`fa3`) |
|---|---|---|
| unresolved names of the link | 221 | **195** |
| .. aliases / undefined at a known address / without an address | 33 / 166 / 22 | 28 / 145 / 22 |
| duplicate names (LNK2005) | 2 | **0** |
| `.text` delta against sh3.exe | -908 | **-68** |
| functions nothing references | 4 (870 bytes) | 3 (116 bytes) |
| `.text$yc` / `.CRT$XCU` / `.bss` | -77 / -20 / -620,936 | -54 / -16 / -620,572 |
| "first definer" rows | 9 | 8 (see below: one was real and is gone, one is a codegen item, six are fold groups) |
| phantoms loaded (sh3.exe 61) | 76 | 76 (SoundSM's is now the original's own; PageComMain's 16 remain) |
| IAT slots that differ | 496 | 492 |
| load-sequence elements in common order (of 730) | 659 | 664 (59 moved in 23 objects; SoundSM is out of the list) |

**Applied (every edited TU: all functions keep their status, sh3match + bindcheck; the reports are refreshed).**
1. **`CSensorsConfig g_SensorsConfig;`** at the end of Sensors/SensorParams.cpp, annotated 0x51bd80 (`_$E1`, MATCH: 4/4). The
   object has the 10-byte initializer, the `.CRT$XCU` entry and one byte of `.bss`; the layout needed nothing (the default
   build stays 951 with the member linked whole). `??0CSensorsConfig` (754 bytes) is referenced now.
2. **Sensors.cpp** defines `float g_fSensorLight; float g_fSensorDt;` (C++ linkage, `.bss` +0 / +4 as 0x631110 / 0x631114).
   SensorsGlobals.c (the "commons" theory) is no longer what the TU uses; the file is left in place, nothing compiles it.
3. **`strcmpi` / `stricmp`** (the old names, loaded a round late through oldnames.lib): SoundSM (18 calls), AI_SM_Actions (2),
   PageShell line 253. Open, both inside non-MATCH functions (not this brief's to edit): PageShell.cpp line 490
   (`CPageShell::Action`), NavMap.cpp line 2631 (`CMapView::UpdateLayers`): replace `_stricmp` / `_strcmpi` there.
4. **SoundSM.cpp, StateMachine order: exact.** The object's StateMachine.dll references are now sh3.exe's sequence
   (`~CActionRegister`, `GetName`, `SetName`, *phantom*, `??0CGraphElem`, `??1CGraphElem`, `GetStringParam`, `Assign`,
   `??0CArgsParser`, `RegisterAction`, `??0CActionRegister`), with no carrier: `GetExtMsgParamCount` is removed. What the
   evidence says is simpler than a separate dead class: **the phantom is slot 1 of `SME::CAction`'s own vftable.** An object's
   undefined symbols come in the order the front end first references them, and a vftable's slots are referenced last slot
   first (`_purecall`, `GetName`, `SetName`, slot 1, `??_E`), then the base constructor / destructor; sh3.exe's run is that
   with `?DeleteMe@CGraphElem@SME@@UAEXXZ` (the import) in slot 1. So **`SME::CAction` does not override `DeleteMe`**
   (StateMachineCtl's registered `CFakeAction`, whose slot 1 is `CGraphElem::DeleteMe`, says the same from the DLL side) and
   every concrete action class has its own `virtual void DeleteMe() { delete this; }` (11 bytes, all folded into 0x516ba0).
   Source: StateMachine.h's `CAction` takes the override from a macro that is empty under `SME_ACTION_PLAIN`; SoundSM.cpp,
   SM_Mission.cpp and AI_SM_Actions_decls.h define it (on existing lines) and their action classes declare `DeleteMe`; the
   DLL projects are untouched (same tokens as before) and should follow (their owners: move the override into the action
   classes, derive `CFakeAction` from `CAction`, then drop the macro). The run sits in front of the parser's first user
   because the first action constructor is parsed there: `inline CUboatStateAction::CUboatStateAction()` is defined right
   behind `g_SoundSMRegister`, and the register's constructor moved to the end of the file (emission order: 0 breaks, as
   before; 16/16 MATCH). This also removed the first-definer row of `?DeleteMe@CAction@SME` (SoundSM no longer defines the
   symbol AI_SM_Actions' range keeps) and item 5's `DeleteMe` part: **no out-of-line `CAction::DeleteMe` exists.**
5. **Two duplicate names:** MisFight's inline `IsEnemySide` is `static` (PageNetResults has the linked function, another
   body); PeriscopeView's inline 0 .. 2 pi helper is `WrapAngle2Pi` (NavMap's `WrapAngle` is the -pi .. pi one).
6. **Aliases, 5 of 33:** MissionGenerator's view of TerUtils' class is `CTerrainTiles` (`??0`, `??1`, `Flush`); CrewAI uses
   MisSelection's `g_nSelFlakParam` / `g_nFireParam`. The other 28 need a declaration with another signature or a class
   view under the definer's name in the referencing TU (list: `unresolved.json` `alias`); several sit in non-MATCH bodies.
7. **Data, 21 of 166:** the two Sensors floats; NavMap.cpp defines its 11 globals (0x5543e8-0x554530) and MapGrid.cpp its 8
   `.bss` globals (0x5543bc-0x5543dc), each block at the end of the file as zero-initialised definitions in address order
   (cl keeps definition order for those and its 8-byte alignment of arrays reproduces both gaps of NavMap's range: the
   object's `.bss` is the original range, 328 and 32 bytes). Open: MapGrid's tables (18 `.rdata`, `g_gridRowTop`), PageBarracks
   8, Game's 4 `sAutoPointer` globals, menubase 1, the 112 of G's unowned tail (gameinfo's 85 among them: their defining TU is
   not known; the zero-initialised form makes any hypothesis checkable, since the order is then the definition order).

**The "first definer" table is mostly not about definers.** A row says "sh3.exe keeps COMDAT X in a later object's range than
the first object of ours that defines X". That is deterministic only when X folds with nothing. Checked per row (the link's
`fold_survivor` flag and the bytes at the original address):
* `?DeleteMe@CAction@SME` 0x516ba0: real, fixed (item 4).
* `??_GMenuGroup` 0x48d590 (GroupComStatus, ours PageMessage): **a codegen item of two unannotated functions.** 0x48d590 is
  slot 0 of three vftables: MenuGroup's, CPageStatus' (0x524f58) and CGroupComStatus' (0x5261f0). So in sh3.exe the scalar
  deleting destructors of the two derived classes (implicit destructors) are byte-equal to `??_GMenuGroup` (they expand
  `~MenuGroup`: three vptr stores, `call ~MenuItem`; 51 bytes) and the three fold; the survivor is GroupComStatus' copy.
  Ours compiles `??_GCPageStatus` / `??_GCGroupComStatus` as 31 bytes that call `??1MenuGroup` (one live surplus copy, and
  `??_GMenuGroup` stays alone in PageMessage). `__forceinline virtual ~MenuGroup() {}` gives the 51-byte form for both but
  then CPageMessage's user-written destructor expands it too (sh3.exe calls 0x43d8a0 there: PageMessage loses 0x43d8a0),
  so it was reverted. Not found: a form in which an implicit derived destructor expands an in-class base destructor and a
  user-written one does not (tried: /Ob2, a PCH, out-of-class `inline`, declaration order; standalone repro in the STATUS
  entry). Open, for the menubase / Pages owners.
* `??1CReplayList` 0x4708c0, `TMisNetMsg<0x6f>` `GetObjectType` 0x4c4d60 (folds with `TObjectCreator<CUpdateLogicMsg,0x6f>::GetType`),
  `GetPhysicalDest` / `GetRole` (every `TNetMessage<.., 7>`), `CGameEventListener::OnEvent` 0x4e1a10, the `_Tree` `_Inc`
  0x509710, `InOutCmd::LoadConfig` 0x516bd0 (`ret 4`): **fold groups.** The copy our first definer contributes is identical
  to COMDATs of other objects, so where the survivor lies is the fold checksum of fableL1, not a source item of the earlier
  object. For 0x516bd0 one thing is deterministic: a `ret 4` COMDAT must be *selected from an object in AI_SM_Actions'
  range*, and `InOutCmd`'s inline defaults are selected from an earlier handler's object. Candidates: `OrdersQueue` overrides
  `OnContextChanged` with an empty body in class (its vftable's inline virtuals are emitted behind `Report`, where 0x516ba0
  / 0x516bb0 / 0x516bd0 lie), or fableL1's out-of-line `InOutCmd::LoadConfig`. Not applied: AI_SM_Actions' emission order
  has 5 breaks of its own (`IsKindOf@OrdersQueue`, `??_GOrdersQueue`, `CreateInstance` and the InOutCmd block sit elsewhere
  in sh3.exe), so neither form can be checked against the order yet; that TU's structure comes first.

**PageComMain: the original was compiled /Yu with atlbase.h inside the precompiled header.** atlbase.h line 2602 defines
`__declspec(selectany) CAtlWinModule _AtlWinModule;` unconditionally, so every TU that includes it (atlstr.h, atlcoll.h and
atlrx.h all do) emits the object, its constructor / destructor, `CComCriticalSection`'s members and the initializer: our
object's 16 extra phantoms (12 KERNEL32, 4 USER32), its two live `CComCriticalSection` functions (146 bytes) and its `.data`
/ `.bss` surplus. sh3.exe's only ATL initializers are atls.lib's three (0x51bd1a: `_AtlBaseModule`, two of atlstr.obj), so
PageComMain.obj did not have them. Measured (cl 13.10, a struct with a constructor, `__declspec(selectany)` in a header):
**a /Yu translation unit emits neither the object nor its constructor, destructor or initializer; only the /Yc object does**
(a plain compile emits all of them). That agrees with the TU's own note that a /Yu compile comes closest in emission order.
What the PCH object cannot supply are the three references the image's IAT order places in this object (`_resetstkoflw`,
`wcscpy`, `wcslen`): they have to come from discarded code compiled in the TU itself, behind the PCH include (atlconv.h's
conversion classes: `CW2WEX::Init` uses `wcslen` / `wcscpy`, the `_ATL_SAFE_ALLOCA` path `_resetstkoflw`). Not applied: the
TU's emission order is a FITTED structure of its own and has to be redone on the /Yu base (owner of SH3/Pages).

**Sensors' helper names (item 2, second half): not applied, the calls are in `CSensorsCtl::Detect` (non-MATCH).** The
definers: `ClampValue` = CrewAI `Clamp(float, float, float)` 0x4c0700; `AddAngle` = MissionGenerator `AddAngles` 0x4bc400;
`InAngleRange` = RadioReports `IsAngleOutside` 0x490860; `InArc` = RadioReports `IsAngleBetween` 0x490890 (declared `inline`
there); `RelativeBearing` = RadioReports `BearingTo(CEarthCoords*, float, CEarthCoords*)` 0x490a10; `AspectAngle` = CrewAI
`ElevationTo(CEarthCoords*, float, CEarthCoords*)` 0x4c0730; `GetSubSpeed` = UnitUtils `GetSpeedKnots(SUnitSim*)` 0x4b7f90.
Four of them take other parameter types than Sensors.cpp's declarations, so the calls need casts or the views' types.
`?SetSecondsUntilReport@CUnitGroupRT` (MisNet.cpp line 528) is SimData's `CUnitGroup::SetSecondsUntilReport` reached through
the import library's thunk 0x4d6862: the call needs the real class name without `dllimport`.

**End-state checklist: rows that changed** (regenerated by `fullarray_report.py` on `fa3`; all other rows of fableL1's table
below stand, the DIFF counts as of the other agents' round):

| object | what differs from sh3.exe when it is linked whole |
|---|---|
| `G.Menu_SoundSM` | data: .bss -8; references 1 name no object defines (imports: in the original's order; the new-CRT-name and first-definer findings are gone) |
| `G.Menu_MapGrid` | 1 non-MATCH fn; order: 1 break; data: .data -88; 19 globals of its range defined by no object (the tables) |
| `G.Menu_NavMap` | 3 non-MATCH fn; order: 2 breaks; references 3 names no object defines (`CMapView` members); `_strcmpi` at line 2631 |
| `G.Menu_PeriscopeView` | no finding of its own |
| `G.Mission_MissionGenerator` | 2 non-MATCH fn; order: 4 breaks; nothing references `??0?$TVector@PAVCUnitGroup@@@@QAE@J@Z` |
| `G.Mission_MisFight` | 1 non-MATCH fn |
| `G.Mission_CrewAI` | 1 non-MATCH fn; order: 22 breaks; nothing references `?Clamp@@YAMMMM@Z`; calls by another name: 2 (`HandleMessage@CCrewMsgHandler`, `FindNearestEx`) |
| `G.SH3_Pages_PageShell` | 1 non-MATCH fn; `_stricmp` at line 490 (in it) |
| `B.sh3commands_InOutCmd_AI_SM_Actions` | 1 non-MATCH fn; order: 2 breaks (5 by COMDAT sequence); 0x516bd0 (above); not placed: `??_GCAction@SME` (a fold group) |
| `C.Sensors_Sensors` | 1 non-MATCH fn (+47 bytes); order: 3 breaks; references 11 names no object defines (the helpers above, gameinfo's ranges) |
| `C.Sensors_SensorParams` | no finding of its own |
| `A.game_font` | all MATCH since agent S3's round (20 fn), not promotable: fullcheck order breaks at 0x50d7e0 and 0x50ddb0, and the object's code span ends 0x20 behind the member's range (0x50ecd4 against 0x50ecb4: one COMDAT too many placed in the range, or one of another size) |
| `G.Mission_MisNet` | as before (order, the fold rows); its 15 identical `??_E TMisNetMsg<N>` thunks were re-annotated in the new emission order after this pass's header edits (StateMachine.h is in its include chain): 260/260, 0 MISBIND. The batch follows c1's heap order and moves with any token change of an included header; a scratch copy of the headers gives yet another order, so it can only be compared in the real tree |

## Handover (2026-11-15, fableL1: every object linked whole in the original order: what a link from source lacks, per object; the fold survivors are a checksum of the node array; the import table from the objects)

**State.** Default build (`run_members.py OUT -` and test_relink_sh3exe on fresh private objects): **951 bytes** (the 50 IAT
slots), size equal, 13 fold groups original, **37 full members** (unchanged; no promotion). From source: 973,757 of 1,163,146
`.text` bytes (83.72%). fullcheck on fresh private objects: 111 OK. No layout file changed. New tools
`tools/fullarray.py`, `fullarray_report.py`, `fullarray_iat.py`, `fullarray_icf.py`; new `tests/test_fullarray.py` (3 fast
checks, no link).

**What was done: the exact-array link.** `fullarray.py OUT` links sh3.exe from the compiled object of **every** TU, whole
(153 objects: the four command-line objects and the 149 library members; no blob of original bytes, no carve, no phantom stub,
no early reference), in the original's object order: the layout's member order, one library per member, each member chained to
the next as the layout chains them. The link's own load order confirms the order the image implies: `E`, the members of `G`,
`A`, `B`, then the CRT / ATL members of round 1, then piece `C` (Sensors, SensorParams) in round 2. What the objects cannot
resolve is supplied by one filler object and recorded (`OUT/unresolved.json`):
* a name some object defines under another name: a weak external with the alias search (what oldnames.lib's members are), so
  the real function stays referenced;
* a name no object defines: an absolute symbol at its original address (what a blob's export gave);
* two different functions under one name in two objects (LNK2005): the later object's copy is renamed.
`fullarray_report.py OUT` reads the map and the /VERBOSE log and writes the account below (`OUT/report.json`,
`OUT/checklist.md`); `fullarray_iat.py OUT` the import table; `fullarray_icf.py OUT` the fold model. Numbers below: objects
compiled 2026-11-15 20:50 (`fa2`), all in E:\SH3\build\fableL1 (deleted).

**Result: the image links, 0x8000 bytes smaller.**

| group | sh3.exe | linked | delta | what the delta is |
|---|---|---|---|---|
| `.text` | 1,151,168 | 1,150,260 | **-908** | table below |
| `.text$x` | 400 | 362 | -38 | Locations.obj: EH funclets of `std::map` members that fold here and not in sh3.exe (below) |
| `.text$yc` | 6,976 | 6,899 | -77 | dynamic initializers the source lacks: PageEffects 3 (-48), Sensors / SensorParams 1 (-16: the `CSensorsConfig` global, below) |
| `.text$yd` | 4,602 | 4,586 | -16 | PageEffects: one atexit destructor |
| `.CRT$XCU` | 664 | 644 | -20 | the 5 initializer pointers of those |
| `.xdata$x` | 2,700 | 2,700 | 0 | |
| `.rdata` | 87,596 | 79,024 | -8,572 | constants of ranges whose data no object defines: MapGrid -6,320 (its tables), Terrain / TerUtils about -1,000 each, menucontrols -409, Game -364, SensorParams -304 (per-member figures are symbol spans: approximate) |
| `.data` | 34,904 | 11,732 | -23,172 | menucontrols' range -18,976 (the G piece's unowned tail), PageBarracks -3,840, PageBackground -272, PageLayout -88, MapGrid -88; the Net / Com pages +85 each (lk16 item 4), PageNetSession +108, PageComMain +68, Locations +116 |
| `.bss` | 972,320 | 351,384 | -620,936 | menucontrols' range -620,404 (the unowned tail: 112 names), NavMap -328, PageBarracks -311, PageEffects -168; scene +341 |

`.text` -908, function by function (every function the link placed against the reports' original address; sizes unpadded):

| cause | bytes | what |
|---|---|---|
| non-MATCH functions of another size | **+502** | 41 of the 67 DIFF functions differ in size (the other 26 have sh3.exe's size) |
| functions nothing in the source references | **-870** | /OPT:REF drops four functions sh3.exe keeps: `??0CSensorsConfig` 0x519d00 (754 bytes: no global `CSensorsConfig` object exists in the source), `??0?$TVector@PAVCUnitGroup@@@@QAE@J@Z` 0x4bc3c0 (52), `?Clamp@@YAMMMM@Z` 0x4c0700 (45: Sensors.cpp calls it as `ClampValue`), `??2@YAPAXI@Z` 0x403de0 (19: Game.obj keeps `??_U@YAPAXI@Z` instead) |
| live code sh3.exe does not have | **+311** | PageComMain `??0CComCriticalSection@ATL` + `?Init@CComCriticalSection@ATL` (146), PageNetSession `?GetRowText@?$TListModel@PAUCNetPlayerInfo@@@@` (108), MapTools `??1CMapTool@@UAE@XZ` (38), Game `??_U` (19) |
| first definer (COMDAT selection, deterministic) | **-135** | an earlier object defines a COMDAT that sh3.exe takes from a later one (list below) |
| fold survivors | **-521** | copies kept or folded differently (next section); the link folds 521 bytes more than sh3.exe |
| not placed | -32 | `??_GCAction@SME@@UAEPAXI@Z` 0x516bb0 (AI_SM_Actions' range) |
| alignment | -162 | padding behind the above |

So the code of a link from source is within 908 bytes of sh3.exe's; nothing in `.text` is missing from the source except
the four unreferenced functions, and nothing large is surplus. The emission order inside the objects (placed functions against
their original addresses) is sh3.exe's in 120 objects; 33 objects have 156 order breaks in all (menucontrols 27, CrewAI 20,
Game 14, PageUboat 12, MisNet 10, Locations 10, scene 9; the per-object counts are in the checklist: this is fullcheck's order
test extended to the objects with DIFF functions).

**Names (the link's 221 unresolved externals).**
* **33 are another name of a function or global some object defines** (the ALIAS class, here with the object that uses the
  name): `GetTextWidth@MenuFontMetrics` (12 pages and menucontrols) / `ComputeLines@CFontBase@..PADG..` (MenuMovie,
  PageConsole, PageLayout, PageNetSync) / `??0MenuFont`, `Load@MenuFont` (menumanagers) for font.obj's `CFontBase` / `CFont`
  members; `CTerrainSampler` ctor / dtor / `Reseed` (MissionGenerator) for TerUtils' `CTerrainTiles`; `CreateCrewModel@CGameSim`
  (Game) for scene's `CreateFigure`; `HandleMessage@CCrewMsgHandler` (CrewAI) for `ExecuteCmd@SubCmd`;
  `??0CWeaponStations(SContactObject*)`, `Destroy@CTDC` (MisTargeting); `Distance@SContact` (gameinfo) and `FindNearestEx`
  (CrewAI, another signature) for MisContacts'; `CMsgZoneReached` ctor / `Set` (MisEvTrigObj) for MisNet's
  `CLocationReachedMsg`; `g_nAAGunFireAtWill` / `g_nDeckGunFireAtWill` (CrewAI) for MisSelection's `g_nSelFlakParam` /
  `g_nFireParam`; `GetObj..@CGameI` (PageGame, PageMuseum) for Game's free functions; `g_53b3ac` / `g_53b410` / `g_53bb44`
  (PageBarracks) for Game's `g_TypesCH` / `g_TypesRA` / `g_TypesUZO12`; `Prepare@CPage67K` / `ReloadCrew@CPage67K`
  (PageCampaign, PageSaveInGame) for PageBarracks' `ResetCrewState` / `ReloadOfficerFaces`; the `TNodeList` / `CChatLines` /
  `CReplayList` `Get` / `GetAt` / `Clear` / `Remove` family (PageUboat, PageNetSession, PageLoadCareer, PageLoadInMission);
  `GetSavePrompt` (PageNetSession), `??1SSaveDate` (PageSaveInGame, PageReplay): two of these point at a body sh3.exe folded
  with another function, i.e. a definition the source lacks rather than a rename. The full list with addresses is
  `unresolved.json` `alias` / `referenced_in`.
* **166 are names no object defines, at a known original address** (165 data, and `SetSecondsUntilReport@CUnitGroupRT`,
  which is the import thunk of SimData's `CUnitGroup::SetSecondsUntilReport` 0x4d6862). By the member whose range holds them:
  menucontrols 112 (the tail of G's `.data` / `.bss` the split gives to its last member: the globals of gameinfo's and the
  pages' `extern` declarations), MapGrid 27, NavMap 11, PageBarracks 8, Game 4 (`sAutoPointer` globals), Sensors 2
  (`g_fSensorLight` 0x631110, `g_fSensorDt` 0x631114), menubase 1. gameinfo.obj alone references 85 of them.
* **22 have no address** (only a non-MATCH function or data references them): Sensors' helpers `AddAngle`, `AspectAngle`,
  `ClampValue`, `GetSubSpeed`, `InAngleRange`, `InArc`, `RelativeBearing` (CSensorsCtl::Detect is DIFF; `ClampValue` is
  CrewAI's `Clamp` 0x4c0700, which is why that one is dropped), NavMap's `CMapView` `Draw` / `GetRange` / `Release`, MapTools'
  `CMapTool` `Cancel` / `IsBusy`, gameinfo's `CGameInfoStream` `ReadBytes` / `WriteString`, six globals of scene, one of
  PageBarracks, `s_MenuTypeNames_51dca8` (Game).
* **2 duplicate names:** `?WrapAngle@@YAMM@Z` (PeriscopeView's TU-local inline against NavMap's function) and
  `?IsEnemySide@@YA_NHH@Z` (MisFight against PageNetResults): different bodies, one of each pair needs another name.

**First definer (deterministic; each is a source item of the earlier object).** link takes a COMDAT from the first object that
defines it. sh3.exe has these in a later object's range, so the earlier object of ours must not emit them:

| function | sh3.exe keeps it in | ours defines it first in |
|---|---|---|
| `??_GMenuGroup@@UAEPAXI@Z` 0x48d590 | GroupComStatus | PageMessage |
| `??1CReplayList@@QAE@XZ` 0x4708c0 | PageReplay | PageLoadCareer |
| `TMisNetMsg<0x6f>` `GetObjectType` 0x4c4d60, `GetPhysicalDest` 0x4c5d00, `GetRole` 0x4c5e90 | MisNet | MisUnits |
| `?OnEvent@CGameEventListener@@UAE_NPAX@Z` 0x4e1a10 | gameinfo | PageEffects |
| `std::_Tree<..CLocation*..>::const_iterator::_Inc` 0x509710 | Terrain | NavMap |
| `?DeleteMe@CAction@SME@@UAEXXZ` 0x516ba0 | AI_SM_Actions' range | SoundSM |
| `?LoadConfig@InOutCmd@@UAEXPAVCIniFile@@@Z` 0x516bd0 | AI_SM_Actions' range | SubCmd |

The last two (with `??_GCAction@SME` 0x516bb0 and `??_GInOutCmd` 0x517570) say that `SME::CAction::DeleteMe` and
`InOutCmd::LoadConfig` are **not header inlines**: every earlier user of the classes (SoundSM, SubCmd, MisCmd, ..) would define
the COMDAT first. They are out-of-line definitions of an object in AI_SM_Actions' range (declared in the headers, defined once
there). This also removes the `SetFont` carve `$icf_516bd0` and the `??_E` races against `$icf_517570` as races: with one
out-of-line definition there is one live copy.

**ICF survivors: they do not follow from the object order, and they cannot be approached step by step.**
* The link has 143 fold groups. Against the reports (is the survivor at an address where sh3.exe keeps that code?):
  **50 ok, 48 keep another object's copy, 30 keep another copy of the same object, 14 undecided, 1 library group.** Of the 48,
  ours is the earlier object 21 times and the later one 27 times: sh3.exe's survivors are not "first in load order", nor
  "last".
* **The model is exact for this link.** `fullarray_icf.py --real-array` dumps the array link itself sorts (dbghook on the ICF
  qsort) and compares: **5,948 `.text` nodes + 33 `.text$x`, keys equal in order** (it needed three model rules icf_promote
  did not have for whole objects: piece C's objects come behind the CRT / ATL members; a COMDAT named only by a static symbol
  is every object's own node; a relocation to an external in a plain section compares by symbol, not by section). linkicf
  on that array forms 134 groups and its survivor is the link's in all 134; 8 groups of the link it does not form (adjustor
  thunks whose targets fold in the same pass, and Locations' `std::map` members with EH tables).
* **What the model says about the survivors:**
  - a blind choice among each group's live copies scores **45.0** "ok" groups; the link scores 44 (model) / 50 (map). The
    number of right survivors is at chance level: it carries no information about how close the array is;
  - `--orig-keys`: giving the 41 size-different DIFF functions sh3.exe's sizes (their nodes' keys) changes **1** group;
  - `--trials 40`: removing **one** discarded COMDAT anywhere changes the survivor of **78 of 134 groups** (median; 33..95),
    and the "ok" count wanders between 32 and 64.
* Reading: the survivor of every group is a function of all 5,948 keys in order, 1,767 of them sections /OPT:REF discards
  (inline functions, `??_G`, template members an object emits and nobody keeps), which leave no other trace in the image. So
  the 13 groups of the default build, the 46..60 wrong groups of fableC4's all-members links and the 78 here are the same
  measurement: **the set of survivors is a checksum of the node array, not a list of defects.** It will be right when every
  object's COMDAT list (live and dead, in emission order, with sh3.exe's sizes) is right, all groups at once, and not before;
  no intermediate count improves. What can be worked on is everything else on this page, which is deterministic: the DIFF
  functions' sizes, the emission order (fullcheck), the first-definer table, the surplus / missing live functions, and the
  discarded-COMDAT evidence the import table gives (PageComMain below).
* One group class is a structural difference, not a race: in Locations.obj the `insert`, `_Buynode` (two) and `_Insert`
  members of two of its `std::map<int, T*>` instantiations (CMineItem, CNetItem, CLocation) fold in the link, and sh3.exe
  keeps both copies of each (0x50c0c0 / 0x50d260, 0x50bb10 / 0x50cf80, 0x50bbc0 / 0x50d030, 0x50bc60 / 0x50d0d0; each MATCH
  by bytes). In sh3.exe the pairs were not equal for link when it compared them (their callees or EH tables differ, or
  became equal a pass later); the 38 missing `.text$x` bytes are the funclets that fold with them.

**The import table from the objects.** The link imports sh3.exe's 651 functions, the import directory order is equal,
**496 of 651 IAT slots differ**. The load sequence read from the log (745 elements) through the sort model gives the linked
IAT exactly (0 slots), so the difference is the sequence. Against the original's sequence (phantomfit's model, 730 elements:
651 imports, 61 phantoms, 18 null thunks; it sorts to sh3.exe's IAT, test_fullarray): **659 elements are in common order.**
* **Phantoms: 76 loaded, sh3.exe 61.** PageNetSession 55 (52 MSVCP71 + 3 `bad_cast`), atls' `realloc`, SoundSM's
  `GetNoParams` and PageComMain's `_resetstkoflw` / `wcscpy` / `wcslen` are the original's 61 less one; the two carriers of
  agents A / B are in. Wrong: **PageComMain.obj references 16 more** (KERNEL32 `MultiByteToWideChar`, `GetVersion`,
  `lstrcmpiA/W`, `lstrlenA/W`, .., 12; USER32 `CharLowerA/W`, `CharUpperA/W`) from discarded ATL inlines, and it is the first
  to reference `WideCharToMultiByte`, `InitializeCriticalSection`, `DeleteCriticalSection`, `malloc`, `free`,
  `_except_handler3`, which in sh3.exe atls.lib's own members reference first; its two live `CComCriticalSection` functions
  and its `.data` +68 / `.bss` +50 are the same finding: the TU instantiates ATL module / critical-section code (atlbase.h)
  that the original PageComMain.cpp did not. **Missing: the round-3 Kernel.dll phantom** of piece C (#724 of the sequence).
* **63 real imports are first referenced at another point, in 24 objects** (`iat.json` `moved`; the checklist names the
  objects): scene 12 and WaterObject 9 (Kernel.dll, order inside the object), Game 8 (Kernel.dll: `activeCamera`,
  `~sStdNameFinder`, `Init@Transform3D`, `sStdNameFinder` come late; and `Create@sRuntimeClass`, `FindSubObjectByID`,
  `SweepSubObjects@sAutoList`, `Message@sVirtual`, `IsKindOf@sAutoList`, `GetClassID@sAutoList`, `~sAutoList`, which sh3.exe's
  Game.obj inserts as one run (#446..#452: the slots of an `sAutoList`-derived class's vftable) are first referenced by
  MisConsole, CameraCmd, AI_SM_Actions, VoiceCmd, MisSelection and TerUtils in ours), PageComMain 6, SoundSM 5, MisNet 3,
  MisContacts 2, PageGame 2, and one each in MisUnits, MisEvTrigObj, CampaignRadioMessages, NavMap, PageShell, MenuUtils,
  MapGrid, Terrain, gameinfo, MisConsole, CameraCmd, CrewAI, menucontrols, MisTargeting, PageLoading, KeyCmd.
* **SoundSM.obj's StateMachine.dll order.** sh3.exe: `~CActionRegister`, `GetName@CGraphElem`, `SetName@CGraphElem`,
  *phantom*, `??0CGraphElem`, `??1CGraphElem`, `GetStringParam`, `Assign`, `??0CArgsParser`, `RegisterAction`,
  `??0CActionRegister`. Ours: `~CActionRegister`, `GetStringParam`, `Assign`, `??0CArgsParser`, `GetNoParams` (the carrier),
  `GetName`, `SetName`, `??0CGraphElem`, `??1CGraphElem`, `RegisterAction`, `??0CActionRegister`. The original's run reads as
  one class: a vftable whose first three slots are CGraphElem's `GetName`, `SetName` and a third import the image does not
  keep (`?DeleteMe@CGraphElem@SME@@UAEXXZ`, the placeholder the fit always used), then its constructor and destructor
  (`??0CGraphElem`, `??1CGraphElem`), all emitted in front of the first parser user. So the phantom's carrier is a class
  derived from `SME::CGraphElem` that does not override `DeleteMe` and whose vftable / ctor / dtor SoundSM.obj emits first,
  not a dead parser function: `GetExtMsgParamCount` gives the right count and the wrong order.
* **Old CRT names** (the import is loaded a round late through oldnames.lib; the layout's `OLDNAME_IMPORTS`): four objects
  reference the new name: PageShell `_stricmp`, SoundSM, NavMap and AI_SM_Actions `_strcmpi`. The source must call `stricmp` /
  `strcmpi`.
* In the model, dropping PageComMain's 16 alone leaves 459 slots; the IAT closes only with the reference order of the 24
  objects as well. The default hybrid build hides all of this (a blob's references are written in the original's order), so
  its 50 slots are only the three phantoms; **the import table is a per-object source property and this list is its to-do.**

**Source changes this pass derived (not applied: no C++ edits in this brief).**
1. **The `CSensorsConfig` global.** sh3.exe's piece C has one dynamic initializer, 0x51bd80 `b9 18 11 63 00 e9 <rel32>` =
   `mov ecx, offset 0x631118; jmp ??0CSensorsConfig` (`.CRT$XCU` 0x53b29c), i.e. a namespace-scope object of the class at
   0x631118. No TU defines it, so the constructor (754 bytes, MATCH) is unreferenced in a link from source. Probe (scratch
   copy of Sensors/SensorParams.cpp + one line at the end, the project's flags):

   ```cpp
   CSensorsConfig g_SensorsConfig;
   ```

   gives `_$E1` = `b9 <g_SensorsConfig> e9 <??0CSensorsConfig>` (10 bytes, sh3.exe's), a `.CRT$XCU` entry and 1 byte of
   `.bss`; the three functions are unchanged. `.bss` of piece C is 0x631110 `g_fSensorLight`, 0x631114 `g_fSensorDt`,
   0x631118 the object: both floats are only `extern "C"` declarations in Sensors.cpp (lines 77 / 78) and need definitions
   there (`float g_fSensorLight; float g_fSensorDt;`, C++ linkage). The object fits either TU (last of Sensors.obj's `.bss`
   or SensorParams.obj's only one). SensorParams is a default full member: if the line goes there, annotate `_$E1`
   (0x51bd80) so the layout's split moves `.text$yc` / `.CRT$XCU` / `.bss` 0x631118 to it, and re-run test_relink_sh3exe; in
   Sensors.cpp it changes nothing in the default build.
2. **Sensors.cpp** calls `ClampValue`, `AddAngle`, `InAngleRange`, `InArc`, `AspectAngle`, `RelativeBearing`, `GetSubSpeed`
   that no object defines: `ClampValue` is CrewAI's `Clamp(float, float, float)` 0x4c0700 (unreferenced otherwise); the others
   need their definers' names (the angle helpers of RadioReports / CrewAI, IsAngleBetween 0x490890 among them).
3. **PageComMain.cpp:** drop the ATL module / critical-section instantiation (no `CComCriticalSection` object or
   `CComModule`-style global; only the CString conversions): the object must not define `??0CComCriticalSection@ATL`,
   `?Init@CComCriticalSection@ATL` or reference the 12 KERNEL32 / 4 USER32 names above, and keeps `_resetstkoflw`, `wcscpy`,
   `wcslen`.
4. **SoundSM.cpp:** the StateMachine order above (a `CGraphElem`-derived class emitted first; `GetExtMsgParamCount` out),
   `strcmpi`, and `CAction::DeleteMe` not inline.
5. **InOutCmd / StateMachine headers:** `InOutCmd::LoadConfig`, `InOutCmd`'s deleting destructor and `SME::CAction::DeleteMe`
   declared in the header and defined once in the object of AI_SM_Actions' range.
6. The first-definer table, the two duplicate names, the 33 alias names (alias-decisions.md's rule: the definer's symbol),
   `stricmp` in PageShell, `strcmpi` in NavMap and AI_SM_Actions.
7. Data: the globals of the unowned ranges need a defining TU each (166 names; gameinfo's 85 first).

**Promotion.** None. Singles of the 11 newer candidates on today's objects (`run_members.py OUT <member>`): menubase 969,778
bytes (6 base groups + new `??_EMenuTimerController`), MisContacts +0x1000, MisCmd +0x1000, PeriscopeView 684,661 (6),
MenuMovie 852,799 (4), PageLayout 968,837 (6), PageFinal 1,067,199 (6), PageCaptainLog 1,074,814 (9 + new `Back`), Env 1,092,131 (7), PageFore 1,093,243 (6 + new `Back`), SubCmd 1,120,441 (4 + new `GetID@SubCmd`). All 511 subsets of the nine that link at the original size, in the compose model (`icf_compose_search.py 600 9`): no zero set, best 3 (PageFinal + PeriscopeView; PageCaptainLog + PageLayout + SubCmd + menubase). The set search of
fableC3 was not repeated: the sensitivity measured above (one node moves most groups) is the same statement as its 127,829
sets without a zero set. test_hybrid_build's bound: 962000 -> 970000 (973,757 measured).

**End-state checklist** (generated: `fullarray_report.py OUT` writes `checklist.md`; one row per object with a finding of its
own, from the `fa2` link). Reading of the cells: *non-MATCH fn* = DIFF functions of its report (and how many differ in size);
*order* = adjacent placed functions whose original addresses fall; *defines first ..* / *an earlier object defines ..* = the
first-definer table; *live code sh3.exe does not have here* / *nothing references* / *not placed* = the `.text` table;
*data* = the object's `.data` / `.bss` bytes less its original range (the ranges of objects that are not full members are
the layout's fit; below 8 bytes is alignment); *globals of its range defined by no object*; *calls by another name* = it
references alias names; *references N names no object defines* = it needs the filler's absolute symbols (a blob's exports
today); *imports* = `fullarray_iat.py`. Fold survivors are not listed per object (57 placements differ; see above). An
object without a row links whole as in sh3.exe up to the fold survivors.

| object | what differs from sh3.exe when it is linked whole |
|---|---|
| `G.SH3_Game` | 1 non-MATCH fn (1 of another size, +16 bytes); order: 14 breaks; live code sh3.exe does not have here: 1 fn, 19 bytes (`??_U@YAPAXI@Z`); nothing references: `??2@YAPAXI@Z`; data: .bss -128; 4 globals of its range defined by no object; calls by another name: 1 (`?CreateCrewModel@CGameSim@@QAEPAUsObject@@PAD00000`); references 7 names no object defines; imports: 8 first referenced at another point (`?activeCamera@sCamera@@2PAU1@A` ..) |
| `G.SH3_Pages_NetSettings` | data: .bss +128; references 1 names no object defines |
| `G.SH3_Pages_PageTorpedo` | 1 non-MATCH fn (1 of another size, -4 bytes); order: 3 breaks; references 5 names no object defines |
| `G.SH3_Pages_PageShell` | 1 non-MATCH fn; order: 1 breaks; references 8 names no object defines; imports: 1 first referenced at another point (`_stricmp`); new CRT name: __stricmp |
| `G.SH3_Pages_PageBarracks` | 9 non-MATCH fn (6 of another size, +425 bytes); data: .data -3840, .bss -311; 8 globals of its range defined by no object; calls by another name: 3 (`?g_53bb44@@3PAHA` ..); references 29 names no object defines |
| `G.SH3_Pages_PageMessage` | defines first what sh3.exe keeps elsewhere: `??_GMenuGroup@@UAEPAXI@Z` (GroupComStatus) |
| `G.SH3_Pages_CareerUtils` | 2 non-MATCH fn (2 of another size, -9 bytes); references 21 names no object defines |
| `G.SH3_Pages_CampaignUtils` | references 14 names no object defines |
| `G.SH3_Pages_MenuUtils` | imports: 1 first referenced at another point (`floor`) |
| `G.SH3_Pages_MenuMovie` | calls by another name: 2 (`?ComputeLines@CFontBase@@QAEHMMMMPADGMM@Z` ..) |
| `G.SH3_Pages_PageBackground` | data: .data -272 |
| `G.SH3_Pages_PageMain` | calls by another name: 1 (`?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z`); references 7 names no object defines |
| `G.SH3_Pages_PageGame` | 1 non-MATCH fn; order: 2 breaks; calls by another name: 2 (`?GetObj01000000_411190@CGameI@@QAEHXZ` ..); references 3 names no object defines; imports: 2 first referenced at another point (`?LoadCurrentSettings@GameplaySettings@@Q` ..) |
| `G.SH3_Pages_PageCareer` | references 3 names no object defines |
| `G.SH3_Pages_PageCareerMain` | calls by another name: 1 (`?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z`); references 9 names no object defines |
| `G.SH3_Pages_PageCareerNew` | calls by another name: 1 (`?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z`); references 4 names no object defines |
| `G.SH3_Pages_PageCareerMenu` | order: 1 breaks; references 9 names no object defines |
| `G.SH3_Pages_PageSettingsMenu` | calls by another name: 1 (`?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z`); references 2 names no object defines |
| `G.SH3_Pages_PageSetPlayerName` | calls by another name: 1 (`?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z`); references 3 names no object defines |
| `G.SH3_Pages_PageSettings` | calls by another name: 1 (`?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z`); references 2 names no object defines |
| `G.SH3_Pages_PageAudioSettings` | 1 non-MATCH fn (1 of another size, -8 bytes); order: 1 breaks; references 2 names no object defines |
| `G.SH3_Pages_PageSingleMission` | references 6 names no object defines |
| `G.SH3_Pages_PageFinal` | references 8 names no object defines |
| `G.SH3_Pages_PageFore` | calls by another name: 1 (`?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z`) |
| `G.SH3_Pages_PageUboat` | 3 non-MATCH fn (2 of another size, +12 bytes); order: 12 breaks; calls by another name: 2 (`?GetAt@?$TNodeList@UCUboatEquip@@@@QAEPAUCUboatEqu` ..); references 12 names no object defines |
| `G.SH3_Pages_PagePatrolHist` | references 5 names no object defines |
| `G.SH3_Pages_PageCareerHist` | references 4 names no object defines |
| `G.SH3_Pages_PageAwards` | references 4 names no object defines |
| `G.SH3_Pages_PageUboatAces` | references 4 names no object defines |
| `G.SH3_Pages_PageTransfer` | 2 non-MATCH fn (2 of another size, -18 bytes); order: 1 breaks; references 9 names no object defines |
| `G.SH3_Pages_PageNavalAcademy` | references 3 names no object defines |
| `G.SH3_Pages_PageMuseum` | data: .bss -8; calls by another name: 3 (`?GetObj01000000_411190@CGameI@@QAEHXZ` ..); references 4 names no object defines |
| `G.SH3_Pages_PageLoadCareer` | 2 non-MATCH fn (1 of another size, +60 bytes); order: 2 breaks; calls by another name: 1 (`?Remove@CReplayList@@QAEXH@Z`); references 10 names no object defines |
| `G.SH3_Pages_PageEffects` | 1 non-MATCH fn; order: 4 breaks; data: .data +16, .bss -168; .text$yc -48; .text$yd -16 |
| `G.SH3_Pages_PageCampaign` | calls by another name: 1 (`?Prepare@CPage67K@@QAEXXZ`); references 9 names no object defines |
| `G.SH3_Pages_PageAcademy` | references 11 names no object defines |
| `G.SH3_Pages_PageSaveInGame` | calls by another name: 2 (`?ReloadCrew@CPage67K@@QAEXXZ` ..); references 2 names no object defines |
| `G.SH3_Pages_PageReplay` | an earlier object defines: `??1CReplayList@@QAE@XZ` (PageLoadCareer); calls by another name: 1 (`??1SSaveDate@@QAE@XZ`); references 7 names no object defines |
| `G.SH3_Pages_PageLoadInMission` | calls by another name: 1 (`?Remove@CReplayList@@QAEXH@Z`); references 2 names no object defines |
| `G.SH3_Pages_PageVideosettings` | calls by another name: 1 (`?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z`); references 8 names no object defines |
| `G.SH3_Pages_PageSelMission` | calls by another name: 1 (`?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z`); references 2 names no object defines |
| `G.SH3_Pages_PageNavigationMap` | references 1 names no object defines |
| `G.SH3_Pages_PageInterior` | references 2 names no object defines |
| `G.SH3_Pages_PageCaptainLog` | references 1 names no object defines |
| `G.SH3_Pages_PageConsole` | calls by another name: 1 (`?ComputeLines@CFontBase@@QAEHMMMMPADGMM@Z`) |
| `G.SH3_Pages_PageLayout` | data: .data -88; calls by another name: 2 (`?ComputeLines@CFontBase@@QAEHMMMMPADGMM@Z` ..); references 3 names no object defines |
| `G.SH3_Pages_PageNetLobby` | order: 1 breaks; data: .data +85 |
| `G.SH3_Pages_PageNetSession` | order: 1 breaks; live code sh3.exe does not have here: 1 fn, 108 bytes (`?GetRowText@?$TListModel@PAUCNetPlayerInfo@@@@UAEPBDH@Z`); data: .data +108, .bss +8; calls by another name: 3 (`?Clear@CChatLines@@QAEXXZ` ..); references 4 names no object defines; imports: 3 discarded-code references sh3.exe does not have |
| `G.SH3_Pages_PageNetSync` | calls by another name: 1 (`?ComputeLines@CFontBase@@QAEHMMMMPADGMM@Z`) |
| `G.SH3_Pages_PageComMain` | live code sh3.exe does not have here: 2 fn, 146 bytes (`??0CComCriticalSection@ATL@@QAE@XZ` ..); data: .data +68, .bss +50; imports: 6 first referenced at another point (`malloc` ..); imports: 19 discarded-code references sh3.exe does not have |
| `G.SH3_Pages_PageComLobby` | data: .data +85 |
| `G.SH3_Pages_GroupComStatus` | an earlier object defines: `??_GMenuGroup@@UAEPAXI@Z` (PageMessage) |
| `G.SH3_Pages_PageNetResults` | data: .data +85 |
| `G.SH3_Pages_PageNetClassament` | data: .data +85 |
| `G.Menu_RadioReports` | 1 non-MATCH fn (1 of another size, +12 bytes); order: 3 breaks; references 1 names no object defines |
| `G.Menu_PageLoading` | references 5 names no object defines; imports: 1 first referenced at another point (`??1sCamera@@UAE@XZ`) |
| `G.Menu_SoundSM` | defines first what sh3.exe keeps elsewhere: `?DeleteMe@CAction@SME@@UAEXXZ` (Actions); data: .bss -8; references 1 names no object defines; imports: 5 first referenced at another point (`_strcmpi` ..); imports: 1 discarded-code references sh3.exe does not have; new CRT name: __strcmpi |
| `G.Menu_MapGrid` | 1 non-MATCH fn; order: 1 breaks; data: .data -88, .bss -32; 27 globals of its range defined by no object; references 27 names no object defines; imports: 1 first referenced at another point (`_itoa`) |
| `G.Menu_NavMap` | 3 non-MATCH fn (1 of another size, -19 bytes); order: 2 breaks; data: .bss -328; 11 globals of its range defined by no object; references 14 names no object defines; imports: 1 first referenced at another point (`??1CDrawing@@QAE@XZ`); new CRT name: __strcmpi |
| `G.Menu_MapTools` | 2 non-MATCH fn (1 of another size, +5 bytes); order: 6 breaks; live code sh3.exe does not have here: 1 fn, 38 bytes (`??1CMapTool@@UAE@XZ`); references 3 names no object defines |
| `G.Menu_Menu` | 1 non-MATCH fn; references 1 names no object defines |
| `G.Menu_ListModelCtl` | 1 non-MATCH fn; order: 2 breaks |
| `G.Menu_PeriscopeView` | redefines a name of an earlier object (LNK2005) |
| `G.Mission_MisContacts` | imports: 2 first referenced at another point (`?SetNil@SIDNet@MsgNet@@QAEXXZ` ..) |
| `G.Mission_MisTargeting` | calls by another name: 2 (`??0CWeaponStations@@QAE@PAUSContactObject@@@Z` ..); imports: 1 first referenced at another point (`?VectorInverseTransform@@YAXAAY02MAAUTra`) |
| `G.Mission_MisEvTrigObj` | calls by another name: 2 (`?Set@CMsgZoneReached@@QAEXHUSIDNet@MsgNet@@@Z` ..); imports: 1 first referenced at another point (`?FindMapZoneByName@CMission@@QAEPAVCMapZ`) |
| `G.Mission_MisUnitsConfig` | 1 non-MATCH fn (1 of another size, -2 bytes) |
| `G.Mission_MisUnits` | imports: 1 first referenced at another point (`?Clear@CMissionEngine@@QAEXXZ`) |
| `G.Mission_MissionGenerator` | 2 non-MATCH fn (2 of another size, +48 bytes); order: 4 breaks; nothing references: `??0?$TVector@PAVCUnitGroup@@@@QAE@J@Z`; calls by another name: 3 (`??1CTerrainSampler@@QAE@XZ` ..) |
| `G.Mission_MisFight` | 1 non-MATCH fn (1 of another size, +13 bytes); redefines a name of an earlier object (LNK2005) |
| `G.Mission_CrewAI` | 1 non-MATCH fn; order: 20 breaks; nothing references: `?Clamp@@YAMMMM@Z`; calls by another name: 4 (`?HandleMessage@CCrewMsgHandler@@QAEXIHHH@Z` ..); imports: 1 first referenced at another point (`?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ`) |
| `G.Mission_MisNet` | order: 10 breaks; an earlier object defines: `?GetObjectType@?$TMisNetMsg@$0GP@@@UAEGXZ` (MisUnits), `?GetPhysicalDest@?$TNetMessage@V?$TMisNetMsg@$0GP@@@$06@@UAE` (MisUnits), `?GetRole@?$TNetMessage@V?$TMisNetMsg@$0GP@@@$06@@UAEGXZ` (MisUnits); original code without a report: 1 bytes; data: .data -8; references 1 names no object defines; imports: 3 first referenced at another point (`?Register@IObjectCreator@MsgNet@@SA_NPAV` ..) |
| `G.Mission_CampaignRadioMessages` | 1 non-MATCH fn (1 of another size, -65 bytes); order: 2 breaks; data: .bss -17; imports: 1 first referenced at another point (`?GetAverageUnitsNo@CRandomUnitGroup@@QAE`) |
| `G.Mission_MisConsole` | imports: 1 first referenced at another point (`?Create@sRuntimeClass@@SAPAUsRuntimeInst`) |
| `G.menubase_menumanagers` | 1 non-MATCH fn (1 of another size, -1 bytes); calls by another name: 2 (`?Load@MenuFont@@QAE_NXZ` ..) |
| `G.menubase_menubase` | 1 globals of its range defined by no object |
| `G.menubase_menucontrols` | 3 non-MATCH fn (3 of another size, +10 bytes); order: 27 breaks; data: .data -18976, .bss -620404; 112 globals of its range defined by no object; calls by another name: 1 (`?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z`); references 1 names no object defines; imports: 1 first referenced at another point (`?IsKindOf@sRefTarget@@UAE_NI@Z`) |
| `A.game_scene` | 1 non-MATCH fn (1 of another size, -16 bytes); order: 9 breaks; data: .bss +341; references 17 names no object defines; imports: 12 first referenced at another point (`?IsKindOf@sRenderController@@UAE_NI@Z` ..) |
| `A.game_gameinfo` | 4 non-MATCH fn (4 of another size, +182 bytes); order: 2 breaks; an earlier object defines: `?OnEvent@CGameEventListener@@UAE_NPAX@Z` (PageEffects); calls by another name: 1 (`?Distance@SContact@@QAEMPAX@Z`); references 85 names no object defines; imports: 1 first referenced at another point (`?FindByID@sRuntimeInstance@@QAEPAU1@IIE@`) |
| `A.game_GameInfoSensor` | order: 1 breaks |
| `A.game_WaterObject` | 1 non-MATCH fn (1 of another size, -23 bytes); order: 1 breaks; imports: 9 first referenced at another point (`??0sGeometry@@QAE@PAPAUsRuntimeInstance@` ..) |
| `A.game_SunHalo` | 1 non-MATCH fn; order: 1 breaks |
| `A.game_Sea` | 4 non-MATCH fn (1 of another size, -2 bytes) |
| `A.game_TerrainMaps` | 1 non-MATCH fn (1 of another size, -30 bytes); data: .bss -32 |
| `A.game_TerUtils` | 1 non-MATCH fn (1 of another size, -133 bytes); order: 1 breaks |
| `A.game_Terrain` | 1 non-MATCH fn; order: 3 breaks; an earlier object defines: `?_Inc@const_iterator@?$_Tree@V?$_Tmap_traits@HPAUCLocation@@` (NavMap); data: .data -36; references 1 names no object defines; imports: 1 first referenced at another point (`memmove`) |
| `A.game_Locations` | 2 non-MATCH fn (2 of another size, -1 bytes); order: 10 breaks; data: .data +116; .text$x -38 |
| `A.game_font` | 2 non-MATCH fn (1 of another size, +3 bytes); order: 2 breaks |
| `B.sh3commands_InOutCmd_CameraCmd` | imports: 1 first referenced at another point (`?FindSubObjectByID@sRuntimeInstance@@QAE`) |
| `B.sh3commands_InOutCmd_VoiceCmd` | data: .data -8 |
| `B.sh3commands_InOutCmd_KeyCmd` | data: .bss +16; imports: 1 first referenced at another point (`?GetClassID@sController@@UAEIXZ`) |
| `B.sh3commands_InOutCmd_AI_SM_Actions` | 1 non-MATCH fn; order: 3 breaks; an earlier object defines: `?DeleteMe@CAction@SME@@UAEXXZ` (SoundSM), `?LoadConfig@InOutCmd@@UAEXPAVCIniFile@@@Z` (SubCmd); not placed: `??_GCAction@SME@@UAEPAXI@Z`; data: .bss -15; new CRT name: __strcmpi |
| `C.Sensors_Sensors` | 1 non-MATCH fn (1 of another size, +47 bytes); order: 3 breaks; data: .bss -12; 2 globals of its range defined by no object; .text$yc -16; references 13 names no object defines |
| `C.Sensors_SensorParams` | nothing references: `??0CSensorsConfig@@QAE@XZ` |

No finding of its own (59): `E.input`, `E.Main`, `E.Timer`, `E.Window`, `G.SH3_Pages_PageEventCamera`, `G.SH3_Pages_PageGameplaySettings`, `G.SH3_Pages_PageLogs`, `G.SH3_Pages_PagePersFiles`, `G.SH3_Pages_PageCredits`, `G.SH3_Pages_PageUboatUpgr`, `G.SH3_Pages_PageIngameOptions`, `G.SH3_Pages_PageHelp`, `G.SH3_Pages_PeriscopeState`, `G.SH3_Pages_PageAttackMap`, `G.SH3_Pages_PageExterior`, `G.SH3_Pages_PageAttackPeriscope`, `G.SH3_Pages_PageObsPeriscope`, `G.SH3_Pages_PageUZO`, `G.SH3_Pages_PageBinocular`, `G.SH3_Pages_PageMissionOrder`, `G.SH3_Pages_PageRadioMessages`, `G.SH3_Pages_PageDeckgun`, `G.SH3_Pages_Page37mmGun`, `G.SH3_Pages_Page20mmGun`, `G.SH3_Pages_PageRecognitionManual`, `G.SH3_Pages_PageGuiEventCamera`, `G.SH3_Pages_PageTDC`, `G.SH3_Pages_PageGuiReplay`, `G.SH3_Pages_PageStatus`, `G.SH3_Pages_PageNetMain`, `G.SH3_Pages_PageNetFinal`, `G.SH3_Pages_PageSpectator`, `G.SH3_Pages_PageNetLogin`, `G.SH3_Pages_PageNetSessionSettings`, `G.SH3_Pages_PageNetGameSettings`, `G.SH3_Pages_PageNetMissionSettings`, `G.Menu_SaveMsgs`, `G.Menu_MenuCtlFactory`, `G.Menu_Gui_Dials`, `G.Menu_UnitPicker`, `G.Menu_PeriscopePage`, `G.Menu_GunSight`, `G.Menu_GunSightNames`, `G.Menu_TerrainPal`, `G.Mission_PlatformsInfo`, `G.Mission_MisTDC`, `G.Mission_Logging`, `G.Mission_UnitUtils`, `G.Mission_MisSelection`, `G.Mission_ContactSettings`, `G.Mission_MisUnitsDestroyed`, `G.Mission_SM_Mission`, `A.game_ConfigureMan`, `A.game_Env`, `B.sh3commands_SH3Commands`, `B.sh3commands_InOutCmd_MenuCmd`, `B.sh3commands_InOutCmd_SubCmd`, `B.sh3commands_InOutCmd_MisCmd`, `B.sh3commands_InOutCmd_SoundCmd`

**After agent S1's round (same day, not in the `fa2` objects).** MisEvTrigObj.cpp, MisUnitsConfig.cpp and MisUnits.cpp include
MisContacts.h: each object gains the one plain `.rdata` -1000.0f sh3.exe has at 0x529e68 / 0x52a034 / 0x52a0c8 (functions
unchanged). The other five lone -1000.0f owners are open: MissionGenerator 0x52a340, ContactSettings 0x52a758, CrewAI
0x52a948, MisNet 0x52ab7c (there the include reorders the `TMisNetMsg` `??_E` thunks), MisConsole 0x52c5a0. ALIAS 0x4b7e20
is gone (PageLayout has `CLogbook m_list` and calls `GetEntry`: the `Get@CCrewListL` row of the alias list above no longer
applies). PageCareerMenu is all MATCH and fails fullcheck on order (one break, 0x451180). After agent X2's round Menu/Menu.cpp
(9/9) and Mission/SM_Mission.cpp (5/5) pass fullcheck (111 OK). Their singles on the final objects: **Menu 717,915 bytes,
2 flips (Draw, ActionNL)**, the fewest of any candidate so far; SM_Mission 1,105,265 (7 + new `??_ECIsContactTarget`); both
together +0x1000 (9 + new `??_ECAction@SME`). Not promotable.

## Handover (2026-11-15, fableX1: menubase links as a full member, MisContacts' two plain consts in the source; no promotion)

**State.** Default build (test_relink_sh3exe on fresh private objects): **951 bytes** (the 50 IAT slots), size equal, 37 full
members, all 13 fold groups original. From source unchanged: 967,813 of 1,163,146 `.text` bytes (83.21%). fullcheck on fresh
private objects: **109 OK** (MisNet is the only failing row). test_hybrid_build's bound stays 962000.

* **Mission/MisContacts.h / .cpp (applied; fableB8's probe).** `const float kContactUnknown = -1000.0f;` on the blank line in
  front of `ContactSample` (no line added), the constructor's two stores through it; `const float kContactTimerStep = 7.13f;`
  behind `g_ContactFlagNames` on MisContacts.cpp line 211, `m_fTimer += kContactTimerStep;`. The caveat of fableB8's note
  (every TU compiling the contact constructor gets a plain -1000.0f) is what sh3.exe shows: an A/B compile of all 160 TUs
  (baseline tree against variant tree, section lists compared) changes three objects and nothing else:
  MisContacts.obj `.rdata` head `[-1000.0f, 7.13f]` (8 bytes plain; `__real@40e428f6` gone) = 0x529c78..0x529c7f,
  MisTargeting.obj a plain -1000.0f in front of `__real@7f7fffff` = 0x529e40 (the item TU_MAP called unreferenced),
  SM_Mission.obj a plain -1000.0f in front of `??_7CAction@SME` = 0x52c6c4. Functions: 49/49, 23/23, 4/5 as before.
  **Lead:** sh3.exe has the same lone -1000.0f at 0x529e68, 0x52a034, 0x52a0c8, 0x52a340, 0x52a758, 0x52a948, 0x52ab7c and
  0x52c5a0, each at an object boundary of Mission/: those objects included MisContacts.h (ours keep local copies of the
  contact structs in ContactSettings / CrewAI / MisFight and others); including the header there puts the item into their
  `.rdata` head. MisContacts' `.rdata` starts at 0x529c78 (Mission/TU_MAP.md row updated).
* **`run_members.py OUT G.menubase_menubase` links** (size equal). Two layout fixes in re/layouts/sh3exe.py:
  1. `.text$yd` G/A boundary 0x51ccc0 (was 0x51cce0): 0x51ccc0 / 0x51ccd0 are the atexit destructors of two function
     statics of scene.cpp (0x566648, DrawMuseum's `s_overlay` 0x5667e0), referenced by scene's code only; in G's range they
     went to the menubase blob and a full menubase.obj left scene's reference (`_$E2`) unresolved.
  2. `DATA_OWNER_RANGES` (new, beside `DATA_OWNERS`): the three menubase objects' plain `.bss` by their section sizes:
     menumanagers.obj 0x1320 bytes = 0x564d38..0x566058 (from g_MenuOverControl 0x565540 on only menucontrols / menubase code
     reads it, which had started menucontrols' range there), menubase.obj 0x13c = g_MenuStrings 0x566058..0x566194,
     menucontrols.obj 0x18 from 0x566194. This removes the LNK2005.
  Default with both: 951 bytes, 13 groups original (run_members on a private layout copy, then test_relink_sh3exe).
* **The trial is not a promotion: 969,778 bytes off.** menubase.obj's `??_EMenuTimerController` is selected over
  `$icf_517570` (AI_SM_Actions' range, the survivor in sh3.exe), the image shrinks by that function and six base groups flip
  (SetFont, GetFont, Action, RefreshSM, GetClassID, IsKindOf). It is the ICF survivor question of the earlier handovers, not
  a layout or source item of menubase.
* **Singles of the other new candidates** (each `run_members.py OUT <member>`, fresh objects, private layout copy): none
  at 951, all without link errors, all with flipped fold groups: MisContacts size +4096 (new groups `TObjectCreator<..>::
  GetType`, `sUnitContact::GetPhysicalDest`), PeriscopeView 684,661, Env 1,092,131, MisCmd size +4096 (`??_EMisCmd`),
  SubCmd 1,120,442, MenuMovie 852,800, PageFinal 1,067,199, PageLayout 968,837, PageFore 1,093,243, PageCaptainLog
  1,074,814. The tool itself is sound: the same run with an already default member as the extra (GunSight) gives 951 bytes with 13 groups.

## Handover (2026-11-15, fableB8: menubase.obj in sh3.exe's order, the 8 `.rdata` bytes behind PeriscopeView are MisContacts')

**State.** Default build (test_relink_sh3exe on fresh private objects): **951 bytes** (the 50 IAT slots), size equal, 37 full
members. From source: **967,813 of 1,163,146 `.text` bytes (83.21%)** (965,009 spliced, 98,066 in full members). fullcheck on fresh
private objects: **109 OK**, `G.menubase_menubase` among them (order ok, object span 0x4ccd0f for 0x4ccd10); MisNet is the only
failing row. test_hybrid_build's bound stays 962000.

* **menubase.obj (0x4caf10..0x4ccd10) is emitted in sh3.exe's order** (source: menubase/menubase.cpp + the `MENUBASE_CPP` guards
  of menubase.h; cl-emission-order.md "Reading an end phase back: menubase.cpp", codegen-recipes item 174). All 43 functions MATCH
  as before; `.data` is the range's 0x18 bytes (g_MenuInputFree, g_MenuEaseKeys), `.bss` g_MenuStrings. Extra COMDATs the object
  carries and /OPT:REF drops: `??1MenuTexName@@UAE@XZ` (out of line, inlined into `??_G`), `?ReleaseMat@MenuMaterials@@QAEXH@Z`,
  `??$ClampMin@H@@YAXAAHH@Z`, `??$SafeDelete@UsController@@@@YAXPAUsController@@@Z`, `??$SafeDelete@VMenuItem@@@@YAXPAVMenuItem@@@Z`
  (and, as before, the inline helpers SetVec3 / ClearVec3 / AddVec3).
* **A trial promotion (`run_members.py OUT G.menubase_menubase`) does not link yet; two layout items, not source items:**
  1. `LNK2005: ?g_MenuStrings@@3VCMenuStrings@@A already defined in G.menubase_menubase.obj`, from the menucontrols blob: the
     piece's `.bss` at 0x566058 is menubase.obj's (its only `.bss`), the hybrid blob of menucontrols defines the name as well.
  2. `LNK2019: unresolved external _$E2 referenced in CGameSim::DrawMuseum` (A.game_scene): scene's reference to its own atexit
     thunk is carried by the name `_$E2`, which the menubase blob defined (its report binds `_$E2` to 0x51ccb0); with menubase
     full the name is a static of the object.
* **PeriscopeView's `.rdata`: complete as it is; its range ends at 0x529c78.** The object's plain section is one 76-byte run =
  sh3.exe's 0x529be4..0x529c2f ("-", 5.0f, two `{r, g, b, a}` float colours 0x529bec / 0x529bfc (not vftables), the bearing
  table, -1e10f); its literal COMDATs follow up to 9000.0f 0x529c70 / 1e-4f 0x529c74. **0x529c78 (-1000.0f) and 0x529c7c (7.13f)
  are MisContacts.obj's plain `.rdata`**, no third object and no discarded function:
  - -1000.0f is the immediate at 0x4b2d43 / 0x4b33d6, inside MisContacts' own range (the contact constructor of MisContacts.h:
    `m_fRange = m_fSpeed = -1000.0f`); a `const float` that code only stores keeps an unreferenced plain copy.
  - 7.13f is read by `CContactsManager::Action` (`fadd [0x529c7c]`) as the plain const itself.
  - cl creates an object's plain sections newest symbol first: the plain `.rdata` precedes the table's `.data` and its literals
    when a plain const is defined behind the table (synthetic TUs k2 / k4 / k5 / k6: const first = `.data`, strings, plain;
    const last = plain, `.data`, strings; a function-local static table puts its strings at the function).
  - Probe copy of Mission/MisContacts.h + .cpp (not applied, Mission/ was not this pass's scope): `const float kContactUnknown =
    -1000.0f;` in front of the contact struct, the constructor's two stores spelled with it; `const float kContactTimerStep =
    7.13f;` behind `g_ContactFlagNames`' initializer on line 211, `m_fTimer += kContactTimerStep;`. Result: 49/49 MATCH, object
    sections `.rdata` [-1000.0f, 7.13f] (8 bytes plain), `.data` 60, then "M", "D", "W", "H", "S", "R", "V" = sh3.exe's
    0x529c78..0x529c93 with "M" / "V" as earlier objects' copies. The const in MisContacts.h adds a line in front of line 58
    (check the header's `__LINE__` users) and gives every TU that compiles the contact constructor a plain -1000.0f: if another
    member shows none, define both consts in MisContacts.cpp and keep the header's literal (then only 7.13f is explained by a
    const; the -1000.0f needs a store in MisContacts.cpp itself).
  - What it changes in the layout: MisContacts' `.rdata` starts at 0x529c78 (Mission/TU_MAP.md says 0x529c80), and the
    "first-definer carve for the 7.13f" of fableC2 should not be needed (not linked in this pass).
* **A shared header and the Pages PCH.** Any change of menubase.h's token stream moves heap ties in /Yu pages
  (`CPageVideosettings::Message` 4 bytes; `MenuStr`'s position in PagePatrolHist, a full member; thunk positions in PageBarracks /
  PageTorpedo). Method that showed it: the same compile of all 160 TUs in a variant tree and a baseline tree, comparing statuses,
  `emission_out_of_order` and the objects' section lists (scratch allprobe.py / cmpab.py; the recheck alone would have shown only
  the status flip).

## Handover (2026-11-15, fableB7: the two cross-object items of fableC6 applied)

**State.** Default build (test_relink_sh3exe on fresh private objects): **951 bytes** (the 50 IAT slots), size equal, 37 full
members. From source: **967,301 of 1,163,146 `.text` bytes (83.16%)** (964,497 spliced, 98,066 in full members). fullcheck on
those objects: **108 OK**; MisNet and menubase fail on order as before. test_hybrid_build's bound stays 962000.

* **`IsAngleBetween` 0x490890:** Menu/RadioReports.cpp defines it `inline` (one word, fableC6's probe). RadioReports.obj and
  CrewAI.obj both carry a pick-any COMDAT; the LNK2005 of a link with both as whole objects is gone. 31/32, order unchanged.
* **CLogbook / CMisLog / CNetLogFile (0x4b7a50) are one class.** Mission/Logging.h's `CLogbook` has the inline constructor and
  the non-virtual destructor, MisNet.h (`#include "Logging.h"`) and MisUnitsConfig.h declare typedefs. The two views
  (game/gameinfo_decls.h, SH3/GameShared.h) stay: no TU sees a view together with Logging.h (fableC6's blocker was a misreading of
  the include graph), and a view links as long as its names are the definer's. gameinfo_decls.h's view had `virtual bool
  Load(char *, bool)` / `bool Save(char *)`, so gameinfo.obj's `??_7CLogbook@@6B@` asked for `?Load@CLogbook@@UAE_NPAD_N@Z`: it
  takes Logging.cpp's signatures now. GameShared.h's view already had them. Objects after the change: gameinfo.obj and
  MisUnits.obj emit `??0CLogbook` (20 bytes), `??1CLogbook` (38), `??_7CLogbook@@6B@` (8 bytes: `?Load@CLogbook@@UAEXPBD_N@Z`,
  `?Save@CLogbook@@UAEXPBD@Z`) and reference `?Clear@CLogbook@@QAEXXZ`; MisUnits.obj no longer has `??_GCMisLog`, a virtual
  `??1CMisLog` or the 4-byte vftable. Private recheck over all TUs: no function changes status. progress.py ALIAS 115 -> 114.
  Open from the same family: 0x4b7e20 (`CCrewListL::Get` in PageLayout.cpp against `CLogbook::GetEntry`, agent A's file).

## Handover (2026-11-15, fableC6: IsAngleBetween measured in a two-object link, CLogbook as one class measured on probe copies, UpdateAirStrikes closer)

**State.**
* Default build (`run_members.py OUT -` on fresh private objects, after this pass's and agents A / B's source changes): **951
  bytes** (the 50 IAT slots), size equal, 13 fold groups all original, no new group; full members **37** (unchanged).
* From source (hybrid_coverage.json of that link): **965,723 of 1,163,146 `.text` bytes (83.03%)** (962,919 spliced, 98,066 in
  full members); fableC5: 961,360 = 82.65%. test_hybrid_build's bound 958000 -> 962000. progress.py TOTAL 3896 / 3966, 965,205
  bytes, 115 ALIAS.
* fullcheck on those objects: **107 OK**; MisNet and menubase fail on order as before, MenuMovie (all MATCH since agent A's
  round) fails on order as well.

**`IsAngleBetween` 0x490890: the link test (fableC5's open item).** `link` 7.10 on the two fresh objects alone (`/DLL /NOENTRY
/FORCE:UNRESOLVED`): RadioReports.obj (plain definition) + CrewAI.obj (inline COMDAT) -> **LNK2005 in both orders**. With the
word `inline` in front of the definition in a probe copy of Menu/RadioReports.cpp (`inline bool IsAngleBetween(float a, float
from, float to)`, line 173):
* every function of RadioReports.obj keeps its bytes and relocation targets, the emission order is unchanged; the only difference in the object is the COMDAT selection of that
  one section (1 NODUPLICATES -> 2 ANY);
* the two objects link, and the linker keeps the copy of the first object on the command line (`/OPT:NOREF` map: out.obj's
  with RadioReports first, CrewAI.obj's the other way round), i.e. RadioReports' in sh3.exe's order.
So the change agent B has to make is that one word (or the same definition moved to a header both include: tidier, not needed
for the link). The `extern` declarations in ContactSettings.cpp, MisFight.cpp and SM_Mission.cpp can stay; they resolve to
the COMDAT.

**One class for the four logs (CLogbook / CMisLog / CNetLogFile, 0x4b7a50): works on probe copies, blocked by two headers of
other scopes.** Probe (header copies beside TU copies, nothing in the tree): Logging.h's `CLogbook` gets the inline
`CLogbook() { m_pFirst = 0; m_nCount = 0; _8 = 0; }` and `~CLogbook() { while (m_pFirst) delete m_pFirst; }` (not virtual),
MisNet.h includes Logging.h and has `typedef CLogbook CNetLogFile;`, MisUnitsConfig.h has `typedef CLogbook CMisLog;`.
MisUnits.cpp, MisNet.cpp and Logging.cpp: no function changes a byte; the relocations of `CMisUnitsConfig`'s constructor /
destructor / Reset and of `CMissLogicSaveMsg::OnReceive` go to `??_7CLogbook@@6B@` and `?Clear@CLogbook@@QAEXXZ`.
MisUnits.obj today carries artefacts of the view that a full member would put into the image: `??_GCMisLog@@UAEPAXI@Z` (59
bytes, no such function in sh3.exe), `??1CMisLog@@UAE@XZ` as a virtual destructor and a 4-byte vftable; with the real class
it emits `??_7CLogbook@@6B@` with the two slots `?Load@CLogbook@@UAEXPBD_N@Z`, `?Save@CLogbook@@UAEXPBD@Z` (sh3.exe's
0x5237a4), `??0CLogbook` (20 bytes) and a plain `??1CLogbook` (38 bytes). Not applied: MisNet.h / MisUnitsConfig.h are
included by game/gameinfo_decls.h and SH3/GameShared.h, which define their own `class CLogbook` (and CLogText); with
Logging.h pulled in they see two definitions. Order of work for the coordinator: (1) agents B / A replace those two view
definitions by `#include "../Mission/Logging.h"` (their callers of Clear / GetEntry / AddEntry then use the definer's
names: 0x4b7e20 `CCrewListL::Get` is the same question), (2) the three header edits above, (3) recheck over all TUs.

**Not done this pass.** 0x4b6f80 (`~CTargetPtr` / `CTDC::Destroy`), MisNet's emission order, member promotion (the set search
is exhausted on this base, fableC3).

## Handover (2026-11-15, fableC5: EvaluateTarget from source, the two IAT carriers in the tree measured, a header inline that two objects must share)

**State.**
* Default build (test_relink_sh3exe on fresh private objects, after this pass's and agents A / B's source changes): **951 bytes**
  (819 `.text` operand bytes + 132 `.rdata`: the 50 IAT slots, 66 IAT bytes), 13 fold groups all original
  (test_icf_survivors_without_fitted_nodes, test_type_helper_fold_groups pass), full members **37** (unchanged).
* From source (hybrid_coverage.json of that link): **961,360 of 1,163,146 `.text` bytes (82.65%)** (958,556 spliced, 98,066 in
  full members); fableC4: 951,773 = 81.83%. test_hybrid_build's bound 949000 -> 958000. progress.py TOTAL 3893 / 3966, 960,842
  bytes.
* fullcheck on those objects: **107 OK**; MisNet and menubase fail on order as before. PageComMain (55 fn) and SoundSM (16 fn)
  are OK with their dead import carriers in.

**The IAT carriers are in the source (agents A / B): what the links say.** `CM_NameLenW` (PageComMain.cpp, `__imp__wcslen`) and
`GetExtMsgParamCount` (SoundSM.cpp, StateMachine.dll `GetNoParams`) are in the tree.
* The default 37-member build does not change: neither object is a full member, a blob member's imports come from the layout's
  phantom model, so the 50 slots stay (951 bytes exactly as before, groups intact).
* `run_members.py OUT G.SH3_Pages_PageComMain,G.Menu_SoundSM` (both whole, 39 members): **size +0x1000, 6 of the 13 base groups
  flip** (SetFont, GetFont, Action, Refresh478, RefreshSM, IsKindOf) and one new group keeps another copy
  (`??_GCHasExtMsgAction` against `??_GCAction@SME` .. inside SoundSM.obj). That is fableC3's race again (two more node sets,
  every group re-run), not a property of the carriers: the IAT cannot be read off an image whose size differs. The two
  carriers can only be confirmed in a link that already has the fold result, i.e. together with the third phantom (Kernel.dll
  in Sensors.obj) and the node array of the other objects.

**New cross-object fact: `IsAngleBetween` 0x490890 is a header `inline` (codegen-recipes item 167).** EvaluateTarget only
compiles to sh3.exe's bytes when the TU has seen the body of IsAngleBetween (c2 then knows the call writes no memory).
CrewAI.cpp now carries `inline bool __cdecl IsAngleBetween(..) {..}`; its object has a COMDAT `?IsAngleBetween@@YA_NMMM@Z`
(pick-any). Menu/RadioReports.cpp (agent B's file, the address's owner in the layout) still defines the function as a plain
external. Consequences for the link level:
* hybrid / blob links are unaffected (CrewAI is spliced per function; the test passes);
* a link with **both** CrewAI.obj and RadioReports.obj as whole objects needs one definition kind: move the inline definition
  to a shared header (included by RadioReports.cpp, CrewAI.cpp, MisFight.cpp, ContactSettings.cpp, SM_Mission.cpp) and annotate
  it once in RadioReports.cpp, the first object in link order that references it (the pattern of `IsWarshipOrSubClass`
  0x490900 there). RadioReports' own callers then see an inline COMDAT callee, which changes their register assumptions (item
  39): agent B has to re-run that TU before the header moves.
* the same holds for every helper promoted this way later (candidates listed in diff_classes.md, fableC5).

**Not done this pass.** The alias leftovers (0x4b6f80 `~CTargetPtr` / `CTDC::Destroy`; CLogbook / CMisLog / CNetLogFile as one
class, 0x4b7a50 / 0x4b7e20; 0x471420): untouched, alias-decisions.md stands. MisNet's emission order: untouched (needs in-place
scanning). No member promotion was tried: the set search is exhausted on this base (fableC3) and the two-carrier run above shows
the same race.

## Handover (2026-11-15, fableC4: every fullcheck-OK TU linked as a full member at once, the cross-TU names it needs, the IAT carriers as source)

**State.**
* Default build (`run_members.py` default, fresh private objects, after this pass's source changes): **951 bytes** (the 50 IAT
  slots), 13 fold groups all original; full members **37** (unchanged).
* From source (hybrid_coverage.json of that link): **951,773 of 1,163,146 `.text` bytes (81.83%)** (948,969 spliced, 98,066 in
  full members); fableC3: 949,546 = 81.64%. test_hybrid_build's bound 942000 -> 949000.
* fullcheck: **107 OK** on fresh private objects (+ PageLayout, PageFore from agent A); MisNet and menubase fail on order as before.

**The bounding experiment: all fullcheck-OK TUs as full members in one link** (`run_members.py OUT <the OK non-members>`, private
objects; the default build is untouched).

| run | full members | result |
|---|---|---|
| all 107 OK (37 + 70) | 107 | **LNK1120, 13 unresolved externals**: every one is an ALIAS of progress.py, one function under two names in two TUs (list below) |
| the same without the 5 definers of those names (Logging, MisTDC, MisUnits, MisTargeting, PageLoadInMission) | 102 | links, **size +0x1000**: `.text` +304, `.rdata` +168, `.data` -256; 74 fold groups: of the 13 base groups 7 hold and **6 flip** (SetFont, GetFont, Refresh48f, Refresh478, RefreshSM, MUList), **40 of the 61 new groups** keep a copy sh3.exe does not keep; `.text` from compiled source 959,649 bytes = **82.50%** (334,146 bytes = 28.7% of `.text` linked as whole objects) |
| after this pass's name fixes, without Logging, MisTDC and PageLoadInMission | 104 | links, **size +0x1000**: `.text` +416, `.rdata` +184, `.data` -256; 75 groups: **10 of the 13 base groups flip** (SetFont, Draw, Action, Refresh48f, Refresh478, ActionNL, RefreshSM, GetClassID, IsKindOf, MUList), 50 of the 62 new groups keep another copy; from source 960,247 bytes = **82.56%** (349,266 in whole objects) |

Readings:
* **No full member fails for a reason of its own** once the names agree: no LNK2005, no missing data, no vftable error. What a
  full-from-source link still lacks, besides the open DIFF functions and the 50 IAT slots, is (1) the survivor of 46 fold groups,
  (2) the handful of bytes those survivors move, and (3) one name per function.
* **(1) is the qsort race of fableC3, now measured at the other end:** with 102 members whole, 46 of 74 groups pick another
  copy; with 104 (MisUnits and MisTargeting added) 60 of 75, and four more of the base groups go: two more objects, every race re-run. The `.text` +304 is those survivors, not extra code: the shift of each MATCH function against its sh3.exe address
  (map against re/progress; scratch `shift.py`) wanders between -80 and +900 inside the Pages range and comes back to a
  constant +416..+464 from Menu on, i.e. every member keeps or loses a 16..48-byte copy (a `??_G`, a Refresh / ResetAlpha /
  Action twin, the TListModel helpers of the five Net pages, the creator GetType / GetCreator bodies). The new groups that go
  wrong are exactly fableC3's "races against a later copy": TListModel<T> members and std helpers (25 of 40), `??_G` / `??_E`
  of KeyCmdClass, CGroupComStatus, CHasExtMsgAction, CPageAttackPeriscope, TNetSessSend, the creators' GetType, and page
  virtuals that fold with a neighbour page (CPageFore::Action, CPageBackground::Back, the Refresh of PersFiles / IngameOptions
  / Deckgun / GroupComStatus, ResetAlpha of Foreground / 37mmGun).
* So the end state is not "more members until it fits": the fold result is a function of the whole node array, and at 102 of
  157 objects whole it is further from sh3.exe (46 groups) than the 37-member default (0). It converges only when the array is
  exact, which needs every object, including the discarded COMDATs of the 50 TUs that are not all-MATCH yet. The useful
  intermediate measure is this run's group count, not the byte count.
* `.rdata` +168 / `.data` -256 are not attributed per member yet (fableC2's singles list has the known data deficits: the Net*
  pages, Status, SaveMsgs, GameInfoSensor, VoiceCmd, MisUnits, MisContacts).

**Cross-TU names (ALIAS) that stop the all-members link, and what was done.** A full member defines its functions under its own
TU's names; a blob or another full member that calls the same address under another name is then unresolved. progress.py
lists them (`ALIAS .. (code)`); 122 at the start of the pass, 117 code. The 13 the link named:

| address | definer (name kept) | caller's old name | done |
|---|---|---|---|
| 0x4b49d0 | MisTargeting | `CSubTargeting::SetMode(int)` / SubCmd `SetDepthOffset(float)` | definer renamed to `SetDepthOffset(float)`, member `float` (SubCmd passes the depth under the keel) |
| 0x4b47b0, 0x4b48c0 | MisTargeting `TargetWithDeckGun` / `TargetWithAAGun(sUnitContact*)` | SubCmd `ManDeckGun` / `ManFlakGun(GameObject*)` | SubCmd calls the definer's names with a cast |
| 0x4bbd20 | MisUnits `CGunTargeting(sRuntimeInstance*)` | MisTargeting `(SContactObject*)` | caller's view + cast |
| 0x4b77d0 | MisTDC `CTDC(CTubeSystem*)` | MisTargeting `CTDC(int)` | caller's view + cast |
| 0x4bc2b0 | MisUnits `CGunTargeting::Update(int)` | MisTargeting `Update(float)` | definer takes `float` (Aim and the gun control's Fire(int, float) with it: CrewAI's stations pass dt the same way) |
| 0x4bbe40 | MisUnits `CGunTargeting::Order(int)` | SoundCmd `Rotate(float)` | definer takes `float`, SoundCmd calls `Order` |
| 0x4b6d90 | MisTDC `CTDC::SetTubesSpeed(float, int)` | SubCmd `(bool, int)` | definer takes `bool` (MisEvTrigObj.h; SetTubeSpeed's parameter with it) |
| 0x4bc000 | MisUnits `int CGunTargeting::IsReloaded()` | SoundCmd `bool IsMuted()` | SoundCmd calls `IsReloaded` and tests `(char)` of it (the callee sets eax, the caller reads al) |
| 0x4b6f80 | MisTDC `CTargetPtr::~CTargetPtr` | MisTargeting `CTDC::Destroy()` | **open**: a real destructor call there (explicit or through an inline Destroy) compiles to the same bytes but moves ~CSubTargeting 0x4b4c20 in MisTargeting's emission order (fullcheck); MisTDC stays out of the set |
| 0x4b7a50 | Logging `CLogbook::Clear` | MisUnits `CMisLog::Clear`, MisNet `CNetLogFile::Clear` (gameinfo's blob takes one of them) | **open**: three class views of one class with different virtuals; needs the class unified (its vftable 0x5237a4 too) |
| 0x4b7e20 | Logging `CLogbook::GetEntry` | PageLayout `CCrewListL::Get` | **open** (agent A's file) |
| 0x471420 | PageLoadInMission `CReplayList::Get` | PageNetSession / PageUboat / PageLoadCareer `CChatLines::Get`, `TNodeList<CUboatEquip>::GetAt` | **open** (agent A's files; may be an ICF fold of real twins) |

Every edited TU keeps its MATCH count; private sh3recheck over all TUs: 0 LOST / FAIL / MISBIND; ALIAS 122 -> 113. The rule for
the next ones (alias-decisions.md): the definer's symbol wins, but the *type* is the one both bodies compile with; when the
caller pushes a float and the definer only stores or forwards the dword, the definer takes the float.

**IAT leads as exact source (for agents A / B; measured on probe copies, nothing applied).** Both carriers are plain
functions that nothing calls: cl emits them (`/Gy` COMDAT), `/OPT:REF` drops them, and the import they reference stays in the
object's symbol table, which is all the IAT's load order reads.

* **SoundSM.obj, StateMachine.dll (agent B, Menu/SoundSM.cpp).** Insert between `CPlayExtMsgAction::Execute` (0x494830) and the
  annotation line of 0x4948d0:

  ```cpp
  // Unused (dropped by /OPT:REF): number of parameters of an ext-message argument string.
  int GetExtMsgParamCount(char *args)
  {
      SME::CArgsParser parser(0);
      parser.Assign(args);
      return parser.GetNoParams();
  }
  ```

  Probe result: 16/16 MATCH, `emission_out_of_order` empty, and the object's import symbols read `??1CActionRegister`, FindByID,
  `GetStringParam`, `Assign`, `??0CArgsParser`, **`?GetNoParams@CArgsParser@SME@@QAEHXZ`**, `??0CGraphElem`, `??1CGraphElem`, ..:
  the new StateMachine.dll reference sits where the fit wants its phantom (behind the parser trio, in front of `??0CGraphElem`),
  and the three real parser imports keep their order. Do not put it in front of CPlayExtMsgAction::Execute: there it becomes the
  first parser user and the object lists `GetNoParams`, `Assign`, `??0CArgsParser`, FindByID, `GetStringParam` (the real imports
  reordered). `GetNoParams` is a CArgsParser export sh3.exe does not import (`GetIntParam`, `IsString` would do as well).
* **PageComMain.obj, MSVCR71 `wcslen` (agent A, SH3/Pages/PageComMain.cpp).** Insert in front of the annotation line of
  `CPageComMain::Validate` (0x48ae60):

  ```cpp
  // Unused (dropped by /OPT:REF)
  int CM_NameLenW(const wchar_t *w) { return CStringW(w).GetLength(); }
  ```

  Probe result: 55/55 MATCH, `emission_out_of_order` empty, `__imp__wcslen` appears in the symbol table (index 694, behind
  `__imp__memmove`; `__imp__wcscpy` stays at 466). `return CStringA::StringLength(w);` gives the same import with less template
  code (index 596). Forms that do **not** reference wcslen: `s = CStringA(w)`, `s = w`, `s += w` on a CStringA (they go through
  `WideCharToMultiByte` with length -1). The fit accepts the reference anywhere among the game-inserted MSVCR71 imports, so the
  index is not critical.
* **What neither proposal can show on a probe:** each dead function is one more node of the code ICF array (key = its size and
  relocation count), so the 13 fold groups of the default build have to be re-checked with it (`run_members.py` default), and
  with `SH3_PHANTOM_FIT` unset the third phantom (Kernel.dll in Sensors.obj, a discarded `sSectorAlignedBox` user) is still
  missing: the 50 slots close only with all three.

**Not done.** MisNet's order (16 breaks: 7 pointer-ordered thunks and 9 functions; the thunk batch moves with any header edit and
has to be scanned in place, which this round's rules exclude; a probe copy at a path of another length gives another order);
the class-level unification of CLogbook / CMisLog / CNetLogFile; the per-member attribution of `.rdata` +168 / `.data` -256 of the
all-members link.

## Handover (2026-11-15, fableC3: MisCmd / SubCmd ordered, 0x5540a0's owner in the layout, the set search exhausted at 128,000 sets)

**State.**
* Default build (`run_members.py` default, fresh private objects): **951 bytes** (the 50 IAT slots), 13 fold groups all
  original; full members **37** (unchanged).
* From source (hybrid_coverage.json of that link): **949,546 of 1,163,146 `.text` bytes (81.64%)** (946,742 spliced, 98,066 in
  full members); fableC2: 938,676 = 80.70%. The gain is the MATCH bytes of rounds 3 / 4 of the three agents.
  test_hybrid_build's bound 930000 -> 942000.
* fullcheck: **105 OK** on fresh private objects (+ MisCmd, SubCmd from this pass, PageFinal from agent A); MisNet and menubase fail on order as before.

**MisCmd and SubCmd pass fullcheck** (sh3commands/TU_MAP.md, codegen-recipes item 159; every function byte-identical). Two readings
of an emission order that are worth having for the other blocked TUs: (1) an implicit-dtor `??_G` is never compiled in place, it
heads the end phase, so everything sh3.exe has behind it was deferred; (2) adjustor thunks follow their vftable's first user only
when that user is an end-phase function, so thunks right behind a constructor date the constructor (and what follows it) into the
end phase. fullcheck's span counts a COMDAT without an external symbol (`static inline` helpers) as placed code.

**Layout change: `DATA_OWNERS`** (layouts/sh3exe.py, next to FULL_DATA_SIZES). `{0x5540a0: 'G.Menu_SoundSM'}`: the int that only
CGame's ctor writes is SoundSM.obj's first plain `.bss` item (fableC2's measurement; agent B moved the definition to SoundSM.cpp
as `g_soundSMUnused`). The split's evidence is the members' own references, SoundSM's first is 0x5540a4, so the item stayed in
PageLoading's blob: a full PageLoading failed LNK2019 (`?g_soundSMUnused@@3HA` from G.SH3_Game), a full SoundSM LNK2005. The
table adds owner evidence (weight 100) for such an item before the isotonic fit; the default build is unchanged (951, the same
13 groups). With it PageLoading `.bss` is 0x554098-0x55409f and SoundSM's starts at 0x5540a0, and both link as singles at the
original size (PageLoading 6 flips, SoundSM 9 + new `??_ECPlayMsgAction`).

**Singles** (`s70_*`, 68 = the fullcheck-OK non-members incl. MisCmd, SubCmd, PageFinal, PageLoading, SoundSM; objects of one
snapshot): **57 at the original size**, 11 at +0x1000 (GameInfoSensor, MisCmd, VoiceCmd, SaveMsgs, MisContacts, MisUnits,
NetClassament, NetLobby, NetResults, NetSession, Status as before; MisCmd's is `??_EMisCmd` kept in place: the original's copy
is InOutCmd's `??_G` 0x517570 in the *later* AI_SM_Actions member, i.e. a carve that has to win the sort). Fewest flips:
UboatUpgr 3, Console 4, ConfigureMan / SubCmd / MisConsole / GroupComStatus / CareerNew / RecognitionManual 5, PageFinal 6.

**Set search, and why it is exhausted.** The survivor rule itself is fully known and the model is exact (every real link of
this and the earlier passes matched its model score): the survivor of a group is the first live copy in the array after link's
first qsort on (relocation count, size), and that order is a function of *every* node's key and position. For a member set this
means: each of the 13 base groups (plus the groups the set adds) is a separate race that is re-run whenever one node is added
anywhere. Measured with a random local search in icf_compose's model (three seeds, 40 minutes each, sets of 3..10 of the 54
candidates that were at size when it started, add / drop / swap moves; about 20 evaluations per second once the singles are
cached): **127,829 distinct sets, no zero set**, best score 1 (as the beam searches of pb35 / lk16 / fableC2, about 45,000 sets
each). That bounds the rate of zero sets below 1e-5 per set on this base, and it falls with every group a promotion adds. There
is no member order to choose (the array order is the link order, which the layout needs as it is) and no way to predict a
winning set other than by running the model. **Promotion by set search is finished on the 37-member base**; what moves it again:
* fewer races: a group whose copies all sit in members that are full has no carve in it, and a group with one live copy has no
  race. The Net* TListModel copies, MisUnits' `TMisNetMsg<0x6f>` copies and MisCmd's `??_E` are races against a *later* copy and
  stay lost until that later member is full too;
* the exact array: with every member full the survivors follow from the objects alone, but then every node counts, including
  the discarded COMDATs of all 157 objects and the keys of the 88 DIFF functions (size and relocation count). The
  2026-11-10 whole-array experiment (55 of 60 single dead nodes flip a small-key group) still describes that state.

**IAT (the 50 slots).** Unchanged; nothing new was linked for it. One reading for agent B's side: the fit's StateMachine phantom
sits in SoundSM.obj's symbol table between `??1CActionRegister` and `??0CGraphElem`, the stretch where the object's
`CArgsParser` imports (`GetStringParam`, `Assign`, the ctor) are first used. A second parser accessor the image does not import
(`GetIntParam`, `GetNoParams`, `IsString`) used by a plain function that nothing calls (it is emitted, /OPT:REF drops it) is
the smallest natural carrier there; a discarded vftable with `DeleteMe` is the other. PageComMain's third MSVCR71 reference
would be `wcslen` through `ChTraitsCRT<char>::SafeStringLen(LPCWSTR)` / `CSimpleStringT::StringLength(const wchar_t *)`
(cstringt.h 512, atlsimpstr.h 684): a CStringA member taking a wide string that the TU instantiates and never keeps.

**Not done.** First-definer carves for MisContacts' "M" literal / 7.13f (the member is not promotable: +0x1000, new groups),
MisNet's order (the pointer-ordered thunk batch of ord11).

## Handover (2026-11-15, fableC2: the IAT's three phantoms measured as source references, MisContacts' data, one name for 0x4b87a0, singles re-run)

**State.**
* Default build (`run_members.py` default, fresh private objects, after this pass's source changes): **951 bytes** (the 50 IAT
  slots), 13 fold groups all original; full members **37** (unchanged). `SH3_PHANTOM_FIT=1`: not re-linked in this pass (the layout path is unchanged).
* From source (hybrid_coverage.json of the default link): 938,676 of 1,163,146 `.text` bytes (80.70%)** (935,872 spliced, 98,066 in full members)** (start of the pass 920,234 = 79.12%; the gain is the MATCH
  bytes of the three agents of this round). test_hybrid_build's bound 906000 -> 930000.
* fullcheck: **102 OK** on fresh private objects (+ game/Env, PageCaptainLog, from agents B / A); MisNet and menubase fail on order as before; SubCmd (45/45 now, breaks 0x510e90 / 0x511b10) and MisCmd (19/19 now, breaks 0x514280 / 0x513a80 / 0x5139e0) are all MATCH and fail on order.
* Tests: `test_relink_sh3exe` **20 passed, 1 xfailed** (private RELINK_TMP / RELINK_BUILD / BUILDTUS_OUT, with the new bound).

**IAT (task: can a natural input close the 50 slots?).** The model of 2026-11-10 stands: three imports that only discarded
code references are missing from the objects (a Kernel.dll one in Sensors.obj, a StateMachine.dll one in SoundSM.obj, one more
MSVCR71 one in a round-1 game object); `phantoms.py` over the fresh objects still lists only PageComMain (2 MSVCR71 +
12 KERNEL32 + 4 USER32 candidates), PageNetSession and Pages/StdAfx (52 MSVCP71 + 3 MSVCR71 each). Measured on the 37-member
default with two experimentation hooks in layouts/sh3exe.py (`load_phantoms`; the default is unchanged):

| `SH3_PHANTOM_FIT` | what it links | result |
|---|---|---|
| `1` (as before) | fit phantoms as data stubs, the three evidence-free stubs kept as decoys | 0 bytes |
| `plain` | fit phantoms as ordinary code stubs (`jmp [__imp_X]`: what a dead function in the member's source gives), the three evidence-free entries dropped | 1,066,690 bytes, 9 groups flip (GetFont, Draw, Action, Refresh48f, ActionNL, RefreshSM, GetClassID, IsKindOf, MUList) |
| `data` | fit phantoms as data references (`dd __imp_X`: what a discarded vftable slot gives), the three evidence-free entries dropped | 1,096,091 bytes, 6 groups flip (OnClose, Draw, Refresh478, ActionNL, GetClassID, MUList) |

So the import order itself is reachable from inputs (import library order, .def files and reference order inside an object
play no part: the IAT order is the qsort of the load order, and the load order is fixed once the three references exist), but
in the hybrid link the three references cannot be supplied alone: every stub is a node of the code ICF array (a code stub),
or its removal is (the three evidence-free stubs the default carries are nodes too), and the 13 groups hold only for the
exact node list of the default. The IAT closes for the default when (a) the three references come from real objects and
(b) the member set is re-searched with them, or when all objects are full. Leads for (a), for the source agents:
* **MSVCR71 (round 1):** the fit's placeholder `_wcslen` in PageComMain is plausible as it stands: PageComMain.obj's other
  two MSVCR71 phantoms (`__resetstkoflw`, `_wcscpy`) are ATL conversion helpers, and `wcslen` (ATL's `ocslen`, CComBSTR /
  W2A paths) is the usual third. `_purecall` and `??1type_info` are real imports of the image, so abstract-class vftables
  give nothing.
* **Kernel.dll in Sensors.obj / StateMachine.dll in SoundSM.obj:** a discarded vftable is the natural carrier (a data COMDAT,
  no ICF node): a class derived from a Kernel / StateMachine class that does not override an imported virtual
  (`?DeleteMe@CGraphElem@SME@@UAEXXZ` is such a slot) and whose vftable the object emits but no live code references.

**MisContacts (lk16 item 5: `.rdata` -0x10, `.data` -0x30 when full).**
* `.data`: the {flag, letter} table 0x53d088..0x53d0bf was missing from the source. Added as
  `SContactFlagName g_ContactFlagNames[] = {{1,"V"},{2,"R"},{4,"S"},{8,"H"},{0x10,"W"},{0x20,"D"},{0x40,"M"}}` before the
  creator: the object's `.data` is now the range's 0x3c bytes (single link: `.data` 0x8854 = the original; was 0x8824).
* `.rdata`: the table's literals come out as in sh3.exe ("D", "W", "H", "S", "R" at 0x529c80.., newest first; "V" and "M"
  are earlier objects' copies). **The 8 bytes before them are not MisContacts.obj's.** cl 13.10 writes a TU's initializer
  literals ahead of its plain `.rdata` and ahead of every literal its code makes (re-measured: `.data`, strings, plain
  const, then `__real@` in function order), so the plain -1000.0f 0x529c78 and the 7.13f COMDAT 0x529c7c that precede the
  strings end the object linked before MisContacts.obj. 7.13f is read only by MisContacts' `CContactsManager::Action`
  (0x4b2963), so that object defined `__real@40e428f6` first in code that /OPT:REF discarded. Its plain -1000.0f follows
  PeriscopeView's last COMDATs (9000.0f 0x529c70, 1e-4f 0x529c74, read from 0x4b1901 / 0x4b1a9c), so it is a separate
  object between PeriscopeView.obj and MisContacts.obj whose live code (if any) is the tail of PeriscopeView's range
  (CPeriscopeKeys 0x4b20e0..0x4b26af references only earlier objects' COMDATs: the vftables 0x529bec / 0x529bfc, which
  lie *before* PeriscopeView's plain colour table 0x529c0c and so belong to an object before PeriscopeView.obj as well).
  Mission/TU_MAP.md's MisContacts row now starts its `.rdata` at 0x529c80. **For agent B (Menu/):** PeriscopeView's range
  holds at least two more objects (plain-`.rdata` runs 0x529be4.., 0x529c0c.., 0x529c78); the last one needs a discarded
  function with a 7.13f literal.
* Left for a full MisContacts: with the blob before it, link takes MisContacts.obj's own "M" literal (4 bytes at 0x529c7c)
  and its own `__real@40e428f6` (after the CContactsManager vftables): `.rdata` +8 in the single. A first-definer carve for
  0x51e51c ("M") and for the 7.13f at 0x529c7c would place them; not built (the member is not promotable: its single flips
  11 groups, `.text` +0x80, as in pb35 / lk16).

**One name for 0x4b87a0 (MisTargeting LNK2019, lk16 item 2 continued).** After fable2's declaration fixes a full MisTargeting
still failed against the full MisSelection object: `CMisSelection::Destroy` (MisTargeting's member call) vs MisSelection's free
`Selection_Reset()`, and `void* g_pAimPoint` vs `SelNode* g_pAimPoint`. MisSelection.cpp / .h now define the member
`void CMisSelection::Destroy()` (the function touches no member; ~CSubTargeting calls it with the selection in ecx and frees
it), MisTargeting / MisContacts declare `SelNode* g_pAimPoint`. A real `~CMisSelection()` was measured first: it moves
~CSubTargeting 0x4b4c20 in MisTargeting's emission order (fullcheck), so the destructor stays a plain member as CTDC::Destroy
does. **Pitfall met:** the blobs name their relocation targets from re/progress, so after renaming a function of a full member
the member's report has to be refreshed at once (sh3match); until then every relink fails LNK2019 on the old name.
alias-decisions.md updated.

**0x5540a0 is SoundSM.obj's, not PageLoading.obj's (coordinator item; PageLoading full puts the int at 0x554098).** cl
writes a TU's namespace-scope `.bss` (plain section, and `__declspec(selectany)` COMDATs too: re-measured on a 7-line TU)
ahead of the COMDAT `.bss` of function-local statics, which c2 creates when it compiles the function. sh3.exe has
GetSoundMgrClass's `cls` 0x554098 and its guard 0x55409c first, then the int: so the int cannot be a global of
PageLoading.obj. It is the first item of the next object's plain `.bss`: SoundSM.obj (an uninitialised int, first `.bss`
group, directly before the dynamically initialised `g_SoundSMRegister` 0x5540a4, third group; init 0x51b330). **Source
change (agent B: Menu/, agent A: Game.cpp's extern):** move the definition `int g_pageLoadingUnused;` from PageLoading.cpp to
SoundSM.cpp (a name of its own there, e.g. `g_soundSMUnused`; only CGame's ctor 0x408dae writes it), Game.cpp's extern
renamed with it; Menu/TU_MAP.md: PageLoading `.bss` 0x554098-0x55409f, SoundSM 0x5540a0-0x5543bb. Both are fullcheck-OK
candidates; PageLoading.obj then has no plain `.bss` at all.

**PageCaptainLog (all MATCH now, fullcheck order 0x475ea0; agent A's file).** Its object emits `??_GCPageCaptainLog` right
behind the constructor; sh3.exe has it at 0x476370, between Draw 0x476320 and Message 0x4763b0. The PageNavigationMap recipe
(codegen-recipes item 144): declare the destructor in the class and define it `inline CPageCaptainLog::~CPageCaptainLog() {}`
in the .cpp between Draw and Message, so `??_G` waits for it and is emitted there. Not measured here (SH3/ is agent A's).

**Singles** (`s60_*`, 64 = the 63 fullcheck-OK non-members of the start + game/Env): **54 at the original size**, 10 at +0x1000
(Status, NetLobby, NetSession, NetResults, NetClassament, SaveMsgs, GameInfoSensor, VoiceCmd, MisUnits, MisContacts), none
fails any more (lk16: PageLoading, MisTargeting, PlatformsInfo LNK2019). New at size: MisTargeting (7 flips), PlatformsInfo
(8, incl. new `??_EsIconMaterial` beating PageLoading's 0x4933c0 copy), PageLoading (6), Env (7). Lowest model scores:
UboatUpgr 3, Console 4, ConfigureMan / RecognitionManual 5. PageCaptainLog became fullcheck-OK after the sweep (no single).

**Searches.** composed search, beam 240, unseeded, depth 6 (about 45,000 sets): **no zero set**, best 1 at depths 4 / 5 / 6. Real links of the three score-1 sets (all at the original size, each
matching its model score):

| set | model | real |
|---|---|---|
| CampaignUtils + Env + MisTDC + SH3Commands | 1 | 138,167 bytes: ActionNL |
| ConfigureMan + MisTargeting + PageNavigationMap + PageTDC + PeriscopeView | 1 | 657,337: Action |
| ConfigureMan + PageLoading + PageMuseum + PageNetSessionSettings + PageTDC + PageUboatUpgr | 1 | 703,469: Refresh478 |

**Nothing promotable**: as in pb35 / lk16 the last flip of every near set is a qsort race between two original copies. The
members stay at 37.

**Source changes needed** (for the next source round): SoundSM.cpp must define the 0x5540a0 int (above); SubCmd.cpp and
MisCmd.cpp are all MATCH and need their emission orders (MisCmd's reading is in re/progress/diff_classes.md, fableC2 section);
the object before MisContacts.obj (plain -1000.0f + a dead 7.13f user) and first-definer carves for MisContacts' "M" literal /
7.13f; lk16's items 4 and 5 (the Net* TListModel copies, Status / SaveMsgs / GameInfoSensor / VoiceCmd, MisUnits) are unchanged:
their singles are still +0x1000.

## Handover (2026-11-14, lk16: re-run after pb38 and the par* source rounds; no promotion)

**State.**
* Default build (`run_members.py` default, fresh private objects): **951 bytes** (the 50 IAT slots), 13 fold groups
  all original; `SH3_PHANTOM_FIT=1`: **0 bytes**. Full members **37** (unchanged: no set reached 951). No link-level
  file changed apart from the test bound and these docs.
* From source (hybrid_coverage.json, default link): **914,120 of 1,163,146 `.text` bytes (78.59%)** (911,316 spliced,
  98,066 in full members). The +16,187 over pb35's 897,933 is exactly the MATCH-byte gain since then (progress.py
  897,415 -> 913,602: pb38 permuter + parA/B/C rounds). test_hybrid_build's bound 890000 -> 906000.
* fullcheck (build\ra\fullcheck.py over the fresh objects): **100 OK**; MisNet and menubase fail on order. 63 OK
  non-members (pb35: 54 + MisUnits); new since pb35: PageTDC, PageCareer, PageEventCamera, PageNavigationMap,
  PageComMain, PageComLobby, PageNetSync, PageLoading, MisTargeting, PlatformsInfo (MisUnits now OK).
* Tests: `test_relink_sh3exe` **20 passed, 1 xfail** (private RELINK_TMP).

**Singles** (`s51_*`, all 63): **50 at the original size**; +0x1000: Status (`.text` +0x80), NetLobby (+0x840,
`.rdata` +0x198, `.data` +0x60), NetSession (+0x180/+0x188/+0x60), NetResults (+0x160/+0x2c0/+0x60), NetClassament
(+0xc0/+0x2c0/+0x60), SaveMsgs (+0xa0), GameInfoSensor (+0x90), VoiceCmd (+0x90), MisUnits (+0x80), MisContacts
(+0x80, `.rdata` -0x10, `.data` -0x30). **Three of the new candidates do not link** (LNK2019, source items 1-3 below):
PageLoading, MisTargeting, PlatformsInfo. The new ones at size (TDC, Career, EventCamera, NavigationMap, ComMain,
ComLobby, NetSync) each flip 6-13 groups alone (model scores 7-13). Lowest model scores: UboatUpgr 3, Console 4,
ConfigureMan / RecognitionManual 5.

**Searches** (one at a time, beam 240): unseeded depth 8 (best 1 at depths 4/5/7, 2 at 8, no zero set); seeded from
the 4,922 set (depth 3: best 2), from the GetClassID set (depth 3: best **1**, a new set with PageTDC + UZO +
MenuCtlFactory), from that new set (depth 3: best 2). **No zero set.** Real links (
33 sets, all at the original size, plus 42 "4,922 set + one candidate" links):

| set | model | real |
|---|---|---|
| CampaignUtils + ContactSettings + PersFiles + PeriscopeView + MenuCtlFactory + LoadInMission + RecognitionManual + SoundCmd | 1 | **4,922**: ActionNL only (as pb35: NetFinal's Action copy beats NetLogin's) |
| that set + AttackPeriscope (or ObsPeriscope) | 2 | 777,144: ActionNL, IsKindOf |
| that set + any other of the 40 candidates | - | 11 at +0x1000, the rest 0.75-1.18 M bytes with 2-14 flips: no neighbour of the 4,922 set helps |
| MenuCtlFactory + MisTDC + NetSettings + GuiEventCamera + MissionOrder + Museum + SelMission + **PageTDC** + UZO + SH3Commands | 1 | 634,456: Refresh48f (NetMissionSettings' full Refresh beats NetClassament's carve `$icf_48f060`) |
| MisTDC + NetSettings + GuiEventCamera + MissionOrder + Museum + SelMission + SH3Commands | 1 | 723,284: GetClassID |
| CampaignUtils + ContactSettings + PersFiles + PeriscopeView | 1 | 657,331: Action |
| Logging + MisTDC + NetSettings + NetSessionSettings + RecognitionManual | 1 | 700,543: Action |
| ConfigureMan + NetSettings + AttackMap + NetSessionSettings + UboatUpgr + PeriscopeView + SH3Commands | 1 | 654,072: Action |
| CampaignUtils + Awards + SH3Commands (also + ContactSettings + NetSettings + AttackMap + CareerNew + Museum) | 2 | 122,905 / 122,913: RefreshSM, new `CPageAwards::Refresh` |
| 23 further score-2 sets from the search frontiers | 2 | 590,397-1,144,711, 2 flips each (one 3, below) |

Every real link matched its model score except ConfigureMan + ContactSettings + MisEvTrigObj + MisTDC + Awards +
NavalAcademy + NavigationMap (model 2, real 3: RefreshSM, GetClassID, new Awards Refresh). **Nothing promotable**:
the remaining flips are qsort races between original copies in two members, as in pb35.

**Source changes needed** (for a later source agent; link-level work cannot supply them).
1. **PageLoading** (LNK2019 `?g_5540a0@@3HA` from Game.obj when full): 0x5540a0 lies in PageLoading's `.bss`
   (TU_MAP 0x554098-0x5540a3) but PageLoading.cpp does not define it; only Game.cpp (`extern int g_5540a0`, written in
   CGame's ctor) names it. The blob carve supplies the name today. PageLoading.cpp should define the variable (its own
   name, Game.cpp's extern renamed to match) at that `.bss` position.
2. **MisTargeting** (LNK2019 when full): its declarations differ from MisSelection's definitions:
   `Selection_AddObjectTree(sAutoList**, SContactObject*, bool)` vs MisSelection's `(sAutoList**, SelObject*, bool)`,
   and `CMisSelection::CMisSelection(SContactObject*, int)` vs `(char*, int)`. One shared declaration (MisSelection's
   header) is needed. MisSelection is a full member, so the full object's names are the ones that must match.
3. **PlatformsInfo** (LNK2019 `??1sIconMaterial@@UAE@XZ`): PlatformsInfo.h declares `virtual ~sIconMaterial();` out of
   line and nothing defines it. The original's `??_GsIconMaterial` presumably folds with `??_GsMaterial` (0x4933c0,
   PageLoading): an implicit or inline dtor would give that body.
4. **NetClassament / NetResults / NetLobby / NetSession** (+0x1000 alone, `.rdata` +0x188..0x2c0, `.data` +0x60):
   their `TListModel<...>` template copies and vftables survive where the original folded or did not emit them.
   NetClassament full is also what the PageTDC score-1 set needs (its Refresh48f flip is the carve losing to
   NetMissionSettings' copy).
5. Carried from pb35: MisContacts (inline copies, `.rdata`/`.data` shortfall), MisUnits (`TMisNetMsg<0x6f>` copies),
   PeriscopeView `WrapAngle` rename; Status/SaveMsgs/GameInfoSensor/VoiceCmd (+0x80..0xa0 `.text` of surviving template
   or `??_E` copies: the new groups their singles list).

## Handover (2026-11-13, pb35: FULL_OWN_NAMES, the type-helper fold groups, the drop device retired)

**State.**
* Default build: **951 bytes** (the 50 IAT slots), 13 fold groups all original, full members **37** (unchanged: no
  set reached 951). The default image is byte-identical before and after this pass's link changes (cmp of
  `run_members.py` default links on the pb34 and the final pb35 sources).
* From source (hybrid_coverage.json, default link, fresh private objects): **897,933 of 1,163,146 `.text` bytes
  (77.20%)** (895,129 spliced, 98,066 in full members); test_hybrid_build's bound 889000 -> 890000. The +1,170 over the
  last reported 896,763 is exactly pb34's +1,170 MATCH bytes; pb35's alias renames left it unchanged. The 895,199
  (76.96%) in the shared `build\relink\sh3exe\hybrid_coverage.json` is a link with few full members (5,952 full-member
  bytes, spliced bytes identical at 895,129): a test/sweep relink with another SH3_FULL_MEMBERS, not a loss.
* fullcheck on fresh private objects: **92 OK** (+ MisUnits; PageComMain and MisNet still fail on order).
* Tests: `test_relink_sh3exe` **20 passed, 1 xfail** (- `test_dropped_copy_links`, + `test_type_helper_fold_groups`).

**Layout rule `FULL_OWN_NAMES`** (layouts/sh3exe.py build_pieces, `SH3_FULL_OWN_NAMES=0` off; link-level, no device).
With PageMuseum + MisEvTrigObj full the full-object loop renamed 0x4672e0/0x467300/0x467320 to MisEvTrigObj's inline
names (`?IsSubmarineClass/IsWarshipClass/IsMerchantClass`, bound there by its full_object symbol map), so every blob
caller bound MisEvTrigObj's copy and /OPT:REF **discarded** Museum's IsSubmarineType/IsSurfaceType/IsAirType: no fold
group existed (pb34's "MisEvTrigObj's copy survived" was this, not a qsort race). Now an address inside a full member
whose object defines its reported name out of line (selection NODUPLICATES) keeps that name when another full object's
inline was bound there; inline owners are left alone (~CReplayList 0x4708c0 keeps ~CMissionUnitList's name). The
relink report prints each rename (`FULL_OWN_NAMES: ...`). The callers now bind Museum's copies and the inlines fold
into them as in the original.

**The new fold groups** (tools/icf_compose.py `TYPE_HELPER_GROUPS`; key = (0 relocations, size)):

| survivor (original) | address | key | folded inlines |
|---|---|---|---|
| `?IsSubmarineType@@YA_NH@Z` (PageMuseum, NODUPLICATES) | 0x4672e0 | (0, 20) | MisEvTrigObj `IsSubmarineClass` |
| `?IsSurfaceType@@YA_NH@Z` | 0x467300 | (0, 19) | MisEvTrigObj `IsWarshipClass`, MisContacts `IsWarshipType` |
| `?IsAirType@@YA_NH@Z` | 0x467320 | (0, 24) | MisEvTrigObj `IsMerchantClass`, MisContacts `IsMerchantType` |

They exist only with Museum full (Museum a blob: the callers bind a real-name carve, no group). The survivor is the
qsort's choice over the whole array, so `test_type_helper_fold_groups` asserts the grouping (one body, one key, only
Museum defines the names), not the survivor. **Model check:** default + Museum + MisEvTrigObj, real link 1,005,089
bytes, flips OnClose, GetFont, Draw, Refresh478, RefreshSM, IsKindOf and two new groups whose survivor is MisEvTrigObj's
copy (IsSubmarineClass, IsWarshipClass; IsAirType keeps Museum's). The composed model of the two singles gives exactly
these 8 (score 8), so the model predicts the flip. + MisContacts: real 1,153,648 bytes, 6 flips (OnClose, Action,
ActionNL, RefreshSM, IsKindOf, MUList), all three helper groups on Museum's copies; model 8 in load order (7 in the
  old member order): MisContacts' single is +0x1000, so its sets are not modelled reliably (below).

**Model and check fixes (search/scoring only).**
* `icf_compose.model_set` composes S in load order: the merge depended on the order of S (Museum + MisEvTrigObj +
  MisContacts + UboatUpgr + SH3Commands scored 13 in the given order, 2 sorted; icf_compose_search always sorted by
  name, so search scores are unchanged by this).
* `icf_compose.evaluate`: a misplaced survivor of a `new` group is not counted again as `extra` code.
* `run_members.py` checks groups the base does not have (the model's `new` rule): kept when the survivor is a `$icf_`
  carve or a name the reports place inside its own member's `.text` range (the layout's TEXT, via the layout object
  relink loads; `??_E` names checked as their `??_G` body); else `new:<name>` in `flipped`. Before, only the 13 WANT
  groups were checked (the type-helper and `??_E` groups were invisible).
* `icf_compose_search.py`: `SEARCH_EXTRA=m1,m2` keeps candidates whose single is not at the original size.

**`SH3_FIT_DROP_SHADOWED` retired** (layouts/sh3exe.py `shadowed_comdats`, relink.py `FullObj.drop_comdats/_drop`,
the test's `test_dropped_copy_links` removed; `test_both_orders_lnk2005` kept as the rule). Scan of all fresh objects
for a name defined selection ANY in one and NODUPLICATES/plain in another: only `?WrapAngle@@YAMM@Z` (PeriscopeView's
TU-local inline, 57 bytes, vs NavMap's out-of-line function, 52 bytes: different bodies). NavMap is not a fullcheck-OK
candidate, so no reachable set needs the device; the sets it served (MisEvTrigObj + Museum) link without it.

**Singles** (`s50_*`, 55 = 54 fullcheck-OK non-members + MisUnits, fresh objects after the pb35 source sweep): 45 at
the original size; +0x1000: Status, NetLobby, NetSession, NetResults, NetClassament, SaveMsgs, GameInfoSensor,
VoiceCmd, MisUnits (`.text` +0x80), **MisContacts** (`.text` +0x80, `.rdata` -0x10, `.data` -0x30; it links, no
unresolved externals). Lowest model scores: UboatUpgr 3, Console 4, ConfigureMan / MisConsole / GroupComStatus /
CareerNew / RecognitionManual 5.

**Searches** (one at a time, beam 240): unseeded depth 8: best 1, no zero set; seeded from Museum + MisEvTrigObj +
MisContacts (`SEARCH_EXTRA` = MisContacts, MisUnits; depth 4): best 2 at depth 2, 3 at depth 4; seeded from the
CampaignUtils + ContactSettings + PersFiles + PeriscopeView score-1 set (depth 4): best 1 (two new sets, below).
Real links (all size_delta 0):

| set | model | real |
|---|---|---|
| CampaignUtils + ContactSettings + PersFiles + PeriscopeView | 1 | 657,331: Action |
| that set + Console + SelMission | 1 | 644,630: new `CPageConsole::Back` beats `$icf_477500` (RadioMessages' copy) |
| that set + MenuCtlFactory + LoadInMission + RecognitionManual + SoundCmd | 1 | **4,922**: ActionNL only (`CPageNetFinal::Action` beats NetLogin's 0x486a30 copy: two full members' identical copies, a qsort race) |
| Logging + MisTDC + NetSettings + NetSessionSettings + RecognitionManual | 1 | 700,543: Action |
| ConfigureMan + NetSettings + AttackMap + NetSessionSettings + UboatUpgr + PeriscopeView + SH3Commands | 1 | 654,072: Action |
| MisTDC + NetSettings + GuiEventCamera + MissionOrder + Museum + SelMission + SH3Commands | 1 | 723,284: GetClassID |
| GuiEventCamera + Museum | 2 | 633,485: Action, GetClassID |
| MisTDC + AttackPeriscope + PeriscopeView | 2 | 701,403: Refresh48f, new `??_ECPageAttackPeriscope` beats `$icf_475850` (UZO's copy) |
| CampaignUtils + Awards + SH3Commands | 2 | 122,905: RefreshSM, new `CPageAwards::Refresh` beats Logs' 0x456e50 (run_members' old span rule missed it) |
| CampaignUtils + MisTDC + SelMission | 2 | 799,968: Refresh478, MUList |
| MenuCmd + MisEvTrigObj + AttackPeriscope + CareerNew + UZO | 2 | 677,190: GetClassID, new `??_GMenuCmdClass` beats `$icf_513a60` (+ a `??_ECPageUZO` false alarm, fixed) |
| MisEvTrigObj + 37mmGun + NavalAcademy + SelMission + SH3Commands | 2 | 1,096,737: OnClose, Action |
| CampaignUtils + CareerNew + Console + Museum + RecognitionManual + UZO | 2 | 618,524: Action, Refresh478 |
| Museum + MisEvTrigObj (+ MisContacts) | 8 (8) | above |
| Museum + MisEvTrigObj + MisContacts + UboatUpgr + SH3Commands | 2 | 1,123,871: SetFont, Draw, Action, GetClassID, IsKindOf, new GetPhysicalDest + IsSubmarineClass; `.text` +0x60, `.rdata` -0x10, `.data` -0x30 |
| MisUnits + NetSession | - | +0x1000 (`.text` +0x1f0) |
| MisUnits + MisContacts + MisEvTrigObj + Museum | - | 988,527: `.text` +0x70, `.rdata` -0x10, `.data` -0x30; OnClose, ActionNL, RefreshSM, GetClassID + new TMisNetMsg<0x6f>::GetID, TObjectCreator<sUnitContact>::GetType, CContactsManager::GetPhysicalDest, IsWarshipClass |

Without MisContacts every real link matched its model score (after the `??_E` and Awards check fixes). The MisContacts
sets do not: its single is +0x1000, so the composed arrays come from a shifted image. **Nothing promotable.**

**Source changes needed.**
1. **MisContacts** (+0x80 `.text`, -0x10 `.rdata`, -0x30 `.data` when full): its live inline copies
   `sUnitContact::GetPhysicalDest` / `CContactsManager::GetPhysicalDest` (the original folded them into `$icf_412db0`),
   `TObjectCreator<sUnitContact,0xc317>::GetType` / `vf03` and `CContactsManager::Serialize` (`ret 4`, 3 bytes) survive
   in its range, and its .rdata/.data are 0x10/0x30 short of the partition: compare the object's constants and globals
   with 0x52xxxx/.data of its range. Until it links at the original size alone, sets with it are not modelled.
2. **MisUnits**: still +0x80 (`TMisNetMsg<0x6f>` GetID/GetObjectType/GetRole/GetPhysicalDest copies the original
   folded into NetSession's `$icf_482590` / gameinfo's `$icf_4e4270`), now fullcheck OK.
3. **PeriscopeView `WrapAngle`**: rename the TU-local inline (another name, bytes unchanged) before NavMap can be full
   (LNK2005 otherwise, the DropShadowedComdat rule).

**Next levers.** The races are the whole obstacle, as before: every score-1 set flips one group (Action / GetClassID)
whose survivor is an original copy in another full member. The type-helper groups add two races (IsSubmarineClass,
IsWarshipClass win against Museum unless MisContacts is in the set).

## Handover (2026-11-13, latest: the type helpers at link level, two first-definer rules, the MUList miss)

**State.**
* Default build: **951 bytes** (the 50 IAT slots); `SH3_PHANTOM_FIT=1`: **0 bytes**. 13 fold groups, all original;
  full members **37** (unchanged: no set reached 951). The default image is byte-identical with the two new layout
  rules on and off (cmp of `run_members.py` default links before/after).
* From source (hybrid_coverage.json, default link): **896,763 of 1,163,146 `.text` bytes (77.10%)** (893,959
  spliced, 98,066 in full members); test_hybrid_build's bound 888000 -> 889000.
* fullcheck on fresh private objects: **91 OK** (unchanged; MisUnits still fails on order 0x4b9e90).
* Tests: `test_relink_sh3exe` **20 passed, 1 xfail** (+2: `DropShadowedComdat`).

**Item 2 (IsSubmarineType/IsSurfaceType/IsAirType/IsLandType): no link-level resolution exists.** Measured with
link 7.10.3077 on three small objects (now `DropShadowedComdat`): a `/Gy` out-of-line definition (COMDAT selection
1, NODUPLICATES) plus a same-named inline copy (selection 2, ANY) gives **LNK2005 in either object order**, and for
library members whenever both are pulled (only the order in which the ANY member satisfies every reference first and
the NODUPLICATES member is never pulled links, and Museum is in the image). Evidence about the original:
* PageMuseum's four helpers (0x4672e0/0x467300/0x467320/0x467340) have **no caller inside Museum** (refs.tsv: callers
  in RadioReports/NavMap/MisEvTrigObj/MisUnitsConfig/MisContacts..., function pointers in CrewAI), so they were not
  inline there (an unreferenced inline function is not emitted): out-of-line, NODUPLICATES.
* SimExternalData.h's inline forms (`mov eax,1`, e.g. `8b44240483f8647c0b83f8687f06b801000000c333c0c3`) occur
  **nowhere** in sh3.exe; only Museum's `mov al,1` forms do.
* So no original object that was linked defined these names as COMDATs (else LNK2005). Our compiled objects that do
  (selection ANY): MisEvTrigObj, MisContacts, CrewAI, MisUnitsConfig, RadioReports (all four), NavMap, SM_Mission
  (IsLandType). Of these MisEvTrigObj and MisContacts are full candidates: **with Museum full either fails LNK2005.**
* **Source change needed:** sh3.exe TUs must see only a declaration (`bool IsSubmarineType(int);` etc.) of the four
  helpers; where the original inlines the test, that is a different-named inline or open-coded comparison, not
  SimExternalData.h's same-named inline (which only SimData.dll may see).
* FITTED, opt-in **`SH3_FIT_DROP_SHADOWED=1`** (layouts/sh3exe.py `shadowed_comdats`, relink.py `FullObj.drop_comdats`):
  a full object's selection-ANY code COMDAT whose name another full object defines NODUPLICATES is dropped from the
  object's copy in the build dir (the section becomes an empty `IMAGE_SCN_LNK_REMOVE` `.drop<n>` section with its
  associative `.debug$F`, the name an undefined external), so its calls bind to Museum's definition. It stands in for
  the source change only to measure sets; it is off by default and changes no default link (no default member
  defines such a pair). With it, MisEvTrigObj + MisTDC + NetSettings + IngameOptions + MissionOrder + Museum +
  SH3Commands links (568,544 bytes; RefreshSM and MUList flip, the latter a sort race: SingleMission's
  `~CMissionUnitList` beats Replay's copy; its Action "flip" is the same-address case below). The model scored it 1.

**Layout rules (link-level, no device; both default on, default image unchanged).**
1. `FIRSTDEF_FULL_STOPS` (`SH3_FIRSTDEF_FULL_STOPS=0` off) in `firstdef_carves`: the first-definer search stops at an
   earlier full object that defines the name, and no blob gets a first-definer copy of a name some full object
   defines NODUPLICATES. Case: with Museum + MisEvTrigObj full (even with the device) the RadioReports blob got
   copies of the three helpers (full objects were skipped, so the next compiled definer took them): LNK2005.
2. `FIRSTDEF_AT_REPORT` (`SH3_FIRSTDEF_AT_REPORT=0` off): when the name's report address lies in an earlier member
   whose object (full or freshly compiled) defines the name, that member is the first definer. **This is the MUList
   miss:** with LoadInMission full, its `??1CReplayList` (reported at 0x4708c0, PageReplay's first function) gave
   the PageLoadCareer blob (0x468670.., before Replay; our PageLoadCareer.obj, 9/12 MATCH, emits the inline dtor) a
   first-definer copy, and link selected it over Replay's. Replay's object spans its range exactly with that dtor
   first, so the original LoadCareer object cannot have defined it. Real link of the 97,817 set after the rule:
   **MUList kept**; it now flips Refresh478 + ActionNL and its Refresh beats Replay's (670,835 bytes; model 4, exact:
  the removed node moves the qsort). run_members' WANT list does not cover the Refresh group, so the earlier
  "ActionNL + MUList" missed it too.

**Model and check fixes (search/scoring only).**
* `icf_compose.evaluate` (`ICF_COMPOSE_OWNER=0` off): a base group whose survivor keeps its name but is now another
  object's copy (link selects the first definer) counts as a flip unless that copy is placed at its report address.
  The old name-only rule missed the MUList flip of the 97,817 set.
* `run_members.py`: a lib-less `$icf_` WANT (SetFont/GetFont/Draw/Action) is kept when the selected copy is the full
  member's own function reported at the carve's address inside its TU's reported span. Case: `$icf_476980` is a carve
  of the PageMissionOrder blob; with MissionOrder full `CPageMissionOrder::Action` (reported 0x476980) is selected
  and run_members counted an Action flip the model (`same_address`) does not: MisTDC + NetSettings + GuiEventCamera +
  MissionOrder + Museum + SelMission + SH3Commands is GetClassID only (model 1, exact), not Action + GetClassID.

**Singles** (`s47_*`, 55 = 54 fullcheck-OK non-members + MisUnits, fresh objects): 46 at the original size;
+0x1000: Status, NetLobby, NetSession, NetResults, NetClassament, SaveMsgs, GameInfoSensor, VoiceCmd, **MisUnits**.
**MisUnits now links** (no LNK2001/2019): `.text` +0x90, its `TMisNetMsg<0x6f>` GetObjectType/GetID/`??_G`/thunk and
`CMisNetObject::GetID` copies win the groups the original folded into NetSession's `$icf_482590` and gameinfo's
`$icf_4e4270` (a sort race, as SaveMsgs/NetSession), and fullcheck still reports its order at 0x4b9e90. Lowest model
scores: UboatUpgr 3 (exact: Draw/Action/GetClassID), Console 4, ConfigureMan / RecognitionManual 5.

**Searches** (one process at a time, beam 240, on the new rules): unseeded depth 8, seeded from the 97,817 set
(depth 4; best 3) and from the OnClose score-1 set (depth 4; best 2): **no zero set**. The 97,817 set itself now
scores 4 (below). Real links (all at the
original size; "model" = the composed score):

| set | model | real |
|---|---|---|
| CampaignUtils + NetSettings + CareerHist + LoadInMission + RadioMessages + SelMission | 4 | 670,835: Refresh478, ActionNL, and the new group `CPageLoadInMission::Refresh` beats `CPageReplay::Refresh` (+116 bytes in LoadInMission), exactly the model (MUList kept by FIRSTDEF_AT_REPORT) |
| MisEvTrigObj + AttackMap + AttackPeriscope + NavalAcademy + UZO (also with ObsPeriscope for AttackPeriscope) | 1 | 1,103,057: OnClose (Main.obj's `.text` copy selected) |
| Logging + MisTDC + NetSettings + NetSessionSettings + RecognitionManual | 1 | 700,543: Action |
| CampaignUtils + ContactSettings + PersFiles + PeriscopeView | 1 | 657,331: Action |
| ConfigureMan + NetSettings + AttackMap + NetSessionSettings + UboatUpgr + PeriscopeView + SH3Commands | 1 | 654,072: Action |
| ConfigureMan + ContactSettings + MisConsole + Awards + CareerHist + CareerNew + Museum | 1 | 619,256: Draw |
| MisTDC + NetSettings + GuiEventCamera + MissionOrder + Museum + SelMission + SH3Commands | 1 | 723,284: GetClassID (MisTDC's LNK2019 gone) |
| MisEvTrigObj + MisTDC + NetSettings + IngameOptions + MissionOrder + Museum + SH3Commands | 1 | LNK2005 (item 2); with `SH3_FIT_DROP_SHADOWED=1` 568,544: RefreshSM, MUList |
| CampaignUtils + CareerHist + SH3Commands | 2 | 767,039: Refresh478, RefreshSM |
| CampaignUtils + MisTDC + SelMission | 2 | 799,968: Refresh478, MUList (SingleMission's copy: sort race) |
| GuiEventCamera + Museum | 2 | 633,485: Action, GetClassID |

Apart from the MissionOrder sets (run_members' Action check, fixed above) and the FITTED-device set, every real link
matched its model score. Nothing promotable: every remaining flip is a qsort race among the original copies.

**Update (pb34, source side):** item 1 below is done: no sh3.exe object but PageMuseum defines the five type helpers (IsOrdnanceType 0x467360 too); MisEvTrigObj/MisContacts call differently named if-form inlines whose COMDATs (`?IsSubmarineClass/IsWarshipClass/IsMerchantClass@@YA_NH@Z`, `?IsWarshipType/IsMerchantType@@YA_NH@Z`) are byte-identical to Museum's and fold with them under /OPT:ICF (the original survivor is Museum's; in our real Museum + MisEvTrigObj link MisEvTrigObj's copy survived: a new group for the model). That link has no LNK2005 with SH3_FIT_DROP_SHADOWED off; + MisContacts hits LNK2001 `??0CMuseumUnitScene` (the CContactsManager ctor 0x4b2e80 alias in PagesI_ext.h / Game.cpp). codegen-recipes item 125.

**Source changes needed.**
1. **The type helpers** (item 2 above): MisEvTrigObj and MisContacts (and CrewAI, MisUnitsConfig, RadioReports,
   NavMap, SM_Mission for IsLandType) must not define `?IsSubmarineType/IsSurfaceType/IsAirType/IsLandType@@YA_NH@Z`:
   declaration only; inlined sites need another name or an open-coded test. Then MisEvTrigObj/MisContacts + Museum
   sets link without the FITTED device.
2. **MisUnits**: emission order (fullcheck 0x4b9e90: `ShowUnitObject` vs the `TMisNetMsg<0x6f>`/CMisNetObject inline
   members), and its template copies that the original folded elsewhere (+0x90 `.text`).

**Next levers.** The races are the whole obstacle: the low-score sets above each flip one group whose survivor is an
original copy in another full member (Action: GuiReplay/NetGameSettings/Binocular/MissionOrder copies; OnClose:
Main.obj). Sets that add the *other* owners of the flipped body (as for the slot pair) are the candidates; the source
item 1 adds MisEvTrigObj/MisContacts + Museum combinations to the search.

## Handover (2026-11-13, later: the source fixes re-run, the 954 set lost, no promotion)

**State.**
* Default build: **951 bytes** (the 50 IAT slots); `SH3_PHANTOM_FIT=1`: **0 bytes**. No FITTED ICF node, no new link
  device, no layout change; 13 fold groups on the original survivors. Full members **37** (unchanged). The default
  image is byte-identical across the three source states of this pass (before the vftable-override fixes, after
  them, after CrewAI ComputeDeckGunAim's MATCH).
* From source (hybrid_coverage.json, default link): **895,897 of 1,163,146 `.text` bytes (77.02%)** (893,093 spliced,
  98,066 in full members); test_hybrid_build's bound 886000 -> 888000.
* fullcheck on fresh private objects: **91 OK** (unchanged list; MisUnits still fails on order 0x4b9e90).
* Tests: `test_relink_sh3exe` **18 passed, 1 xfail**.

**The 954-byte set no longer holds.** With CLogEntry::IsKindOf in place, CampaignUtils + ContactSettings + Logging +
MenuCtlFactory + Museum + RadioMessages + UZO + PeriscopeView real-links at 677,919 bytes (same before and after the
override fixes): the new IsKindOf copy joins `$icf_456ee0` as intended, but the extra node reorders link's ICF qsort,
and `CLogText::GetClassID` (a `return 0` body) now wins the GetFont group (`$icf_4af2b0`); Action, ActionNL,
RefreshSM, GetClassID and MUList flip with it. A sort race, as every earlier group flip.

**Singles** (`s46_*`, 55 = the 54 fullcheck-OK non-members + MisUnits, on fresh objects after the source fixes; the
same images as a round before the fixes): 46 at the original size; +0x1000: Status, NetLobby, NetSession, NetResults,
NetClassament, SaveMsgs, GameInfoSensor, VoiceCmd. **MisEvTrigObj, MisTDC and CameraCmd now link** at the original
size (7, 6, 6 flips). MisUnits: LNK2001/2019 (below). Lowest model scores: UboatUpgr 3, Console 4, ConfigureMan /
RecognitionManual 5.

**Searches** (one process at a time, beam 240): unseeded depth 8 and seeded from the score-1 set (depth 4): **no zero
set**. Real links (all at the original size unless noted):

| set | model | real |
|---|---|---|
| CampaignUtils + ContactSettings + PersFiles + PeriscopeView | 1 | 657,331, Action |
| Logging + MisTDC + NetSettings + NetSessionSettings + RecognitionManual | 1 | 700,543, Action |
| CampaignUtils + NetSettings + CareerHist + LoadInMission + RadioMessages + SelMission | 1 (ActionNL) | **97,817**, ActionNL + MUList (model miss: `~CReplayList` selected from the PageLoadCareer blob) |
| ConfigureMan + NetSettings + AttackMap + NetSessionSettings + UboatUpgr + PeriscopeView + SH3Commands | 1 | 654,072, Action |
| ConfigureMan + ContactSettings + MisConsole + Awards + CareerHist + CareerNew + Museum | 1 | 619,256, Draw |
| MisEvTrigObj + MisTDC + NetSettings + IngameOptions + MissionOrder + Museum + SH3Commands | 1 | LNK2005 + LNK2019 (below) |
| MisTDC + NetSettings + GuiEventCamera + MissionOrder + Museum + SelMission + SH3Commands | 1 | LNK2019 (below) |
| CampaignUtils + MisTDC + SelMission | 2 | 799,968, Refresh478 + MUList |
| ConfigureMan + MisTDC + UboatUpgr + PeriscopeView | 2 | 718,970, Refresh478 + GetClassID |
| score-1 seed + Console + SelMission | 2 | 644,630, no base flip; new groups: `CPageConsole::Back` beats `$icf_477500` (RadioMessages' copy), PersFiles' Refresh -> CPageLogs::Refresh |

**Source changes needed (link failures).**
1. **MisTDC + SH3Commands**: MisTDC.cpp:447 declares `void PlayGameSound(int,int,int,int)` for 0x50fa20, which is
   SH3Commands.cpp's `bool SendCommand(int,int,int,int)` (SH3Commands.h:136). With SH3Commands full nothing defines
   `?PlayGameSound@@YAXHHHH@Z` (LNK2019 from CTDC::SelectTube). Use SendCommand.
2. **MisEvTrigObj + Museum**: MisEvTrigObj.obj (and, in that set, RadioReports.obj) defines `IsSubmarineType` /
   `IsSurfaceType` / `IsAirType(int)` as COMDATs from SimData/SimExternalData.h's inlines (same signatures), while
   PageMuseum.cpp defines them out of line (0x4672e0/0x467300/0x467320): LNK2005 when both are full. The original calls
   Museum's copies: the sh3.exe TUs should not see the inline versions (rename or guard them in SimExternalData.h).
3. **MisUnits** (also fails fullcheck: order 0x4b9e90): unresolved `CMisDestroyedList::Clear/Link/Add`
   (MisUnitsConfig.h:114, addresses 0x4c81c0/0x4c8200/0x4c83b0) are MisUnitsDestroyed.h's `CDestroyedUnits::Clear`,
   `Add(CDestroyedUnit*)`, `Add(char*,...)`: one class. `SShowSweep::Message` (MisUnits.cpp:32, vtable 0x52122c) is
   PageGame's `CMessageFinder` (PagesF_ext.h:90): one class/name.

**Next levers.** The three source items (each removes a link failure from score-1 sets); the 97,817-byte set (two
name-level flips: CPageCredits vs CPageNetLogin Action, PageLoadCareer's `~CReplayList` vs PageReplay's) as a seed;
check why the model misses the MUList flip there (LoadInMission's new CSaveEntry overrides add a first-definer carve?).

## Handover (2026-11-13, after the TU splits: FULL_DATA_ANCHOR, the same-address model rule, a 954-byte zero set)

**State.**
* Default build: **951 bytes** (the 50 IAT slots); `SH3_PHANTOM_FIT=1`: **0 bytes**. No FITTED ICF node, no new link
  device; 13 fold groups on the original survivors. Full members **37** (unchanged: no set reached 951). Measured on
  three source states (after CareerUtils/CampaignUtils; after the pb26 Mission splits MisTDC/MisTargeting/
  ContactSettings/CrewAI; after pb27 MisUnits + MisContacts 49/49): all three default images are byte-identical, so
  TU splits move nothing in the image (layout places CareerUtils 0x43deb0.. and CampaignUtils 0x4445d0.. as their
  TU-map rows; FindCrewSlotForQual's CampaignUtils COMDAT is discarded for CareerUtils' blob copy).
* From source (hybrid_coverage.json, default link): **894,990 of 1,163,146 `.text` bytes (76.95%)** (892,186
  spliced, 98,066 in full members); test_hybrid_build's bound 873000 -> 886000.
* fullcheck on fresh private objects: **91 OK** (+ CampaignUtils, MisEvTrigObj, MisTDC, ContactSettings, MisContacts).
* Tests: `test_relink_sh3exe` **18 passed, 1 xfail** (+5: `FullDataAnchor`).

**Layout rule (layouts/sh3exe.py, `FULL_DATA_ANCHOR`, `SH3_FULL_DATA_ANCHOR=0` off; link-level, no device).** A full
member's object .data/.bss is placed where its own code's references put it: every DIR32 reference of a reported
MATCH function to a symbol of the object's one plain section gives start = original target - symbol offset - addend
(`_full_data_anchor`, all must agree). In `_fit_full_sizes`: (a) when the anchor lies below the partition start and
the bytes between carry no reference from the member before (a blob), they become the full member's, the end then
follows the object size; (b) a full member with no range at all gets [anchor, anchor+size) when that is exactly the
tail of the blob before it. Cases: (a) the sh3commands link variables (`g_CameraCmdLink` 0x630cd0 heads CameraCmd.obj's
.bss; only SH3Commands' .data table points to it, so the isotonic split gave it to SoundCmd): with CameraCmd and
SH3Commands full the SoundCmd blob and CameraCmd.obj both defined it (LNK2005) and nothing defined `g_VoiceCmdLink`
(LNK2001); now CameraCmd .bss 0x630cd0-0x630ce8, VoiceCmd from 0x630ce8. (b) NetSettings' .bss 0x547000-0x54707f
(0x80) was the tail of G.SH3_Game's: with NetSettings full its .bss was linked on top (+0x80, every later .bss
address shifted: most of the old score-1 set's 658,690 bytes). For the 37 default members every anchor equals the
partition start (checked); default image unchanged.

**Model rule (tools/icf_compose.py `same_address`, and run_members.py).** A base group whose survivor `$icf_<va>`
(a blob carve) is replaced by a promoted member's own copy that its report puts at <va> inside that member is kept
(same bytes, same address, only the selected name differs). Case: with Logging full `CLogEntry::GetClassID`
(0x4b7940) is selected instead of `$icf_4b7940`; the old model scored every Logging set +1 and run_members counted a
GetClassID flip (real link of CampaignUtils + Logging + AttackPeriscope: 3,504 bytes, the group at 0x4b7940).

**Singles** (`s43_*`, 53 fullcheck-OK non-members on the 37 base): 43 link at the original size; +0x1000:
GameInfoSensor, VoiceCmd, SaveMsgs, NetClassament, NetLobby, NetResults, NetSession, Status; LNK2019: MisEvTrigObj
(`CMissionState::Check`), MisTDC (`ComputeFiringSolution`, `GetTrackedPosition`) (source items below). MisContacts
(`s44`, fresh sources): original size, 8 flips. The singles' images were identical across the TU splits.

**Searches (beam 240, one process at a time).** Seeded from the score-1 set (depth 4): best 2 (+ MenuCtlFactory +
Academy + PersFiles + RecognitionManual; + CameraCmd + Museum + RecognitionManual + SelMission). Unseeded (depth 8,
old model): no zero set. Unseeded with `same_address` (depth 8): **one zero set**. Real links (flips after the
same-address rule):

| set | bytes | flips |
|---|---|---|
| **CampaignUtils + ContactSettings + Logging + MenuCtlFactory + Museum + RadioMessages + UZO + PeriscopeView** (score 0) | **954** | none; 3 bytes: CLogEntry vftable slot 2 (below) |
| score-1 set + CameraCmd + Museum + RecognitionManual + SelMission | 7,781 | none of the 13; `??_GCameraCmdClass` beats `$icf_513a60`, CameraCmd .rdata order |
| CampaignUtils + Logging + AttackPeriscope (also + ObsPeriscope variant) | 3,504 | RefreshSM |
| ConfigureMan + MenuCtlFactory + NetSettings + CareerHist + CareerNew + LoadInMission | 24,703 | RefreshSM, MUList |
| Logging + CareerNew + RadioMessages + RecognitionManual + UZO (and + ConfigureMan/ContactSettings/Museum/NavalAcademy/SH3Commands) | 79,4xx | ActionNL |
| score-1 set (ConfigureMan + NetSettings + AttackMap + NetSessionSettings + UboatUpgr + PeriscopeView + SH3Commands) | 654,072 | Action (`?Action@CPageGuiReplay` beats `$icf_476980`) |
| score-1 set + PageMissionOrder (the other owner of CPageFore::Action's body) | +0x1000 | 11 |
| 20 more score-1/2 sets | 0.6..1.1 M | 1..2 each, all as modelled |

The model (with the new rule) was exact on every set checked. Seeded from the 3,504 set (depth 4): best 2.

**Source changes needed.**
1. **CLogEntry::IsKindOf** (Mission/Logging.h): the original CLogEntry vftable 0x529ef8 slot 2 is 0x456ee0 (the folded
   `id == -1 || IsKindOf` body), ours inherits `sAutoList::IsKindOf` (Kernel thunk 0x517f70). Add
   `virtual bool IsKindOf(unsigned int id) { return id == 0xffffffff || sVirtual::IsKindOf(id); }` as
   PageReplay.h's CReplayEntry. Then re-link the zero set: it is the only difference left (the new copy joins the
   0x456ee0 group, so check its survivor). vftable_check did not report this slot.
2. **MisEvTrigObj**: `CMissionState::Check` (GameShared.h:481, used by Game/PageSaveInGame/MisUnitsConfig) and
   `CMissionMgr::AreObjectivesComplete` (MisUnitsConfig.h:268) are the same function 0x4b5d20; one class/name.
3. **MisTDC**: `ComputeFiringSolution(CTubeSystem*, ...)` (MisEvTrigObj.h:297) vs the defining TUs' `STorpTubes*`
   (ContactSettings/CrewAI/MisFight) and `GetTrackedPosition(CEarthCoords*)` unresolved: one declaration each.
4. **CameraCmd**: the "CameraCmd" literal is emitted right after the first vftable (0x532454); the original has the
   second vftable, then the `.h` path, then "CameraCmd". Plus `??_GCameraCmdClass` vs `$icf_513a60` (a sort race).
* TU-map .rdata starts (MisSelection, MisNet, SM_Mission, gameinfo, Sensors, MisUnitsConfig/MisUnits): the layout
  reads only the code range of TU-map rows (tu_map_ranges); its .data/.rdata/.bss partition comes from references,
  so these rows do not change the link. Plain unreferenced header constants (-1000.0f) heading a TU go to the member
  before in the partition (MisSelection's .rdata ends 0x52a038, MisUnitsConfig 0x52a038-0x52a0d8, MisUnits from
  0x52a0d8, MisNet from 0x52ab80); FULL_RDATA_HEAD moves such a head when its member is full.

**Next levers.** Item 1 then re-link the zero set (likely 951: promotes 8 members, 37 -> 45); items 2-4 add MisEvTrigObj,
MisTDC, CameraCmd as candidates; rerun singles + the same_address search on the new base.

## Handover (2026-11-12, latest: Museum layout fix, three layout rules, the search-model race, 37 members)

**State.**
* Default build: **951 bytes** (the 50 IAT slots); `SH3_PHANTOM_FIT=1`: **0 bytes**. No FITTED ICF node, no new link
  device; 13 fold groups, every survivor the original copy. Full members **37** (unchanged: no set reached 951).
  The default image is byte-identical with the three new rules on or off (`SH3_INIT_DATA_POSITION=0
  SH3_FULL_DATA_ALIGNED=0 SH3_VFTABLE_FULL_SYMS=0`) and before/after the ord12 sources (PageNetSync/NetSession/MisNet).
* From source (hybrid_coverage.json, default link): **881,233 of 1,163,146 `.text` bytes (75.76%)**, unchanged.
* fullcheck on fresh private objects: **86 OK** (+ KeyCmd, SaveMsgs, PageNetSync, PageNetSession).
* Tests: `test_relink_sh3exe` **13 passed, 1 xfail** (+2: `FullDataAligned`).

**Layout changes (layouts/sh3exe.py; link-level, no device).**
1. `INIT_DATA_POSITION` (in split_piece's INIT_DATA_EVIDENCE): an uncovered initializer / atexit dtor whose data no
   member's code references goes to the member owning the data's *position* (the nearest code-referenced
   .data/.bss item at or below it, as the isotonic data split assigns it), instead of being absorbed into the $yc/$yd
   item before it. Case: 0x51b2c0 (`$E`, constructs 0x547510), dtor 0x51c8b0, XCU 0x53b17c now belong to
   **PageEffects** (.bss 0x547420..), not PageMuseum: Museum `$yc` 0x51b2a0-0x51b2c0, `$yd` 0x51c8a0-0x51c8b0, XCU
   0x53b178-0x53b17c.
2. `FULL_DATA_ALIGNED` (in `_fit_full_sizes`): a full member's .data/.bss starts at its object section's alignment
   (COFF characteristics, `FULL_DATA_ALIGN`); unreferenced bytes below go to the member before. Museum .bss
   0x5472f0-0x54741c (g_MuseumIni 0x12c, 8-aligned) instead of 0x5472ec-0x547418; PageEffects from 0x54741c (its
   first item 0x547420 lands at its original address; SingleMission keeps 0x5472e8-0x5472f0). In the Museum single
   g_MuseumIni maps to 0x5472f0, PageEffects' d_547420 to 0x547420, and the `$yc`/`$yd` bytes equal the original's
   up to the code shift (+0x60 from the flipped groups).
3. `VFTABLE_FULL_SYMS` (vftable_icf_carves): a vftable referenced only by an unreported inline ctor or a static
   function (`$E1`) is located through full_object's symbol map. KeyCmd: `??_7KeyCmdClass` 0x5329e8 (its `$E1`
   0x51bca0 inlines the ctor), slot 0 -> 0x513a60, the `??_G` copy the original folded into; the carve
   `$icf_513a60` now exists and **KeyCmd's single links at the original size** (was +0x80 `.text`, `??_GKeyCmdClass`
   surviving). The same carve appears for CameraCmd/VoiceCmd/MenuCmd/SoundCmd (`??_G<X>CmdClass` -> 0x513a60, VoiceCmd
   Execute -> 0x516150); there the member's copy wins the group (a sort race, VoiceCmd now +0x1000).
4. Full-member phantoms: a phantom the full object references itself (either spelling) gets no stub. PageNetSession
   references all 55 of its phantoms (`??0bad_cast@@QAE@ABV0@@Z` through the import library thunk), and the blob
   anchor `_itoa` is not in the object, so the stub insertion raised "anchor __imp___itoa is not referenced".
   A `SH3_PHANTOM_FIT` decoy is exempt: it names its anchor, which the object references (E.input's
   `?EngAlloc`), and it must keep its stub node in the ICF array (without the exemption the fit variant flipped 9
   groups, 1,083,079 bytes). PageNetSession's single now links: +0x1000 (above).
* `run_members.py` WANT also checks the three 37-base groups (GetClassID, IsKindOf, MUList).

**Search-model finding (procedure).** Two `icf_compose_search.py` processes over the same run directories race in
`icf_promote._extract` (msvcrt members extracted into `<run>\_libx`): the model then misses objects (`('new',
'__matherr')` in every score) and the single scores were wrong (UboatUpgr 11 instead of 3). That explains "the
37-base model misses" of the previous handover. **Run one search at a time** (or after the `_libx` dirs exist).
With one process the model was **exact on all 15 sets real-linked this pass** (every predicted flip, no other).

**Singles on the 37 base** (`s39_*`, 49 candidates, with the rules above): 41 link at the original size; +0x1000:
GameInfoSensor, SaveMsgs (TSaveNetMsg/TSaveMsg/TObjectCreator instantiations survive: their groups pick SaveMsgs'
copy over `$icf_412db0`/`$icf_4e4270`/`$icf_4c5e90`/`$icf_4ba790`), NetSession (TListModel<CNetPlayerInfo> and
vector/sort templates survive, `.xdata$x` +0x198, `.data` +0x60), NetLobby, NetResults, NetClassament, Status,
VoiceCmd. Lowest model scores: UboatUpgr 3 (Action/Draw/GetClassID), Console 4, ConfigureMan 5, RecognitionManual 5.

**Composed search** (beam 240, depth 8, unseeded): no zero set. Real links (all at the original size, flips =
the model's):

| set | flips |
|---|---|
| GuiEventCamera + Museum | Action, GetClassID |
| IngameOptions + Museum + RadioMessages | Action, RefreshSM |
| AttackMap + CareerNew + PeriscopeView + SH3Commands | GetFont, Action |
| ConfigureMan + Awards + CareerHist + Museum | Draw, IsKindOf |
| Logging + MenuCtlFactory + Museum + SH3Commands | ActionNL, GetClassID |
| KeyCmd + NetSettings + CareerNew + IngameOptions | Refresh478, RefreshSM |
| KeyCmd + NetSettings + GuiEventCamera + IngameOptions | Refresh48f, IsKindOf |
| Logging + CareerNew + RadioMessages + RecognitionManual + UZO | ActionNL, GetClassID |
| ConfigureMan + MenuCtlFactory + NetSettings + CareerHist + CareerNew + LoadInMission | RefreshSM, MUList |
| Academy + CareerNew + IngameOptions + Museum + UZO + SH3Commands | Refresh48f, RefreshSM |
| **ConfigureMan + NetSettings + AttackMap + NetSessionSettings + UboatUpgr + PeriscopeView + SH3Commands** (score 1) | **Action** only |
| MenuCtlFactory + GuiEventCamera + Museum + PersFiles + UboatUpgr + PeriscopeView + SH3Commands | OnClose, Refresh48f |
| NetSettings + Academy + CareerHist + IngameOptions + RecognitionManual + SelMission + UboatAces | OnClose, ActionNL |
| ConfigureMan + MenuCtlFactory + GuiEventCamera + IngameOptions + Museum + SelMission + UboatAces | Refresh48f, ActionNL |
| ConfigureMan + NetSettings + GuiEventCamera + NavalAcademy + RadioMessages + RecognitionManual + UZO | Draw, Action |

Seeded from the score-1 set (beam 240, depths 1..3, with PageNetSync added to the candidates; stopped at depth 3):
best supersets score 3 (+ Academy + RadioMessages; + CareerNew + NavalAcademy + UZO), none better than the seed.

**Next levers.** The score-1 set flips only `$icf_476980` (CPageFore::Action's group): a seed for deeper searches;
GameInfoSensor/SaveMsgs/NetSession need their template instantiations to lose their groups (sort races, as the
slot pair: other owners of the same bodies full, or none); VoiceCmd/CameraCmd's `??_G<X>CmdClass` vs `$icf_513a60`
likewise.

## Handover (2026-11-12, later: 33 -> 37 full members, the GetClassID/IsKindOf slot pair)

**State.**
* Default build: **951 bytes** (the 50 IAT slots); `SH3_PHANTOM_FIT=1`: **0 bytes**. No FITTED ICF node, no new link
  device. Fold groups **10 -> 13**, every survivor the original copy. Full members **33 -> 37**: + **PageReplay,
  PageSaveInGame, PageSingleMission, PeriscopeState** (layouts/sh3exe.py FULL_MEMBERS, run_members.py DEFAULT). The
  37-member image is **byte-identical** to the 33-member one (cmp: 0 bytes). vftable_check on the four objects: 0.
* From source (hybrid_coverage.json, 37-member default link, sources after the Game/NetSettings boundary move):
  **881,233 of 1,163,146 `.text` bytes (75.76%)** (878,429 spliced, 98,066 in full members; the 33 members on the
  same sources: 880,446). test_hybrid_build's bound 870000 -> 873000.
* fullcheck (build/ra/fullcheck.py on fresh private objects): **81 OK** (+ NetSettings, SoundSM after the boundary move).
* Tests: `test_relink_sh3exe` **11 passed, 1 xfail** on the 37-member layout.

**Singles on the 33 base** (`s36_*`, after the boundary move; Museum and MissionOrder left out after failing in a
first round, below): 39 of 46 link at the original size (+0x1000: VoiceCmd, Console, NetClassament, NetLobby,
NetResults, Status; NetSettings LNK2019); flips 3..9 (PeriscopeState, Awards, MisConsole 3; PeriscopeView 6,
RecognitionManual 7). Searches: beam 240 depth 6..8 unseeded and seeded with Replay + Logging: no zero set.
**The promoted set.** The unseeded search on the 33 base gave
Replay + SaveInGame + SingleMission + PeriscopeState score 1 at depth 4. Real link: 951, image identical to the base.
New groups, all on the original copies: `CReplayEntry::GetClassID` -> `$icf_4b7940` (Logging's CLogEntry copy),
`CReplayEntry::IsKindOf` -> `$icf_456ee0` (PageUboat's), `~CMissionUnitList` -> `~CReplayList` (0x4708c0, the
binding the earlier source item predicted). The model's one point was the merr pair: link.log now names `__matherr`
as the selected symbol (`__setargv` before); both are at 0x517af6 in both maps and the images are the same. So:
* `run_members.py` counts the merr group as kept whichever of the two names is selected;
* `test_icf_survivors_without_fitted_nodes` normalises that pair, expects 13 groups (+ the three above);
* `icf_compose.evaluate` ignores a survivor change inside `EQUIV_SURVIVORS = {'__setargv', '__matherr'}`. This is a
  scoring rule of the search model only (measured above), not a link device; it changes no link.

**Slot pair (task 2).** The owners of the {-1, IsKindOf(-1)} pair that can be full are Replay and Logging only, plus
LoadInMission (fullcheck OK on fresh objects; 11/11). PageUboat (67/73), LoadCareer (9/12), MapTools (95/99) and
gameinfo (151/156) are not all-MATCH. Real links on the 33 base:

| set | result |
|---|---|
| Replay + Logging | 961,292; GetClassID survivor = Logging's 0x4b7940 (original), **IsKindOf = Replay's copy** (the `$icf_456ee0` carve loses), 8 base groups flip |
| Replay + Logging + LoadInMission | 678,189; **both survivors original** (+ `CPageLoadInMission::Refresh` -> `CPageReplay::Refresh`, `ShowLoadError` -> `$icf_46a3d0`, LoadCareer's), Draw/Action/Refresh48f/ActionNL flip |
| Replay + Logging + NavalAcademy + SingleMission | both survivors original; OnClose/RefreshSM flip |
| Replay + Logging + CareerNew + PeriscopeState | both survivors original; SetFont/Refresh478 flip |
| + LoadInMission on either of the two above | 7 / 6 flips |
| Replay + SaveInGame + SingleMission + PeriscopeState | **951: promoted** (Logging not needed: its blob carve `$icf_4b7940` wins) |

So the original survivors come back without the other owners full: the slot pair is the same sort race as every
other group, not a missing-owner problem. Seeded search (Replay + Logging, beam 240, depth 6) found no zero set
(best 1 at depth 5: + IngameOptions + RadioMessages + RecognitionManual + SaveInGame + UZO, which fails LNK2019,
below). On the 37 base Logging + LoadInMission flips 6 groups.

**Singles on the 37 base** (`s37_*`, 42 candidates): 37 link at the original size (VoiceCmd and Console now do; the
+0x1000 ones: NetClassament, NetLobby, NetResults, Status; NetSettings LNK2019). Flips 2..8 (UboatUpgr 2: Draw/Action;
ConfigureMan, PeriscopeView, GroupComStatus 3). Composed search (beam 240, depth 8; and seeded with Logging, depth 6):
**no zero set**. Best: score 1 at depth 4 (NavalAcademy + PersFiles + RadioMessages + PeriscopeView), then 2..3 at
depths 5..8; seeded, score 1 at depth 6 (ConfigureMan + Logging + MisConsole + Awards + GuiEventCamera + NavalAcademy
+ UboatUpgr). Both real-link at the original size with **4 and 6 flips**: the 37-base model misses (on the 33 base
the three score-1/2 sets it predicted real-linked exactly: NavalAcademy + SelMission + UboatAces GetFont; Replay +
Logging + NavalAcademy + SingleMission OnClose/RefreshSM; Replay + Logging + CareerNew + PeriscopeState
SetFont/Refresh478).
**GameInfoSensor** (fullcheck OK late in the pass, 36/36 with GameInfoSensor.cpp's FITTED `GIS_EMIT_ORDER`): its single
on the 37 base is `.text` +0x90 (image +0x1000) and flips 7 groups. Extra code: `?vf03@?$TObjectCreator@VCGameInfoTorpedo@@
$0IMKA@@MsgNet@@UAEXXZ` survives as a COMDAT at 0x401830 (the start of `.text`), and `CGameInfoTorpedo::GetClassID`
survives at 0x500d70 inside the member while the original has only the Class copy at 0x500c00 (the report binds only
`CGameInfoTorpedoClass::GetClassID`). Both are bodies the original folded into other copies; not a candidate yet.

**Link failures (source items).**
1. **PageMuseum** (fullcheck OK): LNK2019 `?g_MuseumIni@@3VCIniFile@@A`. It is Museum's own `.bss` 0x5472f0-0x54741f
   (0x130 bytes, the whole `.bss` range of the member) and only declared `extern` (PagesI_ext.h:132). Define
   `CIniFile g_MuseumIni;` in PageMuseum.cpp with its dynamic initializer/atexit as the original has them.
2. **PageMissionOrder** (fullcheck OK): LNK2019 `?g_LineHeight@@3HA`, `?g_ObjectiveColors@@3PAIA`. Its `.data`
   0x53cbd0-0x53cbdf is `g_ObjectiveColors[3] = {0x3d2a9cff, 0x207220ff, 0xb72222ff}` then `g_LineHeight = 5`
   (original bytes), both only `extern` in PageMissionOrder.cpp. Define them in that order.
3. **NetSettings** (fullcheck OK after the move): LNK2019 `d_51f630` from the NetLobby/NetSession/ComLobby blobs.
   0x51f630 is `??_7INetEventSink@@6B@` = {0x51781e `_purecall`}, NetSettings' third `.rdata` item (after "Ubi.Com",
   "Multiplayer", before "ShowNamesOnTorpedos"): the original NetSettings.obj emits INetEventSink's vftable (a
   first-definer COMDAT, e.g. from an inline INetEventSink ctor used in NetSettings.cpp); ours does not.
4. **CLogList (PagesF_ext.h:223)**: `CLogList::Get(int)` is bound to 0x4b7e20, which is `CLogbook::GetEntry`
   (Logging). With Logging full nothing defines `?Get@CLogList@@QAEPAUCLogMessage@@H@Z` (LNK2019 from
   RadioMessages.obj, LNK2001 from the PageLayout blob) whenever RadioMessages is full too. Use Logging.h's
   CLogbook/CLogEntry in RadioMessages/Layout (one class), then check their code bytes.

**Procedure note.** My first two search processes imported the layout without a private `BUILDTUS_OUT`, so they
compiled into the shared `E:\SH3\build\tus` (one crashed on an empty object from the race). Both were stopped and
rerun with private dirs; always pass `BUILDTUS_OUT` to `icf_compose_search.py` (it imports sh3exe via `placed_in`).

**Next levers.** The four source items (each adds a candidate); then a fresh singles + search round on the 37 base
(about 70 min for the singles at 4 parallel, 5..10 min per search depth at beam 240). Real-link the score-1/2 sets:
the model was exact on the 33 base but missed twice on the 37 base (compare the real link's carves with the
composition, as for the earlier CareerHist + Replay + Settings misses). The 37-base low-flip singles to start from:
UboatUpgr (Draw/Action), ConfigureMan, PeriscopeView, GroupComStatus (3).

## Handover (2026-11-12, after the four source items: 29 -> 33 full members, IsPeriscopeRaised ownership)

**State.**
* Default build: **951 bytes** (the 50 IAT slots); `SH3_PHANTOM_FIT=1`: **0 bytes**. No FITTED ICF node; 10 fold
  groups, every survivor the original copy. Full members **29 -> 33**: + **MisSelection, GameplaySettings, NetMain,
  Videosettings** (layouts/sh3exe.py FULL_MEMBERS, run_members.py DEFAULT). CPageVideosettings::Refresh joins
  CPageSettingsMenu::Refresh (0x451f30, the original survivor). vftable_check on the four objects: 0.
* From source (hybrid_coverage.json of the 33-member default link): **878,484 of 1,163,146 `.text` bytes (75.53%)**
  (876,023 spliced, 87,026 in full members; 29 members on the same sources: 877,633). test_hybrid_build's bound
  860000 -> 870000; `test_icf_survivors_without_fitted_nodes` expects Videosettings' Refresh in the 0x451f30 group.
* Tests: `test_relink_sh3exe` **11 passed, 1 xfail** on the 33-member layout.

**Sets (task 1), 29 base, current sources** (all link at the original size; the four source items work: MisSelection
links, no LNK2019):

| set | real link |
|---|---|
| z6a MenuCtlFactory + AttackPeriscope + NetMain + ObsPeriscope + Replay + Videosettings | 1,105,583: OnClose/merr/Draw/Refresh48f/Refresh478 flip; CReplayEntry GetClassID/IsKindOf and AttackPeriscope `??_G` survive (new groups on the wrong copy) |
| ConfigureMan + CareerNew + Console + IngameOptions | Draw flips (the model's score-1 prediction exactly) |
| ConfigureMan + Logging + Awards + UZO | Action flips (as predicted) |
| MenuCtlFactory + NetMain + Replay + Videosettings | OnClose/merr/Draw/RefreshSM flip |
| MisSelection + GuiEventCamera + PersFiles | Refresh478 flips (as predicted) |
| ConfigureMan + MenuCtlFactory + MisSelection + Academy + NetSessionSettings + Replay | 6 flip |

None promotable as such. **Why z6a broke:** CReplayEntry's new GetClassID (4 bytes, 0 relocations) and IsKindOf (33
bytes) are real COMDATs now. In sh3.exe the same {-1, IsKindOf(-1)} slot pair is shared by nine vftables (PageUboat
0x522044/58/6c, LoadCareer 0x5230f8, Replay 0x523a60, LoadInMission 0x523b40, MapTools 0x529408, Logging 0x529ef8,
gameinfo 0x52dea8): nine copies of each body in the original array, survivors 0x4b7940 (Logging) and 0x456ee0
(PageUboat). With only Replay full the run holds Replay's copy and the `$icf_` carve, and the unstable qsort puts
Replay's first. The source item is right (the slots name the folded bodies); the survivors come back only with the
other owners' copies in the array (Logging and gameinfo, or none of them), i.e. a set question, not a source one.

**Singles + search (task 2).** `s31_*` (45 fullcheck-OK non-members on the 29 base; 37 link at the original size,
every one flips 3..9 groups, SH3Commands 3). Composed search beam 80 depth 10: no zero set (best score 1: the five
score-1 sets above plus deeper ones). Beam 240: **one zero set at depth 4, MisSelection + GameplaySettings + NetMain +
Videosettings; real link 951, all ten groups original: promoted.** No zero superset of it at depths 5..6.
`s34_*` on the 33 base (41 candidates): 35 link at the original size (+0x1000: LoadInMission, Console (new: its Back
override wins the `$icf_477500` group over CPageFore::Back, +0x80 `.text`), Status, NetLobby, NetResults,
NetClassament, VoiceCmd; MenuCmd and CameraCmd now link at the original size); singles flip 3..9 (Awards, MisConsole 3).
Composed search (beam 240, depth 8): **no zero set** (best score 1, e.g. NavalAcademy + SelMission + UboatAces at
depth 3: real link GetFont flips, as predicted; ConfigureMan + Academy + NetSessionSettings + SaveInGame +
SH3Commands; AttackPeriscope + CareerHist + IngameOptions + RadioMessages + UboatAces + SH3Commands). The beam-80
search missed the 29-base zero set, so use beam >= 240 from now on (about 10 min per depth).

**IsPeriscopeRaised 0x473850 (task 3): its own TU, between PageHelp and PageNavigationMap.** Evidence:
* Its only reference in the image is the call at 0x473a40 in PageNavigationMap Draw (rel32 scan; no absolute pointer
  anywhere). It reads only g_pGame (0x5449b0) and the pooled 0.0f 0x51daac (first-definer COMDAT of an early TU), so
  an object holding it alone contributes nothing but this `.text` (no `.rdata`/`.data`; Help's `.rdata` 0x523f58..
  0x52406b and NavMap's 0x52406c.. are contiguous, consistent with an empty contribution between them).
* PeriscopeView inlines the same body three times (0x4b0f70.., 0x4b2096.., 0x4b2630..), so it is a helper shared
  across TUs, defined out of line once.
* The definition sets eax (`mov eax,1` / `xor eax,eax`: an int/BOOL return) while Draw tests only `al`: the caller saw
  another declaration than the body's TU compiled, which fits a separate TU.
* **Not PageHelp.obj:** PageHelp is a full member and its contribution ends at 0x473850 exactly (SaveScrollOrigin
  0x473840 is 16 bytes, no padding). LoadHelp, RemapText and SaveScrollOrigin are end-phase functions (deferred
  behind `??_G` 0x4736e0, Pages TU_MAP); a plain function appended to PageHelp.cpp is emitted in place, before
  `??_G`, so PageHelp would need another emission device to put it at 0x473850. Nothing in PageHelp calls it.
* **Not PageNavigationMap.obj:** defined there (before Draw, where it is emitted) c2 knows it and Draw changes
  (the sweep agent's 229/229 probe), and defined after Draw it would be emitted after Draw.
* Padding (int3 to 0x473890) is the same within and between objects, so it does not decide.
**Source split implied (for the source agent):** a new TU (name unknown; e.g. `SH3/Pages/PeriscopeState.cpp`) whose
only code is `int IsPeriscopeRaised()` (`// FUNCTION: SH3 0x00473850`), a declaration visible to PageNavigationMap
(keep the `(char)` cast at the call), and **update the TU map rows**: PageNavigationMap `0x473890-0x473fc0`
(TU_MAP_473d00-47f800.md says 0x473850) plus a row for the new TU `0x473850-0x47388f`. The layout needs no change
(report_members takes the new report; members follow addresses), but `tu_map_ranges` grows a member over its TU-map
range, so with the old NavMap row NavMap would start at 0x473850, overlap the new TU and be dropped as "overlapping".
The new TU needs its progress report (re/progress) like any TU. Expect Draw MATCH and a 1/1 TU (a trivially full
candidate: unique bytes, no ICF node of consequence).

**Next levers.** Real links of any zero set of the 33-base search (above); then the IsPeriscopeRaised split and
rerun the singles. The fold-group races are now the whole obstacle: CReplayEntry needs the other {-1, IsKindOf(-1)}
owners (Logging, gameinfo, PageUboat, LoadCareer, LoadInMission, MapTools) full with it, or Replay stays a blob.

## Handover (2026-11-11, night: FULL_RDATA_HEAD, the unblocked sets re-run on the 29 base)

**State.**
* Default build: **951 bytes** (the 50 IAT slots); `SH3_PHANTOM_FIT=1`: 0 bytes. Image unchanged by this pass
  (sha256 of the default link `e1606a79...` before and after the layout change). No FITTED ICF node; 10 fold
  groups, every survivor the original copy. Full members: **29** (unchanged; nothing reached 951, below).
* From source (hybrid_coverage.json of the 29-member default link, current sources): **875,309 of 1,163,146 `.text`
  bytes (75.25%)** (873,133 spliced MATCH functions; full_member_bytes 79,522).
* Tests: `test_relink_sh3exe` **11 passed, 1 xfail** (+2: `FullRdataHead`, the new rule on a synthetic partition).

**Layout change: `FULL_RDATA_HEAD`** (`SH3_FULL_RDATA_HEAD=0` off), `_fit_full_rdata_head`, the converse of
`_fit_full_rdata_tail`. A TU's plain `.rdata` precedes its COMDATs, so a full object's plain `.rdata` section is the
first thing in its contribution. When nothing references it, the isotonic split gives it to the member before; with
that one a blob, the bytes were linked twice (the blob's copy and the object's). Rule: when the member before is a
blob whose range ends at the full member's start s, and the image holds the object's plain `.rdata` bytes (relocated
dwords and inter-section padding masked) at a 4-aligned t in [s - len, s) with no reference evidence in [t, s), the
full member starts at t. An object without a plain `.rdata` section changes nothing, so the default image is unchanged
until the source adds Binocular's head. Measured with the source change simulated on a private object copy (scratch
harness: PageBinocular.obj given a plain `.rdata` section 5.0f with `?g_binocularHead@@3MB` as section 3; not a link
device, nothing in the repo): rule on **951** (the same image as the default), rule off **47,171** (the source agent's
figure). **Safe now: `extern const float g_binocularHead = 5.0f;` in PageBinocular.cpp** as its first `.rdata` item.
The same rule covers PageLayout's 1.5f/5.0f/5.0f head (0x524cc0) when Layout is full.

**Sets (task 2), 29 base, current sources** (singles `s30_*`: the 45 fullcheck-OK non-members, 74 OK in all):

| set | result |
|---|---|
| MisSelection | **LNK2019** (new): `?g_pDeckGunTarget@@3PAUSGunContact@@A` / `?g_pAAGunTarget@@3PAUSGunContact@@A` unresolved (Binocular, MisFight). With the two symbols renamed on a private copy (simulation): links at the original size, 7 flips |
| MisSelection + SelMission | (simulated rename) original size, 5 flips (GetFont/Action/Refresh478/ActionNL/RefreshSM) |
| SingleMission + Replay | links (the ~CMissionUnitList fix works), 757,559: merr/Action/Refresh48f/Refresh478 flip; 11 groups |
| Academy | **links at the original size** (the CLogbook and literal fixes work); 8 flips |
| UboatAces | original size, 6 flips |
| MenuCtlFactory | original size, 4 flips (SetFont/Draw/Action/RefreshSM) |
| UZO (+ simulated Binocular head) | original size, 4 flips (without the head: the same flips) |

Singles: 37 of 45 link at the original size (LoadInMission, CameraCmd, MenuCmd, VoiceCmd, NetClassament, NetLobby,
NetResults, Status +0x1000; MisSelection LNK2019); every one flips 3..9 groups (SH3Commands 3, MenuCtlFactory/
RadioMessages/UZO 4). Composed search (beam 80, depth 10), twice (without and with the simulated MisSelection):
**one zero set**, z6a = **MenuCtlFactory + AttackPeriscope + NetMain + ObsPeriscope + Replay + Videosettings**. Real
link: **1,432**, all ten groups kept and an eleventh on the original copy; not promoted. Both MenuCtlFactory and
Replay are needed (without either the model flips 8..9 groups). The residue (481 bytes over the base) is two source
items, nothing else (`set_datadiff.py`: `.data` 0, `.text` only MenuCtlFactory's references to its own `.rdata`):
* **Menu/MenuCtlFactory `.rdata` order** (0x526eb0..0x527070, 448 bytes). Original: 1.2f 0x526eb0 (read by
  CreateMenuButtonColumn 0x496dcd/0x496f3d), 4 zero bytes 0x526eb4 (no reference), the 99-byte edit-box charset
  "ABC..Zzyx..a0123456789 &+-=_().,;:'\"!?/%%.." 0x526eb8 (CreateMenuEditBox 0x496cd2), then 0.328125f 0x526f30
  (CreateMenuRadioRow), "DATA/Menu/Data/%s", tab12/11/14/13, S_press/S_focus/S_unsel%s, **ar_rt 0x527018, ar_lf
  0x527034** (CreateMenuListBox 0x4972c0..), **Back_1 0x527050** (CreateMenuEditBox 0x496cfe..), **0.24f 0x52706c**
  (ButtonColumn 0x496f27, ButtonRow 0x497097). Ours: 0.328125f, %s, tabs, S_*, Back_1, charset, 0.24f, 1.2f, ar_rt,
  ar_lf. So (a) 1.2f and the charset are the TU's plain head (a `static const float` 1.2f for both ButtonColumn sites
  and a `static const char[]` charset, in that order; whether the 4 bytes after 1.2f are a 0.0f item or the array's
  alignment is for the compile to tell), and (b) ListBox's two strings are emitted before EditBox's Back_1 and the
  0.24f (a function compiled before EditBox that uses ar_rt/ar_lf, e.g. a dead call of an inline, recipe 99, or
  ListBox's literals coming from such an inline).
* **PageReplay.h `CReplayEntry`** lacks the class-ID overrides: `??_7CReplayEntry@@6B@` 0x523a60 slots 1..2 are
  0x4b7940 (`or eax,-1; ret`, the folded GetClassID) and 0x456ee0 (the folded IsKindOf of id 0xffffffff), ours name
  `sAutoList::GetClassID`/`IsKindOf` (Kernel, 0x517f76/0x517f70; 7 bytes at 0x523a64). Add
  `virtual unsigned int GetClassID() { return 0xffffffff; }` and
  `virtual bool IsKindOf(unsigned int id) { return id == 0xffffffff || sVirtual::IsKindOf(id); }` as in PageUboat.h's
  CUboatItem. This adds two code COMDATs to the ICF array (they must fold into 0x4b7940/0x456ee0): rerun z6a after it.

**Source changes needed (evidence above).**
1. PageBinocular: `extern const float g_binocularHead = 5.0f;` (safe now).
2. Mission/MisSelection.cpp: `sUnitContact* g_pGun1Target; sUnitContact* g_pAAGunTarget;` (0x5547f4/0x5547f8) are
   `SGunContact* g_pDeckGunTarget; SGunContact* g_pAAGunTarget;` in every other TU (MisFight.cpp:2032/2094,
   PageBinocular) and in the original's map; one declaration for all three TUs (code bytes should not change; check).
3. MenuCtlFactory `.rdata` order (above). 4. PageReplay.h CReplayEntry GetClassID/IsKindOf (above).

**Next levers.** Items 1..4, then z6a's real link (expect 951 if the two new Replay COMDATs fold into the original
copies), and a fresh singles + search round. The score-1 sets of this search: ConfigureMan + CareerNew + Console +
IngameOptions, ConfigureMan + Logging + Awards + UZO, MenuCtlFactory + NetMain + Replay + Videosettings, and (with
MisSelection) MisSelection + GuiEventCamera + PersFiles, ConfigureMan + MenuCtlFactory + MisSelection + Academy +
NetSessionSettings + Replay.

## Handover (2026-11-11, evening: the source fixes re-run, 16 -> 23 -> 29 full members)

**State.**
* Default build: **951 bytes** (the 50 IAT slots); `SH3_PHANTOM_FIT=1`: 0 bytes (sha256 `a2a7b152...`, the same image).
  No FITTED ICF node. Fold groups: 9 -> **10** (+ `CPageSettingsMenu::Refresh` <- SetPlayerName's), every survivor
  the original copy.
* Full members: **16 -> 29**, two promotions, each a zero set of the composed search whose real link is 951:
  1. 16-member base: **Dials, TerrainPal, UnitUtils, Credits, Exterior, SetPlayerName, Settings** (new: SetPlayerName
     Refresh -> SettingsMenu's 0x451f30, Credits Action -> NetLogin's 0x486a30).
  2. 23-member base: **GunSight, MenuUtils, Binocular, Deckgun, Interior, PatrolHist** (Binocular Action -> $icf_476980,
     Deckgun Refresh -> $icf_478a60).
  vftable_check on all 13 objects: 0. `run_members.py` DEFAULT = FULL_MEMBERS; its WANT adds `RefreshSM`.
* From source (hybrid_coverage.json of the 29-member default link): **869,267 of 1,163,146 `.text` bytes (74.73%)**
  (867,091 spliced MATCH functions; 23 members: 868,647; before: 861,778). test_hybrid_build's bound 835000 -> 860000.
* Tests: `test_relink_sh3exe` 9 passed, 1 xfail on the 29-member layout (insertion-order pin unchanged).

**Layout change (switch, default image unchanged).** `FULL_RDATA_VFRUN` (`SH3_FULL_RDATA_VFRUN=0` off), in
`_fit_full_rdata_tail`: a full object's vftables are all zero in the object (only relocations), so the byte search
for its content end could not see them. In the image a vftable is a run of code pointers, so the object's content
reaches at least the end of the code-pointer run starting at one of its referenced items. With PageUZO full, the
unreferenced 5.0f at 0x524538 now starts Binocular's blob (it had stayed in UZO's range, and the object has no such
item: Binocular 4 bytes early); likewise PageGuiEventCamera -> PageLayout's 1.5f/5.0f/5.0f at 0x524cc0
(`dump_part` with both full: UZO ..0x524538, GuiEventCamera ..0x524cc0). The default partition and image are
unchanged (b16 vs b16v: 0 differing bytes).

**Attribution of the two unreferenced heads (task).** Both belong to the *following* TU:
* 0x524538 5.0f: **PageBinocular's** first `.rdata` item. Its MenuText vftable 0x52453c is read by Binocular code
  (0x4758b3, 0x475b83; Binocular is 0x475870..). UZO's sRefTarget vftable ends at 0x524538, so UZO's own
  contribution ends there.
* 0x524cc0..0x524ccb 1.5f, 5.0f, 5.0f: **PageLayout's** head. Its MenuText vftable 0x524ccc is read by 0x47b744 and
  0x47d281, both PageLayout code (0x47b060..).
* Evidence that they are plain `.rdata`, not `__real@` COMDATs: a COMDAT is kept once, at its first definition, and
  5.0f has the pooled code-referenced copy 0x51fcec (26 references), so no later 5.0f COMDAT can be emitted;
  0x524cc4 and 0x524cc8 are two copies of one value. The three later 1.5f copies (0x529fb0, 0x52aaac, 0x530a04,
  each code-referenced) do not bind to 0x524cc0 either. A TU's plain `.rdata` precedes its COMDATs (Deckgun,
  PeriscopeView, SetPlayerName, NetSessionSettings, Logging, GunSight), so a plain item before a vftable is the
  head of the vftable's owner, not the tail of the TU before it.
* Neither our UZO.obj nor GuiEventCamera.obj has a plain `.rdata` section, and neither Binocular's nor Layout's code
  reads these constants: Binocular passes 5.0f as an immediate (`DrawTargetMark(.., 5.0f, ..)`), and Layout stores
  immediates (`m_590 = 5.0f`, `m_654 = 5.0f`, `m_5ac = 1.5f`).

**Sets (task 1), on the current sources** (several were edited 15:10..15:22 just before the runs):

| set | base | result |
|---|---|---|
| Help + SetPlayerName | 5 | **951**, the base groups kept (strcmpi fix works) |
| SetPlayerName / SH3Commands / + TerrainPal / SetPlayerName + SH3Commands | 16 | 7 / 6 / 7 / 4 groups flip |
| SH3Commands + UZO + AttackPeriscope | 5 | GetFont/Draw flip (data/IAT not examined: the groups do not hold) |
| Logging + MenuUtils + GameplaySettings + NetSessionSettings + UZO | 16 | 4 flip (OnClose/SetFont/GetFont/Refresh478) |
| TerrainPal + MenuUtils + Attack/ObsPeriscope + PatrolHist + Settings | 16 | 4 flip each |
| Dials + Deckgun; GunSight + Videosettings (+ GunSightNames) | 16 | 5; 6 flip |
| PeriscopeView + NetMain + RadioMessages + SelMission | 16 | **3,450**, groups kept; `.rdata`/`.data` now 0, the rest is DrawScale's order break 0x4b1c20..0x4b2623 and PeriscopePage's calls into it (source) |

The source fixes all work where a set's groups hold; the flips are the ICF sort with the new objects, so the
old sets were replaced by a fresh search (task 2).

**Search rounds (task 2).** `s18_*` (55 fullcheck-OK candidates, 16 base; every single flips 3..8, 52 link at the
original size), beam 80 depth 10 (beam 20 depth 7 found none): 9 zero sets. Real links: three at 951 (z1 Dials +
GunSight + Awards + PatrolHist + Settings, z2 the same with CareerHist, z4 promoted), z0 (Dials + MisSelection +
UnitUtils + PatrolHist + SelMission) 57,343, five fail to link (below). Unions of z1/z2/z4: 4..7 flips. `s23_*`
(48 candidates, 23 base; singles flip 3..), same search: 6 zero sets, five at 951 (y0 MenuUtils + Awards +
Interior + SingleMission, y1 the same with CareerHist, y2 ConfigureMan + GunSight + Interior + PatrolHist +
SaveInGame, y3 MenuUtils + Attack/ObsPeriscope + Interior + SingleMission + Videosettings, y4 promoted), y5
57,343. Unions (y3+y4, y3+y0, y3+y1, y0+y4, y1+y4, y3+y0+y4, y2+y4): 5..8 flips each. The model's score-1 sets
real-link with exactly the predicted flip (Exterior + Replay: OnClose; MenuUtils + CareerHist + SingleMission:
Refresh478).

**Source changes needed (binary evidence).**
* **PageBinocular**: one plain-`.rdata` 5.0f as the first `.rdata` item (0x524538), e.g. `extern const float
  g_binocularHead = 5.0f;` before anything else that emits `.rdata` (external linkage keeps an unreferenced const
  emitted, as PeriscopeView's head). Only needed when Binocular's neighbours change; with UZO full the layout now
  places it right (above).
* **PageLayout**: three plain items 1.5f, 5.0f, 5.0f in that order as its first `.rdata` (0x524cc0..0x524ccb), e.g.
  three `extern const float`; GuiEventCamera needs nothing.
* **Mission/UnitUtils**: its `.rdata` is 1.5f (0x529fb0, read by 0x4b82e3/0x4b8315), 2.3561945f (0x529fb4) and -1000.0f
  (0x529fb8), all plain (1.5f has three other code-referenced copies). Our object emits only 1.5f, as a COMDAT
  (`g_fTdcSpreadAngle = 2.3561945f` is a store immediate). In the base the two floats ride in MisSelection's blob
  (FULL_RDATA_TAIL), so any set with **MisSelection** full loses 8 bytes: `.rdata` -8 from 0x52a458 on (the 57,343 of
  z0 and y5). Make all three the TU's plain head (`static const float` for the used 1.5f, `extern const float` for
  the others, in this order).
* **PageSingleMission.h**: `~CMissionUnitList();` is declared out of line and bound to 0x4708c0, which is
  ~CReplayList (an inline COMDAT in PageReplay.h); no object defines `??1CMissionUnitList@@QAE@XZ`. With Replay
  full, any set with SingleMission full fails: LNK2019 in SingleMission's `??_G`, LNK2001 in LoadCareer and
  LoadInMission (z3, z5..z8). The original body was an identical COMDAT folded into ~CReplayList: define it inline
  in the header like ~CReplayList (`while (m_head) delete m_head;` form), then check that SingleMission's code is
  unchanged.
* **PageAcademy** (newly fullcheck-OK) does not link full (29 base, LNK1120): (a) SH3/GameShared.h declares `CLogbook`
  with `virtual bool Load(char*, bool)` / `virtual bool Save(char*)`, so Academy.obj's `??_7CLogbook@@6B@` (0x5237a4:
  0x4b7a80, 0x4b7ca0) names `?Load@CLogbook@@UAE_NPAD_N@Z` / `?Save@CLogbook@@UAE_NPAD@Z`. Logging.cpp defines
  `?Load@CLogbook@@QAEXPBD_N@Z` / `?Save@CLogbook@@QAEXPBD@Z` (Mission/Logging.h: non-virtual `void (const char*..)`).
  The declarations must agree (one class, the same virtual signatures in Logging.h and GameShared.h).
  (b) After that vftable, Academy's `.rdata` holds "Month" 0x5237ac, "Year" 0x5237b4 and "Mission" 0x5237bc, read only
  by later TUs (gameinfo 0x4f764a/0x4f7660.., 0x488072, 0x493e3a): pooled literal COMDATs whose first definition was
  Academy.obj, though no Academy function reads them (probably an inline Academy instantiated that /OPT:ICF folded
  away). Our object lacks them, so gameinfo's `d_5237ac`/`d_5237b4` are unresolved. Find the inline (something that
  reads the "Mission" section's "Year"/"Month") and use it in Academy as the original did.
* **PageUboatAces** (newly fullcheck-OK) links at the original size; alone on the 29 base it flips 6 groups (in the
  `s29_` round).
* Still open from earlier: PeriscopeView's DrawScale order break (see the PeriscopeView set above).

**Docs.** Mission/TU_MAP.md: MisContacts' row now gives `.rdata` 0x529c7c-0x529e3f and `.data` 0x53d088-0x53d0c3 (the
previous handover's finding); the Menu PeriscopeView row was already right.

**Third round, 29 base** (`s29_*`: 42 candidates + UboatAces + Academy; 34 link at the original size, every single
flips 3..; Academy fails, above): beam 80 depth 10 finds **no zero set** (best score 1 from depth 4 on, e.g.
ConfigureMan + CareerNew + Console + IngameOptions, ConfigureMan + Logging + Awards + UZO).

**Next levers.** The source items above (UnitUtils' plain head unblocks every MisSelection set; ~CMissionUnitList
inline unblocks SingleMission + Replay; Academy's CLogbook declaration and literals; Binocular/Layout heads), then
a fresh singles round and search (beam 80, depth 10: the narrower beam 20/depth 7 missed the zero sets; about 45 min
for the singles at 5 parallel, 15 min for the search). The score-1 sets of the 29 search are the nearest; the
model has matched every real link this pass (score-1 sets flip exactly the predicted group). Rerun the singles
after each source batch: the sources move the flips.

## Handover (2026-11-11, new sources: data-only member, the blocked sets re-run)

**State.**
* Default build: **951 bytes** (the 50 IAT slots); `SH3_PHANTOM_FIT=1`: 0 bytes. No FITTED ICF node; the 9 fold
  groups with the original survivors. Full members: 16 (unchanged, see "Sets" below).
* From source (hybrid_coverage.json, default link on fresh objects, after the gameinfo agent's last MATCHes):
  **861,778 of 1,163,146 `.text` bytes (74.09%)**; 860,785 of them are spliced MATCH functions (earlier this
  pass: 842,025 / 841,032).

**Layout / tool changes (each has a switch; the default image is unchanged at 951).**
1. `DATA_ONLY_MEMBERS` (`SH3_DATA_ONLY=0` off): a TU with no function has no match-report code, so
   report_members had no member for it. `Menu/GunSightNames.cpp` (the source agent's new TU: only
   `g_szShellNames` and its four literals) is the member `G.Menu_GunSightNames` right after `G.Menu_GunSight`
   (before ListModelCtl), with `.data` 0x53d078..0x53d088 and `.rdata` 0x529978..0x5299a8 (SS/AA/HE/AP_shell);
   the neighbours lose those ranges at an edge (`_carve_data_only`), and `_check_data_only` checks the
   compiled object against them (no code, `.data` size 16, every `.rdata` item's bytes in the range). It is
   chained at its first section; its blob has no `__fltused` reference (the object has none). Partition
   change: GunSight `.rdata` 0x529974..0x529978 (its own 5.0f only), no `.data`. As a full member it links
   too (byte-identical to its blob).
2. `DATA_TABLE_RUNS` (`SH3_DATA_TABLE_RUNS=0` off), in DATA_PTR_EVIDENCE: a run of `.data` pointer sites at one
   stride whose evidenced sites agree on one owner is that owner's as a whole, with each record's head word
   for stride 8. MisContacts' {flag, letter} table 0x53d088..0x53d0bf: the "V" and "M" entries point at
   strings pooled in earlier objects (no evidence), so its first record had gone to GunSight. Partition:
   MisContacts `.data` 0x53d088.. (was 0x53d094..).
3. `write_coverage` counts a full member/TU with its whole `.text` range (`full_member_bytes`; the old figure is
   `spliced_bytes`); `progress.py` prints both. Why the figure "did not move" with promotions: every full
   member is all-MATCH, so its functions were already counted as splices; the whole ranges add 993 bytes
   (padding, unannotated code). Note: progress.py reads the shared `build\relink\sh3exe` copy, i.e. whatever
   default-dir relink ran last, not a private run.
4. `run_members.py` WANT also checks the three later groups (`Refresh48f`, `Refresh478`, `ActionNL`).
5. `INIT_DATA_EVIDENCE` (`SH3_INIT_DATA_EVIDENCE=0` off), in split_piece `.text$yc/$yd`: an initializer (an XCU
   entry's target) or atexit dtor (pushed by an initializer) that no report covers and no member's code
   references belongs to the member whose code alone references the `.data`/`.bss` it touches; from then on it
   counts as that member's code (XCU entries, data evidence). MenuUtils' `g_MarkerMaterial` initializer
   0x51b270 and dtor 0x51c890 lay in G.SH3_Game's ranges, so with MenuUtils full both copies were linked
   (`.text$yc/$yd` +0x30, a duplicate XCU entry, the 87 `.data` bytes of the first zero set). Partition changes
   (blobs, image unchanged): MenuUtils, PageMuseum and GameInfoSensor get their initializers/dtors/XCU entries
   (0x51b270, 0x51b2a0, 0x51b940; 0x51c890, 0x51c8a0, 0x51ce10), and GameInfoSensor the vftables 0x52fe20..0x52fe68
   (slots 0x500c00/0x501650 are GameInfoSensor functions; read by its initializers 0x51b95c/0x51b9ac), which
   had gone to ConfigureMan. Insertion order: seven Kernel imports (ClearViewport, sRuntimeClass members) are
   now inserted by ConfigureMan/GameInfoSensor themselves, and gameinfo's five EARLY_REFS are no longer
   needed; the load (hint/name) order is the original's as before. `tests/data/sh3exe_insertion_order.json`
   re-pinned for that.
`SH3_DATA_ONLY=1` needs `DATA_TABLE_RUNS` (without it GunSight's `.data` runs past the table and the carve
refuses).
The Logging split has landed (Mission/UnitUtils.cpp; Logging 13/13 and UnitUtils 21/21 fullcheck OK); the
layout needed no change (report_members).

**Sets (task 1).** New base (16 members, layout above): 951, 9 groups. Old blocked sets re-run:

| set | base | result | finding |
|---|---|---|---|
| Dials + Campaign + Deckgun | 9 | **951**, groups original | Deckgun 2.0f fix works; on the 16 base Dials + Deckgun flip OnClose/GetFont |
| GunSight + Campaign + CareerMain + Videosettings | 9 | **951** | GunSight 5.0f + GunSightNames work; on 16: 5 groups flip (+ GunSightNames full: same) |
| Help + SetPlayerName | 5 | 13,695 (was 67,883) | charset fix works; rest is the import load order: **source** (`_strcmpi`, below) |
| SetPlayerName | 16 | 4 groups flip | |
| SH3Commands + UZO + AttackPeriscope | 5 | GetFont/Draw flip | IAT reorder attributed: `_strcmpi` (below) |
| SH3Commands + TerrainPal | 16 | 7 groups flip | same import |
| ConfigureMan + TerrainPal | 5 / 16 | 951 / 7 groups flip | |
| PeriscopeView + NetMain + RadioMessages + SelMission | 16 | 3,542, groups original (+ SelMission Refresh -> 0x451f30) | **source** (PeriscopeView, below) |
| Logging, UnitUtils, both | 16 | 5 / 7 / 3 groups flip | |

Singles on the 16 base (`s17_*`, 55 fullcheck-OK candidates + GunSightNames): none but GunSightNames (a no-op:
951) keeps the groups; every other flips 2..8 (MenuUtils 2: GetFont/Draw). The sources changed since `s16_`
(AttackPeriscope: 1 flip then, 3 now with every new device off: not the layout). Composed search (beam 20,
depth 7; GunSightNames left out) zero sets, real links:

| set | real link |
|---|---|
| Logging + MenuUtils + GameplaySettings + NetSessionSettings + UZO | 7,568 -> **1,516** with INIT_DATA_EVIDENCE, groups original |
| TerrainPal + MenuUtils + AttackPeriscope + PatrolHist + Settings | **1,094**, groups original (+ AttackPeriscope `??_G` -> UZO's 0x475850) |
| TerrainPal + MenuUtils + ObsPeriscope + PatrolHist + Settings | **1,094**, same |

The 1,094 residue is all MenuUtils' `.rdata` order (and the code references to it); the 1,516 adds Logging,
UZO and NetSessionSettings `.rdata` items (below). Seeded searches (Dials + Deckgun, GunSight + Videosettings,
SH3Commands; beam 16, depth 4): no zero set (best score 1). **Nothing promoted**: full members stay 16.

**Source changes needed (binary evidence).**
* **PageSetPlayerName and SH3Commands call `strcmpi`, not `_strcmpi`.** Both objects reference
  `__imp___strcmpi`; the original pulls `_strcmpi` only through OLDNAMES (`OLDNAME_IMPORTS['__strcmpi']`: every
  piece spells the old name), so with either full `_strcmpi` is loaded early: first hint/name difference at
  MSVCR71 entry 331 (after `_itoa`, SetPlayerName) / 338 (after `fgets`, SH3Commands), +12 bytes in the name
  table from 0x53760e, the IAT blocks reordered. Same code; only the spelling (PageSetPlayerName.cpp:83,
  SH3Commands.cpp:43/218/220/464).
* **MenuUtils**: its `.rdata` starts with the double 8.333333e-6 (`__real@3ee179ec9cbd821e`, 0x520aa0, read by
  FormatPosition 0x448aaa/0x448ac6 and by later TUs 0x4a9ac5.., 0x4bc498) before 200.0f/"%.*f%s"..; ours emits it
  after "NO GRID" (0x520ae0). Make it the TU's first `.rdata` item (as for Deckgun's 2.0f; it is the pooled
  copy later TUs bind to, so it stays a COMDAT-able constant: check which form gives that).
* **Mission/Logging**: "Log Entry %d" (0x529ee8, read by 0x4b7aab, 0x4b7c53, 0x4b7ce9) is the first item of its
  `.rdata`, before the vftables (0x529ef0); ours emits it after "Don't know how to load this log entry!!".
* **PageUZO**: 5.0f at 0x524538 is the last item of UZO's `.rdata` (after its vftables, no direct code
  reference in the scan); ours has no own copy, so Binocular's `.rdata` starts 4 early (re-padded at 0x5245e4).
* **PageNetSessionSettings**: "0123456789-+" (0x525ab0, read by 0x48704a) is the first item of its `.rdata`,
  before the vftables; ours emits it after them (like SetPlayerName's charset).
* **Menu/PeriscopeView**: (a) -1e10f at 0x529c2c is its own copy (read by 0x4b1611), after the colour table and
  before "%*[^(](%f,%f).."; ours binds the pooled copy 0x5298b8, so its strings move -4. (b) the known order
  break (DrawScale's local static with a dtor): 0x4b1c20..0x4b2623 differs and PeriscopePage's calls into it
  move. PeriscopeView is not fullcheck-OK until (b) is solved.
* **Menu TU_MAP** (docs only): PeriscopeView's row should not list `.data` 0x53d088-0x53d0bf (MisContacts', above)
  and its `.rdata` ends at 0x529c78/0x529c7c.

**Next levers.** The source changes above, then real links of: Help + SetPlayerName (5 base, expect 951), the
two TerrainPal + MenuUtils sets and the Logging set (16 base: the residue is exactly those `.rdata` items), and a
fresh singles/search round (sources keep moving the singles' flips: rerun `s*` after each source batch).

**Ownership of the {flag, name} table 0x53d088 (task 2): MisContacts.** Evidence: no code references the table
(a scan of `.text` for any dword in 0x53d084..0x53d0c4 finds only 0x53d0c0, `mov eax, 0x53d0c0` in MisContacts'
TObjectCreator<sUnitContact>::GetCreator 0x4b2710). Its own strings "D","W","H","S","R" lie at 0x529c80..0x529c93
(newest first, like GunSight's shell names), strictly between two `.rdata` items only MisContacts code reads:
7.13f at 0x529c7c (CContactsManager::Action 0x4b2963) and the double 0.1 at 0x529c98 (GetRenderPos 0x4b26b8).
An object's `.rdata` contributions are contiguous, so the strings are MisContacts.obj's; had PeriscopeView
(loaded earlier) defined the table, its literal COMDATs would be the kept copies inside PeriscopeView's
contribution. The Menu TU_MAP row for PeriscopeView is off: its `.data` does not include 0x53d088..0x53d0bf
and its `.rdata` ends at 0x529c78 or 0x529c7c (-1000.0f at 0x529c78 has no reference).

## Handover (2026-11-11, data residue of the model-zero sets): + PeriscopePage/CareerMain/Help, + 20mmGun/Campaign/Logs/NetFinal (16 members)

**State.**
* Default build: **951 bytes** (the 50 IAT slots, unchanged); `SH3_PHANTOM_FIT=1`: **0 bytes** (sha256 `a2a7b152...`, the same image). **No FITTED
  ICF node**; 9 fold groups (the 7 + two of the second round), all with the original survivors.
* Full members (16): the 9 of the previous handover **+ Menu_PeriscopePage + PageCareerMain + PageHelp**, promoted as
  a set (zero set of the composed search on the 9-member base; real link 951, the 7 groups unchanged; alone
  PeriscopePage flips OnClose/SetFont/Draw/Action, CareerMain GetFont/Draw, Help OnClose/merr/Draw/Action).
  vftable_check on the three objects: 0 mismatched slots. CareerMain needs change 4 below.
* **Second round, 12-member base** (69 singles `s12_*`; none gives 951; one flip: MenuCmd SetFont, NetFinal merr,
  SelMission merr). Composed search zero sets, real links: Campaign + CareerNew + Logs, ConfigureMan + Campaign +
  UboatUpgr, 20mmGun + Exterior + NetMain, 20mmGun + NetMain + PersFiles, 20mmGun + Campaign + Logs + NetFinal: **all
  951** with the base groups kept and every new group on the original copy (CareerNew/UboatUpgr Refresh ->
  CPageSettingsMenu::Refresh 0x451f30, 20mmGun Refresh -> $icf_478a60, PersFiles Refresh -> $icf_456e50,
  NetFinal Action -> CPageNetLogin::Action); TerrainPal + GameplaySettings + Logs + UZO: 1,066. Their unions do not
  hold (all ten: OnClose/merr/Action flip; the 20mmGun sets together: five flips; the Campaign sets: six), and a
  search seeded with 20mmGun + Campaign + Logs + NetFinal finds no zero extension. **Promoted: 20mmGun + Campaign +
  Logs + NetFinal** (the largest); 9 fold groups now, vftable_check 0. `test_icf_survivors_without_fitted_nodes`
  expects the two new groups.
* **Third round, 16-member base** (65 singles `s16_*`; none gives 951; one flip: AttackPeriscope, ObsPeriscope
  (Draw); MenuUtils now links at the original size, GetFont/Draw flip). One zero set: PeriscopeView + NetMain +
  RadioMessages + SelMission, real link 60,055 with every group kept (SelMission's Refresh joins
  CPageSettingsMenu::Refresh, the original copy): **source** (PeriscopeView, below).
* From source (hybrid_coverage.json of the default link): 805,210 of 1,163,146 `.text` bytes (69.23%).

**Layout / tool changes (each has a switch; the default image is unchanged at 951).**
1. `FULL_RDATA_TAIL` (`SH3_FULL_RDATA_TAIL=0` off), `_fit_full_rdata_tail`: the isotonic `.rdata` split gives
   items no code references to the member before them. After a full member that is wrong when the bytes are
   not in its object. Dials' `.rdata` (all COMDAT constants) ends with "data/menu/cfg/Dials.cfg" at
   0x528f50..0x528f68; 0x528f68..0x528f78 (3.0f and 0.0872665f, each padded to 8, no reference at all) went to
   Dials, so the NavMap blob started 16 bytes late and every later `.rdata` item moved (the 59k of both Dials
   sets: MissionGenerator, gameinfo, the import tables, every IAT value). Rule: the object's content ends at the
   furthest 4-aligned occurrence of one of its `.rdata` sections' bytes (all-zero sections excepted) in the
   range; when nothing after that carries reference evidence and the next member is a blob, the blob starts
   there. Default partition: NetMissionSettings ends at 0x525db4 (was 0x525db8; ComMain's blob takes the 4
   unreferenced bytes), image unchanged.
2. `DATA_PTR_EVIDENCE` (`SH3_DATA_PTR_EVIDENCE=0` off): the converse of SPLIT_DATA_TABLES for `.data`. A first
   `.rdata` pass (code evidence only) runs before `.data`; a `.data` pointer to `.rdata` that no code references
   is evidence for that `.rdata`'s owner, except in a run of pointer sites at one stride (4 or 8) that has a
   code-referenced item in [start-4, end] (VoiceCmd's s_voicePhrases, read by its code at 0x5437b8). GunSight's
   `g_szShellNames` (0x53d078, 16 bytes, no code reference, pointing at its "AP_shell".. strings) had gone to
   NavMap's `.data`, so the full object's copy came after NavMap's blob and `.data` shifted +16 from MisContacts
   on (the GunSight set's `.data` residue); MisContacts' {flag, name} table 0x53d088.. is now MisContacts'.
   Default partition: GunSight `.data` 0x53d078..0x53d094, NavMap 0x53d070..0x53d078, MisContacts 0x53d094..
   (all blobs).
3. `hybrid.py` `HYBRID_DATA_CARVE_REFS` (`=0` off): a data carve's reference to a code carve of the same blob is
   relocated (code-carve to code-carve references stay unrelocated: their count is the ICF key). With
   ConfigureMan + TerrainPal full, PageLoading's vftables ??_SsMaterial@@6B@ (0x526640) and its CIniFile one
   became carves; their slots' references to the ??_G carves were dropped, /OPT:REF removed both ??_G copies
   and `.text` shrank by 32 from 0x493450 (the 537k residue). ConfigureMan + TerrainPal on the 5-member base:
   536,913 -> **951, the six groups original**.
4. `FULL_EARLY_REFS` (`SH3_FULL_EARLY_REFS=0` off; `relink.FullObj.early_refs`, `full_early_refs`): a full member
   keeps the layout's EARLY_REFS, as plain undefined externals (no stub, no ICF node) right after the object's
   own import that precedes them in the import ranks (for CareerMain: after _sscanf). They were added to the blob's refs only. CareerMain
   inserted CxxThrowException .. fseek (code /OPT:REF dropped) before its own _itoa; full, _itoa came last in
   MSVCR71's block (the GunSight set's IAT/name-table residue and 19 `.text` bytes).
5. Tools: `set_datadiff.py RUN BASE [secs]` (differing runs per section against the base link, owner from a
   `dump_part.py` partition, the shift at each run), `dump_part.py OUT [members]` (the partition for a member
   set), `map_moves.py BASE RUN` (where map symbols start to move), `icf_compose_diff.py BASE SET members
   PREFIX` (composed array vs the real link's, node by node, and both folds).

**The model-zero sets of the previous handover (task 1).** Bases have moved since (sources changed: on the
9-member base every single now flips two or more groups), so each set was relinked on the base where its groups
hold, with the changes above.

| set | before | now | finding |
|---|---|---|---|
| Dials + Campaign + Deckgun (9) | 59,232 | 1,002 | layout (change 1); rest is **source** (Deckgun) |
| Dials + RadioMessages | 59,181 (7) | GetFont flips on the 9 base | as above for Dials |
| GunSight + Campaign + CareerMain + Videosettings (9) | 19,641 | 1,007 | layout (2, 4); rest is **source** (GunSight) |
| Help + SetPlayerName (5) | 67,816 | 67,883 | **source** (SetPlayerName); Help is clean (promoted) |
| ConfigureMan + TerrainPal (5) | 572,527 | **951** | link model (3); on the 9 base 3 groups flip |
| SH3Commands + UZO + AttackPeriscope | 13,831 | groups flip on 5 and 9 | **source** (SH3Commands table), see z3 below |

Source findings (binary evidence; the sources are not changed here):
* **PageDeckgun**: the zoom threshold 2.0f is Deckgun's own `.rdata` item at 0x5247e8 (first in its `.rdata`,
  before the vftables at 0x5247ec), read by all eight Deckgun sites (fcomp at 0x477ea8/ec7/f18/f2b, 0x477fbc,
  0x478563, 0x4787c2, 0x478839). Ours compiles it as `__real@40000000`, which binds to PageTorpedo's pooled
  copy 0x51fa6c (40 TUs use that one), so the vftables move up by 4. It must be a distinct object, e.g. a
  file-scope `static const float` (plain `.rdata`) used for every 2.0f in the TU.
* **GunSight**: the original emits 5.0f (`__real@40a00000`, 0x529974) before the four shell-name strings
  (0x529978..); ours emits the strings (from the `g_szShellNames` initializer at line 61) first. Define
  `g_szShellNames` after the first function that uses 5.0f (0x4aed40 area), so the COMDATs are created in the
  original order.
* **PageSetPlayerName**: the 99-byte charset "ABCDEFGHIJKLMNOPQRSTUVWXYZzyx..0123456789 _-\xc4.." is the first
  item of its `.rdata` (0x521a28, vftables from 0x521a8c); ours emits it as a string-literal COMDAT after the
  vftables (SaveScrollOrigin), +8 bytes with the vftable alignment. It must be emitted before the vftables,
  e.g. a file-scope `static const char[]` (plain `.rdata`) used by SaveScrollOrigin.
* **Menu_PeriscopeView**: its `.rdata` starts with an 8-byte head that our object does not emit there: "-" at
  0x529be4 and 5.0f at 0x529be8, then the float table (0x529bf8: 0.5, 0.4, 0.7, 0.4, 0.5, 5.0 ..). Ours puts the
  "-" literal after the format strings (0x529c64) and has no own 5.0f, so its table starts 8 bytes early and
  every later `.rdata` item moves (-8). Like Deckgun's 2.0f, the original's head items are the TU's own
  plain-`.rdata` objects (first in the contribution, not pooled with an earlier TU's equal constant).
  GunSight's 5.0f (first in its `.rdata`) fits the same reading: a plain-`.rdata` constant may be the better
  source fix there than moving `g_szShellNames`.
* **SH3Commands**: `s_crewGroups` (0x5437a0) is {"AnyManeuver", "AnyNavigation", "AnyWeapons", "AnyWatch",
  "AnyRadio", "AnySonar"} in the original (pointers 0x531ed4, 0x531ec4, 0x531eb8, 0x531eac, 0x531ea0,
  0x531e94; the strings lie in reverse, Sonar first); ours lists Sonar first. Reverse the initializer (and
  check GetCrewGroup's index meaning). The z3 links below still reorder the IAT; not attributed yet.

**Next levers.**
1. Source: Deckgun (2.0f), GunSight (5.0f), PeriscopeView (head), SetPlayerName (charset), SH3Commands
   (`s_crewGroups` order). Each unblocks a set whose groups already hold: Dials + Campaign + Deckgun (now on the
   16 base Campaign is full: re-run Dials + Deckgun), the GunSight sets, PeriscopeView + NetMain + RadioMessages +
   SelMission, Help's partner SetPlayerName, the SH3Commands sets.
2. The SH3Commands sets also reorder the IAT (kernel32/Kernel.dll blocks, +12 in the name table) with no import
   added or lost: an insertion-order difference of one of SH3Commands/NetFinal/TerrainPal's objects, not yet
   attributed (compare each object's import order with insertion_order.json, as for CareerMain).
3. The 12-base zero sets not promoted (Campaign + CareerNew + Logs, ConfigureMan + Campaign + UboatUpgr, 20mmGun
   + Exterior + NetMain, 20mmGun + NetMain + PersFiles) were 951 on the 12 base; their remainders on the 16 base
   all flip (CareerNew: 5 groups, ConfigureMan + UboatUpgr: 6, Exterior + NetMain and NetMain + PersFiles: 4;
   Dials + Deckgun: OnClose/GetFont). They need new partners from the next search.
4. Repeat the loop after each source fix: singles (about 55 min for 65 at 5 parallel), search, real links.

**Composed search on the 9-member base** (72 singles, `s9_*`, beam 12, depth 5): zero sets and their real links:

| set | real link |
|---|---|
| PeriscopePage + CareerMain + Help | **951, groups original: promoted** |
| SH3Commands + PeriscopePage + TerrainPal + Replay | groups original, 13,722 |
| SH3Commands + TerrainPal + CareerMain + NetFinal | groups original, 13,716 (SH3Commands table + IAT order) |
| GunSight + TerrainPal + Campaign + CareerMain + NetFinal | groups original, 1,007 (GunSight 5.0f) |
| GunSight + PeriscopePage + CareerMain + Help + Settings | groups original, 1,007 (GunSight 5.0f) |

**Task 3, composition misses with CareerHist + Replay + Settings:** none on the current sources and layout.
`icf_compose_diff.py` on {AttackPeriscope, CareerHist, Replay, Settings} and {CareerHist, IngameOptions, Replay,
Settings}: the composed array equals the real link's node for node, the folds are identical, and the model
predicts the real flips (5 and 6 groups). The previous misses came from that pass's singles (since deleted).

**MenuUtils** (g_MenuHotKeys defined, g_PositionText a function-local static): links now, but +0x1000 image and
OnClose/Draw/Action flip (OnClose's survivor becomes Main.obj's copy); not in the search (size changes).

**Logging split (coordinator question).** Evidence for a second object at 0x4b7ef0: the log part
(0x4b7940..0x4b7eef, CLogEntry/CLogText/CLogbook, ending with the ??_G pair and ~CLogText) references only
`.rdata` 0x529ee8..0x529fb0 and no `.data`/`.bss`; the helpers (0x4b7ef0..0x4b851f, SetTdcSpreadAngle ..
GetUnitPosition, called from MisFight 31x, MisContacts 15x, Sensors 9x, ...) reference `.rdata` 0x529fb0..0x529fbc
(1.5f, 2.3561945f, -1000.0f), `.data` 0x53d0c4 (a float, 2.3561945f) and `.bss` 0x5546d0..0x5547d0; there is no
reference between the two parts, and every section is monotone (log part first). The layout needs no change:
members follow the TUs (report_members), so a second TU with those functions and data becomes its own member.
Implied source split: Logging.cpp keeps 0x4b7940..0x4b7eef and `.rdata` ..0x529faf; a new TU (after Logging,
before MisSelection) gets the 21 helpers, the 3 constants, the `.data` float and the `.bss` block.

## Handover (2026-11-11, set promotion): NetLogin + NetMissionSettings, Main + NetGameSettings full (9 members)

**State.**
* Default build: **951 bytes** (the 50 IAT slots, unchanged); `SH3_PHANTOM_FIT=1`: **0 bytes** (sha256
  `a2a7b152...cedc4`, on the 9-member layout). **No FITTED ICF node.** The link has 7 fold groups, each with the original survivor: the six
  of the previous handover plus `$icf_48f060` (NetClassament's copy of the 26-byte Refresh that
  CPageCareerHist/NetMissionSettings share) <- `CPageNetMissionSettings::Refresh`; and
  `CPageNetGameSettings::Action` joins the `$icf_476980` group (with GuiReplay's Action).
* Full members: MisUnitsDestroyed, SensorParams, PageSpectator, PageGuiReplay, PageSettingsMenu
  **+ PageNetLogin + PageNetMissionSettings** (5-member base) **+ PageMain + PageNetGameSettings**
  (7-member base). Alone, each flips fold groups (NetLogin: OnClose/SetFont/Draw/Action;
  NetMissionSettings: GetFont/SetFont; Main: OnClose/SetFont/GetFont/Draw/Action on the 7-member base;
  NetGameSettings: SetFont/Draw); each pair keeps every group and links at 951. vftable_check on all
  four objects: 0 mismatched slots.
* fullcheck on fresh objects: 67 OK.

**Set promotion: the composed ICF model** (`tools/icf_compose.py`, `tools/icf_compose_search.py`,
`tools/run_members.py`). Loop: `run_members.py ROOT\<prefix>_<member> <member>` for every candidate (and
`run_members.py ROOT\<base> -`), then `SEARCH_PREFIX=<prefix> SEARCH_BASE=<base> ICF_COMPOSE_ROOT=ROOT
icf_compose_search.py 12 5`, then `run_members.py` on each zero-score set. `run_members.py`'s DEFAULT list
must equal the layout's FULL_MEMBERS.
* Validation first: `icf_promote.check` on a real link reproduces link.log's groups exactly (checked on
  Logs alone, {Logs, Awards, PersFiles} and the five-member Refresh set).
* Composition: the base link's array; each promoted member m replaces its blob by the full object of the
  single-candidate link `default + m`, and every other object gets the COMDAT nodes that link added to it
  (the ICF carves m's promotion makes). Removed flags come from each link's /VERBOSE discards. The
  composed model of {Logs, Awards, PersFiles} equals that set's real link (same 3 flips, same Awards
  survivor of the new Refresh group).
* Score of a set: base groups whose survivor changes + new groups whose survivor is not the original's
  copy (a `$icf_` carve or a name reported inside its own member) + live member COMDATs that survive
  outside their member ("extra code"). Beam search (width 12, depth 5) over the 58 candidates that link at
  the original size.
* On the 5-member base the model found zero-score sets; real links of them:

  | set | real link |
  |---|---|
  | NetLogin + NetMissionSettings | **951, all groups original: promoted** |
  | ConfigureMan + TerrainPal (also + Logs + NetGameSettings) | groups all original, 572,527 bytes |
  | Help + SetPlayerName | groups all original, 67,816 |
  | SH3Commands + UZO + AttackPeriscope (or + Main) | groups all original, 13,831 |

  The last three keep every ICF group, so their residue is something else in a member (data/`.rdata`
  placement: the differing bytes sit in `.rdata`/`.data` of the members and of everything after them);
  not diagnosed further in this pass.

**The 26-byte Refresh groups (task: promote the holders together).**
* There are two such groups, not one: 0x456e50 (`CPageLogs::Refresh`; Awards, PersFiles, UboatAces) and
  0x451f30 (`CPageSettingsMenu::Refresh`; CareerNew, UboatUpgr, NavalAcademy, SelMission, Videosettings).
  UboatAces is not all-MATCH, so it cannot be full.
* {Logs, Awards, PersFiles}: 1,094,382 bytes, OnClose/merr/Draw flip and `CPageAwards::Refresh` beats
  `CPageLogs::Refresh`. + CareerNew + UboatUpgr: 1,101,110, five groups flip, and UboatUpgr's Refresh
  beats SettingsMenu's. Logs alone flips four groups. The set does not keep the survivors; no member of
  either group is promoted.

**Layout changes (each has a switch; the default image is unchanged at 951).**
1. `SPLIT_DATA_TABLES` (`SH3_SPLIT_DATA_TABLES=0` off): `.data` is split before `.rdata`, and an `.rdata`
   item that no code references but a pointer in a member's `.data` does goes to that member. VoiceCmd's
   `s_voicePhrases` table (0x5437b8..) points at the phrase strings 0x532504..0x5328d4, which had gone to
   CameraCmd. Only change in the partition: CameraCmd `.rdata` 0x532430..0x532504 (was ..0x5328d4),
   VoiceCmd 0x532504.. (source agent's finding: only "CameraCmd" at 0x5324f8 is CameraCmd's). CameraCmd
   full now links at the original image size (was -0x1000).
2. `VFTABLE_ICF_CARVES` (`SH3_VFTABLE_ICF_CARVES=0` off): the vftable form of AUTO_ICF_CARVES, for bodies too
   common for a unique byte hit. A full member's vftable slot naming a code COMDAT of its own object that
   no report binds, whose original slot points outside the member at a function start holding the same
   masked bytes, gets a `$icf_` carve there. Weak externals are resolved (`??_E` -> `??_G`). It rederives
   every hand-made `ICF_CARVES` entry of PageSpectator and PageGuiReplay, and finds e.g.
   CPageBackground::Back -> 0x477500 (CPageFore::Back), CPageAttackPeriscope/ObsPeriscope `??_G` ->
   0x475850 (CPageUZO's), Binocular/Deckgun/UZO `??_G` -> 0x44c1c0, Credits/NetFinal/NetResults/
   NetClassament `Action` -> 0x486a30. Adds nothing for the default members.
3. `tools/sh3match.py known_function_starts`: Ghidra starts listed in `tools/data/bogus_starts/sh3exe.json`
   (each with its byte evidence) are dropped from Ghidra's set: 0x441439 (inside UpdateCareerStatus),
   0x507fdf (GetHeight), 0x4bfe4b/0x4bfeef (UpdateAirStrikes), 0x4920ea (AddContact). sh3recheck of
   CareerUtils, TerUtils, MisFight, RadioReports: 0 losses (the layout's own start list is unchanged).

**Candidates (single links; flips counted over the six base groups).**
* 5-member base, 0 of 61 give 951. One flip: AttackPeriscope, ObsPeriscope, Background (Action),
  RadioMessages (GetFont).
* 7-member base, 0 of 59 give 951. One flip: GroupComStatus (Action), Background (GetFont),
  RadioMessages, NavalAcademy, UboatUpgr, Videosettings (SetFont).
* 9-member base, 0 of 54 give 951 (network pages with +0x1000 left out). One flip: Deckgun, Message
  (GetFont).
* Model zero sets on the 7- and 9-member bases, real links:

  | base | set | real link |
  |---|---|---|
  | 7 | Main + NetGameSettings | **951, all groups original: promoted** |
  | 7 | Dials + RadioMessages | groups original, 59,181 |
  | 7 (run on 9) | SH3Commands + TerrainPal + MisConsole + 37mmGun + Replay | Draw/Action flip (the model of it plus the promoted pair predicted exactly these two) |
  | 9 | Dials + Campaign + Deckgun | groups original, 59,232 |
  | 9 | GunSight + Campaign + CareerMain + Videosettings | groups original, 19,641 |
  | 9 | AttackPeriscope + CareerHist + Replay + Settings | 5 groups flip |
  | 9 | CareerHist + IngameOptions + Replay + Settings | 6 groups flip |

  * The last two are the model's only misses: both contain CareerHist + Replay + Settings, so one of
    them interacts with another's carves in a way composition cannot see (e.g. a carve address that is
    inside a member that is now full). Composition is a search guide; every promotion is a real link.
  * Residues with the groups right are data: Dials' `.rdata` differs and shifts every later `.rdata`
    item (MissionGenerator, gameinfo, ComLobby's `.xdata$x`; 59k in both Dials sets); the GunSight set
    shifts `.data` references (SH3Commands, menucontrols `.data`, `.text$yc/$yd` initializers) and 52
    bytes of GunSight's `.rdata`.
* Extra code (task 2), from the composed model of each one-flip candidate:
  * Background: `Action` (17 b) and `Back` (5 b) override bodies the original folded into 0x476980 and
    0x477500. With the vftable carve for Back both groups form, but Background's own copies win the sort.
  * AttackPeriscope / ObsPeriscope: `??_G` (31 b) folded into CPageUZO's 0x475850 (now a vftable carve);
    the remaining flip is Action, a sort outcome.
  * CareerNew / UboatUpgr: `Refresh` joins SettingsMenu's 0x451f30 and wins.
  * RadioMessages, GameplaySettings, Dials: no extra code; pure sort flips.
* Source fixes re-tested: PageCredits and PageInterior now link (5-member base: four and three flips;
  9-member base: two and four), CameraCmd links at the original image size (was -0x1000; 9-member
  base: three flips). MenuUtils still does not link: `g_MenuHotKeys`
  (0x5471b8) and `g_PositionText` (0x547268, 128 bytes) are in its own `.bss` (0x5471b8..0x5472e8) and only
  declared `extern` (source: define `char g_MenuHotKeys[3];` before g_MarkerMaterial and
  `char g_PositionText[0x80];` after it). VoiceCmd full: `.text` +0x80 on the 7-member base (+0x1000 image,
  extra code), original size on the 9-member base (four flips).
* Tests: `test_relink_sh3exe` 8 passed, 1 xfail. `test_icf_survivors_without_fitted_nodes` now expects
  the seventh group and NetGameSettings' Action in the `$icf_476980` group. KNOWN_RESIDUE stays 951 (the
  figure did not change).

**Next levers.**
1. Data residue of the model-zero sets: Dials' `.rdata` (59k, two sets), the GunSight set's `.data`
   shift (19.6k), Help + SetPlayerName (67.8k), ConfigureMan + TerrainPal (572k), SH3Commands + UZO (13.8k).
   Each set keeps every ICF group, so fixing the member's data makes it promotable as a set.
2. Repeat the loop on each new base: single links (about 45 min for 55), composed search, real links of
   the zero sets.
3. MenuUtils source globals (above).
4. Composition misses with CareerHist + Replay + Settings: compare the real link's carves with the
   union of the single links' carves.

## Handover (2026-11-11, later): link-model gaps closed, PageSettingsMenu full (5 members)

**State.**
* Default build: **951 bytes** (the 50 IAT slots, unchanged), the same six fold groups with the
  original survivors, **no FITTED ICF node**. `SH3_PHANTOM_FIT=1`: **0 bytes** (sha256 `a2a7b152...cedc4`).
* Full members: MisUnitsDestroyed, SensorParams, PageSpectator, PageGuiReplay **+ PageSettingsMenu**.
* fullcheck on fresh objects: 67 members OK (63 besides the default ones before the promotion).

**Layout/binder changes (none is a fit; each has a switch that restores the old behaviour).**
1. `split_piece` evidence (`SH3_SPLIT_SWEEP=0` off):
   * data targets refs.tsv lacks, from a linear sweep of `.text` (`_sweep_data_refs`). PageLayout's
     function statics 0x553fc8/0x554070 had gone to GuiEventCamera's `.bss` (GuiEventCamera full:
     `d_554070`/`d_553fc8` unresolved);
   * every referenced address in `.text$yc/$yd` that no report covers is an item of its own, owned by the
     referencing member. Ghidra misses PeriscopeView's dtor 0x51ca20 and RecognitionManual/GuiEventCamera's
     0x51c8d0/0x51c8e0, which sat inside GunSight's/Deckgun's items (`_$E2`, `f_51ca20` unresolved);
   * `_fit_full_sizes`: a full member's `.data`/`.bss` range gets its object's plain section size when the
     items that change hands carry no reference from the losing side (SH3Commands' `.bss` held MenuCmd's
     `g_MenuCmdLink` at 0x630c70, which only SH3Commands' `g_CmdModules` table points to).
   * Default partition: 11 ranges move (all blob members), image unchanged.
2. `full_object` reads the object's plain `.data`/`.rdata` relocations when the section has the
   partition's size: the field values give the targets of globals only data references
   (`g_CmdModules` -> the eight `g_<X>Link`). `FULL_SYMS` exports them from the owning blob.
3. Folded own functions (`SH3_FOLDED_CARVES=0` off): a full member's `/Gy` NODUPLICATES function that its
   report binds to another member's copy (CPageAwards/PersFiles::Refresh -> CPageLogs::Refresh 0x456e50,
   CPageLoadInMission::ShowLoadError -> LoadCareer 0x46a3d0) gets a `$icf_` carve, and the owner exports
   another report name of that address. A second object name at an address already carved under a real
   name is not offered again (NetClassament's two `_Xlen` at ComLobby's 0x48bd20).
4. `AUTO_ICF_CARVES` (`SH3_AUTO_ICF_CARVES=0` off): a full member's code COMDAT that no report binds,
   whose masked bytes occur exactly once in `.text` at a function start outside the member (int3 padding
   after it), gets a `$icf_` carve there: the original folded it into that function, so its node was in
   the original's array. Runs after the report-bound carves; skips addresses whose blob name a full
   object defines. Adds nothing for the default members before SettingsMenu.
5. `hybrid.carve_refs_on` (`HYBRID_CARVE_REFS=0` off): references from a blob's plain parts into its
   own code carves become relocations. Without them a carve that only its own blob references is dead
   for /OPT:REF once the full member's copy wins the sort, and its bytes drop out. Carve-to-carve
   references stay unrelocated (a carve's relocation count is its ICF key).
6. Input's Kernel.dll phantom is renamed from `__imp_??_U@YAPAXIPBDH@Z` to the placeholder
   `__imp_??4sInput@@QAEAAU0@ABU0@@Z` (also in `sh3exe_phantoms_fit.json`'s replace list). **The name
   ??_U is refuted:** Kernel.lib's `??_U` member defines `??_U@YAPAXIPBDH@Z`, and the all-MATCH objects
   Gui/Dials, InOutCmd/KeyCmd and SH3Commands define it as an inline COMDAT, so link stops with LNK2005
   (measured with Dials and SH3Commands full). The original linked all three. Only the DLL and the gap
   matter for the IAT qsort: same 50 slots, same stub node. `test_per_tu_objects` checks the new name.

**PageSettingsMenu promoted (evidence, no fit).** Its static helpers `FindGameObjectC`/`FindGameObjectL`
(31 bytes, 2 relocations) are byte-identical to G.SH3_Game's `GetGameObject` (0x4028a0). AUTO_ICF_CARVES
offers that function as `$icf_4028a0`, and with it the link gives 951 and the six groups. Without the carve
GetFont flips (`SH3_AUTO_ICF_CARVES=0`: 1,072,948 bytes).

**The 11 formerly failing links** (members = default + candidate, on the 4-member base):
* Now link: GunSight, Deckgun, GuiEventCamera (1, 2), Awards, PersFiles, LoadInMission, NetClassament
  (3), Dials (6), SH3Commands (1, 2, 6). All flip fold groups (PersFiles kept all six, but its Refresh
  beats `$icf_456e50`: 775,262).
* Still fail, **source changes needed** (each global is in the member's own partition, referenced only
  by that member, and declared `extern` with no definition anywhere):
  * PageCredits.cpp: define `char g_CreditLines[400][0x80];` (0x5475b8, the whole 51,200-byte `.bss`);
  * PageInterior.cpp: define `Quat g_White = {1,1,1,1};` (0x53cbc0, its whole 16-byte `.data`);
  * MenuUtils.cpp (newly fullcheck-OK): define `sMaterial g_MarkerMaterial` (0x5471c0, dynamic init at
    0x51b270; G.SH3_Game also references it).

**The image-size changes.**
* GroupComStatus, 20mmGun, 37mmGun: same size now (changes 1-5; not attributed to one of them).
* NetLobby, NetResults, NetClassament: +0x1000. Their live template COMDATs (TListModel/vector/sort) keep
  their own copies instead of folding into the later page's original (known: "Network pages").
* CameraCmd: -0x1000. Not layout: its object has 223 bytes of `.rdata` (COMDAT strings only), its partition
  1,188. The 0x3dc-byte block 0x5324f8..0x5328d4 (command-name strings "CameraCmd", "Fire gun",
  "Fire torpedo", ...) is referenced from its initializer 0x51bc40 and has no counterpart in the object
  (source: the strings/table CameraCmdClass's ctor uses).

**Sweeps** (one candidate per link, fresh private objects, `build/lk11/run.py` scratch driver):
* On the 4-member base: SettingsMenu 951 (promoted). PersFiles keeps all six groups but adds the Refresh
  group above. GameplaySettings flips only Draw. The other 60 flip two or more groups.
* On the 5-member base: **0 of 62 give 951**. PageNetResults keeps all six groups (+0x1000, 9 new groups).
  AttackPeriscope, ObsPeriscope, Background and RadioMessages flip one group. The qsort sensitivity
  (2026-11-10) is unchanged: each promotion reshuffles the equal-key runs.
* The four one-flip candidates of the previous pass: SettingsMenu promoted (its missing nodes were the
  folded FindGameObject helpers). CareerNew carries `CareerC`, `PageItem108`, `MenuStr`, `FindGameObjectL`
  and a 26-byte `Refresh` that the original folded elsewhere; with their auto carves it still flips
  (OnClose/merr on the 4-member base). GameplaySettings (`GameplayC`, 5 bytes: no unique copy) and UboatUpgr
  (Refresh 26 bytes, FindGameObject) flip Draw or more. vftables of all four are clean.

**Next levers.**
1. Source: the three global definitions above, and CameraCmd's string table.
2. Candidates with one flip on the 5-member base (AttackPeriscope, ObsPeriscope, Background, RadioMessages:
   Action/GetFont): look for their remaining folded COMDATs the same way (`icf_promote` "extra code").
3. The 26-byte Refresh group (Logs, Awards, PersFiles, UboatAces, CareerNew, UboatUpgr): the original's
   survivor is CPageLogs::Refresh with all six copies in the array. Promoting the holders together is the
   faithful test, not one at a time.

## Handover (2026-11-11): PageGuiReplay full, all four FITTED ICF nodes retired

**State.**
* Default build: **951 bytes**, all of it the 50 IAT slots (unchanged). `SH3_PHANTOM_FIT=1`: **0 bytes**
  (sha256 `a2a7b152...cedc4`, unchanged).
* Full members: MisUnitsDestroyed, SensorParams, PageSpectator **+ PageGuiReplay** (was 3), and
  **no FITTED ICF node** (was 4). `FITTED_ICF_NODES = {}`; the old four are kept as
  `FITTED_ICF_NODES_OLD` (`SH3_FITTED_ICF_OLD=1` restores them, and then SetFont flips).
* From compiled source: 754,212 of 1,163,146 `.text` bytes (**64.8%**; 754,128 on the first fresh
  build of this pass). The gain comes from new MATCH functions by the source agents; promotion does
  not change the figure.
* `test_relink_sh3exe`:
  * new `test_icf_survivors_without_fitted_nodes`: the layout has no fitted node, and link.log has
    exactly the six fold groups below, with the original survivors;
  * the `test_hybrid_build` coverage bound is now `> 750000` (was `> 740000`), because fresh
    builds give 754,128-754,212.

**PageGuiReplay promotion (evidence, no fit).**
* Fresh objects (`buildtus.compiled_now`, private dirs): `vftable_check` gives **2 mismatched slots
  in 2 objects** (was 38 in 22). Both are slot 9 `Action`:
  * PageNetFinal: `MenuPage::Action` in ours, 0x486a30 `CPageNetLogin::Action` in the original;
  * PageNetGameSettings: `MenuPage::Action` in ours, 0x476980 `CPageFore::Action` in the original.
* `ICF_CARVES['G.SH3_Pages_PageGuiReplay'] = [(0x476980, 17), (0x47fab0, 17)]`: the original
  functions that its new `Action`/`Draw` overrides were folded into (vftable 0x524eb0 slots 9 and 12).
* GuiReplay full with the old nodes gives 1,072,950 bytes: SetFont flips (`MenuText::SetFont` of
  G.SH3_Game survives instead of `$icf_516bd0`). Dropping each node alone does not help:
  1,072,950 / 1,072,950 / 1,072,950 / 1,064,541.
* **With all four nodes dropped the link gives 951.** There are six fold groups, each with the
  original survivor:

  | survivor | folded copies |
  |---|---|
  | `MenuGroup::OnClose` (MisNet) | Main's `.text` (IgnoreMessage) |
  | `__setargv` (dllargv) | `__matherr` (merr) |
  | `$icf_516bd0` (AI_SM_Actions) | `MenuText::SetFont` (Game) |
  | `$icf_4af2b0` (ListModelCtl) | `MenuText::GetFont` (Game) |
  | `$icf_47fab0` (PageTDC) | `CPageGuiReplay::Draw`, `CPageSpectator::Draw` |
  | `$icf_476980` (PageMissionOrder) | `CPageGuiReplay::Action` |

  * The steering the nodes did is now done by real COMDATs: GuiReplay's two overrides, which the
    original also had in its array.
  * `icf_promote.py` on this base: its model gives the same six groups as link.
* The fit variant is still byte-identical. Its DATA_STUBS/decoy devices stay, because they keep
  the code ICF array equal to the default's.

**Promotion sweep over the other 61 fullcheck-OK members (none promoted).**
* `fullcheck` (fresh objects): 65 OK, now including PageNetClassament.
* Check (c) (`icf_promote`, old base): 0 pass.
* Real links on the new base, one candidate per link, members = default 4 + candidate. Each link
  gets automatic `ICF_CARVES` for every live COMDAT that a report binds outside the member, at an
  address where a report also binds another symbol (a scratch driver, since removed; the rule is
  the one PageGuiReplay's two entries follow).
  Results:
  * **0 give 951.**
  * 44 link at the original size but flip at least one fold group. Groups flipped, counted over
    the 44: Draw 37, SetFont 26, Action 26, GetFont 25, merr 23, OnClose 14.
  * Only one group flips in CareerNew and SettingsMenu (GetFont) and in GameplaySettings and
    UboatUpgr (Draw: GuiReplay's copy survives).
  * 6 change the image size: NetResults, NetLobby, GroupComStatus, 20mmGun and 37mmGun grow by
    0x1000, and CameraCmd shrinks by 0x1000. These are copies the original keeps in other pages
    (see the network-pages notes).
  * 11 do not link. The causes:
    * a data symbol no blob defines: Credits `g_CreditLines`, Interior `g_White`,
      GuiEventCamera/Deckgun/GunSight `_$E2` and `d_xxxx`, SH3Commands `g_MisCmdLink`;
    * `??_U` (operator new[](size, file, line)) defined inline in Gui_Dials and SH3Commands, while
      Kernel.dll also exports it;
    * a name that a blob defines plain at an ICF-shared address: Awards and PersFiles `Refresh`
      (0x456e50), LoadInMission `ShowLoadError`, and NetClassament
      `vector<Row<CClassEntry*>>::_Xlen` (in ComLobby).
* **PageNetClassament: not promoted.**
  * Its vftable slots are clean now.
  * It does not link, because of the `_Xlen` LNK2005 above. It needs a real-name carve like
    NetResults' (`ICF_CARVES` entry with a name).
  * Check (c) still flips OnClose (`_Destroy<CClassEntry>` joins), SetFont
    (`allocator<CClassEntry>::destroy` joins) and Draw.
* This fits the earlier sensitivity result (55 of 60 random single nodes flip a small-key group).
  * A one-member promotion keeps all six groups only when its live code COMDATs land in the array
    as the original's did.
  * GuiReplay is the first member that does this, and it corrects the array in the direction the
    old nodes had faked.

**StdAfx lead (network-pages agent): rejected.**
* The "53 of 55" count is an artefact of scanning only `__imp_` symbols. `bad_cast`'s copy ctor and
  dtor are referenced as plain symbols: they are in the throw info (`.xdata$x`) of
  `use_facet<ctype<char>>`'s `throw bad_cast`. `tools/phantoms.py`, which resolves plain names too,
  gives these counts on fresh objects:

  | object | phantom imports | of the layout's 55 |
  |---|---|---|
  | PageNetSession.obj | 55 | 55, same symbol order |
  | StdAfx.cpp compiled plain (no PCH) | 55 | 55, same order |
  | StdAfx.obj `/Yc` (the PCH object a /Yu project really has) | 81 | 51, plus 30 iostream helpers such as `eof`, `fill`, `setstate`, `tie` |
  | PageNetSync.obj | 55 | 55 |

  * The 55 are what *any* non-PCH TU that reaches `<string>` through the Pages headers references.
    Plain StdAfx.cpp gives them for that reason, not because the original had such an object.
  * The `/Yc` form gives 81 (as on 2026-11-09). With the other phantoms that is 84 + realloc,
    against the Rich header's 61.
  * Model cost: the 78 MSVCP71 + 1 MSVCR71 at NetSession's gaps gives 114 slots (fit set).
* **IAT window.** In phantomfit's model (fit set):
  * all 52 MSVCP71 phantoms give 0 only at survivor gaps 376-378, i.e. right after NetLobby's last
    MSVCP71 survivor;
  * the 3 MSVCR71 phantoms give 0 anywhere in 302-359.
  * So the object that holds them is loaded between NetLobby and the next MSVCP71-inserting member.
* **A /Yc StdAfx.obj cannot be loaded there.**
  * Without `/Zi` there is no `__@@_PchSym_` symbol. Checked: none in our `/Yc` and `/Yu` objects,
    and the original has no debug directory.
  * So nothing pulls a library StdAfx.obj, and it adds no imports.
  * The command line has only input/Main/Timer/Window, which load in round 0, at the head of the
    sequence.
* NetSession (loaded right after NetLobby, before NetSync) stays the attribution.
* No effect on the 3 fitted phantoms: none of them is MSVCP71, and the MSVCR71 one is free over
  302-359 anyway.
* Detail for the source side: the fit's free MSVCR71 phantom gives 0 also at NetSession's own gap
  343. So a fourth MSVCR71 import in the discarded code of any non-PCH network page would explain
  it, as would one in any other round-1 TU.

**Object evidence for the 3 fitted phantoms: still none.**
* `phantoms.py` over all 144 fresh objects: candidates only in PageComMain (18: 2 MSVCR71, used by
  the layout, plus KERNEL32/USER32 ATL helpers), PageNetSession (55) and PageNetSync (the same 55).
* Sensors.obj has no Kernel.dll candidate and SoundSM.obj no StateMachine.dll one.
* input/MapTools/scene still do not reference the three evidence-free default phantoms (`??_U`,
  `SetSaveLoadPath`, `~sSectorAlignedBox`).

**Next levers.**
1. The four one-flip candidates (CareerNew, SettingsMenu, GameplaySettings, UboatUpgr). Find which
   discarded COMDAT copies of the original sit in their ranges that our blobs lack. Each is a
   candidate for the same mechanism as GuiReplay: a real COMDAT that the original had in the array,
   not a fitted node.
2. vftable source fixes: NetFinal and NetGameSettings slot 9 (`Action` override that folds into
   0x486a30 / 0x476980).
3. Link-model gaps that block 11 links: data names (`g_CreditLines`, `g_White`, `_$E2`, `d_xxxx`,
   `g_MisCmdLink`), `??_U` defined inline against Kernel.dll's export, and real-name carves at
   shared ICF addresses (0x456e50, ShowLoadError, ClassEntry `_Xlen`).
4. The three fitted phantoms still need source evidence (Sensors.cpp Kernel import, SoundSM
   StateMachine import, one more round-1 MSVCR71).

## Handover (2026-11-10, later): IAT explained by three fitted phantoms; whole-array model measured

**State.**
* The default build is unchanged: **951 bytes**, all of it the 50 IAT slots. Full members are still
  MisUnitsDestroyed, SensorParams and PageSpectator with the 4 FITTED ICF nodes.
* **`SH3_PHANTOM_FIT=1` (FITTED, opt-in) links a byte-identical sh3.exe** (0 differing bytes,
  sha256 `a2a7b152...cedc4`, same as `vanilla\sh3.exe.vanilla`). Details in "IAT: three fitted phantoms"
  below. It is not the default because three of its phantoms come from the fit, not from objects.
* From compiled source: 745,542 of 1,163,146 `.text` bytes (64.1%) on fresh objects at the start;
  747,217 in the last build of this pass (source changes by other agents in between). The sum of
  all MATCH functions in the reports is 745,779, so the figure is at its ceiling: the relink already
  splices every MATCH function. Promoting a member to a full object does not change this figure;
  only new MATCH functions do.
* `test_relink_sh3exe`: 6 passed, 1 xfail, plus the new fast `PhantomFitModel` test.
  * `test_hybrid_build` now reads the private build's coverage file. It used to read the shared
    `build\relink\sh3exe` copy.
  * Its bound is now `> 740000` (was `> 100000`).

### IAT: three fitted phantoms (`layouts/sh3exe_phantoms_fit.json`, `SH3_PHANTOM_FIT=1`)

* **What decides the remaining order.**
  * Three of the layout's 61 phantoms have no object evidence:
    * input's `??_U` was inferred;
    * MapTools' `SetSaveLoadPath` was guessed;
    * scene's `~sSectorAlignedBox` is no longer emitted by scene.obj.
  * Keep the 57 evidenced phantoms (PageNetSession 55, PageComMain 2) and atls' `realloc` fixed.
    Then place 3 free (gap, DLL) phantoms in phantomfit's model by annealing
    (`tools/iat_free_search.py BUILD 3 2 600`). One placement gives **0 mismatched IAT slots**:

  | DLL | survivor gaps that give 0 | what it is |
  |---|---|---|
  | MSVCR71.dll | any of 302-359 | one more round-1 MSVCR71 phantom anywhere among the game-inserted MSVCR71 imports (the CRT startup imports after it excluded) |
  | StateMachine.dll | 589-591 | round 2, between `??1CActionRegister` and `??0CGraphElem`. G.Menu_SoundSM inserts all of 588-597 |
  | Kernel.dll | 663 only | **round 3**, between the round-2 msvcrt block and the round-3 kernel32 block. Piece C (Sensors) is loaded in round 2 after the Kernel sweep, so a Kernel import that only C's discarded code references is pulled in round 3 |

  * Total 57 + 3 + realloc = **61**, the Rich Import0 surplus.
  * Dropping any one of the three costs 6 / 16 / 222 slots.
  * The round-3 Kernel phantom is the "late Kernel phantom" that every search since 2026-10-27
    pointed at. It is not in A (scene): it is in C.
* **Relink.**
  * The fit file replaces the three evidence-free entries. Its import names are placeholders,
    because the qsort key is the DLL name only:
    * PageComMain `_wcslen`;
    * SoundSM `?DeleteMe@CGraphElem@SME@@UAEXXZ`;
    * C.Sensors_Sensors `??1sSectorAlignedBox@@UAE@XZ`.
  * A plain swap of the stubs gives the original IAT, but **1,090,907 bytes**. The phantom stubs
    are code COMDATs `jmp [__imp_X]` (key 6 bytes / 1 relocation), so they are nodes in link's
    /OPT:ICF array. Moving three of them flipped OnClose/IgnoreMessage, GetFont and merr/dllargv.
  * Two more FITTED devices keep the code ICF array exactly the default's:
    * the three new stubs are read-only data COMDATs `dd __imp_X` (`relink.DATA_STUBS`). They
      give the same import load and the same DIR32 count, and data COMDATs are not ICF candidates
      under /OPT:REF;
    * the three replaced entries keep their stub node, but it references its anchor survivor
      ("decoy"), so no import is added.
  * With them the relink is **byte-identical**. The 4 FITTED ICF nodes are untouched.
* **To make it the default without fits**, objects must show the three references (source agents):
  1. **Sensors.cpp (piece C):** a Kernel.dll import that only discarded code references, such as an
     inline of Kernel.h that Sensors emits and that nobody keeps. SensorParams' genuine object has
     none, so it must be Sensors.cpp, which still has one DIFF function.
  2. **SoundSM.cpp:** a StateMachine.dll import referenced only by discarded code, inserted after
     `GetName`/`SetName@CGraphElem` and before `??0CGraphElem`.
     * Exports the image does not import: CGraphElem's copy ctor and `operator=`, `DeleteMe`,
       `??4CArgsParser`, `??_FCArgsParser`, `GetIntParam`, `GetNoParams`, `IsString`,
       `UnRegisterAction(s)`, `RegisterManual`, `GetInfoFlags`/`UpdateInfoFlags`.
     * The implicit copy ctor or `operator=` of a CAction-derived class calls CGraphElem's, and is
       emitted only if used, which makes it the likeliest. Its emission was also an open question
       in the `??_GCAction@SME` note.
  3. **Any round-1 game TU:** one more MSVCR71 import in discarded code. PageComMain's compiled
     object references 18 candidates, of which the layout uses 2.
  * Each of the three can then replace its fit entry, with a real member and name. The ICF-neutral
    devices are needed only as long as the default's 4 FITTED ICF nodes depend on the current stub
    nodes.
* `tests/test_relink_sh3exe.py::PhantomFitModel` checks the model claim with no link: the count is
  61 and there are 0 slots. `SH3_PHANTOM_FIT=1 iat_phantom_search.py BUILD` prints 0.

### Whole-array ICF model on fresh objects: gate not met

* `HYBRID_SPLICE_COMDAT=1 HYBRID_CHUNK_COMDAT=1 HYBRID_DEAD_DUPS=1` on fresh private objects
  (`build/tmp_rl/base.py`):

  | variant | differing bytes |
  |---|---|
  | without the FITTED nodes (`SH3_FITTED_ICF=0`) | 1,042,520 |
  | with the FITTED nodes | 1,042,480 |

  * The array has 5,725 `.text` nodes, against 171 in the default.
  * OnClose keeps MisNet's survivor in both variants.
  * Without the nodes, SetFont and Draw flip. With them, merr, GetFont and Draw flip.
* **Sensitivity** (icf_promote's model of that build: one unique-bytes dead node of random key at a random array position, then `linkicf.fold`): **55 of 60** single random
  dead nodes inserted anywhere flip at least one of the four small-key groups (GetFont, SetFont,
  Draw, merr).
  * So the model gives the original survivors only if the array is exact, node for node, including
    the discarded COMDATs of TUs that do not match yet.
  * It cannot be the default, and it gives no route to promotion. The default stays as it is.

### Promotion check over the 62 fullcheck-OK members (default build, no new fits)

* Check (c) (`icf_promote.py`, fresh base): **only PageGuiReplay passes**. Every other candidate
  flips at least one group or adds "extra code".
* PageGuiReplay relinked as a full member gives **957** bytes. The ICF groups are all right; the
  6 bytes are two slots of `??_7CPageGuiReplay@@6BsRefTarget@@@` (0x524eb0):
  * slot 9 is `MenuPage::Action` in ours and 0x476980 (`CPageFore::Action`) in the original;
  * slot 12 is `MenuGroup::Draw` in ours and 0x47fab0 (the 17-byte Draw of PageTDC/Spectator) in
    the original.
  * A blob keeps the original vftable bytes, so the source defect only shows in a full member.
  * Not promoted.
* **New check (d): `tools/vftable_check.py OBJ..`** compares each compiled vftable with the original.
  It finds the original address in the original code, through a MATCH function's `??_7` store, and
  resolves the slots through the MATCH reports. On fresh objects: **38 mismatched slots in 22
  objects**.
  * One override is missing in each of these Pages classes. In the original, the class overrides
    the virtual with a body that ICF folded into the listed copy:

    | slot | Pages classes | original target |
    |---|---|---|
    | 9 `Action` | Credits, NetClassament, NetFinal, NetResults | 0x486a30 `CPageNetLogin::Action` |
    | | GuiReplay, NetGameSettings | 0x476980 `CPageFore::Action` |
    | | Game | 0x44c460 |
    | 12 `Draw` | AudioSettings, GuiReplay, Shell | 0x47fab0 |
    | | Effects | 0x516bd0 (`ret 4`, an empty body) |
    | 24 `Refresh` | NavalAcademy, SelMission, UboatUpgr, Videosettings | 0x451f30 `CPageSettingsMenu::Refresh` |
    | | Academy, IngameOptions | 0x48f060 `CPageCareerHist::Refresh` |
    | | EventCamera | 0x47ae50 |
    | 31 `Back` | NetSync | 0x477500 `CPageFore::Back` |

  * `MenuHorizListBox` slot 24 (menucontrols): `MenuListBox::Refresh` in ours, 0x4c4d80 (`ret`) in
    the original.
  * MisNet (15), MisUnitsConfig (1) and SaveMsgs (2): `??_E` adjustor thunks of the
    `TMisNetMsg<N>` / `TSaveMsg<N>` instantiations. The thunks are identical, and the reports bind
    their names to the wrong copies (a permutation). This is harmless for blobs, but a full MisNet
    would need the vftables' bindings.
  * With overrides added in source, each such page needs `ICF_CARVES` for the listed survivor, like
    PageSpectator. Its promotion is then again a matter of the qsort array (see the sensitivity
    result above).
* **PageNetClassament** (fullcheck OK, 36/36, network-pages agent) is not promoted.
  * Check (c) flips OnClose: a `_Destroy_range<CClassEntry>` copy joins the group.
  * Its TListModel<CClassEntry*> `_Dist_type` joins the GetFont group, and Draw flips as well.
  * It has the slot-9 `Action` defect (0x486a30).
  * Promoting it would need new FITTED ICF nodes, or the whole-array model, which fails the gate.
  * The NetSession phantom set is unchanged (55, same gaps). Its new internal order does not
    matter, because all 55 fall into one gap per DLL.

## Handover (2026-11-10): the whole-array ICF model on fresh objects

**State.**
* The default build is 951 bytes, all of it the 50 IAT slots.
* `test_relink_sh3exe` gives 6 passed, 1 xfail; the insertion-order pin is unchanged.
* The full members are MisUnitsDestroyed, SensorParams and PageSpectator, with the 4 FITTED nodes
  listed in the 2026-11-09 handover below.
* Changes since that handover:
  * The 55 MSVCP71/MSVCR71 phantom stubs are in **PageNetSession**. Its fresh object references
    exactly these 55; NetLobby, ComLobby, NetResults and NetClassament are /Yu and reference none.
  * LINK_FLAGS is `/OPT:REF` **without** an explicit `/OPT:ICF`. The original keeps identical
    vftables apart; `SH3_OPT_ICF=1` restores the flag.
  * `ICF_CARVES` entries may carry a real name, `(va, size, name)`. The entries for NetLobby,
    ComLobby and NetResults are active only when that member is full.
  * The sh3match tie-break ranks an unreferenced ANY-COMDAT twin last. NetResults now binds
    `copy_backward` at 0x48dae0 and its emission order is clean.
* Detail: "Network pages promotion attempt (2026-11-10)" at the end of this file.

**Why per-page promotion is stopped.**
* NetLobby, ComLobby and NetResults each have 10-22 live template COMDATs, among them TListModel<T*>,
  vector<Row> and the sort helpers. The original's survivor of each is a *later* page's copy.
* One or two steering nodes on our partial ICF array cannot flip that. For each page some targets
  are reached by no single node, and there are 0 pairs.
* Promoting the survivor holders first does not help: the earlier copy must lose whatever is full.

**Task: the whole-array model on fresh objects.**
* Switches: `HYBRID_SPLICE_COMDAT=1`, `HYBRID_CHUNK_COMDAT=1` and `HYBRID_DEAD_DUPS=1`. The sections
  "COMDAT splices", "Function chunks as COMDATs" and "Discarded duplicates" below describe the
  mechanics and what was found.
* Goal: every candidate copy the original had is a COMDAT in our link, so link's own qsort picks the
  survivors and no FITTED node is needed.
* Gate: the default stays as it is until the model gives ≤ 951 with no new fits. A promotion of
  NetLobby/ComLobby/NetResults under the model, with their `ICF_CARVES`, is the real test.
* **Use `buildtus.compiled_now` objects only.** The earlier "951 with the model" came from stale
  objects in `build\tus`. Set `RELINK_BUILD`/`BUILDTUS_OUT` to private directories, as
  `build/tmp_rl/base.py` does: `base.py OUT [FULL_MEMBERS|-] [check MEMBER..]` makes a private
  relink, counts differing bytes and runs check (c).
* Known gaps of the model to start from:
  * The dead-duplicate copies are `0xCC` placeholders with only the right key. A dead copy that ICF
    should *fold into* a survivor needs its real bytes and relocations; key-only nodes only steer.
  * `DEAD_SEEN` skips every name some report places anywhere. A later page's genuine copy of a
    shared template, under a different instantiation name, is then missing from the array (e.g.
    TListModel<CResultEntry*> vs TListModel<CUbiSession*>: different names, identical code).
  * `icf_promote`'s model disagreed with link on 4 groups with carves (cascaded folds through carve
    relocations, b6 in the 2026-11-10 notes). Check `build/tmp_rl/mvl.py BUILD` (model vs link
    groups) before trusting any model fit.
* Tools: `tools/icf_promote.py` (check (c) and the fit functions), `build/ra/icfarr.py` (link's real
  arrays), `build/ra/fullcheck.py`.
  * Scratch in `build/tmp_rl`: `carvelist.py MAP OBJ MEMBER` (a full member's live COMDATs and the
    unique original copies), `fitnl.py BUILD MEMBER OBJ [pairs]` (fit against those carves;
    `FIT_SPECTATOR=1` adds Spectator's 3 targets), `mvl.py`.
* IAT follow-up: once NetSession is complete and full, its real object supplies the 55 phantoms.
  Re-run `tools/iat_offline.py` / `iat_phantom_search.py` then.

## Handover (2026-11-09, relink parked)

**State.** The relink is at 951 differing bytes: IAT/INT order plus `[IAT]` operands, i.e. the 50
mismatched IAT slots. `tests/test_relink_sh3exe.py` passes (6 passed, 1 xfail), with the
insertion-order pin unchanged. The relink is parked until a network page can be linked as a full object.

**Defaults (layouts/sh3exe.py).**
* `FULL_MEMBERS` = G.Mission_MisUnitsDestroyed, C.Sensors_SensorParams, G.SH3_Pages_PageSpectator:
  genuine compiled objects instead of blobs.
* `FITTED_ICF_NODES`: dead COMDATs that steer link's /OPT:ICF qsort so every fold group keeps the
  original's survivor.

  | promoted member | nodes (host, bytes, relocations) |
  |---|---|
  | MisUnitsDestroyed | (MisNet, 7, 1) |
  | SensorParams | (CampaignRadioMessages, 1, 0) |
  | PageSpectator | (PageComLobby, 46, 0) + (PageNetLobby, 22, 1) |

  All nodes are FITTED. Refit all of them whenever the full-member set, or anything in the array
  before a host, changes.
* First-definer carves (on; `SH3_FIRSTDEF_CARVES=0` turns them off): a shared inline of a full
  member gets a real-name COMDAT copy in the earliest member whose compiled object defines it.
* `ICF_CARVES` (PageSpectator only): the original functions its inlines were folded into, found
  through vtable slots, offered as `$icf_<va>` COMDAT carves.
* The .bss tail goes to a piece's last member (`SH3_BSS_TAIL=0` gives the plain fit).
* Phantom stubs: `sh3exe_phantoms.json`, 60 entries plus atls' `realloc`. The 55 MSVCP71/MSVCR71
  ones sit in PageNetSession (since 2026-11-10; before that, PageNetLobby). See "Network pages
  promotion attempt".
* LINK_FLAGS: `/OPT:REF` with no explicit `/OPT:ICF` (since 2026-11-10; `SH3_OPT_ICF=1` restores it).

**Opt-in switches.** These model the whole ICF array; on fresh objects they flip groups, so they
are not default.
* `HYBRID_SPLICE_COMDAT=1`: spliced functions as COMDATs.
* `HYBRID_CHUNK_COMDAT=1`: original-byte functions as COMDAT chunks.
* `HYBRID_DEAD_DUPS=1`: compiled TUs' discarded inline copies as dead nodes.
* `SH3_FULL_MEMBERS=a,b` overrides the default members.
* `SH3_FITTED_ICF=0` drops the fitted nodes.
* `SH3_DEAD_FULL_ORDER=0` restores the old DEAD_SEEN order.

**Open levers, in order.**
1. A network page linkable whole. Candidates: NetSession, NetSync, NetResults, NetClassament, ComMain,
   plus ComLobby/NetLobby, which are complete and /Yu but out of emission order. They are with the
   Pages agent (order: worker a83dbbfa82e9407a3); the DIFF notes are in SH3/Pages/TU_MAP.md
   "Network pages".
   Also new fullcheck passes (Pages agent, 2026-11-09), none checked with icf_promote yet:
   PageBinocular, PageNetSessionSettings, Menu Gui_Dials, PageExterior, PageMessage,
   PageNetMissionSettings, PageBackground. Promote only those that pass check (c) with no fit
   (no phantom evidence).
2. Its real phantoms. The 55 are what a *non-PCH* page that includes `<string>` references. A /Yc
   StdAfx.obj is ruled out: it gives 81, above the 61 budget.
3. The IAT: re-run `iat_phantom_search` / `iat_offline` with those anchors. Note that link's insertion
   order inside one object is not its symbol-table order (see "IAT offline").

**Tools and gotchas.**
* `tools/icf_promote.py BUILD [MEMBER..]` rebuilds the real ICF array by name and does check (c):
  survivor changes and extra live code. BUILD must be a fresh default relink directory.
  * `fit` / `fit_targets` / `fit_pairs` search for one- or two-node fits.
  * Its liveness heuristic (unreferenced member COMDATs are dead) suits sh3.exe but not
    StateMachine.dll.
* `build/ra/icfarr.py` dumps link's real arrays (qsort hook) for validation.
* `build/ra/fullcheck.py`: emission-order and span prerequisites of complete members.
* `tools/iat_phantom_search.py BUILD [search OUT]` (layout phantoms -> phantomfit model, bounded
  search) and `tools/iat_offline.py BUILD MEMBER..` (compiled-object phantoms "as if promoted").
* Gotchas:
  * Objects in `build\tus` can be stale: the 951 "with the model" was an artefact of that.
    `buildtus.compiled_now()` gives this process's compiles. The test sets `RELINK_BUILD`/`BUILDTUS_OUT`
    to private directories.
  * Concurrent compiles of one TU into one path once left 0-byte objects; compile_one now recompiles.
  * A promotion can pass check (c) and still grow the member: check the "extra code" lines.

Harness: `python re/tools/relink.py re/layouts/sh3exe.py` (output and `/VERBOSE` log in
`build/relink/sh3exe/`). Regression test: `re/tests/test_relink_sh3exe.py`.
Model of link.exe 7.10's search and IAT sort: `link710-search-order.md`, `tools/linkorder.py`.

## Result (2026-10-21)

**951 differing bytes** against `vanilla/sh3.exe.vanilla` (started at 378,329). See "Exact load order from the hint/name table" below.

* Exact: all headers (after POST, see below), the section table, every section boundary,
  the section-group padding, the .text layout (game pieces, every msvcrt member, every import
  thunk run at its original address), `.rdata`/`.data`/`.bss` placement, the import
  directory order, the per-DLL import counts, and the IAT order of 13 of the 18 DLLs.
* Residue: the within-DLL IAT order of Kernel.dll, USER32.dll, FileManager.dll, Utils.dll
  and MSVCR71.dll. Everything else in the residue follows from the pull order:
  * `call/jmp [IAT]` operands (3,664 bytes);
  * the INT and the IAT itself (619 bytes);
  * the hint/name table, which is in load order;
  * vtable slots and calls that point at thunks whose order inside a run differs (19.6 KB of
    `.rdata`, 145 bytes of `.text`).

## Command line (effective library search order)

```
objects:  E  = input.obj Main.obj Timer.obj Window.obj   (0x401000-0x4028a0)
          rsrc (cvtres 7.10 .res object)
libs:     Kernel StateMachine version WSock32 Intro kernel32 user32 advapi32 shell32
          C  G  MessageNet MissionEngine SimData FileManager movietex  A  Utils  B  DrawLib
          msvcrt oldnames msvcprt ATL
```

The positions of WSock32 and Intro relative to StateMachine and version cannot be told
apart. These libraries have pulls in only one round, so swapping them does not change the
result.

* **The command line holds only input/Main/Timer/Window.** All other game code in
  0x4028a0-0x4d6640 is static-library code (piece G). The evidence:
  * The 62 Kernel.dll thunks that G's vtables reference are emitted after ATL, so they were
    pulled in round 2. G was therefore loaded after the round-1 Kernel.lib sweep.
  * msvcrt pulls `atonexit` and then `crtexew`. link inserts the entry symbol after all
    command-line objects, so the objects reference `_atexit` and nothing else static from
    msvcrt. The vtable at 0x51de60, which references `_purecall`, must therefore belong to G.
* **StateMachine, version, advapi32, shell32 and C come before G.** Their thunks and
  descriptors appear only in round 2. The VERSION thunks (called from G at 0x44b487) and the
  StateMachine thunks (in G vtables) are emitted after the round-2 Kernel thunks.
* **C (0x518100-0x519ff2) is referenced only by A** (at 0x4db5c7), so it is loaded in round 2,
  after the version sweep. Its references give the 4 SimData thunks of round 2 at 0x519ff2.
* **ATL (atls.lib, 0x517c18) is loaded in round 1, after msvcrt.** Its `/GS` references
  (`___security_cookie`, `@__security_check_cookie@4`) and `memset` pull secchk, memset and
  seccinit in the round-2 msvcrt sweep (0x51a00a-0x51a0c0). The partition used to assign these
  references to C.
* **oldnames.lib comes after msvcrt.** The Rich header has 7 objects with comp.id 105/2067:
  these are OLDNAMES.lib alias objects. The original code calls MSVCR71 functions by their old
  POSIX names, so the alias first resolves at the oldnames sweep and the import is pulled only
  in round 2. In the layout these are `OLDNAME_IMPORTS`: `_getcwd _chdir _cprintf _strcmpi
  _stricmp`. Two further old names exist (the Rich count is 7), but they do not change the
  IAT, so which two is unknown. The candidates are `itoa`, `mkdir`, `strlwr` and `strnicmp`.
  Decompilers may need `getcwd()`, `stricmp()` and so on instead of the underscore names.
* `msvcrt dllsupp.obj` (`__fltused`) is the first msvcrt member loaded. It is the 16-byte
  aligned empty `.text` that pads 0x5175d2 to 0x5175e0, and it is MASM object number 6 in the
  Rich header. Every blob therefore references `__fltused` first.
* The library list is consistent with a VS.NET 2003 project:
  * AdditionalDependencies: `Kernel StateMachine version WSock32 Intro`.
  * The default libs: `kernel32 user32 ... advapi32 shell32`.
  * The project-dependency libs (C, G, ..., A, B) interleaved with the engine import libs.
  * `/DEFAULTLIB` libs: msvcrt, oldnames, msvcprt, atls.

Rich header evidence for the import libraries. The Rich header lists modules by last
occurrence, iterating the libraries in reverse command-line order and then the objects.
* kernel32 was linked from an implib built by 7.10.2067 (93/2067 x2).
* user32 came from a 7.00.9210 implib (25/9210 x2).
* WSock32, version, advapi32 and shell32 came from the Feb 2003 PSDK (93/2179 x8).

## Rounds (pass 1)

* Round 1:
  * Kernel, WSock32, Intro, kernel32 and user32 serve E's references.
  * G is loaded.
  * MessageNet, MissionEngine, SimData, FileManager and movietex follow: this is thunk run
    0x4d6640.
  * A is loaded, then Utils (run 0x50ecb4), B, and DrawLib (run 0x517590).
  * The msvcrt sweep follows: dllsupp, `_controlfp`, atonexit, crtexew, ..., ehvecdtr
    (0x5175e0-0x517c18).
  * oldnames, then msvcprt, then ATL.
* Round 2:
  * Kernel (62 thunks, 0x517f64), then StateMachine and version.
  * kernel32, user32, advapi32 and shell32.
  * C is loaded.
  * SimData (4 thunks), FileManager.
  * msvcrt: secchk, memset, seccinit and `__security_error_handler`, plus the imports
    called by their old names.
* Round 3: kernel32 (the CRT security-cookie imports).
* Pass 2: loadcfg.obj (`__load_config_used`, needed for SafeSEH).

## Reference order (IAT)

The IAT is an unstable qsort of all 669 `.idata$5` contributions, keyed on the DLL name. The
sequence of DLL labels in load order is fixed by the structure above.
`tools/iatfit.py <link.log> <image> layouts/sh3exe_pullorder.json` inverts the original IAT
through the trial link's label sequence. The layout then orders every piece's references by
that rank. `STATIC_TRIGGERS` places msvcrt's static trigger symbols between the MSVCR71
imports, according to the original .text. The procedure converges in two links.

## Open problem: the remaining IAT order

The inversion still asks for 10 infeasible pulls, always in pairs. One pull asks for an
earlier round and the other for a later round of the same DLL:

| DLL | wants round 1 (not referenced by E) | wants round 2 (referenced by E) |
|---|---|---|
| Kernel.dll | `?sFrame@sObject@@2IA`, `?GlobalFind@@...` (array slots 0,1) | `?EngAlloc@@...` (input.cpp 0x40109d), `??1sMaterial@@UAE@XZ` |
| USER32.dll | `PostMessageA` | `ShowCursor` |
| FileManager.dll | `?GetFileSize@@YAJPAD@Z` | `?SetPrivateProfileInt@CIniFile@@...` |
| MSVCR71.dll | `_chdir` | `_findclose` |

The pairs are first-partition swap partners: positions 0, 1, 43, 198 and 318 against 397,
587, 646, 656 and 663. So the DLL label sequence is still slightly wrong. The error is most
likely near the tail of the array, in the round-2 and round-3 blocks.

The thunk order inside the .text runs confirms this. VERSION's IAT already matches, but its
thunks show the pull order VerQueryValueA, GetFileVersionInfoA, GetFileVersionInfoSizeA
(the reverse of G's code order). The relink pulls them in a different order, and its IAT
matches only by coincidence.

Approaches tried that did not reach zero:
* simulated annealing over the per-round counts, scored by thunk order, E references in
  round 1 and matching DLLs;
* moving the end of the command-line objects to 0x4023e0 or 0x402530 (worse);
* treating G as several libraries interleaved with kernel32 and user32;
* phantom references from discarded COMDATs, in E and in G (they diverge);
* all 45 interleavings of kernel32/user32 with StateMachine/version/advapi32/shell32/C.

The persistent demand that `EngAlloc` (called by input.cpp) be a round-2 pull suggests a
structural feature not yet modelled. One example would be a second import library for
Kernel.dll whose members are also named `Kernel.dll`, giving two Kernel blocks in round 1.

The experiment hooks in the layout are the environment variables `SH3_LIB_ORDER`,
`SH3_OLDNAMES`, `SH3_PHANTOM`, `SH3_E_END` and `SH3_PARTITION_OUT`.

## Discarded-COMDAT imports (the most likely explanation of the residue)

Measured with link 7.10 (`tests/test_comdat_imports.py`). Take an import referenced only
from a COMDAT function that nothing references, linked with /OPT:REF:

* its member is **loaded** during the search (`/VERBOSE` "Found");
* it **counts as Import0** in the Rich header;
* it is **dropped** from the import table;
* it **does take part** in the `.idata$5` qsort.

The surviving entries keep the order they got with it present. For example, five imports
alone sort to the rotation `[f01..f04, f00]`, but with three discarded ones they sort to the
identity. `linkorder.sort_idata` reproduces this: sort with the phantom entries included,
then filter them out.

So the original link contained **712 - 651 = 61 such phantom imports**. Plausible sources
are unused inline engine-header helpers and unreferenced methods, discarded by /OPT:REF.
This explains the Rich Import0 count. It also explains why inverting the IAT without the
phantoms asks for impossible pulls (the swap pairs above), because the phantoms shift every
qsort partition.

Search status: `search2.py` (scratch) runs simulated annealing over the per-sweep real
counts plus 61 phantom pulls (block and position). It is scored by thunk order, E's
references in round 1 and thunk rounds. The best result is cost 16 (4 thunk-order
violations), not 0. The phantom DLL labels and positions are 61 free unknowns, so a more
structured search is needed. The DLL labels are unconstrained (Kernel is likely, given the
inline engine headers), and the positions follow the load order of the objects that
contained the discarded COMDATs.

When the set is found, blob pieces can carry unreferenced COMDAT stubs with those
references. The Rich Import0 count would then come from the inputs, and POST could stop
writing the Rich entries.

### Harvest from compiled TUs (`tools/phantoms.py`, `tools/buildtus.py`)

An import that a reconstructed object references but that is missing from the image's IAT
is a confirmed phantom. `python re/tools/phantoms.py re/progress/sh3exe` checks all compiled
TU objects. It finds only **3 of the 61**, all SimData.dll `CEarthCoords` methods:

* `AngleTo` and `FastDistanceTo`, in MisFight;
* `NormalizeCoords`, in MissionGenerator.

The count is the same after recompiling all 41 TUs fresh with the engine headers
(`buildtus.py`, then `phantoms.py build/tus`): still these 3.

The reconstructed engine headers are derived from sh3.exe's own imports and evidence, so
they contain only the inline helpers whose traces survive in the image. The phantoms come
from inline helpers of the *original* headers whose code was discarded, and nothing in the
image records those. A TU that forces every inline of the current headers therefore cannot
surface them; they need the original headers, the DLLs' own inline-expanded code, or
another link-level constraint.
Three of 61 phantoms do not constrain the inversion on their own: adding them alone makes
the score worse.

## Exact load order from the hint/name table (2026-10-27)

link.exe emits `.idata$6` (hint/name) in load order, and imports discarded with /OPT:REF
leave no entry there (measured, `tests/test_comdat_imports.py`). The original's hint/name
table is therefore the exact load order of all 651 surviving imports, with no inference.
`tools/iatfit.py --hint-name` writes it as `layouts/sh3exe_pullorder.json`.

Linking with that order located the last structural errors in our layout:

* **A's dynamic initializers start earlier**: `.text$yc` at 0x51b6e0, `.text$yd` at
  0x51cce0, XCU entry 0x53b1fc, A's `.data` at 0x541c70. These initializers construct A's
  globals. The original pulls Kernel's `??0sRuntimeClass` at A's position, not G's.
* **E's `.bss` runs to 0x544998.** It holds Main.cpp's function statics and Timer.cpp's
  `g_Timer`.
* **`chdir`:** input.cpp calls it by the old name `chdir()`, while G calls `_chdir`. The
  import is pulled at G's position in round 1, and the OLDNAMES alias still loads. The
  layout entry is `OLDNAME_IMPORTS['__chdir'] = {'E'}`.

**Result: 4,151 differing bytes.** The relink's hint/name table is identical to the
original's. Code, headers and data match. The rest is the IAT/INT order and the `[IAT]`
operands.

### The remaining problem, now well-posed (`tools/phantomfit.py`)

The IAT is the qsort of: survivors in their known load order, null thunks, and the 61
phantoms (Rich Import0 712 - 651). The phantoms are then removed.

The model is validated: with the original survivor order and no phantoms it predicts the
relink's IAT exactly (`phantomfit.py validate`, `test_iat_model`). Evidence fixes two
things: MSVCR71's null thunk sits at sequence index 335, and every other null follows its
DLL's name string. What remains is to insert 61 (gap, DLL) pairs. Inside a run of one DLL,
the label is forced. At run boundaries it must be one of the libraries swept in between.

Search results so far (scratch scripts; the starting point is 397 mismatched IAT slots):

* **One phantom explains half.** A Kernel.dll import inserted between the round-2 msvcrt
  block and the round-3 kernel32 block cuts the mismatch from 397 to 214. That is a round-3
  Kernel pull, i.e. a Kernel import referenced only by discarded code in C, the piece loaded
  in round 2. A second phantom in the same boundary gap, MSVCP71 or StateMachine, brings it
  to about 105.
* **The rest only works in combination.** Single additions, beam search (width 16) and
  annealing (free or structured labels, two-level count/placement) plateau at 54-90
  mismatches. They also degenerate into piling phantoms into a few gaps.

The structure suggests these next steps:
* constrain phantom positions per object (TU), using the reconstructed TUs' symbol order;
* or solve the qsort partition by partition. The top-level partition depends only on N=730,
  the labels at indices 0, 365 and 729, and the label counts.

## ATL from the genuine atls.lib (2026-10-28)

The ATL piece is no longer a blob. The library search uses the real ATL 7.1 static library,
`E:/tools/vs2003/atlmfc/lib/atls.lib`, copied from the VS.NET 2003 ISO (`_ATL_VER`
0x0710, 18 members, all comp.id 96/3077), at ATL's place after msvcprt.

* **What gets linked.** Exactly two members: **atlbase.obj** (`CAtlBaseModule`,
  `_ATL_BASE_MODULE70`, `CComCriticalSection`, the shared `CSimpleArray` COMDATs,
  `GUID_ATLVer30/70`, `_AtlBaseModule`) and **atlstr.obj** (`CWin32Heap`, `CAtlStringMgr`,
  `g_strheap`/`g_strmgr`, their `$E` initializers in `.text$yc`/`$yd`, `.CRT$XCL`).
* **Symbol names.** Their code and constants are placed by pattern (`ATL_MEMBERS`,
  `ATL_WINDOWS`), and the two globals the game uses are named in `MANUAL_NAMES`. Game code
  therefore references the ATL functions by their real names.
  * This matters: in pure-blob mode, G's calls into ATL COMDATs such as `CComCritSecLock`'s
    dtor otherwise lose their relocation, /OPT:REF discards those COMDATs, and
    Enter/LeaveCriticalSection drop out of the IAT.
  * Hybrid-compiled code keeps its compiled name for targets inside a library (`name_for_va`).
* **Two layout corrections it exposed:**
  * Pieces now export every `MANUAL_NAMES` symbol. atls.lib's `operator delete` binds to the
    game's own `??3@YAXPAX@Z` (input.cpp, 0x401640); without the export it pulled MSVCR71's
    `operator delete` into the IAT.
  * The 8 bytes at 0x532ec0 (an unreferenced float -1000.0 plus padding) are C's first
    `.rdata` item, not ATL's. The genuine members' `.rdata` ends at 0x532ec0.
* **Result: 3,792 differing bytes** (from 4,151). The pure-blob and hybrid links are again
  byte-identical, the surviving-import load order is still exactly the original's, and the
  `phantomfit` model validates against the relink (0 mismatched slots).
* **First confirmed phantom import.** atlbase.obj references `realloc` from a COMDAT that
  /OPT:REF discards (ATL allocator code). The round-2 msvcrt sweep loads MSVCR71 `realloc`
  between `memset` and `__security_error_handler`, and it is absent from the IAT, as in the
  original. That is 1 of the 61, recorded in `phantomfit.KNOWN_PHANTOMS`; 60 remain. With it
  the no-phantom mismatch is 316 IAT slots (was 397). The greedy steps still point to a
  round-3 Kernel phantom (-> 112) and a round-2 StateMachine one (-> 98).
* **Rich header.** The genuine ATL contributes 2 C++ objects (96/3077) where the blob
  contributed 1. The natural Import0 count is now 652 (651 plus realloc). POST still writes
  the original entry list.
* **Directives.** atlbase/atlstr carry `/DEFAULTLIB:uuid.lib` and `/merge:ATL=.rdata`.
  uuid.lib is not needed (no unresolved symbol) and no uuid member appears in the original's
  Rich header.
* **MSVCR71 null thunk.** `phantomfit.MS_NULL` is now taken from the link log (after
  `??1type_info`, before `?terminate`, sequence index 369). Index 335 was only equivalent
  without the realloc phantom.

## Phantom candidates from compiled TUs (2026-10-28)

A phantom import is any import that a linked object references but that is missing from
the final IAT. `tools/buildtus.py` compiles all 128 reconstructed TUs, and
`tools/phantoms.py build/tus --json ...` lists those references per object
(`tests/test_phantoms.py`). The yield is **78 distinct candidates from 11 objects**:

| object (piece) | candidates |
|---|---|
| SH3\Pages\PageNetLobby/Session/Sync/Results/Classament, PageComLobby (G) | 52 MSVCP71 (`basic_string<wchar_t>`, iostream/streambuf helpers) + 3 MSVCR71 |
| SH3\Pages\PageComMain (G) | 12 KERNEL32, 4 USER32, 2 MSVCR71 |
| Mission\MisFight, MissionGenerator (G) | SimData `CEarthCoords::AngleTo/FastDistanceTo/NormalizeCoords` |
| Sensors (C) | SimData `CEarthCoords::DistanceTo` |
| game\scene (A, its first object) | Kernel `??1sSectorAlignedBox@@UAE@XZ` |

### Evaluation (`phantomfit`, 316 mismatched IAT slots without phantoms)

* 78 candidates exceed the 60 phantoms still missing (61 minus atlbase's `realloc`), so
  part of the set is reconstruction artifacts. The wide-string and iostream STL helpers in
  the Pages objects, and PageComMain's KERNEL32/USER32 set, most likely come from headers
  the reconstruction includes but the originals did not.
* **scene.obj's Kernel phantom is the strongest single signal.** At the end of Kernel's
  round-2 block (A's references come last in that sweep) it alone cuts 316 to 172. This
  agrees with the label-blind greedy search, which also found a late Kernel phantom first.
* The 52 MSVCP71 STL candidates at the end of MSVCP71's round-1 block give 237. PageComMain's
  KERNEL32/USER32 set makes things worse at every block edge (329-478).
* With all candidates placed by insertion order (approximate first-reference keys), the
  result is 418. Annealing their positions within their DLL's blocks, with free inclusion,
  reaches 78-93 slots keeping 56-58 of them. That is no better than the label-blind search
  (54-90).

**Conclusion.** The harvested set does not collapse the search yet: it is too large, it
contains artifacts, and the positions depend on per-object insertion order that the blob
pieces don't model. Two things should improve it:
* as TUs become exact (their reference lists then equal the original objects'), the
  candidate set tightens;
* splitting the pieces into per-TU objects (hybrid) makes insertion order, and thereby
  phantom positions, exact.

**Bonus check (full compiled objects).** Linking full compiled objects instead of spliced
MATCH functions would pull these candidates naturally. The current set implies 651 + 1 + 78
= 730 import members, more than the original's 712, which confirms that the set
overshoots. A full-object link also cannot keep the image layout until all of a piece's TUs
are complete, so it is not done yet.

## Per-TU objects and genuine compiled objects (2026-10-28)

**Command-line objects split.** Piece E is now linked as its four command-line objects,
`E.input`, `E.Main`, `E.Timer` and `E.Window`, in command-line order (`CMDLINE_TUS`).

* `.text` comes from the match reports. Game.cpp, G's first object, starts at 0x402890
  (`CGame::GetClassID`), so Window ends there.
* `split_cmdline()` divides E's other sections by which TU's code references each item:
  * first referencer for `.rdata` (COMDAT constants);
  * a TU's dynamic initializers decide ownership of the globals they construct. Timer.cpp's
    `g_Timer` (0x544878) is Timer's even though Main uses it more often;
  * `.text$yc`/`$yd` and `.CRT$XCU` follow the initializer functions.

  Result:

  | TU | .rdata | .data | .bss | $yc / $yd / XCU |
  |---|---|---|---|---|
  | input | 0x51da78-0x51dab4 | 0x53b2b0-0x53b2b8 | 0x543b08-0x543c10 | - |
  | Main | 0x51dab4-0x51dc24 | 0x53b2b8-0x53b2d8 | 0x543c10-0x544878 | 0x51a250-0x51a2a0 / 0x51bd90-0x51bdd0 / 0x53b014-0x53b020 |
  | Timer | 0x51dc24-0x51dc30 | - | 0x544878-0x544998 | 0x51a2a0-0x51a2b0 / - / 0x53b020-0x53b024 |
  | Window | 0x51dc30-0x51dc48 | - | - | - |

* The image is unchanged (3,792 bytes, identical to the previous link). E's insertion order
  is now per object, as in the original.

**Genuine compiled objects (`FULL_TUS`).** A piece whose TU is complete is linked as the
compiled object itself, from `build/tus`, not as a blob. This needs every function MATCH
and data the object reproduces in full.

* Other pieces bind to the object by real names: its functions from the match report, its
  data and shared COMDATs from its relocations against the original bytes.
* Every MATCH binding and inferred symbol of all match reports names the delinker's targets
  (`known_report_names`).
* **COMDAT carving** (`hybrid.Carve`): a COMDAT (inline method, vtable, constant) that the
  object shares with an earlier piece is offered by that piece as a COMDAT of the same name
  (selection ANY, original bytes and relocations). link then keeps the original's copy and
  discards the compiled object's copy, as it did in the original link.
* **Window.cpp is linked as its genuine Window.obj** (3 functions, 845 code bytes, and 2
  string COMDATs, one of them shared with G and A). The image is byte-identical with and
  without it (`SH3_FULL=0`; `test_per_tu_objects`).
* Not eligible yet:
  * **Main.cpp:** all functions MATCH, but its object lacks Main's 32 bytes of `.data` and
    globals other pieces use (0x51dacc, 0x54469c, `g_crew`). `SH3_FULL_MAIN=1` shows the
    link errors.
  * **input.cpp and Timer.cpp:** STUB functions.
  * **Sensors.cpp (piece C):** one DIFF function.

**Phantom positions.** The candidate phantoms come from G (Pages), A (scene) and C
(Sensors). Their insertion order becomes exact only when those pieces are split into
per-TU objects as well. G/A/B/C are still single members, so the phantom retry waits for
that split. Their TU boundaries exist for Mission (TU_MAP.md) and a part of G, but not yet
for all of G/A/B.

## Per-TU library members and exact insertion order (2026-10-28)

**Members.** G, A, B and C are no longer single blobs.
* `report_members()` derives one member per reconstructed TU from the match reports
  (project TUs only, from `buildtus.all_tus`). A TU's code runs from its first function to
  the next member.
* Code no report covers becomes a **gap member**, starting at the first Ghidra function
  entry after the previous TU. Gaps are recorded, not guessed into a TU.
* `split_piece()` divides each piece's `.text$x/$yc/$yd`, `.CRT$XCU`, `.xdata$x`, `.rdata`,
  `.data` and `.bss` among the members by reference evidence. This is the same rule as for
  E (first referencer for COMDAT constants, initializers own their globals), with `$x`
  stubs counted for `.xdata$x`.

| piece | members | gap members (no report yet) |
|---|---|---|
| G | 112 | 14: 0x412890-0x43d330 (175 KB), 0x490820-0x4b26b0 (139 KB), 0x4ccd0f-0x4d6640 (39 KB), 0x4c4ab0-0x4c81c0, 0x45f880-0x462340, 0x47d450-0x47f8b0, and 8 of 0.3-4 KB |
| A | 13 | none |
| B | 9 | none |
| C | 2 | none |

**One library per member.** In the original, `.text` order is load order, so the members
loaded in address order. The project grouping (SH3, Pages, Mission, menubase, game,
sh3commands) shows separate libraries. With one library holding all of G, link loaded the
members in reference order, which differs, and the image broke.

The layout now emits **one library per member**, in address order at the piece's position.
`link_chain()` adds a synthetic reference from each member to the next
(`__sh3_chain_<member>`), so every member is referenced when its library is searched. The
chain symbols are not imports and do not affect the IAT.

**Early references.** Per-TU members make the insertion order exact. That exposes imports
the original pulled before the first member our recovery sees referencing them.
`early_references()` walks each DLL block of the original order (the hint/name order),
together with the msvcrt members pulled by the pieces (`STATIC_TRIGGERS`). It gives each
import the *suffix minimum* of the first-referencing members, and adds a reference wherever
that is earlier than what the recovery found.

The result is **42 added references** (37 imports, 5 msvcrt statics) in 7 members, with no
contradictions:
* G.SH3_Game: 19, mostly CRT functions and `exception`;
* G.gap_44f700: 11;
* A.game_gameinfo: 5 Kernel virtuals;
* PageNetLobby, MenuMovie: 2 each;
* MisUnitsConfig: `??1CMissionEngine`;
* G.Menu_NavMap: `__alldiv`/`__allmul` (was G.gap_490820 before the Menu TUs were mapped);
* G.Menu_RadioReports: Kernel `??1sController@@UAE@XZ`.

They stand for references in discarded code or references the recovery missed.
`EARLY_REFS` lists them, and `EFFECTIVE_MEMBER` gives the member that inserted each import.

**Result.** The image is identical to the unsplit link, and the surviving-import load order
is still exactly the original's.

**More genuine objects.** **Main.cpp now links as its genuine Main.obj.** Worker W completed
its `.data` and the "Engine Message" string, and it matches 11/11. The layout side needed
four things:
* names for everything a full object references, exported by the owning blob;
* COMDAT strings no matched function references, located by their bytes;
* references into a full object's data rebound as symbol plus addend (`&g_MainCfg + 4`);
* a carve that wins over a spliced copy at the same address (`operator delete`).

**/OPT:ICF is now on**, as in the original. Main's empty `static IgnoreMessage` is folded
into `MenuGroup::OnClose` at 0x4c4d80, which `EXTRA_CARVES` offers as a COMDAT, exactly as
WinMain's stored pointer shows.

The genuine Main.obj also references `WSACleanup` (#116) before `WSAStartup` (#115).
Ordinal imports have no hint/name entry, so this was unknown before. It fixed the WSOCK32
IAT. **The residue is now 3,786 bytes.**

Full-object status:

| TU | status |
|---|---|
| Window.cpp | genuine object |
| Main.cpp | genuine object |
| input.cpp | 13/14 MATCH (CActLoader ctor DIFF); `SH3_FULL_INPUT=1` |
| Timer.cpp | 4/5 (ctor scheduling); `SH3_FULL_TIMER=1` |
| Sensors.cpp (C) | one DIFF |

**Phantoms with exact insertion order.** Each harvested candidate now goes exactly where its
member inserts it (`EFFECTIVE_MEMBER` brackets). The no-phantom mismatch is 314 IAT slots.
These groups improve it:

| phantoms | count | slots |
|---|---|---|
| A.game_scene Kernel `??1sSectorAlignedBox` | 1 | -> 201 |
| \+ G.SH3_Pages_PageNetLobby 52 MSVCP71 (STL) | 53 | -> 120 |
| \+ PageNetLobby 3 MSVCR71 and PageComMain 2 MSVCR71 | 58 | -> 104 |
| \+ two found by greedy: a round-1 Kernel import at the very start (E.input) and a round-1 FileManager import in G, then one swap refinement | 60 | -> **48** |

With atls' `realloc` that is **61 phantoms, exactly the Rich header's Import0 surplus
(712 - 651)**. The 48 remaining slots are spread over USER32 (7), Utils (10), DrawLib (16),
MessageNet (4), FileManager (5), Kernel (3) and VERSION (3).

PageComMain's 12 KERNEL32/4 USER32 candidates and the SimData candidates make the fit
worse at their exact positions, so they are most likely reconstruction artifacts.
The search state is in the scratch files `swapfit.json` and `exact_windows.json`.

The phantoms are not yet carried into the relink, so the residue is unchanged. That needs
discardable COMDAT stubs in the members; the next step is to put the 61 into the pieces as
such stubs.

## Phantom imports in the relink (2026-10-28)

**Mechanism.** `layouts/sh3exe_phantoms.json` lists 60 phantoms; atls.lib's `realloc` is the
61st and comes with the genuine library. Each entry gives the member, the import symbol,
and an anchor survivor plus side (+1 just after it, -1 just before it).

* Every member gets one discardable stub per phantom (`relink.add_phantom_stubs`): an
  unreferenced COMDAT `jmp [__imp_X]` with a unique name.
* The phantom import is ranked right next to its anchor in the member's symbol order, so
  link inserts it at that point. link loads the import member and /OPT:REF drops the stub
  and the import, exactly as the original's discarded code did.
* `SH3_PHANTOMS=0` disables the stubs.

The phantoms are:

| member | phantoms | source |
|---|---|---|
| G.SH3_Pages_PageNetLobby | 52 MSVCP71 (std::string / iostream helpers) + 3 MSVCR71 | compiled TU (tools/phantoms.py) |
| G.SH3_Pages_PageComMain | 2 MSVCR71 (`_resetstkoflw`, `wcscpy`) | compiled TU |
| A.game_scene | Kernel `??1sSectorAlignedBox@@UAE@XZ` | compiled TU |
| E.input | Kernel `??_U@YAPAXIPBDH@Z` (`operator new[](size_t, const char*, int)`) right after `EngAlloc` | **inferred** (worker AV): the ctor's `new(__FILE__, __LINE__) HMODULE[n]` only matches through the inline form, which emits no reference; a dllimport declaration puts the import exactly at EngAlloc's slot |
| G.Menu_MapTools | FileManager `?SetSaveLoadPath@@YAXPAD@Z` between `GetSaveLoadPath` and `GetSaveLoadFile` | **name guessed**: the fit needs a FileManager import here; MapTools (`CMapTools::OnReceive`, 0x4ab070) first references both neighbours and FileManager.h declares SetSaveLoadPath next to GetSaveLoadPath. The import's name cannot affect the image (the qsort key is the DLL name) |

**Results:**
* **link.exe now loads 712 import members, the original's Rich Import0 count, naturally.**
* **951 differing bytes** (from 3,786). The 50 remaining IAT slots and the `[IAT]`
  operands that depend on them are all of it.
* The phantomfit model with these phantoms predicts the relink's IAT exactly; MSVCR71's
  null thunk moves to sequence index 359 with them present (`test_phantom_imports`).

**Rich header from the inputs.** kernel32.lib and user32.lib are now copies of the PSDK
libraries with the descriptor comp.ids of the original's import libraries: 93/2067 for
kernel32, 25/9210 for user32 (`comp_id_implib`). The import members themselves are
identical short imports.

With that, link.exe's own Rich header (`SH3_POST_RICH=0`) has **exactly the original's
eleven entries in the original order, and every count but one equal**:
* the exception is C++ objects, 144 against 172. Twenty-eight TUs still hide inside gap
  members and blobs;
* the original also reserved 14 slots (0x18 bytes of padding) and wrote 11. Nothing in the
  inputs explains those three slots yet.

POST therefore still writes the entry list, now only to fix the C++ count and the
reservation, plus the timestamp.

**The remaining 50 IAT slots.**

| DLL | slots |
|---|---|
| DrawLib | 16 |
| Utils | 10 |
| USER32 | 7 |
| FileManager | 5 |
| MessageNet | 4 |
| Kernel | 3 |
| VERSION | 3 |
| MSVCR71 | 2 |

They are local displacements inside small qsort partitions. For example VERSION comes out
[2,0,1] instead of [0,1,2], and Kernel's first-loaded import sits two places off. Every
search starting from this set stays at 48-50: single additions, single removals, moves
within the members' windows, and annealing over all positions and labels, with the count
fixed or free.

So the missing difference is a different *combination* of phantoms, not one more or one
fewer. The likeliest sources:
* the two placeholders (their real members and names);
* phantoms inside the 14 gap members of G, whose TUs are not reconstructed;
* which of PageNetLobby's 52 STL helpers the original object actually emitted.

### Gap members resolved (2026-10-28)

Most of the "gap" members were tooling artifacts, not missing source. Two causes:

* **Reports that bind shared inlines.** A match report also binds inline functions that the
  linker kept from another TU. PageBarracks binds copies at 0x40a690-0x40d5b0, inside
  PageTorpedo's range. The report's minimum address therefore fell into an earlier member,
  and the whole TU was dropped as overlapping, which produced the 175 KB "gap" at
  0x412890-0x43d330.
  `report_members()` now takes each TU's core cluster first. A TU then owns all its
  functions that do not lie in another TU's core.
* **Unannotated head and tail functions.** `tu_map_ranges()` reads the TU-map tables (rows
  with or without backticks; 137 rows). A member grows over the code range its map assigns
  it, so a TU's unreconstructed functions no longer become gap members.

G now has 101 members and **one** gap: **0x490820-0x4b26b0 (139 KB, `G.gap_490820`)**. No
source file and no TU-map row covers it. The Pages map notes that 0x490820 starts a TU
built against `../../../lib/include\TVector.h`. This range has been reported to the
startup agent. The FileManager placeholder phantom sits in this member, and the Kernel one
in input.cpp. Their real names need the original source of those TUs.

The image is unchanged (951 bytes), and the surviving-import load order is still exactly
the original's.

**Update: the gap is mapped.** Worker AE split 0x490820-0x4b26b0 into 15 TUs under
`src/Menu` (TU_MAP.md there: RadioReports, PageLoading, SoundSM, SaveMsgs, MenuCtlFactory,
MapGrid, Gui/Dials, UnitPicker, NavMap, Menu, PeriscopePage, GunSight, ListModelCtl,
TerrainPal, PeriscopeView). `report_members()` picks them up with no layout change, and G
has no gap left. The FileManager phantom moved to `G.Menu_MapTools`. Worker AH later split NavMap: `NavMap.cpp` covers 0x4a31d0-0x4a9d1f and `MapTools.cpp` covers 0x4a9d20-0x4ad4ff. The split is proven by the out-of-line `CMapTools::IsActive`/`Finish` calls under /Ob2. Left in NavMap, the stub cost 43 bytes. `build_pieces` now
rejects a phantom whose member no longer exists. Before that check, the stub was silently
dropped: Import0 fell to 711 and the residue rose to 1,129 bytes. The early references and
the insertion-order pin were refreshed (`tests/data/sh3exe_insertion_order.json`). Still
951 bytes.

A fresh harvest over all 128 TUs gives the same candidates as before. One exception:
game\scene.cpp no longer emits `??1sSectorAlignedBox`, although the IAT fit strongly
supports that phantom.

## Phase 2: hybrid build (compiled source spliced into blobs)

`tools/hybrid.py`, `HYBRID_TUS` in the layout (on by default; `SH3_HYBRID=0` links pure
blobs). For each reconstructed TU of a piece:

1. The layout compiles the TU exactly as `sh3match.py` does (build.json flags, original
   build path). The output goes to `build/relink/sh3exe/hybrid/<tu>.obj`.
2. It takes the functions that the TU's match report (`re/progress/sh3exe/.../<tu>.json`)
   marks `FUNCTION`/`MATCH`. A function is spliced only if its compiled section has the
   original size and identical bytes outside the relocated fields.
3. **Splice.** The piece's object is rebuilt as ONE object. Its sections follow the original
   address order: original-byte chunks for everything not proven (STUB/DIFF/missing
   functions, padding, all data) and the compiled sections, with their own relocations, at
   their original addresses. COMDAT selection is cleared, so /OPT:REF keeps them. Since
   everything stays in one object, the link order is unchanged.
4. **Relocation binding.** For every compiled relocation, the target address is recovered
   from the original field and the compiled addend:
   * targets inside the piece get a symbol of the compiled name, or a local one for statics;
   * imports keep their name, spelled through `OLDNAME_IMPORTS`, so `_getcwd` in source
     becomes `__imp__getcwd`;
   * other targets use the delinker name of that address, which the owning piece then
     exports.

   The original-byte chunks keep their delinker relocations, except where a site falls
   inside spliced code.

Every TU with a `build.json` for sh3exe takes part. `tools/buildtus.py` compiles them all
into `build/tus/`, and each spliced function goes to the piece that owns its address.

Further rules:
* Compiled sections take the alignment their original address allows.
* A function proven by two TUs is spliced once.
* Reloc targets inside the piece get piece-local names (`$h_<va>`), because a compiled
  name such as an inline COMDAT can exist in several pieces.
* `.sxdata` is rebuilt from the piece's SafeSEH handler addresses, so G and A work too.
* A TU that fails to compile simply stays original bytes.

Current state (2026-10-22): **1,254 compiled functions, 126,956 bytes, 10.9% of .text**.

| piece | functions | bytes |
|---|---|---|
| E | 31 | 5,270 |
| G | 988 | 95,202 |
| A | 53 | 5,690 |
| B | 182 | 19,723 |

The image is byte-for-byte the same as the pure-blob link (24,067 bytes off the original,
all in the known IAT residue). `tests/test_relink_sh3exe.py::test_hybrid_build` checks this.
The relink writes `build/relink/sh3exe/hybrid_coverage.json`, and `tools/progress.py` prints
it as "BUILT FROM SOURCE".

## Post-link step (`POST` in the layout)

link 7.10 cannot produce these two header items, so `POST` writes them:

* **TimeDateStamp = 0x42AE9B3E.** link always writes the current time.
* **The Rich header.** `POST` writes the original entry list and recomputes the checksum with
  link's algorithm (verified on the original: key 0xB2AB2C44). It reserves 14 slots, as the
  original did (0x18 zero bytes before `PE\0\0`, e_lfanew = 0x108), and moves the PE header
  there. Two parts cannot be produced from the inputs:
  * The original counts 712 Import0 objects, but exactly 651 import members are loaded. The
    61 extra are imports used only by discarded COMDATs (see the section above). Our blobs
    do not carry those references yet.
  * link reserved 14 entries and wrote 11.

  **Tested: duplicate loads do not explain the 61 extra Import0 entries.** The gap
  (712 - 651 = 61) is close to the 62 Kernel thunks, which raised the idea that some imports
  were loaded twice from two libraries for the same DLL. Experiment
  (`dupimp.py`, scratch):
  * lib1 has `f` as a DATA import and lib2 has `f` as code. An object referencing
    `__imp__f` and `_f` makes link load lib1's member and then lib2's.
  * The second load fails with LNK2005 (`__imp__f already defined`) and LNK1169.

  So link 7.10 cannot load a second import member for the same symbol, and a successful link
  cannot count one import twice.

  A static library that embeds Kernel.dll import members (lib.exe merging an import library)
  would make those members load during that library's round-1 sweep. Their thunks would then
  sit inside or right after the game code, not in the round-2 run at 0x517f64. That variant is
  contradicted by the image.

  Pass-2 loads are counted once: loadcfg.obj is loaded in pass 2 and the relink's 95/3077
  count is the original's 15. An object without `@comp.id` counts as 0/0.

  Most of the other counts do follow from the inputs. The current relink naturally gets
  105/2067 x5, 15/3077 x6 and 95/3077 x15, in the original's order. The 96/3077 count of 172
  needs the blobs to be split into objects as the TUs are reconstructed.

## Partition fixes made here

* E/G split and a COMDAT rule for `.rdata`: the first piece that references an item owns it.
* `.rdata$r` 0x5330a0-0x5330f0 belongs entirely to msvcrt's ti_inst.obj.
* ATL's `.rdata` starts at 0x532e64 (IID_IAtlStringMgr).
* `.bss` ends with the CRT commons at 0x63111c.
* E's `.rdata` starts at 0x51da78 (8-aligned).
* Section alignment is the low alignment of the original start, capped per group: link
  aligns a section group to the largest alignment of its contributions. The caps are
  `.rdata` 8, `.xdata$x` 8, `.CRT$XCU` 4, `.bss` 8.

## input.cpp as a full object; phantom stubs in compiled objects

input.cpp matches 14/14 and is now linked as its genuine compiled object (default;
`SH3_FULL_INPUT=0` restores the blob). Two tooling changes made that possible:

* **Phantom stubs in full objects:** `relink.FullObj`. It inserts each phantom's undefined
  `__imp_` symbol into the compiled object's symbol table right after its anchor import.
  link.exe inserts externals in symbol-table order, which makes this the load order. The
  stub COMDAT is appended at the end of the object, as for blobs. Relocations, `.sxdata`
  and weak-external tags are remapped to the new symbol indices. Without the stub, the
  full input.obj loads 711 imports and the image grows to 1,464 differing bytes. With it,
  the image is 951, the same as the blob.
* **Ambiguous COMDAT strings:** `full_object(cpp, member, referenced)`. When a COMDAT's
  bytes occur more than once in .rdata, three filters apply in order:
  1. keep hits inside the member's own .rdata partition, 4-aligned;
  2. drop hits inside data another known symbol already occupies (the `__real@` constants);
  3. keep the hit that other code references.

  input.cpp's `""` (`??_C@_00CNPNBAHC@?$AA@`, at 0x51da7c, used by 39 G members through
  string pooling) resolves this way.

`tools/phantoms.py` now skips references that a scanned object defines itself.
`CEarthCoords::DistanceTo` and the other CEarthCoords methods resolve to sh3.exe's own
copies (CareerUtils.cpp, MapTools.cpp, RadioReports.cpp), not to SimData imports.
`DATA_NAMES` in the layout names blob data that source references, e.g. 0x5fcdfc
`?g_nOfficers@@3HA`.

## Full library members (2026-11-04)

**Measured today:** 654,748 of 1,163,146 `.text` bytes come from compiled source (56.3%; it was 48%).
The residue is still 951 bytes (the IAT order). 42 sh3exe TUs match completely (no STUB, every
function MATCH): Window, input and Main (already full objects), plus SensorParams (C), ConfigureMan,
GameInfoSensor (A), MenuCmd, SoundCmd, VoiceCmd (B), and in G the Menu TUs Dials, GunSight,
PeriscopePage, SaveMsgs, SoundSM, TerrainPal, UnitPicker, MisConsole, MisUnitsDestroyed and 25 Pages
TUs (PageComMain, PageMessage, PageCredits, ...). About 40 more have one STUB left.

**Tooling added** (inert unless used; the default relink is unchanged at 951):
* `SH3_FULL_MEMBERS=G.SH3_Pages_PageCredits,...` links library members (piece letter + TU path
  below `silenthunter3/src` with `_`) as their compiled objects (`member_cpp`).
* `link_chain` also works FROM a full object: `relink.FullObj.extra_refs` appends the chain reference
  as the last undefined symbol, so it is inserted after the object's own externals. Chain targets use
  the object's own function at the member start (`FULL_FIRST_SYMBOL`), not a shared COMDAT such as
  operator new.
* `full_object` also resolves the references of inline COMDAT copies whose surviving copy another TU's
  report binds (`REPORT_ADDR`): link resolves a discarded duplicate's references too.

**Two blockers found** (`E:\SH3\build\ra\comdatx.py` lists the extra COMDATs per complete TU):
1. **Extra inline COMDATs.** Most complete Pages TUs emit `MenuGroup::Action` and `MenuPage::Action`,
   which menubase/menucontrols.h defines inline. The surviving copies in sh3.exe are at 0x4d6350 and
   0x4d6460, far after the Pages members. COMDAT selection keeps the first loaded copy, so in the
   original the Pages objects did NOT define them, while ours would put their (non-matching) copy
   first. Many TUs also emit inline header members whose surviving copy no report binds yet
   (`MenuText::GetFont/SetFont`, `??_U`/`??_V`, `CMenuInput::HasEvent`).
   Pages TUs with such "later" extras cannot become full objects until the header matches the
   original's inline set (Pages/Menu agent).
2. **ICF survivor flip.** Any full library member tried (SensorParams in C, ConfigureMan in A) moves
   the folded `MenuGroup::OnClose` / `~CSeaEnv` / Main `IgnoreMessage` group: its survivor lands at
   0x401830 in Main's range instead of 0x4c4d80 (the `EXTRA_CARVES` carve in MisNet). That shifts
   everything after it by 0x10 (1.1 MB of residue). A full object adds its functions to link's
   /OPT:ICF sort as COMDATs, while the hybrid blobs splice the same code as plain sections ("COMDAT
   selection is cleared"), so the qsort array differs from the original's. The next step is to model
   this group with linkicf (link710-icf.md) and keep its survivor: a fitted dead node or a COMDAT
   flag on the spliced copies, chosen under the fit-scoring rule.
No member is promoted yet. The 50 IAT slots (goal 3) are untouched.

### COMDAT splices (2026-11-04, opt-in `HYBRID_SPLICE_COMDAT=1`)

Spliced compiled functions can keep their COMDAT flag (selection ANY, a piece-unique name
`$sp_<piece>_<va>`), so the hybrid blobs enter link's /OPT:ICF sort as the original's objects did.
What it took:
* **References inside a piece.** The delinker records no relocation for references within one piece,
  because the piece used to be one layout (`Delinker.intra` now keeps them). As COMDATs, 2,592 spliced
  functions were then unreferenced for /OPT:REF and dropped (the image shrank by 420 KB).
  `build_hybrid` now turns each intra-piece reference from an original-byte part into a spliced
  function into a relocation with the original field as addend: 1 function is still dropped,
  and the image has the original size.
* **Functions ICF must not fold.** Every spliced function exists at its own address in the original,
  so none was folded there. Byte-identical splices (same bytes and relocation targets) stay plain
  sections, and so do 14 more that link folds through identical callees: Locations' `_Tree`
  instances, Sea 0x505cf0, PageNetLobby/PageNetResults. They are listed in
  `layouts/sh3exe_splice_nocomdat.json`, collected from `/VERBOSE` with `build/ra/icfspl.py`. The
  original probably could not fold them because of their EH data (.xdata$x), which the splices do not carry.
* **Result: 1,096,484 differing bytes, not adopted.** With no spliced function folded, two ICF groups
  still pick the other survivor: `MenuGroup::OnClose`/`~CSeaEnv`/Main's `IgnoreMessage` (Main's
  `.text` instead of MisNet's 0x4c4d80, which shifts everything by 0x10) and msvcrt `__matherr`/`__setargv`
  (merr instead of dllargv). Both are survivor-order effects of link's unstable qsort. The array now
  holds every spliced function, but the STUB/unproven code in the original-byte parts is still plain
  sections, while it was COMDATs in the original. Closer next steps: (a) function-level COMDAT
  sections for the original-byte code too (Ghidra function boundaries, delinker + intra relocations,
  so sizes and relocation counts are the original's), or (b) a linkicf model of the sh3exe array
  (`icf_want_from_image.generic_model` reads the build: 3,353 nodes, but it does not yet see these
  groups).

### Function chunks as COMDATs (2026-11-04, opt-in `HYBRID_CHUNK_COMDAT=1` with `HYBRID_SPLICE_COMDAT=1`)

The original-byte code of every piece is split at the Ghidra function starts into one section per
function (`hybrid.Chunk`, a COMDAT named `$fn_<piece>_<va>`). Each chunk is trimmed to the function
alone: the trailing int3 run is dropped when the next section's natural alignment reproduces the next
start (link pads with 0xCC). Intra-piece references into any COMDAT section (spliced or chunk, at any
offset) become relocations relative to that section's symbol. Chunks that link would fold or drop
join `sh3exe_splice_nocomdat.json` (23 more, collected by `build/ra/icfspl.py`; after one round, no
COMDAT is folded or dropped). Every piece is built as a HybridBlob under the flag.
Result: the image has the original size, and the msvcrt `__matherr`/`__setargv` group now keeps the
original's survivor (dllargv). The `MenuGroup::OnClose` / Main `IgnoreMessage` group still keeps Main's
copy (1,104,880 bytes). The original's ICF array also holds the *discarded duplicate* COMDATs, i.e.
every TU's own copy of shared inline functions, and the hybrid blobs cannot contain those: they are not
in the image. Next ((b), before any fitted node): model this group with linkicf. `generic_model` reads
only the command-line objects (E, Main, Window: 3,723 nodes, all from `.text` of those plus the blobs'
symbols). It must also read the library members in link's load order (`/VERBOSE` "Loaded") to see the
sh3exe array.

### Discarded duplicates from compiled objects (2026-11-04, opt-in `HYBRID_DEAD_DUPS=1`)

Option (b), with no fitted node. For each piece that has a compiled TU object, `dead_duplicates(member)`
(layouts/sh3exe.py) walks that object's code COMDATs in order. The TU's own functions are skipped (they
only move the insertion point). A COMDAT is also skipped if any report places its name anywhere in the
image, or if an earlier member has already contributed it (`DEAD_SEEN`, load order, so each name enters
once at its first definition, as in link's array). Every other COMDAT becomes a dead COMDAT `.text`
section in the blob, right after the own function that preceded it: `0xCC * max(size, 4*nrel, 1)`, with
`nrel` DIR32 self-relocations, so the (reloc count, size) sort key matches the real copy. Nothing references
it, so /OPT:REF drops it after ICF has sorted it. Count: 1,912 dead sections (the first try added all
3,791 copies without deduplicating and changed nothing).
**Result: with `HYBRID_DEAD_DUPS=1 HYBRID_SPLICE_COMDAT=1 HYBRID_CHUNK_COMDAT=1` the relink is 951
bytes, the known residue (IAT/INT order only).** Both ICF groups now keep the original's survivor
(OnClose at MisNet 0x4c4d80; dllargv). The default build is unchanged (951; test_relink_sh3exe:
6 passed, 1 xfail). All three flags are disabled when `SH3_HYBRID=0`.

Full members under the three flags (`SH3_FULL_MEMBERS=<member>`, one at a time):
* `C.Sensors_SensorParams`: 951, test_relink_sh3exe green. Promotable.
* B InOutCmd MenuCmd 44,829 / SoundCmd 38,712 / VoiceCmd 1,103,127; G Menu SaveMsgs, TerrainPal,
  UnitPicker, Mission MisConsole about 1.1 M (layout shift: their COMDAT set differs from the blob's).
* Link errors: Gui_Dials (LNK2005 `operator new[]` debug placement, defined in the TU as well as elsewhere),
  SoundSM (LNK2005 `g_SoundSMRegister`), MisUnitsDestroyed (LNK2005 `g_AirStrike`): the data is
  also in another blob. GunSight (unresolved `_$E2` in PeriscopeView), PeriscopePage
  (`MenuGroup::UpdateScroll`), PageComMain/PageMessage (`MenuItem::DrawFr...`): these depend on the
  menucontrols.h inline-set change. A.game_GameInfoSensor: build error (empty section in the reader).

### Model on by default (2026-11-04)

`HYBRID_SPLICE_COMDAT`, `HYBRID_CHUNK_COMDAT` and `HYBRID_DEAD_DUPS` are now on unless set to `0`
(all three are off for `SH3_HYBRID=0`; `hybrid.splice_comdat_on()`). `FULL_MEMBERS` defaults to
`['C.Sensors_SensorParams']`, which is dropped again when any of the three flags is `0` (it was
only checked with the whole model). Result 951; test_relink_sh3exe 6 passed, 1 xfail; the
insertion-order pin did not change (SensorParams adds no import pull). Wall time of
`relink.py layouts/sh3exe.py` on the shared, loaded machine: model off 91/53/87/116 s, model
on 45/105/133/68 s, i.e. no measurable change against the noise.

### .bss tail of a piece (split_piece, `SH3_BSS_TAIL=0` restores the plain fit)

G's .bss ends in a 620 KB block (0x5657cc..0x5fd920, after menucontrols' own .bss) whose items are
not in member order: globals of PageBarracks, CareerUtils, PageUboat, PageTorpedo ... interleaved.
The isotonic fit then gave PageBarracks all of 0x547080..0x5fd91c and 80 later members no .bss at
all, so a full member's own globals (SoundSM `g_SoundSMRegister`, MisUnitsDestroyed `g_AirStrike`)
were also defined by PageBarracks' blob (LNK2005). Rule now: once the last member's own .bss has
begun (its first sole-referenced item), the rest of the section is the last member's. Only G
changes (37 members); the new ranges agree with the compiled objects (Dials 4 bytes, MisUnitsDestroyed
0x38, SoundSM from 0x5540a4). Default image unchanged (951). What that tail is (link's placement of
some globals at the end of the library's .bss) is not explained yet.

### Full-member prerequisites (2026-11-04)

A full object is laid out in object order, so beyond "every function MATCH" it needs:
1. **emission order = address order** (sh3match reports it; the report json now saves
   `emission_out_of_order`, which was computed after the report was written before);
2. **the object's own .text spans exactly the member's range**;
3. every symbol it references is exported by some piece (a reference to a function whose report
   is not MATCH, e.g. `MenuItem::DrawFrame` 0x4cba40 DIFF, is now exported from its address via
   `_all_report_addr`; before, PageUZO/AttackPeriscope/... failed with LNK2001);
4. its data symbols lie in its own data partition (see .bss tail).
`build/ra/fullcheck.py` checks 1 and 2 for every complete member. Most complete Pages fail 1:
cl 13.10 emits a class's `??_G` either right after the constructor (PageNetFinal, PageMessage, ...)
or at the end of the TU (MisUnitsDestroyed, with `__declspec(noinline)` on the destructor), while the
original has it elsewhere. Moving `Clear`/`Add(CDestroyedUnit*)` of MisUnitsDestroyed.cpp ahead of the
constructor (same `__LINE__`s) fixes all but `??_GCDestroyedUnit` (0x4c8350, between ctor and dtor in
the original). Not applied: it does not promote the member on its own.
Other findings:
* MisUnitsConfig.cpp read `extern int g_nDefaultTimeCompression // 0x554c7c`, which is
  `g_AirStrike.m_nStepsBetweenSessions` (0x554c48 + 0x34); renamed (53/59 unchanged), so blobs no
  longer name a symbol nobody defines.
* Gui/Dials.obj defines COMDAT `??_U@YAPAXIPBDH@Z` (EngOperators.h inline operator new[](size, file,
  line)) while Kernel.lib's import member (loaded for the phantom `__imp_??_U`) defines it too:
  LNK2005. `KERNEL_API inline` was tried by the Kernel agent: mixed over the DLLs (eventcamera test
  fails), reverted. Dials also fails prerequisite 1, so it is moot for now.
* `A.game_GameInfoSensor`'s reader crash was an empty (0-byte) object from a concurrent compile;
  full_object now links the blob in that case (it also returned a 2-tuple on that path, now 3).

### Promotion round 2 (2026-11-04)

* **Promoted:** `G.SH3_Pages_PageAttackPeriscope` (951 with SensorParams; default FULL_MEMBERS).
* **Full objects and the dead-copy order:** a full object's COMDAT names used to enter `DEAD_SEEN`
  before any blob was built, so an *earlier* member's dead copy of the same inline function was
  suppressed and the candidate moved to the full object's position (UZO: 1,104,930 -> 74,555
  after the fix). Now `FULL_DEFINED[member]` joins `DEAD_SEEN` only when `dead_duplicates` passes
  that member in load order. Default unchanged (951).
* **Still blocked by ICF survivor choice** (unstable qsort over the whole candidate array; each
  promotion changes the array, so this needs the linkicf model before any more trial and error):
  PageUZO (74,555: `??_GCPageUZO` vs AttackPeriscope's `??_E`, and the msvcrt merr/dllargv group
  flips), PageObsPeriscope (its `??_E` is selected over UZO's 0x475850), PageStatus (686,233:
  `??_GCPageStatus` shares 0x48d590 with GroupComStatus), SoundSM (566,999: its own copy of
  `??_GCAction@SME` survives, while the original's is at 0x516bb0 in AI_SM_Actions with SoundSM's
  `??_GCHasExtMsgAction`/`??_ECPlayExtMsgAction` folded into it; probably a header question: the
  original SoundSM may not have emitted `??_GCAction@SME` at all).
* **Source fixes from the trials:** UnitPicker.cpp now *defines* `g_pUnitList` (0x5543e0) and
  `g_pUnitPicker` (0x5543e4), its own .bss per the TU map; they were `extern` with no definition
  anywhere (20/20 unchanged).
* **Others:** TerrainPal 1,104,908, ConfigureMan 578,351 (extra `??_GCIniFile` copy), GunSight
  (PeriscopeView's blob references `_$E2`, a TU-local initializer name), MenuCmd/SoundCmd/VoiceCmd,
  SaveMsgs, MisConsole, GameInfoSensor, Dials, MisUnitsDestroyed and most complete Pages fail the
  emission-order prerequisite (fullcheck.py).
* **test_relink_sh3exe is private per process:** `RELINK_BUILD` and `BUILDTUS_OUT` (new in buildtus)
  point into the test's relinktmp directory for both relinks it runs, so insertion_order.json,
  implibs, coverage and the compiled TU objects are its own; the pin test reads the private copy.
  Two concurrent runs: both 6 passed, 1 xfail. The transient failure was most likely two processes
  compiling the same TU into the shared `build\tus` path (an empty .obj was seen twice);
  buildtus.compile_one now also recompiles when it finds the object empty.

### Model back to opt-in: it was fitted to stale objects (2026-11-04, later)

`dead_duplicates` reused whatever object `build\tus` held for a TU and compiled only a missing one.
Several of those objects were older than the current sources, among them builds from before
menucontrols.h lost its inline `MenuGroup::Action`/`MenuPage::Action` (about 40 copies). Compiled
fresh, the three flags give **1,114,896** (both groups flip back: Main's `.text` survives
OnClose's group; dllargv/merr flips), and the "951 with the model" only held for those stale objects.
`dead_duplicates` now uses only objects compiled in the same process (`buildtus.compiled_now`,
else it compiles). The test's private build exposed this (its fresh objects gave 1,119,769). The
three flags are opt-in again and `FULL_MEMBERS` is empty by default; the fresh default build is 951,
as before the model. Also taken back: the AttackPeriscope promotion (measured against the same stale objects).
The full-object DEAD_SEEN ordering fix stays (`SH3_DEAD_FULL_ORDER=0` restores the old order).
Next step for the model: rebuild the candidate array from fresh objects and model it with linkicf
before adding anything.

### ICF survivors from the real array (2026-11-04, fresh objects)

`build/ra/icfarr.py` dumps link's real candidate arrays (`icfcheck.real_icf_array`, the qsort hook)
of a relink directory. Default build (951): `.text` array of 171 nodes; with MisUnitsDestroyed as
a full object: 180 (its 9 code COMDATs). Running `linkorder.crt_qsort` on the keys reproduces link's
choice in both cases: the two size-1/no-reloc nodes (`ret`) sort as [89 (MisNet's OnClose carve),
24 (Main.obj's static `.text`)] in the default, and as [24, 90] with the 9 extra nodes, so Main's copy
survives and everything after 0x402430 shifts by 0x10 (1,102,703). The msvcrt merr/dllargv group is
unaffected there.
Consequence: in sh3.exe the survivor of these groups is decided by where equal keys land in an
unstable sort of an array that is not the original's (ours has 171 nodes, the original thousands).
The default build is right by that luck, the stale-object model was right by the same luck, and
any added full object can flip it. Rebuilding "the" original array would need every original
object's COMDATs, including discarded duplicates of TUs whose source does not match yet. So no
model from fresh objects can be *derived* for this group; it can only be fitted.
Options for the coordinator: (a) a fitted steering choice per promotion, scored by the fit rule;
(b) make the array outcome irrelevant: the hybrid keeps a group's non-survivor copies out of the
array (no COMDAT), which is what the default does, and full objects whose COMDATs join a group (Main's
static `.text`) are the problem; (c) promote only full objects whose COMDAT keys leave the sorted
order of the existing group members unchanged (checkable offline with the simulation, no link).

### Offline promotion check and FITTED steering nodes (2026-11-04, coordinator decision (c) then (a))

`tools/icf_promote.py BUILD [MEMBER..]` rebuilds link's `.text` /OPT:ICF array by name from a
relink directory: command-line objects, then the library members in /VERBOSE load order (system
library members such as msvcrt's merr.obj extracted with `link /lib /EXTRACT`), each code COMDAT
once. Two rules were needed to match the real arrays exactly (171/171 default; 180/180 with
MisUnitsDestroyed full; 181/181 with a steering node): a COMDAT whose name an earlier object
already defines in a plain section (the G.SH3_Game blob's `??2@YAPAXI@Z`) joins the array at that
earlier object's position; /OPT:REF-discarded nodes come from link.log's "Discarded" lines (a
substituted object's: unreferenced). `linkicf.fold` on it reproduces link.log's fold groups.
Check (c): substitute the member's compiled object and refold; PASS when every group keeps its
survivor and no new group involves the member. Result: none of the 11 candidates passes
(MisUnitsDestroyed, SensorParams, ConfigureMan, TerrainPal, GunSight, UnitPicker, PageStatus flip
OnClose; AttackPeriscope, ObsPeriscope, UZO, PeriscopePage, ... flip merr/dllargv; some also add
groups). Fit (a): `icf_promote.fit` tries one FITTED dead node (unique bytes, only its key matters)
at every host member and key (size 1..48, 0..2 relocations) under the fit-scoring rule. The layout
emits it right after the host blob's first section (`FITTED_ICF_NODES`, `dead_after`), i.e. before
the host's carve COMDATs, which is where the model inserts it (the first try put it after them in
the model only and the real link disagreed; the model at the real position reproduced link).
**Promoted: MisUnitsDestroyed** (its ??_G order fixed in source, see cl-emission-order.md) with
the FITTED node (G.Mission_MisNet, 7 bytes, 1 relocation), one of 75 fits: 951.
`SH3_FITTED_ICF=0` drops the nodes. They must be refitted whenever the set of full members or
anything before the host in the array changes.
**Promoted second: C.Sensors_SensorParams**, fitted on top of the MisUnitsDestroyed node
(build/ra/fitrun.py on a base relink with MisUnitsDestroyed full): node (G.Mission_CampaignRadioMessages,
1 byte, 0 relocations), 951, test_relink_sh3exe 6 passed / 1 xfail, insertion-order pin unchanged.
Hosts must be blob members (a full member cannot carry a node). Next candidates (no new fold
groups in the check): ConfigureMan, AttackPeriscope, ObsPeriscope, UZO; refit each on a fresh base
that has the previous promotions.

### IAT slots: bounded phantom search (2026-11-04)

`tools/iat_phantom_search.py BUILD [search OUT.json]` turns the layout's 60 phantoms
(`sh3exe_phantoms.json`: anchor + side give the gap; the DLL comes from the relink's /VERBOSE
"Found (__imp_X) ... Loaded lib(dll)") plus atls' realloc into phantomfit's (gap, dll) model.
The model reproduces the relink exactly: **50 slots** (Kernel 3, USER32 7, MessageNet 4,
FileManager 5, Utils 10, DrawLib 16, MSVCR71 2, VERSION 3). The search is deterministic and
bounded: remove each phantom, relabel each to every DLL its gap allows, move each within its
member's window (+-3 gaps), add one at every gap and label, and pairs of the best 40 single changes:
1,911 evaluations, all written to `re/progress/iat/phantom_search_2026-11-04.json`.
* **Best: 48** (MSVCR71's 2 slots fixed): PageNetLobby's `??0bad_cast@@QAE@ABV0@@Z` phantom moved
  from right after `_itoa` (gap 343) to anywhere in gaps 360-367 (between `_amsg_exit` and
  `??1type_info`). Those gaps are the CRT startup imports the msvcrt.lib members insert, not a
  place where a member of ours inserts imports, so the import was more likely referenced by a
  discarded COMDAT of a CRT/C++ library member than by PageNetLobby. The member-stub mechanism
  cannot place it there; not adopted.
* No single or paired change touches the other 48 slots (DrawLib, Utils, USER32, FileManager,
  MessageNet, Kernel, VERSION). As in the earlier searches, they are qsort-partition effects of
  the combination, so they need real evidence, i.e. objects whose discarded code is exact:
  more full members (after the Pages /Yu PCH change) and their phantoms from
  `tools/phantoms.py`, which the search script can then cost directly.
* **MSVCR71 2-slot lead checked (time-boxed): not realisable.** The 48 needs the `bad_cast`
  copy-ctor import inserted in gaps 360-370 of the survivor sequence. In the round-2 msvcrt
  pass that stretch is crtexew.obj's own references (`_amsg_exit` .. `_except_handler3`), then
  those of the CRT members it pulls (sehprolg, ehvecdtr, ti_inst: `??1type_info`, the MSVCR71 null
  thunk, `?terminate`). Within one pass link walks its symbol table in insertion order and an
  object's externals are inserted together when it loads, so only crtexew itself or a member
  loaded after it can put a symbol there. None of them references bad_cast: the extracted
  members (cinitexe, wildcard, _newmode, initsect, fp8, merr, dllargv, adjustfd, xncommod,
  xtxtmode, sehprolg, ehvecdtr, ti_inst) do not contain the name, nor does the genuine
  `vs2003\lib\msvcprt.lib` (no `bad_cast` at all) or our msvcprt import library. These CRT
  objects are the same toolchain libraries the original linked. The model's 48 is therefore an
  artifact of the label-only model; not applied.

### After the Pages /Yu PCH (2026-11-04): check (c) and Spectator

Fresh base (MisUnitsDestroyed + SensorParams full): 951. Check (c) for the 13 candidates:
**PageSpectator passes**, and the others fail (msvcrt merr/dllargv flips for most; OnClose too for
37mm, 20mm, GuiReplay, AttackPeriscope, ObsPeriscope). But Spectator relinked full gives 587,603
bytes, a check (c) blind spot: its object keeps three inline COMDATs live that the original folded
elsewhere, so the member grows by 0x40. These are `?Draw@CPageSpectator` (17 bytes) and MenuText's
`GetFont` (`xor eax,eax; ret`) and `SetFont` (`ret 4`). The original vtables
(0x525958/0x525930) point to 0x47fab0 (PageTDC), 0x4af2b0 (ListModelCtl) and 0x516bd0
(AI_SM_Actions). `ICF_CARVES` (layout) now offers those three original functions as COMDAT carves
with unique names (`$icf_<va>`), so link can fold the member's copies into them. With them, GetFont
gets the original's survivor; SetFont and Draw keep the member's copy, and OnClose flips
(1,069,162 bytes). The fit search on that link (`icf_promote.fit_targets`, one node, every host,
keys up to 48 bytes / 2 relocations; the model reproduces the link's 5 groups) finds **no
single-node fit**. Not promoted; `ICF_CARVES` is only active when the member is full.
Check (c) must also flag live member COMDATs whose report address is outside the member; to do.
Structural lead: in the original, a shared inline such as MenuText::GetFont sits in the ICF array
once, at its *first defining object* (an earlier page), not at the promoted member. A faithful
model would place a real-name COMDAT carve of it in the earliest member whose compiled object
defines it, so the promoted member's copy is discarded by name, and ICF then only decides
between that node and the survivor carve.

### First-definer carves (2026-11-04, opt-in `SH3_FIRSTDEF_CARVES=1`)

`firstdef_carves()` (layout) + `extra_comdats` (hybrid): for every code COMDAT of a full member's
object that no report places inside the member (a shared inline), the earliest member before it
whose freshly compiled object also defines it gets a live COMDAT under the real name, with the
compiled bytes and named relocations. The full member's copy is then a duplicate discarded by name,
and the ICF array holds the node where the original's did. Check (c) (`icf_promote.promote`) now
also reports `('extra code', name, size)` for a live member COMDAT that survives ICF but is not
report-placed in the member (Spectator's case).
Spectator with it (and `ICF_CARVES`): MenuText::GetFont/SetFont's first definer is G.SH3_Game.
GetFont gets the original's survivor (0x4af2b0); SetFont keeps Game's node instead of 0x516bd0;
Draw (first defined by Spectator itself) keeps Spectator's copy instead of PageTDC's 0x47fab0;
OnClose flips (1,089,517 bytes). The model reproduces the link's 5 groups; one FITTED node fixes
Draw/OnClose/merr (162 fits) but none fixes SetFont as well. So at least 2 nodes are needed. Not
promoted; everything stays opt-in, the default is unchanged (951).

### PageSpectator promoted (2026-11-04), third full member

* **SetFont's first definer re-checked** (coordinator): G.SH3_Game is right. G loads before B; no
  command-line object (Main, Window, input, Timer) defines `?SetFont@MenuText`; and the survivor at
  0x516bd0 is AI_SM_Actions' own `InOutCmd::LoadConfig` (`ret 4`), a separate node at B's position.
  The plain-definition rule does not apply.
* **Two FITTED nodes** (`icf_promote.fit_pairs`): 18,358 single nodes keep every other group,
  and each target is reachable alone. Pairs among representatives of the 24 distinct satisfied
  sets give 171 two-node fits; the first was taken: (G.SH3_Pages_PageComLobby, 46 bytes, 0
  relocations) + (G.SH3_Pages_PageNetLogin, 22 bytes, 1 relocation). With them, Spectator's Draw,
  GetFont and SetFont fold into the original's copies (PageTDC 0x47fab0, ListModelCtl 0x4af2b0,
  AI_SM_Actions 0x516bd0) and OnClose/merr keep their survivors.
* **Default now:** `FULL_MEMBERS` = MisUnitsDestroyed, SensorParams, PageSpectator; first-definer
  carves on (`SH3_FIRSTDEF_CARVES=0` turns them off); `ICF_CARVES` for Spectator. Result 951;
  test_relink_sh3exe 6 passed / 1 xfail, insertion-order pin unchanged.
* FITTED_ICF_NODES now holds 4 nodes (MisUnitsDestroyed 1, SensorParams 1, PageSpectator 2). Every
  one must be refitted when the full-member set or anything before its host in the array changes.
* IAT: `tools/phantoms.py` finds no phantom candidates in the three full members (the Pages phantoms
  are still only the 7 network pages'), so the IAT search has no new evidence yet.

### IAT offline with compiled objects (2026-11-09)

`tools/iat_offline.py BUILD MEMBER..` costs the phantoms a member's compiled object references, placed
"as if promoted", in phantomfit's model. Each phantom goes next to the member's last preceding
same-DLL survivor in the object's symbol order, and the first referencer wins.
* **In-object symbol order is not the insertion order.** NetLobby's 7 MSVCP71 survivors in its
  symbol order are at sequence indices [376, 370, 371, 372, 373, 374, 375]. Deriving its 55 phantoms
  that way costs 60 slots against the layout's 50, and all 7 network pages cost 293. The layout's
  end-of-block anchors fit better, and the rule link uses inside one object is still unknown.
* **With the real /Yu PCH (`<string>` in Pages/StdAfx.h; ComLobby and NetLobby are now users, 33/33
  and 31/31), NetLobby and ComLobby have no phantom candidates at all.** The MSVCP71/MSVCR71 set
  belongs to non-PCH STL instantiation. The `/Yc` StdAfx.obj of that PCH has 81 candidates (78 MSVCP71,
  3 MSVCR71 including `bad_cast`), 51 of them shared with the layout's 55 NetLobby phantoms.
  Lead: the original's phantoms come from an SH3 StdAfx.obj, one of the C++ objects the Rich header
  counts but the image does not show. Its PCH content must give at most about 57 phantoms
  (the 61 total minus the other known ones), so the original StdAfx.h is smaller than the current
  FITTED one. Nothing applied; the layout's phantom stubs are unchanged (50 slots).
* **StdAfx.obj search (2026-11-09, bounded, private snapshot): hypothesis rejected.**
  `build/ra/stdafx_search.py` compiled every 1-4 element subset of {`../Game.h`, `PagesL_ext.h`,
  `<string>`, `<vector>`, `<map>`, `<algorithm>`, `ListModel.h`} as a `/Yc` StdAfx.obj (98
  contents; 15 do not compile on their own). The phantom set is binary: every content that reaches
  `<string>` (directly or through ListModel.h) gives the same 81 (51 of the layout's 55, plus 30
  iostream/char_traits helpers such as `width`, `fill`, `eof`, `to_int_type`); every content without
  it gives 0. 81 is above the 61 phantoms the Rich header allows in total, so no StdAfx.obj with
  `<string>` can be the source, and without `<string>` it has none. The layout's 55 match exactly
  what a *non-PCH* TU that includes `<string>` references (PageNetLobby compiled without the PCH,
  and still the other non-PCH network pages). So the original's phantoms come from a
  non-PCH object of that kind. Results: `re/progress/iat/stdafx_search_2026-11-09.json`. Nothing
  changed; the layout keeps its phantom stubs (50 slots).

### Network pages promotion attempt (2026-11-10): NetLobby and ComLobby not promotable

**Result:** the default build is unchanged, 951 bytes / 50 IAT slots. `test_relink_sh3exe` gives
6 passed, 1 xfail, and the insertion-order pin is unchanged. No member was promoted and no FITTED
node was added.

**Phantoms moved to PageNetSession (evidence).**
* Compiled as /Yu, NetLobby references no phantom.
* NetSession is non-PCH and is the first network page link loads after NetLobby. Its compiled
  object references exactly the layout's 55 MSVCP71/MSVCR71 phantoms, in the same symbol order.
* NetSession inserts no MSVCP71 or MSVCR71 survivor of its own. Its phantoms therefore land in the
  same per-DLL gaps as before: after NetLobby's last MSVCP71 survivor, and after `_itoa`.
* The anchors (rank only, for a blob) are unchanged, so the IAT model is identical: 951 / 50 slots.
* Lever 3 (link's insertion order inside one object) is moot for these 55, because all of them
  fall into one gap per DLL.

**`/OPT:ICF` dropped (evidence).**
* The original keeps two identical vftables apart: MenuMaterials' sub-vftable of CPageNetLobby
  (0x525150) and of CPageSpectator (0x52594c), both `[0x4cc320, 0x4cb090]`.
* An explicit `/OPT:ICF` folds read-only data COMDATs (link710-icf.md), and it merged those two
  vftables once NetLobby was a full object. `/OPT:REF` alone does not fold data.
* The base link is unchanged by this: 951, and the same 5 code fold groups.

**Why neither page can be promoted.**
* **NetLobby: the image grows by 0x1000.** Its live TListModel<CNetSessionInfo*>, vector<Row> and
  sort instantiations, plus CNetLobbyModel::GetSourceVersion, have no copy in its own range.
  Masked-byte search puts each one in a *later* page: NetSession, ComLobby, NetResults or
  NetClassament (22 functions, ~3.5 KB).
  * `ICF_CARVES['G.SH3_Pages_PageNetLobby']` offers those 22 as `$icf_` carves. It is active only
    when the member is full.
  * With the carves, link gives 9 of the 22 the original's survivor.
  * The `icf_promote` model gives 3 of 22. It also disagrees with link on 4 groups (cascaded folds
    through carve relocations).
  * Fit search (`build/tmp_rl/fitnl.py`, i.e. `fit_targets`/`fit_pairs` on every blob host):
    0 single-node fits and 0 pairs. 16 of the 22 targets are reached by no single node at all.
* **ComLobby: the size is the same, but code shifts.** 9 live TListModel<CUbiSession*>
  instantiations (`ICF_CARVES['G.SH3_Pages_PageComLobby']`) have their original survivors in
  NetSession, NetResults and NetClassament. ComLobby also hosts one of PageSpectator's FITTED
  nodes, so promoting it also re-opens Spectator's 3 targets.
  * Fit search: 12 targets. `_Median`, `_Adjust_heap` and `_Make_heap` are reached by no single
    node; 0 pairs.
* **Pattern.** In every one of these groups, the earliest-loaded copy loses to a later one. That
  fits CRT qsort's reversing shortsort running on the original's *full* ICF array, where every
  function is a COMDAT. The partial array of the hybrid build cannot reproduce it with one or two
  steering nodes.
  * The network pages need either the whole-array model (`HYBRID_SPLICE_COMDAT` /
    `HYBRID_CHUNK_COMDAT` / `HYBRID_DEAD_DUPS`, made right on fresh objects), or promoting the
    pages that hold the survivors (NetSession, NetResults, NetClassament) first.
* The fits were measured on objects from before the Pages agent's planned StdAfx.h change
  (`<algorithm>`, NetResults and NetClassament as PCH users). Refit after it lands.

**Second pass (2026-11-10, after the StdAfx.h `<algorithm>` change; NetResults and NetClassament are PCH users).**
* On fresh objects the default build is still 951.
* PageNetSession.obj still references the same 55 phantoms in the same order. NetResults and
  NetClassament reference none, so the phantom placement holds.
* fullcheck: NetClassament still has 2 inversions (`_Destroy`/`_Tidy` of vector<Row>), so it is not
  promotable. NetSession is not fully matching. NetResults (39/39) is flagged only because its
  report binds 0x48dae0 to the unreferenced `_Copy_backward_opt`. `copy_backward`, its referenced
  twin, sits correctly at 0x48dae0.
* **NetResults as a full member:**
  * The first link failed with LNK2005. NetResults' report binds `vector<Row<CResultEntry*>>::_Xlen`
    to ComLobby's copy at 0x48bd20, so the ComLobby blob defined it plain. `ICF_CARVES` entries can
    now carry a real name `(va, size, name)`; this one is a real-name COMDAT carve in ComLobby.
  * After that the image still grows by 0x1000. 10 live COMDATs have their original survivor in
    another page, including `CPageNetResults::Refresh` -> NetClassament 0x48f060. All are offered as
    `$icf_` carves.
  * Spectator's 3 targets flip as well.
  * Fit search over 14 targets: `vector<CResultEntry>::_Xlen` and `_Make_heap` are reached by no
    single node; 0 pairs. **Not promotable.**
* Promoting the survivor holders first does not escape this. In every group the earlier-loaded copy
  (NetLobby, ComLobby, NetResults) must lose to a later one, which is a qsort-steering problem
  whichever pages are full. The fix is the whole-array model on fresh objects.
