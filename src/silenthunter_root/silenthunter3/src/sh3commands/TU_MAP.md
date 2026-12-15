# sh3commands TU map (link piece B, 0x50ed50-0x517590)

Boundaries come from vtables (.rdata 0x531e94-0x532e10), the .CRT$XCU initializers
(0x53b278-0x53b29c, one sRuntimeClass object per handler module) and .data/.bss order.

| TU | code range | runtime class (bss) | notes |
|----|-----------|---------------------|-------|
| .\SH3Commands.cpp | 0x50ed50-0x50fba0 | - (bss 0x6307b8-0x630c6c) | 0x50ed50 (GetCrewGroup) belongs here: its .data table 0x5437a0 follows SH3Commands' own .data |
| .\InOutCmd\MenuCmd.cpp | 0x50fbb0-0x510810 | "MenuCmd" 0x630c74, id 0x736dc21a | big command switch 0x50fef0 |
| .\InOutCmd\SubCmd.cpp | 0x510820-0x513990 | "SubCmd" 0x630c8c, id 0x93fa548c | also a MsgNet::CMessage subclass (vtable 0x532128); big switches 0x511ba0, 0x512570 |
| .\InOutCmd\MisCmd.cpp | 0x5139a0-0x5145a0 | "MisCmd" 0x630ca4, id 0x9fda3927 | 0x513a60 = ICF-folded rc scalar deleting dtor shared by all rc classes |
| .\InOutCmd\SoundCmd.cpp | 0x5145b0-0x514cf0 | "SoundCmd" 0x630cbc | |
| .\InOutCmd\CameraCmd.cpp | 0x514d00-0x515e50 | "CameraCmd" 0x630cd4 | big switch 0x515130 |
| .\InOutCmd\VoiceCmd.cpp | 0x515e60-0x516100 | "VoiceCmd" 0x630cf4 | loads VoiceCommand.dll (CreateObjectImp) |
| .\InOutCmd\KeyCmd.cpp | 0x516110-0x516740 | "KeyCmd" 0x630d0c | 0x516150 = ICF-folded empty Execute |
| .\InOutCmd\AI_SM_Actions.cpp | 0x516740-0x5174ff | "OrdersQueue" 0x631080; SME::CActionRegister 0x63107c | 0x516bd0 = ICF-folded `ret 4` (InOutCmd slots 14/15) |
| .\InOutCmd\InOutCmd.cpp | 0x517500-0x51758f | - | **split from AI_SM_Actions (fableL7)**: the InOutCmd base class (0x517500 ctor, 0x517520 IsKindOf, 0x517550 Action, 0x517570 ??_G), an object of its own without __FILE__: decided by `.rdata` ("OrdersQueue" 0x532dbc, the last literal of AI_SM_Actions.obj, lies in front of the InOutCmd vftable 0x532dc8) and by CreateInstance 0x516ae0 calling the ctor from in front of it |

Each handler module also owns a 4-byte bss symbol just before its runtime class
(0x630c70, 0x630c88, ...); SH3Commands' `g_CmdModules[8]` (.data 0x541d48) points at
them to force-link every module out of the library.

Source order of SH3Commands.cpp (recovered from __LINE__ + cl's deferred emission of
functions that call later-defined functions): ... GetCommandName, SetLanguage (new on
line 318), PushContext, SendCommand, EnterContext, ctor, LoadContexts (lines 413/419),
IsCommandInContext, FindContext, NotifyContextChanged, PopContext, IsContextActive,
dtor, PostCommand.

## Build notes for the relink layout

* Flags: `/nologo /c /O2 /MD /W3` (see build.json). **No /EHsc** (no fs:[0] frames
  anywhere in the piece; with /EHsc the SH3Commands dtor gains an EH frame) and
  **no /GS** (functions with local arrays never call __security_check_cookie 0x51a03b).
* The original link used **/OPT:ICF**: identical COMDAT functions were folded, so one
  copy serves several vtables/classes:
  * 0x513a60 - scalar deleting dtor of every handler runtime class (sRuntimeClass subclasses)
  * 0x516bd0 - `ret 4` (InOutCmd::OnContextChanged / LoadConfig defaults, all handlers)
  * 0x516150 - empty `ret 0x10` Execute (VoiceCmd, KeyCmd)
  * 0x517570 - scalar deleting dtor of InOutCmd, also used for MisCmd
  * 0x405b60 (piece E) - CIniFile local scalar deleting dtor, ??_7CIniFile local vtable 0x51e578
* Engine virtuals in the vtables go through the Kernel/MessageNet/StateMachine jmp
  thunks (0x517f64-0x5180f6, 0x4d6640-...).

## Status (sh3match.py)

| TU | match | remaining STUBs |
|----|-------|-----------------|
| SH3Commands.cpp | 24/26 | ctor 0x50fa50, dtor 0x50f6d0 (vptr store before `xor ebx,ebx`) |
| InOutCmd\MenuCmd.cpp | 19/19 | - |
| InOutCmd\SubCmd.cpp | 42/45 | ExecuteCmd 0x512570, FireTorpedo, 1 more (see file) |
| InOutCmd\MisCmd.cpp | 17/19 | ReportContact 0x513ab0 (stack slots), CheckSpeed 0x513fc0 (fabs spill) |
| InOutCmd\SoundCmd.cpp | 15/15 | - |
| InOutCmd\CameraCmd.cpp | 14/15 | command switch 0x515130 |
| InOutCmd\VoiceCmd.cpp | 12/12 | - |
| InOutCmd\KeyCmd.cpp | 11/12 | Update 0x516510 |
| InOutCmd\AI_SM_Actions.cpp | 28/33 (superseded: 30/33, Positive/Negative match; see Remaining STUBs) | PopOrder 0x516c90, PeekOrder 0x516ee0, EndOrder 0x5172f0; Positive/Negative 0x5173b0/0x517400 fail only on `__real@00000000` placement inferred from those |
| total | 182/196 (superseded: 184/196, see Remaining STUBs) | |

Engine declarations come from the published headers (_pending_engine_decls.h only
includes Kernel.h, FileManager.h, Utils.h); per-TU sh3.exe-side declarations live in
InOutCmd\<TU>_decls.h.  Unit tests: E:\SH3\src\tests\sh3commands\run_tests.py (39 checks).

## Remaining STUBs (status after pass 11)

