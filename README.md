# Silent Hunter III - source reconstruction

The C++ source of Silent Hunter III 1.4b, reconstructed: `sh3.exe` and all 27 of the game's own DLLs and
`.act` plugins, built from source alone with the original toolchain (Visual C++ .NET 2003). No byte of an
original image goes into the build.

This branch, **`SH3-Premodernization`**, fixes the original game's bugs and crashes on top of that
reconstruction, and carries the community patches and a native-resolution display.

## The branches

| Branch / tag | What it is |
|---|---|
| **`SH3-Premodernization`** (this branch) | Stage 2: the game's crash, hang, corruption and gameplay bugs fixed, each switchable; the community patches; native resolution, UI scaling and MSAA; all 27 DLLs and plugins from source. Functional builds (not byte-identical). |
| `SH3-Premodernization-Precrashfix`, tag `v1.3` | Stage 1, the state before any fix: the byte-identical `sh3.exe`, the DLLs and plugins from source, MSAA, the community patches, the native resolution, and the GWX-compatible mode. Reconstruction work that must match the original bytes belongs there. |
| `SH3-Modernization` (in progress) | Stage 3: the same sources on Visual Studio 2022, then x86_64; branched off this branch ([docs/modernization/STAGE3_PLAN.md](docs/modernization/STAGE3_PLAN.md)). |
| `SH3-Community-Patches` | The community patches on the byte-identical reconstruction (before stage 1). |
| `main` | The byte-identical `sh3.exe` 1.4b reconstruction. |

## What this branch contains

* **Fixes of the original game** ([docs/stability/](docs/stability/README.md)), all set in the `[Stability]`
  section of `communitypatches.ini`:
  * **Crash, hang, corruption and leak fixes** that change nothing in normal play
    ([STABILITY_FIXES.md](docs/stability/STABILITY_FIXES.md)). One switch for all of them,
    `[Stability] Enabled` (default 1; `0` runs the original code).
  * **Gameplay fixes**, bugs a player can notice, each with its own switch and a documented default
    ([GAMEPLAY_FIXES.md](docs/stability/GAMEPLAY_FIXES.md)). Four of them change what a save or the career file
    contains and are off by default, marked with a warning in the ini.
  * **Corrections of the reconstruction**: the few places where the rebuilt code behaved differently from the
    original binaries, restored to the original.
* **The community patches**, re-implemented in C++ and switchable: H.sie's V16B1 hardcode fixes, Stiebler's
  4C add-on, Tycho's Sh3 Patch v3 and the GWX team's exe edits
  ([docs/community-patches/STATUS.md](docs/community-patches/STATUS.md)). The features that lived in GWX's
  patched plugins are in our own plugins.
* **Display**: any resolution (borderless, full screen or windowed), the interface and loading screens
  scaled to it with the scope reticles kept calibrated, and multisample antialiasing in our own `Kernel.dll`.
  It replaces GWX's `d3d9.dll` wrapper ([docs/modernization/RESOLUTION.md](docs/modernization/RESOLUTION.md)).
* **Every game image from source**: `Kernel.dll`, the engine DLLs and the `.act` plugins, each checked
  against your own original at the interface level. Before the stage-2 fixes (tag `v1.3`) every function was
  byte-identical to the original or shown to behave the same; the fixes are made inside those functions ([docs/dll-rebuild/DLL_OVERVIEW.md](docs/dll-rebuild/DLL_OVERVIEW.md)).
  `Sound.act`'s Ogg Vorbis / MP3 decoders are compiled from the public library releases, and
  `Multiplayer.act`'s ubi.com lobby is a stub (LAN play works).

**Status: built and tested by the tools, not yet played.** Everything builds, the unit and tooling tests
pass, and the code has been audited three times against the original. In-game testing is next: use a copy of
your game folder, and see [docs/stability/PLAYTEST.md](docs/stability/PLAYTEST.md) for what to try and what
to report.

## Build and install

