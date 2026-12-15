# SH3Sim.act (first pass 2026-10-28, LTCG passes 2026-11-03)

**Two relinks.** The *hybrid* (`layouts/sh3sim.py`) is the original's code and data bytes (blobs) with the ltcgmatch MATCH functions of the reconstructed TUs spliced in (608 of ~1067, sixteenth pass; every /GL object has a source file, 36 TU files for 38 objects: Sim, Airplane, CostalDefense, Hydro, Ship, Submarine, the seven weapons BoldsLauncher..SubTorpedoSys, Turret, the six AI commanders AIAirplane..AIUnit, the eight ammunition TUs Bold..AcousticTorpedo, the code-only SimNetEx, SimMessages, SimNet, SimLabel, Extensible (with Snorkel, ConningTower, Pendulum), Funnel, Sensor, SimUnit). Its residue says nothing about reconstruction. The *from-source* link (`layouts/sh3sim_src.py`, thirteenth pass) generates every game byte from the 36 TU files; see "From-source link".

`SH3Sim.act` is 278,528 bytes and has no exports. Its Rich header lists:
* 38 C++ objects compiled **/GL** (100/3077);
* 2 plain C++ objects plus the CRT's (96/3077 x3);
* Import0 275 for 159 imports.

Reference: `E:\SH3\vanilla\steam\SH3Sim.act`, identical to the 1.4b patch copy. The GWX copy is
patched by H.sie and Stiebler and is never used. The only `__FILE__` is `../Sim/Sim.h`.

* **Ghidra export:** `re/analysis/SH3Sim/`.
* **Source:** `src/silenthunter_root/silenthunter3/src/SH3Sim/`: `build.json` (`ltcg_flags /GL`),
  `Sim.cpp`, `Airplane.cpp`, `CostalDefense.cpp`, `Hydro.cpp`, `Ship.cpp`, `SimMessages.h/.cpp`, `SimNet.cpp`,
  `SimUnit.cpp`, `Submarine.cpp`, the weapons `BoldsLauncher.cpp`, `Cannon.cpp`, `DCRack.cpp`,
  `Hedgehog.cpp`, `KGun.cpp`, `Searchlight.cpp`, `SubTorpedoSys.cpp`, `Turret.cpp`, the commanders `AIAirplane.cpp`,
  `AICostalDefense.cpp`, `AIFight.cpp`, `AIHumanSub.cpp`, `AIShip.cpp`, `AIUnit.cpp`, the ammunition `Bold.cpp`,
  `Bomb.cpp`, `DepthCharge.cpp`, `Shell.cpp`, `Torpedo.cpp`, `LuTorpedo.cpp`, `FaTorpedo.cpp`, `AcousticTorpedo.cpp`
  (with the FITTED headers `src/Sim/Amun.h`, `src/Sim/Torpedo.h`), the code-only `SimNetEx.cpp`,
  `SimLabel.cpp`, `Extensible.cpp`, `Funnel.cpp`, `Sensor.cpp` (FITTED headers `src/Sim/Extensible.h`,
  `src/Sim/SimParts.h`, `src/Sim/SimMath.h`) and the FITTED stand-in `SimRefs.cpp`; the FITTED headers `src/Sim/SimAttached.h`, `src/Sim/Turret.h` and `src/Sim/AICmdr.h`;
  the shared headers `src/Sim/Sim.h` (attested: `../Sim/Sim.h` through `/I ../Sim/`) and
  `src/Sim/SimUnit.h`, `src/Sim/SimUnitNet.h` and `src/Sim/Hydro.h` (FITTED). See "Reconstruction". LTCG code needs `ltcgmatch.py`: the first
  functions (0x10001000-) are header inlines with LTCG register conventions; 0x100010b0 takes
  `this` in esi and the source object in edi.
* **Relink:** `python re/tools/relink.py re/layouts/sh3sim.py` gives **2,433 differing bytes**
  (709 functions spliced, twenty-third pass). From source: `python re/tools/relink.py
  re/layouts/sh3sim_src.py` (182,040, positional, twenty-third pass; 188,640 twenty-second; 195,649 twenty-first; 198,427 twentieth; 208,515 seventeenth; 213,829 sixteenth; 217,267 fifteenth; `tools/sim13_src.py --run` prints the structure).
  These match: file size, `e_lfanew`, the section table with virtual sizes, the Rich record set
  (after POST, see below), every import with its hint, the CRT addresses and `.reloc`. The rest
  is the IAT and hint/name order.
* **Tests:** `re/tests/test_relink_sh3sim.py` covers residue â‰¤ 2,500 and structure;
  `re/tests/test_relink_sh3sim_ltcg.py` covers the LTCG reconstruction (one ltcgmatch run of all
  LTCG TUs in link order): MATCH counts per TU (Sim 55, Airplane 39, CostalDefense 11, Hydro 7, Ship 13, Submarine 15,
  BoldsLauncher 10, Cannon 21, DCRack 8, Hedgehog 9, KGun 11, Searchlight 9, SubTorpedoSys 11, Turret 7,
  AIAirplane 11, AICostalDefense 7, AIFight 13, AIHumanSub 5, AIShip 11, AIUnit 8, Bold 15, Bomb 13, DepthCharge 5,
  Shell 8, Torpedo 14, LuTorpedo 14, FaTorpedo 10, AcousticTorpedo 5, SimNetEx 2, SimMessages 89, SimNet 15,
  SimLabel 9, Extensible 33, Funnel 10, Sensor 7, SimUnit 20; eleventh pass also Hydro 8, Ship 15, Submarine 16,
  Cannon 22, Turret 8; twelfth pass: the minimums written by `sim9_reg.py`, e.g. Sim 56, Cannon 23,
  AICostalDefense 8, AIHumanSub 6, AIUnit 9, DepthCharge 6, Torpedo 16, LuTorpedo 16, SimNetEx 3, SimMessages 92),
  splice count (591; thirteenth pass SimNet 16; fourteenth pass Torpedo 18, LuTorpedo 18, AcousticTorpedo 6,
  Cannon 24, DCRack 14, Searchlight 12, SimNet 21; fifteenth pass 595: Hedgehog 10, AICostalDefense 9, AIFight 14, AIShip 12),
  spliced functions identical (IAT operands masked), residue â‰¤ 2,500, and byte identity as an
  expected failure. `re/tests/test_relink_sh3sim_src.py` covers the from-source link (residue bound,
  structure, TU starts; identity as an expected failure).

## The LTCG link, reproduced with blobs (docs/ltcg.md section 5)

