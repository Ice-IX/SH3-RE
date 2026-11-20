# BezierWaypoint.act: whole-file rebuild from source

`BezierWaypoint.act` (13,312 bytes, 9 exports; `E:\SH3\vanilla\steam\BezierWaypoint.act`, identical
to `E:\SH3\GWX\BezierWaypoint.act`) is rebuilt from source. No original bytes are used. It is the
first SH3 plugin (`.act`) done, and the first client of property.dll.

* Source: `src/silenthunter_root/silenthunter3/src/BezierWaypoint/`:
  * `BezierWaypoint.cpp`: the one TU (`__FILE__` `.\BezierWaypoint.cpp`);
  * `BezierWaypoint.h`: the header (`__FILE__`
    `e:\ubi_projects\silenthunter_root\silenthunter3\src\bezierwaypoint\BezierWaypoint.h`, from the
    include relative to the TU);
  * `Placeholder.cpp`: an empty TU, the third C++ object of the Rich header (as in MissionEngine.dll);
  * `build.json` (`"image": "bezierwaypoint"`).
* Function check: `python re/tools/sh3match.py <...>/BezierWaypoint/BezierWaypoint.cpp` reports
  **46 of 48** annotated functions as MATCH (`// FUNCTION: BEZIERWAYPOINT 0x...`; the header-inline and
  compiler-generated functions are annotated at the end of the TU).
* Ghidra export: `re/analysis/BezierWaypoint/` (headless `analyzeHeadless ... -import
  vanilla\steam\BezierWaypoint.act -postScript ExportProgram.java`; `exports.tsv` from the PE export
  table). Ghidra finds only 26 of the DLL's 48 functions; `re/tools/bw_dis.py` disassembles the whole
  code range.
* Rebuild: `python re/tools/relink.py re/layouts/bezierwaypoint.py` (output in
  `build/relink/bezierwaypoint/`). It currently prints `866 differing bytes`.
* Test: `re/tests/test_relink_bezierwaypoint.py`. `test_byte_identical` is an expected failure.
  `test_residue_bounded` (at most 866 bytes, same size), `test_text_residue_confined` (every differing
  `.text` byte between Load and the end of the BezierWP constructor) and `test_headers_and_imports`
  (Rich header, PE header offset, sections, export names, import directory, imported names, IAT order
  of Kernel/MSVCR71/KERNEL32) pass.

## What the plugin is

