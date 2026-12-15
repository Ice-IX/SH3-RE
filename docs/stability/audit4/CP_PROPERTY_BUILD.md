# Audit 4: weather parameters, property.dll COL-70b/c, build changes, the two inis

Read-only audit, 2026-11-28, of every change since 6947a4d in: `EnvSim/CPEnvSim.cpp/.h`, `EnvSim/SEnvMgr.cpp`,
`CommunityPatches/CPInterface.cpp/.h`, `CommunityPatches/CommunityPatches.cpp/.h`, `property/property.cpp`,
the four relative-include sources, `camera/build.json`, `build.ps1`, `re/tools/cltmp.py`, the two
CommunityPatches tests, `dist/communitypatches.ini`, `dist/communitypatches_onealex.ini`, and
`re/archive/experiments/cpdll/envsim/wx_caves.py` / `wx_init.py`.

Nothing was built and the game was not run. What was run: `re/tests/test_no_absolute_includes.py` (2 passed),
a disassembly of OneAlex's `EnvSim.act` caves (read only), and scripts comparing the two inis with each other
and with the code's tables. `wx_caves.py` and the C++ test runners were read, not run (they need built images).

**Summary: nothing serious in the game code.** The weather code with the GWX defaults is the pre-aa3b293 code,
the OneAlex values match OneAlex's caves, the property loops are sound, and the inis agree with the code. The
one confirmed defect is in the build: a clone or output path that contains a space cannot link.

## Findings, most severe first

### 1. A clone / output / tooling path with a space breaks every link (build; confirmed by reading, not run)

`re/archive/tools/relink.py:298-300` (`run_link`), used by `build_exe.py:119`, `build_dll.py:271` and the Kernel build:

```python
f.write('"%s"\n' % x if ' ' in x and not x.startswith('/') else x + '\n')
```

An argument that starts with `/` is never quoted. `run_link` itself adds `/OUT:<out_exe>` and `/MAP:<...>`;
`build_dll.py:252` adds `/IMPLIB:<path>` and `:270` `/DEF:<path>`. All four carry the output folder, which by
default is `<clone>\build\sh3exe_cp_mod`.

Scenario: the clone is `C:\Users\John Smith\SH3` (or `-Out "D:\my builds\sh3"`). `link.rsp` holds
`/OUT:C:\Users\John Smith\SH3\build\...\sh3.exe` unquoted; link.exe splits a response file at white space, so it
takes `/OUT:C:\Users\John` and then tries to open `Smith\SH3\...` as an input (LNK1181 / LNK1104). All compiles
succeed first (cl gets its arguments as a list), so the failure comes late, at the first link.

`docs/BUILDING.md:120` says "any clone location and drive works", and 4de7bcc / 0934083 were made for exactly
that. The fault itself is older than this range; the junction-free build only makes it reachable from any path.

Smallest fix: quote every response-file line that contains a space, whatever it starts with
(`'"%s"\n' % x if ' ' in x else x + '\n'`; link.exe accepts `"/OUT:C:\a b\x.exe"`). Then add a test that calls
`run_link`'s writer with a spaced path. `build_sh3exe.py:167` (`static_lib`) already quotes its lines; its
`/out:` goes through the argument list, which is fine.

### 2. The shipped OneAlex configuration runs two code paths that no harness or test exercises (coverage; confirmed by reading)

`re/archive/experiments/cpdll/envsim/wx_caves.py`:

* `run_onealex(..., month_wrap=0)` has the parameter, but `main` (line 320) never passes it, so every run uses
  Stiebler's packed stamp. `dist/communitypatches_onealex.ini` ships `FixFoggyStormsMonthWrap=1`: the cycle on
  `GameHourCount` (CPEnvSim.cpp:200, 264) is never executed by any tool.
* The gate is written with `cycleRewind = 1` (line 141-143), but `advance()` only moves time forward and
  `last0` is at most the start stamp, so `now < d.lastChange` (CPEnvSim.cpp:265) is never true. The harness
  shows that the fix changes nothing when time moves forward; the rewind branch itself is untested. There is
  no original to compare with, but a self-check (step back, expect one change and `lastChange == now`) is
  missing.
