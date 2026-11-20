# SH3 decompilation guide (for humans and agents)

Goal: C++ source that rebuilds **byte-identical** binaries with the original toolchain.
Target of record for sh3.exe is the *vanilla* 1.4b image `E:\SH3\vanilla\sh3.exe.vanilla`
(see `re/tools/mkvanilla_sh3exe.py`; the GWX/H.sie changes are a separate patch layer in
`re/patches/sh3exe_gwx.json`). Never reconstruct H.sie code as game source.

## Toolchain (fixed)
* cl 13.10.3077 / link 7.10.3077: `E:\tools\vc71\bin` (VC Toolkit 2003 1.01). Do **not** use
  `E:\tools\Microsoft Visual C++ Toolkit 2003` (that is 13.10.3052 and produces different code).
* CRT/C++ headers: `E:\tools\vc71\include`; Platform SDK (Feb 2003): `E:\tools\psdk2003\common\include`.
* Import libraries: `E:\SH3\build\implib` (generated, hint-exact) + PSDK/VC7 libs; see `layouts/sh3exe.py`.
* **cl's TMP/TEMP has a fixed length: 34 characters** (`re/tools/cltmp.py`, `TMP_LEN`). The
  length of the TMP path cl sees changes c1xx's heap layout and with it pointer-ordered output
  (adjustor-thunk order, .pch size: bands 22..32 / 33..48 / 49..60; `simdata.md` "Tenth pass",
  `cl-emission-order.md`). Every cl.exe run in `re/` (tools, layouts, tests, new scripts) must take
  its TMP/TEMP from `cltmp` (`cltmp.run(args, env=...)`, or `with cltmp.tmpdir() as t:` +
  `cltmp.env(t, base_env)`), which merges TMP/TEMP into the caller's env and makes a private
  `E:\SH3\build\tmp\cl.<5-digit pid>.<filler>` directory padded to exactly 34 characters whatever
  the pid or root, removed afterwards. Never inherit the user's `%TEMP%`: it is per-user and
  per-session (31 and 33 characters both seen on this machine, i.e. two different bands), which no
  longer matters for cl or link /LTCG since both go through `cltmp`; and never vary the length per TU. The original build's TMP is unknown; 34 is the length
  `sh3match.make_workdir('cl')` gave in the common case, i.e. what every residue and match report
  was measured with, so it is the reference. `tests/test_cl_tmp_determinism.py` checks it.
  Two more rules from the same module: a **/Yc compile must start without a .pch at its /Fp path**
  (cl reuses an existing file and keeps the thunk order of the TMP it was made under;
  `cltmp.run` deletes the exact /Fp target, `cltmp.drop_stale_pch` for tmpdir()/env() callers),
  and **link.exe /LTCG** (c2 runs inside link with link's TMP) goes through `cltmp.run` too
  (`relink.run_link` when the flags have /LTCG, `ltcgmatch.link`).

## Source tree
* Sources: `E:\SH3\src\silenthunter_root\...`, mirroring the original
  `e:\ubi_projects\silenthunter_root\...` (recovered from `__FILE__` strings).
  `E:\ubi_projects` is a junction to `E:\SH3\src`; the build compiles **through the junction**
  so `__FILE__` strings come out exactly as in the original.
* Each project directory has a `build.json` (flags, `/I` entries, defines). The `/I` entries
  matter: a header found through `/I ../Menubase/` yields `__FILE__` = `../Menubase/menuruntime.h`;
  a header included relative to its includer yields the includer's lowercased absolute dir
  prefix (`e:\ubi_projects\...\simdata\SimExternalData.h`). Pick `/I` and `#include` spellings
  that reproduce the strings found in the binary.
* `__LINE__` values are embedded too (EngAlloc/assert calls): keep functions on their
  original line numbers (pad with comments/blank lines; never move code to "make it fit").
* sh3.exe's own objects (piece E, `0x401000-0x4d6640`) were compiled **without /GS**;
  `SH3/build.json` reflects that. Static-library pieces A/B/C may differ - check frames.

## Workflow per function
1. Read Ghidra's output: `re/analysis/sh3exe/decomp/<addr>.c` and the annotated disassembly
   `python re/tools/disasm.py E:\SH3\vanilla\sh3.exe.vanilla re/analysis/sh3exe <addr>`.
2. Write the function in the right TU, preceded by `// FUNCTION: SH3 0x<addr>`.
   Functions you cannot match yet keep the annotation but use `// STUB: SH3 0x<addr>`.
3. `python re/tools/sh3match.py <path\to\TU.cpp> --show` compiles the TU and verifies every
   annotated function: bytes, relocation targets (imports, globals, calls into other TUs) and
   the contents of referenced literals/constants. Iterate until `MATCH`.
4. Results land in `re/progress/sh3exe/<tu>.json`; `python re/tools/progress.py` summarises.

How a DIFF line picks its function: annotations are bound globally, best pair first. The order is:
exact matches; then a referenced function whose `Class::member(` definition starts 1-3 lines below
the annotation; then other referenced functions by positional byte similarity; then unreferenced
inline copies. Dynamic initializers / atexit thunks (`_$E<n>`) and array iterators (`??_H`...) bind
only exactly. Keep each annotation directly above its definition, or the DIFF label falls back to
similarity, which favours tiny functions over big ones that differ in size
(tests/test_sh3match_binding.py; before 2026-10-28, `_$E` thunks took the labels of 28 TUs).

What a MATCH guarantees: identical bytes; every relocation resolves to the address the
original encodes (imports, globals, calls into other TUs); data the function references
(literals, constants, switch tables) has identical contents; and the original function ends
exactly where the compiled one does (int3 padding, a known function start, or section end).
Annotations are bound globally (exact matches first, then likely-real functions, ties broken
by relocation consistency), so annotation order does not matter.

* **Referenced constants (2026-11-03).** sh3match compares code with relocation fields masked. On top of
  match.py's check of inferred data contents, every MATCH is now checked with `tools/constcheck.py`: each
  DIR32 into a read-only, relocation-free data object of the TU (`__real@`/`__xmm@` at full width, `??_C@`
  literals up to the NUL, other const objects up to the next symbol) is followed in the original. A
  mismatch gives the new status **CONST** (counted as not matching, details in the report's
  `const_mismatches`). ltcgmatch also compares the contents of `.rdata` targets whose address is already
  known (it used to check only the address). Sweep 2026-11-03 over all 398 annotated TUs: 0 CONST.
  Tests: tests/test_constcheck.py.

## Matching tips (cl 13.10 /O2)
* Branch layout follows source order: `if (a != b) {...} return 0;` and
  `if (a == b) return 0; ...` compile differently.
* Register choice and loop shape depend on how the loop is written (index vs pointer,
  signed vs unsigned, `for` vs `while`, where a value is re-read from memory).
* `/O2` implies /Ob1-ish inlining of `inline` functions only: helpers that appear inlined
  in the binary must be `inline` (usually defined in a class body in a header).
* Calls through `call [__imp_X]` need a `__declspec(dllimport)` declaration; calls to a
  `jmp [IAT]` thunk need a plain declaration.
* String literals are pooled (/GF): identical literals share one address.

## Established findings (see codegen-recipes.md for evidence)
* Flags: SH3 (exe objects) `/O2 /Ob1 /MD /W3`; Mission, menubase, sh3commands `/O2 /MD /W3`.
  None use /GS or /EH. The link used /OPT:ICF (identical functions are folded).
* Imports called through `[__imp_]` at *every* site (never cached in a register) are inline
  members of dllimport classes that cl declined to inline: declare them with in-class bodies
  and `__declspec(noinline)` (done in the shared headers for SIDNet ctor/operator=, sVirtual
  ctor/dtor, ~sAutoPointer, sAutoPointer::Get). Imports whose slot *is* cached stay out-of-line.
* A `??_G` deleting dtor inlines a non-trivial inline dtor only when the TU uses that dtor
  elsewhere too (derived class, qualified call, local instance).
* .bss/.data order inside a TU is fully modelled (re/docs/cl-data-order.md): .data is definition
  order; .bss = uninitialised variables in cl's hash-table walk order (Jenkins hash of the plain
  identifier; class statics by decorated name), then explicit `= 0` variables in definition order,
  then dynamically initialised objects in reverse emission order (driven by the TU's `$S<n>`
  numbering, which shifts when objects/dtors/guarded statics are added earlier).  Use
  `re/tools/clorder.py` (predict / solve / obj) to choose names; it supersedes the older
  `*_bssorder.py` / `sh3_hashchain.py` tools for dynamic objects.  Rerun the solve whenever
  objects are added or removed before the ones being placed.
