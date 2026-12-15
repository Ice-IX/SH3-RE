# Utils.dll: whole-file rebuild from source

`Utils.dll` (65,536 bytes, 67 exports; `E:\SH3\GWX\Utils.dll`, identical in GWX and the Steam
install) is rebuilt with the MissionEngine/DrawLib recipe ([missionengine.md](missionengine.md),
[drawlib.md](drawlib.md)). About 185 functions, roughly 29 KB of code, heavy std::map/std::list
use, RTTI for the std exceptions, two dialog resources, and 19 C++ objects in the Rich header.

* Source: `src/silenthunter_root/silenthunter3/src/Utils/` (13 TUs with code, `StdAfx.cpp`
  (the /Yc object of the precompiled header, no code), `RuntimeCtl.cpp` + `TRuntime.h` (the
  discarded early object, see below), the empty `Placeholder3.cpp`, `Utils.rc` + `resource.h`,
  part headers, `build.json`).
* Layout: `re/layouts/utils.py` (`MISSING` is empty). Link: `python re/tools/relink.py re/layouts/utils.py`.
* Test: `re/tests/test_relink_utils.py` (per-TU match counts, source complete, residue bound;
  byte identity is an expected failure).

## State (2026-10-28, second pass)

The whole file links from source. Residue: **9,962 differing bytes** (the test's `RESIDUE_MAX`;
25,945 at the start of this pass, 30,136 before RuntimeCtl.cpp, 38,083 before the PCH). Every
function sits at its original address except inside InitManager, ObjectLibrary, TimeCompr and
VarSet (in-object order, below); the ICF survivor layout, the .rdata literal layout and the
Rich header are the original's. See "Second pass" for the residue table and what is left.