Consolidated view (2026-10-28) of every `// STUB: SH3 0x...` annotation in sh3commands\**\*.cpp, measured with
`python E:\SH3\re\archive\tools\sh3match.py <TU>.cpp` run serially from each TU's directory. No `// FUNCTION:` annotation
currently DIFFs. Counts: SH3Commands 24/26, MenuCmd 19/19, SubCmd 42/45, MisCmd 17/19, SoundCmd 15/15, CameraCmd 14/15,
VoiceCmd 12/12, KeyCmd 11/12, AI_SM_Actions 30/33; total **184/196** (12 STUBs, all DIFF).

Columns and categories as in ../game/TU_MAP.md "Remaining STUBs": **diff** = byte diffs (+ reloc errors);
**ours/orig** = compiled / original size in bytes (`~` = boundary uncertain); *sched* = scheduling tie, *regalloc* =
register allocation, *slots* = stack slots, *x87* = x87 order, *binder* = sh3match binds another symbol to the
annotation, *recon* = body not (fully) reconstructed. No ordinal sweep has been run on these TUs yet.

| TU | address | function | diff | ours/orig | cat. | diagnosis and what was tried | next idea |
|---|---|---|---|---|---|---|---|
| SH3Commands | 0x50fa50 | SH3Commands ctor | 4 (+1 reloc; code identical since hA2, the vftable placement waits for the dtor) | 319/319 | sched | vptr store vs `xor ebx,ebx` and memset scheduling. re/archive/docs/codegen-recipes.md item 2 (NOT SOLVED): /G3../G7, /Ob0-2, /Os /O1, /Oy- /Oi- /Ow /Oa /Op, /Zi, /EHsc /GX /GS /GR /Gy-, cl 13.10.3052, NULL vs 0, hoisted `int i`, dtor position, init-list base ctor: all still DIFF. A standalone copy does order the vptr first. | 0..63 ordinal sweep (never run here); game pass 11 static-global trick for the bss globals stored in the ctor. |
| SH3Commands | 0x50f6d0 | ~SH3Commands | 4 (+1) | 161/161 | sched | sh3.exe stores the vptr before `xor ebx,ebx`; same experiments as the ctor (recipes item 2). Stop() is auto-inlined (plain /O2). | Same as ctor. |
| SubCmd | 0x5117b0 | SubCmd::ReportTimeToTurn | 28 (+1) | 139/139 | sched | Block order only: sh3.exe falls through to the 0x126d report and jumps (jp) to the 0x126c one. | Invert the x87 comparison so the jp/jnp sense matches (game pass 5 recipe: `if (a > b)` form). |
| SubCmd | 0x511ba0 | SubCmd::FireTorpedo | 125 (+3 reloc) | 153/2256 | recon | Measured 2026-10-28 with an `#if 0` name marker `FireTorpedo()` under the annotation (sh3match had bound the inline UpdateSub). The 125 diffs cover only our 153 bytes: the body is a short placeholder (depth check, AimGun), not the salvo spread / GameInfoTorpedo creation / failure reports 0x288-0x299 of the original. | Write the body out (largest remaining gap after ExecuteCmd). |
| SubCmd | 0x512570 | SubCmd::ExecuteCmd | 654 (+43) | 878/5136 | recon | 98-handler switch (byte table 0x513864 -> jump table 0x5136c8); only a few cases written. | Write out the remaining cases (largest single gap in the piece). |
| MisCmd | 0x513ab0 | MisCmd::ReportContact | 10 | 617/617 | slots | &c->pos / bearing / typeMsg land in other [esp+x] slots. | Declaration order of the three locals; one variable per use (game pass 6 per-loop-counter idiom). |
| MisCmd | 0x513fc0 | MisCmd::CheckSpeed | 300 (+8) | 399/~437 | x87 | sh3.exe keeps `speed` in memory (fstp + int-register copies); cl keeps it on the FP stack (TU table: fabs spill). | Read speed back through a pointer/reference or pass it by address; check for a missing statement (38 B short). |
| CameraCmd | 0x515130 | CameraCmd::DoCommand | 109 (+1) | 128/3344 | recon | 3344-byte command switch; the body is approximate (most cases not written). | Write out the switch from the listing. |
| KeyCmd | 0x516510 | KeyCmd::Update | 192 (+2) | 346/349 | regalloc | key*4 CSE'd with `shl` in sh3.exe; the `(mods^m)&0xF` path is `je match / jmp skip`. | Index through a `Key *k = &m_keys[key]` pointer; invert the mods test. |
| AI_SM_Actions | 0x516c90 | OrdersQueue::PopOrder | 417 (+33) | 593/585 | regalloc | Member in esi instead of edi; late pushes. | Local pointer for the queue entry; static-global trick for s_orders (file statics). |
| AI_SM_Actions | 0x516ee0 | OrdersQueue::PeekOrder | 280 (+27) | 579/~592 | regalloc | The s_params[i] copy is loaded p1,p3,p2 with p3 spilled in sh3.exe. | Assign *p3 before *p2 in source (statement order can be inverse of emission, game pass 5). |
| AI_SM_Actions | 0x5172f0 | CEndOrderAction::Execute | MATCH (hA2 second sweep) | 190/190 | regalloc | eax/ecx/edx swapped around the s_strings lookups. | Lookup result into a local before use. |

**Summary (12 STUBs).** Per TU: SubCmd 3, AI_SM_Actions 3, SH3Commands 2, MisCmd 2, CameraCmd 1, KeyCmd 1 (MenuCmd,
SoundCmd, VoiceCmd 0). Categories: regalloc 4, sched 3, recon 2, slots 1, x87 1, binder 1.

## 2026-11-10 sweep (helper hA)

* SubCmd ReportTimeToTurn 0x5117b0 (28 -> MATCH; **logic fix on NaN**): `float range = 0; if (sub && ..) range = ...;
  if (range <= 0.0f) Show(0x126d) else Show(0x126c, range);`. The original's final test is `test ah,41h / jp 0x126c`, so a
  NaN range reports 0x126c; the old `if (range > 0.0f)` reported 0x126d. The single default-initialised local also gives
  the original block order (0x126d falls through, the failed sub tests join it). SubCmd 42 -> 43/45.
* SH3Commands ctor 0x50fa50 / dtor 0x50f6d0: 0..63 typedef pin sweep (after the includes) is flat (20 / 4 bytes at all 64):
  not ordinal. Dtor: swapped global stores (6), `SH3Commands::Stop()`, Stop written out, `m_contextNames = 0`: no gain.
* MisCmd ReportContact 0x513ab0: slot permutation of &c->pos spill / bearing / typeMsg; not tried further (item 29 calibration).
* AI_SM_Actions CEndOrderAction::Execute 0x5172f0: nested if, `int id` local, float params[], `order` local, float local: 51+.