* Functions that call a later-defined function of the same TU are emitted at the end of the TU.
* Git Bash rewrites single-token arguments such as "/Ob0" into paths: set MSYS_NO_PATHCONV=1
  when passing cl flags on a bash command line.
* Scheduling/register ties can depend on c1xx symbol ordinals mod 64: string literals at their
  first use and in-class inline bodies at the class end, counted against built-ins (see
  codegen-recipes.md item 11). A match that flips on unrelated header edits is such a tie.
* **Ordinal pins (accepted policy).** To make such a tie deterministic, put an *ordinal pin*
  before the first `#include` of the TU: an unused inline function that mentions the critical
  literals, followed by N typedef names, with N chosen by a 0..63 sweep. Pins emit nothing.
  Mark each with an `// ORDINAL PIN` comment and list it in the project's TU_MAP.md. Never pad with
  data definitions (`int x;` creates .bss). Don't add pins to shared headers; if one is unavoidable,
  run the header guard below. Pins (like `#line` layout directives) are not original source.
* **Volume pins (provisional policy extension, 2026-11-03).** Some emission orders depend on the
  *IL volume* in front of a point, not on symbol ordinals: the `/Yu` generator of `??_E` and
  adjustor thunks of PCH classes advances one class per IL-volume step (cl-emission-order.md
  "??_E and adjustor thunks of PCH classes"). Where the original evidently had more IL than the
  recovered source (unknown what: unused inlines, larger bodies), a *volume pin* stands for that
  missing volume: an unused `static inline` function of N dummy statements. It emits nothing (no
  code, no data); only its volume moves the steps. Pin bodies are not kept in readable source: the
  TU has a one-line marker per slot (`FITTED_VOLUME_PIN(k)`), and the bodies come from a generated
  include written by a script from a small spec (slot, statement count). The only user so far is
  SimData's MissionObjects.cpp: spec and generator `re/tools/sd_volpins.py` (`gen` writes
  `SimData/MissionObjects_pins.inc`, `check` verifies it, `fit K N..` sweeps a slot, `score`
  measures the order), guarded by the `test_volume_pins_*` tests in test_relink_simdata.py. Since
  the tenth pass the tool handles one `<TU>_pins.inc` per object (`OBJECTS` table; `gen/check/fit
  OBJ`); a pin only advances the walk, so a slot that comes too early cannot be pinned, and a pin
  is applied only together with an ICF refit that passes the fit-scoring rule. Pins are
  FITTED: they must be **refitted after any edit upstream of the slots** (earlier in the TU, the
  PCH headers, or the PCH itself), slot by slot, then refit the dependent ICF nodes. Prefer
  recovering the real code that carries the volume whenever possible; then delete the pin.

