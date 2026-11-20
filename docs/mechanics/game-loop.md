# Game loop, CGame and the menu page system (sh3.exe)

How sh3.exe starts, runs its frame loop and organises everything on screen as a tree of menu
pages. Class and variable names are reconstructions; points marked "(uncertain)" are
interpretations, not established facts.

Source: `src/silenthunter_root/silenthunter3/src/SH3/` (Main.cpp, Game.cpp, input.cpp, Timer.cpp,
Window.cpp, Pages/PageGame.cpp, Pages/PageLayout.cpp, Pages/PageMessage.cpp) and the menu library
in `src/silenthunter_root/silenthunter3/src/menubase/` ([menubase.md](menubase.md)).

## Start-up (Main.cpp, `WinMain`)

1. A named mutex `SilentHunter3` keeps the game single-instance (a second start brings the
   existing window to the front and exits).
2. The screen saver is switched off for the session; the working directory becomes the
   executable's directory (`CExeDir`, a static object).
3. `CActLoader` loads every `*.act` file of the game directory and of its parent directory with
   `LoadLibrary`. The `.act` files are ordinary DLLs (camera behaviours, sound, multiplayer,
   menu editor, movie textures, ...). They register their runtime classes when loaded and are
   never unloaded.
4. The engine's random generator is seeded from the performance counter.
5. Command line `/<width>` (320, 640, 768, 800) picks a resolution and starts a sequence
   capture (see below); any other value gives 1024 x 768.
6. `main.cfg` lives in the per-user directory (`<user path>\data\cfg\main.cfg`); the game's own
   `data\cfg\main.cfg` is copied there only if the user's copy does not exist yet. The
   gameplay (realism) settings of Utils.dll are initialised.
7. The window is created (`CWindow`; `[VIDEO] FullScreen` switches the display mode), the intro
   movies `data\Movies\Intro\Logo.wmv` and `Intro.wmv` play (Intro.dll), then the 3D engine
   starts in that window (`Init3DEngine`, 32 bpp). `[VIDEO] Synchronized` enables vertical sync.
   Winsock 2 is started.
8. One frame is pumped, then the game object `CGame` is created; it builds everything else.

Shutdown: when the loop ends, the multiplayer session is shut down, Winsock stopped, the screen
saver setting restored and the plugins' loader deleted. `WM_CLOSE` deletes `CGame` (unless the
message box is up: then the box is dismissed instead), closes the engine and the window.

## The frame loop (`DoFrame`, `CGame::Update`)

`WinMain` calls `DoFrame()` until it returns false (`WM_QUIT`). Each frame:

- the x87 precision is set to 64 bits; the previous key state is saved;
- all pending window messages are dispatched (keyboard, mouse, wheel go into `CGameInput`);
- while the window is inactive the loop sleeps 15 ms;
- frame time `dt` (seconds) is measured with `g_Timer` channel 0; it is clamped:
  `dt <= 0` gives 1/60 s, more than 1/6 s is cut to 1/6 s; during a sequence capture `dt` is
  fixed at 0.01 s;
- `CGameInput::Update(dt)` (only with focus) and `CGame::Update(dt, true)` run;
- with Ctrl+F8 a frame-rate counter is drawn.

After `DoFrame`, `WinMain` checks `CGame::TakeRestartRequest()`; otherwise `CGame::Idle()`
presents the frame (`BufferSwap`), and a result of 2 calls `RequestQuit()`.

`CGame::Update(dt, render)`: the sound system's `Action(dt)`, then `CGame::Action(dt)` (menus,
see below), the multiplayer master in 32 sub-steps of `dt * time compression / 32`, the default
messenger of MessageNet, every material's `Action(dt)` (animated textures), and if `render`,
texture evaluation and the menus' drawing (`RenderMenus`), then the Escape handling.

While the window has no focus a Win32 timer (16 ms, `GameTimerProc`) keeps calling
`CGame::Update(dt, false)` - the simulation goes on without rendering. `CGame::Activate`
starts / stops that timer on `WM_ACTIVATEAPP`.

Timer channels (`g_Timer`, a QueryPerformanceCounter stopwatch with 32 channels): channel 0 the
frame, bit 2 the update, bit 4 the rendering.

