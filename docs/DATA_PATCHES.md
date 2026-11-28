# Data patches for GWX 3.0 and OneAlex Extended 1.5.2

Byte patches for the malformed records that the data audit of 2026-11-28 found in the two mods' data files
([stability/MALFORMED_PROPERTY_DATA.md](stability/MALFORMED_PROPERTY_DATA.md): what each record is, how it was
found, what the original game and this build do with it). Stock Silent Hunter III 1.4b needs none of them.

**Nothing here is applied by this project or needed by it**: this build already reads every one of these records
safely. The patches correct the files themselves, so the effects look as their authors made them, and the
files are also safe with the original sh3.exe and plugins. Every patch was checked against the files as shipped
(the "before" bytes and the MD5 below) and re-checked by applying all of them to copies and walking the copies
again with the audit's parser.

## Which to apply

| Patch | Files | What is wrong | Advice |
|---|---|---|---|
| A1 | GWX `Library\particles.dat`<br>OneAlex `Library\particles.dat` | `Oil_spot` (oil slick around damaged ships), third colour key: size 10, should be 8 | Recommended. The original game crashes at start-up on this record when memory is laid out unluckily (seen with OneAlex + DXVK); our build has been safe since COL-70b. After the patch the effect uses its intended near-black colours. |
| A2 | GWX `Library\particles.dat`<br>OneAlex `Library\particles.dat` | `Burnning_oil_small` (small burning-oil effect): its class record says 2274 bytes, the block holds 1426 | Recommended, **visible change**: today the effect never loads (it shows nothing, in the original and in our build). After the patch it appears with the values the file holds, like its three sibling generators. |
| A3 | OneAlex `Library\particles.dat` | `Oil_Floating_Spot`, fourth particle layer: the opacity-variation record size is `0E 01 01 01`, should be 14 | Recommended, **visible change**: today that layer's opacity variation and fade keys stay at their defaults; after the patch it uses the values in the file. |
| A4 | OneAlex `Library\TheDarkWraith_Pilot_Ejection_Particles.dat` | `Pilot_ejection` (TheDarkWraith's pilot-ejection effect): the object particle says 780 bytes, the list holds 600 | Optional. Our build loads the particle anyway since COL-70c; the patch makes the file correct for every build. |
| A5 | OneAlex `Air\ALB_Mk.3\ALB_Mk.3.sim` | `ALB_Mk.3` aircraft cannon (`wpn_Cannon`): the block total and the class record are 2 bytes too large | Optional, cosmetic: nothing is read past the block in any build. |
| B | GWX `Library\Materials.dat`<br>GWX `Library\particles.dat`<br>OneAlex `Library\Materials.dat`<br>OneAlex `Library\particles.dat` | `EffectLauncher` blocks: the `Direction` record swallows the `Position` record (a template error of the editor used); `Direction` is read as the garbage vector (2.9e-44, 1.84e25, 1.85e28) | Recommended before an x64 build (planned stage 3), optional today. Today the game normalises the garbage to about (0, 0.001, 1); the patch writes (0, 0, 1), which keeps that look, and drops the broken `Position` record (it is (0, 0, 0) both before and after). With SSE arithmetic (x64) the garbage would overflow to a zero rotation. |
| C | OneAlex `Library\flag.dat`<br>OneAlex `Library\flagS.dat` | flag objects whose controller chunk ends before its class name, so they never get their `WaterReflection` | Optional, **visible change**: these flags gain the water reflection every other flag has. Needs an **insertion** (the file grows by 16 bytes per chunk). |
| F | OneAlex `Library\Search_Lights.dat` | a stray `00` byte between the last data chunk and the end chunk, so the loader reads the rest of the file one byte late | Optional: no crash and nothing visible; afterwards the file's end chunk is read where it is, so its late bindings are resolved with this file instead of the next one. Needs a **deletion** (the file shrinks by 1 byte). |

## Before you start

1. **Back up** every file you are going to patch (copy it next to itself as `*.bak`, or to another folder).
   With JSGME, the files live in the game folder's `data\...`; patch the copy the game actually loads. If a
   mod you enable replaces one of these files, patch that mod's copy too or the patch is lost.
2. **Check the file** before patching: its size in bytes and its MD5 must match the "before" line of its
   section. If they do not, it is a different version of the file and the offsets are wrong: do not patch it.
   MD5 in a Windows command prompt: `certutil -hashfile "particles.dat" MD5`; in PowerShell:
   `Get-FileHash particles.dat -Algorithm MD5`.
3. Use a hex editor. The steps below are for [HxD](https://mh-nexus.de/en/hxd/) (free); other editors have the
   same functions under other names.

### Hex editor basics (HxD)

* **Go to an offset**: *Search > Go to...* (Ctrl+G), choose *hex*, type the offset without `0x`, *OK*. The
  cursor is then on the first byte to change.
* **Overwrite** (patches A1-A5, B): make sure the editor is in overwrite mode (the status bar says
  *Overwrite*; the Insert key toggles it). Type the new bytes over the old ones in the hex column. The file
  size must not change.
* **Insert** (patch C): switch to insert mode (Insert key; the status bar says *Insert*), put the cursor on the
  given offset and type the new bytes; they go in front of the byte that was there. Or copy the 16 bytes as hex
  and use *Edit > Paste insert* (Ctrl+V in insert mode).
* **Delete** (patch F): put the cursor on the byte and press Delete (removes one byte).
* **Check what you see** before typing: the "context" bytes given for each change start at the offset, so the
  first bytes there must be the "before" bytes.
* Save (Ctrl+S). Compare the size and MD5 with the "after" line of the section (that MD5 is for the file with
  **all** patches of its section applied).

## GWX 3.0

### `data\Library\particles.dat`

* Before: 511125 bytes, MD5 `34a558bb9e7e7e9d30850146a1a5c8cd`
* After all patches below: 511125 bytes, MD5 `5af5dba6d6876f2d21c800b14a10a997`
* After all patches below except B: 511125 bytes, MD5 `5fa161c371bf4e4c57fdf545fd998e67`

Overwrite:

| Patch | Offset | Before | After | You should see at the offset |
|---|---|---|---|---|
| A1 | `0x3AC53` | `0A` | `08` | `0A 00 00 00 58 39 34 3C 00 0A 0A 0A 08 00 00 00` |
| A2 | `0x5C9AE` | `E2 08` | `92 05` | `E2 08 00 00 46 61 73 74 50 61 72 74 69 63 6C 65` |

Patch B, overwrite 39 bytes at each of these offsets (7 records):

| Offset | Object |
|---|---|
| `0x38119` | `#effect_big` |
| `0x381C0` | `#effect_big` |
| `0x38267` | `#effect_big` |
| `0x398B0` | `#Burnning_oil` |
| `0x51973` | `#effect_small` |
| `0x51A1A` | `#effect_small` |
| `0x51AC1` | `#effect_small` |

The same 39 bytes at every one of these offsets. Before (you should see this; it begins with `23 00 00 00`
and the text `Direction`):

```
23 00 00 00 44 69 72 65 63 74 69 6F 6E 00 15 00 00 00 50 6F 73 69 74 69 6F 6E 00 00 00 00 00 00 00 00 00 00 00 00 00
```

After:

```
16 00 00 00 44 69 72 65 63 74 69 6F 6E 00 00 00 00 00 00 00 00 00 00 00 80 3F 09 00 00 00 5F 00 00 00 00 00 00 00 00
```

(The record size `23` becomes `16`; the `Direction` value becomes the floats 0, 0, 1; the rest becomes a
9-byte filler record named `_`, which the game skips. Alternative: for the class default direction
(0, 1, 0) instead of today's look, use `00 00 00 00 00 00 80 3F 00 00 00 00` as the 12 value bytes.)

### `data\Library\Materials.dat`

* Before: 11997097 bytes, MD5 `be6554c054019dba6403736d1d131a5a`
* After all patches below: 11997097 bytes, MD5 `614ae9401b14c69d7859a97b2cd19a0a`

Patch B, overwrite 39 bytes at each of these offsets (2 records):

| Offset | Object |
|---|---|
| `0x896E76` | `AI_Crewman_gunner_1_debris` |
| `0x930CDD` | `AI_Crewman_deckhand_3_debris` |

The same 39 bytes at every one of these offsets. Before (you should see this; it begins with `23 00 00 00`
and the text `Direction`):

```
23 00 00 00 44 69 72 65 63 74 69 6F 6E 00 15 00 00 00 50 6F 73 69 74 69 6F 6E 00 00 00 00 00 00 00 00 00 00 00 00 00
```

After:

```
16 00 00 00 44 69 72 65 63 74 69 6F 6E 00 00 00 00 00 00 00 00 00 00 00 80 3F 09 00 00 00 5F 00 00 00 00 00 00 00 00
```

(The record size `23` becomes `16`; the `Direction` value becomes the floats 0, 0, 1; the rest becomes a
9-byte filler record named `_`, which the game skips. Alternative: for the class default direction
(0, 1, 0) instead of today's look, use `00 00 00 00 00 00 80 3F 00 00 00 00` as the 12 value bytes.)

## OneAlex Extended 1.5.2

### `data\Library\particles.dat`

* Before: 567231 bytes, MD5 `5474e466172d5576db22ccfe652e0bfc`
* After all patches below: 567231 bytes, MD5 `7a6b30985e72c28c8c255c87e11d50e4`
* After all patches below except B: 567231 bytes, MD5 `7827c12fab65256e4a55ca57da513475`

Overwrite:

| Patch | Offset | Before | After | You should see at the offset |
|---|---|---|---|---|
| A1 | `0x4D4B6` | `0A` | `08` | `0A 00 00 00 58 39 34 3C 00 0A 0A 0A 08 00 00 00` |
| A3 | `0x64EDD` | `01 01 01` | `00 00 00` | `01 01 01 56 61 72 69 61 74 69 6F 6E 00 0A D7 23` |
| A2 | `0x6D1EC` | `E2 08` | `92 05` | `E2 08 00 00 46 61 73 74 50 61 72 74 69 63 6C 65` |

Patch B, overwrite 39 bytes at each of these offsets (10 records):

| Offset | Object |
|---|---|
| `0x14091` | `@Ref_Sinking_foam` |
| `0x4862C` | `#White_smoke` |
| `0x48805` | `#Fire_big` |
| `0x488AC` | `#Fire_big` |
| `0x4897B` | `#Fire_big` |
| `0x494B3` | `#Fire_big` |
| `0x5F8AF` | `#Fire_small` |
| `0x5F956` | `#Fire_small` |
| `0x5FA25` | `#Fire_small` |
| `0x611AB` | `#Fire_small` |

The same 39 bytes at every one of these offsets. Before (you should see this; it begins with `23 00 00 00`
and the text `Direction`):

```
23 00 00 00 44 69 72 65 63 74 69 6F 6E 00 15 00 00 00 50 6F 73 69 74 69 6F 6E 00 00 00 00 00 00 00 00 00 00 00 00 00
```

After:

```
16 00 00 00 44 69 72 65 63 74 69 6F 6E 00 00 00 00 00 00 00 00 00 00 00 80 3F 09 00 00 00 5F 00 00 00 00 00 00 00 00
```

(The record size `23` becomes `16`; the `Direction` value becomes the floats 0, 0, 1; the rest becomes a
9-byte filler record named `_`, which the game skips. Alternative: for the class default direction
(0, 1, 0) instead of today's look, use `00 00 00 00 00 00 80 3F 00 00 00 00` as the 12 value bytes.)

### `data\Library\TheDarkWraith_Pilot_Ejection_Particles.dat`

* Before: 1314 bytes, MD5 `0179f1c04e39eebd358b03c17aaa8c69`
* After all patches below: 1314 bytes, MD5 `0072e5cb0855cffa419e8c301851d966`

Overwrite:

| Patch | Offset | Before | After | You should see at the offset |
|---|---|---|---|---|
| A4 | `0x2BA` | `0C 03` | `58 02` | `0C 03 00 00 15 00 00 00 4E 61 6D 65 00 70 69 6C` |

### `data\Air\ALB_Mk.3\ALB_Mk.3.sim`

* Before: 5231 bytes, MD5 `22bbec5c386eb5b074ed574aa8815051`
* After all patches below: 5231 bytes, MD5 `f01ebd760e3ef4fe909728d48f4eebc6`

Overwrite:

| Patch | Offset | Before | After | You should see at the offset |
|---|---|---|---|---|
| A5 | `0x1164` | `F1 02` | `EF 02` | `F1 02 00 00 ED 02 00 00 77 70 6E 5F 43 61 6E 6E` |
| A5 | `0x1168` | `ED 02` | `EB 02` | `ED 02 00 00 77 70 6E 5F 43 61 6E 6E 6F 6E 00 08` |

### `data\Library\Materials.dat`

* Before: 11817606 bytes, MD5 `2c836dde00fc4f9d8a8dccc4ac6e02b5`
* After all patches below: 11817606 bytes, MD5 `da3f18f56dda7a0424e713c9684742ad`

Patch B, overwrite 39 bytes at each of these offsets (2 records):

| Offset | Object |
|---|---|
| `0x866672` | `AI_Crewman_gunner_1_debris` |
| `0x904DFE` | `AI_Crewman_deckhand_3_debris` |

The same 39 bytes at every one of these offsets. Before (you should see this; it begins with `23 00 00 00`
and the text `Direction`):

```
23 00 00 00 44 69 72 65 63 74 69 6F 6E 00 15 00 00 00 50 6F 73 69 74 69 6F 6E 00 00 00 00 00 00 00 00 00 00 00 00 00
```

After:

```
16 00 00 00 44 69 72 65 63 74 69 6F 6E 00 00 00 00 00 00 00 00 00 00 00 80 3F 09 00 00 00 5F 00 00 00 00 00 00 00 00
```

(The record size `23` becomes `16`; the `Direction` value becomes the floats 0, 0, 1; the rest becomes a
9-byte filler record named `_`, which the game skips. Alternative: for the class default direction
(0, 1, 0) instead of today's look, use `00 00 00 00 00 00 80 3F 00 00 00 00` as the 12 value bytes.)

### `data\Library\flag.dat`

* Before: 3017852 bytes, MD5 `dda9d41159e75adb20bfe54eb28591c4`
* After all patches below: 3017932 bytes, MD5 `224b81db792121c8af5c8e919278232e`

Patch C, for each chunk below: overwrite one byte, then insert 16 bytes. **Work from the bottom of the
table to the top** (highest offset first): every insertion moves everything after it by 16 bytes, so the
offsets above it stay valid only if you go upwards.

| Object | Chunk at | 1. Overwrite at | 2. Insert at |
|---|---|---|---|
| `Sweden_FLG` | `0x2C3D8F` | `0x2C3D97`: `11` -> `21` | `0x2C3DAC` |
| `Turkey_FLG` | `0x2CA9C4` | `0x2CA9CC`: `11` -> `21` | `0x2CA9E1` |
| `Uruguay_FLG` | `0x2D15FB` | `0x2D1603`: `11` -> `21` | `0x2D1618` |
| `Venezuela_FLG` | `0x2D8236` | `0x2D823E`: `11` -> `21` | `0x2D8253` |
| `Yugoslavia_FLGC` | `0x2DB84D` | `0x2DB855`: `11` -> `21` | `0x2DB86A` |

At each chunk offset you should see the chunk header `0A 00 00 00` (type 10) followed by its size `11 00 00 00` (17); step 1 changes that `11` to `21` (33). Then the
17 data bytes follow; step 2 inserts, right after them (in front of the next chunk's `06 00 00 00`), these
16 bytes, the class name `WaterReflection` and its terminating zero:

```
57 61 74 65 72 52 65 66 6C 65 63 74 69 6F 6E 00
```

### `data\Library\flagS.dat`

* Before: 2994104 bytes, MD5 `9d60f1c9fdd3b0b5688d5a0994dfd376`
* After all patches below: 2994136 bytes, MD5 `4266ae13015952ec4df6710c37ea0a07`

Patch C, for each chunk below: overwrite one byte, then insert 16 bytes. **Work from the bottom of the
table to the top** (highest offset first): every insertion moves everything after it by 16 bytes, so the
offsets above it stay valid only if you go upwards.

| Object | Chunk at | 1. Overwrite at | 2. Insert at |
|---|---|---|---|
| `British_FLS` | `0x1D7F0B` | `0x1D7F13`: `11` -> `21` | `0x1D7F28` |
| `Venezuela_FLSC` | `0x2CEF19` | `0x2CEF21`: `11` -> `21` | `0x2CEF36` |

At each chunk offset you should see the chunk header `0A 00 00 00` (type 10) followed by its size `11 00 00 00` (17); step 1 changes that `11` to `21` (33). Then the
17 data bytes follow; step 2 inserts, right after them (in front of the next chunk's `06 00 00 00`), these
16 bytes, the class name `WaterReflection` and its terminating zero:

```
57 61 74 65 72 52 65 66 6C 65 63 74 69 6F 6E 00
```

### `data\Library\Search_Lights.dat`

* Before: 921087 bytes, MD5 `db82b5f702492fee9d0adec4adb336f5`
* After all patches below: 921086 bytes, MD5 `98f24fabef1a7cf17f59a6a470575063`

Patch F, delete one byte: at `0xDF5DB` the byte `00`.
Go to `0xDF5D3` (8 bytes earlier); you should see `44 69 6D 00 CD CC 4C 3D 00 00 00 00 00 01 00 00`: the 9th byte is the one to delete, between the
last data chunk and the end chunk `00 00 00 00 01 00 00 00 00 00 00 00`.

## Undo

Copy the backup back. A partly applied section is harmless for every patch except C: after step 1 without
step 2 (or the other way round) that flag's chunk is broken, so finish or undo it before you start the game.
