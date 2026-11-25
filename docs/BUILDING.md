# Building sh3.exe from source

`build.cmd` (or `build.ps1`) unpacks the original 2003 Microsoft toolchain into a single tooling folder,
compiles the 159 reconstructed translation units of `sh3.exe` with it and links them. The result is the
from-source `sh3.exe` described in `re/docs/sh3exe-link.md`: every function sits at its original address,
and no byte of the original program goes into it.

Nothing is installed. The setup reads the installers as data and unpacks them. It runs no `setup.exe`,
needs no administrator rights and makes no registry, PATH or Start-menu changes. Every tool ends up
inside the tooling folder, and deleting that folder removes all of it.

## What you need

### Installers

Put the downloads into one folder, for example `D:\sh3-installers`. Any subfolder layout works, because
the script finds each file by its size and SHA-256. The 13 PSDK cabinets must stay together in one
folder under their original names.

| File | Product / version | Size (bytes) | SHA-256 | What the build takes from it |
|---|---|---|---|---|
| `VCToolkitSetup.exe` | Microsoft Visual C++ Toolkit 2003, **version 1.01** (cl 13.10.3077, link 7.10.3077) | 32,948,392 | `c040f6ffbc2259426dd523b7561575fe1704b58bc37092fbfe27b64aefc449f6` | `cl.exe`, `c1.dll`, `c1xx.dll`, `c2.dll`, `link.exe`, the C/C++ headers, `kernel32.lib`: all 182 files -> `vc71\` |
| `PSDK-FULL.1.cab` ... `PSDK-FULL.13.cab` | Microsoft Platform SDK, February 2003, "full download" cabinet set (CoreSDK + Internet Explorer SDK) | 12 x 26,221,140 + 24,343,136 | see the table below | headers and import libraries (`common\include`, `common\Lib`), `RC.Exe` / `RcDll.Dll`, `cvtres.exe` 7.10.2240, IE SDK `Shlwapi.h` -> `psdk2003\` |
| `setup.exe` | Microsoft .NET Framework SDK 1.1 (English, x86) | 111,366,152 | `ebcc8af65b21e7d736797a03b1fbf2fc7f929955cf57f6488c3f52e902d0f7dc` | the VC 7.1 `msvcrt.lib` and `oldnames.lib` -> `netsdk11\` |
| Visual Studio .NET 2003 disc (mounted ISO or a copy of it) | Visual Studio .NET 2003 (VC 7.1) | - | `Vc7\atlmfc\lib\atls.lib`: `8b352ea9c19c64d158086b50041d604d8b0a20930c74feedfa5a2c831ba31bf4` | ATL 7.1: `Vc7\atlmfc\include\*` and `atls.lib` -> `vs2003\atlmfc\` |
| `dx90asdk.exe` (only for `Kernel.dll`) | Microsoft DirectX 9.0a SDK (English; readme April 2003, its `d3dx9.lib` is the December 2002 D3DX) | 228,726,880 | `cc4a64f9b408270ddf32d990dea11a70c7cf038167da051ec14546efed056815` | the DirectX headers (`Include\`, 180 files: `d3d9.h`, `d3dx9*.h`, ...), `Lib\d3d9.lib` and `Lib\d3dx9.lib` (the static D3DX library the original `Kernel.dll` linked) -> `dxsdk_2003\` |

The DirectX 9.0a SDK can also be given in two other forms, found by SHA-256 in the same way: the
self-extractor inside the download, `dx9asdk.exe` (233,182,720 bytes, SHA-256
`248e37cc0c25463e7ea2f85a58e72ea79a0b4dd63b3f54792e14ef20bdcd68d0`), or the SDK folder that it unpacks to,
recognised by its `Microsoft DirectX 9.0 SDK.msi` (3,365,376 bytes, SHA-256
`32c43dabe8f570f2226385ab429efb65f9e9a00a465a85bcc84af468a3d31d5e`; the files are read from beside it). It is
needed only for `Kernel.dll`: without it, build with `-NoKernel` (and `-Mode vanilla` never needs it).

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
  since withdrawn them, but archived copies circulate, for example on archive.org. The SHA-256 values
  above are the check that you have the right files. Two Toolkit setups exist: you need **1.01**. The
  original 1.00 `VCToolkitSetup.exe` is 32,952,488 bytes, SHA-256 `03aad135...`; its compiler is
  13.10.3052, which generates different code.
* **Visual Studio .NET 2003** was never free (it came on MSDN or retail discs). The build uses only its
  ATL 7.1 headers and `atls.lib`, because `sh3.exe` links ATL's `atlbase` / `atlstr` members. The script
  copies those two items from the disc, which keeps its files uncompressed under
  `Program Files\Microsoft Visual Studio .NET 2003\Vc7\atlmfc`. Nothing on the disc is run.
* The **DirectX 9.0a SDK** (`dx90asdk.exe`) was a free download from Microsoft as well, and archived
  copies circulate in the same way. It is needed only for `Kernel.dll`, not for `sh3.exe`. It must be
  **9.0a**: `Kernel.dll` links its `d3dx9.lib` statically, and the 9.0 (December 2002), 9.0b (Summer 2003)
  and later SDKs ship other D3DX code (re/docs/kernel.md, "DirectX SDK provenance"). The download is an
  IExpress package around a WinZip self-extractor. The script reads both as data and runs neither.

### Python

* **Python 3.8 or newer** for Windows (tested with 3.13), on PATH as `python`, or pass `-Python <path>`.
* `pip install olefile pefile`. `olefile` reads the `.msi` databases during the setup and is not needed
  with `-UseMsiexec` or `-SkipSetup`. `pefile` reads the icon out of your `sh3.exe` and the two
  `Kernel.dll` files in the Kernel build's check. It is not needed with `-NoIcon` together with
  `-NoKernel` (or `-Mode vanilla`).

### Game files

None, except the icon. The icon is game art, so it is not in the repository. Give the script your own
installed `sh3.exe` (Silent Hunter III 1.4b: the retail, Steam or GWX copy) with `-GameExe`, and it
copies the icon out of the file's resources. The Steam and GWX copies give the expected icon (SHA-256
`d8d79052...`). The script reads only the resource section and never runs the game. With `-NoIcon`, the
build has no icon: `.rsrc` then lacks the icon group (2,248 differing bytes plus 4 header bytes: the
resource directory size and the `.rsrc` virtual size), and everything else is identical.

The `Kernel.dll` build (all modes except `vanilla`, unless `-NoKernel`) also reads your original
`Kernel.dll`, as data, for its interface check. By default that is the `Kernel.dll` next to `-GameExe`;
`-KernelOriginal <file>` names another one. The Steam and GWX copies are the same file (SHA-256
`db47476c...`); the script warns if yours differs.

Everything else the link needs is committed as text under `re/tools/data/sh3exe_build/`: symbol names
and numbers only, no game bytes. That covers the link order, the import libraries' export lists, the
thunk list, the pull order and the alias names (see "How the build works").

### Disk space

About 0.5 GB for the downloads and 0.45 GB at the peak of the setup: the tooling folder ends at
about 115 MB, and the unpacked PSDK / .NET SDK setup files (about 330 MB) are deleted afterwards. The
DirectX 9.0a SDK adds 0.23 GB of download and about 0.46 GB of staging files while it is unpacked (deleted
afterwards); it leaves 13 MB in `dxsdk_2003\`. The build output takes about 30 MB.

### The drive letter E:

The original was compiled in `e:\ubi_projects\silenthunter_root\...`. Some headers are found next to
the file that includes them, and their `__FILE__` strings, which end up in `.rdata` as assertion texts,
spell that path out. So the build compiles through `E:\ubi_projects`, which must lead to the clone's
`src\` folder:

* If **drive E: exists**, the script makes a directory junction `E:\ubi_projects` -> `<clone>\src` for
  the duration of the build and removes it at the end. It refuses to start if `E:\ubi_projects`
  already exists and leads somewhere else.
* If **there is no drive E:**, the script runs `subst E: <tools>\edrive`, a folder inside the tooling
  folder that holds the junction `ubi_projects` -> `<clone>\src`. It removes the subst at the end. A
  `subst` lasts only for the session and changes nothing permanent.
* If neither works (for example, E: is a DVD drive and you cannot change that), `-AllowPathMismatch`
  builds from the clone path itself. The build then has other `__FILE__` strings and is **not**
  byte-identical: `.rdata` differs, and the data behind those strings moves.

cl's temporary folder must also have a fixed path length: 34 characters, because the length changes
c1xx's heap layout and with it the generated code (`re/tools/cltmp.py`). Its root (`-ClTmp`) can
therefore be at most 20 characters long. The default is `<tools>\t` when that is short enough,
otherwise `E:\t` on the subst drive, otherwise `E:\sh3_cltmp`. The script removes the folder at the
end if it created it.

## What goes where in the tooling folder

`-Tools` defaults to `<clone>\tools`, which git ignores. Any folder works, as long as cl's temporary
folder rule above is met.

```
<tools>\
  vc71\                       Visual C++ Toolkit 2003 1.01, its whole program folder (bin\, include\, lib\, samples\)
  psdk2003\common\include\    Platform SDK headers
  psdk2003\common\Lib\        Platform SDK import libraries (Version, WSock32, AdvAPI32, User32, Shell32, ..)
  psdk2003\x86\Bin\           RC.Exe, RcDll.Dll
  psdk2003\bin\win64\         cvtres.exe (7.10.2240, an i386 program despite the folder name), msvcr70.dll
  psdk2003\iesdk\include\     shlwapi.h (from the IE SDK)
  psdk2003\CoreSDK-x86.msi    (copy of the database, as an administrative image keeps it)
  netsdk11\Program Files\Microsoft Visual Studio .NET 2003\Vc7\lib\   msvcrt.lib, oldnames.lib
  netsdk11\netfxsdk.msi
  vs2003\atlmfc\include\      ATL 7.1 / MFC 7.1 headers
  vs2003\atlmfc\lib\atls.lib
  dxsdk_2003\Include\         DirectX 9.0a SDK headers (only for Kernel.dll)
  dxsdk_2003\Lib\             d3d9.lib, d3dx9.lib
  dxsdk_2003\Microsoft DirectX 9.0 SDK.msi   (only when unpacked from the SDK folder: the copy an administrative image keeps)
  t\                          cl's temporary folders during a build (removed if the script made it)
  edrive\ubi_projects         only without a drive E: (junction -> <clone>\src)
