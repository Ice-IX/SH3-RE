# Audit 3: reconstruction differences in Kernel.dll, EnvSim.act and Sound.act

Read-only audit of the DIFF functions of three rebuilt images against the original Steam binaries
(`vanilla\steam\Kernel.dll`, `EnvSim.act`, `Sound.act`). The question for each function: is the difference in
the compiled bytes only code generation, or does our source do something else than the original?

**Result: 171 of 171 DIFF functions checked. One real behaviour difference (A3-KES-01, Sound.act). One latent
defect in our own MSAA addition (A3-KES-02). Everything else is code generation, float-sum precision of 1-2 ulp,
or a NaN-only compare form.**

| Image | DIFF functions | Codegen / reloc only | Precision-only | NaN / -0 only | Behaviour difference |
|---|---|---|---|---|---|
| Kernel.dll | 71 | 68 | 3 | 0 | 0 |
| EnvSim.act | 50 | 44 (3 of them differ for NaN) | 6 | 0 | 0 |
| Sound.act | 50 | 47 (1 of them differs for NaN) | 1 | 1 | 1 |

## Method and limits

- **Compared builds.** No compiler was run (it lives in `E:\tools`). The originals were compared with builds
  already on disk from the v1.3 source: `build\fix_env2\kernel\Kernel.dll` and `build\fix_env2\envsim\EnvSim.act`
  (built 7 minutes before the v1.3 commit) and `build\native_final\sound\Sound.act` (Sound and Kernel sources are
  unchanged between that build and v1.3). Each has a map file.
