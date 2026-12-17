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
   same build; loading v2.0 saves must work (a load replays messages, not physics). **Changed 2026-11-29 (the
   user): clean break with the v2.0 / vanilla save format.** A load re-runs the mission engine, which must decide
   bit for bit as the saving build did (WP8 finding, section 6.4), so 3a loads its own saves, not v2.0's. The save
   system becomes a state snapshot in **3b** (before x64: the x86 and x64 VS2022 builds must load each other's
   saves); a converter for old saves is a possible later tool. No "refuse old saves" marker (the user).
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
| Sound.act | Sound (+ mpglib/) | 19 | /MD | | Kernel, dsound, WinMM, property, user32, Ole32, Utils, Uuid, **libvorbis 1.0 + libogg 1.0** (built from source), LAME 3.96.1 tables (included) (since 2026-12-17: libvorbis 1.3.7 + libogg 1.3.6, dr_mp3 instead of mpglib/ and LAME) | name-only .def |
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
| libogg 1.0, libvorbis 1.0 + vorbisfile, LAME 3.96.1 mpglib excerpts (since 2026-12-17: libogg 1.3.6, libvorbis 1.3.7, dr_mp3 0.7.4; LAME gone) | Sound.act | compiled from verified release archives (`re/tools/third_party.py`, `data/third_party.json`) |
| ubi.com GameService | Multiplayer | **our reconstructed source** (`Multiplayer/GameService/Source/*`, `GameServiceSDK/GSLobbyStub.cpp`): no binary library |
| ATL 7.1 | sh3.exe (atlcoll, atls.lib), Intro (static ATL) | VS.NET 2003 disc |
| MSVCP71 import library | most DLLs, sh3.exe | committed names (`implib:msvcprt`) |

---

## 2. SDK and third-party dependencies under VS2022 x86

**WP1 done (2026-11-28)** on the pinned toolset (14.44.35207, cl 19.44.35230, SDK 10.0.26100.0). Everything links
with VS2022 x86. The setup and build scripts are in `vs\setup\` and `vs\thirdparty\` (see `vs\thirdparty\README.md`).
The probes and comparison harnesses are in `%TEMP%\claude\wp1\` (`d3dx\`, `vorbis\`, `bink\`, `atl\`, `sdklibs\`,
`linkprobe\`).

| Dependency | VS2022 x86 | Evidence / notes | Behaviour vs. v2.0 |
|---|---|---|---|
| **D3DX9 June 2010 (`d3dx9_43.dll`)**: decision 2 | **Links.** A VS2022 x86 DLL that calls the four functions links against `dxsdk_jun10\Lib\x86\d3dx9.lib` and imports `D3DXMatrixMultiply`, `D3DXAssembleShader`, `D3DXFilterTexture` and `D3DXLoadSurfaceFromMemory` from `d3dx9_43.dll` (`linkprobe\`). The headers go on the include path after the Windows SDK | **Setup:** `vs\setup\dxsdk_jun10.py --exe DXSDK_Jun10.exe [--tools DIR \| --dest DIR]`. It checks the exe's SHA-256 and finds the two MSCF cabinets by scanning (0x5f800, 512,847,737 bytes; 0x1e976779, 86,207,903 bytes). Both are SHA-256 checked. Windows' `expand.exe -F:` runs for `d3dx9*.h`, `d3dx9math.inl`, `dxsdkver.h` and `d3dx9.lib`, and the result must be exactly the 14 expected files. Each is checked against its SHA-256 and copied to `Include\` and `Lib\x86`, `Lib\x64`. The exe is never run. A dest that already verifies is left alone, and a file with other content is never overwritten. Run into a scratch folder, it **reproduces `E:\tools\dxsdk_jun10` byte for byte** (`diff -r`: identical), in about 5 s | Four-function comparison with the 2003 static library: see "D3DX: 2003 vs. June 2010" below. **Identical:** matrix multiply and shader assembly. **Last-bit:** filters and conversions on uncompressed formats. **Different:** DXT compression, which the game uses (`bGenericCompression`). A new runtime dependency: the DirectX End-User Runtime |
| D3DX9 static (9.0a), the v2.0 library: not chosen | not probed (no longer needed) | `dumpbin /symbols`: 219 external names, among them the old-CRT ones (`__ftol`, `__EH_prolog`, `__imp__sprintf`, ...) | the reference of the comparison |
| D3DX9 Dec 2004 static | – | `E:\tools\Microsoft DirectX 9.0 SDK (December 2004)` | – (x64 only matters in 3c, and decision 2 covers x64 too: `Lib\x64\d3dx9.lib` is extracted) |
| d3d9.h / d3d9.lib | Links (Windows SDK) | Windows SDK `D3D_SDK_VERSION` is 32; the game passes 31 (KernelImpl_D3D.h:6): pass 31 explicitly. `Direct3DCreate9(31)` works against the Windows SDK `d3d9.lib` (the comparison test uses it) | none if 31 is kept |
| dsound | Links (Windows SDK `dsound.lib`) | The DirectSound IIDs are **not** in the Windows SDK's `dsound.lib` / `uuid.lib` (they are in `dxguid.lib`). Sound.cpp defines them itself (`#include <initguid.h>` before `dsound.h`, line 5), so no `dxguid.lib` is needed. Probe: Sound's list `dsound winmm ole32 uuid user32` links | none |
| strmiids, Vfw32, WS2_32, WSock32, WinInet, ShLwApi, WinMM, Version, AdvAPI32, Ole32, Uuid, User32, Gdi32, Shell32 | **Link**: one probe DLL per image group (Kernel, Sound, movietex, Multiplayer, MessageNet, sh3.exe, Intro) with exactly the recipe's list, referencing the APIs / GUIDs the sources use (`sdklibs\probe.py`); no unresolved symbols | VS component `Microsoft.VisualStudio.Component.Windows11SDK.26100` (present) | none |
| DirectInput, EaxMan.dll | not used | no `DirectInput*Create`; `g_pEaxManager` is never set | – |
| **binkw32** | **Works.** `vs\thirdparty\binkw32\make_binkw32_lib.py --out ...\binkw32.lib [--dll <game>\binkw32.dll] [--check-image <game>\movietex.act]` | **A plain `lib /def:` cannot do it:** VS2022's lib turns `BinkOpen@8` into the import name `BinkOpen@8` (name type NO_PREFIX), and `_BinkOpen@8` into the symbol `__BinkOpen@8`. Neither binds to the DLL's export `_BinkOpen@8`. (VC7.1's link gave NAME_UNDECORATE; stage 2's `mt_implib.py` patches it.) The script reads `binkw32.def` (the 9 functions movietex.cpp calls), compiles one `dllexport __stdcall` stub per name, and builds the library with `lib /def /name:binkw32.dll stubs.obj`, which gives name type NAME and import name `_BinkOpen@8`, as RAD's library. Checked: all 9 names are exported by the game's binkw32.dll; movietex.act's 9 binkw32 imports are exactly these; a probe DLL that includes movietex's `bink.h` and calls all 9 links and imports `_BinkOpen@8` ... `_BinkCopyToBuffer@28` from binkw32.dll | none |
| **libogg 1.0 / libvorbis 1.0** (+ vorbisfile) | **Builds.** `vs\thirdparty\build_third_party.py --out DIR [--root R] [--search DIR]`: `third_party.extract` (verify, else extract from the verified archives found locally; never downloads), then VS2022 cl with the manifest's flags and defines + `/arch:IA32 /fp:precise /Qfast_transcendentals`, VS2022 lib | Proven offline: into an empty root, with `--search E:\tools\third_party\_downloads`, all three archives are found by SHA-256, extracted and verified (LAME's derived excerpts too), and both libraries built | **Not bit-identical**, see "Ogg Vorbis decode" below: 16-bit PCM differs in 0.004–0.03% of the samples, always by 1 LSB |
| LAME 3.96.1 mpglib excerpts | header excerpts only (no library): Sound's `mpglib\*.cpp` include `<root>\lame-3.96.1\derived` | written and verified by the same extract step | part of Sound's own TUs (they compile: WP0). Removed 2026-12-17 with the mpglib port (dr_mp3 replaces it; STAGE3_PLAN 3c) |
| ubi.com GameService | Ours: compiles with the rest | Winsock 1/2 only | as any game TU |
| **ATL** | **Present and links.** VS component `Microsoft.VisualStudio.Component.VC.ATL` (vswhere: installed); `atlmfc\include` has `atlbase.h`, `atlstr.h`, `atlcoll.h`, ...; `atlmfc\lib\x86\atls.lib` | Intro-like probe (dshow + `atlbase.h`, `CComPtr`, `CComCriticalSection`, `USES_CONVERSION`/`W2A`, `CLSID_VideoMixingRenderer9`, `/MT`, `_WIN32_WINNT=0x0601`) links with `LIBCMT` + auto-linked `atls.lib`, without warnings. Comms-page-like probe (`atlbase.h` + `atlstr.h` + `atlcoll.h`: `CStringA`, `CAtlArray`, `CAtlMap`, `/MD`) links and runs. **`atlrx.h` is not in ATL 14** (decision 7: replaced in WP6 by std::regex or a small matcher; the licence question of 4.1 item 3 is moot then) | `CAtlArray` growth policy may differ (memory only) |

### D3DX: 2003 vs. June 2010 (the four functions)

