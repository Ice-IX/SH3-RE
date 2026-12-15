# Kernel.dll: plan for the whole-file rebuild

`Kernel.dll` is 458,752 bytes with 637 exports. It is the engine core: sh3.exe imports 229 of its
symbols, and `Kernel/Kernel.h` is verified against them by `check_imports.py`. The GWX copy and the
Steam copy (`vanilla/steam/Kernel.dll`) are identical. The Ghidra export is in `re/analysis/Kernel`
(1,204 functions).

## What the file is made of

Rich header (prod/build × count, decoded):

| comp id | count | meaning |
|---|---|---|
| 100/3077 (0x64, Utc1310_LTCG_CPP) | 12 | **the game's own C++ TUs, compiled with /GL**: the link ran **/LTCG** |
| 96/3077 (Utc1310_CPP) | 3 | non-LTCG C++ objects (cServer/cAnswer network code at 0x10046d60? CRT C++ objects) |
| 95/3077, 15/3077, 93/3077 | 8, 6, 2 | VC7.1 CRT startup (C, masm), import libraries |
| 29/9178 (VC6-era C++), 28/9178, 18/8444 (masm 6.14), 25/9210 | 109, 1, 6, 3 | **statically linked third-party code built with an older toolchain**: D3DX9 (strings "DisableD3DXPSGP", effect-compiler preprocessor), the IJG **libjpeg 6b** ("Copyright (C) 1998, Thomas G. Lane"), **zlib 1.1.4** inflate |
| 95/2067, 105/2067, 93/2067, 95/2179, 93/2179 | 9, 4, 2, 1, 8 | other prebuilt C objects and import libraries (OLDNAMES-style aliases, DirectX import libs) |
| 1/0 | 117 | imports |

`.text` layout (from the export):
* **0x10001000–0x1001c3b4: the game code**, emitted by LTCG code generation. It has 12 TUs; five
  have `__FILE__` strings: `.\Load.cpp`, `.\Object.cpp`, `.\OTLENG_dx.CPP`, `.\TEXMGR_dx.CPP`,
  `.\tga.cpp`. The functions are 16-byte aligned. The classes are sCamera, sObject, sGeometry,
  the controllers, sMaterial, sTextureManager, the shaders, sSector, the math helpers, and so on.
* 0x1001c3b4: the `Direct3DCreate9` import thunk.
* **0x1001c3ba–0x100469a0: third-party static libraries** (~170 KB, not 16-byte aligned, VC6-era
  code): D3DX9, libjpeg 6b, zlib inflate.
* 0x10046d60–0x100473e0: `cServer`/`cAnswer`, the WSOCK32 network code (a non-LTCG object or lib).
* 0x100473e8–: the VC7.1 CRT (`__onexit`, `_DllMain@12`, `__security_init_cookie`, thunks).

## Consequences for the recipe

1. **LTCG.** The game objects are /GL intermediate language, and the linker generates the code.
   * Function order, cross-TU inlining, and LTCG's custom calling conventions for static
     functions are decided at link time.
   * `sh3match` (which compiles one TU to an object) cannot verify these functions directly,
     because a /GL object has no machine code.
   * Function-level matching needs either:
     * (a) compiling without /GL. That is accurate for most functions but not for those that
       LTCG inlined across TUs or gave a custom convention.
     * (b) an LTCG matcher: link the TUs with `/LTCG` into a test DLL and compare the generated
       functions with the original by symbol (map file). (b) is the real check; (a) is the fast
       inner loop.
   * The final relink compiles every game TU with `/GL` and links with `/LTCG`.
   * cl-emission-order.md does not apply here. LTCG has its own ordering, to be modelled the same
     way as the other models, from experiments.
2. **Third-party code is not ours to rebuild from source with this toolchain.**
   * libjpeg 6b and zlib 1.1.4 sources are public, but they were compiled with a VC6-era compiler
     (29/9178) that is not installed.
   * D3DX9 is a Microsoft static library from the DirectX SDK of the time.
   * They enter the relink as **blob pieces** (`relink.Blob`, as in `layouts/sh3exe.py`), unless the
     exact SDK `d3dx9.lib` and a VC6 compiler become available. In that case they enter as
     libraries and their objects as compiled C.
   * The Rich header then needs the POST override used for sh3.exe.
3. **cServer/cAnswer and the CRT** follow the MissionEngine recipe.

## Work plan

1. **TU boundaries.** LTCG reorders functions, so address ranges do not give TU boundaries
   directly. Use instead:
   * `__FILE__` users: EngAlloc/`new` sites with their line numbers;
   * .rdata/.data ownership: strings, vftables, constants grouped per object;
   * exported class groupings.
2. **Function-level matching** (step 1a), in parallel per class family:
   * scene graph: sObject, sGeometry, sSector, sCamera;
   * controllers;
   * materials, textures and shaders (TEXMGR_dx, tga);
   * the engine loop and D3D (OTLENG_dx);
   * loading (Load);
   * runtime classes (Object.cpp: sRuntimeClass, sRuntimeInstance, sAutoList, sRefTarget);
   * math helpers.
3. **An LTCG matcher tool and an LTCG order model.**
4. **The whole-file layout:** the LTCG objects, blob pieces for the third-party range, cServer, the
   CRT, the import libraries for d3d9, KERNEL32, USER32, GDI32, ADVAPI32, MSVCR71 and WSOCK32, and
   POST.
5. **Kernel.h.** It stays the public header, verified by check_imports. Implementation-only
   layouts go in private headers next to the sources.

## TU boundaries (2026-10-28; see ltcg.md for why these hold)

LTCG keeps each object contiguous and in link order. A TU's own code starts with the `??_E` of
the classes whose vftables only it emits. The per-object .rdata blocks and the order of the
dynamic initializers (0x10047930-) give the same sequence. Status of the source in
`silenthunter3/src/Kernel/` is in the last column.

| # | TU | .text | evidence | source |
|---|---|---|---|---|
| 1 | first object (name unknown; stand-in `Kernel.cpp`) | 0x10001000-0x10005cbf | EngFree, operator delete[] (custom conv., esi), every header inline of the classes it saw 0x100010b0-0x10004580 (class by class; no lights, sInput or cAnswer members: it did not see those classes), then the key controllers 0x10004590-0x10005cbf | 161/180 (allocator, runtime-class, Transform3D, sObject/sSector/sSectorAlignedBox/sVertexProgram/sPixelShader header inlines, controller inlines, controllers) |
| 2 | sInput (unknown; stand-in `UserInput.cpp`) | 0x10005cd0-0x10005e3f | Init, IsMouseEnabled, SetMouseSenzitivity, then the implicit ctor/copy/operator=. Its own object: Init needs the class definition, which the first object never saw | 6/6 |
| 3 | lights (unknown; stand-in `Lights.cpp`) | 0x10005e40-0x1000705f | sLight + 4 lights inline group (sConicLight derives from sSphericalLight), ctors, Affect, light-state table `LightTable` (ctor 0x100069c0) and device code (0x10006a80-0x10006fdf), SetLightingParameters; initializer 0x10047930 | 35/42 (see "D3D TUs") |
| 4 | `Load.cpp` | 0x10007060-0x1000a29f | cServer/cAnswer/cEngAnswer inline group, ??_E cAnswer 0x10007150, cEngAnswer (`.\Load.cpp` lines 0x93, 0x14c), sObject::Load, sGeometry::Load; sBind's ??_E 0x10007440 lands here (Bind inlined); .rdata 0x10056114-; initializer `cEngAnswer::stdmat` | 18/23 (all functions written; see "TUs 1-4") |
| 5 | math (unknown; stand-in `Math.cpp`) | 0x1000a250-0x1000c5af | VectorRotate (0x1000a250, non-exported, LTCG register convention; called by sCamera::Pick), Transform3D, matrix/vector/quaternion helpers, Random*, sine table + fastsin/cos, sBiCubicEvaluator; initializer 0x10047970 (`InitSinTable`) | 40/47 (see "Math.cpp status") |
| 6 | `Object.cpp` | 0x1000c5b0-0x10010a6f | EngAlloc (= new / new[]), ??_E sMaterial/sGeometry/sObject/sPointSpriteGeometry, GlobalFind, sGeometry, sObject, sSector(AlignedBox), sMaterial, VP/PS ctors, sCamera scene members, sPointSpriteGeometry ctors; `.\Object.cpp` line 214 in sGeometry::RayIntersect; .rdata 0x10056190-0x1005628f; initializer `sCamera::font` | 48/66 (see "Object.cpp status") |
| 7 | `OTLENG_dx.CPP` (one object) | 0x10010a70-0x1001810f | BufferSwap, Init3DEngine.., the primitive batcher, ActivateMaterial, sCamera rendering/state, AddFace 0x100159a0, OptimizeIndices, CreateDrawList (/GS), sVertexProgram::Load (`.\OTLENG_dx.CPP` line 1704), pixel shaders, occlusion queries, point-sprite draw lists, sMaterial statics, InitRenderStates 0x100177f0-0x10018103 (the last function; 0x10017e10 is inside it); .rdata 0x10056290-0x1005681b; initializer 0x100479b0 (`LineMaterial`). One object: the strings of both halves are interleaved in one .rdata block | 49/91 |
| 8 | runtime classes (unknown; `Runtime.cpp`) | 0x10018110-0x100194ef | ??_E sRuntimeInstance/sRefTarget/sController, sAutoList .. sAssocTable; .rdata 0x1005681c-0x100568c7; initializers 0x100479e0 (bind hash), 0x10047a30 (GlobalRepository) | 39/41 (Find@sHashTable: matcher inference artifact, 100% bytes) |
| 9 | `TEXMGR_dx.CPP` | 0x100194f0-0x1001bd5f | sTexture inlines (GetClassID 0x1b, IsKindOf), gliGenericImage::~, sTexture, sTextureManager, GetScreenPixels, the D3D surface helpers 0x1001b6f0/0x1001bb40/0x1001bc20 (GrabScreen, the last function); `.\TEXMGR_dx.CPP` lines 190/200/208 (Load 0x10019910) and 727/742 (0x1001b4c0); .rdata 0x100568c8-; initializer `Tex` | 12/25 |
| 10 | `tga.cpp` | 0x1001bd60-0x1001c3b3 | std_read 0x1001bd60 (a function-pointer target, not in the Ghidra list), rle_read 0x1001bd90, gliReadTGA 0x1001bf50 (`.\tga.cpp` line 154) | 1/3 |
| 11-12 | ? | - | not inside range 7 (one object, see above); objects whose code was all inlined / dropped by /OPT:REF, or data-only objects | - |

Notes:
* The original "Object.cpp" is the scene-graph TU, not the runtime-class layer. The only
  `.\Object.cpp` string user is sGeometry::RayIntersect, and the string shares an .rdata block
  with the sMaterial/sGeometry/sObject vftables.
* The D3D TUs (7, 9, 10 and the lights device code) compile against the DirectX 9.0a SDK headers
  (`E:\tools\dxsdk_2003\Include`, build.json `includes`), see "D3D TUs".

## Math.cpp status (2026-10-28)

`ltcgmatch Kernel.cpp Runtime.cpp Object.cpp Math.cpp --report-only Math.cpp`: **40/47 MATCH**.

* TU start corrected to **0x1000a250**: the function there is `VectorRotate(r, m, v)` (r = m*v),
  a global non-exported function of this TU. Object.cpp's sCamera::Pick calls it with an LTCG
  register convention (v eax, m ecx, r edx); Transform3D::Inverse inlines it. The Load.cpp
  object therefore ends at 0x1000a24f.
* Data of the TU: `.data` 0x100680e0 `axisOrder[6][3]`, 0x10068128 `axisPair[4]` (PointInside*),
  0x10069380 `nextCorner[4]`, 0x10069390 `nextAxis[4]`, 0x100693a0 `matAxis[6]`, 0x100693b8
  `rotIdx[3][4]`; `.bss` 0x10077514 `seed`, 0x1006bdb0 `sintab[513]`, 0x100777e0 the initializer's
  `sintabInit`. The names are invented and the .data order is not yet checked.
* sBiCubicEvaluator's members are private to Math.cpp (`sBiCubicData`, 0x3C bytes: c[9], t[3], s[3]).
  Kernel.h still declares the struct without fields, because no client instantiates it.
* Kernel.h (DLL view only): `Transform3D::_pad_0x31` exists only in the client view now. A `char`
  padding array makes every local Transform3D a /GS buffer, and Rotate has no cookie.
  header_guard reported no regressions.
* Remaining DIFFs:
  * SetRotation: 90%. x87 register choice in 3 products.
  * PointInsideTriangleQuad: 71%. The original reloads `ax[1]` at every edge test.
  * PointInsideExtendedTriangleQuad: 25%.
  * GetBezierCoefs: 39%. The original copies t0/p0 with integer moves first.
  * sBiCubicEvaluator::SetTriangle, EvalY and ComputeMeshNormals: 8-22%. Their structure is
    written but the register and stack allocation is far off.
