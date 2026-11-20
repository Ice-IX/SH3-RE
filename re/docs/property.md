# property.dll: whole-file rebuild from source (in progress)

`property.dll` (22,016 bytes, 109 exports; `E:\SH3\GWX\property.dll`, identical in GWX, the Steam
install and the patch kit) is built from one translation unit, `.\property.cpp` (its `__FILE__`).
No other SH3 module imports it. The rebuild follows the MissionEngine.dll recipe
(`missionengine.md`): compiled source plus libraries, no original bytes.

* Source: `src/silenthunter_root/silenthunter3/src/property/`:
  * `property.h`: the public header;
  * `property.cpp`;
  * `Placeholder.cpp`: an empty TU, the third C++ object in the Rich header;
  * `build.json` (`"image": "property"`).
* Function check: `python re/tools/sh3match.py <...>/property/property.cpp`: **85 of 86** annotated
  functions match (`// FUNCTION: PROPERTY 0x...`). The 86 include the header-inline members and the
  compiler-generated copy constructors, `operator=` and vector deleting destructors (annotated at
  the end of the file).
* Ghidra export: `re/analysis/property/` (ExportProgram.java; `exports.tsv` from the PE export table).
* Rebuild: `python re/tools/relink.py re/layouts/property.py`.
* Test: `re/tests/test_relink_property.py`. `test_byte_identical` is an expected failure.
  `test_residue_bounded` (at most 100 differing bytes, no size delta) and
  `test_headers_and_imports` guard the current state.

## What the DLL is

`CRuntimeProps` is an `sRuntimeClass` (Kernel.dll) whose instances are described by a tree of
`CProperty` nodes. Each node has a child list, a sibling, a name, a comment and an offset.

| Class | Role |
|---|---|
| `CGroupProp` | structures |
| `CArrayProp` | fixed arrays |
| `CAllocListProp`, `CListProp` | heap arrays |
| `CCopyProp`, `CAllocCopyProp` | raw blocks |
| `CStrProp`, `CAllocStrProp` | strings |
| `CInstanceProp` | references to other runtime instances, resolved by ID through `sRuntimeInstance::Bind`; `SolvedReference` is the callback |
| `CRuntimeProp`, `CPropertyProp` | sub-references |

The tree's uses:
* `GetInfo` renders a C-like declaration of the class (`group\r\n{\r\n ... }`, `?{n}` for arrays,
  `/* comment */`).
* `GetData`/`Load` serialise the members as `[size][name\0][value]` records.

## Source layout facts (all verified against the image)

* **Line numbers.** Every `EngAlloc(..., __FILE__, __LINE__)` is on the original line: 24, 51, 67, 113,
  135, 207, 251, 320, 351, 369, 415, 464, 477, 489, 563, 639, 664. That forces a compact K&R style.
  Keep these lines when editing: sh3match shows a `push imm` difference if one moves.
* **Emission order.**
  * The header-inline members (`CRuntimeProps()`, the in-class virtuals of CProperty, CArrayProp,
    CAllocListProp and CCopyProp) and every `operator=` are emitted at their class definitions
    (0x10001000-0x10001340).
  * `ExportClass`, `GetData` and `CRuntimeProps::Load` are deferred to the end of the TU, because
    they call later-defined functions. So are `CInstanceProp::LoadValue` and the
    CInstanceProp/CRuntimeProp/CPropertyProp constructors.
  * The constructors of CGroupProp, CArrayProp, CAllocListProp, CListProp, CCopyProp,
    CAllocCopyProp, CStrProp and CAllocStrProp are **inline in the header**. They come out in the
    generated block (0x10002a40-0x10003330) together with the copy constructors and `??_E`.
* **Local `sBind`.** `struct sBind : sRuntimeInstance` (not in Kernel.h) is used on the stack. Its
  locally emitted vftable (0x10004114) and `??_G` (0x10003490) come from defining it just before the
  CInstanceProp code.
* **ICF.** The original link used `/OPT:ICF`:
  * the 13 destructors fold into one (0x10003240);
  * `operator=` folds in 3 groups;
  * `??_E` folds in 3 groups;
  * `GetElemAddr` folds.

  The relink reproduces all of these placements except the vftables.
