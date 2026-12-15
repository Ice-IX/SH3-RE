# re/tools

The Python tooling of the Silent Hunter III reconstruction. Every tool has a module docstring with its
usage line, inputs/outputs and the environment variables it reads. Start there, or run the tool with no
arguments; most of them print their usage.

**Core** marks the pipeline the project depends on:
- matching: compile one translation unit and verify it byte for byte;
- relinking: rebuild an original image with link 7.10;
- the from-source sh3.exe link and the public build.

Every other tool is a helper, an analysis aid or a one-off experiment from one pass of the work. The
experiment tools are kept because the docs refer to them, not because they are maintained. Many of them
have fixed scratch paths under `E:\SH3\build`.

Pipeline at a glance:

1. **Setup.** `mkvanilla_sh3exe.py` writes the clean vanilla image. `msiextract.py` unpacks the
   toolchain. `toolpaths.py` and `cltmp.py` fix every path.
2. **Matching.** `sh3match.py TU.cpp` writes `re/progress/<image>/<tu>.json`, and `progress.py` sums
   the reports. `ltcgmatch.py` does the same for the /GL images.
3. **Relinking.** `relink.py re/archive/layouts/<image>.py` relinks an image from blobs, libraries and
   compiled objects, then compares it with the original. `hybrid.py` splices matched functions into the
   blobs. The layouts live in `re/archive/layouts/` and their regression tests in `re/tests/`.
4. **sh3.exe from source.**
   - `buildtus.py` compiles every TU.
   - `fullarray.py` links them whole.
   - `fromsource_*.py` derive the FITTED order and pull files.
   - `build_sh3exe_record.py` records the link into `data/sh3exe_build/`.
   - `build_sh3exe.py` replays that recording: the public build (docs/BUILDING.md).

Environment variables used throughout:

| Variable | What it sets |
|---|---|
| `SH3_TOOLS`, `SH3_ROOT`, `SH3_UBI`, `SH3_VC71`, `SH3_PSDK` | Locations; see `toolpaths.py`. |
| `SH3_CLTMP_ROOT` | cl's fixed-length TMP; see `cltmp.py`. |
| `SH3MATCH_*` | sh3match's report, progress, temp and object directories. |
| `RELINK_BUILD`, `RELINK_TMP`, `BUILDTUS_OUT` | Private build and temp directories for relinks and tests. |

## Setup and paths

| Tool | Purpose |
|---|---|
| `toolpaths.py` | **Core.** Where the toolchain, the repository and the build directories live, in one place (`SH3_TOOLS`, `SH3_ROOT`, `SH3_UBI`, `SH3_VC71`, `SH3_PSDK`). |
| `cltmp.py` | **Core.** Gives every cl.exe run and /LTCG link a fixed-length, per-process TMP/TEMP; the length changes c1xx's code generation. |
| `msiextract.py` | **Core.** Unpacks the toolchain installers (InstallShield payload, IExpress cabinets, .msi administrative layout) without running them. |
| `mkvanilla_sh3exe.py` | **Core**, one-time setup. Rebuilds the vanilla 1.4b sh3.exe from the GWX exe, the Steam copy and an unprotected dump, and writes the GWX patch layer. |
| `snapshot.py` | Housekeeping. Commits a periodic snapshot of the tracked tree into the local git repository (crash protection); not part of the build. |

## Matching (compile one TU and verify it)

| Tool | Purpose |
|---|---|
| `sh3match.py` | **Core.** Compiles one reconstructed TU exactly as the original build did, binds the annotations to compiled functions, verifies them and writes `re/progress/<image>/<tu>.json`. |
| `ltcgmatch.py` | **Core.** Matcher for the /GL images (Kernel.dll, SH3Sim.act): links the TUs /LTCG into a scratch DLL and verifies the generated functions. |
| `progress.py` | **Core.** TOTAL match counts per image, matches that depend on pinned FITTED devices, FUNC-EQ functions (data/func_eq), the share of .text built from source, CONFLICT/ALIAS lines. Skips stale reports (TU gone) and plain reports of TUs with an .ltcg.json. `--all`: one line per image counted by address (ICF-folded annotations once). |
| `buildtus.py` | **Core.** Compiles every sh3.exe TU into `build\tus` (`BUILDTUS_OUT`) for the relink and the from-source link. |
| `match.py` | **Core** library. Byte and relocation matcher used by sh3match (`match_object`, `show_diff`); its old stand-alone command line is obsolete. |
| `cc.py` | **Core** helper. Toolchain include paths and a plain cl compile. |
| `symbols.py` | **Core** library. Symbol database: decorated name to original address and size, plus import helpers. |
| `constcheck.py` | **Core** library. Referenced-constant check behind sh3match's CONST status. |
| `splice_fresh.py` | **Core** library. Re-runs stale or missing sh3match/ltcgmatch reports for the hybrid splice layouts. |
| `bindcheck.py` | Verification. Independent re-check of sh3match's bindings (MISBIND lines). |
| `header_guard.py` | Verification. Before/after guard for edits to shared engine headers: relink tests, layouts, check_imports, header-sensitive TUs. |
| `check_imports.py` | Verification. The engine public headers must reproduce sh3.exe's DLL imports (dllimport or not, exact signatures). |
| `literal_scan.py` | Verification. Damaged string literals and float constants in reconstructed TUs. |
| `sd_volpins.py` | SimData only. Generates and checks the FITTED IL-volume pin include files of SimData's /Yu TUs. |
| `disasm.py` | Analysis aid. Annotated disassembly of original functions from the Ghidra export. |
| `srcmap.py` | Analysis. Attributes functions to original source files through the `__FILE__` strings they reference. |

