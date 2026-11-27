# Audit 2: CommunityPatches, Stability, Kernel and the small engine plugins

Scope: `git diff v1.3 HEAD` in CommunityPatches/, Stability/, Kernel/, camera/, SH3Sound/, Sound/,
StateMachineCtl/, StateMachine/, anim/, Utils/, Particles/, EventCamera/, EffectManagers/, property/, movietex/,
LipsSync/, Intro/, BezierWaypoint/, Modernization/, and the export / alignment check of `re/tools/build_exe.py`.
Read-only audit, HEAD 7934581. Nothing was built or run; every finding is from reading the code.
Paths are relative to `src/silenthunter_root/silenthunter3/src/`.

Counts: 3 crash, 1 crash (sibling site left unfixed), 3 wrong behaviour, 2 "Enabled=0 differs", 9 nits.
No finding of the alignment / fixed-address / static-initialisation-order class in this scope (see the end).

## Findings, most severe first

### A2-CPK-01: a second device reset after a failed one releases the render targets' depth surface twice
- **Severity:** crash (use after free)
- **Where:** Kernel/OTLENG_dx.CPP:593-602 (`ResetDevice`), Kernel/TEXMGR_dx.CPP:75-84 (`sTexture::Release`)
- **Fix id:** KRN-01 ("a second reset after a failed one"), and the path KRN-70 `FixDeviceResetRetry` relies on
- **What is wrong:** KRN-01 made `PrimVB` and the dynamic draw lists' `dl->vb` safe for a repeated `ResetDevice`.
  The render-target loop next to them was left as it is: it releases `d->tex`, `d->depthSurf` and `d->depthTex`
  and then zeroes only `d->tex` and `d->depthTex`. `d->depthSurf` keeps the released pointer. It is only
  overwritten by `t->Load()`, which runs only after a successful `Reset`. `sTexture::Release` has the same
  omission.
- **Trigger:** a render target with a depth buffer exists (`texFormat & 0x40` or format 12), and
  `IDirect3DDevice9::Reset` fails once (alt-tab twice in a row, lock screen, UAC prompt). The next
  `ResetDevice` (the original retries once per frame; KRN-70 retries every 100 ms) calls
  `d->depthSurf->Release()` on the freed surface. The same happens if such a texture is deleted between the
  failed reset and the next successful one.
- **Confidence:** code path confirmed by reading. Whether SH3 has a depth render target alive at that moment,
  and how often `Reset` fails, was not measured.
- **Suggested fix:** `d->depthSurf = 0` in both places (with the fixes on).

### A2-CPK-02: a texture whose creation failed keeps `renderTarget = true`; the next `Update` dereferences NULL
- **Severity:** crash (the KRN-07 fix moves the original crash by one call)
- **Where:** Kernel/TEXMGR_dx.CPP:261 and :309 (`sTexture::Load`), :375-385 (`sTexture::Update`), :397-401
  (`UpdateMipMap`)
- **Fix id:** KRN-07 (also K-SetRenderTarget, KRN-01)
- **What is wrong:** with the fixes on, a failed `CreateTexture` / `CreateCubeTexture` jumps to `done` with
  `d->tex == 0` and returns false. `renderTarget` was already set to true (line 261; line 139 for kind 6) and
  is not cleared. `sTexture::Update` tests only `renderTarget` and then calls
  `((IDirect3DTexture9 *)data->tex)->GetSurfaceLevel(...)`. `done:` also sets `d->autoMip` from the flags, so
  `UpdateMipMap` calls `d->tex->GenerateMipSubLevels()` on NULL. `SetRenderTarget` was guarded
  (K-SetRenderTarget); these two were not.
- **Trigger:** a texture that the game updates (a screen copy of DataFormat 3 such as "SunBackBuffer", or any
  dynamic texture) whose creation fails: out of video memory, or the frames between a failed `ResetDevice`
  and the next one (after a failed reset `Update` sees `renderTarget == false`, calls `Load()` on the
  not-reset device, and the following `Update` crashes).
- **Confidence:** confirmed by reading. Whether D3D9 fails the creation on a not-reset device was not tested.
- **Suggested fix:** set `renderTarget = false` and `d->autoMip = false` on the two failure exits.

### A2-CPK-03: MIS-47 nulls the class cell, and `SMActionInst::PlayAnim` calls through it unchecked
- **Severity:** crash (a use after free became a NULL call; not a new crash case)
- **Where:** StateMachine/StateMachine.cpp:837 (the fix), :465 (`CStateMachine::GetClass` returns
  `*m_ppClass`), StateMachineCtl/SMActionInst.cpp:147-149
