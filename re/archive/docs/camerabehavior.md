# CameraBehavior.act

**Two links.** The *hybrid* relink (`layouts/camerabehavior.py`) is the original's code and data bytes (blobs) with 369 of ~461 functions (survey count, act-plugins.md; rsw pass) compiled from source and spliced in; its residue (0) says nothing about how much is reconstructed. The *from-source* link (`layouts/camerabehavior_src.py`, fifth pass) uses compiled objects only; its residue (58,927 bytes after the rsw pass; 62,052 after the cbo pass) does.

Steam original `E:\SH3\vanilla\steam\CameraBehavior.act` (86,016 bytes). The GWX copy has H.sie's
hook and is not a target. Ghidra export: `re/analysis/CameraBehavior/` (241 functions; the
`ss_funcs.py camerabehavior` inventory finds 376 functions of its own, 41,466 bytes, 182 of them at
most 48 bytes).

## State (2026-11-03, fourth pass: 17 source TUs, function splice; see "Fifth pass" for the current counts)

* **Relink:** `python re/tools/relink.py re/layouts/camerabehavior.py` is **byte-identical as a
  hybrid** (0 differing bytes: original bytes, with compiled code spliced in; not a build from
  source). Every sh3match MATCH function of the written TUs (270 functions, 21,941 bytes, 1,176
  relocations) replaces its blob bytes. Its relocations come from the compiled object
  (`cb_actblob.ActBlob.splice_tus`, see "Function splice" below). `CB_SPLICE=0` turns this off.
  `layouts/camerabehavior.py` `EXTRA_TUS` adds FollowPathMsgMonitor.cpp to the function splice
  (it has no TUS range of its own).
* **Source:** `src/camera/CameraBehavior/` (the directory is `src\camera\camerabehavior` in the
  `__FILE__` strings). `python re/tools/cb3_status.py` prints every TU's sh3match count and
  relinks once (byte identity and splice count).

  | TU | sh3match | notes |
  |---|---|---|
  | AxisRender.cpp | 11/12 | first pass; BeforeRender: register allocation |
  | AxisRotation.cpp (+ .h) | 27/34 | CAxisRotation, CRuntimeAxisRotation, AxisRotationCfg (TConfiguratorCtl) |
  | CameraEffects.cpp (+ .h) | 13/16 | CCameraEffects, CCameraGlareEffect (TRuntime<..., CRuntimeProps>) |
  | CameraParams.cpp (+ .h) | 19/25 | CCameraParams, CRuntimeCameraParams, CameraParamsCfg |
  | CameraPositioner.cpp (+ .h) | 15/15 | CCameraPositioner (VirtualCameras list of CPosEntry), LocalFromWorld (0x10003990, called by SubFolow) |
  | CommandForward.cpp (+ .h) | 11/11 | CCommandForward; sMessageSweep (CBCommon.h, as in CameraManager.act) |
  | EditObjPos.cpp (+ .h) | 25/26 | EditObjPos (TRuntime<..., sRenderController>), EditObjPosCfg; DIFF: cfg ctor store order |
  | ElasticPendulum.cpp (+ .h) | 15/24 | InvSqrt (0x10004830, first), CElasticPendulum, CMechPendulum, FindController (0x10004be0, used by RestrictedRotation/ShocksCollision) |
  | FollowPath.cpp (+ .h) | 22/25 | exported CFollowPath (+ IFollowPath, IBezierWP, sBezier), MoveToLastChild (0x100052e0), CCameraTarget |
  | FollowPathMonitor.cpp (+ .h) | 19/19 | CFollowPathMonitor and its three SME actions |
  | FollowPathMsgMonitor.cpp (+ .h) | 7/7 | CFollowPathMsgMonitor (0x10006660-0x100067c0); a TU of its own (see below) |
  | FreeMove.cpp (+ .h) | 13/17 | exported CFreeMove; sFindInterface (FullHSweep finder) |
  | HideObj.cpp (+ .h) | 22/22 | CHideObj (the exported rtClass name), HideObjCfg (TRuntime.H by the absolute path) |
  | Optical.cpp (+ .h) | 15/17 | exported COptical |
  | ReportCamera.cpp (+ .h) | 19/21 | CReportCamera, IntroEscape/EscapeIntroNow actions (CActionRegister global), `sInput g_ReportInput` (implicit ctor: the imported-vftable initializer, no Kernel.h change needed) |
  | RestrictedRotation.cpp (+ .h) | 10/13 | CRestrictedRotation (sAutoPointer target) |
  | SubFolow.cpp (+ .h) | 7/9 | CSubFolow (TRuntime<..., sController>, ../../Utils/TRuntime.h) |
  | ShocksCollision.cpp (+ .h) | 28/31 | fifth pass: CShocksCollision, CMechShocksPendulum, ICollisionListener |
  | Spherical.cpp (+ .h) | 11/12 | fifth pass: CSphericalMove : CFreeMove |
  | Springs.cpp (+ .h) | 15/17 | fifth pass: CSpring, CRotSpring |

  The class names come from the export table: `?rtClass@?$TRuntime@V?$TConfiguratorCtl@VCAxisRotation@@...`
  and the other names list every exported controller (CFollowPath, CFreeMove, COptical, CHideObj,
  EditObjPos, CSubFolow, ...). `CBCommon.h` holds the shared helpers: the game camera ID
  `0x775ABC28`, `CamSea` (the sea object embedded at camera+0x2A8, slot 17 = water height),
  `DegToRad`, `FLD`, `CAMERABEHAVIOR_API` and the `ScaleVector` declaration (AxisRotation.cpp).
* **build.json (fourth pass):**
  * **`/Ob2`**, not `/Ob1`. Evidence: non-inline functions defined in a TU are inlined *and* kept
    out of line. CMechPendulum's constructors (0x10004b20/0x10004ba0 out of line, used by
    ShocksCollision, inlined into Clone/CreateInstance) and CFollowPathMsgMonitor's constructor
    (0x10006670, called by FollowPath.cpp, inlined into CreateInstance) show it. No TU lost a
    match. EditObjPos `??_GEditObjPos` (the old "out of line here, inlined there" puzzle) and the
    MsgMonitor CreateInstance now MATCH.
  * `PROPERTY_NOINLINE_CSTRPROP_CTOR` (existing property.h opt-in, as in EventCamera.act): CStrProp
    is called through `[__imp_]`, then the local vftable is stored.
  * `TRUNTIME_ACCEPT_EXPR` (new TRuntime.h opt-in, see ENGINE_HEADERS.md): `TConfiguratorCtl::Accept`
    as one expression. It fixes all four configurators' Accept (+4 MATCH).
* **Exported inline members** of a dllexport class are emitted with the class definition, at the
  *start* of the first object that defines the class. CFollowPath::IsKindOf/SetSpeedCoef
  (0x100052a0) start FollowPath.obj, not the end of ElasticPendulum.obj (ElasticPendulum.cpp does
  not include FollowPath.h: it starts with InvSqrt). CFreeMove::IsKindOf/operator= (0x100067c0)
  start FreeMove.obj, and COptical::GetClassID/IsKindOf/operator= (0x10007cc0) start Optical.obj.
  The TUS ranges in the layout (FollowPath 0x10005320, FreeMove 0x10006920, Optical 0x10007d60)
  start at the runtime class constructors, so they are a few functions late. This matters only for
  the TU splice and a source build. Clone of CFreeMove/COptical is defined after the class
  (`inline ... ::Clone()` at FreeMove.h:26 / Optical.h:27). It is not emitted with the class.
* **TU count:** FollowPathMsgMonitor.cpp is a TU of its own. Its code sits between FollowPathMonitor
  and FreeMove in alphabetical link order, its runtime class initializer comes between theirs, and
  its constructor is out of line. A further TU follows ShocksCollision: 0x1000a3e0-0x1000a870
  (vftable 0x1000ec00), with the "SphericalMove" runtime class (its initializer 0x1000bad0
  derives from CRuntimeFreeMove). It is probably `Spherical.cpp` (the header is attested).
  So there are 20 TUs, and the Rich header's 23 C++ objects are 20 TUs + the CRT + 2 placeholders.
* **Test:** `re/tests/test_relink_camerabehavior.py` checks byte identity, sections, imports with
  hints, exports, MATCH_MIN 324 over the 20 TUs (fifth pass), and SPLICED_MIN 324 (from
  `CameraBehavior_blob_splice.json`, which the blob writes into the relink directory).
