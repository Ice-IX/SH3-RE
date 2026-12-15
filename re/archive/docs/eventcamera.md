# EventCamera.act: rebuild from source (second pass)

`EventCamera.act` (24,064 bytes, 5 exports; `E:\SH3\vanilla\steam\EventCamera.act`, identical to the
GWX copy) is rebuilt from source with the recipe of [cameramanager.md](cameramanager.md). The
relink has the original size, Rich header, section table (RVAs, raw sizes, .text/.data virtual
sizes), import directory (names and hints), export names, `.CRT$XCU` table and .data/.bss layout.

* **Source:** `src/silenthunter_root/silenthunter3/src/EventCamera/`:
  * `EventCamera.cpp` (`.\EventCamera.cpp`; EngAlloc lines 46-51, 203, 265, 419, 421): the camera,
    EventProps, the listener, the two runtime-class globals;
  * `EvLaunch.cpp` (new, name not attested): GetTarget, SetLocal, the five EvLaunch* detectors and
    their `TRuntime<...>::rtClass`;
  * `EventCamera.h` (`...\src\eventcamera\EventCamera.h`; lines 77, 92, 185);
  * `../Utils/TRuntime.h` (`__FILE__` `../Utils/TRuntime.h`: build.json `/I ../Utils/`; lines 28/38);
  * `Placeholder.cpp` (Rich header: 4 C++ objects = EventCamera.obj, EvLaunch.obj, a CRT object
    and one empty object), `build.json` (`/O2 /Ob1 /MD /W3`, `"image": "eventcamera"`).
* **Function check:** `sh3match.py` on both TUs: **83/88 MATCH** (EventCamera.cpp 37/40,
  EvLaunch.cpp 46/48; the dynamic initializers and atexit thunks are annotated too).
* **Rebuild:** `python re/tools/relink.py re/layouts/eventcamera.py`: **12,289 differing bytes** (12,559 before GetEventSetup matched, 2026-11-03),
  same size (first pass: 19,727 bytes and 512 bytes short).
* **Test:** `re/tests/test_relink_eventcamera.py`: link, residue bound, sh3match total (>= 82),
  Rich header, section table, `.data` size, the seven `.CRT$XCU` slots, imports with hints,
  exports; byte identity is an expected failure.
* **Ghidra export:** `re/analysis/EventCamera/` (+ `exports.tsv`).

## What the DLL contains

| class | role |
|---|---|
| `CEventCamera : sController` (0x49C, class 0x37C60C06, runtime class "EventCamera") | messages 1..17 start an event (StartEvent): the waypoint object of that event (below "EventCamera_Waypoints", tagged with EventProps) gives the camera/target start waypoints, which are attached to the source/target objects; a FollowPath controller moves its camera object; -97 stops. Camera shake on torpedo impact (`data/cfg/EventCamera.cfg` [TorpedoImpact]), blur parameters (message -95), event names (-94). |
| `EventProps : sRuntimeInstance` (0x68) + `EventPropsClass` | waypoint tag "EventProps": Event, Priority, IntrSamePrio, LifeTime, WpCameraStart, WpTargetStart |
| `IEventListener`, `CHitListener` (EventCamera.cpp) | registered with the game object at root+0x818 (message 0x095BC8D4); forwards torpedo hits (event 5) to OnHit |
| `EvLaunchTorpedo/DepthCharge/Ship/Plane/Bomb : TRuntime<...>` (EvLaunch.cpp) | detectors on the game objects; their `rtClass` are the exports |

## Two translation units

The first pass had everything in EventCamera.cpp. Three independent observations put the detectors
into a second object linked after EventCamera.obj:

* **`.CRT$XCU`:** the original has seven contiguous initializer slots. cl 13.10 gives a template
  static data member (`TRuntime<...>::rtClass`, also as an explicit specialization or with
  `template class`) a COMDAT `.bss` section and an associative COMDAT `.CRT$XCU` entry, and when
  such an entry follows non-COMDAT initializers of the same TU it opens a new `.CRT$XCU` section
  pre-filled with as many zero bytes as the TU's table already holds (one zero gap per earlier
  initializer). With the rtClass definitions in a TU without other initializers there is no gap.
  Only a full class specialization gives a non-COMDAT rtClass (scratch tests in the session).
* **`.bss`:** original order `identity`+guard (GetEventSetup), `g_EventPropsClass`,
  `g_EventCameraClass`, `cosMax`+guard (EvLaunchBomb::Action), the five rtClass. Function statics
  get COMDAT sections in compile order, so Bomb::Action's static after the non-COMDAT .bss of the
  camera TU means a later object.
