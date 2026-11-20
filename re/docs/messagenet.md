# MessageNet.dll: whole-file rebuild from source

`MessageNet.dll` (49,152 bytes, 101 exports; `E:\SH3\GWX\MessageNet.dll`, identical to the
Steam/vanilla copy) is rebuilt from source with the recipe of [missionengine.md](missionengine.md)
and [drawlib.md](drawlib.md). **Not byte-identical yet** (see Status): the link has the right
size, sections, imports, exports, Rich entries and .data/.bss layout, and almost every function
matches on its own; the residue is the function order inside the big TU (Message.obj) and what it
shifts.

* Source: `src/silenthunter_root/silenthunter3/src/MessageNet/` (`build.json`, `"image": "messagenet"`).
  No `__FILE__` strings exist in the DLL; only `IMessageNet.h` is an original name (sh3.exe).
  The other file names are chosen.
* Function check: `python re/tools/sh3match.py <...>/MessageNet/<TU>.cpp`, annotations
  `// FUNCTION: MESSAGENET 0x...` (ICF-folded functions carry the survivor's address).
  sh3match: MessageNet.cpp 1/1, IDManager.cpp 33/33, Message.cpp 84/86 (fourth pass), DefaultIDManager.cpp 4/4.
  The 2 Message.cpp misses are `CMessenger::Update` (0x100045a0; right size and block layout
  since the fourth pass, register choice in its second loop left) and `CMessenger::BeginBuffers`
  (0x100036a0; also differs in the relink: register allocation of the counter/machine
  computation, not investigated). `TIDManager<IBaseObject>::Reset` (0x10005a00,
  IDManager.h, not annotated) also differs by 50 bytes.
* Rebuild: `python re/tools/relink.py re/layouts/messagenet.py` writes
  `build/relink/messagenet/MessageNet.dll`.
* Test: `re/tests/test_relink_messagenet.py`. `test_byte_identical` is an expected failure.
  `test_residue_bound` pins the size and at most 13422 differing bytes (fourth pass, below). `test_exact_code` requires
  0x10001000-0x10002960 (all of MessageNet.obj and IDManager.obj up to SetNumWorlds) to be instruction-identical (relocated fields and calls that leave the
  range excepted).
* Ghidra export: `re/analysis/MessageNet/`. It misses many small functions; use the vtables or a
  linear disassembly.

## Objects (link order) and what they hold

| Object | .text | Contents |
|---|---|---|
| MessageNet.cpp | 0x10001000-0x100016a4 | DllMain, `g_hModule`, the creator registry `g_creators` (`std::map<ushort, IObjectCreator*>`), the owners of the default ID manager and messenger (`CDefaultIDManager`/`CDefaultMessenger`: no ctor, dtor only, hence the 3 `$E` initialisers and 3 atexit thunks at 0x10006260-0x10006324). Also the std::logic_error/out_of_range members and the map's tree code, which the globals instantiate. |
| IDManager.cpp (+IDManager.h) | 0x100016b0-0x10002cb4 | IIDManager's exported members and `CIDManager` (0x15C bytes: per-world free lists of `SIDEntry` slots, `SWorldInfo`, trace file and name), `I_CreateIDManager`/`I_ReleaseIDManager`, the exported `SIDNet()`/`IsNil`, and the unreferenced `.data` strings "---"/"+++". |
| Message.cpp (+Messenger.h, NetStream.inl, IMessengerDll.h) | 0x10002cc0-0x10005ac0 | `SIDNet(ushort,uchar)`, IBaseObject/IMessage/IMessenger/IObjectCreator/CMessage, `CMessenger` (0x50 bytes: handler map `map<ushort, list<IBaseObject*>>`, message queue `list<IMessage*>`, per-machine write streams, statistics), the IObjectCreator registry statics, the GetDefault/ChangeDefault functions, `SIDNet::operator==`/`SetNil`, and the `TIDManager<IBaseObject>` instantiation. It is one TU: the CMessenger ctor/dtor inline `IMessenger()`/`~IMessenger`, and TIDManager::Reset inlines SetNil/operator==. |
| DefaultIDManager.cpp (+IDManager.h) | 0x10005940-0x10005aba | GetDefaultIDManager, ChangeDefaultIDManager, `SIDNet::operator==`, SetNil and the `TIDManager<IBaseObject>` instance (`??_G`, Reset). This is a separate object: in Message.obj these functions could only follow GetDefaultMessenger (the last function of its last end sweep, cl-emission-order.md) if each waited for that sweep, which `operator==`/SetNil/ChangeDefaultIDManager (no references) cannot. As an object linked after Message.obj they fall into place, and the TIDManager vftable follows CMessenger's in .rdata. It is one of the two extra C++ objects of the Rich header; Placeholder.cpp was dropped for it. The TIDManager ctor is an inline explicit specialisation defined before GetDefaultIDManager, so that GetDefaultIDManager is compiled in place ahead of the template instances (the original order is GetDefaultIDManager, ChangeDefaultIDManager, ==, SetNil, `??_G`, Reset). |
| StdAfx.cpp (/Yc) | 0x10005ac0-0x10005d04 | The implicit (copy ctor, operator=, default ctor) and in-class inline members of the exported classes (SIDNet::operator=, IIDManager::SetCrtWorldAsLocalMachine/IsObjectServer/IsWorldServer, ISaveLoad::InstantSave/~ISaveLoad, ...), plus ISaveLoad's vftable. |
| Placeholder2.cpp | - | Rich header only: 9 C++ objects = 5 TUs + 3 CRT objects + 1 unknown. Placeholder2.cpp also emits the type_info type descriptor (`typeid(type_info)`): the original's copy is 4-byte aligned at 0x1000a0a4, while the CRT's (ti_inst.obj) is 16-byte aligned. |

## Toolchain and link

* cl 13.10.3077 `/O2 /MD /W3 /DWIN32 /DNDEBUG /D_WINDOWS /D_USRDLL /DMESSAGENET_EXPORTS`.
  * **No /EHsc**. new-expressions have no EH cleanup and local objects have no unwind states, but
    the STL's own try/catch (`_Buynode`, `_Uninit_copy`, ...) still builds EH frames.
  * No /GS. `/O2` implies /Ob2: functions defined earlier in a TU are auto-inlined (IsNil in
    FindObject, SIDNet(ushort,uchar) in the CMessage ctor).
  * PCH: StdAfx.cpp `/YcStdAfx.h`, the others `/YuStdAfx.h`.
* **The STL headers must not be in the PCH.** StdAfx.h has windows.h, stdio.h, math.h,
  PathStripPathA and IMessageNet.h. `<map>`/`<vector>`/`<list>` come from the private headers,
  for two reasons:
  * In a /Yu TU, `logic_error::what` then calls the imported `basic_string::c_str` instead of
    inlining it.
  * The std exception classes' members must be emitted where the TU includes the STL, which is
    after DllMain in MessageNet.cpp, so `what`/`??_G` follow DllMain.
* link 7.10.3077 `/DLL /OPT:REF /OPT:ICF /OPT:WIN98 /BASE:0x10000000 /NODEFAULTLIB` (explicit /OPT:ICF since the third pass) (/OPT:WIN98: 4 KB file
  alignment). ICF is on, and folds e.g. the IMessage default getters/setters,
  ISaveLoad::ConfigObject, CIDManager::SetTraceFile and the interface operator=s.
  * Objects: `MessageNet.obj IDManager.obj Message.obj DefaultIDManager.obj StdAfx.obj Placeholder2.obj`.
  * Libraries: `SHLWAPI.lib msvcrt.lib msvcprt.lib oldnames.lib`. SHLWAPI.lib is generated by the
    layout: a /def with `PathStripPathA@4`, hint patched to 117, and the members' `@comp.id`
    stamped Implib700 build 9210 (Rich 0x19/9210 ×3). It comes first, so it also supplies
    `__NULL_IMPORT_DESCRIPTOR`, and the import directory order is SHLWAPI, MSVCR71, MSVCP71.
    `msvcprt.lib` is `build/implib`'s.
* Post-link: the two link timestamps are set to 0x42AE991C.

## Ordering findings (cl 13.10)

* A function that calls a not-yet-compiled function is deferred to the end of the object. For
  example, `SetCrtWorldDbg` comes after `SetCrtWorld` because it calls a static `StripPath`
  helper that is defined after it.
* Implicit and inline members of dllexport classes are emitted in class *definition* order (not
  forward-declaration order) in the /Yc object. The header now defines ISaveLoad right after
  IBaseObject.
* The class order of the header also moves code in /Yu objects. With the DLL's IIDManager
  defined before IObjectCreator, `??_E IIDManager` moves ahead of GetNumWorlds in IDManager.obj.
  It is therefore kept at its late position, after TObjectCreator, as in the client view.
* `??_E` (vector deleting dtor) is emitted at the class definition only if the compiler has
  already generated the `vector destructor iterator` (`??_I`). Any earlier inline function that
  does `delete[]` on a class with a dtor triggers it, even an unused one. Otherwise `??_E` goes to
  the end of the object.
* ICF picks a survivor that is neither always the first nor always the last copy in link order.
  Reproduce the source structure and let link decide.

## Status (2026-10-28, second pass): 18,965 differing bytes (see Third pass: 16,966)

Already identical:
* sizes, section table and alignment;
* the import directory with names and hints;
* the 101 exports and their RVAs (except where code moved);
* the Rich entries except the Import0 count (29 vs 85) and with it the PE header offset (0xE8 vs 0xE0);
* .data/.bss layout;
* the code of MessageNet.obj and of IDManager.obj up to CloseTrace (0x10001830).

Residue:
1. **Message.obj emission order** (about 10.5 KB of masked differences in 0x10002cc0-0x10005ac0).
   The original emits nothing on the fly after ChangeDefaultMessenger: everything from
   FreeBuffers on comes from the end-of-TU phase.
   * Fixed with the deferral rule: CNetStream's inline Serialize overloads (NetStream.inl) are
     defined at the *end* of Message.cpp, so BeginBuffers and Send (which call them) are deferred.
     Deliver's nil test is an inline helper `IsNilID` defined last, so Deliver is deferred too.
     This took the file from 26,041 to 21,484 differing bytes.
   * GetDefaultIDManager, ChangeDefaultIDManager, `SIDNet::operator==`, SetNil and the
     TIDManager instance moved to their own object, DefaultIDManager.cpp (see the object table):
     21,484 -> 18,965 differing bytes. `clemit.py explain` showed that no source arrangement
     inside Message.obj can put functions without references after its last end sweep.
   * `??_E` IBaseObject/IMessage are not emitted right after their ctors. The original emits a
     dllexport class's `??_E` right after its ctor when the dtor was already compiled and `??_I`
     already exists. An unused `delete[]` helper in Message.cpp does not do it (the decision is
     made in the PCH). In StdAfx.h it does, but it breaks IDManager.obj's order.
2. `CMessenger::Update` (0x100045a0, 826 bytes): register/stack-slot allocation and the placement
   of two blocks. `TIDManager::Reset`: loop rotation (50 bytes).
3. The resulting size changes of Message.obj's EH data (.rdata before the import directory), and
   with them every RVA in the IAT/INT and the relocations.
   * **ICF survivor choice is fickle.** Unrelated edits in Message.cpp flip which copy link keeps:
     * for the identical `~logic_error`/`~out_of_range`/`~length_error`, MessageNet.obj's copy
       (original) or IDManager.obj's;
     * for `CIDManager::SetTraceFile` versus the empty IMessage setters, IDManager.obj or
       Message.obj (original).
   * In the current build the dtors fold into IDManager.obj, which shifts MessageNet.obj from
     0x10001570 and IDManager.obj by 0x20. Every function of both still matches on its own.
   * Expect this to settle once Message.obj is right. Per link710-icf.md the survivor is decided
     by a qsort over (relocation count, size) of *all* code COMDATs, including discarded ones, so
     it follows from the complete COMDAT list and cannot be fixed per group. In this build the
     TIDManager `??_G` also folds into CIDManager's copy in IDManager.obj (original: the
     DefaultIDManager.obj copy).
