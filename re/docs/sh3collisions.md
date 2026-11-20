# SH3Collisions.act: first pass (2026-10-28)

**Hybrid relink, not a build from source:** the relink is the original's code and data bytes (blobs) with 308 of ~645 functions (survey count, act-plugins.md) compiled from source and spliced in; its residue (0 for CameraBehavior) says nothing about how much is reconstructed.  The from-source link (`layouts/sh3collisions_src.py`, fifth pass) compiles every TU without blobs.

`SH3Collisions.act` is 147,456 bytes. It has 5 exports (the rtClass of CExplossive,
CObjectRemains, CShipDamageState, CStaticObject and CTerrainCollider) and 25 C++ objects.
Reference: `E:\SH3\vanilla\steam\SH3Collisions.act`. The GWX copy is patched by H.sie V16B1 and
is never used. The image has **no `__FILE__` strings**, so every file name is a reconstruction.

* **Ghidra export:** `re/analysis/SH3Collisions/`. `sm_dis.py --image SH3Collisions --funcs`
  lists 811 starts.
* **Source:** `src/silenthunter_root/silenthunter3/src/SH3Collisions/`
  * `build.json`: `/O2 /MD /W3` (plain `/O2` = `/Ob2`, see the third pass), plain `new` = `EngAlloc(size, 0, 0)`.
  * `RestrictMovement.cpp`: **8/10** (one DIFF, one STUB).
    * MATCH: GetClassID, IsKindOf, GetRuntimeClass, Message (a `switch`), the class
      constructor, the copy constructor, Clone and `??_G`.
    * DIFF: CreateInstance is the same size, but the vptr store is scheduled differently
      (codegen-recipes item 2). It needs `__forceinline` on the in-class constructor to be
      inlined at all.
    * STUB: Action (0x10008d90), together with the not-yet-written helpers 0x10008aa0 and
      0x10008c40.
* **Relink:** `python re/tools/relink.py re/layouts/sh3collisions.py` gives **674 differing
  bytes**. All of the following match: file size, the whole PE header including the Rich
  header and its record order, the section table with virtual sizes, the exports, every
  import with its hint, the IAT positions, the CRT member addresses and `.reloc`. The rest is
  IAT slot order.
* **Test:** `re/tests/test_relink_sh3collisions.py` covers residue ≤ 700, structure plus
  exports and `e_lfanew`, splice ≥ 17 and sh3match ≥ 17 over the layout's `SPLICE_TUS`.

## Second pass (2026-10-28)

The relink splices the reconstructed TUs (`tools/es_splice.py`, see `envsim.md`): 17 functions
(856 bytes), residue unchanged (674).

* `ObjectRemains.cpp`: **9/11**. `CObjectRemains` is a
  `TRuntime<CObjectRemains, 0x3205B553, sController, CRuntimeProps>` (the exported rtClass names
  it): the runtime class constructor ("Object" CStrProp), the out-of-line copy constructor, the
  TRuntime members, CreateInstance, Clone and the `??_G` of CStrProp and of the class match.
  DIFF: Message (0x10008880; cl pushes esi at entry, the original inside the `if`). STUB:
  CreateRemains (0x100088f0; a stack message sender, vftable 0x10019720).

## Third pass (2026-10-28)

Spliced: 67 functions (5,447 bytes); the residue stays 674.

**The image is built with plain `/O2` (`/Ob2`), not `/O2 /Ob1`.** AmmoDamageInfo shows it: its
constructor (0x10001530), `RandomRange` (0x10001160) and destructor (0x10001010) are ordinary
out-of-line functions of the .cpp (other TUs call them) *and* are inlined into CreateInstance,
`Randomize` and `??_G` of the same TU, which only `/Ob2` does (codegen-recipes items 3 and the flag
table). With `/Ob1` AmmoDamageInfo gives 16/19, with `/O2` 19/19; the other TUs do not change.