* **Emission order:** GetTarget and SetLocal (no pending references, so never deferred) follow the
  end-phase functions CEC(), Action and CEventCameraClass::CreateInstance; they can only be the
  start of the next object.

`EventCamera.cpp` keeps the runtime-class globals (names `g_EventPropsClass`/`g_EventCameraClass`
chosen with `clorder.solve` for the .bss order; each defined after its class's constructor, see
the thunk rule below).

## Emission order of EventCamera.obj

Original order: in place IsActive, Sub3, Clamp, IEventListener::OnEvent (fold of the three
in-class `return false`), EventPropsClass(), ??_GCCopyProp, ??_GCStrProp, GetClassID, IsKindOf,
EventProps(EventProps&), GetRuntimeClass, ShakeAxis, Apply, Start, Update, GetClassID (CEC-class),
~CEventCamera, IsKindOf, GetRuntimeClass, FindChild, Attach, GetEventSetup, OnHit; end phase
sweep 1 Clone, CreateInstance(EventPropsClass), ??_GEventProps, ??_G(IEventListener), ??_GCEventCamera,
StartEvent, ??_GsAutoPointer, Message, CHitListener::OnEvent; sweep 2 CEventCamera(), Action,
CEventCameraClass::CreateInstance. Source features that reproduce it (all verified on the real
compiler, `re/tools/ec_objdis.py` lists our COMDATs in order):