4. The StdAfx.obj tail (0x10005ac0-0x10005d06): SIDNet::operator= and IBaseObject(const&) are in
   place, but the IIDManager members come after IMessenger(const&), not right after
   SIDNet::operator=. `??_E ISaveLoad` comes at the end, not after ISaveLoad(const&). The original
   order needs IIDManager defined early and `??_I` pre-generated, and both conflict with the
   IDManager.obj order (see the ordering findings). Some header arrangement must satisfy both; it
   is not found.
5. Rich Import0 count 85 vs 29: possibly a different msvcprt/msvcrt import library; not
   investigated.

## Header (IMessageNet.h) changes

The client view (sh3.exe, SimData, ...) is unchanged token for token, apart from the moved
ISaveLoad definition.
* `check_imports.py`: 477/477 imports, 26/26 vtable slots, 5/5 functions.
* sh3match before/after on every client TU whose object changed (gameinfo, MisContacts, MisNet,
  Game, PageBarracks, PageNavalAcademy, PageTorpedo, PageVideosettings): identical counts.
* TObjectCreator::CreateObject stays on line 285.

DLL-only parts are under `#ifdef MESSAGENET_EXPORTS`:
* SIDNet: implicit operator=.
* IBaseObject: declared default ctor (Message.cpp).
* IObjectCreator: implicit default ctor (it lies in StdAfx.obj).
* IMessenger: `IMessengerDll.h` with real names and types; for example Post returns bool and takes
  a float delay.
