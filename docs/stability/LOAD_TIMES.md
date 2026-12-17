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
through Kernel's export `SH3_LoadTimeApi`, looked up with `GetProcAddress` (an original Kernel.dll: no log).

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
| scene | Kernel `cAnswer::Load` (one .dat/.sim/.zon/.dsd/.cam/.anm/... file) | the chunks read | the late-binding passes it ran (section 2) |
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

Without the index the visits are not counted (that would change the timed code); run once with the index on to get
them for the same load (section 4).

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
