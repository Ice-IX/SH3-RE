# How cl 13.10.3077 orders a TU's global data (.bss / .data)

Tool: `re/tools/clorder.py` (predict, solve, obj facts). Tests: `re/tests/test_clorder.py`
(replays random TUs through the real compiler). Experiments: `re/experiments/clorder/`.

## Summary

| what | section | order |
|---|---|---|
| non-zero constant initialiser (`int x = 5;`, aggregates with data) | .data | definition order |
| uninitialised, no constructor (`int x;`, `static T* p;`, POD arrays/structs) | .bss, first group | **end-of-TU walk of the front end's scope hash table** |
| explicit constant-zero initialiser (`int x = 0;`, `char b[4] = {0};`) | .bss, second group | definition order |
| dynamic initialiser (constructor, `int x = f();`, object arrays) | .bss, third group | **reverse of the walk emission**, where an object is emitted at the first walk visit of *either* its own entry *or* its `$S<n>` CRT-pointer entry |

Function-local statics go to their own sections and are not covered here.

## The hash (c1xx.dll, same code in c1.dll)

Name-table hash, e.g. c1xx `0x10425e9e`, c1 `0x1060ddf3`:

```
h = 0xb170a1bf
for each little-endian dword w of the name:  h = (h + w) * 0x401;  h ^= h >> 6
for each remaining byte c (signed char):      h = (h + c) * 0x401;  h ^= h >> 6
h = h * 0x19660d + 0x3c6ef35f
key = (h ^ (h >> 16)) & 0xffff          # stored in the identifier entry (+8)
```

The string hashed is the plain identifier (`foo`) for globals, file statics, `extern "C"`
variables and namespace members. The type does not matter. Class static data members are the
exception: their entry in the global table is keyed by the full decorated name
(`?x@CC@@2HA`) and made at the in-class declaration.

## Scope tables

A scope table object (vtable `0x105645e4`) has a bucket array at +0x1c and a mask at +0x20.
Insert (`0x10442712`): `bucket = key & mask`, and the entry is pushed at the head of the chain.

* global scope: mask 0x3ff (1024 buckets), created at `0x10423f3d`;
* named namespace: mask 0xff (256 buckets).

Tables never grow. A chain lists the latest declaration first. Insertion happens at the
*first* declaration, so an earlier `extern int x;` counts, not the definition.

## End-of-TU walk

The front end walks the global table from bucket 0 to 1023, each chain from its head. At a
namespace's entry it recurses into the namespace's table, so a namespace's variables are
contiguous and sit where the namespace name hashes. Each entry visited:

* uninitialised variable: emitted (first .bss group);
* dynamically initialised variable, or the `$S<n>` entry belonging to one: the object is
  emitted if this is the first time it is reached (third .bss group, reversed).