## 2026-11-10 second sweep (helper hA2)

* AI_SM_Actions CEndOrderAction::Execute 0x5172f0 (51 -> MATCH): item 21, an `int id = OrdersQueue::s_strings
  [CMD_ID(cmd)];` local for the GetString argument (`if (cmd) { int id = ..; if (g_MenuStrings.GetString(id))
  Report(.., s_strings[CMD_ID(cmd)], ..); }`); the Report argument stays the table read. A local for the Report
  argument or for the float parameter: 51. FITTED. AI_SM_Actions 30 -> 31/33.
* SH3Commands ctor 0x50fa50 (20 -> 4, code identical): `for (int c = 0; c < CMD_COUNT; c++) m_cmdContexts[c] = 0;`
  instead of the memset (cl still emits rep stosd/stosw, but the vptr store now precedes `xor ebx,ebx` and the
  stos setup has the original's order: item 40 again) and `m_contextStack[m_contextTop] = 0;` after
  `m_contextTop = 0;` (the m_contextTop store moves before `push 2`). FITTED. The 4 bytes left are the vftable
  immediate: sh3match places the vftable section from the first function referencing it, the dtor 0x50f6d0, whose
  vptr store is still at the wrong offset, so the ctor gets a "contents" reloc error. Fixing the dtor should make
  both MATCH. Still STUB (reason updated).

Dead ends (do not repeat):
* SH3Commands dtor 0x50f6d0 (4; vptr store after `xor ebx,ebx`): typedef pin 0..63 *before* the includes is flat
  too (hA swept after them); inline setters for the two statics (`SetCommandsInstance(p)`, `LockInput(false)`,
  either order), `int i` hoisted, `for (; s_pCmdList; )`, `*(m_contextNames + i)`, `this->Stop()`, NULL, `= 0` for
  the bool: all 4 (a `char** names` local: 72).
* SH3Commands ctor (before the loop): `int lang = GetLanguage(2)`, the memset size spelled out, `&m_cmdContexts[0]`,
  memset first (36), m_contextStack[0] before m_contextTop (22), an inline ResetCtxStack helper (12),
  `m_contextStack[m_contextTop = 0] = 0` (12).
* MisCmd ReportContact 0x513ab0 (10, frame slots): frame map (orig/ours, offsets above the locals): dist 0xc/0xc,
  typeMsg+typeName 0x10/0x18, fabs temp/fmt 0x14/0x14, bearing 0x18/0x1c, the spilled `&c->pos` 0x1c/0x10. So ours
  gives the `&c->pos` CSE the most references. Tried: a `sContactPos* cp` local for the aspect calls (and for all
  uses), typeMsg as ternary (10) / if (345) / `+ submarine` (315), and bearing/dist/typeMsg/typeName/own declared
  at function scope (all 10).

## 2026-11-10 third sweep (helper hA3)

No kept changes in sh3commands (the Mission kept changes are in Mission/TU_MAP.md, same section name).

Dead ends (do not repeat):
* MisCmd ReportContact 0x513ab0 (10): not retried beyond hA2's frame map; the slot order (orig, low to high:
  dist, typeMsg/typeName, fabs/ownPos/fmt, bearing, `&c->pos`) does not follow item 29's reference counts
  (the 6-reference fabs/ownPos/fmt slot sits above the 4-reference typeMsg slot), so a count calibration
  is unlikely to be the lever.
* KeyCmd Update 0x516510 (192): an `int key = k->key` local (234), a byte offset `o = key * 4` (234), a
  `float* cur` (192), prevKeys as `(float*)((char*)input + 4)` or `input->keys - 0x100` (192); Matches
  (KeyCmd.h) as `return !((mods ^ m) & 0x0F)` / `== 0` (194), `if (!..) return true; return false;`,
  `else if` chain (192).
