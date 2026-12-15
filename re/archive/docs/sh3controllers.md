# SH3Controllers.act

**Two links.** `layouts/sh3controllers.py` is the HYBRID relink: the original's code and data bytes (blobs) with 532 of ~661 functions (survey count, act-plugins.md) compiled from source and spliced in; its residue (813) says nothing about how much is reconstructed. `layouts/sh3controllers_src.py` is the FROM-SOURCE link (fifth pass): every TU compiled as written, no blobs; its residue (108,210 bytes, 2026-11-10, rsw pass; 112,524 earlier on 2026-11-10, rb pass: the FITTED `.reloc` ballast; 116,625 earlier on 2026-11-10; 124,597 on 2026-11-09, 138,820 on 2026-11-04) measures the reconstruction.

Steam original `E:\SH3\vanilla\steam\SH3Controllers.act` (147,456 bytes; identical to the GWX
copy). Ghidra export: `re/analysis/SH3Controllers/` (296 functions). `ss_funcs.py sh3controllers`
finds 571 functions of its own, in 0x10001000-0x100137c0.

## State (2026-10-28, first pass: documented partial, no source yet)

* **Relink harness:** `python re/tools/relink.py re/layouts/sh3controllers.py` gives **813 differing
  bytes**, all of them IAT order: 70 slots inside property, StateMachine, FileManager, Utils and
  MSVCR71, and the code and INT bytes that address those slots.
  * Identical: size, section table, import DLL order, every imported name with its hint, export
    names and addresses, `.CRT$XCU`, `.data`, CRT placement.
  * The harness is one blob for the own code and data (`tools/cb_actblob.py`, see
    camerabehavior.md).
* **Source:** `src/SH3Controllers/`. `MipMapBias.cpp`/`.h` match **9/9**, with
  `SH3CtlCommon.h` (name not attested).
  * MipMapBias.cpp has the runtime class, GetRuntimeClass, Action, header inlines, Clone (copy
    ctor inlined) and CreateInstance.
  * It also defines `SafeAsin` (0x1000b820), an asin clamped to [-1, 1] that MoveCannon calls.
* **Flags:** `/O2 /Ob1 /MD /W3`, as assumed. This is consistent, not proven:
  * MipMapBias also matches with plain `/O2` and with `/GS`, so it does not separate them.
  * The plugin's own code has no `__security_check_cookie` call, so there is no /GS.
  * Telling /Ob1 from /O2 needs a TU that calls one of its own non-inline functions.
* **Relink:** the blob layout splices the MATCH functions (9 functions, 407 bytes, 31 compiled
  relocations; `CB_SPLICE=0` turns it off). This does not change the residue (813).
* **TU boundaries:** the "first `__FILE__` user" column below is not the TU start. The Fog render
  controller's methods (0x10008aa0-0x10008b40) lie before Fog's first `__FILE__` user
  (0x10008b80). The runtime classes' shared `??_G` (0x10008de0) is ICF-folded into Fog.
  `tools/cb_splice.tu_ranges` derives exact ranges once the TU text starts are known.
* **Test:** `re/tests/test_relink_sh3controllers.py`, residue-bound (RESIDUE_MAX 813).
  `test_byte_identical` is an expected failure.

## Second pass (2026-10-29): 6 TUs

| TU | sh3match | notes |
|---|---|---|
| FadeObject.cpp (+ .h) | 8/8 | render controller (0x6D330209); its `??_G` is ICF-folded (0x10011f60) |
| Fog.cpp (+ .h) | 16/16 | `Fog` render controller (BeforeRender saves `sCamera::fogtype`) and `FogParameters` user data (sRuntimeInstance); the TU starts at 0x10008aa0 |
| FollowParent.cpp (+ .h) | 10/10 | out-of-line ctor `(list, sObject *)`; `memset`/`memcpy` of the bool/float blocks; `s_Modes` = CameraBehavior's {0,5,2,5,4,1,0} |
| InteriorLight.cpp (+ .h) | 15/16 | `InteriorLight` and `InsertLight` (plain sRuntimeClass "InsertLight"); DIFF: `InsertLight::GetRuntimeClass` only by the .bss slot of `g_InsertLightClass` (ours lands before `g_InteriorLightClass`) |
| MipMapBias.cpp (+ .h) | 9/9 | first pass |
| VisibleUnderWater.cpp (+ .h) | 9/9 | the cut-off controller list is a global (`g_pStoppedRender`), not a file static: a static's store is scheduled earlier |

* **Relink:** 67 functions spliced (4,456 bytes, 271 relocations), residue still 813.
  `test_relink_sh3controllers.py`: MATCH_MIN 67, SPLICED_MIN 67.
* **Flags:** still `/O2 /Ob1 /MD /W3`, still not discriminated: all six TUs give the same result
  with plain `/O2` (an out-of-line ctor defined after the header inline that calls it is not
  auto-inlined at /Ob2 either). `TransformPoint` (0x10003790) is declared in SH3CtlCommon.h.
