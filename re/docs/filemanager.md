# FileManager.dll: whole-file rebuild from source (not yet byte-identical)

`FileManager.dll` (61,440 bytes, 200 exports, base 0x10000000) is relinked from source with the
recipe of [missionengine.md](missionengine.md) / [drawlib.md](drawlib.md). The reference is the
Steam original `E:\SH3\vanilla\steam\FileManager.dll`; the GWX copy is patched (TU_MAP.md).
The link is complete. Headers, Rich header, exports and imports are reproduced. The code is
**not** byte-identical: 617 bytes differ, all of them inside three functions with
register-allocation DIFFs and the `.reloc` entries of one of them (see **Residue**).

* **Source:** `src/silenthunter_root/silenthunter3/src/FileManager/`. It has ten TUs plus
  `Placeholder.cpp`. `TU_MAP.md` has the per-TU address ranges and the function-level notes.
* **Rebuild:** `python re/tools/relink.py re/layouts/filemanager.py` writes
  `build/relink/filemanager/FileManager.dll`. It currently prints `617 differing bytes`, and the
  file size is the same as the original.
* **Test:** `re/tests/test_relink_filemanager.py` (about 3 s).
  * Exact checks: link success, size, Rich header and PE offset, export names and ordinals, and
    imports. For imports it checks the DLL order and every name, plus the IAT order of every DLL
    except Kernel.dll.
  * `test_residue_bound`: `RESIDUE = 617`. Lower it when the rebuild improves.
  * `test_byte_identical` is `expectedFailure`.
* **Diagnostics** (new tools):
  * `re/tools/fm_relink.py {place|exports|rich|diff}`: a copy of `simdata_relink.py` for this DLL.
  * `re/tools/fm_order.py [TU ...]`: per object, our code symbols in link order next to the
    original address of the annotation. `=` means at the original address, `~` means at the
    original distance from the previous symbol, `!` means displaced. It also lists missing symbols.
  * `re/tools/fm_icf.py [--set/--add/--drop ...]`: runs the `linkicf` model on the relinked
    objects (the CRT keys are dumped once from the real link) and prints every fold group with
    the object of its survivor next to the object the original keeps. The options make what-if
    edits to the model input. (Ported 2026-10-28 to the bucketed `linkicf`/`icfcheck` API: the
    CRT keys per bucket are cached in `fm_icf_lib2.json`; it agrees with `icfcheck.py` on our link.)
  * `re/tools/fm_icfsearch.py [--set ...] [--pairs] [--adds] [--tail2]`: searches the model input
    for edits (drop one/two of our COMDATs, add a dead node of any existing key at any position,
    two dead nodes at the Placeholder position) that give every original survivor. It checks the
    std exception dtor group by symbol (`~out_of_range` must survive, see Residue).
  * `re/tools/fm_residue.py`: differing bytes per PE section and per original object range.
  * `re/tools/fm_icfplace.py [--nodes 1|2] [--nmax N] [--minrel R] [--at LABEL]`: searches for
    dead code nodes of an extra object (Placeholder.obj) at every object boundary that give
    every original survivor (see "ICF survivors").

## Toolchain and link (what is reproduced)

* cl 13.10.3077 with the project's `build.json`:
  * `/O2 /MD /W3`, `WIN32 NDEBUG _WINDOWS _USRDLL FILEMANAGER_EXPORTS KERNEL_DEFER_OPERATORS`;
  * no PCH, no /GS, no /EHsc, /GR- (the default).
* **Objects, in order:** `Placeholder BigFile CfgCrypt FileManager fmutil FolderManager IniFile
  Archive LocalProto StdFile UserPath`. The ten TUs are in their address order; Placeholder.obj
  (dead code only) is first because of the ICF fit ("ICF survivors").
* **Libraries, in order:**
  * `Kernel.lib` (build/implib);
  * `kernel32.lib` (vc71);
  * `USER32.lib` (PSDK 2003 User32.Lib, comp.id restamped, see below);
  * `msvcprt.lib` (build/implib);
  * `msvcrt.lib` and `oldnames.lib` (VC7.1).

  This gives the import directory Kernel, KERNEL32, USER32, MSVCP71, MSVCR71.