| TU | range | sh3match | notes |
|---|---|---|---|
| AmmoDamageInfo.cpp + .h | 0x10001000-0x10001663 | 19/19 | `sAmmoDamageInfo` user data and `sRuntimeAmmoDamageInfo` (names attested by CExplossive's export); the runtime class has a second base at +0x1C (`Enable`, 0x10001000) that switches GetRuntimeClass on and off; `operator delete` (EngOperators.h) is emitted here |
| Explossive.cpp | 0x10007fd0-0x100085f5 | 16/19 | `CExplossive : TRuntime<..., sAmmoDamageInfo, sRuntimeAmmoDamageInfo>, IExplosive`; STUB Explode (0x10008290); OnHit/OnImpact (0x100085a0/0x100085d0) DIFF only because the stub keeps edx alive across the call |
| ObjectRemains.cpp | +Action 0x10008600 | 10/12 | Action (0x10008600, emitted first in the TU) added |
| ScalableParticleEffect.cpp | 0x10009040-0x100098e5 | 14/14 | scales the particle generator's parameters by Scale; Bind (a new virtual) ties Scale to a float of another object |

Findings:
* The data of AmmoDamageInfo: `s_bEnabled` (true), `s_fVariation` (0.2) and `s_fArmorFactor` (4.0)
  are initialised `.data` at 0x10020080-0x1002008b, written by other TUs (0x10011d24).
* `sAmmoDamageInfo::IsKindOf` is an in-class inline (Explossive's `TRuntime::IsKindOf` inlines it);
  `Penetrates` is virtual slot 11.
* `VectorLerp` (0x100092a0) is a plain function of ScalableParticleEffect.cpp, called by another
  TU (0x1000e7c7).
* MSVC NaN-aware compares decide several matches: `x >= y ? 2 : 1`, `ef >= limit ? ef : 0.0f`
  (AmmoDamageInfo); the `max(0, expr)` macro form in ScalableParticleEffect::Action.
* `tools/es_splice.py` uses the sh3match progress files: rerun sh3match after editing a TU.

## Fourth pass (2026-11-02): Debris, SH3CollisionEffects, SH3CollisionsCommands, SinkingEffects, StaticObject, TerrainCollider

Spliced: 124 functions (8,758 bytes); the residue stays 674.  sh3match 124/146 over the 11 TUs of
`SPLICE_TUS`.

The runtime-class names (dynamic initializers 0x10017970-0x10017c90) give the TU list in link order
(case-insensitive alphabetical): AmmoDamageInfo, ColisionableObject, DamageEffects (0x100203c4,
GetRuntimeClass 0x100052a0, inside 0x10001670-0x100079ef), Debris, Explossive, ObjectRemains,
RestrictMovement, ScalableParticleEffect, SH3CollisionEffects, SH3CollisionsCommands, SH3ColManager
(0x10020630, class 0x36261551: the event source of the hit listeners), SH3ZonesCtrl (0x10020648),
SH3ZonesProps (0x10020684), ShipDamageState, SinkingEffects, StaticObject, TerrainCollider.

| TU | range | sh3match | notes |
|---|---|---|---|
| Debris.cpp | 0x100079f0-0x10007fc1 | 9/10 | the 0x4D90186A controller is "Debris" (CRuntimeProps without properties). DIFF: Start (0x10007b40), only the content of the double constant `0.5f - 0.1f` (the original folds it in double precision) |
| SH3CollisionEffects.cpp | 0x100098f0-0x1000a0cc | 13/15 | starts with the "timer helper" (CCollisionFx: Update 0x100098f0, Launch 0x10009950); an sRuntimeInstance + IExplosive listener. STUB: OnCollision (0x10009c60), OnImpact (0x10009eb0) |
| SH3CollisionsCommands.cpp | 0x1000a0d0-0x1000a24c | 7/7 | an owning list of command objects (a VC7.1 `std::vector<T *>` layout) |
| SinkingEffects.cpp | 0x10012ea0-0x100132a7 | 7/8 | runtime class with an IRuntimeSwitch (Message 0x2711), as AmmoDamageInfo's. STUB: Action (0x10012fc0) |
| StaticObject.cpp | 0x100132b0-0x10014a1b | 13/17 | TRuntime render controller, cell grid (CCellGrid::GetCell 0x100132b0). DIFF: Action (0x100148b0; register choice around the inlined CStaticGeometry). STUB: 0x10013b00, 0x10013cd0, BeforeRender 0x10013f60 |
| TerrainCollider.cpp | 0x10014a20-0x100156da | 8/14 | TRuntime controller with a second base (CMoveConstraint, ColisionableObject.cpp's 0x10005060). DIFF: both constructors (vptr store order, codegen-recipes item 2), Message (one load order), ??_G. STUB: Collide (0x10014bf0), Action (0x100153a0) |

Findings:
* `std::vector` is not usable for SH3CollisionsCommands: cl does not inline `_Buy(0)` into the
  constructors as the original does. A local template with the VC7.1 layout and `size()`/`operator[]`
  shapes (iterator-based, as in `<vector>`) matches.
* Debris::Start inlines a second copy of RandomRange (the call sites in Action use the out-of-line
  0x10001160); `RandomRangeInline(0.0f, 0.5f - 0.1f) + 0.1f` and `RandomRangeInline(0.0f, 500.0f) * k + c`
  reproduce the code. The `.bss` statics of Debris need `= 0` (definition order) and internal linkage
  (the ctor's load of the static is scheduled above the member stores only then).
* ShipDamageState (0x10011e90-0x10012e9f) instantiates `std::map` (`_Tree` rotations at
  0x10011fa0/0x10012000); SH3ZonesProps uses a 14-entry name table (.data 0x100201b0) and
  `std::vector` of 12-byte elements (0x100107e0/0x10010820).
* 0x100156e0-0x10015a0f (after TerrainCollider) are plain geometry functions, not TerrainCollider's.

## Fifth pass (2026-11-03): every TU written; the from-source link

All 18 TUs exist.  sh3match **308/446**; the hybrid splices 308 functions (19,461 bytes) and its
residue stays **674**.  `test_relink_sh3collisions.py`: MATCH_MIN = SPLICE_MIN = 308.  The new TUs
are breadth-first: small members written and matched, the large functions STUBs, and much of
ColisionableObject, DamageEffects and SH3ColManager not written at all (see Open items).

| TU | range | sh3match | notes |
|---|---|---|---|
| ColisionableObject.cpp + .h | 0x10001670-0x1000521f | 6/20 | the runtime class (CRuntimeProps + IRuntimeSwitch, "ArmorLevel" ... "Rebound"), `CObjList` (the base at +0x40: Add/Remove link sAutoList nodes), `CHitListeners` (`std::vector<IExplosive *>`, the registry of MSG_GET_COLMGR), `CMsgSender` (the sweep that sends a message with parameters, vftable 0x10019720), `CMoveConstraint` (ctors, Reset).  The controller itself (0x1CC bytes: sRenderController, CObjList +0x40, a TColMessage<0x47> net object +0x48, an interface +0x70) is not written |
| DamageEffects.cpp | 0x10005220-0x100079ef | 10/21 | `DamageEffects : sController, CDamageMessage (+0x40), ISaveLoad (+0x74)`, 0xB8 bytes, class 0x3697E86F: it *is* the CDamageMessage it replicates.  Debris creates it directly (Debris.cpp's former `CSinking`, renamed; Debris stays 9/10).  `CZoneState` (0x68, the zones' damage states, dtor 0x10007970) declared.  STUBs: ctors, dtor, Action, HandleMessage, InstantSave, CDamageMessage::OnReceive |
| SH3ColManager.cpp | 0x1000a250-0x1000e0cf | 14/31 | the collision manager (sRuntimeClass, class 0x36261551): Message(MSG_GET_COLMGR) returns the CHitListeners, the ctor creates "SH3CollisionEffects"; slot 17 returns `g_StaticObjects` (StaticObject.cpp's list, .bss 0x100206dc).  All collision code (ray, terrain, zones, object pairs) is STUB |
| SH3ZonesCtrl.cpp | 0x1000e0d0-0x1001072f | 31/64 | the zones user data `CZonesCtrl` (sRefTarget + IRuntimeSwitch, 0x6C) with its `CZonesMesh` (sphere/box arrays), `CZone`/`CBoxZone`/`CSphereZone` (the geometry virtuals), the property tree ("Spheres"/"Boxes" CAllocListProp with alloc callbacks), `SweepZones` (0x1000e430, the recursive zone sweep) |
| SH3ZonesProps.cpp | 0x10010730-0x10011e8f | 26/30 | the global zone properties `CZonesProps` (`g_pZonesProps`, .bss 0x10020680): the 14 compartment names (.data 0x100201b0), the cargo types (.data 0x10020150), `CZoneType` (0x44, `std::vector<SZoneEffect> *`), the user data `CZonesPropsData` (+ IZonesSweep).  The Data\Zones.cfg load (ctor) and save are STUBs keeping the CIniFile/GetCurrentDirectoryA frame |
| ShipDamageState.cpp | 0x10011e90-0x10012e9f | 35/36 | `CShipDamageState : TRuntime<..., 0x91CCD685, sController, CRuntimeProps>, IExplosive` with `std::multimap<int, int>` (compartment to zone index; every `_Tree` member matches).  The one DIFF is `_Insert`'s length_error vftable: a binding artefact (out_of_range's `??_G` is bound as length_error's) |
| DamageMessages.cpp + SH3ColMessages.h | 0x100156e0-0x10017207 | 61/98 | the creators of the nine messages (CDamageMessage 0x4A ... CSaveDamageMessage 0x53; .data 0x10020268-0x1002028b) and their members; three hierarchy helpers (STUB).  `TColMessage<ID>` (FITTED) is the common base (one vptr pair per ID); the final dtor cancels the posted message.  GetName/GetCreator pairs bind crosswise (identical shapes), as in EnvSim |

Findings:
* Task-3 items: `CObjectRemains::CreateRemains` (0x100088f0) now MATCHes (ObjectRemains 11/12): it
  clones the remains template under the object's parent at its position, sweeps the hierarchy with a
  `CMsgSender` (MSG_PLACE_REMAINS, depth 5) and copies the rotation.  Message (0x10008880) stays
  DIFF (where esi is saved), also with a local name pointer.
* **The tail object.**  The nine message creators register after TerrainCollider's runtime class: their
  object is linked last, outside the alphabetical order of the others (DamageMessages.cpp is a FITTED
  name).  The messages' inline members are emitted with the first TU that uses them
  (ColisionableObject: 0x47, 0x4D, 0x4E; DamageEffects: CDamageMessage, CSaveDamageMessage).
* **`stricmp`, not `_stricmp`.**  The OLDNAMES record of the Rich header (105/2067), modelled by an
  alias in the hybrid, comes from the source calling the old name: SH3ZonesProps.cpp uses `stricmp`,
  and the from-source link reproduces the record without an alias.
* **windows.h names the CIniFile imports** (`GetPrivateProfileStringA`, `GetPrivateProfileIntA`):
  SH3ZonesProps.cpp includes FileManager.h (which includes windows.h).
* `std::multimap<int, int>` (ShipDamageState) and `std::vector` of 12-byte elements (SH3ZonesProps)
  match with the VC7.1 headers as they are (no /EHsc; C4530).
* ICF folds: SinkingEffects' Message serves ColisionableObject's runtime class (0x10012eb0); the
  messages' GetObjectType/GetType are shared across TUs (0x100053d0 for 0x4A).
* Hybrid `.reloc`: the 18-TU splice brings 17 more DIR32 relocations of the compiled objects;
  `reloc_ballast` is now 736 (was 753) and the residue stays 674.
* Debris.cpp's `CSinking` is DamageEffects (ctor 0x10005ff0, class 0x3697E86F), renamed so that the
  from-source link resolves it.  StaticObject.cpp now defines `g_StaticObjects` and a STUB of the
  grid builder `CCellGrid::CCellGrid` (0x100143a0, `__declspec(noinline)` while a stub).

**From-source link** (`layouts/sh3collisions_src.py`, `test_relink_sh3collisions_src.py`): the 17 TUs
in alphabetical order, DamageMessages.cpp, then Placeholder1-4.cpp (FITTED dead callers of the 81
phantom imports with the hybrid's per-DLL counts: Kernel 36, MessageNet 23, Utils 13, property 5,
MSVCP71 3, MSVCR71 1); the hybrid's libraries (Kernel, property, kernel32, MessageNet, FileManager,
Utils, msvcprt, msvcrt, oldnames); a .def names the module.  No code blobs.  73,728 bytes against
147,456; **residue 141,249** bytes.  Holds: the section names, every Rich record but Import0 (259
against 313: the imports of the unwritten code; the 25 C++ objects included), the import DLL order,
every import name/hint is one of the original's (a subset), the export names in order and the module
name.  Does not hold: size, section sizes, Import0, the full import set.

## Sixth pass (2026-11-03): the initialised .data is complete

* SH3ColManager.cpp: `g_szSH3ColManager[]` (.data 0x1002010c; the runtime class name, as
  `g_szSH3CollisionsCommands`; its dynamic initializer 0x10017b50 pushes it), `g_nNextAxis[5]` =
  {0,1,2,0,1} (0x1002011c: (i+1)%3 / (i+2)%3 lookups, 0x1000afef) and `g_nBoxTriangles[2][3]` =
  {{0,3,1},{1,3,2}} (0x10020130; 0x1000c10e walks it to 0x1002014c).
* StaticObject.cpp: `g_nCubeCorners[8][3]` (0x10020208, the cell corners of the grid builder
  0x100143a0).
* The from-source `.data` is now byte-identical to the original's except relocated pointers (checked
  with a section diff); residue 141,249 -> **141,238** (RESIDUE_MAX 142,000).  Size still 73,728:
  `.text` 0x89c0 of 0x17040 (`tools/res_sizes.py sh3collisions` lists the gaps: SH3ColManager's
  collision code 0x1000b630-0x1000d5a0 ~12 KB, ColisionableObject 0x10001c60/0x100046d0, DamageEffects
  0x10006b30/0x100073d0/0x100066c0, TerrainCollider 0x10014bf0, DamageMessages 0x100161e0, ...).
* Hybrid: **325** functions spliced, residue 674 unchanged (MATCH_MIN = SPLICE_MIN = 325; 325/446).
  The gain over 308 comes from the sh3match tie-break on returned string literals (envsim.md, sixth
  pass) and from other TUs' progress since the fifth pass.
* No code was written for SH3Collisions in this pass; the EnvSim tools (`res_dis.py`, `res_x87.py`,
  `res_linepad.py`, `res_sizes.py`, `ghidra_scripts/ResDecompAt.java`) apply unchanged
  (`res_dis.py SH3Collisions START END`).

## Seventh pass (2026-11-03): SH3ColManager's collision code, the zones mesh, RestrictMovement

From-source link: 73,728 -> **98,304** bytes, `.text` 0x89c0 -> **0xdb60** (original 0x17040), residue
141,238 -> **141,089** (`test_relink_sh3collisions_src.py` RESIDUE_MAX 141,500).  The residue is
counted at the same file position, so it moves little until `.text` reaches the original size (about
38 KB still missing).  Hybrid: **330** functions spliced, residue 674 unchanged (MATCH_MIN =
SPLICE_MIN = 330; 330/450).  Every body below is DIFF unless marked MATCH; the sizes are the compiled
against the original (`tools/res_sizes.py sh3collisions`).

| function | address | size | notes |
|---|---|---|---|
| SH3ColManager::Action | 0x1000d5a0 | 2778 / 2810 | terrain and static-object impacts per object, then the object pairs (CollidePair, ImpulseBetween); the listeners get OnImpact/OnCollision on a copy of the listener vector |
| SH3ColManager::RayCollide (slot 14) | 0x1000c8b0 | 2538 / 2538 | ray or swept sphere against the collisionable objects, the terrain and the static objects; result in the static SRayHit (.bss 0x100205d0) |
| SH3ColManager::TerrainCollide (slot 15) | 0x1000bf20 | 2318 / 2442 | sphere (or ray march over the 200 m cells) against the terrain height field; STerrainHit (.bss 0x10020560) |
| CollidePair | 0x1000b630 | 2204 / 2222 | earliest contact of the collision spheres of two objects swept from their saved transforms |
| SphereObjectHit | 0x1000ad80 | 1225 / 1232 | 0x1000b104 was a false start inside it (annotation removed) |
| SH3ColManager::Explode (slot 16) | 0x1000d2a0 | 648 / 640 | the damage of the hit object and of every object in the radius (ColisionableObject::ApplyDamage) |
| RayHit, ImpulseOnSurface, ImpulseBetween, SphereHit, SphereOverlap, LinePlane, RelativeTransform, TerrainCell, TerrainLocate, GetTerrainQuad | 0x1000a260-0x1000b400 | each within 30 bytes | TerrainLocate/TerrainCell: 21,600,000 = 180 deg x 120,000; the `+ 8388608.0f` float-to-int trick |
| RestrictMovement::Action | 0x10008d90 | **MATCH** | plus Push (0x10008c40, 323/325) and RotateVector (0x10008aa0, 83/85) |
| CZonesMesh slots 1-9 | 0x1000e100-0x10010630 | each within 35 bytes | the vtable (0x1001af4c) gives the slots: BuildCollision, AddSphere, AddBox, RemoveSphere, RemoveBox, SplitSphere, SplitBox, Validate, RayIntersect (the old v1..v9 names and the stubs at 0x1000f027/0x10010524/0x10010013 were false starts inside them).  SplitBox 99% similar |
| CZonesCtrl ctor, FindNearest, CZoneCollector::Report, CSphereZone::Distance2, InRange | 0x1000f770, 0x1000ff30, 0x1000f6f0, 0x1000eb70, 0x1000e1d0 | within 10 bytes | CZoneCollector is Load's IZoneReport (vftable 0x1001b214) |
| TerrainCollider::Action | 0x100153a0 | 417 / 440 | finds the collision manager and the reference object (class 9) |
| DamageMessages helpers | 0x100156e0 (**MATCH**), 0x100157b0, 0x10015910 | | ReparentChildren, SweptSphere, IsSubmerged |
| ColisionableObject helpers | 0x100016a0, 0x10001700 (**MATCH**), 0x10001730, 0x100039f0 (**MATCH**) | | TransformPoint, ScaleVector, PointInBox, CHitListeners::OnHit; `g_ColObjects` (.bss 0x100202d4) defined |

Findings:
* **Headers.**  `SH3ZonesCtrl.h` (new, FITTED name) holds the zone classes for SH3ColManager.cpp;
  `ColisionableObject.h` now has CObjList, the field layout of `ColisionableObject` (bases sRenderController
  and CObjList; the net object +0x48 and the sAutoPointer +0x78 are placeholders), `CRigidBody` (the ship
  body at +0xC8: slots 25-36), the hit records `SColPair`, `STerrainHit`, `SRayHit`.  SH3ZonesCtrl 31/64 ->
  32/62 (two new MATCHes less three false-start annotations), Debris unchanged.
* **Out-of-line and inline transforms.**  0x100016a0 (point by Transform3D) and 0x10008aa0 (rotation) are
  called across TUs, yet the same expansion is inlined in Action, CollidePair and the sphere loops: the
  header has an inline `TransformPointInline` for those sites and the out-of-line functions for the
  call sites (a fit of where cl inlined).
* SweptSphere (0x100157b0) calls the out-of-line TransformPoint, so the geometry helpers after
  TerrainCollider.obj are not DamageMessages' own (the tail object's name stays FITTED).
* The CRigidBody slots (energy 25, point velocity 26, the pair and single impulse factors 27/28,
  ApplyImpulse 29, SetPosition 33, UpdateTransform 36) are read from the calls; restitution is
  `-(rebound + 1) * k * vn`, friction `min(0.4 j, 0.1 k' |vt|)`.

## Eighth pass (2026-11-03): every body written

From-source link: 98,304 -> **143,360** bytes, `.text` 0xdb60 -> **0x16bb0** (original 0x17040; the game
code ends at 0x10016db4 against 0x10017210, 1,132 bytes short), residue 141,089 -> **136,249**
(`test_relink_sh3collisions_src.py` RESIDUE_MAX 136,500).  Hybrid: **359** functions spliced, residue
674 unchanged (MATCH_MIN = SPLICE_MIN = 359; sh3match 359/509).  No STUB is left in the 18 TUs.  The
new bodies follow the original's control flow from Ghidra (vtable-only functions decompiled with
`ghidra_scripts/ResDecompAt.java` on a scratch import) or, for Explode, the raw disassembly; nearly all
are DIFF within a few percent of their size (`tools/res_sizes.py sh3collisions`).
`tools/col5_status.py` prints sh3match per TU, the hybrid splice count/residue and the from-source
residue/size/.text in one run.

| TU | functions written | notes |
|---|---|---|
| ColisionableObject.cpp | the controller (ctor 0x10004ac0, copy ctor, dtor, Action 0x10003a40, Message 0x10002a60, Start 0x10002730, ApplyDamage 0x10003d60, HitDamage 0x10003600, ZoneDamage 0x10002bd0, CrashDamage 0x10002e70, Sink (slot 16) 0x10003100, Break 0x10001e70, FindHalves, CanBreak, CreateDamage 0x100019f0, AddBreak, NotifyImpact 0x10004fa0, the net members GetInterface/HandleMessage/Serialize, ConfigObject/InstantSave), CSinkSweep::Message 0x10001ad0, CheckZone 0x100017b0, SetNetHierarchy 0x10001980, CSphereZone::Contains 0x100022f0, CMoveConstraint Constrain/Clear | 6/20 -> 21/59.  Bases: sRenderController, CObjList (+0x40), CCollisionFx (+0x74, SH3CollisionEffects' effect slots), CColObjNet (+0x48, a TColMessage<0x47>), ISaveLoad (+0x70) -- CCollisionFx has no vptr, so it is laid out after the polymorphic bases although its ctor runs before CColObjNet's, as in the original |
| DamageEffects.cpp | Action 0x10006b30, Flood 0x10006870, Sink 0x10005780, Explode 0x100054b0 (a local static sAmmoDamageInfo), StartEffect 0x10006480, HandleMessage 0x100066c0, Message, ctors/dtor, InstantSave, CDamageMessage OnReceive/SetStates, CZoneState (ctor, SetDamage, GetType/GetFlood/GetTimeToSink, Update, links, FindLinkObject, LinkZones, dtor), FindController 0x10005300, BoxCorner 0x10007370, DamageLinked 0x10005220 | 10/21 -> 18/40 |
| StaticObject.cpp | the grid builder 0x100143a0, Locate 0x10013540, GetRange 0x100135c0, RemoveObject 0x10013880, GrowBox, RayBoxExit 0x10013360, Collide/Collide2 (slots 16/17), BeforeRender (the debug grid display) | 13/18 -> 14/23 |
| TerrainCollider.cpp | Collide 0x10014bf0 (static-object cells, terrain, the collisionable objects' box ellipsoids; at most four passes) | 2021 / 1961 bytes |
| SH3ZonesProps.cpp | the Zones.cfg load (CZonesPropsData ctor 0x100115c0), SaveConfig 0x10010b80, the CZonesProps ctor, CZoneType::GetCargo 0x10010730 | the CZoneType field names now follow the .cfg keys (the offsets were right, the names shifted); SCargoType has the explosion object at +0x10 |
| SH3ZonesCtrl.cpp | CZonesCtrl::Load 0x1000fa30, the copy ctor 0x1000f870, UpdateZones 0x1000fda0 | |
| DamageMessages.cpp | CDamageMessage/CSaveDamageMessage/CObjectDestroyedMessage/CAmmoDamageMessage Serialize, SerializeDamagePos | 79/98 -> 83/98 |
| Explossive.cpp, SinkingEffects.cpp, SH3CollisionEffects.cpp | CExplossive::Explode 0x10008290, CSinkingEffects::Action 0x10012fc0, OnCollision/OnImpact | Explossive 16/19 -> 18/19 (OnHit/OnImpact match now) |

Findings:
* **The +0x1C user data of SH3ZonesProps** holds the zone types at +0x30 (0x44 each), the compartment
  names at +0x28 (0x40 each), the default type at +0x34, the cargo types at +0x38 and the explosion
  range/collision factor at +0x40/+0x44.  `sAmmoDamageInfo::s_fVariation`/`s_fArmorFactor` are the
  "Penetration Threshold"/"Armor Level Factor" of Zones.cfg.
* **CAmmoDamageMessage** (0x50): shooter id +0x28, random seed +0x2C, flags +0x30 (2: the object itself
  was hit), local hit point +0x34, attacker +0x40.  The receiver replays ApplyDamage with the seed.
* **CDamageMessage** is the DamageEffects itself (+0x40): owner +0x28, three bytes per zone at +0x2C
  (level and flood in 1/255), count +0x30.  CSaveDamageMessage writes the zone states in chunks (flag
  0x800 asks for another message when fewer than 0xD0 bytes are left).
* `CColMsgStream::SerializeShort/SerializeByte` are out of line (0x10015e20/0x10015db0) while the int
  and byte reads/writes of SerializeDamagePos, CSaveDamageMessage and CDamageMessage are expanded in
  place: `__declspec(noinline)` on the first two and `__forceinline` copies (`SerializeIntInline`,
  `SerializeByteInline`) for the others (FITTED devices).
* Per-TU code size of the from-source link against the original (start offsets of the next TU):
  ColisionableObject+AmmoDamageInfo -336, DamageEffects -176, RestrictMovement +48, SH3ColManager -224,
  SH3ZonesCtrl +192, SH3ZonesProps -240, StaticObject -112, TerrainCollider+DamageMessages -156.

## .text gap pass (2026-11-03)

From-source link: `.text` 0x16bb0 -> **0x16c20** (original 0x17040; 1,056 bytes short), residue 136,249 ->
**136,213** (`test_relink_sh3collisions_src.py` RESIDUE_MAX 136,400).  Hybrid: **360** spliced, residue 674
unchanged (MATCH_MIN = SPLICE_MIN = 360; 360/509).  Tools: `gap_tumap.py sh3collisions sh3collisions_src.py
--objs` (per-object offsets), `gap_align.py` (see envsim.md, ".text gap pass").

* **The class's default sAmmoDamageInfo** (0x100202d8, `g_DefaultAmmoInfo`, FITTED name): a global
  `sAmmoDamageInfo(0, 0)` defined before `g_ColisionableObjectClass` (dynamic initializer 0x10017990, atexit
  0x10017de0).  ColisionableObjectClass's constructor sets its MinRadius 0.025, MaxRadius 0.1, MinEF 20,
  MaxEF 25, AP 100 and calls Randomize (the 60 missing bytes of 0x10002550, now **MATCH**).
* **ColisionableObject's `.bss`** is now the original's: `s_pDamageEffectsClass` 0x100202d0,
  `g_ColisionableObjects` 0x100202d4 (renamed from `g_ColObjects` for the hash walk, cl-data-order.md),
  the default ammo 0x100202d8, the class 0x10020310, and `s_NetHit` (0x10020330) a function-local static of
  HandleMessage (its own `.bss` section after the TU's, codegen-recipes item 9).  Names chosen with
  `clorder.solve`.  (Before, sh3match reported GetRuntimeClass's `g_ColisionableObjectClass` against the
  `.bss` base implied by the default ammo.)
* **Per object** (link offsets, `gap_tumap --objs`): AmmoDamageInfo+ColisionableObject -336 -> -272,
  DamageEffects -176, SH3ColManager -224, SH3ZonesCtrl -144, StaticObject -128, SH3ZonesProps +96 (the
  CZonesPropsData constructor is 97 bytes long), ShipDamageState/SinkingEffects -32 each, TerrainCollider
  -128 (Collide +60, the rest short), DamageMessages +16 (the from-source `.text` then ends 1,056 short).
* **STL inlining (open).** The original's `vector<IExplosive*>::_Insert_n` (0x100047b0, 736 bytes with its
  catch funclets) inlines `_Ucopy` (memmove), `fill` and `copy_backward` and calls only `_Ufill` (0x10004a90,
  twice); VC7.1 Toolkit's `<vector>` compiled here calls all of them out of line (588 bytes), even in a
  one-function probe TU, with `#pragma inline_depth(255)` and with `/Ob2`/`/Ox`.  `/EHsc` inlines more
  (2 memmoves) but costs 6-31 matches in every TU (tried in a scratch copy: not the original's flags).  The
  original's STL headers (or another build setting) differ; the vector helpers of CHitListeners and
  DamageEffects account for most of the remaining gap of those two objects.
  Further checks (2026-11-04, one-function probe, `/O2 /MD /W3`): `#pragma inline_recursion(on)`,
  `inline_depth(255)`, both together, and `/Ob2` with `inline_recursion(on)` all give the same 581-byte
  `_Insert_n` with `_Ucopy`/`_Uninit_copy`/`_Uninit_fill_n` out of line. A pointer wrapped in a struct
  behaves the same (590 bytes). The other images' `_Insert_n` give no counter-evidence: every one that
  sh3match binds is a struct-element vector and MATCHes with our headers (sh3exe ×7, and SH3Collisions'
  own `vector<SZoneEffect>::_Insert_n` at 0x100110b0, 693 bytes). That includes this same plugin, so the
  headers are very likely the same ones. Untested hypothesis: 0x100047b0 is a different instantiation
  than assumed (another element type, or a container/member with a non-trivial copy), not a different `<vector>`.

## Classes (ExportClass names, in address order)

| class | runtime-class constructor | notes |
|---|---|---|
| AmmoDamageInfo | 0x10001315 | |
| ColisionableObject | 0x100026c0 | "ColObjectCtrl Render Controller." |
| Explossive | 0x1000815d | |
| ObjectRemains | 0x100087c2 | |
| RestrictMovement | 0x10008b00 | its TU spans 0x10008a20-0x10009033 |
| ScalableParticleEffect | 0x100095c7 | |
| SH3ZonesCtrl | 0x1000f6a9 | |
| StaticObject | 0x10013a37 | |
| TerrainCollider | 0x10014ad7 | |

The order looks alphabetical, as in EnvSim. The image also has STL and C++ EH (MSVCP71
basic_string, `_CxxThrowException`) and MessageNet message classes; their TUs are not
identified yet.

## Link model (layouts/sh3collisions.py)

Built with es_actblob, as for EnvSim (see `envsim.md`). Additions:
* **`.text$x` tail.** The game's EH funclets come after the CRT, at 0x100178e0. The 9 funclets
  are SafeSEH handlers (`sxdata`) and sort into the handler table with `_except_handler3`.
* **CRT order.** dllsupp, atonexit and ftol2 come before the `??0exception(const&)` thunk.
  ti_inst (type_info's vftable 0x1001c754, referenced by the game's RTTI descriptors) comes
  before `_CxxThrowException`. ehvecdtr is pulled by ti_inst.
* **The game's `operator delete` (0x10001150, `jmp [EngFree]`) also serves the CRT.**
  type_info's `??_E` binds to it. Without it, MSVCR71 `??3` would be imported.
* **`_stricmp` through OLDNAMES.** It is loaded after KERNEL32's DisableThreadLibraryCalls,
  which gives the 105/2067 Rich record (es_actblob `aliases`).
* **Phantoms.** Import0 313 = 232 imports + 81 phantoms. The placement comes from
  `es_iatfit.py fit 81` (greedy start; 84 IAT slots differ, against 108 without phantoms). The
  `.reloc` ballast is 753.

## Fitted, not recovered

* gap2 pass: the `COL_BIND_UNREGISTER`/`COL_BIND_REGISTER` binding markers in ColisionableObject.cpp (not
  source); the spelling of the in-class Register/Unregister bodies (their in-class placement is attested by
  the emission order and the inlining of `_Insert_n`).  `// FITTED` code: none.

* .text gap pass: the names `g_DefaultAmmoInfo` and `g_ColisionableObjects` (chosen for the `.bss` hash
  walk; the addresses and the contents are attested), `s_NetHit` as a local static (placement attested, the
  enclosing scope chosen).  `// FITTED` code: none.

* Eighth pass: every new member, type and function name (`CColObjNet`, `CSinkSweep`, `CheckZone`,
  `SetNetHierarchy`, `CreateDamage`, `CanBreak`, `FindHalves`, `Break`, `AddBreak`, `ZoneDamage`,
  `CrashDamage`, `HitDamage`, `Sink`, `NotifyImpact`, `Start`, `ComputeCenter`, `CSphereZone::Contains`,
  the `MSG_COL_*` names, `s_pDamageEffectsClass`, `s_NetHit`; DamageEffects' `Flood`, `Sink`, `Explode`,
  `StartEffect`, `FindController`, `BoxCorner`, `DamageLinked`, `SZoneNet`, `SLinkCtx`,
  `s_ExplosionHit`, every CZoneState member name; StaticObject's `Locate`, `GetRange`, `RemoveObject`,
  `GrowBox`, `RayBoxExit`, `SCellEntry`, `s_pCandidates`; `SaveConfig`, `GetCargo`, the CZoneType and
  CZonesProps field names; `s_pUpdateRoot`, `s_pObjList`; the CAmmoDamageMessage/CDamageMessage field
  names).  The view structs other TUs use for a class of another TU (`CZoneTypeV`, `SZonesPropsData`,
  `CZoneStateV`, `CShooter`, `CHydroV`, `CColMgrV`, `CStaticObjectV`, `CCellGridV`, `SDamageEffectsV`,
  `SRayHitV`, the local `SRayHit`/`ColisionableObject` declarations in SH3CollisionEffects.cpp, ...) are
  stand-ins for the shared headers the original had.  Devices: `__forceinline` on StaticObject's
  `Extreme`, `SerializeIntInline`/`SerializeByteInline`, `__declspec(noinline)` on
  `SerializeShort`/`SerializeByte`.  `// FITTED` bodies: none (every body follows the original's code).

* Seventh pass: the file name SH3ZonesCtrl.h; every new type, member and function name
  (`CRigidBody` and its slot names, `SColPair`, `STerrainHit`, `SRayHit`, `CTerrain`, `CTerrainHeights`,
  `CStaticCollider` (a view of StaticObject.cpp's CStaticObject), `CPlayCtl`, `IZoneReport`,
  `CZoneCollector`, the CZonesMesh slot names, `SphereHit`, `SphereOverlap`, `LinePlane`,
  `RelativeTransform`, `TerrainCell`, `TerrainLocate`, `GetTerrainQuad`, `RayHit`, `SphereObjectHit`,
  `ImpulseOnSurface`, `ImpulseBetween`, `CollidePair`, `RayCollide`, `TerrainCollide`, `Explode`,
  `TransformPoint`/`TransformPointInline`, `RotateVector`, `PointInBox`, `ScaleVector`, `SweptSphere`,
  `IsSubmerged`, `FindNearest`, `Push`, `g_ColObjects`, `s_fHeights`, `s_TerrainHit`, `s_Quad`, `s_RayHit`,
  the `SCENE_*`/`VIEW_ORIGIN` offset macros); the split between `TransformPointInline` and the
  out-of-line TransformPoint (a device for cl's inlining choices).  `ColisionableObject`'s placeholder
  members (`m_Net`, `m_Ptr`, `_pad*`) are layout stand-ins, not the original members.  No `// FITTED`
  code bodies: the STUB of ColisionableObject::ApplyDamage (0x10003d60) and
  CTerrainCollider::Collide (0x10014bf0, now `bool Collide()`) are placeholders.

* Sixth pass: the names `g_szSH3ColManager`, `g_nNextAxis`, `g_nBoxTriangles`, `g_nCubeCorners` (the
  contents and addresses are attested).

* The phantom names and placement (`layouts/sh3collisions_phantoms.json`).
* All file and class-member names in `RestrictMovement.cpp`. Its field layout comes from the
  code; the Message constants are attested.
* `__forceinline` on `RestrictMovement(list, owner)`: a device to obtain the inlining of the
  original.
* The 21 empty Rich objects of the layout.
* `ObjectRemains.cpp`: the file name and the member names (the class name is attested).
* Third pass: the file names AmmoDamageInfo.cpp/.h, Explossive.cpp, ScalableParticleEffect.cpp; all
  member names; `IRuntimeSwitch`, `IExplosive` (its three hook names), `CHitTarget`, `CArmorInfo`,
  `Clamp`, `VectorLerp`, `RandomRange`. Class names attested: sAmmoDamageInfo,
  sRuntimeAmmoDamageInfo, CExplossive (exports), ScalableParticleEffect (ExportClass).
* Devices, not source: `__forceinline` on `~ScalableParticleEffect` (codegen-recipes item 3) and on
  RestrictMovement's constructor (still needed under `/O2`); `__declspec(noinline)` on the
  Explode stub (only while it is a stub).
* Fourth pass: the file names Debris.cpp, SH3CollisionEffects.cpp, SH3CollisionsCommands.cpp,
  SinkingEffects.cpp, StaticObject.cpp, TerrainCollider.cpp (the class names are attested); all
  member names; the helper types `TListNode`, `CZonesMesh`, `CZone`, `CZonesCtrl`, `CHydro`,
  `CSinking`, `IEventSource`, `CEffectCtl`, `CCollisionFx`, `TPtrVector`, `CCellGrid`, `Vec3`,
  `CStaticGeometry`, `CMoveConstraint`, `IRuntimeSwitch` (SinkingEffects' copy); the function
  names `UpdateZones` (0x1000fda0), `RandomRangeInline`, `Launch`, `GetCell`, `BuildGrid`,
  `Collide`/`Collide2`; the globals `g_DebrisList`, `g_StaticObjects`,
  `g_szSH3CollisionsCommands` (its address 0x100200f4 in `.data` is attested) and the message
  names `MSG_ZONES_GETMESH`, `MSG_GET_SWITCH`, `MSG_SET_MASK`, `MSG_GET_CONSTRAINT`,
  `MSG_MOVE_OFFSET`.
* `TPtrVector` (SH3CollisionsCommands.cpp) stands in for `std::vector<sVirtual *>`.
* `RandomRangeInline` (Debris.cpp) is an inline copy of AmmoDamageInfo's RandomRange.
* Devices, not source (fourth pass): `__forceinline` on `~CStaticObject`, on CStaticGeometry's
  constructor and on CSinkingEffects' copy constructor; the `static` linkage of Debris'
  runtime-class pointers.

* Fifth pass: the file names ColisionableObject.cpp/.h, DamageEffects.cpp, SH3ColManager.cpp,
  SH3ZonesCtrl.cpp, SH3ZonesProps.cpp, ShipDamageState.cpp, DamageMessages.cpp, SH3ColMessages.h (the
  runtime-class and message names are attested); DamageMessages.obj's place in the link order; every
  member and helper name of the new TUs (`CObjList`, `IObjList`, `CHitListeners`, `IHitListeners`,
  `CMsgFinder`, `CZoneState`, `CZonesMesh`, `CZone`/`CBoxZone`/`CSphereZone`, `CZonesProps`,
  `CZonesPropsData`, `IZonesSweep`, `CZoneType`, `SCargoType`, `SZoneEffect`, `SweepZones`,
  `SaveZonesConfig`, `TColMessage`, `TColCreator`, `CColMsgStream`, `SDamagePos`,
  `SerializeDamagePos`, the message member names, `g_DamagePointer`, `g_pZonesProps`, the
  MSG_ZONES_*/MSG_ZP_* names).
* Placeholder1-4.cpp (all `// FITTED`): dead callers chosen among exports SH3Collisions.act does not
  import, with the hybrid fit's per-DLL counts; they also fill the Rich C++ object count (25).
* Devices, not source (fifth pass): `__forceinline` on `~CZonesProps`, `~CZonesPropsData`,
  `~SH3ColManager` and on CZonesPropsData's copy constructor; `__declspec(noinline)` on the stubs
  `SaveZonesConfig` and `CCellGrid::CCellGrid` (only while they are stubs).  STUB bodies (e.g. the
  CIniFile frame of the Zones.cfg load) are not the original code.

## Open items

* The IAT order (84 slots).
* ObjectRemains' Message (esi saved inside the `if`).  (RestrictMovement's Action and
  CExplossive::Explode are written.)
* (Written in the seventh and eighth passes.) Fifth pass, not written: most of ColisionableObject (the controller 0x10002730-0x10005030: ctors,
  Action, Message, BeforeRender, the net object 0x47, the zone damage 0x10001ad0-0x10001e70),
  DamageEffects (0x10005300-0x10005bd0, 0x10006480-0x10007970: the damage, flooding and
  replication code), the vector helpers of CHitListeners (0x100038a0, 0x10004530,
  0x10004710-0x10004a90).  STUBs: SH3ColManager's collision code (0x1000a260-0x1000d2a0, Action
  0x1000d5a0), SH3ZonesCtrl's mesh virtuals and Load (0x1000e100-0x1000e260, 0x1000efa0-0x1000f770,
  0x1000fa30-0x10010630), SH3ZonesProps' Zones.cfg load/save, the Serialize of CDamageMessage and
  CSaveDamageMessage, SerializeDamagePos, the three hierarchy helpers 0x100156e0-0x10015a0f.
* (Stubs written in the eighth pass; the DIFFs remain.) Fourth-pass stubs and DIFFs: SH3CollisionEffects OnCollision/OnImpact; SinkingEffects Action;
  StaticObject 0x10013b00/0x10013cd0/BeforeRender, Action (DIFF) and the grid builder
  0x100143a0 and helpers 0x10013360-0x10013880 (not annotated); TerrainCollider Collide/Action,
  constructors, Message and ??_G (DIFF); Debris::Start (constant content).
* The from-source link: its size, Import0 and import set follow the unwritten code above.
* .text gap pass, open: `.text` 1,056 bytes short; the STL inlining of the vector helpers (see the .text gap
  pass); GetRuntimeClass 0x100017a0 and the `.bss` order are fixed.
* Eighth pass, open: no STUB is left; the from-source `.text` is 1,132 bytes short (see the per-TU
  table above: ColisionableObject's compiler-generated members -- the length_error dtors, the message
  ??_G, the vector helpers -- are emitted at other places than in the original, SH3ColManager's
  TerrainCollide is 124 bytes short, CMoveConstraint::Constrain 94); the residue falls in bulk only when
  every TU has its exact size.  Register-allocation near misses (codegen-recipes item 20) were not
  attempted for the new bodies.  The new bodies are DIFF: their sizes are within a few percent.

## literal_scan pass (2026-11-04)

`tools/literal_scan.py sh3collisions`: 17 (+4 strings from the full-extent scan) -> **0** suspects.
ColisionableObject::Sink and DamageEffects::Sink: `2.0 * (Random32() * 2^-32)` (`fadd st,st`), `(float)(0.05f *
(R)) + 0.05f`, `(float)(0.2f * (R)) - 0.1f + c[k]`, `mass * 0.0009842064f` (a float constant); Explode: the
explosive force as `ef = s1 * s0 * f * 1000.0f; ef *= factor; EF = ef * 0.5f` (cl folded 1000 * 0.5 = 500 and
reordered the factors). Debris::Start: `float lo = 0.1f; RandomRangeInline(0.0f, 0.5f - lo) + lo` (the
original's 0.3999999985 is 0.5 - (double)0.1f, folded in double; now **MATCH**, Debris 10/10).
TerrainCollide: the wrap correction is a `double` (`fadd qword 43200000.0`, `fmul qword (double)0.1f`).
SH3ZonesProps: "Data\Zones.cfg" is a const array `g_szZonesCfg` (FITTED name; 0x1001b3b4 sits beside the
vftables, and the constructor's `strcat` copies it by its run-time length: `mov eax, imm` + `rep movsd`).
Results: MATCH_MIN/SPLICE_MIN 365; hybrid residue 674 unchanged; from-source 136,213 -> 136,273
(`.text` 0x16c20 -> 0x16c30, original 0x17040; positional shift, within RESIDUE_MAX 136,400).

## gap2 pass (2026-11-04): the `_Insert_n` instantiation, compiler-generated members annotated

From-source link: residue 136,273 -> **135,997** (`test_relink_sh3collisions_src.py` RESIDUE_MAX 136,100),
`.text` 0x16c30 -> **0x16cc0** (original 0x17040; 896 bytes short).  Hybrid: **401** spliced (was 365),
residue 674 unchanged (MATCH_MIN = SPLICE_MIN = 401; sh3match 401/543; `reloc_ballast` 736 -> 722 for the
14 more DIR32 relocations of the newly spliced functions, which otherwise grow the `.reloc` virtual size by
28 bytes and the residue by 1).  literal_scan 0 suspects.

* **The `_Insert_n` hypothesis, tested.**  0x100047b0 *is* `vector<IExplosive *>::_Insert_n` (CHitListeners'
  vector), not another instantiation: what differs is when it is compiled.  In the original, CHitListeners'
  `Register`/`Unregister` are **in-class virtuals** (only referenced by the vftable): their IL is generated
  when the vftable is emitted, after the TU's other template instances, and the vector members they first
  use (`erase`, `push_back` -> `insert` -> `_Insert_n` -> `_Uninit_copy`) get their IL after them.  Those
  members are then compiled callers-first and inline their callees from IL (as without /Og): `_Insert_n`
  inlines `_Ucopy`, `_Ufill`, `fill`, `copy_backward` and calls `_Uninit_copy` (0x10004a90) only in the
  reallocating branch; `erase` inlines `copy` (memmove).  Moving the two bodies into the class (ColisionableObject.h)
  gives `_Insert_n` its 736 bytes (**MATCH**), the original order Unregister, erase, `??_GCHitListeners`,
  Register, push_back, insert, `_Insert_n`, `_Uninit_copy`, and `Register` matches once written with early
  returns (`if (!l) return false; ... if (it != end) return false;`).  The earlier probes (pragmas, /Ob2,
  /EHsc, a wrapped pointer) all compiled `_Insert_n` *after* its callees, which is why nothing changed.
  A scratch `/Og-` compile reproduces the original's inlining pattern but not its code (1,636 bytes).
  Rule recorded in cl-emission-order.md ("Template members first used by a vftable-only inline virtual").
* **Annotations** (exact matches found with the new `tools/gap2_unannot.py`, which compiles a TU, masks the
  relocation fields and searches the original `.text`): ColisionableObject's `vector<IExplosive *>` members
  (`_Buy` 0x10003850, `_Tidy` 0x100038a0, `_Uninit_copy` 0x100038d0/0x10004a90, `_Ucopy` 0x10004470, the copy
  constructor 0x10004490, `reserve`, `erase`, `push_back`, `insert`, `_Insert_n`), the std exception members
  (0x10002210-0x100022b0, 0x10003320), `allocator::construct`, the `??_E` adjustor thunks of ColisionableObject
  (0x100035c0-0x100035f0), the message ctor 0x100039a0 and `??_G`s; DamageEffects' `vector::size`, the message
  `??_G`s and constructors 0x10005fa0; ShipDamageState's exception copy ctor 0x100127f0.  ColisionableObject
  24/59 -> **50/84**, DamageEffects 18/40 -> **26/48**, ShipDamageState **37/37**.  Identical ICF-folded
  dtors/ctors whose vftable relocations bind ambiguously (0x10003940, 0x100033e0, 0x10003450, 0x10005db0,
  0x10005f00) were left unannotated.
* **Per object** (`gap_tumap --objs`, link offset at the start of the next object): AmmoDamageInfo 0,
  ColisionableObject -80 (it also holds the message members the original has in DamageMessages: its own code
  is ~400 bytes short), DamageEffects -128, Explossive -16, ObjectRemains +16, SH3CollisionEffects -32,
  SH3CollisionsCommands +32, SH3ColManager -288, SH3ZonesCtrl -144, SH3ZonesProps +32, SinkingEffects -64,
  StaticObject -128, TerrainCollider +48.
* Tried, not kept: the message bases `TColMessage<ID>` as macro-generated non-template classes (puts
  DamageEffects' constructor in place as in the original, but the residue rises by 105); DamageEffects'
  `Explode` is deferred by its local static (`static sAmmoDamageInfo s_Info(0)`: a function whose local
  static has a destructor waits for its atexit thunk, which is compiled after the end phase), while the
  original compiles it in place after two `??_G`s: open.

Fitted, not recovered (gap2): the `COL_BIND_UNREGISTER`/`COL_BIND_REGISTER` binding markers (not source); the
in-class placement of Register/Unregister is attested by the code shape (emission order and inlining), their
bodies' spelling is chosen.  `// FITTED` code: none new.

Open (gap2): `.text` 896 bytes short (SH3ColManager -288 with TerrainCollide -124, DamageEffects -128, the
message members that sit in ColisionableObject/DamageEffects instead of DamageMessages, StaticObject -128,
SH3ZonesCtrl -144); DamageEffects' emission order (Explode, the CZoneState block at the end, the template
`TColMessage` members); item-20 register near misses not attempted in this pass.

## Logic audit (2026-11-04, new owner)

**Method.** `re/tools/sh3_audit.py`, generalised to any image (the build.json "image" of each TU),
run over every TU with fresh sh3match reports, then every flagged call or constant difference read
by hand. `re/tools/fconsts.py` lists a function's float/double constants in order.

**Behaviour fixes:**

| function | error | evidence | fix |
|---|---|---|---|
| ColisionableObject (layout) | a spurious `int m_nA4[3]` member at the start of the controller's own fields: every member was 12 bytes late, sizeof 0x1d8 against the original's 0x1cc (`push 0x1cc` in Clone/CreateInstance); FindHalves used 0x1a8 for `m_pHalves` (original 0x19c) | the bases with a vfptr come first, then CCollisionFx (no vftable) at +0x74, whose `m_fTimer[3]` is +0xA4..+0xAF, so the own members start at +0xB0 as the header comments say | member removed (a comment line keeps the line count). ColisionableObject.cpp sh3match 50 -> **59/84** |
| DamageEffects::Sink 0x10005780 | the impulse clamp used the raw rsqrt estimate | 0x10005ab3..: `0x5f3485bd - (l >> 1)`, then `y * (1.5 - 0.5*l*y*y)` (one Newton step), times 6000 | `float k = (1.5f - y * y * l * 0.5f) * y * 6000.0f;` |

**Shape-only changes:**
* Sink: `imp[1] = (float)(r * 500.0) * 5.0f + 2500.0f`, computed right after `r`. The original
  keeps the double 500.0 and does not fold the expression into `(r + 1) * 2500`.
* `CZoneState::GetTimeToSink`: `float fl = m_fFlood < 1.0f ? m_fFlood : 1.0f;`. The original
  computes `1.0 - 1.0` explicitly on the clamped path. **MATCH**.

**Result.**
* Residue 135,997 -> 135,993 (positional).
* Shift-free `tools/symdiff.py`: code 27,378 bytes after the fixes.
* Both SH3Collisions tests are green.

**Still to read by hand from the audit list** (re-run `sh3_audit.py` on the TUs):
* the TerrainCollide immediates (0xff5b3481 against the original's 0xff5b3480, and the original's
  0x1499700 / 0xfeb66900 / 0x2932e00);
* Flood (0x7f against 0x80/0xff);
* the CZoneState destructor's call list. Its extent is probably mis-measured (sim 0.34).

**Follow-ups (2026-11-04):**
* **Class-size check across my images.** Every `Clone`/`CreateInstance` of anim, CameraManager,
  EventCamera, EffectManagers, StateMachineCtl, LipsSync, EnvSim and SH3Collisions either MATCHes
  (so the pushed size is equal) or audits with no immediate difference.
  * EffectLauncherClass and RestrictMovementClass: no difference.
  * TRuntime<CTextureChanger>::CreateInstance: the extent runs into the import thunks; no size
    difference.
  * The spurious-member pattern was only in ColisionableObject.
* **TerrainCollide's wrap bound** is spelled `gz <= -10800000`. The original has
  `cmp, 0xff5b3480 / jg`; ours had `< -10799999`, which behaves the same. Shape only.
* **Flood** (0x10006870): the state-sending bound is spelled `(unsigned char)i <= 0x7F`. The original has
  `cmp al, 0x7f / ja`; ours had `< 0x80`, which behaves the same. Shape only.
* **CZoneState destructor:** the audit's call list was the mis-measured extent (unreported neighbours).
  The function itself has the same calls.
* **Size work, where to start** (`objshift.py`: start shift per object; `fnsizes.py` is noisy where an
  instantiation's name appears twice in our map, e.g. `_Insert_n` at 0x100048e0 and 0x10017590):
  * the code before Debris is 0x120 short;
  * SH3CollisionsCommands -0x20;
  * SH3ColManager -0x90 (TerrainCollide 0x90e against 0x98a);
  * SH3ZonesCtrl -0x70, SH3ZonesProps -0xa0, StaticObject -0x80;
  * the end of game code is 0x384 short.

## Size pass (2026-11-09)

From-source link: residue 135,994 -> **135,563** (`test_relink_sh3collisions_src.py` RESIDUE_MAX 135,700), `.text`
0x16cc0 -> **0x16de0** (original 0x17040: 896 -> 608 bytes short), shift-free `tools/symdiff.py` code 27,378 ->
**26,736**.  SH3ZonesCtrl 32 -> 33 MATCH (SplitSphere); no TU lost a match; line counts unchanged.

**Behaviour fixes:**

| function | error | evidence | fix |
|---|---|---|---|
| SH3ColManager::TerrainCollide 0x1000bf20 | the hit point was `gx - (int)(origin.x * 10)` (the view origin twice), not the cell plus the offset inside it | `fld [s_TerrainHit.m_vLocal[0]]; call _ftol; add eax, ebx(gx)`, `fld m_vLocal[2]; call _ftol; sub edi(gz), eax` | `ix = gx + (int)m_vLocal[0]`, `iz = gz - (int)m_vLocal[2]` |
| same, sphere mode | the best-triangle test took every `d < limit` once a penetration was found | 0x792..0x7c2: `limit >= 0 ? (d >= limit -> skip) : (d < limit -> skip, d >= radius -> skip)` | `if (limit >= 0.0f ? d >= limit : d < limit \|\| d >= radius) continue;` (the shallowest penetration within the radius wins) |
| SH3CollisionEffects::OnCollision 0x10009c60, OnImpact 0x10009eb0 | returned false at the end | `mov al, 1` before the final epilogue (the early `e < 0` return keeps `xor al, al`) | `return true;` |
| CTerrainCollider::Collide 0x10014bf0 | returned "anything moved" (a second flag); Action tests the result | one flag `[esp+0x13]`, cleared per pass, the loop `while (again)` with `++iter < 4` at the bottom and `al = again` on exit | `return again;` (true only when the object still moved in the fourth pass) |

**Shape (size) changes:**
* TerrainCollide (2318 -> 2441 bytes, original 2442; the rest is the gx/gz slot pair and loop padding): the ray
  branch first; `limit` set in an if/else; TerrainLocate writes two locals copied into `lp`; the quad corners as
  four chained stores; `y = dir[1] > 0 ? lp[1] : ...`, `!(q0 < y && ...)`, `t > ray->tmin`, `dist > limit`,
  `sx = dir[0] < 0 ? -1 : 1`, int steps, `if (dir[0] != 0)` with the `<` arms in the original order; the wrap of a
  grid coordinate is an inline helper returning its flag (`WrapLon`/`WrapLat`, FITTED names: the original's
  `xor eax, eax / or ecx, eax` is a returned 0); the triangle loops by index; the hit tail inside `if (found)`
  (so the shared `return 0` block is at the end), the depth as one `(!ray ? radius - limit : depth) * 0.1f`.
* **Whole-vector copies.**  cl hoists or merges element-wise copies that appear in both arms of an `if`, and
  copies separate members one by one; the original copies 12/16-byte vectors as structs (Kernel's
  `VectorCopy` is `*(sVec3 *)d = *(sVec3 *)s`).  `SColVec3` (SH3ZonesCtrl.h, FITTED name) for LinePlane's
  second arm (188 bytes = original); CSphereZone's center and radius are a 16-byte base `SSphereShape`
  (FITTED: implicit `operator=` copies it as a block: RemoveSphere 130 = original, AddSphere -26 -> -7);
  SplitSphere copies it into its local (**MATCH**).  AddBox: the corners through one re-assigned pointer
  (-15 -> +1).
* DamageMessages IsSubmerged: the world y row (`m[1][0..2]`, `t[1]`) copied into a local `float y[4]` at the
  top (192 -> 242 bytes, original 246).
* EnvColors::GetFloatAt / GetColorAt (EnvSim): `!(x > alt)` break, the clamp as `t = lo < i ? ... : 0` then
  `t < 0 / t > 1`; only the loop-top alignment (jmp + 8 bytes padding) and the prologue order are left
  (-12 each, unchanged).

Tried, not kept: CMoveConstraint::Constrain (-94: the original keeps two identical `to = from - d * n` arms;
cl merges them however they are written: shared or per-arm `v[3]`, commuted products); SerializeIntInline as
a union (the read path then matches, the write path keeps the value in a register: -44 -> -46, CSaveDamage
-58 -> -67); RemoveObject's loop as `for (s; s != -1; s = m_pFaces[n] ? n : -1)` (-47 -> -36 but the loop
nest changes); the CSphereZone constructor's store order (loses its MATCH).

Fitted (this pass): `SColVec3`, `SSphereShape` (a base class standing for a 16-byte member of struct type),
`WrapLon`/`WrapLat` names, LinePlane's whole-vector copy (`// FITTED` in the source).

Open (size, `gap_align.py`, ours - original): CMoveConstraint::Constrain -94; SerializeDamagePos -44,
CSaveDamageMessage::Serialize -58 (the write path keeps the value in memory); RemoveObject -47; CZonesPropsData's
constructor +81; TerrainCollider::Collide +47 (frame 0xd0 against 0xb0: more stack locals); SinkingEffects::Action
-36; DamageEffects::Sink -34, CZoneState::SetDamage -22, ColisionableObject::Break -31, CrashDamage -20;
BuildCollision/AddSphere (the inlined CSphereZone vector-new loop: two pointer IVs and immediate stores in the
original).

**retscan follow-up (2026-11-09).** `tools/retscan.py sh3collisions`: DamageEffects::StartEffect 0x10006480
returns nothing in the original (its four early exits jump to the epilogue without setting eax; no caller uses
the result): now `void` (577 -> 564 bytes, original 571).  The positional residue rises to 136,142 (bound
136,250).  The two other hits are noise: GetID 0x10015e20 (a mis-measured ICF extent) and
TerrainCollider::Collide (the original's `mov al, 1` is the loop-entry flag).  Hybrid MATCH_MIN/SPLICE_MIN
raised to 412.

## Second size pass (2026-11-09)

From-source link: residue 136,142 -> **135,812** (RESIDUE_MAX 135,950), shift-free symdiff 26,666 -> **25,769**.
`.text` 0x16dd0 -> 0x16d70 (now 720 bytes short against 624): three functions that were too *long* (CZonesPropsData
ctor +81, TerrainCollider::Collide +47, both now -5) hid part of the shortfall, so the gap rose while every
function moved toward its own size.  sh3match 676 -> 683 over both plugins (DamageEffects 27 -> 29, SH3ZonesCtrl
33 -> 38); hybrid MATCH_MIN/SPLICE_MIN 412 -> 419.  Line counts unchanged.

**Behaviour fixes** (found from size gaps and `sh3_audit.py`'s displacement lists):

| function | error | evidence | fix |
|---|---|---|---|
| CTerrainCollider::Collide 0x10014bf0 | read the static object's grid at +0x44 (the view `CStaticObjectV` lacked TRuntime's 8 bytes) | original `mov eax, [ebx+0x4c]` (StaticObject.cpp: `m_pGrid` +0x4C) | `_pad40[8]` in the view |
| same | `depth >= FLT_MIN` skipped a NaN depth | `test ah, 5 / jnp` = true branch of `depth < FLT_MIN` | `!(depth < FLT_MIN)` |
| DamageEffects: every use of `CZonesCtrlV` (Sink, Explode, Action, Flood, HandleMessage, ~DamageEffects, LinkZones) | `m_pMesh`/`m_nCargo`/`m_pStates` 4 bytes low: the view had no IRuntimeSwitch vfptr (+0x28) | original `[eax+0x2c]`, `[eax+0x38]` | `m_pSwitchVfptr` in the view |
| DamageEffects::Explode 0x100054b0 | `*(m_pRoot+0x818)` read as a float factor; the explosion sent to `col->m_pColMgr`; EF from two sizes times that "factor"; min radius compared against size[1] and the factor; hit fields `m_pObject = target`, `m_pColObj = 0`, `m_n48 = 0` | +0x818 tested with `cmp eax, 0` and called `[vtbl+0x40]` at the end; `fld size[2]; fmul size[1]; fmul size[0]; fmul 1000`; three GetHalfSize compares against spilled results; stores to +0x3c (col->target), +0x40 (target), +0x5c (col), nothing to +0x48 | `mgr = *(CColMgrV **)(m_pRoot + 0x818)`; EF = volume * 1000 * factor * 0.5; `m_fMinRadius = ZMIN(ZMIN(h0, h1), h2)` (a min macro: the inner min is evaluated twice); hit fields as the original; 708 bytes = original |
**Shape changes:**
* SerializeIntInline (SH3ColMessages.h, FITTED): the write path copies the value through a float store
  (`unsigned int x; *(float *)&x = *(float *)&v;`), the read path takes the bytes of a local
  (`((unsigned char *)&x)[3]`...): both stay in memory as in the original.  SerializeDamagePos -44 -> -9,
  CSaveDamageMessage::Serialize -58 -> +8.  (What is left: the original reloads the spilled value for every shift.)
* CZonesPropsData ctor: the effect loop is `do { ... } while (strlen(text) && k < 100);` (+81 -> -5; the rest is frame
  slot order).
* TerrainCollider::Collide: `do { if (!again) break; ... } while (++iter < 4);` (the original's top test of `again`);
  the static-object ray as `ray.tmax = Normalize(ray.dir, d)` (no dir/len copies) and pos[1]/pos[2] through `pos`.
* LinkTo `__declspec(noinline)` (FITTED: /Ob2 inlined it into LinkZones; the original calls it) and its type test
  under `if (m_pParent)` -> LinkTo, LinkZones MATCH.
* Report (a `switch`), SetExtents (array references `(&mx)[3]`), SetHalfSize (`lo` local), CBoxZone::Grow
  (`s < v ? s : v`), CSphereZone::Grow (`m_fRadius < 0.0f`): MATCH.

* ColisionableObject::Sink 0x10003100: the original reads `obj->geometry` again at every use (no `g` local),
  tests `lo >= hi` (`test ah, 1 / jne` to the random arm; a NaN now takes the random arm as in the original) and
  writes the height straight into the sweep point -> **MATCH**.  The same "member re-read at every use" shape is
  worth trying on the other short x87 functions (Float::Action in EnvSim has it too).

Final numbers of the pass: residue **135,815**, symdiff **25,594**, sh3match SH3Collisions 420 (hybrid
MATCH_MIN/SPLICE_MIN 420).

Fitted (this pass): SerializeIntInline's float store / byte reads, LinkTo's noinline.

Open: the remaining list of the first size pass (Constrain -94, Sink -34, SinkingEffects::Action -36, Break -31,
SetDamage -22, CrashDamage -20, BuildCollision -28, SH3ColManager::Action -32, RayBoxExit -20, BeforeRender -20,
Collide2 -17), HitDamage/ApplyDamage (structural differences around SRayHit +0x4c/+0x50: read by hand next), the
`TRuntime<CTerrainCollider>` copy constructor (audit: +0x40/+0x44 against +0x48 and an immediate 0/1).

## View field-offset sweep (2026-11-09)

Method: `sh3_audit.py` over every TU (displacement multisets, ours-only / orig-only) plus a scratch aligner that compares
the displacements of instruction pairs `gap_align` matched as equal (it folds numbers).  Both are noisy: biased
pointer IVs, store-order permutations and difflib misalignment give most hits, so every candidate was read in context.
Views checked: `CStaticObjectV`, `CColObjV`, `CColMgrV`, `STerrainHitV` (TerrainCollider), `CZonesCtrlV`, `CZonesMeshV`,
the CZone / CZoneState views (DamageEffects), `CColObjectView` (ShipDamageState), `CStaticCollider`, `SExplosionHit`,
`CRigidBodyV` / `CColMgrV` (Explossive) and EnvSim's SEnvMgr / VisualDamage members.

* **Behaviour fix: CZoneState::FindLinkObject 0x10007430.** The DamageEffects CZone view took the linked object from
  +0x18; the original reads +0x14, the "LinkTo" CInstanceProp (SH3ZonesCtrl.cpp registers it at 0x14; +0x18 is the
  reference ~CZone releases).  View field renamed `m_pLinkTo` (+0x14) -> **MATCH**.
* No other view offset is wrong: the remaining candidates are register/store-order permutations (CMoveConstraint
  ctor/Reset, GetTerrainQuad, CCellGrid ctor, RayIntersect, ColisionableObject ctors), biased pointers (SphereHit,
  CollidePair, RayCollide, SH3ColManager::Action, ShipWake::Action) or misaligned hunks (CreateDamage, Break,
  CSinkSweep::Message, SEnvMgr's 13-entry init loop).
* CZoneState::SetDamage: the delayed branch as `if (m_fLevel < 1.0f) { ... return rest; } return damage;` and the
  timer as `t2 = delay; if (m_fTimer != 0 && m_fTimer < delay) t2 = m_fTimer;` (the original's out-of-line return
  and duplicated tail): -22 -> -13.
* Open from the sweep: VisualDamage::AfterRender (EnvSim, -20) multiplies by `m_fTexScale` four times (re-read after
  each store); ours CSEs two; every spelling of the four products tried gives the same code.

Residue 135,815 -> 136,077 (RESIDUE_MAX 136,200): `.text` grew 16 bytes toward the original and the rest is
positional; symdiff 25,594 -> **25,571**.  MATCH_MIN/SPLICE_MIN 421.

## Open list, continued (2026-11-09)

Residue 136,077 -> **135,920** (RESIDUE_MAX 136,050), `.text` 0x16d80 -> 0x16db0 (656 bytes short), symdiff 25,595.
* DamageEffects::Sink 0x10005780 -34 -> **-1**: the geometry centre as `if (g) {...} else {zeros}` (the original's
  block order), the offset and the scale as separate statement groups (`c[i] -= h[..]` then `c[i] *= 10`), the impulse
  as `imp[i] += dir[i]` (the original adds to the stored 0), the inverse-square-root seed in place
  (`float y = l; *(int *)&y = 0x5F3485BD - (*(int *)&y >> 1)`).  Same values.
* CSinkingEffects::Action 0x10012fc0 -36 -> **-20**: the world row copied into locals for both end heights, the
  submerged share as `fabs(ha < 0 ? ha : hb)`, `t = ha < 0 ? f : 1 - f` (the original's `test ah, 5 / jp`: a NaN height
  takes `1 - f`, as now), the debris z with `lo` loaded once, `m_nDebris` copied before the Random32 call.  Left: the
  a/b end points (the original copies the y/z members as integers and computes the x centre twice).

## Parked-list lead (2026-11-10)
Before resuming the x87 size gaps here, check codegen-recipes.md items 31 (re-read members, separate statements) and 32 (a scalar kept on the x87 stack and popped means a `double` local in the source).

## psw3 pass (2026-11-10)

Short pass (stopped early when priority moved to sh3.exe).  Hybrid **421 -> 424** spliced (MATCH_MIN/SPLICE_MIN 424), residue
674 unchanged; from-source residue 135,920 unchanged (RESIDUE_MAX untouched), `.text` 0x16db0.  Line counts unchanged.

* **CMoveConstraint ctor 0x10005060 and Reset 0x10005210: MATCH** (codegen-recipes item 40, Particles case).  The original stores
  `+0xc, +8, +4, +0x10`; the chain `m_vNormal[2] = m_vNormal[1] = m_vNormal[0] = 0;` stored `[0], [1], [2]`.  Written
  `m_vNormal[0] = m_vNormal[1] = m_vNormal[2] = 0;` (a chain stores its rightmost target first).  Shape only.
* **Logic fix: TerrainLocate 0x1000aa00 (MATCH).**  The south wrap test at +0x85 is `fcom qword -10800000.0 / test ah, 0x41 / jp`
  (taken for greater or unordered), i.e. the wrap runs for `pz <= -10800000.0`; ours had `pz < -10800000.0` (`test ah, 5 / jp`),
  which does not wrap at exactly -10,800,000.  Now `else if (pz <= -10800000.0)`.  The other three tests (`>=`, `<`, `>`) already
  read as the original.
* Checked, not worked (artefacts): the 0-byte DIFFs of DamageMessages (CDamageObjMessage2 ctor/dtor, CAmmoDamageMessage dtor,
  the two TColCreator::CreateObject, `??_E` thunk 0x10017200) are vftable/ctor relocation bindings (identical ICF-shaped
  bodies), GetID 0x10015e20 is the mis-measured ICF extent (see the retscan note).  Not tried: SH3ZonesCtrl Enable/GetRuntimeClass
  (0-byte), SplitBox 0x1000edf0 (`cmp edx,3 / jge` against the original's `cmp edx,2 / jg`: the same test spelled `> 2`, to try
  next), UpdateZones 0x1000fda0 (the compare `cmp eax,[edx+8] / jg` against `cmp [edx+8],eax / jl`: operand order, item 51).

Fitted (this pass): none.  Next levers: the rest of the small list from `lsdiff.py sh3collisions` (SplitBox, UpdateZones,
CSphereZone::Contains, LinePlane, GetCenter, CTerrainCollider::Message), then the parked list with items 31/32/43/45/46.