## Shared engine headers: mandatory guard

`Kernel.h`, `SimData.h`, `IMessageNet.h`, `EngOperators.h` and the other headers under
`silenthunter3/src/<DLL>/` are compiled into sh3.exe **and** into every reconstructed DLL. A body,
declaration or include that is harmless for one image can move another image's emission order,
import load order or ICF survivors. Example: a client-view inline `sAutoPointer` copy constructor
added for CameraManager.act cost SimData.dll 7,557 bytes and Utils.dll an extra import. It is
now opt-in through `KERNEL_INLINE_AUTOPOINTER_COPY`.

Before and after **any** edit to a shared header, run:

```
python re/tools/header_guard.py --save    # before the edit (records re/progress/header_guard.json)
python re/tools/header_guard.py           # after the edit: lists every REGRESSION, exit 1 if any
```

It checks:
* every DLL relink test (`re/tests/test_relink_*.py`);
* the byte residue of every whole-file layout;
* `check_imports.py` (import total and vtable slot tests);
* sh3match on menucontrols, Game, gameinfo, Env and scene.

`--slow` adds sh3.exe. It takes about 4 minutes.

Rules for header edits:
* Put image-specific bodies behind an opt-in macro that only that project's `build.json` defines,
  for example `KERNEL_INLINE_AUTOPOINTER_COPY` or `KERNEL_PLAIN_SMATERIAL_CTOR`, or under
  `<DLL>_EXPORTS` for the DLL's own view.
