# Stage 3a work plan: x86 on Visual Studio 2022, behaviour as stage 2

Written 2026-11-28 on branch `SH3-Modernization` (created from `SH3-Premodernization` at 3f4b860, the stage-2
reference). It turns [STAGE3_PLAN.md](STAGE3_PLAN.md) section 3a into work packages. Nothing in the
repository was changed for it. The probes were compiled and run in `%TEMP%\claude\stage3a_probe\`.

**What 3a is.** The 27 images (sh3.exe and the 26 DLLs / `.act`) are built with VS2022 (v143, x86) against the
current CRT (UCRT + vcruntime140 + msvcp140). The behaviour must be the same as the stage-2 build. 3a has **no
byte-matching obligation**: the FITTED devices, Placeholder TUs, alias fillers, recipe import libraries,
`/FORCE:MULTIPLE` and the PCH placement may all go. Removing them is work package 9. It is a separate commit
series, as STAGE3_PLAN 3b asks, but it can start as soon as the VS2022 build runs.

**State of the probes.** VS2022 was being uninstalled from C: while this plan was written (the coordinator's
note: it will be reinstalled on E: with a newer 17.14 toolset). Three probes ran on 14.44.35207 / cl
19.44.35225 before the Windows SDK and then cl disappeared:

* the floating-point code generation (section 4);
* the CRT math and conversion comparison (section 3);
* the D3DX symbol scan (section 2).

Two probes did not finish then:

* compiling all TUs with VS2022: **done in WP0 (2026-11-28)** on the reinstalled VS2022 (E:, found through
  vswhere; toolset 14.44.35207, cl 19.44.35230, Windows SDK 10.0.26100.0). Results in section 4.1. The scripts
  and outputs are in `%TEMP%\claude\stage3a_probe\wp0\`;
* the D3DX link probe: **still pending**. It is now a probe of the June 2010 `d3dx9.lib` import library
  (decision 2; the files are at `E:\tools\dxsdk_jun10`), part of WP1. WP0 only compiled the D3DX TUs against
  the June 2010 headers (they compile: section 4.1).

The older probe scripts are kept in `stage3a_probe\`: `allprobe.py` (superseded by `wp0\allprobe_wp0.py`),
`d3dx.cmd`, `mathcmp.cpp`, `fp2.cpp`, `ver.cpp`.

## Decisions (the user, 2026-11-28)

1. **Same behaviour = within floating-point tolerance**, proven by tests. Multiplayer only between players on the
   same build; loading v2.0 saves must work (a load replays messages, not physics).
2. **D3DX: `d3dx9_43.dll`** (DirectX SDK June 2010: its `d3dx9.h` headers and the `d3dx9.lib` import library),
   not the 2003 static library and not a reimplementation. Players need `d3dx9_43.dll` (DirectX End-User Runtime,
   present on most gaming PCs; the VM has it in System32). The June 2010 SDK headers and import library must be
   provided by the user (not on the VM; the agents install nothing). WP1's D3DX probe compares the four functions'
   results (texture filtering, shader assembly, surface loading, matrix multiply) with the 2003 library's.
   **Location (2026-11-28):** `E:\tools\dxsdk_jun10\Include` (`d3dx9.h`, `d3dx9anim/core/effect/math/mesh/shader/
   shape/tex/xof.h`, `d3dx9math.inl`, `dxsdkver.h`: SDK 9.29.1962) and `E:\tools\dxsdk_jun10\Lib\x86\d3dx9.lib`
   (+ `Lib\x64\`), the import library of `d3dx9_43.dll` (it has `D3DXMatrixMultiply@12`, `D3DXAssembleShader@28`,
   `D3DXFilterTexture@16`, `D3DXLoadSurfaceFromMemory@40`). Only these files are extracted: the SDK's own
   `d3d9.h` is not, so `d3d9.h` comes from the Windows SDK, and the June 2010 folder goes on the include path
   **after** the Windows SDK. The user allows adding new folders to `E:\tools` (never changing existing ones).
   **The setup stage of the new build must produce the same files on every machine the same way:** carve the two
   MSCF cabinets out of `DXSDK_Jun10.exe` and `expand -F:` only `d3dx9*.h`, `d3dx9math.inl`, `dxsdkver.h` and
   `d3dx9.lib` (x86, x64). The exe is never run. Verify the extracted files by SHA-256, as `third_party.py` does.
3. **Build system: a VS solution**: `sh3.sln`, one `.vcxproj` per image, `Directory.Build.props/targets`,
   `build.cmd` as a wrapper that finds MSBuild through vswhere and checks the pinned toolset.
4. **State dump: allowed**, as a default-off key, also on `SH3-Premodernization` (a commit after the stage-2 tag),
   so v2.0-behaviour and 3a builds can be compared after loading the same save.
5. The coordinator's defaults, not objected to: C++17, `/permissive-` after a first permissive build; StateMachine
   and Intro stay `/MT` in 3a; fixed bases with ASLR off in 3a (ASLR in 3b); link-level devices removed during the
   port, source-level FITTED devices after the proof; UCRT float text in the interface, MSVCR71-compatible parsing
   of data files only where a test finds a difference; float model `/arch:IA32 /fp:precise /Qfast_transcendentals`,
   the ftol compatibility object, never `/fp:fast`.
6. **Toolset pin:** VS2022 reinstalled on the VM on E: at 17.14 (the desktop's version); MSVC toolset on the VM:
   14.44.35207 (cl 19.44.35230, _MSC_FULL_VER 194435230; the plan's probes ran on 19.44.35225 before the reinstall).
   **Confirmed 2026-11-28: the user's desktop has the same compiler, cl 19.44.35230.** Pin: `VCToolsVersion`
   14.44.35207, `_MSC_FULL_VER` 194435230, `WindowsTargetPlatformVersion` 10.0.26100.0. The WP0 compile probe
   ran on exactly this toolset.
7. **`<atlrx.h>`** (SH3/Pages/PageComMain_pch.h) was removed from ATL after VS2005: its regular expressions get a
   replacement in the port (std::regex or a small matcher, behaviour checked).

---

## 1. Inventory

### 1.1 The images

Sources: `re/tools/dll_recipes.py` (the 26 DLL recipes + Kernel), `re/tools/data/sh3exe_build/recipe.json` and
`build_exe.py`, and the `build.json` files per project. All projects compile with `/O2 /W3`. The base defines are
`WIN32 NDEBUG _WINDOWS` (plus `_USRDLL <X>_EXPORTS` for the DLLs). Stage 2 adds `STAB_ENABLED` to every TU
(`build_dll.py:398-402`), and sh3.exe adds `CP_ENABLED MOD_ENABLED STAB_ENABLED STAB_EXE` (`build_exe.py:89`).
Base 0x10000000 for every DLL.

| Image | Project dir(s) | TUs | CRT | Special flags / defines (functional) | Links (ours / system) | Resources / exports |
|---|---|---|---|---|---|---|
| sh3.exe | SH3 (101 cpp incl. Pages/), Menu, menubase, Mission, game, sh3commands, Sensors, Sim (headers), CommunityPatches, Modernization, Stability | 159 recipe members + 21 + 2 + 1 | /MD | `/Ob1` or `/Ob2` per project; `tu_options` (PageComMain `/Ob2`); ATL 7.1 `atlcoll.h` | Kernel, StateMachine, Intro, MessageNet, MissionEngine, SimData, FileManager, movietex, Utils, DrawLib through **committed name-only import libraries** (`implibdata`); Version, WSock32, kernel32, user32, AdvAPI32, shell32, msvcrt, oldnames, msvcprt (implibdata), atls.lib | `SH3/sh3.rc` + your icon; exports `CP_GetInterface`, `SH3_StabilityEnabled`, `SH3_StabilitySwitch`; `/LARGEADDRESSAWARE`, `/SECTION:.rsrc,R` |
| Kernel.dll | Kernel, Kernel/cServer | 10 /GL + 3 | /MD | **/GL + /LTCG**, `/GS`, `/OPT:ICF`; `KERNEL_D3D KERNEL_K1_ACTION_ORDER KERNEL_MSAA` | d3d9, **d3dx9 (static, DX 9.0a)**, user32, gdi32, advapi32, wsock32, uuid | exports `SetMultiSampling` / `GetMultiSampling` (new) + the original's |
| DrawLib.dll | DrawLib | 4 | /MD | `KERNEL_DEFER_OPERATORS` | Kernel | |
| property.dll | property | 2 | /MD | `KERNEL_DEFER_OPERATORS` | Kernel | |
| StateMachine.dll | StateMachine | 2 | **/MT** | `/Ob1 /EHsc /GS` | kernel32, libcmt, libcpmt | |
| MessageNet.dll | MessageNet | 6 (PCH) | /MD | `/OPT:ICF /OPT:WIN98` | ShLwApi, kernel32 | naked `FittedIcfNode31/32` (MessageNet.cpp:18,55) |
| FileManager.dll | FileManager | 12 | /MD | `FILEMANAGER_CP` | Kernel, user32 | |
| Utils.dll | Utils | 16 (PCH) | /MD | | Kernel, MessageNet, FileManager, user32 | `Utils.rc`, `/SECTION:.rsrc,R` |
| SimData.dll | SimData | 15 (PCH; Placeholder x3) | /MD | `SIMDATA_PLACEHOLDER=1/2/3` | Kernel, MessageNet, FileManager, AdvAPI32 | naked ICF nodes in Placeholder.cpp:29,37 |
| MissionEngine.dll | MissionEngine | 3 (PCH) | /MD | | Kernel, SimData | |
| movietex.act | movietex | 2 | /MD | | Kernel, property, Vfw32, **binkw32** (import lib from RAD's export names) | |
| BezierWaypoint.act | BezierWaypoint | 2 | /MD | | Kernel, property | |
| anim.act | anim | 3 | /MD | `/Ob2` | Kernel, property, Utils | |
| LipsSync.act | LipsSync | 6 (PCH) | /MD | `/O1`, `/OPT:WIN98` | Kernel, property | |
| EventCamera.act | EventCamera | 3 | /MD | `/Ob1` | Kernel, property, FileManager, Utils | |
| CameraManager.act | camera | 3 | /MD | `/Ob1` | Kernel, property, Utils | |
| CameraBehavior.act | camera/CameraBehavior | 23 | /MD | `/Ob2`; `CAMERABEHAVIOR_CP`; **`BeforeRender=Render`** (a rename macro: keep as real source) | StateMachine, Kernel, property, CameraManager, Utils | name-only .def |
| StateMachineCtl.act | StateMachineCtl | 9 (PCH) | /MD | `/OPT:WIN98` | Kernel, property, StateMachine, Utils | |
| Particles.act | Particles | 3 | /MD | | Kernel, property | |
| SH3Sound.act | SH3Sound | 15 | /MD | `/Ob2`, `SH3SOUND_CP` | Kernel, property, FileManager, Utils | |
| EffectManagers.act | EffectManagers | 8 (PCH) | /MD | `/OPT:WIN98` | Kernel, property, StateMachine, Utils | |
| EnvSim.act | EnvSim | 24 | /MD | `ENVSIM_CP` | Kernel, property, MessageNet, SimData, FileManager, Utils | |
| SH3Collisions.act | SH3Collisions | 23 | /MD | `SH3COLLISIONS_CP` | Kernel, property, MessageNet, FileManager, Utils | name-only .def |
| SH3Controllers.act | SH3Controllers | 42 | /MD | `/OPT:ICF` | Kernel, property, StateMachine, FileManager, Utils | name-only .def |
| SH3Sim.act | SH3Sim (+ Sim headers) | 36 /GL + 1 | /MD | **/GL + /LTCG**; `SH3SIM_CP` | Kernel, property, DrawLib, MessageNet, SimData, FileManager, Utils | |
| Sound.act | Sound (+ mpglib/) | 19 | /MD | | Kernel, dsound, WinMM, property, user32, Ole32, Utils, Uuid, **libvorbis 1.0 + libogg 1.0** (built from source), LAME 3.96.1 tables (included) | name-only .def |
| Multiplayer.act | Multiplayer, GameService/Source, GameServiceSDK | 15 + 35 + 4 | /MD | `/Ob1` | Kernel, WS2_32, property, WinInet, MessageNet, FileManager, Utils | |
| Intro.dll | Intro | 3 (PCH) | **/MT** | `/EHsc /GS`, `_WIN32_WINNT=0x400`; ATL 7.1 static | strmiids, atls, user32, gdi32, ole32 | |

Exports come from `__declspec(dllexport)` (30 sites in 24 files). The `.def` files are generated and name only the
module (`build_dll.py:266-270`). There are no `#pragma comment(lib)` lines. 130 `__declspec(dllimport)` sites
import functions and data, among them EnvSim 35 and SH3Collisions 43.