## Codegen analysis and source search

| Tool | Purpose |
|---|---|
| `clemit.py` | Model of cl 13.10's function emission order inside one object (`order`, `predict`, `explain`). |
| `clorder.py` | Predicts and steers cl's .bss/.data variable order (`predict`, `solve`, `obj`). Supersedes `mission_bss*.py`. |
| `c2corpus.py` | Corpus of c2.dll's register-allocation decisions over the sh3.exe functions, queryable by IL property. |
| `opread.py` | What each function reads (argument slots, members, globals), ours against the original; DIFF triage for logic bugs. |
| `frame_map.py` | Per-access stack-frame map: which slot of the original's frame each of our variables uses. |
| `counter_scope_search.py` | Search over loop-counter scoping and zero-trip pin sweeps for one function. |
| `permute.py` | Automated source permuter for one function of a real TU (decomp-permuter style, adapted to cl 13.10). |
| `permute_ast.py` | permute.py's C++ tokenizer, parser, printer and effect analysis. |
| `permute_mut.py` | permute.py's behaviour-preserving rewrites. |
| `permute_min.py` | Minimises a permute.py result to the hunks that matter. |
| `permute_review.py` | Shows a permute.py result for review: rewrite chain, score, diff. |
| `permute_run.py` | Runs permute.py over the sh3.exe DIFFs in rank order. |
| `aligndiff.py` | Aligned two-column diff of one function (ours vs sh3.exe) from a `--show` file. |

## Relinking: libraries and models

| Tool | Purpose |
|---|---|
| `relink.py` | **Core.** Relinks an original image from blob objects (verbatim original bytes), real libraries and compiled objects with link 7.10, then compares the result with the original. |
| `hybrid.py` | **Core** library. Splices compiled MATCH functions into blob pieces (phase 2 of the harness). |
| `coff.py` | **Core** library. Minimal i386 COFF object reader/writer. |
| `arlib.py` | **Core** library. COFF archive (.lib) reader: members, short imports, `@comp.id`. |
| `image.py` | **Core** library. Read-only view of a PE image by virtual address. |
| `layoututil.py` | **Core** library. Layout helpers: import symbols from the libraries, static-library members in the image, import thunks. |
| `delink.py` | **Core** library. Turns references that cross piece boundaries into COFF relocations. |
| `partition.py` | **Core** library. Assigns .rdata/.data/... items to pieces (isotonic labelling). |
| `linkorder.py` | **Core** library. Executable model of link 7.10's library search order and IAT order. |
| `linkicf.py` | **Core** library. Executable model of link 7.10's identical-COMDAT folding (/OPT:ICF). |
| `phantomfit.py` | Model of sh3.exe's IAT with discarded-COMDAT ("phantom") imports. |
| `phantoms.py` | Harvests phantom imports from compiled TUs. |
| `freshbuild.py` | Library. Relink directory for analysis tools that is never silently stale. |
| `imgcmp.py` | Library. Comparison helpers for a relinked image against its original. |
| `libscan.py` | Locates the sections of static-library members inside a linked image. |
| `libsyms.py` | Locates a static library's members inside an image and names the addresses. |
| `vcdiff.py` | Minimal VCDIFF (xdelta3) decoder, used for the patch-kit analysis. |
| `objdump.py` | Debug aid. Sections, relocation counts and symbols of a COFF object. |
| `peinfo.py` | Debug aid. One-screen summary of PE files (Rich header, sections, imports). |
| `richdump.py` | Dumps or compares the Rich header of PE files. |

## sh3.exe: from-source link and public build

