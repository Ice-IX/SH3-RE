### SH3Collisions.act (P6 + P7 records): WEAK records, added runs and reviews (eosB fork F)

Scope: the 110 FUNC-EQ records (1217 jccs in the original). Coverage from P6's `cases6.py` re-run on b2 one
function per process (`eosB/p6each.sh`: the single-process `all` run would have lost every edge at its timeout),
P7's `runcases.py` (one log per run), and the runs added here.

**Run results:** every FAIL in the P6 / P7 re-runs is one of the documented classes:
- the 53-bit exceptions (Constrain, Push, TerrainCollider::Collide, SweptSphere, ImpulseBetween, ImpulseOnSurface,
  CollidePair, RayCollide);
- spill set only (CExplossive::Explode, CCellGrid ctor, CSinkingEffects::Action);
- original-bug runs that fault alike (OnCollision, SH3ColManager::Explode, CSaveDamageMessage::Serialize);
- P7's reviewed CreateObject<CAmmoDamageMessage> naming case and the ??_E name not found;
- DamageEffects::Explode's guard=0 runs: the original's `_atexit` (0x10017476, unnamed) is byte-identical to ours
  (0x100172ac), a naming artefact.

**Before / after (the original's jccs):**

| | before | after |
|---|---|---|
| both ways | 840 | 886 |
| one way | 274 | 272 |
| never reached | 103 | 59 |
| WEAK records | 39 | 38 |

**REAL DIFFERENCE: CStaticObject::Collide2 (orig 0x10013cd0, ours 0x10013a20, StaticObject.cpp ~line 455).**
The ray's cell walk is `for x in [x0, x1]: for z in [z0, z1]`. In the original the z index is NOT reset for the
next x column:
- the inner loop counter lives in z0's own slot ([esp+0x10], `inc ebx; mov [esp+0x10], ebx`);
- the outer back edge goes to `cmp ebx, esi; jg` with no reload of z0.

So after the first column the inner loop never runs again, and only the cells of the first x column are tested.
This is an original bug. Ours resets z per column (`for (int z = z0; ...)`) and tests every column.

Found by the added runs (`f_cases6.py` `scollide2_in`, rays across several cells). The DIFFERENT cases are those
whose ray spans more than one x column: ours calls RayHit for more cells and reads the later columns' cells (e.g.
11 calls in the original against 14 in ours). Reproduce, don't fix: make the inner loop
`for (; z0 <= z1; z0++)` over a z0 declared before the x loop, then re-prove.

**Added runs** (all at 0x027f and 0x007f with --fpx; edges in `cov/extra_sh3collisions*.jsonl`):

| record | added | both / one / never, before -> after |
|---|---|---|
| CStaticObject::Collide 10013b00 | `f_cases6.py` scollide_in, 80 runs, all equal. Kernel VectorInverseTransform as copying code: P6's stub left the object-local point undefined, so the cell was always empty. IntersectSphereWithBB returning points in grid cells 0 / 5 / 10 / 14 | 3/2/7 -> 8/4/0 |
| CStaticObject::Collide2 10013cd0 | scollide2_in: VectorInverseTransform / -Rotate as copying code, rays inside the grid across cells, inside / entering the box, RayHit hit / miss. Equal for single-column rays; differs for multi-column rays (the real difference above) | 4/16/0 -> 12/8/0 |
| CExplossive::Explode 10008290 | P6's runs with the generic recorder. kbool's recorder misses functions whose first bytes are equal on both sides | 0/0/9 -> 9/0/0 |
| DamageEffects::Action 10006b30 | P6's runs with the generic recorder, flushing every 500 starts, --max-runs 44 of 616 combos, 88 runs / 1408 cases: 1406 equal, 2 time out alike. The full-sample kbool run hit its timeout twice and lost its edges | 0/0/38 -> 19/9/10 |
| CZonesCtrlClass ctor 1000f2a0 | `runs_F.txt` (@p7ec): EngAlloc failing at its 1st..5th call and always, 12 runs, all equal. The NULL arms were still not reached: the harness's allocation stub wins | 0/15/0 -> 5/10/0 |

**Not run:** CStaticObject::BeforeRender (10013f60, the debug draw). With the generic recorder its runs timed out
(5400 s; the guard=0 runs return on neither side). P6's 9 runs / 144 cases evidence and its review stand; this audit
gives no coverage figure for it.

**Reviews of what is still one-way / never:** `untaken.py` over the 38 WEAK records (`ut_batch.py`) compares the
untaken direction's block on both sides:

| blocks | count |
|---|---|
| identical normalised code | 223 |
| differ | 87 |
| unpaired | 46 |

The differing and unpaired blocks were read by hand on a sample. ColisionableObject's copy ctor: store order of the
zeroing. DamageEffects::Action, SphereObjectHit, RayCollide, CCellGrid ctor: register / stack-slot choice and the
aligner pairing neighbouring sites. The rest is reviewed at class level only, not block by block. The classes:
- NULL tests of allocation results (both builds dereference / construct only on non-NULL);
- list / cell walks whose second element the worlds don't build;
- x87 band tests the worlds don't reach;
- the stream-room tests of the inlined serializers.

The per-record counts are in `notes.json`.

Tools (`re/archive/experiments/eosB`):
- `p6each.sh`: P6 one function per process.
- `f_p6gen.sh`: P6 with the generic recorder.
- `f_cases6.py`: P6's cases6.py plus eosB generators.
- `runs_F.txt` and `extra.py`'s `@p7ec` (P7's static-pair wrapper).
- `f_notes.py`.
- `site/sitecustomize.py` now takes `EOSB_COV_FLUSH=N` (append the edges every N starts).

**Fixed 2026-11-26 (coordinator).** Collide2 now keeps the original's bug: the inner loop is
`for (int &z = z0; z <= z1; z++)` in StaticObject.cpp, so z0 is never reset and only x0's column is walked
(same line count). fncmp against the end-of-stage-1 build: only Collide2 of 706 common functions differs;
check_dll PASS (433 MATCH / 110 FUNC-EQ / 0 DIFF). emucheck: `f_cases6.py 10013cd0` 5120 cases equal at both
precisions (the pre-fix build: 2368 DIFFERENT, all multi-column rays); P6's own 560 cases equal. The record
(sh3collisions.json 10013cd0) carries the fix and run lines; all 39 WEAK records carry fork F's notes.
