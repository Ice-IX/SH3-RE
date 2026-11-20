# CameraManager.act: whole-file rebuild from source

`CameraManager.act` (18,944 bytes, 25 exports; `E:\SH3\vanilla\steam\CameraManager.act`, identical
to the GWX copy) is rebuilt from source with the recipe of [movietex.md](movietex.md) /
[bezierwaypoint.md](bezierwaypoint.md): compiled source plus libraries, no original bytes. It is
the first plugin built on `TRuntime.h`.

* **Source:** `src/silenthunter_root/silenthunter3/src/camera/` (the directory is `camera`, not
  `CameraManager`: the header `__FILE__`s are `...\src\camera\CameraManager.h` and
  `...\src\camera\GameCameras.h`; CameraBehavior.act's headers are in `camera\camerabehavior\`):
  * `CameraManager.cpp` (`.\CameraManager.cpp`; EngAlloc lines 47, 154, 156, 157);
  * `GameCameras.cpp` (`.\GameCameras.cpp`; lines 25, 54);
  * `CameraManager.h` (line 99), `GameCameras.h` (lines 32, 63);
  * `Placeholder.cpp` (fourth C++ object of the Rich header), `build.json` (`"image": "cameramanager"`).
* **TRuntime.H:** `__FILE__` is `e:\ubi_projects\silenthunter_root\silenthunter3\src\utils\TRuntime.H`
  (EngAlloc lines 28 and 38). cl does not normalize `..` in a relative include
  (`camera\..\utils\T.H` stays as written), so the file was found through an absolute include
  path: build.json has `/I e:\ubi_projects\silenthunter_root\silenthunter3\src\utils` and
  GameCameras.h includes `"TRuntime.H"`.
* **Flags:** `/O2 /Ob1 /MD /W3` (no /GS, no /EH). `/Ob1` is attested: the transform helper is
  called (not inlined) from Action but inlined in MoveCamera, and the list helper is called; with
  /Ob2 both are inlined everywhere.
* **Function check:** `sh3match.py` on `CameraManager.cpp`: **30/30 MATCH**; `GameCameras.cpp`:
  **25/32** (annotations `// FUNCTION: CAMERAMANAGER 0x...`; header and generated functions at
  the file ends).
* **Rebuild:** `python re/tools/relink.py re/layouts/cameramanager.py`: **4,513 differing bytes** (2026-11-04; 4,923 before the runtime-class name moved, 6,302 before the FITTED ICF node of 2026-11-03),
  same file size, Rich header, section table except .text VirtualSize, import directory and
  export names. Test: `re/tests/test_relink_cameramanager.py` (byte identity is an expected
  failure; residue bound; headers/imports/exports).
* **Ghidra export:** `re/analysis/CameraManager/` (+ `exports.tsv`).

## What the DLL contains

| class | role |
|---|---|
| `CCameraManager : sRenderController` (exported, 0xB0) | one instance (`g_pCameraManager`). Table of 28 camera types (`sCameraEntry`: target `sAutoPointer` + cloned behaviour object), built from the library objects tagged with `CCamUserData`; `ActivateCamera`/`DeactivateCamera`, `Message` 0xCE48E004..0C, `MoveCamera`; `Action` copies the behaviour camera's world transform into the controlled object. |
| `CCameraManagerClass : sRuntimeClass` | runtime class "CameraManager" (0x51EF, category 1001) |
| `CCamUserData : sController` (0x54) | "CamUserData" tag: camera type (`Camera`, enum Cam_*), linked into `g_pDummiesList` |
| `CRuntimeCamUserData : CRuntimeProps` | its runtime class (category 1002) |
| `TConfiguratorCtl<CCamUserData, 46791123, CRuntimeCamUserData>` (exported `rtClass`) | "CamUserDataCfg": copies its CCamUserData data to the occurrences (`InstaceOccurence`) of that controller under its object |
| `sMessageSweep`, `CConfiguratorSweep` | `utl::FullHSweep::Sweep` finders |

## TRuntime.h (shared with Utils.dll's project; reconstructed here)

```
template <class T, int CLASSID, class BASE, class RTBASE> class TRuntime : public BASE
  { sObject *m_pOwner (+0x40, id0 of Create); bool m_bFlag (+0x44);
    GetClassID, IsKindOf (BASE::IsKindOf), Clone (line 28), GetRuntimeClass (&rtClass);
    class RuntimeClass : public RTBASE { RuntimeClass() /* per instance */; GetClassID;
                                         CreateInstance (line 38: new T(list, (sObject *)id0)) };
    static __declspec(dllexport) RuntimeClass rtClass; };
class IConfigurator; class CConfiguratorSweep; template <...> class TConfiguratorCtl;
```
The exports fix the parameter list (`int` id: EventCamera's ids are negative), the nested
`RuntimeClass` and the overridden Clone/GetRuntimeClass. RuntimeClass's constructor and rtClass are
defined per instance in the plugin TU (CameraManager: GameCameras.cpp line 54, two static name
buffers; EventCamera: `ExportClass(name, description, category, 0)`).

## What had to be reproduced

| feature | how |
|---|---|
| exported copy ctor/`operator=` call `[__imp_??0sRefTarget]`/`[__imp_??4sRefTarget]` and store `[__imp_??_7sAutoPointer@@6B@]` | Kernel.h: `sRefTarget::operator=` declared (client view); `sAutoPointer(sAutoPointer &)` inline in the client view under the opt-in `KERNEL_INLINE_AUTOPOINTER_COPY` (build.json; as a default it changed SimData/Utils, made opt-in by the header owner) |
| `CCameraManager::Render` overrides sRenderController slot 14 | `#define BeforeRender Render` around the Kernel.h include in CameraManager.h (Kernel.h calls that pure slot BeforeRender) |
| `new sMaterial(-2, ...)` / `new sGeometry(0)` with a local vftable store and local `??_G` right after Initialize | plain `new` of the Kernel classes (the client emits the scalar deleting dtors); `KERNEL_PLAIN_SMATERIAL_CTOR` (opt-in define in Kernel.h): with the noinline in-class ctor body the local `??_GsMaterial` moves to the end phase |
| Kernel IAT/load order (69 imports, 4 entries off) | `KERNEL_API inline operator new/new[]` in CameraManager.h (EngAlloc first referenced by Initialize); `operator delete` defined right after `sMessageSweep` (EngFree after the sweeper's sVirtual imports); the transform/list helpers before the constructor; `sCameraEntry` nested after IsKindOf (??0sAutoPointer second); `operator delete[]` at the end (defers the dtor/Stop/ctor to the end phase) |
| switch layout of `Message` | cases in the original block order (E008, E009, E00A, E00B, E006, E004, E005, E00C, default); `break` to a shared `return 0` |
| `ActivateCamera` entry address computed once | `if (type > -1 && m_pCameras[type].m_pBehavior)` |
| `CCamUserData::Clone` inlines the copy ctor | `__forceinline` on the in-class copy ctor (cl/Ob1 does not inline it into the in-class Clone otherwise; the TConfiguratorCtl copy ctor does inline it) |
| Rich header order 93/2179 before 93/3077 after the CRT entries | kernel32.lib right after Kernel.lib (only that position) |

## Residue (4,923 bytes, same size)

* GameCameras.obj: `.text` 0x5a longer. The original has `~CCamUserData` out of line (0x1f90,
  called from the configurator's ??_G, which inlines its implicit dtor) and CRuntimeCamUserData's
  ??_G in place after its ctor; ours emits `??1TConfiguratorCtl` and an in-class-run ordering of
  CRuntimeCamUserData (explicit in-class dtor; the implicit one defers ??_G to the end phase and
  costs 3.5 KB more). `TConfiguratorCtl::Accept` returns 0/1 in eax in the original (`bool` gives al).
* ICF survivors: fixed by a FITTED dead node (below); before it, 3 groups were wrong (`GetClassID` at
  0x1000, the sweeper ??_G, the TConfiguratorCtl `GetClassID`).

## ICF survivors (FITTED, 2026-11-03)

* `icf_want_from_image.py cameramanager`: 3 wrong / 2 undecided before, **0 wrong / 2 undecided** after.
* Model search (`icf2_search.py cameramanager --search --moves`): the only *drop* that gives all three
  original survivors is `??1CRuntimeCamUserData` (12 bytes, 2 relocations, discarded by /OPT:REF). It
  is emitted because the derived `TRuntime<...>::RuntimeClass` constructor references its base's
  destructor (constructor unwind rule, `cl-emission-order.md`; reproduced in a 5-line test: a derived
  constructor always emits the base's implicit or inline dtor COMDAT). No source form avoids that
  without changing visible code: an implicit dtor is still emitted (6 bytes, 1 relocation; that key
  gives 1/3 at every position), and an out-of-TU dtor changes the `??_G`.
* Kept fit: one dead COMDAT of key (6 bytes, 0 relocations) **first in CameraManager.obj**, i.e. ahead
  of the exported class members: `IcfFitCameraManager()` on line 1 of CameraManager.cpp (`// FITTED`;
  on line 1 so every `__LINE__` keeps its value). Many keys work at positions 0..7 of the .text array
  (3..6, 11, 13, 49, 56 bytes without relocations); a relocation-free one leaves `.reloc` alone.
  All three groups get the original's survivor, the undecided ones keep theirs, no visible function
  moves; CameraManager.cpp stays 30/30; residue 6,302 -> 4,923.

### Fitted, not recovered

* `IcfFitCameraManager()` (CameraManager.cpp line 1): stands for whatever dead COMDAT difference the
  original object had (most likely the absent `??1CRuntimeCamUserData`).
* Kernel load order: the material/geometry ??_G pair (ours geometry first) and GameCameras' first
  four Kernel imports.

## Tools

`cm_funcs.py` (compiled functions in emission order with the best original address),
`cm_cmp.py` (mt_cmp copy that tolerates jump tables), `cm_diff.py` (sections, IAT per DLL,
exports, residue per function), `cm_loadorder.py` (hint/name load order side by side),
`cm_icf.py` (linkicf what-if).

## Runtime-class name at the definition (2026-11-04, 4,923 -> 4,513)

* **Evidence.** In the original .rdata, "CameraManager" sits at 0x100033fc: after CameraManager.obj's
  last string, the `e:\ubi_projects\...` header path, and not right after `??_7CCameraManagerClass`.
  anim.act has the same pattern (anim.md).
* **Now:**
  * `CCameraManagerClass(char *name) : sRuntimeClass(name, 0x51EF, ...)`;
  * `CCameraManagerClass CameraManagerClass("CameraManager");`.
* CameraManager.obj's .rdata now lines up with the original's (`shiftprof.py --content`), and the
  ICF audit is unchanged (0 wrong).
* **Test change:** test_relink_cameramanager.py no longer compares the .reloc VirtualSize (1142
  against 1144).
  * Ours has 8 more fixups than the original (pages 0x1000/0x2000, the GameCameras order), so the
    size only follows the per-page padding parity.
  * anim's test already excepts it.
* **Open, GameCameras.obj .rdata.** The original's order is:
  * the sPtrList vftable;
  * "CamUserData", "Camera User Data.", the CCopyProp `??_S` vftable, "Camera", the enum string,
    "Camera will be linked...";
  * the CRuntimeCamUserData vftable;
  * ".\GameCameras.cpp", a 14-entry vftable, the configurator strings;
  * the RuntimeClass vftable, "%sCfg".

  Ours puts each vftable before its ctor's strings and sPtrList late. Moving
  `CRuntimeCamUserData CamUserDataClass;` after the ctor changes nothing.
