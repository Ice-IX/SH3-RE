# EOS1 eosB: float constants, branch coverage of the FUNC-EQ records, P10 / P5 leftovers (end of stage 1)

Package eosB of the end-of-stage-1 checks: audits 3 (float constants), 4 (branch coverage of every FUNC-EQ record)
and 5 (P10's partial-coverage records, P5's `--fpx` multisets), over all 27 images (Kernel.dll included).
Tools in `re/archive/experiments/eosB/`; private scratch `build\eosB\` (deleted at the end).

## Builds

* `build_all_dlls.py build\eosB\all` (before any eosB change): 27 / 27 built, 27 check PASS, 6,594 MATCH + 705
  FUNC-EQ, DIFF 0.
* After the VM crash of 2026-11-25 every run was cut off; the tools were re-checked (all parse, the vanilla copies
  byte-equal to the originals), every partial log / edge log deleted, and a fresh `build\eosB\b2` built with the
  BirdCtrl fix (below) in: 27 / 27 PASS, same counts. All evidence below is on b2.

## 3. Float constants (`constcmp.py`)

`constcmp.py OUT [--image ...] [--status MATCH|FUNCEQ|ALL] [--json F] [-v]` generalises P10's SH3Sim-only
`p10sim/constcmp.py` to every image. Every annotated function of the progress reports is paired with ours (a
FUNC-EQ record's own symbol first: the pair the proof compared; a TU-local name the map has more than once, such
as `_$E4`, by its object file). Constants are resolved from the BYTES, never from a `__real@` name:

* x87 / SSE memory operands at an absolute address in read-only data: dword = float, qword = double, tword =
  extended, `fild` / `fiadd` ... = integer; through an index register: the 16 bytes at the table base;
* `fld1` / `fldz` / `fldpi` / `fldl2e` / `fldl2t` / `fldlg2` / `fldln2` by value, `ftst` as a compare with 0.0;
* 32-bit loads `mov r32, [abs]` / `push [abs]` from read-only data (a constant copied through an integer
  register), as the float of the bit pattern;
* float-like immediates (`mov [mem], imm32`, `mov r32, imm32`, `push imm32`; not under a relocation, |value| in
  [1e-6, 1e9]); a pair of immediate stores to [X] and [X+4] is also read as a double.

Values are keyed exactly (a float constant loaded as an equal double compares equal by construction; 0.1f and
0.1 do not). MATCH functions (same bytes, relocations masked) are compared position by position, FUNC-EQ
functions as value multisets: a value on one side only is a VALUE flag, the same values with other use counts a
COUNT flag. A DIFF function's report `size` is not the original's extent (it is ours: Nutation's report size cut
the original's last three constants off), so the original's extent is the next annotated start, stopping at int3
padding. Helpers: `dis2.py` (both sides' listing with every rdata operand's value), `ccseq.py` (the two constant
sequences aligned, to place a COUNT flag).

**Result (all 27 images, 7,299 functions, 6,874 constants):** 0 MATCH functions with a different constant at any
position; 7 VALUE and 13 COUNT flags on FUNC-EQ functions; 23 report functions not in our map (template / CRT
instances folded or inlined in ours) of which 22 have no constants and one (Multiplayer `vector<int>::_Insert_n`,
MATCH) has only the integer 0x3fffffff (max_size), not a float. Every flag was read side by side; none is a real
difference:

| image | function (original) | flag | cause, and why it is the same behaviour |
|---|---|---|---|
| EventCamera | EvLaunchBomb::Action 100031e0 | VALUE 1.0 only in the original | `fld dword [ecx+0x2a8]; fmul 1.0`: a float loaded from memory times 1.0 is exact at any precision control (NaN / inf unchanged); ours drops the multiply |
| SH3Sim | SimAIShipFollow 1001c930 | VALUE 1.0 only in the original | the rudder `r * 1.0` on the non-negative branch; r is the product of an x87 fmul at the same precision control, so r * 1.0 is exact; ours stores r |
| SH3Controllers | SearchLightEffect::Action 1000dd40, ::AfterRender 1000e510 | VALUE: original 0.0174533f and 0.5, ours 0.0087266f | `angle * deg2rad * 0.5f`, which cl folded in ours to `angle * (deg2rad / 2)`. The two constants have the same mantissa (0x3c8efa35 / 0x3c0efa35), so this is a scale by 2^-1. round(round(x * a) * 0.5) = round(x * a / 2) exactly in the x87 exponent range (no underflow: the product is rounded in extended and then to float once on both sides) |
| SH3Sim | cmdr_AIShip::Init 10019740 | VALUE 0.0 only in the original | the original pushes 0.0 before the inverse-sqrt loop and multiplies it by every iteration's factor (`fxch st(5); fmul st(5)`); the product is popped unused after the loop (`fstp st(0)` at 10019967): a dead x87 accumulator |
| SH3Sim | `_$E13` 10025a70 / TSimCreator<sAirplaneCmdMsg>::CreateObject 10026610 | VALUE 0.0 on one side each | 10025a70 is sAirplaneCmdMsg's ctor (record symbol `??0sAirplaneCmdMsg@@QAE@_N@Z`), out of line in the original and inlined by LTCG into our CreateObject; the two double 0.0 stores (+0x50, +0x58) are in both, one level apart |
| Kernel | sCamera::ProjectToViewport 100142f0 | COUNT 1.0 3 / 4 | `w = z > 0 ? 1 / z : 1`: the original keeps the loaded 1.0 and divides it in place, ours pops and reloads it on the divide path |
| EnvSim | EnvColors::FindWeather 10002cb0 | COUNT 0.0 2 / 1 | the clamp `f <= 0 -> 0`, `f >= 1 -> 1`: the original stores 0.0 / 1.0 with fld / fstp, ours with `mov dword [edx], 0` / `0x3f800000`. The fraction f = x - n (float x, integer n) is exact in float, so ours comparing its float-stored copy with 1.0 is the same test |
| EnvSim | SEnvMgr::UpdateMoonPhase 10008eb0 | COUNT 0.0 / 0.1 / 0.25 x2 | the original's 2-iteration loop of 4 phase tests is fully unrolled in ours (8 tests): the same constants twice |
| EnvSim | ShipWake::Action 1000f860 | COUNT 0.0 31 / 30 | `x > 0 ? v : 0` stored with an integer 0 in ours (`mov [esp+0x14], 0`), fld 0.0 in the original |
| SH3Collisions | CSinkingEffects::Action 10012fc0 | COUNT 0.5 3 / 2 | the original computes the midpoint `(b[0x7c] + b[0x70]) * 0.5` twice (no CSE), ours once and stores it twice |
| SH3Sim | SimTdcIntercept 10013050 | COUNT 0.0 6 / 5 | two `return 0.0f` exits in the original, one shared (tail-merged) in ours |
| SH3Sim | SimAIShipKeep 1001c6b0 | COUNT 0.0 4 / 3 | the rudder clamp and the speed's zero stored as integer immediates in ours (`mov [ebx], 0xbf800000`, `mov [ebp], 0`); the sum `A + B` of the two speed terms is added in the other order (commutative, one rounding) |
| SH3Sim | cmdr_AIShip::vf37 1001cab0 | COUNT +-0.5 / +-1.0 | the original calls the out-of-line SimClamp(x, lo, hi) (100025c0) with pushed constants, ours inlines it: the same `test ah, 5; jp` / `test ah, 0x41; jne` tests, so the same NaN partition (NaN returns x) |
| SH3Sim | cmdr_AIShip::vf38 1001d110 | COUNT 0.0 10 / 9 | `s > 0 ? s : 0` before `* 15 + 100` with an integer 0 in ours; the original loads 0.0 once at entry for its later compares, ours near the use |
| SH3Sim | amun_Bomb::Init 1001f110 | COUNT 0.000181 2 / 1 | not a float: 0x393e3683 is a class id pushed to IsKindOf; the original inlines SimFindCtl twice, ours calls it |
| SH3Sim | amun_DepthCharge::Update 1001f970 | COUNT 0.0 15 / 9, 0.5 4 / 3 | (a) `v[1] = 0; v *= 0.5` (ebp = esi + 0x70): ours folds 0 * 0.5 = +0; (b) the dropped charge's position: the original copies `p ? p[i] : 0.0` with a null test of p = obj + 0x5c (never null, a dead test), ours copies with integer moves. The integer copy differs only for signalling-NaN bit patterns, which arithmetic never produces |
| SH3Sim | amun_Torpedo::Update 10021fc0 | COUNT 0.0 26 / 25 | the no-target velocity 0.0 as an integer 0 store in ours |
| Sound | CSSource::GetPlayPos 10004e30 | COUNT 2^32 2 / 3 | the unsigned-to-float fix-up (`fild; jge; fadd 2^32`) duplicated in ours on an early tail |

Side observation (not a constant): SimAIShipFollow's dot product `d0*m178 + d1*m17C + d2*m180` is summed in another
order than the original's `(d2*m180 + d1*m17C) + d0*m178`, but d[1] is 0 there (the horizontal direction), so the
middle term is +-0. Both sums are the same single rounding of `d0*m178 + d2*m180`, so there is no difference.

## 5b. P5's `--fpx` multisets (SH3Controllers)

`fptrace.py HARNESS ARGS` runs an emucheck-based harness (here p5emu.py) with every x87 value-multiset entry tagged
by the eip that made it, and prints each case's one-sided entries (P10's P10_FPTRACE, generalised; emucheck is
patched in that process only). `p5cases.sh` / `p5bird.sh` / `p5ec.sh` are copies of P5's run scripts that run
under it. `fpclass.py` groups the entries by side and site and classes each site: stack store (a temporary of
the frame), memory store, compare operand. The multiset holds the x87 REGISTER value (64-bit mantissa) of every
store, so two stores that round to the same float can still differ in it.

* **BirdCtrl::UpdateFlock (10001680): a real difference, fixed. It was P5's precision exception.** In the unit
  push the original computes the squared distance as `z_x87 * z_float32` (`fsub; fst [esp+0x50]; fmul
  [esp+0x50]`): z stays unrounded in the register and only its stored copy is a float. Ours used float * float
  (`volatile float nz`). At 24-bit precision the two are the same. At 53-bit (and at the game's 64-bit: the game does not run at
  24-bit, docs/stability/audit3/verification.md section 2) they differ in the low
  bits, and through the bearing dot product this became P5's "1-2 ulp in a bird's roll / turn, not located". Fix
  (BirdCtrl.cpp, coordinator-granted, 2 lines, line count kept): `double nzx = b.pos[2] - p[2]; volatile float nz
  = (float)nzx; double l2 = nzx * nz + ny * ny; ...` now compiles to the original's `fst [esp+0x10]; fmul
  [esp+0x10]`. fncmp (all vs b2): only UpdateFlock of 707 functions changed. sh3match BirdCtrl.cpp: the same 20 /
  23 MATCH. P5's runs (flock 60, flock-3units 40 cases) with --fpx off: every case equal at 0x027f and 0x007f
  (before: 6 cases differed at 53-bit). With --fpx the only one-sided entry left is our FITTED `double inv` slot
  (`fstp qword [esp+0x8c]`, 126 entries in 4 cases). It is a stack temporary the original keeps in st(0), and a
  double holds the value exactly, so it is not observable. The precision exception is withdrawn (P5.md and
  DLL_OVERVIEW's exception list still name it; the record now says so).
  Correction (full audit, 2026-12-01): "a double holds the value exactly" is true at 53-bit precision, where
  these runs were made, not at the game's 64-bit (0x037f). There the original keeps the product of the offset and
  the reciprocal at 64 bits (0x10001bb3 `fld [esp+0x48]; fmul st(1)` ... 0x10001be3 `fmul st(2)`; `fstp dword
  [esp+0x30]`), ours rounds it to 53 bits in the slot first (shipped build 0x10001cc9 `fmul st(1)`; 0x10001ccb
  `fstp qword [esp+0x8c]`; 0x10001d00 `fmul qword [esp+0x8c]`; `fstp dword`). The same P5 runs at 0x037f show it
  as a two-sided --fpx entry (one intermediate, some hundred units of the 64-bit mantissa apart) in 28 of 60 and
  36 of 40 cases; every stored float, call and return is equal in all 100 cases. What is left is a double
  rounding (64 -> 53 -> 24 bits against 64 -> 24): one ulp of one component of a bird's push vector when the
  64-bit product lies within 2^-53 (relative) of a float rounding boundary, in the order of 1 evaluation in 2^29.
  Not visible; the difference is in the stage-1 code (the same with and without STAB_ENABLED).

`fptrace.py` with `FPTRACE_ROUND=1` keys every store by the value it writes, rounded to its store width, instead of
the register value. That separates "the stored float is the same, but the register held more bits" from real value
differences. The other 7 functions (build b2; with --fpx off all equal at both precisions; each record carries the
line):

| function | one-sided entries (stored values) | why not observable |
|---|---|---|
| BirdCtrl::Action 10002960 | ours: x87 copies of the bird direction from the matrix column SetRotation just wrote, the position-sum stores | SetRotation (Kernel 1000a600) writes every element with `fstp` of sin / cos products, so these are x87 arithmetic results and never an SNaN: an x87 copy and an integer copy write the same bits |
| BumpMap::Action 10003930 | the original's only: 5 stack temporaries | ours' stores are a subset of the original's; the extra ones are the dead t2 store (overwritten by -float(t2)) and projected coordinates written to t[] before being zeroed / overwritten |
| BumpMap::BeforeRender 10003e00 | the original's stack temporaries [esp+0xb4] / [esp+0xb8] | stack temporaries |
| MoveCannon::Message 1000be10 | none | the earlier difference was only in register bits below the stored float |
| WatchMan::Turn 10012880 / ::Action 10012a20 | the original's `fld [esi+0x5c]; fst [esi+0xa0]` (ours `mov`) | m_fAngle is assigned by x87 arithmetic on every path just before the copy, so it is never an SNaN and the integer copy writes the same bits; memory writes compared equal |
| SearchLightEffect::Action 1000dd40 | the original's fld / fstp copies of the ray table +0x50..+0x70 (ours `mov`) | the source v (+0x44..+0x4c) is Kernel Normalize(v, v)'s output (1000abf0): every component an `fmul; fstp`, never an SNaN |
| SearchLightEffect::AfterRender 1000e510 | stack temporaries of both sides | the 0.5-scaled halves of m[2][*] (x * 0.5 of a float is exact in float) and sums kept in st(i) by one side and spilled by the other; the texgen matrix passed to Kernel compared equal (--deref-at) |

The coordinator asked for the SNaN check on every x87-vs-integer copy of a float (an x87 fld / fstp quiets a
signalling NaN, which unicorn does not model). In both copies above the value was just produced by x87
arithmetic. The same question came up for P9's functions; see "SimSpawn" in audit 4.

## 4. Branch coverage of every FUNC-EQ record

### Method and tools

* `site/sitecustomize.py`: a generic branch-edge recorder for any harness of any image. Put the directory first on
  PYTHONPATH and set EOSB_COV_LOG / EOSB_COV_OUT. Every unicorn Uc is classified once, by the PE header at
  0x10000000, as one of the 27 originals or one of our builds, and its block edges inside the image are recorded
  under `<image>:orig` / `<image>:new`. The packages' own recorders (kbool's, P1's, p2's copies) work too.
  kbool's tells the sides apart by the first 24 code bytes and silently skips functions whose first bytes are equal
  on both sides: WaterReflection::BeforeRender, the SH3Sim class constructors. Those were re-run with the generic
  recorder.
* `cov.py OUT IMAGE LOGS`: per FUNC-EQ record, the original's (and our) conditional jumps taken both ways, one way,
  never (the extent stops at int3 padding and, since fork D, at the first switch table). `covsum.py` sums them and
  lists the WEAK records: a never-reached jcc, or more than 20% one way.
* `run_pkg.sh PKG`: each package's own evidence re-run against b2 with its own or the generic recorder:
  P1 runs.sh, P2 runall.sh, P3 ev_*.sh, P4 runs*.sh, P5 cases.sh, P6 cases6.py, P7 / P8 / P10 runcases.py,
  P9 cases9.py, P11 / P12 runall.sh, Kernel kread/reverify.sh + `k4cases.sh`. `k4cases.sh` is K4's cases.sh
  without `python -I`, which kept every recorder out.
  P6 and P9 run their whole evidence in one process and write the edges at exit. A timeout kill loses all of them
  (it happened to the first P6 run), so `p6each.sh` / `p9each.sh` run one function per process.
* `extra.py RUNS.txt`: the added runs (both precisions, --fpx unless the package compares without it, generic
  recorder). Per-image scripts by the forks: `runs_A.txt`, `runs_B.sh`, `c_sound.py` / `c_file.py` / `c_ss.py`,
  `runs_D*.txt`, `e8cases.py` / `e8run.py`, fork F's.
* For what inputs did not reach: `jccsbs.py` (both sides' jccs aligned by their normalised test), `untaken.py` /
  `ut_batch.py` (the block of each untaken direction compared on both sides, normalised), `maskeq.py` (whole
  function equal once addresses are masked), `dis2.py`.
* `covmerge.py` / `covlines.py`: the final coverage per record. Each FUNC-EQ record got the line "eosB coverage
  2026-11-25: B of the original's N conditional jumps taken both ways, O one way only, U not reached ...
  (harness); partial coverage: B/N; <the review / added runs>" (one verified write per func_eq file).

Every package re-run on b2 reproduced its package's documented results. Failing runs were only the documented ones:
* 53-bit exceptions, failing here because run_pkg forces 0x027f on top of a run's own --fpcw: EnvSim
  RandomWeather; Particles ParticleGenerator::BeforeRender; SH3Collisions Constrain / Push / TerrainCollider::Collide
  / SweptSphere / ImpulseBetween / ImpulseOnSurface / CollidePair / RayCollide; SH3Sim vf35@unit_Airplane;
  vf38@cmdr_AIShip's FPXO.
* The spill-set-only functions.
* Runs that fault alike as designed (original bugs).
* P7's reviewed CreateObject<CAmmoDamageMessage> naming run.
* Kernel's plain GetPixels emucheck run, which returns no case on either side; its evidence is test_texmgr_emu.
* DamageEffects::Explode's guard = 0 runs: the original's unnamed `_atexit` 0x10017476 is byte-identical to ours
  0x100172ac, so this is a call-name artefact.
* P9's six functions with --fpx (below).

### Result

The original's jccs of the 705 FUNC-EQ records (final, with the added runs; by image):

| image | records | jcc | both ways | one way | never |
|---|---|---|---|---|---|
| Kernel | 71 | 1234 | 821 | 270 | 143 |
| wave-1 images (P1-P4: 17 images) | 155 | 2013 | 1735 | 182 | 96 |
| SH3Controllers | 37 | 336 | 299 | 31 | 6 |
| SH3Collisions | 110 | 1217 | 845 | 269 | 103 |
| SH3Sim | 267 | 3123 | 2211 | 735 | 177 |
| Sound | 50 | 699 | 479 | 198 | 22 |
| Multiplayer | 15 | 127 | 119 | 8 | 0 |
| **all** | **705** | **8749** | **6509** | **1693** | **547** |

(Per wave-1 image: anim 77/7/0, bezierwaypoint 6/1/0, camerabehavior 42/2/0, cameramanager 3/1/0, effectmanagers
80/3/0, envsim 371/66/79, eventcamera 62/0/0, filemanager 51/0/0, lipssync 46/5/0, messagenet 38/4/4, missionengine
15/0/0, movietex 93/11/1, particles 242/14/0, sh3sound 297/15/0, simdata 184/32/8, statemachinectl 27/5/0, utils
101/16/4.)

**SH3Collisions' WEAK triage (done after this report, EOS1_eosB_sh3collisions.md).** Fork F's added runs and
per-site review: never-reached jccs 103 -> 59, WEAK records 39 -> 38, every WEAK record carries its note. It found
one more real difference, CStaticObject::Collide2: the original never resets its cell loop's z index for the
next x column (an original bug, only the first column is walked); ours walked every column. Fixed 2026-11-26 to
keep the original's bug and re-proved (5120 cases equal at both precisions, 2368 DIFFERENT before the fix).

The WEAK records that remain (never-reached jccs, or more than 20% one way) are listed per image in the sections
below with the reason for each: dead code (a provably constant test, a NULL test of a member address, a
deleting destructor's `this` test), API / allocation / file failure paths that both builds then dereference or
return from the same way, invalid-stream decoder returns, and world-dependent arms of the AI and the large Updates.
For each, the evidence is the per-site side-by-side review: the same test on both sides, and for the untaken
direction the same normalised code or a difference read by hand.
**Review-only records** (no emulation at all): SEnvMgr::Init (P4b's written review), cEngAnswer::Answer (now
emulated: 27 / 47 / 115) and the P10 / P9 review records; each says so in its line.

### Real differences found by the coverage runs (fixed)

* **Sound SoundSourceCtl::Action (0x100084d0): the first-frame source index.** The original counts the target's
  SoundSource controllers before this one and stops at `this`; ours skipped `this` and counted the whole list. With
  more than one SoundSource on an object the index (m_n2A4) differed. Fix: the loop runs while `c && c != this`.
* **Sound SoundSourceCtl::ApplyVolume (0x100080d0) / ::Create (0x10007d80): the final-volume product's order.**
  cl re-associated `m_fVolume * volume * cat * m_fFadeVol * 0.01f` to ((fade * vol) * volume) * cat. The original
  multiplies ((vol * volume) * cat) * fade. At 24-bit precision (not the game's mode: the game runs at 64-bit,
  docs/stability/audit3/verification.md section 2) the volume differed by 1 ulp
  (`c_vol.sh`: 0x3ab00c26 vs 0x3ab00c27). P11's evidence could not see it: its factors multiply exactly, and
  GetCatVolume (through the static `?mgr@SoundMgr` object, vptr 0 in the emulator) returned nothing. Fix: double
  temporaries, one statement per product, which pin the order. The listing now multiplies in the original's order
  with no float store in between; the source comment notes that the double slots are exact only at 24- / 53-bit
  precision.
  Re-proof:
  * build `build\eosB\snd1`; fncmp: only these 3 of 515 functions changed; check_dll PASS;
  * sh3match SSource.cpp: the same 28 / 36 MATCH; EngAlloc's line (0x18d) kept;
  * P11 game_cases (20 sets), eosB c_sound.py (SoundSourceCtl sets, and the `this`-in-list set, 240 runs) and
    c_vol.sh: all equal at 0x027f and 0x007f.

### SNaN-only difference, documented (coordinator decision)

**SimSpawn (Sim/Amun.h, `__forceinline`, 20 SH3Sim call sites):** `o->local.t[i] = p ? p[i] : 0`. The original
copies through the x87 (`fld [p]; fstp [o+0x5c]`, or `fld 0.0`), cl compiles ours to integer moves. Only a
signalling-NaN bit pattern in p[i] would be stored differently (quieted in the original). The positions come from
object / data positions (wpn_Cannon::Shoot's muzzle, DepthCharge's launcher), so they are not provably x87 results.
But an SNaN would have to reach a game position first, and the original's own next arithmetic on it would raise or
quiet it anyway. That is not a behaviour difference worth a 20-site LTCG re-proof in stage 1. It is documented on
the affected records (wpn_Cannon::Update via Shoot, amun_DepthCharge::Update) and is a candidate for stage 2 / 3,
when the VS2022 / SSE code generation will change these copies anyway. No source comment was added: a comment line
in Amun.h can change objects (cl's heap-tied emission order).

Found through P9's six functions whose --fpx multiset differed in the re-runs (P9 ran them with --fpx off),
traced with fptrace (FPTRACE_ROUND=1):
* Turret vf26 / vf27, AcousticTorpedo vf29 and Torpedo::Update: extra stack temporaries of one side.
* DepthCharge::Update: the original's redundant re-test `rem > 0.0005` after its `while (rem > 0.0005)` loop,
  which ours folds. The loop's exit condition on the same float implies it (rounding is monotonic, NaN fails both),
  so the results are equal. Plus the SimSpawn copies.
* Cannon::Update: the SimSpawn copies of Shoot (followed), and a stack temporary.
With --fpx off all six are equal at both precisions; vf26 / vf27 need EMUCHECK_READS=0, P9's documented eager read.

### Record corrections (coordinator-agreed)

* SimData 100162a0, 10015bf0, 10016b50 carried the reports' misbound symbols (`??_ECUnitNamesList`,
  `??_ECMissObjID`, `??_ECTrigTonnage`). Corrected to the pairs the proofs compared: ??4CMission@@QAEAAV0@ABV0@@Z,
  ??4CCountry@@QAEAAV0@ABV0@@Z, ??0CCountry@@QAE@ABV0@@Z. Each also got 0x007f evidence (P3's was 0x027f only).
* Utils 10002f30 -> ??_GCLocalVars@@UAEPAXI@Z (the scalar deleting destructor P3 compared; ??1 is ours 0x10002f50).
* SH3Collisions 10015e20 -> ?SerializeShort@CColMsgStream@@QAE_NPAG@Z (the pair P7 compared).
* SH3Sim 10025a70: the record already says ??0sAirplaneCmdMsg@@QAE@_N@Z. Only the report binds `_$E13`, and the
  coordinator fixes that report binding.

### Per-image sections (added runs, per-site reviews of what remains)

The per-image detail is in the companion files, one per group. Each gives before / after counts, the runs added
and the per-record review of every remaining WEAK record:
* `EOS1_eosB_wave1.md`: the 17 P1-P4 images (fork A);
* `EOS1_eosB_sh3controllers.md` (fork B);
* `EOS1_eosB_sound_multiplayer.md` (fork C; the two Sound differences are fixed, see above);
* `EOS1_eosB_kernel.md` (fork D; cEngAnswer::Answer emulated for the first time; cov.py's switch-table cut);
* `EOS1_eosB_sh3sim.md` (fork E; includes audit 5a, P10's 99 never-reached jccs reviewed per site).

Limits stated there:
* SH3Sim's P8 / P9 one-way blocks and P10's one-way blocks are reviewed by class, with the differing blocks read on
  a sample, not all of them.
* SEnvMgr::Init and ShipWake::Action's first-frame path rest on P4b's written review.
* Eight of the Answer runs timed out (no verdict).
* SH3Collisions' triage is open (above).

## Checks

* Final build `build_all_dlls.py build\eosB\final` (the tree with both eosB fixes): 27 / 27 built, 27 check PASS,
  6,594 MATCH + 705 FUNC-EQ, DIFF 0 (the shared progress reports were not rewritten; eosB's sh3match runs went to a
  private SH3MATCH_PROGRESS).
* fncmp of the pre-eosB build against the final one: SH3Controllers 1 of 707 functions differ (UpdateFlock), Sound 3
  of 515 (SoundSourceCtl Action / ApplyVolume / Create); MATCH kept (sh3match BirdCtrl.cpp 20 / 23, SSource.cpp
  28 / 36, the same functions as the shared reports).
* sh3.exe: no sh3.exe TU or header touched (BirdCtrl.cpp and SSource.cpp are DLL TUs only), so sh3.exe is
  unaffected; no build_sh3exe run was needed.
* re/tests: test_build_dll.py, test_emucheck.py: 32 passed (+ 9 subtests).
* constcmp on the final build: the same 7 VALUE + 13 COUNT flags (all benign, above).
* func_eq files written (one verified write each: the key set unchanged, every record's earlier evidence kept as a
  prefix): anim, bezierwaypoint, camerabehavior, cameramanager, effectmanagers, envsim, eventcamera, filemanager,
  lipssync, messagenet, missionengine, movietex, particles, sh3sound, statemachinectl, utils, simdata,
  sh3controllers, sound, multiplayer, kernel, sh3sim, sh3collisions.

## Rule slips

* `sed -i` on my own tool files (constcmp.py, dis2.py) and on a scratch JSON (fix_sim.json); one `python -c` file
  edit (p5cases.sh / p5bird.sh, my eosB copies); forks: one `>>` append to runs_A.txt, one shell redirection that
  created runs_D2.txt (rewritten with Write), `python -c` edits of scratch notes.json files. No shared file was
  edited that way.
* My first P6 run (cases6.py `all` in one process) was killed before its 3-hour timeout, because a timeout kill
  would have lost every edge. It was re-run one function per process.
* P11's first re-run lacked the deps dir: 28 harness failures, all "unsupported import". Re-run with deps; its logs
  were deleted and the coverage is from the clean re-run.