- **Tool.** A capstone script disassembles each DIFF function from both images, names call targets (map, reports,
  imports), shows float constants by value and strings by content, and aligns the two listings. A second script
  compares the multisets of immediates, field displacements, float constants, imports, conditional jumps and
  non-commutative operations per function. Scratch: `C:\Users\imthe\AppData\Local\Temp\claude\audit3_kern\`
  (`fdiff.py`, `hunks.py`, `msets.py`, `out\<image>\<address>.txt`).
- **DIFF set.** From `re\progress\{kernel,envsim,sound}`. For Kernel the `.ltcg.json` report of a TU replaces its
  plain report (the plain compile has no cross-TU inlining), which leaves 71 functions.
- **Execution.** 27 of the 44 non-D3D Kernel functions were also run in both images under unicorn on the same
  random inputs, at x87 precision 53, 24 and 64 bit, with written memory and logged D3D calls compared bit for bit.
- **Limits.**
  - Stack-slot displacements (`[esp+K]`) and branch targets are normalised in the alignment. A wrong slot or a
    branch to a different but same-looking block inside an otherwise identical line would not show. Reordered
    functions were read on the raw listings; exceptions are named in the tables.
  - `III_dequantize_sample` (Sound, mpglib) was not traced branch by branch over its whole length.
  - `cEngAnswer::Answer`, `sCamera::Pick`, `WriteText`, `SortObject` and all Kernel D3D functions were read, not
    executed by this audit. The D3D functions rest partly on the earlier call-tree emulation of K4 / K5, which this
    audit spot-checked but did not repeat.
  - Jump tables were compared for `cEngAnswer::Answer`, `CPlaylist::Action` and `SoundSourceCtl::Message` only.
  - libvorbis / libogg in Sound.act were not audited: the original holds VC6-built objects, our build compiles
    libvorbis 1.0 / libogg 1.0 from the release sources with VC7.1. Decode output equivalence is not verified here.

## Findings

### A3-KES-01: CPlaylist::PrepareSound stores the track index where the original stores its second argument

- **Function:** `CPlaylist::PrepareSound`, SOUND 0x10001ae0.
- **Source (v1.3):** `Sound/Playlist.cpp:54` and `:80`; still the same at HEAD (`Playlist.cpp:80`).
- **Original** (four pushes on entry, so the arguments are at `[esp+0x14]` and `[esp+0x18]`):
  ```
  mov eax, dword ptr [esp + 0x18]      ; the second argument
  mov dword ptr [esi + 0x2b0], eax     ; s->m_n2B0 = arg2
  ```
  The track index is read from `[esp+0x14]` (`mov ebx,[esp+0x14]; mov [ecx+ebx*4],esi`).
- **Ours:** `mov dword ptr [esi + 0x2b0], ebp` with ebp = the first argument.
  ```cpp
  void CPlaylist::PrepareSound(int i, int)
  ...
          s->m_n2B0 = i;
  ```
- **Effect:** `m_n2B0` is the `prefill` argument of the `CSSource` constructor (`SSource.cpp:397`,
  `Sound.cpp:500/618`). It matters for files longer than 16 s; shorter files force prefill = 1 (`Sound.cpp:560`).
  The callers pass the right value: `Prepare` passes 1 in the immediate mode and 0 in the update mode
  (`Playlist.cpp:533/564`), the loader thread passes 1 (`:158`).
  - Track 0 of every playlist is never prefilled. Its first decode moves from the prepare step or the loader
    thread to `CSSource::Play()` on the caller's thread.
  - Tracks 1 and up are prefilled synchronously in the update mode, where the original defers them. `m_n178`
    then stays 1, which also changes the playlist's load-state tests (`Playlist.cpp:107`, `:136`).
  - Expected symptom: a hitch when the first music track starts, and different wait states of playlists. The
    audio data itself is not wrong.
- **Why it was missed:** `Playlist.h:128` ("the second argument is never read"), `Playlist.cpp:533`,
  `re/docs/sound.md:345` and `docs/dll-rebuild/P11.md:165` all record that belief and list the function as
  functionally equal.
- **Fix shape:** name the parameter and store it (`s->m_n2B0 = threaded;`).
- **Confidence:** high. Read independently twice on the original's listing.

### A3-KES-02: MSAA: withdrawing the request while the target is active stops the resolve (our code, latent)

- **Function:** `SetMultiSampling` and the `MS_PRESENT` hook in `PresentFrame` (KERNEL 0x100115c0).
- **Source (v1.3):** `Kernel/MultiSample.cpp:61-69`, `Kernel/KernelImpl_D3D.h:154`, `Kernel/OTLENG_dx.CPP:675`;
  unchanged at HEAD.
- **Original:** `PresentFrame` calls `EndScene` and then `Present`; there is no multisampled target.
- **Ours:**
  ```cpp
  #define MS_PRESENT()            if (MsRequest) MS_Frame();          // PresentFrame, before Present
  ...
      MsRequest = ms::NormalizeRequest(samples);      // SetMultiSampling
      ...
      if (!MsActive)
          MsStatus = MsRequest ? KERNEL_MS_PENDING : KERNEL_MS_OFF;
  ```
  The resolve into the back buffer is gated on the request, not on the active target.
- **Effect:** after `SetMultiSampling(0, q)` with the target active, the game keeps rendering into the
  multisampled target, `MS_Frame` is no longer called and `Present` shows the last resolved frame: a frozen
  picture until the next device reset (`MS_BEFORE_RESET` tests `MsActive` and destroys the target).
- **Reach:** not reachable in the game today. `Modernization.cpp:197-203` calls `SetMultiSampling` once, before
  `Init3DEngine`, and only with a count above 0. It is an exported function, so a later options page or another
  client would hit it.
- **Fix shape:** gate the hook on `MsRequest || MsActive` and let `MS_Frame` destroy the target when the request
  is 0.
- **Confidence:** medium (source reading; not run).

The rest of the MSAA addition changes nothing in the original paths when no request is made: every hook sits
behind `MsRequest` or `MsActive`, both 0 by default, and `SetAntiAliasing` is the original's statements moved to
`MultiSample.cpp`. With a request, the points checked were: render-target passes (`SetRenderTarget` saves and
restores our target and puts the texture's own depth surface, so a multisampled depth never meets a texture);
`GrabScreen` (every caller copies a same-size rectangle, so the copy from the multisampled target is a plain
resolve); device reset (target, depth and the saved auto depth surface are released before `Reset`); the
calibration draw (Kernel uses FVF only, no vertex declarations, so `GetFVF` / `SetFVF` restores the state). The
32-slot query table is the known KRN-13, already fixed at HEAD.

### A3-KES-03: SoundSourceCtl::IsEnded compares floats where the original compares their bits

- **Function:** `SoundSourceCtl::IsEnded`, SOUND 0x10008170; `Sound/SSource.cpp:500`.
- **Original:** `fstp dword ptr [esp + 8] / mov ecx,[esp+4] / mov edx,[esp+8] / xor eax,eax / cmp ecx,edx / sete al`.
- **Ours:** `return pos == size;` compiled to `fucompp / fnstsw ax / test ah,0x44 / jp`.
- **Effect:** differs only for NaN and for +0 against -0. A NaN pair needs a file with `m_nBytesPerSec == 0` and
  size 0; then the original's playlist advances and ours waits on that track for ever. Not reachable with a
  valid file. Already noted in `re/docs/sound.md:93`.
- **Confidence:** high that it differs, low practical impact.

### A3-KES-04: sObject::RecCloneSubHierarchy sums the child translation in another order

- **Function:** `sObject::RecCloneSubHierarchy`, KERNEL 0x1000eba0; `Kernel/Object.cpp:738-747`.
- **Original** (ChangeParent and ComposeTransform inlined, rows y and z of `world.t`):
  `fld [eax+0xc] / fmul [ecx+0x24] / fld [eax+0x10] / fmul [ecx+0x28] / faddp / fld [eax+0x14] / fmul [ecx+0x2c] / faddp / fadd [eax+0x28]`
  = ((m10·t0 + m11·t1) + m12·t2) + T1.
- **Ours:** `src->child->ChangeParent(this, false);` under `#pragma inline_depth(0)` calls the out-of-line
  ComposeTransform, which computes ((m11·t1 + m12·t2) + m10·t0) + T1.
