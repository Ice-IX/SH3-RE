# Terrain: height tiles, terrain sectors, types, locations, mine fields and nets (sh3.exe)

How Silent Hunter III builds the land and the sea floor around the player, as implemented in the
reconstructed sh3.exe game library. The sea surface is in [water.md](water.md); the scene that
hosts the terrain in [scene.md](scene.md).

Source: `src/silenthunter_root/silenthunter3/src/game/` (files below):

| File | Contents |
|------|----------|
| `TerUtils.cpp/.h`, `TerHeights.h` | tile file decoding, height quantisation, Bezier upsampling, the tile cache `CTerrainTiles`, height queries |
| `Terrain.cpp/.h` | `CTerrain` (the 7 x 7 sector window) and `CTerrainSector` (one 5 km mesh), forests, location / mine / net placement, terrain shaders |
| `Env.cpp/.h` | `CTerrainTypes` (terrain-type map and texture sets) and `CSeaEnv` (sea types, see `scene.md`) |
| `Locations.cpp/.h` | `CLocations`: land locations from `Data/Terrain/Locations.cfg` |
| `MineFields.cpp` | `CMineFields`, `CNets`: mine fields and anti-submarine nets from the mission units |
| `TerrainMaps.cpp/.h` | `CTerrainMaps`: low-resolution height images for the navigation map |

File names are reconstructions (no `__FILE__` strings); class and member names are guesses.
Points marked *(uncertain)* are interpretations.

## Units and coordinates

* **Map units** are integer metres on a flat equirectangular world: 120000 units per degree in
  both directions (x = longitude, east positive; z = latitude, north positive). The globe is
  therefore 43,200,000 x 21,600,000 units; one degree is 120 km in this model.
  The constants 21600000 (180 deg) and 10800000 (90 deg) appear throughout.
* **Scene units** (the 3D engine) are 10 m: map positions are multiplied by 0.1 when objects are
  placed, scene positions by 10 to get map positions (`GetPlayerPos`). Heights in metres are also
  scaled by 0.1 for the mesh vertices.
* The scene keeps the player near the origin by moving the world node in whole water tiles
  (see `scene.md`); the terrain subtracts that offset when placing sectors.

## Height data: tiles

The world height map is stored per 1 x 1 degree tile under `Data/Terrain/Data/<name>/`, where
`<name>` is built by `GetTileName(lon, lat)`: `W`/`E` + three-digit longitude (`lon <= 0` is
west) followed by `S`/`N` + three-digit latitude, e.g. `E010N054`. The files are read through the
big-file manager after `CTerrain`'s constructor opens `Data/Terrain/Data/TerrainData.BFI`.

| File | Content |
|------|---------|
| `<name>RS.RL` | int unpacked size (must be 126 * 126), then an 8-bit RLE stream of 126 x 126 height bytes: 120 cells plus a 3-sample border on each side |
| `<name>MK.RL2` | int unpacked size (must be 601 * 601), then a 16-bit RLE stream of 601 x 601 land/water mask bytes |

RLE format (both): a count `n` (signed char, or signed short for `.RL2`); `n > 0` repeats the
next byte `n` times, `n < 0` copies the next `-n` bytes literally.

`CTerrainTiles::LoadTile` builds the final tile:

1. decode the 126 x 126 bytes to metres through the height table (below);
2. upsample by 5 (`UpsampleHeights`): every cell becomes a bicubic Bezier patch through its 4 x 4
   neighbourhood (engine Bezier helpers), giving 601 x 601 samples, one every 200 m;
3. apply the coastline mask (`ApplyMask`): mask 0 = water, height forced to at most -16 m;
   mask 1 = land, height forced to at least 4 m; other values keep the height;
4. quantise back to bytes (`EncodeHeights`).

Each failure (missing file, wrong size, allocation, RLE length) logs an `ERROR! ...` line and the
tile is not created. Tiles at latitude >= 85 get a generated ice cap (`AddPolarIce`): north of
85 N every sample becomes a random height of table index 56..71 (16..46 m); the tile at 85 gets a
band of random depth (3..50 samples, changing every second column) along its north edge. The
generator is seeded per tile, so the result is repeatable.

### Height table

A height byte indexes `s_heights[256]` (TerHeights.h), a non-linear table in metres: indices
0..47 run from -1500 m to -16 m (sea floor), 48..255 from 4 m to 8000 m, with finer steps near
sea level. Heights between -16 m and +4 m cannot be stored. `QuantizeHeight` picks the nearest
entry at or above a value.