* Never change a field offset in a client view.
* If the guard reports a regression you cannot fix, revert the edit and tell the owner of the
  regressed image.

## Ownership rules (parallel work)
* Work only in the TUs/projects assigned to you; never edit another agent's files.
* Engine DLL headers (Kernel, MessageNet, SimData, ...) are owned by the headers effort
  (`silenthunter3/src/ENGINE_HEADERS.md`). If you need a missing declaration, put it in
  `<your project>/_pending_engine_decls.h` with a comment, and list it in your report.
* Do not edit tools in `re/tools` other than adding new ones you own.

## Relink test scratch directories (mandatory)
New `tests/test_relink_*.py` must create their output directory with `relinktmp.mkdtemp(prefix)`
(tests/relinktmp.py), never `tempfile.mkdtemp()`: it writes under E:\SH3\build\relink\tmp,
removes the directory at exit and sweeps leftovers older than 6 h, so header_guard runs do not
fill drive C:. Set RELINK_KEEP=1 to keep outputs for inspection.

## Stale build directories (a class of bug)
A tool that reads objects or a map from a fixed directory such as `E:\SH3\build\relink\<layout>` or
`build\tus` silently models whatever was last written there, not the current sources.
* 2026-11-04 cases:
  * icf2_search.py modelled two-day-old anim and StateMachineCtl objects, and the search results
    were invalid;
  * the sh3.exe agent hit the same problem with `build\tus`.
* **Rule:** an analysis tool takes its build explicitly, or makes a fresh private one.
  `tools/freshbuild.py` does this:
  * `build_dir(layout, given, envvar)` returns the explicit directory, else `$envvar`, else a
    private relink made once per process and announced on stderr;
  * `Lazy(layout, envvar)` is the same for module-level `BUILD` constants.
* **Converted:**
  * icf2_search.py and icf3_search.py;
  * ut_icf, mn_icf, fm_icf, cm_icf, ec_icf, em_icf, mt_icf and pt_icf (`BUILD = freshbuild.Lazy(...)`,
    with overrides `$UT_ICF_BUILD`, `$MN_ICF_BUILD`, and so on);
  * icf_want_from_image.py already relinked privately; sd_icfplace.py and kernel_icffit.py take
    their inputs explicitly.
* **Still reading a fixed `build\relink\<name>` path** (final images or maps, run right after
  relink.py): an_diff, an_icf, an_place, bw_iat, em_slots/em_slotcmp, fm_order/fm_relink/
  fm_residue, kernel_* defaults, ls_fnorder, mn_funcdiff/mn_rdata/mn_residue, mt_diff/mt_iat/
  mt_place, simdata_relink/simdata_icf (`$SIMDATA_BUILD`), sm_fnorder/sm_relink, ss_layout/
  ss_mapsizes, utils_residue, ut_iat, ut_order. Pass them a fresh directory or relink first.

