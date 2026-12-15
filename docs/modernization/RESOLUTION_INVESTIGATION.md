# Resolution, antialiasing and UI scaling: how it works today

Investigation of 2026-11-20 (branch SH3-Premodernization; analysis only, no source changed). It records
how Silent Hunter III 1.4b chooses its screen resolution, how the UI is laid out, what the community
d3d9.dll wrapper shipped with GWX does, and which binary owns each piece. The design options are in
[RESOLUTION_DESIGN.md](RESOLUTION_DESIGN.md).

Addresses are sh3.exe (`SH3 0x...`) or Kernel.dll (`KERNEL 0x1...`) virtual addresses, as in the
`// FUNCTION:` annotations of the reconstructed source. Source paths are relative to
`src/silenthunter_root/silenthunter3/src/`.

## Summary

* **sh3.exe always asks for 1024 x 768.** `WinMain` (`SH3/Main.cpp`, `SH3 0x401e90`) hard-codes it.
  The only other sizes come from the sequence-capture command line `/320`, `/640`, `/768`, `/800`.
  The `[VIDEO] Resolution` key in main.cfg is **never read**: no code in sh3.exe or any DLL looks it up.
  The video options page offers no resolution.
* **Kernel.dll creates the device** with the size it is given (`Init3DEngine`, `KERNEL 0x10010c40`).
  After that, Kernel reads the size only from its own global `PresentParams` (back-buffer width and
  height). Viewports, the 2D pixel mapping, `GetViewport`, Present and Reset all follow that struct.
* **The GWX wrapper ("SH3 enhancer", 2010)** rewrites the back-buffer size in the caller's present
  parameters at `CreateDevice`. Kernel's `PresentParams` therefore holds the new size, and the whole
  engine follows it. The wrapper does not change the game's 1024 x 768 numbers. It does not add
  antialiasing. It does not scale the UI, except for one projection fix aimed at the loading screens.
* **The UI is laid out in back-buffer pixels**, not in a virtual space. Its origin is bottom-left with
  y up. The stock `menu_1024_768.ini` is laid out for a 1024 x 768 back buffer. GWX's file has the same
  name but is laid out for 1920 x 1080. The file name comes from sh3.exe's own width and height,
  which stay at 1024 x 768. About twenty places in sh3.exe still hard-code 1024 / 768.
* **3D views** take their viewport as fractions of the screen. Their projection keeps the horizontal
  field of view fixed, so a wider screen loses vertical view ("vert-").
* **Antialiasing exists in Kernel but is never used.** `SetAntiAliasing` (`KERNEL 0x10010b30`) is
  exported, and nothing calls it. If it were called, Kernel's Present call would break (rectangles
  with a DISCARD swap chain), and so would the screenshot read-back (a back buffer that cannot be
  locked). *(2026-11-21: MSAA is now implemented in our own Kernel.dll in another way: a multisampled
  render target resolved into the unchanged back buffer. See RESOLUTION_DESIGN.md "Antialiasing" and
  section 4 below.)*

## 1. The GWX d3d9.dll wrapper

Analysed statically on a copy (`d3d9.dll`, 195,072 bytes, SHA-256 `fad6e7c0...6bf`, PE timestamp
2010-05-09). It was disassembled with capstone and Ghidra (REA). It was never loaded or run.

**Identity.** Its log and strings call it the "SH3 enhancer" DLL. It writes `sh3enhancer.log` next
to itself and reads `.\d3d9.ini` from the current directory. sh3.exe sets the current directory to
the game folder. The DLL has no author or version string. It embeds one PNG resource (200 x 250, an
"sd" logo), and its unreferenced strings mention an `SD_Shaders` folder. It was built with a static
MSVC 8/9 CRT.

**Exports and loading.** It has one export, `Direct3DCreate9`. It loads the system `d3d9.dll` from
`GetSystemDirectory` and forwards to that copy. The real `IDirect3D9` is wrapped in a 17-slot
proxy, and each created device is wrapped in a 119-slot `IDirect3DDevice9` proxy.

