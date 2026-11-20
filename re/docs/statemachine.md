# StateMachine.dll: whole-file rebuild from source (in progress)

`StateMachine.dll` (77,824 bytes, 27 exports; `E:\SH3\GWX\StateMachine.dll`, identical in GWX and
Steam). It is the state-machine engine that sh3.exe's AI scripts run on.

**Status (2026-10-28, round 5):**
* All of the DLL's own code is written in source, and the whole file links from source.
* The rebuild has the right size, and the headers, the Rich header, the section layout, the
  imports, .rdata (vftables) and the CRT are identical.
* 73 of the 74 annotated functions match (`ReadString` since round 5), and every function of
  StateMachine.obj is at its original address except the few STL functions listed under Open.
* The residue is **421 bytes** (was 41,621; 431 before round 5): two link-time ICF survivors
  (see Open). Everything else is identical.

* **Source:** `src/silenthunter_root/silenthunter3/src/StateMachine/`:
  * `StateMachine.cpp`: everything, one TU.
  * `StateMachine.h`: the public header that sh3.exe also uses. It now declares the
    `IStateMachine` and `IStateMachineClass` interfaces. check_imports still verifies 11/11.
  * `Placeholder.cpp` and `build.json` (`"image": "statemachine"`).
* **Rebuild:** `python re/tools/relink.py re/layouts/statemachine.py`.
* **Test:** `re/tests/test_relink_statemachine.py`. The identity test is an expected failure, and a
  residue bound guards progress.
* **Ghidra export:** `re/analysis/StateMachine/`. Ghidra missed about 20 functions (small vtable
  members, slots 6, 7, 13 and 16 of the class vtable). Find the boundaries by `int3` padding.

## Build facts (from the image)

* **Compiler:** `/O2 /Ob1 /MT /EHsc /GS`. `Load` has the security cookie; without `/GS` the
  residue is ~8,700 bytes higher.
  * `/Ob1`: only functions explicitly marked inline are inlined.
  * `/MT`: static CRT, with libcmt and libcpmt from the VC7.1 lib directories.
  * No `__FILE__`. `new` is the CRT's operator new.
  * The code never calls `free`/`malloc` directly. Every release is `delete` (0x10004800) or
    `delete[]` (0x10004b5d: CGraphElem's name, SActionCall's argument string).
* **Link:** `StateMachine.obj`, two empty `Placeholder.obj` copies, then `kernel32.lib`,
  `libcmt.lib`, `libcpmt.lib`, `oldnames.lib`, with `/DLL /OPT:REF`.
  * The Rich header counts 19 C++ objects; the CRT accounts for 16 of them (with `atoi`,
    see below). link's reserved Rich slot count, and with it the PE header offset (0xE0),
    also depends on the object count: with three placeholders the offset is 0xD8.
  * kernel32.lib must come before the CRT libraries. That is what reproduces the Rich header's
    entry order (masm and C before the import entries); the other library orders were tried and
    give the wrong order.
* **No DllMain of its own:** libcmt's default one returns TRUE.
* **Globals.** Names were chosen with `tools/clorder.py` so the layout matches. The definition
  order is condNames, execNames, condActions, execActions, cleanup, which is also the `$E`
  (initializer and atexit) order of the original.
  * With all five in namespace SME that order cannot give the original .bss layout: `$S9`
    (condActions) is visited at global bucket 280, before the SME namespace (356), so
    execActions can never be emitted first. The execution-action vector is therefore a
    file-scope static (`s_execActions_3`, bucket 267, between `$S15` = cleanup at 243 and 280).

  | Address | Global |
  |---|---|
  | 0x10010d00 | info flags |
  | 0x10010d04 | registration counter |
  | 0x10010d08 | condition-action names (`map<string,int>`) |
  | 0x10010d14 | execution-action names (`map<string,int>`) |
  | 0x10010d20 | condition actions (`vector<pair<CAction*,int>>`) |
  | 0x10010d30 | execution actions (`vector<pair<CAction*,int>>`) |
  | 0x10010d40 | cleanup object whose dtor deletes all actions |
  | 0x10010d48 | `CArgsParser::Assign`'s 256-byte static buffer |
  | 0x10010050 | class-ID counter (`= 1`) |

## The engine (as reconstructed)

