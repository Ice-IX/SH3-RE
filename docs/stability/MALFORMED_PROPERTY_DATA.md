# Malformed size entries in the property data of GWX, OneAlex Extended 1.5.2 and stock 1.4b

Read-only audit, 2026-11-28. Follow-up to COL-70b (the `Oil_spot` colour key in `data\Library\particles.dat`).
No game file was changed. The repairs below were applied to scratch copies only, to check them.

## Result in short

* **No remaining crash or hang with HEAD** in any of the four data sets. Every malformed size found is
  either stopped by COL-70/70b or was already harmless in the original reader.
* **One regression of HEAD against the original (not a crash):** OneAlex's
  `Library\TheDarkWraith_Pilot_Ejection_Particles.dat`. The original loaded the effect's one object particle;
  HEAD's COL-70 list count drops it. See "Cases HEAD does not handle well", item 1.
* **Two unguarded reads past a chunk buffer remain in HEAD** (neither crashes with this data; both are the
  same in the original). Items 2 and 3 of the same section.
* Besides `Oil_spot`, the data holds 4 more wrong size words in property blocks (one in both mods, three
  in OneAlex only), 21 `EffectLauncher` blocks written with a wrong record layout (9 GWX, 12 OneAlex), 7 controller
  chunks without a class name (OneAlex) and 38 arrays with more elements than the class reads.