The original shows the LTCG pattern:
* **Code.** All LTCG code comes first (0x10001000-0x1003168e). Then come the thunks and the
  pass-1 CRT members (atonexit, crtdll, dllmain, sehprolg), then the members only generated code
  needs (dllsupp, ftol2 at 0x10031b40, and the `_CIpow`/`_CIasin` thunks, whose imports load
  after KERNEL32's), then `.text$yc`/`$yd` (0x10031bd0-0x10032a5b).
* **Data.** crtdll's scope tables follow the IAT (0x100332a0) **before** the game's `.rdata`
  (0x100332cc). loadcfg and the cookie follow the game data.

How the layout reproduces this (es_actblob):
* **Two blob objects, code and data.** The data object is a one-member library searched after
  msvcrt.lib (`lib_objects`, `BlobLibPart`), so the pass-1 CRT data come first.
* **Late symbols.** These are referenced through weak aliases (`LateLib`, as Kernel's
  klate.lib) and resolve one library round later.
* **The game `.data` is named `.CRT$ZZ`.** link aligns each section-name group to its largest
  contribution. The late dllsupp's empty `.data` (align 16) would otherwise move the game data,
  which starts unaligned at 0x1003c0f4. This is a layout device.
* **The LateLib objects carry no `@comp.id`** and give a 0/0 Rich record. POST removes it
  (`es_actblob.drop_late_rich`) and puts the PE header back at 0xE0.
* **Phantoms.** 116 phantoms plus one all-phantom import library (two extra 93/3077 records).
  * Its DLL name string stays in `.idata$6`. `.rdata` is exactly 12 bytes longer with it, so
    the name has 10-11 characters: DrawLib.dll.
  * Evidence for the next pass: the original's name strings show 0x24 extra bytes between the
    Utils and MSVCR71 names. The phantom library is therefore probably after Utils in library
    order, not after property as now.
  * The placement is `es_iatfit.py fit 116 --dll DrawLib.dll@107` with export caps: 50 IAT
    slots differ. `StateMachine.dll` would give 29, but 6 bytes too many in `.rdata`.
  * The `.reloc` ballast is 2361.

## TU map (2026-11-03)

LTCG decides the function order at link time. Still, each /GL object's code stays contiguous and
in command-line order, and its dynamic initializers go to `.text$yc` in object order (ltcg.md
section 2). SH3Sim has no exports and a single `__FILE__` (`../Sim/Sim.h`), so the map rests on
three sources:
* **`.CRT$XCU`** (0x1003c004-0x1003c0e8, 57 slots): one initializer per runtime class and per
  message creator, in object order. Each runtime-class initializer constructs a `CRuntimeProps`
  object whose `ExportClass(name, info, category, props)` names the class (`tools/sim2_xcu.py`).
* **The runtime-class constructors** the initializers call: their addresses are anchors inside
  each object's code (`tools/sim2_funcs.py` lists the functions around an address).
* **`.rdata`:** strings come in per-object blocks, but the block order is *not* the object
  order (the torpedo and `obj_` groups are sorted or reversed). `.rdata` only confirms which
  strings belong together.

| # | TU (stand-in name: the class) | XCU slot | anchor | notes |
|---|---|---|---|---|
| 1 | **Sim** (`_SimMan` + the Sim.cfg settings) | 0, 1 | 0x10001000-0x10002c6f | reconstructed (FITTED name `Sim.cpp`): Sim.h's inlines and the base controllers' members, `_SimMan`, the Sim.cfg reader 0x10002210, the hierarchy helpers 0x100025c0-0x10002c61 |
| 2 | **Airplane** (`unit_Airplane`) | 2 | 0x100031e0 | reconstructed (seventh pass; 0x10002c70-0x1000441f). Starts at 0x10002c70: the CSimObjMsg dtor (0x10002c70) and its ??_G are COMDATs no earlier TU uses; 0x10002d30-0x10002f90 are message-holder inlines used by Airplane/Ship |
| 3 | **CostalDefense** (`unit_CostalDefense`) | 3 (inline) | 0x10004420-0x1000474f | reconstructed; 0x10004750-0x100047bf (a 0x2b8-byte class, id 0x2dd7aa02) open the next object; base ctor 0x10030220 lies in TU 38 |
| 4 | **Hydro** (`obj_Hydro`) | 4 | 0x100047c0 | reconstructed in part (0x10004750-0x1000656f) |
| 5 | **Ship** (`unit_Ship`) | 5 | 0x10006800 | reconstructed in part (0x10006570-0x100086ff; opens with net-class inlines) |
| 6 | **Submarine** (`unit_Submarine`) | 6 | 0x10008710 | reconstructed (eighth pass; 0x10008530-0x1000babf: opens with CSimSubNet's inlines) |
| 7 | **BoldsLauncher** (`wpn_BoldsLauncher`) | 7 | 0x1000bbf0 | reconstructed (0x1000bac0-0x1000c0af) |
| 8 | **Cannon** (`wpn_Cannon`) | 8 | 0x1000c440 | reconstructed (0x1000c0b0-0x1000e95f; opens with the turret/cannon net classes and obj_Turret's IsKindOf) |
| 9 | **DCRack** (`wpn_DCRack`) | 9 | 0x1000ea10 | reconstructed (0x1000e960-0x1000f43f) |
| 10 | **Hedgehog** (`wpn_Hedgehog`) | 10 | 0x1000f530 | reconstructed (0x1000f440-0x1001021f) |
| 11 | **KGun** (`wpn_KGun`) | 11 | 0x10010310 | reconstructed (0x10010220-0x10010d9f) |
| 12 | **Searchlight** (`wpn_Searchlight`) | 12 | 0x10010eb0 | reconstructed (0x10010da0-0x1001144f) |
| 13 | **SubTorpedoSys** (`wpn_SubTorpedoSys`) | 13 | 0x10011580 | reconstructed (0x10011450-0x10013b0f) |
| 14 | **Turret** (`obj_Turret`) | 14 | 0x10013b80 | reconstructed in part (0x10013b10-0x100156ff; base of Cannon and Searchlight) |
| 15 | **AIAirplane** (`cmdr_AIAirplane`) | 15 | 0x10015900 | reconstructed in part (ninth pass; 0x10015710-0x1001631f: opens with the IsKindOf chain of AIUnit/AIFight/AIShip) |
| 16 | **AICostalDefense** (`cmdr_AICostalDefense`) | 16 | 0x100164b0 | reconstructed (ninth pass; 0x10016320-0x100165ff, with cmdr_AIFight's NewPoint, ??_G and Update); AIUnit/AIFight class ctors inlined |
| 17 | **AIFight** (`cmdr_AIFight`) | 17 (inline) | 0x10016600 | reconstructed in part (ninth pass; 0x10016600-0x10018d3f: opens with the commander net classes and CAIPoint) |
| 18 | **AIHumanSub** (`cmdr_AIHumanSub`) | 18 | calls AIShip's 0x10019340 | reconstructed in part (ninth pass; 0x10018d40-) |
| 19 | **AIShip** (`cmdr_AIShip`) | 19 | 0x10019340 | reconstructed in part (ninth pass; about 0x10018f60-0x1001ddbf) |
| 20 | **AIUnit** (`cmdr_AIUnit`) | 20 (inline) | 0x1001ddc0 | reconstructed in part (ninth pass; 0x1001ddc0-0x1001e6ff) |
| 21 | **Bold** (`amun_Bold`) | 21 | 0x1001e9e0 | reconstructed (tenth pass; 0x1001e700-0x1001ee1f: opens with the ammunition base CSimAmmo's out-of-line members) |
| 22 | **Bomb** (`amun_Bomb`) | 22 | calls DepthCharge's 0x1001f340 | reconstructed (tenth pass; 0x1001ee20-0x1001f2cf: opens with CSimBombNet's and amun_DepthCharge's inline members) |
| 23 | **DepthCharge** (`amun_DepthCharge`) | 23 | 0x1001f340 | reconstructed in part (tenth pass; 0x1001f2d0-0x1002029f) |
| 24 | **Shell** (`amun_Shell`) | 24 | 0x10020350 | reconstructed in part (tenth pass; 0x100202a0-0x10020b0f; CSimAmmo's ICF'd `??_G` 0x10020580) |
| 25 | **Torpedo** (`amun_Torpedo`) | 25 | 0x10021180 | reconstructed in part (tenth pass; 0x10020b10-0x10022ebf: the torpedo net class, then the inline members of all four torpedo classes) |
| 26 | **LuTorpedo** (`amun_LuTorpedo`, 0xb383d103) | 26 | 0x10022ec0 | reconstructed in part (tenth pass; 0x10022ec0-0x100232af) |
| 27 | **FaTorpedo** (`amun_FaTorpedo`, 0x2f39ae76 : LuTorpedo) | 27 | 0x100232b0 | reconstructed in part (tenth pass; 0x100232b0-0x1002357f) |
| 28 | **AcousticTorpedo** (`amun_AcousticTorpedo`, 0x2f39ae77 : Torpedo) | 28 | 0x10023580 | reconstructed (tenth pass; 0x10023580-0x100236af) |
| 28a | **SimNetEx** (code only: the later classes' net members, the stream helpers) | - | 0x100236b0-0x1002576f | started (eleventh pass, FITTED name `SimNetEx.cpp`): amun_Bomb's net 0x10023990-, amun_Torpedo's 0x10023cf0-, the stream helpers 0x100243f0-0x100246af, the AI nets 0x100246b0-0x100254df, the double helpers 0x100254e0-0x100255ff, obj_Extensible's net 0x10025600-. Separate object or the tail of TU 28 / head of SimMessages: open |
| 29 | **SimMessages** (21 messages) | 29-49 | 0x10025770-0x1002716f | reconstructed (FITTED name) |
| 30 | **SimNet** (code only: the network controllers) | - | 0x10027170-0x1002dd9f | partly reconstructed (FITTED name `SimNet.cpp`): CSimNetCtl 0x1002cd90-0x1002d57f, CSimManNet 0x1002d580-0x1002dd6f, CSimNetCtl's adjustor thunks 0x1002dd70-0x1002dd9f; no initializer. Sixth pass: the end moved from 0x1002e45f (see "SimNet.cpp") |
| 31 | **SimLabel** (`_SimLabel`) | 50 | 0x1002e460 | reconstructed (eighth and eleventh passes: `_SimLabel`, CSimAttached's members 0x1002e4e0-0x1002e72f with the attaching ctor 0x1002e570). Starts at 0x1002dda0: a class-definition block of inline members (GetClassID/IsKindOf/Clone/CreateInstance) of SimLabel, Extensible, Snorkel, ConningTower, Pendulum, Funnel (0x3f169c61) and Sensor (0x1bcc4223), then the extensible's net class 0x2dd7cd01 (ctor 0x1002e3a0, GetClassID/IsKindOf 0x1002e420/30); our link emits the other classes' members in their own objects (annotated there) |
| 32 | **Extensible** (`obj_Extensible`, 0x37ba9324) | 51 | 0x1002e730 | reconstructed (eleventh pass; 0x1002e730-0x1002f66f, with Snorkel, ConningTower, Pendulum and the Action members of unit_Ship's two rotating parts 0x1002f020/0x1002f070) |
| 33-35 | Snorkel (0x37ba9325 : Extensible), ConningTower (0x37ba9785), Pendulum (0x37c6bffa) | 52, 53, 54 (class ctors inline) | 0x1002ecc0, 0x1002f130, 0x1002f1a0 | written in Extensible.cpp; separate objects or part of 32: open |
| 36 | **Funnel** (`obj_Funnel`) | 55 | 0x1002f670 | reconstructed (eleventh pass; 0x1002f670-0x1002faaf) |
| 37 | **Sensor** (`obj_Sensor`) | 56 | 0x1002fab0 | reconstructed (eleventh pass; 0x1002fab0-0x1003002f) |
| 38 | **SimUnit** (code only: the unit base classes) | - | 0x10030030-0x1003168e | reconstructed (FITTED name `SimUnit.cpp`); starts with CSimImpulse's GetClassID (0x10030030), not 0x10030150 |

That gives 36 initializer groups plus up to three code-only regions (28a SimNetEx, 30 SimNet, 38
SimUnit), for 38 /GL objects: all separate would be 39, so at least one merge (Snorkel/
ConningTower/Pendulum with Extensible, or 28a with a neighbour). The source keeps the three parts
in Extensible.cpp and 28a as its own file (36 TU files). The two plain (96/3077) objects are not
placed yet.

## Pipeline (2026-11-03)

* **Matching.** `ltcgmatch.py` works on SH3Sim as it is: image key `sh3sim`, annotation tag
  `SH3SIM`, run from `src/SH3Sim`:
  `python re/tools/ltcgmatch.py SimMessages.cpp [--show]`. A run takes about 6 s.
  * Unresolved symbols (engine imports, other TUs) are stubbed as for Kernel.
  * `__imp_` stubs resolve to the original's IAT.
* **Two small additive changes to ltcgmatch.py** (no Kernel TU uses either):
  * an annotation can name its function by a decorated-name prefix, because `Class::Member`
    hints cannot name template members:
    `// FUNCTION: SH3SIM 0x10026420 ?GetType@?$TSimCreator@VsObjDestroyMsg@@`;
  * a string literal near the end of a small scratch image no longer crashes `data_size`.
* **Link order.** List the TUs in object order (the table above). The first TU listed emits the
  shared header inlines: `python re/tools/ltcgmatch.py Sim.cpp CostalDefense.cpp SimMessages.cpp
  SimNet.cpp SimUnit.cpp SimRefs.cpp` (the same list as `layouts/sh3sim.py` LTCG_TUS and the test's `TUS`).
* **Callers decide what exists.** A function whose callers all live in unwritten TUs is dropped
  by /OPT:REF and its annotation binds elsewhere. `SimRefs.cpp` (FITTED, no annotations, listed
  last) calls those helpers under `#pragma inline_depth(0)`, so LTCG keeps them out of line with
  their conventions. Pure functions need their results used (SimClamp/SimMax were removed as dead
  calls otherwise). Drop each call once the real caller's TU exists.
* **Helpers** (`re/tools/sim2_*.py`):
  * `sim2_xcu.py`: the initializers;
  * `sim2_funcs.py`: Ghidra's functions with their strings and calls;
  * `sim2_dis.py`: disassembly with IAT and string names, also for functions Ghidra missed;
  * `sim2_msgs.py`: the 21 messages (ids, sizes, constructor stores, vftable overrides).
  * `sim3_vft.py`: vftable slots with import thunk names, and (`--refs`) the code that stores
    each table;
  * `sim7_fns.py <lo> <hi> [--callers]`: every function start in a range from all evidence
    (Ghidra, int3 padding, direct call targets, .rdata dwords) with size, callers and vftables.
    Ghidra misses most of the inline members.

## Reconstruction (2026-11-03)

### Sim.cpp and Sim.h (third pass): 50/64 MATCH; fifth pass 52/65; sixth pass 55/68 (CSimNetCtl's adjustor thunks)

`Sim/Sim.h` (attested name; `_SimMan`'s Clone and CreateInstance call `EngAlloc(size,
"../Sim/Sim.h", 237/252)`, the only `__FILE__` lines of the DLL) holds, FITTED names throughout:
* `CSimController : sRenderController` (class id 0x2dd7aa04, vftable 0x100334d8, 25 slots): the
  owner `CGameSim` (sh3.exe's scene root, id 0x775abc28; a FITTED stand-in struct with the members
  SH3Sim reads), GameplaySettings, the master flag and the network controller `m_pNet`. Slots
  16-20 return statics, 21 Destroy, 22 Init, 23 Update, 24 CreateNet. It has **no declared
  destructor**: every derived `??_G` calls `~sRenderController` without a vptr store.
  `sController`/`sRenderController::IsKindOf` are inline in the original (0x13, 0x11 compared
  in place; no image imports them); Sim.h writes the chain out instead of changing Kernel.h.
* `CSimLink : sRefTarget` (0x44 bytes, vftable 0x100332cc): a link that sits in the target's
  subObjects, clears `*m_ppNotify` and messages its owner when the target dies.
* `CSimLinked` (id 0x2b7bcb83): a controller with a CSimLink, `FindController` (0x10001580).
* `CSimNetCtl : sController, CSimObjMsg, ISaveLoad` (id 0x2dd7ca00) and `_SimMan`'s
  `CSimManNet` (id 0x48ebbdf3): the network side of a controller, created by slot 24 and kept
  in the owner's `m_pNet`. Their out-of-line members are TU 30 (base ctor 0x1002ce00).
* `_SimMan` (id 0x3880b761, 0xdc0 bytes): 50 light links, the 65x65 wave grid statics.
* Sim.cfg: the static loader's ctor 0x10002210 reads `./Data/Cfg/Sim.cfg` into initialised
  `.data` (0x1003c100-0x1003c1d8).

Findings:
* **Header inline or Sim.cpp function?** LTCG inlines across objects, so code alone cannot tell.
  Placement can: a COMDAT lands in the first object that *references* it. The first object holds
  ToScene/FromScene, the CSimLinked ctor, FindController and CSimLink::Set although Sim.cpp
  itself never calls them, so they are Sim.cpp's own (non-inline) functions; the inline
  `CSimNetCtl::IsKindOf` (0x10001030) is there because the derived IsKindOf references it.
* **`_SimMan::SetInstance`** (0x10001860, `this` in eax) stays out of line in the original; our
  LTCG inlines it into the three callers: `__declspec(noinline)` (FITTED).
* **Source order shows as branch layout**: `CSimController::Message` is a `switch` (QUERYKIND
  tested first, laid out last); the loop `max` form `f > k ? f : k` gives `test ah,0x41; je`.
* **Stores of chained zeroing** come out last-to-first (`a = b = c = 0` stores c first).
* Fifth pass: with SimNet.cpp in the link, Destroy (Send gets `this` in esi) and
  `_SimMan::CreateNet` match. `~CSimObjMsg` (0x10002c70) is annotated here, not in
  SimMessages.cpp: in our link Sim.obj emits it first (CSimManNet's `??_G` inlines
  `~CSimNetCtl`, which calls it), and in the original it directly follows Sim's last function.
  Its condition is `id != 0xFFFF && machine != 0xFF` (SimMessages.h fixed); it still DIFFs
  (`this` in esi in the original, ecx in ours; vptr stores scheduled before the test).
* Sim.h's attested lines 237/252 must not move: Sim.h edits above them must keep the line
  count (Clone and CreateInstance DIFF by one byte otherwise).
* Remaining DIFFs: `~_SimMan` takes `this` on the stack in the original (its `??_G` DIFFs
  with it), scheduling (Init,
  `_SimMan::Message` prologue, Action), operand registers (ToScene: `out` in ecx in the original),
  loop alignment (FindController), LTCG inlining budget (SimSetVisibleIf inlines SimSetVisible).
  STUB: `_SimMan::Update` (0x10001a10). Not annotated: WaveHeight 0x100018c0 (no caller yet),
  0x10001f90 (float round), 0x10002b60/0x10002c10 (point transforms, register conventions).

### CostalDefense.cpp: 11/11 MATCH (7 in the third pass)

`unit_CostalDefense : CSimUnit, SSimFound, SCostal178` (0x194 bytes). The unit bases live in TU 38
(SimUnit.cpp) and are declared in the FITTED `Sim/SimUnit.h`: `CSimUnitBase` (id 0x2dd74af8, 37
slots) and `CSimUnit` (id 0xcfebb343, 40 slots). With TU 38 in the link, the ctors and Clone get
the original's custom conventions (base ctor: `this` esi, list eax, owner edi; copy ctor: `this`
ebx). `SSimFound::Find` (0x10004420, `this` in edi, object in ebx) matches with its LTCG
convention. Fourth-pass fixes:
* CSimUnit's ctor zeroes its vectors with `v[0] = v[1] = v[2] = 0` (the stores come out [2],
  [1], [0]).
* SCostal178 zeroes its four floats with `memset(m_184, 0, 16)` in its body. An inline memset gets
  its own `xor eax,eax` and pointer (codegen-recipes.md item 17). As a member with its own ctor,
  the four floats were zeroed before the other fields.

### SimUnit.cpp (fourth pass): 20/31 MATCH

State checked at the start of the fifth pass (after the fourth pass's helper was interrupted):
ltcgmatch over the five TUs gave Sim 50/64, CostalDefense 11/11, SimMessages 86/101, SimUnit
20/31, 167 functions spliced and residue 2,433, as recorded here and in the test's minimums.

TU 38, the last /GL object (0x10030030-0x1003168e, code only). FITTED names throughout:
* `CSimImpulse : sController` (id 0x2dd74af9, 0x5c bytes, vftable 0x1003955c).
  * `CSimUnitBase::AddDelayedImpulse` (slot 31) creates it. After its delay it calls
    `ApplyImpulse` on its target and deletes itself.
  * The ctor's stack parameters come in the order (delay, r), so the declaration is
    `(unit, j, delay, r)`.
  * Its members are scalars. An array member makes the implicit copy ctor (inlined in Clone)
    copy through `lea` pointers.
* `CSimUnitBase : CSimController` (0x10c bytes) is a rigid body. Its fields:
  * +0x58 mass, +0x5C the inverse inertia (`SSimMat3`), +0x80 the centre offset;
  * +0x8C the frame, an `SSimFrame`: Transform3D's layout with an inline `flag = false` ctor
    (the client-view Transform3D ctor is an import);
  * +0xC0 momentum, +0xCC angular momentum, +0xD8 force, +0xE4 torque, +0xF4 velocity, +0x100
    angular velocity.

  Slots 25-36: GetEnergy, GetPointVelocity, vf27, GetImpulseFactor, ApplyImpulse, AddForce,
  AddDelayedImpulse, (32 elsewhere), MoveTo, SetState, (35), ToTarget.
* `CSimUnit : CSimUnitBase` (0x130 bytes) adds the bounding box: +0x10C min, +0x118 max, +0x124
  size. It reads them from the geometry at +0x70/+0x7C, scaled by 10. `SetBox` (0x100312f0,
  `this` in eax, box in ecx) also sets the box inertia.

Findings:
* **The TU's opening functions** are GetClassID/IsKindOf/Clone of CSimImpulse, then
  GetClassID/Clone of CSimUnitBase and CSimUnit. GetClassID and Clone are out-of-line members
  defined at the top of the file. The units' IsKindOf are inline COMDATs; they land in Airplane
  (0x10003000, 0x10003040), the first object that references them.
* **A 36-byte zero through a fresh register and a pointer copy** (`xor ecx,ecx; lea eax,[m];
  mov edx,eax`) is an inline `memset(m, 0, 36)` (SSimMat3::Zero). Plain stores, a loop and
  pointer stores all reuse the zero register the ctor already has.
* **A matrix product stored as [2], [0], [1] after all three rows are computed** (out may alias
  the vector). It is an inline (`SimMul`) that computes rows 0 and 1 into locals, stores row 2
  directly, then stores the two locals. A struct return adds a stack temporary.
* **`SimBoxInertia(a, b)`**: the pattern `fld a; fld b; fld st0; fmul st1; ...` followed by
  `fstp st0` twice (dead parameter copies) is an inline float function that takes its sides
  by value.
* **`CSimUnitBase::SetState`** is called directly by Init (a qualified call) and stays out of line
  in the original. Our LTCG inlines it, so it is `__declspec(noinline)` (FITTED).
* **DIFF:**
  * GetEnergy, GetImpulseFactor, ApplyImpulse, AddForce: the term order of float sums and
    products. No source order and no parentheses moved cl's pair order; this may be an
    ordinal tie (codegen-recipes.md item 11).
  * ToTarget and MoveTo: register allocation and product order.
  * GetWetArea: the original's second clamp re-reads y0 from memory.
* **STUB:**
  * CreateNet (0x10030490): a 0x128-byte CSimNetCtl of TU 30;
  * vf27 (0x10030780);
  * Update (0x10030b50);
  * GetLight (0x100314c0): the light loop, with the fast inverse square root 0x5f3485bd.

### SimNet.cpp (fifth pass): 13/15 MATCH

TU 30 (0x10027170-0x1002e45f, code only). FITTED file, member and slot names. Written so far:
the tail with `CSimNetCtl`'s and `CSimManNet`'s out-of-line members (0x1002cd90-0x1002d5df).
* **`CSimNetCtl : sController, CSimObjMsg, ISaveLoad`** (0x84 bytes; vftables 0x10038b18,
  +0x40 0x10038b04 IBaseObject, +0x44 0x10038a98 IMessage, +0x7c 0x10038a88 ISaveLoad).
  * The ctor (0x1002ce00, `this` edi, controller ebx) puts the net controller into the served
    controller's own `controllers` list, copies its target, clears +0x34/+0x38, sets
    `running` and stores itself in `m_pNet`. Our LTCG inlined it into its only caller
    (`_SimMan::CreateNet`), so it is `__declspec(noinline)` (FITTED).
  * The destructor is inline: the `??_G` (0x1001ee80, ICF-folded with CSimManNet's) stores
    the four vptrs, calls `~CSimObjMsg` and `~sRefTarget` (not `~sController`), and restores
    ISaveLoad's imported vftable without a call (`MSGNET_INLINE_ISAVELOAD_DTOR`, set
    since the sixth pass). It lies in the Bold TU's range (ICF survivor) and is not annotated.
  * Slots: 3 Message forwards to 15 when master; 14 `OnNetMessage` (receives
    `sObjDestroyMsg` 0x96C: Send, then detach/remove or delete the target); 15
    `SendNetMessage` (posts a new `sObjDestroyMsg` to the ID); 17 `SerializeState` (per class).
  * `Send` (0x1002d170, `this` in esi) sends `SIMMSG_SETNET {master, create}` through
    `SimMessageAll` under the ID's world.
  * `HandleMessage` (+0x40) runs slot 14 on the slave side, after `Start` (0x1002d4a0, `this`
    in esi) has run the target's controllers once. `Start` has two callers in the original
    and stays out of line; our LTCG inlined it into Serialize: `__declspec(noinline)` (FITTED).
  * `Serialize` (+0x44) writes the class id 0x2dd7aa04 big-endian, then slot 17; reading
    checks it. DIFF: it reads through SimReadInt (0x10024580), whose register convention is
    the open SimMessages item (stream in eax, value in ecx in the original).
* **Findings:**
  * `m->m_To = m_ID` is a local copy first: `SSimID id = m_ID; m_To.id = id.id;
    m_To.machine = id.machine` gives the original's dword load, dead stack store and
    word/byte stores (SIDNet's `operator=` is an import; a struct assignment is one dword move).
  * `HandleMessage`: one `if (!master && (started || !b34 || Start()))` shares the `return
    true` tail; nested ifs duplicate it.
  * A function directly followed by another without int3 padding shows "original continues"
    until the next function's address is in a progress report (ConfigObject 0x1002d3a0 before
    InstantSave 0x1002d3d0 was reported). Run ltcgmatch twice after adding such pairs.
* **STUB:** `CSimManNet::SerializeState` (0x1002d5e0).
* **Sixth pass (2026-11-03).**
  * CSimNetCtl's three adjustor thunks to its `??_G` (0x1002dd70 `this-0x40`, 0x1002dd80 `-0x44`,
    0x1002dd90 `-0x7c`) MATCH. They are annotated in Sim.cpp: our link emits them in Sim.obj, the
    first object that stores the vftables.
  * **TU 30 ends at 0x1002dd9f, not 0x1002e45f.** `CSimManNet::SerializeState` (0x1002d5e0, STUB)
    runs to 0x1002dd6f (Ghidra cut it at 0x1002d645), then come the thunks. 0x1002dda0-0x1002e39f
    is a class-definition block of inline members of other objects' classes. It holds the
    runtime-class GetClassID/CreateInstance (vftables 0x10038fa0, 0x10038bc8, 0x10038ef0,
    0x10038fc4, 0x10038c58) and the controllers' GetClassID/IsKindOf/Clone of SimLabel
    (0x35d41ab3), Extensible (0x37c6bada; 0x37ba9324), Snorkel (0x37ba9325), ConningTower
    (0x37ba9785), Pendulum (0x37c6bffa), Funnel (0x3f169c61) and Sensor (0x1bcc4223). It calls
    ctors at 0x1002e4e0/0x1002e830/0x1002e8a0/0x1002f730/0x1002f7f0/0x1002fdf0/0x1002fe80. Then a net
    class 0x2dd7cd01 : CSimNetCtl: ctor 0x1002e3a0 (`this` eax, controller ecx; an
    sHydroStatMsg-like member at +0x84), GetClassID/IsKindOf 0x1002e420/0x1002e430. LTCG emits
    inline members at the class definition of the first referencing object, so this block opens
    the next object (TU 31, or the merged SimLabel..Sensor object).
  * The per-unit net classes: each derives from CSimNetCtl and overrides Action (slot 9),
    OnNetMessage (14), Refresh (16) and SerializeState (17), defined in TU 30
    (0x10027170-0x1002cd8f). Their GetClassID/IsKindOf/ctors/dtors are inline COMDATs in the
    unit TUs. Airplane's chain (0x10002cf0-0x10002fff):
    * 0x2dd7cb01 : CSimNetCtl (GetClassID 0x10002cf0, IsKindOf 0x10002d00);
    * 0x2edd9d43 (ctor 0x10002d30, `this` eax; a message at +0x88, ctor 0x10025830, vftables
      0x10033920 set; calls Refresh 0x10027170; then its own vftables 0x10033b98 set and an
      sHydroStatMsg at +0x128 with target = this; `??_G` 0x10002e30);
    * 0x2dd7ca03 (ctor 0x10002ea0, `this` edi, called from Hydro 0x10005199 and 0x10006653;
      +0x170 a message with vftable 0x10037fbc and two doubles; calls Refresh 0x10027cb0; dtor
      0x10002f90, `??_G` 0x10002f70).
  * TU 30 helper callers: 0x1002cda0 (timer, 8 callers in TUs 28-30), 0x1002cf70/0x1002d010
    (6 callers each, also from 0x10023bd3/0x10024312: TU 28's area), 0x1002ce60 (0x100275f0,
    0x1002cf86), 0x1002d400/0x1002d440 (only CSimManNet::SerializeState).
* **Not written:** the per-unit net classes' members (0x10027170-0x1002cd8f, with the large
  Serialize functions on the stream helpers), 0x1002cda0, 0x1002ce60, 0x1002cf70, 0x1002d010,
  0x1002d400, 0x1002d440 and `CSimManNet::SerializeState`'s body (0x7a0 bytes).

### Seventh pass (2026-11-03): Airplane 39/51, Hydro 7/16, Ship 6/19

Link order now `Sim, Airplane, CostalDefense, Hydro, Ship, SimMessages, SimNet, SimUnit, SimRefs`.
242 functions spliced (185 before), residue 2,433.
* **The class chain.** `CSimUnit` (0xcfebb343) <- `obj_Hydro` (0x2dd7aa02, 0x2b8 bytes, vftable
  0x10033e28, 41 slots; second base `SSimFound` at +0x130) <- `unit_Ship` (0x2dd99997, 0x348,
  43 slots; a non-polymorphic second base at +0x2b8, constructed before unit_Ship's vptr is
  stored) <- `unit_Airplane` (0x393e3683, 0x3ec). The runtime classes chain the same way:
  `unit_AirplaneClass : unit_ShipClass : obj_HydroClass`, and each class ctor takes `this` on the
  stack (0x100031e0 calls 0x10006800, which calls 0x100047c0). Declared in `Sim/Hydro.h`.
* **The units' net classes** (`Sim/SimUnitNet.h`): `CSimUnitNet` (0x2dd7cb01, 0x128 bytes:
  `sObjPosMsg` at +0x88, two vectors at +0x110; created by `CSimUnitBase::CreateNet`),
  `CSimHydroNet` (0x2edd9d43, + `sHydroStatMsg` at +0x128; ctor 0x10002d30, `this` eax,
  controller ebx) and `CSimAirplaneNet` (0x2dd7ca03, + `sAirplaneCmdMsg` at +0x170; ctor
  0x10002ea0). Each ctor ends in a direct call of its own `Refresh` (TU 30: 0x10027170,
  0x10027cb0, written in SimNet.cpp), which sets each message's resend periods and target
  (`SimNetSetup`: +0x2c period, +0x30 0.25, the target, and +0x28/+0x24 on the master).
* **Messages.** `CSimMsg`'s +0x28/+0x2c/+0x30 are float periods. `sObjPosMsg` and
  `sAirplaneCmdMsg` hold a `CSimNetPos` (id 0x20000000) : `CSimNetVal` (0x10000000): the base
  is {vptr, int} and the derived class adds the doubles. With the doubles in the base, cl pads
  the vptr to 8 and every field moves by 4. sObjPosMsg's real Serialize is 0x10025890
  (STUB; its double helper 0x100254e0 is not written); `sAirplaneCmdMsg` keeps an inline ctor
  (its out-of-line copy 0x10025a70 does not appear in our link: LTCG inlines it in both callers).
* **Placement findings** (COMDATs land where LTCG first references them):
  * sObjPosMsg's ctor (0x10025830) and `CSimTargetMsg::OnReceive` (0x100264a0) lie in
    SimMessages although Airplane uses them first: they are SimMessages.cpp functions, not
    header inlines. sObjPosMsg's ctor is also out of line in the original: `__declspec(noinline)`.
  * CSimNetVal's inline members (0x10004380-0x10004400) land in Airplane only while
    sAirplaneCmdMsg's ctor is inline in the header (the inlined ctor in CSimAirplaneNet stores
    the vftable).
  * `CSimUnit::vf39` (0x10004410) is still emitted with CostalDefense in our link (its
    Airplane annotation binds elsewhere and DIFFs).
* **Conventions seen:** obj_Hydro ctor: `this` ecx, list eax, owner edx; its copy ctor: `this` on
  the stack, source eax; unit_Ship ctor: `this` esi; its copy ctor: `this` ebx, source on the
  stack (ours: the Hydro form); unit_Airplane copy ctor: `this` eax, source on the stack.
* **Matching rules found:**
  * A clamp that re-reads its operand (`fld [esp+x]` per compare, no `fstp st0`) is written on
    the parameter itself, not on a float local (`*(float *)&p2 < -1 ? ... : *(float *)&p2`).
  * `cmp p1,1; jbe` before `cmp p1,2` is a `switch` with `case 0: case 1:` and `case 2:`.
  * Two ctor/copy-ctor definitions both read `Class::Class(`: annotate them by decorated name in
    a block away from the definitions (the 1-3-lines rule otherwise swaps them).
  * Stub bodies are small: LTCG inlines them where the original calls the real function.
    `__declspec(noinline)` on such STUBs (unit_Ship::Message, unit_ShipClass/obj_HydroClass
    ctors) and on `CSimUnitBase::Message` (out of line in the original, 0x10031170).
* **DIFF:** the net classes' `??_G` and CSimAirplaneNet's dtor (`~CSimObjMsg` takes `this` in
  esi in the original: the open esi convention); CSimAirplaneNet's ctor (one `mov ecx,edi`
  scheduled earlier); the Clone/CreateInstance/copy ctors of the three units and
  unit_AirplaneClass's ctor (callee conventions and register choice, item 20 not applied yet);
  obj_Hydro's ctor (our cl groups the float constants by value; the original stores in source
  order) and copy ctor; unit_Airplane's ctor (memset set-up scheduled first).
* **STUB:** Airplane Init (0x10003600), vf35 (0x10003990), vf40 (0x100040a0); obj_HydroClass's
  ctor (0x100047c0, 0x607 bytes of properties), obj_Hydro Init (0x100051e0, 0x86f), Update,
  vf35, vf32, vf40; unit_ShipClass's CreateInstance and ctor, CreateNet (a 0x1d8-byte net
  class, ctor 0x10006650), GetLight, GetWetArea, vf39, Init, vf41, vf42, vf35, Message, vf40.
  Not written: Ship's net classes (0x100065b0-0x10006730), 0x10005ef0, 0x10006520 (8 callers
  in the weapon TUs), 0x10006f40-0x10007110, 0x10007a00 and 0x10008420/0x100084c0 (helpers
  with 24 and 13 callers in later TUs).

### Eighth pass (2026-11-03): Submarine, the weapons, Turret, SimLabel

Link order `Sim, Airplane, CostalDefense, Hydro, Ship, Submarine, BoldsLauncher, Cannon, DCRack,
Hedgehog, KGun, Searchlight, SubTorpedoSys, Turret, SimMessages, SimNet, SimLabel, SimUnit, SimRefs`
(`tools/sim8_lm.py` runs it and prints the counts; `--add X.cpp` tries a new TU in map order,
`--tu X.cpp` lists its DIFFs, `--show X.cpp` writes the full report to `build/sim8_show.txt`;
`tools/sim8_scan.py <lo> <hi>` classifies every function of a range: GetClassID constants, IsKindOf
chains, allocation sizes with the ctor called, adjustor thunks, deleting dtors). 359 functions
spliced (242 before), residue 2,433. Counts: Ship 13 (6), Submarine 15/27, BoldsLauncher 10/13,
Cannon 21/39, DCRack 8/14, Hedgehog 9/16, KGun 11/16, Searchlight 9/15, SubTorpedoSys 11/25,
Turret 7/13, SimLabel 8/12, SimMessages 90 (89).
* **The weapon base** `CSimAttached` (id 0x37c6bada, vftable 0x10038f38, 0xac bytes; FITTED name,
  `Sim/SimAttached.h`): a `CSimLinked` whose IsKindOf skips CSimLinked's id (chain 0x37c6bada,
  then CSimController's). Fields: +0x9c a back pointer cleared by the dtor, +0xa0, +0xa4/+0xa8 value
  pointers defaulting to the .bss 0x10045990 (`g_fSimNullRef`, its TU is not written) and
  `g_fSim108`. Its out-of-line members are TU 31's (SimLabel.cpp): copy ctor 0x1002e4e0 (`this`
  ecx, source eax; MATCH), Bind 0x1002e650 (`this` ebx), Init 0x1002e6c0, DeleteMe 0x1002e6e0
  (MATCH), the attaching 4-argument ctor 0x1002e570 (not written). Every weapon, the extensible
  parts, Funnel and Sensor derive from it. `obj_Turret` (0x3663f640, 0x11c bytes, `Sim/Turret.h`)
  is the base of Cannon and Searchlight; its ctor/copy/dtor (TU 14) MATCH.
* **CSimLinked's copy ctor** is inline (`Sim.h`, on line 207 to keep 237/252): it constructs a
  fresh link and stores owner, p1, p2, msg in that order (`CSimLink::Attach`, FITTED name, added on
  SetOwner's line; SetOwner's order p1, p2, owner, msg is the ctor's).
* **The net classes.** Ship's `CSimShipNet` (0x2dd7ca02, + sShipCmdMsg) and Submarine's `CSimSubNet`
  (0x2dd7ca04, + sSubDepthMsg) in `SimUnitNet.h`; the turret's `CSimTurretNet` (0x25572193, +
  sTurretAnglesMsg, period 60) and Cannon's (0x2dd7cb02, + sCannonFireMsg, `SimNetSetup(m, 0, 0,
  this)`: a 4-argument SimNetSetup with the resend period); the plain weapon nets (0x84 bytes,
  `SIM_WEAPON_NET`) whose `??_G`/thunks fold with CSimNetCtl's. sShipCmdMsg and sCannonFireMsg zero
  their data with a memset (sShipCmdMsg's array is `int[8]` at +0x48: a `char` array after two
  bools starts at +0x46); this matched `TSimCreator<sShipCmdMsg>::CreateObject`.
* **Conventions seen:** the weapon ctors take `this` in edx or esi (Cannon, Hedgehog, Searchlight,
  SubTorpedoSys: esi), LTCG inlines them unless `__declspec(noinline)` (FITTED); the derived class
  ctors (Cannon's, Searchlight's) call obj_TurretClass's ctor with `this` on the stack.
* **Matcher pitfalls found:**
  * Empty STUB bodies are ICF-folded with real empty functions (`CSimUnitBase::vf32`, the empty
    `ret 4` functions), and the fold moves other annotations and inferred vftable slots (Airplane
    and SimMessages each lost a MATCH). Every STUB body must be distinct (Hydro's and Ship's empty
    STUBs were given bodies).
  * An annotation for a ctor that LTCG inlined binds by similarity to an ICF-shared adjustor thunk
    and breaks other TUs' vftable checks (Sim's `_SimMan::CreateNet` and SimNet's CSimNetCtl ctor):
    make the ctor `__declspec(noinline)` when the original keeps it out of line.
* **`~CSimObjMsg`'s esi convention** (open): defining the dtor out of line at the end of Sim.cpp
  (where the original has it) places it correctly but still passes `this` in ecx; it is not
  address-taken in our link. Not solved; the net classes' `??_G` keep DIFFing.
* **DIFF:** unit_Submarine Clone (copy ctor `this` in ebx in ours, eax in the original), Message
  (`this` kept in esi in the original: our LTCG knows SimClamp preserves ecx), the class ctors
  (local property vftables, `??_S`, cannot be checked), the weapon ctors' store scheduling (Cannon,
  DCRack, KGun), Bind (our LTCG inlines SimFindCtl).
* **STUB:** the class ctors' property lists, Init/Update and the weapon-specific slots, Submarine's
  Init, vf35, vf40, vf42, vf43, vf44, GetWetArea; Turret's Init, Update, vf26, vf27.

### Ninth pass (2026-11-03): the six AI commanders

Link order now `..., Turret, AIAirplane, AICostalDefense, AIFight, AIHumanSub, AIShip, AIUnit, SimMessages, ...`
(`tools/sim9_reg.py [A.cpp,B.cpp] [--relink]` runs ltcgmatch over LTCG_TUS plus the new TUs in map
order, writes LTCG_TUS, the test's TUS and MIN_MATCH (never lowered) and, with `--relink`, MIN_SPLICED
and prints the residue). 414 functions spliced (359 before), residue 2,433. Counts: AIAirplane 11/14,
AICostalDefense 7/10, AIFight 13/22, AIHumanSub 5/8, AIShip 11/28, AIUnit 8/13; no other TU changed.
* **The chain** (`Sim/AICmdr.h`, FITTED): `cmdr_AIUnit` (0x4f5e4ae3, 0xd8 bytes, vftable 0x10036db0,
  28 slots) : `CSimLinked` <- `cmdr_AIFight` (0xe3515253, 0xf8, 35 slots) <- `cmdr_AIShip` (0x4dcab593,
  0x198, 40 slots) <- `cmdr_AIAirplane` (0x393f8a7e, 0x1a0: `min_height` 50, `level_bomber`) and
  `cmdr_AIHumanSub` (0x3924fc6b, 0x240: an embedded `CAIPoint` at +0x198); `cmdr_AICostalDefense`
  (0x9dcc6793, 0xf8) : `cmdr_AIFight`. AIUnit's fields: +0xa4 the sh3.exe AI group record
  (SimData's `CUnit`: +4 its commander, +0x5c side, +0x74 formation; cleanup C5), +0xac an `SSimAutoList` owned by the
  commander, +0xbc skill 1.0, +0xc0 -500, +0xc8 a double hostility timer (86400 s). The AI host is
  `*(CGameSim + 0x7ec)` (`CSimAIHost`, slots +0x14..+0x24). AIFight holds two lists of `CAIPoint`
  (0xa8 bytes: an sAutoList with a `CSimLink` at +0x20; ctor 0x10016950 this esi/list eax; `Reset`
  0x100169f0 this eax). AIShip adds `CSimCountLink` (vftable 0x10036b1c: a CSimLink whose notify slot is
  its own counter pointer +0x44; dtor 0x1001dcf0) at +0x100 and a second auto list at +0x150.
* **Nets:** `CSimAIUnitNet` (0xcf4fe1c3, 0x84 bytes) <- `CSimAIFightNet` (0xed7a20b3; ctor 0x10016640, out of
  line) <- `CSimAIShipNet` (0x6f9ca3e3, 0x88). Each ctor runs its own `Refresh` inline (the commander runs
  only on the master: `running = master`, cleared on a started slave); the out-of-line Refresh is
  0x100246b0 (ICF-shared, in the TU 28 area).
* **Placement rule found (LTCG COMDATs).** A function referenced by an earlier object but found in a later
  object's range is *not* a header inline: it is an out-of-line member of the later TU that LTCG inlined
  where it pleased. Applied: the ctors and dtors of cmdr_AIUnit and cmdr_AIFight, `cmdr_AIUnitClass()` and
  `cmdr_AIFightClass()`, and `cmdr_AIFight::CreateNet` are .cpp functions (with inline header bodies,
  AICostalDefense.obj pulled AIFight's and AIUnit's vftables and every inline slot into TU 16, and the
  annotations of TU 17/20 lost their functions). Inline in the header stay what the original places in
  the first referencing object: `cmdr_AIFight::NewPoint`, `cmdr_AIFight::Update`, the IsKindOf chain.
* **Matcher pitfalls seen again:** an annotation whose function LTCG inlined away (CAIPoint::Reset,
  CSimAIFightNet's ctor) binds by similarity to the ICF-shared CSimNetCtl adjustor thunks and costs
  Sim, the weapon TUs and SimNet one MATCH each; `__declspec(noinline)` (FITTED) fixed both.
* **Matching rules:** `cmdr_AIUnit::Message` is a `switch` of two cases with the LINKDELETED test in
  `default:` (sub/dec dispatch); a `m_p14 = (void *)(m_n18 = 0)` chain gives the original's 0x18-then-0x14
  stores; a 16-byte zero through `add edi,0x64; xor eax,eax` is an inline `memset` (item 17).
* **DIFF:** cmdr_AIUnit's copy ctor (the inlined CSimLinked copy stores owner, msg, p1, p2; Sim.h's
  `Attach` gives owner, p1, p2, msg as the weapons need), Message (block order), LeaveFormation (the
  original keeps a redundant `f` test: an inline helper), CAIPoint's ctor (`this` in esi, the notify store
  scheduled first) and ??_G (the dtor is not inlined: the original's TU uses ~CAIPoint elsewhere), the
  AIShip ctors (AIFight's inlined stores: `m_bDD` second in the original; the `this`/100 stores early),
  AIHumanSub Init, the AIAirplane class ctor (2 reloc errors), AIFight's Leave and vf34 (one byte).
* **STUB:** AIUnit Init/Update; AIFight Init, vf30, vf31, vf33, ReleaseUnits; AIShip dtor, Init, Update,
  Message, Leave, LeaveFormation, NewPoint, vf30, vf32, vf35-vf39; AIAirplane vf37, vf39. Not written:
  AIFight's helpers 0x10016710, 0x10016780, 0x10016890, 0x10016a50, 0x10016d40, 0x10017d80, 0x100180d0,
  0x10018af0; AIShip's 0x10019080-0x100192e0, 0x1001a080, 0x1001a800, 0x1001aa60-0x1001c930,
  0x1001d010, 0x1001dc30, 0x1001dca0, 0x1001dd70; AIUnit's 0x1001e310, 0x1001e380, 0x1001e4a0; the
  class with vftable 0x10036c20 (??_G 0x10018fb0).

### Tenth pass (2026-11-03): the ammunition, TUs 21-28

Link order now `..., AIUnit, Bold, Bomb, DepthCharge, Shell, Torpedo, LuTorpedo, FaTorpedo, AcousticTorpedo,
SimMessages, ...`. 498 functions spliced (414 before), residue 2,433. Counts: Bold 15/19, Bomb 13/14,
DepthCharge 5/10, Shell 8/11, Torpedo 14/23, LuTorpedo 14/19, FaTorpedo 10/13, AcousticTorpedo 5/8; no other
TU changed. New tool `tools/sim10_str.py` (full strings at addresses, every string a function pushes, floats).
* **The chain** (`Sim/Amun.h`, `Sim/Torpedo.h`, FITTED): `CSimAmmo` (0x3689b344, 0xa8 bytes, vftable 0x10036e68,
  27 slots) : `CSimController` with a `CSimLink` member at +0x58 (its IsKindOf skips CSimLinked's id), +0x9c bool,
  +0xa0 an owned pointer, +0xa4 `m_nSlot` (unsigned: the claim loop compares with `jb`), the index of the
  `s_ap44988` slot the ctor claims and the dtor frees (when `m_pRoot == this`). Slot 25 `GetSlot`, 26 `Hit`.
  Its ctor/copy ctor/GetClassID/IsKindOf/GetSlot/Hit open TU 21 (written at the top of Bold.cpp);
  its `??_G` is the ICF survivor 0x10020580 (Shell's range; DepthCharge's and Shell's fold with it).
  * `amun_Bold` (0x4f976c43, 0x2c8) : obj_Hydro: the bold's `CUnit` (SimData's mission unit record, type 200;
    a FITTED stand-in class with the imported ctor) lives in SSimFound's pointer +0x130; Init clones the bubbles
    object and creates a `cmdr_AIUnit` on the target.
  * `amun_DepthCharge` (0x30022ba9, 0xf0) <- `amun_Bomb` (0x39edf13a, 0x104: an `SSimAutoList` in the airplane's
    bomb bay +0x3d4/+0x3d0, net class `CSimBombNet` 0x2dd7cc01 : `CSimAmmoNet` 0x5032f983 : CSimNetCtl).
  * `amun_Shell` (0x2f9cf7dc, 0xcc; property group "Detonation").
  * `amun_Torpedo` (0x2f39ae75, 0x120; `g_apSimTorpedoes` at 0x10045998 by type, slot 27 returns it; net
    0x2dd7cc02, 0x128 bytes) <- `amun_LuTorpedo` (0xb383d103, 0x13c, accessor slots 30-37) <- `amun_FaTorpedo`
    (0x2f39ae76, 0x144, the ladder legs) and `amun_AcousticTorpedo` (0x2f39ae77, 0x134) : Torpedo. The runtime
    classes chain the same way (amun_BombClass : amun_DepthChargeClass; the torpedo classes : amun_TorpedoClass,
    whose ctor takes `this` on the stack).
* **Placement finding.** The original emits the inline members of all four torpedo classes in the Torpedo
  object (0x10020bc0-0x10021010), although only the derived TUs construct them. Our link emits Lu's, Fa's and
  Acoustic's in their own objects, so those annotations sit in LuTorpedo.cpp/FaTorpedo.cpp/AcousticTorpedo.cpp
  (they bind by object). Not explained yet (the vftables are stored only by the derived TUs' ctors).
* **Pipeline findings.**
  * Empty or trivial STUBs again: `CSimUnitBase::Update` (an empty STUB) made LTCG drop the call chain
    obj_Hydro::Update -> CSimUnit::Update, and `obj_Hydro::Update`'s one-call STUB was ICF-folded into it; a
    STUB whose body LTCG can see register-wise also lets the caller keep `this` in ecx across the call (Bold's
    Update: the original keeps it in esi). Fixed by a distinct STUB body that calls an import
    (`UpdateMatrix`), plus `__declspec(noinline)` on obj_Hydro's Init/Update and amun_DepthCharge's Init/Update
    (all STUBs called directly by derived classes).
  * Two identical `??_G` (amun_Torpedo and an AcousticTorpedo without a declared dtor) are ICF-folded and the
    vftable check fails; the original's Acoustic `??_G` stores its own vptr first, i.e. it declares an empty
    virtual dtor.
  * **ltcgmatch fix (shared tool, additive):** `data_size` sized `__real@` constants whose hex does not start
    with 4 or 8 (e.g. `__real@3f8ccccd`) by the gap to the next map symbol, so their contents check depended on
    the neighbour's padding and flipped between runs (Bold's Update and Sim's cfg loader). They are now compared
    over their own 4/8 bytes. The change only shortens comparisons (no new failures in other images).
  * `CInstanceProp`'s list argument is `&sObject::globallist` (the IAT value is pushed); BoldsLauncher's
    dereferencing form matches only by accident of its original.
* **Matching rules:** an `int r = Base::Init(); if (r) return r;` returns the base's value (`jne` to the
  epilogue with eax); `SimMax`/`SimClamp` inlined by LTCG give the original's clamps (Bold vf39, Torpedo
  SetBC); a velocity scaled by 0.1 through the inline `SimScale` gives Bomb's store/compare order.
* **DIFF:** Bold's ctor and DepthCharge's/Shell's/Torpedo's ctors (constant stores grouped by value, the known
  obj_Hydro ctor issue), Bold's Clone (obj_Hydro copy ctor convention), CSimAmmo::Hit (the original's
  `push esi`/`pop esi` around a test: an inlined helper), Bomb Init (register choice: the original caches
  `sAutoList::Link` in ebx and `this` in ebp), FaTorpedo's copy ctor and Set12C, LuTorpedo's copy ctor, the
  class ctors (local `??_S` vftables cannot be checked), Clones that inline a STUB copy ctor's convention.
* **STUB:** DepthCharge Init/Update/Hit, Shell Update, Torpedo's class ctor (CListProp "Speeds"), copy ctor
  (the type-dependent steering record and the 1943 date tests), CreateNet (the 0x128-byte net with a message
  whose ctor is 0x100260d0), Init, Update (0xdbc bytes), Hit, `STorpSteer`'s ctor 0x10021010; LuTorpedo Init,
  vf29; FaTorpedo's class ctor (the "Ladder" CListProp). Not written: Torpedo's helpers 0x10021ab0, 0x10021c70.

### Eleventh pass (2026-11-03): Extensible, Funnel, Sensor, SimLabel's rest, the shared helpers, SimNetEx

Link order now `..., AcousticTorpedo, SimNetEx, SimMessages, SimNet, SimLabel, Extensible, Funnel, Sensor,
SimUnit, SimRefs` (`tools/sim8_lm.py` ORDER has SimNetEx after AcousticTorpedo). 556 functions spliced (498
before), residue 2,433. Counts: Extensible 33/42, Funnel 10/12, Sensor 7/9, SimNetEx 2/8, SimLabel 9/11 (8),
Hydro 8 (7), Ship 15 (13), Submarine 16 (15), Cannon 22 (21), Turret 8 (7); SimMessages 89 (90: SimSerByte
moved to SimNetEx).
* **The parts** (FITTED names; runtime names, descriptions, property names and enums attested):
  * `obj_Extensible` (0x37ba9324, 0xcc, vftable 0x10038e10, 30 slots; `Sim/Extensible.h`): type (+0xac,
    PERISCOPE_ATTAK..SNORKEL), ext_time (+0xb0, 10), the wanted/current fraction (+0xb4/+0xb8), max_height
    (+0xc0), the retracted/extended heights (+0xc4/+0xc8). Slots 26 GetFraction, 27 SetTarget (clamp to [0, 1],
    `running = true`), 28 GetHeight, 29 SetHeight; Init registers it in the submarine (`+0x4a0 + type*4`).
    Its net `CSimExtensibleNet` (0x2dd7cd01, 0xc8: an `sExtensiblePosMsg` at +0x84, period 5).
  * `obj_Snorkel` (0x37ba9325, 0xd4) : Extensible (type 5); `obj_ConningTower` (0x37ba9785, 0xac: a bare
    CSimAttached that registers at the submarine's +0x49c); `obj_Pendulum` (0x37c6bffa, 0xd0; its IsKindOf skips
    CSimAttached's id); `obj_Funnel` (0x3f169c61, 0xf8: smoke (+0xac, CInstanceProp), shaft (+0xb0), a CSimLink
    to the smoke instance at +0xb4; DeleteMe lowers the emitter by the target's box height); `obj_Sensor`
    (0x1bcc4223, 0xdc: Type and ten float limits, defaults 10000 m / 180 deg).
  * Two attached parts of unit_Ship (`Sim/SimParts.h`): `CSimRotLink` (0x37c6badb, 0xbc, sine/cosine pointers)
    and `CSimRotAngle` (0x37c6bfff, 0xb8, an angle pointer, fastcos/fastsin). Ship creates them (0x10006f40,
    0x100075a0) with CSimAttached's attaching ctor; their Action members are in the Extensible object
    (0x1002f020/0x1002f070, MATCH), their GetClassID/IsKindOf in Ship's range.
* **CSimAttached's attaching ctor** (0x1002e570, `this` esi; MATCH): `(host, self, obj, bound)` attaches to
  `obj->controllers` (or `host->subObjects`), links to host (`SetLink`), registers in `*self`, `m_nA0 = obj ?
  bound : 0`, then Bind. Its inlined CSimLinked ctor stores the link owner as owner, msg, p1, p2 (the out-of-line
  0x100014c0 stores p1, p2, owner, msg): a FITTED owner-less `__forceinline CSimLinked(list)` with
  `CSimLink::Own` (Sim.h lines 77/206, line count kept). `SetLink` and `SimFindCtl` are `__declspec(noinline)`
  (FITTED; out of line in the original, 18 SimFindCtl callers).
* **Shared helpers** (FITTED names, each in the object whose range holds it, kept by SimRefs.cpp callers):
  `SimMulM3` 0x10006520 (Hydro; SimMul out of line), `SimWrap` 0x10008420 (Ship; whole periods through the float
  mantissa, `Sim/SimMath.h`), `SimApproach` 0x100084c0 (Ship), `SimRotate` 0x1000ba80 (Submarine; also inlined
  into the two rotating parts' Action: the parameter order (s, c) is the out-of-line copy's), `SimNetMaster`
  0x1000c0b0 (Cannon), `obj_Turret::TurnYaw`/`TurnPitch` 0x10014fa0/0x10014ff0 and `SimClampAngle` 0x10015640
  (Turret). All MATCH except TurnYaw/TurnPitch.
* **Placement finding (again).** A function in object X's range that only later objects call is a
  non-inline function of X's source, which LTCG may still inline elsewhere (SimRotate: out of line in Submarine,
  inlined into the Extensible object). Same as SimClamp (Sim.cpp).
* **Matching rules:**
  * `if (d <= pi) return d; return 2pi - d;` gives `test ah,0x41; jnp`; `if (d > pi) d = ...` gives `jne`.
  * A value tested `!= 0` with the `false` return laid out last: `if (d != 0) { ...; return true; } return
    false;` (SimApproach).
  * The rotating parts' register choice (axes in ecx/esi) came out only through the inline helper's by-value
    parameters (item 20, value copies), and the load order of sine/cosine from a `float c = ...` local first.
* **SimNetEx.cpp** (FITTED): the stream helpers moved here from SimMessages.cpp. The move does **not** fix
  their convention (stream in ecx in ours, eax in the original), so that is not a placement effect.
  CSimExtensibleNet's Refresh MATCHes; OnNetMessage DIFFs in one load's scheduling; SerializeState on the
  SimSerInt convention.
* **Matcher pitfall.** An annotation whose function our link does not emit in that object binds by similarity
  to an unrelated function (SimLabel's `??_GCSimAttached` and CSimAttached::GetClassID bound to
  `??_E_SimLabelClass` and broke AIShip's vftable check). Annotate ICF survivors in the object that emits them
  (`??_Gobj_Extensible` for 0x1002f0e0).
* **DIFF:** Extensible's class ctor (property `??_S`), GetHeight (cl hoists the common product), SetHeight
  (the original keeps the clamp's `hi` copy), Bind (the result register), TurnYaw/TurnPitch (the original keeps
  the angle pointer in edi across SimWrap; ours in ecx: our LTCG knows SimWrap keeps ecx; a thiscall SimWrap
  was worse), CSimExtensibleNet::OnNetMessage and SerializeState, the stream helpers.
* **STUB:** Extensible Init/Update, Snorkel Init/Update, Pendulum Init/Update, Funnel Init, Sensor Init.
  Not written: SimNetEx's Bomb/Torpedo/AI net members, 0x100236b0-0x1002398f, the double helpers
  0x100254e0-0x100255ff, CSimExtensibleNet::Action (calls TU 30's timer 0x1002cda0), the helper 0x10007a00
  (Ship; rudder/plane dynamics), Turret's 0x100153c0.

### Twelfth pass (2026-11-03): real bodies for the large STUBs

570 functions spliced (556 before), residue 2,433. Counts that rose: Sim 56 (55), Cannon 23 (22), AICostalDefense 8
(7), AIHumanSub 6 (5), AIUnit 9 (8), DepthCharge 6 (5), Torpedo 16 (14), LuTorpedo 16 (14), SimNetEx 3 (2),
SimMessages 92 (89). The minimums and MIN_SPLICED were raised with `sim9_reg.py --relink`.
* **Replaced STUBs (MATCH):** amun_DepthCharge::Init, amun_Torpedo::Init, CreateNet, amun_LuTorpedo::Init, vf29,
  cmdr_AIUnit's out-of-line `LeaveGroup` (0x1001e380, new), `SimRandom` (0x1000e8a0, new, Cannon.cpp),
  CSimTorpedoNet::Refresh (0x10023cf0), the message ctors of sTorpedoPosMsg (0x100260d0), sBombFireMsg (0x10025fc0),
  sTorpedoExplMsg (0x10026200) with their creators' CreateObject.
* **Replaced STUBs (DIFF, right size and structure):** amun_DepthCharge::Update (the drag terms: the original evaluates
  the three `(|x| + 1) * x` arguments right to left, by-value parameters of an inline not recovered) and Hit,
  amun_Shell::Update, amun_Torpedo::Hit, the class ctors of amun_Torpedo ("Speeds", "Detonating") and amun_FaTorpedo
  ("Ladder") (local `??_S` vftables and `this` on the stack), STorpSteer's ctor (96%: cl cross-jumps the identical
  case 1 and case 2/3 tails; the FITTED statement order in case 2/3 keeps them apart but moves one store),
  cmdr_AIUnit::Init (97%) and Update (94%; register choice), obj_Extensible::Update (our LTCG keeps `this` in edx
  across SimSetVisible/SimApproach, the original in esi), and in SimNetEx.cpp CSimBombNet's SendNetMessage,
  OnNetMessage (96%) and SerializeState and CSimTorpedoNet's Action, SendNetMessage, OnNetMessage and SerializeState.
* **Layouts found:** amun_Torpedo +0xBC is "depth" (SetBC), +0xC0 "max_dive_angle", +0xC4/+0xCC the "Speeds" list,
  +0xD0..+0xE0 the effect objects (splash, dud_effect, water/under/above_explosion), +0xF0 "max_turn_angle", +0xF4 the
  gyro angle (float); amun_LuTorpedo +0x134 the run state and +0x138 the leg start (float); `vf29` (slot 29) takes a
  float. CSimTorpedoNet = CSimUnitNet's layout with an `sTorpedoPosMsg` (now `CSimTargetMsg` + `CSimNetPos` + 7 floats);
  sBombFireMsg and sTorpedoExplMsg carry a `CSimNetPos`. The hit manager is `CGameSim + 0x818` (slot 14 Trace, 16
  Explode; FITTED `CSimHitMgr` in Amun.h; the hit record is SH3Collisions/RayHit.h's `SRayHit`), the terrain `CGameSim + 0x79c` (+8, slot 1 Height).
* **Pipeline:** `SimRandom` is inlined by LTCG everywhere in our link: SimRefs.cpp calls it. `SimSetVisible` is
  `__declspec(noinline)` in Sim.h (same line): the original calls it from obj_Extensible::Update; this also made one
  more Sim.cpp function MATCH. amun_Bomb's class moved from Bomb.cpp to Amun.h (its net in SimNetEx.cpp calls Release).
  The hit helpers moved from DepthCharge.cpp to Amun.h (Shell uses them too).
* **Still STUB:** amun_Torpedo::Update (0xdbc bytes) and its copy ctor; AIFight Init, vf30, vf31, vf33, ReleaseUnits;
  most AIShip slots; AIAirplane vf37, vf39; Extensible Init, Snorkel and Pendulum Init/Update, Funnel Init, Sensor Init.
  Not written: TU 30's helpers that SimNetEx now calls (SimSerLink 0x1002d010, SimSerPose 0x1002cf70, SimNetDue
  0x1002cda0), amun_Torpedo::Explode (0x10021ab0), the AI nets' members, the double helpers, CSimExtensibleNet::Action,
  Ship's 0x10007a00.
* **The 38 /GL objects against our 39 candidates (not resolved).** Candidates: TUs 1-28, 28a, 29-32, 33-35, 36-38.
  Exactly one pair must be one object. Evidence collected: (1) the class-definition block at 0x1002dda0 holds the inline
  members of SimLabel, Extensible, Snorkel, ConningTower, Pendulum, Funnel and Sensor, so the first object referencing
  all seven runtime classes is TU 31; (2) inside the Extensible range the order is Extensible, Snorkel, then unit_Ship's
  two rotating parts' Action (0x1002f020/0x1002f070) and `??_Gobj_Extensible` (0x1002f0e0), then ConningTower and
  Pendulum; a non-inline Action between Snorkel and ConningTower means the object holding Snorkel's code also defines the
  rotating parts, i.e. Extensible + Snorkel is the most likely single object, with ConningTower and Pendulum separate;
  (3) 28a holds only out-of-line members of net classes plus the stream helpers; it is code-only like TU 30 and is most
  likely an object of its own. Leading hypothesis: Extensible and Snorkel were one object (38 = 39 - 1). Not proven:
  the `.CRT$XCU` slots (51, 52) and `.rdata` blocks do not separate objects.

### Thirteenth pass (2026-11-03): TU 30's helpers, the double helpers, the from-source link

571 functions spliced (570), hybrid residue 2,433. SimNet 16 (15); no other count changed (sim9_reg.py --relink).
* **Written:** in SimNet.cpp `SimNetDue` 0x1002cda0 (MATCH: the resend timer; the `0.0f` store from the FPU
  stack is a `?:` with `SimRandom`, and the original's `ret 4` needs a FITTED `__stdcall`), `SimSerPos`
  0x1002ce60 (new: a scene position as a `CSimNetPos`, From/ToScene[Scaled]), `SimSerPose` 0x1002cf70 and
  `SimSerLink` 0x1002d010 (the ammunition's link as its net controller's ID: written inline as a big-endian
  short and a byte, looked up through IIDManager slot 21, FITTED view `CSimIDFind`); in SimNetEx.cpp the double
  helpers `SimSerDouble` 0x100254e0 and `SimPutDouble` 0x10025560 (reading swaps the stream's bytes into *v
  through the same store) and `CSimExtensibleNet::Action` 0x10025640 (72%: the send burst after a change). All
  DIFF except SimNetDue: the stream helpers' register conventions (stream in esi/eax/edi in the original) are the
  open SimSerInt question; Action lacks the original's null test before `Post` (cl knows `&m_Pos` is not null;
  a local pointer, `m ? m : 0` and an inline post helper did not bring it back).
* **Item 20 on AIUnit Init/Update:** the remaining differences are scratch-register choice and the scheduling
  of the last stores (`pop esi` between the skill load and its store), not callee-saved ranks; a group-pointer
  parameter for `SimAIKind` changed nothing (reverted). Still 97% / 94%.
* Not done this pass: amun_Torpedo::Update and its copy ctor, the AIFight/AIShip/AIAirplane STUBs, the parts'
  Init/Update STUBs, amun_Torpedo::Explode 0x10021ab0, the AI nets' members, 0x100255b0, Ship's 0x10007a00.

### Fourteenth pass (2026-11-04): amun_Torpedo::Update, TU 30's net members

591 functions spliced (571), hybrid residue 2,433 (unchanged). Counts that rose: Torpedo 18 (16), LuTorpedo 18 (16),
AcousticTorpedo 6 (5), Cannon 24 (23), DCRack 14 (8), Searchlight 12 (9), SimNet 21 (16) (`sim9_reg.py --relink`).
From source: 17 placeholders (53), residue 218,741 (220,039); `RESIDUE_MAX` 223,000.
* **amun_Torpedo::Update** (0x10021fc0, DIFF at the right size: 0xdbe against 0xdbc, same block structure).
  Per 0.05 s step (the step lives in the `dt` parameter's slot: the source assigns `dt`): run timer, a frame copy,
  slot 29 on the master; in the air gravity along the local up axis and an out-of-line `SimApproach` of the pitch;
  in the water the `SimDampStep` drag of the side and vertical speed (or `SimApproach` to -0.3 when stopped) and an
  inlined `SimApproach` of the forward speed to the run speed; the move through the frame (`SimXform`: rows 0 and 1
  to locals, row 2 stored first), the water-entry splash (scaled by a clamped entry speed and `SimRandom(1, 1.5)`),
  depth keeping (`SimApproach` of the pitch at 5 deg/s) and the gyro turn, `SetRotation`. On the master: the -30 m
  death, the range dud, the hit trace from the tail at the old frame to the nose at the new one (CSimHitMgr slot
  14), the bounce off the hit normal (restitution 0.3, `VectorInverseRotate`), the impact-angle dud table of
  `STorpSteer` (+0x04: four (cos, probability) pairs; +0x24 the magnetic pistol; +0x28 a float maximum), the
  broach test against `_SimMan::m_fWaves` (an exponential random variable, `22.18071 - log(Random32() + FLT_MIN)`),
  then the detonation helper `Detonate` (0x10021c70, `this` esi, hit ebx) or `Explode` + `Destroy`. The sea surface
  is `CGameSim + 0x2a8` slot 17 (FITTED view `CSimSea`). LTCG inlines `SimApproach` (Ship.cpp) at three of its five
  call sites, in the original and in ours.
* **amun_Torpedo's copy ctor** (0x100216d0, DIFF, 0x203 against 0x20a): the steering type from the torpedo type and
  the date (`SimDateBefore`: `CGameSim + 0x82c` year, `+0x82e` month; 1943-07 for the magnetic pistol, 1941-05 for
  the 135 degree gyro). Remaining difference: our cl caches 0 in edi from the start.
* **Explode** (0x10021ab0, `this` on the stack, `ret 8`; DIFF, same size) and **Detonate** (0x10021c70; DIFF: the
  original reloads `CGameSim + 0x818` after the test).
* **Placement:** `??_GCSimTorpedoNet` 0x10020b60 and `??_GCListProp` 0x10008400 (MATCH) are annotated in Torpedo.cpp.
  Without them the two unordered `??_G` landed after Torpedo's last function and pushed LuTorpedo and FaTorpedo 96
  bytes late.
* **TU 30 (SimNet.cpp):** CSimUnitNet's Action, OnNetMessage (MATCH), SerializeState; CSimHydroNet's Refresh
  (MATCH), Action (one call offset off), OnNetMessage, SerializeState; CSimShipNet's Refresh, Action, OnNetMessage,
  SerializeState and the record helper `SimSerShipRec` (0x10027ad0); CSimAirplaneNet's Action (82%) and
  OnNetMessage; CSimSubNet's Refresh, Action, OnNetMessage; CSimTurretNet's Refresh (MATCH), Action, OnNetMessage,
  SerializeState; CSimNetCtl's empty Action/SerializeState (ICF with 0x1002f190). Written in their weapon TUs,
  where the classes are declared (FITTED placement; /ORDER puts them in TU 30's range): CSimSearchlightNet's three
  members (two MATCH), CSimCannonNet's Refresh (MATCH) and SendNetMessage, all of CSimDCRackNet
  (GetClassID/IsKindOf/Refresh/Send/OnNet/Action MATCH; SerializeState DIFF), CSimBoldsNet's three members. In
  SimNetEx.cpp: `SimNetPost` 0x10023950, `SimWriteInt` 0x100255b0 (the out-of-line dword writer, stream ecx),
  CSimAIUnitNet::SerializeState 0x100246d0.
* **Layouts found:** `SShipRec` +0x14/+0x18 ints and +0x1C the bit of sShipCmdMsg's mask, its owner pointer
  serialized as 0/1 (unit_Ship +0x300)/2 (+0x370); unit_Ship +0x2F0..+0x2FC (`m_2D4.m_n1C`) the orders;
  unit_Airplane +0x3D8/+0x3DC/+0x3E0 the commanded values of sAirplaneCmdMsg; unit_Submarine +0x418 and the two
  depth records +0x41C/+0x430 (+8, +0xC, +0x10 bool) of sSubDepthMsg; CSimDCRackNet's +0x84 is a list of received
  drops that wait for the rack (`SSimWaitMsg`, FITTED).
* **Matching rules:** the master's post goes through a `CSimTargetMsg *m = &m_X` pointer (the original keeps the
  message address in esi from the `SimNetDue` call to the post); a three-term distance test inside a condition is
  an inline helper (`SimDist2`), not locals.
* **Not done:** the large Serialize functions (CSimAirplaneNet 0x10027f30, CSimSubNet 0x10028980, CSimCannonNet
  0x10029fe0, 0x1002bae0 and the KGun/Hedgehog/SubTorpedo nets 0x1002ad90-0x1002cc2f), CSimCannonNet's
  OnNetMessage (needs the shot helper 0x1000dd10), the AI fight/ship nets' members (0x10024760, 0x100252b0,
  0x10025400), the AIFight/AIShip/AIAirplane STUBs, the parts' Init/Update STUBs, Ship's 0x10007a00,
  `g_fSimNullRef`.

### Fifteenth pass (2026-11-04): the large net Serialize functions, the last placeholders

595 functions spliced (591), hybrid residue 2,433 (unchanged). Counts that rose: Hedgehog 10 (9), AICostalDefense 9 (8),
AIFight 14 (13), AIShip 12 (11) (`sim9_reg.py --relink`). From source: **no placeholder left** (17), residue 217,267
(218,741); `RESIDUE_MAX` 219,500. All new bodies DIFF unless noted; sizes against the original:
* **The large SerializeState functions** (all inline the stream helpers): CSimAirplaneNet 0x10027f30 (0x7d1 / 0x869: the
  ship's state, the three wings' angle and rates `SAirWing` +0x1C..+0x28 of +0x34C, the commanded values, the commanded
  position through an inline SimSerPos with inline doubles), CSimSubNet 0x10028980 (0x11b1 / 0x1139: the stream's +0x00
  is a length: `end = *(int *)s + pos - 8` is taken first, and a reader whose block ends after the 0x4BC flag skips the
  later fields; the slot 3 call on unit_Ship +0x340 with `m_pRecs->m_pOwner != &m_300`), CSimCannonNet 0x10029fe0
  (0x899 / 0x8c2: the aim point as a position when set, else three floats), CSimSubTorpedoNet 0x1002bae0 (0x110b /
  0x114b: per tube the torpedo type, its object's +0x18 count and +0x114 aim, the door, the next torpedo as a
  `g_apSimTorpedoes` index; the banks' stored torpedoes and loading tube, the reserves, the timers).
* **The weapon nets:** CSimHedgehogNet (Send DIFF: the original keeps the null test of the message before `Post`;
  OnNetMessage **MATCH**; SerializeState 0x18d / 0x18c: the 24 charges as a bit mask, a slave removes the missing ones),
  CSimKGunNet (Send 0xad / 0xa8, OnNetMessage 0x2b7 / 0x2c0: the slave clones the flash, the charge and the arm, a
  random spin `SimRandom(-5, 5) * pi`, `SimRandom(-0.5, 0.5) * pi` through `SimMul`; SerializeState 0x396 / 0x3a3),
  CSimSubTorpedoNet (Send 0x17f / 0x179, OnNetMessage 0x1e9 / 0x1e3: doors `speed = +-1`, the launch through slot 34,
  the end of a launch reparents the torpedo).
* **CSimCannonNet::OnNetMessage** 0x10029f00 (94%, same size) with the shot helper `wpn_Cannon::Shoot` 0x1000dd10
  (0x20a / 0x215; barrel in eax, `this` in edi: the shell at the barrel's muzzle `m_pAmmo[barrel]` (a position per
  barrel), the flash, the shell's direction/range/speed, the report to the net through slot 3 `Message(0x973)`).
* **The AI nets:** CSimAIFightNet::SerializeState 0x10024760 (0xcd3 / 0xb4c: the point list as a length-prefixed
  block, each point's unit as its net ID); CSimAIShipNet has **no** SerializeState of its own (its vftable slot 17 is
  AIFight's 0x10024760): its two members are SendNetMessage 0x100252b0 (0x150 / 0x14d) and OnNetMessage 0x10025400
  (0xd1 / 0xd7), sending `sContactMsg` (0x981; fields now declared) with the contact point. `CAIPoint::SetUnit`
  0x10016780 (new, AIFight.cpp; this ecx, unit eax).
* **Message ctors out of line** (as sBombFireMsg's): sKGunFireMsg 0x10025d10, sOpenTubeMsg 0x10025dd0, sFireTubeMsg
  0x10025e50, sEndFireTubeMsg 0x10025f10, sContactMsg 0x10026340 (DIFF: store scheduling).
* `g_fSimNullRef` is defined in Torpedo.cpp beside `g_apSimTorpedoes` (0x10045990/0x10045998); the from-source .bss
  does not place either at its original address yet.
* **Literal fixes** (literal_scan.py): 0.98100007f (DepthCharge, Shell, Torpedo), 0.051499937f (Torpedo), 0.052359875f
  (SimNet).
* **Pipeline findings.** `Sim/SimSer.h` (new, FITTED) holds the inline stream helpers (`SimSerIntI`, `SimSerByteI`,
  `SimSerDoubleI`, `SimSerPosI`, `SimGetIntI`, `SimPutInt`); they must be `__forceinline`, else LTCG keeps one shared
  out-of-line copy (DCRack's and SimNet.cpp's identical `inline` copies were merged and called). Adding
  AIFight's SerializeState (any call of SimWriteFloats in it) flipped two LTCG inlining decisions in other objects: Funnel's
  DeleteMe stopped inlining `SimUnlink` and `??_Gamun_Bold` stopped inlining `~amun_Bold`; both are `__forceinline` now
  (FITTED), which restores the MATCHes. New tools: `sim15_ser.py` (condenses a Ghidra Serialize function, one line per
  inlined stream access), `sim15_lm.py` (one ltcgmatch run with our sizes against the original's), `sim15_sz.py`.
* **Not done:** the STUBs (AIFight Init/vf30/vf31/vf33/ReleaseUnits, the AIShip slots, AIAirplane vf37/vf39, the parts'
  Init/Update, Ship's 0x10007a00), the +0x60 of `.text$yc`, the stream helpers' register convention.

### Sixteenth pass (2026-11-04): cmdr_AIFight, the parts' Init/Update, cmdr_AIShip's members

608 functions spliced (595), hybrid residue 2,433 (unchanged). Counts that rose: Airplane 40, Cannon 25, AICostalDefense 10,
AIFight 19 (14), AIShip 16 (12), Sensor 8 (`sim9_reg.py --relink`). From source: residue 213,829 (217,267); `RESIDUE_MAX`
215,500. All new bodies are DIFF at about the original size unless MATCH is noted. Sizes are ours / the original's.
* **cmdr_AIFight (TU 17) is complete.**
  * Init: **MATCH**. It creates an `obj_Sensor` when the armament has none.
  * The scan vf30: 0x43b / 0x450. 0x10017d80 is vf30's tail, not a function.
  * The sensor model `Detect` 0x10016d40: 0xcb3 / 0xc8e. It covers range, elevation and bearing, the wet area above
    MinSurface, and the Sim.cfg factors of `g_SimDetection`. Each detection is an exponential random time
    (`22.18071f - log(Random32() + FLT_MIN)`). Other units occlude the lookouts. The player's warning point is
    cmdr_AIHumanSub +0x198.
  * The contact sharing vf31: 0x16e / 0x184.
  * The fire control vf33: 0x960 / 0x97c. It uses the new .data tables `g_aAIFirePrio[7][3][7]` (0x1003c1e0) and
    `g_aAILightPrio[7]` (0x1003c42c), and points the searchlights at night.
  * ReleaseUnits.
  * `Engage` 0x10018af0 (pos in eax; AIShip calls it; SimRefs.cpp keeps it alive).
  * `Assign` 0x100180d0: **MATCH**.
  * CAIPoint's `MaxRate` 0x10016710 and `Activate` 0x10016890: **MATCH**. `CopyFrom` 0x10016a50.
  * Helpers in their objects' ranges:
    * `SimMin` 0x10004360 (Airplane.cpp, **MATCH**);
    * `SimLightSweep` 0x10011160 (Searchlight.cpp);
    * `SimAsin` 0x1000e920 (Cannon.cpp, **MATCH**).
* **Layouts.**
  * The armament interface (SIMMSG_IID_178) is `SSimArmament`: +4 the guns, +8 the searchlights, +0xC the four
    sensors.
  * The guns are seen through `CSimAIGun`, a view of wpn_Cannon from +0x11C with slots 28-37.
  * `obj_Turret::vf26` is `bool (float yaw, float pitch)`.
  * CAIPoint: +0x10 age, +0x14 flags (bits 0-3 seen per sensor type, 0x10 lost, 0x20 new), +0x18 the last flags,
    +0x64 the rates, +0x98 distance, +0x9C speed, +0xA0 range, +0xA4 bearing.
  * cmdr_AIFight: +0xE0/+0xE4 the scan period and timer, +0xF0 the engaged guns.
  * `obj_Sensor` moved to the new `Sim/Sensor.h`. Its ctor is now out of line in Sensor.cpp, by the placement rule.
* **The parts.**
  * `obj_Sensor::Init`: **MATCH**. The bearing and elevation limits become cosines.
  * obj_Extensible Init: 0x12b / 0x146.
  * obj_Snorkel Init: 0x193 / 0x1bc. Update: 0x10d / 0x10c. The snorkel rises straight or swings, and writes the
    submarine's +0x34C.
  * obj_Pendulum Init: 0x138 / 0x132. Update: 0x33f / 0x377. The pendulum is a damped spring on the hull's
    acceleration, with GetMatrix on the first step.
  * obj_Funnel Init: 0x128 / 0x12a. It clones the smoke and attaches it to the ship's emitter through a
    0x36BAFC7F controller's slot 14.
  * They use the Sim.cpp point transforms `SimXformPt` 0x10002c10 and `SimPosIn` 0x10002b60 (new).
* **cmdr_AIShip.**
  * dtor, `Leave` (**MATCH**), `Unfollow` 0x100190d0, `DropFollowers` 0x1001a800, `SimLinkDrop` 0x1001dd70,
    `CSimCountLink::Set` 0x1001dc30.
  * Init: 0x28b / 0x28b. It adds the formation offset and shifts the waypoints.
  * Update: 0xe5 / 0xfd.
  * LeaveFormation: 0x3f4 / 0x42f.
  * NewPoint: 0x7f / 0x8d.
  * The target choice vf35: 0x168 / 0x168. It uses the .data table `g_aAIShipPrio[7][7]` (0x1003c448).
  * Slots 36 and 37 take `dt` (AIAirplane's vf37 too: `ret 4`).
* **Item 2.** CSimAIFightNet::SerializeState went from 0xcd3 to 0xaa6 (original 0xb4c):
  * it writes four rates, not three;
  * the length placeholder is `SimPutInt(s, 0)`;
  * the slave's link is set inline;
  * the point's position uses out-of-line `SimSerDouble` (now `__declspec(noinline)`, FITTED) and an inline int
    (`SimSerPosD`).
  * Before this fix, the new AIFight code had pushed SimNetEx 80 bytes past its range in the from-source link.
* **Pipeline.** `SH3SIM_SRC` now also works for `layouts/sh3sim.py` and `tools/sim8_lm.py`. `SH3SIM_PROGRESS`
  points `layouts/sh3sim_src.py` at a scratch tree's ltcgmatch reports. ltcgmatch writes those reports to
  `re/build/<relative path>`. `sim2_splice.py` resolves scratch paths.
* **Not done:**
  * the item-2 rest: Airplane SerializeState (-0x98) and the null test before `Post` (cl drops it after the
    message stores; open);
  * the large AIShip slots (vf30, vf32, vf36-vf39, Message);
  * AIAirplane vf37 (0x770, needs AIUnit's waypoint step 0x1001e4a0) and vf39;
  * Ship's 0x10007a00;
  * the +0x60 of `.text$yc`;
  * the stream helpers' convention;
  * the .bss placement of g_fSimNullRef/g_apSimTorpedoes.

### gap2 annotations and obj_Hydro::vf40 (2026-11-04)

637 functions spliced (608), hybrid residue 2,433 (unchanged). From source: residue **211,968** (213,829), and the
`.text` virtual size is now the original's (0x31a5b; it was 0x10 short); `RESIDUE_MAX` 212,500.
* **The LTCG variant of gap2_unannot.** `tools/ann_ltcg_unannot.py TU.cpp ...` (list the TUs in link order, i.e.
  LTCG_TUS): compiles /GL, links /LTCG as ltcgmatch does, masks `ltcgmatch.reloc_fields` of every generated
  function of a TU and searches the original `.text` (16-aligned). The /LTCG map attributes many `_$E<n>` of other
  objects to one object (Sensor.obj, Extensible.obj), so `_$E` hits are only candidates; ltcgmatch decides.
* **28 annotations** (appended at the TU ends, decorated-name hints where they name a member), all MATCH:
  `CSimNetCtl::IsKindOf` 0x10001030 (Sim), `??_EsAirplaneCmdMsg` 0x10025ac0 (Airplane), `CSimAttached::IsKindOf`
  0x10006570 (BoldsLauncher), `CSimAIFightNet::Refresh` 0x100246b0 and `cmdr_AIUnit::Leader` 0x1001e360 (AIFight),
  `CSimCountLink::Clear` 0x1001dca0 (AIShip), `??_EsObjPosMsg` 0x10026130 and the 17 TSimCreator registrations
  `$E14..$E62` 0x100326c0-0x100329c0 (SimMessages), Extensible's `$E4` 0x10031c10 and `$E5/$E8/$E11`
  0x10032630-0x10032690. Not annotated: `CSimRotLink`/`CSimRotAngle::IsKindOf` 0x100065c0/0x10006610 (only the
  FITTED SimRefs.cpp emits them), the TSimCreator `CreateObject` 0x10026b50 (two creators fold into it).
* **The `.text$yc`/`$yd` size, found.** Our initializers were already in place; the difference was one atexit
  thunk in `.text$yd` (0x10032470: `mov ecx, 0x10045da8 / jmp [??1sMaterial]`), registered by the STUB
  `obj_Hydro::vf40` 0x100063c0 through a function-local `static sMaterial`. vf40 is the units' debug text, slot 40
  `void vf40(sCamera *cam, int x, int y, char *buf)` (`ret 0x10`; unit_Ship, unit_Submarine and unit_Airplane
  override it, their bodies still STUB): two `sprintf` + `WriteText` lines ("Depth: %.1f m" = +0x180 minus the
  frame's y, "XZ: (%.1f, %.1f) m"), `y += 10` each, then a 160 x 15 bar drawn with the static material
  (0x10101080) at `cam->zNear * 1.001f`. **MATCH**. The from-source `.text` is now as long as the original.
* **Tool fixes (small, additive).** ltcgmatch: `_$E<n>` targets are never resolved by name (every object has its own
  `_$E5`; Hydro's thunk was checked against Extensible's initializer), they are inferred. sim2_splice: `_$E`
  functions are taken at ltcgmatch's `generated` address (the map attributes several objects' `_$E5` to one).

### Seventeenth pass (2026-11-04..09): cmdr_AIShip complete, the units' vf40, size fixes

645 functions spliced (637), hybrid residue 2,433 (unchanged). From source: residue **208,515** (211,968); `RESIDUE_MAX`
209,000. Counts that rose: Airplane 42, AIHumanSub 7, AIShip 23 (`sim9_reg.py --relink`). Sizes are ours / the original's.
* **cmdr_AIShip (TU 19): every slot has a body.**
  * New FITTED classes in AIShip.cpp:
    * `CAIShipGroup` (0x108 bytes, vftable 0x10036c20): the objects of +0x160 (owned) and +0x164 (followed). It holds a
      kind, a 3600 s timer, a link (+0x14), the group's contact `CAIPoint` (+0x58), a refresh timer (+0x100) and the
      members (+0x104: their +0x150 entries).
    * Its members: ??_G 0x10018fb0 and `Clear` 0x10019080 (both **MATCH**), `Merge` 0x10019130 (same size), `Update`
      0x10019210 (0xb8 / 0xc2).
    * The order family of +0x14C (all trivial dtors, ??_G the ICF survivor 0x10019320, **MATCH**):
      * `CAIShipGo` (type 1, 0x2c; its out-of-line ctor 0x100192e0 **MATCH**; a `__forceinline` second ctor stands for
        the copies vf32 inlines);
      * `CAIShipPos` (type 2), `CAIShipTurn` (3), `CAIShipWait` (4), `CAIShipZig` (5).
  * Message 0x10019ad0: **MATCH**. 0x4A342CBD moves the groups' contacts and the position orders. 0x2DD7AA03 (attacked
    by an unknown unit) gives a contact between the heading and the attacker's bearing. The original addresses positions
    through pointers: `SimSub3`/`SimMad3`.
  * vf30 0x1001a490 (0x360 / 0x36a): hearing the noise sources of `s_p44984` (`SSimNoise` view).
  * vf32 0x1001aae0 (0x10e8 / 0x1140): the leader's reaction to a submarine contact. The roles are drawn from six
    candidate lists; groups and orders are created.
  * vf36 0x1001a830 (0x22b / 0x227): the groups' update.
  * vf37 0x1001cab0 (0x680 / 0x65c): the steering. Slot 3 of the ship takes the rudder as `Message(0, bits, 0)`, slot 41
    the throttle (`CSimShipView::Stop(float, int)`).
  * vf38 0x1001d110 (0x8db / 0x90f): collision avoidance, the hit manager probe and the terrain height on both sides.
  * vf39 0x1001da20 (0x201 / 0x20e): damage, flooding, leaving the formation.
  * Helpers in the TU's range, all FITTED names:
    * `SimAIShipNearest` 0x1001aa60, `SimAIShipAppend` 0x1001bc20, `SimAIShipBox` 0x1001bc50;
    * `SimAIShipCenter` 0x1001bd40, `SimAIShipDir` 0x1001be30, `SimAIShipStation` 0x1001bea0;
    * `SimAIShipAttack` 0x1001bfa0 (0x6b7 / 0x706), `SimAIShipKeep` 0x1001c6b0, `SimAIShipFollow` 0x1001c930.
  * Outside the TU:
    * `SimMadV` 0x10004300 (Airplane.cpp, **MATCH**);
    * `cmdr_AIUnit::NextWaypoint` 0x1001e4a0 and `SimAIHostile` 0x1001e310 (AIUnit.cpp: the out-of-line copy of AIFight's
      inline `SimAIEnemy`);
    * `SSimAutoList(list, value)` (Sim.h, same line).
* **The units' vf40** (debug text):
  * unit_Ship 0x100081a0 (0x233 / 0x230): turning circle, rudder, drag, speed. The original has an 8-byte-aligned ebp
    frame that ours lacks.
  * unit_Submarine 0x1000b450 (same size): times, dive, compressed air, ballast tanks, planes, engine, battery, fuel,
    power.
  * unit_Airplane 0x100040a0 (same size).
* **Size fixes that put whole TUs in place:**
  * obj_Funnel::Init: the clone as a `__forceinline SimCloneAt` that returns 0 without a source.
  * The ??_G of cmdr_AIHumanSub: **MATCH**, with a declared empty dtor; the original stores the class vptr.
  * amun_FaTorpedo's copy ctor: the store after an if/else. This also puts AcousticTorpedo in place.
* **The net controllers' ICF ??_G group** (0x1001ee80) is annotated in Bomb.cpp with the hint `??_ECSimBombNet`. Without
  the annotation the group landed at the end of AIFight's range, which pushed AIHumanSub and AIShip 48 bytes late once
  Engage/Assign stayed out of line.
* **Item 4 (the `Post` null test), tried and reverted:**
  * the original converts the message to `IMessage*` after the stores to it and keeps the null test;
  * ours drops it, because the stores prove the pointer non-null;
  * converting before the stores makes cl thread the test into `new`'s branches.
* **Tools:**
  * `tools/sim17_sz.py X.cpp [--all|--summary]`: our sizes against the original's per function. `--summary` gives the
    mismatches per object.
  * `tools/sim17_show.py X.cpp addr..`: the side-by-side of chosen functions.
* **Pipeline note.** A scratch tree under a path that contains `silenthunter_root\` is compiled from the live tree:
  ltcgmatch rewrites such paths. Use a path without it, e.g. `build\sim17\t\SH3Sim` with junctions for Kernel,
  MessageNet, property, FileManager, Utils, SimData and StateMachine.
* **ann_ltcg_unannot.py:** nothing new; the same three non-`_$E` candidates as the gap2 pass.

### Eighteenth pass (2026-11-10): size gaps, the `Post` null test, Hedgehog's class ctor

655 functions spliced (645), hybrid residue 2,433 (unchanged). From source: residue **206,336** (208,515); `RESIDUE_MAX`
206,800. Per-object size mismatches (`sim17_sz.py --summary`, rows of every object incl. inline copies): 299 -> 282.
* **New MATCH:**
  * `CAIShipGroup::Update` 0x10019210: one `||` condition (the original tests the group target twice, once per arm).
  * `CAIPoint::CopyFrom` 0x10016a50: it **returns `*this`** (`mov eax, esi`; a FITTED name for what is probably
    `operator=`), and the rate block +0x64 is a 16-byte `memcpy`.
  * `cmdr_AIFight::Message` 0x10016ca0: the offset vector scaled once into a `float d[3]` (`SimScale`) before the loop.
  * `SimLinkDrop` 0x1001dd70: it **returns bool** (true when the link is empty afterwards).
  * `CSimCountLink::Set` 0x1001dc30: `Notify()` only when the target is cleared (`if (t) Link(..); else Notify();`).
  * wpn_Hedgehog's ??_G 0x1000f800 (a declared empty dtor: the original stores the class vptr first) and copy ctor
    0x1000f860 (`m_f130` copied right after the memset).
  * The SendNetMessage of CSimBoldsNet 0x1002cc30, CSimHedgehogNet 0x1002b4b0, CSimKGunNet 0x1002ad90 (KGun also copies
    the flag byte as passed, no bool conversion).
* **Item 4, the `Post` null test, solved:** store the ID through a reference, `SIDNet &to = m->m_To; to.id = ..;
  to.machine = ..;`. Stores through `to` do not prove `m` non-null, so the conversion to `IMessage*` keeps its test,
  after the stores, as in the original. Applied to the `new` sites that differed (BoldsLauncher, KGun, SimNetEx's bomb,
  AI ship and torpedo nets, SubTorpedoSys); the DCRack, Searchlight and CSimNetCtl sites already matched and keep the
  plain form. The SimNetEx and SubTorpedoSys sites still differ for other reasons (register choice, SimAdd order).
* **Hedgehog's class ctor:** the STUB 0x1000f530 lay within four lines of the FUNCTION list above it, so ltcgmatch's
  "defined below the annotation" rule gave the class ctor to the ??_G annotation 0x1000f800 and the STUB to an adjustor
  thunk. A three-line comment moves it out of range; the binding is right again (the STUB body stays: 0x206 bytes).
* **Size gaps reduced (ours - original):** LeaveFormation -0x3b -> -0x37 (`if (Leader() != this) return;` gives the
  original's second `f` test; `if (best) .. else Disband` gives its two epilogues; the distance terms load y, z, x);
  NewPoint -0xe -> +1 (the target re-read at every use, the position as `SimCopy`); cmdr_AIFight::Detect +37 -> +33
  (the height term, `sens`'s test order, the `up` index and its height local, the rate branches in the original's
  order with `pr /= 1 - sens` first, the obstacle loop's precomputed half widths and `1/dist`, its `continue` tests,
  `hp` re-derived from `u`, the speed dot product's order). vf30's `tm` is now `k / l` then `*= waves + 1` (same size).
  amun_Shell::Update: the fast square root shifts unsigned (`shr`, as the original; size unchanged, -14).
* **Tried, not kept:** vf30's closing-speed term as locals (no change); best/f register ranks in LeaveFormation (+1
  dummy reference of `best` changes nothing: a region effect); scalar `d`/`a` in amun_Shell::Update (-0x1e); SimSerIntI
  writing through a `const unsigned int &` (resolved by cl: the original's stack-slot re-read needs a real address escape,
  i.e. LTCG inlining an out-of-line SimSerInt, which ours keeps out of line; this is most of Airplane/Sub
  SerializeState's gap).
* **retscan** (`retscan.py sh3sim`, now reading `.ltcg.json` reports): 15 hits, all STUB placeholders (Init/Message
  bodies), none in a written function. **literal_scan:** 0 suspects. **ann_ltcg_unannot.py:** nothing new.
* **Tools:** `tools/sim18_tures.py OUT` (positional .text residue per TU range of a from-source relink),
  `tools/sim18_gaps.py [--tu T]` (every bound function's size gap with the running offset in its TU),
  `tools/sim18_align.py SHOW.txt ADDR [--regs] [--drift]` (difflib alignment of a sim17_show listing: inserted/missing
  code and the offset drift). Scratch measurements: `SH3SIM_SRC` plus `SH3SIM_PROGRESS` pointing at the scratch
  tree's reports (`re\build\...` when the tree is under `E:\SH3\build`); otherwise the /ORDER file comes from the live
  reports and renamed functions are mis-placed.

### Nineteenth pass (2026-11-10): STUB bodies (class ctors, wpn_Cannon, obj_Turret, unit_Ship), the `.reloc` floor

663 functions spliced (655), hybrid residue 2,433 (unchanged). From source: residue **199,593** (206,336); `RESIDUE_MAX`
200,000. 83 STUB annotations at the start, **55 left** (28 replaced). `retscan.py sh3sim`: 15 -> 11 hits, all STUB `Init`
bodies. `literal_scan`: 0 suspects. `ann_ltcg_unannot.py`: nothing new (the same three non-`_$E` candidates).
* **The nine STUB class ctors** (obj_Hydro, unit_Ship, unit_Submarine, obj_Turret, wpn_Cannon, wpn_DCRack, wpn_Hedgehog,
  wpn_KGun, wpn_SubTorpedoSys): the property trees are recovered from the original by symbolic execution,
  `tools/sim19_props.py <ctor-va>` (pt_props.py's method for SH3Sim: `EngAlloc(size, 0, 0)`, the base class ctor called
  first with `this` on the stack, `CRuntimeProps`), which prints the nested `new CxxxProp(..)` expression. Sizes are within
  -12..+4 bytes; the differences are which register gets a `new` result's phi (`mov eax, ebp` before a group's child), not
  an ordinal tie (a 0..63 pin sweep changes nothing) and not a shared inline helper (tried for Hydro's two `drag` groups).
  `unit_ShipClass` also walks the tree after `ExportClass`: in obj_Hydro's `Surfaced`/`Submerged` groups it deletes the
  `drag` group's entries after the second (`delete q->m_pChild->m_pNext->m_pNext`). Hydro's +4 moves its later functions
  16 bytes (TU start -16, within the test's tolerance).
* **`??_GCListProp` 0x10008400** moves from Torpedo.cpp to Ship.cpp: with unit_ShipClass written, Ship.obj is its first
  user, as the original's address (Ship's range) says. Torpedo's minimum 18 -> 17, Ship's 15 -> 16 (structural).
* **wpn_Cannon** (TU 8): slots vf29 (aim point, returns 2/4/7/0), vf30, vf31/vf32 (TurnYaw/TurnPitch with the health and
  flood tests), vf35 (ammunition type), vf37 (fire order) and `Message` (SIMMSG_MOVEBY; CSimLinked::Message inlined by
  LTCG) **MATCH**; vf28 (mode flags, 1 byte: the original keeps two `return 0` tails), vf33 (elevation for distance and
  height: the vacuum formula, else a bisection with a log drag term; same size, 87%), vf34 (range at an elevation,
  bisection; -15), Init (the reload animation, the barrel, the muzzles scaled to scene units, the range/elevation solve;
  same length, the original caches 0 in ebx) and Update (recoil, reload, the fire loop over the muzzles with `Shoot`;
  same size). New: `SimAngDist2` 0x1000e8f0 (1 byte). The slot signatures are recovered (vf28(int), vf29(float*,
  float*), vf30(float*), vf31/32(float), vf33(float, float) float, vf34(float) float, vf35(int), vf37(int, int, int, int));
  `m_f184` (reload countdown) and `m_f1C8` (range) are floats; the other float members kept in int fields go through
  `CAN_F` (a cast macro).
* **obj_Turret** (TU 14): vf26 (can bear on yaw/pitch: the arc, the pitch limits, the sectors +0x114), vf27 (now `bool`:
  the current aim in a sector) and Update (yaw steering the shorter way unless the arc forbids it, `SimApproach` for
  pitch, the visual parts through slot 0 or `SimRotate`): DIFF, within 4-0x20 bytes (register choice).
* **unit_Ship** (TU 5): `GetLight` (+ the light offset +0x2B8), `GetWetArea` (the part above the waterline), `Message`
  (rudder clamp to +-40 deg, the two interface queries) written; `CreateInstance` was already the real body (FUNCTION
  now). `vf39` (propeller load) was written and **kept out**: its registers differ and it clobbers ecx, which
  unit_Submarine::vf39 (MATCH) relies on being preserved; the STUB stays with a comment carrying the recovered formula.
* **The `.reloc` floor.** link 7.10 reserves 2 bytes of `.reloc` per DIR32 of its inputs. The from-source link reused the
  hybrid's es_order.obj with its 2,361-slot ballast; with the written code ours reached +108 bytes over the original's
  `.reloc` (test_structure). `layouts/sh3sim_src.py` now sets `CFG['reloc_ballast'] = 0`; sim13_fill's own ballast (2,307
  slots now) restores the size. `tools/sim19_relocs.py OUT` compares the real base relocations per TU (ours 8,340, the
  original 9,463: the STUBs) â€” the reservation, not the real count, was over.
* **Item 3 (the SimSerInt stack-slot re-read), tested, negative:** a plain, non-inline twin of SimSerInt in SimNetEx.obj
  called from CSimAirplaneNet::SerializeState (SimNet.obj) is **not** inlined by our /LTCG link (14 calls against the
  original's 7, with the read half written out too), so it cannot reproduce the re-read; reverted. The original's inlined
  copies need another explanation (a different inlining budget, or the helper inline in the source with its value
  through memory).
* **Not done in this pass:** the task's leftovers (AIShip vf32/vf37/vf38, SimAIShipAttack and the helpers, Detect, AIFight
  vf30/vf31/vf33, unit_Ship::vf40, amun_Shell::Update) and the larger STUBs (Submarine Init/vf42/vf35 need Ship's unwritten
  helpers 0x10006f40/0x100070b0/0x10007a00; obj_Turret::Init 0xaf0 bytes; Hydro Init/vf35; SubTorpedoSys's slots).
* **Residue note.** Replacing a STUB lowers the from-source residue far less than its size: Cannon's range went 8,282 ->
  8,098 bytes although its filler fell 5,216 -> 48, because the residue counts raw bytes and every absolute address
  (globals, .rdata constants, cross-TU calls) differs while .rdata/.data are not in place. Position alone is not what
  the residue measures.
* **Tools:** `tools/sim19_props.py` (class ctor property trees), `tools/sim19_relocs.py` (base relocations per TU).

### Twentieth pass (2026-11-10): recipes 13/32 swept, wpn_SubTorpedoSys's slots, the weapons' Init/Fire

675 functions spliced (663), hybrid residue 2,433 (unchanged). From source: residue **198,427** (199,593); `RESIDUE_MAX`
198,800. STUBs 55 -> **37** (18 replaced). `retscan.py sh3sim`: 11 -> 7 hits, all STUB `Init` bodies. `literal_scan`: 0
suspects. `ann_ltcg_unannot.py`: nothing new (the same non-`_$E` candidates).
* **Recipe sweep** (`tools/sim20_x87.py [X.cpp] [--all] [--dis ADDR]`, new: per non-MATCH function the counts of `fstp st(0)`,
  `lea r,[r2+abs32]` and `add r,abs32` in ours and the original, and an aligned side-by-side with `--dis`):
  * **Item 13: no site.** No DIFF/STUB of SH3Sim has the original's `imul / lea r,[t+sym]`; the global record arrays are
    few (g_apSimTorpedoes is a pointer table) and the records go through `this` members.
  * **Item 32:** applied where the pattern is the plain scalar block: BoldsLauncher Fire's momentum (`double m` = the
    Bold's mass) and DCRack Init's spin (`double s = c.w / dt`). Tried, not kept: amun_DepthCharge::Update's drag block
    (`double ns = -step` and a `double` SimDrag: the original also loads all three components with their abs before the
    products, which no per-statement form gives; and a `double` SimDrag loses DepthCharge Init's MATCH), Ship vf40 (the
    8-aligned frame is not a double local). The other pop-count differences (Turret vf26, the AIShip slots, Torpedo
    Update) are compare/clamp register shapes, not item 32.
* **New rule (return placement).** A chain of separate `if (..) return 1;` statements is tail-merged by cl into the *last*
  one's block, which is laid out as the fall-through of the last test (KGun Init, Searchlight Init: MATCH); one combined
  `||` condition puts the single return at the function end instead.
* **wpn_SubTorpedoSys** (TU 13): vf26 (start an external transfer), vf27 (stop one; recursive through the slot), vf28 (the
  door; `vf28(int tube, bool open)`, SerializeState now passes the index), vf29 (automatic reload, **MATCH**), vf30 (load a
  tube), vf31 (unload), vf32 (fire, with the aim settings from vf33), vf34 (**MATCH**), Update (**MATCH**) and the
  out-of-line helpers `TubeFlooded` 0x10011490 (**MATCH**, `this` ecx / tube eax), `LoadTube` 0x10012830, `Reload`
  0x10013360, `Launch` 0x10013690 (FITTED names). The slots return error codes (1 no tube .. 13 being loaded). The tube
  and bank fields are raw views (`TUBE_F`, `TUBE_B`, `BANK_F`). Reload is +0x14c: our cl unrolls the search for the most
  advanced transfer by four, the original does not (no source form found). Left STUB: the copy ctor, Init, vf33 (the
  torpedo data computer, with its unannotated solvers 0x10013180 and 0x10013050).
* **The weapons:** KGun Init and Fire (**MATCH**: the range table read through `m_pItems` at every use, the loop
  `dist > t[j]`, the depth `max(depth, 20)`), Searchlight Init (**MATCH**) and SetOn, Hedgehog Fire, BoldsLauncher Init and
  Fire (Fire takes no argument), DCRack Init (+0x14: the rack animation's last keys give the charge's speed and spin);
  CSimUnitBase::CreateNet (**MATCH**: `new CSimUnitNet(this)`; SimUnit.cpp includes SimUnitNet.h).
* **obj_Turret::Init's STUB** is now `__declspec(noinline)` with a distinct body: our LTCG inlined it into Searchlight and
  Cannon Init, and ICF resolved its call to CSimAttached::Init. Cannon Init is therefore 959/993 (it was 989 with the
  inlined copy).
* **KGun Update written and kept out** (`#if 0` above the STUB): 0x341/0x33d bytes, but with KGun's copy ctor already 7
  long the range overruns its end and Searchlight starts 32 bytes late (test_tu_starts). Enable once the copy ctor fits.
* **Reloc headroom:** fine (real relocations 8,456 against the original's 9,463; test_structure passes).
* **Swap note:** one sim9_reg run during a swap printed partial counts (total 211, 665 spliced) although ltcgmatch over the
  live tree gives 675; rerun it before writing MIN_SPLICED by hand.

### Twenty-first pass (2026-11-10): the error ladders, Reload's index forms, the weapons' STUBs

693 functions spliced (675), hybrid residue 2,433 (unchanged). From source: residue **195,649** (198,427); `RESIDUE_MAX`
196,000. MATCH (full sim8_lm run) 675 -> **693**. STUBs 37 -> **25** (written: KGun Update, DCRack Drop/Update, Hedgehog
Init/vf26, Searchlight Update, wpn_SubTorpedoSys copy ctor/vf33, unit_Ship vf39/vf35, Submarine
Init, obj_Hydro Update; plus the unwritten 0x10013050, 0x10013180, 0x10006f40, 0x100070b0, 0x10007a00). `retscan.py
sh3sim`: 7 -> 5 hits (the STUB Inits; Hedgehog and Submarine Init now written). `literal_scan`: 0 suspects. MIN_MATCH: BoldsLauncher 13 -> 12 because the
`CSimAttached::IsKindOf` COMDAT 0x10006570 annotation moved to Ship.cpp (Ship.obj now uses CSimRotLink first, as in the
original; it still MATCHes there); Ship 20, Cannon 34, DCRack 15, Hedgehog 15, Searchlight 16, SubTorpedoSys 23, AIFight 26.
* **New rule (error ladders).** The slots that return an error code are written as *nested positive tests* with the error
  return after the block (`if (i >= 0 && i < m_nTubes) { ... return 0; } return 1;`), not as a chain of early `return`s:
  cl then places the error tails where the original has them (after the success path) and pushes the callee-saved
  registers at the entry instead of shrink-wrapping them. wpn_SubTorpedoSys vf26, vf27 (`else if (k <= n) .. else return
  11;`), vf28, vf30, vf31 (`if (..) {..} else SimTubeStore(..); return 0;`) and vf32: all **MATCH** (they were 1-14 bytes
  off). The same ladder shape gives vf30 its single `return 8` (`if (k < 0) for (..); if (k < 0 || !a[k]) return 8;`).
* **Loops of two.** vf28's two door blocks are the loop `for (k = 0; k < 2; k++) if ((&t->m_p18)[k]) {..}` that cl
  unrolls: the original reloads the door pointer at each use, which two written-out blocks do not (cl keeps the tested
  value in a register). Cf. item 32 "Not item 32: a loop of 3".
* **Index forms of the member arrays (item 13/27).** `m_Banks[side].f` / `m_Pairs[side].f` in index form, not through a
  `STorpBank *b`, gives the original's strength-reduced pointers (the bank's at +0x18, the reserve's at +0x08) in vf26,
  vf30 and **Reload** (+0x14c -> -14 bytes: with the index forms cl no longer unrolls the reserve search by four; the
  transfer timer's limit is a float local `lt`, and the transfer loop takes `n`/`a` locals as SimTubeStore does). Reload
  keeps the original's stack convention (`this` on the stack, Update MATCH) only with exactly the original's number of
  `this` references; the remaining difference is `this` in ebp/the bank pointer in ebx (the original: the reverse).
* **LoadTube MATCH**: the tube side sign is `z >= 0 ? 1 : -1` (the original's `test ah,1`; differs from `z < 0 ? -1 : 1`
  only for NaN: a genuine fix), and the position is set through a FITTED `SimSet3(v, x, y, z)` (arguments evaluated right
  to left, so z is computed before y is loaded, as in the original). Launch's effect sign takes the same `>= 0` form
  (NaN case: genuine fix); Launch stays -2 (the tube pointer in ebp and the torpedo object in edi in the original; every
  reference-count lever flips both or neither).
* **BoldsLauncher Fire** (-22 -> -8): `if (b) b = SimSpawn(b, b->parent, 0);` (the original keeps the null test because
  the parent is read after it; behaviour identical); the Bold's axis as a FITTED local copy `ax[3]`. Left: the speed and
  the axis' third component live in stack slots in the original.
* **DCRack Init** (+19 -> -8): the speed and spin vectors through FITTED pointer locals (`v`, `w`), the key arrays re-read
  at each use (FITTED views `KN`, `KT`). Left: the original reloads eax/edx between the two SimMulM3 calls (our LTCG knows
  SimMulM3 keeps them).
* **KGun**: the copy ctor's two block copies through a FITTED `SimDupBlock` (-7 -> -3), which lets KGun Update (written in
  the twentieth pass) in: Searchlight's start holds (test_tu_starts).
* **STUBs written**: DCRack Drop (**MATCH**; `SimNetMaster` now returns `bool`, as the original's `test al,al` shows, and
  stays MATCH), DCRack Update (same size, 12 bytes: the clone pair's esi/edi), Hedgehog Init (**MATCH**) and vf26 (now
  `bool vf26()`, the spigot loading; +0x17), Searchlight Update (DIFF, -6 in the partial link), wpn_SubTorpedoSys copy
  ctor (DIFF, close), vf33 and the torpedo data computer `SimTdcIntercept` 0x10013050 / `SimTdcSolve` 0x10013180 (FITTED
  names; DIFF), KGun Update.
* **Ship/Submarine/Hydro (worker hB).** unit_Ship::vf39 **MATCH** (FITTED inline `ShipRpmRatio`: the original re-reads
  m_pRecs and the owner); Ship's helpers written: `SAirWing::Attach` 0x10006f40 (original size; one `mov ecx,esi` before
  the attaching ctor, SimLabel's convention), `SShip300::Init` 0x100070b0 (+0xd: a loop pad, `lea edx,[eax*4]` for `shl`),
  `SAirWing::Act` 0x10007a00 (-2); unit_Ship::vf35 written (the caller that emits Act; -2); CSimRotLink GetClassID/IsKindOf
  annotated (MATCH); unit_Submarine::Init written (same code length; frame/double-slot permutation left); obj_Hydro::Update
  (MATCH in the partial link; full link +4 only because the STUB CSimUnitBase::Update keeps edx). Genuine fix: slot 42 takes
  `float dt` (Ship vf35 passes dt; the original Sub vf42 takes a float). Headers: Hydro.h (FITTED `SimDrag(v, c)`, the new
  declarations, `noinline` on obj_Hydro::vf35), SimUnit.h (`noinline` on the STUBs CSimUnit::GetLight and
  CSimUnitBase::Update). Several remaining DIFFs are STUB artifacts (a STUB callee that keeps ecx/edx). unit_Ship::vf40 +3
  unchanged (`volatile` reproduces the frame but not the two reads).
* **AI/Shell/Cannon (worker hA).** Cannon vf34 **MATCH** (`(vy + g) * t * ih` twice: a second use stops the forward
  substitution); SimRandom as one float expression (no `double r`: its 8-aligned frame; the inlined copies add `lo` as a
  dword); AIFight vf30, vf31, ReleaseUnits **MATCH**; Searchlight's `SimLightSweep` **MATCH** (`__stdcall`: the original
  ends `ret 8`); amun_Shell::Update -14 -> -2 (a top-tested `while`; the spawn through `obj->local.t`); the AIShip helpers
  SimAIShipKeep/Station/Attack `__stdcall` (`ret 4/8/0xc` like the original), which gives vf37 the original's size.
  * **AIFight vf33 kept out** (`#if 0`, as KGun Update in the twentieth pass): its new form has the original's size (453
    byte diffs), but with vf30/vf31/ReleaseUnits exact Detect's +0x21 alone pushes AIHumanSub and AIShip 32 bytes late
    (test_tu_starts; residue 199,556). The old body stays active. Enable once Detect fits.
  * AIShip vf37's full structural rewrite (0.71 aligned, but our LTCG inlines SimClamp, +40) was tried and
    not kept. Detect, AIShip vf32/vf38, SimAIShipAttack (-0x4e) unchanged.

### Twenty-second pass (2026-11-10): Detect at size, vf33 enabled, the large STUBs

705 functions spliced (693), hybrid residue 2,433 (unchanged). From source: residue **188,640** (195,649); `RESIDUE_MAX`
196,000 -> 189,000 (the new level). MATCH 693 -> **705**. STUBs 25 -> **10** (0x10003600 Airplane Init, 0x10003990,
0x10001a10 `_SimMan::Update`, 0x10025890, 0x1002ecd0, 0x10030780 CSimUnitBase::vf27, 0x10007450/0x10007c10/0x10007d80
unit_Ship Init/vf41/vf42, 0x1000fe20 Hedgehog Update, whose written body is kept out). `retscan.py sh3sim`: 5 -> 2 hits
(the Airplane/Ship Init STUBs). `literal_scan`: 0 suspects. MIN_MATCH raised (Hydro 10, Ship 22, Submarine 22, AIAirplane
12, SimNet 23) and MIN_SPLICED 705: the new MATCHes of this pass.
* **AIFight Detect** (+0x21 -> +1 byte, inside the alignment): one variable `r` for the contact rate (no separate `rate`
  copy: the original keeps it on the x87 stack and merges the two `q < 1` tails); the speed factors through a FITTED
  `AIDot(a, b)` (both operands from memory) and a `double k` with a float product `x` (item 32); `p->m_fSpeed` and `q` with
  item-15 parentheses. **Genuine fix (NaN only):** the lose test is `!(SimRandExp() < t * fLoseTime)` (the original's
  `test ah,41h / je`). Left: the frame (0x4c vs 0x58), `s` in ebp where the original has esi (`me` in ebp), the
  `s_pSimMan` re-reads in the fog block (item 5's `*&` did not help), the order of `q`'s squares (no grouping of the three
  terms gives `ex*ex` first, probed with cl /O2), `k` consumed instead of popped (2 bytes per block). **vf33's new form
  enabled** (same size as the original): residue 195,647 -> 192,143.
* **CSimUnitBase::Update** (STUB -> DIFF, original size, 23 diff runs): the rigid-body integrator (steps of at most 1/30 s,
  vf35, the momenta from the body-frame force and torque, the velocities through the inverse mass/inertia, the position,
  the rotation re-orthonormalised as DepthCharge does, ToTarget). `m_nF0` holds the last frame time as a float (Extensible
  already reads it that way). This makes **obj_Hydro::Update MATCH** (the STUB callee no longer keeps edx). Left: the
  frame (0x30 vs 0x3c), the operand order of the inverse-mass scale (`double k` keeps and pops it; the original consumes).
* **CSimUnit::GetLight** (STUB -> DIFF 99%, 6 bytes: the operand order of `d * inv`): the scene lights' luminance x
  intensity, ambient (class 0xD) in full, parallel (0xE), point and spot (0x10) by the side facing them, point/spot by
  range (+0xE4) and cone (+0xE8, degrees). The class tests are `!=` with the `v = in` cases as else-branches (the
  original's layout); the engine's fast 1/sqrt written inline with a separate float result; the spot test `c > cos(..)`
  after `c` from a scaled copy `n[3]`. **unit_Ship::GetLight MATCH**.
* **wpn_SubTorpedoSys::Init** (STUB -> DIFF 80%, 0x579 / 0x57b): the doors by name and their controllers, the external
  door's compartment, the tube position (door box centre and near face through a FITTED in-place `SimXform`, rows 2/3 with
  item-15 parentheses, the box read at absolute offsets), the initial torpedo, the times (minutes x60, x6 with
  GameplaySettings switch 11) and storage types (an `unsigned` loop: the original's `jb`), the fore/aft tube limits, the
  room damage bindings, the submarine. A TU-private `static bool` (0x10045da0, its only reference; FITTED name
  `s_bSimTubeFree`) is the default "blocked" flag. Left: this in ebx where the original has ebp in the second half, two
  loop pads.
* **Hedgehog Update** written and **MATCH** in ltcgmatch (a float view of `m_n134`, a `vel` pointer for the store order,
  `n` declared before `slot`), but kept under `#if 0` with the STUB active: without the STUB filler, vf26's +0x1b moves
  KGun/Searchlight 32/48 bytes late (test_tu_starts). Enable once vf26 fits: the original reloads `*p` after SetRotation
  (and so keeps SimFindCtlHere's null test) and keeps the slot pointer `q` as its own induction variable; ours derives `q`
  from `p` (declaration order changes nothing).
* **Worker hB (Submarine/Hydro).** Submarine 16 -> 22: SetEngines 0x10009d70, vf44, SSub41C::Pump/Flood, Vent, vf43
  **MATCH**; DepthCtl 0x1000a8d0 0 byte diffs (a double constant not bound); GetWetArea -4, vf42 same size, Blow same size
  (ecx/edx swapped), vf35 -0x12 (registers). Hydro Init -0x10 (loop pads), vf35 +3, vf32 same size. **Genuine fixes
  (signatures):** unit_Ship/obj_Hydro slot 41 takes `(float order, int prop)` (`ret 8`), vf43 `(float depth, bool on)`,
  vf44 `(bool charge)`, `_SimMan::WaveHeight` returns a float and takes `(x, z, v)` (v in/out; 0x100018c0 is still
  unwritten: a FITTED noinline placeholder in SimRefs.cpp, Sim.cpp's empty one removed). Headers: Hydro.h and Sim.h (one
  line each).
* **Worker hA (Turret/SimNet/AIAirplane).** obj_Turret::Init (0xae8 / 0xaec), CSimManNet::SerializeState (0x75a / 0x78e:
  the LTCG conventions of the stream helpers), AIAirplane vf37 (0x745 / 0x761) written; AIAirplane vf39 **MATCH**; new
  helpers SimBlockBegin 0x1002d400 (**MATCH**), SimBlockEnd 0x1002d440, SimPutIntV/SimReadByte/SimWriteByte (SimNetEx). The
  empty `CSimNetCtl::Action` is annotated at 0x1002f190, the original's copy of the ICF group of empty `ret 4` slots
  (before, the 3-byte STUB SerializeState stood for the group at 0x1002d5e0; a placement fix). Turret.h: `noinline` on
  TurnPitch (8 callers in the original, never inlined). Left: Turret Init's `*p ? Message : 0` null test (cl drops it, as
  in Hedgehog vf26), vf37's kept dead store.
* **Not done:** SubTorpedoSys Reload (this/bank pointer ebp/ebx) and Launch (-2): no new lever tried in this pass.

### Twenty-third pass (2026-11-10): the null-test rule (recipe 38), Hedgehog Update in, the last STUB bodies

709 functions spliced (705), hybrid residue 2,433 (unchanged). From source: residue **182,040** (188,640); `RESIDUE_MAX`
189,000 -> 182,400 (the new level). MATCH 705 -> **709** (Hedgehog Update, `_SimMan::WaveHeight`, `SimRound`, unit_Ship::vf41).
STUBs 10 -> **4** active (Ship Init and CSimUnitBase::vf27 written but kept out, see below; sObjPosMsg::Serialize 0x10025890
unchanged), plus the formerly unwritten WaveHeight now written. MIN_MATCH raised (Sim 59, Ship 23, Hedgehog 16) and
MIN_SPLICED 709: the new MATCHes of this pass.
* **Recipe 38 (new, codegen-recipes.md).** cl threads a null test of the *lvalue itself* through the stores/tests before it;
  a test of a copy (a local, an inline parameter) survives. A local array walked through a pointer is register-promoted
  (no reload after a call, no null test, and a second pointer IV is rebased on the first); the index form `o[n]` gives the
  original's reload, null test and separate IV.
  * **Hedgehog vf26** +0x1b -> -4: `o[n]->..` (n counting the pair) and `*q++`. Left: `k` and `q` swap ebx and a stack slot
    (item 20: one dummy reference of `k` flips them; no code-neutral form found: do-while, `k <= 1`, `k = 2n-1`, an n-controlled
    loop, q declared outside, `*q = ..; q++`, local `b` re-read from `o[n]`, all tried).
  * **Hedgehog Update enabled** (MATCH; the `#if 0` of the twenty-second pass removed): vf26 is no longer longer than the
    original, so KGun/Searchlight keep their starts.
  * **Turret Init** -4 -> the original size: `sRuntimeInstance *c = *p; *p = !c ? 0 : c->Message(..)` (the `!c ? 0 :`
    order puts the null arm first, as the original). Both are equivalent source forms, no behaviour change.
* **obj_Hydro::Init** -0x10 -> the original size (22% -> 93% similar): `f` computed before `q[0]` is stored (the original
  computes it before the store, so `m_n294` is re-read after it), and a FITTED local `z0` for the box's +0x78 (the original
  loads it once and keeps it on the x87 stack). Left: SimMul's term order (a shared helper), the e[] store order.
* **Worker hB (Sim.cpp, SimUnit.cpp, Extensible.cpp).** `_SimMan::WaveHeight` 0x100018c0 **MATCH** (the 65x65 sea grid of
  CGameSim +0x2D0, tiled, the vertical speed out through `v`; the height in two statements), the new helper `SimRound`
  0x10001f90 **MATCH**; SimRefs.cpp's placeholder removed. `_SimMan::Update` 0x10001a10 written (DIFF, 0x253 / 0x396: the
  light mean, dark flag at 0.21, the wave speeds; the original unrolls the 4225-vertex loops 4x with a remainder loop, which
  no constant-bound form gives: ours 5x or not at all). CSimUnitBase::vf27 0x10030780 written (the contact impulse
  denominator; original size, 10 byte diffs) but **kept under `#if 0`**: SimUnit is the last TU and its other functions are
  already too long, so the body pushes `.text` 0x30 past the original (residue +2,219). obj_Snorkel::Init 0x1002ecd0
  written (0x1b3 / 0x1bc; the rest is SimPosIn's LTCG convention, SimPosIn 0x10002b60 being a DIFF). sObjPosMsg::Serialize
  stays a STUB (0xa5 against 0x97: the SimNetEx stream helpers' conventions). **Genuine fixes:** WaveHeight, Update and vf27
  have real behaviour (vf27 returned 0).
* **Worker hA (Ship.cpp, Airplane.cpp).** unit_Ship::vf41 **MATCH** (the propeller order; `prop == -1` recurses over the
  clutched propellers). **Genuine fix (signature):** slot 41 returns `int` (0, 1 bad index, 2 engine stopped; Hydro.h one
  line). unit_Ship::vf42 0x10007d80 written (4 byte diffs: the operand order of `m_vF[2] += thrust`; the function is 0x2e8,
  not Ghidra's 0x15f). unit_Airplane::Init (0x380 / 0x382) and vf35 0x10003990 (0x5b8 / 0x5e9; the autopilot) written.
  unit_Ship::Init 0x10007450 written (original size, register allocation left: SimPosIn's convention again) but **kept under
  `#if 0`**: the Ship TU's other DIFFs (SShip300::Init, SAirWing::Attach, the class ctor) are 48 bytes too long in total, which
  the STUB's filler absorbs (with the body Submarine starts 48 late, test_tu_starts).
* **Not fitted (size leftovers):** CSimManNet::SerializeState -0x34 and sObjPosMsg::Serialize (the stream helpers' LTCG
  conventions); unit_Submarine::vf35 -0x12: every original caller of `SimApproach` 0x100084c0 (13; v in ecx) keeps the pointer in
  a callee-saved register across the call, while our LTCG knows SimApproach leaves ecx alone and reuses it (same family as
  DCRack Init's SimMulM3 note); cmdr_AIAirplane vf37 -0x1c: the original keeps SimSub3's dead `d[1]` store (an int store, a
  pointer alias and an inline helper for the zero changed nothing); AIFight Detect (unchanged); the this-register swaps of
  SubTorpedoSys Reload/Launch/Init (not tried).

### Twenty-fourth pass (2026-11-10): SimPosIn's convention (recipe 39), Ship Init and vf27 enabled, the .rdata literals

MATCH 709 -> **714**, 714 functions spliced (709), hybrid residue 2,433 (unchanged). From source: residue **176,263** (182,040);
`RESIDUE_MAX` 182,400 -> 176,600 (the new level). STUB stand-ins: unit_Ship::Init and CSimUnitBase::vf27 removed (their bodies are compiled now);
sObjPosMsg::Serialize 0x10025890 is the only `// STUB:` left (its body is the call sequence; 0xa5 / 0x97). The MISSING
0x100255b0 (SimWriteInt, inlined into every caller) is unchanged. MIN_MATCH raised (Sim 61, Extensible 39,
AIUnit 10) and MIN_SPLICED 714: the new MATCHes of this pass.
* **Recipe 39 (new, codegen-recipes.md).** A callee declared `inline` but never inlined (a COMDAT) gives its LTCG callers no
  register-preservation knowledge, while keeping its own register convention. Probe `re/experiments/sim24/probe2.py` (a SimPosIn/
  SimXformPt copy, 169 -> 171 bytes); no effect from `__declspec(noinline)` or the definition order.
  * **SimPosIn 0x10002b60 MATCH** and **SimXformPt 0x10002c10 MATCH**: `inline` on SimXformPt's prototype (FITTED) gives
    SimPosIn the original's `out esi, obj edi, anc ebx, p ecx` (`mov edx, esi` before the call); the bodies' term orders
    follow the original (SimPosIn: `p ? SimXformPt : copy`, the loop reads `out[]` at every term, three temporaries stored
    `out[2], out[0], out[1]`; SimXformPt the same, its rows `m[r][2] p2 + ..`). SimXformPt now follows SimPosIn in Sim.cpp,
    as in the image.
  * **obj_Snorkel::Init 0x1002ecd0 MATCH**: with SimPosIn's convention the call matches; the travel's tail computes `m_fC8`
    in each branch from the re-read `m_fC4` (the original keeps `m_fMaxHeight` on the x87 stack; the `lo` local of the
    twenty-third pass spilled it to a stack temp).
  * **obj_Extensible::Update 0x1002ec10 MATCH**: `inline` on SimApproach's definition (Ship.cpp, FITTED); the twelfth pass's
    "`this` in edx across calls" note. unit_Submarine::vf35 -0x12 -> -0xf (other differences). `inline` SimMulM3 loses its
    own MATCH (not applied; DCRack Init's reload stays open).
  * obj_Extensible::Init 0x1002e960: Snorkel's forms (the ext_time ternary instead of SimMax, if/else for the travel) take it
    from 50% to 75% (155 -> 83 byte diffs, +2 bytes). Left: our LTCG keeps the stored `m_fMaxHeight` in a stack temp across
    SimPosIn (it knows the call writes only `p`), the original reloads it. Neither `inline`/`noinline` on SimPosIn or
    SimXformPt nor a SimRefs caller with a non-local `out` changes it (`re/experiments/sim24/probe3.py`); an opaque call does. Open.
* **cmdr_AIUnit::NextWaypoint 0x1001e4a0 MATCH**: `(int)(100.0 * (Random32() * (1.0 / 4294967296.0)))`; in the other order
  cl folds the two constants into one double (100/2^32), which the original does not have.
* **unit_Ship::Init 0x10007450 enabled** (DIFF, 0x57d / 0x5ad): with SimPosIn's convention the body is 0x30 *shorter* than the
  original, so the Ship TU fits (Submarine at its start). Its .rdata (CSimRotAngle's vftable 104 bytes, "@helix_bubbles",
  alignment) put `.rdata` 48 bytes over the original (test_structure); the literal fixes below bring it back to exactly
  0x8848 (the `.rdata$zz` filler is 0). Left in Init: the original keeps `this` in a stack slot and the record pointer in ebp
  in the propeller loop (`m_pRecs` re-read, a byte-offset IV, the zero stored through `obj`'s register), and aligns
  ShipFind's inlined loop head (`jmp / lea ebx,[ebx]`).
* **CSimUnitBase::vf27 0x10030780 enabled** (DIFF, the original size, 10 byte diffs of scheduling). SimUnit was not too long
  in its own functions: our LTCG inlined `SimUpdateMatrices(child, 3, true)` (one level of the recursion, the sibling loop)
  into ToTarget and MoveTo and declined SimRefresh (an out-of-line 0x74-byte COMDAT the original does not have).
  `__forceinline` SimRefresh (SimUnit.h) and `__declspec(noinline)` SimUpdateMatrices (both FITTED) give the original's
  shape: ToTarget 0xd4 -> 0x101 (0x105), MoveTo 0xe7 -> 0x10f (0x110), `.text` exactly the original size with vf27.
* **.rdata: constants the original does not have** (`re/experiments/sim24/rdextra.py`: every `__real@` of our link not in the original's
  .rdata).
  * AIShip's FITTED `SimRandomI` now adds `lo` after the narrowing, as the out-of-line SimRandom does:
    `(float)(r * (hi - lo)) + lo` (the original's `fadd dword [lo]`; ours had `(double)lo` constants). cmdr_AIShip::Update
    -1 reloc error (its left difference: `m_f180` copied through the x87, `m_f178` as an integer).
  * unit_Submarine::vf42: `(float)(SUB_D(0x3A0) / SUB_D(0x398))` in the battery ternary (the original loads `1.0f`, not a
    double 1.0). Equivalent (the result is narrowed to the float `bat` either way).
* **Genuine fixes (values):** the original's literals, one ULP from ours: `0.5149993f` -> `0.51499933f` (AIShip, 5 uses:
  0x3f03d6ff, as AIAirplane/Torpedo already had), `0.981f` -> `0.98100007f` (Cannon Init/vf33: 0x3f7b22d2),
  `57.29578f` -> `57.295784f` (Cannon Update: 0x42652ee2). From literal_scan's informational list: Submarine DepthCtl's `sin(0.24434609f)` -> `sin(0.24434608f)` (the original's double is that float widened) and vf40's `0.00053937585` -> `0.0005393758528567925` (the original's double). **Genuine fixes (behaviour):** unit_Ship::Init and
  CSimUnitBase::vf27 run their real bodies (vf27 returned 0); SimRandomI rounds as SimRandom (float sum).
* **Not done:** the SimNetEx stream helpers (task 5): the original's SimSerInt takes the stream in eax and the value in ecx,
  SimWriteFloats/SimReadFloats the stream in ecx, the vector in ebx and the count in edi (callee-saved registers as
  parameters, as SimPosIn's), SimSerDouble the stream in esi; sObjPosMsg::Serialize keeps the stream in esi and copies it
  into ecx/eax before each call. The helpers' own bodies decide these (item 14); not attempted.

## From-source link (2026-11-03, thirteenth pass)

`layouts/sh3sim_src.py`, test `tests/test_relink_sh3sim_src.py`, diagnostics `tools/sim13_src.py` (TU start
offsets, fillers, section table, Rich, imports, residue per section; `--run` relinks first). No blob: every game
byte comes from the 36 TU files.
* **Inputs, in order:** `es_order.obj` (es_actblob's first object with no ranges: the original's import load
  order as undefined symbols, the phantom-import stubs, the .reloc ballast); the 36 /GL objects in object order
  (SimRefs.cpp is not linked); `sim13_fill.obj` (plain); two empty 100/3077 objects (38 /GL records); the
  hybrid's libraries.
* **Placeholders (FITTED, sim13_fill.obj):** the names the compiled objects leave undefined (53 in the thirteenth
  pass, 17 in the fourteenth, none since the fifteenth: the unit and
  weapon nets' members of TU 30, the AI nets' SerializeState, amun_Torpedo::Explode, `g_fSimNullRef`), found by a
  trial link with /FORCE:UNRESOLVED: a `ret` padded to 16 bytes (or a 4-byte .bss variable). A table of
  pointers to the 20 original imports no compiled code uses yet (their users are STUBs) keeps the import
  directory and IAT complete.
* **Phantoms:** as the hybrid's, with two changes. Our IL loads three import members that LTCG then drops
  (`~sController`, the placement `operator new`, `IObjectCreator`'s vftable): they stand for three of the 116
  phantoms (the last two Kernel and the last MessageNet gap are dropped), and Import0 is 275 again. The phantom
  pool skips MSVCR71's `operator new`/`delete` (es_actblob's new additive `phantom_exclude`): EngOperators.h
  defines them inline and the import member's thunks would collide.
* **/ORDER:** every function the ltcgmatch reports bind (MATCH, DIFF, STUB), in original address order; the
  first trial link adds each ICF alias next to its ordered name (an unordered survivor would otherwise land after
  all ordered code) and each TU's unbound functions at the end of its range.
* **Fillers (measurement, kernel.py's KERNEL_PAD):** an int3 COMDAT (kept by /INCLUDE) after each TU's last
  ordered function, grown over up to ten trial links until every TU's first bound function (the most common
  offset of its first five) and the first import thunk sit at their original addresses; `.rdata$zz` and
  `.bss$zz` restore the data-group sizes, and an unreferenced COMDAT with N relocations the .reloc size.
  `SH3SIM_PAD=0` / `SH3SIM_ORDER=0` turn them off; `SH3SIM_TUS`, `SH3SIM_SRC` choose other TUs or a scratch
  source tree for experiments.
* **Result:** file size, PE header offset, section table (virtual sizes too, except .text: +0x60 in .text$yc,
  whose initializers are longer), the Rich record set, every import with hint, the IAT positions of the import
  directory, the 57 `.CRT$XCU` slots and all 36 TU starts match. Residue ~220,000 bytes (.text 176,000: the
  fillers stand for STUB and unwritten code; .rdata 25,000; .reloc 19,000; .data 400); 52 IAT slots differ (the
  hybrid: 50). The hybrid stays the reference for the residue.
* **The 38 /GL objects (question 38-vs-39, not settled).** The from-source link reproduces the Rich record set
  with 36 compiled objects and two empty ones, so the count only says that at most 38 TU files can be compiled;
  it does not choose the merge. `tools/sim13_strs.py` compares the .rdata order of the class strings: the original
  has SimLabel > Extensible > Snorkel > ConningTower > Pendulum > Funnel and Torpedo > LuTorpedo > FaTorpedo
  (descending), our link the object order. A probe (three /GL objects sharing a header of inline functions with
  literals) shows that LTCG puts a literal into the block of the object whose code uses it, blocks in object
  order, each newest first (item 16). So each reversed group is *one* object's literal list, which would make
  SimLabel..Funnel (or the three torpedo TUs) one object, i.e. far fewer than 38: the reversal has another cause
  (string pooling across objects, a header shared differently, a different literal-creation order) and is no
  evidence for a single boundary. The leading hypothesis (Extensible and Snorkel one object, from the order
  Extensible, Snorkel, the rotating parts' Action, `??_Gobj_Extensible`, ConningTower, Pendulum) is unchanged.

### SimMessages.cpp

`SimMessages.h/.cpp` (FITTED file names) hold the network messages `sObjDestroyMsg` ..
`sContactMsg`, their bases and their creators. The names are attested by the creators' `GetName`
strings; the net types are 0x96C-0x981. `ltcgmatch`: **86/101 MATCH** (89/104 before the third
pass: GetID 0x10001000, OnReceive 0x10001020 and GetPhysicalDest 2 0x10001060 are now Sim.cpp's,
the first object, which emits them first).
* **Bases (FITTED names):**
  * `CSimMsg : CMessage` (+0x24..+0x34). Its destructor cancels a queued message.
  * `CSimObjMsg` adds a registered ID at +0x38. Its constructor 0x10025770 takes `this` in esi;
    its destructor is 0x10002c70.
  * `CSimTargetMsg` adds the target at +0x3C. OnReceive (0x100264a0) forwards the message to the
    target's IBaseObject at +0x40.
* **SSimID** stands for the SIDNet member. SH3Sim imports none of SIDNet's members: the nil test
  and the nil initialisation are inline. IMessageNet.h's client view makes them noinline
  imports, so a plain struct keeps the shared header untouched.
* **Creators:** `TSimCreator<T, ID>` differs from MessageNet's `TObjectCreator`: it has 5
  vftable slots (no GetCreator), and `CreateObject` uses plain `new`, i.e.
  `EngAlloc(size, 0, 0)`.
* **ICF:** the original folds identical bodies, so each surviving address is annotated once.
  Examples: every `GetPhysicalDest` returning 5 (0x10026450), the `??_G` of the CSimMsg family
  (0x10025f50), and a creator's GetType with its message's GetObjectType.
* **DIFF:**
  * the stream helpers 0x100243f0-0x10024580 (SimSerInt, SimReadInt, SimWriteFloats,
    SimReadFloats): our LTCG puts their parameters in other registers, so the Serialize
    functions that call SimSerInt differ too. Third pass: the original passes the stream in
    eax and the value pointer in ecx (ours: ecx/eax); swapping the declared parameter order
    changes nothing. The original also keeps the dword in a stack slot (`push ecx`) and re-reads
    it after every byte store (SimSerInt), resp. stores it there dead (SimReadInt): the byte
    writer took the local's address across a call that only LTCG inlined. A non-inline
    SimPutInt in the same TU does not reproduce it (still a register), so the helper probably
    lived in another object (the original has these helpers before SimMessages, TU 28's area);
  * `~CSimObjMsg` (0x10002c70, `this` in esi): annotated in Sim.cpp since the fifth pass (see
    there);
  * the CreateObject of ShipCmd, SubDepth, CannonFire, KGun and ExtensiblePos: the store order
    of members whose layout is only partly known.

## Relink: LTCG-aware splice (2026-11-03)

`layouts/sh3sim.py` lists the reconstructed TUs (`LTCG_TUS`). `tools/sim2_splice.py` then:
1. compiles them `/GL` and links them `/LTCG`, as ltcgmatch does;
2. takes every MATCH function's generated bytes from that scratch image;
3. turns the DIR32 fields (from the scratch `.reloc`) and the outgoing rel32 operands into COFF
   relocations, bound by the original's target addresses through es_actblob's new additive
   `splice_fn` hook.

A correct splice leaves the image unchanged: 185 functions (10,548 bytes; 182 / 10,524 before the
adjustor thunks, 167 / 9,402 before
SimNet.cpp, 143 / 6,861 before SimUnit.cpp) are spliced and the residue stays at **2,433** (89 functions / 2,748 bytes with SimMessages alone). `SH3SIM_SPLICE=0` turns the splice off.

The next step is a from-source /LTCG link (next section).

## From-source link plan (2026-11-03, eleventh pass; realised in the thirteenth pass, see "From-source link": no blob pieces, placeholders instead of carves)

Every /GL object now has a source file. The hybrid can therefore move to kernel.py's scheme
(`layouts/kernel.py`, class Assembly; ltcg.md section 5): compiled /GL TUs plus blob COMDATs, placed by /ORDER.
1. **A new layout, `layouts/sh3sim_src.py`**, modelled on kernel.py. `SH3SIM_COMPILED` (a comma list, `all` or
   `none`) chooses the TUs compiled from source. Every other TU is a blob piece: one COMDAT per original
   function, with COFF relocations from `.reloc` and the cross-piece calls (as es_actblob does). Take the
   function starts from the Ghidra export plus `sim7_fns.py`, which finds the inline members Ghidra misses.
2. **Link inputs in object order** (`sim8_lm.ORDER`):
   * Sim.cpp first: it holds the header inlines. A compiled TU that is not first would otherwise duplicate the
     first object's header group (ltcg.md).
   * Then the other TU files, with the 2 plain objects as blobs.
   * Then the libraries and phantoms, exactly as `layouts/sh3sim.py` has them.
   * SimRefs.cpp is **not** linked: it would add an export and code. Every helper it keeps alive must then be
     called by a compiled TU or offered by a blob.
3. **/ORDER file**: every function in original address order, by decorated name.
   * Names come from the annotations, using the binding ltcgmatch already makes (address -> our symbol).
     Blob functions are named `sim_<addr>`.
   * /ORDER also fixes the placements that are not source properties:
     * the class-definition block 0x1002dda0-0x1002e45f (Extensible..Sensor members, annotated in their own TUs);
     * the inline members of the four torpedo classes in Torpedo's range;
     * the IsKindOf COMDATs of later TUs in Airplane/Ship/Cannon;
     * the ICF survivors (`??_G` 0x1001ee80, 0x10020580, 0x1002f0e0) and the adjustor thunks emitted with Sim.obj.
   * Functions LTCG makes static cannot be ordered (LNK4037). Check the map for them first. In Kernel they
     were `$E` thunks and file-static helpers; none are known in SH3Sim. Give helpers global linkage.
4. **Carves** (kernel.py's term):
   * A name that a compiled TU references and no compiled object defines (an unwritten helper such as
     0x10007a00, 0x1002cda0, or TU 30's members) is a blob COMDAT of the original function.
   * A header inline that both define is offered by the blob with selection LARGEST (KERNEL_SEL).
   * Names with no known address get a `ret` stub.
   * A blob reference to a compiled function removes its LTCG custom convention (ltcg.md section 5). Expect
     DIFFs in compiled callees of blob callers until both sides are compiled.
5. **Fillers** (KERNEL_PAD): int3 COMDATs after each compiled TU, plus data-group fillers. Grow them until every
   TU starts at its original address, so each TU's residue stays local. Measure with `kernel_shiftprof.py`;
   check constants with `kernel_constcheck.py`.
6. **Initializers**: `.text$yc` follows object order and must reproduce `.CRT$XCU`'s 57 slots (`sim2_xcu.py`).
   Extensible.cpp defines its statics in slot order (Extensible 51, Snorkel 52, ConningTower 53, Pendulum 54);
   SimMessages' creators are slots 29-49. Verify slot by slot after the first link.
7. **Data**: the LTCG module's .rdata/.data/.bss follow the pass-1 CRT data, as now.
   * In the original, the per-object string blocks are not in object order (the torpedo and `obj_` groups are
     sorted or reversed; see "TU map"). .rdata will need the rules of codegen-recipes items 16/23, or a data blob.
   * `.data` starts unaligned at 0x1003c0f4, so the `.CRT$ZZ` device stays.
8. **Order of work**:
   * Start with `SH3SIM_COMPILED=Sim` (the header group).
   * Then add the TUs with no DIFF or STUB left (CostalDefense), then the near-complete ones (Bomb, Funnel,
     Sensor, SimLabel, BoldsLauncher, AIAirplane).
   * Keep a per-TU residue test like test_relink_kernel's.
   * The hybrid splice stays the reference until the from-source residue is lower.

## Fitted, not recovered

* The phantom names, placement and the phantom DLL (`layouts/sh3sim_phantoms.json`).
* The `.CRT$ZZ` name and POST's Rich rewrite. These are layout devices, not original
  properties.
* The 38 empty `100/3077` objects stand for the /GL objects.
* SimMessages:
  * the file names `SimMessages.h/.cpp`;
  * the classes `CSimMsg`, `CSimObjMsg`, `CSimTargetMsg`, `SSimID`, `TSimCreator`, the macro
    `SIMMSG_COMMON`, and all member names;
  * the stream helper names (`SimSer*`, `SimRead*`, `SimWriteFloats`, `SimPutInt`) and their
    placement in this TU (the original has 0x100243f0-0x10024580 in an earlier object);
  * `__declspec(noinline)` on SimSerInt and SimReadInt (`// FITTED noinline`: the original keeps
    them out of line, our LTCG inlines them);
  * the placeholder `Serialize` bodies of the messages not analysed yet (unannotated).
* Sim.cpp / Sim.h (only the file name Sim.h and its lines 237/252 are attested):
  * the file name `Sim.cpp`; every class, member, constant and helper name (`CSimController`,
    `CSimLink`, `CSimLinked`, `CSimNetCtl`, `CSimManNet`, `_SimManClass` aside from the
    attested runtime name "_SimMan", `CGameSim`/`CSimScene` stand-ins, `SSimPos`,
    `SSimAIWeapon`, `SSimDetection`, `SSimCfgLoader`, the `Sim*` helpers, the `SIMMSG_*` and
    `*_CLASSID` names);
  * the explicit IsKindOf chains (`id == 0x13 || id == 0x11 || sRefTarget::IsKindOf(id)`) in
    place of inline `sRenderController`/`sController::IsKindOf` (Kernel.h is unchanged);
  * `__declspec(noinline)` on `_SimMan::SetInstance` (`// FITTED noinline`);
  * the line layout of Sim.h around the attested lines 237 and 252.
* `Sim/SimUnit.h` (file, `CSimUnitBase`, `CSimUnit`, `SSimFound`, `SSimVec4`, the `vfNN` slot
  names) and `CostalDefense.cpp` (file name, `SCostal178`, member names; the class and runtime
  names `unit_CostalDefense` / "Costal battery controller" are attested).
* `SimRefs.cpp`: a placeholder for the callers in unwritten TUs (see "Pipeline"). Its
  SimUpdateMatrices call was dropped in the fourth pass, because SimUnit.cpp calls it.
* SimUnit.cpp (fourth pass):
  * the file name;
  * `CSimImpulse`, `SSimMat3`, `SSimFrame`, `SSimV3`, `SSimGeomBox`, `SIMMSG_MOVEBY`, and every
    member and slot name;
  * the inline helpers `SimZero`, `SimCopy`, `SimAdd`, `SimScale`, `SimMul`, `SimRefresh` and
    `SimBoxInertia`;
  * `__declspec(noinline)` on `CSimUnitBase::SetState` (`// FITTED noinline`);
  * the STUB bodies of CreateNet, vf27, Update and GetLight.
* CostalDefense.cpp: `SCostal178`'s `float m_184[4]` with its memset in the body (it replaces the
  fitted `SSimVec4`).
* SimNet.cpp (fifth pass): the file name; the slot names `OnNetMessage`, `SendNetMessage`,
  `SerializeState`, the helper name `Start`, `Send`'s parameter names; `__declspec(noinline)`
  on the CSimNetCtl ctor and on `Start` (`// FITTED noinline`); the STUB
  `CSimManNet::SerializeState`. `SimRefs.cpp` no longer calls SimMessageAll (Send does).
* Eighth pass: the file names `Submarine.cpp`, `BoldsLauncher.cpp`, `Cannon.cpp`, `DCRack.cpp`,
  `Hedgehog.cpp`, `KGun.cpp`, `Searchlight.cpp`, `SubTorpedoSys.cpp`, `Turret.cpp`, `SimLabel.cpp`,
  `Sim/SimAttached.h`, `Sim/Turret.h`; the names `CSimAttached`, `CSimValueSrc`, `CSimShipNet`,
  `CSimSubNet`, `CSimTurretNet`, `CSimCannonNet`, `CSimBoldsNet`, `CSimDCRackNet`, `CSimHedgehogNet`,
  `CSimKGunNet`, `CSimSearchlightNet`, `CSimSubTorpedoNet`, the macro `SIM_WEAPON_NET`, `g_fSimNullRef`,
  `CSimLink::Attach`, the 4-argument `SimNetSetup`, every `S*` member struct and every member and slot
  name (the runtime class names, descriptions and property names are attested); `__declspec(noinline)`
  on the weapon ctors, the STUB class ctors and `unit_Ship::vf39` (`// FITTED noinline`); the
  `ApplyImpulse` call in unit_Submarine::Message (slot 29 of an unknown class); the STUB bodies
  (distinct on purpose, see "Eighth pass"); Hydro's and Ship's formerly empty STUB bodies.
* Ninth pass: the file names `AIAirplane.cpp`, `AICostalDefense.cpp`, `AIFight.cpp`, `AIHumanSub.cpp`,
  `AIShip.cpp`, `AIUnit.cpp`, `Sim/AICmdr.h`; the names `SAIGroup`, `SAIFormation`, `CSimAIHost` (stand-ins
  for sh3.exe's AI records; the first two are CUnit / CUnitGroup since cleanup C5), `SimUnlink`, `CSimAIUnitNet`, `CSimAIFightNet`, `CSimAIShipNet`, `CAIPoint`,
  `CSimCountLink`, every member and slot name (the runtime class names, descriptions and property names
  are attested); `__declspec(noinline)` on CSimAIFightNet's ctor, CAIPoint's ctor and Reset,
  `cmdr_AIShipClass()`, and on the STUBs `cmdr_AIFight::ReleaseUnits`, `~cmdr_AIShip`, `cmdr_AIShip::Init`
  (`// FITTED noinline`); the STUB bodies (distinct on purpose); `sim9_reg.py` is a tool, not source.
* Tenth pass: the file names `Bold.cpp`, `Bomb.cpp`, `DepthCharge.cpp`, `Shell.cpp`, `Torpedo.cpp`, `LuTorpedo.cpp`,
  `FaTorpedo.cpp`, `AcousticTorpedo.cpp`, `Sim/Amun.h`, `Sim/Torpedo.h`; the names `CSimAmmo`, `CSimAmmoNet`,
  `CSimBombNet`, `CSimTorpedoNet`, `SSimBombBay`, `STorpSpeed`, `STorpSteer`, `g_apSimTorpedoes` (its size),
  `SimSqr`, `SIMMSG_AMMOHIT`, `SIMMSG_BOMBDROP`, every member and slot name (the runtime class names,
  descriptions and property names are attested); the `CUnit` stand-in class in Amun.h (only its name, the
  ctor and +0x4c are attested by the import and the code); `__declspec(noinline)` on the ammunition ctors and
  copy ctors, amun_Bold's ctor, the STUB class ctors, `STorpSteer`, amun_DepthCharge Init/Update, amun_Torpedo
  Init, obj_Hydro Init/Update (`// FITTED noinline`); the STUB bodies (distinct on purpose), including the
  new bodies of `CSimUnitBase::Update` and `obj_Hydro::Update`; the placement of the derived torpedo classes'
  inline annotations in their own TUs.
* Eleventh pass:
  * file names: `Extensible.cpp`, `Funnel.cpp`, `Sensor.cpp`, `SimNetEx.cpp`, `Sim/Extensible.h`,
    `Sim/SimParts.h`, `Sim/SimMath.h`;
  * class and function names: `CSimExtensibleNet`, `CSimRotLink`, `CSimRotAngle`, `SSimSmoke`, `SimMulM3`,
    `SimWrap`, `SimApproach`, `SimRotate`, `SimNetMaster`, `SimClampAngle`, `SimAngDist`,
    `obj_Turret::TurnYaw/TurnPitch`, and every member and slot name (the runtime class names, descriptions,
    property names and enums are attested);
  * Funnel.cpp's local copies of `SimUnlink` and `SSimGeomBox`;
  * in Sim.h, the owner-less `__forceinline CSimLinked(sRuntimeInstance **)` and `CSimLink::Own`
    (`// FITTED`); they reproduce the store order of the attaching ctor;
  * `__declspec(noinline)` (`// FITTED noinline`) on `CSimLinked::SetLink`, `SimFindCtl`, `CSimExtensibleNet`'s
    ctor, obj_Extensible's ctors, and obj_Funnel's and obj_Sensor's ctors and class ctors;
  * the STUB bodies (distinct on purpose);
  * the placement of the part classes' inline annotations in their own TUs (the original has them in TU 31's
    block);
  * SimRefs.cpp's new callers (the two rotating parts, SimMulM3, SimApproach, SimRotate, SimNetMaster,
    TurnYaw/TurnPitch); it no longer calls SetLink and SimFindCtl;
  * the stream helpers' placement in SimNetEx.cpp (the region is attested, the file is not).
* Seventh pass: the file names `Airplane.cpp`, `Hydro.cpp`, `Ship.cpp`, `Sim/SimUnitNet.h`,
  `Sim/Hydro.h`; the names `CSimUnitNet`, `CSimHydroNet`, `CSimAirplaneNet`, `SimNetSetup`,
  `CSimNetVal`, `CSimNetPos`, `SAirWing`, `SHydroCoef`, `SHydroV3`, `SSimAutoList`,
  `SShipBase2`, `SShip3`, `SShipZ16`, `SShip2D4`, `SShip300`, `SShipRec`, `SimSerDouble` and every
  member and slot name (the class names `unit_Airplane`, `obj_Hydro`, `unit_Ship` and the
  property names are attested); the placeholder Serialize bodies of sShipCmdMsg,
  sAirplaneCmdMsg and sSubDepthMsg (made distinct from the real one-call bodies so that ICF does
  not fold them with them); `__forceinline` on `CSimUnitNet`'s ctor and `__declspec(noinline)`
  on sObjPosMsg's ctor, `CSimUnitBase::Message` (`// FITTED`), and on the STUBs
  unit_Ship::Message, unit_ShipClass() and obj_HydroClass(); the STUB bodies listed under
  "Seventh pass"; `SimUnit.h`'s `vf32(int, int) {}` and `float vf39()` bodies.

* Twelfth pass:
  * names: `SimRandom`, `SimAbs`, `SimDrag`, `SimSpawn`, `SimRadius`, `SimHitMgr`, `CSimHitMgr` (and its Trace/Explode),
    `CSimClock`, `CSimTerrain`, `SimAIKind`, `SimSerFloats`, `SimSerLink`, `SimSerPose`, `SimNetDue`,
    `cmdr_AIUnit::LeaveGroup`, `amun_Torpedo::Explode`, `SIMMSG_TORPEDOPOS`, `SIMMSG_TORPEDOEXPL`, the new member names
    of amun_Torpedo/LuTorpedo, sTorpedoPosMsg, sBombFireMsg, sTorpedoExplMsg and CSimTorpedoNet (property names attested);
  * `__forceinline` on `SimSpawn`; `__declspec(noinline)` (`// FITTED noinline`) on the three message ctors,
    `cmdr_AIUnit::LeaveGroup` and `SimSetVisible`;
  * LuTorpedo.cpp's local copy of `SimAngDist`; the statement order of STorpSteer's case 2/3 (keeps cl from merging it
    with case 1); the explicit `if (target)` around SimSetVisible in obj_Extensible::Update;
  * SimRefs.cpp's `SimRandom` caller; amun_Bomb's declaration in Amun.h instead of Bomb.cpp.
* Thirteenth pass:
  * names: `SimNetDue`, `SimSerPos`, `SimSerPose`, `SimSerLink`, `SimSerDouble`, `SimPutDouble`, the view
    `CSimIDFind` (IIDManager slot 21 with the ID as one dword), SimNet.cpp's local `SimSerFloats`;
  * `__stdcall` on `SimNetDue` (the original's `ret 4` is an LTCG custom convention);
  * the float view of sExtensiblePosMsg's `m_n40` in CSimExtensibleNet::Action;
  * the from-source link's devices (layouts/sh3sim_src.py): the placeholders and the unused-import table of
    `sim13_fill.obj`, the two empty 100/3077 objects, the three phantoms dropped and the two excluded from the
    pool, the fillers (code, `.rdata$zz`, `.bss$zz`, .reloc ballast) and the /ORDER file.

* Fourteenth pass:
  * names: `amun_Torpedo::Detonate`, `CSimSea`, `SimDampStep`, `SimXform`, `SimDot`, `SimSpawnXZ`, `SimDateBefore`,
    `SimNetPost`, `SimWriteInt`, `SimSerIntI`, `SimSerShipRec`, `SimDist2`, `SSimWaitMsg`, the views
    `SSimAirplaneView`/`SSimSubView`/`SSimSubDepth` and SimNet.cpp's copy of `CSimClock`, `SIMMSG_TORPEDOEXPL` in
    Torpedo.cpp, the new `SShipRec` member names;
  * `__forceinline` on `SimSpawnXZ` and `SimDampStep`, `__declspec(noinline)` on `SimNetPost`;
  * the placement of the weapon nets' members in their weapon TUs (Searchlight.cpp, Cannon.cpp, DCRack.cpp,
    BoldsLauncher.cpp) instead of SimNet.cpp, and of the two `??_G` annotations in Torpedo.cpp;
  * `CSimBoldsNet::OnNetMessage` passes 0 to `Fire` (the original pushes no argument: the slot's declaration is not
    recovered); the raw offsets of the shell (`+0xB8`, `+0xC0`) in CSimCannonNet::SendNetMessage, of the group
    record in CSimAIUnitNet::SerializeState and `m_pCtl + 0x3C` in CSimSearchlightNet::SerializeState.

* Fifteenth pass:
  * file and names: `Sim/SimSer.h` and its helpers, `wpn_Cannon::Shoot`, `CAIPoint::SetUnit`, `SimTorpedoOf`,
    `SimRunDoor`, `CSimSubVf`, the sContactMsg members, the vf28/vf34 parameters of wpn_SubTorpedoSys;
  * raw offsets: unit_Airplane +0x34C (wings), unit_Submarine 0x310-0x4BC, the shell fields in `Shoot`, the tube fields;
  * `__forceinline` on the SimSer.h helpers, `SimUnlink` (Funnel.cpp, AICmdr.h) and `~amun_Bold`; `__declspec(noinline)`
    on the five message ctors and `CAIPoint::SetUnit`;
  * the placement of `g_fSimNullRef` in Torpedo.cpp and of the weapon nets' members in their weapon TUs;
  * the source form of the Serialize bodies (which helper is inline, the loop forms) where the size differs.

* gap2 / vf40 pass: the name of the static `s_Back`, the parameter names of vf40 and the comment's reading of its purpose; the `?` decorated hints of the appended annotations are binding aids, not source.
* Sixteenth pass:
  * file `Sim/Sensor.h`;
  * names: the CAIPoint/cmdr_AIFight members `Detect`, `Activate`, `Engage`, `Assign`, `CopyFrom`, `MaxRate`,
    `Clear`, and the AIShip members `Unfollow`, `DropFollowers`, `CSimCountLink::Set`;
  * the views `SSimArmament`, `CSimAIGun`, `CSimShipView`, `CSimSmokeCtl`;
  * the tables `g_aAIFirePrio`, `g_aAILightPrio`, `g_aAIShipPrio`;
  * the helpers `SimMin`, `SimLightSweep`, `SimAsin`, `SimXformPt`, `SimPosIn`, `SimLinkDrop`, `SimRandExp`,
    `SimFastSqrt`, `SimAIState`, `SimAIEnemy`, `SIM_MAX`, `SimPlayer`, `SimGeomMin/Max`, `SimSerPosD`;
  * the unions added over int fields (CAIPoint, cmdr_AIFight, cmdr_AIShip +0x188, obj_Snorkel +0xD0,
    obj_Pendulum +0xAC);
  * `obj_Turret::vf26`'s signature;
  * `__declspec(noinline)` on `SimSerDouble`;
  * raw offsets: CGameSim +0x7F8, cmdr_AIHumanSub +0x198, obj_Hydro +0x188/+0x18C, unit_Ship +0x300/+0x308/+0x324/+0x34C,
    the leader record +0x14/+0xA4, the AI group +0xB5;
  * SimRefs.cpp's `Engage` caller.

* Seventeenth pass:
  * names: `CAIShipGroup` (and Clear/Merge/Update), the order classes `CAIShipOrder`/`CAIShipGo`/`CAIShipPos`/`CAIShipTurn`/
    `CAIShipWait`/`CAIShipZig`, the AIShip helpers `SimAIShip*`, `SimSub3`, `SimMad3`, `SimRandomI` (an inline SimRandom for
    constant bounds), `SimMadV`, `SimAIHostile`, `cmdr_AIUnit::NextWaypoint`, `SimCloneAt` (Funnel.cpp), the views `SSimNoise`,
    `CSimAIWpn`, `SSimProbe`/`CSimProbeCtl`/`CSimHeight`, `SShipRecView`, the second `CAIShipGo(int)` ctor;
  * `__forceinline` on `SimAIShipAdd`, `SimAIShipJoin`, `SimAIShipTurnAway`, `SimAIShipThrottle`, `SimCloneAt`;
    `__declspec(noinline)` on `CAIShipGroup::Clear` and `CAIShipGo()`;
  * the raw offsets of unit_Ship/unit_Submarine in the AIShip slots and the vf40s (`SUB_F`, `SHIP_F`), the constant
    7.7249904f (15 kn as stored), the declared empty dtor of cmdr_AIHumanSub, `CSimShipView::Stop(float, int)`;
  * the Bomb.cpp annotation of the net ??_G group (a placement device).

* Eighteenth pass:
  * the source forms chosen for size/structure (each one reproduces the original's code; the original's spelling is
    unknown): `Leader() != this` in cmdr_AIShip::LeaveFormation, the `SimCopy` in NewPoint, `tm` split in vf30, the
    `float d[3]`/`SimScale` in cmdr_AIFight::Message, the `memcpy` in CopyFrom, Detect's `y`/`w1h`/`w2h`/`inv`/`hwh`
    locals, `!(pr <= 0)`, `(pr < 1.0f ? pr : 1.0f)`, the `up` expression and the `continue` tests;
  * Detect's `#define hp` (the FITTED cmdr_AIHumanSub +0x198 view, a macro so it is re-derived from `u` at each use);
  * the `SIDNet &to` reference of the SendNetMessage sites (the `Post` null test) and KGun's `*(char *)&m->m_b38`;
  * `CopyFrom`'s `CAIPoint &` return (probably `operator=`), `SimLinkDrop`'s bool return (name still FITTED);
  * wpn_Hedgehog's declared empty dtor; the comment that keeps Hedgehog's class-ctor STUB four lines below the
    annotation list (a binding device).

* Nineteenth pass:
  * names: `SimAngDist2`, `SimFindNamed`, `SimClamp1`, Cannon.cpp's local `SimFastSqrt`, the views `CSimAnimView`
    (slot 7 `Play`), `CSimTurretPart` (slot 0 `SetAngle`, in Cannon.cpp and Turret.cpp), `CSimCannonUnit`, the macros
    `CAN_F` and `TREC_F`, the recovered slot signatures and parameter names of wpn_Cannon/obj_Turret, `m_f184`/`m_f1C8`/
    `m_v15C`;
  * `__declspec(noinline)` on `SimAngDist2` (`// FITTED noinline`); the class ctors keep theirs (now commented "out of
    line in the original");
  * the source forms chosen for structure: the `!(x < K)` / `!(x <= K)` compare forms, the ternary clamps, the local
    `d[3]`/`p[3]`/`v[3]` arrays of Cannon Update, the unit_ShipClass tree walk;
  * the Ship.cpp placement of the `??_GCListProp` annotation (binding device);
  * layouts/sh3sim_src.py's `reloc_ballast = 0` (a layout device, as the ballasts before it).

* Twentieth pass:
  * names: `wpn_SubTorpedoSys::TubeFlooded/LoadTube/Reload/Launch`, `SimTubeStore`, the error-code meanings, the slot
    parameter names, the views `TUBE_F`/`TUBE_B`/`BANK_F`/`TUBE_STERN` and `KGUN_R`, SubTorpedoSys.cpp's copy of `SimXform`,
    the local copies of `SimFindNamed` (KGun, Searchlight, DCRack), raw offsets (the unit's +0x2A0/+0x330/+0x334/+0x340/
    +0x344/+0x498/+0x4BC, the Bold's +0x130/+0x17C, the rack animation's +0x90/+0xC4 and key arrays +0x4C..+0x54);
  * `__declspec(noinline)` on `TubeFlooded` and on the STUB `obj_Turret::Init` (`// FITTED noinline`), and that STUB's
    distinct body;
  * the source forms chosen for structure: the separate `return 1` chains, vf27's single `return 11`, the
    `t->m_n20[4] == 0x3F800000` launch test (an integer compare of 1.0f), `double` scalars of BoldsLauncher Fire and
    DCRack Init (item 32);
  * KGun Update's written body kept under `#if 0` (a layout decision, see "Twentieth pass").

* Twenty-first pass:
  * names: `SimSet3`, `SimDupBlock` (KGun.cpp, SubTorpedoSys.cpp), `SimHedgeClone`, `SimFindCtlHere` (a non-recursive inline
    SimFindCtl in Hedgehog.cpp), `SimTdcIntercept`/`SimTdcSolve` and the TDC field meanings, `SAirWing::Attach/Act`,
    `SShip300::Init`, `ShipRpmRatio`, `SimDrag(v, c)`, `CSimValueSrc`/`CSimValueObj`, `SubFind`, the Drop/vf26 parameter names;
  * views and locals: DCRack Init's `v`/`w` vector pointers and the `KN`/`KT` key views, DCRack Update's `vel`, BoldsLauncher
    Fire's `ax[3]`, Hedgehog's `*(float *)(*(char **)(m_nAC + 0x28) + 0xA8)` and `h` view, Reload's `lt`/`n`/`a` locals;
  * `__declspec(noinline)` on `SimTdcSolve`, obj_Hydro::vf35, CSimUnit::GetLight, CSimUnitBase::Update; `__stdcall` on
    SimLightSweep, SimAIShipKeep/Station/Attack;
  * source forms chosen for structure: the nested-positive error ladders of the SubTorpedoSys slots, vf28's door loop of two,
    the index forms `m_Banks[side].f`, vf33's shared `float v[3]` (kept out), AIFight vf30/vf31's statement forms (see hA
    above), Cannon vf34's `(vy + g)`, SimRandom's single expression, Shell's `while`, Submarine's `j != 2` loop and clamps;
  * AIFight vf33's new body kept under `#if 0` (a layout decision, see "Twenty-first pass").

* Twenty-second pass:
  * names: `AIDot` (AIFight.cpp), `s_bSimTubeFree`, `SimDoorCtl`, `SimXform` (in place), `GEO_F`, SubTorpedoSys.cpp's copies
    of `SimFindNamed`/`SubFind`/`CSimValueSrc`/`CSimValueObj`; worker hB: SetEngines, Vent, DepthCtl,
    SSub41C::Blow/Pump/Flood/Vent, `CSimSubPart`, `CSimSea`, `REC_F`/`SUB_MODE`/`SUB_TB`/`SUBP_F`/`SUBP_P`/`SUB_GEO`,
    `SimClamp1`, Hydro's `HYD_*` views, `HydroFind`/`HydroSet3`/`HydroToWorld`; worker hA: `CSimTurretPart` slots 4/5,
    `TURRET_PART`/`OBJ_M`, `SimClampTo`, `SimBlockBegin/End` (+ the `I` twins), `SimPutIntV`/`SimReadByte`/`SimWriteByte`,
    `CSimShellView`, `SSimDCLauncher`/`SSimDCSlot`, `SIM_UNIT_LIST`, `SimSpawnAmmo`, the AIAirplane views
    (`SSimAirplaneView`, `SSimPlaneState`, `SSimPlaneWing`, `SSimWingPart`, `SSimPlaneRec`, `SSimRecOwner`, `CSimBombView`,
    `CSimShip41`);
  * views and locals: `*(float *)&m_nF0` (the last frame time), the raw sLight offsets +0xB4/+0xD8/+0xE4/+0xE8 in GetLight,
    `*(float *)&m_n124[4/5]` (the tube limits), `*(float *)&m_n134` (Hedgehog's reload timer), Hedgehog Update's `vel`,
    Detect's `double k`/`x`, the `q`/`p->m_fSpeed`/SimXform parentheses, GetLight's `n[3]`, Turret Init's `tm`;
  * `__declspec(noinline)` on SSub41C::Pump/Flood, TurnPitch, SimBlockBegin/End and the SimNetEx byte helpers; the SimRefs.cpp
    placeholder of `_SimMan::WaveHeight`;
  * Hedgehog Update's written body kept under `#if 0` (a layout decision, see "Twenty-second pass"; enabled in the
    twenty-third).

* Twenty-third pass:
  * source forms chosen for structure: Hedgehog vf26's index form `o[n]` with `n` and `*q++`; Turret Init's local `c` and
    `!c ? 0 :`; Hydro Init's local `z0` and the `f`-before-`q[0]` order; WaveHeight's split height; Update's pointer loops and
    `dt = 1.0f / dt`; Snorkel Init's ternary, if/else and local `lo`; Airplane Init's `do..while (++k < 2)` corner loop,
    `for (i = 0; i != 3; i++)`, local `rudder` and `tn`;
  * names: `SimRound`, `s_aWavesPrev`, `SimDark`, vf27's parameter names and reading, `ShipFind`, `ShipFindAll`, `CSimFxCtl`
    (slot 14 `Attach`), Ship.cpp's copies of `CSimValueSrc`/`CSimValueObj`/`CSimSea`/`SimFindCtlHere`, Airplane.cpp's copies
    of `SSimGeomBox`/`SimFindCtlHere`/`SimFastSqrt`;
  * raw offsets: CGameSim +0x2D0/+0x368 (the sea objects, +0x38 their vertices), +0x36C/+0x370/+0x374, +0x3D8, +0x7A8/+0x7AC/
    +0x7C0, +0xB4 (the effects object); `*(float *)&m_pCamera` (+0x58 holds dt; the Sim.h name looks wrong), sLight +0xB4/+0xD8;
  * `__declspec(noinline)` on SimRound and WaveHeight;
  * unit_Ship::Init's and CSimUnitBase::vf27's written bodies kept under `#if 0` (layout decisions, see "Twenty-third pass").

* Twenty-fourth pass:
  * `inline` (never inlined) on SimXformPt's prototype (Sim.cpp) and on SimApproach's definition (Ship.cpp): their callers
    get no register knowledge of them (codegen-recipes.md item 39); `__declspec(noinline)` on SimUpdateMatrices and
    `__forceinline` on SimRefresh (SimUnit.h), so that ToTarget/MoveTo inline the one and call the other, as the original;
  * source forms chosen for structure: SimPosIn's `if (p)` order and three-temporary loop body, SimXformPt's term order;
    Snorkel Init's per-branch `m_fC8` from the re-read `m_fC4` (the twenty-third pass's `lo` dropped); Extensible Init's
    ternary for ext_time (instead of SimMax) and if/else for max_height; NextWaypoint's `100.0 * (..)` order; SimRandomI's
    float sum; Submarine vf42's `(float)` on the battery ratio.

## Open items

* **The phantom DLL's library position.** Moving it after Utils needs a refit with
  `--dll DrawLib.dll@152`.
* **The MSVCR71 hint/name block.** The late `_CIpow`/`_CIasin` names come before the MSVCR71
  name string in ours and after it in the original.
* **Reconstruction.**
  * Written: Sim (first object), CostalDefense, SimMessages, SimNet (TU 30, partly), SimUnit
    (TU 38).
  * TU 30's rest (see "SimNet.cpp", Not written): the per-unit net classes, which unlock
    `CSimUnitBase::CreateNet` (a 0x128-byte class) and Airplane's net classes
    (0x10002d30-0x10002f90). `~_SimMan`'s stack `this` (and with it `??_G_SimMan`) is open.
  * `~sController`: done in the sixth pass. SH3Sim/build.json sets the opt-in
    `KERNEL_IMPLICIT_SCONTROLLER_DTOR` (Kernel.h client view without a declared dtor;
    header_guard: no regressions). CSimImpulse's `??_G` now ICF-folds with CSimLink's (0x10002170),
    as in the original. It also sets `MSGNET_INLINE_ISAVELOAD_DTOR`, which gives
    `??_GCSimNetCtl` (0x1001ee80) the original's structure. That `??_G` still DIFFs (register
    choice: the original keeps `this+0x40` in esi for `~CSimObjMsg`, the open esi convention) and
    is not annotated.
  * Seventh pass: Airplane, Hydro and Ship written (see there for their DIFFs and STUBs).
  * Eighth pass: Submarine, the seven weapons, Turret (in part) and SimLabel (in part) written.
  * Ninth pass: the six commanders written (skeletons: class inlines, ctors, small members; see "Ninth
    pass" for the STUBs and DIFFs).
  * Tenth pass: the ammunition TUs 21-28 written (skeletons; see "Tenth pass" for STUBs and DIFFs).
  * Eleventh pass: Extensible (with Snorkel/ConningTower/Pendulum), Funnel, Sensor, the rest of SimLabel,
    the shared helpers and SimNetEx (see "Eleventh pass").
  * Not written yet: 0x10007a00, the Random32 helpers 0x1000e8a0-0x1000e920, Turret's 0x100153c0.
  * Next: the larger STUBs (Torpedo/DepthCharge/Shell Init/Update/Hit, AIUnit Init/Update, the AIFight
    members).
  * SimUnit.cpp: the STUBs (Update, 0x3f7 bytes; GetLight; vf27; CreateNet) and the float-order
    DIFFs listed under "SimUnit.cpp".
  * Sim.cpp: `_SimMan::Update` (0x10001a10, STUB), WaveHeight (0x100018c0), the round helper
    0x10001f90, the point transforms 0x10002b60/0x10002c10 (float term order), and the DIFFs
    listed under "Reconstruction".
  * SimMessages: the remaining Serialize bodies and CreateObject store orders, and the stream
    helpers (stream in eax, value in ecx; the stack-slot dword, see above).
* **Twenty-fourth pass leftovers:** sObjPosMsg::Serialize (STUB) and SerializeState -0x34 (the stream helpers' conventions,
  see "Twenty-fourth pass", Not done); obj_Extensible::Init (the member CSE across SimPosIn); unit_Ship::Init (the
  propeller loop's registers, the aligned loop head); cmdr_AIShip::Update (`m_f180` through the x87); DCRack Init (SimMulM3);
  unit_Submarine::vf35 -0xf; .rdata sits exactly at the original size (`.rdata$zz` 0): a new double or string in any TU
  needs a matching cut (`re/experiments/sim24/rdextra.py` lists our constants the original lacks: AIShip vf38's five floats where the
  original has three doubles, AIFight vf33's `(double)0.0523599f` where the original multiplies by the float).
* **Twenty-second pass leftovers:** 10 STUBs (Ship Init/vf41/vf42, Airplane Init and 0x10003990, `_SimMan::Update`,
  CSimUnitBase::vf27 0x10030780, 0x10025890, 0x1002ecd0, Hedgehog Update (written, kept out until vf26 fits));
  `_SimMan::WaveHeight` 0x100018c0 unwritten; SubTorpedoSys Reload/Launch register swaps; Detect's frame/registers;
  the worker sizes (Sub vf35 -0x12, Hydro Init -0x10, SerializeState -0x34, vf37 -0x1c, Turret Init -4).
* **Twenty-first pass leftovers:** 25 STUBs (largest: obj_Turret::Init 0xaec, CSimManNet::SerializeState 0x78e, AIAirplane
  vf37 0x761, SimUnit GetLight 0x62a / Update 0x3f7, SubTorpedoSys Init 0x57b, Hedgehog Update 0x3fe, Submarine vf42/vf35 with
  six unannotated helpers 0x10009d70/0x1000a690/0x1000a770/0x1000a7d0/0x1000a830/0x1000a8d0, Hydro Init/vf35, Ship Init/vf41/
  vf42); AIFight Detect +0x21 (blocks vf33's new form); SubTorpedoSys Reload -14 (this/bank pointer ebp/ebx swap) and Launch
  -2 (t/o registers); BoldsLauncher Fire -8, DCRack Init -8 (the eax/edx reload around SimMulM3), Hedgehog vf26 +0x1b, KGun
  copy ctor -2 / Update +4, unit_Ship vf40 +3, SShip300::Init +0xd, AIShip vf32/vf38/SimAIShipAttack, Shell Update -2.
* **Twentieth pass leftovers:** 37 STUBs (largest: Submarine Init/vf42/vf35 with Ship's unwritten helpers
  0x10006f40/0x100070b0/0x10007a00, obj_Turret::Init 0xaf0, Hydro Init/vf35/Update, AIAirplane vf37, SimUnit Update/GetLight,
  CSimManNet::SerializeState, SubTorpedoSys copy ctor/Init/vf33 (+ solvers 0x10013050/0x10013180), Hedgehog Init/vf26/Update,
  DCRack Drop/Update, Searchlight Update, KGun Update (written, kept out)); not attempted in this pass: the AIShip/AIFight/
  Detect/unit_Ship vf39/vf40/amun_Shell::Update/Cannon vf34 size leftovers below; SubTorpedoSys Reload's unrolled loop;
  DepthCharge Update's drag block (see "Twentieth pass").
* **Nineteenth pass leftovers:** 55 STUBs (largest: Submarine Init/vf42/vf35, obj_Turret::Init, Hydro Init/vf35/Update,
  SubTorpedoSys vf26-vf33/Update, AIAirplane vf37, SimUnit Update/GetLight, CSimManNet::SerializeState, Ship Init/vf41/
  vf42/vf35 (with the unwritten helpers 0x10006f40, 0x100070b0, 0x10007a00), the weapons' Init/Fire/Update); unit_Ship::vf39
  (written, kept as STUB: ecx); Cannon vf34's `vy` order (cl forward-substitutes it), the class ctors' phi registers,
  Cannon Init's zero in ebx; everything under "Eighteenth pass leftovers"; the `.reloc` reservation excess of the
  from-source link (ours ~1,180 reserved slots more than the original over the real relocations).
* **Eighteenth pass leftovers** (`tools/sim18_gaps.py`): AIShip LeaveFormation -0x37 (`best` in edi with a stack home,
  `f` in ebp, Link cached in ebp in the tail), NewPoint +1 (esi pushed around the inlined `new` only), vf30 -10 (the
  closing-speed term computes both rotated components first), vf32 -0x58, vf36 +4, vf37 +0x24, vf38 -0x34, vf39 -0xd,
  SimAIShipAttack -0x4f, SimAIShipKeep -0x26, SimAIShipFollow -0x16, SimAIShipStation -0x16; cmdr_AIFight Detect +0x21
  (the two contact-rate tails are merged in the original; `1/dist` is stored twice; `s_pSimMan` re-read per use; the
  speed factors' dot products), vf30 -12, vf31 -0x18, vf33 -0x1c; unit_Ship::vf40 +3 (the original spills `fabs(w)` to
  a 4-byte local of an 8-aligned ebp frame and divides by it twice); amun_Shell::Update -14 (the acceleration vector is
  computed whole before the velocity update); CSimAIFightNet / CSimAirplaneNet / CSimSubNet SerializeState (the
  SimSerInt stack-slot re-read, see "Eighteenth pass"); the STUB bodies (most of the positional residue).
* **Seventeenth pass leftovers:** see "Eighteenth pass" (item 4 and Hedgehog's annotation done).
* **gap2 / vf40 leftovers:** the vf40 overrides of unit_Ship 0x100081a0, unit_Submarine 0x1000b450 and
  unit_Airplane 0x100040a0 (STUB, now with the recovered signature); the AIShip slots, the size gaps and the
  `Post` null test of the sixteenth pass are unchanged (not attempted in this pass).
* **Sixteenth pass leftovers:** see "Sixteenth pass", Not done.
* **Fifteenth pass leftovers:** see "Fifteenth pass", Not done; the Serialize functions' sizes (AIFight +0x187,
  Airplane -0x98).
* **Fourteenth pass leftovers:** see "Fourteenth pass", Not done; the copy ctor's zero register and Detonate's
  re-read of the hit manager.
* **From-source link.** Working (thirteenth pass, "From-source link"; no placeholder since the fifteenth). Next: recover the .text$yc initializers' size (+0x60), the 52 IAT slots
  (phantom placement for this link), the 38-vs-39 question. Note for it: the
  first object's tail (0x10001e40-0x100021ff: GetClassID, IsKindOf, the slot getters in reverse slot
  order) does not follow class order.
* **Left from the twelfth pass:** see "Twelfth pass" (Still STUB, Not written, the 38/39 question); the drag
  argument order of amun_DepthCharge::Update; the LTCG register knowledge (`this` in edx across calls) in
  obj_Extensible::Update and the bomb net's OnNetMessage scheduling.
* **Left from the eleventh pass:**
  * the object boundaries of Snorkel/ConningTower/Pendulum and of 28a (SimNetEx);
  * SimNetEx's Bomb, Torpedo and AI net members, and the double helpers;
  * the stream helpers' convention (not a placement effect);
  * the DIFFs and STUBs listed under "Eleventh pass";
  * Ship's helper 0x10007a00;
  * the torpedo net's message (ctor 0x100260d0, laid out like sObjPosMsg). CSimTorpedoNet is laid out like
    CSimUnitNet; its Refresh (0x10023cf0) zeroes the two vectors.
