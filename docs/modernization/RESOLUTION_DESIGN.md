# Resolution, antialiasing and UI scaling: design options

Design of 2026-11-20 (branch SH3-Modernization). No code was changed. The facts this design relies
on, with their evidence, are in [RESOLUTION_INVESTIGATION.md](RESOLUTION_INVESTIGATION.md) (cited
below as "Inv. section n").

## Goals

1. Everything the GWX d3d9.dll wrapper does, built from this repository: a back buffer of any size,
   a black clear outside the viewports, and the loading-screen fix.
2. Any resolution, with the UI and the placement of its elements scaled automatically.
3. Resolution and antialiasing set in main.cfg, at
   `%USERPROFILE%\Documents\SH3\data\cfg\main.cfg`, or `...\Documents\KC\...` with GWX's FileManager
   (Inv. 2).
4. Antialiasing.

## Constraints from the code

* sh3.exe chooses 1024 x 768 itself (`WinMain`). Kernel creates the device with whatever size it is
  given, and afterwards takes the size only from its `PresentParams` (Inv. 2). **So arbitrary
  resolutions need no Kernel change.** sh3.exe only has to pass a different size to
  `CWindow::Create`, `Init3DEngine` and `CGame`.
* The UI is in back-buffer pixels. Every 2D primitive is mapped through four fields of the active
  camera (`+0x100`, `+0x104`, `+0xd8`, `+0xdc`) that `sCamera::SetParameters` derives from the
  viewport (Inv. 3). **A single change of those fields during the menu pass scales the whole UI.**
  sh3.exe owns the menu pass (`CGame::RenderMenus`).
* sh3.exe can be rebuilt from source, and Kernel.dll cannot (Inv. 5). Everything in Kernel has to
  be reached through its exports or the public sCamera fields, or through a d3d9 proxy.
* All changes go behind a build switch, like `CP_ENABLED` on the community-patch branch, so that the
  reference build stays byte-identical. The switch name is to be decided (Q9).

## Options, by goal

### R. Resolution (goal 1, first part)

**R1: native in sh3.exe (recommended).** `WinMain` reads the size from main.cfg (keys below) and
passes it to `CWindow::Create`, `Init3DEngine` and `new CGame`. Details:

* A size of 0 means the desktop size (`EnumDisplaySettings(ENUM_CURRENT_SETTINGS)`).
* Exclusive fullscreen: check the size against `EnumDisplaySettings`. If it is not a valid mode,
  fall back to the desktop size, then to 1024 x 768.
* A new borderless-window mode: a `WS_POPUP` window at the desktop size with no mode change. Today
  the window code supports only exclusive fullscreen and a captioned window.
* The menu ini name follows the real size: `menu_<W>_<H>.ini`, falling back to `menu_1024_768.ini`
  (see U).
* The wrapper's black clear: a full-screen `ClearViewport` at the start of the menu pass, or a
  clear before the scene. These are sh3.exe calls to Kernel exports.
* The wrapper's loading-screen projection fix is not needed. The hard-coded 1024 x 768 page
  rectangles are fixed at their source (see U).
* Can: any size the card supports, windowed, borderless or fullscreen. No third-party DLL, and no
  Kernel change.
* Cannot: change the intro movie's device (Intro.dll). It uses its own device at the window size,
  which is fine.
* Effort: about 1-2 days, plus testing.

**R2: our own d3d9 proxy, at wrapper parity.** A small `d3d9.dll` project in the repository, built
with our toolchain and the DirectX SDK headers we already use (`E:\tools\dxsdk_2003`). Its
`CreateDevice` writes the configured size into the caller's present parameters, as the wrapper
does.

* Can: run the original, or GWX's, sh3.exe at any size.
* Cannot: fix sh3.exe's own 1024 x 768 assumptions (the menu ini name, about 30 hard-coded
  rectangles, the event-camera fractions). It would need the same heuristic projection hack as the
  wrapper.
* Useful only as a carrier for antialiasing (A2) or for users of unmodified executables.
* Effort: 2-4 days.

**R3: Kernel changes.** Not needed for resolution.

### U. UI scaling (goal 2)

Terms: **L** is the layout size, the space the menu ini and the hard-coded rectangles are written
for: 1024 x 768 for the stock UI, 1920 x 1080 for GWX's. **S** is the screen (back-buffer) size.