- **Fix id:** MIS-47
- **What is wrong:** after `~CStateMachineClass` the surviving instances see `*m_ppClass == NULL`. `Reset` and
  `Update` test for that. `SMActionInst::PlayAnim` does `cls = m_pMachine->GetClass(); cls->GetStateData(state)`
  with no test.
- **Trigger:** a state machine class deleted while one of its instances still gets a PlayAnim action (teardown
  order, the fix's own scenario).
- **Confidence:** code confirmed; the trigger is plausible, not demonstrated.

### A2-CPK-04: KRN-05 leaves the texture-coordinate count of a geometry chunk unchecked
- **Severity:** crash on a malformed `.dat` (original bug left at a sibling site)
- **Where:** Kernel/Load.cpp:735, :751-753 (`sGeometry::Load`)
- **Fix id:** KRN-05
- **What is wrong:** `numVertices`, `numFaces`, the TMAP sets and the NORM block are now bounded by the chunk
  size. `numTexCoords` is not: `new char[numTexCoords * 8]` and `memcpy(texCoords, data, numTexCoords * 8)`
  read past the chunk for a large count and fail in the allocation / copy for a negative one. The TMAP / NORM
  tag test `*(int *)data` also reads 4 bytes when fewer than 4 remain (`n != size`).
- **Trigger:** a mod's geometry chunk with a wrong texture-coordinate count.
- **Confidence:** confirmed by reading.

### A2-CPK-05: GE-06 makes "no sound device" permanent for every sound that ran once without one
- **Severity:** wrong behaviour (Enabled=1 only)
- **Where:** Sound/SSource.cpp:730 (`SoundSourceCtl::Action`), Sound/Sound.cpp:297-320 (`SoundSystemInit`)
- **Fix id:** GE-06
- **What is wrong:** with no device (`!g_bSoundOK`) the fix sets `m_b2EC = true` ("created") although
  `m_pSound` is NULL, so the controller never calls `Create` again. The original retried every frame.
  `SoundSystemInit` is reference counted and tries `DirectSoundCreate8` again on every later call while
  `g_bSoundOK` is false, so the device can appear later in the same run.
- **Trigger:** the sound device is unavailable at the first init (held exclusively by another program,
  unplugged) and available at a later `SoundSystemInit`. Every `SoundSourceCtl` that had an Action in between
  (the menu sounds live for the whole session) stays silent; in the original they start to play.
- **Confidence:** code confirmed; the scenario is plausible, not tested.

### A2-CPK-06: COL-100 rejects a property-format BezierWP block shorter than 24 bytes
- **Severity:** wrong behaviour (Enabled=1 only; needs a rare block)
- **Where:** BezierWaypoint/BezierWaypoint.cpp:295 (`BezierWP::Load`)
- **Fix id:** COL-100
- **What is wrong:** `STAB_RETV(size < 24, 0)` runs before the format test. 24 is the size of the old fixed
  record. A property-format block is ID (8) + "BezierWP\0" (9) + property records, i.e. 17 bytes or more. A
  block of 17 to 23 bytes is valid for the original (`strcmp` at data + 8 stays inside it, then
  `GetRuntimeClass()->Load`), and is now dropped.
- **Trigger:** a waypoint saved with no or one very short property record. I did not find out whether the
  editor ever writes one.
- **Confidence:** plausible.
- **Suggested fix:** test the name first when `size >= 17`; apply the 24-byte limit only to the old record.

### A2-CPK-07: KRN-44 waits 30 s on the main thread, and the object is still freed under the loader thread
- **Severity:** wrong behaviour / hang (Enabled=1 only)
- **Where:** SH3Sound/SdMusic.cpp:279-281 (`SdMusic::~SdMusic`)
- **Fix id:** KRN-44
- **What is wrong:** the destructor now sleeps up to 2000 x 15 ms (was 200 x 15 ms) and then returns without
  freeing the buffers. The return does not stop the deleting destructor from freeing the `SdMusic` object
  itself, and the loader thread writes `m_bLoaded` and `m_Load` into it. So the case the fix is for still ends
  in a write to freed memory, after a 30-second freeze instead of a 3-second one.
- **Trigger:** the music loader thread still running when the scene is unloaded (a slow or stalled file read).
- **Confidence:** confirmed by reading; not a regression in outcome, the freeze is 10 times longer.

### A2-CPK-08: `ExtAnimLink` links its `sAutoPointer` into the controller with the fixes off as well
- **Severity:** Enabled=0 differs (object structure only)
- **Where:** anim/ExtAnim.h:86
- **Fix id:** COL-96 (A part)
- **What is wrong:** `m_Ref.Assign(ctl, NULL, NULL, 0)` is unconditional; only the reader `Ctl()` tests
  `StabOn()`. With Enabled=0 every linked `ExtAnimCtl` still gets an extra entry at the head of its
  `subObjects` list. I found no code that misbehaves on it (sweeps and `Clone` handle an `sAutoPointer`), but
  it is not the v1.3 state.
- **Confidence:** confirmed by reading.
- **Suggested fix:** `if (StabOn()) m_Ref.Assign(...)`.

### A2-CPK-09: KRN-60 and KRN-62 are not behind the master switch
- **Severity:** Enabled=0 differs (only in the cases that read out of bounds or through a stale pointer)
- **Where:** CommunityPatches/CPWolfpack.cpp:72 (`IsMissionUnit`), CPHsieCrewCalc.cpp:179-189,
  CPPatrolGridCalc.cpp:65-82, CPStieblerSimCalc.cpp:113-118
- **Fix id:** KRN-60, KRN-62
- **What is wrong:** these four changes have no `StabOn()` test (KRN-61 in SH3Sound/CPSound.cpp has one).
  WRITING_FIXES.md says every fix stays behind `[Stability] Enabled`. Results are the same wherever the
  original stayed in bounds. One visible difference: `RadarTurmsOf` with `r` shorter than 5 characters now
  always hides the node, where the original compared the byte after the terminator.
- **Confidence:** confirmed by reading.

### Nits

- **A2-CPK-10 (nit, MIS-41, StateMachine/StateMachine.cpp:83):** `ReadString` now keeps the last character of
  a string that ends at the end of the stream without a NUL; the original cut it (`dst[n - 1] = 0`). For
  n >= 1 that was not a fault, so category A changes a result here. Trigger: a state-machine file whose last
  string is unterminated. Confirmed by reading.
- **A2-CPK-11 (nit, MIS-46, StateMachine/StateMachine.cpp:870-893):** the fix covers the transition that
  fires. If a condition's `Execute` reallocates `m_transitions` and returns false, the loop still does `++it`
  on the invalidated iterator. Plausible.
- **A2-CPK-12 (nit, WRITING_FIXES rule 5):** two new constructs that stage 3 will trip over:
  Utils/Geometry.cpp:113 walks from `bboxMin` into `bboxMax` through one pointer (GE-18), and
  StateMachine/StateMachine.cpp:883 computes a member offset as `(int)&((CTransition *)0)->m_cond` (MIS-46; a
  pointer-to-int truncation on x64; `offsetof` does the same). Confirmed by reading.
- **A2-CPK-13 (nit, Stability/Stability.h:108-113, Stability/Stability.cpp:36-45):** a switch is off only for
  the exact value `0`. `Enabled=0 ; off` (GetPrivateProfileString keeps the trailing comment), `00`, `off`,
  `false` and `no` all leave the fixes on, silently. Confirmed by reading; the Win32 behaviour is from memory.
- **A2-CPK-14 (nit, CommunityPatches/CPInterface.h:66 and :150-152):** the comment says a plugin built for the
  0x44-byte `CPPluginOptions` treats the new field as off with an older 0x40 exe. `CPFindInterface` rejects
  the whole interface when `options->size < sizeof(CPPluginOptions)`, so with a 0x40 exe every plugin-side
  community-patch feature is off, not only `fixFoggyStormsRainTime`. No effect while all images are built
  together.
- **A2-CPK-15 (nit, KRN-65, Modernization/Modernization.cpp:818-836):** the per-camera view table has 4
  entries and evicts round-robin. With a fifth camera passing through `Mod_SceneSetParameters`, the evicted
  camera's read-back values are remapped again (the bug KRN-65 fixes). Entries are never cleared when a camera
  is deleted. Plausible; I did not count the game's cameras.
- **A2-CPK-16 (nit, unchecked allocations in new fallback code):** Kernel/OTLENG_dx.CPP:890 (`s_PrimScratch`
  malloc result is not tested, KRN-01); Particles/ParticleGenerator.cpp:324 (the one-element fallback
  `EngAlloc`, COL-69); Kernel/OTLENG_dx.CPP:3143 (`sPointSpriteGeometry::UpdateDrawList` tests `vb` but not
  the `Lock` result, where `sGeometry::UpdateDrawList` tests both, KRN-07). Each needs a second failure in a
  row.
- **A2-CPK-17 (nit, KRN-13, Kernel/MultiSample.cpp:386-417):** the query table is searched linearly on every
  `StartCounter` / `Poll` and never shrinks. It holds one slot per `sOcclusionQuery` address ever seen, so it
  stays small unless queries are created and destroyed for the whole session.
- **A2-CPK-18 (nit, re/tools/build_exe.py:150-168):** the alignment check works as written (a missing symbol
  fails the build). Its limits: a fixed list of eight symbols of one file, sh3.exe only (no DLL is checked),
  and only named globals (a `movaps` on a heap block would not be seen). The link also runs with
  `/FORCE:MULTIPLE`, which turns a duplicate definition into a silent pick of the first one.

## Checked, no issue found

Each was read against v1.3 for the Enabled=0 path and for the fixed path.

- **Stability/:** `StabOn` (exe and DLL forms), `STAB_SWITCH` caching, the two exports, `IniPath` (missing
  file or key gives the defaults). Lazy reads only, so no static-initialisation-order dependence: a DLL may
  ask before `WinMain`.
- **CommunityPatches/ (GwxCompat removal):** `CP_SHARED` is now `g_cpLive`, zeroed in `InterfaceStartup`
  before `version` is set; `guiDials` written after the clear; `ResetSceneState` still clears offsets
  0x100-0x1eff and keeps 0x004 / 0x008; every former `g_gwxBlock.d` user goes through `CP_SHARED`; no reader
  of the removed `.pconst` constants is left; `CPPluginOptions` is 0x44 bytes with all earlier offsets
  unchanged; the three new options reach `PluginOptionsOf`; `IsMissionUnit` offsets (0x7e4, 0x27ac) match
  scene.h and SimData.h.
- **Kernel:** KRN-02, KRN-03, KRN-04, KRN-06, KRN-08, KRN-09, KRN-10, KRN-14 (every non-zero chunk type reads
  `data`), K-Controllers (1), (2), (4), K-ComputeNormals, K-TMAP, K-gliReadTGA, GE-01, GE-20, GE-21, GE-22,
  GE-24, GE-27, GE-28, K-CreateDrawList16 (split bound, hash quirk, rebased indices and `DrawBatch`,
  `sDrawList::rebased` initialised, original path intact with the fixes off), KRN-70 `RecoverDevice` (message
  pumping, WM_QUIT re-posted, give-up, engine closed while waiting), the MSAA target across a failed and a
  successful reset.
- **camera/:** GD-01 (reference count traced through `RemoveChild(later)` and `sObject::Action`), GD-02,
  GD-04, GD-05, GD-06, GD-07, GD-08, GD-09 (copy constructors leave the new `sAutoPointer`s default-built;
  the destructor's early return skips nothing else), GD-10, GD-11, GD-12, GD-13 `ClampCameraZoom`, GD-14,
  GD-15, GD-16, GD-24, GD-25, UI-03 (`Link(0)` is handled), UI-19.
- **SH3Sound/, Sound/:** KRN-61, GE-03, GE-04, GE-05, GE-07, GE-08, GE-11, GE-12, GE-13, GE-15, KRN-40,
  KRN-41 / KRN-43, KRN-42, KRN-45, KRN-46.
- **StateMachine/, StateMachineCtl/:** MIS-39, MIS-40, MIS-42, MIS-43, MIS-44, MIS-45, MIS-48, MIS-49,
  MIS-50, MIS-51, MIS-56 (`DllMain` runs before the CRT's static destructors).
- **anim/:** COL-54, COL-55, COL-83, COL-84, COL-96 (B part), COL-97.
- **Utils/:** KRN-12, KRN-30, KRN-32, GE-16, GE-17, GE-18 (result).
- **Particles/:** COL-59, COL-66, COL-68, COL-88 (flags fit the padding, `ENG_ASSERT_SIZE` holds; the two
  element sizes differ), COL-98.
- **EventCamera/:** UI-38 (the `EvLaunch*` classes have no property descriptors, so the member inserted after
  `m_pEventCamera` shifts nothing that is addressed by a literal offset; `CEventCamera` grows at the end).
- **EffectManagers/:** COL-56, COL-58, COL-79, COL-80, COL-91.
- **property/:** COL-70, COL-71, COL-72. **movietex/:** UI-02, UI-37, GD-21. **LipsSync/:** KRN-50.
  **Intro/:** UI-40. **BezierWaypoint/:** COL-94. **Modernization/:** KRN-66.
- **Layout-dependence sweep of the scope:** no SSE or aligned-data use (the only inline asm is x87 in
  Kernel/Math.cpp), no literal image addresses used as pointers, no cross-file adjacency. New members sit at
  the end of their classes, or in classes without literal-offset properties.
- **Hot paths:** the added per-frame work is a cached-flag test per site; the largest items are a 704-byte
  `memset` per `FastParticleGenerator::BeforeRender` (COL-98) and three `FindSubObjectByID` calls per
  FollowPathMonitor action (GD-07, not per frame).
- **Determinism:** nothing in this scope writes to a save or feeds the simulation, except through the
  B switches documented in GAMEPLAY_FIXES.md (`FixCollisionBoxRotation`, `FixDegenerateCollisionFaces`,
  `FixStateMachineVarBetween`, `FixKernelControllers`).
