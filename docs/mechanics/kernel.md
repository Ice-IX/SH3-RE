# The engine kernel (Kernel.dll)

`Kernel.dll` is the 3D engine under Silent Hunter III. It provides:

* the object model: runtime classes, instances, controllers;
* the scene graph: objects, sectors, geometry, materials, lights, cameras;
* the Direct3D 9 renderer and the texture manager;
* the math library;
* the input state;
* a TCP link to the editor.

The game (`sh3.exe`) and every plug-in (`*.act`, the DLLs in this repository) are built on it.

* Source: `src/silenthunter_root/silenthunter3/src/Kernel/`. `Kernel.h` is the public header.
* Reverse-engineering notes: `re/archive/docs/kernel.md` and `re/archive/docs/ltcg.md`. The game code was built
  with link-time code generation, which explains much of how the source is laid out.
* The engine banner in the binary reads "3D-GDS Engine".

## Object model (Runtime.cpp, Kernel.h)

**Runtime instances.** Every engine object is an `sRuntimeInstance`, with these features:

* It sits on an intrusive list (`sAutoList`) and has a two-word ID.
* It has `Load`/`GetData` for its property block.
* It answers `Message(msg, p1, p2)`; messages are 32-bit codes chosen by each class.
* It has a class ID (`GetClassID`, `IsKindOf`).

**Runtime classes.** An `sRuntimeClass` creates instances by name
(`sRuntimeClass::GetRuntimeClass("EnvSim")->CreateInstance(...)`). A plug-in registers its
classes by defining a global runtime-class object, with a name, a description and a category:

| Category | Kind |
|---|---|
| 1000 | action controller |
| 1001 | render controller |
| 1002 | user data |

`CRuntimeProps` classes (in the property DLL) also describe the editable properties: name, type
string, help text and byte offset. The editor uses these descriptions to show the controllers and
to load and save their data.

**Reference counting.** `sRefTarget` adds a reference count (`DeleteMe` releases a reference).
`sAutoPointer` holds a reference and sends a message to its owner when the target goes away.

**Bindings** (`sBind`) fix up references between instances that are loaded in any order.

## Scene graph (Object.cpp)

* An `sObject` has:
  * a parent, child and sibling links;
  * a `local` and a `world` `Transform3D` (3x3 rotation whose columns are the local axes, plus a
    translation; a dirty flag on each);
  * a `geometry`;
  * two controller lists: action controllers, which get `Action(dt)` every tick, and render
    controllers, which get `BeforeRender` and `AfterRender` around drawing;
  * `subObjects`, which holds user data.
* `sSector` (class ID 9) is a world partition. Many plug-ins look for "the nearest ancestor of
  kind 9" to work in sector-relative coordinates. The game's scene units are 10 m (see
  `envsim.md` and `sh3collisions.md`).
* `sGeometry` is a mesh: vertices, normals, faces with planes, per-stage texture coordinates,
  materials, and a bounding box and sphere. `CreateDrawList` builds vertex and index buffers,
  reordering triangles for the vertex cache.
* `sPointSpriteGeometry` is point sprites with a per-vertex size.
* `sCamera` provides:
  * viewport, projection and fog;
  * `Render`: visible sectors first, then transparent faces sorted back to front, at most 1000 per
    frame;
  * `Pick`: a ray from a screen pixel into the scene;
  * immediate drawing: lines, bitmaps, text in the built-in font.

## Rendering (OTLENG_dx.CPP)

* **`Init3DEngine`** creates the Direct3D 9 HAL device:
  * the first back-buffer format the card accepts;
  * a depth/stencil format;
  * hardware vertex processing when there is T&L plus vertex shaders, mixed with T&L only,
    software otherwise;
  * no vsync (immediate presentation).

  It then records the capabilities: up to 4 texture units, the maximum texture size, DXT
  compression, anisotropy, pixel shaders, occlusion queries, point sprites.
* **Render state.** Every render and texture-stage state is cached, and the device is called only
  on changes. `InitRenderStates` resets the cache.
* **Materials.** `ActivateMaterial` applies a material: colours, blending, alpha test, culling,
  per-stage textures and combiners, addressing, filtering, texture-coordinate generation.
* **Fog.** Types 0 none, 1 linear (start/end), 2 exp, 3 exp2 (density).
* **Colours.** Engine colours are RGBA, `0xRRGGBBAA`, and are converted to D3D's ARGB.
* **Immediate primitives.** These go through one dynamic vertex buffer of 0x4000 vertices
  (`BeginPrimitives` / `FlushPrimitives`).
* **Shaders.** Vertex programs and pixel shaders are assembled from text (`sVertexProgram`,
  `sPixelShader`). EnvSim, for example, ships its own cloud and wake programs.

## Lights (Lights.cpp)

* The light types are ambient, parallel (directional), spherical (point, with a range) and conic
  (spot: half-angle and range).
* `Affect(obj)` decides whether a light reaches an object's bounding sphere.
* The 8 hardware light slots are shared out in least-recently-used order. Slot 8 stands for the
  ambient light (`D3DRS_AMBIENT`).

## Textures (TEXMGR_dx.CPP, tga.cpp)

`sTexture` and `sTextureManager` load and upload textures:

* format choice, including DXT when the card supports it;
* resampling (`ScaleImage`);
* writing pixel data into surfaces;
* grabbing the screen into a texture.

`tga.cpp` is M. J. Kilgard's TGA reader, adapted to read from memory. JPEG (libjpeg 6b) and zlib
are linked in as third-party libraries.

## Math (Math.cpp)

The math library holds:

* `Transform3D` operations;
* vector, matrix and quaternion helpers, colour packing (`ColorToVector`, `QuatToColor`),
  reflections, point-in-triangle tests;
* `Random32` and the seeded generator. Several plug-ins replay network events by reseeding it.
* fast sine and cosine;
* `sBiCubicEvaluator`, smooth height and normal evaluation over a triangle.

Many plug-ins also use the bit-trick approximations of 1/x, sqrt(x) and 1/sqrt(x) with one Newton
step. These are kept as in the original because they change results.

## Animation controllers (Kernel.cpp)

The key-framed controllers play animation tracks on their target object: float, byte, vector,
quaternion, RGBA colour, `Transform3D`, and float arrays (`sFloatController` ...
`sFloatArrayController`).

## Input (UserInput.cpp)

`sInput` holds the key table (current and previous frame) and the mouse position. The game fills
it, and controllers read it. EnvSim's Flash, for example, has a debug key. The mouse functions are
empty in this build.

## Editor link (cServer/)

* `cServer` (client) and `cAnswer` (server) exchange request/reply packets over TCP on port
  base + 5001. A request is code, argument, size and data; a reply is size and data.
* `cEngAnswer` (Load.cpp) is the engine's server side. It lets an external editor build and
  modify the scene: create objects, geometry chunks such as "NORM" normals, materials, clones.
* `cAnswer::Load` replays a recorded request stream from a file.

## Memory

`EngAlloc(size, file, line)` and `EngFree` are the engine's allocator. The file/line arguments are
the `__FILE__`/`__LINE__` of the call site. That is why many source files carry line-pinning
comments: the line numbers are compiled into the binaries and must not move.

## Open points

* Many `Kernel.h` members are still named by offset (`_unk_0x..`). Their meaning is noted in the
  source where it is known.