| Class | vtable | Size | Contents |
|---|---|---|---|
| `CStateMachineClass` | 0x1000d1f0 | 0x28 | `vector<CState*>`, initial state, a handle `CStateMachineClass**` shared with its instances. Its methods are the `IStateMachineClass` interface plus `Process`. |
| `CState` | 0x1000d244 | 0x20 | `vector<CTransition*>`, user data |
| `CTransition` | 0x1000d234 | 0x48 | condition `SActionCall`, `vector<SActionCall*>` actions, target state, priority |
| `CStateMachine` | 0x1000d1ac | 0x20 | the running instance (`IStateMachine`) |
| `CInstanceHandle` | 0x1000d160 | — | the detach/attach token, ID 0x72d09d24. It derives from `CGraphElem` directly; the public `IInstanceHandle` is only an opaque name (the ctor's unwind action destroys a bare `CGraphElem`). |
| `CMemInStream` | 0x1000d100 | — | reads the binary class description |

`Load` reads the binary class description as tagged chunks:
* 0x73a2500a: states;
* 0x6cf46e74: state name;
* 0x596344fb: transition;
* 0x7e03767b: action;
* 0x24ce7f70: initial state;
* 0x423b410f: class name.

Actions are found by name in the two registries (`CAction::RegisterAction`, type 0 = condition,
type 1 = action) and resolved lazily.

## Round 5 findings (2026-10-28)

### `CMemInStream::ReadString` matches

Two same-size differences, both fixed by the shape of the code (codegen-recipes.md, item 10):
* a `for (n = 0; n <= max; n++)` loop instead of `do ... while (n <= max)`: `m_nSize` then goes
  into the destination register of the end-pointer `add`, as in the original. No spelling of
  `m_pBase + m_nSize` changes this in the `do` form (104 variants);
* one exit through a result local (`r = n + 1;` before `m_pCur++`): the original computes the
  result before the pointer increment in the epilogue. Every form with three separate
  `return`s gives the other order.

## Round 4 findings (2026-10-28)

### Emission order

* **`??_G` of CStateMachineClass, CTransition, CState.** The original emits `??_GCStateMachineClass`
  after `~CState` and the other two after the logic_error family, right before `FindAction`.
  That needs each `??_G` to sit in the IL *before* its dtor (so it misses the dtor's sweep):
  * the CTransition and CState ctors are defined before their dtors;
  * the CStateMachineClass ctor is defined after `~CState` and before `~CStateMachineClass`.
  This also gives the original ctor order in the last sweeps (CTransition, CState,
  CStateMachineClass, AddStates).
* **`IStateMachineClass`'s vftable.** With the class ctor late, the implicit
  `IStateMachineClass()` would be compiled late and its vftable would follow
  `CInstanceHandle`'s. The header declares the ctor (DLL build only), and StateMachine.cpp
  defines it `inline` right after `GetInitialState`. It is only inlined, but compiling it there
  emits the vftable in the original place (rule in cl-emission-order.md, "Vftable order").
* **`Process` after `SActionCall`'s ctor:** `FindAction` is defined after `Process` (with a
  prototype before), so `Process` misses `FindAction`'s sweep.
* **`NewStateMachineClass`** is defined before the CStateMachineClass ctor, so it lands after
  the push_back/insert wave like in the original.
* **STL wave order.** The member functions of class template instances come in the order in
  which their classes were instantiated (new rule, cl-emission-order.md). The engine classes are
  defined in the order SActionCall, CTransition, CStateMachineClass, then the registry globals,
  then CState, CInstanceHandle, CStateMachine. Of the 60 legal orders of these blocks, this one
  (and three equivalent ones) gives the smallest residue; all functions are then emitted in the
  original order.

### Codegen

* `FindAction` and `EraseActionName` are not `static`: as static functions with all call
  sites known, cl gave them a register calling convention.
* `s_dwInfoFlags` has external linkage (the original reloads `m_nAction` after `|= 1`).
* `GetIntParam` calls `atoi` (the CRT's `atoi` is a `jmp _atol`, 5 bytes that shifted the CRT).
* Lookups are written `it = names.find(name);` as a separate statement with an implicit
  `std::string` temporary (`FindAction`, `AddTransition`, `AddAction`, `RegisterAction`).
* `CTransition`'s `m_nPriority` is unsigned (AddTransition's `sbb` compares); its ctor uses an
  init list; `SActionCall`'s ctor initialises `m_nAction`/`m_pArgs` in the init list.
* `AddStates`: early `count < 1` return and a counted `for` loop. `AddAction` keeps the new
  call in a local. `Process` iterates through a reference to the actions vector.
  `SetTransitionTarget` loads the target state before the transition check.
  `CInstanceHandle`'s ctor reads the class through `m_ppClass`.

## Emission-order findings (rounds 2 and 3)

### The rule (round 3)

The back end compiles the TU's functions in source order, except that **a function is deferred
when it calls a function of the same TU that has not been compiled yet**. That covers:
* inline functions defined later;
* compiler-generated members (`??_G`, `??_E`, `??_F`, implicit ctors/dtors);
* template members, which are only instantiated at the end;
* ordinary out-of-line functions defined *later in the file*;
* functions that are themselves deferred.

Deferred functions come out at the end of the object, in source order. The template instantiations
and generated members they need are emitted just before them. That is the "batch" after `IsString`:
everything from 0x10001580 on is the end phase.

Inline functions that are not deferred come out at their own definition point.

The source order that reproduces the original therefore places callers *before* their callees in
several places:
* `IStateMachineClass::~IStateMachineClass` and `IStateMachine::~IStateMachine` are out-of-line
  (not inline). They are defined at the top, before `CGraphElem`'s ctor/dtor, so they are deferred
  and lead the end phase (0x10001830, 0x10001860).
  * Being non-inline, they are *called* (not inlined) by `~CStateMachine` and
    `~CStateMachineClass`, as in the original.
  * The interface ctors are implicit.
* `CreateInstance`, `DetachInstances` and `AttachInstances` (and, until round 4, the
  `CStateMachineClass` ctor) come before `CInstanceHandle`'s ctor and `Release`, so the Detach/Attach pair
  is deferred.
  * `CreateInstance` is written before the `CStateMachine` ctor, so it lands after the second
    template wave and `??_F` (0x10001b10).
  * Round 4 moved the class ctor late; the explicit inline `IStateMachineClass()` now keeps
    that vtable before `CInstanceHandle`'s in .rdata.
* The `CStateMachine` ctor, its out-of-line dtor (0x10001990), then `CArgsParser`'s ctor,
  `GetIntParam` and `GetFloatParam` come after `Release` but before `Assign`/`GetStringParam`.
  So they are deferred too, in that order.

### Earlier fixes (round 2, still in place)

* `IInStream` has an explicit in-class `IInStream() {}`.
* The stream class `CMemInStream` and its factory come before `#include "StateMachine.h"` and the
  STL headers.
* `CStateMachine`'s members are defined out of class, in vtable order.
* The registry element is a plain struct, `ActionEntry{first, second}`, with an out-of-line
  constructor (0x100011b0), not `std::pair`.
* `CAction::RegisterAction` is defined before `GetInfoFlags`. It is deferred to the end of the
  object as in the original, and its inline callees are emitted at 0x100011a0..0x100011b0.
* In the header, `CActionRegister` is declared before `CArgsParser`. Their `operator=` copies are
  emitted in class order.

### Codegen fixes (round 3)

* `IsString` is `return s ? !strcmp(GetStringParam(index), s) : false;`.
* `Load` declares its locals per `case` block, and the tag is `unsigned`. The original has nine int
  slots, and the switch compares with `ja`.

## ICF

`tools/icfcheck.py` (the linkicf model, re/docs/link710-icf.md) reproduces every fold group of the
StateMachine link: the `fill`, `copy_backward`, `_Ucopy`, `_Ufill`, `size`, vector-dtor and
logic_error families. It reports 6 "position" notes for unfolded throw-path instantiations: the
three `_Insert_n`, `_Xlen`, `_Erase`, and `logic_error`'s copy ctor. Those sections sit out of
contribution order in the map. They do not change any fold survivor.

Round 5: see "ICF, round 5" above for the current analysis. Round 4 update: in the current link the "position" notes are `_Xlen`, `_Insert_n`, the
length_error copy ctor and the `push_back` groups, and for `_Xlen` and `push_back` the model's
survivor is the original's while the real link keeps another copy (Open, item 1).
(The round 4 model experiments, which found no single-node fix, used the old one-bucket model;
with the corrected model single-node fixes exist, see round 5.)

The checker's synthetic library sections now use 4-byte unique fill. StateMachine has more than
255 library COMDATs, which overflowed the old one-byte fill.

## ICF, round 5

With the corrected linkicf model (buckets, structural comparison) `icfcheck.py` reproduces our
link exactly, so the two wrong survivors come from a difference between our object and the
original's. Findings:

* **The target survivors are confirmed in the image.** The original keeps `_Xlen<SActionCall*>`
  (0x10002b70) and `push_back<SActionCall*>` (0x10003db0); every other group keeps our survivor,
  in particular `_Insert_n<CTransition*>` (0x10003230). A source variant whose link keeps
  `_Xlen<SActionCall*>` makes 0x10002ae0..0x10002be0 byte-identical to the original.
* **Model search over the COMDAT list** (scratch scripts on `linkicf.fold` with the real library
  keys from `real_icf_array`; all three groups must come out right):
  * changing the key of one *object* COMDAT never works (all 445 x 5 x 49 key changes);
  * one *fewer* discarded node works for exactly three nodes: `allocator<CState*>::allocate`,
    the map's `const_iterator::operator++`, `allocator<_Node>::allocate`. A missing
    placeholder-object COMDAT (one node after StateMachine.obj, any key up to 400 bytes / 5
    relocations) never works;
  * moving one discarded node works for: any (1 relocation, 12..23 bytes) node of the 202..236
    range moved after `UnRegisterAction`; `vector<ActionEntry>::_Destroy` or `_Destroy<_Node>`
    moved into the late ctor sweep; one `vector<T>::_Buy` moved before the `_Xlen` wave;
  * **moving one folded copy** (a live function that ICF folds away, so its position is not
    visible in the image) works too: `_Insert_n<CState*>` into the `_Insert_n` wave
    (after the out_of_range copy ctor), `_Xlen<ActionEntry>`/`_Xlen<CTransition*>` there as well,
    or `_Xlen<SActionCall*>` earlier. This is the most natural explanation: `clemit explain`
    shows that `_Insert_n<CState*>` is compiled in end sweep 6 only because its IL comes after
    `_Xlen<CState*>` (instantiated early by `reserve`, AddStates), while the other three
    `_Insert_n` precede their `_Xlen` and wait for sweep 7.
* **Source variants tried (none gives all three groups):** with a compile-and-model harness that
  requires identical live code and live order, about 6,000 variants: `++it`/`it++` per loop,
  `const_iterator` for every read-only loop, `it->x`/`(*it).x` per function, `v[i]` versus
  `(v.begin() + i)->`, the 2,520 orders of the seven class/global blocks (42 keep the live
  order), moving `AddStates`, `AddTransition`, `AddAction`, `RegisterAction`, `Process` and
  `FindAction` to every other place. Several dozen variants fix `_Xlen` and `push_back` together,
  but every one of them then moves `_Insert_n` to `_Insert_n<CState*>`. (`it++` on the map
  loops alone fixes `_Xlen`.) `m_states.insert(m_states.end(), s)` in AddStates puts
  `_Insert_n<CState*>` in the right wave but changes AddStates' code. Building with a
  precompiled header (`/Yu`, STL in stdafx.h) changes the live order.
* **Caution for such harnesses:** a variant can discard a different number of object COMDATs,
  and the library part of the ICF array is then offset; compare against a frozen copy of the
  base build, never against `build/relink` after relinking a variant.

## ICF, round 6 (2026-11-03): no placeholder fit

`icf_want_from_image.py statemachine`: 12 groups, 1 wrong (`push_back`), 1 undecided (`_Xlen`: the
original's survivor `_Xlen<SActionCall*>` at 0x10002b70 is not found by the code search; the
target is known from round 5). Residue 421, unchanged.

Fitted dead code (as in FileManager/Utils/MessageNet/property) was searched on the real link's ICF
array (`generic_model` + `linkicf.fold`). Criterion: both target groups get the original's
survivor **and every other multi-member group keeps its current survivor**. The image-derived
wants alone are too weak here: they accept either member of the `logic_error`/`length_error`
`??_G`/`??1` groups ("layout-equivalent"), but a different survivor there moves those functions.
Example: one dead (2 relocations, 120 bytes) node in Placeholder.obj linked *first* fixes
`push_back` and `_Xlen` (0x10002b70 as in the original), but also flips the `??_Glogic_error` and
`??1logic_error` groups. Relinked: residue 421 -> 1,259, reverted.

No fit under the full criterion:
* one dead node in Placeholder.obj, first or last, up to 6 relocations: none;
* two dead nodes, both first, both last, or one first and one last, up to 3 relocations: none;
* beam search, 3 nodes first/last, up to 8 relocations (12 best per round): best 15 of 17 groups;
* one dead node at *any* position inside StateMachine.obj (a dead function in the TU), up to 3
  relocations: none reaches even 16 of 17 groups.

So the original's object differs by more than a dead COMDAT or two; the round 5 lead (the
position of a folded copy such as `_Insert_n<CState*>`) remains the best explanation.
Placeholder.cpp and the layout are unchanged.