* IIDManager: real slot names and types, inline SetCrtWorldAsLocalMachine/IsObjectServer/IsWorldServer,
  and a friend `CDefaultIDManager`.
* TIDManager: defined in IDManager.h, deriving from CIDManager.

### The ISaveLoad destructor: which header revision

In the DLL, `InstantSave` and `~ISaveLoad` sit with the PCH-generated members of StdAfx.obj
(0x10005b60/0x10005b70), and ISaveLoad's vftable is emitted only by StdAfx.obj. So the DLL's own
IMessageNet.h defines them **inline in the class**: `virtual ~ISaveLoad() {}`. A definition in a
.cpp would put them in that object. `ConfigObject` is out of line; its empty body folds with the
IMessage setters at 0x10002dc0.

That is the revision the game static library was built with (`MSGNET_INLINE_ISAVELOAD_DTOR`,
~CGameInfo 0x4e4460 inlines the dtor). sh3.exe's own objects call `[__imp_??1ISaveLoad]` even for
direct bases, so they were compiled against an older header with an out-of-line `~ISaveLoad`.

Other semantic notes:
* `SIDNet::IsNil` is `id == 0xFFFF || machine == 0xFF`. The client header's never-emitted inline
  body says `&&`.
* `IObjectCreator::UnRegister` calls the creator's slot 3 and does not erase the registry entry.
* IIDManager slot 12 (SimData calls it with a file name) is an empty `SetTraceFile`.