- **Measured** (both images executed, 300 generated hierarchies per control word): identical at 53 and 64 bit;
  at 24 bit (D3D's mode) 145 of 300 differ by 1-2 ulp in `child->world.t[1]` / `t[2]`.
- **Effect:** none expected. `local` is untouched and `local.flag` is set, so the next matrix update should
  overwrite the value (not traced).
- **Documentation:** the call instead of the inline is a documented FITTED choice (`docs/dll-rebuild/K3.md:69`,
  `re/docs/kernel.md:166`), but K3.md calls the result "bit-exact world transforms", which does not hold at 24 bit.
- **Confidence:** high.

### A3-KES-05: sCamera::LowRender sums the mirror determinant in another order

- **Function:** `sCamera::LowRender`, KERNEL 0x10012c90; `Kernel/OTLENG_dx.CPP:1421`.
- **Original** (after the three cross products, st0 = n2, st1 = n1, st2 = n0):
  `fld [esp+0x48] / fmul st(1) / fld [esp+0x44] / fmul st(3) / faddp / fld [esp+0x40] / fmul st(4) / faddp / fcomp 0.0`
  = (m22·n2 + m21·n1) + m20·n0.
- **Ours:** `fld [esp+0x44] / fmul st(2) / fld [esp+0x40] / fmul st(4) / faddp / fld [esp+0x48] / fmul st(2) / faddp / fcomp 0.0`
  = (m21·n1 + m20·n0) + m22·n2. The source has the original's order:
  ```cpp
  bool front = (g->_unk_0xa5 >> 3 & 1) ^ (tr.m[2][2] * n[2] + tr.m[2][1] * n[1] + tr.m[2][0] * n[0] < 0);
  ```
  The LTCG build of our source associates the sum differently.
- **Effect:** the value is only compared with 0 to pick the cull mode of a draw-list object. The sign can differ
  only when the determinant of the object's rotation is within rounding of 0 (a degenerate, zero-scale
  transform). No visible effect expected.
- **Documentation:** K4.md lists LowRender as IDENTICAL by emulation; its cases evidently never produced a
  determinant near 0. The frames of both sides use the same slots here (the cross products read the same
  `[esp+0x28..0x3c]`), so the reading is not a slot artefact.
- **Confidence:** medium-high (disassembly reading; not executed).

### A3-KES-06: precision-only differences in EnvSim (float or double round trips, sum order)

All are at most 1 ulp of the type involved, and none changes a branch for ordinary values.