| feature | how |
|---|---|
| ??_GCCopyProp/??_GCStrProp in place after EventPropsClass() | operator new/delete from Kernel.h (no `KERNEL_DEFER_OPERATORS`); CStrProp's client-view constructor as an in-class noinline body like CCopyProp's (`PROPERTY_NOINLINE_CSTRPROP_CTOR`, opt-in in property.h): without it ??_GCStrProp comes after GetClassID |
| IsKindOf(EventProps) before the copy constructor | defined out of line in EventCamera.cpp (the copy ctor is the first EventProps-vftable user, GetClassID follows it and folds into EventPropsClass's) |
| EventProps(list) inlined into EventPropsClass::CreateInstance | `__forceinline` in EventCamera.cpp after EventPropsClass() (plain `inline` is compiled late and not inlined) |
| ??_GEventProps (38 bytes, vftable store) in sweep 1 | `virtual ~EventProps();` in the class, `inline` body at the end of the file |
| the constructor at lines 187-266 emitted after OnEvent (sweep 2) | `CHitListener::CHitListener` is an inline defined after Message: it is itself deferred (sweep 1, it waits for the generated IEventListener ctor), so the CEventCamera ctor that inlines it moves to sweep 2 |
| ??_GCEventCamera in sweep 1 | the constructor is defined before ~CEventCamera (its IL is after the ctor, and it waits for the later dtor) |
| GetClassID(CEC) at 0x1700 | CEventCameraClass's constructor is an `inline` defined in EventCamera.cpp right before the CEventCamera ctor (its vftable-only virtuals get their IL there; CreateInstance waits for the ctor) |
| StartEvent in sweep 1 | the start-waypoint reset of the stop branch is `__forceinline Detach(obj, parent)` defined after StartEvent (the code shows it inlined twice with the pointer in edi) |
| Action in sweep 2 | defined after the ctor and before StartEvent (it waits for StartEvent) |
| Message, OnEvent in sweep 1 / OnHit last in place | OnHit (called, not inlined) is defined at the end of the file; `UpdateEnabled` is `__forceinline` at the end (plain `inline` stops being expanded after five uses in Message) |
| atexit thunks in definition order | each global defined after its class's constructor (`G::G(){}` then `G g;`); a global defined before its constructor makes cl compile that object's thunk last |

## Function findings

* `IsActive` (0x1000) is `return m_fTime != 0.0f` (bool, but `mov eax, 1`/`xor eax, eax`).
* `ShakeAxis`: `if (!(phase < 0.0f)) sign = 1.0f;` and `sign * (f * amplitude)`.
* `sCameraShake::Start`: `Random01()` returns `float`; `RandomRange(lo, hi)` is
  `(float)(Random01() * (double)(hi - lo)) + lo` with `if (lo >= hi) return hi;`; the axes are
  `RandomRange(0.4f, 0.6f) * RandomSign()` etc. (the double constants 0.2000000179, 0.1999999881,
  0.1500000060 are the float differences), `RandomSign()` is `RandomRange(-1.0f, 1.0f) < 0.0f ? -1 : 1`.
* `FindChild`: one `?:` return.
* `GetEventSetup` (MATCH since 2026-11-03, codegen-recipes item 20): the original hoists `&identity`
  into esi before the 5/10/default dispatch (a CSE'd address constant competing for a register).
  Case 10 ends with its own `*tgtTr = identity; *camTr = *tgtTr; return true;`, which cl merges with
  the common tail after the switch: the code is the same, but the IL has one more reference to
  `identity`, enough to hoist it (+5 bytes, the original byte for byte).
* `GetEventSetup` case 1 tests `src->local.t[0]` (left/right launch) and `t[2]` (rear), not
  `t[2]`/`m[2][1]`.
* `Message`: first switch case order -98, -96, -95, -94, (-99, default), -91; `memset((void *)p1, 0, 12)`
  for -95; -91 is `if (ctl) { ctl->Stop(); return 0; } return Message(-97, 0, 0);`; second switch
  -100, -93, -92, then -97/1..17; the player is re-read from the root each time.
* EvLaunch: the distance code takes `float *p = obj->world.t` (DepthCharge, ~EvLaunchTorpedo, Bomb);
  ~EvLaunchTorpedo initialises its event table after SetLocal; EvLaunchBomb's constructors clear
  m_pBomb before m_pWeapons; `template class TRuntime<...>` explicit instantiations are needed for
  Clone/CreateInstance to inline the detectors' constructors.
* The CameraParams near plane is 0x3DCCCCCC (`0.099999994f`); `(atan(0.5f) + atan(0.5f)) * 57.295784f`.

## Residue (12,289 bytes)

* **Two ICF survivor positions.** The `??_G` that stores IEventListener's vftable sits at 0x1b10
  (sweep 1, between ??_GEventProps and ??_GCEventCamera) in the original; ours keeps
  ??_GCHitListener after Message (its IL follows the late CHitListener ctor). The
  CRuntimeProps-derived `??_G` group (EventPropsClass, CEventCameraClass, the five RuntimeClass)
  keeps a copy at 0x2c70 in EvLaunch.obj (after SetLocal); ours keeps ??_GEventPropsClass in the
  sweep at 0x1ae0. Everything between is shifted by 0x10-0x20. `icfcheck.py <dir> EventCamera.obj
  EvLaunch.obj Placeholder.obj --map EventCamera.map` reproduces our link (one data-reloc
  GetRuntimeClass group aside); no source form tried emits a member of either group at the
  original position (ctor/dtor placement, explicit dtors, moving the RuntimeClass specializations).
  Model check (`tools/ec_icf.py`, 2026-10-28): giving Message, GetEventSetup, Torpedo::Action and
  Bomb::Action their original sizes and reloc counts changes neither survivor (0/4). The only
  single edits that give all four survivors are an extra dead COMDAT of key 26:1 after
  sCameraShake::Update, 31:2 or 52:1 or 76:1 before EvLaunchShip::Action, or 31:2 before
  `GetRuntimeClass<EvLaunchBomb>`. None of these corresponds to a known function, so it is left open.
* **Functions not matching:** Message (1214 vs 1222 bytes: UpdateEnabled's `sete` register and the
  -97/1..17 tail), the CEventCamera constructor (same size; the sCameraShake initialisation
  uses eax/ecx the other way round), EvLaunchTorpedo::Action (2 bytes: `mov ecx,[eax+0xa0]; mov eax,ecx`),
  EvLaunchBomb::Action (the original multiplies the weapon range by a 1.0f constant that cl folds
  in every form tried: `* 1.0f`, `* 1.0`, `/ 1.0f`).
* `.reloc` VirtualSize 0x810 vs 0x806 (blocks equal: same raw size): our dead/folded COMDATs carry
  five more DIR32 fixups (link710-icf.md).
* ICF, 2026-11-02 (`icf2_search.py eventcamera`): the four wrong groups are the `GetClassID` pairs
  of `TRuntime<EvLaunch*>` and their `RuntimeClass`. Dropping the five dead implicit
  `??1TRuntime<EvLaunch*>` (6 bytes, one DIR32 each: exactly the five surplus fixups) fixes one of
  the four in the model; no further single drop/add/move or drop+drop/drop+add pair completes it,
  nor the original's sizes for Message, nor the original function order (`--orig`). Dropping the
  five `??1RuntimeClass` instead makes it worse. Not applied (it needs a TRuntime.h change and is
  partial); open.
* ICF, 2026-11-03 (still 4 wrong, 2 undecided; nothing applied):
  * **Why the five `??1TRuntime<EvLaunch*>` are emitted.** A derived constructor references its
    base's destructor (the unwind rule of `cl-emission-order.md`) and that makes cl emit the base's
    implicit (or inline) destructor as a COMDAT, even when every caller inlines it. Reproduced in a
    5-line test (`struct B2 : B {}; struct D2 : B2 { D2(); }; D2::D2() {}` emits `??1B2`). The
    EvLaunch* constructors are compiled because `template class TRuntime<...>` instantiates Clone
    and RuntimeClass::CreateInstance explicitly (instantiating only the constructors or nothing
    removes four of them, but then Clone/CreateInstance stop inlining the constructors).
  * **No TRuntime.h form drops them without changing code:** a user-declared `virtual ~TRuntime() {}`
    stores the vftable (`??1` 12 bytes / 2 relocations, every `??_G` 32 -> 38 bytes, ~EvLaunchTorpedo
    +6) and is still emitted; member-wise explicit instantiation instead of `template class` emits
    the same COMDATs. So the approved opt-in macro was not added (TRuntime.h untouched).
  * Even as a pure model edit the drop is not acceptable: it fixes DepthCharge and Bomb but moves the
    `??_G TRuntime<...,sController,...>` survivor (0x10003590) to `??_GEvLaunchDepthCharge`, after
    the visible `EvLaunchTorpedo(EvLaunchTorpedo &)` (score 7/10 with that group broken).
  * Searched without a hit (all with the decided groups as targets): every drop set of dead COMDATs
    whose DIR32 relocations sum to the 5 surplus fixups (`icf3_search.py eventcamera --dir32 -5`,
    22,973 sets, best 9/10); single drop/add/move; two dead relocation-free adds (keys 5, 6, 37,
    45 bytes, every position pair) with and without the drop; `--orig`; the undecided groups' original
    positions (??_GCHitListener in sweep 1, a `??_GRuntimeClass` copy after SetLocal) as moves.

## Tools

`ec_objdis.py` (COMDATs of an object in emission order, optional disassembly; compiles a .cpp,
`--build-json`), `ec_order.py` (original function addresses vs. ours from the relink map),
`ec_sizes.py` (function sizes, original vs. our COMDATs), `ec_try.py` (try source variants of
one annotated function: sh3match verdict and cm_cmp ratio), `ec_setline.py` (replace one line),
`ec_relink.py` (relink + section/IAT summary). `cm_cmp.py`/`cm_diff.py` work on both TUs.

## literal_scan pass (2026-11-04)

`tools/literal_scan.py eventcamera`: 1 -> **0** suspects. sCameraShake::Apply fades with 1.008f
(0x3f810625), not 1.01f: now **MATCH** (EventCamera.cpp 38/40, MATCH_MIN 84). Residue 12,289 unchanged.

## Random helpers `static inline` at the top (2026-11-04, 12,289 -> 11,495)

* **Evidence.** EventCamera.obj's .rdata in the original begins with these constants, all before
  the first vftable (`??_7IEventListener`, 0x1000419c):
  * IsActive's 0.0f;
  * `2^-32` and `2^32` (doubles at 0x10004188/0x10004190, used by sCameraShake::Start through the
    Random helpers);
  * 57.295784f.

  Ours had the doubles after the EventProps block. Static inline functions are compiled at their
  definition (cl-emission-order.md), so their constants come first.
* **Now.** `Random01`, `RandomRange` and `RandomSign` are `static inline`, right after the
  `IEventListener`/`CHitListener` declarations (lines 31-37). They take the place of seven filler
  lines, and the old lines became fillers, so every `__LINE__` is kept.
  * .rdata 4,061 -> 3,353;
  * .text 7,497 -> 7,588: the GetClassID ICF survivors move;
  * EventCamera.cpp is still 38/40;
  * `icf_want_from_image.py eventcamera`: 5 wrong groups (4 before).
* **Tried:**
  * The helpers before the IEventListener class put IEventListener's vftable after the doubles,
    as in the original (.rdata 3,325). But RandomSign's 1.0f then comes early and .text grows:
    11,574.
  * A `static inline RadToDeg` for the 57.295784f of the CEventCamera ctor does not create the
    constant early: 12,022.
* **Open:**
  * where the original's early 57.295784f comes from;
  * the 15-entry vftable run at 0x100044e0 (ours 11 entries there, the `CHitListener` vftable
    later);
  * the EvLaunch.obj constants (`__real@43c80000`, `__real@41f20000`) sitting before vftables in
    the original.