Hot keys handled by the window procedure: Ctrl+F1 toggles an unused "cheat" flag, Ctrl+F8 the
frame-rate display, Ctrl+F11 saves a screenshot `SH3Img@d-m-y_h.m.s_ms.bmp` (24-bit BMP), Alt+F4
closes. Shift+F11 (in the loop) starts / stops a sequence capture: every 4th frame is written
to `Sh3_Seq###_######.bmp`.

## Input (`CGameInput`, input.cpp)

The game's implementation of the engine's `sInput` (`sInput::Input`). `keys[256]` holds one
float per virtual key (1.0 down). Extra slots: 5 = mouse wheel (+1 / -1 for one frame), 6 =
left double click, 0xb0 / 0xb1 = mouse movement while the mouse is captured. Mouse capture
(mouse-look) hides the cursor and re-centres it every frame; the delta is
`pixels from centre * sensitivity / (600 * dt)`. The mouse position is in viewport pixels with
y measured from the bottom. A drag starts after more than 2 pixels with the left button down.
Typed characters (`WM_CHAR`) go into a 16-entry ring buffer read by the edit boxes.

## CGame (Game.cpp, Game.h)

`CGame` is a `MenuItem` (class ID 0x404, "Menu") and the root of the whole menu tree. Its
constructor:

- with `[DEVELOPING] MenuEditor=Yes` in main.cfg and the `MenuEdit` plugin present, asks whether
  to start the menu editor overlay;
- loads the menu fonts (a built-in list of `DATA/Menu/Fonts/*.tga`, or the `[Fonts]` list of the
  menu ini);
- shows a loading page while it works;
- creates the simulation front end `CGameSim`, applies `[SETTINGS] TextsLanguage`,
  `VoicesLanguage`, `KeybLanguage` of main.cfg, creates the command panel (`SH3Commands`), the
  `Multiplayer.Master` and `SHSound` runtime objects;
- builds the menu tree (`InitMenus`, below) and caches a few pages it talks to directly (game,
  main, final, net final, barracks, navigation map, status);
- loads the crew rank insignia (`Data/Crew/Body/Body01`);
- registers itself as the pause interface of the time compression manager (`Pause` enters the
  "Pause" command context and pauses sounds; `Resume` undoes it).

`CGame::EnterGame` / `LeaveGame` switch between the menus and the 3D game: the crew figures are
placed or removed, the player's targeting object (`CSubTargeting`), camera manager and contacts
manager are created or released, the "Game" command context is entered, and every page gets
`OnOpen` / `OnClose`. `LeaveGame` returns to the page id stored in `CGame::m_7a0` (default the
main menu; the career pages set it).

### Crew figures at dummy slots

The 3D crew standing in the control room, radio room and on the bridge are attached to dummy
nodes `DMY_Soclu_*` of the boat models. Game.cpp has three slot tables: control room (6
places), radio room (2: radio operator and sonar/hydrophone operator), bridge and deck (12, or
14 for boat type 8: watch officer, four lookouts, deck gun and flak crews). Each slot names a
fixed crew record (`g_crew[]`, the `CREW_MEMBER_%d` records), whose model indices select head,
face, uniform, hat, and whose grade / qualifications select the rank and qualification insignia
drawn on the figure. Alternative dummy names (`..._UZOR`, `POSR_..`) and the alternate uniform
set 21 are used when `CGameSim::IsInRange` is true for the player's platform (meaning
uncertain). The barracks page triggers `CGame::LoadAllSlotModels` after crew changes.

### Escape key (`CGame::HandleEscape`)

- On the final / net final pages nothing happens.
- In game: in game modes 0, 1, 6 and 7 it toggles the save page (0x1a000000). Otherwise it asks
  whether to end the patrol (text depends on whether the campaign is over, the objectives are
  complete and the patrol is over); on "yes" it stores the patrol state 0x4d or 0x55
  (`CGameInfo::m_1fea58`), which the game page reacts to.
- If the message box is open, it is closed.
- On the main menu it asks whether to quit.

### Time compression helpers (Game.cpp)

`StopTime(stop, force)`, `IncreaseTimeCompression`, `ReduceTimeCompression`,
`NormalTimeCompression`, `IsTimeStopped` wrap the time compression manager of the engine.
In a running multiplayer game (master mode 1) the player cannot change the time compression
(only forced stops pass).