* `wx_init.py` reads 0x14 bytes of the gate, so `foggyStormsCycleRewind` (+0x14) is not checked, and it patches
  every `StabOn` call to return 1: the `[Stability] Enabled=0` gating of the three stage-2 bytes is not checked.
* `FoggyStormsMinWind` and `FoggyStormsPolarMinWind` are used inline in `SEnvMgr.cpp` (1706, 2527); only the gate
  values are checked (`wx_init.py`), the call sites by reading. N3.md says so; it is correct as stated.

By reading, all of these paths are right (see "Checked and found correct"). The point is only that N3.md's
"0 differences" covers `FixFoggyStormsMonthWrap=0`, not the profile as shipped. N3.md does state the one
intended difference (no change at a month start).

Smallest fix: in `main`, a second OneAlex pass is not possible against the original with month_wrap=1 (the
stamps differ by design), so add a small self-test: our helper alone, month_wrap 0 and 1, time stepping
backwards with the rewind byte 0 and 1, asserting the change flag and `lastChange`.

### 3. FixFoggyStormsCycleRewind: every load of a save from before the last change re-rolls the weather at once (design consequence; confirmed by reading)

`CPEnvSim.cpp:265-268`. Scenario: OneAlex profile, a save at 10:00, a weather change at 14:00, the player dies
at 16:00 and reloads. `now` (10:00) < `lastChange` (14:00), so the first frame after the load makes a weather
change, on every such reload. The player can re-roll the weather by reloading, and the change that the save
"expected" at 14:00 comes at load time instead. Reloading a save made after the last change does nothing.

This is what the ini comment and the commit say ("changes at once"), and a freshly started process does the
same (`lastChange` = 0), so it is consistent and not a bug. It is listed because the alternative costs one line:
on a rewind set `d.lastChange = now` without a change (the next change then comes 18 to 19 hours after the
load, the same expectation as a random point in the cycle, and reloading cannot re-roll). A decision for the
user, not a defect.

Not spurious, checked: both stamp forms are monotonic in game time (the packed one jumps forward at a month or
year end but never goes back for 1938..2065; `GameHourCount` is real hours), so with either
`FixFoggyStormsMonthWrap` value the rewind fires only when the game time really is earlier: an older save, or
a new mission / career whose date is earlier than the last one played in this process. In those cases a change
at once is the intended result (without the fix the cycle would stand still for the whole difference, up to
years). A later mission or patrol gives `now - hours > last`, a change at once, with or without the fix, as in
OneAlex's file.

### 4. A zero game time in the first frame would give two weather changes in a row (needs a run; low)

`CPEnvSim.cpp:264-268`. If the SYSTEMTIME at `m_pRoot + 0x82c` is still zero in the first `Animate` of a
mission, `GameHourCount` returns -1440 (year 0, month forced to 1, day 0): with the rewind fix that is below
`lastChange` = 0, so a change is made and `lastChange` = -1440; the next frame with the real date makes a
second change. With the packed stamp (MonthWrap=0) year 0 gives 0x6E000000, a "future" stamp: without the
rewind fix the cycle would then never run again (OneAlex's file would have the same fault), with it there is
one extra change. I could not establish from the sources whether the time is always set before the first
`Animate`; the master branch above (SEnvMgr.cpp:2491-2523) already dereferences the mission objects, which
suggests it is. A log line or a breakpoint in one mission start settles it. No fix proposed unless the run
shows a zero.

### 5. build.ps1 leaves SH3_CLTMP_ANYLEN=1 (and the other SH3_ variables) set in the calling PowerShell session (low; confirmed by reading)

`build.ps1:474-486`. `$env:` assignments in a script change the process environment and stay after the script
ends. `cltmp.py` says "the matching / relink tools and re/tests leave it unset and keep the fixed TMP_LEN".
Scenario: `.\build.ps1`, then in the same window `python -m pytest re/tests` or a matching tool: cl's TMP has
any length and `SH3_UBI` is the clone's `src`, so pointer-ordered output and `__FILE__` strings differ and
byte comparisons report differences that are not there. The other variables were already left set before
4de7bcc; `SH3_CLTMP_ANYLEN` is new. Only matters for work on the v1.3 line from the same window.
Smallest fix: remember the previous values and restore them in the existing `finally`.

### 6. The built images carry the builder's clone path (note; confirmed by reading)

Since 4de7bcc `SH3_UBI` is the clone's `src`, so the `__FILE__` strings of headers (EngAlloc file names,
assertion texts) hold the lowercased absolute clone path in place of `e:\ubi_projects\...`. build.ps1's header
says so. A clone under `C:\Users\<name>\...` puts that name into every DLL that is then given to others.
Functionally harmless. If builds are published: build from a neutral path, or document it in BUILDING.md.

