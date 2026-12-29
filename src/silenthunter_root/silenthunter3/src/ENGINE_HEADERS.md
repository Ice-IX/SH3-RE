# Engine DLL public headers (for sh3.exe)

Headers that let sh3.exe sources call the engine DLLs exactly as the original did.
Verify with `python E:\SH3\re\archive\tools\check_imports.py`; it exits non-zero on any mismatch.

- **Import check:** 477/477 engine imports of sh3.exe are declared and verified. The other 174 of the 651 imports come from system and CRT DLLs and are out of scope.
- **vtable check:** 26/26 virtual-call slot tests pass, and 5/5 real sh3.exe functions match byte for byte.

Paths are relative to `E:\SH3\src\silenthunter_root\`.

**SH3-Modernization, cleanup C3 (2026-12-08, docs/cleanup/CLEANUP_WORKPLAN.md):** the byte-matching header
opt-ins below are gone from the headers and build.json files: `TRUNTIME_ACCEPT_EXPR`, `TRUNTIME_CFG_ALL_FIRST`,
`TRUNTIME_PLAIN_NEW`, `MSGNET_INLINE_SIDNET_EQ`, `MSGNET_INLINE_IBASEOBJECT_DTOR`, `MSGNET_INLINE_ISAVELOAD_DTOR`,
`KERNEL_CTL_DTOR_SPEC`, `KERNEL_PLAIN_SMATERIAL_CTOR`, `KERNEL_INLINE_AUTOPOINTER_COPY`,
`KERNEL_IMPLICIT_SCONTROLLER_DTOR`, `PROPERTY_NOINLINE_CSTRPROP_CTOR`, `PROPERTY_NOINLINE_GROUP_CTORS` and
`KERNEL_DEFER_OPERATORS` (every client now takes the engine operators from Kernel.h).  Each client sees the one
default form.  The dated sections below record the VC7.1 matching work; the frozen VC7.1 reference keeps them.

## How to include

| DLL | Header | Name evidence | dllimport? |
|---|---|---|---|
| Kernel.dll | `silenthunter3/src/Kernel/Kernel.h` | chosen (sources Object.cpp, OTLENG_dx.CPP...) | yes (all) |
| MessageNet.dll | `silenthunter3/src/MessageNet/IMessageNet.h` (+ `MessageNet.h` wrapper) | **original**: `"../MessageNet/IMessageNet.h"` __FILE__ in sh3.exe | yes (all) |
| SimData.dll | `silenthunter3/src/SimData/SimData.h` | chosen; `simdata\SimExternalData.h` is original but its contents are unknown | **no** for functions; only `CSimData::ms_pstSimData` (data) is dllimport |
| FileManager.dll (Steam copy) | `silenthunter3/src/FileManager/FileManager.h` | chosen | yes |
| Utils.dll | `silenthunter3/src/Utils/Utils.h` | chosen (`../Utils/TRuntime.h` exists in .act files, not used by sh3.exe) | **no** (all calls go through jmp thunks) |
| DrawLib.dll | `silenthunter3/src/DrawLib/DrawLib.h` | chosen | yes |
| StateMachine.dll | `silenthunter3/src/StateMachine/StateMachine.h` | chosen | yes, except `SME::CAction`: only its statics are imported |
| MissionEngine.dll | `silenthunter3/src/MissionEngine/MissionEngine.h` | chosen | yes |
| Intro.dll | `silenthunter3/src/Intro/Intro.h` | chosen | yes |
| movietex.act | `silenthunter3/src/movietex/movietex.h` | **original** (__FILE__ in movietex.act) | **no** (ctor via thunk) |
| shared | `lib/include/TVector.h` | **original** (`../../../lib/include\TVector.h`) | inline template |

Each header defines `<DLL>_API` (dllexport under `<DLL>_EXPORTS`). Sizes and offsets are
checked with `ENG_ASSERT_SIZE` / `ENG_ASSERT_OFFSET`, a negative-array typedef because VC7.1
has no static_assert.

### Important global effects
- **`Kernel.h` defines inline global `operator new/new[]/delete/delete[]`.** `new` maps to `EngAlloc(size,0,0)`, `new(__FILE__,__LINE__)` maps to `EngAlloc(size,file,line)`, and `delete` maps to `EngFree`. This is required because sh3.exe imports no operator new or delete at all. It calls `EngAlloc(size,0,0)` 117+ times and `EngAlloc(size,file,line)` with gameinfo.cpp, menucontrols.cpp and similar. There is deliberately **no** placement `operator delete(void*,const char*,int)`: sh3.exe has no EH cleanup after `new(file,line)`.
- `FileManager.h`, `SimData.h` and `Intro.h` include `<windows.h>`. `CIniFile::GetPrivateProfileInt/String` must be renamed to `...A` by the Win32 macros; the DLL exports exactly those names.
- `TVector.h` declares `EngAlloc/EngFree` as dllimport, the same declaration as Kernel.h. Its four EngAlloc calls must stay on **lines 23, 29, 44 and 133**: the line numbers are in sh3.exe's code. sh3.exe must compile with `/I` pointing at `lib/include` so `__FILE__` = `../../../lib/include\TVector.h`.

## Confidence per header

**Kernel.h** (classes: sVirtual, sAutoList, sRuntimeClass, sRuntimeInstance, sRefTarget, sObject, sSector, sSectorAlignedBox, sGeometry, sPointSpriteGeometry, sMaterial, sTexture, sTextureManager (`Tex`), sVertexProgram, sPixelShader, sOcclusionQuery, sCamera, sLight + 4 lights, sController, sKeyController + 7 key controllers, sRenderController, sAutoPointer, sStdNameFinder, sStdIDFinder, sHashTable, sAssocTable, sInput, Transform3D, Quat, cAnswer, cEngAnswer, cServer, sBiCubicEvaluator, free functions)
- Exported signatures: **exact**. All 637 exports are declared except compiler-generated `operator=`.
- vtables: **high**. They come from the exported vftables, with ICF ambiguities resolved using sh3.exe's own vtables.
  - `sVirtual`: [0] dtor, [1] GetClassID, [2] IsKindOf, [3] Message
  - `sAutoList`: [4] SweepSubObjects
  - `sRuntimeInstance`: [5] Clone, [6] GetRuntimeClass, [7] Load, [8] GetData
  - `sRefTarget`: [9] Action, [10] DeleteMe
  - `sObject`: [11] AddChild, [12] RemoveChild, [13] ComputeCurrentSector, [14] Render, [15] AfterRender, [16] HierarchySweep
  - `sCamera`: [17] SetActive, [18] SetWorld, [19] ClearViewport, [20] Render()
  - `sLight` and `sSector`: [17] Affect / InSector
  - `sController`: [11] Reset, [12] Stop, [13] Assign
  - `sKeyController`: [14] ComputeValue
  - `sRenderController`: [14] pure (named **BeforeRender**; the name and signature are guesses), [15] AfterRender
  - `sRuntimeClass`: [5] pure **CreateInstance** (the name is a guess), [6] GetInfo, [7] Load, [8] GetData
  - `sGeometry`: [11] CreateDrawList, [12] UpdateDrawList
  - `cAnswer`: [1] Answer
  - `sInput`: 3 slots, no dtor
- Sizes: **high**. They come from Clone()'s malloc size, copy constructors, and sh3.exe EngAlloc sizes. Asserted sizes include sObject 0xB4, sCamera 0x1DC, sMaterial 0xA8, sGeometry 0xAC, sController 0x40, sKeyController 0x5C, sInput 0x80C, cEngAnswer 0x2250, Transform3D 0x34, sRefTarget 0x28.
- Field names: **medium** for the base chain (sAutoList, sRuntimeInstance, sRefTarget, sObject). Elsewhere the fields are mostly `_unk_0xNN` padding.
- Enum values: **unknown**. Only the type names are exact. Placeholder enumerators are named `<Enum>_0`.

**IMessageNet.h** (SIDNet, IBaseObject, IMessage, CMessage, IMessenger, IIDManager, TIDManager<T>, IObjectCreator, ISaveLoad, CMsgStream)
- Signatures: exact. vtables: exact for IMessage (27 slots), CMessage, IBaseObject, ISaveLoad and IObjectCreator.
  - OnSend/OnReceive order (11/12) comes from sh3.exe vtables.
  - IMessage [2] = `Serialize(CMsgStream*)`. The slot is proven; the name and the CMsgStream type are reconstructions.
  - IBaseObject [1] = `GetClassID()` returns a ushort; the name is a guess.
- CMessage layout: **exact**. Size 0x24; IBaseObject subobject at +0, IMessage at +4; fields recovered from the getters.
- **IMessenger** (17 + dtor) and **IIDManager** (24 + dtor) slot names are placeholders `vfNN`, with argument counts from the implementations' `ret N`. These slots are proven by matching:
  - `IMessenger::Post(IMessage*, int, int)`, slot 1
  - `IIDManager::ReleaseID(SIDNet)`, slot 0
  - `IIDManager::SetCrtWorld`, slot 5, and `IIDManager::GetLocalMachine`, slot 16; these come from `SetCrtWorldAsLocalMachine`
- **Gap:** an object-creator template lived in IMessageNet.h (EngAlloc at **line 285 = 0x11D**, `new T(false)`). Its vtable in sh3.exe (e.g. 0x526B68) has 6 slots:
  - [0] GetType returns a constant id
  - [1] GetName returns a string
  - [2] Create does `new(__FILE__,285) T(0)`
  - [3] is an empty `void()`
  - [4] dtor calls `IObjectCreator::UnRegister(id)`
  - [5] returns a pointer to a static

  The template is **not written yet**. Its line numbers must be reproduced when it is.

**SimData.h** (56 classes: CMission, CUnit, CUnitGroup, CWaypoint(List), CPlatform*, rosters, triggers, objectives, events, CSimData...)
- Generated from the export table: every exported member, with exact decoration.
- Inheritance comes from the `vftable{for X}` names plus the constructors. For example, CUnit derives from CMapPos (+0), CWaypointList (+0x20), CMissObjID (+0x38) and CMissEngineObj (+0x44).
- Virtual order follows the vtables, but confidence is **medium** because ICF hides Load/Save order in CTypeID.
- **Layouts are mostly missing.** Only these sizes are asserted:

  | Class | Size |
  |---|---|
  | CTypeID | 8 |
  | CEarthCoords | 0x20 |
  | CMapPos | 0x20 |
  | CWaypointList | 0x18 |
  | CMissObjID | 0xC |
  | CMissEngineObj | 8 |
  | CUnit | 0xC8 |

  Other classes have no data members declared, so their sizes are WRONG; do not use sizeof on them yet. Constructor maxima, if you need them: CMission ≥0x2844, CSimData ≥0xC4, CPlatform ≥0x6C, CUnitGroup ≥0x48, CWaypoint ≥0x34.
- `SimExternalData.h` (original name; it holds 6 inline functions in sh3.exe at 0x403e00-0x50d420) is **not written**.

**FileManager.h** (CIniFile, CStdFile, CCfgCrypt, CTextFile, CFolderManager, CIBigFileManager, CArchiveProto, CLocalProto, path/file functions)
- Signatures: exact.
- CIniFile: vtable has 21 slots (exact); layout is exact with size 0x12C; CCfgCrypt is at +0x118.
- CStdFile: size 0x518.
- CIBigFileManager has 4 pure slots. Slot 1 is `OpenBigFile(const char*, bool)` and slot 4 is `FileRead(const char*, int, int, char**)`; these are proven from sh3.exe usage. Slots 2 and 3 are placeholders.

**Utils.h** (WriteLog, languages, GameplaySettings, ITimeComprManager, IVariables, IObjectLibrary, IInit, IManagerInit, IEngLoader, utl::CString, utl helpers)
- Signatures: exact. Note that `GetLanguageStr` returns `char const *const`.
- utl::CString: vtable is exact, including the reversed order of the overloaded virtual `operator=`; size 0xC.
- **Interface slot names are placeholders.** These slots are proven by matched code:
  - `ITimeComprManager`: [3] GetComprName, [4] SetCompr, [6] vf06(int, float)
  - `IManagerInit`: [2] vf02
- **GameplaySettings**: size 0xA0, layout not recovered. sh3.exe reads its fields directly (55 call sites).

**DrawLib.h** (CDrawing, CDrawingLayer, CDrawingObject, CDrawingBitmap/Primitive/Text/Lines)
- Exact signatures; vtables exact (sAutoList + [5] GetObjectType/GetLayerType, [6] Render, [7] SetPosition, [8] SetColor).
- Sizes from ctors: 0x2C, 0x50, 0xC8, 0x38, 0x40, 0x1C, 0xC. Default ctor names as in the DLL ("Bitmap", ...).

**StateMachine.h** (SME::CGraphElem, CAction, CArgsParser, CActionRegister)
- CGraphElem has 4 slots and size 0xC. CArgsParser is 0xA4.
- CAction adds slot [4] `Execute(void*, char*)` (pure, 2 args, returns bool). The name and types are guesses.
- CAction has an inline `DeleteMe() { delete this; }`; every sh3.exe action vtable shares it.

**MissionEngine.h** (CMissionEngine): vtable is [0] Evolve and the dtor is non-virtual. Size 0x58. The vfptr is padded to 8 bytes because of the double at +0x48.

**movietex.h**: derives from sController; size 0x94 (EngAlloc in sh3.exe). Members named from movietex.act (re/archive/docs/movietex.md).

**TVector.h**: reconstructed from SimData's exported `TVector<void*>` bodies. Fields: m_grow +0, m_data +4, m_size +8, m_capacity +0xC. Defaults are grow 16 and capacity 64. Not yet byte-matched against sh3.exe instances.

## Verification
- `E:\SH3\re\archive\tools\check_imports.py` (no args) checks all DLLs and then runs the vtable tests. Run `check_imports.py Kernel.dll` for a single DLL, or `check_imports.py vtables` for the vtable tests only.
  - It compiles `E:\SH3\src\tests\headers\test_<dll>.cpp` with the original compiler.
  - It requires `__imp_X` for imports that sh3.exe reaches through `[__imp_X]`.
  - It requires plain `X` (and no `__imp_`) for imports that sh3.exe reaches only through thunk calls.
  - It flags any referenced C++ symbol that no engine DLL exports (a signature mismatch).
- `E:\SH3\src\tests\headers\gen_tests.py` regenerates test_<dll>.cpp from `sh3exe_imports.tsv`. It references every import with exactly-typed arguments: qualified calls, derived-class ctors, array members for `default constructor closure`s, and inline base ctors for imported vftables.
- `test_vtables.cpp` holds 26 virtual-call slot tests across Kernel, MessageNet and Utils. It also has 5 reconstructed sh3.exe functions that **match byte-for-byte**: 0x40a660, 0x40abd0, 0x402900, 0x401650 and 0x4d7620.
  - Two more scalar deleting destructors (0x40d5b0, 0x482e30) have the right calls and offsets. However, the original inlines the destructor into `??_G` and a standalone cl 13.10 /O2 compile does not. This is a toolchain or flags question (/GL?), not a header issue.

## Analysis data
`E:\SH3\re\analysis\<dll>\` contains:
- `exports.tsv`: rva, va, mangled and demangled names
- `vtables_all.txt`: every vtable found via ctor stores and exported vftables, delimited per table
- Ghidra headless export: `functions.jsonl`, `refs.tsv`, `decomp/*.c`

## Known gaps (priority order for sh3.exe work)
1. **SimData layouts:**
   - CMission, CUnitGroup, CWaypoint, CSimData and others have no fields declared.
   - CUnit has only its size.
   - SimExternalData.h has no contents.
2. **GameplaySettings fields** (Utils), and the **sInput / sCamera / sMaterial / sGeometry** fields that sh3.exe reads directly. These are mostly padding today.
3. **Interface method names:** IMessenger, IIDManager (TIDManager typed helpers), ITimeComprManager, IVariables, IObjectLibrary, IManagerInit, IInit, CIBigFileManager [2,3]. Their slot positions and argument counts are right; names, and return types other than int, are placeholders.
4. The IMessageNet.h object-creator template (line 285) is missing.
5. **Enumerator values:** the Kernel and SimData enums carry the right type names but their enumerator values are unknown.
6. The Kernel.dll and DLL-internal views (under `*_EXPORTS`) were not compiled against the DLL sources.

## Changes from sh3.exe's own code (SH3 project agent)
Kernel.h was corrected against the code of input.cpp and Main.cpp, which match byte for byte.
`check_imports.py` still reports 477/477.
- **`sInput`:**
  - Both arrays are `float`: `prevKeys[256]` at +0x004 and `keys[256]` at +0x404. sh3.exe copies one into the other with memcpy every frame and compares them with `fcomp`.
  - +0x804 and +0x808 are `mouseX` and `mouseY`.
  - The exported `sInput()` is no longer declared. sh3.exe imports no `??0sInput`, and its derived class (`CGameInput`, vtable 0x51da94) has only its own vptr store. With the implicit inline constructor, the base vptr store is dead and vanishes.
- **`sCamera`:** added `int viewportTop` at +0xC8 and `int viewportBottom` at +0xD0. The FPS overlay in `DoFrame` reads them.
- **Enum values:** `PixelFormat_RGB = 9` (`GetScreenPixels` returns 3 bytes per pixel; used by the screenshot code) and `DataType_UnsignedByte = 1`. The names are guesses.
- **`sRuntimeClass` slot 5 and `Message`:** WinMain calls `CreateInstance(NULL, 0, 0)` on the "Multiplayer.Master" class. On the result it calls `sVirtual::Message(0xab0220ba, 0, 0)` and treats the int result as an object pointer (slot 11 = shutdown). That object type is declared in `SH3/MPMaster.h`, not in Kernel.h.

## Mission project additions (silenthunter3/src/Mission, sh3.exe 0x4b26b0-0x4ca48f)

The Mission TUs include the engine headers through `Mission/MissionBase.h` (TVector.h via
`/I ../../../lib/include`, IMessageNet.h via `/I ../MessageNet/` so both `__FILE__` strings match).
Changes made to the shared headers (check_imports.py still 477/477 and 5/5):

- **IMessageNet.h**
  - New `MsgNet::TObjectCreator<T, ID>` (6-slot creator vtable: GetType, GetName, CreateObject, vf03, dtor, GetCreator). `CreateObject()` is on **line 285** (`new(__FILE__, __LINE__) T(false)`); IObjectCreator and ISaveLoad were moved above it, and the blank lines before the template keep that line. Do not insert lines above it.
  - `IObjectCreator()` is declared only under `MESSAGENET_EXPORTS`: sh3.exe never imports it, and its creators are statically initialised (vptr in .data).
  - `IBaseObject` slot 1 is `GetObjectType()` (it clashed with `sVirtual::GetClassID` in classes deriving from both).
  - `IIDManager`: slot 5 `SetCrtWorld(unsigned char)` (byte save/restore in sh3.exe 0x4b2e80; confirmed independently by the sh3commands agent: SubCmd.cpp pushes the full dword of a byte local), slot 19 `SIDNet RegisterObject(IBaseObject*)` (returned through a hidden pointer, `ret 8`), slot 21 `IBaseObject *FindObject(SIDNet)`.
  - `IMessenger` slot 2 is `CancelMessage(IMessage*)` (MisNet message destructors).
- **SimData.h**
  - Client view (`#ifndef SIMDATA_EXPORTS`) of `CTypeID` (`m_lTypeID`) and `CEarthCoords` (`m_dX`, `m_dZ`, `m_fY`) is inline: sh3.exe imports neither class and has its own vtables (0x5264d0/0x5264e4) and bodies. sh3.exe stores resolved targets of objectives/triggers in `CTypeID::m_lTypeID`.
  - Data layouts from sh3.exe accesses, with offset asserts: `CMission` (weather fields, start date, TVectors of groups/units/random groups/objectives/triggers/events/ordnance, size 0x2844), `CUnit` own fields from +0x4C, `CWaypointList` random-placement parameters (+0x04..+0x0C), `CMissEngineObj::m_bSpawned`, `CUnitGroup` (+0x24 units, +0x34 leader, +0x38 waypoints), `CSimData::m_roster` (+0x94; the class moved below CUnitsRoster), `CObjective`, `CTrigger`, `CEvent` fields.
- **MissionEngine.h:** `CMissionEngine::m_nDate` (+0x34), `m_nTime` (+0x38), `m_pfnUnitRemoved` (+0x54).
- **Utils.h:**
  - `ITimeComprManager` slot 7 is `SetTimeCompr(int, float)`.
  - From the MisConsole/SM_Mission work: inline IInit slots, `IManagerInit::Register(IInit*, unsigned, int)` and `IVariables::SetFloat`.
- **Known binding artefact:** Kernel.h's inline global `operator delete` is emitted out of line (`jmp [__imp_EngFree]`, 6 bytes). sh3match.py's greedy binder can bind it to another 6-byte `jmp [__imp_X]` stub. `re/archive/tools/mission_match.py` now penalises import-slot mismatches when binding.
- **Round 2 changes, from the menubase agent's findings; each checked against Kernel.dll:**
  - **`sRefTarget` +0x20 / +0x24.** The two names were swapped.
    - +0x24 is now `controllers`. `sRefTarget::Action` (0x10018cf0) walks the +0x24 chain and calls `Action` on each entry whose +0x3c flag is set. The copy constructor (0x10018920) clones the +0x24 entries with refcount++.
    - +0x20 is now `subObjects` (`sRuntimeInstance*`). It is cloned without refcount.
    - **Breaking:** the old name `references` is gone. `Mission/SM_Mission.cpp:108` uses `obj->references` and has to switch to `obj->controllers`.
  - **`sController` +0x3C** is now `running`. `Stop()` (0x10001b50) clears it, the constructor clears it, and `Action` tests it.
  - **`sKeyController` +0x4C/+0x50/+0x54** are now `keyCount`, `float *keyTimes` and `float *keyValues`, as used by the menus.
  - **`sCamera` +0xC4..+0xD0** are the viewport rectangle `viewportLeft/Top/Right/Bottom`.
    - Evidence: `ProjectToViewport` (0x100142f0) scales by `[0xcc]-[0xc4]` and `[0xd0]-[0xc8]`, so +0xD0 is the bottom edge, not the height.
    - The height is `viewportBottom - viewportTop`.
  - **`sTexture`** now declares fields: `refcount` +0x18, `subObjects` +0x20, `width`/`height` +0x28/+0x2C, `dataSize` +0x34, `type` +0x48, `data` +0x4C and `renderTarget` +0x50.
    - Kernel.dll confirms +0x48, +0x4C (`GetPixels` reads both, `Release` releases what +0x4C points to) and +0x50 (`Release` clears it). The other offsets come from how sh3.exe's menus use them.
    - The size is still unknown.
  - **`sTextureManager`** now declares `restoreCallback` at +0x14.
- **Kernel.h `sAutoList::Link`** now has an in-class `__declspec(noinline)` body (never emitted; only `__imp_` is referenced), like SIDNet/sVirtual/sAutoPointer: sh3.exe never register-caches `__imp_?Link@sAutoList` (codegen-recipes.md item 1). check_imports still 477/477, 5/5.
- **SimData.h client `CTypeID()` / `CEarthCoords()`** now zero their fields (`m_lTypeID`; `m_dX`, `m_dZ`, `m_fY`). Evidence: sh3.exe stores x/z/typeID/y before the vptr in every inline construction (MisNet 0x4c6760/0x4c6dd0 now match; MisFight 0x4c3eb0 and MisContacts 0x4b2cf0/0x4b3380 have the same pattern). The default ctor can now be emitted out of line (`??0CEarthCoords@@QAE@XZ`), which sh3match may bind to a stray annotation.
- **IMessageNet.h:** the SIDNet noinline bodies shifted `TObjectCreator::CreateObject` off line 285 (all 22 creators broke); padding restored and a same-line `typedef char CreateObject_must_be_on_line_285[(__LINE__ == 285) ? 1 : -1];` now fails the build if it moves again.
- **SimData.h `CUnit::m_nCrewRating` (+0x98)** (MissionGenerator 0x4bcd60 sets 4 for generated merchants); split from `_pad_0x7c`, offset asserted.
- **SimData/SimExternalData.h (new, original name)**: inline `char *StrDup(char const *)` with its EngAlloc on line 112, included by SimData.h as `#include "SimExternalData.h"` (relative, so `__FILE__` is the lowercased absolute `...\simdata\SimExternalData.h` as in sh3.exe). Verified: compiles byte-identical to 0x403e00 including the string; also inlined at 0x467dac, 0x467dfc, 0x4bd1d4, 0x4bd38c, 0x4bd67e, 0x4bf180, 0x50d594, 0x50d5ec. Other contents of the original header are unknown.

- SimData.h client-side `CEarthCoords`: removed the explicit `_pad_0x1c[4]` member (size stays 0x20 by double alignment). An explicit pad member is copied by the implicit `operator=`; sh3.exe copies only +0x04..+0x1b (0x4b84f0, contact samples).
- **SimData.h (MisUnitsConfig fill)**: CUnit `m_nExitDate`/`m_nExitTime` (+0xAC/+0xB0) and `m_fSpeed` (+0x7C); CRandomUnitGroup `m_instances` TVector (+0x64). Open question: CUnit +0x24..+0x2c are declared as floats, but 0x4b9f60 and 0x4bb150 read +0x2c as an int waypoint count (MisUnitsConfig works around it locally).
- **MissionEngine.h**: `m_nSeed` (+0x44).
- **SimData.h client CEarthCoords**: no explicit `_pad_0x1c` member (size stays 0x20): sh3.exe's generated operator= copies only +0x04..+0x1b (0x4b84f0).
- **CWaypointList / CUnit +0x24..+0x2c corrected**: CWaypointList now holds `TVector<CWaypoint*> m_waypoints` at +0x04 (CUnit+0x24; its size at CUnit+0x2c is read as the waypoint count by 0x4b9f60/0x4bb150: `count-1` = last index). The three floats previously declared there (radius/maxDepth/minDepth) belong to **CMapZone** (+0x24/+0x28/+0x2c, with centre m_dX/m_dZ/m_fY at +0x08..+0x18 and probably m_szName at +0x20): 0x4b9d00's argument comes from CMission::FindMapZoneByName (caller 0x4b54d0). Offset asserts added; check_imports 477/477, 5/5.
- **SimData.h client CEarthCoords**: declared `float AngleTo(CEarthCoords&)` (sh3.exe's own copy 0x4909c0, bearing in degrees) and `float FastDistanceTo(CEarthCoords&)` (0x4ab260), used by MisFight 0x4c2840. Not imported; check_imports still 477/477, 5/5.
- **SimData.h (FILL-2)**: CRandomUnitGroup `m_units` TVector<CRandomUnit*> at +0x54 (unit templates; sh3.exe 0x4b95f0); CUnit radio-report fields `m_nReportInterval` (+0x84, minutes, <0 = never), `m_nReportChance` (+0x88, percent), `m_dReportTimer` (+0x90, double seconds; sh3.exe 0x4c9550). Offset assert added; check_imports 477/477, 5/5.
- **SimData.h client CEarthCoords**: `double DistanceTo(CEarthCoords&)` (sh3.exe's own copy at 0x440c70, exact 3-D distance; used by MisFight 0x4c2ab0/0x4c4490). Note: in those two functions sh3.exe copies a CEarthCoords into a local without 8-aligning the frame and with a single vptr store, which the current client declaration does not reproduce (open question: packing/declaration of the client coords type).
- **SimData.h CUnit +0x70** is now `char *m_pszLoadout` (was padding): sh3.exe 0x4bee70 stores a StrDup of the aircraft loadout name there.

## SimData.dll phase additions (SIMDATA-B)
- **SimData.h layouts from the DLL's constructors** (both client and SIMDATA_EXPORTS views):
  `CCargoList::m_cargo` (TVector, +0x04), `CDefaultSideList::m_entries/m_dates` (TVectors,
  +0x04/+0x14), `CPlatformsLibrary::m_lists[5]` (TVectors, +0x04), `CUnitsRoster::m_countries`
  (TVector, +0x04), `CDisplayNames::m_szLanguage/m_aszNames[6]`, and **CSimData's real members**:
  `m_pIDManager` +0x04, `m_sides` +0x08, `m_cargo` +0x2C, `m_platforms` +0x40, `m_roster` +0x94,
  `m_names` +0xA8 (size 0xC4, asserted). The old `_pad_0x04` is gone; Mission's `SSimData` view
  (MisUnitsConfig.h) now reads the flotillas/nations through those members (no count changes).
- **IMessageNet.h: `friend class ::CSimData;` in IIDManager** (plus a global `class CSimData;`
  forward declaration; one padding line removed so `TObjectCreator::CreateObject` stays on line
  285). SimData.dll's CSimData ctor/dtor (0x10014350, 0x10014490) call the protected statics
  `I_CreateIDManager(0x8000, 0, 1)` / `I_ReleaseIDManager`. check_imports 477/477, 5/5.
- Mission `MisEvTrigObj.h`: removed the `m_n24` pads of CZoneObjective/CDestroyObjective now that
  `CObjective::m_nRenown` (+0x24) exists (MisEvTrigObj back to 63/72).

## SimData.dll phase additions (SIMDATA-A, 0x10001000-0x1000cfff)
- **Fields from the DLL's Load/Save/ctors** (ini key in the comments): CMapNote (`m_szTitle` +0x20,
  `m_szText` +0x24; now derives from CMapPos), CMapZone (CMapPos base; `m_szName`, `m_fRadius`,
  `m_fMaxDepth`, `m_fMinDepth` +0x20..+0x2C), CWaypoint `m_fRadius`/`m_pParent`, CMEditorParams,
  CTrigger (`m_szName` +0x14, `m_nType`, `m_bTriggered`) and all CTrig* subclasses (CTrigTime has
  two unsaved longs +0x24/+0x28), CObjective (`m_szName`, `m_nObj`, `m_nType`, `m_nState`,
  `m_nRenown`) and subclasses, CDefSideEntry, CLoadout. The CMapPos block moved directly below
  CEarthCoords.
- **CEvent is 0x40 bytes** (the DLL's vector deleting destructor steps by 0x40; size asserted).
  `m_triggerNames` is a `TVector<char *>` at +0x1C (was `m_ppTriggerNames`/`m_nTriggerNames`).
  The +0x40/+0x44 fields moved to the subclasses: CEventMessage (`m_pszTarget`, union
  `m_nFlags`/`m_b45` = `m_bRepeated`/`m_bCritical`), CEventUpdObj and CEventUpdInst
  (`m_pszTarget`, union `m_nCmd`/`m_nFlags`). Mission `MisEvTrigObj.cpp` casts `ev` to the
  subclass in DoUnitEntryEvent (UpdInst), DoMessageEvent (Message), DoObjectiveEvent (UpdObj)
  and uses `m_triggerNames` in UpdateEventTriggers (still 63/72).
- **CAirGroup**: +0x14 is `CAirSquadron *m_squadrons[10]` (SimData-internal class, defined in
  `SimData/Equipment.cpp`, forward-declared in SimData.h), +0x40 `float m_fMaxRadius`
  (was `m_aszSquadronClass[5]`/`m_anSquadronNo[5]`/`m_n40`). Matches Mission's `SAirGroupInfo`.
- **CDefaultSideList::m_dates is `TVector<long>`** (not void*): Load pushes dates inline.
- **SIMDATA_EXPORTS view of CTypeID**: the ctors and the destructor are defined inline in the
  class (every SimData TU inlines them; the out-of-line copies 0x10001770/0x10001780/0x10002940
  are COMDATs). The client view is unchanged.
- Verified after the changes: check_imports 477/477 and 5/5; all Mission and MissionEngine TUs,
  game/Env, game/Locations and Sensors compile with unchanged match counts (MisNet 259/260,
  MisUnitsConfig 53/59, MissionGenerator 12/19, MisEvTrigObj 63/72).

## SimData.dll phase additions (SIMDATA-A second pass: Mission, UnitNames, OrdnanceUnit)
- **CMission +0x0C..+0x275C and tail** (ctor 0x10006d10, Load 0x1000aa20, Save 0x1000ad90):
  `m_szTitle[0x40]` +0x0C, `m_szBriefing[10000]` +0x4C (replace `_pad_0x000c`); the old
  `char m_usedNames[0x18]` is now `CUsedNamesMap m_usedNames` +0x282C, `CUnitNamesMap
  m_destroyedNames` +0x2830 ("DestroyedUnit %d"), `CMEditorParams m_editorParams` +0x2834.
  Ini keys added as comments on the weather/date fields; `m_bWeather2784` (SeaType) is now
  `unsigned char` (stored as a byte, saved with movzx).  Offsets/size asserted.
- **sNameInfo** layout (+0x00..+0x18, size 0x1C asserted), **CUnitNamesMap::m_pMap**
  (`TNamesMap *`, = `std::multimap<long, sNameInfo *>` in the SIMDATA_EXPORTS view, `void` in the
  client view); sNameInfo/CUnitNamesMap/CUsedNamesMap moved above CMission.  StdAfx.h (SimData
  only) includes `<map>` after Kernel.h.
- **COrdnanceUnit** fields +0x4C..+0x74 (Heading .. In3D; size 0x78 asserted).
- **CEventUpdObj is defined before CEventUpdInst** (??_E emission order).
- Mission views adjusted for the CUsedNamesMap member: MisFight.cpp (1 line), MissionGenerator.cpp
  (3), MisUnitsConfig.cpp (2) now use `m->m_usedNames.` / `&m->m_usedNames` /
  `m->m_destroyedNames.` instead of casts of the char array (same code).
- Verified after the changes: check_imports 477/477, 26/26, 5/5; MisUnitsConfig 53/59, MisNet
  259/260, MissionGenerator 12/19, MisEvTrigObj 63/72, MisFight 91/109, MissionEngine 20/21
  (GetInGameTime, unchanged).

## Game library header fixes (game agent, scene/ConfigureMan/GameInfoSensor/Terrain)

Checked with an A/B run of sh3match over every sh3.exe TU in two snapshots of the same tree
(original vs patched headers): no TU lost a match; gains: gameinfo 0x4e4460 (`~CGameInfo`),
scene 0x4d7760 (`CSceneLoader` ??_G), PageVideosettings 0x471cd0. check_imports 477/477, 26/26, 5/5.

- **IMessageNet.h `SIDNet::IsNil` / `SetNil`**: in-class `__declspec(noinline)` bodies (client view).
  scan_impsym.py: IsNil never register-cached (52 calling functions), SetNil likewise (9).
  Replaces the `#define IsNil() ... __asm` workaround that game/gameinfo_decls.h had.
  The SIDNet blocks now test `MESSAGENET_EXPORTS` (the header's real export macro; they tested
  the never-defined `MSGNET_EXPORTS`). 14 padding blank lines removed so
  `TObjectCreator::CreateObject` stays on line 285.
- **IMessageNet.h `ISaveLoad::~ISaveLoad`**: inline empty body **only when
  `MSGNET_INLINE_ISAVELOAD_DTOR` is defined** (game/build.json defines it). ~CGameInfo (0x4e4460,
  game library) restores the imported ISaveLoad vftable with no call, but the exe's own objects
  call `[__imp_??1ISaveLoad]` even where ISaveLoad is a direct base and the dtor is explicit
  (0x40d5b0, 0x40a750, 0x412e00, 0x4b2800, 0x4baa50, 0x510fa0): with the inline body
  everywhere those 6 regress and check_imports loses `__imp_??1ISaveLoad`. Most likely the game
  library was built against a different revision of the header.
- **Kernel.h `sAutoList::~sAutoList`**: in-class `__declspec(noinline) virtual` (client view).
  Never register-cached (15 functions; e.g. the 600-element loop in ~CGameInfo calls the IAT slot
  each iteration).
- **Kernel.h `cEngAnswer`**: the client view declares **no** destructor. sh3.exe imports no
  ??1cEngAnswer; the scene loader's ??_G (0x4d7760) calls `[__imp_??1cAnswer]` directly with no
  cEngAnswer vptr store in between, which only the implicit (compiler-generated) dtor gives (an
  inline empty user dtor stores the imported vftable before the call). DLL view unchanged.
- **Kernel.h `sMaterial(uint,uint,float,float,float,uint,sTexture*,sRuntimeInstance**)`**:
  in-class `__declspec(noinline)` ctor (client view). scan_impsym.py: never cached, called twice
  uncached in 0x4a8400, 0x4d90f0 and 0x5037f0.
  (Side note: Env.cpp 0x50b2b0 `CTerrainTypes` ctor has a 2-instruction scheduling tie that flips
  with almost any change to the set of inline functions in the included headers, even an unused
  dummy member; it matches with the final set of changes.)
- **Kernel.h `sTexture`** now derives from `sRefTarget` (refcount/name/subObjects inherited at
  the same offsets). Kernel's ctor 0x10019610 (from sTextureManager::AddTexture, malloc(0x54))
  runs sRuntimeInstance's ctor, zeroes sRefTarget's +0x18..+0x24 and stores its own vptr;
  sh3.exe releases textures with slot 10 DeleteMe (Terrain 0x509040/0x5090d0/0x509770, scene
  0x4d6cc0). New: `pixels` +0x3C (ctor argument 2; the water object memsets it with 0x4000 bytes
  and EngFrees it), `_unk_0x38`, `used`; size asserted 0x54.
- **Kernel.h `sGeometry`**: `faceIndices` +0x40 (int[3] per face, ComputeNormals 0x1000d2d0),
  `faceFlags` +0x58 (byte per face), `specularColors` +0x68, `bboxMin`/`bboxMax` +0x70/+0x7C,
  `center` +0x88, `radius` +0x94 (ComputeBoundingBox 0x1000d110). Offsets asserted.
- **Kernel.h `sCamera`**: `zFar` +0xD4, `zNear` +0xE0 (SetParameters 0x1000f7d0 / SetZRange
  0x100141f0: q = far/(far-near)), `_unk_0xd8/_unk_0xdc/_unk_0xe4` (SetParameters arguments
  9/10/7), `worldObject` +0x108 (SetWorld 0x1000fdd0). Offsets asserted.
- **Kernel.h `sMaterial`**: `color` +0x28, `colorVec[3]` +0x2C, `alpha` +0x38 ((colour&0xff)/255),
  bools `_unk_0xa4.._unk_0xa7` (+0xA5/+0xA7 = flag bits 1/6) (ctor 0x1000f1c0).
- **Kernel.h `sVertexProgram`**: `code` +0x28, `codeSize` +0x2C, `shader` +0x30, `errorText`
  +0x34 (Load 0x10016c60 stores the assembler error text, Enable activates only if it is 0),
  `loaded` +0x39 (was `int _unk_0x28[4]`).
- Not done: `sMaterial::SetGlobalPixelShader` (thin evidence).
- **SimData.h layouts, upper half (SIMDATA-B, from the DLL's ctors/Load/Save):** CPlatform (+0x08..+0x68:
  class name, type, cfg path, speeds/sizes, `TVector<CEquipment*>` +0x34, loadouts `TVector<void*>` +0x44,
  `TVector<CSensorCfg*>` +0x54, texture count +0x64, name hash +0x68), CSea/CLand `m_airGroups` (+0x6C,
  `TVector<void*>`), CSubmarine (+0x6C..+0xB4), CAir (+0x6C..+0x74); CPlatformsLibrary's `m_lists[5]`
  became five named TVector members `m_sea/m_submarines/m_air/m_land/m_ordnance` (unrolled ctor/dtor);
  CRandomUnit (size 0x38), CRandomUnitGroup +0x4C/+0x50/+0x74/+0x78/+0x98/+0x9C (size 0xB8 asserted);
  CName, CClassRoster (0x38), CCountry (`TVector<void*> m_rosters[5]`, 0x60); CDisplayNames'
  `char *m_aszNames[6]` became `CIniFile *m_apNames[5]` + `CIniFile *m_pClassNames` (SimData.cpp
  updated, still 23/28). Minimal fields of SIMDATA-A's classes used by these TUs: CEquipment,
  CSensorCfg, CAirGroup (full, 0x44), COrdnanceUnit +0x38..+0x48.
- **SimData.h (SIMDATA_EXPORTS view): CEarthCoords() / CEarthCoords(CEarthCoords *) / ~CEarthCoords and
  CMapPos() / CMapPos(CMapPos *) / ~CMapPos are inline** (like CTypeID): every DLL TU inlines them
  (CRandomUnitGroup/Inst ctors and dtors). MissionObjects.cpp's out-of-line definitions became comment
  annotations (MissionObjects.cpp still compiles; 182/189). The client view is unchanged.
- **SimExternalData.h:** inline unit-type helpers `IsSubmarineType/IsSurfaceType/IsLandType/IsAirType/
  IsOrdnanceType/IsRangeEndType`, `GetTypeCategory` and `HashName` (h = h*33 + c), on lines 21-56 (StrDup
  stays on line 112). The DLL emits IsAirType/IsRangeEndType/GetTypeCategory out of line (0x1000d5e0..)
  and IsOrdnanceType at 0x100065f0 (Mission.cpp); they are written `if (...) return true; return false;`.
  pb34: IsSubmarineType/IsSurfaceType/IsLandType/IsAirType/IsOrdnanceType are inline only under SIMDATA_EXPORTS;
  sh3.exe TUs see declarations (PageMuseum.cpp's out-of-line copies; a same-named inline COMDAT is LNK2005).
- check_imports 477/477, 5/5; Mission spot checks unchanged (MisUnitsConfig 53/59, MisNet 259/260,
  MissionGenerator 12/19, MisEvTrigObj 63/72).
- **SimData.h: CMissEngineObj() / ~CMissEngineObj() inline in the SIMDATA_EXPORTS view** (CUnit/CUnitGroup/
  CRandomUnitGroup ctors/dtors inline them; RandomUnits.cpp keeps annotation-only entries for the
  out-of-line copies 0x10010360/0x10010380). **CUnit** pads replaced by fields (m_n68 CargoInt, m_nDelayMin
  +0x80, m_bDockedShip +0xB5, m_nc4), **CUnitGroup** (size 0x44): m_nCategory +0x1C, m_szName +0x20,
  `union { m_pszLeaderName; m_pWaypoints; }` +0x38 (keeps MisUnitsConfig compiling), m_fRandomRadius +0x3C,
  m_bDeleteAtLastWP +0x40, m_bEvolve +0x41; **CUnitNamesList** `TVector<sNameInfo *> m_names` +0x08 (size 0x18).

## SimData.dll phase additions (StdAfx: compiler-generated members, 2026-10-27)
Layouts checked against the DLL's implicit copy ctors/operator= (StdAfx 0x10014660-0x1001766f,
63/119 -> 124/128; no other SimData TU changed; check_imports 477/477, 5/5; Mission spot checks and
MissionEngine unchanged; SimData unit tests 0 failures).
- **Pads removed** (the copies do not copy them): `CMissEngineObj::_pad_0x05`, `CTrigger::_pad_0x1d`,
  `CEvent::_pad_0x2e`, `CRandomUnitGroup::_pad_0xa1`; **CUnit::m_nc4 removed** (+0xC4 is alignment:
  the copies stop at +0xC0, ??_ECUnit steps by 0xC8; sizeof still 0xC8).
- **Unions only in the client view**: CEventMessage (`m_bRepeated`/`m_bCritical` plain in the DLL view;
  sh3.exe keeps `m_nFlags`/`m_b45`), CEventUpdObj/CEventUpdInst (`long m_nCmd` plain; client keeps the
  `m_nFlags` union), CUnitGroup +0x38 (`char *m_pszLeaderName` plain; client keeps `m_pWaypoints`).
  The offset assert now names `m_pszLeaderName`.
- **Exported inline members** in the SIMDATA_EXPORTS view: CEarthCoords::OffsetWithKM (km * 1000.0, then
  NormalizeCoords), FastDistanceTo (float sum of squares, `(bits >> 1) + 0x1fbc4b00` square root),
  AngleTo, VertAngleTo (`atan2((double)dy, sqrt((double)(dx*dx + dz*dz)))`); the ctors
  CTrigReach/CTrigTime/CTrigObjective/CTrigUnitDestroyed/CTrigClassDestroyed/CTrigTonnage(name, ...)
  and CEventMessage/CEventUpdObj/CEventUpdInst(name, ...) (StrDup + stores; store order as in the
  DLL: CTrigTime `m_nTime, m_n28, m_n24`, CTrigTonnage `m_nTonnage, m_nCurTonnage, m_nTonnageType`).
  Client declarations unchanged.
- **Default arguments**: `CTrigger(char * = 0, ETrigger = 1)` and `CEvent(char * = 0, EEvent = 0)`
  (the DLL exports `??_FCTrigger`/`??_FCEvent`, which push exactly these).
- **Trigger subclasses reordered** to ETrigger order (Reach, Time, Objective, UnitDestroyed,
  ClassDestroyed, Tonnage): implicit members are emitted in definition order, and sh3match binds the
  byte-identical CTrigTime/CTrigClassDestroyed copy ctors by that order.
- **`template class __declspec(dllexport) TVector<void *>;`** is now at the end of SimData.h
  (SIMDATA_EXPORTS only) instead of MissionObjects.cpp line 9 (now a comment; line numbers unchanged).
- Not changed: TVector.h. Its operator= is the remaining StdAfx residue (see SimData/TU_MAP.md).

## FileManager.dll phase additions (FM-B, 0x10005000-0x100080ab)
FileManager.h (decorated names unchanged; check_imports 477/477, 5/5):
- CStdFile: fields named (m_nBlocks +0x404, m_nPos +0x408, m_bOpen +0x40C, m_nMode +0x410,
  m_bExtBuffer +0x414, m_szName +0x415); the explicit padding members were removed (the implicit
  copy ctor/operator= copy exactly the named fields). `IsOpen()` is in-class inline in the DLL view
  only (FILEMANAGER_EXPORTS), out of line for clients. Offset asserts added.
- SArchiveFile {szName[0x20], nOffset, nSize, nId} (0x2c) and SArchive {szName[0x100], nFiles,
  pFiles, pData} (0x10c), size asserts.
- CArchiveProto::m_tmpBuff / m_aArchives are arrays (`char[0x7d00]`, `SArchive[0x10]`); MSVC
  decorates static array members like pointers, so ?m_tmpBuff@CArchiveProto@@1PADA and
  ?m_aArchives@CArchiveProto@@1PAUSArchive@@A are unchanged.
- CIniFile: the temporary `#define m_nSections m_pLastEntry` (FM-A) removed; IniFile_hi.cpp uses
  m_pLastEntry. New DLL-internal header FileManager/IniFileData.h (strEntry, strSection,
  TIniSectionMap = std::multimap<int, strSection *>, IniHash, CIniFileRef).

## FileManager.dll phase additions (FM-A, 0x10001000-0x10004fff; shared FileManager.h scheme)
FileManager.h (decorated names unchanged; check_imports 477/477, 5/5):
- DLL view only: a TU sees a class only if it defines `FM_USE_<X>` before the include
  (STRUCTS, CFGCRYPT, INIFILE (+CFGCRYPT), STDFILE (+STRUCTS), TEXTFILE, FOLDERMANAGER,
  BIGFILEMANAGER, ARCHIVE, LOCALPROTO). Clients see everything. Reason: every TU that sees a
  dllexport class emits its implicit copy ctor/operator=, and in the original DLL they are spread
  over the objects (FileManager/TU_MAP.md).
- SFindItem {szName[0x20]}, SGetFileInfo {szRoot[0x100], szPath[0x100], nType}, SFileBlock
  defined; `FM_STRUCT_API` makes them dllexport in the DLL view only (their operator= is exported;
  clients keep plain structs). ENUMITEM values named (FILES 0, FOLDERS 1).
- IsPathSep/RoundPow2Up: exported inline bodies in the DLL view (emitted in BigFile.obj, inlined
  in fmutil.cpp); plain dllimport declarations for clients.
- CCfgCrypt: `_pad_0x11` removed; m_acV1..m_acXS are `static unsigned char const m_acXX[]` arrays
  (MSVC decorates them `1QBEB` exactly like the former `*const` pointers); SetLastChar and
  GetB1/2/3 in-class inline in the DLL view.
- CIniFile: m_szFileName is `char[0xff]` (the implicit copy ctor copies 255 bytes), `_pad_0x116`
  removed, +0x10C is `strEntry *m_pLastEntry` (FindSectionEntry's cache; was m_nSections).
- CTextFile: full layout (m_apWords[0x28], m_acType[0x100], m_szLine[0x100], m_pFile,
  m_nLinePos, m_nWords; 0x2b0); in the DLL view the small members are in-class inline in emission
  order (Callback, ~CTextFile, GetWordNo, GetWordsNo, IsWordNo, Seek, GetIntNo, GetFloatNo,
  GetBoolNo); the DLL view includes stdio/stdlib/string for them.
- CFolderManager: layout (SFolderMap m_aMaps[0x80] {szName, nType, szArchive, szRoot} 0x304 each,
  m_nMaps +0x18204; 0x18208); IsMapListValidIndex in-class inline in the DLL view.
- CIBigFileManager: slots named [1] `void OpenBigFile(char const *, bool useDir)` (returns nothing:
  eax is not set), [2] `bool FileExists(char const *)`, [3] `long GetFileSize(char const *)`,
  [4] `int FileRead(...)`; in-class inline dtor/ctor in the DLL view. The implementation
  (CBigFileManager) is internal to BigFile.cpp and created by a static initializer.

## Game library pass 4 (Env/Locations agent, 2026-10-28)
Measured with sh3match over every TU (181) before/after and the relink tests; check_imports 477/477, 26/26, 5/5.
- **Kernel.h `Transform3D(bool)`**: client view is an in-class `__declspec(noinline)` body
  (`flag = false; if (init) Init(true, true);`, = Kernel 0x100010b0; its `default constructor closure`
  0x10001110 is the same body with init=false). scan_impsym.py: `??0Transform3D@@QAE@_N@Z` is never
  register-cached (0 caching functions; 0x5022c0 calls `[__imp_]` twice). DLL view unchanged.
  (The SimData agent then excluded it under `KERNEL_NO_CLIENT_INLINE_BODIES` for SimData's PCH.)
- **Kernel.h `sPoint`** is defined in Kernel.h (after Quat, size asserted 0x3C, `KERNEL_SPOINT_DEFINED`
  kept for old guards). Removed the copies in DrawLib/DrawingObjects.h (it gets Kernel.h through
  DrawingBase.h) and the private ones in game/ConfigureMan.cpp, SunHalo.cpp, WaterObject.cpp
  (replaced by comment lines, so line numbers stay). No count change in those TUs or DrawLib.
- **Kernel.h `~sSectorAlignedBox`**: declared only under `KERNEL_EXPORTS`. The client view has the
  implicit dtor. Evidence: sh3.exe imports no `??1sSectorAlignedBox`. CSceneSector's ??_G (0x4dab80,
  vtable 0x52dde8 with sSectorAlignedBox's InSector/IsKindOf thunks) calls `[__imp_??1sSector]` with no
  vptr store. Measured variants: a declared dtor, including an in-class `__declspec(noinline)` body,
  gives `call [__imp_??1sSectorAlignedBox]`. An inline `{}` body adds `mov [esi],[__imp_??_7sSectorAlignedBox]`.
  Only the implicit dtor reproduces it byte for byte. scene 37 -> 38/47. No other image or TU uses the class.
- **Utils.h (UtilsMisc.h) `IEngLoader`**: declares its two pure virtuals `bool Load(char *)` [0] and
  `void LoadQuiet(char *)` [1]. These are the declarations the Utils.dll reconstruction uses
  (MergeDatFiles in Language.cpp calls slot 1; its IEngLoaderCallbacks view is gone since the header cleanup) and the layout of sh3.exe's
  CSceneEngLoader (vtable 0x52d7dc, vptr at +0, one vptr store in 0x4daba0). Utils.dll neither defines
  nor exports them, so no `UTILS_EXPORTS` split is needed. Utils TUs and relink are unchanged. scene.cpp
  dropped its `(IEngLoader *)(void *)` workaround.

## Game library pass 5 (gameinfo/scene agent, 2026-10-28)
- **Kernel.h `~sSectorAlignedBox` phantom (sh3exe-link.md "Phantom candidates"): not reproducible; Kernel.h
  unchanged.** Goal was a scene.obj that references `__imp_??1sSectorAlignedBox@@UAE@XZ` from a COMDAT that
  /OPT:REF drops while ??_GCSceneSector (0x4dab80) still matches. Micro TU with the real Kernel.h client view
  (`/O2 /Ob1 /MD`, scratch `ph/t1.cpp`), checking every section's relocations:
  * The implicit dtor of the dllimport class is itself an imported inline: wherever cl does *not* inline it,
    the call goes to `__imp_??1sSectorAlignedBox`. So the reference needs a non-inlined use.
  * Inlined everywhere (no reference; ??_G still `call [__imp_??1sSector]`): a local `sSectorAlignedBox`, a
    qualified `b->sSectorAlignedBox::~sSectorAlignedBox()` (directly or from an inline helper), a local
    CSceneSector, `new D[3]`/`delete[]` of a derived class (??_E, vector iterators, out-of-line ??1D and
    ??1CSceneSector COMDATs all inline it), an out-of-line `~D()` of another class derived from
    sSectorAlignedBox, a class with an sSectorAlignedBox member (ctor + dtor), functions containing `__asm`.
  * Only `#pragma inline_depth(0)` or `#pragma optimize("", off)` around a function that destroys an
    sSectorAlignedBox produce the reference (??_G unchanged). Neither is plausible original source.
  * Any declared dtor in the client view (out of line, `noinline` body, inline `{}` body) changes ??_G (pass 4).
  Conclusion: the phantom name came from an earlier reconstruction (declared dtor); the relink signal only says
  "a late Kernel import referenced by A's first object". Some other Kernel inline or import used only by a
  discarded COMDAT of the original scene.obj is the more likely source.

## BezierWaypoint.act (2026-10-28; first property.dll client)
- **property.h client view.** Under `#ifndef PROPERTY_EXPORTS` every member that is inline for the
  DLL's own compile is a plain declaration (the constructors of CRuntimeProps, CGroupProp, CArrayProp,
  CAllocListProp, CListProp, CCopyProp, CAllocCopyProp, CStrProp, CAllocStrProp; CProperty::GetAddr/
  LoadValue/StoreValue; CArrayProp::Find/GetElemAddr; CAllocListProp::GetAddr/GetElemAddr/GetCountAddr;
  CCopyProp::LoadValue/StoreValue), and every class declares its exported virtual destructor.
  Evidence (BezierWaypoint.act, re/archive/docs/bezierwaypoint.md): `new CCopyProp(...)` calls
  `[__imp_??0CCopyProp...]` and then stores a locally emitted vftable whose slots are the import thunks
  of GetAddr/LoadValue/Find/..., and whose ??_G calls `[__imp_??1CCopyProp]`. The PROPERTY_EXPORTS view
  is unchanged (property.dll: 84/86, relink residue unchanged).
- **Kernel.dll exports `operator new(unsigned int, char const *, int)` (and `new[]`).** Its clients
  never import it: they inline it, and never emit it as a COMDAT. BezierWaypoint.h reproduces that with
  a `KERNEL_API inline` definition (the plugin builds with KERNEL_DEFER_OPERATORS). With a plain
  `inline` definition the COMDAT is compiled at its definition and EngAlloc becomes the object's first
  Kernel external, which changes the IAT order. Kernel.h/EngOperators.h are not changed (sh3.exe's
  TUs depend on the current form); this is a candidate for the engine header (verify against sh3.exe
  before adopting).
- Kernel.h unchanged; check_imports 477/477, 5/5.

## movietex.act (2026-10-28; re/archive/docs/movietex.md)
- **Kernel.h:** `sController::operator=(const sController&)` declared (exported by Kernel.dll as an
  implicit member; movietex's implicit `operator=` calls `[__imp_??4sController]`).
- **Kernel.h:** client `sTexture::SetData` is a `__declspec(noinline)` in-class body (codegen-recipes
  item 1): movietex's Action calls `[__imp_?SetData@sTexture]` four times without caching it while it
  caches two binkw32 imports. sh3.exe's user (menubase RestoreMenuTexture 0x4cb160) still MATCHes.
- **property.h (client view):** CCopyProp and CAllocStrProp constructors are `__declspec(noinline)`
  in-class bodies (movietex and BezierWaypoint call `[__imp_??0CCopyProp]` up to 8 times uncached;
  the inline bodies also put movietex's ??_GCCopyProp/??_GCAllocStrProp where the original has them).
  PROPERTY_EXPORTS view unchanged.
- **movietex.h:** member names; inline Clone/CreateInstance on the original lines; the DLL-only
  runtime classes and CAnimatedTexture under MOVIETEX_EXPORTS. sh3.exe layout unchanged.
- check_imports 477/477, 5/5.

## Kernel.h `sMaterial::SetGlobalPixelShader` (2026-10-28)
- Client view: static in-class `__declspec(noinline)` body `{ PSMode = m; pGlobalPixelShader = ps; }`
  (= Kernel.dll 0x10002110), guarded like Transform3D by `!KERNEL_EXPORTS && !KERNEL_NO_CLIENT_INLINE_BODIES`
  (codegen-recipes item 1). DLL view unchanged. scan_impsym.py: sh3.exe never register-caches
  `?SetGlobalPixelShader@sMaterial@@...`; our out-of-line declaration made WaterObject RenderReflection
  0x502180 cache it (`mov reg,[__imp_]` / `call reg`). Now WaterObject 21 -> 22/26.
- Measured with sh3match over all 190 TUs before/after (A/B on the same sources): only WaterObject changes.
  Env 10/11 (0x50b2b0 still MATCH), scene 41/47 (CreateUnitObject 0x4db4e0 MATCH), SunHalo 9/12,
  Terrain 32/38 unchanged. check_imports 477/477, 26/26, 5/5; relink tests unchanged
  (test_iat_model fails with and without the change).
- **Line-count sensitivity:** the same body preceded by 3 comment lines flips a 2-instruction scheduling tie
  in gameinfo.cpp `CGameInfo::QueueMessage` 0x4ef9e0 (`mov edi,[esp+20]` / `mov edx,[esp+28]` swapped,
  134 -> 133). The comment-free form (5 added lines, explanation as an end-of-line comment) keeps it MATCH.
  So the tie depends on Kernel.h line numbers, not only on the set of inline functions; recheck
  gameinfo 0x4ef9e0 (and Env 0x50b2b0) after any edit to Kernel.h that adds or removes lines.

## anim.act (2026-10-28; re/archive/docs/anim.md)
- **property.h (client view):** the CListProp constructor is a `__declspec(noinline)` in-class body
  (like CCopyProp/CAllocStrProp). The client's `??_GCListProp` then gets its IL with the class, ahead of
  `??_GCCopyProp`, which is anim.act's end-phase order (ExtAnim.cpp: ??_G CListProp, CCopyProp,
  CAllocStrProp). header_guard (own state file): no regression; anim 4936 -> 3956,
  BezierWaypoint.act 866 -> 857 (its residue item 1 is this order). PROPERTY_EXPORTS view unchanged.

## Kernel `operator new(size, file, line)` as `KERNEL_API inline` (2026-10-28, adopted)
- **EngOperators.h** (the client operator set Kernel.h includes when neither KERNEL_EXPORTS nor
  KERNEL_DEFER_OPERATORS is defined): `operator new(size, file, line)` is now `KERNEL_API inline`
  (a dllimport inline: Kernel.dll exports it, clients only inline it, no local COMDAT). This is the form
  BezierWaypoint.h, CameraManager.h and anim.h already use locally.
- Evidence: header_guard before/after (own state file): **no regression**; MissionEngine.dll 137 -> 136
  bytes; every relink test status unchanged; check_imports 477/477, vtables 26/26 (status OK);
  menucontrols 154, Game 322, gameinfo 134, Env 10, scene 41 unchanged; sh3match MisContacts.cpp 55/69
  and PlatformsInfo.cpp 2/4 unchanged.
- Not changed: the KERNEL_DEFER_OPERATORS clients keep their own definitions (movietex: plain inline
  defined late, because `KERNEL_API inline` there lowers .reloc VirtualSize by 4 and moves ICF
  survivors, movietex.md; DrawLib, property.cpp, SH3 Main.cpp: plain inline, relinks exact/unchanged).

## CameraManager.act / EventCamera.act (2026-10-28; re/archive/docs/cameramanager.md, eventcamera.md)
- **Utils/TRuntime.h rewritten** (note for the Utils owner): the real template is
  `TRuntime<class T, int CLASSID, class BASE, class RTBASE>` with members m_pOwner (+0x40) and a
  bool (+0x44), GetClassID/IsKindOf/Clone (EngAlloc line 28)/GetRuntimeClass, the nested
  `RuntimeClass : RTBASE` (GetClassID, CreateInstance at line 38; constructor specialised per
  instance) and `static __declspec(dllexport) RuntimeClass rtClass` (defined per instance in the
  plugin TU); plus IConfigurator, CConfiguratorSweep and TConfiguratorCtl. It overrides Clone and
  GetRuntimeClass, which Utils.dll's discarded RuntimeCtl.obj must not do, so **Utils/RuntimeCtl.cpp
  no longer includes TRuntime.h**: it carries the former minimal 3-parameter template locally as
  `TRuntimeCtl` (same code, same COMDATs; only symbol names differ). Utils.dll relink byte-identical
  to before (md5 checked), test_relink_utils passes.
- **Kernel.h (client view):** `sRefTarget::operator=(const sRefTarget &)` declared (exported, implicit
  in Kernel; CameraManager's implicit operator= calls [__imp_??4sRefTarget]). The inline
  `sAutoPointer(sAutoPointer &)` I first added as default client body regressed SimData/Utils; the
  header owner made it opt-in (`KERNEL_INLINE_AUTOPOINTER_COPY`, set in camera/build.json).
- **Kernel.h:** opt-in `KERNEL_PLAIN_SMATERIAL_CTOR` (camera/build.json): the client sMaterial
  constructor as a plain declaration instead of the noinline in-class body; with the body the
  client's local `??_GsMaterial` is compiled in the end phase instead of right after its first user.
  Default unchanged (sh3.exe never caches it).
- **property.h (client view):** opt-in `PROPERTY_NOINLINE_CSTRPROP_CTOR` (EventCamera/build.json): the
  CStrProp constructor as an in-class noinline body (like CCopyProp's) instead of a plain
  declaration; the client's local `??_GCStrProp` then gets its IL right after its first user
  (EventCamera.act: right after ??_GCCopyProp, before EventPropsClass::GetClassID). Default unchanged.
  header_guard 2026-10-28: no regression from it (the only REGRESSION line, layout kernel, came from
  concurrent Kernel.h/Object.cpp/kernel layout edits; Kernel does not include property.h);
  check_imports 477/477, 5/5. re/archive/docs/eventcamera.md.
- sRenderController slot 14 is called `Render` (CCameraManager::Render export); Kernel.h keeps
  `BeforeRender`, CameraManager.h renames it locally with a #define around the include.
- header_guard after these edits: see the final report of that session (no regression apart from a
  transient test_relink_utils FAIL that passed when rerun alone); check_imports 477/477, 26/26.

## sh3match cross-TU ownership (SimData adjustor thunks; 2026-10-28)

sh3match's cross-TU rules (re/archive/tools/sh3match.py): `foreign_owners` = symbols another TU of the same
image MATCHes at an address it annotates; such a symbol is bound here only exactly (similarity 1.0)
or at the owner's address, and a reference to it resolves to the owner's address. `foreign_twins` =
compiled functions identical (relocations aside) to the original at another TU's annotated address;
they too bind only exactly. `implied_addresses` = addresses that exact bindings' relocations encode.
Tie-break among exact candidates (`resolve_ties`, changed 2026-10-28): reloc consistency against the
CURRENT bindings, recomputed with each pass's bindings until they stop changing (max 8 rounds); then,
among candidates still tied, one whose external copy another TU owns at a different address ranks
last; then line distance, then object order. (Before: one reloc pass against the FIRST-pass
bindings, no ownership rule.) The two DIFFs below were caused by the old rule and are fixed:
- RandomUnits.cpp 0x10010960/70 (CRandomUnitGroup's -0x38/-0x44 adjustors, `jmp 0x100108c0`): every
  `sub ecx,0x38; jmp` W-thunk was an exact candidate and the right one got no reloc credit because
  `??_ECRandomUnitGroup@@UAEPAXI@Z` was bound to 0x100108c0 only by the reloc pass, so object order
  picked `??_ECUnit@@WDI/WEE` (owned by StdAfx, 0x10015640). Now the second round credits
  `??_ECRandomUnitGroup@@WDI/WEE`: MATCH (also 0x10010940 -> `??_ECRandomUnitGroup@@WCA`, was
  `?Load@COrdnanceUnit@@WCA`, a CONFLICT with OrdnanceUnit). RandomUnits 41 -> 43/45.
- StdAfx.cpp 0x100156f0 / 0x10017110: StdAfx's compiled `??_ECAirGroup@@UAEPAXI@Z` is byte- and
  reloc-identical to `??_ECUnitGroup` (both call ~CUnitGroup 0x10018320) and took 0x100156f0 by object
  order; the real one is Equipment's 0x100060f0. The ownership rule now gives 0x100156f0 to
  `??_ECUnitGroup@@UAEPAXI@Z`, and the next round credits `??_ECUnitGroup@@W7AEPAXI@Z` at 0x10017110
  (was `??_ECTrigClassDestroyed@@W7`, DIFF): MATCH. Once OrdnanceUnit's reports no longer compete,
  0x10017040/50 bind `?Load/?Save@CUnit@@WCA` (were `?Load/?Save@COrdnanceUnit@@WCA`, CONFLICTs with
  OrdnanceUnit 0x1000d490/0x1000d0f0). StdAfx 123 -> 124/128.
- The ownership rule must not outrank reloc consistency: when two TUs claim one symbol (a CONFLICT),
  each would demote its own reloc-consistent binding (tried first: OrdnanceUnit 0x1000d0f0 flipped to
  `?Load@CUnit@@WCA` and made a new CONFLICT).
- Before/after (every annotated TU of every image, frozen old vs new sh3match, same source, same
  frozen progress snapshot read-only): 5669 -> 5672 MATCH (generation 1), 5695 -> 5699 with the new
  reports as the snapshot (generation 2, source moved meanwhile); no TU lost a MATCH. Per-function
  changes besides the above: Kernel.cpp 0x100027e0 `??3@YAXPAX@Z` DIFF -> `??1sSectorAlignedBox` MATCH;
  NavMap.cpp 0x4a5e40/0x4a9a20 swap `??_GsMaterial`/`??_GCDrawing` (DIFF both before and after, the
  real functions are other classes' ??_G); SaveMsgs.cpp 0x495610-30 and MisNet.cpp 0x4c55b0-0x4c5680
  permute byte-identical template W3 thunks whose ??_E targets are not annotated (MATCH either way,
  unresolvable without those annotations). progress.py CONFLICTs over the A/B trees: 10 -> 4 (gen. 1)
  -> 2 (gen. 2, the two Kernel ones); live after rerunning the SimData TUs: simdata 8 -> 0.

## Utils/TRuntime.h `TRUNTIME_PLAIN_NEW` (2026-10-28; EffectManagers.act, re/archive/docs/effectmanagers.md)
- Note for the Utils owner (menubase agent): opt-in define. `Clone()` (line 28) and
  `RuntimeClass::CreateInstance()` (line 38) now use `TRUNTIME_NEW`, which is
  `new(__FILE__, __LINE__)` by default and plain `new` (inline `EngAlloc(size, 0, 0)`) when
  `TRUNTIME_PLAIN_NEW` is defined. EffectManagers.act has no `__FILE__` strings; only its
  build.json sets the define.
- The two lines stay at 28 and 38: the header comment was condensed by the 3 lines the
  `#ifdef` block adds, and `#if _MSC_VER > 1000 / #pragma once / #endif` became `#pragma once`.
  `__LINE__` inside the macro expands at the use, so default builds see the same file/line pair.
- header_guard.py: `--save` before, plain run after: **no regressions** (CameraManager 6302,
  EventCamera 12559, SH3Sound 50138, Utils 25945 unchanged; all relink tests OK, including
  test_relink_utils; check_imports 477/477). The informational `kernel compiled` residue moved from
  437560 to 542097 during the run. TRuntime.h is not part of Kernel, so another concurrent change
  probably caused it.

## MessageNet/IMessageNet.h `SIDNet::operator=` in the DLL view (2026-10-28; re/archive/docs/messagenet.md, third pass)
- Under `MESSAGENET_EXPORTS` the DLL view now has the same in-class memberwise body as the
  client view, without `__declspec(noinline)`. The original's exported `??4SIDNet` (StdAfx.obj,
  0x10005ac0) copies `id`/`machine` member by member, while an implicit operator= copies a dword.
  The client view is unchanged token for token: `__declspec(noinline)` and the body sit on two
  lines under `#ifndef`, and the three-line comment above `SIDNet()` became two lines, so
  `TObjectCreator::CreateObject` stays on line 285.
- header_guard.py: `--save` before the edit, plain run after (see messagenet.md for the result).

## SimData.h / SimExternalData.h DLL-view changes (SimData fourth pass, 2026-10-29; re/archive/docs/simdata.md)
- SimData.h, `SIMDATA_EXPORTS` view only: `CEvent::m_triggerNames`/`m_triggers` and
  `CWaypointList::m_waypoints` are `TVector<void *>` (the client view keeps `TVector<char *>`,
  `TVector<CTrigger *>`, `TVector<CWaypoint *>` under `#else`).  MissionObjects.obj must define the
  exported TVector<void *> members where the original has them (0x10002240.., 0x10004260); the DLL
  sources cast at the uses.  Same layout (16 bytes each).
- SimExternalData.h, inside the existing `SIMDATA_EXPORTS` block: CMissEngineObj's out-of-class
  inline ctor/dtor bodies need `SIMDATA_MISSENGINEOBJ_INLINE` (defined by Units.cpp; RandomUnits.cpp
  defines them in place), so MissionObjects.obj no longer emits them.
- StdAfx.h (SimData-only) no longer includes `<map>`; `TNamesMap` moved to UnitNames.cpp/Mission.cpp.
- header_guard.py: `--save` before (private state file), plain run after: **no regressions**
  (simdata 104236 -> 103104 within this pass; all relink tests OK; check_imports 477/477; the
  sh3.exe sensitive TUs unchanged).

## Utils/TRuntime.h `TRUNTIME_ACCEPT_EXPR` (2026-11-03; CameraBehavior.act, re/archive/docs/camerabehavior.md)
- Opt-in define, set only by `camera/CameraBehavior/build.json`. With it,
  `TConfiguratorCtl::Accept` is the single expression `return !m_nOccurrence || occurrence == m_nOccurrence;`.
  This builds the result in eax (`xor eax,eax` / `mov eax,1`), as CameraBehavior's configurators
  do (HideObjCfg 0x10007b80, EditObjPosCfg 0x100046d0, AxisRotationCfg, CameraParamsCfg: all four
  now MATCH). Without the define the if/return form is unchanged.
- The edit is below line 38, so the `__LINE__` users (28, 38) do not move.
- header_guard.py: `--save` before, plain run after: **no regressions**. The informational kernel
  compiled residue is unchanged (309614).

## Utils/TRuntime.h `TRUNTIME_CFG_ALL_FIRST` (2026-11-10, rsw pass; CameraBehavior.act, SH3Controllers.act)
- Opt-in define (camera/CameraBehavior/build.json, SH3Controllers/build.json). With it, `TConfiguratorCtl(list, owner)` stores
  `m_bAll = true` before `m_nOccurrence = 0` (the copy ctor's order). The original's configurator ctors store `[esi+0x4c]` before
  `[esi+0xd8]`: CameraBehavior 0x100021c0/0x10003530/0x10004610 and SH3Controllers 0x100107f0 now MATCH. The default is unchanged.
- The `#ifdef` block is below line 38 (EngAlloc lines 28/38 unchanged).
- header_guard.py (against the state saved 2026-11-10 06:10): every relink test OK; the two reported residue increases (particles
  41,902 -> 42,025, sh3sound 45,866 -> 45,873) are the documented re-bounds of later passes (particles.md, sh3sound.md), not this
  header (neither project defines the opt-in).

## Kernel/Kernel.h sRenderController slot 14 name (2026-11-03; CameraBehavior.act, note only, **no header edit**)
- CameraBehavior.act exports `?Render@CFollowPath@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z`: the
  pure slot 14 of sRenderController is named **Render** (the client view calls it `BeforeRender`,
  a reconstruction).  `camera/CameraBehavior/build.json` defines `BeforeRender=Render`, which
  renames the declaration for that project only; Kernel.h is unchanged (no header_guard run needed).
  A real rename of the client declaration would touch ~78 files of other projects.


## SimData/SimData.h class order (2026-11-03; SimData.dll eighth pass)
- CWaypoint and CWaypointList moved to right after CMapZone; the CEvent family (CEvent,
  CEventMessage, CEventUpdObj, CEventUpdInst) moved to after the CTrig family (before CUnit).
  No member, offset or declaration changed. Evidence: in a /Yu TU the ??_E / adjustor-thunk
  generator walks the PCH classes in definition order; MissionObjects.obj's end group then
  matches the original's (TypeID, MapNote, MapZone, Waypoint, WaypointList, Objective..) and the
  fitted IL-volume pin in front of the Trigger steps shrinks (re/archive/docs/simdata.md "Eighth pass").
- SimData.dll residue 97,266 -> 87,268 (with the pin and ICF refits).
- header_guard.py: `--save` before, plain run after: **no regressions**.

## SimData/SimData.h: no user-declared ~CObjTonnage in the DLL view (2026-11-03; SimData.dll ninth pass)
- `virtual ~CObjTonnage();` is now under `#ifndef SIMDATA_EXPORTS` (client view unchanged; the
  DLL still exports `??1CObjTonnage@@UAE@XZ`, now the implicit destructor; export list identical).
  MissionObjects.cpp no longer defines the empty body. Evidence: the original's copy at
  0x10004160 sits between ??_ECObjReach and ??_ECObjTonnage, where c1xx generates an implicit
  destructor (right before the ??_E that needs it); with it the CObjective/CObjTonnage and the
  ??_ECEarthCoords/??_ECMapPos ICF groups get the original's survivors (re/archive/docs/simdata.md "Ninth
  pass"). The MissionObjects volume pin 1 was refitted (1376 -> 1380).
- SimData.dll residue 87,268 -> 86,990.
- header_guard.py: `--save` before, plain run after: **no regressions**.

## Kernel/Kernel.h: opt-in `KERNEL_IMPLICIT_SCONTROLLER_DTOR` (2026-11-03; SH3Sim.act sixth pass)
- Client view only (`#ifndef KERNEL_EXPORTS`): with the macro, sController has no user-declared
  `virtual ~sController();`. The destructor is implicit and inline, as in the DLL view: the exported
  `??1sController` is compiler-generated. A direct subclass's `??_G` then calls
  `[__imp_??1sRefTarget]` itself, as the original SH3Sim does. For example, CSimImpulse's `??_G`
  ICF-folds with CSimLink's at 0x10002170. The vftable layout and the offsets are unchanged.
  It is set only in `SH3Sim/build.json`, together with the existing
  `MSGNET_INLINE_ISAVELOAD_DTOR`. Approved by the Kernel agent.
- The SH3Sim ltcgmatch counts are unchanged and the residue stays at 2,433 (the affected `??_G`s
  are not annotated yet).
- header_guard.py: `--save` before, plain run after: **no regressions**. The "kernel compiled"
  info moved (277839 -> 276013), from concurrent Kernel .cpp edits; it is informational only.

## MessageNet/IMessageNet.h: opt-in `MSGNET_INLINE_IBASEOBJECT_DTOR` (2026-11-03; EnvSim.act seventh pass)
- Client view only (`!MESSAGENET_EXPORTS`): with the macro, `~IBaseObject` is an inline empty body
  instead of the `[__imp_??1IBaseObject]` import. EnvSim's ~SEnvMgr then restores the imported
  IBaseObject vftable inline, as the original does. The original imports `??_7IBaseObject` but not
  `??1IBaseObject`. It is set only in `EnvSim/build.json`.
- `CreateObject` stays on line 285 (its typedef check). Two comment blocks of the ISaveLoad
  declaration were reflowed to fewer lines to make room; no code changed.
- EnvSim: ~SEnvMgr (0x10008770) now MATCHes (SEnvMgr 59/98). The from-source residue went from
  106,937 to 105,859, and the `??1IBaseObject` extra import is gone.
- header_guard.py: `--save` before, plain run after: **no regressions**.

## MessageNet/IMessageNet.h: opt-in `MSGNET_INLINE_SIDNET_EQ` (2026-11-04; sh3.exe PageGame Refresh)
- Client view only (`!MESSAGENET_EXPORTS`). With the macro, `SIDNet::operator==` is an in-class
  `__declspec(noinline)` body (codegen-recipes item 1), so it is never emitted and `[__imp_??8SIDNet]`
  is called directly. sh3.exe has one call, in PageGame Refresh 0x44c1e0, and never register-caches it.
  Before the change cl kept the slot in ebp inside the loop. With the macro, 0x44c1e0 MATCHes.
- The macro is set only in `SH3/build.json`, because no other sh3.exe TU calls `??8SIDNet`.
- First version (snapshot 01:47): the body was unconditional in the client view. The extra inline body
  moved SimData's PCH volume pins (test_relink_simdata 86,990 -> 87,849, MissionObjects pin order
  435 -> 438), so the body is now behind the macro.
- Without the macro, the client and DLL views preprocess (`cl /EP`) to the same token stream as the
  old header (git 8297d3b), `__LINE__` expansions included. The block keeps its 10 lines (IsNil/SetNil bodies on one line,
  their DLL declarations on one line), so `CreateObject` stays on line 285 and the
  `ENG_STATIC_ASSERT` names do not move.
- test_relink_simdata is back to OK (8 tests, 1 expected failure, residue <= 86,990). header_guard.py
  (private baseline, saved before the edit): no regressions caused by this edit. `layout simdata` is 86990. The only flag
  is `layout particles` 41252 -> 42059, from concurrent Particles .cpp edits; Particles does not depend on this.
  sh3recheck: 139 TUs, 0 with losses. test_relink_sh3exe: OK.

## Kernel/Kernel.h: opt-in `KERNEL_CTL_DTOR_SPEC` (2026-11-10; CameraBehavior.act cps pass)
- Client view only (`#ifndef KERNEL_EXPORTS`): with `KERNEL_CTL_DTOR_SPEC=__declspec(noinline)`, `~sController` and
  `~sRenderController` are in-class bodies (`KERNEL_CTL_DTOR_SPEC virtual ~X() {}`) instead of the out-of-line import
  declarations.  The dtor is then called through `[__imp_]` at every site, never cached in a register (codegen-recipes
  item 1): CameraBehavior's `??_E` of CFreeMove, CFollowPath and COptical match (the flag gets the register, as in the
  original).  Set only in `camera/CameraBehavior/build.json`.  `KERNEL_IMPLICIT_SCONTROLLER_DTOR` (SH3Sim) takes
  precedence for sController.
- The default path is `#ifndef KERNEL_CTL_DTOR_SPEC` around the old declarations: no new macro is defined when the opt-in
  is absent.  A first version that defined default macros (`#define KERNEL_CTL_DTOR_SPEC` / `..._BODY ;`) changed
  envsim_src by 1 byte and failed test_relink_sh3sim_ltcg: new macro definitions move c1xx's heap layout (cf. the TMP
  length rule in decomp-guide.md), so opt-ins must not define macros on the default path.
- Line positions: `virtual ~sController();` stays on line 1496 and everything after line 1501 and after line 1616 keeps
  its line; the comment lines of the two blocks were merged to make room (a blank line before each block was used).
- header_guard.py: `--save` before, plain run after: only `layout camerabehavior_src` 61,230 -> 63,654 (this plugin's own
  positional rise: the three `??_E` now have the original sizes); sh3sim_src improved (concurrent SH3Sim work).  Particles
  with the opt-in on a scratch copy: no change (not enabled there).

## MessageNet/IMessageNet.h: opt-in `MSGNET_CREATOR_GETCREATOR_FIRST` (2026-11-10, seventh sweep; sh3.exe SaveMsgs, MisNet)
- With the macro defined before the includes, `TObjectCreator::GetCreator` is declared right after `GetType` (before
  `GetName`) instead of last.  The vftable is unchanged (GetCreator is TObjectCreator's own new virtual, slot 5, wherever it
  is declared) and so is the code; only the template members' IL order changes, which follows the in-class declaration
  order.  Evidence: every creator in sh3.exe (SaveMsgs 0x495200.., GameInfoSensor 0x500c20, MisContacts 0x4b2710, MisNet
  0x4c48d0.., PageNetSession 0x482540, PageNetSync 0x485610) and in EnvSim.act (0x1000b300..) is emitted GetCreator, GetName.
  No direct GetCreator caller exists in the image (only the vftable slots reference these functions), so the order is the
  declaration order, not a call.
- Enabled in Menu/SaveMsgs.cpp (order breaks 11 -> 8; the creator annotations reordered to the new emission order, 55/55)
  and Mission/MisNet.cpp (60 -> 47, table regenerated with mission_tailbind's logic, 260/260).  Not enabled in
  GameInfoSensor (6 -> 6, a different set) or the network pages.  The remaining break of these TUs is the creators'
  position: sh3.exe has them before every source function.
- Default path: no macro is defined (KERNEL_CTL_DTOR_SPEC's lesson); the two `#ifdef`/`#ifndef` blocks replace three of
  the blank lines above the template and the `};` is joined to the operator delete line, so CreateObject stays on line 285
  and every later line keeps its number.  `cl /EP` of the old and new header gives the same token stream (only the
  `__FILE__` path of the scratch copies differs).