## Where the remaining residue comes from (2026-10-28, checked with clemit.py and linkicf.py)

* **ICF** (`tools/icfcheck.py` on the relink reproduces our folds except 3 list-instance
  positions). MessageNet.obj and IDManager.obj are now identical up to 0x10002960. There the
  `??_G` group {CIDManager, TIDManager<IBaseObject>} keeps IDManager.obj's copy, the original
  DefaultIDManager.obj's. The survivor is the first in an unstable qsort over (relocation count,
  size) of all code COMDATs of the link, so it follows from the complete COMDAT list. It will
  only come right once Message.obj's COMDATs (sizes included: Update, Reset) match. No local
  edit can choose it.
* **Message.obj order** (`clemit.py explain`). Apart from ICF-ambiguous entries, the real
  difference is where the deleting destructors of the PCH's dllexport classes sit.
  * The original emits `??_E IBaseObject` and `??_E IMessage` in place right after their ctors,
    and `??_E` CMessage/IObjectCreator/IMessenger at the start of the end phase. For that, `??_I`
    must be compiled before IBaseObject's ctor.
  * Ours waits for `??_I`, which under /Yu is a PCH inline placed at the end of the TU.
  * A `delete[]` trigger in StdAfx.h makes `??_I` available. It then fixes the StdAfx tail and
    IMessage/IMessenger/IObjectCreator, but it also moves `??_E IIDManager` in IDManager.obj in
    place, where the original defers it. It also puts `??_E IBaseObject` before its ctor. Net
    result: 20,939 instead of 18,965 bytes, so it is not applied.
  * The original evidently had `??_I` available in Message.obj but not in IDManager.obj. That
    needs a header or PCH difference between the two TUs that the binary does not show: e.g.
    Message.cpp including a header with an inline `delete[]` before StdAfx.h's classes are used,
    which is impossible with /Yu. So it is left open.
* **Codegen:** `CMessenger::Update` (826 bytes) and `TIDManager::Reset` (about 50 bytes); their
  sizes also feed the ICF sort.
* **Rich import count** (85 vs 30) and the PE header offset that depends on it. Rich prodid 1
  build 0 ("Import0") counts the import-library members the linker pulled. Tested (experiment in
  `re\experiments\richtest\run.py`, Rich dump tool `re\tools\richdump.py`): relinking with the
  genuine VS .NET 2003 import libraries (`E:\tools\vs2003\lib`: msvcrt, oldnames, msvcprt, plus
  kernel32) leaves the count at 30, and so does `/OPT:NOREF`. All other Rich entries already
  match. So the import libraries are not the cause: the original's objects referenced 85
  distinct imported functions, while only 29 survive in the import table. The other ~56 must be
  referenced from code that /OPT:REF discarded: unreferenced inline/template COMDATs in the
  original objects (most likely STL/C++ library instances calling MSVCP71/MSVCR71 imports) that
  our sources don't instantiate. This is a hint about source content (extra STL usage), not a
  link-recipe issue; it probably explains similar Import0 gaps in other DLLs (e.g. Utils).
* **Refuted: Message.cpp without the precompiled header.** This would make `??_I` exist in
  Message.obj but not in IDManager.obj. Tested by compiling Message.cpp without /Yu: Message.obj
  then emits the exported implicit members at its start (IBaseObject(const&), ISaveLoad(const&),
  IMessage(const&), the operator=s, ...), and since it precedes StdAfx.obj, link keeps those copies.
  * The original has them only in the StdAfx tail, so Message.obj must have used the PCH that
    contains IMessageNet.h.
  * Result: 21,485 bytes instead of 18,965.
  * A header with an inline `delete[]` included before IMessageNet.h is only possible without
    that PCH, so the same argument refutes it.
  * The Rich header can't tell /Yu objects from non-PCH ones: both count as C++ 13.10.3077.

## Third pass (2026-10-28): 18,965 -> 16,966