**Method** (`%TEMP%\claude\wp1\d3dx\`): one test source, `d3dxcmp.cpp`, is built twice. One build uses VC7.1 with
the DirectX 9.0a headers and the static `d3dx9.lib` (the v2.0 library), with msvcr71. The other uses VS2022 with
the June 2010 headers and `d3dx9.lib`, so it calls `d3dx9_43.dll`. Both builds get the same inputs and dump the
outputs, and `cmp.py`, `cmp_surf.py` and `analyze.py` compare them. Surfaces need a device only to create
`D3DPOOL_SCRATCH` resources. It was a **`D3DDEVTYPE_NULLREF` device on a hidden window that is never shown**; it
was created without `D3DCREATE_FPU_PRESERVE`, as Kernel does, with `_PC_64` afterwards, as SH3/Main.cpp does.
NULLREF worked in both builds. All D3DX calls returned S_OK in both.

* **`D3DXMatrixMultiply`: bit-identical.** The test used 102,000 matrix pairs:
  * 40,000 uniform [-1,1];
  * 40,000 with exponents 2^-20..2^20;
  * 5,000 small integers;
  * 15,000 affine world transforms (rotation·scale + translation up to 1e5);
  * 2,000 with specials (±0, ±inf, NaN, denormals, 3.4e38).

  Each pair was multiplied in the three forms Kernel uses (separate output, as at OTLENG_dx.CPP:1318; in place on
  the first operand, as at :1397; in place on the second), at x87 precision 24, 53 and 64 bits. All 14.7 million
  floats are bit-equal (NaN payloads too), and each library is precision-independent (SSE code).
* **`D3DXAssembleShader`: identical token streams.** The test covered all 14 shader sources the game assembles,
  copied verbatim from the sources and passed with `strlen` as the game does:
  * vertex shaders: Clouds, ShipWake, Particles, BumpMap VS, terrain VS, water VS projected, water VS;
  * pixel shaders: BumpMap PS, Specular, diffraction, terrain, terrain reflection, water, foam.

  The whole output buffers are equal (10–391 tokens each). The foam PS gives warning X5062 with S_OK in both. Only
  the warning text's prefix differs (`(13):` vs. `memory(13,1):`); the game reads the buffer only on failure.
* **`D3DXLoadSurfaceFromMemory`, `D3DX_FILTER_NONE`** (UploadSurface, TEXMGR_dx.CPP:909). The test loaded 4
  source formats (A8R8G8B8, R8G8B8, L8, A32B32G32R32F) into 30 destination formats (TexFormats without the depth
  formats), each over 3 rectangles (full 64×64, an aligned 32×16 at (16,8), an unaligned 17×9 at (5,3)). Results:
  * **identical** for every non-DXT destination, except 3 cases with a few channels at 1 LSB / 1 ulp: R8G8B8→L8
    (2 of 12,288), R8G8B8→A8L8 (1), A32B32G32R32F→A16B16G16R16F (5 halfs);
  * **DXT1–DXT5 destinations differ: another compressor.** 4–16% of the decoded RGBA channels differ, often by
    many LSBs. Against the source, both compressors have about the same error (on random data the RGB RMSE of the two
    differs by under 2 in most cases, June 2010 slightly lower, also in the max error of green and alpha).

    Two systematic differences: (a) DXT1 1-bit alpha. June 2010 sets transparent exactly where the source alpha is
    < 128, and 2003 deviates: alpha RMSE 85 against that threshold. (b) An unaligned rectangle into DXT4/DXT5 from
    an alpha-less source: 2003 writes alpha up to 50 below 255; June 2010 writes 255.
* **`D3DXLoadSurfaceFromMemory`, `D3DX_FILTER_LINEAR`** (ScaleImage, TEXMGR_dx.CPP:1053, a scratch surface of the
  source format). The test used 6 size pairs (2× down, non-integer down/up, 4× up, odd sizes, equal size), all
  last-bit:
  * A8R8G8B8: 0.39% of channels ±1;
  * R8G8B8: 5 channels ±1;
  * L8: 9% ±1;
  * A32B32G32R32F: 5.4% of floats, max |diff| 1.19e-7 (1 ulp near 1.0);
  * 64×64→64×64: identical.
* **`D3DXFilterTexture`, `D3DX_FILTER_BOX`** (TEXMGR_dx.CPP:340). 30 formats × 4 sizes (256², 64×16, 8×128, 4²)
  with full mip chains and random level 0, plus 30 cube maps of 32². Level 0 is never changed. In the mips:
  * identical or a handful of channels at ±1–2 LSB: R5G6B5, X1R5G5B5, A1R5G5B5, X4R4G4B4, A4R4G4B4, X8R8G8B8,
    A8R8G8B8, R3G3B2, A8R3G3B2, L8, A8L8, A4L4, A8, R16F, G16R16F;
  * ±1 LSB in 0.5–1%: R8G8B8, A2B10G10R10, V8U8, Q8W8V8U8, V16U16, Q16W16V16U16;
  * float formats, 1–3 ulp in 2–4%: R32F, G32R32F, A32B32G32R32F, A16B16G16R16F;
  * **DXT1–DXT5 differ** (re-compressed mips: 9–14% of the decoded channels).

**What it means for the game.** Matrices and shaders are the same as v2.0. The uncompressed texture paths
differ by at most 1–2 LSB in rare pixels: invisible, and textures are neither saved nor networked. **DXT does
matter.** `bGenericCompression` is set on every device that supports DXT1 (OTLENG_dx.CPP:437-438). From then
on, every texture whose TexFormat has the compression bit (0x80) and comes as raw pixels (TGA) is compressed at
load by `D3DXLoadSurfaceFromMemory` into DXT1/3/5, and its mips by `D3DXFilterTexture`. So these textures get
other DXT blocks than under v2.0, of the same quality. The difference is visible only as per-texel compression
noise. The DXT1 alpha cut-out follows the 128 threshold more exactly. **In-game check (WP7, by the user):**
compare the same scenes (harbour, open sea, a ship close up, the crew) between v2.0 and the 3a build, with
attention to textures with cut-out alpha edges. They should
look equal at normal viewing; differences show only in a zoomed pixel diff. No change to the plan unless this
check fails. If it fails, the fallback is to compress with the 2003 algorithm (not available as a DLL), so the
decision would be the user's.

### Ogg Vorbis decode: VC7.1 vs. VS2022 build of libvorbis 1.0 (`%TEMP%\claude\wp1\vorbis\`)

Both builds start from the same verified sources. VC7.1 uses exactly `third_party.build_lib` (the stage-2
libraries). VS2022 uses the same flags and defines plus the 3a float model; the libraries from
`build_third_party.py` give the identical PCM. The decoder is `oggdec.c`, which calls vorbisfile as
SoundFile.cpp:148 does: `ov_open_callbacks`, then `ov_read(..., 0x1000, 0, 2, 1, &bs)`. The files are stock game
.ogg files, read only.

| File | PCM | 16-bit PCM | floats (`ov_read_float`) |
|---|---|---|---|
| `Music\Battle_1_Mix.ogg` (stereo, 44.1 kHz, 13,994,304 samples) | differs | 5,379 samples (0.038%) differ, all by 1 LSB | 74% differ, max \|diff\| 2.4e-7 |
| `Speech\1\ChE_K_0.ogg` (mono, 36,583) | differs | 5 samples, 1 LSB | max 1.2e-7 |
| `Speech\2\ChE_K_0.ogg` (mono, 38,523) | differs | 4 samples, 1 LSB | max 1.5e-7 |
| `Speech\3\ChE_K_0.ogg` (mono, 38,705) | differs | 11 samples, 1 LSB | max 1.2e-7 |

**Not bit-identical.** The float decoder's intermediates round differently: VC7.1 keeps x87 temporaries, while
`/fp:precise` rounds at assignments. That is about 1e-7 relative, and 1 LSB in the 16-bit output where a sample
lies at a rounding boundary. The difference cannot be heard and the audio is neither saved nor networked.
Within decision 1's tolerance. (The v2.0 build's libvorbis is itself a rebuild, not the original's VC6 code.)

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

## 5. Build system: recommendation and as built (WP2)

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

The recommendation was taken (decision 3) and built in **WP2 (2026-11-28)**. The original layout proposal
(`build/vs2022/...`, hand-maintained per-project `.props`) changed in two points: the projects live in `vs\` (the
repository's `build\` is ignored output), and they are **generated and committed** by `vs\gen_projects.py`, which is
rerun after a recipe or build.json change (`--check` in `re/tests/test_vs_projects.py`), so the TU lists cannot drift
from the VC7.1 build's while both exist. User documentation: `docs/BUILDING.md` "Visual Studio 2022 build".

### 5.1 As built (WP2)

| File | What it does |
|---|---|
| `sh3.sln` (repository root) | 28 projects in the solution folders DLLs (Kernel + 8 engine DLLs + Intro), Plugins (17 `.act`), Game (sh3); WP1's `vs\thirdparty\**\*.vcxproj` are added automatically when the generator runs. Release / Win32 only |
| `vs\projects\<Image>\<Image>.vcxproj` + `.filters` | generated from `dll_recipes.py` (TUs in link order, `gl_tus`, recipe defines, `libs`, base, link flags, `rc`) and `recipe.json` + build_exe.py's rules (159 members + CommunityPatches + Modernization + Stability; `CP_ENABLED MOD_ENABLED STAB_EXE`); each TU's nearest `build.json` gives `/O1`/`/O2`, `/Ob1`/`/Ob2`, `/MD`/`/MT`, `/GS`, defines, include folders and `tu_options` (project-level from the image's own build.json, per-file metadata where a TU differs). `dll:X` → `ProjectReference` (the real import library, kept in `<Out>\obj\<X>\`). Source paths relative to the project file, include folders as `$(SH3GameSrcDir)` / `$(SH3SrcDir)` / `$(SH3ThirdParty)`: no absolute path |
| `vs\gen_projects.py` | the generator; `--check`, `--report` (the devices table below) |
| `vs\Directory.Build.props` | the pin (`SH3PinVCToolsVersion` 14.44.35207, `SH3PinMscFullVer` 194435230, `SH3PinWindowsSdk` 10.0.26100.0, `SH3PinPlatformToolset` v143) and the Installer component names; `VCToolsVersion`, `WindowsTargetPlatformVersion`, `PlatformToolset` from it; the folders: inputs `SH3ToolsDir` / `SH3OutDir` / `SH3ThirdPartyDir` / `SH3DxSdkDir` / `SH3IntDir` (global properties from the wrapper, or `SH3_TOOLS` / `SH3_THIRD_PARTY`), normalized to `SH3Tools`, `SH3Out`, `SH3ThirdParty`, `SH3DxSdk`, `SH3IntRoot`; `SH3CommonDefines` (`STAB_ENABLED`, `SH3_PIN_MSC_FULL_VER`, `_CRT_SECURE_NO_WARNINGS`, `_CRT_NONSTDC_NO_WARNINGS`); `SH3ThirdPartyLibDir` (`<Out>\obj\thirdparty\`), `SH3BinkImportLib` (`$(SH3ThirdPartyLibDir)binkw32.lib`), `SH3SoundThirdPartyLibs` (`sound_vorbis.lib;sound_ogg.lib` there), `SH3IconFile` |
| `vs\props\sh3.common.props` | imported by every project after Microsoft.Cpp.props: `/arch:IA32 /fp:precise /Qfast_transcendentals`, `/std:c++17 /permissive- /Zc:strictStrings-`, `/EHsc /W3 /O2 /Oy /Gy /GF`, `/GS-` by default (`/GS` where the build.json has it), no PCH, `/Zi` + PDB and map next to each image, `/FI toolchain_check.h`; link `/DYNAMICBASE:NO /NXCOMPAT /OPT:REF /OPT:NOICF` (ICF on only for Kernel, MessageNet, SH3Controllers, sh3.exe, as in stage 2), `/IMPLIB` into the intermediates; `IncludePath` / `LibraryPath` + `<tools>\dxsdk_jun10\Include` / `Lib\x86` **after** the Windows SDK; `vs\shared\ftol_compat.cpp` compiled into every image (never `/GL`) |
| `vs\Directory.Build.targets` | `InitialTargets="SH3CheckToolchain"`: errors (each naming the Installer component, or the setup command) for Platform ≠ Win32, `VCToolsVersion` ≠ pin, no cl.exe in `$(VCToolsInstallDir)`, PlatformToolset ≠ v143, the Windows SDK, ATL (`SH3UsesAtl`: sh3, Intro), and the files a project lists as `SH3Require` (Kernel: `d3dx9.h`, `d3dx9.lib`; Sound: `<third_party>\lame-3.96.1\derived`). `SH3Validate` (evaluate + check, compile nothing). `SH3CopyIni` (sh3: `dist\communitypatches.ini` → `<Out>`) |
| `vs\shared\toolchain_check.h` | `/FI` into every C and C++ TU: `#error` unless `_MSC_FULL_VER == SH3_PIN_MSC_FULL_VER` (passed from the props; fallback 194435230), `_M_IX86`, `_M_IX86_FP == 0` (`/arch:IA32`), not `_M_FP_FAST`, `_MSVC_LANG >= 201703L` |
| `vs\shared\ftol_compat.cpp` | defines `_ftol2`, `_ftol2_sse`, `_ftol2_sse_excpt`, `_ftoui2`, `_ftoul2`, `_ftoul2_legacy` (all six names of msvcrt.lib's / libcmt.lib's one `ftol2.obj` member: defining `_ftol2_sse` alone gives LNK2005 as soon as any `(unsigned)` cast pulls the member in for `_ftol2`) as VC7.1's `_ftol2`: x87 `fistp` with round-toward-zero to 64 bits, edx:eax; registers other than eax/edx and the control word preserved. VC7.1 /O2 calls `_ftol2` for every cast, `(unsigned __int64)` included (checked with cl 13.10.3077), so all six get that one semantics. Checked: `(int)3e9` = -1294967296, `(int)-3e9` = 1294967296, `(int)4294967301.0` = 5, `(int)1e20` / 1e300 / NaN / Inf = 0 (the VC7.1 column of 3.3), /MD and /MT; Kernel.dll's map shows `__ftol2_sse` from `ftol_compat.obj`. The MSVCR71 differential test stays WP8's |
| `build_vs.cmd` / `build_vs.ps1` (root) | the wrapper: vswhere (`-all -products * -requires ...VC.Tools.x86.x64 -format json`; the first installation that has `VC\Tools\MSVC\<pin>\bin\Hostx64\x86\cl.exe`; its MSBuild through `vswhere -path <it> -find MSBuild\**\Bin\MSBuild.exe`); the pin read from `vs\Directory.Build.props`; the Windows SDK from the registry; the setup steps, each when its output is missing or with `-Setup` (WP1's scripts, Python): `python vs\setup\dxsdk_jun10.py --tools <Tools> [--exe <DXSDK_Jun10.exe>]` (the D3DX files); when the build includes movietex or sh3, `vs\thirdparty\binkw32\make_binkw32_lib.py --out <Out>\obj\thirdparty\binkw32.lib` (stub objects + `lib /def /name:binkw32.dll`: a plain `lib /def` would give `BinkOpen@8`, the DLL exports `_BinkOpen@8`); when it includes Sound, `vs\thirdparty\build_third_party.py --out <Out>\obj\thirdparty --root <third_party> [--search <Installers>]` (libvorbis / libogg from the verified archives, offline); MSBuild on `sh3.sln` or, with `-Project`, on each named project file (`sh3.sln`'s own per-project targets carry the solution-folder prefix). `-Out`, `-Tools`, `-ThirdParty`, `-Icon`, `-Target Build/Rebuild/Clean/Validate`, `-Jobs`, extra `/p:` arguments. `build.cmd` / `build.ps1` are unchanged (the VC7.1 build) |
| `.gitignore` | whitelists `sh3.sln`, `build_vs.cmd`, `build_vs.ps1`, `vs/` |

sh3.exe's `sh3.rc` names `sh3.ico`, which is game art: `SH3PrepareRc` (in sh3.vcxproj) writes a copy of `sh3.rc` into
`<Out>\obj\sh3\rc\` next to `$(SH3IconFile)`, or without its `101 ICON` line when there is no icon.

**Proved in WP2:** `build_vs.cmd -Tools E:\tools -Project StateMachine` builds `StateMachine.dll` end to end (/MT,
base 0x10000000, no ASLR, KERNEL32 only, 28 exports); `-Project StateMachine,property` also builds `Kernel.dll`
(13 TUs, /GL + /LTCG, linked against the June 2010 `d3dx9.lib`: it imports `d3dx9_43.dll`) and `property.dll`.
`-Target Validate` loads and checks all 28 projects without errors. A clone path with spaces (`...\clone with
spaces\SH3 repo`) builds the same three images and validates. The pin fails cleanly: `/p:VCToolsVersion=14.40.33807`
stops at SH3CheckToolchain with the component name; a pin to a toolset that is not installed
(`/p:SH3PinVCToolsVersion=14.99.12345`) reports the missing cl.exe and the component; `/p:SH3PinMscFullVer=194435999`
stops the first compile with toolchain_check.h's `#error`. After WP1: the wrapper's setup made `binkw32.lib`, `sound_vorbis.lib`, `sound_ogg.lib`, and `-Project movietex` builds `movietex.act` too (it imports `_BinkOpen@8` ... from binkw32.dll, as the original). Nothing else was compiled; the other 24 images are WP3–WP6.

### 5.2 Byte-matching devices the VS2022 projects leave out (for WP9)

From `python vs\gen_projects.py --report` (the files stay in the repository for the VC7.1 build; WP9 deletes them
once the VC7.1 build is retired):

| Device | Where | Count |
|---|---|---|
| `Placeholder*.cpp` TUs | BezierWaypoint, DrawLib, EnvSim (1–4), EventCamera, FileManager, LipsSync, MessageNet (Placeholder2), MissionEngine, Multiplayer (GameServiceSDK/Placeholder.cpp), Particles, SH3Collisions (1–4), SH3Sound, SimData (Placeholder.cpp ×3: `SIMDATA_PLACEHOLDER=1/2/3`), Sound, StateMachine, StateMachineCtl (Placeholder1), Utils (Placeholder3), anim, CameraBehavior (1, 2), CameraManager (camera/Placeholder.cpp), movietex, property | 31 recipe entries (29 files). That is the difference between WP0's 535 TUs and the projects' 504. If one of them holds something live, the image's link reports it (WP4/WP5) |
| precompiled headers (`/Yc`, `/Yu`, build.json `pch`, `tu_options` `pch`) | 96 TUs compiled without their PCH; the PCH creator sources (`StdAfx.cpp`, `Windowless_pch.cpp`, ...) stay as plain TUs (they only `#include`); sh3.exe's PCH-only sources (`Pages/*_pch.cpp` except the recipe member `PageNetSession_pch.cpp`, `Pages/StdAfx.cpp`, `SunHalo_pch.cpp`, `InOutCmd\StdAfx.cpp`) are not compiled, as before (they were never recipe members) | WP9 removes the special headers and sources |
| name-only `.def` (`LIBRARY "<x>.act"`) | CameraBehavior, SH3Collisions, SH3Controllers, Sound | 4 (link names the module after the output file) |
| `/OPT:WIN98` | MessageNet, LipsSync, StateMachineCtl, EffectManagers | 4 (VC7.1-only) |
| `/NODEFAULTLIB` + the VC7.1 CRT libraries (`msvcrt.lib`, `oldnames.lib`, `libcmt.lib`, `libcpmt.lib`, the toolkit's `kernel32.lib`) | every image | the toolset's default libraries for /MD or /MT instead; `kernel32.lib` from the Windows SDK |
| implibdata import libraries (`re/tools/data/sh3exe_build/implib/*.json`) | `msvcprt` (10 DLLs), sh3.exe's 14 (Kernel, StateMachine, Intro, MessageNet, MissionEngine, SimData, FileManager, movietex, Utils, DrawLib → ProjectReference; kernel32, user32, shell32, msvcprt → the SDK / toolset libraries) | all |
| sh3.exe alias filler (recipe.json `aliases`) | `?Destroy@CTDC@@QAEXXZ`, `?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z`, `?g_CrewData@@3UCCrewData@@A` | 3: **WP6** must give each one definition, else sh3.exe has 3 unresolved externals |
| `/FORCE:MULTIPLE` | sh3.exe | **WP6**: CrewAI.cpp's four inline copies (RadioReports / MisTDC / CareerUtils helpers) give LNK2005 without it |
| the VC7.1-era include folders in build.json | `E:/tools/vs2003/atlmfc/include` (→ ATL 14), `psdk2003/iesdk/include` (→ Windows SDK `shlwapi.h`), `dxsdk_2003\Include` (→ Windows SDK + `dxsdk_jun10` after it) | dropped by the generator (the build.json of SH3, Menu, CommunityPatches, Modernization, Stability, Intro, Kernel, Sound) |

Kept although FITTED (source-level devices, WP9 after the proof): `Multiplayer/IcfFolds.cpp` (it defines the
destructors other TUs call), the byte-matching defines of section 1.2 (`KERNEL_DEFER_OPERATORS`,
`PROPERTY_NOINLINE_*`, `TRUNTIME_*`, `MSGNET_INLINE_*`, `BeforeRender=Render`, ...: carried 1:1 from build.json), the
naked ICF nodes inside `MessageNet.cpp`.

### 5.3 What WP3–WP6 need from the skeleton

* **No regeneration needed for source fixes.** A source fix needs nothing here; a change to a recipe or a build.json
  (a TU added or removed, a define) needs `python vs\gen_projects.py` and the regenerated files in the same commit.
  A VS2022-only setting the build.json cannot express goes into the generator (e.g. a per-image table), not into the
  generated files.
* **WP3 (Kernel):** done (5.4): `D3D_SDK_VERSION` pinned to 31 by `Kernel\D3DSdkVersion.h`.
* **WP4/WP5:** `Intro`'s `_WIN32_WINNT=0x400` comes from its build.json (change it there to 0x0601 and regenerate);
  movietex links `$(SH3BinkImportLib)` and Sound `$(SH3SoundThirdPartyLibs)`, both made by the wrapper's setup step (WP1's scripts; `SH3Require` names the command when they are missing). Building them inside the solution instead (two static-library projects from `third_party.json`'s lists) is possible later: the generator puts any `vs\thirdparty\**\*.vcxproj` into `sh3.sln`, and a `ProjectReference` from Sound is a generator change. Sound's `Wave.c` and the C sources get
  the same `/FI toolchain_check.h` (it is plain C).
* **WP6 (sh3.exe):** the alias filler and `/FORCE:MULTIPLE` are gone (table above); `PageNetSync.cpp` needs its
  `NETSTREAM_OOL` / `PAGENETSYNC_OOL` opt-ins, which only its PCH source defined: they are function-like macros, which
  `cl /D` cannot define, so it is a source change (or a forced include, if WP6 prefers to keep the device for now).
  The icon: `build_vs.cmd -Icon sh3.ico`. ATL 14 from the toolset (`SH3UsesAtl`); `atlrx.h` (decision 7 / 4.1 item 3)
  is not on any include path.
* **Behaviour notes for WP8:** `/Oy` (as VC7.1's `/O2`), `/GS-` except where build.json has `/GS`, `/OPT:ICF` only
  where stage 2 has it, `/NXCOMPAT` on (VS default; v2.0 had none), `/SAFESEH` on, no `/Ob` → the VS2022 `/O2`
  default `/Ob2` (VC7.1's `/O2` default was lower; inlining is not a semantic change under `/fp:precise`, but
  it can move x87 spills, i.e. last bits).
* **The count.** The plan says "27 images"; the projects are 28: sh3.exe, Kernel.dll and the 26 recipes of
  `dll_recipes.py` besides Kernel (section 1.1's table has 28 rows too).

### 5.4 WP3 and WP4 as done (2026-11-28)

**All nine images build with `build_vs.cmd -Project Kernel,property,StateMachine,MessageNet,FileManager,Utils,SimData,
MissionEngine,DrawLib`** (0 errors; 742 warning lines, the 4.1 noise classes C4251 / C4291 / C4595 / C4244 plus
4.1's candidates C4554 OTLENG_dx.CPP:304 and C4333 NetStream.inl:24). Each was compared with the same image of a VC7.1 build of the same sources (the stage-2 /
v2.0 build: `build.cmd`, whose `src` equals 3f4b860's) by the new **`vs\compare_image.py REF NEW --ref-map M`**
(check_dll.py compares with the 1.4b original and fails on every toolchain difference; this sorts them: failures,
notes, info). Result: **0 failures in all nine.**

| Image | Exports (names, ordinals, kind) | Exported vftables (slot count, slot by slot by map name) | Non-CRT imports | Header |
|---|---|---|---|---|
| Kernel.dll | 639 = 639, 0 moved | 38 equal | d3dx9_43.dll (`D3DXAssembleShader`, `D3DXFilterTexture`, `D3DXLoadSurfaceFromMemory`, `D3DXMatrixMultiply`) for the 2003 static D3DX's 19 kernel32 / advapi32 / gdi32 imports (decision 2) | base 0x10000000, no ASLR, sections .text .rdata .data .reloc as v2.0 |
| property.dll | 109 = 109 | 13 equal | + `kernel.dll!??4sRuntimeClass` (note) | as v2.0 |
| StateMachine.dll (/MT) | 27 = 27 | 1 equal | KERNEL32 only (the static CRT's own imports, all attributed to CRT objects) | + `.fptable` (libcmt) |
| MessageNet.dll | 101 = 101 | 8 equal | equal | as v2.0 |
| FileManager.dll | 200 = 200 | 6 equal | equal | as v2.0 |
| Utils.dll | 67 = 67 | 1 equal | equal; the `.rsrc` (two dialogs, Utils.rc) byte-identical | as v2.0 |
| SimData.dll | 744 = 744 | 79 equal | equal | as v2.0 |
| MissionEngine.dll | 16 = 16 | 1 equal | + `kernel.dll!?EngFree` (note) | as v2.0 |
| DrawLib.dll | 81 = 81 | 6 equal | + `kernel.dll!??4sAutoList` (note) | as v2.0 |

* **Everywhere:** MSVCR71 / MSVCP71 → vcruntime140 + api-ms-win-crt-* (+ msvcp140 for MessageNet, FileManager, Utils,
  SimData); every non-CRT import only one side has is attributed by the maps to a CRT object (dll_dllmain, gs_support,
  utility, ...) except the notes. DllCharacteristics 0x0000 → 0x0100 (NX; no DYNAMICBASE). vftable slot 0 is `??_E`
  (vector deleting destructor) where VC7.1 had `??_G`: the same slot and caller contract, compared as equal.
* **The notes** (new imports of an existing Kernel export: VC7.1 expanded the member in place, VS2022 calls Kernel's
  copy): `??4sRuntimeClass` (CRuntimeProps's implicit copy assignment calls its base's), `??4sAutoList` (DrawLib),
  `?EngFree` (MissionEngine keeps an out-of-line, uncalled copy of Kernel.h's `operator delete`, which calls it). The
  exported copies are the same member-wise copies (equal layouts, ENG_ASSERT_SIZE), so behaviour is unchanged.
* **Exported data after load** (a probe that LoadLibrary's each v2.0 and 3a image and reads every exported data item
  after DllMain; pointers compared by the map name they point into): 83 items, all equal except heap pointers
  (`?Tex@@3UsTextureManager@@A`, `CIBigFileManager::ms_pIBFManager`). `sCamera::font` / `cEngAnswer::stdmat` are
  constant-initialised by VS2022 (dynamic initialisers under VC7.1): equal contents once loaded.
* **`D3D_SDK_VERSION`:** the Windows SDK `d3d9.h` says 32; `Kernel\D3DSdkVersion.h` (`#undef` / `#define 31`) is
  included after `<d3d9.h>` by KernelImpl_D3D.h (OTLENG_dx.CPP, TEXMGR_dx.CPP, ...) and MultiSample.cpp, under
  `#if _MSC_VER >= 1900`. Both call sites in the image push `1Fh`: Init3DEngine (OTLENG_dx.CPP:393) and SetAntiAliasing
  (MultiSample.cpp:361, which replaces OTLENG_dx.CPP:322's copy under KERNEL_MSAA). The MSAA path (KERNEL_MSAA, MultiSample.cpp) builds; `SetMultiSampling` /
  `GetMultiSampling` keep their ordinals. All ENG_ASSERT_* / static_asserts of the nine images hold (a failing one is a
  compile error).
* **STL:** no exported class of the nine has an STL member and no export has an STL type in its signature (`std@@` in
  no export name), so no size assert needed re-deriving. Internal only: MessageNet's `CIDManager` (four `std::vector`,
  16 → 12 bytes each, its +0x.. comments are VC7.1's) and `Messenger` maps/lists, FileManager's `TIniSectionMap`:
  compiled in one module, never crossing a boundary. (The only file with an ENG_ASSERT_SIZE and an STL name,
  SimData.h, names it in a comment.)
* **StateMachine.dll /MT, heap ownership across the boundary:** none passes. Objects the DLL creates
  (`NewStateMachineClass`, `CreateInstance`, `DetachInstances`' handle, `CMemInStream`) are freed by DLL code; the
  `CAction` objects sh3.exe creates and hands to `RegisterAction` are destroyed by `DeleteMe()` → `delete this`, i.e. the
  most-derived class's virtual deleting destructor, which is sh3.exe's (its own heap); `CGraphElem::m_pName` is
  allocated and freed only by the exported `SetName` / destructor; `CArgsParser` owns no memory. As in v2.0.
* **`time_t`:** no `time_t` in a saved or sent struct of the nine. UCRT's 64-bit `time_t` reaches `_stat64i32` /
  `_utime64` (Kernel Load.cpp: `ut.modtime = tex[0]`, a 32-bit file value: the same for values below 2^31) and
  `_findfirst64i32` (FileManager, Utils, SimData: `long h = _findfirst(...)`, intptr_t = long on x86; only `fd.size`, 32
  bits, is written, BigFile.cpp:56). Nothing for WP6 here.
* **`_ftol`:** `ftol_compat.obj` is in the maps of Kernel, MessageNet, MissionEngine, SimData and Utils; property,
  StateMachine, FileManager and DrawLib have no float→integer conversion at all (neither build references `_ftol2`),
  so /OPT:REF drops it there.

**Source changes** (each keeps the VC7.1 build compiling, checked by a full `build.cmd`):

| File | Change | Why |
|---|---|---|
| `MessageNet\IMessageNet.h:33-37` | `EngFree` declared (dllexport under KERNEL_EXPORTS, else dllimport) before `namespace MsgNet`, under `#if _MSC_VER >= 1900`; the comment block above `TObjectCreator` packed so that `CreateObject` stays on line 285 | two-phase lookup (`/permissive-`): `TObjectCreator::operator delete` names it, and MessageNet's own TUs never include Kernel.h |
| `Utils\TRuntime.h:128,134,136` | `this->target`, `this->GetRuntimeClass()`, `this->Remove()` | two-phase lookup: members of the dependent base (10 images) |
| `Kernel\D3DSdkVersion.h` (new), `KernelImpl_D3D.h:15-17`, `MultiSample.cpp:27-29` | the pin to 31 | above |
| `Kernel\Kernel.h` (lines 1-38 packed, `ENG_NO_IMPLICIT_MOVE` defined at 28-38; 6 classes), `property\property.h` (11), `FileManager\FileManager.h` (7, definition at 34-40), `StateMachine\StateMachine.h` (1, at 28-34), `SimData\SimData.h` (1, at 58-64) | `ENG_NO_IMPLICIT_MOVE(T)` appended to the class's `{` or `public:` line: under VS2022 `T &operator=(const T &) = default;`, empty under VC7.1 | **an exported class without a user-declared copy operation or destructor gets C++11 implicit move members, and dllexport exports them**: 40 extra `$$Q` exports (`??0cEngAnswer@@QAE@$$QAV0@@Z`, `??4Transform3D@@QAEAAU0@$$QAU0@@Z`, ...) that moved 1,616 ordinals in Kernel, property, StateMachine, FileManager and SimData. The defaulted copy assignment suppresses both move members (an rvalue is copied, as under VC7.1) and is the same `??4` export as before |

The classes: Kernel `Transform3D`, `sSectorAlignedBox`, `sVisSector`, `sInput`, `sBiCubicEvaluator`, `cEngAnswer`;
property `CGroupProp`, `CArrayProp`, `CAllocListProp`, `CListProp`, `CCopyProp`, `CAllocCopyProp`, `CStrProp`,
`CAllocStrProp`, `CInstanceProp`, `CRuntimeProp`, `CPropertyProp`; StateMachine `SME::CArgsParser`; FileManager
`SFindItem`, `SGetFileInfo`, `SFileBlock`, `SArchiveFile`, `SArchive`, `CArchiveProto`, `CLocalProto`; SimData
`CObjTonnage`.

**The VC7.1 build after the changes.** Under cl 13.10 every `#include` (and a declaration like the EngFree one)
takes a compiler-internal `$L` number, which moves code in sh3.exe (a first version with a separate
`EngNoImplicitMove.h` and an unguarded declaration changed `$L` labels and COMDAT order in sh3.exe's objects). Hence
the macro is defined in each header and every VS2022-only line sits behind `#if _MSC_VER >= 1900` (directives in a
false branch cost nothing). Checked: a full `build.cmd` (26 DLLs check PASS) whose 183 sh3.exe objects and 179 plain
DLL objects equal the reference build's in code and relocation targets, except 10 objects whose compiler-generated
deleting destructors / adjustor thunks are emitted in another order. That order is **VC7.1 run-to-run
nondeterminism**: `Mission\MisNet.cpp` compiled three times from the same source gave two orders. So sh3.exe, Kernel
(LTCG) and SH3Sim (LTCG) are not byte-reproducible between two VC7.1 builds anyway; compare objects with the symbol
index dropped.

**WP1's Python setup steps** (`vs\thirdparty\build_third_party.py`, `vs\thirdparty\binkw32\make_binkw32_lib.py`) took VS's
default toolset (`Microsoft.VCToolsVersion.default.txt`) and the newest SDK: both now use **`vs\vs_toolset.py`**, the
same lookup as build_vs.ps1 (the pin from `vs\Directory.Build.props`, vswhere `-all`, the first installation with
`VC\Tools\MSVC\<pin>\bin\Hostx64\x86\cl.exe`, the pinned SDK from the registry; errors name the Installer
component). Both rerun: the same 9-entry binkw32.lib, sound_vorbis.lib / sound_ogg.lib built with 14.44.35207 /
10.0.26100.0. `vs\setup\dxsdk_jun10.py` uses no compiler (Windows' `expand.exe` only): nothing to pin.

**Tests.**

* `--vs2022` added to `src\tests\Kernel\run_tests.py` (+ `run_k1_tests.py`, `run_k3_tests.py`, `run_ms_tests.py`),
  `src\tests\FileManager\run_tests.py` and `src\tests\SimData\run_tests.py`: the DLL from build_vs.cmd (or `--dll`),
  the test programs compiled and linked by the pinned VS2022 toolset with the 3a flags, `/FI toolchain_check.h` and
  `ftol_compat` (`src\tests\vs2022.py`; `vs_toolset.FLAGS_3A`, checked against sh3.common.props by
  re/tests/test_vs_projects.py).
* **Kernel K7 with `--vs2022`: PASS.** 637/637 exports by name and ordinal, 197 hand checks, and the differential
  cases (our VS2022 function run natively against the original Kernel.dll emulated): 40 cases × 38 functions and
  300 × 38 (seed 7): 0 beyond the bound. The bound is new for `--vs2022` only (`VS_RTOL` / `VS_ATOL` = 1e-5, column
  "3a"): VC7.1 keeps a function's float temporaries in x87 registers, VS2022 `/fp:precise` rounds each named float to
  24 bits, so a result that is a difference of nearly equal terms differs by about one ulp of the largest term
  (`VectorInverseTransform` 2.4e-4 relative = 1.3e-6 absolute, `Transform3D::SetRotation` 1.4e-4, `SetTriangle`
  3.7e-5; 23 of 11,400 cases beyond the old 2e-6). "ownemu" is 300/300 for all but the acos / sqrt users
  (QuatToVersorAngle, MatrixToQuat, ToRadAngles: the emulator's CRT model), i.e. the native results are exactly the
  VS2022 code's. K3 13/13, MSAA 40/40 on both toolchains.
* **K1 has one failing check on both toolchains** ("float step: target untouched"): the test still expects the
  original sFloatController step case, which stage 2's `FixKernelControllers` (default on) changed; it fails the same
  way with the VC7.1 Kernel.dll. Not a 3a difference. **Updated 2026-11-29:** the test now expects the fixed step
  (hold the key's value, the next key's at t ≥ 1); K1 17/17 on both toolchains.
* FileManager 6/6 and 7/7 (`--stability`), SimData 4/4: pass with VS2022 and with VC7.1.
* VC7.1 suites after the changes: Kernel K7 (own build_kernel.py build) PASS, CommunityPatches, Mission, Modernization,
  SH3, Stability, menubase, sh3commands, game/font, game/GameInfoSensor, game/TerUtils all pass; `python -m pytest -q
  re/tests`: 259 passed, 216 skipped (256 + the 3 new checks).

**What later packages must know.**

* **WP5 / WP6:** every exported class of a plugin (or of sh3.exe, if any) without a user-declared copy operation or
  destructor will export move members: run `vs\compare_image.py` (it reports them as `export extra: ...$$Q...`) and add
  `ENG_NO_IMPLICIT_MOVE(T)` (Kernel.h defines it; a header that does not include Kernel.h repeats the 7-line guarded
  definition, as FileManager.h does). Never add an `#include` to a header sh3.exe's VC7.1 build compiles, and keep
  VS2022-only lines behind `#if _MSC_VER >= 1900`; keep `__LINE__`-sensitive headers' line numbers (Kernel.h's Clone
  bodies, IMessageNet.h:285).
* **WP5 / WP6 imports:** expect new imports of existing Kernel / engine exports (implicit members, `EngFree`) where VC7.1
  inlined: compare_image lists them as notes. Exported vftables: `??_E` for `??_G` everywhere.
* **WP6:** `/FORCE:MULTIPLE` / alias work unchanged; the CRT now gives Kernel `atof` / `sscanf` / `sprintf` through UCRT
  (`__stdio_common_vsprintf`, `_stat64i32`): the data-file audits of 3.4 apply to Kernel and SimData too.
* **WP8:** the K7 differential with `--vs2022` is a first instance of the 6.3 harness (emulated original against
  native 3a) and shows the expected size of the float differences: last bits, up to ~1e-5 absolute where terms cancel.
  The simulation code (SH3Sim, EnvSim) will show the same mechanism. The K1 expectation (above). VC7.1 is not
  run-to-run reproducible for sh3.exe / LTCG images: compare objects or behaviour, not image bytes.
* The reference for these comparisons is a VC7.1 `build.cmd` of the current sources (equal to 3f4b860's `src` until a
  3a change touches one): `compare_image.py <v20>\<Image>.dll <3a>\<Image>.dll --ref-map <v20>\dlls\<image>\<Image>.map`
  (Kernel: `<v20>\kernel\Kernel.map`).

### 5.5 WP6 (sh3.exe) as done (2026-11-29)

**sh3.exe builds with `build_vs.cmd -Tools E:\tools -Project sh3 -Icon sh3.ico`** (183 TUs, ATL 14, `/LARGEADDRESSAWARE`,
the icon from `re\tools\sh3_icon.py <sh3.exe> sh3.ico`; sh3.rc as is). Compared with the VC7.1 build of the same
sources (`build.cmd -NoIcon`) by `vs\compare_image.py`:

* **Exports equal**: `CP_GetInterface`, `SH3_StabilityEnabled`, `SH3_StabilitySwitch`. **Imported DLLs equal** (the 16
  non-CRT DLLs of v2.0; MSVCR71 / MSVCP71 → vcruntime140, msvcp140 (1 name), api-ms-win-crt-*). Header: base 0x400000,
  LAA, DllCharacteristics 0x0000 → 0x8100 (NX + the VS default TERMINAL_SERVER_AWARE).
* compare_image's 28 "failures", all explained (no behaviour change): 22 kernel32 names of ATL 7.1's `atls.lib` and
  PageComMain's ATL header code (CStringA, resource strings, code pages; ATL 14 uses other APIs: `InitializeCriticalSectionEx`,
  `IsDebuggerPresent`, `OutputDebugStringW`), and 4 mirror pairs of the WP4 notes: VC7.1 inlined `cEngAnswer` /
  `sSectorAlignedBox` destructors and the `IBaseObject` / `ISaveLoad` constructors (imports of `??1cAnswer`, `??1sSector`,
  `??_7IBaseObject`, `??_7ISaveLoad`), VS2022 calls Kernel's / MessageNet's exported members of the same classes.
  compare_image now scans the code for IAT slot addresses when an image has no base relocations (an .exe), so the users
  of every import are named.
* **The data layout the source relies on** (`src\tests\SH3\check_sh3_layout.py <VC7.1 sh3.map> <VS2022 sh3.map>`): VS2022
  orders a TU's zero-initialised globals by its own hash, cl 13.10 by definition. SH3/CrewData.h's `CCrewData` lays over
  gameinfo.cpp's 64 globals `g_CrewRanges` .. `g_5fd918` (0x8f1fc bytes) in definition order: in the first VS2022 link
  **all 64 had moved** (the crew data would have been read from the wrong places). Fixed with grouped sections (below):
  all 64 offsets now equal the VC7.1 build's. The SeaFFT movaps buffers are 16-aligned (map) and checked by
  `static_assert(__alignof(...) == 16)`. One inline function body comes from another object than in VC7.1
  (`MenuItem::IsKindOf`: one definition, menubase.h).
* **VC7.1 build after the changes**: `build.cmd` PASS (26 DLLs + Kernel, sh3.exe's export / import / alignment checks);
  all 183 sh3.exe objects equal the pre-change objects in code, data and relocation targets (compiler labels, string
  literal names and anonymous-namespace hashes normalised).

**Source changes** (every VS2022-only line behind `#if _MSC_VER >= 1900`; no `#include` added to a header the VC7.1
build compiles; no line moved where `__LINE__` matters):

| File | Change | Why |
|---|---|---|
| `Mission\CampaignRadioMessages.cpp:101-102` | `{ }` around `int d, h ... goto found;` | C2362 (goto past an initialisation), same line count |
| `Mission\CampaignRadioMessages.cpp:232` | `feof(fp)` for `fp->_flag & _IOEOF` | UCRT `FILE` is opaque; VC7.1's `feof` macro is that test |
| `Mission\CrewAI.cpp:2341,2354` | `{ float bearing ... return; }` | C2362 |
| `Mission\CrewAI.cpp:2398-2405` | the four FITTED inline copies (`CEarthCoords::AngleTo`, `BearingTo`, `RelativeBearing`, `CEarthCoords::DistanceTo`) under `#if _MSC_VER < 1900` | **`/FORCE:MULTIPLE` replaced**: one definition each (RadioReports.cpp, MisTDC.cpp, CareerUtils.cpp; the same bodies) |
| `Menu\MapTools.cpp:1130` | `CMapPoint* p; for (p = ...` | for-scope (the 3 error sites are one variable) |
| `Mission\MisNet.h:101`, `Menu\ListModelCtl_ext.h:44`, `Menu\SaveMsgs.cpp:106`, `SH3\Pages\PageNetSession.cpp:224` | `this->m_bStatic`, `this->m_Flags` | two-phase lookup (`/permissive-`) |
| `SH3\Pages\PageNetSync.cpp:6-9` | `NETSTREAM_OOL` / `PAGENETSYNC_OOL` defined as `;` (VS2022 only) | the opt-ins only its PCH source defined |
| `SH3\Pages\PageComMain_pch.h:25-27`, `PageComMain.cpp:456-522`, new `SH3\Pages\ComAccountRules.h` | `<atlrx.h>` only for VC7.1; the VS2022 `Validate` uses `ComNameRule` / `ComPasswordRule` / `ComEmailRule` | decision 7 (see the test below) |
| `Mission\MisTargeting.cpp` (end) | VS2022: `void CTDC::Destroy()` = `~CTargetPtr()` of the TDC's `m_target` at +0 | **alias** `?Destroy@CTDC@@QAEXXZ` → `??1CTargetPtr` |
| `menubase\menucontrols.cpp` (end) | VS2022: `MenuFontMetrics::GetTextWidth(const char*, float)` calls `CFontBase::GetTextWidth` (the same object, a view) | **alias** `?GetTextWidth@MenuFontMetrics@@QAEHPBDM@Z` → `?GetTextWidth@CFontBase@@QAEHPADM@Z` |
| `SH3\CrewData.h:76-84` | VS2022: `#define g_CrewData (SH3CrewDataView())`, an inline returning `*(CCrewData*)g_CrewRanges` (tokenized before PageBarracks_ext.h `#define`s `g_CrewRanges`) | **alias** `?g_CrewData@@3UCCrewData@@A` → `?g_CrewRanges@@3PAUCCrewRange@@A` |
| `game\gameinfo.cpp:6233-6311` | `SH3_GI_BSS(".bss$sh3giNNN")` before each of the 72 zero-initialised globals `g_reportIdx` .. `g_nbCareer` (VS2022: `__pragma(section)` + `__declspec(allocate)`, one grouped section each; empty under VC7.1) | the definition order CCrewData relies on (above). The sections are initialised data: sh3.exe grows from 1.6 to 2.25 MB |
| `game\SeaFFT.cpp`, `game\Sea.cpp` (end) | `static_assert(__alignof(buffer) == 16)` (VS2022) | build_exe.py's movaps alignment check, for the VS2022 build |
| `sh3commands\StabFmt.h:63-112` | VS2022: the UCRT's length modifiers (one of hh h l ll L j z t w I I32 I64 T; a second one, `N`, `L` / `w` with an integer refused; `ll` / `j` / `I64` refused; `%F`, `%a`, `%A` floating conversions); unknown conversion characters still print as they are (measured: as MSVCR71) | STAGE3_PLAN known item; UCRT calls the invalid parameter handler (the process ends) for `%Nd`, `%Ld`, `%wd`, `%hhhd`, `%hld`, `%n` |
| `Menu\MapTools.cpp:36-38,1103-1109`, new `SH3\Crt71Fmt.h` | VS2022: `CMapPoint::ToString` prints with `Crt71FormatFixed` (MSVCR71's `%.2f`) | the map tools are saved as this text (CRT audit below) |

**Build data** (`vs\gen_projects.py`, sh3.exe only; the other 27 projects and sh3.sln regenerate unchanged, `--check`
green): `/Zc:inline-` for sh3.exe (`RemoveUnreferencedCodeData` false, VC7.1's rule). Four functions are defined
`inline` in one TU and called from others (`CNetStream::WriteInt` PageBarracks.cpp, `CNetStream::SerializeUChar`
PageTorpedo.cpp, `CMessageFinder::CMessageFinder` PageGame.cpp, `CMsgList::RemoveAt` gameinfo.cpp): under `/Zc:inline`
they are unresolved externals. (WP9 can move them to headers and drop the switch.)

**`atlrx.h`** (decision 7): a hand-written matcher, `SH3\Pages\ComAccountRules.h` (header-only, both compilers).
`src\tests\SH3\run_com_rules.py` builds the three original patterns with the real ATL 7.1 `atlrx.h` (VC7.1, `<tools>\vs2003`
read only) and the matcher (VS2022 and VC7.1) and compares 147,635 samples (hand-picked cases, every string of up to 5
characters over a 9-character alphabet, every byte 0x01..0x7f in 9 positions, 80,000 seeded random / structured e-mail /
password strings): **0 differ** (ATL accepts 11,359 names, 24,990 passwords, 8,129 e-mails). Bytes ≥ 0x80 (the edit
box allows é, ü, ...): ATL 7.1 indexes its 32-byte range bit field with a sign-extended `char`; the VC7.1 test program
**crashes** (access violation) on them, i.e. v2.0 can crash when such a name is checked. ComAccountRules.h rejects them.

**CRT audits.**

* **Parsing** (`src\tests\SH3\run_crt_parse.py`; VC7.1 + msvcr71.dll against VS2022 + UCRT): every field of the 4,979
  text files of the stock and GWX data folders (each line, each value after `=`, each piece split at blanks , ; = ( )):
  673,639 unique fields through `atof`, `(float)atof`, `sscanf "%f"`, `"%g"`, `strtod`'s end, and the game's own
  formats `"%g,%g,%g,%g"`, `"%f,%f"`, `"%f,%f,%f,%f"`, `"%d %d %d %d %d %f %d"`, `"%*[^(](%f,%f)(%f,%f)(%f,%f)"`. 6,622
  fields differ, **all in four classes** (0 unexplained): **hex** (3,937: the UCRT reads `0x...` as a hexadecimal
  float, MSVCR71 as 0); **inf / nan** (66: a word starting with inf / nan, e.g. `Infanterie`, is infinity / NaN for the
  UCRT, 0 for MSVCR71); **exact float ties in sscanf** (2,554: a decimal value exactly halfway between two floats, e.g.
  `-1619565.1875`: the UCRT rounds half to even, MSVCR71's `%f` / `%g` to the other neighbour; `atof` agrees);
  **a dangling exponent** (61: `00.15E|...`: MSVCR71 converts `00.15`, the UCRT fails). **`atof` agrees on every decimal
  number.** Which of them reach the game: the only float reader of the cfg / mis / ini data is `atof` (FileManager's
  `CIniFile::GetPrivateProfileFloat` / `Double`, `GetFloatNo`, and the list parsers of ContactSettings, Dials, NavMap,
  MapTools): no key the source reads as a float has a hex / inf / nan value in either data set (a scan of the keys:
  0). The sscanf sites read menu layout, NavMap / Dials / PageLoading / ConfigureMan values, the radio message lines and
  SimData's storm: in data\Menu and data\Cfg no tie occurs (their differing fields are hex colours / ids read with
  `0x%X`, `Name=Info...`, and `3=0E;...` comments), and the radio-message format differs on no line. So **on the
  stock and GWX data the parsed values are equal**; a mod that writes hex / inf where a float is read, or a %f/%g field
  with more than 24 significant bits, would parse differently (a 1-ulp tie difference, or 0 against a number). No
  MSVCR71-compatible parser was added (decision 5: only where a test finds a difference that matters).
* **Float to text** (`run_crt_parse.py --print`, `crt_parse\crt_print.cpp`): 1,271,612 doubles (every numeric data value,
  as double and as float, seeded random values, binary fractions, values near 0, more than 17 digits, inf / NaN) through
  `%f`, `%.2f` and `%f` of a float: the UCRT differs from MSVCR71 in 25,652 / 47,263 / 28,955 of them (exact ties: half
  to even against half away; values past 17 significant digits: MSVCR71 rounds its 17-digit text, ties at the 18th digit
  down; `-0.0`: MSVCR71 drops the sign; inf / NaN: `1.#INF00`, `1.#QNAN0`, `-1.#IND00`, `%.2f` `1.#J` / `1.#R` against
  `inf` / `nan`). **`SH3\Crt71Fmt.h` `Crt71FormatFixed` reproduces MSVCR71: 0 differ** in all three. Where floats are
  printed into data: `CIniFile::SetPrivateProfileFloat` / `Double` (`"%f"`, FileManager.dll: the career / patrol / player
  submarine saves, `main.cfg` ParticleDensity, the radio message cfg), `CMapPoint::ToString` (`"%.2f"`, the saved map
  tools: **fixed**), SimData `Platforms.cpp:261` (`"%f,%f"`, StormConditions of a written platform cfg). FileManager and
  SimData are not sh3.exe sources: **the same change is needed in `FileManager\IniFile.cpp:297,314`** (and
  `SimData\Platforms.cpp:261`) to keep v2.0's save text; until then those values differ from v2.0's text in the last
  printed digit (≤ 1e-6, half a unit of the 6th decimal) for ties and in the sign of -0.0. Every other float `sprintf`
  of sh3.exe (40 sites) is UI text (PageBarracks, PageRecognitionManual, PageUboat, PeriscopeView, ...), a debug text
  (Terrain.cpp) or the Modernization log line: allowed to change. No `%n` in any format.
* **StabFmt.h** (`src\tests\sh3commands\run_stabfmt.py`, both toolchains): 200,000 random formats; whenever the model
  accepts one, the real CRT's sprintf neither reaches the invalid parameter handler nor writes past the bound: 0
  failures with MSVCR71 (84,680 accepted) and with the UCRT (38,724 accepted).
* **STL / `time_t`**: no `time_t` in a saved or sent struct of sh3.exe (`_finddata_t` is used for names and sizes only;
  its 64-bit times are never stored); STL members only in UI list models (`TListModel`, the lobby / results pages) and
  game/Locations.h's in-memory multimaps; the size checks of the pages holding them still hold; nothing STL is saved
  or sent.

**Tests.** VC7.1: SH3 (test_timer + run_com_rules + run_crt_parse --print), Mission, CommunityPatches, Stability,
Modernization, menubase, sh3commands (+ run_stabfmt), game/font, game/GameInfoSensor, game/TerUtils: all pass.
`--vs2022`: SH3 (test_timer), Modernization (new switch), Stability, CommunityPatches: pass. (menubase, Mission and
game/* link VC7.1 stubs / msvcrt and were not ported.) `python -m pytest -q re/tests`: 259 passed, 216 skipped.

**For later packages.** WP7: the first run of the VS2022 sh3.exe is the first time the gameinfo grouped sections,
the CrewData view and the four one-definition helpers execute. WP8: a save made by v2.0 and by 3a from the same load
differs in `%f` text until FileManager uses `Crt71FormatFixed`. WP9: `/Zc:inline-` and the four inline-in-one-TU
functions; the gameinfo grouped sections go when CrewData's overlay becomes one object.

### 5.6 WP7: the first in-game run (2026-11-29) and the STL layouts

The user's desktop build (all 28 images, VS2022) started and ran the menus, then crashed loading into the world:
`STATUS_HEAP_CORRUPTION` (0xC0000374) in ucrtbase `free`, from `EngFree` in `CAllocListProp::LoadValue` (property.dll),
loading the `Categories` list of an `InteriorEffectsManager` (EffectManagers.act). The cause: **msvcp140's
`std::string`, `vector`, `list`, `map`, `set` and `multimap` are 4 bytes smaller than VC7.1's** (VC7.1 stored the
empty allocator / comparator objects), so every member after one moved. `InteriorEffectsManager` holds two
(`CTimers::m_Timers`, `m_ByName`). Its property table names the members by VC7.1 offset (`(void *)0xD8`, `0xDC`, `0xE0`),
so the loader wrote the list pointer into `m_nCategories` and later freed garbage. The same class of fault was
waiting in raw reads such as `PageGame.cpp`'s `*(CTerrainMaps **)(m_79c + 0x70)` (`CTerrain::m_maps`, at 0x6C under
VS2022 because `CLocations` derives from a multimap), in views, and in literal sizes.

**Fix: the VC7.1 layouts are restored.** Each STL data member, and each class derived from an STL container, is
followed on the same line by `SH3_STL_PAD`. Under VS2022 that is a 4-byte `char` member
(`vs/shared/toolchain_check.h`, the forced include); under VC7.1 it is empty: a three-line `#ifndef` fallback after
the last `#include` of each of the 20 files that use it (none uses `__LINE__`; the pad itself sits on the member's
line, so nothing after it moves). Not in `Kernel.h` or `Stability.h`: tried first, a new identifier in a widely included
header, even inside a skipped `#if` block, reorders VC7.1's symbol table in unrelated TUs (`gameinfo.obj`, `MisNet.obj`,
`MisUnits.obj`: same symbols at the same `.bss` offsets, COMDATs in another order, so 56 bytes of sh3.exe differed);
comments do not. 39 sites in 11 images:
EffectManagers (`CTimers`, `InteriorEffectsManager`), FileManager (`CBigFileManager`), LipsSync (`LipsSync`,
`LipsSyncMng`), MessageNet (`CIDManager` ×4, `CMessenger` ×2), Multiplayer (`CFileEntry`, `CGSDownload` ×2,
`CRemoteSessions`, `CLanSessions`, `CLobbyRemote::m_URL`), SH3Collisions (`CHitListeners`, `CShipDamageState`),
SimData (`TNamesMap` ×2), StateMachine (`SActionCall`, `CTransition`, `CStateMachineClass`, `CState`), Utils (`CLookAtCtl`,
`CTimeComprManager`, `CManagerInit`, `CObjectLibrary`, `CLibraries`, `CVarSet`), sh3.exe (`TListModel` and its `Row`,
`CNetClassModel`, `CNetResultsModel`, `CMineFields`, `CNets`, `CLocations`, the NavMap `CTerrainV` view).

**How it was checked.** (1) A scan of the VS2022 PDBs (llvm-pdbutil type records) for every class that holds a std::
type directly or through bases / members / arrays; after the fix, every std::-typed member or base is followed by a
pad (0 violations). (2) Every member line with a `// +0xNN` comment (7,386 members whose class is in a PDB) compared
with its VS2022 offset. Before the fix that showed the STL shifts; after it, the 60 remaining differences are all
comment conventions (offsets counted from an enclosing record or a base at +4, absolute addresses in `SAcesUA`, the
documented SH3B-35 growth of `CPageUboat::m_bac` and the UI-38 member added to the `EvLaunch*` classes). Classes without
STL members are laid out by the same rules by both compilers. `time_t` is not a data member anywhere (only in
locals: `_finddata_t`). (3) VC7.1: the DLL comparison passes for all 26 images, and sh3.exe is byte-identical to the
HEAD build.

**Second run: into the world, crash after about 15 s.** An access violation in EnvSim's `SEnvMgr::Animate` (the
10-second generator check): EnvSim walks sh3.exe's land-location multimap (`CTerrain::m_locations`, the root's +0x79C,
+0x20) through its own copy of VC7.1's `_Tree` (`SEnvMgrNet.h` `EnvShipMap` / `EnvShipNode`: allocator word, head at
+4, key at node +0x0C, `_Isnil` at +0x15). msvcp140's tree keeps the head at +0 and the size at +4 (it read the size,
0x307, as the head) and its nodes hold colour / nil before the value. The pads restore the offsets of the members
around a container, not the container's insides, so a copy of the library's internals needs the real type: under
VS2022 `EnvShipList::m_map` is a `std::multimap<int, char *>` (+ `SH3_STL_PAD`, the layout of `CLocations`) and the loop
uses its `find` / iterators; the VC7.1 mirror stays for the VC7.1 build. The sources have no other copy of STL
internals (searched for tree / node / nil / VC7.1 container mirrors); the other DLL views of sh3.exe's terrain
(SH3Collisions +0x08, SH3Sim +0x08, SH3Controllers' `BirdUnitGrid` +0x60 / +0x64) read members, at the VC7.1 offsets
the pads keep. MSAA: Kernel's state in the dump says active (`MsActive` 4, status 2); the visual report is open.

**For stage 3b/3c.** The pads are a device: they go once every fixed offset is a member name (`offsetof` in the
property tables, member access instead of `+ 0x..` reads and views), which x64 needs anyway.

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
   **Revised 2026-11-29 (decision 1):** v2.0 saves do not load in 3a, so the comparison starts from a **new
   mission or patrol** (StateDump runs in mode 0 too, with the random generators re-seeded): same mission, both
   builds, M seconds, compare. A rare flipped discrete decision is expected (6.4) and judged, not a failure by
   itself. Saves: each build loads its own (3a save → 3a load). **Checked 2026-11-29 by the user: the VS2022
   build loads its own in-patrol save.**
   * Load a save, run M seconds with `g_bRecord`'s fixed clock and no input, then write every unit's id, type,
     position, heading, speed, damage, the environment (time, weather state, wind), the player boat (depth, fuel,
     battery, torpedo tubes), crew and career fields.
   * Compare v2.0 against 3a: discrete fields equal, floats within tolerance (start: 1e-4 relative, 0.01 m
     absolute after 60 s).
   * Save set: the user's own saves plus one per campaign phase. The same comparison also covers the
     `[Stability]` switches: run the set with `Enabled=0` and `=1`.
   * **Built (2026-11-29):** `Stability/StateDump.cpp` in both builds (SH3-Premodernization 5249a30); user guide and
     dump contents: [WP8_STATEDUMP.md](WP8_STATEDUMP.md); comparison `re\tools\statedump_compare.py`. Not run yet.
5. **Save bytes:** ~~a save made by 3a from a loaded v2.0 save, compared byte for byte with the save v2.0 makes from
   the same load; cross-load in both directions~~ **dropped 2026-11-29 (decision 1)**: no cross-build loading in 3a.
   The tool stays for 3b's snapshot format.
   **Tool (2026-11-29):** `re\tools\savecmp.py` (file by file; text lines with number tolerance, binary ranges as
   float-near or not; the .sav / .isf are not split into messages yet), with `[Debug] StateDumpPause=1` for saves of
   the same state ([WP8_STATEDUMP.md](WP8_STATEDUMP.md)).
6. **`.rep` / message stream** (`.rep` turned out unusable, a save load is the replay; the log found 6.4):
   MessageNet already serialises everything. A logging switch writes each sent and
   received message (type, length, bytes). Replay the same `.rep` in both builds: the message sequence must be
   equal, float fields within tolerance.
7. **ini:** both builds dump the effective `communitypatches.ini` values at start: equal. **Built:** `statedump_ini.txt`
   with `[Debug] StateDump=1` ([WP8_STATEDUMP.md](WP8_STATEDUMP.md)).
8. **PLAYTEST.md** in full, once, on the user's desktop.

Multiplayer between a v2.0 and a 3a machine is **not** a goal. Floats differ in the last bits, so the builds may
diverge. 3a hosts with 3a only. Same-build multiplayer is deterministic as before (one binary, one compiler).

### 6.4 Finding: a save load re-runs the mission engine, bit for bit (WP8, 2026-11-29)

Loading the user's v2.0 save `beans` crashed the VS2022 build: twice, at different points (a unit with no name in
`CUnitNamesMap::RemoveUnit`; a `CUnitGroup` taken for a `CUnit` in `CMisUnitsConfig::SetupUnit`). Evidence:
* `[Debug] MessageLog` on both builds: the 9,803 messages received before the crash are byte-identical.
* A full dump: message 0x72 (create the 3D instance of object 0x562E) found a `CUnitGroup` at that ID in VS2022, a
  unit in v2.0.
* `SimDataIDs.log` (new, `SimData/SimIdLog.h`, same key): every mission-object ID registered and released; the two
  builds agree for 35,846 lines, then VS2022 deletes random-group instance 0x53CA (`EvolveRandomGroupInstance`,
  last waypoint reached within the step: `time > dt` with `time = dist / (m_fSpeed * 0.51499933f)`) one pass
  before v2.0 does, and every later ID differs.

Cause: a save holds the message history; a load replays it and the mission engine (MissionEngine.dll with SimData's
mission objects and sh3.exe's mission code) runs its own logic again, creating and deleting objects whose IDs
the later messages name. VC7.1 keeps float temporaries in x87 registers (DoFrame sets `_PC_64`), VS2022
`/fp:precise` rounds them (the 28 exceptions of 6.3): equal within tolerance, but a comparison near its threshold
flips, and with it the ID sequence. A build loading its own saves computes the same bits and is not affected.
Decision 1 (changed): clean break; the 3b save system stores a snapshot of what a load now re-derives (objects with
their IDs bound through `CIDManager::SetObject`, positions as bits, waypoints, random state, the mission clock),
so x86 and x64 builds load each other's saves. The career files (`Careers*.cfg`, `Crew_Career_*.cfg`,
`Patrols*.cfg`) are text read field by field, so a career in port should carry over: to be checked.

### 6.5 WP8 item 4: the state-dump comparison from a new mission (2026-11-29)

The same new mission, `StateDump=1`, run in v2.0 and in the VS2022 build on the user's desktop:
* **Each build repeats itself:** two v2.0 runs bit-identical; two VS2022 runs identical except 3 floats of
  `env.worldOffset`, garbage in both (the dump reads a field that is not there: a dump-tool bug, to fix).
* **The effective ini values are equal** (`statedump_ini.txt`: only the compiler name and the print format of one
  value differ, `9.99999997e-007` / `-07`, the same bits).
* **The structure is equal:** all 145,761 dump keys exist in both: the same units, groups and objects.
* **The 3D ships' wave motion and the boat's gauges** differ by float-sized amounts (matrix entries <= 4e-5, headings
  <= 3e-4 rad, gauges <= 1.2e-3); the tool's default 1e-4 relative tolerance is meaningless on values near 0.
* **The mission engine's off-screen units** (143 of them) are displaced along their routes by up to 36 m (aircraft)
  and 24 m (ships), the same units on the same waypoints. A 1-second dump shows exactly the same offsets as the
  60-second one (142 of 143 unchanged), so they come only from the fast-forward at mission start (each unit evolved
  from its entry date, days to weeks of route in one go) and do not grow in play: float accumulation over that
  history (10^-8 .. 10^-6 of the distances covered). The speed product's rounding alone does not explain them
  (units whose product rounds exactly are displaced too); **found in 6.3b**: the straight-on branch's `float rad`
  (MissionEngine.cpp:222 / :314), across the track, for units past their last waypoint. Judged acceptable:
  bounded, one-time, and no decision changes (no unit created, deleted or on another waypoint).
* **The random generator** (`[Debug] RandomLog`, Kernel/RandLog.cpp, re/tools/randlog_compare.py): through the
  whole mission load (2,875,067 calls between StateDump's two reseeds) both builds draw the same values in the same
  modules. In the first second of play every module draws the same number of values except **Particles.act: 244
  more in VS2022** (161,104 against 160,860). `FastParticleGenerator::Update` emits while `m_fTime < m_fInterval`
  with `m_fTime += rate - m_fInterval` in floats: VC7.1 rounds the sum once (x87 register), VS2022 rounds
  `rate - m_fInterval` first, so a last bit differs now and then and an effect emits one particle more or fewer in a
  frame. The particles share the game's one generator, so every later draw is shifted: the first gameplay draw that
  differs is `cmdr_AIShip::vf37` (SH3Sim) after 65,262 draws, and the AI then chooses differently (a destroyer in the
  player's group 72 m off after 60 s). The dumps' `env.random.next` differs for the same reason (the dump reads
  the generator at another point of the draw stream).

**Verdict:** every difference found starts at a float rounding (6.3's mechanism) and none is a port bug. The 3D world
diverges within seconds because visual effects and the AI share one random generator, so any float flip in a
particle timer changes the AI's random numbers; the original game has that property too. It matters only for
cross-build saves and multiplayer, both excluded (decision 1). A possible later improvement (behaviour change, not
3a): a generator of their own for the particle effects, so effects cannot change gameplay; useful for 3c's x86/x64
consistency.

### 6.6 Finding: for-scope sites that compiled under VS2022 but changed meaning (2026-11-29)

VC7.1 (no `/Zc:forScope`) keeps a `for (int i = ...)` variable alive to the end of the enclosing block; VS2022 ends
it at the loop. Where a later use then finds an **outer** variable of the same name (C4288 under VC7.1, 105 sites in
`game/gameinfo.cpp`, 524 in `SH3/Pages/PageBarracks.cpp`), VS2022 compiles it without an error, bound to the outer
variable. Exact check: every TU of the VC7.1 recipes (sh3.exe, Kernel.dll and the 26 other DLLs / plugins; the 46 `/GL` objects
compiled with `/GL-` for the check) built under VC7.1 with and without `/Zc:forScope` (`CL` / `_CL_`), each object
compared per function (COMDAT bytes and relocation targets). Code differs in exactly three functions:

* `CGameInfo::Init` (gameinfo.cpp:4157-4160, the Flotilla.cfg year-row search): **a bug**. The slot index after
  `for (int i ...) if (row[1 + i] == -1) break;` was Init's own uninitialised outer `i` (VS2022 C4700 at the logical
  line 3143): a starting flotilla was written to `m_flotillasByYear[y][1 + i]` with whatever `i` held (with the
  stability switch on, any value of 10 or more as slot 9; a negative one out of the row) instead of the first free
  slot.
* `CPageBarracks::CPageBarracks` (PageBarracks.cpp:4801, 4898) and `CPageBarracks::PoolPageUp` (:5385): the
  reconstruction's own-counter devices (a second `i` up to the end of the block, for VC7.1's register homes). The
  later loops re-initialise `i`, so the behaviour was the same; only the code differed.

Fix: `int i; for (i = ...)` on the same line (no line shifts, `__LINE__` unaffected), which binds the same block-scoped
variable under both compilers. VC7.1 objects of both TUs are byte-identical before and after (apart from the object
path in `.debug$S`), and with the fix `/Zc:forScope` changes no function in any TU. The other C4288 sites bind
differently too but give identical code (each later use writes the variable first) and are left as they are.
(An earlier inventory also listed `SetCrewConfig` and `UpdateReports`: an artefact of its per-function keying; the
exact comparison shows no difference there.)

### 6.3 results: the differential-function harness (WP8 item 3, 2026-11-29)

**Run:** `python src\tests\diff\run_diff.py [--quick]` (`--no-images` / `--no-exe` for one side, `--rebuild-images`,
`--samples N`, `--cases N`, `--seed S`). Builds into `build\wp8_diff\` only (the game folders are read: `msvcr71.dll`,
`msvcp71.dll`, the data files); a table on stdout, `build\wp8_diff\results.json` with the evidence of every function.
Exit 0 = no FAIL. Full run 3 min (plus the image builds the first time), `--quick` 25 s.

**Two sides.**

* **exe side** (`diffexe.exe`: `exe_main.cpp`, `t_cp.cpp`, `t_crt.cpp`, `diffrec.h`): the eight `CommunityPatches\*Calc.cpp`
  TUs and the tests, compiled twice with their sh3.exe settings: VC7.1 = build.json flags + `CP_ENABLED MOD_ENABLED
  STAB_EXE STAB_ENABLED`, against `msvcr71.dll`; VS2022 = the 3a flags of sh3.common.props + the generated project's
  settings (`vs\gen_projects.py`: `/Ob1`, `/GS-`, `/Zc:inline-`, the defines and `SH3CommonDefines`), UCRT +
  `ftol_compat.obj`. Inputs from an integer-only generator (splitmix64, exact grid values), echoed and checked equal.
  The FPU at DoFrame's state (`_PC_64`, round to nearest) before every call.
* **image side** (`imgdrv.exe`, `img_cases.py`): both builds of Kernel, property, MessageNet, FileManager, SimData,
  Utils, DrawLib, EnvSim, SH3Sim (VC7.1: `build_all_dlls.py --no-check`; VS2022: `build_vs.cmd`) are loaded by ONE
  driver (built once by VS2022) and functions are called by their `.map` addresses: Kernel's exports, EnvSim's
  external functions (no LTCG: standard conventions), SH3Sim's TDC through the virtual `wpn_SubTorpedoSys::vf33`
  (LTCG gives the non-virtual `SimTdcSolve` a register convention: ecx = p, edx = w; m_Link.m_pTarget at +0x84
  checked in the disassembly). Objects are byte buffers (EnvDate, a zeroed SEnvMgr with the time / date / place
  fields, the torpedo system and the boat's velocity). A third run of the VS2022 images with `_set_SSE2_enable(0)`
  shows what the asin / acos wrappers of 3.2 would change.

**Coverage (full run).** exe side: 200,000 samples per function (iterated: 400,000 / 200,000 steps); image side:
2,000 cases per Kernel / EnvSim function (StarPositions 125 × 500 stars), 10,000 TDC solutions, 4 × 200,000
`UpdateTime` steps. 145 tables:

* community patches: RoundNearestEven, RangeRoundOf, TelegraphCapOf, AtLeastOnceOf, PerSecondStep (iterated, 5 dt),
  NightFactorOf, InRangeOf, RepairHoursOf / RepairStepOf, OxygenTickOf (iterated, 4 classes), UTankerFuelOf /
  StoreOf, WatchOfficerRangeOf, the Diesel* set, the Sensors set (RadarClearManned, FogWarning, Periscopes,
  SnorkelCap, DudProbability, HydrophoneStep, DiveWaitMinutes), Stiebler Cmd (ScuttleDueByTime, SavedByUboat,
  SurvivorSplit, MinimumTC), Stiebler Sim (AsdicMinSurface, WeatherMeterZoom, LayoutMark, SilentRunningStep,
  FidoHullAfterHit, FidoHit), wolfpack geometry (PackBearings, PlaceOne, Abort / Available / PackFail percent),
  patrol grid (GridRequest, GridDeny);
* Kernel: 40 exports (Math.cpp: matrices, vectors, quaternions, the triangle / polygon tests, Bezier, the transforms,
  sBiCubicEvaluator, fastsin / fastcos / VersorAngleToQuat with the real sine table, dwrev / wrev, RandomSeed +
  1,000 Random32);
* EnvSim: EnvDate (JulianDay, SetTime, GetTime, SetZoneFromLongitude, SetZone, MoveToLongitude, NextDay, PrevDay),
  DayFraction, GreenwichSiderealTime, DeltaT, Nutation, MoonEquatorial, HorizontalCoords, SunHorizontal,
  MoonHorizontal, StarPositions, SphericalToCartesian, SplitDate, ColorToRGB, GlobalWind::SetWind,
  SEnvMgr::UpdateTime iterated at dt 0.01, 1/30, 1, 8 s (up to 18.5 game days);
* SH3Sim: the TDC (both sides' gyro angle and run time);
* CRT: ftol_compat's six helpers against VC7.1's `_ftol2` (on doubles and on 64-bit ST0 sums), the casts as each
  compiler emits them (`(int)`, `(unsigned)`, `(__int64)`, `(unsigned __int64)`, `(short)`, `(unsigned char)`, of
  float, double and ST0 products), sin cos tan atan exp log log10 sqrt asin acos floor ceil sinh cosh tanh fabs pow
  atan2 fmod as compiled (at `_PC_64`, at `_PC_53`, and with SSE2 off), `atof` / `(float)atof` on all 164,910
  unique numeric tokens of the 4,979 text files of the Steam data and `GWX\data`, `qsort` with equal keys (10,000
  arrays up to 200 elements, 1 / 3 / 20 distinct keys and descending runs), `rand` (7 seeds × 1,000).

**Result: 145 functions, 142 PASS (114 within 4 ulp, 28 listed exceptions), 3 known differences, 0 FAIL.** Every
integer, bool, enum and branch output is equal in every table except the 3 known differences; every iterated
function's drift is flat (growth 50 → 100 % of the steps: ×1.00–×1.10).

Equal or within 4 ulp: all CRT math as compiled except asin / acos (**0 differences**: `/Qfast_transcendentals` gives
VC7.1's inline x87 and pow / exp / log / atan / sinh ... go to the same SSE2 code), `atof` (**0 of 164,910**),
`qsort` (**the same order of equal keys**), `rand` (**equal**), ftol_compat on every double (**0 of 1.2 M**),
all casts but one input, 13 of the 17 community-patch tables, 28 of the 40 Kernel functions, JulianDay, the
EnvDate members, GreenwichSiderealTime, DeltaT, Nutation, SplitDate, ColorToRGB, SphericalToCartesian (2 ulp),
Random32. asin / acos: 454 / 141 of 200,000 doubles differ by 1 ulp at `_PC_64` (4,694 / 8,586 of 50,000 at
`_PC_53`), **0 with SSE2 off**, and 0 in the `(float)asin((double)f)` form; in the image side SSE2 off changes no
result at all (the EnvSim / SH3Sim asin users store floats). So the wrappers of 3.2 remove the only CRT math
difference, but no game float result measured here depends on them.

**The exceptions** (all one mechanism, the one K7 found: VC7.1 keeps float temporaries and named float locals in x87
registers at 64 bits, VS2022 `/fp:precise` rounds each named float, each inlined call's argument and each double
return value; where the result is a difference of nearly equal terms its raw ulp count is large, so the budget is
given in ulps of the output's magnitude range, "scale ulp", or absolute). Measured maximum (budget) and the site:

| Function | measured | budget | where |
|---|---|---|---|
| cp.OxygenTickOf (iterated) | 16 scale ulp (2.4e-7 of the deficit), drift ×1.00 | 20 | `x = rate * crew / crewMax * activity`, a float local summed into the deficit; the message ticks are equal |
| cp.Sensors misc | 1 scale ulp (raw: -5.2e-8 against 0.0) | 4 | DiveWaitMinutesOf(-60) = -60 / 60 + 1 |
| cp.Stiebler Sim | 0.25 scale ulp | 1 | FidoHullAfterHitOf: `float hit = 0.75f * full` |
| cp.Wolfpack geometry | 0.0141 m | 0.02 m | PlaceOneOf: `float rad = bearing * 0.0174533f` (1.4 cm at 30 km) |
| VectorInverseTransform, Reflect, ComputeFaceNormal, QuatToMatrix, GetBezierCoefs, Transform3D::SetRotation, sBiCubicEvaluator::SetTriangle / EvalY | ≤ 1 scale ulp | 4 | float temporaries, cancellation (the K7 "3a" column) |
| GetMatrix | 23.9 scale ulp (1.4e-6) | 32 | cross products of nearly parallel random vectors, normalised (ill-conditioned inputs) |
| fastsin / fastcos / VersorAngleToQuat | 12.4 / 12.2 / 6.3 scale ulp (7.4e-7) | 16 | the inlined SinLookup's float argument (VC7.1 unrounded): the interpolation fraction moves by 2^-17, below the table's own error |
| DayFraction | 7.9e-12 (of a lunation: 20 µs) | 1e-11 | JulianDay()'s ST0 return used unrounded by VC7.1, rounded to double by VS2022; `JD - 2423407` cancels 7 digits |
| MoonEquatorial | 15.2 scale ulp of a double (1.8e-15 rad) | 32 | double locals: 64-bit in VC7.1, 53-bit in VS2022 |
| HorizontalCoords, SunHorizontal, MoonHorizontal | 1 / 2 / 2 scale ulp (9.5e-7 rad) | 4 | float `a`, `(a + pi)` terms; azimuth near 0 / 2pi |
| GlobalWind::SetWind | 4.1 scale ulp (4.9e-7) | 8 | `a = (heading + 180) * 0.017453292f`, cos / sin near their zeros |
| StarPositions | 4.7 scale ulp (2.3 mm on a 5 km dome) | 8 | float `lst`, `cH`, `az` |
| SEnvMgr::UpdateTime (4 dt) | ≤ 1.9 mm of the sun / moon dome positions (radius 2 km; 5.5–31 scale ulp), drift ×1.00–×1.10 | 3 mm | time of day, date, `m_fLastUpdate` and the update ticks **equal on every step**; the sun / moon positions follow SunHorizontal / MoonHorizontal |
| wpn_SubTorpedoSys::vf33 (TDC) | gyro angles ≤ 3.3e-5 rad (0.002°); run times ≤ 0.031 s below 3,000 s; 3e-4 relative in degenerate cases | 1e-3 relative | SimTdcIntercept's `1 / a` and `sqrt(b² - ca)` with float temporaries; the degenerate random cases (torpedo barely faster than the closing target) have run times of days |

**Real differences found** (the first fixed, the second reported: `KNOWN_DIFF` in run_diff.py):

1. **ftol_compat is not VC7.1's `_ftol2` for two ST0 values.** VC7.1's `_ftol2` (round to nearest, then correct)
   returns the integer indefinite `0x8000000000000000` for an ST0 value of exactly 2^63 − 0.5 or −2^63 + 0.5 (only
   representable at 64-bit precision, e.g. `x + 0.5` with x = ±2^63 in ST0); ftol_compat (chop) gives the truncation
   `0x7fffffffffffffff` / `0x8000000000000001`. Evidence: `crt.ftol helpers on 64-bit ST0 values`, x = −9.223372036854776e18,
   y = 0.5: VC7.1 `0x8000000000000000`, all six 3a helpers `0x8000000000000001`; x = 9.223372036854776e18, y = −0.5:
   `0x8000000000000000` against `0x7fffffffffffffff`; and in the compiled casts `(int)(xf + 0.5f)` with
   xf = −2^63: VC7.1 0, VS2022 1. Every other value is equal (on doubles: 0 of 1.2 M; on ST0 sums near ±2^31,
   2^32, 2^62, 2^63, 1e18, 1e19 with fractions .25–.75: only those two). No game value reaches ±2^63; 3.3's comment
   in ftol_compat.cpp ("the same 64-bit result as VC7.1's round-and-correct _ftol2 ... including the indefinite
   value") is true for doubles, not for these two extended values. **Fixed (2026-11-29):** `sh3_ftol_trunc64` now
   stores a copy with the caller's rounding first and returns the indefinite when that overflows, as VC7.1's
   `_ftol2` does; rerun: `crt.ftol helpers on 64-bit ST0 values` 0 of 1.2 M, 144 PASS, 1 KNOWN DIFF, 0 FAIL.
2. **VC7.1 folds a `-0.0` / `-0.0f` literal to +0.0** (in static data and in code); VS2022 keeps the sign
   (`cc.literal -0.0`: bits 0 against 0x80000000). A grep of the game sources finds **no such literal** (3 hits, all
   comments), so no game behaviour changes; new code must not rely on either.

**Open.** Not covered: CrewAI aiming and the other sh3.exe TUs with game-state dependencies (MisTDC's CTDC
members need the tube system; only the SH3Sim solution they call is tested), the SH3Sim motion steps (obj_Hydro::vf35,
the Ship / Submarine vf42, Torpedo::Update: virtual and callable, but they need full object layouts and
`s_pSimMan->WaveHeight`), sensor detection, the EnvSim weather cycle (SEnvMgr::RandomWeather; WP5's `wx_caves.py`
covers the weather timers), and inputs recorded from a play session (the state dump of item 4 can supply them).
The atof part reads the Steam and GWX data only (no OneAlex folder is named in the docs).

### 6.3b results: the remaining targets (WP8 item 3, 2026-11-29)

**Run:** the same `python src\tests\diff\run_diff.py` (now 276 functions: 275 PASS, 130 of them listed exceptions, 14
with explained flips; 1 KNOWN DIFF (the `-0.0` literal); 0 FAIL; 118 s full). `--targets x_mission,x_motion,...`
picks the new modules (`none`: none), `--no-base` skips the 6.3 tables. MissionEngine.dll joined the image list.

**How.** One module per target, `src\tests\diff\x_<name>.py` with `run(ctx)` and its own BUDGET (merged into
run_diff's; a budget may now also hold `flips: n` (discrete flips the reason explains with their margins: verdict
`PASS (explained flips)`), `drift_ok` and `growth: x` (an accepted drift growth)). Two kinds of programs, both writing
diffrec.h tables that run_diff compares as the exe side's:
* **typed image drivers** (`drv_*.cpp` on `drvcore.h`): built once by VS2022, run against each build's images; objects
  are byte buffers at the header offsets with the image's own vftables, fake engine objects are driver code, calls
  through typed pointers (thiscall spelled `__fastcall` with a dummy edx), x87 at `0x037f` before each call;
* **sh3.exe TUs compiled twice** (CrewAI / MisTDC / UnitUtils, Sensors / SensorParams): VC7.1 with build.json flags +
  `CP_ENABLED MOD_ENABLED STAB_EXE STAB_ENABLED`, VS2022 with the 3a settings + ftol_compat; each test exe links its
  own build's import libraries and runs on that build's images; other externals bound to aborting stubs
  (/ALTERNATENAME on the linker's unresolved list; none was called).

**Coverage and results** (side: me = mission engine, sim = SH3Sim motion, sens = sensors, env = weather,
tdc = TDC / crew):

| Target | Functions | Samples / steps | Tables | Result |
|---|---|---|---|---|
| 1. TDC, CrewAI aiming (`x_crewai`) | `ComputeFiringSolution` (→ the real SH3Sim vf33), `CTDC` Solve and the re-solving setters (SetRange / AoB / Speed / Bearing / TorpSpeed, ApplyObservation, SetLock, UpdateTorpedoSpeed, FindSpeedIndex, IsInFiringEnvelope), `RelativeBearing`, `CTargetTask::SelectAttackTarget` (the torpedo officer's target), `ComputeDeckGunAim`, `RandomizeAimError` | 100,000 per function, 40,000 CTDC sequences (6 tubes, 30/40/44 kn speed table), 1–6 contacts per target choice | 6 | all PASS (4 exceptions), **0 flips** |
| 2. SH3Sim motion (`x_motion`) | `CSimUnitBase::Update` → vf35 of obj_Hydro, unit_Ship (vf42 engines, SAirWing::Act rudder), unit_Submarine (tanks, DepthCtl, planes, air intake, vf42), `amun_Torpedo::Update`; orders by vf41 / Message 0 / vf43 | 11 cases × dt 0.01 and 1/30 × 10,000 steps (ship 0→full, 8 kn rudder 20°, 15 kn in waves; sub surfaced 10 kn, crash dive, 30→15 m; torpedoes 30/40/44 kn with gyro turns and depth changes; a hydro body in waves and on a flat sea) | 46 | all PASS (39 exceptions, 7 with explained flips) |
| 3. Sensor detection (`x_sensors`) | sh3.exe `CSensorsCtl::Action` → UpdateSensorStates → `Detect` (real `CSensorsConfig` reading GWX `Sensors.cfg`); SH3Sim `cmdr_AIFight::Detect` (the AI; obj_Sensor only stores config) | 20,000 samples × 6 sensor types (6,793 rolls reached); 40,000 AI samples (9,391 sightings) | 6 | all PASS (2 exceptions), **0 flips** |
| 4. Weather cycle (`x_weather`) | `SEnvMgr::RandomWeather`; the frame loop UpdateTime + Animate (the master's weather timer, the change and its draws, wind turning, UpdateWaves, FogTable, GlobalWind) for vanilla / H.sie / Stiebler / OneAlex rule sets | 20,000 RandomWeather; 13 runs: 1/30 s × 12 h, 1 s × 3 days, 10 s × 20 days (9.3 M frames per build, 1–52 weather changes per run) | 53 | all PASS (37 exceptions, 7 with explained flips) |
| 5. Mission-engine fast-forward (`x_mission`) | `CMissionEngine::EvolveUnit` / `EvolveRandomGroupInstance` with SimData's `UpdateRandomWaypoints` / `RandomizeWithDistance` first, as DoInitialEvolve; and stepped as in play | 3,000 ships, 3,000 aircraft, 3,000 instances (0–12 waypoints, Loop 100/75/50/0 %, 2 and 8 kn among the speeds, 1 h–21 days in one call); 200,000 steps at 0.01 / 1/30 / 1 s; all at `_PC_64` and `_PC_53` | 20 | all PASS (exceptions), **0 flips** (waypoint index, Loop draws equal) |

**Exceptions** (all the 6.3 mechanism; measured, budget = rounded up):

| Table | measured | budget | where |
|---|---|---|---|
| tdc.ComputeFiringSolution | gyros ≤ 2.0e-5 rad, run times ≤ 0.034 s below 3,000 s (days-long degenerate cases 2.2e-4 rel) | 1e-3 rel | vf33 (6.3) |
| tdc.CTDC members | ≤ 3 scale ulp (9.2e-5°, 3.7e-4 s) | 6 | `m_fAoB = v - m_fBearing + m_fAoB`, the degree conversion |
| tdc.RelativeBearing | ≤ 2 scale ulp (3.05e-5°) | 4 | `(float)atan2(..) * 57.295776f`: VC7.1 ignores the cast |
| crew.SelectAttackTarget | the chosen contact equal; the test's margin columns ≤ 7.5 scale ulp (1.8e-6 rad) | 12 | |
| sens.Detect chance | 260 of 6,793 chances differ (81 % by 1 ulp), ≤ 3.4e-6 rel | 1e-5 rel | a product of (1 − x) factors; GetSpeedKnots' ST0 result unrounded in VC7.1 |
| sens.AI Detect | ≤ 9.2e-5 /s (1.5e-4 rel near the detection limit) | 2e-4 abs | `(min(pr,1) − sens)/(1 − sens)` cancels |
| sim: torpedoes | ≤ 1 scale ulp, drift ×1.00 | 2 | SimXform / SetRotation float temporaries |
| sim: flat-sea hydro body, ship from rest, crash dive, sub 30→15 m at 0.01 | ≤ 9e-7 / 1.2e-4 / 3.1e-4 / 5e-5 m | 1e-5 … 1e-3 m | the ship's systems table amplifies via `1/max(|v|, 0.1)` in the thrust from rest |
| env.cycle / unit / changes | m_fTime ≤ 0.0044 s after midnight; vectors ≤ 4.5e-7; the timer overshoot ≤ 0.002 s | 4 scale ulp / 5e-7 / 0.004 | `m_fTime = t − 86400`: VC7.1 uses the 64-bit t |
| me.* (5.) | see the mechanism below | | |

**Flips, with their margins.** None in the TDC (closest: | |gyro| − spread | = 1.94e-7 rad; envelope 0.00626° from
its limit against ≤ 9.2e-5° of difference; two candidate contacts 4.05e-6 rad apart against ≤ 1.8e-6), none in the
sensors (no gate flips, no roll between the two builds' chances; expected flip rate 9.7e-11 per roll, AI 1.4e-4 in
the whole run), none in the mission engine. The others:
1. **SH3Sim sea-grid cells** (sim, 6 cases): `_SimMan::WaveHeight` reads the nearest grid vertex (no
   interpolation); a hydro point within float noise of a cell boundary reads the neighbour in one build and its
   buoyancy jumps. The first flip of each case lies as close to its boundary as the builds are already apart
   (hydro body 9.9e-4 / 7.9e-4 m against 1.7e-3 m; ship 15 kn 4.8e-5 / 7.4e-5 against 1.2e-4; ship 8 kn 6.1e-6 /
   3.6e-4 against 6.6e-4; sub surfaced 1e-4 / 2.4e-5 against 8.6e-5). The same body on a flat sea stays within 9e-7 m.
   Resulting position differences after 100 s: ≤ 2 mm (ships), 9 mm (sub 30→15), 7 cm (hydro body, 1/30 s), 0.15 m
   (sub surfaced in waves, 1/30 s); growth polynomial, no divergence.
2. **Submarine air intake** (`depth < m_f34C` in vf35): crossed by −7.9e-5 / 5.5e-5 m and 6.5e-5 / −2.9e-4 m; the air
   level changes the diesel order, so shaft rates, fuel and battery drift apart (fuel by 1e-6 of the total).
3. **RandomWeather's period** (52 of 20,000; on 1 April, 1 July, 1 October): the year position (91.5, 183, 274.5) ×
   0.0054644807f is exactly 0.5 / 1.0 / 1.5 when VS2022 rounds the float; VC7.1 keeps the 64-bit product, so
   `(int)h` = 47 (95) instead of 48 (96), margin 5.7e-6 h. VS2022 gives the intended value. Consequence (the
   1-October run): the weather changes 1 hour later in VS2022 and every later change differs (draws from the
   re-seeded generator). In play only when a change falls due on those three days; matters only across builds.
4. **UpdateWaves' rebuild** (`|harm − stored| > 0.1f`): at a fixed 1 s step the harmonics step by exactly 0.025, so the
   difference hits exactly 0.1; VS2022's rounded harm is not over it, VC7.1's 64-bit one is (margin 9.5e-8): one
   frame earlier, visual only. The exact ties come from the test's wave table and fixed dt.

**5. The fast-forward mechanism (6.5's open question).** Reproduced: displacements up to 94 m (aircraft), 7.5 m
(ships) and 59 m (instances) after one EvolveUnit call over days to weeks, deterministic per build, **the same at
`_PC_64` and `_PC_53`**, and no discrete change. 99 % of it comes from units that have **run past their last
waypoint** (or have none) and go straight on along their heading; on their routes ships are within 5 cm (≤ 1 mm
from RandomizeWithDistance, below), instances within 1 µm, aircraft within 0.7 m. Stepped as in play, ships on route
stay **bit-identical** for 200,000 steps.
* **The line:** `float rad = unit->m_fHeading * 0.017453292f;` in the straight-on branch (MissionEngine.cpp:222 in
  EvolveUnit, :314 in EvolveRandomGroupInstance). VC7.1 leaves `rad` in ST0 (`fld [heading]; fmul [k]; fld st(0);
  fsin`), VS2022 stores the named float and reloads it (`fstp dword [esp+34h]; fld dword [esp+34h]`). The direction
  differs by ≤ 2.4e-7 rad, so the unit is displaced **across** its track (not along it) by ≤ 2.38e-7 of the
  distance run straight on: along the track ≤ 6.4 µm, across ≤ 48.6 m in the test. **Proof:** the driver emulates both
  instruction sequences in x87 asm; each build equals its own emulation **bit for bit in 3,000 of 3,000** units
  (table `me.straight-on mechanism`).
* **Second contributor:** `AngleTo` (line 107): `(float)atan2(..) * 57.295776f`, then `+ 360`: VC7.1 drops the cast
  and rounds once at the store to m_fHeading, VS2022 rounds three times, so m_fHeading differs by 1 ulp after
  ~17 % of the turns (≤ 3.05e-5°); it enters the same straight-on branch (and a group's PivotAroundLeader).
* **Smaller:** aircraft altitude legs, `float dy = wp->m_fY - unit->m_fY` (line 234 / 321: VC7.1 `fst` keeps the
  unrounded copy for `dy * dy`) and the float `m_fY`: ≤ 0.7 m on route over weeks, ≤ 0.5 mm stepped;
  SimData `CMapPos::RandomizeWithDistance` (MissionObjects.cpp:542, `(float)(..) * 1000.0f`): ≤ 1 mm.
* **Not involved:** the speed product `m_fSpeed * 0.51499933f` (unrounded in both builds' code), and the x87
  precision (equal results at `_PC_53`).
* In play the same branch drifts linearly: ≤ 2.4e-7 of the distance (1.1 m after 200,000 s straight on at 150 kn,
  6.5 mm at 0.01 s × 200,000 steps).

**Found on the way (both builds agree, not a 3a difference):** GWX's `Sensors.cfg` lines
`... uses crew efficiency=true<TAB><TAB>;[comment]` load as **false** for all six sensor types
(`CIniFile::GetPrivateProfileBool` compares the value with its trailing tabs to "true"); to be checked against the
original FileManager.

**Still open.** CrewAI: ComputeDeckGunAim modes 1/3 with a found target, AAGunAim beyond RandomizeAimError,
CWeaponStations::EvaluateTarget, CTDC::SetTubesSpeed. SH3Sim: Init and the constructors are not called (the driver
sets what they compute), the torpedo pistol / hit trace / magnetic signal, the LuT / FaT / acoustic steering, front-plane
folding, damage flooding, collisions, the real CGameSim sea Height. Sensors: UpdateOmniscient, the group-leader
report, the H.sie hooks beyond their defaults, the SH3Sim wolfpack branch; the callee copies are compiled with
Sensors.cpp's flags. Weather: Clouds::Action / Rain::Action (textures), the multiplayer receive path, wave and fog
tables from scene.dat. Mission engine: groups (OffsetGroupUnitsPos / PivotAroundLeader), EvolveRandomGroup's spawn
loop, DeleteOnLastWaypoint. Everywhere: inputs recorded from a play session.

---

## 7. Work breakdown

Sizes: S ≈ ½–1 day, M ≈ 2–4 days, L ≈ 1–2 weeks of agent work.

| WP | What | Depends on | Size | Parallel with |
|---|---|---|---|---|
| **WP0** | VS2022 back on the VM. Choose and record the pin (toolset + SDK). Rerun the all-TU compile for the error classes per image. **Done 2026-11-28** except the D3DX link probe, which moved to WP1. Pin 14.44.35207 / 194435230 / SDK 10.0.26100.0, the desktop confirmed equal; compile results in 4.1 | reinstall | S | – |
| **WP1** | **Third-party first. Done 2026-11-28** (section 2). (1) The D3DX link probe against the June 2010 `d3dx9.lib`: links, imports the four functions from `d3dx9_43.dll`. (2) The four-function comparison with the 2003 library: matrix multiply and shader assembly bit-identical; filters and conversions last-bit on uncompressed formats; **DXT compression differs** (another encoder, same quality; in-game visual check in WP7). (3) The setup step `vs\setup\dxsdk_jun10.py`: reproduces `E:\tools\dxsdk_jun10` byte for byte. (4) libogg / libvorbis built by VS2022 through `vs\thirdparty\build_third_party.py`, offline from the verified archives; decoded PCM not bit-identical (1 LSB in 0.004–0.04% of the samples). (5) binkw32 import library through `vs\thirdparty\binkw32\` (a plain `lib /def` gives the wrong import name type; stub-object route), checked against the game's DLL and movietex.act. (6) ATL component present; Intro / comms-page probes link. (7) All Windows SDK libraries of the recipes link. `atlrx.h`: decision 7 (WP6), the licence question moot | WP0 | S–M | WP2 |
| **WP2** | Build-system skeleton. **Done 2026-11-28** (section 5): `sh3.sln` + 28 generated projects (`vs\gen_projects.py` from dll_recipes.py / recipe.json / build.json; `--check` in re/tests), `vs\Directory.Build.props/targets` (the pin, folders, SH3CheckToolchain, SH3Validate, the ini copy), `vs\props\sh3.common.props`, `vs\shared\toolchain_check.h`, `vs\shared\ftol_compat.cpp`, the June 2010 D3DX include / lib path after the Windows SDK, the wrapper `build_vs.cmd` / `build_vs.ps1` (vswhere, the pin check, the `vs\setup\dxsdk_jun10.py` hook; `build.cmd` stays the VC7.1 build). StateMachine.dll builds end to end (also Kernel.dll, property.dll and, with WP1's setup scripts hooked in, movietex.act); all 28 projects validate; a clone path with spaces works; the pin fails cleanly. The devices left out: 5.2; what WP3–WP6 need: 5.3 | WP0 | M | WP1 |
| **WP3** | **Kernel.dll** (everything depends on it): compile fixes (none in permissive mode: 4.1), `/GL`, D3DX, `D3D_SDK_VERSION` 31, layout asserts, MSAA. Then `check_dll` against v2.0. **Done 2026-11-28** (5.4): builds (/GL, d3dx9_43.dll, MSAA, all asserts hold); `D3D_SDK_VERSION` 31 (`Kernel\D3DSdkVersion.h`); against the v2.0 Kernel.dll (`vs\compare_image.py`): 639 exports and ordinals equal, 38 vftables equal, imports = d3dx9_43 for the static D3DX + the CRT; exported data equal after load; the K7 suite with `--vs2022` passes (differential within 1e-5, column "3a"). Fixed on the way: VS2022 exported 8 implicit move members (`ENG_NO_IMPLICIT_MOVE`) | WP1, WP2 | M | – |
| **WP4** | The engine DLLs: property, StateMachine (/MT), MessageNet, FileManager, Utils (+ .rc), SimData, MissionEngine, DrawLib. Exported STL classes: re-derive the size asserts (WP0: they all still compile). Compile fixes: MessageNet one declaration order (`/permissive-`), nothing else. **Done 2026-11-28** (5.4): all eight build; compile fixes IMessageNet.h `EngFree` (VS2022-only declaration, line 285 kept) and TRuntime.h `this->` ×3; **implicit move members of exported classes** were exported by VS2022 (32 more, ordinals moved) → `ENG_NO_IMPLICIT_MOVE` in property.h, FileManager.h, StateMachine.h, SimData.h; then exports, ordinals, vftables equal to v2.0 in all eight, non-CRT imports equal except 3 calls of existing Kernel exports; no exported STL class (nothing to re-derive); StateMachine passes no heap ownership across its boundary; no `time_t` in saved structs; FileManager / SimData suites pass with `--vs2022`. WP1's setup scripts now use the pinned toolset (`vs\vs_toolset.py`) | WP3 | M | – |
| **WP5** | The 18 plugins, in two parallel streams once WP4's import libs exist. (a) small: anim, BezierWaypoint, movietex, LipsSync, EventCamera, CameraManager, CameraBehavior, StateMachineCtl, Particles, EffectManagers, SH3Sound, Intro (/MT, ATL). **Stream (a) done 2026-11-29:** all 12 build (`build_vs.cmd -Project anim,...,Intro`); `compare_image.py` against a VC7.1 `build.cmd` of the same sources: exports, ordinals and exported vftables equal in all 12, 0 failures in 9; the failures of the other 3 are explained, not interface changes: CameraManager (VC7.1 expanded `sAutoPointer`'s implicit copy constructor in place: imports `??0sRefTarget@@QAE@AAU0@@Z` + `??_7sAutoPointer@@6B@`; VS2022 calls Kernel's exported `??0sAutoPointer@@QAE@AAU0@@Z`), CameraBehavior (the same for `sInput`'s implicit default constructor, `g_EscapeInput`: `??_7sInput@@6B@` → `??0sInput@@QAE@XZ`), Intro (/MT: kernel32 imports of the static CRT and of ATL 7.1 vs ATL 14 only: ATL 7.1's in-place `CComCriticalSection` / thread-locale conversion / `lstrlenA/W` vs ATL 14's `InitializeCriticalSectionEx`, `IsDebuggerPresent`, `OutputDebugStringW`). A load probe (LoadLibrary the 11 `.act` in turn on each build's Kernel.dll, then walk `sRuntimeClass::list`): the same 74 runtime classes registered in the same order with the same name, version, category and class ID. Fixes: **(1) `template <> T::RuntimeClass T::rtClass;`** (the per-plugin TRuntime instances, 29 lines in EventCamera, CameraManager, CameraBehavior, EffectManagers, SH3Sound) is only a declaration in C++ (VC7.1 took it as the definition: LNK2001): a VS2022-only `#if _MSC_VER >= 1900` block right after it repeats it with `{}`, so the definitions stay in place and dynamic-initialise in the same order; in AxisRotation.cpp / CameraParams.cpp, where EngAlloc `__LINE__`s follow, the line gets `AXISROTATION_RTCLASS_INIT` / `CAMERAPARAMS_RTCLASS_INIT` instead (`{}` under VS2022, empty under VC7.1; defined at the end of AxisRotation.h / CameraParams.h); (2) SdSubCtl.cpp:55,67 `int i; for (i = 0; ...)` (for-scope, same line); (3) BezierWaypoint.h:16 `ENG_NO_IMPLICIT_MOVE(sBezier)` (2 `$$Q` exports had moved 9 ordinals); (4) Intro build.json `_WIN32_WINNT=0x0601` (regenerated). VC7.1 after the changes (each image built before/after into the same folder): objects equal (TimeDateStamp masked) except EffectManagers' 8 (PCH signature only, untouched TUs too) and Intro's 3 (PCH signature and `$L` label numbers from the newer `_WIN32_WINNT`); all 12 images byte-equal except the timestamp. No native suite covers these images (src/tests has none; `headers/test_intro.cpp`, `test_movietex.cpp` are import-name checks of sh3.exe's view). (b) large: SH3Sim (/GL), EnvSim, SH3Collisions, SH3Controllers, Sound (+ third-party), Multiplayer (GameService). **Stream (b) done 2026-11-29:** all six build (`build_vs.cmd -Project SH3Sim,EnvSim,SH3Collisions,SH3Controllers,Sound,Multiplayer`; Sound links WP1's `sound_vorbis.lib` / `sound_ogg.lib` from the wrapper's setup step); SH3Sim: 36 TUs `/GL` + `/LTCG`, CPSim.cpp plain, as the recipe. The `/D` set of every TU equals the VC7.1 functional build's (build.json + `tu_options` + recipe defines `SH3SIM_CP`, `ENVSIM_CP`, `SH3COLLISIONS_CP` + `STAB_ENABLED`; checked per TU against the generated projects). `compare_image.py` against a VC7.1 `build.cmd` of the same sources: exports, ordinals and exported vftables equal in all six (Sound 72 / 4 vftables, SH3Collisions and SH3Controllers 5 data exports each, the others none); SH3Controllers and Sound 0 failures; the failures of the other four are explained, not interface changes: (i) `??_7ISaveLoad@MsgNet@@6B@` (SH3Sim, EnvSim, SH3Collisions) and `??_7IBaseObject@MsgNet@@6B@` (EnvSim, Multiplayer) are no longer imported: VC7.1 expanded the implicit constructor / the `MSGNET_INLINE_*_DTOR` inline destructor in place (storing the imported vftable), VS2022 calls MessageNet's exported `??0` / `??1` instead (notes), each of which is `mov [ecx], ??_7...; ret` with that same vftable, or drops the base's dead vptr store; (ii) Multiplayer's five ws2_32 imports (`WSAIoctl getpeername htonl inet_ntoa ntohl`) came only from the left-out `GameServiceSDK/Placeholder.cpp` (an address table that keeps the SDK library's imports; nothing calls them). Other notes: calls of Kernel's `??4sAutoList`, `??4sRuntimeClass`, `??1sController` and MessageNet's `??0IObjectCreator` where VC7.1 inlined. A load probe (LoadLibrary Kernel.dll, then SH3Sim, EnvSim, SH3Collisions, SH3Controllers, Sound, Multiplayer from each build, walk `sRuntimeClass::list`): the same 133 runtime classes in the same order with the same name, version, category and class ID. No SSE in the six images' own code (`/arch:IA32`; the only xmm instructions are in the CRT's `gs_support` / msvcprt `vector_algorithms` and in switch tables), so no `align(16)` buffer to check. Sound: the EAX 2.0 listener property-set GUID (a static in Sound.cpp) and the DirectSound IIDs are byte-equal in both images; LAME mpglib / Wave.c compile in-project with the 3a flags, Vorbis/Ogg are WP1's libraries (PCM last-LSB, WP1). Multiplayer: `time()` binds to `_time32` (32-bit, as MSVCR71's), `rand`/`srand`/`fflush` to UCRT. `re/archive/experiments/cpdll/envsim/wx_caves.py` on the VS2022 EnvSim.act: GWX wind PASS at both control words, OneAlex PASS at 0x007f; at 0x027f 154 differences over 2,400 steps, all in `m_fWeatherTimer` (+0x3B8: 1 ulp x128, 2-7 ulp x18, the timer accumulates), no change flag, state, count or Random32 difference (the VC7.1 build: 0); cause: `dt + m_fWeatherTimer` (CPEnvSim.cpp:271) is a float sum that VS2022 `/fp:precise` rounds to 24 bits before the double `t`, VC7.1 kept it at register precision; nothing reads the timer but the next sum (accepted, decision 1). (`wx_init.py` does not apply: VS2022 inlines `CPFindInterface` into `CPEnvSimInit`, the call it patches.) Fixes: **(1)** the `template <> T::RuntimeClass T::rtClass;` lines of SH3Collisions (Explossive, ObjectRemains, ShipDamageState, StaticObject, TerrainCollider) and SH3Controllers (ShellManager): a VS2022-only `{}` definition right after each, as 5a; RadarView.cpp, SensorData.cpp (2), UnitMark.cpp, where EngAlloc `__LINE__`s follow: `SH3CTL_RTCLASS_INIT` on the same line (defined at the end of SH3CtlCommon.h); **(2)** Lobbies.h `Reset()`: VS2022 `CRemoteSessionVector().swap(*this)` / `CLanSessionVector()...` for the private `_Tidy`; **(3)** PageModes.cpp: the `SIDNet id` loop in a VS2022-only block (C2362; the brace scope alone moved VC7.1's frame by 4 bytes, hence `#if`); **(4)** LobbyRemote.cpp / LobbyLan.cpp's inline `CMPStream::ReadInt` (FITTED: VC7.1 kept an out-of-line COMDAT that five other TUs call, VS2022 inlined all its calls and emitted none: LNK2019): `MP_READINT_INLINE` (MPStream.h) = `inline __declspec(noinline)` under VS2022; **(5)** GSTrace.cpp / GameServer.cpp: UCRT's `vsprintf`, `printf`, `_cprintf`, `fprintf` are header inlines, not exports: `<stdio.h>` / `<conio.h>` under VS2022 instead of the FITTED declarations (GameServer.cpp's first lines packed so its `__LINE__`s stay); **(6)** Sound `ENG_NO_IMPLICIT_MOVE` for `SoundInfo`, `SSourceData`, `SoundDataLib` (SSource.h) and `SoundMgr` (SoundMgr.h): 6 `$$Q` exports had moved 72 ordinals. VC7.1 after the changes: every object of the four changed images recompiled as build_dll.py does (the same cl TMP length) equals the reference's (COFF, `.debug` sections left out); SH3Sim and EnvSim untouched. Tests: CommunityPatches and Stability suites got `--vs2022` (they test the exe-side CP / Stability code; no suite compiles these six images): 10/10 and 7/7 pass with VC7.1 and VS2022 (`test_stab_file.cpp`: under VS2022 the write error comes from a write to a read-only stream instead of `f->_flag |= _IOERR`); `pytest re/tests` 259 passed, 216 skipped. Compile fixes (4.1): SH3Sound for-scope ×2, Multiplayer `vector::_Tidy` ×2 + 1 `goto`, Intro `_WIN32_WINNT` 0x0601, the `this->` in TRuntime.h (shared). Link, CRT and per-plugin checks dominate | WP4 | L (the compile part: under a day) | 5a ∥ 5b, ∥ WP6 |
| **WP6** | sh3.exe: ~180 TUs, ATL, `/LARGEADDRESSAWARE`. Replace the link devices (`/FORCE:MULTIPLE` → one definition of CrewAI's four helpers; the 3 aliases → one name each); link against our import libs instead of implibdata; the compile fixes of 4.1 (`_flag`, for-scope ×3 in MapTools, PageNetSync opt-in defines ×3, MisNet.h `this->`, `goto` ×2, `atlrx.h`); StabFmt `ll/z/j/t/%F/%a`; the SeaFFT alignment `static_assert`. The CRT audits: printf-into-data, `atof` / `sscanf` tokens, STL / `time_t` in saved structs **Done 2026-11-29** (5.5): builds with VS2022 (icon, LAA); exports and imported DLLs equal to the VC7.1 build (compare_image: 28 ATL / inlining differences, all explained); compile fixes as listed plus 3 more `this->` (ListModelCtl_ext.h, SaveMsgs.cpp, PageNetSession.cpp); `/FORCE:MULTIPLE` → CrewAI's copies VC7.1-only; the 3 aliases → `CTDC::Destroy`, `MenuFontMetrics::GetTextWidth` definitions and a `g_CrewData` view macro; **VS2022 reordered gameinfo.cpp's globals under CCrewData** → grouped sections (offsets now equal); `/Zc:inline-` for sh3 (4 inline-in-one-TU functions); `atlrx.h` → ComAccountRules.h (147,635 samples equal to ATL 7.1; ATL crashes on bytes ≥ 0x80); StabFmt UCRT model (200,000 random formats, 0 failures on either CRT); SeaFFT `static_assert`s; CRT: `atof` equal on every decimal data token, differences only hex / inf / nan / sscanf exact ties / dangling exponent (6,622 of 673,639 fields, none on a field the game reads as a float); float text: Crt71Fmt.h = MSVCR71 on 1.27 M values, used for the saved map tools, **needed in FileManager IniFile.cpp (+ SimData Platforms.cpp:261)**; no `time_t` / STL in saved structs; the VC7.1 build PASS with all 183 sh3.exe objects equal | WP4 (import libs) | L | WP5 |
| **WP7** | First run in a copy of the game folder (the user runs it): starts, menus, a mission, save / load. Fix what breaks | WP5, WP6 | M | – |
| **WP8** | **Done 2026-11-29** (wrapped up by the user): suites 41/41 on both toolchains (`src/tests/run_all.py`); the differential harness 144 PASS / 1 known difference without a game site (6.3); the save-load finding and the clean break (6.4); the new-mission state-dump comparison explained down to a particle timer (6.5); the debug switches StateDump, MessageLog (+ SimDataIDs.log), RandomLog in both branches. The remaining differential targets (6.3b, the same day): TDC / CrewAI aiming, the SH3Sim motion steps, sensor detection, the weather cycle and the mission-engine fast-forward: 276 tables, 275 PASS (130 listed exceptions, 14 with explained flips), 1 known difference without a game site, 0 FAIL; the fast-forward offsets traced to `float rad = m_fHeading * 0.017453292f` in the straight-on branch (MissionEngine.cpp:222 / :314). **Left open, not blocking:** PLAYTEST.md in full; the smaller uncovered parts listed in 6.3b; a `.sav` message decoder (3b's save work). Originally: The proof (section 6): native suites on both toolchains; the differential-function harness; the state-dump switch in both branches (v2.0's in its own commit on `SH3-Premodernization`, behind a switch, off by default); the save, `.rep` and ini comparisons; the report | WP2 (harness), WP7 (game runs) | L | WP5–WP7 (harness and tests can start early) |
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
| D3DX: `d3dx9_43.dll` (decision 2) is not the code v2.0 linked (the 2002 static library), and players need the DirectX End-User Runtime | certain (a choice) / low | texture filtering, shader assembly, surface loading or matrix results differ in the last bits; the game does not start without `d3dx9_43.dll` | WP1's four-function comparison with the 2003 library; the runtime named in the install notes. (The old risk, "the 2003 static d3dx9.lib does not link", is gone with decision 2: Kernel.dll links against the June 2010 import library in WP2) |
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
   load). (c) Depend on `d3dx9_43.dll` (needs the DirectX end-user runtime). *The original recommendation was (a),
   with (b) prepared for 3c, and not (c).* **Answered: (c), decision 2** (the June 2010 SDK's headers and
   `d3dx9.lib`, extracted by `vs\setup\dxsdk_jun10.py`). Kernel.dll links against it in the WP2 skeleton and
   imports `d3dx9_43.dll`; the four-function comparison with the 2003 library is WP1's.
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