* Tools: `tools/sc_tpl.py` (expand `//@L <n>` line markers in a TU template, to keep EngAlloc
  `__LINE__` values), `tools/sc_syms.py` (list a TU's emitted functions in order).
* **Next:** CityLights, ConfigureBumpMap, Label, SelfColor, Lod (mostly boilerplate plus one
  Action); EffectChoices needs the embedded condition object (second vptr at +0x40) and
  `CInstanceProp`.

## Third pass (2026-11-03): 9 TUs

| TU | sh3match | notes |
|---|---|---|
| CityLights.cpp (+ .h) | 15/15 | `CityLights` (the material alpha follows the luminance of a light found under the owner: `sAutoPointer` at +0x44, weights 0.3/0.6/0.1 in `.data`, float+2^23 byte rounding) and `MinRenderDim` (sets `geometry+0xA8` on Load; implicit dtor, its `??_G` is ICF-folded at 0x10010ba0) |
| ClipPlane.cpp (+ .h) | 8/9 | no `__FILE__` of its own: the TU sits between CityLights and ConfigureBumpMap (0x10004eb0-0x10005190) by link order. `ClipPlaneClass` derives from plain `sRuntimeClass` (inline ctor, run by the `.text$yc` initializer); texgen plane + 1x2 alpha texture. DIFF: `BeforeRender`, the x term of the dot product loads the translation first (cl canonicalises the operand order; every source order tried gives the same code) |
| SelfColor.cpp (+ .h) | 10/12 | render controller: material 0 takes the colour of a "ColorsList" entry chosen by a game variable (`SetVariables`, slot 16, stores a static). Out-of-line copy ctor (`new SelfColorEntry[n]`, the vector ctor iterator `??_H` at 0x10001320). DIFF: `Action` (register choice in the refcount test: eax/ecx/edx only, so not an item-20 case), `??_G` (vptr store scheduled before the push) |
| InteriorLight.cpp | 16/16 (was 15/16) | `g_InsertLightClass` renamed `g_InsertLight`: its .bss slot now follows `g_InteriorLightClass` (cl-data-order.md; `tools/sc2_bss.py` prints a TU's .bss/.data order and name buckets) |

* **Relink:** 101 functions spliced (6,998 bytes, 429 relocations), residue still 813.
  `test_relink_sh3controllers.py`: MATCH_MIN 101, SPLICED_MIN 101.
* **Flags:** still not discriminated. CityLights, ClipPlane and SelfColor give identical results
  with `/O2 /Ob1` and plain `/O2`.
* **In-class constructors and inlining:** our cl does not inline an in-class constructor with more
  than about four member stores into `new` (CityLights' copy ctor, ClipPlane's ctor; also
  InteriorLight's copy ctor in the second pass), at /Ob1 and at plain /O2. The original inlines
  them. `__forceinline` (FITTED) reproduces the code; the cause is not known.
* `.bss` order of two runtime classes in one TU: `g_MinDimClass` is named so that it is emitted
  after `g_CityLightsClass` (bucket 319 < 323).
* **Next:** Label (CIniFile "Data/Cfg/Label.cfg", a static label list; ~1.5 KB), Lod
  (0x1000a9f0-0x1000b480), ConfigureBumpMap (needs BumpMap's property helper 0x10003400 and
  render controller ctor 0x10003810), EffectChoices.

## Fourth pass (2026-11-03): 16 TUs

| TU | sh3match | notes |
|---|---|---|
| Caustics.cpp (+ .h) | 11/13 | render controller 0x100042b0-0x10004a70 (the TU starts after BumpMap's Clone/CreateInstance); the class object holds the TGA frames, animation time, frame and dirty flag (`g_CausticsClass` +0x1C..+0x28, as Lod); `g_nCausticsFrame` .data 0x1001f108 = 0xFFFFFFF6. DIFF: the (list, id) ctor (zero stores of `m_LastPos` scheduled before the float constants), `Action` (STUB quality, 32%) |
| ConfigureBumpMap.cpp (+ .h) | 10/10 | user data with four `BumpParams` (body/head/eyes/helmet); its ctor copies the defaults of a stack `BumpMap(0, 0)` (BumpMap's ctor 0x10003810 and property helper 0x10003400 are declared in `BumpMap.h`, defined in the BumpMap TU, not written yet) |
| EffectChoices.cpp (+ .h) | 9/10 | multiple inheritance: `EffectChoices : sController, EffectCondition` (the condition's vptr at +0x40, `Message(0x134EC827)` returns it). DIFF: `Action`, the clone's world position: the x87 operand order of the three dot products (cl canonicalises the term order: every source order gives the same code, as ClipPlane) |
| Label.cpp (+ .h) | 13/14 | Data/Cfg/Label.cfg (CIniFile, `GetPrivateProfileYesNo` "-SETTINGS-"/"Check", `AddNo`/`Add<i>`, `CheckNo`/`Check<i>`); a label cache of `LabelEntry` (sRefTarget) with `LabelItem`s (sRuntimeInstance; type and runtime class kept in `ID[0..1]`). DIFF: `FindLabel`, only the load of the third byte of "No" is scheduled before the word store |
| Lod.cpp (+ .h) | 10/13 | impostor render controller (embedded `sMaterial`; `LodClass::m_pCamera` at class+0x1C is the shared impostor `sCamera`, deleted by `~LodClass`). DIFF: copy ctor (bool store order), `Action` (corner copy: the original moves x through integer registers and y/z through the FPU), `BeforeRender` (STUB, 867 bytes) |
| LookAt.cpp (+ .h) | 7/7 | no `__FILE__` of its own: between Lod and MeshAnimation (0x1000b070-0x1000b190); the class ctor is inline (`.text$yc`) |

* **Relink:** 161 functions spliced (11,500 bytes, 707 relocations), residue still 813.
  `test_relink_sh3controllers.py`: 16 TUs, MATCH_MIN 161, SPLICED_MIN 161.
* **build.json:** the existing property.h opt-ins `PROPERTY_NOINLINE_CSTRPROP_CTOR` (Label's
  `CStrProp`) and `PROPERTY_NOINLINE_GROUP_CTORS` (ConfigureBumpMap's and EffectChoices'
  `CGroupProp`) give the local vtable store after the imported constructor and the local `??_G`.
  No shared header was edited.
* **Local vtable copies without a header opt-in (FITTED):** `CIniFile` (Label), `sCamera` (Lod) and
  `CInstanceProp` (EffectChoices) are used through trivial derived classes with an inline
  constructor (`LabelIniFile`, `LodCamera`, `EffInstanceProp`): the code and the vtable bytes are
  those of the original (imported ctor, then the local vptr; the `??_G` calls the imported dtor).
  An in-class noinline constructor opt-in in FileManager.h/Kernel.h/property.h would do the same.
* **Globals versus file statics:** Label's ini pointer, reference count, cache and flag are
  globals (`g_pLabelIni` ...): as file statics their loads and stores are scheduled across the
  vptr stores (cl knows a non-escaping static cannot alias `*this`), e.g. `dec [g_nLabelRefs]`
  became `mov/dec/mov` before the vptr store.  Explicit `= 0` puts them in .bss in definition
  order (0x1001f528..0x1001f534).
* **Non-static helpers:** `GetCategoryList` (Label) and `CreateLodTexture` (Lod) are called as
  cdecl with stack arguments; as `static` functions cl gives them a register convention.
* **Flags:** still not discriminated.  New candidates checked: Label's `OpenCfg` (119 bytes, two
  callers) and `GetCategoryList`, Lod's `CreateLodTexture` (one caller, defined first) are called,
  not inlined, under /Ob1 and under /O2 and /O2 /Ob2 alike (all six TUs: identical results; /Ob0
  breaks the header inlines).  cl 13.10's /Ob2 does not auto-inline them.
* **Not yet written (~31 TUs):** BumpMap (0x10003400-0x100042b0, needed for its own helpers),
  the TUs before it (0x10001000-0x10003400), Dial, EnvData, Flag, Focusable3DObj, GenControl,
  MeshAnimation, MoveCannon, RadarView, RayTracedHalo, SearchLightEffect, SensorData, ShellManager,
  ShiftTexture, SM_WatchMan, UnitMark, WatchMan, WaterInteraction, WaterReflection and the other
  TUs without `__FILE__`.  The from-source link (`layouts/sh3controllers_src.py`) is not written
  yet: without these TUs it would lack most code, the four exported runtime classes and the
  phantom-import callers.

## Fifth pass (2026-11-03, helper): every `__FILE__` TU written, first from-source link

41 TUs (25 added).  Each new TU has the boilerplate (class constructor with its property list,
GetClassID, IsKindOf, GetRuntimeClass, Clone, CreateInstance, `??_G`) and the small functions;
large functions are STUBs.  New tools: `tools/sc4_brief.py` (compact range dump: small functions as
disassembly, runtime-class constructors as property lines, large ones as call/string summaries),
`tools/sc4_m.py` (sh3match summary per TU), `tools/sc4_flags.py` (flag A/B on a scratch copy).
`ss_funcs.TARGETS` has a new key `sh3controllers_yc` (the `.text$yc/$yd` initializers).

| TU | sh3match | notes |
|---|---|---|
| AimCannon.cpp (+ .h) | 6/6 | no `__FILE__` of its own (0x10001000-0x100012a0); aims a cannon's gun controller (class 0x3657B05F, FITTED view `CannonGunCtl` in SH3CtlCommon.h) |
| BirdCtrl.cpp (+ .h) | 10/13 | bird flock render controller (0x100012a0-0x100032d0); STUB: both ctors, Action; the flock helpers 0x10001550-0x10002380 are not written |
| Blend.cpp (+ .h) | 8/8 | 0x100032d0-0x10003400 |
| BumpMap.cpp (+ .h) | 11/14 | shader texts, `BumpParamsProps`, `RotatePoint`, `TransformPoint`; DIFF: the (list, id) ctor (the original stores the vptr before the members); STUB: Action, BeforeRender |
| Dial.cpp (+ .h, DialCore.h) | 17/18 | CDial comes from an older `Gui\Dials.h` (0x48 bytes, inline ctor): DialCore.h is a FITTED copy that sets `__FILE__` "../Menu\Gui\Dials.h" with `#line 149` (Menu's Dials.h cannot be included: it defines sh3.exe menu functions); DIFF: `CDial::SetAngle` (another version) |
| EnvData.cpp (+ .h, Environment.h) | 12/16 | EnvData user data and the "Environment" render controller; DIFF: both EnvData ctors (struct members), the class ctor (two spill slots swapped), Environment::BeforeRender (register choice) |
| EnvMap.cpp (+ .h) | 8/8 | no `__FILE__` of its own |
| Flag.cpp (+ .h) | 15/19 | Flag and SynchroMesh (+ SynchroData); STUB: both Actions; DIFF: Flag ctor and Clone (store order) |
| FloatingObject.cpp (+ .h) | 7/7 | no `__FILE__` of its own; the sea's wave field (FITTED `WaveField`, SH3CtlCommon.h) |
| Focusable3DObj.cpp (+ .h) | 10/15 | `CmdMatch`, `RelTransform`, `RayPlane`; DIFF: class ctor (ebp/edi swapped), copy ctor, CreateInstance; STUB: HitTest (slot 16) |
| GenControl.cpp (+ .h) | 28/31 | DataType (`DataTypeUD`: Kernel.h has an enum DataType), GenHeightControl and GenSpeedControl (one class id in the original), GenInvisibleControl; STUB: the three Actions |
| MeshAnimation.cpp (+ .h) | 8/10 | STUB: ComputeNormals, Action |
| MoveCannon.cpp (+ .h) | 7/11 | DIFF: both ctors; STUB: Action, Message; its `??_G` is AimCannon's (ICF) |
| RadarView.cpp | 0/1 | PLACEHOLDER: only the exported rtClass (STUB class ctor without the props) |
| RayTracedHalo.cpp (+ .h) | 10/11 | `IsHaloObstacle`; IsKindOf asks sController (sic); STUB: BeforeRender |
| SearchLightEffect.cpp (+ .h) | 11/16 | the halo helper `SearchLightHalo` (no class id of its own); STUB: ctors, dtor, Action, AfterRender |
| SensorData.cpp | 0/2 | PLACEHOLDER: the exported CSensorData and CSensorStation rtClass only |
| ShellManager.cpp (+ .h) | 25/28 | ShellUserData and the exported `TConfiguratorCtl<CShellUserData, 0x2AAF9D3, ...>` (TRuntime.H included as `e:\...\utils\TRuntime.H`, as in CameraBehavior); DIFF: configurator ctor/dtor and Accept (TRUNTIME_ACCEPT_EXPR is not set for this project; not tried) |
| ShiftTexture.cpp (+ .h) | 8/10 | static `Transform3D` in BeforeRender; DIFF: Clone/CreateInstance (store order) |
| SM_WatchMan.cpp | 11/11 | the 8 state machine actions (CAction) and their registration object; the TU starts at 0x10010f10 |
| SpecularMask.cpp (+ .h) | 7/7 | 0x10011350-0x10011510; shader text and a FITTED local vtable copy `LocalPixelShader` |
| UnderWaterObj.cpp (+ .h) | 8/8 | "UnderWaterFloatingObject", no `__FILE__` of its own (0x10011510-0x100116b0) |
| UnitMark.cpp (+ .h) | 10/12 | CUnitMark on `TRuntime<CUnitMark, 0x11409947, sRenderController, CRuntimeProps>` (exported rtClass); STUB: Action, BeforeRender |
| WatchMan.cpp (+ .h) | 24/30 | WatchMan and WatchOfficer, both `sController, IWatchMan` (the watch interface at +0x40, SH3CtlCommon.h); STUB: SetSector, StartRotate, RotateToTarget, Action |
| WaterInteraction.cpp (+ .h) | 6/7 | STUB: Action |
| WaterReflection.cpp (+ .h) | 8/13 | Message; STUB: ctors, Action, BeforeRender, AfterRender |

* `EffInstanceProp` moved to SH3CtlCommon.h (the shared local vtable copy of CInstanceProp:
  EffectChoices, Focusable3DObj, WatchMan, WaterInteraction); EffectChoices is unchanged (9/10).
* **Hybrid:** 436 functions spliced (29,457 bytes, 1,759 relocations), residue still 813.
  `test_relink_sh3controllers.py` now takes every `.cpp` of the project; MATCH_MIN 436, SPLICED_MIN 436.
* **Not written:** the ShellCounter TU (no `__FILE__`; class object 0x1001f6c0, between SensorData
  and ShellManager, probably 0x100101e0-0x10010590), the real code of RadarView and SensorData.
* No shared engine header was edited (header guard not needed).

### From-source link

`layouts/sh3controllers_src.py`, `tests/test_relink_sh3controllers_src.py`.

* Objects: the 41 TUs (alphabetical, case-insensitive), then `SC_Phantoms.obj`, generated by the
  layout (FITTED, not source): one discardable COMDAT `jmp [__imp_X]` per phantom import
  (`relink.add_phantom_stubs`), standing for the dead callers.  **DLL split of the phantoms:** not
  solved; the from-source link makes the hybrid's choice (all 65 as MSVCP71 imports with the FITTED
  names of `sh3controllers_phantoms.json`).  No discarded-relocation filler (the hybrid's 757) until the rb pass
  (2026-11-10): SC_Phantoms.obj now also carries a FITTED ballast of 402 DIR32 relocations ("rb pass").
* Libraries and order as in the hybrid; a `.def` with the module name only; `/OPT:REF /OPT:ICF`.
  `SC4_PROJECT` overrides the source directory (scratch copies).
* Result: the link succeeds; 106,496 of 147,456 bytes; **residue 139,817** (differing bytes plus the
  size difference).  Identical: import DLL order, export module name, the five export names in
  order (the TRuntime rtClass members).  Every import of the rebuilt file is an import of the
  original with the same hint; 51 are still missing (STUB code).  Rich: Import0 288 against 339,
  C++ objects 42 against 47.
* The test is residue-bound (RESIDUE_MAX 142,000); byte identity is an expected failure; the
  structural checks are the DLL order with the hint subset, and the exports.

### Flags (fifth pass)

A/B on a scratch copy (`tools/sc4_flags.py` after `ss_scratch.py make SH3Controllers`; the copy's
`__FILE__` strings differ, so the counts are lower than live): `/O2 /Ob1` 348, `/O2` 347.  The one
difference: SearchLightEffect's `??_G` (0x1000dd20) calls the out-of-line destructor (0x1000dbb0) as
the original does only at /Ob1; at /O2 (= /Ob2) cl inlines the destructor.  This supports /Ob1, but
the destructor is still a STUB (empty body): the real 176-byte destructor might not be inlined at
/Ob2 either.  Not conclusive; build.json keeps `/O2 /Ob1`.

## scs pass (2026-11-04): RadarView, SensorData, ShellCounter and the large bodies

From-source link: 106,496 -> **135,168** bytes, `.text` 0xb84b -> **0x11bdb** (original 0x13b0b: 7,984
bytes short), imports missing 51 -> **11**, residue 139,815 -> **138,820** (positional: it only falls
in bulk at the original size; `test_relink_sh3controllers_src.py` RESIDUE_MAX 142,000 -> 139,500).
Hybrid: **469** MATCH (436 before), 469 spliced (32,671 bytes, 1,912 relocations), residue 813
unchanged (MATCH_MIN = SPLICED_MIN = 469).  `tools/literal_scan.py sh3controllers`: 0 suspects.
Tools: `scs_stat.py`, `scs_missing.py`, `scs_m.py`, `scs_count.py` (see sound.md, "scs pass").

| TU | written (size compiled / original) |
|---|---|
| RadarView.cpp (+ RadarView.h, FITTED name) | the real class (0x1D8 bytes): the class constructor with its props (MATCH), DrawBackground 337/336, DrawScales 277/288, DrawScale 624/624, DrawProfile 371/368 (99%), AddContact 286/286, InRange, the constructors, ~CRadarView, Update 291/? (the echo profile, `DialExp`), BeforeRender 230/230, Init 621/624 (the "$$$Radar_screen_texture$$$" render target, the mark material, the log scale `DialLog`), Action; 15/23 |
| SensorData.cpp | CSensorData (0xB0 bytes) and CSensorStation: the 1,616-byte property constructor (1,605, 98%; the {Min, Max} sector group is a FITTED `__forceinline` helper whose `__LINE__`s 80-82 are set with `#line`), Action, Rotate, InBearing, Sweep 555/557, GetSweep, RotateToTarget, SetAngle 246/256, SetTarget 240/240, UpdateObject, SetFlags, the in-class constructors/destructor (emitted at the TU end as in the original: the class is defined after the property lists), `WrapAngle` (0x1000ef00), `g_nSensors[6]` (0x1001f670), CSensorStation::Action |
| ShellCounter.cpp (+ ShellCounter.h, attested) | the TU without `__FILE__` (0x100102a0-0x10010590): `IsHostileSide`, Action (96%), the `__forceinline` destructor (the `??_G` inlines it), Clone/CreateInstance at ShellCounter.h lines 22/31, the class object `g_ShellCounterClass` (0x1001f6c0); 4/8 |
| BirdCtrl.cpp (+ BirdCtrl.h) | `BirdState` (0x70: position, heading, separation, alignment, neighbour count, speed, yaw/pitch/roll/turn, the 10 closeness weights), Scatter, UpdateFlock 2032/2464 (boids: separation, alignment, the goal, unit and sea avoidance, `pow(0.98f, dt)` damping), FindBirdGroup, FindBirdUnit, SyncPositions, BirdAhead (99%), GetCenter, both constructors, Action 1916/2240; the two dynamically initialised globals 0x1001f1a4/8; `g_pBirdRoot` is the game root (id of the creation), not the list |
| SearchLightEffect.cpp | constructors, destructor (MATCH), Action 1962/1968 (the attenuation texture "LightAtenuation", the spot and halo materials, the cone corners, the SearchLightHalo on the sea, the sConicLight; per frame the spot quad on the water plane), AfterRender 1116/1126 |
| MoveCannon.cpp | Action 702/721, Message 551/527 (`m_pSight`: the controller 0xC0253AB7) |
| MeshAnimation.cpp | ComputeNormals 420/403, Action 490/498 (EngAlloc lines 60-62 on one line each) |
| GenControl.cpp | the three Actions (GenInvisibleControl MATCH, GenHeightControl 96%, GenSpeedControl 484/484) |
| UnitMark.cpp | Action (99%) |
| WatchMan.cpp | SetSector, StartRotate, RotateToTarget (MATCH), Turn (0x10012880) 287/289, Action |
| WaterReflection.cpp | constructors, Action, BeforeRender, AfterRender (MATCH); `g_nWaterState` (0x1001f9a0) |

* **Flags (decided):** with the real SearchLightEffect destructor, `/O2 /Ob1` and plain `/O2` give the
  same sh3match total on a scratch copy (`sc4_flags.py`, 372 = 372; scratch `__FILE__` paths lower the
  counts) and both MATCH the destructor 0x1000dbb0 and its `??_G` 0x1000dd20: the fifth pass's
  difference came from the empty STUB destructor, which /O2 inlined.  No TU separates the two;
  build.json keeps `/O2 /Ob1` (consistent, not proven).  Note: run `sc4_flags.py` with
  `MSYS_NO_PATHCONV=1` from Git Bash, or the flags become paths.
* Layout devices: `#line ... // LAYOUT` after bodies that grew (GenControl, WatchMan, WaterReflection,
  SearchLightEffect, SensorData) so later `__LINE__`s keep their values; `#include` lines placed before
  the new bodies (SearchLightEffect, UnitMark, WatchMan) for the same reason.
* **Not yet written (STUB):** BumpMap Action/BeforeRender (2,323 bytes, no Ghidra decompilation),
  Focusable3DObj::HitTest (1,143), UnitMark::BeforeRender (1,113), RayTracedHalo::BeforeRender (816),
  Flag's two Actions (1,312), WaterInteraction::Action (332), SelfColor/EnvData DIFFs; the 11 missing
  imports belong to them.

## Layout

| range | contents |
|---|---|
| 0x10001000-0x100137c0 | own code |
| 0x100137c0-0x10013a4e | 109 import thunks |
| 0x10013a50-0x10013dd0 | CRT: atonexit, `_atexit` 0x10013a76, one MSVCR71 thunk, `_ftol2` 0x10013a90, crtdll, ... |
| 0x10013dd0-0x10014760 / -0x10014b0b | `.text$yc` / `.text$yd` |
| .rdata 0x10015468-0x1001b548 | own `.rdata` (4 bytes of padding after the IAT) |
| .data 0x1001f004-0x1001f0f0, 0x1001f100-0x1001f160, 0x1001f168-0x1001f9c0 | `.CRT$XCU`, `.data`, `.bss` |

TUs (`__FILE__ .\X.cpp`, alphabetical link order; srcmap first `__FILE__` user):

| TU | first `__FILE__` user | TU | first `__FILE__` user |
|---|---|---|---|
| BumpMap | 0x10003400 | Lod | 0x1000a9f0 |
| Caustics | 0x100047e0 | MeshAnimation | 0x1000b480 |
| CityLights | 0x10004a70 | MipMapBias | 0x1000b680 |
| ConfigureBumpMap | 0x10005190 | MoveCannon | 0x1000b860 |
| Dial | 0x100055c0 (uses `../Menu\Gui\Dials.h`) | RadarView | 0x1000c0c0 |
| EffectChoices | 0x100060e0 | RayTracedHalo | 0x1000d2a0 |
| EnvData | 0x10006510 | SearchLightEffect | 0x1000d810 |
| FadeObject | 0x10007370 | SelfColor | 0x1000e9a0 |
| Flag | 0x10007a60 | SensorData | 0x1000ef60 |
| Focusable3DObj | 0x10007fe0 | ShellManager | 0x10010590 |
| Fog | 0x10008b80 | ShiftTexture | 0x10010bc0 |
| FollowParent | 0x10008e60 | SM_WatchMan | 0x100111c0 |
| GenControl | 0x10009360 | UnitMark | 0x100116b0 |
| InteriorLight | 0x10009e20 | VisibleUnderWater | 0x10011f80 |
| Label | 0x1000a290 | WatchMan | 0x10012180 |
| | | WaterInteraction, WaterReflection | 0x10012c60, 0x10013040 |

* There are 34 TUs with `__FILE__`. Rich counts 47 C++ objects: 13 more are TUs without
  `__FILE__`, CRT and placeholders. AimCannon, BirdCtrl, Blend, ClipPlane and others are known
  only from their headers.
* TRuntime.h is attested as `e:\...\src\sh3controllers\../Utils/TRuntime.h`, i.e. included
  relative to the TU as `#include "../Utils/TRuntime.h"`.
* Exports: four TRuntime `rtClass` (CShellUserData configurator, CRadarView, CSensorData,
  CSensorStation).

## Phantom imports (open)

* Rich Import0 is 339 against 274 real imports. The hint/name table keeps the DLL name string
  `MSVCP71.dll` after MSVCR71's names, so the objects used STL and some phantoms are MSVCP71
  imports.
* First pass: all 65 are modelled as MSVCP71 imports with FITTED names
  (`layouts/sh3controllers_phantoms.json`). This fixes the hint/name table and the `.rdata` size.
* `tools/cb_phsearch.py` (coordinate descent over per-DLL counts and positions under the
  linkorder qsort model) has not found an exact split; its best is 55 model mismatches. The
  phantoms are probably spread over several positions per DLL.
* `.reloc` VirtualSize needs 757 discarded-COMDAT relocations (FITTED count). The from-source link needs 402
  (rb pass): its compiled objects already bring some of the relocations the hybrid's blob lacks.

## Fitted, not recovered

* The harness's 65 phantom import names and their DLL; the 757 relocations; the transplanted Rich
  header.
* From-source link: the `.reloc` ballast (rb pass, `RELOC_BALLAST = 402`, refit to 403 in the rsw pass, in `layouts/sh3controllers_src.py`,
  `SCSRC_BALLAST` overrides it). It is a dead-code relocation stand-in, not recovered code: one unreferenced
  rdata COMDAT in SC_Phantoms.obj with 402 DIR32 relocations to itself. /OPT:REF drops it, but link 7.10 has
  already reserved 2 bytes of `.reloc` per relocation, as it did for the original's discarded COMDATs. The
  count is tuned to the original's `.reloc` VirtualSize (0x3184) and must be refitted when compiled code gains
  or loses relocations.
* Source: the class names `MipMapBias`/`MipMapBiasClass` and `SafeAsin` are not attested
  (only the four exported runtime classes have names). The same holds for every class name of
  the second pass that is not an ExportClass string (`...Class`, `IntLightEnv`, `FogParams`),
  all member names, `g_pStoppedRender`, `TransformPoint`.
* `InteriorLight.h`: `__forceinline` on `InteriorLight`'s copy constructor (the original `Clone`
  inlines it, a plain in-class body is called) and on `~InsertLight` (the original `??_G` inlines
  it; no other use of the destructor was found).
* Third pass: every class/member name except the ExportClass and property strings
  (`MinRenderDim`, `ClipPlane`, `SelfColor`, `CityLights` are attested as class names only through
  them); `g_fLumR/G/B`, `g_ClipPlaneTexels` (name and element type of the 12 bytes at 0x1001f118),
  `g_MinDimClass`, `g_InsertLight`, `SelfColorEntry`, `SelfColor::s_pVariables`, `SetVariables`;
  the `ClipPlane.cpp` file name; `__forceinline` on CityLights' copy ctor and ClipPlane's ctor.
* Fourth pass: every class/member/global name except the ExportClass and property strings and
  the file names `Label`, `Lod`, `LookAt`, `Caustics`, `ConfigureBumpMap`, `EffectChoices`
  (attested by `__FILE__`, `LookAt.h` included; `LookAt.cpp` is not attested); `LABEL_BASECLASSID`
  (0x334CE3DB, only in Label::IsKindOf); the helper classes `LabelIniFile`, `LodCamera`,
  `EffInstanceProp` (local vtable copies, see the fourth pass); `__forceinline` on `~Lod`,
  `~Caustics` and both EffectChoices constructors; `BumpParams` field names (`BumpMap.h`).
* Fifth pass (helper): every class/member/global name except the ExportClass, property and action
  strings and the attested file names; the file names `AimCannon.cpp`, `BirdCtrl.cpp`, `Blend.cpp`,
  `EnvMap.cpp`, `FloatingObject.cpp`, `UnderWaterObj.cpp` (their headers are attested), `UnitMark.h`,
  `DialCore.h`; DialCore.h itself (a copy of part of the act's `Gui\Dials.h`, `#line` for
  `__FILE__`); the FITTED views `CannonGunCtl`, `WaveField`, `SMOwner`, `IWatchMan` (slot names from
  the actions); `LocalPixelShader` (local vtable copy); `__forceinline` on `~CDial`, `~Dial`, Flag's
  copy ctor, ShiftTexture's ctors, `~CUnitMark`, WatchOfficer's ctors, WaterInteraction's ctors and
  `~WaterReflection`; the global names chosen for the .bss order (`g_Environment`,
  `g_GenHeightControl`, `g_WatchOfficer`) and the explicit `= 0` of Dial's globals; the STUB bodies;
  the placeholder TUs RadarView.cpp and SensorData.cpp; `SC_Phantoms.obj` of the from-source link.
* scs pass: the header names `RadarView.h` and the `.cpp` name `ShellCounter.cpp`; every new class,
  member and helper name (`IRadarFont`, `RadarRange`, `RadarContact`, `SensorSector`, `SectorGroup`,
  `AngleDiff`, `WrapAngle`, `g_nSensors`, `ShellCounterClass`, `IsHostileSide`, `BirdState` and its
  fields, `BirdUnitGrid`, `BirdUnitList`, `FindBirdGroup`, `FindBirdUnit`, `BirdAhead`, `g_pBirdRoot`,
  `g_fBirdNear2`, `g_fBirdRepel`, `CannonGunView`, `m_pSight`, `WatchSign`, `Turn`, `g_nWaterState`...);
  `__forceinline` on `SectorGroup`, `AngleDiff` and `~ShellCounter`; the `#line // LAYOUT` directives and
  include placements listed in the scs pass.
* `FollowParent.cpp`: the `float *t` alias for the translation copy (it keeps the load/store
  order) and the copy loops.

## literal_scan pass (2026-11-04)

`tools/literal_scan.py sh3controllers`: 1 -> **0** suspects. Lod::BeforeRender (STUB): the
threshold is 0.017453292f (0x3c8efa35), not 0.0174533f. Residues unchanged (from-source 139,815).

## gap2 annotations (2026-11-04)

`tools/gap2_unannot.py`; 16 exact matches annotated (end of each TU), all MATCH: SensorData's six TRuntime
members of CSensorData/CSensorStation, the `??_H` iterator 0x10001320 (BirdCtrl; SelfColor's copy folds into
it), `asin(float)` 0x1000b850 (MipMapBias; MoveCannon's folds into it), and the `$E` initializers of BumpMap
($E7), Caustics, ClipPlane, InteriorLight, Lod (2), SM_WatchMan and SpecularMask.  Hybrid **485** spliced
(`MATCH_MIN` = `SPLICED_MIN` = 485), residue 813 unchanged; from-source link unchanged.
Not annotated: BumpMap's `$E1`/`$E4` (0x10013eb0/0x10013ef0, the sVertexProgram/sPixelShader globals): exact
bytes, but sh3match infers the globals 0x58/0xd0 bytes off from a DIFF function of the TU and reports a
relocation error (open; the same as Particles' ParticlesProgram).

## scs2 pass (2026-11-09): the remaining STUBs

From-source link: 135,168 -> **143,360** bytes, `.text` 0x11bdb -> **0x1391b** (original 0x13b0b: 496 bytes
short), imports missing 11 -> **0**, residue 138,820 -> **124,597** (`test_relink_sh3controllers_src.py`
RESIDUE_MAX 125,500).  Hybrid: **492** MATCH, 492 spliced (38,413 bytes, 2,212 relocations), residue 813
unchanged (MATCH_MIN = SPLICED_MIN = 492).  `literal_scan.py sh3controllers`: 0 suspects (BumpMap's degree
factor is 0.017453292f, as Lod's).  No shared engine header was edited.  New tools: `scs2_sizes.py`
(per-function size gaps from the sh3match reports: ours against the original's extent), `scs2_show.py`
(sh3match --show of one function, only the differing lines).

| TU | function | result |
|---|---|---|
| WaterInteraction | Action 0x10012ef0 (332) | MATCH: the world height of the owner against the previous frame's (`m_fLastY`, was `m_n44`); stops the particle generators, clones `CreateObject`, deletes the owner |
| RayTracedHalo | BeforeRender 0x1000d4e0 (816) | DIFF, size exact: faces the camera (local and world matrices saved and restored in nested loops), ray traced through `sObject::rtp` with `IsHaloObstacle` as filter; `g_HaloDir` (0x1001f600); a local `sRayTracingParams` view as in SH3Collisions |
| Flag | SynchroMesh::Action 0x10007770 (452) | MATCH: a private geometry over the shared source, the drawlist and `SynchroData` of the root geometry (`m_pObj` is an `sGeometry`) |
| Flag | Flag::Action 0x10007a60 (860) | DIFF (852): the shared flag geometry `g_pFlagGeom` (0x1001f3bc, an sAutoList head), `g_nFlagFrame` (.data 0x1001f120 = -1; ClipPlane's texels are 8 bytes, not 12), wind from the sea (+0x3D0/+0x3E8), fast reciprocal of dt; defined before SynchroMesh::Action (EngAlloc line 69) and emitted at the end because it calls the later `VecLerp` |
| UnitMark | BeforeRender 0x10011a90 (1113) | MATCH: the mark quad; the zero tails of the four sPoints are `memset(&p.su, 0, 24)` (codegen-recipes item 17); `m_fWaterY` (+0x158) = `__max(m_fWaterY, GetHeight())` |
| Focusable3DObj | HitTest 0x100085e0 (1143) | MATCH: `float HitTest(sCamera *, float *pt, bool draw)` (slot 16): the click on the bounding-box face, returns 10 * ray t |
| BumpMap | Action 0x10003930 (1232) | DIFF (1158): per-vertex tangent colours in geometry+0x64 (`Transform3D basis` on the face), the drawlist, the materials' tex-env; light angles to a vector |
| BumpMap | BeforeRender 0x10003e00 (1091) | DIFF (1198): pixel shader constants (ambient/parallel/back light from the camera's lights 0xD/0xE), vertex program constants c0..c7 |
| BirdCtrl | `??_G` 0x10003220 / 0x10003240 | MATCH (annotated): the local `sMaterial`/`sGeometry` vtable copies |

Findings:
* **Row pointer for the x87 operand order.** `float *m = obj->parent->world.m[1]; y = t[2] * m[2] + ...`
  gives the original's `fld t / fmul m`, where every spelling through `obj->parent->world.m[1][k]` was
  canonicalised to `fld m / fmul t` (WaterInteraction).  A lead for ClipPlane::BeforeRender and
  EffectChoices::Action, whose DIFFs are this operand order (not tried).
* **Nested loops are not unrolled, a single loop of 3 is:** the save/restore of two 3x3 matrices is
  `for i for j` (RayTracedHalo); with the j-body written out cl unrolled i too.
* **Local vtable copies of sGeometry and sMaterial:** the original stores 0x100156e0 / 0x100156b4 after the
  imported constructors (BirdCtrl, Flag, RadarView, SearchLightEffect, UnitMark).  FITTED: `LocalGeometry`
  and `LocalMaterial` (SH3CtlCommon.h, `__forceinline` constructors; without it Flag::Action calls the
  constructor).  BumpMap.cpp's two constructors are written with several statements per line so that
  Action's EngAlloc keeps line 140 (a layout device, like the `#line` directives).
* retscan (`tools/retscan.py`): of the four sh3controllers hits, BumpMap/UnitMark were the STUB extents and
  HitTest returns a float now; the remaining one, `CDial::SetAngle` (orig `[0]`), is noise: the function
  returns a float in st0 and the eax write is not the return value.
* Item 20 (register near misses): applied only inside the new bodies (WaterInteraction: `p = obj` before
  the Clone call gives the original's esi); no other near miss was taken in this pass.

Open: BirdCtrl UpdateFlock (2032/2455) and Action (1916/2236) are short and both constructors 156 bytes long
(the `BirdState` array initialisation reaches disp32 offsets; the original's stores stay within disp8);
BumpMap's two DIFFs; Flag::Action's `dt` clamp (the original's else arm stores `dt` back, 8 bytes);
RayTracedHalo's frame slots (o/c/x/y) and the `rtp.dir` copy scheduling.

Fitted, not recovered (scs2 pass): `LocalGeometry`, `LocalMaterial`; `m_fLastY`, `m_fWaterY`, `g_HaloDir`,
`VecCopy`, `g_nFlagFrame`, `g_pFlagGeom`, `BumpByte`, every local name of the new bodies; the
multi-statement lines of the BumpMap constructors; the local `sRayTracingParams` definition in
RayTracedHalo.cpp.

## scs3 pass (2026-11-10): BirdCtrl's flock, Focusable3DObj, Flag

From-source link: residue 124,597 -> **116,625** (`test_relink_sh3controllers_src.py` RESIDUE_MAX 125,500 ->
117,500); `.text` 0x1391b -> **0x13b1b** (original 0x13b0b: 16 bytes long, was 496 short).  The file is still
143,360 bytes: `.reloc` is 0x2e60 against 0x3184 and ends below 0x3000 (FileAlignment 0x1000), i.e. the from-source
link lacks the original's discarded-COMDAT relocations (the hybrid's FITTED 757); `.text` alone no longer limits the
size.  Hybrid: **501** MATCH, 501 spliced (41,077 bytes, 2,261 relocations), residue 813 unchanged (MATCH_MIN =
SPLICED_MIN = 501).  `literal_scan.py sh3controllers`: 0 suspects.  `retscan.py sh3controllers`: only the known
`CDial::SetAngle` noise.  No shared engine header was edited.

| TU | function | result |
|---|---|---|
| BirdCtrl | both constructors 0x10002500 / 0x10002760 | MATCH (were 156 bytes long each): `BirdState`'s constructor initialises pos and dir through an inline `VecInit(v, x, y, z)` (pointer parameter).  With plain stores (any order, initializer lists, loops, memset) the ten inlined element constructors are scheduled with disp32 offsets; a 3-vector class with an (x, y, z) constructor gives the same code as `VecInit` |
| BirdCtrl | SyncPositions, GetCenter | MATCH: `VecCopy(m_Birds[i].pos, o->local.t)`, `VecAdd(c, o->local.t)` (the `add reg, 0x5c` of the original is the copy temp of an inlined pointer parameter) |
| BirdCtrl | Scatter | MATCH: `(int)(10.0 * (Random32() * 2.3283064365386963e-10))` (otherwise cl folds the two constants) and `VecInit(o->local.t, x, y, z)`, `VecCopy(m_Goal, at)` |
| BirdCtrl | FindBirdUnit, BirdAhead, FindBirdGroup | thiscall members (the callers pass `this` in ecx, callee pops); FindBirdUnit MATCH: the controller `e->[0xC]` is read again after IsKindOf, `VecSub(d, u, p)` and `d[1]*d[1] + d[0]*d[0] + d[2]*d[2]`; BirdAhead MATCH; FindBirdGroup 228/231 (DIFF) |
| BirdCtrl | UpdateFlock 0x10001680 | DIFF, 2032 -> 2424 of 2455 bytes (sim 18% -> 51%): rewritten with the helpers (VecSub/VecMul/VecAdd/VecSubFrom/VecScaleBy/VecSum, named temp arrays so the dead-store pattern of the original appears: `n * f` and the two `dir * w` products go to different arrays).  Findings: the separation is added to **and subtracted from bird i** (`a.sep += s; a.sep -= s`, the original never pushes bird j away); the repulsion threshold is `w - (1 - 0.8)` (constant 0x3e4ccccc); the sea test is `y <= 2.1`; the pitch branches are climb / `v[1] < -0.01` dive / else decay (the decay was the middle branch); `c -= 0.7` is kept for the turn rate; the unit loop re-reads `e->[0xC]` and copies the unit position (`VecCopy(p, u->local.t)`) |
| BirdCtrl | Action 0x10002960 | DIFF, 1916 -> 2237 of 2236 bytes (sim 16% -> 47%): the Scatter path makes the ten birds visible (`visible = 1`, `+0xb0 = 1`: missing before); the mode handling is a `switch` (case 0, 1, 2 in the original's block order, `goto circle`), the circle offset is `VecInit(c, 20 sin a, (sin a + 1) * 2, 20 cos a)` + `VecSum(m_Goal, c, player)` in GetCenter's array, `dt *= 6` is stored back before UpdateFlock, the final loop uses `VecInit(b.dir, m02, m12, m22)`, `VecMul`/`VecAdd`, `VecCopy` |
| BirdCtrl | globals | the previous/current position copies are function-local statics of Action (they follow the TU's `.bss`: 0x1001f1ac/0x1001f1b8); `g_fBirdRepel` is a dynamic initializer (`Inv(1 - 0.8)`, 0x40a00001); names chosen for the `.bss` order (cl-data-order.md): `g_BirdClass` (was `g_BirdCtrlClass`), `g_fBirdDist2` (was `g_fBirdNear2`).  `.bss` now 0x184 root, 0x188 class, 0x1a4, 0x1a8 as the original |
| Focusable3DObj | CreateInstance 0x100084c0 | MATCH (42 -> 85 bytes): `__forceinline` on the (list) constructor (FITTED, the known in-class constructor case) |
| Focusable3DObj | RayPlane 0x10008520 | MATCH: the result `r = d == 0 ? 0 : FLT_MAX` set first, one copy of p, one return (cl duplicates the tail) |
| Flag | Action 0x10007a60 | DIFF, 852 -> 862 of 860 (same 16-byte slot): the `dt` clamp is a new variable in dt's slot (`float k = 1 < dt ? 1 : dt;`: the else arm stores dt back, as the original); the fast reciprocal is 2 bytes longer than the original's (`mov ecx, 0x7ef0d000 / sub ecx, eax`) |

Not changed: BumpMap (Action 1158/1232, BeforeRender 1198/1091), RayTracedHalo's frame slots, ClipPlane::BeforeRender
and EffectChoices::Action.  The row-pointer forms (`float *t = obj->world.t;`, a pointer to the plane normal) do not
give the original's x-term operand order in ClipPlane (sim 93% at best); both functions have the original size.

Tool notes: `scs2_show.py` and `scs_m.py` take `SCS_REP_DIR` (a private report directory).  A scratch copy whose
project path has the live path's length (51 characters) keeps `.rdata` at the live size, so its residue is within
~100 bytes of the live one.  Git Bash turns a `//`-prefixed argument (`"// FUNCTION: ..."`) into a path unless
`MSYS_NO_PATHCONV=1`.

Open: UpdateFlock (31 bytes short: the original keeps the unit distance and the doubled radius in memory and `n[1]`
in st across the radius test; the frame is 0x70 against 0x74; `0x2DD7AA04` is held in ebp in the original, the
FindBypID import in ours), Action's register choice (the geometry `new` result and the import cache), FindBirdGroup;
BumpMap's two DIFFs; RayTracedHalo's frame slots; ClipPlane/EffectChoices operand order; the from-source `.reloc`.

Fitted, not recovered (scs3 pass): `VecInit`, `VecCopy`, `VecAdd`, `VecSubFrom`, `VecSub`, `VecSum`, `VecMul`,
`VecScaleBy` (names and the decision that they are inline functions rather than a vector class: both give the same
constructors), `BIRD_REPEL`, `Inv`, the names `g_BirdClass`/`g_fBirdDist2` (chosen for the `.bss` order), the statics
`prev`/`cur`, the member form of FindBirdGroup/FindBirdUnit/BirdAhead (attested only by the calling convention), the
`k` variable of Flag::Action, `__forceinline` on Focusable3DObj's constructor, the `r` variable of RayPlane, every new
local name.

## rb pass (2026-11-10): the from-source `.reloc`

From-source link: 143,360 -> **147,456** bytes (the original size), `.reloc` VirtualSize 0x2e60 -> **0x3184** (= original),
residue 116,625 -> **112,524**.  `layouts/sh3controllers_src.py` adds a FITTED ballast to SC_Phantoms.obj: one
unreferenced rdata COMDAT with `RELOC_BALLAST` = 402 DIR32 relocations (`SCSRC_BALLAST` overrides it; the device of
es_actblob's `reloc_ballast`, used by the EnvSim/SH3Collisions/Multiplayer from-source links). link 7.10 reserves 2
bytes of `.reloc` per DIR32 relocation of its inputs, discarded COMDATs included, so the ballast stands for the
relocations of the original's dead code (see "Fitted, not recovered").  Fit: 400 gives 0x3180, 402 gives 0x3184, 404
gives 0x3188.  `test_relink_sh3controllers_src.py`: new `test_file_and_reloc_size` (file size and `.reloc`
VirtualSize equal the original's), RESIDUE_MAX 117,500 -> 113,000.  Hybrid unchanged (501 MATCH, residue 813).
Refit the ballast when compiled code gains or loses relocations (the new test fails then).

Item 32 (x87 doubles) does not apply to ClipPlane::BeforeRender or EffectChoices::Action: neither keeps a scalar on
the x87 stack.  Their DIFFs are the operand order of one product (ClipPlane: `fld t / fmul n` for the x term) and the
term order of the three dot products (EffectChoices: the original evaluates `m1*l1 + m2*l2` first, then `m0*l0`).
`double` locals, `(double)` casts, parentheses, every term order, member access (`m_Plane.x`) and a row pointer all
give the same code (cl canonicalises the expression); not changed.  `literal_scan.py sh3controllers`: 0 suspects;
`retscan.py sh3controllers`: the known `CDial::SetAngle` noise.

Fitted, not recovered (rb pass): the `.reloc` ballast and its count.

## rsw pass (2026-11-10): codegen-recipe sweep, smallest diffs first

Hybrid: **501 -> 532** MATCH, 532 spliced, residue 813 unchanged (`MATCH_MIN` = `SPLICED_MIN` = 532).  From-source link:
residue **112,524 -> 108,210** (`test_relink_sh3controllers_src.py` RESIDUE_MAX 113,000 -> 109,000).  **`.reloc` ballast refit
402 -> 403** (`layouts/sh3controllers_src.py`): the compiled objects now bring one DIR32 relocation fewer (`.reloc` was 0x3182 with
402; 403 gives the original's 0x3184 and 147,456 bytes again).  No MATCH lost (`cps_count.py --cmp`).  `literal_scan.py`: 0 suspects;
`retscan.py`: the known `CDial::SetAngle` noise only.  No shared engine header was edited: the three new defines are existing opt-ins
(build.json).

**build.json (existing opt-ins):**
* `TRUNTIME_CFG_ALL_FIRST`, `TRUNTIME_ACCEPT_EXPR` (Utils/TRuntime.h, CameraBehavior's): the ShellUserData configurator ctor
  0x100107f0 and Accept 0x100108c0 MATCH.
* `KERNEL_CTL_DTOR_SPEC=__declspec(noinline)` (Kernel.h, codegen-recipes item 1): the configurator dtor 0x10010ad0 MATCH.  Evidence that
  it is right for the whole plugin: the original never loads `__imp_??1sController@@UAE@XZ` (IAT 0x100152e4) into a register (21
  `call [..]`, 2 `jmp [..]`, 0 `mov r,[..]`).  It flipped two item-11 ordinal ties (spill-slot swaps) in the class constructors of
  EnvData (0x10006510) and SearchLightEffect (0x1000d810); both are pinned again (FITTED, first line of the TU): EnvData a literal
  pin of the constructor's 79 literals plus 44 typedefs (window 40..48 of 64), SearchLightEffect 37 typedefs (window 31..43).

| TU | function | fix (FITTED unless noted) |
|---|---|---|
| SensorData | Action 0x1000f5b0 | `m_fPrev = m_fAngle = Min` (item 18: the leftmost target is stored last; the original stores +0x84 first); natural |
| SensorData | InBearing 0x1000f710 | `a >= Min` for `!(a < Min)` (`test ah,1 / jne`; item 51) |
| SensorData | Sweep 0x1000f760 | `inline` WrapAngle (item 39 non-LTCG: `this` in esi across the calls; 103 -> 38 instructions), the search loop's local `a` per iteration, `>=`, `m_fPrev = m_fAngle = Min`, `m_fPrev = m_fAngle; float a = m_fAngle;` |
| SensorData | GetSweep 0x1000f990 | `!(m_fStep < m_fTotalArc) ? true : false` (`mov al,1 / xor al,al`) |
| SensorData | RotateToTarget 0x1000f9f0 | the direction is an `int` computed before Sweep and compared after (edi), not the float difference (natural; 257 -> 219 bytes = original) |
| SensorData | SetAngle 0x1000fad0 | `if (m_nBearing > 0) { int n = m_nBearing; ...` (the original copies the count, `mov edx, eax`) |
| SensorData | UpdateObject 0x1000fcc0 | `target->local` re-read at each use (item 31) |
| SensorData | SetFlags 0x1000fd10 | the `!(f & 1)` arm first |
| RadarView | DrawProfile 0x1000c800 | one counter per loop (item 47: the second lives in a dead argument slot); natural |
| RadarView | InRange 0x1000cb00 (RadarView.h) | nested positive test, `return 1` first (item 37) |
| UnitMark | Action 0x10011800 | `in[0x5BC] > in[0x1BC]` (item 51 operand order) |
| GenControl | GenHeightControl::Action 0x100095a0 | `p[1] > m_fMax` (item 51) |
| ShellCounter | IsHostileSide 0x100102a0 | one `||` test (natural) |
| ShellCounter | Action 0x10010320 | `inline` IsHostileSide (item 39: `m_pRoot` in ebx across the call) |
| ShellManager | configurator ctor, Accept, dtor | the build.json opt-ins above |
| MoveCannon | both ctors 0x1000b9f0 / 0x1000baa0 | statement order (greedy move-one search; `m_b7D = false` later) |
| Lod | copy ctor 0x1000ab20 | `for (i < 3) m_LastDir[i] = 100.0f;` after `m_bInit = false;` (natural) |
| ShiftTexture | Clone 0x10010e50, CreateInstance 0x10010eb0 | copy ctor: a copy loop over USpeed/VSpeed/+0x4C and a descending zero loop; list ctor: zeros through pointer locals (item 55) |
| Flag | ctor 0x100079d0, Clone 0x10007dc0 | the +0x50 vector zeroed through `float *v` (`v[2]`, `v[1]`, `v[0]`; item 55) |
| Caustics | ctor 0x100044a0 | `float *p = m_LastPos; p[0] = p[1] = p[2] = 0;` (item 55) |
| WaterReflection | ctor 0x10013490 | the normal through `float *n` (item 55) |
| WaterReflection | copy ctor 0x10013220 | the plane (normal + clip, 16 bytes) copied as one struct `WRPlane` (item 30), `m_pSea` before `m_pTexture = 0` |
| SearchLightEffect | ctor 0x1000da60 | `m_pSea = sea && sea->GetClassID() == SEA ? sea : 0;` (Flag's form, natural) |
| SearchLightEffect | copy ctor 0x1000db30 | statement order (two greedy rounds) |
| WatchMan | WatchOfficer::Clone 0x10012710 | **logic fix**, see below |
| WatchMan | WatchMan ctor 0x100127d0 | +0x44..+0x64 as member initializers: the original stores them before the `Transform3D` member's constructor call (natural) |

**Logic fix.**  WatchOfficer's copy constructor (inlined in Clone 0x10012710) does not copy `m_pSocleUZO`/`m_pSpeakingTrumpet`: the
original stores `mov dword ptr [esi+0x44], 0` and `mov dword ptr [esi+0x48], 0` with no load from `other` (ours loaded `[edi+0x44]` /
`[edi+0x48]`).  A clone resolves both again (Action).

Improved, still DIFF: GenSpeedControl::Action 0x10009c00 166 -> 80 byte diffs (`i >= 6` in both loops; `shr` = the square-root bit trick
on an `unsigned`, a sign-insensitive reading since the argument is a squared length; `v > m_fMin` and `v >= m_fMax` with the other arm first,
from the `test ah,41h / jp` and `test ah,1 / jne` blocks; the squared length's operands re-read through a second spelling (FITTED, item 5)).
Open there: the record IV is based at the record's last float (+0x64) in both loops (ours +0x4C/+0x54 for every pointer and index form
tried) and the `0x39, 0x38, 0x37` term order.  WaterReflection::Action 65 -> 34 (the parent walk through `sObject **p = &obj->parent`,
the bool copy `FLD(bool, obj, 0xB0)`; open: this/obj in ebp/edi against ours esi/ebp).

Dead ends (tried, no change):
* SelfColor `??_G` 0x1000eec0 (push before the vptr store) and Action 0x1000ecc0 (eax/ecx/edx rotation in the refcount block, the
  global loaded before `m_nVariable`): six destructor spellings (reordered, comma expressions, a reference), ten Action variants.
* Label::FindLabel 0x1000a470 (the "No" copy's byte load before `mov ecx, ebx`): `memcpy(.., 3)`, a pointer local, `strcat`, `&key[len]`;
  the 0..63 typedef sweep is flat (not an ordinal tie).
* Focusable3DObj copy ctor 0x10008290 (the inlined memcpy's count register edx/eax): seven size spellings, `memmove`; flat sweep (the
  Particles copy ctors' case, item 40).
* CSensorData::Rotate 0x1000f660: the original has three unmerged `m_fTarget = m_fAngle; return` tails (171 bytes, ours 137-147); per-branch
  returns, swapped arms and a ternary all merge (item 35).
* BumpMap list ctor 0x10003810: every store through a `BumpParams *` local 67 -> 51, the vptr store still late; not applied.
* ClipPlane::BeforeRender, EffectChoices::Action: not retried (rb pass).

Tools (scratch, removed): a greedy move-one statement search for lines and for the `;`-separated statements of one line (headers
included), a header-variant runner around sh3match, the 0..63 typedef / literal-pin sweeps through `cb_try.py`.

Fitted, not recovered (rsw pass): the EnvData literal pin and the typedef pins (EnvDataPin*, SlePin*); `inline` on WrapAngle and
IsHostileSide; the statement orders of MoveCannon's two ctors and SearchLightEffect's copy ctor; the loop/pointer-local forms of the
ShiftTexture, Flag, Caustics, WaterReflection and Lod constructors; `WRPlane`; the GetSweep ternary; GenSpeedControl's index view
`sv` and the second operand spelling; the `.reloc` ballast count 403.

## sw2 pass (2026-11-10): second recipe sweep

Hybrid: **532 -> 535** MATCH, 535 spliced, residue 813 unchanged (`MATCH_MIN` = `SPLICED_MIN` = 535).  No MATCH lost
(`cps_count.py --cmp`: gained EnvData 0x10006d40, RadarView 0x1000c9c0, SensorData 0x1000fea0).  From-source link: residue
**108,210 -> 112,697** (`test_relink_sh3controllers_src.py` RESIDUE_MAX 109,000 -> 113,500): the EnvData copy constructor now has the
original's 360 bytes (it was 352), which takes `.text` from 0x13b0b over a 16-byte boundary to 0x13b1b and shifts every later function
(the from-source function order is not the original's, so the positional residue follows section sizes); the other fixes of this pass
alone give 108,190 with `.text` 0x13b0b.  **`.reloc` ballast unchanged (403)**: `.reloc` is 0x3184 and the file 147,456 bytes.  No shared
header was edited.  `literal_scan.py`: 0 suspects; `retscan.py`: the known `CDial::SetAngle` noise only.  No logic (behaviour) fix this pass.

| TU | function | fix | |
|---|---|---|---|
| EnvData | copy ctor 0x10006d40 | Scale's four floats and BumpScale copied as 16- / 12-byte structs (item 30: the original copies both through `lea` pointers, Patches and the other groups member by member); 352 -> 360 bytes, MATCH | FITTED struct views |
| SensorData | list ctor 0x1000fea0 (in-class) | the scalars (`m_nSensorType(1)`, `m_b4C(true)`, `m_bSkipSweep(true)`, `m_nFlags(3)`, `m_fTarget(0)` added) in the initializer list, the two sector lists zeroed in the body; MATCH (search of the 64 list/body splits: the original stores the owner first and holds the constant 1 in ecx from the start, which only the initializer list gives) | FITTED split |
| SensorData | copy ctor 0x1000ff50 | `memcpy(.., o.m_nBearing * 8)` / `o.m_nElevation`: the original reads the count from `other` (`mov ecx, [ebx+0xa0]`, not `[ebp+0xa0]`); 49 -> 10 byte diffs | natural |
| RadarView | AddContact 0x1000c9c0 | `if (i < 10) { ...; return i; } return -1;` (the original's `jge` to the `or eax,-1` tail; item 37's shape); MATCH | natural |
| RadarView | copy ctor 0x1000cc40 | `if (!m_nRanges) m_pRanges = 0; else { alloc + copy }` (the original falls through to the zero store and `jne`s to the copy); 20 -> 15 diff instructions | natural |
| GenControl | GenSpeedControl::Action 0x10009c00 | `s = (float *)m_Saved + 6` with `s[-6]..s[0]` and `s += 7` in both loops: the record IV is based at the record's last float (+0x64) as in the original; 80 -> 4 byte diffs | FITTED pointer form |
| Lod | Action 0x1000ab80 | the eight corners set through `inline LodSetVec(float *v, float x, float y, float z)`: the original loads y and z on the x87 stack and x through ecx (argument passing into the inlined helper; direct assignments are all integer moves); 202 -> 15 byte diffs | FITTED helper |

Still open there: GenSpeedControl's term order (the original multiplies 0x39, 0x38, 0x37; every flat order gives 0x37, 0x38, 0x39 and
every parenthesised pair gives (0x38, 0x39) inside; operand spellings `g*c` / `c*g` and a 0..63 typedef sweep are flat); Lod's first
corner (the original's `add eax, 0x70` comes before the first x store; helper store orders, bbox spellings, a typedef sweep: no change);
the SensorData copy ctor's two register choices (first EngAlloc size in eax, the second inlined memcpy's count copy in eax: the
Particles copy ctors' case; count spellings, `o.` tests, `++` forms, a typedef sweep: flat); the RadarView copy ctor's memcpy count
copy (the same case) and the eax/ecx rotation after the join.

Dead ends (tried, no change or not applied):
* BumpMap list ctor 0x10003810: the zeros through `float *f = &m_Params.m_fHrzAngle` (f[0..9]) give 12 -> 7 diff instructions, a greedy
  move-one/move-block statement search on that form 6; left: `xor eax,eax` before the vptr store and the `true` constant in cl
  (`mov cl,1` before the 1.0f stores).  An inline `BumpDefaults(BumpParams *)` helper is worse.  Not applied (no MATCH).
* EnvData list ctor 0x10006ee0: the source order is already the original's (the stores follow it); the scheduler hoists the zeros and
  sinks the vptr store.  A greedy toggle search over which float stores go through `float *f = &m_fScaleX` reaches 23 -> 6 diff
  instructions, moving the two zero statements 4; the original materialises the zero in ecx right after the last 0.7f store while eax
  (1.0f) is still live, and no position/form of the two zero statements gives both that and their late stores.  Pin-count sweep 0..63
  flat.  Not applied (arbitrary subset, no MATCH).
* Environment::BeforeRender 0x10007160 (obj in eax, geometry in ecx; ours reuses ecx): obj declared inside the `if`, no local, swapped
  test, early return; EnvData pin-count sweep 0..63 flat.
* SensorData RuntimeClass ctor 0x1000ef60 (the outermost `new`'s null select `xor ebp,ebp / push ebp`, ours `mov eax,ebp / xor eax,eax`):
  the property chain in a `CProperty *p` local passed to ExportClass: no change.
* RayTracedHalo::BeforeRender 0x1000d4e0 (`g_pHaloTarget = obj` stored after `push 1`): greedy statement-order search and every position
  of the store: no better.
* SelfColor, WaterReflection::Action, ClipPlane, EffectChoices, Label::FindLabel, Focusable3DObj copy ctor: not retried (rsw / rb dead ends).

Tools (scratch, removed): a greedy move-one/move-block statement search and a greedy boolean-toggle search around ss_try.compare, a
whole-file multi-replacement variant builder for cb_try, an sh3match-per-variant runner, a side-by-side listing, a from-source residue
and map-delta script.  Note: ss_try.compare masks only values below image base + 0x10000, so for functions that reference .data/.bss
(0x1001xxxx) its diff count is inflated; confirm with sh3match.

Fitted, not recovered (sw2 pass): EnvData's `EnvF4`/`EnvF3` struct views; the SensorData list ctor's initializer/body split; GenSpeedControl's
end-based record pointer `s = (float *)m_Saved + 6`; `LodSetVec`.

Next levers: the memcpy count-copy register (eax vs edx; SensorData copy ctor block 2, RadarView copy ctor, the Particles copy ctors) is the
same open case in three places, worth one focused study; BumpMap list ctor (the `true` constant materialised early in cl); EnvData list
ctor (the early zero register); GenSpeedControl's term order (look for what orders the three re-read products: CSE numbering?).

## Phase B P5 (2026-11-21): functional review

All 40 DIFF functions and the STUB `Lod::BeforeRender` reviewed for behaviour: 3 more MATCH (GenSpeedControl::Action:
the term order above is a two-term temporary; Focusable3DObjClass ctor; the CSensorData runtime-class ctor), the 37 others
FUNC-EQ (`tools/data/func_eq/sh3controllers.json`), Lod::BeforeRender reconstructed. Ten functions behaved differently
and were fixed (MeshAnimation's controller list, MoveCannon's message handling, WatchMan's target release, WaterReflection's
first pass, SearchLightEffect's spot coordinate, ...). Details, the evidence runs (`experiments/p5/cases.sh`) and the
x87 devices: [docs/dll-rebuild/P5.md](../../docs/dll-rebuild/P5.md).