| TU (names not attested) | range | MATCH |
|---|---|---|
| `DatStream.cpp` | 0x10001000-0x10001395 | 12/13 (ReadString: data/size register swap) |
| `Utils.cpp` (DllMain) | 0x100013a0 | 1/1 |
| `GameplaySettings.cpp` | 0x100013d0-0x10001a4b | 15/16 (Init: zero constant CSE'd into ebx) |
| `RuntimeCtl.cpp` | none (all code discarded) | - (link evidence only: load order, Rich import count, ICF; see "The discarded early object") |
| `InitManager.cpp` | 0x10001a50-0x10002799 | 30/31 (the DIFF is sh3match pairing an `_$E` stub by order; every function's bytes match). /YuStdAfx.h. |
| `ObjectUtils.cpp` | 0x100027a0-0x10002c37 | 10/10 |
| `Language.cpp` | 0x10002c40-0x10002f63 | 8/12 (SetLanguage: one store scheduled differently; the rest are .bss layout as seen by sh3match) |
| `MiniDumper.cpp` + `Utils.rc` | 0x10002fe0-0x10003892, `.rsrc` | 1/4 by sh3match (ReportDlgProc and InitMiniDumper are byte-identical, only data addresses differ before linking; TopLevelFilter: register rotation) |
| `CString.cpp` | 0x100038a0-0x10003e31 | 13/15 |
| `Geometry.cpp` | 0x10003e40-0x100055ab | 9/14; every size is the original's (IntersectBBwithBB 0x875 since this pass). Remaining DIFFs: x87 operand order of the dot products in IntersectBBwithBB (276 bytes), stack slots of the triangle GetDistance, IntersectSphereWithBB, IntersectSphereMesh. Static buffers s_z/s_y/s_x (3 x 0x1000) at 0x1000dd58. |
| `ObjectLibrary.cpp` | 0x100055b0-0x100063c0 | 26/26 |
| `TimeCompr.cpp` | 0x100063d0-0x10006c30 | 33/33 |
| `Log.cpp` | 0x10006c40-0x10006c63 | 2/2 |
| `VarSet.cpp` | 0x10006c70-0x100079c4 | 24/24 |

`.rsrc` is byte-identical. The import set is identical (`basic_string::c_str` is now imported
by InitManager's `logic_error::what`, as in the original), and so is the load (hint/name) order
except Kernel (ObjectUtils' FadeObject) and MSVCR71 (`_findfirst`/`_findnext`, Language's
MergeDatFiles): both follow from the codegen of those two DIFF functions.

### InitManager.cpp (2026-10-28)

* **The out-of-line function at 0x10001dc0 is `_Tree::find`, not `lower_bound`.** Its body is
  `_Lbound` plus `(it == end() || key < it->first) ? end() : it`. CManagerInit::vf01/vf02 call
  `m_map.find(id)` and then walk the equal range. This was the "0x40 short" of the TU.
* **The PCH.** `what` calls `[__imp_?c_str@...]`: that is the /Yu behaviour already seen in
  MessageNet/SimData (the std exception classes come from the precompiled header). InitManager.cpp
  now includes `StdAfx.h` (`<map>`) and is compiled `/YuStdAfx.h`; `StdAfx.cpp` (`/Yc`) takes the
  place of one of the three code-less objects of the Rich header (`Placeholder.cpp` is gone).
  The PCH also moves `what`/`??_G` behind the source functions. Only InitManager shows evidence;
  VarSet/TimeCompr/DatStream with the PCH (with or without `Kernel.h` in it) change nothing or
  get worse (DatStream's `??3` placement needs `Kernel.h` outside the PCH).
* **`SInitInfo` has a user-defined copy constructor** (and a `(IInit *, int)` constructor that
  Register uses): `_Node`'s constructor then copies the value memberwise (bool as a byte, 0x3d
  bytes like the original, not a 4-dword block move), is deferred behind `_Rrotate` as in the
  original, and Register (0x3a bytes) builds the pair in place.
* **vf01** declares the iterator before the `do` loop (`it = m_map.find(id)`): the result is then
  copied from `[eax]` and kept in esi, as in the original.
* **vf02 was 0x10 short** (2026-10-28; sh3match had paired its annotation with `_$E2`, so the
  DIFF looked like a stub): the original also assigns `it = m_map.find(id)` to a declared
  iterator, and tests the key with `if (it->first != id) break;` inside the loop instead of
  `&& it->first == id` in the condition, which keeps a separate return tail for the empty range
  (`je` to a second `pop edi ... ret 4`). Now MATCH (InitManager 30/31); every later function
  of the image moved 0x10 back into place.
* Still different inside the TU (same size): the original emits `_Min`/`_Max` before
  `what`/`??_G`, and compiles `~logic_error` only on demand after `_Insert` (between the
  `logic_error`/`length_error` copy constructors), so `??_Glogic_error` inlines it there.
  Ours compiles `~logic_error` at its PCH IL position. Moving `<stdexcept>`/`<string>`/`<new>`
  in or out of the PCH, `windows.h` in it, and any order of the four member definitions did not
  change this.

### Head-node `_Buynode()` is one end sweep later in the original (all three STL TUs)

**Resolved for InitManager and TimeCompr (2026-10-28, cl-emission-order.md "Head-node
`_Buynode()`").** The head node is late only when placement new is a PCH inline whose IL
comes after `_Construct<_Nodeptr>`. That is impossible without a PCH, so the original STL TUs
were `/Yu` compiles. Where c1xx merges a PCH inline among the template instances depends on
memory use (TU and PCH content), not on source order. StdAfx.h is therefore a **fit**
(relink-driven search, `build/probes/buynode/relsearch.py`): `<math.h> <windows.h>`,
`KERNEL_DEFER_OPERATORS` + Kernel.h, UtilsInterfaces.h, `<list>`, IMessageNet.h, `<map>`.
The PCH users are InitManager.cpp (which now includes EngOperators.h itself) and TimeCompr.cpp
(new; `#include "StdAfx.h"` first).

* Residue 9,962 -> 8,829. InitManager .text 1,867 -> ~1,400: head `_Buynode`, `_Min`/`_Max`
  before `what`/`??_G` and `logic_error(const&)` now in the original's order. TimeCompr .text
  960 -> ~425: only the two `??_G` are still out of place.
* Worse in InitManager: the std exception dtor fold group is now emitted early (the original
  has it after `_Insert`), and `~IManagerInit`/`IInit::vf01` swapped. No 1-node ICF placeholder
  fit exists for these emission-order changes. `tools/ut_icf_want.json` was re-saved from this
  link: only indices 31-47 (InitManager) differ from the previous want, and the set of fold
  groups is unchanged. Placeholder3.cpp is unchanged.
  * **Correction (same day): that re-save hid a real survivor flip.** The want is now derived
    from the original image (`tools/icf_want_from_image.py utils --write`, link710-icf.md
    "Wanted survivors from the original image"). The only fold group in indices 31-47 is the std
    exception dtor group (`~logic_error`/`~length_error`/`~out_of_range`, all InitManager.obj).
    The original has its code at 0x10001ff0, between `logic_error(const&)` (0x10001fc0) and
    `length_error(const&)` (0x10002010). That is the slot of our `~length_error` copy (after
    `_Insert`). This link kept the early `~logic_error` copy (between `_Max` and `what`). The
    other index changes in 31-47 are emission order of unfolded functions, not ICF. The other 12
    groups keep the original's copy.
  * **Refit (FITTED):** Placeholder3.cpp is now one dead function with the key (1 relocation, 30
    bytes), a rel32 call to `WriteLog` (no DIR32, so .reloc's VirtualSize is unchanged). It was
    found by `ut_icfplace.py --drop-obj Placeholder3` in front of DatStream.obj; the alternatives are
    (1, 29/45/46/82/83), (2, 29) and (3, 76/77/127/128). All 13 groups now keep the original's copy,
    with no ordering errors, and the residue went from 8,829 to **7,378**.
* VarSet/ObjectLibrary: about 900 PCH configurations (also as PCH users) never moved their
  placement new behind `_Construct`. They stay non-PCH. Beware of configurations with
  Kernel.h in the PCH and no EngOperators.h in the TU: operator new then becomes an import, the
  STL bytes change, and "out of place" scores look perfect because nothing is located.
* Fragile: an edit of Kernel.h, UtilsInterfaces.h or IMessageNet.h (all inside the PCH now) can
  move the slot. If the residue jumps, re-run `relsearch.py` (about 2 s per relink).

Earlier notes (before the rule was found):

In InitManager (`_Tree`, after `erase(iterator)`), VarSet (`_Tree`, after `_Insert`) and
TimeCompr (`list`, after `remove`) the original emits `_Buynode()` (the head-node allocator)
one end-phase sweep later than our build: in all three the model has it waiting only for
`allocate`, `construct` and `destroy` (sweep 1, so `_Buynode()` lands in sweep 2), while the
original needs one of them (or something transparent behind them, e.g. `_Construct`/placement
`new`) to be compiled in sweep 2. The code bytes are identical. The cause is common to the STL
headers or to how they are included; it is not the PCH (InitManager has it, VarSet/TimeCompr
do not) and not `KERNEL_DEFER_OPERATORS`.

Second look (2026-10-28), no rule found yet:

* clemit's model reproduces **our** compile here (TimeCompr: the in-place probe below confirms
  the head node's IL slot right after `_Nextnode`/`_Prevnode`), so this is a source difference,
  not a model error. A probe `<list>` whose head `_Buynode()` calls only an import (compiled in
  place) shows its real IL position.
* The original needs an **asymmetric** delay: the value `_Buynode` (same `allocate`,
  `deallocate`) stays in sweep 2, so the late dependency must be `allocator<_Nodeptr>::construct`
  or `destroy` (or what they inline), or the deferred-list order must be
  head < `allocate` < value-`_Buynode` with `allocate` in sweep 2.
* No effect on the head node's position (TimeCompr): `/Ob0 /Ob1 /Oi- /Oy- /Os /Ot /GX /EHsc
  /GR /GR- /Gm /Zi /Z7 /G6 /G7`, `_HAS_EXCEPTIONS=0`, force-including `<memory> <algorithm>
  <vector> <string> <map> <set> <deque> <functional> <iostream> <sstream> <windows.h>
  <stdexcept> <utility> <xutility> <new>`, a PCH holding `<list>`, `<new>`, `Kernel.h` or
  `Kernel.h`+`<list>`, permuting the definitions, a non-template wrapper class, a member struct,
  a base class, an implicit or in-class constructor. A try/catch in a synthetic TU does not
  delay its function (catch-block references count like any other).
* Template wrappers (`template <class T> class TL : public std::list<T>`) move the head node's
  IL later in a synthetic TU (one level: after `_Tidy`; two levels: after `_Incsize`), not in
  TimeCompr.
* `Kernel.h` inside a PCH together with `<map>` (TimeCompr: `<map>`+`Kernel.h`, also with
  `<list>`/`<string>`/`<windows.h>`) makes the engine `operator new`/`delete` PCH inlines whose
  IL comes after `_Allocate`; `allocate` then lands in sweep 2 and the head node comes after
  `remove` as in the original, but the value `_Buynode` moves with it (original: between
  `clear` and `_Incsize`). For InitManager that PCH costs 2,245 bytes of residue
  (30,471 vs 28,226), and VarSet does not move. `layouts/utils.py` now rebuilds the PCH on
  every relink (a stale `Utils.pch` hid `StdAfx.h` edits).

### The discarded early object (RuntimeCtl.cpp, 2026-10-28)

`.idata$6` is in load order (iatfit.py --hint-name), so the original's per-DLL pull order of the
surviving imports is known. Before this object existed the rebuild differed in:

* Kernel.dll: the original pulls `sRuntimeInstance::GetData, Load, GetRuntimeClass, Clone` right
  after `EngAlloc/EngFree`, before ObjectUtils' `sVirtual` imports: the reverse vftable order
  (slots 8..5) of a class derived from `sRuntimeInstance` that does not use slot 4
  (`sAutoList::SweepSubObjects` is pulled later, by Language's CLocalVars).
* MSVCR71.dll: `??0exception(const&)`, `_CxxThrowException`, `__CxxFrameHandler` right after
  DatStream's `_purecall`, before GameplaySettings' `sprintf`; `??0exception()`/`??1exception`
  stay at InitManager's place.
* MSVCP71.dll: `??1basic_string`, the copy constructor, `basic_string(const char *)`, then
  InitManager's `c_str`.
* Rich header Import0: 241 against 190, i.e. the original loaded 51 more import members.

What the evidence fixes:

* **`<string>`.** An object that only includes `<string>` (with /MD) references exactly
  `??0exception(const&)`, the three `bad_cast` phantoms, `_CxxThrowException`,
  `__CxxFrameHandler` (MSVCR71) and `~basic_string`, `basic_string(const&)`,
  `basic_string(const char *)`, `basic_string(size_t, char)` (MSVCP71), in that symbol-table
  order: `<string>` forces the iostream/locale instances (`getline`, `operator>>`/`<<`,
  `sentry`, `use_facet`, which throws `bad_cast`; `exception`'s copy constructor comes from the
  catchable-type array). These are the original's orders. The 55 msvcprt "phantoms" of the
  first rebuild (VarSet's `<string>`) simply move to this object.
* **An `sController`-derived vftable.** `struct X : sController` with an emitted vftable
  references `Assign, Stop, Reset` (sController), `DeleteMe, Action` (sRefTarget),
  `GetData, Load, GetRuntimeClass, Clone` (sRuntimeInstance), `SweepSubObjects` (sRefTarget),
  `Message` (sVirtual), in reverse slot order: only the four sRuntimeInstance ones are in the
  image. A class derived directly from `sRuntimeInstance` (like CLocalVars) would pull
  `??0sRuntimeInstance`, `IsKindOf` and `??1sRuntimeInstance` early, which the original does not.
  The .act controllers built on `TRuntime.h` are `TRuntime<T, id, sController|sRenderController,
  RuntimeBase>` and import sRuntimeInstance's `GetRuntimeClass`/`Clone` (TRuntime does not
  override them); the object must not emit a `RuntimeClass` vftable (it would pull
  `sAutoList::SweepSubObjects` early).
* **All its code is COMDAT** (/Gy): an unused class and a factory function are discarded
  entirely; the object has no non-COMDAT data.
* **A DLL whose imports are all discarded leaves the import directory** (link warns LNK4089,
  "all references to 'x.dll' discarded by /OPT:REF"; checked with a probe import library).
  Such a DLL would still be one more label run in the IAT qsort.

`RuntimeCtl.cpp` (replacing Placeholder2.cpp, linked right after DatStream.obj) is a
reconstruction that satisfies all of this: `TRuntime.h` (a minimal `TRuntime<T, id, BASE>`
template; the name is attested, the contents are not), a look-at controller
`CLookAtCtl : TRuntime<CLookAtCtl, ..., sController>` with a `std::string` member, and a
factory. Its 51 phantom-only import members (45 Kernel, 3 MSVCR71, 3 MSVCP71) give the Rich
Import0 count 241. The DLL split of those 51 is not attested (see the IAT below), nor is the
class: any content with the same imports, COMDAT keys and order would do. Its COMDAT list was
tuned for the ICF survivors (see "What is left in the residue").

### IAT order (still open)

* The IAT is the CRT qsort of the `.idata$5` contributions by DLL name. A null thunk carries its
  DLL's name too, so the permutation depends only on the **length of each DLL's run** (all
  labels of a run are equal, `crt_qsort` compares nothing else). Only the per-DLL import counts
  of the original (visible + phantom) are unknown.
* With the object's `<string>` instances and its sController vftable in place (the 55 msvcprt
  phantoms moved to it, 10 Kernel phantoms), the remaining 41 extra entries split over
  Kernel/MSVCP71/MSVCR71 only (and optionally one more all-phantom DLL run of `property`,
  `DrawLib`, `SimData` or `ADVAPI32` at any library position),
  no split makes KERNEL32, USER32, MessageNet and FileManager come out exact. Scanning the
  Kernel/MSVCP71/MSVCR71 lengths over 37..89/57..109/30..74 never makes KERNEL32 or MessageNet
  exact (USER32 and FileManager often are). 1.8 M random splits that also put phantoms at the
  front of the KERNEL32/USER32/MessageNet/FileManager runs never got more than two of those
  four exact. So the original's label sequence differs in another way than the counts of this
  object: phantom imports of other objects, another round, or a library order we do not have.
  Tools: scratch `iatx.py`-style exact check = `linkorder.crt_qsort` on the label sequence +
  embedding of the hint/name order.
* Language.cpp now calls `_getcwd` (direct) and `itoa` (OLDNAMES): the original loads `_getcwd`
  in round 0 between `_findnext` and `_mbsrchr`, and `_chdir`, `_itoa` in round 1 (the two
  OLDNAMES records of the Rich header are `chdir` and `itoa`). Same code bytes.
* The remaining load-order differences are codegen: a function's imports enter the symbol table
  in reverse order of their references in the emitted code (MergeDatFiles: ours
  `_findclose, _findnext, _findfirst, _getcwd`, the original `_findclose, _findfirst, _findnext`
  because its unrotated loop caches `_findnext` in ebx before `_findfirst` in ebp), and
  ObjectUtils' FadeObject (`GetColor` before `ReplaceMaterial`, the finders' vftable imports
  before `HFindByID`).

### What is left in the residue

* **Order inside objects.** sh3match flags functions emitted before a lower-addressed one:
  InitManager (`what`/`??_G` vs `_Min`/`_Max`, `~logic_error`, head `_Buynode()`),
  TimeCompr (`??_GITimeComprManager` after `Init` instead of after `GetFrameTime`,
  `??_GCTimeComprManager` before `vf13`, head `_Buynode()`), VarSet (head `_Buynode()` before
  `find`), ObjectLibrary (`erase(iterator)`). Sizes: Language is 0x10 short (MergeDatFiles:
  the original keeps an unrotated one-trip loop; signed/unsigned/pointer/byte-offset indices,
  `while`, `if (h != -1)` and `fd` outside the loop all unroll it), Geometry 0x20 short
  (IntersectBBwithBB). Every later function then moves. (`IEngLoader::MergeDatFiles`: the
  original's loop is `for (edi = 0; edi < 4; edi += 4)` with the test at the top, `_findnext`
  cached in ebx before `_findfirst` in ebp, and a direct `call [_chdir]` for the final
  `chdir(cwd)`; a byte-offset `for`, a pointer `!=` loop, a `while`, a `goto` loop, a count
  variable and `== 0` for `_findnext` all still unroll the one-trip loop.)
  * `#pragma inline_depth` does not give the original's non-inlined `c_str` (that is the PCH).
* **ICF survivors: now the original's.** `icfcheck.py` reproduces the link exactly, and the
  survivors are CString::Size (not DatStream's GetPos), an ObjectUtils finder `??_G` (not
  Geometry's), Log's empty function (not `IInit::vf02` in InitManager), `~length_error` right
  after `_Insert` for the std exception destructors (where the original's late `~logic_error`
  sits), and copies of ObjectLibrary's two identical maps that give the original order
  (`_Max`/`_Min`/`_Rrotate` both from the same map, either one). They come from RuntimeCtl.obj's
  discarded COMDAT list (scratch search: compile a variant of the object, model its COMDATs in
  link's ICF arrays with `linkicf.fold` and the real CRT tail of the arrays, and compare the
  resulting order of kept sections with the original's: "layout equivalence", two survivors
  are equivalent when no kept section lies between them). Any change of a misordered section
  (head `_Buynode()`, InitManager's exception members, TimeCompr's `??_G`) or of a function
  size changes the sort again: re-run that search after such a fix. RuntimeCtl.cpp's helper
  members (`Pause`, `GetTurnRate`, `AlignDir`, `MakeKey`) and the order of its definitions
  are that search's choice, not evidence.
* **Rich header**: reproduced (Import0 241 with RuntimeCtl.cpp's 51 phantom imports).

## Second pass (2026-10-28): 25,945 -> 9,962

Tools (new): `tools/utils_residue.py` (bytes per section and per TU range, with the count of IAT
call operands), `tools/ut_order.py` (our map vs the annotated addresses, first displaced symbol
per shift), `tools/ut_icf.py` (linkicf model of the relink compared with the wanted kept-section
layout `tools/ut_icf_want.json`; `--save-want` recorded it from the start-of-pass link whose
survivors were the original's; since 2026-10-28 the want is derived from the original image by
`tools/icf_want_from_image.py` and checked per fold group), `tools/ut_icfplace.py` (dead-node fit, as fm_icfplace.py),
`tools/ut_icffit2.py` (two knobs: RuntimeCtl's LookAtMiscKeys key + one placeholder node),
`tools/ut_iat.py` (the IAT qsort from the relink's /VERBOSE load sequence; reproduces our IAT
exactly, phantoms included).

| class | start | now | fix |
|---|---|---|---|
| MergeDatFiles 0x10 short, every later function shifted | ~5,500 | 0 | `goto top` in front of the `while` keeps the one-trip loop rolled (codegen-recipes item 6); MATCH |
| IntersectBBwithBB 0x15 short (Geometry..VarSet shifted) | ~9,000 with ICF | 0 (276 in-function) | `Transform3D::GetColumn` is a Kernel header inline cl declines to inline: an out-of-class `__declspec(noinline) inline` definition in Geometry.cpp (no Kernel.h edit) stops the import caching, ebx goes to `bExistsParallelPair`; size now 0x875. A-axis blocks as loops over `Dot()` (Eberly's form) cut the operand-order diffs 419 -> 276 |
| ICF survivors after the size changes | +13,000 | 0 | Placeholder3.cpp: one fitted dead function, linked FIRST (ut_icfplace.py; refitted after every COMDAT change, now key (0, 21)) |
| FadeObject (ObjectUtils) | 161 + Kernel load order | 0 | same recipe for `sMaterial::GetColor`; the material null test as a block, not `continue`. MATCH; Kernel hint/name order now the original's except slots 6-10 (HFindByID before the finders' sVirtual imports) |
| .rdata literal layout (all of .rdata shifted) | ~1,000 | 0 | the original has `""`, "MiscSettings", "AlwaysAutotargeting" and the autotargeting comment *in front of* GameplaySettings' strings (0x1000925c): their first COMDAT definition was in the discarded early object. RuntimeCtl.cpp's `LookAtMiscKeys` uses them (cl allocates an object's literals in reverse order of first use); MiniDumper's `g_pszLabelVersion` needs external linkage (the original emits it, .rdata 0x10009604) |
| Geometry .rdata order | ~100 | 0 | `CBBoxFinder`'s ctor declared in class and defined `inline` in front of ComputeBoundingBox: its vftable follows the floating constants and CBSphereFinder's |

What is left (9,962 at the end of the second pass; 8,829 after the head-node PCH fit above): headers 5, .text 8,507, .rdata 667, .data 33, .reloc 750 (at 9,962).

* **In-object order** (~5,000 incl. .reloc/.rdata): the head-node `_Buynode()` in InitManager,
  ObjectLibrary, TimeCompr, VarSet (unchanged, see above); InitManager's `what`/`??_G` before
  `_Min`/`_Max`; TimeCompr's `??_GITimeComprManager` and `??_GCTimeComprManager`.
  * Tried: `~ITimeComprManager` declared out of line (opt-in macro in UtilsInterfaces.h) and
    defined `inline` after EngOperators.h in TimeCompr.cpp puts `??_GITimeComprManager` in place
    after GetFrameTime as in the original, but no ICF fit exists then (ut_icfplace.py 1 node, 2
    nodes in front of DatStream, ut_icffit2.py: 0 hits), net +8,800: reverted (header untouched).
  * Source-order permutations of InitManager's five definitions change nothing (template IL order
    is by class instantiation).
* **IAT order** (~1,500: IAT/INT in .rdata, ~480 call operands, the import thunks in the CRT
  range). `ut_iat.py`: per DLL our IAT differs in Kernel 26, KERNEL32 13, MessageNet 25,
  FileManager 23, MSVCR71 12, MSVCP71 2 slots (USER32 exact). A brute-force search over the per-DLL
  run lengths with phantoms anywhere in a run (permutation-pattern containment, real VC7.1 CRT
  qsort; scratch `build/uwork/iats/iatsearch.c`, sum of imports fixed at the Rich count 241,
  MSVCP71 >= 45 phantoms) found no hit in the part it covered before it was stopped (partial run), which supports the earlier
  conclusion: the original label sequence is not contiguous runs (another round or other
  libraries' pulls between the runs).
* **Function DIFFs**: GameplaySettings::Init (zero in ebx; chained/memset/`if (f)`/inline-helper
  forms tried), MiniDumper TopLevelFilter (register rotation, one byte), Geometry (above),
  DatStream ReadString, CString (2), SetLanguage.
* **.data** (33): the original has 4 bytes less before the type_info RTTI descriptor and 8 more
  before `__security_cookie` (VirtualSize 0x3e10 vs 0x3e08); CRT objects, not resolved.
* **.reloc**: VirtualSize 0xd78 vs ours 0xdbe: the original's discarded code had 35 fewer DIR32
  fixups than ours (RuntimeCtl.obj's contents are a constraint here, link710-icf.md).

## Link facts

* Import directory: Kernel.dll, KERNEL32.dll, USER32.dll, MessageNet.dll, FileManager.dll,
  MSVCP71.dll, MSVCR71.dll (library order in the layout).
* Rich header: `96/3077 x19` = 13 TUs + 3 CRT C++ objects + StdAfx.obj + RuntimeCtl.obj + 1 empty placeholder.
  `105/2067 x2` = two OLDNAMES aliases: Language.cpp calls `chdir` and `itoa` (`_getcwd` directly).
  `93/2067 x2`: kernel32's import library was built by 7.10.2067 (as for sh3.exe); only
  7.10.2179 libraries are at hand, so `POST` relabels the two records and recomputes link's
  checksum. The original lists cvtres (94) after the export record (92), i.e. link ran cvtres
  itself on a `.res`; `POST` reorders the two entries. PE header at 0x100 (13 slots).
* TimeCompr.cpp defines the engine operators late (`KERNEL_DEFER_OPERATORS`, `EngOperators.h`
  after `GetFrameTime`) and `WriteInt` out of class there: this puts `WriteInt` where the
  original has it.
* `tools/icfcheck.py` now leaves out `.text$x`/`.text$yc`/`.text$yd` COMDATs (not in link's ICF
  array); with that it reproduces every fold group and survivor of this relink.
* `.rsrc`: `Utils.rc` holds the report dialog (0x84, DIALOGEX) and an unused "Debug Info"
  dialog (0x83, DIALOG). rc.exe 5.2 + cvtres 7.10.2240 (the `@comp.id` is patched to 94/3052).
* Dynamic initializers (`__xc`, 7): GameplaySettings (atexit only, the ctor is constant-folded
  into `.data`), InitManager, the default object library (vptr folded into `.data`), the
  library map, the time compression manager (`ctor(true)`), Log (`s_hLogModule = g_hInstance`),
  the default variable set. They live in `.text$yc`/`.text$yd`, which are **not** ICF candidates
  (`icfcheck.py` now skips them).
* `operator delete` (`??3`, 0x10001160) survives because the CRT's `type_info` vector deleting
  destructor references it. Its position comes from DatStream.cpp, which defines the engine
  operators (`KERNEL_DEFER_OPERATORS` + `EngOperators.h`) right after `Flush`.
* Timestamps 0x42AE9933. `Trace`, `WriteLog` and `IInit::vf02` are one folded empty function.

## Facts and recipes found (in addition to the ones of the first pass)

* **Deferred functions** (calling a not-yet-defined inline function, e.g. a compiler-generated
  `??_G` or base constructor) come out at the end of the object in a non-obvious order: for
  three of them defined in the order C, D, L the emission was D, L, C (ObjectLibrary.cpp).
  A user-declared inline constructor in the base (`IDatRead() {}`, `IDatWrite() {}` in
  DatStream.h) keeps the derived constructor and `NewDatStream` from being deferred.
* **Inline virtuals of a local class** are emitted when its vftable is first needed; whether
  `??_G` lands before or after the user (Sweep/CloneObject in ObjectUtils.cpp) depends on
  whether the constructor is user-declared.
* **`<map>` before `Kernel.h`** (InitManager.cpp, tried): the std exception classes are then
  defined before the engine operator delete, and their `??_G` move behind `_Tree::_Max`.
* **Static object before its out-of-line constructor** (GameplaySettings.cpp): the dynamic
  initializer is still constant-folded, and `GetGameplaySettings` is emitted before the ctor.
* **`find(name)` with implicit `std::string` conversion** + `?:` (VarSet.cpp) gives the
  original's `lea` of the temporary and the duplicated return tails; `find(std::string(name))`
  does not. `Map::iterator it; it = m.find(k);` (declare, then assign) gives the original
  GetLibrary shape. `std::pair<It, bool> r = m.insert(...); if (!r.second)` reads `.second` from
  the local.
* **MessageNet stream helpers**: `WriteInt` matches only as the mirror of `ReadInt`:
  `unsigned int x = v; p[0] = ((unsigned char *)&x)[3]; ...` (this also explains sh3.exe's
  STUB 0x429230 "re-reads v after every byte store").
* x87 temporaries: `TransformPoint` matched only with `float x, y, z` computed in order and
  stored `out[2], out[0], out[1]`. `if (v < 0) v = 0; a[i] = v;` vs `?:` changes `fcom`/`fcomp`.
* `recursive ? 1 : 0` gives the `setne` of FindCtl. A `RECT rc[2]` array (not two RECTs) gives
  ReportDlgProc's stack order, with `(d.left + d.right - (w.right - w.left)) / 2`.
* The class-level `UTILS_API` on `IEngLoader` and `utl::FullHSweep` produced an exported
  `operator=` that the original does not have: both are member-level exports now.

## Header changes (Utils headers only; check_imports: Utils 25/25, TOTAL 477/477)

* `UtilsInterfaces.h`: `ITimeComprManager` slots named and typed (Init, Release, GetComprName,
  SetCompr, GetCompr, SetTimeCompr, IsLimited, GetFrameTime; the slots sh3.exe calls by
  placeholder name keep `vf06/vf09/vf11/vf12/vf13` and their int arguments, with void returns);
  new `ITimeComprListener`; `IVariables` (Release, SetFloat (void), GetFloat, IsEqual, Test,
  Remove); `IObjectLibrary` (Get, Add, Remove; no virtual dtor).
* `UtilsMisc.h`: `IEngLoader` member-level exports. `utlObject.h`: `FullHSweep` member-level.
* `DatStream.h`: inline default constructors of `IDatRead`/`IDatWrite`.

## Gaps in shared headers (worked around locally)

* `IMessageNet.h`: `SIDNet`'s client view has noinline ctor/`operator=`; Utils.dll's header had
  them inline (TimeCompr.cpp uses a local `SComprID`). `CMsgStream` has no Read/WriteInt
  (local `CComprStream`, as sh3.exe's TUs do).
* `IEngLoader` has no virtuals in Utils.h; MergeDatFiles calls slot 1 (`LoadQuiet`) through a
  local interface (sh3.exe's `CSceneEngLoader` defines Load/LoadQuiet).
* `Transform3D::GetColumn` and `sMaterial::GetColor` (Kernel.h): Utils.dll's code calls them out of
  line through `[__imp_]` at every site, so Geometry.cpp / ObjectUtils.cpp define them locally as
  `__declspec(noinline) inline` (stops import caching). Decision (coordinator): keep these local to
  Utils; move them into Kernel.h only if another client DLL shows the same out-of-line call
  pattern - then ask the Kernel agent to do it (with header_guard).

## 2026-11-03: function mismatches classified (item 20 = codegen-recipes #20 register choice); 7,378 -> 7,338

Fixed: **CString(int) 0x10003a60 and ??_F 0x10003d60** (MATCH, CString.cpp 15/15). The original's
dead `mov eax,[esi+8]; xor ecx,ecx` after the buffer test is `memset(m_pBuf, m_nSize, 0)`: fill
value and count swapped, so it reads m_nSize as the fill byte and clears nothing (ours had
`memset(m_pBuf, 0, 0)`). test_relink_utils `RESIDUE_MAX = 7338`; `icf_want_from_image.py utils`
unchanged (0 wrong, 2 undecided).

Remaining DIFFs by kind:
* **Item 20 (register choice):**
  * DatStream `ReadString` (10 bytes): the two hoisted member loads `m_pData` ([+4]) and `m_nSize`
    ([+0xc]) are in ebx/ebp, and `m_pData + m_nSize` adds into the first; the original has m_nSize in
    ebx (the add's target) and m_pData in ebp. Unchanged by the operand order of both sums, compare
    direction, `&m_pData[m_nSize]`, `unsigned`/`long` m_nSize, `max` test order. A probe with one
    extra use of m_pData (store to a global) makes m_nSize the add's target, so the tie is
    use-count-sensitive. The source form that adds that use was not found.
  * MiniDumper `TopLevelFilter` (register rotation, one byte in place).
  * GameplaySettings `Init` (constant 0 in ebx vs another register; same kind as FileManager's
    CreateIniData).
* **Not item 20:** Geometry: x87 operand order in IntersectBBwithBB (276), stack slots in the
  triangle GetDistance, IntersectSphereWithBB, IntersectSphereMesh. Language: `.bss` layout seen by
  sh3match (reloc-only), plus SetLanguage's one scheduled store. MiniDumper ReportDlgProc and
  InitMiniDumper: reloc-only (data addresses before linking). InitManager `logic_error::what`:
  sh3match pairing (bytes match).
