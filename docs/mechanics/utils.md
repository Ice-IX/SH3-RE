# Utilities (Utils.dll)

Utils.dll collects services shared by sh3.exe and the plugins: time compression, the realism
(gameplay) settings, language selection, named-float variable sets, object libraries, a
deferred-initialisation manager, memory streams, scene-graph and collision-geometry helpers,
the crash handler, and a small string class. Source:
`src/silenthunter_root/silenthunter3/src/Utils/` (umbrella header `Utils.h`; reconstruction
notes in `re/archive/docs/utils.md`). sh3.exe calls the exports through plain import thunks (no
`dllimport`). Logging (`WriteLog`, `Trace`) is compiled out in the shipped DLL: both are empty.

| Source file | Contents |
|---|---|
| `TimeCompr.cpp` | the time compression manager (`GetTimeComprManager`, `GetTimeCompr`) |
| `GameplaySettings.cpp`, `GameplaySettings.h` | realism settings (`GetGameplaySettings`) |
| `Language.cpp` | language slots, voice/lip-sync paths, `.dat` merging, per-object variable sets |
| `VarSet.cpp` | variable sets (`GetDefaultSet`, `NewVarSet`) |
| `ObjectLibrary.cpp` | object libraries by id |
| `InitManager.cpp` | `IManagerInit` / `IInit` |
| `DatStream.cpp` | `IDatRead` / `IDatWrite` memory streams |
| `ObjectUtils.cpp`, `Geometry.cpp` | `utl::` scene-graph and geometry helpers |
| `MiniDumper.cpp`, `Utils.rc` | crash handler and its report dialog |
| `CString.cpp` | `utl::CString` |
| `TRuntime.h` | runtime-class template used by the .act plugins (not by Utils.dll itself) |

## Time compression

One static manager object (`CTimeComprManager`, also a MessageNet object so that multiplayer
games can synchronise it: it serialises the compression and the limit as two big-endian
32-bit values). State, all as time factors (1.0 = real time, 0 = time stopped):

* `compression`: what the player asked for;
* `limit`: the highest compression allowed this frame;
* `limits[15]`: one limit per cause, loaded by sh3.exe from `main.cfg` section
  `[TIME COMPRESSION]` (keys = the cause names below; `CGameSim::LoadTimeCompression`). A
  missing key is read as -1 and stored as 0, since `SetCompr` clamps negative values to 0.

Causes (index, key): 0 TimeStop, 1 RealTime, 2 SoundEffects, 3 Particles, 4 3DRender,
5 LandProximity, 6 CriticalDamage, 7 CrewEfficiency, 8 HunterState, 9 PrayState,
10 RadioReport, 11 EnemyDetected, 12 AirEnemyDetected, 13 CharacterAnim, 14 Maximum.

Per frame:

1. Game code calls `SetTimeCompr(cause, 1.0)` for every situation that applies (e.g. a radio
   report, an enemy detected, the 3D view active). Each call lowers `limit` to
   `min(limit, limits[cause])` (cause 18: to the given factor) and clamps `compression` to the
   limit. So the most restrictive active cause wins, and the compression drops immediately.
