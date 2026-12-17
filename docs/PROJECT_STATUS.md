# Project status

## The state of this branch (SH3-Modernization, 2026-12-17)

The rest of this page, from "The byte-identical reconstruction" on, describes the **byte-identical
reconstruction** as it stood on 2026-11-20 (the line that ends in tag `v1.3`); its numbers are that line's and
were not measured again since. This branch is stage 3 of the roadmap
([modernization/STAGE3_PLAN.md](modernization/STAGE3_PLAN.md)):

* **Stage 1 (tag `v1.3`): all 27 DLLs and plugins built from source**, functional builds, not byte-identical;
  per image the interface check passes and every function was byte-identical or recorded as functionally equal
  ([dll-rebuild/DLL_OVERVIEW.md](dll-rebuild/DLL_OVERVIEW.md)). This includes `Intro.dll` (27 functions), which
  the note below the per-image table still calls "not reconstructed", and `Multiplayer.act`, whose ubi.com lobby
  is a stub.
* **Stage 2 (branch `SH3-Premodernization`, tags `v2.0`-`v2.2`), carried over:** the original game's crash, hang,
  corruption and gameplay bugs fixed, each switchable ([stability/](stability/README.md)); the community patches
  with their plugin-side features in our own plugins (the "temporary: through GWX's own patched plugins" row below
  is the state of the older branch `SH3-Community-Patches`); the display code. The byte-identical `sh3.exe` and
  the GWX-compatible mode ended with tag `v1.3`.