* **Idioms.**
  * `if (m_nSize <= size) size = m_nSize;` gives `cmp eax,ebx / ja`.
  * `ref->data = ref->cur = EngAlloc(...)` gives the store order.
  * `(sRuntimeInstance **)&size` reuses a parameter slot as a local.
  * `FindProperty` tests `sRuntimeClass::version == 1`; `ExportClass` sets `category`.
  * `CGroupProp::GetType`, `CArrayProp::GetType` and `CProperty::GetInfo` return their freed input
    when there is nothing to add. That is an original bug, kept.

## Residue (2026-11-02: 103 bytes, file at full size; 682 before the ICF fit)

Resolved since the first pass:
* `~sRuntimeClass` is now a never-inlined in-class body for clients in Kernel.h, the same as
  `~sAutoList`. With it, `??_ECRuntimeProps` matches. The sh3.exe TUs that use sRuntimeClass keep
  their match counts, and check_imports passes.
* Kernel.dll load order is now exact. property.dll defines the inline operators itself
  (`KERNEL_DEFER_OPERATORS`):
  * `operator delete`/`delete[]` in property.h, after CRuntimeProps;
  * `operator new`/`new(size, file, line)` in property.cpp, after `~CRuntimeProps`.
* **Which operators are defined matters**, as in DrawLib.dll. The unused but emitted operator
  COMDATs are discarded, but they change which copy link's `/OPT:ICF` keeps. With exactly this set,
  the `operator=` groups land where the original has them.

* The layout now links with /OPT:REF only. With the explicit `/OPT:ICF=1` it had before, link folded
  the identical CAllocListProp/CListProp vftables. The original keeps both, because only an explicit
  /OPT:ICF folds data COMDATs (`link710-icf.md`). The file is now full size.

### ICF survivors (FITTED, 2026-11-02: 682 -> 103 bytes)

* Before: `icf_want_from_image.py property` showed 2 wrong groups. The `??_E` group of
  CAllocListProp/CListProp/CPropertyProp kept CListProp's copy (original: CAllocListProp's,
  0x10002d60); the CCopyProp/CAllocCopyProp/CStrProp/CAllocStrProp group kept another copy than
  the original's CStrProp (0x10003010).
* **No structural cause was found.** Model searches on the real link's ICF array (all 8 groups
  must come out right, the 6 good ones with their current survivor):
  * removing one dead node works only for `??_GCAllocStrProp` or `??_GCInstanceProp` (both 2
    DIR32, so .reloc's VirtualSize would come out 2 bytes *below* the original's, see below);
  * re-keying one dead `??_G` works only with 3..5 relocations (e.g. `??_GCRuntimeProps` at
    (4, 94..150)); no construct giving a `??_G` that shape was found (earlier notes);
  * moving one dead `??_G` or one folded (invisible) copy works in many places, for example the
    implicit `~CInstanceProp` anywhere among the CAllocListProp..CAllocCopyProp members, or
    `??_GCRuntimeProps` right after `??_ECRuntimeProps`. No source construct for any of these was
    found (the visible order must stay);
  * one dead node in Placeholder.obj (before or after property.obj, up to 10 relocations):
    none. Two nodes with up to 2 relocations: none.
* **Fit:** two dead nodes with **4 relocations** each at the end of the array (Placeholder.obj,
  linked after property.obj as before): the first 94..151 bytes, the second 152..280 bytes (or
  the other order). `Placeholder.cpp` now holds `PropPlaceholderA` (4, 116) and
  `PropPlaceholderB` (4, 228), recursive functions whose 4 relocations are REL32 self calls.
  Result: 0 wrong groups, 0 undecided, 0 out of order; Rich header unchanged; residue 682 -> 103.
* **.reloc hint (unexplained):** the original's `.reloc` VirtualSize is 0x3a0, ours 0x3a2
  (same 347 HIGHLOW entries in the same 4 blocks). By `link710-icf.md` (".reloc VirtualSize")
  the original's discarded/folded sections had exactly **one DIR32 fixup fewer** than ours. The
  fit adds none (REL32 only). The 1-DIR32 dead nodes are `??3`, `??_V`, both `??2` and `~sBind`;
  removing any one of them alone does not give the original's survivors in the model.
