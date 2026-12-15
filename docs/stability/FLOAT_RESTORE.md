# Float faithfulness: the stage-2 code computes the original's float results again

The functional build computes the game's float results as the shipped 1.4b binaries do. The x87 runs at
64-bit precision in the game (`_PC_64`: DoFrame sets it every frame), so a value the original kept in an
80-bit register and our build stores to a float or a double slot and reloads differs in its last bits,
and with it a threshold test, a stored position, a gun solution. An audit (2026-11-29) found two classes:

* **(a) perturbed by the stage-2 code with every switch off** (about 24 functions, bit-exact with the
  original at the end of stage 1). The mechanism: `StabOn()`, a `StabSw_*` read or a `cp::` hook was a CALL
  inside a float value's live range, and VC7.1 empties the x87 stack around a call. Fixed by the structural
  change below and by small rewrites of the functions where a fix's own code still forced a spill.
* **(b) the stage-1 residue** ("Differences confirmed but not restored" in
  [STABILITY_FIXES.md](STABILITY_FIXES.md#differences-confirmed-but-not-restored)): reconstruction
  differences of rounding, restored where a cheap exact form exists.

The switches keep their meaning: a fix that is on computes what it computed before. Only the paths of the
original (the fixes off) and the rounding around the checks changed.

## 1. The structural change: switch checks are memory reads

`Stability/Stability.h` (2026-11-29):

* `StabOn()` and `STAB_FIX(Name)` read a plain `volatile int`; there is no call on any path. Before, both
  were lazy (`if (s < 0) s = Read();`), and the cold call made cl spill every live x87 value on the hot path
  too.
* Every value is read once, **before any game code runs**, by a CRT initializer that Stability.h places in
  the section `.CRT$XCL` (`STAB_CRT_INIT`, the section `#pragma init_seg(lib)` uses). The C runtime calls the
  `.CRT$XC*` pointers in name order, so these run before every C++ static constructor (`.CRT$XCU`):
  * **sh3.exe**: before the static objects of WinMain's TUs (Sensors.cfg's `g_SensorsConfig` reads
    `IniParserFix` through FileManager before WinMain: FileManager.dll's own values are already set, see
    below). `g_stabEnabled` is set by Stability.cpp's initializer; each `STAB_SWITCH` file's initializer asks
    `StabEnabledRead()` itself, so the order of the initializers does not matter.
  * **a DLL**: in its DllMain (process attach, under the loader lock), before the DLL's own constructors.
    The initializer calls the exe's `SH3_StabilityEnabled` / `SH3_StabilitySwitch` exports through
    `GetProcAddress(GetModuleHandleA(NULL), ...)`, as before. For a DLL sh3.exe imports statically
    (Kernel.dll, FileManager.dll, ...) this runs **before sh3.exe's own C runtime is initialised**: the
    exports use only constant-initialised statics (`s_stabOn = -1`, the ini path buffer) and functions of
    kernel32 (GetModuleFileNameA, GetPrivateProfileStringA) and MSVCR71 (sprintf, initialised before the
    DLLs that import it), so that is safe. An exe without the exports (an original sh3.exe): Enabled 1 and
    every switch its default, as before.
* The variables start at 0, the original paths, and are `volatile`: cl assumes a file's statics still hold
  their constant initial values while it inlines that file's dynamic initializers (measured with VC7.1: a
  constructor inlined into the initializer read `push -1` instead of the variable), which would fold a
  switch read made by a static constructor.
* The exe's `SH3_StabilitySwitch` still reads the ini at each request (tests, old key names: unchanged).

Community-patch hooks that return their float argument when their option is off now test the option
inline and call only when it is on (`CPHsieCrew.h` `CP_BARRACKS_DECAY_STEP` / `CP_BARRACKS_ITEM_HOURS`,
`CPStieblerSim.h` `CP_WEATHER_METER`, `CPTycho.h` `CP_TYCHO_RHOMB`).

Checked: `src/tests/Stability` (`test_stab_switch`: a static constructor sees the switch values, the exe is
asked exactly once per switch; `test_stab_exe_switch`: a static of the exe sees `g_stabEnabled`), every
built image's `?StabInit*` initializers are in its `__xc_a..__xc_z` table, and every DLL's entry point is the
CRT's `_DllMainCRTStartup` (which runs that table).