| Tool | Purpose |
|---|---|
| `fullarray.py` | **Core.** Links sh3.exe from every TU's object whole (the exact-array link); the base of the from-source link. |
| `fromsource_order.py` | **Core.** Generates the code `/ORDER` file of the from-source link (FITTED). |
| `fromsource_rdata_order.py` | **Core.** Generates the `.rdata` `/ORDER` entries (FITTED). |
| `fromsource_pull.py` | **Core.** Generates the import pull references (FITTED). |
| `permsec.py` | **Core.** FITTED section-table permutation of an object (MisNet's thunks). |
| `build_sh3exe.py` | **Core.** Public from-source build of sh3.exe from the committed recipe in `data/sh3exe_build/` (docs/BUILDING.md); `--diff A B` compares two images by region. |
| `build_sh3exe_record.py` | **Core**, maintainer step. Writes `data/sh3exe_build/` from a from-source link. |
| `implibdata.py` | **Core.** The import libraries as committed JSON data (dump / make / check). |
| `mkimplib.py` | **Core.** Import library for a DLL via `link /lib /def`, with the hints patched to the original's. |
| `sh3_icon.py` | **Core** helper. Extracts icon group 101 from the user's own sh3.exe for the build. |
| `fromsource_compare.py` | Full comparison of a from-source sh3.exe with the original. |
| `fullarray_report.py` | Attributes the differences of a fullarray link. |
| `fullarray_iat.py` | IAT of a fullarray link against sh3.exe's. |
| `fullarray_imports.py` | Import load order of a fullarray link against sh3.exe's. |
| `fullarray_rdata.py` | `.rdata` of a fullarray link against sh3.exe's. |
| `fullarray_icf.py` | /OPT:ICF of a fullarray link, in the linkicf model. |
| `icf_promote.py` | Offline check: does a TU promoted to a full member keep the original's ICF survivors? |
| `vftable_check.py` | Full-member prerequisite: every vftable slot a TU object emits must match. |
| `icf_want_from_image.py` | Wanted /OPT:ICF survivors, derived from the original image. |
| `icfcheck.py` | Checks linkicf.py against a real relink. |
| `icf_steer.py` | Generates the layout's FITTED ICF nodes; its form 3 is a study mode. |
| `dump_part.py` | Dumps the sh3exe layout's data partition and .text ranges. |
| `iatfit.py` | Derives the import pull order that reproduces an original IAT. |
| `iatrefs.py` | Library. Instruction operands that address IAT slots. |
| `shiftprof.py` | Relink analysis. Shift profile of a relinked image. |
| `objshift.py` | Relink analysis. Per-object start shift and span. |
| `fnsizes.py` | Relink analysis. Per-function size deltas. |
| `symdiff.py` | Relink analysis. Shift-free code residue. |
| `set_datadiff.py` | Where and why a relink's data bytes differ from a base run. |
| `map_moves.py` | Public symbols that moved between two relinks' maps. |
| `run_members.py` | Experiment. Private fresh relink with extra full members. |
| `run_members_frozen.py` | Experiment. `run_members.py` on frozen objects. |
| `icf_compose.py` | Experiment. ICF model for a set of promotions. |
| `icf_compose_diff.py` | Experiment. Where the composed model of a set differs from a real run. |
| `icf_compose_search.py` | Experiment. Beam search over sets of promotions. |
| `iat_phantom_search.py` | Experiment. Bounded search over sh3.exe's phantom imports. |
| `iat_free_search.py` | Experiment. Phantom placement search for phantoms without object evidence. |
| `iat_offline.py` | Experiment. Offline IAT model with phantoms "as if promoted". |
| `icf2_search.py` | Experiment. ICF survivor search for any relink layout. |
| `icf3_search.py` | Experiment. ICF searches constrained by the .reloc delta; `--extra-moves` is documented but not implemented. |
| `icf3_try.py` | Experiment. Relinks an ss_scratch copy and summarises ICF results. |

## Provenance and surveys

| Tool | Purpose |
|---|---|
| `mkpatchlayers_sh3exe.py` | Splits the GWX exe's changes into H.sie / other layers with H.sie's own patch kit (nothing executed). |
| `mkpatchlayers_full.py` | Accounts for every GWX byte with the H.sie, Stiebler and Tycho patches. |
| `act_survey.py` | Survey of the .act plugins: PE layout, Rich header, exports/imports, `__FILE__` strings, patch status. |
| `pch_survey.py` | Precompiled-header (/Yc-/Yu) evidence per rebuilt project. |
| `dbghook.py` | Minimal Win32 debugger (ctypes) for tracing link.exe internals (used by icfcheck/kernel_icfdump). |
| `fconsts.py` | The float/double constants a function loads, in order. |
| `ann_ltcg_unannot.py` | Unannotated generated functions of /GL TUs that occur in the original image. |

## sh3.exe source work (helpers and experiments)

Generic per-TU helpers. Most compile a TU as sh3match does and show one aspect of the result. Some
rewrite or try source variants. The worker or pass that wrote each one is named in its docstring.

| Tool | Purpose |
|---|---|
| `sh3_variants.py` | Tries source variants of one function and reports how close each compiles. |
| `sh3_hvariants.py` | `sh3_variants.py` for replacements in any file, e.g. a header. |
| `sh3_multivariants.py` | Variants made of several replacements each. |
| `sh3_filesvariants.py` | Variants that edit several files (TU + headers). |
| `sh3_scopedvariants.py` | Variants scoped to one function, scored with sh3_regdiff. |
| `sh3_scopedshow.py` | Applies one scoped variant temporarily and shows its diff. |
| `sh3_vapply.py` | Applies one variant permanently. |
| `sh3_fnvar.py` | Replaces text inside one function body. |
| `sh3_declins.py` | Inserts lines after an anchor line. |
| `sh3_stubrepl.py` | Replaces STUB blocks with code. |
| `sh3_layout.py` | Regenerates a `// <layout>` member block. |
| `sh3_crlf.py` | Normalises files to CRLF. |
| `sh3_symdiff.py` | Binds one compiled function by symbol name and shows its diff. |
| `sh3_flagdiff.py` | `sh3_symdiff.py` with extra cl flags. |
| `sh3_flagtry.py` | sh3match with extra cl flags appended. |
| `sh3_regdiff.py` | Structural (register-insensitive) diff of one function. |
| `sh3_tucheck.py` | Per-annotation byte check without the global binder. |
| `sh3_bindcheck.py` | Annotations the binder binds away from the function below them. |
| `sh3_simmatrix.py` | sh3match's binding similarity matrix. |
| `sh3_compileobj.py` | Compiles one TU like sh3match and keeps the object. |
| `sh3_listing.py` | `/FAsc` listing of chosen functions. |
| `sh3_objimports.py` | Undefined `__imp_` symbols of an object in emission order. |
| `sh3_objundef.py` | Undefined externals of an object in symbol-table order. |
| `sh3_frame.py` | esp-frame offsets of one function's locals. |
| `sh3_declperm.py` | Permutes local declarations and prints the frame order. |
| `sh3_bsslayout.py` | A TU's .bss/.data layout. |
| `sh3_bssorder.py` | Ranks candidate global names by their .bss position. |
| `sh3_hashchain.py` | Chooses global names whose symbol-hash order reproduces a data layout. |
| `sh3_ordsweep.py` | Ordinal-pin sweep: unused typedef names prepended to line 1. |
| `sh3_audit.py` | Logic-audit fingerprints of non-matching functions (any image). |
| `sh3_funcstarts.py` | Real function starts in a code range (int3 padding). |
| `sh3_gapscan.py` | Per-function data-reference survey of a code range (TU boundaries). |
| `sh3_tucut.py` | TU boundary candidates from call/vtable edges. |
| `sh3_datacut.py` | TU cut candidates from data monotonicity. |
| `sh3_rdatamap.py` | Annotated dump of an .rdata/.data range. |
| `sh3_callers.py` | rel32 call/jmp sites that target given addresses. |
| `sh3_xref32.py` | 32-bit absolute references to addresses. |
| `sh3_idis.py` | Raw disassembly with IAT names. |
| `sh3_rawdis.py` | Raw capstone disassembly of a range. |
| `sh3_rd.py` | Reads typed values from sh3.exe at a VA. |
| `sh3_mapgridgen.py` | Generates MapGrid.cpp "append sub-square" functions; overlaps `mapgrid_appendsub_gen.py`. |
| `sh3_mapgridparts.py` | Generates MapGrid.cpp "draw part" functions. |
| `mapgrid_appendsub_gen.py` | Drafts `CMapGrid::AppendSub_<addr>` bodies; overlaps `sh3_mapgridgen.py`. |
| `game_gameinfo_layout.py` | Re-lays out game/gameinfo.cpp so its EngAlloc `__LINE__` values match. |
| `game_tu.py` | TU-boundary reconnaissance for static-library piece A. |
| `game_xref.py` | Raw dword cross-reference scan for an address range. |
| `menubase_cc.py` | Menubase. Scratch compile; lists COMDATs in object order. |
| `menubase_check.py` | Menubase. sh3match plus an original-size check of every MATCH. |
| `menubase_ctl_diff.py` | Menubase. Diff of one compiled symbol against an address. |
| `menubase_diff.py` | Menubase. Diff of one compiled function from the last sh3match object. |
| `menubase_ctl_pad.py` | Menubase. Pads lines onto target line numbers. |
| `menubase_pad.py` | Menubase. Keeps functions on their original `__LINE__`. |
| `menubase_dis.py` | Menubase. Annotated disassembly of the range. |
| `mission_match.py` | Mission. sh3match with a better binding step. |
| `mission_cmp.py` | Mission. Diff of one compiled symbol against an address. |
| `mission_objdis.py` | Mission. Disassembles an object's COMDATs. |
| `mission_rad_build.py` | Mission. Compiles a TU and keeps the object for mission_cmp. |
| `mission_asm.py` | Mission. `/FAs` listing of a scratch file. |
| `mission_dump.py` | Mission. Disassembly of every function in a range. |
| `mission_raw.py` | Mission. Linear disassembly from mission_funcs starts. |
| `mission_funcs.py` | Mission. Function starts (Ghidra + padding). |
| `mission_tu.py` | Mission. Data references per function (TU boundaries). |
| `mission_vtbl.py` | Mission. vtables with import names. |
| `mission_reorder.py` | Mission. Reorders function blocks and pads `__LINE__` sites. |
| `mission_mg_place.py` | Mission. Places text so marked lines land on given lines. |
| `mission_tailasm.py` | MisNet. Compact disassembly. |
| `mission_tailbind.py` | MisNet. Regenerates the annotation table of template/compiler-generated functions. |
| `mission_bss.py` | **Obsolete**: superseded by `clorder.py`. |
| `mission_bssorder.py` | **Obsolete**: superseded by `clorder.py`. |
| `sh3commands_match.py` | sh3commands. Name-bound sh3match for iterating on one TU. |
| `sh3commands_dis.py` | sh3commands. Linear-sweep annotated disassembly. |
| `sh3commands_objdis.py` | sh3commands. Disassembles an object's functions. |
| `sh3commands_variants.py` | sh3commands. Source variants of one function. |
| `sh3commands_variants2.py` | sh3commands. Variant of the above that ignores NOSYM lines. |

## Plugin and DLL work (per-image experiment helpers)

Each image has its own doc in `re/archive/docs/<image>.md`, and its relink layout is `re/archive/layouts/<image>.py`
(plus `<image>_src.py` for the from-source link). The tools below come from the passes over those
images. They are mostly diagnostics of one relink, ICF what-ifs (copies of `mt_icf.py`), emission-order
checks and source-variant runners.

### anim.act / Particles.act

| Tool | Purpose |
|---|---|
| `an_diff.py` | Relink diagnostics: imports, IAT order, sections, exports. |
| `an_icf.py` | ICF what-if: linkicf model with this target's objects. |
| `an_icfsearch.py` | Two-edit search over the an_icf model. |
| `an_place.py` | Function placement of the relink against the annotated addresses. |
| `an_try.py` | Source/header variants in a scratch tree, scored with sh3match. |
| `pt_funcs.py` | Particles.act function inventory. |
| `pt_props.py` | Recovers a runtime-class constructor's property tree by symbolic execution. |
| `pt_gen.py` | Generates the C++ ExportClass expression from pt_props' tree. |
| `pt_icf.py` | ICF what-if for Particles.act. |
| `pt_try.py` | Source variants of a Particles TU in a scratch tree. |

### BezierWaypoint.act

| Tool | Purpose |
|---|---|
| `bw_cmp.py` | Compiles a TU with BezierWaypoint's flags and compares one function. |
| `bw_dis.py` | Annotated linear disassembly. |
| `bw_iat.py` | Import reference order of the original object. |
| `bw_order.py` | Emission order of a TU against the original (LCS score). |

### CameraBehavior.act and the blob/splice/PCH passes over other plugins

| Tool | Purpose |
|---|---|
| `cb_actblob.py` | Library. Whole-image blob pieces for partly reconstructed .act plugins. |
| `cb_splice.py` | Library. TU splice for the cb_actblob relinkers. |
| `cb_actscan.py` | Address map of an .act for a blob layout. |
| `cb_splicedbg.py` | A splice layout's TU ranges and failed TUs. |
| `cb3_status.py` | CameraBehavior sh3match totals plus the splice count of a fresh relink. |
| `cb_cc.py` | Compiles a TU with its project's flags; lists code sections in emission order. |
| `cb_dump.py` | Dumps a TU range for reconstruction (Ghidra decompilation and disassembly). |
| `cb_flt.py` | Float/double constants with the shortest round-trip literal. |
| `cb_raw.py` | Annotated disassembly of an arbitrary range. |
| `cb_show.py` | sh3match `--show` filtered to the given functions. |
| `cb_try.py` | ss_try for another .act. |
| `cb4_htry.py` | cb_try for a header. |
| `cb_tus.py` | TU partition helper (data references per function). |
| `cb_vt.py` | vftables of an .act with slot names. |
| `cb_iatsearch.py` | Where phantom imports sit in the load sequence. |
| `cb_phsearch.py` | Phantom-import search for an .act relink. |
| `cbp_scratch.py` | Scratch copies of plugin projects for the /Yu hypothesis. |
| `cbo_scratch.py` | cbp_scratch with its own scratch root. |
| `cbr_scratch.py` | cbp_scratch with its own scratch root. |
| `cps_scratch.py` | cbp_scratch with its own scratch root. |
| `cbp_order.py` | Per-object emission order against the original (/Yu probe). |
| `cbp_relsearch.py` | Relink plus emission-order search over a PCH. |
| `cbr_obj.py` | Compiles one plugin TU and lists its functions in emission order. |
| `cps_align.py` | Instruction alignment of one function; differing blocks only. |
| `cps_apply.py` | Applies one variant of a variants file. |
| `cps_count.py` | sh3match every TU of a project and print MATCH counts. |
| `cps_crlf.py` | Normalises a file to CRLF. |
| `cps_docappend.py` | Appends text to a CRLF document. |
| `cps_fn.py` | Compiles a TU and compares one function. |

### CameraManager.act / EventCamera.act / EffectManagers.act / StateMachineCtl.act

| Tool | Purpose |
|---|---|
| `cm_cmp.py` | Aligned instruction diff of one function (mt_cmp tolerant of masked bytes). |
| `cm_diff.py` | Relink diagnostics for a plugin. |
| `cm_funcs.py` | A TU's functions in emission order with the best original address. |
| `cm_icf.py` | ICF what-if for CameraManager. |
| `cm_loadorder.py` | Import load order of one DLL, original vs rebuilt. |
| `ec_icf.py` | ICF what-if for EventCamera. |
| `ec_objdis.py` | Disassembles an object (or compiles a file first). |
| `ec_order.py` | Our function addresses next to the original's. |
| `ec_relink.py` | Relinks EventCamera into scratch and summarises. |
| `ec_setline.py` | Replaces the line starting with a prefix. |
| `ec_sizes.py` | Original function sizes against our COMDATs. |
| `ec_try.py` | Source variants of one EventCamera function. |
| `em_icf.py` | ICF what-if for EffectManagers. |
| `em_objcalls.py` | An object's COMDATs with sizes and referenced symbols. |
| `em_objmap.py` | .text range of every object in a relink map. |
| `em_probe.py` | Compiles a TU variant and summarises its std::map instances. |
| `em_side.py` | Original starts next to relink map symbols. |
| `em_slotcmp.py` | Function slot sizes, original vs relink. |
| `em_slots.py` | Multiset of function sizes, original vs relink. |
| `em_try.py` | Compiles one EffectManagers TU like the layout. |
| `sm_cmp.py` | StateMachineCtl/EffectManagers. Compiles a TU and compares one function. |
| `sm_dis.py` | StateMachineCtl/EffectManagers. Annotated disassembly. |
| `sm_fnorder.py` | StateMachineCtl/EffectManagers. Function starts, original vs relinked. |
| `sm_order.py` | StateMachineCtl/EffectManagers. Emission order and sizes against the original. |
| `sm_relink.py` | StateMachineCtl/EffectManagers. Relink summary. |
| `sm_str.py` | StateMachineCtl/EffectManagers. C strings and values at addresses. |
| `sm_vtbl.py` | StateMachineCtl/EffectManagers. vftables with names. |

### EnvSim.act / SH3Collisions.act (and the es_actblob plugins)

| Tool | Purpose |
|---|---|
| `es_actblob.py` | Library. All-blob relink of a large .act (first pass of EnvSim, SH3Collisions, SH3Sim). |
| `es_splice.py` | Library. Splices reconstructed TUs into an es_actblob relink. |
| `es_actmap.py` | Link structure map of an .act/.dll. |
| `es_iatfit.py` | IAT order with phantom imports. |
| `es_mapcmp.py` | Blob relink map against the original. |
| `es_residue.py` | Residue by section and 0x1000-byte page. |
| `es3_iat.py` | Import names for IAT addresses; vftables and strings. |
| `env7_stat.py` | EnvSim from-source link statistics. |
| `col5_status.py` | SH3Collisions status: sh3match, hybrid and from-source. |
| `gap2_probe.py` | .text gap work. Probe compile with chosen flags. |
| `gap2_unannot.py` | .text gap work. Unannotated compiled functions found in the original. |
| `gap_align.py` | .text gap work. Sequence alignment of one function. |
| `gap_hybrid.py` | .text gap work. Hybrid relink status. |
| `gap_syms.py` | .text gap work. A TU's functions and sizes in emission order. |
| `gap_tumap.py` | .text gap work. Where a from-source link loses or gains .text. |
| `res_dis.py` | From-source work. Disassembly of functions Ghidra missed. |
| `res_linepad.py` | From-source work. Places lines on attested `__LINE__` numbers. |
| `res_sizes.py` | From-source work. Compiled vs original size of non-matching functions. |
| `res_tables.py` | From-source work. C initialisers for a .data table. |
| `res_x87.py` | From-source work. Symbolic x87 evaluator (reading aid). |
| `retscan.py` | Return-value scan of non-matching functions (any image). |

### FileManager.dll

| Tool | Purpose |
|---|---|
| `fm_relink.py` | Relink diagnostics. |
| `fm_residue.py` | Differing bytes per section and object range. |
| `fm_order.py` | Per-object code order. |
| `fm_icf.py` | /OPT:ICF survivors, ours vs original. |
| `fm_icfsearch.py` | ICF edit search. |
| `fm_icfplace.py` | Dead-COMDAT placement for the Placeholder object. |
| `fm_cc.py` | Scratch compile and emission order. |
| `fm_cmp.py` | Side-by-side disassembly of one function. |
| `fm_show.py` | Side-by-side by symbol substring. |
| `fm_dis.py` | Function starts and disassembly. |
| `fm_try.py` | Source variants (edits the live TU, restores it). |
| `fm_variant.py` | Source variants (second pass). |
| `fm_vshow.py` | Side-by-side of one variant. |

### Kernel.dll

| Tool | Purpose |
|---|---|
| `build_dll.py` | **Core.** Functional from-source build of any game DLL / plugin (`build_dll.py IMAGE OUT`): compiles the recipe's TUs as sh3match / ltcgmatch do (PCH, /GL), links with real import libraries (other game DLLs' from our own builds, OUT\deps or `--implib-dir`), no blob, no POST, then `check_dll.py`; exit 3 with the list of what is missing for an image that cannot be built from source yet. |
| `dll_check_data.py` | **Core**, maintainer step. Writes `data/dll_check/<image>.json` from the (git-ignored) re/progress reports: the names, vftable slot counts and data extents of the original that `check_dll.py` needs, names and numbers only, so the check works in a clone; `--check` compares with the committed files. |
| `dll_recipes.py` | **Core** data. The per-image recipes of `build_dll.py` (TUs, PCH, link order, libraries, flags, original, `missing`). |
| `build_all_dlls.py` | **Core.** Builds every image in dependency order with `build_dll.py`, runs the checks, prints the table (built, check, MATCH / FUNC-EQ / DIFF, what blocks the rest). Not in build.ps1 yet. |
| `build_kernel.py` | **Core.** `build_dll.py kernel` under its old command line and library names (build.ps1, the Kernel tests and harnesses). |
| `check_dll.py` | **Core.** Interface check of a from-source DLL against the original: exports + ordinals, imports, exported vftables slot by slot, exported data, sections, base. Generic: unnamed compiler-generated slot targets (??_E) compared by code, phantom imports (no code refers to them) reported not failed, per-image allow-lists `ALLOWED_NEW_EXPORTS` / `ALLOWED_MISSING_IMPORTS`. |
| `emucheck.py` | Differential emulation (unicorn) of one function: the original's (from a copy of the DLL) against ours on generated inputs; compares returns, memory writes, call traces and (since 2026-11-21) the set of memory reads (location by name / address, value). Every call's argument count is sized (emufix 2026-11-21: callee pop, decorated name, VC7.1 CRT prototypes, the caller's cleanup here or at the image's other call sites, the stack slots an LTCG-static callee reads); a call it cannot size is reported as "args unknown" in the summary line instead of being recorded silently with no arguments (deferred-cleanup cdecl calls were); `EMUCHECK_ARGC=0` restores the old counting for comparison runs. Imports get their convention / return type from the decorated part after `imp:DLL!` (float results in st0, thiscall `this` compared; CRT `double` functions such as atof too). Pointers to the original's unnamed string literals translate by content (`EMUCHECK_LITERALS=0` off). Code pointers read from image data (vftable slots) compare by target identity. Opt-in `--fpx` (`EMUCHECK_FPX=1`): the x87 value multiset (every fst/fist value, every fcom operand pair by value) compared per case. `--record` adds FUNC-EQ evidence. Any image (`--image`, original from dll_recipes); harness options `--follow`, `--set`, `--name`, `--pair-statics`, `--mem`, `--reg`, `--ret-of`, `--code`, `--com` (fake SDK COM objects), `--deref`, `--dlls` (import pops from our builds). |
| `kernel_audit.py` | Logic-audit fingerprints of non-matching functions. |
| `kernel_addrmode.py` | Static check: per function, how each global data item is addressed (in place, indexed with which scale, address taken, loaded as a pointer and dereferenced), original vs ours, all 574 Kernel functions (docs/dll-rebuild/KERNEL_ASSESSMENT.md section 10). |
| `kernel_constcheck.py` | Float/double constants of relinked functions vs original. |
| `kernel_mapcheck.py` | Relink map against the original addresses. |
| `kernel_relocdiff.py` | Base relocations and IAT vs original. |
| `kernel_residue.py` | Residue by region. |
| `kernel_shiftprof.py` | Shift profile. |
| `kernel_symdiff.py` | Shift-insensitive residue per symbol. |
| `kernel_tushift.py` | TU start shifts. |
| `kernel_sweep.py` | Relinks once per configuration of compiled TUs. |
| `kernel_icfdump.py` | ICF study: dumps link 7.10's ICF qsort arrays from a real link. |
| `kernel_icfmodel.py` | ICF study: lib-mode model from a dump. |
| `kernel_icffit.py` | ICF study: fast survivor evaluator. |
| `kernel_icfexp.py` | ICF study: experiment harness. The study ended without a stable lever; historical. |