2. The end-of-frame call (slot 11, from the scene update) notifies the listeners
   (`ITimeComprListener`, e.g. sh3.exe's pause handling) when the compression changed to or
   from 0, then resets `limit` to `limits[14]` ("Maximum") for the next frame.

Player commands (slot 6): 0 stop (compression 0), 1 real time (1.0), 16 double, 17 halve.
Doubling and halving work on the integer part: doubling from 0 gives 1, halving 1 gives 0
(time stop); doubling is capped by the current limit. Command 18 computes
`min(0, max(compression, value))` as compiled, which can never exceed 0 (looks unintended).
`IsLimited()` is true while the compression is below the limit. The manager also stores the
frame time sh3.exe passes in (slot 9) for other modules to read (slot 10).

## Gameplay (realism) settings

17 switches (ints at +0x00, +0x04, ...), in this order: 0 LimitedBatteries,
1 LimitedCompressedAir, 2 LimitedO2, 3 LimitedFuel, 4 RealisticVulnerability,
5 RealisticRepairTime, 6 RealisticShipSinkingTime, 7 ManualTargetingSystem (+0x1c),
8 NoMapUpdate (+0x20), 9 RealisticSensors (+0x24), 10 DudTorpedoes, 11 RealisticReload,
12 NoEventCamera, 13 NoExternalView, 14 NoStabilizeView, 15 NoNoiseMeter,
16 NoWeaponOfficerAssist. sh3.exe and the plugins read the `GameplaySettings` fields directly;
pages that name a switch by number or offset use this order.

Files (both plain ini files, see filemanager.md):

* `Data/Cfg/GameplaySettings.cfg` in the game folder: the presets `[Easy]`, `[Normal]`,
  `[Hard]`, `[Realistic]` (switches as true/false), `[RealismPercentage]` with one weight per
  switch (`<Switch>RealismPercentage`, integer), and `[MiscSettings]`.
* `<user path>/Data/Cfg/GameplaySettings.cfg` (user path = `<My Documents>\SH3`): the player's
  `[Current]` switches and `[MiscSettings]`.

Behaviour:

* `Init` (sh3.exe start-up) loads the weights, then the player's `[Current]` switches and
  misc settings. On the first run (no player file) the `[Normal]` preset is loaded and saved as
  the player's `[Current]`.
* The **realism percentage** shown to the player is the sum of the weights of the enabled
  switches (`GetCurrentRealismPercentage`).
* `[MiscSettings] AlwaysAutotargeting` holds five comma-separated integers: warships,
  merchants, U-boats, aircraft, land targets. The player's value is used, or the default file's
  when the player's is empty.
* The settings are saved at DLL unload (the static object's destructor) and when the game calls
  `SaveCurrentSettings`.
* One float (+0x9c, 6000 at start, set to 4500 by sh3.exe's terrain code) is compared with
  distances by EventCamera (10 x distance against the value minus 2000): some range, meaning
  not established.

## Languages

Three language slots, set by sh3.exe from `main.cfg [SETTINGS]`: 0 `TextsLanguage`,
1 `VoicesLanguage`, 2 `KeybLanguage`. Codes 0, 1, 2 map to "en", "de", "fr" (`GetLanguageStr`;
anything else gives "en").

Setting the voice language (slot 1), when it changes (or the first time), and once both the
scene loader and the runtime object with class id 0x365a358c exist (presumably the speech
manager):

1. `data/cfg/Localization.cfg`: `[Speech] <code>` gives the voice folder (`GetVoiceShortPath`),
   `[LipsSync] <code>` the lip-sync folder;
2. message 0xe0b3da34 is sent to that object (presumably "reload voices");
3. every `*.dat` file of the lip-sync folder is merged into the scene through sh3.exe's loader
   (`IEngLoader::MergeDatFiles`, the loader's `LoadQuiet`).

## Variable sets

Named floats (`std::map<std::string, float>`, case-sensitive names). There is one global set
(`GetDefaultSet`), free-standing sets (`NewVarSet`), and one set per object, created on demand as
a hidden sub-object (`GetLocalVarsFrom(obj)`; class id 0x1ea5ab94, it answers message 0x6179b7b4
with the set). Operations: set, get (0 when missing), equality test, remove, and a range test
which, as compiled, is true only for `v >= max(lo, hi)` (probably meant `lo <= v <= hi`).
Users include StateMachineCtl's variable actions (StateMachineCtl/VarActions.cpp) and sh3.exe.

## Object libraries

Maps from a 32-bit id to an `sRefTarget` (`GetLibrary(id)`): one permanent default library
(id 0x2ab52f64) plus libraries made with `CreateLibrary`/`DeleteLibrary`. A library owns its
objects (`Add` refuses a taken id and optionally deletes the rejected object; `Remove` and
deleting the library destroy them).

## Deferred initialisation (IManagerInit)

Objects implementing `IInit` register under a group id with a number of tries
(`Register(obj, id, tries)`). Initialising a group calls `Init()` on every member not yet
initialised, in rounds: each failure costs a try, and rounds repeat while a failed member has
tries left. This allows members that depend on each other to succeed in any order. Objects
that run out of tries simply stay uninitialised. A second call de-initialises a group
(`IInit` slot 1); clearing the manager calls slot 2 on every object.

## Memory streams

`IDatRead::NewDatStream(data, size)` reads from a caller buffer (`Read`, `Skip`, `ReadString`
for 0-terminated strings). `IDatWrite::NewDatStream(data, size)` writes into a growing heap
buffer (starts at 64 bytes, doubles) and keeps the caller's pointer and size variables up to
date. `Reserve(src, n)` leaves an n-byte hole that is filled from `src` when the stream is
flushed or released, e.g. for a header whose contents are known only at the end (at most 32
holes).

## Scene-graph and geometry helpers (namespace utl)

* `FindCtl(obj, classId, recursive)`, `FindSubObjectByName` (exact name, depth first),
  `FindSubObjectByInstance`.
* `FadeObject(obj, alpha)`: sets the alpha of every material in the object's subtree; a material
  shared with other geometry is first replaced by a private clone, so only this object fades.
* `CloneObject(src, parent, pos)`: deep copy under a new parent, optionally at a local position.
  An object in the hierarchy that answers message 0x134ec827 may substitute what is cloned.
* `FullHSweep::Sweep(root, finder, flags, mode)`: hierarchy walk asking the object itself
  (mode bit 1) and/or its sub-object, controller and a third list (bits 2, 3, 4).
* `ComputeBoundingSphere` / `ComputeBoundingBox`: over the visible geometry of a hierarchy, in
  the root's space. The box starts as the empty box at the origin, so it always contains the
  root's origin; the sphere merge copies a sub-object's sphere untransformed when it encloses the
  running sphere (as compiled).
* `Solve3x3System` (Cramer's rule; fails for |det| < 1e-30).
* `GetDistance` point-segment (returns the distance with a direction output, the squared
  distance without) and point-triangle (Voronoi regions of the triangle; closest point and
  direction).
* `IntersectBBwithBB`: oriented-box test by separating axes (Eberly's method); each box is an
  axis-aligned box in its own transform's space.
* `IntersectSphereWithBB`: clamps the centre into the box and compares squared distances.
* `IntersectSphereMesh`: sphere (in geometry space) against a mesh of at most 1024 vertices;
  triangles entirely beyond the radius on one axis are skipped; the closest triangle closer than
  the incoming `dist` wins.

## Crash handler

`InitMiniDumper(appName)` installs an unhandled-exception filter once. On a crash it loads
`DBGHELP.DLL` (the copy next to the executable first), writes `<exe folder>\<appName>.dmp`
(MiniDumpNormal) and shows a report dialog (comments, recipient address, build label). An
optional `CrashReport.cfg` next to the executable (`[MiniDumpReport] Email=`, `Label=`)
overrides the built-in recipient and label. On OK the dump is mailed through Simple MAPI
(`mapi32.dll`); a message box reports the outcome. Which image calls `InitMiniDumper` in the
shipped game is not established here.

## utl::CString

A heap string with a capacity (buffer size including the terminator; it only grows), virtual
assignment and append operators, and comparisons by strcmp (pointer comparison when a buffer is
null). The `CString(int size)` constructor passes memset's value and count swapped, as in the
original, so the buffer is not cleared.
