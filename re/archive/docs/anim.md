# anim.act: whole-file rebuild from source

`anim.act` (16,896 bytes, no exports; `E:\SH3\vanilla\steam\anim.act`, identical to the GWX copy) is
rebuilt from source with the recipe of [movietex.md](movietex.md) / [bezierwaypoint.md](bezierwaypoint.md):
compiled source plus import libraries and the CRT, no original bytes.

* **Source:** `src/silenthunter_root/silenthunter3/src/anim/`
  * `Anim.cpp` (`__FILE__` `.\Anim.cpp`): AnimationObject, AnimationControl;
  * `ExtAnim.cpp` (`.\ExtAnim.cpp`): ExtAnimCtl, MngExtAnim;
  * `anim.h`, `ExtAnim.h` (original names, `__FILE__` `e:\ubi_projects\...\src\anim\*.h`, included
    relative to the TU; inline CreateInstance/Clone bodies on the original lines anim.h 27/84,
    ExtAnim.h 36/78/106/140);
  * `Placeholder.cpp` (the fourth C++ object of the Rich header), `build.json` (`"image": "anim"`).
* **Function check:** `python re/tools/sh3match.py <...>/anim/Anim.cpp` **26/28**, `ExtAnim.cpp`
  **40/40** (`// FUNCTION: ANIM 0x...`; header-inline and compiler-generated functions are annotated
  at the end of each TU). Not matching: `AnimationControl::Play` (0x10001760, register allocation in the
  play loop and around `name`; same layout of blocks) and `Overlaps` (0x10001470, one `mov eax,esi`
  scheduled after instead of before a store; same size).
* **Ghidra export:** `re/analysis/anim/` (Steam copy). Ghidra finds 44 of about 60 functions;
  `re/tools/mt_dis.py <lo> <hi> --image ...anim.act` disassembles linearly.