### LipsSync.act / SH3Sound.act

| Tool | Purpose |
|---|---|
| `ls_fnorder.py` | LipsSync. Relinked functions in address order with sh3match bindings. |
| `ls_order.py` | LipsSync. Emission order next to original addresses. |
| `ls_perm.py` | LipsSync. Statement-order search for a byte match. |
| `ls_relsearch.py` | LipsSync. Relink-driven search over the StdAfx.h include list. |
| `ls_try.py` | LipsSync. Source variants of one function. |
| `ss_funcs.py` | Function inventory of an .act's own code. |
| `ss_dis.py` | Annotated disassembly using the ss_funcs inventory. |
| `ss_exp.py` | Scratch compile with SH3Sound's flags. |
| `ss_layout.py` | .text layout, original vs relink. |
| `ss_mapsizes.py` | Function sizes from the link map. |
| `ss_order.py` | Emission order of a TU. |
| `ss_pad.py` | Keeps `__LINE__`-sensitive code on its line. |
| `ss_relsearch.py` | Relink-driven PCH search. |
| `ss_scratch.py` | Scratch copy of a plugin project. |
| `ss_sizes.py` | Function sizes of a TU vs original. |
| `ss_try.py` | Source variants of one function. |
| `ss_vtables.py` | vftables and call graph. |

