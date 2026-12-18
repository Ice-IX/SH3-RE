# Load times: the timing log and the late-binding index

The goal (user decision 2026-11-27, [GROUNDWORK.md](GROUNDWORK.md) section 5.3a; started 2026-12-17): shorter
loads, measured first. This document describes the measuring tool (`[Debug] LoadTimeLog`), the first change it was
built for (`[Stability] FixLateBindingIndex`, section 3) and what to run in the game (section 4).

## 1. `[Debug] LoadTimeLog`: what it records

`communitypatches.ini`:

```
[Debug]
LoadTimeLog=1
```

Off by default. With it on, `LoadTimes.log` is written next to sh3.exe, started anew at each game start and
appended to at the end of every load (the first frame after it) and when the game exits. Nothing in the game changes:
the records are kept in a private heap (`HeapCreate`, so even the game's own heap sees the same allocations) and are
only written to the file. With it off every hook is one test of a pointer or a flag.

Needs the Kernel.dll of this project (it owns the switch and the file); sh3.exe and FileManager.dll report to it
through Kernel's export `Sh3LoadTimeApi`, looked up with `GetProcAddress` (an original Kernel.dll: no log).

### The loads

| load | starts | its phases |
|---|---|---|
| game start | `CGameSim`'s constructor (game/scene.cpp) | `LoadObjectLibrary` (data/Library, data/Animations), `CSimData::Deserialize`, the units / crew AI / CGameInfo objects |
| mission or patrol start (mode 0), in-mission save (mode 3), multiplayer game (1), replay (2) | `CPageGame::ResetAlpha` (SH3/Pages/PageGame.cpp) | `CPageGame::LoadGame` > `CGameSim::LoadScene` (below), torpedo room / sound / first simulation step; the overlays + `EnterGame` + first pages; the map views; for a save **the message log replay (.sav) and the .isf** (Multiplayer command 0xcb) |
| `CGameSim::LoadScene` (inside the above) | | scene.dat/.sim/.dsd; `CGameInfo::LoadMission` (the campaign and mission files); `CMisUnitsConfig::Init`; the submarine interior; IntroCam and the sea / sky colours; `CTerrain::Clear, Reset`; `CCrewAI::Start`; **`SpawnUnits` (unit creation)**; `CTerrain::CreateSectors` |
| museum | `CPageMuseum::ResetAlpha` (SH3/Pages/PageMuseum.cpp) | `Setup3DView` > `LoadMuseumScene` (the phases of LoadScene that it has), the first `ShowUnit` |
| museum unit | `CPageMuseum::ShowUnit` when no load is open (choosing another ship) | |

A load ends at the **end of the first frame after its functions returned** (SH3/Main.cpp `DoFrame`), so the first
frame's own work (textures created on first use, ...) is part of it. Whatever is read between loads (the menus,
the career pages) is reported as "between loads" when the next load starts or the game exits.

### The files

Every file read through these places, with its time and size:

| kind | where | bytes | inner time |
|---|---|---|---|
| scene | Kernel `cAnswer::Load` (one .dat/.sim/.zon/.dsd/.cam/.anm/... file) | the chunks read | the late-binding passes it ran (below) |
| ini | FileManager `CIniFile::CreateIniData` (.cfg, .upc, ... read into an ini object) | characters read | |
| text | FileManager `CTextFile`, from `AssignFile` to its close (.mis, .cfg read word by word) | the read position at the close | the time spent in `NewLine` (the `fgetc` loop; the rest is the caller's parsing) |
| texture | Kernel `sTexture::Load` of a TGA (decode and upload) | the texture's memory | |
| read | FileManager `FileRead` | bytes read | |

A load's report sums them by kind and file extension and lists the 20 slowest files in full. A scene file's time
contains its passes and the textures it created; a text file's time contains everything the caller did between
opening and closing it.

### Late binding

Every `sRuntimeInstance::SolveLateBindings` call (Kernel/Runtime.cpp; 1.4b 0x10018720): the scene loader's full
pass at the end of each file (`cEngAnswer::Answer`, chunk 0/1, 1.4b 0x10007a08) and `Bind`'s single solve
(`Bind(..., solve = true)`, 1.4b 0x1001870b, e.g. every property reference of property.dll). Per load:

* the totals of the full passes and of the single solves: calls, time, pending bindings at entry (sum, maximum),
  resolved, lookups in a list (`FindBypID`, mode 0) and with `GlobalFind`, how many of them found nothing, and,
  when the index is on, how many objects the original search visits for them (exact: the index knows the place of
  every object in the search order) and the index builds;
* one line per full pass with the same numbers and the scene file it ended.

The visits are exact only for a pass whose every lookup went through the index (the search itself is not
instrumented, that would change the timed code). With `LateBindingCheck=1` every lookup does, so the run with the
check (section 4) gives the visits of every pass; its times are not representative (each lookup is made twice).

### The format (the field names; T = seconds, N = a count)

```
== load <n>: <kind> (mode <m>)  T s from the start to the first frame
phases:
  T s  CPageGame::LoadGame
    T s  CGameSim::LoadScene
      T s  scene.dat, scene.sim, scene.dsd
files by kind (N files):
  scene   dat    n N  bytes N  T s  (late binding T s)
  text    mis    n N  bytes N  T s  (NewLine T s)
slowest 20 files:
  T s  scene  N B  (inner T s)  <file>
late binding (sRuntimeInstance::SolveLateBindings):
  full   calls N  T s  pending at entry: sum N max N  resolved N  list lookups N (miss N)  global lookups N (miss N)
  once   calls N  T s  ...
  pass 1  T s  pending N -> N  resolved N  list N (miss N)  global N (miss N)  [visits N]  [index builds N objects N dirty N]  file <scene file>
```

## 2. Where the hooks are (developers)

| image | file | what |
|---|---|---|
| Kernel.dll | `Kernel/LoadTimes.cpp`, `LoadTimes.h` | the switches (read when Kernel.dll loads), the records, the report, `LoadTimes.log`; the export `Sh3LoadTimeApi` (the table `SH3LoadTimes`) |
| Kernel.dll | `Kernel/cServer/cServer.cpp` `cAnswer::Load` | one scene file (kind scene) and its late-binding time |
| Kernel.dll | `Kernel/TEXMGR_dx.CPP` `sTexture::Load` | a TGA texture (kind texture) |
| Kernel.dll | `Kernel/Runtime.cpp` `SolveLateBindings` -> `Kernel/LateBindIndex.cpp` | every late-binding call (section 1), and the index (section 3) |
| FileManager.dll | `FileManager/IniFile.cpp` (`CIniFile::CreateIniData`, `CTextFile` open / `NewLine` / close), `FileManager.cpp` (`FileRead`) | kinds ini, text, read |
| sh3.exe | `Stability/LoadTimeHooks.cpp` / `.h` (`LT_*` macros) | the loads and phases: `SH3/Pages/PageGame.cpp` (`ResetAlpha`, `LoadGame`), `SH3/Pages/PageMuseum.cpp` (`ResetAlpha`, `Setup3DView`, `ShowUnit`), `game/scene.cpp` (`CGameSim`'s constructor, `LoadScene`, `LoadMuseumScene`), `SH3/Main.cpp` (`DoFrame`: the end of a load) |

New export: Kernel.dll `Sh3LoadTimeApi` (re/tools/check_dll.py `ALLOWED_NEW_EXPORTS`); no other image exports
anything new. sh3.exe and FileManager.dll find it with `GetProcAddress(GetModuleHandleA("Kernel.dll"), ...)`.
The table is version 1; besides the hooks it has two members for the test harness only (`SetBindTestOrder`,
`BindCallback`, section 3).

## 3. `[Stability] FixLateBindingIndex` (KRN-71)

```
[Stability]
FixLateBindingIndex=1
```

Default 1 (the user, 2026-12-17, after the measurements of section 5). The entry: [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#krn-71).

**What the original does** (1.4b Kernel.dll, checked in the binary): `sRuntimeInstance::Bind` (0x100185c0) puts a
pending binding (an ID, where to write the object, which list to search, a callback) at the head of a list.
`SolveLateBindings` (0x10018720) walks that list; for each binding with both ID halves nonzero it searches the
binding's list (`FindBypID`, mode 0: the list's top level, `sAutoList::Sweep` 0x10018330 with
`sStdIDFinder::Message` 0x100187b0) or, without a list, `GlobalFind` (0x1000c870: `sObject`, `sGeometry`,
`sMaterial`, `sRuntimeInstance` global lists in this order, mode 1: each object, then its controllers, sub-objects
and, for an `sObject`, render controllers, depth first); the first object with the ID is written to the target;
when one was found, the callback runs and the binding is deleted, else it stays. Its two callers: the end of every
scene file (`cEngAnswer::Answer` 0x10007a08, a full pass) and `Bind` itself with `solve` (0x1001870b, the head
binding only). So every scene file ends with (pending bindings) linear searches of the world, and a binding whose
object comes in a later file is searched for at the end of every file until then.

**The index** (Kernel/LateBindIndex.cpp), our own design:

* per full pass and per list searched (each list head; GlobalFind's four lists together are one index): an
  open-addressing hash table from the ID pair to the object, built by walking the objects with the search's own
  functions (`Sweep`, the objects' virtual `SweepSubObjects`) and a collecting finder in place of
  `sStdIDFinder`, so the order is the search's by construction. The first object met with an ID is kept (the
  search stops there); objects without both ID halves are skipped (no binding can name them). Each entry keeps the
  object's place in the order, which gives the number of objects the search would have visited;
* lazily: a list is indexed at its third lookup since its last build (two lookups cost what they cost before);
  with `LateBindingCheck` at the first;
* the world must not change while an index is used. Within a pass only the callbacks change it, so after a
  callback every index is dropped (and built again on demand), except after Kernel's own `AssignBinding` (it calls
  `AddChild`, which links parent / child / sibling, never a searched chain or an ID; no class overrides it),
  `AddVisibleSector` (a plain record on the sector) and a `CloneGeometry` that cloned nothing. property.dll's
  callbacks and any other DLL's are treated as changing anything;
* where the bookkeeping is not cheap the original search runs: a pass called from a callback, `Bind`'s single
  solves, a ninth list in one pass, an index that cannot get memory;
* the memory is a private heap (the game's heap sees the same allocations), kept for the next pass;
* assumed, not checked at run time: no target slot is part of a searched structure (an object's `next`, ID or
  sub-object chains); `IsKindOf` and `SweepSubObjects` change nothing. `LateBindingCheck` would show a violation.

**`[Debug] LateBindingCheck=1`** (with `LoadTimeLog=1`): every lookup of an indexed pass is also made by the
original search; when they differ the search's object is used, the pass line shows `MISMATCHES n` and a line
`LateBindingCheck: <list or GlobalFind> ID <id>: the index gives <object> (object n of the search order), the
search <object>` is added to the load's report.

**The test** (src/tests/Kernel/run_lb_tests.py, in run_all as "Kernel late binding"): test_late_binding.cpp builds
worlds of tagged objects in the four global lists and two lists of its own, with sub-objects, controllers and
render controllers, many duplicate IDs, IDs set after construction, and bindings of every kind (list and
GlobalFind, with and without a target slot, Kernel's three callbacks, callbacks that create objects at a list's head
or as sub-objects, delete objects, change IDs, add bindings with and without `Bind`'s solve, bind a slot again),
in nine passes with new objects between them. Its trace (every callback in order with its object, the slots, the
pending list, the parent links, the visible sectors, the clones) must be the same with the switch off, on, on with
the log, on with the check, and off with the log; teeth: an index that keeps the LAST object of an ID
(`SetBindTestOrder`) must change the trace, and with the check it must be reported. Three seeds, both toolchains.
(Also tried once by hand: an index that is not dropped after the callbacks fails it.)

## 4. What to measure in the game

Use the native build (sh3.exe, Kernel.dll and FileManager.dll of this project) with `[Stability] Enabled=1`. Close
other programs that use the disk. Every start rewrites `LoadTimes.log`, so rename it after each run.

1. `communitypatches.ini`: `[Debug] LoadTimeLog=1`, `[Stability] FixLateBindingIndex=0`, `[Debug]
   LateBindingCheck=0`.
2. Warm-up run (not sent): start the game, open the museum, wait for the first ship, leave, load the save of
   step 3, wait until the 3D view is there, quit the game. (The first run after a reboot reads the files from disk;
   the next runs from Windows' cache.)
3. Run "off": the same as the warm-up: museum (wait for the first ship; choose two or three other ships, each is
   logged as "museum unit"), back to the menu, then load ONE heavy in-mission save (a harbour or a large convoy;
   always the same save), wait until the 3D view is there, quit the game. Rename `LoadTimes.log` to
   `LoadTimes_off.log`.
4. Run "check": `FixLateBindingIndex=1` and `LateBindingCheck=1`, the same steps. Rename to `LoadTimes_check.log`.
   Look for `MISMATCHES` / `LateBindingCheck:` in it: there should be none (if there are, stop and send it).
5. Run "on": `FixLateBindingIndex=1`, `LateBindingCheck=0`, the same steps. Rename to `LoadTimes_on.log`.
6. If there is time: "off" and "on" once more each (`LoadTimes_off2.log`, `LoadTimes_on2.log`), to see how much the
   times vary between runs. A new mission start (instead of the save) is welcome as a second load in each run.

Send back the log files and say which save (harbour, convoy, how many ships) and which mod (GWX, OneAlex, stock) it
was. The logs contain only times, counts and file names, mostly of the game folder; files read from the user's
profile (GameplaySettings.cfg under Documents) appear with their full path, which includes the Windows user name.

## 5. Measurements (the user, 2026-12-17)

A game start and a new patrol start (a Type VII), a GWX-based install with other mods, VS2022 build 98c22971:

| | FixLateBindingIndex=0 | =1 |
|---|---|---|
| game start, to the first frame | 17.26 s | 16.52 s |
| of it the late-binding passes (214) | 0.72 s | 0.17 s |
| patrol start, to the first frame | 14.57 s | 12.48 s |
| of it the late-binding passes (162) | 2.07 s | 0.42 s |
| of it CMisUnitsConfig::SpawnUnits | 6.62 s | 5.13 s |

Both runs resolved the same references (287 at the game start, 4 of 23,801 pending checks at the patrol start) with
the same lookup and miss counts. A run with LateBindingCheck=1 showed no MISMATCHES line. The default became 1.

Not yet measured: the museum. What the logs show is left: the textures (519 files, 8.4 s at the patrol start, of
which reading the files 0.04 s: decoding / mipmaps / creating them), the scene files (.dat, about 10 s, overlapping
the textures) and the submarine interior (5.2 s; NSS_Uboat7_CR.dat alone 3.2 s). The text parsing of section 5.3a
hypothesis 1 (fgetc) does not show: ini and text files take under 0.3 s per load.