* Re-run `icf_want_from_image.py property` after any change of a code COMDAT's size, relocation
  count or presence; refit with the model search described above (scratch harness on
  `generic_model` + `linkicf.fold`, as `sd_icfplace.py`).

Still open:
1. ~~ICF survivors of two `??_E` groups~~ FITTED (above).
   * Residue now (103 bytes): the two functions below (100), .reloc VirtualSize (1), and two
     single bytes in .rdata (0x10004420, 0x100046a6).
2. Two functions:
   * `CArrayProp::StoreValue` (register allocation: the original keeps `p` in edi and spills `i`,
     ours keeps `i` in ebx and spills `p`). Tried without effect (2026-11-03, same line count):
     `i` declared before `p`, `n` outside the loop, `p += 4 + n`, a separate store statement, a
     `unsigned int *q` local, a `while` loop, `NULL` -> `out` in the else call; worse: `out` as the
     cursor (101), `if (p)` (120), a `len` offset (115), the element address in a local (7,273:
     register change cascades through the image).
   * ~~`CRuntimeProp::LoadValue` (3 bytes, push order)~~ fixed 2026-11-03 (103 -> 100 bytes): the
     `m_pList` owner in a local (`{ sRuntimeInstance *t = ...; *addr = t->FindBypID(id, 0); }`)
     forms `this` after the first push, as in the original. The block must stay on the same line:
     every extra source line shifts the `__LINE__` arguments of the later `EngAlloc` calls (+2 bytes
     with a 4-line block).

   Both have the original size, so they do not move ICF survivors. Residue now (100 bytes):
   StoreValue (97), .reloc VirtualSize (1), two single bytes in .rdata.

## 2026-11-03 (later): 100 -> 98 bytes; exact diagnosis of what is left

* **The two .rdata bytes were import hints (fixed).** 0x10004420 and 0x100046a6 are the Hint
  fields of the Kernel.dll Hint/Name entries `?SweepSubObjects@sAutoList@@UAEPAU1@PAUsVirtual@@I@Z`
  (original 556, ours 557) and `?bindlist@sRuntimeInstance@@2PAUsBind@@A` (597 / 598). Every
  other Kernel.dll hint up to `?Message@sVirtual@@UAEHHII@Z` (460) is equal. property.dll is dated
  2004-08-16 and Kernel.dll 2005-02-10: the Kernel.lib property was linked against had one export
  name fewer between those two names (which one is not recoverable: any name in 461..556 gives the
  same bytes). layouts/property.py now links a copy of build/implib/Kernel.lib whose hints are set
  from property.dll's own import table (`KernelLib`, `mkimplib.collect_hints`/`patch_hints`, as
  messagenet.py does for SHLWAPI). This is recovered data, not a fit. test_headers_and_imports
  now also compares the hints.
* **Left (98 bytes):**
  1. `CArrayProp::StoreValue` 0x10001e30, 97 bytes, same size (0x84). Register allocation only.
     Original: `p` lives in edi (`mov edi,[out]` after the m_pChild test, `lea edx,[edi+4]`,
     `mov [edi],eax`, `lea edi,[edi+eax+4]`, return `mov eax,edi; sub eax,[out]`), `inst` in ebx,
     and `i` is spilled (`xor eax,eax; mov [esp+8],eax`, `inc`/`cmp`/store through eax each
     iteration). Ours: `i` in ebx, `inst` in edi, `p` spilled to the `push ecx` slot and cached
     in eax. Not ordinal-sensitive (0..63 typedef sweeps at the top of the TU and directly in
     front of the function: 97 bytes for all 128). Source variants with no effect (all 97):
     `i` declared before/after `p` at function scope, `register`, `++i`, `int`/`long` index,
     `int n`, `n` outside the loop, `p += 4 + n`, `p += 4; p += n;`, `p = p + n + 4`, the
     increment in the for header, `char *p; p = out;`, `if (p = out, m_pChild)`, `m_pChild != NULL`,
     `out != NULL`, a separate store statement, `n = *(unsigned int *)p = ...`, `((unsigned int *)p)[0]`,
     `unsigned char *p`, `unsigned int *p`, `return (unsigned int)(p - out)`, integer subtraction,
     a `start` copy of `out`; worse: `int` index with an `(int)` count cast (98), `for (; ...)`
     with `i` at the top (103), a byte offset `len` instead of `p` (112), the element address in a
     local (140), the NULL call first (132), an early `return 0` (137). Scripts:
     `E:\SH3\build\sd11\var.py`, `mkvar.py`, `spec_p1..3.py`, `osweep.py`.
  2. `.reloc` VirtualSize 0x3a2 vs 0x3a0 (headers+0x258, 1 byte). The relocation blocks
     themselves are identical; link counts the DIR32 fixups of discarded and folded sections too
     (link710-icf.md), so the original link saw one DIR32 fewer in dead code. Removing one of the
     1-DIR32 dead nodes (`??3`, `??_V`, both `??2`, `~sBind`) changes the ICF qsort (they are keyed by
     relocation count). Untested idea: a dead node with the same relocation *count* but one
     REL32 instead of DIR32 (e.g. an `EngAlloc`/`EngFree` call that is not through `__imp_`),
     which keeps the ICF key and drops one DIR32.

