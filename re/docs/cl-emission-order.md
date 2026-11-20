# How cl 13.10.3077 orders the functions of an object file

Tool: `re/tools/clemit.py` (`order`, `predict`, `explain`). Tests: `re/tests/test_clemit.py`
(42 synthetic cases compiled with the real compiler, about 15 s). With `/O2`, every function
is its own COMDAT `.text` section (`/Gy`). link keeps the sections of one object in section-table
order, so this order is also the final address order.

## Summary

| step | what happens |
|---|---|
| 1. IL order (c1xx) | The front end writes functions in source order of their definitions. In-class bodies of a class are written together, in declaration order. Template instances go at the end of the TU, and under `/Yu` so do the inline functions defined in the precompiled header. Compiler-generated functions are inserted at trigger points (see below). |
| 2. in-place pass (c2, only with `/Og`) | c2 walks the IL. A function is compiled in place if every function it references (call or address) that is defined in this TU is already compiled. Otherwise it is **deferred**. |
| 3. end phase | c2 sweeps the deferred list repeatedly, in deferral order, and compiles every function whose dependencies are now done. A function compiled earlier in the same sweep counts (Gauss-Seidel). Sweeps repeat until the list is empty. The end phase does not react to events: a function that becomes ready in the middle of the TU still waits for the end. |
| 4. after the sweeps | The dynamic initializers and atexit thunks (`_$E<n>`) are compiled in IL order and are never deferred. That IL order is all initializers, then all thunks. |

* Without `/Og` (`/Od`, or `/O2 /Og-`), functions are emitted in IL order. The exception is that
  c2 then compiles inline and static functions lazily, right after the first function that uses them.
* `/Ob0`, `/Ob1` and `/Ob2` defer the same way. `__declspec(noinline)` and `__forceinline`
  callees defer their callers as well.
* `/O1`, `/O2`, `/Ox` and `/Og` alone all defer. `/Ot`, `/Os`, `/Oi` and `/Oy` alone do not.

## Rules in detail (each one has a test)

### Which references count

* Calls and address-of references to functions **defined in this TU** count, whether earlier
  or later in the file, inline, static or templates. Declarations that are not defined, imports
  and virtual calls do not count. Vftable data does not count: a constructor does not wait for
  its virtual functions.
* **Recursion:** c2 classifies the edges with one DFS. The roots are the functions in *reverse* IL
  order, and children are visited in *declaration* order (first declaration). Back edges (to a
  function still on the DFS stack) are ignored. So a function that calls itself, or a later
  function that calls back into it, is not deferred.
  * Evidence: 150 random acyclic and 150 random cyclic 9-function TUs, with permuted prototype
    order, all predicted exactly. FIFO, DFS, restart and Jacobi variants of the end phase scored
    77-88 %.
  * Child order by definition order or by call order fails on the permuted TUs.
* **Constructor unwind actions:** even without `/EHsc`, a constructor waits for the destructors
  of its bases and members.
  * `M::M() { g = 1; }` with a member `TT t` waits for `TT::~TT`, even when `~TT` is defined
    later or is an inline member that is never emitted.
  * `new T` does not wait for `~T`.
  * The tool finds these edges by compiling with `/EHa`, which makes every constructor list its
    unwind actions.
* **Functions that were only inlined** (inline functions that c2 compiled but did not emit) are
  transparent: their users wait for what the inlined body references. An example is
  `CreateInstance` → in-class `ctor VoiceCmd` → `VoiceCmd::Init` (defined later).
* **Throw info:** a `throw X(...)` makes the thrower reference `__TI`, `__CTA` and `__CT`. Their
  dtor and copy constructors (`~out_of_range`, `logic_error(const&)`, ...):
  * are skipped at their own IL position when nothing else still needs them there;
  * are compiled on demand right after the thrower;
  * when they must wait (the copy ctor of the derived class waits for its base's), are put right
    after the thrower in the deferred list.

  This is why the std exception members appear in the middle of the STL code (after `_Xlen`,
  `erase` or `_Incsize`).

### IL positions (c1xx)

* **Plain and static functions** go at their definition. **Inline functions in the TU** go at
  their definition, even when the first use comes later. An inline defined *after* its first
  use defers that user (DrawLib's `operator delete`, MessageNet's `IsNilID`/NetStream.inl).
* **In-class member bodies** are written together at the class end, in declaration order.
* **Template instances** go at the end of the TU, roughly in first-use order. Their callers are
  therefore always deferred (`GetStat` → `list::size`). Instances that only call each other
  also follow the chain.
* **PCH inlines (/Yu):** an inline function defined inside the precompiled header gets its IL
  at the end of the TU. Every function that uses it is deferred.
  * The same inline defined in the TU after `#include "StdAfx.h"` is compiled at its
    definition, and nothing moves (tests `test_pch_inline_goes_to_end_of_tu` and
    `test_same_inline_without_pch`).
  * The PCH inlines among themselves come in PCH definition order, not use order.
  * Without a PCH (or in the `/Yc` object) the same header inline sits at its definition.
* **Scalar deleting dtor `??_GX`** (non-exported class):
  * It goes right after the first out-of-line function that references X's vftable (normally
    the ctor), or after X's out-of-line destructor, whichever comes first. If that function is
    an in-class member, it goes after the run of X's in-class bodies.
  * It then defers until the dtor is compiled. Example: `ctor A, b, dtor A, c, mk, ??_GA` when
    the in-class ctor precedes an out-of-line dtor.
  * An in-class dtor that only `??_G` uses is inlined into `??_G` and not emitted.
  * **An in-class `__declspec(noinline)` dtor that only `??_G` calls is emitted on demand right
    after `??_G`** (2026-11-04, sh3.exe MisUnitsDestroyed: `ctor 0x4c8250, ??_GCDestroyedUnit
    0x4c8350, ~CDestroyedUnit 0x4c8370`). The same body defined out of line *after* the ctor makes
    `??_G` wait for it (`ctor, dtor, ..., ??_G` at the end); defined `inline` out of class after the
    ctor, both go to the end of the TU (`..., ??_G, ~X`). So an original showing `??_GX` directly
    followed by a non-inlined `~X` points to a noinline in-class dtor.
  * **Callees with IL after the class defer `??_GX`** (operator delete, ...). See "??_G and late
    callees" below: this is why the sh3.exe page TUs (compiled `/Yu`) have `??_G` in the middle.
* **Inline virtuals referenced only by a vftable** (`IsKindOf` and the `InOutCmd` base virtuals
  in sh3commands) get their IL when the vftable is emitted. That is right after the first
  *out-of-line* function that references the vftable, in source order. If the class has only
  in-class users, they stay with the class.
* **dllexport classes:** the implicit members (copy ctor, `operator=`), the in-class inline
  members, `??_G`, `??_E` and the vector dtor iterator `??_I` are generated at the class
  definition, class by class in definition order.
  * With a PCH they are emitted **only in the `/Yc` object**. The `/Yu` TUs do not emit them
    (`test_yc_object_holds_exported_inline_members`).
  * `??_E` calls `??_I`. `??_E` is emitted at the class only if `??_I` has already been
    generated; otherwise it comes at the end of the object (the `??_EE1` case of that test,
    messagenet.md).
  * `??_G`/`??_E` also wait for an out-of-line dtor defined later.
* **Vector new/delete:** `new A[n]` generates `??_H`/`??_I` (vector ctor/dtor iterators) and
  `??_EA`.
* **Dynamic initializers** come after the end phase (step 4), with init functions before
  atexit thunks.
* **Member functions of class template instances** come in the order in which the *classes*
  were instantiated, not in the order of the members' first calls. A class is instantiated
  when it first has to be complete, e.g. as a data member of a class definition or by a global
  of that type. Test `test_member_instances_follow_class_instantiation_order`.
  * StateMachine.dll: defining the engine classes (members `vector<SActionCall*>`,
    `vector<CTransition*>`, `vector<CState*>`) before the action registry globals (`map`,
    `vector<ActionEntry>`) reorders the STL waves of the end phase (`less` after `_Ufill`,
    the pointer `push_back` before `vector<ActionEntry>::push_back`, `reserve` before the tree's
    `erase`).

### Vftable order (.rdata)

The vftables of an object come in the order in which c2 **compiles** the first function that
references each one (tests in `VftableOrder`):

* A constructor compiled in place puts its vftable at its source position.
* A deferred constructor puts its vftable in the end phase, after the vftables of later
  in-place functions.
* An inline function that is only ever inlined (never emitted, e.g. the base constructor
  inlined into a derived one) still emits the vftable where it is compiled. Its COMDAT is in
  the object (and in the ICF array), even though /OPT:REF drops it.

StateMachine.dll uses the last point: `CStateMachineClass`'s constructor must be defined late
(its `??_G` placement), so `IStateMachineClass`'s constructor is declared and defined
`inline` early in StateMachine.cpp to keep the `IStateMachineClass` vftable ahead of
`CInstanceHandle`'s.

## Using the tool

```
python re/tools/clemit.py order X.obj
python re/tools/clemit.py predict t.cpp [--flags "/nologo /c /O2 /MD"] [--pch StdAfx.h]
python re/tools/clemit.py explain [X.obj] path/to/TU.cpp --build-json [--pch StdAfx.h] \
       [--image E:/SH3/GWX/MessageNet.dll --lo 0x10002cc0 --hi 0x10005ac0]
```

* `--build-json` takes the flags, defines and includes from the project's `build.json` and
  compiles through the `E:\ubi_projects` junction, like sh3match.
* `explain` lists, for each function, its IL index and whether it is in place, or deferred
  (with *which pending functions it waits for* and the end sweep number), on demand, or
  after the end phase. It also shows how the IL position was derived (template, PCH inline,
  generated, vftable-only).
* With `--image`, each function is located in the original image (relocations masked) and the
  original order is printed next to ours. The functions out of place in the LCS are flagged with
  a hint, such as "original emits it in the end phase after X: it must reference a function
  that is not compiled yet".
  * ICF-folded functions match several addresses. Restrict the range with `--lo`/`--hi`.
* API: `clemit.case_model(files, main, flags, pch)` for experiments, and
  `clemit.simulate(il, refs, decl=...)` for the bare scheduler.

## Accuracy on real TUs (predicted vs real order of our own compile)

| TU | functions | in LCS |
|---|---|---|
| MessageNet `Message.cpp` (/Yu) | 350 | 346 |
| MessageNet `IDManager.cpp` (/Yu) | 239 | 235 |
| MessageNet `MessageNet.cpp` (/Yu) | 71 | 44 (STL template instance order) |
| sh3commands `SH3Commands.cpp` | 34 | 33 |
| sh3commands `InOutCmd/*.cpp` (8 TUs) | 281 | 230 |
| synthetic tests | 35 cases | all exact |

The source functions are always right. The known gaps are all in where c1xx puts *generated
or template* IL, which the tool can only approximate from the lazy `/Og-` compile:

* **Template instances.** The instance order inside the end-of-TU block (c1xx's instantiation
  order) is approximated by the `/Og-` emission order. A breadth-first guess was worse.
* **Implicit members of non-exported classes and some `??_G`.** For example, `??_GCameraCmd`
  comes after the last source function, and an implicit `~InOutCmd` before the first class.
  "Before the first user" was tried and was net worse.
* **PCH math inlines in Message.obj.** `_fmodf`/`fmod` are emitted first in Message.obj but
  last in a small test. These functions do not exist in the original DLL.
* **`/EHsc` and in-class virtual dtors.** With `/EHsc`, `??_GB` of an in-class virtual dtor
  calls the dtor, which then follows `??_G`. `v2_derived` is the only `/EHsc` miss.

## MessageNet findings

* **Deferral by a later inline works as the model says.** NetStream.inl included at the end
  defers BeginBuffers and Send, and `IsNilID` defined last defers Deliver. Our `Message.obj`
  is reproduced by the model to 346/350.
* **The block `GetDefaultIDManager, ChangeDefaultIDManager, SIDNet::operator==, SetNil,
  TIDManager::Reset`.** The original emits it *after `GetDefaultMessenger`*, which is the last
  function of the last end sweep (sweep 13, after the CMessenger ctor/dtor chain).
  * In the model this is only possible if each of the five waits, directly or through
    inlined/template functions, for something compiled in that last sweep. Being merely
    deferred (sweep 1, e.g. by a PCH inline or a later inline) is **not** enough. That would
    put them in the first sweep, next to `FreeBuffers`..`Deliver`. Merely making them inline in
    the TU leaves them in place, i.e. just before the end phase.
  * In our source `GetDefaultIDManager` is also wrong: it is sweep 1, waiting only for the
    `TIDManager` ctor. The whole block therefore shares one cause, and SetNil/`==` alone cannot
    be fixed by one helper.
  * Partial evidence, a scratch copy with `virtual ~CIDManager() {...}` made inline in
    IDManager.h: the ctor unwind rule makes the `TIDManager` ctor wait for the
    `~CIDManager`/`~vector` chain, and `Reset` and `GetDefaultIDManager` move into the late
    sweeps (positions 348/351 of 375, `GetDefaultMessenger` 374). This is not yet after it,
    and `ChangeDefaultIDManager`/`==`/`SetNil` (no references at all) stay in place.
  * What remains possible for those three is a reference to a function of that late chain,
    e.g. through a `TIDManager`/ID-holder helper or `SIDNet` members that are templates or
    inlines of the chain. In the model, a function with no TU references can never be
    deferred.
  * Use `clemit.py explain ... --image` after each attempt. The "waits for" column shows how far
    each attempt gets.
* **No PCH inline explains them.** `IMessageNet.h` under `MESSAGENET_EXPORTS` declares
  `IsNil`/`SetNil`/`operator==` out of line, and `operator=` is implicit and exported. The
  exported implicit members are emitted only in StdAfx.obj, so they are not in Message.obj.
  Under the transparency rule a function that is not in the object only defers its users if
  it references a later function, and the implicit `operator=` references nothing.
* **The `??_E` / `??_I` interaction.** It is decided where the dllexport class is defined: in
  the `/Yc` object for PCH classes, or at the class definition in a TU. Anything that generates
  `??_I` earlier, i.e. any inline `delete[]` of a class with a dtor, moves every later `??_E` to
  its class. The order inside the `/Yc` object is class definition order.
* **ICF survivor.** Not modelled here. ICF picks among the identical COMDATs after the
  emission order is fixed (see link710-icf.md / linkicf.py), so emission-order changes are a
  common reason the survivor flips.

## SimData findings (cases from re/docs/simdata.md, not yet modelled in clemit.py)

* **PCH header order moves `??_E`.** In a `/Yc` object, the vector deleting destructors of the
  PCH's dllexport classes come out *between* the TU functions when the TU functions are large
  (scratch: `A() ~A f big1..3 ??3 B() ~B f big4 ??_I big5 big6 ??_EB C() ...`). Any header with
  inline function bodies included *before* the class definitions (`<windows.h>`, `<math.h>`,
  `<map>`, Kernel.h) pushes them to the end of the object again; stdio/string/stdlib and
  TVector.h do not, and none of them matter when included after the classes. SimData's StdAfx.h
  order (stdio, string, stdlib, TVector.h, Kernel.h, SimData.h, then FileManager.h, windows.h,
  math.h, `<map>`) was worth -7.8 KB of relink residue.
* **Explicit dllexport instantiation under `/Yu`.** `template class __declspec(dllexport)
  TVector<void*>;` in a `/Yu` TU emits (and exports) only the members the `/Yc` compile did not
  already generate. Per-member dllexport instantiation is rejected (C2375/C3190) and an
  `extern template` in the PCH plus an instantiation in the TU gives C2949. Open: which members
  SimData's original `/Yc` compile generated (size, TVector(long), capacity, bufbytes, pop_back,
  operator=, copy ctor) and why.
* **TU-defined inlines are emitted in place.** An inline defined in the TU after
  `#include "StdAfx.h"` (instead of inside the PCH) is emitted at its definition and does not
  defer its users; this is how the original SimData objects keep constructors in source order
  (`clemit.py explain` reproduces the head of MissionObjects).

## Evidence notes

* The flags matrix: `/Og` is the switch (`e2.cpp` series). `/O2 /Og-` and `/Od` give source order.
* The end phase is not event-driven: `a` waits until after `h`, `k` even though `e` was ready
  earlier.
* Data references do not defer: `int (*gp)(int) = e;` does not defer anything.
* Synthetic experiments live in the session scratchpad. The durable versions are in
  `test_clemit.py`.

## FileManager findings (2026-10-28, scratch tests in the session scratchpad)

* **Every used inline constructor is emitted out of line, even when every use inlines it.**
  `R5 r(&g);`, `new R6(&g)` and `new(p) R2(&g)` each leave a `??0R` COMDAT at the class's IL
  position (in-class bodies: at the class end), polymorphic or not. Dead in the link, but a
  node of the ICF array and of the `.reloc` VirtualSize count (link710-icf.md). A
  `__forceinline` ctor is emitted too (FileManager `??0CBigFileManagerInit`, `??0CIniFileRef`).
* **`??_G` of a class whose virtual dtor is implicit** is deferred to the end phase (sweep 1),
  even though the class's ctor is compiled in place: it waits for the implicit dtor, which
  c1xx generates at the end of the TU. With an in-class `virtual ~X() {}` it is compiled in place
  right after the ctor; an out-of-line `X::~X() {}` defined later does not change the sweep-1
  placement either. Moving the class (file scope before its only user, local class inside it,
  template, out-of-class inline ctor) changes nothing: the `??_G` still lands in sweep 1 at the
  deferral position of its IL. (FileManager `??_GCIniFileRef`: the original has it after
  `GetIniFile`, sweep 7/8; no source form tried reproduces that, see filemanager.md.)
  **Correction (2026-10-28):** `??_G` (and the vftable) follow the first *compiled* vftable
  user, not the first IL user. When the ctor is deferred to sweep N, `??_G` comes right after it
  in sweep N (`build/fmwork/ph/t10.cpp`); when the ctor waits for its only user through a cycle
  (`inline R::R(l) : sRefTarget(l) { if (!l) G(0); }` after `G`, the call optimised away), `G` is
  compiled first and `??_GR` follows `G` (`t11.cpp`). FileManager uses the latter (filemanager.md).
* **An end-of-TU template in front of a source function means that function is deferred.**
  In-place template instances (IL at the TU end) are compiled before the end phase, so a
  source function that the original emits *after* one of them (IniFile: `_Rrotate`, then
  `CTextFile()`, `SaveFileAs`, `SaveFile`, then `_Lrotate`) was an end-phase function. The deferral
  order (IL order) then fixes the relative source order of those functions.
* **Moving a template instance relative to source functions of the same sweep.** A template
  member deferred to sweep N is emitted at its IL position among the sweep-N functions, i.e.
  *after* every source function of that sweep. When the original has it in the middle
  (IniFile `insert` right after `FindEntry`, before `GetPrivateProfileString`..`EntryExists`),
  the functions after it are in sweep N+1: they are defined before the function they wait for
  (`FindSection`/`FindEntry` defined after them).
* **`??_F` (default ctor closure) of a dllexport class** has its IL at the class definition and
  waits for the ctor. If the ctor is defined last (after a function that calls it, like a
  factory), that function moves to the next sweep, behind `??_F` (IniFile: `ctor, ??_F,
  GetIniFile` needs `GetIniFile` defined before `CIniFile::CIniFile(const char*, bool)`).

## SimData findings, second set (2026-10-28; simdata.md "Third pass")

* **Members of the PCH's explicit dllexport instantiation are emitted by every `/Yu` TU that
  uses them**, even when every call is inlined (the COMDAT is defined because the function is
  exported). They come out like lazily generated PCH inlines, *between* the TU functions next to
  the `??_E` block (MissionObjects: `TVector<void *>` ctor/dtor/[]/size/erase/clear/resize after
  the trigger `??_E`s, push_back/insert after `~CEvent`), not in the end-of-TU template block. A
  typed `TVector<T *>` used instead goes to the template block and is discarded when inlined. So
  the object that owns an exported template member is the first object in link order whose TU
  uses *that exact* instantiation.
* **dllexport inline members defined outside the class** (e.g. `inline CMissEngineObj::CMissEngineObj()`
  in a header included after StdAfx.h) are emitted in every TU that sees the body, used or not;
  the first object in link order owns them. Make the body visible only from the owning TU on.
* **Using an implicit copy constructor of a dllexport class in a `/Yu` TU** (`: CMapPos(*o)`) defines
  it in that object even when it is inlined (one more ICF node, possibly the survivor).
* **Static inline functions are compiled at their definition** (when nothing defers them) even if
  every use inlines them and link discards them; their `__real@` constants are allocated in .rdata
  at that point. The .rdata order of floating constants therefore follows the definition point of
  such helpers (MissionObjects' 2^-32/2^32 after CMapZone::Save's strings).
* **Inlining of TVector<long>::resize** in SimData's CDefaultSideList::Load (original) is not
  reproduced by any flag or pragma of cl 13.10.3077 tried (/Ob2 /Ox /G5-7 /Gr, inline_depth,
  explicit instantiation in the PCH); `__forceinline` overshoots. Open.

## ??_E and adjustor thunks of PCH classes under /Yu: the definition-order "pump" (2026-11-03)

Probes: `build/probes/thunks/` (`gen.py` spec generator, `pos.py`/`fl.py`/`run.py` drivers,
`tcase.py`). Tests: `PchPump` in `test_clemit.py`. Applied: SimData MissionObjects.cpp
(simdata.md "Seventh pass").

In a `/Yu` TU, the vector deleting destructor `??_EX` and the `this`-adjustor thunks
(`??_EX@@W7AE...`, `?F@X@@W7AE...` for a virtual of a non-first base) of a dllexport class
*defined in the precompiled header* are generated by the TU whenever its code references X's
vftable (out-of-line or inline ctor/dtor compiled in the TU; a virtual function definition alone
does not count). Where they land is not decided by the user:

* **Order = PCH class definition order**, not TU order: dtors defined `C, B, A` give
  `??_EA, ??_EB, ??_EC`. The generator walks the PCH classes whose ??_E this TU needs (classes
  the TU never needs cost nothing: 30 unused exported classes changed no slot).
* **One class per step; steps are spaced by IL volume.** The first step (the PCH's `??_I`, the
  vector dtor iterator) comes after ~13 small functions, the ??_E steps after ~13-18 small or
  1-2 large functions each. Function bodies count, including *unused* `static inline` functions
  (emit nothing) and the generated functions themselves (a big ??_E brings the next step
  closer); comments, string literals and data definitions do not; inlined calls hardly do.
  Flags: identical for /O1, /O2, /Og-, /Ob0-2, /GR, /Zi, /Z7, /Gm, /Zm; `/EHsc` drops `??_I`.
* **At its step a class is emitted in place if a compiled function already referenced its
  vftable; otherwise it is skipped** and its ??_E goes to the very end of the object (after the
  thunks), in definition order. A skipped class still uses up a step.
* **Classes not reached before the last TU function** are emitted right after the source
  functions (before the end-phase/deferred functions), in definition order. After the ??_E walk
  come, again one per step, the members of the PCH's explicit dllexport instantiation the TU uses
  (`TVector<void *>` ctor/dtor/[]/erase/clear/resize), then the adjustor thunks (in name order).
* **Without /Gy** (`/Od`) all of them come after the last source function. With `/Gy` alone
  (`/Od /Gy`) they are interleaved as with /O2: the slot is the COMDAT section's position.

