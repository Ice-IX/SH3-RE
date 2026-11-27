# Second audit (phase 1): the stage-2 diff v1.3..HEAD

2026-11-27, four read-only audits of the stage-2 changes (sources at 7934581), one per module group. The detailed
findings, with file:line, trigger and the "checked, no issue" lists, are in:

| File | Scope | Findings |
|---|---|---|
| [sh3exe.md](sh3exe.md) | SH3/, Menu/, game/, sh3commands/, menubase/, Mission/, MissionEngine/ | 20 |
| [sim.md](sim.md) | SH3Sim, SH3Controllers, SH3Collisions, EnvSim, SimData, Sim, Sensors | 7 |
| [multiplayer_saves.md](multiplayer_saves.md) | Multiplayer (+ GameService), MessageNet, FileManager, the save path | 14 |
| [cp_kernel_rest.md](cp_kernel_rest.md) | CommunityPatches, Stability, Kernel, camera, sound, StateMachine(Ctl), the small plugins | 18 |
| [b_fixes.md](b_fixes.md) | the 46 category B fixes the four reports did not name (one row per fix) | 7 |
| [verification.md](verification.md) | an independent re-read of every finding not verified below | 52 items |

"Verified" below = re-read in the code by the reviewing session after the audit; the others are as the auditors
reported them (some of sh3exe.md's came from delegated readers and are marked so there). Nothing is fixed yet.

## Verified

| Id | Severity | What |
|---|---|---|
| A2-EXE-01 | Enabled=0 differs | PagePatrolHist.cpp:262: the `STAB_ORIG(sprintf(...))` is inside the `//` comment of the STAB_DO line; with Enabled=0 the patrol list shows uninitialised bytes |
| A2-EXE-02 | corruption (H.sie data) | gameinfo.cpp:4734 LoadCrewConfig clamps Grad of every record to 0..8, also record 1 (H.sie's bduLastTonnage); LoadCrewFile exempts it, LoadCrewConfig (called at every barracks close) does not. The clamp is verified; the call path is plausible |
| A2-CPK-01 | crash | KRN-01 incomplete: ResetDevice and sTexture::Release release a render target's depthSurf without zeroing it; a reset after a failed one releases it again |
| A2-CPK-02 | crash | KRN-07 incomplete: a failed render-target CreateTexture leaves renderTarget = true with tex = 0; Update / UpdateMipMap dereference NULL |
| A2-MP-01 | corruption (worse than the original) | MP-04: StabCommitSaveSet replaces the four files one by one, continues after a failure and never rolls back: a locked old .sav gives a mixed set (the original failed the save before touching anything) |
| A2-EXE-04 | crash (mod data) | PageFinal.cpp:404/409 SH3A-05: strlen(o->m_name) without a NULL guard (the original printed "(null)") |
| A2-EXE-05 | corruption (rare) | gameinfo.cpp:4678 GW-GetSavedFilesPerPatrol: names up to 47 characters pass the filter but are first copied whole into a 32-byte slot; at the 100th entry the copy runs past the array |
| A2-SIM-01 | crash (missing Zones.cfg only) | COL-08 incomplete: m_pZoneType = 0 without zone properties, but ApplyDamage's GetArmor and HitDamage still read it |
| A2-MP-03 | wrong behaviour (switch off by default) | MP-20: an unreliable large message is dropped by GameService's 0x400-byte UDP buffers (GameServer.cpp:1193, GameClient.cpp:903/1022); send large messages reliable |

## Reported, not yet verified (the most relevant)

| Id | Severity | What |
|---|---|---|
| A2-MP-02 | corruption | a short write of the .isf (disk full) is committed as a good save (unchecked writes/close) |
| A2-EXE-06 | data loss | StabCleanSaveLeftovers deletes/renames any `*.<save ext>.bak` / `.tmp` in a save folder, also a player's own backups |
| A2-MP-05 | save/replay determinism | MP-16: ignoring a double ReleaseID changes later object ids vs the original; contradicts SAVE_COMPAT_REVIEW.md |
| A2-EXE-03 / A2-SIM-07 | determinism / multiplayer | default-on B switches that change simulation results (MIS-28's random sequence, FixSunDeclination, ...) are per machine and not synced; saves from other builds replay differently |
| A2-MP-04 | wrong behaviour | MP-13: a held follow-up message is in neither file of the save being written |
| A2-MP-07 | incomplete fix | MP-05: two of its four causes still stop the recording |
| A2-CPK-03 | crash (moved) | MIS-47: a NULL class after ~CStateMachineClass is called without a test in SMActionInst::PlayAnim |
| A2-CPK-04 | crash (mod data) | KRN-05: sGeometry::Load does not bound numTexCoords |
| A2-CPK-05 | wrong behaviour | GE-06: a sound controller created without a device never retries; sounds stay silent after the device appears |
| A2-CPK-08 / -09 | Enabled=0 differs | COL-96's ExtAnimLink and four CommunityPatches changes are not gated |
| A2-SIM-02 | wrong behaviour | COL-17: when the next ship in the list breaks, later ships miss that frame's collision tests |
| A2-SIM-03 | hang (corrupt save) | SIM-106: a corrupt count gives a freeze of seconds instead of the crash |
| A2-EXE-09 | perf | PageBarracks.cpp:11489: an allocation per frame (StabFmtCut with 'f' always exceeds the bound) |
| A2-MP-12 | stage 3 | StabCloseAndReplace reads FILE::_flag (not in the VS2022 CRT) |

Cross-report: the per-field `o->size > offsetof(...)` checks on CPPluginOptions can never fail, since
CPFindInterface rejects any options block smaller than the current one; the CPInterface.h comment overstates the
compatibility with an older exe (all modules ship together, so no effect).

No finding of today's alignment class beyond the fixed SeaFFT tables; the GwxCompat removal was found clean.

## Status after the verification (2026-11-27)

[verification.md](verification.md) re-read the 50 unverified findings, A2-EXE-02's call path and the cross-report
claim: 44 confirmed, 5 confirmed with a different severity or cause (A2-MP-08 worse; A2-EXE-03, A2-SIM-07,
A2-CPK-06, A2-EXE-20 narrower), 2 not a bug (A2-SIM-04, A2-CPK-11), 1 unsettled (A2-MP-05: needs a runtime count of
double ReleaseID calls). The B-fix audit's A2-B-01 (career summary overflow) and A2-B-02 (zero-cost recruits refused
with negative renown) were re-read and confirmed.

Determinism (verification.md): mission logic runs in lockstep from the server's 0x6f tick, which is in the save
log and re-run at a load; frame-time code (SH3Sim, sensors, EnvSim sun, CrewAI, targeting) is computed by one
machine and restored from the .isf. So A2-EXE-03 holds for MIS-28, MIS-18 and MIS-31 only (a save from another
build replays differently; peers with other values diverge), and A2-SIM-07's switches give an asymmetry between
players, not diverging shared state, and no save effect. The "FixSunDeclination ... replay differently" in the
table above is wrong. Docs to correct: SAVE_COMPAT_REVIEW.md (LoadCrewConfig does read the career file),
GAMEPLAY_FIXES.md ("no save impact" for MIS-28 and MIS-18).

## Fix round (2026-11-27)

Fixed in 40c2b6a and the commits after it (per finding: [fixes_sh3exe.md](fixes_sh3exe.md), [fixes_saves_mp.md](fixes_saves_mp.md), [fixes_sim.md](fixes_sim.md), [fixes_cp_kernel.md](fixes_cp_kernel.md)). Decisions: MIS-18/28/31 and GA-04 default 0; A2-B-07 kept; A2-B-03's remainder accepted; A2-CPK-07 got WaitForSingleObject (allowed); A2-MP-05 left unsettled.

### Zone type -1 (A2-SIM-01 part 2, held back)

~16700 of the stock / GWX zones have Type = -1 ("no type"; 465 .zon files scanned). The original indexes `m_pTypes[-1]`: `new CZoneType[n]` stores n in the 4 bytes before the array, so the type's last field, m_fDamageFactor (+0x40), reads n as a float (a denormal, about 1e-43): a hit on an untyped zone adds no zone damage, deterministically. The other fields come from the heap header and the previous allocation (arbitrary); the ones read once a zone's level changes are unreached because the level stays ~0. Not yet traced: the flotation test ColisionableObject.cpp:195. Plan: (1) trace each of the 11 STAB_ZONETYPE sites (field read, reachable for a type -1 zone); (2) a fixed "untyped zone" type that reproduces the original: damage factor 0, no flotation, not critical, no cargo, no effects (category A, under Enabled, unless (1) finds a visible difference). The first version of the fix used the constructor defaults (damage factor 0.01), which would have made every untyped zone take damage; it is disabled (the macro is the original index).

**Done (2026-11-27).** Step 1: the 11 sites traced. In the game none of them sees a type -1 zone from data: CZonesCtrl::Load calls CZonesMesh::Validate(&rep, true) (SH3ZonesCtrl.cpp:638, while CZonesCtrlClass's switch is off, i.e. not the editor), which removes every type -1 sphere and box after BuildCollision, so those zones collide but get no damage state. Only MSG_ZONES_SETMODE with remove = false (editor) keeps them. The sites: CheckZone (192, 195) only choose a log warning; ZoneDamage (623); HitDamage's zone type (957, 960); Flood (770); StartEffect via GetType (1064), which dereferences the effects list, for -1 the heap block header (the original would crash there); GetTimeToSink / GetFlood / Update (1041, 1074, 1196: flooding is rate x water, and the water stays ~0); the cargo lookup (342). Step 2: StabNoZoneType is a neutral record (damage factor 0, flotability 0, not critical or destructible, cargo 0, no effects) and STAB_ZONETYPE uses it again under Enabled: no change for loaded data, and no heap read or crash for a zone the editor keeps.
