# Multiplayer front end (menu pages in sh3.exe)

The menu pages a player goes through to play a network game, and the data sh3.exe itself sends
between the players. The session machinery (connections, the LAN and Ubi.com lobbies, loading,
file transfer, replays) lives in the **Multiplayer.act** plug-in; see [multiplayer.md](multiplayer.md).
sh3.exe talks to it only through the session interface `IMultiplayerSession`
(`SH3/MPMaster.h`) and the views declared in `SH3/Pages/NetSettings.h` (`INetState`, the session
state; `INetGame`, the Ubi.com game-service object). Game objects themselves are synchronised by
MessageNet (see [messagenet.md](messagenet.md)).

Everything here is read from the reconstructed code in `src/silenthunter_root/silenthunter3/src/SH3/Pages/`.
Class and member names are reconstructions; uncertain points are marked *(uncertain)*. Menu
texts are referred to by their string id (`g_MenuStrings`), not quoted. `dt` is seconds per frame.

## Source files

| Page / part | Id | Source |
|---|---|---|
| Multiplayer settings, error texts, event listener, session start | - | `NetSettings.cpp`, `NetSettings.h` |
| Message body wire format | - | `NetStream.h` |
| Sortable list model behind the list boxes | - | `ListModel.h` |
| Page NetMain (LAN / Ubi.com choice) | 0x50000000 | `PageNetMain.cpp` |
| Page NetLobby (LAN sessions) | 0x51000000 | `PageNetLobby.cpp` |
| Page com main (Ubi.com login / account) | 0x29000000 | `PageComMain.cpp` |
| Page ComLobby (Ubi.com sessions) | 0x2c000000 | `PageComLobby.cpp` |
| Group com status (Ubi.com busy line) | 0x3c000000 | `GroupComStatus.cpp` |
| Page net login (password box) | 0x56000000 | `PageNetLogin.cpp` |
| Page net session settings (host setup) | 0x57000000 | `PageNetSessionSettings.cpp` |
| Page net game settings (mission from a list) | 0x58000000 | `PageNetGameSettings.cpp` |
| Page net mission settings (generated mission) | 0x59000000 | `PageNetMissionSettings.cpp` |
| Page NetSession (the session room) | 0x52000000 | `PageNetSession.cpp` |
| Page net sync (in-game chat) | 0x53000000 | `PageNetSync.cpp` |
| Page net final (end of mission box) | 0x54000000 | `PageNetFinal.cpp` |
| Page Spectator | 0x55000000 | `PageSpectator.cpp` |
| Page net results (sunk units) | 0x2d000000 | `PageNetResults.cpp` |
| Page net classament (player totals) | 0x2e000000 | `PageNetClassament.cpp` |

The status line used by all of them is "Page status" (0x2a000000, `CGame::m_page2a`); error and
question boxes go through the shared message box page (`g_pExitPrompt_r3`).

## Page conventions

The pages follow the menu runtime's conventions (see [game-loop.md](game-loop.md)):
`SaveScrollOrigin` runs once after the menu files are loaded and binds the controls;
`ResetAlpha` runs when the page opens, `Refresh` when it closes, `Action(dt)` every frame,
`Message(msg, id, param)` gets the control events (0xaaaa0004 button released, 0xaaaa0005
check box, 0xaaaa0009 edit box done, 0xaaaa000e list selection changed). `Open(page)` switches
to another page.

**Net events.** While the multiplayer menus are in use, a `CNetListener` (created by Page NetMain)
is registered as the session's listener. Each event `(event, state, error)` is broadcast to the
direct children of the menu root; a page that wants them answers menu message 0x1a463f73 with its
`INetEventSink` and gets `OnNetEvent`. The lobbies use this to learn that a join succeeded (state
5, open the session room) or failed (error box).

**Result codes.** 0x29a (666) is the general "success" value: `StartNetGame` returns it, the
Ubi.com service reports a finished request as status 2 with error 666, and `ShowNetError`
ignores it. `GetNetErrorText(code)` maps codes to menu strings in three families: bit 28 set
(22 codes), bit 31 set (12 codes), and plain codes (-1000..-1106 and 1..5011); codes 5008 (more
than 8 players) and 5009 (the game has already started) are raised by sh3.exe itself.

## Flow

1. **Page NetMain.** On opening it reloads the persistent options, shuts any old session down,
   takes the host role and installs the event listener.
   * *LAN*: a small group asks for the LAN name (at least 3 characters, else error 0x8000000b);
     OK sends session Command 1 (connect), saves the name and opens the LAN lobby.
   * *Ubi.com*: the status line shows "connecting" for one frame, then the blocking
     `Connect(main.cfg path)` runs. Result -1101 shows a message and retries once. On success
     the service must be in status 2, otherwise its error (menu string error + 0x2041) is shown
     and the session shut down; else Page com main opens.
   * Leaving to the main menu shuts the session down.