* **TU splice (experimental, opt-in `CB_COMPILED=all|TU,TU`):** `tools/cb_splice.py` links whole
  compiled TUs in place of their ranges, with per-TU carving of .text, .text$yc, .text$yd, .rdata,
  .CRT$XCU, .data and .bss. It has fillers, carves for functions not yet written, and a fallback
  to the blob when blob code refers into a TU at an address no compiled symbol names. See
  "TU splice" below. The ranges are the third pass's (see "Exported inline members" above for
  the corrections a source build needs).

## Fifth pass (2026-11-03): ShocksCollision, Spherical, Springs; the from-source link

All 20 TUs exist.  sh3match 324/373 (`python re/tools/cb3_status.py`); the hybrid splices 324
functions (26,144 bytes, 1,364 relocations, 0 not bound) and stays **byte-identical**.  The test
(`test_relink_camerabehavior.py`) checks MATCH_MIN = SPLICED_MIN = 324 over the 20 TUs.

| TU | range | sh3match | notes |
|---|---|---|---|
| ShocksCollision.cpp + .h | 0x10009700-0x1000a3e0 | 28/31 | `ICollisionListener` (vftable 0x1000e968: virtual dtor + 3 `bool f(float *)` slots whose defaults fold into 0x10009700 `xor al,al`); `CShocksCollision : CElasticPendulum, ICollisionListener` (+0x78; "ShocksCollision" 0xFD30B623; `CRuntimeShocksCollision : CRuntimeElasticPendulum`; Coef +0x7C) registers with the collision manager (class 0x36261551 under the owner; its `Message(0x095BC8D4)` answers the manager interface: slot 1 Register, slot 2 Unregister); `CMechShocksPendulum : CMechPendulum, ICollisionListener` (+0x88; "MechShocksPendulum" 0x723C16D7; `CRuntimeMechShocksPendulum : CRuntimeMechPendulum`; Coef +0x8C) finds the interface through `FindCollisionMgr` (0x1000a130, the `sFindInterface` COMDAT of FreeMove.cpp).  It calls the CMechPendulum ctors (0x10004b20/0x10004ba0) and CMechPendulum::Init/Action out of line.  The MechShocksPendulum runtime-class ctor is at line 220 but emitted second.  CShocksCollision::Action matches with an early `if (dt <= FLT_MIN) return;` and a force array; Mech Action and the Mech (list) ctor with the position written through a `float *` (as Springs); the CShocksCollision copy ctor is `__forceinline` (Clone 0x10009950 inlines it).  DIFF: CShocksCollision::OnCollision (0x10009ce0, written from the disassembly), Mech OnCollision/OnExplosion (block layout of the macro clamps: the original skips the zero test on the clamped path) |
| Spherical.cpp + .h | 0x1000a3e0-0x1000a870 | 11/12 | `CSphericalMove : CFreeMove` (0x5C3BA42E; +0xBC min radius, +0xC0 max radius, +0xC4 centre); `CRuntimeSphericalMove : CRuntimeFreeMove` with its ctor inline (the initializer 0x1000bad0 inlines it; no properties); Spherical.h EngAlloc lines 23/41.  Init needs a goto-top loop (codegen-recipes item 6); Action matches only with the subtractions through an inline helper (`SphSub`).  DIFF: the (list) ctor (codegen-recipes item 2) |
| Springs.cpp + .h | 0x1000a870-0x1000af20 | 15/17 | `CSpring` ("Spring" 0x9E84B727; `CRuntimeSpring` has no global object and CSpring keeps sRuntimeInstance::GetRuntimeClass) and `CRotSpring : CSpring` ("RotSpring" 0x3F99E797; `CRuntimeRotSpring : CRuntimeSpring`); `FindNamedRoot` (0x1000a9a0), `SendToHierarchy` (0x1000a9f0, `sMessageSweep`).  CSpring::Action halves dt by recursion (`CSpring::Action(dt * 0.5f)` twice; cl turns the second call into a loop) and integrates with inline vector helpers.  DIFF: CSpring::Action (operand order of one fadd; not an ordinal tie: 64/64 DIFF with 0..63 typedefs at the top of the TU), CRuntimeRotSpring::CreateInstance (item 2) |

Other findings:
* **`/O2` implies `/Gy`**: every function is a COMDAT, so /OPT:REF discards unreferenced ones.
  This is what the phantom imports are, and what the placeholders reproduce.
* `CHideObj`: the exported `rtClass` names the controller `CHideObj`
  (`TConfiguratorCtl<CHideObj, ...>`); HideObj.h/.cpp now use that class name (sh3match unchanged, 22/22).
* sRenderController slot 14 is exported as `?Render@CFollowPath@@...`: its name is **Render**,
  not the client Kernel.h's `BeforeRender`.  build.json defines `BeforeRender=Render` (renames the
  Kernel.h declaration for this project only, no shared-header edit); AxisRender, EditObjPos,
  FollowPath and ReportCamera now spell it Render (sh3match unchanged).

**From-source link** (`layouts/camerabehavior_src.py`, `test_relink_camerabehavior_src.py`): the
20 TUs in alphabetical order plus `Placeholder1.cpp` (dead caller of the 5 Kernel phantoms) and
`Placeholder2.cpp` (dead caller of the CameraManager.act phantom `??1CCameraManager@@UAE@XZ`), the
hybrid's libraries (StateMachine, Kernel, kernel32, property, CameraManager.act, Utils, msvcrt,
oldnames) and a .def that only names the module ("CameraBehavior.act").  No code blobs.  Residue
64,851 bytes (fifth pass end; at the first link 64,856: header 11, .text 40,903, .rdata 19,834, .data 41, .reloc 4,067): the DIFF functions
and above all the emission order (functions shift).  What holds (tested): the file size (86,016),
the section names, addresses and raw sizes, the whole Rich header (Import0 178: the placeholders
reproduce the 6 phantoms; link reports LNK4089 "all references to CameraManager.act discarded"),
the import directory (DLL order, every name and hint), the export module name and every export name.  Does not hold: the section virtual sizes (.text 0xacab against 0xad0b, .rdata 0x5c97
against 0x5cb2, .reloc 0x1902 against 0x19fa), IAT and code positions.  The late TUS starts
(FollowPath, FreeMove, Optical) do not matter for it: the from-source link uses no ranges.  The
hybrid's TUS table now has ShocksCollision 0x10009700-0x1000a3e0 and Spherical
0x1000a3e0-0x1000a870 (only the opt-in TU splice reads it).

## Layout (address map, `tools/cb_actscan.py`)

| range | contents |
|---|---|
| 0x10001000-0x1000b1fa | 18 TUs (below), no padding at the end |
| 0x1000b1fa-0x1000b3c2 | 76 import thunks (Kernel, property, StateMachine, Utils) |
| 0x1000b3d0-0x1000b740 | CRT: `_ftol2` (16-aligned only when an object references `__fltused`), atonexit, `_purecall`/`_CIasin` thunks, crtdll, dllmain, SEH prolog |
| 0x1000b740-0x1000bb50 | `.text$yc`: dynamic initializers (each `rtClass`/runtime class object + atexit) |
| 0x1000bb50-0x1000bd0b | `.text$yd`: atexit destructors |
| .rdata 0x1000c2c8-0x1000f040 | own `.rdata` (after the IAT); CRT scope tables, load config, safe-SEH table, import and export directories follow |
| .data 0x10012004-0x1001207c | `.CRT$XCU` (29 slots + one zero slot) |
| .data 0x10012090-0x100120d0 | own `.data`; `__security_cookie` at 0x100120d0 |
| .data 0x100120d8-0x10012ef4 | own `.bss` (the runtime class objects); the CRT's `.bss` ends the section |

TUs (`__FILE__ .\X.cpp`, link = alphabetical order; each starts with its runtime class
constructor):

| TU | range | TU | range |
|---|---|---|---|
| AxisRender | 0x10001000-0x100014d0 | FollowPathMonitor | 0x100060d0-0x10006920 |
| AxisRotation | 0x100014d0-0x10002500 | FreeMove | 0x10006920-0x10007710 |
| CameraEffects | 0x10002500-0x10002b60 | HideObj | 0x10007710-0x10007d60 |
| CameraParams | 0x10002b60-0x10003700 | Optical | 0x10007d60-0x10008630 |
| CameraPositioner | 0x10003700-0x10003e60 | ReportCamera | 0x10008630-0x10008db0 |
| CommandForward | 0x10003e60-0x100041d0 | RestrictedRotation | 0x10008db0-0x10009700 |
| EditObjPos | 0x100041d0-0x10004860 | ShocksCollision | 0x10009700-0x1000a3e0 |
| ElasticPendulum | 0x10004860-0x10005320 | Spherical (no `__FILE__`) | 0x1000a3e0-0x1000a870 |
| | | Springs | 0x1000a870-0x1000af20 |
| FollowPath | 0x10005320-0x100060d0 | SubFolow | 0x1000af20-0x1000b1fa |

