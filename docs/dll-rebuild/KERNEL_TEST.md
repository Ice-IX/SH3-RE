# Trying the rebuilt Kernel.dll in the game

Kernel.dll is Silent Hunter III's 3D engine core (scene graph, rendering, textures, lights, cameras, the
key-framed animation controllers, the scene loader). The from-source build is checked against the original
at the interface level and function by function (every function byte-identical or proven functionally equal,
[KERNEL_ASSESSMENT.md](KERNEL_ASSESSMENT.md) sections 9 and 10). This page says how to try it without
risking your installation.

**History.** The first game test (build 2, 2026-11-20) crashed at startup: `InitRenderStates` read the
texture manager's stage slots through a pointer instead of in place (an access violation inside our
Kernel.dll before the first frame). It is fixed, the verification tools now also compare every memory read
(the check that would have caught it), and every function was re-verified that way (KERNEL_ASSESSMENT.md
section 10). Use **build 3** or later. Build 3 was tested in the game and works. Since 2026-11-21 the
build also offers **multisample antialiasing** for the modernization sh3.exe
(`build\kernel_msaa1`, [section 6](#6-antialiasing-msaa-checklist)). Without a request from sh3.exe it
behaves like build 3.

## 1. Build it

`build.cmd` builds it (since 2026-11-21), together with `sh3.exe`, in the default mode `cp+mod` and in
`cp` / `mod`:

```
build.cmd -SkipSetup -GameExe "C:\Games\Silent Hunter III\sh3.exe"
```

The output folder (`build\sh3exe_cp_mod\` by default) then holds `sh3.exe`, `communitypatches.ini`,
`Kernel.dll` and `Kernel.map` (since the end of stage 1 also the other 26 DLLs / plugins, unless `-NoDlls`:
[BUILDING.md](../BUILDING.md#the-other-dlls-and-plugins); to try only `Kernel.dll`, copy just that one).
The build itself runs in its `kernel\` subfolder, which also has
`check.json`. The script stops with an error if the Kernel check against the `Kernel.dll` next to
`-GameExe` (or `-KernelOriginal <file>`) fails. It always uses the free layout (since 2026-11-27; the GWX
collision layout of [section 7](#7-gwx-collision-damage-check) is on tag v1.3), and `-NoKernel` leaves it out. The DirectX 9.0a SDK
is needed: [BUILDING.md](../BUILDING.md), "Installers".

By hand, with the environment of [BUILDING.md](../BUILDING.md), "Kernel.dll from source":

```
python re\tools\build_kernel.py build\kernel_build3
```

Exit 0 and `PASS: 0 failure(s)` at the end mean it linked and every interface check passed. The result is
`build\kernel_build3\Kernel.dll`.

## 2. Install it into a COPY of the game folder

Never replace the file in your real installation.

1. Copy the whole game folder (for example `C:\Games\Silent Hunter III` to `D:\SH3-test`). Your saved
   careers live in `Documents\SH3`, not in the game folder; **back that folder up as well** before you save
   or load in the test copy (a crash during a save could damage a save game).
2. In the copy, rename the original `Kernel.dll` to `Kernel.dll.orig` (keep it: that is your way back).
3. Copy our `Kernel.dll` (from the `build.cmd` output folder, or `build\kernel_build3\`) into the copy's
   game folder.
4. Our Kernel.dll imports `MSVCR71.dll`, as the original does (checked by the build: its imports equal the
   original's). The game folder ships `msvcr71.dll`, so nothing else is needed.
5. Start the copy's `sh3.exe` as you normally start the game.

To go back: delete our `Kernel.dll` and rename `Kernel.dll.orig` to `Kernel.dll`.

### Combining it with our sh3.exe builds

Our `sh3.exe` builds (`build\sh3exe\sh3.exe`, the byte-identical 1.4b; or `build\sh3exe_cp_mod\sh3.exe`
with `communitypatches.ini` next to it) and our `Kernel.dll` can be combined: sh3.exe imports Kernel's
functions by name, and our Kernel.dll exports the same 637 names with the same ordinals and the same class
layouts. Copy both into the same test copy (keep `sh3.exe.orig` and `Kernel.dll.orig`). Try each one alone
first, then the two together, so a problem can be traced to one of them.

### GWX

With GWX's patched plugins, **H.sie's collision-damage fix did not apply with builds 1-3 and
`kernel_msaa1`**: the patched SH3Collisions.act recognises a return address inside the original Kernel's
`sObject::Action`, and those builds place functions at other addresses. Nothing crashes; collisions simply
behave as in unpatched GWX. **Since 2026-11-21 (`build\kernel_msaa2`) a TEMPORARY layout device restores
it**, together with our community-patch sh3.exe from `build\cp_mod_msaa2` or later (both are needed: see
[section 7](#7-gwx-collision-damage-check)). The clean fix will move into our own SH3Collisions.act.
Everything else of GWX should behave as usual.

## 3. What to try

Spend a few minutes in each, and do the same things once with the original Kernel.dll for comparison:

* **Menus**: the main menu, options (change resolution and graphics settings), the museum (3D ship and
  U-boat models: rotate and zoom them), the crew / barracks screens.
* **A single mission** (or the naval academy): start it, look around on the bridge, use time compression.
* **Views**: the periscope (raise / lower, zoom), the binoculars, the UZO, the free external camera, the
  map / navigation view, the bridge and the interior stations.
* **Water, sky and terrain**: daylight and night, rain / fog / storm if the mission has them, a harbour or a
  coast (terrain and buildings), the underwater view.
* **Combat**: fire a torpedo (the torpedo camera), hits, explosions, smoke and fire, sinking ships, the deck
  gun and flak, depth charges.
* **Career**: start a new career or load one (from the backup), go on patrol, return to base.
* **Save and load**: save during a patrol, load it again, load an older save.

## 4. What to watch for

* a crash or freeze (note what you were doing);
* missing or black / white / wrongly coloured textures, models in the wrong place or wrongly animated (the
  animation controllers: propellers, radar, flags, crew), wrong lighting (too dark, lights missing or
  flickering), missing shadows or reflections, wrong fog, water that looks different;
* text in the 3D views (labels, the built-in font) missing or garbled;
* anything that differs from the same scene with the original Kernel.dll;
* a slower frame rate than with the original.

## 5. Reporting a problem

Please give: what you did right before it, whether it also happens with the original Kernel.dll, which
sh3.exe you used (original, our 1.4b build, our community-patch build), GWX or not, and a screenshot for
visual problems.

For a **crash**:

1. Windows Event Viewer -> Windows Logs -> Application: the "Application Error" entry for sh3.exe names
   the faulting module (`Kernel.dll` or another) and the **offset**. Copy that entry.
2. A crash dump helps most: either let Windows Error Reporting keep one (registry key
   `HKLM\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps`, value `DumpType` = 2; dumps then
   appear in `%LOCALAPPDATA%\CrashDumps`), or, while the game hangs, Task Manager -> Details -> sh3.exe ->
   "Create dump file". Send the `.dmp` file together with our `Kernel.map`: next to `Kernel.dll` in the
   `build.cmd` output folder, or in `build\kernel_build3` (the map turns the offset into a function name).
   It must come from the same build as the `Kernel.dll` that crashed.
3. Also attach the build's `check.json` and the git commit you built from.

## 6. Antialiasing (MSAA) checklist

Use a test copy with **both** of these files, plus the shipped `communitypatches.ini`
(`AntiAliasing=4`):

* our `Kernel.dll` from `build\kernel_msaa1`;
* our modernization `sh3.exe` from `build\cp_mod_msaa1` (MOD + community patches, for GWX).

How it works and where it stops working: [../modernization/RESOLUTION.md](../modernization/RESOLUTION.md)
section 7a. After each start, read `SH3Modernization.log` in the game folder. Two lines matter:
`AntiAliasing=4: 4 samples requested`, then, after the first menu frame,
`AntiAliasing: N x multisampling active`.

1. **Log and look.** Main menu, then a career start. The log shows the count in use. In the 3D views, the
   edges of the ship hulls, masts and the horizon line are smooth, not stair-stepped. Compare with
   `AntiAliasing=0`, which must look exactly like build 3 / the original Kernel.dll.
2. **Menus and interface.** Every page, the loading screen, the navigation map, the crew pages: nothing is
   missing, shifted, black or flickering. The interface looks as it did before.
3. **3D views.** The bridge, the external camera, the free camera, the interior (the station screens are
   render targets: they must still appear), the event camera window and the museum.
4. **Periscope, UZO, binoculars, deck gun.** The picture inside the scope masks; every zoom step; the
   reticle still matches the picture.
5. **Water and effects.** The water surface and its reflections. Rain or spray with the water-droplet
   post effect: that picture is not antialiased, but it must appear. The sun glare at sunrise and sunset:
   its brightness must look as with `AntiAliasing=0`, not much brighter.
6. **Screenshots.** F11 in a menu and in a 3D view: the `.bmp` shows the frame shown on the screen
   (antialiased), with no black or garbled picture. Also Shift+F11, the sequence capture, for a few
   seconds.
7. **Alt-tab and focus.** Do it in each window mode: `WindowMode=Borderless`, `Fullscreen` (the device is
   lost and reset there: returning to the game must show the picture again, still smooth) and `Windowed`.
   Also minimize and restore.
8. **Vertical sync.** With main.cfg `[VIDEO] Synchronized=Yes`, the start resets the device once. The
   log must still say `active`.
9. **Counts.** `AntiAliasing=2` and `8`. Also `16`: most cards do not offer 16, so the log names the
   lower count used and the game runs. With `AntiAliasing=1` or a word, the log reports an invalid value
   and 4 is used.
10. **A card without the count.** On a weak or old GPU, an integrated GPU, or a remote desktop, the log
    shows a lower count or `off (requested N)`, and the game runs without antialiasing.
11. **The original Kernel.dll** with the same sh3.exe: the log says
    `unavailable with this Kernel.dll` and the game runs as before.
12. **Frame rate** at your normal resolution, with `0`, `4` and `8`.
13. **Quit** from the main menu: the game closes normally, with no error message or hang.

Report a problem as in section 5, and add the `AntiAliasing` lines of the log.

## 7. GWX collision-damage check

With GWX, H.sie's "Collision Damages Fix" multiplies the hull damage that **your own U-boat** takes when it
**rams or is rammed by a ship** by `CollisionDamageFactor` (8 in GWX). Grounding and the damage to single
compartments are not scaled. It needs **both** of these, which together give it what GWX's own
files give it (KERNEL_ASSESSMENT.md section 12):

* our `Kernel.dll` from `build\kernel_msaa2` (or later, built without `--no-gwx-collision`);
* our community-patch `sh3.exe` from `build\cp_mod_msaa2` (or later), with its `communitypatches.ini`.

How to see it:

1. Use a GWX test copy. Make a single mission or a quick career start with a slow merchant nearby (a
   harbour is not suitable: grounding against piers is not scaled). Save just before contact, so you can
   repeat the same collision.
2. Ram the ship at a moderate speed (5 to 7 knots), head on. Afterwards read the hull integrity in the
   damage screen.
3. Load the save and do the same collision with (a) the original `Kernel.dll` and GWX's own `sh3.exe`, and
   (b) our `Kernel.dll` + our `sh3.exe`. The hull damage should be about the same in (a) and (b).
4. For comparison, (c) our sh3.exe with a Kernel built with `--no-gwx-collision`
   (`python re\tools\build_kernel.py build\kernel_nogwx --no-gwx-collision`), or `CollisionDamageFactor=1.0`
   in `communitypatches.ini`. Your boat should take clearly less damage, about one eighth.

Collisions vary a little with the angle and the speed, so repeat each case two or three times. The fix
does not apply in every frame (it depends on the last scene object of the frame, also in GWX itself), so a
single collision may now and then come out unscaled in every setup. Report as in section 5. Add the hull
values of each case and say which files were in the folder.