New tools:
* `tools/mn_residue.py`: bytes per section and per original object range.
* `tools/mn_rdata.py`: `.rdata` split into IAT, own data, CRT data + `.xdata$x`, import directory, `.edata`.
* `tools/mn_funcdiff.py`: differing bytes per function of our map.
* `tools/mn_icf.py`: linkicf model of the relink. `--check` compares the model with the map. `real_report()` checks every fold group of the real link against the original layout: the group's code must lie between its kept neighbours' original addresses.
* `tools/mn_icfplace.py`: dead-node fit, as in fm_icfplace.py.
* `tools/mn_try.py`: relinks a scratch copy of the sources with an edit script.

| class | before (18,965) | now (16,966) | what was done |
|---|---|---|---|
| Rich Import0 (85 vs 30) and PE header offset | ~190 (headers) | 0 | MessageNet.cpp includes `<string>` after DllMain. Its iostream/locale instances are discarded, but they load exactly 55 more import members: Import0 is 85. Utils.dll has the same 55 msvcprt phantoms (utils.md). Placed before DllMain, the std exception members would precede DllMain. In Placeholder2.cpp (any link position) the IAT comes out wrong. |
| MSVCR71 IAT order (25 slots, every `call [__imp_]`, INT) | 29 of 29 slots wrong | 3 slots wrong (strncpy/fprintf/memmove) | Same change: the phantoms enter the IAT qsort (es_iatfit.py validate: 4 mismatches, including SHLWAPI). |
| `.xdata$x` 0x1bc too large: every RVA after the IAT shifted (import directory, `.edata`, `.reloc`) | most of .rdata | 0x10 left | **`/OPT:ICF` explicitly** (layout). Folded template copies (`_Uninit_copy`, `_Uninit_fill_n`, `_Insert_n`, list `_Buynode`) kept 5 duplicate FuncInfo records under /OPT:REF alone. The original has 13, one per live EH function. With /OPT:ICF the EH tables fold too. Vftables are unchanged (no identical ones). |
| SHLWAPI hint/name | 18 bytes | 0 | The /def entry `PathStripPathA@4` gave name type NAME, i.e. the decorated hint/name with hint 0. patch_hints matched nothing. The layout now sets NAME_UNDECORATE, then hint 117. |
| CNetStream::Serialize position | (shift) | 0 | A **member template** `template <class T> bool Serialize(T &)` (NetStream.inl, sizeof branches folded, same bytes). As template instances they are compiled after `_Max`..`_Dec`, as in the original (0x100033f0/0x10003460). The overloads were compiled before `_Max`. |
| `??4SIDNet` (StdAfx 0x10005ac0) and `CMessage::Set_To/Set_From` | 0x10 + 2 x 0x10 short | 0 | The original copies member by member, which only a user-declared operator= does (an implicit one copies a dword; tested with dllexport, pack, bitfield, base, volatile). The DLL view of IMessageNet.h now has the in-class body. Set_To/Set_From assign `id`/`machine` explicitly: if they used the operator, Message.obj would emit `??4SIDNet` in front of SIDNet's ctor. |
| ICF survivors (SetTraceFile group in IDManager.obj, `??_G` TIDManager, GetName/GetPhysicalDest, clear, ...) | ~5,000 after the changes above | 0 wrong groups except the FREE ones below | **FITTED:** MessageNet.cpp starts with two dead naked functions, 31 and 32 bytes, with 0 relocations (`FittedIcfNode31/32`). mn_icfplace.py `--nodes 2 --nmax 1 --at "before MessageNet"` found them; one node (nmax 8) has no solution. They are the first code COMDATs of the link. In Placeholder2.cpp linked first, the .data order breaks. Re-run `mn_icf.py` (real_report) after any COMDAT change. |

Classification now (16,966): headers 9, .text 10,208 (MessageNet 10, IDManager 41, Message 7,935, DefaultIDManager 374, StdAfx 508, CRT range 1,340), .rdata 6,283, .data 8, .reloc 458.

What is left, by cause:
1. **CMessenger::Update is 0x20 short** (0x4d0 against 0x4f0). This shifts every byte from Post (0x10004a90) to the end of `.text`: the rest of Message.obj, DefaultIDManager, StdAfx, the CRT range. Through the RVAs it also shifts the EH tables, the export table and `.reloc`. It is now the largest single cause, about half the residue.
   * Differences: the original keeps 0xFFFF in edi and 0 in esi; ours reverses them and uses immediates.
   * The original also uses `<=`-form x87 compares (`test ah,0x41; jp/jnp`) and keeps the `push_back` block out of line.
   * Tried: `<= now` with the Deliver branch first (worse), `due = x <= now` (2 fewer asm diff lines, same size), reordered locals. No change of size.
