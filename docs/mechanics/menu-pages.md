# Front-end and utility menu pages (sh3.exe)

The individual pages of the main menu, the settings, and the in-game utility pages (credits,
help, console, replays, event cameras, effects, status line). The general page mechanism
(registration, showing/hiding, notifications, the menu ini) is described in
[game-loop.md](game-loop.md). Career, barracks, U-boat, weapon station and multiplayer pages have
their own notes ([career-campaign.md](career-campaign.md), [crew-barracks.md](crew-barracks.md),
[uboat-upgrades-equipment.md](uboat-upgrades-equipment.md), [stations.md](stations.md),
[multiplayer-pages.md](multiplayer-pages.md)). Names are reconstructions; "(uncertain)" marks
interpretations.

Source: `src/silenthunter_root/silenthunter3/src/SH3/Pages/` (file list at the end).

Common pattern: almost every page has a "back" button (`0x..00001c`) with a highlight frame
(`0x..00001d`) that follows the focus, shows the player's rank and name in a title text, and
on opening makes the foreground title line (page 0x62000000) type itself in.

## Background, foreground and fore pages (PageBackground.cpp, PageFore.cpp)

- **Background** (0xf0000000): the animated menu background, a movie control playing
  `DATA/MOVIES/BACKGRND/back1.bik` (at 574, 738, 470 x 470 in the 1024 x 768 menu space) under a
  full-screen mask bitmap (`DATA/Menu/Data/mask512.tga`). The movie control hides itself and the
  mask while the barracks page or one of 26 full-screen pages (career screens, museum, academy,
  multiplayer lobby pages, ...) is open.
- **Foreground** (0x60000000): an empty page shown over everything else.
- **Fore** (0x62000000): the title line at the top. When a page opens, the title is moved off
  screen to the right and "typed in": each finished move reveals one more character (0.16 s per
  character, randomised by 0.875..1.125), then the line slides to x = 25.

## Main menu (PageMain.cpp, 0x63000000)

Buttons: quick start of the last mission (`g_LastMission`; the boat class of the mission's
player unit selects the boat type: Type II, VII, IX, XXI and their versions), naval academy,
career (game mode 1, via the player name page), single mission, multiplayer (as host), museum
(game mode 3), settings, replays, quit (asks first), credits. The page shows the version number
of sh3.exe read from the executable's version resource.