| Function, address | v1.3 source | Original | Ours |
|---|---|---|---|
| `EnvDate::JulianDay` 0x10007530 | `SEnvMgr.cpp:961` (`return jd + d + floor((m + 1) * 30.6001) + b - 1524.5;`) | `fld [jd]; fadd [d]; faddp st(1); fadd [b]` = (floor + (jd + d)) + b | `fadd [jd]; fadd [b]; fadd [d]` = ((floor + jd) + b) + d |
| `Nutation` 0x100077c0 | `SEnvMgr.cpp:1005` | stores L and L' to double locals (`fstp qword [esp+0x14]`, `[esp+8]`) and reloads | keeps them on the x87 stack |
| `MoonEquatorial` 0x10007ce0 | `SEnvMgr.cpp:1093` | T²·T·5.036111e-07 in the register | stores T²·T to a double (`fst qword [esp+0x48]`) and reloads |
| `SEnvMgr::RandomWeather` 0x100099e0 | `SEnvMgr.cpp:1656` (`float yr = z < 0.0 ? 1.0f - year : year;`) | `fst dword [esp+0x20]` ... `fld 1.0; fsub dword [esp+0x20]` (1 - (float)year) | `fsubr dword [1.0]` on the unrounded value. Southern hemisphere only; documented in P4.md |
| `SEnvMgr::Init` 0x1000cdf0 | `SEnvMgr.cpp:2240` (sun altitude clamp) | compares against the unrounded scale·altitude | compares against the stored float |
| `ShipWake::Action` 0x1000f860 | `ShipWake.cpp:283` (velocity z) | `fsub [this+0xc8]; fstp dword [esp+0x24]` ... `fmul dword [esp+0x24]` (rounded to float before · 1/dt) | `fsub [ebp+0xc8]; fmul st(1)` (unrounded) |
| `EnvColors::FindWeather` 0x10002cb0 | `EnvColors.cpp:101` | compares the register, rounds at the store | spills to float before the clamps; the stored result is the same in every case |

Confidence: high that they are harmless.

### A3-KES-07: compare forms that differ only for NaN

| Function, address | Original | Ours | NaN outcome |
|---|---|---|---|
| `DeltaT` (EnvSim 0x10006340) | `test ah,1; jne` | `test ah,5; jnp` | a NaN year takes the other branch |
| `SEnvMgr::UpdateSun` (EnvSim 0x10008b60) | `test ah,1; jne` on `m_fSunAltitude < 0` | `test ah,5; jp` | a NaN altitude picks the other twilight formula |
| `VisualDamage::OnHit` (EnvSim 0x10012a20) | `fld D; fcompp; test ah,5; jnp` | `fcomp D; test ah,0x41; jp` | a NaN distance: original skips the face, ours marks it |
| `CPlaylist::Action` (Sound 0x10002b90, `Playlist.cpp:772`, case 0x84) | `fcomp [esi+0x358]; test ah,1; jne <wait>` | `fcomp; test ah,5; jp <play>` | a NaN time or delay: original waits, ours plays |

None is reachable with sane data. Confidence: high that they differ, negligible impact.

### Known before this audit, confirmed

- `sCamera::LoadModelViewMatrix` (KERNEL 0x10012a90, `OTLENG_dx.CPP:1296-1298`): the texgen inverse-world
  translation sums in another order (y: (t1·m11 + m21·t2) + t0·m01 against the original's (m21·t2 + m01·t0) +
  t1·m11; z alike). This is K4's documented precision exception; the reading here found the same and nothing more.
- `sTransform3DController::Action` (KERNEL 0x10005310): calls `ActionComposeOriginal` (`ActionOrder.cpp`) instead
  of two inlined ComposeTransform calls. 1,200 executed runs at 53 / 24 / 64 bit: 0 different.

### Notes on the reports and docs

- The Sound report entry `??1CMp3File@@UAE@XZ` at 0x10006320 is bound to the wrong function: that address is
  `OggRead`. `OggRead` was compared by hand with ours (0x10006530): same code, block order only. The CMp3File
  destructor exists only inside the scalar deleting destructor in both images and is identical there.
- The layer3 reports' ".rdata#3 contents" relocation errors (init_layer3, III_get_side_info_1/2, III_i_stereo)
  come from another layout of the TU's read-only block. Every table the DIFF functions reference (tabsel_123,
  freqs, slen, stab, pretab1/2, bandInfo, the 32 Huffman tables, htc) has the same contents in both images.
- The compared EnvSim build contains the ENVSIM_CP gate blocks in `SEnvMgr::Animate`. They are intended
  additions behind byte gates that are 0 without the plugin interface; with the gates 0 the function is equivalent.

## Every DIFF function checked

Verdicts: **codegen** = register choice, block order, frame slots, load scheduling, inlining; **reloc** = no
instruction differs, only data layout; **precision** = same expression, other rounding point or sum order;
**NaN** = differs for NaN (or -0) only; **behaviour** = a real difference. "EMU" = both images executed and
compared by this audit.

