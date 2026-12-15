# link.exe 7.10.3077: identical COMDAT folding (/OPT:ICF)

* Model: `tools/linkicf.py` (`fold(sections, data_too=False)`).
* Tests: `tests/test_linkicf.py`. It replays 130 randomized synthetic links through the real link.exe and checks every survivor. The cases include cascaded folds through relocations, unreferenced sections, and data COMDATs with and without an explicit /OPT:ICF. During development a further ~300 seeds were run, and all matched.
* Real-image check: `tools/icfcheck.py <build dir> <objs...> --map <map>`. It reproduces every fold group and survivor of the DrawLib.dll and property.dll relinks.
* Debugger: `tools/dbghook.py` is a minimal ctypes Win32 debugger with int3 breakpoints. It handles WOW64, because 64-bit Python debugs the 32-bit link.exe. It was used to dump the ICF sort arrays.

## Summary

ICF is a sort-and-scan, like the IAT order (`link710-search-order.md`). The **survivor** of a fold group is whichever member comes first in the **sorted** array. The sort is the CRT's unstable qsort on a coarse key, so that position depends on *every* candidate's key. This includes sections that /OPT:REF later discards.

### Which sections are candidates

* **With /OPT:REF only** (the default ICF): only **code COMDATs** are candidates. Read-only data COMDATs such as vftables are never folded, even when their contents are identical.
* **With an explicit /OPT:ICF:** read-only data COMDATs fold too, in a separate array.
  * This was property.dll's "merged vftables" problem. The original was linked with /OPT:REF only, and the helper's layout had added /OPT:ICF=1.