## The menu page system

Everything on screen - main menu, career screens, the in-game stations (periscope, map,
torpedo room, ...) and the in-game layout bar - is a menu page: a `MenuPage` (class 0x403)
whose children are controls. The generic classes are in `menubase` (MenuItem 0x400,
MenuControl 0x401, MenuGroup 0x402, MenuPage 0x403, static text 0x405, bitmap 0x406, bitmap
array 0x407, button 0x408, check box 0x409, slider 0x40a, edit box 0x40b, radio 0x40c, list
box 0x40d, scroll text 0x410, horizontal list 0x411); sh3.exe adds movie 0x40e, progress bar
0x40f, text image (paged log text) 0x412 and animated scroller 0x413
(Pages/MenuMovie.cpp).

### Registration and creation

Each page class is registered by a static `TMenuRuntimeClass<CPageX>(id, name)` object at the
end of Game.cpp. The list of ids and names (the "page id" is the top byte of every id used on
that page; controls use `page | n`):

| id | page | id | page |
|---|---|---|---|
| 0xf0000000 | background | 0x60000000 | foreground |
| 0x63000000 | main menu | 0x6b000000 | game (in-game) |
| 0x23000000 | event camera | 0x69000000 | career |
| 0x64000000 | career main | 0x03000000 | career new |
| 0x04000000 | career menu | 0x05000000 | settings menu (career) |
| 0x6e000000 | gameplay settings | 0x65000000 | set player name |
| 0x10000000 | message box | 0x67000000 | barracks |
| 0x6c000000 | settings (languages) | 0x6d000000 | audio settings |
| 0x66000000 | single mission | 0x20000000 | final (mission results) |
| 0x62000000 | fore (title line) | 0x06000000 | logs |
| 0x07000000 | U-boat | 0x08000000 | patrol history |
| 0x09000000 | career history | 0x12000000 | awards |
| 0x13000000 | U-boat aces | 0x14000000 | personnel files |
| 0x15000000 | transfer | 0x0b000000 | naval academy |
| 0x0c000000 | museum | 0x17000000 | load career |
| 0x02000000 | effects | 0x18000000 | campaign |
| 0x19000000 | academy | 0x1a000000 | save in game |
| 0x1b000000 | replay | 0x1c000000 | load in mission |
| 0x1d000000 | video settings | 0x1e000000 | credits |
| 0x1f000000 | select mission | 0x2f000000 | U-boat upgrades |
| 0x3d000000 | in-game options | 0x22000000 | help |
| 0x31000000 | navigation map | 0x32000000 | attack map |
| 0x33000000 | interior | 0x34000000 | exterior |
| 0x26000000 | attack periscope | 0x2b000000 | observation periscope |
| 0x28000000 | UZO | 0x27000000 | binoculars |
| 0x35000000 | captain's log | 0x36000000 | mission orders |
| 0x37000000 | radio messages | 0x38000000 | deck gun |
| 0x39000000 | 37 mm gun | 0x3a000000 | 20 mm gun |
| 0x21000000 | console | 0x25000000 | recognition manual |
| 0x24000000 | GUI event camera | 0x3f000000 | layout (HUD) |
| 0x40000000 | torpedo room | 0x01000000 | shell (ammunition) |
| 0x3b000000 | TDC | 0x5f000000 | GUI replay |
| 0x2a000000 | status line | 0x50000000 | multiplayer main |
| 0x51000000 | LAN lobby | 0x52000000 | session room |
| 0x53000000 | net sync (chat) | 0x54000000 | net final |
| 0x55000000 | spectator | 0x56000000 | net login |
| 0x57000000 | net session settings | 0x58000000 | net game settings |
| 0x59000000 | net mission settings | 0x29000000 | Ubi.com main |
| 0x2c000000 | Ubi.com lobby | 0x3c000000 | Ubi.com status group |
| 0x2d000000 | net results | 0x2e000000 | net classament |

`CGame::InitMenus` first tries `CGame::LoadMenus`, which reads the layout file
`data/menu/menu_<width>_<height>.ini` (written by the menu editor). It is used only when its
`[Menu Editor]` section has `Saved=Yes`; then the global `g_5449b4` is true and the page
constructors skip creating their built-in default controls. Format (as read by LoadMenus):