### Tile cache and height queries

`CTerrainTiles` is a most-recently-used list of at most 24 tiles (`CTerrain` asks for 24). A miss
evicts the least recently used tile. Queries (all in metres):

* `GetHeight(x, z)`: finds tile and 200 m cell, splits the cell along its diagonal and
  interpolates linearly on the triangle that contains the point. Used for the sector meshes,
  forests and buildings, and through the virtual interface by code outside this directory.
* `GetCorners(x, z, ...)`: the four corner samples of the cell.
* `GetSample(lon, lat, x, y)`: one sample of a tile (row 0 = the tile's north edge).

## Terrain sectors

`CTerrain` (embedded in the scene object `CGameSim` at +0x79c) maintains 49 `CTerrainSector`
objects: a 7 x 7 window around the player of 5 km x 5 km sectors (`SECTOR_SIZE` = 5000 map units).
The sector grid has 24 x 24 sectors per degree (8640 x 4320 for the globe); grid row 0 is at the
north pole, column 0 at 180 W.

Per frame `CTerrain::Update(dt)`:

* copies the sun direction / colour and the ambient colour from the scene's `SunLight` and
  `Ambient` lights into the terrain shader parameters;
* every 3600 s of accumulated `dt` frees forests no sector uses (`PurgeForests`);
* when the player's sector cell changed and the player is more than 3 km from the current
  window centre (or no window exists yet), sectors more than 3 cells away are rebuilt for the
  cells that entered the window (`CTerrainSector::Build`), then all sectors are repositioned
  (longitude wraps at 180 deg). The window centre row is clamped 3 rows away from the poles.

`CTerrainSector::Build(x, y)`:

1. edge flags at the grid border, terrain type from the type map at the sector centre, and the
   forest set for that type (created on first use, see below);
2. 28 x 28 height samples (the 26 x 26 vertices plus a one-sample border, 200 m apart; the date
   line wraps);
3. vertex heights, minimum / maximum / average height (`UpdateHeights`);
4. per-vertex slope / shore blend values and normals (`UpdateNormals`): the gradient
   `max(|dx|, |dz|) * 0.0025` is mapped through the terrain type's `MinGradientValue` ..
   `MaxGradientValue` into a vertex alpha; vertices with a neighbour under water get the blend in
   a second channel (shore);
5. clears the old placed objects and places land locations, forest, mines and nets.

A sector is not drawn when all its vertices are under water (unless the camera is under water)
or when its maximum height is exactly 8000 m. `Render` loads the terrain vertex program constants
(projection, fog, texture tiling = `TexTilesPerKM * 5`, `DetailTextureTileFactor`, sun direction
and colour, ambient, and the transparency range from `TransparencyStart` / `TransparencyEnd` as a
fraction of the far plane) and selects the terrain pixel shader (a separate one, with `texkill`,
for the reflection pass). Each sector has a `WaterReflection` controller so it appears in the
sea's reflection.

### Terrain types and textures (`Data/Terrain/Terrain.cfg`)

`CTerrainTypes` reads `[Terrain]`:

| Key | Default | Use |
|-----|---------|-----|
| `TerrTypesNo` | 1 | number of types (read, not used further here) |
| `TypeImageDimX` / `TypeImageDimY` | 2160 / 1080 | size of the type raster |
| `DefaultTerrType` | 0 | type used when nothing matches; fills the raster if the file is missing |
| `TexTilesPerKM` | 5 | texture repetition |
| `DetailTextureTileFactor` | 25 | detail texture repetition |
| `MaxHeightForTex01` | 5.0 | read; its use is not in this code *(uncertain: height limit of texture 1)* |
| `MinGradientValue` / `MaxGradientValue` | 0.4 / 0.6 | slope blend range |
| `TransparencyStart` / `TransparencyEnd` | 0.7 / 0.9 | distance fade of the terrain, fraction of the far plane |

`[IdxConversion]` keys `IDX 0` .. `IDX 255` map raw raster bytes to type numbers.
`Data/Terrain/TerrainTypes.raw` is the raster itself (one byte per cell, row 0 = 90 N, column 0 =
180 W). Sections `[TerrainTypeDef01]`, `[TerrainTypeDef02]`, ... (read until one is missing) hold
`TerrainType`, `StartDate`, `EndDate`, `Tex01`..`Tex04` and `ForestName`. A sector uses the first
definition of its type whose date range contains the mission's `year * 100 + month`, else the
first definition of the default type.

### Forests

`CForest` loads the four textures of a type definition and, if `ForestName` is set, the forest
object `Data/Terrain/Forests/<ForestName>.dat` (loaded once and shared). `AddForestObjects` plants
a forest only in coastal sectors (maximum height >= 6 m and minimum height < 0) without land
locations: a clone of the forest object at a random offset (seeded by the sector cell) and random
heading; each tree is raised onto the terrain or removed where the ground is below 6 m.

## Land locations (`Data/Terrain/Locations.cfg`)

`CLocations` reads `[Config]` `MinBuildingTerrainHeight` (default 3) and `MaxBuildingSlope`
(default 0.25), then sections `[Location 1]`, `[Location 2]`, ... until one is missing:

| Key | Meaning |
|-----|---------|
| `Long`, `Lat` | position in degrees |
| `Heading` | degrees |
| `OnLand` | drop every building of the object onto the terrain |
| `ShowOnMap` | stored (not used by the code in this directory) |
| `FileName` | object `Data/Terrain/Locations/<FileName>.dat` (plus its `.dsd`) |
| `LocationName` | name |
| `MinObjTerrainHeight`, `MaxObjSlope` | per-location overrides of the `[Config]` values |

Locations are filed under their sector cell. When a sector is built, each location object is
loaded once, cloned at its position and turned to its heading. For `OnLand` locations each
building is kept only where `CTerrain::IsFlat` holds: the cell's corner height is at least
`MinObjTerrainHeight` metres and the height differences between the four corners are at most
`MaxObjSlope * 200` m; kept buildings are raised onto the terrain.

A debug mode (`g_positioning`, not switched on by this code) lets the first location of the
current sector be moved with the numeric keypad (4/6 longitude, 2/8 latitude in 0.0001 degree
steps, 1/9 heading) with an on-screen read-out.

## Mine fields and anti-submarine nets

Both are mission units (SimData unit types 500 = mine field, 501 = net) with waypoints; they
are not simulated objects. `CTerrain::Reset` builds the tables from the mission's unit list at
every scene load, and `Build` places the items of a sector whose unit is active at the current
game date and time (unit start/end date `YYYYMMDD` and time `HHMM`).

**Mine fields** (`CMineFields`): the first waypoint becomes a circular patch with the waypoint's
radius (kilometres); each following leg is covered by a chain of touching circles whose radii go
from one waypoint's radius to the next (at least 15 m each), the last circle on the waypoint.
Placing a patch (`CMineItem::Place`) generates the mines as clones of the library object
`NavalMine` on a square grid with spacing `1 / sqrt(density)` km (unit field at +0x64,
mines per square kilometre), each jittered by up to +-25 % of the spacing, kept when inside the
circle. Mine depth is `minDepth + (-0.5 .. 0.5) * (maxDepth - minDepth)` as coded. The random
generator is seeded with the cell key, so the same mines appear every time.

**Nets** (`CNets`): the path from the unit position through its waypoints is cut into elements
every 86.3 m; each element is a clone of `Col_AntiSubNet` at the unit's depth, turned to the leg
heading, under an `AntiSubNetDummy` node.

## Navigation-map terrain images (`Data/Terrain/TerMaps.cfg`)

`CTerrainMaps` (built by `CTerrain` with a 1024 x 1024 byte buffer) draws one height byte per
pixel around a centre point; a zoom level is the number of map units per pixel.

* `[TerrainMaps]` `MapsNo`, `InitialZoom`.
* `[Map1]`..`[MapN]`: `Format` = `data` (sample the cached height tiles directly), `raw` (one byte
  per sample, whole world in `File`, row 0 = 90 N) or `rle` (not implemented: logs a message and
  returns a blank image); `Resolution` = width, height, and the zoom level at which one source
  sample is one pixel; `Tiles` (read, unused); `File`; `ZoomLevels` = comma-separated levels this
  map serves.

The zoom table is kept sorted by descending level; `SetZoom(level)` picks the first entry whose
level is <= the requested one.

## Open points

* `CTerrainTiles::m_loaded`, `CTerrain::m_4c` and the gameplay settings float `+0x9c` that the
  terrain constructor sets to 4500 are not explained by this code (EventCamera compares it with
  distances; see [utils.md](utils.md#gameplay-realism-settings)).
* The meaning of `MaxHeightForTex01` is not visible here (it is read only).