## 2. The functions, before and after

"Before" = 958d10c (the functional build before this work); "after" = this branch. Static: the function's
x87 instruction stream against 1.4b's (fpcmp.py / show.py: memory operands normalised; `x87 equal` means the
streams are identical). Emulation: re/tools/emucheck.py `--stab-off --fpcw std` (0x037f, 0x027f, 0x007f, each
precision a run of its own; the switches off on our side) of the original against ours, with the stage-1
harness named (re/archive/experiments/...) or emucheck's generated inputs.

The last five rows (2026-11-30, branch premod-fp-collide) are stage-1 residue that the float measurement of
2026-11-30 ranked worth a rebuild: "before" = 8183f91. Their proof is the measurement's own harness, now
`re/experiments/fpmeasure` (fpm.py; col.py, col2.py, air.py). It emulates the original and ours on hand-made
realistic inputs (world coordinates up to 2e5 units, ship speeds, frame motion, real sphere layouts) at 0x037f,
0x027f and 0x007f. In every case it compares every dword written outside the stack, every call's arguments and
the vectors behind them, and the return value, and it pairs the basic-block paths of the two sides, so a case
that takes another branch shows. "0 different" below means: no float or state difference and no odd path pair
in any case, at each of the three precisions.

| Function | Before | Change | After / proof |
|---|---|---|---|
| SH3Sim `wpn_Cannon::vf34` 0x1000d9b0 (gun range at an elevation, SIM-114) | c, t, f stored to float, vy's double rounding reversed (the bisection counter reused c; the loop condition a STAB_SEL) | an int step counter of its own; `STAB_DO(if (++steps > 1000) break)` at the top of the loop body (the same 1000-step limit) | x87 equal; emulation 600 cases, 0 different |
| SH3Sim `wpn_Cannon::Init` 0x1000d100 (gun solution, SIM-114 clamp) | v and a stored to float around the STAB_SEL clamp (35 % of cases 1 ulp at 64-bit) | the original clamp, then `STAB_DO(if (a >= 1.5707963f) a = 1.4835299f)` (equivalent for every input, NaN included) | x87 equal but the fix's compare and the stage-1 FUNC-EQ register shuffle of the bisection (as at eos); P9 harness (cases9.py, 68 runs x 16 cases, x87 value multiset compared): 3264 cases at the three precisions, 0 different |
| MissionEngine `CMissionEngine::EvolveRandomGroupInstance` 0x10001810 (random group movement, MIS-11) | the inlined StabOn's call between `time > dt` and `dt -= time`: dx, dz, time stored to double, 64-bit only | none beyond section 1 (StabOn is a read) | x87 equal but the fix's `time <= 0` compare; emulation 900 cases (2780 bytes written per 300), 0 different |
| SH3Sim `CSimKGunNet::OnNetMessage` 0x1002ae40 (multiplayer depth charge spin) | LTCG no longer inlined SimRandom / SimMul: v[2] stored to float before the product | `__forceinline` copies of SimRandom and SimMul for this function (KGunNetRandom / KGunNetMul) | x87 equal; P9 harness 384 cases at the three precisions, 0 different (192 of 256 differed before at 53 / 24-bit already) |
| SH3Sound `SonarCtl::Action` 0x10009250 (hydrophone beam test, A3-DLL-01, stage-1 residue) | the beam tests read the stored (rounded) m_fDot; the original tests the unrounded register value (a contact at the beam edge) | `dot` computed once, both tests on it with `&` (no branch between them), then `m_fDot = dot`; the volume term reads the stored member (a volatile read, as the original reloads it) | the beam region's x87 stream equal (compares on the register, the member store, the reload); the remaining lines are the stage-1 FUNC-EQ ones unchanged since eos (a dead store of the y difference the original makes, one commutative product); P2 harness snd_sonar.py 122 runs at the three precisions, 0 different (the harness has no contact at the beam's edge: it passes on 958d10c too) |
| EnvSim `SEnvMgr::RandomWeather` 0x100099e0 (season / weather period, stage-1 residue: P4's "53-bit exception") | the southern-hemisphere year flip took the register year; the original flips the stored float | `volatile float yearStored = year;` and the flip `1.0f - yearStored` | emulation 1200 cases, 0 different; on 958d10c 12 of 400 differ at 64-bit and at 53-bit |
| sh3.exe `CAttackTask::CanAttack` 0x4c1480 (the AI's 0.2 flooding / damage test, MIS-77) | the STAB_DO `continue` in the loop: the 4x unrolled register sums became float stores per iteration | the fixed form is a function of its own (`CanAttackStab`, the same tests), called by `STAB_RETV` at the top before any float; the original loop below as in 1.4b | x87 equal |
| sh3.exe `CMisUnitsConfig::CreateAirStrike` 0x4bee70 (the strike's start positions, MIS-33) | one reciprocal became two divisions, dx / dist stored to double | the one-point test (`dist == 0` exactly when the three differences are 0) before the float block, the two original divisions, the fixed offsets after | the original's stream kept, 19 fix lines added (the test, the two constant stores); emulation 120 cases (CUnit arguments compared), 0 different |
| sh3.exe `CPageBarracks::Decay` 0x41df60 (repair / damage step, CP_BARRACKS_DECAY_STEP) | the step rounded to float as the hook's argument before `*v -= step` | the hook called only with oxygen supply or realistic repair on (section 1) | the original's stream kept, 2 lines (the hook's argument) added; emulation 300 cases, 0 different |
| sh3.exe `CGameInfo::UpdateRenownInPatrol` 0x4e25f0 (the saved career renown) | the reach-grid bonus stored to float before `m_41c += bonus` | none beyond section 1 | the original's stream kept, 3 lines added (the SIM-213 / side-guard constants, a store moved); emulation 120 cases: the one difference is an out-of-range index read of the generated input (g_CrewPools, layout), at every precision alike |
| sh3.exe `CGameInfo::CheckShipsInRange` 0x4e1f00 (danger state, SIM-209 switch) | dist stored to float before the 1000 / 4500 m tests | the two SIM-209 tests chosen before the distance, one expression on dist | x87 equal; emulation 120 cases, 0 different |
| sh3.exe `CGameInfo::PlayerAwardMedals` 0x4e86a0 (medal thresholds, A3-G2-03 switch) | the renown sum stored to float before the medal compares | the fixed test (the total itself) has its own compare loop | the original's stream kept, 16 lines (the fixed loop) added; emulation 120 cases, 0 different |
| sh3.exe `CMisUnitsConfig::UpdateUnits` 0x4bb850 (unit spawn distance, AI-02 switch, CP marker) | d (DistanceToPlayer's register result) stored to double by the marker hook and the sunk test | marker and sunk test before the distance (DistanceToPlayer only reads); the marker hook called only with WolfpackMod on | the original's stream kept, 4 lines (the hook's double arguments) added |
| sh3.exe `CPageBarracks::UpdateRestMark` 0x41bea0 (crew "needs rest" mark, A3-G1-16 switch) | fat, low and t stored to float around the switch | t as one conditional expression | the same operations on register values (one register order differs); emulation 180 cases, 0 different (the crew records are the image's zeroed statics: weak) |
| EffectManagers `HullIntegrity::Execute` 0x10003c50 (interior state machine's hull condition, COL-79) | value stored to float before the `value >= ratio` compare (an exact half compared differently) | the COL-79 condition evaluated before the value | the original's stream (equal since 2026-11-30: kind 3 (a) removed the zero-maximum test, which 1.4b does not need); P3 harness (the damage state paired and set, x87 value multiset) 600 cases at the three precisions, 0 different |
| SH3Collisions `SweptSphere` 0x100157b0 (the hit time of two moving spheres: CollidePair, RayCollide, Action) | the original computes the three differences c - s1 first and spills the third to its frame as a float before subtracting v[2]; ours subtracted at once (35 % of the hits differed at 64 / 53-bit, hit time up to 6.5e-4 relative) | the differences into `d[3]` first, then a = d - v into c; the three tests as early returns (their negations: NaN goes on as before), which gives the original's block order | **x87 and masked text equal**; fpmeasure `col.py swept 4000` (1105 hits) at the three precisions, 0 different |
| SH3Collisions `CollidePair` 0x1000b630 (contact points and normal of two ships; ImpulseBetween's input) | the normal subtracted the just-stored `m_vPointB[0]` as its unrounded x87 value; the original reads both contact points back (57.6 % of the contacts at 64 / 53-bit: the normal up to 0.1 deg, the points up to 4 cm at 2e5-unit coordinates); with SweptSphere's difference | the subtraction through a pointer helper (`ColSub`); the inline point transforms store z first (`COL_XFORM_P`, as the header's TransformPointInline), so cl computes the rows in the original's order | the same x87 operations in the same order: 160 lines still differ, only the operand order of the first (commutative) product pair of a row sum, `a*b + c*d` against `c*d + a*b` (the same value); fpmeasure `col2.py pair 2500` (1570 contacts, SweptSphere and TransformPoint run for real) at the three precisions, 0 different |
| SH3Collisions `ImpulseBetween` 0x1000b400 (the impulse between two bodies) | the impulse magnitude j was stored as a float, but `imp[0] = n[0] * j` used the unrounded register value (18.9 % at 64 / 53-bit, up to 1024 ulp of the impulse) | `volatile float j`: exactly the original's store and its four reloads (as a k[] element, a plain local, through a pointer helper or in a loop, cl kept using the register) | x87 equal but `t[2] *= f` (f * t[2]: the same value); fpmeasure `col.py ib 4000`, 0 different |
| SH3Collisions `ImpulseOnSurface` 0x1000b250 (the impulse against a fixed surface) | the friction limit `factor * tl * 0.1` was rounded once; the original stores `factor * tl` and multiplies the stored value by 0.1 (9.1 % at 64 / 53-bit, up to 256 ulp) | the limit in memory (`k[0]`) and scaled in two steps, as ImpulseBetween's (P7 had dropped a two-step form as worse at 24-bit; with a plain float local cl computes f before the call and keeps the limit in a register, which is what goes wrong) | x87 equal but two commutative operand orders (vn's first product pair, `t[2] *= f`); fpmeasure `col.py ios 4000`, 0 different |
| SH3Sim `unit_Airplane::vf35` 0x10003990 (the AI aircraft autopilot, FITTED) | the original keeps the climb d[1] as an unrounded x87 value through the clamps and the stall factor and gives h2 a memory home (float, read back for `h2 != s * s` and the inverse square root); ours the other way round (0.9 % of the control outputs, about 1e-5 relative; at the `h2 == s * s` tie 8 of 3000 constructed cases took the other branch: the fast-rsqrt rescale of d on one side only) | the climb as a scalar `dy` (stored once to d[1], which the `lim` test reads; d[1] = dy before FastNormalize) | 112 x87 lines still differ: the volatile s / lim clamps (P8) as loads and stores instead of the original's immediate moves, the clamps of th / yaw / roll / pitch compare the stored value against the upper bound (the same result: the bounds are floats), commutative operand orders, the SIM-03 fix's lines; fpmeasure `air.py 4000` (random states) and `air.py 3000 --tie` (constructed ties) at the three precisions, 0 different, no branch difference |

## 3. Not restored, and why

* **UI / render / camera (optional, last in the order):** `CMapRuler::Draw` (the Tycho rhomb factor, now tested
  inline, still makes cl store the step to float on the original path: map ruler ticks only),
  `CPageLayout::Update47ce20` (zoom stored at the join of the weather-meter hook: the zoom buttons' highlight),
  `CPageEventCamera::SaveScrollOrigin` (the Modernization MOD_MENUINI_H call), `CAttackMapView::DrawAttackView` and
  Particles `FastParticleGenerator::BeforeRender` (association changes of the reconstruction, render only),
  CameraBehavior `CFollowPath::ActionMove` (the second STAB_SEL in the loop: the camera path parameter's last
  bit). `CPageBarracks::ShowCategoryInfo` and `CPeriscopeKeys::Draw` keep the original's stream on the vanilla
  path after section 1 (only the hook's branch / a constant load added), not emulated. `CAxisRotation::Action`
  is x87-equal after section 1.
* **Found by the audit of 2026-11-30, restored on 2026-12-01 (F-EXE-01):** `MenuLabel::GetTipAlpha` 0x4ce1c0
  (A3-G2-22, `FixToolTipFadeIn`). 1.4b keeps the sum `fade + delay` in st0 (0x4ce1f6 `fld; fadd`, then `fcomp st(1)`
  and `fdivr`); ours stored it to a float first (`fstp dword ptr [esp]`), with the switch 0 and with `Enabled=0`
  as well, so the fade-in alpha differed in its last bits (0.2f + 0.5f is not a float). The sum is now a double
  local (menucontrols.cpp:554), which holds it exactly.
* **Found by the audit of 2026-11-30 / 12-01 and left (the user's decision, 2026-12-01): one last bit each, never
  visible.**
  * sh3.exe `CPageBarracks::Decay` 0x41df60 with `[HSie] OxygenSupply` or `RealisticRepair` on, against GWX
    (F-EXE-03). Both options off: ours is 1.4b's stream (0x41dfac `fmul 1/60; fsubr [ecx]; fst [ecx]; fcomp 0.0`;
    section 2). With an option on, ours stores the step to a float as the hook's argument (0x420783
    `fstp dword [esp]`, then `BarracksDecayStep`) where GWX's cave 0x63311f keeps it in st0 (`fdiv dword
    [0x63c000]` for the repair item, then `fsubr [ecx]; fst [ecx]`). The stored value differs from GWX's by one
    float ulp with a probability of about ulp(step) / (4 ulp(value)): 1e-5 .. 1e-3 per call while the value is
    much larger than the step, up to a quarter when they are of the same size (the end of a decay). An exact
    form would keep `step / f` in the caller (the hook returning the divisor).
  * EnvSim `MoonEquatorial` 0x10007ce0 (F-CORE-08). In the obliquity term the original takes T^2 from the x87
    stack (`fld st(2)`) and forms T^2 * T again (`fxch; fmul`), both at 64 bits; ours reloads T^2 and T^3 from
    their double slots (`fld qword` twice; T^3 is stored by an extra `fst qword` near the top). Nothing else
    differs. For war dates (T = -0.62 .. -0.54) the two terms differ by at most 3e-24 and 6e-24, which moves
    the obliquity by one 64-bit ulp in about 3e-6 of the calls and an output double (*ra or *dec, one ulp =
    1e-16 rad) in about 1e-3 of those: about 3e-9 per call at the game's precision. The caller turns them into
    float altitude / azimuth (ulp 1e-7), which the difference never reaches. Identical at 53-bit and 24-bit
    precision. (3000 emulated dates showed no difference, which is what that rate predicts; it does not show
    "no difference".) `StarPositions` 0x10007a00 has the same expression and matches.
  * SH3Controllers `BirdCtrl::UpdateFlock` 0x10001680 (F5-01, stage 1). The original keeps one product at 64
    bits (0x10001bb3 `fld [esp+0x48]; fmul st(1)` .. 0x10001be3 `fmul st(2)`; `fstp dword [esp+0x30]`); ours
    stores it to a double slot first (0x10001cc9 `fmul st(1)`; `fstp qword [esp+0x8c]` .. `fmul qword
    [esp+0x8c]`; `fstp dword`). One float ulp in about one evaluation in 2^29, the position of a seagull; equal
    in every emulated case's outputs (100 cases, three control words).
* **No practical effect, left:** Kernel `PointProjectionOnLine` (no shipped image calls it), SH3Sound `Map`
  (every caller stores the result to a float: proven equal, audit B #29).
* **The stage-1 residue without a cheap exact form:** the SH3Collisions precision exceptions (Constrain, Push,
  RayCollide, A3-COL-04/05/06), `amun_Torpedo::Update` (a FITTED register allocation of the whole function: 145
  differing x87 lines, the same as at eos; only its one-shot hull-bounce block differs, measured), the other
  A3-KES-06 rows, Kernel A3-KES-04/05, KNOWN-1/2, V-04. Each needs a reconstruction of its function's code shape
  (the P7 / P8 notes record the forms tried); they stay as documented in STABILITY_FIXES.md "Differences confirmed
  but not restored". SweptSphere, CollidePair, ImpulseBetween, ImpulseOnSurface and `unit_Airplane::vf35` were
  restored on 2026-11-30 (section 2).
* **`CTerrainCollider::Collide` 0x10014bf0 (A3-COL-09), reduced, not exact (2026-11-30):**
  * Restored: the ray-length test's sum `(d1 d1 + d0 d0) + d2 d2` (unparenthesised, cl summed
    `(d2 d2 + d0 d0) + d1 d1`: another grouping, not only another order; that part of the x87 stream is now the
    original's), the ellipsoid's inverse square root on a by-value copy (`TcInvSqrt`: the original keeps q
    unrounded for `y * y * q`), and the static-object push: the scaled normal stored in m and the rows with the
    original's grouping, z stored first.
  * Measured with fpmeasure `col2.py collide 4000` (ellipsoid and terrain paths, the same cases as the
    measurement): cases with any differing float 26.8 % -> 12.6 % at 64 / 53-bit, final outputs 15.2 % -> 11.2 %
    (the size unchanged: up to 7.6e-6 units); 0 at 24-bit; no branch difference before or after.
  * Left:
    * the static-object push still keeps m[0] (normal[0] * depth) unrounded where the original reads the stored
      float. That path is not exercised by the harness (g_StaticObjects is 0 there); after the change it
      differs in a subset of the values it differed in before (two of the three scaled components now rounded as in the original);
    * the ellipsoid's projection tail: the original stores `k * n[1]`, `k * n[2]`, `d[2] - k * n[2]`, `e[0]` and
      `e[2]` as floats and keeps `e[1]` unrounded; ours keeps all of e in registers. The same kind of x87
      allocation as m[0], for which no source form was found (a pointer helper for the rotation, a scaling helper
      and the statement order left cl's choice unchanged); the tail itself was not attempted.

## 4. The tools and the tests

* `re/tools/emucheck.py`: `--fpcw std` (STANDARD_FPCWS = 0x037f, 0x027f, 0x007f; a comma list works too),
  `EMUCHECK_FPCW` (overrides every run's precision, for a harness without an option); `--stab-off` /
  `EMUCHECK_STAB_OFF=1` (our [Stability] statics and sh3.exe's g_cp options 0, their zero reads not compared;
  the switch helpers and the cp::hooks calls of an older build return 0 and are dropped from the call traces);
  sh3.exe functions can be emulated (`--image sh3exe --original vanilla\sh3.exe.vanilla`: the stub regions
  move above the image).
* The FUNC-EQ harnesses (re/archive/experiments/p1 .. p12, kcompose, eosB, cpdll): every list of precisions that was
  0x027f / 0x007f is 0x037f / 0x027f / 0x007f (their `both` now means the three). A harness that runs
  emucheck's default precision is re-run at 64-bit with `EMUCHECK_FPCW=0x037f` (or `std`), and on the
  functional build with `EMUCHECK_STAB_OFF=1`.
* `re/tools/x87cmp.py`: the x87 stream of one function against the original's (or `--all`, every function of
  the re/progress reports against a build folder: the audit's fpcmp.py).
* `re/experiments/fpmeasure`: the float measurement harness of 2026-11-30 (fpm.py's docstring: the scripts, the
  environment FPM_BUILD / FPM_DLLS / FPM_COL_NEW / FPM_SIM_NEW). Each run prints per precision the cases with a
  float or state difference, the ulp statistics and the odd path pairs (branch differences).
* `re/tests/test_float_restore.py`: the initializer tables; the x87 streams of section 2 (equal, or the
  original's kept with the recorded number of fix lines; SweptSphere equal); emucheck `--stab-off --fpcw std` of
  eight functions; the P9 harness (Init, KGunNet) at the three precisions; `test_measured`: fpmeasure runs of
  SweptSphere, CollidePair, ImpulseBetween, ImpulseOnSurface and vf35 (random states and ties), each 0 different
  at the three precisions. `SH3_FP_BUILD` = a build.cmd output to test, else
  the images are built.
