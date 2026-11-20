# In-game menu screens (Menu library, sh3.exe)

The game-specific screen parts of sh3.exe: maps and map tools, the naval grid, periscope and gun
sight tools, gauges, the command bar, radio reports and loading screens.

Image: **sh3.exe** (0x490810-0x4b26af). Source: `src/silenthunter_root/silenthunter3/src/Menu/` (TU map and
reconstruction history: `Menu/TU_MAP.md`). This library builds the game-specific screens on top of the menu
framework in `menubase/` (controls, pages, input; [menubase.md](menubase.md)). The game pages themselves
(`SH3/Pages/`, [menu-pages.md](menu-pages.md), [stations.md](stations.md)) use it.

Everything below is read from the reconstructed code. Points marked *(inferred)* are interpretations of
unnamed fields or behaviour.

## Units and coordinates

- Map coordinates are metres: x east, z north. The engine's world units are 10 m (map code multiplies
  world positions by 10).
- Degrees on the map use **120 000 m per degree** (constant `8.333333e-06 = 1/120000`). The map centre is
  clamped to +-180 / +-90 degrees, and `CEarthCoords::NormalizeCoords` wraps x with a period of 43 200 000
  and z with a period of 21 600 000.
- Menu screen layout is 1024 x 768. Colours are `0xRRGGBBAA`.

## Navigation map and attack map (`NavMap.cpp`, `MapQuad.cpp`, `TerrainPal.cpp`)

`CreateMapViews("data/menu/cfg/Maps.cfg", terrain)` (called by the game page) does three things:

- It creates the 1024 x 1024 terrain texture "Terrain" (`CTerrainPal`). The texture is filled from the
  terrain height samples through the 256-colour palette `Data/Terrain/Pal/Terrain.act`.
- It loads the map materials from `[MAPS]`: `Mat0..Mat8 = "0xW,0xH,file.tga"` (0 background, 1/2 line
  textures, 3 scale bar, 4 torpedo sprite, 5 selection, 6 contact marker, 8 location icon) and
  `MatSymb<r><c>` (unit symbol for category r and size class c).
- It creates one view per `Map<i>` section (`MapsNb` of them). The view type comes from `MapID`:
  `CMD_Navigation_map` (0x23) gives `CNavMapView`, `CMD_Attack_map` (0x25) gives `CAttackMapView`.

Keys of a `Map<i>` section (`CMapView::LoadConfig`):

| Key | Meaning |
|---|---|
| Position, Resolution | screen rect of the view |
| MajorSqrs, MinorSqrs | grid squares (the fine grid draws every MinorSqrs-th line darker) |
| PixPerUnit | grid cell size in pixels |
| ZoomLevels | comma list, metres per pixel for each zoom level |
| InitialZoom, SymbolZoom, GroupsZoom, CityZoom, KriegZoom, HarborZoom | thresholds in m/pixel; each is converted to the first level at least that coarse |

How the thresholds are used:

- From SymbolZoom on, contacts are drawn as symbols instead of their top-view shape.
- Below CityZoom, the mission's location labels (unit class 0x197, shown only inside their date range)
  are drawn.
- Below HarborZoom, the terrain's location bitmaps (`data/Terrain/Locations/<file>.tga`, rotated) are
  drawn.
- From KriegZoom on, the naval grid shows its sub-square labels.

Drawing order:

1. Background, terrain and location layers (DrawLib layers).
2. Navigation map, up to zoom level 4: the fine metric grid, the map tools, the units and the scale
   strips. Coarser: the naval grid (`MapGrid.cpp`), the tools, the units and the degree frame (equator,
   Greenwich line, degree labels).
3. The ruler (5 cells, labelled in m or km).
4. The mask layer (the frame around the map).

The attack map draws the contacts, the predicted torpedo tracks and the running torpedoes instead.

Contacts come from Mission's contact list:

- A contact is drawn as a marker, a bearing line from the own boat, a symbol, or the unit's top-view shape
  rotated to its heading.
- Colour by side: 0 green, 1 red, 2 blue, others grey. Alpha fades with `(now - report time) / lifetime`.
- Clicking a contact shows five label lines (class, course, speed class, report time and a flag-derived
  name) and, on the navigation map, the arcs of its active sensors.
