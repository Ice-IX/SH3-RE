# SimData.dll: translation-unit map

Image: `E:\SH3\GWX\SimData.dll` (== Steam), base 0x10000000, `.text` 0x10001000-0x10019a2a,
744 exports. sh3match image key `simdata`; annotations `// FUNCTION: SIMDATA 0x1000xxxx`.
Ghidra export: `re/analysis/SimData/`. Range tools: `python re/archive/tools/simdata_a_raw.py
{funcs|raw|tu|vtbl|build|cmp} ...` (SimData variants of the Mission tools).

## Build
* `build.json`: cl 13.10.3077 `/O2 /MD /W3`, `WIN32 NDEBUG _WINDOWS _USRDLL SIMDATA_EXPORTS`,
  `/I ../../../LIB/Include` (no `/GS`, no `/EHsc` so far; the DLL imports `__CxxFrameHandler`
  and std::string members, so some TU(s) in the upper half probably need `/EHsc` -- check per
  TU).  `__FILE__` of TVector.h in this DLL is `../../../LIB/Include\TVector.h` (uppercase):
  every TU includes `StdAfx.h`, which includes `"TVector.h"` through that `/I` before
  `SimData.h` (which would otherwise include it by its own lowercase path).
* `SIMDATA_EXPORTS` switches SimData.h to the exported (non-inline) class views.
* Outside the PCH (re/archive/docs/simdata.md, "TU split study"): every TU includes
  `../Kernel/EngOperators.h` (StdAfx.h defines `KERNEL_DEFER_OPERATORS`) and `SimExternalData.h`
  after StdAfx.h; SimExternalData.h holds, in the DLL view, StrDup and the inline ctors/dtors of
  CTypeID/CEarthCoords/CMapPos/CMissEngineObj. MissionObjects.cpp includes it after its Save block
  and defines the base-class inlines at their annotations itself; RandomUnits.cpp does the same for
  CMissEngineObj. Under /Yu, a PCH-defined inline defers every function that uses it to the end of
  the object; the original order needs these bodies outside the PCH.
* Sides.cpp/Equipment.cpp: the section name and the `char[256]` cfg file name are named constants
  (`s_szSideEntry`/`s_szDefSideFile`, `s_szCargoEntry`/`s_szCargoDefFile`): plain .rdata at the start
  of the object (0x1001a588/0x1001a598, 0x1001a6e8/0x1001a6f8).
* StdAfx.h order: stdio/string/stdlib, TVector.h, Kernel.h, SimData.h, then FileManager.h,
  windows.h, math.h (PCH inlines ahead of SimData.h's classes delay their ??_E; SimData.h's
  DLL view forward-declares `_SYSTEMTIME`/`atan2`/`sqrt`).  `<map>` is NOT in the PCH (fourth
  pass): UnitNames.cpp and Mission.cpp include it and define `TNamesMap` (a class derived from the
  multimap) themselves.  Evidence: `logic_error::what` (0x1000b8c0) has `c_str` inlined and is the
  first function of UnitNames.obj (no 68th import), and the head-node `_Buynode()` precedes the
  value `_Buynode` (the cl-emission-order.md head-node rule: never late without `<new>` in the PCH).
* Mission.cpp: `g_afMissionDefaults[9]`, the unreferenced 36-byte plain .rdata at 0x1001a8f8.
  MissionObjects.cpp: `g_afZoneDepthDefaults[2]` = {1000, -1000}, the unreferenced 8 bytes at
  0x1001a128 (ahead of "Height").
* Placeholder.cpp: the Rich header's three unknown C++ objects (compiled three times by the layout,
  Placeholder1..3.obj); with them the Rich header and the PE header offset are the original's.
  FITTED dead code in it steers the /OPT:ICF survivors (see the file and re/archive/docs/simdata.md).
* Structural toggles of the third pass applied (fourth pass): CEvent/CWaypointList vectors are
  `TVector<void *>` in the DLL view (MissionObjects.obj emits the exported TVector<void *> block),
  Random01/RandomTimes before CWaypoint::Load, CMissEngineObj's inline ctor/dtor visible only from
  RandomUnits.cpp on, `COrdnanceUnit(COrdnanceUnit *) : CMapPos(o)`, COrdnanceUnit::CopyWPFromUnit
  in Units.cpp.
* TU splits: checked against the Rich count (18 C++ objects vs 15); no split point is supported by
  the code order or the .rdata/.data ownership (re/archive/docs/simdata.md); the three missing objects are
  Placeholder.cpp.
