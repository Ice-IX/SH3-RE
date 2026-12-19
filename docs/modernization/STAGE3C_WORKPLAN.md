# Stage 3c work plan: the x86_64 build

Branch: **SH3-Modernization-x64** (created 2026-12-17 from SH3-Modernization at b9e1b19b). The stage plan is
STAGE3_PLAN.md section "3c: x86_64"; this document is the work order and the decisions taken for it.

## 1. Decisions (the user, 2026-12-17)

| # | Question | Decision |
|---|---|---|
| D1 | Saves between x86 and x64 | Start the port without the snapshot save system. x86 has used SSE2 since 3b, like x64, so the replay saves may already load across architectures: tested early (X6). The snapshot system (STAGE3_PLAN 3b) is built only if they diverge |
| D2 | `VoiceCommand.dll` (32-bit only) | Unavailable on x64, with one log line. It is off by default (`[SETTINGS] VoiceCommand`) |
| D3 | Mods that ship their own 32-bit `.act` / `.dll` | The x64 game skips them and logs each skipped file; the README says such mods need the x86 build |
| D4 | Multiplayer between x86 and x64 builds | Not a goal: same build only, as today |
| D5 | The menu movie on x86 | x86 keeps RAD's `binkw32.dll` |
| D6 | The menu movie on x64 without FFmpeg | A black menu background, one log line, a README hint to the download script |
| D7 | Getting FFmpeg | The user downloads it: a PowerShell script in `dist` (run by the user, never by the game) fetches the newest **9.x** `win64-lgpl-shared` build from BtbN (github.com/FFmpeg-Builds/FFmpeg-Builds), checks it against the SHA-256 GitHub publishes for the file, and copies only the DLLs the loader needs next to `sh3.exe`. We do not redistribute FFmpeg (no LGPL obligations now; if that changes: the exact source tarball as a release asset, the LGPL notice and texts) |
| D8 | Installing x64 | One architecture per game folder: the x64 package replaces the x86 files (`Kernel.dll`, the `.act` plugins etc. have the same names in both builds) |

Skipped by the user: an in-game V3 of C11/C12 before the port.

After the audit (X64_AUDIT.md, its open questions; the user, 2026-12-17):

| # | Question | Decision |
|---|---|---|
| D9 | `Message` / `CreateInstance` to pointer-sized types | One commit across all modules (a base and its overrides must change together); `uintptr_t` / `intptr_t` only, never `ULONG_PTR` / `DWORD_PTR` / `LONG_PTR` (they mangle differently on x86). Proof: x86 V1 codegen-only, exported names equal |
| D10 | `ENG_ASSERT_*` layout checks | The checks of in-memory structures become x86-only; save, network and mod structures keep architecture-neutral checks; the interfaces between our own modules (CPInterface.h etc.) are asserted per architecture |
| D11 | The menu page stand-ins (`SH3/MenuPages.h`) | Factory functions in the page files; the opaque x86-sized byte arrays go (x86: codegen-only) |
| D12 | x64 warnings | The pointer-truncation warnings (C4311, C4312, C4302, C4826) and C4263 / C4264 (an override that no longer overrides) are errors in the x64 configuration |
| D13 | Float-to-int of out-of-range values (`(int)3e9`: x86's ftol gives -1294967296, x64 0x80000000) | A shared helper that gives x86's result on both architectures |
| D14 | The 27 C4263 / C4264 lines X2 found (a member hiding a base virtual by name; identical on x86) | Both warnings stay errors (C4263 is what catches an override that missed the D9 signature change); X3 reviews each line and marks the deliberate ones with a local, commented `#pragma warning(suppress)` |
| D15 | x64 image bases | Above 4 GB with ASLR (`/DYNAMICBASE /HIGHENTROPYVA`) so a pointer cut to 32 bits fails at once in testing; x86 unchanged |
| D16 | The three re/tests failures in the main checkout (test_build_kernel, test_emucheck ToRadAngles, test_kernel_load ComputeFaceNormal) | Investigated before X3 |

## 2. The menu movie (Bink) on x64

- The only Bink file the game plays is `data\Movies\BackGrnd\Back1.bik` (movietex, the menu background): Steam
  "BIKi" 256x256 25 fps 1619 frames, GWX "BIKi" 256x256 25 fps 6968 frames, both without audio. The intro, logo and
  Naval Academy films are `.wmv` (Windows plays them; no x64 problem).
- An own decoder was not possible within the provenance rules: the public descriptions lack the tables and the
  coefficient coding (branch `x64/bink_decoder`, a75e3999, `docs/modernization/BINK_DECODER.md`). That branch has the
  reference: `src/tests/movietex/bink_ref.py` runs `binkw32.dll` in unicorn (never natively) and per-frame hashes
  of both files. Correction to its notes: RAD's buffer is R, G, B, A byte order (A = 0), bottom-up.
- **FFmpeg, loaded dynamically, user-supplied (D7).** The loader uses only long-stable functions (open, read
  packets, decode, convert) and that major version's DLL names (9.x: `avformat-63`, `avcodec-63`, `avutil-61`,
  `swscale-10`); a new major version is a deliberate step (rerun the comparison, bump the script and the loader).
  The colour conversion is FFmpeg's default (the user's choice (a), 2026-12-17): RGBA, rows flipped to RAD's order.
