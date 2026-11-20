# Multiplayer: sessions, lobbies, networking and replays (Multiplayer.act)

How Silent Hunter III runs a network game. Everything here lives in the **Multiplayer.act** plug-in
(a DLL loaded by the engine), not in sh3.exe. It has two layers:

* the **controllers** written for SH3 (`src/silenthunter_root/silenthunter3/src/Multiplayer/*.cpp`): the
  master object, the game client wrapper, the LAN and ubi.com lobby wrappers, the "pages" (state
  machines the game's menus drive), file transfer, replay recording and two debug overlays;
* the **ubi.com game-service library** (`Multiplayer/GameService/Source/`, the `.\Source\*.cpp` objects,
  and `Multiplayer/GameServiceSDK/`): a generic client/server/lobby network library linked into the
  plug-in. Its own sources were not shipped; the file names GameClient, GameServer, GameLobbyLan,
  GameLobbyRemote, ClientPlayerList and ServerPlayer are attested, everything else is a reconstruction.

Game objects themselves are synchronised by **MessageNet.dll** (the messenger and the network ID
manager, see the MessageNet notes); Multiplayer.act only provides the transport for MessageNet's
packets, the session handling around it and the recording of that traffic.

Facts below are read from the reconstructed code. Names marked as reconstructions in the sources
are used as they are; uncertain points are marked. Times are in milliseconds unless stated
otherwise; `dt` is seconds per frame.

## Source files

| File | Contents |
|------|----------|
| `Master.cpp` | "Multiplayer.Master": the singleton that owns every multiplayer object, its worker thread, the `IMaster` interface |
| `Client.cpp` | "Multiplayer.Client" (`CClient`): the player's connection to a session, players, barriers, user messages |
| `Lobby.cpp` | `CLobby`: session list of a library lobby (LAN or ubi.com) |
| `LobbyRemote.cpp`, `LobbyLan.cpp`, `Lobbies.h` | the ubi.com lobby (`CLobbyRemote`) and its hosting helper (`CLobbyLan`) |
| `PageNetSession.cpp`, `PageModes.cpp`, `Pages.cpp`, `Pages.h` | the session state machine and the three local modes |
| `FileTransfer.cpp` | `CFileMessage` / `CGSDownload`: file exchange between players before a game |
| `Replay.cpp` | recorder (`CReplayMux`), replay reader/writer, file copier, the session record (`CPageRecord`) |
| `SessionInfo.cpp` | player id record, server parameters, lobby session record, packed session text |
| `NetworkMonitor.cpp`, `NetworkTester.cpp` | developer overlays (traffic graphs, MessageNet stress test) |
| `GameService/Source/GameClient.*` | library client: TCP+UDP to the server, clock sync, pings, peer addresses, bandwidth tests |
| `GameService/Source/GameServer.*`, `ServerPlayer.cpp` | library game server run by the host |
| `GameService/Source/GameLobbyLan.*`, `GSRegistry.cpp` | LAN session discovery (broadcast seek / reply) |
| `GameService/Source/GameLobbyRemote.*`, `GSLink*.cpp`, `GSConnect.cpp`, `GSLobby*.cpp` | ubi.com lobby-server protocol |
| `GameService/Source/GSMessage.cpp`, `GSPacker.cpp`, `GSNames.cpp`, `SimpleCrypt.cpp` | wire format, system messages and their names, packet cipher |
| `GameServiceSDK/GSConfig.cpp`, `GSIniFile.cpp` | GSDownload.ini server list reader (part of the ubi.com SDK, mostly kept as a binary blob) |

## Objects and roles

The game obtains the master through the runtime class "Multiplayer.Master" and the interface ID
0xAB0220BA (`IMaster`). The master creates, one at a time, and updates in `Action`:

* the **lobby** (`CLobby`): opens the library's LAN lobby (or, with an address, its ubi.com lobby)
  and keeps up to 64 announced sessions;
* the **game server** (library `CGameServer`): only on the host;
* the **client** (`CClient`): on every machine, the host included. The host's client connects to
  its own server at 127.0.0.1, so host and guests use the same code path;
* the **ubi.com lobby** (`CLobbyRemote`) for Internet play;
* the **replay objects**: recorder, writer(s), reader(s).

`Action` runs under a mutex, either from the engine or from the master's worker thread
(`StartThread`: every 150 ms), so the network keeps going while the game is busy (loading).

`CClient` answers interface queries: players 0xAB0550BA, connection 0xAB0440BA, barriers 0xBAC27C49,
messages 0x0E808149. Slot 0 of its player array is always the local player; the session's
**master** (host) is the player flagged as such by the server.

## The network session (PageNetSession.cpp)

The game drives the session through a page object: `OnMessage(request, arg)`, `Poll`, and reads
back the state (`GetC`) and the last result code (`GetB`).

Requests: 0 leave the current state, 1 open the LAN lobby, 2 join a LAN session, 3 join a ubi.com
session, 4 host on the LAN, 5 host through ubi.com, 6 start the game, 0x130 save the session files.

States:

| State | Meaning |
|-------|---------|
| 0 | idle |
| 1 | browsing the LAN list: the list is rebuilt from the lobby whenever it changes; only sessions with version "SH3PC1.4" are shown |
| 2 | joining a LAN session: wait for the server's session description and start data |
| 3 | joining a ubi.com session: wait for the lobby, then connect to the host's first address (second address on a connection error) |
| 4 | hosting via ubi.com, waiting for the lobby registration |
| 5 | in the session before the start; the player list follows the client |
| 6 | just left a session |
| 7 | start requested: wait for barrier 0 |
| 8 | loading: file exchange (below) |
| 9 | running |

Result codes in `GetB`: 666 ok, 667 failed/busy, the client's disconnect code, 5001 no ubi.com
lobby, 5003 hosting failed, 5007 client creation/connection failed, 5008 server creation failed,
5011 connection lost.

**Hosting** (requests 4, 5): the session record is formatted (`"<u> <mode> <type> $<host>$<text>$"`),
a game server is created (max players from the record, default 8; game port default 18800), the
host's client connects to 127.0.0.1, and for ubi.com the session is announced to the lobby.

**Starting** (request 6): the start parameters (number of humans, own slot, master slot) are filled
in, MessageNet is reset with this machine's slot as its machine/world number and the master's slot
as object server, recording to `<data>/replay.tmp` starts, the random generator is seeded from the
session seed, the file exchange is set up and barrier 0 is set.

## The client and its messages (Client.cpp)

User message types carried over the library connection:

| Type | Meaning |
|------|---------|
| 0x64 | game data; MessageNet's packets travel this way (the client is the messenger's network callback: `OnSend` / `OnData`) |
| 0x65 | start of game: start time = host clock + 5000 ms, a parameter, the player list with slot numbers |
| 0x66 | "I reached barrier n" |
| 0x67 | barrier n released at time t = host clock + 1500 ms |