The generated names share one per-TU counter. For each dynamically initialised object, in
definition order, it hands out `$E<n>` (the initialiser function), then `$E<n+1>` (the atexit
destructor thunk, only when the type has a non-trivial destructor), then `$S<next>` (the
`.CRT$XCU` pointer). Guarded local statics also take numbers. The `$E` entries never emit
anything; only `$S` entries do. `clorder.objinfo()` reads the real `$S` number for each object
from a compiled .obj (`$S` reloc to `$E`, then `$E`'s first data reloc).

## Why the old pairwise ranking failed for objects

For plain .bss variables the order depends only on `(bucket(name), reverse declaration order)`,
so ranking names in a scratch TU carries over. Pairwise ranking fails for 2+ objects that share
a bucket, because then their order depends on declaration order. A dynamic object's position
is `min(visit(name), visit($S<n>))`, and `n` depends on how many dynamic objects, destructors
and guarded statics come *before* it in the TU. Adding or removing any of those shifts every
later `$S` number, which reshuffles the layout. Names do not affect the numbering, so in the
real TU (fixed definition order) the solver only has to pick names.

## Alignment (c2)

Scalars use their natural alignment. Arrays and structs are aligned to at least 4, and a
`double` to 8. Example: `char[2]` lands on a 4-byte boundary. See `clorder.offsets()`.

**Every object of 64 bytes or more is aligned to 8** (2026-11-15, fableL3; measured: `char[63]`, `int[15]`, a 56-byte struct
array stay on 4, `char[64]`, `int[16]`, `S8[8]`, `float[17]` go to the next 8-byte boundary, whatever the element type). Read
backwards on an image this is evidence about the source:
* a gap of 4 in front of an object of 64 bytes or more is this padding, not an unknown variable;
* an array that fills a range exactly with no padding where one would be due is one array (sh3.exe: `g_subAmmoCfg` is 12
  records, `g_crewIdentity` 4 * 0x79 ints: with the smaller declared bounds plus a filler the filler would be 8-aligned);
* **an object of 64 bytes or more at an address that is not a multiple of 8 is a member of a larger object** (sh3.exe
  0x5f5fcc: the 72-byte `g_awardedMedals[9]`; gameinfo.cpp defines it inside a struct for that reason).

**Zero-initialised definitions keep the definition order** (`int x = 0;`, `T a[n] = {0};`: the second `.bss` group above). So
a file that defines its uninitialised globals this way, in address order, reproduces an original range exactly, padding
included, without knowing the original names the hash walk ordered (NavMap, MapGrid, gameinfo, PageBarracks). A file static
that lies between them needs the same form (`static bool s = false;`), and anything left uninitialised comes in front of the
whole group.

**Data cl initialises "dynamically" but folds** (an object with a vftable and no constructor code, `g_MapGrid`) is written
behind the statically initialised `.data` of the file, whatever the definition order: MapGrid's `g_gridRowTop` 0x53d018 lies
behind `g_MapGrid` and comes out in front of it as a plain initialised array, so its source form was such an initialiser.

## Reading an object's data back from the image (2026-11-15, fableL4; scene, Terrain, Game, MapGrid, PageEffects)

All measured on probe copies (symbol offsets against address deltas, code COMDATs byte-identical) and applied.

* **Function statics are sections of their own, behind the object's plain section.** A function static (initialised or
  not, with or without a guard) is a COMDAT `.data` / `.bss` section; link keeps an object's sections of one name in
  section-table order, so they lie behind all namespace-scope data of the object, in the order the functions are
  emitted, and inside one function not in declaration order (scene.cpp DrawMuseum: `s_statsBack`, `s_quad`, `s_overlay`,
  the guard, whatever the order of the declarations). Read backwards: **a "global" that lies behind a function static
  of its object is a function static too** (scene.obj: `g_quad` / `g_quadPoints` are DrawMuseum's, `g_interiorFiles`
  LoadScene's, `g_triangleObject` / `g_bObjectUnlit` / `g_bObjectFlag2` Answer's; the code is byte-identical, only
  the relocation targets change).
* **String literals of namespace-scope initialisers head the object's `.rdata`, last definition first**; the plain
  `.rdata` section follows them, then the literals and vftables of the functions in emission order. So a pointer table
  whose strings lie among one function's literals is that function's static (scene: "CR.dat" .. behind LoadScene's
  "Body"), and the first bytes of a piece's `.rdata` name the first object's tables (piece A starts at 0x52d588 with
  scene.cpp's `g_ctlTypeName` / `g_unitFileExt` strings, not at the partition's 0x52d5f1).
* **Plain `.rdata` (const objects) is in definition order**, statics and `extern const` alike; an unreferenced static
  const is dropped, an unreferenced `extern const` is kept (Game.cpp 0x51dc48-0x51dde8: four section names, an int
  table nothing references, the menu type names).
* **A static const table of a header is emitted by every object that parses an inline function naming it, used or
  not** (not by one that only sees the table). sh3.exe has TerUtils' 1024-byte heights table a second time in
  Terrain.obj's `.rdata` (0x5314f0, no reference from any code) and not in TerrainMaps.obj / Env.obj: table and
  quantiser are in a header only those two files include (game/TerHeights.h). The same reading for the menu type
  names (Game 0x51dca8, MenuMovie 0x520af8, menucontrols 0x52cb58: one copy per object that uses them).
* **A dynamic initialiser that only reads a file static cl knows is never written folds to static data**, and that
  data is written behind the object's statically initialised `.data` (with the other folded initialisers, in
  definition order); the static stays in `.data` without a reference. MapGrid: `static double g_grid53cfb0[7]` (seven
  doubles nothing references) is the source of `g_gridRowTop[11]` behind `g_MapGrid`. Defined behind `g_MapGrid`'s
  definition the same initialiser is not folded (133 bytes of code, the array in `.bss`); defined in front of it, it is.
  With an external (non-static) source array nothing folds.
* **An uninitialised file static stands in the uninitialised group** (in front of every zero-initialised definition);
  to put one behind an uninitialised global of the same object, zero-initialise it (scene.cpp `g_bLoadErrors`: no code
  change).
* sh3match checks a defined section's symbols against each other: as soon as one global of a plain section is bound to
  its address, a static of the same section at the wrong offset turns its users DIFF (reloc error). Define a range
  completely or not at all.

## Named float constants: what the plain `.rdata` head of an object says (2026-11-17, fableL7)

Read with `tools/fullarray_rdata.py` (the `.rdata` group of the exact-array link aligned against sh3.exe's word by
word) and measured on probe copies.