* The Rich header lists 23 C++ objects: these 18 TUs, the CRT's C++ object, and probably
  Spherical.cpp/FollowPathMsgMonitor.cpp (their headers are attested, their `.cpp` files have no
  `__FILE__`) and placeholders.
* `tools/cb_tus.py camerabehavior` lists each function's `.rdata`/`.data` references and its
  `__FILE__` user, which is how the TU boundaries above were found.
* **Two TRuntime.h spellings:**
  * `../../Utils/TRuntime.h` (CameraEffects, EditObjPos, SubFolow). build.json `/I ../../Utils/`.
  * `e:\ubi_projects\...\src\utils\TRuntime.H` (AxisRotation, CameraParams, HideObj). These TUs
    have to include it by that absolute path, because one `/I` list cannot produce both strings.
  * Experiment: cl names a header included relative to the TU as
    `<abs dir>\../../Utils/TRuntime.h`, so a relative include gives neither string.
* `TransformPoint` (0x100010c0, cdecl `out = tr * v`) is defined in AxisRender.cpp and called
  from FreeMove, ShocksCollision and Springs, so it is declared in CBCommon.h.
* **`sInput` vftable import:** ReportCamera's dynamic initializer (0x1000ba20) is
  `mov eax,[__imp_??_7sInput@@6B@]; mov [0x10012620],eax`. It is the implicit default
  constructor of a global `sInput` (ReportCamera.cpp `g_ReportInput`; Kernel.h's client sInput
  declares no constructor). No Kernel.h change was needed.
* The vftable of AxisRenderClass points at 0x10004b00 (ElasticPendulum) for `??_G`: ICF folds
  every CRuntimeProps-derived runtime class's deleting destructor into one survivor.

## Relink harness (tools/cb_actblob.py)

`ActBlob` turns the plugin's own address ranges into one COFF object:

* **References:**
  * every base relocation becomes a DIR32 to an `__imp_` symbol, a CRT name, an import thunk's
    code symbol, a blob symbol or a peer blob's symbol;
  * every rel32 call or jump leaving the blob becomes a REL32 relocation;
  * the exports are defined at their addresses and listed in a `.def`, which carries the export
    directory's module name.
* **Modelled for this image (all needed for byte identity):**
  * Library order StateMachine, Kernel, kernel32, property, CameraManager, Utils, msvcrt,
    oldnames. This gives the import descriptor order.
  * Reference order = the original hint/name table order (`layouts/camerabehavior_pull.json`
    from `iatfit.py --hint-name`). This gives the load order and, with the phantoms, the IAT
    qsort.
  * **Phantom imports:** Rich Import0 is 178 against 172 imports. The hint/name table keeps the
    DLL name `CameraManager.act`, so one phantom is a CameraManager.act import. A search over
    phantom counts and positions under the linkorder qsort model (`tools/cb_iatsearch.py` for
    the CameraManager block; the general form is `tools/cb_phsearch.py`) gives exactly the
    original IAT with 5 Kernel phantoms loaded right after `??1sRefTarget` and 1 CameraManager
    phantom after property's last import. The names are FITTED.
  * `__fltused` referenced by the blob, as compiled float code does. This pulls the member that
    makes `_ftol2` 16-aligned (without it, `_ftol2` lands 12 bytes early).
  * `.reloc` VirtualSize: link.exe sizes `.reloc` from all relocations, including those of
    discarded COMDATs. A dummy discarded COMDAT with 329 DIR32 relocations reproduces it (FITTED
    count).
  * POST: timestamps, plus the original DOS stub and Rich header
    (`cb_actblob.transplant_dos_header`). A blob link has other objects than the original.

## Function splice (cb_actblob.ActBlob.splice_tus; also used by sh3controllers.py and sound.py)

The approach is the one es_splice.py takes for the es_actblob relinks:

* Each TU is compiled as sh3match compiles it (`es_splice.compile_obj`).
* Each function its sh3match report marks MATCH (`es_splice.report_functions`) whose bytes equal
  the original outside its relocation fields (`hybrid.matched_sections`) is spliced.
* The blob's own relocations inside that function are dropped. The compiled object's relocations
  replace them. Each one is bound by the target the original encodes (`hybrid.reloc_targets`) to
  the symbol a blob reference to that target uses: the IAT `__imp_`, the import thunk, a blob
  label, a CRT name or a peer blob.
* The compiled addend stays in the field (field = target + addend), so a correct splice leaves
  the image unchanged.
* Compiled relocations a blob reference never had are bound too, for example rel32 calls inside
  the plugin.

A function whose target cannot be bound keeps its blob relocations (`not_bound` in
`<blob>_splice.json`).

**Shared design:** es_splice.py (es_actblob) and cb_actblob now splice the same way. Both use
sh3match MATCH functions at their original addresses, take relocations from the compiled object
and keep the compiled addend. Only the binding code differs (`es_actblob.bind_compiled` versus
`ActBlob.prepare`).

## TU splice (tools/cb_splice.py, opt-in CB_COMPILED)

The whole-TU design, for later. The link order is:

`head` (no bytes: the original reference order, phantoms and discarded relocations), then blob
runs and compiled TUs in link order, each compiled TU followed by its carve and its filler.

* **TU ranges (`tu_ranges`):**
  * An address belongs to the first TU whose code references it. A suffix minimum keeps the
    owners monotone.
  * `.text$yc` initializers belong to the TU whose .bss/.data they initialize, else to the TU
    whose code they call. `.text$yd` follows the registering initializer. `.CRT$XCU` follows its
    `.text$yc` function.
  * `tools/cb_splicedbg.py re/layouts/camerabehavior.py` prints the table, which is consistent
    (no warnings) for all 18 TUs.
* **Symbol addresses:** bound sh3match annotations, then propagation through compiled sections
  whose bytes match the original. Relocations of MATCH functions and vftables name the
  `__real@`/`??_C@` constants, the folded `??_G`, and so on.
* **Surgery:** a compiled COMDAT whose original copy lies outside the TU has its definition turned
  into an undefined reference. The section is left to /OPT:REF. An ICF alias another compiled
  object defines is renamed to that object's name.
* **Carves:** a blob reference to an unwritten function of a compiled TU gets that function's
  original bytes, linked after the object.
* **Fillers:** trial links (`/MAP`) grow int3/zero fillers so that each following piece starts at
  its original address.
* **Open:** content matching for compiled literals and vftables of DIFF functions, data carves
  (the AxisRender table at 0x100120a8), and the residue bound once TUs no longer fall back.

## Fitted, not recovered

* `AxisRender.cpp` `TransformPoint`: the order of the three stores (`out[2]` first) was fitted
  with `tools/cb_try.py`. Any spelling that stores z, x, y gives the same code.
* `CameraEffects.h`: the `__forceinline` on `CCameraEffects(sRuntimeInstance **, sObject *)`
  (CreateInstance inlines it in the original). The header name is not attested.
* `AxisRotation.cpp`: `RotatePoint`/`ScaleVector`/`FastInverse` names; the fallthrough from the
  toggle message (0xCE48E00E) into Stop.
* `CameraEffects.cpp` / `CameraParams.cpp`: the store order in the copy constructors (Radius
  before BlurDuration) was chosen to match.
* Names of the camera messages (only their IDs 0xCE48E004 + k are attested), the CBSea slot
  layout, and the 11-byte initializer at 0x100036e0, which is not annotated.
* `CBCommon.h` `WorldToLocal` (`__forceinline`): CameraPositioner::Apply inlines the body of
  LocalFromWorld (0x10003990) with its own register choice; plain `inline` is not inlined into
  Apply, explicit statements give other registers. CameraManager.act has the same helper
  (`SetLocalInline`). Names fitted.
* `CameraPositioner`: the class/struct names (`CPosEntry`, `s_pCameraCtl`, `s_RotModes`); the
  `s_RotModes` table (0x100120a8, {0,5,2,5,4,1,0}) is CameraPositioner's .data, not AxisRender's.
  `CPosEntry`'s constructor sits at 0x100036e0 (CameraParams' range): the COMDAT of an earlier
  object, owner not identified.
* `CommandForward`: `m_bStopped`, `DIK_SCROLL_KEY` (sInput::keys[0x46] is Scroll Lock).
* `EditObjPos.h` (header name not attested), `s_bEditing`, the `CopyVec` helper in
  EditObjPos.cpp (Action matches only with it); the `#line 204` layout directive (the original's
  configurator runtime class is at line 204, right after the first functions).