* **Flags:** `/DLL /OPT:REF /BASE:0x10000000` (ICF on by default). The 0x1000 file alignment comes
  out by itself.
* **Exports:** from the `__declspec(dllexport)` classes and functions, with no .def file. All 200
  names and ordinals match.
* **Post-link:** the two link timestamps (file header and export directory) are set to
  0x42AE9924.

## What had to be reproduced, and how it was found

| Original feature | Cause / recipe | Evidence |
|---|---|---|
| Rich: 96/3077 x14 (C++) | 10 TUs + 3 CRT objects + `Placeholder.cpp`, a TU with dead code only (as in MissionEngine/DrawLib; its contents are fitted to the ICF survivors, see "ICF survivors"). TU_MAP suggests it may have been a StdAfx.obj, but nothing of it survived. | Rich count. The PE header offset 0xf0 then matches too. |
| Rich: 105/2067 x4 (oldnames aliases), MSVCR71 IAT order | The original calls `_open`, `_close` (IniFile FileExist) and `_mkdir` (UserPath) by their underscore names. `getcwd`, `chdir`, `itoa` and `strcmpi` go through oldnames.lib (4 `.obi` members). | Our first link loaded 7 oldnames members. With these three renamed, the Rich count and the whole MSVCR71 IAT order match (the IAT is a qsort of the pull order, link710-search-order.md). |
| Only `_strcmpi` imported, no `_stricmp` | `strcmpi` everywhere (CTextFile::IsWordNo in FileManager.h, FolderManager EnumItems, IniFile Get...YesNo/Bool). | The original call sites use the `_strcmpi` IAT slot (e.g. 0x10004765). The 78th import disappears, so all 77 match. |
| Rich: 93/2067 x2 + 93/2179 x2 | One import library came from an older SDK. kernel32 is 2179 in every other SH3 DLL, so it is USER32. The layout copies PSDK User32.Lib and stamps its descriptor/null-thunk members 93/2067 (the MessageNet SHLWAPI pattern). | Rich header identical. |
| USER32 import from the PSDK lib | build/implib's user32.lib adds a different member set (105/2067 count +1). | Rich. |
| USER32 hint `wsprintfA` 0x2d6 | The PSDK lib has 0x2d5 (the original's import library was older). The layout patches the short-import member's hint (`mkimplib.patch_hints`, as messagenet.py does for SHLWAPI); short-import members carry no comp.id, so the Rich header is unchanged. | .rdata 0x10009f38, 1 byte. |
| `CIniFile::inilist` in .bss 0x1000e0dc | Now defined in IniFile.cpp. Before, only the test program defined it, so the DLL link failed. | Link error LNK2019. |
| CfgCrypt.obj: `Xor13, ??_ECCfgCrypt, CCfgCrypt(), EncodeChar, DecodeChar, EncodeVector, DecodeVector` | The constructor and EncodeChar/DecodeChar are defined *before* the helpers they call. EncodeVector/DecodeVector call EncodeChar/DecodeChar, inlined, so they reach Xor13, which is defined last. cl defers all five to the end phase. There `??_E` (deferred because it waits for the dtor and operator delete, IL at the class) comes first. | `clemit.py explain`: the original's ??_E is "deferred, end sweep 1", so everything after it must be deferred too. 19/19 still MATCH. |
| FileManager.obj: `FileGetInfo, ??_ECFolderManager, RemoveFile ... FileWrite` | `FileGetInfo` (`inline`) is defined after its users. RemoveFile..FileGetPath and FileWriteEx wait for it, and ReadBinaryFile, LoadTgaTexture and FileWrite wait for FileRead/FileWriteEx. The end phase then starts with `??_E`. | 24/24 MATCH. |
| StdFile.obj: `??_ECStdFile` before `Open` | `Open` is defined before `Close`, which it calls, so it is deferred behind `??_E`. | 19/19 MATCH. |

Rule used three times above (cl-emission-order.md): in the original, a compiler-generated `??_E`
sits *between* source functions. That means it is the first function of the end phase, and every
function after it was deferred. To find the source order, ask what each later function calls
that was defined after it.

## Residue (2026-10-28): 617 bytes

Steps: 37,573 (first link) → 27,779 (`strcmpi`, PSDK USER32) → 28,818 (CfgCrypt/FileManager/
StdFile order, `_open/_close/_mkdir`, USER32 comp.id, Placeholder) → 21,541 (the FM-B function
work brought `CreateIniData` to its original size) → 21,153 (IniFile.obj emission order, below)
→ 6,067 (ICF survivors: fitted dead code in Placeholder.obj, linked first; below) → **4,908**
(CIniFileRef ctor defined after `GetIniFile`, so `??_GCIniFileRef` follows `GetIniFile` in the IL)
→ **949** (the out-of-line CIniFileRef ctor compiled after `GetIniFile`, Placeholder refitted; see
"Fixed: `??_GCIniFileRef`") → 948 (USER32 `wsprintfA` hint) → **617** (`NewSection` MATCH, see
"Fixed: `NewSection`").

Now: headers 0, .rdata 0, .text 612 (BigFile 68 = `OpenBigFile`, IniFile 522 = `CreateIniData`,
LocalProto 22 = `FileRead`), .reloc 5 (block 0x5000: five fixup offsets one less than the
original's, 0x5e25.. vs 0x5e26..; they are relocation sites inside `CreateIniData`, whose code
from 0x10005df0 on is one byte earlier than the original (`mov [edx],bl`, see below); the .reloc residue goes away with that function).

Earlier state (949): headers 0, .text 940 (BigFile 68 = `OpenBigFile`, IniFile 850 = `NewSection` +
`CreateIniData`, LocalProto 22 = `FileRead`), .rdata 1 (USER32 hint of `wsprintfA`, 0x2d5 vs
0x2d6 at 0x10009f38: the PSDK User32.lib's hint differs from the original's import library),
.reloc 8 (one block's fixup offsets at 0x1001926c..0x1001927b; presumably sites inside the
IniFile DIFF functions, not checked). The Kernel IAT pair `FindByName`/`~sRefTarget`
is in the original order now. The table below is the state before the ??_G fix.
Byte counts follow the code layout more than anything else: one function more or less in front
of a range moves every relative call and every absolute address after it.

Classification (`fm_residue.py`, `relink.compare` runs, `fm_icf.py`):

| class | before (21,153) | now (4,908) | what |
|---|---|---|---|
| ICF survivor choice (4 wrong groups) | 15,085 | 0 | BigFile..IniFile shifted by the wrong copies of `??4CIBigFileManager`, `_Min`, `_Inc`, `_Lrotate` |
| `.reloc` VirtualSize (header) | 1 | 0 | 5 DIR32 fixups of discarded code |
| `??_GCIniFileRef` emitted early (sweep 1) | (inside IniFile) | ~4,560 .text + 163 .rdata + 87 .reloc (was ~5,970) | IniFile 0x100051a0..0x100063df shifted by +0x20 (0x10004d50.. before the ctor move); vftable/export/EH addresses and relocation sites in that range; Kernel IAT pair `FindByName`/`~sRefTarget` swapped (1 byte at 0x10009044) |
| function DIFFs (same size) | 4 functions | 4 functions | `OpenBigFile` (BigFile 73 bytes), `FileRead` (LocalProto 22), `NewSection`, `CreateIniData` (inside the shifted IniFile range) |
| emission order, imports, exports, Rich, .data | 0 | 0 | |

Now: headers 0, .text 4,658 (BigFile 73, IniFile 4,563, LocalProto 22), .rdata 163, .data 0,
.reloc 87. BigFile, CfgCrypt, FileManager, fmutil, FolderManager, Archive, StdFile and
UserPath are byte-identical except the two DIFF functions.

**Function-mismatch residue.** Three of the 232 annotated functions are not MATCH (all register
or stack-slot allocation; none is an ordinal tie: 0..63 typedef sweeps at the top of BigFile.cpp,
IniFile.cpp and LocalProto.cpp give DIFF everywhere). Variant files of the 2026-10-28 attempts:
`build/fmwork/fr/` (`fm_variant.py` format; `b*.py` OpenBigFile, `c*.py` CreateIniData, `v*.py`
FileRead, `n*.py` NewSection).
* `CBigFileManager::OpenBigFile`: same size, 68 byte diffs: `index`/`size` in esi/edi swapped
  (the original loads `index` into edi only after the `rep stos` of the two buffers), `buf`/`p`
  stack slots swapped, scratch eax/ecx/edx swapped in the archive-list copy. No change (68) with:
  `DWORD`/`int size`, `p`/`buf`/`f` declared at the top, `attr` first, `char *p = buf; p += 4`,
  `pbuf`, nested `if (buf)`, split attribute test, `4 * (n + 1)`, outer loop variable, a
  `path` copy of `index` before `fopen`. Worse: `dir` before `name` (78), `p` before
  `a->count` (79), a `bool ok = fread(..) == size` (291), a template GrowAppend helper.
* `CIniFile::CreateIniData` (0x10005dc0): same raw size (710). Two separate differences:
  1. The constant 0 (member stores at the top, `eqPos = 0`) is in ebx in ours (so
     `m_szFileName[0] = 0` becomes `mov [edx],bl`), in edi in the original (`mov byte [edx],0`,
     ebx pushed only before the loop). This moves everything after 0x10005df1 by one byte.
     No change with: `NULL`, member stores reordered or `m_szFileName[0]` first,
     `*m_szFileName`, `== NULL` tests, the five ints reordered or declared at the top.
  2. In the loop, ours stores the constant `'='` in the `c == '='` branch
     (`mov byte [..],0x3d`); the original stores `al` there. **Found:** dropping
     `line[i++] = c; goto next;` from the `'='` branch (it then falls to the common store,
     which cl threads/duplicates) gives the original loop body exactly. But the line-end block
     then still differs: ours keeps -1 in ecx (`or ecx,-1`, `cmp eax,ecx`, `push ecx`), the
     original uses immediates (`cmp eax,-1`, `cmp edi,-1`, `push -1`), so the function becomes
     709 bytes and the total residue goes *up* (617 → 708); not applied. Tried for the -1
     CSE, no change: `EOF`, `>= 0`, nested else, `line[i] = 0` moved, `(int)-1`, a const local.
* `CLocalProto::FileRead`: same raw size (366), handle/size in esi/edi swapped (22 bytes); local
  copy of `size`, `HANDLE h` declared first, `== 0` spellings, inverted range check: no change.
  2026-10-28, also no change: `size = size ? size : fsize`, `DWORD fsize`, `void *h`,
  `INVALID_HANDLE_VALUE == h`, an `end` local, `unsigned long read`, `read` declared early,
  `(DWORD)size`/`(LPVOID)` casts, `!*data`. Worse: nested range test (145), merged clamp (157),
  `ReadFile` success first (60, swap stays), single `result` exit (194), `alloc` set in a block (46).

### Fixed 2026-10-28: `NewSection` (949 → 617 with the USER32 hint)

The original keeps `end` in ebx and spills the advanced `line` to its parameter slot; ours kept
`line` in ebx and reloaded `end` (362 bytes, original 363). Fix (MATCH, 363 bytes): the comment
block advances `line` in place, as `AddEntry` does, instead of a separate pointer, and in the
name block `s->name = name;` comes before `line += start + 1;`:
```cpp
        s->name = name;
        line += start + 1;
        ...
    if (commentPos != -1) {
        line += end - start + 1;
        int len = strlen(line);
```
(`line += end - start + 1` alone: 5 byte diffs; with the statement swap: 0.) ICF stays at 0 wrong
groups (`fm_icf.py`); sh3match IniFile.cpp 68/69. The .reloc entries of NewSection's relocation
sites are in place with it.

### Fixed 2026-10-28: IniFile.obj emission order (21,541 → 21,153)

`clemit.py explain build/relink/filemanager/IniFile.obj .../IniFile.cpp --build-json --image
vanilla/steam/FileManager.dll --lo 0x10003ed0 --hi 0x10006500` listed the original order; the
fixes are source orders that the model (cl-emission-order.md) requires for it. IniFile.obj now
has the original order except `??_GCIniFileRef` (below).

| original order | cause | source change |
|---|---|---|
| `AssignFile, _Rrotate, CTextFile(), SaveFileAs, SaveFile, _Lrotate` | `_Rrotate` is an end-of-TU template compiled in place, so the three source functions after it are end-phase (sweep 1) functions, in that IL order. | `CTextFile::CTextFile()` (calls `SetSeparator`, defined later) is the first function of the file; `SaveFileAs` and `SaveFile` are defined before `WriteStringToFile` (called by `SaveFileAs`). |
| `FindSection, FindEntry, insert, GetPrivateProfileString..EntryExists` | `insert` (template, sweep 4) can only precede source functions of a later sweep. GPPString..EntryExists wait for `FindEntry` and are in sweep 5 when they are defined *before* it. | `FindSection`/`FindEntry` are defined after `EntryExists`. |
| `CIniFile(file, crypted), ??_F, GetIniFile` | `??_F` (IL at the class) waits for the ctor; `GetIniFile` follows it only from the next sweep, i.e. if it is defined before the ctor. | `GetIniFile` is defined before `CIniFile::CIniFile(const char*, bool)`. |

sh3match stays 67/69 for IniFile.cpp; the test programs pass. These three are the minimal
orders; the true source order between the deferred functions and the in-place ones is not
recoverable (e.g. `CTextFile()` could be anywhere before `SaveFileAs`, `SaveFileAs` anywhere
before `WriteStringToFile`).

### BigFile.obj: no in-object order difference

The earlier note ("BigFile emits `~logic_error` at its in-class position, the original after
`erase`") was an ICF artefact. Our object order is the original's: the in-class `~logic_error`
(IL position, needed by the dead `length_error(const string&)` ctor), `~length_error` on demand
after `_Insert`, `~out_of_range` on demand after `erase`, then the out_of_range copy ctor. The
three dtors are identical and fold. The original keeps the copy after `erase(iterator)`
(0x10001fa0, followed by the `out_of_range` copy ctor 0x10001fc0), i.e. `~out_of_range` is the
survivor; the other two are folded away and leave no gap (0x10001100 `what` follows `??3`
directly). With the IniFile changes our link keeps `~out_of_range` as well
(`icfcheck.py` / `fm_icf.py`), so this group is right now.

### Fixed 2026-10-28: ICF survivors, fitted with Placeholder.obj (21,153 → 6,067)

Before, `fm_icf.py` (agrees with `icfcheck.py` on our link) reported 4 wrong groups:

| group | ours kept | original keeps |
|---|---|---|
| `??4CIBigFileManager/CArchiveProto/CLocalProto` (return this) | BigFile (0x100010d0, where the original has `operator new`) | FileManager.obj 0x10002c20 |
| `_Tree::_Min` | IniFile | BigFile 0x10001750 |
| `const_iterator::_Inc` | IniFile | BigFile 0x10001770 |
| `_Tree::_Lrotate` | BigFile | IniFile 0x100051a0 |

The survivor depends on every code COMDAT's (relocation count, raw size) and array position,
dead ones included, and dead code leaves no trace in the image. Earlier searches
(`fm_icfsearch.py`): no single extra or dropped dead node inside our objects; 18 pairs of
dropped dead template members (none with DIR32 fixups, so they do not explain the `.reloc`
VirtualSize); moving one invisible (folded-away) member inside its object: only IniFile's `_Max`
copy between `_Root` and `_Rrotate`, which the class-template member order cannot produce.

**The fit.** The only object whose contents are free is the Rich header's 14th C++ object
(`Placeholder.cpp`): nothing of it survives, so it may hold any dead code and sit anywhere in
the link order. `fm_icfplace.py` inserts dead nodes at every object boundary:
* one node, any key with up to 25 relocations, any boundary: no solution;
* two nodes: solutions only in front of BigFile.obj, e.g. keys (0, 6) + (0, 34..36, 45..51),
  (1, 107/108) + (1, 8..23); none at the natural end position, and none with 5 or more
  relocations together at any boundary (nmax 6).

`Placeholder.cpp` now holds two dead functions with the keys (0, 6) and (0, 36) and is the first
object of the link. All 9 fold groups get the original survivor (`fm_icf.py`: 0 wrong groups;
also with NewSection at its original 363 bytes), and the bytes of BigFile..IniFile fall into
place: 21,153 → 6,068. The `.reloc` VirtualSize (0x674, 5 more DIR32 fixups in the original's
discarded sections than in ours) is fitted separately by a discarded `selectany` table of 5
pointers in the same file: data COMDATs are not ICF candidates under /OPT:REF, and their DIR32
fixups count like code's (measured: VirtualSize 0x66a → 0x674, blocks unchanged). 6,068 → 6,067.

This is a **fit, not recovered source**: it reproduces the original's survivors and VirtualSize
exactly, but the original object's contents and position are unknown (any set of dead COMDATs
with the same keys, order and fixup count is equivalent). The imports, Rich header and every
other section are unchanged by it (the functions reference nothing; the table only them).
`fm_icf.py` now lists `Placeholder.obj` first in `OBJS`. Re-run `fm_icf.py` after every change
that adds, removes or resizes a code COMDAT in any object; if a group goes wrong, re-fit with
`fm_icfplace.py` (it removes the Placeholder nodes from the model first).

### Fixed 2026-10-28: `??_GCIniFileRef` after `GetIniFile` (4,908 → 949)

**The rule (measured, `build/fmwork/ph/t10.cpp`, `t11.cpp`):** `??_GX` is placed right after the
first *compiled* function that references X's vftable (that is also where the vftable goes in
.rdata). If it is ready then, it is compiled immediately; otherwise it is deferred at that point.
`t10`: a ctor `R` deferred to sweep 2 (it calls a chain `f1 → f2 → f3`) gives `f2, f1, ctor R,
??_GR, H, G`, i.e. `??_GR` right after the ctor in sweep 2, not in sweep 1.