So "in place next to the class" in an original means the TU's volume put a step right there.
Consequences seen in SimData MissionObjects.obj (the original):
`DistanceTo, ??_ECEarthCoords, CMapPos ctors, ~CTrigger, GetTypeID, IsType, ??_ECTrigger,
~CTrigReach, .., ??_ECTrigReach, ??_ECTrigTime, .. ??_ECTrigClassDestroyed, TVector<void *>
members, 5 thunks, RandomizeWithDistance ...`, with `??_ECTypeID, ??_ECMapNote, ??_ECMapZone,
??_ECWaypoint, ??_ECWaypointList, ??_ECObjective..` (classes needed after their step) at the
end. The rule only fixes the order of the slots; their exact positions are volume-keyed (like
the PCH-inline/template merge of the head-node section) and must be fitted: unused `static
inline` "volume pins" in front of the wanted slot shift every later step (~4 assignment
statements per small function of delay). `clemit.py explain` tags these functions ("/Yu PCH
pump") and gives the rule as the hint when one is out of place; the model itself does not place
them.

**Implicit destructors and the ??_E slots (SimData ninth pass, 2026-11-03).** A class without a
user-declared destructor gets its implicit one generated on demand *right before* the ??_E that
calls it (SimData: the original's CObjTonnage dtor at 0x10004160 between ??_ECObjReach and
??_ECObjTonnage; reproduced by dropping the declaration from the DLL's header view). An original
showing `~X` immediately before `??_EX` with an empty body is only a hint for an implicit
destructor: check the bytes first. A user-declared empty dtor resets the vptr to X's own vftable
(`mov [ecx], ??_7X; jmp ~Base`), an implicit one does not (`jmp ~Base`; it stores only what inlined
base dtors store), so implicit dtors of sibling classes fold into one ICF group. SimData's
CSubmarine/CAir/COrdnance/CRandomUnitGroupInst/CMEditorParams have the user-declared shape (tenth
pass: refuted there); a class without a polymorphic base cannot have an implicit *virtual* dtor at all.
A dllexport member defined `inline` in the TU is emitted in place like a plain one (no on-demand
placement).

**cl's TMP length moves pointer-ordered output (SimData tenth pass).** The adjustor thunks of a /Yc
object rotate by class family with the length of the TMP path (c1xx's heap layout; the .pch gets
one 64 KB block more or less): SimData StdAfx.obj has three orders in bands of ~16 characters
(22..32, 33..48, 49..60, repeating). Builds must give cl a TMP of fixed length
(sh3match.make_workdir: pid printed as 5 digits); the environment block size, /Fo,/Fp paths and
the source path did not matter.
A ??_E is itself subject to deferral: it waits for the destructor it calls, so an end-group ??_E
whose destructor is compiled in end sweep N comes out in sweep N+1 (SimData's ??_ECEvent: last in
the object because ~CEvent is in sweep 2 there; what defers ~CEvent is still open).

## Head-node `_Buynode()` and PCH inlines among the template instances (2026-10-28)

Probes: `build/probes/buynode/` (`run.py`, `probe.py`, `ilmix.py`, `pcheval.py`). Tests:
`HeadBuynode` in `test_clemit.py`.

* **The chain.** The head-node `_Buynode()` of `std::list`/`_Tree` (no arguments) calls
  `allocator<_Nodeptr>::construct`/`destroy`, and `construct` calls `_Construct<_Nodeptr,...>`,
  whose only TU reference is placement `operator new(size_t, void *)`. The value `_Buynode(...)`
  uses placement new directly and `allocator<_Node>::allocate`. Nothing else matters for its
  sweep: `/Ob0-2`, `/EHsc`, `/Zi`, `/Gm`, `/Zm`, explicit or implicit ctors/dtors, members vs
  globals vs `new C`, virtual or exported classes, explicit instantiation of the container
  (that only reorders the instances) and the order of the definitions all leave it in the
  same sweep.
* **Rule.** The head node is one end sweep later (after `remove`/`_Insert`/`erase`, behind the
  value `_Buynode`) **iff placement new has its IL after `_Construct`**: `_Construct` is then
  deferred (sweep 1), `construct` lands in sweep 2 after the head in deferral order, and the head
  goes to sweep 3. The value `_Buynode` stays in sweep 2 (placement new was compiled in place at
  the end of the IL).
* **Without a PCH this never happens**: `<new>`'s placement new has its IL at its definition,
  before every template instance. So an original whose head node is late was compiled `/Yu` with
  `<new>` (through `<xmemory>`, i.e. `<map>`/`<list>`/...) inside the precompiled header.
* **Where a PCH inline goes.** Under `/Yu`, the inlines defined in the PCH are not simply
  appended after the template instances (the earlier tests here are small TUs). c1xx merges the
  two lists by a key that follows its memory use: with leaf functions only (`ilmix.py N_pch
  N_tmpl fill`), 10 PCH inlines and 10 instances come out `TTTTTTTPTPTPTPPPPPPP` with no filler,
  `TTPTPTPTPTPTPTPTPTPP` with 5 filler functions, `PPPPTPTPTPTPTPTPTTTT` with 10 and all `P` first
  from 20 on; 30/30 alternate strictly. Function *count and body size* in the TU count
  (unused inlines, statics, in-class members, plain functions; templates that are never
  instantiated and declarations do not; names and the build directory do not), and so does the
  PCH's content, non-monotonically (unreferenced PCH inlines: 0 -> all `P` first, 5..200 ->
  `PPPPPPPPTPTPTTTTTTTT`, 1000 -> all `T` first). In a `<list>` probe the head node is late with
  up to 34 extra small functions and early from 35 on (fewer instances: 58/59). The slot
  therefore cannot be derived from the source.
  * In real TUs (Kernel.h etc. in the TU) placement new usually sits right after the TU's
    functions or even first (VarSet.cpp with `<string>` outside the PCH): head early.
    Appending up to 3,000 unused inlines did not move it; changing what the PCH holds does
    (Utils: `<windows.h>`/`<math.h>` + Kernel.h + the TU's headers in the PCH).
  * Any edit of a header in the PCH or TU can flip the slot. Results also changed while another
    agent edited Kernel.h. Recheck after header edits.
* **Model.** clemit reads the slot from the real compile: a PCH inline that is a leaf (no
  reference to a TU function) is never deferred, so its position among the real object's leaves
  is its IL position (`anchor_pch_leaves`, on by default, `PCH_ANCHOR`). `explain --image` marks
  a misplaced head node with the chain above (`HEAD_BUYNODE_HINT`).
* **Observations.** Utils.dll InitManager/TimeCompr: fixed with a fitted PCH (docs/utils.md).
  VarSet/ObjectLibrary: no PCH content tried (about 900 configurations) moved their placement new.
  LipsSync.act LipsSync.cpp (`/Yu`, map/list/string PCH): placement new IL#30, both
  `_Construct` at IL 176/185, so the head nodes are early, the same symptom. StateMachine.dll
  (no PCH): the head node is early in the original too, which is consistent. SimData.dll
  UnitNames.cpp (`/Yu`): the opposite case, and a confirmation of the rule. The original has the
  head node *before* the value `_Buynode`; ours had it after while `<map>` was in StdAfx.h. With
  `<map>` included by the TU (outside the PCH) the head node is early, as the rule predicts (no
  `<new>` in the PCH: the head node can't be late). The same change makes `logic_error::what` the
  first function of UnitNames.obj with `basic_string::c_str` inlined, as in the original (inside
  the PCH it was compiled before `c_str` and called it through an extra import). See simdata.md,
  "Fourth pass".

## Template members first used by a vftable-only inline virtual (2026-11-04, SH3Collisions gap2 pass)

An in-class virtual that only the vftable references gets its IL when the vftable is emitted, i.e. after
the TU's other template instances. The template members that such a body is the *first* to use get their
IL after it, and c2 then compiles them callers-first (not deferred), inlining their callees from IL the way
it does without /Og. Evidence: SH3Collisions' `CHitListeners::Register`/`Unregister` (in-class) give the
original's order Unregister, `vector::erase`, `??_GCHitListeners`, Register, `push_back`, `insert`,
`_Insert_n`, `_Uninit_copy`, and `_Insert_n` grows from 588 to the original's 736 bytes: `_Ucopy`, `_Ufill`,
`fill` and `copy_backward` are inlined and only the reallocating branch calls `_Uninit_copy` (twice). With the
same bodies out of line in the .cpp, every vector member is compiled before its caller and nothing is
inlined (pragmas, `/Ob2`, `/EHsc` do not change that). `/Og-` reproduces the inlining pattern but not the
code. So when an STL member in the original inlines more than ours *and* sits after its caller, look for the
caller being an in-class virtual (not modelled in `clemit.py` yet).

A related case not explained yet: a function with a function-local static that has a destructor waits
for the static's atexit thunk (compiled after the end phase), so it lands in the end phase
(SH3Collisions' `DamageEffects::Explode`), while the original compiles it in place.

## ??_G and late callees; the sh3.exe page TUs were compiled /Yu (2026-11-04)

Probes: `re/experiments/gemit/` (`probe.py`, `gen.py` + `sets2.py` give the case sets `base dpos vol fi
incls nv nv2 misc oinl opdel opdel2 dlist`; `pchcase.py` gives the PCH cases). Run them with
`python gen.py SET` and `python pchcase.py`, with cl 13.10.3077 at `/O2 /Ob1 /MD /W3`. Tests:
`test_scalar_deleting_dtor_operator_delete_before_class`, `..._after_class_is_deferred` and
`test_scalar_deleting_dtor_of_pch_class` in test_clemit.py.

**Where `??_GX` can be.** The class is P (in-class `virtual ~P() {}`) with an out-of-line ctor.
* **Not deferred.** `??_GP` is compiled on demand right after the first compiled vftable user, normally
  the ctor. The vftable-only inline virtuals come before it: the inherited ones first, then P's own
  in-class virtual bodies in *declaration* order (`ctor, Item::Get, P::B, P::Msg, P::A, ??_GP`).
  * IL volume after the ctor does not move it: 20 functions inserted after the ctor leave `??_GP`
    right after the ctor.
  * Out-of-class `inline` virtuals defined before the ctor come right *after* `??_GP`. Defined after
    other functions, they sit at their definition.
  * Non-virtual in-class members are at the class end, before the ctor.
  * `delete p`, `delete[] p`, a local `P` and a later `this->P::~P()` do not move it. A qualified dtor
    call emits `~P` at the class end, and `??_GP` follows it.
* **Deferred.** `??_GP` waits whenever one of its callees has its IL *after P's class definition*.
  * An inline `operator delete` defined after the class, even before the ctor, is enough. Defined
    before the class, it is not.
  * The other known causes are an implicit dtor, or an `inline P::~P() {}` defined after the ctor.
  * A deferred `??_GP` heads the end phase. It comes before every other deferred function of the TU,
    including those defined before the ctor (`q0`: `A` defers and is defined before the ctor, and
    the result is `..., ??_GP, P::A, P::B`).
* **Consequence.** The original has the ctor first and `??_GX` in the middle of the TU. Then either
  (a) the functions between them are X's in-class virtual bodies, or (b) `??_GX` was deferred and
  *every* function after it was deferred too, while everything before it was compiled in place.
  A non-virtual function between the ctor and `??_GX` rules out (a).

**What the sh3.exe pages show: (b), under /Yu.**
* In the original page objects, the functions after `??_G` are exactly the ones that use an inline
  of the engine/menu headers:
  * PageNetFinal::ResetAlpha and PageIngameOptions' Message/ResetAlpha use `GetMultiplayerMaster`;
  * PageSetPlayerName::Message uses `MenuListBox::GetItem`;
  * Gui event camera's Action uses `CMenuInput::HasEvent`;
  * NetGameSettings uses `CListBoxH::SelText`.
* With a precompiled header this follows from the PCH-inline rule above:
  * every inline defined in the PCH has its IL at the end of the TU, `operator delete`
    (EngOperators.h) included;
  * so every `??_G` waits for `??3`;
  * so does every function using a PCH inline.
* The PCH leaves are compiled at the TU end, *before* the end phase. So the original has them right
  in front of `??_G`, e.g. PageSetPlayerName's `MenuListBox::GetItem` 0x4529c0 just before
  `??_GCPageSetPlayerName` 0x4529e0.
* A class defined inside the PCH gets its `??_G` among the PCH inlines, in PCH definition order
  (`??3, ??_GP, helper`).
* Proof by compile:
  * PageNetFinal.cpp compiled `/Yu` with a scratch StdAfx.h holding its first include (PagesG_ext.h)
    gives the original order with no source change.
  * A single StdAfx.h = `../Game.h` puts 9 of the 20 failing page TUs in address order with no
    source change: SetPlayerName, Credits, UboatUpgr, IngameOptions, 37mmGun, 20mmGun, GuiEventCamera,
    GuiReplay, NetFinal.
  * 3 more need only a definition order in which a helper follows its users: GameplaySettings
    (`UpdateChecks`), Console (`CountLines`), RadioMessages (`Log`, FITTED).
  * Adding `PagesL_ext.h` to the PCH adds NetGameSettings (`SelText`).
  * Spectator needs `HasEvent(0)` written for `m_events & 1`.
  * Applied: SH3/build.json "pch" (14 users), SH3/Pages/StdAfx.h, and the PCH section of the Pages TU
    maps.
* `/Yc`/`/Yu` changes the code of none of these TUs: every function still MATCHes.

**Model.** `clemit.GDTOR_CLASS_ANCHOR`:
* X's in-class dtor is in the TU and a callee of `??_GX` has later IL: `??_GX` gets its IL at the
  class, so the scheduler defers it to the head of the end phase.
* X's dtor is a PCH inline: `??_GX` goes after it among the PCH inlines (`anchor_pch_leaves` re-anchors
  it after the PCH leaf defined last before X).
* Known gap (`pchcase.py pch_cls_in_tu`): when the class is in the TU and the PCH leaves are anchored
  in front of a TU function that actually waits for them, the model compiles that function in place.

**Recipe for a page TU.**
1. Read the original order. Everything after `??_GX` must be deferred.
2. Under the PCH, a function is deferred if it uses a PCH inline, or calls a TU function defined
   after it.
3. Put helpers after their users when the original emits them before `??_G`. Leave out-of-place
   functions that use no inline as a request: the original probably called an inline accessor our
   source spells as a field access.

## Template base ctor as the vftable trigger (2026-11-09, SH3 PageComLobby/PageNetLobby; not modelled)

Measured on the real compile, not clemit, whose model differs on these TUs.
* **What c2 does.** The inline ctor of a class template base, here `TListModel<T>::TListModel()`
  (a `vector` member and in-class virtuals), is compiled as a standalone, unreferenced COMDAT as soon
  as its dependencies are done. The vector ctor/dtor chain is what it waits for.
  * The same holds for an implicit ctor, an out-of-class `inline` one and a `__forceinline` one.
  * Being the first user of the base's vftable, it pulls the base's vftable-only virtuals
    (GetVersion, GetRowText, GetSelection) in right after itself.
  * Its derived class's in-class ctor (`??0CComLobbyModel`) is compiled standalone too, and the
    derived virtuals come right after it.
* **The original.** sh3.exe has both groups right after Message and before SaveScrollOrigin.
  * Fitted reproduction: give the base ctor a code-neutral dependency on a later-finishing
    function. Here that is `Sort(-1)` right after `m_sortCol = -1`.
  * The derived ctor stays in-class.
  * Neither placing the header in the PCH nor an interface base changed anything.
* **clemit gaps.**
  * clemit's `explain` shows these ctors as inline-only (transparent).
  * It also predicts the template's in-class virtuals "in place".
  * The real compile emits both sets on demand after the standalone ctor.


## Implicit base destructors: first user only, unless they chain (2026-11-10, cbo pass)

Probe: `re/experiments/cbo/probe_impl_dtor.py`.  An implicit destructor of a base class (`D : B : R`, R dllimport) is
generated right after its **first** user (D's constructor through the unwind edge, or ~D): that function is deferred,
every later user is compiled in place.  When the implicit `~B` calls a second implicit, non-imported destructor, the
second one is generated after `~B`, `~B` is deferred, and **every** user waits for the end phase (case `chain2`).
Unchanged by /EHsc, by a PCH holding the class header, by an abstract base.  Particles.md "cbo pass".  The runtime
class globals of CameraBehavior's ShocksCollision use the first rule: a global defined before its class's constructor
generates the implicit destructors there, and the constructor is compiled in place (camerabehavior.md "cbo pass").

## A destructor compiled after its in-place callers (2026-11-10, Multiplayer twenty-fourth pass)

Probes: python-launched cl, `/O2 /Ob1 /MD` (session scratch `probe.py` + `c1.py`..`c8.py`, removed); applied in
Multiplayer Replay.cpp.  Shape in the original: `??_GX` (calls `~X` out of line), then deleters of X that call `~X` out
of line (??_G inlined), then `~X` itself, then a deleter that inlines `~X` with the nested `delete m_pNext` left as a
`push 1; call ??_GX` (X is a recursive list node, `~X() { if (m_pNext) delete m_pNext; ... }`).

* **`delete p` of a non-polymorphic X references `??_GX`, never `~X`** (also an explicit `p->~X()`: /Ob0 shows a
  `??_GX(p, 0)` call).  Only automatic or subobject destruction references `~X` directly.
* **`??_GX` gets its IL right after the first function that deletes an X** (or after an out-of-line `~X`, whichever
  is first).  That first deleter waits for `??_GX` (later IL) and is deferred; later deleters are compiled in place.
* **`??_GX` <-> `~X` is a cycle** (`~X` deletes the next node), so c2's DFS (cl-emission-order "Recursion": roots in
  reverse IL order) drops one edge.  **`??_GX` does not wait for `~X` only if the DFS enters `~X` first**, i.e. `~X`
  has its IL after every deleter that is a DFS root (or a later function destroys an automatic X).  A later function
  that deletes an X, even through a non-virtual call (`r->R::Close()`), makes `??_GX` wait for `~X` again; a virtual
  call does not count.
* **Inlining follows the compile order** (/Ob1, `~X` declared `inline`): a function compiled before `~X` calls it,
  one compiled after it inlines it; `??_GX` inlined into a caller inlines `~X` too when `~X` is compiled, and the
  recursion leaves the inner `??_GX` as a call.  `??_GX` compiled before `~X` stays small and is inlined everywhere.
* **Source form for the original's shape:** define the deleter that must inline `~X` (Replay's `ReadChunk`) *first*,
  before the deleters that must call `~X` (`Close`, `GetChunk`), and define `~X` `inline` after them.  The first
  deleter takes `??_GX`'s IL (so `??_GX` is compiled in place right in front of `Close`, as in the original) and is
  deferred; `Close`/`GetChunk` are in place and call `~X`; `~X` (IL after all deleters: first DFS root) is in place;
  the deferred deleter is compiled in the end phase and inlines `~X`.  Result: Replay.obj's `??_G`, Close, GetChunk,
  `~SReplayChunk` and ReadChunk all MATCH and `??_GSReplayChunk` (32 bytes) survives /OPT:REF as in the original.
* **Not explained:** the original emits ReadChunk right after Open (0x1000b740), ours in the end phase after the
  writer/converter code (the last in-place function of the TU).  That would follow if the writer, converter and
  page-record code (0x1000b840-) were a separate object; nothing else seen attests a split (the .rdata order is
  contiguous either way).
* **Client.cpp** (Receive/Disconnect before `~SClientMsg`, in place): the same rule needs `??_GSClientMsg`'s IL before
  Receive and `~SClientMsg` entered first by the DFS, but `~CClient` (IL after `~SClientMsg`) calls Disconnect directly,
  which reaches `??_G` first.  Open: it requires `~CClient` to have its IL before `~SClientMsg` (then deferred).


## Measured gaps of the model on sh3commands InOutCmd and MisConsole (2026-11-10 fourth sweep; not modelled)

* **A vftable-only virtual of a runtime class whose only vftable user is deferred is compiled late.**  In MenuCmd, SoundCmd and
  VoiceCmd the DECLARE_INOUTCMD_CLASS member `CreateInstance` (inlines the handler's ctor) is the first vftable user of the
  handler class.  The real compile emits it after the handler's `??_G` in every variant tried (PCH, out-of-line ctor/IsKindOf,
  deferred operators), while `clemit explain` places it in place and `??_G` at the class.  sh3.exe has VoiceCmd/MenuCmd's
  CreateInstance before their `??_G` and SoundCmd's `??_G` first, then CreateInstance, then Update.  Solved in the fifth sweep
  (section "InOutCmd and MisSelection" below); the measurements are in sh3commands/TU_MAP.md.
* **An inherited vftable-only virtual (IInit::vf01 in MisConsole) is emitted with the first *compiled* vftable user**, and an
  in-class ctor or dtor that only a dynamic initializer / atexit thunk uses is compiled at the class end of its header.  Defining
  both out of class (`inline`) at sh3.exe's position moves vf01 there (Mission/TU_MAP.md "2026-11-10 fourth sweep").

## InOutCmd and MisSelection: who emits the vftable, and second-sweep `??_G` (2026-11-10 fifth sweep; solves the two gaps above)

Measured on the real compiles (scratch project copies, object COMDAT order against the progress addresses); applied in
sh3commands MenuCmd/SoundCmd/VoiceCmd/CameraCmd and Mission MisSelection (all five now pass fullcheck).
* **The first compiled *user-written* function that references X's vftable emits it**: the vftable-only virtuals follow
  it, and `??_GX` is compiled on demand right after it when its callees are done. An implicitly generated function (an
  implicit ctor of X from `new X`) does not trigger `??_G` (SoundSM: the action classes' `??_G` follow the register ctor,
  not their implicit ctors). An in-class user-declared ctor is compiled as a standalone COMDAT at its *first use* and
  counts (SoundSM's `??0CUboatStateAction` emits `??_GCUboatStateAction` ahead of the register ctor that uses it).
* **If `??_GX` is not ready at that point it is deferred at its class position** (before the runtime class's
  CreateInstance, so it heads the end phase), whatever the first vftable user's position. It moves behind later deferred
  functions only by **waiting for something compiled in end sweep 1 after its own list position**: it is then compiled in
  sweep 2. VoiceCmd: `~VoiceCmd` (the first user of the implicit `~InOutCmd`, so deferred) is compiled in sweep 1 after
  CreateInstance, `??_GVoiceCmd` in sweep 2. MisSelection: `~SelTarget` defined right after the ctor and *before*
  `Selection_OnTargetDeleted`, which it calls (so deferred, list position early): sweep 1 skips `??_GSelTarget`, compiles
  `~SelTarget`, AddObjectTree, Update, GetWorldPos; sweep 2 gives `??_GSelTarget`, Set, SelectPart (both defined before
  the functions they call, so they also fail in sweep 1). sh3.exe's `??_GSelTarget` between GetWorldPos and Set is exactly
  this.
* **An implicit base destructor or an implicit interface constructor defers its first user** (rule above): which of the
  handler's ctor/dtor comes first in the .cpp decides which one is deferred, and that decides who emits the vftable.
  VoiceCmd's ctor is compiled in place after Init only with a user-declared `IVoiceCommandSink() {}`.
* **A deferred inline member defined between a class and its runtime-class macro** has its IL between `??_GX` and
  CreateInstance (CameraCmd SelectTarget; SoundCmd Update, defined after the macro, follows CreateInstance).
* **A function placed before the function it calls is deferred with an early list position** (MenuCmd HandleCommand before
  OpenPage): the cheapest natural way to move a function into the end phase at a chosen rank.
* clemit's model does not reproduce these TUs (see the fourth-sweep note above); none of this is modelled there yet.

## In-class ctors used only by an end-phase function compile at the TU end; a PCH alone defers nothing (2026-11-10 sixth sweep; measured, not modelled)

Probes: scratch variant compiles of Menu SoundSM.cpp / SaveMsgs.cpp with marker functions (in place, end of file, and deferred
by a call to a later function); details in Menu/TU_MAP.md "sixth sweep".
* The in-class user-declared ctor of a class whose only user is a deferred function (SoundSM's register ctor, deferred by the
  implicit action ctors it generates) is compiled **in place at the end of the TU**, after an end-of-file function and before
  every end-phase function; the class's `??_G` follows it there. `??_G` can only move into the end phase behind the user if
  the standalone ctor is itself deferred behind it, or if `??_G` waits for something compiled in end sweep 1 after it.
* An implicit `??4X` whose base `??4` is implicit too is deferred (it waits for the base's, generated after it), and so is its
  first user (SoundSM: IsBaseFar in sweep 2 behind `??4CEarthCoords` and the register ctor).
* A /Yu PCH holding the TU's engine headers (Kernel.h, IMessageNet.h) leaves source functions that use none of its inlines in
  place; template members still follow all of them. An explicit instantiation does not move template members forward either.

## Callee after caller in sh3.exe's stream helpers; template members after the TU text (2026-11-10, netpg2 pass; open)

* **Probes** (scratch, removed): every form of a TU-defined callee is compiled before its caller under /O2 /Ob1. This covers
  noinline in-class, `noinline inline` out of class, plain definitions after the caller, a class template, and a callee
  reached only through a forceinline wrapper.
* **sh3.exe does it the other way round** in NetSettings (CNetText::Serialize 0x4093c0, then ReadInt, SerializeBytes,
  WriteByte, ReadByte; CNetSettings::Serialize 0x409590, then the WriteString/ReadString it calls) and NetSession (Serialize
  0x4836d0, then WriteShort/ReadShort). That is the lazy first-use emission c2 shows without /Og, but these functions match
  with /Og. The mechanism is not known.
* **Template members**: GetCreator/GetName of `TObjectCreator<CGameSettingsMessage>` come right after CListBinder's ctor in
  sh3.exe's non-PCH NetSession. In our compile they come after all TU text whatever is moved: the s_creator definition, volume
  pins, explicit specialisations, direct or `&` references (helper hS, PageNetSync, measured the same).
* **Adjustor thunks** (`??_E..W..`) come right after the ctor that emits their vftable in sh3.exe (NetSync 0x4857e0,
  NetSession 0x4826f0). In ours they come in the TU-end block.
* **Volume (helper hS, NetSync under /Yu)**: the PCH-inline position moves both ways with IL volume. With extra volume, PCH
  items come before template members or between them.

## Template members: IL in in-class declaration order (2026-11-10 seventh sweep; measured)

The members of a class template instance get their IL at the TU end in the order they are *declared in the class*, not in
vftable slot order or call order. TObjectCreator (IMessageNet.h) declares GetType, GetName, CreateObject, vf03, GetCreator;
ours emits them in that order, sh3.exe and EnvSim.act emit GetCreator before GetName everywhere. Swapping the two declarations
(GetCreator is the derived template's own new virtual, so its slot stays 5) gives the original pairs; a direct call
`Register(GetCreator())` in the ctor does not (the ctor waits, the members keep declaration order). Opt-in
`MSGNET_CREATOR_GETCREATOR_FIRST`; SaveMsgs, MisNet, MisContacts. Open: sh3.exe also has the creators in front of every source
function of these TUs.

## Creator members at the head of the original: not an early vftable (2026-11-12, tc9 pass; measured, open)

Explicit specialisations of TObjectCreator's ctor + GetCreator + GetName before the s_creator definition put GetCreator/GetName
at the head of the object (sh3.exe's .text order in GameInfoSensor and SaveMsgs); any one of them alone, explicit instantiation
of the class or of the members, does not move them. But the specialised ctor emits the creator vftable first, and sh3.exe's
.rdata has the creator vftables after the other classes' (SaveMsgs 0x526b68.., GameInfoSensor 0x52ff70), and GetCreator/GetName
have no reference but their vftable slots: the original compiled them at the head without emitting the vftable there. The same
split shows in KeyCmd (KeyCmdClass's GetClassID/IsKindOf at the head, its name literal after LoadConfig's literals: our
standalone `??0KeyCmdClass` is not in the original). Rule still unknown; codegen-recipes item 106. Probe tool:
re/experiments/tieclass/ordprobe.py (COMDAT order of TU copies with edits; heap-order ties differ from the in-place compile).

## Direct references, not the vftable, put an inline at its IL position (2026-11-12, vftorder pass; measured, solves the tc9 split)

Probes: `re/experiments/vftorder/` (`vprobe.py` compiles synthetic `*.cpp` and prints the .text, .rdata and .data COMDAT
order; `rprobe.py` is ordprobe.py plus the object's vftable and literal order, each vftable mapped to its sh3.exe address by
its bound slots; `gen_*.py` write the synthetic cases; `spec_*.py` are the real-TU variants). /O2 /Ob1 /MD. Recipe:
codegen-recipes item 107.
* **c2 compiles an inline function (in-class member, out-of-class `inline`, explicit specialisation) at its IL position
  only if some function or initializer of the TU references it directly.** A reference from anywhere counts: an earlier or a
  later function, a dynamic initializer, a call through a named object (`g_obj.f()` is devirtualised by c1xx), even one that
  is inlined away (n4_*: `const char *g = A::s_creator.GetName();`, or a dead `A::s_creator.GetName();` statement in a later
  function). A reference from an inline that is itself never compiled (unused, or an unreferenced in-class member) does not.
* **An inline referenced only by vftable slots is compiled on demand right after the first compiled function that references
  the vftable**, also when that function is deferred: the members then follow it into the end phase (n3_defer_both,
  n3_defer_plain_head). So a vftable-only member never precedes its vftable in the object; the .rdata vftable position and
  the vftable-only members always move together.
* So "members at the class position, vftable later" in sh3.exe means the members were **not** vftable-only: something
  referenced them directly, and the vftable was emitted later by its first compiled user (n4_ref_*: GetName at its class, its
  literal first in .rdata, `??_7CR` after the vftables of the later classes).
* **Template members** get their IL at the TU end (ordinary instances), so a direct reference sends them there; no directive,
  explicit instantiation, sizeof, local or `new` of the instance, `#pragma` (optimize, code_seg, inline_depth, auto_inline,
  intrinsic, init_seg, data_seg), dllimport or dllexport moves them (p_*, d_*). An **explicit specialisation** has its IL at its
  definition: with a direct reference it is compiled there (s_plain_call, s_inline_call, s_inline_vcall), without one it
  follows the vftable (s_plain, s_inline; also a non-`inline` specialisation). The template ctor (or any other vftable user)
  then still emits the vftable where it is compiled.
* **Ruled out as the split's cause** (synthetic, n2_*/n3_*/nv_*): a ctor or dtor declared in class and defined late (`inline`
  or plain, at the TU end or mid-TU), an implicit ctor or dtor, a static object defined late, a deferred first vftable user
  (the members follow it), `__declspec(novtable)` (no vftable and no members at all), a pure-virtual dllimport base (all probes
  have one); cl has no key function (an out-of-line virtual is an ordinary function at its definition).
* **Literals follow the first compiled user.** A static `GetStaticName()` that the specialised GetName calls is compiled at its
  own class (it is directly referenced), so its literal moves ahead of everything; a GetName that returns the literal itself
  emits it at GetName. sh3.exe has the name after the head classes' vftables in GameInfoSensor, NetSession and NetSync: the
  literal-returning form.
* **Runtime-class name literals (KeyCmd, GameInfoSensor):** an in-class ctor `XClass() : sRuntimeClass("XName", ..)` is compiled
  standalone at the global's definition and emits the class vftable and the name together (rc_inclass/inline_before/forceinline).
  A ctor that takes the name, `XClass(char *name) : sRuntimeClass(name, ..)` with `XClass g_X("XName");`, keeps the standalone
  ctor (vftable and vftable-only members at the head) and moves the name literal to the dynamic initializer, after every TU
  literal (rc_param): sh3.exe's KeyCmd ("KeyCmd" 0x532b14 after LoadConfig's literals) and GameInfoSensor ("GameInfoTorpedo"
  0x52ffd4 after the header's `__FILE__`). A user-declared `~XClass() {}` with the ctor defined after the global gives the same
  .rdata (rc_inline_after_dtor) but adds a `??_G` that sh3.exe does not have (its slot 0 is a shared ICF copy, 0x513a60).
* **Measured on the real TUs** (rprobe, copies): with `GetCreator`/`GetName` specialised and directly referenced the creator pairs
  sit where sh3.exe has them and the creator vftables stay late. SaveMsgs 8 -> 5 breaks (the three head pairs; the names come
  first in .rdata as in sh3.exe, 0x52699c); GameInfoSensor head `GetClassID, GetClassID, GetCreator, GetName, Init` (with the
  name-taking runtime-class ctors and the literal GetName the .rdata is sh3.exe's up to the creator vftable vs the header
  `__FILE__`, which follows the `??_G TObjectCreator` break); MisNet 46 -> 33 (all 15 pairs at 0x4c48d0-0x4c4aa0); NetSession
  9 -> 7 and NetSync 9 -> 8 with the specialisations placed where sh3.exe has the pair (after CListBinder's ctor, after Clear);
  KeyCmd .rdata as sh3.exe's with the name-taking ctor (its 4 .text breaks are another mechanism). Every emitted function is
  byte-identical to the base compile (SaveMsgs 102/102; GameInfoSensor/KeyCmd differ only in `__LINE__` of the shifted copy).
* **Open:** the source form sh3.exe used for the direct reference is not known (no reference survives in the image: it was
  inlined or in a function /OPT:REF dropped). The .rdata order of template vftables in SaveMsgs and MisNet (sh3.exe: all
  TSaveMsg/TMisNetMsg, then all creators, then all TSaveNetMsg/TNetMessage; ours alternates base and creator per message,
  because the in-class `static TObjectCreator<..> s_creator;` instantiates the creator right after the base, io_static_member)
  is not explained. SaveMsgs' TSaveMsg thunk order (sh3.exe E, D, C) is E, D, C in both the base and the new probe copy; the
  in-place compile (C, E, D, item 106) was not re-measured (heap tie).

## Late-chain depth orders the end phase; class `operator delete` defers `??_G` (2026-11-12, ord10 pass; GameInfoSensor applied)

* An end-phase function whose late chain is k levels deep comes out in end sweep k; inside a sweep the order is fixed (a list order
  no direct or dead reference changed: in GameInfoSensor CreateObject and CreateInstance T always precede `??_G MS` in a shared
  sweep), so functions sh3.exe emits later get a deeper chain.
* `??_G` of a class with its own `operator delete` waits for that operator's late chain (GameInfoSensor's CGameInfoTorpedo, KeyCmd);
  the global `operator delete`'s definition point does not matter.
* An explicit specialisation of a class template's `operator delete` takes that instance's `??_G` out of the template block at the
  TU end (GameInfoSensor: `??_G TObjectCreator` heads the block after MS Action as in sh3.exe); specialising `CreateObject` (same
  body, the header's literal file/line) re-sorts it after the class `??_G`s.
* Recipe and measurements (GameInfoSensor fullcheck OK; KeyCmd 4 -> 1 in probes, `~KeyCmd` stays after `??_G`; SaveMsgs 2 in place,
  one of them the TSaveMsg thunk heap tie): codegen-recipes item 108.

## Dead references without a caller; adjustor thunks follow an end-phase vftable user; byte-identical thunks bind in annotation order (2026-11-12, ord11 pass; KeyCmd and SaveMsgs applied)

* **A caller waits for a deferred callee it references.** A dead direct reference (`if (0) ((X *)0)->X::~X();`) makes the inline
  directly referenced (compiled at its IL position, or in end sweep k with a k-level late call), but the function holding the reference
  is then compiled after it (KeyCmd: LoadConfig behind `~KeyCmd`). Put such a reference in an **unreferenced plain function** at the TU
  end (an extra COMDAT /OPT:REF drops): no caller moves. KeyCmd: `~KeyCmd` (3-level chain) between CreateInstance and `??_G`.
* **Adjustor thunks** (`??_EX@@W..`) of a non-template class are emitted after the last TU function (the TU-text end), whether the
  first vftable user is in place or not; when the first vftable user is itself an end-phase function, the thunk follows it right away
  (synthetic th1-th8, scratch: `~P` deferred by a late call gives `~P, ??_E P W7, ??_G P, ??0P`). sh3.exe's NetSync has both thunks right
  after their users (CreateObject 0x485660 -> 0x4856a0; the page ctor 0x485730 -> 0x4857e0), so those users were end-phase there.
  A TU-specific PCH (/Yc of `<math.h>` + PageNetSync_ext.h, the TU's own first includes; /Yu for the TU) reproduces that (probe 9 -> 5
  breaks with the class + s_creator after Clear): the PCH inlines get their IL at the TU end, the functions using them are deferred and
  the thunks follow their users; the SH3 Pages PCH itself clashes with the TU's PagesH_ext.h family.
* **The default ctors emit the vftables too**: in SaveMsgs the inline default ctors (defined after the bool ctors) are compiled before
  the late bool ctors and emit the CSave vftables and `??_E` thunks early; giving them the same late depth keeps ctor, `??_E`, `??_G`
  together per message.
* **sh3match binds byte-identical generated functions in annotation-line order**: the three TSaveMsg thunks differ only in the target
  of their jmp (each class's `??_E`, not bound), so sh3match gives the first emitted thunk to the first annotation line. The annotation
  order must be the emission order (read the jmp targets in sh3.exe: 0x495610 -> 0x4958c0 = TSaveMsg<0x1eb4>), or the report (and
  fullcheck, which takes the report's bindings) shows a break even when the emission order is right.
* **Pointer-ordered thunk ties in place**: SaveMsgs' three TSaveMsg thunks follow the compiler heap: chain-name lengths, a long macro
  body and up to ~160 unused declarations leave them E, C, D; sh3.exe's E, D, C appears only in narrow windows of extra unused
  declarations (168-175 as 16-17 x a 10-declaration macro + literal ones; 177-184 literal). The tie is the same for sh3match's work-dir
  object and other `/Fo` paths (cltmp fixes TMP's length); probe copies at another path give other orders, so scan in place
  (re/experiments/vftorder/mk_sm2.py `mpad`/`pad`). Recipe: codegen-recipes item 109.

## A TU's own PCH, declare-only header opt-ins, definition point inside a sweep, ICF twins (2026-11-12, ord12 pass; NetSync and NetSession applied)

* **TU-specific PCH (PageNetSync).** /Yc of the TU's own first includes (`<math.h>` + PageNetSync_ext.h, build.json `tu_options` "pch",
  source Pages/PageNetSync_pch.cpp) makes every user of those headers' inlines end-phase; the adjustor thunks then follow their vftables'
  first users (ord11 rule) and land where sh3.exe has them. Function bytes are unchanged; only unreferenced header COMDATs disappear.
* **Declare-only opt-ins.** A shared header can let one TU own a member's definition point: `#ifndef X / #define X(body) body / #endif`
  in the header and `X({ ... })` after the declarator; the TU (here its PCH source) defines `X(body)` as `;` and writes the same body
  `inline` where sh3.exe emits it. Other includers preprocess to the same tokens (full sh3recheck: no change anywhere else, including the
  heap-tied SaveMsgs thunks; MisNet's pointer-ordered thunk batch did move).
* **Inside an end sweep the IL position orders**: a 2-level callee defined before the page ctor (line 90) comes between `??_G` creator and
  `??_G` page; defined after it (lines 102-233) it comes after `??_G` page; 1 level: before both.
* **An out-of-class vftable-only inline defined after its vftable was emitted is never compiled** (undefined external) unless something
  references it directly; with a dead direct reference it compiles at its definition.
* **ICF twins name the emitted copy.** sh3.exe's CGameSettingsMessage and TNetSessSend share the thunk 0x482f00 and `??_G` 0x4832b0: the
  two classes' deleting destructors were byte-identical (an implicit CGameSettingsMessage dtor; a user-declared `{}` dtor stores its
  vptrs) and the surviving thunk sits where CGameSettingsMessage's own thunk is emitted (after CGameSettingsMessage(bool)).
* Recipe: codegen-recipes item 110.

## A mid-TU block of inline virtuals: the PCH release point, direct references from constructors, inline destructors (2026-11-15, fableA9 pass; MenuMovie applied)

Probes: scratch copies of SH3 Pages/MenuMovie.cpp compiled with per-variant PCHs (COMDAT order against the report addresses, every
function compared with the unedited compile); applied in MenuMovie.cpp / MenuMovie.h / MenuMovie_inl.h, SH3/build.json `tu_options`.
sh3.exe's order: ResetMenuCursor, four `GetClassID` in header order, the in-place functions up to VecScale, a block of inline virtuals
(MenuStaticBmp's four, then CloneItem / IsKindOf / `??_G` of three classes), Load, the progress bar's members with `IsKindOf` / `??_G`
behind the constructor and the destructor behind `??_G`, Layout, DrawPage, `??_GCMenuAnimScroll`, its Draw, `CMenuProgressBar::CloneItem`,
CMenuTextImg's Draw / Action. Read with the rules above it is: in-place functions, the PCH leaves at the TU end, two end sweeps.

* **A virtual called in its own class's constructor is a direct reference.** `MenuItem(parent, name ? name : s_MenuTypeNames[GetClassID() -
  MCID_ITEM], id)` is devirtualised by c1xx, so `GetClassID` is compiled at its class (rule "Direct references ... put an inline at its
  IL position"), all four classes' copies together in header order and in front of every constructor. The code of the constructors is
  unchanged (the call folds to the constant). A function sh3.exe has in front of that group was defined in front of the class
  definitions (MenuMovie: ResetMenuCursor in front of `#include "MenuMovie.h"`, FITTED).
* **The release point of the PCH inlines is keyed to the inline functions the PCH defines in front of them.** With the TU's ext header
  alone in the PCH (PagesC_ext.h), c1xx releases the PCH inlines one or two at a time between the TU's functions (operator new behind
  the second constructor, operator delete behind the next function, SetVec3 and CMenuFontList::GetFont among the log helpers,
  `~MenuStaticBmp` with MenuStaticBmp's virtuals behind Load), and moving two TU functions earlier moves every later release two
  functions earlier: the release counter runs on TU function volume. `<math.h>` in front of the ext header delays the first release by 11 functions; `<math.h>` + `<string>` (or more)
  in front puts every leaf behind the TU's last function. The same headers behind the ext header change nothing. Larger TU-side
  volume in front of the first function (the Pages StdAfx.h, then PagesC_ext.h in the TU) releases every leaf first.
* **With the leaves at the TU end, every user of a PCH inline is end-phase**, and the vftable-only virtuals of classes whose constructor
  was compiled in place head the end phase in class order, each class in declaration order (`CloneItem`, `IsKindOf`, `??_G` here: the
  header declares CloneItem first, as menucontrols.h does). `IsKindOf` waits only if it goes through an inline of the PCH
  (`MenuItem::IsKindOf(id)`, not the written-out `id == MCID_ITEM || sRefTarget::IsKindOf(id)`: same code). A class whose constructor
  is itself end-phase (the progress bar: `~MenuStaticBmp` is a PCH leaf, `new char[n]` / `delete[]` are PCH inlines) gets its virtuals on
  demand behind the constructor.
* **`inline X::~X()` defined in front of the constructor**: `??_GX` is compiled on demand behind the constructor and *calls* the
  destructor, which follows `??_G` (sh3.exe 0x44a130 `??_G`, 0x44a150 `~CMenuProgressBar`). Defined behind the constructor both go to
  the end of the object; a plain out-of-line destructor makes `??_G` wait for it (last).
* **`inline X::~X() {}` defined late, in front of a deferred member**: `??_GX` leaves the head group and takes the destructor's list
  position (sh3.exe: `??_GCMenuAnimScroll` 0x44ab60 right in front of `CMenuAnimScroll::Draw`, behind DrawPage), still with the
  destructor inlined.
* **Second sweep.** A member defined in front of the members it calls (CMenuTextImg's Draw / Action in front of Layout / DrawPage, which
  wait for BuildLogText defined behind them) fails in sweep 1 and comes out in sweep 2, behind a vftable-only `CloneItem` that waited
  for a copy constructor compiled later in sweep 1.
* A `static inline` helper of the TU is emitted as a local COMDAT that fullcheck has to count (it cannot know /OPT:REF drops it); a
  plain `inline` is an external COMDAT without an address and is skipped (MenuMovie's FindPage: 27 bytes, the whole span error).
* Result: MenuMovie.obj in sh3.exe's order (0 breaks, 53/53 MATCH, object span 0x448d50-0x44aee8 for the member's 0x44aef0), every
  function byte-identical to the non-PCH compile. Recipe: codegen-recipes item 172.

## Reading an end phase back: menubase.cpp; a function template defers its users; cross-TU heap ties of a shared header (2026-11-15, fableB8)

sh3.exe's menubase.obj (0x4caf10-0x4ccd10): in place up to `MenuTimerController::Reset` 0x4cc210, then `??_GMenuTexName`, Ease,
SetBitmap (`__LINE__` 92-137, i.e. defined second), Free, MenuItem::Action, SetAnimation (`__LINE__` 531), `??_GMenuMoveController`,
the MenuItem ctor (`__LINE__` 275), GetClassID, IsKindOf, the copy ctor, the destructor, `??_GMenuItem`. parB4 read this as five
sweeps over a list with Ease / Free / Action at the end of the file and needed a stack of dead references. It is **two sweeps over
a list in definition order**; the method (probes: copies of the tree under the scratch dir, sh3match rebound to them):
* Write the tail as the shortest sequence of runs that are ascending in *possible* definition order. The functions without a
  `__LINE__` (here Ease, Free, Action) are free; the fixed ones (SetBitmap 92, ctor 275, SetAnimation 531) give the breaks. One
  break is forced (SetAnimation in front of the ctor), so two sweeps: {Ease, SetBitmap, Free, Action, SetAnimation, `??_G` of the
  move controller} and {ctor, copy ctor, dtor, `??_GMenuItem`}. Hence Ease is defined in front of SetBitmap, Free and Action
  between SetBitmap and SetAnimation.
* **An in-class member that is never emitted is still a node of the deferred list, at its class.** `~MenuMaterials() { Free(); }`
  stands early in the list and waits for Free. With Free in place (our old source) it is ready in sweep 1 and the MenuItem ctors /
  dtor (unwind edge to `~MenuMaterials`) follow at once; with Free itself deferred it is passed over in sweep 1, compiled first
  in sweep 2, and the ctors / dtor come out in sweep 2 wherever they are defined. No reference from the ctor to a sweep-1
  function is needed.
* **`??_GX` of a class defined in the .cpp gets its IL at that class.** MenuMoveController is private to menubase.cpp (the header
  declares only `CreateMoveController`, which returns the base type): its `??_G` (implicit destructor: deferred) stands behind
  SetAnimation in the list. With the class in the header it stands in front of every function and comes out right behind
  `??_GMenuTexName`.
* **An ordinary out-of-line destructor puts `??_GX` right behind itself, in place.** `MenuTexName::~MenuTexName()` defined behind
  the last in-place function: `??_GMenuTexName` follows it; the destructor's own COMDAT is in the object, inlined into `??_G`
  and dropped by /OPT:REF. (The in-class body put `??_G` at the class, in front of everything.)
* **What defers a function without a visible callee: a function template, or an inline defined behind its user.** A template
  instance has its IL at the end of the TU, so `ClampMin(k, 0)` in Ease and `SafeDelete(m_anim[which])` in SetAnimation defer
  both; `MenuMaterials::ReleaseMat`, an inline member defined behind SetBitmap and Free, defers those two. Each one alone is
  needed (measured by taking them out one at a time: the function goes back in place). The same helper usually shows in the
  code: `~MenuItem`'s `while (m_children) if (m_children) delete m_children;` is `while (m_children) SafeDelete(m_children);`.
* Not it (measured): a virtual call to a later member (`SetUV` from SetBitmap is a vftable call, no edge), `delete p` of a class
  with a virtual destructor against an `operator delete` defined at the end of the TU (no edge: SetAnimation stays in place),
  `KERNEL_DEFER_OPERATORS` (defers the `??_G`s only, and puts both at the head).
* **Compiling a function in another place changes its ties.** SetBitmap's frame has two 4-byte candidates of weight 2 (`mats`
  and a temp); c2frame shows the temp `#598` in front of `_mats` in the candidate list in one build and behind it in another
  with SetBitmap's text unchanged and the temp number unchanged: the order follows what c2 compiled before (template instances,
  `??_G`, Ease). With the order above it is sh3.exe's; parB4's "frame swaps in the end phase" was this.
* **A shared header's token stream is part of other TUs' heap ties.** The plain header (MenuMoveController removed, destructor
  declared only, `ReleaseMat` declared) changes no function of menubase's own library, but under the Pages PCH it flips
  `CPageVideosettings::Message` (4 bytes, the same kind of frame tie) and moves the PCH inline `MenuStr` in front of
  PagePatrolHist's FillPatrolList (an order break in a full member) and the adjustor thunks of PageBarracks / PageTorpedo; 32
  combinations of the header changes (two classes in or out, destructor in class or declared, 0-3 templates, the member
  declaration) each break at least one of the four. Removing ~10 lines of class body moves the "PCH volume" (above: "the
  PCH-inline position moves both ways with IL volume"). The header therefore keeps its tokens for everybody else:
  `#ifdef MENUBASE_CPP` chooses `MENUBASE_BODY(body)` (`;` or the body) and `MENUBASE_OWN(decl)` (the declaration or nothing),
  and `#ifndef MENUBASE_CPP` / `#endif` stand on two lines that were blank. Probe over all 160 TUs against a baseline tree:
  no status, order or section-list change outside menubase.obj.
* fullcheck counts a `static inline` helper's local COMDAT (fableA9's note above): ClearVec3 / AddVec3 are plain `inline` now
  (0x2f bytes of span).
* Result: menubase.cpp 43/43 in sh3.exe's order, fullcheck `G.menubase_menubase` OK. Recipe: codegen-recipes item 174.

## The PCH release point is a merge by function count; a /Yu object has no selectany data of its PCH (2026-11-15, fableL3; PageComMain applied)

Probes: scratch copies of SH3 Pages/PageComMain.cpp with per-variant PCH headers (about 60 compiles; every code COMDAT compared with
the unedited object, emission order against the report addresses, the object's import symbols against sh3.exe's import table).

* **What "the release point" (fableA9) is.** The PCH inlines a /Yu TU needs get their IL in PCH definition order, **merged into the
  TU's own functions by a count of function definitions**: a PCH inline is written once the TU side has seen as many function
  bodies as the PCH defines in front of it (less a constant). Measured with dummies between the TU's functions:
  * what counts on the TU side: every function body the front end parses, used or not: `inline` and `static inline` functions,
    in-class member functions (one each), and the TU's own functions (a constructor counted 8 here, an ordinary member 4: the
    compiler-generated functions and the header inlines they instantiate count too). Declarations, typedefs, enums, structs
    without member functions, variables, the size of a body, locals and template *definitions* do not;
  * what counts on the PCH side: function bodies in front of the inline, in include order. One header in front of the first
    PCH header shifts every release by its function count (`<math.h>` a little, `<utility>` more, `<algorithm>` more, `<string>`
    so much that nothing is released before the TU ends);
  * so "TU-side volume in front of the first function releases every leaf first", "`<math.h>` in front delays the first release"
    and "moving two TU functions moves every later release" (fableA9) are one rule, and an original order in which PCH leaves
    alternate with the TU's first functions (sh3.exe PageComMain: three code-page thunks, constructor, `AtlThrow`, ResetAlpha,
    two string-resource helpers, DecodeField) says how many function bodies stood between those functions: there a header
    included behind the second function.
* **Selectany data.** A header's `__declspec(selectany)` object with a constructor or an address table (`_AtlWinModule` in
  atlbase.h, `_strthunks` in cstringt.h, 2026-11-15 fableL2) is emitted by a plain compile and by the /Yc object with its
  initializer, destructor and everything they reach, **and not at all by a /Yu object** unless the TU's code names it
  (`g_pfnGetThreadACP` is emitted: `_AtlGetConversionACP` reads it). The 16 KERNEL32 / USER32 imports PageComMain.obj referenced
  through them were the difference between a PCH user and a plain compile, visible in the import table.
* **The import symbols of a /Yu object come in another order** (PCH-declared names are numbered when first used by emitted
  code): PageComMain.obj's MSVCR71 / KERNEL32 references are sh3.exe's first-reference order (`memmove, _strnicmp, _strlwr,
  strtol, free, malloc`; `InterlockedExchange .. FindResourceExA, WideCharToMultiByte`) only as a /Yu object. This is a second,
  independent way to tell whether an original object was a PCH user (the first: `??_G` in the middle of the TU).
* **A class template instantiated in the PCH** (a non-template member's type: atlrx.h's `CAtlArray<void*>` member) gives its
  member functions PCH-inline IL positions, behind those of a class the TU instantiates (`CAtlArray<INSTRUCTION>`): sh3.exe's
  `GrowBuffer` pair 0x488b30 / 0x488bf0 has that order, so atlrx.h was in the PCH too.
* Result: PageComMain.obj in sh3.exe's order (55/55, 0 breaks) from `<utility>`, atlbase.h, atlstr.h, atlrx.h, Kernel.h,
  FileManager.h precompiled and Game.h / the page's header on the TU side, the ext headers behind ResetAlpha; the three ATL
  includes between the functions, the `CAutoVectorPtr<void*>::Free` specialisation, the explicit `GrowBuffer` instantiation and
  the deferred EngOperators.h are gone. What stays FITTED: which headers stand around ATL, and RandomUnitL / LoadSave as before.

## RadioReports.obj read as a /Yu object: one item per function, lumps, template members requested by the PCH (2026-11-16, fableL5; measured, not applied)

Probes: copies of Menu/RadioReports.cpp with per-variant PCH headers (about 30 compiles, scratch `op.py`: the copy's COMDAT
order against the report addresses, every code COMDAT compared with the unedited compile; no variant changed a function's
bytes). sh3.exe's order: the CRadioReports constructor 0x490810, **`TVector<sUnitContact*>::TVector()` 0x490820**, the four
plain helpers (IsAngleOutside .. IsSeaUnitClass), one contiguous group **G** = CTypeID's GetTypeID / IsType / Load,
CEarthCoords' GetTypeID / IsType, `CEarthCoords::AngleTo` 0x4909c0, the scalar deleting destructor 0x4909f0; then every
function in source order with **`resize` 0x491f00** between FormatContactReport and AddContact and **`push_back` 0x492a00**
between PlayCrewSound and SendContactReport. Our plain compile has G's classes at the head (their header position), the
four helpers behind them and the three TVector members in the template block at the end: 3 breaks.

* **G is one on-demand group and `AngleTo` is part of it: an in-class inline of the client view.** With `AngleTo` defined
  in class (SimData.h's client view of CEarthCoords, as the DLL's own header has it at line 384) the compile emits exactly
  sh3.exe's run `??0CTypeID`, GetTypeID, IsType, Load, Save, `~CTypeID`, `??_GCTypeID`, `??0CEarthCoords`, GetTypeID,
  IsType, `~CEarthCoords`, AngleTo, `??_GCEarthCoords` (the dead members are dropped by the linker; 0x4909f0 is then
  `??_GCEarthCoords`, the twin `??_GCTypeID` folds into it). Our out-of-line `CEarthCoords::AngleTo` in RadioReports.cpp
  is a stand-in for that header inline (math.h must then stand in front of SimData.h: the body calls `atan2`). BearingTo
  inlines it (/Ob2); the callers in CrewAI (0x4c0b6e ..) take RadioReports.obj's COMDAT.
* **A template member that a PCH inline requested is released like a PCH inline; one the TU alone needs stays in the
  template block at the end.** With `struct L { TVector<sUnitContact*> v; L() {} }` and an inline that calls `push_back` in
  the precompiled header, the constructor, destructor, `size` and `resize` leave the end block and come out between the
  TU's functions, `push_back` (inlined into the PCH inline, so never requested there) stays at the end in front of its
  user: sh3.exe's `PlayCrewSound, push_back, SendContactReport` tail and its `resize` in the middle are that picture. A
  Mission header with the contact list as a class member and an inline `Add` was in the PCH.
* **The released items form one list: the PCH's inlines in definition order, then the template members the PCH requested**
  (wherever the requesting inline stands in the PCH: in front of Kernel.h, behind SimData.h, the same order). Once the
  release has started **one item leaves per TU function** (`GetTypeID, f, IsType, f, ..`: dead items take a slot too);
  everything whose key the count has passed leaves at once when the TU side jumps (a header with inline bodies included
  on the TU side: `<math.h>` behind the PCH include released the six operator / fabs leaves and CTypeID's group in front
  of the first function). `<string.h>`, `<stdlib.h>`, `<stdio.h>`, GameShared.h, MenuStub.h count nothing (no bodies).
  With `<math.h>` inside the PCH nothing is released before the 10th function and the classes' group only at the TU end.
* **What is not reproduced:** sh3.exe has the TVector constructor *in front of* G (after one function) and `resize` twenty
  functions behind G; in every probe the list order is G, constructor, destructor, size, resize. A contiguous G in the
  middle of the TU needs a count jump there (a header with bodies included behind IsSeaUnitClass, as PageComMain has one
  behind its second function) or the classes' header itself included at that point; neither was tried. Open: what puts a
  PCH-requested template member in front of the PCH's own inline classes.

## Local `??_G` of dllimport classes under /Yu (SunHalo applied); scene.obj's head read from `.rdata`; an implicit-dtor `??_G` has its IL at the TU end (2026-11-17, fableL6)

Probes: scratch copies of game/SunHalo.cpp, scene.cpp, font.cpp with per-variant headers and PCHs (about 70 compiles; every
code COMDAT compared with the unedited object), synthetic TUs with the game project's flags.

* **A client that news a dllimport class with a virtual destructor emits a local vftable `??_S` and a local `??_G`**
  (SunHalo: sMaterial, sOcclusionQuery). In a plain compile both `??_G` follow the function that holds the `new`
  (the first user of `??_S`), whatever `delete` does (a `delete p` alone emits neither).
* **Under /Yu, a local `??_G` that the PCH itself requested is a PCH item behind `operator delete`.** The PCH requests it
  when a header inline news the class or the class's constructor has an in-class body (Kernel.h's noinline sMaterial
  constructor does). With the PCH's leaves released by the function count (fableL3), `operator delete` comes out behind
  the TU's second function and those `??_G` right behind it: sh3.exe's `ctor 0x5037f0, ~CSunHalo 0x5038f0,
  ??_GsOcclusionQuery 0x503920, Render`. A local `??_G` only the TU requested is not a PCH item: it waits for
  `operator delete` and comes out in the end phase (not moved by any TU-side count: 5 .. 1500 dummies). A plain compile
  with `operator delete` defined behind the destructor gives the end phase as well.
* **Applied (SunHalo.obj, fullcheck OK, 12/12 byte-identical):** the TU's own PCH `SunHalo_pch.h` (Kernel.h,
  FileManager.h, SunHalo.h and one never-called inline that news an sOcclusionQuery, FITTED: the stand-in for an
  in-class constructor), scene.h and math.h included behind the destructor (scene.h on the TU side in front of the first
  function releases every leaf at once; math.h inside the PCH makes `cosf` / `sinf` leaves and Render an end-phase
  function), `FtoB` plain `inline` (a `static inline` helper's local COMDAT is in fullcheck's span).