### MessageNet.dll

| Tool | Purpose |
|---|---|
| `mn_funcdiff.py` | Differing bytes per function. |
| `mn_icf.py` | ICF fold groups with the object the original keeps. |
| `mn_icfplace.py` | Dead-COMDAT placement for Placeholder2.obj. |
| `mn_rdata.py` | .rdata differences by region. |
| `mn_residue.py` | Residue per section and object range. |
| `mn_try.py` | Relink experiments on a scratch copy. |

### Multiplayer.act

The `mpN_*` tools belong to the N-th pass. Each pass copied the previous pass's work/var/tools wrappers
with a new scratch directory. **The ones before mp27 are superseded by the latest pass** and are kept only
as the record of those passes.

| Tool | Purpose |
|---|---|
| `mp2_tumap.py` | TU survey. |
| `mp3_probe.py` | Source variants of one function in a scratch TU copy. |
| `mp4_order.py` | A TU's COMDATs in emission order. |
| `mp5_gaps.py` | Function starts claimed by a reconstructed TU. |
| `mp6_total.py` | MATCH count per spliced TU. |
| `mp7_pch.py` | PCH probe. |
| `mp7_relink.py` | Relink summary. |
| `mp8_gsmap.py` | Game-service library object map. |
| `mp8_work.py` | Scratch work copy (eighth pass). |
| `mp9_work.py` | Scratch work copy with nested libraries (base of the later `*_work`). |
| `mp9_dump.py` | Disassembly of chosen COMDATs. |
| `mp10_lin.py` | Linear disassembly split at padding. |
| `mp10_work.py`, `mp11_work.py`, `mp12_work.py`, `mp13_work.py`, `mp14_work.py`, `mp15_work.py` | Per-pass scratch work copies (superseded). |
| `mp11_var.py`, `mp12_var.py`, `mp13_var.py`, `mp14_var.py`, `mp15_var.py` | Per-pass source-variant runners (superseded). |
| `mp11_flags.py` | Controller TUs under two flag sets. |
| `mp15_all.py` | sh3match every scratch TU in parallel. |
| `mp15_src.py` | From-source link of the live tree or the scratch copy. |
| `mp16_pad.py` | Keeps a `__LINE__` anchor on its line. |
| `mp16_tools.py` ... `mp26_tools.py` (no mp25; incl. `mp23b_tools.py`) | Per-pass wrappers of the mp15 tools (superseded). |
| `mp23_var.py`, `mp23b_var.py`, `mp24_var.py`, `mp26_var.py` | Multi-edit variant runners (superseded). |
| `mp18_diff.py` | Differing listing lines without relocation noise. |
| `mp18_order.py` | Original functions next to annotations and emission order. |
| `mp19_iatfit.py` | es_iatfit with fixed phantoms per DLL. |
| `mp20_order.py` | cbp_order over every Multiplayer object. |
| `mp24_icfsurv.py` | Functions whose ICF survivor sits in another object. |
| `mp24_sig.py` | Size/listing of our function from the newest `--show` object. |
| `mp25_icfmodel.py` | linkicf model of the from-source link. |
| `mp27_tools.py` | Latest pass. Wrappers of the mp15 tools. |
| `mp27_var.py` | Latest pass. Multi-edit variant runner. |

