# Intro.dll: rebuild from source

`Intro.dll` (73,728 bytes, one export, `E:\SH3\vanilla\steam\Intro.dll`, identical to the GWX copy) plays the two
startup movies of the game (sh3.exe Main.cpp: `data\Movies\Intro\Logo.wmv`, then `Intro.wmv`) into the game window
before the 3D engine starts. Reconstructed from scratch in stage 1 phase B wave 2 (package P13,
docs/dll-rebuild/P13.md): **27 / 27 functions MATCH**, `build_dll.py intro` builds it from source alone and
`check_dll.py` passes (export, the 95 imports, sections).

* **Source:** `src/silenthunter_root/silenthunter3/src/Intro/` (TU map: `TU_MAP.md` there)
  * `Intro.cpp`: DllMain, the export PlayIntro;
  * `Windowless.cpp` + `windowless.h` + `vmrutil.h`: the player;
  * `Windowless_pch.h` / `Windowless_pch.cpp`: the precompiled header (system headers) and its object;
  * `Intro.h`: the public header (unchanged; sh3.exe's SH3/input.h includes it);
  * `build.json`: `/O2 /MT /W3 /GS /EHsc`, `_MBCS`, `_WIN32_WINNT=0x400`, both TUs `/Yu`.
* **Function check:** `python re/tools/sh3match.py <...>/Intro/{Intro,Windowless_pch,Windowless}.cpp`: 2 + 5 + 20 MATCH.
* **Functional build:** `python re/tools/build_dll.py intro OUT` (recipe `intro` in dll_recipes.py): Intro.obj,
  Windowless_pch.obj (/Yc), Windowless.obj (/Yu); strmiids.lib (DirectX SDK), atls.lib (VS.NET 2003 ATL 7.1),
  libcmt.lib, kernel32, User32, Gdi32, Ole32, oldnames. check_dll PASS; reference data `re/tools/data/dll_check/intro.json`.
* **Byte-level relink:** `python re/tools/relink.py re/layouts/intro.py --out <abs dir>`: same objects and libraries,
  POST writes the timestamp; 45,762 differing bytes (positional, see *Residue*).

## Where it comes from

The PDB path in the image is `d:\temp\dxsdk\Samples\C++\DirectShow\Players\Intro\Release\Intro.pdb`: Ubisoft copied a
DirectX 9 SDK DirectShow sample into a project "Intro". The code is the **VMR9\Windowless** sample
(`windowless.cpp` with `..\inc\vmrutil.h`; the copy in `E:\tools\dxsdk_2003\Samples\C++\DirectShow\VMR9`): its
strings ("FilterGraph %08x pid %08x", "Failed to add the source filter to the graph! ...", L"SOURCE",
L"Audio Renderer", L"Video Mixing Renderer 9", "Failed to register filter graph with ROT! ..."), its globals in the
sample's order (ghApp, ghMenu, ghInst, g_szFileName, g_bAudioOnly, g_lVolume, g_dwGraphRegister, g_psCurrent,
g_PlaybackRate, g_rcDest, pGB .. pWC) and its functions, most of them byte for byte. What Ubisoft changed:

| sample | Intro.dll |
|---|---|
| WinMain, own window class and menu, dialog, title bar | none: `PlayIntroMovie(file, hInstance, hWnd)` subclasses the game window (SetWindowLong GWL_WNDPROC), CoInitializeEx, VerifyVMR9, PlayMovieInWindow, restores the window procedure, CoUninitialize |
| message boxes (VerifyVMR9, RenderFileToVMR9, Msg) | removed; Msg and the source-filter error still format their text into a local buffer that nobody reads |
| Windows Media files refused | rendered with `IGraphBuilder::RenderFile` (the game's movies are .wmv) |
| InitVideoWindow resized the window to the video | the GetSystemMetrics calls stay, SetWindowPos / EnablePlaybackMenu are gone: the video fills the client area |
| HandleGraphEvent rewound at EC_COMPLETE | CloseClip (ends the movie) |
| message loop in WinMain | PlayMovieInWindow's own loop: `Sleep(100)` + PeekMessage / Dispatch for the game window until CloseClip clears g_bPlaying |
| WndMainProc: menus, keys, sizes | WM_PAINT, WM_ERASEBKGND (paints black), WM_DISPLAYCHANGE, WM_MOVE/SIZE, ESC / SPACE (toupper) and the left button end the movie, WM_GRAPHNOTIFY, WM_CLOSE returns 0 (the window cannot be closed while a movie plays), everything else DefWindowProc (not the game's procedure) |
| OnPaint without video: COLOR_BTNFACE | paints the client area black (GetClientRect, CreateSolidBrush(0), GetDC, FillRect, ReleaseDC, DeleteObject; the same block in WM_ERASEBKGND) |

`PlayIntro(movie, movie2, hInstance, hWnd)`: ShowCursor(FALSE), the two movies, ShowCursor(TRUE), returns 0.

## What had to be reproduced (evidence)

| feature | how |
|---|---|
| `_MBCS` | IsWindowsMediaFile calls `_mbsnbcpy`, `_mbslwr`, `_mbsstr` (the sample's project has the MBCS character set). sh3match matched the SBCS compile too (it binds unknown CRT externals by the original's targets), the linked-image comparison showed the difference. |
| a precompiled header, both TUs /Yu, its object linked between them | atlconv.h's three code-page helpers and atlcore.h's CComCriticalSection ctor / Init sit between PlayIntro and the player (0x10001050-0x100011e5) and `g_pfnGetThreadACP` is at 0x1000f040, in front of the player's .data: the first definitions of these COMDATs come from an object of their own linked there. A /Yc object emits them (and its `_AtlWinModule` with an associative initializer that /OPT:REF drops: the original has no such initializer); a /Yu object does not. In Windowless.obj, under /Yu, AtlW2AHelper and the CComPtr destructors are released behind the in-place functions as in the original (cl-emission-order.md: the PCH release point). The sample builds with an automatic PCH (/YX); here an explicit /Yc / /Yu pair. |
| WM_ERASEBKGND / OnPaint's black fill written out twice | the two copies are inlined code (no function exists); an `inline` helper is not inlined by cl here |
| the loop's `g_bPlaying2 = TRUE` inside the loop | the original stores both flags as immediates, the second one at the loop head |
| `.data` order | g_PlaybackRate first in Windowless.obj's .data (0x1000f048), then the two flags |
| PlayIntroMovie's end | `re/tools/data/extra_starts/intro.json`: atls.lib's code follows it unpadded at 0x10002499 |

## Checks

* sh3match: 27 / 27 MATCH (Intro.cpp 2, Windowless_pch.cpp 5, Windowless.cpp 20).
* The linked image against the original, instruction by instruction (P13 scratch tool, `docs/dll-rebuild/P13.md`):
  0x10001000-0x10002498 and the .text$x funclets / EH handler stubs: same instructions; every operand that differs
  is an import of the same name, or a target whose code (6 instructions) or data (16 bytes, relocations masked)
  is the original's. AtlW2AHelper / OnPaint compared at their swapped addresses (bytes identical).
* check_dll PASS (export by name and ordinal, 95 / 95 imports, sections).
* Load test of our build in a test program of our own: PlayIntro(NULL, NULL) = 0; two missing files = 0 with the
  window procedure restored; GWX's Logo.wmv plays into a window of the test program and returns at its end (18.4 s),
  window procedure restored, FreeLibrary succeeds.

## Residue of the byte-level relink (functionally irrelevant)

* libcmt members in another order from 0x10002a71 (original: `_mbslwr`, `_vsnprintf`, then fpinit / crt0dat / mlock in
  front of `__chkstk`; ours: `_vsnprintf`, `_mbslwr`, `__chkstk`, ..., fpinit after `wcsncpy`): the link pulls members
  in the order of the objects' undefined symbols, which differs; every later CRT function, .rdata, .data and .reloc
  shift. Not searched further.
* AtlW2AHelper and OnPaint swapped (0x100015b0 / 0x100015f0). Without `_MBCS` the order is the original's: tchar.h's
  MBCS inline wrappers (39 bodies in front of atlconv.h) move the PCH release point behind OnPaint. Two of the
  sample's removed functions (PauseClip, StopClip) put back as dead code did not move it; not pursued (would be a
  FITTED volume pin).
* The dword 1 at 0x1000f044 (never referenced) is not reproduced: no placement in Intro.obj / the PCH object /
  Windowless.obj gives its position in front of the 8-aligned .data of Windowless.obj.
* TimeDateStamp (POST) and Rich header as link writes them.
* "comdlg32.dll" stands in the original's hint/name area without an import descriptor (a pulled and discarded
  import, probably the sample's GetClipFileName); our link has no such string.

## Original behaviour worth knowing (reproduced, not fixed)

* PlayIntro ignores both results and returns 0; PlayIntroMovie returns 0 also when the VMR9 is missing (no movie).
* The source-filter error text is formatted with `wsprintf` into a 388-byte buffer `szMsg[MAX_PATH + 128]`: a file
  name longer than about 320 characters overruns it (wsprintf writes up to 1024). Only reached for non-WM files whose
  source filter fails; the game passes .wmv files, which take the RenderFile path.
* WM_CLOSE returns 0 and every unhandled message goes to DefWindowProc, not to the game's own window procedure, while
  a movie plays.
* g_bPlaying2 is set and cleared but never read; ghMenu, ghInst, g_lVolume are never used.

## x86_64 notes (recorded only)

* `SetWindowLong(GWL_WNDPROC, (LONG)WndMainProc)` and `g_lOldWndProc` as a LONG: a pointer in a 32-bit field
  (SetWindowLongPtr / GWLP_WNDPROC / LONG_PTR on x64).
* HandleGraphEvent passes `LONG evParam1/evParam2` as `(LONG_PTR *)` to GetEvent (on x64 an 8-byte write into 4-byte
  locals) and FreeEventParams gets the truncated values (the sample's code).
* AddGraphToRot prints the graph pointer with `%08x` (cosmetic truncation).
