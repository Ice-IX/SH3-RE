# Native resolution and UI scaling: user guide

This is for the **modernization build** of `sh3.exe` (branch `SH3-Premodernization`). That build can run
Silent Hunter III at any resolution and scale the whole interface to it. It needs no `d3d9.dll`
wrapper. How it works and why: [RESOLUTION_DESIGN.md](RESOLUTION_DESIGN.md). How to build it:
[../BUILDING.md](../BUILDING.md#usage).

**Status: built and checked, not yet tested in the game.** Use it only on a copy of your game folder.

## 1. Installation

1. Copy the built `sh3.exe` **and `communitypatches.ini`**, with the DLLs / `.act` files of the same output
   folder, into a copy of your game folder ([BUILDING.md](../BUILDING.md#usage)):
   * `build.cmd -Mode mod` (`build\sh3exe_mod\`): the modernization alone, for the stock or
     Steam game;
   * `build.cmd` / `-Mode cp+mod` (`build\sh3exe_cp_mod\`, the default): the modernization plus the community
     patches, for GWX (our six plugins replace GWX's patched ones).
2. **Remove GWX's `d3d9.dll` and `d3d9.ini`** from the game folder. The wrapper forces its own
   back-buffer size and rescales the loading screens itself, and it would fight this build. If the
   wrapper is still there, the game writes a warning into `SH3Modernization.log` (see 5).
3. Edit the `[Display]` section of `communitypatches.ini` (section 3) and start the game.

## 2. Where the settings are

All display settings are in the section **`[Display]` of `communitypatches.ini`**, next to `sh3.exe`.
Mod makers can ship their own file with their own defaults.

* **No `communitypatches.ini`**: the game runs as sh3.exe 1.4b: 1024 x 768, full screen or windowed as
  the game's own main.cfg `FullScreen` setting says (the video options page), no scaling.
* **The file is present**: each `[Display]` key it has is used; **a missing key takes GWX's value** (the
  value written in the shipped file).
* `[Display]` is **independent of `[General] Enabled`**: the resolution also works with the community
  patches switched off. The MOD-only exe reads `[Display]` and nothing else from the file.

main.cfg is not changed by this build. Its own `FullScreen` key still decides the window mode when
`WindowMode=Auto` (and when there is no communitypatches.ini).

## 3. The keys

| Key | Values | Shipped (GWX) | Vanilla (no file) | Meaning |
|---|---|---|---|---|
| `Width`, `Height` | pixels, or `0` for the desktop size | `1920`, `1080` | `1024`, `768` | The screen (back-buffer) size. Limits: 640 x 480 to 7680 x 4320. A `Windowed` window cannot be larger than the desktop. |
| `WindowMode` | `Borderless`, `Fullscreen`, `Windowed`, `Auto` | `Borderless` | `Auto` | `Borderless` (recommended): a window without a frame over the whole screen; when `Width` x `Height` differs from the desktop, the display mode is switched to that size while the game runs (it stays switched after alt-tab or minimising, so returning to the game is instant; quitting restores the desktop, and Windows also restores it if the game ends abnormally); a size the monitor does not offer falls back to the desktop size; `0`, `0` = the desktop, no mode change. `Fullscreen`: exclusive, the display mode changes; a size the monitor does not offer falls back to the desktop size. `Windowed`: a normal window. `Auto`: main.cfg's `FullScreen` decides. |
| `RefreshRate` | Hz, `0` = default | `0` | `0` | Exclusive full screen only. It is applied to the display mode before the 3D engine starts; whether Direct3D keeps it depends on the driver (the engine itself asks for the default rate). |
| `UIScaleMode` | `Stretch`, `Fit`, `Native` | `Stretch` | `Stretch` | `Stretch`: the interface fills the whole screen; a 4:3 interface on a 16:9 screen gets wider. `Fit`: the interface keeps its proportions and is centred, with black bars; full-screen 3D views still fill the whole screen. `Native`: no scaling; the interface must be made for exactly this screen size (`menu_<W>_<H>.ini`). |
| `UILayoutSize` | `W,H` | `1920,1080` | `1024,768` | The size the interface (`data\Menu\menu_1024_768.ini`, whatever its name) was made for. Stock and Steam: `1024,768`. GWX: `1920,1080`. |
| `LoadingLayoutSize` | `W,H` | `1024,768` | `1024,768` | The size the loading screens (`data\Menu\Loading` pictures, the route and end-zone points of the missions' `media.cfg`) were made for. GWX and most mods still have 1024 x 768 loading screens; a mod with full-resolution loading screens sets its own size. |
| `EventCameraLayoutSize` | `W,H` or `Auto` | `1024,768` | `Auto` | The size the event camera window (the small picture-in-picture view) is laid out for: the game divides the view's position in the menu file by it. GWX made its window while the game ran at 1024 x 768 under its wrapper, so it needs `1024,768`. `Auto` uses the size the loaded menu file is named for (`menu_1920_1080.ini`: 1920 x 1080; the stock `menu_1024_768.ini`: 1024 x 768). A mod whose menus are reworked for its layout size sets that size here (or `Auto` with a menu file named for it). |
| `UIFilter` | `Linear`, `Point` | `Linear` | `Linear` | How the scaled interface is sampled: `Linear` smooth (bilinear), `Point` sharp, blocky pixels. Only used when the interface is scaled. |
| `FOVMode` | `Vanilla`, `HorPlus` | `Vanilla` | `Vanilla` | `HorPlus` widens the horizontal field of view of the **free, full-screen** cameras on screens wider than `UILayoutSize`, so the vertical view stays. It never changes the periscopes, UZO, binoculars or any other view with a reticle (see 6). |
| `AntiAliasing` | `0`, or `2` .. `16` | `4` | `0` | Multisample antialiasing (MSAA): smooth polygon edges. `0` = off. Otherwise this is the number of samples per pixel (2, 4 and 8 are usual); any other value (`1`, negative, above `16`) keeps the shipped `4`. The game uses the highest count your graphics card offers up to this value. **Needs the Kernel.dll built by this project** (see 7a). With the original or GWX's Kernel.dll, the game runs without antialiasing and says so in the log. |
| `SunHaloBrightness` | `0` .. `16` | `4` | `1` | Brightness of the glow around the sun (a negative value keeps the shipped `4`, above `16` gives `16`). `1` = what the game's data asks for; `4` = the original game's look on an AMD card with its own Direct3D driver. |

Invalid values keep the shipped (GWX) value; out-of-range numbers are clamped, except `AntiAliasing` and a
negative `SunHaloBrightness`, which keep the shipped value (an `AntiAliasing` of `1`, below `0` or above `16`; a
`SunHaloBrightness` above `16` gives `16`); both are written into the log.

## 4. Examples

GWX at 1080p (its 1080p interface unscaled, its 1024 x 768 loading screens stretched to the screen): the
shipped file as it is.

GWX on a 1440p monitor (16:9: Stretch and Fit give the same interface, scaled 1.33x):

```
[Display]
Width=2560
Height=1440
UILayoutSize=1920,1080
LoadingLayoutSize=1024,768
```

GWX at 4K: `Width=3840`, `Height=2160` (the interface scaled 2x).

Stock or Steam game on a 1080p monitor, the stock interface stretched to the screen:

```
[Display]
Width=1920
Height=1080
WindowMode=Borderless
UIScaleMode=Stretch
UILayoutSize=1024,768
LoadingLayoutSize=1024,768
```

The same with the stock interface undistorted (black bars left and right): `UIScaleMode=Fit`.
Stock at 4K: `Width=3840`, `Height=2160`, `UILayoutSize=1024,768`, `UIScaleMode=Fit` (2.8x, bars at the
sides). The desktop size whatever it is: `Width=0`, `Height=0`.

Back to vanilla: delete `communitypatches.ini` (or, with the community patches wanted, set `Width=1024`,
`Height=768`, `WindowMode=Auto`, `UILayoutSize=1024,768`, `LoadingLayoutSize=1024,768`).

## 5. The log file

Each start with a communitypatches.ini writes `SH3Modernization.log` in the game folder: the requested
and the real screen size, the window mode, the scale of the menus and of the loading screens, invalid
values that were corrected, and warnings (a `d3d9.dll` in the game folder; a back buffer whose size
differs from the one requested).

If a `d3d9.dll` wrapper resizes the back buffer while `[Display]` asks for 1024 x 768 with a 1024 x 768
layout, the game behaves exactly as sh3.exe 1.4b does with that wrapper (no scaling of its own). With any
other setting the real back-buffer size is used, so the interface and the mouse stay together, but the
wrapper's own loading-screen stretch then comes on top: remove the wrapper.

## 6. Periscope, UZO, binoculars, gun sight: the calibration

The scope pictures and their reticles stay calibrated at every resolution and in both scale modes: an
angle in the 3D picture falls on the same reticle mark as in the original game. The view the camera data
defines (its field of view and its window on the screen, `data\Library\Cameras.dat`) is projected as it
would be at `UILayoutSize` and then scaled exactly like the reticle artwork. With `Stretch` on a screen
of another shape the scope picture is stretched together with its reticle; with `Fit` both keep their
proportions. `FOVMode=HorPlus` never applies to these views. GWX's own fields of view (50.75 degrees on
the scopes, 95 on the gun sight, 72 for the free cameras) are used as GWX defines them; with
`UILayoutSize=1920,1080` the result at 1920 x 1080 is exactly GWX's. Details:
[RESOLUTION_DESIGN.md](RESOLUTION_DESIGN.md#field-of-view-and-reticle-calibration).

## 7. Known limitations

* **Scaled text and bitmaps** are filtered (`UIFilter=Linear`): smooth but softer the more they are
  enlarged (the stock 1024 x 768 interface at 4K is enlarged 2.8 times). There is no sharper filter
  (bicubic, or fonts made for the size) yet. GWX's 1080p interface looks much better at 1440p and 4K
  than the stock one. With `Linear`, a texture that packs its pictures edge to edge (some interface
  bitmaps) can show a faint seam of the neighbouring picture at the edges; `UIFilter=Point` avoids it.
* **Antialiasing** (see 7a) does not smooth everything. It does not apply to the render-to-texture
  pictures: the post effects (water droplets on the lens, blur), the reflections and the interior
  screens. While the post effect is active, the 3D picture itself is drawn into such a texture. Edges
  cut out of textures by transparency (foliage, rigging, railings, masks) stay jagged: MSAA only smooths
  polygon edges.
* **Plugins** that draw on the screen or read the mouse themselves are not rebuilt and still work in
  screen pixels: the menu editor (`MenuEdit`), CameraBehavior's axis display (a debug aid), the eye
  movement of the crew faces that follows the mouse (LipsSync), and possibly the radar screen of
  SH3Controllers. Effects drawn inside the 3D picture (sun glare, particles, clouds) are not affected.
* The post-processing render target stays 1024 x 1024, so the post effect loses detail above 1024 lines
  (as with the wrapper).
* In `Fit` mode the part of a full-screen 3D view that lies in the bars has no interface over it.
* Mods that patch `sh3.exe` by file offset do not apply to a rebuilt exe.
* The sequence capture (`sh3.exe /800` etc.) ignores `[Display]`.

## 7a. Antialiasing (MSAA)

1. Build our Kernel.dll: `python re\tools\build_kernel.py build\kernel_msaa1`
   ([../dll-rebuild/KERNEL_TEST.md](../dll-rebuild/KERNEL_TEST.md) explains the build and the installation).
2. Copy its `Kernel.dll` (and the toolchain's `msvcr71.dll`, if the game folder lacks it) into the copy
   of your game folder, together with the modernization `sh3.exe` and `communitypatches.ini`.
3. Set `AntiAliasing=4` (the shipped value). Use `2` for slow cards, `8` for fast ones, `0` to turn it off.

The log (`SH3Modernization.log`) shows the request and then the count in use, for example
`AntiAliasing: 4 x multisampling active (requested 4, ...)`. If the card offers fewer samples, the next
lower count is used. If it offers none for the screen format, the log says `off`. With the original
Kernel.dll the log says `unavailable with this Kernel.dll`.

**Cost.** MSAA costs graphics memory (at 1920 x 1080 with 4x, about 66 MB) and fill rate. At 4K, or with
8x and more, expect a lower frame rate on older cards. It works the same in every window mode, and
screenshots (F11) are antialiased too.

## 8. What to test (first play)

1. Without communitypatches.ini (MOD-only exe): exactly the vanilla game.
2. The shipped file with GWX: main menu, options, career pages, the loading screen (map, the red
   progress route near the bottom, end marker: 1024 x 768 layout stretched to the screen), the in-game pages (navigation and attack map, crew,
   captain's log); fonts and bitmaps smooth, not blocky.
3. Mouse: clicks land on the buttons; tooltips stay on screen; selecting a crew member in the interior
   and a ship in the external view.
4. Periscope, UZO, binoculars, deck gun: the stadimeter, the bearing ticks and the target marker
   agree with the 3D picture at every zoom step; repeat with `UIScaleMode=Fit` and at another size.
5. The event camera window and the museum.
6. `WindowMode=Fullscreen` and `Windowed`; `FOVMode=HorPlus` on the free and bridge cameras;
   `UIFilter=Point`.
7. `Borderless` with a size other than the desktop's: the display switches to it at start; after
   alt-tab the display stays at the game's size (other windows appear at that size) and returning
   to the game shows it at once; after quitting the desktop resolution is back.
8. Antialiasing with our Kernel.dll: the checklist in
   [../dll-rebuild/KERNEL_TEST.md](../dll-rebuild/KERNEL_TEST.md#6-antialiasing-msaa-checklist).