* LTCG/x87 findings (also in Math.cpp's header):
  * An inline helper with reference parameters changes the evaluation order and suppresses
    store-to-load forwarding. Examples: VectorRotate in Inverse, Line2D in SetTriangle,
    SinLookup in fastsin/fastcos, a DotProduct-like order in Reflect.
  * Operand order inside a sum or product in the source is canonicalised. Explicit parentheses
    are not (SetRotation).
  * The declaration order of locals decides register assignment (GetMatrix).
  * Assigning a result back to a dead parameter reuses its stack slot (fastsin).
  * LTCG keeps a caller-saved register live across a call into the same image when it knows the
    callee does not touch it (GetMatrix keeps edx across Normalize).
  * LTCG inlined the exported VectorialProduct into ComputeFaceNormal, which the original does
    not do. `__declspec(noinline)` on VectorialProduct reproduces the original, because no
    caller in the image inlines it.
  * `#pragma inline_depth()` with no argument disables later inlining in the TU under 13.10.
    Restore the depth with an explicit value; Kernel.h now uses 8.

## Object.cpp status (2026-10-28)

Full 7-TU run: **48/66 MATCH** (2026-10-28, third pass: CreateStrips/ConnectFaces written).
Private declarations are in `KernelImpl_Object.h`.

* **Matching:**
  * EngAlloc, GlobalFind, and the `??_E` of sGeometry, sObject and sPointSpriteGeometry.
  * sGeometry default ctor and ReplaceMaterial.
  * sObject: both ctors, the dtor, Render/AfterRender, Add/RemoveChild, ComputeCurrentSector,
    ChangeParent, UpdateMatrix, SweepSubObjects, HierarchySweep, HFindByID.
  * sSector::AddVisibleSectorID and sSectorAlignedBox::InSector.
  * sMaterial: copy ctor, dtor, SetColor, Update, SetTexEnvFunction.
  * sVertexProgram/sPixelShader ctors and dtors.
  * sCamera: ctor, ViewportTo3D, UpdateLights, SetWorld, ComputeCurrentSector, Move/LineTo2D/3D,
    Message, Projection, Render, RenderTransparentFaces.
  * sPointSpriteGeometry: both ctors and the dtor.
* **Close:**
  * sObject::RayIntersect 98%: the `(flags>>2)&1` argument.
  * RecCloneSubHierarchy 95%: term order in the inlined ChangeParent.
  * sGeometry copy ctor 90%.
  * sSectorAlignedBox ctor 84%: vptr store scheduling.
* **EngFree inlining per call site:** ~sGeometry, ~sSector, the sBind callback 0x1000eff0 and
  sMaterial `??_E` all depend on it. The original inlines EngFree at `delete` sites and calls it
  out of line at explicit EngFree() calls and on the `??_E` scalar path.
* **Other DIFFs:**
  * sObject::Action: our build inlines ComposeTransform.
  * Not converged: ComputeBoundingBox 43%, ComputeNormals 13% (inlines Normalize),
    sGeometry::RayIntersect 10%, sMaterial ctor 15%, Pick 59%, SortObject 16%.
* **CreateStrips (0x1000dac0) written, DIFF 17% (instruction ratio 0.28).** Output format:
  `[nruns] { [material] [ushort nstrips] { [ntris] { [ushort face] [edge] } } }`; two-triangle
  strips are parked at the end of the work buffer and flushed after the run. Control flow and
  block order follow the original; what differs is register allocation from the prologue on
  (the original caches `_msize` in ebx, ours `malloc` in esi: the same open item as
  CreateKeys), and LTCG inlines EngFree only at the first of its three `delete`s (the
  original inlines all three; at the last one it even drops the null test). cl 13.10 fully
  unrolls the 3-iteration vertex-table loop, as the original shows.
* **ConnectFaces (0x1000d900) annotated, DIFF 23%.** Global linkage (not `static`), so the
  relink can /ORDER it (a static lands in the unordered tail). The original passes `g` in eax
  (LTCG convention, 4 stack args). Ours keeps all five on the stack: a standalone LTCG
  experiment shows the register parameter disappears as soon as the body has one more
  conditional than the bare edge search (any float test, even `if (a == 7) return;`). The
  body is otherwise the original's with renamed registers. Not solved.
* **Written (second pass):**
  * sCamera::SetParameters is at 11%. The structure is right, but the x87 scheduling and the
    frame size differ. It inlines the math TU's VectorialProduct and Normalize. They are
    written as local static inline copies, because Math.cpp keeps VectorialProduct
    `noinline`.
  * sCamera::WriteText is at 32%. Its font tables are OTLENG data: `FontBits` at 0x10068178
    (180 dwords) and `FontX` at 0x10068448 (95 bytes), after sMaterial::PSMode and the
    "3D-GDS Engine" banner. They are declared extern in KernelImpl_Object.h.
  * Neither function needs the SDK. Their sTexture construction can match only once
    TEXMGR_dx gives the sTexture ctor (0x10019610) its LTCG convention (eax = 0 before the
    call).
* **`__LINE__` fixed:** RayIntersect's `new` is on line 214. Keep it there. How:
  * the file head (the notes and the four `??_E` annotations) moved to the end of the file;
  * the blank lines before RayIntersect were dropped;
  * simple statements were joined, without reordering. The match counts did not change.
* **Close DIFFs, second pass:**
  * sObject::RayIntersect, 98%: the original shifts the zero-extended flags in 32 bits
    (`shr eax,2`), where we get `shr al,2`. Casts did not change it.
  * sGeometry copy ctor, 90%: only the controller Assign loop differs. The original does not
    hoist the common `push 0`/`lea` before the branches.
  * RecCloneSubHierarchy and the sSectorAlignedBox ctor are unchanged (see above).
* **Header order:** the original header defines the classes in this order: sTexture,
  sTextureManager, sMaterial, sGeometry, sObject, sVisSector, sSector, sSectorAlignedBox,
  sVertexProgram, sPixelShader, sCamera, sOcclusionQuery, sPointSpriteGeometry, then the
  controllers. Evidence: the header-inline order at 0x10001f50-0x100044d0 and the order of
  Object.cpp's `??_E`.
* **Object `.data`:** starts at 0x10068138 with `sGeometry::fDefMinRenderDim = 4.0f`, then an
  int[4] table, then `sObject::sFrame = 1`.
* **Provisional:**
  * Some statics are defined in Object.cpp for now: sCamera::Frame*, sObject::rtp and the
    counter at 0x100771cc.
  * These header-inline helpers belong in Kernel.h's DLL view so that the first object emits
    them: ComposeTransform 0x10001180, RelativeTransform 0x100011f0, VectorMulAdd 0x1000c5e0,
    VectorCopy, and the sSector ctor 0x10002640.
* **LTCG findings:**
  * Statics referenced by /GL code must be defined in a /GL object of the link. As stubs, the
    order of stores to them changed.
  * IPRA: sObject::RayIntersect keeps edx live across VectorInverseRotate.
  * Nested inlining: ComposeTransform is out of line in normal callers but inlined inside the
    copy of ChangeParent that is inlined into RecCloneSubHierarchy.
  * Float term order can change in an LTCG-inlined copy even when every standalone variant
    gives the original's order.

## The third-party range is D3DX9 (static d3dx9.lib)

Only four functions in 0x1001c3ba–0x100469a0 are called from game code. Their arities and
callers identify them as D3DX9 entry points:

| address | callers | identified as |
|---|---|---|
| 0x10020400 | vertex/pixel shader code (0x10016cbc, 0x1001702a) | `D3DXAssembleShader` (7 params) |
| 0x1002053b | tga/texture code (0x1001b6aa, 0x1001bbbb) | `D3DXLoadSurfaceFromMemory` (10 params) |
| 0x1002098a | TEXMGR (0x1001a463) | `D3DXFilterTexture` (4 params) |
| 0x1001d320 | 0x1001296c, 0x10012c1e (and internal) | a D3DX helper, not yet named |

The libjpeg 6b and zlib 1.1.4 code is D3DX9's own (its texture file loaders). The whole range
is therefore one static library: the **d3dx9.lib of a DirectX 9.0c SDK released before
2005-02-10** (Kernel.dll's link date). That is the December 2004 SDK or an earlier 9.0c SDK,
before d3dx moved to the d3dx9_NN.dll versions.

With that SDK installed:
* OTLENG_dx/TEXMGR_dx get their headers.
* The relink can link the real d3dx9.lib instead of blob pieces, and the third-party range
  should then come out byte-identical by itself.

Without it, the range enters the relink as blob pieces carrying its relocations. Its .rdata and
.data come from pages 0x10048000–0x10056000 and 0x1005f000–0x1006b000, interleaved with the IAT
and the CRT.

## TUs 1-4: first object, sInput, lights, Load (status 2026-10-28)

Run: `python re/tools/ltcgmatch.py Kernel.cpp UserInput.cpp Lights.cpp Load.cpp Runtime.cpp
Object.cpp Math.cpp` from `src/Kernel` (Kernel.cpp first). Counts (second pass, 2026-10-28):
Kernel.cpp 139/158, UserInput.cpp 6/6, Lights.cpp 33/36, Load.cpp 18/23, Runtime.cpp 35/38,
Object.cpp 48/65, Math.cpp 40/47. Third pass (2026-10-28): Kernel.cpp **161/180**, UserInput 6/6,
Lights 35/42 (another agent's D3D work in progress), Load 18/23, Runtime **39/41**, Object 48/66,
Math 40/47.

* **First-object header group, sSector to sPixelShader (third pass).** Kernel.h's DLL view now
  gives sSector (ctor, GetClassID, IsKindOf, InSector), sSectorAlignedBox (GetClassID,
  IsKindOf; implicit dtor), sVertexProgram and sPixelShader (GetClassID, IsKindOf) in-class
  bodies and drops their user-declared copy ctors: the originals at 0x100026c0, 0x100027f0,
  0x10002970, 0x10002b00 are the *implicit* `X(X &)` (non-const, because sObject/sRefTarget
  have non-const copy ctors), so the first object emits the vftables and `??_E` as the
  original did. Before, Object.cpp emitted those five `??_E` (0x3d0 bytes displaced from the
  first object into Object's range) and UserInput's EnableMouse could not ICF-fold into
  InSector. 22 new annotations, all MATCH. Layout details for the implicit copies:
  sSectorAlignedBox's bounds are one `float box[2][3]` (copied as one block), sPixelShader's
  +0x28..+0x34 are four members (copied one by one), the `_pad_0x3a` arrays are implicit
  padding (DLL view only). `~sSector` is `__declspec(noinline)`: the original never inlines
  it (`??_E` sSector, the implicit `~sSectorAlignedBox` = `jmp ~sSector`). header_guard: no
  regressions; kernel compiled residue 437,560 -> 332,362-355,342.
* Still carved in the first object's range: sTexture::SetData, sTextureManager, the sMaterial,
  sGeometry, sObject Clone/GetClassID/IsKindOf group, sVisSector's ctor, sCamera's group
  (dtor 0x10002cc0, copy ctor 0x10002d70 with a long memberwise copy, GetColorMask) and
  sOcclusionQuery's. sCamera's `??_E` is therefore still emitted by Object.cpp (0x80 bytes).

* **Which header each object saw.** The first object's header group has no member of the lights,
  sInput, cAnswer/cEngAnswer/cServer: every dllexport class a TU sees gets its implicit members
  generated there (a TU that sees sLight emits `??4sLight` in its header group). Kernel.h's DLL
  view therefore hides those sections from the first object (`KERNEL_NO_LIGHTS`,
  `KERNEL_NO_INPUT`, `KERNEL_NO_ANSWER`, defined by the TUs before including the header), so
  that their inlines are emitted (and matched) in UserInput.cpp, Lights.cpp and Load.cpp.
* **sInput is its own object** (TU 2), see the table.
* **operator delete.** `inline operator delete` under `#pragma inline_depth(0)` plus a declaration
  of `operator delete[]` in Kernel.h fixed all 8 `??_E` of the first object (ltcg.md).
* **operator= solved:** Kernel.h's DLL view gives sController a user-declared
  `__declspec(noinline)` memberwise `operator=`, with the same body and decorated name as the
  implicit one. The five derived implicit `operator=` now call it out of line and match
  (ltcg.md).
* **Not matching yet (first object):** sTransform3DController's list ctor (store order),
  CreateKeys (register choice for the cached `_msize`/`malloc` import), and the Load,
  ComputeValue and Action members listed in the report (`re/progress/kernel/.../Kernel.ltcg.json`).
* **Lights:**
  * sObject::GetClassID/IsKindOf are now DLL-view header inlines (0x100024e0/0x100024f0,
    annotated in Kernel.cpp). The five light IsKindOf now match.
  * The shared helpers (TransformPoint, VectorCopy, ComposeTransform, RelativeTransform) and
    sLightSlot/LightSlots moved to KernelImpl.h. Kernel.cpp and Lights.cpp no longer include
    KernelImpl_Object.h.
  * The out-of-line copies of those helpers are now emitted after the Kernel.h inlines, not at
    0x10001120. Only their placement changes.
  * The device code 0x10006a80-0x10006fdf and SetLightingParameters are written (see "D3D TUs").
* **Load.cpp (second pass, 18/23):** every function is written.
  * The two `.\Load.cpp` EngAlloc calls (Answer chunk 0/2 and chunk 8) are on lines 147 and 332
    (0x93/0x14c), verified in the scratch link. The notes and the header-inline annotations
    sit at the end of the file to keep those lines in place.
  * **Matching:**
    * the header group, including cEngAnswer's copy ctor and operator=;
    * the nested `cEngAnswer::sCloneRequest` ctor 0x100071c0 (LTCG convention);
    * the shared `??_E` 0x10007440;
    * the two Bind callbacks 0x100074b0/0x100074d0;
    * ctor, SetWorld, CheckVersion, Merge;
    * DeleteObjects 0x10007840 (static, list in esi).
  * **DIFF:**
    * CreateTexture, 72%: our LTCG inlines the explicit EngFree, and the sTexture ctor lacks
      its LTCG convention.
    * Answer, 42%. Its cases follow the original order (0, 1, 4, 12, 2, 13, 3, 8, 11, 10, 6/7),
      and cmd/sub/size are reused as locals, as in the original. ResetLightSlots and the
      sTexture ctor need their LTCG conventions before it can match.
    * CreateClones, 68%: the original inlines the first FindByID+Sweep.
    * sObject::Load 25%, sGeometry::Load 18%.
* **cEngAnswer layout (Kernel.h DLL view only):**

  | offset | field | note |
  |---|---|---|
  | +0x201C | `clones` | |
  | +0x2020 | `char path[0x200]` | |
  | +0x2220 | `unsigned int tex[4]` | time, format, ID. An array: the implicit operator= copies it element by element, the copy ctor as a block |
  | +0x2230 | `sTexture **pendingTex` | |
  | +0x2234 | `fromFile` | implicit padding after it |
  | +0x2238 | `merging` | |
  | +0x223C | `world` | |
  | +0x2240 | `root` | |

  * cAnswer's +0x2010/+0x2014 are `data`/`dataSize`.
  * The ctor's `inc [0x10077750]` is `stdmat.refcount++` (stdmat is at 0x10077738).
  * sTexture got a DLL-view ctor declaration; its argument types are guessed from AddTexture.
    When TEXMGR_dx defines the ctor, the class-level dllexport will export it, and the
    original does not export it.

## D3D TUs: OTLENG_dx, TEXMGR_dx, tga, the lights device code (status 2026-10-28)

Run (from `src/Kernel`): `python re/tools/ltcgmatch.py Kernel.cpp UserInput.cpp Lights.cpp Load.cpp
Runtime.cpp Object.cpp Math.cpp OTLENG_dx.CPP TEXMGR_dx.CPP tga.cpp`. Counts of that run: Kernel.cpp
161/180, UserInput 6/6, Lights 35/42, Load 18/23, Runtime 39/41, Object 46/66, Math 40/47,
**OTLENG_dx 49/91, TEXMGR_dx 12/25, tga 1/3**. Adding the three TUs changed no count of the others.

* **Headers.** build.json `includes` = the DirectX 9.0a SDK `Include\` (`E:\tools\dxsdk_2003`,
  read-only), whose d3dx9.lib is the one Kernel.dll links. `D3D_SDK_VERSION` there is 31, the value
  Init3DEngine/SetAntiAliasing pass (the December 2004 9.0c headers say 32; that was the only
  difference that showed: D3DCAPS9, D3DPRESENT_PARAMETERS, D3DSURFACE_DESC, the D3DFMT values and
  the D3DX prototypes used are the same in 9.0a, 9.0b and 9.0c). InitRenderStates relies on the
  SDK's inline `D3DXMatrixIdentity` (its chained stores give the original store order). The d3d9 /
  d3dx9 API is called through the SDK declarations: D3DXMatrixMultiply 0x1001d320,
  D3DXAssembleShader 0x10020400, D3DXLoadSurfaceFromMemory 0x1002053b, D3DXFilterTexture 0x1002098a.
* **Shared declarations** are in `KernelImpl_D3D.h` (device/caps/present parameters, the draw-list
  classes sDrawList/sDrawBatch, TEXMGR's format tables and sTexData, Log2, FindDepthFormat,
  InitRenderStates). KernelImpl_Object.h / KernelImpl_Load.h keep d3d9.h out of Object.cpp and
  Load.cpp: `pD3DDevice`/`pD3D` are declared with forward `struct IDirect3D*` types (same decorated
  names as OTLENG's definitions), and ScreenWidth/ScreenHeight, D3DAdapterFormat and
  D3DCompressedFormat are macros on `PresentParams` (BackBufferWidth/Height,
  AutoDepthStencilFormat) and `DesktopMode.Format`. Their counts did not change.
* **OTLENG_dx.CPP is one object.** Its strings and constants form one .rdata block in which the
  strings of the first half (Init3DEngine, GetEngineCaps, Close3DEngine) follow those of the second
  (sVertexProgram::Load, CreateDrawList): with two objects the first half's block would come
  first. `.\OTLENG_dx.CPP` is on line 1704 (sVertexProgram::Load's EngAlloc); the source reaches it
  through a `#line 1687` layout directive. 0x10017e10 is not a function (inside InitRenderStates).
* **OTLENG_dx.CPP status.**
  * MATCH: BufferSwap, SetViewport/GetViewport, SetSwapInterval/Target/Source, the batcher
    (BeginPrimitives 0x10011b30, FlushPrimitives), SetColorMask, EnableCulling, ICF'd
    SetClipPlane/AcceptConnexion, EnableDepthWrite, AutoNormalizeNormals,
    SetGlobalTransparencyFactor, SetZRange, both ClearViewport, EnableRangeFog, EndDrawPrimitive,
    EnableDepthTest, SetDepthBufferFunction, SetBlendFunction/Equation/ConstantColor,
    SetRenderMode, EnableStencil, SetLineStyle, EndLines, MoveTo2D; AddFace, SetDrawListRange,
    sVertexProgram (Load, Unload, Enable, Disable, LoadVParameters), sPixelShader (Load, Unload,
    LoadVParameters), sOcclusionQuery (Poll, StartCounter, Delete, Create), sMaterial's
    SetBumpEnvParams/SetMaxMipMapLevel/MapTexCoord.
  * 100% bytes, reloc errors only (statics the scratch map does not name): Close3DEngine,
    BeginLines, ReleaseRenderTarget; LineTo3D 99%.
  * Scheduling ties (store of the cached state before/after the vtable load): EnableSpecular,
    SetStencilMask; SetStencilFunc/SetStencilOp/SetAlphaFunc 80-89%.
  * STUB (structure not written): SetStageState 0x10011710 (64-bit TSS bit-field walk over
    0x100694d0/0x10069494 with `__aullshr`), SetPointSpriteStates 0x100123e0 (function-local static
    sPointSpriteGeometry 0x10077bd8), EnableTexGen 0x100125d0, LowRender 0x10012c90 (calls the
    lights' ActivateLight), the immediate face drawer 0x10013640, RenderStripList 0x100139d0,
    DrawBitmap (vertex order), SetRenderTarget.
  * Written, far: Init3DEngine 50%, ActivateMaterial 35%, LoadModelViewMatrix 18% (the texgen
    loop builds a second matrix inline), DrawPrimitive, LineTo2D, SetActive, SetFog, GetEngineCaps,
    ResetDevice, PresentFrame, CreateDrawList 26% (register/stack-slot choice), OptimizeIndices
    (the original passes nVerts in eax; no declaration form reproduces it), UpdateDrawList,
    point-sprite draw lists, InitRenderStates 50%.
  * Log2 0x10010ac0 stores back into its parameter (`*(float *)&n = (float)n; ...`); our LTCG
    inlines it everywhere, the original keeps an out-of-line copy for TEXMGR.
* **TEXMGR_dx.CPP / tga.cpp status.** MATCH: gliGenericImage dtor and operator=, sTexture ??_E,
  Release, UpdateMipMap, sTextureManager GetTexture/Init/MakeActive/InitEval/Eval, GetScreenPixels,
  GrabScreen; tga std_read. Close: GetPixels 97% (load scheduling), ValidDim 68% (Log2 form).
  Far: the sTexture ctor 47% (the original has `this` in ecx and TexType in eax; ours gets `this`
  in esi), Load 0x10019910 12%, AddTexture, the static upload/scale helpers (their LTCG register
  conventions differ), ChooseFormat 63% (our LTCG inlines FirstSupported 0x1001afc0 at all 19
  sites, the original at the 10 short lists), ReadSurface/WriteSurface, rle_read, gliReadTGA.
  * The TEXMGR .data statics 0x100686b0-0x100686c0 and the .rdata tables 0x10056488-0x1005677b,
    TexFormats 0x10056780 sit where OTLENG's data would be by object order; they are defined in
    TEXMGR_dx.CPP for now.
* **Lights device code.** MATCH: LightTable's ctor 0x100069c0 (slot ctors unrolled; LTCG: this in
  eax), SetLightingParameters. ResetLightSlots 41% (the original keeps `i < 8` as a compare on a
  copy of i, and pops its argument; ours strength-reduces to the Lights pointer). UpdateLightColor
  0x10006a80 (esi), TouchLight 0x10006c30 (ebx), ActivateLight 0x10006c80 (ecx, al) are written
  but only appear when LowRender calls them (it is a STUB that passes constants, so they fold
  away). 0x10006a50 is the compiler's `vector constructor iterator` (d3dx9 calls it too).
  sLight::lParam is `LightParam lParam[4]` in the DLL view (same decorated name).
* **Load.cpp.** CreateTexture/Answer use the 11-argument sTexture ctor (TexType 0, depth 1 as the
  original pushes). `__declspec(noinline)` on sTextureManager::GetTexture keeps it a call in
  CreateTexture, as in the original (our LTCG inlined it). CreateTexture 71%: EngFree inlining
  and the ctor convention; Answer 42%, CreateClones 68%, sObject::Load 26%, sGeometry::Load 18%
  unchanged.
* **Kernel.h (DLL view only):** sLight::lParam[4]; sTexture is no longer a class-level dllexport
  in the DLL view (KERNEL_API on the exported members only), so its ctor and Load can get LTCG
  conventions, with named fields, the 11-argument ctor (the 10-argument declaration stays,
  undefined, for Object.cpp's WriteText, which must move to the 11-argument form: type 0,
  depth 1), an inline virtual dtor, GetClassID/IsKindOf inlines and `bool Load()`;
  sTextureManager fields voidTex/active[4] and an inline SetActive; gliGenericImage's fields under
  `KERNEL_GLI_IMAGE` (TEXMGR, tga). header_guard: see the end of this section.
* **Relink:** `layouts/kernel.py` still lists OTLENG_dx, TEXMGR_dx and tga with no source (blobs).
  Compiling them there needs: the d3dx entry points bound by name in the d3dx9 blob
  (`_D3DXMatrixMultiply@12`, `_D3DXAssembleShader@28`, `_D3DXLoadSurfaceFromMemory@40`,
  `_D3DXFilterTexture@16`), d3d9's Direct3DCreate9, and the stubs `D3DAdapterFormat`,
  `D3DCompressedFormat`, `ScreenHeight`, `NullTextureSlot`, `ResetLightSlots` and sTexture's ctor
  are now real definitions (the first three are macros on PresentParams/DesktopMode).

## Whole-file relink (`layouts/kernel.py`, 2026-10-28)

```
python re/tools/relink.py re/layouts/kernel.py                        # default: every written TU compiled
KERNEL_COMPILED=none python re/tools/relink.py re/layouts/kernel.py   # all game TUs as blobs
python re/tools/kernel_sweep.py none singles prefixes all             # residue per choice
```
Test: `re/tests/test_relink_kernel.py`. It links both configurations, with residue bounds, plus
an expectedFailure identity test. Diagnostics: `kernel_residue.py` (residue by region),
`kernel_mapcheck.py` (blob labels and exports vs their original addresses),
`kernel_relocdiff.py` (base relocations, IAT), `kernel_tushift.py` (where each TU starts).

### Link inputs, in order

| input | contents |
|---|---|
| `korder.obj` | no sections. Its undefined symbols enter link's symbol table first, in the original load order: the hint/name table order (`iatfit.hint_name_order`) up to the last WSOCK32 import, with msvcrt's static members at their .text places (`STATIC_TRIGGERS`), then the four OLDNAMES aliases and the three late-CRT aliases. This fixes the thunk/CRT member order in .text, the descriptor order and the hint/name table. |
| blob game TUs (`K.<TU>`) | the TUs not compiled, at their TUS ranges (COMDATs when /ORDER is used) |
| compiled TUs | `/GL` objects of `KERNEL_COMPILED` (build.json flags + `ltcg_flags`, as in ltcgmatch) |
| carves (`K.carve_*`) | original functions in a compiled TU's range that no compiled object provides |
| `d3d9.lib` | generated from a .def, undecorated import name (`IMPORT_NAME_UNDECORATE`), hint 0. It is searched before d3dx9.lib, so the Direct3DCreate9 thunk lands at 0x1001c3b4. |
| `d3dx9.lib` | one blob member: .text 0x1001c3ba-0x10046d60, .text$x (its `__ehhandler`), .rdata, .xdata$x 0x10056a84-, .data -0x100680a0, .bss 0x10069650-. It has no `@feat.00`: the VC6 objects are not SafeSEH, and with them all SafeSEH link would emit a handler table and pull loadcfg.obj. |
| kernel32, user32 (PSDK, hints patched from the original), gdi32, advapi32 | import libraries |
| `cserver.lib` | the cServer/cAnswer blob: .text 0x10046d60-0x100473e2, .bss 8 bytes |
| msvcrt.lib, oldnames.lib | genuine VC7.1 members: crtdll, atonexit, ehprolog, dllsupp, chkstk, ullshr, initsect, dllmain, sehprolg; late: secchk, seccook, ftol2, seccinit |
| `kgame.lib` | the game data blob (the items of non-compiled TUs, .text$yc/$yd, .CRT$XCU) and data carves. It is searched after msvcrt, so the pass-1 CRT data comes first, as in the original. |
| `klate.lib` | one member per late CRT symbol, each a weak alias (`__klate_X` -> X). Blob references to `___security_cookie`, `@__security_check_cookie@4` and `__ftol2` go through these aliases, which link resolves one library round later. secchk, seccook, ftol2 and seccinit therefore load after the game data, as LTCG pass 2 loaded them. |
| wsock32.lib | |

* Blob relocations come from the original's `.reloc`: every DIR32 field becomes a COFF relocation,
  including internal ones (to the section symbol), so the relinked `.reloc` is complete. Calls
  and jumps that cross pieces come from refs.tsv (rel32).
* Names come from the exports (637), the ltcgmatch reports (MATCH/DIFF bindings, and the inferred
  targets of MATCH functions), the import thunks, and the CRT members (`place_member_symbols`).
  Every other target gets an `f_`/`d_` label.
* The exports are `/EXPORT` options, with `,DATA` outside .text. link then makes a first
  .exp pass, so `/VERBOSE` logs show pass 1 twice.
* POST writes the file timestamp 0x420B9C98, the export directory timestamp 0x420B9C96 (two
  seconds earlier in the original), and the original Rich header: 17 entries, 20 slots
  reserved, e_lfanew 0x138.

### Residue (2026-10-28)

| configuration | differing bytes | dominated by |
|---|---|---|
| none (all game TUs as blobs) | **410** (4,511 before the reloc ballast) | the IAT order: 115 idata, 36 IAT, ~260 IAT-slot operands in code |
| Kernel | 329,203 | the TU (with carves) is 0x70 longer, so everything after it is shifted; d3dx9.text 166 K |
| UserInput / Lights / Math alone | ~407,000 | header-group duplication (ltcg.md section 5): +0x780 / +0x6e0 / +0x920 of code, .text crosses a page, all data moves |
| Load alone | 327,099 | +0x110 |
| Object alone | 345,582 | Object is shorter (fillers absorb that); its static AddVisibleSector moves to the end |
| Runtime alone | 414,909 | +0xbf0 |
| default (all seven) | **418,768** (428,640 after concurrent source edits; header_guard baseline) | Load and Math overflow and the statics follow the ordered units: d3d9 thunk +0x8d4, .text one page longer, every later section shifts (d3dx9.text 168 K, d3dx9.rdata 44 K, d3dx9.data 28 K, edata 27 K, .reloc 24 K); the game code itself ~108 K |

The byte residue is positional: once a TU is longer than its range, every later byte counts.
The per-TU numbers are therefore a measure of size, not of match quality. The match quality is
in the ltcgmatch reports.

All-blob residue, in detail (410 bytes since the .reloc reserve is reproduced):
* **.reloc reserve (solved).** link 7.10 reserves 2 bytes of .reloc for every DIR32 relocation in
  its inputs, including those of COMDATs that /OPT:REF discards. This was measured by adding a
  discarded COMDAT with N relocations, which grows VirtualSize by 2N. The original's 0x5f8a
  against the relink's 0x431c means 3,639 relocations more, most likely in d3dx9.lib's discarded
  /Gy COMDATs. The d3dx9 piece now carries them as one discarded COMDAT (`RELOC_BALLAST`), and
  .reloc, SizeOfImage and the file size match.
* **IAT order (open, all of the remaining 410).** The load order of every named import equals the
  original's: the hint/name tables are identical. The IAT still differs in 24 KERNEL32/MSVCR71
  slots, because link sorts the IAT with an unstable qsort over all loaded import members. The
  original's Rich header counts **117** Import0 objects, but only 93 imports survive. The 24
  "phantom" imports were loaded, dropped by /OPT:REF, and still change the qsort permutation.
  * The model (`linkorder.crt_qsort` over the trial link's `.idata$5` sequence) reproduces the
    relink's own IAT exactly.
  * Annealing over phantom placements (scratch scripts `kphanneal*.py`) finds **no realisable
    placement of 24 phantoms**. A realisable placement puts a phantom of DLL X inside X's
    library sweep, before X's null thunk; with 24 such phantoms the best fit leaves 4 slots
    wrong. Exact fits exist only with 22 phantoms placed anywhere, or with 25-27 phantoms, some
    *after* KERNEL32's null thunk (gap 19/20). In a single round no symbol can be inserted after
    the descriptor, so that last placement cannot be produced. Every exact fit therefore
    contradicts the model or the count.
  * The likely missing piece: d3dx9.lib was ~109 members, loaded over several rounds. Members
    pulled in a later round bring their (phantom) imports after the first sweep's null thunk.
    The single-member d3dx9 blob cannot show this. Splitting the D3DX blob into its member
    objects (`.text` boundaries of the VC6 functions, the libjpeg/zlib groups) is the next step.
  * The mechanism is ready: `PHANTOMS = [(k, DLL)]` (or `KERNEL_PHANTOMS="k:DLL,..."`) makes
    korder reference an unused import of that DLL before the k-th import of the load order.
    link loads it and drops it, as the original did (checked with Beep).
  * The WSOCK32 imports are by ordinal: their load order is unknown, and the IAT order is used.

### What blobs and LTCG need (see ltcg.md section 5)

* LTCG code always comes first in .text, and LTCG data always after the pass-1 data. A blob
  therefore cannot hold an object's place by command-line position. With compiled TUs:
  * every blob TU is a COMDAT;
  * the link uses `/ORDER` (`kernel.order`): the compiled functions in LTCG order, with blob TUs
    and carves placed by their original addresses;
  * the compiled functions keep their own order. The layout does not sort them to the original's,
    so ordering errors in the sources still show.
* LTCG-static functions (InitSinTable, AddVisibleSector) cannot be ordered and land after the
  last ordered unit. The fillers give the room back: the tail cut keeps the d3d9 thunk in place.
* Blob data of non-compiled TUs is a pass-1 member, so it precedes the compiled TUs' LTCG data,
  the reverse of the original.
* **Game data partition.** Items are the addresses referenced in G_RDATA/G_DATA/G_BSS:
  * .rdata items are labelled with the first TU that references them;
  * .data/.bss items with an isotonic (TU-order) labelling.
  The items of compiled TUs are dropped. When a blob still references a dropped item, the
  reference binds by name, or the item is carved back as a data carve.
* **Duplicate header inlines** (LNK2005 between a blob TU and a compiled object): the blob offers
  the function as its own COMDAT with selection LARGEST (`KERNEL_SEL`), or renames its copy when
  the compiled definition is not a COMDAT (sInput::EnableMouse: UserInput.cpp defines it, and
  ICF folded it into the first object's 0x100026b0, so the export name points into the blob). Default
  configuration: 2 split, 28 renamed, 51 code carves, 47 data carves, 8 stubs. The stubs are
  names the compiled sources use whose original address is unknown: sTexture's ctor,
  `D3DAdapterFormat`, `D3DCompressedFormat`, `NullTextureSlot`, `ResetLightSlots`,
  `ScreenHeight`, and others.
* **Measurement fillers** (`KERNEL_PAD`, on by default):
  * `int3` COMDATs after each TU, grown until the next TU starts at its original address;
  * `.rdata$zz`/`.data$zz`/`.bss$zz` sections that restore the data group sizes.
  They only help when a TU is *shorter* than its range. Each filler starts with a distinct byte,
  because ICF folds identical COMDATs. `kernel_assembly.json` in the output directory lists the
  carves, splits, renames, stubs and fillers of a run.

### TU sizes, all seven compiled (2026-10-28, third pass)

Measured with `KERNEL_PAD=0` (no fillers), each TU's start taken from the first map symbol
that does not share its address with another TU's symbol (ICF aliases excluded), carves
counted with the TU whose range holds them:

| TU | before (CreateStrips stub) | after |
|---|---|---|
| Kernel | -0x240 | -0x1d0 |
| UserInput | +0x10 | **0** |
| Lights | -0x60 | +0x30 (Lights.cpp being changed by another agent) |
| Load | -0x260 | -0x260 |
| Math | -0x50 | -0x50 |
| Object | -0x9d0 | -0x1e0 |
| Runtime | +0x90 | +0x90 |
| tail (statics, stubs) | +0x168 | +0x166 |

The "Runtime +0xbf0, Math +0x920, Load +0x110, Kernel +0x70" figures are single-TU
configurations (the first object as a blob), where the header-group duplication dominates
(ltcg.md section 5). With Kernel.cpp compiled, only Runtime (and Lights, in flux) overflow,
and neither cause is in the source:
* **Runtime +0x90:** (1) ICF keeps Runtime's `??_E sBind` and folds Load's identical
  `??_G cEngAnswer::sCloneRequest` into it; the original kept Load's copy (0x10007440) and
  folded Runtime's: +0x70 here, -0x70 in Load. (2) Every `??_E` in the relink is 0x10 longer:
  the relink's `operator delete[]` lost its LTCG esi convention and was ICF-folded into
  EngFree (`??_V` at 0x10001000), because blob TUs reference it by name (ltcg.md section 5).
* **Kernel.py filler sizing (layout, reported):** the TU-start measurement of the fillers
  takes Load's first map symbol, which is `cAnswer::CheckVersion` ICF-folded into Lights'
  `sAmbientLight::Affect`; Load then appears to start inside Lights and the Lights filler
  grows to 0x20a0-0x2b80 bytes, shifting everything after it (Math +0x1710..+0x1df0 in the
  padded runs). `tusize.py`-style measurement (skip addresses shared by two TUs) avoids it.
  In the original the survivor of that fold is Load's copy (0x10007090).

### Stubbed names: original addresses

The layout stubs names that compiled code references and no report binds. Addresses verified
against refs.tsv (referencing functions in brackets):

| name | address | owner | note |
|---|---|---|---|
| `??0sTexture@@QAE@PAD0W4MatFlag@@...` (sTexture ctor) | 0x10019610 | TEXMGR_dx | refs from Answer 0x10007819, CreateClones 0x100085fd, WriteText 0x1001011c, TEXMGR 0x1001a954 |
| `?ResetLightSlots@@...` | 0x10006b60 | lights (device code) | refs 0x100079e0 (Answer), 0x100180ae; carve 0x10006b60 exists but is unnamed; Lights.cpp now defines it (D3D work in progress) |
| `?D3DAdapterFormat@@3IA` | .bss 0x10077340 | OTLENG_dx | = DesktopMode.Format (DesktopMode 0x10077334) |
| `?D3DCompressedFormat@@3IA` | .data 0x100685ec | OTLENG_dx | refs Load 0x100077a6, 0x10008584 |
| `?NullTextureSlot@@3PAUsTexture@@A` | .bss 0x10077ca8 | TEXMGR_dx/tga (last .bss) | refs Load 0x10008441/6 only |
| `?ScreenWidth@@3HA`, `?ScreenHeight@@3HA` | .data 0x100685c4, 0x100685c8 | OTLENG_dx | PresentParams.BackBufferWidth/Height |
| `?pD3D@@3PAXA` | .bss 0x100775a0 | OTLENG_dx | IDirect3D9 * |
| `?nActiveStages@@3EA` | .bss 0x10077290 | OTLENG_dx | refs WriteText 0x10010267/7f |
| `?FontBits@@3PAIA`, `?FontX@@3PAEA` | .data 0x10068178, 0x10068448 | OTLENG_dx | FontX is only indexed (no direct ref) |

None of them can be defined in a written TU: they are data or code of the D3D objects. The
layout's `report_names()` learns addresses only from MATCH/DIFF bindings and from MATCH
functions' inferred targets, and every referencing function is a DIFF, so the table above is
the record for a manual name list in the layout (or for the D3D TUs once they are written).

### Source changes the layout would need (reported, not made)

* UserInput.cpp, Lights.cpp and Math.cpp make their objects' header groups bigger than the
  original's in the mixed link. This is only an issue while Kernel.cpp is partial: with every TU
  compiled, COMDAT folding takes care of it.
* ICF-folded exports such as sInput::EnableMouse (survivor 0x100026b0 in the first object) are
  defined both by the blob, through the export name, and by the compiled TU. The layout renames
  the blob's copy. This needs no source change.
* The stub names (above) need definitions or address annotations, so that the layout can bind
  them.

## DirectX SDK provenance (checked 2026-10-28)

* **Supplied by the user:** `E:\tools\Microsoft DirectX 9.0 SDK (December 2004)`, treated as
  read-only. It has `Include\` and `Lib\`, and its `d3dx9.lib` is the static library
  (6.2 MB, 262 members).
* **Its d3dx9.lib is not the one linked into Kernel.dll.**
  * All of its members carry `@comp.id` 96/95/15/94 with build **4035**, i.e. cl 13.10.4035.
  * Kernel.dll's Rich header records the third-party objects as 29/9178 (C++), 28/9178 (C),
    18/8444 (masm) and 25/9210 (implib). That is a **cl 13.00 (VS.NET 2002-era) build 9178**
    toolchain.
  * Checked byte for byte with relocations masked (scratchpad `dx/libmatch.py`): only 56 of the
    library's 5,921 code sections occur in the range 0x1001c3ba–0x100469a0, covering 15 KB of its
    173 KB. They are generic math such as d3dxvec2/vec3/quat and float16.
  * So Kernel.dll (linked 2005-02-10) used an **older** d3dx9.lib: DirectX 9.0 (December 2002),
    9.0a (March 2003) or 9.0b (Summer 2003), whichever was built with cl 13.00.9178.
* **Consequences:**
  * The d3dx9 range stays a blob until that SDK turns up.
  * The December 2004 *headers* are still usable for the game's D3D TUs (OTLENG_dx, TEXMGR_dx,
    tga, the lights device code). They only use the stable `d3d9.h`/`d3dx9.h` API, so differences
    in struct layout or inline helpers between SDK versions have to be watched when matching.

### DirectX 9.0b (Summer 2003) SDK, checked 2026-10-28

* **What was checked:** `E:\tools\dxsdk_2003` (extracted, read-only; only `Include\` and `Lib\`
  were read). Its `Lib\d3dx9.lib` is 5.5 MB, dated 2003-09-09, with 228 members.
* **Same compiler.** The members' `@comp.id` builds match Kernel.dll's Rich entries:
  * 29/9178 ×205, 28/9178 ×1 and 18/8444 ×6, as in the third-party entries;
  * plus 95/2067 ×15 and 69/9111 ×1.
* **Not the same library version.** `tools/libsyms.py` locates, with relocations masked, only
  331 of its 5,489 code sections uniquely in 0x1001c3ba–0x100469a0, covering 74 KB of 173 KB.
  The entry points the game calls differ:
  * `D3DXFilterTexture` starts identically;
  * `D3DXLoadSurfaceFromMemory` has a 0xc8-byte frame in the lib against 0xc0 in Kernel.dll;
  * `D3DXAssembleShader` has a 0x334-byte frame in the lib against 0x110 in Kernel.dll.

  The shader assembler is the code that changed most between releases. Kernel.dll's smaller
  frames point to an **older** release: **DirectX 9.0 (December 2002) or 9.0a (March 2003)**,
  built with the same cl 13.00.9178.
* **Status:** the d3dx9 range stays a blob, and the 24 phantoms stay open.
* **Headers:** the 9.0b headers are probably closer to what the game was compiled with than
  the December 2004 headers. The final choice waits for the matching SDK.
* **Superseded:** the user later replaced the 9.0b copy at `E:\tools\dxsdk_2003` with the 9.0a
  SDK (next section). The 9.0b figures above are no longer reproducible from that path.

### DirectX 9.0a SDK: the matching library (2026-10-28)

* **Provenance:** `E:\tools\dxsdk_2003` now holds the **DirectX 9.0a SDK**. Its readme is dated
  April 2003 and its msi May 2003. `Lib\d3dx9.lib` is 4,383,332 bytes, dated 2002-12-10: the
  December 2002 D3DX, which 9.0a shipped unchanged. The user ran the installer. We treat the
  folder as read-only, read only `Include\` and `Lib\`, and run nothing from it. **This is the
  d3dx9.lib Kernel.dll links**, built with cl 13.00.9178, which matches the Rich entries.
* **Coverage of the D3DX range.** The range is 0x1001c3ba–0x10046d60. The earlier bound
  0x100469a0 cut amdmath.obj's `_a_atan` in two: it is 3,160 bytes of 3DNow assembly and ends at
  0x10046d58.
  * Unique located sections (`tools/libsyms.py`) plus sections located at any of several hits
    (template and helper twins) cover 174,130 of 174,502 bytes.
  * The rest is 225 bytes of int3/nop padding and 147 bytes in 26 sections too small to anchor
    (scratchpad `dx/gaps.py`):
    * 20 six-byte `jmp [pointer]` CPU-dispatch stubs of d3dxmath.obj, e.g. 0x1001d320 =
      `_D3DXMatrixMultiply@12`. Each pointer starts at an init thunk and is patched to the
      x87/SSE/3DNow body.
    * four `jmp rel32` thunks, one `mov [ecx],vftable; jmp` destructor and one `ret`.
  * So the ~3.6 KB "uncovered" was range bound, twins and tiny sections. It is **not** a
    version difference, and **not** libjpeg/zlib from elsewhere: they are members of this lib.
* **The 4 entry points the game calls:**
  * 0x1001d320 `_D3DXMatrixMultiply@12` (the dispatch stub)
  * 0x10020400 `_D3DXAssembleShader@28`
  * 0x1002053b `_D3DXLoadSurfaceFromMemory@40`
  * 0x1002098a `_D3DXFilterTexture`
* **The IID_IUnknown** at 0x10055af8 (the last 16 bytes of the D3DX .rdata run) comes from the
  Platform SDK's `Uuid.Lib` (`unknwn_i.obj`). Our copy is 95/2190; the Rich entry 95/2179 ×1 is
  the original's, probably the VS.NET 2003 PSDK copy.

#### The real library in the relink (`KERNEL_D3DX=lib`)

`layouts/kernel.py` links `d3dx9.lib` and `Uuid.Lib` in place of the d3dx9 blob piece when
`KERNEL_D3DX=lib`. References into the D3DX range bind to the library's own symbols, located by
`libsyms.py` and cached per lib mtime in the output directory. The default stays `blob`, which
gives 410 bytes. The lib mode currently gives **136,715** bytes
(`test_relink_kernel.TestKernelRelinkD3DXLib`, bound 150,000).

**What it shows about the original link.** The game's /GL objects are loaded first, and their
definitions win over D3DX's (or over MSVCR71's):
* **Operator new and delete.** D3DX's `operator new` and `operator delete` calls go to the game's,
  not to MSVCR71: `??2@YAPAXI@Z` → 0x1000c5b0 and `??3@YAXPAX@Z` → 0x10001000. This was checked
  by mapping our call sites back to the original's. Each address is ICF-folded with
  file/line new and with delete[]. In the layout: `D3DX_GAME_DEFS`.
* **The vector iterators.** `??_H` (0x10006a50) and `??_I` (0x10001330) are the game's COMDATs.
  D3DX's 34- and 42-byte copies occur nowhere in the image. In the layout: `D3DX_SHARED_CODE`,
  offered as blob COMDATs through `split`.
* **The float constants.** 12 `__real@` constants (3f000000, 3f800000, 4f800000, 00000000,
  3e800000, 0.0 double, 3fc00000, bf800000, 437f0000, c0000000, 3b808081 and
  3ee4f8b588e368f1) are the game's copies in G_RDATA. The original d3dxmath.obj .rdata lacks
  exactly these.
  * We cannot reproduce this with blob data: K.data must be placed last, but it would have to be
    loaded first to win the COMDAT, and link 7.10 breaks LARGEST ties in favour of the first.
  * So in lib mode the game's copies are labelled `d_<va>` and D3DX keeps its own, giving
    .rdata +0x30, and all later data shifts. A further .data +0x10 has not been traced yet.
  * This resolves itself once the TUs owning the constants are compiled /GL.
* **The phantom imports.** The real library brings **23 of the 24 phantom imports** as members
  that are loaded and then discarded: 116 imports loaded against Rich Import0 117, with 93 kept.
  The 23 are:
  * kernel32 FindResourceA/W, GetProcessHeap, HeapAlloc, HeapFree, LoadResource, LockResource,
    SizeofResource, WriteFile;
  * MSVCR71 _CIcosh/_CIexp/_CIfmod/_CIpow/_CIsinh/_CItanh, _fpclass, _isnan, _setjmp3, ceil,
    exit, longjmp, strncpy, tmpfile.

  The imported names now equal the original's. The IAT slot mismatches are 22, against 24 for the
  blob: MSVCR71 is right, and kernel32 slots 16–26 and wsock32 are still off. The 117th import
  is open. A sweep of one extra phantom over every hint/name position (k = 0–95) for kernel32,
  MSVCR71, user32, advapi32 and gdi32 (scratchpad `dx/phsweep.py`, 480 links) does best with
  a kernel32 phantom at k = 10–17: 18 slots instead of 22, never 0. So the rest of the IAT order
  (wsock32 above all, which the cServer blob drives) is not a missing phantom.
* **The .reloc reserve.** The library's discarded COMDATs supply 3,425 of the 3,639
  RELOC_BALLAST relocations. The other 214 are not D3DX's, most likely the game's /GL duplicate
  COMDATs. They are kept as a *data* COMDAT ballast (`RELOC_BALLAST_LIB`), because a code
  ballast enters link's ICF array and moves survivors (+20 KB). .reloc is then the original's
  0x5f8a.
* **ICF survivors: the remaining code residue.**
  * d3dxmathsse.obj and d3dxmathsse2.obj define 17 byte-identical functions (sse_X / sse2_X), and
    d3dxquatsse/d3dxquatsse2 define 3. ccodec.obj's Encode functions and d3dxmath's
    QuaternionInverse/Normalize are further twins.
  * Link keeps the first of each run in its sorted ICF array (`docs/link710-icf.md`). That
    array holds every COMDAT of every input, including the game's /GL COMDATs, which the blob
    pieces do not have. So our survivors differ, for example:
    * the original keeps `sse_D3DXVec4Transform`'s twin at 0x1003d4a7, after float162.obj (the
      sse2 copy);
    * ours keeps it at 0x1003b68a.
  * This, and the data shift above, is why the lib mode is far from the blob's 410 for now. It
    is the right model for the final link, in which the game TUs are /GL objects.

**Headers for the D3D TUs:** use this SDK's `Include\` (9.0a) for OTLENG_dx, TEXMGR_dx, tga and
the lights device code.

### Next pass (2026-10-28): all ten TUs /GL, lib mode as the main number

* **Blob 410 → 411 (explained, fixed).**
  * The extra byte was 0x10056290, a slot in sDrawList's vftable. It pointed to 0x10010ac0
    where it should point to `??_EsDrawList` at 0x10010ae0.
  * The cause was the D3D TUs' new ltcgmatch reports. They bind the TU-local initializer name
    `_$E28` to three addresses: 0x10010ac0, 0x10010ae0 and 0x10011710.
  * When `_$E28` came first among 0x10010ae0's names, the blob relocation used it, and link
    resolved it to its first address.
  * Fix: `report_names()` drops every name bound to more than one address. Blob is back to 410
    and lib mode is unchanged at 136,715.
  * The later 18:23 runs gave 410 again only because the reports had been rewritten in the
    meantime: an ordering accident, not a fix.
* **Filler sizing.** `adjust_fillers` now skips a TU-entry symbol whose address another object's
  symbol shares, i.e. an ICF fold whose survivor may be the other TU's copy (Load's
  `cAnswer::CheckVersion` / Lights' `sAmbientLight::Affect`).
* **WriteText** (Object.cpp) passes DataFormat 0, TexType 0 (in eax) and depth 1, as the original
  does at 0x100100fb–0x1001011c. The 10-argument sTexture declaration is removed from Kernel.h,
  since it has no callers now. Object stays at 46/66 and WriteText at 32%.
* **TUS:** OTLENG_dx (one object), TEXMGR_dx (0x100194f0–0x1001bd60, with the surface helpers)
  and tga (0x1001bd60–0x1001c3b4) now have sources, so the default configuration compiles all
  ten TUs.

  | configuration | residue |
  |---|---|
  | all-blob, d3dx blob | **410** (guarded) |
  | 7 TUs /GL, d3dx blob | 350,653 |
  | 10 TUs /GL, d3dx blob (default) | 426,648 |
  | 7 TUs /GL, d3dx lib | 418,546 |
  | **10 TUs /GL, d3dx lib** (main number, header_guard info `kernel compiled lib`) | **414,568** |

  TU size deltas, 10 TUs in lib mode, with fillers (scratchpad `tusize.py`):

  | TU | delta |
  |---|---|
  | Kernel | 0 |
  | UserInput | +0x20 |
  | Lights | +0x20 |
  | Load | +0x30 |
  | Math | +0x40 |
  | Object | +0x90 |
  | OTLENG_dx | +0x80 |
  | Runtime | +0x90 |
  | TEXMGR_dx | -0xdd0 (STUBs) |
  | tga (includes the unordered static tail) | +0x19b0 |

  TEXMGR and tga are the far ones.

### TU sizes pass (2026-10-28, two helpers)

The table below is measured with no fillers (`KERNEL_PAD=0`), all ten TUs /GL, real
d3dx9.lib, using scratchpad `tusize.py`; that run's residue is 420,811.

| TU | before | now | what is left |
|---|---|---|---|
| Kernel | -0x250 | -0x100 | ??4sMaterial -0x80 (the int[16] loop vs a Quat copy); TransformPoint, called only by the LowRender STUB |
| UserInput | +0x10 | +0x10 | ICF survivor: EnableMouse over Kernel's InSector |
| Lights | -0x450 | -0x460 | UpdateLightColor/TouchLight/ActivateLight fold away while LowRender is a STUB |
| Load | -0x260 | +0x60 | delete[] now inlines EngFree as in the original; CreateTexture needs the sTexture ctor convention |
| Math | -0x50 | -0x10 | EvalY -0x30, ComputeMeshNormals +0x20 |
| Object | -0x1a0 | +0x110 | Action inlines ComposeTransform (+0x60), CreateStrips/ConnectFaces, Render inlines the LowRender STUB |
| OTLENG_dx | -0x2320 | -0x1e60 | STUBs: LowRender 0x9b0 first |
| Runtime | +0x90 | -0x10 | sRefTarget copy ctor |
| TEXMGR_dx | -0xdd0 | +0x120 | ChooseFormat inlines FirstSupported at all 19 sites; the original calls it at the nine 15-format lists |
| tga | (+0x19b0 tail) | -0x2 | exact code; 2/3 MATCH |

What changed, and what is still open:
* **The +0x19b0 "tga" tail.** It was helpers LTCG made static. /ORDER cannot place a static
  function (LNK4037), so they landed after every ordered unit.
  * Static and global non-exported functions compile to identical bytes under LTCG, so the
    original cannot tell which they were.
  * They are now global, so /ORDER places them: TEXMGR's 8 helpers, std_read/rle_read, Load's 3,
    Math's InitSinTable, Object's AddVisibleSector and OTLENG's four (ResetDevice, DrawBatch,
    BeginPrimitives, AddFace).
* **delete[] convention.** The +0x10 on every ??_E came from the carve 0x10003310
  (sOcclusionQuery) referencing ??_V by name. sOcclusionQuery's DLL-view inlines are now written,
  which fixes it.
* **ResetDevice** calls `t->Load()` (sTexture::Load at 0x10019910), no longer a stubbed
  ReloadTexture.
* **Open: the ??4gliGenericImage / ??4sTextureManager ICF survivor.** The original keeps it at
  0x100195e0 (TEXMGR); ours lands in Kernel's range.

| configuration (fillers on) | residue |
|---|---|
| 10 TUs /GL, d3dx blob (default) | 339,631 (test bound now 400,000) |
| 10 TUs /GL, d3dx lib | 351,849 / 356,256 (two runs) |
| all-blob guard | 410 |

Counts: Kernel 179/200, UserInput 6/6, Lights 35/42, Load 18/23, Object 48/66,
Runtime 39/41, Math 40/47, OTLENG 49/91, TEXMGR 12/25, tga 2/3.

### OTLENG/TEXMGR conventions pass (2026-10-28)

TU size deltas, no fillers, lib mode (relink `E:\SH3\build\relink\kernel_otleng_a`):

| TU | delta |
|---|---|
| Kernel | -0xa0 (0x60 of it is TransformPoint) |
| UserInput | 0 |
| Lights | -0x20 |
| Load | -0x10 |
| Math | -0x10 |
| Object | +0xd0 |
| OTLENG_dx | +0x50 (all of it TransformPoint) |
| Runtime | +0x90 |
| TEXMGR_dx | -0x10 |
| tga | -0xc |

Counts: Kernel 180/200, UserInput 6/6, Lights 36/42, Load 18/23, Object 49/66, Runtime 39/41,
Math 40/47, OTLENG 50/91, TEXMGR 13/25, tga 2/3.

Residues: kernel compiled lib 354,062; default 343,990; all-blob 410.

* **OTLENG.** Every STUB is written: LowRender is 97% at its exact size, and SetActive and
  sCamera::Render match.
  * The Lights helpers are `__stdcall` (callee-pop in the original), and LTCG still moves their
    arguments into registers.
  * Stubbed names are now defined: `DrawLists`, the stage tables and the texgen state.
* **The sTexture ctor convention (`this` in ecx, TexType in eax)** follows sTexture::Load's own
  convention, which depends on ChooseFormat's and ValidDim's.
  * FirstSupported in single-exit form gives the original's partial inlining. ChooseFormat then
    has 0 byte diffs.
  * ValidDim is a thiscall member (ret 4). Load takes `this` in edi and is exactly 0xd00.
* **`??4sMaterial`** matches with `Quat colorQ` at +0x2C and the +0x60 block split into small
  arrays.
* **Layout (`order_entries`).** A compiled function whose original address lies in another
  compiled TU's range, i.e. an ICF alias of that TU's survivor, is now ordered at that address.
  Kernel.obj's `??4sTextureManager` now goes to TEXMGR's slot with `??4gliGenericImage`.
* **Open: TransformPoint.** The original calls it only from LowRender (0x10012d1d), yet it sits
  at 0x10001120 in the first object.
  * Its out-of-line copy goes to the first object whose IL references it. So the original's
    first object (and probably Lights' Affect) used it inline; it is a plain `inline`, not
    `noinline`.
  * Next: drop `noinline`, and find the first-object functions that inline it.
* **Open:** Runtime +0x90 and Object +0xd0 (Action inlines ComposeTransform), and the far DIFFs:
  DrawPrimitive, ActivateMaterial, ResetDevice, CreateDrawList, InitRenderStates.
* **Kernel.h.** The D3D parts of the DLL view are gated on `KERNEL_D3D`, which only Kernel's
  build.json defines. KERNEL_API can be predefined.
  * src/tests/menubase now builds against the client view with `KERNEL_API=` and selects every
    FM_USE_* class.
  * Its engine stubs no longer define what the client view inlines.

### Ordering pass (2026-10-28, late)

* **`order_entries`, ICF groups.** When a function shares its map address with others (an ICF
  group) and any member's original address is known, the whole group is ordered there.
  * Example: Runtime's `??_EsBind` folds into Load's `??_EsCloneRequest`. The original kept that
    copy at 0x10007440 in Load; the relink had placed it in Runtime's slot.
  * Runtime went from +0x90 to +0x20, and Load from -0x10 to +0x60. Load's true excess is now
    visible: it had been masked by the missing copy.
* **TU deltas** (no fillers, lib mode; residue 352,894 in that run):

  | TU | delta |
  |---|---|
  | Kernel | -0xa0 |
  | UserInput | 0 |
  | Lights | -0x20 |
  | Load | +0x60 |
  | Math | -0x10 |
  | Object | +0xd0 |
  | OTLENG_dx | +0x50 |
  | Runtime | +0x20 |
  | TEXMGR_dx | -0x10 |
  | tga | -0xc |

* **TransformPoint (open).** The original calls it only from LowRender, yet its out-of-line
  copy is at 0x10001120 in the first object.
  * Tried: a plain `inline` TransformPoint that ComposeTransform calls. Our LTCG then inlines it
    into LowRender as well (LowRender 97% -> 23%), so I reverted it.
  * The first-object reference is still to be found. In the Kernel range, a byte search finds
    only ComposeTransform's two inline copies in sTransform3DController::Action (0x10005413,
    0x1000547c).
* **Residues:** default 343,990 (test bound now 370,000); lib 352,886.

### TransformPoint and ComposeTransform (2026-10-28, late)

* **TransformPoint: MATCH at 0x10001120.**
  * It is defined in Kernel.cpp (the first object) and declared `__declspec(noinline)` in
    KernelImpl.h.
  * Each component is computed into a local before any store; the original stores after all three
    sums.
  * A plain (non-noinline) definition in Kernel.cpp is inlined by our LTCG into LowRender
    cross-module (LowRender 80% -> 23%), so the cross-module inline budget does not explain the
    original's call; noinline does.
  * Kernel's delta went -0xa0 -> -0x40 and OTLENG's +0x50 -> 0. Lib-mode residue is 346,226;
    the default is 343,290.
* **ComposeTransform: tried, reverted.** Moved to Kernel.cpp as a plain function, it reached 92%,
  but sObject::Action still inlines it cross-module. The original calls it there (0x1000e860),
  inlines it twice in sTransform3DController::Action, and calls it from Reset. noinline would
  break Kernel's Action, so the header inline stays. The open question is what kept the
  original's cross-module calls out of line.
* **TU deltas** (no fillers, lib mode):

  | TU | delta |
  |---|---|
  | Kernel | -0x40 |
  | UserInput | 0 |
  | Lights | -0x20 |
  | Load | +0x60 |
  | Math | -0x10 |
  | Object | +0xd0 |
  | OTLENG_dx | 0 |
  | Runtime | -0x10 |
  | TEXMGR_dx | +0x20 |
  | tga | -0xc |

### Load / Object pass (2026-10-29)

* **Object 53/67** (was 49/66).
  * The ComposeTransform question is solved: sObject::Action calls `sRefTarget::Action(dt)` and
    `UpdateMatrix(0)`. LTCG inlines both, so ComposeTransform sits one inline level deeper and
    stays a call, as in the original.
  * sObject::Action, the sGeometry copy ctor, RenderTransparentFaces and VectorMulAdd now match.
  * `sCamera::pool`/`bp` (DLL view) have their real array sizes.
* **Math.** `shiftright` is `__declspec(noinline)`: the original calls it from SortObject
  (SortObject 15% -> 47%).
* **Load 20/23** (was 18/23).
  * CreateTexture matches, via a `__forceinline NewTexture` helper in KernelImpl_Load.h, and so
    does CreateClones.
  * Open: Answer is at 60% (6 bytes over, register choice in case 10), and sObject::Load's
    identity-matrix loop wants `Transform3D::Init` inlined cross-module.
* **Layout.** The D3DX entry points (`D3DX_ENTRIES`) are named at their own addresses only.
  * A report had inferred `_D3DXAssembleShader@28` at 0x10077838.
  * In D3DX blob mode the blob now defines the four SDK names that the compiled D3D TUs call.
    Before, they were `ret` stubs and the d3dx9 blob was never pulled into the default link.
* **TU deltas** (no fillers, lib mode):

  | TU | delta |
  |---|---|
  | Kernel | -0x40 |
  | UserInput | 0 |
  | Lights | -0x20 |
  | Load | +0x10 |
  | Math | -0x10 |
  | Object | +0x60 |
  | OTLENG_dx | +0x10 |
  | Runtime | +0x20 |
  | TEXMGR_dx | -0x10 |
  | tga | -0xc |

* **Residues:** default 330,887 (test bound 350,000), lib 341,324, all-blob 410. Baseline saved.
* **Layout need:** Object's first functions in the original are EngAlloc 0x1000c5b0,
  VectorMulAdd 0x1000c5e0, then the `??_E` of sMaterial, sGeometry, sObject and
  sPointSpriteGeometry, then GlobalFind 0x1000c870. The relink currently orders the `??_E`
  first.

### Session 2026-11-02

* **`order_entries`.** A compiled function whose original address is known is now ordered at that
  address, even when LTCG emitted it earlier in the object. Before, the key only moved forward.
  * Object now starts EngAlloc, VectorMulAdd, then the `??_E` group (sMaterial, sGeometry,
    sObject, sPointSpriteGeometry), then GlobalFind, as in the original.
  * Residues: lib 341,317 -> 340,668; default 330,887 -> 316,759; all-blob 410.
* **sObject::Load identity loop (open).**
  * Tried without success: `local.Init(true,false)`, which stays a call, and the indexed form of
    Init's own loop, which still unrolls.
  * The original's rolled double loop (outer edx, inner eax, `cmp edx,eax`) looks like
    Transform3D::Init inlined by LTCG. That is still to be reproduced.
* **`__real@` ownership: resolved by compiling.** With all ten TUs /GL in lib mode, the 12
  constants D3DX shares with the game are defined by the game objects (OTLENG_dx.obj, Math.obj)
  and win over d3dx9.lib's, as in the original. Their order within G_RDATA still differs, e.g.
  `__real@3f000000` at 0x100569e4 against 0x100569b0.
* **D3DX ICF survivors: blocked.** The sse/sse2 twins, the ccodec Encode/Decode functions and
  CResource are chosen from link's ICF sort over every COMDAT of the link, including the game's.
  * Some survivors already moved to the original's, e.g. `sse_D3DXVec4Transform`; others still
    differ.
  * They can only all match once the game COMDAT set (count, sizes, relocation counts) equals
    the original's, i.e. once the TUs are exact. Recheck then with tools/icfcheck.py /
    linkicf.py.

### Session 2026-11-03

* **Helpers' results.**
  * OTLENG 62/91 (was 49), exact size. These now match:
    DrawPrimitive, ActivateMaterial, ResetDevice, SetAntiAliasing, Log2 (out of line again),
    SetFog, DrawBitmap, GetEngineCaps, DrawBatch, SetAlphaFunc, SetDepthBufferBias.
  * Load 21/23: sObject::Load matches via `__forceinline InitTransform` (ltcg.md, unroll
    suppression).
  * Kernel 182/201: CreateKeys matches through the `_msize(p = malloc(size))` EngAlloc.
  * TEXMGR 14/25.
* **Still open.**
  * LowRender: ActivateLight's convention, decided in Lights.cpp.
  * CreateDrawList, CreateStrips, ConnectFaces.
  * Answer: +0x18 after the element-wise box copy, which is closer to the source.
  * The format tables' .rdata position (2 reloc errors each in FindDepthFormat and
    Init3DEngine).
* **Layout.** `??_C@` string-literal names are no longer given to the blob. A report had put
  `""` on a blob address, which collided with msvcrt pdblkup.obj and broke the all-blob link.
* **Residues:** all-blob 410, default 309,614 (test bound 330,000), lib 331,429. The baseline is
  saved.

### Session 2026-11-03 (TEXMGR/OTLENG data)

* **Counts:** OTLENG 65/91 (was 62), TEXMGR 16/25 (was 14). The other TUs are unchanged by
  these edits.
* **TU sizes:** OTLENG 0, TEXMGR still +0x20. The +0x20 is Update +0x10 and UploadSurface +0x10.
  ReadSurface went from -0x10 to exact and WriteSurface from +0x10 to exact.
* **Residue:** lib mode without fillers, 331,063 -> 328,737, measured with the other TUs as
  they were at the time.
* **OTLENG .rdata order now equals the original's** (0x100562bc-0x1005681b): CreateVS, Fatal,
  `.\OTLENG_dx.CPP`, StencilOpMap, ps/vs strings, ERROR, Incompatible, Back16/32, Depth16/32,
  Identity, DataFormatBytes, ChooseFormat's lists, TexFormats. The rule is in
  codegen-recipes.md item 16. Source changes:
  * FindDepthFormat's and Init3DEngine's format tables are function-local statics, declared 32
    before 16. Their contents were wrong: Back32 and both Depth tables differed from the original
    bytes, and that was the cause of the "2 reloc errors". Both functions now MATCH.
  * Function-local statics: StencilOpMap (SetStencilOp), with InitRenderStates calling
    `sCamera::SetStencilOp(...)` (InitRenderStates 81% unchanged, cmp ratio up), and VSErrorText
    (sVertexProgram::Load).
  * FillModeMap/BlendOpMap/BlendMap/FogModeMap are function-local too. Their .data region
    0x100693f8- now has the original order. BlendOpMap's contents were also wrong; the original
    is `{1,2,3,4,5,0}`.
  * Identity, DataFormatBytes, the lists and TexFormats are defined at the top of OTLENG_dx.CPP.
    ChooseFormat and ScaleImage now MATCH, since their data relocations resolve.
  * BufferSwap passes the .data `Banner`, as the original does; the duplicate .rdata literal is
    gone.
* **Still open (data):** FormatColorBits..AlphaBits land right after TexFormats. The original
  has them in TEXMGR's block after sTexture's vftable (0x100568f4); moving their definitions
  within TEXMGR_dx.CPP changes nothing. The .data before VSErrorText also differs:
  DefMatColor `{0,0,0,1}` should come directly before it.
* **TEXMGR code:**
  * The sTexture ctor is 94% (was 77%). `texFormat = df != 6 ? tf & ~0x40 : tf` gives `this` in
    edi from ecx, as in the original. `tf` in ebp is still open.
  * ReadSurface is 99% (5 bytes) and exact size: R5G6B5 is r, g, b; A2B10G10R10 has no temporary; the
    grey case is an unsigned shift; `h = abs(h) < H ? abs(h) : H`. The X1R5G5B5 double load of
    p[0] is still open.
  * Update: the branch is `if (dataFormat != 3) Upload.. else Grab..`, with no `tex` local.
    The rest is UploadSurface's convention.
  * UploadSurface (open): the original passes w in ecx and stride in eax, with src on the stack
    (src lives in ebp, s in edi). Ours now passes w in ecx and stride in eax, but also src in ebx.
    Tried without success: n hoisted or declared without an initialiser, an explicit end
    pointer, `h * stride`, a case-0 break, the RECT order, an early `pitch`, and `delete[]` for
    the final free.
  * FirstSupported: the multi-exit form gets all 19 sites inlined (ChooseFormat 60%). It stays
    single-exit.
* **OTLENG code tried (no change):**
  * SetStageState (97% cmp): the operand order of `StageEnv ^ env`; using `func` without a copy
    is worse.
  * DeleteDrawList: the original keeps `e` in ebp and caches only `_msize`. Indexing
    `e[i].batch` is 0x170.

### Session 2026-11-03 (Kernel sizes, UploadSurface)

* **The "missing" first-object functions were never missing.** ComposeTransform,
  RelativeTransform, `??_I`, sTexture::SetData, SetActive, `??_FsGeometry`,
  `??4`/`??_F` of sPointSpriteGeometry are all in the relink, in the original order. Each sat
  0x10 late because of an extra `??3@YAXPAX@Z` (0x10, `jmp EngFree`) at 0x10001120. They show
  as `?????` in `sizes\fsize.py` only because the ltcg reports have no entry for them.
* **`??3` (operator delete) resolved.**
  * Nothing in the game code called that copy. d3dx9.lib references `??3`, and in the
    original its delete calls go straight to 0x10001000.
  * So the original's out-of-line `??3` had EngFree inlined, was byte-identical to EngFree,
    and ICF folded it there.
  * The DLL view now declares the scalar delete `__declspec(noinline) inline` (no
    `inline_depth(0)`). Every game function is byte-identical to before (map diff). `??3`
    and EngFree share 0x10001000, and TransformPoint/ComposeTransform/... sit at their
    original addresses.
  * A plain inline (no noinline) also folds, but our LTCG then inlines EngFree into
    CreateTexture (+0x40); the original calls 0x10001000 there.
  * Kernel.cpp carries `#pragma comment(linker, "/include:??3@YAXPAX@Z")` for the matcher
    (Fitted table).
* **Kernel controllers.**
  * The Bezier ComputeValues (sFloatController, sVectorController) call the exported
    `GetBezierCoefs` into a local Quat, inlined cross-module. Its exported copy at
    0x1000bac0 has no caller. The tell is sVector's integer copy of p0 into `c.w`.
    * Both are now size-exact: sFloat 0xd0 at ratio 0.40; sVector 0x120 at ratio 0.81 (was
      40% similarity).
    * The original keeps the Quat as a 16-byte aggregate at frame +0x10 (frame 0x20 / 0x24).
      Our LTCG scalar-replaces it (frame 0xc / 0x14).
    * A `float tv[3] = {t, t2, t3}` form reaches ratio 0.69 for sFloat but is 0xe0. Not used.
  * sQuatController::InitCacheData had a wrong statement: the last store is
    `cache[i*4] = sign * cache[i*4+2]` (fild/fmul), not a second QuatDot. Size exact, ratio 0.97.
    Only the w term's operands are swapped. No explicit spelling of the dot product moved it
    (operand order flips as a group: a tie).
  * sQuatController::Load: `VectorCopy` of x, y, z, then `((Quat *)keyValues)[i].w`, which
    re-reads keyValues as the original does. Size exact, ratio 0.75.
  * sTransform3DController::Action: `if (c) {...} else length = 0;` and `dt *= speed` before
    the loop. Size exact, ratio 0.83 (was 0.75).
  * sFloatArrayController::Reset: the original tests FA_MASK once. Each branch has its own
    min/max loop, scale code and encode loop, and the masked min/max loop compares
    `n < FA_WIDTH` (reloaded). The result is a new local `mid`, not `lo`.
    * Ratio 0.44 -> 0.85, but 0x230 against 0x220 (was 0x200).
    * Left: our cl forwards the `frame[-2]` store into an `fst` temp; the original re-reads it
      for the fdiv. `*(float *)(frame - 4)`, a `float *h`, and reordering did not change it.
  * sRGBAController::Load: computing `scale` first in the loop body gives 0x100 (was 0x110;
    original 0xf0, ratio 0.57).
    * Left: our cl strength-reduces `data + i*8` into a pointer. The original reloads data
      from its argument slot and indexes `[data + i*8 + 4]` with i in ebx. Struct, pair-array
      and `__int64` indexing did not change it.
* **UploadSurface (TEXMGR +0x20): still open, time-boxed.**
  * In the original's allocation, src is in ebp, stride in ebx, w in esi and s in edi; h stays
    in memory and n (case 0) is in ecx. LTCG never passes a parameter in ebp, so src goes on
    the stack.
  * Ours keeps h in ebp, src in ebx (passed in ebx), stride in edi, and spills n. That is the
    convention difference.
  * The bodies are semantically the same.
  * Tried, with src staying a register parameter every time:
    * `p` initialised after GetDesc or after the stride clamp, with WriteSurface given `src`;
    * `if (++n >= w)` and `n++; if (n == w)`;
    * `h * w * 4`;
    * a while loop with an end pointer;
    * the pitch as `bytes * stride`;
    * `src != p`;
    * the WriteSurface test as an if-block instead of an early return;
    * a `default: break`;
    * freeing on `fmt == 0 || fmt == 5`.
  * An indexed `src[i]` loop moves stride to ebx but passes src in edi.
* **Counts:** unchanged, 464 (Kernel 182/201). No match gained or lost.
* **TU deltas** (lib, no fillers; Load and Object include the helper's concurrent edits):

  | TU | delta |
  |---|---|
  | Kernel | +0x20 |
  | UserInput | 0 |
  | Lights | -0x20 |
  | Load | 0 |
  | Math | -0x10 |
  | Object | +0x70 |
  | OTLENG_dx | 0 |
  | Runtime | 0 |
  | TEXMGR_dx | +0x20 |
  | tga | -0x2 |

  The Kernel +0x20 is the two functions above, each +0x10.
* **Residue:** lib, no fillers, 330,464 -> 322,076, measured with the helper's TUs as they
  were at each point.

### Session 2026-11-03 (Load / Runtime / Object / Math sizes)

* **Runtime: exact (was -0x10), 40/41.** The sRefTarget copy ctor (0x10018920) MATCHES.
  * The original has no `tmp = 0;` before the controllers loop: tmp is already 0 when the first
    `while (tmp)` ends, and the store's absence is visible (no `mov [tmp],0`).
  * Both relink loops are `for (sAutoList *c = tmp; c; c = tmp)`. The test-and-copy
    `cmp eax,0; mov esi,eax` sits at the entry and at the bottom of each loop.
  * sAssocTable::Remove's "-0x40" in `sizes/fsize.py` is an artifact. The function is
    byte-identical. The listed size runs to 0x10019530, past 0x100194f0, where TEXMGR starts
    with sTexture's GetClassID (`mov eax,0x1b; ret`), a function missing from fsize's list.
* **Load: exact (was +0x10), 21/23.** Answer is 0x1b30 (similarity 60%, no "original
  continues"). It was 0x1b40 at 63%.
  * Answer's 0x1b30 is 0x1a64 bytes of code plus 0xc8 bytes of jump tables. Ours had 0x1a69 of
    code, so the tables were 4-aligned to 0x1a6c.
  * Light case: the constructors assign a local `sLight *l`, then `o = l;`. The original's join
    receives `eax` and copies it to the object register (`mov ebx,eax`). With `o` assigned in
    every branch, ours did `mov esi,eax` four times and spilled two EngAlloc results.
  * Case 3's box copy is element-wise again (two lines, to keep the line-332 `__LINE__`). With
    the light fix, every byte up to 0xf7a sits at the original's offset.
  * Case 10: `proto = 0; if (data[0x10]) proto = GlobalFind(id - 2);`. The conditional
    expression gave 1 byte too many.
  * Still open in case 10: register choice. The original keeps `o` in ebx, `list` in ebp, and
    `proto` in memory at [esp+0x50]. Ours puts `proto` in ebp.
    * Not ordinal-sensitive (a 64-name typedef sweep gives the same code).
    * No change from: declaring proto/list at function scope, separate declarations, or
      `owner`/`o` assignment order.
  * `sCamera::dLightState++` is a load/inc/store in ours, where the original has
    `inc dword ptr [mem]`. Defining dLightState in a compiled TU does not change that.
* **Object: SortObject exact (0x120).** `int lo = left_block, hi = blocks;` comes right after
  `p` (the original loads left_block before the stores). Object is now +0x70: ConnectFaces
  +0x20, CreateStrips +0x30, SetParameters +0x20.
  * CreateStrips: not ordinal-sensitive (64-name sweep at line 3). Moving the `nrec`/`cur`
    initialisers before the first `new` changes nothing.
    * The original saves ebx/ebp only after the early return, with `this` in esi and zero in
      edi. Ours has `this` in edi and zero in ebx.
  * SetParameters: the original's frame is 0x8c (ours 0x64).
    * The 0x48..0x50 zero triple sits directly before the corners at 0x54. So the corner
      array is probably `float c[5][3]` with the eye `{0,0,0}` first, and the edge vectors are
      `c[0] - c[i+1]`, folded to `fchs`.
    * In the original, the inlined VectorialProduct keeps `a` and e[2] on the x87 stack and only
      e[0..1] in memory, while `&a` is still compared ([esp+0x90]). Ours stores both arrays.
    * Not changed by any of: `c[5][3]`, non-inline static helpers, or calling Math's
      VectorialProduct/Normalize.
  * ConnectFaces: no change from direct `g->texCoords` indexing, `ro->face` for fb, swapped
    index operands, a `[3]` row type for uv, or a two-step a/b load.
* **Math (-0x10): unchanged.**
  * EvalY (0x100 against 0x130): the original keeps s and t in memory ([esp], [esp+4], frame
    0x10). n[0]/n[2] use `2 * (...)` (`fadd st,st`). y is `P*(t*t) + (s*s)*Q + R` with t*t and
    s*s computed first.
  * Our cl enregisters s/t through:
    * local arrays (size 2 or 4);
    * reference or pointer out-parameters of an inline helper;
    * every grouping of the y expression.
  * `#pragma optimize("p", on)` gives 0x130 but different code. Not adopted.
  * ComputeMeshNormals (+0x20) was not attempted.
* **Counts:** Runtime 39 -> 40. Everything else is unchanged (Load 21/23, Object 53/67, Math
  40/47).
* **Residue:** lib, no fillers, 320,208, with the helper's Kernel.cpp at +0x20.

### Session 2026-11-03 (Object / Kernel / Math sizes, second pass)

* **Kernel: exact (was +0x20).** Counts unchanged (182/201).
  * sRGBAController::Load (0xf0, exact; ratio 0.57 -> 0.92). The key array is read through
    `float *k = (float *)(data + 4)`, declared before the loop: `keyTimes[i] = k[i * 2]`,
    `color = *(unsigned int *)&k[i * 2 + 1]`. Our cl then keeps `i` in ebx and indexes
    `[esi + ebx*8 + 4]`, as the original does, and no longer strength-reduces `data + i*8`.
    * Left: the compare `MaxColor == 1.0f` is scheduled before the two key loads. The original
      interleaves them.
    * Writing the body in the order keyTimes, color, scale fixes that schedule, at ratio 0.955.
      But the reload block `mov esi,[data]` then gets its own `jmp` plus an aligned loop header,
      which makes it 0x100. Not ordinal-sensitive: a 32-point sweep before the function gave
      the same result every time.
  * sFloatArrayController::Reset (0x220, exact; ratio 0.85 -> 0.80). In both branches, `mid` is
    computed before the `frame[-2]` store. The original computes it after the store. With the
    original's order, our cl still forwards the stored scale through an `fst` temp instead of
    re-reading `[frame-8]` (0x230). None of these changed that:
    * `(lo + hi)`;
    * inv computed before the mid store;
    * a `float *hdr = (float *)frame - 2` alias;
    * `lo` reused as mid;
    * a reload through a recomputed frame pointer (0x240).
* **Object: +0x60 (was +0x70).** SetParameters is 0x4a0, against 0x490.
  * `float c[5][3]` with the eye `{0,0,0}` as row 0. The edges are now
    `VectorSub(a, c[0], c[i + 1]); VectorSub(e, c[0], c[((i + 1) & 3) + 1]);`, using a static
    inline in Object.cpp.
  * Passing the rows by reference gives the original's loop addressing: `lea esi,[c+..]` with
    `[esi-8]`, and `lea eax,[esp+eax*4+..]` for the second row. The `-` folds to `fchs`. Brace
    initialisers of `-c[i+1]` give the same size but index with `shl`.
  * VectorSub is not in KernelImpl_Object.h, because KernelImpl_D3D.h includes that header and
    so would carry it into the D3D TUs.
  * Left (frame 0x74 against 0x8c): the original scalar-replaces `a` (all three on the x87 stack;
    its slot next to `tmp` is never written) and `e[2]`, while still comparing `&a`. Ours stores
    both arrays. None of these changed that:
    * element assignments;
    * arrays at function scope;
    * a pointer-parameter cross product;
    * a 3-float struct;
    * a forced-inline `EdgePlane(r, c[0], c[i+1], c[j])` helper.
  * ConnectFaces and CreateStrips were not attempted this pass.
* **Math: -0x10 (unchanged).**
  * EvalY is still 0x100, against 0x130 (ratio 0.43 -> 0.49). The n tail is now
    `float nx = ...; (*n)[2] = ...; (*n)[0] = nx;` (the original computes the new n[2] first),
    with `2 * f` (fadd st,st).
  * s and t stay enregistered with all of these:
    * a Quat;
    * a struct with a constructor;
    * `tt`/`ss`/`a`/`b`/`c` locals;
    * four parenthesisations of y.
  * Probable cause: the original's y keeps tt, ss, A, B and C live on the x87 stack together,
    which leaves no room for s and t. Our cl forward-substitutes single-use temporaries and
    re-associates, so it never builds that tree.
  * ComputeMeshNormals (+0x20) was not attempted.
* **Counts:** unchanged (Kernel 182/201, Object 53/67, Math 40/47).
* **TU deltas** (lib, no fillers, with the D3D helper's concurrent edits):

  | TU | delta |
  |---|---|
  | Kernel | 0 |
  | Lights | -0x20 |
  | Math | -0x10 |
  | Object | +0x60 |
  | TEXMGR_dx | +0x20 |
  | tga | -0xc |

* **Residue:** 328,560.

### Session 2026-11-03 (D3D TUs: UploadSurface, ActivateLight, OTLENG)

* **OTLENG 66 -> 69/91.** Three new matches, plus one function down to 0 byte diffs. No
  construct here is FITTED.
  * **sGeometry::UpdateDrawList MATCH** (was 99%). The face code is split into named locals
    first: `int vtx = code & 3, face = code >> 2; v = faceIndices[face][vtx]; corner = face * 3
    + vtx;`.
    * This gives the original's `mov ecx,eax; sar eax,2; and ecx,3; lea ecx,[ecx+eax*2];
      lea edx,[eax+ecx]`.
    * The declaration order matters: `face, vtx` gives `lea edx,[eax+ecx*2]; add edx,ecx`.
    * Inline `code >> 2` / `code & 3` expressions, or a flat `[0][corner]` index, keep the
      `*3` lea.
  * **sOcclusionQuery::StopCounter MATCH** (was 81%), with Poll still matching. The original
    keeps the inlined Poll's dead return value in eax (`mov eax,[n]`; `mov eax,edx` after the
    setne). This needs Poll's result to merge in a local before the member store:
    `unsigned int r; if (hr == S_OK) r = n; else r = (hr == S_FALSE) ? 0xffffffff : 0;
    return result = r;`.
    * `return result = n;` on each path lets cl drop the value. StopCounter then uses
      edx/ecx.
    * `result = Poll();` in StopCounter adds stores.
  * **sPointSpriteGeometry::CreateDrawList MATCH** (69% in the matcher, 0.99 by instruction).
    `b->primCount = b->totalPrims = numVertices;` gives the original's single load for both
    stores (+0x18, then +0x10). The reverse chain swaps the stores.
  * **LineTo3D(float(&)[3], unsigned)**: the source said `> 0x3ff5`, the original is
    `cmp 0x3ff6; jl` (`>= 0x3ff6`, like LineTo2D). Now 0 byte diffs. The 4 reloc errors left
    are matcher data inference, as for ReleaseRenderTarget.
  * **Line numbers.** Poll grew by 3 lines, after the `#line 1686`. Every EngAlloc from there
    on is inlined (`call ebp` = malloc in the original), so no `__LINE__` value is visible.
* **ActivateLight: ratio unchanged (0.82), size still 0x340.** Register-normalized similarity
  went from 0.90 to 0.945.
  * The spot and directional cases now write the column straight into the light:
    `l->world.GetColumn(*(float (*)[3])&Lights[i].Direction, 1);`, then the `dir` reference
    for the negation and VectorInverseRotate.
  * The three integer stores now come before the first `fld [eax]`, with `lea eax,[...]`, as
    in the original. Before, GetColumn wrote through `dir`, and the scheduler put the first
    `fld` after the first store.
  * Left there: the temporaries' ecx/edx naming is swapped in all three blocks and in SetLight.
    Tried without change: a pos reference, `Lights + i`, `tr[0]`, dir declared first.
  * **The `&t->slot[i]` join (still open).** The original's found test is
    `cmp [edx+ebp+4],edi`. It recomputes `i<<4 + t` in the dirty branch (`mov esi,ebx; shl
    esi,4; add esi,ebp`) and again at the join (into ebp, ending t). Ours materializes
    `lea esi,[edx+ebp]` at the test and CSEs it into both. All of the following give
    byte-identical code:
    * `l == t->slot[i].light`;
    * index-only forms in the else branch, the tail, or both;
    * a function-scope `sLightSlot *s`;
    * a `bool found` flag;
    * `goto` into the else branch;
    * `t = (sLightTable *)&t->slot[i]` at the join;
    * `s = t->slot; s += i`.

    An extra `&& i != 9` costs 0x10.
* **UploadSurface: still open.** 19 more variants; the allocation (h in ebp, src passed in ebx)
  never moved, with the entry sequence identical in every one:
  * locals order: RECTs first, `f`/`bytes` first;
  * `stride *= bytes` before the RECTs;
  * one `int n` at function scope;
  * `sr` before `dr`, and RECT aggregate initializers;
  * an `end` local, and `q` declared outside the loop;
  * `h * stride`, and `h + y`;
  * a `size` local for the allocation;
  * `p` declared at the switch, with WriteSurface given `src`;
  * the WriteSurface test as a `< 0` block;
  * `register` on s/src;
  * `unsigned h`.

  The frame is 0x50 against 0x4c, because case 0's `n` is spilled. In the original, the case-5
  `n` shares `bytes`' slot at +0x10, and case 0's `n` sits in ecx.
* **Not moved:**
  * SetStageState: the original loads StageEnv and xors env into it, while ours copies env
    first. No change from xor operand order (either statement), `mask &` first, a `cur`/`x`
    local, or a ternary env (worse).
  * DeleteDrawList: the original keeps `e` in ebp and caches only `_msize` in a register.
    Ours caches `free` too and spills `e`. No change from an indexed loop, `e++` in the body,
    or swapped compares.
  * InitRenderStates (0.95 normalized): scattered scheduling and zero-register choices
    (ecx against eax), with no single cause.
  * LineTo2D: one `fsub` against `mov esi,imm` scheduling tie.
* **Counts:** 468 (Kernel 182/201, UserInput 6/6, Lights 39/42, Load 21/23, Object 53/67,
  Runtime 40/41, Math 40/47, OTLENG 69/91, TEXMGR 16/25, tga 2/3).
* **TU deltas** (lib, no fillers): Kernel 0, UserInput 0, Lights -0x20, Load 0, Math -0x10,
  Object +0x60, OTLENG 0, Runtime 0, TEXMGR +0x20, tga -0xc. All of this session's edits are
  size-neutral.
* **Residue:** lib, no fillers, 319,150. The relink reports the image as 462,848 bytes against
  458,752.

## Fitted, not recovered

These constructs were chosen only to steer our toolchain's codegen toward the original bytes.
They are not recovered source. Each is marked `// FITTED:` at its definition. Most stand in for
an inlining decision the original LTCG made under its whole-link budgets.

| construct | file | why |
|---|---|---|
| `__forceinline InitTransform` | KernelImpl_Load.h | stands in for `Transform3D::Init` inlined into sObject::Load, which our LTCG keeps out of line |
| `__forceinline NewTexture` | KernelImpl_Load.h | the return join keeps `t` in esi (CreateTexture, Answer case 3); plain `inline` is not inlined |
| `__declspec(noinline) TransformPoint` | Kernel.cpp / KernelImpl.h | keeps LowRender's call out of line |
| `noinline` UpdateLightColor, TouchLight | Lights.cpp | keeps the original's calls |
| CrossProduct's alias check as `p = r; if (...) p = tmp;` | Object.cpp (sCamera::SetParameters) | the inlined copy of Math's VectorialProduct, whose own body matches only in the ternary form. The if-form gives the original's `p = r` / `lea tmp` join and the ebp push in SetParameters (symdiff 950 -> 900, size unchanged) |
| radius read as `c[3]` off `float *c = geometry->center` | Lights.cpp (sConicLight::Affect) | the original addresses the radius as [centre+0xc] after `add edx,0x88`; `obj->geometry->radius` keeps the geometry base and costs 0x20 |
| `noinline` VectorialProduct, shiftright | Math.cpp | keeps the original's calls (SortObject) |
| `noinline ~sSector` | Object.cpp | keeps the original's calls |
| `__forceinline ColorBitsOf` | OTLENG_dx.CPP | Init3DEngine's movzx/merged store |
| `__forceinline BitsPerPixel` | TEXMGR_dx.CPP | inlined in Load/ReadSurface/WriteSurface |
| `noinline` GetTexture, MakeActive | TEXMGR_dx.CPP | keeps CreateTexture's and SetRenderTarget's calls |
| dead `int bpp = BitsPerPixel(desc.Format) >> 3;` | TEXMGR_dx.CPP (WriteSurface) | a bare `BitsPerPixel(desc.Format);` gets its search loop unrolled by 3 (+0x10); with the `>> 3` it stays rolled, as in the original |
| `__declspec(noinline) inline` scalar `operator delete` (DLL view) | Kernel.h | stands in for LTCG's decision to call `??3` out of line; its copy (EngFree inlined) folds into EngFree at 0x10001000. Replaces the `inline_depth(0)` form, which left a 0x10 `jmp EngFree` copy at 0x10001120 for d3dx9.lib |
| `#pragma comment(linker, "/include:??3@YAXPAX@Z")` | Kernel.cpp | link directive only, no code: stands in for d3dx9.lib's reference, so the D3DX-less matcher link keeps `??3` on the standard convention (without it, LTCG gives it a register convention and Kernel drops 182 -> 164) |
| `#line 66` after the .rdata tables | OTLENG_dx.CPP | layout only: the tables must be defined at the top of the file (rdata order, see Session 2026-11-03 (TEXMGR/OTLENG data)), and the directive keeps the EngAlloc `__LINE__` values |
| 12 comment lines where EngFree was defined (lines ~16-27) | Kernel.cpp | line-layout filler: EngFree moved to Math.cpp (codegen-recipes item 25); the comment lines keep Kernel.cpp's line count and every later `__LINE__` |
| one `inline FastFtoi` in KernelImpl.h instead of three static copies; six comment lines where each copy stood | KernelImpl.h; Math.cpp, Object.cpp, OTLENG_dx.CPP | inline budget: the two extra IL copies cost the whole-link budget (Session 2026-11-05 (LTCG inline budget)). The comment lines are line-layout filler that keeps each file's later `__LINE__` values |
| nine comment lines where Object.cpp's static `NormalizeInPlace` stood | Object.cpp (before sCamera::SetParameters) | SetParameters now calls Math's `Normalize`, which LTCG inlines there only (same bytes). The lines are line-layout filler |
| three comment lines in sTexture::Load's `case 1` (and `case 0` on one line after it) | TEXMGR_dx.CPP | layout only: the case order is recovered (block order), the comment lines keep the visible EngAlloc lines 190/200/208 |
| volatile read of `pixels` in the entry test (`!*(void * volatile *)&pixels`) | TEXMGR_dx.CPP (sTexture::Load) | the original loads `pixels` afresh at the entry test, the gliReadTGA argument and after ValidDim (no CSE). With the original UploadSurface convention, a plain read lets LTCG keep `pixels` in ebx and `flags` loses it (Load 2,291). With the volatile read Load is 1,638 and flags is back in ebx. The real source form is not known |
| `GEO_UV(g, set)` / `GEO_TC(g)` reads through `g` at every use, no `uv`/`tc` locals | Object.cpp (ConnectFaces) | stands in for typed `texCoords`/UV-set members. The per-use reads give `g` the reference count to win esi (codegen item 20), so LTCG passes it in eax and the k loop reloads `g->_unk_0x48`, as in the original (symdiff 315 -> 237, size unchanged) |

The DLL-view `noinline` in-class bodies of Kernel.h are recorded in codegen-recipes.md (item 1)
and follow the same rule.

**Answer case 3 (decision, 2026-11-03; revised later the same day).** The box copy was
`memcpy(box, d, 24)`: 2,545 differing bytes (63%), against 4,187 (40%) element-wise. That
measurement was made while the light case still cost +0x10. After the `sLight *l` fix, the
element-wise copy is byte-identical to the original's (`mov edx,[esi+1]; inc esi;
mov [ebx+0xb8],edx ...`). It gives Answer its exact size (60%), while memcpy leaves it 0xb
bytes short (38%). See Session 2026-11-03 (Load / Runtime / Object / Math sizes).

**ActivateLight / LowRender (open, 2026-11-03).**
* The original passes `l` in ecx and `on` in al; `t` (&LightTable, an immediate push), `tr` and
  `frame` go on the stack (ret 0xc). The call site is 0x10012efe.
* Our LTCG passes `t` in ecx and `l` on the stack, with the same `on` in al.
* No change to that choice from either of:
  * a slot pointer in the off branch;
  * `t` as the first parameter.
* The choice is LTCG's own register-parameter selection, still to be found. LowRender stays at
  80% until then.

**ActivateLight / LowRender: register choice found (2026-11-03).**
* LTCG's register parameter is not chosen by declaration order or use count. It follows the
  callee's own register allocation: the parameter the allocator puts in edi arrives in ecx.
* The body had two codegen differences from the original:
  * Phi was computed with a constant-folded `* (k*2)`. The original multiplies by k, then
    doubles with `fadd st,st`. The source is now `2 * (angle * k)`.
  * Range was an x87 store of the local `r`. The original copies the member as an integer move.
    The source is now `Range = l->range`.
* With both fixed, `l` gets edi, so it arrives in ecx as in the original. LowRender went
  80% -> 97%.
* ActivateLight itself is at 25% (from 40%). The original holds `t` in ebp from entry; ours
  reloads it.
* Lights is now +0x10 (Affect@sConicLight +0x20, ActivateLight -0x10). The overflow costs
  residue: lib with fillers is 347,579, against 331,910 before. Fix Affect@sConicLight next.

**Lights is +0x10 for now (2026-11-03): Affect@sConicLight is still +0x20, at 13%.**
* The original (frame 0xc) computes the object's centre in world space through a `center`
  pointer (`add edx,0x88`), z row first. It reuses the `obj` argument slot for one temporary.
  Ours uses a 0x1c frame.
* Tried without success:
  * the original's term orders (x/y/z rows; the light-frame dot products as d2, d1, d0) with a
    `float *c`: size 0x1c0 -> 0x1b0, still x first;
  * a forced-inline copy of TransformPoint's body: 0x1c0, frame unchanged.
* Lights' +0x10 overflow is why the lib residue rose to 347,579 after the ActivateLight fix. The
  next step is the original's local/temporary structure for Affect (its frame).
* **Affect@sConicLight, last attempt (2026-11-03).** As compositions of existing helpers:
  * TransformPoint + VectorInverseTransform: both stay calls (size 0x160);
  * VectorRotate + add + VectorInverseTransform: VectorRotate is not visible to Lights.

  VectorInverseTransform (Math 0x1000ab90) has exactly the original's second-half order (d2, d1, d0
  dot products), so the original probably inlined it plus a z-first point transform. Our LTCG
  does not inline them cross-module. Parked; a fitted forced-inline would be the remaining route.

**Lights pass (2026-11-03, later): Lights 39/42, TU -0x20 (was +0x10).**
* **Both Affects match.**
  * sConicLight::Affect (0x1a0, exact). World point as `v[2], v[0], v[1]` through `float *c`,
    then VectorInverseTransform's body written out (`x/y/z = v - t`, `p[i] = z*m[2][i] + y*m[1][i]
    + x*m[0][i]`). The radius is `c[3]` (FITTED, see the table). The tests are
    `if (p[1] >= r || p[1] + range + r < 0) return false;` (gives `test ah,1/je` and
    `test ah,5/jnp`). The last compare is `fabs(y)*y >= ((z*z + x*x) + y*y) * (fabs(k)*k)`.
  * sSphericalLight::Affect: `float *c`, in-place `v[i] -= world.t[i]`, rows written
    `(m[r][1]*c[1] + m[r][2]*c[2]) + m[r][0]*c[0] + t[r]`, `(v1*v1 + v2*v2) + v0*v0 <= r*r`.
  * **Rule: explicit parentheses steer cl's float term order.** Every permutation of
    `a*a + b*b + c*c` gave one order; `(a + b) + c` written with parentheses gives the
    original's. Parenthesizing a row that already matched broke a later fadd's operand order.
* **UpdateLightColor matches:** `float *d = s->light->diffuse; c.r = d[0]; ...` (the original's
  `add eax,0xcc`).
* **ActivateLight 25% -> 41% (ratio 0.68 -> 0.82), 0x340 against 0x351.** `dir` is now declared
  inside each case (the original recomputes `i*0x68` per case). With that, `t` is in ebp from
  entry and `i` in ebx, as in the original.
  * Still open:
    * the original never carries `&t->slot[i]` across the found/else join; ours keeps it in esi;
    * the column copy is scheduled before the negation (`fld [eax]` after all three int stores).
  * Tried without change: slot references or indexes in every block, `t->slot + i`, a
    D3DVECTOR reference, Direction fields, `*= -1`, hoisting `tr->m`.
  * Reading `t->slot[l->slot]` in the dirty branch also puts `t` in ebp, but reloads `l->slot`.
* **Object (+0x60) unchanged.** ConnectFaces: our LTCG hoists `g->_unk_0x48` out of the k loop,
  where the original reloads it. That costs `g` its register.
  * Tried without change: an inner loop over the two UV sets (stays rolled, 0x180), the found
    code inside the search loop, `do/while`, and the i/j update in the `for` header.
  * CreateStrips and SetParameters were not attempted.
* **Residues (lib):** 330,430 with no fillers; 329,423 with fillers (was 347,579).

**sRenderController slot 14's name (2026-11-03): decision, not renamed.**
* The original name is very likely `Render`:
  * CameraBehavior.act exports `?Render@CFollowPath@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z`, a
    dllexport override of slot 14;
  * sObject's own `Render` / `AfterRender` pair has the same signatures;
  * no original binary contains the string "BeforeRender".
* Kernel.h keeps `BeforeRender` for now:
  * the rename touches about 70 files in 15 projects;
  * 8 of them also define a separate `Render` (WaterObject, ListModelCtl, CameraManager, scene),
    so a class could end up with one function overriding two slots;
  * an "unrelated" header edit can flip symbol-ordinal ties (codegen-recipes 11).
* CameraBehavior keeps its FITTED `BeforeRender=Render` define.
* The rename should be done as one coordinated pass:
  1. check each of the 8 files for a class reaching both slots;
  2. rename;
  3. run header_guard plus every affected project's tests.

### Default-config rise explained (2026-11-03)

The default config (D3DX blob) went 307,216 -> 312,043. Three parts:
1. **Operator delete placement.** In default mode, link's ICF kept the `??3` section of the
   `??3`/EngFree pair, and /ORDER placed it at ??3's own slot (0x100010c0), not EngFree's
   0x10001000.
   * Fix: kernel.py now pins `??3@YAXPAX@Z` to 0x10001000 in `name_va`. The group is placed at
     EngFree's address in both modes.
   * 312,043 -> 311,692.
2. **A type mismatch stub.** `nActiveStages` was `signed char` in OTLENG (the original's movsx)
   but `unsigned char` in KernelImpl_Object.h / Object.cpp. The relink therefore stubbed
   `?nActiveStages@@3EA`.
   * Fix: both are now signed. 311,692 -> 311,174.
   * In ltcgmatch: 0x100110d0 now matches. sVertexProgram::Load and sPixelShader::Load flip to
     DIFF through the known matcher artifact (`_D3DXAssembleShader@28` inferred at a wrong
     address, 1 reloc error each).
3. **The rest is a shift artifact, not a regression.** The game code now ends 0x7e late, against
   0x6e at the 307,216 measurement. That moves the whole D3DX blob and all later data by a
   different amount, which changes how many bytes differ in those relocated regions.

Lib mode: 320,516 (320,047 before the stub fix); all-blob 410. The baseline was saved after a
clean run.

### ltcgmatch: D3DX names and stub size (2026-11-03)

* **The artifact** that flipped sVertexProgram::Load, sPixelShader::Load and Close3DEngine to
  DIFF came from two causes:
  1. ltcgmatch inferred `_D3DXAssembleShader@28` from relocations.
  2. Its unresolved-symbol stubs were 16 bytes each. Close3DEngine reads `sCamera::font`'s
     `textures[0]` field. `sCamera::font` is a stubbed data symbol, and that field offset
     landed in the next stub, `_D3DXAssembleShader@28`.
* **Fixes:**
  * Kernel's build.json has `known_symbols`: the four d3dx9.lib entry points located by
    libsyms.py, the same table as kernel.py's `D3DX_ENTRIES`. ltcgmatch treats them as
    authoritative.
  * ltcgmatch's stubs are now 0x1000 bytes each.
* **Result:** OTLENG 64 -> 66/91. All three functions match.

### Checkpoint, end of 2026-11-03

* **Counts: 468 total.**

  | TU | MATCH | delta (lib, no fillers) |
  |---|---|---|
  | Kernel | 182/201 | 0 |
  | UserInput | 6/6 | 0 |
  | Lights | 39/42 | -0x20 |
  | Load | 21/23 | 0 |
  | Object | 53/67 | +0x60 |
  | Runtime | 40/41 | 0 |
  | Math | 40/47 | -0x10 |
  | OTLENG_dx | 69/91 | 0 |
  | TEXMGR_dx | 16/25 | +0x20 |
  | tga | 2/3 | -0xc |

* **Residues rose although code improved.** Default 311,174 -> 319,150; lib 320,516 -> 328,383.
  * The game code now ends +0x44 (was +0x7e).
  * .data is 0x18d64 against the original's 0x18cbc (+0xa8; it was +0x10). .rdata is +0x20.
  * The rise is the data growth plus the different shift of the D3DX block. Next: find which
    new definitions grew .data. Candidates are the stage, texgen and blend tables defined in
    OTLENG, and Object's `sCamera::pool`/`bp` arrays.
* **Metric caveat.** The whole-image residue is dominated by how far the D3DX block and the data
  shift, so it no longer tracks code progress well. Use the per-TU size deltas and the MATCH
  counts alongside it.

### Shift-insensitive metric and the .data growth (2026-11-03)

* **tools/kernel_symdiff.py: the progress number from now on.** Report it together with the
  whole-image residue.
  * `code`: for every game function with a known original address (the reports' MATCH/DIFF
    bindings and aliases), the bytes of our copy, found by name in the relink map, that differ
    from the original at its own address, over the original's size.
  * `data`: the same per named item in G_RDATA/G_DATA, up to the next named item.
  * Relocation fields are masked on both sides: base-relocated dwords, and the rel32 operands of
    call/jmp/jcc.
  * header_guard prints it as `layout kernel symdiff` (info only).
  * Now: **code 19,008 bytes (546 functions), data 367 bytes (87 items).**
  * Biggest code items: CreateStrips 1,844, Answer 1,784, sGeometry::CreateDrawList 1,636,
    sTexture::Load 1,616, SetParameters 950, ComputeMeshNormals 937, gliReadTGA 886.
* **.data +0xa8: two tables lost their initializers.** `TexOpMap` and `DefMatColor` were declared
  without initializers, so they landed in .bss, but the original has them initialized in .data:
  * TexOpMap = {0,0,0,0,0,4,2,7,8,13,10,24,24,25,23, 0...};
  * DefMatColor = {0,0,0,1}.

  Both initializers are restored. That was a semantic bug, not only layout. .data now differs
  from the original's size by 0x10 (was 0xa8).
* **Data order still differs.** The relink map shows the compiled objects' .data/.bss items in
  LTCG's own order (OTLENG's globals interleaved differently). Reproducing the original data
  order is a separate task.

### Session 2026-11-03 (CreateStrips, Answer: shift-insensitive residue)

* **symdiff code: CreateStrips 1,844 -> 1,648, Answer 1,784 -> 666.** The total is 17,937 in
  this run; that number includes the D3D helper's concurrent TEXMGR edits (sTexture::Load
  1,616 -> 2,219), which are not part of this pass.
* **sGeometry::CreateStrips: exact size (0x9c0, was +0x30); ltcgmatch 18% -> 25%.**
  * The strip walk keeps the current record in a copy and walks `r` itself:
    `int cr = r; r = recs[cr].adj[e]; ... if (r != -1) { r = recs[r].slot; ...
    if (r == nrec - 1) r = cr; }`. The removal uses `recs[cr]` and `recs[p->face].slot = cr`,
    and the loop condition `while (r != -1)` now tests the new value in eax, as the original
    does (`cmp eax,-1; jne`). Before, a separate `nx` lived in esi plus a stack slot.
  * With that change the prologue matches: `this` is in esi, zero in edi, and ebx/ebp are saved
    after the early return.
  * Left: from the main `while`, the original keeps `start` in esi and `cur` in memory, with a
    fourth zero store (`[esp+0x48]`, the spilled start) before the first `new`. Ours keeps
    `this` and `cur` in registers. Everything after that point is a register permutation at
    the same offsets.
    * The original hoists `faceFlags[start]` into dl but reloads `faceFlags` in the run loop.
      A local `unsigned char` hoists both; `char` is a semantic change (movsx). Neither was
      kept.
    * No change from: `nrec`/`cur` declared before the first `new` (-13 bytes only), `start`
      at function scope, `j` at function scope, `*out++ = faceFlags[start]`, `*out++ = 0`,
      the run loop as `for`/`while`/condition forms, or a `for` around the `while`.
    * Not ordinal-sensitive: a typedef sweep at line 3 (0..23) gave 1,650 every time.
  * The two ConnectFaces calls still push five arguments; the original passes `g` in eax.
* **ConnectFaces (symdiff 315): no change.** Writing `g->_unk_0x48` without
  the `uv` local, `recs[other].face` for fb, or a counting-down k loop gave the same code.
* **cEngAnswer::Answer: exact size (0x1b30); ltcgmatch 60% -> 86%.** Three source changes:
  * **Light case:** the intensity is a `float intensity;` read as
    `intensity = *(float *)d++` in the switch's comma list, not `*(float *)&sub`. With the
    `sub` form our cl kept the value in ebp and spilled `g` to the stack. Now `g` stays in ebp,
    `i` in ebx and the intensity in the dead `sub` slot ([esp+0x4c]), as in the original.
    (cl reuses dead parameter homes as spill slots: `k` -> [esp+0x48], `proto` ->
    [esp+0x50].)
  * **Case 10, owner and o:** `owner` is the only variable found up front
    (`owner = 0; if (id[0] && id[1]) owner = ...`). Each object case reads
    `if (owner) o = owner; else if (!(o = ...FindBypID(id, 0))) return 0;`, and the 1000-series
    cases find into `o` (no `o2`), with `any:` falling back to `owner`. The original's copy
    `mov ebx,ebp` (o = owner) shows two variables, so `o` and the found object share ebx and
    `list` gets ebp, as in the original. Case 1002.. got the same form. Before, it read the
    uninitialised `o` once `o = owner` was gone (C4700).
  * **Case 10, proto:** `if (data[0x10]) proto = GlobalFind(id - 2); else proto = 0;`. This
    stores the 0 as an immediate in its own block, as the original does. The `proto = 0` initialiser
    is 1,590.
  * All three keep the `__LINE__` values (the edits are line-for-line; the `if (owner) ...
    else if` and `float intensity; sLight *l;` forms sit on one line each).
  * Left (most of the 666): block layout of `done:`. The original places it right after case
    7, and every other case jumps there with the vtable already loaded (`mov eax,[esi]` before
    the `push 0`s). Ours places it after case 1001, which falls into it. The other leftovers
    are the load order of two `mov edx,[eax+4]` / `mov ecx,[edi+0x2244]` pairs (ID words and
    list), one store-order swap and one `inc eax` placement.
* **Counts:** unchanged: Load 21/23, Object 53/67. Runtime shows 39/41 in this run. The extra DIFF is
  sHashTable::Find at 100% bytes with 1 reloc error, the known inferred-data artifact (ltcg.md).
* **TU deltas** (lib, no fillers): Kernel 0, UserInput 0, Lights -0x20, Load 0, Math -0x10,
  **Object +0x30** (was +0x60), OTLENG_dx 0, Runtime 0, TEXMGR_dx +0x10, tga -0xc.
* No construct in this pass is FITTED, and no header was changed.

### Session 2026-11-03 (D3D TUs: shift-insensitive residue)

Measured with `tools/kernel_symdiff.py` (positional, relocations masked). Code symdiff
19,008 -> 17,085 for the whole relink; that total includes the parallel Load/Object pass. The
D3D functions account for -609. Every edit below keeps its function's size, so the TU sizes
did not change.

| function | symdiff before | after | instruction ratio (cmp.py) |
|---|---|---|---|
| sGeometry::CreateDrawList 0x10015e50 | 1,636 | 1,276 | 0.72 -> 0.78 |
| sTexture::Load 0x10019910 | 1,616 | 1,530 | 0.63 -> 0.64 |
| gliReadTGA 0x1001bf50 | 886 | 722 | |
| WriteSurface 0x1001b6f0 | 740 | 741 | 0.49 -> 0.52 |
| UploadSurface 0x1001b4c0 | 403 | 403 (not attempted) | |

* **CreateDrawList.**
  * The last batch's flush passes `i * 3 - batch->startIndex` (i == numFaces after the loop),
    not `numFaces * 3`. The original reads i's slot there. This one change also moved the
    zero register: the first 0x280 bytes now match (1636 -> 1453).
  * `bool *used = 0; if (dynamic) {...}`, not an `else used = 0;` (1453 -> 1314).
  * The hash code uses `dl->stride` directly, with no `stride` local. cl CSEs it into a
    spilled temp, as in the original ([esp+0x54]).
  * `sDrawList::stride` is now `int` (KernelImpl_D3D.h). The original's j loop compares
    signed (`jle`/`jl`); with `unsigned` it was `jbe`/`jb`. No other function changed.
  * Left:
    * stack-slot assignment (nv/i, dl/vbuf/used/last swapped);
    * `mat` in ebx with a late spill;
    * `batch` copied to edx;
    * `h` spilled with `e` in a register in the hash probe (ours does the reverse);
    * OptimizeIndices' eax parameter (+1 byte per call site).
  * Tried without change: declaration order of i/n/prev, nv/mat/batch; nested source tests;
    `while` count loop; `mat` from a local; `unsigned` h; `VectorCopy` vs memcpy.
* **sTexture::Load.**
  * `__LINE__` values were one line late (0xbf/0xc9/0xd1 against the original's
    0xbe/0xc8/0xd0). The two comment lines above BitsPerPixel are now one line.
  * The switch's `case 1` comes before `case 0` (the original's block order:
    case 1, case 0, case 2, case 3). See the Fitted table for the comment lines.
  * `int n = (width = img->width) * (height = img->height);` gives the original's
    width-first imul.
  * `(texFormat & 0x80)` replaces `(signed char)texFormat < 0` at both sites. cl tests the
    byte's sign bit as `test al,al; jns`, the original's form; the signed compare gave `jge`.
  * **Lead, not kept:** case 3's loop as `memcpy(p, img->cmap + img->pixels[i] * 3, 3);
    p[3] = 0xff;` reproduces the original's loop exactly: word+byte copy through bp, and `p`
    spilled and reloaded after the inline memcpy. It also gives the original's 0x54 frame
    (ours is 0x58), and instruction ratio 0.63 -> 0.82, size 0xcf0 (original 0xcf4).
    * But it moves `pixels` into esi at the entry test (`push esi` early), a 2-byte shift
      that costs the positional metric: 1534 -> 2219.
    * Tried without moving that: index forms, `pixels == 0`, `dfmt` in the test, other
      EngFree spellings.
    * It is the probable original. The next step is the entry register.
  * Log2 is already called out of line at the same three sites as in the original.
  * Products such as `depth * bpp * Height * Width`, `width * bytes * height` and
    `width * depth * height` are canonicalized by cl. No source order or parenthesization
    changed their operand order.
* **gliReadTGA:** `height` computed before `width` gives the original's four pushes at entry
  and height in esi (886 -> 722).
  * Left: a 0x70 frame against 0x6c, and `bpp` cached in bl, where the original compares it
    from memory.
* **WriteSurface:** the format switch's cases are in the original's source order, read from
  its jump table: X1R5G5B5/A1R5G5B5, R5G6B5, X4R4G4B4/A4R4G4B4, L8/A8, A8R8G8B8/X8R8G8B8,
  R8G8B8, A8L8, A4L4, V8U8, Q8W8V8U8.
  * The block order now matches; positionally +1, because the prologue still differs.
  * The original pushes esi/edi only after LockRect and reloads y and s; ours keeps s, x, y
    and src in registers from entry. Its frame has one more slot (0x4c).
* **Counts:** unchanged (OTLENG 69/91, TEXMGR 16/25, tga 2/3); Runtime 39/41 is the known
  sHashTable::Find reloc artifact.
* **TU deltas:** the four edited functions keep their sizes (CreateDrawList 0x9e0, Load 0xd00,
  gliReadTGA 0x458, WriteSurface 0x450). TEXMGR is therefore +0x20, as at the checkpoint; the
  +0x10 above was probably measured while the memcpy lead was in the file.

**sHashTable::Find was a matcher artifact (2026-11-03).**
* The function was flagged DIFF: 0 byte diffs, 1 reloc error at offset 0x95.
* ltcgmatch's `reloc_fields` disassembled into the switch jump table at +0x90 and decoded a table
  byte 0xE8 as a call.
* Fix: rel32 candidates that overlap a base-relocated field are skipped. Runtime is back to
  40/41.

### Session 2026-11-03 (TEXMGR / tga: Load block order, gliReadTGA frame)

Positional symdiff (quick relink): sTexture::Load 1,534 -> 1,540; gliReadTGA 722, WriteSurface
740, UploadSurface 403 unchanged. Lib relink: code 16,744, data 367 (includes the parallel
Object/Math pass).
* **sTexture::Load, depth loop block order (kept).** The original lays out the loop body as:
  mip test (`je` to the !mip block, which comes last), cross / UploadMipChain, then
  `cmp dataFormat,3; je` to the grab loop, with the upload + D3DXFilterTexture block falling
  through. The source is now `if (mip) { if (cross) {...; continue;} else if (dataFormat != 3)
  {upload; filter} else {grab loop; continue;} } else {...}`. Instruction ratio 0.648 -> 0.688,
  default residue -7, positional +6 (stack slots still differ by the 0x58/0x54 frame). Line
  count kept (the grab loop's `if (w == 1) {...} else w >>= 1;` is on one line).
* **Load with the memcpy case 3 plus the new block order:** ratio 0.842, frame 0x54, but the
  entry `push esi` (pixels cached in esi until gliReadTGA) remains: positional 2,237.
  Tried without moving it: `p += 4` in the body (1,600, still esi), `c` local, `&cmap[...]`,
  `s = img->pixels` local, `pixels == 0 && !(...)`, nested test, `buf != (unsigned int *)pixels`,
  `buf = pixels` first in the else branch, `this->pixels` in the call, dfmt/d declaration swap.
  Only `memcpy(p, c, 3)` triggers it: byte-wise or `memcpy(p, c, 2)` copies keep the reload.
  The uncached reload is likely a callee-saved cost tie, not a source difference.
* **gliReadTGA: the 0x70 frame is a CSE.** cl reassociates `outbytes * height * width` to
  `(outbytes*width)*height` and keeps `outbytes*width` in a slot ([esp+0x54]) for the BGR loop
  end; the original computes `(outbytes*height)*width` and recomputes `outbytes*width` per row.
  The operand order follows assignment order of width/height, not declarations, parentheses,
  casts or `sizeof` factors. Assigning **width first** gives the original's 0x6c frame, no CSE,
  width in ebx for the whole function and bpp compared from memory, but cl then interleaves
  the four pushes into the entry block and puts height in edi (positional 886). Not kept.
  Entry perturbations tried with width first (rle/data/descriptor order, `* 256`, lo|hi,
  default first, `int rle = 0`): pushes stay interleaved.
* No construct in this pass is FITTED; no header changed.

### Session 2026-11-03 (Object / Math: shift-insensitive residue, second pass)

* **symdiff code 17,089 -> 17,045** (lib relink, data 367). Only SetParameters changed: 950 -> 900.
  CreateStrips stays 1,648, ComputeMeshNormals 937, RayIntersect 725, ConnectFaces 315.
* **SetParameters (900, size 0x4a0 unchanged).** The CrossProduct alias check is
  `float tmp[3], *p = r; if (&r == &a || &r == &b) p = tmp;` (FITTED, see the table). This gives
  the original's join (`mov eax,p` / `lea eax,tmp`) and pushes ebp.
  * Left: the frame is 0x74 against 0x8c, so almost every [esp+x] displacement differs. The
    original scalar-replaces `a` and `e`: `a` is all on x87, e[0..1] are in their home, e[2] is
    on x87. It still compares `&a` and `&e`. Removing the alias check makes our cl
    scalar-replace both (frame 0x64), so the address compare is what exposes them in ours.
  * No change from: `&r[0] == &a[0]`; a separate `else if`; an if/else with a block-local tmp;
    a/e declared at function scope or anywhere before the loop (the frame stays 0x74: cl packs
    them with the dead pn/pf); Math's VectorialProduct/Normalize inlined by LTCG (identical code).
  * `(float)h` converted after the first FastFtoi (`float fh` declared after viewportLeft)
    reproduces the original's head order (fild h after the first ftoi). It costs 42 positional
    bytes while the frame differs, so it was not kept. Try it again once the frame is 0x8c.
  * The p[3] sum order does not change with any operand permutation.
* **CreateStrips: the `start` form is right, but grows the function by 0x20. Not kept.**
  * `int nrec = 0, start = 0, cur = 0;` before the first `new`, and
    `for (; start < numFaces; start = cur)`, give the original's `mov esi,[start]` before the loop
    and `mov esi,[cur]; cmp esi,numFaces` at the bottom. The pre-loop code then matches except
    for slot numbers: 1,648 -> 1,347.
  * But the function becomes 0x9e0 (+0x20). In the default relink that pushes the image 0x1000
    past the original (residue 319,114 > 315,000), and the lib relink's whole-image residue
    went from 308,104 to 328,269. Every variant with a `start` variable is 0x9e0:
    `while ((start = cur) < ...)`, `for (int start = 0; ...)`. The size comes from three things:
    * ConnectFaces' fifth push (+9);
    * the e-selection block of the strip walk (+12);
    * the import caching of `_msize`/`free` in the tail, which neither form has (+20).
    It is worth adopting once ConnectFaces gets `g` in eax.
* **ConnectFaces: g in a register not reached.** A helper for the UV test (inline or
  forceinline), `g` as the last parameter, `g->texCoords` indexed directly, and a member
  function (`this` arrives in ecx and is spilled) all leave `g` on the stack. The original keeps
  g in esi and does not hoist `g->_unk_0x48` out of the k loop. Ours hoists it.
* **ComputeMeshNormals (937): frame 0x54 against 0x3c.** The original computes `db`, `da` up
  front: db on x87, az/ax/da in memory at [esp+0x40..0x48]. It keeps `maxd` in memory and
  reloads `n[i][1]` in `d`. Ours forward-substitutes da/db into the denominator and keeps maxd on
  x87. No change from separate declarations, `(da + db)`, or `d > maxd` (`maxd <= d`: -2, not
  kept).
* **RayIntersect (725): not attempted beyond a look.** The frame is 0x24 against 0x2c. The disc
  tests branch with the opposite parity (`jp`/`jne` against our `jnp`/`je`). The early
  `return 0` shares the epilogue in the original; ours duplicates it.
* No header changed. Counts unchanged. TU sizes unchanged (net source edit: SetParameters only).

**Default-config image +0x1000: .reloc reserve (2026-11-04).**
* After the restart, test_relink_kernel's default bound failed: 319,107, and the image was
  462,848 bytes against 458,752.
* The cause is not the interrupted edits; the helpers verified their files. The default
  (blob-D3DX) link still gave the d3dx blob the full RELOC_BALLAST (3,639). Meanwhile the
  compiled /GL objects now bring the game's own discarded COMDATs: the 214 relocations
  RELOC_BALLAST_LIB stands for in lib mode. .reloc grew to 0x611c, past a file-alignment page.
* Fix: in blob mode with compiled TUs, the blob carries RELOC_BALLAST - RELOC_BALLAST_LIB.
  .reloc is now 0x5f70, against the original's 0x5f8a, and the image size matches.
* Default residue: 292,714 (the test measures by file offset and gave 319,107 before).

**ltcgmatch `reloc_fields`, refined (2026-11-04).** The first jump-table fix skipped any decoded
call overlapping an already-recorded field, including earlier rel32 fields. That dropped two
sh3sim matches. The rule is now: skip a rel32 operand only when it overlaps a base-relocated
(dir32) field. sh3sim_ltcg passes again, and Kernel's counts are unchanged.

**Client-view opt-in `KERNEL_IMPLICIT_SCONTROLLER_DTOR` (2026-11-03).** Kernel.h's client view
normally declares `virtual ~sController();`. With this macro (set only by SH3Sim/build.json) it
omits the declaration, so the destructor is implicit and inline, as in the DLL view. Direct
subclasses' `??_G` then call `~sRefTarget` themselves, as SH3Sim.act's do. The DLL view
(`KERNEL_EXPORTS`) is untouched. See ENGINE_HEADERS.md and the same pattern as
`KERNEL_INLINE_AUTOPOINTER_COPY`.

### Session 2026-11-04 (Object / Math: register ranks, codegen item 20)

Positional symdiff, lib relink with every TU compiled: **code 17,302 -> 17,162** (both runs
include the D3D helper's TEXMGR state at the time, sTexture::Load 2,291). Only three functions
changed: ConnectFaces 315 -> 237, ComputeMeshNormals 937 -> 873, CreateStrips 1,648 -> 1,650.
Counts unchanged (469; Object 53/67, Math 40/47); ConnectFaces 23% -> 41%.

* **ConnectFaces (0x1000d900): g in eax, solved by item 20 (kept, FITTED).**
  * Calibration: 1 or 2 dummy reads of `g` (`sObject::sFrame += g->numVertices`, distinct
    fields) change nothing; 4 give the original's `mov esi,eax`, and LTCG then passes g in
    eax. The rule of item 14 extends: **the parameter the callee keeps in esi for the whole
    function arrives in eax** (edi -> ecx as before).
  * Source form: the UV sets and texture coordinates are read through `g` at every use, with no
    `uv`/`tc` locals (`GEO_UV(g, set)`, `GEO_TC(g)` macros above the function). That is
    about +4 IL references to `g`. Result: g in esi, frame and size as the original (0x1c0),
    the k loop reloads `[esi+0x48]` like the original, and the call sites in CreateStrips now
    load `this` into eax.
  * Left: `face` is in ebp for the whole function (unsplit), where the original keeps it in edi
    and reloads it from its home after the `a` temp clobbers edi. So ours ranks
    g > fa > (fa[i] temp) > face, the original g > face > fa > fb. The original's `fb` lives in
    the dead `other` home; ours puts it in `face`'s home. +2 dummy references to `face` make it
    outrank `g` (and LTCG passes it in a register); +1 changes nothing. The original's split
    `face` sits between these, and no source form was found. Tried without change: `recs[other].face`
    for fb, no `ro`, `fb` in the final store (226, but the original reads `ro->face`),
    `i + face*3`, separate `a`/`b` declarations; worse: `g->faceIndices[...]` without `fa`/`pb`.
* **CreateStrips: the `start` form now gives 883 -> 835, still +0x10 (0x9d0). Not kept.**
  * With g in eax the fifth push is gone. `int nrec = 0, start = 0, cur = 0;` before the first
    `new` (the `if` on one line keeps line 336) gives the original's three zero stores before the
    first `new` (848).
  * The e selection as `recs[r].adj[e]` with the constant `e` (instead of `adj[1]`/`adj[2]`)
    gives the original's `lea ecx,[r*3]; shl ecx,1; cmp [ebp+ecx*4+0xc]` (r*6 index) shape and
    removes the e-selection growth (845).
  * `int cr = r;` *before* the face read gives the original's `mov ebx,eax` (cr in ebx) and the
    kept `r*24` offset for `&recs[cr]` (835).
  * What remains of the size is the tail: the original caches `free` in esi and `_msize` in edi
    over the two inlined `delete[]`s and the result's EngAlloc (+20 bytes in ours, `call [imp]`
    each time). No tail form changed that: `size` before the deletes, recs before vfaces, `int
    size`. The function ends at 0x9c9 against the original's 0x9b4; 9 bytes over the 0x9c0 slot.
  * In the strip walk the original loads `out` into esi at the loop top and keeps -1 in edi;
    ours keeps -1 in esi and reloads `out` per use. Dummy `out` references (1..3) do not flip it.
  * Without the `start` form, the e-selection and `cr` changes alone give nothing (1,646..1,837).
* **ComputeMeshNormals: `unsigned short *fc = f[face];` (kept). 937 -> 873, size 0x573 -> 0x538
  (the original is 0x55e: now 0x20 under instead of 0x20 over; tusize books it in the
  Object range, +0x30 -> +0x10).** With fewer
  references `f` drops out of ebx: `malloc` is cached in a register (as the original, which uses
  ebp; ours ebx, with adj in ebp: the adj / malloc-temp pair is swapped). A dummy `adj` reference
  disturbs other ranks first. Still open: the original keeps `i` and `maxd` in memory (i in
  tol's dead home) and computes db/da up front (frame 0x54 against 0x3c). Tried without change:
  a `den` local, da/db declared outside the loop, `(da + db)`, `db + da + ...`.
* **SetParameters (905): frame found, not kept.** Moving the two `*(Quat *)&FLD(...) = pn/pf`
  stores after the loop gives the original's 0x8c frame (pn/pf then stay live, so a/e/tmp no
  longer share their slots), but costs +0x20 and 937 positional. The original stores them before
  the loop (`lea eax,[ecx+0x1b0]` during the 0x100 division) yet keeps the 0x8c frame. Stores
  before the 0x100 line, after it or after x/y: frame stays 0x74 (927..947).
* **RayIntersect (725): early tests.** The original sends all four rejections to one return
  block at the end (`mov eax,edx`: `hit` is kept in edx, not propagated as an immediate), with
  `test ah,1; jne` / `test ah,5; jp`. Splitting the `||` chain into `if`s gives 710 but inlines two
  return blocks; not kept. `!(disc >= 0)` forms: no change.
* **TU deltas** (tusize on the lib relink): Kernel 0, UserInput 0, Lights 0, Load 0, Math 0,
  **Object +0x10 (was +0x30)**, OTLENG 0, Runtime 0, TEXMGR -0x10 (was -0x30: its start moves
  down 0x20 while tga stays pinned; no TEXMGR code changed), tga -0xc. Image end unchanged.

### Session 2026-11-04 (D3D TUs: item 20 on the register permutations)

No source change kept; TEXMGR_dx.CPP, tga.cpp and Lights.cpp are as before. Lib relink symdiff
code 16,824 with these files unchanged (it includes the parallel Object/Math pass).

* **UploadSurface: the convention is solved, but Load regresses. Not kept.**
  * The original's `mov edi,ebp` (q = src) comes *before* the EngAlloc call, so q is a
    callee-saved value. Declaring `unsigned char *q = src;` before the allocation in case 0
    and case 5 (`unsigned char *d = p = new(...)` on the next line, `#line 710`) gives the
    original's allocation: w esi, s edi (reloaded after the loops), stride ebx, src ebp, h in
    memory. src is passed on the stack again, and every caller pushes six arguments.
  * With `unsigned char *p = src;` declared just before the switch (WriteSurface given
    `src`), UploadSurface goes 403 -> 98, sTexture::Update 101 -> 0, and the frame is 0x4c.
    Left: `stride*h` and `stride*bytes` take their operands in the other order (no spelling
    changed it, and neither did an ordinal sweep).
  * UploadMipChain then spills src. `if (level) src += w * bytes; else src += skip;` (two
    definitions plus two uses, item 20) puts src back in ebx: 111 -> 18. Left: LTCG maps
    eax/ecx/edx to h/w/src, where the original maps them to src/h/w.
  * **But sTexture::Load goes 1,497 -> 2,241.** In the new convention our Load caches
    `pixels` in ebx from the entry test to the else branch's `buf = pixels`, across the
    ValidDim calls. flags loses ebx everywhere, the `done:` block moves to the end, and the
    function shrinks by 0x60. The net is +248, so nothing was kept. The patch is the lead for
    Load: the original Load was compiled against this convention.
  * No change in Load from: `pixels == 0`, a nested test, the end compare spelling,
    `this->pixels`, flags declared first, `buf = pixels` before `height = depth * height`,
    `height *= depth`, or the memcpy case 3. +1..4 volatile references to flags were also
    tried.
* **ActivateLight (354): not moved.** UpdateLightColor takes s in esi, and the original keeps
  the join's s in ebp (`mov esi,ebp` before the call). Ours hoists `lea esi,[edx+ebp]` into
  the found test. The hoist stays even when the dirty branch does not use `&t->slot[i]`
  (an inline `RefreshSlot(l, t, i)`; LTCG did not inline it), so it is the join's address,
  partially redundant with the else branch's s. `t->slot + i` changes nothing.
* **gliReadTGA (722): not moved.** With width first (the original's operand order and frame),
  +1..4 volatile references to height, width or rle leave the entry the same: height in edi,
  the zero in ecx, the pushes interleaved. The original's zero sits in edi across the entry
  and the inline malloc.
* **WriteSurface (741): calibration only.** One volatile reference to `row` in the row loop
  gives the original's s in ebx and x in ebp, but src and y still load at entry, so the pushes
  stay early (735). No source form was found.

### Checkpoint 2026-11-04 (register-rank model, item 20)

| measure | value |
|---|---|
| symdiff code | 16,824 |
| symdiff data | 444 |
| lib mode | 273,931 |
| default | 293,705 |
| all-blob | 410 |
| MATCH count | 469 |

* ConnectFaces gets `g` in eax (237, from 315). The rule extends codegen-recipes item 14: the
  parameter the callee keeps in esi throughout arrives in eax.
* ComputeMeshNormals: 873, from 937, via an `fc` local.
* **UploadSurface:** the original convention is reproduced (`q = src` declared before the
  EngAlloc).
  * UploadSurface goes 403 -> 98, Update 101 -> 0, UploadMipChain 111 -> 18.
  * Not kept: sTexture::Load regresses 1,497 -> 2,241 under the new convention, because pixels
    takes ebx.
  * The patch is saved at the r2 scratch `TEXMGR_dx.CPP.wip3`, to retry once Load's allocation
    is understood.
* header_guard `--save` now refuses when any test FAILs (`--force` overrides).
  * Two save runs had recorded transient FAILs.
  * The baseline saved at this checkpoint holds test_relink_sh3collisions_src as FAIL. That is
    another agent's in-progress Utils import. Re-save once it is clean.

**Data symdiff 367 -> 444: a metric artifact, not a table error (2026-11-04).**
* kernel_symdiff measured each data item up to the next *original* named item. Once DefMatColor
  got its initializer and moved into .data, its window took in the unrelated neighbours that
  follow it in our (LTCG) data order.
* The data extent is now also bounded by our own copy's extent: the next symbol in our map.
* Data symdiff is now **112** (86 items). The tables are right: TexOpMap and DefMatColor equal
  the original byte for byte.
* What remains is neighbour packing from the different data order, e.g. bZWriteEnabled followed
  by another bool, where the original has 3 bytes of padding and an int -1.

### Session 2026-11-04 (Object: CreateStrips tail, SetParameters, RayIntersect)

Nothing was kept. Object.cpp is byte-identical to the known-good text; symdiff is unchanged at
16,824 code / 112 data. Leads, for the next attempt:

* **CreateStrips.**
  * The tail's import caching (`free`/`_msize` in esi/edi over the two inlined `delete[]`s and
    EngAlloc) needs about one more IL reference to `free`; a dummy reference calibrates this
    (codegen-recipes item 20). No natural source form has been found yet.
  * Separately, the strip walk costs +13: `out` is reloaded per use instead of being held in esi,
    with -1 held in edi.
* **SetParameters.** `Quat pl[2]` gives the original's 0x8c frame, but the function grows by
  +0x10. The rest is cl's scalar replacement of `a`.
* **RayIntersect.** Only the original's tail was dumped. All four rejections go to one end block,
  `mov eax,edx`.

The helper's dumps and scripts are in the scratchpad `u2\` folder: `o_cs.txt`, `o_sp.txt`,
`o_ri.txt` and `lead.py`.

### Session 2026-11-03 (LTCG .data order, codegen-recipes item 23)

* **Rule:** see codegen-recipes item 23. Under /GL, .data is one merged main block (definition
  order, objects in link order), then the statically evaluated dynamic objects, then the
  function-local statics (reverse creation per object). .bss: all uninitialised groups, then all
  explicit-zero groups.
* **Applied (definitions moved only, `__LINE__`s of every EngAlloc kept):**
  * OTLENG_dx: main .data reordered to the original (PSMode, Banner, FontX, ColorBits/DepthBits/
    ColorMask/fMaxPointSize, TexOpMap, bDepthTest, StripNext, PresentParams, ArgSource, MaxColor,
    nCullMode, bZWriteEnabled, LineColor, FuncMap .. ScanPos, FVF tables, BumpEnvTSS). The six
    class statics were dcarves; OTLENG now defines them, so those carves are no longer built.
    TSSType .. EnvPresets (SetStageState, declared in reverse), TmpColor (ActivateMaterial),
    TexGenTCI (EnableTexGen), DefMatColor (InitRenderStates, just before its first use) are
    function-local statics.
  * TEXMGR_dx: TexFormatTable (sTexture::Load), PixelFormatBytes (ReadSurface), ScaleFormats
    (ScaleImage) are function-local statics.
  * Math: rotIdx, matAxis, nextAxis, nextCorner are function-local statics (0x10069380).
* **Result:** residue 273,931 -> 273,325; symdiff code 16,871 -> 16,861, data 112 -> 67 (same
  report set). ltcgmatch counts unchanged. The stored TEXMGR report said 17/25, but a run on the
  untouched sources already gives 16/25 (ReadSurface: 5-byte register tie).
* **Open:** FrameCount 0x100685ac is a zero in the original's main .data (ours: .bss), a 4-byte
  hole. The .bss order is the hash walk of the *original* names (exported ones such as pD3D /
  pD3DDevice are adjacent in the original but far apart in bucket order, so those were probably
  `= 0` definitions). This can't be fixed by reordering; it needs renames (clorder.solve) or
  `= 0` initialisers.

### Session 2026-11-03 (.bss order: `= 0` test, hash renames)

* **FrameCount 0x100685ac is TexOpMap[63].** `static int FrameCount = 0;` lands in .bss whether
  defined in place or between TexOpMap and bDepthTest: cl puts every all-zero initialiser in
  .bss, /GL included (also checked `(int)0.0`, `1 - 1`, `{0}`, extern-first; only a
  `#pragma data_seg(".data")` puts it in .data, as a separate section). The table is indexed
  `TexOpMap[env & 0x3f]`, so it has 64 entries and the "FrameCount = 1" at the end of
  Init3DEngine is `TexOpMap[63] = D3DTOP_DISABLE`. Applied: `int TexOpMap[64]`, the FrameCount
  definition removed (a comment line keeps the line numbers). No other game .data item of the
  original is in our .bss (every relocated .data operand of the name-matched functions paired).
* **Zero items under /GL, measured on the relink:** `sRuntimeClass::list = 0` and
  `sRuntimeInstance::bindlist = 0` land after TEXMGR's uninitialised group (the last one) and
  before LightTable (dyn). So the .bss order is all uninitialised groups, then all zero groups,
  then the dyn objects (item 23).
* **The original's .bss is in definition order, not hash order.** The exported class statics are
  listed in address order in exports.tsv, and their buckets are not monotone (sCamera:
  fGlobalTransparencyFactor 434, pool 611, bp 295, poolpos 216, ...; Runtime list 932, bindlist
  1015, globallist 916 = Runtime.cpp's definition order; TEXMGR maxdimensions .. bS3TCCompression
  = TEXMGR_dx's definition order). OTLENG runs such as StencilFunc .. StencilPass, StageLodBias /
  StageTFactor / StageEnv, PrimVB .. PrimLock are consecutive in the original too. Together with
  the rule above (the zero groups follow every uninitialised group), the evidence is that the
  original defined its globals with `= 0` / `= NULL`: the whole game .bss up to 0x1007769d is the
  zero groups (Lights 0x1006ba48, Math, Object 0x1006c5b4, OTLENG 0x100771f8, Runtime 0x10077678,
  TEXMGR 0x10077684), then the dyn objects (LightTable 0x100776a0, stdmat, sCamera::font, ...).
  sInput::Input (0x1007750c), WriteMessage and allocsize (0x10077510/18) sit inside OTLENG's
  block, so the original defined them in OTLENG_dx (or in a TU linked right there).
  0x10077890-0x10077cac (after the dyn objects) is probably function-local statics.
* **Renames can't reproduce that.** The hash order is fixed for exported names, and those are
  out of order in Object, OTLENG, Runtime and TEXMGR. Renames also can't move items across
  objects. The only TU that renames fix completely is Lights (applied, table below). Math
  (seed, sintab) is already in order. Load has only dyn objects. Kernel and tga have no .bss.
* **To do (not applied, outside the session's scope):** `= 0` on every .bss global, definitions
  in original address order, and Input / WriteMessage / allocsize / the sCamera, sGeometry,
  sMaterial etc. class statics (now dcarves) defined in OTLENG_dx's zero block. The layout also
  needs work: the dcarved class statics are non-/GL data, so they sit at the front of .bss.
  Our main .data also starts 0xc bytes late (PSMode 0x1006815c instead of 0x10068150), before any
  OTLENG item, so TexOpMap[64] moves the rest of the block to +0x10 and the whole-image residue
  rises by 47 bytes (shift only).

| old name | new name | address | why |
|---|---|---|---|
| LightDirty (Lights.cpp static) | bLightDirty | 0x1006ba68 | bucket 291 sorted before lParam (457); needs > MaterialSourceCache (701): 926 |
| Lights (Lights.cpp static) | DeviceLights | 0x1006ba70 | bucket 37; needs > bLightDirty (926): 941 |

Both are marked `name recovered by hash (cl-data-order), not attested` in Lights.cpp. If the
`= 0` route is taken, definition order already gives this order, so any names work.
* **Result:** residue 273,325 -> 273,373 (TexOpMap +47, renames +1; .data/.bss shift only),
  symdiff code 16,861 -> 16,861, data 67 -> 63. ltcgmatch counts unchanged.

**Layout: main .data started 0xc late (2026-11-04).**
* **Cause.** The korder piece always referenced the late-CRT aliases (`__klate_*`). That loaded
  seccook.obj in pass 1, so its .data (`___security_cookie`) landed in front of the LTCG game
  data, at 0x100680b0.
* **Fix.** The aliases are now referenced only when not every game TU is compiled
  (`ALL_COMPILED`). With all TUs /GL, LTCG code generation pulls seccook, as in the original.
  * The cookie is now after G_DATA, at 0x1006964c (original 0x10069640).
  * PSMode is now 4 late instead of 0xc.
  * Symdiff unchanged: 16,861 / 63.
* **Still open: per-object padding of the main block.** In the original each object's
  main-block contribution starts 16-aligned; ours are packed.
  * Lights' MaterialSource ends at 0x100680cc and Load's worldID starts at 0x100680d0.
  * Load ends at 0x100680dc and the next object starts at 0x100680e0.
  * So the original's per-module .data sections kept 16-byte alignment in the merged LTCG
    block. Why ours doesn't is open; candidates are section alignment, or each object's first
    item.

### Session 2026-11-04 (.bss: `= 0` definitions in original address order)

* **Applied.** Every compiled .bss global of the zero region (0x1006ba48-0x1007769d) has an explicit
  zero initialiser (`= 0`, `= { 0 }`, an enum cast for enums), and the definitions of each object
  are in original address order:
  * Lights: lParam, MaterialSourceCache, LightDirty, Lights.
  * Math: sintab.
  * Object: one block 0x1006c5b4-0x100771f7 (fGlobalTransparencyFactor, pool, bp, poolpos, blocks,
    left_block, Frame*, fog*, sVertexProgram::VertexProgramsList, FrameRenderControllers,
    nRenderControllers 0x100771cc, rtp).
  * OTLENG_dx: one block 0x100771f8-0x10077677 near the top of the file (before `#line 66`, so
    no `__LINE__` moves; removed lines further down are blank). sPrimVertex moved up with it.
  * Runtime, TEXMGR: already in order, `= 0` added.
* **Moved definitions** (each removed from its old TU): sInput::Input (UserInput), WriteMessage and
  allocsize (Object), Math's `seed` (0x10077514: RandomSeed writes it; now a global, Math.cpp has
  an `extern`) into OTLENG's block. The class statics that were dcarves are defined at their
  original positions: fGlobalTransparencyFactor, fog*, VertexProgramsList in Object's block,
  sGeometry/sObject/sMaterial/sPixelShader/sCamera/sPointSpriteGeometry statics in OTLENG's block.
  sCamera::font (0x100777e8, a dynamic object) is the only data carve left in .bss.
* **Address fixes found by pairing .bss operands** of the name-matched functions (original target
  vs relinked target):
  * SavedHeight is 0x10077268 and SavedWidth 0x1007726c, StencilMaskR 0x1007727c and StencilRef
    0x10077280 (the old comments had each pair swapped).
  * `VSConst_77344` was FogModeState and `bCaps_77509` was bBlendFunc: Init3DEngine's stores
    (0x10011053, 0x10010fd9) hit the same addresses that the readers use. The duplicates are
    removed, and Init3DEngine stores to FogModeState / bBlendFunc.
* **Hash renames are moot.** The Lights renames of the previous session (bLightDirty, DeviceLights,
  "recovered by hash") are reverted to LightDirty / Lights. Under `= 0` the order is decided by
  definition order, not by the front-end hash.
* **Result:** whole-image residue 273,373 -> 273,075, symdiff code 16,861 -> 16,835, data 63 -> 63.
  ltcgmatch: Kernel 182 -> 184, OTLENG 69 -> 71, others unchanged.
  * After the change the whole zero region pairs at one delta (+0x78), except:
    * Lights is +0x74, because Lights[8] is 8-aligned.
    * TEXMGR's bGenericCompression / bS3TCCompression are at +0x6c. The original has 12 unknown,
      unreferenced bytes at 0x10077690-0x1007769b.
    * The SwapSrcRect fields read by a struct copy differ in scheduling (code, not layout).
* **Still open:**
  * The tail after the dynamic objects is not placed: TexFlipMatrix, TexGenPlanes and TexGenMatrix
    (D3DXMATRIX has a constructor, so these are dynamic), RenderDepth, PSVersion / VSVersion,
    bObjectLit and NullTextureSlot. They are left uninitialised, so they sit in the front
    (uninitialised) group. In the original, the scalars among them come after Tex (0x10077b78),
    so they are probably function-local statics.
  * Main .data: Math.cpp's `nextQ[3] = {1, 2, 0}` sits in our main block between axisPair and
    fDefMinRenderDim (0x10068130, 12 bytes). The original's main block has no such item.
    Together with the two missing 4-byte pads (0x100680cc, 0x100680dc), that gives the
    remaining +4 of PSMode.
* **Correction (same day): the "16-aligned per object" theory does not hold.** Object's block
  starts at 0x10068138, so the two 4-byte pads (0x100680cc, 0x100680dc) are more likely per-item
  alignment.
* **PSMode's remaining +4** = -8 (the two missing pads) + 12: Math.cpp's
  `static int nextQ[3] = {1,2,0}` sits at 0x10068130, but the original's main block has no such
  item. It is probably a function-local static in the original.

### Session 2026-11-05 (.data pads, nextQ, the .bss tail, sCamera::font)

* **LTCG item alignment** (measured with /GL scratch links): a .data/.bss item of 64 bytes or more
  is 8-aligned.
  * int[15] is not; int[16], int[6][3] and a 72-byte struct are.
  * Smaller arrays and structs are 4-aligned: StripNext, PresentParams and ArgSource sit at
    4 mod 8.
  * A `double` is 8-aligned.
* **Main .data pads.**
  * 0x100680dc is axisOrder's 8-alignment (72 bytes).
  * 0x100680cc is MaterialSource's 4th entry: `DWORD MaterialSource[4] = {MATERIAL, COLOR1,
    COLOR2}`.
  * Math's `nextQ[3]` did not exist in the original: nothing references it, and Math's locals
    region 0x10069380-0x100693e7 is fully taken by nextCorner, nextAxis, matAxis and rotIdx.
  * Main .data 0x100680a0-0x10068160 is now byte-identical.
* **Dynamic group order inside OTLENG** follows cl-data-order.md: reverse walk, and an item is
  visited at the lower of its name bucket and its `$S` bucket. This holds for the D3DXMATRIX
  objects as well.
  * TexFlipMatrix is reached early through its `$S` bucket (about 328).
  * The invented name TexGenPlanes became **TexGenPlaneMatrices**. This name was recovered by
    hash and is not attested; it is marked as such in the source.
  * The order is now Flip, Planes, Matrix, LineMaterial, as in the original.
* **.bss after the dynamic objects** (measured on the relink): `= 0` function-local statics
  first, then uninitialised locals, then dynamic locals with their guard at their function's
  place. The original tail, in order:
  * RenderDepth: `static int RenderDepth = 0` in LowRender;
  * bDefault: `= false`, in SetPointSpriteStates;
  * PSVersion/VSVersion: GetEngineCaps locals;
  * Default and its guard;
  * bObjectLit: a LowRender local;
  * NullTextureSlot: a local of cEngAnswer::Answer, its only user. The KernelImpl_Load.h extern
    was removed.

  All offsets from Tex match.
* **sCamera::font is defined in Object.cpp.** The original's Object `$E` at 0x10047980 constructs
  0x100777e8 as `sMaterial(0xffffffff,0,0,0,0,0x40,0,0)` and registers dtor thunk 0x10047a70.
  * .CRT$XCU now has 8 slots, and the data carve is gone.
  * .bss pairs at +0x0, except the tail after TEXMGR's 12 unknown bytes at 0x10077690, which is
    -8.
* **Results:**

  | measure | before | after |
  |---|---|---|
  | lib residue | 273,075 | 272,109 |
  | symdiff code | 16,835 | 16,835 |
  | symdiff data | 63 | 63 |
  | game .data diffs | 1,124 | 46 |

  * The residue was 271,874 before the font was defined. The font adds 235, all of it .reloc
    churn from a CRT drift that was already there: +8 around 0x10047806, before .text$yc.
  * Only TEXMGR's table at 0x10069590 is left in the game .data diffs.
  * ltcgmatch counts are unchanged.
* **Open:** TEXMGR's 12 unreferenced bytes at 0x10077690, and the CRT +8 drift.

**The CRT +8 drift was an extra import (2026-11-05).**
* The lib-mode image imported `??2@YAPAXI@Z` (plain operator new) from MSVCR71, giving 94
  imports against the original's 93. Its 6-byte thunk sat at 0x10047804, among the CRT code.
* d3dx9.lib calls plain `operator new`. The original binds those calls to the game's copy, which
  ICF folds with EngAlloc at 0x1000c5b0. The compiled sources only defined the file/line form.
* Fix: Object.cpp defines `void *operator new(unsigned int size) { return EngAlloc(size, 0, 0); }`
  on the existing line 23, so the line count is unchanged. It folds with EngAlloc.
* Lib-mode residue 272,109 -> **231,149**. Symdiff (16,835 / 63) and the counts are unchanged.

**Shift sweep (2026-11-05).** The tool is scratchpad `shiftprof.py`: every map symbol with a
known original address, printed wherever (ours - original) changes.
* **Game code ended 0xc early, so the d3d9 thunk, all of D3DX and everything after it were
  shifted.**
  * The TU-start fillers do not converge: they move ICF survivors and LTCG placement, and
    oscillate over the 6 trials.
  * The layout now does one final pass after the filler loop: when the thunk lands early, the
    last TU's filler grows by the difference.
  * The thunk is now at 0x1001c3b4. Lib-mode residue 231,149 -> **135,427**.
  * In default mode the game code ends 4 late. That is an overflow; fillers cannot absorb it.
* **Remaining shift sources, in image order:**
  1. D3DX ICF survivors (sse/sse2 twins, ccodec Encode/Decode, d3dxmath quaternions).
  2. The order of Kernel.obj's COMDAT vftables in G_RDATA (0x10055b34-): ours is LTCG's own
     order, scrambled against the original.
  3. Code size per TU (Object +0x60 and so on). This is absorbed by fillers in the measurement
     build only.

**Numbers, labelled (2026-11-05).**
* **Measurement build:** the "kernel compiled lib" residue (135,427) is measured *with per-TU
  fillers and the end pin*. It is not the residue of a link without fillers. The real target is
  a filler-free link.
* **Shift-free number:** report `kernel_symdiff.py` alongside it. That is currently code 16,835 /
  data 63.
* **MATCH total: 472.**

  | TU | MATCH |
  |---|---|
  | Kernel | 184 |
  | UserInput | 6 |
  | Lights | 39 |
  | Load | 21 |
  | Object | 53 |
  | Runtime | 40 |
  | Math | 40 |
  | OTLENG | 71 |
  | TEXMGR | 16 |
  | tga | 2 |

  Earlier reports' "469" was a stale sum.
* The shift tool is now `re/tools/kernel_shiftprof.py`.

**vftable order in G_RDATA (2026-11-05): not a source property; no fix yet.**
* Within a /GL object the vftables come out in the order of the c1xx heap addresses of their
  class tags (codegen-recipes item 24). That order depends on the build paths and the TMP
  length, and the original's is not reproducible from source.
* The original orders, from the exports:
  * **Kernel.obj:** sPixelShader, sCamera, sHashTable, sStdIDFinder, sRGBAController,
    sVertexProgram, sQuatController, sSectorAlignedBox, sAutoPointer, sRenderController,
    sOcclusionQuery, sSector, sRuntimeClass, sVectorController, sKeyController,
    sStdNameFinder, sAutoList, sByteController, sVirtual, sAssocTable,
    sTransform3DController, sFloatController, sFloatArrayController.
  * **Lights:** sLight, sAmbientLight, sConicLight, sParallelLight, sSphericalLight.
  * **Load:** sCloneRequest@cEngAnswer, cEngAnswer, cAnswer.
  * **Object:** sMaterial, sGeometry, sObject, sPointSpriteGeometry.
* **Tried in the layout: listing the `??_7` COMDATs in /ORDER.** link then puts ordered COMDATs
  at the front of .rdata, at 0x10048190, before the imports' data. Residue 135,427 -> 166,134.
  Reverted.
* **Remaining options:**
  * a post-link reorder of the vftable block, which would need relocation fixups;
  * reproducing the original build path and TMP lengths, the cltmp.py mechanism;
  * accepting the residue.
* **Also open in this region:**
  * the "Memory OK" literal: the original has it at the head of Object.obj's .rdata
    (0x10056190);
  * our vftable block starting 8 early (0x10055b2c).

**Wrong float constant found through a .rdata shift (2026-11-05).**
* The d3dx9 .rdata was 8 bytes short from about 0x1004e934 (ccodec's constants).
* Cause: our sFloatArrayController::Reset used `1.0f / 65535.0f` (0x37800080). The original uses
  `1.0f / 65534.0f` (0x37800100), which is in the game's own .rdata at 0x10056a54.
  * Our game object defined `__real@37800080`, so d3dx9's copy of that COMDAT (0x1004e6f0) was
    dropped.
  * The matchers mask relocation fields, so this value bug was invisible to them.
* Fixed. Lib-mode residue (measurement build) 135,427 -> **119,461**. Symdiff is unchanged.
* New tool: `re/tools/kernel_constcheck.py <relinked dll>`. For each function, it compares the
  values of the `__real@` constants loaded at the same offset in both copies.
  * Its 4 remaining hits are operand-order differences in DIFF functions, not wrong values.
  * It only sees functions whose offsets line up, so also watch the `__real@` set in .rdata
    shifts.
* Tried and reverted: moving Reset's `frame[-2]` store before `mid` (the original's fmul order).
  It costs +0x10 in size.

### Session 2026-11-05 (first-object code carves: sTextureManager, sMaterial, sGeometry)

With all ten TUs /GL (lib mode) the relink had 16 code carves in the first object's range. All
of them are now identified:

| address | function | now |
|---|---|---|
| 0x10001330 | `??_I` vector dtor iterator | already compiled (Kernel.obj); carve is a layout artefact, see below |
| 0x10001f70 | sTextureManager ctor | Kernel.h DLL-view inline, Kernel.obj (DIFF 98%) |
| 0x10002030 | sTextureManager dtor (`voidTex->DeleteMe()`, `jmp [eax+0x28]`) | DLL-view inline, MATCH |
| 0x10002070 | sMaterial::Clone | DLL-view inline, MATCH |
| 0x100020b0 | sMaterial::GetClassID (6) | DLL-view inline, MATCH |
| 0x100020c0 | sMaterial::IsKindOf | DLL-view inline, MATCH |
| 0x100020f0 | sMaterial::GetColor (`*c = colorQ`) | DLL-view inline, MATCH |
| 0x10002110 | sMaterial::SetGlobalPixelShader | DLL-view inline, MATCH |
| 0x100022a0 | sGeometry::GetClassID (7) | DLL-view inline, MATCH |
| 0x100022b0 | sGeometry::IsKindOf | DLL-view inline, MATCH |
| 0x100022e0 | sGeometry::Clone | DLL-view inline, MATCH |
| 0x100024a0 | sObject::Clone | still carved (see the LTCG flip) |
| 0x10003400 | sPointSpriteGeometry::GetClassID (0x1f) | still carved |
| 0x10003410 | sPointSpriteGeometry::IsKindOf | still carved |
| 0x10003440 | sPointSpriteGeometry::Clone | still carved |
| 0x10006a50 | `??_H` vector ctor iterator | already compiled (Lights.obj); layout artefact |

* **Clone** is `return new(__FILE__, __LINE__) X(*this);`, as for the controllers: EngAlloc
  inlined (malloc, _msize, allocsize), copy ctor called out of line.
* **IsKindOf** of sMaterial, sGeometry and sPointSpriteGeometry test sRefTarget's IDs directly
  (6/7/0x1f, then 5, 4, 2, 1). sPointSpriteGeometry's skips sGeometry's 7.
* **sTextureManager's ctor** is
  `voidTex = new sTexture("VoidTexture", 0, 0, 0, 0, 0, 0, 0, 0, 0, false); voidTex->refcount = 1;
  restoreCallback = 0;`, with TEXMGR_dx's sTexture ctor (0x10019610) inlined by LTCG
  (depth 1, name copied with an inlined EngAlloc of 0xc). Our LTCG inlines it too. The only
  difference: the original's inlined copy stores pixels, width, height, dataFormat; ours keeps the
  out-of-line order pixels, dataFormat, width, height (3 bytes). Not fixed.
* The VoidTexture literal now comes from Kernel.obj and lands at 0x10055f70, its original
  address; its data carve is gone.
* ltcgmatch: Kernel 184 -> 193 (10 new annotations at the end of Kernel.cpp, so the controllers'
  `__LINE__` values stay). Total 472 -> 481.

**The LTCG flip: sObject::Clone and sPointSpriteGeometry's three are not written.** Emitting any
of them (in-class, out-of-class after sOcclusionQuery, or as `inline` definitions in Kernel.cpp;
sPointSpriteGeometry's GetClassID/IsKindOf alone are enough, so is sObject::Clone alone) changes
LTCG's inlining far away. The result was always exactly the same: symdiff code 16,835 -> 19,377.
* sKeyController's ctor is no longer inlined into the six derived controller ctors.
* sAutoList::Sweep is no longer inlined into sRefTarget::SweepSubObjects' second loop.
* FindByID is no longer inlined in CreateClones. Rotate is inlined there instead.
* sObject::Load +1,001, ~sGeometry +411.

A typedef (ordinal shift) or a dummy exported inline function at the top of Kernel.h do not
trigger it. It looks like a global inlining budget that the ABC set leaves just under the limit.
If so, our LTCG inlines more somewhere else than the original did, and the original's budget had
room for these four. Not resolved; they stay carved.

**??_I / ??_H carves are layout artefacts.** Both functions are compiled (Kernel.obj and
Lights.obj) and placed at their original addresses. Their carves are created only because no
report names 0x10001330/0x10006a50 (they are not annotated: the game code inlines them and only
d3dx9.lib calls them, so ltcgmatch's scratch link drops them). The carves are then unreferenced
and dropped by /OPT:REF. Layout need: in lib mode, add `D3DX_SHARED_CODE` to `va_names`.

**The "rb" data carve is a layout artefact too.** cServer.obj (a blob) references 0x1005615c,
Load.obj's `??_C@_02JDPG@rb?$AA@`. The layout strips `??_C@` names from `va_names`, so the
reference gets a carve. Layout need: bind that reference to the literal's name. Then the
vftable block would start at 0x10055b34, as in the original.
The `__real@` data carves (0x100569b0...) are listed but never linked: nothing references them.

**Residue.** The measurement-build residue rose 119,461 -> 188,141. Symdiff is 16,838 (was
16,835 over 546 functions; now 556 functions, the +3 is the sTextureManager ctor). The rise is
placement only:
* The D3DX 1-byte `ret` ICF group (CNode::Print, ~CTokenize, ...) changed survivor and now sits at
  0x10024754 instead of 0x10035b40. That shifts 0x10024754-0x10035b40 by one byte (about 45 KB).
* .rdata after the Kernel block is +8 (0x10056000-0x1005e000, about 25 KB). Before, the two
  4-byte data carves at the head of G_RDATA happened to compensate for "Memory OK" in Kernel.obj's
  .rdata (the original has it in Object.obj's). The real VoidTexture is 12 bytes.
Neither is a code property of the new functions.

**Layout follow-ups to the first-object carves (2026-11-05).**
* `??_H`/`??_I` (D3DX_SHARED_CODE) are named in lib mode, so no inert carve is made. Compiled
  objects define both.
* With every TU compiled, `??_C@` literal names are kept, except the CRT's `""`. The reports'
  literal names pass through again. cServer.obj's reference to `"rb"` now binds to Load's
  literal, and its 4-byte data carve at the head of G_RDATA is gone.
* Lib-mode residue (measurement build) 188,141 -> **146,015**. That is above the earlier 119,461
  because of the D3DX `ret`-group ICF flip and the "Memory OK" +8 the helper describes.
* Symdiff code 16,838 (556 functions), data 63. All-blob 410. Default 275,861.
* Open: sObject::Clone and sPointSpriteGeometry's three functions are still carved. Writing them
  flips an LTCG inlining budget (+2,542 symdiff).

### Session 2026-11-05 ("Memory OK": EngFree is defined in Math.cpp)

* **Rule** (codegen-recipes item 25, scratch /GL links): a string literal of a function that LTCG
  inlines into many objects goes to the .rdata block of the object that *defines* the function.
  It does not go to the first or last referencing object, or to the first out-of-line copy. Inside
  that block it follows item 16, and an object's vftables always come before its literals.
* **The original's "Memory OK" (0x10056190)** follows Load's `.\Load.cpp` (0x10056184) and comes
  before sMaterial's vftable (0x1005619c), so it is not Object's. It is the whole block of the
  object between Load and Object: Math (link position 5; no other .rdata).
* **Applied.** EngFree is defined at the end of Math.cpp (with its own `<stdlib.h>`/`<malloc.h>`
  there, so no earlier line moves). Kernel.cpp's definition is replaced by the same number of
  comment lines, so its `__LINE__` values stay.
  * Code is unchanged. Math's out-of-line EngFree is ICF-folded with Kernel.obj's scalar
    `operator delete` (EngFree inlined) at 0x10001000. The map shows `??3` (Kernel.obj) and
    `EngFree` (Math.obj) both there.
  * The "Memory OK" literal is now at 0x10056190 (Math.obj), and Load's block is +0 up to it.
* **ltcgmatch side effect, fixed.** In the scratch link (TU order ... Object Runtime Math OTLENG),
  the 12 bytes now sit right in front of OTLENG's block. They changed the 8-alignment padding in
  front of OTLENG's 64-byte `static const D3DMATRIX Identity` (0x10056448).
  * The matcher had bound that unnamed static as `"Incompatible 3D engine version"+0xd0`. The
    offset became +0xd4, so BeginLines (0 byte diffs) went to DIFF, and the OTLENG count fell to 70.
  * Identity is now `extern const`, so the map names it and it is bound by name. Its position in
    the file-scope block is unchanged (item 16 treats static and extern alike), and the relink puts
    it at 0x10056448 as before.
* **Results:**

  | measure | before | after |
  |---|---|---|
  | lib residue (measurement build) | 146,015 | 114,642 |
  | symdiff code | 16,838 | 16,838 |
  | symdiff data | 63 (87 items) | 49 (88 items; Identity now named) |
  | ltcgmatch total | 481 | 481 |
  | Kernel / Math | 193 / 40 | 192 / 41 (EngFree's annotation moved with it) |

  test_relink_kernel: 8 passed, 1 xfailed.
* **Still open in G_RDATA** (kernel_shiftprof):
  * Kernel.obj's block is -4 at VoidTexture, from the vftable order (item 24).
  * Object's block is -4 from Font (0x10056274 against 0x10056278).
  * OTLENG is +0 from DataFormatBytes.

**Identity linkage (2026-11-05).** Identity is back to `static const`. It had been made
`extern const` only so that the map would name it. That change was reverted, because nothing in
the original shows the linkage.

The cause was ltcgmatch's address inference instead. It bound an unnamed static that follows a
string literal as `literal + delta`, and the delta changes with alignment padding. ltcgmatch now
treats a reference past the end of a literal as an unnamed static, the same way as in .data/.bss
(it only checks consistency per scratch address). BeginLines matches with the static, and the
total is still 481.

**Object's -4 at "Font" is the vftable order, not a missing item (2026-11-05).**
* In the original, sObject's vftable (0x44 = 68 bytes, so 8-aligned by the item-alignment rule)
  follows sGeometry's 13-slot vftable. That leaves a 4-byte zero pad at 0x100561fc.
* Ours orders the four Object vftables differently (codegen-recipes item 24, not a source
  property). The pad falls elsewhere, and "Font" ends up 4 early.
* Nothing to fix in source.

### Session 2026-11-05 (LTCG inline budget)

**Mechanism.** The flip is a whole-link threshold on the amount of IL, not a count of inline
decisions and not one wrong inlining decision.
* **Tool.** Scratch driver `ib.py`: compile the ten TUs /GL (build.json flags), link with
  `ltcgmatch.link`, and dump per-function size, call targets and masked bytes; then diff two
  builds. One build takes about 20 s, and the flip reproduces exactly as in the relink.
* **Probe.** A forced-include header adds exported dummy functions to one TU. The *margin* is
  the largest number of tiny probes (`int f(int a) { return a * k + 7; }`) that leaves the link
  unflipped.
* **The 2026-11-05 tree had margin 0.** One more tiny exported function anywhere flips: in
  Math, Lights, Kernel or tga, in any TU. The flip set is always the same: the sKeyController
  ctor, Sweep, CreateClones/Load (FindByID/Rotate/Init), and the `delete[]` in ~sGeometry.
* **What counts.** Every live IL function counts, weighted by its size:
  * a 20-statement function costs far more than a tiny one;
  * data, unreferenced functions and typedefs cost nothing;
  * a helper that LTCG inlines everywhere still costs its own body;
  * removing two of sTexture's header inlines gave margin back.
* **Large removals change nothing else.** Removing ComputeMeshNormals gives margin 64, and no
  other inlining decision moves. There is no second threshold nearby, so the original only had
  to sit at or below the same limit.
* **The real budget is one c2 switch.** It can be steered with
  `link /d2:-inlT<n>` and `-inlS<n>` (c2.dll's option table also has `-inlcrmax`, `-inlfcsw`,
  `-inlld`, `-inld`, `-isize`). These values never reproduce the default exactly, so they are
  diagnostic only.

**Inlining differences against the original.** A per-function call-target comparison of the
original and the relink found no real differences, for every known function (`callcmp.py`).
The 34 reported first differ only in naming: ICF aliases, and CRT helpers unnamed in the
original. Three remain after naming is fixed, and none is an inlining difference:
* ComputeValue@sQuatController: the report's size is short. Both images call QuatToMatrix.
* CreateStrips and DeleteDrawList: register-cached import calls.

So ours inlines exactly what the original inlines. The excess budget is IL that the original
did not have: decomp helpers. The ones removed here:
* the three static `FastFtoi` copies (Math, Object, OTLENG) are now one header inline in
  KernelImpl.h: +2 probe units;
* Object.cpp's static `NormalizeInPlace` (a copy of Math's Normalize) is gone. SetParameters
  calls `Normalize`, and LTCG inlines it there and nowhere else, byte-identical: +5 units.

Rejected:
* writing FastInvSqrt, DotProduct or SafeAcos out at their single call sites. This also gains
  margin, but FastNormalize and Reflect change bytes, and the SafeAcos form costs budget.
* inlining DisableSlot into ResetLightSlots: no gain.
* replacing CrossProduct with Math's VectorialProduct (without noinline): only SetParameters
  inlines it, but the ternary body changes SetParameters' bytes (the FITTED if-form).

**Applied.**
* Margin went from 0 to 8. The four first-object functions cost 7 units: PSG GetClassID and
  IsKindOf 3, the two Clones about 4. With them the margin is **1**, so any new IL can flip it
  again. The next candidates are the remaining single-use helpers.
* The four are Kernel.h DLL-view in-class bodies, like the other first-object inlines, and are
  annotated at the end of Kernel.cpp (`sObject::Clone` 0x100024a0,
  `sPointSpriteGeometry::GetClassID/IsKindOf/Clone` 0x10003400/0x10003410/0x10003440). All four
  MATCH, and the relink has no code carves.

**Results.**

| measure | before | after |
|---|---|---|
| symdiff code | 16,838 (556 functions) | 16,838 (560 functions) |
| symdiff data | 63 | 63 |
| code carves | 4 | 0 |
| ltcgmatch total | 481 (Kernel 192) | 485 (Kernel 196) |
| lib residue (measurement build) | 114,642 | 216,467 |

**The residue rise is placement only.** Function extents are identical: `mapsz.py` compares
the two maps. Three causes:
* The new COMDATs change link's ICF survivor of the controllers' `??_E` group. That is
  RGBA's copy instead of Byte's (link710-icf.md: survivors depend on the whole COMDAT list),
  so the group moves from 0x10003990 to after sVectorController's Clone.
* The layout's TU-start fillers then settle on Math 48 instead of 40 plus tga 12. The game
  code ends 4 bytes late (thunk 0x1001c3b8), which shifts D3DX (+100 KB of residue).
* The Kernel.h edit reorders the COMDAT vftable block (codegen-recipes item 24, about 1 KB).
  Defining the four functions as out-of-class `inline` in Kernel.cpp keeps the block order
  (215,468), but that would be a FITTED placement, so it was not kept.

Layout needs (not made):
* pin the `??_E` ICF group by its original address;
* or let the end filler absorb an excess of less than 16 bytes.

**Measurement build after the last carves (2026-11-05).**
* The lib-mode residue is 216,467: the game code ends 4 bytes late (thunk at 0x1001c3b8), which
  shifts all of D3DX.
* Cause: the four new first-object functions change which copy of the controllers' `??_E` ICF
  group survives. The group moves, and the TU-start fillers settle differently.
* The end-pin pass now also trims an excess of less than 16 bytes from the fillers. That has no
  effect here, because the next function's 16-byte alignment absorbs the trim.
* Remaining layout option: pin the `??_E` ICF group to its original address.
* Shift-free numbers: symdiff code 16,838 (560 functions), data 63. MATCH total 485. Code carves:
  none.

**Inline-budget guard (2026-11-05).** `test_relink_kernel.TestKernelInlineBudget` relinks with
all ten TUs /GL and the real d3dx9.lib, then asserts kernel_symdiff code <= 17,100. The measured
value is 16,838; a budget flip adds about 2,500. The test runs in header_guard's test pass, so a
shared-header or Kernel edit that trips the margin-1 budget fails there.

**`??_E` group pinned; game-code end pinned exactly (2026-11-05).**
* layouts/kernel.py `report_names()` now also takes the ICF aliases a MATCH report lists, so
  every member of the controllers' `??_E` group knows its original address. The group is placed
  at 0x10003990 again; before, Byte's and Float's `??_E` had no address and dragged it forward.
* End pin when the game code ends late (TEXMGR overflows by +0x20 from UploadSurface, tga is
  -0xc):
  * cut a whole 16-byte step from the nearest filler that has one;
  * give the remainder to tga's filler.
  * The d3d9 thunk is back at 0x1001c3b4.
* Measurement build 216,467 -> **160,756**. Symdiff is unchanged (16,838 / 63).
* Remaining shift sources are D3DX ICF survivors: ctokenize -6/-5 (0x100244a2-0x1002cfb5) and
  ccodec -0x1b (0x1002e297-0x10032290), plus the sse/sse2 twins. Then the vftable order
  (item 24).

**D3DX ICF survivors: captured and explained; no layout lever (2026-11-05).**

**Capture.**
* Tool: scratch `icf\icfdump.py`, a dbghook on link at 0x449019/0x44901f. In a node, +0x14 is
  the COMDAT name and +0x20 the record; the record's +0x18 points to the module, whose name is at
  +8.
* Lib mode has 2,914 `.text` nodes, in this order:
  * K.fillers (3);
  * the d3dx9.lib members in load order, then libjpeg/zlib, then the CRT;
  * the 696 LTCG game COMDATs, as one " CIL module" block near the end;
  * secchk/seccinit.
* The model is exact here:
  * `crt_qsort` reproduces all 5 real sorts.
  * linkicf with the real d3dx9.lib contents reproduces every D3DX survivor.
  * Every group is decided in sort 0.

**Wrong survivors (ours -> original).** The other 16 D3DX groups are right.

| group (nrel, size) | ours | original | shift |
|---|---|---|---|
| d3dxmath (3,182) | Vec4Normalize | QuaternionNormalize | -0xb6 at 0x1001e5f6 |
| `ret` group | ~CTokenize | CNodeValue::Print | -6 -> -5 at 0x1002474f, back to +0 at 0x100360c7 |
| (0,6) | ??0CLockVolume | ??0CTAlloc | -6 at 0x100244a2 |
| ccodec ??_G (2,28) | A8R3G3B2 | ??_GCCodec | -0x1b at 0x1002e297 |
| PlaneNormalize | sse | sse2 | |
| MatrixMultiplyTranspose | sse | sse2 | |
| MatrixDeterminant | sse2 | sse | -0x10b at 0x1003c02d |

**Cause.** The survivor is whichever member the unstable qsort puts first, and that depends on
the rank pattern of every key in the array. Ours differs from the original's in four ways:
* the measurement fillers;
* **cServer:** in the original it is a /Gy library member loaded after D3DX, with 9 COMDATs:
  (2,38) (5,170) (6,315) (0,17) (1,45) (3,45) (14,616) (7,272) (2,97). Our blob has none;
* 47 game functions whose keys differ from the original's;
* 101 game COMDATs with no original address.

**Tried; none reproduces the original.**
* Original keys, no fillers, plus cServer's COMDATs: 2/7.
* One dead COMDAT at the array front: best 5/7.
* About 172k random fits with 1-3 dead COMDATs: best 7/7 with 4 other groups moved.
* /ORDER: moves the d3d9 thunk.
* Fragility: one changed game key re-rolls up to 14 D3DX groups.

**Decision.** No layout lever. These survivors follow once the game COMDAT set and the cServer
object are exact.

**Follow-up.** cServer/cAnswer (0x10046d60-0x100473e2, now a blob) is a non-LTCG /O2 library
object. Decompiling it as its own /Gy-compiled object gives its 9 COMDATs, and it is a
self-contained next TU.

**cServer/cAnswer compiled (2026-11-04).** `Kernel\cServer\cServer.cpp`, with its own build.json
(`/O2 /MD /W3 /Gy`, no /GL, no /GS) and its own `cServer.h`.
* sh3match 8/9.
  * Poll is a DIFF at 52%. Only the return-false tails differ: the original keeps the fail block's
    epilogue separate, while the early returns share listen's epilogue.
  * Connect matches only with C-style locals at the top of the function.
* **No /GS:** it would put a cookie on the `sockaddr_in` locals.
* **No Kernel.h include:** each exported class's `??_E` would reference operator delete[] from a
  native object. That removes LTCG's custom convention for 0x10001060, and symdiff goes
  16,838 -> 19,389.
* **Layout:** compile_plain() builds cServer.obj and links it as the `cserver` library member, in
  place of N_SECTIONS.
  * This applies only when some TU is compiled; the all-blob harness keeps the blob (410).
  * The 9 COMDATs land at their original addresses.
* **Numbers:**

  | measure | before | after |
  |---|---|---|
  | lib measurement build | 160,756 | 133,692 |
  | default | 109,348 | 109,675 |

  Symdiff is unchanged at 16,838 / 63.
* **D3DX survivors after the change:**
  * d3dxmath and ctokenize now come out right.
  * The ccodec shift remains.
  * MatrixDeterminant (sse/sse2) is now worse.

**Poll tails (2026-11-04, second pass): still DIFF at 52%.**
* **How the tail is laid out.** The return-false paths (select-fail, socket-fail, listen) share
  one block. cl lays that block out after whichever of its predecessors comes last in flow
  order.
* **With our control flow:**
  * the fail block is last, so it gets the shared epilogue (`sock = -1` before the pops);
  * listen gets a copied epilogue.
* **With the `sock != -1` branch first in source:**
  * the tails come out exactly like the original's;
  * but the function layout is inverted (15%).
* **Returning a non-constant from the fail block** (`return connected`) separates the tail and
  gives 93%, but it reloads the flag, so it is not the original. Every constant 0 that cl can
  fold merges again.
* **Byte-identical to the current output:** a result local, an error flag, a trailing shared
  return, a `done:` label, an `if (0)` block, and bool/int/__forceinline helpers.
* **Open:** the original's control flow differs from ours somewhere, or its fail return value is
  not a constant when the optimizer runs.
* The variant harness was a scratch script (`poll_try.py`, not kept).

## Logic audit of the non-matching functions (2026-11-04)

**Method.** `re/tools/kernel_audit.py <relinked Kernel.dll> [--only VA|name] [--verbose] [--sbs]`
(new, in the repo). For every reported function whose relinked copy differs from the original
(kernel_symdiff's masked compare), it compares five fingerprints of the two disassemblies:
* call targets in order: imports (also through a register-cached import), our map names, and
  the original resolved through the reports;
* conditional branch kinds in order, plus the x87 compare mnemonics;
* immediates, with stack adjustments excluded;
* displacements off a base register other than esp/ebp (field offsets);
* every relocated operand's target:
  * .rdata by content (strings, `__real@` bytes; vftables by the functions they point to);
  * .data/.bss through an original-to-ours address map built from the relocations of every
    matching function;
  * otherwise paired by position within the function.

`--sbs` prints an aligned side-by-side disassembly. Everything the script flagged was then read by
hand. The original's extent is taken to the int3 padding, because the reports' `size` is our
copy's. For example, ComputeValue@sQuatController is 0xb0 bytes in the original and 0xa2 in ours.
kernel_symdiff uses the same `size`, so it undercounts by the missing tail.

Also run in this pass:
* `literal_scan.py kernel` over the ten TUs and cServer: 144 suspects, all `__FILE__` strings.
  * They are passed by the header inlines (`Kernel.h`/`KernelImpl_Load.h` paths under
    sh3match's absolute-path compile) and by `new(__FILE__, __LINE__)` sites whose operator new
    drops the name (inlined malloc).
  * None of these strings is damaged. In the relink every string operand of every DIFF function
    compares equal by content (audit `globals`).
* A control-character scan of the Kernel sources and docs: one damaged literal, a tab in this
  file (`poll\try.py`), fixed.
* `kernel_constcheck`: 4 rows, all same-offset artefacts of scheduling differences. The audit
  finds identical constant sets in those functions.

### Behaviour fixes

These are cases where the original's semantics differ from ours. The evidence is the original's
code.

| function | error | evidence | fix |
|---|---|---|---|
| PointInsideExtendedTriangleQuad 0x1000b200 | projection axis inverted: `i = fabs(n[1]) < fabs(n[0])` and `fabs(n[2]) < fabs(n[i])` picked the *smaller* normal component | 0x1000b24a `fcompp` with st0 = abs(n0), st1 = abs(n1), then `test ah,5 / jp`: i = 1 when abs(n0) < abs(n1). The n2 test at 0x1000b271 has the same form. Both are identical to PointInsideTriangleQuad | `int i = fabs(n[1]) > fabs(n[0]);`, `ax = fabs(n[2]) > fabs(n[i]) ? &axisPair[1] : &axisPair[axisPair[i]];`, sign as `-1; if (!(n < 0)) 1` (198 differing bytes, was 268) |
| sCamera::BeginDB 0x10014550 | started the batch with the pending type (`(D3DPRIMITIVETYPE)cPendingFlush`) | 0x10014620 `mov esi, 4` before BeginPrimitives: always D3DPT_TRIANGLELIST | `BeginPrimitives(D3DPT_TRIANGLELIST)`: **MATCH** |

### NaN-only compare fixes

These give the same result for ordered operands. The original's branch also covers the unordered
(NaN) case, which shows in its `test ah` mask and jcc. Each is now in the original's form.

| function | original test | source now |
|---|---|---|
| sCamera::ProjectToViewport 0x100142f0 | `p2 < zNear`: `test ah,5 / jnp`. `p2 > zFar`: `test ah,41h / je` | `if (p[2] < zNear \|\| p[2] > zFar) return false;` (was `zNear <= p2 && p2 <= zFar`) |
| sCamera::LowRender 0x10012c90 | the opaque-face test draws unless `dot > d` (`test ah,41h / je`) | `!(... > plane[3])`. All audit fingerprints are now identical |
| sGeometry::RayIntersect 0x1000d4e0 | the four sphere tests are positive conditions around the body (`test ah,1/jne`, `5/jp`, `41h/jne`, `41h/jne`, all going to `return -1`) | `if (disc >= 0 && ... > 0) { ... }`. All four jccs are now equal. Object.cpp gains one line, but none of its later `__LINE__` uses reach the code (operator new drops them) |
| sBiCubicEvaluator::ComputeMeshNormals 0x1000c050 | the max update stores unless `maxd > d` (`test ah,41h / je`) | `if (!(maxd > d)) maxd = d;` |

### Shape-only changes from the audit

* PresentFrame 0x100115c0: SwapTarget as a `switch` (`sub/je/dec/jne`). **MATCH**.
* sTexture::Load: the colour-key loop is now `for (; n > 0; ...)`, which gives the original's
  `jbe`. The byte count is unchanged.

### Per-function table

71 functions still differ. There were 73 at the start of the pass; PresentFrame and BeginDB now
match.

The "checked" column uses these terms:
* **identical**: every fingerprint is equal (29 functions).
* **counts**: the same value sets, with different repeat counts from reloads or CSE (20
  functions).
* **manual**: read by hand.

"Remaining" gives the class of the byte difference that is left.

| VA | function | logic | checked | remaining |
|---|---|---|---|---|
| 10002320 | sGeometry::operator= | verified | manual: the original copies +0x88..+0x97 as one 16-byte struct through esi/edi; we copy 4 fields | struct copy form |
| 100040b0 | sTransform3DController ctor | verified | identical | register / scheduling |
| 100048e0 | sFloatController::Load | verified | manual: pointer-base form of the key copy | addressing / register |
| 10004950 | sFloatController::ComputeValue | verified | counts | scheduling |
| 10004a50 | sByteController::Load | verified | manual: same copies; the original advances the record pointer by 4 first | addressing / loop |
| 10004b00 | sVectorController::Load | verified | manual: the same three dword copies per key, from base data+0x10 (original) vs data+8 (ours) | addressing / register |
| 10004b80 | sVectorController::ComputeValue | verified | identical | register |
| 10004ce0 | sQuatController::InitCacheData | verified | identical | register |
| 10004dc0 | sQuatController::Load | verified | manual: as sVectorController::Load | addressing / register |
| 10004ea0 | sQuatController::ComputeValue | verified | counts. Both sides call QuatToMatrix (the original is 0xb0 long) | scheduling |
| 10004fe0 | sRGBAController::Load | verified | identical | register |
| 100050d0 | sRGBAController::ComputeValue | verified | counts | scheduling |
| 10005250 | sTransform3DController::Load | verified | manual: the three vector copies and the SetRotation arguments (data+0x10/0x28/0x40 triples) are equal | vector struct copy form |
| 10005310 | sTransform3DController::Action | verified | manual: the inlined ComposeTransform sums its dot products in a different order | float term order (inline only; the out-of-line copy at 0x10001180 matches) |
| 10005710 | sFloatArrayController::Load | verified | identical | register |
| 10005860 | sFloatArrayController::ComputeValue | verified | counts | scheduling |
| 10005ab0 | sFloatArrayController::Reset | verified | counts (the constcheck row is an offset artefact) | scheduling |
| 10001f70 | sTextureManager ctor | verified | vftable entry 2 is the unreported `mov eax,1bh` GetClassID on both sides | register |
| 10006590 | sLight ctor | verified | identical | scheduling |
| 10006b60 | ResetLightSlots | verified | manual: the inlined DisableSlot's `index < 8` is `cmp eax,8` in the original and our loop-pointer compare in ours | strength reduction |
| 10006c80 | ActivateLight | verified | counts | register / scheduling (open lead) |
| 100078a0 | cEngAnswer::Answer | verified | manual: the IsKindOf(0x12) fail path calls vtable +0x2c through a shared tail in the original and through a copy in ours | tail merge |
| 10009d60 | sGeometry::Load | verified | identical | 2 bytes |
| 1000a670 | Transform3D::SetRotation | verified | identical | scheduling |
| 1000afe0 | PointInsideTriangleQuad | verified | identical | register |
| 1000b200 | PointInsideExtendedTriangleQuad | FIXED | behaviour fix above | register |
| 1000bac0 | GetBezierCoefs | verified | identical | scheduling |
| 1000bd60 | sBiCubicEvaluator::SetTriangle | verified | identical | scheduling |
| 1000bf20 | sBiCubicEvaluator::EvalY | verified | counts | scheduling |
| 1000c050 | sBiCubicEvaluator::ComputeMeshNormals | FIXED (NaN) | manual: the corner table {1,2,0,1} has the same contents on both sides; ours has one more `fcom` | x87 stack / scheduling |
| 10011710 | SetStageState | verified | identical | register |
| 100123e0 | SetPointSpriteStates | verified | manual: the static sPointSpriteGeometry init stores the same values in a different order (+0x11c/+0x120 = 1.0, +0x124 = 64.0, +0x10c..+0x118 = 0); the atexit target is the same dtor | store order / block order |
| 100125d0 | sCamera::EnableTexGen | verified | counts | scheduling |
| 10012a90 | sCamera::LoadModelViewMatrix | verified | identical | register |
| 10012c90 | sCamera::LowRender | FIXED (NaN) | identical now | register |
| 10013640 | DrawFace | verified | counts | register |
| 100139d0 | sCamera::RenderStripList | verified | counts | register |
| 100142f0 | sCamera::ProjectToViewport | FIXED (NaN) | counts | register / scheduling |
| 10015550 | sCamera::SetStencilFunc | verified | identical | register |
| 100155c0 | sCamera::SetStencilOp | verified | identical | register |
| 10015070 | sCamera::LineTo2D | verified | identical | 3 bytes |
| 100156d0 | sCamera::SetRenderTarget | verified | identical | 3 bytes |
| 10015ac0 | OptimizeIndices | verified | counts | register |
| 10015e50 | sGeometry::CreateDrawList | verified | counts (`__alloca_probe` = `__chkstk`) | register / frame |
| 10016820 | sGeometry::DeleteDrawList | verified | manual: `lea ebp,[eax+2]` vs `add eax,2`, the same walk | register / addressing |
| 100177f0 | InitRenderStates | verified | manual: the TextureStages reset loop stores the same values to the same fields, from base +8 (original) vs +4 (ours) | addressing |
| 1000d110 | sGeometry::ComputeBoundingBox | verified | counts | scheduling |
| 1000d2d0 | sGeometry::ComputeNormals | verified | identical | register |
| 1000d4e0 | sGeometry::RayIntersect | FIXED (NaN) | the four sphere tests are now equal; ours places the `!faceIndices` exit inline | block order |
| 1000d900 | ConnectFaces | verified | counts | register |
| 1000dac0 | sGeometry::CreateStrips | verified | counts (malloc/_msize/free through cached imports on both sides) | register / import caching (open lead) |
| 1000eba0 | sObject::RecCloneSubHierarchy | verified | manual: inlined ComposeTransform term order, as in Action | float term order |
| 1000eca0 | sObject::RayIntersect | verified | identical | 6 bytes |
| 1000eff0 | AddVisibleSector | verified | identical | register |
| 1000f070 | sSectorAlignedBox ctor | verified | identical | register |
| 1000f1c0 | sMaterial ctor | verified | identical | scheduling |
| 1000f7d0 | sCamera::SetParameters | verified | manual: the plane loop's pointer base is this+0x170 (original) vs this+0x178 (ours), with matching offsets | frame / addressing (open lead) |
| 10010020 | sCamera::WriteText | verified | manual: the font-bit loop counts up in the original and down in ours; `0x100 - 2*(c==0x54) - x` equals `(0x80 - (c==0x54))*2 - x`; sCamera::font fields resolved by pairing | loop form / register |
| 1000fe30 | sCamera::Pick | verified | counts | register |
| 10010860 | sCamera::SortObject | verified | identical | register |
| 100187b0 | sStdIDFinder::Message | verified | identical | register |
| 10019610 | sTexture ctor | verified | as the sTextureManager ctor | register |
| 10019840 | UploadMipChain | verified | identical | register |
| 10019910 | sTexture::Load | verified | manual: the palette expand writes dst+0..3 (original) vs -3..0 (ours) by pointer form; the mip-halving tail `if (h==1 && w==1) break; if (h!=1) h>>=1; if (w!=1) w>>=1` is the same in both block orders | register / block order (open lead) |
| 1001a610 | sTexture::Update | verified | identical | register |
| 1001a720 | sTexture::GetPixels | verified | identical | 5 bytes |
| 1001aba0 | ReadSurface | verified | counts | 5 bytes |
| 1001afc0 | FirstSupported | verified | identical | register |
| 1001b4c0 | UploadSurface | verified | counts (D3DXLoadSurfaceFromMemory) | register: `src` in ebp (open lead) |
| 1001b6f0 | WriteSurface | verified | manual: the per-format byte stores are equal; the original tail-merges the alpha store | tail merge / register |
| 1001bf50 | gliReadTGA | verified | manual: the colour-type checks are the same in a different block order (32/16 -> format 0, which accepts 32/16/15; 24 -> format 2; anything else -> 0); the read callback is a function pointer in a stack slot on both sides | block order / frame |
| cServer | cAnswer::Poll | verified | previous pass (helper a19f6ee): the calls and compares are identical; the return-false tail placement differs | tail placement |

**Original-game bugs kept:** none were found in these functions.

**Numbers after the pass** (default relink): symdiff code went from 16,838 to **16,653** (header_guard; 16,647 in the audit's own default relink); data
is unchanged at 63. Measurement builds: default 109,675 -> 109,578, lib 133,692 -> 133,592. MATCH total (ltcgmatch, ten TUs) 485 -> 487.

**kernel_symdiff now measures the original extent (2026-11-04).** Code bytes are counted over
the original function as far as its int3 padding (`kernel_symdiff.orig_extent`, shared with
kernel_audit), no longer over the reports' `size`, which is our copy's. In 39 of the 560 functions the two
extents differ, all of them DIFF functions; the original's are 110 bytes longer in total. No MATCH
function changes. The corrected figure for the same relink is **16,730** (it was 16,647 under the old
count). Data stays at 63. Earlier symdiff figures in this file used the old count.

**UploadSurface convention kept, sTexture::Load recovered (2026-11-04, code leads).**
* The r2 `wip3` UploadSurface/UploadMipChain forms are now in TEXMGR_dx.CPP:
  * `q = src` is declared before the EngAlloc in case 0 and case 5;
  * `p = src` is declared just before the switch;
  * WriteSurface is given `src`;
  * UploadMipChain uses `if (level) src += w * bytes; else src += skip;`;
  * `#line 710`.
* **The reason Load regressed under that convention:** the original never CSEs `pixels`. It reloads
  [edi+0x3c] at the gliReadTGA argument (0x10019cf8) and after ValidDim in the else block, which the
  original places at the end of the function (0x1001a1c4). Our LTCG kept the entry-test value in
  ebx (ValidDim and Log2 are known not to write memory), and `flags` lost ebx.
* A volatile read in the entry test (FITTED) gives the original allocation. Load now lines up
  instruction for instruction to +0x3e2.
* Results:
  * UploadSurface 403 -> 98;
  * sTexture::Update 101 -> **0 (MATCH)**;
  * UploadMipChain 111 -> 18;
  * Load 1,540 -> 1,638.
  * Default relink symdiff code: 16,730 -> **16,332**.
  * header_guard measurement builds: default 109,578 -> **94,068**, lib 133,592 -> **93,462**. The TEXMGR
    +0x20 overflow is gone. The inline-budget guard passes.
* **Load, what is left:**
  * the frame is 0x58 against the original's 0x54 (one extra slot, which shifts every esp offset);
  * the end is 0x22 short.

**CreateStrips: the `start` form is in (2026-11-04, code leads).** symdiff code 16,332 -> **15,520**
(CreateStrips 1,640 -> 828).
* The forms are the ones from the notes above:
  * `int nrec = 0, start = 0, cur = 0;` before the first `new`, with the empty-geometry `if` on one
    line;
  * `for (; start < numFaces; start = cur)`;
  * the e selection as `recs[r].adj[e]`;
  * `int cr = r;` before the face read.
* ConnectFaces already takes `g` in eax, so the fifth push is gone.
* **Cost:** the function ends at 0x9c9 against the original's 0x9b4, so its padded size is 0x9d0
  where the original's is 0x9c0. Object's later functions shift by 0x10:
  * header_guard measurement builds: default 94,068 -> 101,350, lib 93,462 -> 99,641 (positional);
  * the image size does not change and there are no regressions.
* **What is left of the size:** the original's tail caching of `free` in esi and `_msize` in edi
  (both loaded at 0x1000e34a, after the strip loop, over the two `delete[]`s and the result's
  EngAlloc), +0x15. Ours calls `[imp]` each time.
* Kept, with the baseline re-saved (coordinator, 2026-11-04). The shift-free symdiff is the progress
  number; the positional rise is this one known 0x10 overflow and goes away once the tail caching
  is solved (same policy as Particles and envsim_src). No test bound needed raising: default
  101,350 < 130,000, lib 99,641 < 150,000.

**CreateStrips tail caching and SetParameters (2026-11-04, code leads).**
* CreateStrips tail, not solved.
  * Explicit `EngFree(vfaces); EngFree(recs);` instead of `delete[]` gives the same bytes.
  * A calibration-only third `delete[]` (not kept) still calls through `[imp]` and caches nothing.
  * So the original's esi/edi import caching is not a matter of one more reference. The
    `delete[]`/EngFree spelling of the tail is not the lever either.
* **SetParameters: 888 -> 696 (symdiff code 15,520 -> 15,312).**
  * `Quat pl[2] = { { 0, 0, -1, znear }, { 0, 0, 1, -zfar } }` gives the original's 0x8c frame.
  * `float fh = (float)h;` declared after `viewportLeft = FastFtoi(l * fw);` gives the original's
    head order (fild h after the first ftoi). Object.cpp gains one line; none of its later
    `__LINE__` uses reach the code.
  * **Cost:** the function grows by 0x10 (ViewportTo3D at 0x1000fc80 against the original's
    0x1000fc60, of which 0x10 is CreateStrips'). This is the same shift-free policy as CreateStrips.
  * **Left:**
    * the scheduling of the nine header stores, which are in the original's source order but
      scheduled differently;
    * the plane loop's pointer base (+0x170 vs +0x178).

**sTexture::Load stack slot (2026-11-04).** The extra 4 bytes (frame 0x58 against 0x54) are a
temporary of the inlined Log2 (`*(float *)&n = (float)n`, OTLENG_dx.CPP), not a local.
* The original reuses one slot in the TGA branch's `w != 1 << Log2(w)` (0x10019f44:
  `mov [esp+28h],ebp / fild [esp+28h] / fstp [esp+28h]`) and uses two in the else block's copy
  (0x1001a1c4: fild 28h / fstp 30h).
* Ours does the opposite (two slots at +0x636, one in the else block), so every slot above 0x2c
  sits 4 higher.
* Declaration order is ignored (fmt, buf/cross or flags moved to the top: no change) and the
  volatile read does not affect it (the plain read also gives 0x58).
* It is LTCG's choice of home for the inlined parameter. No source lever was found.
* Tool: the scratch `slots.py` maps esp offsets, normalised by push depth, between the original
  and ours.

**CreateDrawList / OptimizeIndices / ComputeMeshNormals diagnoses (2026-11-04).** Nothing kept.
* **OptimizeIndices (474) and CreateDrawList's call sites.**
  * The original passes `nVerts` in eax: CreateDrawList pushes three arguments, and the callee
    does `mov edi,eax`.
  * The original keeps nVerts in edi, spills `nFaces` (two stores of `count/3`) and caches
    `_msize` in ebx.
  * Ours keeps nFaces in ebx and caches `_msize` in edi. nVerts is reloaded from the stack, so
    LTCG gives it no register parameter.
  * Tried without effect:
    * `remaining = count / 3; nFaces = remaining` (+5);
    * no nFaces local, `count / 3` at each use (CSE merges it back).
* **CreateDrawList.** The original places the `!dynamic` path (`used = 0`) out of line (+0x364).
  `bool *used; if (dynamic) {...} else used = 0;` costs +143 (1,411), and the `if (!dynamic)`
  form +149. The `used = 0` initialiser stays.
* **ComputeMeshNormals (858): the original materialises `da` and `db` at their definitions.**
  * It stores da to [esp+48h] and keeps db on the x87 stack, then adds both into `inv`.
  * Our cl forward-substitutes both single-use locals into `inv` and recomputes them there.
  * That is where most of the difference comes from: the original's frame is 0x54 (az, ax and
    da spilled) against our 0x38.
  * `float g[2]` for ga/gb gives identical bytes (scalar-replaced), so it is not what blocked
    the substitution.
  * Open: what in the original source keeps da and db from being substituted (a second use?
    a helper?).

## retscan (2026-11-09, SH3Collisions owner)

`tools/retscan.py kernel`: 20 hits, all noise, no behaviour fix.
* Kernel's TUs are /GL.  sh3match compiles them without LTCG, so our copies are not the code link
  generates.  The `Clone` hits (ours `0`, orig none) are the non-LTCG `new` null check.
* Several reported addresses are not the functions they are named after.  For example, 0x10003c20,
  bound to `sVectorController::Load`, is a constructor in the image.  So the extents do not line up
  with the original's bodies.
* Spot check: `sRefTarget::SweepSubObjects` 0x10018d20.  The original inlines both list sweeps and
  ends in `xor eax, eax`, which is the same as returning the second `Sweep`.

For Kernel, use kernel_audit's LTCG path rather than retscan.  The other parked images (Utils,
MessageNet, FileManager, SimData, property, MissionEngine, StateMachine, anim, CameraManager,
LipsSync, EventCamera, EffectManagers, StateMachineCtl): 0 hits.