### Kernel.dll (71)

| Address | Function | Verdict | Reason |
|---|---|---|---|
| 10001f70 | sTextureManager ctor | codegen | one store moved two lines up |
| 10002320 | sGeometry::operator= | codegen | +0x88..+0x94 copied as four moves instead of through two pointers |
| 100040b0 | sTransform3DController ctor | codegen | order of member stores |
| 100048e0 | sFloatController::Load | codegen | EMU 450 Load+ComputeValue chains, 0 different |
| 10004950 | sFloatController::ComputeValue | codegen | EMU 450; Bezier expression also traced by hand |
| 10004a50 | sByteController::Load | codegen | EMU 450 |
| 10004b00 | sVectorController::Load | codegen | EMU 450 |
| 10004b80 | sVectorController::ComputeValue | codegen | EMU 450; p0/p1 from memory instead of the x87 stack |
| 10004ce0 | sQuatController::InitCacheData | codegen | EMU 600 incl. equal and negated quaternions |
| 10004dc0 | sQuatController::Load | codegen | EMU 450 |
| 10004ea0 | sQuatController::ComputeValue | codegen | EMU 450 |
| 10004fe0 | sRGBAController::Load | codegen | EMU 450 |
| 100050d0 | sRGBAController::ComputeValue | codegen | EMU 450 |
| 10005250 | sTransform3DController::Load | codegen | EMU 450; same argument order into SetRotation |
| 10005310 | sTransform3DController::Action | codegen | documented helper ActionComposeOriginal; EMU 1,200 at 53/24/64 bit |
| 10005710 | sFloatArrayController::Load | codegen | EMU 750 (mask on/off, flag 0x80) |
| 10005860 | sFloatArrayController::ComputeValue | codegen | EMU 750; base registers swapped consistently |
| 10005ab0 | sFloatArrayController::Reset | codegen | EMU 750; memory identical |
| 10006590 | sLight ctor | codegen | pop one line earlier |
| 10006b60 | ResetLightSlots | codegen | EMU 400; same LightEnable / SetRenderState calls |
| 10006c80 | ActivateLight | codegen | EMU 800; same SetLight calls and D3DLIGHT9 bytes |
| 100078a0 | cEngAnswer::Answer | codegen | every hunk read; six jump tables equal; one mirrored tail merge. Not executed |
| 10009d60 | sGeometry::Load | codegen | two address-mode spellings and a string symbol |
| 1000a670 | Transform3D::SetRotation | codegen | EMU 120 per axis mode 0..6 |
| 1000afe0 | PointInsideTriangleQuad | codegen | EMU 1,200 |
| 1000b200 | PointInsideExtendedTriangleQuad | codegen | EMU 1,200; operands swapped, same terms and signs |
| 1000bd60 | sBiCubicEvaluator::SetTriangle | codegen | EMU 600 |
| 1000bf20 | sBiCubicEvaluator::EvalY | codegen | EMU 600; also traced by hand |
| 1000c050 | sBiCubicEvaluator::ComputeMeshNormals | codegen | EMU 450 |
| 1000d110 | sGeometry::ComputeBoundingBox | codegen | EMU 600 incl. 0 vertices |
| 1000d4e0 | sGeometry::RayIntersect | codegen | EMU 1,200 (819 hits) |
| 1000d900 | ConnectFaces | codegen | EMU through CreateStrips, its only caller |
| 1000dac0 | sGeometry::CreateStrips | codegen | EMU 300 grid meshes; result buffer identical |
| 1000eba0 | sObject::RecCloneSubHierarchy | precision | A3-KES-04: 24-bit 145/300 differ by 1-2 ulp |
| 1000eca0 | sObject::RayIntersect | codegen | `shr al,2` against `shr eax,2` on a zero-extended byte |
| 1000eff0 | AddVisibleSector | codegen | register choice |
| 1000f070 | sSectorAlignedBox ctor | codegen | vftable store after the zeroing |
| 1000f1c0 | sMaterial ctor | codegen | one xor moved |
| 1000f7d0 | sCamera::SetParameters | codegen | EMU 900; camera block identical |
| 1000fe30 | sCamera::Pick | codegen | ray origin through a pointer, distance reloaded from memory. Not executed |
| 10010020 | sCamera::WriteText | codegen | font loop counts down, colour scaled before the store, blocks merged differently. Not executed |
| 10010860 | sCamera::SortObject | codegen | pool stores and the binary search traced; registers only |
| 10011710 | SetStageState | codegen | 64-bit xor with the halves loaded in another order |
| 100123e0 | SetPointSpriteStates | codegen | static-init store order; if/else blocks swapped with inverted jump |
| 100125d0 | sCamera::EnableTexGen | codegen | the projected-mode column copy stores the same value by `fst`/`fstp` instead of a reload |
| 10012a90 | sCamera::LoadModelViewMatrix | precision | known K4 exception (texgen translation sum order) |
| 10012c90 | sCamera::LowRender | precision | A3-KES-05 (determinant sum order); otherwise load scheduling |
| 10013640 | DrawFace | codegen | UV pairs copied by `fld`/`fstp` instead of `mov`; same fields, same order |
| 100139d0 | sCamera::RenderStripList | codegen | first two products of each sum swapped (commutative); address forms |
| 100142f0 | sCamera::ProjectToViewport | codegen | 1.0 loaded earlier and reloaded |
| 10015070 | sCamera::LineTo2D | codegen | one `fsub` scheduled earlier |
| 10015230 | sCamera::LineTo3D | reloc | no instruction differs |
| 10015550 | sCamera::SetStencilFunc | codegen | vtable load scheduling |
| 100155c0 | sCamera::SetStencilOp | codegen | vtable load scheduling |
| 100156d0 | sCamera::SetRenderTarget | codegen | SavedWidth / SavedHeight sit in swapped addresses; ReleaseRenderTarget reads them back consistently |
| 10015880 | sCamera::ReleaseRenderTarget | reloc | no instruction differs; checked against SetRenderTarget's slots |
| 10015ac0 | OptimizeIndices | codegen | first argument on the stack instead of eax (LTCG convention), registers |
| 10015e50 | sGeometry::CreateDrawList | codegen | every hunk read: registers, one hoisted store, OptimizeIndices convention |
| 10016820 | sGeometry::DeleteDrawList | codegen | loop pointer in a stack slot, `free` / `_msize` in other registers |
| 100177f0 | InitRenderStates | codegen | store order; array base biased by 4; zero stored from another register. No MSAA change in it |
| 100187b0 | sStdIDFinder::Message | codegen | this / argument registers swapped throughout |
| 10019610 | sTexture ctor | codegen | member stores in another order, same sources |
| 10019840 | UploadMipChain | codegen | register roles of its three register parameters |
| 10019910 | sTexture::Load | codegen | constant differences and the create / surface calls read; rest rests on K5's 2,800 emulated cases. Not fully read |
| 1001a720 | sTexture::GetPixels | codegen | two loads in the other order |
| 1001aba0 | ReadSurface | codegen | one byte reloaded instead of copied (1555 green). Jump table not compared |
| 1001afc0 | FirstSupported | codegen | result register zeroed up front |
| 1001b4c0 | UploadSurface | codegen | `imul` operand order; one product computed later. Jump table not compared |
| 1001b6f0 | WriteSurface | codegen | rectangle tests in another order, alpha-default store placed differently; rest rests on K5. Not fully read |
| 1001bf50 | gliReadTGA | codegen | header fields and type / bpp checks traced (another block order); rest rests on K5's 1,500 files |
| 10047000 | cAnswer::Poll | codegen | loop alignment; the socket = -1 store before the pops |