* Fourth pass (names and helpers not attested unless the binary shows them):
  * `ElasticPendulum.cpp`: `InvSqrt`, `FindController`, `CBMech` (the mechanical controller's
    used slots: +0x40 active, +0x8C rotation, slot 26 `ToMech`), member names.
  * `FollowPath.h/.cpp`: IFollowPath's and IBezierWP's method names (the latter from
    BezierWaypoint.h), `MoveToLastChild`, `CCameraTarget`, the `FP_MAX`/`FP_Lerp`/`FP_Length`
    helpers (ActionMove matches with them); the inline `~CFollowPath` defined in the .cpp (the
    out-of-line exported copy plus the inlined copy in `??_E`).
  * `FollowPathMonitor.h`: the `__forceinline` on both constructors (Clone/CreateInstance inline
    them in the original; plain inline does not). `CFPMEventAction`/`CFPMFreezeAction`/
    `CFPMGoNowAction` with explicit empty destructors (their `??_G` store the vftable).
  * `FreeMove.cpp`: `FastInverse0` (the 0x7EF0D000 estimate without a Newton step), the
    `FM_MIN/FM_MAX/FM_CLAMP` macros, `sFindInterface`, `IHeightLimit`, `FindInterface`.
  * `HideObj.cpp`: the do/while form of the camera search (Action matches only with it).
  * `Optical.cpp`: `OP_MIN/OP_MAX` (the clamp evaluates the max twice, as in the original).
  * `ReportCamera.cpp`: `CReportShared`/`CReportFlags`/`CReportMaterial`, `CReportActions`,
    `g_ReportInput`, `s_bEscape`/`s_bEscapeNow`; the member-initializer list of the constructor
    (the stores precede the `m_Tr` construction).
  * `RestrictedRotation.cpp`: `SetFromTarget`, `RR_MIN/RR_MAX`; the explicit empty destructor.
  * `SubFolow.h`: the `__forceinline` on both constructors (TRuntime's Clone/CreateInstance inline
    them).
* Fifth pass:
  * `Spherical.cpp` (only Spherical.h is attested), `SphSub`, the member names of CSphericalMove;
    the goto-top loop in Init (a device).
  * `Springs.h/.cpp`: `FindNamedRoot`, `SendToHierarchy`, `SprSub/SprAdd/SprMul/SprMul2` (both
    Actions match only through them), the pointer zeroing in the CSpring copy ctor and in
    CRotSpring(list), `__forceinline` on CRotSpring(list) (devices); member names.
  * `ShocksCollision.h/.cpp`: `ICollisionListener` and its slot names (OnCollision/OnHit/OnExplosion),
    `ICollisionMgr`, `CollisionMgr`, `FindCollisionMgr`, `CBShocks`, `CBImpact`, the event data
    layout, `FastSqrt`/`FastInvSqrt`, `SC_MIN/SC_MAX`, the copy of FreeMove.cpp's `sFindInterface`
    (in the original probably a shared header); member names; the padding that puts the
    MechShocksPendulum runtime-class ctor at line 220.  Devices: `__forceinline` on the CShocksCollision copy ctor, the
    `float *` writes of m_vLocal (Mech ctor and Action), the early return and force array in
    CShocksCollision::Action.
  * `Placeholder1.cpp`, `Placeholder2.cpp` (from-source link only): the callees of the phantoms
    (Kernel: ActivateMaterial, BufferSwap, Close3DEngine, GetEngineCaps, GetViewport; CameraManager:
    `??1CCameraManager`) are not evidence; only the counts are.
  * The build.json define `BeforeRender=Render` is a device (the name Render is attested, the
    mechanism is not).
* cbr pass (2026-11-10, see "cbr pass" below):
  * `AxisRotation.cpp`: `AR_MIN`, `ArAdd`, `ArCopy` (names and the helpers themselves), the function-scope
    `float v[3], a[3]` of Action, the `s`/`c` locals of the speed update, the clamp locals `x/lo/hi`, the blank
    lines that keep the line count; `CAxisRotation::IsKindOf` out of line on line 36 (its placement).
  * `ReportCamera.h`: `__forceinline` on `~CReportCamera` (the original `??_G` inlines the body; the other
    use of the destructor that would explain it, codegen-recipes item 3, is not identified).
  * `FollowPath.cpp`: `__declspec(noinline)` on `MoveToLastChild` (the original calls it from Initialize;
    under `/Ob2` cl inlines it otherwise).
  * `RestrictedRotation.cpp`: the conditional-expression form of the azimuth wrap.
  * `ElasticPendulum.cpp`: `float f[3]` and the function-scope `float d[3]` of CMechPendulum::Action; the
    `if (m_pMech) {...} else {...}` layout of CMechPendulum::Init.
* cps pass (2026-11-10, see "cps pass" below): `FreeMove.cpp` `FM_Copy/FM_Zero/FM_Scale/FM_Add/FM_Mul/FM_Lerp` (names and loop
  bodies), the `d[1], d[0], d[2]` order of the rotation scale and the locals `t`, `a`, `x`, `hi`/`lo` of Action; the
  `KERNEL_CTL_DTOR_SPEC` opt-in (in-class noinline client destructors of sController/sRenderController, CameraBehavior only).
* Harness, not source:
  * the names of the 6 phantom imports (only their DLLs and load positions are attested);
  * the 329 discarded-COMDAT relocations;
  * the transplanted Rich header.

## Open

* From-source link: the emission order inside the objects (most of the residue), the DIFFs, the
  section virtual sizes.
* Fifth-pass DIFFs: see the table in "Fifth pass" (ShocksCollision 3, Spherical 1, Springs 2).
* **DIFFs by TU** (`python re/tools/cb_show.py <cpp>` shows them):
  * ElasticPendulum: the constructors and Init (zero stores scheduled before the float
    math/vptr: codegen-recipes item 2), both Actions (the original keeps the dead vel[1] store
    and reloads through pointers), CMechPendulum::Init (branch layout), the MP ctors/Clone/
    CreateInstance (vptr store placement).
  * FollowPath: CheckForEvents (register choice), Initialize (13 bytes: strcpy destination
    arithmetic), `??_ECFollowPath` (the original calls `[__imp_??1sRenderController]` each time;
    the Kernel.h client dtor is cached in a register here).
  * FreeMove: the constructor (vptr placement), Initialize (m_pRef reload), Action (large),
    `??_E`.
  * Optical: Message (3 bytes of the switch index table), `??_E`.
  * ReportCamera: GetRuntimeClass (the .bss order of g_ReportCameraClass, input and the action
    register: the bound address is 0x14 off), `??_GCReportCamera` (an out-of-line `??1` here).
  * RestrictedRotation: Init (store order), Action, SetFromTarget.
  * SubFolow: Message (2 bytes: the original has a second return block), the
    RuntimeClass::CreateInstance relocation.
  * Older TUs: AxisRotation Message (sInput load register), Action/Reset scheduling, the
    `pop edi` placement in constructors; CameraEffects::Action (IDs in ecx/edx); CameraParams::Apply
    (folded DEG2RAD constant); EditObjPos cfg constructor store order.
* The emission order inside the objects (a source build needs it; the TUS ranges need the
  corrections above).

## literal_scan pass (2026-11-04)

`tools/literal_scan.py camerabehavior`: 1 (folded scale) -> **0**. CCameraParams::Apply:
`(float)tan(0.017453292f * (m_fAngle * 0.5f))` (through the inline DegToRad cl folded 0.5 * DEG to 0.0087):
now **MATCH** (CameraParams 20/25, MATCH_MIN 325). Hybrid residue 0; from-source 64,851 -> 65,070
(positional shift; within RESIDUE_MAX 66,000).

## gap2 pass (2026-11-04)

sh3match **328**/377 (was 325); the hybrid splices 328 functions and stays byte-identical (MATCH_MIN =
SPLICED_MIN = 328). From-source link unchanged (residue 65,070). literal_scan 0 suspects.

* New annotations of exact matches (`tools/gap2_unannot.py`): `TRuntime<TConfiguratorCtl<CAxisRotation>>::Clone`
  0x10002450 (AxisRotation 28/35), the dynamic initializers 0x1000b7c0 (CameraEffects) and 0x1000b960
  (FollowPathMsgMonitor), 0x1000ba20 (ReportCamera, DIFF: the `.bss` address of its object, the open
  `g_ReportCameraClass` order).