* Stock 1.4b is clean apart from 4 particle names that fill their 16-byte field without a NUL.
* The OneAlex `MODS\` folder (54 scene files) has no finding.

## Method

### Container format

Source: `Kernel/cServer/cServer.cpp` (`cAnswer::Load`) and `Kernel/Load.cpp` (`cEngAnswer::CheckVersion`,
`cEngAnswer::Answer`).

* File header, 12 bytes: `uint32 0x716d0da4`, `uint8 major`, `uint8 minor`, `uint16 pad`, `uint32 0`.
* Then chunks: `[uint32 type][uint32 sub][uint32 size][size bytes]`. Each chunk is read into a buffer of
  exactly `size` bytes (`operator new(size)`, which is `malloc`) and passed to `Answer(type, sub, size)`.
* Chunk type 10, a controller or sub-object: `[own ID 8][owner ID 8][uint8 has-prototype][class name\0]`.
  For `sub` above 7 the class is looked up by that name (`sRuntimeClass::GetRuntimeClass(data + 0x11)`).
* Chunk type 8, an instance name: `[ID 8][name\0]`. Used here to name the object in the findings.
* Chunk type 6, instance data: `[ID 8][parent ID 8][data]`. `Answer` finds the instance by ID and calls
  `Load(data + 0x10, size - 0x10)`. For a `CRuntimeProps` class that ends in
  `CRuntimeProps::Load`, which reads `[uint32 total][records]` and takes `total` from the data, not from
  the chunk size.
* The first record of a property block is named after the class, so each block identifies its own class.
  The scan uses that name and cross-checks it against the type-10 chunk of the same ID.

Files with this magic: `.dat`, `.sim`, `.zon`, `.dsd`, `.val`, `.cam`, `.anm`. `.eqp` and `.sns` are text and
do not go through property.dll.

### Property trees

`parse_trees.py` parses every `ExportClass(...)` call of the source tree (the nested
`new C...Prop(...)` expressions, the helper functions `BumpParamsProps`, `SectorGroup`, `SectorGroup86`, the
placement-new form of movietex) into `trees.json`: 185 classes, 0 unparsed expressions. 131 of them have
properties, the others are empty classes. The six `<name>Cfg` configurator classes (name built with
`sprintf`) get their one-property tree in the walker. Base classes (`unit_Submarine` inside `unit_Ship`
inside `obj_Hydro`, ...) are followed through the data: a record at class level that is named after another
class is walked with that class's tree, which is what `ExportClass` builds.

### Checks

`prop_walk.py` walks every type-6 block with the tree of its class and applies the v1.3 reader's rules
(`git show v1.3:.../property/property.cpp`):

* a record's `n` must fit its parent (`CProperty::Load` gives up on the whole group otherwise);
* a record's name must be NUL-terminated inside the record;
* bytes left after the last record of a group;
* array and list elements: each size must fit the value, the walk must end exactly at the value's end;
  stray bytes; elements beyond a fixed array's count; fewer elements than the count (note only);
* a `CCopyProp` whose value size differs from the declared size, as an array element (misaligns the
  walk) or as a named value larger than declared (only the first bytes are read);
* a 16-byte char-array `CCopyProp` without NUL;
* `CStrProp` with an empty value (the original copies 0xFFFFFFFF bytes), `CAllocStrProp` without a
  final NUL, `CInstanceProp` shorter than an ID, a `CPropertyProp` name without NUL;
* the block's `total` against the chunk size, the class record present, the type-10 class name present
  and terminated, chunk sizes against the file.

Blocks of classes without a tree get the generic check: the top-level records and the class record's
direct children must be consistent `[n][name\0]` records.

### Coverage

| | stock 1.4b | GWX | OneAlex data | OneAlex MODS |
|---|---|---|---|---|
| scene files | 736 | 1,921 | 1,906 | 54 |
| chunks | 199,589 | 286,033 | 300,991 | 19,098 |
| type-6 chunks | 46,836 | 64,604 | 68,686 | 3,829 |
| property blocks | 12,328 | 29,130 | 32,740 | 3,544 |
| walked with a class tree | 11,090 | 28,806 | 31,782 | 3,529 |
| generic check only | 1,238 | 324 | 958 | 15 |
| classes walked | 143 | 145 | 145 | 70 |
| not property data: built-in controllers (keys) | 4,904 | 5,762 | 6,170 | 285 |
| not property data: `LipsSyncMng`, `AnimationObject`, `StateMachineClass` | 29,604 | 29,712 | 29,776 | 0 |

147 different classes were walked in total. 37 classes of the source never occur in the data (cameras
built in code, multiplayer, `Flag`, `Lod`, ...).

Generic check only, because no module registers the class (checked: the names are in no `.act` or `.dll`
of GWX or OneAlex, `hsie.act` and `sh5.act` included): `DynamicShadow`, `DynamicShadowCast` (all four sets),
and in the mods the SH4/SH5 leftovers `WaterSurfaceTransition`, `UnifiedRenderControler`,
`EffectsProximityCtrl`, `CityLightsR`, `UrbanismData`, `CharacterInstantiation`, `GenericAxisRotation`,
`RandomGenericAxisRotation`, `TrailParticleGenerator`, `AldisLamp`. `Answer` drops their type-10 chunk
(`GetRuntimeClass` fails), so their data is never loaded. Their records are consistent anyway.

Not covered: the key data of the built-in controllers and the three classes with a loader of their own
(table above). They are not property data.

## Findings

Offsets are file offsets. "Original" is the v1.3 reader, "HEAD" the current `property.dll`.

### A. Wrong size words in property blocks

| # | Set | File, offset | Object, class, path | What is wrong | Original | HEAD |
|---|---|---|---|---|---|---|
| A1 | GWX, OneAlex | `Library\particles.dat` 0x3AC53 (GWX), 0x4D4B6 (OneAlex) | `#Oil_spot`, ParticleGenerator, `BitmapParticles[2]/Color[2]` | element size 10, the element has 8 bytes; the next size word is then read 2 bytes late (0xC28F0000) | pointer wraps, crash at start-up | COL-70b: array ends; keys 0-2 right, key 3 read misaligned, keys 4-5 default |
| A2 | GWX, OneAlex | `Library\particles.dat` 0x5C9AE (GWX), 0x6D1EC (OneAlex) | `#Burnning_oil_small`, FastParticleGenerator, class record | class record says 2274 bytes, the block holds 1426 (`total` and chunk size are right) | `n + 4 > size`: nothing is loaded, the generator keeps its defaults (no particles: the effect is invisible) | same |
| A3 | OneAlex | `Library\particles.dat` 0x64EDC | `#Oil_Floating_Spot`, ParticleGenerator, `BitmapParticles[3]/Opacity/Variation` | record size `0E 01 01 01` (16,843,022) instead of 14 | the scan of the `Opacity` group stops there: `Variation` and `OverLife` of that particle keep their defaults | same |
| A4 | OneAlex | `Library\TheDarkWraith_Pilot_Ejection_Particles.dat` 0x2BA | `Pilot_ejection`, ParticleGenerator, `ObjectParticles[0]` | the list's only element says 780 bytes, the list holds 600 (it ends with the block) | count 1, the element is loaded in full: all 13 properties are found inside the real 600 bytes, so nothing past the block is read. Harmless | **count 0: the element is dropped** (item 1 below) |
| A5 | OneAlex | `Air\ALB_Mk.3\ALB_Mk.3.sim` 0x1164 | wpn_Cannon (ventral guns), block header and class record | `total` 753 and class record 749 are each 2 above what the chunk holds (751 / 747); all inner records are right | harmless: the scan ends with 2 bytes "left", which are never read | same (item 3 below) |