- `[Fonts]` `Fonts=n`, `Font0`..: font files.
- `[Settings]` `SlidingSpeed` (group scroll speed), `CmdStatesColors` (4 hex colours),
  `HighlightChar` / `ActivateGroup` / `DeactivateGroup` (the "menu key" characters, defaults
  `&`, `>`, `<`; see Pages/MenuUtils.cpp).
- `[Main groups and pages]` `GroupsNo=n`, then `1`..`n` = a two-character group code `XY`.
- Sections `[GXY I1]`, `[GXY I2]`, ... one per item until a section has no `Type`: `Type` (class
  id 0x400..0x413), `Name`, `ItemID`, `ParentID`, `Pos` (x, y, w, h), `Color`, bitmaps
  (`Materials`, `Mat k`, `Crop k`, `MatFlags`, `MatColor`, `TexFmt`, `Display`), `Text` (string id),
  `Font`, `TextFlags`, and per-class keys (check box `TextPosFlags`, `TextOffsetY`,
  `CheckBoxWidth`; progress bar `RGB`, `Horizontal`, `Dir`, `CharText`; bitmap array `Drag`,
  `BmpState`, `NeedFocus`, `SelOne`, `IdGroup`; slider `SliderValue`, `SliderNumSteps`,
  `Vertical`; list boxes `MaxNumItems`, `VisibleItems`, `AllocationType`, `AllocationParameter`,
  `NumItems`, `TextID<i>`; controls `StatesColors`, `ToolTipText`, `ToolTipBox`; movie
  `MovieName`; edit box `TextMaxLen`). Pages have `LoadingMode`, `Warnings` and optionally
  `File=` (their items are then read from that file); groups `HorizSlide` / `VertSlide`.
- A page id without a registered class becomes a plain `MenuPage` with a "not implemented"
  warning box.

Without a usable menu ini every registered page class is created with its default layout.
Menu coordinates are a 1024 x 768 space, y up; colours are 0xRRGGBBAA.

Texts come from the localised string table `g_MenuStrings` (`DATA/Menu/<language>_menu.txt`, see
menubase); pages refer to strings by number.

### Showing, hiding and switching pages

Conventions of the menu library as the pages use them:

- `ResetAlpha()` shows a page (fade in); `Refresh()` hides / deactivates it. The pages override
  both to load or release their data.
- `m_state == 1` (`IsActive()`) means the page is active.
- `m_delay` shows a page after a delay in seconds (`MenuPage::Action` counts it down).
- `Open(nextId, delay)` called on the current page leaves it for page `nextId`; with
  `m_closeOnFadeOut` the page calls `Back()` when its fade-out ends, which shows the stored
  previous/next page. `m_escPage` is the page Escape leads to.
- `SaveScrollOrigin()` is called once after the tree is built; pages use it to find their
  controls by id (`FindByID`).
- `OnOpen()` / `OnClose()` are called on every top-level group when the 3D game starts / ends.

Several pages are visible at once: the background (movie + mask) and foreground (typed title
line) pages sit under and over the current menu page; in game the game page, the layout bar,
the event camera, the help page and the station pages are open together.

### Notifications (messages)

Controls report to their parent chain with `Message(code, controlId, value)`; each page's
`Message` switches on the code (names from `TraceMenuMessage`):

| code | name | meaning as used |
|---|---|---|
| 0xaaaa0001 | FOCUS_LOST | focus left control `id` |
| 0xaaaa0002 | FOCUS_RECEIVED | control `id` got the focus (pages move a highlight frame) |
| 0xaaaa0003 | BUTTON_PRESSED | mouse button down on `id` |
| 0xaaaa0004 | BUTTON_RELEASED | a click on `id` (most page actions) |
| 0xaaaa0005 | BUTTON_CHECKED | check box `id` toggled, `value` = new state |
| 0xaaaa0006 | SLIDER_UPDATE | slider moved |
| 0xaaaa0007 | RADIOBUTTON_CHECKED | |
| 0xaaaa0008..0a | EDITBOX_BEGINEDIT / ENDEDIT / CANCELEDIT | ENDEDIT = Enter |
| 0xaaaa000b..0e | LISTBOX_ENTERING_SELECTION_CYCLE / SELECTION_VALIDATED / SELECTION_CANCELED / CURRENT_SELECTION_CHANGED | `value` = row |
| 0xaaaa0011, 12 | TRIGGER_SELECT, TRIGGER_CANCEL | |
| 0xaaaa0015, 16 | TRIGGER_KEY_UP, TRIGGER_KEY_DOWN | |
| 0xaabb0001..04 | START/END_FADE_IN, START/END_FADE_OUT | |
| 0xaabb0005..07 | START_IN/OUT_ANIMATION_CONTROL, END_ANIMATION_CONTROL | |
| 0xaabb0009, 0a | START_TRANSLATION, END_TRANSLATION | an item's move started / ended |