* Rich header: 18 C++ objects (96/3077), 6 C objects (95/3077), 11 import-lib objects.
* No `.cpp` `__FILE__` strings exist in the DLL: file names are chosen by content.

## Method
Function starts from Ghidra plus 16-aligned starts after int3 padding (Ghidra misses the
`vector deleting destructor`s and adjustor thunks).  TU breaks are placed where the class
family changes and a new run of first-used `.rdata` (vtables, strings) begins; within a TU
the functions are in source order except compiler-generated ones (`??_E`, adjustors, inline
COMDATs such as StrDup and operator delete, which land where first needed).  String literal
COMDATs are laid out in reverse order of first use within an object.  Each TU here starts
with a block of `Save` methods for its classes, followed by the classes' constructors,
destructors, type ids and `Load` methods.

## TUs (lower half: SIMDATA-A)

| file | code | rdata | contents | sh3match |
|---|---|---|---|---|
| `MissionObjects.cpp` | 0x10001000-0x10004c2f | 0x1001a130-0x1001a580 | operator delete (0x10001000, EngOperators.h), Save methods of CMapPos/CMapNote/CMapZone/CWaypoint/CTrigger*/CObjective*/CMEditorParams, StrDup (SimExternalData.h:112), CTypeID, CEarthCoords, CMapPos, CTrigger family, exported `TVector<void *>`, CMapNote, CMapZone, CWaypoint, CWaypointList, CEvent family, CObjective family | 183/189 |
| `Sides.cpp` | 0x10004c30-0x100054af | 0x1001a588-0x1001a6d8 | CDefSideEntry, CDefaultSideList (sides per country and date) | 15/16 |
| `Equipment.cpp` | 0x100054b0-0x100062bf | 0x1001a6dc-0x1001a8ac | CEquipment, CSensorCfg, CLoadout, CCargoList, CAirGroup (+ internal CAirSquadron) | 37/37 |
| `Mission.cpp` | 0x100062c0-0x1000b8bf | 0x1001a8b0-0x1001aaf8 | CMission (ctor/dtor, copy ctor, (De)Serialize(Layer), Load/Save/SaveLayer, Load*/Save* sections, Find*/Delete*/Add*, random-group instantiation, UpdateSides/FilterMissionByDates/UpdateUnitsConfiguration, destroyed names), CUsedNamesMap ctor/dtor, CMEditorParams ctor/dtor, CEventUpdObj/CEventUpdInst; the inline default ctors of the trigger/event classes first used here; multimap _Min/_Inc COMDATs | 87/93 |
| `UnitNames.cpp` | 0x1000b8c0-0x1000ce6f | 0x1001aafc-0x1001ab5f | logic_error::what (0x1000b8c0, first: `<map>` included in the TU), sNameInfo, CUnitNamesList, CUnitNamesMap/CUsedNamesMap (a heap-allocated `std::multimap<long, sNameInfo *>`) and the compiler-generated _Tree members, logic_error/length_error/out_of_range dtors | 38/38 |
| (SIMDATA-B) | 0x1000ce70-... | | starts with OrdnanceUnit.cpp; see SIMDATA-B's rows | |

Status per TU: see `re/progress/simdata/silenthunter3/src/SimData/*.json` (sh3match).

Open DIFFs (lower half): MissionObjects -- the default ctors of CObjDestroyClass/CObjReach/
CObjTonnage (store order of the inlined CObjective() zeroing), CWaypointList::Load and
AddWaypoint (one store scheduled differently each), ~CObjective 0x10004160 (bytes identical;
the copy there is the implicit ~CObjTonnage, folded with it: simdata.md "Ninth pass") and CEvent's ??_E 0x10004b50 (bytes identical, reported DIFF).
MissionObjects.cpp carries seven FITTED volume pins (`FITTED_VOLUME_PIN(k)` markers; bodies in the generated
MissionObjects_pins.inc from re/archive/tools/sd_volpins.py; policy re/archive/docs/decomp-guide.md "Volume pins"): refit
them after any edit upstream of the slots (simdata.md "Seventh pass"; slot 1 = 1376 since the eighth
pass's SimData.h class order, 1380 since the ninth pass's implicit ~CObjTonnage).
Pin list (tenth pass; sd_volpins.py OBJECTS): MissionObjects 0..6 = 100, 1380, 30, 40, 30, 60, 2400
statements; no other TU has pins. Mission.cpp: a single pin (1320..1322 statements in front of
CEventMessage::IsType) would put the three Event ??_E in place, but is not applied: no Placeholder
refit keeps every ICF survivor then (simdata.md "Tenth pass"). Platforms/RandomUnits/UnitsRoster/Sides/
Equipment: their misplaced ??_E come too early or follow deferred ctors (template-instance waits), which
pins (they only advance the walk) cannot fix.
Sides -- CDefaultSideList::Load (SOLVED, fifth pass): resize is inlined into push_back only at
sites after a completed `for (init; cond; incr)` (re/archive/docs/codegen-recipes.md #12): the date checks
are written-out `for` loops, `push_back((int)...)`. CPlatform::Load (Platforms.cpp) uses an inline
pin `for (int k = 0; k < 0; k++) ;` for the same effect (re/archive/docs/simdata.md, fifth pass).

Idioms found: `CTypeID`'s ctors/dtor are class-inline in the SIMDATA_EXPORTS view (inlined in
every TU, out-of-line COMDAT copies); `TVector<void *>` members are exported (explicit
dllexport instantiation in MissionObjects.cpp) and never inlined, `TVector<long>` members are;
`x = __max(x, y)` for the fld/fcomp/ternary-store pattern; ini loaders are
`sprintf(sec, fmt, 1); if (exists) { int n = 1; do {...; sprintf(sec, fmt, ++n);} while (exists); }`;
a bool function returning `mov al,1`/`xor al,al` instead of `mov eax,1` is an if/return form;
store order of an inlined base ctor follows the base's source order with nonzero constants
sunk to the end.

