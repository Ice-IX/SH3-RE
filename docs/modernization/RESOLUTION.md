# Native resolution and UI scaling: user guide

This is for the **modernization build** of `sh3.exe` (branch `SH3-Modernization`). That build can run
Silent Hunter III at any resolution and scale the whole interface to it. It needs no `d3d9.dll`
wrapper. How it works and why: [RESOLUTION_DESIGN.md](RESOLUTION_DESIGN.md). How to build it:
[../BUILDING.md](../BUILDING.md#modernization-build-branch-sh3-modernization).

**Status: built and checked, not yet tested in the game.** Use it only on a copy of your game folder.

## 1. Installation

1. Copy the built `sh3.exe` into a copy of your game folder:
   * `mod_build1\sh3.exe` is the modernization alone, for the stock or Steam game;
   * `mod_cp_build1\sh3.exe` is the modernization plus the community patches, for GWX. Copy its
     `communitypatches.ini` next to it as well.
2. **Remove GWX's `d3d9.dll` and `d3d9.ini`** from the game folder. The wrapper forces its own
   back-buffer size and rescales the loading screens itself, and it would fight this build. If the
   wrapper is still there, the game writes a warning into `SH3Modernization.log` (see 4).
3. Start the game once. On that first start the game adds the new keys to your `main.cfg` (see 2), with
   values that keep the game exactly as it was: 1024 x 768, your current full-screen setting, no
   scaling.
4. Quit, edit `main.cfg` (section 3), and start again.

## 2. Where main.cfg is

The game reads the copy in your Documents folder, not the one in the game folder:

* stock and Steam: `%USERPROFILE%\Documents\SH3\data\cfg\main.cfg`
* GWX (its FileManager.dll uses the folder name `KC`): `%USERPROFILE%\Documents\KC\data\cfg\main.cfg`

If Documents is redirected (for example to OneDrive), the file is in the redirected folder.

## 3. The keys (section `[VIDEO]`)

| Key | Values | Written on the first start | Meaning |
|---|---|---|---|
| `Width`, `Height` | pixels, or `0` for the desktop size | `1024`, `768` | The screen (back-buffer) size. Limits: 640 x 480 to 7680 x 4320. A window cannot be larger than the desktop. |
| `WindowMode` | `Auto`, `Borderless`, `Fullscreen`, `Windowed` | `Auto` | `Auto` follows the old `FullScreen` key (Yes = exclusive full screen, No = a window). **`Borderless` is recommended** with a custom resolution: a window without a frame, no display-mode change. `Fullscreen` changes the display mode; a size the monitor does not offer falls back to the desktop size. |
| `RefreshRate` | Hz, `0` = default | `0` | Exclusive full screen only. It is applied to the display mode before the 3D engine starts. Whether Direct3D keeps it depends on the driver (the engine itself always asks for the default rate). |
| `UIScaleMode` | `Stretch`, `Fit`, `Native` | `Stretch` | `Stretch`: the interface fills the whole screen; a 4:3 interface on a 16:9 screen gets wider. `Fit`: the interface keeps its proportions and is centred, with black bars on the sides (or at the top and bottom); full-screen 3D views still fill the whole screen. `Native`: no scaling; the interface must be authored for exactly this screen size (`menu_<W>_<H>.ini`). |
| `UILayoutSize` | `W,H` | `1024,768` | The size the interface (`data\Menu\menu_1024_768.ini`) was made for. Stock and Steam: `1024,768`. **GWX: `1920,1080`** (GWX's file keeps the name `menu_1024_768.ini` but is laid out for 1920 x 1080). |
| `FOVMode` | `Vanilla`, `HorPlus` | `Vanilla` | `HorPlus` widens the horizontal field of view of the **free, full-screen** cameras on screens wider than the interface, so the vertical view stays what the interface size gives. It never changes the periscopes, the UZO, the binoculars or any other view with a reticle (see 6). |
| `AntiAliasing` | `0` | `0` | Reserved. Not implemented yet (see 7). |

The old `Resolution` key (it says `1024 x 800` in every shipped file) is still not read. `FullScreen`,
`Synchronized` and the other old keys work as before. The video options page keeps working: when it
saves `main.cfg`, it writes every key it has in memory, so the new keys are kept (and the game adds any
missing one again at the next start).

## 4. Examples

Stock or Steam game, 1080p monitor, the stock interface stretched to the screen:

```
[VIDEO]
Width=0
Height=0
WindowMode=Borderless
UIScaleMode=Stretch
UILayoutSize=1024,768
```

The same, with the stock interface undistorted (black bars left and right):

```
UIScaleMode=Fit
```

GWX at 1080p (its 1080p interface, nothing scaled):

```
[VIDEO]
Width=1920
Height=1080
WindowMode=Borderless
UIScaleMode=Stretch
UILayoutSize=1920,1080
```

GWX's interface on a 1440p monitor (16:9, so Stretch and Fit give the same picture, scaled 1.33x):

```
Width=2560
Height=1440
WindowMode=Borderless
UILayoutSize=1920,1080
```

4K (3840 x 2160) with GWX's interface: as above with `Width=3840`, `Height=2160` (scale 2x). With the
stock interface: `UILayoutSize=1024,768` and `UIScaleMode=Fit` (scale 2.8x, bars at the sides).

Back to vanilla: `Width=1024`, `Height=768`, `WindowMode=Auto`, `UIScaleMode=Stretch`,
`UILayoutSize=1024,768`, `FOVMode=Vanilla`.

## 5. The log file

Each start writes `SH3Modernization.log` in the game folder: the requested and the real screen size,
the window mode, the scale, invalid values that were corrected, and warnings (a `d3d9.dll` in the game
folder; a back buffer whose size differs from the one requested).

If a `d3d9.dll` wrapper resizes the back buffer while all keys are at their first-start values, the game
behaves exactly as sh3.exe 1.4b does with that wrapper (no scaling of its own). With any other setting
the real back-buffer size is used, so the interface and the mouse stay together, but the wrapper's own
loading-screen stretch then comes on top: remove the wrapper.

## 6. Periscope, UZO, binoculars, gun sight: the calibration

The scope pictures and their reticles stay calibrated at every resolution and in both scale modes: an
angle in the 3D picture falls on the same reticle mark as in the original game. The view the camera data
defines (its field of view and its window on the screen, `data\Library\Cameras.dat`) is projected as it
would be at the interface size and then scaled exactly like the reticle artwork. With `Stretch` on a
screen of another shape the scope picture is stretched together with its reticle; with `Fit` both keep
their proportions. `FOVMode=HorPlus` never applies to these views. GWX's own field of view (50.75
degrees on the scopes, 95 on the gun sight, 72 for the free cameras) is used as GWX defines it; with
`UILayoutSize=1920,1080` the result at 1920 x 1080 is exactly GWX's. Details:
[RESOLUTION_DESIGN.md](RESOLUTION_DESIGN.md#field-of-view-and-reticle-calibration).

## 7. Known limitations

* **Text and interface bitmaps are scaled with filtering**, so they get softer the more they are
  enlarged (the stock 1024 x 768 interface at 4K is enlarged 2.8 times). GWX's 1080p interface looks much
  better at 1440p and 4K than the stock one.
* **Antialiasing** is not available yet. Real multisampling needs changes inside Kernel.dll (its frame
  presentation and its screenshot read-back); it waits for the Kernel reconstruction.
* **Plugins** that draw on the screen or read the mouse themselves are not rebuilt and still work in
  screen pixels: the menu editor (`MenuEdit`), CameraBehavior's axis display (a debug aid), the eye
  movement of the crew faces that follows the mouse (LipsSync), and possibly the radar screen of
  SH3Controllers. Effects drawn inside the 3D picture (sun glare, particles, clouds) are not affected.
* The post-processing render target stays 1024 x 1024, so the post effect loses detail above 1024 lines
  (as with the wrapper).
* In `Fit` mode the part of a full-screen 3D view that lies in the bars has no interface over it.
* Mods that patch `sh3.exe` by file offset do not apply to a rebuilt exe.
* The sequence capture (`sh3.exe /800` etc.) ignores these keys.

## 8. What to test (first play)

1. Start with the first-start values: the game must look and behave exactly as before; `main.cfg` now
   has the new keys, everything else in it unchanged.
2. Set a custom size with `Borderless`: main menu, options, career pages, the loading screen (map,
   route, end marker), the in-game pages (navigation map, attack map, crew, captain's log).
3. Mouse: clicks land on the buttons; tooltips stay on screen; selecting a crew member in the interior
   and a ship in the external view.
4. Periscope, UZO, binoculars, deck gun: the stadimeter, the bearing ticks and the target marker
   agree with the 3D picture at every zoom step; repeat with `Fit`.
5. The event camera window and the museum.
6. `Fullscreen` and `Windowed` modes; `FOVMode=HorPlus` on the free and bridge cameras.
