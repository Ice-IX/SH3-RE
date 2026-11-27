# Writing a stage-2 fix

How a fix goes into the sources. The per-entry work list is [STABILITY_FIXES.md](STABILITY_FIXES.md) (category A)
and [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md) (category B); the status of every entry is in [FIX_STATUS.md](FIX_STATUS.md).

## Since 2026-11-27: functional builds only

The byte-identical vanilla build and the GWX-compatible mode are dropped on this branch (user decision,
2026-11-27). Both would end in stage 3 anyway (VS2022 cannot reproduce VC7.1's bytes, and the x64 build cannot
load GWX's 32-bit patched plugins). Dropping them now lets a fix add members, declarations, lines and new code.

* **The last state that builds both** is tag **v1.3** (the reconstruction before any stage-2 change). The
  branch SH3-Premodernization-Precrashfix continues from there. Reconstruction work that must still match the
  original bytes belongs there; its byte-level tests (`re/tests/test_relink_*.py`) are skipped on this branch
  (`re/tests/conftest.py`; `SH3_REFERENCE_TESTS=1` forces them).
* **sh3.exe** is built by `re/tools/build_exe.py`: every TU compiled with the build's defines, then one plain
  link (no `/ORDER` layout, no fillers). `build_cp.py` (its GWX-compatible mode removed),
  `build_sh3exe.py` and `stabcc.py` are kept for the v1.3 line and are not part of this branch's build
  (`build_exe.py` uses only `build_cp.compile_cp`); `check_cp_compat.py` and `check_gwx_collision.py` were
  removed with the GWX-compatibility code on 2026-11-27 (on tag v1.3).
* **Every image is ours** (the former `-Native`): our six plugins replace GWX's patched copies and carry their
  features through sh3.exe's interface. GWX's patched plugins must not be used with these builds.
* **Kernel.dll** always uses the free layout (no GWX collision layout device).

## The switch stays

Every fix is still gated by the master switch, `communitypatches.ini [Stability] Enabled` (default 1), so that
`Enabled=0` runs the original code path. Use the macros of
`src/silenthunter_root/silenthunter3/src/Stability/Stability.h` or a plain `if (StabOn())`:

| Macro | Fixes on | Fixes off |
|---|---|---|
| `STAB_RET(cond)` | `return;` when `cond` holds | nothing |
| `STAB_RETV(cond, v)` | `return v;` likewise | nothing |
| `STAB_DO(stmt)` | `stmt` | nothing |
| `STAB_ORIG(stmt)` | nothing | `stmt;` (the original statement) |
| `STAB_SEL(fixed, orig)` | `fixed` | `orig` |

`STAB_ENABLED` is defined in every build now, so the `#ifdef STAB_ENABLED` blocks and the no-op fallback macros
in the older fixes are dead weight; they may be removed when a file is touched anyway. Category B fixes get
their own default-off switch on top (GAMEPLAY_FIXES.md).

`Enabled=0` gives the original *code*, not the original *memory layout*: an original out-of-bounds read
(an audit entry like GD-20, MIS-32) reads whatever the new layout puts next to the array. Within one source
file the data keeps its order (a check of the first functional link: all 372 neighbouring globals of one object
kept their distance); across files it does not (118 boundaries moved). No exe code is known to read across a
file boundary.

## What is allowed now

* New lines, includes, declarations, inline functions, headers (the `__LINE__` and PCH constraints are gone).
* **New members** and changed class layouts, as long as every module that uses the class is rebuilt (they all
  are: every image is ours). A layout change of a class that a DLL exports (a vftable, exported data) fails
  `re/tools/check_dll.py`; make that change deliberately and add it to the check's allow-list with the reason.
* New globals and static data, in any TU (keep large tables on the heap: a DLL's data sections are still
  compared by the check).
* New imports, in the exe and in the DLLs (the DLL check's `STAB_NEW_IMPORTS` list still names a DLL's new
  imports; `build_exe.py` lists the exe's).
* Restructuring a function (a state machine, a queue, a non-blocking connect) when the fix needs it.

## What stays forbidden

1. **No change to a save file's format.** A fix must not change what is written to or read from `.sav`,
   `.isf`, `.psc`, `.rsf`, `.tsr`, the career's `.cfg` / crew files, `save.tmp`, the replay files or H.sie's
   crew-record-1 data, nor make an old save load differently. If a fix needs a format change, **do not apply
   it: report it** (FIX_STATUS "needs a save-format change", with what would change). Whether such fixes get
   an option that keeps or breaks save compatibility is decided later (user, 2026-11-27).
2. **No change to the data files the game reads** (`.dat`, `.sim`, `.zon`, `.cfg`, `.mis`, `.upc`, ...): mods'
   files must load as before.
3. **No change to a DLL's exported interface** without the check's allow-list (rule above): mods and tools
   call the exports by name.
4. **Category A keeps the original behaviour** in every case that does not fault; a fix that changes what a
   player sees in normal play is category B.
5. **No undefined behaviour** to save effort (pointer arithmetic into a neighbouring field, aliasing tricks):
   stage 3 compiles the same sources with VS2022 and for x64.

## Checks

* The build: `build.cmd -Tools E:\tools ...` (sh3.exe, Kernel.dll and the other 26 images; the DLL checks
  against the originals must PASS, `build_exe.py` must report the two exports and the same imported DLLs).
* `python -m pytest re/tests -q -p no:cacheprovider` (the tooling and data tests; the relink tests are skipped).
* The native tests under `src/tests` (FileManager also with `--stability`; `src/tests/Stability`).
* A save written by the fixed build loads in the original 1.4b and the other way round, for every save kind a
  fix touches (part of the playtest list, [PLAYTEST.md](PLAYTEST.md)).


## Lessons of the second audit (2026-11-27)

- The CommunityPatches fixes are gated by `[Stability] Enabled` too (A2-CPK-09); a fix in a `*Calc.cpp` function takes a `bool bounded` parameter so the unit tests, which build without STAB_ENABLED, still test the fixed path.
- Never put the `STAB_ORIG(...)` of a one-line fix after a `//` comment on the same line (A2-EXE-01): it is then part of the comment and Enabled=0 runs nothing.
- A fix that makes a value correct can make an old, unbounded output path overflow (A2-B-01: the real ship counts made the career summary longer than its buffer): check where the newly correct value is printed.
- Data that looks invalid may be normal: zone type -1 is the "no type" of ~16700 stock / GWX zones (A2-SIM-01 part 2). Check the stock and GWX data before replacing a read of "impossible" values.
- Buffers that SSE code reads with movaps must be declared `__declspec(align(16))`; the free link gives no alignment by position (the mission-load crash of 2026-11-27; build_exe.py checks the SeaFFT buffers).
