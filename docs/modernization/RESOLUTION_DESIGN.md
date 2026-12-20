# Resolution, antialiasing and UI scaling: design and implementation

Design of 2026-11-20 (branch SH3-Premodernization). The facts it relies on, with their evidence, are in
[RESOLUTION_INVESTIGATION.md](RESOLUTION_INVESTIGATION.md) (cited as "Inv. section n"). The user chose
**R1 + U1** (Stretch default, Fit as an option); they are implemented (section
[Implementation](#implementation-r1--u1)). User guide: [RESOLUTION.md](RESOLUTION.md).

## Goals

1. Everything the GWX d3d9.dll wrapper does, built from this repository: a back buffer of any size,
   a black clear outside the viewports, and the loading-screen fix.
2. Any resolution, with the UI and the placement of its elements scaled automatically.
3. The settings in a file mod makers can ship: the `[Display]` section of `communitypatches.ini`.
4. Antialiasing (MSAA in our Kernel.dll, see below).

## Constraints from the code

* sh3.exe chooses 1024 x 768 itself (`WinMain`). Kernel creates the device with whatever size it is
  given and afterwards takes the size only from its `PresentParams` (Inv. 2). **So arbitrary
  resolutions need no Kernel change**: sh3.exe passes another size to `CWindow::Create`,
  `Init3DEngine` and `CGame`.
* The UI is in back-buffer pixels. Every 2D primitive is mapped through four fields of the active
  camera (`+0x100`, `+0x104`, `+0xd8`, `+0xdc`) that `sCamera::SetParameters` derives from the
  viewport (Inv. 3). Setting those fields scales the whole UI; sh3.exe owns the menu pass.
* sh3.exe can be rebuilt from source and Kernel.dll cannot (Inv. 5): Kernel is reached only through its
  exports (the ones sh3.exe already imports) and the public sCamera fields.
* Everything behind a build define; without it the reference build stays byte-identical.

## Options (the record of the choice)

**R. Resolution.** R1 (chosen): native in sh3.exe; the size and the window mode go to `CWindow::Create`,
`Init3DEngine` and `CGame`; a new borderless mode; the menu ini name follows the layout size with a
fallback to `menu_1024_768.ini`; the wrapper's black clear is a clear at the start of the menu pass; the
wrapper's loading-screen projection hack is replaced by fixing the hard-coded loading rectangles. R2 (an
own d3d9 proxy at wrapper parity) cannot fix sh3.exe's 1024 x 768 assumptions; R3 (Kernel changes) is not
needed.

**U. UI scaling.** L is the layout size (the space the menu ini and the hard-coded rectangles are written
for: 1024 x 768 stock, 1920 x 1080 GWX), S the screen. U0: native pixels (the ini must be made for S;
kept as `UIScaleMode=Native`). **U1 (chosen): one transform L -> S** at three borders: drawing (the menu
camera's fields), the mouse (client -> L, and L -> client for the focus warp and picking), and the 2D/3D
crossings (projections drawn as 2D, picking). Modes: `Stretch` (x and y scaled separately; fills the
screen; round dials become ellipses on another aspect), `Fit` (one scale, centred, bars; the full-screen
3D views keep the whole screen), `Anchored` (per-item anchors; needs layout data; later). U2 (scaling in a
d3d9 proxy) was rejected: a proxy cannot tell the UI from the scene.

**F. Field of view.** F0 (today): the horizontal FOV is fixed, a wider screen shows less vertically. F1
"Hor+": the horizontal scale grows for the full-screen views; an option (`FOVMode`), never on views with
a reticle (below).

**A. Antialiasing.** A1 Kernel's `SetAntiAliasing` alone does not work (Present with rectangles under
DISCARD, the screenshot locks a non-lockable back buffer); A2 an own d3d9 proxy with a substitute MSAA
target; A3 supersampling from sh3.exe; A4 Kernel fixes + A1; A5 driver-forced AA. The user wants real
MSAA inside the game without a proxy: **A4**, done once Kernel.dll could be built from source (below; a
multisampled main render target instead of a multisampled swap chain).

## Questions and the user's answers

1 vanilla without settings; 2 new keys (no `Resolution` reuse); 3 Stretch default, Fit as an option;
4 full-screen 3D views fill the screen in Fit; 5 the layout size declared by a key (`UILayoutSize`; GWX
sets 1920,1080), and a separate one for the loading screens (`LoadingLayoutSize`: GWX's are still
1024 x 768); 6 borderless when a size is set; 7 MSAA inside the game (done in our Kernel.dll); 8 warn (log) about a
d3d9.dll wrapper; 9 a define, combinable with `CP_ENABLED`; 10 soft upscaled fonts acceptable in phase 1,
bilinear filtering of the scaled UI as an option (`UIFilter`, default Linear); 11 Hor+ as an option, never
on reticle views. The settings live in `communitypatches.ini [Display]` (an earlier main.cfg `[VIDEO]` key
set was dropped in favour of it before release).

## Implementation (R1 + U1)

Code of 2026-11-20, behind the build define **`MOD_ENABLED`** (independent of `CP_ENABLED`, combinable).
Without it every object is byte-identical (objhash over all TUs: no existing TU differs) and
`build_sh3exe.py` still gives `9914dace...`. Build: `re/archive/tools/build_cp.py OUT --mode mod` or
`--mode cp+mod` ([BUILDING.md](../BUILDING.md#usage)). Not
tested in the game yet.

Source: `src/silenthunter_root/silenthunter3/src/Modernization/` (image `sh3exe_mod`):

* `ModCalc.h/.cpp`: the pure parts (the `[Display]` key table, defaults and parsing, the UI transform and
  its inverse, the camera fields, the 3D view remap). Unit tests: `src/tests/Modernization/run_tests.py`
  (`test_mod_calc.cpp`, about 260,000 checks, also reading the shipped file's `[Display]`).
* `Modernization.h/.cpp`: the runtime hooks. Only functions sh3.exe already imports (no new import);
  all state in this TU; no `__asm`; every pointer checked; without the file, or with an identity
  transform, every hook takes sh3.exe 1.4b's path.
* Existing files get hook macros on existing lines (their vanilla forms are the original tokens, or
  nothing), with `#line` after each include block.

### Settings: communitypatches.ini [Display]

| Key | Values | GWX (missing key) | vanilla (no file) |
|---|---|---|---|
| `Width`, `Height` | pixels, `0` = desktop; 640..7680 x 480..4320 | 1920, 1080 | 1024, 768 |
| `WindowMode` | `Auto` (= main.cfg `FullScreen`), `Borderless`, `Fullscreen`, `Windowed` | Borderless | Auto |
| `RefreshRate` | Hz 0..1000, exclusive only | 0 | 0 |
| `UIScaleMode` | `Stretch`, `Fit`, `Native` | Stretch | Stretch |
| `UILayoutSize` | `W,H` | 1920,1080 | 1024,768 |
| `LoadingLayoutSize` | `W,H` | 1024,768 | 1024,768 |
| `EventCameraLayoutSize` | `W,H` / `Auto` | 1024,768 | Auto |
| `UIFilter` | `Linear`, `Point` | Linear | Linear |
| `FOVMode` | `Vanilla`, `HorPlus` | Vanilla | Vanilla |
| `AntiAliasing` | 0 or 2..16 MSAA samples (needs our Kernel.dll) | 4 | 0 |
| `SunHaloBrightness` | 0..16 | 4 | 1 |

* **Reader.** `Modernization.cpp` reads the section itself with `GetPrivateProfileStringA` from
  `communitypatches.ini` next to sh3.exe (the key table is `ModCalc.cpp`'s `MOD_KEY` lines, which the
  shipped-ini check script also reads). The community-patch loader does not know the section and
  ignores it. So the MOD-only exe needs no community-patch code, and the MOD+CP exe reads `[Display]`
  once, with the same parser.
* **Independent of `[General] Enabled`**: the resolution works with the patches off.
* **No file**: nothing is configured; every hook is inert (sh3.exe 1.4b). **File present**: a missing
  key is GWX's value; an invalid value keeps GWX's value, a number out of range is clamped; both are
  logged.
* main.cfg is neither read for these settings nor written; only its own `FullScreen` key is honoured
  (`WindowMode=Auto`, or no file), as in sh3.exe 1.4b.
* Sizes: exclusive sizes are checked with `EnumDisplaySettings` (fallback: the desktop, then
  1024 x 768); windows are clamped to the desktop (except the vanilla 1024 x 768).
* **Borderless at another size than the desktop** switches the display mode to `Width` x `Height`
  (`RefreshRate` if set) with `ChangeDisplaySettingsA(..., CDS_FULLSCREEN)` before the window is created
  (both functions are already imported by sh3.exe: no new import), and puts the frameless window at 0,0.
  The mode is switched once and kept while the game runs, also in the background (user decision: no
  restore on alt-tab / focus loss / minimise, so returning needs no mode change and, the D3D device being
  windowed, no device reset; nothing in sh3.exe minimises the window or makes it topmost on focus loss).
  Quitting restores the desktop mode (`CWindow`'s destructor); the change is `CDS_FULLSCREEN`, so
  Windows also restores it if the process ends otherwise. A size the monitor does not offer: the desktop
  size (logged). `0`, `0` = the desktop, no change. The refresh rate is
  set with the display mode before `CWindow::Create`; Kernel's present parameters still ask for the
  default rate.
* **Log:** `SH3Modernization.log` in the game folder.

### What the hooks do

| Where | Hook | Effect |
|---|---|---|
| `SH3/Main.cpp` WinMain | `MOD_VIDEO_CONFIG`, `MOD_CREATE_WINDOW`, `MOD_AFTER_DEVICE`, `MOD_LAYOUT_W/H` | `[Display]`; the size given to `CWindow::Create` and `Init3DEngine`; the borderless window (`WS_POPUP` at the size, `Init3DEngine` windowed; the display mode switched to the size when it differs from the desktop, kept until exit); the refresh rate; after the device: the **real back-buffer size** (`GetViewport`) is S; a `d3d9.dll` in the game folder or a resized back buffer is logged; a 1024 x 768 request with a 1024 x 768 layout + a resizing wrapper = sh3.exe 1.4b behaviour; `CGame` gets L as `m_width/m_height` (menu ini name) |
| `SH3/Game.cpp` | `MOD_MENU_BEGIN/CURSOR/END`, `MOD_MENU_INI_PATH` | the menu pass: a black clear (the wrapper's), the UI mapping on the menu camera; `menu_<Lw>_<Lh>.ini`, else `menu_1024_768.ini` |
| `menubase/menubase.cpp` | `MOD_UI_APPLY` in `MenuItem::Draw`'s child loop, `MOD_FOCUS_CURSOR`, `MOD_UI_TEXFLAGS` | the mapping again before each child (a page's 3D view re-runs `SetParameters`, which resets the fields); the focus warp maps L to client pixels (vanilla used `0x300 - y` at every size); the bitmaps' filter |
| `SH3/input.cpp` `CGameInput::Update` | `MOD_MOUSE_TO_LAYOUT` | `sInput::mouseX/Y` in L (all menu code reads them through `g_MenuInput`) |
| `menucontrols.cpp` `MenuLabel::Place`, `NavMap.cpp` `CMapView` | `MOD_UI_VIEWPORT` | their `GetViewport` becomes L (tooltip clamp; map views, whose Maps.cfg pixels are layout pixels) |
| `menucontrols.cpp` (4 sites), `game/font.cpp` `CFontBase::LoadFont` | `MOD_UI_TEXFLAGS` | bilinear filtering of the scaled UI (below) |
| `UnitPicker.cpp` (2) | `MOD_CAM_PICK` | `sCamera::Pick` gets screen pixels (L -> S), with the engine's own mapping and (Hor+) the rendered projection |
| `UnitPicker.cpp` (1) | `MOD_CAM_HITTEST` | `CUnitPicker::DragTo`: `Focusable3DObj::HitTest` (the drag on a clickable 3D object, e.g. the hydrophone wheel) gets the same screen point and camera state as the pick (fixed 2026-12-19: it got layout pixels, so the hydrophone bearing was off whenever L != S) |
| `Menu/PageLoading.cpp` | `MOD_UI_FORCE`, `MOD_UI_RELEASE`, `MOD_LOAD_W/H`, `MOD_LOAD_PATH_H` | the loading pages' own cameras in the **loading-screen mapping** (`LoadingLayoutSize`, same scale mode); the full-screen pictures and the end-zone flip at the loading layout size; the route flipped with the UI layout height (below) (replaces the wrapper's loading-screen projection hack); a loading page is created for every mission load, so its destructor frees its camera's loading-mapping slot (`MOD_UI_RELEASE`; before 2026-11-26 the four slots filled up and later loading screens got the menu mapping) |
| `SH3/Pages/PageEventCamera.cpp` | `MOD_MENUINI_W/H` | the event camera window's rectangle is divided by `EventCameraLayoutSize` (`Auto`: the loaded menu file's nominal size, `menu_1024_768.ini`: 1024 x 768), as in 1.4b where CGame's size was that resolution; GWX authored its event view for that divisor under its wrapper (with the layout size as divisor the 3D view filled only the lower-left part of GWX's frame, 2026-11-26) |
| page literals | `MOD_LW/LH` | PageBackground (mask), PageCareer, PageCareerMain (backgrounds), PageBarracks (two rectangles), PageNavigationMap (the strip), the title of PageFore, PageMain, PageSelMission, PageSetPlayerName, PageSettings, PageSettingsMenu, PageCareerNew and `SHOW_GAME_TITLE` (PageVideosettings): 1024 / 768 -> Lw / Lh |
| `PageDeckgun.cpp` | `MOD_UI_SPAN_X/Y` | the centre cross and range scale from L |
| `PageGuiEventCamera.cpp`, `PageLayout.cpp` (pause shade), `PageInterior.cpp` (2 render targets) | `MOD_UI_NATIVE` / `MOD_UI_REAPPLY` | drawn with the engine's own mapping (the letterbox of the real screen, the full-screen shade, the 1024 x 1024 station screens), then the UI mapping again |
| `game/scene.cpp` `DrawMuseum` | `MOD_CAM_SETPARAMS`, `MOD_RT_ASPECT`, `MOD_SCENE_END` | the per-frame `SetParameters` gets the remapped view (below); the post-effect target's aspect follows it; the logical horizontal scale is put back for the plugins |
| `Menu/PeriscopeView.cpp` (4 brackets), `PageBinocular.cpp` | `MOD_VIEW_ENTER_LAYOUT` / `MOD_UI_REAPPLY` | inside each camera-viewport bracket (query `0xce48e02a`) the camera's viewport, aspect and pixel factors are the rendered view expressed in L, so the scope centre and size, the bearing ticks, the stadimeter drag (`ViewportTo3D`) and the target markers are computed in layout pixels and drawn through the UI transform; undone after the bracket if the plugin did not restore the camera |

**The UI mapping.** `sCamera` maps 2D pixels with `+0x100 = 1/w`, `+0x104 = 1/h` and the offsets
`+0xd8/+0xdc` (Inv. 3). For L -> S: `+0x100 = tx/Sw`, `+0x104 = ty/Sh`, `+0xd8 = (1 - tx - 2 bx)/Sw`,
`+0xdc = (ty - 1 - 2 by)/Sh` (Stretch: `tx = Sw/Lw`, `ty = Sh/Lh`, no box offset; Fit: one scale, the
layout centred). The `1 - tx` terms keep the engine's D3D9 half-pixel rule (`DrawBitmap` puts a quad edge
half a pixel before its coordinate) in **screen** pixels, so texels meet pixel centres as at 1:1; LineTo2D
has no such term and is off by `(tx - 1)/2` screen pixels. The offsets work because the device's
projection has `_31 = _32 = 0` (every `SetActive` in sh3.exe runs with the engine's offsets 0); the fields
are only set on a full-screen camera whose own offsets are 0, and they are restored before every
render-target pass, so no `SetActive` or `SetRenderTarget` sees them. The mapping is not stored: it is
set again before each menu child and after each 3D bracket. The loading pages' own cameras get the same
treatment with the `LoadingLayoutSize` transform, so a 1920 x 1080 UI and 1024 x 768 loading screens
both map to the screen.

**The loading route ("loading bar") and its two layouts.** The mission loading page draws the growing
route of red points from media.cfg `[Loading] Path` (or the default `59,690 250,690 550,690`; the CP
build's `LoadingPathDefault`, GWX `59,999 ...`). `CLoadingPage::Draw` flips their y (given from the top)
with the camera's viewport bottom, the **real screen height**, while the map, the end-zone marker
(`768 - y`) and the x values are in 1024 x 768. Under GWX's d3d9.dll wrapper the real height is 1080
(and the wrapper's projection hack scales the 1024 x 768 loading drawing to the screen), so GWX's routes
are authored for a 1080-high flip: `Path=211,1001 ...` (data/Museum/Media.cfg) and the default y 999 sit
79-81 pixels above the bottom, like the stock 690 on 768. The first modernization builds flipped with the
loading layout height (768): y = 768 - 1001 < 0, the route was below the screen, i.e. the bar was gone.
Fix: the route's flip height is the UI layout height (`UILayoutSize`, the screen the mod was made for:
768 stock, 1080 GWX), the points are then mapped with the loading transform (`Mod_LoadingPathHeight`,
`mod::LoadingPathToScreen`, unit-tested with the stock and GWX points at five screen sizes). The
intro screen's bar (`CPageLoadMenu::UpdateBar`, 303,89, 410 x 14) and the end-zone marker are plain
1024 x 768 loading-layout coordinates.

### UI filtering (point vs bilinear)

**How sh3.exe 1.4b samples the 2D UI.** Kernel sets a texture's sampler states when the texture is
bound (`sTextureManager::MakeActive`, TEXMGR_dx.CPP 0x1001a9b0), from the filter chosen at load time
(`sTexture` setup: MatFlag bit 8 -> `D3DTEXF_LINEAR` for min and mag, else `D3DTEXF_POINT`; bit 4 mip
maps; bit 0x20 clamp, else wrap). The UI's flags come from sh3.exe: the **fonts are loaded with 0x21
(clamp, no bit 8): point-sampled** (`CFontBase::LoadFont`); the menu bitmaps use the ini's `MatFlags` or
the code's (some with bit 8, many without); the cursor 0x29 (linear). So yes, the scaled UI was mostly
nearest-neighbour: at 1.875x a glyph's pixels become uneven blocks.

**What this build does.** With `UIFilter=Linear` and a scaled UI (menus or loading screens), sh3.exe adds
MatFlag 8 when it loads the UI's textures (fonts, menu bitmaps, slider / arrow / knob bitmaps): Kernel then
binds them with bilinear min and mag filtering, through its own state cache (setting the device's sampler
states directly would be undone by that cache whenever the next texture's state differs). Mip maps are not
requested. The flag is per texture, so the 3D scene is untouched and nothing has to be restored after the
menu pass. Not scaled (`UIFilter=Point`, or an identity transform) the flags are vanilla: the unscaled game
looks exactly as before.

**Artefacts and what is done about them.**
* Half-texel alignment: the camera fields keep the D3D9 half-pixel rule in screen pixels (above), so
  there is no systematic half-texel shift; seams from misaligned texel centres do not appear.
* Texture borders: the fonts are clamped (0x20); bitmaps loaded without the clamp bit wrap, and a
  bilinear sample at their outer edge can mix in the opposite edge (a faint line at the border of some
  bitmaps).
* Atlases: a font or bitmap array whose pictures touch each other bleeds up to about half a texel of the
  neighbour into the edge pixels. The stock and GWX fonts leave transparent gaps between glyphs, so the
  bleed is transparent; tightly packed bitmap arrays may show faint edges. A half-texel inset of the
  glyph UVs would remove it but changes every font draw; not done. `UIFilter=Point` avoids all of these.
* Alpha edges: bilinear filtering of straight (not premultiplied) alpha darkens or lightens the outline of
  antialiased artwork slightly; inherent in the fixed-function path.

**Bicubic.** Direct3D 9's fixed function has no bicubic filter; it needs a pixel shader. From sh3.exe it
would be a post-scale pass: render the UI at L into a render-target texture (Kernel's exported
`sCamera::SetRenderTarget`, `sTextureManager::AddTexture`) and draw that texture over the screen with a
bicubic `ps_2_0` shader (Kernel's exported `sPixelShader`). It is feasible without Kernel changes in
principle, but the menu pass draws the 3D scene inside it (`PageGame::Draw` calls `DrawMuseum`), so the
pass would have to be split into a 3D part on the back buffer and a UI part in a transparent target with
correct alpha, and `SetRenderTarget` swaps the engine's screen size while it is active. That is a large,
risky change; it is left for later (together with the font lookup by scale).

### Field of view and reticle calibration

**Where the FOV comes from.** Each camera of `data/Library/Cameras.dat` has a `CameraParams` controller
(CameraBehavior.act): `AngularAngle` is the **horizontal** field of view in degrees
(`CCameraParams::Apply`: `sx = tan(angle / 2)`), `Viewport` its window as screen fractions (applied by
`CCameraParams::ApplyViewport` when sh3.exe sends query `0xce48e02a` 1, restored by `0xce48e02a` 0), and
`Optical` (periscopes, UZO, binoculars, guns) divides the FOV by the zoom. sh3.exe re-applies the
fractions and `sx` every frame in `CGameSim::DrawMuseum`. The vertical FOV follows from the viewport's
pixel aspect (`SetParameters`, Inv. 3). Nothing in sh3.exe changes the FOV.

**Stock vs GWX** (read from both Cameras.dat files; fractions as Left-Right x Bottom-Top):

| Camera (type) | stock FOV, viewport (pixels at 1024 x 768) | GWX FOV, viewport (pixels at 1920 x 1080) |
|---|---|---|
| Periscope (2), ObsPeriscope (27) | 57.265, 0.0654-0.6416 x 0.1732-0.9414 (590 x 590); zoom 1.5 / 6 (obs: 1 / 4) | 50.75, 0.1198-0.5698 x 0.1352-0.9352 (864 x 864); zoom 1.5 / 6 |
| UZO (18) | 57.265, 0.0371-0.7207 x 0.2604-0.8333 (700 x 440); zoom 7 | 50.75, the periscope's square (864 x 864); zoom 7.1 |
| Binocular (6) | 91.8, 0.0313-0.9688 x 0.1875-0.9505 (960 x 586); zoom 7 | 50.75, the periscope's square; zoom 8 |
| DeckGunZoom (17) | 75, full screen; zoom 1 / 2 | 95, the periscope's square; zoom 1 / 5 |
| Museum (26) | 75, 0.0117-0.9883 x 0.3906-0.9896 | 72, 0.0026-0.9974 x 0.3843-0.9954 |
| all other views | 75, full screen | 72, full screen (FarDistance 22000 instead of 10000) |

GWX's reticles (its `menu_1024_768.ini` at 1920 x 1080 and the periscope scale sh3.exe draws) are
calibrated for GWX's FOV and its 1920 x 1080 viewports, exactly as the stock ones are for the stock data
at 1024 x 768.

**The rule** (`mod::ComputeView`, applied in `DrawMuseum` and mirrored by `MOD_VIEW_ENTER_LAYOUT`):

* A camera with a **partial viewport** is a calibrated view: every partial viewport in both data sets is
  framed by layout artwork (scope, UZO and binocular masks, GWX's gun sight, the museum and event-camera
  windows). Its projection is the one the data defines **at the layout size**, carried through the same
  transform as the 2D overlay: Stretch keeps the fractions and multiplies `sy` by `ty / tx` (the 3D
  picture is stretched exactly like the reticle); Fit maps the fractions into the layout box. Hor+ never
  applies. So an angle lands on the same screen point in the 3D picture and on the reticle.
* A **full-screen** view keeps the whole screen in every mode with its natural aspect (the data's
  horizontal FOV); with `FOVMode=HorPlus` its `sx` grows by `(Sw/Sh) / (Lw/Lh)`, so its vertical FOV is
  the one it has at the layout size.
* The remap is kept apart from the logical values (the last applied view is remembered; the plugins'
  `sx` is restored at the end of `DrawMuseum`), so it never compounds from frame to frame or into the
  zoom.

**Proof** (`test_mod_calc.cpp`, `TestCalibration`): the engine's `SetParameters` + `ProjectToViewport`
re-implemented from Kernel's source; for the stock periscope, UZO, binoculars and museum (1024 x 768) and
GWX's periscope / UZO and gun sight (1920 x 1080), three zoom levels, Stretch and Fit, Vanilla and
HorPlus, screens 1920x1080, 2560x1440, 3840x2160, 1280x1024, 1024x768, 1600x1200, 2560x1080, and a 13 x
13 angle grid: the screen point of the rendered projection equals the layout-size projection carried
through the UI transform to 0.02 px (within one pixel with the engine's integer viewports), and the
overlay code's own projection in layout pixels lands there too. With `UILayoutSize=1920,1080` at 1920 x
1080 the applied view is GWX's data unchanged (`TestFullScreenViews`).

### Audit: 2D drawing outside the menu pass

* sh3.exe, during the 3D pass (`DrawMuseum`): SunHalo (projects and draws with the 3D camera's own
  mapping: consistent at any size), the underwater gradient and the fade quad (the viewport's own
  pixels), the stats overlay (debug). No change needed.
* sh3.exe after the menu pass: the FPS counter in `DoFrame` (debug, screen pixels).
* sh3.exe loading pages: their own cameras, now in the loading-screen mapping (`MOD_UI_FORCE`).
* Plugins (not rebuilt; screen pixels): MenuEdit (the menu editor overlay, drawn before the UI
  mapping), CameraBehavior `AxisRender` (debug) and `ReportCamera`'s letterbox (computed from the real
  screen: fine), LipsSync `EyeBall` (reads `sInput::mouseX/Y`, now layout pixels: the eyes follow a
  slightly different point), SH3Controllers `RadarView` (to check in the game), EnvSim (clouds, sun,
  wakes) and Particles (3D pass: fine).

### Antialiasing (A4: MSAA in our Kernel.dll)

Implemented 2026-11-21 (option A4, now that Kernel.dll builds from source). `[Display] AntiAliasing` = 0
(off) or 2..16 samples; shipped file 4, no file 0. It needs **our** Kernel.dll
(`re/tools/build_kernel.py`); the original has no such export and the game then runs without AA (logged).
Verification: [KERNEL_ASSESSMENT.md section 11](../dll-rebuild/KERNEL_ASSESSMENT.md#11-multisample-antialiasing-msaa-2026-11-21).

**Why not Kernel's own `SetAntiAliasing`.** It multisamples the swap chain: `Init3DEngine` then uses
DISCARD without a lockable back buffer. That breaks three things, not two. (1) `PresentFrame` passes
rectangles to `Present`, which DISCARD does not allow. (2) The F11 screenshot and the sequence capture
(`GetScreenPixels`) lock the back buffer. They do it *after* `Present`: F11 is handled in the message
pump, the capture after `Idle`. With COPY the back buffer still holds the frame just shown. With DISCARD
its contents after `Present` are undefined, so even a resolve at that point would save garbage.
(3) sh3.exe does not redraw every pixel each frame, for example outside the 3D viewports. COPY keeps the
old pixels. DISCARD would show garbage there.

**Design: a multisampled main render target.** The swap chain stays as `Init3DEngine` creates it: COPY,
lockable back buffer, `Present` with its rectangles, `PresentParams` unchanged. The game renders into a
multisampled render target of the back buffer's size and format, with a multisampled depth-stencil
surface in the auto depth format. Before each `Present` that target is resolved into the back buffer
(`StretchRect`, same size, `D3DTEXF_NONE`). Present, the windowed / borderless / GWX-wrapper rectangle
cases, the screenshots and the kept pixels therefore behave exactly as without AA. Each frame costs one
resolve, the same cost the driver pays for a multisampled swap chain. Memory: the target, its depth
surface and the idle auto depth buffer (at 1080p 4x, about 66 MB extra).

* **Selection.** The highest count `n <= AntiAliasing` for which `CheckDeviceMultiSampleType` accepts
  both the back-buffer format and the depth-stencil format (with `PresentParams.Windowed`, as created).
  If the surfaces cannot be created at `n`, the next lower supported count is tried; if none works, AA
  is off. Quality level 0 (the export takes a quality; it is clamped to the levels both formats offer).
* **When.** sh3.exe calls `SetMultiSampling(n, 0)` in `Mod_ReadVideoConfig`, before `Init3DEngine`.
  Kernel creates the target at the end of the first frame (`PresentFrame`), after a successful `Reset`,
  and after any frame in which that was not possible (a lost device). `SH3Modernization.log` records the
  request and, at the first menu pass, the count that is in use.

**Every path that touches the back buffer or the depth buffer:**

| Path | With AA |
|---|---|
| `PresentFrame` 0x100115c0 | `MS_PRESENT`: resolve, then the unchanged `Present(&src, &dst)`; creates the target on the first frame |
| `ResetDevice` 0x10011350 (lost device, `SetSwapInterval`) | `MS_BEFORE_RESET` gives the device its own back buffer and depth surface again and releases ours (Reset needs every default-pool surface released); `MS_AFTER_RESET` creates them again |
| `Close3DEngine` | `MS_CLOSE` releases them before the device |
| `sCamera::SetRenderTarget` / `ReleaseRenderTarget` (post effect, water reflection, interior screens, LOD and radar targets of the plugins) | unchanged: `GetRenderTarget` / `GetDepthStencilSurface` save *our* target and depth surface. The texture gets its own non-multisampled depth surface, or none, and ours are restored afterwards. A multisampled depth surface is never paired with a texture target. |
| `GrabScreen` (DataFormat 3 screen copies: sh3.exe's `SunBackBuffer`) | `MS_GRAB_SOURCE`: without a texture target, the source is the multisampled target, not the back buffer (which holds the last frame). A same-size, unfiltered `StretchRect` from a multisampled render target into a plain render-target texture is a resolve. |
| `GetScreenPixels` (F11, sequence capture) | unchanged: it locks the lockable back buffer, which holds the resolved frame just presented |
| `AddTexture`'s refusal of DataFormat 3 when `PresentParams.MultiSampleType` is set | never triggers (the swap chain is not multisampled). With Kernel's own `SetAntiAliasing` it would return NULL, and sh3.exe's `CSunHalo` would crash on it. |
| occlusion queries (`CSunHalo::Update`: 32 x 32 x 3 pixels) | some drivers count samples on a multisampled target, so while a query counts (`MS_QUERY_BEGIN` to `MS_QUERY_RESULT`) its quads are drawn into the device's own back buffer, which is not multisampled. The next resolve overwrites what they leave there. Until 2026-12-02 a test square measured the count per pixel and the results were divided by it. On one AMD card that was right at 4x, but at 8x the halo came out much brighter than without antialiasing. |
| `GetViewport`, the 2D mapping, every `PresentParams` reader | unchanged (`PresentParams` is not touched) |

**With AntiAliasing = 0, or the original Kernel.dll:** nothing is called. Each hook tests `MsRequest` /
`MsActive` first. The code of every other function in our DLL is unchanged (section 11 of the
assessment).

**Limits.** The render-to-texture passes are not antialiased: the post-effect target (water droplets,
blur), the reflections and the interior screens. MSAA smooths polygon edges only. Alpha-tested edges
(foliage, rigging, railings, cut-out masks) and texture detail are not smoothed. The post-effect target
stays 1024 x 1024, so with the post effect on, the screen shows that target's resolve, which was not
antialiased.

**Seen in play (2026-11-29, the user's AMD system, VS2022 build).** MSAA works: Kernel's state in a dump read
`MsActive` 4, status active. Through **DXVK** (D3D9 on Vulkan), the picture is plain 4x MSAA. Without DXVK, the AMD
driver's own settings (**Adaptive Multisampling** + **4x EQ**) had applied on top of the game's request, and looked
better in two ways:
* **Adaptive Multisampling** also smooths alpha-tested edges (the limit above), in effect supersampling those draws.
* **EQ (EQAA)** keeps 4 colour / depth samples but 8 coverage samples per pixel, so edge gradients have finer steps
  at about the cost of 4x.

Neither driver feature reaches the game through DXVK. Parked by the user; ideas for later (stage 4 renderer, or an
option after stage 3a's proof, default for the user to decide):
* **Alpha-to-coverage** while alpha testing is on, through the vendor render-state values (NVIDIA
  `D3DRS_ADAPTIVETESS_Y = 'ATOC'`, AMD `D3DRS_POINTSIZE = 'A2M1'`). Which of them DXVK honours: to be checked.
* **The quality level.** `SetMultiSampling(samples, quality)` already takes one; sh3.exe passes 0. On native D3D9
  the drivers may map quality levels to EQAA (AMD) or CSAA (NVIDIA) modes: unverified. As far as we know, DXVK
  reports one quality level per sample count, so the key would do nothing there.
* With DXVK, `AntiAliasing=8` is the nearest match to 4x EQ.
* Supersampling the alpha-tested draws, closest to Adaptive: a renderer-stage job.

### What remains

* In-game testing ([RESOLUTION.md](RESOLUTION.md#8-what-to-test-first-play)).
* AA: in-game test (above); bicubic / sharper text (a post-scale shader pass or a font lookup by scale); `Anchored`
  mode; a resolution list on the options page; the post-effect target sized from S.
* The plugins' own drawing and mouse use (audit above), when those plugins are rebuilt.
* Pick in a calibrated (partial) view uses the full-screen projection outside the bracket, as in
  sh3.exe 1.4b.
