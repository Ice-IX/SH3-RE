# LipsSync.act: rebuild from source (first pass)

`LipsSync.act` (36,864 bytes, no exports; `E:\SH3\vanilla\steam\LipsSync.act`, identical to the GWX
copy) animates the characters' faces: eye orientation, facial expressions with eye blinking, and
mouth keys per spoken phrase. StateMachineCtl.act's actions drive it through the interfaces that
`Message()` returns. The image has no `__FILE__` strings, so every file and class name below is a
reconstruction.

* **Source:** `src/silenthunter_root/silenthunter3/src/LipsSync/`:
  * `EyeBall.cpp` (0x10001000-0x100018be): `FindMorphCtl`, `operator delete`, the EyeBall
    controller (`EyeBall.h`) and its math helpers (`ASin`, `TransformPoint`, `SetWorld`,
    `VectorSub`, `VectorLerp`);
  * `FacialExpression.cpp` (0x100018bf-0x10002285): the FacialExpression controller
    (`FacialExpression.h`);
  * `LipsSync.cpp` (0x10002286-0x10003b89): the LipsSync controller (`LipsSyncCtl.h`),
    LipsSyncMng (`LipsSyncMng.h`) and the `std::list<std::string>`/`std::map<std::string,
    CPhrase *>` instances;
  * `Morph.cpp` (0x10003b8a-0x10003d1b): `CMorph`, a private clone of a morph controller;
  * `LipsSync.h` (shared: `MorphCtl`, `CMorph`, `FindMorphCtl`), `StdAfx.h`/`StdAfx.cpp`
    (precompiled header, used by LipsSync.cpp only), `Placeholder.cpp` (Rich header);
  * `build.json`: `/O1 /MD /W3`, no `/EHsc`.
* **Function check:** `sh3match.py` per TU: **129/132 MATCH** (EyeBall 21/21, FacialExpression 25/26,
  LipsSync 75/77, Morph 8/8). With the PCH, `logic_error::what` matches too (`ls_try.py`).