### 1.2 What is not plain C++ (from a scan of all of `src/silenthunter_root/silenthunter3/src`)

| Construct | Count | Where | 3a action |
|---|---|---|---|
| `FITTED` markers | 1,900 lines in 427 files | SH3Sim 411, SH3 287, Multiplayer 234, Mission 147, SH3Collisions 146, Sim 136, game 105, sh3commands 86, ... | Keep in 3a (code-neutral). Remove in WP9, each kind in its own commit |
| Pinned matches (zero-trip loops, 620 dead locals, `GiPadA/B` dead stores, in-TU helper copies) | 12 functions | FITTED_AND_UNMATCHED.md (a) | WP9: natural form. They compile under VS2022 as they are, but `PageUboat::Message`'s 620 locals and `Serialize`'s 3,580 stores are worth removing early |
| `Placeholder*.cpp` | 29 files | every DLL but Kernel / MessageNet (Placeholder2) / Utils (Placeholder3) | WP9: delete after a map check that nothing live is in them. Sound's and Multiplayer's contain calls (`Sound/Placeholder.cpp:20`) that only reproduce imports |
| Naked FITTED ICF nodes | 4 | MessageNet.cpp:18,55, SimData/Placeholder.cpp:29,37 | WP9: delete |
| Byte-matching **defines** | ~15 kinds | `KERNEL_DEFER_OPERATORS`, `PROPERTY_NOINLINE_CSTRPROP_CTOR/_GROUP_CTORS`, `TRUNTIME_PLAIN_NEW/_CFG_ALL_FIRST/_ACCEPT_EXPR`, `MSGNET_INLINE_*`, `KERNEL_CTL_DTOR_SPEC=__declspec(noinline)`, `KERNEL_PLAIN_SMATERIAL_CTOR`, `KERNEL_INLINE_AUTOPOINTER_COPY`, `KERNEL_IMPLICIT_SCONTROLLER_DTOR`, `SH3_COMMAIN_OB2` (build.json) | 3a: carry over 1:1 into the property sheets (they select inline forms; behaviour-neutral by design). WP9: one define per commit, each replaced by one spelling |
| Functional-build defines | `*_CP`, `KERNEL_MSAA`, `KERNEL_K1_ACTION_ORDER`, `STAB_ENABLED`, `STAB_EXE`, `CP_ENABLED`, `MOD_ENABLED` | recipes | Keep (behaviour) |
| PCH placement tricks | `SunHalo_pch.h`, `PageComMain_pch.h`, `InOutCmd/StdAfx.h` for SoundCmd.cpp, Multiplayer's /Yu users | build.json `pch` / `tu_options` | 3a: no PCH at all (correct, a little slower), or one PCH per project. WP9 removes the special headers |
| `#pragma inline_depth` | 2 pairs | Kernel/Object.cpp:738-748, SH3Sim/SimRefs.cpp:15-50 (not linked) | Object.cpp's keeps the original's summation order (K3): **behaviour**, keep |
| `#pragma function(strlen, strcmp)` | 1 | a Placeholder | goes with it |
| `__forceinline` / `noinline` | 314 / 340 | everywhere | Keep. `noinline` sometimes guards summation order (Kernel) |
| `volatile` | 106 in 37 files | some are length devices (FITTED_AND_UNMATCHED (b)), Kernel 20, SH3Sim 34 | WP9: review each, keep the real ones (threads, MMIO-like) |
| Inline `__asm` | 21 blocks in 6 files | Kernel/Math.cpp:627,639 (`rep movsb`, shiftright); game/SeaFFT.cpp:91-273 (SSE `movaps`); EnvSim/CPEnvSim.cpp:62 (fistp); MessageNet / SimData naked nodes | x86 VS2022 accepts all of it. Keep (3c replaces them) |
| `#pragma pack` | 4 files | CommunityPatches/CPInterface.h:19,100; Kernel/KernelImpl_D3D.h:107; Kernel/tga.h:21; Menu/MapGrid.cpp:131 | Keep. Checked by the asserts below |
| `ENG_ASSERT_SIZE/OFFSET` | 241 | Kernel 61, SimData 58, game 38, Particles 24, FileManager 15, MessageNet 14, ... | Keep: they are the layout tripwire for the STL / CRT switch |
| `static_assert` / `C_ASSERT` | 36 | 7 modules | keep |
| FP control | 3 | SH3/Main.cpp:168 `_controlfp(_PC_64,_MCW_PC)` every frame; EnvSim/SEnvMgr.cpp:979-980 `_controlfp(0,0x300)`, `(0,0x30000)` | Keep. Valid on x86 UCRT (`_MCW_PC` only fails on x64: 3c) |
| `FILE` internals | 1 | Mission/CampaignRadioMessages.cpp:232 `fp->_flag & _IOEOF` | → `feof(fp)` (STAGE3_PLAN known item) |
| `throw()` specs | 3 | SH3 | fine under C++14/17 |
| `long double` | 1 (comment) | sh3commands/StabFmt.h:73 | none |
| `__declspec(align(16))` | 8 | game (SeaFFT buffers) | keep; the build_exe.py:150-168 alignment check becomes a `static_assert(alignof(...))` |
| link devices | `/FORCE:MULTIPLE`; 3 alias fillers (`CTDC::Destroy`, `MenuFontMetrics::GetTextWidth`, `g_CrewData`, recipe.json `aliases`); implibdata import libs; `/OPT:WIN98` | build_exe.py, dll_recipes.py | 3a: needs real fixes (WP7). Make CrewAI's four inline copies `inline`/`static` or call the originals. Give the three aliased names one definition each, or a `#pragma comment(linker,"/alternatename:...")`. Use our own import libs |

### 1.3 Third-party inputs

