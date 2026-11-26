# Silent Hunter III - source reconstruction

Reconstructing the C++ source of SH3 1.4b's `sh3.exe` and its game-specific DLLs/`.act`
plugins with the original toolchain: `sh3.exe` rebuilds **byte for byte**, and all 27 DLLs and plugins
build **from source alone**, functionally identical to the originals (stage 1, below).

## Stage 1 done: every game DLL and plugin from source

On the branch `SH3-Premodernization`, `build.cmd` builds `sh3.exe` **and all 27 game images** from the
reconstructed source: `Kernel.dll`, the engine DLLs (`DrawLib`, `property`, `StateMachine`, `MessageNet`,
`FileManager`, `Utils`, `SimData`, `MissionEngine`, `Intro`), and the `.act` plugins (`SH3Sim`,
`SH3Collisions`, `SH3Controllers`, `EnvSim`, the cameras, `Sound`, `SH3Sound`, `Multiplayer`, ...). No byte
of an original image is linked. Each image is checked against your own original (exports and ordinals,
imports, interfaces slot by slot, exported data, sections), and every function in it is either byte-identical
to the original (6,594) or proven functionally equal by emulation or review (705); none is left open
([docs/dll-rebuild/DLL_OVERVIEW.md](docs/dll-rebuild/DLL_OVERVIEW.md)). Real behaviour differences found on
the way were fixed in the source; bugs of the original game are kept (and documented). Two parts are
substitutes by design: `Sound.act`'s Ogg Vorbis and MP3 decoders are compiled from the public libogg 1.0 /
libvorbis 1.0 / LAME 3.96.1 releases, which the setup downloads (they are not in this repository), and
`Multiplayer.act`'s ubi.com online lobby is a graceful stub (LAN play kept).

**How to test** (apart from `Kernel.dll`, the rebuilt DLLs have not been tried in the game yet; use a copy
of your game folder):