* **Stage 3a, done: Visual Studio 2022, x86.** All 28 images build with the pinned VS2022 toolset and the current
  CRT ([BUILDING.md](BUILDING.md#visual-studio-2022-build), [modernization/STAGE3A_WORKPLAN.md](modernization/STAGE3A_WORKPLAN.md)).
  The 2003 toolchain's build still works and is the tests' reference.
* **Stage 3b, in progress.**
  * Done: SSE2 floating point in every image with our own math library (sh3libm, from musl 1.2.6);
    `double` intermediates where a test showed a change from 1.4b.
  * Done: the cleanup (C0-C10) of the byte-matching devices, fixed-offset accesses turned into members,
    one declaration per class, and the matching tools moved to `re/archive/` ([cleanup/CLEANUP_WORKPLAN.md](cleanup/CLEANUP_WORKPLAN.md)).
    Open: the in-game check of the crew screens after C6 (the crew data rebuilt as one object).
  * Done (2026-12-17): C11, the last fixed offsets (property-table literals, offset macros, raw reads, view structs)
    are members, `offsetof` or typed structures (counts: `python src/tests/cleanup/inventory.py`, all 0). Open: one V3
    in-game comparison with the user.
  * Done (2026-12-17): C12, the placeholder member names (m_x1C, m_n1C ...: about 3,000 uses) named from evidence in
    the original binaries; fields nothing uses are m_unused_XX / _pad_XX; the state dump reads by member, six keys
    renamed with a map the compare tools apply (docs/modernization/WP8_STATEDUMP.md). What the inventory still counts
    are real names its patterns match (m_aa, m_p1 ...). The first in-game ArgLog recording (T2) is replayed by K7.
  * Done (2026-12-17): `Sound.act` uses libogg 1.3.6 / libvorbis 1.3.7 and dr_mp3 0.7.4 instead of 1.4b's
    libogg / libvorbis 1.0 and mpglib port ("Out of scope" below still calls the decoders a library that cannot
    be rebuilt); src/silenthunter_root/silenthunter3/src/Sound/THIRD_PARTY.md.
  * Next: the snapshot save format. Until then this build does not load saves made at sea by the original game
    or the stage-2 builds.
* **Tests** ([modernization/TEST_PLAN.md](modernization/TEST_PLAN.md)): about 80 suite runs over both
  toolchains (`src/tests/run_all.py`), all passing: native unit tests, emulated differentials of our functions
  against the original binaries, invariants, layout and file-format checks, the switches' on / off behaviour.
  The coverage list is [src/tests/invariants/CHECKLIST.md](../src/tests/invariants/CHECKLIST.md). The record /
  replay tests (T2) wait for a recording from a play session.
* **Stage 3c, next: x86_64**, with saves that the x86 and x64 builds both read. After it: a new renderer.
* The per-image counts below are those of 2026-11-20 (today's `progress.py` numbers were recorded on
  2026-11-30: sound 264 annotated / 214 MATCH / 50 DIFF, sh3sim 999 / 731 / 268, sh3controllers 575 / 538 / 37,
  envsim 318 / 268 / 50, sh3collisions 543 / 433 / 110, cameramanager 62 / 58 / 4, statemachinectl 159 / 152 / 7,
  intro 27 / 27 / 0; every DIFF recorded FUNC-EQ except one of SH3Sim's).

## The byte-identical reconstruction (state of 2026-11-20)

Every number below comes from the project's own tools and reports,
listed under [Sources](#sources). Where a number could not be checked it is marked *(unverified)*.

## What this project is

This is a reconstruction of the C++ source of **Silent Hunter III 1.4b**: the game executable
`sh3.exe` and the game's own DLLs and `.act` plugins. The aim is source that the original toolchain
compiles **byte for byte** into the shipped binaries. The toolchain was identified from the Rich
headers: Visual C++ .NET 2003, `cl` 13.10.3077 and `link` 7.10.3077, with the February 2003 Platform SDK
and the VC 7.1 CRT (`msvcrt.lib`, `msvcprt.lib`, `atls.lib`).

`sh3.exe` is the main target, and it is the most complete. The engine DLLs and plugins are further
behind (see the [per-image table](#per-image-function-counts)).

The target of record for `sh3.exe` is the **vanilla 1.4b** image. The installed copies used during
development were modded or DRM-wrapped, so the vanilla bytes were reconstructed and cross-checked
(`re/archive/tools/mkvanilla_sh3exe.py`). Patches applied by mods (for example the H.sie patch layer used by
GWX) are kept as a separate patch layer and are never rebuilt as game source. The branch
`SH3-Community-Patches` re-implements them as switchable source on top of the reconstruction, without
touching the byte-identical build ([below](#branch-sh3-community-patches)).

## Out of scope

* **`sh3.dll` is StarForce's `protect.dll` (copy protection).** It is not game code and is not
  reconstructed. The project does no DRM work of any kind: no StarForce or SteamStub analysis, no
  unwrapping, no circumvention.
* **No game files are in the repository**: no executables, DLLs, `.act` files or game data. A build
  needs a legally owned installation of the game, from which the original images are read for
  comparison. The root `.gitignore` is a whitelist: only `src/`, `re/tools/`, `re/tests/`,
  `re/archive/layouts/`, `re/archive/docs/`, `docs/`, `dist/` and a few root files are tracked. Analysis exports, build output,
  patch data and the game binaries stay out.
* Third-party code in the images that cannot be rebuilt from source with this toolchain (for example
  the VC6-built Ogg Vorbis / EAX libraries inside `Sound.act`, and the ubi.com SDK in
  `Multiplayer.act`) is treated as a library, not as reconstruction work (`re/archive/docs/act-plugins.md`,
  `re/archive/docs/multiplayer.md`).
* `hsie.act` (mod code built with MinGW) and the GWX palette file `Terrain.act` are not game
  binaries (`re/archive/docs/act-plugins.md`).

## How a match is proven

There are three levels of proof. Each is stricter than the one before.

1. **Function level: `re/archive/tools/sh3match.py <TU.cpp>`.** It compiles one translation unit with the
   original compiler and the TU's flags from `build.json`. Then it compares every annotated function
   (`// FUNCTION: SH3 0x...` / `// STUB: ...` comments in the source) with the original image. For a
   **MATCH** the code bytes, every relocation target and the data the function references must all be
   identical. The result is written to `re/progress/<image>/<TU>.json`, and
   `re/archive/tools/progress.py <image>` totals these reports. That script also checks that no two TUs bind
   one symbol to different addresses (a `CONFLICT`).
2. **Image level, hybrid relink: `re/archive/tools/relink.py re/archive/layouts/<image>.py`.** It links the compiled
   objects together with *blobs* (verbatim original bytes, with their recovered relocations) for the
   code that is not yet reconstructed. It uses link 7.10 and the real libraries, then diffs the result
   against the original image. As TUs are reconstructed, they replace blob ranges ("full members"), and
   the image must stay identical. For several plugins there is also a `<image>_src.py` layout, which
   links compiled source only.
3. **From-source build (`sh3.exe`): `re/archive/tools/fullarray.py` with the from-source options.** It links
   `sh3.exe` from every TU's compiled object, with **no original byte**, and compares the result
   section by section (`re/archive/tools/fromsource_compare.py`). This build is described
   [below](#the-from-source-sh3exe).

A function that is not a MATCH is a **DIFF**: it compiles, but its bytes differ. A **STUB** annotation
marks a function whose source is written but not yet matched. **FITTED** marks a code-neutral device
that only steers the compiler's or linker's choices (see [FITTED_AND_UNMATCHED.md](FITTED_AND_UNMATCHED.md)).
By the user's decision of 2026-11-11, a MATCH that needs a *large* FITTED device still counts as a
MATCH. Such matches are listed in `re/archive/tools/data/pinned_matches/<image>.json`, and `progress.py`
reports them on a separate line.

## sh3.exe

### Functions

`python -I re/archive/tools/progress.py` (2026-11-20):

| | functions | bytes of code |
|---|---|---|
| annotated functions | 3,970 | 1,128,749 |
| **MATCH** (byte-identical, relocations and data references checked) | **3,945** | **1,034,323** |
| of which match only through a large FITTED device (pinned) | 12 | 45,588 |
| not matched (DIFF) | 25 | 94,426 |
| CONFLICTs | 0 | |
| ALIAS entries (one address, several names; informational) | 88 | |

`sh3.exe`'s `.text` is 1,163,146 bytes. The annotated functions cover all of the game code. The
rest of `.text` is the statically linked CRT / ATL code, the import thunks and padding. All 161 TU
report files of `sh3.exe` are in `re/progress/sh3exe/`.

Every one of the 25 DIFF functions has **the original's exact length**. Each was checked for the same
behaviour: same calls in the same order, same stores, constants and branch structure, with only
register allocation, frame-slot or instruction-order differences. The functions and their check
records are in [FITTED_AND_UNMATCHED.md](FITTED_AND_UNMATCHED.md#b-the-25-sh3exe-functions-that-are-not-byte-identical).

### Hybrid relink

The default hybrid relink (`re/archive/layouts/sh3exe.py`, test `re/archive/tests/test_relink_sh3exe.py`) differs
from the vanilla image in **951 bytes** (`KNOWN_RESIDUE`): only the IAT / INT slot order and the
IAT operands that follow from it. It has 13 ICF fold groups and none of them is flipped (it needs
the FITTED ICF steering nodes, see below). The last relink reports **1,036,781 of 1,163,146 `.text`
bytes (89.14 %) built from source**: 1,032,037 bytes of spliced MATCH functions, plus the full
members (TUs linked whole), whose `.text` is 174,706 bytes. Handover fableL23 records 52 full
members; the layout's current comment refers to a 56-member set *(count unverified)*.

### The from-source sh3.exe

The from-source build is the most complete result. It is in `build/fromsource2/` (a build output,
not tracked). `re/archive/docs/sh3exe-link.md` has the full recipe in handovers *opus-build1* (2026-11-19)
and *rdataA* (2026-11-20).

* **Inputs.** link 7.10.3077 links the 159 compiled objects of the current tree, the real
  `msvcrt.lib` / `oldnames.lib` / `msvcprt.lib` / `atls.lib`, the engine import libraries generated
  from the reconstructed headers, and a `.rsrc` compiled from `SH3/sh3.rc`. No blob, no gap filler
  and no absolute filler symbol is used: no byte of the original enters the image. There are 0
  unresolved symbols and 0 link errors.
* **Layout.** The file size (1,331,200 bytes), entry point, image base, subsystem, section table
  (VAs, virtual and raw sizes), data directories (IMPORT, LOAD_CONFIG, IAT, RESOURCE), the 18 import
  DLLs and their 651 names, and the resources are all the same as the original's.
* **Every function is at its original address.** All 3,968 annotated (address, name) rows in the
  comparison are at sh3.exe's address. 3,966 are found by name. The other 2 are reached through their
  ICF fold survivor (identical bytes, link keeps the other name): `operator new` 0x403de0 and
  `TVector<CUnitGroup*>(long)` 0x4bc3c0. The comparison has 3,968 rows against progress.py's 3,970
  annotated functions; the reason for the difference of 2 was not determined *(unverified)*.
* **`.rdata`**: the whole `.rdata` group is **byte-identical**, and so are `.rdata$r`, `.sxdata`,
  `.rtc`, `.xdata$x` and `.idata$2/$3/$6` (the hint/name table included). **538 differing bytes are
  left**: `.idata$5` (IAT) and `.idata$4` (INT), 269 + 269 bytes. This is the slot order of the
  imports inside 9 of the 18 DLLs. It depends on the imports that the original link pulled and then
  discarded, which the shipped image does not show.
* **`.data`** (0 differing bytes) and **`.rsrc`** (0 differing bytes) are identical. `.bss` has the
  original start and size.
* **`.text`**: 51,211 differing bytes, all of them explained:
  * 49,722 bytes in the 25 equal-length DIFF functions (49,446 of them non-address bytes);
  * 1,402 bytes in 771 MATCH functions, all of them operands that hold IAT slot addresses (they follow
    from the permuted IAT);
  * 87 bytes outside functions (thunk and CRT operands).

  No MATCH function differs in any byte other than an address operand.
* **Header**: the TimeDateStamp is the link time (0x42ae9b3e in the original). The comparison also
  records the `.rsrc` section flags as writable (0xc0000040 against 0x40000040, from cvtres). The file
  differs in 51,874 bytes in total. That leaves 125 header bytes, which `compare.json` does not break
  down *(the Rich header's share is unverified)*.
* **Test readiness.** A player can test this build only on a copy of the game folder.
  `re/archive/docs/sh3exe-link.md` (opus-build1) lists what to exercise and what breaks by design: exe patches
  that work by file offset or data address, such as GWX's patched exe.

The from-source build depends on FITTED link devices: the `/ORDER` file, generated import thunks,
`--rdata-comdat`, `--pull-refs`, the section-order device and alias names. They are described in
[FITTED_AND_UNMATCHED.md](FITTED_AND_UNMATCHED.md#c-link-level-fitted-devices-of-the-from-source-build).
None of them puts an original byte into the image.

## Per-image function counts

`python -I re/archive/tools/progress.py <image>` (2026-11-20) for every `image` named in a
`src/**/build.json`. The counts are **annotated functions**, the functions that have a source
annotation and a sh3match report. For the larger plugins this is not yet every function in the
image: the "survey" column is the rough function count from `re/archive/docs/act-plugins.md` (byte scan,
about +/-25 %, CRT included) or the image's own doc. "Pinned" counts the matches that need a large
FITTED device; only `sh3exe` keeps such a list. "Relink" is the last differing-byte figure recorded
in the image's test or doc. It is not re-run for this page, so treat it as *as recorded*.
Since 2026-11-20 `progress.py` skips reports whose TU source no longer exists and counts a /GL TU
once, by its `.ltcg.json`; this corrected kernel (1,009 / 754 before), statemachine (148 / 147) and
filemanager (263 / 254). A DIFF function recorded as functionally equal (reviewed and/or
emulation-tested, `re/archive/tools/data/func_eq/<image>.json`) stays a DIFF here; `progress.py` lists it on a
separate **FUNC-EQ** line (kernel, 2026-11-20 after packages K1-K7 and kfinal: all 71 DIFF functions
FUNC-EQ, MATCH + FUNC-EQ 574/574; [KERNEL_ASSESSMENT.md](dll-rebuild/KERNEL_ASSESSMENT.md) section 9).

| image | file | annotated | MATCH | DIFF | MATCH bytes | DIFF bytes | survey | relink as recorded (differing bytes) | doc |
|---|---|---|---|---|---|---|---|---|---|
| sh3exe | sh3.exe | 3,970 | 3,945 (12 pinned) | 25 | 1,034,323 | 94,426 | | from source: 538 `.rdata` + 51,211 `.text` (above); hybrid 951 | [sh3exe-link.md](../re/archive/docs/sh3exe-link.md) |
| drawlib | DrawLib.dll | 81 | 81 | 0 | 6,843 | 0 | | **0 (byte-identical)** | [drawlib.md](../re/archive/docs/drawlib.md) |
| property | property.dll | 86 | 86 | 0 | 9,364 | 0 | | 1 (`.reloc` VirtualSize) | [property.md](../re/archive/docs/property.md) |
| statemachine | StateMachine.dll | 74 | 74 | 0 | 5,970 | 0 | | 421 | [statemachine.md](../re/archive/docs/statemachine.md) |
| missionengine | MissionEngine.dll | 21 | 20 | 1 | 4,477 | 309 | | 137 (all in GetInGameTime) | [missionengine.md](../re/archive/docs/missionengine.md) |
| movietex | movietex.act | 31 | 30 | 1 | 3,113 | 3,196 | 39 | 50 (all in Action) | [movietex.md](../re/archive/docs/movietex.md) |
| bezierwaypoint | BezierWaypoint.act | 50 | 48 | 2 | 3,692 | 352 | ~65 | 857 | [bezierwaypoint.md](../re/archive/docs/bezierwaypoint.md) |
| messagenet | MessageNet.dll | 124 | 122 | 2 | 5,628 | 1,418 | | bound 7,463 | [messagenet.md](../re/archive/docs/messagenet.md) |
| anim | anim.act | 68 | 66 | 2 | 4,596 | 1,783 | ~88 | 3,220 | [anim.md](../re/archive/docs/anim.md) |
| filemanager | FileManager.dll | 232 | 230 | 2 | 24,347 | 1,459 | | 595 | [filemanager.md](../re/archive/docs/filemanager.md) |
| lipssync | LipsSync.act | 132 | 129 | 3 | 10,462 | 1,083 | ~101 | 10,665 | [lipssync.md](../re/archive/docs/lipssync.md) |
| eventcamera | EventCamera.act | 88 | 84 | 4 | 6,930 | 3,657 | ~99 | 11,495 | [eventcamera.md](../re/archive/docs/eventcamera.md) |
| cameramanager | CameraManager.act | 62 | 55 | 7 | 4,946 | 213 | ~86 | 4,513 | [cameramanager.md](../re/archive/docs/cameramanager.md) |
| camerabehavior | CameraBehavior.act | 380 | 373 | 7 | 35,860 | 2,826 | ~461 | hybrid 0; from source 58,916 | [camerabehavior.md](../re/archive/docs/camerabehavior.md) |
| statemachinectl | StateMachineCtl.act | 159 | 151 | 8 | 14,244 | 1,048 | ~201 | 23,644 | [statemachinectl.md](../re/archive/docs/statemachinectl.md) |
| particles | Particles.act | 48 | 40 | 8 | 18,170 | 16,418 | ~73 | 41,966 | [particles.md](../re/archive/docs/particles.md) |
| sh3sound | SH3Sound.act | 192 | 182 | 10 | 23,276 | 10,287 | ~238 | 45,873 | [sh3sound.md](../re/archive/docs/sh3sound.md) |
| multiplayer | Multiplayer.act | 1,134 | 1,119 | 15 | 118,681 | 4,543 | ~2,300 | hybrid 1,165; from source 185,216 | [multiplayer.md](../re/archive/docs/multiplayer.md) |
| utils | Utils.dll | 201 | 186 | 15 | 17,955 | 7,423 | ~185 | 7,338 | [utils.md](../re/archive/docs/utils.md) |
| effectmanagers | EffectManagers.act | 105 | 88 | 17 | 7,564 | 2,827 | ~166 | 14,772 | [effectmanagers.md](../re/archive/docs/effectmanagers.md) |
| simdata | SimData.dll | 747 | 727 | 20 | 81,846 | 9,355 | | 86,990 | [simdata.md](../re/archive/docs/simdata.md) |
| sh3controllers | SH3Controllers.act | 575 | 535 | 40 | 46,259 | 25,011 | ~661 | hybrid 813; from source 112,697 | [sh3controllers.md](../re/archive/docs/sh3controllers.md) |
| sound | Sound.act | 229 | 188 | 41 | 17,762 | 12,856 | ~510 | hybrid 3,734; from source 145,205 | [sound.md](../re/archive/docs/sound.md) |
| envsim | EnvSim.act | 318 | 264 | 54 | 35,070 | 39,710 | ~368 | hybrid 563; from source 105,870 | [envsim.md](../re/archive/docs/envsim.md) |
| kernel | Kernel.dll | 574 | 503 (+71 FUNC-EQ) | 71 | 58,522 | 49,825 | 1,204 (Ghidra) | hybrid 410; default 109,348; functional from source: checks pass, every DIFF FUNC-EQ (`build_kernel.py`; in-game test pending, [KERNEL_TEST.md](dll-rebuild/KERNEL_TEST.md)) | [kernel.md](../re/archive/docs/kernel.md), [KERNEL_ASSESSMENT.md](dll-rebuild/KERNEL_ASSESSMENT.md) |
| sh3collisions | SH3Collisions.act | 543 | 424 | 119 | 29,476 | 55,415 | ~645 | hybrid 674; from source 135,920 | [sh3collisions.md](../re/archive/docs/sh3collisions.md) |
| sh3sim | SH3Sim.act | 978 | 715 | 263 (1 MISSING) | 53,955 | 132,947 | ~1,067 | hybrid 2,433; from source 176,263 | [sh3sim.md](../re/archive/docs/sh3sim.md) |

Notes:

* A hybrid relink residue (blobs plus spliced code) does not measure how much is reconstructed. A
  hybrid that is byte-identical can still consist mostly of original bytes. The *from source*
  figures (where a `_src` layout exists) and the MATCH counts are the measure.
* `progress.py` reports CONFLICTs (one name bound to two addresses) for three images:
  multiplayer 7, sh3collisions 7 and sound 2 (kernel's 5 came from stale reports, gone since 2026-11-20). Most of them are pairs of byte-identical functions
  (constructors, deleting destructors, ICF twins) that two TUs bind crosswise. sh3exe has 0.
* `Kernel.dll`'s game objects were built with `/GL` and linked with `/LTCG`, and so were 38 of
  `SH3Sim.act`'s 41 C++ objects. Their functions are matched with `re/archive/tools/ltcgmatch.py`
  (`re/archive/docs/ltcg.md`).
* `Intro.dll` (imported by `sh3.exe`) is not reconstructed: `src/.../Intro/` holds only the header
  `Intro.h` that declares the one import, and there is no build.json and no progress report for it.

## Branch SH3-Community-Patches

This branch adds H.sie's V16B1, Stiebler's 4C, Tycho's Sh3 Patch v3 and the GWX team's own exe edits,
re-implemented in C++ in `src/.../CommunityPatches/` with hook calls in the existing sources, every option
switchable from `communitypatches.ini` (missing file = vanilla; the shipped
[dist/communitypatches.ini](../dist/communitypatches.ini) = GWX's settings, with the bugs found in the patches
fixed by default through `Fix...` keys). The numbers above are unchanged by it: without the build define
`CP_ENABLED` every TU compiles to the same object and the build gives the reference `sh3.exe`, which
`re/archive/tools/build_cp.py` checks before it links the community-patch exe. Details:
[community-patches/STATUS.md](community-patches/STATUS.md).

| | state |
|---|---|
| exe-side features | **implemented**: every exe-side feature of H.sie V16B1, Stiebler 4C, Tycho v3 and GWX's exe edits; H.sie's ini loader plugin `hsie.act` replaced by the exe's own loader; the large-address-aware flag as a build switch |
| DLL-side features (13) | **temporary**: they work through GWX's own patched plugins (SH3Sim, EnvSim, SH3Collisions, SH3Sound, FileManager), for which the exe keeps the original layout and provides H.sie's data block at 0x63c000; absent with the Steam plugins. Native versions in our rebuilt plugins are planned (WP9) |
| not done | Stiebler's two commands as command-list entries (the hot keys and GWX's buttons work); `[General] ReloadOnMissionLoad` (options are read at start-up); the native DLL-side forms |
| checks | unit tests of the computations, `build_cp.py`'s layout / import checks, `check_cp_compat.py` (both v1.3; the GWX-compatibility code was removed from SH3-Premodernization on 2026-11-27), code review against the patches |
| in-game test | **not done yet** (checklist in STATUS.md section 8) |

## Repository layout

| path | contents |
|---|---|
| `src/silenthunter_root/silenthunter3/src/<project>/` | The reconstructed source, one directory per original project (`SH3`, `game`, `Menu`, `menubase`, `Mission`, `Sensors`, `sh3commands` for `sh3.exe`; `Kernel`, `SimData`, `SH3Sim`, ... for the DLLs and plugins). Each project's `build.json` holds the image name, compiler flags, defines, include paths and per-TU options (for example per-TU precompiled headers). `TU_MAP.md` files map source files to address ranges. The directory tree mirrors the original build paths, because `__FILE__` strings in the binaries depend on it. |
| `src/tests/` | Behaviour tests of reconstructed code (per project: `test_*.cpp` plus a `run_tests.py`), for example FileManager's archive, ini-file and config-crypt code. |
| `re/tools/` | The pipeline (Python): COFF/PE readers and writers (`coff.py`, `image.py`), the function matcher (`sh3match.py`, `ltcgmatch.py`), the relinker and hybrid builder (`relink.py`, `hybrid.py`), the from-source link (`fullarray.py`, `fromsource_*.py`), import-library generation (`mkimplib.py`), models of cl's emission and data order (`clemit.py`, `clorder.py`) and of link's ICF and search order (`linkicf.py`, `linkorder.py`), `progress.py`, and many single-image helper scripts. `re/archive/tools/data/pinned_matches/` holds the pinned-match lists. |
| `re/archive/layouts/` | One relink layout per image (`<image>.py`, and `<image>_src.py` for from-source links): how each image is linked, recovered from the binary (object order, libraries, sections, import order, fold groups, FITTED link devices). |
| `re/tests/` | Tests of the tools and the relinks (79 `test_*.py` files on this branch; `python -m pytest re/tests` or `python -m unittest discover -s re/tests`). Several tests replay random cases through the real compiler and linker to check the models. |
| `re/archive/docs/` | Technical notes: the decompilation guide, codegen recipes, compiler and linker internals, one note per image, and the status log `STATUS.md`. See the [index](README.md#redocs). |
| `docs/` | This public documentation. See [README.md](README.md). |
| `dist/` | The shipped `communitypatches.ini` (and the OneAlex variant). |

Not tracked (whitelisted out by `.gitignore`): the game installations and original binaries, the
reconstructed vanilla image, analysis exports (`re/analysis/`, Ghidra projects), patch layers,
`re/progress/` (the generated sh3match reports and working notes), experiments, and every build
output (`build/`).

## Sources

* `python -I re/archive/tools/progress.py <image>` for every image (run 2026-11-20); the per-image byte totals
  are summed from the same `re/progress/<image>/**/*.json` reports.
* `re/archive/tools/data/pinned_matches/sh3exe.json` (12 entries; the only pinned-match list).
* `build/fromsource2/compare.json`, written by `re/archive/tools/fromsource_compare.py` for the rdataA build.
* `re/archive/docs/sh3exe-link.md`, handovers rdataA (2026-11-20) and opus-build1 (2026-11-19).
* `re/archive/docs/STATUS.md` (top entries) and the per-image docs in `re/archive/docs/` for the relink figures.
* `re/tests/test_relink_*.py` constants (`KNOWN_RESIDUE`, `RESIDUE_MAX`, `RESIDUE`, `MAX_DIFFS`).
