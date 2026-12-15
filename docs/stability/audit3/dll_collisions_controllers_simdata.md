# Audit 3: SH3Collisions.act, SH3Controllers.act, SimData.dll: DIFF functions against the originals

2026-11-27. Read-only audit of the reconstruction as of tag `v1.3` (before the stage-2 fixes), original-path code
only. Question: which of the functions that do not compile byte-identical (status DIFF in `re/progress`) differ from
the original in behaviour, not only in code generation?

**Result: 167 of 167 DIFF functions checked (SH3Collisions 110, SH3Controllers 37, SimData 20).**

| image | DIFF | codegen-only | behaviour difference (new) | numeric / NaN-only / latent (new) | known precision exception only (P6 / P7) |
|---|---|---|---|---|---|
| SH3Collisions.act | 110 | 93 | 2 functions (A3-COL-01, A3-COL-02/03) | 8 functions (A3-COL-04..09) | 7 |
| SH3Controllers.act | 37 | 37 | 0 | 0 | 0 |
| SimData.dll | 20 | 20 | 0 | 0 | 0 |

Two findings change what a player sees (A3-COL-01, A3-COL-02). Both are unchanged at HEAD (92adcbb) and neither is
gated by a STAB switch. The rest are last-bit float differences, NaN-only compare forms, a log text and one latent
uninitialised argument. A3-COL-10 is a HEAD-only build problem found on the way.

Depth, honestly: about 118 functions were read instruction by instruction on the original side against the source;
about 48 (similarity >= 0.85, small constructors, thunks, compiler-generated members) were judged from the differing
lines of the aligned diff only; `CStaticObject::BeforeRender` (debug draw) only by its call / constant / branch
skeleton. The per-function tables at the end say which. No differential runs were repeated: P3 / P5 / P6 / P7
(docs/dll-rebuild) already ran every one of these functions against the original; this audit is an independent read
aimed at what those runs could not see (stack-local records, sprintf arguments the harness modelled by a call counter,
summation order, NaN arms).

## Method

* Export of `v1.3` (`git archive v1.3 src re/tools re/archive/layouts`) to a scratch directory; every TU of the three DLLs
  compiled there with `sh3match.py --show` (reports, objects and temp files outside the repository).
* Per DIFF function a listing with the original's disassembly (import / function / constant names resolved from the
  image and the progress reports), our compiled code with its relocation names, and a token diff (calls, constants,
  displacements, jcc and x87 mixes) as a hint. Caveats of that hint, both hit during the audit: it ignores esp- and
  ebp-relative displacements (A3-COL-01 is invisible to it), and constant names taken from the `inferred` maps of DIFF
  functions can be wrong (one false alarm in WaterReflection::BeforeRender: the image has 0.05 there, as ours). Every
  reported constant was read from the image bytes.
* Each function: the original's logic reconstructed from the listing and compared with the v1.3 source; our compiled
  code read wherever grouping, operand roles or stack slots mattered. Three hypotheses were confirmed by compiling a
  changed scratch copy (A3-COL-01, A3-COL-04) or by reading the image data (A3-COL-02).
* Line numbers: `v1.3` / HEAD where they differ.

## Findings

### A3-COL-01: SH3CollisionEffects::OnImpact stores the terrain normal in the wrong SRayHit member (grounding damage throws debris along garbage)

* Function: `SH3CollisionEffects::OnImpact` 0x10009eb0.
* File: `src/silenthunter_root/silenthunter3/src/SH3Collisions/SH3CollisionEffects.cpp:325-327` (v1.3 and HEAD).
* Original (the stack `SRayHit h` starts at esp+0x14: `m_pBody` h+0x58 = [esp+0x6c], `m_pZone` h+0x50 = [esp+0x64]):
  ```
  0055 mov eax, [edi + 0x18]      ; hit->m_vNormal[0]
  0058 mov ecx, [edi + 0x1c]
  005b mov edx, [edi + 0x20]
  005e mov [esp + 0x38], eax      ; h+0x24 = h.m_vDir[0]
  006d mov [esp + 0x3c], ecx      ; h.m_vDir[1]
  0071 mov [esp + 0x40], edx      ; h.m_vDir[2]
  ```
* Ours (same frame, same base):
  ```
  005e mov [esp + 0x2c], eax      ; h+0x18 = h.m_vNormal[0]
  006d mov [esp + 0x30], ecx
  0071 mov [esp + 0x34], edx
  ```
  Source:
  ```cpp
  SRayHit h;
  h.m_vNormal[0] = hit->m_vNormal[0];
  h.m_vNormal[1] = hit->m_vNormal[1];
  h.m_vNormal[2] = hit->m_vNormal[2];
  ```
  The original is `h.m_vDir[i] = hit->m_vNormal[i]`. In ours `h.m_vDir` (ColisionableObject.h:222, +0x24) stays
  uninitialised stack memory.
* Who reads it: `OnImpact` -> `col->HitDamage(&info, 0, &h, 3)` -> `ZoneDamage`, which for every damaged zone computes
  `dir = ammo->m_fEF * 100 * hit->m_vDir` and calls `CreateDamage(obj, z, dir)` (ColisionableObject.cpp v1.3 631-636;
  the original reads hit+0x24..0x2c there). `CreateDamage` copies it to `DamageEffects::m_vDir`, which
  `DamageEffects::Action` passes to `Sink(m_vDir, ...)` (the throw impulse of a part that breaks off) and which goes
  to the other machines in `CDamageObjMessage`. Nothing on this path reads `h.m_vNormal`.