```

The folder names are the ones the build tools expect. `re/tools/toolpaths.py` reads the environment
variables `SH3_TOOLS` (this folder), `SH3_ROOT` (the clone) and `SH3_UBI` (`E:\ubi_projects`), and the
script sets all three. After the setup, the script checks every one of the 1,421 files the build uses
against `re/tools/data/sh3exe_build/tools.sha256`. When `Kernel.dll` is built, it also checks the 182
DirectX SDK files against `re/tools/data/kernel_build/tools.sha256` (the Kernel build's other tools and
libraries are in the first manifest). The whole `Include\` folder is taken, not only the headers the
Kernel TUs include, because it comes first on the include path and so also shadows Platform SDK headers
of the same name (`basetsd.h`, `multimon.h`).

The setup lays out only these files. With `-UseMsiexec`, the three `.msi` databases are instead unpacked
by Windows Installer as full administrative images (`msiexec /a <msi> /qb TARGETDIR=<dir>`): about
700 MB more, and still no installation.

## Usage

```
build.cmd -Installers D:\sh3-installers -VS2003 F:\ -GameExe "C:\Games\Silent Hunter III\sh3.exe"
```

**What it builds (`-Mode`).** On this branch the default is `-Mode cp+mod`: the community patches plus the
modernization (resolution and UI scaling) through `re\tools\build_cp.py`, into `build\sh3exe_cp_mod\`
with `communitypatches.ini` next to `sh3.exe`, followed by the GWX-DLL compatibility check. The other
modes: `-Mode cp` (community patches only), `-Mode mod` (modernization only) and `-Mode vanilla` (only
`re\tools\build_sh3exe.py`: the byte-identical 1.4b `sh3.exe`, compared with the recorded reference hash;
the steps below describe that build, which every other mode also runs first as its reference).
`-NoGwxCompat` and `-NoLaa` pass `--no-gwx-compat` / `--no-laa` to `build_cp.py`; `-NoRich` applies to
`-Mode vanilla` only. Once the toolchain is unpacked, later runs need only
`build.cmd -SkipSetup -GameExe <your sh3.exe>`.

| `-Mode` | builds | output folder (default) |
|---|---|---|
| `cp+mod` (default) | community patches + modernization `sh3.exe`, then `Kernel.dll` | `build\sh3exe_cp_mod\`: `sh3.exe`, `communitypatches.ini`, `Kernel.dll`, `Kernel.map` |
| `cp` | community-patch `sh3.exe`, then `Kernel.dll` | `build\sh3exe_cp\`: the same files |
| `mod` | modernization `sh3.exe`, then `Kernel.dll` | `build\sh3exe_mod\`: the same files |
| `vanilla` | the byte-identical 1.4b `sh3.exe` only (no `Kernel.dll`) | `build\sh3exe\`: `sh3.exe`, `sh3.map` |

**Kernel.dll.** In the modes `cp+mod`, `cp` and `mod`, after `sh3.exe` the script runs
`re\tools\build_kernel.py <out>\kernel`, the functional build with multisample antialiasing and the
TEMPORARY GWX collision layout device (see "Kernel.dll from source" below). It stops with an error if the
build or the check against your original `Kernel.dll` fails. It then copies `Kernel.dll` and `Kernel.map`
next to `sh3.exe` and prints the SHA-256, which differs per build because link writes the current time.
`Kernel.map` turns a crash offset into a function name. `-NoKernel` skips this step, and then the
DirectX SDK is not needed. `-NoGwxCollision` builds `Kernel.dll` without the collision layout
(`--no-gwx-collision`). Our `Kernel.dll` imports `MSVCR71.dll` like the original, and the game folder ships
that DLL, so nothing else has to be copied. **Install:** copy `sh3.exe`, `Kernel.dll` and
`communitypatches.ini` into a **copy** of the game folder, after renaming the originals there (for example
to `sh3.exe.orig` and `Kernel.dll.orig`): [dll-rebuild/KERNEL_TEST.md](dll-rebuild/KERNEL_TEST.md).

A tooling folder unpacked before the Kernel build was added has no `dxsdk_2003\`. Then
`build.cmd -SkipSetup -Installers <folder with dx90asdk.exe> ...` unpacks only the DirectX SDK into it.
Without the SDK, a build that includes `Kernel.dll` stops with a message that names the download and the
`-NoKernel` switch.

The steps:

1. **Setup.** The script verifies the installers by SHA-256. It then unpacks:
   * the Toolkit `.msi` from the InstallShield launcher's payload (`msiextract.py isx`; the launcher is
     not run), and then the `.msi`;
   * `CoreSDK-x86.msi`, `IESDK-x86.msi` and their cabinets from the PSDK cabinet set;
   * `netfxsdk.msi` from the .NET SDK's IExpress package (its `CABINET` resource);
   * each `.msi` into its folder, as `msiexec /a` lays out an administrative image (`msiextract.py msi`:
     cabinets are decompressed by Windows' own `cabinet.dll`);
   * the DirectX 9.0a SDK, when `Kernel.dll` is built: `dx9asdk.exe` from the IExpress package
     `dx90asdk.exe`, then `Include\` and `Lib\d3d9.lib` / `d3dx9.lib` from its ZIP archive
     (`msiextract.py sfxzip`; neither program is run). From the SDK folder, the same files are copied by the
     `.msi`'s file table (`msiextract.py msi`, which also handles such uncompressed packages).

   Last, it copies ATL from the disc and checks the tooling folder against the manifests.
2. **Source path.** The script makes the junction or subst described above.
3. **Build.** `re/tools/build_sh3exe.py <out>` compiles every TU exactly as `re/tools/sh3match.py` does,
   two at a time (`-Jobs`), and links. The build takes about 10 minutes.
4. The script prints the SHA-256 of `<out>\sh3.exe` and says whether it equals the reference build.

The default output is `<clone>\build\sh3exe\`: `sh3.exe`, `sh3.map`, `link.rsp`, `link.log`, and
`tus\` / `obj\` for the objects. To rebuild after a source change, run again with `-SkipSetup`.
Objects in `tus\` are reused, so delete `tus\` to recompile everything.

Other switches:

| Switch | What it does |
|---|---|
| `-SkipSetup` | Use the existing tooling folder; it is still checked against the manifest. |
| `-SetupOnly` | Stop after the setup and the check. |
| `-Tools`, `-Out`, `-ClTmp` | Set the folders. |
| `-NoIcon` | Build without the icon. |
| `-NoRich` | Keep link's own Rich header (see "What to expect"). |
| `-NoKernel` | `cp+mod` / `cp` / `mod`: do not build `Kernel.dll` (the DirectX SDK is then not needed). |
| `-NoGwxCollision` | Build `Kernel.dll` without the TEMPORARY GWX collision layout device (`build_kernel.py --no-gwx-collision`). |
| `-KernelOriginal FILE` | The original `Kernel.dll` the Kernel check compares with (default: next to `-GameExe`). |
| `-UseMsiexec` | Unpack the `.msi` files with Windows Installer instead of the repository's reader. |
| `-Jobs N` | Run N compiles in parallel. |

Without the script, set `SH3_TOOLS`, `SH3_ROOT` and `SH3_UBI` (and `SH3_CLTMP_ROOT` when needed) and run
`python re\tools\build_sh3exe.py OUT --icon sh3.ico` (or `--no-icon`). Make the icon with
`python re\tools\sh3_icon.py <your sh3.exe> sh3.ico`.

## What to expect

`sh3.exe`, 1,331,200 bytes:

| Build | SHA-256 |
|---|---|
| with the game's icon | `9914dace4f4067b4545b359d27b186ff20098168a43ef860ca3db4d230de6379` |
| `-NoIcon` | `302e838e71b7af1da8febbaeba8bc32accb1b60f9f79355f68bac4651190a1d9` |

The hashes describe the source tree at the time `re/tools/data/sh3exe_build/expected.json` was written.
Any later change to the reconstructed source changes them.

The build is deterministic, and two builds of the same tree are byte-identical. Two post-link steps
write PE header fields that link 7.10 cannot produce from these inputs:

* **TimeDateStamp.** It is set to `sh3.exe`'s own `0x42ae9b3e`, because link always writes the current
  time. `--keep-timestamp` (build_sh3exe.py) leaves link's time. The PE checksum field is 0, as in
  `sh3.exe`.
* **Rich header (FITTED).** This step changes only the Rich block between the DOS stub and the PE
  header, and `e_lfanew` stays 0x108. link records there which tools built its input objects and how
  many. Ours are not the original link's: some original source files are merged in the reconstruction
  (172 vs 165 cl objects), the generated `thunks.obj` has no `@comp.id` (an extra "0.0" entry), and one
  import fewer is loaded. So the block is written from the entries recovered for the relink
  (`RICH_ENTRIES` in `re/layouts/sh3exe.py`, copied into `recipe.json`). These are 11 (product, build,
  count) numbers, and link's own checksum algorithm keys them. No byte is copied from `sh3.exe`.
  `-NoRich` (build.ps1) / `--no-rich` (build_sh3exe.py) keeps link's block: 120 header bytes differ
  then.

Compared byte for byte with the original `sh3.exe` 1.4b (with the icon, default switches), the headers,
`.data` and `.rsrc` are identical. What is left is all reconstruction residue; none of it comes from
the build:

* `.text`: 51,211 bytes. These are the 25 functions not yet byte-identical (equal length; register /
  order variants) and the IAT-slot operands that the IAT order below moves.
* `.rdata`: 538 bytes, the IAT / INT slot order inside 9 DLLs (`re/docs/sh3exe-link.md`).

To compare two images by region, run `python re\tools\build_sh3exe.py --diff A.exe B.exe`.

## How the build works

`re/tools/build_sh3exe.py` replays a recorded link. `re/tools/build_sh3exe_record.py` writes the
recording from the project's own from-source link; the project's machine has the original `sh3.exe` and
the match reports, which a public build does not need. The recording lives in
`re/tools/data/sh3exe_build/`:

| File | What it holds |
|---|---|
| `recipe.json` | The 159 members (TU per member) in the original link's object order; the library sequence; the link flags; MisNet's section order; the three alias names (`re/docs/alias-decisions.md`); the original timestamp; the recovered Rich entries. |
| `sh3.order` | The `/ORDER` file: function and data COMDAT names in `sh3.exe`'s address order (`fromsource_order.py` / `fromsource_rdata_order.py`). |
| `pull_refs.json` | The import pull order (`fromsource_pull.py`). |
| `thunks.txt` | The 139 import thunks `sh3.exe` has in the middle of `.text` (`fromsource_order.write_thunks`). |
| `implib/*.json` | The import libraries. Engine DLLs and `msvcp71`: the export list, rebuilt with `link /lib /def`. `kernel32` / `user32` / `shell32`: the tooling folder's library plus the hints / `@comp.id` the original's had (`re/tools/implibdata.py`). |
| `tools.sha256` | The toolchain manifest. |
| `expected.json` | The reference hashes. |

The link devices are documented in `re/docs/sh3exe-link.md` and marked FITTED there: `/ORDER`, static
COMDATs as externals, plain `.rdata` as COMDATs, the pull references, the thunk object and
`/FORCE:MULTIPLE`. Two more are new here:

* **`/SECTION:.rsrc,R`.** sh3.exe's `.rsrc` is read-only (the original's cvtres 7.10.3052 wrote it so),
  while the PSDK's cvtres 7.10.2240 marks it writable. This flag changes that one header byte and nothing
  else (measured).
* **The Rich post-link step** described above.

`build_sh3exe.py --rsrc-writable --no-rich` leaves both out, which reproduces the earlier test build
`fromsource2` (identical except the timestamp).

After a source change that renames or adds symbols, regenerate the order / pull files on the project
machine (`re/docs/sh3exe-link.md`, recipe) and run `build_sh3exe_record.py <link folder>` again.

## Community-patch build (branch SH3-Community-Patches)

On the branch `SH3-Community-Patches` the community patches (H.sie V16B1, Stiebler 4C, Tycho v3 and the
GWX team's edits, re-implemented in our source; [docs/community-patches/](community-patches/PLAN.md)) are
built into a second exe:

```
python re\tools\build_cp.py OUT (--icon sh3.ico | --no-icon) [--jobs N] [--no-gwx-compat] [--no-laa] [--reuse-cp]
python re\tools\check_cp_compat.py OUT [--gwx <GWX game folder>]
```

**Environment.** `build.cmd` runs this build by default (`-Mode cp+mod`, or `-Mode cp` / `-Mode mod`; see
"Usage") and sets the environment up itself. To run `build_cp.py` by hand, set it up as for
`build_sh3exe.py` without the script: the tooling folder unpacked by `build.cmd -SetupOnly`; the variables
`SH3_TOOLS` (the tooling folder), `SH3_ROOT` (the clone) and `SH3_UBI` (`E:\ubi_projects`); the path
`E:\ubi_projects` leading to the clone's `src\` (for example `mklink /J E:\ubi_projects <clone>\src`, or
the `subst` form described in "The drive letter E:"; `build.cmd` removes its own junction at the end); and
`SH3_CLTMP_ROOT` when `<clone>\build\tmp` is longer than 20 characters. One of `--icon` / `--no-icon` is
required; make the icon with `python re\tools\sh3_icon.py <your sh3.exe> sh3.ico`. `--jobs` defaults to 2.

1. It first runs the byte-identical build above into `OUT\ref` (objects in `OUT\tus`) and checks its
   SHA-256: without `CP_ENABLED` every community-patch change compiles away, so the branch's sources still
   give the reference `sh3.exe`.
2. It compiles every TU again with `CP_ENABLED` (and `CP_GWX_COMPAT`, see below) into `OUT\tus_cp`, plus
   the community-patch sources (`src\...\CommunityPatches\`, which the byte-identical build never sees).
3. It links `OUT\sh3.exe` with the same recipe and `/ORDER` file. A function or data unit the patches
   change, and all new code and data, go to sections behind the original ones (`.gwx`, `.cptext`,
   `.cprdata`, `.cpdata`); a filler of the original size (a `jmp` to the moved function) keeps everything
   else at its original address. The script checks that every symbol of `OUT\ref\sh3.map` that was not
   moved is at the same address and that the import table is unchanged. Its report is
   `OUT\cp_report.json`. The script exits with a non-zero code if the reference hash or any of these
   checks fails. Output: `OUT\sh3.exe`, `OUT\sh3.map`, `OUT\link.log`, `OUT\cp_report.json` and
   `OUT\communitypatches.ini`.
4. `python re\tools\check_cp_compat.py OUT` checks the addresses GWX's patched plugins use (below): the exe
   globals and the code address they use, the block at 0x63c000, and that the shipped ini's values equal
   GWX's settings. It reads GWX's `sh3.exe` and `hsie.ini` read-only from `--gwx DIR` (default
   `<clone>\GWX`); without them the GWX comparisons are skipped. Exit 0 = compatible.

The unit tests of the community-patch code run with `python src\tests\CommunityPatches\run_tests.py` (with
the original toolchain; the script currently expects the clone at `E:\SH3`).

`OUT\communitypatches.ini` is a copy of `dist\communitypatches.ini` (GWX's settings, every key with a
comment). Copy it next to the exe, in the game folder. Without the file the exe is the vanilla game.
Installation and the in-game test checklist: [community-patches/STATUS.md](community-patches/STATUS.md),
section 7.

Switches: `--no-laa` builds without `/LARGEADDRESSAWARE` (H.sie's "4GB patch", which GWX has; it is a PE
header flag, so it is a build-time choice and not an ini key). `--no-gwx-compat` builds without the GWX
compatibility block (then GWX's patched plugins must not be used: only the Steam plugins).
`--reuse-cp` reuses the member objects in `OUT\tus_cp` (only when iterating on the
link; the community-patch sources are always recompiled).

**Plugins (temporary).** For now the exe expects **GWX's patched plugins** (SH3Sim.act, EnvSim.act,
CameraBehavior.act, SH3Collisions.act, SH3Sound.act, FileManager.dll) for the features that live in them.
They read and write sh3.exe at fixed addresses: the block 0x63c000-0x63ffff of H.sie's exe, and exe
globals and one code address. The community-patch exe provides that block (filled from
`communitypatches.ini` at start-up) and keeps those addresses. This compatibility layer is a temporary
bodge: once our own rebuilt plugins implement these features with a real interface, it goes away
([community-patches/PLAN.md, "Temporary GWX-DLL compatibility and the native-DLL plan"](community-patches/PLAN.md#temporary-gwx-dll-compatibility-and-the-native-dll-plan)).

Supported combinations (the community-patch exe has **not been tested in the game yet**; use it only in a
copy of the game folder):

| exe options | plugins | result |
|---|---|---|
| off (no `communitypatches.ini`, or `[General] Enabled=0`) | Steam 1.4b | vanilla 1.4b |
| on (the shipped file) | GWX's | GWX, with the bugs found in the patches fixed (the `Fix...` keys) |
| on | Steam 1.4b | the exe-side features; the plugin-side ones (night vision unless `NightVisionInExe=1`, weather, collision damage, battery, ship speed, asdic, reload halves, wolfpack sensor, speech, user folder) are absent. Safe: nothing in the exe needs a patched plugin. |
| off | GWX's | not a vanilla setup: GWX's plugins contain unswitched changes of their own (Stiebler's weather and ship-speed changes, H.sie's battery drain and random first weather period, FileManager's `KC` user folder) |

## Modernization build (branch SH3-Modernization)

Native resolution and automatic UI scaling ([modernization/RESOLUTION_DESIGN.md](modernization/RESOLUTION_DESIGN.md);
user guide [modernization/RESOLUTION.md](modernization/RESOLUTION.md)). The code is behind the define
`MOD_ENABLED` (new code in `src\...\Modernization\`, hook macros in existing files); `build_cp.py` builds
it in the same way and with the same checks as the community patches:

```
python re\tools\build_cp.py OUT (--icon sh3.ico | --no-icon) --mode mod      [--jobs N] [--no-laa]
python re\tools\build_cp.py OUT (--icon sh3.ico | --no-icon) --mode cp+mod   [--jobs N] [--no-laa] [--no-gwx-compat]
python re\tools\check_cp_compat.py OUT        (cp+mod only)
python src\tests\Modernization\run_tests.py
```

* `--mode mod`: the modernization alone (no community patches, no GWX block at 0x63c000): for the stock
  and Steam plugins.
* `--mode cp+mod`: both, with the GWX compatibility block; `OUT\communitypatches.ini` is copied as in
  the community-patch build. `--mode cp` (the default) is the community-patch build above.
* Step 1 is again the byte-identical build (`9914dace...`); without `MOD_ENABLED` every object is the
  vanilla one. The script stops with an error unless every reference symbol keeps its address and the
  import table is the reference's.

Both modes copy `dist\communitypatches.ini` to `OUT\communitypatches.ini`: its `[Display]` section holds
the resolution settings (read by every modernization build, independent of `[General] Enabled`).
Install: copy `OUT\sh3.exe` and `OUT\communitypatches.ini` into a copy of the game folder, remove GWX's
`d3d9.dll` / `d3d9.ini`, and edit `[Display]` ([RESOLUTION.md](modernization/RESOLUTION.md)); without the
file the exe is the vanilla game. Not tested in the game yet.

## Kernel.dll from source (functional build)

Kernel.dll is built from source alone and checked against your own original at the interface level
(functionally identical, not byte-identical; [dll-rebuild/KERNEL_ASSESSMENT.md](dll-rebuild/KERNEL_ASSESSMENT.md)
section 8). It needs the toolchain above plus the DirectX 9.0a SDK libraries in `dxsdk_2003\` of the
tooling folder (`d3d9.lib`, `d3dx9.lib`, the include folder), and `pip install pefile`. `build.cmd` builds
it after `sh3.exe` in the modes `cp+mod` / `cp` / `mod` (see "Usage": `<out>\kernel\`, with `Kernel.dll`
and `Kernel.map` copied next to `sh3.exe`; `-NoKernel`, `-NoGwxCollision`, `-KernelOriginal`). By hand,
with the environment set up as for `build_cp.py`:

```
python re\tools\build_kernel.py OUT [--jobs N] [--audit]
python re\tools\check_dll.py ORIGINAL\Kernel.dll OUT\Kernel.dll --image kernel      (also run by the build)
python re\tools\emucheck.py SYMBOL --new OUT\Kernel.dll                             (pip install unicorn capstone)
```

The build writes `OUT\Kernel.dll`, `Kernel.map`, `Kernel.lib` and `check.json`; exit 0 means linked with 0
unresolved symbols and every check passed (exports and ordinals, imports, exported vftables slot by slot,
exported data, sections, base). The original is looked for in `vanilla\steam\` (else `GWX\`) of the
repository root, or `--original` (`build.cmd` passes the one next to `-GameExe`, or `-KernelOriginal`).
Functions sit at other addresses than in the original. By default a TEMPORARY layout device (an int3
filler at the start of `.text`) puts `sObject::Action` where GWX's patched SH3Collisions.act expects it,
so H.sie's collision-damage fix applies; `--no-gwx-collision` leaves it out and the fix then does not apply
(QUESTIONS.md Q4, KERNEL_ASSESSMENT.md section 12).

What it compiles: the ten game TUs with `/GL` exactly as `ltcgmatch.py` does, plus three plain (non-/GL)
objects, `cServer\cServer.cpp`, `ActionOrder.cpp` and `MultiSample.cpp`, linked with `/LTCG`. The build
defines `KERNEL_K1_ACTION_ORDER` and `KERNEL_MSAA` for every TU (the recipe's `defines`):
`sTransform3DController::Action` then calls `ActionOrder.cpp`, which keeps the original's floating-point
summation order, and `MultiSample.cpp` adds the multisample-antialiasing hooks (two new exports,
`SetMultiSampling` / `GetMultiSampling`). The byte-matching tools
(`ltcgmatch.py`, the hybrid relink) compile without it. A build takes a few seconds; the TimeDateStamp
differs per build, so the SHA-256 of `Kernel.dll` changes every time (compare with `check_dll.py`, not by
hash). Every function is byte-identical to the original (MATCH) or recorded as functionally equal
(FUNC-EQ, `re/tools/data/func_eq/kernel.json`); status and evidence:
[dll-rebuild/KERNEL_ASSESSMENT.md](dll-rebuild/KERNEL_ASSESSMENT.md) section 9. Tests:
`python src\tests\Kernel\run_tests.py`, `run_k1_tests.py`, `run_k3_tests.py` and
`python -m pytest re\tests\test_build_kernel.py re\tests\test_emucheck.py re\tests\test_kernel_load.py
re\tests\test_texmgr_emu.py`. How to try it in the game (on a copy of the game folder):
[dll-rebuild/KERNEL_TEST.md](dll-rebuild/KERNEL_TEST.md).

## Sound.act from source (functional build)

Sound.act needs the toolchain above and the DirectX SDK include folder in `dxsdk_2003\` (for `dsound.h`).
It also needs three public source releases. They are not in the repository. Put them into
`<third-party root>\_downloads\`; the third-party root is `SH3_THIRD_PARTY`, else `third_party\` of the
repository root, which git ignores. build.ps1's setup is meant to download them; until it does, you provide
them. The build reads their sources as data and never runs their scripts, makefiles or configure.

| Archive | What it is | SHA-256 | Licence |
|---|---|---|---|
| `libogg-1.0.tar.gz` | libogg 1.0 (downloads.xiph.org) | `920fa2a0924d66884825d36a2e843de069cfdf1af01945d05da25999bbd6396c` | BSD |
| `libvorbis-1.0.tar.gz` | libvorbis 1.0 + vorbisfile (downloads.xiph.org) | `8ef7507c22aaddb9d99a4341c5b3e720932541f4b75b08f19fce473f054c620f` | BSD |
| `lame-3.96.1.tar.gz` | LAME 3.96.1 (sourceforge.net, project lame): only parts of its `mpglib\` are used | `f4f093e371c999a2a079607b74582a8ef5c1c3c9b322e3e997a47c1ea2afe2a5` | LGPL 2 or later |

```
python re\tools\third_party.py extract      (checks every archive, extracts it, writes LAME's mpglib excerpts)
python re\tools\third_party.py verify       (every file the build reads, by SHA-256)
python re\tools\build_dll.py sound OUT --jobs 2
```

What comes from where: `src\...\Sound\mpglib\LICENSE-NOTES.md` and
[dll-rebuild/P11.md](dll-rebuild/P11.md). The manifest is `re\tools\data\third_party.json`.

## Troubleshooting

* **"not found in <folder>: ..."**: a download is missing or is a different build. Compare its size and
  SHA-256 with the table. For the Toolkit, make sure you have 1.01.
* **"the 13 PSDK-FULL.N.cab files must be together ..."**: each cabinet names the next one, so keep the set
  in one folder and do not rename the files.
* **"... atls.lib has SHA-256 ..."**: that disc is not VS.NET 2003 (VC 7.1), or it is a localized or service
  pack variant that was not tested.
* **"E:\ubi_projects exists and does not lead to ..."**: remove the old junction (`rmdir E:\ubi_projects`
  deletes only the link) or point it at this clone.
* **"subst E: failed"**: drive E: is taken by something that is not a file system. Free the letter or
  use `-AllowPathMismatch`, which gives a build that is not byte-identical.
* **"the tooling folder path is too long for cl's TMP"**: use a shorter `-Tools` or `-ClTmp`, at most 20
  characters (for example `D:\sh3t`).
* **"FDICreate / FDICopy failed"**: Windows' `cabinet.dll` could not read a cabinet. Re-check the
  downloads and that the setup's staging folder (`<tools>\_stage`) has room.
* **"compile failed: ..."**: the toolchain check passed, so look at the TU's error output. Check that
  `E:\ubi_projects\silenthunter_root` shows this clone's files.
* **The hash differs from the reference**: this is expected after any source change. Otherwise, rerun
  with `-SkipSetup` after deleting `<out>\tus`, and compare with `build_sh3exe.py --diff`.
* **"the DirectX 9.0a SDK is needed for Kernel.dll ..."** / **"... DirectX 9.0a SDK files missing or
  different"**: put `dx90asdk.exe` into the `-Installers` folder (with `-SkipSetup`, pass `-Installers` as
  well: only the SDK is then unpacked), or build without `Kernel.dll` (`-NoKernel`). A 9.0b, 9.0c or later
  SDK does not work: the check is against the 9.0a files.
* **"Kernel.dll's check needs your original Kernel.dll"**: `-GameExe` does not point into a game folder
  that has `Kernel.dll`. Pass `-KernelOriginal <game folder>\Kernel.dll`.
* **"Kernel.dll: the check against ... failed"**: `<out>\kernel\check.json` lists the failures. A
  `Kernel.dll` other than the 1.4b one (the script warns about its hash) gives such failures.

## Tested / not tested

On the project machine:

* The setup stage with the repository's reader (the default) was run from the downloads into an empty
  tooling folder. All 1,421 files equal the toolchain the project has always used. The unpacked
  `vc71\` equals the project's whole `vc71` tree, and the `psdk2003\` / `netsdk11\` files equal the
  administrative images Windows Installer made of the same `.msi` files. The build from that folder
  equals the reference build.
* The build stage, with both that tooling folder and the project's own, gave byte-identical results.
* The DirectX 9.0a SDK step (2026-11-21), with the repository's reader, from each of its three forms
  (`dx90asdk.exe`, `dx9asdk.exe`, the SDK folder's `.msi`) into an empty tooling folder: all 182 files
  equal the project's own `dxsdk_2003\`. `build.cmd -SkipSetup` in the default mode then built
  `sh3.exe`, `communitypatches.ini` and `Kernel.dll` (check PASS) into one output folder, and `-NoKernel`
  built the exe alone.
* Not tested:
  * `-UseMsiexec`, because no installer may run on the project machine (for the DirectX SDK it applies
    only to the SDK-folder form);
  * the path where the script creates the `E:\ubi_projects` junction, and the `subst E:` path (that
    machine has the junction already);
  * `-AllowPathMismatch`;
  * PowerShell 7 (the script was run with Windows PowerShell 5.1).