Mission.cpp / UnitNames.cpp / OrdnanceUnit.cpp notes (SIMDATA-A, second pass):
* **No /EHsc anywhere.** The DLL has no EH frames for local destructors (CMission::Serialize's
  CIniFile, CreateRndGroupInst's two CUnitNamesList).  The try/catch blocks of xtree's _Buynode
  (0x1000bee0/0x1000bf90, `Catch@...`) compile identically without /EHsc (only warning C4530),
  so UnitNames.cpp uses the shared build.json unchanged; no per-TU flags were needed.
* CUnitNamesMap holds a pointer to a `std::multimap<long, sNameInfo *>` (key = name hash):
  insert (0x1000c950) never checks for an existing key (`_Multi`), so a map does not match.
  `<map>` comes from StdAfx.h; SimData.h types it as `TNamesMap` (void in the client view).
* sh3match tie-breaks byte-identical candidates by the distance from the annotation to the first
  line containing `Name(`: the SAVE_LIST/FIND_BY_NAME/DELETE_OBJ/LOAD_LIST macros now expand only
  the body, with the signature written out after the annotation (otherwise a later call such as
  `SaveGroups(` in CMission::Save rebinds the identical Save* helpers in reverse).
* `??_E` order follows the class definition order in SimData.h: CEventUpdObj is now defined
  before CEventUpdInst (their ??_E differ only in vftable relocations).
* Idioms: `TNamesMap::iterator it = m->find(h); if (it == m->end()) return false; return true;`
  (not `return find() != end()`); a `for (it = begin(), n = 1; ...; ++it, n++)` keeps `++it`
  out of line; `x >= lo && hi >= x` operand order for `cmp [mem], reg`; loaders use the
  `sprintf(.., 1); if (exists) { int n = 1; do {...} while (exists); }` form; separate double
  local for Random32()*2^-32 (RandomTimes) as in MissionObjects.cpp.
* 0x100065f0 is the out-of-line COMDAT of SimExternalData.h's IsOrdnanceType(int) (called from
  Platforms.cpp/UnitsRoster.cpp) but sits in Mission.obj's range; no Mission.cpp function emits
  it out of line yet (SaveLayer case 4 inlines it), so it is not annotated.
* Open DIFFs (register/stack allocation only, structure and calls identical):
  FilterMissionByDates (eax/edx swap in loops 2-4), UpdateUnitsConfiguration (the ftol is
  scheduled after the pointer pushes; i and newDate stack slots swapped),
  AddUnitsToGroupFromRandomEntry (one extra 4-byte stack slot: the original shares the fild
  temporary with the StrDup temporary), SaveDestroyedNames (`n = 1` hoisted above the
  begin()==end() test), SaveLayer (original keeps 0 in ebx), CMission(CMission *) (loop
  indices in registers vs memory).

## TUs (upper half: SIMDATA-B)