* Gameplay effect: when a ship or the U-boat takes damage from hitting the sea bed or the shore, the original throws
  parts that break off along the terrain normal, scaled by 100 x the damage. Ours uses three leftover stack dwords:
  usually tiny values (the part goes straight up), but any leftover bit pattern is possible (a large vector, or
  0xFFFFFFFF = NaN, which then enters the debris' rigid body). Not reproducible between runs; in multiplayer the
  garbage vector is sent to the peers.
* Confirmation: a scratch copy with `h.m_vDir[...] = hit->m_vNormal[...]` makes the three stores byte-identical to the
  original (`89442438`, `894c243c`, `89542440`; byte diffs 306 -> 303, the rest is register allocation).
* Confidence: high. Not known (P7 lists OnImpact as FUNC-EQ; the differential runs do not compare an uninitialised
  stack record that only a callee reads).
* Fix: `h.m_vDir[i] = hit->m_vNormal[i];` (three lines; no switch needed, it restores the original).

### A3-COL-02: CZonesPropsData reads `AmmoForceMultiplyer` / `FuelForceMultiplyer` / `CustomForceMultiplyer`; the original never does (cargo explosions 75 % / 50 % of the original with the shipped Zones.cfg)

* Function: `CZonesPropsData::CZonesPropsData(sRuntimeInstance **, unsigned int)` 0x100115c0.
* File: `SH3Collisions/SH3ZonesProps.cpp:460` (v1.3) / `:475` (HEAD).
* Original:
  ```
  06e9 fld  dword ptr [eax + esi + 0x14]     ; m_pCargo[c].m_fFactor
  06ed sub  esp, 8
  06f0 fstp qword ptr [esp]                  ; pushed as a double
  06f3 lea  ecx, [esp + 0x40]                ; key buffer
  06f7 push 0x1001b514                       ; "%sForceMultiplyer"
  06fc push ecx
  06fd call edi                              ; sprintf
  ...
  0705 mov  ecx, [eax + esi + 0x14]          ; default = the current m_fFactor
  0712 push 0x1001b3c4                       ; "Global Params"
  071e call [GetPrivateProfileFloat]
  072e fstp dword ptr [ecx + esi + 0x14]
  ```
  i.e. `sprintf(key, "%sForceMultiplyer", m_pCargo[c].m_fFactor);`: an original typo, the float factor where `%s`
  expects the cargo name (the line before it, "%sExplosion", and SaveConfig pass the name).
* Ours: `06e9 lea ecx, [eax + esi + 4]; push ecx` from
  ```cpp
  sprintf(buf, "%sForceMultiplyer", m_pProps->m_pCargo[c].m_szName);
  m_pProps->m_pCargo[c].m_fFactor = ini.GetPrivateProfileFloat("Global Params", buf, m_pProps->m_pCargo[c].m_fFactor);
  ```
* What the original does at run time: the cargo table in the image (0x10020150, stride 0x18, name +4, factor +0x14)
  is None 0.0, Ammo 2.0, Fuel 1.0, Custom 1.0. As doubles all of these have a zero low dword, so `%s` receives NULL
  and msvcr71 prints "(null)": the key is always `(null)ForceMultiplyer`, which no Zones.cfg has. The factors keep
  their built-in values 2 / 1 / 1 whatever the file says.
* Ours honours the file. `GWX/data/Zones.cfg` lines 3007 / 3009 (and the OneAlex copy) have
  `AmmoForceMultiplyer=1.5` and `FuelForceMultiplyer=0.5` (these two lines look like stock data, but the stock
  1.4b Zones.cfg was not at hand to prove it).
* Gameplay effect: the factor scales the explosion of a destroyed cargo zone (`DamageEffects::Explode`,
  DamageEffects.cpp HEAD 350 / 371: `ef *= cargo->m_fFactor` and `m_fMaxRadius = range * m_fFactor * e`). With that
  file an exploding ammunition zone has 75 % and a fuel zone 50 % of the original's force and radius: magazine and
  fuel-bunker chain damage is weaker than in the original game. `docs/mechanics/sh3collisions.md:72` documents the
  keys as working, which is true for ours only.
* Confidence: high for the code difference and the "(null)" key (format string, table and both listings read from the
  image); medium for the size of the effect with stock data.
* Not known (P7's harness modelled the ini getters "by a call counter", so key texts were not compared).
* Decision needed, not just a fix: either reproduce the original (`sprintf(buf, "%sForceMultiplyer",
  m_pProps->m_pCargo[c].m_fFactor)`, or simply skip the read) so that damage equals 1.4b, or keep ours as a
  deliberate, documented gameplay fix behind a switch. Today it silently differs.

### A3-COL-03: same constructor, the "no explosion effect" log line prints another string; one buffer instead of three

* `SH3ZonesProps.cpp:459` (v1.3) / `:474` (HEAD).
* Original: `06cd lea ecx, [esp + 0x38]; push ecx; add eax, 4; push eax; push "There is no explosion effect associated
  with %s. %s was specified but not found"`: the second `%s` is the 32-byte key buffer ("AmmoExplosion").
* Source: `WriteLog("...", m_pProps->m_pCargo[c].m_szName, text);` (the effect name that was looked up).
* Also: the original has an 8-byte "%d" key buffer, a 32-byte key buffer and a 64-byte text buffer; ours uses one
  64-byte `buf`. Different only on overflow (a key longer than 31 characters corrupts the original's frame, not ours).
* Effect: log text only. Confidence: high. New.

### A3-COL-04: CZonesCtrl::FindNearest sums the box distance in another order (last float bit)

* `CZonesCtrl::FindNearest` 0x1000ff30, `SH3Collisions/SH3ZonesCtrl.cpp:744`.
* Original: `00cd fld dz; 00d5 fld st(0); fmul st(1); 00d9 fld st(2); fmul st(3); faddp; 00df fld st(3); fmul st(4);
  faddp; fsqrt` = `sqrt((dz*dz + dy*dy) + dx*dx)`.
* Source: `d = (float)sqrt((lp[0]-cp[0])*(lp[0]-cp[0]) + (lp[1]-cp[1])*(lp[1]-cp[1]) + (lp[2]-cp[2])*(lp[2]-cp[2]));`
  = `(dx*dx + dy*dy) + dz*dz`.
* Confirmed: a scratch copy with the sum written z, y, x compiles to the original's FP block.
* Effect: the distance to a box zone can differ in the last bit; matters only for an exact tie in `d < *dist` (which
  zone a hit is assigned to). Practically invisible. Confidence: high. New (same class as P7 fix 16).

### A3-COL-05: CSinkingEffects::Action: association of the two height sums (last float bit, also at 24-bit precision)

* `CSinkingEffects::Action` 0x10012fc0, `SH3Collisions/SinkingEffects.cpp:124-125` (v1.3) / `:136-137` (HEAD).
* Original: `ha = (m2*a2 + m1*a1) + m0*a0 + ty` (`fld st(1); fmul [esp+0x24]; fld st(3); fmul [esp+0x20]; faddp;
  fld st(4); fmul st(7); faddp; fadd st(1)`), `hb` likewise; `low` rounded to float before the division.
* Ours: `ha = (m0*a0 + m2*a2) + m1*a1 + ty`, `hb = (m0*b0 + m2*b2) + m1*b1 + ty`; `low` not rounded. Source:
  `float ha = m0 * a[0] + m1 * a[1] + m2 * a[2] + ty; float hb = b[0] * m0 + m1 * b[1] + m2 * b[2] + ty;`
* Effect: at most a one-tick shift of when a debris / bubble effect is spawned while a wreck crosses the surface.
  P6 documents this function as "spill set only"; the association order is not mentioned. Confidence: high.

### A3-COL-06: SH3ColManager::Action: the second inlined UpdateCenter has another grouping for m_vLocalCenter y / z

* `SH3ColManager::Action` 0x1000d5a0, original 0x067d..0x06bf; `SH3Collisions/SH3ColManager.cpp:1223` (v1.3) /
  `:1234` (HEAD), `ColisionableObject.h:364` / `:370`.
* Original, second copy: `y = (l5*c2 + l3*c0) + l4*c1 + t`, `z = (l8*c2 + l6*c0) + l7*c1 + t`
  (`067d fld [ebp+0xe8]; fmul [eax+8]; fld [ebp+0xe0]; fmul [eax]; faddp; fld [ebp+0xe4]; fmul [eax+4]; faddp`).
* Ours calls the one out-of-line `UpdateCenter` at both sites: `(l[4]*c[1] + l[5]*c[2]) + l[3]*c[0] + l[10]` (the first
  copy's grouping, P7 fix 7).
* Effect: up to 1 ulp in `m_vLocalCenter[1..2]` after a grounding or static-object contact, only if `m_bCenterValid`
  is false at that point, and only until the end of that `Action` call. Not visible. Confidence: high (code). New.

### A3-COL-07: compare forms that differ only for NaN (and +0 / -0) operands

All high confidence, all without effect on finite input; listed because P6 / P7 claim "incl. NaN" for some of them.

| function | file:line (v1.3 / HEAD) | original | source |
|---|---|---|---|
| `BoxCorner` 0x10007370 | DamageEffects.cpp:1044 / 1056 | `test ah,5; jp` : `dir[i] < 0 ? box[i] : box[i+3]` (NaN -> box[i+3]) | `dir[0] >= 0.0f ? box[3] : box[0]` for x and y (NaN -> box[i]) |
| `DamageEffects::StartEffect` 0x10006480 | DamageEffects.cpp:631 / 643 | `test ah,1; jne -> return` : `if (!(level >= 0)) return;` | `if (level < 0.0f) return;` (NaN goes on) |
| `SH3ColManager::Action` 0x1000d5a0 (0x0988) | SH3ColManager.cpp:1286 / 1297 | `a->m_fRebound < b->m_fRebound ? a : b` | `b->m_fRebound < a->m_fRebound ? b->m_fRebound : a->m_fRebound` (P7 fix 14 says "same incl. NaN": not so) |
| `CTerrainCollider::Collide` 0x10014bf0 (0x04d2) | TerrainCollider.cpp:268 / 269 | `test ah,5; jnp skip` : `if (!(r*r < dist2))` | `if (d2 <= r * r)` |
| `CTerrainCollider::Collide` (0x05da) | TerrainCollider.cpp:278 / 279 | `test ah,0x41; je skip` : `if (!(q > 1.0f))` | `if (q <= 1.0f)` |
| `RayBoxExit` 0x10013360 | StaticObject.cpp:145 / 148 | NaN `t` passes the first test | NaN `t` fails it (fails the later tests on both sides: unobservable) |

Effect: only once a position or matrix is already NaN; then the original and ours take different arms (e.g. the
original writes the NaN on into the collider's position, ours skips).

### A3-COL-08: ColisionableObject::ApplyDamage passes an uninitialised `zones` to HitDamage (latent)

* `ColisionableObject::ApplyDamage` 0x10003d60, `SH3Collisions/ColisionableObject.cpp:924` and `:1000` (v1.3) / `:933`
  and `:1010` (HEAD).
* Original: `000a xor ebp, ebp ... 0043 mov [esp + 0x68], ebp` (zones = 0 before any branch) ...
  `03f1 mov ecx, [esp + 0x68]; 03fb push ecx` (HitDamage(ammo, zones, hit, 1)).
* Source: `CZonesCtrl *zones;              // also HitDamage's (unread) second argument, as in the original` without
  an initialiser. When `hit->m_pZone` is already set on entry, `zones` is never assigned; our compiled code reuses the
  `hit` slot, so HitDamage receives the SRayHit pointer where the original passes NULL.
* Effect: none today. HitDamage's original path does not read the argument, and `CPCOL_HULL_BEGIN(zones, type, ammo)`
  (AmmoDamageInfo.h:92) acts only for type 3 while ApplyDamage passes 1. It becomes a wild pointer the moment
  anything reads it for type 1. Fix: `CZonesCtrl *zones = 0;`. Confidence: high. New.

### A3-COL-09: CTerrainCollider::Collide: two unobservable differences

* `TerrainCollider.cpp:213` (v1.3) / `:214` (HEAD): the original passes the consumed `bp` scratch slot as
  SphereObjectHit's output `point` (`027c lea ecx, [esp + 0x20]; push ecx`), ours passes `lp`
  (`0263 lea ecx, [esp + 0xc8]`). Neither buffer is read afterwards.
* `TerrainCollider.cpp:177`: the FLT_MIN length test sums `(d1*d1 + d0*d0) + d2*d2` in the original,
  `(d2*d2 + d1*d1) + d0*d0` in ours; only compared with 1.18e-38.
* Effect: none. Confidence: high. New.

### A3-COL-10 (HEAD only, build): the non-STAB `STAB_SEL` lacks parentheses; ColisionableObject.cpp and DamageEffects.cpp do not compile without STAB_ENABLED

* `src/silenthunter_root/silenthunter3/src/Stability/Stability.h:82`: `#define STAB_SEL(fixed, orig)   orig`.
* `STAB_ZONETYPE(types, type)` (ColisionableObject.cpp:67, DamageEffects.cpp:71; commit 92adcbb, A2-SIM-01 part 2)
  ends in `&(types)[type]`, and its users write `STAB_ZONETYPE(...)->m_bCritical`, which without STAB_ENABLED expands
  to `&(types)[type]->m_bCritical`:
  ```
  ColisionableObject.cpp(195) : error C2819: type 'CZoneTypeV' does not have an overloaded member 'operator ->'
  DamageEffects.cpp(1077) : error C2819: type 'CZoneTypeV' does not have an overloaded member 'operator ->'
  ```
* Effect: no gameplay effect (every build of the branch defines STAB_ENABLED), but `sh3match.py` on these two TUs and
  any `--no-stability` build fail at HEAD, so their MATCH / DIFF status can no longer be re-measured. This audit used
  the v1.3 export for that reason.
* Fix: `#define STAB_SEL(fixed, orig)   (orig)` (and parentheses around the enabled variant's result are already
  there). Confidence: high (reproduced with sh3match on HEAD, output kept outside the repository).

## Known differences, re-confirmed (not new)

* 53-bit-only precision exceptions, equal at the game's 24-bit x87 control word (P6 / P7 "Precision exceptions"):
  `CMoveConstraint::Constrain` 0x100050b0, `RestrictMovement::Push` 0x10008c40, `ImpulseOnSurface` 0x1000b250,
  `ImpulseBetween` 0x1000b400, `CollidePair` 0x1000b630, `SH3ColManager::RayCollide` 0x1000c8b0,
  `CTerrainCollider::Collide` 0x10014bf0, `SweptSphere` 0x100157b0. P7's "1 ulp in one swept-sphere run, not located"
  for RayCollide was not re-investigated.
* Original bugs present on both sides: `OnCollision` reads `COL_MASS(b)` without testing b's body; `TerrainCollide`
  wraps the hit cell's z with the longitude rule; `SH3ColManager::Explode` reads `obj->geometry->radius` before
  testing `obj->geometry` and uses `m_vLocal - p` (local minus world point) as the area-damage direction;
  `CStaticObject::Collide2` walks only the first x column (v1.3 already has the original's loop).
* SH3Controllers: the P5 FITTED rounding points (BirdCtrl, BumpMap::Action, SearchLightEffect::AfterRender's
  `volatile float p02 / p12`) were re-derived and equal the original's float32 / x87 slots. One theoretical note:
  `BirdCtrl::UpdateFlock`'s sea push multiplies the unrounded `1/y` by 0.0 in the original and the float32-rounded one
  in ours; different only for a float32-denormal y at 53-bit precision.
* SimData: the three `??_E` names at 0x10015bf0 / 0x100162a0 / 0x10016b50 in the progress reports are misbindings
  (P3); the code there is `CCountry::operator=`, `CMission::operator=` and `CCountry`'s copy constructor. Compared
  against our compiler-generated members: same stores and loops, scheduling only.

## Every DIFF function checked

Verdict "codegen-only" = same behaviour; the reason column says what differs in the bytes and how it was read.

### SH3Collisions.act: ColisionableObject.cpp (20)

| address | function | size | verdict | reason |
|---|---|---|---|---|
| 100018f0 | CArmorInfo::GetArmor | 79 | codegen-only | same three cases, same products and negations; register / block order |
| 100019f0 | ColisionableObject::CreateDamage | 222 | codegen-only | same tests (level > 0 or flood > 0), same CreateInstance arguments, same dir copy to +0x9C |
| 10001ad0 | CSinkSweep::Message | 393 | codegen-only | same calls and arguments; the flotation test differs for NaN only (`jne` vs `jp`) |
| 10001c80 | ColisionableObject::CanBreak | 270 | codegen-only | all compares, constants (10, 0, -1, 0.1, 0.3, 100) and the final roll agree |
| 10001da0 | ColisionableObject::FindHalves | 204 | codegen-only | identical logic, register choice |
| 10001e70 | ColisionableObject::Break | 826 | codegen-only | only the order of the net[] byte stores against the SetCrtWorld call and the frame size differ |
| 100024f0 | ColisionableObject::ComputeCenter | 82 | codegen-only | identical calls and operands; `this` kept in edx instead of esi |
| 10002730 | ColisionableObject::Start | 724 | codegen-only | halves loop, break-z choice (`|b| < |a|`), zones, hydro start-up and list link all agree |
| 10002a10 | ColisionableObject::GetInterface | 74 | codegen-only | same three ids and return adjustments; block order |
| 10002a60 | ColisionableObject::Message | 360 | codegen-only | all five messages agree (token diff empty) |
| 10002bd0 | ColisionableObject::ZoneDamage | 668 | codegen-only | Penetrates result as mode, delay formula, below-water test, summed value and recursion agree |
| 10002e70 | ColisionableObject::CrashDamage | 638 | codegen-only | same association of the depth sums; ours caches the zone-state pointer, compares differ for NaN only |
| 10003230 | ColisionableObject::AddBreak | 92 | codegen-only | addressing of m_vBreak only |
| 10003600 | ColisionableObject::HitDamage | 580 | codegen-only | hull damage, max(0, -hp), zone branch, break impulse cap agree |
| 10003a40 | ColisionableObject::Action | 632 | codegen-only | sink timer, 30 s removal path and the death path agree; Sink through the vtable on both sides |
| 10003d60 | ColisionableObject::ApplyDamage | 1114 | codegen-only (note A3-COL-08) | zone pick, owner / chance / penetration roll, net message and damage calls agree; `zones` uninitialised on one path (argument unread) |
| 100041e0 | ColisionableObject::HandleMessage | 644 | codegen-only | four message types agree, shooter id sign-extended on both sides, FindNearest gets the world point |
| 10004ac0 | ColisionableObject::ColisionableObject(list, owner) | 660 | codegen-only | same stores, different store order |
| 10004d60 | ColisionableObject::ColisionableObject(copy) | 560 | codegen-only | same stores, different store order |
| 100050b0 | CMoveConstraint::Constrain | 263 | known difference (P6.md) | known, P6: 53-bit only, identical at 24-bit |

### SH3Collisions.act: DamageEffects.cpp, Explossive.cpp, ObjectRemains.cpp, RestrictMovement.cpp, SinkingEffects.cpp (21)

| address | function | size | verdict | reason |
|---|---|---|---|---|
| 100054b0 | DamageEffects::Explode(CZoneShape*) | 708 | codegen-only | sim 0.915; all constants (1000, 0.5, 0.6, 1.4, 0.01, 0x1FBC4B00), ZMIN re-evaluation, hit record stores and mgr->Explode args equal |
| 10005780 | DamageEffects::Sink | 1100 | codegen-only | read fully: hydro/col class tests, offsets 0x17c..0x294, random impulse, clamp to 6000 (inverse sqrt), child removal all equal |
| 10005bd0 | DamageEffects::Message | 144 | codegen-only | branch order; RegisterObject result passed via eax instead of the temp's address (same pointer) |
| 10005c70 | DamageEffects::GetInterface | 54 | codegen-only | block order (documented null-test form) |
| 10005e60 | CDamageMessage::OnReceive | 151 | codegen-only | same loop / bounds (`i < m_nStates` unsigned byte widened); size hint in the triage is the next functions |
| 10005ff0 | DamageEffects ctor | 274 | codegen-only | sim 0.982, same stores |
| 10006170 | DamageEffects copy ctor | 237 | codegen-only | store order |
| 10006480 | DamageEffects::StartEffect | 564 | codegen-only + NaN-only (A3-COL-07) | effect search, position, CloneObject, ctl->Start(m_pZones, &level, best, 1, 1.0, 0) equal |
| 100066c0 | DamageEffects::HandleMessage | 432 | codegen-only | switch 0x4B/0x4C/0x52/0x53 cases equal incl. fallthrough and "NULL" names |
| 10006870 | DamageEffects::Flood | 696 | codegen-only | read fully: plane, Update, level change, cargo explosion + message 0x52, link sweep, state bytes, critical test, LinkTo reparent equal |
| 10006b30 | DamageEffects::Action | 1370 | codegen-only | read fully: start, states 0/2/3, constants 0.98 / 0.6 / 5 / 0.2 / 20-30, local.flag, messages 0x4B / 0x4C equal; lowest-zone sum has the same order in both |
| 10007090 | CZoneState ctor | 66 | codegen-only | same fields zeroed |
| 10007120 | CZoneState::SetDamage | 407 | codegen-only | both paths (delay 0 / queued), clamps and returned excess equal |
| 10007370 | BoxCorner | 95 | NaN-only (A3-COL-07) | x/y selection written with >= instead of < |
| 10007610 | CZoneState::Update | 478 | codegen-only | sim 0.987; queued damage/leak, flooding test and rate equal |
| 10007970 | CZoneState dtor | 147 | codegen-only | ours inlines Unlink in the loop |
| 10008290 | CExplossive::Explode | 675 | codegen-only (known: spill set) | read fully; impulse / torque constants and call args equal |
| 10008880 | CObjectRemains::Message | 99 | codegen-only | push order of esi/edi |
| 10008c40 | RestrictMovement::Push | 327 | known difference (P6: 53-bit-only 1 ulp) | logic equal |
| 10008fd0 | RestrictMovementClass::CreateInstance | 102 | codegen-only | store order of the inlined ctor |
| 10012fc0 | CSinkingEffects::Action | 731 | codegen-level numeric difference (A3-COL-05) | association order of ha / hb and float spills; logic, constants, loops equal |

### SH3Collisions.act: SH3CollisionEffects.cpp, SH3ColManager.cpp (17)

| address | function | size | verdict | reason |
|---|---|---|---|---|
| 10009c60 | SH3CollisionEffects::OnCollision | 592 | codegen-only | all h/info fields, both HitDamage calls (args &info, 0, &h, 3), EF order, effect launch checked by offset; original's b-body bug reproduced (known) |
| 10009eb0 | SH3CollisionEffects::OnImpact | 470 | **behaviour difference (A3-COL-01, new)** | terrain normal stored to h+0x18 (m_vNormal) instead of h+0x24 (m_vDir); rest (AP, radii, point copies, EF, thresholds 0.1 / 1e5, effect 1/2) equal |
| 1000a260 | SphereHit | 379 | codegen-only | ColXformS grouping, Collide slot 0x40 args, `depth < r - d` compare equal; registers only |
| 1000a460 | GetTerrainQuad | 83 | codegen-only | same eight stores and GetHeights argument order; store order only |
| 1000a550 | SphereOverlap | 332 | codegen-only | identical except `fld st; fmul mem` vs `fmul mem` operand forms (commutative) |
| 1000a6b0 | LinePlane | 188 | codegen-only | eax/edx swap in the final vector copy |
| 1000a800 | RelativeTransform | 101 | codegen-only | original calls TransformPoint 0x100016a0, ours the out-of-line TransformPointInline: identical body (alias-safe, same grouping); push order / registers |
| 1000a8d0 | TerrainCell | 293 | codegen-only | `fld st0; fadd [2^23]` vs `fld [2^23]; fadd st1`; same constants |
| 1000ab20 | RayHit | 598 | codegen-only | visibility / ID tests, RayIntersect args, zone index math (/44, /52 + m_nSpheres, *0x68), flags 1/2/4 recursion and return priority equal; `sub ecx,0 / dec` vs cmp forms |
| 1000ad80 | SphereObjectHit | 1225 | codegen-only | all three branches (collision spheres, faces incl. PointInsideTriangleQuad / GetDistance edge path, zone boxes), compares, groupings ((d2²+d1²)+d0²; face-plane sum differs only by a commutative swap), tail recursion equal; original calls GetDistance through an import thunk |
| 1000b250 | ImpulseOnSurface | 407 | known difference (P7 exceptions) | friction limit rounded in two steps in the original; 53-bit only, equal at 24-bit; everything else equal |
| 1000b400 | ImpulseBetween | 542 | known difference (P7 fix 8 / exceptions) | imp[0] uses unrounded j; 53-bit only; calls, order, signs, m_vImpulse store equal |
| 1000b630 | CollidePair | 2232 | known difference (P7 exceptions) | both RelativeTransform copies (R grouping), p1/p2 (A/L), hit points (A/U/TransformPointInline grouping), lerp, normal, radius offsets, m_pObjA/B, loop structure, `t < 1 && t < best` verified; only the 53-bit normal reload remains |
| 1000bf20 | SH3ColManager::TerrainCollide | 2445 / 2442 | codegen-only | read in full: ray walk (step, wrap constants and flags, dist/limit tests), GetHeights argument order, quad setup, plane side grouping, GetDistance / PointInsideTriangleQuad arguments, limit rule, hit point conversion (double 43200000 / 21600000, 0.1f) all equal; WrapLon(iz) is the original's |
| 1000c8b0 | SH3ColManager::RayCollide | 2580 / 2538 | codegen-only (known 53-bit exception, P7) | read in full: rtp setup, source/body skip, sphere path (d2 = (z2+y2)+x2 on both sides, unrounded compare on both), ray path (box margin tests, RayHit, point/dir/from stores), swept path (zone loop, best, q / p0 / p1 / normal / point), terrain and static-object tails, m_pSource = source. P7's "1 ulp in one swept-sphere run, not located" not re-investigated |
| 1000d2a0 | SH3ColManager::Explode | 648 / 640 | codegen-only | read in full: info / explosive selection, radius max, ApplyDamage arguments, area loop conditions and hit record stores, listener and FindExplosive tail equal |
| 1000d5a0 | SH3ColManager::Action | 2298 / 2295 (real end at 0x0af7) | behaviour difference, negligible (A3-COL-06 new, A3-COL-07) | read in full; size / call-count differences come from UpdateCenter (inlined twice in the original, called in ours) and FindExplosive (inlined in the original). Everything else equal: zone sphere transform grouping (ColXformZ), best-hit selection, push-out, lever arms (third component unrounded on both sides), 0.4 restitution, energies, pair bounding test, transform restore, ImpulseBetween arguments, half step, listener calls, flag reset |

### SH3Collisions.act: SH3ZonesCtrl.cpp, SH3ZonesProps.cpp (25)

| address | function | size | verdict | reason |
|---|---|---|---|---|
| 1000e1d0 | InRange | 130 | codegen-only | read fully; same range tests incl. NaN |
| 1000e420 | CZonesCtrlClass::Enable | 12 | codegen-only | 0 byte diffs; static's address only |
| 1000e520 | CZonesCtrl::Message | 124 | codegen-only | read fully; jump table 10000..10004 maps to the same five cases; register choice |
| 1000e5b0 | CZonesCtrl::GetRuntimeClass | 15 | codegen-only | 0 byte diffs; statics' addresses only |
| 1000e650 | CBoxZone::Translate | 59 | codegen-only | fadd operand order (commutative) |
| 1000e850 | CBoxZone::GetCenter | 84 | codegen-only | fadd operand order (commutative) |
| 1000e910 | CBoxZone::Distance2 | 202 | codegen-only | read fully; ours keeps values on the FP stack instead of reloading floats |
| 1000ea20 | CSphereZone::Translate | 33 | codegen-only | fadd operand order |
| 1000eb70 | CSphereZone::Distance2 | 205 | codegen-only | read fully; original computes the length even when closest == 0 (unused); same sums |
| 1000ec50 | CZonesCtrl::GetZoneCount | 17 | codegen-only | register choice |
| 1000efa0 | CZonesMesh::RayIntersect | 758 | codegen-only | 1 byte: `lea edx,[eax+edx+0x1c]` base/index swapped; not re-read beyond the aligned diff |
| 1000f2a0 | CZonesCtrlClass ctor | 1055 | codegen-only | ebx/edi swapped throughout; aligned diff only (property strings not re-read one by one; 0 reloc errors) |
| 1000f770 | CZonesCtrl(list, owner, flag) | 204 | codegen-only | read fully; same list sweep, same `(*list)->next` read before the NULL test (P7: original bug kept) |
| 1000f870 | CZonesCtrl copy ctor | 308 | codegen-only | read fully; same fields, strides 0x2c / 0x34 / 0x68 |
| 1000fa30 | CZonesCtrl::Load | 866 | codegen-only | read fully; same calls, order, report text (boxes then spheres), DamageEffects creation |
| 1000fda0 | UpdateZones | 388 | codegen-only | 2 bytes: compare operands swapped with the inverse jcc |
| 1000ff30 | CZonesCtrl::FindNearest | 443 | behaviour difference (A3-COL-04) | sum order of the box distance; rest is block order (switch) |
| 10010210 | CZonesMesh::RemoveSphere | 130 | codegen-only | push order / register choice (aligned diff) |
| 100102a0 | CZonesMesh::RemoveBox | 128 | codegen-only | push order / register choice (aligned diff) |
| 10010320 | CZonesMesh::BuildCollision | 329 | codegen-only | read the original fully; ours differs in the inlined CSphereZone ctor loop and operator= layout; P7: NULL copy on alloc failure on both sides |
| 100104b0 | CZonesMesh::AddSphere | 362 | codegen-only | read the original fully (same copy, 4 floats centre+radius); ours' inlined ctor/op= loop not compared line by line |
| 10010630 | CZonesMesh::AddBox | 252 | codegen-only | read the original fully; equals the source |
| 10010b80 | CZonesPropsData::SaveConfig | 1109 | codegen-only | read the original fully against the source; all keys / fields equal (P7 fix 3 present) |
| 100114f0 | CZonesProps(n, def) | 192 | codegen-only | read fully; same clamps and defaults (1.5, 10.0, 4 cargo types) |
| 100115c0 | CZonesPropsData ctor | 1991 | behaviour difference (A3-COL-02, A3-COL-03) | "%sForceMultiplyer" argument; log argument; everything else equal |

### SH3Collisions.act: StaticObject.cpp, TerrainCollider.cpp, DamageMessages.cpp (27)

| address | function | size | verdict | reason |
|---|---|---|---|---|
| 10013360 | RayBoxExit | 317 | codegen-only | read fully; index via pointer differences vs scaled index; A3-COL-07 NaN form without effect |
| 100135c0 | CCellGrid::GetRange | 701 | codegen-only | aligned diff: same operands and association, only push / x87 interleaving |
| 10013880 | CCellGrid::RemoveObject | 303 | codegen-only | read fully; x / z loops (z reset per column here), run walk and swap-with-last equal |
| 10013b00 | CStaticObject::Collide | 456 | codegen-only | read fully; candidate cap 48, SphereObjectHit arguments, point transform association equal in the compiled code |
| 10013cd0 | CStaticObject::Collide2 | 626 | codegen-only (known original bug kept) | read fully; v1.3 has the z0-not-reset walk like the original (EOS1_eosB_sh3collisions.md); swap logic, rtp setup, RayHit args equal |
| 10013f60 | CStaticObject::BeforeRender | 959 | codegen-only (skimmed) | debug draw; call / constant / branch skeleton equal; the original inlines Locate (floor + clamps), ours calls it |
| 100143a0 | CCellGrid::CCellGrid | 1155 | codegen-only | read fully; corner transform, width / height, entry chains, overflow log, packing loop equal; P6 "spill set only" |
| 100148b0 | CStaticObject::Action | 234 | codegen-only | read fully; equal |
| 10014b00 | CTerrainCollider ctor | 90 | codegen-only | vptr / member store order |
| 10014b90 | CTerrainCollider copy ctor | 94 | codegen-only | vptr / member store order |
| 10014bf0 | CTerrainCollider::Collide | 1956 | codegen-only + NaN-only difference (A3-COL-07), known 53-bit exception (P6) | read fully on both sides; A3-COL-09, A3-COL-09 unobservable |
| 100153a0 | CTerrainCollider::Action | 448 | codegen-only | read fully; equal (register choice) |
| 10015560 | CTerrainCollider::Message | 278 | codegen-only | one load / fld swap |
| 100157b0 | SweptSphere | 344 | codegen-only, known 53-bit exception (P7) | read fully; groupings and NaN forms equal to the source |
| 10015910 | IsSubmerged | 242 | codegen-only | read fully; equal (top * y1 hoisted in the original) |
| 10015e20 | "GetID<0x4A>" = CColMsgStream::SerializeShort | 4 / 113 | misbind (known, P7) | the address is SerializeShort; its source (SH3ColMessages.h) equals the original read here |
| 10015ea0 | CDamageMessage::Serialize | 241 | codegen-only | read fully; equal |
| 10016010 | SerializeDamagePos | 448 | codegen-only | three inlined int serializers at +0 / +4 / +8, equal pattern |
| 100161e0 | CSaveDamageMessage::Serialize | 1661 | codegen-only | read fully; header ints, zone-state stride 0x68 from +0x38, field order 14 20 5C 54 60 58 1C 18 64 on both sides, 0xD0 room test, flag 0x800, count back-patch equal; no x87 load / store of the raw ints in ours |
| 100169e0 | CDamageObjMessage ctor | 75 | codegen-only | store order |
| 10016b00 | CDamageObjMessage2 ctor | 61 | codegen-only | 0 byte diffs; vtable relocation naming |
| 10016bf0 | TColCreator<CObjectDestroyedMessage>::CreateObject | 32 | codegen-only | 0 byte diffs |
| 10016c30 | CShipBrakeMessage ctor | 72 | codegen-only | store order |
| 10016d30 | TColCreator<CAmmoDamageMessage>::CreateObject | 32 | codegen-only | 0 byte diffs; callee name is a report artefact (P7), size 0x44 equal |
| 10017030 | "CDamageObjMessage2 dtor" | 98 | codegen-only (binding artefact, not resolved in detail) | 0 byte diffs; the original's body at this address sets other vtables (0x1001c63c / 0x1001c5d0, base 0x1001c2bc) than the name suggests: the five identical-shaped message dtors are bound by shape, not by vtable |
| 10017190 | "CAmmoDamageMessage dtor" | 98 | codegen-only (binding artefact) | as above |
| 10017200 | ??_E CObjectDestroyedMessage thunk | 8 | codegen-only | 0 byte diffs; jump target naming |

### SH3Controllers.act (37)

| address | function | size | verdict | reason |
|---|---|---|---|---|
| 10001680 | BirdCtrl::UpdateFlock | 2469 | codegen-only (known fitted rounding points) | all 40 diff hunks read: slot / register choice, commuted factors, `1.0/x` as fdiv vs fdivr, reciprocal kept in a double slot vs on the x87 stack (exact at 53/24-bit); unit push and sea push read instruction by instruction against the source (rounding points as the original). The rest (cohesion / wrap code, ~630 equal normalised lines) not re-derived beyond the diff |
| 10002020 | BirdCtrl::FindBirdGroup | 228 | codegen-only | full read: `abs(d) <= 1` (cmp 1; jg) vs `abs(d) < 2` (cmp 2; jge), the same for ints; one lea vs displacement |
| 10002960 | BirdCtrl::Action | 2235 | codegen-only | all diff hunks read: block order of the clone-null arm and of the mode-0/1/2 goal copies, `lost` flag in dl vs a stack byte (same truth table, incl. u == NULL), bird step (x step unrounded, y / z float32) as the original. Equal normalised lines (490 of 565) not re-derived |
| 10003810 | BumpMap::BumpMap(list, id) | 97 | codegen-only | full read: same 13 stores with the same values, store order only |
| 10003930 | BumpMap::Action | 1194 | codegen-only (known fitted) | original's tangent maths re-derived in full from the asm (normal * -1, edge p1-p0, VectorialProduct(m1, m2, m0), t = -(M p0) with the original's summation order, u1/u2 unrounded, v1/v2 float32, t0 = -(u1 d2 - u2 d1), t1 = v2 d1 - v1 d2, inverse arm incl. -0, byte packing) and matches the source; tail (draw list, materials, angle conversion) differs by push order only |
| 10003e00 | BumpMap::BeforeRender | 1198 | codegen-only | all diff hunks read: scale factors reloaded from memory vs kept on the x87 stack (float32 values either way), light loop (first class-0xE light kept, last class-0xD light) identical, stores reordered. Vertex-constant block checked by hunk, not re-derived term by term |
| 100045c0 | Caustics::Action | 416 | codegen-only | full side-by-side read: same wrap loop (>= 32), same frame / 8, % 8 arithmetic, same stores (frame stored in both arms), dot product in the same order; original reloads `target` after GetColumn, ours keeps it in edi |
| 10005090 | ClipPlane::BeforeRender | 154 | codegen-only | full read: one product commuted |
| 10005ba0 | CDial::SetAngle | 325 | codegen-only | full read, instruction for instruction: `drag` kept in bl vs reloaded from the stack, flags in ecx vs ebx; same constants (pi, 2 pi), same compares (fabs(d) > pi, d < 0, angle < m_wrap, min / max clamp order), same cmd arm |
| 10006360 | EffectChoices::Action | 328 | codegen-only | full read: summation term order of the first addition only (exact) |
| 10006ee0 | EnvData::EnvData(list, id) | 318 | codegen-only | full read: the same 43 stores with the same constants, store order only |
| 10007160 | Environment::BeforeRender | 155 | codegen-only | full read: one register (eax vs ecx) |
| 10007a60 | Flag::Action | 862 | codegen-only | all diff hunks read: the three wind-delta products (`k*dx`, `k*dy`, `k*dz`) computed with a different x87 stack shuffle, same operands and float32 stores; everything else identical after normalisation (249 of 259 lines) |
| 10008290 | Focusable3DObj copy ctor | 149 | codegen-only | full read: two instructions swapped before the rep movsd |
| 1000a470 | Label::FindLabel | 559 | codegen-only | 6 byte diffs: one store / load pair scheduled in another order (sim 0.989); read from the aligned diff only |
| 1000ab80 | Lod::Action | 272 | codegen-only | one store scheduled after `add eax,0x70` instead of before; read from the aligned diff only |
| 1000ac90 | Lod::BeforeRender | 867 | codegen-only | read in full: frame 0x80 vs 0x88, same distance test, same 8-corner projection (incl. the (sic) y-extent-vs-x test), same sqrt association, same impostor render call sequence and DrawBitmap arguments |
| 1000b2e0 | MeshAnimation::ComputeNormals | 402 | codegen-only | read in full: same edges, cross product arguments, plane d association, three normal accumulations |
| 1000b480 | MeshAnimation::Action | 498 | codegen-only | register choice (eax/ecx) for the EngAlloc sizes and store scheduling; read from the aligned diff only |
| 1000bb20 | MoveCannon::Action | 712 | codegen-only | read in full: gun search loop, bearing, row-sum matrix product, asin clamp with the NaN arm, sign / step logic, look-at-horizon arm all equal |
| 1000be10 | MoveCannon::Message | 531 | codegen-only | read in full: all six message cases, both clamps (traverse +-pi/2, range min/max macro) incl. NaN arms, return values equal |
| 1000c320 | CRadarView::DrawBackground | 337 | codegen-only | read in full: the four DrawBitmap calls have the same 13 arguments each |
| 1000c590 | CRadarView::DrawScale | 616 | codegen-only | label-overlap test compiled as `fh-2 < d*h` (orig) vs `d*h > fh-2` (ours): same truth table incl. unordered; rest identical |
| 1000cc40 | CRadarView copy ctor | 205 | codegen-only | register choice in the memcpy expansion |
| 1000cd70 | CRadarView::Update | 291 | codegen-only | read in full: same contact test, noise formula (Random32 unsigned -> double * 2^-32), loop bounds, m_nContacts reset; float(int) temporaries as P5 documents |
| 1000d010 | CRadarView::Init | 621 | codegen-only | `steps < 1` arm order inverted (jle vs jge), same effect; rest byte-equal |
| 1000d4e0 | RayTracedHalo::BeforeRender | 816 | codegen-only | x[] and y[] temporaries swap stack slots consistently; stores into world / local matrices equal; tail (ray trace part) differs only in store scheduling, read from the aligned diff only |
| 1000dd40 | SearchLightEffect::Action | 1974 | codegen-only | read in full: init (attenuation texels, AddTexture / SetTexEnvFunction arguments, corner rays, colour scale, halo and cone light creation) and the per-frame 4-ray ground intersection equal |
| 1000e510 | SearchLightEffect::AfterRender | 1132 | codegen-only (known FITTED, P5) | read in full: halo factor, fast-inverse range trick, DrawBitmap arguments, texgen matrix rows (notes 2, 3), fog save / restore equal |
| 1000ecc0 | SelfColor::Action | 218 | codegen-only | register choice; `&s_pVariables[m_nVariable]` operands loaded in the other order |
| 1000eec0 | SelfColor scalar deleting dtor | 63 | codegen-only | `push eax` scheduled before the vtable store |
| 1000f660 | CSensorData::Rotate | 143 | codegen-only | the original duplicates the WrapAngle tail per direction, ours merges it (cross jump); same arguments (step / -step) and stores |
| 1000ff50 | CSensorData copy ctor | 378 | codegen-only | 10 byte diffs: register choice in two memcpy expansions |
| 10012880 | WatchMan::Turn | 291 | codegen-only | read in full: target-passed test, both speed arms, SetRotation / TransformPoint / MatrixProduct arguments equal |
| 10012a20 | WatchMan::Action | 599 | codegen-only | read in full: idle arm, first-run setup (deg->rad, ancestor walk with the row-sum transform), rest angle wrap, IniAngle clamp, sweep reversal equal incl. NaN arms |
| 100132d0 | WaterReflection::Action | 175 | codegen-only | read in full: scale, clip texture creation arguments, frustum-test parent walk equal |
| 10013540 | WaterReflection::BeforeRender | 591 | codegen-only | read in full: size estimate, visibility / fade thresholds (0.05, see note 1), clip plane, texgen and material loop equal |

### SimData.dll (20)

| address | function | size | verdict | reason |
|---|---|---|---|---|
| 10003770 | CObjDestroyClass ctor | 73 | codegen-only | aligned diff: four zero stores in another order |
| 10003950 | CObjReach ctor | 67 | codegen-only | aligned diff: vtable store and `m_n18 = 1` swapped |
| 10003b00 | CObjTonnage ctor | 77 | codegen-only | aligned diff: vtable store and `m_n18 = 2` swapped |
| 10004360 | CWaypointList::Load | 303 | codegen-only | aligned diff: one `add esi,4` / store pair scheduled in another order; strings verified by sh3match (0 reloc errors) |
| 10004b50 | CEvent ??_E | 208 | codegen-only | 0 byte diffs; the original's extent includes the adjustor thunk (P3) |
| 10008280 | CMission::FilterMissionByDates | 310 | codegen-only | aligned diff: eax / ecx / edx roles in the FilterByDate argument loads |
| 100083c0 | CMission::UpdateUnitsConfiguration | 649 | codegen-only | read fully: ours pushes the two out pointers before `__ftol2`, the original after; constants 2^32, 2^-32, 259200.0 and the 19380101 clamp equal; two stack slots swapped |
| 1000a1b0 | CMission::AddUnitsToGroupFromRandomEntry | 1114 | codegen-only | read fully: spawn-chance loop, roster lookup and both -1 returns, shuffle (`Random32() % (k+1)`, unsigned), index pick (signed `idiv`), erase, CUnit ctor argument order, 300..306 / category tests, height 500 / speed 90, list1 / list2 choice all equal; ebp / esi roles and a 4-byte frame shift |
| 1000ac90 | CMission::SaveDestroyedNames | 244 | codegen-only | aligned diff: `mov ebx,1` scheduled after the branch |
| 1000b000 | CMission::SaveLayer | 2256 | codegen-only | header read fully: every key -> field offset -> vtable slot in the same order (Title +0xc ... Briefing +0x4c, WindSpeed through the float setter); the five switch arms are laid out in another order, each with the same lists, formats, type-ID tests, IsOrdnanceType 400..408 and tails (cases 1 and 3 skip SaveDestroyedNames) |
| 1000e350 | ComparePlatforms | 458 | codegen-only | read fully: category / type / name chain and strcmp operand order equal; the rank tables sit at another address, contents read from the image and equal to the source's six arrays; IsOrdnanceType called at its second out-of-line copy |
| 10010980 | CRandomUnitGroup copy ctor | 954 | codegen-only | aligned diff: three reloads in another order |
| 10010d40 | CRandomUnitGroup::Load | 998 | codegen-only | aligned diff: three reloads in another order; key strings verified by sh3match (0 reloc errors) |
| 10013610 | CompareRosters | 458 | codegen-only | same shape as ComparePlatforms (its own copy of the rank tables, contents equal) |
| 10014350 | CSimData ctor | 308 | codegen-only | aligned diff: the 0 argument pushed before instead of after five zero stores |
| 100158a0 | TVector<CEquipment*>::operator= | 100 | codegen-only | aligned diff: push / mov order, edx vs eax for the byte count |
| 10015bf0 | CCountry::operator= (report name ??_ECMissObjID) | 187 | codegen-only | misbinding in the report; our compiler-generated member compared: 158 of 187 bytes equal, the EngAlloc argument setup scheduled differently |
| 100162a0 | CMission::operator= (report name ??_ECUnitNamesList) | 1356 | codegen-only | misbinding in the report; our member compared: 1063 of 1356 bytes equal, every difference is the same vector-copy scheduling pattern |
| 10016b50 | CCountry copy ctor (report name ??_ECTrigTonnage) | 189 | codegen-only | misbinding in the report; our member compared: same stores and loop, scheduling shifted by 2 bytes |
| 100188e0 | CUnitGroup::ComputeCenterPoint | 480 | codegen-only | read fully: unrolled sum loop, divisions by the count, NormalizeCoords, 0.001 start radius, `(dy*dy + dz*dz) + dx*dx` equal; stack slots shifted |

