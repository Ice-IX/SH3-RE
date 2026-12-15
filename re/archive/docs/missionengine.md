# MissionEngine.dll: whole-file rebuild from source

`MissionEngine.dll` (11,264 bytes, 16 exports; `E:\SH3\GWX\MissionEngine.dll`, identical to the
Steam and vanilla copies) is rebuilt from source, with everything except one function byte-identical
(see **Status**). It is the pilot for the
engine-DLL phase. Unlike the sh3.exe relink (`layouts/sh3exe.py`), no original bytes are
used. Every input is compiled source or a library.

* Source: `src/silenthunter_root/silenthunter3/src/MissionEngine/`. It contains `MissionEngine.cpp` (all code),
  `MissionEngine.h` (the public header, also used by sh3.exe), `StdAfx.h`/`StdAfx.cpp`,
  `Placeholder.cpp` and `build.json` (`"image": "missionengine"`).
* Function check: `python re/tools/sh3match.py <...>/MissionEngine/MissionEngine.cpp` reports 20 of the
  21 annotated functions as MATCH (`// FUNCTION: MISSIONENGINE 0x...`). sh3match's `IMAGES`
  has a `missionengine` entry, and annotation tags other than `SH3` are accepted.
* Ghidra export: `re/analysis/MissionEngine/` (ExportProgram.java, same format as `analysis/sh3exe`).
* Rebuild: `python re/tools/relink.py re/layouts/missionengine.py` writes the result to
  `build/relink/missionengine/MissionEngine.dll`. It currently prints `137 differing bytes`, all of them from GetInGameTime (see Status).
* Test: `re/tests/test_relink_missionengine.py`. `test_byte_identical` is marked `expectedFailure`
  until GetInGameTime matches. `test_residue_only_GetInGameTime` requires every differing byte to lie
  in that function, in `.reloc` or in `.reloc`'s VirtualSize, with at most 137 bytes in total.

## Status (2026-10-27)

The headers (including the Rich header and the PE header offset), the import directory, INT and IAT,
the exports, the CRT code, `.rdata`, `.data`, and the layout of every section are identical.
Of the DLL's own 21 functions, 20 match.

`CMissionEngine::GetInGameTime` (0x10001320) is the only one that does not. It is at 59% similarity,
126 bytes in the function, which leaves 137 bytes of residue in the file once its `.reloc` block and
the `.reloc` VirtualSize are added. The difference is register allocation and scheduling:
* the original keeps startDate in ebp and m_nTime in edi, and ours has them swapped;
* in the entered/left tails, the original converts the millisecond term (`fild`; `fmul 0.001`) before
  `minutes*60`.

About 60 source variants have been tried; the best one is in the source. Nothing else depends on it.
The function is the same size as the original, so nothing after it moves.

## Toolchain and link

* cl 13.10.3077 `/O2 /MD /W3 /DWIN32 /DNDEBUG /D_WINDOWS /D_USRDLL /DMISSIONENGINE_EXPORTS`,
  with no `/GS`. Files are compiled as `.\X.cpp` from the project directory, so `__FILE__` is
  `.\MissionEngine.cpp`.
  * `StdAfx.cpp` is compiled with `/YcStdAfx.h`, and the other two files with `/YuStdAfx.h`.
* link 7.10.3077 `/DLL /OPT:REF /BASE:0x10000000 /NODEFAULTLIB`. The link is not `/FIXED`, so
  `.reloc` is generated.
  * Objects, in order: `MissionEngine.obj StdAfx.obj Placeholder.obj`.
  * Libraries, in order: `Kernel.lib kernel32.lib SimData.lib msvcrt.lib oldnames.lib`.
    `Kernel.lib` and `SimData.lib` are from `build/implib`, `kernel32.lib` from vc71, and the CRT
    from the VC7.1 lib directory.
* Exports: no `.def` file. `class __declspec(dllexport) CMissionEngine` produces all 16 exports,
  including the vftable, the copy constructor and operator=. The export ordinals are link's
  name order.
* Post-link: only the two timestamps link always writes (the file header and the export
  directory) are set to the original 0x42AE9A1A (2005-06-14). The Rich header comes out of link
  unchanged.

## What the layout had to reproduce (and how it was found)

| Original feature | Cause |
|---|---|
| The copy constructor and operator= are the last two functions of the DLL's own code (0x10002220, 0x100022b0), after `Evolve` | **Precompiled header.** cl generates the implicit members of a dllexport class where the class is defined. With `/Yc` that happens in `StdAfx.obj`, and the `/Yu` users do not emit them again. StdAfx.obj is linked after MissionEngine.obj. Without the PCH they come first in `.text`. |
| `.rdata` starts (after the IAT) with the double 1814400.0, ahead of the vftable | It is a named file-scope constant (`static const double kMaxTravelTime`, 21 days). Named constants go to the object's plain `.rdata`, which precedes every COMDAT; a literal would be a `__real@` COMDAT emitted after `DoInitialEvolve`. |
| Rich header: 4 objects of 96/3077 (C++), and the PE header at 0xE8 | MissionEngine.obj, StdAfx.obj and one CRT object make 3. `Placeholder.cpp`, an empty TU, is the fourth. It also reproduces link's reserved Rich slot count, and with it the PE header offset. What the original fourth TU contained is unknown, because nothing of it survived /OPT:REF. |
| Import directory order Kernel, KERNEL32, SimData, MSVCR71, and the IAT order inside each DLL | The library order above (load order; see `link710-search-order.md` for the IAT qsort). Moving `kernel32.lib` after SimData.lib reorders both the directory and the SimData/MSVCR71 IAT runs. |
| `_ftol2`, `_allmul`, `_CRT_INIT`/`_DllMainCRTStartup`, `_onexit`/`atexit`, `_RTC_Initialize`, SEH prolog, load config + security cookie | The msvcrt.lib static members that the DLL startup pulls in (nothing hand-placed). |

