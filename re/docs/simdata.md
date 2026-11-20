# SimData.dll: whole-file rebuild from source (not yet byte-identical)

`SimData.dll` (167,936 bytes, 744 exports, base 0x10000000; `E:\SH3\GWX\SimData.dll` == Steam) is
relinked from source with the recipe of [missionengine.md](missionengine.md) / [drawlib.md](drawlib.md).
The link is complete (every export, import and section is present). It is **not**
byte-identical: the order in which cl emits functions inside each object differs from the original,
so the code is shifted from the first function on (see **Residue**).

* Source: `src/silenthunter_root/silenthunter3/src/SimData/` (TU_MAP.md has the per-TU address ranges).
* Rebuild: `python re/tools/relink.py re/layouts/simdata.py` writes `build/relink/simdata/SimData.dll`.
  It currently prints `103104 differing bytes` (same file size as the original; fourth pass).
* Test: `re/tests/test_relink_simdata.py`. It checks link success, identical export names/ordinals,
  import-DLL order, and a residue bound (`RESIDUE = 103104`, lower it as the rebuild improves);
  `test_byte_identical` is `expectedFailure`.
* Diagnostics: `python re/tools/simdata_relink.py {place|exports|rich|diff}`: function placement
  against the sh3match bindings (absolute, and "same distance from the previous function"), export
  and Rich-header comparison, and differing bytes per section/function. `SIMDATA_MAP` selects another
  link map. `SIMDATA_PCH=0` makes the layout compile every TU without the PCH (for comparison).
* Order tools: `simdata_order.py [runs] [TU ...]` (original function order vs our emission index
  per object, '|' at every run break), `simdata_rdata.py [lo hi]` (original .rdata/.data items in
  address order with the object that owns them in our link), `simdata_pchtry.py VARIANT.h ...`
  (relink with a variant StdAfx.h, report residue and `place` counts, restore).

## Toolchain and link (what is reproduced)

* cl 13.10.3077 with the project's `build.json` (`/O2 /MD /W3`, `SIMDATA_EXPORTS`, `/I ../../../LIB/Include`,
  no /GS, no /EHsc). `StdAfx.cpp` is compiled `/YcStdAfx.h`, the others `/YuStdAfx.h`.
* Objects, in order (address order of the TUs): `MissionObjects Sides Equipment Mission UnitNames
  OrdnanceUnit Platforms RandomUnits UnitsRoster SimData StdAfx Units`. StdAfx.obj (the
  compiler-generated members and exported inline members of the dllexport classes, 0x10014660-0x1001766f)
  sits between SimData.obj and Units.obj, as the original's code shows.
* Libraries, in order: `Kernel.lib` (build/implib), `kernel32.lib` (vc71), `AdvAPI32.Lib` (PSDK 2003,
  GetUserNameA), `MessageNet.lib`, `FileManager.lib`, `msvcprt.lib` (build/implib), `msvcrt.lib`,
  `oldnames.lib` (VC7.1). This reproduces the import directory order Kernel, KERNEL32, ADVAPI32,
  MessageNet, FileManager, MSVCP71, MSVCR71.