- The realism switch NoMapUpdate (GameplaySettings +0x20) hides contacts. The navigation map still shows
  flag-0x40 contacts.
- Report times are shown as `HH:M0`: only the tens of minutes are written (sh3.exe behaviour).

Input:

- Dragging with mouse button 1 pans the map. `SetZoom` zooms around the cursor.
- `CMD_To_left/right/up/down` scroll at `5 * command id` pixels per second. That is literally how the
  original computes the speed.
- On the navigation map, the clicks go to the active map tool (key indices are Windows VK codes):
  - Delete removes the grabbed point.
  - Shift+Delete removes all points of the tool (with Ctrl: of all tools).
  - Ctrl while placing a point keeps the course behind it.
  - `CMD_Plot_course` selects the waypoint tool.

### Torpedo track on the attack map (`CAttackMapView::DrawAttackView`)

The track is drawn from the tube of the TDC solution:

1. A turn with a 95 m radius onto the gyro (fire) angle.
2. A straight run. For a pattern-running torpedo, its run length is used, minus the arc (95 m per radian
   turned). Otherwise the length is `run time * torpedo speed (kn) * 0.515 - 7` m.

Pattern torpedoes (class 0xb383d103) add the turn onto the pattern course and five legs zig-zagging by
the turn angle, leg spacing apart. A spread salvo shows `n` lines fanned over the spread angle. The run
time to the target is printed as `mm:ss` at the end of a straight track.

## Map tools (`MapTools.cpp`, `MapTools.h`)

`CMapTools` owns the tools in fixed slots:

| Slot | Tool |
|---|---|
| 0 | Mark: labelled crosses, "Mark n" from string 0x8ce |
| 1 | Ruler: point pairs; km labels every grid step and the total |
| 2 | Range: a circle through the end point, radius in km |
| 3 | Angle: point triples; the angle at the middle point in degrees |
| 4 | Waypoint: the player's course |
| 5, 6 | empty; index 6 is also used as "act on all tools" *(inferred: an eraser mode)* |

`SetTool` modes: 0 none, 1 toggle a tool, 2 next tool, 3 previous tool.

The waypoint tool edits the player unit's waypoint list directly:

- The first point is the boat's live position.
- Passed waypoints are dropped from the map.
- Leaving the tool with the boat's own position grabbed sends `CMD_Return_to_course`.
- At each leg it shows the distance so far and the time to reach it at the current speed
  (`speed * 30.9`, knots to m/min *(inferred)*).

Search patterns come from `data/menu//Patterns/Patterns.cfg`: `[Patterns] PatternsNb`, then
`[Pattern<n>]` with `Name`, `Command` (`CMD_Search_pattern_1..3`) and `File` (a mission-style file whose
"Unit 1" waypoints, taken relative to the first one, form the pattern). A pattern is appended at the end
of the course and mirrored to continue the last leg's direction. From the map command, it is mirrored by
the heading's quadrant instead.

Saving a game writes all tool points to `<save path>/<save name>.map`, an ini file with one section per
tool: `PointsNb`, `Pt<i> = "x,z,y[,label]"`. A `CMapTools` message (object type 0x342) goes into the
save, so loading replays it and reloads the file. Distances use the engine's fast square-root
approximation.

`SSaveDate` (same TU) is the date record next to a career save: five raw ints (year, month, day, hour,
minute).

## Naval grid (`MapGrid.cpp`)

This is the Kriegsmarine grid ("AN 1234").

- Large squares have two letters (table `g_gridNames`, 14 per row, letter I skipped). They are split
  3 x 3 into numbered sub-squares (tables `g_sub0..8`).
- The rows lie in bands with their own height (`g_gridRowStep`, 0.9 - 2.25 degrees) between -38.1 and
  67.
- The grid is not computed: irregular coastal regions are hard-coded in dozens of `DrawRow*`,
  `DrawPart_*` and `AppendSub_*` functions with their own constant tables, as in the original.
- `GetName(x, y)` returns the square name at a position, or "NO GRID".
- All output goes through function pointers, so the same code draws on screen or into an 8-bit bitmap
  file (horizontal and vertical lines only).
- In `CMapGrid::Draw`, the tests `flags & 1 | 6` and `flags & 0x10 | 0x60` are always true (operator
  precedence; sh3.exe behaviour), so the lines and names are always drawn.