* **A `static const float` that code reads directly is referenced where it lies; one whose uses fold is still
  emitted and nothing references it.** `x * kGain` and `f > kSlope` read the constant's own plain-`.rdata` slot
  (not the pooled `__real@` literal of the same value); `dt * -kFade` folds to the literal -0.25f and leaves 0.25f
  in the plain section with no reference. Sea foam (0x5309fc: 0.8f read, 0.25f unread, 1.5f read; the -0.25f
  literal behind the object's strings) is exactly that with three plain `static const float`. A literal written
  in the code never binds to a constant of the same value: the two are different symbols.
* **So unreferenced floats at the head of an object's `.rdata` are named constants** (of the TU or of a header
  whose inline functions the object compiles), in definition order. Found this way: MisTDC 0x529e88 (twelve: the
  TDC "unset" -1e10f, read at five sites, 10.0f, read once, and ten that fold), CrewAI 0x52a948 (-1000, 3, 30,
  -1000), MisConsole 0x52c5a0 (-1000 twice), ContactSettings 0x52a758 / Sensors 0x532ec0 (-1000; Sensors with a
  zero dword), PeriscopePage 0x5298b8 (-1e10f), SubCmd 0x5320ec (0, 20, 0.78, 25 read by ExecuteCmd, 5, -1e10f),
  MenuMovie 0x520af0 (0.25f, read twice by `CMenuAnimScroll::Draw`). The run 3 / 30 / -1000 is in two objects and
  -1e10f in three: shared headers. Where the code reads the slot the source names the constant; the others are
  `extern const` definitions marked FITTED (an unused `static const` is not emitted, and which uses folded is not
  recoverable from identical code).
* **A float in front of an object of 64 bytes or more is followed by 4 bytes of alignment** (cl aligns such
  objects to 8): MenuMovie's 0.25f in front of its 320-byte names table. A lone zero dword behind a float is that,
  or a second constant; the layout cannot tell (MapQuad 0x528f68, SubCmd 0x5320ec, Sensors 0x532ec4).
* **A string in the plain section is a named array, not a literal.** Env.obj's "Data/Env/Env.cfg" heads its
  `.rdata` (0x531ac0); as the literal of the global's initializer it would be the object's last word (initializers
  are compiled last). `static const char s_szEnvCfg[]` in front of the global puts it there.
* **A vftable that an object does not have is a class it does not define.** PlatformsInfo.obj stored a vftable of
  its own derived `sIconMaterial` (44 bytes of `.rdata`); sh3.exe stores 0x526640, the client vftable `??_SsMaterial`
  that PageLoading.obj defines first: the icon is a plain `sMaterial`.
* **A section's alignment is its strictest member's, which separates objects in `.bss`.** The foam table
  0x62b588 is 8 mod 16 and is followed by the FFT's `__declspec(align(16))` buffers at 0x62f590: in one object
  with them its section would start 16-aligned, so foam and FFT are two objects.
* Not resolved: MissionGenerator's -1000.0f 0x52a340 (the string that follows starts 8 bytes later, in ours 4:
  the first plain string is part of a larger object), MisNet's 0x52ab7c (any include there moves its thunk batch),
  MisUnits' ".trace" 0x52a0cc (a literal of a function that object compiles and drops; scene's constructor reads
  it), the 120000.0f 0x528fe8 of NavMap (UpdateLayers, not MATCH).