| Class | Role |
|---|---|
| `sBezier` (exported) | Cubic curve, one polynomial per axis in a `Quat` (`p(t) = z t^3 + y t^2 + x t + w`, coefficients from Kernel's `GetBezierCoefs`). `Init(p0, p1, t0, t1)`, `GetPoint`, `GetTangent`, `Draw(cam, color)` (20 segments, camera-space), `GetLength(step)` (cached in `length`). |
| `BezierWP` | An `sController` (0x80 bytes) on a waypoint object. It links to the next waypoint by ID (`Link`), and builds an `sBezier` from both objects' world positions and tangents (`UpdateBezier`). The next waypoint is searched under `m_pRoot` first (`FindInHierarchy`), then in `sObject::globallist`. `Action` removes the waypoint's geometry once and invalidates the curve; `DrawPath` draws the chain (magenta). |
| `IBezierWaypoint` | 18-entry interface at +0x40 that `BezierWP::Message(0xdbcd5934)` returns (speed, LinInterpSpeed flag, next, link, curve, wait time, tangent, events). The names are ours. |
| `CBezierWPProps` | The runtime class "BezierWP" (class ID 0xfa477ef7, category 1000): property.dll description of Link, Tangent, Speed, WaitTime, Flags and Events (`{SetName, Coef}` list). |

## Toolchain and link

* cl 13.10.3077 `/O2 /MD /W3 /DWIN32 /DNDEBUG /D_WINDOWS /D_USRDLL /DBEZIERWAYPOINT_EXPORTS
  /DKERNEL_DEFER_OPERATORS`, no `/GS`, no `/EH`. No precompiled header.
* link 7.10.3077 `/DLL /OPT:REF /BASE:0x10000000 /NODEFAULTLIB`.
  * Objects: `BezierWaypoint.obj Placeholder.obj`.
  * Libraries: `kernel32.lib Kernel.lib property.lib msvcrt.lib oldnames.lib`. kernel32 comes first: the
    Rich header lists the import-library comp.ids 93/3077 before 93/2179, which only that order gives.
    The import directory is still Kernel, property, MSVCR71, KERNEL32 (load order).
  * `property.lib` is new in `build/implib`, made with `re/tools/mkimplib.py` from
    `GWX\property.dll` (hints from BezierWaypoint.act and movietex.act).
* Post-link: the file header and export directory timestamps are set to 0x42AE99EB.

## What had to be reproduced

| Feature | Cause |
|---|---|
| `new CCopyProp(...)` etc. call the imported constructor, then store a local vftable whose slots are import thunks; the 4 local `??_G` call `[__imp_??1X]` | property.h needs a client view: constructors and the DLL-side inline virtuals are plain (imported) declarations, destructors are declared (ENGINE_HEADERS.md). |
| `sBezier::Init` and `Draw` come first, before the exported class's implicit copy constructor and `operator=` | They are in-class bodies: cl compiles a dllexport class's in-class bodies, then its implicit members. Out-of-line definitions would follow the implicit members. |
| `sBezier::sBezier` is out of line (0x10001990) but inlined into the BezierWP constructor; its stores have the vptr first | `inline sBezier::sBezier()` defined late in the TU, zeroing `coefs` in a `for` loop (unrolled: the scheduler then keeps the vptr store first; chained stores sink it). |
| The BezierWP constructor and the functions from IsKindOf to ClearLink come after GetLength (end phase) | The constructor waits for the inline sBezier constructor defined later. IsKindOf and Assign are in-class virtuals that get their IL when the constructor emits the vftable; the destructor, Draw, SetTangent, UpdateBezier, SetLink and ClearLink are defined right after the constructor and wait for functions defined further down (DrawPath, FindInHierarchy, Rotate/Sub, the vector helpers, `operator delete`). So all of them are compiled in the end phase, in this order. |
| GetClassID..GetData, Rotate, Sub in source order after the props constructor | Plain out-of-line definitions. `Rotate` and `Sub` are `inline` (COMDAT): cl declines to inline them, and since they are COMDATs, UpdateBezier (compiled later) gets no inter-procedural register information about them (with plain functions it keeps `edx` live across the call). They are emitted at their definition because the earlier UpdateBezier already references them. |
| UpdateBezier, SetLink, GetLink, ClearLink reload `m_Link` around the tests | An inline `IsNilID(id)` (`!id[0] && !id[1]`) for the link tests, and `VecCopy`/`VecAdd(o, a, b)`/`VecScale` helpers in SetLink (the 3-operand add keeps the add/store before the halving, and the y component's `+ 0` becomes a self-copy). |
| `DrawPath(cam, 1 - m_bDrawn)` is `sub al, dl` | `m_bDrawn` and the DrawPath parameter are `unsigned char`. |
| Kernel.dll IAT order; EngAlloc is the 8th Kernel import | Kernel.dll exports `operator new(size, file, line)`; clients never import or emit it. `KERNEL_API inline` in BezierWaypoint.h reproduces that; a plain inline definition makes EngAlloc the object's first external. |
| property.dll import order starts with `??1CRuntimeProps` | `CBezierWPProps BezierWPProps(BezierWPName)` is defined before the props constructor: its implicit destructor is compiled first. |
| `__LINE__`s: props constructor 36..44, BezierWP constructor 59, CreateInstance 80 (header) | Kept by the file layout (the header is deliberately compact). |
| The class ID function 0x10001490 serves both vftables | ICF folds `CBezierWPProps::GetClassID` and `BezierWP::GetClassID`. |

## Residue (2026-10-28, 866 bytes, same size and layout)

1. **The four property-class scalar deleting destructors.** The original emits them right after `Sub`,
   in property.h class order (CGroupProp, CListProp, CCopyProp, CAllocStrProp), followed by
   `sBezier::sBezier`..`GetLength` in place and `??_GCBezierWPProps` in the end phase. Ours come in the
   end phase after GetLength, in vftable-use order (CCopy, CAllocStr, [props], CGroup, CList). That
   moves 0x10001910..0x10001bd0 and the four `??1` imports of property.dll (their IAT/INT order and
   the hint/name table). Tried without success: implicit instead of declared destructors in the
   client view; `operator delete` before/after; the class in the TU with a nested runtime class; a
   template base providing CreateInstance; in-class bodies everywhere (`re/tools/bw_order.py` scores
   a candidate against the original order).
2. **BezierWP::BezierWP** (same size): the scheduler hoists the three EngAlloc pushes above the vptr
   stores. The original keeps the three vptr stores first and spreads the pushes (after the tangent
   stores, after `m_bDrawn`). The `for` loops for `m_Tangent`/`m_Link` bring it from 27 to 12
   differing lines; a randomized search over statement orders and loop/chain forms found nothing better.
3. **BezierWP::Load** (6 bytes shorter, absorbed by the 16-byte function alignment): the original keeps
   the old-format record pointer in `eax` (`mov eax, edx; mov ecx, eax`) and stores `m_nFlags = 1` as
   an immediate. About 40 forms of the old-format copy were tried.

## Tools

* `re/tools/bw_dis.py`: annotated linear disassembly of the original.
* `re/tools/bw_cmp.py`: compile a (scratch) TU with this build.json and compare one function, or list
  the emission order (`--order`).
* `re/tools/bw_order.py`: LCS of our emission order against the original function order.
* `re/tools/bw_iat.py`: the original object's import reference order per DLL, recovered by applying
  the inverse of our own link's IAT permutation (link's qsort depends only on the DLL label sequence,
  which both links share) to the original IAT.

## gap2 annotations (2026-11-04)

`tools/gap2_unannot.py`: the CBezierWPProps global's initializer `$E2` 0x100024b0 and atexit thunk `$E3`
0x100024d0 annotated (MATCH); sh3match 46 -> **48** of 50, residue unchanged.