## Open

1. **Two ICF survivors** (all of the 421 bytes; analysis under "ICF, round 5" above): the `vector<T*>::push_back` group keeps
   `vector<CTransition*>`'s copy (original: `vector<SActionCall*>`'s, at 0x10003db0) and the
   `_Xlen` group keeps the first copy (original: one emitted after the logic_error and
   length_error copy ctors, at 0x10002b70).
   * No fitted placeholder was found for it (round 6, above).
   * The corrected model reproduces our link exactly, so this is an input difference. Best
     lead: the end-phase position of a *folded* copy, most likely `_Insert_n<CState*>` (its IL
     should precede `_Xlen<CState*>`, like the other three `_Insert_n`). The source construct
     that does this without changing AddStates' code is not found yet.
2. ~~`ReadString`~~ **solved in round 5** (see "Round 5 findings").

## 2026-11-03 (later): instantiation-order pin for `_Insert_n<CState*>` (not applied)

Round 5's lead is that the folded copy `_Insert_n<CState*>` has its IL after `_Xlen<CState*>`
(instantiated early by `reserve` in AddStates), unlike the other three `_Insert_n`. Tested: an
unused `static inline void SmInsertPin(std::vector<CState *> &v, CState *s) { v.insert(v.end(), s); }`
on AddStates' own line (no `__LINE__` change), which instantiates `insert`/`_Insert_n<CState*>`
before `reserve`. It also pulls the whole `vector<CState*>` helper family (`fill`,
`_Copy_backward_opt`, `_Uninit_copy`, `copy_backward`, `_Uninitialized_copy`, const_iterator
`operator-`, iterator `operator-`) forward in the end-of-TU instance order, so *live* code moves:
421 -> 2,318 bytes. Not applied. An instantiation pin would have to name `_Insert_n` alone,
which is a protected member of VC7.1's vector. Driver: `E:\SH3\build\sd11\rel.py LAYOUT OUT
File=edit.py` (any layout, sources from a private snapshot).

## 2026-11-04: item-29 lens: not applicable

All 421 bytes come from the two ICF survivors (round 5), not from register or slot swaps, so
the displacement map has nothing to apply to. The sh3.exe work found an exact array model for
link's ICF candidates: load order, each COMDAT at its first definition, and a COMDAT whose name
an earlier object defines in a plain section joining at that object
(`re/tools/icf_promote.py`, verified against the real qsort arrays). That would be the tool to
redo round 5's analysis with: build the exact array and test structural (not fitted) causes
before any steering node.

## 2026-11-04: precompiled header as a structural cause (exact-array pass), not closed

Evidence for a PCH: the Rich header has two C++ objects that left nothing in the image
(Placeholder.cpp stands for them). A VS.NET 2003 AppWizard DLL project has `stdafx.cpp` (`/Yc`) next
to the main TU, and the sh3.exe Pages TUs were also shown to be `/Yu` builds (cl-emission-order.md;
`??_G` placement). Harness: `E:\SH3\build\ra\sm_pch.py OUT VARIANT` relinks with StateMachine.cpp
compiled `/Yu` against a generated stdafx.h (private snapshot; `SM_SNAP=` reuses an edited one).

| stdafx.h | residue | push_back / _Xlen survivors |
|---|---|---|
| (none, current) | 421 | CTransition / CState (wrong) |
| windows.h (lean or full), `<string.h> <stdlib.h>`, both | 437 | wrong |
| `<vector>` or `<map>` | 6,879 | wrong |
| `<string>`, `<string> <map> <vector>`, + windows.h | 16,317 / 16,420 / 17,519 | **SActionCall / SActionCall (the original's)** |

With `<string>` in the PCH:
* all 74 functions are code-identical, and only two kinds of difference are left in the object:
  * `s_dwInfoFlags`/`s_nCurRegister` swap in .bss. Swapping their two definition lines fixes it:
    under the PCH the globals' bucket order changes, so the clorder-chosen names need a refit.
  * EraseActionName/UnRegisterAction(s) are emitted after the CTransition/CState/CStateMachineClass
    constructors. Moving that block in front of the constructors restores address order.

  With both, sh3match gives 73/74 (RegisterAction: identical bytes and relocations, still DIFF in
  the report) and no emission-order note.
* **but the ICF array changes:** push_back and _Xlen now get the original's survivors, while
  `_Insert_n` (CState instead of CTransition), `fill`, `_Ufill`, `~vector`, `~basic_string` vs
  `~pair`, `length_error` vs `logic_error` dtor and libcmt's `_CallMemberFunction1/2` flip. The
  first visible effect is the empty-function (`ret`) group, whose survivor moves from 0x10001da0
  to 0x10001d70. That shifts 0x10001d70.. by 0x10, giving 16,314 bytes.

This is round 5's pattern (fixing push_back and _Xlen moves _Insert_n), now with a plausible
structural cause for the first part. Not applied; the live source is unchanged.

**Next:** vary what the PCH contains, and where the TU's own includes go relative to `stdafx.h`,
with the exact array model. Use `icf_promote.load_order`/`model`/`linkicf.fold` on a relink
directory, plus a compile, so no link is needed. The goal is a PCH content under which all 19
groups keep the original's survivors.

### PCH content search (2026-11-04, bounded): no configuration keeps all groups

Search: 60 configurations of stdafx.h. The STL part is every non-empty ordered subset of
`<string> <map> <vector>`, optionally preceded by lean `windows.h` and/or `<string.h> <stdlib.h>`
(the TU's own C headers). Every configuration was relinked
(`build/ra/sm_search.sh` -> `sm_search.txt`/`sm_search2.txt`; a StateMachine link takes seconds)
and scored by `build/ra/sm_score.py` from link.log. The target is the 14 reported fold groups,
with push_back and _Xlen taken by `vector<SActionCall*>` and every other survivor as now. The
icfcheck model reproduces both real links exactly (smp_none, smp_s4: 0 mismatches). The
compile-only variant of it, with my own /OPT:REF reachability (`build/ra/sm_eval.py`), removed 20
COMDATs the link keeps, so the search used real links instead.

| PCH (any order of the optional C/windows prefix) | residue | target groups |
|---|---|---|
| none (current) | 421 | **12/14** (push_back, _Xlen wrong) |
| windows.h and/or C headers only | 437 | 12/14 |
| `<map>` and/or `<vector>` | 6,879 | 5/14 |
| `<string>` [+ `<vector>`] | 16,317 / 17,429 | 6-8/14 (push_back and _Xlen right) |
| `<vector>` before `<string>` | 17,250 | 9/14 (best with push_back/_Xlen right) |
| `<string>` with `<map>`, or `<map>` first | 16,420-18,153 | 4-6/14 |

Every `<string>` configuration also flips libcmt's `_CallMemberFunction1` group (trnsctrl.obj), plus
several of `fill`, `_Ufill`, `~vector`, `~basic_string`/`~pair`, `_Insert_n` and the
logic_error/length_error dtors. No configuration reaches 14/14 or lowers the residue, so nothing is applied.
A PCH may still be the cause, with content or a TU layout outside this bounded set, but it is
not shown.

**RegisterAction "DIFF with 0 byte diffs": an sh3match bug, fixed.** sh3match's end-of-function
check needs the original to end at int3 padding, a known function start, or the section end.
RegisterAction (0x10004680, 364 bytes) is followed directly by libcmt's `_purecall` at 0x100047ec
with no padding (library members are not 16-aligned), and Ghidra has no function there.
`known_function_starts` now also reads `re/tools/data/extra_starts/<image>.json` (tracked; re/analysis is not) (hand-recorded
starts with their evidence); StateMachine has the one entry. sh3match StateMachine.cpp: **74/74**
(was 73/74). The relink is unaffected (still 421).
