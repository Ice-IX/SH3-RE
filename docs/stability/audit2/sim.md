# Audit 2: simulation plugins (SH3Sim, SH3Controllers, SH3Collisions, EnvSim, SimData, Sim, Sensors)

Scope: `git diff v1.3 HEAD` in the seven directories (106 files, about 1170 inserted lines), read with the
surrounding code. Read-only; nothing was built or run. Line numbers are those of HEAD (7934581).

Result in one line: no crash-class regression and no `Enabled=0` difference found; seven findings, all low
(two incomplete fixes, one fix that trades a crash for a multi-second stall, four nits / notes).

## Findings (most severe first)

### A2-SIM-01: COL-08 is incomplete: a hit on a zoned ship still faults without zone properties, and type -1 zones still index `m_pTypes[-1]`

- **Severity:** crash (only in the fix's own precondition: no zone properties) / corruption-class read (type -1)
- **Fix id:** COL-08
- **Where:** `SH3Collisions/ColisionableObject.cpp:999-1000` (and `:789`), `:187`, `:190`, `:618`, `:952`, `:955`;
  `SH3Collisions/DamageEffects.cpp:337`, `:765`, `:1036`, `:1059`, `:1069`, `:1142`, `:1191`
- **What is wrong (part 1, null):** `ApplyDamage` sets `hit->m_pZoneType = props ? ... : 0` (`:927`, `:952`,
  `:955`) and then calls `GetArmor((int)zone->m_pZone, (int)hit->m_pZoneType)` at `:999`.
  `CArmorInfo::GetArmor` (`:194-201`) reads `type->m_fArmor` whenever `zone->m_fArmor < 0`, and -1 is the
  zone's default (`SH3ZonesCtrl.h:41`). `HitDamage` then reads
  `((CZoneTypeV *)hit->m_pZoneType)->m_fDamageFactor` at `:789`. The COL-08 guards cover `CheckZone`,
  `ZoneDamage`, the shooter branch of `ApplyDamage`, `UpdateZones` and `OnCollision`, but not this path.
- **Trigger (part 1):** `m_pZonesProps` is null (missing Zones.cfg / empty `[Zones List]`, the case COL-08
  was written for), a shell or torpedo hits a ship that has a zones controller -> `hit->m_pZone` is found
  in the mesh loop (`:936-950`) -> `GetArmor(zone, 0)` -> null read. The mission now loads (the fix removed
  the load-time fault) and faults at the first hit instead.
- **What is wrong (part 2, type -1):** the new pre-check in `UpdateZones` (`SH3ZonesCtrl.cpp:697`) lets
  type -1 through on purpose, and -1 is the constructor default of every `CZone`. Only `LinkZones`
  (`DamageEffects.cpp:1223`) got the `m_nType >= 0` test. The eleven sites listed above still form
  `&m_pTypes[-1]` and read fields of it; `DamageEffects::Action` (`:765`) does so every frame for each such
  zone. What is read is the heap in front of the `new CZoneType[n]` block (the array cookie, the block
  header and whatever was allocated before it), so the result depends on the allocator, not on the data.
- **Trigger (part 2):** a ship with a zone left at type -1 (STABILITY_FIXES COL-08 notes call this
  "stock-reachable") is loaded and updated or hit.
- **Confidence:** code paths confirmed by reading. Whether stock `.zon` data has type -1 zones on hittable
  parts was not checked.

### A2-SIM-02: COL-17: the saved-next iteration ends the pass early when a listener unlinks the *next* ship

- **Severity:** wrong behaviour (one frame, low)
- **Fix id:** COL-17
- **Where:** `SH3Collisions/SH3ColManager.cpp:1151`, `:1226`, `:1231`
- **What is wrong:** each loop saves `stabNext = n->next` before the body and continues with it. That
  covers "the current ship breaks". It does not cover "the ship that `stabNext` points at breaks":
  `Break` calls `m_Node.Remove()`, which sets that node's `next` and `pprev` to 0
  (`Kernel/Runtime.cpp:47-55`). The loop then steps onto the unlinked (still alive, removal is deferred)
  ship, processes it as ship `a`, saves its `next` (0) and ends.
- **Trigger:** pair loop: ship `a` collides with its list successor `b`, and
  `SH3CollisionEffects::OnCollision` -> `HitDamage` -> `AddBreak` -> `Break` breaks `b`. Grounding loop:
  an exploding object's `OnImpact` -> `Explode` breaks the successor of the grounded ship.
- **Effect:** every ship after `b` in the list gets no grounding / pair test in that frame. For this case
  the original was better: its inner loop stopped, but the outer loop went on from `a->next`.
- **No use-after-free:** `Break` only runs with `m_bBreakable` set, so the removal is deferred.
- **Suggested shape:** `n = n->pprev ? n->next : stabNext`, and re-take the successor after the listener
  calls when it is no longer linked.
- **Confidence:** confirmed by reading.

### A2-SIM-03: SIM-106: the fixed torpedo-room reader loops over a stream-supplied count without a stream-error test

- **Severity:** hang (seconds, corrupt stream only)
- **Fix id:** SIM-106
- **Where:** `SH3Sim/SubTorpedoSys.cpp:1184` (banks), `:1210` (reserves)
- **What is wrong:** `int n = 0; SimSerIntI(s, &n); for (int x = 0; x < n; x++) { SimSerIntI(s, &i); ... }`.
  `n` comes from the save / net stream and is only compared with the allocated count for the stores, not
  for the loop. With the stream in error `SimSerIntI` does nothing, so the loop still runs `n` times.
- **Trigger:** a truncated or corrupt in-mission save or state message with a count like 0x7FFFFFFF in a
  bank or reserve record -> up to 2^31 empty iterations, four times (2 banks, 2 reserves): a freeze of
  several seconds, then loading goes on with garbage. The original overran `k->m_p4` and crashed.
- **Suggested shape:** `x < n && !s->error`.
- **Confidence:** loop confirmed by reading; the duration is an estimate.

### A2-SIM-04: SIM-105: after a bad ammunition block the reader leaves the stream inside the block list

- **Severity:** nit
- **Fix id:** SIM-105
- **Where:** `SH3Sim/SimNet.cpp:489`
- **What is wrong:** `if (s->error || size < 8 || size > len - pos) break;` leaves the `do` loop with
  `s->pos` just behind the two ints it read. The normal exit sets `s->pos = pos` (>= `len`). Whatever the
  caller reads next from the same stream starts at the wrong offset.
- **Trigger:** a save / state message whose flying-ammunition list has a zero or oversized block size.
- **Suggested shape:** `s->pos = len` before the `break` (when `s->error` is clear).
- **Confidence:** the missing position update is confirmed; whether the caller reads on from `s->pos` was
  not traced (plausible).

### A2-SIM-05: COL-29: the per-field size tests can never fail; an older options block turns the whole interface off

- **Severity:** nit (cross-module: CommunityPatches/CPInterface.h)
- **Fix id:** COL-29 (both parts)
- **Where:** `EnvSim/CPEnvSim.cpp:76-80`; `CommunityPatches/CPInterface.h` `CPFindInterface`
- **What is wrong:** `CPEnvSimInit` tests `o->size > offsetof(CPPluginOptions, fixFoggyStormsMonthWrap)`
  and `... fixFoggyStormsRainTime` so that "an older exe's smaller options block has no such field (off)".
  But `CPFindInterface` only returns an interface when
  `cp->options->size >= sizeof(CPPluginOptions)` (0x44 since today), so `o` is never a smaller block.
  The comment in CPInterface.h ("the block grows to 0x44: an older exe's 0x40 block has no such field,
  off") describes behaviour that does not exist: with a 0x40-block exe every community-patch feature of
  every plugin is off, not only the new field.
- **Trigger:** our EnvSim.act (or any of the six plugins) beside a sh3.exe built before the 0x44 change.
  Not reachable with a full build of this branch.
- **Confidence:** confirmed by reading.

### A2-SIM-06: COL-60: with the switch off the out-of-bounds counter write has no category A bound

- **Severity:** corruption (switch off only; no stock path established)
- **Fix id:** COL-60 (`FixSensorStationCount`)
- **Where:** `SH3Controllers/SensorData.cpp:212` (`else g_nSensors[m_nSensorType]++;`)
- **What is wrong:** the copy constructor indexes `g_nSensors[6]` with the copied type, which is the mask
  `1 << type` (up to 32) once the source has run (`:251`). The B fix replaces the whole counting, but with
  `FixSensorStationCount=0` and `Enabled=1` the original line runs unbounded. Since the free link the
  ints behind `g_nSensors` are not the original's neighbours.
- **Trigger:** `FixSensorStationCount=0`, a `CSensorData` that already ran its first Action is cloned
  (sensor type >= 3) -> `g_nSensors[8]`, `[16]` or `[32]` is incremented. No stock path that clones a run
  sensor was found (broken ships use pre-made halves), so this is latent.
- **Confidence:** code confirmed by reading; trigger plausible only.

### A2-SIM-07: category B switches that change simulation results are per-machine settings

- **Severity:** wrong behaviour (multiplayer with different ini files; design note, cross-module)
- **Fix ids:** GC-06 `FixSunDeclination` (sun altitude -> light -> visual detection), MP-25
  `FixSensorDivisions`, MP-26 `FixSensorArcWrap`, SIM-14 `FixSinglePointBuoyancy`, SIM-112
  `FixMagneticPistolAxis`, SIM-08 `FixAswWaitAndListen`, SIM-07 `FixStarShellFlareCheck`, and `Enabled`
  itself (COL-62's `WrapAngle` reduction and COL-11's FLT_MAX rates give different floats in edge cases)
- **Where:** `EnvSim/SEnvMgr.cpp:1089`, `Sensors/Sensors.cpp:567-584`, `:644`, `:669`,
  `SH3Sim/Hydro.cpp:264`, `SH3Sim/Torpedo.cpp:617`, `SH3Sim/AIShip.cpp:968`, `SH3Sim/AIFight.cpp:880`
- **What is wrong:** each machine reads the switches from its own communitypatches.ini; nothing sends them
  to the other players or checks that they agree. Each machine computes the sun and the detection of the
  units it simulates from its own setting.
- **Trigger:** two players, one with `FixSunDeclination=0` (or `Enabled=0`), the other with the defaults
  -> up to 0.65 degrees difference in sun altitude around dawn / dusk, so different light levels and
  different detection results per machine.
- **Confidence:** plausible. The per-machine read is confirmed; which machine decides each result in a
  session was not traced.

## Checked, no issue

General checks over the whole scope:

- **Alignment / layout (today's crash class):** no SSE, `movaps`, `__declspec(align)` or inline-asm table
  use in the seven directories (the only `__asm` is a `fistp` in CPEnvSim.cpp and the SimData placeholder
  stubs). No new code reads across a global boundary.
- **Static initialisation:** every `STAB_SWITCH` and `StabOn()` is lazy. The only static initialiser that
  calls the exe is the existing `CPEnvSimInit` (now also `StabOn()`); the exe's `StabOn` is a lazy ini
  read behind a constant-initialised flag, so it is safe from a plugin's DllMain.
- **Layout changes:** new members are appended (CShipDamageState, GenSpeedControl, FollowParent, WatchMan,
  CUnitMark, SearchLightEffect, WaterReflection, CSensorData, CPEnvSimGate); none of these classes has a
  derived class, and the exe's fixed-offset view of CSensorData only uses the original offsets. Every
  new member is set in both constructors where it is read. `CHitListeners` and `CShipDamageState` gained
  destructors / overrides only in existing vtable slots.
- **`Enabled=0`:** every `STAB_ORIG` / `STAB_SEL` / `if (StabOn())` keeps the v1.3 statement; the ungated
  additions (member bookkeeping, counters, the EnvSim copy constructors' `if (!StabOn()) return;`) are
  inert. No STAB macro sits behind an unbraced `if` / `else` (scanned).
- **Hot paths:** only cached switch reads and compares were added per frame; allocations are at set-up
  (`ColTrackHitListeners`, `AcquireSpotMaterial`, the WaterReflection save table on growth) or per hit
  (`CHitListeners::OnHit` copy). No logging or file I/O per frame.

Fix ids reviewed without a finding:

- **SH3Sim / Sim:** SIM-01, SIM-02, SIM-03, SIM-04, SIM-05, SIM-07 (B), SIM-08 (B), SIM-09, SIM-10,
  SIM-11, SIM-12, SIM-13, SIM-14 (B), SIM-16, SIM-101 (B; sender, wire and receiver compared), SIM-102,
  SIM-104, SIM-107, SIM-108, SIM-109, SIM-110, SIM-112 (B), SIM-113 (B), SIM-114, SIM-115, SIM-116,
  SIM-117
- **Sensors (sh3.exe):** MP-23, MP-24, MP-25 (B), MP-26 (B; `IsAngleOutside` is the plain range test, so
  the fix is identical for from <= to)
- **SimData:** MIS-02, MIS-03, MIS-04, MIS-06, MIS-07, MIS-08, MIS-09, MIS-12, MIS-16, MIS-24, MIS-25,
  MIS-29, MIS-30 (`HashName` is case-sensitive, so the added `strcmp` is consistent)
- **SH3Collisions:** COL-01, COL-02, COL-03, COL-04, COL-05, COL-06, COL-07, COL-09, COL-10, COL-11,
  COL-12, COL-13 (B, default 0), COL-14, COL-15, COL-16, COL-18, COL-19, COL-20, COL-21, COL-22,
  COL-23 (B, default 0)
- **EnvSim:** COL-25, COL-26, COL-27, COL-28, COL-30, GC-02 (B; every class of the 0xB056FA34 family has
  `m_GlobalWind` at +0x70), GC-04 (B), GC-05, GC-06 (B), GC-07, GC-08 (`m_fTime` is seconds of the day,
  so `m_fTime + 1.0f` always moves), GC-09, GC-10, GC-11, GC-12 (member coverage of the five new copy
  constructors compared with the headers)
- **SH3Controllers:** COL-50, COL-51, COL-52, COL-53, COL-60 (B, switch on), COL-61, COL-62, COL-63,
  COL-64, COL-65, COL-73, COL-75 (A part and B), COL-76, COL-77, COL-78, COL-79, COL-81, COL-82, COL-85
  (B), COL-86 (B), COL-87 (fixed path compared with the original loop), COL-88, COL-89 (B, default 0),
  COL-90, COL-92, COL-93 (B), COL-95 (B), COL-99, GC-03, GC-13

Not verified (needs data, not code):

- COL-74 (Caustics): the fix rejects an image smaller than 512x256; `data/misc/caustics.tga` is not in the
  repository tree, so its size was not checked against the new test.
- COL-90 (FadeObject): `Time = 0` now ends the fade at once instead of never; whether any stock effect
  uses `Time = 0` was not checked.