* **Kernel.h cannot take the constructor body, not even as an opt-in.** An `#ifdef` block that every other client skips
  (same line count, same tokens after preprocessing) flips the heap-tied thunk batches of SaveMsgs.cpp (the three TSaveMsg
  `??_E`) and MisNet.cpp (48 bindings contradicted); restoring the lines restores both. So the tie is not a function of
  the token stream alone: skipped lines and a preprocessor test count. Measured with two comment lengths.
* **scene.obj, the head (applied; 9 -> 3 breaks, 47/47 byte-identical).** sh3.exe's `.rdata` has the vftables in the
  order CSceneLoader 0x52d5f8, CUnitModel, CUnitInstance, CSkyController 0x52d660, CCrewFigure 0x52d6a0, then the first
  literal of ReportLoadErrors: the vftable order is the compile order of the first users, also of the ones the linker
  dropped. So the constructors of CSkyController and CCrewFigure were compiled *behind* CUnitInstance's (the first
  function of the .cpp), not at their classes: they are inlines defined in scene.cpp there, and the classes' GetClassID
  / IsKindOf follow on demand (0x4d69b0 .. 0x4d6a23). `??_GCUnitModel` 0x4d68f0 *in front of* `~CUnitModel` 0x4d6910 at
  the head is the in-class noinline destructor rule (the in-class constructor is compiled at the class, `??_G` on demand,
  the destructor behind it). `~CUnitInstance` is an inline defined in front of `~CGameSim` (it needs CGameSim's members):
  `??_GCUnitInstance`, `??_GCSkyController`, `??_GCCrewFigure` and `~CGameSim` are then adjacent as in sh3.exe.
* **An implicit-destructor `??_G` has its IL at the end of the TU** (synthetic: in-class or out-of-line constructor,
  `new`, `delete`, a later class, a derived class with its own destructor, an automatic object: `??_GS` is always the
  last function; a direct destructor call emits the implicit `~S` at the class and leaves `??_G` at the end). So in a
  plain compile such a `??_G` in the middle of an object is always end-phase code, and what follows it is too.
* **scene.obj, what is left (3 breaks; read, not solved).** sh3.exe: in place up to CheckVersion 0x4d7720; then
  `??_GCSceneLoader`, Load, LoadQuiet; `??_GCUnitInstance`, `??_GCSkyController`, `??_GCCrewFigure`, `~CGameSim` (+ its
  two vftable-only virtuals), LoadUnit, FindOrLoadUnit, CreateFigure; `??_GCSiblingSwitch` (the fold survivor of
  CSceneNode's too), LoadScene, LoadMuseumScene, DrawMuseum, LoadObjectLibrary, Message, Answer; `??_GCSceneSector`,
  the CGameSim constructor, `??_GCGameSim`, PlaceEquipment, CreateUnitObject. Read as an end phase it is **four sweeps,
  each headed by its `??_G` and each in source order** (late-chain depth 1 .. 4, "Late-chain depth orders the end
  phase"): everything from `CSceneEngLoader::Load` on was deferred. Evidence for depth 1: Load / LoadQuiet have exactly
  the bodies of the inline helpers LoadLogged / LoadLoggedQuiet defined 170 lines further down (an inline defined
  behind its user defers the user). Ours has only `~CGameSim` (waits for `??_GCTerrain`, generated behind it),
  DrawMuseum, Answer and the constructor deferred. With a PCH of scene.h the object has lumps in the middle
  (`??_GCUnitInstance, ??_GCSkyController, ??_GCCrewFigure` together) but AddUnitModel / SetupSky leave their places:
  not a /Yu object of that header. The vftable of CSiblingSwitch lies between ReportLoadErrors' and SetupSky's
  literals, i.e. its constructor was compiled near `CSiblingSwitch::Action` (ours: at the class in scene.h).
* **font.obj (2 breaks; the code span is exact now, `FtoU` plain `inline`).** fableL4's reading holds and is one step
  further: with `FtoU`, `CTextCursor::Reset`, `~CGlyph`, `~CFont` inline at the end of the file sweep 1 is sh3.exe's
  (`??_GCGlyph`, `??_GCFontBase`, GetLineHeight, GetLinesFit, `??_GCFont`), and the constructor and Reload must be
  depth 2. A late inline used by both (`Load`) makes them depth 1, but then `??_GCFont` follows the constructor
  (it is requested when the first vftable user is compiled); a two-level late chain puts them behind Seek .. GetTextWidth
  with `??_GCFont` behind the constructor again. So `??_GCFont` 0x50de30 in front of the constructor 0x50de60 needs a
  first user of CFont's vftable that is compiled in place while the constructor is depth 2. Not found.
* **PageEffects.obj (4 breaks; read).** sh3.exe is pure source order: StartFade, Refresh, `??_GCGameEventListener`,
  constructor, the adjustor thunk, `??_GCPageEffects`, the destructor (called by `??_G`: an inline destructor defined in
  front of the constructor), OnOpen .. OnEvent. The thunk right behind the constructor dates the constructor and
  everything behind it into the end phase (ord11), so StartFade and Refresh are the only in-place functions: they are
  defined in the .cpp in front of the constructor (Refresh as an ordinary function: ours is an in-class virtual that
  follows the constructor), and OnOpen, OnClose, Action, OnEvent each wait for something late. Measured on copies (no
  function changes; not applied): with the TU's own PCH (PagesK_ext.h) and `inline CPageEffects::StartFade` plus an
  out-of-line `CPageEffects::Refresh` defined **at the end of the file** the object is `OnClose, OnEvent | StartFade,
  Refresh, ??_GCGameEventListener, ctor, thunk, ??_G, dtor, OnOpen, Action`: one break (was four). StartFade and Refresh
  are compiled in place at the end of the TU text, i.e. in front of the end phase; Action waits for the late StartFade,
  OnOpen for the PCH's SetVec3, the constructor for the implicit `~MenuPage` chain. Left: OnClose and OnEvent use
  nothing late (their calls are imports and virtual calls); the form that defers them is not known (a late inline for
  OnClose's four member resets would be a guess). Defined in front of the constructor the pair gives the same single
  break with OnClose, Action, OnEvent in place.

## `.rdata` dates what code order cannot: InOutCmd.cpp and the three Sea objects; AI_SM_Actions read as a /Yu object; the first use of a PCH inline flushes what the TU has requested (2026-11-17, fableL7)

Probes: scratch copies of the whole source tree (`op.py`: the copy's COMDAT order against the report addresses, every
code COMDAT compared with the unedited object), about 45 compiles. Applied: the InOutCmd.cpp split, the name literal of
six command classes, the Sea split (sh3exe-link.md, fableL7). Not applied: everything else in this section.

* **An object's `.rdata` is a second record of its compile order, and it also records the functions the linker
  dropped.** Its plain section (namespace-scope consts) comes first, then every literal and vftable in the order c2
  first needed it; the dynamic initializers are compiled behind every function, so a literal only an initializer
  uses is the object's last. Three uses of that:
  * *Where an object ends.* sh3.exe has "OrdersQueue" 0x532dbc (the name `g_OrdersQueueClass` is constructed with:
    the last literal of AI_SM_Actions.obj) in front of the InOutCmd vftable 0x532dc8. In one object the vftable (first
    used by the constructor 0x517500) would come first, so the InOutCmd members 0x517500-0x51758f are a later object.
    The code says the same: `OrdersQueueClass::CreateInstance` 0x516ae0 calls that constructor from in front of it,
    and a function waits for its callees of the same TU. As its own TU (`InOutCmd.cpp`) the class is in sh3.exe's
    order as written, the implicit destructor's `??_G` last (fableL6's rule).
  * *Which name a class takes.* All seven command objects have their class-name literal last ("MenuCmd" 0x5320e4,
    "SubCmd" 0x532270, ..): the name is an argument of the global's definition, not a literal inside the class's
    in-class constructor (which is compiled at the class and would put it first). `INOUTCMD_CLASS_NAME_ARG` was a
    FITTED opt-in of two files; it is what all of them do.
  * *Plain constants in the middle of a range are an object boundary* (cl-data-order.md): Sea's 0.8f / 0.25f / 1.5f.
* **AI_SM_Actions.obj: the dropped functions are in the `.rdata` too.** sh3.exe's order of that object's data is
  OrdersQueueClass vftable, CCameraAction::Execute's literals, OrdersQueue vftable, LoadConfig's "Str", the header
  path of `CreateInstance`, **the eight action vftables in registration order**, PeekOrder's literals, the register
  constructor's, the last action's, "OrdersQueue". So the eight implicit action constructors were compiled together
  between Report and `OrdersQueue::Execute`, where the fold survivors 0x516ba0 (`DeleteMe`) / 0x516bb0 (`??_G`) lie,
  and the register constructor (first function of the file by `__LINE__` 36 .. 45) after PeekOrder with the five
  late `Execute` behind it.
* **Measured on that object** (each line one compile; the split and the name argument in all of them):
  * plain compile: 3 breaks (`??_GCAction@SME` at the head, CreateInstance and the OrdersQueue virtuals at the end,
    the register constructor last);
  * OrdersQueue's constructor / destructor as out-of-class `inline` definitions between the functions: nothing
    moves (c2 compiles them where CreateInstance needs them, not at their definition);
  * as plain out-of-line definitions: **the first function that needs the implicit `~InOutCmd` is deferred** (the
    destructor is generated behind it), a later one is compiled in place and the vftable's virtuals follow it;
    `??_GOrdersQueue` follows the constructor when that is the first out-of-line vftable user in source order, and
    `CreateInstance` follows `??_G` (sh3.exe's adjacency 0x516ab0 / 0x516ae0), but all three at the end;
  * /Yu with the project's StdAfx.h (stdlib, math, engine declarations): the head is sh3.exe's (no `??_GCAction` in
    front of GetStation), `operator delete` is released behind the fourth function, 2 breaks;
  * /Yu with the whole AI_SM_Actions.h precompiled: one lump of the header's generated functions (OrdersQueueClass's
    members, eight `DeleteMe`, eight `??_G`) in the middle of the TU, behind `OrdersQueue::Execute`;
  * **/Yu with the action classes precompiled and OrdersQueue / OrdersQueueClass on the TU side: sh3.exe's shape.**
    In place up to `OrdersQueue::Execute`, then `_fabsf`, CreateInstance, the OrdersQueue virtuals, `??_GOrdersQueue`,
    `??_GOrdersQueueClass`, the eight `DeleteMe`, the eight `??_G`, then PopOrder, PeekOrder, the five `Execute`,
    the register constructor. The lump stands in front of PopOrder, the first function that uses a PCH inline
    (`fabs`), and 4 .. 40 dummy function bodies on the TU side do not move it: **the first use of a PCH inline
    writes that inline and, with it, every generated function the TU has requested so far** (in request order:
    the global's class, what its CreateInstance needs, the classes the register constructor news). This is not the
    count merge of fableL3 (which moves with TU-side bodies); it is an event.
  * What sh3.exe has and no probe gives: three such events (in front of Reset: `IsKindOf@OrdersQueue`; in front of
    Report: `??_GOrdersQueue`, CreateInstance; in front of `OrdersQueue::Execute`: the action classes), each
    writing only part of what is pending, and the register constructor in front of the five `Execute`. Reading: the
    original precompiled header held more inlines, defined between those classes, and Reset / Report / Execute
    each use one of them for the first time. Which inlines is not known (their bodies show no call).
* **scene.obj (3 breaks, unchanged) and Terrain.obj (4 breaks, all MATCH since fableX8): the same picture, not
  solved.** scene: Load / LoadQuiet written through late inline helpers stay byte-identical and become end-phase
  functions, but without a cause that defers every later function they land behind them (4 breaks); with scene.h
  precompiled and 0 .. 1400 TU-side dummy bodies the object goes from 6 breaks through 8 back to the plain
  compile's 3 (at 1000 and above), never through sh3.exe's order. Terrain: sh3.exe is the source order with
  `GetClassID` / `IsKindOf` of CTerrainSector behind IsFlat, those of CLocationRef behind the CForest constructor,
  and the template members `_Inc` 0x509710 and `find` 0x509990 **between** the TU's functions with the constructor
  of CTerrain in place in front of them: template members in the middle of an object are requested PCH items
  (fableL5, RadioReports), so Terrain.obj is a /Yu object as well. A common precompiled header of the game library
  (SunHalo's, scene's, Terrain's, RadioReports' and AI_SM_Actions' orders all need one) is the open question; the
  event rule above is the first handle on what it contained.

## The import table is a third record of the compile order, also of dropped functions (2026-11-17, fableL8)

Tool: `tools/fullarray_imports.py OUT` (the exact-array link's objects walked in link order against sh3.exe's load
sequence). Probes: scratch copy of the source tree, about 30 compiles, every code COMDAT compared with the unedited
object.

* **The rule.** c2 writes an object's symbol table as it compiles: a function's own symbol, then the externals that
  function names for the first time in the object (synthetic: a deferred function's imports stand behind those of
  the functions compiled in place after it, i.e. compile order, not IL order). Inside one function they stand in
  reverse order of first use (ParseIntList: `isspace, isdigit, atoi` for `atoi .. isdigit .. isspace`; a
  constructor: vftable slots, member calls, then the base / member constructors; four functions read, no
  counter-example). link inserts undefined externals in symbol-table order, the hint / name table of the image is the
  load order, so **sh3.exe's import order per DLL is, object by object, the order in which the original compile first
  named each import, including by COMDATs the linker then discarded.** It dates functions the `.text` cannot (dead
  inlines at the head of an object, `??_G` of import classes) just as the `.rdata` does (fableL7), and it is exact
  where the object is in sh3.exe's order: of the objects fullcheck passes, only MenuUtils, PageLoading, menubase,
  MisUnits, MisEvTrigObj and PageNetSession have a name out of place.
* **`link /VERBOSE` does not say who named a symbol first**: its `Referenced in` lines are not in insertion order
  (for `__imp__floor` the first line is the first referencer, for `__imp___itoa` the last one). fableL1's "moved"
  list was built on the first line; the model replaces it (50 names in 14 objects at this pass's start).
* **Read back, object by object** (what the original's order says; applied where marked):
  * *PageTorpedo (applied).* `SetNil`, `GetDefaultIDManager` stand in front of the imports of CTorpedoNet's in-class
    constructor: an in-class inline declared in front of the constructor holds the two calls that OnClose has
    inlined. `void Unregister()` (name FITTED) in PageTorpedo.h, OnClose calls it: 54/55 as before, same bytes.
  * *The four pages in front of MapGrid (applied).* `_itoa` is first loaded at MapGrid.obj, behind its `fseek`:
    PageCareerMain, PageSingleMission, PageAcademy and PageNetGameSettings call `itoa`, the old name
    (oldnames.lib's alias, as scene.cpp and menumanagers.cpp already do), MapGrid.cpp `_itoa`.
  * *MenuUtils (measured, not applied).* `floor` stands behind ParseIntList's `isspace` / `isdigit`: the object did
    not compile math.h's `floor(float)` / `floorf` COMDATs at its head. `(float)floor((double)a)` in SplitDegrees
    is byte-identical and gives the original's order (two dead COMDATs less). MenuUtils is a default full member:
    the changed COMDAT set flips the default relink's fold groups (1,065,344 bytes, measured), so the line stays
    until the member set is searched again.
  * *PageLoading.* `??1sCamera` is the object's first new Kernel import, in front of the constructor's, and the
    CLoadingPage vftable stands in front of the "DataSize" literal of Finish (the object's second function): **the
    destructor was compiled as a function of its own at the head of the object**, and `??_GCLoadingPage` 0x4933e0
    (behind the constructor) has it inlined. Ours has the destructor `__forceinline` in class (no COMDAT). Tried:
    plain in-class destructor (compiled behind `??_G`, which then calls it: 97 -> 31 bytes); out-of-line
    destructor in front of Draw (the Menu project is /Ob2: `??_G` inlines it, every function byte-identical, the
    `.rdata` order becomes the image's and `??1sCamera` comes first, but the vftable-only virtuals and `??_G`
    follow the destructor to the head: one order break). What keeps `??_G` behind the constructor is open; the
    `??_SCIniFile` surplus of fableL7 is a pooled COMDAT, not a defect of this object.
  * *menubase.* The in-class constructor of MenuTimerController was compiled between CreateMoveController 0x4cc000
    and `??_GMenuMoveController` 0x4cc900 (`GetClassID@sController` there), not at the class in menubase.h: the
    "in-class ctor used only by an end-phase function compiles at the TU end" case; ours compiles it at the head.
  * *MisEvTrigObj.* `FindObjectiveByName` stands in front of `FindMapZoneByName` of CheckZoneTrigger, the object's
    first function: a dropped COMDAT at the head names it. A free inline helper around the call changes
    DoObjectiveEvent and UpdateTriggers (106 / 197 bytes): the helper's shape is not known.
  * *MisUnits.* `??1CMissionEngine` (the local `??_GCMissionEngine`) in front of Reset's `Clear`, the second
    function: the first deleter of the engine was compiled at the head. *CampaignRadioMessages*:
    `SetSecondsUntilReport` (UpdateRadioReports 0x4c9550) in front of `GetAverageUnitsNo` (ReportContacts 0x4c9330).
    *NavMap*: `??1CDrawing` is the first DrawLib import of the image, in front of InitLayers' `NewLayer` /
    `??0CDrawing`. *PageNetSession*: the TObjectCreator constructor / destructor imports (`Register`,
    `??1IObjectCreator`, `UnRegister`) stand behind `GetInterface@CMessage`, ours in front.
  * *Game (13 Kernel names, and `cprintf` in front of `strcmpi` in round 2).* The import order is the address order:
    Game.obj's header inlines (`operator new` 0x403de0, StrDup, GetFont / FindFont, the CNetSettings constructor)
    lie behind Resume 0x403d90, about 45 functions into the object, so TraceMenuMessage's `cprintf` precedes
    FindFont's `strcmpi`. That is a /Yu release point (fableL3's count merge). Probes: Game.cpp as a /Yu object with
    the PCH through IMessageNet.h or through Game.h: every function byte-identical, the inlines still at the head,
    16 breaks as in the plain compile. The header set that puts the release point behind Resume was not searched.
  * *scene (12) and WaterObject (9)* are those objects' known order breaks seen through their imports (scene:
    `??1cAnswer` / `??1sObject` right behind CheckVersion, i.e. `??_GCSceneLoader` there, as fableL6 read it).

## Game.obj read from its three records; atexit thunks are deferred too; helper "classes" that are plain engine classes (2026-11-17, fableL9)

Probes: a scratch copy of the source tree (about 35 compiles of Game.cpp, 35 of WaterObject.cpp; every code COMDAT
compared with the unedited object, the copy's sh3match against the real report, the import model with `--over`).
Applied: the Game.cpp order, NetStream.h's `ReadString`, WaterObject.h's two helpers. Everything else is measured.

* **Game.obj: most of its 16 breaks were the source order.** sh3.exe's Game.obj is its source in address order with
  generated functions between: GetClassID .. LoadFonts, the slot functions (AttachToSlots, Message, RequestSlot ..
  DetachAllSlots), ManStation .. Resume, the multiplayer / time functions, Action, ShowGamePage, HandleEscape,
  LoadMenus .. DeleteAllSlotObjects, LoadSlotModel, LoadSlotModels, SetupSlots, ReturnToGame, `~CGame`, the five
  small virtuals, InitMenus, EnterGame, LeaveGame, Update, LoadAllSlotModels, GameTimerProc, the constructor, Idle,
  Activate. Game.cpp (no `__LINE__` user) is in that order now: whole-line moves only, every function
  byte-identical, anncheck 0 mismatches; the report's order list went 17 -> 7.
* **What is left in Game.obj, each dated by the object's `.rdata`, its import order and its `.text$yd`:**
  * *Header inlines behind Resume* (`operator new` 0x403de0, StrDup, GetFont, FindFont, then GetMenuString, then the
    CNetSettings constructor): ours has them at the head. The CMenuRuntimeClass vftable 0x51e300 lies between
    StrDup's `__FILE__` literal and the CNetText vftable, and its sAutoList slots are imported behind
    CreateCameraManager's names: `~CMenuRuntimeClass` was compiled in that group too (menuruntime.h's order: the
    destructor, GetFont, FindFont), and SimExternalData.h stood in front of menuruntime.h (StrDup in front of GetFont).
  * *At the head of the object* the image has the menu charset string 0x51dde8, then the CNetSettings vftable
    0x51de60 and the IGamePause vftable 0x51de64, all in front of NormalTimeCompression's "Pause": the charset is
    the last array of the plain section (a named `const char[]` behind the type-name table, not the literal that
    LoadMenus and CreateControl each write), and two dead COMDATs were compiled first: something that stores only the
    CNetSettings vftable (its destructor; the constructor, which also stores CNetText's, is the one at 0x403ee0)
    and IGamePause's constructor (ours: the implicit one, generated at the CGame constructor).
  * *`??_H` 0x402ff0 behind LoadFonts*, `??0sAutoPointer` / `??1sAutoPointer` imported between RenderMenus' and
    AttachToSlots' names, and the thunk order (below): the four `CDummySlot` arrays are defined behind LoadFonts, in
    front of the slot functions. Measured: with the definitions there `??0CDummySlot`, `??_H`, `??1CDummySlot`,
    `??_I` come out at sh3.exe's place and `.text$yd` is sh3.exe's (RA, UZO12, UZO14, CH, then the registry). **Not
    applied**: the initializers then come slots first (sh3.exe: registry first), and the `$S` numbers move, so the
    `.bss` walk order changes and 127 functions get relocation errors until the 84 statics are renamed again
    (clorder.solve). The two records contradict each other in a plain compile; the registry in front of the first
    function gives sh3.exe's `.text$yc` and our old `.text$yd`.
  * *The 80 `Create` 0x406fb0 .. and the fold survivor 0x4083b0 between ReturnToGame and `~CGame`*: template
    members (all 80 embed menuruntime.h's `__LINE__` 24, so it is the template), which a plain compile writes behind
    the TU's text. With the registry defined behind ReturnToGame the 80 implicit destructors come out there and
    the constructor / `Create` pairs still at the end.
  * *`??_GCPageIniFile` 0x405b60 right behind LoadMenus*: ours is an implicit-destructor `??_G` (IL at the TU end).
    An in-class `~CPageIniFile() {}` moves it in front of LoadMenus and changes its bytes (the vptr store): not it.
  * *`~CGame` in place, the four MenuItem virtuals four functions behind it, `??_GCGame` behind the constructor.*
    Ours defers `~CGame`: it waits for the three non-virtual `??_G` (CSubTargeting, CPlatformsInfo, CMenuFontList)
    that its `delete` expressions generate behind it. A dead inline with the same three `delete`s in front of the
    destructor generates them earlier and `~CGame` is compiled in place (measured; not applied: it is a device,
    and the virtuals and `??_GCGame` then follow the destructor at once, not where sh3.exe has them). An `inline`
    destructor makes the constructor the first vftable user, but the virtuals follow the constructor's compile.
* **Atexit thunks are deferred like everything else** (the summary's step 4 says never). Their IL is in definition
  order; a thunk that needs a function generated behind it waits: the first object *array* of a class (its thunk
  triggers the element destructor) and every object of a class *template* instance (the implicit destructor is a
  template member). Game.obj, registry in front of the slot arrays: `E245 E248 E251 | E2 .. E239, E242` (the three
  later arrays in place, then the deferred list in IL order: 80 registry thunks, the first array's); slots in
  front: `E5 E8 E11 | E2, E14 ..`, which is sh3.exe's order. The initializers keep the definition order in both.
* **Game.obj as a /Yu object (measured, 9 variants; not applied).** PCH = the TU's first k includes: k <= 11
  (through Game.h) leaves every header inline at the head (MenuPages.h on the TU side is volume); k = 13 (through
  MenuPages.h) releases `operator new` behind LoadFonts, `~CMenuRuntimeClass` + its `??_G` seven functions later,
  GetFont / FindFont one later, the NetSettings inlines behind ShowGamePage, and every user of a not yet released
  inline goes to the end phase (GetSessionState .. HandleEscape, LoadMenus). 30 dummy bodies in front of the PCH
  move the first release by one function and four generated ones; one referenced inline in front moves it by one
  function. So sh3.exe's picture (four leaves in one gap, one more a function later) needs a jump of the TU-side
  count behind Resume, i.e. a header with bodies included there, with the PCH's inlines in the order Kernel.h,
  SimExternalData.h, menuruntime.h, NetSettings.h. Also measured: **static objects defined in the PCH are not
  emitted by the /Yu object** (the registry in the PCH: 482 COMDATs gone), so the mid-TU `Create` block is not
  "requested by the PCH" in that way; an inline at the end of the PCH that `~CGame` uses first is released by the
  count (among the registry's destructors), it is not an event that flushes the pending template members.
* **A pattern in three objects: a function that triggers a generated helper is in place in sh3.exe and deferred in
  ours.** `~CGame` (three non-virtual `??_G`), `~CWaterObject` (`??_GCSeaFoam`), `CWaterObject::RenderHorizon`
  and scene's DrawMuseum (the atexit thunk of a function static). In ours the helper's IL stands behind its
  trigger, so the trigger waits. No compiler switch changes that (`/Zi /Z7 /GX /GF /Gy /GR /Gm /Zd /FD`, `/Ox`,
  the `/O2` parts spelled out: same order). An earlier trigger does (above), which is what a precompiled header
  with the same expression in an inline would be; this is the cheapest test for a PCH candidate.
* **`CNetStream::WriteString` in front of `ReadString` (applied).** Both are in-class bodies; WriteString was
  compiled behind ReadString because it expands `WriteByteI`, an in-class `__forceinline` declared further down
  (a caller waits for a later in-class forceinline body). sh3.exe has WriteString 0x409660 first, so ReadString
  waits too: its first byte is `ReadByteI` expanded (`__forceinline` now, same code as the written-out read; the
  out-of-line form calls it, 92 bytes). With `WriteByteI` declared in front of WriteString instead, both leave the
  end of the object and follow the constructor.
* **WaterObject.obj: `CWaterGeometry` / `CWaterProgram` are not classes (applied).** sh3.exe's import order has, in
  one run, the slots of the vertex-program vftable, the slots of the geometry vftable, `??0sVertexProgram`,
  `bProjectedBumpEnv`, `CreateStrips`, `??0sGeometry`: one function (the CWaterObject constructor: externals in
  reverse order of first use, vftables first) and no helper constructor compiled in front of it, which an inline
  constructor of a derived class always is. Both vftables hold only engine slots and a local `??_G`: they are the
  client's local `??_SsVertexProgram` / `??_SsGeometry` (fableL6's rule), i.e. the source news the engine classes.
  As typedefs the constructor is byte-identical, the two local `??_G` follow it (geometry first, as in sh3.exe:
  0x501ea0, 0x501ec0) and the object's import names out of order go 9 -> 4. Left: sh3.exe has GetClassID and
  IsKindOf between the constructor and the two `??_G` (the lag of a PCH item behind `operator delete`, as in
  SunHalo; with the TU's own PCH the constructor needs a TU-side jump of 40 .. 60 bodies to stay in place and the
  `??_G` then follow it at once: `operator delete` is released before whatever the constructor waits for), and
  the tail of Render (`SetGlobalPixelShader`, `Disable`, `EnableTexGen`) was compiled as an inline at the head
  of the object (its three imports stand in front of everything else of the object).

## An address-sorted source is a fixed point; constructors and deleters dated by the import order (2026-11-17, fableL10)

Probes: `reo.py` (scratch, gone: the TU's annotated definitions as blocks, the cheapest set of blocks moved so that
the definitions stand in address order, the copy compiled and its COMDAT order and code bytes compared with the
unedited object), about 60 compiles; the import model with `--over`.

* **Why sorting a source file by address works, and where it stops.** In sh3.exe a callee of the same object is
  always compiled in front of its caller (rule 2), so in a file whose definitions stand in address order every
  function finds its TU callees compiled and is compiled in place: the emission is the address order whatever the
  original file's order was. What stays out of place is exactly what waits for late IL (template members, PCH
  items, implicit-destructor `??_G`, the thunk of a function static): those go to the end phase wherever they are
  defined. So a sort is safe for the report's order list when it is restricted to
  * *the object's in-place range* (in front of the first deferred `??_G`: menucontrols 0x4d4320, CrewAI 0x4c2190):
    a function sh3.exe has in its end phase must not be moved to the end of the file to "fix" its place, that
    hides the cause;
  * *the gaps between `__LINE__` users*: a block with a `__LINE__` (or `MENU_NEW`) stays, and blocks move only
    between two such blocks, so every embedded line number is unchanged (menucontrols: 15 pinned blocks, 27 gaps;
    MissionGenerator: 4 / 6).
  Applied that way (whole-line moves, every function byte-identical): PageUboat 12 -> 6 order entries (26 blocks),
  menucontrols 30 -> 22 (8), CrewAI 20 -> 16 (33; the weapon stations stand at the head of the file again),
  MissionGenerator 4 -> 2 (2). Measured and left: gameinfo (3 -> 6 with a sort: its breaks are not the file's
  order), MisNet (15 -> 17), Locations / AI_SM_Actions / Sensors / TerUtils (no change). The one-entry reports of
  PageAwards, PageUboatAces, PagePersFiles, PageCareerHist and PageLoadInMission are an ICF twin kept at another
  object's address (`Refresh` 0x456e50, ShowLoadError 0x46a3d0), not an order break: fullcheck passes them.
* **scene.obj: three more constructors are inlines of scene.cpp (applied; 12 -> 5 import names, 47/47 byte-identical,
  3 breaks as before).** sh3.exe's Kernel import order for the object is: CSceneLoader's constructor (cAnswer slots),
  `IsKindOf@sRenderController` (CSkyController's virtuals), `ReplaceMaterial` (SetDefaultMaterial), **sObject's slots
  and constructor**, `ColorToVector` (SetupSky), **`sObject::Action`**, `cAnswer::Load` (LoadFile), ..,
  `UpdateMatrix` (Message), **sSectorAlignedBox's slots and constructor**, `??1sSector`, `Rotate`. The three bold
  groups are the first functions that name the vftables of CSiblingSwitch, CSceneNode and CSceneSector, i.e. their
  constructors, and an in-class constructor is compiled at the class (in front of the TU's first function). So
  CSiblingSwitch's constructor is defined in front of `CSiblingSwitch::Action`, CSceneNode's in front of
  `CSceneLoader::LoadFile`, CSceneSector's behind `CSceneLoader::Answer` (scene.h declares them; the header keeps
  its line count). The last one also dates `??_GCSceneSector`: **an implicit-destructor `??_G` stands in the
  deferred list at its class's first vftable user** (not "at the TU end": the end phase of scene.obj is one sweep
  in that order: `??_GCSceneLoader`, UnitInstance, SkyController, CrewFigure, SiblingSwitch, `~CGameSim`, ..,
  DrawMuseum, Answer, `??_GCSceneSector`, the constructor), so with the constructor defined behind Answer
  `??_GCSceneSector` 0x4dab80 follows Answer 0x4da190 as in sh3.exe; defined in front of Answer it comes first
  (4 breaks). Left (5 names): `??1cAnswer` / `??1sObject` / `??1sSector` and `SetFog` are the end phase itself
  (`??_GCSceneLoader` behind CheckVersion, DrawMuseum in place), `Rotate` follows from them. Also measured: scene.obj
  as a /Yu object of Kernel.h + FileManager.h is the plain compile (scene.h on the TU side releases every leaf in
  front of the first function).
* **WaterObject.obj: the tail of Render is an inline (applied; 4 -> 1 names).** `EnableTexGen`, `Disable`,
  `SetGlobalPixelShader` are one function's externals (last use first) and the object's first new imports:
  `ResetWaterShaders(CWaterObject *)` in front of the first function, called by Render (name and free-function
  form FITTED). With the vertex program as the parameter Render's register choice changes (966 bytes, other
  bytes); with the object as the parameter, or as a member, it is byte-identical.
* **The first deleter of an import class dates the local `??_G`** (two applied, one name each): NavMap's
  `delete m_drawing` is an in-class inline of CMapView (`??1CDrawing` is DrawLib's first import of the image, in
  front of InitLayers' names), MisUnits' `delete m_pEngine` a free inline at the head (`??1CMissionEngine` in front
  of Reset's `Clear`). Both destructors are byte-identical, MisUnits keeps 0 breaks.
* **CampaignRadioMessages (applied, FITTED; 14/14 since fableX11's `TVector::resize`):** `SetSecondsUntilReport`
  is loaded in front of ReportContacts' `GetAverageUnitsNo`, so an inline that names it was compiled in front of
  ReportContacts; a wrapper `SetReportTimer` stands in (shape unknown, UpdateRadioReports byte-identical). The
  object is now an order-only one: sh3.exe has the message constructor, the list's constructor / destructor /
  Seek, **`TVector::insert` 0x4c8840**, the two `??_G`, Load, Update and then the five report functions; ours has
  the report functions in place and the list's functions (users of the vector's members) in the end phase. With
  the TU's own PCH through CampaignRadioMessages.h `??_GCCampaignRadioMsg` follows the constructor (2 -> 1
  breaks, not applied). **Read as two end sweeps it is ours but for the report functions**: sweep 1 = the list's
  constructor, destructor, Seek, then the deferred template members (`push_back`, `insert`: IL at the TU end);
  sweep 2 = `??_GCCampaignRadioMsg`, `??_GCRadioMessageList`, Load, Update (they wait for `insert` / `push_back`,
  compiled behind them in sweep 1) and the five report functions. So the report functions wait for something
  compiled in sweep 1 behind them. **Applied (FITTED, the MU_L device of MisUnits.cpp): a two-level late chain
  `CR_L2` -> `CR_L1` defined on the last line and called by the five functions: 2 -> 1 breaks, 14/14
  byte-identical, the `__LINE__` users on their lines.** The break left is `??_GCCampaignRadioMsg` 0x4c88d0: ours
  compiles it at the class (in-class destructor, in front of the constructor 0x4c85f0), sh3.exe in sweep 2 in
  front of `??_GCRadioMessageList`: the destructor (or what it calls) waits for sweep 1 as well. That needs the
  destructor out of CampaignRadioMessages.h, which MisUnitsConfig.h includes (every Mission TU; MisNet's heap-tied
  thunk batch): not tried.
* **Read, not applied (another scope's function):** PageGame.obj names `ProjectToViewport` and
  `VectorInverseTransform` (#476 / #477) in front of CChildSweeper's in-class constructor (#479 ..) and
  `FastNormalize` (#484) behind `CChildSweeper::Message`: the transform-and-project step of `DrawPlayerName`
  0x44c860 is an inline compiled at the head of the object (a header inline, or one defined in front of the
  classes), and DrawPlayerName has it inlined. That function is an open colourer row (item 195 C): an inline
  with pointer parameters there is one more referenced node.

## The tail of an object is the head of its source file: functions defined in front of their callees (2026-11-17, fableL11)

Probes: scratch copy of the tree, `op.py` / `tp.py` (scratch, gone: the copy's COMDAT order against the report
addresses, every code COMDAT compared with the unedited object, a table of TU-internal call edges from the object's
relocations), about 70 compiles; synthetic TUs for the vftable-only inlines. Applied: scene.cpp (0 breaks), Game.cpp,
font.cpp, the Locations.cpp split.

* **The method.** fableL6-L10 read a tail like scene.obj's (`??_G`, a run of members in source order, `??_G`, a
  run ..) as an end phase and looked for a *late* cause per function (a late inline, a PCH leaf, a late chain).
  The cause is usually the plain rule 2 read backwards: **a function is end-phase when it stands in the file in
  front of a function it calls.** So take the object's relocations, list for every function behind the last
  in-place one the TU functions it calls, and check that each has one among the in-place functions: then the
  whole tail is defined *in front of* those helpers, i.e. the original file starts with the class's members
  (constructor first) and has its helper functions at the bottom. The helpers have no later callee, so they are
  compiled in place and come first in the object; the members come out in the sweeps.
* **The constructor's place is told by `??_GX`.** `??_GX` stands in the deferred list behind the first
  out-of-line function that names the vftable. In all three objects sh3.exe has `??_GX` directly behind the
  constructor and the destructor far in front of both: the constructor is the *first* definition of the file,
  it fails sweep 1 (it calls a member defined behind it: InitMenus, LoadObjectLibrary), and sweep 2 is
  `ctor, ??_GX` and whatever else was defined in front of its callees (Game: Idle, Activate through the inline
  StartTimer -> GameTimerProc; scene: PlaceEquipment -> LoadUnit, CreateUnitObject -> PlaceEquipment). With the
  destructor first, `??_GX` follows the destructor (our old order).
* **scene.obj (applied, 3 -> 0 breaks, 47/47 byte-identical).** File order now: the head as before (CUnitInstance's
  constructor, the two inline constructors), then the CGameSim constructor, PlaceEquipment, CreateUnitObject,
  `~CGameSim`, LoadUnit, FindOrLoadUnit, CreateFigure, CSiblingSwitch's inline constructor, LoadScene,
  LoadMuseumScene, DrawMuseum, LoadObjectLibrary, Message; then the helpers AddLoadError .. CheckVersion (in
  place), the two logging inlines, `CSceneEngLoader::Load` / `LoadQuiet`, Answer and CSceneSector's constructor.
  Three details: (1) Load / LoadQuiet are `inline` (FITTED keyword): vftable-only virtuals, compiled on demand
  behind `??_GCSceneLoader`, where CSceneEngLoader's constructor is compiled; as plain functions they are in
  place. (2) `??_GCSiblingSwitch` 0x4d7fc0 between CreateFigure and LoadScene dates the *definition* of
  CSiblingSwitch's inline constructor there (an implicit-destructor `??_G` stands at its class's first vftable
  user, fableL10); the import order wanted the constructor's *compile* behind SetDefaultMaterial: one import
  name out of order instead of one break. (3) Answer stays at the end of the file (it waits for the
  `__forceinline` CSceneSector constructor defined behind it), so that constructor's COMDAT is compiled behind
  the helpers; sh3.exe compiled it later still (behind Message's imports: 4 names). The import names of the
  object are 5 as before, but other ones: the `??_G` / DrawMuseum names are gone.
* **Game.obj, the tail (applied; 12 -> 7 import names, 7 order entries as before, 342/343 as before).** sh3.exe's
  object ends `ReturnToGame | the 80 Create | ~CGame, CloneItem, GetShowFrames, SetShowFrames, Get5449ac,
  MenuItem's four inline virtuals, IsKindOf, InitMenus, EnterGame, LeaveGame, Update, LoadAllSlotModels,
  GameTimerProc | ctor, ??_GCGame, Idle, Activate | the NetStream inlines`. The template members are the end of
  the TU's IL as in every plain compile; what follows them is the end phase, two sweeps: every one of those
  functions calls a function of the in-place range (`~CGame` -> DeleteAllSlotObjects, InitMenus -> LoadMenus,
  EnterGame -> ReturnToGame / SetupSlots, LeaveGame -> DetachAllSlots, Update -> HandleEscape,
  LoadAllSlotModels -> LoadSlotModels, GameTimerProc -> Update; ctor -> InitMenus, Idle / Activate ->
  GameTimerProc). So `~CGame` is not "in place in sh3.exe and deferred in ours" (fableL9): it is deferred in
  both. Game.cpp now starts with the constructor, Idle, Activate, `~CGame`, the five small virtuals, InitMenus,
  StartTimer, EnterGame .. GameTimerProc (whole-line moves, one forward declaration); `IsKindOf` is `inline`
  (FITTED) and comes out on demand behind MenuItem's virtuals as in sh3.exe.
* **Game.obj, what the tail does not explain, measured.** (a) CloneItem .. Get5449ac are plain functions in
  ours and are compiled in place; sh3.exe has them behind `~CGame` and *in front of* MenuItem's four inlines.
  Synthetic: the vftable-only inlines of a vftable are compiled on demand behind the first *compiled* user of
  the vftable, in the order of their IL, which is the order of their **bodies' definitions** (a base class's
  in-class bodies first, then the derived class's, then out-of-class `inline` definitions in file order). So
  sh3.exe's order needs the four CGame bodies in front of MenuItem's: as `inline` definitions in Game.cpp they
  come out behind them (measured), unless MenuItem's bodies are PCH inlines: in every /Yu probe with the group
  behind Resume the order is sh3.exe's (`~CGame, CloneItem .. Get5449ac, GetInput .. Reset`). (b) The header
  inlines behind Resume are a /Yu lump and the deferred group explains it: **a PCH leaf is released per function
  *definition* of the TU, deferred or not; the deferred ones are emitted later, so the leaves released across a
  run of deferred definitions come out as one lump between two in-place functions.** With the group defined
  behind Resume and the PCH order Kernel.h, SimData.h, menuruntime.h (and about 200 inline bodies in front) the
  object has `Resume, operator new, StrDup, GetFont, FindFont, GetMenuString` exactly. Counted on the TU side:
  function bodies (one line or many: the same), not lines, not declarations. (c) Open in that reading: LeaveGame
  (its only TU callee DetachAllSlots is compiled by then; with `operator delete` released it is in place),
  GetMultiplayerMaster / the CNetSettings constructor one function behind GetMenuString, `??_GCPageIniFile`
  behind LoadMenus, `??_H`. The plain form applied here needs the group in front of DetachAllSlots.
* **font.obj (applied, 2 -> 1; 20/20 byte-identical).** The 947 blank lines in front of LoadFont (its
  `__LINE__` users) were the place of the text functions: GetLineHeight .. GetTextWidth stand there now, in
  front of LoadFont / Next / Prev which they call; `FtoU` and `~CGlyph` are defined behind Prev (late inlines:
  `??_GCGlyph` heads the end phase, GetLineHeight / GetLinesFit follow `??_GCFontBase`). Left: `??_GCFont`
  0x50de30 in front of the constructor 0x50de60 (ours: behind it). An out-of-line `~CFont` puts it in place
  (and changes it), an inline one in front of the constructor or of GetLineHeight leaves it behind the
  constructor. One reading not tried: LoadFont / Next / Prev are end-phase too and the text functions sweep 2.
* **Locations.obj is two objects (applied: `game/MineFields.cpp`).** sh3.exe has the classic shape twice:
  `Place` x2 in place, the mine / net trees' members 0x50b9b0-0x50c2af, then Clear .. the constructors
  (0x50c2b0-0x50cd3f); CLocationObj's constructor .. FindObject in place, the location tree's members
  0x50cf30-0x50d38f, then Clear .. the constructor. Template members stand at the end of a TU's IL, so two
  blocks are two TUs (and each has its own `__ehhandler` pair). The explicit instantiations that ordered the
  one-object file are gone.
* **Not explained by this rule (checked):** PageEffects (OnOpen / OnClose / OnEvent have no call into the
  object: sh3.exe's bytes hold no direct call to StartFade or Refresh), Terrain (the constructor of CTerrain is
  in place in front of the template members it uses: PCH-requested members, fableL7).

## The late callee leaves no call; requests of generated helpers; where a small virtual is defined (2026-11-17, fableL12)

Probes: scratch copy of the tree (`E:\SH3\build\fableL12`, gone): `op.py` (the code COMDATs of a compile in emission
order against the report addresses, the TU-internal call edges from the relocations, every COMDAT compared with the
unedited object), `mv.py` / `t.py` (a variant of a TU as whole-line moves / line replacements of the real file),
`seqcmp.py` (two objects' COMDAT sequences, names and bytes), about 90 compiles. Applied: Sensors.cpp, WaterObject.cpp,
PageEffects.cpp, CampaignRadioMessages.cpp (each 0 breaks, fullcheck OK), gameinfo.cpp (one helper).

* **fableL11's rule also holds when the object shows no call edge: the late callee can be an inline.** The check
  "every tail function calls one of the in-place range" reads relocations, and an inline defined behind its caller
  is expanded there and leaves none. Sensors.obj: sh3.exe has `.., BeforeRender, ctor, ??_G, Detect, UpdateSensors,
  UpdateOmniscient, Action`; Detect and UpdateOmniscient call nothing of the object, but each uses one of the four
  helper inlines (`Dot3`, `Sub3`, `RealisticSensors`, `SimTime`), and with those defined at the end of the file
  the four functions are the end phase, byte-identical. WaterObject.obj: `RenderHorizon, ~CWaterObject, Render,
  ??_G` is the end phase in file order once `FastInvSqrt` / `FastRcp` (used by Render only) stand behind Render;
  RenderHorizon (the thunk of a function static) and the destructor (a local non-virtual `??_G`) are end-phase
  functions anyway, so fableL9's "in place in sh3.exe, deferred in ours" was the wrong way round for this object
  as for Game.obj: Render is deferred in sh3.exe. gameinfo.obj the other direction: `DatedCrewReport`
  (`__forceinline`) was defined behind CheckDamageReports / CheckHullReports, which sh3.exe has in place
  (0x4f97c0, 0x4fa070); its literal line 4639 says the same (in front of them, behind OnEvent 0x500210 which is
  the object's last function).
* **A function that makes c1xx request a generated helper is deferred only by the *first* request.** `~CSensorsCtl`
  and the constructor (an `sAutoPointer m_sensors[10]` member) request the vector destructor / constructor
  iterators `??_I` / `??_H` (dead COMDATs here: c2 expands the loops) and are end-phase functions; with an inline
  in front of them that has requested both (`inline void SensorsArr() { sAutoPointer a[10]; }`, never called, no
  COMDAT) they are compiled in place, as sh3.exe has them (0x518140 behind IsKindOf, 0x518670 behind
  BeforeRender). An in-class destructor body alone (`struct T { sAutoPointer a[2]; ~T() {} };`) requests `??_I`
  only: the destructor is in place and the constructor heads the end phase. Under /Yu the two helpers are PCH
  items and both functions stay deferred whatever the TU declares (measured), so Sensors.obj is a plain compile.
  Same mechanism, measured on WaterObject: an inline deleter in front of the functions (`inline void F(CSeaFoam
  *p) { delete p; }`) puts `~CWaterObject` in place (not wanted there). This is the handle fableL7 lacked for
  AI_SM_Actions ("the first function that needs the implicit `~InOutCmd` is deferred").
* **A class `operator delete` defined behind the class's functions takes `??_GX` into the end phase**, where it
  stands at the place of the class's first out-of-line vftable user (so in front of every deferred function that
  is defined behind that user), and waits for whatever the operator waits for. Sensors: `static void operator
  delete(void *)` declared in the class, `inline void CSensorsCtl::operator delete(void *p) { EngFree(p); }` on
  the last line: `??_G` 0x5186e0 heads the end phase (behind the in-place constructor, in front of Detect) instead
  of following the destructor, same bytes (Kernel.h's global operator is EngFree as well). CampaignRadioMessages:
  the operator calls the late chain's `CR_L1()`, so `??_GCCampaignRadioMsg` is compiled in the second end sweep
  in front of `??_GCRadioMessageList` (with the global operator it is compiled at the class; with the operator on
  `CR_L2` it comes out last). Not a cure for a `??_G` that must *precede* its deferred constructor (font).
* **Where a one-line virtual is defined is readable from its address.** Out of line it stands between its
  neighbours of the source file; as an in-class body it is compiled on demand behind the first compiled vftable
  user, in front of that user's other on-demand items. Sensors: GetClassID 0x518100 is the object's first
  function and BeforeRender 0x518660 stands in front of the constructor: both out of line (as in-class bodies
  they follow the destructor). WaterObject the other way: GetClassID / IsKindOf 0x501e60 / 0x501e70 stand
  between the constructor and the local `??_G` of the two import classes it news: in-class bodies (as
  out-of-line functions behind the constructor they follow the two `??_G`). PageEffects: `Refresh` 0x46bc60 out
  of line behind StartFade.
* **PageEffects.obj is a /Yu object of the pages' StdAfx.h.** sh3.exe: `StartFade, Refresh | ??_GCGameEventListener,
  ctor, the adjustor thunk, ??_G, ~CPageEffects, OnOpen, OnClose, Action, OnEvent`. As a user of the PCH the
  constructor, the destructor and OnOpen are deferred by PCH inlines and come out exactly so, with the listener's
  `??_G` in front of the constructor; StartFade and Refresh use none and stay in place. OnClose, Action and
  OnEvent use no PCH inline of ours and were in place; a late inline `PE_L1()` (FITTED, no code) stands in for
  the one they use in the original.
* **Read, not applied.**
  * MapGrid.obj (all MATCH now): `??_GCMapGrid` 0x49ca60 stands where the global `g_MapGrid` is defined (between
    DrawLabels_49c9c0 and AppendSub_49ca80); ours compiles the in-class constructor and destructor at the class and
    `??_G` with them. With the constructor an out-of-class `inline` in front of the global and the destructor in
    class, `??_G` still follows the destructor at the head; with both out of class it goes to the end of the
    object. Not found: a form in which the global's definition is the first vftable user.
  * font.obj: `??_GCFont` in front of its deferred constructor: a late class operator delete and an implicit
    destructor leave it behind the constructor.
  * MineFields / Locations: sh3.exe = the two `Clear`, then the other members in file order (two sweeps); ours has
    the range forms of `insert` / `erase` and `~_Tree` behind the first sweep, which costs `~CMineFields` its
    place. The template members' request order, as fableL11 left it.
  * AI_SM_Actions: with the five late `Execute` in front of Reset (they call PopOrder / PeekOrder: end-phase by
    fableL11's rule) they come out behind PeekOrder as in sh3.exe, but the register constructor still follows
    them (it waits for the action classes' generated functions, which sh3.exe has between Report and
    `OrdersQueue::Execute`); 3 -> 4 breaks in that form, not applied.
  * Terrain: GetClassID / IsKindOf of CTerrainSector (0x508430, behind IsFlat) and of CLocationRef (0x508ef0,
    behind the CForest constructor) read as out-of-line definitions at those places (Terrain.h has them in
    class); the constructor of CTerrain in place and the two tree members between the functions are untouched by
    that.

## A destructor compiled on its own: what `??_G` expands, where `??_G` stands, and which form a dllimport inline takes (2026-11-17, fableL13)

Probes: `E:\SH3\build\fableL13` (gone): `op.py` (a scratch copy of a TU with a variant's edits, header copies and an
optional scratch PCH; the code COMDATs in emission order against the report addresses, every COMDAT compared with the
unedited compile), `syn.py` (synthetic TUs `d1` .. `d16`), `gscan.py` / `g31.py` / `pat31.py` (every deleting
destructor of our objects against sh3.exe's 31-byte `call ~Base` forms), about 110 compiles. Applied: MapTools,
PageStatus, GroupComStatus, PageNetSession (the link's live bodies), MapGrid and font (order, fullcheck OK).

* **`??_G` expands a base destructor only one level deep unless the class's own destructor has been compiled on its
  own.** `??_GX` calls `~X`; c2 expands `~X` (implicit or an in-class `{}`), and the `~Base` call inside it is a second
  level. A leaf `~Base` (one vptr store: `~CCrewTask`, `~CMenuRuntimeClass`) is still expanded; one with a call or
  three vptr stores (`~MenuGroup`: 3 stores + `~MenuItem`; `~CMapTool`: a loop) is not, at /Ob1 and /Ob2, with
  `__forceinline`, with `/O1` .. `/Ox` (synthetic `d2`: `??_GS` = 30 bytes `call ~G`). **When `~X` is compiled as a
  function first, `??_GX` expands the compiled body, base destructor included** (`d8`, `d10`, `d11`), and X's own vptr
  stores in front of the base's are dead stores, so `??_GX` is byte-identical to `??_GBase`. `~X` is compiled on its own
  when a compiled function uses it directly: a derived class's implicit destructor (`d8`: MenuCheckBox / MenuRadio in
  menucontrols), an explicit `p->X::~X()` (`d10`), a member of type X in another class (`d11`), a global object's
  atexit thunk (MapGrid), or, at /Ob2, simply an out-of-line definition (item 3: every earlier function is an inline
  candidate). A dead direct reference (`if (0) this->X::~X();`, the ord11 device) is enough; an uncalled inline that
  names the destructor is not (`d13` .. `d16`). The destructor's COMDAT is then in the object, unreferenced.
  * sh3.exe has no 31-byte `call ~MenuGroup` deleting destructor at all (`pat31.py`: 66 such forms, none targets
    0x43d8a0), and the vftables of CPageStatus 0x524f58 and CGroupComStatus have MenuGroup's `??_G` code 0x48d590 in
    slot 0: both classes' `??_G` had `~MenuGroup` expanded. Applied as a FITTED dead reference in one function of each
    TU (which compiled function used the destructor in the original is unknown). Link effect: `??_GMenuGroup`,
    `??_GCPageStatus` and `??_GCGroupComStatus` are one fold group again and `~MenuGroup` is the only body.
  * MapTools: the ruler, range and angle tools have empty out-of-line destructors (as CMapMark and CMapWaypoint have
    out-of-line ones); at /Ob2 their `??_G` are CMapTool's code 0x4abb40 (all three vftables' slot 0), and the live
    38-byte `~CMapTool` the implicit destructors called is gone.
  * This is also what the three `__forceinline` destructor WORKAROUNDs stand for (Terrain.h `~CTerrainSector`,
    `~CLocationRef`; PageLoading `~CLoadingPage`: "the original `??_G` inlines it; the other use is not known"):
    without the keyword and with one dead direct reference every `??_G` has the same bytes (measured, not applied: the
    destructor's place changes the order, see below).
* **`??_GX` and the vftable's on-demand virtuals follow the first *compiled* user of the vftable, and a destructor
  compiled on its own is such a user.** Three objects read with it:
  * MapGrid (applied, 1 -> 0, 89/89 byte-identical): constructor and destructor are out-of-class `inline`
    definitions in front of `g_MapGrid`, destructor first. The global's atexit thunk uses the destructor directly, so
    it is compiled at its definition, `??_GCMapGrid` 0x49ca60 follows it (between DrawLabels_49c9c0 and
    AppendSub_49ca80, as in sh3.exe) and the constructor follows `??_G`. Constructor first: `??_G` goes to the end of
    the object (fableL12's "both out of class"); either one in class: `??_G` at the head.
  * font (applied, 1 -> 0, 20/20 byte-identical, FITTED): `??_GCFont` 0x50de30 stands in front of its deferred
    constructor, so an earlier compiled vftable user stood there *in the end phase*: `~CFont` compiled on its own (a
    dead direct reference in Reload) and deferred (an empty late inline `Font_L1`). Without the late call the
    destructor is compiled in place in front of LoadFont and takes `??_G` with it; without the reference it is only
    expanded and `??_G` stays behind the constructor.
  * Terrain (measured, not applied): with both destructors out-of-class `inline` at the places of the two
    GetClassID / IsKindOf pairs (behind IsFlat, behind the CForest constructor) and one dead reference each,
    `GetClassID@CTerrainSector` / `IsKindOf` 0x508430 follow the destructor behind IsFlat as in sh3.exe, with every
    `??_G` byte-identical to the `__forceinline` form. But `??_GCTerrainSector` follows there too (sh3.exe: both
    `??_G` behind the CTerrainSector constructor, i.e. at the head of the end phase: a late `operator delete`), and
    CLocationRef's in-class constructor keeps its pair at the head; 4 -> 5 breaks in that form. Four PCH cut points
    (Terrain.h, Locations_decls.h, scene.h, Terrain_decls.h) leave 4 breaks with and without it.
* **A dllimport inline is called through its import when its caller is compiled in front of the inline's IL, and
  expanded behind it; a /Yu compile puts the IL of the PCH's class members behind every function of the TU.** The
  five list models' vftables all hold `TListModel<T>::GetRowText` 0x48c810 (97 bytes, `call [__imp_c_str]`), so
  PageNetSession's copy had that form too; as a plain compile it expanded `c_str` (108 bytes, a live body sh3.exe
  lacks). Measured on PageNetSession (61/61 byte-identical in every form, the two generated functions aside):

  | form | `GetRowText` / `logic_error::what` | dead `<string>` COMDATs (sentry, use_facet, `operator>>` ..) | msvcp71 names only discarded code references |
  |---|---|---|---|
  | plain compile | 108 / 14 (expanded) | 22 | 52 (+ 3 msvcr71 `bad_cast`) |
  | /Yu, `<vector>` (or `<stdexcept>`) precompiled, `<string>` in the TU text (**applied**) | 97 / 9 (import) | 22, six of them other code | 62 (+ 3) |
  | /Yu, `<xstring>` alone precompiled | 108 / 14 | 22, six of them other code | 60 (the eight `char_traits` names) |
  | /Yu, the same headers without any STL header | 108 / 14 | 22 | 52 |
  | /Yu, everything through PagesH_ext.h (`<string>`) precompiled | 97 / 9 | none | 0 |

  In the applied form the dead `operator>>` / `getline` / `operator<<` of `<string>`'s tail call `size`,
  `operator[]` and eight `char_traits` members through imports as well (ten more names nothing live uses). In the
  full-PCH form GetSourceVersion waits for the PCH inline GetNetState and FormatRow needs one late-chain call to stay
  behind it; in the applied form no device is needed. Which of the two the original was is open (sh3exe-link.md,
  fableL13, item 2).
* **Not reached by these handles.** AI_SM_Actions and RadioReports are /Yu fits (fableL5, fableL7: one item per
  function); MineFields' head (`??_Gout_of_range` first, the tree node's constructor between the two `Place`) reads the
  same way: PCH items released between the TU's functions. MisNet was not opened.

## Three end sweeps in ListModelCtl; a header included behind the functions that do not need it; the PCH-creating object (2026-11-17, fableL14)

Probes: `E:\SH3\build\fableL14` (gone): `op.py` (the scratch tree's copy of a TU, optionally with a scratch PCH; code
COMDATs in emission order against the report addresses, every COMDAT compared with the unedited compile), `var.py` (a
variant as line replacements / whole-line moves of the real file, and the check that the edited real file is
byte-identical to it), about 45 compiles. Applied: ListModelCtl, RadioReports (partly), PageNetSession's PCH form.

* **ListModelCtl.obj (applied, FITTED; 2 -> 0, 32/32 byte-identical).** sh3.exe: in place up to `CNetChat::Clear`
  0x4af640; `TSaveMsg::GetObjectType` + its thunk; ConfigObject, AddLine, AddText, SetLineText; the TSaveNetMsg group
  (thunk, destructor, two `??_G`); the constructor with its on-demand virtuals and thunks, the destructor, OnReceive,
  RemoveLine; `??_GCNetChat`, Serialize. Read as an end phase it is three sweeps in file order, and the template
  items stand where ours has them too (the first pair at the head of the end phase, the group in front of the
  constructor that needs it). The functions of sweep 1 / 2 are exactly the users of header inlines (`SIDNet::IsNil`,
  `operator new` / `delete[]`, `GetMultiplayerMaster`), Assign .. Clear use none: the picture of a /Yu object. Five
  PCH header sets (menucontrols.h alone .. all five includes) defer some of them but never all (the count merge
  releases `operator delete[]` before RemoveLine is reached) and take `??_GCListModelCtl` out of place. Applied as
  late inlines on the last line: `LM_L1` (ConfigObject, AddLine, SetLineText; AddText follows AddLine by rule 2),
  the two-level `LM_L2` (OnReceive, RemoveLine: behind the constructor / destructor, which wait for the template
  group) and the three-level `LM_L3` (Serialize; `??_GCNetChat` then precedes it without a device).
  **The order in which the chain's links are defined on that line matters**: `L3, L3c, L3b` instead of `L3, L3b, L3c`
  put `??_GCNetChat` behind Serialize (one break).
* **RadioReports.obj: the group G is the place of SimData.h (applied, natural; 3 -> 2, 32/32 byte-identical).**
  sh3.exe has CTypeID's / CEarthCoords' in-class virtuals behind the four helpers IsAngleOutside .. IsSeaUnitClass.
  In-class bodies have their IL at the class, so the header that defines the classes was included there: the
  constructor and the four helpers need nothing of it (the class takes `CGameSim *` etc. by forward declaration).
  The file now has the class, the global, the constructor and the helpers in front of `#include "../SimData/SimData.h"`
  (whole-line moves, one line of forward declarations). Left: (a) `??_G` 0x4909f0 in front of CEarthCoords' pair
  (ours emits `??_GCTypeID` there; sh3.exe's is `??_GCEarthCoords` behind `AngleTo`, which needs `AngleTo` as an
  in-class body of SimData.h, fableL5: a shared header, MisNet's thunk batch; not tried); (b) the three TVector
  members. Measured for (b): an explicit instantiation of a member (`template TVector<sUnitContact*>::TVector();`)
  at the wanted place moves nothing (the IL stays at the TU end); as a /Yu object with the contact list and an
  inline `push_back` user in the PCH (three header orders) the constructor and `resize` are released together at
  the SimData.h jump (behind IsSeaUnitClass), `push_back` stays in front of SendContactReport as in sh3.exe. So the
  constructor one function into the object and `resize` twenty functions later are still open.
* **AI_SM_Actions.obj (measured, not applied; 3 breaks in every form).**
  * Late inlines: `A_L1` in `OrdersQueue::Execute`, PopOrder, PeekOrder and a two-level `A_L2` in the register
    constructor and the five late `Execute` give sh3.exe's tail exactly (.. Execute, PopOrder, PeekOrder, the
    constructor, the five `Execute`).
  * `OrdersQueue::IsKindOf` out of line in front of Reset is in place (0x5168a0); the constructor out of line there
    (the SoundCmd / CameraCmd form) also brings `InOutCmd::OnContextChanged` (sh3.exe: 0x516bd0, behind the action
    classes' lump). The constructor out of line behind QueueOrder, an out-of-line destructor, an early requester
    of `~InOutCmd`: `??_GOrdersQueue` / CreateInstance stay behind Report (they wait for the implicit `~InOutCmd`).
  * The break at the head is a binding: 0x516bb0 is bound to `??_GCAction@SME` (compiled at the head, discarded by
    the link) where the lump's `??_GCOrderAction` has the same bytes.
* **The object that creates a precompiled header carries what its users do not** (PageNetSession, applied;
  sh3exe-link.md fableL14 item 1). A /Yu object emits no COMDAT of its PCH's inline functions unless it uses them;
  the /Yc object (and a plain compile of the same header) emits them all. With everything through PagesH_ext.h
  precompiled PageNetSession.obj has the 97-byte `GetRowText` (the `c_str` import form) and none of the dead
  `<string>` COMDATs; `PageNetSession_pch.obj`, linked behind it, has the 48 dead COMDATs whose references load the
  52 msvcp71 names. FormatRow needs one late inline (`NS_L1`) to stay behind GetSourceVersion, which waits for the
  PCH inline `NetStateS`.

## The end phase is a loop of passes over one list; template members interleave with the functions that wait for them (2026-11-17, fableL15)

Probes: `E:\SH3\build\fableL15` (gone): `op.py` (a private copy of the source tree, synced from the real one before
every run; a variant is a Python `edit(T)` of the copy; the copy's TU compiled with sh3match's flags; code COMDATs in
emission order against the report addresses; every COMDAT compared with the unedited compile, names, bytes and
relocation targets), `tgt.py` (the original address of every external a byte-identical function names), about 60
compiles. Applied: Terrain (4 -> 0), Locations (1 real break -> 0), AI_SM_Actions (3 -> 2). Measured, not applied:
the rest of AI_SM_Actions, MineFields.

* **The model that fits every probe of this pass** (a description of the output, not read from the compiler's
  code). The compiler keeps one pending list in IL order: the TU's functions
  in file order, then the generated functions and the template members (IL at the TU end). It walks the list again
  and again; a function is compiled in the walk in which every body it expands or calls has been compiled, also
  earlier in the same walk. So an object's tail is `walk 2 functions | walk 2 template members | walk 3 functions
  | walk 3 template members | ..`, and "template members in the middle of an object" need no precompiled header:
  they are the members whose callees were compiled one walk earlier, standing between the functions of two walks.
  Terrain.obj in sh3.exe is exactly that: `.. FindForest, CTerrainSector ctor, ??_G x2 | _Inc | ~CTerrain, Clear,
  CreateSectors | find | PlaceLocations .. Update` (`_Lbound` .. `_Inc` are walk 2, `lower_bound` / `find` walk 3).
  * *A late chain of depth n moves its user n walks* (measured 1 .. 7 on Locations' Clear: depths 1 .. 4 leave it in
    front of the tree's `insert`, 5 and 6 put it behind `insert` / `erase`, 7 behind Load; on Terrain depth 1 and
    2 are one and two walks).
  * *A function that waits is emitted at its file position inside its walk*, so one device per walk is enough when
    the file is in address order.
* **A dead reference makes a function wait for a template member, and dates the member's request.**
  `if (0) insert(value_type(0, 0));` at the head of `CLocations::Clear` (no code, no new COMDAT, every function
  byte-identical): Clear is compiled in the walk behind the tree's `insert`, as in sh3.exe (0x50d260 insert, 0x50d2d0
  erase, 0x50d390 Clear). The same with `erase(begin(), begin())` puts Clear right too but the range `erase` in front
  of `insert`: **template members of one walk come out in request order**, and a dead reference is a request.
* **An explicit instantiation moves nothing** (`template class TVector<CForest *>;` in front of the first function
  or in the header: the members, five more of them, stay in the end block; fableL14 had measured it for one member).
  **A requester in a precompiled header moved nothing either** in two forms (an uncalled inline that uses the
  members; a struct with the vector as a member and an in-class constructor), Terrain.cpp as a /Yu object of its
  includes through Terrain.h: fableL5's "PCH-requested members are released between the functions" was not
  reproduced here.
* **Where `??_GX` is requested, and how it waits.** With the class's constructor an out-of-class `inline`
  definition, `??_GX` stands in the list at that definition (not at the class); with the destructor a
  `__forceinline` defined on the file's last line, `??_GX` (which expands it) waits one walk and is emitted at that
  list position in the next. Terrain: `??_GCLocationRef` 0x5096c0 behind `??_GCTerrainSector` 0x509670 and in front
  of `_Inc` needs both (constructor defined behind CTerrainSector's; in-class it is at the head of the object; with
  a late class `operator delete` on the chain instead it comes out behind `_Inc`, at the end of the walk's template
  members).
* **Terrain.obj (applied; 38/38 byte-identical, 4 -> 0 order entries, FITTED where marked).**
  (1) natural: GetClassID / IsKindOf of CTerrainSector and CLocationRef are out-of-line definitions at their
  addresses (behind IsFlat, behind the CForest constructor; fableL12's reading). (2) FITTED: CLocationRef's
  constructor as an inline of Terrain.cpp behind CTerrainSector's constructor, its `__forceinline` destructor on
  the last lines. (3) FITTED: `Ter_L1` (one walk) in the CTerrainSector constructor, the two-level `Ter_L2` in
  `~CTerrain`, Clear and CreateSectors; the CTerrain constructor .. FindForest wait for the vector's members
  without a device. The four functions with a device all use `new` / `delete`; what they wait for in the original
  is not known. Env, SunHalo, scene, NavMap, GameInfoSensor (the other users of Terrain.h through scene.h) have
  the unedited compile's COMDAT sequence.
* **Locations.obj (applied, FITTED: the dead reference above).** The report keeps two order entries (0x50d030,
  0x50d0d0): they are the `__ehhandler` funclets of `.text$x` standing between `.text` functions in sh3match's
  list, not breaks (fullcheck orders `.text` only). MineFields' entries 0x50bbc0 / 0x50bc60 are the same artefact.
* **MineFields.obj (measured, not applied; 4 real breaks).** sh3.exe has every tree member in front of Clear x2,
  AddLine, `CNets::Load`, `~CMineFields`, `CMineFields::Load`, `~CNets`, the constructors: one last walk in which
  the file is in exactly that order. The dead reference in the two Clear and the file in that order would give the
  tail but for `CMineFields::Load` (compiled a walk before `~CMineFields`, which waits for `~multimap`). The head
  is not reachable with these handles: `??_Gout_of_range` 0x50b660 as the object's first function and the node
  constructor 0x50b700 between the two Place.
* **AI_SM_Actions.obj (measured; two breaks left in every form).**
  * `OrdersQueue::IsKindOf` out of line in front of Reset + fableL14's tail chains (`A_L1` in
    `OrdersQueue::Execute`, PopOrder, PeekOrder; the two-level `A_L2` in the register constructor and the five late
    `Execute`): the object is sh3.exe's from GetStation to the end except the group in front of the action
    classes' lump: ours `Report | CreateInstance, OnContextChanged, Update, ??_GOrdersQueue | lump`, sh3.exe
    `??_GOrdersQueue, CreateInstance | Report | lump | OnContextChanged`.
  * With OrdersQueue's constructor a plain out-of-line definition between QueueOrder and Report (the SoundCmd /
    CameraCmd form) the constructor is compiled in place, `OnContextChanged` follows it, and the tail of walk 1 is
    `??_GOrdersQueue, CreateInstance, lump`: sh3.exe's adjacency, with Report on the wrong side and
    `OnContextChanged` 0x516bd0 in front instead of behind the lump. A plain destructor next to it or an uncalled
    inline that requests `~InOutCmd` earlier: worse (the group goes to walk 2 or splits); a struct derived from
    InOutCmd with in-class constructor / destructor in front: no change.
  * Applied of all this: `OrdersQueue::IsKindOf` out of line (natural) and a binder name marker for 0x516bb0
    (`??_GCOrderAction`, not the head's dropped `??_GCAction@SME`): 3 -> 2 order entries, 29/29.
  * 0x516bd0 has a second witness: the fold group of the 3-byte `ret 4` functions survives in this object in
    sh3.exe, so AI_SM_Actions.obj is the first definer of one of them, and no function of our object is (MenuCmd.obj
    defines `InOutCmd::OnContextChanged` first). An `OnContextChanged` of OrdersQueue's own is the candidate; where
    its body stands is what the order would have to say, and no form tried puts it behind the lump.

## A fold survivor's address dates an out-of-line body; pointer-tied thunk batches are a hash of the heap; probe trees need the build path's length (2026-11-17, fableL16)

Probes: `E:\SH3\build\fableL16` (gone): `op.py` (one TU of a tree copy compiled with sh3match's flags; code COMDATs
in emission order against the report addresses; every COMDAT compared with another compile by name, bytes and
relocation targets, static and string-literal targets by content), `cmpall.py` (the same over every TU of two
trees), `thk.py` (MisNet's thunk order under padding), `xr.py` / `vt.py` (every dword and rel32 of the image that
names an address), about 480 compiles. Applied: MapTools.h / NavMap.cpp, AI_SM_Actions, gameinfo, Game.cpp (one
line). Measured, not applied: MenuUtils, menubase, MisNet.

* **A probe tree must have a root path of the build path's length.** A copy of the source tree under
  `E:\SH3\build\<agent>\tree` compiles every function byte-identically, but pointer-ordered output differs from the
  real tree's: MisNet's fifteen `??_E` adjustor thunks and gameinfo's four came out in another order (gameinfo's
  looked like a gain of one order entry and was the path). With the copy's root exactly as long as
  `E:\ubi_projects\silenthunter_root` (33 characters: `E:\SH3\build\fableL16\treeV_33chr`) both orders are the real
  tree's, and 13 control TUs compared COMDAT for COMDAT (a fourteenth, gameinfo, was being edited by fableS14). fableL15's note "probe compiles on a tree copy differ in a
  `__FILE__` literal" is the same path seen from the other side (the literal's name encodes its text; compare such
  targets by content with the root replaced).
* **Where a fold group's survivor lies is where an out-of-line body stood.** link keeps one member of a fold
  group at its own place, so a survivor between two functions of the object's own text is a function *defined
  there*, under a name no earlier object defines.
  * gameinfo.obj: the 5-byte `xor al, al / ret 4` at 0x4e1a10 is named only by the listener slots (three of
    `??_7CGameEventListener` 0x523490 in PageEffects' `.rdata`, two of CPageEffects' and two of CGameInfo's
    listener vftable 0x52ed84; no call, no other dword) and lies between `GetValue1feaa0` 0x4e1a00 and
    `IsPlayerAtSurface` 0x4e1a20. So CGameInfo overrides `OnEvent2` / `OnEvent3` with out-of-line bodies there
    (applied: one line; the in-class form of the same override compiles them with CGameInfo's in-class group at
    0x4e45xx, the wrong place). The group's survivor is gameinfo.obj's in the exact-array link as in sh3.exe.
    **sh3match binds 0x4e1a10 to `?OnEvent2@CGameEventListener` all the same**: the base's copy has the same bytes,
    the same first source line by `function_lines`' pattern (the class prefix is optional) and a lower COMDAT
    index, and no marker can separate two symbols with one member name. A report gap, not a break.
  * AI_SM_Actions.obj: the 3-byte `ret 4` at 0x516bd0 between Report 0x516b20 (+ the action classes' lump) and
    `OrdersQueue::Execute` 0x516be0: `OrdersQueue::OnContextChanged` out of line behind Report (applied; the
    object no longer compiles `InOutCmd::OnContextChanged`, which MenuCmd.obj defines first).
* **Base-class virtuals without a body: read the base vftable's slots.** A vftable whose address a matched
  constructor names holds either `__purecall` or a function; CMapTool's 0x529488 and CMapView's 0x529198 hold fold
  survivors (`IsBusy { return false; }`, `Cancel {}`, `Draw(void *) {}`, `Release {}`, `GetRange { return 1; }`):
  in-class bodies (applied; MapTools.obj + 2 COMDATs, NavMap.obj + 3, every other COMDAT byte-identical and in
  the same order).
* **MisNet.obj's thunk batch is not reachable (stopping record).** The fourteen `??_E?$TMisNetMsg<N>` adjustor
  thunks of the object's range stand in sh3.exe as `77 71 70 7c 72 7b 78 7d 76 79 75 74 7a 73` (class ids, by
  address), in ours as `7c 7a 76 71 70 73 79 74 75 7d 78 7b 77 (6f) 72`. `struct MNP_k;` declarations for
  k = 0 .. 39 behind the includes change nothing; in front of `#include "MisNet.h"` **every one of 399 padding
  amounts gives another permutation** (399 distinct of 399; the longest common subsequence with sh3.exe's order
  is distributed as for random permutations: 3 .. 9 of 14, mode 5). The order is a hash of the class objects'
  heap addresses; one neutral change redraws it, and the chance of sh3.exe's draw is 1 / 14!. No source form is
  a candidate: a link of MisNet.obj as a whole member would need the batch's sections permuted behind the
  compiler (a layout device, not built). The object's other report entries are not breaks: the `TMisNetMsg<0x6f>`
  members are MisUnits.obj's (first definer), and 0x4c5d00 / 0x4c5e90 / 0x4c4d60 are fold survivors bound under
  the 0x6f instance's names.
* **MenuUtils.obj (measured, not applied: it is a default full member).** `#include <math.h>` at the head
  compiles the dead `_floorf` / `floor(float)` there and the object names `floor` before `isspace` / `isdigit`;
  sh3.exe's link loads it behind them. With the include behind ParseIntList (in front of SplitDegrees, the first
  user; every COMDAT byte-identical, the four math inlines move) the exact-array link has 701 instead of 700
  load-sequence elements in common order, 257 instead of 260 IAT slots off and one name less out of order. **The
  default build goes to 687,345 bytes with it** (the import slots move and two fold groups flip, `IsKindOf` and
  `MUList`): its fitted import order and fold survivors include MenuUtils.obj's present symbol order. The form
  is right for the exact array and waits for a default build that does not depend on the fit.
* **menubase.obj (measured, not applied).** `MenuTimerController`'s in-class constructor is compiled at the head
  and introduces the vftable's `sController::GetClassID` there; sh3.exe's link loads that name behind
  CreateMoveController's `sKeyController::CreateKeys`. As an `inline` of menubase.cpp in front of
  `MenuTimerController::Action` (the only user, `MenuItem::SetAnimation`, is behind it) every COMDAT is
  byte-identical, the dead constructor and `??_GMenuTimerController` move, and the import model has one name less
  out of order. But menubase.h without the body (seven lines replaced by a declaration and six comment lines)
  **changes eight other objects** (PageComLobby, PageComMain, PageDeckgun, PageNetClassament, PageNetLobby,
  PageNetResults, PageNetSession: COMDAT order; PageTorpedo: `Message` changes too; the control compile without
  the header edit has none of them): heap ties again. A shared header cannot take it.
* **Game.obj: `??_H` and CDummySlot's implicit members stand in front of AttachToSlots (applied, FITTED).**
  sh3.exe has the vector constructor iterator at 0x402ff0 between LoadFonts and AttachToSlots (four other objects
  call it: Game.obj is its first definer) and loads sAutoPointer's constructor / destructor behind RenderMenus'
  `sCamera::activeCamera`. The slot tables are defined behind the page registry (initializer order), so their
  implicit constructor / destructor and the iterators were requested earlier by something else; a never-called
  `inline void Game_SlotsRequest() { CDummySlot s[2]; }` there does it (an uncalled inline is a request). Report
  order entries 7 -> 6, import names out of order 7 -> 5, every COMDAT byte-identical. `new CDummySlot[2]`
  instead adds `??_V` and `??_ECDummySlot` (worse). The first table's atexit thunk 0x51be60 is then the first of
  the four instead of the last of the object (sh3.exe: the last of the four; one entry either way).
* **Read, not solved.** Game.obj's other five names (`~CMenuRuntimeClass`'s imports belong behind
  CreateCameraManager: the destructor is an in-class body of menuruntime.h, a shared header); PageGame (sh3.exe
  names `ProjectToViewport`, `VectorInverseTransform` and `QuatToColor` before the sweeper classes' sVirtual
  imports and `FastNormalize` behind them: a dead inline at the head that uses the first three, not DrawPlayerName
  alone); PageLoading (`??1sCamera` first); MisEvTrigObj (`FindObjectiveByName` before CheckZoneTrigger, the
  object's first function); scene (CSceneSector's vftable imports late, its base constructor later still).
  RadioReports: 0x4909f0 is bound to `??_GCTypeID`, and `??_GCEarthCoords` has the same bytes and relocations;
  binding it to the second moves the break and does not remove it (sh3.exe: `AngleTo` in front of it).

## link follows the section table; local COMDATs in fullcheck's span; a tie-break for twins defined at the annotation (2026-11-17, fableL17)

Probes: `E:\SH3\build\fableL17` (gone): `op.py` (a tree copy with a 33-character root; one TU or every TU
compiled with sh3match's flags; every section compared with another compile by COMDAT symbol, bytes with the
relocation fields zeroed, and relocation targets as symbol + addend, static targets by content, path literals by
text), `probehook.py` (the real default relink and the exact-array link with chosen TUs compiled from the tree
copy), `permsec.py` (kept: tools/permsec.py).

* **link lays an object's COMDATs out in section-table order.** MisNet.obj with the forty-byte section headers
  of its fourteen `??_E?$TMisNetMsg<N>` adjustor thunks permuted among their own slots (symbols and associative
  aux records renumbered; symbol-table order, raw data and file length untouched: `tools/permsec.py`) links in the
  exact array with the thunks at consecutive addresses in the order given, `77 71 70 7c 72 7b 78 7d 76 79 75 74
  7a 73`, sh3.exe's. Neither the symbol-table order nor the raw-data order has to move. This is the device a
  whole-object link of MisNet would need (fableL16's stopping record: the order is a hash of heap addresses);
  it is designed and measured, not wired into a layout (docs/sh3exe-link.md, fableL17, item 5).
* **A local (static) function COMDAT counts in fullcheck's span.** game/gameinfo.cpp became all MATCH (fableS15)
  and its object "ended" 0x532 bytes behind the member: twelve `static inline` / `static __forceinline` helpers
  that are expanded everywhere still leave a COMDAT each, and a COMDAT without an external name has no report
  address to exclude it by. Without `static` they are external ANY COMDATs nothing references (dropped by link,
  skipped by fullcheck); every other COMDAT of the object is byte-identical and in the same order (the form
  of fableL12's WaterObject helpers, Sea, font). gameinfo's row now fails on order only: the four `??_E`
  adjustor thunks (0x4e45b0 x3 behind `GetID`, 0x4e42e0 behind `~CGameInfoMsg`) stand with CGameInfo's in-class
  virtuals in sh3.exe and in the end phase in front of `??_GCGameInfo` in ours. Not solved.
* **A probe tree is not the real tree for gameinfo's thunks, even with the 33-character root.** On
  `E:\SH3\build\fableL17\treeV_33chr` gameinfo.obj's four thunks come out as `GameInfoMsg, GameInfo x3`, on the
  real tree as `GameInfo x3, GameInfoMsg` (every other COMDAT of all 169 TUs equal, MisNet's batch included). A
  variant of that TU is measured against a baseline compiled on the same copy, and its thunk order is checked
  on the real tree right after the edit (sh3match into a private report directory).
* **sh3match: a last tie-break for byte-identical twins.** Among exact candidates equal in relocation
  consistency, literal contents, foreign ownership, reference and line distance, the one whose class-qualified
  definition (`Class::member(`) stands 1 - 3 lines below the annotation wins over one that only shares the member
  name (`resolve_ties`' `defined_here`). It binds gameinfo's 0x4e1a10 to `?OnEvent2@CGameInfo` (fableL16's
  out-of-line override) instead of the base's `?OnEvent2@CGameEventListener`; measured over all 169 TUs before
  and after: no other binding, status or order entry moves.
* **Not opened in this pass** (items 3 and 4 of its brief): the import objects (PageGame, PageLoading,
  MisEvTrigObj, scene, PageNetSession, Game's five names, the six msvcr71 phantoms) and the order of MineFields,
  AI_SM_Actions' last two, CrewAI, menucontrols, PageUboat. For MisEvTrigObj the reading is one uncalled inline
  in front of CheckZoneTrigger that names `FindObjectiveByName` (the form of CampaignRadioMessages'
  `SetReportTimer`); it was not applied: nothing but the import order says the function exists.

## The first deleter waits; a vftable in `.rdata` dates a constructor in the deferred part; adjustor thunks follow a PCH-inline destructor (2026-11-17, fableL18)

Probes: `E:\SH3\build\fableL18` (gone): `op.py` (tree copy with a 33-character root; `comp` / `ord` / `cmp` / `imp`:
one TU compiled with sh3match's flags, code COMDATs in emission order against the report addresses, every COMDAT
compared with another compile by name, bytes with the relocation fields zeroed and relocation targets),
`fullarray_imports.py --over member=obj` for the import order of a probe object, about 60 compiles. Applied:
PageGame, MisEvTrigObj, PageNetSession, scene. Measured, not applied: PageLoading, gameinfo, scene's sector class.

* **The first function that deletes an object of a class with a non-virtual destructor waits one walk.** `delete p`
  makes cl generate a local `??_GX` on demand; the function that asks first is compiled a walk later (the `??_G`
  come out at its file position, the function itself at the end of the object), a second user is compiled in
  place. PageGame.obj: `Refresh` 0x44c1e0 (three `delete` of the overlays) stood last; sh3.exe has it in front of
  `Action` 0x44c460 and loads its `LoadCurrentSettings` in front of Action's `GetLibrary`. A never-called inline in
  front of it that deletes the three pointers (a request; no COMDAT of its own) puts Refresh in place, every
  COMDAT byte-identical (applied, FITTED: `PG_Req`; the report's order entries 2 -> 1). A *called* inline helper
  around the sequence waits itself and is too large to expand: Refresh and the destructor change.
* **PageGame, what is left.** (1) `??_G` 0x44c1c0 between GetMultiplayerValue and Refresh: ours has
  `??_GCChildSweeper` / `??_GCMessageFinder` at the end of the object. As a /Yu object of PageGame.h the PCH leaves
  and `??_GCMessageFinder` are released behind `CChildSweeper::Message` (one function early) and `??_GCChildSweeper`
  stays last; the Pages StdAfx.h clashes with the TU's views. (2) sh3.exe names `ProjectToViewport`,
  `VectorInverseTransform` (and `QuatToColor`) in front of the first `sVirtual` import of the object and
  `FastNormalize` behind `Sweep`: a dropped COMDAT at the head that uses the first two without `FastNormalize`,
  i.e. an inline world-to-viewport helper that a function of the object expands. `DrawPlayerName` 0x44c860 (a DIFF
  row, esi / edi swapped; not this pass's to edit) is the only user of both imports: its body written through such
  a helper is the candidate for the import order and possibly for the row.
* **A called inline at the head names an import first (MisEvTrigObj, applied).** `inline CObjective*
  FindObjective(CMission*, const char*)` in front of the first function, used by DoObjectiveEvent and
  UpdateTriggers: both byte-identical, one dropped 15-byte COMDAT at the head, `FindObjectiveByName` loaded in front
  of CheckZoneTrigger's `FindMapZoneByName` as in sh3.exe. (fableL8's helper changed both users; the shape that
  does not is the plain two-argument forwarder.)
* **Members of a header template are compiled at the end of walk 1; an explicit specialisation defined in the TU
  with a late call is compiled where the TU wants it (PageNetSession, applied, FITTED).** The creator's
  constructor / destructor (`TObjectCreator<CGameSettingsMessage, 0x8106>`, IMessageNet.h's in-class bodies) came
  out in front of every function of the object and named `Register` / `~IObjectCreator` / `UnRegister` in front of
  `GetInterface@CMessage`; sh3.exe loads them behind it. Declared as specialisations next to the existing
  `operator delete` one and defined (same bodies + `NS_L1()`) behind the message classes' members, they are compiled
  behind the `TNetSessMsg` constructor: 61/61, 0 order entries, every COMDAT byte-identical. Defined at the
  declaration with a deeper chain instead, `??_G` of the creator leaves its place (its list position is the
  destructor's definition).
* **A deferred `??_G` sorts at its class's constructor definition, and the image's `.rdata` says which class it is
  (scene, applied).** The implicit-destructor `??_G` of CSiblingSwitch and of CSceneNode are byte-identical; the
  survivor 0x4d7fc0 stands between CreateFigure and LoadScene. It is slot 0 of CSceneNode's vftable 0x52d988, and
  that vftable lies between CreateFigure's and LoadScene's literals in the image: **CSceneNode's constructor was
  compiled there, in the deferred part**, and CSiblingSwitch's (vftable between ReportLoadErrors' and SetupSky's
  literals, fableL6; sObject's slot imports behind SetDefaultMaterial's `ReplaceMaterial`) in place in front of the
  class's `Action`. Applied: CSiblingSwitch's constructor defined in front of Action (natural); CSceneNode's in
  front of LoadScene with a late call (`Sc_L1`, FITTED: without it the constructor is compiled at the head of the
  object and names sObject's slots first); a binder marker for 0x4d7fc0. 47/47, 0 order entries, every COMDAT
  byte-identical, import names of the object out of order 5 -> 4. Measured on the way: the two `??_G` come out at
  the list position of their constructors' definitions inside the sweep (`.. Message, ??_G (line 1214), ??_G (line
  1445), Answer`), and a never-called inline that constructs the class is no request for it.
* **scene's CSceneSector (4 names; read, not solved).** sh3.exe names sSectorAlignedBox's three slots, then
  `Answer`'s `GlobalFind .. AddVisibleSectorID`, then `??0sSectorAlignedBox`, then `Answer@cEngAnswer`: one function's
  list (vftable slots first, the base constructor at its place of use), i.e. `CSceneLoader::Answer` expands the
  constructor and **no standalone copy of the constructor was compiled in front of it**. Every form compiles one:
  the out-of-class `__forceinline` (at its definition, walk 1) and the in-class `__forceinline` (at the class);
  Answer waits for the body it expands, so the copy cannot follow it either.
* **PageLoading (read again, not solved).** The image's `.rdata` has the object's order `"SoundMgr"`, the three
  CLoadingPage vftables, `"DataSize"` (Finish): the destructor (a vftable user that names `??1sCamera`) was
  compiled in front of Finish, and `??_GCLoadingPage` 0x4933e0 (97 bytes, the destructor expanded) behind the
  constructor. Forms: in-class or out-of-class `inline` destructor: compiled behind `??_G`, which then calls it
  (31 bytes), also with a never-called inline that calls it by its qualified name; requested by an unreferenced
  plain function at the head: the destructor, the vftable's virtuals and `??_G` (97 bytes) all stand at the head
  (one break); the same with a late class `operator delete`: `??_G` goes to the end of the object. What keeps
  `??_G` behind the constructor while the destructor is compiled at the head is open.
* **gameinfo.obj's four adjustor thunks: a /Yu object (measured, not applied).** With gameinfo.h precompiled
  (`/Yc` of the TU's includes) **`??_ECGameInfoMsg` (W3) stands right behind `~CGameInfoMsg` 0x4e42a0 as in sh3.exe**
  (0x4e42e0), independent of any volume on the TU side (0 .. 2000 empty inlines behind the include, 10 .. 300
  inlines with bodies in front of ResetMessages): an adjustor thunk follows its class's destructor when the
  destructor is a PCH inline (compiled on demand), and stays in the batch at the end of the TU text when the
  destructor is a function of the TU. With gameinfo.h on the TU side (PCH through gameinfo_decls.h) all four are in
  the batch as in the plain compile. So sh3.exe's three CGameInfo thunks 0x4e45b0 behind `~CGameInfo` 0x4e4460 and
  its in-class virtuals say the same of `~CGameInfo`: a body the PCH held. As an inline of a TU-specific PCH header
  it is compiled on demand, but where `??_GCGameInfo` asks for it (behind the constructor 0x4fdda0: virtuals, the
  three thunks, `??_G`, the destructor), not at 0x4e4460. Costs of the /Yu form as measured: the PCH leaves
  (`??_GCMsgRecord` 0x4db650 first) are released behind the 12th function unless about 2000 function bodies stand
  on the TU side behind the include (60 are not enough); `~CGameInfo` is 305 instead of 304 bytes and, with the
  destructor in the PCH, QueueMessage's ordinal pin moves (the text in front of the PCH include is skipped). Not
  applied: gameinfo.h is shared by twenty files, and what requests `~CGameInfo` between RegisterIDs and Insert is
  not found.

## A function's literals and vftables are emitted last use first; an inline is expanded uncompiled along the dropped edge of a call cycle; the place of a `??_G` in the list is the constructor's definition (2026-11-18, fableL19; scene applied)

Probes: `E:\SH3\build\fableL19` (gone): `op.py` (a tree copy with a 33-character root; `comp` / `ord` / `cmp` / `rd` /
`syms`: one TU compiled with sh3match's flags, code COMDATs in emission order against the report addresses, every
section compared with another compile by COMDAT symbol, bytes with the relocation fields zeroed and relocation
targets, the data sections in section order, the undefined externals in symbol order), `dw.py` / `xr.py` (dwords of
the image, named; every place that holds an address), about 25 compiles of scene.cpp. Applied: scene.cpp.

* **The `.rdata` COMDATs of one function stand in the object in reverse order of first use in its code, vftables
  included.** `~CGameSim`: `"Activate/deactivate .."` (line 284), `??_7CGameSim`, `"VIDEO"`, `"HideParticlesNearView"`
  (line 280; the two pushes are scheduled in front of the vptr store). So **a vftable inside a function's run of
  literals says that this function was the first compiled code to name it**: no copy of the class's constructor
  was compiled in front of it. sh3.exe's scene range has `??_7CSceneNode` 0x52d988 between `"Game = 0x%08X\n"` and
  `"Scene"` (LoadScene: the `new CSceneNode` of line 589 lies between the two uses) and `??_7CSceneSector` 0x52dde8
  between `"This file must not have lights.\n"` and `"Tu"` (Answer). fableL18's reading "between CreateFigure's and
  LoadScene's literals" was one function off (the vftables of the object now stand in sh3.exe's order; the
  `.rdata` total of the exact-array link did not go down with it, see docs/sh3exe-link.md, fableL19).
* **The import order says the same.** A function's externals are written vftable slots first, then last use first.
  sh3.exe loads `InSector / IsKindOf / GetClassID@sSectorAlignedBox`, then Answer's names, with
  `??0sSectorAlignedBox` between `AddVisibleSectorID` (line 1577) and `Answer@cEngAnswer` (line 1567): one function's
  list. A standalone constructor in front of Answer names the base constructor first (our four names out of order).
* **Every plain form compiles the copy of an inline in front of the function that expands it** (fableL18's stop):
  a caller waits for the body it expands; a local class of the function, an in-class or out-of-class
  `__forceinline`, a late call inside the constructor (the caller then waits one walk more) all give
  `copy .. caller`.
* **Along the edge of a call cycle that c2 drops, the inline is expanded without having been compiled.** c2 orders
  a cycle by a depth-first walk whose roots are taken in reverse IL order (the Multiplayer note of 2026-11-10); the
  back edge is dropped, and the function at its tail is compiled first *with the callee's IL expanded*. Measured:
  `inline void Sc_L2(CSceneLoader *p) { if (p) p->CSceneLoader::Answer(0, 0, 0); }` and the constructor
  `{ Sc_L2(0); }` defined behind Answer, **the constructor the last of the three in the file**: the walk enters the
  constructor first, reaches Answer through `Sc_L2`, drops Answer -> constructor, and the object is `Answer`
  (byte-identical, the constructor expanded, the vftable in its literals, its imports one list), `Sc_L2` (20
  bytes, dead), the constructor's copy (dead), `??_GCSceneSector`. With `Sc_L2` defined behind the constructor the
  walk enters `Sc_L2` first and the copy is compiled in front again (the edge constructor -> `Sc_L2` is the one
  dropped: the constructor then has `Sc_L2`'s body folded in without `Sc_L2` compiled). `if (0)` instead of
  `if (p)` is no edge (c1xx folds it); the argument 0 folds the call away in every user, so no user changes.
* **The end phase is one list in file order, walked again and again (fableL15's model, confirmed here with seven
  forms), and a caller waits for every callee defined behind it, inline or not.** scene.obj: walk 2 is `~CGameSim
  (line 278) .. Message (1010), ??_GCSiblingSwitch, Answer (1504)`, walk 3 `the constructor (26), PlaceEquipment
  (111), CreateUnitObject (224)`: what looked like "four sweeps, each headed by its `??_G`" (fableL6) is two walks
  of the file. A late inline defined at the end of the file and called through one more inline puts its users
  into the *next* walk at their file positions (measured: the five loaders behind CreateUnitObject).
* **An implicit-destructor `??_G` stands in the list where its class's constructor is defined, and it is emitted
  there only if a vftable user has been compiled; otherwise right behind the first one.** `??_GCSiblingSwitch`:
  constructor defined behind Message -> between Message and Answer; in front of LoadScene -> between CreateFigure
  and LoadScene (sh3.exe: 0x4d7fc0). `??_GCSceneNode` with its constructor in front of LoadScene and LoadScene the
  first vftable user: right behind LoadScene. So sh3.exe's 0x4d7fc0 is CSiblingSwitch's copy (CSceneNode's, behind
  LoadScene, is folded into it), and **CSiblingSwitch's constructor stands in the file between CreateFigure and
  LoadScene while being compiled in place between SetTexture and the class's `Action`** (its vftable between
  ReportLoadErrors' and SetupSky's literals): the block AddLoadError .. `CSiblingSwitch::Action` stands in the
  source between CreateFigure and LoadScene. The in-place functions come out in front of every deferred one
  wherever they stand, so the move changes nothing else, with one exception that is a finding of its own:
  LoadObjectLibrary then has `ReportLoadErrors` in front of it and nothing left to wait for; in sh3.exe it waits,
  because it uses the helper `LoadLoggedQuiet` (defined behind it) where our source had the helper's four lines
  written out twice (byte-identical with the helper).
* **scene.obj (applied; 47/47 byte-identical, 0 order entries, fullcheck OK, import names out of order 4 -> 0,
  the vftables in sh3.exe's `.rdata` order).** Natural: the file order (AddLoadError .. `CSiblingSwitch::Action`
  between CreateFigure and LoadScene), `LoadLoggedQuiet` in LoadObjectLibrary, 0x4d7fc0 bound to `??_GCSiblingSwitch`.
  FITTED: `Sc_L3` (CSceneNode's constructor behind LoadScene) and `Sc_L2` (CSceneSector's behind Answer); what
  closes the two cycles in the original source is not known (a precompiled header's on-demand inline, compiled
  behind its first user, would give the same picture). fableL18's `Sc_L1` is gone.
* **Read, not solved.** PageLoading: sh3.exe's `??1sCamera` is the object's first new Kernel name (in front of the
  constructor's `Action@sRefTarget`) and its three vftables stand in front of Finish's `"DataSize"`: a vftable
  user compiled at the head that did not request `??_G` and the vftable's virtuals (they follow the constructor
  0x493160): the request is c1xx's (where a body that names the vftable is parsed), the `.rdata` place is c2's
  (the first compiled code that names it), and no form found separates the two. Game.obj's five names
  (`~CMenuRuntimeClass` behind CreateCameraManager with the other header inlines 0x403de0 ..): not reached by a
  cycle (the destructor is a header body no function of the object expands).

## Header order dates the exception classes' `??_G`; walks read from both ends; a class `operator delete` delays `??_G`, a late call delays `DeleteMe`; an explicit instantiation is an early vftable request; `.rdata` dates a dropped constructor copy (2026-11-18, fableL20; MineFields and AI_SM_Actions applied)

Probes: `E:\SH3\build\fableL20` (gone): `op.py` (tree copy with a 33-character root; `comp` / `ord` / `cmp` / `rd` /
`syms` as before, `cc` = compile + order + comparison with the copy's baseline object), `dv.py` (a variant built
from the real file: late-inline chains or raw statements behind the `{` of named functions, text replacements in
the TU and its header, line count kept), `dw.py` (dwords of the image next to the exact-array link's, with the
link map's names), about 45 compiles of MineFields.cpp and 20 of AI_SM_Actions.cpp. Both objects: 0 order entries
that are breaks, every reported function byte-identical.

* **`??_G` of `<stdexcept>`'s classes waits for the engine's inline `operator delete`, and does not when that
  inline is defined first.** MineFields.obj's first function in sh3.exe is `??_Gout_of_range` 0x50b660. With
  Locations.h (`<map>`, then Kernel.h) the three `??_G` of logic_error / length_error / out_of_range are compiled
  one walk late (they call an inline defined behind their classes); with `#include "../Kernel/Kernel.h"` in front
  of Locations.h they are compiled at their header position, in front of the TU's first function. No function
  changes. Natural: an include order.
* **Under /Yu the same three and the tree's node constructor are PCH items released behind the first TU
  function** (`f1, ??_Gout_of_range, node ctor, f2` with Kernel.h first in the PCH; `f1, node ctor, f2, ??_G` with
  `<map>` first), whatever stands on the TU side (0 .. 40 empty inline bodies in front of the first function move
  nothing; moving SimData.h / Utils.h to the TU side releases later, not earlier). sh3.exe's `??_G, f1, node ctor,
  f2` is not a /Yu picture; it is the plain compile's with the second function one walk late (next item).
* **A walk is `functions that are ready, in file order | the generated / template members that are ready`, and
  what looks like "a template member between two functions" is the boundary of two walks.** MineFields' plain
  compile: walk 1 `Place, Place | pair .. node constructor .. _Construct`, walk 2 `(??_G x3) | _Lrotate .. erase(it),
  the copy constructor`, walk 3 `Clear x2 | insert, erase(it, it) x2, _Tidy`, walk 4 `AddLine, Load, Load |
  ~_Tree, ~multimap, the map's constructor`, walk 5 the destructors and constructors. sh3.exe: `??_G | Place |
  node ctor | Place | _Lrotate .. erase(it, it) | Clear, Clear, AddLine, Load, ~CMineFields, Load, ~CNets, the
  constructors`: `CMineItem::Place` is one walk late (so walk 1's members stand in front of it), and everything from
  Clear on is one last walk in file order.
  * A late-inline chain in a function does not move it past template members it does not name (depth 1 .. 4 in the
    two Clear, AddLine and the two Load: no change); **a dead reference does** (fableL15): `if (0)
    insert(value_type(0, 0));` puts Clear behind `insert` and the range `erase`, and `if (0) { MineMap m; }` in
    `CMineFields::Load` makes it wait for the map's destructor as `~CMineFields` does (they then come out in file
    order).
  * Applied (FITTED where marked): Kernel.h first (natural); the two Clear in front of AddLine (natural: address
    order; needed); `MF_L1` in `CMineItem::Place`, the dead references in the two Clear and in
    `CMineFields::Load` (FITTED). 27/27, report order entries 6 -> 2 (the two left are `.text$x` funclets, not
    breaks), one dropped COMDAT more (`MF_L1`).
* **AI_SM_Actions.obj read as four walks of its file.** The register constructor's `__LINE__`s (36 .. 45) say it
  stands in front of every function, and sh3.exe has it behind PeekOrder: `GetStation .. QueueOrder` in place;
  `??_GOrdersQueue, CreateInstance, Report` one walk late; `DeleteMe, ??_GCOrderAction` (the action classes'
  lump), `OnContextChanged, Execute, PopOrder, PeekOrder` two; the register constructor and the five late
  `Execute` three. The in-class members of the header classes stand in front of the TU's functions in every walk.
  * **A class `operator delete` that calls a late inline delays the class's `??_G` and nothing else** (`void
    operator delete(void *p) { A_L2(); ::operator delete(p); }` in DECLARE_SM_ACTION: the eight `??_G` are
    byte-identical, 32 bytes, and two walks late). An explicit destructor with the late call delays them too but
    changes them (38 bytes: the vptr store). `DeleteMe() { delete this; }` does not call `operator delete` (it
    calls the deleting destructor through the vftable) and needs the late call itself.
  * **Among the members of one walk the order is the order in which c1xx was asked for them, and an explicit
    instantiation asks at once.** `CreateInstance` (asked for by the runtime class's global) stood in front of
    `Update` / `??_GOrdersQueue` (asked for by CreateInstance's body). A never-called inline that news an
    OrdersQueue in front of the global changes nothing (its IL is not generated); `template struct
    A_T<OrdersQueue>;` with a `make` that news one, in front of the runtime class, does: `??_GOrdersQueue,
    CreateInstance` as in sh3.exe. Cost: three dropped COMDATs. FITTED; what asked first in the original is not
    known.
  * **`.rdata` dates a dropped constructor copy.** After the walks were right the object's literals were sh3.exe's
    but for two paddings: the image has `"on"`, pad, `??_7OrdersQueue` (8-aligned), `"Str"`, pad, the `__FILE__`
    literal, ours had `"Str"` in front of the vftable. A vftable is emitted with the first compiled code that names
    it (fableL19): a copy of OrdersQueue's constructor was compiled between `CCameraAction::Execute` and
    LoadConfig. With the constructor an `inline` of AI_SM_Actions.cpp in front of IsKindOf (and the request
    above, which makes cl compile the copy) the object's `.rdata` is the image's.
  * Applied: AI_SM_Actions.h (the declaration of `A_L2`, DECLARE_SM_ACTION, the constructor's declaration, the
    explicit instantiation on the macro's line: CreateInstance's `__LINE__`), AI_SM_Actions.cpp (`A_L1` in Report,
    `A_L2` in OnContextChanged / Execute / PopOrder / PeekOrder, `A_L3` in the register constructor and the five
    late Execute, the inline constructor). 29/29, order entries 2 -> 0, nine dropped COMDATs more.
* **menucontrols.obj, read and not opened (20 order entries in the link).** The `__LINE__`s of its EngAlloc sites
  are the original line numbers and rise with the addresses (0x4cf5f0 at 1389, 0x4d0d40 at 2125, 0x4d1790 at 2372,
  0x4d2400 at 2761, 0x4d3920 at 3338) while the constructors stand in front of their classes' members (EditBox's
  at 2294, ListBox's at 2630) and are emitted behind 0x4d4300: the original file is class by class in address
  order, and sh3.exe's object is `walk 1 = 0x4ccd10 .. 0x4d4300`, then one later walk per class group
  (`constructor, in-class virtuals, ??_G, copy constructor`), the CloneItem group, UpdateMenuTooltip, the two
  Action, CMenuRuntimeClass. Our file has those functions at other places behind 463 + 79 + 68 + 56 + 44 blank pad
  lines that keep the `__LINE__`s: a block can be moved into a pad without moving any `__LINE__` (swap it with
  blank lines). What makes the constructors wait in the original (ours are compiled in place) is the first thing
  to measure.
* **RadioReports / gameinfo (read again, not solved).** RadioReports needs `AngleTo` as an in-class inline of
  SimData.h's client view (it stands between CEarthCoords' `IsType` and `??_G`); gameinfo's four thunks need the
  destructors as bodies of a precompiled header (fableL18). Both are header changes outside this pass's files.

## menucontrols.obj: a class-by-class file, in-class bodies at the head of the deferred list, `??_G` held at the class by a class `operator delete`, an out-of-class `inline` virtual stands behind its constructor (2026-11-18, fableL21; menucontrols applied)

Probes: `E:\SH3\build\fableL21` (gone): `op.py` (tree copy with a 33-character root; compile, COMDAT order against the
report addresses, every COMDAT compared by bytes and relocation targets with a baseline object), `mcb.py` / `mcs.py`
(the file as line blocks, one per annotated definition; a variant is a permutation of the blocks, the blank runs in
front of every `__LINE__` user recomputed so that the line keeps its number), `hv.py` (text-replacement variant of a
header), `pm.py` (sh3match over the tree copy), `ocmp.py` (two object trees: code, COMDAT order, externals), about
25 compiles. Result: report order entries 22 -> 3 (two copies sh3.exe keeps in other objects, 0x48d590 / 0x449cf0,
and the fold twin `??_GMenuCheckBox` = `??_GMenuControl` 0x4d4320), 186/186, no COMDAT's bytes changed.

* **Reading.** sh3.exe's object is `walk 1 = 0x4ccd10 .. 0x4d4300` in address order and one end phase:
  `??_GMenuControl`, `CloneItem@MenuStaticText`, `??_GMenuStaticText`; `MenuLabel::Place`, `Layout`, the two
  MenuControl constructors, MenuGroup's constructor, `ResetAlpha`, `UpdateScroll`, MenuPage's constructor, `??_G`,
  `ResetAlpha`; per control class `constructor, in-class virtuals, ??_G, copy constructor` (StatBmpArray .. Slider,
  EditBox, ListBox, HorizListBox); `CloneItem@MenuControl`, `SetLabelText`, `SetLabelString`, the nine other
  `CloneItem`; `UpdateMenuTooltip`, the two `Action`, CMenuRuntimeClass's constructor and `Find`.
* **Walk 1 is the file.** With every in-place function in address order (the functions that stood behind pads moved
  into the pads; a pad inside a function body in front of its `__LINE__` user shrinks or grows by the same count) the
  in-place part has no break. The control constructors then stand in front of their classes' members, as their
  `__LINE__`s say (EditBox 2294, ListBox 2630).
* **A constructor that calls a deferred constructor waits by rule 2**, so once `MenuControl::MenuControl` (both) wait,
  every control class's constructors follow in file order; MenuGroup's constructor waits by itself (its `??_H`
  iterator has its IL behind it), MenuPage's follows it, `ResetAlpha` / `UpdateScroll` wait for `IsMouseInside`,
  defined behind them. What makes `Place`, `Layout` and the two MenuControl constructors wait in the original was
  **not found** (they call nothing of the object but `GetWidth`, compiled in front of them; a /Yu compile with
  menucontrols.h precompiled releases `~MenuControl` behind 0x4ce590 and defers `GetWidth`: not sh3.exe's picture).
  FITTED: the empty late inline `MC_L1` (defined on the last line) in those four.
* **In-class bodies of the header's classes stand at the head of the deferred list** (their IL is the class), in
  class order, and are compiled in the first sweep in which their callee exists: `CloneItem@MenuGroup / MenuPage /
  MenuStaticBmp / MenuStaticText` in sweep 1 (their copy constructors are in walk 1), the controls' `CloneItem` in
  sweep 2 (their copy constructors are compiled in sweep 1, behind them in the list). So what must stand behind the
  `CloneItem` group has to wait two levels: `MC_L2` (FITTED, `MC_L2 -> MC_L2b`) in `UpdateMenuTooltip`,
  `MenuGroup::Action` (MenuPage's follows), CMenuRuntimeClass's constructor and `Find`.
  * `CloneItem@MenuRadio` came last (a third sweep): its in-class copy constructor was declared behind `CloneItem`,
    so the inline was "compiled" one position later than its user. With the copy constructor declared in front of
    `CloneItem` it stands between CheckBox's and Slider's. Natural (a declaration order).
  * `SetLabelText` / `SetLabelString` (out-of-class inlines of the header) stand where they are defined: behind
    class MenuControl, `Text` first, they follow `CloneItem@MenuControl` as in sh3.exe (the vftable has `String`
    first: they are not in-class bodies). Natural. **Cost:** moving these 13 lines inside the header changes the
    pointer-ordered output of two /Yu users (PageBarracks' `??_E` thunk batch: report order entries 2 -> 3;
    PageNetResults' `vector::capacity` two COMDATs earlier, not a report entry); the macro block and the MenuRadio
    line change nothing (157 of 161 objects identical in code, COMDAT order and externals; the other two are
    menucontrols and gameinfo's path-tied thunks on the tree copy).
* **An out-of-class `inline` virtual that only the vftable names is emitted behind the constructor, in front of
  `??_G`.** `IsKindOf` of ScrollText / Button / CheckBox / Radio / Slider / HorizListBox and `MenuScrollText::SetText`
  were plain definitions (compiled in place or, with `MC_L1`, behind `??_G`); with `inline` in front of the same
  definition (behind the constructor in the file) the order is sh3.exe's `constructor, IsKindOf, (SetText,) ??_G,
  copy constructor`. Natural (in the original they are in-class or inline).
* **`??_G` stands behind an out-of-line destructor defined in front of the constructor.** `~MenuStatBmpArray` was
  defined at the head of the file (line 52, for the binding of its annotation): `??_GMenuStatBmpArray` was the
  object's fourth function. Defined between the constructor and the copy constructor, `??_G` follows the constructor.
* **`??_GMenuControl` / `??_GMenuStaticText` at the head of the end phase: a class `operator delete` with a late
  inline (fableL20's device), and it is not inherited in effect.** `MC_G_DELETE(MC_L1();)` in class MenuControl and
  MenuStaticText (a macro of menucontrols.h that is empty unless `MENUCONTROLS_CPP` is defined, so no other TU sees a
  token of it): `??_GMenuControl` is held at the class (its first vftable user is the in-class destructor) and
  compiled first in sweep 1; the derived controls inherit the operator, but their `??_G` have their IL behind their
  constructors and stay there. Both `??_G` byte-identical. FITTED; in the original the cause is probably the
  engine's inline `operator delete` having its IL behind the classes (a header order this tree cannot take:
  Kernel.h).
* **Not solved.** `??_GMenuCheckBox` is byte-identical to `??_GMenuControl` and annotated at the same address; the
  link keeps the first (the head of the end phase, as sh3.exe), the report counts the second as an order entry.
* **MapTools.obj read (not opened; 5 report entries).** In sh3.exe everything from `Load` 0x4ab140 on is in file
  order and the generated functions stand between the file's functions: the two `??_E` thunks and CEarthCoords'
  `NormalizeCoords` / `FastDistanceTo` behind `Load`, `??_GCMapPoint` behind the second constructor (not the first),
  `??_GCMapLabelPoint` / `??_GCMapMark` / `??_GCMapTool` / `??_GCMapTools` / `??_GCMapWaypoint` each behind a later
  function than its first vftable user, SWaypointPattern's constructor behind `Cancel@CMapRuler`. A /Yu compile with
  everything through MapTools.h precompiled gives 6 entries of another kind (the `??_G` in lumps): not the picture.
* **CrewAI.obj read (not opened; 16 entries).** In place 0x4c03f0 .. 0x4c20c0 (the weapon stations, the task
  classes' small virtuals between the file's functions), then an end phase of about 45 functions that is not in
  file order (`CheckGunTarget` line 1491, `IsInRange` 1048, `Attack` 247, `FollowCourse` 412, ...). The file has
  one `__LINE__` user, so blocks move freely; an address sort plus one late inline in every end-phase function would
  give the order and hide the cause (fableL10's warning). Not done.

## A page's `??_G` in the middle of its functions: the TU's own PCH through the page header; where the boundary header decides (2026-11-18, fableL22; PageShell and PageTransfer applied)

Probes: `E:\SH3\build\fableL22` (gone): `op.py` (tree copy with a 33-character root; compile, COMDAT order against the
report addresses, every non-debug section compared with the unedited object by COMDAT name, bytes with the relocation
fields zeroed and relocation target names), `setpch.py` (the copy's build.json: a TU's own PCH), about 40 compiles.

* **The pattern.** Four page objects had one order entry of the same kind: sh3.exe has the page's `??_G` several
  functions behind the constructor (PageShell: `FindShellValue, constructor, SaveScrollOrigin, ResetAlpha, LoadLayout,
  OnOpen, InitGuns, HideInfo, ??_G 0x411910, Refresh ..`; PageTransfer: `constructor, SaveScrollOrigin, Action, ??_G
  0x465d60, CanTransfer ..`; PageLoadCareer: `.. Refresh, ??_GCCareerEntry, ??_GCPageLoadCareer, UpdateInfo ..`), a
  plain compile right behind the constructor. That is the /Yu picture of the other pages ("`??_G` and late callees"):
  `operator delete` and MenuPage's vftable-only virtuals (`CloneItem`, `GetClassID`, `IsKindOf`) are PCH items
  released by the count of function bodies, and `??_G` follows the last of them.
* **Which header ends the PCH decides the place, in steps of whole functions** (PageShell, includes `<stdio.h>`,
  PageShell.h (windows.h, Kernel.h, menucontrols.h), Game.h, PageTorpedo_ext.h):

  | PCH through | `??_GCPageShell` comes out behind |
  |---|---|
  | PageShell.h | **HideInfo** (sh3.exe) |
  | Game.h | Action (two functions late) |
  | PageTorpedo_ext.h | ShowInfo (three late) |

  The bodies of a header on the TU side advance the count; the same bodies inside the PCH hold it back. Every
  function is byte-identical in all three; the object loses the dropped `operator new` COMDAT.
* **PageTransfer: PCH = PagesI_ext.h (its first include).** `constructor, SaveScrollOrigin, Action, (dead items),
  ??_G, CanTransfer ..` as in sh3.exe. The report keeps one order entry (0x465d60): `Refresh@CPageTransfer` is
  compiled in front of `??_G` now (it was the object's last function) and is annotated at its fold survivor 0x48f060
  in PageNetClassament's range, so the report sees a high address in front of `??_G`; the link folds that copy away
  as sh3.exe did.
* **Applied** as SH3/build.json `tu_options` (PageShell.cpp: `PageShell.h` / `Pages/PageShell_pch.cpp`;
  PageTransfer.cpp: `PagesI_ext.h` / `Pages/PageTransfer_pch.cpp`), FITTED like the other pages' PCH sets (which
  headers the original precompiled is not known; the boundary is what was measured). No .cpp line changed.
* **Not solved with it.**
  * *PageLoadCareer:* PCH = PagesI_ext.h defers DeletePatrolRecords / DeletePatrolFolders (they use its inlines);
    PCH = Game.h (an extra first include) keeps them in place and has both `??_G` two functions late (behind
    ShowLoadError) with UpdateInfo deferred; every smaller PCH (menucontrols.h, menuruntime.h, Kernel.h +
    FileManager.h + menuruntime.h, NetSettings.h, PageMessage.h) releases everything in front of the constructor.
    0 .. 16 empty inline bodies on the TU side move the first items one function at a time and never the last
    four (`CloneItem`, `GetClassID`, `IsKindOf`, `GetMultiplayerMaster`), which follow FillList in every form: they
    are not released by the count alone. `<math.h>` on the TU side releases everything at once.
  * *TerUtils:* sh3.exe has `??_GCTerrainTile` 0x507a80 behind UpsampleHeights. PCH through TerUtils.h: no change
    (released before the constructor); through `<math.h>`: behind AddPolarIce, one function early, and one more
    header in front (`<ctype.h>`) does not move it; `<new>` / `<utility>` in front defer LoadFilePart and others.
  * *PageTorpedo:* PCH = PageTorpedo.h scatters the object (7 entries) and changes the constructor (139 bytes for
    136): its picture (thunks, MenuPage's virtuals, Register, the two `??_G` in one run behind ReturnReserve) is a
    release point of another PCH. *PageUboat:* PCH = PagesD_ext.h gives 4 entries for 6 and changes three sections.
* **MapTools read again (not solved).** As a /Yu object with everything through MapTools.h precompiled the items
  leave one per TU function from the first function on (CSubTypeItem's members, `operator new`, CTypeID's and
  CEarthCoords' groups, CMapTool's in-class bodies, `??_GCMapTools`, `??_GCMapTool`, SWaypointPattern's constructor),
  and the `??_G` whose trigger is a TU function stay at the end. sh3.exe's tail from `Load` 0x4ab140 on reads as the
  same mechanism with dead slots: TU functions in file order and one generated function after 1, 2, 4, 2, 7 and 2
  of them (`??_GCMapPoint`, `??_GCMapLabelPoint`, `??_GCMapMark`, `??_GCMapTool`, `??_GCMapTools`,
  `??_GCMapWaypoint`: MapTools.h's class order with CMapMark in front of CMapTool and CMapTools in front of
  CMapWaypoint), the gaps being items the linker dropped. For the six `??_G` to be PCH items their classes'
  constructors and destructors must be bodies of the precompiled header (0x4aa3e0 .. 0x4aaa40 would then be
  released in-class bodies too, in class order, which is how that range reads), i.e. most of MapTools.cpp's small
  functions belong into MapTools.h. Not tried: it is a rewrite of the header, not an order device.
* **Game.obj read again (not solved).** No call in 0x402890 .. 0x403de0 reaches `operator new` 0x403de0, `StrDup`
  0x403e00, `GetFont` 0x403e50, `FindFont` 0x403e70 or the CNetSettings constructor 0x403ee0 (their first callers
  are 0x404c31, 0x4053c1, 0x405cb5, 0x408d92), so the gap behind Resume is where the count released them, not
  where a user waited. `_purecall` needs no second introduction point: the object's MSVCR71 names are in sh3.exe's
  order with `~CMenuRuntimeClass` as its third COMDAT (`_purecall` in front of AttachToSlots' `strncmp`), and only
  the five sAutoList slots of that vftable are early (they belong behind CreateCameraManager's `FindSubObjectByID`).
  Moving the destructor's compile there moves `_purecall` with it unless another abstract vftable is named first
  (the image's `.rdata` has IGamePause's vftable at the object's head, fableL9): both follow from Game.obj as a
  /Yu object with a count jump behind Resume, which fableL9's nine variants did not reach and this pass did not
  try again.