### movietex.act

| Tool | Purpose |
|---|---|
| `mt_cmp.py` | Aligned instruction diff of one function. |
| `mt_diff.py` | Relink diagnostics. |
| `mt_dis.py` | Linear disassembly of a small DLL. |
| `mt_iat.py` | Import pull order vs the original IAT. |
| `mt_icf.py` | ICF what-if (the template of the other `*_icf.py`). |
| `mt_implib.py` | Import library for binkw32.dll. |
| `mt_place.py` | Function placement against the annotations. |
| `mt_try.py` | Source/header variants in a scratch tree. |

### SH3Controllers.act / Sound.act

| Tool | Purpose |
|---|---|
| `sc2_bss.py` | A TU's .bss/.data layout and `$S` numbers. |
| `sc4_brief.py` | Compact TU dump for reconstruction. |
| `sc4_flags.py` | A/B compiler flags on a scratch copy. |
| `sc4_m.py` | sh3match summary by short TU name. |
| `sc_syms.py` | Code sections in emission order. |
| `sc_tpl.py` | Expands `//@L <n>` line templates. |
| `scs2_show.py` | sh3match `--show` of one function, differing lines only. |
| `scs2_sizes.py` | Per-function size gaps from the reports. |
| `scs_count.py` | MATCH counts per TU. |
| `scs_m.py` | sh3match summary without touching re/progress. |
| `scs_missing.py` | Annotated functions the from-source link drops. |
| `scs_stat.py` | From-source link statistics. |
| `snd3_dis.py` | Sound.act disassembly with names. |
| `snd3_pad.py` | Moves marked lines to their original line numbers. |