* Emission order (task 2, open): per object (`gap_tumap.py camerabehavior camerabehavior_src.py --objs`) the
  link offsets are AxisRotation -128, CameraEffects 0, CameraParams -16, CameraPositioner +32, CommandForward
  0, EditObjPos -128, ElasticPendulum -64, FollowPath +16, FollowPathMonitor/FollowPathMsgMonitor 0,
  FreeMove +16, HideObj +96, Optical 0, ReportCamera 0, RestrictedRotation +16, ShocksCollision +16,
  Spherical 0, Springs +32: the sizes, not only the order, differ.  In AxisRotation the original has
  `IsKindOf` (0x100016f0) right after the runtime class's `GetClassID` and `??_GCGroupProp` (0x100019e0) after
  ScaleVector, where ours emit `IsKindOf` with CAxisRotation's vftable (after its constructor) and
  `??_GCGroupProp` right after the runtime-class constructor; the shared `??_G` of
  `TRuntime<TConfiguratorCtl<...>>` (0x100024e0) is emitted in SubFolow here.  The SH3Collisions finding
  (cl-emission-order.md, "Template members first used by a vftable-only inline virtual") is the first rule
  to try for the `TRuntime`/`TConfiguratorCtl` members.  No reordering was applied in this pass.

## cbp pass (2026-11-04): the /Yu hypothesis, tested and rejected

Question (pch-survey.md): was CameraBehavior compiled `/Yu` (AppWizard StdAfx.h), with StdAfx.obj as one
of the two code-less Rich objects?  **Verdict: not supported. No StdAfx.h content reproduces the
original's per-object order; nothing applied.**  From-source residue unchanged (65,070), hybrid 0.

* **Setup** (all on scratch copies, `tools/cbp_scratch.py`): every TU gets `#include "StdAfx.h"` prepended to
  line 1 (no `__LINE__` moves), build.json gets the `"pch"` block (sh3match compiles StdAfx.cpp `/Yc`, each TU
  `/Yu`), StdAfx.obj is linked in alphabetical order in Placeholder2's Rich slot (its phantom caller moves into
  Placeholder1.obj), plus `/OPT:WIN98` as for LipsSync.  `layouts/camerabehavior_src.py` does this whenever the
  project's build.json has a `"pch"` block (inactive in the tree).  A CRT-only StdAfx.h (`<string.h>`) relinks
  byte-identically to the non-PCH copy, so the harness itself is neutral.
* **Judge: emission order per object** (`tools/cbp_order.py IMAGE PROJECT_DIR [--show]`): for each object, the
  annotated functions (and their ICF twins: same bytes and relocation names) in our emission order against
  their original addresses; `out` = functions outside the longest in-order run.  In-tree baseline: **110 of 377
  out of place** (FollowPathMonitor 10, ShocksCollision 18, ReportCamera 8, Springs 7, ...).