**Barriers** (3) synchronise the machines: every player sends 0x66 when it reaches one; when the
host has heard it from all players it broadcasts 0x67; each machine then keeps reporting the
barrier as set until the release time has passed on the session clock, so all continue together.

Send flags of `SendMessage`: exactly one of 0x20 reliable / 0x40 unreliable; addressing 1 the
server, 2 one player, 8 the ready players, 4 the waiting players, 4|0x10 the new players, 0x10
everyone, otherwise the other players.

Disconnect reasons (text in `GetDisconnectReason`, numbers from the library): 1 unknown, 2 session
locked, 3 not allowed, 4 kicked, 5 server closed, 6 maximum number of players, 7 wrong password,
8 wrong game version, 9 game ended, 10 invalid result; the library's client also uses 12 for a
time-out. 666 means none.

When the host's player leaves, the other clients disconnect (no host migration in the controllers).

## The library client and server (GameService/Source)

Transport: reliable messages go over a TCP link to the server, unreliable ones over UDP, either to
the server or (peer-to-peer mode) directly to a player once that player's UDP address is validated.
Every packet has a header with length, checksum (xor 0x7ED5), a random word, sender id, type and
target/reliability, and is encrypted from the checksum on (`CSimpleCrypt`: running xor, nibble
rotation, 8-byte block permutations and key streams; separate cipher state per direction).