### SimData.dll

| Tool | Purpose |
|---|---|
| `simdata_relink.py` | Relink diagnostics. |
| `simdata_icf.py` | /OPT:ICF survivors, ours vs original. |
| `sd_icfplace.py` | Dead-COMDAT placement for the Placeholder objects. |
| `simdata_extra.py` | Functions one object has and the other has not. |
| `simdata_objsize.py` | Per-object .text extent. |
| `simdata_order.py` | Function order per object. |
| `simdata_rdata.py` | .rdata/.data items with their owning object. |
| `simdata_stdafx.py` | Name check of StdAfx.cpp's compiler-generated members. |
| `simdata_allmatch.py` | sh3match on every SimData TU. |
| `simdata_cmp.py` | Diff of one compiled symbol. |
| `simdata_dis.py` | SimData helpers (disassembly). |
| `simdata_a_raw.py` | SimData variants of the Mission range tools. |
| `simdata_a_hdr.py` | SimData.h editing helpers (writes the live header). |
| `simdata_hdrtry.py` | SimData.h variants against StdAfx.cpp. |
| `simdata_pchtry.py` | Relink with a variant StdAfx.h. |
| `simdata_snip.py` | Compiles snippets and compares with SimData.dll. |
| `simdata_try.py` | Source variants of one function. |
| `simdata_variant.py` | Source variants of one function (second helper). |
| `simdata_variant_icf.py` | Relinks source variants and reports ICF (edits live sources, restores them). |
| `simdata_variants_struct.py` | Variant definitions for simdata_variant_icf. |