Game-specific codes seen in this group: 0xaaaa0019 (key event, `a` = virtual key, `b` = 0 on
press; console), 0xaaaa0022 (help toggle), 0xaaaa001c (mouse event on the focused item; layout),
0xaaaa001d (end the current drag; barracks, torpedo room), and the layout page's 0xaaaa1001
(which HUD parts to show), 0xaaaa1002 (open a station button's menu), 0xaaaa1003 (status text,
hint, contact prompt), 0xaaaa1004 (toggle the torpedo room).

Pages send actions to the game through the command system (`SH3Commands::PostCommand`,
`SendCommand` with numeric command ids, and command contexts such as "Game", "Pause",
"Console", "ModalMsg", "Replay").

### The modal message box (Pages/PageMessage.cpp)

`CPageMessage` (0x10000000) shows a title, a text and 1..4 buttons. `Ask()` / `ShowOK()` block:
the box runs whole frames itself (`DoFrame`) until a button or Escape closes it, so the game keeps
running behind it while the other menus are frozen. `Ask` returns 0 for yes, 1 for no.

## The in-game page and the layout bar

`CPageGame` (0x6b000000) is the page shown while the 3D world runs. Opening it:
sets the network role (single player, multiplayer, replay), resets time compression, registers
network ids, loads the mission scene behind a loading page (`LoadGame`: `CGameSim::LoadScene`,
torpedo room and shell room set-up in career/mission modes), creates the gauge, unit list and
unit picker overlays, calls `CGame::EnterGame`, opens the event camera, help and layout pages
(plus net sync in multiplayer, or only the replay GUI in a replay), loads the map views of
`data/menu/cfg/Maps.cfg` and in multiplayer waits at a start barrier until all players have
loaded. Each frame it checks the multiplayer connection (a lost connection stops the time and
informs the player once), advances the simulation (`CGameSim::Action(dt)`; targeting and gauges
with `dt * time compression`) unless the time is stopped, and ends the game when the patrol state
reaches 0x4d or more. Its `Draw` renders the 3D scene unless a full-screen station page is up
(navigation map, attack map, captain's log, mission orders, radio messages, barracks).

`CPageLayout` (0x3f000000) is the HUD: the bottom bar with dials (time compression, speed in
knots = m/s * 1.94175, depth, rudder, two two-digit values), six station buttons with pop-up
command menus (sub menus found through the "menu key" characters in item names), a message log
(entries of the units config's log book, scrollable), a clock (game time plus one hour per
1,800,000 map metres of the own contact's x coordinate, i.e. 15 degrees at 120 km per degree:
local time by longitude), a status box, a hint line (5 s) and a prompt that asks how to deal with
a newly seen contact; an "always" check box stores the answer per unit category (warships 0..13,
merchants 100..104, U-boats 200..203, air 300..306, land 400..408; `GetUnitCategory`) in the
gameplay settings (`m_nAutoTargeting`).

## Source pointers

- `SH3/Main.cpp` - WinMain, window procedure, DoFrame, screenshots.
- `SH3/Game.cpp`, `SH3/Game.h` - CGame, menu ini loader, control factory, crew slots, page registry.
- `SH3/input.cpp`, `SH3/input.h` - .act loader, CGameInput.
- `SH3/Timer.*`, `SH3/Window.*` - stopwatch, window / display mode.
- `SH3/Pages/PageGame.cpp`, `PageLayout.cpp`, `PageMessage.cpp`, `MenuMovie.cpp`, `MenuUtils.cpp`.
- `menubase/` - the generic menu library (MenuItem, MenuPage, controls, input, strings, fonts).