### 7. Documentation and test details (low)

* `docs/community-patches/N3.md:247` says "table size 158"; `test_cp_loader.cpp:75` checks 159 (the tenth key,
  FixFoggyStormsCycleRewind, came one commit later).
* `test_cp_loader.cpp:264` `TestOneAlexProfile` passes silently when the profile file is not found or argv[1]
  does not end in `.ini` (it prints a note and returns). A run from a folder without the profile reports
  success without having checked it. Its key-presence test uses `GetPrivateProfileStringA`, which reads a
  relative path from the Windows folder: with a relative `dist` path it would report every key as missing (a
  loud failure, not a silent one). It checks the weather set but not `FixFoggyStormsMonthWrap` /
  `FixFoggyStormsCycleRewind`, the two values N3.md discusses for this profile.
* `re/tests/test_no_absolute_includes.py`: the source test only matches `#include "X:\...`; the build.json test
  only looks for the text `ubi_projects`. Another absolute include folder (for example `E:\SH3\...`) in a
  build.json would pass. The `E:/tools/...` entries are legitimate (rewritten by `toolpaths.tool_path`).
* property.dll, older than this range (COL-70) but the same rule as COL-70c: with 1 to 3 stray bytes after the
  last record, the original list count included one more (zeroed, never loaded) element; the fixed loop
  (`property.cpp:307`, `(end - p) < 4` -> break) does not count it. COL-70c restored "counted as the original"
  for a record that overruns; this neighbouring case still differs by one zero element. Whether any shipped
  data file has such a tail is not known to me (MALFORMED_PROPERTY_DATA.md does not list one); plausible only.

## Checked and found correct

### Weather, GWX defaults against the code before aa3b293

* `RandomWeather` (SEnvMgr.cpp:1703-1709): `foggyStorms ? polar : 7.5f`; default 7.5f; no interface or switch
  off: 7.5f. `Animate` (2527): `foggyStorms && minWind > 0` then the gate's 3.0f: the old `3.0f` store, same
  place, every machine. Timer: `foggyStormsCycle` is 0 with the defaults, so the old two branches run unchanged.
  `CPEnvSim_OneAlexRainFog` is behind `foggyStormsVariant` (0).
* `CPEnvSim_StieblerWind`: with variant 0 the function is the old one with `72u` -> `(unsigned)rainFogHours`
  (72), `3.0f` -> `o->foggyStormsResetWind` (float 3.0 widened to the same double), and the two stamp
  expressions folded into `WeatherStamp` (identical selection). Same branches, same order, same byte accesses,
  same `double v`, no random draw. State: the new `lastChange` is appended at +0x14; the first 0x11 bytes and
  their initial values are unchanged.
* Gate: the four parameter fields are filled only when `foggyStormsWeather` is on, so with the switch off (or
  no interface, or `[General] Enabled=0`, where the options block is all zero) variant / cycle / minimum are 0
  and every new branch is dead. `FixFoggyStormsCycleRewind` goes through `StabOn()` like the other two stage-2
  bytes, so `[Stability] Enabled=0` turns it off; the nine parameters are not stability fixes and are not
  gated by it, which is right.