**U0: native pixels (today, with the wrapper).** The menu ini must be authored for exactly S. R1's
`menu_<W>_<H>.ini` lookup turns this into "one ini per resolution". GWX's 1080p UI works only at
1080p, and the stock UI only at 1024 x 768. This is the fallback when the user turns scaling off
(`UIScale=Native`).

**U1: one transform from L to S in sh3.exe (recommended).** The game keeps all UI logic in L units,
and the transform is applied at three borders.

1. **Drawing.**
   * In `CGame::RenderMenus`, after `SetActive` has set the real D3D viewport, set the menu
     camera's `+0x100 = 1 / Lw` and `+0x104 = 1 / Lh`. For a centred box, adjust the offsets
     `+0xd8` / `+0xdc`. Restore all four fields after `MenuItem::Draw` and the cursor.
   * This mapping is already what `sCamera::SetParameters` computes for a viewport of L pixels.
     Kernel itself works the same way: `SetRenderTarget` swaps `PresentParams` to the target size.
   * DrawBitmap, the fonts, DrawPrimitive(screen), MoveTo2D/LineTo2D and the maps all use these
     fields (Inv. 3), so the whole UI follows without per-item code.
2. **Mouse.**
   * `CGameInput::Update`: map the client point to L
     (`x_L = (x - box_x) * Lw / box_w`, with y the same way, y up).
   * The inverse map goes into `MenuItem::SetFocus`, replacing `0x300 - y`, and into the cursor
     warp.
   * The `Pick` callers (`CUnitPicker::Pick`) need the real pixel position again: about 4 sites.
3. **3D/2D crossings.**
   * `ProjectToViewport` results that are drawn as 2D (PageBinocular, PageGame labels,
     PeriscopeView, SunHalo) are converted from real pixels to L.
   * PeriscopeView's `ViewportTo3D` input is converted the other way.
   * This is about 10 sites, all in sh3.exe. CameraBehavior's `AxisRender` debug overlay would stay
     wrong unless that plugin is rebuilt.

Also part of U1:

* **Hard-coded sites.** Replace the 1024 / 768 literals (about 30 sites in 18 files, Inv. 3) with
  Lw / Lh. With the stock layout these are the same numbers, so the vanilla look is unchanged. GWX's
  layout then also gets correct loading screens, titles and backgrounds. `PageEventCamera` divides
  by L instead of `m_width/m_height`.
* **Finding L.**
  * Read it from the menu ini, for example a new `[Settings] LayoutSize=1920,1080`. GWX's file
    lacks the key, so it is also needed as a main.cfg override (`UILayoutSize`), or GWX's file must
    be detected: its full-screen pages are `Pos=0,1080,1920,1080`.
  * Default: 1024 x 768.
  * `Maps.cfg` and `Dials.cfg` pixel values are in L too, so they need no change.

Aspect modes (Lw / Lh against Sw / Sh):