## Source notes

* `CEarthCoords::NormalizeCoords`, `OffsetWithMeters` and `AngleTo` are defined in
  MissionEngine.cpp. The client view of CEarthCoords in SimData.h is not dllimport, so every
  client has its own copy; the sh3.exe copies of NormalizeCoords (0x4ab1e0) and AngleTo
  (0x4909c0) have the same bytes.
* SimData.h gained layout members that the DLL reads. All changes keep the existing layout:
  * `CWaypointList::m_nCurWaypoint`;
  * `CUnit::m_fRandomRadius`;
  * the `CRandomUnitGroup` spawn/schedule fields from +0x74 on;
  * `CRandomUnitGroupInst`'s own fields (size 0x68);
  * `CWaypoint`, which now derives from CMapPos, with speed and jump fields.

  The client branch also declares `CEarthCoords::OffsetWithMeters`.
* MissionEngine.h names every member of CMissionEngine (two SYSTEMTIMEs, start, current and
  previous date/time, seed, time and hours). It now includes `<windows.h>` for SYSTEMTIME.
  `check_imports.py` still passes.
* Idioms that mattered:
  * `ms * 10000` through a `ULARGE_INTEGER` built from `LowPart = ms; HighPart = 0` gives
    `__allmul` with a register zero, where a cast gives `mul`.
  * `(int)(n * (Random32() / 4294967296.0))` gives the operand order fmul-then-fimul.
  * `DllMain` is a `switch` (`dec eax; jne`).
  * The unit-removal code is written out twice in EvolveUnit, as in the original.
  * RandomInt, HeadingDiff and the three CEarthCoords members are `inline` (COMDAT), not `static`. EvolveUnit
    calls them out of line, while the smaller functions still inline them. `InPeriod` is
    `__forceinline`.

## 2026-11-03 (later): GetInGameTime, exact diagnosis (still 136 bytes)

What differs (sh3match --show: left ours, right original):
* **Prologue/compares:** the original loads `startDate` into ebp right after `push ebp`
  (`mov ebp,[esp+0xc]`, before `push esi`) and keeps `time` (m_nTime, [esi+0x38]) in edi; ours
  keeps `time` in ebp (`mov ebp,[esi+0x38]` after the date load) and loads `startDate` into edi
  only after `push edi`. Every compare/push that uses either register differs (about 40 bytes).
* **Entered/left tails:** the original converts the millisecond term first: after the call it
  computes `sec*1000+ms` (movzx/imul/add) before `imul eax,60`, stores it, `fild` it, `fmul
  0.001`, then `fild` minutes*60 and `faddp`; ours does `imul eax,60` right after the call and
  `fild`s minutes*60 first. Both tails (the same pattern twice, about 80 bytes).
Tried this pass (all 126 bytes in the function, i.e. 136 in the file, unless noted):
* ordinal sweeps 0..63 typedef names right after `#include "StdAfx.h"` and directly in front of
  InPeriod: 126 for all 128 (not a symbol-ordinal tie);
* `date`/`time` locals dropped (members used directly), declared in the other order, InPeriod's
  parameters reordered (date, time first; all callers), InPeriod `inline` instead of
  `__forceinline`;
* tails: the millisecond term first in the source (`ms*0.001 + minutes*60`), `t = ms + t`, a
  `double ms` local, an inlined `MsOf(SYSTEMTIME&)` helper (in either operand position or as
  `t +=`): unchanged; worse: integer locals for minutes/ms (148-245), the whole expression in
  the return (138);
* flags (with the TU's /O2): /G5 /G6 /G7 /GB /GX /Zi /Ob1 /J /GR /Ow: unchanged; /Ob0, /Op, /Oa
  worse. The tail order does not follow the source operand order (cl 13.10 canonicalises it),
  and the register swap is not decided by any of the spellings above.
Scripts: `E:\SH3\build\sd11\var.py` (snapshot variants, `VAR_FLAGS` for extra flags),
`mkvar.py` + `spec_m1.py`, `osweep.py`.

## 2026-11-03 (third pass): register model applied, still 136

With codegen-recipes.md #20: in a minimal copy (`E:\SH3\build\ra\me1r.cpp`) InPeriod's `time`
parameter as `const long &` gives the original's ranks (time edi, startDate ebp) and prologue,
but it also removes the stack copy of `m_nPrevTime` that the original's second call has. The tail
form `long m = MinutesBetweenDates(...); long ms = sec * 1000 + msec; flag = true; return ms * 0.001
+ m * 60;` reproduces the original's tails exactly in the minimal copy, but in the real TU it also
spills `now` and moves startTime into ebx (applied and measured: 245 bytes, reverted). Calibration
by dummy uses is muddied here (each extra use moves `now`/endDate too). Open.

## 2026-11-04: item-29 lens (a "+1 reference" = a real reference difference), still 136

Mapped every differing operand of GetInGameTime against the original (sh3match --show): the
differences are one clean register permutation, ours `time`=ebp / `startDate`=edi, the original
`startDate`=ebp / `time`=edi, in every compare and push, plus the tail order (the ms term converted
first). Each use maps to the same source variable in both builds: InPeriod #1 compares the
date/time against startDate/startTime/endDate/endTime; InPeriod #2 against m_nPrevDate and
the stack copy of m_nPrevTime; the entered call pushes (startDate, startTime, date, time), the left
call (endDate, endTime, date, time); `inside = before` stores the second InPeriod's result.
No operand reads a third variable, so the listing gives no wrong-variable read. The swap stays
a register tie (with the forceinline InPeriod's value-parameter copies counted as their own
entries, item 20). Not closed.