* CameraCmd DoCommand 0x515130 (109) and SubCmd FireTorpedo 0x511ba0 (125): both bodies are approximations
  of much larger originals (a 3344-byte command switch; FireTorpedo's real body has the tube loop, the
  EngAlloc'd target record, the launch switch with seven messages); they need a reconstruction, not a
  codegen fit.

## 2026-11-10 third sweep (caller): SH3Commands 24 -> 26/26, fullcheck OK
* SH3Commands ctor 0x50fa50 and dtor 0x50f6d0 MATCH (item 2's last open case): `s_bInputLocked` has external linkage
  (`bool s_bInputLocked;`, FITTED linkage, was `static`). A never-address-taken file static cannot alias `*this`, so cl scheduled
  `xor ebx,ebx` and the global stores ahead of the vptr store; an external global may alias it, so the stores stay after the vptr
  store, in both functions (codegen-recipes item 51). Nothing else references the variable; .bss placement is unchanged.
* Emission order (fullcheck OK): IsContextActive 0x50f690 went to the end phase because the in-class `IsCurrentContext` calls
  FindContext, defined later in the .cpp. A TU-local `inline bool IsCurrentContextOf(SH3Commands*, const char*)` with the same
  body, on the blank line before the annotation (after FindContext), compiles in place (FITTED; code identical).
* Not tried further: the InOutCmd module TUs (MenuCmd, SoundCmd, VoiceCmd) are all-MATCH but out of order: the
  DECLARE_INOUTCMD_CLASS members (CreateInstance), the vftable-only `IsKindOf`/`Update` and `??_G` land elsewhere than in sh3.exe,
  and clemit's model differs on them (`clemit explain` on SoundCmd: CreateInstance "in place" in the model, after Execute in the
  real compile).

## 2026-11-10 fourth sweep (caller): InOutCmd emission order (open, measured)
Goal: MenuCmd, SoundCmd, VoiceCmd (all MATCH) in sh3.exe's object order. Nothing kept; all sources and build.json are
byte-identical to their state before the sweep (an experimental InOutCmd/StdAfx.h/.cpp pair was removed again).
sh3.exe's orders:
* SoundCmd: Class::GetClassID, Class::IsKindOf, SoundCmd::IsKindOf, Reset, IsStationActive, UpdateHydrophoneSound,
  SonarPing | ??_GSoundCmd, CreateInstance, Update, ExecuteCmd, Stop, Execute.
* MenuCmd: Class members, Stop, Update, ClosePage .. CloseEventCam, MenuCmd::IsKindOf, Reset, OpenPage, LoadConfig |
  CreateInstance, HandleCommand, ??_GMenuCmd, Execute.
* VoiceCmd: Class members, Reset, Stop, Update, OnVoiceCommand, Init, VoiceCmd::IsKindOf | CreateInstance, ??_GVoiceCmd.
CreateInstance's `new(__FILE__, __LINE__)` pushes the header's macro line (SoundCmd.h 34, MenuCmd.h 47, VoiceCmd.h 35) and
the header path, so the DECLARE_INOUTCMD_CLASS expansion is where our headers have it.
Measured (real compiles, `build/sw4/order.py`-style object order):
* A PCH (InOutCmd/StdAfx.h = <stdlib.h>, <math.h>, ../_pending_engine_decls.h; /Yu users) moves SoundCmd's ExecuteCmd
  (inline `fabs`), Stop, Execute and CreateInstance into the end phase as in sh3.exe, but changes VoiceCmd's .bss order
  (s_pfnCreateObject 8 bytes late: Init gets 2 reloc errors) and does not help MenuCmd.
* `Cmd::IsKindOf` written as an ordinary out-of-line member, or the Cmd ctor written as an ordinary out-of-line member
  (/O2 still inlines it into CreateInstance; the standalone copy is an unreferenced COMDAT), puts IsKindOf at that source
  position (SoundCmd: before Reset, as in sh3.exe). Out-of-class `inline` ctor/dtor bodies change nothing.
* VoiceCmd without the PCH and with ~VoiceCmd moved after Init (end of file): every function in sh3.exe's order except
  `??_GVoiceCmd` before CreateInstance. KERNEL_DEFER_OPERATORS with EngOperators.h at the end, or the ctor as an
  out-of-line member at the end, leave the same pair swapped.
* In every variant the real compile emits CreateInstance after the Cmd's `??_G` (and after Update in SoundCmd). clemit's
  model predicts SoundCmd's original order (it places CreateInstance in place and `??_G` at the class), so the open
  question is what makes c2 defer CreateInstance after the `??_G`/vftable members in sh3.exe's build and not in ours.
* Also tried for SoundCmd: the ctor without `__forceinline`; CreateInstance out of the class in the macro (`inline` or
  plain, same macro line count): no change.

## 2026-11-10 fourth sweep (helpers hA4, hB4): DoCommand and FireTorpedo reconstructed from sh3.exe
These supersede the CameraCmd and SubCmd FireTorpedo rows of "Remaining STUBs" above.
* **CameraCmd::DoCommand 0x515130 MATCH (hA4; CameraCmd 14 -> 15/15).** Full body from the binary: byte table 0x515db8
  (index = id - 9, 0x7b entries) into the 71-entry jump table 0x515c9c; cases in sh3.exe's source order (target lock 113-116,
  zoom 70-74, look/move/strafe/rotate 75-102 through SendZoomed with `m_moveSpeed`/`m_rotSpeed`, free/replay/spectator 9/11/29,
  the FindTaggedObject stations, the SelectTarget stations 17-25, final/event cameras 27/28/30/31, the leave-view-only 2D map
  pages, unit cycling 62/63, museum 68, remote 64, user free camera 10, View_to_heading 131, Heading_to_view 130). FITTED:
  IsViewLocked is no longer `static` (item 33: p1 then stays in ebx), SendZoomed's value parameter is `unsigned int` (raw float
  bits through p1's slot; new mangled name), a `CamTargetMsg` with an inline `Set(id, target, flag)` (the store order and cl's
  tail merging of the 16 station blocks). Guessed names: CAMMSG_LEAVE_VIEW (e004), CAMMSG_VIEW_TO_HEADING (e02b),
  CAMMSG_SET_AIMED_OBJECT (e026, was CAMMSG_CLEAR_TARGET). 0x5546c4 is called as a CContactsManager here (Mission declares it
  `CSubTargeting*`; a cast). CameraCmd now joins MenuCmd/SoundCmd/VoiceCmd in failing fullcheck on emission order only.
* **SubCmd::FireTorpedo 0x511ba0 (hB4) 125 -> 10 bytes, 153 -> 2248 of 2256 (2160 code + two 11-entry jump tables + padding):
  behaviour complete, still STUB.** UpdateSub, TDC (`g_pSubWeapon->m_selection`), the target record `{part, id0, id1, tube}`
  from the source contact (LockTDC 0x4b4750, the view/target/object ID chain) or the wrong-side tube reports 0x294, the depth
  check 0x11af, CountTorpedoes, then single shot (failure ladder 0x299/0x289/0x298/0x296/0x297/0x288; EngFree/EngAlloc(0x10,0,0)
  of the torpedo record; AimGun with the TDC +0x88/+0x84 speeds, the angle (TDC +0x9c in radians, minus 2pi unless <= pi) and
  `m_fParams[stern ? 12 : 11]`; launch switch 0 (GameInfoTorpedo controller, 0x28a), 3, 4, 5, 8-10) or the salvo loop (fan step
  `GetF5c() / (n - 1)`, alternating offsets, 9/10 end the loop). The 10 bytes: the dead `add r,0Bh` of the `[stern ? 12 : 11]`
  index sits after the `fcom` in ours, before it in sh3.exe (0x511ed1, 0x51224d); a 0..63 typedef sweep, eight index spellings,
  inline accessors, statement orders and float AimGun parameters do not move it. FITTED: `*(int*)&x` for AimGun's int-typed
  float parameters (float parameters break AimGun's MATCH), a union `m_fParams[16]` over the TDC fields at +0x60 (SubCmd_decls.h),
  the names STorpedoTarget, CTorpedo, STube::m_b2c. SubCmd stays 43/45 (FireTorpedo, ExecuteCmd).

## 2026-11-10 fifth sweep (caller): InOutCmd emission order solved, MenuCmd/SoundCmd/VoiceCmd/CameraCmd pass fullcheck
All four TUs stay all-MATCH (sh3recheck over sh3commands: 0 losses; src/tests/sh3commands 39/39) and are now in sh3.exe's
object order with the original span (fullcheck OK). Code unchanged; every construct below is FITTED (emission order only).
Probes: a scratch copy of the project compiled with the build.json flags, object COMDAT order compared with the progress
addresses (session scratch, removed). The mechanisms (cl-emission-order.md "InOutCmd: what defers CreateInstance"):
* **The vftable-only members (IsKindOf, OnContextChanged, LoadConfig, Execute) follow the first *compiled* user of the
  handler's vftable**, and `??_GCmd` is compiled on demand right after that user if its callees are done, otherwise it is
  deferred at its class position (head of the end phase). CreateInstance's IL is the runtime class in the header (after the
  handler class); it inlines the ctor, so it waits for whatever the ctor body references. sh3.exe's order is reproduced by
  choosing which function is that first compiled vftable user and what each deferred function waits for.