1. Build: `build.cmd -SkipSetup -GameExe "<your game folder>\sh3.exe"` after a first full setup
   ([docs/BUILDING.md](docs/BUILDING.md); the DLL part: ["The other DLLs and plugins"](docs/BUILDING.md#the-other-dlls-and-plugins)).
   `-Mode vanilla` gives the byte-identical 1.4b `sh3.exe` with our 27 DLLs, the plainest test.
2. Copy the game folder to a new folder, back up its originals, and copy the files of the output folder
   (`sh3.exe`, `communitypatches.ini` if present, every `.dll` / `.act`) into the copy. With GWX and the
   default (GWX-compatible) mode, our builds of the six plugins GWX ships patched are kept apart in
   `steam_plugins\`, so GWX's stay in use; for a Steam / retail install copy those six too. With `-Native`
   all 27 are ours and go next to `sh3.exe`; our six then carry the H.sie / Stiebler / GWX plugin-side
   features themselves ([docs/community-patches/NATIVE_DLLS.md](docs/community-patches/NATIVE_DLLS.md)).
3. Play: career start, a patrol with combat (torpedoes, guns, depth charges, damage), the cameras and
   periscopes, weather, sound and speech, the museum, a save and load, the intro movie, a LAN session. Each
   DLL has its `.map` in `<out>\dlls\<image>\` for turning a crash address into a function name
   ([docs/dll-rebuild/KERNEL_TEST.md](docs/dll-rebuild/KERNEL_TEST.md) says what to report).

## SH3 Modernization branch: native resolution and UI scaling

The branch `SH3-Premodernization` adds, behind the build define `MOD_ENABLED`, a native resolution for
`sh3.exe` (any size, borderless / exclusive / windowed) and automatic scaling of the interface and the
loading screens to it (`Stretch` or `Fit`, bilinear filtering), with the periscope, UZO and binocular
reticles kept calibrated to the 3D picture. It replaces GWX's `d3d9.dll` wrapper. The settings are the
`[Display]` section of `communitypatches.ini` (the shipped file has GWX's: 1920 x 1080, borderless);
without that file the game is unchanged. User guide:
[docs/modernization/RESOLUTION.md](docs/modernization/RESOLUTION.md); design:
[docs/modernization/RESOLUTION_DESIGN.md](docs/modernization/RESOLUTION_DESIGN.md); build:
[docs/BUILDING.md](docs/BUILDING.md#modernization-build-branch-sh3-modernization). Not yet tested in the
game.

## SH3 Community Patches branch

**You are on the branch `SH3-Community-Patches`.** It contains the reconstructed source of `main` plus
the best-known community patches of `sh3.exe`, re-implemented in C++:

* **H.sie's V16B1** hardcode fixes (realistic repair times, oxygen supply, U-tanker resupply, BdU
  messages, wolfpacks, torpedo failures, fog warning, external / internal torpedo reload, ...);
* **Stiebler's 4C** add-on (change patrol grid, minimum time compression, abandon the boat, null grid fix,
  smoke on horizon, CAM ships, weather meter, ...);
* **Tycho's Sh3 Patch v3** (map colours, sizes and decimals, 2048 map render target, scope reticle, sea
  foam, mouse sensitivity);
* the **GWX team's own edits** of `sh3.exe` (screenshot folder, loading-screen map, periscope stopwatch).

Every option is switchable at runtime from `communitypatches.ini`, a plain ini file next to `sh3.exe`:

* **No `communitypatches.ini`** (or `[General] Enabled=0`): the game behaves as vanilla 1.4b.
* **The shipped file** [dist/communitypatches.ini](dist/communitypatches.ini) turns on exactly GWX's
  settings. Every key has a comment that gives its GWX and its vanilla value.
* **Bugs found in the patches are fixed** by default. Each fix has its own `Fix...` key; 0 restores the
  patch's original behaviour.

The full list of what is implemented, what lives in the plugins and what is not done is in
[docs/community-patches/STATUS.md](docs/community-patches/STATUS.md).

### How this branch relates to `main`

| branch | builds | result |
|---|---|---|
| `main` | `build.cmd` (`re/tools/build_sh3exe.py`) | the byte-identical `sh3.exe` 1.4b (SHA-256 `9914dace...`, see [docs/BUILDING.md](docs/BUILDING.md)) |
| `SH3-Community-Patches` | `re/tools/build_cp.py` | a community-patch `sh3.exe`: **not** byte-identical to any shipped exe |
| `SH3-Premodernization` | `build.cmd` (default `-Mode cp+mod`: `re/tools/build_cp.py --mode cp+mod`, then `re/tools/build_kernel.py` and `re/tools/build_all_dlls.py`; `-Mode vanilla` = the byte-identical exe) | community patches + native resolution / UI scaling ([docs/modernization/RESOLUTION.md](docs/modernization/RESOLUTION.md)), and all 27 DLLs / plugins from source |

All community-patch code is behind the build-time define `CP_ENABLED` (new code lives in its own folder,
`src/silenthunter_root/silenthunter3/src/CommunityPatches/`; existing files only get hook calls). Built
without it - `build.cmd` on this branch, or step 1 of `build_cp.py` - the branch's sources still give the
identical exe, and `build_cp.py` checks that on every run.

### Status: built and checked, NOT yet tested in the game

The community-patch exe builds, and it has been checked statically: unit tests of every computation (with
the numbers of the patches' own code), build checks (layout, import table, the addresses GWX's plugins use)
and code review against the patches' behaviour. **It has not been played yet.** Expect bugs; use it only
on a copy of your game folder. The first-play checklist is in
[docs/community-patches/STATUS.md](docs/community-patches/STATUS.md#8-in-game-test-checklist).
Reports of what works and what does not are welcome.

### Quick start

1. **Prerequisites:** the 2003 Microsoft toolchain, Python and your own game folder (the icon, and the
   originals the DLL checks compare with), as for the byte-identical build, plus the DirectX 9.0a SDK
   download (`dx90asdk.exe`) for the DLLs and the three third-party source archives for `Sound.act`
   (downloaded by the setup, or provided by you; SHA-256s and licences in
   [docs/BUILDING.md](docs/BUILDING.md#third-party-source-archives-for-soundact)). Run
   `build.cmd -SetupOnly ...` once to unpack the toolchain (or a full `build.cmd` run). On
   `SH3-Premodernization`, `build.cmd` runs the community-patch + modernization build by default
   (`-Mode cp+mod`), then builds `Kernel.dll` and the other 26 DLLs / plugins, and sets up its environment
   itself.
2. **Build:**

   ```
   build.cmd -Installers D:\sh3-installers -VS2003 F:\ -GameExe "C:\Games\Silent Hunter III\sh3.exe"
   build.cmd -SkipSetup -GameExe "C:\Games\Silent Hunter III\sh3.exe"        (later runs)
   ```

   The result is in `build\sh3exe_cp_mod\`: `sh3.exe`, `communitypatches.ini` (a copy of the shipped
   file), our `Kernel.dll` with its `Kernel.map`, and the other DLLs / plugins (the six GWX ships patched
   in `steam_plugins\`, see step 3). Each is checked against the original in your game folder (`-GameDir`,
   default the folder of `-GameExe`). `-NoDlls` builds `sh3.exe` and `Kernel.dll` only, `-NoKernel`
   `sh3.exe` alone (then the DirectX SDK is not needed). `-NoGwxCollision` builds `Kernel.dll` without the
   temporary GWX collision layout. `-Native` builds the native mode: every image ours, the six plugins GWX
   ships patched included (they take the plugin-side features over), next to `sh3.exe`; GWX's own patched
   plugins must then not be used.
   The exe build compiles every TU twice: once for the byte-identical reference build (which it checks),
   once with the patches. To run the scripts by hand (`re\tools\build_cp.py OUT --icon sh3.ico`,
   `re\tools\check_cp_compat.py OUT`, `re\tools\build_kernel.py OUT`), set up the `SH3_*` variables and
   the `E:\ubi_projects` path:
   [docs/BUILDING.md, "Community-patch build"](docs/BUILDING.md#community-patch-build-branch-sh3-community-patches).
3. **Install into a COPY of a GWX installation**, never into your only install:
   * copy the whole GWX game folder to a new folder;
   * in the copy, back up the originals (for example into a subfolder `orig\`), then copy in our `sh3.exe`,
     `communitypatches.ini` and the DLLs / `.act` files next to them (not `steam_plugins\`). Our DLLs need
     `MSVCR71.dll` / `MSVCP71.dll`, as the originals do, and the game folder already has them
     ([docs/dll-rebuild/KERNEL_TEST.md](docs/dll-rebuild/KERNEL_TEST.md));
   * GWX-compatible mode (default): keep GWX's patched plugins (`SH3Sim.act`, `EnvSim.act`,
     `CameraBehavior.act`, `SH3Collisions.act`, `SH3Sound.act`, `FileManager.dll`; the build keeps ours of them
     in `steam_plugins\`). Native mode (`-Native`): copy ours over them too. Either way keep GWX's data files
     (the features' menu strings, menu items, sounds and units come from them);
   * `hsie.act` may stay in the folder: H.sie's loader plugin is not needed any more (the exe reads
     `communitypatches.ini` itself), so the shipped ini skips it (`[General] SkipActs=hsie.act`).

Supported combinations:

| `communitypatches.ini` | plugins | result |
|---|---|---|
| missing, or `Enabled=0` | Steam 1.4b | vanilla 1.4b |
| present (the shipped GWX values) | GWX's (GWX-compatible build) | GWX, with the patch bugs fixed |
| present (the shipped GWX values) | ours (any CP build) | GWX, with the patch bugs fixed, every plugin-side feature switchable too |
| missing, or `Enabled=0` | ours | vanilla 1.4b (our plugins are the 1.4b ones without the settings) |
| present | Steam 1.4b | the exe-side features only; the plugin-side ones are absent. Safe: nothing in the exe needs a patched plugin |
| missing | GWX's | not a vanilla setup: GWX's plugins keep their own unswitched changes |

GWX careers and saves stay compatible: H.sie's saved state is kept where his patch kept it.

### TEMPORARY: compatibility with GWX's patched plugins

(The native mode, `build.cmd -Native`, needs none of this: our own six plugins carry these features through
an exported interface of `sh3.exe`: [docs/community-patches/NATIVE_DLLS.md](docs/community-patches/NATIVE_DLLS.md).
The compatibility below stays the default until the native mode has passed the in-game tests.)

Some of the patches' features are not in `sh3.exe` but in GWX's patched `.act` plugins and
`FileManager.dll` (night vision and weather in EnvSim, the reload halves, battery drain, ship speed and
asdic in SH3Sim, the collision damage factor in SH3Collisions, speech in SH3Sound, the user folder in
FileManager). Those plugins read and write `sh3.exe` at fixed addresses. So for now the community-patch exe:

* keeps every function and data item the patches do not change at its original address (changed and new
  code goes into new sections behind the original ones), and
* provides H.sie's data block at 0x63c000, filled from `communitypatches.ini` at start-up.

This is a deliberate, temporary bodge. All of it is marked `TEMPORARY (GWX-DLL compatibility)` in the code,
it can be left out with `build_cp.py --no-gwx-compat`, and `check_cp_compat.py` verifies it after each
build. **The plan** is to move these features into our own plugins rebuilt from source, which read the
options from the exe through a proper interface instead of fixed addresses; then the compatibility layer
goes away. Since the end of stage 1 all six of these plugins build from source (as the 1.4b plugins); the
features still have to be moved into them. See [docs/community-patches/PLAN.md](docs/community-patches/PLAN.md#temporary-gwx-dll-compatibility-and-the-native-dll-plan).

### Credits

The features are the work of their authors; this branch only re-implements them:

* **H.sie** - V16B1 hardcode fixes, with ideas and help from LGN1, Stiebler, Makman94, Rubini,
  SquareSteelBar, reaper7, FaderBerg and Sergbuto;
* **Stiebler** - the 4C add-on (icons by SquareSteelBar, the ship-speed idea by Hitman, the CAM ship by
  IABL);
* **Tycho** - Sh3 Patch v3;
* **the GWX team** - their own exe edits, and the settings the shipped ini reproduces.

This is an **independent re-implementation** in C++, written from the documented behaviour of the patches.
It contains none of their files and none of their code or bytes, and it is **not endorsed** by H.sie,
Stiebler, Tycho or the GWX team. Bugs in it are ours, not theirs.

### Disclaimer

* **No game files are in this repository**: no executables, DLLs, `.act` files, game data or art. You need
  your own legal copy of Silent Hunter III 1.4b (and of GWX, to use the GWX setup).
* The project does **no DRM work** of any kind. `sh3.dll` (StarForce's `protect.dll`) is out of scope.
* Use at your own risk, on a copy of your game folder.

## The reconstruction project

**Building sh3.exe and the DLLs yourself:** see [docs/BUILDING.md](docs/BUILDING.md) - the 2003 Microsoft
installers and the third-party source archives it needs (with SHA-256), and `build.cmd`, which unpacks them
into one tooling folder (nothing is installed) and builds `sh3.exe` and the 27 DLLs / plugins from the source.

### Documentation
| Page | What |
|---|---|
| [docs/README.md](docs/README.md) | Index of all documentation. |
| [docs/PROJECT_STATUS.md](docs/PROJECT_STATUS.md) | What is done and what is not, how a match is proven, what is out of scope. |
| [docs/BUILDING.md](docs/BUILDING.md) | Setting up the toolchain and building `sh3.exe` and the 27 DLLs / plugins from source; the community-patch build. |
| [docs/dll-rebuild/DLL_OVERVIEW.md](docs/dll-rebuild/DLL_OVERVIEW.md) | The DLLs and plugins from source (stage 1): status per image, the build and check tools, the review packages and what they found. |
| [docs/community-patches/STATUS.md](docs/community-patches/STATUS.md) | This branch: what is implemented, installation, supported combinations, the in-game test checklist. |
| [docs/community-patches/PLAN.md](docs/community-patches/PLAN.md) | This branch: the plan, the build mode, the work packages, the temporary GWX-plugin compatibility and the native-plugin plan. |
| [docs/community-patches/communitypatches.ini.md](docs/community-patches/communitypatches.ini.md) | This branch: the ini schema and how the options are loaded; the shipped file is [dist/communitypatches.ini](dist/communitypatches.ini). |
| [docs/community-patches/INVENTORY.md](docs/community-patches/INVENTORY.md) | This branch: every patch feature, its hook site, logic and data. |
| [docs/mechanics/README.md](docs/mechanics/README.md) | How Silent Hunter III works: the game's mechanics as read from the source, with one page per subsystem. |
| [docs/mechanics/PLAYER_GUIDE.md](docs/mechanics/PLAYER_GUIDE.md) | For players: what happens under the hood when you play (detection, torpedoes, escorts, aircraft, damage, crew, career and renown), with the real numbers and tips. |

### Layout
Paths marked *local* exist only on the project machine (game files, analysis exports, build output); they
are not in the repository (`.gitignore` is a whitelist).

| Path | What |
|---|---|
| `src\silenthunter_root\` | Reconstructed source, mirroring the original build path `e:\ubi_projects\silenthunter_root\` (the build makes `E:\ubi_projects` lead to the clone's `src\`, see docs/BUILDING.md). |
| `src\silenthunter_root\silenthunter3\src\CommunityPatches\` | This branch: the community-patch code (options loader, features, the temporary GWX compatibility block). Only the community-patch build compiles it. |
| `src\tests\` | Behaviour tests of reconstructed code; `src\tests\CommunityPatches\run_tests.py` runs this branch's unit tests. |
| `dist\communitypatches.ini` | This branch: the shipped options file (GWX's settings, every key commented). |
| `re\tools\` | Pipeline: COFF/PE tooling, function matcher, delinker, relinker, import-lib generator, the build scripts (`build_sh3exe.py`, `build_cp.py`, `check_cp_compat.py`). |
| `re\layouts\` | Relink layouts (how each image is linked, recovered from the binary). |
| `re\docs\` | `decomp-guide.md` (how to reconstruct/match code), link/toolchain notes, the project log `STATUS.md`. |
| `re\tests\` | Tooling tests: `python -m unittest discover -s re/tests`. |
| `docs\` | The public documentation. |
| `GWX\` | *Local.* Installed game (GWX mod). Read-only reference, never modified. |
| `vanilla\sh3.exe.vanilla` | *Local.* Vanilla 1.4b sh3.exe, reconstructed by `re/tools/mkvanilla_sh3exe.py` from the local copies (GWX bytes minus the H.sie patch layer, cross-checked against the Steam copy's plain sections). The comparison target of the byte-identical build. |
| `vanilla\steam\` | *Local.* Steam copies of the DLLs/.act files (clean originals of the six GWX patched). |
| `re\patches\` | *Local.* The GWX/H.sie patch layer of the exe (vanilla + layer == GWX exe), used for analysis. |
| `re\analysis\` | *Local.* Ghidra exports (functions, references, decompilation), source maps. |
| `build\` | *Local.* Generated: import libraries, relink and build outputs. |

### Toolchain (identified from Rich headers)
cl 13.10.3077 + link 7.10.3077 (Visual C++ .NET 2003; the Visual C++ Toolkit 2003 1.01), PSDK Feb 2003
headers/libs, VC7.1 `msvcrt.lib` from the .NET SDK 1.1, ATL 7.1 from Visual Studio .NET 2003; for the
DLLs also the DirectX 9.0a SDK (its `d3dx9.lib` is the static D3DX the original `Kernel.dll` linked) and,
for `Sound.act`, the public libogg 1.0 / libvorbis 1.0 / LAME 3.96.1 sources. `build.cmd` unpacks them into
one tooling folder ([docs/BUILDING.md](docs/BUILDING.md)). `sh3.dll` is StarForce's
`protect.dll` (DRM; encrypted) and is out of scope.

### How the byte-identical build works
1. **Function level** - `re/tools/sh3match.py <TU.cpp>` compiles a TU through the original
   path and proves each annotated function identical (bytes, relocation targets, referenced data).
2. **Image level** - `re/tools/relink.py re/layouts/sh3exe.py` links the reconstructed objects
   plus *blobs* (verbatim original bytes for not-yet-reconstructed code, with recovered
   relocations) and the real CRT/import libraries with link 7.10, then diffs against the
   vanilla image. As TUs are reconstructed they replace blob ranges; the image must stay identical.
3. **From source** - `re/tools/build_sh3exe.py` (what `build.cmd -Mode vanilla` runs) links `sh3.exe` from the
   compiled objects alone, with no original byte, replaying the recorded link
   ([docs/BUILDING.md](docs/BUILDING.md#how-the-build-works)).

The community-patch build reuses step 3 and keeps its layout ([docs/community-patches/PLAN.md](docs/community-patches/PLAN.md#1-build-mode-wp0-done-retoolsbuild_cppy), section 1).

### Status
[docs/PROJECT_STATUS.md](docs/PROJECT_STATUS.md) (summary) and [re/docs/STATUS.md](re/docs/STATUS.md)
(the project log).