Game mode values seen in this group (`g_gameMode`): 0 single mission / multiplayer / quick
start, 1 career, 3 museum, 4 replay of a mission replay, 5 replay from the player directory.
The career pages set the other values: 2 academy exam, 6 loaded single-mission save, 7 loaded
career save ([career-campaign.md](career-campaign.md#conventions)).

## Settings

- **Settings** (0x6c000000, PageSettings.cpp): three language lists filled from
  `data/cfg/Localization.cfg` (`[NbLang] Nb`): menu text language, voice language and keyboard
  layout (main.cfg `[SETTINGS] TextsLanguage`, `VoicesLanguage`, `KeybLanguage`; language 0
  English, 1 German, 2 French as far as the credits file names show). Accept (with
  confirmation) applies them; a text language change reloads the menu strings, the keyboard
  layout is also passed to the command system. Buttons lead to the audio and video settings.
- **Settings menu** (0x05000000): the same audio / video entries reached from the career menu.
- **Audio settings** (0x6d000000, PageAudioSettings.cpp): four volume knobs and the music switch.
  Volume 20..100 is shown as `volume - 100` dB (-80..0 dB). The knob angle (-140..+140 degrees)
  is linear in amplitude: `angle = 280 deg * (1.0101 * (10^((v - 100) / 20) - 0.01)) - 140 deg`.
  Apply (with confirmation) sends the volumes to the sound system (knob k = sound channel
  0xff, 0, 4, 3) and stores `[SOUND] Music` in main.cfg.
- **Video settings** (0x1d000000, PageVideosettings.cpp): event camera, full screen,
  synchronized (vsync), high texture resolution, particle density slider. Apply writes
  `[SETTINGS] EventCamera`, `[VIDEO] FullScreen`, `Synchronized`, `TextureResolutionHigh`,
  `ParticleDensity` to main.cfg and, when one of the four video values changed, shows a notice
  (these values are read at start-up). With the event camera off the realism switch
  NoEventCamera is forced on every frame.
- **Gameplay settings** (0x6e000000, PageGameplaySettings.cpp): one check box per realism switch
  of Utils.dll's GameplaySettings (17 switches: limited batteries, compressed air, O2, fuel,
  realistic vulnerability, repair time, sinking time, manual targeting, no map update, realistic
  sensors, dud torpedoes, realistic reload, no event camera, no external view, no stabilized view,
  no noise meter, no weapon officer assist), a tooltip per switch, the resulting realism
  percentage and four preset buttons. Locked switches cannot be changed. Back discards, accept
  saves.
- **In-game options** (0x3d000000, PageIngameOptions.cpp): opened over the save page; in a
  multiplayer game the "show player names" and "show names on torpedoes" switches (stored in the
  net settings). A reset button clears the five stored "always" answers of the contact prompt.

## Credits (PageCredits.cpp, 0x1e000000)

The credits text is `DATA/Menu/credits`, `credits_ge` or `credits_fr` by text language: the
`.crd` file if its first byte is 0xae (the rest is decoded with the game's config cipher), else
the plain `.zzz` file. At most 400 lines of 127 characters, scrolled by the "Anim Scroll" control
at 35 pixels/s with 22 visible lines, the first and last four lines faded.

## Help (PageHelp.cpp, 0x22000000)

Opened with the game but invisible until toggled by the help command (message 0xaaaa0022, id 2:
0 toggle, 1 hide, 2 show). Text from `DATA/Menu/<language>_help.txt`: the first non-blank
character is the section separator, followed by an optional tab width (default 30); then 8
sections, each starting with a separator line; at most 4095 characters per section (longer ones
are truncated with a warning). Tabs become the menu fonts' tab code. Section titles are menu
strings 0xf6f..0xf76. Reloaded after a language change.

## Console (PageConsole.cpp, 0x21000000)

The in-game command console. Opening creates the `GameConsole` runtime object (from a plugin;
without it the page does not open), enters the "Console" command context and stops the time.
Enter executes the line; Page Up / Page Down scroll the output by 3 lines; Up recalls the last
command; Down clears the line. The console closes itself when the final or net final page
opens.

## Replays (PageReplay.cpp, PageGuiReplay.cpp)

- **Replay list** (0x1b000000): lists `*.rep` entries of `<data path>/Replays` and of the player
  directory (which may recurse one level; but the search pattern is `*.rep` for directories too,
  so only subdirectories whose names match it are entered). Delete removes the replay's files (with
  confirmation). Play puts the multiplayer master into replay mode (2) and tells the game state
  to load it: a player-directory replay takes its start date from `<name>.dte` (game mode 5); a
  data replay has its `<name>.msf` written out as `<data path>/mission.mis`, whose start date is
  used (game mode 4). Then the game page opens.
- **GUI replay** (0x5f000000): shown in game during a replay; holds the "Replay" command context.

## Event cameras (PageEventCamera.cpp, PageGuiEventCamera.cpp)

- **Event camera** (0x23000000): the picture-in-picture view of the `EventCamera` runtime object.
  The view rectangle comes from the layout item 0x23010001 (as fractions of the screen; default
  0.021, 0.059 .. 0.248, 0.28). The scene is rendered a second time into it. When the patrol
  ends (patrol state 0x4d..0x55) the camera is pointed at the player's boat. The camera runs on
  game time (dt * time compression); when it stops showing an event, command 0x22 is posted.
- **GUI event camera** (0x24000000): the full-screen cinematic event view with letterbox bars
  (16:9, at least 64 pixels each). A mouse event while the time runs ends it (command 0x1f).

## Effects (PageEffects.cpp, 0x02000000)

A full-screen fade quad and a short effect sequence started by game events of the player's
unit (explosions, as the original file comment says): when the camera manager is in mode 3 and
its target belongs to the player's unit, the event's effect emitter is asked for its level at
the camera distance; `level * 0.2`, capped at 50, is sent to the simulation (message 0x67,
presumably a camera shake; uncertain) and the sequence runs: two fades (1 s, 2 s), then the
simulation's event camera state is driven from 1 down to 0 over 2 s. Each event also sets the
time compression to the manager's entry 6.

## Status line (PageStatus.cpp, 0x2a000000)

A one-line text group. Setting a text (or string id) shows it; `Close` hides it.

## Source pointers

`SH3/Pages/`: PageBackground.*, PageFore.*, PageMain.*, PageSettings.*, PageSettingsMenu.*,
PageAudioSettings.*, PageVideosettings.cpp, PageGameplaySettings.*, PageIngameOptions.cpp,
PageCredits.cpp, PageHelp.cpp, PageConsole.cpp, PageReplay.*, PageGuiReplay.*, PageEventCamera.*,
PageGuiEventCamera.cpp, PageEffects.*, PageStatus.*, PageMessage.*, MenuMovie.* (movie, progress
bar, paged log text and scroller controls), MenuUtils.* (menu keys, line drawing, position / date
formatting).