2. **Message.obj `??_E` in place.** The original compiles `??_E IBaseObject`/`??_E IMessage` right after their constructors (0x10002d00, 0x10002de0). Ours compiles them at the start of the end phase. This shifts 0x10002d00-0x10003630 by -0x60/-0xc0.
   * New finding: `??_I` is generated by c1xx after a certain *volume* of IL. A large dead function before SIDNet's ctor, or `<windows.h>`/`<math.h>` after IMessageNet.h in StdAfx.h, moves `??_I` before IBaseObject's ctor.
   * But `??_E` stays at the end anyway. Its IL comes from the PCH, so `??_I` being early is not enough.
3. **Head-node `_Buynode()`** (list `_Buynode`/`_Incsize`/`_Tidy`, 0x10003b90-0x10003d30). This is the same symptom as utils.md: the head node is one sweep later in the original, so its ICF groups are left free in the fit. Waiting for the cl-emission-order.md rule.
4. **`~CMessenger` / `AddHandler` order.** The original order is dtor, AddHandler, ctor (all sweep 13). Ours puts AddHandler in sweep 12, because the dtor waits for `dtor map` (sweep 12).
5. **StdAfx tail.** IIDManager's members come after SIDNet::operator=, `??_E ISaveLoad` is in place, and the operator= group survivor is the last one (0x10005d00). This is unchanged from the first pass (the IIDManager/`??_I` conflict).
6. **IAT: strncpy before memmove/fprintf.** The static `StripPath` is compiled on its own before the vector templates. The original inlines it into SetCrtWorldDbg only, after the templates. static, inline, `__forceinline`, noinline and a PCH inline were tried: all of them are still emitted at the TU end before the templates. Worth about 30 bytes.
7. `.rdata` own data is 8 bytes short: the original has `00000000 17b7d138` (0.0f, 1e-4f) in front of IBaseObject's vftable. `.xdata`/CRT data are 8 bytes short. Together these shift `.edata` by 0x10.

## ICF want check (2026-10-28)

`mn_icf.py`'s want already comes from the original image (`where_in_orig` + `placed`), not from
our own link. `tools/icf_want_from_image.py messagenet` (link710-icf.md, "Wanted survivors from
the original image") agrees on all 15 fold groups. The only wrong survivor is still the StdAfx
`operator=` group: we keep `??4IBaseObject`, and the original's copy is `??4IIDManager` at
0x10005d00 (the StdAfx tail, see above).

## Fourth pass (2026-10-28): 16,966 -> 13,422

Classification now: headers 9, .text 6,493 (MessageNet 10, IDManager 51, Message 4,294, DefaultIDManager 214, StdAfx 523, CRT range 1,401), .rdata 6,283, .data 8, .reloc 629. ICF: `mn_icf.py` shows only the known StdAfx `operator=` group wrong; the FITTED nodes in MessageNet.cpp still hold (no refit needed).

**`CMessenger::Update` is now 0x4f0 bytes with the original block layout**, so Post and everything after it are back in place (-3,544 bytes). Harness: replace the function body in a scratch copy and relink (`mn_try.run` with an edit callback), then diff the disassembly of both images. What did it, in order of effect:
* **`unsigned short header`** instead of `unsigned int header` + `*(unsigned short *)&header`. cl 13.10 then widens the stack slot (dword loads for `>> 12`/`& 0x3FF`, dword store of the masked value, `movzx` for `start + header`), and the register freed by not caching `header` is the one that holds 0xFFFF (edi) across the inner loop. Also gave the original stack layout (header 0x14, id 0x18, from 0x1c).
* **No gotos in the inner loop.** `IMessage *msg = 0;`, the two kinds as nested `if (obj) { msg = ...; if (msg) msg->Set_To(...); }`, then `if (msg) { ...whole processing... } else in.m_pos = start + header;`. With `goto skip` (or with `if (!msg) { skip; continue; }`) cl lays the skip and push_back blocks out in line; with the if/else form they go to the original's out-of-line spot (after the second loop's `!due` part) and the size comes right.
* `if (msg->Get_TimeToDispatch() <= now) { Deliver; DeleteMe; } else { ...push_back; }` and `due = Get_TimeToDispatch() <= now` (`test ah,0x41; jp/jnp`).
* Second loop: `if (msg->CheckFlags(3) == 1) { ResetFlags; SetFlags(2); } else { it = Dequeue(it); continue; }` (the Dequeue setup goes out of line, tail-merged with the final Dequeue call).
* `if (start + header != in.m_pos)` (compare operand order); `SIDNet id(...); unsigned short header = 0;` declared before `in.Init(...)` (store order at the loop head).
* NetStream.inl: the 16-bit read stores byte [0] (`c >> 8`) before byte [1]. The out-of-line `Serialize<unsigned short>` is identical either way; the copy inlined into Update needs this order.

