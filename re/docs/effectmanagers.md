# EffectManagers.act: rebuild from source (second pass)

`EffectManagers.act` is 45,056 bytes and has 3 exports. The copy used is
`E:\SH3\vanilla\steam\EffectManagers.act`, identical to the GWX copy. It holds the effect
controllers of the submarine interior. The image has no `__FILE__` strings, so every file name
below is a reconstruction.

* **Source:** `src/silenthunter_root/silenthunter3/src/EffectManagers/`
  * `EffectManagers.h`: the classes shared by the TUs.
  * `EffectLauncher.cpp`: 0x10001000-0x1000147f.
  * `InteriorEffectsManager.cpp`: up to 0x100036af (the manager, its constructors, `CTimers::Update`;
    `CTimers::Start`/`IsElapsed` and `InteriorEffectsManager::IsKindOf` are in-class inline
    virtuals of `EffectManagers.h` emitted here).
  * `InteriorActions.cpp`: 0x100036b0-0x10003a3f (the six interior actions and their register).
  * `InteriorSMProxy.cpp`: up to 0x1000420f (the proxy, the eleven damage condition actions and
    their register `CDamageActions`).
  * `LightEffect.cpp`: up to 0x1000491f (LightEffect; third pass, see below).
  * `Timers.cpp`: up to 0x10004b5f (CTimers' constructor and destructor).
  * `TextureChanger.cpp`: up to 0x10004e71.
  * `StdAfx.h`/`StdAfx.cpp`: the precompiled header (`<map>` + `<string>`).
  * `build.json`: `/O2 /Ob1 /MD /W3`, no `/EHsc`. Defines: `KERNEL_DEFER_OPERATORS`,
    `PROPERTY_NOINLINE_CSTRPROP_CTOR`, `TRUNTIME_PLAIN_NEW`.
* **Function check:** `sh3match.py` per TU gives **88/105 MATCH**: EffectLauncher 11/14,
  InteriorEffectsManager 25/30, InteriorActions 6/7, InteriorSMProxy 14/20, LightEffect 18/19,
  Timers 5/5, TextureChanger 9/10 (first pass: 85/105).
* **Rebuild:** `python re/tools/relink.py re/layouts/effectmanagers.py` gives **16,436 differing
  bytes** (third pass; second pass 19,068, first pass 27,644), same file size, same `.text`/`.rdata`
  virtual sizes, Rich header identical.  Since the third pass every differing byte but one header
  byte is in `.text`.
* **Test:** `re/tests/test_relink_effectmanagers.py`. It checks:
  * the link succeeds;
  * the residue bound;
  * the sh3match total is at least 85;
  * the Rich object counts;
  * the section table (RVAs, raw sizes);
  * the export table;
  * the import directory: DLL order, IAT positions, names and hints.

  Byte identity is an expected failure.
* **Ghidra export:** `re/analysis/EffectManagers/`. Ghidra misses the small vtable functions; use
  `python re/tools/sm_dis.py --image EffectManagers --funcs` (242 starts).
* **Tools:** `sm_dis.py`, `sm_vtbl.py`, `sm_cmp.py`, `sm_order.py`, `sm_relink.py` and
  `sm_fnorder.py`, all with `--image EffectManagers` (docs/statemachinectl.md). New:
  `em_try.py` (compile a TU variant the layout's way, PCH included), `em_probe.py` (how the two
  map instances' `_Buynode`/`erase`/`_Insert` came out: size and callees), `em_objcalls.py`
  (an object's COMDATs with their relocation targets, `--dis`), `em_slots.py`/`em_slotcmp.py`
  (function slot sizes of an object range, original against the relink's map).

## What the DLL contains

| class (names reconstructed) | id | role |
|---|---|---|
| `EffectLauncher : sController` (0x68) | 0x38B464A5 | After `Delay` it clones `Object` below its target at `Position`, oriented along `Direction`, then removes and deletes itself. It does nothing while the target has moved 0.2 or more in local y since the start. |
| `InteriorEffectsManager : sController` (0xE8) | 0x38978F5F | Collects up to 30 `$Gen*` objects of the interior (`strnicmp`), indexes them by name in a `std::map<std::string, sObject *>`, and starts/stops their controllers. Those are particle systems (0xB056FA34), sounds (0xAB65A3D0), class 0x17 and texture changers. It also handles categories with random selection and named count-down timers (`CTimers`, a `std::map<std::string, float>`). |
| actions of the manager | | StartEffect, StopEffect, PlayRandomEffects, StopEffects and StartTimer (all type 1), and TimerElapsed (type 0). |
| `CInteriorSMProxy : TRuntime<.., 0x14AF3495, sController, sRuntimeClass>` (0x4C) | 0x14AF3495 | Looks up the submarine's `ShipDamageState` controller (0x91CCD685) and creates one if it is missing. It also finds controller 0x3420F55B and the interior's LightEffect. Static pointers, kept by two `sAutoPointer`s, serve the condition actions. |
| damage actions | | HitPointsLostGreaterThan, HullIntegrity, HasFlood, HasFloodIn, HasDamageOn, NoFlood, NoFloodIn, NoDamageOn, OnCollision and OnHitGreaterThan (type 0), and PlayLightEffect (type 1). NoFloodIn tests the damage like NoDamageOn: one function, 0x10003db0, a bug of the original. |
| `CLightEffect : TRuntime<.., 0x05AFFDE2, sController, CRuntimeProps>` (0x60) | 0x05AFFDE2 | Sets of (multiplier, time) steps (`CAllocListProp` with allocator callbacks) applied to the light's intensity (+0xD8, dirty flag +0xE0). |
| `CTextureChanger : TRuntime<.., 0x714CA7A1, sRenderController, CRuntimeProps>` (0x54) | 0x714CA7A1 | Moves itself to the object's render controller list (+0xA0). In BeforeRender it calls `sCamera::EnableTexGen(channel, .., 4, 0, &offset, 0)` with a static `Transform3D` that holds OffsetX/OffsetY. |

## Findings

* **`TRUNTIME_PLAIN_NEW`:** an opt-in define in `Utils/TRuntime.h`. Clone and CreateInstance call
  `EngAlloc(size, 0, 0)`. The default stays `new(__FILE__, __LINE__)` on the attested lines 28/38.
  header_guard showed no regressions (ENGINE_HEADERS.md).
* **The `105/2067` Rich record** is an OLDNAMES alias: `IsGen` calls `strnicmp`, not `_strnicmp`.
* **`sObject::globallist`** is passed by address to `CInstanceProp`. The pushed value comes from the
  IAT slot.
* **Library order:** with `kernel32.lib` last, the import directory order is Kernel, property,
  StateMachine, Utils, MSVCP71, MSVCR71, KERNEL32.
* **`CTimers`** has its own vtable (0x10006cc4), set by the out-of-line constructor and destructor
  in Timers.cpp. The manager's member is a `CInteriorTimers` (vtable 0x10006648) with an inline
  destructor, and it calls `m_Timers.CTimers::Update` directly.
* **Codegen recipes:**
  * `RandomInt(n) = (int)(n * (Random32() * (1.0 / 4294967296.0)))`: the fmul comes before the
    fimul.
  * Collect: a named iterator compared after the temporary key is destroyed, the error branch
    first, and a named `std::string key`.
  * TransformPoint stores y, x, z.
  * PlayEffect: an early `return false` for a null object, separate from the Trace path.
  * `x ? !f() : false` gives NoFlood's `xor eax, eax`.
  * TextureChanger::Action reloads `target` after the Trace.
  * EffectLauncher has an inline virtual destructor (its `??_G` stores the vptr).

## Second pass (2026-10-28)

* **The second map instance: CTimers::Start/IsElapsed are in-class inline virtuals.** In the
  original, `_Buynode(value)` of `map<string, float>` calls `operator new` out of line and inlines
  the node constructor, and its `erase(iterator)` inlines `_Max` (calls `_Min`); the sObject map's
  copies do the opposite. With `Start` and `IsElapsed` defined in the class body (their IL comes
  with the CInteriorTimers vftable, not at a source position), cl compiles exactly that: the float
  map members they use differ from the sObject ones, survive ICF, and `.text` has the original
  size. `IsElapsed`/`Start` MATCH. Ruled out before that (no effect on the inlining):
  `KERNEL_DEFER_OPERATORS` position (start or end of the TU), engine operators or a float-map user
  inside the PCH, `/Ob2 /Ox /Os /O1 /G5 /G7 /GR /Oy- /Gy- /EHsc /EHa`, `#pragma inline_depth` (all
  template instances get the pragma state of the end of the TU, explicit member instantiations
  too), `#pragma optimize("g", off)` (unoptimised code), 64 ordinal pins.
* **PlayRandom** keeps `count` in a local copy (`int left = count`): MATCH, original size (it was
  0x10 long, which moved the rest of the object).
* **InteriorActions.cpp is a separate object.** The actions and `CInteriorActions` (0x100036b0-)
  come after the manager's last end-phase functions (its constructors, `Clone`, `CreateInstance`);
  in one TU they are compiled in place and come first. Splitting them off (the second code-less
  object of the Rich header becomes this TU) is worth about 5 KB. A split with the constructors in
  the second object was rejected: the sObject map's head `_Buynode()` (0x10001f00, called only by
  the constructors) is in the manager's range, so the constructors are in that object.
* **IsKindOf** is an in-class inline virtual: emitted with the vftable after the destructor
  (0x10002a70), as in the original.
* **RandomInt** is defined in InteriorEffectsManager.cpp before PlayRandom (the original emits it
  at 0x10001690 and its 2^-32/2^32 constants after the class constructor's strings) and in
  InteriorSMProxy.cpp before PlayLightEffect (link keeps the first object's copy).
* **PlayLightEffect** evaluates `atoi(args)` / `RandomInt(...) + 1` into a local before the call
  (the original reloads `m_pLightEffect` and its vptr after it): 98%, only `eax`/`ecx` for the
  `m_nSets` load is left (a declaration-only RandomInt does not change it).
* **IDamageState** has 0xC bytes of padding before `m_pHull` (+0x4C, `m_nHitPoints` +0x54):
  HitPointsLostGreaterThan MATCH.
* **HullIntegrity matches** as `float value = (float)atof(args) * 0.01f; return s_pDamageState &&
  value >= ...;` (shared `xor eax, eax` tail, `fmul dword`). It is **not applied**: its correct
  size (0x5c) flips ICF survivors (`CAction::DeleteMe` moves into InteriorActions.obj, the
  manager's object becomes 0x10 short) and the residue goes from 19,068 to 21,700. Apply it
  together with an ICF survivor fix (`icfcheck.py`).
* **Rich Import0 200:** a dead `rand()` caller (Placeholder1.cpp's until the third pass, now in
  LightEffect.cpp). An MSVCR71.dll phantom keeps
  every DLL's FirstThunk and moves property.dll's IAT order from 18 to 8 misplaced slots; a
  Kernel.dll one does not (the IAT is a qsort over run lengths, utils.md). rand, srand, time,
  toupper and tolower tie for the lowest residue; the function itself is not attested.
* **`.CRT$XCU` (fixed in the third pass by LightEffect.cpp, see below):** the three extra zero slots come from InteriorSMProxy.obj. After each
  COMDAT `.CRT$XCU` entry (the rtClass initializers of `template class TRuntime<...>`) cl opens a
  new non-COMDAT section pre-filled with one zero per non-COMDAT entry so far (2 after the
  proxy's, 3 after LightEffect's). The original table ends with LightEffect's entry, so either that
  initializer was not a COMDAT entry or nothing opened the trailing block. Tried without effect:
  the specialization before the instantiation, a non-inline RuntimeClass constructor, LightEffect's
  rtClass before `g_DamageActions` (9 slots), a generic rtClass definition (more slots), no explicit
  instantiation. A separate LightEffect object would give the original table, but the `??_H`
  vector constructor iterator (used only by LightEffect's arrays) heads the proxy's object.
* **PE header offset (fixed in the third pass: with LightEffect.obj and without Placeholder1.obj
  it is 0xF8 as in the original):** link reserves more Rich slots than entries (original 12 for
  9 entries, ours 11). Neither an extra empty C++ object nor an unused extra library changes it.
  Across the SH3 images the reserve is 1 to 3 slots for the same entry count; the rule is unknown.
* **EffectLauncher.obj length:** in the second pass the ICF survivor of the `??_G` group of the
  CRuntimeProps classes was EffectLauncherClass's copy at its end (original: LightEffect's,
  0x10004880). Since the third pass it is a later object's copy, which icf_want_from_image accepts
  as layout-equivalent. The copy constructor is still compiled in place (original: in the end
  phase, after `??_GEffectLauncher`), and the original object starts with IsKindOf (0x10001000).

## Third pass (2026-10-29): LightEffect.cpp is its own object

* **Evidence.** The original's 0x10003a40-0x1000491f range has two end-of-TU blocks. The proxy's
  TRuntime members (IsKindOf 0x10003ef0, GetRuntimeClass, GetClassID), `CAction::DeleteMe` (a PCH
  inline: IL at the end of the TU) and the deferred `??_G` of the actions, Clone, CreateInstance and
  `CDamageActions()` (0x10004010) come *before* LightEffect's in-place functions (SLightStep
  0x10004210, Action, Play). Then LightEffect's own TRuntime members (0x10004360, 0x10004390)
  follow, then its end phase (`operator=`, the allocators, the copy constructor, ~CLightEffect, ...).
  In one TU, cl puts all template members after all source functions.
* **Change.** `LightEffect.cpp` (the LightEffect section of InteriorSMProxy.cpp unchanged, with
  StdAfx.h, EffectManagers.h and EngOperators.h) is linked after InteriorSMProxy.obj.
  Placeholder1.obj is dropped (the Rich header still counts 11 C++ objects: 7 TUs + 3 CRT +
  StdAfx.obj). Its dead `rand()` caller moved into LightEffect.cpp. That placement has the lowest
  residue: Timers 17,794, TextureChanger 17,804, EffectLauncher 17,996, InteriorSMProxy 18,479,
  LightEffect 16,436.
* **Result.** 19,068 -> **16,436** (the split alone, with Placeholder1 kept: 17,909).
  * `.CRT$XCU` now ends with LightEffect's rtClass entry, with no trailing zero slots.
  * `.data` and `.bss` are identical.
  * The PE header offset is 0xF8.
  * Only one header byte differs (a virtual size).
  * sh3match is unchanged at 88/105.
* **Still open in this range:**
  * The original's InteriorSMProxy.obj starts with `??_H` (0x10003a40; only LightEffect calls it)
    and a `??_G` of an sRuntimeClass-based RuntimeClass (0x10003a70), before `Action`. Something in
    the proxy TU generates both early, which our source does not. Our `??_H` is LightEffect.obj's.
  * `CAction::DeleteMe` is InteriorActions.obj's copy in ours (first definition in link order).
    The original has it only in InteriorSMProxy.obj (0x10003f40).
* **Tools:**
  * `em_side.py`: original starts next to a map's symbols.
  * `em_objmap.py`: per-object ranges of a map.
  * `em_icf.py`: mt_icf model with the original's wanted survivors.
  * `ss_scratch.py`: scratch project copy. The layout reads `EFFECTMANAGERS_PROJECT`, and the TU
    list comes from `EFFECTMANAGERS_TUS`.

### HullIntegrity (still not applied)

* The matching form is still +2.8 KB with LightEffect.cpp split off (19,273 vs 16,436), and
  icfcheck reproduces the link. The cause is not an ICF survivor flip but object lengths: the
  correct 0x5c size makes InteriorSMProxy.obj 0x10 shorter than the original's, and every later
  object moves.
* Our object lengths only add up because several errors cancel:
  * EffectLauncher.obj +0x30;
  * InteriorEffectsManager.obj -0x40;
  * InteriorActions.obj +0x10 (DeleteMe);
  * in the proxy: Action +0x10, `??_H`/DeleteMe missing, an extra `??_G`.
* An out-of-line `CAction::DeleteMe` defined in InteriorSMProxy.cpp moves DeleteMe into the
  proxy's object (opt-in `SME_OUTOFLINE_CACTION_DELETEME`, tried on a scratch copy of
  StateMachine.h only). Together with HullIntegrity it gives 20,969: InteriorActions.obj then
  becomes 0x10 short and the proxy starts early.
* Other DeleteMe forms tried:
  * an override in every InteriorActions class: 17,347;
  * a common base class with the override: 18,576.

  CAction's own vftable is still emitted in InteriorActions.obj (its inlined constructor), so its
  DeleteMe COMDAT stays.
* HullIntegrity has to wait until the manager's and EffectLauncher's object lengths are right.

## ICF survivors, 2026-11-03 (5 wrong, 3 undecided; nothing applied)

* Wrong groups (`icf_want_from_image.py effectmanagers`): `GetClassID` EffectLauncher/EffectLauncherClass,
  the CRuntimeProps `??_GRuntimeClass` group (original keeps LightEffect's copy at 0x10004880), and the
  `std::map<string,...>` `_Min`, `_Rrotate`, `find` copies of InteriorEffectsManager.obj.
* No single edit of the model input gives all five (`icf2_search.py effectmanagers --search --moves`:
  drop a dead COMDAT, add one of any key anywhere, move any node inside its object).
* Per group (`--only`, the right groups kept): each has single fits, but they do not combine:
  * `_Min` and `_Rrotate` together: relocation-free dead adds at .text positions 86 (87 or 94 bytes)
    or 104 (22, 28, 48 or 63 bytes), i.e. inside InteriorEffectsManager.obj's end-of-TU STL template
    block (before `??_GCListProp`, after `??0_Node`). No source position reaches there (template
    instances and end-phase functions; a plain function goes at its definition), so not applied.
  * the `??_GRuntimeClass` group: only drops of dead `??0<condition>` constructors of
    InteriorSMProxy.obj (no source form) or an add at 117 (also in the STL block);
  * `GetClassID@EffectLauncher`: only moves of the visible GetClassID nodes (rejected);
  * `find`: only moves of visible STL functions (rejected).
* `.reloc`: the original has 4 fewer dead DIR32 fixups than ours (link710-icf.md); not used further.
* PCH variants (icf4, 2026-11-03), all still 5 wrong: the original's head-node `_Buynode()` is early
  (0x10001f00, before `_Insert` 0x10001fb0), so StateMachineCtl's FITTED `<fvec.h>` does not apply here
  (it makes the head late; residue 18,097, 4 wrong + 5 undecided with other groups broken); adding
  `Utils.h` (16,459), Kernel.h + property.h + Utils.h + TRuntime.h (17,678) or EffectManagers.h (17,634)
  after `<string>` changes which groups are wrong but fixes none of the five overall.

## Fitted, not recovered

* `LightEffect.cpp`'s `EmUnusedRandom()` (a dead `rand()` caller, marked `// FITTED`; Placeholder1.cpp's
  until the third pass, its TU chosen by residue): it supplies
  the one phantom import that Rich Import0 (200 vs 199 kept imports) requires. Only the DLL
  (MSVCR71) is supported by evidence, the IAT order; rand/srand/time/toupper/tolower tie.
* Inferred from layout and residue, not attested by names: the `InteriorActions.cpp` and
  `LightEffect.cpp` TU splits and the in-class placement of `CTimers::Start`/`IsElapsed`.

## Residue (16,436 bytes; .text only) and open items

* Emission order inside the objects (EffectLauncher, InteriorEffectsManager, InteriorSMProxy) and
  ICF survivor positions (see above).
* Object lengths that only add up by compensation (see HullIntegrity above).
* ICF survivors that are wrong (`icf_want_from_image.py effectmanagers`, 2026-10-29):
  * `GetClassID` of EffectLauncher (the original keeps EffectLauncherClass's, 0x10001210);
  * the map instances' `_Min` and `_Rrotate` (the original keeps the sObject map's, 0x10001a90 and
    0x10001d50) and `find` (the float map's, 0x10002b10).

  These are same-object copy pairs. `em_icf.py` (base score 2/8: the find and EffectLauncher
  pairs have the wrong survivor) has a `--search` for a single dead-node or drop explanation, but a
  run over the ~250 nodes did not finish in 3 hours and was stopped. Run it on a subset next time,
  or with `--add` guesses next to the map-instance nodes.
* Not matching: TransformPoint, EffectLauncher::Action, the inline-constructor store order in
  CreateInstance (EffectLauncher, TextureChanger), PlayEffect, the manager's constructors and
  destructor, PlayRandomEffectsAction, HullIntegrity (see above), the CompName loops,
  CInteriorSMProxy::Action, PlayLightEffect (one register), CLightEffect's copy constructor.

## First-pass residue notes (27,644 bytes, superseded)

* **The second map instance (most of the residue).** The original has two non-folded copies of
  `_Buynode(value)`, `_Insert`, `insert`, `erase(iterator)` and `operator[]`:
  * the `std::map<std::string, sObject *>` ones (0x10001e60, 0x10001fb0, 0x10002350, 0x10002430);
  * the `std::map<std::string, float>` ones (0x10003280, 0x100030f0, 0x10003330, 0x10002bc0,
    0x10002ec0).

  The float instance calls `operator new` out of line (0x10001040), so `/OPT:ICF` cannot fold it.
  Ours inlines `EngAlloc` in both instances and they fold: `.text` is 0x5D0 bytes shorter, and
  everything after InteriorEffectsManager.obj moves. Why that instance did not inline
  `operator new` is not known yet.
* **`.CRT$XCU`:** InteriorSMProxy.obj contributes three trailing zero slots that the original does
  not have (`.data` +0x10).
* **Other differences:**
  * the PE header offset (0xF0 vs 0xF8);
  * Rich Import0 is 199 vs 200;
  * emission order inside the objects;
  * the hint/name load order.
* **Not matching:**
  * TransformPoint and EffectLauncher::Action (register choice in the position copy);
  * the inline-constructor store order in EffectLauncherClass::CreateInstance and
    TextureChanger's CreateInstance;
  * PlayRandom/PlayRandomEffects (index arithmetic);
  * PlayEffect (loop alignment, `this` reload);
  * the manager's constructors and destructor (the CInteriorTimers vptr store is hoisted in the
    original);
  * HullIntegrity;
  * the CompName loops (HasFloodIn, HasDamageOn, NoFloodIn);
  * CInteriorSMProxy::Action, PlayLightEffect and CLightEffect's copy constructor;
  * `logic_error::what` (sh3match compiles without the PCH).

## literal_scan pass (2026-11-04)

`tools/literal_scan.py effectmanagers`: 1 -> **0** suspects (the 14 informational ones are
the dead `std::use_facet<ctype<...>>` 'bad cast' COMDATs, not in the image). HullIntegrity::Execute:
`(float)atof(args) * 0.01f` (`fmul dword`). Residue 16,432 -> **16,033** (RESIDUE_MAX).

## .rdata order audit (2026-11-04, `shiftprof.py --content`, scratch rdseq.py)

Most of the game .rdata (0x100061f8-0x10006e78) is in the original's order. These differences
remain:

* **`??_7CInteriorTimers` (3 entries): fixed, 16,033 -> 14,772.**
  * The original has it at 0x10006648, right before `??_7InteriorEffectsManager`. Ours had it at
    0x1000639c, before IsGen's "$Gen".
  * The in-class `~CInteriorTimers() {}` emitted the vftable where the class was first compiled.
    With the implicit destructor (EffectManagers.h, line count kept with a comment line) it is
    emitted with InteriorEffectsManager's constructors, at 0x100065b0.
  * Results: .rdata 3,365 -> 3,011, .text 12,085 -> 11,202. sh3match counts unchanged (11/14, 6/7,
    25/30, 14/20, 18/19, 9/10, 5/5) and the ICF audit unchanged (5 wrong, 3 undecided).
* **The std exception vftables (`logic_error`, `length_error`, `out_of_range`, 2 entries each).**
  The original has them as one run (0x1000656c); ours puts each next to its own warning string.
* **TextureChanger.obj.**
  * The original has the `TRuntime<CTextureChanger,...>` vftable (16 entries) before the
    "TextureChanger" strings, and the RuntimeClass and CTextureChanger vftables after them. Ours
    puts all three after the strings.
  * Declaring the RuntimeClass ctor specialization first, putting `template class TRuntime<...>;`
    before its definition, and defining it after: no change at all (16,033). TRuntime.h was not
    touched.
* **The 2^-32/2^32 doubles (RandomInt).** These are in the right relative place. Their 8-byte
  alignment pad moves with the early CInteriorTimers vftable.