### EnvSim.act (50)

| Address | Function | Verdict | Reason |
|---|---|---|---|
| 10002cb0 | EnvColors::FindWeather | codegen | float spill before the clamps, stored result identical |
| 10002d60 | EnvColors::GetFloatAt | codegen | loop preamble order, padding |
| 10002e30 | EnvColors::GetColorAt | codegen | same as GetFloatAt |
| 100037f0 | Float::Action | codegen | load order of two terms; bilinear wave height and all stores identical |
| 10004550 | FastGenSpeedControl ctor | codegen | order of the zero stores |
| 10004670 | FastGenSpeedControl::Action | codegen | fields on the x87 stack instead of memory operands; same lerps |
| 10004c00 | GlobalWind::SetWind | codegen | fsin / fcos order; expression trees identical |
| 10005310 | Rain ctor | codegen | constant register, store order |
| 10005510 | Rain::BeforeRender | codegen | squared length from loaded values, same sum order |
| 100057d0 | Rain::InitDrops | codegen | loop pointer biased by 0x10; same offsets |
| 10005a20 | Rain::Action | codegen | registers swapped; (s·dt)·k against (s·k)·dt with s = ±1 (exact) |
| 10006160 | EnvDate::DaysInMonth | codegen | bool in another register |
| 10006290 | EnvDate::GetTime | codegen | evaluation order of an exact integer sum |
| 10006340 | DeltaT | codegen, NaN | block order; first compare differs for NaN (A3-KES-07) |
| 10006420 | MoonLongitudeTerms | codegen | x87 scheduling; returned expression tree textually identical |
| 10006890 | MoonLatitudeTerms | codegen | same |
| 10006de0 | InitStarBrightness | codegen | 1.0 as a double constant |
| 10006e50 | DrawStars | codegen | counter 500 instead of an end pointer |
| 10007380 | EnvDate::SetZone | codegen | exact integer-valued sum compared before or after the store |
| 10007440 | EnvDate::MoveToLongitude | codegen | same as SetZone |
| 10007530 | EnvDate::JulianDay | precision | A3-KES-06 |
| 10007660 | SunEquatorial | codegen | one fewer copy of T²; trees identical |
| 100077c0 | Nutation | precision | A3-KES-06 |
| 100078b0 | HorizontalCoords | codegen | T·T before instead of after the DeltaT call |
| 10007a00 | StarPositions | codegen | sin / cos and T² hoisted; counter instead of end pointer |
| 10007c10 | SunHorizontal | codegen | one lea moved |
| 10007ce0 | MoonEquatorial | precision | A3-KES-06 |
| 10008140 | CEnvMsgStream::ReadInt | codegen | same big-endian byte order and bounds check |
| 100084a0 | SEnvMgr ctor | codegen | constants live in ecx / edx across InitStarBrightness, which touches only eax |
| 10008920 | SEnvMgr::UpdateTime | codegen | compare operands swapped with matching tests |
| 10008b60 | SEnvMgr::UpdateSun | codegen, NaN | twilight branches in the other order (A3-KES-07) |
| 10008eb0 | SEnvMgr::UpdateMoonPhase | codegen | two-iteration loop unrolled; all 8 tests and stores verified |
| 10009150 | SEnvMgr::UpdateWaves | codegen | bump-scale limiter in memory instead of on the stack |
| 100099e0 | SEnvMgr::RandomWeather | precision | A3-KES-06 (documented in P4.md) |
| 10009c40 | SEnvMgr::SetTime | codegen | 20.0 as a double constant |
| 1000b4a0 | CEnvMsgStream::SerializeShort | codegen | same byte order |
| 1000b560 | CEnvMsgStream::WriteInt | codegen | same byte order |
| 1000b610 | SEnvMgr::UpdateMoon | codegen | two side branches in the other order |
| 1000b820 | EnvSim::BeforeRender | codegen | one mov moved |
| 1000cdf0 | SEnvMgr::Init | precision | A3-KES-06 (altitude clamp); rest registers and order |
| 1000d8c0 | SEnvMgr::Animate | codegen | registers, block order, frame type; weather roll and fog range read on the raw columns |
| 1000f310 | ShipWake ctor | codegen | one mov moved |
| 1000f860 | ShipWake::Action | precision | A3-KES-06 (velocity z); a redundant guard in ours, tail-merged blocks |
| 10010eb0 | ShipWake::Message | codegen | registers |
| 10011370 | ShipWakeRender::BeforeRender | codegen | registers |
| 10012690 | VisualDamage ctor | codegen | store order |
| 100127f0 | VisualDamage::AfterRender | codegen | c·scale and s·scale reused instead of recomputed |
| 10012a20 | VisualDamage::OnHit | codegen, NaN | register roles swapped, shared tail (A3-KES-07) |
| 10013820 | VisualDamage::Action | codegen | registers, pointer reloads |
| 10013c70 | VisualDamageManager::OnEvent | codegen | push / pop placement |