### Weather, OneAlex values against OneAlex's EnvSim.act (disassembled: 0x1000dc9e, 0x1000dcba, 0x10014a1b,
0x10014aac, 0x10014b04, 0x1000ddbe, 0x10009c17, 0x1002401d)

* Stamp helper 0x10014b04: `((year - 1938) & 0xff) << 24 | month << 16`, plus `(24 * day + hour) & 0xffff`,
  `sub eax, 0x12`, signed `jg` against +0x0C: `GameHourStamp` and `(int)(now - hours) > lastChange`.
* Cave 0x10014a36: byte test of the fog target, `inc dword count`, `cmp byte, 2 / jb`, `cmp dword, 5 / jb`
  (unsigned), `Random32 & 3` -> `fild` -> wind, three byte stores, then +0x0C = now. Ours: the same order and
  widths; `% 4` equals `& 3`. The cave's writes to +0x04, +0x10, +0x11 are never read back by OneAlex's code.
* Cave 0x10014aac: `wind > max` (`test ah, 0x41 / jne` skip), `Random32 & 15`, `fst` wind, raise to the
  minimum when below (`test ah, 5 / jp` skip), no maximum clamp: `OneAlexWind`.
* 0x10009c17 stores 0x40a00000 (5.0); 0x1000dc16 holds the original bytes (no forced minimum).
* Draw order: H.sie's timer draw (only when the timer is exactly +0.0), the calm wind, then the original
  rolls, the re-roll at the maximum clamp's place: the same in `Animate`.
* Call sites: the cycle replaces the timer test on the master only; `CPEnvSim_OneAlexRainFog` is the first
  statement of the master's change, with nothing between it and the cycle's return.
* Clamping: all nine keys have ranges in the table (CommunityPatches.cpp:145-153); `RainFogChanges` >= 1,
  both maxima 0..15, so `% (max + 1)` cannot divide by zero and the byte compare of the count (at most 100)
  cannot wrap. `FoggyStormsVariant` is reduced to 0 / 1 again in `PluginOptionsOf` and in `CPEnvSimInit`.
* Multiplayer: the cycle, the rain-fog rule and the wind rule run on the master only; a client takes the
  host's weather message. Only the forced minimum runs on every machine, and a client's minimum is not used
  for anything the client decides, so differing values cannot desynchronise the weather. The comment asking
  for equal values is the safe advice.

### CPPluginOptions

Offsets computed by hand from the header (pack 4): rainTime 0x40, variant 0x41, cycleRewind 0x42, pad 0x43,
changeHours 0x44, minWind 0x48, polar 0x4c, rainFogHours 0x50, resetWind 0x54, rainFogChanges 0x58, calm
0x5c, reroll 0x60, size 0x64; the compile-time size check and `TestLayout` agree, and `wx_caves.py`'s
`OPT_OFF` and `wx_init.py`'s block use the same offsets. One header for the exe and all plugins;
`CPFindInterface` refuses a smaller block (A2-CPK-14), so a mixed set of images turns the features off rather
than reading past the block. No stale 0x44 size constant is left in the sources, tools or tests.

### property.dll COL-70b / COL-70c (property.cpp:263-278, 300-330)

* `CArrayProp::LoadValue`, Enabled=1: entry needs more than 4 bytes left; the element is loaded with
  min(size, left - 4); a size above left - 4 returns; otherwise p advances by at most `left`, so p never
  passes the end and cannot wrap. Size 0 / size < 4 / size 4: return before any read. Element size exactly
  left - 4: loaded whole, p = end, the next round returns. 0xFFFFFFFC and any wrapping size: bounded load,
  return. More records than `m_nCount`: the rest ignored; fewer: return at the end. All as intended.