Left in Update (87 asm diff lines, same size): in the second loop the original keeps the node pointer `it` in edi and spills `dest` to [esp+0x38]; ours keeps `dest` in edi and spills `it`. Not an ordinal tie (0..63 typedef pins before MessageNetImpl.h and before Update: no change). No change from: declaring dest/it/msg/due/remote at function scope (any order), `while` instead of `for`, `it++`, `short dest`, operand order of the dest compares, a fully structured (continue-free) second loop (worse: 0x500 bytes), local declaration order of `buf/size/in/reliable`.

**Head-node `_Buynode()` (not fixed).** Original order 0x10003b50-0x10003e60: list `erase`, list value `_Buynode`, `_Incsize`, list head `_Buynode`, `_Tidy`, creators-map value `_Buynode`, tree head `_Buynode`. Ours: list head, `erase`, creators-map value, `_Incsize`, list value, `_Tidy`, tree head. `clemit.py explain --pch StdAfx.h --image` puts placement new at IL#3 (from `<list>` outside the PCH); with `<new>` in StdAfx.h it becomes a PCH inline but sits at IL#0, before every `_Construct` (IL#321..335), so the rule of cl-emission-order.md cannot fire. Tried (each a full relink, `build/mnwork/c4scr/srch.py`, 120 random StdAfx.h include lists: windows/stdio/math/IMessageNet.h order + 1-4 of `<new> <memory> <utility> <exception> <xutility> <xmemory> <iterator> <functional> <limits> <typeinfo>` and C headers; plus 5..1000 unreferenced inline functions in StdAfx.h): none gives the original order; the best total is 13,412 (`<new>` first, -10 bytes, unrelated to the head node; not applied). `<list>`/`<map>`/`<xtree>` in the PCH move these functions but break MessageNet.obj/IDManager.obj (+2,500..+8,000), as noted in the first pass. So the original's StdAfx.h for MessageNet still has to be found; a fit would have to search with the STL inside the PCH *and* repair MessageNet.obj's `what`/`c_str` and the exception members.

**`~CMessenger` / `AddHandler` (not fixed).** AddHandler (op[] + inline push_back, bytes identical) is ready in sweep 12 because `operator[]` is compiled in sweep 11; the dtor waits for `dtor map` (sweep 12, after the dtor in deferral order) and goes to sweep 13. Moving AddHandler's definition (before Reset/RemoveHandler/the dtor, after the ctor, at the end) changes nothing. It would need a reference from AddHandler to something compiled in sweep 12 after it (ctor/dtor map) or the dtor to become ready in sweep 12; no source form that keeps AddHandler's bytes does either. Also seen: the original has `??_GCMessenger` after the ctor (0x100058d0), ours right after the dtor.

Also found: `CMessenger::BeginBuffers` (0x100036a0) differs in the relink (register allocation of the loop counter and the `i < n ? 0 : n` sbb form), about 140 bytes in place; not worked on.

## Fifth pass (2026-10-28): .rdata, 13,422 -> 7,463

New: `tools/mn_rdata.py [image] --classify` sorts every differing .rdata byte. Each region is compared dword by dword:
* moved (layout): the same word sits a few bytes away.
* text ptr / data ptr: both words point into .text, or both into the data sections.
* content: anything else, listed with its address.

**Classification of the 6,283 .rdata bytes before the fix**

| class | bytes | what it was |
|---|---|---|
| moved (layout) | 5,470 | Everything after 0x100071ec was 8 bytes early. After `.sxdata` (aligned to 16) it was 16 bytes early: the load config, `.rdata$r`, the whole `.xdata$x`, the import directory/INT/hint-names and all of `.edata` |
| data ptr | 384 | Knock-on of the same shift: the IAT/INT hint-name RVAs, FuncInfo -> unwind/try maps, import descriptors, export name RVAs |
| text ptr | 386 | Knock-on of .text shifts: vftable slots (CRT `_purecall` is +0x30), FuncInfo/handler addresses, SafeSEH handler RVAs, export address table |
| content | 43 | The two constants below, the CMessenger vftable pad, and the hint/name order of three MSVCR71 imports |

**Cause (fixed): Message.obj's plain .rdata.** The original's Message.obj contribution starts with two non-COMDAT constants, ahead of its vftables:
* 0.0f at 0x100071ec, with no reference from code or data.
* 1e-4f at 0x100071f0, Dequeue's `fadd dword ptr [...]` at 0x10003ee4.

Ours had a single `__real@38d1b717` COMDAT after the list<T> string. That left the run starting at the IBaseObject vftable 8 bytes early. It also left the 8-aligned CMessenger vftable without its 4-byte pad at 0x10007384.