2. **Page com main** (Ubi.com). Login form (name, password, "remember password") and an account
   form used to create or edit an account. The remembered login is kept in `<data path>/user.dat`
   (two records of key byte + encoded text, 0x23 bytes; the password only if remembered;
   `[Ubi.Com] RememberPassword` in main.cfg). Account rules (checked with ATL regular
   expressions): name = a letter followed by at least two of letters, digits, `_ . -`, under 16
   characters; password = 6..16 characters of the same set, at least one letter and one digit, not
   containing the name; a well-formed e-mail address; confirmation equal to the password. A
   successful login (service status 6) opens Page ComLobby.
3. **Lobbies** (Page NetLobby for LAN, Page ComLobby for Ubi.com). A sortable session list (LAN:
   ping, realism preset, session type; Ubi.com the same three) with name, players/maximum,
   type/realism and ping. *Create* makes the player the host and opens Page net session
   settings. *Join* refuses a started game (5009) or, on Ubi.com, a session without a ping;
   a password-protected session goes through Page net login; otherwise the join request is sent
   (LAN: Command 2 with the LAN name; Ubi.com: Command 3 with the account name). Group com status
   shows a spinning icon and a cancel button while the Ubi.com service is busy; cancel logs out.
4. **Host setup** (Page net session settings): session name, a second text field
   (`CNetSettings::m_25`, purpose unconfirmed), maximum players (1..8, clamped once the edit box
   is left; above 8 gives error 5008), session type, and five options:

   | Field | Choices (string ids) | Effect found in the code |
   |---|---|---|
   | `m_40[0]` | 4 (0x8fe..0x901) | realism preset loaded by every player at the start (`LoadDefaultSettings`) |
   | `m_40[1]` | 2 (0xbf8 / 0xbf7) | chat range: when 0, chat lines are not sent / not shown while the range test fails (Page net sync) |
   | `m_40[2]` | off / on | players choose their own boat; when 0 the host's boat type is imposed |
   | `m_40[3]` | off / on | players choose their own side; when 0 the host's side is imposed |
   | `m_40[4]` | off / on | sent to the player's units as message 0x13403e63 when the game starts (Page game); meaning not identified |

   The reset button restores the defaults (session type 0, 8 players, all options 1). OK goes on
   to the mission choice of the session type.
5. **Mission choice.**
   * *From a list* (Page net game settings): the folder named in
     `data/cfg/Localization.cfg [MultiMissions] <language number>` (default
     `Data/MultiMissions/English/`) holds one subfolder per mission with `<name>.mis`. The page
     shows the briefing and the number of human slots. OK: if the mission has fewer human slots
     than the session's maximum, the player is asked to lower the maximum; the `.mis` file is copied
     to `<data path>/themap.map` (the file Multiplayer.act sends to the clients) and the session is
     created. (This page opens the session room on any non-zero result of `StartNetGame`.)
   * *Generated* (Page net mission settings): the random mission generator of the Mission module
     (`CMissionGenerator`, [random-missions.md](random-missions.md)) with year (6 choices from
     1939), month, time of day (4), weather (3), sea state (3), mission type (3), escort (4),
     traffic (5), two further options (`m_n24`, not identified, and `m_b28`, the air-cover
     choice), and distance (3). The date is held between September 1939 and October 1944. Generating writes
     `themap.map`, puts a briefing built from menu format 0xc01 into its `[Mission] Briefing`, and
     creates the session.
   * `StartNetGame` refuses more than 8 players, takes the host role, fills the session
     description from the settings (session name, host name, last mission, maximum players, a
     fresh random seed, session type, realism preset, port) and creates the session as an Ubi.com
     game (Command 5) when the game service is active, else as a LAN game on port 18800
     (Command 4). On success the persistent options are saved.
6. **Session room** (Page NetSession). Players list (name, ping (green below 15), boat, side,
   ready mark), settings text (mission, realism, options, briefing), chat, the boat list (each
   entry with its campaign type and year) and the side list. Clients pick boat and side and press
   *ready*; the host can kick a player and press *start* once every other player is ready, which
   begins the synchronised start (`Begin(1, random seed)`). When the host's game info reports
   the start, every player runs `StartGame`: the chosen boat entry sets the campaign type, boat
   version and year (game date), the crew is configured for the side, the realism preset is
   loaded and the mission is loaded through the session (Command 6). Session status 9 means the
   game is ready: Page game opens.