* **The implicit `~InOutCmd` is generated right after its first user** (a handler ctor through the unwind edge, or the
  handler dtor), and that user is deferred (cl-emission-order.md "Implicit base destructors"). An in-class handler dtor at
  the header is the first user when there is one; with the dtor out of line, the earliest of ctor/dtor in the .cpp is.
  VoiceCmd's interface base `IVoiceCommandSink` has the same effect through its implicit ctor.
* VoiceCmd (sh3.exe: Init, IsKindOf | CreateInstance, ??_G): ctor out of line after Init (VoiceCmd.h declares it on the
  old body lines) and `IVoiceCommandSink() {}` (VoiceCmd_decls.h) so the ctor is compiled in place after Init and emits the
  vftable members there; `~VoiceCmd` (unchanged, before Reset) is the first `~InOutCmd` user, hence deferred behind
  CreateInstance in the end phase; `??_GVoiceCmd` waits for it and lands in sweep 2.
* SoundCmd (sh3.exe: IsKindOf before Reset | ??_G, CreateInstance, Update, ExecuteCmd, Stop, Execute): ctor out of line
  before Reset (in place: the in-class `~SoundCmd() {}` is the `~InOutCmd` user); `Update` an `inline` member defined
  after DECLARE_INOUTCMD_CLASS in SoundCmd.h (IL after CreateInstance; it waits for UpdateHydrophoneSound); SoundCmd.cpp is
  the one /Yu user of a new InOutCmd/StdAfx.h (<stdlib.h>, <math.h>, ../_pending_engine_decls.h; build.json "pch"), so
  ExecuteCmd's inline fabs has its IL at the TU end and ExecuteCmd, Stop and Execute are end-phase functions. The fourth
  sweep's PCH also covered VoiceCmd (whose .bss then moved); only SoundCmd is a user now.
* MenuCmd (sh3.exe: Stop, Update, ClosePage..CloseEventCam, IsKindOf, Reset, OpenPage, LoadConfig | CreateInstance,
  HandleCommand, ??_G, Execute): Update out of line after Stop; IsKindOf out of line (one line) before Reset;
  **HandleCommand moved before OpenPage**, into the 321 blank padding lines that kept LoadConfig's `new(__FILE__, __LINE__)`
  on line 431, a plausible original place (it calls OpenPage, so it is deferred; the padding is about that function's length);
  then `~MenuCmd` and the ctor out of line (one line each) after HandleCommand. CreateInstance and HandleCommand come first in
  the end phase, then `??_GMenuCmd` (it waits for the later dtor) and Execute (it calls HandleCommand).
* CameraCmd (sh3.exe: IsViewLocked, IsKindOf, ..., IsTargetInList | ??_G, SelectTarget, CreateInstance, DoCommand,
  Execute): the ctor block moved after IsViewLocked; **SelectTarget is an `inline` member defined in CameraCmd.h between
  the class and DECLARE_INOUTCMD_CLASS** (on the 7 blank lines that kept the macro on line 38), reaching FindTaggedObject
  through `CamFindTaggedObject`, an inline defined in CameraCmd.cpp (later IL), so SelectTarget is deferred with its IL
  between `??_GCameraCmd` (class) and CreateInstance (macro); DoCommand and Execute call it and follow. A probe with an
  empty late inline gives the same order; the wrapper is the form with real code.
* The dead copies (standalone ctors/dtors, `CamFindTaggedObject`, `IVoiceCommandSink` ctor) are unreferenced COMDATs that
  /OPT:REF drops; fullcheck counts only addressed COMDATs.
Dead ends of this sweep (order probes): VoiceCmd ctor+dtor both at the end (either order), all members in class, ctor
at the end with the implicit interface ctor (ctor deferred), deferred operators with the dtor at the end (??_G still heads
the end phase); SoundCmd with the ctor at the top but no PCH (ExecuteCmd in place), `__forceinline` out-of-line ctor
(no vftable emission), dtor out of line at the top (dtor deferred); MenuCmd with the ctor before Reset and the dtor
after HandleCommand (ctor becomes the first `~InOutCmd` user, deferred), a MenuCmd PCH (defers LoadConfig through the
placement new); CameraCmd with an out-of-line dtor before SelectTarget (ctor deferred), DoCommand moved before
SelectTarget (??_G and SelectTarget swapped), and a user-declared `virtual ~InOutCmd() {}` in SH3Commands.h (emits
`??_GInOutCmd` in every handler object; rejected).

## 2026-11-10 fifth sweep (helpers hA5, hB5)
* SubCmd FireTorpedo 0x511ba0 **MATCH** (hA5; SubCmd 43 -> 44/45): `float angle = (float)(tdc->m_fFireAngle * 0.017453292f);`
  in both the single-shot and salvo paths (lines 616, 680; FITTED redundant cast, codegen-recipes item 56) puts the dead
  `add r,0Bh` before the `fcom`. Dead ends: `int idx = stern ? 12 : 11`, `float *pd = &m_fParams[..]`, `float *prm`,
  `float &fa`, `11 + (stern != 0)` (907), angle before the depth check or idx before angle (40).
* MisCmd CheckSpeed 0x513fc0 (hB5; still STUB, 300 -> 303 bytes, 399 -> 415 of 437): **logic fix** in RoundedBits (line
  205): `(x + 0.499f) + 8388608.0f`; cl folded `x + 0.499f + 8388608.0f` into one `fadd 8388608.0`, losing the bias;
  sh3.exe has both fadds (0x52caa8, 0x51dab4). Left: sh3.exe keeps `speed` in memory (fstp, reloads, integer copies).
  Dead ends: fabsf, `(float)fabs`, separate `speed = fabs(speed)`, `*&speed`, a `float *ps`, member chain assignments,
  `#pragma optimize("p", on)` (321).
* CameraCmd DoCommand 0x515130 (caller, still MATCH): the CMD_Free_camera and Set_course posts (lines 408, 423) call the
  free function `SendCommand` 0x50fa20 (sh3.exe: `call 0x50fa20` at 0x515bb6 and 0x515c85), not `SH3Commands::PostCommand`
  0x50f780. Same behaviour (SendCommand forwards to PostCommand), but the call target is a genuine source fix: sh3match had
  masked it as a relocation and progress.py reported a PostCommand address CONFLICT (Dials.cpp 0x50f780 vs CameraCmd.cpp
  0x50fa20), now gone.

## 2026-11-10 sixth sweep (helper hA6)
* **SubCmd::ExecuteCmd 0x512570 reconstructed from sh3.exe, behaviour complete (still STUB): 654 -> 45 byte diffs, 26% -> 99%,
  878 -> 5127 of 5136 bytes (4440 code + 103-entry jump table 0x5136c8 + 275-byte index table 0x513864; the 9 left are the
  int3 pad), 44 -> 0 reloc errors.** SubCmd stays 44/45. Cases in sh3.exe's handler order (Propulsion, Set_speed/throttle,
  engine orders, telegraph, rudder, depth orders, tubes, Fire_torpedo, gun activation, TDC/torpedo settings, periscopes,
  snorkel, gun cameras, WP_ orders, silent running, reports, decoys, WA_Engage_target, radar, range reports). Preamble: the
  order is first passed to the crew AI (Game +0x7f0, slot 9: `(cmd, p1, p2, p3, this)`), then `tdc` and the speed settings
  are read for the cases. Callees are the Mission names/signatures (MisEvTrigObj CTDC, MisFight CWeaponStations,
  MisContacts UpdateTDC/ResetContactDisplayInfo) and PageGame's CMessageFinder (ctor 0x44bf30 out of line); progress.py
  reports 0 CONFLICTs.
