# EnvSim.act: first pass (2026-10-28)

**Two links.** `layouts/envsim.py` (test `test_relink_envsim.py`) is the HYBRID relink: the original's code and data bytes (blobs) with 233 of ~368 functions (survey count, act-plugins.md) compiled from source and spliced in; its residue (563) says nothing about how much is reconstructed. `layouts/envsim_src.py` (test `test_relink_envsim_src.py`, fifth pass) is the FROM-SOURCE link: every TU compiled as written, STUBs included, no blobs; its residue (139,843 bytes) is what is not reconstructed.

`EnvSim.act` is 147,456 bytes, no exports, 24 C++ objects (21 game objects + the CRT's).
Reference: `E:\SH3\vanilla\steam\EnvSim.act`. The GWX copy is patched by H.sie and Stiebler and
is never used.

* **Ghidra export:** `re/analysis/EnvSim/` (205 functions; Ghidra misses the small vftable
  functions, so use `python re/tools/sm_dis.py --image EnvSim --funcs`, which lists 545 starts).
* **Source:** `src/silenthunter_root/silenthunter3/src/EnvSim/`
  * `build.json`: `/O2 /Ob1 /MD /W3`, `PROPERTY_NOINLINE_CSTRPROP_CTOR`, `/I ../Utils/`.
  * `EnvSim.h`: the common includes (name not attested).
  * `FogDistance.h` and `FogDistance.cpp`: **10/10 MATCH**. These are the FogDistance render
    controller and its runtime class. The `__LINE__` values 24/25 (.cpp) and 24/41 (.h) are
    attested.
* **Relink:** `python re/tools/relink.py re/layouts/envsim.py` gives **563 differing bytes**.
  Everything else matches: file size, PE header, section table with virtual sizes, the Rich
  record set (Import0 274), every import with its hint, the IAT positions per DLL, the CRT
  members at their original addresses, and the `.reloc` contents and reserve.
* **Test:** `re/tests/test_relink_envsim.py` covers residue ≤ 600, structure, splice ≥ 50 and
  sh3match ≥ 50 over the layout's `SPLICE_TUS`. Byte identity is an expected failure.

## Second pass (2026-10-28): more TUs, spliced into the relink

The relink now **splices** the reconstructed TUs (`tools/es_splice.py`, layout `splice`): every
MATCH function's compiled section replaces its blob bytes, with its relocations bound by the
original target address. 50 functions (2,170 bytes) are spliced; the residue stays 563.

| TU | range | sh3match | notes |
|---|---|---|---|
| DisableTransparentSorting.cpp + .h | 0x100022d0-0x10002444 | 8/8 | sRuntimeClass runtime class; Action clears the materials' sorting flags |
| FogDistance.cpp + .h | 0x10003cd0-0x10003f23 | 10/10 | |
| GlobalWind.cpp + .h | 0x10004ae0-0x10004c93 | 8/9 | DIFF: SetWind (x87 order of sin/cos) |
| Moon.cpp + .h | 0x10004ca0-0x10004ec6 | 10/10 | |
| RangeFog.cpp + .h | 0x10006010-0x10006126 | 8/8 | |
| Sun.cpp + .h | 0x10011f50-0x10012153 | 6/9 | STUB: BeforeRender, AfterRender; DIFF: CreateInstance (cl does not inline the constructor) |

The sRuntimeClass-based controllers (DisableTransparentSorting, GlobalWind, Moon, RangeFog, Sun,
ShipWakeRender, VisualDamageManager) share one shape: the header defines Clone (line 24) and the
runtime class's CreateInstance in-class; the runtime class is constructed inline by its dynamic
initializer; ICF folds the runtime class's GetClassID into the controller's and every `??_G` of
these runtime classes into GlobalWind's (0x10004bb0).

Other TUs located (GetClassID address): Clouds 0x100013a0, EnvColors 0x10002a00, Flash
0x10003350, Float 0x100037a0, GeneratorControl.cpp (FastGenHeightControl, ctor 0x10003f30, and
FastGenSpeedControl, ctor 0x10004030; header `GeneratorControl.h`), Rain 0x10005430, SEnvMgr
0x1000b230, ShipWake 0x1000f4a0, ShipWakeRender 0x100110d0, Sky 0x10011a10, VisualDamage
0x10012700, VisualDamageManager 0x10013c20 (a listener interface at +0x40).
`tools/pt_props.py <ctor> --image E:/SH3/vanilla/steam/EnvSim.act` recovers their property trees.

## Third pass (2026-10-28): EnvColors, Flash, Float, GeneratorControl, Sky, Sun

Spliced: 111 functions (9,719 bytes); the residue stays 563.

| TU | range | sh3match | notes |
|---|---|---|---|
| EnvColors.cpp + .h | 0x10002450-0x1000303c | 8/9 | user data (sRuntimeInstance): the colour table per weather type and sun altitude; the property tree (lines 33-54) was generated from `pt_props.py --json`. STUB: the destructor (0x10002c60); the lookup/interpolation methods called by SEnvMgr are not annotated yet |
| Flash.cpp + .h | 0x10003040-0x10003629 | 10/10 | lightning: clones an "EffectNames" object around the main camera; `RandomRange` (0x10003290) is a static helper of the .cpp |
| Float.cpp + .h | 0x10003630-0x10003ae6 | 9/10 | DIFF: Action (bilinear water height; register allocation). `VectorTransform` (0x10003630) lives in EnvSim.h |
| GeneratorControl.cpp + .h | 0x10003f30-0x10004ad8 | 17/19 | FastGenHeightControl (all match), FastGenSpeedControl: DIFF ctor (store order, codegen-recipes item 2), STUB Action (0x10004670). `VectorLerp` 0x10004380 is a plain function of the .cpp |
| Sun.cpp | 0x10011f50-0x100123ea | 10/10 | BeforeRender, AfterRender (a lens-flare quad with a function-local static `sMaterial`) and SetParams (0x10012340) added; CreateInstance matches with `__forceinline` on the constructor |
| Sky.cpp + .h | 0x10011990-0x10011f4b | 13/13 | the sky dome: two atlas tiles blended by texture stages 0/1 (SetTiles/SetBlend/SetSunDirection are called by SEnvMgr) |

Findings:
* `.bss` order of two runtime classes in one TU (GeneratorControl): the dynamic objects are laid out
  in reverse walk order (`tools/clorder.py predict`); `g_FastGenHeightClass` is a name chosen so
  that it lands before `g_FastGenSpeedControlClass`, as in the original (0x1002011c/0x10020138).
* `build.json` now also defines `PROPERTY_NOINLINE_GROUP_CTORS` (an existing opt-in of
  property.h, as for Particles.act): EnvColors' nested `new` tree matches only with it (ebx/edi
  otherwise swapped); every other EnvSim TU is unchanged by it.