Message.cpp now defines `extern const float s_zero = 0.0f; static const float s_eps = 0.0001f;` before Dequeue, and Dequeue uses `now + s_eps`. The names are invented.
* `extern` is what keeps the unreferenced zero. A namespace-scope `const` is internal and gets dropped.
* A scalar `static const` is loaded from its own storage. A `static const float[2]` element is folded back into `__real@38d1b717`.
* The code bytes are unchanged. No COMDAT changed, so the ICF survivors are unaffected (`icf_want_from_image.py messagenet`: still only the StdAfx `operator=` group).

Result: 13,422 -> 7,463 differing bytes.

| section | bytes |
|---|---|
| headers | 5 |
| .text | 6,474 (the .rdata addresses in code now match) |
| .rdata | 340 |
| .data | 3 |
| .reloc | 641 |

The IAT and the `.xdata$x` layout are now identical.

**What is left in .rdata (340 bytes):**
* 311 bytes of .text-pointer knock-on: own vftables 175, EH/SafeSEH 23, export address table 113.
* 25 bytes of hint/name order: strncpy/memmove/fprintf, the known MSVCR71 load-order difference; the IAT slots themselves are right.
* 4 bytes moved.

None of it is independent of .text.

## 2026-11-03: function mismatches classified against codegen-recipes #20

* `CMessenger::BeginBuffers` 0x100036a0 (141 bytes, same size): a **call-free loop** with the whole
  register map permuted. Original: this ebp, numMachines edi (reloaded in the latch), the stream
  index esi, `i` cl, and the constant 0 in **ebx** (stores of `m_pos`/`m_nest` from ebx, `m_error` from
  bl, ebx borrowed for `machine` and re-zeroed). Ours: this edi, 2n esi, `i` bl, zero ecx. Item 20's
  rank -> esi/edi/ebx/ebp order still applies (the four callee-saved registers), but with no call in
  the loop the scratch registers compete too. Tried (no improvement): no `s` local, `machine`
  computed late, in the middle, as an `if`, as a ternary, `int` (other overload: 99 bytes but other
  code), `2 * n`, `n + n`, `int i`. Open.
* `CMessenger::Update` 0x100045a0: register choice in its second loop (item 20). Not retried this
  pass.
* `TIDManager<IBaseObject>::Reset` 0x10005a00 (50 bytes, not annotated): unclassified.

## Shift profile (2026-11-04, shiftprof.py)

* **The CRT tail is shifted by +0x26/+0x30:** about 1,700 of the 6,474 .text bytes, in
  0x10005c00-0x10006400.
  * Our game code ends at 0x10005d2c, against the original's 0x10005d06.
  * Most of that comes from `TIDManager<IBaseObject>::Reset` (DefaultIDManager.obj): 0xd9 bytes
    against the original's 0xba.
  * Smaller parts: IsObjectServer 0x1e/0x1c and IsWorldServer 0x11/0x15.
* **Reset:**
  * Ours calls `SIDNet::SIDNet()` (out of line, IDManager.obj 0x10001780) for the local `id`. The
    original has no constructor call: it stores `0xffff`/`world` straight into the local.
  * The original also keeps `id.id` in bp and ends with `jmp CIDManager::Reset` (a tail call).
  * Tried: the DLL view's `SIDNet()` in-class inline (IMessageNet.h, `MESSAGENET_EXPORTS` branch
    only) with IDManager.cpp's definition removed. The constructor COMDAT then moves to 0x100016c0
    and the residue rises 7,463 -> 8,034. Not kept.
* **Open:** a source form of Reset whose `id` local needs no out-of-line constructor.
* **Reset with a POD local** (2026-11-04):
  `struct { unsigned short id; unsigned char machine; } raw; SIDNet &id = *(SIDNet *)&raw;`
  * The constructor call is gone, and Reset lines up with the original except the loop shape: the
    original jumps back to a shared `id.id = result` test; ours rotates the loop and duplicates it,
    +0xd. The code end moves from +0x26 to +0x16.
  * But the residue rises 7,463 -> 8,043. The changed COMDAT set moves an ICF survivor in
    IDManager.obj (a -0x20 step at `??1IIDManager`, 0x10001400-0x10001800 +560 bytes).
  * Loop variants (`for (;;) { if (...) break; ...}`, the call result assigned in the `while`
    condition) give the same or worse bytes.
  * Not kept. To retry with an ICF refit (`icf2_search.py messagenet --build <fresh>`).
  * ICF model of the POD build (`icf2_search.py messagenet --build <POD relink>`): 12/18 (baseline
    14/18; new wrong group `list<IBaseObject*>::_Incsize`). A targeted `--search --only _Incsize`
    did not finish within 40 minutes. No fit, so the POD form stays out.
  * Parked (coordinator, 2026-11-04): the struct-view local is not clearly the original source; no further search.