**Server clock**: every 3 s the client sends SERVERTIME; the answer's server time plus half the
round trip is a sample. The last 16 samples are kept advanced to "now"; the clock is their lowest
value plus the rounded mean excess. `GetServerTime` = that clock + local time elapsed since. This is
the session clock CClient uses for start and barrier times and the replay readers use as play time.

**UDP setup**: UDPCONNECT is repeated every second until the server confirms. In direct mode each
player's external and internal address is probed every second with UDPCHECK; the first UDPREPLY
decides which one is used.

**Pings**: every 5 s to the server and, as user type 0xD1, to every player with a known address.
**Bandwidth test**: packets of type 0xCE at 75% of the requested rate; passed if at least 80% arrive.
**Time-out**: nothing received for the time-out (30 s by default) disconnects the client.

System message IDs (GSNames.cpp): 0xFA REGISTER, 0xF9 MYID, 0xF8..0xF4 group messages, 0xF3
NEWPLAYER, 0xF2 PLAYERLEFT, 0xF1 NEWMASTER, 0xF0 SERVERTIME, 0xEF PLAYERINFOS, 0xEE CANCELDATABASE,
0xED UDPCONNECT, 0xDD SERVERPING, 0xDC DISCONNECT, 0xDB LOCKSESSION, 0xDA SESSIONINFO, 0xD9 KICK,
0xD8 PLAYERDATA, 0xD7 STARTGAME, 0xD5 ENABLEMASTER, 0xD4 UDPADDRESS, 0xD3 UDPCHECK, 0xD2 UDPREPLY,
0xD1 PLAYERPING, 0xD0 PLAYERPINGREPLY, 0xCF GAMERESULT, 0xCE TESTCONNECTION (0xCD/0xCC test echo and
result). Other types are game messages. Destinations: 1 others, 2 group, 3 one, 4 server, 5 all,
6 all players, 7 all spectators, 8 other players, 9 game system.

**Game server**: accepts at most 8 connections (players + spectators). Each frame it checks the
deadline, selects the sockets, accepts, reads the players, handles REGISTER (name, password and
version checks), SERVERTIME, LOCKSESSION, SESSIONINFO, KICK, SERVERPING, PLAYERDATA, UDPADDRESS,
STARTGAME, GAMERESULT and connection info, and routes every other message by its destination. A UDP
packet is accepted only from the address the player registered. The **master** is either the player
with a given name or, with none given, the first registered non-spectator; it may kick, lock the
session and start the game. The controllers create a client-server session (no peer-to-peer)
without bandwidth limit; after the start the host locks the session.

## LAN discovery

The browsing machine broadcasts a 32-byte `[SES_SEEK]` packet (sequence id, send time) once a second
to UDP ports 18799 and 18798. A host's session registry answers each seek with `[SES_RPLY]` plus the
packed session record (name, host, address, counters, players). The answer's delay is the session's
ping; sessions not heard of for 3000 ms are dropped from the list.

## Internet play (ubi.com)

`CLobbyRemote` reads `[Ubi.Com]` from the ini file it is given:

| Key | Default | Use |
|-----|---------|-----|
| ConnectURL | the gsconnect URL with `user=%s&dp=%s` | the user name and game name are filled in |
| GameName | SILENTHUNTER3 | game name at the lobby |
| Username | (empty) | for the URL |
| GamePort | 18800 | game port of the host |

It downloads the URL over HTTP into `<data directory>/GSDownload.ini`, then reads three routers from
its `[Servers]` section: `RouterIP<n>`/`RouterPort<n>` and `RouterLauncherPort<n>` (default 41005).
The file can also list CD-key, proxy, NAT and IRC servers (`CDKeyServerIP<n>`, `ProxyIP<n>`,
`NATServerIP<n>`, `IRCIP<n>` with their ports); SH3 reads only the routers.

