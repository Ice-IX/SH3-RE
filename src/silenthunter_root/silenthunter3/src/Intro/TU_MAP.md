# Intro.dll: translation-unit map

Image: `E:\SH3\vanilla\steam\Intro.dll` (Steam original, == the GWX copy; 73,728 bytes, base 0x10000000,
TimeDateStamp 0x41f8e704, `.text` 0x10001000-0x1000b73a, one export `?PlayIntro@@YAJPAD0PAUHINSTANCE__@@PAUHWND__@@@Z`).
sh3match image key `intro`; annotations `// FUNCTION: INTRO 0x1000xxxx`. No Ghidra export (re/analysis/Intro has the
export list only); the one function start sh3match cannot infer is in `re/archive/tools/data/extra_starts/intro.json`.
Imported by sh3.exe only (Main.cpp: logo movie, then intro movie). Docs: `re/archive/docs/intro.md`.

## Build (build.json)
* cl 13.10.3077 `/O2 /MT /W3 /GS /EHsc`, `WIN32 NDEBUG _WINDOWS _USRDLL INTRO_EXPORTS _MBCS _WIN32_WINNT=0x400`.
* `/MT`: static CRT (libcmt.lib), the DLL imports only KERNEL32 / USER32 / GDI32 / ole32.
* `/GS`: the security cookie checks; `/EHsc`: the CComPtr unwind states (RenderFileToVMR9, InitializeWindowlessVMR,
  PlayMovieInWindow).
* `_MBCS` (the sample's "Multi-Byte" character set): `_tcsncpy` / `_tcslwr` / `_tcsstr` are `_mbsnbcpy` / `_mbslwr` /
  `_mbsstr` (0x1000292c / 0x10002a71 / 0x100029bf in the original).
* `_WIN32_WINNT=0x400` (the sample's): CoInitializeEx.
* includes: DirectX 9.0 SDK headers (`E:\tools\dxsdk_2003\Include`), ATL 7.1 (`vs2003\atlmfc\include`), IE SDK.
* PCH: both TUs `/Yu` with `Windowless_pch.h`, created by `Windowless_pch.cpp` (`/Yc`).

## Objects (link order)

| object | range | functions | notes |
|---|---|---|---|
| Intro.obj (Intro.cpp) | 0x10001000-0x10001049 | DllMain, PlayIntro | Ubisoft's own file (name not attested) |
| Windowless_pch.obj (Windowless_pch.cpp) | 0x10001050-0x100011e5 | ATL `_AtlGetThreadACPFake/Real/Thunk`, `CComCriticalSection` ctor / Init | the PCH object; first definition of these COMDATs; `g_pfnGetThreadACP` 0x1000f040 |
| Windowless.obj (Windowless.cpp + vmrutil.h) | 0x100011f0-0x10002498 | the player (20 functions, incl. AtlW2AHelper and the folded `~CComPtr`) | the DX9 SDK sample VMR9\Windowless, cut down |
| atls.lib(atlbase.obj) | 0x10002499-0x10002590 | CAtlBaseModule ctor / dtor, its initializer (0x1000b710) | library |
| libcmt.lib, strmiids.lib | rest | CRT; the DirectShow GUIDs (.rdata 0x1000c360-0x1000c42f) | library |

## Functions (27, all MATCH)

| address | function | TU |
|---|---|---|
| 0x10001000 | DllMain | Intro.cpp |
| 0x10001010 | PlayIntro | Intro.cpp |
| 0x10001050 / 0x100010d0 / 0x100010e0 | ATL::_AtlGetThreadACPFake / Real / Thunk | Windowless_pch.cpp |
| 0x10001150 / 0x10001170 | ATL::CComCriticalSection::CComCriticalSection / Init | Windowless_pch.cpp |
| 0x100011f0 | VerifyVMR9 | Windowless.cpp (vmrutil.h) |
| 0x10001230 | GetUnconnectedPin | Windowless.cpp (vmrutil.h) |
| 0x10001310 | InitVideoWindow | Windowless.cpp |
| 0x100013a0 | MoveVideoWindow | Windowless.cpp |
| 0x100013d0 | CheckVisibility | Windowless.cpp |
| 0x10001450 | AddGraphToRot | Windowless.cpp |
| 0x10001510 | Msg | Windowless.cpp |
| 0x10001560 | GetFrameStepInterface | Windowless.cpp |
| 0x100015b0 | AtlW2AHelper | Windowless.cpp (atlconv.h) |
| 0x100015f0 | OnPaint | Windowless.cpp |
| 0x10001690 | IsWindowsMediaFile | Windowless.cpp (vmrutil.h) |
| 0x10001780 | CloseInterfaces (RemoveGraphFromRot inlined) | Windowless.cpp |
| 0x10001880 | ATL::CComPtr<T>::~CComPtr (ICF: one body for every T) | Windowless.cpp |
| 0x10001890 | RenderFileToVMR9 | Windowless.cpp (vmrutil.h) |
| 0x10001c50 | CloseClip | Windowless.cpp |
| 0x10001cc0 | HandleGraphEvent | Windowless.cpp |
| 0x10001d50 | WndMainProc | Windowless.cpp |
| 0x10001eb0 | InitializeWindowlessVMR | Windowless.cpp |
| 0x10002040 | PlayMovieInWindow | Windowless.cpp |
| 0x100023d0 | PlayIntroMovie (name not attested) | Windowless.cpp |

Compiler-emitted, not annotated, compared in the linked image (re/archive/docs/intro.md "Checks"): the EH unwind funclets and
`__ehhandler$` stubs of the three CComPtr functions (.text$x, original 0x1000b6a0-0x1000b701) and their FuncInfo /
unwind maps (.rdata).

## Data (Windowless.obj)
`.data`: g_PlaybackRate (1.0) 0x1000f048, g_bPlaying 0x1000f050, g_bPlaying2 0x1000f054 (both 1). `.bss`:
g_lOldWndProc 0x1000ff30, ghApp 0x1000ff34, ghMenu, ghInst (unused), g_szFileName 0x1000ff40, g_bAudioOnly 0x10010044,
g_lVolume, g_dwGraphRegister 0x1001004c, g_psCurrent 0x10010050, g_rcDest 0x10010054, pGB .. pWC 0x10010064-0x10010080.
Not reproduced: the never-referenced dword 1 at 0x1000f044 (no function reads or writes it).