* `VectorTransform` (0x10003630, out = tr * v) is called out of line with stack arguments by Float
  and GeneratorControl: an external COMDAT (`__declspec(noinline) inline` in EnvSim.h; a `static`
  gets a register calling convention). Its result is stored z, x, y (locals).
* Several in-class bodies are not inlined by cl where the original inlines them (Float's copy
  constructor in Clone, Sun's constructor in CreateInstance, Sky's destructor in `??_G`,
  Float's water height): `__forceinline` reproduces it. Plain `/O2` (= `/Ob2`) does not help here
  (tested on all EnvSim TUs: same counts), so EnvSim keeps `/Ob1`.
* NaN-aware compares: `m_fTimer > 0 && !debug` gives `jne`; `!(m_fTimer <= 0.0f) && !m_bDebug`
  gives the original `jnp` (Flash::Action).
* `tools/es_splice.py` takes the MATCH list from the TU's sh3match progress file
  (`re/progress/envsim/<tu>.json`): rerun sh3match on a TU after editing it, before the relink.
* Sun's BeforeRender/AfterRender/SetParams (0x10012160-0x100123ea) sit after Sun's `??_G`: the
  flare material is a function-local static of AfterRender (0x10020368, guard 0x10020410, atexit
  0x10014980).
* 0x10003af0-0x10003cca (a 4-state weather table and its interpolators, called by SEnvMgr) sits
  between Float and FogDistance: probably its own TU (name unknown).

## Fourth pass (2026-11-02): Clouds, Fog (weather table), ShipWakeRender, VisualDamage, VisualDamageManager

Spliced: 167 functions (14,804 bytes); the residue stays 563.  sh3match 167/182 over the 16 TUs of
`SPLICE_TUS`.

| TU | range | sh3match | notes |
|---|---|---|---|
| Clouds.cpp + .h | 0x10001000-0x100022c7 | 19/21 | CRuntimeProps runtime class (property tree lines 64-78), the `CloudsProgram` vertex program (`new` line 137, program text .data 0x1001d070), SetWindHeading and the weather interpolators called by SEnvMgr. STUB: Action (0x100017f0), BeforeRender (0x10001cb0) |
| Fog.cpp + .h | 0x10003af0-0x10003cca | 7/7 | the 4-entry per-weather parameter table (`FogTable`) and its interpolators; no runtime class, no `__FILE__` |
| ShipWakeRender.cpp + .h | 0x10011020-0x1001198c | 10/11 | the TU starts with the constructor (0x10011020); statics: the program text (.data 0x1002005c), two colours, `g_ShipWakeProgram` (0x100202f8; its errorText is the 0x1002032c the code tests). STUB: BeforeRender (0x10011370) |
| VisualDamage.cpp + .h | 0x100123f0-0x10013c12 | 9/13 | property tree lines 31-39. DIFF: the constructor (store order, codegen-recipes item 2) and AfterRender (the original recomputes `c*k`/`s*k` for every matrix element; cl CSEs them in every form tried). STUB: OnHit (0x10012a20, the decal builder, 0xdf8 bytes) and Action (0x10013820) |
| VisualDamageManager.cpp + .h | 0x10013c20-0x10013e9c | 11/12 | an sController with a second base, the game's `CGameEventListener` (as in sh3.exe's CGameInfo): it registers with the controller answering message 0x95BC8D4 and forwards each hit to the VisualDamage controllers. DIFF: OnEvent (cl delays `push esi` past the first test; the original saves it at entry) |

Findings:
* `GameEvents.h` holds the event interface as EnvSim sees it (CGameEventListener, IGameEventSource,
  the hit event); `0x10013c10` (`xor al,al; ret 4`) is the listener's OnEvent/OnEvent2 after ICF,
  placed at the end of VisualDamage.cpp's range.
* ShipWakeRender::Action matches only written out per element with a local
  (`o = off -= dt*speed; ...; off = o;`): a loop is not unrolled, and the plain compound form re-reads memory.