States: 1 downloaded, 2 routers loaded, 5 logging in, 6 in the lobby, 7 refreshing, 8 joining,
9 joined. In the lobby every listed session is pinged every 3 s with a 19-byte `[PING_REQ]` packet
(session id, tick count) sent to the host's two addresses on its game port minus 3; the host's
helper answers with `[PING_ACK]` and the round trip is the session's ping. Hosting goes through
`CLobbyLan`, which logs in to router 0 and registers the session (type 6, version "SH3PC1.4", the
16-byte game data blob with mode, type, password flag and port). Errors: 5000 bad/missing URL, 5001
InternetOpen failed, 5002 URL not reachable, 5004 login (or the helper's Init) failed, 5005 the
helper's login failed, 5006 join failed, 5007 joining
the hosted session failed.

The library's lobby-server protocol (GSLinkMsg.cpp, GSLobbyMsgs.cpp): messages 0x65 LOBBYSESSIONNEW,
0x66 LOBBYSESSIONREMOVED, 0x67 LOBBYPLAYERNEW, 0x68 LOBBYPLAYERREMOVED, 0x69 LOBBYACTIVATE, 0x6A
LOBBYMASTERCHANGED, 0x6B LOBBYSESSIONINFOCHANGED, 0x6C LOBBYSESSIONLOCKED, 0x6D LOBBYPING (every
5 s), 0x6E LOBBYPINGREPLY, 0x6F LOBBYAUTHREQUEST, 0x70 LOBBYAUTHREPLY, each with typed parameters;
the link sends a keep-alive after 30 s without traffic and drops after 120 s of silence.

## File exchange before the game (FileTransfer.cpp)

While loading (state 8) the players exchange `Data/Cfg/PlayerSettings.cfg` (every player sends its
own; receivers store it as `<user path>/Data/Cfg/PlayerSettings<slot>.cfg`) and the host sends
`Data/Cfg/themap.map` (one copy for everyone). A file travels as a MessageNet message (type 0x1F5):
a header (name, size, owner, per-player flag), then chunks as large as each packet allows, then an
end mark. The manager (type 0x1F6) tracks per file and slot: 1 expected, 2 under way, 4 complete or
not needed; the game starts when every present slot is complete.

## Recording, replays and saved games (Replay.cpp, PageModes.cpp)

The recorder is installed as the messenger's network callback. Each outgoing packet is split by
message destination and passed to up to three sources: A the network (the client, or a replay
reader during playback), B the replay writer, C the save writer. Incoming packets come from A and
are logged to B and C. The random generator is seeded from the replay, so a replay reproduces the
game.

Replay file (all values big-endian): a length-prefixed tag `SH3/REP/FLE`, version 1, the seed; then
chunks of (time, offset in seconds, machine, size, packet bytes). The reader keeps up to 32 KB of
chunks buffered and releases each when the play offset reaches its time stamp.

File set (save directory, base name chosen by the game):

| Extension | Content |
|-----------|---------|
| .rep | a network session's replay |
| .nop | number of players (4 bytes) |
| .p00, .p01, ... | each player's PlayerSettings |
| .psc | PlayerSettings.cfg |
| .sav, .rsf | a local game's message logs (`save.tmp`, `replay.tmp` while running) |
| .isf | the objects' instant save (`ISaveLoad::InstantSave`) |

Local modes (master mode): 0 a recorded local game (requests 0x12D new, 0x12F save, 0x130 save
session files), 2 play back a session replay (0x65), 3 load a saved game: open the .sav, fast-forward
through it and the .isf, then switch to mode 0 and continue recording (0xC9, 0xCA, 0xCB). The network
session is mode 1.

## Debug overlays

* **Network.Monitor** (Ctrl+F10): bar graphs of messages and bytes sent and received per frame over
  the last 462 frames, with maximum and averages per frame and per second.
* **Network.Tester.1** (Ctrl+F9): a MessageNet stress test: the server sends static messages on four
  bars (reliable/unreliable, with/without dispatch rate) and everyone sends 1..100 empty messages per
  frame; the page shows received, sent and dropped counts and read/write graphs.

## Open points

* The meaning of SGameData's mode/type fields and of several session record fields is not
  established.
* The exact recipient semantics of the "waiting", "new" and "ready" player groups are the library's
  and not traced further.
* The ubi.com SDK code before the `.\Source` objects is kept as a binary blob (only its config
  reader is written).