* **Candidate order:** one array per COMDAT section name (`.text`, `.text$x`; see *Buckets* below), initially in contribution order:
  * the command-line objects in order, then library members in load order (the CRT's COMDAT functions come last);
  * sections in object order;
  * a COMDAT only once, its selected (first) definition.
* **Discarded sections stay in the array:** sections that /OPT:REF discards keep their normal key and take part in the sort. They are never folded (0x449da0 skips nodes without the live flag 0x2000).

### The passes (link 0x448f00)

```
P = 2                                    # iteration count, [0x4931d4]
for outer in range(P):
  for bucket in ('.text', '.text$x'):        # see Buckets below
    changed = True
    for inner in range(P):
        if not changed: break
        if outer > 0: signature[n] = hash(representatives of n's relocation targets)   # 0x448e30
        qsort(array, cmp)                # 0x449019: call [msvcr71!qsort], comparator 0x4490f0
        changed = False
        for each run of consecutive nodes with equal key:                             # 0x44a680
            for i < j in run order:                                                    # 0x449da0
                if i, j live and not folded and sig[i] == sig[j] and equal(i, j):     # 0x449d40/0x449e80
                    fold j into i; changed = True
```

* **The array is never reset.** Each sort starts from the previous pass's order, so later passes permute again.
* **Key** (comparator 0x4490f0): `(relocation count, size)`, compared in that order. The record fields are +0x24 and +8 minus +0x14. A null node compares greater than any other.
* **Equality** (0x449e80):
  * same relocation count and nonzero size;
  * same bytes;
  * same relocation offsets and types;
  * targets equal after following fold chains (flag 0x4000, `+0x10` points to the representative).
* **Signature:**
  * In outer pass 0 every signature is 0, so it only filters.
  * From outer pass 1 on, it is recomputed before each sort, as a hash of the targets' current representatives (SigForPbCb).
  * Folds that need an updated signature therefore wait for the next pass.

## Consequences for reconstruction

* **Survivors can be predicted.** They follow from the exact list of code COMDATs, with their sizes and relocation counts, in contribution order. They do not depend on names.
* **A "harmless" extra COMDAT changes survivors.** Examples are an operator that is defined but unused, a `??_G`, or an inline that gets emitted. Every such section is one more element in the qsort and changes the permutation of all equal-key runs. This is what DrawLib.dll's last bytes depended on (`drawlib.md`).
* **Unfolded sections still matter through their size.** When a function's size differs from the original, its key differs and other survivors move, even if that function has nothing identical to fold with.
* **Debugging a survivor mismatch.** Run `icfcheck.py` on the relink. Then edit the model input: add or remove dead nodes, or change sizes, until the original's survivors come out. That tells you which COMDATs the original object had.
* **Folded copies are a hidden input too.** A live function that ICF folds away leaves no trace of
  its own position in the image, so the original object may have emitted it elsewhere, although
  every visible function is at its address. Include such nodes when moving nodes in the model
  search (StateMachine.dll: moving `_Insert_n<CState*>` from the `_Xlen` end sweep into the
  `_Insert_n` sweep gives all of the original's survivors; `statemachine.md`, "ICF, round 5").
* **Library keys are positional.** `icfcheck` takes the library part of the array from the real
  link as "everything after our object's nodes". When a source variant discards a different
  number of COMDATs, re-read the array (or slice by the base build's count); otherwise the model
  runs on a shifted library list.

## property.dll

* With /OPT:REF only, the vftables of CAllocListProp and CListProp are no longer merged. The file is now full size, and the residue went from 8,432 to 682 bytes.
* The model reproduces our relink exactly: the `??_E` group of CAllocListProp, CListProp and CPropertyProp keeps CListProp's copy.
* The original keeps CAllocListProp's copy, and in the copy group it keeps CStrProp's.
* A search over the model input found what reproduces both original survivors (with everything else unchanged): **one fewer discarded `??_G` node**, either `??_GCAllocStrProp` or `??_GCInstanceProp`. Two readings are possible:
  * the original object did not emit one of the scalar deleting destructors that ours emits;
  * that `??_G` had a different size there.

  The two non-matching functions (`CArrayProp::StoreValue`, `CRuntimeProp::LoadValue`) have the original sizes, so they don't explain it. See `property.md`.
* **FITTED (2026-11-02):** no source cause was found; Placeholder.obj (after property.obj) now holds two
  dead functions with 4 REL32 relocations each, (4, 116) and (4, 228). Both groups get the original's
  survivor, every other group keeps its own; residue 682 -> 103 (`property.md`, "ICF survivors (FITTED)").

## sh3.exe

sh3.exe was linked with /OPT:REF (and therefore code ICF). All its game-library COMDATs are in one array: the static libraries' objects followed by the CRT and ATL members. The model applies directly once whole-library objects are compiled from source; until then the blob pieces contain no COMDATs. Survivor positions of folded groups in sh3.exe (for example, the destructors folded across the menu classes) are a function of the complete COMDAT list.

## Buckets and structural comparison (found on StateMachine.dll)

The first version of the model treated the whole image as one array and compared relocation
targets by identity. StateMachine.dll (C++ EH) showed two refinements. Both were measured with
dbghook on the real link (hooks at 0x449019 and 0x449d55) and are now in the model.

* **Several buckets.** link keeps one candidate array per COMDAT section name:
  * `.text` (functions) and `.text$x` (EH funclets) are folded;
  * `.text$yc`/`.text$yd` (dynamic initializers / atexit thunks) are never sorted.

  The loops nest **outer pass → bucket → inner pass** (0x448f40). So funclets folded in outer pass 0
  can let functions fold in outer pass 1.
* **Structural comparison of targets** (0x449e80 → 0x4496e0, with a recursion depth marker at
  record +0x24). When two relocation targets differ, they are compared recursively, by contents and
  relocations, if both are:
  * candidates of *another* bucket (EH funclets seen from `.text`), or
  * associative COMDATs (selection 5: the `.xdata$x` EH tables of a function).

  Targets in the bucket being processed compare only by representative. All other sections, such as
  plain rdata COMDATs under /OPT:REF, compare by identity (`test_structural_comparison_of_non_candidate_targets`).

  This is why the four `vector<T>::_Xlen` fold in the first pass although each has its own
  funclet and `$T` EH table.

With these two rules `icfcheck.py` reproduces every fold group and survivor of the DrawLib.dll,
property.dll, StateMachine.dll and Utils.dll relinks. The StateMachine `_Xlen`/`push_back`
"gap" reported before was the model's, not the input's; the original's different survivors there
are an input difference again, like property.dll's.

## `.reloc` VirtualSize counts the dropped sections' fixups (FileManager.dll, 2026-10-28)

* `.reloc`'s VirtualSize is larger than its blocks. link sizes it from every **DIR32** relocation
  of every *selected* section, including the COMDATs that /OPT:REF discards (and presumably the ones ICF folds
  away, not tested separately); the blocks hold only the live ones.
  * Measured: a new dead function with 2 DIR32 relocations in a TU adds 4 bytes to VirtualSize.
  * A duplicate COMDAT (a second definition that link does not select) adds nothing.
    Including EngOperators.h in one more TU added 2 bytes for 4 DIR32-bearing COMDATs, i.e. only
    the one that was not a duplicate.
  * The block sizes are unchanged in both cases.
* Consequence: when the relink's blocks equal the original's, a VirtualSize difference counts
  the DIR32 fixups the original's dead/folded code had in excess (2 bytes each). That is a
  hard constraint on any hypothesis about the original's dead COMDATs, independent of ICF.
  FileManager: 0x674 (original) vs 0x66a (relink), same 0x4d8 bytes of blocks, so the original
  had 5 more DIR32 fixups in sections that did not survive.

## SimData.dll (2026-10-28)

* Tool: `tools/simdata_icf.py` (model of our link with WANT per group; reproduces the real link).
  Static functions with the same name in several objects (`Ini()`) are separate COMDATs; a model
  input that dedupes them by name (icfcheck.model_input) drifts from the link array.
* A fold group with **one live member per object** is decided by COMDAT selection (first object)
  and ICF only folds the others into it. A group with **two live copies** (an exported member that
  never gets called, plus an identical exported implicit member elsewhere: CMapPos(CMapPos *) vs
  CMapPos(const CMapPos &)) is decided by the qsort and flips with almost any source change in any
  object (`simdata_variant_icf.py` shows it per variant). Where the original's survivor is known,
  prefer a source layout that removes the second live copy over trying to steer the sort.
* Giving the model the original's keys for the DIFF functions (`--orig-keys`, sizes and relocation
  counts measured in both images) does not reproduce SimData's original survivors: the node set
  differs in more than the keys (functions inlined in one build and not the other).
* 2026-11-03 (simdata.md "Ninth pass"): a wrong in-object group (`??_ECMapPos` kept instead of
  `??_ECEarthCoords`) came out right by itself once the COMDAT set matched the original's better
  (an explicit empty `~CObjTonnage` replaced by the implicit one): check such structural causes before
  fitting dead nodes. The `~length_error` group (UnitNames) has no single- or greedy-pair fit that keeps
  every other survivor (`build/sd9/icffit.py`).

## Wanted survivors from the original image (2026-10-28)

* Tool: `tools/icf_want_from_image.py utils|messagenet|filemanager [--build DIR] [--write]`.
  It is generic, with a per-DLL config (model function, original image, want file).
* Method:
  * Our link's fold groups come from the DLL's ICF model (ut_icf/mn_icf/fm_icf model + `linkicf.fold`).
  * Each code COMDAT is located in the original `.text` by relocation-masked byte matching, as in
    `libsyms.py`. Two extra conditions apply: the section's alignment, and the original's `.reloc`
    HIGHLOW entries inside the hit must be exactly our DIR32 offsets.
  * **Anchors** are kept sections that fold with nothing and are found exactly once. They do not
    depend on any ICF choice.
  * A group member is the original's copy when one of the group's hits lies between the original
    addresses of its nearest anchors. If those anchors are out of order (emission-order
    differences), the window widens.
  * Several members in one window are layout-equivalent, and all of them are accepted.
  * Survivors of different groups between the same two anchors must also be in the original's
    address order (`order_errors`).
* `--write` saves `{groups: [{members, keep, at, orig, note}], anchors}`.
  `ut_icf.wrong()`/`check_groups()` check against it.
* Groups in which every copy appears in the original are flagged as model artefacts. Example:
  FileManager's UserPath getters, whose .bss targets are the same section at different offsets.
* **Fit searches need more than these wants.** "Layout-equivalent copies" accepts every member found
  in the window, but another member as survivor can still move code (StateMachine: a fit that kept
  the `logic_error` `??_G` group "ok" by these wants moved it and raised the residue 421 -> 1,259).
  Score a placeholder fit by: target groups get the original's survivor, every other group keeps its
  current survivor (statemachine.md, "ICF, round 6"; property.md, "ICF survivors (FITTED)").
* Why: Utils' old want was the kept-section layout of our own link (`--save-want`). Re-saving it
  after an emission-order change hid a real survivor flip (utils.md, InitManager PCH fit, "Correction").

## Standard check: every relinked image (2026-10-28)

* Run per image: `python re/tools/icf_want_from_image.py <name>`, where `<name>` is `utils`,
  `messagenet`, `filemanager` or any `re/layouts/<name>.py` (drawlib, property, statemachine,
  missionengine, simdata, anim, cameramanager, eventcamera, particles, bezierwaypoint, movietex,
  sh3sound, statemachinectl, effectmanagers, lipssync, ...). `--all` also prints the right groups.
  * Without `--build DIR` it relinks the layout into a private scratch directory
    (`tests/relinktmp.py`), never into `build\relink\<x>`: the real-link ICF dump writes into the
    build directory.
  * The original image is the layout's `IMAGE`. Our objects and discards come from the build's
    `link.rsp`/`link.log` (`generic_model`: static COMDATs kept per object as in simdata_icf; the
    library keys come from the real link's ICF array, picked by our keys' prefix).
  * **Groups and our survivors come from our own map**: the live sections at one map address,
    and the member whose anchor window *in our image* holds that address. The linkicf model is
    only used for /OPT:REF discards and printed as `MODEL` lines where it disagrees with our map.
    It under-folds MessageNet's and Utils' EH functions (explicit /OPT:ICF folds `.xdata$x` too)
    and over-folds `GetRuntimeClass` (anim, movietex, eventcamera, statemachinectl, lipssync).
    `--model` restores the old model-based behaviour.
  * Output: `BAD` = our kept copy is not one the original keeps (`*` marks the original's,
    with its address); `?` = undecided (code not found in the original, usually a DIFF function,
    or the original's copy lies in no member's window); `ORDER` = survivors between the same two
    anchors in a different order than the original.
* `tests/test_icf_want_from_image.py` runs it for Utils, MessageNet and FileManager (0 wrong
  groups, except MessageNet's known StdAfx `operator=` group).
* Audit of 2026-10-28 (map groups; wrong / undecided / order of all groups):

| image | groups | wrong | undecided | order | own want data |
|---|---|---|---|---|---|
| Utils | 17 | 0 | 2 | 0 | ut_icf_want.json, from the original (this tool) |
| MessageNet | 23 | 1 (StdAfx `??4` interfaces) | 5 | 0 | mn_icf WANT, original code search |
| FileManager | 9 | 0 | 0 | 0 | fm_icf WANT, original addresses |
| DrawLib | 1 | 0 | 0 | 0 | none |
| property | 8 | 2 (`??_E` CListProp, CStrProp groups); 0 since 2026-11-02 (FITTED Placeholder.cpp) | 0 | 0 | none (this file, "property.dll") |
| StateMachine | 12 | 1 (`push_back`) | 1 (`_Xlen`) | 0 | none (no placeholder fit found: statemachine.md, "ICF, round 6") |
| MissionEngine | 0 | 0 | 0 | 0 | none |
| SimData | 36 | 12 | 10 | 1 | simdata_icf WANT, original addresses/bindings |
| anim | 11 | 4 | 0 | 0 | an_icf WANT (by original address) |
| CameraManager | 5 | 2 | 2 | 0 | cm_icf WANT (by original address) |
| EventCamera | 12 | 4 | 2 | 0 | ec_icf WANT (original positions) |
| Particles | 4 | 1 | 0 | 0 | pt_icf WANT (by original address) |
| BezierWaypoint | 1 | 0 | 0 | 0 | none |
| movietex | 3 | 0 | 0 | 0 | mt_icf WANT (by original address) |
| SH3Sound | 21 | 7 | 2 | 0 | none |
| StateMachineCtl | 19 | 5 | 3 | 1 | none |
| EffectManagers | 19 | 3 | 3 | 0 | none |
| LipsSync | 5 | 2 | 0 | 0 | none |

  No image's want data was derived from our own link (the old Utils `--save-want` list is gone).
  The hand WANT dicts that exist agree with this tool wherever it decides (EventCamera's two
  WANT groups are undecided here: the original's copy lies in no member's anchor window).

## Import-checked locate, and icf2_search.py (2026-11-02)

* `icf_want_from_image.Image.locate()` now also requires that a DIR32 to `__imp_X` holds X's IAT slot
  in the original (before, the field was masked). Without it a `??_G` that calls one imported dtor
  matched every other `??_G` of the same shape: LipsSync's `??_G*Class` trio "had copies" at
  `??_GCCopyProp`/`??_GCListProp`, and Particles' `??_G*GeneratorClass` pair was accepted at the
  wrong address. `generic_model` also marks discarded static COMDATs as dead again (link.log names
  them without the `@obj` suffix the model adds).
* Plugin audit after that change (wrong / undecided / order; 2026-11-02): anim 3/0/0 (4 before the
  FITTED `AddBits` position, anim.md), Particles 2/0/0, LipsSync 2/1/0, CameraManager 3/2/0,
  EventCamera 4/2/0, EffectManagers 5/3/0, StateMachineCtl 4/4/1, SH3Sound 6/4/0. The rises against
  the table above are groups whose old "right" copy was a false import-masked hit.
* `tools/icf2_search.py <layout>`: survivor search on the generic model with the wanted survivors of
  `audit()`: single `--search` (drop a dead COMDAT, add a dead one of an existing key), `--moves`
  (a node elsewhere in its object), `--pairs` (drop+drop, drop+add), `--add2 KEYS@LO-HI` (two adds),
  `--imoves REGEX` (pairs of moves of nodes the original does not show), `--only REGEX` (target some
  groups, keep the right ones), `--set NAME=SIZE` (original sizes of DIFF functions), `--orig` (each
  object's nodes in the original's address order; unlocated nodes glued to their predecessor),
  `--move "#N>P"`/`--drop "#N"` by `--list` index. Multiprocess (6) for the pair modes.
* `.reloc` VirtualSize vs blocks (dead DIR32 fixups, original minus ours, where the blocks are equal):
  anim -1, EventCamera -5 (= the five `??1TRuntime<EvLaunch*>`, eventcamera.md), EffectManagers -4,
  LipsSync 0. CameraManager, StateMachineCtl, SH3Sound and Particles differ in live relocations too.

## icf3 tools and plugin fits (2026-11-03)

* `tools/icf3_try.py <Project> <scratch>`: relinks an `ss_scratch.py` copy and prints residue, `.reloc`
  VirtualSize/blocks against the original (dead DIR32 delta) and the audit.
* `tools/icf3_search.py <layout>`: `--dir32 D` drops every set of dead COMDATs whose DIR32 relocations
  sum to -D (the `.reloc` constraint); `--single` (one dead drop, one dead move inside its object, one
  relocation-free dead add: the edits that move nothing visible); `--want REGEX=#N` overrides a wanted
  survivor (StateMachineCtl's `~out_of_range` ORDER line is such a case); `--only`, `--drop/--move/--add`.
* A derived constructor makes cl emit its base's implicit/inline destructor COMDAT even when every
  caller inlines it (unwind reference; 5-line test). This is where EventCamera's five
  `??1TRuntime<EvLaunch*>` and CameraManager's `??1CRuntimeCamUserData` come from; no source form
  avoids it without changing code (eventcamera.md, cameramanager.md).
* Kept fits (relocation-free dead function on line 1 of a TU, first node of its object, `// FITTED`):
  CameraManager 3 -> 0 wrong (residue 6,302 -> 4,923), SH3Sound 6 -> 3 wrong (49,711 -> 49,729); SH3Sound since
  2026-11-10: 1 wrong, with two 6-byte nodes (first in SdAirplane.obj and SdProxyStop.obj) in place of the
  SHSound.cpp one (sh3sound.md, "ss4 pass").
  EventCamera (4), EffectManagers (5), StateMachineCtl (4 + ORDER): no acceptable fit; see their docs.
