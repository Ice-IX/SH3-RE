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
section 10). Use **build 3** or later.

## 1. Build it

```
python re\tools\build_kernel.py build\kernel_build3
```

Exit 0 and `PASS: 0 failure(s)` at the end mean it linked and every interface check passed. The result is
`build\kernel_build3\Kernel.dll` ([BUILDING.md](../BUILDING.md), "Kernel.dll from source").

## 2. Install it into a COPY of the game folder

Never replace the file in your real installation.

1. Copy the whole game folder (for example `C:\Games\Silent Hunter III` to `D:\SH3-test`). Your saved
   careers live in `Documents\SH3`, not in the game folder; **back that folder up as well** before you save
   or load in the test copy (a crash during a save could damage a save game).
2. In the copy, rename the original `Kernel.dll` to `Kernel.dll.orig` (keep it: that is your way back).
3. Copy `build\kernel_build3\Kernel.dll` into the copy's game folder.
4. Our Kernel.dll needs `MSVCR71.dll`, as the original does; the game ships it, nothing else is needed.
5. Start the copy's `sh3.exe` as you normally start the game.

To go back: delete our `Kernel.dll` and rename `Kernel.dll.orig` to `Kernel.dll`.

### Combining it with our sh3.exe builds

Our `sh3.exe` builds (`build\sh3exe\sh3.exe`, the byte-identical 1.4b; or `build\sh3exe_cp_mod\sh3.exe`
with `communitypatches.ini` next to it) and our `Kernel.dll` can be combined: sh3.exe imports Kernel's
functions by name, and our Kernel.dll exports the same 637 names with the same ordinals and the same class
layouts. Copy both into the same test copy (keep `sh3.exe.orig` and `Kernel.dll.orig`). Try each one alone
first, then the two together, so a problem can be traced to one of them.

### GWX

With GWX's patched plugins, **H.sie's collision-damage fix does not apply with our Kernel.dll**: the
patched SH3Collisions.act recognises a return address inside the original Kernel's `sObject::Action`, and
our build places functions at other addresses. Nothing crashes; collisions simply behave as in unpatched
GWX. This is known and accepted (QUESTIONS.md Q4); the fix will move into our own SH3Collisions.act.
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
   "Create dump file". Send the `.dmp` file together with our `Kernel.map` from `build\kernel_build3`
   (the map turns the offset into a function name).
3. Also attach the build's `check.json` and the git commit you built from.