* `CAllocListProp::LoadValue`: fewer than 4 bytes left ends the count; a size above left - 4 counts that record
  and stops; otherwise the step is at most `left`. The count therefore equals the number of elements
  `CArrayProp` can touch, plus at most one zero-size or 4-bytes-left record that is allocated (zeroed) and not
  loaded, exactly as in v1.3. The allocation is `m_nElemSize * m_nCount` with the counted overrunning element
  included, and that element is loaded bounded: no write past the list.
* Valid data: every STAB_SEL / STAB_DO condition is false for a well-formed stream (size <= left - 4 at every
  record), so the calls and steps are those of v1.3 byte for byte. Enabled=0: the macros select the original
  expressions (`STAB_DO` is `if (StabOn())`), i.e. v1.3.

### Build

* No source file includes by an absolute path any more (test passes); the four changed includes resolve
  (`Utils/TRuntime.h` exists; `camera/build.json`'s `../Utils/` is relative to the build.json folder, which is
  cl's working directory, `sh3match._compile_tu`). Every relative include folder of every build.json exists.
* The remaining absolute entries in build.json files are `E:/tools/...` and `E:\tools\dxsdk_2003\Include`;
  `toolpaths.tool_path` moves both spellings below `SH3_TOOLS` (case-insensitive prefix, either slash), and
  build.ps1 lays the DirectX SDK out below `-Tools`. With `-Tools E:\tools` they stay as written.
* The modules the functional build imports (`build_exe`, `build_kernel`, `build_all_dlls`, `build_dll`,
  `build_cp`, `build_sh3exe`, `buildtus`, `sh3match`, `relink`, `cc`, `mkimplib`, `dll_recipes`, `cltmp`,
  `toolpaths`, `third_party`): the hard-coded `E:\SH3\...` / `E:\tools\...` strings that remain
  (`sh3match.ORIGINALS`, `ltcgmatch.VC7LIB` / `BUILD`, the two `show_obj` / `relink` default folders) are used
  only by the matching tools, not by `compile_tu` / `compile_gl` / `run_link` as the build calls them.
* `cltmp.make` with `SH3_CLTMP_ANYLEN=1`: length = root + tag + pid + 8 characters, so the "root too long"
  error cannot occur and the final assert holds; explicit `length` arguments (tests) are left alone. A TMP
  with spaces is fine for cl (arguments and environment, no response file).
* A drive other than E: and a long path: nothing in the changed code depends on the drive. cl 13.10 itself
  is limited to MAX_PATH; the deepest object paths add about 60 characters to the output folder, not checked
  further.

### The two inis

Both files have the same 314 keys in the same order, no duplicate. Every `[HSie]`, `[Stiebler]`, `[Tycho]`,
`[GWX]` (since 2026-11-29 `[Misc]`), `[General]` value of `dist/communitypatches.ini` equals the "GWX" default of the code's table (159
entries; `ScreenshotFolder` differs only by the C escape), and every `[Stability]` key equals its
`STAB_SWITCH` default, with no switch missing from the ini and none in the ini without a switch. The OneAlex
profile differs from the shipped file in 37 values; its weather set is Variant=1, ChangeHours=18, MinWind=0,
PolarMinWind=5.0, RainFogChanges=2, CalmWindMax=3, RerollWindMax=15, RandomFirstWeatherPeriod=1,
BadWeatherFix=0, as N3.md and the disassembly give them, all within the key ranges. The comments on the nine
keys and on FixFoggyStormsMonthWrap / FixFoggyStormsCycleRewind describe what the code does (including "the
count starts again after 5" and "only matters with FoggyStormsMinWind=0"). The non-weather OneAlex values were
compared for range and syntax only, not against OneAlex's own files.

### The tests

`TestLayout` checks every new offset and the size. `TestWeatherParams` writes a distinct value into each of
the five whole-number keys and checks that exactly that field of the block changes (memcmp of the rest), the
variant byte including an out-of-range 7, OneAlex's set through `Load`, and the numbers with the switch off.
`TestWeatherKeys` has nine malformed and nine out-of-range values with the expected defaults / clamps and the
warning counts. They test what they claim; the gaps are in finding 7.
