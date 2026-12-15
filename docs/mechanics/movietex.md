# Movie and animated textures (movietex.act)

`movietex.act` is a Kernel plugin with two controllers that animate textures:

* **movietex**: plays a movie into a material's texture. AVI files go through Video for
  Windows; `.bik` files go through RAD Bink (`binkw32.dll`).
* **AnimatedTexture**: flip-book animation over a grid of tiles in one texture.

sh3.exe also creates `movietex` controllers directly. It imports the constructor, and its
`SH3/Pages/MenuMovie.cpp` uses the class.

Source: `src/silenthunter_root/silenthunter3/src/movietex/movietex.h`, `movietex.cpp`, `bink.h`
(a minimal Bink declaration set, not RAD's header). Notes: `re/archive/docs/movietex.md`.

## movietex (class ID 0x13D4C399, category 1004)

Properties:

| name | meaning |
|---|---|
| AVIFileName | movie name; no path, extension optional (`.avi` is appended when missing; `.bik` selects Bink) |
| FPS | frames per second (default 20) |
| PlayMode | 0 PRELOAD_PLAY_LOOP, 1 PRELOAD_PLAY_REVERSE, 2 NO_PRELOAD_LOOP, 3 NO_PRELOAD_SEQUENTIAL |
| AlphaMode | 0 constant, 1 luminance, 2 sqrt(luminance) (the property text lists only 0 and 1) |
| Alpha | constant alpha 0..255 (255 = opaque, default) |
| StartDelay, ReverseDelay | seconds of pause before frame 0 / at the last frame |
| TexUnit | material texture slot 0 or 1 |

**Start (`Action(0)`):**

* Without a file name, the controller logs an error and does nothing.
* If an earlier material in the global list already plays the same file, its texture is shared
  (the reference count goes up) and this controller stops.
* If a texture named after the file already exists, nothing happens.
* Otherwise the movie is opened and a texture of that name is created in the material's slot:
  * width = frame width rounded down to a power of two;
  * height = frame height rounded down to a power of two. In the NO_PRELOAD modes the frame
    height is kept and the texture height is doubled when the two differ.
  * texture format 2 when opaque, 5 when alpha is needed (Kernel TexFormat values).
* PRELOAD modes (AVI only): up to **60 frames** are decoded to ARGB4444, each channel rounded to
  4 bits, and the movie is closed.
* NO_PRELOAD modes keep the decoder open and decode one frame per step.

**Playback (`Action(dt)`):**

* The update is skipped unless a texture flag at +0x51 is set. Its meaning is not established;
  it is plausibly "used recently".
* A frame is due every `1/FPS` seconds, plus StartDelay at frame 0 and ReverseDelay at the last
  frame. Missed frames are skipped, except in NO_PRELOAD_SEQUENTIAL mode, which shows at most
  one frame per call.
* PLAY_REVERSE runs back and forth.
* Alpha:
  * constant: the alpha byte is set;
  * luminance: `B/4 + G/2 + R/4`;
  * sqrt mode: the luminance goes through a table `255 * sqrt(i / 256)`.
* Preloaded frames are expanded back to ARGB8888. The texture is then updated.

## AnimatedTexture (class ID 0xA72EC4BC, category 1001)

Properties:

| name | meaning |
|---|---|
| XTiles, YTiles | grid size (at least 1) |
| Tiles_number | number of tiles used |
| Speed | tiles per second |
| PlayMode | 0 PLAY_LOOP, 1 PLAY_REVERSE |
| StartDelay, ReverseDelay | seconds (used in reverse mode) |
| TexUnit | texture unit |

* The period is `Tiles_number / Speed` seconds.
* Loop mode wraps around. Reverse mode bounces: at each end the time is reflected, shifted by
  the delay, minus one tile time.
* The current tile becomes the translation of a texture transform: (column / XTiles,
  row / YTiles).
* The transform is applied with texture-coordinate generation (`sCamera::EnableTexGen` mode 4)
  around the object's rendering. It needs geometry with at least 4 texture coordinates ("Only 4
  texture vertices are processed").