* `/DLL /OPT:REF /BASE:0x10000000` (ICF on by default). The 0x1000 file alignment of the original comes
  out by itself (link's /OPT:WIN98 default for an image of this size; MessageNet.dll is the same).
* Exports: `__declspec(dllexport)` classes (79 vftables are exported, so no .def file); ordinals are
  link's name order. All 744 names match.
* Post-link: the two link timestamps (file header, export directory) are set to 0x42AE9944.

### Source additions made for the link

The function-level sources only contained one copy of each pair that /OPT:ICF folds into one
address; the other names were undefined at link time. Added (no annotation: they have no address of
their own; comments name the surviving copy):
* `Platforms.cpp`: `CLand::Save`, `CLand::GetAirGroup`, `CLand::Load` (= CSea's, 0x1000dc50/0x1000e1b0/0x1000f730).
* `UnitsRoster.cpp`: `CUnitsRoster::Clear` (= `CCargoList::Clear`, 0x10005600).
* `OrdnanceUnit.cpp`: `COrdnanceUnit::CopyWPFromUnit` (= `CUnit::CopyWPFromUnit`, 0x10017f40).
* `SimData.h` (SIMDATA_EXPORTS view only): `CUnit`/`CUnitGroup::GetTypeID/IsType` and
  `CMissObjID::GetTypeIDObj` are class-inline (they are in StdAfx's block; GetTypeIDObj is folded
  with `TVector<void *>::size` at 0x10014670).

sh3match after the changes: MissionObjects 182/189, Sides 15/16, Equipment 37/37, Mission 87/93,
UnitNames 38/38, OrdnanceUnit 14/14, Platforms 64/67, RandomUnits 43/45, UnitsRoster 51/52,
SimData 23/28, StdAfx 124/128, Units 38/39 (no regressions). check_imports: 477/477, 5/5.

## Residue (2026-10-27): 125,269 bytes (146,695 -> 134,703 -> 125,269)

| part | bytes | 1st pass | before |
|---|---|---|---|
| size difference | 0 (same size, 167,936) | 0 | 4096 |
| headers (Rich: 15 vs 18 C++ objects, 68 vs 67 imports; section sizes) | 95 | 97 | 106 |
| .text | 87,575 | 95,175 | 97,395 |
| .rdata | 33,244 | 34,779 | 37,158 |
| .data | 10 | 15 | 3,950 |
| .reloc | 4,345 | 4,637 | 3,990 |

Per-object code extents against the original: `simdata_objsize.py` (start drift and size
difference per object; UnitNames.obj starts at its original address, 0x1000b8d0).

What changed (see **TU split study** below): the base-class inline bodies and the engine operators
moved out of the PCH (-2,127 bytes; the byte count moves little while everything is shifted, but
34 functions are now at their original address instead of 0, and 480 instead of 435 at the
original distance from their predecessor), and Sides.cpp/Equipment.cpp got their named `.rdata` constants (-9,865 bytes; the
.rdata of Sides/Equipment was 0x1d0 short, which also made the image one 0x1000 page short).

**Function-mismatch residue** (what would remain with a correct layout): 30 of the 746 annotated
functions are not MATCH. Where sh3match binds them correctly they differ in about 1.2 KB
(register allocation: Mission's AddUnitsToGroupFromRandomEntry, UpdateUnitsConfiguration,
FilterMissionByDates, LoadPlatforms, CUnitGroup::ComputeCenterPoint, the SimData.cpp date
functions, ...). The original code extent of all 30 functions is at most ~18.7 KB, an upper bound.
**Everything else (~128 KB or more) is layout residue.** Measured with `simdata_relink.py place`: 34 functions are at
their original address, and 480 of 746 are at the original distance from their predecessor. So
the runs are right, and functions are missing, added or reordered between them.

## Open item: the in-object function order (cl /Yu emission)

(Partly resolved, 2026-10-27: see **TU split study** at the end -- the inline bodies of the base
classes and the engine operators are now outside the PCH. The notes below are the earlier state.)

The original order inside each object is not what our /Yu compile produces.

1. **Under /Yu, cl defers every function that references an inline function from the PCH.** This
   includes references that are inlined. Such functions go to the end of the object. The PCH
   inline functions themselves are generated lazily, walking the PCH's inline functions in
   definition order at a rate that grows with the size of the TU functions being compiled.
   Experiments (scratch TUs, cl 13.10.3077):
   * a 300-function PCH prefix delays the PCH inline functions to the end of the TU;
   * big TU functions bring them forward;
   * a function compiled after its PCH inline callee was generated is not deferred.

   Without a PCH, inline functions are emitted at their definition point and only references to
   later-defined functions or templates defer. Options such as /Ob0-2, /Zi, /Z7, /GR, /EHsc and
   /Gm do not change this.
2. The original objects look like *early* PCH generation. In Sides and Equipment, constructors
   (which inline the PCH `CTypeID()`) stay in source order. In our build they are deferred, and
   the GetTypeID/IsType functions run ahead of them.

   A second piece of evidence: `std::logic_error::what()` (Mission.obj, 0x1000b8c0) has
   `basic_string::c_str` inlined. Our /Yu build emits it in UnitNames.obj with a call to
   `__imp_?c_str@...` (c_str was not generated yet when it was compiled). That adds the 68th
   import, which shifts the IAT by 4 bytes. A non-PCH compile inlines it, as the original does.
3. The TUs can't simply be built without the PCH: every TU would then emit the implicit copy
   ctors/operator= of every dllexport class (link keeps MissionObjects.obj's copies), and the
   StdAfx block would disappear. `SIMDATA_PCH=0` shows this: the TU-internal order improves
   (MissionObjects 129 vs 112 functions at the right relative distance), but StdAfx falls from 55 to 31,
   and the total is the same within 1% (147,886 bytes).
4. Other mismatches seen:
   * (done) MissionObjects starts with `operator delete` (0x10001000), ahead of the Save block. That needs
     a TU-level definition, i.e. the DrawLib `KERNEL_DEFER_OPERATORS` pattern.
   * Equipment's internal `CAirSquadron` members follow `CAirGroup::Save`. The class is probably
     defined after the Save block.
   * Equipment's `??_E` functions are in class order (CEquipment, CSensorCfg, CLoadout, CCargoList,
     CAirGroup), but ours are alphabetical.
   * Rich header: 18 C++ objects in the original vs 15 here (12 TUs + 3 CRT); no TU split is
     supported by the order/data evidence (TU split study). Three more objects
     are needed: placeholders as in MissionEngine/DrawLib, or a TU split that the
     emission order would also reveal.
   * Not emitted at all: the IsOrdnanceType COMDAT at 0x100065f0 and logic_error::what in Mission.obj.

Next steps:
* Model the /Yu lazy generation: how many PCH entries are generated per TU function, as a function
  of size.
* Use the model to work out which inline functions the original PCH (StdAfx.h -> SimData.h,
  SimExternalData.h, TVector.h, Kernel.h, `<map>`) defined, and in what order.
* Before that, try reducing what the PCH holds (e.g. `<map>`/SimExternalData.h outside it) and
  check with `simdata_relink.py place` and the pertu numbers.

The StdAfx agent reports the same kind of order mismatch inside StdAfx.obj ("the original header
defined the simple classes first and the classes with TVector members later").

## TU split study (2026-10-27): no evidence for merged TUs

Hypothesis tested: the Rich header's 18 C++ objects (ours: 12 TUs + 3 CRT = 15) mean three of
our TUs are two original objects each, which would explain the in-object order.

Evidence looked for, per TU (`simdata_order.py`, `simdata_rdata.py`):
* **Run restarts in the code order.** Every TU shows the same pattern, not a restart: in the
  original each class's constructor comes *before* its GetTypeID/IsType/destructor (source
  order), in our /Yu build the constructors (and everything else that uses a PCH inline such as
  `CTypeID()`, `operator delete`, `StrDup`) were deferred to the end of the object. Sides,
  Equipment, Platforms, RandomUnits, UnitsRoster, Units all have it; it is the open item below,
  not an object boundary.
* **Object-end clusters.** The only mid-object cluster that looks like an object end
  (MissionObjects 0x10002240-0x100023df: the TVector<void *> members and the trigger adjustor
  thunks, followed by CMapPos::RandomizeWithDistance) is lazily generated PCH inline code: the
  .rdata items around it (TVector.h `__FILE__`, then 2*pi and 1000.0f of RandomizeWithDistance)
  continue the same object's sequence, and the CMapNote/CMapZone/... Save methods of the "second
  half" are in the first half's Save block. Mission.cpp's W7 thunks at 0x10006ce0 are the same.
* **.rdata/.data ownership.** The original .rdata is one contiguous run per existing TU in link
  order; inside each, the string literals follow the same "per function reversed, functions in
  order" sequence as our objects. No second run, no second non-COMDAT block, no fresh 16-byte
  .data boundary (.data has only UnitNames' RTTI, UnitsRoster's `s_aszNamesDirs`, SimData.cpp's
  block). The only unexplained item: 36 bytes of plain .rdata at 0x1001a8f8, ahead of Mission's
  literals (floats 0, 500, 0, 0, 5, 5, 90, 0, 0; unreferenced): Mission.cpp's own plain .rdata
  (a const table that /OPT:REF cannot drop), not a separate object.

Result: no split was made. The three missing C++ objects are, as in MissionEngine.dll and
DrawLib.dll (one unexplained object each), objects that left nothing in the image; placeholders
would only fix the Rich bytes and were not added.

### What the order difference really is: PCH inlines (controlled experiment)

Scratch TU (`/Yc` pch.h + `/Yu` tu.cpp, cl 13.10.3077): a dllexport class whose inline
constructor is defined *in the PCH* makes every TU function that uses it go to the end of the
object (`g1 f ~A g2 ??_I A() mk ??_E`); the same inline defined in the TU after
`#include "pch.h"` is emitted at its definition and nothing is deferred (`A() g1 mk f ~A g2 ...`).
Reordering the PCH's own headers changes nothing (`simdata_pchtry.py`: CRT headers last 146,657;
`<map>` must precede SimData.h).

So the original TUs saw those inline bodies **outside** the precompiled header. Applied:
* `StdAfx.h` defines `KERNEL_DEFER_OPERATORS`; every TU includes `../Kernel/EngOperators.h`
  right after StdAfx.h (DrawLib pattern). MissionObjects.obj now starts with `operator delete`
  (0x10001000) as in the original.
* SimExternalData.h is no longer included by SimData.h in the DLL view (SimData.h declares
  `StrDup` only); every TU includes it after StdAfx.h, MissionObjects.cpp after its Save block
  (StrDup is emitted at 0x10001720, after the Save methods). `__FILE__` is unchanged.
* The DLL-view inline bodies of CTypeID, CEarthCoords, CMapPos (ctors/dtors) and CMissEngineObj
  are declared in SimData.h and defined in SimExternalData.h (DLL view, after StrDup, so line 112
  is unchanged). MissionObjects.cpp (`SIMDATA_BASES_INLINE_IN_TU`) and RandomUnits.cpp
  (`SIMDATA_MISSENGINEOBJ_INLINE_IN_TU`) define them themselves at their annotations, where the
  original emits them.
* sh3match: byte-identical twins that differ only in their vftable now tie-break on the image's
  exported vftables, and destructors (`??1X`) find their source line (the regex took the `1`
  into the name). Without this, RandomUnits' ~CMissEngineObj/??_E bound to the identical
  ~CTypeID/??_ECTypeID copies the TU now emits. DrawLib 12/12, 33/33, 36/36 and all SimData/client
  numbers unchanged or better (MissionObjects 183/189).

Remaining order issues (largest first): the vector deleting destructors (`??_E`) and adjustor
thunks are still emitted at the end of each object (the classes are defined in the PCH before
operator delete; the original emits them after each class's members); the exported TVector<void *>
members are taken from Sides/Mission instead of MissionObjects 0x10002240; CEarthCoords(CEarthCoords *)
is still deferred; MissionObjects' vftable/__real .rdata order follows the emission order; the
CAirSquadron vftable precedes Equipment's literals; the 36-byte Mission table is missing; Sides'
named constants land 8 bytes late (0x1001a6a0 vs 0x698: MissionObjects' .rdata ends 5 bytes later).

## Second pass (2026-10-27): PCH header order, Mission's table (125,269)

* **PCH header order** (-7,847 bytes). Scratch TUs (/Yc + /Yu, functions large enough that cl
  generates pending functions between them) show that PCH inline functions defined *ahead of*
  the dllexport classes delay the generation of the classes' `??_E`/inline members to the end
  of every object: `<windows.h>`, `<math.h>`, `<map>` and Kernel.h each do it; stdio/string/
  stdlib and TVector.h do not; the same headers *after* the classes do not. StdAfx.h is now
  stdio/string/stdlib, TVector.h, Kernel.h, SimData.h, FileManager.h, windows.h, math.h, `<map>`.
  SimData.h's DLL view no longer includes windows.h (it forward-declares `_SYSTEMTIME` and the
  dllimport `atan2`/`sqrt` its exported inline members use), and `TNamesMap` is declared there
  and defined in StdAfx.h after `<map>` as `class TNamesMap : public std::multimap<long,
  sNameInfo *> {}` (UnitNames 38/38 unchanged). Kernel.h after SimData.h is worse (134,770).
* **Mission.cpp's unreferenced table** (-1,587 bytes): `extern const float
  g_afMissionDefaults[9]` = {0, 500, 0, 0, 5, 5, 90, 0, 0} gives the 36 bytes of plain .rdata at
  0x1001a8f8 (lands at 0x1001a8fc: Equipment's .rdata is 4 bytes short).

Tried and reverted (worse in bytes, kept here as evidence):
* `template class __declspec(dllexport) TVector<void *>` moved from SimData.h into MissionObjects.cpp
  (at 0x10002240): MissionObjects then emits ctor/[]/erase/clear/resize/push_back/insert as in the
  original, but the /Yc object generates only dtor/operator=/copy ctor (the original: size,
  TVector(long), capacity, bufbytes, pop_back, operator=, copy ctor), and those three lose their
  exports (741/744). A scratch TU confirms the rule: an explicit instantiation in a /Yu TU emits
  (and exports) only the members the /Yc compile did not generate. Member-wise dllexport
  instantiations of in-class members are rejected (C2375/C3190); `extern template` in the PCH plus
  the TU instantiation is C2949. Open: what made the original /Yc generate exactly that set.
* CAirSquadron's members defined after Equipment's Save block (the original order): `??_G` moves to
  the end of the object and one match is lost (36/37).
* CMissEngineObj's inline members defined only from RandomUnits.cpp on (so MissionObjects.obj does
  not emit them, as in the original): RandomUnits gets closer (-0x30) but MissionObjects is then
  0x1a0 short and the total rises to 134,026.

Remaining (largest first): MissionObjects.obj is 0x100 short and Sides/Mission 0x50/0xb0 long --
the TVector<void *> members above; Platforms/RandomUnits 0xa0/0xb0 short; `??_E`/adjustor thunks
still mostly at the end of the objects; MissionObjects' .rdata order (vftables and `__real`s follow
our emission order; the 2^32 constants of RandomizeWithDistance sit right after the Save block
strings in the original), which also puts Sides' plain .rdata 8 bytes late.

### Cases for the shared emission model (moved to docs/cl-emission-order.md, "SimData findings")
1. `??_E`/implicit members of PCH classes are not simply "end of TU": with large TU functions
   they come out between functions (scratch: `A() ~A f big1..3 ??3 B() ~B f big4 ??_I big5 big6
   ??_EB C() ...`), and any PCH inline function defined before the class definitions (windows.h,
   math.h, `<map>`, Kernel.h) pushes them to the end again.
2. Explicit dllexport instantiation in a /Yu TU: only members not generated by the /Yc compile.
3. Inline functions defined in the TU after the PCH are emitted at their definition and do not
   defer their users (`clemit.py explain` reproduces MissionObjects' head in place).

## Third pass (2026-10-28): ICF survivors and object contents (residue unchanged, 125,269)

New tools:
* `simdata_icf.py [--refresh] [--all] [--set/--add/--drop/--dead NAME] [--void OBJ] [--orig-keys]`:
  the linkicf model of our link (reproduces every survivor of the real link; static functions
  such as `Ini()` are kept per object; `.text` and `.text$x` buckets as in icfcheck.py), with the
  object the original keeps for each fold group (WANT, from the original export table and the
  sh3match bindings). `--void OBJ` simulates OBJ's `TVector<T *>` members being `TVector<void *>`'s,
  `--orig-keys` gives every DIFF function the original's (size, relocation count).
* `simdata_extra.py [TU ...]`: per object, the code our link places there that the original
  object does not have, and the reverse (DIFF bindings are paired by size).
* `simdata_variant_icf.py VARIANTS.py [toggle ...]`: relinks every combination of source toggles
  (edits applied in place and restored) and prints residue, per-object size errors and the
  wrong ICF survivors. `simdata_variants_struct.py` holds the five toggles below.

### What the original objects contain (evidence) and what it does to the residue

| toggle (simdata_variants_struct.py) | evidence | effect on our objects | residue alone |
|---|---|---|---|
| `void`: CEvent's two vectors and CWaypointList::m_waypoints are `TVector<void *>` (DLL view) | the exported TVector<void *> ctor/dtor/[]/erase/clear/resize are in MissionObjects' range (0x10002240..) and push_back/insert at 0x10004260; ctor/dtor/[]/erase/clear are never called (always inlined), so MissionObjects.obj must *define* those exact names (link keeps the first definition; a dead typed copy cannot survive ICF) | MissionObjects emits the TVector<void *> block exactly where the original has it (after ??_ECTrigClassDestroyed, push_back/insert after ~CEvent); Sides loses the 0x110 bytes it held | 131,908 |
| `rand`: Random01/RandomTimes defined between CMapZone::Save and CWaypoint::Load | original .rdata has 2^-32/2^32 right after CMapZone::Save's strings (0x1001a188) | constants land at 0x1001a188 | 132,499 |
| `meo`: CMissEngineObj's inline ctor/dtor visible only in RandomUnits.cpp/Units.cpp | ctor/dtor/??_E at 0x10010360.. (RandomUnits); never called, so no earlier object defined them | -0x80 MissionObjects, +0x80 RandomUnits (RandomUnits -0x30 left) | 134,011 |
| `ordpos`: `COrdnanceUnit(COrdnanceUnit *) : CMapPos(o)` | the other copy ctors use the pointer ctor; `CMapPos(*o)` makes OrdnanceUnit emit the implicit CTypeID/CEarthCoords/CMapPos copy ctors (inlined, but defined), extra ICF nodes | OrdnanceUnit stops emitting them | 132,410 |
| `cwp`: COrdnanceUnit::CopyWPFromUnit defined in Units.cpp | the surviving copy is in Units (0x10017f40) | survivor fixed independently of the sort | 132,754 |
| all five | | MissionObjects -0xd0 (was -0x100), sh3match MissionObjects 184/189 (+1), no other change; check_imports 477/477, 5/5 | 133,724 |

No subset of the five lowers the byte count (all 32 combinations measured, best `void+cwp`
130,886), so none is applied; the tree is unchanged and `RESIDUE` stays 125,269.

Why correct changes raise the count: the residue is dominated by the cumulative code drift at
the object boundaries (every object after the first size error is shifted, and with it every
.rdata/.data reference). The baseline is lucky: MissionObjects -0x100, Sides +0x50 and Mission
+0xb0 cancel, so UnitNames/OrdnanceUnit/Platforms start at (or 0x10 from) their original
addresses. Each toggle removes one error and so exposes the others:

* **Sides -0xc0** (with the TVector block in MissionObjects): CDefaultSideList::Load is 0x2b0 in the
  original because `TVector<long>::resize` is inlined into both `m_dates.push_back`s, while
  `TVector<void *>::resize` (m_entries) is called. cl 13.10 never inlines resize<long> here:
  checked with /Ob2, /Ox, /G5-/G7, /Gr, inline_depth/inline_recursion pragmas, `template class
  TVector<long>` in the PCH, and a one-push variant; `__forceinline` on resize+push_back inlines
  all three (also the void * one). Unresolved; probably a different TVector.h/Sides.cpp form.
* **Mission +0x30** (CMission(CMission *) 0xf80 vs 0xf50, DIFF), **Platforms -0xa0/-0x30**
  (CPlatform::Load DIFF, IsLandType COMDAT), **RandomUnits -0x30** (CRandomUnitGroup copy ctor
  DIFF), **SimData ±0x10** (MinutesBetweenDates DIFF): function-level codegen residue.
* **ICF survivors** of the groups that hold two *live* copies are decided by link's unstable qsort
  over all ~1100 code COMDATs (link710-icf.md): CTypeID/CEarthCoords/CMapPos(pointer ctor, in
  MissionObjects) vs the exported implicit copy ctors (StdAfx), and the resize group. Every source
  change reshuffles them (see the ICF column of `simdata_variant_icf.py`); with `void+meo+ordpos+cwp`
  one or two of these groups still pick StdAfx's copy (MissionObjects -0x30/-0x40, StdAfx +).
  `--orig-keys` (original sizes for the DIFF functions) does not fix them either: the original's
  node set differs in more than the DIFF functions (e.g. Sides' resize<long>), so these are not
  decidable from the image.
* The 68th import (`basic_string::c_str`, from UnitNames' `logic_error::what`): the original
  `what` (0x1000b8c0) is the last function of Mission.obj with c_str inlined; ??_G/??1 of the
  exception classes are UnitNames'. What made Mission.obj define `what` without defining them is
  not known.

Base-state ICF (simdata_icf.py): only two groups have the wrong survivor object --
`TVector<void *>::resize` and `::size` survive in Sides (want MissionObjects / StdAfx) -- both
because MissionObjects.obj does not define the TVector<void *> members (the `void` toggle).

Shared-header regression (2026-10-28): a later Kernel.h edit (client view of `Transform3D`:
in-class `__declspec(noinline)` ctor body, for sh3.exe) raised this link to 132,820 with the
SimData sources unchanged. Bisected in a scratch copy of the tree (MissionObjects' emission order
compared with the old and new Kernel.h, then each hunk on its own): the Transform3D body alone
moves `??_ECEarthCoords`, `??_ECMapPos`, `??_ECMissEngineObj`, ... (the second-pass rule: a PCH
inline defined ahead of SimData.h's classes); the sPoint and sSectorAlignedBox hunks change
nothing. Fix: Kernel.h keeps the body for every client except when
`KERNEL_NO_CLIENT_INLINE_BODIES` is defined, and SimData's StdAfx.h defines it (SimData never
constructs a Transform3D). Back to 125,269; check_imports 477/477, 5/5.

## Fourth pass (2026-10-29): `<map>` outside the PCH, placeholders, ICF fit (125,269 -> 103,104)

Residue by class (`build/sd_agent/regions.py`-style split by original address range; "code" is
the object's .text range, its bytes are mostly references shifted by the drift):

| class | before (125,269) | after (103,104) | what was done |
|---|---|---|---|
| export directory (`.edata`, 0x1001d060..) | 28,283 | 1,199 | the 68th import (`basic_string::c_str`, 4 IAT + 4 INT + 0x58 name bytes) shifted the whole export directory by 0x60. **`<map>` out of the PCH** (UnitNames.cpp/Mission.cpp include it, `TNamesMap` defined there): `logic_error::what` is then UnitNames.obj's first function (0x1000b8c0, TU_MAP boundary moved) with `c_str` inlined, Import0 = 67 |
| IAT, imports, CRT/loadcfg .rdata | 2,473 | 359 | same, plus `g_afZoneDepthDefaults[2]` = {1000, -1000} (MissionObjects.cpp): the 8 unreferenced bytes at 0x1001a128 ahead of "Height" (load config back at 0x1001c440) |
| headers (Rich, PE offset, section sizes) | 95 | 8 | **Placeholder.cpp** compiled three times: the Rich header's 18 C++ objects; link's reserved Rich slots and e_lfanew (0xe0) come out right with them (with 67 imports and 15 objects e_lfanew was 0xf0). 8 bytes left: .text/.reloc VirtualSize |
| object code ranges (drift + in-object order) | 87,575 | 93,567 | the five third-pass toggles (`void`, `rand`, `meo`, `ordpos`, `cwp`) applied, then the ICF fit below: MissionObjects.obj and StdAfx.obj now have the original size and MissionObjects/Sides start at their addresses. The code bytes rose because the baseline's lucky cancellation (MissionObjects -0x100 + Sides +0x50 + Mission +0xb0) is gone: Mission..Platforms now start 0x80-0xc0 early (Sides' resize codegen), RandomUnits.. 0x120-0x160 |
| own .rdata/.data per object | 2,498 | 3,480 | moves with the drift (vftables hold code addresses) |
| .reloc | 4,345 | 4,491 | content follows the code drift |

UnitNames.cpp is a test of the head-node rule (cl-emission-order.md): the original has the head
`_Buynode()` before the value one; with `<map>` in the PCH ours was after; with `<map>` in the TU
it is before, as the rule predicts. `<map>` cannot be put back after SimData.h in the PCH for the
same reason (the earlier `TNamesMap`-in-StdAfx.h layout).

**ICF fit (FITTED, Placeholder.cpp).** With the toggles the content of each object is right, but two
cross-object fold groups kept the wrong copy (link's qsort): `TVector<T *>::resize` (Platforms'
typed copy instead of MissionObjects' `TVector<void *>` one, 0x10002320) and `CMapPos(CMapPos *)`
vs the implicit copy ctor (StdAfx's instead of MissionObjects' 0x10001a50): MissionObjects -0xb0,
StdAfx +0x40. `tools/sd_icfplace.py BUILD [--must TEXT]` (greedy search over dead-node keys at
the object boundaries, scored with the original-image want of `icf_want_from_image.py simdata`,
cross-object groups weighted) found: Placeholder1.obj before MissionObjects.obj with a dead
(1 relocation, 19 bytes) node and Placeholder2.obj before OrdnanceUnit.obj with a dead
(3 relocations, 82 bytes) node (naked functions with REL32 self calls: no .reloc change);
Placeholder3.obj (empty) last. Result: both groups right, `icf_want_from_image.py simdata`
6 wrong (was 9), all inside one object (`??1CTrigTime`/`??1CTrigger`, CLand/CSea Save/Load,
`??4` CObjDestroyClass/CTrigUnitDestroyed, `Ini@OrdnanceUnit`), 2 order errors in StdAfx's `??4`
block. No single or greedy second/third node satisfies more. **Refit after any change of the
COMDAT set** (`sd_icfplace.py` on a private relink, `--must 'resize@?$TVector@PAX' --must
'??0CMapPos@@QAE@PAV0'`).

`simdata_icf.py` takes the object order from link.rsp (so the Placeholder objects are modelled)
and `SIMDATA_BUILD` selects a private relink directory; `simdata_objsize.py` has UnitNames
starting at 0x1000b8c0.

Object sizes now (`simdata_objsize.py`): MissionObjects 0, **Sides -0xc0**, Equipment 0,
**Mission +0x40**, UnitNames 0, OrdnanceUnit 0, **Platforms -0xa0**, **RandomUnits -0x30**,
UnitsRoster 0, **SimData -0x10**, StdAfx 0. Every remaining size error is function codegen:

* Sides -0xc0 and Platforms -0xd0: the original inlines the *typed* `TVector<T>::resize` into
  `push_back` (CDefaultSideList::Load's two `m_dates`, CPlatform::Load's `m_equipment`/`m_sensors`)
  and calls the exported `TVector<void *>::resize` (`m_entries`, `m_loadouts`). cl 13.10 here never
  inlines resize (also tried this pass: resize defined out of class, non-inline -- no change; the
  earlier flag/pragma list is in the third pass). Whatever makes the original inline it is the
  largest single residue cause left (everything after 0x10005130 is shifted).
* Mission +0x40 (CMission(CMission *) +0x30), RandomUnits -0x30 (CRandomUnitGroup::Load),
  SimData -0x10 (MinutesBetweenDates), Platforms +0x30 (LoadPlatforms, IsLandType): register
  allocation DIFFs.

Tried and not kept: the toggle subsets that cancel errors by luck (`void+ordpos` alone gave
97,381 before the ICF fit, with Sides -0xc0 cancelled by Mission +0xb0 of a wrong ICF survivor);
they are structurally wrong and break as soon as one of the errors is fixed.

Remaining, largest first: the code drift behind the size errors above; the in-object order
(`??_E`/adjustor thunks of the PCH classes at the end of MissionObjects.obj, Mission.obj's
`IsOrdnanceType`/`_Min` and UnitNames' `_Max`/`_Rrotate`/`_Node`/`??_G` blocks generated early by
c1xx -- the memory-keyed IL slot of cl-emission-order.md, not derivable from the source); the six
in-object ICF groups.

## Fifth pass (2026-10-29): inlined TVector::resize in Sides and Platforms (103,104 -> 101,093)

**Inlining rule** (codegen-recipes.md #12, probes in `E:\SH3\build\probes\tvector\`): cl 13.10
inlines TVector::resize into an inlined push_back only at call sites parsed after the end of a
`for (init; cond; incr)` statement in the same function (while/do-while/partial `for`/loops of
inlined callees do not count; flags, PCH and the dllexport instantiation are irrelevant).

* **Sides.cpp, CDefaultSideList::Load** (0x10005130): the two date checks written out as `for`
  loops with a `found` flag (instead of calling SideChangedDate) and `push_back((int)e->m_nEndDate)`
  (an rvalue temporary: the original loads the value before the capacity check). 679 bytes,
  0 differences. Sides.obj now has the original size (was -0xc0); Equipment, Mission start at
  their addresses. `icf_want_from_image.py simdata`: unchanged (6 wrong, 2 order, all in-object),
  no refit needed. Residue 103,104 -> 101,097 (test RESIDUE updated).

* **Platforms.cpp, CPlatform::Load** (0x1000efb0): all three loops are `if (...) { int i = 1; do
  ... while }` in the original (`mov [esp+0x10], 1` after the `je`), and only the m_loadouts site
  calls resize, so some statement between the loadouts loop and the equipment loop ended a `for`.
  Which one is not known; an **inline pin** `for (int k = 0; k < 0; k++) ;` (emits no code) stands
  in for it. 1176 bytes; 11 byte differences left: the loadouts loop preheader has `mov [esp+0x10],1`
  and `lea edi,[ebx+0x44]` swapped (the same swap without the pin; not ordinal-sensitive: typedef
  pins 1..61 before the function, `int i`/`CLoadout *l` declaration placement tried). Platforms.obj
  goes -0xa0 -> +0x30 (the remaining LoadPlatforms/IsLandType register DIFFs); the residue only
  drops 4 bytes (the later objects now drift +0x30..+0x70 instead of -0x60..-0xa0), but it is the
  structural state. ICF audit unchanged. Residue 101,097 -> 101,093.

Object sizes after it: Sides 0, Mission +0x40, Platforms +0x30, RandomUnits -0x30, SimData -0x10,
Units -0x8e (alignment of the last object; unchanged).

## Sixth pass (2026-11-02): date helpers, loader loops, comparators (101,093 -> 100,391)

Experiments ran on a private copy of the tree behind a second junction `E:\ubi_projectx` (same
path length as `E:\ubi_projects`, so the `__FILE__` strings keep their size); scripts in
`E:\SH3\build\sd6\` (`var.py TU variants.py SYM ADDR ...` applies text variants and prints size
and an aligned (difflib) instruction diff per function via `fdiff.py`; `rl.py OUT [real]` relinks
and prints residue + `simdata_objsize.py`).

* **SimData.cpp date helpers (SimData -0x10 -> 0; 4 STUBs -> MATCH, 23/28 -> 27/28).** Two source
  facts: (1) SplitDateTime computes `hour = time / 100` *before* the SYSTEMTIME stores (the original
  schedules the time division ahead of the wYear/wMonth stores; that alone fixes every size);
  (2) the 64-bit arithmetic goes through `ULARGE_INTEGER` (unsigned): Add/Substract copy the
  FILETIME into `u.LowPart/u.HighPart`, `u.QuadPart += / -= (ULONGLONG)minutes * 600000000` and
  store back with `*(ULONGLONG *)&ft = u.QuadPart` (a signed `-=` becomes `+=` of -600000000;
  field-wise stores give the wrong store order); MinutesBetweenDates builds `u1`, `u2` the same way
  and divides `(u2.QuadPart - u1.QuadPart) / 10000000 / 60` -- unsigned, so the original calls
  `_aulldiv`, not `_alldiv` (visible from the call target). Residue 101,093 -> 100,770.
* **Loader loops: a pointer local to the vector.** The `lea reg,[this+off]` / `mov [esp+x],1` order
  in the preheader of an `if (exists) { int i = 1; do ... while }` loop (the CPlatform::Load swap of
  the fifth pass) comes from `TVector<void *> *v = &m_loadouts;` declared in the `if` block before
  `int i = 1` and `v->push_back((void *&)l)` -- the idiom CSea::Load already uses for m_airGroups.
  CPlatform::Load 0 differences now. Same in CRandomUnitGroup::Load (`v = (TVector<void *> *)&m_units`).
* **CRandomUnitGroup::Load (RandomUnits -0x30 -> 0).** The original inlines TVector::resize for
  m_instances but calls it for m_units, so the Platforms inline pin (`for (int k = 0; k < 0; k++) ;`)
  goes between the two loops (the `for` form of the m_units loop was tried: it reproduces the
  inlining but puts `i = 1` before the test, the original has it after the `je`). The original also
  calls `CRandomUnit::CRandomUnit()` out of line (cl inlines the 0x41-byte ctor at every site we
  tried: defined before or after Load, `new X`/`new X()`, inline-budget probes with dead inline
  calls -- none changed it): **FITTED** `__declspec(noinline)` on the ctor. 998 bytes, 0 differences.
* **The pin's real statement (task from the fifth pass).** cl removes every side-effect-free loop
  completely, e.g. `for (k = 0; k < m_loadouts.size(); k++) ;` or a loop whose body only reads
  elements -- a debug check whose body compiles to nothing in release would do it. No such loop
  is visible in the original code (nothing between the loops), so the statement cannot be
  recovered; the pin stays.
* **CPlatformsLibrary::LoadPlatforms (-0x10):** `m_sea.push_back(p)` (implicit `CPlatform *` ->
  `void *` temporary), not `push_back((void *&)p)`: the address-taken `p` was stored after every
  `new`; the temporary is stored once in the tail-merged push_back call. Matches (jump table aside).
* **IsLandType in ComparePlatforms / CompareRosters (Platforms -0x20):** the original inlines
  IsSubmarineType, IsSurfaceType *and* IsLandType there and calls IsAirType/IsOrdnanceType (no
  out-of-line IsLandType COMDAT anywhere in the image); cl inlines only the first two. Not an ordinal
  tie (flat 0..63 sweep); `__forceinline` in SimExternalData.h would do it (shared header, not
  done). **FITTED**: the test written out (`t1 >= 300 && t1 <= 306`) in both TUs. The functions
  are then 2 bytes long (cl tail-merges the two inlined strcmp exits into the second block, the
  original into the first), inside the alignment.
* Object sizes now: Mission +0x40, Units -0x8e (last object, unchanged), all others 0.
  `icf_want_from_image.py simdata`: unchanged (3 BAD in-object groups, 2 ORDER). Residue 100,770
  -> 100,391 (the drift after Mission is now a uniform +0x40).

Not solved (Mission +0x40 = CMission(CMission *) +0x30 and SaveLayer +0x10 after alignment):
* **CMission(CMission *)** (3964 vs 3908 bytes): from the second loop on (the loops whose push_back
  inlines resize) the original keeps the loop index in esi with home `[esp+0x10]` and the `new`
  temporary in `[esp+0x14]`, and increments `m_size` in memory (`inc dword ptr [ebp+off]`); ours
  keeps the index in memory (`[esp+0x14]`) and does `m_size++` through esi. Tried without any
  change of size: one shared index for all/some loops (several groupings), indices declared before
  the loops, `unsigned`/`long`/`register` indices, `++i`, braces, named element/new locals,
  `(TVector<void *> &)` + `(void *&)p` pushes, reversed compares; not ordinal-sensitive (flat
  0..63 typedef sweep in front of the function). Removing loops 3-9 changes loop 2's allocation,
  so it is a whole-function allocation effect.
* **SaveLayer** (2256 vs 2240): the original materialises 0 in ebx at the top (`xor ebx,ebx`,
  `push ebx` for every trailing 0 argument and for the `i = 0` stores); ours uses ebx for the
  macro's `n` and pushes immediates. Index/counter declaration variants (function-scope `i`/`n`,
  `int i = 0; for (; ...)`, `sec` moved) give identical code; not ordinal-sensitive.
* AddUnitsToGroupFromRandomEntry (-4, inside the alignment), the MissionObjects/StdAfx in-object
  order (`??_E`/`W7` adjustors and PCH inlines at the end; 12.5 KB of the residue in MissionObjects'
  range) and the 3 in-object ICF groups + 2 order errors: not attempted beyond the audit.

Note for experiments in Git Bash: an argument or environment value starting with `//` (a C++
comment used as a text anchor) is rewritten to `/` by MSYS unless `MSYS_NO_PATHCONV=1` is set.

## Seventh pass (2026-11-03): MissionObjects' ??_E / adjustor-thunk slots (100,391 -> 97,266)

**The rule** (cl-emission-order.md "??_E and adjustor thunks of PCH classes under /Yu", probes in
`E:\SH3\build\probes\thunks\`, tests `PchPump` in test_clemit.py): in a `/Yu` TU the vector
deleting dtors and the `this`-adjustor thunks of the PCH's dllexport classes come from a lazy
generator that walks the classes the TU needs in **SimData.h definition order**, one class per
IL-volume step. A class is emitted at its step only if a compiled function already referenced its
vftable; otherwise it goes to the end of the object. After the walk, at further steps, come the
`TVector<void *>` members (PCH explicit instantiation) and then the thunks. Neither TU order nor
flags decide it; `/Od` (no /Gy) puts everything at the end. This explains the original:
`??_ECEarthCoords` after DistanceTo, `??_ECTrigger`..`??_ECTrigClassDestroyed` each after its
class's IsType, `??_ECTrigTime` right after `??_ECTrigReach`, then the six TVector members and five
thunks before RandomizeWithDistance, and `??_ECTypeID/MapNote/MapZone/Waypoint/WaypointList/
Objective..` at the end (needed only after their step). Ours had the walk too slow: everything
after the source functions, which also deferred the whole CWaypointList block (it waits for the
TVector members).

**Applied (FITTED), MissionObjects.cpp:**
* `~CTrigTime`/`~CTrigTonnage` (folded with ~CTrigger, position otherwise free) moved right after
  CTrigReach's ??_E slot, so CTrigTime is needed when its step comes.
* Seven unused `static inline FittedVolumePinN()` functions (VP macros storing to an unused
  `g_afVolumePin`; they emit nothing) in front of the wanted slots: 100, 1548, 30, 40, 30, 60 and
  2400 statements, fitted one slot after the other with `build/sd6/grid2.py` (each swept until the
  ??_E lands after its class's IsType). The original must have had more IL volume there (unknown
  what). Result: `build/sd6/moscore.py` (inversions of our order against the original addresses)
  2665 -> 578; MissionObjects.obj's order matches from the Save block through the CWaypointList
  block, whose functions are now compiled in place.
* **ICF refit** (sd_icfplace.py `--must 'resize@?$TVector@PAX' --must '??0CMapPos@@QAE@PAV0'`,
  score 244/248): Placeholder1 key (1, 64) before MissionObjects, Placeholder2 key (2, 52) now
  *before Platforms* (layouts/simdata.py), Placeholder3 empty, last. Both targets right, every
  object keeps its original size (FITTED). `icf_want_from_image.py simdata`: 4 BAD, all in-object
  (`??1CTypeID` group: survivor ~CTypeID instead of ~CWaypoint's; `??_ECTrigTime`/`Tonnage`;
  `??4CTrigUnitDestroyed`; `??4CSea`), 1 ORDER -- before: 3 BAD + 2 ORDER with a different set
  (~CTrigTime and ??4CObjDestroyClass are right now). Rejected: a third node that also fixes the
  ~CTypeID group ((1, 6) before StdAfx: 95,292) and a three-node set with a `??1CWaypoint` must
  (102,302): both change object sizes (cross-object groups flip; MissionObjects -0x20 / +0x10),
  against the fit-scoring rule.

Residue 100,391 -> 97,266; MissionObjects' range 12,532 -> 10,079 differing bytes. Left in
MissionObjects: the ~CTypeID ICF group (a 0x10 shift from 0x100017e0 to 0x10002940); the thunk
order inside the block (ours by name: ClassDestroyed, TrigObjective, Reach, UnitDestroyed,
Trigger; original Reach, TrigObjective, UnitDestroyed, Trigger, ClassDestroyed); the
CTrigTime/Tonnage thunk (ours after CTrigTime's copy ctor, original after CTrigTonnage::IsType);
the end group (ours has `??_ECEvent` inside it and Waypoint/WaypointList after the Objective
family; original TypeID, MapNote, MapZone, Waypoint, WaypointList, Objective..); `~CObjective`
(original at 0x10004160 among the end-group ??_E) and the three CObjDestroyClass ctors (ours
deferred to the end, original in place). **Any edit of MissionObjects.cpp before
RandomizeWithDistance, of SimData.h or of the PCH moves the steps: re-run grid2.py, then refit
the ICF nodes.**

Experiment scripts (`E:\SH3\build\sd6\`): `mv.py` + `moscore.py` (variant -> order score),
`grid2.py ANCHORS SPEC..` (pins in front of anchors; prints each ??_E slot and whether it follows
its IsType), `pinapply.py`/`pinmacro.py`/`mkfinal.py` (write the fitted TU), `mkph.py` (Placeholder
keys and positions in the private tree), `rdiff.py` (differing bytes per object range); the rule's
probes in `build/probes/thunks/`. The junction `E:\ubi_projectx` was removed after the pass
(`mktree.py` recreates it).

**Mission.obj +0x40 (time-boxed, not solved).** New variants, none with an effect (or worse):
CMission(CMission *) -- a `TVector<T *> *src = &o->m_x` local, a `TVector<T *> &dst = m_x` local,
the size copied to a local (`int cnt`), top-tested goto loops (codegen-recipes #6: resize is no
longer inlined, 3216 bytes), the six copy loops through an inline template helper
`CopyNew(dst, src)` (not inlined). SaveLayer -- a zero local passed as every trailing comment
argument (`const char *nc = 0`, `char *nc = NULL`: identical code), `char sec[512] = ""` at the
top (worse). The original's `xor ebx,ebx` / `push ebx` for the trailing zeros and the case-1 vs
case-2 n/i register choice stay open.

## Eighth pass (2026-11-03): volume pins generated; SimData.h class order (97,266 -> 87,268)

**Volume pins out of readable source** (decomp-guide.md "Volume pins", provisional policy).
MissionObjects.cpp now has only `#include "MissionObjects_pins.inc"` and one-line
`FITTED_VOLUME_PIN(k)` markers; the .inc (g_afVolumePin, the VP macros, one
`FITTED_VOLUME_PIN_k` body per slot) is generated by `re/tools/sd_volpins.py gen` from its PINS
table (slot, statements). `check` verifies the file, `fit K N..` sweeps a slot in a private tree
(`E:\SH3\build\vp`, same path length as `E:\ubi_projects`; removed afterwards), `score OBJ`
is the old moscore (target `re/tools/sd_mo_target.json`). The #include itself adds a little IL
volume: slot 1 moved from 1548 to 1545 (window 1544..1547) to keep MissionObjects.obj identical;
all its sections except `.drectve`/`.debug$S` (the /Fo path) and the whole DLL were byte-identical
to the inline-pin build. Tests: `test_volume_pins_generated`, `test_volume_pins_order`
(inversions <= MO_INVERSIONS), `test_volume_pins_range` (MissionObjects' range residue <=
MO_RANGE_RESIDUE) in test_relink_simdata.py.

**SimData.h class order (the ??_E walk).** The end group of MissionObjects.obj (classes the
walk passed before their vftable was referenced) comes out in SimData.h definition order
(measured: moving CWaypoint moves its ??_E inside the group). The original's group is TypeID,
MapNote, MapZone, Waypoint, WaypointList, Objective, ObjDestroyClass, ObjReach, ObjTonnage, with
??_ECEvent last after all functions; ours had Event after TypeID and WaypointList, Waypoint after
the Objective family. SimData.h now defines CWaypoint and CWaypointList right after CMapZone and
the CEvent family after the CTrig family (comments at both places). With CEvent no longer in front
of the Trigger steps, pin 1 shrinks from 1545 to 1376 statements (window 1374..1378+); the other
pins are unchanged. MissionObjects order: 578 -> 561 inversions; ??_ECEvent now follows the
Objective family in the group (the original has it last), ~CEvent is still compiled before the
group (the original's is in the deferred tail after CEvent(CEvent *): moving it to the end of
the file or making it inline changes nothing; a `TVector<CTrigger *> m_triggers` in the export
view would defer it but emits TVector<CTrigger *> members: rejected).

**ICF refit** (sd_icfplace.py with the seventh pass's two `--must`, model score 245/248):
Placeholder1 key **(1, 16) before Equipment** (was (1, 64) before MissionObjects), Placeholder2
key **(3, 106) before Platforms** (was (2, 52)), Placeholder3 empty. Every object starts at its
original address (Sides 0x10004c30 etc.; FITTED rule kept). `icf_want_from_image.py simdata`:
2 BAD (`??_ECMapPos` group, `??1length_error@std` in UnitNames), 0 ORDER (was 4 BAD + 1 ORDER;
the ~CTypeID, ??_ECTrigTime/Tonnage, ??4CTrigUnitDestroyed and ??4CSea groups are right now).

Residue 97,266 -> 87,268. Per range (rdiff): MissionObjects 10,079 -> 6,126, Sides 1,591,
Equipment 2,385 -> 2,384, Mission 19,784 -> 14,036, rest 53,888 -> 53,944. header_guard: see
ENGINE_HEADERS.md (SimData.h, eighth pass).

**Mission.obj +0x40 (time-boxed, not solved; new ideas only).** CMission(CMission *): the
original keeps the loop counter of loops 3..6 (those with inlined resize) in esi (home
[esp+0x10], the new-temp at [esp+0x14]); ours spills it ([esp+0x14]) and uses esi for the
size increment (`mov esi,[size]; inc; mov`) where the original has `inc dword ptr [size]`. No
effect: 0..63 typedefs after `#include "StdAfx.h"` (not an ordinal tie: one result for all 64),
named `T *p = new T(..)` locals, `++i`, `register`, `long`; worse: one shared `int i` (all loops
or from loop 3), reversed compares, `unsigned`. SaveLayer: the original's `xor ebx,ebx` before the
first call is a zero-valued variable living in ebx (cl then turns `push 0` into `push ebx`, and
case 3's loop starts from it: `cmp [esi+0x27c4],ebx; mov [esp+0x10],ebx`). Declaring `int i = 0;`
at the top and writing case 3's loop as `for (; i < m_typeIDs27cc.size(); i++)` produces the
`xor ebx,ebx` but only just before the switch (cl sinks it): SaveLayer 2256 -> 2224 bytes
(orig 2240), idiff 380 -> 356, but whole-image residue worse while CMission stays +0x30
(not applied). Variant scripts: `E:\SH3\build\sd7\mkm.py`, `mks.py`, `mvar.py`.

Experiment scripts (`E:\SH3\build\sd7\`): `hrun.py HDRSCRIPT OUT [INC] [NAME=FILE]` (private tree +
header edit + full relink with `lay.py`/`lay2.py`, residue, rdiff, inversions), `hfit.py` (pin
sweep under a header edit), `hshow.py`, `h1..h6.py` (header permutations), `mkhdr.py` (the applied
SimData.h), `mkph2.py` (Placeholder.cpp keys), `var.py` (MissionObjects variants).

## Ninth pass (2026-11-03): implicit ~CObjTonnage, ICF, ~CEvent, residue classification (87,268 -> 86,990)

**Implicit ~CObjTonnage (structural, applied).** The original's copy of the CObjective/CObjTonnage
destructor at 0x10004160 sits between ??_ECObjReach and ??_ECObjTonnage. That is where c1xx puts an
*implicit* destructor: it is generated on demand right before the ??_E that needs it (MissionObjects
had an empty `CObjTonnage::~CObjTonnage() {}` in the source, compiled in place). SimData.h's DLL view
now has no user-declared `~CObjTonnage` (`#ifndef SIMDATA_EXPORTS`; client view unchanged, the export
`??1CObjTonnage@@UAE@XZ` is still there, export list identical) and MissionObjects.cpp no longer
defines it. Our ~CObjTonnage now lands at the original's slot, ~CObjective folds into it (the
CObjective/CObjTonnage group is decided and right), and **the ??_ECEarthCoords/??_ECMapPos ICF group
flips to the original's survivor (??_ECEarthCoords at 0x10001990)** with every other group keeping
its survivor (checked group by group against the previous build): one COMDAT fewer changes the qsort
permutation exactly as the original's COMDAT set does. No Placeholder refit needed. The header edit
moves the PCH's IL volume: pin 1 refitted 1376 -> 1380 (window 1379..1383). `sd_mo_target.json`
corrected: ~CObjTonnage is 0x10004160 (was the sh3match guess 0x10001ad0), ~CObjective's own
position is unknown (folded) and was dropped. MissionObjects range 6,126 -> 5,887; inversions (new
target) 457 -> 435 (`MO_INVERSIONS`; the old target gave 561 -> 585). header_guard: no regressions
(ENGINE_HEADERS.md).

The same pattern (an empty destructor right before its class's ??_E in the original, ours compiled
elsewhere) exists for CSubmarine, CAir, COrdnance (Platforms), CMEditorParams (Mission),
CRandomUnitGroupInst and CMissEngineObj (RandomUnits); ~CTrigTime/~CTrigTonnage (folded with
~CTrigger; seventh pass) fit it too. Tried for the first five at once (`build/sd9/h_impl.py`,
`mkimpl.py`): each implicit dtor lands right before its ??_E as predicted, but the COMDAT set change
flips 8 ICF groups (cross-object ones included: MissionObjects -0xe0) and the ??_E slots of
Platforms/RandomUnits are themselves off (their /Yu pump has no pins), so 87,002 -> 130,094 before any
refit. Not applied; it belongs with a Platforms/RandomUnits pump fit plus a Placeholder refit.

**ICF (task: 2 wrong groups).** `??_ECMapPos`: fixed structurally (above). `~length_error`
(UnitNames: ~logic_error, ~length_error, ~out_of_range, all implicit std dtors; original survivor
~out_of_range at 0x1000c380, its own slot after `_Tree::erase`; ours ~length_error at its throw-info
slot): no structural cause found (the three are generated on demand by the library code, their
slots are right). Fit under the fit-scoring rule (`build/sd9/icffit.py`: every model group keeps its
current survivor, the target gets the original's): **none found**. One added node (every
boundary, keys up to 3 relocations), one Placeholder node moved or re-keyed: the best get the target
right but flip one more group, always the cross-object `CEarthCoords(CEarthCoords *)` vs StdAfx's
implicit copy ctor (e.g. (2, 46..55) before RandomUnits); a second added node on top of the best
(greedy) restores it nowhere. Left wrong (in-object, ~0x10 of order in UnitNames). `icf_want_from_image.py
simdata`: 1 BAD (this group), 9 undecided, 0 ORDER (was 2 BAD, 10 undecided).

**??_ECEvent / ~CEvent (PCH pump).** `clemit explain --pch StdAfx.h --image`: ??_ECEvent is generated
in the end group in the right place (after ??_ECObjTonnage, SimData.h order of the eighth pass), but
it waits for ~CEvent (it calls it). In the original ~CEvent is in the *second* end sweep (between
CEvent(CEvent *) and AddTriggerName, deferral order = source order) and ??_ECEvent therefore after
every sweep-2 function (last, followed only by its W7 thunk at 0x10004c20). So the pump is right; the
open item is what defers ~CEvent: a reference that is only compiled in sweep 1 after its slot
(push_back, insert or the Obj thunks), with identical code (frees m_szName, calls
ClearTriggersNamesList, inlined TVector dtors, ~CMissObjID call). Tried (`build/sd9/var9.py`):
`inline`, at the end of the file, before CEvent(CEvent *): ~CEvent stays the last in-place source
function; typed `TVector<char *> m_triggerNames` in the DLL view defers every CEvent function (the
original has them in place) and `TVector<CTrigger *> m_triggers` does not defer ~CEvent; ~CEvent
defined before ClearTriggersNamesList (calls a later function): ??_ECEvent + W7 thunk end the object
as in the original, but ~CEvent lands in sweep 1 after the Obj thunks: 87,002 -> 89,895. Open.

**Residue classification (`build/sd9/classify.py DLL MAP`).** Per object code range: `raw` = bytes
differing at the same address; `shift` = bytes that disappear when the object is compared at its
start drift (Mission.obj is 0x40 too long, every later object starts +0x40 and has the original
size); the rest split by original function: `order` (function not at its original offset inside the
object), `diff` (at its offset, sh3match DIFF), `reloc` (at its offset, MATCH: relocation targets
moved), `gap` (bytes outside annotated functions: padding, unannotated generated code):

| object | raw | shift (+0x40) | order | diff | reloc | gap | aligned DIFF fns | aligned MATCH fns |
|---|---|---|---|---|---|---|---|---|
| UnitNames | 5,395 | 1,123 | 3,711 | 0 | 28 | 533 | 0 | 99 |
| OrdnanceUnit | 1,790 | 593 | 1,114 | 0 | 17 | 66 | 0 | 66 |
| Platforms | 9,655 | -11 | 9,228 | 0 | 0 | 438 | 338 (ComparePlatforms) | 327 |
| RandomUnits | 6,303 | 1,133 | 4,903 | 0 | 35 | 232 | 39 (CRandomUnitGroup::Load) | 242 |
| UnitsRoster | 8,407 | 1,234 | 6,883 | 0 | 36 | 254 | 338 (CompareRosters) | 140 |
| SimData | 3,427 | 725 | 2,275 | 0 | 19 | 408 | 37 (CSimData()) | 79 |
| StdAfx | 11,497 | 73 | 9,222 | 11 | 0 | 2,191 | 305 (4 fns) | 318 |
| Units | 7,470 | 1,974 | 5,006 | 0 | 115 | 375 | 176 (ComputeCenterPoint) | 247 |
| **total** | **53,944** | **6,844** | **42,342** | **11** | **250** | **4,497** | **1,233** | **1,518** |

("aligned" = each original function compared with our copy wherever it is: what would remain with
the shift and the order right.) So of the 53,944 bytes after Mission.obj only **6,844 are Mission's
+0x40 alone**: fixing Mission would leave ~47,100, because the in-object order differs in every
object (`simdata_order.py runs`: 16 runs in Platforms/RandomUnits alone). The order part (~46,800
with the gaps) is the dominant cause; codegen DIFFs are ~1.2 KB (the two qsort comparators, 20
instructions each; ComputeCenterPoint 480 vs 496 bytes; CSimData() 5 instructions; StdAfx's 4) and
relocation targets ~1.5 KB. ICF accounts for one group here (the ~length_error survivor, UnitNames).
Cause of the order (example Platforms): the ctors wait for the TVector<void *> explicit-instantiation
members, which the /Yu pump only emits after all GetTypeID/IsType of the TU; in the original they
come before CPlatform() (in place), i.e. the original's steps run much earlier -- the MissionObjects
situation (seventh pass): volume pins per object, plus the implicit dtors above. Not cheap: every
object needs its own slot fit and every COMDAT change an ICF refit.

Mission.obj's +0x40: parked (no new idea).

Experiment scripts (`E:\SH3\build\sd9\`): `icffit.py BUILD [--targets RE] [--mode add|move|both]
[--cur LABEL:N:SIZE ..] [--show]` (fit-scoring-rule search), `hrun.py`/`lay9.py` (private-tree relink
with a header edit, current layout), `hfit9.py` (pin sweep under a header edit, `MOCPP` for a
MissionObjects variant), `var9.py` (MissionObjects variants, tail order), `classify.py`, `fdiff9.py`.

## Tenth pass (2026-11-03): flaky relink test fixed; implicit dtors refuted; Mission pins

**Flaky test_relink_simdata: cause and fix.** Reproduced with 4 tests + 2-3 parallel relinks per
round: about 1 build in 30 came out with 99,487 differing bytes (test_residue_bound and
test_volume_pins_range fail, test_volume_pins_order passes). The bad builds have a .pch 0x10000
larger (6,619,136 vs 6,553,600 bytes) and a different adjustor-thunk order in StdAfx.obj (first
W7 thunk `??_ECTrigClassDestroyed` instead of `??_ECEventMessage`), hence Mission.obj too. Cause:
**the length of cl's TMP**. sh3match.make_workdir named it `E:\SH3\build\tmp\cl.<pid>.<random>`,
and c1xx's heap layout (one more 64 KB PCH block) follows the TMP string's length: lengths 22..32
give one thunk order, 33..48 ours, 49..60 a third (probe `build/sd10/probe4.py`, `probe10.py`:
bands repeat; the thunks rotate by family, the order inside a family is always by name). A
3-digit pid (seen: 284, 428) made TMP 32 characters. Not the cause: the environment block size
(fixed-environment probe: no effect for 700..1250 characters), concurrency or memory load.
*Correction (2026-11-03, later):* the original note also said "/Fo,/Fp path lengths (1..59 no
effect), the source tree path". What was actually measured: `probe2.py` varied the /Fo,/Fp
directory name 1..59 characters at ONE TMP length (41, inside band 33..48), each in a fresh
directory; and the source-tree/output-dir probe (`probe9.py`) compiled N times into the SAME
output directory. The latter is confounded: **/Yc over an existing .pch is history-dependent** --
cl reuses the file (it stays 6,619,136 bytes) and the object keeps the stale .pch's thunk order
whatever the TMP now is (measured: a .pch made at TMP 26 or 52, then a /Yc compile at TMP 34 into
the same /Fp, gives the 26/52 order; from a fresh /Fp, 34 gives ours and a 6,553,600-byte .pch),
so its repeats only showed the first compile's band. Re-measured from fresh directories: the
band edges do not move with the /Fp path length (TMP 32/33/48/49 with /Fp 44 and 103 characters:
32 and 49 bad, 33 and 48 ours, at both lengths). The source-tree path was not re-measured. Since
then every /Yc compile deletes its exact /Fp target first (`cltmp.drop_stale_pch`, called by
`cltmp.run`; `tests/test_cl_tmp_determinism.py` test_stale_pch). Fix: `make_workdir` prints the pid as
exactly 5 digits (`pid % 100000`), so TMP has the length the usual 5-digit pid gave (every image's
build is unchanged in the common case and no longer depends on the pid). Verified: forced pids 7,
428, 123456 all give 86,990; 40 snapshot relinks + 30 tests in concurrent rounds: all 86,990, all
pass (before: 2 of 36 and 3 of 48 failed). The test is now also fully private: it compiles from a
per-process snapshot of the sources (`tests/relinktmp.src_tree`: `E:\SH3\build\z?`, a root exactly
as long as `E:\ubi_projects`; the layout's `SIMDATA_SRC_ROOT` + POST rewrite the one `__FILE__`
string, SimExternalData.h's, back to `e:\ubi_projects`), so concurrent edits of the live tree
(e.g. SimData.h edited 10 s before its pins .inc is regenerated) cannot reach a running test; the
.pch, objects, cl's TMP and the link were already per-process. `sd_volpins` fits use the same
per-process snapshots (no more shared `E:\SH3\build\vp`).

**Implicit destructors for CSubmarine, CAir, COrdnance, CRandomUnitGroupInst, CMEditorParams,
CMissEngineObj: refuted, not applied.** The original's copies have the *user-declared* shape: an
empty user dtor resets the vptr to its own class's vftable (`mov [ecx], vftable; jmp ~CPlatform`
at 0x1000ec80/0x1000ed20/0x1000eec0, the vptr stores of ~CRandomUnitGroupInst at 0x10011410),
the implicit one does not (`jmp ~CPlatform` only), so the three Platforms dtors become one ICF
group the original does not have. Measured alone (DLL view without the declaration, definition
removed; `build/sd10/impl.py`), before any ICF refit: CSubmarine 102,302, CAir 102,226, COrdnance
102,453, CRandomUnitGroupInst 97,897, all four 96,441 (base 86,990; 7-10 BAD groups and 8-15
changed survivors each). No Placeholder refit can fix code bytes, so no refit was done.
CMEditorParams and CMissEngineObj have no polymorphic base: an implicit dtor would be non-virtual
(vtable slots shift, the export `??1X@@UAE@XZ` becomes `QAE`), and their originals have the
user-declared shape too (`mov [ecx], vftable; ret`). The ninth pass's CObjTonnage case stays
valid: its implicit dtor inlines ~CObjective, which stores CObjective's vftable, and that is what
0x10004160 shows. Also tried: the user-declared dtors defined `inline` in the .cpp (dllexport
inline: emitted in place, residue identical, 86,990). So `~X` right before `??_EX` in these
objects is a pump-slot question (the ??_E comes too late or too early), not a missing dtor.
SimData.h unchanged; header_guard baseline saved before, nothing to compare.

**Per-object volume pins (step 3): mechanism extended, no new pin applied.** `sd_volpins.py` now
has an `OBJECTS` table (TU, pins, fit key, target) with one generated `<TU>_pins.inc` per object
(`gen/check [OBJ]`, `fit [OBJ] K N.. [--cpp FILE]`, `score OBJFILE [OBJ]`); fits run in per-process
snapshots. MissionObjects is unchanged (7 pins, .inc byte-identical). Where pins could still help
(`build/sd10/eslots.py`: each original ??_E vs its predecessor): only **Mission.obj's Event family**
comes too late (all three ??_E after the source functions). Platforms, RandomUnits, UnitsRoster,
Sides, Equipment, OrdnanceUnit: their ??_E come too *early* (walked before the vftable was
referenced: CMEditorParams, CDefSideEntry, CEquipment, COrdnanceUnit) or follow ctors that are
deferred behind end-of-TU template instances (the ctor waits for `~TVector<T *>`; Platforms'
`CPlatform()`, `clemit explain`): pins only advance the walk, so they cannot fix those.
Mission: one pin in front of `CEventMessage::IsType` (`build/sd10/Mission_mk1.cpp`; the walk passes
the six CTrig classes inside it) puts ??_ECEventMessage/UpdObj/UpdInst each right after its IsType
for **1320..1322 statements** (1318 gets one, 1324+ none; three separate pins are not needed).
Relink before any ICF refit: 99,948 (1322) / 102,825 (1320, 1321) vs 86,990, Mission.obj 0x10 shorter
(Ordnance..RandomUnits start 0x10 earlier), 4-5 ICF survivors changed (~CWaypoint/~CTypeID,
CCargoList::Clear, ??4CSensorCfg, ??4CTrigReach/Tonnage). ICF refit under the fit-scoring rule: none
(`build/sd9/icffit.py` with those targets: best gets all 4 but changes 8 other groups;
`build/sd10/icfvs.py` against the base survivors, 1 node anywhere / 2 nodes: best 7 groups off, 0
fits). So the pin is **not applied** (spec kept as a comment in OBJECTS; no `Mission_pins.inc`, no
markers in Mission.cpp). Residue stays 86,990; no new drift tests (no new pins). Note for a later
pass: Mission.obj's +0x40 became +0x30 with the pin (the order changes the padding), so this pin
belongs with the Mission +0x40 work and a Placeholder re-design (e.g. a third node), not alone.

Scripts (`E:\SH3\build\sd10\`): `kb.py` (snapshot relink, keeps bad builds), `probe*.py` (TMP /
env / path probes of the flake), `cmpb.py` (object order/data diff of two builds), `impl.py OUT
[--inline] CLASS..` (implicit or inline dtors, relink, per-object residue, ICF survivors vs
`base_sv.json`), `oscore.py` (per-object inversions from the sh3match bindings), `eslots.py` (??_E
predecessors), `mshow.py` (order of a pin variant), `icfvs.py` (fit-scoring search against a base
build's survivors), `Mission_mk*.cpp` (marker variants).

## Eleventh pass (2026-11-03): TMP probe; late template instances (no change, 86,990)

**TMP length is not a fit parameter.** Every PCH-heavy image was relinked from the live tree with cl's
and link /LTCG's TMP at 26, 34 (reference) and 52 characters (`cltmp.make` length patched in-process;
probe script in the session scratchpad, outputs removed):

| image | TMP 26 | TMP 34 | TMP 52 |
|---|---|---|---|
| SimData | 99,487 | **86,990** | 99,487 |
| MessageNet | 7,463 | 7,463 | 7,463 (identical image) |
| Utils | 7,378 | 7,378 | 7,378 (identical image) |
| MissionEngine | 136 | 136 | 136 (identical image) |
| LipsSync | 13,264 | 13,264 | 13,264 (identical image) |
| SH3Sound | 49,729 | 49,729 | 49,729 (identical image) |
| EffectManagers | 16,436 | 16,436 | 16,436 (1 byte differs in every build: export-directory timestamp) |
| StateMachineCtl | 23,632 | 23,632 | 23,632 (identical image) |

Only SimData is TMP-sensitive, and the reference band is its best. Nothing adopted.

**Late template instances (Platforms, the order residue's model case): five probes, none applied.**
In the original Platforms.obj *nothing* is deferred: source order, with the ??_E of the seven
platform classes in a block after `CPlatformsLibrary::Save`. Ours defers every ctor, dtor and
accessor behind the end-of-TU `TVector<CEquipment *>`/`TVector<CSensorCfg *>`/`TVector<void *>` members
(`clemit explain`: CPlatform() waits for 3 ctors + 3 dtors). Probes (private snapshot, `E:\SH3\build\sd11\sdx.py
OUT [EDIT.py]`, `SDX_EXTRA="X.cpp=/flag"` for per-TU flags; Platforms inversions vs the original, base 264):
* `template class TVector<CEquipment *>; template class TVector<CSensorCfg *>;` in SimData.h (DLL view):
  the members stay in the end block, reordered; 264, 100,345.
* `extern template class TVector<...>` in Platforms.cpp: no effect at all (inline members are still
  instantiated); 86,990.
* `TVector<void *>` for m_equipment/m_sensors in the DLL view (like CWaypointList's m_waypoints), casts in
  Platforms.cpp: the void* members are just as late; 264, 97,004.
* `#pragma optimize("g", off)` after the includes: order unchanged, code worse; 151,971.
* **`/Og-` for Platforms.cpp alone**: almost source order (264 -> 169, CPlatform() right after Clear, the
  ??_E interleaved), but the code differs (aligned per-function bytes 327 -> 3,051): the original is /Og,
  so its in-place order needs another cause. 103,820.
* SimData.h class order Platform, Sea, Submarine, Air, Land, Ordnance, PlatformsLibrary (the order of the
  original's ??_E block; ours is alphabetical, i.e. Platform, Air, Land, Ordnance, PlatformsLibrary, Sea,
  Submarine): Platforms 264 -> 260, Mission 78 -> 51, StdAfx 734 -> 703, UnitsRoster 136 -> 130, but
  the PCH volume moves MissionObjects' pin slots (240 -> 245) and ICF: 101,274 before any refit. A possible
  part of a later header-order pass (with a pin refit and an ICF refit), not applied alone.
Open: what makes the original's typed-TVector members available before CPlatform() under /Og.

Mission.obj +0x40 with the Mission pin: no new idea this pass (the tenth pass's ICF search for the pin
found no fit under the fit-scoring rule, and +0x40 is codegen in CMission(CMission *)/SaveLayer).

## Twelfth pass (2026-11-03): Platforms-family class order + refits: NOT accepted (stays 86,990)

**Class order as a source fact.** In the original Platforms.obj, the seven platform classes' `??_E`
form one block in the order Platform, Sea, Submarine, Air, Land, Ordnance, PlatformsLibrary. These are
classes the `/Yu` pump emits after the source functions, in SimData.h definition order (cl-emission-order.md).
Ours is alphabetical (Platform, Air, Land, Ordnance, PlatformsLibrary, Sea, Submarine): 8 inversions
against that block. Moving CSea and CSubmarine after CPlatform, and COrdnance and CPlatformsLibrary
after CLand, gives 0. No other object's `??_E` order involves these classes, so the inversions there
are unchanged. Checked over all objects' original `??_E` sequences (sd10 `oscore` targets).
**Refit in a private snapshot** (`E:\SH3\build\ra\hfit2.py`, `sd_hdr_edit.py`; live tree untouched):
* MissionObjects volume pins: slot 0 100 -> **203** (window 202..204), slot 1 1380 -> **1279** (window
  1277..1281). Every other slot is unchanged. The MissionObjects signature is then identical to today's
  (inversions 435, every keyed `??_E` at its slot).
* Relink before the ICF refit: **101,271** (base 86,990). Per-object inversions improve: total 1,870
  -> 1,803 (Mission 78 -> 51, Platforms 264 -> 260, UnitsRoster 136 -> 130, StdAfx 734 -> 703;
  MissionObjects 240, Equipment 44 -> 45).
* `icf_want_from_image.py simdata --build`: 9 groups with a wrong survivor (base 1). They include the
  `??4CSea`/`??4CLand` group: StdAfx emits the implicit members in class definition order, so the order
  move changes the qsort.
* `sd_icfplace.py` (greedy, 3 rounds, up to 3 relocations, every object boundary, the old placeholders
  removed): best model score 64 of 68 after round 1 (`(1, 38)` before MissionObjects), no gain in
  rounds 2-3. No fit gets every decided group right, so the fit-scoring rule fails.
**Not applied:** the residue would only fall if the ICF groups came out right, and no refit does
that. SimData.h, the pins and the Placeholders stay as they were; residue 86,990. The Mission pin
(tenth pass) was not retried, since it needs a working ICF refit first. A later attempt needs a
non-greedy (2-3 node joint) placeholder search on this build, or the remaining header-order facts
(Equipment's `??_E` order is Equipment, SensorCfg, Loadout, CargoList, AirGroup, 8 inversions against the
alphabetical header) applied together, so that one refit covers all of them.

## Thirteenth pass (2026-11-03): Platforms + Equipment class order, joint placeholder search: NOT accepted. SimData PARKED at 86,990

* **Both ordering facts together.** CSea, CSubmarine after CPlatform; COrdnance, CPlatformsLibrary after
  CLand; CSensorCfg, CLoadout, CCargoList, CAirGroup after CEquipment. That is the original's `??_E`
  order in Equipment.obj: Equipment, SensorCfg, Loadout, CargoList, AirGroup. The `??_E` inversions
  against the original go Platforms 8 -> 0 and Equipment 8 -> 0, and no other object changes
  (Mission 0, OrdnanceUnit 0, RandomUnits 1, UnitsRoster 2, Sides 0, MissionObjects 55, StdAfx 5).
* **Pins refitted** (`E:\SH3\build\ra\hfit2.py` with HDR_EQUIP=1): slot 0 100 -> **121** (window
  120..122), slot 1 1380 -> **1361** (1360..1363), other slots unchanged. The MissionObjects signature
  is identical to today's (435 inversions, every keyed slot right).
* **Relink before the ICF refit** (`sd_hdr_edit2.py`): **102,165** bytes. Per-object inversions improve
  1,870 -> 1,784 (Mission 55, Platforms 249, UnitsRoster 135, Equipment 43, StdAfx 688).
  `icf_want_from_image`: 8 wrong survivors (base 1), 8 undecided, 1 out of order. The wrong ones include
  `??0CMapPos(const&)`, `~CTrigTime`, `??4CObjDestroyClass`, `??4CTrigTime`, `??4CSea` (StdAfx's
  implicit members follow the class order), `CUnitsRoster::Clear` and `TVector<sNameInfo*>::resize`.
* **Joint placeholder search** (`E:\SH3\build\ra\sdjoint.py`; the sd_icfplace model with the old
  placeholders removed; 13 object boundaries x 358 keys of 0..3 relocations; criterion: every one of
  the 24 decided groups right): base 15/24. Singles: best 20/24. **Pairs among the best 300 singles
  (44,850): best 22/24, no full fit.** Triples among the best 90 singles (117,480): best 18/24, no full
  fit.
* **Result:** no placeholder set restores every survivor, so the residue cannot fall below 86,990
  with this header order. Not applied; the live SimData.h, pins and Placeholders are unchanged.
  **SimData is parked** at 86,990. The ordering facts and the pin windows above are recorded for a
  future attempt that has another lever on the StdAfx implicit-member groups.

## Note: the PCH is sensitive to Kernel.h's layout (2026-11-04)

A full-suite run gave 99,487 (the old wrong-TMP band) instead of 86,990 while another agent had
a temporary Kernel.h client-view edit in place: with its macro off, the edit only shifted
declarations by a line, and that alone moved SimData to 99,487; reverting it restored 86,990. So
it was not a TMP leak. StdAfx.pch's c1xx heap layout (and with it the adjustor-thunk order band,
"Tenth pass") moves with the TMP length *and* with the size/line layout of headers in the PCH, so
even a line shift in Kernel.h can move it. Confirmed with one discovery-order run of all tests up
to test_relink_simdata in one process (258 tests OK). test_relink_simdata now also has
`test_cl_tmp`: every cl run of the build got a TMP of exactly cltmp.TMP_LEN characters from the
real cltmp.make (so a future band change can be told apart from a TMP leak).
