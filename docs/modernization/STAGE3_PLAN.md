# Stage 3 plan: the VS2022 toolchain, x86 then x86_64

Written 2026-11-27, before any stage-3 work. Nothing here is started; it records what was agreed so that
stage 3 begins from a plan rather than from memory.

## The roadmap this belongs to

1. All DLLs and plugins from source (done: tag `v1.3`, branch `SH3-Premodernization-Precrashfix`).
2. Stability: the original game's crashes, hangs, corruption and leaks, and the switchable gameplay fixes
   (branch `SH3-Premodernization`, docs/stability/).
3. **The toolchain moves to Visual Studio 2022**: first a pure x86 port with unchanged behaviour, then
   x86_64 builds alongside x86 (this document).
4. A new renderer (DX11 first, possibly Vulkan later) on the modern toolchain.

## Decisions

- **Branch off, not a rebuild from scratch.** `SH3-Modernization` is created from the tip of
  `SH3-Premodernization` when stage 2 is finished. The reconstructed sources, their `// FUNCTION:` addresses,
  the BUG_AUDIT ids and the history are what stage-3 debugging relies on ("this differs from the original at
  0x...."); a clean branch would cut those links and re-copy the same files.
- **The end of stage 2 is tagged** (proposed `v2.0`) and `SH3-Premodernization` stays as the behaviour reference
  that stage 3 is compared against.
- **"Clean" means a cleanup pass on the new branch** (3b below), in its own commits, separate from the port and
  from any behaviour change.
- **x64 saves must stay loadable by x86 builds, and x86 saves by x64 builds** (user decision 2026-11-27). The
  save files of every build, x86 or x64, have the same bytes. Consequences in 3c.

## 3a: x86 on VS2022, behaviour identical to v2.0

- New project/build files for VS2022 (v143 toolset), x86 only; the VC7.1 build of `SH3-Premodernization` stays
  untouched. VS2022 is the target because it is what the user has installed (decided 2026-11-27); a later move to
  VS2026 is a toolset update within the same MSVC line and runtime (vcruntime140), not a port.
- Pin the exact compiler version (MSVC toolset 14.3x.yyyyy) in the build files and check it at build time: code
  generation, and floating-point results in particular, can change between compiler updates, and stage 3
  compares behaviour against v2.0, so every machine that builds must use the same compiler.
- `/arch:IA32` (x87 floating point, as VC7.1): keeps the simulation's floating-point results, which multiplayer
  and the save replay depend on (a load replays the message log; the simulation must come out the same).
- Keep D3D9, keep the inline `__asm` (x86 VS2022 still accepts it).
- **All 27 modules and sh3.exe switch runtime together**: MSVCR71/MSVCP71 to the current CRT/STL. The plugins
  pass STL objects and `new`/`delete` across module boundaries, so old and new modules cannot be mixed. All 27
  are ours, so this is one switch, not a compatibility problem.
- Expect and fix: code VC7.1 accepted that VS2022 rejects (two-phase name lookup, `for`-scope, implicit `int`,
  string-literal constness, `throw()` specs, STL extensions, `<iostream.h>`-era headers); warnings at /W3.
- **Proof of equal behaviour**: the native test suites; save/load comparisons (the same save loaded in v2.0 and
  in the 3a build gives the same state after N seconds); deterministic replay of recorded sessions (`.rep`)
  compared message by message; the communitypatches.ini options and the `[Stability]` switches unchanged.

## 3b: cleanup

Remove what exists only to make VC7.1 reproduce the original bytes. None of it has a purpose under VS2022:

- emission-order devices: the `FITTED` spellings that exist for code placement, the `PV_Late()` /
  `RM_Late2()`-style empty inlines, the naked `FittedIcfNode` nop functions, the PCH-placement arrangements of
  the StdAfx files (docs/FITTED_AND_UNMATCHED.md lists them);
- linker devices: `/FORCE:MULTIPLE` for CrewAI's inline copies, the alias fillers, the recipe import libraries;
- tools of the byte-identical line: `build_cp.py`, `build_sh3exe.py`, `stabcc.py`, the relink tests, the
  match/layout tooling of `re/` (moved to an archive folder rather than deleted: the reconstruction can be
  repeated from `v1.3`).

Each kind of removal is its own commit; the 3a comparisons are rerun after the cleanup.
The work plan, with the proof levels and the order of work: `docs/cleanup/CLEANUP_WORKPLAN.md` (moved here from
SH3-Premodernization-Cleanup on 2026-12-08: the cleanup is done on this branch, against the VS2022 SSE2 build).

**The save system (added 2026-11-29, the user's decision; STAGE3A_WORKPLAN.md decision 1 and section 6.4).** A save
holds the message history, and a load re-runs the mission engine, which must decide bit for bit as the saving build
did; that is why the VS2022 build cannot load v2.0 saves (clean break: no v2.0 / vanilla save compatibility). 3b,
after the fixed offsets have become member names and before 3c, replaces the re-derivation with a **state snapshot**:
at save time every mission object the load would rebuild (units, groups, random-group instances, objectives,
triggers, events) with its network ID, its position as exact bits, its waypoint state, the random generators' state
and the mission clock, each field written explicitly by name with a fixed width; on load the objects are rebuilt
from it with their IDs bound through `CIDManager::SetObject`. Step one is research: everything a load re-derives
today (`SimDataIDs.log` shows the mission-object side). Then the x86 and x64 builds load each other's saves without
depending on each other's float results. A converter for old saves (an x86 build replaying an old save bit-exactly
once and writing the new format) is a possible later tool. The new format carries a checksum (2026-12-16, the
user's decision: the replay format's missing checksum, TEST_DECISIONS item 12, is left to this save system).

**The float model (added 2026-11-29, the user's decision): the x86 build moves to SSE2 in 3b**, so that the x86 and
x64 builds compute the same results (saves, and possibly multiplayer between them). Why and what was found:
STAGE3A_WORKPLAN.md 6.3 to 6.5 (VC7.1 / x87 kept temporaries in 80-bit registers where the compiler happened to;
every difference between the builds starts there). It is a behaviour change, so it is its own step with its own
comparison run, after the cleanup and before 3c. Its parts:
- `/arch:SSE2` (x86) with `/fp:precise`, no FMA contraction (`/fp:contract` off, no `/arch:AVX2` FMA), never
  `/fp:fast`; checked by the toolchain pin as the other flags are;
- **our own math library** compiled into every module (a permissively licensed fdlibm-style implementation; no
  GPL / LGPL), used for `sin`, `cos`, `tan`, `atan2`, `asin`, `acos`, `exp`, `log`, `pow`, `fmod`, ...;
  `/Qfast_transcendentals` removed. The UCRT's functions are not guaranteed to agree in the last bit between x86
  and x64, nor between Windows versions. **Choosing it** (agreed 2026-11-29): candidates **musl's libm** (one MIT
  licence, self-contained C; the Rust `libm` crate is a port of it) and **OpenLibm** (the Julia project's standalone
  extraction of FreeBSD msun, with tests; mostly BSD / ISC, per-file licences; only its portable C files, not its
  x87 / arch assembly); FreeBSD msun itself only through OpenLibm (it needs the FreeBSD tree). Steps: (1) list the
  math functions the game calls, `float` and `double`; (2) build them from both candidates with VS2022 for x86
  SSE2 and x64 with our flags; (3) check that they compile cleanly under MSVC, every file's licence, bit-identical
  x86 / x64 output over millions of inputs (the WP8 harness), and accuracy against **CORE-MATH** (MIT, correctly
  rounded: one possible answer per input, also a source for single functions where coverage allows); (4) vendor the
  winner as a pinned file set under `vs/thirdparty` (as libvorbis), built by our own projects. If both pass: musl
  (one licence, simpler code); if musl fights MSVC: OpenLibm;
  **Status (2026-12-08): musl chosen (the user's decision) and in the build.** Steps 1-2: both candidates built
  with VS2022 for x86 SSE2 and x64 (shims only, sources unchanged); both bit-identical x86 / x64 over 36 million
  inputs each once the library returns in xmm0 (`__vectorcall`; a `__cdecl` return through st0 let MSVC round some
  float results twice), the UCRT not; musl's and OpenLibm's own float functions only faithful (up to 19% of
  results 1 ulp off), so the float functions are the double ones rounded to float (no disagreement between two
  such references over 40 million inputs). The accuracy check against CORE-MATH (step 3) is still open. Step 4:
  `vs/thirdparty/musl` (sh3libm.vcxproj, the 25 musl files pinned in re/tools/data/third_party.json), forced
  `vs/shared/sh3_math.h` (function-like macros to `lm_*`), `/Qfast_transcendentals` removed, `vs/check_math.py`
  (every image: no CRT math, no x87 transcendental but libvorbis's and the static CRT's printf), re/tests/test_libm.py.
  **Status (2026-12-08): the images are `/arch:SSE2`** (sh3.common.props, toolchain_check.h requires it). The x87
  build kept every temporary at 64-bit precision (DoFrame: `_controlfp(_PC_64)`); SSE2 rounds each float step. **The
  user's decision: accept the SSE2 float semantics** (the last-bit drift is what makes x86 and x64 equal); restore a
  1.4b result with `double` intermediates only where a test or the comparison run shows it changed. Done for three:
  `AtLeastOnceOf` (H.sie's x87 `fld1; fsub`), `sFloatArrayController::Reset` (the quantisation into shorts),
  `sBiCubicEvaluator::EvalY` (was beyond K7's 1e-5 bound). Kernel K7 (35 functions x 40 cases against the emulated
  original): x87 1168 exact / 230 close / 2 within the 3a bound, SSE2 884 / 508 / 8, no failure;
- the x87 inline asm (the `fld`/`fistp` rounding helpers, the community-patch caves) replaced by C++ with the same
  round-to-nearest-even, used by x86 and x64 alike; **Done (2026-12-08):** the only x87 inline asm left was
  CPEnvSim.cpp's `RoundNearest` (`fld` / `fistp`), now `_mm_cvtsd_si32` (MXCSR to nearest; out of range 0x80000000 as
  fistp); the community-patch caves are C++ already (CPHsieCore's `RoundNearestEven`); the other `__asm` blocks
  (Kernel `copyoverlap` / `shiftright`, the FITTED ICF nodes, SeaFFT) are integer code. The x87 code still in the
  images is compiler-made: a float / double return value arrives in st0 (the x86 ABI) and cl may finish the
  expression there (`x / GetTimeCompr()`: `fdivr`), at the precision of the x87 control word. **The user's
  decision (2026-12-08):** the VS2022 build sets that precision to 53-bit (`SH3_X87_PC`, FloatState.h: DoFrame and
  EnvSim's `JulianDay`, the two places the original sets 64-bit), so those operations round as SSE2 and x64 do
  (but near overflow / underflow); VC7.1 keeps 64-bit. In 3c x64's `_controlfp` takes no `_MCW_PC`: guard both lines;
- `ftol_compat` reconsidered: under SSE2 a cast is `cvttss2si` (out of range: 0x80000000), VC7.1's was the low word
  of a 64-bit conversion (`(int)3e9` = -1294967296, which `Kernel.cpp:52` relies on); keep the VC7.1 semantics as an
  explicit helper where the code depends on them;
  **Measured (2026-12-08, cl 19.44, every cast type):** x86 `/arch:SSE2` and x64 give the same results for every
  cast and value; against VC7.1 only `(int)` (NaN / Inf / beyond 2^63: 0 → -2147483648; 2^31..2^63: the low dword →
  -2147483648) and `(short)` / `(char)` (beyond the int range: the low bits → 0) differ; `(unsigned)`, `(__int64)`,
  `(unsigned __int64)` are equal (with the default `/fpcvt:BC`; `/fpcvt:IA` would change `(unsigned)`). **Finding
  the dependent sites first (the user's decision):** `[Debug] FtolLog` in ftol_compat.cpp logs every call site of an
  `(int)` / `(short)` cast that gets such a value (FtolLog.log, `vs\ftollog_report.py` by function,
  re/tests/test_ftol_log.py); a play session and the test suites with it on give the list, before the switch.
  **Result:** one site in a GWX play session, `CLocations::Load` (Locations.cpp), from two data typos in GWX's and
  OneAlex's Locations.cfg (Augusta and Monfalcone `Lat=37212231`): both builds file them under a key no terrain cell
  has, so neither places them; no helper needed. Under SSE2 the x87 helpers are still called for a value on the x87
  stack (`(int)floor(x)`: sh3.exe CommunityPatches / PageBarracks, EnvSim SEnvMgr, SH3Collisions StaticObject) and by
  libvorbis: ftol_compat stays and keeps VC7.1's results there; x64 will differ for out-of-range values (3c);
- the SSE control register (MXCSR: flush-to-zero / denormals-are-zero off, round to nearest) set at the start of
  every frame, as `DoFrame` sets the x87 control word today (drivers, overlays and D3D wrappers in the process can
  change it); **Done (2026-12-08):** Modernization/FloatState.h `SH3_FRAME_MXCSR()` (0x1F80) on DoFrame's
  `_controlfp` line (Main.cpp), re/tests/test_float_state.py;
- the WP8 tools rerun: the differential harness gets the SSE2 x86 build and, in 3c, the x64 build as columns; the
  target is bit-identical x86 and x64 results. **Run (2026-12-08, b52efa6f):** 276 functions, 214 PASS (103
  listed exceptions), 2 known, 60 FAIL against the 3a rules: SSE2 last-bit drift, the 3a mechanisms (sea-grid cells,
  weather period / rebuild, aircraft on route), inputs beyond the int range, the MSVCR71-vs-musl CRT tables. One
  game difference found and fixed: `JulianDay`'s century years. **Pass rules (2026-12-08):** run_diff.py BUDGET_3B (the measured SSE2 maxima, rounded up, with their reasons,
  merged into 3a's) and four KNOWN_DIFF entries (int conversions of inputs beyond 2^31 only): 270 PASS (155 listed
  exceptions), 6 KNOWN DIFF, 0 FAIL.
  **Drift left as it is (the user's decision, 2026-12-08):** no pass of double intermediates over the hot spots.
  **If play or a later comparison shows behaviour diverging too much from 1.4b,** add double intermediates
  there first: the places where the run shows the drift amplified are cancellation (`sBiCubicEvaluator::SetTriangle`,
  `ComputeFaceNormal`, the sensor rates near the detection limit), thresholds that flip decisions (`WaveHeight`'s
  sea-grid cells, the weather timers) and iterated motion steps. The method: compute the expression in `double` and
  round to float only where the original stored to a float slot (the `volatile` FITTED notes, else the original's
  code), as done for `EvalY`, `AtLeastOnceOf`, `sFloatArrayController::Reset` and `JulianDay`.
  **First case from play (2026-12-15, 66a611bd):** M (radio room) from the periscope froze the VS2022 screen.
  `sCamera::SetParameters`' z offset `(1 - q) * zfar`, q = zfar / (zfar - znear), with q rounded to float: at
  znear 0.03 / zfar 2200 (the periscope's optics restoring the scene camera) -0.03016 instead of 1.4b's -0.0300004,
  more than the margin `DrawBitmap` keeps its 2D quads in front of the near plane (zNear * 1.0015), so every menu
  quad was clipped. Fixed with q in double. Why no test saw it: the K7 differential harness covered only free math
  functions with inputs in +-[0.125, 8), V1 compares VS2022 with itself, V2 VC7.1 with 1.4b, V3 never changes views.
  **Audit of the pattern (2026-12-15):** the near / far users (sh3.exe, EnvSim, Particles, SH3Controllers, camera,
  Kernel), the `(1 - x) * y` and `x / (a - b)` forms and the float equality tests against non-zero constants in
  the rendering, menu and simulation code. Only the projection offset amplifies an SSE2 rounding past a margin. The
  other near-plane margins (`PageEffects` and scene fade quads, `Hydro` bitmap at zNear * 1.001, `WaterObject` at
  1.0015) only depend on that offset and are fixed with it; the shader projections built from `projZ` /
  `projZOffset` (Clouds, ShipWakeRender, FastParticleGenerator, BumpMap, WaterObject; Terrain already in double as
  1.4b) sum to about t - znear, cancelling only at the near plane (last-bit depth); the interpolations divide
  differences of loaded floats (exact in both); the equality tests compare values set or snapped exactly (tank levels
  to their order, `m_hullIntegrity` lastHull / hull * 100 = 100 exactly when undamaged).
  **Tests (2026-12-15):** src/tests/Kernel/run_cam_tests.py (run_all rows `Kernel CAM`, `Kernel CAM inv`): the
  original's `SetParameters`, `SetZRange`, `ProjectToViewport`, `ViewportTo3D` and `Projection` emulated against
  ours on realistic cameras (znear 0.01..2, zfar 1..20000 log-uniform, 0.03 / 2200 and 0.0225 / 15 fixed), and
  invariants over 845 (znear, zfar) points: the 2D-quad depth (zNear * 1.0015) in front of the near plane, zFar's
  depth at most 1, projZ / projZOffset within 4 ulps of the double reference, the viewport round trip; the pre-fix
  formula must fail them (it does: 763 of 845 points, and the real revert fails the differential in 70 of 150
  cases). They found `SetZRange` (same form, 1.4b keeps b on the x87 stack; no caller in the game's images) off the
  same way (0.03 / 2200: -0.03016): b in double too. Limit: the original is emulated at the 53-bit x87 setting.

## 3c: x86_64

- **Inline asm** has no x64 form: the x87 rounding helpers (`fld`/`fistp`), the naked functions and the
  community-patch caves get C++ or intrinsic versions with the same rounding (round-to-nearest-even of
  `fistp`, not C's truncation).
- **libvorbis 1.0 → 1.3.7** — **done 2026-12-17** (commits 6e09148b, 0917ff42; tests 301d20a2, b0f45ff4):
  libogg 1.3.6 and libvorbis 1.3.7 pinned (third_party.json, xiph's SHA-256s) and built by both toolchains; the
  real `vorbisfile.h` (SoundReaders.h; every ov_* call keeps its meaning: ov_open_callbacks, ov_info, ov_pcm_total,
  ov_read(4096, 0, 2, 1), ov_raw_seek, ov_clear); VS2022 x86 forces `vs\thirdparty\vorbis\vorbis_ftoi_sse2.h`
  (os.h's SSE2 `vorbis_ftoi`), so libvorbis takes the common flags and check_math has no libvorbis exception. With
  it the user replaced the mpglib port by dr_mp3 0.7.4 (MIT-0) and LAME 3.96.1 left the build. Comparison
  (`src\tests\Sound\run_ogg_compare.py`): 20,833 distinct OGGs of Steam, GWX and OneAlex, none rejected by one
  version and played by the other, equal channels / rate / ov_pcm_total, PCM within 1 LSB; 37 speech files where
  1.0 returned 91-917 zero samples past ov_pcm_total and 1.3.7 stops there (accepted by the user 2026-12-17: up to ~20 ms less trailing silence; the test allows exactly that pattern). A file with no valid MPEG frame no longer opens (1.4b opened it with stale header data and played up to 9 KB of noise; accepted by the user 2026-12-17).
  MP3 (`run_mp3_compare.py`, Gramophone1.mp3 against the emulated 1.4b): equal sample count, max 3 LSB.
  The plan as decided 2026-12-08: 1.0's `lib/os.h` converts samples with MSVC inline
  asm (`fld` / `fistp`) on every `_WIN32` build, so it does not compile for x64; 1.3.7's has an SSE2 path for MSVC
  x64 (`_mm_cvtsd_si32(_mm_load_sd(&f))`), the memory-safety fixes of the 1.3.x releases (mods ship their own
  OGGs), still needs only libogg >= 1.0 (a libogg update optional) and keeps Xiph's BSD-style licence. Its 32-bit
  MSVC path is still the x87 asm: x86 keeps that (audio only, no game state) or gets a forced-include
  `vorbis_ftoi` on `_mm_cvtsd_si32`. Both builds then take the common flags (`/arch:SSE2`, no
  `/Qfast_transcendentals`), which ends check_math's libvorbis exception and libvorbis's use of ftol_compat.
  Steps: pin the package (third_party.json, SHA-256, licence); check Sound.act's use of the library (the
  vorbisfile API only, or 1.0's struct layouts); decode every OGG of vanilla, GWX and OneAlex with 1.0 and 1.3.7
  and compare (sample counts equal, PCM within last bits; 1.3.7 rejects some malformed streams 1.0 played).
- **Floating point**: x64 uses SSE2, as the x86 build does since 3b (decided 2026-11-29, done 2026-12-08: one float
  model for both, `_PC_53` for the x87 returns of x86). Multiplayer and replays between an x86 and an x64 build
  can still diverge where the two compile an expression differently (x86 returns floats in st0); 3c checks it.
- **Saves stay identical between x86 and x64** (the decision above):
  - every struct that is written to or read from a save, a career file or a data file gets explicit fixed-size
    fields (`int32_t`, `uint32_t`, no `long`, `size_t`, `bool` or enum of unspecified size, no pointers) and an
    explicit packing, with a size/offset assertion per field that both builds check;
  - pointer fields of serialised structs (where a struct with a pointer member is written whole, the pointer's
    32 bits end up in the file today) are written as 32-bit ids or offsets, never as the pointer;
  - the message stream (MessageNet: the `.sav` / `.isf` / `.rep` content is the serialised messages) writes
    each field with an explicit width; any message that serialises a raw struct is converted the same way;
  - H.sie's crew-record-1 layout and the other community-patch save data keep their byte layout;
  - a test loads the same save set in the x86 and the x64 build and compares the loaded state, and a save made
    by each build is loaded by the other (with 3b's snapshot saves: a load no longer re-runs float decisions).
  The places found during stages 1 and 2 are listed in the stage-2 docs (fixed-offset views, raw struct I/O in
  saves and data files, pointer fields in serialised structs, inline asm, the 32-bit D3DX9 static library);
  stage 3c starts with an audit that completes that list.
- **Interfaces between modules**: `CPLiveState` and `CPPluginOptions` (CommunityPatches/CPInterface.h, fixed
  offsets), the `ENG_ASSERT_SIZE` layouts, the exe exports. They hold pointers, so their layout differs per
  architecture by necessity. That is allowed because no x86 module ever talks to an x64 one, but each is
  asserted per architecture.
- **Third-party code**: the D3DX9 static library (an x64 D3DX9 exists; check behaviour), the Sound.act
  third-party archives, the ubi.com GameService networking. Each needs a 64-bit replacement or rebuild;
  checked first, before the port work, so a missing one is known early.
- x86 builds continue to be built and tested alongside x64 from 3c on.

## Known items for the port (collected during stage 2)

- `sh3commands/StabFmt.h` StabFmtNeed models VC7.1's printf; the VS2022 CRT also knows `ll`, `z`, `j`, `t`, `%F`, `%a` (A2-EXE-12 follow-up).
- `Mission/CampaignRadioMessages.cpp` reads `fp->_flag & _IOEOF` (the original's code): `feof` in VS2022 (the FILE structure is opaque there).
- The buffers SSE code uses with movaps are `__declspec(align(16))`; with SSE2 code generation the compiler may emit aligned loads elsewhere too, so keep the alignment declarations.

- `SH3Sim/SubTorpedoSys.cpp`: the tube index of the tube messages is stored in a `bool` member (m_b38); VS2022 may normalise a bool on read: give the message a `signed char` field (A3-REV-09).
- `Stability.h` declares `StabFileExists` extern "C" while `StabFile.h` defines it static (A3-FIX-04): C2375 under /permissive-.

## Not in stage 3

- The new renderer (stage 4). Stage 3 keeps D3D9 for both architectures.
- New features. Stage-3 changes are toolchain, cleanup and portability only; behaviour changes go through
  the stage-2 rules (a switch, documented) on whichever branch is current.