| Mode | What it does | Can | Cannot / cost |
|---|---|---|---|
| `Stretch` | scale x by Sw/Lw and y by Sh/Lh | fills the screen; trivial; 3D view fractions stay as they are; overlays stay aligned with their 3D views | a 4:3 UI on 16:9 is 33% wider than tall: round dials and gauges become ellipses, fonts are stretched |
| `Fit` (pillarbox / letterbox) | uniform scale min(Sw/Lw, Sh/Lh), centred box, black bars | correct proportions; overlays stay aligned if the 3D viewports are put into the same box | the 3D view also sits inside the box, unless the full-screen 3D views are allowed to extend past it (see below); bars waste screen space; +3-5 days for the 3D viewport remap and the bar clear |
| `Fit` + full-width 3D | as `Fit`, but cameras whose viewport is the whole screen (0,0,1,1) keep the whole screen | wide 3D picture with an undistorted UI | overlays drawn over a full-screen 3D view (scope masks) no longer cover the edges; a scope picture is then wider than its mask |
| `Anchored` | uniform scale, and each item keeps its distance to the nearest edge or the centre | the modern look: panels at the edges, nothing stretched | needs anchor data per item (a new ini key, or heuristics over the item's position); every layout has to be reviewed; 1-2 weeks plus layout work |

* **Remapping the 3D viewports (for `Fit`).**
  * `game/scene.cpp` re-applies the camera fractions every frame, so it can remap them into the box.
  * The remap must not be stored back into the camera's fields. Otherwise it would compound from
    frame to frame: the scene reads `+0xb4..0xc0` and passes them back to `SetParameters`. The
    logical fractions have to be kept apart from the applied ones.
  * CameraBehavior.act and EventCamera set fractions through `SetParameters` too. Their values reach
    the screen only through the scene's call, which is where the remap sits; this still has to be
    checked for every camera type.
* **Text sharpness.** The bitmap fonts and UI textures are magnified by bilinear filtering: about
  1.4x for 1024 x 768 to 1440p, 2.8x to 4K. Text gets soft, and there is no fix inside U1 itself.
  Remedies:
  * (a) Layouts and fonts authored nearer the target size: GWX's 1080p set, scaled 1.33x to 1440p,
    looks much better than the stock set.
  * (b) A font lookup by scale. For example `FPHunt26.tga` at 2x would load `FPHunt26@2x.tga` if
    present (`CFontBase::LoadFont`), with glyph metrics divided by 2. No asset is shipped by us;
    users or mods supply them.
  * (c) A vector or TrueType text path: a large job, not proposed.
  * Point sampling is not an option: it gives uneven glyph widths at non-integer scales.

**U2: UI scaling in a d3d9 proxy (rejected).** A proxy sees only draw calls. It cannot tell the UI
from the 3D scene except by guessing, as the wrapper's projection-matrix match does. Rendering the
whole game at L and upscaling would only throw the resolution away.

### F. 3D field of view (goes with R)

* **F0 (today): horizontal FOV fixed.** The vertical FOV shrinks as the screen gets wider
  (`SetParameters`, Inv. 3). The periscope and binocular overlays stay consistent: the camera's
  horizontal FOV defines the scale, and the vertical one follows.
* **F1: "Hor+".** In scene.cpp, where the scene calls `SetParameters`, widen the horizontal scale by
  `(S aspect) / (4/3)` for the full-screen views.
  * Risk: the optics, the stadimeter and the range estimate may assume the configured FOV. This is
    not checked yet: the periscope code is in sh3.exe (`Menu/PeriscopeView.cpp`) and in
    CameraBehavior's `Optical.cpp`.
  * Proposed only as an option, default off, and only for the external and bridge cameras.

### A. Antialiasing (goal 4)

| Option | Where | Can | Cannot / risk | Effort |
|---|---|---|---|---|
| **A1** Kernel's own `SetAntiAliasing` called from sh3.exe before `Init3DEngine` | sh3.exe only | real MSAA, sample count checked by Kernel | **does not work alone.** `PresentFrame` passes rectangles to Present with a DISCARD swap chain (expected D3DERR_INVALIDCALL), and the F11 screenshot locks a back buffer that is not lockable (Inv. 4). It needs A2's proxy, or Kernel fixes | trivial, plus whatever carries the fixes |
| **A2** our d3d9 proxy, with a substitute MSAA target | new proxy DLL | MSAA with an unmodified Kernel. The game keeps its COPY, lockable swap chain; the proxy renders into an MSAA colour and depth surface; it resolves with `StretchRect` at Present and whenever the game asks for the back buffer (`GetBackBuffer`: screenshot, `GrabScreen`); render-to-texture passes are left alone | the render-target passes (post effect, reflections, interior) stay aliased. Every `SetRenderTarget` and `SetDepthStencilSurface` that names the back buffer or its depth surface has to be translated. Device loss and Reset have to recreate the surfaces. One more DLL to install, and it conflicts with GWX's d3d9.dll (only one can be `d3d9.dll`) | 1-2 weeks |
| **A3** supersampling from sh3.exe | sh3.exe only | back buffer k x the window (k = 2 typical); Kernel's exported `SetSwapTarget(1, ...)` makes Present scale to the window's client area, a filtered downscale. Works for everything, including the render-target passes and the UI, which U1 scales by itself | borderless or windowed only: an exclusive-fullscreen back buffer must equal the display mode. Fill cost about k^2. The filter quality of Present's stretch depends on the driver (normally bilinear, which at exactly 2x averages 2 x 2 pixels). The mouse needs the extra client-to-back-buffer factor (folded into U1's map). Limited by the maximum render-target size (4K x 2 = 7680 x 4320 exceeds many cards' limits) | 1-2 days after R1 and U1 |
| **A4** Kernel fixes (`PresentFrame`: NULL rectangles when AntiAlias is set; `GetScreenPixels`: resolve into a lockable surface first) and A1 | Kernel.dll | the clean, built-in MSAA path | needs a runnable Kernel, from source or as a hybrid relink with replaced functions. Kernel is LTCG and is not runnable from source today; `PresentFrame` and `Init3DEngine` are not matched yet | weeks; depends on the Kernel reconstruction |
| **A5** driver-forced AA or an outside D3D9 layer | user side | no work for us | not built from the repository; results vary by driver | none |

For every MSAA path:

* Check the depth format and the quality levels as well as the colour format. Kernel's
  `SetAntiAliasing` checks only the desktop colour format with quality 0.
* Treat `SetAntiAliasing`'s second argument as "fullscreen": its inverted meaning is confirmed in
  the binary.

## Configuration keys

**In main.cfg `[VIDEO]`, already read by the game:** `FullScreen`, `Synchronized`,
`TextureResolutionHigh`, `ParticleDensity`, `DynamicShadows`.

**`[VIDEO] Resolution` exists but has never been read.** Every shipped file, including the user's KC
copy, says `1024 x 800`, which is not a valid mode. Giving it meaning would change every existing
installation. Either new keys are used (proposal), or `Resolution` is read only when a new switch is
set (Q2).

Proposed new keys (all optional; missing = today's behaviour):

| Key | Values | Default | Meaning |
|---|---|---|---|
| `[VIDEO] Width`, `Height` | pixels, 0 = desktop | missing = 1024 x 768 (vanilla) | back-buffer and screen size (R1) |
| `[VIDEO] WindowMode` | `Fullscreen`, `Borderless`, `Windowed` | from `FullScreen` | Borderless is new; `FullScreen` keeps working when this key is missing |
| `[VIDEO] RefreshRate` | Hz, 0 = default | 0 | exclusive fullscreen only (the wrapper's `Refreshrate`) |
| `[VIDEO] UIScale` | `Native`, `Stretch`, `Fit`, later `Anchored` | `Fit` when Width/Height are set | U modes |
| `[VIDEO] UILayoutSize` | `W,H` | from the menu ini, else 1024,768 | L, for layouts that do not declare it (GWX) |
| `[VIDEO] AntiAliasing` | 0, 2, 4, 8 | 0 | samples (MSAA via A2/A4) or the factor (SSAA via A3) |
| `[VIDEO] AntiAliasingMode` | `SSAA`, `MSAA` | `SSAA` | which path |
| `[VIDEO] FOVMode` | `Horizontal`, `HorPlus` | `Horizontal` | F0 / F1 |
| menu ini `[Settings] LayoutSize` | `W,H` | none | declared by a layout author |

* The options page writes main.cfg through `g_MainCfg`, which holds the whole file in memory, so
  unknown keys should survive a save. This has to be checked in `CIniFile::Save` (FileManager)
  before relying on it.
* A resolution list on the video options page can come later. The change would need a restart, as
  the page already asks for full screen and vertical sync.

## Interaction with the community-patch build and with GWX

* **GWX's d3d9.dll must be removed when R1 is used.** It would force its own size whatever we
  choose. Its loading-screen projection hack would then double-scale our corrected loading pages.
  Proposal: at startup, sh3.exe checks whether the loaded `d3d9.dll` is not the system copy (module
  path) and logs or shows a warning (Q8).
* **GWX's FileManager.dll** (the `KC` user folder) is unaffected: main.cfg is simply read from
  `KC`.
* **GWX's 1080p menu_1024_768.ini** keeps its file name. Under U1 it is used with L = 1920 x 1080,
  either declared or detected, and is then scaled to any S. GWX's own fonts help at 1080p and above.
* **Community-patch build.**
  * The changes are independent of the CP hooks, but they live in the same sh3.exe sources (Main.cpp,
    input.cpp, scene.cpp, the pages).
  * They should use the same switchable pattern: a define, and with it unset, byte-identical output.
  * The CP build's layout constraints (GWX plugins expect H.sie's data block at 0x63c000;
    `build_cp.py` checks) do not depend on the code changed here; this has to be checked when both
    are enabled.
  * Mods that patch sh3.exe by file offset no longer apply to a rebuilt exe; that is already true of
    the from-source build.

## Prerequisites and risks

* No Kernel function has to be reconstructed for R1, U1, F1 or A3.
* A4 needs `PresentFrame` and `Init3DEngine` matched or accepted as non-matching, and a runnable
  Kernel build.
* **Audit of 2D drawing outside the menu pass.** Any 2D draw done during the scene render, for
  example SunHalo, periscope or binocular overlays drawn by the scene, uses the real pixel mapping.
  It must be listed and converted. This is the main uncertainty of U1. Method: a breakpoint-free
  static list of callers of `DrawBitmap`, `DrawPrimitive(.., true)` and `LineTo2D` in sh3.exe and
  the plugins.
* **Plugins that draw 2D or read the mouse** (EventCamera.act, CameraBehavior's AxisRender, the
  menu editor plugin MenuEdit) are not rebuilt. They see real pixels and may misplace things.
* **Render-target sizes.** The post-effect target is fixed at 1024 x 1024 (scene.cpp). At 1440p and
  4K the post effect blurs. Sizing it from S is an sh3.exe change, but it needs a check of
  non-power-of-two support (`sTexture::bForcePow2` and the caps).
* **Fullscreen modes.** `ChangeDisplaySettings` fails for sizes that are not modes. R1 validates
  them and falls back.
* **The mouse in a scaled window.** U1's map handles it; the 3D picking sites need the real pixel
  position (listed in Inv. 3).

## Recommended path

1. **R1:** a native resolution in sh3.exe, with Width/Height/WindowMode/RefreshRate in main.cfg,
   the desktop default when the keys are set, borderless mode, and the menu-ini fallback chain. This
   replaces the GWX wrapper for this exe.
2. **U1 with `Stretch` and `Fit`:**
   * L comes from the layout, and all hard-coded 1024 / 768 sites go through L.
   * The mouse and focus maps, and the 3D/2D crossing sites.
   * The audit of 2D drawing outside the menu pass.
   * `Fit` with a full-width 3D option.
   * The stock UI and GWX's UI then both work at any size.
3. **A3 supersampling** as the first antialiasing, sh3.exe only. **A2** (our own d3d9 proxy with
   MSAA) as an optional later step, if supersampling is too slow at 4K. A4 waits for the Kernel
   reconstruction.
4. **Later:** F1 Hor+ (after checking the optics), font lookup by scale, `Anchored` mode, a
   resolution list on the options page, and the post-effect target sized from S.

Rough total for steps 1-3: 2-3 weeks of agent work, plus in-game testing by the user. Nothing can be
tested by running the game from here.

## QUESTIONS for the user

1. Without the new keys, should the game stay at vanilla 1024 x 768 (safe, recommended), or default
   to the desktop resolution?
2. New keys (`Width`/`Height`), or reuse `[VIDEO] Resolution`? Every shipped main.cfg has
   `Resolution=1024 x 800`, and that key has never been read.
3. Stock 4:3 UI on a 16:9 screen: `Fit` (pillarbox) as the default, `Stretch`, or should the larger
   `Anchored` mode be in the first phase?
4. In `Fit` mode, should the full-screen 3D views extend past the UI box (wider picture, but scope
   masks no longer cover the edges)?
5. GWX's 1080p UI is in a file named `menu_1024_768.ini`. Is it fine to declare its layout size
   with a main.cfg key (`UILayoutSize=1920,1080`), or should the game detect it?
6. Default window mode when a resolution is set: exclusive fullscreen or borderless window?
7. Antialiasing: is supersampling (high GPU cost, borderless/windowed only) acceptable as the first
   step, or is MSAA required? MSAA means a d3d9 proxy DLL of our own in the repository, replacing
   GWX's.
8. If GWX's d3d9.dll is present together with the new keys: warn, refuse to start, or ignore?
9. Build switch: put these features behind a define, as the community patches do (vanilla build
   byte-identical), and is it fine to combine them with `CP_ENABLED`?
10. Text sharpness: are soft, upscaled bitmap fonts acceptable in the first phase, or should the
    font lookup by scale (higher-resolution font files supplied by mods) come with it?
11. Horizontal FOV: keep today's behaviour (vertical view shrinks on wide screens), or add Hor+ as
    an option once the optics are checked?