## Periscope and UZO pages (`PeriscopePage.cpp`, `PeriscopeView.cpp`)

`CPeriscopePage` is the base of the periscope / UZO pages. Its buttons, relative to the page id:

- Stopwatch.
- Recognition manual.
- Edit the observed range / AoB / speed (manual targeting only).
- `CMD_Fire_torpedo`, and `CMD_Lock_target` / `CMD_Unlock_target`.
- Confirm / cancel an edit. Cancel with nothing edited takes the bearing of the view.
- Tube selection (`CMD_Set_salvo_mode`, `CMD_Select_torpedo_tube`).
- Follow the torpedo fired from a tube.

The manual targeting tools in `CPeriscopeView` (the method names in the source predate this
understanding):

- **Stadimeter**: drag a line up from the horizon. Its angle is `atan(y)` in degrees, and
  range = mast height (contact class field +0x20) / tan(angle), at most 9000 m.
- **Speed**: hold the second handle while the stopwatch runs and the bearing changes by b. After at
  least 5 s, with range r and AoB known: e = r sin(180 deg - AoB) / sin(180 deg - AoB - b), the distance
  moved is sqrt(e^2 + r^2 - 2 e r cos b), and speed = distance / time * 1.94175 (m/s to knots) minus the
  own boat's speed component along the target bearing.
- Results go to the TDC's edit value and are applied on confirm.
- Data texts show "-" for unset TDC values (bit pattern 0xd01502f9).
- With automatic targeting, a marker shows the target, coloured by the gyro angle: below 5 degrees green,
  45 yellow, 135 orange, else red.

