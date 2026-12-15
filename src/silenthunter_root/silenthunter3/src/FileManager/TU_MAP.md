# FileManager.dll: translation-unit map

Image: `E:\SH3\vanilla\steam\FileManager.dll` (Steam original, 61,440 bytes, base 0x10000000,
`.text` 0x10001000-0x100080ab, 200 exports). The GWX copy is patched (17 bytes: code at
0x10005c72 in `CIniFile::NewSection` and the string "SH3" -> "KC" at 0x10009678); never use it.
sh3match image key `filemanager`; annotations `// FUNCTION: FILEMANAGER 0x1000xxxx`.
Ghidra export `re/analysis/FileManager/` was made from the Steam bytes (checked at the patch
site 0x10005c72), but it misses the functions only reachable through vftables (??_G/??_E,
CBigFileManager's virtuals, ...): use `python re/archive/tools/fm_dis.py funcs|fn|dis` for starts and
annotated disassembly. `python re/archive/tools/fm_cc.py X.cpp` = scratch compile with these flags,
prints the emission order.

Ownership: FM-A = functions 0x10001000-0x10004fff (+ build.json, TU_MAP.md, StdAfx.*);
FM-B = 0x10005000-0x100080ab.

## Build (build.json)
* cl 13.10.3077 `/O2 /MD /W3`, `WIN32 NDEBUG _WINDOWS _USRDLL FILEMANAGER_EXPORTS
  KERNEL_DEFER_OPERATORS`.
* **No /GS**: no `__security_check_cookie` calls (the cookie in .data is the CRT's).
* **No /EHsc**: the only `fs:[0]` frames are the `<xtree>` `_TRY_BEGIN/_CATCH_ALL` template
  functions (0x10001900, 0x100019a0, 0x10005250, 0x10005300); functions with `std::string`
  temporaries (0x10001b10, 0x10001d00) have no unwind frame.
* **/GR-** (vftables have no RTTI locator; the RTTI type descriptors in .data are throw info of
  std::length_error/out_of_range from `<xtree>`).
* **No PCH in the function build.** Every TU that sees a dllexport class emits its implicit
  copy ctor/operator= (checked: one TU including the whole FileManager.h emits all of them);
  in the original they are spread over the TUs (SFindItem/SGetFileInfo/SFileBlock op= first in
  BigFile, CCfgCrypt's in CfgCrypt, CFolderManager/SArchive*/CArchiveProto's in fmutil,
  CIniFile/CTextFile's in IniFile, CStdFile's in StdFile). So each TU includes only the
  sub-headers of its own classes (see Headers). A StdAfx.obj may still have existed (Rich).
  Placeholder.cpp stands for it: dead code only, linked first, fitted to the /OPT:ICF
  survivors and the .reloc VirtualSize (re/archive/docs/filemanager.md, "ICF survivors").
* Engine operators: `operator new` (0x100010d0, EngAlloc(n,0,0)) and `operator delete`
  (0x100010f0, jmp EngFree) are COMDATs first emitted in BigFile after the CIBigFileManager
  members, i.e. defined after the class headers (`#include "../Kernel/EngOperators.h"`).
* Literal pool: string literals are /GF COMDATs; within an object their .rdata order is
  "per function, reversed; functions in emission order" (checked on BigFile: "rb" "/" ".." "."
  "*" | "wb" "BFD" "%s/%s.%s" "BFI" | "%s/%s").

## Headers
`FileManager.h` is the one header (public, used by sh3.exe and the other DLLs; check_imports
477/477). Clients see everything. In the DLL build (FILEMANAGER_EXPORTS) a TU sees a class only
if it defines `FM_USE_<X>` before `#include "FileManager.h"`: `FM_USE_STRUCTS` (SFindItem,
SGetFileInfo, SFileBlock), `FM_USE_CFGCRYPT`, `FM_USE_INIFILE` (implies CFGCRYPT),
`FM_USE_STDFILE` (implies STRUCTS), `FM_USE_TEXTFILE`, `FM_USE_FOLDERMANAGER`,
`FM_USE_BIGFILEMANAGER`, `FM_USE_ARCHIVE` (SArchiveFile, SArchive, CArchiveProto),
`FM_USE_LOCALPROTO`. Rule: a TU must not see a class whose implicit members the original emits
in a *later* object (link keeps the first COMDAT); seeing classes of earlier objects is harmless
(duplicates are discarded). The structs are dllexport only in the DLL view (`FM_STRUCT_API`).

## TU map (address order = link order)

| TU | .text | .rdata | .bss | owner | evidence / notes |
|---|---|---|---|---|---|
| BigFile.cpp | 0x10001000-0x1000271f, + .text$x 0x10008010/0x10008090 | 0x10009148-0x100091ec (CIBigFileManager vftbl, logic_error/length_error/out_of_range vftbls (no RTTI: /GR-), "rb" "/" ".." "." "*" "wb" "BFD" "%s/%s.%s" "BFI" "%s/%s", xtree strings, CBigFileManager vftbl 0x100091d8) | 0x1000d0d0 (s_acCopyBuffer, after ms_pIBFManager 0x1000d0c8) | FM-A | name ours. Header-emitted members first (struct op=, IsPathSep, RoundPow2Up, CIBigFileManager dtor/ctor/copy ctor, engine new/delete COMDATs, std exception members), then GetFileSize, BigFileAddDir, CreateBigFile, SBigFileEntry ctor, the std::map<unsigned long, SBigFileEntry *> xtree members, then the deferred CBigFileManager members (they call templates). ms_pIBFManager is set by the static initializer of `s_BigFileManagerInit` ($E1 0x10008010, inline ctor `new CBigFileManager` + atexit) and cleared by $E2 0x10008090; the __ehhandler$ funclets of the xtree _Buynode try blocks are 0x10007fd0-0x10008000 (BigFile: 0x10007fd0/0x10007fe0, IniFile: 0x10007ff0/0x10008000). sh3match 45/46 (OpenBigFile DIFF). The copy buffer is a function-local static of BigFileAddDir: it gets its own .bss section after the main one (ms_pIBFManager +0, s_BigFileManagerInit +4), as in the original (codegen-recipes item 9); as a file-scope static it came first in .bss and sh3match reported 3 reloc errors |
| CfgCrypt.cpp | 0x10002720-0x10002b4f | 0x100091f0-0x1000956b (m_acV1..m_acXS tables, vftbl 0x10009568) | - | FM-A | CCfgCrypt only |
| FileManager.cpp | 0x10002b50-0x1000340f | 0x1000956c-0x10009577 (CFolderManager vftbl, "", "ab+") | 0x1000e0d0-0x1000e0db (s_pFolderManager, s_pFileCallback, s_nFileCallbackParam) | FM-A | name ours. Exported file API (EnumFiles..FileWrite), dispatch to CLocalProto/CArchiveProto through CFolderManager. Emits IsMapListValidIndex, CFolderManager copy ctor/op=, SArchive*/CArchiveProto op= at the class definitions and ??_ECFolderManager (0x10002e50). FileGetInfo is `inline` (inlined into RemoveFile..FileGetPath, called by FileWriteEx). Not part of fmutil.cpp: FileMemAlloc's `__LINE__` is 207 |
| fmutil.cpp | 0x10003410-0x1000389f | 0x10009578 (`.\fmutil.cpp`) | - | FM-A | original name (__FILE__/line 207 in FileMemAlloc 0x10003790): string/path helpers, file blocks, LE accessors. sh3match 18/18 |
| FolderManager.cpp | 0x100038a0-0x10003ecf | - | - | FM-A | name ours. CFolderManager members (ctor last); ~CFolderManager is called out of line by the ??_E in FileManager.cpp |
| IniFile.cpp | 0x10003ed0-0x100064ff | 0x10009588-0x10009657 (CIniFile vftbl, CTextFile vftbl, "0" "0.0" "Yes" "true" "false" "%s=%s" ... "wt" "[%s]", sRefTarget-derived ini list vftbl 0x1000962c) | 0x1000e0dc (CIniFile::inilist) | FM-A < 0x10005000, FM-B >= 0x10005000 | one object (CIniFile and CTextFile interleave); IniFile_hi.cpp merged in (2026-10-28), sh3match 67/69 (2026-10-28, open: NewSection, CreateIniData). Emits CIniFile copy ctor/op=, CTextFile inline members (in-class, DLL view of FileManager.h, declaration order = emission order: Callback, ~CTextFile, GetWordNo, ...), CTextFile copy ctor/op=, IniHash (`inline`, out of line 0x10004260). GetString is a plain member (0x10004420, called by GetPrivateProfileString); SaveFileAs has the strcpy/DecodeString pairs written out (`__forceinline` broke GetPrivateProfileString, plain GetString is not auto-inlined into SaveFileAs). Shared data (strEntry, strSection, TIniSectionMap, IniHash, CIniFileRef) in IniFileData.h. _Rrotate 0x10004cf0 is annotated with the xtree members |
| Archive.cpp | 0x10006500-0x10006b1f | - (uses "" of FileManager.cpp) | 0x1000e0e0-0x10016ea3 (m_tmpBuff char[0x7d00], m_aArchives SArchive[16], m_nArchives) | FM-B | name ours. CArchiveProto in source order. .bss order = definition order, so the three statics are explicitly zero-initialised (uninitialised class statics would come out m_aArchives, m_tmpBuff, m_nArchives by decorated-name hash). sh3match 12/13 |
| LocalProto.cpp | 0x10006b20-0x1000706f | - ("." ".." are BigFile's) | - | FM-B | name ours. CLocalProto (could be one TU with Archive.cpp: no data or order evidence either way; Rich has 14 C++ objects). sh3match 5/6 |
| StdFile.cpp | 0x10007070-0x1000793f | 0x10009658 (CStdFile vftbl) | - | FM-B | name ours. Starts with the class-definition members: in-class IsOpen (DLL view), implicit copy ctor/op=; then source order Close..WriteTextF, then ??_ECStdFile (0x100077a0, ~CStdFile inlined) and Open last. sh3match 18/19 |
| UserPath.cpp | 0x10007940-0x10007b2b | 0x1000965c-0x100096ad ("%s\data\cfg" ... "%s/Careers/%s") | 0x10016ea8-0x100186a7 (6 x char[0x400]) | FM-B | name ours. Get/Set*Path, SetCurrentPlayer; sees no class. Buffer names chosen by cl's .bss hash walk (clorder) to give player path, save file, current player, data path, save path, user path. sh3match 10/10 |
| (CRT) | 0x10007b2c-0x100080ab | | 0x100186a8- | - | import thunks, msvcrt.lib startup, ehvecdtr, SEH prolog |

## Notes for the relink
* Rich header: 96/3077 C++ x14, 95/3077 C x7, 15/3077 masm x3, 93/2067 x2, 93/2179 x2,
  93/3077 x7, 105/2067 x4, linker 90/3077; 77 imports; PE header at 0xf0.
* Whole-DLL relink: re/archive/layouts/filemanager.py, re/archive/docs/filemanager.md (Rich/imports/exports
  identical; residue = ICF survivors of the BigFile/IniFile xtree copies + in-object order).
* `.data` holds only the CRT block, the RTTI type descriptors and `CIBigFileManager::ms_pIBFManager`
  (0x1000d0c8, 0, unreferenced by code); everything else is .bss.
* ICF: `??4CArchiveProto`/`??4CIBigFileManager`/`??4CLocalProto` (return this) fold into
  0x10002c20 (fmutil); `std::logic_error::what` 0x10001100 is shared by the three exception vftables.

## FM-B notes (0x10005000-0x100080ab)
* Function status (sh3match, 2026-10-28): IniFile (>= 0x10005000) 29/31, Archive 13/13,
  LocalProto 5/6, StdFile 19/19, UserPath 10/10.  Open DIFFs (register allocation):
  `NewSection` 0x10005c50 (same size; `line` kept in its stack slot and `end` in ebx in the
  original; declaration order, `line +=` spellings, `-1 !=` etc. do not change it),
  `CreateIniData` 0x10005dc0 (now top-tested with `goto next` and the merged AddEntry
  condition: same size and layout, remaining: zero constant in ebx instead of edi and the
  following register choices), `CLocalProto::FileRead` 0x10006dd0 (h in edi / size in esi,
  original swapped; declaration order, nesting, types, `n` copies do not change it).
* 0x100053a0 is `_Tree::find`, not lower_bound (it re-checks the key and returns end()):
  FindSection/DeleteSection call `SECTION_MAP->find(h)`, written `it; it = find(h);`
  (assignment: the result is read through eax).  FindSection's first m_pLastSection read goes
  through a reference so cl reloads the member after `m_pLastEntry = 0`; DeleteSection compares
  `s == it->second`.  Fixed (2026-10-28): Write (statement order), Archive FileRead (`int n =
  f->nSize`), FindSection/DeleteSection/find, GetPrivateProfileString (GetString not
  forceinline).  See codegen-recipes items 5-9.
* Idioms: argument evaluation order decides the call sequence: `FindArchiveFile(FindArchive(a), f)`
  and `FindSectionEntry(FindSection(s), k)` must be split into two statements (cl evaluates
  right to left).  `strcmp(".", fd.name)` (literal first) gives the original `repe cmpsb`
  operands, and the result is tested through an int (`int r = strcmp(..); if (!r)`).
  NewSection keeps the new buffers in locals (`char *name = new char[n]; s->name = name;`),
  which also makes EngAlloc register-cached.  Separate `if (!a) return; if (!a->pFiles) return;`
  (not `||`) for the shared early returns.  `items[n]` (not `items++`) in CArchiveProto::EnumItems.
* Merge check (2026-10-28): IniFile.cpp + IniFile_hi.cpp bodies concatenated into one scratch TU
  give 58/68 (separately 29/37 + 26/31 = 55/68): FM-A's AddEntry-area functions gain, FM-B's
  are unchanged.  The merged form is what the relink needs anyway.
* Relink order (2026-10-28, re/archive/docs/filemanager.md): IniFile.cpp defines `CTextFile()` first,
  `SaveFileAs`/`SaveFile` before `WriteStringToFile`, `FindSection`/`FindEntry` after
  `EntryExists`, and `GetIniFile` before `CIniFile(file, crypted)`: this reproduces the original
  object order (end-phase `CTextFile()/SaveFileAs/SaveFile` after the in-place `_Rrotate`,
  `insert` after `FindEntry`, `??_F` before `GetIniFile`).  `??_GCIniFileRef` after
  GetIniFile (done 2026-10-28: the CIniFileRef ctor's dead `GetIniFile(0, ...)` call defers the
  out-of-line ctor behind GetIniFile; relink residue 4,908 -> 949).
* Relink: CStdFile's `??_E` precedes Open (done: Open is defined before Close, so it is
  deferred behind ??_E; re/archive/docs/filemanager.md); the IniFile object
  needs FM-A's and FM-B's functions merged in address order (IniFile.cpp then IniFile_hi.cpp
  bodies) - the xtree block and `insert` sit between them as described above.
* Tests: src/tests/FileManager/test_fm_stdfile.cpp, test_fm_archive.cpp, test_fm_userpath.cpp
  (`int test_<name>()`, fmutil functions faked in the test, only the covered TU linked;
  unresolved __imp_ engine symbols -> fake_unused).  Registered in src/tests/FileManager/run_tests.py
  (2026-10-28); IniFile_hi.cpp has been merged into IniFile.cpp and deleted.
* Tools: re/archive/tools/fm_variant.py (source variants of one function; `sym:addr` mode compares a
  named compiled function directly), re/archive/tools/fm_cmp.py (side-by-side disassembly of a
  compiled function or .obj symbol against an address).

## FM-A notes (0x10001000-0x10004fff)
* Function status (sh3match): BigFile 44/46, CfgCrypt 19/19, FileManager 24/24, fmutil 18/18,
  FolderManager 8/8, IniFile (< 0x10005000) 38/38.  Whole DLL (2026-10-28): 228/232 (BigFile 45/46,
  IniFile 67/69, LocalProto 5/6).
  Open: `CBigFileManager::OpenBigFile` 0x10002390 (same size, 68 bytes; `unsigned int size =
  attr.nFileSizeLow` cut it from 302: the original keeps `index` in edi loaded after the two
  `char[0x200] = ""` initialisers and size in esi, ours swapped; buf/p stack slots swapped).
* Idioms that mattered: `int n = strlen(s); char *p = s;` (pointer after strlen) in the CCfgCrypt
  string loops; explicit byte-zero loop (not memset) in CTextFile::SetSeparator; `x += x < N`
  counters and `~(uchar)t & (uchar)prev & 0x80` in NewLine; `return n == fwrite(..)` with
  unsigned n; member re-reads (`m_pLastEntry->...`, not a local) in FindSectionEntry; separate
  `if (!A) return false;` statements (not `||`) for early returns that the original lays out
  inline (CFolderManager::GetFileInfo, FindMapIndex); `switch` with `default: return x;` for the
  local/archive dispatch; duplicated tails (strlen/encode/fwrite in both branches) in
  SaveFileAs; `inline` (not `static`) helpers: a static copy gets a register calling convention
  (IniHash); FileGetInfo `inline` and GetString plain (out-of-line copies are exported);
  `new char[size]` gives the out-of-line `operator new` call of BigFile FileRead.
* Emission order (relink, done 2026-10-28): CfgCrypt.obj emits ??_ECCfgCrypt after Xor13 and
  FileManager.obj ??_ECFolderManager after FileGetInfo: in both the functions after ??_E are
  end-phase (deferred) functions.  CfgCrypt.cpp defines the ctor/EncodeChar/DecodeChar before
  the helpers they call and the vector loops call EncodeChar/DecodeChar; FileManager.cpp defines
  FileGetInfo after its users (re/archive/docs/filemanager.md).
  The engine operator COMDATs each TU defines decide ICF and .reloc; only BigFile's survive.
* Tests: `python src/tests/FileManager/run_tests.py` (6 programs: fm_cfgcrypt, fm_fmutil,
  fm_inifile (IniFile.cpp + CfgCrypt.cpp: CTextFile tokenizer, ini parse/get/set/save, plain and
  scrambled round trip), fm_stdfile, fm_archive, fm_userpath): all pass.  Unresolved __imp_
  symbols -> fake_unused, plain ones (Kernel vtable slots) -> fake_unused_fn.
* Tools: re/archive/tools/fm_dis.py (function starts incl. vftable-only functions, annotated
  disassembly), fm_cc.py (scratch compile, emission order), fm_show.py (compiled symbol vs
  original side by side), fm_try.py (source variants; `--sym` compares directly).