### B. `EffectLauncher`: `Direction` swallows `Position` (21 blocks, every EffectLauncher in the mods)

Stock has no `EffectLauncher` block. All 9 in GWX and all 12 in OneAlex have the same shape, with IDs of
the Silent 3ditor kind, so this is a tool template, not hand editing:

```
23 00 00 00 "Direction\0"  15 00 00 00 "Position\0" 00*12
```

`Direction` (a 12-byte `CCopyProp`) has a 25-byte value that is really the whole `Position` record.

* Original and HEAD alike: `Direction` = the first 12 bytes = (2.9e-44, 1.84e25, 1.85e28), that is the
  size word and the text "Position". `Position` is not found and stays (0, 0, 0), which is also what the
  data says. No read outside the block.
* Effect: the launched clone is oriented along that vector. With the x87 build `Normalize` keeps the
  sum of squares in a register and yields about (0, 0.001, 1): local +Z instead of the default +Y.
* **For the VS2022 / x64 stage:** with SSE arithmetic the sum of squares (3.4e56) overflows a float,
  `Normalize` returns a zero vector and `GetMatrix` builds an all-zero rotation. Worth a guard in
  `EffectLauncher::Action` or a data repair before that stage.

| Set | File | Offsets of the `Direction` record | Objects |
|---|---|---|---|
| GWX | `Library\Materials.dat` | 0x896E76, 0x930CDD | `AI_Crewman_gunner_1_debris`, `AI_Crewman_deckhand_3_debris` |
| GWX | `Library\particles.dat` | 0x38119, 0x381C0, 0x38267, 0x398B0, 0x51973, 0x51A1A, 0x51AC1 | `#effect_big` x3, `#Burnning_oil`, `#effect_small` x3 |
| OneAlex | `Library\Materials.dat` | 0x866672, 0x904DFE | the same two crew debris objects |
| OneAlex | `Library\particles.dat` | 0x14091, 0x4862C, 0x48805, 0x488AC, 0x4897B, 0x494B3, 0x5F8AF, 0x5F956, 0x5FA25, 0x611AB | `@Ref_Sinking_foam`, `#White_smoke`, `#Fire_big` x4, `#Fire_small` x4 |

### C. Controller chunks without a class name (OneAlex, 7 chunks; Kernel, not property.dll)

Type-10 chunks of 17 bytes with `sub` -1: the chunk ends where the class name should start. The type-6
chunk that follows each one holds a well-formed `WaterReflection` block.

| File | Chunk offsets | Objects |
|---|---|---|
| `Library\flag.dat` | 0x2C3D8F, 0x2CA9C4, 0x2D15FB, 0x2D8236, 0x2DB84D | `Sweden_FLG`, `Turkey_FLG`, `Uruguay_FLG`, `Venezuela_FLG`, `Yugoslavia_FLGC` |
| `Library\flagS.dat` | 0x1D7F0B, 0x2CEF19 | `British_FLS`, `Venezuela_FLSC` |

Original and HEAD alike: `GetRuntimeClass(data + 0x11)` compares whatever lies after the 17-byte buffer
(item 2 below). In practice no class matches, the controller is not created and the `WaterReflection` data
is skipped: these flags have no water reflection.