| Input | Used by | Form today |
|---|---|---|
| D3DX9 (DirectX 9.0a SDK, Dec 2002 D3DX) | Kernel | static `d3dx9.lib`; headers `d3dx9*.h` |
| DirectX 9.0a headers / libs | Kernel (d3d9), Sound (dsound), Intro (strmiids) | `dxsdk_2003\` |
| binkw32.dll (RAD) | movietex | import lib made from the DLL's export names (`data/binkw32_exports.json` fallback) |
| EaxMan.dll | nothing: `g_pEaxManager` is never set (Sound.cpp:41, only read at :105-112) | not linked, not loaded |
| libogg 1.0, libvorbis 1.0 + vorbisfile, LAME 3.96.1 mpglib excerpts | Sound.act | compiled from verified release archives (`re/tools/third_party.py`, `data/third_party.json`) |
| ubi.com GameService | Multiplayer | **our reconstructed source** (`Multiplayer/GameService/Source/*`, `GameServiceSDK/GSLobbyStub.cpp`): no binary library |
| ATL 7.1 | sh3.exe (atlcoll, atls.lib), Intro (static ATL) | VS.NET 2003 disc |
| MSVCP71 import library | most DLLs, sh3.exe | committed names (`implib:msvcprt`) |

---

## 2. SDK and third-party dependencies under VS2022 x86

| Dependency | VS2022 x86 | Evidence / notes | Behaviour risk |
|---|---|---|---|
| D3DX9 static (9.0a): **not chosen** (decision 2); kept here as the reference the WP1 comparison runs against | Probably links with a shim; never probed (the SDK was removed while it ran; no longer needed) | `dumpbin /symbols` of `dxsdk_2003\Lib\d3dx9.lib`: 219 external names. The VS2022-sensitive ones are `__ftol`, `__EH_prolog`, `___CxxFrameHandler`, `__except_handler3`, `__setjmp3`, `__CIacos/asin/cosh/exp/fmod/pow/sinh/sqrt/tanh`, `__controlfp`, `__fpclass`, `__finite`, `__isnan`, and the dllimport stdio names `__imp__sprintf`, `__imp__vsprintf`, `__imp__fprintf` (UCRT has them only as inline functions or in `legacy_stdio_definitions.lib`, without `__imp_`). A shim object (`d3dx_compat.cpp`: `__imp__sprintf` pointers, `__EH_prolog` in `__asm`, `_ftol` → `_ftol2`) fills whatever the link reports missing | None if it links: the same D3DX code as v2.0 (its CPU-dispatched `D3DXMatrixMultiply`, the assembler, the filters) |
| D3DX9 Dec 2004 static (in `E:\tools\Microsoft DirectX 9.0 SDK (December 2004)\Lib\x86\d3dx9.lib`, 6.2 MB; also `x64\`) | Same question | A different D3DX build: BUILDING.md says 9.0b+ differs from what Kernel linked | Small (rendering-only functions). Relevant for 3c because it has an x64 static library |
| D3DX9 June 2010 (`d3dx9_43.dll`): **the user's choice (decision 2)** | **Compiles** (WP0: Kernel's 3 D3DX TUs, `Lights.cpp`, `OTLENG_dx.CPP`, `TEXMGR_dx.CPP`, compile without errors against `E:\tools\dxsdk_jun10\Include` + the Windows SDK `d3d9.h`, permissive and `/permissive-`). **Link probe pending** (WP1, `E:\tools\dxsdk_jun10\Lib\x86\d3dx9.lib`) | Present on this VM in SysWOW64 (DirectX end-user runtime). Not part of Windows: the player must install the runtime | Other code than v2.0 (assembler, filters, matrix code). A new runtime dependency |
| **Replace D3DX** | Works | Only **4 library functions** are called: `D3DXMatrixMultiply` (OTLENG_dx.CPP:1318,1397), `D3DXAssembleShader` (:2898,:2993), `D3DXFilterTexture` (TEXMGR_dx.CPP:340, BOX), `D3DXLoadSurfaceFromMemory` (:909 NONE, :1053 LINEAR), plus the inline `D3DXMatrixIdentity`. Kernel build.json `known_symbols` agrees. `D3DAssemble` is exported by Windows' own `SysWOW64\d3dcompiler_47.dll` (checked) | Matrix multiply: low if written in the same order, but D3DX 2002 dispatches to SSE / 3DNow, so the last bits can differ. The assembler: different version; must produce the same tokens for the game's shader texts (testable offline). The filters: pixel differences possible |
| d3d9.h / d3d9.lib | Works (Windows SDK) | Windows SDK `D3D_SDK_VERSION` is 32; the game passes 31 (KernelImpl_D3D.h:6): pass 31 explicitly | none if 31 is kept |
| dsound.lib / dsound.h | Works (Windows SDK) | | none |
| strmiids, Vfw32, WS2_32, WSock32, WinInet, ShLwApi, WinMM, Version, AdvAPI32, Ole32, Uuid | Works (Windows SDK, all present: checked) | | none |
| DirectInput | not used | grep: no `DirectInput*Create` | – |
| binkw32 | Works | Make `binkw32.lib` with `lib /def:binkw32.def /machine:x86` from the committed export list (`__stdcall` names) | none |
| libogg / libvorbis 1.0, mpglib + LAME tables | Rebuild from the same verified sources with VS2022 (C89 code) | third_party.py stays; only the compiler changes | The decoded PCM may differ in the last bit (float decoder). Audio only, not saved or networked |
| ubi.com GameService | Ours: compiles with the rest | Winsock 1/2 only | as any game TU |
| ATL | VS2022 ATL 14 (`atlcoll.h`, `atls.lib` x86): present in this install. **Requires the VS component "C++ ATL for latest v143 build tools (x86 & x64)"** | `CAtlArray` growth policy may differ (memory only). Intro uses `CAtlBaseModule` | low |

**Recommendation for D3DX in 3a.** First try the 9.0a static library with a shim (WP1, half a day). It is the
only option with the same code. If it does not link cleanly, write `KernelD3DX.cpp`:

* `MatrixMultiply` in the D3DX operand order;
* `D3DAssemble` from d3dcompiler_47 (plus an offline test that it gives the same tokens as the 9.0a assembler
  for every shader text the game ships);
* box mip filter and surface copy / linear scale.

In both cases the D3DX headers are replaced by a small committed `d3dx_min.h` (the 4 prototypes and types), so the
9.0a SDK headers drop out of the include path. Even with the old static library, x64 (3c) needs a replacement
or the Dec 2004 x64 library, so the replacement may as well be done once.

---

## 3. The CRT switch (MSVCR71 / MSVCP71 → UCRT / vcruntime140 / msvcp140)

### 3.1 Math functions: measured

Probe `mathcmp.exe`: 100,000 random inputs per function, MSVCR71 (the game folder's copy, loaded with
LoadLibrary) against `ucrtbase.dll`, bit for bit, at `_PC_64` (the game's DoFrame) and at `_PC_53`, with each CRT's
`_set_SSE2_enable` on or off. Result (mismatching results, each at most 1 ulp):

| Function | UCRT x87 vs MSVCR71 x87 | UCRT SSE2 vs MSVCR71 SSE2 (the default on any SSE2 CPU) | Mixed |
|---|---|---|---|
| sin, cos, tan, asin, acos | **0** | sin 149, cos 126, tan 222, asin 186, acos 76 (PC_64); asin 17,272, acos 7,525 (PC_53): **MSVCR71 has no SSE2 version of these, UCRT does** | – |
| atan, exp, log, log10, pow | **0** | **0** (the same Intel SSE2 code) | atan 1,271, exp 666, log 30, log10 23, pow 159 (PC_64; pow 4,120 at PC_53) |
| atan2, sqrt, floor, ceil, fmod, sinh, tanh | 0 | 0 | 0 |

Disassembly of MSVCR71 shows that `pow, exp, log, log10, atan, sinh, cosh, tanh, floor, ceil, modf` (and their
`_CI` forms) read the SSE2 flag (0x7c38b300, set from the CPU at start). They take the SSE2 path when the flag is
set and all exceptions are masked (`_CIpow` at 0x7c34406f: MXCSR & 0x1f80 and the x87 CW & 0x7f). `sin, cos, tan,
asin, acos, atan2, sqrt, fmod` are x87 only.

So **today's game (MSVCR71 on an SSE2 CPU) = SSE2 for pow/exp/log/log10/atan, x87 for sin/cos/tan/asin/acos.** Neither
UCRT setting reproduces that exactly. **But the CRT is reached far less often than it seems,** because of 3.2:
VC7.1 `/O2` inlines most of these as x87 instructions.

* `_set_SSE2_enable` exists in UCRT x86 (exported; probe line "ucrt _set_SSE2_enable exported").
* The x87 paths of both CRTs depend on the precision control in the same way: PC_64 against PC_53 changed 4% of
  sin+pow results, in both CRTs alike. So `_PC_64` stays meaningful. Neither CRT assumes 53 bits.

### 3.2 What the compiled code calls (probe `fp2.cpp`, `ver.cpp`)

VC7.1 `/O2` (VC7.1 has no `/fp`) **inlines** the following as raw x87 instructions; only `pow`, `asin`, `acos`,
`fmod` (`_CI*`) and `floor`/`ceil` (calls) reach the CRT:

* `sin` → `fsin`, `cos` → `fcos`;
* `tan` → `fptan`, `atan` / `atan2` → `fpatan`;
* `log` / `log10` → `fyl2x`, `exp` → `f2xm1`/`fscale`;
* `sqrt` → `fsqrt`.

VS2022 `/arch:IA32 /fp:precise` calls `_CIsin`, `_CIcos`, `_CIexp`, `_CIlog`, `_CIatan2`, `_CIsqrt` instead. Those go
to the UCRT SSE2 code: a behaviour change. **VS2022 `/fp:precise /Qfast_transcendentals` emits exactly VC7.1's
instruction sequences for these** (checked: `fsin`, `fcos`, `fptan`, `fpatan`, `fyl2x`, `fldl2e/frndint/f2xm1/fscale`,
`fsqrt`). With it, only `pow/asin/acos/fmod/floor/ceil` remain CRT calls:

* `pow`: UCRT SSE2 is bit-identical to MSVCR71 SSE2, so keep SSE2 enabled.
* `asin`, `acos`: differ under SSE2. Fix: two tiny wrappers that call the x87 path. Either
  `_set_SSE2_enable(0)` around the call (single-threaded simulation) or an x87 `fpatan` form checked against
  MSVCR71 by the probe. Or accept 1 ulp (Q4).
* `fmod`, `floor`, `ceil`: identical.

### 3.3 float → int conversions (measured)

VC7.1 calls `_ftol2` for every cast (x87 truncating `fistp` to 64 bits, low dword returned). VS2022 `/arch:IA32`
calls:

* `_ftol2_sse` for `(int)float` and `(int)double`;
* `_ftol2` for `(unsigned)` and `(__int64)`;
* `_ftoul2_legacy` for `(unsigned __int64)`.

`_ftol2_sse` uses `cvttsd2si` on an SSE2 CPU. In range, results are equal. 2,000,000 products held in ST0 at PC_64
gave 0 differences. **Out of range they differ:**

| value | VC7.1 `(int)` | VS2022 `(int)` |
|---|---|---|
| 3e9 | -1294967296 | -2147483648 |
| -3e9 | 1294967296 | -2147483648 |
| 4294967301 | 5 | -2147483648 |
| 1e20, 1e300 (and NaN, Inf) | 0 | -2147483648 |

The game relies on the x87 result in places: Kernel.cpp:52 notes "converted to short (undefined; x87 0x8000)", and
there are many `FtoU`/`RoundToUInt` helpers. **Fix (recommended):** one object `ftol_compat.cpp` that defines
`_ftol2_sse` as a jump to `_ftol2`. Then every cast keeps VC7.1's semantics, and no source change is needed. Its own
check: a unit test with the values above against the MSVCR71 results. `/fpcvt:BC` concerns only unsigned
conversions under SSE2 and is not needed at `/arch:IA32`. The test should confirm that VS2022's `_ftol2` /
`_ftoul2_legacy` keep the x87 low-dword behaviour; only `_ftol2_sse` was measured against VC7.1's semantics.

### 3.4 The rest of the CRT

| Area | Change | Action |
|---|---|---|
| printf `%f/%e/%g` | UCRT (since VS2019) prints the exact decimal value and breaks ties by the exact binary value (e.g. `%.0f` of 2.5 → "2"; MSVCR71 → "3"). MSVCR71 is not correctly rounded at long precision. 1,496 `sprintf` sites in 155 files, mostly UI text | Accept for the UI (Q5). Keep MSVCR71's output wherever the text is **data**: saves, `.rep`, ini written back, logs that tools read. Find those with a grep of `sprintf` into files (WP6) |
| printf conversions | UCRT also knows `ll z j t %F %a %n`-off (`%n` is disabled by default in UCRT!) | StabFmt.h `StabFmtNeed` must learn them (STAGE3_PLAN). Grep for `%n` in format strings |
| `atof` / `sscanf("%f")` | UCRT parsing is correctly rounded; MSVCR71's `strtod` was not always. 21 `atof` + 119 `sscanf` sites (data files, ini) | **Risk to simulation data.** WP6: a differential test feeds every float token of the game's data files (`.cfg`, `.sim`, `.dat` text, `communitypatches.ini`) to both CRTs' `atof` and lists the ones that differ. If any differ, link MSVCR71's algorithm as `Sh3Atof` (or accept, Q5) |
| `rand` / `srand` | the same LCG (214013 / 2531011), per thread in both | 12 sites: no change expected; unit-test the first 1000 values |
| `qsort` | same algorithm family; order of equal keys not guaranteed | 9 sites (SimData 7, EnvSim 1, MessageNet 1): test with equal keys against MSVCR71 (WP6). Use a stable sort only where order matters |
| `FILE` | opaque in UCRT | CampaignRadioMessages.cpp:232 → `feof` |
| `time`/`localtime`/`mktime` | 64-bit `time_t` by default | Check every place that stores a `time_t` in a struct that is saved or sent (`_USE_32BIT_TIME_T` is the fallback; Q-free: just fix the field to `int32_t`) |
| `new`/`delete` across modules | all 27 switch together to the same `vcruntime140`/`ucrtbase` heap | StateMachine.dll and Intro.dll are `/MT` (own CRT copy) in the original too. Keep them `/MT` in 3a (same ownership rules as v2.0); revisit in 3b |
| STL layout | `std::string` and the containers change size and layout. 159 `std::` uses in 39 files; exported classes with STL members change size | ENG_ASSERT_SIZE asserts on such classes will fire. **Re-derive them for the new STL.** No STL object may be in a saved or sent struct: audit (WP6) |
| `_controlfp` | x86 UCRT: also sets the SSE MXCSR rounding / masks (MSVCR71 did x87 only) | harmless: the game's SSE code (SeaFFT) does not depend on rounding |
| D3D9 FPU | `CreateDevice` without `D3DCREATE_FPU_PRESERVE` (OTLENG_dx.CPP:424) sets 24-bit precision; DoFrame sets `_PC_64` every frame (Main.cpp:168) | unchanged by the port; keep |
| `locale` | `setlocale` never called: the "C" locale in both | none |
| `/GS`, SafeSEH, DEP, ASLR | VS2022 defaults: `/GS`, `/DYNAMICBASE`, `/NXCOMPAT`, `/SAFESEH` | Behaviour: ASLR moves the DLLs. Everything the code does at fixed addresses must be gone (it is, since native mode). Keep `/BASE:0x10000000` + `/DYNAMICBASE:NO` in 3a so crash addresses map as today (Q7) |

---

## 4. Language and compiler issues

### 4.1 The all-TU compile probe (WP0, 2026-11-28): results

**Setup.** `stage3a_probe\wp0\allprobe_wp0.py` compiles every translation unit of the 27 images with `cl /c`
(full `/O2` code generation, so inline `__asm`, pragmas and `__declspec` were checked too; objects written to a
scratch folder and deleted; nothing linked, nothing run).

* **TUs:** 535. That is 352 for the 26 DLLs + Kernel (from `dll_recipes.py`), and 183 for sh3.exe (159 recipe
  members + CommunityPatches 21 + Modernization 2 + Stability 1). The earlier "~620" was an estimate. Also
  compiled separately (`tp_probe.py`): Sound's 22 third-party C files (libogg 1.0, libvorbis 1.0). They give
  **0 errors** (84 warnings: C4244 / C4305 / C4146).
* **Toolchain:** found through vswhere (`-latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64`),
  then `VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt` → 14.44.35207, `bin\Hostx64\x86\cl.exe`
  19.44.35230. Windows SDK 10.0.26100.0 (registry `InstallationFolder`).
* **Flags:** each TU's `build.json` flags, defines and `tu_options`, plus the recipe defines (`*_CP`,
  `KERNEL_MSAA`, ...), `STAB_ENABLED`, and for sh3.exe `CP_ENABLED MOD_ENABLED STAB_ENABLED STAB_EXE`. Added:
  `/arch:IA32 /fp:precise /Qfast_transcendentals /std:c++17 /EHsc`. No PCH: every TU compiled on its own, as
  section 1.2 proposes for 3a.
* **Includes:** VS2022 `include` + `atlmfc\include` (ATL 14), Windows SDK `ucrt/um/shared/winrt`, and last
  `E:\tools\dxsdk_jun10\Include`. The old `vs2003\atlmfc`, `psdk2003\iesdk` and `dxsdk_2003` paths were dropped.
* **Configurations:** (1) permissive (the `/std:c++17` default); (2) `/permissive-`; (3) `/permissive-
  /Zc:strictStrings-`, to separate the string-literal errors from the rest.
* **Counting:** "lines" are the error lines cl prints. A header error counts once per TU that includes the
  header. "Sites" are distinct file:line locations; a header site is counted in every image that sees it.

**Totals.**

| Configuration | TUs failed | error lines | distinct sites |
|---|---|---|---|
| C++17 permissive | **8** / 535 | **25** | **12** |
| C++17 `/permissive-` | 365 / 535 | 3,103 | 1,982 (1,953 of them string-literal constness) |
| C++17 `/permissive- /Zc:strictStrings-` | 64 / 535 | 248 | 29 |

**By class (distinct sites; with 1–2 examples).**

| Class | permissive | `/permissive-` | Examples | Fix |
|---|---|---|---|---|
| **String-literal constness** (`/Zc:strictStrings`, implied by `/permissive-`: C2664 / C2665 / C2440 / C2661) | 0 | **1,953** (2,852 lines) | `Kernel\Kernel.h(870)` `sTexture("VoidTexture", ...)` against `sTexture(char *, ...)`; `Kernel\Load.cpp(60)`; `Menubase\menucontrols.h(478)` `return ... : "";` from a `char *` function | 133 distinct callees. Most are **exported** engine APIs: `CCopyProp::CCopyProp` (734 sites), `CRuntimeProps::ExportClass` (178), `CIniFile::GetPrivateProfileStringPtr`'s `char *` default argument (156), `CGroupProp` (105), `SME::CAction::RegisterAction` (64), `sRuntimeClass::Create` / `GetRuntimeClass` (70), `CListProp` / `CInstanceProp` / `CStrProp` / `CAllocStrProp` / `CArrayProp`, ... Then 492 `char *p = "..."` / `return "..."` / default-argument sites. Making the parameters `const char *` fixes most of the call sites at once, but **it changes the decorated names of the exported functions** (see below) |
| Two-phase: member of a dependent base used unqualified (C3861 / C2065) | 0 | 7 | `Utils\TRuntime.h(128,134,136)` `target`, `GetRuntimeClass`, `Remove`; `Mission\MisNet.h(101)` `m_Flags` (also `Menu\ListModelCtl_ext.h(44)`, `Menu\SaveMsgs.cpp(105)`, `SH3\Pages\PageNetSession.cpp(224)`) | `this->` (TRuntime.h is used by 10 images: one header fixes 196 error lines) |
| Two-phase: non-dependent name declared after the template | 0 | 1 | `MessageNet\IMessageNet.h(290)` `EngFree` | declare it before the template |
| ATL 14 under `_WIN32_WINNT=0x400` (Intro only) | 0 | 6 (in `atlbase.h(3457..3477)`) | `GetThreadLocale` / `SetThreadLocale` not declared for NT4 | Intro's `_WIN32_WINNT` to `0x0601` (ATL 14 does not support NT4 targets) |
| for-scope (`/Zc:forScope`: VC7.1 let a `for` variable live on after the loop) | 5 | 5 | `SH3Sound\SdSubCtl.cpp(57,69)` `i`; `Menu\MapTools.cpp(1119-1126)` `p` | declare the variable before the loop (the same behaviour) |
| STL internals | 2 | 2 | `Multiplayer\Lobbies.h(88,107)` calls `std::vector::_Tidy()` (private in msvcp140) | `clear()` + `shrink_to_fit()`, or a swap with an empty vector |
| CRT `FILE` internals | 1 | 1 | `Mission\CampaignRadioMessages.cpp(232)` `fp->_flag & _IOEOF` | `feof(fp)` (already planned) |
| Missing header | 1 | 1 | `SH3\Pages\PageComMain_pch.h(25)` `<atlrx.h>` (decision 7) | see below. The TU stops at this point, so its other errors were measured separately |
| PCH device without PCH | 3 | 3 | `SH3\Pages\PageNetSync.cpp(85,96,398)` C2084 "already has a body": the `NETSTREAM_OOL` / `PAGENETSYNC_OOL` opt-ins are defined only in the TU's own PCH source (`build.json` `tu_options`) | define them for the TU (3a, no PCH) or remove the device (WP9). Not a VS2022 problem: VC7.1 fails the same way without the PCH |
| `goto` skips an initialization (C2362) | 0 | 3 | `Mission\CrewAI.cpp(2340)` `bearing` / `goto lost`; `Mission\CampaignRadioMessages.cpp(101)`; `Multiplayer\PageModes.cpp(536)` | scope braces or move the declaration (the permissive build only warns: C4533) |
| C1003 (error limit; the TU stopped) | 0 | 3 | `Particles\ParticleGenerator.cpp`, `SH3\Pages\PageBarracks.cpp`, `Menu\MapGrid.cpp` | an artefact of the string errors. The third configuration shows nothing else is hidden in them |

**Classes from STAGE3_PLAN that did not occur at all** (0 errors in both modes): implicit `int`, `throw()`
specifications, inline `__asm` (all 21 blocks compile at `/arch:IA32`, including SeaFFT's SSE `movaps`), `#pragma`
problems (the 2 `inline_depth` pairs, `pack`, `function`), `__declspec` (`naked`, `align(16)`, `noinline`,
`dllexport` / `dllimport`), `typename` / `template` keywords missing, binding a temporary to a non-const
reference, pointer-to-member without `&`, friend injection, `wchar_t` (no compile error; the export-name check
stays for WP3–WP6), the 241 `ENG_ASSERT_SIZE/OFFSET` + 36 `static_assert` (**all hold** under VS2022 x86 headers;
the STL-class asserts too, at least on the compile side). **The `StabFileExists` linkage clash is gone.** Only
`Stability\StabFile.h:19` declares it now (static), so there is nothing to fix.

**Per image** (lines / sites; header sites are counted in each image that sees them; ordered by the
`/permissive-` sites):

| Image | TUs | permissive: TUs failed | permissive: lines / sites | `/permissive-`: TUs failed | `/permissive-`: lines / sites | of which strictStrings sites | `/permissive- /Zc:strictStrings-`: lines / sites | classes (sites, `/permissive-`) |
|---|---|---|---|---|---|---|---|---|
| sh3.exe | 183 | 4 | 11 / 8 | 137 | 932 / 513 | 497 | 54 / 14 | strictStrings 497, two-phase (base member) 4, PCH device 3, for-scope 3, C1003 2, goto over init 2, atlrx.h 1, FILE internals 1 |
| SH3Sim.act | 37 | 0 | 0 | 35 | 333 / 265 | 265 | 0 | strictStrings 265 |
| SH3Controllers.act | 42 | 0 | 0 | 42 | 393 / 252 | 249 | 16 / 3 | strictStrings 249, two-phase (base member) 3 |
| EnvSim.act | 24 | 0 | 0 | 19 | 298 / 233 | 233 | 0 | strictStrings 233 |
| Particles.act | 3 | 0 | 0 | 2 | 165 / 163 | 162 | 0 | strictStrings 162, C1003 1 |
| CameraBehavior.act | 23 | 0 | 0 | 20 | 190 / 109 | 106 | 24 / 3 | strictStrings 106, two-phase (base member) 3 |
| SH3Collisions.act | 23 | 0 | 0 | 18 | 140 / 76 | 73 | 20 / 3 | strictStrings 73, two-phase (base member) 3 |
| SH3Sound.act | 15 | 1 | 8 / 2 | 14 | 149 / 67 | 62 | 60 / 5 | strictStrings 62, two-phase (base member) 3, for-scope 2 |
| Sound.act | 19 | 0 | 0 | 9 | 69 / 51 | 51 | 0 | strictStrings 51 |
| StateMachineCtl.act | 9 | 0 | 0 | 7 | 60 / 48 | 48 | 0 | strictStrings 48 |
| EffectManagers.act | 8 | 0 | 0 | 7 | 82 / 45 | 42 | 28 / 3 | strictStrings 42, two-phase (base member) 3 |
| Multiplayer.act | 54 | 3 | 6 / 2 | 12 | 48 / 38 | 35 | 7 / 3 | strictStrings 35, STL internals 2, goto over init 1 |
| LipsSync.act | 6 | 0 | 0 | 5 | 36 / 25 | 25 | 0 | strictStrings 25 |
| EventCamera.act | 3 | 0 | 0 | 2 | 30 / 23 | 20 | 8 / 3 | strictStrings 20, two-phase (base member) 3 |
| SimData.dll | 15 | 0 | 0 | 5 | 27 / 23 | 23 | 0 | strictStrings 23 |
| movietex.act | 2 | 0 | 0 | 1 | 20 / 20 | 20 | 0 | strictStrings 20 |
| anim.act | 3 | 0 | 0 | 2 | 14 / 14 | 14 | 0 | strictStrings 14 |
| BezierWaypoint.act | 2 | 0 | 0 | 1 | 12 / 12 | 12 | 0 | strictStrings 12 |
| Kernel.dll | 13 | 0 | 0 | 10 | 21 / 12 | 12 | 0 | strictStrings 12 |
| Utils.dll | 16 | 0 | 0 | 3 | 27 / 11 | 11 | 0 | strictStrings 11 |
| CameraManager.act | 3 | 0 | 0 | 2 | 16 / 10 | 7 | 8 / 3 | strictStrings 7, two-phase (base member) 3 |
| DrawLib.dll | 4 | 0 | 0 | 2 | 12 / 7 | 7 | 0 | strictStrings 7 |
| Intro.dll | 3 | 0 | 0 | 3 | 19 / 7 | 1 | 18 / 6 | ATL + `_WIN32_WINNT` 0x400 6, strictStrings 1 |
| property.dll | 2 | 0 | 0 | 1 | 4 / 4 | 4 | 0 | strictStrings 4 |
| FileManager.dll | 12 | 0 | 0 | 1 | 1 / 1 | 1 | 0 | strictStrings 1 |
| MessageNet.dll | 6 | 0 | 0 | 5 | 5 / 1 | 0 | 5 / 1 | two-phase (declared later) 1 |
| MissionEngine.dll | 3 | 0 | 0 | 0 | 0 | 0 | 0 | - |
| StateMachine.dll | 2 | 0 | 0 | 0 | 0 | 0 | 0 | - |

**Effort (compile fixes only).**

* **Permissive C++17: about half a day for all 27 images.** There are 12 sites:
  * for-scope ×5 (SH3Sound, sh3.exe Menu);
  * `vector::_Tidy` ×2 (Multiplayer);
  * `_flag` ×1;
  * the PCH opt-in defines ×3 (PageNetSync);
  * `atlrx.h` ×1. With `atlrx.h` given (see below), PageComMain.cpp compiles without errors.

  Kernel, the engine DLLs and 22 of the 26 DLLs have **zero** errors.
* **`/permissive-` on top**, without the string literals: 17 more sites. They are 7 `this->` in 3 headers, 1
  declaration order, 3 `goto`, and Intro's `_WIN32_WINNT`: about half a day.
* **`/Zc:strictStrings`**: 133 callees and ~490 literal-to-`char *` sites. This is mechanical but wide. The
  hardest images are sh3.exe (497 sites), SH3Sim (265), SH3Controllers (249), EnvSim (233), Particles (162) and
  CameraBehavior (106). For most of them, making the property-system and runtime-class constructors `const char *`
  in `property.h` / `Kernel.h` / `Utils` removes the bulk. About 3–5 days, mostly in the shared headers, then the
  leftovers per image.

**Warnings** (permissive, 8,475 lines; none is an error by default):

* noise: C4996 CRT deprecation 3,278 (→ `_CRT_SECURE_NO_WARNINGS`, `_CRT_NONSTDC_NO_WARNINGS`); C4291 placement
  `new` without a matching `delete` 2,776; C4595 inline non-member `operator new/delete` 1,698 (Kernel.h:209; C4595
  becomes an error in a later standard mode: make them non-inline in WP3); C4251 394; C4244 156; C4003 93 (the
  `CP_OPT` macro with empty arguments); C5033 `register` 33 (LAME headers).
* **real-bug candidates to look at in WP6 / WP10** (one site each unless noted):
  * printf formats: `sprintf` with too many arguments (C4474 ×5: `PageBarracks.cpp:7571`,
    `PageCareerHist.cpp:111,113`, `MisUnitsConfig.cpp:157,167`), a wrong argument type (C4477:
    `Utils\MiniDumper.cpp:245`, `Menu\MapGrid.cpp:201` `%.1f` with an `int`, `Menu\ListModelCtl.cpp:294` `%s` with
    a struct pointer), an unknown format character (C4476 `SH3Sim\Submarine.cpp:1112`);
  * `game\gameinfo.cpp:3143` an uninitialised `i` used (C4700);
  * `game\gameinfo.cpp:1788` a `bool & constant` that is always false (C4806);
  * `MessageNet\NetStream.inl:24` a shift by too large an amount (C4333);
  * precedence: C4554 at `Kernel\OTLENG_dx.CPP:304`, `menucontrols.cpp:530`, `GSByteOrder.cpp:39`;
  * `Menu\PeriscopeView.cpp:966` redefines `min` (C4005);
  * `CPHsieCore.cpp:69` C5046.

  Each is VC7.1-era behaviour that the stage-2 build has too, so 3a changes nothing by leaving them. They are
  listed for the stage-2 bug process.

**What this changes in the plan.**

1. **The compile volume is far lower than feared.** In permissive mode it is a few hours. No image is hard: the
   Kernel, SH3Sim, EnvSim and Multiplayer TUs compile with VS2022 almost unchanged. The "volume of compile
   errors" risk is gone. WP3–WP6 are dominated by linking, the CRT and the proof, not by compile fixes.
2. **`/permissive-` means 98% string-literal constness, and fixing that changes exported names.** `CCopyProp`,
   `CRuntimeProps::ExportClass`, `sRuntimeClass::*`, `SME::CAction::RegisterAction`, the `Menu*` setters, ... are
   `__declspec(dllexport)` / dllimport'ed across the 27 images. `char *` → `const char *` changes their
   decorated names. Rebuilt together that links fine (all 27 change at once). But it contradicts section 6.2's
   rule that export names must be equal to v2.0's, and any outside DLL that imports them by name (GWX-era
   plugins, if anyone still loads one) would no longer bind. **Recommendation:** in 3a build with
   `/permissive- /Zc:strictStrings-`. That keeps all the conformance checks except this one and costs only the 17
   sites. Make `/Zc:strictStrings` (the const-correct signatures) its own step in WP10 / 3b, after the v2.0
   interface comparison is no longer the yardstick. This refines decision 5 ("`/permissive-` after a first
   permissive build").
3. **`atlrx.h`: an option besides the replacement of decision 7.** The VS2003 `atlrx.h` compiles unchanged
   against ATL 14's `atlcoll.h` under VS2022: PageComMain.cpp builds with 0 errors in permissive mode, and under
   `/permissive-` only the string-literal errors remain. Microsoft later published `atlrx.h` as part of the ATL
   Server source release (Ms-PL, *to be verified before relying on it*). If that licence allows committing it, keeping
   the same regex engine is the zero-behaviour-change route for 3a. The std::regex / small-matcher replacement
   then moves to 3b. If not, decision 7 stands.
4. **D3DX June 2010 headers: no conflict.** The only TUs that need D3DX headers are Kernel's
   `Lights.cpp`, `OTLENG_dx.CPP` and `TEXMGR_dx.CPP`. All other "DirectX" users (Sound's `dsound.h`, Intro's
   `strmiids`, `d3d9.h` itself) take the Windows SDK headers without any error. With the old 2003 headers last on
   the path, `d3dx9.h`'s quoted `#include "d3d9.h"` silently picked the 2003 `d3d9.h`. With the June 2010 set
   (no `d3d9.h`) the Windows SDK's is used, whose `D3D_SDK_VERSION` is 32: Direct3DCreate9's argument
   (OTLENG_dx.CPP:322, 393; MultiSample.cpp:361) must be pinned to 31 explicitly, as section 2 says.
5. **Third-party C code** (libogg / libvorbis 1.0) compiles with VS2022 without errors; LAME's `register`
   warnings only.
6. Not rerun: the C++20 configuration of the old probe (C++17 is decided; C++20 adds the same string-literal
   errors plus more).

### 4.2 Language notes (written before the probe; kept for reference)

* STAGE3_PLAN's list: two-phase lookup, `for`-scope, implicit `int`, string-literal constness (`char *p = "..."`
  is an error under `/permissive-` and C++20), `throw()`, STL extensions, the `StabFileExists` linkage clash
  (Stability.h vs StabFile.h, C2375). *WP0: only for-scope, two-phase (8 sites) and string-literal constness
  occur; the `StabFileExists` clash no longer exists.*
* VC7.1-isms likely in a reconstruction (*WP0: none of these produced an error*):
  * `__FILE__`-relative includes;
  * friend injection;
  * `typename` missing in templates (TVector, TConfiguratorCtl, the TMisNetMsg family);
  * pointer-to-member without `&`;
  * binding a temporary to a non-const reference;
  * a `bool` member used as an int (SubTorpedoSys m_b38, A3-REV-09);
  * `operator new` defined per DLL (`TRUNTIME_PLAIN_NEW`);
  * `wchar_t` as a native type (`/Zc:wchar_t` is the default now, VC7.1's was `unsigned short`: any exported
    function with `wchar_t` in its signature changes its mangled name, so check the exports).
* **Recommendation (updated after WP0, 4.1):** C++17, `/Zc:wchar_t`, `/W3`. First a permissive build (12
  sites). Then `/permissive- /Zc:strictStrings-` for 3a (17 more sites). Then `/Zc:strictStrings` as its own WP10 /
  3b step, because it changes exported names.

**Floating-point model (measured, `fp2.cpp`):**

| | VC7.1 /O2 | VS2022 /fp:precise | /fp:precise /Qfast_transcendentals | /fp:fast |
|---|---|---|---|---|
| sin cos tan atan atan2 log log10 exp sqrt | inline x87 | CRT `_CI*` (SSE2 dispatch) | **inline x87, same sequences** | inline x87 |
| `float t = a*b; float u = t + c;` | kept at x87 precision (no store) | rounded to float at each assignment (`fstp dword` / `fld`) | rounded | kept |
| function result `return a+b+c` | unrounded ST0 | rounded to float | rounded | unrounded |
| reassociation | **yes** (VC7.1 reordered `tr()`'s sum) | no | no | yes (a different order) |
| `a / 3.0f` | `* 0.33333334f` (reciprocal) | `fdiv 3.0` | `fdiv 3.0` | reciprocal |
| `x != x` (NaN test) | correct (`fucompp`) | correct | correct | **folded to `false`** |

No VS2022 mode reproduces VC7.1 bit for bit: VC7.1's own x87 register allocation decides what is rounded.
`/fp:fast` is closest in precision, but it deletes NaN tests. The stage-2 fixes use them:

* SH3Sim/Airplane.cpp:329 `STAB_DO(if (roll != roll) roll = 0)` (SIM-03);
* the P4b NaN-preserving forms `if (!(a >= b))` in EnvSim (SEnvMgr.cpp:1063, 1388, 1554, 1695, 2293; ShipWake.cpp
  460-700);
* CameraBehavior (ElasticPendulum.cpp:141, Optical.cpp:144);
* game/font.cpp:325, 358.

**Recommendation: `/arch:IA32 /fp:precise /Qfast_transcendentals`, plus `ftol_compat` (3.3) and the
asin/acos wrappers (3.2).** It is IEEE-faithful (NaN logic as in v2.0) and deterministic between machines that run
the same binary. It keeps VC7.1's transcendental instructions. It differs from v2.0 only in the last bits of float
intermediates, which v2.0 itself does not keep stable across code changes. Equal behaviour is then shown by the
tests of section 6 with tolerances, not by bit equality.

**Layout:** `#pragma pack`, `bool` (1 byte), `enum` (4 bytes) and `long double` (= `double` in MSVC) are all the same
in VS2022 x86. `wchar_t` changes (above). `time_t` becomes 64-bit (3.4). The STL changes (3.4). The 241
`ENG_ASSERT_*` + 36 `static_assert` must all compile: a failing one names a layout change.

**/GL / LTCG:** Kernel and SH3Sim were `/GL`. Keep `/GL` for exactly those two in 3a (cross-TU inlining was part
of the summation order the K3/K1 fixes protect, Kernel `KERNEL_K1_ACTION_ORDER`). Other projects: no `/GL`.