- **Comparison with RAD** (every frame, `binkw32.dll` under unicorn against FFmpeg's default conversion):

  | FFmpeg | File | Frames | Identical | Max difference per channel | Values off by > 2 |
  |---|---|---|---|---|---|
  | n8.1 (BtbN, lgpl-shared) | Steam | 1619 | 0 | 3 | 1 of 318 million |
  | n8.1 | GWX | 6968 | 4 | 9 | about 28,000 of 1.37 billion |
  | n9.1 (BtbN, lgpl-shared) | Steam / GWX | | | | the same histograms as n8.1, value for value |

  RAD's RGB is a pure function of FFmpeg's decoded Y/U/V at each pixel over all 8587 frames (no conflict), so the
  decoded images match; only the YUV-to-RGB conversion differs (RAD's blue is exactly `(4769*Y + 8192*U + k) >> 12`;
  red and green round in a way not fitted). BtbN's builds are LGPLv3 (they enable version 3).

## 3. Work order

| Step | What | Proof |
|---|---|---|
| X1 | **Audit, read-only in effect:** an x64 configuration of every project, compiled with the pointer-truncation warnings (C4311, C4312, C4302, C4244 on pointers, C4267) listed per module; inline asm, `_controlfp` precision calls, `long`/`size_t` in serialised structs, the layout table's x64 column (src/tests/layout/LAYOUT_TABLE.tsv), the third-party list. Output: a per-module list of sites | the list: **X64_AUDIT.md** + X64_AUDIT_SITES.tsv (done 2026-12-17, branch x64/audit) |
| X2 | **Build system:** the x64 platform in the generated projects and the toolchain check (today it refuses Platform ≠ Win32), output to its own folder, the x64 third-party libraries (libogg, libvorbis), `d3dx9.lib` x64, run_all with an x64 option. The x86 build stays unchanged | x86 images equal before/after (**done 2026-12-17**, branch x64/build: section 5) |
| X3 | **Port, module by module** in dependency order (Kernel, MessageNet, FileManager, Utils, ... sh3.exe): the `Message(int, unsigned int, unsigned int)` interface to pointer-sized types (`uintptr_t` / `intptr_t` are `unsigned int` / `int` on x86, so x86 code and exported names do not change), pointer fields kept in ints, inline asm to intrinsics with the same rounding, `_controlfp` guards, serialised structs with fixed-width fields. The movietex FFmpeg loader (section 2), D2, D3 | x86: V1 codegen-only after every commit; x64 compiles; the layout tests on both. **Round 1 done 2026-12-18** (D9, D10, D15, the six base modules link: section 6) |
| X4 | **Tests on x64:** run_all with an x64 column for the native suites (the emulator suites against the original stay x86); the function differential harness with an x64 column against our x86 (target: bit-identical) | suites. **Done 2026-12-18** (branch x64/port3, section 9): 26 X64_SUITES, Diff x64; open: the 48 x87 float-chain functions (user decision), the full run_all rerun |
| X5 | **First runs (the user):** start, menus, museum, new mission, combat, save and load own saves; crash dumps on x64 | user runs |
| X6 | **Cross-architecture (D1):** a V3 of x86 against x64 from the same new mission; then saves x86 to x64 and back | V3 + loads |
| X7 | **Shipping:** both builds in `dist`, the FFmpeg download script (D7), README / BUILDING / NOTICE, the skipped-DLL log (D3) | |

## 4. Known items (no decision needed)

- On x64 the DXT texture compression gives slightly different textures than on x86 (it depends on the x87 precision
  word; docs: the texture investigation in memory / LOAD_TIMES.md follow-up).
- D3DX: `d3dx9_43.dll` exists for x64; `Lib\x64\d3dx9.lib` is already extracted by `vs\setup\dxsdk_jun10.py`.
- libogg / libvorbis 1.3.x, dr_mp3 and the musl-based math library are proven identical on x86 and x64.
- The ubi.com GameService is our own source.

## 5. X2: the x64 build configuration (done 2026-12-17, branch x64/build)

**What it is.** `sh3.sln` and every project (generated by `vs\gen_projects.py`; `sh3libm.vcxproj` by hand) have
Release|x64 next to Release|Win32. `build_vs.cmd -Arch x64` builds it into `build\vs2022\x64\Release`, `-Arch both`
both platforms; `-Target Compile` compiles every project without linking and without stopping at the first failing
project. Per platform (`SH3Arch` in `vs\Directory.Build.props`, `vs\props\sh3.common.props`): the x64 compiler
`bin\Hostx64\x64\cl.exe`, `MachineX64`, the Windows SDK / ATL / D3DX `x64` library folders (SH3CheckToolchain checks
them), libogg / libvorbis from `build_third_party.py --arch x64`; no `/arch` (SSE2 is x64's own), no `/Oy`,
`/fp:precise` as on x86; `ftol_compat.cpp` and `binkw32.lib` x86 only. Fixed bases and `/DYNAMICBASE:NO` are kept
(the linker accepts bases below 4 GB on x64; it may warn LNK4281: to revisit when the images link). **D12** is one
property, `SH3X64WarningsAsErrors` = 4311;4312;4302;4826;4263;4264 (`/we`, which also turns the off-by-default
C4263 / C4264 / C4826 on), x64 only. `run_all.py --x64` adds a VS2022 x64 column for the suites in its
`X64_SUITES` (so far `layout`, whose --vs2022 run already builds its x64 probes). D10 needs no plumbing: the layout
headers can test `_WIN64` (or `_M_X64`), which the x64 compiler defines; no define was added.

**x86 unchanged.** A full x86 build of the base (67a333c4) and of the X2 tree, compared image by image with
`re\tools\image_same.py --dirs` (link timestamp, checksum, PDB id masked): all 28 images the same (every x64 setting
is a condition on the platform).

**x64 compile status** (`-Target Compile`, every TU compiled on its own so that a failing one hides none). "As
configured": the layout assertions of the in-memory x86 structures fail and stop 379 TUs at the 100-error limit.
"Assertions as warnings": the same compile with `vs\x64\audit_asserts.h` forced in first (as the X1 audit did), so
each TU reaches its own errors:

| project | TUs | fail (as configured) | at the 100-error limit | fail (assertions as warnings) | of them by D12 only | by other errors | D12 lines | other error lines |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| anim | 2 | 2 | 1 | 2 | 2 | 0 | 17 | 0 |
| BezierWaypoint | 1 | 1 | 1 | 1 | 1 | 0 | 10 | 0 |
| CameraBehavior | 21 | 21 | 20 | 20 | 20 | 0 | 54 | 0 |
| CameraManager | 2 | 2 | 2 | 2 | 2 | 0 | 31 | 0 |
| DrawLib | 3 | 3 | 3 | 3 | 3 | 0 | 6 | 0 |
| EffectManagers | 8 | 7 | 7 | 7 | 7 | 0 | 10 | 0 |
| EnvSim | 20 | 19 | 13 | 19 | 18 | 1 | 27 | 2 |
| EventCamera | 2 | 2 | 2 | 2 | 2 | 0 | 56 | 0 |
| FileManager | 11 | 9 | 5 | 7 | 7 | 0 | 10 | 0 |
| Intro | 3 | 1 | 0 | 1 | 0 | 1 | 2 | 4 |
| Kernel | 16 | 11 | 11 | 11 | 0 | 11 | 73 | 137 |
| LipsSync | 5 | 5 | 0 | 5 | 5 | 0 | 17 | 0 |
| MessageNet | 5 | 5 | 0 | 0 | 0 | 0 | 0 | 0 |
| MissionEngine | 2 | 2 | 2 | 2 | 2 | 0 | 9 | 0 |
| movietex | 1 | 1 | 1 | 1 | 0 | 1 | 7 | 17 |
| Multiplayer | 53 | 46 | 14 | 46 | 45 | 1 | 70 | 2 |
| Particles | 2 | 2 | 2 | 2 | 2 | 0 | 12 | 0 |
| property | 1 | 1 | 0 | 1 | 1 | 0 | 26 | 0 |
| sh3 | 185 | 169 | 164 | 167 | 147 | 20 | 459 | 112 |
| SH3Collisions | 19 | 19 | 18 | 19 | 19 | 0 | 121 | 0 |
| SH3Controllers | 42 | 42 | 35 | 42 | 42 | 0 | 66 | 0 |
| SH3Sim | 37 | 37 | 37 | 37 | 37 | 0 | 363 | 0 |
| SH3Sound | 14 | 14 | 13 | 13 | 13 | 0 | 128 | 0 |
| SimData | 12 | 12 | 12 | 12 | 12 | 0 | 9 | 0 |
| Sound | 12 | 9 | 3 | 9 | 9 | 0 | 30 | 0 |
| StateMachine | 1 | 1 | 0 | 0 | 0 | 0 | 0 | 0 |
| StateMachineCtl | 8 | 7 | 7 | 7 | 7 | 0 | 26 | 0 |
| Utils | 15 | 12 | 6 | 12 | 12 | 0 | 20 | 0 |
| **total** | **503** | **462** | **379** | **450** | **415** | **35** | **1659** | **274** |

(sh3libm: 26 TUs, no error. Lines are counted per project, so a header line appears once in every project that
includes it.) Nothing links yet, as expected.

Against the audit: the 35 TUs that fail on other errors than D12's are exactly the X1 audit's 35 failing game TUs
(its 63 less the 28 `ftol_compat.cpp` copies, now left out), and every error line (1,327 distinct D12 lines, 224 other
errors, 48 hand-written size checks) is a row of X64_AUDIT_SITES.tsv, **except 27 lines of C4263 / C4264**, which
the audit did not enable: existing overloads that hide a base virtual by name, the same on x86 (not an x64 change),
e.g. `sTexture::Load(void)` / `sVertexProgram::Load(void)` / `sPixelShader::Load(void)` hiding
`sRuntimeInstance::Load(char *, int)`, `sCamera::Render(void)`, `CMenuMovie::Load(int, char *, int, int, int)`,
`SdMusic::Load(void)`, `StateMachineWrapper::Load(void)`, `cmdr_AIFight::Assign(wpn_Cannon *, ...)` hiding
`sController::Assign`, `CCountry::Save` / `Load` hiding `CTypeID::Save` / `Load`, `CPlaylist::Stop(unsigned,
unsigned)`, `SoundList::Reset(SoundListEntry *)`, and the defaulted move assignments of `CBoxZone` / `CSphereZone`
(SH3Collisions/SH3ZonesCtrl.h). X3 has to make them pass under D12 (a `using Base::Name;` in the derived class keeps
x86's code and names; or a local `#pragma warning` for the deliberate ones): open question for the user.

## 6. X3 round 1: D9, D10, the base modules (2026-12-18, branch x64/port1)

**Commits** (each one checked on its own; x86 proof in every message):

| commit | what | x86 proof |
|---|---|---|
| ab2a5065 | **D10**: `ENG_ASSERT_SIZE` / `_OFFSET` are the in-memory x86 layout, checked on x86 only (`sizeof(void *) != 4 \|\|`); `ENG_ASSERT_ARCH(value, x86, x64)` is checked on both: gameinfo.h's saved structures (equal on both), SIDNet, CPInterface.h (CPPluginOptions 0x64 / 0x64, CPLiveState 0x2000 / 0x2010, CPInterface 0x10 / 0x18). The hand-written checks of Replay.cpp / CPEnvSim.cpp likewise x86-only. layout/run_tests.py reads the three forms; the MenuPages / page size checks stay (D11) | 25 of 28 images identical; EnvSim, SH3Collisions, sh3.exe data order only (one V1 artifact listed) |
| 5d872460 | **D9**: `intptr_t Message(int, uintptr_t, uintptr_t)` (360 signatures), `CreateInstance` / Sound's `New` / `sRuntimeClass::Create` with `uintptr_t` (193), 174 caller casts | all 28 images byte-identical; V1 PASS; exported names unchanged |
| 83325c1c | **Kernel** compiles and links for x64 (below) | 27 of 28 identical, Kernel.dll included; sh3.exe data order only |
| 2b0c1bae | **property, FileManager, Utils** (MessageNet, StateMachine needed nothing past D9) | identical |
| b14c2a6a | **D15**: x64 bases 0x140000000 (sh3.exe) / 0x180000000 (DLLs), `/DYNAMICBASE /HIGHENTROPYVA`; the projects' fixed bases x86 only | identical |
| 22d5a7c3 | x64 fixes found by the x64 tests and the view check (below) | 27 of 28 identical; Kernel.dll one register swap (sCamera::LowRender) |
| (this) | tests: x64 Kernel suites, layout views; this section | no image change |

**Status of the base modules on x64** (`build_vs.cmd -Arch x64 -Project X`, D12's errors on; all link):

| module | x64 | changes beyond D9 | x64 tests |
|---|---|---|---|
| Kernel | links | `size_t` allocation; `sRuntimeInstance::ID` stays two uints (an 8-byte ID pair) and the pointers 1.4b kept in it go through `EngIdPtr` / `EngSetIdPtr` (x64: a member `pID[2]`); sController's flags `bool *`; Bind's user / Init3DEngine's hwnd / GetEngineCaps / sAssocTable values pointer-sized; cServer sockets `uintptr_t`; Math.cpp's two `__asm` functions in C for x64 (x86 keeps the asm); the bindhash key compare; the key controllers' client view (`source`), sConicLight's padding, `frameInfo`, the materials written in place, the depth-sort pool (pointers in float slots); `/include` names and `.CRT$XCL` per architecture | K1, K3, late binding (whose traces equal x86's byte for byte) |
| MessageNet | links | none | (no x64 suite yet) |
| FileManager | links | `_findfirst` handles, IniFile.cpp's ID[0] pointer (`EngIdPtr`) | (no x64 suite yet) |
| Utils | links | `_findfirst`, CFullHSweepFinder::Message, CTimeComprManager's listener (an int that carried a pointer) | |
| property | links | the offsets and lists passed through Message / Bind; its sBind view | |
| StateMachine | links | none | |

**D13**: not needed in these modules. Their x86 maps link no x87 float-to-int helper (`_ftol2`, `_ftol2_sse`,
`_ftoul2_legacy`); MessageNet only the CRT's `__ftol3` (double to `__int64`, the same results as x64's `cvttsd2si
r64`). Their `(int)` casts are inline `cvttss2si` / `cvttsd2si` on x86 (SSE2) as on x64. The helper comes with the
first module whose map shows one of those helpers (sh3.exe, EnvSim, SH3Collisions: `(int)floor(x)`, see
vs/shared/ftol_compat.cpp).

**D14**: `ENG_HIDES(4263)` / `ENG_HIDES(4264)` (Kernel.h) is `__pragma(warning(suppress: w))` on x64 and empty on
x86; it marks the deliberate hides on the line the compiler reports (C4264 on the class line, C4263 on the member):
the four in Kernel.h (sTexture, sVertexProgram, sPixelShader: `Load(void)`; sCamera: `Render(void)`). The other 23
lines are in modules not yet ported.

**What the compiler does not see.** D12 catches a pointer cast to an int, not a pointer that travels through an int
by type punning (`*(T **)&intField`, `((T **)d)[i]` over 4-byte slots, a key compared as `unsigned int` words, a
client view with `int` where the DLL view has a pointer). Every such site in the base modules was found by the x64
tests or by a search for the patterns and is fixed above. Two checks now guard it: the x64 runs of the Kernel suites
and `src/tests/layout/run_views.py` (each module's client and DLL views must have equal layouts, x86 and x64). The
next modules need the same search.

**Tests.** `vs2022.set_arch('x64')` (src/tests/vs2022.py) builds test programs and images for x64 (an x64 sh3libm,
no ftol_compat, D12's errors); `run_all.py --x64` builds an x64 Kernel.dll for the Kernel suites in `X64_SUITES`
(K1, K3, late binding) and runs `layout views`. `run_all.py --toolchain both --x64 --jobs 3`: 87 runs, all PASS
(VC7.1, VS2022, and x64: K1, K3, late binding, layout, layout views; five suites needed `SH3_THIRD_PARTY` set and
passed on the rerun). `re/tools/test_coverage.py` PASS. `pytest re/tests` from this worktree: 86 passed, 7 skipped,
10 failed, all in test_emucheck.py; the untouched base tree (d7acbbae) fails the same 10 from here (environment;
test_build_sh3exe_data skips: no build/implib).

**Open, for the next rounds**: SendNetMessage (SH3Sim) still takes ints; the other modules' `ID[]` pointer users
(DamageEffects' `*(sObject **)&cur->ID[0]`, Label.h) must use `EngIdPtr`; CAIPoint's `m_pNotify`; D11 (MenuPages'
x86-sized stand-ins); the SeaFFT asm; movietex's FFmpeg loader (section 2).

## 7. X3 round 2a: the plugins, DrawLib, Particles, EffectManagers, SH3Controllers, Sound, SH3Sound, Multiplayer, movietex (2026-12-18, branch x64/port2a)

**Commits** (each one checked on its own; x86 proof in every message: `build_vs.cmd -Arch x86`, then
`image_same --dirs` against the build before):

| commit | what | x86 proof |
|---|---|---|
| 7c84bc74 | anim, StateMachineCtl, BezierWaypoint, LipsSync, Intro, CameraManager link; CameraBehavior and EventCamera compile clean in their own files (below) | all 28 images byte-identical |
| cc8e89c5 | Sound links; SH3Sound and SH3Controllers compile clean in their own files | all 28 byte-identical |
| ff57c15e | DrawLib, Particles, EffectManagers link (DrawLib and Particles needed nothing past D9); the foreign views of EffectManagers and LipsSync; `layout/run_views.py` checks foreign views (FOREIGN) | all 28 byte-identical |
| 01a476e9 | Multiplayer links | all 28 byte-identical |
| 3ff6b1bd | movietex links: x64 plays Bink with FFmpeg 9.x, loaded at run time (D5-D7); `movietex FFmpeg` suite | all 28 byte-identical |
| (this) | this section | no image change |

The VC7.1 functional build (`build_all_dlls.py`, SH3_CLTMP_ANYLEN=1) builds all 27 images of this tree and every
check_dll check passes.

**Status on x64** (`build_vs.cmd -Arch x64 -Project X`, D12's errors on):

| module | x64 | changes beyond D9 |
|---|---|---|
| anim | links | none |
| StateMachineCtl | links | D14: StateMachineWrapper::Load() |
| BezierWaypoint | links | none |
| LipsSync | links | MorphCtl (its view of Kernel's sFloatArrayController): `frameInfo` slots pointer-sized |
| Intro | links | SetWindowLongPtr / GWLP_WNDPROC |
| CameraManager | links | sMessageSweep, ActivateCamera / DeactivateCamera, the sector pointer in m_nStatus |
| CameraBehavior | compiles in its own files; links with part B merged | sMessageSweep (CBCommon.h), FollowPath, ShocksCollision |
| EventCamera | compiles in its own files; links with part B merged | CTerrainCollider::m_nNotify, m_nTargetPoint casts (the fields are part B's) |
| DrawLib, Particles | link | none |
| EffectManagers | links | the views of CGameSim, CShipDamageState, ColisionableObject (below) |
| Sound | links | SetEnvironment, SoundSystemMessage / ISoundCallback, `_findfirst`, D14 (CPlaylist::Stop, SoundList::Reset) |
| SH3Sound | compiles in its own files; links with part B merged | CObjectSweep, CreateSoundSource / MessageAll owners, D14 (SdMusic::Load) |
| SH3Controllers | compiles in its own files; links with part B merged | BumpMap's saved vertex colours, Label (EngIdPtr), ShellCounter, WaterReflection, the constructors' id0 |
| Multiplayer | links | the page interface (OnMessage, GetY), Client / Master interfaces, the page objects' storage, CGSSocket's SOCKET |
| movietex | links | the FFmpeg loader (bink_ffmpeg.h) |

"Links with part B merged": a trial merge of x64/port2b (73496031) into this branch (one conflict, in
run_views.py: both rounds added to it) builds every image of the solution for x64 but movietex (the trial was made
before 3ff6b1bd); the FOREIGN view checks pass on that tree too.

**x64 bugs found** (pointers through ints or views of the wrong size; none is visible to D12, found from the C4244
`intptr_t` warnings, the punning patterns and the view checks):
- sMessageSweep (CameraManager, CameraBehavior): forwarded pointers and pointer answers cut to 32 bits; CFollowPath's
  IFollowPath *, ShocksCollision's IHitListeners * likewise.
- Sound: SetEnvironment's name pointer in an unsigned int (and the EAX id written back into it); the file-read
  callback of SoundSystemMessage.
- SH3Sound: the sweep's answer; CreateSoundSource's owner; MessageAll's volume address.
- SH3Controllers: BumpMap restored only the low half of the vertex colour pointer; Label's id0 and its runtime class
  in ID[1] (now EngSetIdPtr / EngIdPtr); ShellCounter's unit compare; WaterReflection's pprev test.
- EffectManagers InteriorSMProxy read CGameSim::m_player at the x86 offset (x64 +0x840 instead of +0xA30): now the
  real class. IDamageState / SHullState (views of CShipDamageState, ColisionableObject): x86 padding, so the hull and
  its hit points were read from the wrong place. Per-architecture padding.
- LipsSync MorphCtl: the target count read from the wrong `frameInfo` slot.
- Multiplayer: IPage::OnMessage's argument (sh3.exe passes a pointer: INetState::Command) and GetY (the local
  player's SPagePlayer *) cut to 32 bits; the players iterator, Connect's strings, the client callback, the replay
  packet pointer likewise. Master.cpp's view of CPageNetSession, the storage of the global page object, was 0x406C
  bytes: the real class is 0x80D0 on x64, so its constructor overran the global by 16 KB. CGSSocket::m_hSocket was
  an unsigned int: on x64 INVALID_SOCKET never compared equal, so a closed socket counted as open.

**D13**: of these modules only Sound's x86 map links an x87 float-to-int helper (`__ftol2_sse`); its conversions are
left as they are, for part B's shared helper. The others link none.

**D14**: ENG_HIDES on StateMachineWrapper::Load, CPlaylist::Stop, SoundList::Reset, SdMusic::Load (class line 4264,
member 4263).

**Foreign views.** `layout/run_views.py` now also compares a module's partial declarations of other modules' classes
with the real ones, member by member, on x86 and x64 (FOREIGN: EffectManagers' IDamageState, SHullState,
SParticleCtl, ISoundCtl; LipsSync's MorphCtl, MorphSetData; Multiplayer's four page objects by size; CPageModeB's
view is 0x14 against the class's 0x10 on x86, accepted as storage with room to spare). New headers in its client / DLL list: BezierWaypoint.h,
CameraManager.h, Intro.h, DrawLib.h, SoundCommon.h.

**movietex on x64** (section 2's plan; D5-D7). x86 keeps binkw32.dll unchanged. On x64, movietex/bink_ffmpeg.h
implements movietex's nine Bink calls on FFmpeg 9.x, loaded from the game folder by name (avformat-63, avcodec-63,
avutil-61, swscale-10; avcodec-63 imports swresample-7.dll, which must be there too). Our own declarations of the
9.x x64 ABI (eight struct members), checked against the 9.1 DLLs; no FFmpeg header or code in the repository. Output
as RAD's: RGBA with A = 0, rows bottom-up, the header's size, frame count and rate, NO_PRELOAD_LOOP's wrap,
BinkWait at the file's rate; FFmpeg's default conversion (swscale, SWS_BICUBIC). D6: without the DLLs every frame is
black and the log gets one line. Tests (`movietex FFmpeg`, x64 column; FFmpeg from SH3_FFMPEG_DIR):
- missing DLLs: the movie opens black, one log line;
- FFmpeg 9.1: Steam Back1.bik 256x256, 1619 frames, 25 fps; NO_PRELOAD_LOOP equal to NO_PRELOAD_SEQUENTIAL; the
  wrap after frame 1619; 50 frames byte-equal to `ffmpeg -pix_fmt rgba` with the rows reversed and A = 0;
- against RAD (bink_ref.py, binkw32.dll emulated): a mean difference of 0.5 as they are, 11 with R and B swapped,
  24-28 with the rows the other way up. RAD's buffer is RGBA; bink_ref.py's BGRA remark is corrected.

**Tests.** `run_all.py --toolchain both --x64 --jobs 3` (SH3_THIRD_PARTY, SH3_FFMPEG_DIR set; SH3_CLTMP_ROOT a short
root, `E:\SH3\build\t2a`: a root under the worktree is too long for cltmp's fixed 34-character TMP): 90 runs, all PASS
after one fix: `layout`'s VS2022 run found CCameraManager 0x178 bytes on x64 against the table's 0x170 (m_nStatus,
the sector pointer, is intptr_t now; an in-memory class), LAYOUT_TABLE.tsv's x64 column updated with this section.
`movietex FFmpeg` runs in all three columns (the x86 ones SKIP), `layout views` with the FOREIGN checks.
`re/tools/test_coverage.py` PASS. `pytest re/tests`: 83 passed, 10 skipped, 10 failed, all in test_emucheck.py (the
environmental ten of round 1).

**Open, for part B and later rounds**
- sh3.exe's CNetRequest::m_session (SH3/Pages/NetSettings.h; PageComLobby.cpp:295 writes `(int)s`) is Multiplayer's
  SPageEntry::m_nValue, now intptr_t: it must become intptr_t too, or the two disagree on x64.
- Seen outside this round's modules: Menu/UnitPicker.cpp:313's DialMouse view (an int where the real member is a
  float), SH3/Pages/PageDeckgun.cpp's `(int)&part`.
- CLobbyLan / CLobbyRemote keep socket handles in ints (valid: handles fit in 32 bits, INVALID_SOCKET is -1).
- The Sound MP3 / OGG comparisons have no x64 run (they load a VC7.1 x86 reference DLL into the same process).
- Before the menu movie can be watched on x64: the FFmpeg DLLs in the game folder are the user's to provide (D7).

## 8. X3 round 2b: SimData, EnvSim, SH3Collisions, MissionEngine, SH3Sim, sh3.exe (2026-12-18, branch x64/port2b)

Round 2 part B, from 961d8c40, alongside part A (the drawing, sound, camera and multiplayer modules). Part A's files
were not touched.

**Commits** (each one checked on its own; the x86 proof is in every message, against 961d8c40's images):

| commit | what | x86 proof |
|---|---|---|
| 54cf69a9 | **SimData**: `CTypeID::m_lTypeID` pointer-sized on x64 (`ENG_X64_OR_X86(intptr_t, long)`: sh3.exe and SH3Sim keep pointers in it, a commander through `*(cmdr_AIUnit **)&m_lTypeID`); `_findfirst` handles; D14 on CCountry::Save / Load; `layout/run_views.py` checks the SimData.h and MissionEngine.h views | all 28 images identical |
| 1096539a | **D13**: Modernization/Ftol.h (`SH3_FTOL` / `_FTOS` / `_FTOUL` / `_FTOLL` / `_FTOULL`: the plain cast on x86 and VC7.1, `_mm_cvttsd_si64` then the low bits on x64); `vs/ftol_sites.py` lists the x86 helper call sites per function; `src/tests/Modernization/run_ftol.py` proves x64 = x86 | no image source changed |
| 4ba01af8 | **EnvSim**: Modernization/FloatState.h's `SH3_SET_X87_PC()` (`_controlfp(.., _MCW_PC)` on x86, nothing on x64, whose CRT rejects `_MCW_PC`: JulianDay, sh3.exe's DoFrame); D13 in EnvDate::SetZoneFromLongitude | all 28 identical |
| d20c5326 | **SH3Collisions**: ZoneFn returns `intptr_t`; CMsgSender pointer-sized; owner / template / notify fields; DamageEffects' clone mark through `EngIdPtr` / `EngSetIdPtr`; Kernel.h (shared, one line): x64's `EngSetIdPtr` also writes the low dword to `ID[i]` as x86 does; D13 in CCellGrid::Locate (2); D14 (CBoxZone, CSphereZone, cmdr_AIFight::Assign) | all 28 identical |
| 73496031 | **SH3Sim**: 15 pointer-carrying fields `intptr_t`; ReportContact, SendNetMessage, SimMessageAll pointer-sized; CAIPoint's `m_pNotify`; CArrayProp element size | all 28 identical |
| a1f0c175 | **sh3.exe** compiles for x64: D11, the SeaFFT intrinsics plus their test, pointer-sized command / message interfaces and fields (below) | all 28 identical |
| 03dbb4b8 | gameinfo.h (shared, one line): `CGameInfo::m_lastDetector` is `intptr_t` | all 28 identical |
| ff9607b2 | sh3.exe: D13 (2 sites), D2, D3 | 27 identical; sh3.exe data order only: CommunityPatches.obj's literals in another order (no function moved or resized; 28 instructions in 13 functions differ only in the address of a moved CommunityPatches datum) |
| fae1f52c | PageTorpedo writes the tube's initial torpedo type into the whole pointer slot | sh3.exe as in ff9607b2, the other 27 identical |
| 48016745 | part A's findings: CNetRequest::m_session `intptr_t` (Multiplayer's SPageEntry::m_nValue carries the CUbiSession *); UnitPicker's DialMouse view checked (int over Dial's float: deliberate, the float's bits are the command parameter; comment only) | sh3.exe as in ff9607b2, the other 27 identical |
| 516b4d21 | SimData.h has ENG_X64_OR_X86 / ENG_HIDES itself when Kernel.h is not included first (tests include it alone; 7 blank lines taken, `__LINE__` unchanged); LAYOUT_TABLE.tsv's x64 column (wpn_Cannon, CGameInfo's members after m_lastDetector +8) | sh3.exe as in ff9607b2, the other 27 identical |
| 74a173df | re/tests/test_float_state.py reads `SH3_SET_X87_PC()`; a broken FloatState.h comment line | sh3.exe as in ff9607b2, the other 27 identical |
| (this) | this section | no image change |

**Status on x64** (`build_vs.cmd -Arch x64 -Project X`, D12's errors on):

| module | x64 | notes |
|---|---|---|
| SimData | links | MissionEngine needed nothing of its own past SimData.h |
| MissionEngine | links | |
| EnvSim | links | no pointer punning found; the weather messages are written field by field |
| SH3Collisions | links | |
| SH3Sim | links | no D13 site |
| sh3.exe | **compiles, does not link** | all of sh3.exe's own TUs compile with 0 errors. Two part A headers it includes still fail under D12: Sound/Playlist.h (C4263 / C4264 at lines 72 / 20, `CPlaylist::Stop`, which needs `ENG_HIDES`) and SH3Sound/SdCommon.h (lines 84-91, CObjectSweep's `int r` and `(int)` casts of `sAutoList *`, which need `intptr_t`). The TUs that include them (MisUnits.cpp and the sound users) compile only with those two fixed. The link also needs part A's x64 Intro.lib (Intro/Windowless.cpp: `GWL_WNDPROC` / `SetWindowLong`) and movietex (its Bink imports) |

**sh3.exe in detail:**

- **D11** (SH3/MenuPages.h): on x64, `MENU_PAGE_CLASS(name, size)` declares the class and specialises
  `TMenuRuntimeClass<name>` to call `name##_New`, a one-line factory (`ENG_X64(...)`) appended to each of the 26 page
  .cpp files. Before this, the x86-sized stand-in's byte array was negative or too small, and the runtime class would
  have allocated x86 sizes for x64 objects. **x86 keeps the stand-ins** (D11 said they go): they keep x86
  byte-identical. The 14 hand-written page size checks are x86-only (D10).
- **SeaFFT** (game/SeaFFT.cpp): the forward / inverse / 2D SSE kernels and the cpuid test have an intrinsics version
  on x64 (and on x86 with `SH3_SEAFFT_INTRINSICS`); x86 keeps the asm.
  - `src/tests/game/SeaFFT/run_seafft.py` builds three programs: x86 asm, x86 intrinsics, and x64. It runs 2000
    random 64x64 grids through 12 transforms each and compares the outputs bit for bit: equal. A mutation (the sign
    flip dropped) fails it.
  - run_all suite: `game SeaFFT x64 kernels`.
  - The SSE inverse is the forward kernel, as in the original: kept.
- **CAIPoint::m_pNotify**: the save and the network contact message keep their 4-byte field. On reading, x64 clears
  the 8-byte slot first. The formats are unchanged.
- **D13**: the x86 map has two `_ftol2_sse` sites: CPageBarracks::ShowCrewPage (InitFigure's voice,
  `(int)RandomFloat(..)`) and CommunityPatches::Apply (`(int)Clamp(..)`). Both are `SH3_FTOL` now. The includes take
  a blank line each, so no `__LINE__` moves.
- **D2**: VoiceCommand.dll is 32-bit only. On x64, VoiceCmd does not load it, and when `[SETTINGS] VoiceCommand` is
  on it writes one log line.
- **D3**: on x64, the .act loader reads each plugin's PE header (`ActLoadX64`, SH3/input.cpp). A non-AMD64 file is
  skipped, as a failed load, with the log line "Plugin X skipped: not an x64 module (it needs the x86 build)".
- **Pointer-sized interfaces** (`intptr_t` / `uintptr_t`, which is `int` on x86, so mangling and code are unchanged):
  - the command path: SendCommand, PostCommand, Execute (12 overrides), ExecuteCmd, HandleCommand, DoCommand, the
    SH3Commands parameter buffers, and MenuCmd's current / previous parameters;
  - the crew orders queue: QueueOrder, PopOrder, Params;
  - SendGameMessage and CMessageFinder;
  - GetPlayerContactPlatform, GetSessionState, GetMultiplayerValue;
  - CUnitPicker::SetTarget, CGame::RequestSlot / OnSlotEvent, CMapTools, CNetChat, CRadioMessageList::Update, and
    MenuEditBox's charset;
  - ICameraManager::Query, sh3's view of CameraManager's Message;
  - fields: CPageGame, CPageLayout, CPageEffects, PeriscopeView's gauges, CGunCrewTask's targets, CameraCmd's cycle
    target.
- **D14**: MenuMovie.h (`ENG_HIDES(4264)` on the class line, `ENG_HIDES(4263)` on Load).

**x64 bugs found and fixed** (each would have broken x64, not x86):

| where | what | found by |
|---|---|---|
| SimData CTypeID | a commander pointer written through `*(cmdr_AIUnit **)&m_lTypeID` into a 4-byte long (8 bytes written) | punning search |
| SimData, sh3.exe (`_findfirst`) | handles kept in `long`, truncated: 3 + 26 sites | compiler (C4244 review) |
| SH3Sim CArrayProp | `char *m_pObjects[2]` (Airplane wings, Ship rudders, Submarine diveplanes) used element size 4, so the second name landed in the first pointer's high half | punning search |
| SH3Sim CAIPoint | `m_pNotify` read back with a 4-byte read into a stale 8-byte slot | task item, search |
| SH3Collisions ZoneFn | sh3.exe's deck-gun callbacks return a `CZoneState *` through an int-returning callback, and only the low dword was tested | compiler |
| SH3Collisions DamageEffects | the clone mark `*(sObject **)&ID[0]` | punning search |
| EnvSim / sh3.exe | `_controlfp(.., _MCW_PC)` hits the x64 CRT's invalid-parameter handler: a crash at the first JulianDay / frame | review of the x87 code |
| sh3.exe MisEvTrigObj | CCountTrigger / CDestroyObjective merge SimData's CTrigClassDestroyed (`char *`, long, long) and CTrigTonnage (3 longs) into one int view. The two layouts differ on x64; the tonnage functions now read CTrigTonnage / CObjTonnage's own fields | client-view check |
| sh3.exe orders queue | CMD_WA_Engage_target queues an `sUnitContact *` in int parameters | compiler |
| sh3.exe ICameraManager | the view had ints where CameraManager's Message has pointers (PageDeckgun passes `&part`) | compiler |
| sh3.exe PageTorpedo | the tube's initial type written through `*(int *)&m_pTorpedo`, which left the high half | punning search |
| gameinfo.h | `m_lastDetector` holds a `cmdr_AIFight *` in an int | compiler |
| sh3.exe CNetRequest | `m_session` carries the Ubi.com lobby's `CUbiSession *` in an int | compiler; part A's Multiplayer view check |

**Saved and network structures on x64.** None changed size or layout:
- CAIPoint keeps its 4-byte save and network field.
- `CTypeID::m_lTypeID` widens, but it is only in memory: it is not written as a struct, and the editor-layer save
  tests it only for zero.
- gameinfo.h's saved records keep their `ENG_ASSERT_ARCH` checks unchanged. `m_lastDetector` is not part of a saved
  record.

**Shared header edits**: Kernel.h (`EngSetIdPtr`, d20c5326), gameinfo.h (`m_lastDetector`, 03dbb4b8). Each is one
line in its own clearly described commit. FloatState.h and Ftol.h are new Modernization headers.

**Checked and left** (the C4244 review: 292 intptr-to-int warnings in sh3.exe on x64, mostly menu IDs):
- CCrewAI::Dispatch / OnMessage keep `int a, b, c` (no handler passes a pointer).
- SendGameMessage's result stays an int.
- Unused parameters and IDs are cast with `(int)(intptr_t)` and a comment.
- `CSaveDamageMessage::m_pData` is an int counter, always used through `int *`.

**Open:**
- **Part A** (as seen from this branch, which has none of part A's commits):
  - Sound/Playlist.h and SH3Sound/SdCommon.h, above.
  - Intro.lib on x64 (Windowless.cpp `GWLP_WNDPROC` / `SetWindowLongPtr`).
  - EventCamera.cpp:185 `(int)this` into SH3Collisions' `m_nNotify` must become `(intptr_t)this`.
  - Sound.act's libvorbis has 6 D13 sites.
- **Multiplayer**: sh3.exe's CNetRequest::m_session is `intptr_t` now (48016745). Its x64 layout matches
  Multiplayer's only once `SPageEntry::m_nValue` is pointer-sized there too (part A's side).
- **sh3.exe x64 link**: waits for the items above, on a tree that has both parts merged. Once it links, the remaining checks are a run_views entry for
  sh3's own client views and an x64 run.
- **User decision (D11)**: x86 keeps the stand-in arrays for byte identity. Dropping them on x86 too would change
  sh3.exe's x86 code.

**Tests.**
- `run_all.py --toolchain both --x64 --jobs 3` with `SH3_THIRD_PARTY` set: 89 runs, all PASS. This includes the new
  `game SeaFFT x64 kernels` and `Modernization ftol D13`.
  - Without `SH3_THIRD_PARTY`, the Sound and Stability fix_a suites and invariants/fn_dll fail on the libvorbis
    includes (environment, as in round 1).
  - The first run also showed formats / layout failing on SimData.h included alone (fixed in 516b4d21) and the
    layout table's x64 column (rewritten).
- `re/tools/test_coverage.py` PASS (CHECKLIST.md drift not committed).
- `pytest re/tests`: 83 passed, 10 skipped, 10 failed, all in test_emucheck.py (environment, as in round 1).
  test_float_state needed the SH3_SET_X87_PC text (74a173df).
- The five linking modules were rebuilt for x64 at the end: 0 errors.

## 9. X3 round 3 and X4: D13 in Sound, the C4244 / C4267 review, sh3.exe's views, tests on x64 (2026-12-18, branch x64/port3)

From 95e8492c (rounds 1, 2a and 2b merged: all 28 images link on x64).

**Commits** (the x86 proof is in every message, against 95e8492c's images):

| commit | what | x86 proof |
|---|---|---|
| 159be153 | **D13 in Sound**: libvorbis's six `__ftol2_sse` sites (below); `src/tests/Sound/run_ogg_x64.py` decodes every game OGG on x86 and x64 and compares the PCM | all 28 identical |
| c3ab7fc2 | **X64_WARNINGS.tsv**: every C4244 / C4267 of the x64 build classified; PageEventCamera's `m_eventView` `intptr_t` (the one real truncation) | all 28 identical |
| 84429d9f | 14 allocations of pointer arrays sized `n * 4` (or `memset` of 4 per element), now `sizeof(T *)` | all 28 identical (`sizeof` of a pointer is 4) |
| 6df948c8 | **sh3.exe's views check**: pointer punning and client views of other modules' classes (below); `layout/run_views.py` FOREIGN entries | all 28 identical |
| (X4) | the x64 columns of run_all; vs2022.py's x64 mode; the function differential's x64 column (`diff/run_diff_x64.py`, `imgcall64.asm`); test-side x86 assumptions fixed; SphericalToCartesian on x64; `vs/x87_sites.py` + X64_X87_SITES.tsv; FloatState.h's comment corrected; this section | all 28 identical (full `-Arch both` build) |

**D13 in Sound.** The six x86 sites are in libvorbis 1.3.7:
- `_mdct_init`: `(int)rint(log(n)/log(2.f))` over n = 64..8192, so the values are 6..13, exact.
- The other five are encoder-only and never run in the game: `_vorbis_book_init_encode`, `_noise_normalize` (2) and `_fit_line` (2).

No call sees an out-of-range value or a rounding tie in the game's decoding, so x86 and x64 convert alike. No source change was needed (third_party untouched).

The proof is `Sound OGG x86 vs x64` (run_all 'both'): every distinct game OGG, 20833 files, is decoded by an x86 and an x64 build of our Sound decoding path. All are bit-identical; a mutation fails it.

**The C4244 / C4267 review** (docs/modernization/X64_WARNINGS.tsv: one line per distinct site, with class, pattern and reason). There are 483 distinct sites (331 C4244, 152 C4267): 482 harmless, 1 real.

The harmless ones by pattern:

| pattern | sites | what |
|---|---|---|
| menuid | 145 | menu / control IDs in `uintptr_t` message parameters |
| strlen | 120 | string lengths |
| trace | 56 | log arguments |
| cmdparam | 39 | command parameters that hold numbers |
| menuvalue | 35 | menu values |
| container | 17 | container counts |
| ptrdiff | 14 | in-buffer differences |
| camquery | 13 | camera query values |
| other | 43 | fread sizes, bit fields, ctor ids, counts, Win32 handles given to 32-bit APIs, allocation statistics, Ogg callbacks, order peeks, constants, `stat` sizes, one saved field (a 4-byte count), alloc, mp3 length |

The one real site is PageEventCamera's `m_eventView` (a `sObject *` in an int), now `intptr_t`. No warning was silenced project-wide.

**sh3.exe's views check** (the punning search over src/game, SH3, Menu, Mission, Sensors, CommunityPatches; FOREIGN entries in `layout/run_views.py`, its `FOREIGN_INC` with SH3, Menubase and Menu): `views: passed`.

**x64 bugs found and fixed** (none affects x86):

| where | what | found by |
|---|---|---|
| sh3.exe PageEventCamera | `m_eventView` kept a pointer in an int | C4244 review |
| Terrain (3), WaterObject, VisualDamage, BigFile (2), menubase, menucontrols (2), DamageEffects, StaticObject, SdAmbient, Playlist, SdPlaylist | pointer arrays allocated or cleared as `n * 4` bytes: half the array on x64 | punning search (`* 4` beside pointer types) |
| sh3.exe MisContacts | GetPlayerContactPlatform returned the platform pointer through an int | punning search |
| sh3.exe GunCrewHelpers | CrewUnit read the unit at raw offset 0x84 (x86 layout) | punning search |
| sh3.exe scene.cpp IsInRange, CPHsieCore SceneIsInRange | CSubmarine's storm wind / rain at raw x86 offsets; now `offsetof` | punning search |
| sh3.exe Sensors | four flat views of SH3Sim / Kernel objects (SUnitObject, SCrewState, SGeomBox, SUnitNode) with x86 padding sizes; x64 sizes from the real classes (`ENG_X64_OR_X86`) | FOREIGN views |
| sh3.exe PageNetSync_ext.h | CSyncUnit / CSyncMission sized as the x86 CUnit / CMisUnitsConfig | FOREIGN views |
| EnvSim SphericalToCartesian | x86 multiplies the `cosf` / `sinf` result on the x87 stack at 53 bits and rounds once at the store; x64 rounds each `mulss`: 1 ulp apart. x64 now computes the two products in double (exactly x86's rounding) | function differential (image side) |

**Saved and network structures:** none changed. CPLiveState (interface) is `ENG_ASSERT_ARCH(0x2000, 0x2010)`, as before; the tests now take its x64 offsets from `offsetof` (the per-scene range `_sceneStart .. _sceneEnd` moves with the pointers before it).

**A finding on the x86 build (no x86 change; a user decision).**
- FloatState.h assumed that the x87 code VS2022 still emits under `/arch:SSE2` rounds as SSE does at `_PC_53`. That holds for a single operation, and for chains of double operations. It does not hold for a **chain of float operations**: a float return value in st0, then `fmul dword`, `fmul dword`, `fstp`. x86 keeps 53 bits between the steps; x64 rounds each to float.
- `vs/x87_sites.py` (capstone over the x86 images and maps) lists them; the table is `docs/modernization/X64_X87_SITES.tsv`.
  - 190 of our functions do x87 arithmetic on x86.
  - 63 of them chain operations.
  - **48 chain float operations** (an upper bound: some chains are double arithmetic in the source). They are in sh3.exe (20), SH3Sim (10), SH3Collisions (4), EnvSim (3), Kernel (2), SH3Sound (2), and DrawLib, EventCamera, Multiplayer, Particles and SH3Controllers.
- Only SphericalToCartesian is fixed, because a test shows it. Under the SSE2 float policy (double intermediates only where a test shows a change), the rest wait for a decision:
  - (a) accept last-bit x86 / x64 differences there;
  - (b) give each site x64 double intermediates as in SphericalToCartesian;
  - (c) change x86, which is not allowed in 3c without the user.
- They do not break saves (D1). They can make an x86 / x64 V3 (X6) drift.

**X4: tests on x64.** run_all's `X64_SUITES` has these entries (each runner takes `--x64`):
- CommunityPatches, CP ini fallback, CP data;
- FileManager and FileManager --stability;
- formats;
- game/font, game/gameinfo, game/GameInfoSensor, game/Sea, game/TerUtils;
- menubase, Mission, Modernization, Modernization layout;
- SH3, sh3commands, SimData;
- Stability and Stability fixb native.

This is on top of layout, layout views, Kernel K1 / K3 / late binding and movietex FFmpeg.

The support is in `src/tests/vs2022.py`:
- `--x64` selects the x64 toolset;
- the runners use build folders `vs2022_x64`;
- an x64 link (and a cl that links) binds the tests' x86-mangled `/ALTERNATENAME` fakes to their x64 names, by undecorated signature;
- `ftol_obj` is an empty object on x64.

vs/shared/ftol_compat.cpp is `_M_IX86`-only; its x86 code is unchanged.

The test-side x86 assumptions fixed on the way:
- test_sensor.cpp: raw torpedo offsets, now `offsetof`;
- test_fmt_envmsg.cpp: a `-0x24` base adjustment, now a `static_cast`;
- test_cp_interface / test_cp_loader / test_cp_core: CPLiveState offsets and sizes per architecture;
- formats: x86-only mangling patterns.

On x64 the FtolLog check of CP ini fallback says it is x86-only (ftol_compat.cpp is x86 code) and passes.

Suites left x86-only, and why:
- **The emulator suites** (invariants/*, Stability T7 / T7 fix_a / T7 fixb, Replay T2, Kernel CAM / MATH inv, SH3 com_rules, SH3 crt_parse, sh3commands stabfmt) run the original 1.4b binaries, which are x86.
- **Sound MP3 vs 1.4b, Sound OGG 1.0 vs 1.3.7**: an x86 reference in the same process.
- **Stability fix_a native**: its fakes are x86 calling-convention code: naked `ret N` stubs, `__fastcall` recording fakes standing in for `__thiscall` members (the float arguments move on x64), `CONTEXT.Esp`, and x86 images loaded from build\fixa_img. An x64 run needs those fakes rewritten (open).
- **Kernel K7, Kernel MSAA**: their x86 D3D9 test doubles (not tried on x64).
- **The 'both' differentials compare x86 with x64 themselves**: Modernization ftol D13, game SeaFFT x64 kernels, Sound OGG x86 vs x64, Diff x64.

**The function differential, x64 column** (`src/tests/diff/run_diff_x64.py`, run_all `Diff x64` with `--quick`): VS2022 x64 against VS2022 x86, zero tolerance.
- **Exe side** (diffexe: the CommunityPatches calculators and the CRT tables, built for both architectures, the same seed / samples / atof tokens).
  - The quick run: 52 tables equal, 6 known, 0 unexplained, 20 x86-only.
  - The full run (200000 samples) was stopped while printing its table (low memory). 57 rows had printed: 52 equal and 5 known, 0 unexplained.
  - The 6 known: `crt.sinh` / `cosh` / `tanh` and their `@pc53` variants, 1 ulp. The UCRT's x86 and x64 builds of these are different implementations. No game or plugin source calls them; the runner greps for a call and fails if one appears.
  - 20 x86-only tables (the ftol helpers on st0, the CRT with SSE2 off).
- **Image side** (new: imgdrv.cpp for x64 with `imgcall64.asm`). It runs img_cases.py's Kernel / EnvSim / SH3Sim cases (12021 calls), generated from each build's map with the same seed, on build\vs2022\Release and build\vs2022\x64\Release. It SKIPs when either is missing.
  - All 62 functions are equal, after the SphericalToCartesian fix; before it, that function was 1 ulp apart.
  - x86-only: SEnvMgr::UpdateTime (4 steps) and wpn_SubTorpedoSys::SolveTDC, whose buffers are x86 struct layouts with pointer fixups.
  - The full image-side run (2000 cases per function) was stopped by the machine running out of memory. The quick run (200) is the result.
- The 6.3b targets (typed drivers with x86 offsets) stay x86-only.

**Tests.**
- All 28 x86 images are identical to 95e8492c after a full `-Arch both` build (x64: 0 errors).
- `re/tools/test_coverage.py` PASS (no CHECKLIST.md drift).
- `re/tests/test_float_state.py` passes.
- Each new x64 column passed in individual runs (`--vs2022 --x64`). CommunityPatches also passed on VC7.1 and VS2022 x86 after its test change.
- **The full `run_all.py --toolchain both --x64 --jobs 3` did not finish.** The session stopped it (and the full differential) when the machine ran low on memory. The runs that had completed all passed: 9 of them, including CommunityPatches on VC7.1, VS2022 and x64. It is to be rerun.

**Open:**
- The 48 float-chain functions of X64_X87_SITES.tsv: the user's decision (above).
- Stability fix_a native on x64: the fakes to rewrite.
- The complete run_all and the full image-side differential: rerun when memory allows.
- FtolLog does nothing on x64 (documented in CP ini fallback).

## 10. X3 round 4: the x87 float chains (2026-12-18, branch x64/port4)

From 29f22e80. The user's decision on section 9's finding: **(b)**, x64 computes in double where x86 chains float operations on the x87 stack, and so gets x86's bits. x86 stays as it is.

**Commits** (the x86 proof is in every message, against 29f22e80's 28 images):

| commit | what | x86 proof |
|---|---|---|
| e9da227e | **x87float** (Modernization/X87Float.h, included at the end of Kernel.h) and the fixes of the in-function chains and of four cross-function ones (below) | 24 identical; EnvSim and SH3Sim codegen only, Multiplayer and SH3Collisions data order only (below) |
| 9ba2baa5 | **the tests**: `diff/t_x87.cpp` (the expression forms, x86 = x64 bit for bit), SphereOverlap as an image case of `run_diff_x64.py` (SH3Collisions.act, this runner only); its coverage row | no image change |
| 0bd03a30 | WatchOfficerRange and DrawMuseum (a float product passed on as a double) | sh3.exe identical (the only image these sources are in); the others as after e9da227e |
| (this commit) | `vs/x87_flow.py` (the cross-function analysis); X64_X87_SITES.tsv status and note columns (`x87_sites.py --tsv` keeps them); this section | no image change |

**The mechanism.** `x87float` is `float` on x86 and `double` on x64 (Modernization/X87Float.h). A site is written as `(float)((x87float)fastcos(a) * r + x)`:
- x86: the casts are to float, so the source means what it meant. The compiler makes the same code (the image comparisons).
- x64: double steps and one conversion where x86 stores. A 53-bit x87 step followed by the store equals a double step followed by the conversion: the same significand, and the exponents of these chains (products of at most a few floats) stay far inside double's range, so x87's wider exponent never matters.
- The include is at the end of Kernel.h, which every module includes first, so no source line moves (`__LINE__` is in the images). CPHsieSensors.h includes it too (t_cp.cpp of the differential has no Kernel.h).
- A function that returns its float unrounded in ST0 on x86, and whose callers go on with it, returns `x87float`: double on x64 (the callers convert where x86 stores).

**Which sites.** `x87_sites.py` follows one function at a time. Three things it does not see, found by `vs/x87_flow.py` (an x87 stack-tag pass over the x86 images; the unrounded returners it finds are fed back, so their callers are seen too):
- **unrounded float returns**: `fld; fmul; ret`. The caller gets 53 bits. If it stores the value, nothing changes; if it goes on with it, that is a chain across the call;
- a float expression **stored as a double** (`fstp qword`: a printf argument, a double parameter);
- a float expression converted to int.

Whether x86 takes x87 or SSE for an expression is the compiler's choice at each place (a value already in ST0 from a call tends to stay there). So every fix was checked in the x86 disassembly of its site, and the cast is placed where that code stores.

**Fixed** (X64_X87_SITES.tsv `status`):
- **With a test** (42 TSV rows). The form tests are `run_diff_x64.py`'s exe side, tables `x87.<form>`, from `diff/t_x87.cpp`: one table per expression form of the sites, written as the sites write them, compiled for x86 and x64 with the sh3.exe TU flags, compared bit for bit. The x86 code of every form was checked to be the x87 chain of its sites. The inputs are random floats of every magnitude plus signed zeros, subnormals, the float limits and infinities.

  | form (table x87.*) | the sites |
  |---|---|
  | mad: `R * a + b` | DrawLib Ellipse / EllipseArc, MenuUtils (DrawArc x2, DrawArcLine, DrawCircle x2: 42 lines), SonarCtl::BeforeRender (4), wpn_Hedgehog::LoadSpigots |
  | add_mul: `b + R * a` | CSunHalo::Render (4), Rain::Action |
  | mul3: `R * a * b` | SEnvMgr::Animate (3), CreateParticles, CShocksCollision::OnHit, CSensorsCtl::Action, ComputeDeckGunAim (2), the inlined ImpulseOnSurface ft (SH3ColManager::Action), wpn_Cannon::ElevationFor, SphericalToCartesian |
  | neg_mul3: `-((e + 1) * R * v)` | ImpulseOnSurface j (SH3ColManager::Action), ImpulseBetween j |
  | sub_mul: `(k - R) * a` | obj_Hydro::Update, GetObjectHeading |
  | add1_mul: `(R + 1) * a` | SubCmd::ReportTargetRange |
  | div_mul: `a / (R * b)` | wpn_Cannon::Init |
  | sum_sub_mul: `(a + b) - R * c` | cmdr_AIAirplane::Navigate, wpn_SubTorpedoSys::SolveTDC |
  | mul_sub: `R * a - b` | CGameSim::Action |
  | sub_add: `R - a + b` | CPageFore::Message |
  | mul_div: `R * a / b` | CRadarStation::DetectContact, SpotKey |
  | mul_pdiv: `c * (R / a)` | CSensorsCtl::Detect |
  | ret_mul, ret_sub, ret_add, ret_add_sub, ret_subsub, ret_mad_double, ret_sub_less | the unrounded returners and their callers: CSeaWaves::Gauss / Init, SimRandExpX87 (Navigate, cmdr_AIShip::Scan, RunGroups, SimAIShipAttack), SphereOverlap (SH3ColManager, CZonesCtrl::FindNearest), CReplayReader::GetTime, CMapView::ScreenToMapX / Y (SetCursor passes them on as doubles) |

  Without the fix, x64 (float steps) would differ from x86 in 9 % (mad) to 26 % (mul3, mul_div) of such random inputs.
  Function tests: **SphereOverlap** is now an image case of `run_diff_x64.py` (SH3Collisions.act loads with the listed images; this runner only). Its returned double (x86: ST0 as a double, x64: xmm0), contact point and normal are equal. SphericalToCartesian's case is unchanged.
- **With a static argument only** (4 TSV rows):
  - SdSplashWave::Action: `Clamp(..) * 0.4f + 0.6f` is an x87 chain in SH3Sound.act (stored, then SSE). That is the form mad, but t_x87.cpp cannot have this line compile the same way (cl takes SSE for all of it there).
  - WatchOfficerRange (the CP hook) returns `hundreds * 0.1f` or `* 100` unrounded, and ReportContact prints it as a double. It now returns `x87float`: the exact product on both.
  - CGameSim::DrawMuseum: `GetSeconds(10) * 6000` printed as a double, `(double)((x87float)..)`: the exact product on both (a debug display).
  - SetCursor is tested through x87.ret_mad_double.

**Not needed** (135 TSV rows), by reason:
- **Single x87 operations** (106): one operation on floats, rounded to 53 then to 24 bits, equals SSE's one rounding (53 >= 2 * 24 + 2).
- **Double chains and double expressions** (17): the EnvSim astronomy (DayFraction, HorizontalCoords, Moon*, Nutation, StarPositions, Sun*: 10), ArrangeGroupUnits, CanZoomOut, PlaceNear, PlaceOneOf, DieselProbabilityOf, AtLeastOnceOf, InitStarBrightness. x87 at 53 bits on doubles is SSE2 double; the EnvSim ones are EQUAL in the image cases, AtLeastOnceOf in t_cp.
- **Exact steps** (6): CEventCamera's constructor (`atan + atan`: x + x, constant inputs), SAirWing::Act (`* 0.5`), CGame::Update (`G * dt * (1 / 32)`), CAttackMapView::DrawAttackView (`angle - F5c * 0.5`), FatigueRate (`k * dt`, returned unrounded, stored by the callers), GetDefBezierTangents (`* 0.5`, returned unrounded, stored; its image case is EQUAL).
- **Unrounded returns whose callers only store** (6): GetSpeedKnots, GetUnitDepth, Inv, Sqr, RepairStepOf, BarracksDecayStep.
- **Not a site** (3): Kernel ChooseFormat (texture code, hands off, and its "chain" is a jump table decoded as code), MapGrid AppendSubAN / AppendSubAO (jump-table data).

**Open: a user decision (9 TSV rows).** The virtual functions that return their float unrounded on x86:
- CBoxZone::GetHalfSize, CSphereZone::Distance2, CWaterObject::GetHeight;
- unit_Ship::GetLight / GetNoise / GetWetArea, unit_Submarine::GetWetArea;
- Focusable3DObj::HitTest, CZoneState::SetDamage.

Where a caller only stores the result, x64 already matches for the single-operation ones: the result is exact, or one 53-bit rounding followed by the store (all but unit_Submarine::GetWetArea, which itself goes on with CSimUnit::GetWetArea's unrounded result). Where a caller goes on with it on the x87 stack, x86 uses the 53-bit value; x64 uses the float. The callers that do (`x87_flow.py --ruse`) are:
- cmdr_AIFight::Detect (GetWetArea - min, GetLight * f, GetNoise * f);
- CSensorsCtl::Detect (GetLight / f; its own chain is fixed);
- ComputeDeckGunAim (GetHalfSize; its own chain is fixed);
- amun_Torpedo::Update (y - GetHeight >= 0);
- unit_Submarine::GetWetArea (CSimUnit::GetWetArea + area).

To match those too, the functions would return `x87float`, so on x64 they return a double. That changes virtual signatures on x64:
- every override and every caller has to follow;
- GetHeight is also declared by foreign views (Sensors.cpp `virtual float GetHeight` at +44), which would have to change with it, or an x64 caller reads a double as a float.

x86 would be unchanged. The question for the user: change these x64 virtual return types (and the views), or accept the last-bit differences at those callers. CReplayReader::GetTime is fixed inside itself (callers that store get x86's bits); a caller through INetTransport that goes on with it would be in the same class.

The other single operations on call results of unknown callees (`--ruse`) were checked in the source: their callees return rounded floats (GetDamage, GetF5c, GetSeconds, CTerrain::GetHeight, Mod_LayoutW, RandomFloat ...), or the "use" is data (MessageNet GetStat: bytes after a noreturn call).

**Not fixed, and why:**
- the virtual unrounded returners above (a user decision);
- ChooseFormat: texture code (hands off), and not a site.

**x86 image differences** (against 29f22e80; all 28 compared after each commit):

| image | class | what |
|---|---|---|
| EnvSim.act | codegen only | Rain::Action: register and address choices (`lea ecx, [esi + 0xfab4]` kept and used, where the old code re-addressed `[esi + 0xfab4]`), and a 1-byte longer nop before a loop |
| SH3Sim.act | codegen only | cmdr_AIAirplane::Navigate: xmm0 and xmm2 swapped in two `mulss` (the same operations) |
| Multiplayer.act | data order only | CSimpleCrypt's tables s_KeyA..H / s_PermIndex in another .rdata order, and the addresses that refer to them |
| SH3Collisions.act | data order only | g_pZonesProps / g_ZonesPropsClass before the s_stabSw_* switches in .data, and the addresses that refer to them |

All other 24 images are byte-identical: sh3.exe, DrawLib, SH3Sound, CameraBehavior, Particles and SH3Controllers among them. Every function's disassembly is equal with addresses masked, except Rain::Action and Navigate.

**x64:** no new C4244 / C4305 warning.

**Tests.**
- **x86**: full `-Arch both` build after the last source commit; 28 images compared with 29f22e80's: 24 byte-identical, the 4 of the table above (codegen only / data order only). x64: 0 errors.
- **run_diff_x64.py --quick**: 134 equal (114 before, plus the 19 `x87.*` tables and SphereOverlap), 6 known (crt sinh / cosh / tanh, as before), 0 unexplained.
  - The full run (200000 samples) was stopped by the session for low memory after 57 rows: 52 equal, 5 known, 0 unexplained (as in section 9; the new tables had not printed yet).
- **run_all.py --toolchain both --x64 --jobs 2**: all 114 runs pass. They passed over three invocations: the first had 59 failures, all "No space left on device" (E: full) plus invariants/coverage (SphereOverlap's differential row, added in 9ba2baa5). The test build folders of this worktree were then moved off E:, and the failed suites were rerun: 61 runs, then 36 runs, 0 failed.
- **re/tools/test_coverage.py**: PASS (its CHECKLIST.md rewrite not committed).
- `vs/x87_flow.py` reproduces the analysis of this section from 29f22e80's x86 images; `vs/x87_sites.py --tsv` rewrites X64_X87_SITES.tsv with the status columns kept (checked: the same file).

**Open:**
- the virtual unrounded returners (above): the user's decision;
- after any change to these sources, rerun `vs/x87_sites.py` and `vs/x87_flow.py` on the x86 build. The compiler may move a site between x87 and SSE, and the cast must sit where the x86 code stores.

## 11. X3 round 5: the x87 virtual returns (2026-12-18, branch x64/port5)

The user's decision on section 10's open list: the nine virtual functions that x86 returns unrounded in ST0 return `x87float` (double on x64, float on x86), and every declaration, override, caller and view follows. x86 is unchanged: the signatures, mangled names and code are the same (`x87float` is float there).

**The functions** (bodies checked in the x86 disassembly of 87843c7e):

| function | x86 body | source now |
|---|---|---|
| CBoxZone::GetHalfSize | fld, fsub, fmul 0.5 | `((x87float)max - min) * 0.5f` |
| CSphereZone::Distance2 | r * r | `(x87float)r * r` (CBoxZone::Distance2 rounds, but shares the CZone slot) |
| CZoneState::SetDamage | damage - 1 | `(x87float)damage - 1.0f` |
| unit_Ship::GetLight / GetWetArea | CSimUnit part (rounded) + own | the CSimUnit part + own, in x87float |
| unit_Submarine::GetWetArea | CSimUnit part + area | the same |
| unit_Ship::GetNoise | load + 1e-6 | `(x87float)load + 1e-6f` |
| CWaterObject::GetHeight | vertex y * ScaleY | `(x87float)y * ScaleY` |
| Focusable3DObj::HitTest | t * 10 | `(x87float)t * 10.0f` |

The base and sibling overrides (CSimUnit::GetWetArea / GetLight / GetNoise, unit_Submarine::GetNoise, amun_Bold) return x87float too; their bodies round, so on x64 they return a float's value as a double.

**Views.** Sensors.cpp `SWaterSurface::GetHeight` (+44) and SH3Sim's `CSimSea::Height` (SimCalls.h) are views of CWaterObject::GetHeight: both x87float. `layout/run_views.py` checks them now (FOREIGN_VIRTUAL): the vftable slot from the layout report and the return type by a static_assert, x86 and x64 (slot 17; checked that a float view fails on x64).

**The callers**, each read in the x86 disassembly:
- x86 stores the result (fstp dword) and goes on with the float: `(float)` at the call. DamageEffects, ColisionableObject, amun_Bold, unit_Submarine::GetNoise, CameraEffects, Dials, ComputeHorizon, FloatingObject, UnderWaterObj, UnitMark, WaterReflection, the CSimSea callers in unit_Ship / unit_Submarine, CUnitPicker::DragTo.
- x86 goes on on the x87 stack and stores after one or two steps: the chain stays x87float and is converted where x86 stores. UpdateSensorStates (`GetHeight * 10 <= h`), CPeriscopeKeys::Action (`GetHeight * 4`), amun_Torpedo::Update (`y - GetHeight >= 0`), cmdr_AIFight::Detect (`GetWetArea - min`; `GetLight * f`, `GetNoise * f` converted at SimMin / SimClamp's float parameter). ComputeDeckGunAim and CSensorsCtl::Detect were written so in round 4.
- discarded results (SetDamage in CrashDamage, CSinkSweep and others): nothing to do.

`X87_STORED(e)` (X87Float.h): `(float)(e)` on x64, `e` on x86. In amun_Torpedo::Update an explicit `(float)` made the x86 compiler schedule two unrelated SSE sums differently; the macro keeps x86 byte-identical. In cmdr_AIFight::Detect explicit casts changed x86's register allocation; there the implicit conversion stays (commented).

**Tests.**
- `diff/img_cases.py` x87_virtual_cases: the real functions on both architectures, with buffers laid out per architecture (8-byte pointer fixups on x64, `Case.arch_layout`). The cases cover CBoxZone::GetHalfSize / Distance2, CSphereZone::Distance2, CZoneState::SetDamage, unit_Ship / unit_Submarine::GetWetArea, unit_Ship::GetNoise and Focusable3DObj::HitTest. The returned double and the buffers written are equal bit for bit. Per function, 51 to 320 of 400 cases return a value that is not a float, so a float return on x64 would differ.
- `diff/t_x87.cpp` RunX87Virtual: the callers' chains through a virtual call, compiled as the sites (x86 disassembly checked): x87.v_height, v_halfsize, v_wetarea, v_light, v_noise. GetLight and GetHeight have no image case (scene lights; sh3.exe), so for their bodies this test is the only check. Each body is one exact or single 53-bit operation.
- Found, not from this change: Focusable3DObj::HitTest writes a NaN with the other sign on x64 for degenerate inf inputs (x86 0xffc00000, x64 0x7fc00000). **Accepted by the user (2026-12-18)** as a known difference: every reader treats either NaN the same, and the value is not saved.

**x86 image differences**: none. After each commit and after the full `-Arch both` build, all 28 images are byte-identical to 87843c7e's.

X64_X87_SITES.tsv: the nine rows are now `fixed+test`; no row is open.

**Test runs.**
- Full `-Arch both` build: 0 errors, no C4244 / C4305. All 28 x86 images are SAME as 87843c7e's (`image_same.py --dirs`).
- run_diff_x64.py --quick: 76 exe-side tables equal, all image cases equal, 6 known, 0 unexplained.
- test_coverage.py: PASS.
- run_views.py --vs2022: passed.
- run_all.py --toolchain both --x64 --jobs 1 (main checkout, after the merge, 0a59ae8c): 114 runs, all PASS.
- The full run_diff_x64.py (not --quick), run by the user on 47009373: 147 tables / functions equal, 6 known, 0 unexplained; x86-only: 20 exe-side tables, 5 image cases. PASS.

**Open:** none from this round.

## 12. Guard heap: a test allocator that makes x64 heap bugs fail at once (2026-12-18, branch x64/guardheap)

A test-only allocator for the x64 test builds that makes heap overruns, uninitialised reads, use after free and truncated pointers fail at the faulting instruction (or at the free). It also adds a Kernel scene-load test over the real game files. Nothing here goes into a shipped image: with the define off, all 28 x86 images are byte-identical to the branch point's, and the x64 images differ only by the merged fixes (below).

**The allocator: `Modernization/GuardHeap.h`.** No source includes it. Under `run_all.py --x64 --guard-heap`, `vs2022.py` adds `CL=/DSH3_GUARD_HEAP /FI<GuardHeap.h>` to every x64 cl of the runs. It does the same for the Kernel.dll those runs load (`OUT\x64\kernel_dll_guard`) and for `build_images` (MSBuild: into `<out>_guard`, because MSBuild would not notice a changed CL). Macros replace `malloc`, `calloc`, `realloc`, `free`, `_msize`, `_strdup` and `strdup`. Kernel's EngAlloc / EngFree use malloc / _msize / free, so every engine `new` / `delete` goes through the guard, as do the tests' EngAlloc fakes and the game's own CRT calls.
- **New memory** is filled with 0xCD. A pointer read from it is 0xCDCDCDCDCDCDCDCD, which is non-canonical, so following it faults.
- **The block's end** is rounded up to 16 bytes and touches a no-access page, so a read or write past it faults at the instruction. The up to 15 bytes of slack hold a canary (0xFD), which is checked at free / realloc.
- **Freed memory** is filled with 0xDD and waits in a process-wide quarantine before its region is reused. The quarantine is a named file mapping per process, shared by every module's copy of the header; 16 page-size classes, a ring of 2048, reuse after 512. On reuse the fill is checked (write after free). A double free and `_msize` / `realloc` of a freed block are fatal (exit 98). A region that does not fit the quarantine is decommitted, so later accesses fault.
- **The `_msize` contract:** a tag in the 16 bytes before each block points to its header, so free / _msize / realloc recognise a guarded block from any module. Anything else (CRT-internal memory, a module built without the header) goes to the CRT's own function, as the shared CRT heap of the game allowed.
- **The low 4 GB:** the process's first allocation reserves every free region below 4 GB (nothing committed). Every later allocation then lands above 4 GB: guard blocks, the CRT heap's growth, any VirtualAlloc. A pointer cut to 32 bits (an `(int)` / `(unsigned)` cast of a pointer-carrying `uintptr_t`, a 4-byte slot) no longer compares equal, and following it faults. `SH3_GUARD_LOW4G=0` turns this off.
- **The commit budget:** every guarded block commits a page or more. FileManager's ini round-trip test keeps hundreds of thousands of small blocks alive at once, and guarded it ran the machine out of commit (the next suite's cl failed with C1060). Past `SH3_GUARD_BUDGET_MB` (default 1536) of committed guarded memory per process, new blocks come from the CRT: still filled with 0xCD, but with no guard page, canary or quarantine. `SH3_GUARD_VERBOSE=1` prints a line when that starts.
- **Reports:** a vectored handler prints each access violation's module file, offset and accessed address, and sets SetErrorMode so no crash dialog appears. The heap's own reports name the block and exit with 98.
- **Not covered:** underruns (writes before a block); overruns into the 1-15 byte slack, until the free; blocks past the budget; Intro.dll and StateMachine.dll (static CRT, their own heaps); Kernel's private HeapAlloc heaps (LateBindIndex, LoadTimes); and reads of the wrong field inside an object large enough (the foreign-view class, below).
- **Its own test:** `guardheap/run_guardheap.py` (run_all suite "guard heap", x64) has 9 cases, each with the exit status it must give: ok, overrun, slack, double, uaf_write, uaf_read, uninit, truncate, budget.

**Allocators per x64 image** (dumpbin /imports):
- Most images import only EngAlloc / EngFree.
- Kernel.dll: malloc, free, _msize, plus HeapAlloc (LateBindIndex and LoadTimes, private heaps).
- MessageNet.dll: CRT malloc / free (its own operator new).
- Multiplayer.act: malloc / free / realloc (GSAlloc, A2-MP-10's worker).
- Sound.act: calloc / malloc / realloc / free and GlobalAlloc (libvorbis, Wave.c).
- movietex.act: _strdup, calloc, malloc, free.
- sh3.exe: free / realloc (MisUnits s_pLastAttackers).
- Intro.dll and StateMachine.dll: static CRT.

Every place that mixes malloc / free with EngAlloc / EngFree was checked: MisUnits realloc, LobbyRemote GSAlloc / GSFree / GSRealloc, Master SStabWorker, Replay s_stabCap. Each pairs its own calls; none frees one family's block with the other.

**The scene-load test: `Kernel/run_scene_load.py`** (run_all suite "Kernel scene load", x64; x86 SKIPs). `test_scene_load.exe` drives cEngAnswer::Answer, that is Load.cpp, sGeometry::Load and CreateDrawList, over every scene file (magic a4 0d 6d 71; .dat / .sim / .dsd / .zon / .anm) below the Steam install's and GWX's data folders, read-only. It runs in an empty work folder.
- **Fake D3D9:** a CINTERFACE vtable of generic x64 stubs, with Kernel.dll's IAT entry for Direct3DCreate9 redirected in-process. Buffers are malloc'ed at their requested size and Lock bounds-checks them.
- **Textures:** texture data chunks are dropped, so texture code is not exercised (it is off limits).
- **`--build-plugins`** (what run_all uses) builds every x64 image and loads the 17 x64 plugins first, as sh3.exe's CActLoader does. Their runtime classes register, so the files' controllers are created and load their properties through CRuntimeProps::Load.
- **The world** sits in a zeroed block the size of a CGameSim or more, because plugin controllers read CGameSim members from the world.
- **Finders:** after each scene, every named object is looked up with FindByName and every object with FindByID (the finders' Sweep over sObject::globallist), and the result must match.
- **Diagnostics:** an access violation prints the call stack (module + offset, x64 unwind). `SCENE_TRACE=1` prints each controller's class as it loads.
- **Result:** all 2304 files load (Steam + GWX), with at most 735 objects / 589 geometries in one scene, and all 76236 lookups are correct.
- **The menu path** (menubase, fonts) is not reached by any suite that runs under the guard.

**What the guard proved.** Each fix below was reverted temporarily: the guarded test faulted without it and passed with it.

| fix | without it, under the guard |
|---|---|
| df94ffd4 CreateDrawList header `nEntries * 5 + 1` / sPointSpriteGeometry | write fault on the guard page in sGeometry::CreateDrawList (ADB_JU87Stuka.dat) |
| 76c2ba5a tcIndex memset | CreateDrawList reads 0xCDCD... (scene.dat) |
| 76c2ba5a sMaterial memset | ~sMaterial reads 0xCDCD... (scene.dsd) |
| f1d7ebd3 property-table element sizes | CAllocStrProp::LoadValue <- CArrayProp <- CAllocListProp faults in FacialExpression's table (OFF_Head01.dat) |
| f0b7a8a0 sStdNameFinder::Message `(int)p1` | the finder check follows the sign-extended pointer FFFFFFFF8A4F0F40 and faults (scene.dat) |

**Bugs found by the guard:**
- **8057790a (game, x64 only), cherry-picked to SH3-Modernization-x64 as 1e198d5b.** LipsSyncCtl.h's CListProp "MorphSetNames" (`char **`) gave its element size as 4, which f1d7ebd3's sweep missed. On x64 every crew head's LipsSync controller overran its name list. Found by the scene test with the plugins loaded: a fault in CAllocStrProp::LoadValue on OFF_Head01.dat. Now `sizeof(char *)`; x86 unchanged. All other literal element sizes in the property tables were checked against their element types and are right.
- **4ed06ede (test bug).** test_fmt_mpmsg built its count-9 stream by serializing an 8-slot SStartInfo with m_nPlayers = 9, so the writer read a ninth player past `new SStartInfo`. Its writer-side object now has the same padding as its reader side. MP-102 is unchanged and still reported as a finding.
- **Harness artefacts, not game bugs.** SH3Collisions' CZonesPropsData reads CGameSim::m_equipmentLib from the world, which in the game is always a CGameSim; the harness world is now a zeroed CGameSim-sized block.
- **Texture code (report only, not changed).** sTexture::Load -> ScaleImage does not check CreateOffscreenPlainSurface's result after D3DXLoadSurfaceFromMemory: a failed creation is dereferenced (seen with the fake device, before the harness dropped texture data). There may also be an overrun in ScaleImage's `memcpy(dst ? dst : src, ..., nw * nh)` when it scales up; this is unverified (ValidDim uses `1 << Log2`, probably rounding down).

**Foreign views (8f4af865's class): could run_views.py catch them?** Not as it stood when this section was written (round 6, section 13, has since added class-ID cast and view struct checks that discover such casts). FOREIGN and FOREIGN_VIRTUAL check the pairs someone has listed: a view class, a real class and the members that must coincide, compiled apart, on x86 and x64. They do not discover views. EvLaunchTorpedo's `((sObject *)ammo)->renderControllers` is not a declared view class. It is an existing, unrelated type used as a lens because the x86 offsets happen to coincide (+0xA0), so no table entry exists for it until someone finds the cast. Once found, a FOREIGN entry (`sObject.renderControllers` / `CSimAmmo.m_pTargetInfo`) would pin it, and would have failed on x64 (0xE0 vs 0xA0). Finding such casts needs a source pass instead: casts between unrelated class pointers (neither a base of the other) followed by a member access, for example a clang AST matcher or a grep for `((T *)x)->` where x's type is known. The guard heap catches this class only when the misread offset lies past the end of the real object. A read inside it just returns the wrong field.

**x86 image differences:** none. After the full `-Arch both` build on d78aac5a (with SH3-Modernization-x64 at 8f4af865 merged), all 28 x86 images are SAME as 76c2ba5a's (`image_same.py --dirs`).

**x64 image differences** against the branch point (Kernel.dll from df94ffd4, the rest from 76c2ba5a). Each comes from a merged fix:
- anim (1 byte), BezierWaypoint (1 byte), EnvSim (1448 bytes), EffectManagers: f1d7ebd3.
- LipsSync: f1d7ebd3 and 8057790a / 1e198d5b.
- Kernel.dll (12 bytes): f0b7a8a0.
- EventCamera (2 bytes): 8f4af865.
- SH3Collisions: 8261ec05 (RayHit).
- SH3Sim: 76d24fb0, a8097dae and 8261ec05 (AIFight).
- The other 19 images: SAME.

**Test runs** (on d78aac5a and 4ed06ede, worktree):
- Full `-Arch both` build: 0 errors. The C4244 warnings are the ones already in SH3-Modernization-x64's sources, which this branch matches except for GuardHeap.h.
- run_all.py --toolchain both --x64 --jobs 1: 120 runs, all PASS (it includes the two new suites).
- run_all.py --toolchain none --x64 --guard-heap --jobs 1, all 28 x64 runs: 27 PASS. formats failed in fmt_mpmsg (the test bug, fixed in 4ed06ede).
- After 4ed06ede and the last merge, a guarded rerun of formats, Kernel scene load and guard heap: 3 runs, all PASS.
- Guarded, formats takes about 90 minutes (the fmt_*_stab programs run three settings each). The whole guarded run takes about 3.5 hours.
- test_coverage.py: PASS. Its regenerated CHECKLIST.md differs from the committed one in counts unrelated to this branch and was not committed.

**Open:** none needing a decision. Optional later work: discovering foreign views by a source pass (above), and running the guard over a suite that reaches the menu path (menubase, fonts).

## 13. X3 round 6: foreign views (2026-12-19)

The last two in-game x64 crashes (8f4af865 EvLaunch, fd417819 GameInfoSensor) were a class of their own: code that reads one type's memory through another type whose x86 offsets coincide. Two static checks now look for the class everywhere; the views they find are tied to their owners on both architectures by `layout/run_views.py`, and the checks run in run_all.

### Check 1: class-ID casts (`vs/classid_casts.py`)

From the sources (comments removed, every `#if` branch seen) it builds
- class ID -> class: `GetClassID() { return X; }` (in-class and `Class::GetClassID`), IsKindOf bodies (`id == X || Base::IsKindOf(id)`), template bases `TRuntime<Class, ID, Base, ..>` / `TRuntimeCtl` / `TConfiguratorCtl`, and function-like macros that declare a class with an ID (`SIM_WEAPON_NET`); X through the file's `#define`s, enums (class-scoped first, `enum { CLASS_ID = .. }`) and its `#include`s, then the whole tree. Runtime-class objects (sRuntimeClass descendants return their instances' ID) are left out; a class without its own GetClassID has its first base's. Result: 311 IDs, 720 classes.
- the inheritance graph from the class heads (typedef'd template bases resolved; IsKindOf's `Base::` only where no head names a base).
- every lookup with a class-ID argument: `FindByID(0, ID, ..)`, `FindSubObjectByID(0, ..)`, `HFindByID(0, ..)` (first argument 0: MenuItem::FindByID and instance-ID lookups are other functions), `SimFindCtl`, `SimFindCtlHere`, `ShipFind`, `ShipFindAll`, `SubFind`, `HydroFind`, `FindInHierarchy`, `FindCtl`, ElasticPendulum's `FindController(id, ..)` and CSimLinked's `FindController(0, id, 0)` (p != 0 returns the SIMMSG_QUERYKIND answer, not the class: skipped). The result type is the cast around the call (C cast, `static_cast` / `reinterpret_cast`; not when `->member` follows the call), else the declared type of the variable or member it is assigned to, then the casts of that local in the next 60 lines (until reassigned) or of that member anywhere in the module; an `(intptr_t)` kept in an integer member is followed the same way.
- `R->IsKindOf(ID)` followed by a cast `(T *)R`: in an if / while condition the rest of it and the controlled statement (negated, `if (!R->IsKindOf(..))`: the rest of the block), otherwise the rest of the statement; a cast that fits another ID tested on R in the same condition passes.

A use is a hit when T is a class of the tree but neither the class with that ID (or a descendant keeping it) nor a base of one (a base reached only through a second base is a hit too); a downcast to a descendant is reported as `downcast`. 257 lookups (12 with a non-constant ID: wrappers, `de->GetClassID()`, data-driven IDs), 395 result types checked, 148 IsKindOf + cast sites. **11 hits**, triaged in `docs/modernization/X64_CLASSID_CASTS.tsv` (file, line, id, found, cast, kind, status, note; rows match on file / id / found / cast / kind, so line moves do not matter):

| status | count | sites |
|---|---|---|
| bug-fixed | 1 (+2 on record) | scene.cpp SFogUserData (below); EvLaunch.cpp (8f4af865, now declared `CSimAmmo *`), EventCamera.cpp OnHit (below) |
| harmless (view-checked) | 9 | ISoundCtl, MorphSetData, CSpeechCtl, ISpeechCtl (3), ICameraManager, SUnitObject, IAnimationControl: views tied by run_views FOREIGN / FOREIGN_VIRTUAL |
| harmless | 1 | SimNet.cpp CSimManNet::SerializeState: any CSimController cast to CSimAmmo, only CSimController members read before the switch on GetClassID |
| false positive | 0 | (the cases met while writing the check are handled by the rules above: a cast of `Find(..)->Message(..)`, a lookup in a `?:` condition, IsKindOf windows that ran into the next statement) |

### Check 2: view structs (`vs/view_structs.py`)

Candidates (169): every class / struct with a body in a `*_decls.h`, `*_ext.h`, `_pending_*.h` or `*Stub*.h` header (decls); one whose head line or comment lines above it say "view", name another module's file or image (`Foo.act`, `Module/File.h`) or give "x86 +0x.." (comment); a class name with bodies in two modules (duplicate); a struct declared in a .cpp that something is cast to there (cast); a struct whose first member is a pad array (pad-first); every view of run_views.py's FOREIGN / FOREIGN_VIRTUAL (run_views). The inventory `docs/modernization/X64_VIEW_STRUCTS.tsv` (view, file, reasons, owner, check, note) gives each a check:

| check | count | meaning |
|---|---|---|
| FOREIGN | 31 | run_views.py compiles view and owner apart and compares the members' offsets on x86 and x64 |
| FOREIGN_VIRTUAL | 18 | run_views.py compares the vftable slot, the return type and (new) the parameters' calling-convention classes |
| neutral | 37 | no pointer-sized, padded or int-for-pointer member on either side (float blocks, int records, file records), or a virtual view with pointer / no parameters and no owner in this tree |
| not-a-view | 82 | the module's own type, a class deriving the real one with helpers only, the owner side of a view, macro-declared stand-ins |
| x86-only | 1 | SObjectActionInt (MisUnits.cpp): x64 calls sObject::Action itself (below) |
| real-header | 1 | SOrdnanceDates, removed (below) |

`layout/run_views.py` extensions: a foreign TU line starting with `#` is written as is (a `#define DRAWLIB_EXPORTS` the view needs); FOREIGN_VIRTUAL compiles each distinct TU once (all its asserts together), takes `view type|real type` returns (two pointers) and an optional ninth element, the parameters' ABI classes (`i` up to 4-byte integer, `p` pointer-sized, `q` 8 bytes, `f` float, `d` double) checked by static_assert on both sides: an `int` passed for an `int *` is the same class on x86 and fails on x64 (checked with a deliberately wrong entry); `--part=headers|foreign|virtual` runs one part. New entries: FOREIGN SFogUserData / FogParameters, property sBind / Kernel sBind, sh3commands CamTargetMsg / CameraManager sActivateParams, GameInfoSensor STorpA0 / sh3commands STorpedoTarget; FOREIGN_VIRTUAL ISoundCtl::Enable, CSpeechCtl::Speak, ISpeechCtl::Play / PlayNumber, ICameraManager::Query / Activate / Release / SetFreeCamera, IAnimationControl::Play / SetSpeed / IsPlaying, StateMachineCtl's ILipsSync::Say / ChangeSet, IFacial::ChangeSet, IEyeball::SetTarget, IFontDraw::Draw, IRadarFont::Print / GetHeight, IEngLoaderCallbacks::LoadQuiet, CSMOwner / SMOwner / ISMOwner -> SME::IStateMachine::GetUserData, CEventViewCam::Update / SetActive, ISelection::GetData, camera's sBezier::GetPoint.

### The x64 bugs found and fixed

| file | what | x64 effect |
|---|---|---|
| game/scene.cpp | `SFogUserData { char _pad[0x18]; SFogParams fog; }` over SH3Controllers' FogParameters (a sRuntimeInstance + FogParams): the pad was x86's sizeof(sRuntimeInstance). Now `struct SFogUserData : public sRuntimeInstance { SFogParams fog; }` | the interior fog read 0x20 bytes short of m_Params (inside sRuntimeInstance) |
| SimData/SimData.cpp | FilterByDate read ordnance units (0x20005000) through `SOrdnanceDates { char _a[0x54]; long m_nEntryDate, m_nEntryTime, m_nExitDate; }`; now COrdnanceUnit (SimData.h, the same TU) | the date filter read x86 +0x54 / +0x5C; x64 m_nEntryDate is at +0x7C |
| SH3/Pages/PageUZO.cpp | the UZO overlay's value was `GetData() + 0xdac` of the selection's slot-16 object (CSimController::GetSimMan): _SimMan::m_fLight's x86 offset. Now `&((_SimMan*)sel->GetData())->m_fLight` | read inside m_aLights (x64 m_fLight +0x1B58) |
| DrawLib/DrawingObjects.h, SH3Controllers/RadarView.h | IFontDraw::Draw and IRadarFont::Print, views of sh3.exe's CFontBase::Render, declared its last four parameters `int, int, int, int`; Render takes `bool additive, int *lines, int *drawn, int firstLine` and writes through lines / drawn when they are not 0. Now `int additive, int *lines, int *drawn, int firstLine` | a literal 0 passed as int on the stack leaves the upper half of the 8-byte slot undefined: Render could write through a garbage pointer (DrawLib text, radar range labels) |
| Mission/MisUnits.cpp | SetupUnit called sObject::Action (slot 9) through `SObjectActionInt::Action(int)` with 0 (kept on x86: VS2022 stores a float 0 differently, V1). x64 now calls `unit->m_pObject->Action(0.0f)` (ENG_X64_OR_X86) | the int went to rdx, Action reads dt from xmm1 (garbage dt for network clients' inactive objects) |
| EventCamera/EventCamera.cpp | CHitListener::OnHit read the torpedo controller's object as `((sObject *)m_pSource)->parent`; now `((sController *)m_pSource)->target` | none (the two members have the same offset on x86 and x64); fixed as the same class of read |

**x86 image differences**: none. After the fixes, the full `-Arch both` build: all 28 x86 images SAME as the baseline (`image_same.py --dirs`); no codegen-only differences.

**Tests.** `src/tests/Modernization/run_view_checks.py` runs both checks with `--check` (exit 1 on a hit / candidate without a triage row); in run_all as 'Modernization view checks' ('both': sources only, run once). The views are compiled by 'layout views' (run_views.py, x86 and x64 with --vs2022). Updating: `python -I vs/classid_casts.py --update` / `python -I vs/view_structs.py --update` rewrite the TSVs with the current hits, keeping the triage columns (fixed rows stay on record).

**Limits** (best effort, by design): the result type is followed through one assignment (a local, a member in its module), not through function returns or containers; IsKindOf scopes are syntactic; the view candidates come from naming, comments and casts, so a view that is none of these (an own-looking struct over foreign memory) is found only by check 1 or by review. Raw offset arithmetic (`(char *)p + 0x..`) is not a check of its own; a grep for it found only PageUZO.cpp (fixed) and file-buffer reads.

## 14. X3 round 6b: union views of pointers (2026-12-19, branch x64/unioncheck)

The deck gun crash on x64 (firing after the ammunition page) was the same class as 8261ec05's two: a union keeps 1.4b's dword view of memory that holds a pointer. `wpn_Cannon` (Sim/Cannon.h) has `union { SCannonAmmoStore m_AmmoStore[4]; int m_nAmmoStore[8]; }` with `SCannonAmmoStore = { sObject *m_pShell; int m_nRounds; }`, and sh3.exe's code reads and writes the rounds as `m_nAmmoStore[2k + 1]`: on x86 m_nRounds, on x64 (a 16-byte SCannonAmmoStore) the high half of m_pShell for k = 0, 2 and the wrong store for k = 1, 3. PageShell.cpp zeroing the rounds truncated the shell pointers. 8261ec05 had found AICmdr's `int m_nUnitsAddr` over `m_pUnits` and RayHit's `int m_nAmmoAddr` over `m_pAmmo` by hand. A third static check, `vs/union_views.py`, now finds every such union from the real layouts.

### Check 3: union views (`vs/union_views.py`)

A regex cannot know the x64 sizes, so the check asks the compilers:
1. **Scanner** (sources, comments removed, every `#if` branch seen): every union in src/silenthunter_root, its class and namespace from the brace scopes, split into alternatives: each declarator, an anonymous struct (its members together, nested anonymous aggregates included), a member of an unnamed struct type. A named union type, a union with a declarator, a local union or one outside a class is reported as not analysable (none exists: all 73 are anonymous unions in classes).
2. **TU**: for a .cpp the file itself; for a header the .cpp files of a project (build.json) that include it, directly or through other headers (the same stem and folder first). One TU covers every pending union it includes (pass 1: 5 TUs for the 73 unions); a header's unions are analysed again in the header's own folder's TU when pass 1 used another module (pass 2, the module's configuration: `<MODULE>_EXPORTS`, the DLL view of a header with a client view; 8 TUs). A union whose members a TU's configuration does not have goes to the next TU (pass 1) or is a note (pass 2: SimData's client-only CEventMessage / CEventUpdObj / CEventUpdInst / CUnitGroup unions, not in SimData.dll's own view).
3. **Compiles**: `vs2022.compile_tu` (the project's build.json flags and includes, the 3a flags, the image build's STAB_ENABLED, /Zs) with `/d1reportAllClassLayout`, by the VS2022 x86 and the x64 compiler. The class layout gives each union member's offset. A second compile appends probes: `template struct sh3u_probe<tag, decltype(&Class::member)>;` per member (names in an explicit instantiation are not access-checked, so private members work), whose nested struct `r` has arrays sized kind / sizeof(T) / sizeof(element) (read back from the same layout report) and whose nested struct `d` derives from a class element, so its layout lists the element's members (bases and vfptr included); those members get probes of their own (`decltype(&sh3u_probe<tag, ..>::E::member)`) in the next round until no class is left. The union-bearing TUs take about 40 s for both architectures together.
4. **Atoms and hits**: each alternative becomes atoms (offset, size, pointer or not; array elements apart; class elements expanded) per architecture. An atom that overlaps a pointer atom of another alternative without being exactly it (same offset and size) on x64, while the same atom (same member path) on x86 covers no part of a pointer or exactly one, is a hit. intptr_t over a pointer (8 bytes on x64) is not a hit; a view that already covers part of a pointer on x86 reads the same bytes on x64 and is not one either (CAIPoint's `unsigned char m_cFlags`, the low byte of m_pNotify on both).

The inventory `docs/modernization/X64_UNION_VIEWS.tsv` (file, class, member, overlaps, x64, x86, status, users, note; rows match on file / class / member / overlaps, one per view member and pointer member) gives each hit a status: **bug** (the code uses the view on x64; users named), **safe** (why), **fixed** (kept on record; a hit on a fixed row fails as the bug back).

| status | count | rows |
|---|---|---|
| bug | 1 | Sim/Cannon.h wpn_Cannon::m_nAmmoStore over m_AmmoStore[k].m_pShell: users SH3/Pages/PageShell.cpp (zeroes / sets [2k+1]), Menu/GunSight.cpp, Mission/CrewAI.cpp, game/gameinfo.cpp (read [2k+1]), SH3Sim/Cannon.cpp (Clone memcpy of sizeof(m_nAmmoStore): 32 of x64's 64 bytes), Sim/Cannon.h (ctor memset, the same). Fixed on main by the lead (every user on m_AmmoStore[k].m_nRounds, the int view removed), not on this branch (it would conflict); the row becomes fixed when that lands |
| safe | 1 | Sim/AICmdr.h CAIPoint::m_nFlags over m_pNotify: the slot holds flag bits only; Reset (ctor) clears the whole pointer, the link stores only a whole 0, every m_nFlags write keeps bits 0-6 in the low half; the readers of m_pNotify (AIAirplane's != 0 test, the net copy of 4 bytes with the high half cleared first) see the same value (as 8261ec05 found) |
| fixed | 2 | 8261ec05: SH3Collisions/RayHit.h SRayHit::m_nAmmoAddr, Sim/AICmdr.h cmdr_AIFight::m_nUnitsAddr (now intptr_t, the clears on the pointers) |

**Proof that the check sees the class.** At 7e6cec18 it reports the Cannon row: `m_nAmmoStore[0,1,4,5] over part of m_AmmoStore[0,1].m_pShell; x86 m_nAmmoStore[0,4]: a whole pointer; m_nAmmoStore[1,5]: no pointer`. With 8261ec05's header changes reverted (a temporary working-tree revert, not committed) it adds `SRayHit::m_nAmmoAddr / m_pAmmo` and `cmdr_AIFight::m_nUnitsAddr / m_pUnits`, both `x64 .. over part of ..; x86 .. a whole pointer`. `--dump` prints every union's atoms on both architectures.

**Fixes on this branch**: none (the only bug is Cannon, fixed on main). No game source changed: the x86 images are unaffected.

**Tests.** `run_view_checks.py` (run_all 'Modernization view checks', 'both', run once) runs union_views.py --check after the two source-only checks: exit 1 on a hit without a bug / safe row, a hit on a fixed row, or a union no TU could analyse. It needs the VS2022 toolset (both compilers) and, for the TUs with third-party includes (Sound), SH3_THIRD_PARTY. Updating: `python -I vs/union_views.py --update` rewrites the TSV with the current hits, keeping the triage columns and the fixed rows.

**Limits.** Unions only: a pointer read through a cast (`*(int *)&m_p`) or kept in an int member outside a union is not seen here (the x64 build's C4311 / C4302 errors and checks 1 and 2 cover those). A union element of a union alternative, a bit-field and a base member hidden by a derived one of the same name are not expanded (none met). Each TU is one configuration per architecture: a union text that only an inactive branch of every tried TU has fails the check rather than passing unseen. A view that shifts to another non-pointer member on x64 (Cannon's m_nAmmoStore[2] is m_AmmoStore[1].m_pShell on x86, m_AmmoStore[0].m_nRounds on x64) is reported only through the half-pointer row of the same members.