* **Rebuild:** `python re/tools/relink.py re/layouts/lipssync.py`: **10,665 differing bytes**, same
  size (13,264 before FindMorphCtl matched, 13,963 before the fitted StdAfx.h, see "Head-node
  `_Buynode()`" below).
* **Test:** `re/tests/test_relink_lipssync.py` (link, residue bound, sh3match total >= 128, the
  whole Rich header including Import0, section table, `.rdata`/`.data` virtual sizes, the 4
  `.CRT$XCU` slots, import directory with IAT positions, names and hints; byte identity is an
  expected failure).
* **Ghidra export:** `re/analysis/LipsSync/`.
* **Tools** (`re/tools/ls_*.py`): `ls_try.py` (substitute source variants of one function and
  compare it directly with the original, PCH-aware, with an instruction-level similarity that
  ignores shifts), `ls_perm.py` (statement-order search), `ls_order.py` (a TU's emission order
  against the original addresses, longest-increasing-subsequence score), `ls_fnorder.py` (the
  relinked image's functions from the link map next to the original addresses; this image has no
  int3 padding, so `sm_fnorder.py` cannot split it), `ls_relsearch.py` (relink-driven search over
  StdAfx.h's include list on a scratch copy of the project: `LIPSSYNC_PROJECT` in the layout). `ss_funcs.py`/`ss_dis.py`/`ss_vtables.py lipssync`
  list and disassemble the original.

## What the DLL contains

| class (names reconstructed) | id / interface | role |
|---|---|---|
| `EyeBall : sController, IEyeball` (0xA4, "EyeBall") | 0x39A27CA1 / Message(0xC7E9CE64) | turns its object (an eye) towards a target within UpLimit/DownLimit/RightLeftLimit degrees, moving in TargetToTarget seconds; first looks at the active camera; a camera target in mouse mode is followed at the mouse position (`sCamera::ViewportTo3D`) |
| `FacialExpression : sController, IFacial` (0x78, "FacialExpression") | 0x3F9F5A74 / Message(0xD4872CF4) | one morph set per ExpressionNames entry; `ChangeSet` gives the played set the targets of the named one and restarts a 7-key blink with a random delay between LowTime and HighTime; the six other interface slots set InterpTime..StayDown |
| `LipsSync : sController, ILipsSync` (0x7C, "LipsSync") | 0x7BE57436 / Message(0x41456409) | queues phrases (`Say`: "<voice variant>\\<phrase>", at most 50), plays each phrase's mouth keys from LipsSyncMng on the first of its MorphSetNames sets and starts the object's "Speech" controller (class id1 0x2FF57816); `ChangeSet` switches the set |
| `LipsSyncMng : sRuntimeInstance` (0x24, "LipsSyncMng", one instance) | 0x365A358C, ID 0x187B5BAA/0x17A064B3 | `Load`: one phrase file ("name\\0", then {float time, int target} pairs) into a `std::map<std::string, CPhrase *>`; Message(0xE0B3DA34) clears it |
| `CMorph` (0x1C) | | clones a morph controller (class 24, `MorphCtl`) found by `FindMorphCtl` (a class-2000 data block names the controller's ID and the target set "<set>" of the object's name), gives it its own keys (`Resize`, `SetTime`, `SetValue`) and other targets (`Attach`) |

## Build facts

* **`/O1`** (= `/Og /Os /Oy /Ob1 /Gs /GF /Gy`). Established with a two-function test (`VectorSub`,
  `VectorLerp`): `/O1` reproduces both, including `VectorLerp`'s `push ebp; mov ebp, esp` frame
  (ebp-relative operands are shorter, so `/Os` picks a frame where it saves bytes). `/O2` gives
  no frame for either, `/Os /Og` without `/Oy` frames both. `/O1`'s function COMDATs are 1-byte
  aligned, so there is no int3 padding although `/Gy` is on. The STL's try/catch uses
  `__EH_prolog`; no other function unwinds, so there is no `/EHsc`.
* **Callee register knowledge:** cl 13.10 keeps values in edx across a call to a function of the
  same object that it has already compiled and that does not touch edx (`CMorph::Attach` around
  `GetTargets`). It does not do so for `inline` callees: `SetWorld` saves its pointer in edi
  around `TransformPoint`, so the math helpers are `inline` (not inlined under `/O1`).
* **PCH:** `logic_error::what` is `add ecx, 0xc; jmp [__imp_c_str]` and `LipsSync::Action` calls
  `[__imp_c_str]`: the STL comes from a precompiled header, as in StateMachineCtl.act. LipsSync.cpp
  only: the other TUs have no STL. The controller's header `LipsSyncCtl.h` is in it too (see
  emission order); `KERNEL_DEFER_OPERATORS` keeps the engine operators out of it (LipsSync.cpp
  includes `EngOperators.h` itself), otherwise `CPhrase` and `??_GLipsSyncMngClass` would be
  deferred. With the PCH object linked, link 7.10 drops the 4 KB file alignment: the layout passes
  `/OPT:WIN98`.
* **Library order:** `Kernel.lib, kernel32.lib, property.lib, msvcprt.lib, msvcrt.lib,
  oldnames.lib` gives the import directory order Kernel, property, MSVCP71, MSVCR71, KERNEL32 and
  the original Rich order (93/2179 after the CRT's 95/3077). The Rich header is identical,
  including Import0 187: the 81 phantom imports come out by themselves (the `<string>`/`<list>`/
  `<map>` instances and the controllers' vftables, docs/utils.md).
* **OLDNAMES:** `Say` calls `itoa` (the `105/2067` record), `_itoa` through `__imp_`.
* **asin:** `ASin` calls `asin((double)x)`. With `asin(x)` on a float, math.h's `asin(float)`/
  `asinf` inlines are emitted (and discarded) at the top of EyeBall.obj, and their `asin`
  reference pulls msvcrt.lib's asin piece before memcpy/strlen/strcmp (the original has it after
  `_purecall`). That piece is 16-byte aligned.

## Findings (recipes)

* **`operator delete` after `FindMorphCtl`:** link keeps the first object's `??3` (the CRT's
  `type_info` deleting destructor needs it). EyeBall.cpp defines `KERNEL_DEFER_OPERATORS` itself,
  includes `Kernel.h`, defines `FindMorphCtl`, then `EngOperators.h`, then `EyeBall.h` (which
  brings `property.h`): with `property.h` before the operators, `??_GCCopyProp` goes to the end
  of the object.
* **`IEyeball() {}` / `IFacial() {}`:** without a user-declared constructor the interface's
  implicit constructor gets its IL late, and every constructor of the controller is deferred.
* **`CMorph::Release()` instead of a destructor:** `delete m_ppMorphs[i]` of a class with a
  destructor generates `??_GCMorph` right after its first user, which defers `Action`. The
  original calls the function and frees the memory without such a deferral: a plain member
  (`m->Release(); delete m;`) gives the same code.
* **In-class `GetClassID`/`IsKindOf`** for LipsSync and LipsSyncMng (vftable-only inlines, emitted
  right after the first vftable user, here the end-phase constructor and destructor).
  `FacialExpression`'s out-of-line pair sits where the in-class one would.
* **LipsSync.cpp's IL tail:** `LipsSyncClass`'s constructor is an inline function of the PCH
  header and `LipsSync::Load` calls the PCH's `__forceinline FreeSetNames()`, so both are compiled
  after the std exception members, as in the original (0x100025d2, 0x10002788); `CPhrase`,
  `LipsSyncMngClass` (not in the PCH, `LipsSyncMng.h`) stay in place.
* Codegen: `GetTargets` needs `if (!m_pCtl) return 0; return m_pSaved ? m_pSaved : ...`;
  `VectorSet`/`VectorCopy` inline helpers decide the store order of `EyeBall::Init`/the copy
  constructor and `Action`'s `lea eax, [ebx+0x48]` copy; `Action` returns early on a zero length
  (otherwise its two `Transform3D`s share a slot); RAD2DEG is `57.295784f` (0x42652EE2, not the
  nearest float to 180/pi); `Play` writes the first key's target in its own `if (i == 0)` branch;
  `CPhrase(int)` assigns the keys before the count; `GetVoiceVariant` counts down
  (`for (int i = 2; i; i--)`); `Say` needs `char num[30]` and a named `std::string` so the
  temporary shares the number buffer's slot; `LipsSyncMng::Load` inserts
  `value_type(data, phrase)`.

## Head-node `_Buynode()` (fixed 2026-10-28 with a FITTED StdAfx.h)

The original's map and list head-node `_Buynode()` (no arguments) are one end sweep late: the
list's after `list::_Insert` (0x10002b6b), the tree's after `_Tree::erase` and the `out_of_range`
members (0x10002fcd), and `_Tree::_Init` (0x10003230) one sweep later still. By the rule in
cl-emission-order.md ("Head-node `_Buynode()`") placement `operator new` (a PCH inline from
`<new>`) must have its IL after both `_Construct<_Nodeptr>` instances.

* The old StdAfx.h (`<map> <list> <string>` + LipsSyncCtl.h) had placement new at IL#30, before
  `_Construct` (#176/#185): both heads early.
* Recipe as in Utils (docs/utils.md): `<windows.h> <math.h>`, `KERNEL_DEFER_OPERATORS` + Kernel.h
  and the TU's headers (LipsSync.h, LipsSyncCtl.h) moved into the PCH; LipsSync.cpp keeps
  EngOperators.h and LipsSyncMng.h (CPhrase/LipsSyncMngClass stay in place only outside the
  PCH). That gives IL#92-#103, still early (residue 13,731).
* `tools/ls_relsearch.py` (relink-driven, about 400 configurations): the order of the BASE items,
  the other STL headers (`<vector> <set> <algorithm> <iostream> <sstream>`..., templates only),
  `<tchar.h>`, `<xmmintrin.h>`, property.h, IMessageNet.h, Utils.h, SimData.h, TRuntime.h and the
  plugin's other headers move placement new by at most ~20 IL slots. Only a block of
  non-template inline functions ahead of `<map>` moves it far: 150 synthetic one-line inlines give
  #143, 300 give #181. `<fvec.h>` (or `<ivec.h>`/`<dvec.h>`, the SSE vector classes) is the one VC7.1
  header with that effect: placement new #181, after `_Construct` #168/#177 (`clemit.py explain
  --pch StdAfx.h`), both heads late and `_Init` one sweep later, as in the original.
* Result: residue 13,963 -> **13,264**; LipsSync.obj's functions in order (longest increasing
  run against the original addresses) 64 -> 71 of 76. The std exception members now come after the
  `_List_nod`/`pair` constructors as in the original, too.
* Fragile: any change of Kernel.h, LipsSync.h or LipsSyncCtl.h (all in the PCH now) can move the
  slot. If the residue jumps, re-run `python re/tools/ls_relsearch.py search N SEED`.

## Register allocation (codegen-recipes item 20), 2026-11-03

Probe: preprocess the TU with its build.json defines **and `/MD`** (without `_DLL` the CRT's
`strchr` is not dllimport and the import is never cached, which changes every register), then
compile variants and compare with the original directly (`build/ra_work`-style harness: variant
table, byte diff, instruction similarity, register signature).

* **`FindMorphCtl` 0x10001000: MATCH.** Ours kept `p` in edi (spilled at the `strchr` import
  load) and the `<` pointer in ebx; the original keeps `p` in ebx and spills `<`. A named length
  `unsigned int len = strlen(p) + 1; if (p + len > end)` gives the original byte for byte
  (including its `inc eax; add eax, ebx` instead of one `lea`). Not a dummy: the original's
  separate `+1` is the evidence for the named length.
* **`LipsSync::Action` 0x100033fe (-3) still open.** Original: esi `this`, ebx 0, edi
  obj/ctl/c, ebp `i*4` (CSE'd index, no frame), `i` in its stack home. Ours: an ebp frame, `i` in
  edi (scaled `[eax+edi*4]` indexing), obj/ctl/geom in memory. Calibration: the only one-step edit
  that gives the original allocation (156 differing bytes left, all from the probe itself) is
  removing the `i == 0` compare of the first-set block (`if (g == 0)`); removing any other
  reference to `i` (`i != 0` argument, an index), adding references to ctl/obj/zero (1..3) or
  removing zero references changes nothing. So it is not the plain count; no plausible source
  form found (tried: `!i`, `i > 0`/implicit bool for the CMorph flag, a `clone` flag, a `name`
  local, nested ifs, indexed delete, `m_ppMorphs[0]`, the loop counter outside the `for`).
* **`FacialExpression::Action` 0x10001fbd (-1) still open.** Original: esi `this`, edi obj (loop
  head reload) then ctl/c, ebx geom for the whole function, ebp 0 outside the morph loop and
  `i*4` inside it (the loop region uses `push 0` immediates). Ours caches 0 in edi throughout.
  Count calibration does not converge: geom needs about +6 references before it beats the zero,
  and then the zero takes ebx; a `CMorph *cm = new CMorph(..)` local gives the original's loop
  registers but not its re-read of `m_ppMorphs[i]->m_pCtl` (that form is ruled out by the bytes).
  Region-level allocation (a constant allocated outside a loop only) is outside item 20's model.

## Residue (10,665 bytes) and open items

* **Two functions differ in register allocation and size** (`FindMorphCtl` matches since
  2026-11-03, above), and every byte after the first of them is shifted:
  `FacialExpression::Action` (-1) and `LipsSync::Action` (-3)
  (registers: see "Register allocation" above). Typedef ordinal pins (0..63) and `/G*`, `/Oa`,
  `/Ow`, `/Op` and the other code-generation flags change nothing that matters.
* The code before the CRT is still short (-4 from these two), so msvcrt.lib's 16-aligned asin
  piece still loses its padding: .text is 0x10 bytes short and the CRT, the import thunks and every
  vftable entry are shifted.
* **Emission order:** `??_GEyeBall` comes right after the out-of-line `~EyeBall` (the original has it
  after `??_GCCopyProp`, before the copy constructor; no source arrangement tried reproduces
  that). In LipsSync.cpp (71 of 76 bound functions in order since the fitted PCH): `??_GCStrProp`/
  `??_GCGroupProp` are swapped, `list::erase` comes after `list::clear`/`_Tree::insert` (original:
  before), `LipsSync::Action` after `LipsSyncMng::Load` and `_Tree::clear/erase` (original: before),
  and at the end `_Tree::_Tidy` and `LipsSyncMng`'s constructor/`??_G` are swapped. No StdAfx.h
  variant tried moves these.
* **ICF survivors** (`icf_want_from_image.py lipssync`, 2026-11-02: 2 of 5 groups wrong):
  * The three identical `??_G*Class` (all call `[__imp_??1CRuntimeProps]`) keep LipsSyncClass's copy;
    the original keeps FacialExpressionClass's at 0x10001d84. They do fold in the original: the two
    other unaligned hits the audit used to report (0x100013c3, 0x10001d48) are `??_GCCopyProp` and
    `??_GCListProp` (they call `??1CCopyProp`/`??1CListProp`); `locate()` now checks import targets.
  * **Cause: the `??_GEyeBall` emission position** (above). In the model
    (`icf2_search.py lipssync --move "#7>18"`: `??_GEyeBall` after `??_GCCopyProp`, as in the
    original) the trio keeps FacialExpressionClass's copy; none of the other known LipsSync.cpp order
    differences changes it. No source form reproduces that position yet (tried again: an
    out-of-class `inline ~EyeBall` drops `~EyeBall` and puts `??_GEyeBall` after the copy ctor).
  * `GetClassID` FacialExpression: the original keeps FacialExpression's copy (0x10001e5f), ours
    FacialExpressionClass's. With the `??_GEyeBall` move the only single model edits are a dead
    37:1/38:1 COMDAT before `FindMorphCtl` (no candidate source); open.
  * Tried 2026-11-03 (icf4), none moves `??_GEyeBall` away from `~EyeBall`: the dtor declared without
    `virtual`, declared first, after `IsKindOf` or last in the class; `EyeBall::GetClassID` out of line
    (defined before the copy constructor); an in-class `virtual ~EyeBall() {}` (inlined into `??_G`, not
    emitted; `??_G` after the copy constructor, as the out-of-class `inline` form); EyeBall.cpp compiled
    `/Yu` with the LipsSync PCH (same order, `??_GCCopyProp` moves to the end). LipsSync.cpp's PCH +
    `Utils.h`, `property.h` or `LipsSyncMng.h` leaves both groups wrong. The original's `~EyeBall`
    (0x100010f1) stores both vptrs (user-declared) and `??_GEyeBall` calls it, and `IsKindOf` follows it
    at 0x10001104, so the vftable is emitted with `~EyeBall` there; only `??_G` is late.

## Fitted, not recovered

* **StdAfx.h's include list** (2026-10-28): `<fvec.h>` before `<map>` and the order of the other
  includes are a relink-driven fit (`ls_relsearch.py`) for the head-node `_Buynode()` sweep; only
  the STL and LipsSyncCtl.h in the PCH are evidenced. Marked `// FITTED` in the file.
* The file and class names (no `__FILE__` strings in the image).

## Item 29 check of `LipsSync::Action` (2026-11-04)

* The original keeps the `i == 0` test: 0x100034f9 is `cmp [esp+10h],ebx / jne`. The calibration that
  removes it, which gives the original's allocation, therefore does not point at a missing source
  test.
* The original reads `m_nNeutral` through `m_ppMorphs[0]` inside that branch (`mov eax,[eax]`, not
  `[eax+ebp]`). `m_ppMorphs[0]` instead of `[i]` gives identical bytes (10,665): cl folds it.
* No differing displacement was found that maps to another object. Still open.
