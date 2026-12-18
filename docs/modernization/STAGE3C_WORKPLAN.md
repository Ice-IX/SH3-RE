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
| X4 | **Tests on x64:** run_all with an x64 column for the native suites (the emulator suites against the original stay x86); the function differential harness with an x64 column against our x86 (target: bit-identical) | suites |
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