**ini keys** (`Main::ReadConfig`): `[GLOBAL] DebugLog, Screenshot`, `[ENGINE] DisplayWidth`
(default 1024), `DisplayHeight` (default 768), `Refreshrate` (default 0), `[INPUT] KeyMenu,
KeyEffect, KeyScreenshot`, `[EFFECT] ShaderPath, SkyShader, CloudShader, WaterShader`,
`[LOADSCREENS] tx, ty, sx, sy, maxscale`. The INPUT and EFFECT values are read and logged but not
used anywhere in the code. GWX's ini sets 1920 x 1080, refresh off, the loading-screen factors,
`maxscale=true` and `Ocean=false`. The DLL does not read `Ocean`.

**What it changes** (all other slots forward unchanged):

| Interface method | Behaviour |
|---|---|
| `IDirect3D9::CreateDevice` | Overwrites `BackBufferWidth/Height` in the **caller's** present-parameter struct with `DisplayWidth/Height`. If `Refreshrate > 0`, it also sets `FullScreen_RefreshRateInHz`. It does not touch `MultiSampleType`, `Windowed`, `SwapEffect` or `Flags`. It then wraps the device. |
| `Reset` | Forwards the caller's struct unchanged. No override is needed for Kernel, because Kernel resets with the same global struct that CreateDevice already modified. |
| `BeginScene` | Clears the render target to black, then calls the real BeginScene. This hides stale pixels outside the viewports. |
| `SetTransform(D3DTS_PROJECTION)` | Remembers the first projection matrix set while no texture is bound to stage 0. When that same matrix is set again, the wrapper rescales `_11` and `_22` and sets the offsets `_41` and `_42`. With `maxscale`, the scales are `DisplayWidth / 1024` and `DisplayHeight / 768` (constants 1/1024 and 1/768). Otherwise they come from `sx` and `sy`; the offsets come from `tx` and `ty`. This is the "LOADSCREENS" fix: it stretches the hard-coded 1024 x 768 loading and background pages. |
| `SetTexture`, `CreateTexture`, `CreateVertexBuffer`, `SetFVF`, `SetStreamSource`, `SetRenderTarget` | Bookkeeping: wrapped textures, the stage-0 texture, the current render target. A texture's level 0 is locked read-only once on first bind, which looks like a leftover of a texture-dump feature. Nothing here relates to resolution. |
| `SetViewport`, `Clear`, `Present`, `DrawPrimitive`, `EnumAdapterModes`, `GetAdapterDisplayMode`, `CheckDeviceMultiSampleType` | Plain forwarders. There is **no viewport, mouse or UI scaling**, and the mode list is not changed. |

**Other side effects.** It installs a global `WH_KEYBOARD` hook (thread id 0), with the hook handle
in a shared PE section. The hook only records key states in a table. Because the hook is global,
the DLL is loaded into other processes too; that explains the "dll disabled" lines in the log.