### D. More elements than a fixed array reads (38 arrays, harmless)

`CArrayProp` stops at its count; the surplus is skipped with the record. Same in the original and HEAD.

| Set | File | Path | Count |
|---|---|---|---|
| GWX | `scene.sim` (7 FastParticleGenerator blocks at 0x4F0B94..0x4F696B) | `BitmapParticles[]/Velocity/OverLife` x19, `.../Size/OverLife` x2 | 6 keys, 5 read |
| GWX | `Air\ALB_Mk.3`, `ALB_Tu2`, `ALB_Whitley` `.sim` | `unit_Ship/Rudders/Objects` | 4 names `[rudder_1, "", rudder_2, ""]`, 2 read: the second rudder is never animated |
| GWX | `Sea\NPT_Br`, `NPT_Ge`, `RAF_HSL` `.sim` | `unit_Ship/Rudders/Objects` | 3 names, 2 read: the third rudder is never animated |
| OneAlex | `Library\particles.dat` `#Smoke_big`, `#Smoke_small`, `#Burnning_oil_smoke`, `#Burnning_oil_smoke_small` | `BitmapParticles[]/Color` x5, `.../Weight/OverLife` x3 | 6 keys, 5 read |
| OneAlex | `Library\BB - Danger.dat` `DD_Halo` | `BitmapParticles[0]/Size/OverLife` | 7 keys, 6 read |
| OneAlex | `Sea\NCL_Svetlana\NCL_Svetlana.sim` | `unit_Ship/Rudders/Objects` | `["", rudder01, rudder02]`, 2 read: `rudder02` is never animated |
| OneAlex | `Sea\NPT_Ge\NPT_Ge.sim` | `unit_Ship/Rudders/Objects` | 3 names, 2 read |

### E. Minor

| Set | File | What | Effect |
|---|---|---|---|
| stock | `Library\particles.dat` 0x1416, 0x23657, 0x59D15, 0x5E7EB | particle `Name` `cloud_w_small_sp` fills the 16-byte field without NUL (`@Depthcharge_explosion`, `#Small_splinter_explosion`, `#Small_crewmans_splinter_explosion01`, `#Splinter_crewmans_explosion01`) | harmless; the name is only printed by the particle report, which COL-66 bounds |
| OneAlex | `scene.sim` 0x2B0 | particle `Name` `Northern light 0`, the same | harmless |
| OneAlex | `Sea\NCVE_Archer\NCVE_Archer.dat` 0x652E | type-10 chunk names the class `ArcherGlass` (not registered), its data is a `SpecularMask` block | the controller is never created; harmless |
| stock, GWX, OneAlex | `.zon` files (22 / 40 / 23 blocks) | `SH3ZonesCtrl/Boxes[0]/ArmorLevel` has 1 byte, declared 4 | 1 byte is copied, the rest keeps the default; as shipped |
| GWX, OneAlex | Baza_FX and U-Boat_Streams particle files (37 / 240 values) | particle `Name` shorter than 16 bytes, NUL-terminated | harmless |
| all | 21 / 2,204 / 5,200 / 224 records | records the class tree does not declare (SH4-format extras such as `GlobalScaleFar`, `MaxVisDistance`, `TimeToStart`) | ignored by the reader |
| GWX, OneAlex, MODS | 175 / 797 / 54 arrays | fewer elements than the count | the remaining elements keep their defaults |

### F. Container level, outside the property data (OneAlex)

* `Library\Search_Lights.dat`: one stray byte (0x00) at 0xDF5DB, between the last type-6 chunk and the end
  chunk. The loader reads the end chunk one byte late as `(type 0, sub 256)`, so this file has no end
  chunk: its late bindings and clone requests are resolved at the next file's end chunk. No crash. The
  rest of the walk is editor bookkeeping the game ignores.
* `Sea\Buoy_D2_FL`, `Buoy_G1_FL`, `Buoy_G2_FL`, `Buoy_O1_FL`, `Buoy_R1_FL`, `Buoy_R2_FL` `.dat`: the editor
  table after the end chunk (type 1001) is 12 bytes longer than its size word. Ignored by the game.