**Evidence that the original compiled no vftable user before sweep 8:** the original
`??_7CIniFileRef` (0x1000962c) comes after all IniFile strings, including `"[%s]"`
(`SetPrivateProfileString`/`AddNewSection`, sweep 6); ours was in front of `SaveFileAs`'s strings
(the ctor compiled in the main pass). So the out-of-line CIniFileRef ctor (cl always emits it, see
below) was compiled after `GetIniFile` in the original, and `GetIniFile` did not wait for it.

**Source change (a fit):** `inline CIniFileRef::CIniFileRef(sRuntimeInstance **l) : sRefTarget(l)
{ if (!l) CIniFile::GetIniFile(0, false); }`, defined after `GetIniFile`. The call is optimised
away everywhere (`GetIniFile` returns at once for a null file; the dead ctor is still 26 bytes
with 2 DIR32 fixups, the inlined code in `GetIniFile` is unchanged), but the IL reference makes
ctor → `GetIniFile` → ctor a cycle; c2's DFS (roots in reverse IL order, the ctor first) drops the
`GetIniFile` → ctor edge. `GetIniFile` is compiled in sweep 8, `??_G` right after it, the dead ctor
after that. IniFile.obj now has the original order; the IniFile range 0x100051a0..0x100063df is in
place, the vftable/EH/export .rdata and the Kernel IAT pair match. sh3match stays 67/69. The
original's real source form is unknown (any ctor that references a function which reaches
`GetIniFile`, or no out-of-line ctor at all, would do).