* **Logic fixes** (the old body's few cases were partly wrong): unhandled ids return 0, not -1 (0x5136af `xor eax,eax`; -1
  only for cmd 0 / no sub, 0x5136bb); the crew-AI notification (0x5125bf-0x512600); Activate_deckgun/flakgun only select
  the gun and return 1 on success, no ManGun/SendCommand (0x512b5e-0x512b8d), plus A01/A02 (0x512b90, 0x512b9b);
  Select_tube_1 is `ExecuteCmd(Select_torpedo_tube, 1)` (0x512be2 `push 1 / push 0xcc`), not SelectTubes(true, 0);
  Propulsion_recharge tests the battery (`m_3a0 / m_398 < 0.99`, 0x51266e: 0x1150 + slot 44(1), else 0x114d with 100);
  Report_depth_under_keel only reports p1 (0x1261 if < 1000, else 0x1262 with 1000; 0x513424), the measurement
  (ReportDepthUnderKeel, posting Report_depth_under_keel|CMDF_CREW when p1 == 0) is Get_depth_under_sub_keel (0x513473);
  Fire_torpedo sets the game interface's +0x1fea74 after a launch (0x512b40-0x512b4e); about 85 of the 113 ids sh3.exe handles were missing.
* Shape found: `if (cmd) { UpdateSub(); if (m_sub) { ...switch...; return 0; } } return -1;` (item 37: one -1 exit after
  the cases). With the early `return -1`s cl put a `-1` exit right after the tests *and* did not cross-jump the four
  gun-activation tails into one copy (sh3.exe: bf/c1/c2 jump into c0's tail); the nested form fixes both.
* `SendCommand(m_bMaster ? CMD_Secure_from_silent_running | CMDF_CREW : CMD_Rig_for_silent_running | CMDF_CREW, ..)`:
  sh3.exe has `add edx, 0x2008c` (flag folded into each constant); `(c ? A : B) | CMDF_CREW` gives `add / or`.
* Left (45 bytes, three sites): sh3.exe stores the float-bit argument after the next push (engine orders 0x93-0x9c:
  `call GetOrderSpeed / add esp,8 / push 0 / fstp [p1]`) or after the m_sub/vtable reload (Stop_periscope,
  Stop_obs_periscope: `call GetHeight / mov esi,[esi+84h] / mov eax,[esi] / fstp [p1]`); ours stores right after the call.
* FITTED: the nested-if shape; `*(float *)&p1 = ..` for the derived float orders (sh3.exe stores them in p1's home); the
  radar orders' `(g_pSubWeapon ? g_pSubWeapon->m_stations : 0)` re-test (sh3.exe tests g_pSubWeapon only at the second
  use); `FloatToIndex` (the `+ 8388608.0f`, `& 0x7fffff` index of d3/d4/da/db); the literal `0x41a00000` (20.0f) for the
  periscope height. SubCmd_decls.h (names FITTED, offsets from the listing): Submarine now derives sVirtual (Message =
  slot 3: 0 rudder, 2 depth, 3 periscope) with slots 41 SetThrottle(float, int), 44 SetPropulsion(int), fields +0x320
  telegraph (+0 speed, +4 engine, +0x18 max speed), +0x398/+0x3a0 battery, +0x498 decoys (slot 26), +0x4a0/+0x4a4
  periscopes (slot 28 GetHeight), +0x4b4 snorkel (slot 29, +0xb4/+0xb8/+0xc8); SpeedSettings +0x70..+0x7c depths;
  CSubTargeting +0x24 m_stations; Game +0x7f0 m_crewAI; CGameInfo +0x1fea74 m_bTorpedoFired; the CTDC/CWeaponStations
  methods. The member called m_bMaster (+0x88) is the silent-running flag (Rig sets it, Toggle tests it, GetOrderSpeed
  takes it); not renamed.
* Checks: sh3recheck sh3commands 0 losses (before and after), src/tests/sh3commands 39/39, progress.py 0 CONFLICTs.
* KeyCmd Update 0x516510 (192, unchanged): probed only, file restored byte-identical.

Dead ends (do not repeat):
* ExecuteCmd's three late `fstp` sites: `float speed` local, `*(float *)&p1 = ..`, `*(int *)&(speed = ..)`,
  `const float &speed = ..` (67), an inline `FloatBits(float)` / `FloatBits(const float &)` helper, static inline helpers
  with a float parameter (`SetThrottle(SubCmd *, float)`, `MovePeriscope(Submarine *, int, float)`), a local
  `union { float f; unsigned u; }`, GetOrderSpeed returning `double` (breaks its MATCH, no effect): all 45.
* `float h = 20.0f; Message(3, i, *(unsigned int *)&h)` for the periscope height: stored and reloaded, not folded (1874).
* KeyCmd Update: `((float (*)[256])prevKeys)[1][key]` 2-D view (192); an inline `KeyPressed(sInput *, int key)` (234).

## 2026-11-10 seventh sweep (helper hA7)

No kept changes in sh3commands (SubCmd.cpp, MisCmd.cpp, AI_SM_Actions.cpp byte-identical to the sweep start; the Mission
kept changes are in Mission/TU_MAP.md, same section name). sh3recheck sh3commands: 0 losses; src/tests/sh3commands 39/39.

* **SubCmd ExecuteCmd 0x512570 (45, unchanged): the "late fstp" family, measured.** A scan of all of sh3.exe for `call` ->
  (1..6 non-x87 instructions) -> `fstp dword [esp+X]` / `mov r,[esp+X]` (build/sw7/hA/scanfstp.py) finds only six such
  sites: ExecuteCmd's three, game/scene CGameSim::Message case 11 0x4da0d1 (the scene TU's 11-byte STUB: `add esp,4 / pop
  edi` before the fstp), TerUtils BezierPatch 0x5072b0 (MATCH: one stack-local load hoisted above the fstp of a
  non-address-taken float local passed as a float argument) and MissionGenerator AddPlayerSubs 0x4bd724 (now that
  function's only code difference: the group parameter load before `fstp b`). Everywhere else cl and sh3.exe store a float
  call result directly after the call. Probes (build/sw7/hA/p1-p8.cpp) always give the store first for: `*(unsigned *)&h`,
  `*(float *)&p1 = ..`, a float parameter assigned from the call, a non-address-taken float local passed to a float
  parameter (`push edx` from memory), union/struct/`MkU` return temps, an inline `Bits(float)`, `(float)` of a double
  return, `* 1.0f`, a dllimport callee, a stack-local or register base for the hoistable load. Only an argument stored
  straight into the outgoing area (`push ecx / fstp [esp]`, float parameter, call inside the argument list) lets cl put
  the object loads first, and that is not sh3.exe's shape. Flags measured on the whole TU (ExecuteCmd byte diffs): /G5,
  /G6, /GB, /Ob1 45 (no change); /Ow 56; /Oa 1742; /Op 3180; /Ob0, /Oy-, /Og-, /G7 > 3600. In ExecuteCmd (sh3match):
  `Submarine *s = m_sub` after the call, `Submarine *&s`, s read before the call, the value through p2/p3 homes, `p1 =
  *(int *)&h`, a double h narrowed to a float copy, the assignment in the argument: all 45. Not solved.
* **MisCmd CheckSpeed 0x513fc0 (303, unchanged).** sh3.exe never keeps `speed` on the x87 stack: `fstp [esp+0x14]` at
  once, `fld [speed]` at each compare, member stores as integer copies (`mov edx,[speed]; mov eax,edx; mov [ecx+0x54],edx;
  mov [ecx+0x58],eax`). A real escape of the address (`g_pfx = &speed;`, calibration only) gives 155 (frame and loop
  match better) but cl still keeps speed in st(0) on the call-free paths (`fst`, `fcom [m_lastSpeed]`), so an
  address-taken local is not enough by itself. No effect (303-309): `float speed[1]` / `[2]` element, a one-member
  struct or a union member through a reference, `if (0) TakeF(&speed)`, a punned read `g_ix = *(int *)&speed`, the two
  member copies as `*(int *)&m = *(int *)&speed`. The real reason is still open.
* **AI_SM_Actions PopOrder 0x516c90 (417, unchanged).** sh3.exe: all four callee-saved pushes at entry, member in edi,
  0 cached in esi from the entry (used by `cmp cmd, esi`, the four zero stores and the Report station pushes), i in ebx,
  params in ebp; the order shift is `rep movsd` (cl makes that from our copy loop too). Nested `if (cmd) {..return cmd;}
  return 0;` 406, with `break` 412, without `cmd = 0` 406; `if (member != -1) for (..)` plus the nested form 136 (the
  loop becomes rotated, sh3.exe's is top-tested with `jmp` back; alone 418); a single `return cmd` 426-428; `int i`
  at the top 406; a dummy zero store at the entry (calibration) 431-442. Not kept (406 is too small a gain for +2 lines).
* **AI_SM_Actions PeekOrder 0x516ee0 (280, unchanged).** sh3.exe stores p.p1 and p.p3 of the `Params p` copy to the frame
  (p3 reloaded into ecx for `*p3`), p.p2 stays in ecx. value read first (277), found first (281), three int locals
  (310), p declared before cmd (280), `*(int *)&value = p.p1` (402).

## 2026-11-11 fourteenth sweep (caller): KeyCmd emission order (measured, not kept)
* sh3.exe: GetClassID/IsKindOf (class), the `ret 0x10` Execute 0x516150, SetName, IsKindOf, LoadConfig, Update, CreateInstance,
  ~KeyCmd, `??_G`. As an InOutCmd/StdAfx.h /Yu user the class members come first and SetName/LoadConfig move to the end phase;
  with Execute out of line after g_KeyCmdClass and Matches defined after Update the order is right up to CreateInstance (still
  before IsKindOf/LoadConfig: its inlined ctor emits the KeyCmd vftable) and `??_G`/~KeyCmd (swapped). An out-of-class inline ctor
  in KeyCmd.h plus ~KeyCmd at the end of KeyCmd.cpp is worse (LoadConfig last). Files restored; pinned lines: KeyCmd.h 36 (SetName's
  __LINE__) and 50 (the macro's CreateInstance __LINE__), KeyCmd.cpp 42.

## 2026-11-11 s_crewGroups order (logic fix)
* sh3.exe 0x5437a0 is {AnyManeuver, AnyNavigation, AnyWeapons, AnyWatch, AnyRadio, AnySonar}; GetCrewGroup returns the
  index (0x50ed90 `[esi*4+0x5437a0]`) that OrdersQueue::PeekOrder compares with GetCrewMemberOfCommand (Maneuver 0 .. Sonar 5).
  The reversed initializer made "AnySonar" select the Maneuver officer: fixed; src/tests/sh3commands updated (40/40).

### tc6 pass (hB), 2026-11-11
* MisCmd CheckSpeed 0x513fc0: not an item-102 shape; sh3.exe keeps `speed` in memory (fstp, then integer copies). Not changed.

## 2026-11-12 tc9 pass (caller): KeyCmd emission order (measured, not kept)
* Non-PCH: Execute out of line after g_KeyCmdClass, Matches after Update, the client operators written after the header
  (KERNEL_DEFER_OPERATORS): 4 -> 2 breaks (IsKindOf after CreateInstance, `??_G` before ~KeyCmd). A late call in the scalar
  placement `operator new` (used only by CreateInstance) moves CreateInstance after Update but makes it the first KeyCmd
  vftable user: `??_7KeyCmd` then follows LoadConfig's literals (sh3.exe 0x532a68, before them). No standalone ctor form,
  the deferred global `??3` (shared with SetName/~KeyCommand/LoadConfig), nor a plain ~KeyCmd at the end fixes both; details
  and the KeyCmdClass name-literal lead in codegen-recipes item 106. Files untouched.

## 2026-11-12 ord10 pass (caller): KeyCmd emission order (measured, not kept: 4 -> 1)
* Probe generator re/experiments/vftorder/mk_kc.py + spec_kc_m.py (env KCV). On tc9's non-PCH form with item 107's name-taking
  runtime-class ctor: IsKindOf and the KeyCmd ctor out of class `inline` after ~KeyCmd calling an empty KC_Late(), a dead
  `if (0) { KeyCmd::IsKindOf(0); new KeyCmd(0); }` in LoadConfig's key loop, a 2-level late call in the scalar placement new and a
  4-level one in a class operator delete of KeyCmd: .text order = sh3.exe's except `~KeyCmd` right after `??_G` (sh3.exe before),
  .rdata = sh3.exe's (`??_7KeyCmd` between KeyCmd.h's __FILE__ and LoadConfig's literals, from the dropped standalone ??0KeyCmd).
  A plain ~KeyCmd at the TU end lands before CreateInstance and defers LoadConfig (unexplained). Not applied (no fullcheck pass);
  DECLARE_INOUTCMD_CLASS would also need an opt-in for the name argument. codegen-recipes item 108. Files untouched.

## 2026-11-12 ord11 pass (caller): KeyCmd emission order (applied, fullcheck OK)
* InOutCmd/KeyCmd.cpp passes fullcheck (12/12, order = address order in place, span 0x51673f inside 0x516740; .rdata as sh3.exe's:
  `??_7KeyCmdClass`, KeyCmd.h's __FILE__, `??_7KeyCmd`, LoadConfig's literals, "KeyCmd"). The last break of the ord10 probe (`~KeyCmd`
  compiled on demand after `??_G`) goes with a dead direct reference in an unreferenced plain function at the end of KeyCmd.cpp,
  `void KC_Ref() { if (0) ((KeyCmd *)0)->KeyCmd::~KeyCmd/**/(); }`, and `~KeyCmd` on a 3-level late chain (KC_M2), the scalar placement
  new on 1 (KC_Late) and the class `operator delete` on 2 (KC_L2). The same reference in LoadConfig defers LoadConfig behind `~KeyCmd`
  (a caller waits for a deferred callee). Devices (all FITTED, no code; whole-line replacements, line counts and the `__LINE__` lines
  KeyCmd.h 36/50, KeyCmd.cpp 42 unchanged; generator re/experiments/vftorder/mk_kc_apply.py): KERNEL_DEFER_OPERATORS (line 1) and the
  client operators on the former blank line 4; the SH3Commands.h opt-in `INOUTCMD_CLASS_NAME_ARG` (line 2) with
  `g_KeyCmdClass("KeyCmd")`; Execute out of class on the former blank line 11; the dead `if (0) { KeyCmd::IsKindOf/**/(0); new
  KeyCmd(0); }` on the `m_nbKeys++;` line; Matches, the late chains and KC_Ref on the last line; KeyCmd.h: the late-chain and operator
  declarations on the `struct KeyCommand;` line, the ctor/IsKindOf declarations in class and their `inline` definitions on the former
  blank lines after `~KeyCmd`, Execute declared with a class `operator delete` on its line, Matches declared on its first line (5 lines
  freed). SH3Commands.h: `INOUTCMD_CLASS_CTOR(Cmd)` (the opt-in name-taking ctor, else the old `Cmd##Class() :
  sRuntimeClass(#Cmd, ..)`) defined on the former blank line 49 and comment lines 50-54, used on line 59 of DECLARE_INOUTCMD_CLASS.
  Full sh3recheck (144 TUs) before/after: 0 losses; src/tests/sh3commands 40/40; vftable_check 0. codegen-recipes item 109.

## 2026-11-15 fableC3: MisCmd and SubCmd emission order (fullcheck OK, all functions byte-identical)
* **MisCmd** (sh3.exe: Reset, CheckClosestContacts | `??_GMisCmdClass`, MisCmd::IsKindOf, ReportContact .. SendPatrolReport |
  CreateInstance, ExecuteCmd, CheckWeather, Update | Execute). `??_GMisCmdClass` (implicit dtor) is deferred at its class and
  heads the end phase, so the six members behind it are end-phase functions; they share the TU's inline helpers. Applied:
  CmdInterface / ShowGameMessage / ContactDistance declared at the top and defined at the end of the file (FITTED, emission
  order), `MisCmd::Reset` out of line before CheckClosestContacts, the constructor out of line behind CheckClosestContacts (first
  user of the implicit `~InOutCmd`: deferred, the vftable members follow it, CreateInstance waits for it: sweep 2), CheckWeather
  defined before AnnounceWeather. Line pins kept: MisCmd.cpp line 65 (`__LINE__` in ExecuteCmd), MisCmd.h line 40 (the macro).
* **SubCmd** (sh3.exe: .. GetCrewMask | ctor, IsKindOf, GetObjectType, three adjustor thunks, `??_G`, `~SubCmd`, Reset ..
  CheckCrewChanges | CreateInstance, Update, FireTorpedo, NextGunCamera, ExecuteCmd | Execute). The thunks behind the
  constructor's vftable members show that the constructor is an end-phase function (thunks of an in-place user go to the TU-text
  end), so Reset .. CheckCrewChanges are too. Applied: the empty inline `SC_Late()` (declared at the top, defined on the last
  line; FITTED, no code) called in GetCrewMask, Reset, ShowMessage, ShowMessageText, ShowMessage2f, ShowMessageValue,
  SelectGunCompartment and GetRouteInfo; Update defined before CheckCrewChanges. With GetCrewMask deferred the in-class
  UpdateSub (head of the deferred list) misses sweep 1, and CreateInstance (waits for the ctor), Update, FireTorpedo,
  NextGunCamera and ExecuteCmd come out in sweep 2 in list order. The six `static inline` helpers are plain `inline` (fullcheck
  counts a COMDAT without an external symbol as placed code: the object was 0xc7 bytes over its range).
* Probes (scratch copy of the project, removed), not applied: an in-class `~MisCmdClass() {}` (`??_G` behind Class::IsKindOf),
  a per-TU PCH of MisCmd.h (the runtime class's members move to the TU end), SubCmd_decls.h as SubCmd's PCH (no change: the PCH
  inlines are pumped in by IL volume), unreferenced `static` functions with qualified destructor calls in front of SubCmd's
  constructor (ctor, `??_G`, `~SubCmd` in place, but the thunks at the TU-text end). codegen-recipes item 159.