* Constants: `fld [0x100159f4]` is float 0.0 (sm_dis' "d=0.0078125" is the double view); 2*pi is
  stored as 0x40C90FDA (`6.283185f`, not `6.2831855f`).
* The VisualDamage destructor needs `__forceinline` to be inlined into `??_G` (as Sky's).
* `tools/es3_iat.py IMAGE addr... | vt:ADDR[:N] | s:ADDR` prints import names, vftables and strings.

## Fifth pass (2026-11-02): Rain, SEnvMgr, ShipWake; the from-source link

Every TU of the TU map now exists.  Spliced: 233 functions (27,302 bytes); the hybrid residue stays
563.  sh3match 233/307 over the 19 TUs of `SPLICE_TUS` (EnvColors' destructor 0x10002c60 now matches: 9/9).

| TU | range | sh3match | notes |
|---|---|---|---|
| Rain.cpp + .h | 0x10004ed0-0x1000600f | 10/14 | CRuntimeProps (tree lines 28-43, ExportClass line 27); 2000 `RainDrop`s of 0x20 at +0x84, object 0xfacc; Wrap (0x10005480) wraps a drop into the cylinder around the camera; InitDrops (0x100057d0) uses an inline `RandomRange` whose `+ min` is a float add (`(float)(...) + min`) and a fast sqrt. DIFF: ctor (store order, codegen-recipes item 2), BeforeRender (drop lines; stack frame and dot-product reloads), InitDrops (loop registers; memset form is closest). STUB: Action (0x10005a20) |
| SEnvMgr.cpp + .h | 0x10006130-0x1000e88f | 45/98 | the manager `SEnvMgr` (ISaveLoad + IBaseObject, net type 0xa93d) embedded at +0x40 of the render controller `EnvSim` (exported as "EnvSim", class 0x31e14cee, property tree of plain `new`s, 5 KB, matches); `EnvDate` (0x10006130-0x100062a7); `GreenwichSiderealTime`, `SphericalToCartesian`; the messages CNSEnvMgrMsg/TimeMsg/DateTimeMsg (0xa92e-0xa930: ctors, `??_G`, OnReceive, Serialize, TObjectCreator members; the stream helpers are inline COMDATs). STUB: the astronomy 0x10006340-0x100083b0, the manager's update/animation/weather (0x10008820-0x10009c40, 0x1000b610, 0x1000c400, 0x1000cdf0, 0x1000d8c0), CNSEnvMgrMsg Serialize/OnReceive, EnvSim::BeforeRender (debug text). DIFF: SEnvMgr ctor/dtor, DaysInMonth (leap-year byte register), GetTime (constant relocs), EnvSim::Action, the stream helpers, and the TObjectCreator GetName/GetCreator pairs (bound crosswise: identical `mov eax, imm; ret` shapes) |
| ShipWake.cpp + .h | 0x1000e890-0x10011019 | 10/13 | CRuntimeProps (tree lines 31-91), copy ctor EngAlloc lines 226/242; Message (0x10010eb0) shifts the wake by the origin offset (p2 is the vector). DIFF: ctor (store order), Message (index register order). STUB: Action (0x1000f860, 0x1630 bytes) |

Findings:
* `../MessageNet/IMessageNet.h` (TObjectCreator::CreateObject, line 285) needs `/I ../MessageNet/`
  and `#include "IMessageNet.h"` (build.json; as Mission and game do).
* The messages derive CMessage directly (one vptr store per subobject); an intermediate template
  base adds a store.  The constructor body registers with the default ID manager through a local
  (`SIDNet id = mgr->RegisterObject(this); m_ID = id;`); the dtor needs `__forceinline` to be inlined
  into `??_G`.  The creators are .data objects (vptr statically initialised, Register in the
  dynamic initializer).
* `MSGNET_INLINE_ISAVELOAD_DTOR` (existing opt-in) is defined for EnvSim: ~SEnvMgr restores the
  imported ISaveLoad vftable inline.  The IBaseObject dtor is still out of line in the client
  header (needs a new opt-in in IMessageNet.h, not done: header guard).
* The days-per-month table (.data 0x1001d078) and a float 0.0005f (0x1001d074) sit right after
  Clouds.cpp's first variable, before the star tables; they are defined in Clouds.cpp (FITTED
  placement).  The ~13 KB of tables after them (0x1001d0a8-) are not reconstructed.
* Local `??_G` of Kernel classes come from plain `new`: `??_GsObject` (ShipWake), `??_GsMaterial`,
  `??_GsGeometry` (Rain; SEnvMgr's `new sGeometry` shares it).
* `es4`: no new tools; the property-tree text was generated with a scratch script (pt_props JSON ->
  Clouds-style text with every `new` on its line, or plain `new`s for SEnvMgr).

**From-source link** (`layouts/envsim_src.py`, `test_relink_envsim_src.py`): the 19 TUs in
alphabetical order plus Placeholder1-4.cpp, Kernel/property/MessageNet/SimData/FileManager/Utils
import libraries, msvcrt.lib, kernel32.lib.  81,920 bytes against 147,456; residue 139,843
(differing bytes over the longer file).  Holds: the section names, the Rich record set apart from
Import0 (250 against 274; 24 C++ objects), the import DLL order as a subsequence (FileManager.dll's
only import, LoadTgaTexture, is called by the STUB ShipWake::Action) and every import name/hint
except `??1IBaseObject` (see above).  Does not hold: size, section sizes, IAT positions, Import0.
The phantom model of the hybrid (`envsim_phantoms.json`, the SimData.dll stand-in) is replaced by
the placeholders' dead callers (`// FITTED`).

## Sixth pass (2026-11-03): tables, astronomy, the big Actions; from-source 106,496 bytes

From-source link: 81,920 -> **106,496** bytes, `.text` 0x8b5b -> 0x9dab+ (original 0x139ab), `.data`
0x404 -> 0x33b4 (original 0x346c); residue 139,843 -> **138,258** (`test_relink_envsim_src.py`
RESIDUE_MAX 139,000).  The residue counts differing bytes position by position, so it falls only
where whole sections line up; it will drop sharply once `.text` reaches 0x139ab (the `.rdata`/`.data`
addresses then coincide).  Hybrid: **241** functions spliced (30,085 bytes), residue 563 unchanged
(MATCH_MIN = SPLICE_MIN = 241).  Still missing: ~20.5 KB of `.text` (`tools/res_sizes.py envsim`).

Recovered:
* **.data 0x1001d0a8-0x1002004f** (SEnvMgr.cpp, before the creators): `g_Stars[500]` (EnvStar: RA,
  Dec, magnitude, computed dome position; 0x18 each), `g_DeltaT[190]` (signed char, Delta T for
  1620-1998 by two years), `g_n10020048 = 1`, `g_f1002004c = 111319.484f` (metres per degree).
  The `.data` content is now byte-identical to the original's apart from relocated pointers.
  Generated with `tools/res_tables.py` (shortest float32 round-trip literals).
* **Clouds** Action (0x100017f0) and BeforeRender (0x10001cb0): **MATCH** (21/21).  Action loads the
  weather textures ("data/Misc/" + name via LoadTgaTexture: Clouds is a FileManager importer too),
  finds the WaterReflection controller (0x2F4496D7), scrolls the texture with the wind and runs the
  weather transition; BeforeRender fills 12 shader constants (camera scale x transform, the texture
  transforms, fog, light direction/colours) and draws the transition as two passes.  Devices: the
  wind direction in a `float dir[2]` and `x = U + ...; U = x;` (store order); the camera's +0xF0..0xFC
  scale through a cast macro (client-view padding in Kernel.h).  Members renamed (m_fScrollU/V,
  m_bChanging, m_nFromWeather/m_nToWeather, m_dwColor40/44, m_vDir48; textures are sTexture*).
* **Rain::Action** (0x10005a20; 1,431 of 1,450 bytes): the first frame finds the hierarchy root
  (class 9), creates the drop geometry/material (EngAlloc lines 143/147/148: Action now precedes
  BeforeRender in the file), then intensity, random wind (`RandomBetween`, an out-of-line copy that ICF
  folds with Flash's RandomRange at 0x10003290) and the drops.
* **FastGenSpeedControl::Action** (0x10004670; 930 of 950): saves the generators' parameters (line 193)
  and interpolates them by the smoothed forward speed (`FastGenView`: Particles' generator layout).
* **ShipWake::Action** (0x1000f860; 5,532 of 5,669): written from a Ghidra decompile
  (`ghidra_scripts/ResDecompAt.java` creates the vtable-only functions); EngAlloc lines 331-450 placed
  with `tools/res_linepad.py`.  ShipWake members renamed (m_fTimer, m_bEmitting, m_bEmit, m_fOpacity,
  m_vVel, m_bStopped, m_fLayerFrame, m_nFollow, m_bRemove; ShipWakeVertex age/u0/u1/alpha).
* **ShipWakeRender::BeforeRender** (0x10011370; 1,258 of 1,304) and **VisualDamage::Action**
  (0x10013820; 1,030 of 1,007, lines 442-448).
* **The astronomy** (0x10006340-0x100083b0, 22 functions, all within a few bytes of their size):
  DeltaT, MoonLongitudeTerms/MoonLatitudeTerms (Meeus ch. 47 series, transcribed in the binary's
  evaluation order by `tools/res_x87.py --c`, a symbolic x87 evaluator; the latitude series is the
  exact size), InitStarBrightness, DrawStars, EnvDate's SetZoneFromLongitude/SetZone/
  MoveToLongitude/JulianDay, SunEquatorial, DayFraction, Nutation, HorizontalCoords, StarPositions,
  SunHorizontal, MoonEquatorial, MoonHorizontal, SplitDate, ColorToRGB, FindSkyTextures,
  FindSkyEntries (MATCH: MoonHorizontal, ColorToRGB).  0x10007660 (SunEquatorial) is called with
  its two output pointers in EAX/ECX in the original (a register convention that the static
  function does not get from this compile).
* sh3match: ties between byte-identical candidates now also check the contents of the string
  literals they return (`data_mismatches`): TObjectCreator's GetName/GetCreator pairs (0x1000b300-
  0x1000b370) bind correctly, 6 MATCH.  Before, one of them matched by accident (the creators' `.data`
  section was all relocations, so its content check was vacuous).

New tools (all `res_`): `res_tables.py` (C initialisers from image data), `res_dis.py` (annotated
disassembly of any range), `res_x87.py` (symbolic x87 expressions, `--c` emits C), `res_linepad.py`
(`//@@L<n>` markers -> filler lines for attested `__LINE__`s), `res_sizes.py` (compiled vs original
size of the non-matching functions), `ghidra_scripts/ResDecompAt.java` (headless decompile of
functions Ghidra did not create).

Not done (open): SEnvMgr's manager code (0x100087e0-0x1000d8c0: update 0x1000d8c0 3.8 KB, Init
0x1000cdf0 2.8 KB, 0x1000c820, 0x1000b820, 0x10009150, 0x100095a0, 0x1000c400, CNSEnvMgrMsg
Serialize/OnReceive ...), VisualDamage::OnHit (0x10012a20, 3.5 KB, the decal clipper; its EngAlloc
lines 135-312 are known), the `??1IBaseObject` opt-in in IMessageNet.h (not started: no shared
header was edited), Import0 and the IAT positions.  The x87 transcriptions and the Rain/ShipWake/
GeneratorControl bodies are DIFF: right size, register/scheduling differences.

## Seventh pass (2026-11-03): SEnvMgr's manager code, EnvColors' lookups, VisualDamage::OnHit; no STUB left

From-source link: 106,496 -> **147,456** bytes (the original size), `.text` 0xbbbb -> **0x1365b** (original
0x139ab; 848 bytes short), `.rdata` 0x7116 (0x7102), `.data` 0x346c (exact); residue 138,258 -> **105,859**
(`test_relink_envsim_src.py` RESIDUE_MAX 106,500; 106,937 before the IMessageNet.h opt-in below).  The earlier `.text` figure (0x9dab) predates the sixth
pass bodies; the link drops unreferenced functions (/OPT:REF), so the astronomy written in the sixth pass
only entered `.text` once Init/Update/Animate call it.  Hybrid: **252** functions spliced (34,337 bytes),
residue 563 unchanged (MATCH_MIN = SPLICE_MIN = 252; 252/311).  No `// STUB` annotation is left.
`tools/env7_stat.py` prints the from-source section sizes and residue.

| function | address | size (compiled / original) | notes |
|---|---|---|---|
| SEnvMgr::Init (ISaveLoad slot 3) | 0x1000cdf0 | 2567 / 2760 | finds "Sun"/"Moon" in sObject::globallist, the sky controllers among the children (`strcmp` gives the original `repe cmpsb`), the date/time (mission or arguments), the weather, the foam parameters, registers with the ID manager and creates the three messages |
| SEnvMgr::Animate | 0x1000d8c0 | 3593 / 3781 | multiplayer weather (master: mean ship position -> RandomWeather; others: the received state), the weather change every n hours, the wind towards its target, the fast-generator check every 10 s (a VC7.1 multimap find over the root's ship list, `EnvShipMap`) |
| CNSEnvMgrMsg::Serialize / OnReceive | 0x1000c820 / 0x1000bd90 | **MATCH** / **MATCH** | the 0xAC-byte weather state (`EnvNetWeather`) |
| SEnvMgr::FillWeatherMsg, GetWeather, UpdateSky, InstantSave | 0x100095a0, 0x100088c0, 0x100090e0, 0x10009d70 | **MATCH** | |
| SEnvMgr::Update | 0x1000c400 | 1068 / 1053 | lights, sky and scene colours from EnvColors; ShipWakeRender's two colours (`g_dwShipWakeColor*`, .data 0x10020060) are the fast-particle colours |
| EnvSim::BeforeRender | 0x1000b820 | 1302 / 1176 | debug compass (4 sPoints, function-local static sMaterial) and text |
| UpdateTime, UpdateSun, UpdateMoon, UpdateMoonPhase, UpdateWaves, RandomWeather, SetWeather, SetTime, GetFogRange | 0x10008920-0x10009c40, 0x1000b610 | each within ~100 bytes | UpdateSun is 836/836 |
| EnvColors LerpColor, GetFloat, GetColor | 0x10002b10, 0x10002f30, 0x10002fc0 | **MATCH** | plus FindWeather (170/170), GetFloatAt, GetColorAt (-12 each); EnvColors 12/15 |
| VisualDamage::OnHit | 0x10012a20 | 3330 / 3580 | the decal builder; EngAlloc lines 135-348 placed with `res_linepad.py`; helpers (`VDVertex`, `VDDist2`, `VDSqrt`) at the end of VisualDamage.h |

Findings:
* **`MSGNET_INLINE_IBASEOBJECT_DTOR`** (new opt-in of IMessageNet.h, EnvSim's build.json only; header
  guard: no regressions; ENGINE_HEADERS.md): `~IBaseObject` inline in the client view.  ~SEnvMgr
  (0x10008770) now MATCHes and the from-source link no longer imports `??1IBaseObject`
  (`KNOWN_EXTRA_IMPORTS` is empty).
* `SunHorizontal` takes a sixth pointer argument (both callers push it; unused by the body).
* Sun::SetParams' fourth argument is a float (the halo reflection fade); Sun's `m_n54` is now
  `m_fReflection` (Sun still 10/10).
* SEnvMgr's layout is complete (`SEnvMgr.h`); the helper types moved to the new `SEnvMgrNet.h` to keep
  SEnvMgr.h's attested `__LINE__` 341 (`EnvSimClass::CreateInstance`).
* The stream helpers (ReadInt 0x10008140, SerializeShort 0x1000b4a0, WriteInt 0x1000b560) are still emitted
  (the object has them and CNSEnvMgrMsg::Serialize matches its calls into them), but sh3match now binds
  their comment annotations to `??_E` adjustor thunks (similarity binding); `res_sizes.py` therefore shows
  them at 8 bytes.  Fixed in the .text gap pass (binding markers).

## .text gap pass (2026-11-03): closing the from-source `.text` gap

From-source link: `.text` 0x1365b -> **0x1380b** (original 0x139ab: 416 bytes short, from 848; the size of
the file and of the other sections unchanged), residue 105,859 -> **105,501** (`test_relink_envsim_src.py`
RESIDUE_MAX 105,800).  Hybrid: **254** spliced (34,548 bytes), residue 563 unchanged (MATCH_MIN = SPLICE_MIN
= 254; 254/311).  New tools (all `gap_*`, read-only helpers): `gap_align.py` (difflib alignment of one
compiled function against the original, so a missing block is one hunk; `--noreg`, `--calls`,
`GAP_EXTRA_FLAGS` for scratch flag experiments), `gap_tumap.py` (per-function / `--objs` per-object offsets
of a from-source link against the original, from link's .map), `gap_syms.py` (compiled function sizes of
a TU), `gap_hybrid.py` (hybrid splice line and residue).  Per object the remaining shortfall is
ShipWake -128, SEnvMgr -96, VisualDamage -64, ShipWakeRender -48, Float -32, the rest within 16.

| function | before -> after (compiled / original) | what closed it |
|---|---|---|
| VisualDamage::OnHit 0x10012a20 | 3330 -> 3536 / 3580 | the entry check is `|dir|^2 < 0.001` (not dir[0]); the face test picks the farthest vertex with `D0 > D1 && D0 > D2` / `D0 <= D1 && D1 > D2` / else (one k = f2 block, as cl merges it), the inverse-sqrt bits per branch (`VDRSqrt`) and the multiply in the shared test; vertex/normal copy through `dv`/`sv` pointers |
| SEnvMgr::Animate 0x1000d8c0 | 3593 -> 3761 / 3781 | `if (m_bMaster) send else receive` (was reversed); one `net` flag set by the timer (master) or by `m_bNetWeather` (others), then `if (net) { if (m_bMaster) change else copy }` (cl threads the flag into jumps); `period` an `int`; the ship loop is a plain 32-iteration loop (cl unrolls it 8 times: the seventh pass's FITTED 8-per-iteration form is gone) with the ship re-read through `m_pRoot` |
| EnvShipMap::find 0x1000d850 | 81 -> 104 / 104 | the VC7.1 `_Tree::find` shape: `lower_bound` (`Lbound`) then `where == end() || key < where.key ? end() : where` (identical code) |
| SEnvMgr::Init 0x1000cdf0 | 2567 -> 2632 / 2656 | `minute = time - hour * 100`, `month = (date - year * 10000) / 100` (no idiv); the light clamp as `!(1 < l) && !(0 <= l)`; the camera position sums in locals and the three conversion factors as separate statements (cl folds `x * c1 * c2 * c3` into one constant otherwise); `if (root) ... else` order; GetFogRange inlined |
| SEnvMgr::GetFogRange 0x100087e0, SetWeather 0x10008820 | **MATCH**, **MATCH** | GetFogRange is an `inline` switch with a fall-through `case 0` (out of line only in Animate); the callers clamp with `<=` / `>=` |
| UpdateWaves 0x10009150 | 996 -> 1078 / 1100 | the wave records indexed (`m_waves[lo].x`) instead of references; `hi < 3u`, `!(wave < start)`; the `t` clamp inside `if (lo < hi)` |
| DrawStars 0x10006e50, EnvSim::BeforeRender 0x1000b820 | 1392 -> 1279 / 1257, 1302 -> 1176 / 1176 | the sPoint tails (`_unk_0x2c`) are an inline `memset` per point (codegen-recipes item 17: the zeros of the next point come from the previous memset's register) |
| the stream helpers ReadInt/SerializeShort/WriteInt | now bound to their own symbols | a `#define ENV_BIND_<NAME> CEnvMsgStream::<Name>(` line under each comment annotation gives sh3match a definition line (FITTED binding marker; the in-class bodies themselves are unchanged and still DIFF by registers) |

Tried without effect: VDDist2's term order (cl emits the same code for all orders); a plain/unsigned
UpdateMoonPhase loop (cl still unrolls both 2-iteration loops, the original keeps them: open); ShipWake's
face-index loop written per branch (cl merges the branches the original keeps).

## TU map (from `__FILE__`, link order = alphabetical)

The class headers (`e:\ubi_projects\...\src\envsim\<Class>.h`) are Clouds,
DisableTransparentSorting, EnvColors, Flash, Float, FogDistance, GeneratorControl, GlobalWind,
Moon, Rain, RangeFog, SEnvMgr, ShipWake, ShipWakeRender, Sky, Sun, VisualDamage and
VisualDamageManager. `../MessageNet/IMessageNet.h` is also attested.

The `.cpp` files with `__FILE__` references, at srcmap addresses:

| file | address |
|---|---|
| Clouds | 0x10001000 |
| EnvColors | 0x10002450 |
| Flash | 0x10003040 |
| Float | 0x10003690 |
| FogDistance | 0x10003cd0-0x10003f23 |
| GeneratorControl | 0x10003f30 |
| Rain | 0x10004ed0 |
| ShipWake | 0x1000e890 |
| VisualDamage | 0x100123f0 |

The other classes most likely have their own TU at their alphabetical position, which gives 21
game objects. This is not verified.

## The all-blob relink (tools/es_actblob.py)

The game objects are verbatim original bytes. Everything link makes or pulls itself is real:
* the import libraries: mkimplib with this image's hints, and `build/implib/Kernel.lib`;
* the VC7.1 CRT members;
* the IAT, the import directory and the hint/name table;
* `.reloc`.

How the blob is tied to the link:
* **Relocations.** Every DIR32 of the original's `.reloc` inside a blob becomes a COFF
  relocation. REL32 calls into thunks and the CRT come from an exact-target scan. REL32 between
  blob sections come from Ghidra's refs.tsv.
* **Load order.** The first object references the imports in the original hint/name order, so
  thunks and descriptors come out in the original order. CRT statics are interleaved at their
  places (`crt_refs`).

Findings:
* **`__fltused` loads `dllsupp.obj`.** It has empty `.text`/`.data` aligned 16, which is the 4
  int3 bytes before `__ftol2` (0x100140c0). Compiled objects reference `__fltused`.
* **`.reloc` reserve.** The original has 613 more reserved entries than relocations (discarded
  COMDATs). They are carried by an unreferenced COMDAT (`reloc_ballast`, 487 because each
  phantom stub counts twice).
* **Phantoms.** Rich Import0 274 = 211 imports + 63 phantoms. The two extra `93/3077` records
  need an all-phantom import library between MessageNet and FileManager. Its name string
  survives in `.idata$6`, and the `.rdata` size fits an 11-character name (SimData.dll is used).
  The placement comes from `tools/es_iatfit.py fit 63 --dll SimData.dll@197`
  (`layouts/envsim_phantoms.json`); 34 IAT slots still differ.
* The CRT `.bss` commons (`__adjust_fdiv`, `__pRawDllMain`, `__onexitend/begin`) end `.data`.

## Fitted, not recovered

* .text gap pass: `VDRSqrt`, `Lbound`, the `ENV_BIND_*` binding markers (not source), the `VD_F`/`VD_D`/
  `VD_EDGES` macros of OnHit and the `net` flag of Animate (equivalent forms chosen for the code shape);
  `// FITTED` code: none new (the seventh pass's 8-per-iteration ship loop is replaced by a plain loop).

* Seventh pass: the file `SEnvMgrNet.h`; every new name (SEnvMgr's members and methods UpdateTime,
  UpdateSun, UpdateMoon, UpdateMoonPhase, UpdateSky, UpdateWaves, FillWeatherMsg, RandomWeather,
  GetFogRange; `EnvMissionInfo`, `EnvNetWeather`, `EnvShipNode`/`EnvShipMap`/`EnvShipList`,
  `IEnvWaveSurface`, `IEnvFastGenClass`, the message fields; EnvColors' FindWeather/GetFloatAt/
  GetColorAt/GetFloat/GetColor/LerpColor; `VDVertex`, `VDDist2`, `VDSqrt`, `s_fDateTimeTimer`,
  `s_fLastMoonAzimuth`, `s_nGusts`).  Devices: the `ENV_AT`/`ENV_MISSION`/`ENV_FOAM`/`ENV_OBJROOT`/
  `ENV_OBJCTLS`/`VD_*` offset macros (game-root and client-view fields); `// FITTED` code: the ship-slot
  loop of SEnvMgr::Animate written 8 slots per iteration (the original's shape, source unknown).

* Sixth pass: every name of the astronomy functions and the tables (`g_Stars`, `g_DeltaT`, `EnvStar`,
  `g_n10020048`, `g_f1002004c`); `RandomBetween`, `FastGenView`, `RainVec`, `InitStarPoint`; the
  renamed members of Clouds, Rain, ShipWake, VisualDamage.  The term grouping of
  MoonLongitudeTerms/MoonLatitudeTerms is the binary's evaluation order, not attested source.
  Devices: the `CAM_F`/`SWR_MAT_COLOR` offset macros (client-view padding), `RainVec` block copy,
  `float dir[2]` in Clouds::Action.  `// FITTED`: none new (no stand-in code).

* Fifth pass: Placeholder1-4.cpp (all `// FITTED`: dead callers of fitted phantom imports, chosen
  among exports EnvSim does not import, and the four Rich object slots); `g_f1001d074` and
  `g_nDaysInMonth` in Clouds.cpp (names and file); the class names SEnvMgr/EnvSim/EnvDate/
  EnvSkyParams/EnvWaveParams/CEnvMsgStream/IEnvMPSession, every member name of Rain, ShipWake and
  SEnvMgr; Rain.cpp, ShipWake.cpp, SEnvMgr.cpp as file names of the code (the headers are attested,
  Rain.cpp/ShipWake.cpp are attested by `__FILE__`).  Devices: `__forceinline` on the message dtors
  (ENVMGR_MSG), `memset` in Rain::InitDrops.
* The phantom import names and their placement (`envsim_phantoms.json`) and the all-phantom
  DLL's name (SimData.dll) are fits. Only the counts are evidence (Rich, `.rdata` size).
* `FogDistance`'s field names, `EnvSim.h`, and the static `g_FogDistanceClass` (its name; the
  address 0x10020100 is attested).
* The hybrid has no `// FITTED` code: its 22 empty objects stand in for the Rich object count (the from-source link uses Placeholder1-4.cpp instead).
* The second-pass TUs: the .cpp file names (only the headers are attested) and the member names;
  the runtime-class names are attested.
* Fourth pass: Fog.cpp/Fog.h, `FogTable` and all its member names (the TU and class are not attested; "Fog" is chosen for the alphabetical link order); GameEvents.h; all member names of Clouds, ShipWakeRender, VisualDamage and VisualDamageManager; `CloudsProgram`, `g_szCloudsProgram`, `g_szShipWakeProgram`, `g_dwShipWakeColor*`. The .cpp names ShipWakeRender.cpp and VisualDamageManager.cpp (their headers are attested).
* Devices, not source (fourth pass): `__forceinline` on `~VisualDamage`; ShipWakeRender::Action written out per element.
* Third pass: member and helper names (`RandomRange`, `VectorTransform`, `VectorLerp`,
  `FloatWater`, `FastGenParams`, `SkyTileDesc`, `EnvWeatherType`, the Sky and Sun methods), `g_FastGenHeightClass` (chosen for
  the `.bss` order), Sky.cpp (only Sky.h is attested), `GAMEROOT_CLASSID` in EnvSim.h.
* Devices, not source: `__forceinline` on Float's copy constructor and `FloatWater::GetHeight`,
  Sun's constructor, Sky's destructor and EnvColors' copy constructor; `__declspec(noinline)` on
  `VectorTransform`.

## Open items

* The IAT order: 34 slots. A better phantom search, or the real per-DLL counts.
* The Rich record order: the blob object puts 96/3077 earlier. Compiling TUs will fix it.
* DIFFs: VisualDamage's constructor, AfterRender, OnHit and Action, VisualDamageManager::OnEvent,
  ShipWakeRender::BeforeRender, Rain's Action/BeforeRender/InitDrops.
* From-source link: `.text` 416 bytes short (.text gap pass; per object ShipWake -128 (Action -137: register
  allocation and branch merging), SEnvMgr -96 (UpdateMoonPhase +55: cl unrolls the 2-iteration loops the
  original keeps; Animate -20, Init -24, UpdateWaves -22), VisualDamage -64 (OnHit -44), ShipWakeRender -48,
  Float -32 (Action: `this` in ebx, item 20)); the phantom set (Import0 250/274), IAT positions.
* SEnvMgr: the manager's ctor (store order); every seventh-pass manager body is DIFF (see
  the table); the stream helpers are bound (gap pass) but DIFF (registers, a dead local store in ReadInt).
* EnvColors: FindWeather, GetFloatAt, GetColorAt (DIFF).
* GlobalWind::SetWind, Float::Action,
  FastGenSpeedControl's constructor (store order) and Action (0x10004670).

## literal_scan pass (2026-11-04)

`tools/literal_scan.py envsim`: 36 -> **0** suspects. SEnvMgr.cpp: the astronomy (SunEquatorial, Nutation,
HorizontalCoords, StarPositions, MoonEquatorial) multiplies by the double 0.017453291681077746 (0x10016fd0, =
(double)3.1415925f / 180), not by the promoted float: `ENV_DEGD` (FindSky* keep the float `ENV_DEG`);
StarPositions' altitude is a `float` (`fcomp dword -0.31415924f`); DrawStars' twinkle is `5.0f * (Random32() *
2^-32)` and `(float)(0.4f * (...)) + 0.6f` (was 4.0f, and cl folded the float chain); SetZoneFromLongitude /
MoveToLongitude `0.06666667f * (lon * 57.295784f)` (cl folds `lon * a * b`; SetZoneFromLongitude now **MATCH**);
UpdateTime `0.017453292f * (0.0083333f * (x * 0.01f))` (three multiplies). VisualDamage::OnHit:
`(float)(2.0f * (Random32() * 2^-32)) - 1.0f` (`fadd st,st`, `fsub dword 1.0`). Rain::Action: 0.040000003f
(0x3d23d70b, one ulp above 0.04f). Rule: cl folds `x * k1 * k2` into one constant; `k2 * (x * k1)` keeps both.
Results: SEnvMgr 61 -> 62 MATCH (MATCH_MIN/SPLICE_MIN 255); hybrid residue 563 unchanged; from-source
`.text` 0x1380b -> 0x1383b (original 0x139ab) but the positional residue 105,501 -> 105,874 (`.rdata`/`.reloc`
shift; RESIDUE_MAX 105,900).

## gap2 pass (2026-11-04)

Hybrid: **262** spliced (was 255), residue 563 unchanged (MATCH_MIN = SPLICE_MIN = 262). From-source link
unchanged (residue 105,874, `.text` 0x1383b against 0x139ab). literal_scan 0 suspects.

* New annotations of exact matches found with `tools/gap2_unannot.py` (compiles a TU, masks relocation
  fields, searches the original `.text`): `EnvShipMap::find` 0x1000d850 (in-class, SEnvMgrNet.h; bound by
  its exact bytes), the inline `<math.h>` `floorf` 0x100015a0 (Clouds), and the dynamic initializers
  0x100148a0, 0x100148d0, 0x10014900 (SEnvMgr), 0x10014690 (ShipWakeRender), 0x10014700 (Sky).  SEnvMgr
  62 -> 66 MATCH, Clouds 22/22.
* UpdateMoonPhase (open): the original keeps both 2-iteration loops (`dec ebp` counter for the first,
  `cmp ecx, 8 / jl` for the second, the byte offset and the shift amount one IV).  Written as
  `for (i = 0; i < 8; i += 4)` with `uv[k][i >> 2]` and the uv pointer re-read through the geometry in the
  second loop, cl keeps both loops too (523 bytes against 555; ours unrolled: 610), but indexes with
  `(i >> 2) * 4`; not kept, since it moves the object size further from the original's.  The source form
  that keeps the loops *and* folds the index is not found.
* ShipWake::Action, Float::Action, the other per-function gaps of the .text gap pass: not attempted.

## Shift-profile pass on the from-source link (2026-11-04, new owner)

New tools, all of which work on any image:
* `shiftprof.py`: shift steps;
* `objshift.py`: per-object start shift and span;
* `fnsizes.py`: per-function size deltas, both extents up to the int3 padding;
* `symdiff.py`: the shift-free code residue, each function at its own address with relocation
  fields masked;
* `imgcmp.py`: sbs, split, buckets, rdseq.

**Size sources** (`fnsizes.py`, ours - original, before this pass):

| object | bytes |
|---|---|
| ShipWake::Action | -137 |
| ShipWakeRender::BeforeRender | -46 |
| VisualDamage::OnHit | -44 |
| GeneratorControl (FastGenSpeedControl::Action -20, `$E5`) | -44 |
| Float::Action | -30 |
| SEnvMgr (17 functions from -1 to -26) | -118 |
| EnvColors (GetFloatAt/GetColorAt -12 each) | -24 |
| Rain::Action | -9 |

**Fixed:**
* **Behaviour fix: `DayFraction` 0x10007790 is the lunation phase.**
  * The original subtracts 2423407.0 (a reference new moon, JD) and multiplies by 1/29.5306 (the
    synodic month) before taking the fractional part: `fsub qword [2423407.0]`,
    `fmul qword [0.03386317921071702]`.
  * Ours returned the fraction of the Julian day. Now
    `(date->JulianDay() - 2423407.0) * (1.0 / 29.5306)`: **MATCH**.
  * The function name is ours. `m_fDayFraction` (+0xC0) holds this phase, and UpdateMoon's
    `m_fDayFraction + 0.03125f` (1/32) indexes the moon phases.
* `SplitDate` 0x100081a0: `int mm = (ymd - *y * 10000) / 100;`. The original takes the remainder
  by multiply-back, not idiv: **MATCH**.
* `EnvDate::SetZone` / `MoveToLongitude`:
  * the original compares `t < 0.0` against a double constant;
  * it adds or subtracts 86400 before calling PrevDay/NextDay, then calls one SetTime;
  * now the original size (0xb9/0xe3); the rest is register order.
* **Result:**
  * SEnvMgr's size delta is 0 in total;
  * symdiff code 22,279 -> 22,179;
  * positional residue 105,874 -> 105,904 (the test bound is re-set with this reason);
  * SEnvMgr.cpp sh3match 66 -> 68.

**Open:** the remaining SEnvMgr deltas are x87 spill/scheduling (named double locals such as
`T2`, e.g. HorizontalCoords, SunEquatorial, UpdateTime), and the per-object items above.

## Logic audit (2026-11-04)

`sh3_audit.py` was run over all EnvSim TUs (32 functions with differences), and every call and
constant difference was read by hand. Apart from DayFraction (fixed above) there is no behaviour
difference:
* UpdateMoonPhase: the same constants and tests in a different loop shape.
* FindWeather: the same clamp; ours stores immediates.
* InitStarBrightness and SetTime: a float vs double spelling of 1.0/20.0, the same value.
* Animate: the original calls `_floorf`, ours `floor`; both give the same result for these values.
* DrawStars, Rain::Action: cached imports and helper names.

## Size pass (2026-11-09)

No size change (`.text` 0x1386b against 0x139ab, residue 105,904; tests green).  EnvColors::GetFloatAt /
GetColorAt: the search loop breaks on `!(x > alt)` and the clamp is `t = lo < i ? ... : 0.0f; if (t < 0) t = 0;
else if (t > 1) t = 1;` (the original's block order); what is left of their -12 bytes each is the loop-top
alignment (`jmp` over 8 bytes of padding: the original's loop is rotated from a top-tested loop, but every
`while`/`for` form tried is unrolled 4x by cl) and the prologue order (`push edi` before the loads).  Looked
at, not changed: ShipWake::Action (-137: register and block-order differences spread over the function),
Float::Action (-30: the original keeps `this` in edi and re-reads/stores `world.t[1]`).  See sh3collisions.md
"Size pass (2026-11-09)" for the whole-vector-copy rule found there.

## Second size pass (2026-11-09)

Residue 105,904 -> **105,870** (RESIDUE_MAX 105,880), `.text` 0x1386b -> 0x1389b (320 -> 272 bytes short), symdiff
22,175 -> **21,399**; hybrid MATCH_MIN/SPLICE_MIN 262 -> 264 (a recount: the bound was below the total).
* ShipWakeRender::BeforeRender 0x10011370 (-46 -> **0**, similarity 98%, register choice only): the view vector in
  two steps (`v = cam - obj; v -= g->center`, the original's operation order), and both fade factors through a clamp
  macro `SWR_CLAMP01(x) = 1 < x ? 1 : (0 > x ? 0 : x)` (FITTED name; the original loads 1.0/0.0 and compares
  `fcomp st(1)`, and multiplies `1.0f * fade` in the clamped arm).  Shape only, apart from a NaN `k`/`h`, which the
  original passes through and ours clamped to 1.
* Looked at, not changed: VisualDamage::Action and OnHit (sh3_audit's call differences are the import caching
  choice: the original caches SetTexEnvFunction / calls EngAlloc directly), Float::Action (the original re-reads
  `m_pWater` [this+0x40] at each use with `this` in edi; ours caches it).

## Parked-list lead (2026-11-10)
Before resuming the x87 size gaps here, check codegen-recipes.md items 31 (re-read members, separate statements) and 32 (a scalar kept on the x87 stack and popped means a `double` local in the source).

## psw3 pass (2026-11-10)

Cut short: the caller stopped the pass early because the priority moved to sh3.exe. One change was kept. Hybrid MATCH stays 264 (MATCH_MIN/SPLICE_MIN unchanged). The from-source residue goes from 105,870 to 105,871, a positional effect that stays inside RESIDUE_MAX 105,880, and `.text` is unchanged at 0x1389b. Tests are green.
* **InitStarBrightness 0x10006de0** (40 -> 1 byte diffs; shape only, same values):
  * The original takes the reciprocal once before the loop as a float constant (`fdivr dword [1.0f]` at +0x29) and then multiplies by `st(1)` in the loop.
  * Its loop counts with a pointer compare (`cmp eax, &g_Stars[500].m_fMag / jl`). Ours counted down in ecx (`dec ecx / jne`).
  * Now `double inv = 1.0f / exp(..); for (int i = 0; i < 500; i++) g_Stars[i].m_fMag = (float)(1.0f - exp(..) * inv);`. Both the index loop and the `inv` local are FITTED.
  * Rule: a `for (EnvStar *s = ..; s < end; s++)` pointer loop becomes a down-counter, while the index loop keeps the original's pointer compare.
  * Left: `fsubr qword [1.0]` against the original's `fsubr dword [1.0f]` at +0x54. cl widens the `1.0f` of `1.0f - double` to a qword constant, but keeps a dword for `1.0f / double`. Not solved.
* Looked at, not changed:
  * GetTime 0x10006290: only the `.rdata` placement of 60.0f/3600.0f (reloc artefact).
  * SunHorizontal 0x10007c10: one `lea eax` scheduled before the `fmul qword` (orig) or after it (ours), plus the 1/36525 constant's placement.
  * DaysInMonth 0x10006160: the leap-year flag goes to a byte register `dl` in the original (`sbb dl,dl / inc dl`) and `ecx` in ours, and the original's `%400` tail is reversed. Probably `IsLeapYear` returns `bool` through a different inline shape. Not tried.
* Not reached: the rest of the sweep list (`lsdiff.py envsim`), including the parked items (Float::Action, UpdateMoonPhase, GetFloatAt/GetColorAt, VisualDamage::AfterRender, ShipWake::Action).