## 2026-11-03 (third pass): StoreValue MATCH, 98 -> 1 byte

`CArrayProp::StoreValue` matches with `n` per branch (`if (out) { unsigned int n = ...(p + 4);
*(unsigned int *)p = n; p += n + 4; } else p += ...(NULL) + 4;`, same line count): `p` then has a
definition in each branch (tail-merged by cl into one `lea`), enough IL references to rank above
the loop index and `inst`, so it gets edi (codegen-recipes.md #20). The only byte left is
`.reloc`'s VirtualSize (0x3a2 vs 0x3a0, see above). test_relink_property: `KNOWN_RESIDUE = 1`.

## 2026-11-03 (fourth pass): the last byte (.reloc VirtualSize), not closed

Our dead code has one DIR32 fixup more than the original's (0x3a2 vs 0x3a0). Dead `.text` COMDATs of
ours that carry DIR32 (ICF model, `E:\SH3\build\ra\icfeq.py`, `icfdrop.py`):
`??3` and `??_V` (6 bytes, `jmp [__imp_EngFree]`), `??2(size)` (19 bytes, `call [__imp_EngAlloc]`),
`??2(size,file,line)` (6, `jmp [__imp_EngAlloc]`), `??1sBind` (6, `jmp [__imp_??1sRuntimeInstance]`),
`??0sBind` (21, 2 DIR32), every class's dead `??_G` (56 bytes, 2 DIR32; CRuntimeProps' 70, 3). The
`.rdata` COMDATs with DIR32 are the 14 vftables (all live).
* **Replacing one of the 1-DIR32 nodes in place by a node with the same relocation count but REL32
  is ICF-neutral in the model** (every group keeps its survivor), and the size may even vary:
  `??3` 1..17 bytes, `??_V` 1..19, `??2(size)` 7..32, `??2(size,file,line)` and `??1sBind` 1..32.
  So the original could simply have had one of these calls as a direct `call`/`jmp rel32`. No
  source form was found that does this. Tried: `operator delete[]` forwarding to `operator
  delete`, and `operator new(size)` forwarding to `new(size, 0, 0)` (declared, defined after).
  cl inlines both, so the code is unchanged; forwarding `new` also reorders the TU: 414 / 7,726
  bytes.
* **Dropping one 1-DIR32 node** (`??3`, `??_V`, either `??2`, `??1sBind`) and refitting does not
  work. Tried: the drop alone, the drop plus one extra dead node (any key with 0..5 relocations,
  1..299 bytes, near the Placeholder boundary), and the drop with the two placeholders re-keyed
  (4 relocations, any sizes). Every one changes a survivor. Removing `operator delete[]` from
  property.h, relinked: 269 bytes.
* Duplicate-COMDAT mechanism (an unselected duplicate adds nothing to VirtualSize, link710-icf.md):
  an object linked *before* property.obj defining `??_V` or `??1sBind` without a DIR32 would remove
  one. Model (`icfdup.py`): that front object holding the duplicate (1/2/3/6 bytes, 0 relocations)
  alone or with one placeholder node (0..4 relocations, 4..300 bytes, either order) gives no fit.
  Two front placeholders were not searched (about 400k model runs).
test_byte_identical stays expectedFailure (1 byte).