### SH3Sim.act (LTCG)

| Tool | Purpose |
|---|---|
| `sim2_dis.py` | Disassembly to the next padding. |
| `sim2_funcs.py` | Ghidra functions with strings and calls. |
| `sim2_msgs.py` | The 21 network messages. |
| `sim2_splice.py` | Library. LTCG-aware splice for the hybrid relink. |
| `sim2_xcu.py` | .CRT$XCU initializers (TU identity). |
| `sim3_vft.py` | vftables and their references. |
| `sim7_fns.py` | Function starts from all evidence. |
| `sim8_lm.py` | ltcgmatch over the LTCG TU list. |
| `sim8_scan.py` | Function classification for TU boilerplate. |
| `sim9_reg.py` | Registers reconstructed TUs. |
| `sim10_str.py` | Full C strings at addresses. |
| `sim13_src.py` | From-source link diagnostics. |
| `sim13_strs.py` | .rdata order of per-class strings. |
| `sim15_lm.py` | ltcgmatch with sizes. |
| `sim15_ser.py` | Condenses Ghidra Serialize decompilation. |
| `sim15_sz.py` | DIFF sizes from a `--show` report. |
| `sim17_show.py` | Side-by-side listing of chosen functions. |
| `sim17_sz.py` | Generated vs original sizes per TU. |
| `sim18_align.py` | Listing alignment of one function. |
| `sim18_gaps.py` | Size mismatches with running TU offsets. |
| `sim18_tures.py` | .text residue per TU range. |
| `sim19_props.py` | Property-tree recovery (as pt_props). |
| `sim19_relocs.py` | Base relocations per TU range. |
| `sim20_x87.py` | Sweep for codegen-recipes items 13/32. |

### Utils.dll

| Tool | Purpose |
|---|---|
| `ut_iat.py` | IAT qsort, ours vs original. |
| `ut_icf.py` | ICF model and survivor layout. |
| `ut_icfplace.py` | Dead-COMDAT search for the survivor layout. |
| `ut_icffit2.py` | Two-knob ICF fit. |
| `ut_order.py` | .text symbols next to annotated addresses. |
| `utils_residue.py` | Residue per section and TU range. |

## Other files here

- `data/`: committed data that tools read.
  - `data/sh3exe_build/`: the recorded public build.
  - `data/pinned_matches/`: matches that depend on large FITTED devices (read by progress.py).
  - `data/func_eq/`: DIFF functions recorded as functionally equal (FUNC-EQ: review and/or emucheck evidence; read by progress.py).
  - `data/bogus_starts/`, `data/extra_starts/`: function-start corrections.
- `*.json` and `*.txt` next to the tools: inputs or recorded results of single experiments (ICF wants and targets, menubase pads).
- `msi_dump.ps1`, `msi_extract_map.ps1`: PowerShell aids for inspecting .msi databases.