* **Rebuild:** `python re/tools/relink.py re/layouts/anim.py` prints `3220 differing bytes`.
* **Test:** `re/tests/test_relink_anim.py`: link, residue (≤ 3220 bytes, same size, no .text
  difference outside the plugin's own code and `$E` initializers), import directory with every IAT
  entry (address, hint, name: all identical), Rich entries (as a set), section table (.reloc
  VirtualSize excepted). `test_byte_identical` is an expected failure.

## What the DLL contains

| class | role |
|---|---|
| `AnimationObject : sRefTarget` (0x30, class 2000) | the data of one animation: records `ID[2] name\0` naming controller templates (by ID, in its own controller list) and the target sub-object `<name>` |
| `AnimationObjectClass : sRuntimeClass` | runtime class "AnimationObject" (Load/GetData copy the record buffer) |
| `AnimationControl : sController` (0x48, class 2001) | plays animations on its target's hierarchy: `Play(name, flags, speed)` (slot 14) builds an `Animation` on first use by cloning the templates onto the sub-objects (type 4 transform, 5 vertices, 6 texture coordinates, 7 visibility; `!name!` records drive a parameter animation), stops or chains overlapping running controllers (`Overlaps`, priority byte +0x59), resets them. Slots 15-21: SetSpeed, IsPlaying, Seek, Step, Rewind, GetLength, FindAnim. Message 1 = Play, 3 = delete all. |
| `Animation : sRefTarget`, `AnimNode : sAutoList` | one built animation and its controller list |
| `IExtAnim` | 8-slot value interface (SetValue, GetValue, SetInput, Update, GetMin, GetMax, GetName, Play), `Message(0x8edf18b4)` returns it |
| `ExtAnimCtl : sController, IExtAnim` (0x9c, class 0xef37efe4) | "ExtAnimCtl": maps MinValue..MaxValue onto the time of AnimName on the AnimationControl of its target's first child (created through `sRuntimeClass::Create("AnimationControl")` if missing) |
| `MngExtAnim : sController, IExtAnim` (0x68, class 0xa42d1514) | "MngExtAnim": collects the ExtAnimCtl of AnimList below its target with `utl::FullHSweep::Sweep(..., 0x768c00f4, 9)` and forwards its value, rescaled |

## Toolchain and link

* cl 13.10.3077 **`/O2 /Ob2`** `/MD /W3 /DWIN32 /DNDEBUG /D_WINDOWS /D_USRDLL /DKERNEL_DEFER_OPERATORS`, no
  `/GS`, no `/EH`. `/Ob2` is required: the constructors and destructors are out-of-line definitions in
  the .cpp files that are nevertheless inlined into CreateInstance/Clone and the deleting destructors.
  This (not in-class bodies) is what gives the original function order (below).
* link 7.10.3077 `/DLL /OPT:REF /BASE:0x10000000 /NODEFAULTLIB`: `Anim.obj ExtAnim.obj Placeholder.obj
  Kernel.lib property.lib Utils.lib msvcrt.lib kernel32.lib` (property.lib from `mkimplib.py` with
  anim.act's hints). Timestamp 0x42AE9A17.

## What had to be reproduced

| feature | how |
|---|---|
| in-place order: [GetClassID 2001] GetRuntimeClass, GetClassID/IsKindOf (AnimationObject), GetData x2, GetRuntimeClass/IsKindOf (AnimationControl), FindAnim .. Overlaps, AnimNode(list); end phase: ??_G AnimationObject, CreateInstance, ??_G class, CreateInstance, Load, ??_G AnimationControl, Play, ??_G AnimNode, ??_G Animation | `/Ob2` + every ctor/dtor out of line: `AnimationObject::AnimationObject` right after its GetRuntimeClass (its in-class virtuals follow the first out-of-line function referencing the vftable), the AnimationControl ctor after its GetRuntimeClass, `~AnimationControl`, `~Animation`, the Animation/AnimNode ctors after Overlaps; `operator delete`/`new[]` defined at the end of Anim.cpp (Load, Play, the ??_G wait) |
| ExtAnim.cpp order (ExtAnimCtl in-class virtuals after its copy ctor, ExtAnimCtl(list) in the end phase, ??_GExtAnimCtl last) | out-of-line `~ExtAnimCtl` after the copy ctor; `operator new[]` defined at the top of ExtAnim.cpp, `operator delete` at the end; `~MngExtAnim` calls `EngFree` directly (in place) |
| end phase starts ??_GCListProp, ??_GCCopyProp, ??_GCAllocStrProp | property.h client view: `__declspec(noinline)` in-class CListProp ctor (ENGINE_HEADERS.md) |
| Kernel IAT: FindByName before ??1sController/DeleteList, sAutoPointer::Get after Assign | `~AnimationControl` defined after Overlaps; ExtAnimCtl::Action tests the link inline, Update calls an `inline ExtAnimCtl::Check()` defined after Action (an inlined callee's imports are pulled earlier than the caller's) |
| `.bss` order of the four runtime-class objects | names chosen with `clorder.py`: `g_AnimationObjectFactory`, `g_AnimationControlFactory`, `g_ExtAnimCtlFactory`, `g_MngExtAnimFactory` |
| bool returns `test reg,reg; setne al` | `return p ? true : false;` |
| `Overlaps` bit-count table built on first use (`s_NumBits[0] = 1` until then) | the count is a reference helper `AddBits(s_NumBits[i], i)` (keeps the reload of the zeroed byte) |
| EngAlloc lines | Anim.cpp 19, 31, 33, 41, 79, 80, 93, 94, 101, 128; ExtAnim.cpp 29-31, 54, 232-236, 262, 266, 270, 314 |

## Residue (3220 bytes, same size; the notes below are from the 3727 state)

* **ICF survivors** (`python re/tools/icf_want_from_image.py anim`): 3 of 11 groups wrong (4 before
  2026-11-02). `GetClassID` 2001 keeps AnimationControlClass's copy at 0x10001000 since the FITTED
  `AddBits` position (below). Open: `GetMin`/`GetMax`/`SetInput` of ExtAnimCtl vs MngExtAnim (the
  original keeps MngExtAnim's at 0x10002480/0x10002490/0x10002780), which moves 0x10001ed0-0x100024a0
  by 16 bytes. `re/tools/icf2_search.py anim --only "GetMin|GetMax|SetInput"` finds no single
  dead-node drop/add/move, no drop+drop or drop+add pair, no pair of dead adds (keys 3:0..47:5 in
  ExtAnim.obj) and no pair of moves of the copies the original does not show, except moves of
  ExtAnimCtl's in-class `GetMin` past `GetName` into MngExtAnim's run (impossible: the in-class run
  is emitted in declaration order and `GetName` is at 0x10001fb0). Rejected: moving the visible
  `IsPlaying`/`Rewind` (the original's order is ours).
* **Play** (0x10001760): register allocation (the original keeps `n` in memory and a zero in ebx).
  Item 20 (2026-11-03): before the record loop the original has name in ebx, the EngAlloc slot in edi,
  `anim` only in its stack home; ours anim esi, name edi, EngAlloc ebx (the record loop itself is
  allocated the same, only shifted). Dummy references to name/anim/EngAlloc (+-1, +2) and the forms
  `if (!(anim = ...))`, `strcpy(new char[..], name)` change nothing: a region-level allocation
  (codegen-recipes item 20, "Region allocation"), not a count tie.
* **Overlaps**: one instruction pair.
* **Rich header order** (93/2179 listed first instead of third) and **.reloc VirtualSize** 1172 vs 1170.

## Runtime-class names at the factory definitions (2026-11-04, residue 3727 -> 3220)

* **Evidence.** In the original .rdata the names "AnimationObject" and "AnimationControl" sit after the
  anim.h `__FILE__` string (0x100032c4/0x100032d4). The class vftables are at the front
  (0x10003160/0x10003184).
* **Our old form** (the name inside the in-class ctor) put each name right after its class vftable
  and shifted the whole block by 0x24 (.rdata 852 differing bytes).
* **Now:**
  * the ctor takes the name: `AnimationObjectClass(char *name) : sRuntimeClass(name, ...)`;
  * the definitions pass it: `AnimationObjectClass g_AnimationObjectFactory("AnimationObject");`.
* .rdata is now the original's order (355 differing bytes left).
* With that COMDAT set, AddBits' FITTED position is no longer needed: AddBits is back at the top of
  the file, which gives 3,476 -> 3,220.
* `icf_want_from_image.py anim` now reports 5 wrong groups (3 before). The GetClassID 2000/2001 pair
  and its function order are now the original's. The ExtAnim GetClassID/GetMin/GetMax/SetInput
  groups changed survivors; `icf2_search.py anim --only GetClassID@ExtAnimCtl` only finds moves of
  visible functions.

## Fitted, not recovered

* None. The AddBits position fit (2026-11-02) was removed on 2026-11-04 (see above).

## Tools

`an_try.py` (variants in a scratch tree; `--tu`, `--sub`, `--cmp`, `--order`), `an_diff.py anim`
(sections, IATs, residue per function), `an_place.py anim` (link map vs annotations), `an_icf.py`,
`an_icfsearch.py`; `mt_cmp.py`/`mt_dis.py` work with any image.

## ICF after the name change (2026-11-04)

* **Pitfall: always pass `--build`.** `icf2_search.py` models `E:\SH3\build\relink\<layout>` unless
  `--build` is given, and that directory can be stale (anim's dated from 2026-11-02, before the name
  change). Run it as
  `icf2_search.py anim --build <fresh relink dir> ...`.
* **Fresh build:** model 6/11, audit 5 wrong. No single add/drop/move fixes it.
* **Pair search** (`--pairs --maxrel 2`): drop `??0AnimationObjectClass@@QAE@PAD@Z` (node 0, the
  in-class ctor's dead COMDAT) plus a dead 9-13 byte, 2-relocation node at position 34 (before
  `??_GAnimationObject`) gives 11/11 in the model.
  * Moving the ctor COMDAT itself to positions 33-35 gives 9/11.
  * Trial: declare the ctor in anim.h and define it `inline` at the end of Anim.cpp. The ICF audit
    goes to 3 wrong (from 5), but the residue rises to 4,926 (.rdata order breaks again). Not kept.
* Open: a source form that both drops that COMDAT and keeps the name literal late.
