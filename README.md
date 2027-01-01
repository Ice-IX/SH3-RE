# Silent Hunter III - source reconstruction

The C++ source of Silent Hunter III 1.4b, reconstructed: `sh3.exe` and all 27 of the game's own DLLs and
`.act` plugins, built from source alone. No byte of an original image goes into the build.

This branch, **`SH3-Modernization`**, is stage 3: the reconstruction with the stage-2 fixes, the community
patches and the native-resolution display, moved to **Visual Studio 2022**, cleaned up, and on its way to
x86_64 ([docs/modernization/STAGE3_PLAN.md](docs/modernization/STAGE3_PLAN.md)).

## The branches

| Branch / tag | What it is |
|---|---|
| **`SH3-Modernization`** (this branch) | Stage 3: Visual Studio 2022 (x86 now, x86_64 next), the current C runtime, SSE2 floating point with our own math library, the cleanup of the byte-matching devices, a test programme against the original binaries. Everything of stage 2 is carried over. |
| `SH3-Premodernization`, tags `v2.0`-`v2.2` | Stage 2 on the original toolchain (Visual C++ .NET 2003): the game's crash, hang, corruption and gameplay bugs fixed, each switchable; the community patches; native resolution, UI scaling and MSAA. The behaviour reference stage 3 is compared with. |
| `SH3-Premodernization-Precrashfix`, tag `v1.3` | Stage 1, before any fix: the byte-identical `sh3.exe`, the DLLs and plugins from source and the GWX-compatible mode. Reconstruction work that must match the original bytes belongs there. |
| `SH3-Community-Patches` | The community patches on the byte-identical reconstruction (before stage 1). |
| `main` | The default branch, brought up to `SH3-Modernization` at milestones. |

## What this branch contains

* **The Visual Studio 2022 build** of all 28 images (`sh3.exe`, `Kernel.dll` and the 26 other DLLs and
  `.act` plugins): `sh3.sln`, one project per image, the compiler pinned to one toolset version so that every
  machine builds the same code. All images use the current C runtime (UCRT / vcruntime140) and SSE2 floating
  point; the transcendental functions come from our own math library built from musl
  ([docs/modernization/STAGE3A_WORKPLAN.md](docs/modernization/STAGE3A_WORKPLAN.md)).
* **The cleanup** of what only served to make the 2003 compiler reproduce the original bytes: emission-order
  and linker devices, fixed-offset accesses turned into named members, one declaration per class, the matching
  tools moved to `re/archive/` ([docs/cleanup/CLEANUP_WORKPLAN.md](docs/cleanup/CLEANUP_WORKPLAN.md)).
* **The fixes of the original game** ([docs/stability/](docs/stability/README.md)), set in the `[Stability]`
  section of `communitypatches.ini`:
  * **crash, hang, corruption and leak fixes** that change nothing in normal play
    ([STABILITY_FIXES.md](docs/stability/STABILITY_FIXES.md)), all under `[Stability] Enabled` (default 1;
    `0` runs the original code);
  * **gameplay fixes**, bugs a player can notice, each with its own switch and a documented default
    ([GAMEPLAY_FIXES.md](docs/stability/GAMEPLAY_FIXES.md)).
* **The community patches**, re-implemented in C++ and switchable: H.sie's V16B1 hardcode fixes, Stiebler's
  4C add-on, Tycho's Sh3 Patch v3 and the GWX team's exe edits
  ([docs/community-patches/STATUS.md](docs/community-patches/STATUS.md)). The features that lived in GWX's
  patched plugins are in our own plugins.
* **Display**: any resolution (borderless, full screen or windowed), the interface and loading screens
  scaled to it with the scope reticles kept calibrated, and multisample antialiasing
  ([docs/modernization/RESOLUTION.md](docs/modernization/RESOLUTION.md)).
* **Sound**: `Sound.act` decodes OGG with libogg 1.3.6 / libvorbis 1.3.7 and MP3 with dr_mp3, all built from
  their public releases; their output was compared with the original's on every OGG of the game, GWX and
  OneAlex and on the gramophone MP3
  ([Sound/THIRD_PARTY.md](src/silenthunter_root/silenthunter3/src/Sound/THIRD_PARTY.md)).
  `Multiplayer.act`'s ubi.com lobby is a stub (LAN play works).