1. **Build** (details, downloads and SHA-256s: [docs/BUILDING.md](docs/BUILDING.md)). You need the 2003
   Microsoft toolchain installers, the DirectX 9.0a SDK, Python and your own installed game. The first run
   unpacks the toolchain into one folder; nothing is installed:

   ```
   build.cmd -Installers D:\sh3-installers -VS2003 F:\ -GameExe "C:\Games\Silent Hunter III\sh3.exe"
   build.cmd -SkipSetup -GameExe "C:\Games\Silent Hunter III\sh3.exe"          (later runs)
   ```

   The output folder (`build\sh3exe_cp_mod\` by default) holds `sh3.exe`, `communitypatches.ini` and all
   27 DLLs and `.act` files.
2. **Install into a copy of your game folder**, never into your only install: back up the copy's originals,
   then copy everything from the output folder next to its `sh3.exe`.
   * **GWX:** our plugins replace GWX's patched ones (`SH3Sim.act`, `EnvSim.act`, `CameraBehavior.act`,
     `SH3Collisions.act`, `SH3Sound.act`, `FileManager.dll`); GWX's patched copies must not be used with
     this build. Remove GWX's `d3d9.dll` / `d3d9.ini`. Keep GWX's data files. `hsie.act` may stay: the
     shipped ini skips it.
   * **Other mods** that patch `sh3.exe` or a DLL by file offset, or ship binary-patched plugins, do not
     apply to this build; their settings go into `communitypatches.ini` instead.
3. **Configure** with `communitypatches.ini` next to `sh3.exe`. The shipped file
   ([dist/communitypatches.ini](dist/communitypatches.ini)) has GWX's settings, and every key's comment
   gives its GWX and vanilla value. Without the file, or with `[General] Enabled=0`, the community patches
   are off and the game plays as 1.4b (with the stage-2 fixes, unless `[Stability] Enabled=0`). Every key:
   [docs/community-patches/communitypatches.ini.md](docs/community-patches/communitypatches.ini.md).
4. **SH3 Commander** (GWX's and OneAlex's 3.2.0.203): patch `SH3Cmdr.exe` once, or it looks for the
   careers and saves in the wrong My Documents folder:

   ```
   python dist\sh3cmdr\patch_sh3cmdr.py "C:\Games\Silent Hunter III\SH3 Commander\SH3Cmdr.exe"
   ```

   It keeps the original as `SH3Cmdr.exe.orig`; details and undo: [dist/sh3cmdr/README.md](dist/sh3cmdr/README.md).

Careers and saves of the original game and of GWX load in this build; H.sie's saved data is kept where his
patch kept it.

## Documentation

| Page | What |
|---|---|
| [docs/README.md](docs/README.md) | Index of all documentation. |
| [docs/BUILDING.md](docs/BUILDING.md) | The toolchain, building `sh3.exe` and the 27 DLLs / plugins, installing. |
| [docs/stability/](docs/stability/README.md) | The stage-2 fixes: crash fixes, gameplay fixes and their switches, the audits, the playtest list. |
| [docs/community-patches/STATUS.md](docs/community-patches/STATUS.md) | The community patches: what is implemented, installation, the in-game checklist. |
| [docs/community-patches/communitypatches.ini.md](docs/community-patches/communitypatches.ini.md) | Every key of `communitypatches.ini`. |
| [docs/modernization/RESOLUTION.md](docs/modernization/RESOLUTION.md) | The display settings: resolution, UI scaling, MSAA. |
| [docs/dll-rebuild/DLL_OVERVIEW.md](docs/dll-rebuild/DLL_OVERVIEW.md) | The DLLs and plugins from source: status per image and how equality was shown. |
| [docs/mechanics/PLAYER_GUIDE.md](docs/mechanics/PLAYER_GUIDE.md) | For players: how the game works under the hood, with the real numbers. |
| [docs/PROJECT_STATUS.md](docs/PROJECT_STATUS.md) | What is done and what is not. |

## Repository layout

| Path | What |
|---|---|
| `src\silenthunter_root\` | The reconstructed source, in the original build path's layout (`e:\ubi_projects\silenthunter_root\`). The stage-2 fixes are in `Stability\` and at their sites, the community patches in `CommunityPatches\`, the display code in `Modernization\`. |
| `src\tests\` | Native unit tests (`run_tests.py` per folder). |
| `dist\communitypatches.ini` | The shipped options file. |
| `dist\sh3cmdr\` | The SH3 Commander patch (`patch_sh3cmdr.py`) and its sources. |
| `re\tools\` | Build, check and analysis tools (`build_exe.py`, `build_kernel.py`, `build_all_dlls.py`, `check_dll.py`, ...). |
| `re\tests\` | Tooling tests: `python -m pytest re/tests`. |
| `re\archive\` | The reconstruction's matching tools, layouts, tests and notes (kept for reading; tag `v1.3` runs them). |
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
  your own legal copy of Silent Hunter III 1.4b (and of GWX, for the GWX setup).
* The project does **no DRM work** of any kind; `sh3.dll` (StarForce's `protect.dll`) is out of scope.
* Use at your own risk, on a copy of your game folder.
* **Third-party notices:** `NOTICE` (an LGPL-licensed folder in older commits of the history) and
  `dist/THIRD_PARTY_NOTICES.txt` (the licences of the libraries in the built images; the builds copy it next to
  `sh3.exe`: ship it with every build).
