# In-game station pages (sh3.exe)

The 2D pages of the stations the player uses at sea: torpedo room, ammunition store, TDC, guns,
periscopes, binoculars, maps, recognition manual, exterior and interior views.

Source: `src/silenthunter_root/silenthunter3/src/SH3/Pages/`. Most of the logic these pages drive
lives elsewhere: the TDC (`Mission/MisTDC.cpp`, class `CTDC`) and the weapon / targeting object
`g_pSubWeapon` (`Mission/MisTargeting.cpp`, `MisContacts.cpp`; see
[contacts-targeting.md](contacts-targeting.md)), the dials (`Menu/Gui/Dials.cpp`), the maps
(`Menu/NavMap.cpp`, `Menu/MapTools.cpp`), the periscope base page (`Menu/PeriscopePage.cpp`; see
[menu.md](menu.md)) and the HUD layout page (`PageLayout.cpp`, id `0x3f000000`; see
[game-loop.md](game-loop.md)).
Names are reconstructed; uncertain points are marked *(uncertain)*.

Common conventions:

* Commands are posted with `SendCommand(id, ...)`; ids are the `CMD_*` enum of
  `sh3commands/Commands.h` (the numbers below are quoted with their names).
* Most stations send message `0xaaaa1001 (mask, 0xff)` to the layout page when shown; the mask
  selects which HUD parts are visible (`0xff` all; `0xef` the maps; `0x2f` the 3D views).
* Menu messages: `0xaaaa0003` button pressed, `0xaaaa0004` released, `0xaaaa0002` focus,
  `0xaaaa0005` check box, `0xaaaa0022` key (0x46 / 0x47 zoom in / out, 0x49 mouse wheel with a
  float delta).

## Torpedo room (`PageTorpedo.cpp`, page `0x40000000`)

The room layout comes from `g_subAmmoCfg` (`[SUBMARINE_AMMO%d]` of `data/cfg/basic.cfg`, see
[uboat-upgrades-equipment.md](uboat-upgrades-equipment.md)): fore / aft tubes, fore internal
reloads (+ "extra" fore positions, drawn in another tint), aft internal reloads, fore / aft
external containers. The page has 39 slots (`m_28`, the configured torpedo type per slot:
0..3 aft external, 4..11 fore external, 12..28 fore room, 29..34 fore tubes, 35..36 aft tubes,
37..38 aft room) and three control groups: `m_2c4` (external containers), `m_2f4` (fore room
0..16, fore tubes 17..22), `m_350` (aft tubes 0..1, aft room 2..3). Torpedo types are 0..10;
picture frames 11 / 12 are placeholders (12 for types >= 3), 13 is empty.

* **In port** (embedded in the U-boat page) a drag and drop only swaps the configured types.
  `UpdateRoom` rebuilds the configuration when the boat or year changes (year index =
  `g_startYear - 1939`), `InitRoom` copies it into the simulation's torpedo room
  (`CTorpRoom`, sub-object `0x372026e5` of the player boat) and into the career; a type
  >= 11 aborts with an error box. In game mode 2 with academy course 0..2 all slots start
  empty.
* **At sea** a drop is a command to the room: external container -> internal room
  (`LoadFromRack`), stored torpedo -> empty tube (`LoadTube`), tube -> room (`UnloadTube`,
  only when nothing is moving), aft room -> empty aft tube. The auto-reload check box
  `0x40000007` calls `SetAutoReload`. `Action` shows each running transfer: bar fill
  `1 - t` (t = remaining fraction) and the time left
  `seconds = t * duration / factor[compartment]`, printed `mm:ss`, where duration is the room
  group's tube or container time and factor the career's `m_30[compartment]` for the
  compartment of the slot (5 / 8) *(uncertain: probably the crew efficiency there)*; with a
  factor of 0 a message naming the compartment is shown instead.
* Tube lamps (`m_8d0`, 6 fore + 2 aft): visible for the career's tube count; frame 2 ready,
  1 busy (`CTDC::IsTubeReady` / `IsTubeBusy`).
* The page is a MessageNet object (`CTorpedoNet`, type `0xf0f8`): `Serialize` sends the 39
  slot types, the counts and the auto-reload flag (ints big-endian) for multiplayer.

## Ammunition store (`PageShell.cpp`, page `0x01000000`)

Opened at sea from the torpedo page (and back with button `0x01000003`). At patrol start
`InitGuns` fills every gun of the deck-gun room (sub-object `0x2e7a6593`) from the gun's
`[AMMO_TYPE<id>]` allowance, but only when the career has that gun on that mount:

* mount 0 (M01, deck gun), gun ids 0 / 1: AP, HE, SS;
* mounts 1 / 2 (A01 / A02), gun ids 6..10: AP only (gun 10: half the allowance on the boat of
  `g_subAmmoCfg` entry 8);
* mounts 3..5 (S01..S03), gun ids 2..5: AP and AA.

The mount of a gun object is the value of the shell controller (class `0x7aa4bbee`) in its
model; the gun id comes from matching the model's name in the career's mount table.
`Action` totals the shells per gun id and kind and shows one icon per box:
`icons = ceil(shells / MaxAmmoPerSlot)` with the box size from
`[SUBMARINE_AMMOLIMITS1..4] MaxAmmoPerSlot` (gun 0: [0], gun 1: [1], guns 2..4: [2],
guns 5..10: [3]), up to the boat's `ShellSlots` icons. Clicking an icon shows its kind,
gun group and count.

