# Kernel.dll: assessment for a functional from-source build

State of 2026-11-20 (assessment; the review packages K0-K7 and the final pass followed the same day:
**current status in [section 9](#9-status-after-the-review-packages-final)**, and the game-test crash of
2026-11-21 with the re-verification that followed it in [section 10](#10-the-initrenderstates-crash-the-read-gap-and-the-sweep-kread-2026-11-21);
the multisample antialiasing added for the modernization build, the first deliberate interface addition, in
[section 11](#11-multisample-antialiasing-msaa-2026-11-21)). Goal of this phase: `Kernel.dll` built from
source alone with the current toolchain (cl 13.10.3077 / link 7.10.3077, `/GL` + `/LTCG` as the original),
**functionally** identical to the original: same exports, behaviour, data formats and the class / vtable
layouts the other modules use. Byte identity is no longer required.

> **NOTE (user decision 2026-11-20, QUESTIONS.md Q4: free layout).** The functional build has no
> address-preserving `/ORDER`, so `sObject::Action` no longer sits at 0x1000e7e0 and GWX's patched
> SH3Collisions' return-address fingerprint (0x1000e8a0, section 3) does not match: **H.sie's collision-damage
> fix silently stops working with GWX's plugins** (no crash). This fix must be **re-verified once our own
> SH3Collisions is native** (community-patches/PLAN.md, the native-DLL plan).
> **Resolved 2026-11-21 by a TEMPORARY (GWX-DLL compatibility) device** ([section 12](#12-gwx-collision-damage-fix-a-temporary-layout-device-2026-11-21)):
> a small filler puts sObject::Action at ....e7e0 again, and the community-patch exe calls the collision
> manager at the original's stack depth. Remove both when our own SH3Collisions applies `CollisionDamageFactor`
> in ColisionableObject::HitDamage.

Build and check tools exist since package K0: [section 8](#8-how-to-build-and-check).

Short answer: **a pure-source `Kernel.dll` already links today** (trial link below: 0 unresolved symbols,
no original byte, the same 637 exports with the same ordinals, the same imports, all 38 exported vftables
slot-for-slot the same functions). What is left is to *prove* the behaviour of the 73 non-matching
functions, to turn the trial link into a committed build tool with checks, and a few decisions
([QUESTIONS.md](QUESTIONS.md)).

## 1. How the numbers were taken

* `re/archive/tools/ltcgmatch.py` over all ten /GL TUs together (the real LTCG codegen, cross-TU inlining
  included), with `SH3MATCH_PROGRESS` pointing at a private copy of the reports, so the shared reports were
  not touched. cServer (non-/GL) from its existing sh3match report.
* The function list: every start in the Ghidra export (`re/analysis/Kernel/functions.jsonl`, 1,204
  functions) and every report address; a function's original extent runs to the next known start, minus
  int3/nop padding. Inside the game range 0x10001000-0x1001c3b4 the rows cover every non-padding byte
  (gap check: 0 uncovered bytes).
* The trial link and the ABI comparison: scratch scripts (not committed), described in section 3.
* `re/tools/kernel_audit.py` (the logic-audit fingerprints of kernel.md "Logic audit") on the trial
  from-source DLL.

**Correction to the published count.** `docs/PROJECT_STATUS.md` gives Kernel as 1,009 annotated / 754 MATCH.
That figure counts most TUs twice: `progress.py kernel` adds both the plain sh3match report (`<TU>.json`,
compiled without /GL, not the real codegen) and the LTCG report (`<TU>.ltcg.json`) of the same TU, plus a
stale `OTLENG_dx_a.ltcg.json` of a TU file that no longer exists. The 5 Kernel CONFLICTs also come from
the stale plain reports. The real figures are below (569 annotated). The same kind of stale duplicate
inflates StateMachine and FileManager (see [DLL_OVERVIEW.md](DLL_OVERVIEW.md)). *Fixed 2026-11-20 (K0):*
the stale reports are deleted, `progress.py` skips a report whose TU no longer exists and counts a TU with an
`.ltcg.json` by that report only; the shared Kernel reports were refreshed (ltcgmatch over the ten TUs,
sh3match for cServer): `progress.py kernel` = 496/569 MATCH, 0 CONFLICTs.

## 2. Per-function status

### 2.1 Totals by TU (fresh ltcgmatch run, original extents in bytes)

| TU | MATCH (n / bytes) | DIFF (n / bytes) | no annotation (n / bytes) |
|---|---|---|---|
| Kernel (first object) | 196 / 12,822 | 18 / 4,500 | 8 / 483 |
| UserInput | 6 / 322 | 0 / 0 | 0 / 0 |
| Lights | 39 / 3,037 | 3 / 1,227 | 1 / 48 |
| Load | 21 / 4,382 | 2 / 8,215 | 0 / 0 |
| Math | 41 / 5,224 | 7 / 3,600 | 0 / 0 |
| Object | 53 / 8,291 | 14 / 8,840 | 0 / 0 |
| OTLENG_dx | 73 / 13,984 | 18 / 15,709 | 0 / 0 |
| Runtime | 40 / 4,725 | 1 / 147 | 0 / 0 |
| TEXMGR_dx | 17 / 3,490 | 8 / 6,631 | 0 / 0 |
| tga | 2 / 494 | 1 / 1,124 | 0 / 0 |
| cServer (non-/GL) | 8 / 1,006 | 1 / 616 | 0 / 0 |
| atexit thunks (.text$yd) | 0 / 0 | 0 / 0 | 6 / 115 |
| **total** | **496 / 57,777** | **73 / 50,609** | **15 / 646** |

Outside the game code:

| range | bytes | status |
|---|---|---|
| 0x1001c3ba-0x10046d60 D3DX9 (incl. its libjpeg 6b / zlib 1.1.4 loaders, amdmath) | 174,502 | **library**: the DirectX 9.0a SDK `d3dx9.lib` (December 2002 D3DX), the exact library the original linked (kernel.md "DirectX 9.0a SDK: the matching library") |
| 0x1001c3b4 Direct3DCreate9 thunk, the other import thunks | - | generated by link from the import libraries |
| 0x100473e2-0x10047930, 0x10047aeb- | ~1,800 | VC7.1 CRT (`msvcrt.lib` / `oldnames.lib` members), library |
| 0x10047930-0x10047a60 dynamic initializers ($E) | 304 | compiler-generated from the TUs' globals |

**Not reconstructed: none.** Every byte of game code belongs to a function that has source. The 15
"no annotation" functions are code the compiler emits from existing source, they only lack an annotation:

| VA | bytes | what it is |
|---|---|---|
| 10001180 | 97 | `ComposeTransform` out-of-line copy (MATCH callers bind it by inference) |
| 100011f0 | 93 | `RelativeTransform` out-of-line copy (same) |
| 10001330 | 49 | `vector destructor iterator` (`??_I`, compiler-generated; D3DX calls it too) |
| 10001f50 | 17 | `sTexture::SetData` header inline (exported) |
| 10002040 | 42 | `sTextureManager::SetActive` header inline (exported) |
| 10002490 | 8 | `sGeometry` default-ctor closure (exported) |
| 10003480 | 105 | `sPointSpriteGeometry::operator=` implicit (exported) |
| 100034f0 | 72 | `sPointSpriteGeometry` default-ctor closure (exported) |
| 10006a50 | 48 | `vector constructor iterator` (`??_H`, for the light-slot array) |
| 10047a60-10047ae0 | 115 | six atexit destructor thunks of the TUs' static objects |

Work: add annotations so ltcgmatch checks them (package K6). They are emitted by the trial link already
(the exports exist and resolve).

### 2.2 The 73 DIFF functions

"audit" = `kernel_audit.py` on the trial from-source DLL: IDENTICAL (calls, branches, immediates, field
offsets and globals all equal), counts-only (same value sets, different repeat counts from reloads/CSE),
CHECK x (a fingerprint differs; needs reading by hand). All 71 functions of the 2026-11-04 audit were read
by hand then and judged "verified" (kernel.md "Per-function table", which records each reason), but the
sources were edited after that pass, so the verdicts must be re-confirmed. "padded size" compares the
16-byte padded sizes (matters only for an address-preserving layout, section 4.3). Difficulty: S < 200 bytes,
M < 800, L larger; x87 = float code; COM/vcall = D3D device / virtual calls.

| VA | TU | function | bytes | sim | audit | padded size | difficulty |
|---|---|---|---|---|---|---|---|
| 10001f70 | Kernel | sTextureManager::ctor | 191 | 0.98 | CHECK globals | same | S |
| 10002320 | Kernel | sGeometry::operator= | 353 | 0.81 | CHECK disp | same | M |
| 100040b0 | Kernel | sTransform3DController::ctor | 141 | 0.81 | IDENTICAL | same | S |
| 100048e0 | Kernel | sFloatController::Load | 97 | 0.72 | CHECK disp | same | S |
| 10004950 | Kernel | sFloatController::ComputeValue | 206 | 0.32 | counts-only | same | M x87 |
| 10004a50 | Kernel | sByteController::Load | 94 | 0.51 | CHECK imm | same | S |
| 10004b00 | Kernel | sVectorController::Load | 115 | 0.40 | CHECK disp | same | S |
| 10004b80 | Kernel | sVectorController::ComputeValue | 284 | 0.89 | IDENTICAL | same | M x87 |
| 10004ce0 | Kernel | sQuatController::InitCacheData | 210 | 0.99 | IDENTICAL | same | M x87 |
| 10004dc0 | Kernel | sQuatController::Load | 223 | 0.44 | CHECK disp | same | M |
| 10004ea0 | Kernel | sQuatController::ComputeValue | 176 | 0.20 | counts-only | same | S x87 |
| 10004fe0 | Kernel | sRGBAController::Load | 235 | 0.38 | IDENTICAL | same | M x87 |
| 100050d0 | Kernel | sRGBAController::ComputeValue | 88 | 0.54 | counts-only | same | S x87 |
| 10005250 | Kernel | sTransform3DController::Load | 188 | 0.23 | CHECK disp | same | S |
| 10005310 | Kernel | sTransform3DController::Action | 450 | 0.94 | CHECK disp | same | M x87 |
| 10005710 | Kernel | sFloatArrayController::Load | 327 | 0.68 | IDENTICAL | same | M |
| 10005860 | Kernel | sFloatArrayController::ComputeValue | 587 | 0.22 | counts-only | same | M x87 |
| 10005ab0 | Kernel | sFloatArrayController::Reset | 535 | 0.73 | counts-only | same | M x87 vcall |
| 10006590 | Lights | sLight::ctor | 176 | 0.97 | IDENTICAL | same | S x87 |
| 10006b60 | Lights | ResetLightSlots | 202 | 0.40 | CHECK imm | same | M |
| 10006c80 | Lights | ActivateLight | 849 | 0.40 | counts-only | -32 | L x87 COM |
| 100078a0 | Load | cEngAnswer::Answer | 6,956 | 0.86 | CHECK calls,jcc | same | L vcall |
| 10009d60 | Load | sGeometry::Load | 1,259 | 1.00 | IDENTICAL | same | L |
| 1000a670 | Math | Transform3D::SetRotation | 474 | 0.90 | IDENTICAL | same | M x87 |
| 1000afe0 | Math | PointInsideTriangleQuad | 536 | 0.71 | IDENTICAL | same | M x87 |
| 1000b200 | Math | PointInsideExtendedTriangleQuad | 411 | 0.46 | counts-only | same | M x87 |
| 1000bac0 | Math | GetBezierCoefs | 64 | 0.39 | IDENTICAL | same | S x87 |
| 1000bd60 | Math | sBiCubicEvaluator::SetTriangle | 443 | 0.08 | IDENTICAL | same | M x87 |
| 1000bf20 | Math | sBiCubicEvaluator::EvalY | 298 | 0.08 | counts-only | -48 | M x87 |
| 1000c050 | Math | sBiCubicEvaluator::ComputeMeshNormals | 1,374 | 0.27 | CHECK globals,fcmp | -32 | L x87 |
| 1000d110 | Object | sGeometry::ComputeBoundingBox | 437 | 0.43 | counts-only | same | M x87 |
| 1000d2d0 | Object | sGeometry::ComputeNormals | 514 | 0.51 | IDENTICAL | same | M x87 |
| 1000d4e0 | Object | sGeometry::RayIntersect | 969 | 0.11 | CHECK jcc | same | L x87 |
| 1000d900 | Object | ConnectFaces | 448 | 0.41 | counts-only | same | M x87 |
| 1000dac0 | Object | sGeometry::CreateStrips | 2,484 | 0.62 | counts-only | +16 | L |
| 1000eba0 | Object | sObject::RecCloneSubHierarchy | 253 | 0.95 | CHECK disp | same | M x87 vcall |
| 1000eca0 | Object | sObject::RayIntersect | 291 | 0.98 | IDENTICAL | same | M |
| 1000eff0 | Object | AddVisibleSector | 87 | 0.32 | IDENTICAL | same | S |
| 1000f070 | Object | sSectorAlignedBox::ctor | 81 | 0.84 | IDENTICAL | same | S |
| 1000f1c0 | Object | sMaterial::ctor | 305 | 0.98 | IDENTICAL | same | M |
| 1000f7d0 | Object | sCamera::SetParameters | 1,161 | 0.37 | CHECK disp | +48 | L x87 |
| 1000fe30 | Object | sCamera::Pick | 489 | 0.59 | counts-only | same | M x87 |
| 10010020 | Object | sCamera::WriteText | 1,048 | 0.35 | CHECK imm,globals,jcc | same | L x87 |
| 10010860 | Object | sCamera::SortObject | 273 | 0.44 | IDENTICAL | same | M |
| 10011710 | OTLENG_dx | SetStageState | 676 | 0.89 | IDENTICAL | same | M COM |
| 100123e0 | OTLENG_dx | SetPointSpriteStates | 487 | 0.95 | CHECK globals,jcc | same | M x87 COM |
| 100125d0 | OTLENG_dx | sCamera::EnableTexGen | 1,204 | 0.91 | counts-only | same | L x87 COM |
| 10012a90 | OTLENG_dx | sCamera::LoadModelViewMatrix | 498 | 0.52 | IDENTICAL | -16 | M x87 COM |
| 10012c90 | OTLENG_dx | sCamera::LowRender | 2,473 | 0.97 | IDENTICAL | same | L x87 COM |
| 10013640 | OTLENG_dx | DrawFace | 907 | 0.44 | counts-only | same | L |
| 100139d0 | OTLENG_dx | sCamera::RenderStripList | 1,624 | 0.73 | counts-only | same | L x87 |
| 100142f0 | OTLENG_dx | sCamera::ProjectToViewport | 199 | 0.40 | counts-only | same | S x87 |
| 10015070 | OTLENG_dx | sCamera::LineTo2D | 446 | 0.98 | IDENTICAL | same | M x87 |
| 10015230 | OTLENG_dx | sCamera::LineTo3D | 287 | 1.00 | bytes equal, 4 data-order relocs | same | M |
| 10015550 | OTLENG_dx | sCamera::SetStencilFunc | 98 | 0.80 | IDENTICAL | same | S COM |
| 100155c0 | OTLENG_dx | sCamera::SetStencilOp | 103 | 0.82 | IDENTICAL | same | S COM |
| 100156d0 | OTLENG_dx | sCamera::SetRenderTarget | 421 | 0.96 | IDENTICAL | same | M COM |
| 10015880 | OTLENG_dx | sCamera::ReleaseRenderTarget | 217 | 1.00 | bytes equal, 2 data-order relocs | same | M COM |
| 10015ac0 | OTLENG_dx | OptimizeIndices | 908 | 0.29 | counts-only | -16 | L |
| 10015e50 | OTLENG_dx | sGeometry::CreateDrawList | 2,505 | 0.42 | counts-only | +16 | L COM |
| 10016820 | OTLENG_dx | sGeometry::DeleteDrawList | 332 | 0.28 | CHECK imm,disp | +16 | M COM |
| 100177f0 | OTLENG_dx | InitRenderStates | 2,324 | 0.81 | CHECK disp,globals | same | L COM |
| 100187b0 | Runtime | sStdIDFinder::Message | 147 | 0.80 | IDENTICAL | same | S vcall |
| 10019610 | TEXMGR_dx | sTexture::ctor | 346 | 0.94 | CHECK globals | same | M |
| 10019840 | TEXMGR_dx | UploadMipChain | 200 | 0.91 | IDENTICAL | same | M COM |
| 10019910 | TEXMGR_dx | sTexture::Load | 3,328 | 0.43 | CHECK disp,jcc | -32 | L x87 COM |
| 1001a720 | TEXMGR_dx | sTexture::GetPixels | 149 | 0.97 | IDENTICAL | same | S COM |
| 1001aba0 | TEXMGR_dx | ReadSurface | 900 | 0.99 | counts-only | same | L COM |
| 1001afc0 | TEXMGR_dx | FirstSupported | 68 | 0.27 | IDENTICAL | same | S |
| 1001b4c0 | TEXMGR_dx | UploadSurface | 548 | 0.81 | IDENTICAL | same | M |
| 1001b6f0 | TEXMGR_dx | WriteSurface | 1,092 | 0.20 | CHECK disp | same | L COM |
| 1001bf50 | tga | gliReadTGA | 1,124 | 0.28 | CHECK jcc | -16 | L |
| 10047000 | cServer | cAnswer::Poll | 616 | 0.52 | (sh3match; reviewed 2026-11-04: same calls/compares, tail placement) | - | M |

Summary of the audit classes: 29 IDENTICAL, 19 counts-only, 22 CHECK, 2 "bytes equal" (LineTo3D,
ReleaseRenderTarget), 1 cServer. The two "bytes equal" functions were read for this assessment:
their only difference is the order of two neighbouring statics in .bss (for example `SavedWidth` /
`SavedHeight`: the original keeps width at the lower address, our source declares height first). Every
access agrees with itself (save and restore use the same variable), so they are functionally identical.

Known open items from the earlier hand audit that bear on behaviour (all judged equivalent then):
`cEngAnswer::Answer` (tail merge of a vtable+0x2c call), `sCamera::WriteText` (loop counts up vs down,
equivalent arithmetic), `sTexture::Load` (palette expansion pointer form, block order), `WriteSurface`
(tail-merged alpha store), `gliReadTGA` (colour-type checks in another block order),
`InitRenderStates` (stage reset loop from a different base, same fields). The behaviour fixes found in
2026-11-04 (PointInsideExtendedTriangleQuad axis, BeginDB primitive type, four NaN-only compares) are in
the source already.

## 3. What a pure-source Kernel needs beyond functions

**Trial link (done for this assessment, scratch only).** Inputs: the ten /GL objects as ltcgmatch compiles
them (build.json `flags` + `ltcg_flags`), `cServer.obj` compiled with its own build.json (non-/GL, `/Gy`),
`d3d9.lib` and `d3dx9.lib` from the DirectX 9.0a SDK (`E:\tools\dxsdk_2003\Lib`), VC7.1 `msvcrt.lib`,
`oldnames.lib`, the PSDK `kernel32/user32/gdi32/advapi32/wsock32/uuid` libraries;
`link /DLL /LTCG /OPT:REF /OPT:ICF /BASE:0x10000000`. Result:

| item | result |
|---|---|
| unresolved symbols / link errors | 0 / 0 (link rc 0) |
| original bytes used | none |
| exports | 637 = 637, same names, **same ordinals** |
| imports | the same 93 names in the same 7 DLLs (advapi32 3, d3d9 1, gdi32 1, kernel32 24, msvcr71 47, user32 5, wsock32 12 by ordinal) |
| sections | .text/.rdata/.data/.reloc as the original; .text 272 bytes, .rdata 256, .data 16 bytes shorter; same file size 458,752 |
| exported vftables (38) | every slot names the same function as the original's (5 `_purecall` slots included); slot counts equal. No RTTI in either (`/GR-`: vftables are packed, no locator) |
| exported data (71 items besides the vftables) | the same initial contents (two differences are pointer fields to relocated vftables) |
| named game data (176 items with names known from the reports) | 3 items flagged (`Incompatible 3D engine version` string block, `TexFormats`, `TextureStages`), all apparently neighbour order (the size was taken to our next symbol); to be checked (K6) |
| function placement | no function at its original address (no /ORDER); sObject::Action at 0x1000e780 instead of 0x1000e7e0 |
| load test | our own 32-bit test program (built with vc71) loaded the trial DLL with the toolchain's `msvcr71.dll`, ran DllMain and the static initializers, and called `VectorialProduct` and `Random32` |

Item by item:

* **Data (.rdata/.data/.bss).** All game data comes from the compiled TUs; nothing is taken from a blob. The
  hybrid relink's `kgame.lib` data blob, carves and stubs are not needed. Order inside .bss differs in places
  (see the two "bytes equal" DIFFs); that is harmless because nothing outside Kernel uses Kernel data by
  address: every consumer imports data by name.
* **vtables, RTTI.** Verified above. No RTTI. vftable layout is fixed by `Kernel.h`, which sh3.exe and the
  plugins share; `check_imports.py` already checks sh3.exe's 229 imported names against it.
* **Exports, .def, ordinals.** The exports come from `__declspec(dllexport)` in `Kernel.h` (`KERNEL_EXPORTS`);
  no .def is needed, and the ordinals come out the same because link numbers exports in name order. No module
  imports Kernel (or any game DLL) by ordinal: every import of a game DLL in sh3.exe and in every game
  DLL/plugin is by name (checked over the Steam images).
* **Resources.** The original has no `.rsrc` section (no version info). Nothing to do.
* **Import libraries.** The SDK/PSDK libraries suffice. (The hybrid layout patches hint values and builds a
  d3d9.lib from a .def for byte identity only.)
* **Static D3DX.** The original's D3DX range *is* the 9.0a SDK's `d3dx9.lib` (identified 2026-10-28:
  174,130 of 174,502 bytes located member by member, the rest padding and dispatch stubs). Linking that
  library is therefore functionally identical by construction: it is the same code. The only differences
  are link-time (ICF survivor choice among byte-identical twins, the position of the range). Its CRT
  imports (`_CIpow`, `strncpy`, ...) resolve to msvcr71 as in the original. For a later toolchain change see
  QUESTIONS.md Q2.
* **IID_IUnknown** comes from the PSDK `Uuid.Lib`, as in the original.
* **LTCG / PGO.** /GL + /LTCG as the original (Rich 100/3077 x12). No PGO (no `.pgc` traces, VC7.1 has no PGO).
  LTCG chooses custom conventions for static functions only; every exported function keeps its declared
  convention (the export and vtable checks above show the interface is intact).
* **CRT.** `msvcrt.lib` -> `MSVCR71.dll`, `_DllMainCRTStartup` with the default `DllMain` (the original has
  no own DllMain). The `/GS` cookie as in the original.
* **Base address and relocations.** Preferred base 0x10000000, like every game DLL; all of them share that
  base, so the loader relocates all but one. Nothing can depend on Kernel's absolute addresses.
* **What other binaries depend on.**
  * By name: 229 imports of sh3.exe, 1,255 imports by the 23 game DLLs/plugins that import Kernel (e.g. SH3Controllers 177,
    EnvSim 122, CameraBehavior 100, SH3Collisions 97). All resolve (exports equal).
  * Field offsets of Kernel classes read directly by sh3.exe and the plugins (e.g. sCamera +0xb4.., +0xd8..
    in `docs/modernization/RESOLUTION_INVESTIGATION.md`): fixed by the shared `Kernel.h`; MATCH functions
    verify the offsets they touch.
  * **One position dependence: GWX's patched SH3Collisions.act** (H.sie V16B1 "Collision Damages Fix",
    `docs/community-patches/INVENTORY.md` hsie.collision_damage). Its hook recognises the call path by the
    return address inside Kernel's `sObject::Action` child loop: low 16 bits `0xe8a0`, plus fixed stack
    depths (`esp+0x1ac`, `esp+0x1c0`) across Kernel's frames. sObject::Action is a MATCH, so its frame is
    right; but it must sit at an address ending in 0xe7e0 (mod 0x10000). With the trial link it does not, so
    with GWX's plugins that one fix would silently stop applying (no crash). The native plan moves this fix
    into our own SH3Collisions, which removes the dependence (QUESTIONS.md Q4). **Decided 2026-11-20: free
    layout (Q4 b); the GWX fix stops with the from-source Kernel and must be re-verified once our own
    SH3Collisions is native.** (Updated 2026-11-21: a TEMPORARY device restores it, section 12. The
    description above is corrected there: the e8a0 slot is a stale slot of SH3ColManager::Action, and no Kernel
    frame lies between the two tested slots.)

## 4. Build design

### 4.1 How the hybrid relink works now (`re/archive/layouts/kernel.py`, test `re/archive/tests/test_relink_kernel.py`)

* `KERNEL_COMPILED=none`: every game TU is a blob piece of original bytes with COFF relocations recovered from
  `.reloc` and refs.tsv; D3DX and cServer are blob library members; `korder.obj` forces the import/CRT load
  order; POST writes timestamps and the Rich header. Residue 410 bytes (IAT order only).
* Default: the ten TUs compiled /GL; the blob TUs become COMDATs placed by `/ORDER`; game data is split into
  items, items of compiled TUs dropped; carves (blob copies of functions a compiled TU does not provide),
  renames, `ret` stubs; measurement fillers keep TU starts at their original addresses. Residue ~109 K, a
  positional measure, not a quality measure.
* `KERNEL_D3DX=lib`: the real `d3dx9.lib` instead of the D3DX blob.

All of the blob machinery exists for byte identity; none of it is needed for the functional build.

### 4.2 Proposed from-source build: `re/tools/build_kernel.py OUT` (new, by analogy with `build_sh3exe.py`)

1. Compile the ten game TUs exactly as ltcgmatch does (build.json `flags` + `ltcg_flags` `/GL`, defines,
   the 9.0a SDK include path) and `cServer/cServer.cpp` with its own build.json (non-/GL). At most 2 jobs.
2. Link: `link /DLL /LTCG /OPT:REF /OPT:ICF /BASE:0x10000000 /NODEFAULTLIB` + objects in TU order (Kernel,
   UserInput, Lights, Load, Math, Object, OTLENG_dx, Runtime, TEXMGR_dx, tga, cServer) + `d3d9.lib`,
   `d3dx9.lib` (SDK), `msvcrt.lib`, `oldnames.lib`, kernel32/user32/gdi32/advapi32/wsock32/uuid. Writes
   `OUT\Kernel.dll`, `.map`, `.lib` (the import library the other projects can link against).
3. Optional `--order` (see 4.3): an /ORDER file that puts every function at its original address where sizes
   allow (the MATCH functions and the 59 DIFF functions of equal padded size), like `build_sh3exe.py`.
4. Checks (each a failing exit code), against the user's own original `Kernel.dll` read as data:
   export names + ordinals equal; import set equal; every exported vftable slot names the same function;
   exported data initial contents equal (pointer fields compared by target); 0 unresolved; optional
   `--audit` runs `kernel_audit.py` on the result.
5. No POST step: the TimeDateStamp and Rich header are left as link writes them (not functional; Q6).

Inputs are only committed sources, the toolchain and the SDK; the original DLL is read only for the
comparison step (as `build_sh3exe.py --compare`). A test `re/tests/test_build_kernel.py` runs it with a
private output directory and asserts the checks. Generalising the same tool for SH3Sim.act (also /LTCG) is
natural: `build_ltcg_dll.py <project>` with a per-image recipe.

### 4.3 Address-preserving variant (only if Q4 is answered "keep GWX compatibility")

/ORDER with the original addresses: 59 of the 70 audited DIFFs have the original's padded size; 7 are
shorter (fillers keep the next function in place) and 4 are longer (CreateStrips +16, CreateDrawList +16,
DeleteDrawList +16, SetParameters +48), which shift their followers within the TU unless those four are
fixed in size or moved behind the TU. For the GWX fingerprint only sObject::Action (Object TU, after
CreateStrips) matters: CreateStrips' +16 (the known `free`/`_msize` caching lead) must be absorbed before it.
LTCG-static functions cannot be ordered (LNK4037) and go after the ordered ones, as in the hybrid.

## 5. Verifying functional identity without running the game

1. **MATCH (496 functions, 57,777 bytes): proven.** Byte-identical under the real LTCG codegen, with every
   relocation target and referenced read-only data checked by ltcgmatch.
2. **DIFF (73): static review**, as for the 25 sh3.exe functions in
   [FITTED_AND_UNMATCHED.md](../FITTED_AND_UNMATCHED.md#b-the-25-sh3exe-functions-that-are-not-byte-identical):
   `kernel_audit.py` on the from-source DLL, then side-by-side reading (`--sbs`) of every function that is
   not IDENTICAL, with a written verdict per function (same calls in order, same stores and constants,
   same branch structure incl. NaN behaviour of float compares; only register / frame / order differences).
   The IDENTICAL ones still get one reading for store order and loop bounds that the fingerprints cannot see.
   Records go into a new per-function table (docs/dll-rebuild/kernel_review.md or kernel.md).
3. **Unit tests of pure code** (`src/tests/Kernel/`, like `src/tests/FileManager`): the source compiled
   natively into a test program, with expected values derived by hand or from closed formulas: Math.cpp
   (VectorRotate, Transform3D, quaternions, SetRotation, PointInside*TriangleQuad, GetBezierCoefs,
   sBiCubicEvaluator, Random*, fastsin/cos table), the key controllers' ComputeValue over a synthetic key
   buffer, OptimizeIndices / CreateStrips invariants (same triangle set, valid strips), ScaleImage,
   rle_read/std_read and gliReadTGA on generated TGA files, sHashTable / sAssocTable.
4. **Interface checks** (section 3, as a committed tool): exports, ordinals, imports, vftable slots, exported
   data; plus `check_imports.py` for sh3.exe's view.
5. **Load harness (feasible, shown):** our own test program loads our own built Kernel.dll (with the
   toolchain's msvcr71.dll copied next to it) and calls side-effect-free exports: math, controllers on
   in-memory buffers, runtime classes, TGA reading from a file we generate. No D3D device is needed for
   those; DllMain and the static initializers run without one. Rendering functions (OTLENG_dx, TEXMGR_dx
   device paths) need a device; a hidden-window `D3DDEVTYPE_REF`/`NULLREF` device could be tried, but it
   tests only "does not crash", not equivalence. *Done for the device-free exports (K7, section 8.2).*
6. **Not allowed / needs a decision:** loading the *original* Kernel.dll in a test process means running an
   original game binary (excluded by the project rules), so a direct A/B call comparison is not possible.
   An alternative is differential **emulation** of single DIFF functions (unicorn is installed): run the
   original function's bytes and ours on the same synthetic memory, no OS, no game. That is still executing
   original code, in an emulator, so it needs the user's approval (Q5). It would turn most DIFF verdicts
   from "reviewed" into "tested".
7. **In-game test** by the user on a copy of the game folder: the only end-to-end check (as for the
   from-source sh3.exe).

## 6. Estimate and parallel work packages

The functional build itself is close: no unwritten code, a clean pure-source link. The work is review,
tooling and tests. Packages on disjoint TUs (each package owns its TU's source and its review rows;
shared headers `Kernel.h`/`KernelImpl*.h` only with a code-neutral change verified by re-running ltcgmatch
over all ten TUs):

| package | scope | content | size |
|---|---|---|---|
| K0 | `re/tools/build_kernel.py`, `re/tests/test_build_kernel.py`, a committed ABI checker (exports/ordinals/imports/vftables/data) | section 4.2; first, the others use its output | 1 agent session |
| K1 | Kernel.cpp (controllers, first object) | 18 DIFF (4.5 KB): review; 9 CHECK; controllers' Load/ComputeValue unit tests | 1 session |
| K2 | Lights.cpp, Load.cpp, Runtime.cpp, cServer | 7 DIFF (10.2 KB, cEngAnswer::Answer 7 KB): review; Answer's tail merge in detail | 1 session |
| K3 | Math.cpp, Object.cpp | 21 DIFF (12.4 KB): review; Math unit tests; CreateStrips/RayIntersect | 1-2 sessions |
| K4 | OTLENG_dx.CPP | 18 DIFF (15.7 KB): review; D3D state code by reading (no device) | 1-2 sessions |
| K5 | TEXMGR_dx.CPP, tga.cpp | 9 DIFF (7.8 KB): review; TGA / ScaleImage / surface-format unit tests | 1 session |
| K6 | annotations (all TUs, comment lines only, no code change; check `__LINE__` stability with anncheck) | 15 unannotated functions; the 3 flagged data items; data-order notes | 0.5 session |
| K7 | `src/tests/Kernel/` harness | load test of the built DLL, the pure-export calls | 0.5-1 session |
| K8 (optional, Q4) | /ORDER address-preserving variant | section 4.3 | 1 session |

K1-K5 and K7 can run in parallel after K0 (K6 touches every TU's comment lines, so it runs before or after
them, not during). A behaviour bug found in review is fixed in the source (byte identity is not required
any more, but a fix that keeps or improves the match is preferred). Wall-clock estimate with three
parallel agents: about 2 working days to "every DIFF reviewed, build tool and checks committed, unit tests
for the pure code"; plus the user's in-game test.

## 7. Side findings

* `progress.py kernel` double-counts (plain + LTCG reports) and includes the stale `OTLENG_dx_a.ltcg.json`;
  the 5 CONFLICTs come from the stale plain reports. The shared `re/progress/kernel` reports date from
  2026-11-04; a fresh run gives 496 MATCH (sTexture::Update is now a MATCH). *Fixed 2026-11-20 (K0), see
  section 1.*
* kernel.md "The third-party range is D3DX9" still says the library is a 9.0c release; the later section
  "DirectX 9.0a SDK: the matching library" corrects it (9.0a, the one in `E:\tools\dxsdk_2003`).

## 8. How to build and check

(Package K0, 2026-11-20.) Three tools, all reading the original only as data:

**Build.** `python re/tools/build_kernel.py OUT [--jobs N] [--audit] [--no-check] [--keep-objs]` compiles the
ten game TUs exactly as ltcgmatch does (build.json `flags` + `ltcg_flags` /GL) and cServer with its own
build.json (non-/GL), and links `link /DLL /LTCG /OPT:REF /OPT:ICF /BASE:0x10000000 /NODEFAULTLIB` with the
SDK's `d3d9.lib` / `d3dx9.lib`, VC7.1 `msvcrt.lib` / `oldnames.lib` and the PSDK libraries (section 4.2; no
/ORDER, no POST). Output: `OUT\Kernel.dll`, `Kernel.map`, `Kernel.lib` (import library), `link.log`,
`check.json`. Exit 0 = linked with 0 unresolved and every check passed; 1 = a check failed; 2 = compile /
link failed. `--audit` also runs `kernel_audit.py` on the result. The image-specific part is
`RECIPES['kernel']` (Q11). A full build takes a few seconds (the /GL compiles are fast; code generation
runs in link). Result 2026-11-20: link rc 0, 0 unresolved, check PASS.

**Interface check.** `python re/tools/check_dll.py ORIGINAL NEW [--image kernel] [--verbose] [--json F]`
(called by build_kernel.py): ImageBase / Machine / DLL flag / Subsystem; section names, order and
characteristics; exports by name with the same ordinal and code/data kind; imports per DLL; every
exported `??_7` vftable slot by slot by function identity (ours by the link map, the original by its
exports, the re/progress reports and import thunks); every other exported data item byte by byte over its
extent, pointer fields (a `.reloc` entry) by target name + offset. Result 2026-11-20: 637/637 exports
(ordinals equal), 93/93 imports, 38 vftables / 458 slots equal, 71 data items equal; 0 failures. It is
generic (any game DLL whose build writes a map; `--image` names the original from that image's reports).

**Tests.** `re/tests/test_build_kernel.py` (build + check in a private RELINK_TMP directory; negative cases:
a swapped vftable slot and a changed data byte in a copy of our build must fail) and
`re/tests/test_emucheck.py`.

### 8.1 Differential emulation (`re/tools/emucheck.py`; Q5)

`python re/tools/emucheck.py FUNC --new OUT\Kernel.dll [--cases N] [--seed S] [--args SPEC] [--ftol REL]
[--record]` copies the original DLL to a temporary directory, maps both images (as data) into separate
unicorn x86-32 instances and runs **one function** of each, from its entry until it returns, on the same
generated inputs; FUNC is the decorated symbol or the original address. The docstring has the details;
the essentials:

* Inputs: registers and 12 stack dwords whose default class is a value that is both a valid pointer and a
  float in +-[0.125, 8), and lazily mapped memory with deterministic content (pointers chase into more
  generated memory). `--args` sets per-argument classes (`p`, `f:LO:HI`, `i:LO:HI`, `x`, `z`, `k:V`), e.g.
  `--args p,p,i:0:64` for a byte count. x87 control word 0x027f (`--fpcw`).
* Calls out of the function are not executed: each is recorded (callee name, stack arguments, ecx/edx by
  convention) and returns a deterministic value; the IAT is bound to fake per-name targets. CRT helpers
  (`__ftol2`, `_ftol`, `__chkstk`, `__security_check_cookie`, `floor`, `ceil`, the `_CI*` x87 helpers)
  are emulated for real.
* Compared: outcome, return value (kind from the decorated name), callee-saved registers, esp delta, x87
  depth, the final bytes written outside the stack (image addresses and stored image pointers translated
  by name + offset), and the call trace. `--ftol` accepts float differences up to a relative bound
  (counted as "close").
* Results 2026-11-20 on the Math TU (60 cases each): every MATCH function compares equal except
  `copyoverlap` / `shiftright` (their count argument needs `--args ...,i:0:64`; then equal); the DIFF
  functions SetRotation, PointInsideTriangleQuad, PointInsideExtendedTriangleQuad, GetBezierCoefs and
  sBiCubicEvaluator::SetTriangle compare equal; sBiCubicEvaluator::EvalY differs in the last bits of
  float results (x87 spill precision; 39 of 200 cases exact, all 200 within `--ftol 1e-5`, 4 outside
  1e-6: to be judged in review K3); ComputeMeshNormals needs argument specs (its loops run on generated
  counts). Negative test: an fmul turned into fadd in a copy of our VectorialProduct is found. Runtime
  TU (20 cases, partial run): the constructors / list functions compare equal once stored vftable and
  global pointers are compared by name; list walkers (FindSubObjectByID, sHashTable::Find, ...) time out
  on generated memory and need hand-made inputs. First FUNC-EQ entry: `GetBezierCoefs` (200 cases equal).
* Status: `--record` (only for a DIFF function, only when it passes) adds an emucheck evidence line to
  `re/archive/tools/data/func_eq/kernel.json`; review packages add their written verdict to the same entry
  (`"evidence": ["review ...", "emucheck ..."]`). `progress.py kernel` reports those functions on a
  **FUNC-EQ** line, separately from MATCH. FUNC-EQ needs a review verdict and/or an emucheck pass with
  inputs that reach the function's paths (check the written-bytes / calls figures it prints: a run that
  writes nothing and calls nothing tested little).

**Limits.** Callees are stubs, so only the function's own logic is compared; a callee inlined on one side
only, or calls in another order, show as call-trace differences that need reading. D3D / COM / virtual
calls are recorded call traces only; their effects (device state, returned objects) are not modelled, and
an indirect callee's stack-pop count is unknown (`--pop ADDR=N`). LTCG custom register conventions of
static callees are not recorded (stack arguments and ecx/edx by name only). Stack stores and pointers into
the stack are not compared (frame layout). No aliasing between argument buffers is generated. Loops over
linked structures or generated counts can time out (both sides timing out is not a difference; it tests
nothing) and Python-side page generation makes such runs slow. x87 is QEMU softfloat: 80-bit, the same
for both sides, so precision differences of spills (80-bit register vs 32/64-bit memory) are real
differences of the code and show up as "close" with `--ftol`; fsin/fcos are host approximations, the
same on both sides.

### 8.2 Load harness (`src/tests/Kernel/`; package K7, [K7.md](K7.md))

`python src/tests/Kernel/run_tests.py [--out DIR] [--dll OUR_DLL] [--cases N] [--seed S] [--no-oracle]
[--json F]` builds Kernel.dll with build_kernel.py into `OUT\dll` (or takes `--dll`, one of OUR builds
with its `.map` / `.lib`), copies the toolchain's msvcr71.dll next to it and:

* compares our export table with that of a **copy** of the original (read as data): names, ordinals, kind;
* `kernel_probe.exe` (no import library) `LoadLibraryEx`'s our DLL (DllMain and the static initializers
  run, no D3D device), resolves all 637 exports by name and by ordinal (same address, equal to our export
  table's) and `FreeLibrary`'s it (unloaded, static destructors run);
* `test_kernel_calls.exe` (Kernel.h client view + our Kernel.lib) runs 197 hand checks of the
  side-effect-free exports (math, Transform3D, quaternions, Random, fastsin, EngAlloc accounting, the
  runtime-class lists, sHashTable / sAssocTable, finders, sAutoPointer, gliReadTGA from memory,
  sBiCubicEvaluator) with expected values from closed formulas;
* differential cases: 38 pure math exports, N generated input sets each; the original (from the copy) and
  ours are emulated with emucheck's emulator, ours also runs natively in `test_kernel_calls.exe`; native
  results (return value, every byte of every argument buffer) are compared with the emulated original.
  Functions whose original calls a non-CRT callee (ColorToQuat, ComputeFaceNormal, Transform3D::Rotate)
  and the sine-table readers (fastsin, fastcos, VersorAngleToQuat) are hand-tested only.

Exit 0 = all passed. `re/tests/test_kernel_load.py` runs it in a private RELINK_TMP directory (20 cases)
plus a negative check (dwrev patched into the identity in a copy of OUR build must fail). Result
2026-11-20: 637/637 exports resolved by name and ordinal, 197/197 hand checks, 35 functions x 40 cases
compared, all exact (native = our emulated function in every case); no behaviour difference.

## 9. Status after the review packages (final)

State of 2026-11-20 after K0-K7 ([K1](K1.md), [K2](K2.md), [K3](K3.md), [K4](K4.md), [K5](K5.md),
[K7](K7.md)) and the final pass (kfinal: K6, the Action fix, the flag re-verification).

### 9.1 Counts

`progress.py kernel` (shared reports refreshed by ltcgmatch over the ten /GL TUs, cServer by sh3match):

| | functions | bytes |
|---|---|---|
| annotated | 574 (569 + the 5 K6 annotations) | 108,347 |
| MATCH (byte-identical under the real LTCG codegen) | 503 | 58,522 |
| DIFF, recorded FUNC-EQ (`re/archive/tools/data/func_eq/kernel.json`) | 71 of 71 | 49,825 |
| **MATCH + FUNC-EQ** | **574 / 574** | |
| not yet | 0 | |

0 CONFLICTs, 2 ALIASes (EngFree / `operator delete`, EngAlloc / `operator new`: ICF twins). Per TU:
Kernel 201/219 + 18, UserInput 6/6, Lights 39/42 + 3, Load 21/23 + 2, Math 42/48 + 6, Object 54/67 + 13,
OTLENG_dx 73/91 + 18, Runtime 40/41 + 1, TEXMGR_dx 17/25 + 8, tga 2/3 + 1, cServer 8/9 + 1.

**Unannotated compiler-emitted code (K6).** Five of the 15 are annotated now (end of Kernel.cpp, all
MATCH): `sTexture::SetData` 0x10001f50, `sTextureManager::SetActive` 0x10002040, the sGeometry and
sPointSpriteGeometry default-ctor closures 0x10002490 / 0x100034f0, `sPointSpriteGeometry::operator=`
0x10003480. Left without an annotation, on purpose: the out-of-line ComposeTransform 0x10001180 /
RelativeTransform 0x100011f0 and `??_I` 0x10001330 (with an annotation ltcgmatch binds them to the wrong
copies and 48 `??_E` / ctor MATCHes lose their relocation inference; their callers bind them by inference),
`??_H` 0x10006a50 (Lights; ltcgmatch finds no binding), and the six atexit thunks (`_$E<n>` names, not
stable). All of them are emitted by the build (the exports resolve). *Correction (kcompose, section 13):* the
callers' inference binds only the call targets; the bodies of these out-of-line copies were never compared.
Side by side with the original in the functional build (`kcompose`, 2026-11-21): RelativeTransform, `??_I`,
`??_H` and TransformPoint are the original's instructions; **ComposeTransform was not** (rows y / z
associated differently, section 12.5). Fixed in section 13; all four x87 copies now emulate bit-identically.

**Named data (K6).** `re/archive/experiments/kbool/datacmp.py OUR\Kernel.dll` compares the 218 named data items
known on both sides. Of the three items flagged in section 3, **`TexFormats` was a real difference**:
entries 18-20 (D24X8, D24X4S4, D24S8 in the original) were in another order in our source, while the
parallel FormatDepthBits / FormatStencilBits tables have the original's order, so FindDepthFormat would
have set `sCamera::StencilBits` = 0 for a D24S8 depth buffer. Fixed (OTLENG_dx.CPP, data only). The
`Incompatible 3D engine version` string and `TextureStages` are equal over their real size; the
differences lie past it, in unnamed neighbours in another order (Load's TexFormatTable, the Identity
block), as the assessment guessed. After the fix: 216 equal, those 2 differ only past their extent.

### 9.2 sTransform3DController::Action

The last DIFF without FUNC-EQ ([K1.md](K1.md) section 3) is fixed: the functional build
(`build_kernel.py` defines `KERNEL_K1_ACTION_ORDER`) calls `ActionComposeOriginal` in the new plain
(non-/GL) object `Kernel/ActionOrder.cpp`, which does the two ComposeTransform calls' work with the
original's summation order. The drift K1 saw is the whole-link inline budget (kernel.md "Session
2026-11-05"): measured with exported probe functions (`-FI` header, `CL` environment), the tree has margin
0; one probe, an LTCG helper or extra IL in Action flips the same 15 MATCH functions in five TUs (the
controllers' ctors, ~sFloatArrayController / `??_E`, ~sGeometry, CreateClones, sObject::Load,
Transform3D::Rotate, SweepSubObjects inline less). A native object is no IL and Action's IL shrinks, so
only Action changes (map comparison of all functions: 1 differs) and the margin grows to 1. Evidence:
k1emu with the helper executed (`--follow-new`), 4 x 300 cases at 53- and 24-bit precision, all equal.
**There is no precision exception left in the functional build** except K4's LoadModelViewMatrix (below).

### 9.3 Bool / flag re-verification

K3 found that generic inputs make every bool true. For all 71 FUNC-EQ functions the evidence was re-run
with `re/archive/experiments/kbool/sitecustomize.py` on PYTHONPATH (records every executed block edge of both
images in every harness: k1emu, k2emu/cases.py, k3emu/evidence.py, k4emu/cases.sh, test_texmgr_emu.py),
and `branchcov.py` lists for each function every conditional jump of the original and of ours that went
one way only. Each one-sided jump was read: the test of a bool / flag / small-enum argument, member or
global was then given its other value(s) in `re/archive/experiments/kbool/runs.sh` (about 70 extra runs, all
equal); the rest are documented below.

New inputs (all equal on both sides; **no behaviour difference found**): float-array masks with empty
bytes (ComputeValue, Reset); the sLight ctor and a null light in ActivateLight; sMaterial's `flags & 1`
with an opaque colour; Pick without a world object; sObject::RayIntersect with the rtp filter callback;
ComputeMeshNormals with vertices of more than 16 faces (the adjacency cap); sGeometry::RayIntersect
without a distance pointer; SetStageState's MODULATE / ADDSIGNED ops with the 2X / 4X bits; EnableTexGen
with a stage beyond NumTMU and with on = off = 0; LowRender with an invisible object, `_unk_0xae` 3, the
`_unk_0xb1` / `_unk_0xa0` / geometry `_unk_0xa5` flag bits, invisible lights; RenderStripList and DrawFace
without textures / tc sets, with TexGenCoords, bVertexNormals and NumTMU 1; LineTo2D / LineTo3D with
colour 0 and the flush threshold; SetRenderTarget with a target already set and with no texture;
ReleaseRenderTarget without a saved camera; DeleteDrawList with an empty list; InitRenderStates with
ColorMask bits and a non-default stencil function; CreateDrawList with VertexProcessing 0x80; the
sTexture ctor with `load` false, Load with no pixels and with renderTarget set (TEXMGR_EMU_FLAGS=1).

Final coverage over all evidence on the release build (`branchcov.py "cov/f*.jsonl" ...`): the 71
original functions have 1,251 conditional jumps; 788 ran both ways, 229 one way, 234 never (200 of them in
`cEngAnswer::Answer`, which is FUNC-EQ by review); our side 1,242 / 787 / 228 / 227.
Left one-sided, by kind (read side by side, the same test on both sides): `cEngAnswer::Answer` (by
review, K2: every branch paired by `answer_check.py`); inlined EngAlloc / EngFree tails (size 0, the
"Memory OK" message); x87 NaN-only branches (`jp` after `fnstsw`); unsigned-conversion fixups after
`fild`; loop-entry tests of counts that are never 0 in the layouts; null tests of pointers the callers never
pass null; aliasing tests (SetTriangle); globals that only other functions set (WriteText's font flags);
the dead 15-bit TGA path (K5 bug 1). Harness fixes made on the way: K4's `pairs.txt` (the stencil pair),
two ReleaseRenderTarget runs (fake vtables: a null slot of a generated vtable sends both sides into
generated code at address 0, where emucheck does not intercept the call, and they part ways there).

### 9.4 Precision exceptions

* **sCamera::LoadModelViewMatrix** (K4): the texgen inverse-world translation sums in another order; at
  24-bit precision about 1 case in 6 differs by a few ulp (within 1e-5) in `_42` / `_43` of a texture
  matrix of texgen stages; nothing is read back into game state. The only one.
* *(Found later, fixed: section 13.)* The out-of-line ComposeTransform, which no FUNC-EQ entry covered,
  differed at 24-bit precision in about 1 case in 3 (1 ulp of a translation component) until build
  `kernel_msaa3`.

### 9.5 Original bugs kept (QUESTIONS.md Q7), all packages

| function | bug | found |
|---|---|---|
| sFloatController / sVectorController::ComputeValue | interpolation modes 1 (step) and 3 have no case: the target is not written, the function returns true; Bezier with 2 keys falls back to linear | K1 |
| sFloatArrayController::Reset | all selected values equal: scale 0, inv = +inf, (v - mid) * inv = NaN, stored as short 0 | K1 |
| sTransform3DController::Action | sets `self` on the second sub-controller when there is one, else on the first | K1 |
| sGeometry::Load (TMAP chunk) | the texture-set number (signed char) is only tested `< 4`: 0 or >= 0x80 index fields before `_unk_0x48` | K2 |
| sGeometry::ComputeNormals | the vertex sum writes `normals` without the null test of the memset; the shared-flag walk tests this geometry's bit at every step | K3 |
| sCamera::SetRenderTarget | dereferences `t->data` in the stage loop before testing `t` for null | K4 |
| sGeometry::CreateDrawList | only warns at 0xffff vertices and goes on with wrapping 16-bit indices | K4 |
| SetSwapTarget / SetSwapSource (MATCH) | the rectangle's bottom is `y + w` (should be `y + h`) | K4 |
| gliReadTGA | 15-bit true-colour TGAs are rejected (the `bpp != 15` test is dead) | K5 |
| gliReadTGA | colour maps with a first index > 0 are misplaced and partly left BGR (Kilgard's tga.c bug); no bounds checks of header sizes / RLE runs; Load's palette expansion does not check the index | K5 |
| ReadSurface | wrong 16-bit decodes (X1R5G5B5 / A1R5G5B5 green/blue/red, A2B10G10R10 alpha 0..3, grey PixelFormat 8 = (r + 2b + g) >> 2) | K5 |
| WriteSurface / UploadSurface | DataFormat 7 (float RGBA) uploads nothing defined | K5 |
| sTexture::Load | volume textures (TexType 1) become 2D textures, every slice into level 0 | K5 |
| sHashTable::Clean (key mode 0) | stores through the entry's ID[1] (0 in that mode): a mode-0 table with entries crashes when cleaned / destroyed | K7 |
| sHashTable::Find (modes 0-2) | calls FindByID on a null bucket head (works because Sweep tests `this`) | K7 |
| copyoverlap | a forward `rep movsb`: an overlapping copy to a higher address repeats the pattern | K7 |

Not original bugs but our own, fixed during the review: ComputeNormals' argument roles (K3), five x87
orderings (K1 x3, K3 x4: ComputeValue x2, Reset, PointInsideExtendedTriangleQuad, EvalY,
ComputeMeshNormals, RecCloneSubHierarchy), Action (kfinal) and the TexFormats order (kfinal).

**GWX:** with GWX's patched SH3Collisions.act, H.sie's collision-damage fix does not apply with this
Kernel.dll (free layout, section 3 and the note at the top); re-verify it once our own SH3Collisions is
native. (Since 2026-11-21 it applies again with build `kernel_msaa2` and the exe `cp_mod_msaa2`: section 12.)

### 9.6 Release build and checks

`python re\tools\build_kernel.py build\kernel_build1`: link rc 0, 0 unresolved, check PASS (637/637
exports with the original ordinals, 93/93 imports, 38 exported vftables / 458 slots, 71 exported data
items). The SHA-256 changes with every build (link's TimeDateStamp). Tests on that build: src/tests/Kernel
`run_tests.py` (637 exports by name and ordinal, 197 hand checks, 35 x 40 differential cases: PASS),
`run_k1_tests.py` (16 checks), `run_k3_tests.py` (13 checks); `re/tests` test_build_kernel, test_emucheck,
test_kernel_load, test_texmgr_emu: 15 passed; the K1-K5 evidence scripts and `kbool/runs.sh` on it: all
runs PASS (after the two harness fixes above). The byte-identical sh3.exe build is unaffected
(`build_sh3exe.py`: SHA-256 9914dace..., identical to the reference). How to test it in the game:
[KERNEL_TEST.md](KERNEL_TEST.md).

## 10. The InitRenderStates crash, the read gap, and the sweep (kread, 2026-11-21)

### 10.1 What happened

The first game test of the rebuilt Kernel.dll (build 2) crashed at startup inside our DLL.
`InitRenderStates` (OTLENG_dx.CPP, recorded FUNC-EQ by K4) re-activates the textures of the stages with
`FLDP(&Tex, sTexture **, 4)[i]`: it loaded the dword at `Tex+4` as a **pointer** and indexed through it,
where the original tests the slot array **in place** (`cmp [esi*4 + Tex+4], 0`). At startup `Tex+4` is
NULL: access violation. Fixed by the coordinator (`TEX_ACTIVE(i) && TEX_ENABLED`, the form the three other
sites use).

Why the verification missed it: emucheck and every package harness compared the outcome, the return value,
the callee-saved registers, the final memory **writes** and the call trace, but **not the reads**. On
generated memory the extra indirection only changes which bytes are looked at; both versions skipped
`MakeActive` alike, so writes and calls agreed. K4's side-by-side reading even noted "the stage loop
addresses from base +8 (original) / +4 (ours)" and took it for addressing. The static audit
(kernel_audit's `globals` fingerprint) counts relocated operands per data key, and Tex was referenced on
both sides, so it did not stand out either.

### 10.2 The tool change: memory reads are compared

`re/tools/emucheck.py` ("memory reads" section; used by k1emu, k2emu, k3emu unchanged, by the K4 copy
`emucheck_k4.py` through `install_read_hooks` / `compare_reads`, and by `re/archive/tests/texmgr_emu.py` /
`test_texmgr_emu.py` for the call-tree runs):

* **What is recorded:** every read outside the stack (UC_HOOK_MEM_READ; the stubs, intrinsics, return page
  and fake import targets excluded) by the function and everything it executes (followed / inlined
  callees, the call tree in texmgr_emu), as the first value per (address, width), and only for bytes the
  run did not write before ("input reads": a function reading back its own store is already compared as a
  write).
* **Set, not sequence.** Hoisted, re-loaded, CSE'd and reordered loads are code generation (the two builds
  differ there all the time: LTCG register allocation, loop-invariant loads, reloads after calls); the order
  of *effects* is already compared by the in-order call trace and the final writes. What the bug class
  changes is *which* locations are read, so the comparison is the set of locations (with their values).
* **Locations:** image data in writable sections by name + offset (the original's address translated to
  ours) when that name is credible on both sides (`data_key`: the containing name exists on both sides, no
  other name lies between it and name + delta on the other side, and the initial bytes around agree on both
  sides; otherwise the read is compared by content, as unnamed data); IAT slots by import; read-only data
  by content; generated / heap / harness memory by address (it is laid out identically for both sides, so a
  pointer chased from the same inputs lands on the same address). Reported as "Sym+0x10", "arg1+0x8",
  "[ecx+0x4]+0x20" (provenance of the pointer).
* **Fails:** a location read on one side only, through another number of indirections (the other side
  reads other addresses), unnamed data or a pointer-valued constant read on one side only, a value that
  differs at the same location. **Tolerated (counted in the summary line):** the same bytes read at another
  width or split (`test byte` vs `test dword`, one qword vs two dwords) and a plain constant read on one side
  only (fld1 vs a 1.0 literal).
* **One harness artefact fixed on the way:** a generated slot number used as an index into a static table
  (`LightTable[light->slot]` in LowRender, with a random slot) reads far outside the image, at addresses that
  differ by the two builds' placement of LightTable (0x10). Such reads (instruction displacement = an image
  datum) are located as (datum by name, offset) and their values are not compared.
* Every summary line now ends with `reads compared: N located, W width-tolerated, C plain constants one
  side only`; `--record` evidence lines say "memory reads compared". `EMUCHECK_READS=0` turns it off.
* **Negative test** (`re/tests/test_emucheck.py::test_array_read_as_pointer_differs`): a copy of OUR build
  with the crash put back in the same 17 bytes (`mov eax, offset Tex; mov edx, [eax+4]; cmp [edx+esi*4],
  ebx; ...`) runs K4's InitRenderStates case: PASS with reads off (the gap), **FAIL with reads on** ("4-byte
  read of Tex+0x8 by the original only ... read of [Tex+0x4]+0x0 by the new only"), and the fixed build
  PASSes.

### 10.3 Static check: how each function addresses every global (`re/archive/tools/kernel_addrmode.py`)

For all 574 annotated functions (the ltcgmatch reports plus cServer) both copies are disassembled and
every relocated data operand is classified by its use: `direct:Wn` ([G]), `index*S:Wn` ([G + reg*S]),
`base:Wn` ([reg + G]), `addr` / `addr*S` (the address as a value), `addr->Wn` (the address in a register,
then [reg + d]) and `ptr->Wn` (a dword loaded from G, then dereferenced: one indirection more). Data keys are
kernel_audit's (the original's addresses translated through the relocations of byte-identical functions
and the reports' data bindings); an original datum without a translation is paired with one of ours that
has the same set of modes. Per function the sets of (key, mode) are compared.

Result on build 3: **574 functions, 5 flagged, 0 of them MATCH** (MATCH functions are clean, as they must
be; 74 untranslated original data items paired by mode set). The five, read side by side, are naming
artefacts, the instructions are the same: cEngAnswer::Answer (`mov ebx, Tex+0x130`, untranslated on the
original side), PointInsideTriangleQuad / PointInsideExtendedTriangleQuad (the same static table at the
same address 0x10068128 on both sides, named differently), EnableTexGen / InitRenderStates (the TexGen
statics behind TexFlipMatrix, 0x10 apart in the two layouts). On the crash copy of 10.2 the tool flags
InitRenderStates' Tex with `ptr->W4` on our side and `index*4:W4` at Tex+0x4 on the original's.

### 10.4 Source sweep for the same bug class

`FLDP` / `FLD` / `CAMF` / `MATF` uses and the view macros built on them (GEO_*, CAM_*, OBJ_*, PS_*, FA_*,
TEX_*), every `(T **)` cast, every `((T *)((char *)x + n))[i]` / `(&FLD(T, n))[i]` view: 211 sites in 95
annotated functions. 68 of those functions are MATCH (byte-identical under the real LTCG codegen, so the
indirection is the original's by construction). The 27 others are FUNC-EQ functions; each site was checked
for the type: in-place arrays are written with `&` (`GEO_TCINDEX` = `&FLDP(g, unsigned short *, 0x48)`,
`GEO_TEXIDX`, `CAM_LIGHTS`, `(&FLD(unsigned int, 0x60))[j * 2]`, `CAM_BP` = `(float **)&sCamera::bp` with
`static float *bp[1000]`), pointer fields without (`GEO_FACEPLANES`, `GEO_DIFFUSE`, `GEO_DRAWLIST`,
`FA_FRAMES` / `FA_MASK` = the two pointer slots of `_unk_0x5c`, `PSG_SIZES` = `_unk_0xac[0]` while
SetPointSpriteStates reads the three floats `_unk_0xac[1..3]` in place, as the original), and every one of
the 27 functions ran in the re-verification below with reads compared over the paths that use them (the
static check of 10.3 covers the globals among them). The other FLDP-on-a-global site (`TEX_ACTIVE`) is the
fixed one. **No other instance found.**

### 10.5 Re-verification of the 71 FUNC-EQ entries with reads compared

`re/archive/experiments/kread/reverify.sh OUT` runs every evidence run behind the 71 entries with
`EMUCHECK_READS=1`: K1 (emucheck / k1emu, seeds 1 and 7 and 24-bit precision, 300 cases each, Action with
its followed helper), K2 (`k2emu/cases.py all`: 431 layouts; the sLight ctor), K3 (`k3emu/evidence.py`, 34
runs), K4 (`k4emu/cases.sh`), K5 (`test_texmgr_emu.py`, 6,100 call-tree cases, also with
`TEXMGR_EMU_FLAGS=1`; the plain runs of the sTexture ctor and GetPixels) and kfinal's flag runs
(`kbool/runs.sh`). Result on build 3 (= build 2 plus the coordinator's InitRenderStates fix), **every run
PASS with reads compared**: K1 59 runs, K2 432, K3 34, K4 86 (cases.sh), K5 the two call-tree sweeps (2 x 6,100
cases) and the sTexture ctor run, kfinal 59 flag runs. GetPixels' plain emucheck run (40 generated cases, a
secondary run beside its 600 + 600 call-tree cases, which PASS with reads) takes about two hours with or
without reads (unicorn's mem_map over thousands of lazily generated pages) and now ends with 8 cases timed
out and 32 faulted **identically on both sides** (0 different, no case returned, so the summary says FAIL:
it tests nothing; the same with reads off, so it is not the read check; K5 had recorded 35 equal with an
older emucheck). GetPixels' FUNC-EQ rests on the call-tree cases and K5's reading, as before. Read-comparison
counters: 0 width-tolerated and 0 one-sided constants in every run; the only failures seen while bringing
the check up were the two harness artefacts above (unnamed / shifted statics, the out-of-range light slot),
both fixed in the tool, not in the source. **No further behaviour difference was found**: the 71 entries
stay FUNC-EQ (each got a "kread 2026-11-21" evidence line in `re/archive/tools/data/func_eq/kernel.json`;
InitRenderStates' line records the fix), none went back to DIFF. ltcgmatch over the ten /GL TUs (private
report directory) after the fix: 503/574 MATCH, unchanged; MATCH + FUNC-EQ 574/574.

### 10.6 Build 3 and checks

`python re\tools\build_kernel.py build\kernel_build3`: link rc 0, 0 unresolved, check PASS (637/637
exports, 93/93 imports, 38 vftables / 458 slots, 71 data items). SHA-256 7904e1af33705669ba4ae2580a2ac50c37afa177e3d6bb397d539c1bd7e099b8 (changes with every
link: TimeDateStamp). Tests on it: src/tests/Kernel `run_tests.py` (PASS: 637 exports by name and ordinal,
hand checks, differential cases), `run_k1_tests.py` 16/16, `run_k3_tests.py` 13/13; `re/tests`
test_build_kernel, test_emucheck (with the new negative test), test_kernel_load: 11 passed;
test_texmgr_emu: 5 passed. The byte-identical sh3.exe is unaffected (`build_sh3exe.py --no-icon`: SHA-256
302e838e..., identical to the reference; no sh3.exe TU was touched).

## 11. Multisample antialiasing (MSAA, 2026-11-21)

The modernization sh3.exe's `[Display] AntiAliasing` is implemented in **our** Kernel.dll. This is the
first deliberate deviation from "functionally identical to the original": two new exports, and new
behaviour only when a client asks for it. The design and the list of affected paths are in
[RESOLUTION_DESIGN.md](../modernization/RESOLUTION_DESIGN.md#antialiasing-a4-msaa-in-our-kerneldll). In
short: the game renders into a multisampled render target (plus a multisampled depth surface), which is
resolved into the unchanged COPY back buffer before `Present`. The swap chain stays untouched; Kernel's
own `SetAntiAliasing` multisamples the swap chain instead.

### 11.1 The new exports and the build switch

* `int SetMultiSampling(int samples, int quality)` and
  `int GetMultiSampling(int *quality, int *status, int *queryScale)`: `extern "C"`, `__cdecl`
  (`Kernel/MultiSample.h` has the typedefs, the export names and the status codes). The plain names sort
  after all 637 decorated ones, so link numbers them **638 / 639**, and every original ordinal stays.
  sh3.exe resolves them with `GetProcAddress`, so its import table is unchanged. With the original
  Kernel.dll it logs that AA is unavailable and continues.
* `build_kernel.py` defines **`KERNEL_MSAA`** (recipe `defines`) and links the new plain (non-/GL) object
  `Kernel/MultiSample.cpp`. ltcgmatch and the hybrid relink compile without the define. There every hook
  macro (`KernelImpl_D3D.h`) is the original's tokens or nothing, and the line numbers of OTLENG_dx.CPP
  and TEXMGR_dx.CPP are unchanged (the hooks sit on existing lines; `#ifndef` / `#endif` replace two empty
  lines). ltcgmatch over the ten /GL TUs afterwards (private report directory): **503 / 574 MATCH,
  unchanged**.
* `check_dll.py` has a per-image allow-list, `ALLOWED_NEW_EXPORTS`. An export the original lacks passes
  only if the list names it, it is code, and its ordinal lies above every original ordinal. Any other
  extra or missing export, any ordinal change, and any vftable or data difference still fails.
  `test_build_kernel.py` checks that removing one name from the list makes that export fail. The K7
  harness (`run_tests.py check_exports`) uses the same list.

### 11.2 Hooks, and the inline budget

The hooks are in `PresentFrame` (resolve; the target is created at the end of the first frame), in
`ResetDevice` (release before `Reset`, create again after it), in `Close3DEngine`, in `GrabScreen` (the
source when no texture target is set) and in `sOcclusionQuery::StartCounter` / `Poll` (a query's
quads are drawn into the back buffer, where one pixel is one count; until 2026-12-02 the counts were scaled). Each hook first tests `MsRequest` / `MsActive` (MultiSample.cpp).
With no request, nothing is called.

The link sits on its whole-program inline budget (K1.md section 3). The hooks' IL alone made the same 15
functions inline less (the controllers' constructors, ~sFloatArrayController / `??_E`, ~sGeometry,
CreateClones, sObject::Load, Transform3D::Rotate, SweepSubObjects). The fix: `SetAntiAliasing`, which is
exported and called by nothing inside the DLL, is compiled in MultiSample.cpp instead, statement for
statement. That takes its IL out of the link. Its `AntiAlias` is then not static (`MS_STATIC`). Two more
precautions: MultiSample.cpp does not reference `bInScene`, because a reference from a native object
changes LTCG's store order in InitRenderStates; and it does not use a /GS-protected local buffer.

**Evidence, every function compared.** `re/archive/experiments/kmsaa/fncmp.py` disassembles both builds'
functions from the maps, with relocated operands and branch targets replaced by symbol + offset and jump
tables as offsets. It compared the KERNEL_MSAA build against `build_base.py`'s build of the same sources
without it. That build equals build 3: 0 of 654 game functions differ. Result: **9 functions differ, all intended.**

* `PresentFrame`, `ResetDevice`, `Close3DEngine`, `GrabScreen`, `StartCounter`, `Poll` (the hooks);
* `StopCounter` (it inlines Poll);
* `SetAntiAliasing` (now a native compile: the same instructions, one store scheduled before the vtable
  load);
* `Init3DEngine` (instructions identical; it reads `AntiAlias` by name, where the static was unnamed).

### 11.3 Re-verification with no request (memory reads compared)

`re/archive/experiments/kmsaa/cases.sh OUT` runs `msemu.py`, which is K4's `emuk4.py` (fake IDirect3DDevice9)
with three additions: PresentFrame's user32 imports stubbed, `--poke-static`, and the read tolerance
below. It covers each of the nine functions:

* PresentFrame: TestCooperativeLevel S_OK / DEVICENOTRESET / generated, in scene, SwapTarget 1 and 2,
  SwapSource set;
* ResetDevice: Reset OK / lost / generated;
* Close3DEngine;
* GrabScreen: the back buffer and a texture target, clipped rectangles;
* StartCounter, Poll and StopCounter: a fixed query object, GetData S_OK / S_FALSE / error, no query;
* SetAntiAliasing: counts 0..20, both flags, Direct3DCreate9 failing;
* Init3DEngine: sizes, bpp, both flags, version right and wrong.

Result on `build\kernel_msaa1`: **every run PASS** (33 runs). The first StartCounter runs used a generated
query object, and they reported DIFFERENT. The pop count of the generated vtable call was unknown, so the
stack was left unbalanced, and the two sides returned into generated memory at different places: a
harness artefact. They were replaced by runs with a fixed query object. The tool changes made for it:

* `emucheck.py` **NEW_ONLY_DATA** (`--new-only-data`, `EMUCHECK_NEW_ONLY_DATA`; `_MsRequest` and
  `_MsActive` by default): a read of such a datum by our side is not compared when the value read is 0,
  and it is counted in the summary line. Any other value, and every other read, is compared as before.
* `emucheck.py` `IMPORT_POP`: the user32 imports of PresentFrame.
* `emuk4.py` **layout_shift**: pairs.txt and the NEW parts of cases.sh's `--poke` values are K4-layout
  addresses. The MSAA build's .text grows past a page, so .rdata, .data and .bss start elsewhere. Each
  block is moved by the shift of one anchor of Kernel's own data. The K4 layout itself is unchanged
  (shift 0).
* `test_emucheck.py`: ToRadAngles now gets a mode of 0..5. A generated mode indexed far outside the
  `axisOrder` table, which compared equal only while the table sat at the original's address.

The other checks on `build\kernel_msaa1`:

* `re/tests`: test_build_kernel (with the new negative case), test_emucheck, test_kernel_load: 12 passed;
  test_texmgr_emu: 5 passed;
* src/tests/Kernel: `run_tests.py` PASS (637 original exports by name and ordinal, hand checks,
  differential cases), `run_k1_tests.py` 16/16, `run_k3_tests.py` 13/13;
* `run_ms_tests.py` (new): `test_ms_select.exe`, 40 checks. It covers the selection logic against a fake
  device check (both formats, a count whose creation fails, the quality clamp)
  and the two exports resolved by name, without a device. Since 2026-12-02 `test_ms_query.exe` runs first: where
  occlusion queries draw while MSAA is active, against a fake device.

**Not covered:** the MSAA path itself (`MsActive != 0`) needs a real device. It was not emulated, and no
device was created in any test (project rule). It is reviewed, and the in-game checklist is in
[KERNEL_TEST.md section 6](KERNEL_TEST.md#6-antialiasing-msaa-checklist).

### 11.4 Build

`python re\tools\build_kernel.py build\kernel_msaa1`: link rc 0, 0 unresolved, check PASS (637 / 639
exports, of which 2 are allowed additions; 93 / 93 imports, 38 vftables / 458 slots, 71 data items).
SHA-256 `5236fec78ec7bc88845307671a773229ea297e8577e14b8614ac4946cfed1efe`; this changes with every link
(TimeDateStamp).

## 12. GWX collision-damage fix: a TEMPORARY layout device (2026-11-21)

> **Removed on SH3-Premodernization (2026-11-27)** with the GWX-compatible build: the recipe's `gwx_collision`,
> build_dll.py's filler (`gwx_layout`, `write_pad_obj`), `check_gwx_collision.py` and its tests in
> test_build_kernel.py, and the exe side (CPGwxSceneAction.cpp). Our own SH3Collisions.act applies
> `CollisionDamageFactor`. `--no-gwx-collision` is still accepted and does nothing. Everything below is on tag v1.3.

**TEMPORARY (GWX-DLL compatibility)**, user-approved. Remove when our own SH3Collisions applies
`CollisionDamageFactor` in ColisionableObject::HitDamage. Then the Kernel filler, `check_gwx_collision.py`,
KEPT_SITES' `jmp back` and `CommunityPatches/CPGwxSceneAction.cpp` all go.

### 12.1 What GWX's SH3Collisions tests (static walk, copies of the original files)

H.sie's cave at sAmmoDamageInfo::GetDamage (GWX's SH3Collisions.act; it differs from the Steam file only in
the hook 0x10001460 and the cave 0x10018050-0x1001809d) scales the damage only when
`[esp+0x1c0] == 0x004d741f`, `[esp+0x1ac] & 0xffff == 0xe8a0` and `edi` is the player's ColisionableObject.
The cave's esp is E-4, where E is GetDamage's entry esp. Frames, read from the original code (each
"D" is the distance from a function's entry esp to its callee's entry esp):

| function | address | D | made of | entry esp | [entry] |
|---|---|---|---|---|---|
| sAmmoDamageInfo::GetDamage (cave) | 0x10001460 | - | `push ecx` | E | 0x100036b6 (into HitDamage) |
| ColisionableObject::HitDamage | 0x10003600 | 0x38 | sub 0x18, 4 pushes, 3 args (virtual call at 0x100036b3) | E+0x38 | 0x10009da9 / 0x10009e3f |
| SH3CollisionEffects::OnCollision | 0x10009c60 | 0xc0 | sub 0x9c, 4 pushes, 4 args (both HitDamage calls) | E+0xf8 | 0x1000e013 |
| SH3ColManager::Action | 0x1000d5a0 | 0xc4 | sub 0xac, 4 pushes, 1 arg (listener call 0x1000e010) | **E+0x1bc** | **0x4d741f** |

0x38 + 0xc0 + 0xc4 = 0x1bc = 0x1c0 - 4: the first test is SH3ColManager::Action's own return slot. m_818
is the SH3ColManager (game/scene.cpp `sRuntimeClass::Create("SH3ColManager", ...)`), and CGameSim::Action
calls it directly at 0x4d741c. **No Kernel frame lies in this chain.** The grounding path (OnImpact:
D 0xd0, listener call D 0xc4) gives 0x1cc. The zone damage (ZoneDamage) is deeper still. So only the
hull damage of ship-ship collisions is ever scaled.

**The second slot, E+0x1a8 = the manager's entry - 0x14, is stale.** It is an uninitialised local of
SH3ColManager::Action (post-prologue `[esp+0xa8]`). Before the listener call it is written only through
SphereHit's `normal` output (normal[2], static-object grounding pass). In GWX's exe the scene loop just
before the call (`o->Action(step)` at 0x4d7406) runs at the same esp: `push ebp; call [edx+24h]` for both,
so every Action is entered at L-8. Every Kernel scene object uses sObject::Action (all exported vftables
checked). sObject::Action's return slots relative to its entry are: +0x12 (the +0x28 object) -0x10;
controllers +0x2d and the +0xa0 list +0x4d -0x14 (returns ...e810 / ...e830); ComposeTransform +0x80 -0x10;
**children +0xbd -0x14 (return 0x1000e8a0)**; the parent's RemoveChild +0xec -0x18, after `push 0` at -0x14;
DeleteMe +0x110 -0xc (its own `push 1; call [eax]` puts 0x10001833 at -0x14). So the test passes when the
last write to that slot was the children call: the last top-level scene object (or the last one that wrote
the slot) had children and took neither the RemoveChild path nor a DeleteMe that freed it.

### 12.2 What our builds did, and the two fixes

| | GWX (1.4 exe + original Kernel) | our CP exe before + any Kernel | **cp_mod_msaa2 + kernel_msaa2** |
|---|---|---|---|
| loop `o->Action` entered at | L-8 | L-8 | L-8 |
| SH3ColManager::Action entered at | L-8 | **L-0x1c** (wrapper: 2 args, ret, ebp, `done`, dt) | L-8 |
| [entry] (cave +0x1c0) | 0x4d741f | 0x4d741f | 0x4d741f |
| [entry-0x14] (cave +0x1ac) | child-call return of the loop's sObject::Action (0x1000e8a0) | the *grandchild* level's slot (loop entry - 0x28) | child-call return of the loop's sObject::Action, **0x1000e8a0** |
| child-call return address | 0x1000e8a0 | 0x1000e7e0 (free layout, msaa1) | 0x1000e8a0 |

1. **Kernel (`build_kernel.py`, recipe `gwx_collision`, default; `--no-gwx-collision` = off).** A COFF
   object of int3 bytes that the build writes itself (`GwxCollisionPad.obj`, one COMDAT `_GwxCollisionPad`,
   kept by `/INCLUDE`) is put first in .text by `/ORDER`. Link places native objects behind the LTCG code,
   so a filler in the object list does not move anything. The build links once without the filler, then
   with fillers of 0x10, 0x20, ... bytes and takes the smallest that lands. The filler does not shift
   linearly: with `/ORDER` link also orders the ICF survivors and inline copies a little differently, by the
   filler's size. The fallback is the filler plus the function itself in the order file (exact, filler
   0xd7e0; tested). For build `kernel_msaa2` the filler is **0xd0 bytes** and sObject::Action is at
   **0x1000e7e0**, the original's address. Every game function's code is identical to `kernel_msaa1`
   (`kmsaa/fncmp.py`: 671 common functions, 0 differ; the only new one is the filler). All 1,197 data symbols
   are at the same addresses. Only code addresses moved.
2. **Exe (`CommunityPatches/CPGwxSceneAction.cpp`, `build_cp.py` KEPT_SITES).** The kept filler is now
   `call [eax+24h]; jmp _cp_gwx_SceneActionBack`. The naked `cp::gwx::SceneActionCall` pops its return
   address (kept in a static) and `mgr`, sets ecx = mgr and eax = its vftable, and jumps to the kept call. So
   the manager is entered at L-8 with [L-8] = 0x4d741f and [L-4] = dt. Action's `ret 4` leaves esp = L; the
   back thunk does `sub esp, 8` and returns through the static. Its caller removes the two argument slots.
   ebx / esi / edi / ebp are untouched; eax / ecx / edx are clobbered (cdecl). The contract is in the file.

### 12.3 Checks

* `re/tools/check_gwx_collision.py` (called by build_kernel.py whenever the GWX layout is built; its
  failures fail the build) checks four things. The child-loop call at sObject::Action+0xbd is
  `call [edx+24h]` and its return address ends in 0xe8a0. sObject::Action and sRefTarget::DeleteMe are the
  original's code instruction by instruction (relocated fields and rel32 targets by name). sObject::Action's
  call return slots equal the original's (the stack walk above; the children call at entry-0x14).
  ComposeTransform has the original's stack shape (since `kernel_msaa3` also its whole code, the call to
  MatrixProduct by name: section 13), DeleteMe is vftable slot 10, and DeleteMe's own return
  address does not end in 0xe8a0. The Kernel prologues that can reach the slot through the +0x28 object
  (sTransform3DController / sKeyController / sRefTarget::Action) are the original's too (checked by hand).
* `re/tests/test_build_kernel.py`: the check passes on the default build. It fails on a copy with
  sObject::Action's `push edi` at +0xbc made a `nop`, and on the `--no-gwx-collision` build.
* `re/tools/check_cp_compat.py` checks four things. GWX's exe has both calls at one esp. In our
  CGameSim::Action, nothing between the loop call and the wrapper call moves esp. The wrapper and the back
  thunk have the exact instruction shape above. The filler's `jmp` reaches the back thunk. On
  `cp_mod_msaa1` (the old wrapper) it fails.
* `src/tests/CommunityPatches/test_cp_gwx_sceneaction.cpp` (native, original toolchain, run_tests.py),
  15 checks. A hand-written caller reproduces our CGameSim::Action's sequence, and a stub reproduces the
  filler. It checks: the manager is entered at the loop object's esp; the stale slot holds the loop
  object's mark; the return address, dt, ecx and eax are right; esp is balanced; the callee-saved registers
  are preserved. A C++ caller checks only the balance.
* `re/tests/test_cp_gwx_sceneaction_emu.py` runs OUR built exe in unicorn, from the scene loop to after the
  wrapper call, with fake objects: two scene objects, then the manager, all at one esp. It checks
  [entry] = 0x4d741f, the last scene object's mark in [entry-0x14], esp and ebx / esi / ebp restored. It
  fails on `cp_mod_msaa1`.

### 12.4 Builds and tests

`python re\tools\build_kernel.py build\kernel_msaa2`: link rc 0, 0 unresolved, check PASS (637 / 639
exports, 2 allowed additions, 93 / 93 imports, 38 vftables / 458 slots, 71 data items), gwx collision check
PASS. SHA-256 `3598b06201261ad3d0b75a8bc0d5cb46cfb4bef4c95d1a4f557faf32c6cdd678`.
`python re\archive\tools\build_cp.py build\cp_mod_msaa2 --mode cp+mod --icon sh3.ico`: reference 9914dace...
IDENTICAL, sh3.exe SHA-256 `944c27e88d1134f1037f361713fc735574e10e9620381afbb0435e3131838978`,
communitypatches.ini copied; check_cp_compat 0 failed. objhash over all 524 TUs without the defines: no
sh3.exe TU differs from `build/objbase.json` (only CommunityPatches, Modernization and the Kernel TUs of the
review packages, as before). Tests: re/tests test_build_kernel, test_emucheck, test_kernel_load,
test_texmgr_emu, test_cp_gwx_sceneaction_emu: 21 passed; src/tests/Kernel run_tests PASS, run_k1_tests
16/16, run_k3_tests 13/13, run_ms_tests 40/40; src/tests/CommunityPatches run_tests all passed. No function's
code changed, so no FUNC-EQ evidence needed redoing. The layout-dependent emulation runs were still
repeated on kernel_msaa2, with reads compared:

* `k4emu/cases.sh`: every run PASS.
* emucheck of sObject::Action: 200 cases, 116 equal, 54 + 30 timed out / faulted alike, 0 different.
* `kmsaa/cases.sh`: 32 of 33 runs PASS (resolved in section 13: a harness artefact, fixed in msemu.py). The
  exception is Init3DEngine seed 2, case 36: the original timed
  out, ours faulted. Both sides make the same first 12 calls with the same arguments. These are
  Direct3DCreate9, then calls through the generated IDirect3D9 vtable, the last of them to address 1.
  Then the next call target, which the function reads from generated objects, differs (0x010ddd00 /
  0x010ccd00). With `kernel_msaa1` the same case gives the same calls on both sides (both time out), and
  Init3DEngine's code is the same in both builds (fncmp). The divergence therefore comes from the moved code
  addresses (return addresses left on the stack) on a path that is already running on garbage. It is the
  harness artefact class of section 9.3 (generated vtables), not a behaviour difference.

### 12.5 Side finding: the out-of-line ComposeTransform (fixed in section 13)

The out-of-line ComposeTransform that sObject::Action calls is not the original 0x10001180's x87 code, in
every from-source build so far. The y and z translation sums associate differently: the original computes
(m[r][1]*t1 + m[r][2]*t2) + m[r][0]*t0, while ours follows KernelImpl.h's source order, (m[r][1]*t1 +
m[r][0]*t0) + m[r][2]*t2. It is unannotated, so ltcgmatch never byte-checked it, and no FUNC-EQ entry
covers it. The difference is at most the last bit of a world-transform float. The stack shape is the
original's, so the GWX slot is not affected. Reported to the coordinator; a fix touches the shared header.
Fixed in build `kernel_msaa3` (section 13).

## 13. The out-of-line header copies (kcompose, 2026-11-21)

### 13.1 What was compared, and the one difference

The functional build's code that no annotation covers and that something calls: the out-of-line copies of
header inlines and compiler helpers. From the link map, every function of a game object without a report
binding, with its rel32 call sites. Called ones: ComposeTransform (7 sites: sObject::Action, AddChild,
ChangeParent, UpdateMatrix, sTransform3DController::Reset, cEngAnswer::CreateClones, cEngAnswer::Answer),
RelativeTransform (4: Reset, CreateClones, ChangeParent, sCamera::LowRender), `??_I` (1), `??_H` (26), the
EngAlloc / EngFree ICF names (annotated), ActionComposeOriginal (section 9.2) and MultiSample.cpp (section
11). Side by side with the original (instructions, the calls by target name): RelativeTransform 0x100011f0,
`??_I` 0x10001330, `??_H` 0x10006a50 and TransformPoint 0x10001120 (annotated, MATCH) are the original's
instructions. **ComposeTransform 0x10001180 is not:** rows y and z sum (m[i][1]*t1 + m[i][0]*t0) + m[i][2]*t2,
where the original sums (m[i][1]*t1 + m[i][2]*t2) + m[i][0]*t0 (row x was right). emucheck on
`kernel_msaa2`: 300 / 300 cases equal at 53-bit precision, **96 / 300 different at 24-bit** (D3D's mode, the
game's): 1 ulp of a translation component. Through sObject::Action -> UpdateMatrix this is every scene
object's world translation.

### 13.2 The fix: the rows as a loop (functional build only)

cl 13.10 sorts the operands of a `+` chain by keys built from temp numbers, not by spelling (c2-internals.md
"Commutative operand sort"), so reordering the terms changes nothing (measured: the same code). Measured
forms, each a full build compared with `kmsaa/fncmp.py` against the current build:

| form | ComposeTransform | other functions |
|---|---|---|
| terms reordered | unchanged | 0 differ |
| `#pragma optimize("p", on)` | still rows y / z wrong, plus two float spills (`sub esp, 8`: stack shape broken) | 0 |
| an inlined copy of TransformPoint's body | unchanged | 0 |
| parameters in another order | unchanged (callers change) | 7 |
| loop `t[i] = m[i][0]*t0 + m[i][1]*t1 + m[i][2]*t2 + t[i]` | rows right; row x's first product `fld [eax]; fmul [ecx+0x24]` (the original loads t0 first: the same value) | 0 |
| **loop over `float *r = parent.m[i]`** | **the original's 37 instructions** | **0** |

KernelImpl.h now has the last form under `#ifdef KERNEL_K1_ACTION_ORDER` (the functional build's define,
build_kernel.py; ltcgmatch and the hybrid relink compile without it and see the statement form as
before). Why it does not drift:

* In the functional build no function inlines ComposeTransform: sTransform3DController::Action calls
  ActionComposeOriginal (section 9.2) and every other caller calls the out-of-line copy. `fncmp.py
  kernel_msaa2 kernel_msaa3`: **672 common functions, 1 differs: ComposeTransform** (37 / 37
  instructions). So the inline budget (margin 0, section 9.2) did not flip.
* The byte-level tools are untouched by the define. ltcgmatch over the ten /GL TUs (private report
  directory): **503 / 574 MATCH, unchanged**, every status equal to the shared reports. (With the loop
  unguarded, MATCH stays 503 too, but sTransform3DController::Action's two inline copies in the ltcgmatch
  build move from 28 to 36 byte differences; so the guard stays.) The one similarity that differs from the
  shared reports, InitRenderStates 0.814 -> 0.855, is the coordinator's fix of section 10.1 (the shared
  report predates it); the probe build gives the same.
* `check_gwx_collision.py` now compares ComposeTransform's **whole code** with the original's (the call to
  MatrixProduct by name), besides its stack shape. PASS on `kernel_msaa3`; on `kernel_msaa2` it fails with
  the row-y difference. `test_build_kernel.py::test_compose_transform_old_order_fails` puts row y's old
  order back into a copy of the build (same stack shape) and expects that failure.

### 13.3 Evidence (memory reads compared)

`re/archive/experiments/kcompose/cases.sh OUT`, on `kernel_msaa3`, every run PASS, at fpcw 0x027f and 0x007f, seeds 1
and 7:

* emucheck ComposeTransform, RelativeTransform, TransformPoint: 1,000 cases each (`--fill floats`), all
  equal (4 x 1,000 per function). Also `--fill mixed` for ComposeTransform: 4 x 1,000 equal.
* sObject::Action with the out-of-line ComposeTransform **and** MatrixProduct executed on both sides
  (`k3emu --follow`; hand-made objects `kcompose/objgen.py`: a parent in 7 of 8 cases, random local / world
  transforms and flags): 4 x 500 cases, all equal, so the whole transform chain sObject::Action ->
  UpdateMatrix -> ComposeTransform -> MatrixProduct is bit-identical.
* Negative: the same script on `kernel_msaa2` fails exactly the 24-bit runs (ComposeTransform 380 and 367 of
  1,000 different; the Action chain 108 and 118 of 500), and passes the 53-bit ones.
* Plain emucheck of sObject::Action (callees stubbed, generated memory, as section 12.4): 200 cases, 116
  equal, 54 + 30 timed out / faulted alike, 0 different.

ComposeTransform has no report binding (section 9.1: annotating it costs 48 MATCHes), so there is no FUNC-EQ
entry; this section is its evidence line. No precision exception is left except LoadModelViewMatrix (9.4).

### 13.4 Harness fixes

* **kmsaa Init3DEngine seed 2, case 36 (section 12.4): a harness artefact.** The call trace showed it: with a
  generated IDirect3D9 (Direct3DCreate9's generated return value) every method call had an unknown pop count
  (`counted: false`, no arguments recorded), the stack drifted by the arguments of each call, and after the
  twelfth call both sides ran on garbage that included return addresses read back as data (they differ by
  the code placement). `msemu.py --fake-d3d`: Direct3DCreate9 returns a fake IDirect3D9 (0x860000) with the
  17 methods named `d3d:<name>` and their stdcall pops from the SDK's d3d9.h; CreateDevice stores the fake
  device. The seed 2 run uses it (40 / 40 equal; the calls are now GetDeviceCaps, GetAdapterDisplayMode, 8
  CheckDeviceType, Release), and two runs are new: Init3DEngine seed 4 with every method succeeding
  (CreateDevice, InitRenderStates, Clear / Present, CreateQuery; 40 / 40 equal) and SetAntiAliasing seed 4
  with a successful IDirect3D9. `kmsaa/cases.sh build\kernel_msaa3`: **36 / 36 runs PASS**.
* **K3 RecCloneSubHierarchy run** (`k3emu/evidence.py`): it followed `10001180=10004400`, build 3's address
  of our ComposeTransform, which named another function in every later layout (the kread reverify on
  `kernel_msaa3` showed 27 of 100 different: "call 3: original MatrixProduct, new ComposeTransform"). Our
  address now comes from the map: 100 / 100 equal on `kernel_msaa2` and `kernel_msaa3`.

### 13.5 Build and checks

`python re\tools\build_kernel.py build\kernel_msaa3`: link rc 0, 0 unresolved, check PASS (637 / 639 exports,
2 allowed additions, 93 / 93 imports, 38 vftables / 458 slots, 71 data items), gwx collision check PASS
(sObject::Action at 0x1000e7e0, child-loop return 0x1000e8a0; ComposeTransform: 37 instructions, the
original's code). SHA-256 `0f26e90ff36c31ca49206ea8cd24fe26e9a52a909621b5c47dabfb464a832f01`. Tests:
src/tests/Kernel run_tests PASS, run_k1_tests 16 / 16, run_k3_tests 13 / 13, run_ms_tests 40 / 40; re/tests
test_build_kernel (with the new negative case), test_emucheck, test_kernel_load, test_texmgr_emu,
test_cp_gwx_sceneaction_emu: 22 passed; kmsaa/cases.sh 36 / 36; kcompose/cases.sh 16 / 16; kread
`reverify.sh` (reads compared): K1 59 / 59 PASS (Action with ActionComposeOriginal followed), K2 432 / 432, K3
33 / 34 before the evidence.py fix of 13.4 and the 34th 100 / 100 after it, K4 cases.sh 86 / 86, K5 the two
call-tree sweeps (2 x 6,100 cases) and the sTexture ctor run equal, kbool/runs.sh 59 / 59. GetPixels' plain
40-case run (two hours, it tests nothing: section 10.5) was stopped. The byte-identical sh3.exe is unaffected (`build_sh3exe.py
--no-icon`: SHA-256 302e838e..., identical to the reference; no sh3.exe TU includes KernelImpl.h).

## 14. emucheck gap: arguments of deferred-cleanup cdecl calls (emufix, 2026-11-21)

### 14.1 The gap
emucheck counted a cdecl callee's stack arguments only from the caller's `add esp, n` / `pop ecx` RIGHT AFTER
the call. cl /O2 often defers that cleanup: one `add esp` for several calls, or none until the epilogue. Such
calls were then recorded with NO arguments, so their arguments were never compared, on either side. A call
through a register (`call ebp` holding a cached import pointer) got the same treatment. Package p4 found it in
Particles' FastParticleGenerator::BeforeRender: SetBlendFunction, ColorToVector and LoadVParameters were
recorded with `args []`, and p4emu.py carried a local fix. Kernel has 644 such call sites in our build. One is
sFloatController::ComputeValue -> GetDefBezierTangents(v, n, stride, i, in), whose five arguments are cleaned
up three instructions after the call. K1's plain runs of that function compared none of its arguments.

### 14.2 The fix (re/tools/emucheck.py `arg_count`, "call argument counts")
Every call is sized. The callee is identified by the address executed, so direct, import-thunk, IAT-indirect
and register-indirect calls are the same case. In this order:
1. A callee-pop count (`ret n`, SDK import pops, --pop, --com), or a callee-pop convention by name that pops 0.
2. For an import: the decorated name, then the VC7.1 CRT header prototypes for undecorated C names
   (memcpy 3, sqrt 2, sprintf 2+ ...), then this call's cleanup, then the cleanup at the image's other
   `call [IAT]` sites.
3. For an image function with a decorated name: the name. If the function is not exported, the count is
   capped by the stack slots it actually reads (a stack-depth scan of the callee). This is needed because
   LTCG passes the out-of-line ComposeTransform / RelativeTransform / TransformPoint / VectorRotate copies
   their arguments in eax / ecx / edx, and drops unused ones.
4. Cleanups are used only where there is no name, or where that scan stopped early. They over-count when
   one cleanup serves several calls. They also under-count: `call RandomRange; add esp, 4; fstp [esp]`
   reuses one slot for the next call. Package p6 hit this ("2 vs 1 arguments" in SH3Collisions
   DamageEffects::StartEffect) with the first version of the fix, which trusted the smallest count.

A call none of these can size is recorded as "args unknown". It is named in the summary line ("call args
sized: ... N UNKNOWN (...)"), in res['call_args'] and in the --record evidence line. It is no longer
silently recorded with no arguments.

Comparison rules:
- Both sides sized: the counts must be equal (else FAIL), and every argument is compared.
- One side sized: the other side's stack window above the return address is compared at that count.
- Both sides unknown: nothing is compared, and the run reports it.

EMUCHECK_ARGC=0 restores the old counting for comparison runs. emucheck_k4.py, the K4 / kmsaa fork, uses
the same arg_count.

Negative test (re/tests/test_emucheck.py `test_deferred_cleanup_args_differ`): a copy of our build whose
ComputeValue pushes stride 2 instead of 1 PASSes K1's run with EMUCHECK_ARGC=0 (the gap) and FAILs with the
fix ("GetDefBezierTangents arg 2: original 0x1, new 0x2"); the unchanged build PASSes. No-build unit tests
(class ArgCount) cover the name parser, the deferred cleanup, p6's partial cleanup, the LTCG cap, varargs,
the CRT prototypes and the opt-out.

Further emucheck fixes the same day, found by the review packages:
- p4: an import's convention and return type are now taken from the decorated name after `imp:DLL!`.
  Before, every import counted as an undecorated cdecl name. A float import's stub then left no st0, and a
  thiscall import's `this` was never compared. Kernel imports only system DLLs (undecorated names), so the
  Kernel evidence was not affected; plugin evidence was. The new `callee_kinds()` also gives st0 to CRT
  `double` functions such as atof. `--ret-of` / `--code` now match the DLL part in any case.
- p3: string literals translate by content (Translator.literal_to_new; EMUCHECK_LITERALS=0 turns it off).
  p3 also asked for the opt-in x87 value multiset (`--fpx`); p6 refined it so compare operands are keyed
  by value and each pair is unordered.
- p5: code pointers read from image data, such as vftable slots, compare by target identity
  (code_value_key).
- 2026-11-23 follow-ups:
  - `--fpx` maps a compare operand's untouched generated page on demand. It used to be recorded as
    'unreadable' on one side only (p6: PointInBox / GrowBox).
  - Literals right after binary data with a printable last byte are found at their 4-aligned occurrence
    (p3's SimData "EditorParams"; p5's SH3Controllers "Caustics" / "Pescarus", the same cause).
  - 1-character literals in their own NUL-padded 4-aligned slot translate too (p4b's EnvSim "N" / "E" /
    "S" / "W"). A lone printable byte inside binary data is still not taken for a literal.
  - `--pair-statics` no longer pairs an address inside a known symbol's extent, nor one claimed by
    several original addresses, nor binds a MATCH function by a name our map has more than once. p5's
    SH3Controllers 0x1001f290 (g_CausticsClass+0x1c) had been paired with g_AimCannonClass through
    the TU-local `_$E2` initialisers.
  - The how-to note now says reviews and disassembly helpers must name the original's constants by
    their bytes, not by a report's inferred `__real@` name.

### 14.3 Re-run of the Kernel FUNC-EQ evidence with the fixed tool
The re-run used one tool version for all runs, with every fix above. Build: a fresh `build_dll.py kernel`
(check PASS). Memory reads were compared. Results:
- kcompose/cases.sh: 16 / 16 PASS.
- kmsaa/cases.sh: 35 / 35 PASS.
- kread/reverify.sh: K1 59 / 59; K2 430 layouts, 0 failed, plus the sLight ctor run PASS; K3 evidence.py
  34 / 34; K4 cases.sh 86 / 86; K5 both test_texmgr_emu sweeps and the sTexture ctor run equal; kbool/runs.sh
  59 / 59. GetPixels' plain 40-case run was stopped again (section 13.5). It is reverify's only failing block.

The new counting now compares about 875,000 call arguments in these runs that the old tool did not (calls
sized by name; K1's ComputeValue -> GetDefBezierTangents among them). **No new difference was found in
Kernel; no source change.**

Calls still reported as args unknown fall into three groups:
- indirect calls into generated memory (unmodelled vtables);
- calls into image data reached through generated pointers (harness artefacts of the K4 layouts);
- LTCG register-argument callees whose scan stopped early (InitRenderStates, DrawBatch,
  SetPointSpriteStates). K4 compares their register arguments with `--callregs`.

`--fpx` measured on the same evidence (EMUCHECK_FPX=1) gives no false positives in kcompose 16 / 16 or K2.
It does give false positives in K1 (10004950, 10005310 and 10005ab0, including its kbool --zeromask runs)
and in 4 of the 34 K3 runs (1000eba0, 1000f7d0 x2, 10010020). Every one of those differences is "fp
multiset" only, in functions proven equal otherwise. They come from:
- a spill or duplicate store on one side (ours stores one value with both `fst` and `fstp`);
- x87 code run by a harness's own follow mechanism (k1emu --follow-new, k3emu --follow), which the --fpx
  hooks do not see while the other side has the code inline.

So `--fpx` stays opt-in: a package that uses it classifies its store differences. The K4 / kmsaa fork
(emucheck_k4.py) has no --fpx.