* **Results** (scratch residue; the copy's `__FILE__` strings differ in content, so 65,132 is its baseline):

| StdAfx.h | residue | order out |
|---|---|---|
| `<string.h>` (CRT only) | 65,132 | 110 |
| Kernel.h | 65,182 | 109 |
| Kernel.h, property.h | 64,996 | 109 |
| CBCommon.h (string.h, Kernel.h, property.h, UtilsInterfaces.h) | 64,961 | 108 |
| stdio, string, math, float + CBCommon.h | 63,493 | 110 |
| search best by order (`cbp_relsearch.py`, 34 candidates): 20 inlines, string, math, property.h, UtilsInterfaces.h | 63,961 | 107 |
| search best by residue: the same + CBCommon.h | 62,099 | 110 |
| CBCommon.h + the TU's own class header (per TU) | - | worse or equal in 13 of 16 TUs |

* **Why rejected.**
  * The order moves by at most 3 of 377, and not uniformly: `<math.h>` improves ElasticPendulum, FollowPathMonitor,
    CameraPositioner and EditObjPos but breaks HideObj, RestrictedRotation and Spherical. ElasticPendulum's own
    "gain" defers `CElasticPendulum::Init`, which the original compiles in place.
  * The residue gains (up to -3 KB) come with no order gain. Under `/Yu` every object also emits a dead
    `??2@YAPAXI@Z` (the PCH's inline `operator new(size)`): one more ICF/`.reloc` node per object. Those gains
    are error cancellation.
  * One candidate (math.h + INLINES20) also changes the bytes of the MATCH function `??0CRuntimeAxisRotation`
    (0x100014d0), an ordinal tie.
* **What the original shows (useful for the order work).** In every TU, the original emits the out-of-line
  source functions in source order first. After them it emits a tail: the property classes' `??_G`
  (`??_GCCopyProp`, `??_GCGroupProp`, `??_GCListProp`, `??_GCStrProp`, `??_GCAllocStrProp`), then Clone,
  CreateInstance, `??_GX` and some source functions (AxisRender: `Action` and `Render`; AxisRotation: everything
  from the CAxisRotation constructor, line 115, on; CommandForward: `Message`).
  * This is the shape of a `/Yu` end phase. But ours under `/Yu` keeps the property `??_G` next to the
    runtime-class constructor (property.h's in-class noinline constructors anchor it), and Clone/CreateInstance
    stay in place.
  * The only references that could defer Clone/CreateInstance are dllimport inlines: the placement
    `operator new` and the in-class noinline `~sAutoPointer`/`~sVirtual`. A probe
    (`/Yc` + `/Yu`, dllimport classes with inline and noinline in-class destructors) shows that dllimport
    inlines in the PCH do not defer their users.
  * Making `operator new(size, file, line)` a plain PCH inline (`OPS` item) defers Clone/CreateInstance, but also
    every runtime-class constructor, which the original has first in each object: 132 out.
  * So the tail is not explained by `/Yu` with the present client headers. If the original was `/Yu`, its
    Kernel.h client view had different inline bodies, which nothing in the binary attests.
* **Open (order work, not applied):** `CAxisRotation::IsKindOf` defined out of line on the blank line 36 of
  AxisRotation.cpp (as AxisRender does) puts 0x100016f0 in its original place (AxisRotation 8 -> 7 out). The
  from-source residue goes 65,132 -> 65,171 on the scratch copy (positional), so it was not applied.
* **Tools:** `cbp_order.py` (order score), `cbp_scratch.py` (scratch copies with sibling junctions and a
  name padded to the original's directory length; PCH variants; `relink`, `order`, `drop`), `cbp_relsearch.py`
  (order-first PCH search; items `KERNEL`, `PROPERTY`, `CBCOMMON`, `OPS`, `OPSIMP`, `DELONLY`, `INLINES<n>`,
  `#include` lines, options `@NODEFER`, `@DROPDEL`, `@DROPNEW`).

## cbr pass (2026-11-10): size gaps, IsKindOf

sh3match **334**/379 (was 328); the hybrid splices 334 functions and stays **byte-identical** (MATCH_MIN =
SPLICED_MIN = 334).  From-source residue **65,070 -> 63,123** (RESIDUE_MAX 66,000 -> 64,000; 62,436 after the
first batch, the RestrictedRotation/ElasticPendulum bodies then moved the object offsets: positional).
Order (`cbp_order.py`): 110 -> **109** of 379 out of place.  `literal_scan.py camerabehavior` 0 suspects;
`retscan.py camerabehavior` 0 hits.  No shared header edited.

| function | result | what fixed it |
|---|---|---|
| CAxisRotation::Action 0x10001c00 | DIFF, 890 -> 973 of 977 bytes (sim 32% -> 95%) | **the minimum evaluates its argument twice**: `k = AR_MIN(FastInverse(m_fInertia) * dt, 1.0f)` (the original computes the fast reciprocal twice); **one function-scope `float v[3], a[3]`** (block-scope arrays let cl keep the scaled vector in st: the original stores each product and reloads; the init block's angles go into `v`, as Reset does); `ScaleVector(v, v, r)` (inlined under `/Ob2`) + `ArAdd` + `ArCopy` (the integer copy into m_vOffset); `s = input * speed` before `k`, `c = m_fCurSpeed; m_fCurSpeed = c + (s - c) * k`; `m_fAngle = step + m_fAngle`; the clamp through locals `x, lo, hi` (hi copied to a stack slot) |
| CAxisRotation::Reset 0x10002050 | **MATCH** (173 -> 189) | `ScaleVector(v, v, r)` then `t[k] = v[k] + m_Tr.t[k]` |
| `??_GCReportCamera` 0x10008c00 | **MATCH** | `__forceinline` dtor (FITTED); our `??1` (48 bytes) is no longer emitted |
| CFollowPath::Initialize 0x10005880 | DIFF, 551 -> 503 of 503 (13 bytes: the strcpy destination arithmetic, register choice) | the original calls MoveToLastChild: `__declspec(noinline)` (FITTED) |
| CRestrictedRotation::Action 0x100091d0 | **MATCH** (585 -> 570) | `k = RR_MIN(dt * 10.0f, 1.0f)` (the `test ah,5 / jnp` of `k < 1`); the azimuth wrap as one conditional expression (the store is at the join, and the clamp reads the value in st) |
| CMechPendulum::Init 0x10004fe0 | **MATCH** (231 -> 243) | branch order `if (m_pMech) { if (!active) return; ... } else {...}` then the common tail |
| CMechPendulum::Action 0x100050e0 | DIFF, sim 61% (ratio 0.76 -> 0.89), 421 of 433 | `float f[3]` instead of fx/fy/fz (the original's frame is 0x1c: fz is stored), function-scope `float d[3]` |
| ElasticPendulum `_$E4` 0x1000b8e0, Spherical `_$E7` 0x1000bad0 | **MATCH** (annotated) | `gap2_unannot.py` |
| `CAxisRotation::IsKindOf` 0x100016f0 | MATCH, now emitted after the runtime class's GetClassID as in the original | out of line on line 36 (the known fix; from-source +39 positional on its own) |

* **x87 pattern ("third operand"): solved, codegen-recipes item 32 (x87 pass, 2026-11-10).** Scaling three
  components by a scalar `s` that dies after the third: the original keeps `s` (`fld v2 / fmul st(1) / fstp v2
  / fstp st(0)`), ours consumed it (`fmul dword [v2]`). The scalar is a `double` in the original. Applied:
  CAxisRotation::Action 0x10001c00 **MATCH** (`double r = m_fRadius;` and the three products written out, since
  ScaleVector's float parameter would narrow it again); CMechPendulum::Action 0x100050e0 **MATCH** (`double s`,
  `double inv`, and the early return `dt <= FLT_MIN`, `test ah,41h / jnp`, instead of `!(dt > FLT_MIN)`).
  sh3match 334 -> 336 (AxisRotation 30/35, ElasticPendulum 18/25); the hybrid stays byte-identical (0);
  from-source residue 63,123 -> 63,364 (positional: the two functions grow by 4 and 12 bytes to the original
  sizes). MATCH_MIN / SPLICED_MIN in test_relink_camerabehavior.py are still 334 (not raised by the x87 pass).
* Not reached: FreeMove::Action (-19), SetFromTarget (-8), the ShocksCollision OnCollision/OnExplosion
  clamps, SubFolow::Message, the `??_E` of FollowPath/Optical/FreeMove, CCameraEffects/CCameraParams::Action.
* The per-object offsets (`gap_tumap.py --objs`) are now dominated by emission order and the ICF survivor of
  the CRuntimeProps `??_G` (ElasticPendulum.obj: Clone/CreateInstance are emitted at the end of ours), not by
  function sizes (remaining size gap of the DIFFs: about 70 bytes).
* Tools: `cbr_scratch.py` (cbp_scratch with its root in build\tmp_cbr and a private SH3MATCH_REPORT_DIR),
  `cbr_obj.py` (a TU's functions in emission order, `--refs` for who keeps a COMDAT alive).
  `ss_try.py` (used by cb_try) now keeps CRLF line endings (it used to rewrite a CRLF TU as LF);
  `ss_funcs.TARGETS` has `particles` (cb_try/scs2_sizes on Particles.act).

## rb pass (2026-11-10): FreeMove::Action and item 32

FreeMove::Action 0x100072b0 (1136 of 1117 bytes, sim 21%): its extra `fstp st(0)` is **not** codegen-recipes
item 32. `double k` changes nothing (cb_try: ratio 0.243 -> 0.246). The original keeps `k` across the
interpolation because the three updates are a **loop of 3** (unrolled by cl):
`for (int i = 0; i < 3; i++) m_vVel[i] = (d[i] - m_vVel[i]) * k + m_vVel[i];`. That gives the original's block
exactly: three `fld d / fsub m / fmul st(1) / fadd m / fstp m`, `fstp st(0)`, then `d[i] = dt * m_vVel[i]`
reloaded from the members, whereas the statements written out forward the stored values. The rotation block
works the same way, and its input vector is `d` reused (`d[k] = m_vRot[k]`, then `d[k] *= r`; the original's
frame is 0x20 and keeps the deltas in a second array). cb_try ratios: vel loop 0.414, + rot loop with
`d` reused 0.479, + copy-then-scale 0.482 (of 1.0), against 0.243 for the current source.
**Not applied.** The function grows to 1173-1185 bytes (original 1117: ours still uses ebx as a fourth
callee-saved register and a 0x28 frame), and the from-source residue rises by about 770 (positional, above
RESIDUE_MAX 64,000). Apply the loops together with the frame and register fix. The hybrid is unchanged (0).

## cps pass (2026-11-10): FreeMove, SetFromTarget, the `??_E`, ShocksCollision's clamp

sh3match **342**/380 (was 336); the hybrid splices 342 functions (30,278 bytes, 1,524 relocations) and stays
**byte-identical** (MATCH_MIN = SPLICED_MIN = 342).  From-source residue 63,364 -> **63,654** (RESIDUE_MAX 64,000
kept): FreeMove::Action at its original size took it to 59,875 (-3.5 KB); the three `??_E` and SetFromTarget at their
original sizes then moved later objects (positional, +2.4 KB in all).  `literal_scan.py camerabehavior` 0,
`retscan.py camerabehavior` 0, `gap2_unannot.py`: one new exact match (annotated).

| function | result | what fixed it |
|---|---|---|
| CFreeMove::Action 0x100072b0 | DIFF, **1,117 of 1,117 bytes**, frame 0x20 (was 1,136, sim 21%; diff-ins 25 of ~330) | the vector steps are inline helpers with loops (`FM_Scale`, `FM_Lerp`, `FM_Mul`, `FM_Copy`, `FM_Add`).  The rb pass's loops written in the function give the block but **inline FindInterface** (0x100071f0: /Ob2 budget), which is where the 0x28 frame (the `sFindInterface` object) and the fourth register came from; with the loops inside helpers the budget is used up, FindInterface is called as in the original and the frame is 0x20.  Also `!(fabsf(q) < 1.0f)` (`test ah,5 / jnp`), `m_fRotRun * (m_fRotSpeed * DEG)` and `(m_fInclAngle * DEG) * q` (cl keeps the constant inside), the target `t` computed before `k`, `a = m_vAngles[2]` read once, `x = m_vAngles[0]` copied before the incl update.  Left: the rotation scale (`d[1] *= r; d[0] *= r; d[2] *= r`, FITTED order) and the slots of `x`/`hi` (swapped: x in dt's slot in the original) |
| CFreeMove::Initialize 0x10006e70 | **MATCH** (353 -> 359) | the m_vPos/world copies through `FM_Copy` and the zeroing through `FM_Zero(float *)`: stores through a pointer keep the `m_pRef` reloads and the load order of the original |
| CRestrictedRotation::SetFromTarget 0x100094c0 | **MATCH** (223 -> 215) | `Transform3D t` declared inside `if (c) {...}`, `float *r = obj->parent->world.m[1]` read once, each branch calls ToRadAngles itself (cl cross-jumps the call) |
| `??_E` of CFreeMove 0x10006ca0, CFollowPath 0x10005750, COptical 0x10008530 | **MATCH** | `KERNEL_CTL_DTOR_SPEC=__declspec(noinline)` (new Kernel.h opt-in, ENGINE_HEADERS.md): the client `~sController`/`~sRenderController` are in-class noinline bodies, so the dtor is called through `[__imp_]` at every site (codegen-recipes item 1) and the flag gets the freed register (bl), as in the original |
| CMechShocksPendulum::OnExplosion 0x1000a030 | DIFF, 250 of 248 (was 240, ratio 0.72 -> 0.89) | `float s = data[0xB] * 1e-05f; if (7.0f < s) s = 7.0f;` (the macro clamp does not let cl thread the `s != 0` test past the clamped path; the `if` does), `s *= FastInvSqrt(...)` (s's slot is reused, as the original's `fst [esp+0x18]`) and the forces from the scaled `v` |
| `??1TConfiguratorCtl<CAxisRotation>` 0x10002420 | **MATCH** (annotated) | `gap2_unannot.py` |

* Not changed: the Mech OnCollision clamp (the `if` form gives the threading but not the original's block placement: the
  unclamped path sits at the end of the function there), CShocksCollision::OnCollision, CCameraParams::Action (`step = -dt`
  stays in st in the original; `double step` does not do it), the ElasticPendulum emission order (Clone/CreateInstance
  late: in the original Action, Init(Mech) and Action(Mech) follow them, so either all five are deferred or Clone/
  CreateInstance are compiled in place; no source form found that keeps the visible functions in place) and the CRuntimeProps
  `??_G` survivor (0x10004b00 follows `??0CRuntimeMechPendulum`, i.e. that `??_G` is not deferred in the original).
* Fitted, not recovered (cps pass): the `FM_*` helpers (names and the loop bodies; Action's code is attested, the
  helpers are the form that gives it), the order `d[1], d[0], d[2]` of the rotation scale, the locals `t`, `a`, `x`, `hi`/`lo`
  of Action; `KERNEL_CTL_DTOR_SPEC` (the in-class noinline client destructors: the call pattern is attested, the header form
  is not).
* Tools: `cps_scratch.py` (cbp_scratch with its root in build\tmp_cps, Sound support), `cps_fn.py` (one function's size,
  ratio, listing), `cps_align.py` (difflib alignment of our function with the original, `--loose` for structure),
  `cps_apply.py` (apply one cb_try variant), `cps_count.py` (MATCH sets per TU, `--save/--cmp`), `cps_crlf.py`.

## cbo pass (2026-11-10): emission order (operator delete at the TU end, ShocksCollision)

sh3match **342**/380 (unchanged, same MATCH set per TU); the hybrid stays **byte-identical** (342 spliced, 30,278
bytes, 1,524 relocations).  From-source residue 63,654 -> **62,052** (RESIDUE_MAX 64,000 -> 62,500).  Order
(`cbp_order.py`): **109 -> 104** of 380 out of place.  `literal_scan.py camerabehavior` 0 suspects, `retscan.py` 0.
No shared header edited (CBCommon.h is this project's own header).

| object | out before | after | what moved |
|---|---|---|---|
| AxisRender | 5 | 4 | `??_GCCopyProp` to the head of the end phase |
| CameraPositioner | 6 | 5 | `??_GCListProp`/`??_GCInstanceProp` |
| FollowPathMonitor | 10 | 8 | `??_GCAllocStrProp`, the three action `??_G` after it |
| ShocksCollision | 18 | 16 | `??0CRuntimeShocksCollision` compiled in place (first after the listener defaults, as 0x10009710) |
| Spherical | 3 | 4 | `??_GCSphericalMove` now waits for the TU-end delete (the original has it right after the ctor) |

* **The operators (FITTED form, the Particles.act model):** build.json defines `KERNEL_DEFER_OPERATORS`; CBCommon.h
  defines the client operators of EngOperators.h except the scalar `operator delete` (new, new[], the dllimport
  `new(size, file, line)`, `delete[]`), and every TU ends with `inline void __cdecl operator delete(void *p)
  { EngFree(p); }` (no line moves).  cl-emission-order.md "??_G and late callees": every `??_G` then waits for
  `??3`, so the property classes' `??_G` head the end phase, which is what the original objects show (cbp pass,
  "What the original shows").  Alternative tried: delete in CBCommon.h after property.h (TU-class `??_G` in place):
  108 out, residue (scratch) 63,205 against 61,812 for the TU-end form; AxisRotation and Spherical prefer it, AxisRender,
  CameraPositioner and FollowPathMonitor the TU-end form.  One rule for all TUs was kept.
* **ShocksCollision (FITTED):** `g_ShocksCollisionClass` / `g_MechShocksPendulumClass` are defined on the blank line
  before their runtime-class constructors (lines 29, 215).  The global needs the implicit destructors
  (`~CRuntimeShocksCollision` -> `~CRuntimeElasticPendulum`), which c1xx then generates before the constructor; defined
  after it, the constructor's unwind edge to them deferred it to the end of the object.  `.bss`/initializer order is
  unchanged (the two globals keep their relative order).
* **What the remaining order says (not applied, for the next pass).**  In ShocksCollision, ReportCamera,
  FollowPathMonitor, AxisRotation, Optical and AxisRender the original compiles the runtime-class constructor, the
  small virtuals and GetRuntimeClass in place and then defers the main class's constructor and most source functions
  (Shocks: ctor, dtor, Action, Message, OnCollision, the Mech ctor, OnCollision/OnExplosion, FindCollisionMgr; FPM: dtor,
  Message, CheckEvent, Action; ReportCamera: ctor, Action; AxisRender: Action, Render).  None of them calls a TU
  function in the original's code, so the deferral must come from an unwind/implicit edge (a base or member destructor
  generated late, see particles.md "cbo pass": a chain of two implicit destructors defers every user) or from inlines
  that are not visible in the bytes.  ShocksCollision's Mech copy constructor defined after the runtime-class
  constructor (as the original's order 0x100097d0 < 0x10009860 suggests) gives the in-place part exactly but no count
  gain (16), so it was not applied.  FollowPathMonitor's Load out of line after GetRuntimeClass: no gain (8).
* Tools: `cbo_scratch.py` (cbp_scratch with its root in build\tmp_cbo).

## rsw pass (2026-11-10): recipe sweep over the DIFFs

sh3match **342 -> 369**/380 (no MATCH lost, `cps_count.py --cmp`); the hybrid splices 369 and stays **byte-identical** (MATCH_MIN =
SPLICED_MIN = 369).  From-source residue **62,052 -> 58,927** (RESIDUE_MAX 62,500 -> 59,500).  Order (`cbp_order.py`) unchanged, 104 of 380
out of place.  `literal_scan.py` 0, `retscan.py` 0.  TUs now complete: CameraEffects 17/17, CameraParams 25/25, ElasticPendulum 25/25, Optical 17/17,
ReportCamera 22/22, Spherical 13/13.

| function | result | what fixed it |
|---|---|---|
| the three `TConfiguratorCtl` ctors 0x100021c0 / 0x10003530 / 0x10004610 | **MATCH** | `m_bAll = true` before `m_nOccurrence = 0` (as the copy ctor already has it): new TRuntime.h opt-in `TRUNTIME_CFG_ALL_FIRST` (build.json); TRuntime.h's default is unchanged and its EngAlloc lines 28/38 did not move |
| `CRuntimeCameraParams::CreateInstance` 0x10003280 | **MATCH** | EngAlloc line 51 (`push 0x33`), as the header comment always said: the `{ return new ... }` body joined the declaration line (CameraParams.h, same line count) |
| CCameraParams ctors 0x10002e60 / 0x10002f10 | **MATCH** | statement order (item 40, block permutation search): the saved viewport before the saved fov/near/far, in both ctors (FITTED order) |
| CCameraParams::Action 0x10003050 | **MATCH** | `step -= m_fZoom` in the zoom-out branch (was `step = -dt - m_fZoom`): the new zoom stays on the x87 stack (`fcom`, `fsubp`) |
| CCameraEffects copy ctor 0x10002870 | **MATCH** | `m_fRadius` copied before `m_fBlurDuration` (the fourth pass's FITTED order had been lost) |
| CCameraEffects::Action 0x100025f0 | **MATCH** (412 -> 416) | the final effect test is a `switch (m_nEffect)` (item 47): `dec eax / je` on the re-read member, and the 1/2 stores become immediates (no cached constants) |
| CCameraGlareEffect::Action 0x100028c0 | **MATCH** | `FLD(int, cam, 0x900) = m_nSaved;` written before the 0x904 zero store (item 52: the original loads m_nSaved above that store) |
| CSubFolow::Message 0x1000b080 | **MATCH** (173 -> 179) | `if (msg == X && m_pObj) { if (Get()) { ...; return 0; } return 0; } return 0;`: the inner `return 0` gives the original's second exit block (`xor eax,eax / pop ebx / ret`); switch forms and single returns do not |
| COptical::Message 0x100081f0 | **MATCH**, **logic fix** | the zoom-level searches break on NaN: `test ah,1 / jne` is `!(m_fZoom >= level)` and `test ah,41h / jp` is `!(m_fZoom <= level)` (were `<` / `>`: a NaN zoom now picks the first level found, as the original) |
| CAxisRotation::Load 0x10001fe0 | **MATCH** | the offset subtraction is a loop of 3 (item 37): the flag store follows the third `fstp` |
| CAxisRotation ctors 0x10001ac0 / 0x10001b70, CElasticPendulum ctor 0x10004950 and Init 0x10004a60, CMechPendulum ctors 0x10004b20 / 0x10004ba0 (+ Clone 0x10004cc0, CreateInstance 0x10004d10), CSphericalMove ctor 0x1000a460 | **MATCH** | **zero stores through a `float *` local** (`float *v = m_vVel; v[0] = v[1] = v[2] = 0;`): a store through a pointer may alias the members, so cl keeps it after the vptr store, the constant stores and the float updates (item 2's shape); the `pop edi` of the AxisRotation ctors moves with it.  FITTED form (ShocksCollision/Springs already used it) |
| CFreeMove ctor 0x10006d30 | **MATCH** | the same, through the TU's own `FM_Zero(m_vMove)` / `FM_Zero(m_vRot)` |
| CFollowPath::CheckForEvents 0x10005aa0 | **MATCH** (241 -> 245) | `int r = Message(FOLLOWPATH_INTERFACE, 0, 0);` first in each loop body: the original spills the controller's vptr and keeps `i` in ebp |
| CElasticPendulum::Action 0x10004d70 | **MATCH** (622 -> 618), **logic fix** | `if (obj && !(dt <= FLT_MIN))`: `fld dt / fcomp FLT_MIN / test ah,41h / jnp` skips only on `dt <= FLT_MIN`, so a NaN dt runs the integration (ours returned); the velocity and angle updates are loops of 3 (item 37) and the angles go through `float *an = m_vAngles`, formed before `&obj->local` (FITTED) |
| `CReportCamera::GetRuntimeClass` 0x100087f0, `_$E3` 0x1000ba20 | **MATCH** | the `.bss` order input (0x10012620), actions (0x10012e2c), class (0x10012e30) (the original's initializer references): FITTED names `g_EscapeInput` (bucket 579, was `g_ReportInput` 54) and `g_ReportClass` (139, was `g_ReportCameraClass`), cl-data-order.md's reverse walk |
| AxisRender::Render 0x100012d0 | DIFF, 42 -> 4 bytes | Render's inlined transform is not TransformPoint's body: z sums its last two terms first (FITTED inline `AxTransform`; TransformPoint itself must keep the plain sum); `float scr[3]` and one function-scope `v` give the original frame (0x1c).  Left: the order of the three zero stores of v |

Dead ends (measured, not applied):
* CSpring::Action (fadd operand order of the last SprAdd's x term): operand swaps, `+=`, loops, a pointer, helper rewrites.
* CRuntimeRotSpring::CreateInstance: the inlined CSpring part's vel zeros are hoisted above the constants; a pointer in CSpring(list) breaks
  CRuntimeSpring::CreateInstance (MATCH lost), the CRotSpring ctor variants change nothing.
* CRestrictedRotation::Init (the 0x94 store below `fld [0x74]`): greedy statement order, chained/pointer/memset zeros, loops, pointer
  products.  CFollowPath::Initialize (strcpy destination `sub / add 0x44`): six spellings and a 16-step ordinal sweep.
* CAxisRotation::Message: the eax/edx of the four `sInput::Input` blocks and the E00E case's Reset not cross-jumped into E005's: compare
  spellings, `break`, goto forms (a `goto` into the E005 case gives the original's `mov edx,[__imp_Input]` but moves the E005 block to the
  end), 0..63 ordinal sweep (flat).
* CMechShocksPendulum::OnExplosion: `double s`, `>`/ternary clamps.  CFreeMove::Action: the six orders of the rotation scale and `FM_Scale`
  (the cps order stays the best, 25 differing instructions).
* Tools of the pass (scratch, removed): a greedy "move one line" order search, a block-permutation search, an ordinal sweep and a variant
  runner scored by sh3match (needed where ss_try's listing stops at a jump table).

## sw2 pass (2026-11-10): second recipe sweep

sh3match **369 -> 373**/380 (`cps_count.py`: 380 - 7 DIFFs, no MATCH lost); the hybrid splices 373 and stays **byte-identical**
(MATCH_MIN = SPLICED_MIN = 373).  From-source residue **58,927 -> 58,916** (RESIDUE_MAX 59,500 -> 59,000).  Order (`cbp_order.py`)
unchanged, 104 of 380 out of place.  No logic fix (every change keeps the behaviour).  No shared header edited.

| function | result | what fixed it |
|---|---|---|
| SubFolow `CreateInstance` 0x1000b1a0 | **MATCH** (was DIFF with 0 byte diffs) | not a source difference: it is the last compiled function and link's import-thunk run starts right after it at 0x1000b1fa (`ff 25 f4 c1 00 10`, no int3 padding), so sh3match's end-of-function check took it for a prefix match.  New `tools/data/extra_starts/camerabehavior.json` records the thunk run's start (the statemachine.json `_purecall` precedent) |
| AxisRender::Render 0x100012d0 | **MATCH** (4 bytes) | the zero stores of `v` run v[2], v[1], v[0] in both loops: `for (int j = 2; j >= 0; j--) v[j] = 0;` (FITTED loop form, codegen-recipes item 40's descending loop; the chain `v[0] = v[1] = v[2] = 0` fixes only the second loop) |
| CShocksCollision::OnCollision 0x10009ce0 | **MATCH** (341 bytes) | three things: (1) the force vector reuses `v`: the original's frame is 0x14 (s, save, one 12-byte array) and the force stores go to v's slots; ours had a second `float d[3]` (frame 0x20); (2) `if (50.0f < s)` (`fld 50 / fcomp s / test ah,5 / jp`, item 51's operand order; same NaN behaviour); (3) `save` is an integer copy and the doubling reads the member: `FLD(float, r, 0x28) *= 2.0f` (`fld [r+0x28] / fadd st,st`); (4) the `push esi` before the `!other` test: `sRuntimeInstance *r = 0; if (other && other->target) r = ...FindByID(..); if (!r) return false;` (the three null exits share the block that pops esi) |
| CMechShocksPendulum::OnCollision 0x10009ef0 | **MATCH** (100 bytes) | early returns: `if (!target) return false; if (data[0x13] > FLT_MIN) {` (the `push edi` after the first `je`) and `if (s == 0) return false;` instead of `if (s != 0) {...}` (the force code follows the clamped `s = 7` path, the unclamped re-evaluation of the macro goes to the end, as in the original); then `double t = s * inv;` for the scale (item 32: kept on the x87 stack, popped after v[2]) |
| CMechShocksPendulum::OnExplosion 0x1000a030 | DIFF, 81 -> 55 bytes (11 -> 6 instructions) | the clamp `7.0f < x ? 7.0f : x` with the product written in both arms (a MIN macro's expansion; FITTED spelling): cl CSEs it and keeps it on the x87 stack across `fld 7 / fcomp st(1)`, storing it only on the unclamped path.  Left: the scale block (`fst [s] / fmul st(2)` in the original); the early-return and `double` forms that matched the Mech OnCollision make it worse here (60 variants) |
| CAxisRotation::Message 0x10001730 | DIFF, 223 -> 216 | case E00E as `if (!p1) { Stop(); return 0; } Reset(); return 0;`: the E00E block is now the original's byte for byte (`test eax,eax / jne` into E005's Reset copy, then Stop through eax).  Left: the four input blocks load `__imp_?Input` into edx in the original (eax in ours); 20 spellings (helpers, inline/forceinline setters, `!`, `== 0`, nested ifs, locals, break) change nothing or break the inlining |

Measured, not changed (dead ends of this pass, in addition to the rsw list):
* CSpring::Action: a `double` copy of the x operand (item 49), `+= `, pointer locals, reordered component statements (8 forms).
* CRuntimeRotSpring::CreateInstance: mem-initializers (`m_pTarget(0)`, `m_fElasticity(20.0f)`), the vel zeros as loops or reversed, a second zeroing through a pointer in CRotSpring(list) (12 forms).
* CFollowPath::Initialize: inline setters (`FpSetStart(fp, s)`, by reference), a `char *d` local, `&x[0]`, `(char *)fp + 0x44`, `+ 0`, a strcpy per branch (10 forms, all the same code: the `mov edx, edi / sub / add 0x44` form is decided elsewhere).
* CRestrictedRotation::Init: `DegToRad(x)`, `x = x * k`, `k * x` (identical).
* CFreeMove::Action: the six orders of the rotation scale again, `FM_Scale`, loops, a `double` (the cps order stays the best).

Order (not changed, measured for the next pass): in ShocksCollision the original compiles the runtime classes, GetRuntimeClass and the
in-class members first and everything from the main constructor on (ctor, dtor, Action, Message, both OnCollision, OnExplosion,
FindCollisionMgr, ~CMechShocksPendulum, Action) in the end phase, while the Mech copy constructor stays in place.  A probe confirms that
an inlined template function defers its callers (`clemit.py predict`: callers in end sweep 1, real compile identical), so one template
helper used by every deferred function would give this shape; nothing in the bytes attests one, so it was not invented.

Tools (scratch, removed): `mtry.py` (variant runner over several files, `(file, old, new)` replacements, scored by ss_try and sh3match,
`--apply N`), `showdiff.py` (instruction-level difflib count from `sh3match --show`, usable past a jump table).