## Tool gotchas
* **ltcgmatch rewrites `silenthunter_root\` paths to the live tree.** `ltcgmatch.py` (and the tools
  built on it: sim2_splice, sim*_ helpers, splice_fresh's LTCG path) maps any TU path that contains
  `silenthunter_root\` to `E:\SH3\src\silenthunter_root\...`. It does this so the `E:\ubi_projects`
  junction spelling gives the same report path. A scratch copy kept under a path with that
  component, for example `E:\SH3\build\x\silenthunter_root\...`, therefore compiles and reports the
  **live** sources, not the scratch ones. Keep LTCG scratch trees under a path without
  `silenthunter_root\`; the SH3Sim helpers use `E:\SH3\build\sim17\t\...`. (Found by the SH3Sim
  seventeenth pass, 2026-11-09.)

## Version control (local git, sources only)
E:\SH3 is a local git repository (2026-11-03). `.gitignore` is a whitelist: only `src/`,
`re/tools`, `re/tests`, `re/layouts`, `re/docs`, `README.md` are tracked; original binaries,
analysis exports and build outputs never are (the repo is meant for GitHub later).
`.gitattributes` disables all line-ending conversion: `__LINE__`, `__FILE__` and line counts are
part of the build. Snapshots are committed by `re/tools/snapshot.py` (run by the coordinator,
every 20 min); it never stages an empty or NUL-filled file. Agents do not run `git commit`,
`git checkout`, `git reset` or `git stash` themselves; to recover a damaged file ask the
coordinator (`git checkout -- <path>` restores the last snapshot).

## Finding shift sources (whole-file relinks)

When a relink's byte residue is large but its per-function code matches, look for shift sources
first: an extra import thunk, a missing alignment pad, data in the wrong order, or code ending
early. Fixing one moves everything after it back into place.
* `re/tools/kernel_shiftprof.py <relink dir>` is the standard tool for this. It lists every point
  where the offset between our symbol addresses and the original's changes, in image order.
  For any other image (.act plugins, DLLs) use `re/tools/shiftprof.py <original> <relinked>`. It
  takes names from that image's progress reports and exports. `--content` also binds `??_C@`
  strings and `__real@` constants by their bytes, which shows .rdata order problems (codegen-recipes
  item 28).
* For Kernel it found the extra MSVCR71 `operator new` import (-41 KB) and the early end of game
  code (-96 KB). See docs/kernel.md.
* Report shift-free numbers too, e.g. `kernel_symdiff.py`.
* Wrong constants are invisible to the matchers, because relocation fields are masked. A
  `__real@` constant that differs from the original's changes which COMDATs a library keeps, and
  so shifts .rdata. `re/tools/kernel_constcheck.py` compares the loaded constant values per
  function.
* A function that is close to the original's bytes can still be wrong in logic: an inverted
  x87 compare, a wrong constant argument, a swapped operand. `re/tools/kernel_audit.py
  <relinked dll>` checks every non-matching Kernel function and flags the ones where any of these
  differ from the original:
  * call targets;
  * branch kinds;
  * x87 compare forms;
  * immediates;
  * field offsets;
  * globals.

  Use `--sbs` for an aligned side-by-side listing. Read every flagged function by hand: see
  docs/kernel.md "Logic audit".
* x87 compares encode NaN behaviour in the `test ah` mask and jcc, so the mask tells you which
  way round the C comparison was written:
  * `test ah,5 / jp` is the false branch of `a < b`;
  * `test ah,41h / je` is the false branch of `!(a > b)`, which is true on NaN.

  Two of the Kernel fixes were compares inverted in the source, invisible in a 90%-similar
  function.
* **Constants and return values of non-matching functions.** `tools/literal_scan.py IMAGE` checks
  the string literals and float constants every non-MATCH function references. `tools/retscan.py
  IMAGE [TU.cpp ...]` (2026-11-09) compares the *constant return values*: for every `ret` it follows
  each path into the epilogue back to the last write of al/ax/eax (or fldz/fld1), and reports a
  function whose set of constant kinds (`0`, `1`, `-1`, small immediates) differs from the original's.
  `return false;` against the original's `mov al, 1` has no immediate, so sh3_audit does not see it
  (SH3Collisions: OnCollision, OnImpact, TerrainCollider::Collide; a function the original returns
  nothing from, i.e. `void`, shows as `ours ['0'] orig []`). Run sh3match on the TUs first; it uses
  their progress reports and each TU's build.json. A triage list: tail duplication, loop-entry flags
  and mis-measured extents give some noise; read each hit. Functions whose (our) mangled name returns
  void, and constructors/destructors, are skipped (sh3exe: 7 -> 3 hits, all checked as noise). Not
  followed: a value moved from another register (`mov al, bl`) and jumps to a shared epilogue past
  the scanned extent. Tests: tests/test_retscan.py.

## Scratch files and deletion (mandatory)
Keep working files in your own directory: `E:\SH3\build\tmp_<prefix>` (or a tracked
`re/tools` script if it is reusable). Never in the shared session scratchpad. Delete only files
you created, by exact name; never use wildcards (`rm *.py`, `*t10*`, ...) in a shared directory.
A wildcard cleanup in the shared scratchpad once deleted other agents' working files (2026-11-04).