## Repairs

Step-by-step hex-editor instructions for all of these, with file sizes and MD5 checks: [../DATA_PATCHES.md](../DATA_PATCHES.md). There, patch F deletes the stray byte instead of widening the chunk (cleaner: no leftover block-size mismatch), and patch B writes the direction (0, 0, 1), which keeps today's look, rather than the class default (0, 1, 0).

All offsets are file offsets, all values little-endian. The first six rows were applied to copies and
re-walked (`verify_patches.py`): the findings are gone and nothing new appears.

| # | File | Offset | Before | After | Note |
|---|---|---|---|---|---|
| A1 | GWX `Library\particles.dat` | 0x3AC53 | `0A` | `08` | key size |
| A1 | OneAlex `Library\particles.dat` | 0x4D4B6 | `0A` | `08` | key size |
| A2 | GWX `Library\particles.dat` | 0x5C9AE | `E2 08` | `92 05` | class record 1426, as its three sibling generators |
| A2 | OneAlex `Library\particles.dat` | 0x6D1EC | `E2 08` | `92 05` | the same |
| A3 | OneAlex `Library\particles.dat` | 0x64EDD | `01 01 01` | `00 00 00` | record size 14 |
| A4 | OneAlex `Library\TheDarkWraith_Pilot_Ejection_Particles.dat` | 0x2BA | `0C 03` | `58 02` | element size 600 |
| A5 | OneAlex `Air\ALB_Mk.3\ALB_Mk.3.sim` | 0x1164 and 0x1168 | `F1 02` and `ED 02` | `EF 02` and `EB 02` | cosmetic |
| F | OneAlex `Library\Search_Lights.dat` | 0xDF547 | `90` | `91` | the type-6 chunk takes the stray byte; the end chunk is then read |

Notes on the repairs:

* **A2 and A3 change what the game shows.** Today `#Burnning_oil_small` emits nothing and the fourth
  particle of `#Oil_Floating_Spot` runs with default opacity keys. After the repair both use the values
  the file holds. The intent is evident from the bytes, but it is a visible change.
* **A4 is needed with HEAD** unless the list count is changed in code (item 1 below).
* **B (EffectLauncher)** has no same-length repair that keeps the layout: the 12 direction bytes are
  missing. Two options:
  * re-save with a correct template: `16 00 00 00 "Direction\0" <12 bytes>` then
    `15 00 00 00 "Position\0" <12 bytes>`; the block, the class record and the chunk grow by 12;
  * in place, same length (checked on one block): at the record offset `23 00 00 00` -> `16 00 00 00`,
    and the 25 value bytes become `00 00 00 00 00 00 80 3F 00 00 00 00` (direction 0, 1, 0, the class
    default) + `09 00 00 00 5F 00 00 00 00 00 00 00 00` (a 9-byte filler record named `_`, ignored).
    `Position` is then absent and keeps (0, 0, 0), the value the data has.
  The intended direction is not in the data; (0, 1, 0) is the class default, not an attested value.
* **C (flags)** needs an insertion: 16 bytes `"WaterReflection\0"` after the chunk's 17 data bytes and the
  size word `11 00 00 00` -> `21 00 00 00`. That gives these 7 flags the water reflection the other flags
  have.
* **D** needs no repair. The rudder lists could be reordered so the two real rudders come first.

## Cases HEAD does not handle well

None of these crashes or hangs with the data examined.

### 1. COL-70 list count drops an element the original loaded (regression, OneAlex A4)

**Fixed 2026-11-28 (COL-70c):** the count loop now counts the record whose size runs past the list and then stops; `CArrayProp` loads it with its size bounded (COL-70) and ends the list after it (COL-70b), so `Pilot_ejection` keeps its object particle, as in the original.

`property.cpp` line 306-307, `CAllocListProp::LoadValue`:

```cpp
for (m_nCount = 0; p < end; m_nCount++)
    { STAB_DO(if ((unsigned int)(end - p) < 4 || *(unsigned int *)p > (unsigned int)(end - p) - 4) break) p += *(unsigned int *)p + 4; }
```