For the four large functions (Animate, Init, ShipWake::Action, OnHit) every differing hunk was read; lines equal
after stack-slot normalisation were not re-derived one by one.

### Sound.act (50)

| Address | Function | Verdict | Reason |
|---|---|---|---|
| 10001060 | Mp3Stream::Fill | codegen | store order |
| 100010e0 | Mp3Stream::Sync | codegen | header bytes combined with add instead of or (disjoint bits) |
| 10001ae0 | CPlaylist::PrepareSound | **behaviour** | A3-KES-01 |
| 10001cb0 | CPlaylist::IsLoaded | codegen | "return 1" block moved |
| 10002490 | CPlaylist::Prepare | codegen | switch form; the three PrepareSound calls pass the original's arguments |
| 10002730 | CPlaylist::NextIndex | codegen | block order |
| 10002870 | CPlaylist::PlayNext | codegen | dec / dec against cmp 1 / cmp 2 |
| 10002b90 | CPlaylist::Action | codegen, NaN | switch tables identical case by case (A3-KES-07) |
| 10002e90 | CPlaylist::LoadDirectory | codegen | register roles swapped |
| 10003980 | SdPlaylist::Action | codegen | one register |
| 100040e0 | SMicrophone::Action | precision | v[0] rounded to float before ·k in the original only; the result feeds the empty SetVelocity |
| 10004270 | SMicrophone::Message | codegen | instruction order |
| 10004460 | CSListener::SetEnvironment | codegen | one more saved register |
| 10004600 | CSSource::IsPlaying | codegen | block order |
| 10004730 | CSSource::Rewind | codegen | one dead store in the original |
| 10004bf0 | CSSource::CreateBuffer | codegen | result flag and exits arranged differently; all paths traced |
| 10004d10 | CSSource::Duplicate | codegen | six-dword copy split differently |
| 10004e30 | CSSource::GetPlayPos | codegen | tail duplicated instead of a jump |
| 10004ed0 | CSSource::Restart | codegen | setne against movzx on a 0/1 value |
| 10005130 | CSSource ctor | codegen | flags by branch instead of sbb; all paths traced |
| 10005510 | CSListener ctor | codegen | store order |
| 100056f0 | DestroyListener | codegen | push / pop placement |
| 10005760 | InitWaveFormat | codegen | argument load order |
| 10005900 | CWaveFile::Read | codegen | block order |
| 10005e90 | CMp3File::Read | codegen | registers |
| 100060d0 | MemoryFileCache::Load | codegen | block order |
| 10006320 | OggRead (report says ??1CMp3File) | codegen | mis-bound report entry; compared by hand |
| 100063a0 | OggSeek | codegen | registers swapped |
| 100063f0 | COggFile::Open | codegen | 16-bit against 32-bit load of the channel count (low word used) |
| 10006810 | CMp3File::Open | codegen | load width, store order |
| 10007a50 | SoundSourceCtl ctor | codegen | instruction order |
| 10007d80 | SoundSourceCtl::Create | codegen | 0.01f as a double constant of the same value |
| 100080d0 | SoundSourceCtl::ApplyVolume | codegen | same constant form |
| 10008170 | SoundSourceCtl::IsEnded | NaN / -0 | A3-KES-03 |
| 100081c0 | SoundSourceCtl::Message | codegen | jump table identical (11 cases) |
| 100084d0 | SoundSourceCtl::Action | codegen | if / else block order, Play / Restart blocks swapped with inverted branch; traced |
| 10008bf0 | SoundDataLib::Serialize | codegen | block order, load width |
| 10008e20 | SoundSourceCtl vector deleting dtor | codegen | loop counter in a register |
| 100091f0 | decode_header (mpglib) | codegen | every header field traced |
| 100093a0 | mpstr::get1bit | codegen | store order |
| 1000a040 | synth_1to1_mono | codegen | one fewer saved register |
| 1000a390 | init_layer2 | codegen | dec placement |
| 1000acd0 | init_layer3 | reloc | no instruction differs; tables equal |
| 1000b6c0 | III_get_side_info_1 | reloc | no instruction differs |
| 1000b8c0 | III_get_side_info_2 | reloc | no instruction differs |
| 1000ba80 | III_get_scale_factors_1 | codegen | indexed against pointer walk; counts and bit budgets traced |
| 1000bd40 | III_get_scale_factors_2 | codegen | same; read in full |
| 1000bee0 | III_dequantize_sample | codegen, not fully checked | constants and displacements equal except explained forms (±1.0 as double, `pi >= 22` against `pi > 21`); about the first 200 of 978 instructions and all hunks read |
| 1000cbd0 | III_i_stereo | reloc | no instruction differs |
| 1000e510 | make_decode_tables | reloc | no instruction differs |