| file | code | rdata | contents | sh3match |
|---|---|---|---|---|
| `OrdnanceUnit.cpp` (SIMDATA-A) | 0x1000ce70-0x1000d59f | 0x1001abf8-0x1001ac0f | COrdnanceUnit (Init/Save, ctors, dtor, Load; adjustors) | 14/14 |
| `Platforms.cpp` | 0x1000d5a0-0x1000fd4f | 0x1001ac18-0x1001b5ef | CPlatform/CSea/CSubmarine/CAir/CLand/COrdnance, CPlatformsLibrary; the sort-order tables (0x1001ac18) and the `char[256]` dir/extension constants (0x1001acd8-0x1001b2d7) are named consts ahead of the literals; IsAirType/IsRangeEndType/GetTypeCategory COMDATs (SimExternalData.h) | 66/67 |
| `RandomUnits.cpp` | 0x1000fd50-0x1001168f | 0x1001b5f0-0x1001b74f | CRandomUnit, CMissEngineObj (inline ctor/dtor in SimData.h; sets m_bSpawned = true), CRandomUnitGroup, CRandomUnitGroupInst | 44/45 |
| `UnitsRoster.cpp` | 0x10011690-0x1001383f | 0x1001b750-0x1001c14b; .data 0x10026088-0x1002609b | CName, CClassRoster, CCountry, CUnitsRoster, CDisplayNames, Get*CatName/GetDisplayName; its own copy of the sort tables (0x1001b750) and `char[256]` path constants; `s_aszNamesDirs` (.data) | 51/52 |
| `SimData.cpp` | 0x10013840-0x1001465f | 0x1001c14c-0x1001c1b7; .data 0x100262c8-0x1002636f | PseudoRandom, dates, Format*, FilterByDate, CMissObjID, CSimData, DllMain 0x10013b50, CDisplayNames ctor/dtor/SetLanguage, ClearTypeIDVector | 27/28 |
| `StdAfx.cpp` (/Yc) | 0x10014660-0x1001766f | 0x1001c1b8-0x1001c1c7 | compiler-generated copy ctors/operator= of the dllexport classes + exported inline header members (MissionEngine.dll PCH pattern); the file holds only annotations | 124/128 |
| `Units.cpp` | 0x10017670-0x100194af | 0x1001c1c8-0x1001c3ef | CUnit, CUnitGroup; static CompareSpecial/CompareConvoy (qsort, rank tables 0x1001c240/0x1001c2f8), inline AddHeading; ??_E/adjustors of CUnit/CUnitGroup are in StdAfx's block. DIFF: CUnitGroup::ComputeCenterPoint (register/temp choice) | 38/39 |
| (CRT) | 0x100194b0-0x10019a2a | | msvcrt.lib static members | n/a |

`SimData.cpp`: the .data block 0x100262c8.. (`ms_pstSimData`, `s_bAttached`, three Format*
buffers) is explicitly zero-initialised, so cl lays it out in definition order. STUBs: the
four date-arithmetic functions (0x10013d80, 0x10013e90, 0x10014000, 0x10014110; inlined date
split scheduled differently) and the CSimData ctor 0x10014350 (one push scheduled around the
inlined CDisplayNames stores).

StdAfx.cpp (compiler-generated members, 124/128; check by decorated name with
`re/archive/tools/simdata_stdafx.py [-v -f name]`, try SimData.h/TVector.h variants without touching the
tree with `simdata_hdrtry.py`, codegen snippets with `simdata_snip.py`, all TUs + client spot
checks with `simdata_allmatch.py --client`):
* What the block holds: the implicit copy ctor/operator= of every dllexport class, the exported
  inline members of SimData.h (CEarthCoords::OffsetWithKM/FastDistanceTo/AngleTo/VertAngleTo, the
  CTrig*(name, ...)/CEvent*(name, ...) ctors, `??_F` default-ctor closures of CTrigger/CEvent, CUnit/
  CUnitGroup GetTypeID/IsType) and the TVector<void *> members of the exported instantiation that no
  earlier object pulled in, plus CUnit/CUnitGroup's ??_E and adjustor thunks (their vftables are
  first needed here: Units.obj links after StdAfx.obj).
* Layout rules learnt from the copies: **no explicit pad members** (a `char _pad[3]` after a bool
  is copied byte by byte; the original copies only the bool) -- CMissEngineObj, CTrigger, CEvent,
  CRandomUnitGroup; **no unions in the DLL view** (a union of two structs or of long/char is copied
  once per member) -- CEventMessage/CEventUpdObj/CEventUpdInst/CUnitGroup keep the sh3.exe unions
  only in the client view; trailing alignment is not a member (CUnit is 0xC4 + pad = 0xC8).
* Twins bind by emission order (byte-identical copies differing only in vftable relocations):
  the trigger subclasses are defined in ETrigger order (Reach, Time, Objective, UnitDestroyed,
  ClassDestroyed, Tonnage) so that CTrigTime's copy ctor is emitted before CTrigClassDestroyed's.