`CPeriscopeKeys` draws a side gauge with a quadratic scale. The scale is fitted from three
`(value,pixel)` points written in the gauge item's name. The gauge has a sea-bottom mark, a height mark
and a bar. *(Inferred: the scope's height gauge.)*

## Gun sight (`GunSight.cpp`, `GunSightNames.cpp`)

`CGunSight` is the ammunition selector of the gun pages. Ammo buttons have three states (none left /
available / selected). The reload bar is filled as `1 - timer / total` while a countdown runs, otherwise
by a ready / magazine count ratio *(inferred)*. Shell names: `AP_shell`, `HE_shell`, `AA_shell`,
`SS_shell`.

## Gauges ("gui dials", `Gui/Dials.cpp`, `Gui/Dials.h`)

`data/menu/cfg/Dials.cfg` defines one `[Dial<i>]` per gauge (`[DIALS] DialsNb` of them). The keys are:

| Key | Meaning |
|---|---|
| Type | value slot 0..63 |
| Name | name of the gauge |
| Cmd | command names joined by ',' (sent when dragged) |
| DialVal | needle range (degrees when Circular, else pixels) |
| RealVal | value range |
| Circular, CmdOnDrag, RelativeDrag, Dynamic | flags |
| Logarithmic | k of a logarithmic scale, `log(1+kx)/log(1+k)` |
| Dial, CrtVal, NewVal | menu item ids (hex): hit area, needle, drag needle |
| SndList, SndStep | click sounds, value change per click |

`CGuiDials::Action` fills the 64 value slots every frame. The source comments list them. Examples: 0
depth, 1 speed, 2/3 shaft rpm (rad/s * 9.549), 8/9 clock, 12 heading, 13/14 stopwatch, 16-33 TDC and
torpedo settings, 45/46 gun range, 47 gun elevation (follows at up to 90 deg/s), 48-53 tube doors,
57-61 turret ammo and bearing digits. Twelve extra ints hold lamp states (tube ready / loading / empty,
TDC lock ...). The stopwatch button cycles: running -> stop -> reset -> start. A quirk reproduced from
sh3.exe: the wire-guided lamp tests tube -1, because the tube selection loop never fires.

## Command bar and its buttons (`Menu.cpp`)

The `Commands` section of the menu cfg binds game commands to menu buttons:

- `CommandsNb`, and per `Cmd<i>`: `Name`, `MnID` (hex item id), `Page` ("0xPAGE,param") and `GoBack`
  (the command that returns from this one).
- `CMenu::Update` recolours the buttons each frame from the game state. Colour index 0 = unavailable
  (also not clickable), 1 = available, 3 = active.
- Covered buttons include emergency surface, decoys, snorkel, silent running, the deck and flak gun crew
  orders (each only while allowed by the career and with no contact in range), the man-the-guns buttons,
  the weapons officer's identify / solution, the radio report buttons, and the radar and hydrophone modes.

## Radio and log reports (`RadioReports.cpp`)

`CRadioReports` writes the patrol log, radio log and crew message texts from localised strings:

- Patrol start and end summaries (crew losses by grade, ships and land units sunk, tonnage).
- Kills.
- The weather report: wind, sea and cloud classes, temperature and wind direction from the "Sky"
  object's weather controller.
- Crew contact call-outs: new contacts by sight or sound, range words for < 1000, < 3000 and beyond.

Patrol and contact reports to command:

- Patrol reports are allowed at most every 2 game hours, contact reports every 12 game hours.
- Both raise the enemy's air strike odds.
- The contact report lists the enemy warships seen in the last 300 s.
- Answers: a contact report is acknowledged at random after 10 minutes (`RandomInt(100) <= 2` per
  update), and surely after 6 hours. A patrol report is answered (out of torpedoes / no tonnage /
  success) at `RandomInt(100) <= 5` after 10 minutes, and surely after 1 hour.

Radio reception needs crew slot 3 manned, equipment gauges 2 and 5 below 60% damage, and a depth no
deeper than 20 m.

Quirk: the stern-aspect test arc is `180 - limit/2 .. limit/2`, which wraps through 0 (sh3.exe
behaviour).

## Loading screens (`PageLoading.cpp`)

The intro loading bar (`CPageLoadMenu`, `intro.tga`, a 410 px bar) and the mission loading page
(`CLoadingPage`) count the bytes read through the FileManager file callback (message 0x194e). The
expected total comes from `<user>/data/cfg/progress.cfg`: `[Intro] DataSize`, or `[<mission file>]
DataSize`, with a default of 100 000 000. The actual total is written back after loading. The pages swap
buffers themselves, because loading runs inside one frame.

The mission page shows the briefing text, chosen by game mode:

| Game mode | Briefing source |
|---|---|
| 3 | museum |
| 0, 4, 6 | last mission file |
| 1, 7 | career patrol description |
| 2 | custom mission |

`media.cfg` next to the mission file, section `[Loading]`, sets the rest of the page:

- `Map`: background tga in `data/menu/Loading/`.
- `Path`: control points, joined by Bezier curves and drawn dot by dot as the load progresses.
- `EndZone`: the target marker.
- `Color`: the dot colour.

## Smaller parts

- **`SoundSM.cpp`** registers these StateMachine.dll actions:
  - `HasExtMsg`, `PlayExtMsg`: the crew message queue per station category (tags u_CH, lu_N, u_WP,
    u_RA, u_SN, _UZO in the unit name).
  - `PlayMsg`, `PlayNumber`: play a file / speak a variable's value.
  - `UboatState`: the music state conditions. Examples: Stalker, InHarbor (nearest friendly base within
    150 / 400), Contact, Hunter, Prey, Silent_*, ReadyForShake (deeper than 15 m and so on), driven by
    career field +0x1fea58.
  - Sound file names get a variant letter K/S/P from the player's boat type.
- **`SaveMsgs.cpp`**: three messages stored with a save: the game date and time, the 17 realism switches,
  and the AI officers' standing orders (deck gun, flak, radar and hydrophone modes).
- **`MenuCtlFactory.cpp`**: `CreateMenu*` helpers for buttons, texts, tabs, list boxes and edit boxes with
  the game's standard bitmaps (`DATA/Menu/Data/...`), fonts and colours. The per-state text colours go into
  the control member `m_sounds[4]` (misnamed in menucontrols.h, see
  [menubase.md](menubase.md#controls)).
- **`UnitPicker.cpp`**: clickable objects in the 3D interior / exterior views. Hovering changes the cursor
  and shows a name tooltip from 1 s to 2 s after hovering starts. A click posts the object's command.
  Dragging sends message 0xf763dfb7 to the object tree, and an answering part supplies a command sent
  with flag 0x40000. It also keeps the list of up to 6 crew units with pending orders.
- **`ListModelCtl.cpp`**: a list box bound to a model (refilled when the model's version changes), and the
  multiplayer chat (`CNetChat`, message 0x1a55): lines with a display time in a 64 KB buffer, shown as
  "(player): text".