**ICF refit:** the ctor's ICF key is unchanged but its array position moved, which gave 6 wrong
groups. `fm_icfplace.py --nodes 2` (in front of BigFile.obj only): `(1, 10)+(0, 87..104)`,
`(1, 34)+(0, 1..3)`, `(2, 25)+(0, 85)`. Placeholder.cpp now holds `(1, 34)` (a recursive
factorial: its only relocation is a REL32, so the selectany table's 5 DIR32 fixups still give
VirtualSize 0x674) and `(0, 1)` (an empty function). `fm_icf.py`: 0 wrong groups.

History (before the fix):

**Partly fixed (6,067 → 4,908).** `??_G` goes into the IL right after the first function *in IL
order* that uses the vftable (cl-emission-order.md). With the ctor in class that was the ctor
(IL#44); now `CIniFileRef(sRuntimeInstance **)` is declared in IniFileData.h and defined `inline`
in IniFile.cpp right after `GetIniFile`, so `GetIniFile` (which inlines it, as in the original) is
the first user and `??_G` moves to IL ~#88. Small-TU probe (`build/fmwork/ph/t7.cpp` scratch, pattern: `struct R :
sRefTarget { R(..); }; F() { new R(..) } inline R::R(..) {}`): `??_GR` follows `F`. The ctor is
still emitted out of line (dead, in place); ICF stays at 0 wrong groups; sh3match 67/69.

What is still wrong: `??_G` is ready in end sweep 1 (it waits only for the implicit dtor,
generated at the TU end), so it is emitted at its new deferral position in sweep 1, after
`SaveFile` (0x100051a0), not in sweep 8 after `GetIniFile`. The original emits it after
`GetIniFile` (0x100063e0, between `GetIniFile` and `~CIniFile`), so 0x100051a0..0x100063df is
shifted by +0x20 (all IniFile .text residue, the .rdata vftable/
export/EH entries and the .reloc sites of that range); `~CIniFile` and everything after it are
in place again.

cl generates `??_G` after the first function that references the vftable; the CIniFileRef ctor is
always emitted (cl 13.10 emits every used inline ctor out of line, cl-emission-order.md) and
compiled in place, and `??_G` then waits for the implicit dtor generated at the TU end, i.e.
sweep 1. Tried, all still sweep 1: the class at file scope right before `GetIniFile`, a local
class in `GetIniFile`, a class template, an out-of-class `inline` ctor after `GetIniFile`, an
out-of-line empty `~CIniFileRef()` after `GetIniFile`; (2026-10-28) `__forceinline` ctor (still
emitted out of line), a non-inline out-of-class ctor defined right before `GetIniFile` or right
before `~CIniFile` (the ctor is then compiled in place in the main pass, `??_G` stays in sweep 1).
Small-TU probes (`class R : sRefTarget`, implicit dtor): `??_GR` always lands at its deferral
position in end sweep 1, whatever sweep the user (`new R`) is in; an implicit *default* ctor is
emitted out of line too. An explicit inline `virtual ~R() {}` puts `??_G` in place right after
the ctor but gives 38 bytes (vptr store), not the original's 32.

What is known about the original: `GetIniFile` inlines the CIniFileRef ctor
(`call [??0sRefTarget]` + `mov [esi], ??_7`), and the vftable slot at 0x1000962c is the only
reference to 0x100063e0 (so it is not an identical copy of some other live function that ICF
kept instead). In the deferred list `??_G` must come after `GetIniFile` (IL#88) and before
`~CIniFile` (IL#90) and wait for a function compiled in sweep 7/8 (ctor CIniFile, `??_G` of the
multimap, `??_F`, `GetIniFile`). A deleting dtor that only calls `~sRefTarget` and `EngFree` has
no such dependency in any source form found so far. The class stays in IniFileData.h. It also
leaves the Kernel.dll IAT pair `FindByName`/`~sRefTarget` swapped (1 byte; the test checks
Kernel's IAT names only, not their order).

## Open items

* The three DIFF functions (`OpenBigFile`, `CreateIniData`, `FileRead`): register/stack-slot
  allocation, not ordinal ties. `CreateIniData` has a known source change for its loop (see
  above) that only pays off once its -1 constant handling in the line-end block is found.
* ICF: the Placeholder.obj fit must be re-checked (`fm_icf.py`, 0 wrong groups) after any change
  of a code COMDAT's size, relocation count or presence; re-fit with `fm_icfplace.py`.

## ICF want check (2026-10-28)

`fm_icf.py`'s want comes from the sh3match annotation bindings plus the hand `WANT` overrides,
not from our own link. `tools/icf_want_from_image.py filemanager` derives every survivor from the
original image instead (link710-icf.md, "Wanted survivors from the original image") and agrees:
11 groups, 0 wrong, no ordering errors. Two of them (the UserPath getters and the
`SetSaveLoad*` pair) are found at every copy's own address in the original. These are the
model artefacts that `fm_icf.py` skips (same .bss section, different offsets: no real fold).

## 2026-11-03 (later): CreateIniData's zero register, exact diagnosis (still 617)

CreateIniData's first difference: both builds hold the constant 0 in a callee-saved register for
the member stores, the original in **edi** (`push edi; xor edi,edi`, so `m_szFileName[0] = 0`
must be the immediate `mov byte ptr [edx],0`: edi has no byte form), ours in **ebx**
(`mov byte ptr [edx],bl`, one byte shorter: everything after 0x10005df1 is one byte early,
including the five `.reloc` entries). In the original ebx is pushed only before the main loop and
belongs to a loop variable, so the choice is made by the loop's allocation, not by the
prologue's spelling (which is why none of the member-store variants moved it). The three
functions here (OpenBigFile, FileRead, CreateIniData) and the parked ones in property
(CArrayProp::StoreValue) and MissionEngine (GetInGameTime) are the same kind of problem, two
values swapped between callee-saved registers. For property and MissionEngine this pass also
ruled out ordinal ties at the TU top and in front of the function, and the flags /G5 /G6 /G7 /GB
/GX /Zi /Ob1 /J /GR /Ow /Ot /Ox (property.md, missionengine.md).

## 2026-11-03 (third pass): FileRead MATCH, 617 -> 595

`CLocalProto::FileRead`: handle and size were swapped in esi/edi. By the register model of
codegen-recipes.md #20, `size` was one IL reference ahead of `h`. The ReadFile-failure path now has
its own `CloseHandle(h); return -1;`, which cl tail-merges with the final one: the code is the
original's, and `h` gets the extra reference and esi (same line count). LocalProto.cpp 6/6.
Not solved with the model this pass: OpenBigFile (`index` esi vs `size` edi; +1..4 dummy uses of
`size` move other registers first) and CreateIniData (the zero register, above).
test_relink_filemanager: `RESIDUE = 595`.

## 2026-11-04: item-29 lens on the two DIFFs (still 595)

* **OpenBigFile:** the displacement map is two clean slot permutations: buf/p
  (ours [esp+0x14]/[esp+0x10], the original [esp+0x10]/[esp+0x14]: the store after EngAlloc, the
  `p = buf + 4` store and every later load), and one loop pair at +0x251/+0x2d6 (0x18 <-> 0x1c,
  0x14 <-> 0x10 at push depth). On top of that, index/size are in esi/edi (the original has
  size=esi, index=edi). After the early block both builds reload `index` from its argument
  slot, and every strlen/strcpy/fopen reads `index` in both. No displacement points to a third
  variable, so no wrong-variable read. The original ranks `size` above `index`, which needs at least
  one more `size` use or one fewer `index` use in the pre-fread block. The source has
  SplitFilePath/GetFileAttributesEx/fopen on `index`, and the listing shows exactly those three
  in both builds. Not closed.
* **CreateIniData:** apart from the known zero-register difference, the only non-permutation
  difference is the `-1` constant: ours CSEs it into ecx for the line-end block (`or ecx,-1`
  at the block head, the `ch == -1` path jumps past it), while the original uses immediates
  there (`cmp eax,-1`, `cmp edi,-1`, `push -1`) and keeps ecx=-1 only in the character dispatch.
  With the original's `'='` store form (`line[i++] = c` through the common store) the loop body
  is exact, but the line-end block keeps the CSE (617 -> 708, item 2 above). This is a
  constant-CSE difference, not a variable read; no wrong-variable read found. Not closed.