* `template class __declspec(dllexport) TVector<void *>;` moved from MissionObjects.cpp to the end
  of SimData.h (SIMDATA_EXPORTS): with the PCH, the /Yc object emits size/TVector(long)/capacity/
  bufbytes/pop_back/operator=/copy ctor, MissionObjects only the members it calls.
* Open (4): TVector<T>::operator= itself -- the standalone TVector<void *>::operator= 0x100158a0 and
  its inlined copies in CCountry's copy ctor/operator= (m_rosters[5] loop) and CMission::operator=.
  Scheduling only: the original emits `mov eax,ecx` before `push __LINE__` for the EngAlloc size
  and uses eax (ours edx) as the memcpy count temp.  ~150 TVector.h variants tried (statement
  order, accessors, casts, temporaries, out-of-class definition, EngAlloc signature, flags):
  `EngAlloc(capacity() * sizeof(T), ...)` fixes the first part of the standalone copy (11 -> 8
  diffs) but makes CCountry worse, so TVector.h is unchanged.
* Emission order inside StdAfx.obj still differs from the original (sh3match's note); the original
  order suggests the header's class order (simple classes first, then the classes with TVector
  members, whose implicit members are emitted at the end) -- relevant for a pure source relink.

SIMDATA-B notes (Platforms/RandomUnits/UnitsRoster):
* Sixth pass (re/archive/docs/simdata.md): CPlatform::Load, LoadPlatforms and CRandomUnitGroup::Load match in
  the relink (sh3match compiles without the PCH and still shows CRandomUnitGroup::Load as a slot-swap
  DIFF); the comparators have IsLandType written out (FITTED) and differ only in the strcmp tail.
  SimData.cpp's four date helpers match (`hour` before the stores, ULARGE_INTEGER arithmetic).
* Remaining DIFFs (before the sixth pass): the two qsort comparators (0x1000e350 ComparePlatforms, 0x10013610 CompareRosters
  -- identical code shape; the shared strcmp tail sits in the first copy in the original),
  CPlatform::Load 0x1000efb0, LoadPlatforms 0x1000f830, CRandomUnitGroup::Load 0x10010d40 (register
  assignment of this/ini/section and +4/+8 bytes of frame), CRandomUnitGroup(CRandomUnitGroup *)
  0x10010980 (3 reloads swapped after the inlined resize), plus binder mis-pairs of byte-identical
  compiler-generated members (0x10010380/0x10010390: ~CMissEngineObj and its ??_E bind to
  ~CTypeID/??_ECTypeID).
* Idioms: `TVector<void *> *v = &m_x;` hoisted before a `do { ...; v->push_back(p); }` SectionExists
  loop fixes the `add reg,off` / `mov reg,1` order (CClassRoster::Load, CSea::Load);
  `sprintf(key, fmt, 1); if (SectionExists) { int i = 1; do ... while }` is the loop shape;
  `*(long *)s == *(long *)"NULL"` gives `cmp dword ptr [eax], 'NULL'` (CAir::Load); unrolled
  constructor stores vs. loops follow the source (CSubmarine engine array is a loop, the platforms
  library holds five TVector members while CCountry holds an array of five).
* `new CIniFile` makes cl emit a local `vftable` of the dllimport class and its ??_G (0x10011880).
* sh3match cross-TU ownership (2026-10-28, see ENGINE_HEADERS.md "sh3match cross-TU ownership"):
  `??_ECUnit@@UAEPAXI@Z` + its W thunks are StdAfx's (0x10015640, 0x10017030/60/70 MATCH);
  `??_ECTrigClassDestroyed@@UAEPAXI@Z` + W7 are MissionObjects' (0x10002180, 0x100023d0 MATCH).
  RandomUnits 0x10010960/70 (jmp 0x100108c0) and StdAfx 0x10017110 (jmp 0x100156f0) stay DIFF on one
  reloc only: binder tie-break among byte-identical thunks, not source.

## Head-node _Buynode (UnitNames.cpp): resolved by the rule (fourth pass)

The cl rule for the STL head-node `_Buynode()` (re/archive/docs/cl-emission-order.md, section "Head-node
`_Buynode()` and PCH inlines among the template instances") says the head node can only be late
when `<new>` is inside the precompiled header.  UnitNames.cpp had the opposite mismatch (original:
head before the value `_Buynode`; ours after, with `<map>` in StdAfx.h).  With `<map>` included by
the TU instead, the head node is early (0x1000bee0 before 0x1000bf90, as in the original), and the
same change gives `logic_error::what` its inlined `c_str` (re/archive/docs/simdata.md, "Fourth pass").