**Toolset version:** the probe printed `_MSC_FULL_VER=194435225` for the toolset folder `14.44.35207`. The cl file
version and the toolset folder number differ, so pin both: `VCToolsVersion` (folder) and `_MSC_FULL_VER`.

---

## 5. Build system: recommendation

**MSBuild: a committed `sh3.sln` with one `.vcxproj` per image, a shared `props/` set, and `build.cmd` as a
thin wrapper.**

| Criterion | MSBuild .sln/.vcxproj | CMake | Python driver (today's model) |
|---|---|---|---|
| opens in the user's VS2022, debugger, IntelliSense | native | via CMake support; generated projects | no (only "open folder") |
| clone in any path | yes (`$(SolutionDir)`) | yes | yes |
| per-TU flags (`/Ob2`, defines, the two `/GL` projects, `/MT` ones) | per-file metadata | yes | yes |
| 27 images with import-lib dependencies | `ProjectReference` (builds in order, links the .lib) | `target_link_libraries` | hand-written order (`build_order`) |
| toolset pin | `VCToolsVersion` in `Directory.Build.props` selects an installed side-by-side toolset, errors if it is missing | needs `-T version=` | own check |
| extra install | none | CMake (bundled with VS, but a second system) | Python + the build tooling |
| ini copy, version check | `Directory.Build.targets` / post-build `Copy` | `add_custom_command` | trivial |

Layout:

* `build/vs2022/sh3.sln`, `build/vs2022/<Image>/<Image>.vcxproj`.
* `Directory.Build.props`: Win32 only, v143, `/arch:IA32 /fp:precise /Qfast_transcendentals /W3 /EHsc /O2`, the
  common defines, `STAB_ENABLED`, Windows SDK include / lib.
* One `.props` per project for its defines (generated **once** from `dll_recipes.py` + `build.json` by a
  throw-away script, then maintained by hand).
* **Finding VS: no fixed path anywhere.** `build.cmd` calls
  `"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find MSBuild\**\Bin\MSBuild.exe`
  and runs `MSBuild sh3.sln /p:Configuration=Release /p:Platform=Win32 /m`. Inside VS the user simply opens the
  .sln.
* **Version pin (two layers):**
  1. `Directory.Build.props` sets `<VCToolsVersion>14.xx.yyyyy</VCToolsVersion>`. MSBuild uses exactly that
     side-by-side toolset, wherever VS is installed. A `Directory.Build.targets` `<Error Condition=...>` names the
     VS Installer component to add when the folder `$(VCToolsInstallDir)` does not exist.
  2. A forced-include header `build/vs2022/toolchain_check.h` (`/FI`) with
     `#if _MSC_FULL_VER != 1944xxxxx #error ...`. This also catches a build outside MSBuild.
  * The version to pin is chosen in WP0 from what the reinstalled VM and the user's desktop can both install as
    "MSVC v143 - VS 2022 C++ x64/x86 build tools (v14.xx)". 14.44.35207 was the one on this VM before the
    reinstall.
  * The Windows SDK version is pinned the same way (`WindowsTargetPlatformVersion`).
* Third-party: Sound's libvorbis / libogg as two static-library projects whose source folder is the verified
  `third_party.py` extract (`$(SH3_THIRD_PARTY)`, set by `build.cmd` after `third_party.py verify`, never
  committed). The binkw32 import library comes from a committed `.def`.
* Output: `build/vs2022/out/Release/` in the game folder's layout. A post-build step of `sh3` copies
  `dist\communitypatches.ini` next to `sh3.exe`.
* **No Python needed to build.** Python stays for the tests and `third_party.py`.

---

## 6. Proof of equal behaviour

### What exists

* Native suites: `src/tests/<X>/run_tests.py` for CommunityPatches, FileManager, game/{font, gameinfo,
  GameInfoSensor, Sea, TerUtils}, Kernel, menubase, Mission, Modernization, SH3, sh3commands, SimData, Stability
  (68 test .cpp). They are **wired to VC7.1** through `re/tools/cc.py` (e.g. `src/tests/Stability/run_tests.py:12`).
  `game/gameinfo` and `game/Sea` have not linked since v1.0.
* `re/tests`: 81 pytest files, mostly the byte-matching tooling (archive in 3b). `check_dll.py` compares exports,
  ordinals, exported vftables and data against an original: reusable as an interface check (v2.0 image against 3a
  image).
* Manual: `docs/stability/PLAYTEST.md`.
* Facts that help:
  * A **load replays the recorded message log as a network client**: the recorded state lands on remote copies
    (docs/stability/AI_AFTER_LOAD.md:26, 461). A v2.0 save therefore does not need bit-equal physics to load
    the same in 3a.
  * `g_bRecord` runs the game on a **fixed 0.01 s clock** (Main.cpp DoFrame).

### The minimal set (in this order)

1. **Native suites on both toolchains** (WP8): `run_tests.py --toolchain vc71|vs2022` (vswhere for the latter).
   Every suite that passes under VC7.1 must pass under VS2022.
2. **Interface check:** `check_dll.py v2.0-image 3a-image` for all 26 DLLs.
   * Must be equal: export names, ordinals, exported vftable slot counts, exported data sizes.
   * Allowed to differ: the CRT imports, MSVCR71 → api-ms-win-crt.
   * Plus the 241 layout asserts compiled under VS2022.
3. **Differential function tests: the same function, two compilers** (WP8, the core of the float proof).
   * A test DLL is built twice from the same sources, by VC7.1 with v2.0's flags and by VS2022 with 3a's.
   * A driver feeds both the same inputs: random ones plus inputs recorded from a play session.
   * Targets: the simulation step pieces (SH3Sim Hydro / Ship / Submarine motion, Torpedo, Sensor detection), the
     weather and time (EnvSim `SEnvMgr` Julian day / sun / moon, the weather cycle, GlobalWind), the TDC
     (`Mission/MisTDC.cpp`, CrewAI aiming), the community-patch calculators (`CPHsie*Calc`, `CPStieblerCmdCalc`,
     `RoundNearestEven`), Kernel math (`Math.cpp`, transforms).
   * Pass rule:
     * integer, bool and enum outputs and every branch taken are **equal**;
     * floats within a stated ulp budget per function (start at 4 ulp; listed exceptions);
     * iterated functions (N steps at a fixed dt) report the drift growth, which must stay bounded (no
       divergence).
   * The test also covers `ftol_compat`, the asin/acos wrappers, `atof` on all data-file tokens, `qsort` with
     equal keys, and `rand`.
4. **Save → state dump** (WP8; a switch `[Debug] StateDump=1`, off by default, in both v2.0 and 3a builds).
   * Load a save, run M seconds with `g_bRecord`'s fixed clock and no input, then write every unit's id, type,
     position, heading, speed, damage, the environment (time, weather state, wind), the player boat (depth, fuel,
     battery, torpedo tubes), crew and career fields.
   * Compare v2.0 against 3a: discrete fields equal, floats within tolerance (start: 1e-4 relative, 0.01 m
     absolute after 60 s).
   * Save set: the user's own saves plus one per campaign phase. The same comparison also covers the
     `[Stability]` switches: run the set with `Enabled=0` and `=1`.
5. **Save bytes:** a save made by 3a from a loaded v2.0 save, compared byte for byte with the save v2.0 makes from
   the same load. Expected to differ only in float fields: list and judge them. Cross-load in both directions.
6. **`.rep` / message stream:** MessageNet already serialises everything. A logging switch writes each sent and
   received message (type, length, bytes). Replay the same `.rep` in both builds: the message sequence must be
   equal, float fields within tolerance.
7. **ini:** both builds dump the effective `communitypatches.ini` values at start: equal.
8. **PLAYTEST.md** in full, once, on the user's desktop.

Multiplayer between a v2.0 and a 3a machine is **not** a goal. Floats differ in the last bits, so the builds may
diverge. 3a hosts with 3a only. Same-build multiplayer is deterministic as before (one binary, one compiler).

---

## 7. Work breakdown

Sizes: S ≈ ½–1 day, M ≈ 2–4 days, L ≈ 1–2 weeks of agent work.

| WP | What | Depends on | Size | Parallel with |
|---|---|---|---|---|
| **WP0** | VS2022 back on the VM. Choose and record the pin (toolset + SDK). Rerun the all-TU compile for the error classes per image. **Done 2026-11-28** except the D3DX link probe, which moved to WP1. Pin 14.44.35207 / 194435230 / SDK 10.0.26100.0, the desktop confirmed equal; compile results in 4.1 | reinstall | S | – |
| **WP1** | **Third-party first:** the D3DX link probe against the June 2010 `d3dx9.lib` (`E:\tools\dxsdk_jun10\Lib\x86`) and the four-function comparison with the 2003 library (decision 2). The setup step that extracts the June 2010 files from `DXSDK_Jun10.exe` (cabinets, `expand -F:`, SHA-256 check). libogg / libvorbis built by VS2022 (they compile: 4.1). binkw32 `.def`. ATL component present. The `atlrx.h` licence question (4.1, item 3) | WP0 | S–M | WP2 |
| **WP2** | Build-system skeleton: `sh3.sln`, `Directory.Build.props/targets`, the vswhere wrapper `build.cmd -VS2022` (the old `build.cmd` stays for the VC7.1 build), the pin check, `toolchain_check.h`, `ftol_compat.cpp`, the June 2010 D3DX include / lib path from the setup step (no `d3dx_min.h`: decision 2), the ini copy. One trivial project builds end to end | WP0 | M | WP1 |
| **WP3** | **Kernel.dll** (everything depends on it): compile fixes (none in permissive mode: 4.1), `/GL`, D3DX, `D3D_SDK_VERSION` 31, layout asserts, MSAA. Then `check_dll` against v2.0 | WP1, WP2 | M | – |
| **WP4** | The engine DLLs: property, StateMachine (/MT), MessageNet, FileManager, Utils (+ .rc), SimData, MissionEngine, DrawLib. Exported STL classes: re-derive the size asserts (WP0: they all still compile). Compile fixes: MessageNet one declaration order (`/permissive-`), nothing else | WP3 | M | – |
| **WP5** | The 18 plugins, in two parallel streams once WP4's import libs exist. (a) small: anim, BezierWaypoint, movietex, LipsSync, EventCamera, CameraManager, CameraBehavior, StateMachineCtl, Particles, EffectManagers, SH3Sound, Intro (/MT, ATL). (b) large: SH3Sim (/GL), EnvSim, SH3Collisions, SH3Controllers, Sound (+ third-party), Multiplayer (GameService). Compile fixes (4.1): SH3Sound for-scope ×2, Multiplayer `vector::_Tidy` ×2 + 1 `goto`, Intro `_WIN32_WINNT` 0x0601, the `this->` in TRuntime.h (shared). Link, CRT and per-plugin checks dominate | WP4 | L (the compile part: under a day) | 5a ∥ 5b, ∥ WP6 |
| **WP6** | sh3.exe: ~180 TUs, ATL, `/LARGEADDRESSAWARE`. Replace the link devices (`/FORCE:MULTIPLE` → one definition of CrewAI's four helpers; the 3 aliases → one name each); link against our import libs instead of implibdata; the compile fixes of 4.1 (`_flag`, for-scope ×3 in MapTools, PageNetSync opt-in defines ×3, MisNet.h `this->`, `goto` ×2, `atlrx.h`); StabFmt `ll/z/j/t/%F/%a`; the SeaFFT alignment `static_assert`. The CRT audits: printf-into-data, `atof` / `sscanf` tokens, STL / `time_t` in saved structs | WP4 (import libs) | L | WP5 |
| **WP7** | First run in a copy of the game folder (the user runs it): starts, menus, a mission, save / load. Fix what breaks | WP5, WP6 | M | – |
| **WP8** | The proof (section 6): native suites on both toolchains; the differential-function harness; the state-dump switch in both branches (v2.0's in its own commit on `SH3-Premodernization`, behind a switch, off by default); the save, `.rep` and ini comparisons; the report | WP2 (harness), WP7 (game runs) | L | WP5–WP7 (harness and tests can start early) |
| **WP9** | 3b, the device removal, one kind per commit, with the WP8 comparisons rerun after each kind: Placeholder TUs; naked ICF nodes; byte-matching defines (one each); PCH headers; pinned matches; FITTED emission and length devices and the `volatile` ones; `/OPT:WIN98`; re/ tooling to an archive folder | WP8 green | L | – |
| **WP10** | `/Zc:strictStrings` (4.1: 133 callees, ~1,950 sites, most of them through the property / runtime-class constructors; changes exported names, so after the v2.0 interface comparison), the warnings of 4.1 at /W3 to zero (the printf-format ones first) | WP7 | M | WP9 |

Rough total: 4–6 weeks of agent rounds (WP0 found the compile fixes small: about a day for all 27 images in permissive mode); WP5 and WP8 are the long poles, now through linking, the CRT audits and the proof.

### Risks

| Risk | Likelihood | Effect | Mitigation |
|---|---|---|---|
| Float results differ from v2.0 (codegen: VC7.1 keeps intermediates unrounded and reassociates; /fp:precise rounds) | **certain**, last bits | the simulation drifts slightly after a load; v2.0 ↔ 3a multiplayer is not possible | tolerance-based proof (6.3–6.6); same-build determinism unaffected; the load replay applies recorded state |
| CRT math via SSE2 (sin / cos / tan / asin / acos differ by 1 ulp in 0.1–17% of cases) | certain without action | as above | `/Qfast_transcendentals` (inline x87 as VC7.1); asin/acos wrappers; keep SSE2 for pow (bit-identical) |
| `(int)` of out-of-range / NaN floats gives 0x80000000 instead of x87's low dword | certain where it happens | wrong values where the code relies on x87 wrap (Kernel.cpp:52 kind) | `ftol_compat.cpp` (`_ftol2_sse` → `_ftol2`) |
| `/fp:fast` chosen for "closeness" | – | deletes NaN tests of the stage-2 fixes | do not use `/fp:fast` |
| 2003 static d3dx9.lib does not link (old EH / `_ftol` / stdio symbols) | medium | Kernel cannot link | shim object, else the 4-function replacement (+ d3dcompiler_47 `D3DAssemble`, offline token test) |
| `atof` / `sscanf` parse data-file floats differently (UCRT correctly rounded) | low–medium | data values 1 ulp off | token-by-token differential test; MSVCR71-compatible parser if needed |
| printf of floats into saves or text data differs | low | text differences in files | audit; only UI text is allowed to change |
| STL layout change breaks an exported class or a saved struct | medium | crash or a corrupted save | ENG_ASSERT_SIZE asserts; audit; all modules switch together |
| `wchar_t` native changes mangled export names | low | check_dll fails, link errors | `/Zc:wchar_t` and fix the signatures (or `/Zc:wchar_t-` in 3a, Q2) |
| Compiler update on the user's desktop changes codegen | medium | the two machines build different binaries | the `VCToolsVersion` pin + `_MSC_FULL_VER` `#error` |
| The volume of compile errors under VS2022 | **measured (WP0): low** | permissive 12 sites; `/permissive- /Zc:strictStrings-` +17 | `/Zc:strictStrings` (1,953 sites) deferred to WP10 |
| ASLR / DEP defaults | low | crash addresses no longer match the maps | `/DYNAMICBASE:NO` + fixed base in 3a (Q7) |

---

## 8. Questions for the user

1. **Build system.** MSBuild `.sln` + one `.vcxproj` per image, opened directly in VS2022, with `build.cmd`
   finding MSBuild through vswhere (no fixed install path), or CMake, or keep the Python driver?
   *Recommendation: MSBuild .sln.*
2. **C++ standard and conformance.** *Recommendation: C++17 with `/permissive-`* (C++20 adds nothing the port
   needs and breaks more old code). Reached in two steps: first a running build in permissive mode, then
   `/permissive-` per module. Also: native `wchar_t` (`/Zc:wchar_t`, the modern default; it may change a few
   export names) or VC7.1's `unsigned short` in 3a? *Recommendation: native, fix the signatures.*
3. **D3DX9.** (a) Keep the 9.0a static library (the same code as v2.0; needs a CRT shim; a dead end for x64).
   (b) Replace the 4 functions (matrix multiply, `D3DAssemble` from Windows' d3dcompiler_47, box filter, surface
   load). (c) Depend on `d3dx9_43.dll` (needs the DirectX end-user runtime). *Recommendation: (a) for 3a if it links
   cleanly in WP1, with (b) prepared for 3c. (b) at once if (a) needs more than a small shim. Not (c).*
4. **Float model and CRT math.** *Recommendation: `/arch:IA32 /fp:precise /Qfast_transcendentals` +
   `ftol_compat` (VC7.1 cast semantics) + UCRT SSE2 left on (pow / exp / log / atan bit-identical to today's
   MSVCR71) + x87 wrappers for asin/acos.* Accept that float intermediates differ from v2.0 in the last bits and
   prove equal behaviour with tolerances. The alternative, `_set_SSE2_enable(0)` everywhere, makes pow / exp / log /
   atan differ from today instead. `/fp:fast` is not acceptable (it deletes the NaN checks of the stage-2 fixes).
   Do you accept "the same within tolerance, same-build multiplayer only" as the 3a definition of identical?
5. **CRT text conversions.** UCRT prints and parses floats correctly rounded (`%.0f` of 2.5 = "2"). Accept that
   for UI text, and make data files / saves / `.rep` use MSVCR71-compatible routines only if the differential test
   finds a difference? *Recommendation: yes.*
6. **Pinned compiler version.** The VM is being reinstalled with a newer 17.14 toolset and your desktop's version is
   unknown. Pin one "MSVC v143 build tools 14.xx" side-by-side component that you install on both machines (VS
   Installer, Individual components), checked at build time, rather than "whatever VS2022 has". Please tell me the
   toolset version on your desktop (`VS Installer → Modify → Individual components`, or the folder names under
   `VC\Tools\MSVC`). *Recommendation: pin the newest toolset both machines can have, set in WP0.*
7. **ASLR.** Keep the fixed bases and `/DYNAMICBASE:NO` in 3a (crash addresses stay comparable with the maps), and
   turn ASLR on in 3b? *Recommendation: yes.*
8. **StateMachine.dll and Intro.dll** were static-CRT (`/MT`) originally. Keep `/MT` in 3a (the same heap
   ownership as v2.0), or move them to `/MD` with the rest? *Recommendation: keep /MT in 3a; decide in 3b.*
9. **The state-dump switch** needed for the proof must also go into the v2.0 reference build (a small,
   default-off addition on `SH3-Premodernization`, which otherwise stays untouched). Allowed?
   *Recommendation: yes; without it the save comparison has nothing to compare against.*
10. **Order of device removal.** Start WP9 only after the 3a proof is green (cleaner bisecting), or remove the
    Placeholder TUs / naked nodes / alias fillers already during the port, where they get in the way?
    *Recommendation: the link devices (`/FORCE:MULTIPLE`, aliases, implibdata, Placeholders) during the port (WP6/WP7:
    they do not fit a natural VS2022 link anyway); the source-level FITTED devices after the proof.*