7. **In game.** Page net sync is the chat overlay (see below); Page Spectator puts the
   "Spectator" command context on while open. Page net final appears when the mission ends:
   *continue* (enabled only when the local ready object reports ready) posts game command 0x1d,
   *quit* leaves the game; in session mode 1 the classament becomes the page shown after leaving.
8. **Results.** Page net results lists every sunk-unit record of every active player slot (player,
   boat, unit name, class, count, renown, side relative to the local player, date/time), sorted
   by time; Page net classament shows the per-player totals (merchants = unit types 100..104,
   warships = types 0..13, renown), sorted by renown. Both read the mission state's per-player
   lists of sunk units.

   Renown of one record = the platform class's renown value (`m_fRenown` in SimData) x the
   career's renown factor for the unit's side (`CCareer::m_sideRenown`, from `[RENOWN]` in
   basic.cfg); the record's unit count is not part of it.

## Persistent settings (main.cfg)

`CGame::m_net` (`CNetSettings`) holds the multiplayer settings; only these are saved, in
`data\cfg\main.cfg` (the copy in the user directory):

| Section | Key | Field | Default |
|---|---|---|---|
| `[Ubi.Com]` | `ServerName` | session name | a fixed text in the code |
| `[Ubi.Com]` | `GamePort` | port | 18800 (0x4970) |
| `[Ubi.Com]` | `RememberPassword` | Page com main | yes |
| `[Multiplayer]` | `LANName` | the LAN player name (15 characters) | menu string 0x60 |
| `[Multiplayer]` | `ShowPlayersNames` | labels over the players' boats | on |
| `[Multiplayer]` | `ShowNamesOnTorpedos` | labels on torpedoes | on |

The last two are also switched on the in-game options page.

## Network messages sent by sh3.exe

Message bodies use the stream format of `NetStream.h`: 4-byte ints and 2-byte object ids
big-endian, strings as one length byte plus up to 255 characters, a sticky error flag once the
buffer end is passed; one `Serialize` function per message both writes and reads.

**CGameSettingsMessage** (MessageNet type 0x8106, `PageNetSession.cpp`). Addressed to the session
page's network object (type 0x6905, registered when the room opens). Body: destination id and
machine, `type`, then:

| Type | Sent by | Body | On receipt |
|---|---|---|---|
| 0 | answer to 1 | the whole `CNetSettings` (its `Serialize`) | refresh the settings text |
| 1 | a page that just opened | - | answer with 0 and 4 if the save prompt object reports changes, then with 2 |
| 2 | any player | player id, boat name, side, ready flag | the record is updated; if it is the receiver's own record and the session imposes boat or side, adopt it and echo |
| 3 | a client pressing ready | player id | mark that player ready |
| 4 | answer to 1 | the briefing text (`CNetText`, at most 999 characters) | refresh the settings text |

**CPNSTextMessage** (type 0x1a45, `PageNetSync.cpp`): a chat line. Body: destination machine and
object id, sender machine, display time (float, seconds), text (at most 255 characters). The
sender's own line comes back like everybody else's and is shown as `(name): text`; typed lines
stay 10 s, notices 20 s.

## In-game chat (Page net sync)

A key (code 0x90) opens the input line (63 characters) in a multiplayer game and enters the
"Edit" command context; finishing the line sends it. Lines expire after their display time; a
player who newly joined is announced once (string 0xbcc). With the chat-range option off
(`m_40[1] == 0`) a line is not sent, and a received one not shown, while the page's range test
fails: it compares the difference of two values of the player boat's sub-object 0x2e7a6593
(+0x180 and +0xb4) with a limit from the own contact's data plus 1 *(what the values are is not
identified; possibly a depth against the radio limit)*.

## Open points

* `CNetSettings::m_25` and `m_40[4]` are not identified (the generator field once `m_n24` is
  `m_nEscortExperience`, the "Escort Experience" list). (The
  generator's `m_b28` is the air-cover choice: the target inside or outside enemy air cover, see
  [random-missions.md](random-missions.md#settings-cmissiongenerator-members).)
* The meaning of `INetState::GetStatus` values is inferred from the pages' reactions (5 in the
  room, 9 game loaded, 2/4/6/7/8 busy states with their own status texts).
* `g_5449b4` decides whether Page NetMain and Page NetLobby build their controls in code: it is
  true when a saved menu-editor layout (`data/menu/menu_<w>_<h>.ini` with `Saved=Yes`) was loaded,
  and the pages then skip their built-in controls ([game-loop.md](game-loop.md#registration-and-creation)).
