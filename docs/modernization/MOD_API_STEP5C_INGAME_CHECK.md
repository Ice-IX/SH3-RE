# Mod API step 5C: the in-game check

Step 5C (API 0.7) added the graphics extension (MOD_API_STEP5_WORKPLAN.md):

* the sky layer `SH3RL_3D_SKY` (C1): mods draw in the sky, right after the dome, in the sky and in the water's
  reflection;
* the scene's picture (C2): `RequestSceneTexture` / `GetSceneTexture`, a copy of the 3D view before the interface;
* mod shaders (C3): `CreateShader`, `SetShaderConstants`, `DrawShaded` (Direct3D 9 shader assembly);
* the sky's visibility (C4): `QuerySkyVisibility`, how much of a small disc of sky the scene hides.

The tests cover what they can without the game:

* the ModApi test (`src/tests/ModApi/run_tests.py --vs2022 [--x64]`) runs the host and the sample mods against a
  fake game: every new call's checks, the order of the layers, the queries' timing, and the new sample
  `graphics_sample`;
* the pass-through test (`src/tests/ModApi/run_passthrough.py --vs2022`, with `--teeth`, `--effects`,
  `--provider`) runs the hooked function `Sky::AfterRender` with a render listener in an emulator.

The fake game draws nothing, so none of the drawing has been seen yet. In particular:

* which way up the scene's picture comes out of the copy (derived from the engine's source, not seen);
* whether the engine's assembler and the graphics card take the sample's shaders;
* whether the stars sit just in front of the dome (the dome's distance measured from its geometry);
* whether the occlusion query sees what hides the moon.

This check shows them, with one sample:

* `graphics_sample` (presentation): **Ctrl+Shift+8** turns its demo on and off (off at the start): its own stars in
  the sky layer at night, water drops on the lens (a shader over the scene's picture through a drop map), and a
  glow around the moon that fades when something hides the moon. **Ctrl+Shift+9** logs the demo's state.

The parts:

* Part A: a state dump with the sample is bit-identical to one without mods.
* Part B: the stars.
* Part C: the drops and the scene's picture.
* Part D: the moon's glow.
* Part E: a lost graphics device.
* Part F: the cost.

Do part A on the x86 and the x64 build, parts B to E on one of them, and B and C once on the other. Results go into
MOD_API_STEP5_WORKPLAN.md's C5 entry.

## What you need

* **A game folder** with the VS2022 build of the branch SH3-Modding-API (`build_vs.cmd`, x86 or x64; the whole set
  of images of one build), as in the earlier checks.
* **The sample mods of the same machine type** (`python -I src\mods\samples\build_samples.py <out> [--x64]`).
  Put `graphics_sample.sh3mod.dll` and the folder `graphics_sample\` (its `drops.tga`) next to `sh3.exe`.
* **`communitypatches.ini`** with the state dump switches for part A, as in step 2 (`[Debug] StateDump=1`,
  `StateDumpSeconds=60`, `StateDumpPause=1`).
* **A night mission with a clear sky and the moon up**: a single mission set at night, or a career patrol after
  dusk. A mission that starts in daylight works too for parts C and E.

## Part A: the state dump with the sample loaded

As step 2's part A: a **new single mission** with ships near the start, started the same way every time, nothing
touched until `statedump_1.txt` appears (except the keys in the table); then quit and rename the dump.

| Run | Mod files next to sh3.exe | Dump |
|---|---|---|
| A1 | none | `A1.txt` |
| A2 | none (a second time: the build repeats itself) | `A2.txt` |
| A3 | `graphics_sample.sh3mod.dll` and its folder, no key pressed | `A3.txt` |
| A4 | the same, **Ctrl+Shift+8** (the demo on) right after the mission starts, **Ctrl+Shift+9** pressed three or four times before the dump | `A4.txt` |

```
python re\tools\statedump_compare.py A1.txt A2.txt
python re\tools\statedump_compare.py A1.txt A3.txt
python re\tools\statedump_compare.py A1.txt A4.txt
```

All three must give 0 differences: the sample only draws.

## Part B: the stars

In the night mission, on the bridge, the demo on (**Ctrl+Shift+8**; the mods log says `graphics demo on`).

1. Look up at a clear sky. There are more stars than the game's own: the sample's 600, white, a few bright. They
   stay fixed in the sky as you turn and as the boat rolls.
2. Look at the horizon: the sample's stars stop just above it (none below 2 degrees). The sea, the boat and the
   ships cover them; none shows in front of a ship or the conning tower.
3. Look at the water near the boat: the stars show in its reflection too (the reflection pass).
4. Clouds: with clouds, the sample draws fewer stars, none under full cloud cover. The clouds the game draws blend
   over the stars (the sky layer comes before them).
5. The periscope and binoculars: raise the zoom. The stars stay in place and get no larger than in the plain view
   (the dome's distance is the same).
6. Press **Ctrl+Shift+9**. The log line ends `stars N at R m`: N is up to 600 and R is the sky layer's radius, a
   few thousand metres.

If no star of the sample shows: is there a line `stars 0` or a radius 0 in the log? Note the camera, and whether
the game's own stars show.

## Part C: the drops and the scene's picture

The demo on, in daylight or at night.

1. The view is seen through water drops: small round spots where the scene shows through a lens, turned over and
   bent, over the whole 3D view. The interface (the dials, the buttons) has no drops on it.
2. **The scene's picture the right way up.** Between the drops the view must look exactly as without the demo: not
   upside down, not shifted, not mirrored. Turn the camera: the picture follows without lag. (The drops' own
   picture is turned over inside each drop; that is the lens, not a fault.) If the whole view is upside down or
   shifted, note which way: the copy's orientation is then wrong (C2).
3. Wide views and letterboxing: try the periscope (its letterbox bars), the bridge, and a view at the edge of the
   screen. The drops cover only the 3D view; the picture lines up with the scene in each.
4. Multisampling: if you can, check once with anti-aliasing on in the options (the copy then comes from the
   resolved picture).
5. Press **Ctrl+Shift+9**: `shader 1 (create 0), drop map 2; picture 0, drops 0`. A shader that the card or the
   assembler refused shows `drops -1` or `-6`, and the mods log has a `CreateShader:` or `DrawShaded:` line with
   the assembler's message: copy it.
6. Turn the demo off (**Ctrl+Shift+8**): the drops go and the log says `no longer asks for the scene's picture`.

## Part D: the moon's glow

Night, the moon up and in view, the demo on.

1. Around the moon there is a pale blue glow, brighter with a fuller moon.
2. Turn the boat or the camera so that the moon goes behind the periscope housing, a mast, or a ship. The glow fades
   as the moon is hidden, and comes back as it reappears. A frame or two of lag is expected.
3. Clouds over the moon may not dim the glow: the clouds are drawn without depth. That is documented, not a fault.
4. Press **Ctrl+Shift+9** with the moon in the open, then hidden: `moon seen` goes from near 1.00 to near 0.00.
   `moon seen -1.00 (0)` means the moon was off the screen; `(-5)` means no answer yet (the first frames), and
   `(-6)` means the card has no occlusion queries.

## Part E: a lost graphics device

The demo on.

1. Press Alt+Tab to another program and back, or change the resolution in the options if the build allows it in a
   mission.
2. The mods log has `device lost` and `device reset: ...`. The stars, the drops and the glow come back without the
   game restarting, and Ctrl+Shift+9 shows `picture 0, drops 0` again.

## Part F: the cost

On the bridge, note the frame rate (the game's or the driver's counter) with the demo off and on. The copy, the
shader and two queries a frame should cost a few percent at most. Note both numbers.
