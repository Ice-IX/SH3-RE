# StateMachineCtl.act: rebuild from source (second pass)

`StateMachineCtl.act` (45,056 bytes, no exports; `E:\SH3\vanilla\steam\StateMachineCtl.act`, identical
to the GWX copy) is the state-machine client plugin of the characters: it loads StateMachine.dll
graphs, runs them in a render controller and registers the scripted actions the graphs call.
The image has no `__FILE__` strings, so every file name below is a reconstruction.

* **Source:** `src/silenthunter_root/silenthunter3/src/StateMachineCtl/`:
  * `StateMachineCtl.h` (classes shared by the TUs: `SMActionInst`, `StateMachineWrapper`, the
    interfaces of LipsSync/facial/eyeball and anim.act's AnimationControl slots 14..16);
  * `FakeActionCtl.cpp` (0x10001000-0x1000235f), `StateMachineCtl.cpp` (-0x100028df),
    `VarActions.cpp` (-0x10002cef), `SMActionInst.cpp` (-0x100036ff), `AnimActions.cpp`
    (-0x10003d9f), `StateMachineWrapper.cpp` (-0x100050af), `ObjFind.cpp` (0x100050b0);
  * `StdAfx.h`/`StdAfx.cpp` (precompiled header, the FITTED `<fvec.h>` + `<map>` + `<string>`),
    `Placeholder1.cpp`;
  * `build.json`: `/O2 /Ob1 /MD /W3` (no `/EHsc`: only the STL's `_Buynode` try/catch has an EH
    frame, nothing has unwind code; C4530 is expected), `KERNEL_DEFER_OPERATORS` (operator delete
    emitted at 0x100011a0, after `CFakeAction::Execute`), `PROPERTY_NOINLINE_CSTRPROP_CTOR`.
* **Function check:** `sh3match.py` per TU: **151/159 MATCH** (FakeActionCtl 36/38, StateMachineCtl
  10/11, VarActions 10/10, SMActionInst 30/32, AnimActions 17/17, StateMachineWrapper 48/50,
  ObjFind 0/1: its bytes are identical but the original is followed directly by the import thunks
  without int3 padding, which sh3match's end check rejects).
* **Rebuild:** `python re/tools/relink.py re/layouts/statemachinectl.py`: **22,986 differing bytes** (23,632 before the
  FITTED `<fvec.h>`, 2026-11-03; first pass 24,649),
  same size.
* **Test:** `re/tests/test_relink_statemachinectl.py` (link, residue bound, sh3match total >= 151, Rich
  object counts, section table, `.text`/`.data` virtual sizes, the ten `.CRT$XCU` slots, import
  directory with IAT positions, names and hints; byte identity is an expected failure).
* **Ghidra export:** `re/analysis/StateMachineCtl/`.
* **Tools** (`re/tools/sm_*.py`, used for EffectManagers.act too with `--image`): `sm_dis.py`
  (annotated linear disassembly / function list), `sm_vtbl.py` (vftables), `sm_str.py` (strings and
  constants), `sm_order.py` (a TU's emission order next to the original's functions), `sm_cmp.py`
  (one function, side by side), `sm_relink.py` (Rich/sections/imports summary of a relink),
  `sm_fnorder.py` (function starts of original and relink side by side).

## What the DLL contains

| class (names reconstructed) | id | role |
|---|---|---|
| `FakeActionCtl : sController` (0x50, "FakeActionCtl") | 0x373927BA | registers once, per distinct InputName, a condition action `CFakeAction` (a `CGraphElem` with CAction's vtable shape) true while/when/after a key is pressed (KeyStill/KeyDown/KeyUp), optionally only for the argument ParamName; a `std::map<std::string, CFakeAction *>` collects them |
| `StateMachineCtl : sController` (0x98) | 0x36E1221D | finds or creates the object's `StateMachineWrapper`, hands it GraphName/ShowDebug/DebugDefault, moves itself below it, creates the `SMActionInst` sub-object; re-inits both when the object's first child changes |
| `VarActions.cpp` | | SetGlobalVar, RemoveGlobalVar, IsGlobalVarEqual/Between (Utils `GetDefaultSet()`), the Local variants (`GetLocalVarsFrom(machine->GetUserData())`); a global `CArgsParser`; a `CActionRegister` global registers them |
| `SMActionInst : sRuntimeInstance` (0x6C, "SMActionInst") | 0x375D0E3E | the character's animation/talk state: plays/queues animations through anim.act's AnimationControl (`Message(1, name, {2, speed})`), adds a "WaitForAnim" self-transition to the current state, phrases/lips/facial through interfaces found with `Message()`, eyeball targets collected by a `FullHSweep` |
| `AnimActions.cpp` | | true, false, WaitForAnim, random, IsTalking, IsNotTalking, PlayAnim, PlayAnimIntr, StopAnim, PlayPhrase, LipsChangeSet, FacialChangeSet, EyeballSetTarget, WaitUntilElapsed, ChangeAnimSpeed |
| `StateMachineWrapper : sRenderController` (0xE4) | 0x40CEC094 | creates the `IStateMachine` from the loaded graph named GraphName (4 retries), updates it every frame, debug toggle key; gives geometry-less objects a dummy `sGeometry` |
| `StateMachineClassInst : sRuntimeInstance` (0x1C, "StateMachineClass") | 0x36EC7441 | a loaded graph (`Load` = `NewStateMachineClass()->Load`) |
| `CReloadCmd` / `CConsoleInit : IInit` | | the "reload" console command (GameConsole, `Message(0x3918B496)`): detaches the instances of the named graphs, reloads the file through the game (`'emag'` repository object, `Message('grem', file)`), reattaches; registered through Utils.dll's init manager (id 0x544533B4) |

## Findings

* **Multi-character constants** are written as the original source had them: `'emag'` and
  `'grem'` (the pushed values 0x656D6167/0x6772656D are the strings "game"/"merg" in memory).
* **CFakeAction is not a CAction:** its vtable slot 1 is `CGraphElem::DeleteMe` (an import), the
  other actions' slot 1 is CAction's inline `delete this` (0x10002b60, one ICF survivor).
* **Runtime classes override GetClassID** with the controller's id (folded with the
  controller's GetClassID): otherwise `sRuntimeClass::GetClassID` is imported.
* **PCH:** `logic_error::what` (0x10001290) is `jmp [__imp_c_str]`, as in Utils.dll's InitManager;
  with `<map>`/`<string>` from a precompiled header (`StdAfx.obj` is one of the Rich header's
  code-less objects) c_str is imported. With the PCH object linked, link 7.10 drops the 4 KB file
  alignment: the layout passes `/OPT:WIN98` explicitly.
* **Library order:** kernel32.lib after StateMachine.lib gives the import directory order Kernel,
  property, StateMachine, KERNEL32, Utils, MSVCP71, MSVCR71 and the Rich order of the original.
* Codegen recipes that mattered: `bool ok = ...; if (ok)` (FakeActionCtl::Action's `cmp al, bl`);
  `__forceinline` for inline dtors folded into `??_G` (FakeActionCtl, CFakeAction, the wrapper,
  StateMachineClassInst) and for constructors that the original inlines into CreateInstance and
  CConsoleInit::Init; `r ? true : false` for `test/setne` without `xor eax, eax`; float-returning
  `Random01()` keeps the `* 32767.0` multiply separate; `GetTimeCompr(18) > GetTimeCompr(13)`;
  `ToggleDebug` is an `inline` defined between Action (calls it) and Load (inlines it); members
  initialised in the init list where the original stores them before the `sAutoPointer` member's
  constructor call.

## Second pass (2026-10-28): the phantom imports

* **Rich Import0 225 (reproduced).** `Placeholder1.cpp` (the code-less object) now holds one dead
  function calling `MatrixTranspose` and `VectorialProduct`: two Kernel.dll phantom imports
  (utils.md model; link loads the import members, /OPT:REF drops the function). Test of the
  candidates with `Placeholder1.cpp` as the carrier: every single and paired phantom from Kernel,
  MSVCR71, StateMachine and KERNEL32 keeps all FirstThunks; two Kernel phantoms give the closest IAT
  order (Utils.dll exact instead of 2/9 misplaced, Kernel.dll 39/59 instead of 40/59, the others
  unchanged), MSVCR71 ones make MSVCR71 worse (12/20 instead of 8/20), KERNEL32 ones make Kernel
  and property worse. Kernel + MSVCR71 (`rand`) gives a lower residue (23,769 against 24,241 for the
  same carrier) but the worse IAT order; the residue difference is the dead function's ICF node.
  The functions themselves are not attested.

## ICF survivors, 2026-11-03 (4 wrong, 4 undecided, 1 ORDER before the head-node fit below)

* Wrong (`icf_want_from_image.py statemachinectl`): the `std::map<string,...>` copies `_Rrotate`
  (original: StateMachineWrapper.obj's), `_Inc`, `_Lbound` and `_Tree_nod::_Node` (original:
  FakeActionCtl.obj's).
* **The ORDER line is a wrong survivor, not an emission-order item.** The group `~length_error` /
  `~logic_error` / `~out_of_range` keeps our `??1out_of_range` copy (FakeActionCtl .text node #110,
  after `erase`). The original's copy is at 0x100019b0, between `??0logic_error(const&)` (0x10001980)
  and `??0length_error(const&)` (0x100019d0), i.e. our `??1length_error` (#102, after `_Insert`); the
  audit accepts #110 because both copies are the same code. Our three exception members after
  `_Insert` are also in another order (ours: `~length_error`, `??0logic_error`, `??0length_error`).
  With the want set to #102 (`icf3_search.py statemachinectl --want "out_of_range=#102" --single`, also
  with #102 moved after #103 as in the original) no single edit gives it.
* Per group (`icf3_search.py statemachinectl --only REGEX --single`: one dead drop, one dead move
  inside its object, or one relocation-free dead add): many single fits, and one edit gives **all four**
  wrong groups and keeps the 11 right ones: moving the dead `std::_Construct<_Tree_nod<...>::_Node *>`
  (#324, 17 bytes) four places earlier, before `_Destroy<_Node *>` (#320), inside StateMachineWrapper.obj's
  end-of-TU template block. That is the AddBits kind of fit (only a discarded COMDAT moves), but its
  place is c1xx's template instantiation order (first use), which no source edit was found to steer
  to exactly that slot; the `~out_of_range` survivor stays #110 with it. Not applied; the best
  candidate for a later fit.
* No relocation-free add at an object start fixes any group (the add fits are at .text positions
  146-147 and 177-181, inside template blocks, and 383, StdAfx.obj after its first node).

## Head-node `_Buynode()` and ICF, 2026-11-03 (icf4: FITTED `<fvec.h>` in the PCH)

* **The original's head node is late in both map users.** `_Tree::_Buynode()` (no arguments) is
  emitted after `_Tree::_Insert` and its exception members: FakeActionCtl.obj 0x10001a00 after
  0x100017f0, StateMachineWrapper.obj 0x10004af0 after 0x10004960 (ours: before `find`/`_Insert`).
  By cl-emission-order.md ("Head-node `_Buynode()`") placement `operator new` (a PCH inline from
  `<new>`) has its IL after `_Construct<_Nodeptr>` in the original. The dead `_Construct` is then
  deferred to end sweep 1, `construct` to sweep 2, the head to sweep 3, `_Init` and `_Tree()` one
  sweep later each: the node moves of the old `_Construct` model fit are a symptom of this.
* **What moves placement new** (probe: StdAfx + one TU with the layout's PCH recipe, positions in
  StateMachineWrapper.obj; base: placement new #29, `_Construct` #85):
  * volume pins (an unused `static inline` of 20..400 statements) at the top of the TU: placement
    new moves *earlier* (#29 -> #2), never later;
  * unused inlines in the PCH (30..3,000 one-liners after `<string>`): no effect;
  * headers before `<map>` (`<windows.h>`, StateMachineCtl.h, Kernel.h, `<vector>`/`<list>`): at most
    7 slots into the template block (#53), still before `_Construct`; StateMachineCtl.h in the PCH
    (`<map> <string> StateMachineCtl.h`) gives residue 21,866 by compensation but 5 wrong groups, the
    ORDER line and fewer functions in order (FakeActionCtl 21, StateMachineWrapper 25);
  * **`<fvec.h>` (or `<ivec.h>`/`<dvec.h>`) before `<map>`**, LipsSync.act's fit (lipssync.md): both
    heads late (FakeActionCtl head #104 after `_Insert` #99; StateMachineWrapper #132 after #126).
* **Applied:** StdAfx.h = `<fvec.h>` (FITTED), `<map>`, `<string>`. Residue 23,632 -> **22,986**;
  functions in original order (longest increasing run of uniquely located functions) FakeActionCtl
  21 -> 24 of 34, StateMachineWrapper 26 -> 27 of 47, the other objects unchanged; the
  `~out_of_range` group now keeps the original's copy (ORDER line gone). Audit: **4 wrong**
  (`_Rrotate`, `_Inc`, `_Lbound`, `_Tree_nod::_Node` ctor), 4 undecided, 0 ORDER. `.reloc` dead-DIR32
  delta unchanged (+45: the original's dead/folded code has 45 more DIR32 fixups than ours).
* **Single edits on top** (`icf3_search.py statemachinectl --single`, fvec build): only moving the dead
  `??0IConsoleCmd` or `??0IInit` (key 9 bytes / 1 relocation, implicit constructors) to .text #312/#313,
  inside StateMachineWrapper.obj's in-place template block before `const_iterator()`/`operator*`.
  No source form found that puts a 9:1 dead node there.
* **Candidate, not applied: `Utils.h` in the PCH** (`<fvec.h> <map> <string> "../Utils/Utils.h"`, with
  or without Kernel.h/property.h/`<windows.h>`): **1 wrong** (only `_Tree_nod::_Node`), 0 ORDER,
  residue 23,619. Mechanism: IInit's in-class `vf01`/`vf02` become PCH inlines and move behind the
  std exception members. But `vf01` (0x10004060) is visible and the original has it before
  `Uninit` (0x10004080) and `_Min`/`_Max` (0x100040b0/d0); in that build it comes after `_Max`
  (inversions of StateMachineWrapper.obj 220 -> 219, longest run unchanged). Rejected under the
  fit rule (a visible function leaves the original's order). With StateMachine.h in the PCH too: 6
  wrong; with Utils.h *before* `<fvec.h>` the layout falls back to the fvec-only one.
* Also tried without effect on the four groups: the console interfaces (`IConsole`..`IConsoleCmd`)
  in the PCH (5 wrong, residue 25,078, StateMachineWrapper 24 in order); clemit-predicted orders
  with placement new last (`build` model: 10/16 against 11/16 for the base prediction, model noise).

## Fitted, not recovered

* **`<fvec.h>` in StdAfx.h** (2026-11-03, `// FITTED`): stands for the unknown PCH content that puts
  placement new after the template instances (both head nodes late, as in the original; see
  "Head-node `_Buynode()` and ICF"). Only the STL in the PCH is evidenced. Fragile: any change of
  the PCH or of the map users' TUs can move the slot; recheck the head nodes after such edits.

* `Placeholder1.cpp`'s `SmcUnusedTransform()` (dead calls to `MatrixTranspose` and
  `VectorialProduct`, marked `// FITTED`): they supply the two phantom imports that Rich Import0
  (225 vs 223 kept imports) requires. Only the DLL (Kernel) is supported by evidence, the IAT
  order; the two functions are a choice.

## Residue (22,986 bytes) and open items

* **Emission order inside the objects** (most of the residue). sh3match lists the functions emitted
  before a lower-addressed one; FakeActionCtl.cpp: the controller's inline virtuals and the STL
  helpers; StateMachineWrapper.cpp: 12 functions. Everything after the first misplaced function moves.
* **ICF survivors** (2026-11-03): `_Rrotate` (the original keeps StateMachineWrapper.obj's copy),
  `_Inc`, `_Lbound` and `_Tree_nod::_Node` (FakeActionCtl.obj's); see "Head-node `_Buynode()` and ICF".
* **Import load order** (hint/name table order) differs per DLL; IAT positions are equal.
* **.bss:** `g_StateMachineWrapperClass`/`g_StateMachineClassClass` come out in the opposite order
  (the `.CRT$XCU` order requires the wrapper's initializer first).
* Not matching: `CFakeAction::Execute` (the original returns the int-typed 0/1 of an inlined
  parameter check: `xor eax, eax`/`mov eax, 1`), `SayNumber` (register choice of the digit loop; item 20, 2026-11-03: the original shares esi between `len` and the digit pointer, ours keeps the pointer in esi from before the loop test and `len` in edi; `len` +1/+2, `len = 0` in an else, a guarding `if (c)`, `while`/index loops change nothing useful),
  `SMActionInst::PlayAnim` (1 byte), `WaitUntilElapsed` (a float 0.0 constant where ours is double),
  `CReloadCmd::Execute` (loop entry `jmp` + alignment of the second loop), `logic_error::what`
  (sh3match compiles without the PCH).

## StateMachineClass name at the definition (2026-11-04, 22,986 -> 23,644)

* **Source fact** (codegen-recipes item 28). In the original, "StateMachineClass" sits at 0x10006c40,
  after StateMachineWrapper.obj's header path. Ours had it at 0x10006ab8, right after the class
  vftable.
* **Now:**
  * `StateMachineClassClass(char *name) : sRuntimeClass(name, 0, ...)`;
  * `StateMachineClassClass g_StateMachineClassClass("StateMachineClass");`.

  The string is now at 0x10006c50, and .rdata goes 7,737 -> 7,729.
* **Cost:** the COMDAT set changes, and `icf_want_from_image.py statemachinectl` goes from 4 to 6
  wrong groups. The new ones are the cross-object `_Rrotate`/`_Inc`/`_Lbound`/`??0_Node` tree members
  of StateMachineWrapper vs FakeActionCtl. Residue 23,644 (+658); the test bound was raised with this
  reason.
* **ICF refit:**
  * `icf2_search.py statemachinectl --search` found no single add/drop/move that passes the
    fit-scoring rule (model 11/15).
  * The pair search (`--search --moves --pairs --maxrel 3`) did not finish within 50 minutes.
  * A second, capped pair search (`--pairs --maxrel 2`, 40 minutes) did not finish either. The 6
    wrong groups stay documented; the source fact stays.

  Open.
* **Correction (2026-11-04).** The two searches above ran without `--build`, so they modelled the stale
  `E:\SH3\build\relink\statemachinectl`. On a fresh build (`--build` of the current relink):
  * `--search`: model 9/15 (6 wrong: `_Rrotate`, `_Inc`, `~logic_error`, `_Lbound`, `??0_Node`,
    `GetClassID@StateMachineCtlClass`), no single fix;
  * a capped pair search is in the next entry.
  * the capped pair search on the fresh build (`--pairs --maxrel 2`, 30 minutes) timed out without a result.
    The 6 groups stay documented.