**Leading hypothesis (2026-11-03, not yet tested): an older Kernel.h.** property.dll (2004-08) was
linked against an older Kernel.lib (the hint evidence above), so it was probably also compiled against
an older Kernel.h. In that header one of the inline operators or helpers that now leave a dead,
fixup-carrying COMDAT in property.obj may not have existed or may have had another form:
`operator delete[]` (`??_V`), `operator new(size, file, line)` (`??2@YAPAXIPBDH@Z`), or sBind's
in-class ctor/dtor. Then the original's object had one DIR32 fewer in dead code *and* a different
dead-node set, and its ICF survivors came from that set plus whatever Placeholder.obj really held.
The two fitted placeholder nodes would then be fitted to the wrong node set.
What would test it: (1) for each candidate removal (`??_V`; `??2(size,file,line)`; `??0sBind` +
`??1sBind` + `??_GsBind`; combinations whose DIR32 total is 1, or 2+ when a placeholder carries the
difference), drop the nodes from the model *and drop the current placeholders*, then search for a new
placeholder set (1-3 dead nodes, any keys, before or after property.obj) that gives every original
survivor (`icfdrop.py` / `icfdup.py` extended to remove the placeholders). (2) For a hit, check that the
live code still matches when the declaration is removed under `#ifdef PROPERTY_EXPORTS`. Live
`new`/`delete[]` uses must still compile, so the operator may still have to exist for clients.
Kernel.h edits go through the Kernel agent and header_guard. (3) Other 2004-era DLLs linked against
the old Kernel.lib (same hint pattern) would show the same dead-node set, so check their hints for
the same 461..556 gap.

## 2026-11-03 (fifth pass): older-Kernel.h hypothesis tested in the ICF model. PARKED at 1 byte.

* **Import-hint check over every image importing Kernel.dll** (E:\SH3\GWX): all images are dated
  2005-06-14, and all their Kernel.dll hints equal Kernel.dll's name-table indices: BezierWaypoint,
  CameraBehavior, CameraManager, DrawLib, EffectManagers, EnvSim, EventCamera, FileManager, LipsSync,
  MissionEngine, Multiplayer, Particles, SH3Collisions, SH3Controllers, SH3Sim, SH3Sound,
  Sh3MissionEditor, SimData, Sound, StateMachineCtl, Utils, anim, movietex, sh3.exe. property.dll alone
  is 2004-08-16, and alone has the gap: hints equal up to index 460, one lower from 557 on. So no other
  image documents the 2004 Kernel.h/Kernel.lib.
* **Model search** (`E:\SH3\build\ra\phsearch.py DROP K`): dead nodes dropped, the current placeholders
  dropped, then K fresh dead nodes appended after property.obj. The criterion is that every group keeps
  its current survivor, which is the original's (`icf_want_from_image` 0 wrong). Keys are reduced to the
  144 equivalence classes of (relocations 0..6, size 1..400); 3 ms per fold.
  * Sanity: without a drop, K=2 finds many fits, including the current (116, 4) / (228, 4).
  * Single drops of each 1-DIR32 dead node (`??3`, `??_V`, `??2(size)`, `??2(size,file,line)`,
    `??1sBind`): K = 1, 2, 3 (3 million ordered triples each), **0 hits**.
  * All 10 pairs of those drops (DIR32 -2, so one placeholder would carry a DIR32): K = 1, 2,
    **0 hits**.
  So no Kernel.h variant that only removes one of these operators or sBind members, plus at most
  three placeholder nodes after property.obj, gives the original's survivors. The last byte would
  need a different dead-node set inside property.obj (e.g. other inline members of that header
  generation), placeholder nodes *before* property.obj, or a non-ICF mechanism. **Parked for good:**
  property.dll stays at 1 byte (`.reloc` VirtualSize 0x3a2 vs 0x3a0), and test_byte_identical stays
  expectedFailure. No source, header or layout change in this pass.

## 2026-11-04: item-29 lens: not applicable

The last byte is `.reloc` VirtualSize (0x3a2 vs 0x3a0: one relocation entry's worth), not a
register or stack-slot allocation in code, so there is no displacement map to apply. Every
function matches. The extra entry is one more fixup in ours (fourth/fifth pass: duplicate
COMDATs and the older-Kernel.h hypothesis did not explain it). Still parked at 1 byte.
