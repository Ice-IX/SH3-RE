# Audit 2: fixes of the simulation findings (A2-SIM)

Directories SH3Sim, SH3Controllers, SH3Collisions, EnvSim, SimData, Sim, Sensors. Not built nor tested here
(the session builds and tests afterwards). Paths are relative to `src/silenthunter_root/silenthunter3/src/`.
Every category A change is gated by `[Stability] Enabled`. With Enabled=0 the original expression runs.

## A2-SIM-01 (COL-08 incomplete): fixed (category A)

**Part 1: no zone properties.** `SH3Collisions/ColisionableObject.cpp:962`, right after the `nozone:` label of
`ApplyDamage`: `STAB_DO(if (!props) hit->m_pZone = 0)`. Without zone properties `m_pZoneType` is 0. With the zone
cleared, the hit counts as zoneless:
- `GetArmor` (`:1004`) is not called: `GetDamage(0, m_fArmor, 1)` runs instead.
- `HitDamage`'s direct-hit branch (`:793`, `m_pZoneType->m_fDamageFactor` and `GetType()->m_nValue`) is skipped.
- The shooter branch and `CreateDamage` do not see a zone.

The splash path (`ZoneDamage`) was already guarded by COL-08. The original faulted at this point, so nothing
that worked in v1.3 changes.

**Part 2: type -1 zones.**
- `SH3Collisions/SH3ZonesProps.cpp:191-200`: a new `void *StabNoZoneType()` returns a static,
  default-constructed `CZoneType`, i.e. Zones.cfg's defaults: armour -1, multiplier 1, flotability 0,
  damage factor 0.01, hit points 100, cargo 0, father -1 and an empty effect vector.
- A macro, `STAB_ZONETYPE(types, type)` (`ColisionableObject.cpp:61-64`, `DamageEffects.cpp:65-68`). With the
  fixes on, a type < 0 gives that record. Otherwise, and always with Enabled=0, it gives the original
  `&types[type]`.

The macro is used at every site that sim.md lists:
- `ColisionableObject.cpp:192`, `:195` (CheckZone), `:623` (ZoneDamage), `:957`, `:960` (ApplyDamage's
  `m_pZoneType`).
- `DamageEffects.cpp:342` (the cargo explosion), `:770` (DamageEffects::Action, every frame), `:1041`
  (GetTimeToSink), `:1064` (CZoneState::GetType, which also covers HitDamage's `GetType()->m_nValue` and
  every other `GetType()` user), `:1074` (GetFlood), `:1196` (the flotation update).

`DamageEffects.cpp:1147` (LinkTo) needed no change: it already returns when `type < 0` before the index.
LinkZones (`:1231`) was already fixed by COL-08.

**Behaviour note:** v1.3 read the heap in front of the `new CZoneType[n]` block (array cookie, heap header,
the previous allocation), so what it got depended on the allocator. The fix replaces that with the defaults.
For a stock ship with a type -1 zone, the zone now behaves as a default zone type: no flotation, no effects,
the object's armour.

The new static adds 0x44 bytes plus a guard flag to SH3Collisions' .bss. If `check_dll.py` objects to the size
of the data section, that is the reason.

## A2-SIM-02 (COL-17): fixed (category A)

`SH3Collisions/SH3ColManager.cpp:1135-1144`: a new `StabColStep(n, saved)`. It returns `n->next` when the
saved successor has been unlinked (`!saved->pprev`) and the current node is still linked. Otherwise it returns
the saved successor, which is today's case for "the current ship broke".

It is used in the step of both outer loops, the grounding loop (`:1162`) and the pair loop (`:1237`):
`n = STAB_SEL(StabColStep(n, stabNext), n->next)`. Because the check is in the step expression, it also applies
after the `continue`s in the bodies.

The inner pair loop (`stabNextM`) is unchanged: its listener can only break `a` or `b`, and `a` is already
handled by `if (!n->pprev) break`.

## A2-SIM-03 (SIM-106): fixed (category A, inside the existing SIM-106 STAB_DO)

`SH3Sim/SubTorpedoSys.cpp:1184` (the banks) and `:1209` (the pairs): the count loops are now
`for (int x = 0; x < n && !s->error; x++)`. When a read fails, the loop ends instead of spinning up to 2^31
times. `m_n0` is still clamped to `min(n, m_n0)` as before.

## A2-SIM-06 (COL-60): fixed (category A, under Enabled)

`SH3Controllers/SensorData.cpp:211`: the `FixSensorStationCount=0` branch of the copy constructor is now
`else if (!StabOn() || (unsigned)m_nSensorType < 6) g_nSensors[m_nSensorType]++;`. The copy of a run sensor
holds the mask (8, 16 or 32), which no longer writes past the 6 counters. In-bounds values count exactly as in
the original. The B switch is unchanged.

## A2-SIM-05 (comment wrong, code dead): fixed (no behaviour change)

`EnvSim/CPEnvSim.cpp:73-81`: the two `o->size > offsetof(CPPluginOptions, ...)` tests were always true, so they
are removed. The comment no longer promises an older-exe case. It now says:
- `CPFindInterface` only keeps an options block of at least `sizeof(CPPluginOptions)`.
- An exe with a smaller (0x40) block gets no interface, and every feature stays off.

The resulting values are the same as before.

## Not mine / no change

A2-SIM-04 (not a bug) and A2-SIM-07 (documented, no change) were left as they are.

## Follow-up (2026-11-27, reviewing session)

A2-SIM-01 part 2 was first held back (the constructor defaults gave untyped zones a damage factor of 0.01), then redone after tracing the 11 sites: StabNoZoneType sets m_fDamageFactor = 0, and CZonesCtrl::Load removes type -1 zones from loaded data anyway (README.md, "Zone type -1").