* **fableL8 (2026-11-17), two of these applied as FITTED stand-ins, both with the image's bytes:**
  * *MisNet 0x52ab7c.* `#include "MisContacts.h"` in MisNet.cpp gives exactly the 4-byte plain section (the header's
    `kContactUnknown`, as in MisContacts / MisEvTrigObj / MisUnitsConfig / MisUnits), every function byte-identical,
    but 13 of the TU's byte-identical `??_E` thunks bind elsewhere (the heap tie); the same constant defined by name
    at the head of the file moves 14. **Defined on the file's last line it moves none** (the thunks are generated
    before the front end reads that line), and a plain section heads the object's `.rdata` wherever its definition
    stands: `extern const float g_mn52ab7c` there, marked as the stand-in for the include.
  * *MissionGenerator 0x52a340.* The image has -1000.0f, a zero dword, then the directory name at 0x52a348 and the
    layer table at 0x52a360. Two readings give these bytes: (a) the object's plain section starts with two 4-byte
    constants (-1000.0f and a zero) in front of the two strings; (b) -1000.0f is the last literal of MisUnits.obj
    (then it would be the image's first `__real@c47a0000`, and MisUnits compiled a comparison with -1000.0f last) and
    the zero is the padding of an 8-aligned plain section that starts with the directory name (then the name and the
    table are one object of 64 bytes or more). Applied as (a): two `extern const float` in front of
    `s_szCampaignDir`, FITTED, names unknown; the object's plain section is the image's 800 bytes.
  * *MisUnits ".trace" 0x52a0cc* is the image's only copy of that literal, and scene.cpp's CGameSim constructor reads
    it ("app_id_" stands in scene's own range): MisUnits.obj is its first definer in link order. So that object
    compiles, first of all its functions (the literal follows the plain constant directly), code with
    `strcat(x, ".trace")` whose other literals an earlier object already defined, and the linker drops it. The
    function is not known (SimData's CSimData constructor has the same three lines); not applied.

## Where a section group starts: the strictest contribution's alignment (2026-11-17, fableL17)

Measured with link 7.10.3077 on two small objects (one `int` of `.data`, a 100-byte array of `.bss`; the second
object's 200-byte array once plain, once `__declspec(align(16))`): **link places the first contribution of a
section group (`.rdata`, `.data`, `.bss`, .. as the map lists them) at the strictest alignment of all the
group's contributions, not at the first contribution's own alignment** (`.bss` at +8 with the plain array, at
+0x10 with the aligned one; the first object's array, 8-aligned by cl's 64-byte rule, moved with it).

Read backwards on sh3.exe this decides what the bytes in front of a group are:
* `.rdata` starts at 0x51da78, four bytes behind the IAT's end 0x51da74: alignment (8), not a constant of input.obj.
* `.data` ends at 0x543b04 (the security cookie 0x543b00 is its last dword) and **`.bss` starts at 0x543b10**:
  the twelve bytes between are the alignment 16 of SeaFFT.obj's `.bss` (its `movaps` buffers 0x62f590 .. are
  `__declspec(align(16))`: without the attribute `SeaFFT2D_SSE` 0x505e80 is 221 bytes instead of 232). input.cpp
  had an invented `double g_LoadTime` at 0x543b08 "in front of `g_StartDir` 0x543b10", and the layout capped the
  `.bss` blobs at 8 for it; both are gone (`ALIGN_CAP`, sh3exe_partition: `.bss` from 0x543b10). The same rule
  explains the 8 bytes 0x62f588 between the foam table and the FFT buffers (alignment inside the group).
* So the reference sizes of `sh3exe_partition.SECTIONS` that `fullarray_report.py` prints as "original" contain
  alignment on four rows: `.rdata` (from 0x51da74: 4 bytes), `.data` (to 0x543b08: 4 bytes), `.text$yc` (to
  0x51bd90: 6 bytes), `.text$x` (to 0x51a250: 6 bytes), and `.CRT$XCU` contains atls.lib's 12 bytes of
  `.CRT$XCL`. The map of the default relink (which reproduces the image) is the reference for a group's true
  length: against it the exact-array link differed in `.rdata` (+24) and `.bss` only.

Data found by the group's length (fableL17, FITTED stand-ins, names and types unknown, nothing references them):
two 8-byte `.bss` objects 0x564c80 / 0x564c88 with two `.data` pointers to them 0x53d130 / 0x53d134
(CampaignRadioMessages.cpp; they may be the head of SM_Mission.obj's data instead) and 32 bytes of `.bss`
0x62fc98 behind TerrainMaps' `s_pTiles` (TerrainMaps.cpp; or the head of TerUtils.obj's). With them and without
`g_LoadTime` the exact-array link's `.bss` has sh3.exe's start and length (0x543b10, 0xed618).

## Using the tool

* `python re/tools/clorder.py obj X.obj` prints the .bss/.data layout and `$S` to object.
* `predict(syms)` takes the variables in definition order (`kind` bss/zero/data/dyn,
  optional `ns`, `hashname`, `class_static`, `dtor`, `snum`, `decl`).
* `solve(order, bases, kind, snum, ins=..., fixed=..., taken=...)` returns names that give the
  wanted layout order. The base name is kept where possible, otherwise `_` plus 1 or 2 chars
  (shortest first). It maximises the number of unchanged names (DP plus greedy gap filling).
  Some orders are impossible: a dynamic object can never be emitted later than its `$S` visit.
  Always confirm with a real compile.

## Evidence

* 1357 random `int` names compiled in both definition orders. The buckets recovered from
  order flips identify the hash and the mask 0x3ff exactly, and the bucket order matches
  ascending `key & 0x3ff`.
* Namespace contents follow `key & 0xff`, placed at the namespace's own bucket.
* `T x;`, `int x = f();`, arrays and destructor types (300 to 900 objects) match the `$S`
  rule exactly. Variants that also let `$E` visits emit fail.
* `re/tests/test_clorder.py` covers 24 random mixed TUs and one 900-symbol TU (globals,
  statics, zero/.data, dynamic objects with and without destructors, arrays, class statics,
  namespaces, extern-first), plus solver round trips. All of them match cl byte for byte in
  symbol order.
* Game.cpp: the model predicts the current layout of its 80 `TMenuRuntimeClass` statics
  exactly, and the renaming produced by `solve` was verified by compiling a scratch copy.
