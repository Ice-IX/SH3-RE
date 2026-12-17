# re/tools

The Python tooling of the builds and checks. Every tool has a module docstring with its usage line, inputs,
outputs and the environment variables it reads.

The reconstruction's matching tools (sh3match, ltcgmatch, relink, the layouts, the hybrid and fitted links,
the codegen models and the one-off analysis tools) are in `re/archive/` since cleanup C10
(docs/cleanup/CLEANUP_WORKPLAN.md). They work from tag `v1.3`, the last commit that builds the byte-identical
images. `buildlib.py` holds the compile and link steps the builds took from them.

## Paths and toolchain

| Tool | Purpose |
|---|---|
| `toolpaths.py` | Where the toolchain, the repository and the build directories live (`SH3_TOOLS`, `SH3_ROOT`, `SH3_UBI`, `SH3_VC71`, `SH3_PSDK`). |
| `cltmp.py` | A fixed-length, per-process TMP / TEMP for every cl.exe run and /LTCG link (its length changes c1xx's output). |
| `cc.py` | The toolchain's include paths and a plain cl compile. |
| `msiextract.py` | Unpacks the toolchain installers (InstallShield payload, IExpress cabinets, .msi administrative layout, ZIP self-extractors) without running them (build.ps1's setup). |
| `third_party.py` | Sound.act's third-party sources (libogg 1.3.6, libvorbis 1.3.7, dr_mp3; the 1.0 releases as test references): fetch, verify, extract, hashes (data/third_party.json). |
| `sh3_icon.py` | Extracts icon group 101 from your own sh3.exe for the build. |

## VC7.1 builds (build.ps1, docs/BUILDING.md)

| Tool | Purpose |
|---|---|
| `buildlib.py` | The compile and link steps: a TU with its build.json, /GL TUs, many TUs in parallel, resources, link 7.10. |
| `build_exe.py` | sh3.exe: the recipe's TUs (data/sh3exe_build/recipe.json) plus CommunityPatches / Modernization / Stability, one link, the export / import / alignment checks. |
| `dll_recipes.py` | The per-image recipes of the DLL builds (TUs, PCH, link order, libraries, flags, the original). |
| `build_dll.py` | One game DLL / plugin from source (`build_dll.py IMAGE OUT`), checked with check_dll.py. |
| `build_kernel.py` | `build_dll.py kernel` under its old command line (build.ps1, the Kernel tests). |
| `build_all_dlls.py` | Every DLL / plugin in dependency order, each checked; prints the table and writes summary.json. |
| `implibdata.py` | The game DLLs' and MSVCP71's import libraries as committed JSON (data/sh3exe_build/implib): dump / make / check. |
| `mkimplib.py`, `mt_implib.py` | An import library from export names (binkw32.lib for movietex.act). |
| `arlib.py`, `coff.py` | COFF archive and object reader / writer. |
| `check_dll.py` | Interface check of a built DLL against the original: exports and ordinals, imports, exported vftables slot by slot, exported data, sections, base (data/dll_check: the original's names). |

## Comparisons and tests

| Tool | Purpose |
|---|---|
| `statedump_compare.py` | Two `[Debug] StateDump` dumps, float tolerances per field (V3). |
| `msglog_compare.py` | Two `[Debug] MessageLog` logs (V3). |
| `randlog_compare.py` | Two `[Debug] RandomLog` logs: the same draws by the same callers (V3). |
| `savecmp.py` | Two saves (folders or single files), file by file. |
| `emucheck.py` | Differential emulation (unicorn) of one function, the original's against ours; the Kernel tests use its input generators. |
| `x87cmp.py` | A function's x87 instruction stream, ours against the original (re/tests/test_float_restore.py). |
| `kernel_audit.py`, `kernel_symdiff.py` | Kernel.dll, ours against the original: masked byte compare per function and logic fingerprints of the differing ones (re/experiments/k4emu, re/tests/test_emucheck.py). |

## Housekeeping

| Tool | Purpose |
|---|---|
| `snapshot.py` | A periodic snapshot commit of the tracked tree into the local repository (crash protection); not part of the build. |

## Data

| Folder / file | What |
|---|---|
| `data/sh3exe_build/` | sh3.exe's recipe (members, libraries), the implib specs, the original's import list (imports.json), the setup's tool manifest (tools.sha256). |
| `data/kernel_build/`, `data/dll_build/` | The setup's manifests for the Kernel and DLL builds' SDK files. |
| `data/dll_check/` | The original DLLs' function names for check_dll.py (from the reconstruction's reports). |
| `data/third_party.json` | Sound.act's third-party packages: URLs, hashes, derived files. |
| `data/binkw32_exports.json` | binkw32.dll's export names (movietex.act's import library without the DLL). |