* **Tests**: about 80 suite runs over both toolchains (`src/tests/run_all.py`): native unit tests, emulated
  differentials of our functions against the original binaries, invariants, layout checks, file-format round
  trips and the fixes' switches ([docs/modernization/TEST_PLAN.md](docs/modernization/TEST_PLAN.md); the
  coverage list: [src/tests/invariants/CHECKLIST.md](src/tests/invariants/CHECKLIST.md)).

**Status: stage 3a (VS2022 x86) is done; 3b (cleanup, snapshot saves) is in progress; 3c (x86_64) follows.**
The build is being play-tested: use a copy of your game folder, and see
[docs/stability/PLAYTEST.md](docs/stability/PLAYTEST.md) for what to try and what to report.

**Saves:** this build does **not** load saves made at sea by the original game, GWX or the stage-2 builds (a
load replays the mission engine, which must compute exactly as the saving build did; the snapshot save format
of 3b removes that dependence and will let the x86 and x64 builds read each other's saves). Whether careers in
port carry over is not checked yet. Keep your old game folder for your running careers.

## Build and install

1. **Build** with Visual Studio 2022 (Community is enough; the components, the DirectX files and the
   third-party archives: [docs/BUILDING.md](docs/BUILDING.md), section "Visual Studio 2022 build"). The first
   run extracts the June 2010 D3DX files and checks the third-party archives by SHA-256: it finds them below
   `-Installers` or downloads Sound.act's (musl's archive must be there already; BUILDING.md says how to fetch it):

   ```
   build_vs.cmd -Tools E:\tools -Setup -Installers D:\sh3-installers     (first run)
   build_vs.cmd -Tools E:\tools                                          (later runs)
   ```

   The output folder (`build\vs2022\Release\` by default) holds `sh3.exe`, the 27 DLLs and `.act` files,
   `communitypatches.ini` and `THIRD_PARTY_NOTICES.txt`. Or open `sh3.sln` and build Release / Win32 (set
   `SH3_TOOLS` to the tooling folder first).

   The original toolchain's build (`build.cmd`, Visual C++ .NET 2003) still works on this branch: the tests
   use it as the reference closest to the original binaries.
2. **Install into a copy of your game folder**, never into your only install: back up the copy's originals,
   then copy everything from the output folder next to its `sh3.exe`. The player's machine needs the
   **Microsoft Visual C++ 2015-2022 Redistributable (x86)** and `d3dx9_43.dll` (the **DirectX End-User
   Runtime**).
   * **x64 build** (`-Arch x64`, output `build\vs2022\x64\Release\`, stage 3c, not play-tested yet): a separate
     copy of the game folder, the x64 redistributable, and FFmpeg 9.x for the menu movie (the output's
     `get_ffmpeg.ps1` fetches it); the steps and what differs: [dist/README_x64.txt](dist/README_x64.txt).
   * **GWX:** our plugins replace GWX's patched ones (`SH3Sim.act`, `EnvSim.act`, `CameraBehavior.act`,
     `SH3Collisions.act`, `SH3Sound.act`, `FileManager.dll`); GWX's patched copies must not be used with
     this build. Remove GWX's `d3d9.dll` / `d3d9.ini`. Keep GWX's data files. `hsie.act` may stay: the
     shipped ini skips it.
   * **Other mods** that patch `sh3.exe` or a DLL by file offset, or ship binary-patched plugins, do not
     apply to this build; their settings go into `communitypatches.ini` instead.
3. **Configure** with `communitypatches.ini` next to `sh3.exe`. The shipped file
   ([dist/communitypatches.ini](dist/communitypatches.ini)) has GWX's settings, and every key's comment
   gives its GWX and vanilla value; `dist/communitypatches_onealex.ini` is the profile for OneAlex Extended,
   `dist/communitypatches_nygm.ini` the one for NYGM Steel Coffin Origins Edition.
   Without the file, or with `[General] Enabled=0`, the community patches are off (the stage-2 fixes stay on
   unless `[Stability] Enabled=0`). Every key:
   [docs/community-patches/communitypatches.ini.md](docs/community-patches/communitypatches.ini.md).
4. **SH3 Commander** (GWX's and OneAlex's 3.2.0.203): patch `SH3Cmdr.exe` once, or it looks for the
   careers and saves in the wrong My Documents folder:

   ```
   python dist\sh3cmdr\patch_sh3cmdr.py "C:\Games\Silent Hunter III\SH3 Commander\SH3Cmdr.exe"
   ```

   It keeps the original as `SH3Cmdr.exe.orig`; details and undo: [dist/sh3cmdr/README.md](dist/sh3cmdr/README.md).

## Documentation

| Page | What |
|---|---|
| [docs/README.md](docs/README.md) | Index of all documentation. |
| [docs/BUILDING.md](docs/BUILDING.md) | The toolchains, building, the third-party archives, installing. |
| [docs/modernization/STAGE3_PLAN.md](docs/modernization/STAGE3_PLAN.md) | Stage 3: the plan, the decisions and their state. |
| [docs/modernization/TEST_PLAN.md](docs/modernization/TEST_PLAN.md) | The test programme against the original binaries. |
| [docs/cleanup/CLEANUP_WORKPLAN.md](docs/cleanup/CLEANUP_WORKPLAN.md) | The cleanup steps and how each was proven not to change behaviour. |
| [docs/stability/](docs/stability/README.md) | The fixes: crash fixes, gameplay fixes and their switches, the audits, the playtest list. |
| [docs/community-patches/STATUS.md](docs/community-patches/STATUS.md) | The community patches: what is implemented, installation, the in-game checklist. |
| [docs/community-patches/communitypatches.ini.md](docs/community-patches/communitypatches.ini.md) | Every key of `communitypatches.ini`. |
| [docs/modernization/RESOLUTION.md](docs/modernization/RESOLUTION.md) | The display settings: resolution, UI scaling, MSAA. |
| [docs/dll-rebuild/DLL_OVERVIEW.md](docs/dll-rebuild/DLL_OVERVIEW.md) | The DLLs and plugins from source: status per image and how equality was shown. |
| [docs/mechanics/PLAYER_GUIDE.md](docs/mechanics/PLAYER_GUIDE.md) | For players: how the game works under the hood, with the real numbers. |
| [docs/PROJECT_STATUS.md](docs/PROJECT_STATUS.md) | What is done and what is not. |

## Repository layout

| Path | What |
|---|---|
| `src\silenthunter_root\` | The reconstructed source, in the original build path's layout. The fixes are in `Stability\` and at their sites, the community patches in `CommunityPatches\`, the display code in `Modernization\`. |
| `src\tests\` | The test suites; `python src\tests\run_all.py --toolchain both` runs them all. |
| `sh3.sln`, `vs\`, `build_vs.cmd` | The Visual Studio 2022 build: solution, projects, shared props, setup steps, math library, third-party build. |
| `build.cmd`, `re\tools\` | The original toolchain's build and the build, check and analysis tools. |
| `re\tests\` | Tooling tests: `python -m pytest re/tests`. |
| `re\archive\` | The reconstruction's matching tools, layouts, tests and notes (kept for reading; tag `v1.3` runs them). |
| `dist\` | What ships next to `sh3.exe`: `communitypatches.ini` (and the OneAlex profile), `THIRD_PARTY_NOTICES.txt`; and the SH3 Commander patch (`sh3cmdr\`). |
| `docs\` | The documentation. |

## Credits

The community-patch features are the work of their authors; this project re-implements them:

* **H.sie** - V16B1 hardcode fixes, with ideas and help from LGN1, Stiebler, Makman94, Rubini,
  SquareSteelBar, reaper7, FaderBerg and Sergbuto;
* **Stiebler** - the 4C add-on (icons by SquareSteelBar, the ship-speed idea by Hitman, the CAM ship by
  IABL);
* **Tycho** - Sh3 Patch v3;
* **the GWX team** - their own exe edits, and the settings the shipped ini reproduces.

This is an **independent re-implementation** written from the documented behaviour of the patches. It
contains none of their files, code or bytes, and it is **not endorsed** by H.sie, Stiebler, Tycho or the GWX
team. Bugs in it are ours, not theirs.

## Disclaimer

* **No game files are in this repository**: no executables, DLLs, `.act` files, game data or art. You need
  your own legal copy of Silent Hunter III 1.4b (and of GWX or OneAlex, for their setups).
* The project does **no DRM work** of any kind; `sh3.dll` (StarForce's `protect.dll`) is out of scope.
* Use at your own risk, on a copy of your game folder.
* **Third-party notices:** `NOTICE` (an LGPL-licensed folder in older commits of the history) and
  `dist/THIRD_PARTY_NOTICES.txt` (the licences of the libraries in the built images; the builds copy it next to
  `sh3.exe`: ship it with every build).