## TDC panel (`PageTDC.cpp`, page `0x3b000000`)

Tube lamps (2 ready, 1 reloadable or busy, 0 nothing), tube selection buttons (only with
manual speed off), the fire button `0x3b130001` (command 203 `CMD_Fire_torpedo`), the TDC lock
(`SetLock(2)`), the auto / manual speed indicator, and per tube a check box for torpedoes of
class `0xb383d103` (`CTDC::IsWireGuided`; the class whose depth and spread the TDC sets) that
switches the dials to the second dial group. Eight salvo presets come from section `[Salvo]`,
keys `1`..`8` (lists of tube numbers), of the player boat's platform file `<name>.cfg`; each
becomes a tube bit mask (`SetTubeData`) and a caption.

## Gun stations (`PageDeckgun.cpp` 0x38000000, `Page37mmGun.cpp` 0x39000000, `Page20mmGun.cpp` 0x3a000000)

All three show the gun sight overlay `CGunSight` (ammunition buttons from page id + 1;
pressing button i loads ammunition i) and post command 195 `CMD_Deactivate_gun` when closed.
The deck gun page also follows the camera zoom: from zoom 2 up the view switches to the gun
model's sight part (tag `0x11`, back to tag 7 below), shows the zoomed reticle and draws a
range scale next to it: ticks every 100 m, labels every 500 m, 20 steps, fading towards the
ends, centred on the target range (from a sweep of the gun model with message `0x790e9087`).

## Periscopes and UZO (`PageAttackPeriscope.cpp` 0x26000000, `PageObsPeriscope.cpp` 0x2b000000, `PageUZO.cpp` 0x28000000)

All behaviour is in `CPeriscopePage` (Menu library). The attack periscope uses mode 0 and its
up / down handle sends 107 `CMD_Stop_periscope` (released), 104 `CMD_Rise_whole_periscope`
(upper half), 106 `CMD_Lower_whole_periscope` (lower half); the observation periscope mode 1
with 112 / 109 / 111 (`*_obs_periscope`). The UZO has no handle; its overlay alpha is
`clamp(1 - wetness, 0, 1) * design alpha`, the wetness read from the UZO object's data
(`+0xdac`). `IsPeriscopeRaised` (`PeriscopeState.cpp`) = the value at `+0x94` of the object at
game sim `+0x80c` is >= 0.

## Binoculars (`PageBinocular.cpp`, page `0x27000000`)

Markers over the deck-gun and AA-gun targets, the centre cross (another colour while a contact
is highlighted) and a bearing dial (camera bearing, radians, as a fraction of a turn).
Zooming out returns to the bridge view (command 17 `CMD_Conning_deck_camera`).

## Maps (`PageNavigationMap.cpp` 0x31000000, `PageAttackMap.cpp` 0x32000000)

Both host a `CMapView` (0x23 navigation, 0x25 attack). Navigation map: zoom, six drawing tool
buttons and "clear all" (`CMapTools`), an overlay drawn while the periscope is not raised, and
tip controls that send their command after the cursor rests 0.8 s. Attack map: opens the TDC
page beside it, shows the ruler distance (`GetRange`, with the length unit string) and the
torpedo type in each bow / stern tube, and a marker following the cursor turned to the own
boat's heading (degrees converted to radians).

## Recognition manual (`PageRecognitionManual.cpp`, page `0x25000000`)

Browses the unit classes per nation (all sides but "Environmental") and a merchants page
(unit types 100..104; warships are types 0..13 of a side's first list). A class shows its
title, the silhouette `<file>_sil.tga` (two frames), the values `Length`, `Width`, `Draft`,
`Mast`, `Displacement`, `MaxSpeed` of `[Unit]` in `<file>.cfg`, and a length scale of 50 m
segments (`length / 50 + 1` of them). Side covers: `data/menu/gui/RecManual/Cov<side>.tga`.
With the TDC locked on a contact the check box `0x25040006` identifies the contact as the
class shown (`CContactsManager::SetDisplayInfo`; pressing again clears it), and the
compartment areas of `[2DCompartments]` (`UnitPos`, `Name<i>`, `Area<i>`, up to 14) become
buttons that aim at that part of the target: `SelectPart(part, dx, dy)` with the offset from
the silhouette scaled to metres by `length / silhouette width`.

## Exterior and interior views (`PageExterior.cpp` 0x34000000, `PageInterior.cpp` 0x33000000)

Mouse handling over the 3D view through the unit picker: a left click picks the unit (or
crew member) under the cursor as the camera target, a right click sends command 8
`CMD_Go_back_to_prev_cam` with the command id of the selected entry, dragging shows the system
cursor. On the exterior view zooming in while the camera is in mode 5 switches to the
binoculars (command 21). The interior renders the map views into 1024 x 1024 render-target
textures that replace the screen textures of the interior model's "Focusable3DObj" objects
(chosen by the view's command name), so the chart tables show the live maps; after the camera
commands 15 / 41 (`CMD_Conning_tower_camera`, `CMD_Weapons_officer_view`) the attack map, after
40 (`CMD_Navigator_view`) the navigation map. It also shows the manned gun's elevation
(degrees, `%03.0f`) and target class, with buttons to report the target and cycle the class.
