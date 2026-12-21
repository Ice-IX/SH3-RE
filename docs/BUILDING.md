# Building sh3.exe and the game DLLs from source

This branch (`SH3-Modernization`) has two builds of the same sources:

* **Visual Studio 2022** (`build_vs.cmd`, `sh3.sln`): **the build to play**, x86, the current C runtime, SSE2
  floating point. See [Visual Studio 2022 build](#visual-studio-2022-build) below.
* **The original 2003 toolchain** (`build.cmd`, Visual C++ .NET 2003), described first on this page: the build
  closest to the original binaries, which the tests use as their reference (the emulated differentials compare
  its functions with the original's call by call). It builds the same features.

`build.cmd` (a wrapper around `build.ps1`) unpacks the original 2003 Microsoft toolchain into one tooling
folder, compiles `sh3.exe` from the reconstructed source with the stage-2 fixes, the community patches and
the display code, then builds **all 27 game DLLs and `.act` plugins** from source, checks each one against
your own original, and puts everything into one output folder in the game folder's layout.

The result is functional, not byte-identical: no byte of an original image goes into it, and functions and
data sit where the linker puts them. (The byte-identical `sh3.exe` is built by tag `v1.3` /
`SH3-Premodernization-Precrashfix`; its `docs/BUILDING.md` describes that build.)

Nothing is installed. The setup reads the installers as data and unpacks them: it runs no `setup.exe`, needs
no administrator rights and makes no registry, PATH or Start-menu changes. Deleting the tooling folder
removes all of it.

## What you need

### Installers

Put the downloads into one folder, for example `D:\sh3-installers`. Any subfolder layout works: the script
finds each file by its size and SHA-256. The 13 PSDK cabinets must stay together in one folder under their
original names.

| File | Product / version | Size (bytes) | SHA-256 | What the build takes from it |
|---|---|---|---|---|
| `VCToolkitSetup.exe` | Microsoft Visual C++ Toolkit 2003, **version 1.01** (cl 13.10.3077, link 7.10.3077) | 32,948,392 | `c040f6ffbc2259426dd523b7561575fe1704b58bc37092fbfe27b64aefc449f6` | `cl.exe`, `c1.dll`, `c1xx.dll`, `c2.dll`, `link.exe`, the C/C++ headers, `kernel32.lib`: all 182 files -> `vc71\` |
| `PSDK-FULL.1.cab` ... `PSDK-FULL.13.cab` | Microsoft Platform SDK, February 2003, "full download" cabinet set (CoreSDK + Internet Explorer SDK) | 12 x 26,221,140 + 24,343,136 | see the table below | headers and import libraries (`common\include`, `common\Lib`), `RC.Exe` / `RcDll.Dll`, `cvtres.exe` 7.10.2240, IE SDK `Shlwapi.h` -> `psdk2003\` |
| `setup.exe` | Microsoft .NET Framework SDK 1.1 (English, x86) | 111,366,152 | `ebcc8af65b21e7d736797a03b1fbf2fc7f929955cf57f6488c3f52e902d0f7dc` | the VC 7.1 `msvcrt.lib` and `oldnames.lib`, and for the DLLs with a static C runtime (`StateMachine.dll`, `Intro.dll`) `libcmt.lib` and `kernel32.lib` -> `netsdk11\` |
| Visual Studio .NET 2003 disc (mounted ISO or a copy of it) | Visual Studio .NET 2003 (VC 7.1) | - | `Vc7\atlmfc\lib\atls.lib`: `8b352ea9c19c64d158086b50041d604d8b0a20930c74feedfa5a2c831ba31bf4` | ATL 7.1: `Vc7\atlmfc\include\*` and `atls.lib` -> `vs2003\atlmfc\` |
| `dx90asdk.exe` (for the DLLs, not for `sh3.exe`) | Microsoft DirectX 9.0a SDK (English; readme April 2003, its `d3dx9.lib` is the December 2002 D3DX) | 228,726,880 | `cc4a64f9b408270ddf32d990dea11a70c7cf038167da051ec14546efed056815` | the DirectX headers (`Include\`, 180 files), `Lib\d3d9.lib` and `Lib\d3dx9.lib` (the static D3DX the original `Kernel.dll` linked), `Lib\dsound.lib` (`Sound.act`), `Lib\strmiids.lib` (`Intro.dll`) -> `dxsdk_2003\` |

The DirectX 9.0a SDK can also be given as the self-extractor inside the download, `dx9asdk.exe`
(233,182,720 bytes, SHA-256 `248e37cc0c25463e7ea2f85a58e72ea79a0b4dd63b3f54792e14ef20bdcd68d0`), or as the
folder it unpacks to, recognised by its `Microsoft DirectX 9.0 SDK.msi` (3,365,376 bytes, SHA-256
`32c43dabe8f570f2226385ab429efb65f9e9a00a465a85bcc84af468a3d31d5e`). It is needed only for the DLLs: without
it, build `sh3.exe` alone with `-NoKernel`.

PSDK cabinets (SHA-256):

| Cabinet | SHA-256 |
|---|---|
| PSDK-FULL.1.cab | `e20fa695e5ac114671cc975e48a73ba593670434ab4b8dce895df0234d93f9df` |
| PSDK-FULL.2.cab | `d65e116ce802cd2d01c74251dd309465bbea83d34bf5a609c8ac9093d82344b3` |
| PSDK-FULL.3.cab | `2b7bb79ed2db093a88566280e85c187525a9085f1ab6a0ab6ae4dea95d3f153f` |
| PSDK-FULL.4.cab | `7af87c1f182c1c0ee5583e796672ddacb0cf1fa9742ac4803777f3233a439708` |
| PSDK-FULL.5.cab | `8cb82051eed5697bd24333eae1cfb749829237e530844d6475eec8e0551b70d8` |
| PSDK-FULL.6.cab | `71fac82b1d213fb4a0aed4a7a71e304521fe842cbd66cca8017ef570a342c581` |
| PSDK-FULL.7.cab | `1873c835afa4a6c47fd2a24fe5203641aff743863f6ac5e3938fac94e804cd67` |
| PSDK-FULL.8.cab | `eb4e0447554f117f719da09859547979913420beb0e666f65220689afe713eba` |
| PSDK-FULL.9.cab | `66759d83844b7497903bdd20a8164a31bf46c4648f11a6dd04aaa067b054d6fe` |
| PSDK-FULL.10.cab | `a802fcca9eff773d44fb7306c01ec34072098fecdaed570fdb8ab049af458594` |
| PSDK-FULL.11.cab | `a0bf3e3467026ca7e8dc33e4e7977ce1ae8ec22d91e0d0ea93ba9d9233f650d2` |
| PSDK-FULL.12.cab | `6c208a15529be78f92c1c5e937b4e87aa5b23b8fd5f93d129050579687b20786` |
| PSDK-FULL.13.cab | `350e24f5dd52d8c5c7d20afc5874b2c0867429d95d59b18ad2cd7d4466006b48` |

Where these came from:

* The **Toolkit, PSDK and .NET SDK** were free downloads from the Microsoft Download Center. Microsoft has
  withdrawn them, but archived copies circulate (for example on archive.org); the SHA-256 values above are
  the check. You need Toolkit **1.01**: the original 1.00 `VCToolkitSetup.exe` (32,952,488 bytes, SHA-256
  `03aad135...`) has compiler 13.10.3052, which generates different code.
* **Visual Studio .NET 2003** was never free (MSDN or retail discs). The build uses only its ATL 7.1 headers
  and `atls.lib`, copied from the disc's uncompressed
  `Program Files\Microsoft Visual Studio .NET 2003\Vc7\atlmfc`. Nothing on the disc is run.
* The **DirectX 9.0a SDK** was a free download as well. It must be **9.0a**: `Kernel.dll` links its
  `d3dx9.lib` statically, and the 9.0, 9.0b and later SDKs ship other D3DX code. The download is an
  IExpress package around a WinZip self-extractor; the script reads both as data.

### Third-party source archives (for Sound.act)

`Sound.act` contains three public libraries, which the build compiles from their release sources. Their code
is **not** in the repository, and nothing of them may be committed: the setup gets the archives, checks them
and every source file in them by SHA-256 against `re/tools/data/third_party.json`, and extracts them into the
tooling folder (`<tools>\third_party\`, or `-ThirdParty <folder>`). The build reads the sources as data and
never runs a script, makefile or configure of theirs. 1.4b shipped libogg 1.0, libvorbis 1.0 and an mpglib port;
since 2026-12-17 (the user's decisions) the build uses libogg 1.3.6, libvorbis 1.3.7 and dr_mp3.

| Archive | What it is | Size (bytes) | SHA-256 | Licence | URL |
|---|---|---|---|---|---|
| `libogg-1.3.6.tar.gz` | libogg 1.3.6 (Ogg framing; `framing.c`, `bitwise.c` are used) | 604,469 | `83e6704730683d004d20e21b8f7f55dcb3383cdf84c0daedf30bde175f774638` | BSD | `https://downloads.xiph.org/releases/ogg/libogg-1.3.6.tar.gz` |
| `libvorbis-1.3.7.tar.gz` | libvorbis 1.3.7 + vorbisfile (the encoder `vorbisenc.c` is not used) | 1,658,963 | `0e982409a9c3fc82ee06e08205b1355e5c6aa4c36bca58146ef399621b0ce5ab` | BSD | `https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.gz` |
| `dr_mp3-0.7.4.h` (saved as `dr_mp3.h`) | dr_mp3 0.7.4, one header (decoder core from minimp3, CC0); only its low-level `drmp3dec_*` API is used | 198,998 | `f5c8020eeebb79877184432efdd2651f24869f5bb8f379d45450fd0aed1ee915` | MIT-0 (MIT No Attribution) | `https://raw.githubusercontent.com/mackron/dr_libs/aec2dd20667f54acfdb66031217df6d240f56c52/dr_mp3.h` (tag `mp3-0.7.4`) |

The xiph hashes are the ones xiph publishes (`SHA256SUMS` next to the archives). Two more archives are pinned in
the manifest for the tests only, never for a build: `libogg-1.0.tar.gz` (222,625 bytes, SHA-256
`920fa2a0924d66884825d36a2e843de069cfdf1af01945d05da25999bbd6396c`) and `libvorbis-1.0.tar.gz` (749,064 bytes,
`8ef7507c22aaddb9d99a4341c5b3e720932541f4b75b08f19fce473f054c620f`), the versions 1.4b linked, which
`src\tests\Sound\run_ogg_compare.py` decodes the game's OGG files with for comparison
(`python re\tools\third_party.py extract --package libogg-1.0 --package libvorbis-1.0 --download`).

Put them into the `-Installers` folder (any subfolder, any name: found by size and SHA-256), or let the setup
download the missing ones from the URLs above (checked by SHA-256; never with `-NoDownload`). If an archive
can be neither found nor downloaded, the script stops and prints its URL, size, SHA-256 and the folder to put
it in. Without the archives, `-NoDlls` builds `sh3.exe` and `Kernel.dll` only. Which code comes from where
and under which licence: `src\...\Sound\THIRD_PARTY.md`.

### Python

* **Python 3.8 or newer** for Windows (tested with 3.13), on PATH as `python`, or pass `-Python <path>`.
* `pip install olefile pefile capstone`. `capstone` is used by the DLL checks (`check_dll.py` compares the
  code of vftable slots that have no name; without it the checks of `StateMachine.dll`, `MessageNet.dll` and
  `SimData.dll` stop with a `ModuleNotFoundError`; `build.cmd` tests for it up front unless `-NoDlls` / `-NoKernel` is given). `olefile` reads the `.msi` databases during the setup (not needed with
  `-UseMsiexec` or `-SkipSetup`). `pefile` reads the icon out of your `sh3.exe` and the DLLs for their checks
  (not needed with `-NoIcon` and `-NoKernel`).

### Your game files

Your installed game folder (`-GameDir`; by default the folder of `-GameExe`) is read as data only:

* **The icon** of your `sh3.exe` (1.4b: retail, Steam or GWX). It is game art and not in the repository;
  `-NoIcon` builds without it.
* **The original DLLs and `.act` files**, which each built image is checked against (and RAD's
  `binkw32.dll`, whose export names make `movietex.act`'s import library). Each check needs the **1.4b
  original** of that image; the Steam copies are. GWX ships six images patched (`CameraBehavior.act`,
  `EnvSim.act`, `SH3Collisions.act`, `SH3Sim.act`, `SH3Sound.act`, `FileManager.dll`): for those the script
  builds the image, **skips its check** and says so. `-VanillaDir <folder>` names a folder with the 1.4b
  files (a Steam or retail installation, or a backup of the six), which the checks then use.

Everything else the link needs is committed as text under `re/tools/data/` (symbol names and numbers, no game
bytes).

### Disk space

About 0.5 GB of downloads and 0.45 GB at the peak of the setup; the tooling folder ends at about 115 MB (the
unpacked setup files are deleted). The DirectX SDK adds 0.23 GB of download and leaves 13 MB; the
third-party sources about 12 MB. A build's output takes about 120 MB (objects, maps and logs).

### Paths

The build compiles straight from the clone's `src\` folder; any clone location and drive works. (The
byte-identical build of tag `v1.3` compiled through `E:\ubi_projects`, the original's build path, and with a
fixed-length compiler TMP folder, because both change the generated bytes; a functional build needs neither.
The only visible difference is the path in the game's assertion texts.)

**Building a release: keep your folder names out of the images.** The assertion texts are `__FILE__` strings, and
for headers the compiler stores the full path, so the images contain the path of your clone: `build.ps1` compiles
from `<clone>\src` (the folder of `build.cmd` plus `src`; it sets `SH3_ROOT` to the clone and `SH3_UBI` to
`<clone>\src` for the Python tools). A build made in `C:\Users\<you>\projects\sh3` publishes that path, in lower
case, about 12 times in `sh3.exe` and 2 to 40 times in each of `SH3Controllers.act`, `EnvSim.act`,
`CameraBehavior.act`, `Sound.act`, `SH3Sound.act` and `Particles.act` (the originals carry `e:\ubi_projects\...`
in the same places). For a build you hand out, reach the clone through a fixed short path and run the build
from there, so that only that path is in the strings:

```bat
subst S: C:\Users\<you>\projects\sh3
S:\build.cmd -Tools ... -Out ...
subst S: /d
```

(or a junction: `mklink /J C:\sh3 C:\Users\<you>\projects\sh3`, then `C:\sh3\build.cmd ...`). The strings are
then `s:\src\silenthunter_root\...`. `-Out` and `-Tools` may be anywhere: they are not stored in the images
(the linker's map files, which name the object folders, stay in the output folder; do not ship them if their
paths matter to you). To check a build: search the images for your user name or folder name as ASCII text.

## Usage

```
build.cmd -Installers D:\sh3-installers -VS2003 F:\ -GameExe "C:\Games\Silent Hunter III\sh3.exe"
build.cmd -SkipSetup -GameExe "C:\Games\Silent Hunter III\sh3.exe"          (later runs)
```

The first run unpacks and checks the toolchain, then builds. The steps:

1. **Setup** (skipped with `-SkipSetup`): the installers are verified by SHA-256 and unpacked as data (the
   Toolkit's `.msi` from its launcher, the PSDK and .NET SDK `.msi` databases into administrative-image
   layouts with Windows' own `cabinet.dll`, the DirectX SDK from its ZIP payload, ATL from the disc), the
   third-party archives are found or downloaded, checked and extracted, and every one of the files the build
   uses is checked against the manifests in `re/tools/data/*/tools.sha256`.
2. **Source path**: the clone's `src\` folder.
3. **sh3.exe**: `re\tools\build_exe.py` compiles every translation unit with the build's defines and links
   them in one plain link, then checks the exports (`CP_GetInterface`, `SH3_StabilityEnabled`,
   `SH3_StabilitySwitch`), that the imported DLLs are the original's, and that the buffers SSE code needs
   aligned are 16-aligned.
4. **Kernel.dll**: `re\tools\build_kernel.py`, with multisample antialiasing and the stage-2 fixes, checked
   against your original `Kernel.dll`.
5. **The other 26 DLLs and plugins**: `re\tools\build_all_dlls.py`, in dependency order, each linked against
   our own builds' import libraries and checked with `re\tools\check_dll.py` against your original (exports and
   ordinals, the imported DLLs (imported names that differ are listed, not failed), exported vftables slot by slot, exported data, sections, base). The script stops if any
   image fails to build or fails its check; details are in `<out>\dlls\<image>\build.log` and `check.json`.

**The output** (`build\sh3exe_cp_mod\` by default, `-Out` to change it) holds what goes into the game folder,
all in one folder as the game keeps them: `sh3.exe`, `communitypatches.ini` (a copy of
`dist\communitypatches.ini`), `Kernel.dll` and the other 26 DLLs and `.act` files. Maps for turning a crash
address into a function name: `sh3.map`, `Kernel.map`, and `<out>\dlls\<image>\` for the others. The game
folder's other DLLs are not the game's code and are not built: `binkw32.dll`, `EaxMan.dll`, `dbghelp.dll`,
`msvcr71.dll` / `msvcp71.dll` (our DLLs import these two as the originals do) and `sh3.dll` (StarForce, out of
scope).

The SHA-256 of the images differs per build (the linker writes the current time); compare builds with
`re\tools\check_dll.py`, not by hash. To rebuild after a source change, run again with `-SkipSetup`.

### Switches

| Switch | What it does |
|---|---|
| `-Installers DIR` | The folder with the downloads (setup; with `-SkipSetup` it adds missing pieces). |
| `-VS2003 DIR` | The Visual Studio .NET 2003 disc (setup). |
| `-GameExe FILE` / `-GameDir DIR` | Your `sh3.exe` (icon) and game folder (the originals for the checks). Without a game folder the DLLs are built without their checks, with a warning. |
| `-VanillaDir DIR` | A folder with 1.4b originals for the images your game folder has only patched (GWX's six). |
| `-KernelOriginal FILE` | The original `Kernel.dll` for its check (default: in the game folder). |
| `-SkipSetup` / `-SetupOnly` | Use the existing tooling folder (still checked) / stop after the setup. |
| `-Tools`, `-Out`, `-ClTmp`, `-ThirdParty` | Set the folders. `-Tools`: the tooling folder, default `<clone>\tools` (not tracked by git). A second clone or a git worktree has no tooling folder of its own: pass `-Tools <the folder of the first setup>` together with `-SkipSetup`, or the toolchain check fails. `-ClTmp`: the compiler's temporary folders, default `<Tools>\t`. `-ThirdParty`: default `<Tools>\third_party`. |
| `-Mode cp+mod` / `cp` / `mod` | What `sh3.exe` contains: the community patches and the display code (default), the community patches alone, or the display code alone (then our plugins behave as the 1.4b ones). The stage-2 fixes are in every mode. |
| `-NoKernel` | Build `sh3.exe` alone (no DirectX SDK or third-party archives needed). |
| `-NoDlls` | Build `sh3.exe` and `Kernel.dll` only (no third-party archives needed). |
| `-NoIcon` | Build without the icon. |
| `-NoLaa` | Build `sh3.exe` without the large-address-aware flag. |
| `-NoDownload` | Never download the third-party archives. |
| `-UseMsiexec` | Unpack the `.msi` files with Windows Installer (about 700 MB more; still nothing installed). |
| `-AllowPathMismatch`, `-Native` | Accepted for older command lines; do nothing. |
| `-Jobs N` | Parallel compiles (default 2). |

### Install

Into a **copy** of the game folder, never your only install: back up the copy's originals (for example into a
subfolder `orig\`), then copy every file of the output folder next to its `sh3.exe`.

* All 27 images are ours. Our six plugins replace GWX's patched ones and carry the community patches'
  plugin-side features themselves; **GWX's patched plugins must not be used with this build** (they read and
  write the exe at fixed addresses this build does not keep). GWX's data files stay.
* Remove a `d3d9.dll` / `d3d9.ini` wrapper (GWX's or a mod's): the display settings are in
  `communitypatches.ini` `[Display]` ([modernization/RESOLUTION.md](modernization/RESOLUTION.md)).
* Edit `communitypatches.ini`: [community-patches/communitypatches.ini.md](community-patches/communitypatches.ini.md).
* What to test and report: [stability/PLAYTEST.md](stability/PLAYTEST.md).

### Your machine

Every script finds its folders the same way (`re\tools\sh3config.py`; `toolpaths.py` for the Python tools,
`vs\sh3paths.ps1` for `build.cmd` and `build_vs.cmd`): an environment variable, else the file `sh3paths.ini` at the
repository root, else a default derived from the clone. Nothing assumes a drive or a folder layout. Git ignores
`sh3paths.ini`; a git worktree without one uses the main clone's. Write and check it with:

```
python -I re\tools\setup_paths.py --tools D:\sh3tools --game "D:\Games\Silent Hunter 3"   (writes the values given)
python -I re\tools\setup_paths.py --check                                                  (prints what is found)
```

Without `--game`, the script looks for a Steam installation. Every setting is optional:

| Setting (`[paths]`) | Variable | Default | Needed for |
|---|---|---|---|
| `tools` | `SH3_TOOLS` | `<repo>\tools` | the VC7.1 build and its test column; the VS2022 build keeps `dxsdk_jun10\` and `third_party\` there |
| `build_path` | `SH3_UBI` | `<repo>\src` | only the byte-matching relink tools: the path the original build compiled from |
| `third_party` | `SH3_THIRD_PARTY` | `<tools>\third_party` | the extracted third-party sources |
| `vanilla` | `SH3_VANILLA` | `<main clone>\vanilla` | tests that read the original 1.4b images |
| `game` | `SH3_GAME` | none | tests that read a stock installation's data |
| `gwx`, `onealex` | `SH3_GWX`, `SH3_ONEALEX` | `<main clone>\GWX` if present / none | tests that read those mods' data |
| `ffmpeg` | `SH3_FFMPEG_DIR` | none | the FFmpeg part of the x64 Bink test |

A test whose folder is not configured or missing prints `SKIP` with the setting to add. Without the VC7.1 tools,
`run_all.py` skips its VC7.1 column (and the differentials between the toolchains). A machine with only Visual
Studio 2022 still runs the VS2022 builds and the VS2022 and x64 test columns.

**The toolset pin.** The VS2022 build is pinned to one MSVC toolset and Windows SDK (`vs\Directory.Build.props`).
Without those components, set `[toolset] pinned = 0` (`setup_paths.py --unpinned`, or `SH3_PINNED_TOOLSET=0`). The
build and the test harness then use the newest MSVC toolset of the newest Visual Studio 2022 and the newest Windows
SDK, with a warning. Results can differ from the reference builds (another compiler), so release builds and
reference comparisons stay pinned.

## Running the scripts by hand

Set up what `build.cmd` sets up itself: the tooling folder unpacked by `build.cmd -SetupOnly`, and the
variables `SH3_TOOLS` (the tooling folder), `SH3_ROOT` (the clone), `SH3_UBI` (the clone's `src` folder),
`SH3_CLTMP_ANYLEN=1` (compiler TMP folders of any length) and, for the DLLs, `SH3_THIRD_PARTY`.

`re\tools\toolpaths.py` takes the clone the script lies in (`SH3_ROOT`), its `src` folder (`SH3_UBI`) and the
tools folder of `sh3paths.ini` when the variables are not set ("Your machine" above), so a second clone or a git
worktree builds its own sources. `build.cmd` sets them to its own clone. Then:

```
python re\tools\sh3_icon.py <your sh3.exe> sh3.ico
python re\tools\build_exe.py OUT (--icon sh3.ico | --no-icon) [--mode cp|mod|cp+mod] [--jobs N] [--no-laa] [--reuse]
python re\tools\build_kernel.py OUT\kernel --stability [--jobs N] [--original <game folder>\Kernel.dll]
python re\tools\build_all_dlls.py OUT\dlls --exclude kernel --implib-dir OUT\kernel --stability [--jobs N] [--only A,B]
                                  [--original-dir <game folder> ...]
python re\tools\build_dll.py IMAGE OUT [--original <game folder>\<dll>]        (one image; --list names them)
python re\tools\check_dll.py ORIGINAL NEW --image IMAGE
python re\tools\third_party.py extract [--search <folder>] [--download]       (Sound.act's sources)
```

Copy `dist\communitypatches.ini` next to `OUT\sh3.exe` (`build.cmd` does). Without `--stability` the DLLs are
built without the stage-2 fixes.

## Visual Studio 2022 build

The build to play. **State (2026-12-17):** stage 3a is done: all 28 images (sh3.exe, Kernel.dll and the 26 other
DLLs / `.act`) build with the pinned VS2022 toolset and the current CRT, with the v2.0 export tables
([modernization/STAGE3A_WORKPLAN.md](modernization/STAGE3A_WORKPLAN.md)). Since stage 3b every image uses SSE2
floating point and our math library sh3libm (musl), so the x86 and the coming x64 build compute the same; the
results may differ from v2.0 in the last bits, and a `double` intermediate restores 1.4b's result where a test
shows a change ([modernization/STAGE3_PLAN.md](modernization/STAGE3_PLAN.md)). The cleanup of the byte-matching
devices (C0-C10) is done on this branch ([cleanup/CLEANUP_WORKPLAN.md](cleanup/CLEANUP_WORKPLAN.md)), and the test suites
run on both toolchains (`src\tests\run_all.py`, [Tests](#tests)). Sound.act is built with libogg 1.3.6,
libvorbis 1.3.7 and dr_mp3 0.7.4 (both toolchains). This build does **not** load saves made at sea by the original
game or the v2.0 builds (STAGE3A_WORKPLAN.md decision 1; the snapshot save format of 3b will change that): play
it in a **copy** of the game folder. The player's machine needs the Visual C++ 2015-2022 Redistributable (x86)
and `d3dx9_43.dll` (DirectX End-User Runtime).

### What you need

* **Visual Studio 2022** (Community is enough), any install folder, with the workload "Desktop development with
  C++" and these components (Visual Studio Installer, Modify, Individual components):
  * **MSVC v143 - VS 2022 C++ x64/x86 build tools (v14.44-17.14)**: the build is pinned to this toolset (folder
    `14.44.35207`, cl 19.44.35230). A newer default toolset in the same Visual Studio does not matter: the build
    selects the pinned one.
  * **Windows 11 SDK (10.0.26100.0)**.
  * **C++ ATL for v143 build tools (x86 & x64)** (for sh3.exe and Intro.dll).
* **The June 2010 D3DX files** in `<tools>\dxsdk_jun10\` (`Include\d3dx9*.h`, `Lib\x86\d3dx9.lib`, and `Lib\x64\d3dx9.lib` for the x64 build): the setup step
  `vs\setup\dxsdk_jun10.py` extracts them from Microsoft's `DXSDK_Jun10.exe` (read as data, never run). The game
  then needs `d3dx9_43.dll` (DirectX End-User Runtime) on the player's machine.
* For Sound.act: the verified third-party archives or sources (libogg 1.3.6, libvorbis 1.3.7, dr_mp3 0.7.4: the table above; `<tools>\third_party\`, as for the VC7.1 build). The setup step finds them below `-Installers` or in `<tools>\third_party\_downloads\`, else downloads the missing ones from their URLs (checked by size and SHA-256; never with `-NoDownload`), and compiles libvorbis / libogg with VS2022 (`vs\thirdparty\build_third_party.py`, `/arch:SSE2`; libvorbis' x87 `vorbis_ftoi` replaced by its SSE2 form through a forced header, `vs\thirdparty\vorbis\vorbis_ftoi_sse2.h`). It rebuilds them whenever the manifest changes (a stamp next to the libraries).
* For every image: **musl 1.2.6**, the sources of our math library `sh3libm` (below; the VC7.1 build does not need it). The setup step extracts and verifies them into `<tools>\third_party\musl-1.2.6\` from the archive, found in `<tools>\third_party\_downloads\` or below `-Installers` (never downloaded by `build_vs.cmd`; `python re\tools\third_party.py extract --download` fetches it):

  | Archive | What it is | Size (bytes) | SHA-256 | Licence | URL |
  |---|---|---|---|---|---|
  | `musl-1.2.6.tar.gz` | musl 1.2.6: only 25 files of `src\math\` and `src\internal\libm.h` are used | 1,082,499 | `d585fd3b613c66151fc3249e8ed44f77020cb5e6c1e635a616d3f9f82460512a` | MIT (the fdlibm files: Sun's permissive notice; exp / log / pow: Arm, MIT) | `https://musl.libc.org/releases/musl-1.2.6.tar.gz` (signature `musl-1.2.6.tar.gz.asc`, key `8364 8929 0BB6 B70F 99FF DA05 56BC DB59 3020 450F`) |
* Python for the setup steps (D3DX extraction, `binkw32.lib`, libvorbis / libogg, musl); MSBuild itself needs no Python.

Visual Studio is found through `vswhere.exe` (in `%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\`, where
the Visual Studio Installer puts it); no install path is written anywhere.

### Usage

```
build_vs.cmd -Tools E:\tools                                    (the whole solution into build\vs2022\Release)
build_vs.cmd -Tools E:\tools -Out D:\sh3-out -Project StateMachine,property
build_vs.cmd -Tools E:\tools -Target Validate                   (load and check all projects, compile nothing)
build_vs.cmd -Tools E:\tools -Setup -Installers D:\sh3-installers   (run the D3DX setup step first)
```

| Switch | What it does |
|---|---|
| `-Tools DIR` | The tooling folder (default `%SH3_TOOLS%`, else `sh3paths.ini` `tools`, else `<repo>\tools`); holds `dxsdk_jun10\` and `third_party\`. |
| `-Out DIR` | The output folder in the game folder's layout (default `build\vs2022\Release`): the images, `.map` and `.pdb` files, `communitypatches.ini`; intermediates and import libraries in `<Out>\obj\`, the MSBuild log in `<Out>\msbuild.log`. |
| `-ThirdParty DIR` | The third-party sources: Sound.act's and musl's (default `<Tools>\third_party`). |
| `-Project A,B` | Build only these projects (and the projects they link against). |
| `-Arch x86/x64/both` | The platform: `x86` (default, Release / Win32), `x64` (Release / x64, stage 3c: [x64 build](#x64-build-stage-3c)), or `both` (x86, then x64, each into its default folder; not with `-Out`). |
| `-Target Build/Rebuild/Clean/Validate/Compile` | What MSBuild does (default Build). `Compile`: the TUs of every project, no link and no build of referenced projects; a failing project does not stop the others (within a project MSBuild stops at the first failing batch of TUs); the x64 port's compile status. |
| `-Setup` / `-NoSetup` | Run the setup steps even if their outputs exist / never. By default each runs when its output is missing: the D3DX files (`vs\setup\dxsdk_jun10.py`), and into `<Out>\obj\thirdparty\` `binkw32.lib` (`vs\thirdparty\binkw32\make_binkw32_lib.py`, when movietex or sh3 is built) and `sound_vorbis.lib` / `sound_ogg.lib` (`vs\thirdparty\build_third_party.py`, whenever Sound is built: it does nothing while its stamp is current); and musl's sources into `<ThirdParty>\musl-1.2.6\` (`re\tools\third_party.py extract`). |
| `-DxSdkExe FILE`, `-Installers DIR` | `DXSDK_Jun10.exe` for the setup step (or a folder to find it and the third-party archives in). |
| `-NoDownload` | Never download Sound.act's third-party archives (they must be below `-Installers` or in `<ThirdParty>\_downloads\`). |
| `-Icon FILE` | `sh3.ico` for sh3.exe (`python re\tools\sh3_icon.py <your sh3.exe> sh3.ico`); without it sh3.exe has no icon. |
| `-Jobs N` | Parallel projects (default: all processors; each project also compiles its TUs in parallel). |
| `-Verbosity`, further `/p:...` arguments | Passed to MSBuild. |

The wrapper checks the pin before it starts MSBuild and names the component to install when something is
missing. **Inside Visual Studio**, open `sh3.sln` and build Release / Win32; set the environment variable
`SH3_TOOLS` to the tooling folder first (the IDE has no `-Tools` and MSBuild does not read `sh3paths.ini`), or keep
the tools in `<repo>\tools`. An unpinned toolset needs `build_vs.cmd` (it passes the toolset it found to MSBuild).

### x64 build (stage 3c)

**State (2026-12-18, X3 and X4 of [modernization/STAGE3C_WORKPLAN.md](modernization/STAGE3C_WORKPLAN.md) done):**
every image builds for x64, the x64 test columns pass (`run_all.py --x64`), and the function differential finds x64
equal to our x86 build. It has not been played yet (X5): install it into a separate copy of the game folder as
`dist/README_x64.txt` says (the build copies that file and `get_ffmpeg.ps1` into the x64 output folder).

```
build_vs.cmd -Tools E:\tools -Arch x64                         (into build\vs2022\x64\Release)
build_vs.cmd -Tools E:\tools -Arch x64 -Target Compile         (compile every project, no link: the port's status)
build_vs.cmd -Tools E:\tools -Arch both                        (x86 into build\vs2022\Release, then x64)
```

What differs from x86 (everything else is the same, from the same generated projects):

* The compiler is the pinned toolset's `bin\Hostx64\x64\cl.exe`; `SH3CheckToolchain` checks it, the Windows SDK's
  `um\x64` libraries and ATL's `atlmfc\lib\x64` (the Visual Studio components above include x64).
* The output folder is `build\vs2022\x64\Release` (intermediates in its `obj\`), never the x86 folder.
* No `/arch` (SSE2 is x64's own float model) and no `/Oy`; `/fp:precise` as on x86.
* **D12:** the warnings C4311, C4312, C4302, C4826 (pointer truncation, sign extension) and C4263, C4264 (a member
  function that no longer overrides / hides a base virtual) are errors (`/we`; the property
  `SH3X64WarningsAsErrors` in `vs\Directory.Build.props`). The x86 build is unchanged (`/W3`).
* D3DX from `<tools>\dxsdk_jun10\Lib\x64\d3dx9.lib` (extracted by the same setup step); libogg / libvorbis built
  for x64 (`build_third_party.py --arch x64`) into `<Out>\obj\thirdparty`.
* Left out: `vs\shared\ftol_compat.cpp` (naked x87 helpers, x86 only) and RAD's `binkw32.lib` (32-bit). On x64
  movietex.act plays the menu movie with FFmpeg 9.x, loaded at run time from the game folder (D5-D7; the player
  fetches it with `dist/get_ffmpeg.ps1`: avformat-63, avcodec-63, avutil-61, swscale-10 and swresample-7). The
  suite `movietex FFmpeg` needs `SH3_FFMPEG_DIR` set to a folder with those DLLs, else its FFmpeg part prints SKIP.
* D15: x64 images load above 4 GB (bases 0x140000000 / 0x180000000) with `/DYNAMICBASE /HIGHENTROPYVA`; the
  fixed bases and `/DYNAMICBASE:NO` stay x86 only.
* The player's machine needs the Visual C++ 2015-2022 Redistributable **(x64)** and the x64 `d3dx9_43.dll`
  (DirectX End-User Runtime).
* `-Target Compile` builds the target `ClCompile` of every project with `BuildProjectReferences=false`, so a
  project's errors do not stop the others. Within one project MSBuild stops at the first failing batch of TUs.

The layout assertions of the in-memory x86 structures (`ENG_ASSERT_SIZE` / `_OFFSET`) are checked on x86 only;
saved, network and interface structures use `ENG_ASSERT_ARCH(value, x86, x64)` (D10).

### How it is put together

| File | What it is |
|---|---|
| `sh3.sln` | The solution: 28 projects in the folders DLLs, Plugins and Game, and `sh3libm` in Third party. Release / Win32 (x86) and Release / x64 (stage 3c). |
| `vs\projects\<Image>\<Image>.vcxproj` (+ `.filters`) | One project per image. **Generated** by `vs\gen_projects.py` from `re\tools\dll_recipes.py`, `re\tools\data\sh3exe_build\recipe.json` and the `build.json` files, so the TU lists, defines, include folders and per-TU flags stay those of the VC7.1 build. Do not edit them: change the data or the generator and run `python vs\gen_projects.py` (`--check` tells whether they are current; `re\tests\test_vs_projects.py` runs it; `--report` lists the devices left out). |
| `vs\Directory.Build.props` | The pin (`SH3PinVCToolsVersion`, `SH3PinMscFullVer`, `SH3PinWindowsSdk`, `SH3PinPlatformToolset`), `VCToolsVersion` / `WindowsTargetPlatformVersion` / `PlatformToolset` from it, the folders (from `-Tools` / `-Out` / ... or the environment), the defines every TU gets (`STAB_ENABLED`, ...). |
| `vs\props\sh3.common.props` | The settings every image shares: `/arch:SSE2 /fp:precise` (since STAGE3_PLAN 3b), C++17, `/permissive- /Zc:strictStrings-`, `/EHsc`, `/W3`, `/Oy`, no precompiled headers, fixed bases with `/DYNAMICBASE:NO`, `/OPT:REF`, maps and PDBs, the D3DX folder after the Windows SDK, `ftol_compat.cpp` in every x86 image, the x64 settings (no `/arch`, no `/Oy`, D12's warnings as errors), and the math library: `sh3_math.h` forced into every TU, `sh3libm` built first and linked into every image. |
| `vs\thirdparty\musl\` | **Our math library**, `sh3libm.lib` (`sh3libm.vcxproj`, written by hand): musl 1.2.6's `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `exp`, `log`, `log10`, `pow`, compiled unchanged from the verified sources, always `/arch:SSE2 /fp:precise /Gv`, so the x86 library gives the x64 one's results bit for bit. `lm_api.c`: the entry points the game calls (`lm_sin` ... `__cdecl`; the float forms are the double function rounded to float). `include\`: the small headers musl needs under MSVC. `build_sh3libm.py`: the same library for the native tests. |
| `vs\shared\sh3_math.h` | Forced into every TU after `toolchain_check.h`: sends `sin(...)` ... `pow(...)`, their float and long double forms to `lm_*` (function-like macros: a variable named `log` stays itself; the overloads a TU sees do not change). A hand declaration of one of these functions must write its name as `(__cdecl atan2)` (SimData.h). |
| `vs\check_math.py` | After a build: every image's transcendental functions are sh3libm's (no CRT math import, no x87 `fsin` ... instruction, no static CRT math object), with the known exception (the static CRT's printf `log10`) named; libvorbis has none since 1.3.7 (its math goes to sh3libm through `sh3_math.h`). |
| `vs\Directory.Build.targets` | `SH3CheckToolchain` (runs first in every project: toolset, SDK, ATL and required files, each error naming what to install or run), `SH3Validate`, the copy of `dist\communitypatches.ini` and `dist\THIRD_PARTY_NOTICES.txt` next to sh3.exe. |
| `vs\shared\toolchain_check.h` | Forced into every TU (`/FI`): `#error` unless `_MSC_FULL_VER` is 194435230, x86 or x64, `/arch:SSE2` on x86 (not x87, not AVX), not `/fp:fast`, C++17. |
| `vs\shared\ftol_compat.cpp` | VC7.1's float-to-integer conversion (`_ftol2` and the five other helper names of the CRT's `ftol2.obj`): `(int)3e9` is -1294967296 as in v2.0, not -2147483648. With `[Debug] FtolLog=1` it logs every `(int)` / `(short)` cast site that gets a value outside the int range, NaN or infinite to `FtolLog.log`; `vs\ftollog_report.py FtolLog.log` lists them by function. |
| `build_vs.cmd`, `build_vs.ps1` | The wrapper (vswhere, the pin check, the setup steps, MSBuild). |
| `vs\vs_toolset.py` | The same toolset lookup for Python (the pin, vswhere, the pinned SDK): used by the setup steps that compile (`vs\thirdparty\...`) and by the native tests' `--vs2022`, so they never take Visual Studio's default toolset. `python vs\vs_toolset.py` prints what it finds. |
| `vs\compare_image.py` | `compare_image.py <v2.0 image> <VS2022 image> --ref-map <v2.0 map>`: the interface comparison with the VC7.1 build (export names and ordinals, exported vftables slot by slot, non-CRT imports with every one-sided import attributed through the maps, header); the CRT and D3DX changes are listed, not failed. |

**The pin.** `vs\Directory.Build.props` sets `VCToolsVersion` to the pinned toolset, which makes MSBuild use
exactly that side-by-side toolset wherever Visual Studio is installed. `SH3CheckToolchain` stops each project when
`VCToolsVersion` differs from the pin (e.g. `/p:VCToolsVersion=...`), when the toolset folder has no cl.exe, or
when the Windows SDK or ATL is missing; and `toolchain_check.h` stops every compile whose cl is not 19.44.35230,
also outside MSBuild. To move the pin, change the `SH3Pin*` values and the fallback in `toolchain_check.h` in one
commit.

**What the projects leave out.** What only the VC7.1 build needs is not in the projects: precompiled headers,
`/NODEFAULTLIB`, the VC7.1 CRT libraries and the implibdata import libraries (the projects link each other's real import libraries through
ProjectReference); `python vs\gen_projects.py --report` lists it per image. (The byte-matching devices the first
projects also left out, the `Placeholder*.cpp` TUs, the name-only `.def` files, `/OPT:WIN98`, sh3.exe's alias
filler and `/FORCE:MULTIPLE`, are gone from the VC7.1 build too since cleanup C10.)

## Tests

```
python src\tests\run_all.py --toolchain both     (every suite, once per toolchain, VC7.1 and VS2022: about 80
                                                    runs; --only NAME,... for some; logs in src\tests\build\all;
                                                    --x64 adds a VS2022 x64 column for the suites that can
                                                    run as x64 programs: X64_SUITES in run_all.py, so far layout)
python -m pytest re/tests                         (tests of the build tools and the build data)
python src\tests\<folder>\run_tests.py             (native unit tests with the original toolchain, per folder:
                                                    Stability, CommunityPatches, Kernel, FileManager, sh3commands, ...)
python src\tests\Kernel\run_tests.py --vs2022      (the same tests built with the pinned VS2022 toolset: Kernel
                                                    run_tests / run_k1 / run_k3 / run_ms, FileManager, SimData)
```

Tests that need a folder this machine does not have (the VC7.1 tools, a game installation) print `SKIP` with
the setting to add ("Your machine" above); `re\tests\test_no_fixed_paths.py` keeps fixed drive paths out of
the scripts.

`src\tests\game\gameinfo` and `src\tests\game\Sea` have not linked since v1.0 (old test drift) and are known
failures.

## Troubleshooting

* **"not found in <folder>: ..."**: a download is missing or a different build. Compare its size and SHA-256
  with the tables. For the Toolkit, make sure you have 1.01.
* **"the 13 PSDK-FULL.N.cab files must be together ..."**: each cabinet names the next one; keep the set in
  one folder under the original names.
* **"... atls.lib has SHA-256 ..."**: that disc is not VS.NET 2003 (VC 7.1), or a localized or service-pack
  variant that was not tested.
* **"FDICreate / FDICopy failed"**: Windows' `cabinet.dll` could not read a cabinet. Re-check the downloads
  and that the staging folder (`<tools>\_stage`) has room.
* **"compile failed: ..."**: look at the TU's error output.
* **"the DirectX 9.0a SDK is needed for Kernel.dll ..."**: put `dx90asdk.exe` into the `-Installers` folder
  (with `-SkipSetup`, pass `-Installers` too: only the SDK is unpacked), or build with `-NoKernel`. A 9.0b or
  later SDK does not work.
* **"Kernel.dll's check needs your original Kernel.dll"**: pass `-KernelOriginal <game folder>\Kernel.dll`.
* **"the third-party sources Sound.act needs are missing"**: the lines above it name each archive, its URL,
  size, SHA-256 and the folder to put it in. A file with another SHA-256 is not accepted. `-NoDlls` builds
  without them.
* **"... DLL build libraries files missing or different"**: a tooling folder from before the DLL builds. Run
  with `-SkipSetup -Installers <downloads>` (the .NET SDK `setup.exe` and the DirectX SDK must be there).
* **"the DLL build failed for N image(s)"**: the lines above name each image and its error or check failure;
  `<out>\dlls\<image>\build.log` and `check.json` have the details. A check failure against a copy that is not
  the 1.4b original is not a build problem: compare its SHA-256 with `re\tools\data\dll_check\<image>.json`.
* **"WARNING: X: check skipped: ... is not the 1.4b original"**: your game folder has a patched copy of that
  image (GWX's six). It was built but not checked; pass `-VanillaDir <folder with the 1.4b files>`.

## Tested / not tested

Tested on the project machine: the setup from the downloads into an empty tooling folder with the repository's
reader (all files equal the project's toolchain, including the DirectX SDK from each of its three forms and the
DLL-build libraries added with `-SkipSetup -Installers`); the third-party archives found by SHA-256 in an
installers folder and extracted; the full build of `sh3.exe` and all 27 DLLs with every check passing, with a
Steam game folder and with a GWX game folder (GWX's six patched copies' checks skipped with a warning).

Not tested: the third-party download over the network (only with `file://` URLs in `re/tests`); `-UseMsiexec`
(no installer may run on the project machine); PowerShell 7 (run with Windows PowerShell 5.1).