**From the GWX install's log.** Each start logs two Direct3D creates. The SDK-32 one is the intro
movie player: it runs windowed with DISCARD, and its back buffer is also forced to 1920 x 1080.
The SDK-31 one is Kernel: `Windowed = 0`, `SwapEffect = 3` (COPY), format 21 (A8R8G8B8; the
format-22 devices in the log are all windowed and not the game's), `MultiSampleType = 0`, back buffer 1920 x 1080.

**Why it works.** Kernel keeps the size only in `PresentParams`. Once the wrapper has written into
that struct, every later Kernel use sees 1920 x 1080: viewports, 2D mapping, `GetViewport`, Present
rectangles and Reset. In fullscreen, Direct3D switches the display mode to the back-buffer size. The
window that sh3.exe made for 1024 x 768 sits at the origin, so the mouse client coordinates still
cover the screen.

## 2. How SH3 chooses its resolution today

**main.cfg location.** FileManager's `SetUserPath` (`FileManager/UserPath.cpp`, `FILEMANAGER
0x10007950`) calls `SHGetFolderPathA(CSIDL_PERSONAL | CSIDL_FLAG_CREATE)` through `shfolder.dll`.
That is "My Documents", which can be redirected, for example to OneDrive. The user folder is
`<Documents>\SH3`. GWX's patched FileManager.dll changes the string to `KC` (TU_MAP.md: 17 patched
bytes). So the file is:

* stock and Steam: `%USERPROFILE%\Documents\SH3\data\cfg\main.cfg`
* GWX / KC install: `%USERPROFILE%\Documents\KC\data\cfg\main.cfg`

`WinMain` copies the game's `data\cfg\main.cfg` there only if no user copy exists
(`CopyFileA(..., TRUE)`), then loads it into `g_MainCfg`. The Steam install has no
`data\Cfg\main.cfg`; it has a copy under `<install>\SH3\data\cfg\main.cfg`.

**[VIDEO] keys that exist** (the user's KC file, GWX's default and Steam's agree):
`Resolution=1024 x 800` (never read), `DynamicShadows` (read in `game/scene.cpp` and
`game/gameinfo.cpp`), `FullScreen` (`WinMain`: `g_bFS`; the options page), `Synchronized` (`WinMain`
calls `SetSwapInterval(1)`), `ParticleDensity`, `TextureResolutionHigh`.

**Code path** (`SH3/Main.cpp`, `WinMain` `SH3 0x401e90`):

1. `width` defaults to 0. `/<n>` on the command line sets it and starts a sequence capture.
   `switch (width)` maps 320, 640, 768 and 800 to 4:3 heights; anything else gives **1024 x 768**.
2. `g_bFS = [VIDEO] FullScreen`.
3. `CWindow::Create(width, height, 32, g_bFS)` (`SH3/Window.cpp`, `SH3 0x402650`). Fullscreen:
   `ChangeDisplaySettings` to width x height, then a `WS_POPUP` window at 0,0. Windowed: a captioned
   window centred on the desktop, clamped to the desktop size, with the title
   "... - W x H".
4. `PlayIntro` (Intro.dll; its own Direct3D device for the movies).
5. `Init3DEngine(width, height, 32, g_bFS, hwnd, true, 0x100)`. If `Synchronized`, then
   `SetSwapInterval(1)`, which resets the device.
6. `new CGame(width, height, hwnd)` (`SH3/Game.cpp`, `SH3 0x408d50`) stores `m_width/m_height`.
   It uses them for the menu ini name (below) and in `PageEventCamera` (fractions; see 3).

**Options page.** `SH3/Pages/PageVideosettings.cpp` offers the event camera, full screen, vertical
sync, high-resolution textures and particle density. There is no resolution list. A change of these
asks for a restart.

**Device creation (Kernel.dll, `Kernel/OTLENG_dx.CPP`).**

* `Init3DEngine` `KERNEL 0x10010c40` fills `PresentParams`:
  * back buffer: `BackBufferWidth/Height = width/height`, `BackBufferCount = 1`, format from a
    32-bit list beginning with A8R8G8B8 and X8R8G8B8, checked with `CheckDeviceType`;
  * swap and presentation: `EnableAutoDepthStencil`, `PresentationInterval = IMMEDIATE`,
    `SwapEffect = AntiAlias ? DISCARD : COPY`, `Flags = LOCKABLE_BACKBUFFER` unless AntiAlias,
    `Windowed = !fullscreen`;
  * multisampling: `MultiSampleType = AntiAlias`, `MultiSampleQuality` 0;
  * depth: `FindDepthFormat` `0x10010bc0`;
  * device: `CreateDevice` (HAL; hardware, mixed or software vertex processing). The caps are
    read into the engine's globals.
* `GetViewport(w, h)` `0x10011330` returns `PresentParams.BackBufferWidth/Height`. sh3.exe calls
  it in input.cpp, menucontrols.cpp (`MenuLabel::Place`), scene.cpp, NavMap.cpp and Main.cpp
  (screenshots). CameraBehavior, EnvSim and SH3Collisions call it too.
* `ResetDevice` `0x10011350` resets with `&PresentParams`. `SetSwapInterval` `0x10011520` sets the
  interval and resets.
* `PresentFrame` `0x100115c0` (BufferSwap's tail) always calls
  `Present(&SwapSrcRect, &SwapDstRect, 0, 0)`. The source rectangle is the whole back buffer.
  `SwapTarget` 0 makes the destination equal the source; 1 uses the window's client rectangle
  (`SetSwapTarget`/`SetSwapSource` are exported and unused by sh3.exe).
* `sCamera::SetRenderTarget` `0x100156d0` swaps `PresentParams.BackBufferWidth/Height` to the
  texture size while it renders to a texture. `ReleaseRenderTarget` `0x10015880` restores them. So
  `PresentParams` is the engine's "current target size".

**How much of Kernel is rebuildable** (re/archive/docs/kernel.md, docs/PROJECT_STATUS.md): 754/1,009
functions MATCH. The game code was compiled with `/GL` and linked with `/LTCG`. A hybrid relink
reproduces the image (410 bytes off). There is no runnable from-source Kernel.dll. In
OTLENG_dx.CPP, `Init3DEngine` is "written, far" (50%); `PresentFrame`, `ResetDevice`, `DrawPrimitive`
and `SetActive` are written but differ; `SetViewport`/`GetViewport` and `BufferSwap` MATCH.
`SetAntiAliasing` is written; its disassembly confirms the reconstruction (see 4).

## 3. How the UI is laid out

**Coordinate space: back-buffer pixels.** The documents say "a 1024 x 768 space"; that holds only
because the stock back buffer is 1024 x 768. Kernel turns pixels into view space with the active
camera's per-pixel factors. `sCamera::SetParameters` (`KERNEL 0x1000f7d0`, `Kernel/Object.cpp`)
computes `+0x100 = 1 / viewport width` and `+0x104 = 1 / viewport height`, in pixels from
`PresentParams` and the viewport fractions. It also stores the centre offsets `+0xd8` and `+0xdc`
and the frustum scales `+0xe4` (horizontal) and `+0xe8` (vertical, from the aspect ratio). Every 2D
primitive uses these fields:

* `sCamera::DrawBitmap` `0x100146b0` (bitmaps, and through them the font glyphs);
* `sCamera::DrawPrimitive(.., screen = true)` `0x10014b90`;
* `MoveTo2D` / `LineTo2D` (OTLENG_dx and Object.cpp);
* `ViewportTo3D`, and `sCamera::Pick` (mouse to ray).

The menus draw with the simulation camera: `CGame::RenderMenus` `SH3 0x402960` makes
`m_sim->m_camera` active and calls `MenuItem::Draw`, then `g_MenuInput.DrawCursor`. That camera's
viewport is the full screen, so menu coordinates are screen pixels, with y up from the bottom.

**Menu ini choice.** `CGame::LoadMenus` (`SH3 0x4047b0`) opens `data/menu/menu_%d_%d.ini` with
`CGame::m_width/m_height`. These stay 1024 x 768, so the file is always `menu_1024_768.ini`. It is
used only if `[Menu Editor] Saved=Yes`; otherwise every page builds its default layout in code.
GWX's `data\Menu\menu_1024_768.ini` (59,521 lines) is laid out for 1920 x 1080: its page rectangles
are `Pos=0,1080,1920,1080`. Its font list includes high-resolution fonts (for example `HI01`,
`LatMonHI2`). Its `data\Menu\cfg\Maps.cfg` gives the map views `Resolution=1920,950`, documented
there as pixels. The stock file (Steam) uses `Pos=0,768,1024,768`. So GWX's 1080p UI works only
because the wrapper makes the back buffer 1920 x 1080 while sh3.exe still believes it is 1024 x 768.

**Pixel constants in sh3.exe** (each is a layout bug at any other size):

* `menubase/menubase.cpp` `MenuItem::SetFocus` `SH3 0x4cb730`: when the focus moves, it puts the
  mouse at `0x300 - y` (768).
* `Menu/PageLoading.cpp` (`SH3 0x492e10..`): the loading background and map at `0,768,1024,768`,
  and the end-zone marker at `768 - y`. These are the screens the wrapper's projection fix targets.
* `SH3/Pages/PageBackground.cpp`: the mask at `0,768,1024,768`.
* The animated title (`SHOW_GAME_TITLE` in `SH3/Pages/PagesE_ext.h`, and PageFore, PageMain,
  PageSelMission, PageSetPlayerName, PageSettings, PageSettingsMenu, PageCareerNew): moves to
  `1024 - w`.
* PageCareer and PageCareerMain backgrounds; PageBarracks (two full-screen rectangles);
  PageNavigationMap (a 1024-wide strip); PageNetLobby; Menu/Menu.cpp; NavMap.cpp.
* `SH3/Pages/PageEventCamera.cpp` (`SH3 0x44d630`): turns the event camera's menu-item rectangle
  into screen fractions by dividing by `g_pGame->m_width/m_height` (1024 / 768). With GWX's 1080p
  layout and the wrapper, this is the wrong divisor.

In total there are about 30 literal sites in 18 files (count of `1024.0f`, `768.0f`, `0x300`
excluding texture-coordinate math).

**Size-aware code** (already correct at any size): `MenuLabel::Place` `SH3 0x4d4400` (tool tips
clamp to `GetViewport`), the map views (`CMapView` `SH3 0x4a81b0` uses `GetViewport` and Maps.cfg
pixels), scene.cpp's post-effect render target aspect, and the screenshot (`SaveScreenshot`
`SH3 0x4016f0`).

**Mouse.** `CGameInput::Update` (`SH3/input.cpp`, `SH3 0x4013d0`) sets
`mouseX = client x` and `mouseY = GetViewport height - client y`. This is back-buffer pixels if the
client area equals the back buffer, which is true in fullscreen and in an unscaled window. There is
no scaling. A window smaller than the back buffer would misplace the mouse.

**Fonts.** The bitmap fonts are TGA files listed under `[Fonts]` in the menu ini (FPHunt26,
FPCond14, ...). The glyph metrics are in pixels. `CFontBase::Render` (`game/font.h`,
`SH3 0x50e530`), `DrawString` (`0x50df90`) and `GetTextWidth` (`0x50ec20`) take x/y scale factors.
The menu code passes 1.0, so text has a fixed pixel size: at 1080p and above, stock text is small.
That is why GWX ships its own font set.

**3D views.** A camera's viewport is four fractions of the screen (`sCamera +0xb4..0xc0`). The
camera behaviours (`camera/CameraBehavior/CameraParams.cpp` `ApplyViewport` `CAMERABEHAVIOR
0x10002fb0`, `Optical.cpp`) set them, and so does the event camera page. The scene re-applies them
each frame (`game/scene.cpp`, render function `SH3 0x4d90f0`, `SetParameters(camParams[0..3], zFar,
zNear, fov, 1.0, 0, 0)`). In `SetParameters` the horizontal scale `sx` (`+0xe4`, the camera's FOV)
is fixed, and the vertical scale follows the viewport's pixel aspect:
`asp = (b - t) * H * sx / ((r - l) * W * sy)`. **A wider screen keeps the horizontal field of view
and crops the vertical one.** A 2D overlay that must line up with the 3D view (periscope and
binocular masks) does so only when its pixel rectangle matches the camera fractions times the screen
size.

3D-to-2D and 2D-to-3D conversions in sh3.exe all use real viewport pixels:
`ProjectToViewport` in PageBinocular, PageGame, PeriscopeView (also `ViewportTo3D`) and SunHalo, and
`sCamera::Pick` through `CUnitPicker::Pick` (Menu/UnitPicker.cpp, PageExterior, PageInterior).
CameraBehavior's `AxisRender` does the same.

**Render-to-texture.** The post-effect target "GameRenderTarget" is 1024 x 1024
(`game/scene.cpp`). The interior page renders into a 1024 x 1024 target (`SH3/Pages/PageInterior.cpp`),
and the water reflection uses its own target. These have fixed sizes, independent of the screen:
the post effect is resampled to the screen, so it loses detail above 1024 lines.

## 4. Antialiasing

* `SetAntiAliasing(samples, flag)` `KERNEL 0x10010b30` is exported
  (`?SetAntiAliasing@@YAHE_N@Z`). No image imports it. Of the game images, only sh3.exe imports
  `Init3DEngine`, `SetSwapInterval` and `GetViewport`.
* It creates a temporary `IDirect3D9`, clamps the sample count to 16, and counts down until
  `CheckDeviceMultiSampleType(0, HAL, desktop format, Windowed = (flag == 0), n, 0)` succeeds. The
  disassembly confirms the reconstruction: the second parameter acts as "fullscreen", not as
  "windowed". It stores the count in `AntiAlias` (`0x100775a8`), which `Init3DEngine` reads. It must
  be called before `Init3DEngine`. It does not check the depth format or the quality levels.
* With AntiAlias set, `Init3DEngine` uses `SwapEffect = DISCARD` and no `LOCKABLE_BACKBUFFER`.
  These problems follow:
  * **Present:** `PresentFrame` always passes source and destination rectangles. Direct3D 9
    documents that these must be NULL unless the swap effect is COPY. The call is expected to fail
    with `D3DERR_INVALIDCALL`; a test on hardware is still needed.
  * **Screenshots:** F11 and the sequence capture call `GetScreenPixels` (`TEXMGR_dx.CPP`,
    `0x1001af30`), which runs `ReadSurface` and `LockRect` on the back buffer. A multisampled back
    buffer cannot be locked, so this fails.
  * **`GrabScreen` `0x1001bc20`** uses `StretchRect` from the back buffer, or the current target,
    into a texture. The rectangles have the same size, so this is a legal resolve of a multisampled
    source.
  * **Render targets** (`sCamera::SetRenderTarget`): each target texture has its own depth surface
    (`sTexData::depthSurf`), so the multisampled auto depth buffer is never paired with a texture
    target. These passes stay valid but are not antialiased: the post-effect target, the
    reflections and the interior.
  * **Device reset:** `ResetDevice` releases and rebuilds the default-pool textures and buffers, and
    MSAA settings survive it in `PresentParams`.
  * **The GWX wrapper** forwards `CheckDeviceMultiSampleType` and never sets a multisample type.
  * *(Found 2026-11-21, while implementing MSAA.)* The screenshot read happens **after** `Present`: F11
    is handled in the message pump, the sequence capture after `CGame::Idle`. With DISCARD the back
    buffer is undefined there, so a resolve at that point would not help either. sh3.exe also does not
    redraw every pixel each frame, and DISCARD would show garbage in the parts it skips.
    `sTextureManager::AddTexture` refuses DataFormat 3 screen copies while the swap chain is
    multisampled. sh3.exe's `CSunHalo` ("SunBackBuffer") does not test the NULL it gets back, and would
    crash in `Update`. Occlusion queries may count samples instead of pixels on a multisampled target
    (CSunHalo assumes pixels).

## 5. Who owns what, and what can be built

| Piece | Binary / function | Buildable from our source today? |
|---|---|---|
| Resolution choice (1024 x 768), main.cfg read, window and display mode | sh3.exe `WinMain`, `CWindow::Create` | yes: sh3.exe links from source (PROJECT_STATUS: no original byte; 3,945/3,970 MATCH). Changes go under a build define, as `CP_ENABLED` does for the community patches. |
| Menu ini name, menu tree, focus/mouse placement, fonts, hard-coded page rectangles | sh3.exe (`CGame::LoadMenus`, menubase, game/font.cpp, SH3/Pages, Menu) | yes |
| Mouse input | sh3.exe `CGameInput::Update` | yes |
| Per-frame 3D viewport application, post-effect target, picking/projection callers | sh3.exe `game/scene.cpp`, `Menu/*`, `SH3/Pages/*` | yes |
| Device creation, present parameters, Reset, Present, AA hook | Kernel.dll `Init3DEngine`, `ResetDevice`, `PresentFrame`, `SetAntiAliasing` | no: LTCG, 754/1,009 MATCH, hybrid relink only. Callable through exports: `Init3DEngine`, `SetAntiAliasing`, `SetSwapInterval`, `SetSwapTarget`, `SetSwapSource`, `GetViewport`, `sCamera::SetParameters`, `SetActive`, `DrawBitmap`, `activeCamera`. |
| 2D pixel-to-view mapping | Kernel.dll `sCamera` fields `+0x100/+0x104/+0xd8/+0xdc/+0xe4/+0xe8`, which sh3.exe can read and write (sh3.exe already reads `+0xb4..` in scene.cpp) | indirectly, from sh3.exe |
| Camera viewport fractions and FOV per camera | CameraBehavior.act (373/380 MATCH; from-source link 58,916 bytes off), data/Library cameras files | partly; sh3.exe can remap when it applies them (scene.cpp) |
| Intro movie device | Intro.dll | no (not reconstructed) |
| Back-buffer override, loading-screen projection fix | GWX's d3d9.dll (third-party) | not ours; it is replaced by any of the options in the design |

Alternatives for the Kernel-owned pieces are weighed in [RESOLUTION_DESIGN.md](RESOLUTION_DESIGN.md):
(a) our own d3d9 proxy DLL built from the repository, (b) calls and field writes from sh3.exe into
Kernel's exported interface, (c) finishing the Kernel reconstruction, or a hybrid Kernel with
replaced functions.
