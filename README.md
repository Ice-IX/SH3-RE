# Silent Hunter III - byte-identical source reconstruction

Reconstructing the C++ source of SH3 1.4b's `sh3.exe` and its game-specific DLLs/`.act`
plugins so that the original toolchain rebuilds them **byte for byte**.

**Building sh3.exe yourself:** see [docs/BUILDING.md](docs/BUILDING.md) - the 2003 Microsoft
installers it needs (with SHA-256), and `build.cmd`, which unpacks them into one tooling folder (nothing
is installed) and builds `sh3.exe` from the source.

## Documentation
| Page | What |
|---|---|
| [docs/README.md](docs/README.md) | Index of all documentation. |
| [docs/PROJECT_STATUS.md](docs/PROJECT_STATUS.md) | What is done and what is not, how a match is proven, what is out of scope. |
| [docs/BUILDING.md](docs/BUILDING.md) | Setting up the toolchain and building `sh3.exe` from source. |
| [docs/community-patches/PLAN.md](docs/community-patches/PLAN.md) | Branch SH3-Community-Patches: H.sie / Stiebler / Tycho / GWX patches re-implemented in the source, switchable from `communitypatches.ini` ([default file](dist/communitypatches.ini)); build with `re/tools/build_cp.py` (docs/BUILDING.md "Community-patch build"); status, installation and in-game test checklist: [docs/community-patches/STATUS.md](docs/community-patches/STATUS.md). |
| [docs/mechanics/README.md](docs/mechanics/README.md) | How Silent Hunter III works: the game's mechanics as read from the source, with one page per subsystem. |
| [docs/mechanics/PLAYER_GUIDE.md](docs/mechanics/PLAYER_GUIDE.md) | For players: what happens under the hood when you play (detection, torpedoes, escorts, aircraft, damage, crew, career and renown), with the real numbers and tips. |

## Layout
| Path | What |
|---|---|
| `GWX\` | Installed game (GWX mod). Read-only reference, never modified. |
| `vanilla\sh3.exe.vanilla` | Vanilla 1.4b sh3.exe, reconstructed by `re/tools/mkvanilla_sh3exe.py` (GWX bytes minus the H.sie patch layer; every byte cross-checked against the Steam copy's plain sections and an unprotected 1.4 retail executable dump, used read-only). **The build target.** |
| `vanilla\steam\` | Steam copies of the DLLs/.act files (unprotected; clean originals of the six GWX patched). sh3.exe there has SteamStub-encrypted `.text` and is only used for `.rdata/.data/.rsrc`/headers. |
| `src\silenthunter_root\` | Reconstructed source, mirroring `e:\ubi_projects\silenthunter_root\` (`E:\ubi_projects` is a junction to `E:\SH3\src`). |
| `re\tools\` | Pipeline: COFF/PE tooling, function matcher, delinker, relinker, import-lib generator. |
| `re\layouts\` | Relink layouts (how each image is linked, recovered from the binary). |
| `re\patches\sh3exe_gwx.json` | GWX/H.sie patch layer: vanilla + layer == GWX exe (verified). |
| `re\analysis\` | Ghidra exports (functions, references, decompilation), source maps. |
| `re\docs\` | `decomp-guide.md` (how to reconstruct/match code), link/toolchain notes. |
| `re\tests\` | Tooling tests: `python -m unittest discover -s re/tests`. |
| `build\` | Generated: import libraries, relink outputs. |

## Toolchain (identified from Rich headers)
cl 13.10.3077 + link 7.10.3077 (Visual C++ .NET 2003) in `E:\tools\vc71`, PSDK Feb 2003
headers/libs, VC7.1 `msvcrt.lib` from the .NET SDK 1.1. `sh3.dll` is StarForce's
`protect.dll` (DRM; encrypted) and is out of scope.

## How the byte-identical build works
1. **Function level** - `re/tools/sh3match.py <TU.cpp>` compiles a TU through the original
   path and proves each annotated function identical (bytes, relocation targets, referenced data).
2. **Image level** - `re/tools/relink.py re/layouts/sh3exe.py` links the reconstructed objects
   plus *blobs* (verbatim original bytes for not-yet-reconstructed code, with recovered
   relocations) and the real CRT/import libraries with link 7.10, then diffs against the
   vanilla image. As TUs are reconstructed they replace blob ranges; the image must stay identical.
3. **GWX** - applying `re/patches/sh3exe_gwx.json` to the vanilla build reproduces the GWX exe.

## Status
See `re/docs/STATUS.md`.