An element whose size runs past the list ends the count *before* it is counted. The original counted it
(its `p` then left the loop) and `CArrayProp::LoadValue` loaded it. For `Pilot_ejection` the list has one
element saying 780 bytes with 600 present: count 0 with HEAD, so the effect has no object particle (the
parachute). Safe, but worse than the original.

Suggested change (not made, this audit is read-only): count the overrunning element when its size word is
there, then stop. `CArrayProp::LoadValue` already loads it with the size bounded (COL-70) and ends the
array (COL-70b):

```cpp
STAB_DO(if ((unsigned int)(end - p) < 4) break; if (*(unsigned int *)p > (unsigned int)(end - p) - 4) { m_nCount++; break; })
```

For a misaligned list this loads one bounded garbage element, which is what the fixed-array path does
today for `Oil_spot`. Alternatively repair the data (A4).

### 2. Class name read past a 17-byte controller chunk (unguarded, OneAlex C)

`Kernel/Load.cpp` line 370 (`rc = sRuntimeClass::GetRuntimeClass(data + 0x11)`), and the same pointer at
lines 362, 513, 528, 543 (`sRuntimeClass::Create(data + 0x11, ...)`). No fix covers a type-10 chunk that
ends before the name or has no NUL. With the 7 chunks of `flag.dat` / `flagS.dat` `_strcmpi` compares
the bytes after a 17-byte `malloc` block against every class name.

* Risk of a fault: negligible. Each compare stops at the first mismatch, and the block has 7 bytes of
  slack.
* Result: not deterministic in principle. The slack holds whatever the block held before; a short
  NUL-terminated class name there (`Fog`, `Flag`, `Dial`, ...) would create that controller on the flag.
  Its `Load` would then find no record of its own name and load nothing.

Suggested guard: when a class name is needed (`sub` above 7, and the `default:` of the free controller),
return unless `size > 0x11` and a NUL lies in `data + 0x11 .. data + size`.

### 3. `CRuntimeProps::Load` trusts the block's own total (unguarded, OneAlex A5)

`property.cpp` line 77: `m_pProps->Load(inst, inst, data + 4, *(unsigned int *)data);`. The `size`
argument is ignored, so a `total` above the chunk lets the record scan run past the chunk buffer. COL-70
bounds each record against `total`, not against the chunk.

With `ALB_Mk.3.sim` (total 2 too high) nothing is read: after the last record 2 bytes are "left" and the
scan needs more than 4. A larger excess would read heap memory after the buffer as records.

Suggested guard: bound `total` by `size - 4`. Before doing so, check that every caller passes a real size:
`Answer` passes `size - 0x10` and `BezierWP::Load` passes its own `size`, but `Load` is a virtual with other
callers (clones, save data) that this audit did not trace.

### 4. For the x64 stage: the EffectLauncher direction (B)

Not a problem of the x87 build. See section B.

## Scripts and results

All under `C:\Users\imthe\AppData\Local\Temp\claude\prop_audit\`:

| File | Purpose |
|---|---|
| `parse_trees.py` | parses the `ExportClass` descriptors of the source tree into `trees.json` |
| `prop_walk.py` | the walker: `prop_walk.py trees.json <out.json> <label>=<data root> ...` |
| `show.py` | prints findings or aggregated notes of a result (`show.py res_GWX.json [notes] [kind=...]`) |
| `res_stock.json`, `res_GWX.json`, `res_OneAlex.json`, `res_OneAlexMODS.json` | the four results (findings, notes, statistics) |
| `verify_patches.py`, `verify\`, `verify.json` | the repairs applied to copies, and the re-walk |
| `oddchunks.py` | chunk types the loader does not know, and file tails (section F) |
| `survey.py`, `hx.py`, `chunks.py`, `findobj.py`, `rudders.py` | file survey by magic, hexdump, chunk list, blocks of an object, rudder name lists |
| `v13_property.cpp` | the v1.3 reader, for the diff against HEAD |
