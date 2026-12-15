# Multiplayer.act: first pass (2026-10-28)

**Hybrid relink, not a build from source:** the relink is the original's code and data bytes (blobs) with 961 of ~2300 functions (survey count, act-plugins.md) compiled from source (fourteenth pass) and spliced in; its residue (0 for CameraBehavior) says nothing about how much is reconstructed.  The **from-source link** (`layouts/multiplayer_src.py`, fourteenth pass: every game TU compiled as written, the ubi.com SDK a FITTED blob) is 374,780 bytes off: that residue measures the reconstruction.

`Multiplayer.act` is 393,216 bytes, no exports, 145 C++ objects. It is the largest plugin: the
SH3 multiplayer controllers plus the ubi.com game-service client code (`.\Source\GameClient.cpp`,
`GameServer.cpp`, `GameLobbyLan.cpp`, `GameLobbyRemote.cpp`, `ClientPlayerList.cpp`,
`ServerPlayer.cpp`; strings `GSDownload.ini`, `Ubi.Com`, the LOBBY*/ROUTER message names).
Reference: `E:\SH3\vanilla\steam\Multiplayer.act` (identical to the GWX copy).

* **Ghidra export:** `re/analysis/Multiplayer/` (1784 functions; `sm_dis.py --image Multiplayer`
  works on it).
* **Source:** `src/silenthunter_root/silenthunter3/src/Multiplayer/`
  * `build.json`: `/O2 /Ob1 /MD /W3`, image `multiplayer` (sh3match IMAGES entry added).
  * `NetworkMonitor.cpp`: **12/12** (second pass). The "Network.Monitor" render controller.
  * `NetworkTester.cpp`: **29/33** (second pass). "Network.Tester.1" and its CNTMessage.
  * `MultiplayerShared.h`: the plain `Trace` declaration (calls go through the 0x100461e6 thunk)
    and two FITTED interface views (see "Fitted, not recovered").
* **Relink:** `python re/tools/relink.py re/layouts/multiplayer.py` gives **1,165 differing
  bytes**. All of the following match: file size, the whole PE header including the Rich header
  (record set, counts and order: Import0 296, three 105/2067), the section table with virtual
  sizes, every import with its hint and ordinal, the IAT positions per DLL, the CRT member and
  thunk addresses, every blob label and `.reloc`. The rest is the IAT slot order (141 slots).
* **Test:** `re/tests/test_relink_multiplayer.py` covers residue <= 1,165, structure (Rich set,
  sections, `e_lfanew`, imports with hints/ordinals), splice >= 961 and sh3match >= 961 (fourteenth pass).
* **From-source link:** `re/layouts/multiplayer_src.py`, test `re/tests/test_relink_multiplayer_src.py` (residue <= 374,800;
  section names, Rich records but Import0, import DLL order and names; "Fourteenth pass").

## Second pass (2026-11-03): TU map, /GS settled, NetworkMonitor and NetworkTester

sh3match **41/45** over `SPLICE_TUS` (NetworkMonitor.cpp, NetworkTester.cpp); the hybrid splices
41 functions (3,772 bytes) and the residue stays **1,165**.  Survey tool: `re/tools/mp2_tumap.py`
(functions with the .rdata/.data they reference and the vftables that hold them; `--vft` lists
the vftables).

**Flags.**  The controllers are compiled **without /GS**: NetworkMonitor::DrawGraph (0x10008d90)
has two 1 KB `char` buffers in a 0x80c-byte frame and no cookie.  All 109 references to
`___security_cookie` (0x10059200) are at 0x1001013c and above, i.e. in the code after the
Kernel/property thunk cluster: the ubi.com game-service libraries were built **with /GS** and
will need their own build.json (a subdirectory) when they are written.  `/O2 /Ob1 /MD /W3`
matches every controller function written so far.

### TU map

Evidence: the 16 `.CRT$XCU` slots (0x10058008-0x10058044, in link order), the runtime classes
(ExportClass names), vftables, `.rdata` string clusters (per object and in link order; a pooled
literal such as `[PING_REQ]` occurs once per TU), `__FILE__` strings and the thunk clusters.

`.CRT$XCU` (initializer, object, TU):

| slot | initializer | object | TU |
|---|---|---|---|
| 1 | 0x1004d780 | runtime class "Multiplayer.Client" 0x10059210 | Client |
| 2 | 0x1004d7c0 | CFileMessage creator 0x100580d8 (type 0x1F5) | Client (or the next TU) |
| 3, 4 | 0x1004d7e0, 0x1004d7f0 | the static ping streams 0x100580dc, 0x10058100 (`CMPStream`: inline default constructor folded into `.data`, empty destructor; atexit `ret` thunks 0x1004dda0, 0x1004ddb0; twenty-eighth pass) | LobbyRemote, LobbyLan |
| 5-8 | 0x1004d800-0x1004d860 | globals 0x1005b890, 0x1005f8fc, 0x1005f90c, 0x1005f91c (ctors 0x1000c540, 0x1000ee40, 0x1000fa60, 0x1000f1d0 in the page TUs; Master's 0x10007ee0 uses all four) | Master |
| 9 | 0x1004d880 | runtime class "Multiplayer.Master" 0x1005f930 | Master |
| 10 | 0x1004d8c0 | runtime class "Network.Monitor" 0x1005f94c | NetworkMonitor |
| 11, 12 | 0x1004d900, 0x1004d940 | "Network.Tester.1" 0x1005f968; CNTMessage creator 0x1005812c (type 0x1A4E) | NetworkTester |
| 13 | 0x1004d960 | 0x1005f984 (ctor 0x1000be70, vftable 0x1004f8fc) | replay |
| 14 | 0x1004d980 | reserved IPv4 range table 0x1005f9d8 (`inet_addr` of "0.0.0.0" ... "224.0.0.0"; no atexit) | game service |
| 15, 16 | 0x1004dd20, 0x1004dd40 | 0x1005fad0 (ctor 0x10044e50), 0x1006c048 (ctor 0x100422f0) | game service |

Controllers (0x10001000-0x10010060, linked as objects, no `__FILE__`; the names are
reconstructions unless a string attests them):

| range | TU (evidence) |
|---|---|
| 0x10001000-~0x10004950 | Client: `CClient` (Trace texts "CClient::OnReceive_*", "SH3PC1.4"), vftables 0x1004e730 (59) and 0x1004e7d0; CFileMessage (vftables 0x1004ea70/0x1004ea88, net types 0x1F5 and 0x1F6), `std::vector`/`std::map` instantiations ("vector<T> too long", "map/set<T> too long"), an exception class (0x10003150) |
| ~0x10004950-0x10005650 | GSDownload.ini configuration ("%s/%s", "GSDownload.ini", "Ubi.Com", "Servers", "RouterLauncherPort%d"; vftable 0x1004eca0) |
| 0x10005650-0x10006d30 | remote (ubi.com) lobby controller: vftable 0x1004ee10 (61), "[PING_REQ]"/"[PING_ACK]" 0x1004ece4, "SH3PC1.0", "@@dp=%s", "GamePort", "SILENTHUNTER3", the gsconnect URL; .data table 0x100580dc |
| 0x10006d30-0x10007890 | LAN lobby: vftable 0x1004ef20 (37), its own "[PING_REQ]"/"[PING_ACK]" 0x1004ef04, .data 0x10058100 |
| 0x10007890-0x10007ea0 | `CLobby` (vftable 0x1004efe4; "CLobby::Poll()", "CLobyy::OnReceive_SessionNew()") |
| 0x10007ea0-0x10008b10 | Master: "Multiplayer.Master" (class 0xAB0110BA; interface IDs 0xAB0220BA, 0xAB0550BA), `sController` + an abstract interface at +0x40 (vftable 0x1004f0b0: destructor + 34 pure), object vftables 0x1004f1cc/0x1004f140; a singleton made by CreateInstance (function-local static 0x10059810, guard 0x1005b88c, atexit 0x1004de10); a worker thread (CreateThread, 0x100080d0) |
| 0x10008b10-0x100091d3 | NetworkMonitor.cpp (written) |
| 0x100091e0-0x1000a76f | NetworkTester.cpp (written); CNTMessage::Serialize 0x1000a470 and the stream writer it inlines (0x1000a3f0) |
| 0x1000a770-0x1000abe0 | session info packing ("Error while packing session info!", "... unpacking ...") |
| 0x1000ac90-0x1000c070 | replay (`CReplayReader`, "SH3/REP/FLE", vftables 0x1004f7ac, 0x1004f870, 0x1004f8b8; the XCU-13 global) |
| 0x1000c070-0x10010040 | the session/page classes: base vftable 0x1004f928 (51) and the classes of the four Master globals (vftables 0x1004fa60, 0x1004fb68, 0x1004fbd8, 0x1004fc78; destructors 0x1000ece0, 0x1000f170, 0x1000f9f0, 0x1000fff0 end four blocks); "PageNetSession", "CMM: Poll()", the save/replay file names (.p%d, .nop, .psc, .rep, .rsf, .sav, .isf).  Probably one TU per class (4-5) |

About 15 controller TUs.  After the Kernel/property thunks (0x10010060-0x100100d2) comes the
ubi.com game-service code, ~125 of the 145 C++ objects (library members, /GS): the GSDownload.ini
router/IRC/NAT/proxy/CD-key server settings (0x100100e0-), the lobby/router message name tables,
`std::basic_string` instantiations, the MessageNet thunk cluster (0x100355b8-0x10035660), the
`__FILE__` objects `.\Source\GameClient.cpp` (0x10037e90), `GameLobbyLan.cpp` (0x10038d20),
`GameLobbyRemote.cpp` (0x10039c50), `GameServer.cpp` (0x1003b8b0), `ClientPlayerList.cpp`
(0x100407b0) and `ServerPlayer.cpp` (0x100456b0); then the CRT, then the late library object
(0x10046884-0x1004d6e0).  The per-object split of that code is not mapped yet.

### NetworkMonitor.cpp 12/12

* Action (0x10008c90): Ctrl+F10 toggles the display (`sInput::keys[0x79] > prevKeys[0x79]` and
  `keys[0x11] != 0`); the messenger's slots 16, 15 and 7 (MessageNet's own names GetRecvStats,
  GetSendStats, GetTime).  The counters are read through the returned pointer (eax); an in-class
  inline helper with a **by-value** `SNetStats` parameter gives that (`Sample`); a local copy or a
  `const &` reads the stack temp instead.
* DrawGraph (0x10008d90): unsigned values, float times (`m_Times` is `float[462]`), inline
  `strcpy`/`strcat`; the column offset is advanced in the `for` header (`i++, x += 2`).
* DrawBar (0x100090a0, a virtual in slot 17; it was named Update): both endpoints are float locals
  computed before `int px = x;` and a 2-iteration loop.
* The dynamic initializer and the atexit thunk of the runtime class (0x1004d8c0, 0x1004de20).

### NetworkTester.cpp 29/33

`NetworkTester : sRenderController, IBaseObject` (0xD8F8 bytes, class 0x0654F669), with three
arrays of 4000 static CNTMessages, two more, per-bar counters and 924 frames of history.
CNTMessage (`CMessage`, 0xBC bytes, type 0x1A4E: 36 floats, a bar and a size) has an object creator
(SH3Collisions' `TColCreator` shape; `GetType` is ICF-folded with `GetObjectType`).
MATCH: the constructor (the registered ID goes through a named `SIDNet` local and the imported
`operator=`), the destructor, HandleMessage (the value check is `for (i < 3) for (j = i + 1; j < 4)`),
DrawLevel, WriteLine, DrawBar, LerpColor, the IBaseObject members, Message, AfterRender, the
runtime class, the creator, both `??_G` and their adjustor thunks, and the four `$E` functions.
STUB: Action (0x10009300), the bar graph 0x100098a0, BeforeRender (0x1000a010) and
CNTMessage::Serialize (0x1000a470).

Item 20 (register choice): no register-only near miss is left in the two TUs; the four remaining
DIFFs are STUBs.

## Third pass (2026-11-03): Master, CLobby, session info, the game-service project

sh3match **126** over `SPLICE_TUS`; the hybrid splices 126 functions (9,372 bytes); the residue
stays **1,165**.  Probe tool: `re/tools/mp3_probe.py TU.cpp VARIANTS.py --show ADDR` (source variants
of one function in a scratch copy; for the nested GameService project it copies the project to a
sibling `_scratch` so that `__FILE__` and the include paths stay the same; it deletes the copy).

| TU | range | MATCH | notes |
|---|---|---|---|
| `Master.cpp` | 0x10007ea0-0x10008b10, XCU 9 | 50/50 | below |
| `Lobby.cpp` | 0x10007850-0x10007ea0 | 18/19 | `CLobby` |
| `SessionInfo.cpp` | 0x1000a770-0x1000abf0 | 7/10 | player ID, server info, session, packed session text |
| `LobbyRemote.cpp` | 0x10005320-0x10005460 (start) | 5/5 | config factory, allocator callbacks, LoadServers |
| `GameService/Source/*.cpp` | library (/GS) | 5/6 | one function per `__FILE__` object |

**Flags per TU.**  The catch handlers (`Catch@...`, std::map node allocation with try/catch(...)) end
at 0x100072c4: Client, the remote lobby and the LAN lobby were compiled with **/EHsc**; Master,
CLobby, NetworkMonitor/Tester and the session-info code without (NetworkTester compiled with /EHsc
drops from 29 to 19 matches).  The game-service library has no EH frame at all (no /EHsc) but /GS.
sh3match takes the flags from the nearest build.json only, so the /EHsc TUs need either their own
project directory or a per-TU flag option: not done yet (open item).  **Refuted in the fourth pass:**
no controller TU was built with /EHsc (below).

**Master.cpp** (`Master : sController, IMaster`, 0x207c bytes).  The singleton is
`MasterClass::CreateInstance`'s local static `Master s_Master(0, 0)` (0x10059810; guard 0x1005b88c).
Members +0x205c.. are the LAN lobby (CLobby), the game server (library, 0x5c70), the client
(CClient, 0x3a4, its network interface at +0x1c), the ubi.com lobby (0x5fc) and four replay objects;
the worker thread (ThreadProc 0x10008090: `Sleep(150); Action(0)` until `m_nStop`) and a mutex taken by
Action.  The IMaster slots are in-class bodies (the destructor inlines the Release* functions; other
callers call them virtually).  Shapes that mattered: the `CreateX` getters are
`if (m) return m; return m = new X;` (cl reuses eax = 0 for `new`'s two zero arguments);
CreateServer's failure test is a `bool ok = A && B; if (!ok) {...}` (an `if (!A || !B)` puts the
failure block last); `GetMasterInstance` (0x10007ea0) and `GetClientInterface` (0x100084e0) are
out of line but also inlined into `NewConfig` (0x10008a40): an inline helper plus an out-of-line
wrapper (FITTED).
**Lobby.cpp** (`CLobby : ILobby, ILobbyCallback`, 0x124 bytes): up to 64 sessions; the
game-service lobby at +8 has a virtual base (vbptr at +4).  The constructor's session array is a
`for` loop (memset gives a different `lea`/`mov` order).  Near miss: `Init` (0x10007a60) differs only
in eax/edx for the callback argument (`lea eax,[edi+4]` / `mov edx,[ecx]`); casts, parentheses and
`static_cast` change nothing (scratch-register choice, not item 20's callee-saved ranking).
**SessionInfo.cpp**: `SPlayerId` (0x20, Serialize through the message stream helpers, declared in
`MPStream.h`), `SServerInfo` (0xf0: IMaster::NewSessionInfo and CreateServer), `CSession` (0x178),
`CSessionDesc` (0x1c0).  STUB: `Clear` (ours keeps the zero in ebx, the original shares eax with
`rep stosd`; the loop form does not help), `Pack`/`Unpack` (stack bytes and register order).

**The game-service project** `Multiplayer/GameService/` (FITTED directory name): its own
`build.json` (`/O2 /Ob1 /MD /W3 /GS`, image `multiplayer`; no new sh3match IMAGES entry needed) and
`Source/`, so that `__FILE__` is `.\Source\X.cpp` as in the binary.  `new(__FILE__, __LINE__)` is
Kernel.h's inline `operator new(size, file, line)`; the `__LINE__` values are kept (padding lines).
Written: `CreateGameClient` 0x10037e90 (line 26; at most 10 clients, a class static, since a
TU-static counter is loaded before the `*client = 0` store), `CreateGameLobbyLan` 0x10038d20 and
`CreateGameLobbyRemote` 0x10039c50 (line 18; the `push 1` is the virtual-base flag of a default
constructor), `ClientPlayerList::Create` 0x100407b0 (line 30, array new with a cookie: the element
has a destructor), the `ServerPlayer` constructor 0x100456b0 (lines 27, 28, 30, 31; `m_nD0 = m_nD4`
and a `memset` of the 16-byte statistics member).  GameServer.cpp: STUB 0x1003b8b0 (line 363).
The object boundaries are not mapped: a `__FILE__` reference is the first `new` of its object, not
its start (e.g. the LAN lobby's constructor 0x100388b0 lies before its factory).

## Fourth pass (2026-11-03): no /EHsc; Client, replay, pages, the lobbies' STL

sh3match **298** over `SPLICE_TUS`; the hybrid splices 298 functions (21,785 bytes); the residue stays
**1,165**.  Tool: `re/tools/mp4_order.py TU.cpp [FILTER]` (compiles a TU as sh3match does and lists
its code COMDATs in emission order with sizes).

**No /EHsc.**  The third pass read the catch handlers (up to 0x100072c4) as evidence of /EHsc.  They
are the `try { ... } catch (...) { ...; throw; }` blocks of the STL headers (`_Buynode`,
`_Uninit_copy`, `_Uninit_fill_n`, `_Insert_n`), which cl 13.10 compiles to EH frames *without*
/EHsc as well (warning C4530; a probe TU with `std::map<int,int>` and no /EHsc has
`__CxxFrameHandler` and two `fs:[0]` frames).  /EHsc would add unwind states for objects with
destructors, and there are none: the ten EH-framed functions have states 0/-1 only, `.text$x` has
no `Unwind@` funclet, and the CClient constructor (base `sRuntimeInstance` and member arrays with
destructors, out-of-line member constructors) and CClient::SetBarrier (a local bit stream with a
destructor) have no frame.  Compiled with /EHsc, `NewGSConfig` (0x10005320) gets a cleanup frame for
its `new` (it matches without).  So every controller TU stays in `Multiplayer/` with the one
build.json; no EH project was created (a scratch `EH/` project was made and removed in this pass).

| TU | range | MATCH | notes |
|---|---|---|---|
| `Client.cpp` | 0x10001000-0x100048c0 | 92/94 | CClient (below) and the TU's STL |
| `Replay.cpp` | 0x1000abf0-0x1000c070 | 34/36 | recorder (mux), CReplayReader, writer, converter |
| `Pages.cpp` | 0x1000c070-0x1000c540 | 14/15 | page interface and page base |
| `PageNetSession.cpp` | 0x1000c540- | 11/11 | the network-session page (XCU 5) |
| `LobbyLan.cpp` | 0x10006d30-0x10007850 | 11/11 | `std::vector<SLanSession>` (0x34) only |
| `LobbyRemote.cpp` | 0x10005320-0x10006d30 | 15/15 | + `std::vector<SRemoteSession>` (0x23c) |

**Client.cpp** (`CClient : sRuntimeInstance` + six interfaces at +0x18 (players, ID 0xAB0550BA),
+0x1c (connection, 0xAB0440BA), +0x20 (messages, 0x0E808149), +0x24 (the game-service library's
client callback; its vftable 0x100518a8 is the library's), +0x28 (library events), +0x2c (barriers,
0xBAC27C49); 0x3a4 bytes; runtime class "Multiplayer.Client" 0xAB0330BA, XCU 1).  Members: the
received-message queue (+0x34), three barriers (+0x44, 0x2c each: set/timed flags, time, up to 8
source players), the library client (+0xc8, `CreateGameClient`), 8 SPlayerIds (+0xcc), the session
description (+0x1d0), connection flags, the changed flag (+0x398) and the disconnect reason (+0x39c,
666 = none).  Shapes that mattered: `Kick`/`KickSlot` test `IsMaster()` and the connection flag in
two separate `if`s; `Connect` jumps to one failure tail (`goto fail`); the destructor compares the
messenger's callback through a named `int cb` and the inlined `GetCallback()` (null-checked cast);
`CMPStream::SerializeShort` uses byte views of a short and a `Check(n)` helper (added to MPStream.h);
`GetDisconnectReason(int *code, char *text)` is a switch of strcpys.  STUB: `Receive` (0x10001eb0,
the queue walk), `OnReceive_PlayerLeft` (0x10001920).  The STL of the TU (25 functions) is
`std::map<std::string, int>` (node 0x30: `_Buynode`, `_Insert`, `insert`, `erase`, `_Erase`,
`find`, `_Lbound`, the rotations, `_Min`/`_Max`, the iterators, the pair copy constructor) and
`std::vector<int>` (`_Insert_n`, `_Ufill`, `_Ucopy`, `_Xlen`, `fill`, `_Copy_backward_opt`), plus
the `logic_error`/`length_error`/`out_of_range` members; they are instantiated by a FITTED stand-in
(`UseClientContainers`) for the file-transfer code (CFileMessage, 0x10002e20-, not written).  The
interfaces' `??_G` (0x10001c50-0x10001cb0) and those of `length_error`/`out_of_range` are not
annotated: byte-identical but for the vftable, so sh3match cannot tell them apart.

**Replay.cpp.**  The recorder (vftable 0x1004f7ac, 0x40a4 bytes: a 16 KB buffer, four message
streams, three sources and a flag) forwards GetTime/GetChunk to its sources; CReplayReader
(0x1004f870, attested by its Trace text) and the writer (0x1004f8b8, fopen "wb") have the small
virtuals written; the converter (XCU 13, 0x1005f984) copies a replay file (`ConvertFile`).  STUB:
the recorder's Write (0x1000adb0) and the writer's Close (0x1000b920: the original stores the
fields before it loads `m_pFile`).  The converter's constructor 0x1000be70 is not annotated (the
base's implicit constructor is emitted too and differs only by the vftable).

**Pages.cpp / PageNetSession.cpp.**  Two TUs: the session page's constructor (0x1000c540) calls the
page base's constructor without knowing its registers (`this` stays in esi), so the base lives in
another TU.  Declarations: `Pages.h`.  The page base reaches the master and the client through an
inline runtime-class query (`QueryMaster`, as Master.cpp's `MasterInstance`); STUB `GetMaster`
(0x1000c180: the original shares one null exit for all four lookups).

**The lobbies' STL.**  LobbyLan.cpp and LobbyRemote.cpp instantiate `std::vector` of a 52-byte and a
572-byte POD record (`size`, `fill`, `_Copy_backward_opt`, `construct`, `_Uninit_copy`,
`_Uninit_fill_n`, `_Ucopy`, `_Ufill`, `_Insert_n`, `insert`; LAN also `push_back`), through FITTED
stand-ins for the lobbies' own code.

**Splicing EH-framed functions moves `.reloc`.**  An EH-framed function brings its object's
`.text$x` handler and `.xdata$x` tables, whose DIR32 relocations count in link's `.reloc` virtual
size although the COMDATs are discarded.  `reloc_ballast` is retuned to 3143 (3173 - 30: 11 for
LobbyLan, 8 for Client, 11 for LobbyRemote).  The value assumes the TUs' sh3match reports exist
(es_splice reads them); retune when an EH-framed function is spliced or dropped.

## Fifth pass (2026-11-03): FileTransfer.cpp, the rest of Client

sh3match **353** over `SPLICE_TUS`; the hybrid splices 353 functions (27,738 bytes); the residue stays
**1,165**; `reloc_ballast` 3137.  Tool: `re/tools/mp5_gaps.py LO HI [--open]` (every function start
in a range with the status and TU from the sh3match reports).

| TU | range | MATCH | notes |
|---|---|---|---|
| `Client.cpp` | 0x10001000-0x10002e20 | 73/75 | + StartGame, OnStartGame, the barrier handlers, the start message's Serialize; the STL moved out |
| `FileTransfer.cpp` | 0x10002e20-0x10005320 | 74/78 | new: CFileMessage, its creator, the download manager, the stream helpers and the STL |

**A TU boundary at 0x10002e20.**  The path builder's buffer (0x10059230, `.bss`) follows the client's
runtime class (0x10059210), but in one TU an uninitialised variable comes before the dynamically
initialised objects (cl-data-order.md).  The file transfer is therefore its own object linked after
Client, and the `std::map`/`std::vector` code belongs to it, not to the client (the fourth-pass
stand-in `UseClientContainers` moved with it).  The map is `std::map<std::string, CFileEntry *>`
(`CFileEntry`: a `std::vector<int>` of per-slot states plus the path builder), not `<std::string, int>`.

**Client.cpp.**  StartGame (now `void`: one path returns without setting eax) sends a start message
(0x65: start time = GetTimeMs() + 5000, a parameter, the players with their slots renumbered) and
OnStartGame takes it (the own entry by ID goes to slot 0, the rest after it: an index `k`, not a
pointer).  The message stream locals are `CMPStream(buf, size, writing)` (MPStream.h; FITTED: the
constructor, the dword at +0x14 in CMsgStream's padding and an 8-byte tail `m_n1C/m_n20` that the
frames need).  The barrier handlers read the ID as `unsigned int` (cl compiles `id >= 3` to `jb`);
OnDeleteBarrier tests `bool ok = A && B; if (!ok)` (the failure block first).
`CGSBitStream::SerializeInt` returns the bool.  The member at +0x390 is an int (the start
parameter), not a short.

**FileTransfer.cpp.**  The message classes: `TMPMessage<0x1F5>` (CMessage + SIDNet at +0x24;
vftables 0x1004eaf4/0x1004ea88, Serialize pure), `CMPQueuedMessage` (cancels itself in the messenger
when destroyed while queued; GetInterface, GetPhysicalDest 7; its vptr stores are dead in the derived
constructor, so cl drops them) and `CFileMessage` (0x640 bytes, vftables 0x1004ec54/0x1004ebe8;
OnSend/OnReceive update the download manager found by `FindObject`).  The download manager
`CGSDownload : IGSDownload, TMPObject<0x1F6>` (0x3c bytes; vftables 0x1004ecb4/0x1004eca0) is the
"GSDownload.ini" object of the second pass; its player view is the client's IClientPlayers (count,
FindPlayerBySlot, GetMySlot, GetMasterSlot).  Shapes that mattered: a named `SIDNet` local for
`RegisterObject`'s result and for the `m_Owner` argument of `FindObject` (item 7); the initializer
list for `m_pPlayers` (stored before the map's constructor); `CFileEntry(unsigned int, long)` (the
`long` makes the copy into the parameter slot that `vector(n, const int &)` needs); the top-tested
loop of BuildPath via item 6's `goto`; `CFileMessage`'s constructor stores in the order that gives
the scheduled stores (flags first); OnFile's two `return 3` tails (cl merges them).  STUB:
`Serialize` (0x10003f50), `SendFile` (0x10004b90, 0x310 bytes), `Send` (0x10004ea0: the original
calls the path builder before it pushes SendFile's constant argument), `CMPStream::WriteString`
(0x100036c0: the failure block order).  Not annotated: 0x10003140 (`logic_error::what`, not emitted
by this source; sh3match binds it to `~_Node`), `??_G` of length_error/out_of_range
(0x10003190/0x100031c0, as before).

`reloc_ballast`: 3143 -> 3137 (the new object's `.xdata$x`/`.text$x`; measured: .reloc virtual size
21394 with 3143, 21382 = original with 3137).

## Sixth pass (2026-11-03): both lobbies, the local pages, the session page's clean-up

sh3match **440** over `SPLICE_TUS`; the hybrid splices 440 functions (34,851 bytes); the residue stays
**1,165**; `reloc_ballast` stays 3137 (`.reloc` 21,382: no EH-framed function was added or dropped).
Tool: `re/tools/mp6_total.py` (sh3match MATCH count per `SPLICE_TUS` entry and the total).

| TU | range | MATCH | notes |
|---|---|---|---|
| `LobbyRemote.cpp` | 0x10005350-0x10006bb0 | 53/55 | the ubi.com lobby `CLobbyRemote` (below) |
| `LobbyLan.cpp` | 0x10006bb0-0x10007850 | 24/25 | the LAN lobby `CLobbyLan` (below) |
| `Lobbies.h` | | | new header shared by the two lobby TUs |
| `PageModes.cpp` | 0x1000ee40-0x10010060 | 19/24 | new: the three local pages (vftables 0x1004fb68, 0x1004fbd8, 0x1004fc78) |
| `PageNetSession.cpp` | 0x1000c540- | 22/23 | + destructor, Poll, the clean-up members, three master-query helpers |
| `Pages.cpp` | | 15/16 | + `CPageBase::~CPageBase` (0x1000c170) |
| `FileTransfer.cpp` | | 75/79 | + the download manager's factory 0x10005320 (moved from LobbyRemote.cpp) |
| `Client.cpp` | | 76/78 | + `??_H` 0x10001000, `operator new[]` 0x100014b0, `operator delete` 0x100014d0 |
| `NetworkTester.cpp` | | 30/34 | + `CMPStream::WriteInt` 0x1000a3f0 |

**The two lobby TUs.**  `CLobbyRemote : IRemoteLobby, CGSConnectInfo, CGSLobbyRemote` (0x5fc bytes): the
controller interface at +0 (vftable 0x1004ed00: destructor + 18 pure; the lobby's 0x1004ee58 adds
`Action` as slot 19), the library's connection settings at +4 (vftable 0x10050004, one pure slot
overridden by `GetURL`; the router list of GSDownload.ini, game name, port, user, password) and the
library's remote lobby at +0x260 (0x120 bytes, seven vptrs; the 13 callbacks of its primary vftable
are the lobby's `OnSession` .. `vf22`, compiled with `this` at +0x260).  Members: state, error and
refresh count, the UDP ping socket, the LAN lobby, `std::vector<SRemoteSession>`, the gsconnect URL
(`std::string`) and the joined session.  The LAN lobby `CLobbyLan : CGSLobbyLan` (0x3c4 bytes, one
vptr 0x1004ef20) is created by the remote lobby's `StartLan` to join a session; it copies the session
(+0x168), answers pings on its own socket and lists `SLanSession`s.  The TU boundary between the two
is 0x10006bb0, not 0x10006d30 (`CLobbyLan::Stop` and the LAN callbacks 0x10006bb0-0x10006d20 are the
LAN TU's first functions).  The CGSDownload factory 0x10005320 is FileTransfer.cpp's last function
(it calls CGSDownload's out-of-line constructor; the old `CGSConfig` view is gone).
Shapes that mattered: `SRemoteSession`'s 16-byte game data is a member with its own inline
constructor (`m_nType = 3` is stored first); `bool ok = A && B; if (!ok)` (Connect, Refresh, as in
Master); OnSession's store order (maxPlayers, c0, players, c4); the ping timer as
`if ((t += dt) > 3.0f)`; `CMPStream::ReadInt` is defined in LobbyRemote.cpp (with its body visible
the `int t = GetTickCount(); SerializeInt(&t)` local is packed into the parameter slot as in the
original); the ping streams are statics with a constant initializer (.data 0x100580dc, 0x10058100:
error = true), written as a POD mirror `CMPStreamData` (FITTED) used through a `CMPStream *` cast;
`CGSLobbyLan::Init`'s port is an `int` taken from an `unsigned short` field (`movzx`).
STUB: `Download` 0x10005460 (the original keeps `this` in ebp and the session handle in edi, ours the
reverse: item 20, five variants tried), the remote lobby's constructor 0x10006510 (the original calls
`std::string::c_str` and the two-argument `find` through their MSVCP71 imports; this compiler inlines
both, see below), `CLobbyLan::Process` 0x10006e40 (the original keeps the received ID in edi across
the answer; ours reloads it).

**std::string members are not inlined in the original.**  `c_str`, `find(const char *, size_type)`
and `logic_error::what`'s `c_str` are called through `[__imp_]` everywhere, while cl 13.10 with the
VC71 headers inlines them.  `#pragma inline_depth(0)` around a function gives the import call (used
for `CLobbyRemote::GetURL` 0x100067c0, FITTED) but also stops every other inline expansion, so it cannot
be used for the constructor.  Cause unknown (different STL headers?): open item.
**Lead (2026-11-04):** this is the known precompiled-header behaviour. Under `/Yu`, `basic_string`'s
members come from the PCH and are called through `[__imp_]`; compiled directly, they are inlined.
StateMachineCtl.md ("PCH": `logic_error::what` = `jmp [__imp_c_str]` only with `<map>`+`<string>` in
StdAfx.h) and utils.md ("The PCH") reproduce it. The TUs that call these imports were probably
built with a PCH that contains `<string>`. Try a StdAfx.h with the STL headers, `/Yc`/`/Yu`, the way the
StateMachineCtl and EffectManagers layouts compile it. The splice/sh3match path then needs PCH support
for these TUs: see how layouts/statemachinectl.py builds the PCH object.  **Confirmed in the seventh
pass** (below).

**PageModes.cpp.**  Three small state machines over the page base's `GetC`/`SetC` (`CPageModeA/B/C`,
FITTED names; Master.cpp's globals of XCU slots 6-8): constructor (`SetC(0)` called directly),
`OnMessage` (slot 4: a switch over the master's request IDs 0/0x65, 0/0xc9-0xcb, 0/0x12d-0x130), the
destructor, `??_G`, the empty session/player slots (`PAGE_LOCAL_SLOTS`; ICF 0x1000fab0, 0x1000fac0,
0x10009ca0; `GetPlayerCount` 1 = 0x1000f310) and `Poll` (an empty `switch (GetC())` = 0x1000f1f0).
The destructors call `GetC()` directly (in a destructor cl binds `this->GetC()` statically) and the
inlined `Abort()` virtually; that requires `CPageBase::GetC`/`GetB` to be **out of line** (they are
ICF-folded with the library's getters 0x1003eb00/0x1003e630) and `CPageBase::~CPageBase` out of line
too (0x1000c170: the first of its two vptr stores is dead and removed).  `QueryMaster` (Pages.h) is now
`inst = rc ? rc->CreateInstance() : 0; if (!inst) return 0;` (one null block; the old form gave two in
`Connect`; every other user is unchanged).  STUB: the large handlers 0x1000ee60, 0x1000f320, 0x1000f610,
0x1000fad0, 0x1000fc40.

**PageNetSession.cpp.**  + the destructor (`while (GetC()) Leave(0)`, then the three clear functions),
`Poll` (slot 1: a switch over ten states; the handlers are only declared), `ClearPlayersB`,
`ClearSessions`, `ClearPlayers` (the players' interface is queried and not used; the query is written
out, the inline `QueryPlayers` is not expanded there), `CheckServer` (`if (!m) r = 0; else r = ...`),
`Connect`, and three cdecl helpers that query the master's connection, lobby and remote lobby
(0x1000c800, 0x1000c860, 0x1000c8b0; external linkage, FITTED names).  The record behind `GetX`
(+0x4038) is a pointer (`SPageSession *`), deleted by `ClearSessions`.  STUB: `Leave` 0x1000df40.

## Seventh pass (2026-11-04): the PCH, the replay reader/writer, more of the session page

sh3match **463** over `SPLICE_TUS`; the hybrid splices 463 functions (37,581 bytes); the residue stays
**1,165**; `reloc_ballast` stays 3137 (`.reloc` 21,382: no EH-framed function was added or dropped).
Tools: `re/tools/mp7_pch.py STDAFX_H|none TU.cpp.. [--sub FILE OLD NEW].. [--show ADDR]` (compiles
controller TUs of a scratch copy of the project under `E:\SH3\build\mp7s`, outside the source tree,
with or without a PCH and with text substitutions; `MP7_LINES` sets the listing length) and
`re/tools/mp7_relink.py` (relinks into a scratch directory, prints the splice count, the residue and the
`.reloc` virtual size).

| TU | MATCH | notes |
|---|---|---|
| `FileTransfer.cpp` | 76/80 | /YuStdAfx.h; + `logic_error::what` 0x10003140 |
| `LobbyRemote.cpp` | 53/55 | /YuStdAfx.h; `GetURL` without the pragma; the constructor 98% (below) |
| `Replay.cpp` | 53/57 | + reader, writer, chunk list, page records (below) |
| `PageNetSession.cpp` | 25/28 | + OnMessage (slot 4), PollRunning, PollJoined; STUB PollJoining, PollHosting |
| `Pages.cpp` | 15/17 | STUB `StartGame` 0x1000c2a0 (written) |
| `StdAfx.h`, `StdAfx.cpp` | | new: the precompiled header (FITTED content) |

**The std::string imports are the precompiled header.**  Compiled `/YuStdAfx.h` with a StdAfx.h that
holds `<string>`, `basic_string::c_str` and `find(const char *, size_type)` are called through their
MSVCP71 imports; compiled directly they are inlined (as in StateMachineCtl and Utils).  Scratch test
over all 13 controller TUs: the PCH (`<string>`; also `<map>`/`<vector>`, winsock/windows, Kernel.h,
FileManager.h, the project headers) changes no MATCH anywhere and fixes the import calls.  Evidence of
use, i.e. the PCH users: LobbyRemote.cpp (the constructor's `find`/`c_str`, `GetURL`'s `c_str`) and
FileTransfer.cpp (`logic_error::what` = `add ecx, 0xc; jmp [__imp_c_str]`, 0x10003140, now emitted and
matched; without the PCH it inlines `c_str`).  The other TUs call no inline string member, so they show
no evidence either way; they stay plain compiles (a project-wide /Yu is plausible but not attested).
The include list (`<string>` only) is FITTED.  The PCH object itself (StdAfx.obj, code-less) is not
needed by the hybrid relink (the 140 empty Rich objects of the layout are fitted already).
*Support:* `build.json` takes `"pch": {"header", "source", "users"}`; `sh3match._compile_tu` compiles the
PCH source `/Yc` into its private work directory and the listed TUs `/Yu` with it (additive: projects
without "pch" are unchanged).  es_splice, splice_fresh and mp4_order compile through it; mp3_probe copies
the PCH source into its scratch project.
*CLobbyRemote's constructor* (0x10006510) is 13 bytes off with the PCH (71% before): the original stores
the IRemoteLobby vptr before `push edi` and the CGSConnectInfo vptr before `lea edi, [esi+0x260]`; ours
after.  Base-constructor forms, explicit base initialisers, CGSConnectInfo store orders, an SRouter
constructor, a member initialiser list and 63 ordinal pins change nothing: STUB.

**Replay.cpp.**  The reader (`CReplayReader`, 0x8050 bytes): chunk list head/tail (+4/+8), the data of the
chunk last returned (+0xc), a timer (`STimer`, +0x10: time, offset), the file (+0x18), a 32 KB buffer
(+0x1c) with its fill length (+0x801c) and a stream over it (`SReplayStream` +0x8020, with `Reset`,
`Init`, and a nested `Begin`/`End` that rolls the position and the error flag back after a failed
read), the end-of-file/done flags, the buffered byte count and the file header's value.  Chunks
(`SReplayChunk`: next, `SChunkData` = end/start times, machine, size, data) are serialised through
CMPStream's helpers (`SerializeHead` writes the times with SerializeInt).  The file header
(`SReplayFileHead`: "SH3/REP/FLE", version 1, a value) is compared after `Open`.  The writer
(`CReplayWriter`) has the same timer at +4 and its stream at +0x8110 over its buffer at +0x10; `Close` =
stream reset, timer reset, closed flag, name; `Save(FILE *)` copies the replay file into another
(`m_pFile ? ok : false` gives the `sete/dec/and` tail).  The three records after the converter are the
page records of Pages.h (their out-of-line members live in this object): `SPagePlayer`'s and
`CPageRecord`'s constructors and `CPageRecord::Format`/`Parse` ("%u %d %d $%s$%s$").  Shapes that
mattered: `m_Timer.Reset()` and `m_Stream.Reset()` as inline members (written out as stores, the loads
were scheduled earlier); the chunk's float test `m_fStart <= m_fOffset` (`jp`); `SChunkData`'s
constructor order (start, end, machine, size, data); reader `Open`'s `bool ok = ...; if (!ok) {Close();
return false;}`; an inline `SerializeBytes(s, data, n)` helper (the arguments are evaluated once).
STUB: `ReadChunk` 0x1000b740 (the original keeps 0 in edi for the whole function and inlines the chunk
destructor into the failure path while Close/GetChunk call it; an in-class or a later `inline`
destructor makes all three inline it), the writer's `Open` 0x1000bb20 (block order) and `SendNetChunk`
0x1000bc20 (6 bytes: the fwrite arguments' scratch registers; with `bool ok` the layout matches).

**The session page.**  `OnMessage` (slot 4, 0x1000eb40) dispatches the page requests 0-6 (Leave, Connect,
five unwritten requests) and 0x130 (`StartGame` in state 9); PollRunning (state 9) and PollJoined
(state 4) match.  `Leave` now returns bool.  Pages.h views: IMasterView slots 7 (CreateClient), 16, 19,
20, 31 (GetMode); IRemoteLobbyView slots 16/17 and the CLobbyRemote fields the page reads;
IConnectionView (Connect, IsJoined, GetDisconnectReason); IConverterView; SSavePaths; QueryConnection.
STUB (logic written): PollJoining 0x1000c900 (the second master query is not inlined; with QueryMaster
`__forceinline` `this` is spilled), PollHosting 0x1000dda0 (the nested inline QueryMaster is not
expanded; flat `__forceinline` helpers come within the null-block order), `CPageBase::StartGame`
0x1000c2a0 (the original pushes ebp/esi after the early exit and keeps `this` in ebx).

## Eighth pass (2026-11-04): the session page's handlers, GameServer, the library is not one /GS build

sh3match **488** over `SPLICE_TUS`; the hybrid splices 488 functions (45,481 bytes); the residue stays
**1,165**; `reloc_ballast` stays 3137 (`.reloc` 21,382: no EH-framed function was added or dropped).
Tools: `re/tools/mp8_work.py` (`init` copies the project's top level to `E:\SH3\build\mp8s\Multiplayer`,
outside the source tree; `run TU [ADDR..]` runs sh3match there with the DIFF listing of each ADDR; `push`
copies finished files back; `clean`) and `re/tools/mp8_gsmap.py` (provisional object map of the game-service
library, below).

| TU | MATCH | notes |
|---|---|---|
| `PageNetSession.cpp` | 38/40 | + PollLobby, PollStarting, PollLoading, Request2..6, CopyPlayers, StartRecording, PollGame, Leave, PollHosting |
| `Pages.cpp` | 16/17 | + `GetMaster` 0x1000c180 (the flat queries); `InitNet(unsigned char, unsigned char, bool)` |
| `GameService/Source/GameServer.cpp` | 11/11 | + Dispatch, Close, SetPort, Log, 0x10039f10, Reset, the list template's Find/Clear (x2) |
| `NetworkTester.cpp` | 30/34 | CNTMessage::Serialize written (STUB) |

**The master queries are flat `__forceinline` helpers.**  Every handler inlines the lookups of the master,
its client and one of the client's interfaces (connection 0xAB0440BA, players 0xAB0550BA, barriers
0xBAC27C49) with one null block per lookup: `IMasterView *m = QueryMaster(); sRuntimeInstance *c = m ?
m->GetClient() : 0; if (!c) return 0; return c->Message(id, 0, 0);` with `QueryMaster` itself
`__forceinline` (Pages.h `QueryConnection`, `QueryPlayers`, `QueryBarriers`).  Plain `inline` helpers are not
expanded when nested (the seventh pass's PollHosting problem); `return 0` per test gives one null block per
test.  The `GetRuntimeClass` import is then register-cached across the lookups as in the original.  With the
helpers, PollHosting (0x1000dda0) and `CPageBase::GetMaster` match too.  The remote lobby is queried as
`if (!m) r = 0; else r = m->GetRemoteLobby();` (Request5, CheckServer).

**The session page.**  The handlers are state polls and requests of OnMessage: PollLobby (state 2: wait for
the joined client's session description, then `InitNet` and state 5), PollStarting (7: the start barrier),
PollLoading (8: the download manager), PollConnecting (1: rebuild the session list from the LAN lobby),
PollGame (the player list from the client), Request2 (join a LAN session), Request3 (join through the ubi.com
lobby), Request4 (host a LAN session: `SServerInfo` from the record, `CreateServer`, the client connects to
127.0.0.1 and up to 32 master actions wait for the session description), Request5 (host through the ubi.com
lobby: + an `SRemoteSession` announced with the lobby's slot 5), Request6 (start the game in state 5: start
parameters, `InitNet`, recording to `<data>/replay.tmp`, `RandomSeed`, the download of PlayerSettings.cfg and
themap.map), Leave (a switch over the ten states).  The member at +0x4064 is the download manager
(`IMaster::NewConfig`, FileTransfer.cpp's IGSDownload; `IPageDownload`), released through
`IMaster::DeleteObject` (slot 30).  `InitNet`'s parameters are `(unsigned char, unsigned char, bool)` (Request6
pushes `sete dl`); the ID manager's slots 15/17 are called through a typed view (`IIDManagerNet`).  Shapes
that mattered: duplicated `SetB(x); OnMessage(0, 0); return;` tails that cl merges (`push imm; jmp`) instead
of an `err` variable; Request2's two separate early returns; Leave's case order 1, 2, 4, 3, 5..9 (jump table)
and an explicit `case 0`; Request4's top-tested wait loop (item 6 `goto`, FITTED); the SRemoteSession of Request5
is LobbyRemote.cpp's (its constructor 0x10005bc0 is called; a FITTED copy of the declaration in Pages.h).
STUB: PollJoining 0x1000c900 (now fully inlined; `this` ebx / GetRuntimeClass edi in the original, ours
edi/ebx with `this` spilled: item 20), PollConnecting 0x1000d8f0 (98%: the inline `memcmp` loads `ecx = 9`
before the pointers, the original after; length forms, operand order, test forms and the literal's first use
tried).

**The six `.\Source` objects are not /GS.**  `___security_cookie` is referenced at 0x10010000-0x10035000 and
0x10046000-0x1004a000 only; GameServer's Log (0x10039ea0, a 512-byte `char` buffer) has no cookie.  The
GameService project's build.json drops `/GS` (the five earlier functions are unchanged).  These objects call
`vsprintf` through its import thunk (0x10041d60, a plain declaration).  The /GS code is the ubi.com SDK linked
before them and the late object after the CRT.  The game-service code does not call MSVCP71 at all.

**GameServer.cpp.**  `AcceptPeer` (0x1003b8b0; `new(__FILE__, __LINE__) ServerPlayer` on line 363:
ServerPlayer is 0x810 bytes, GameService.h gains `m_n80C`), `Log` (static, cdecl with the server first:
vsprintf into a 512-byte buffer, then the trace object at +0x50fc's Error or Print), `SetPort` (Master.cpp's
`CGameServer::SetPort`), `Close`, `Dispatch` (two handlers, tail calls), `Reset`, the trivial 0x10039f10 (it
also ends Log: without its annotation sh3match reports Log as running on), and a list template (0x1c header,
eight items, a count; items of 0x134 and 0x1c bytes with `Match` 0x10041b80 and a virtual `Reset`): `Find`
0x10039f20/0x10039f70 and `Clear` 0x10039ff0/0x1003a030, instantiated by explicit instantiations (FITTED).

**The PCH users.**  The MSVCP71 call sites in the controllers are all in FileTransfer.cpp (0x10002e20-0x10005320)
and LobbyRemote.cpp (0x10005350-0x10006bb0); no other controller TU calls an MSVCP71 member, and the library
calls none.  So no further TU shows evidence either way; the PCH users stay the two attested ones.

**The game-service library map (provisional).**  `mp8_gsmap.py` ties library functions together by vftable
membership (ICF-shared slots ignored), shared private .data/.bss items and rarely used .rdata items (literals
and constants are pooled across objects), merges overlapping spans and prints one segment per object
candidate: 1,461 library functions, **51 segments with evidence**, 550 loose segments without any (an object
lower bound each; the ~125 objects of the Rich header are not resolved yet).  Anchors: GameClient.cpp
0x100359e0-0x100381c3 (49 functions, vftable 0x100512e8), GameLobbyLan.cpp 0x10038660-0x10039afe (30),
GameLobbyRemote.cpp from 0x10039c50, GameServer.cpp 0x10039e20-0x1003eaa9 (111; vftables 0x100519e8,
0x100521f4, 0x10052b58), ClientPlayerList.cpp 0x1003f150-0x1004095a (59), ServerPlayer.cpp from 0x100456b0;
a CSimpleCrypt object 0x10040960-0x100413e3; the proxy/NAT objects 0x10028050-0x10029422 ("PROXY") and the
router message tables 0x10026d50- ("SENDTOSERVER").

**Not attempted this pass:** the local pages' large handlers (0x1000ee60, 0x1000f320, 0x1000f610, 0x1000fad0,
0x1000fc40: 4-8 KB frames, the save/replay file sets); the other STUBs of the task list (Download, Process,
NetworkTester's Action/DrawGraph/BeforeRender, Lobby Init, SessionInfo Clear/Pack/Unpack, Client Receive and
OnReceive_PlayerLeft, FileTransfer's four, the recorder's Write, ReadChunk, the writer's Open/SendNetChunk,
the CLobbyRemote constructor) beyond CNTMessage::Serialize (logic written; the original keeps the constant 4 in
ebp and `true` in bl and reloads the error flag per path).

## Ninth pass (2026-11-04): the local pages' handlers, NetworkTester, ServerPlayer, the SDK project

sh3match **523** over `SPLICE_TUS`; the hybrid splices 523 functions (53,645 bytes); the residue stays
**1,165**; `reloc_ballast` stays 3137 (`.reloc` 21,382: no EH-framed function was added or dropped).
Tools: `re/tools/mp9_work.py` (mp8_work for the whole project tree, nested library projects included:
`init`, `reroot`, `run TU [ADDR..]`, `push`, `clean`; scratch `E:\SH3\build\mp9s`; every scratch build.json
gets the live directory and its subdirectories as the last `/I` entries, so the nested headers'
`../../../Kernel/Kernel.h` resolves) and `re/tools/mp9_dump.py TU FILTER` (the disassembly of a TU's code
COMDATs, e.g. an unbound `??_G`).

| TU | MATCH | notes |
|---|---|---|
| `PageModes.cpp` | 25/25 | + the six large handlers and the chunk-time sync (below) |
| `NetworkTester.cpp` | 33/34 | + Action, DrawGraph, BeforeRender; Serialize still STUB |
| `GameService/Source/ServerPlayer.cpp` | 11/11 | + Send, Post, SetName, SetFlag, SetState, Poll, SetInfo, SetStats, the destructor, `??_G` |
| `GameService/Source/GSSelect.cpp` | 6/7 | new object 0x10045aa0-0x10045c40: the select() set (vftable 0x10055140) |
| `GameService/Source/GSNames.cpp` | 4/4 | new object 0x10045c40-0x10045f20: message, destination, disconnect-reason and bandwidth names |
| `GameServiceSDK/GSConfig.cpp` | 4/4 | new project (/GS): the SDK's server list, 0x100100e0-0x1001034b |
| `GameServiceSDK/GSIniFile.cpp` | 2/3 | the next SDK object's first helpers (bounded copy, fatal exit); STUB the section parser 0x100103b0 (register choice) |

**The local pages.**  `CPageModeA::Load` (0x1000ee60) is StartGame's inverse: it converts the `.psc` and one
`.p<n>` per player back to the player settings (the player count from `.nop`; 0 means 1), opens the `.rep`
in the master's reader (IMaster slot 18) and plays it through the recorder (sources reader/0/0), with the ID
manager reset to world 0, machine 0, client.  `CPageModeB::Start` (0x1000f320) loads a saved game (`.sav`,
`.rsf` -> replay.tmp, `.psc`), `Run` (0x1000f610) plays the save to its end through `Sync` (0x1000f230: for
each chunk time of the reader, the three replay objects' SetOffset/SetTime, then the messenger's slot 5),
then continues the game: every object of every world gets `ISaveLoad::ConfigObject(0)` and the writers
(IMaster slots 19, 20) reopen replay.tmp and save.tmp in append mode at the save's time.  `CPageModeC::Save`
(0x1000fad0) starts a new recorded game (both writers with a `Random32` seed); `CPageModeC::Load` (0x1000fc40,
message 0x12f; FITTED name, it saves) writes `.sav`/`.rsf` (writer `SaveAs`), the `.psc`, the objects'
`InstantSave` into the `.isf` and reopens the save file.  Shapes that mattered: the per-player `sprintf` as
two calls in an if/else (cl merges them; one ternary format argument ranks the loop index below the
writer, item 20); the record stores in the order `m_nC, count, m_n8, m_n4`; `CPageModeC::Load`'s
`MsgNet::SIDNet id;` declared right before its loop, after the `goto fail`s (cl only warns, C4533; inside a
block the frame loses a slot); the second `QueryMaster` in `Save` keeps 0 in edi (as the original).
New FITTED views in PageModes.cpp (`ILoadWriterView`, `IReplayReaderView`, `IReplayWriterRunView`,
`IRecorderRunView`, `IMasterRunView`, `IIDManagerWalk`, `SLoadPaths`/`SLoadInfo`); Pages.h only gains the
`Sync` declaration.

**NetworkTester.**  Ctrl+F9 (not F10) toggles the page.  `Action` (0x10009300) scales the messenger's time
by 1/15 to a saw tooth (`n = (int)v; if (v == n) n--; n = n / 2 * 2 + 1; v -= n`), the server posts the two
static messages and `g_nStaticA`/`g_nStaticB` (.data 0x10058124/0x10058128, both 1; `static`: with
external linkage cl does not hoist their loads above the counter stores) static messages of bars 2/3, every
machine 1..100 dynamic ones.  `m_LastVal` is `float[5]` ([4] = the value sent); its copy to [0..3] is a
`for (i = 0; i < 4; i++)` loop that cl unrolls (one fstp, then three reloaded integer copies, as in the
original; four assignments give four fst).  `DrawGraph` (0x100098a0) has seven parameters (values, newest
index, ring size, colour, label, y): max/average over the whole ring, then the bars oldest first.
`BeforeRender` (0x1000a010): the dropped percentage needs the subtraction written twice (`(float)(sent -
recv) / (float)sent * 100.0f`; a `dropped` local reverses the fild order and aligns the frame to 8).

**ServerPlayer.cpp.**  `Send` (reliable: the TCP link; else the UDP socket when the state is 4), `Post` (packs
a message into the 4 KB packet buffer 0x1006c060 with the reliable or the unreliable queue), `Poll` (receive
into the packet buffer, then the fifo; 1 error, 2 closed, 3 fifo full), setters, the destructor (the two
fifos' virtual destructors, EngFree of the buffers; the member destructors are declared out of line).  A
`bool` result compared from an int is written `x == y ? true : false` (`sete al`); `return x == y;` gives
`xor edx,edx; sete dl; mov al,dl` (also in GSSelect).  GameService.h: SPlayerLink/SPlayerTimer/SPlayerQueue
destructors, `SByteFifo` with a virtual destructor, `ServerPlayer::m_b80C` (a bool).

**GSSelect.cpp / GSNames.cpp.**  The two objects between ServerPlayer.cpp and the CRT (no cookie: the
.\Source project).  GSSelect: three 255-entry socket sets filled with winsock's `FD_SET` (its FD_SETSIZE 64
check), the highest descriptor, `select` with the timeout 0x1006d060; GameServer's "Accept" 0x10045c00 is its
`FD_ISSET` test.  STUB (MATCH since the tenth pass: /O2 alone): its `??_G` (0x10045c20) inlines the destructor's vptr store although the destructor
is out of line (0x10045ac0, called by GameServer's destructor 0x1003d7bc); an in-class destructor gives
that `??_G` but no out-of-line copy.  GSNames: four `switch`es of literals; the case order is the order of the
original's case blocks.

**The SDK project.**  `Multiplayer/GameServiceSDK/` (FITTED directory name) with its own build.json
(`/O2 /Ob1 /MD /W3 /GS`) and `GSSdk.h`.  GSConfig.cpp: `GSLoadConfig` (the configuration file object made
with the SDK's `operator new` = LobbyRemote.cpp's `GSAlloc`), `GSGetServer` (the cookie-checked key
builder: `memset` of two 0x81-byte keys, `_snprintf` "RouterIP%d" .. "IRCPort%d"), `GSGetConfigInt` (a
tail jump), `GSUnloadConfig`; all `__stdcall`.  The configuration file class (`CGSIniFile`, ctor
0x10012230, GetString 0x10010f70, GetInt 0x10011030) is a view.

**Attempted, not matched:** `CLobbyRemote::Download` (item 20: `this` edi / handle ebp, the original the
reverse; the order of `m_nState = 1` and an explicit `== 0` test do not flip it), `CReplayWriter::SendNetChunk`
(fwrite's scratch registers; four more forms tried).

## Tenth pass (2026-11-04): the `.\Source` library is /O2 alone; nine library objects; the SDK is a third-party blob

sh3match **652** over `SPLICE_TUS`; the hybrid splices 652 functions (62,875 bytes); the residue stays **1,165**;
`reloc_ballast` stays 3137 (`.reloc` 21,382: no EH-framed function was added or dropped).  Tools:
`re/tools/mp10_work.py` (mp9_work with the scratch `E:\SH3\build\mp10s` and temp `E:\SH3\build\tmp_mp10`) and
`re/tools/mp10_lin.py START END` (linear disassembly split at int3 padding: Ghidra's function list misses the
functions reached only through vftables, e.g. most `??_G`, CGSPlayerList's slot 2 0x10041600, ClientPlayerList's
inline accessors 0x100406a0..0x100406f0).

| TU | MATCH | contents |
|---|---|---|
| `GameService/Source/GSService.cpp` | 12/12 | new object 0x10045f20-0x100461e6: CGSTask (vftable 0x100553bc) and CGSService (a virtual base IGSService with a vtordisp, vftables 0x100553e0/0x100553d0, vbtable 0x100553f8): Configure/Start/Process/Stop check two state flags and call the derived implementation |
| `GameService/Source/GSBitStream.cpp` | 16/16 | new object 0x100381d0-0x10038560: the message stream (read/write buffer, size, position; big-endian helpers 0x10041800..) |
| `GameService/Source/GSMessage.cpp` | 16/16 | new object 0x1003eab0-0x1003f0d0: SByteFifo and `CStaticMessage` (MakeMsg, ReadMsg, WriteMsg: the 12-byte header, checksum xor 0x7ed5, CSimpleCrypt; HexDump, ToString) |
| `GameService/Source/GSPacker.cpp` | 48/48 | new object 0x1003f0d0-0x10040490: the system message packers (Pack/Unpack per message type, a 0x100-byte buffer and the stream at +0x908; the game result with a 0x800-byte buffer) |
| `GameService/Source/GSTimer.cpp` | 6/6 | new object 0x10040490-0x10040650: the high-resolution timer (QueryPerformanceCounter, falls back to the GetTickCount base 0x100422f0) |
| `GameService/Source/ClientPlayerList.cpp` | 13/13 | 0x10040650-0x10040960 (was 1/1): ctor, the inline accessors, Find/GetChecked, dtor, Create (line 30), Destroy, AddNext, `??_EClientPlayer`, `??_G` |
| `GameService/Source/GSTrace.cpp` | 6/6 | new object 0x100413f0-0x10041590: GSLog (_cprintf or printf), the trace object's Print/Error |
| `GameService/Source/GSPlayerList.cpp` | 12/12 | new object 0x10041590-0x100417e0: the player list base (Init/Shutdown/Purge, Add, Remove, IndexOf, Find) |
| `GameService/Source/GSSelect.cpp` | 7/7 | + `??_G` 0x10045c20 (the flag change below) |

**/O2 alone (= /Ob2).**  GSSelect's `??_G` inlines the destructor although the destructor is out of line in the
same TU (ninth pass: STUB).  CGSService's and CGSTask's deleting destructors do the same.  This is /Ob2
auto-inlining: cl 13.10's /O2 includes /Ob2, and the project's explicit `/Ob1` prevented it.  The GameService
build.json now has `/O2 /MD /W3`.  Every matched function of the six `.\Source` objects and the factories is
unchanged under /O2 alone (checked TU by TU in the scratch copy).  The SDK project gives the same results with or
without /Ob1 (GSConfig 4/4, GSIniFile 2/3), so it was left as it was.  The controllers were not re-tested.

**Shapes that mattered.**
* A failure test placed in front of the body.  It has the form `test; je fail; ...; cmp; jle ok; fail: ...; ok:`.
  Two separate `if (..) return false;` give it when both failure blocks are identical, as in CGSService::Start
  and the stream's byte writes.  An inline bounds helper gives it when they are not, as in the stream
  (`CanRead`/`CanWrite`, FITTED) and the unpackers (`CStaticMessage::Is(type, size, dest)`, FITTED).  The
  `A || B` form puts the block last.  Positive `if (hires) {..} return Base::X();` is used for the timer.
* `raw ? 0 : 1` computes `sete`.  The original branches: `if (raw) crypt->Decrypt(.., 0); else crypt->Decrypt(.., 1);`.
  This keeps 0 in ebx in ReadMsg and duplicates the tails in WriteMsg.
* In `CStaticMessage::ToString`, the type is read from the member in each use; a local spills it.
* In `CGSPlayerList::IndexOf`, the `found = i; break;` form keeps -1 in ebp.  `Shutdown` returns `Destroy()`'s
  result (eax is preserved and the zero goes to ecx).
* The packers were generated from the disassembly by a scratch script, then checked.  Two read paths are
  hand-written (`UnpackDisconnectReason`, `UnpackText`), as are the game result's pack and unpack.  The packers
  pass either `m_Stream.GetBuffer()` (the `m_pRead ? m_pRead : m_pWrite` inline) or the buffer itself
  (PlayerData), as the code requires.
* `ClientPlayerList.cpp`: the vftable's accessors are in-class inline virtuals (they are emitted after the
  constructor).  The out-of-line members are compact, which keeps the array new on line 30.  ClientPlayer's
  `??_E` (0x10040820) is this object's COMDAT copy.

**sh3match: vftables learned from exact matches (shared tool, additive).**  The two `??_G` of GSMessage.cpp are
byte-identical apart from their vftable, and the tie-break bound them crosswise.  `resolve_ties` now also takes
the `??_7` targets that exactly matching non-deleting functions encode (a constructor's vptr store).  The edit is
in tools/sh3match.py `known_targets`, and it only adds information to the tie-break.

**The ubi.com SDK as a third-party library (coordinator, this pass).**  The /GS part of the game-service library
is now treated like D3DX, Vorbis, EAX and mpglib.  That part is 0x100100e0-0x10035000 and the late object
0x10046884-0x1004d6e0.  Its bytes stay a FITTED blob of original bytes, and SDK work is not extended.  The
functions already written stay: GSConfig.cpp 4/4, and GSIniFile.cpp 2/3 with the section parser STUB.  The
evidence a genuine SDK .lib would have to agree with:
* **Compiler.**  It is the same cl as the game.  The Rich header has one C++ record, 96/3077 x145 (Utc1310_CPP,
  13.10.3077), shared by the controllers, the `.\Source` objects and the SDK.  The other records are 95/3077 x9,
  15/3077 x7, 93/2179 x6, 93/3077 x15, 1/0 x296 (imports), 90/3077 x1 (the linker) and 105/2067 x3.  The 95
  records (C objects) belong to the CRT start-up and the late code; which objects own them is not resolved.
* **/GS.**  `___security_cookie` (0x10059200) is referenced only at 0x10010000-0x10035000 and
  0x10046000-0x1004a000.  For example, GSGetServer 0x10010130 has a cookie and a 0x11c-byte frame.  The
  `.\Source` objects have none.  There is no /EHsc.
* **Paths and versions.**  The SDK has no `__FILE__` string and no build path.  The image's only `__FILE__`s are
  the six `.\Source\*.cpp` of the game-side wrapper.  There is no SDK version string; the version-related strings
  ("Wrong game version", "UPDATEVERSIONS", "VERSIONLIST", "CHANGEVERSION", "Incorrect version", `[--gsrv] ...
  Version [%s]`) are protocol messages.  "Ubi.Com" (0x1004ecdc) is the GSDownload.ini section name.  The SDK's
  literals include the router message tables ("SENDTOSERVER") and the "PROXY" objects 0x10028050-0x10029422.
* **Linkage.**  It is linked after the controllers and the Kernel/property thunks, and its late object after the
  CRT (the link-model table below).  It calls the application allocators GSAlloc/GSFree (LobbyRemote.cpp
  0x10005350/0x10005370) and no MSVCP71 member.

## Eleventh pass (2026-11-04): eight more `.\Source` objects, the vtordisp thunks, the controllers are /Ob1

sh3match **728** over `SPLICE_TUS`; the hybrid splices 728 functions (66,588 bytes); the residue stays **1,165**;
`reloc_ballast` stays 3137 (`.reloc` 21,382: no EH-framed function was added or dropped).  Tools:
`re/tools/mp11_work.py` (mp9_work with the scratch `E:\SH3\build\mp11s` and temp `E:\SH3\build\tmp_mp11`),
`re/tools/mp11_var.py TU VARIANTS.py ADDR..` (source variants of a function in the scratch copy; `OLD`/`VARIANTS`
as mp3_probe, but never inside `src`) and `re/tools/mp11_flags.py "FLAGS_A" "FLAGS_B" [TU..]` (every controller TU
under two flag sets in the scratch copy; the per-function status changes).

| TU | range | MATCH | contents |
|---|---|---|---|
| `GameService/Source/SimpleCrypt.cpp` | 0x10040960-0x100413e3 | 17/19 | CSimpleCrypt (below), GSRandom, GSChecksum |
| `GameService/Source/GSByteOrder.cpp` | 0x100417e0-0x100418b5 | 8/8 | htons/ntohs wrappers, big-endian Put/Get, two name-copy forwarders |
| `GameService/Source/ClientPlayer.cpp` | 0x100418c0-0x10041ae8 | 5/5 | ClientPlayer: dtor, Copy, Begin, Reset, ctor |
| `GameService/Source/GSItem.cpp` | 0x10041af0-0x10041bdb | 7/7 | CGSItemBase (id, key, 16-byte name): ctor, dtor, Copy, SetName, Match, Clear, `??_G` |
| `GameService/Source/GSString.cpp` | 0x10041be0-0x10041d66 | 10/10 | the string helpers (CopyName, strcmp/strncmp/strcat/sprintf wrappers) |
| `GameService/Source/GSTimerBase.cpp` | 0x10042240-0x1004232d | 10/10 | the millisecond timer CGSTimer (vftable 0x10054de4) and GSTime |
| `GameService/Source/GSLobbySettings.cpp` | 0x10038550-0x10038657 | 7/7 | the settings base (GetType 0xc3b4) and the lobby's settings (0xc3b9) |
| `GameService/Source/GSResult.cpp` | 0x10045450-0x100456a8 | 7/7 | SGameResult: Clear, Copy, Add, Get, Find, ctor, Equals |
| `GameService/Source/GSService.cpp` | | 16/16 | + the four vtordisp thunks |
| `SessionInfo.cpp` | | 8/10 | + `CSessionDesc::Clear` |
| `GameService/Source/GSItem.h` | | | new header of the four helper objects |

**The controllers are `/O2 /Ob1`.**  `mp11_flags.py` on the scratch copy: plain /O2 (= /Ob2) changes no function
from DIFF to MATCH in any of the 13 controller TUs and loses 7 matches: Client.cpp 76 -> 75 (Disconnect
0x10002190), FileTransfer.cpp 76 -> 75 (0x10004f10), Replay.cpp 53 -> 49 (the reader's SerializeString, Close,
GetChunk and the converter's `$E` 0x1004d960, whose constructor call the original keeps out of line) and Pages.cpp
16 -> 15 (0x1000c210).  The other nine TUs are unchanged.  The original keeps those callees out of line, and /Ob2
inlines them.  The live `Multiplayer/build.json` keeps `/O2 /Ob1`.  The `.\Source` library stays `/O2`, as the tenth
pass found.

**The helper range is four objects.**  The `.\Source` objects are /Ob2 compiles, and the range 0x100417e0-0x10041d66
calls its own small functions out of line.  Examples: ClientPlayer's constructor calls CGSItemBase's constructor,
GSCopyName calls CopyName and Match calls GSStrCmp.  Compiled as one TU, cl inlines them, even when the callee is
defined later in the file (cl defers the caller).  So the byte-order helpers, ClientPlayer, CGSItemBase and the
string helpers are separate objects.  0x10041cf0 (`jmp [__imp_strncmp]`) and 0x10041d60 (`jmp [__imp_vsprintf]`)
are wrappers that compile to a tail jump, not import thunks: MSVCR71's thunks are linked after the game libraries
(0x100461e6-).  The same holds for the timer's GetTime (0x10042250, GetTickCount) and Wait (0x100422c0, Sleep).
GSTrace.cpp's and GameServer.cpp's plain `vsprintf` declarations therefore reach GSString.cpp's GSVsprintf.  They
are FITTED views and stay as they are.

**CSimpleCrypt** (0x4c bytes, vftable 0x10054cac; the name and InitScrambleMatrix are attested by its error
texts).  Mix/Unmix is a running xor plus a low-nibble shift, written as `p[i] = (p[i] & 0xf0) | (p[i-1] & 0xf)`.
The xor form `^= (..) & 0xf` makes cl CSE the load.  Scramble/Unscramble permute 8-byte blocks with one of 0x4f1
permutations.  The permutation index list is `s_PermIndex`, 0x100538e8.  The permutation table (0x100698b8) is
built once by `Permute`, a recursive enumeration of the permutations of 8 that move every element by 2..6
positions.  XorA/XorB xor two sets of four key streams; the keys have 37..55 bytes (.rdata 0x10053760-).  Mode 1
works from a saved key position and restores it afterwards.  `Init` (0x100413b0) seeds rand with the time and
builds the table once.  The key tables and the index list are written out from the binary as data.  The table
statics have explicit `= 0` initialisers, so .bss takes the definition order (count, perm, used, table; then
GSRandom's seed and the init flag).  ServerPlayer's `SPlayerQueue` members (GameService.h view) begin with this
class: their ctor, dtor and Reset are the cipher's.  STUB: Scramble 0x10040a70 and Unscramble 0x10040c90.  The
original keeps all eight bytes of the block copy in memory.  cl keeps one in a register, which spills the
parameter slot.  Five forms were tried: tmp at function scope, `unsigned char`, separate loop indices, a source
pointer, and a row pointer.

**Shapes that mattered.**  ClientPlayer::Begin stores the busy flag first, before the other fields.  CGSItemBase::Match
is `GSStrCmp(..) ? false : true` (`neg/sbb al/inc al`).  CGSTimer::Reset uses a `t` local stored to start, then to
last.  CSessionDesc::Clear is `memset(this, 0, 0x21)`: one inline memset over m_n[8] and m_b20, which shares eax
with the `rep stosd` (FITTED form, item 17).  In SGameResult::Equals, an inline `SameCount` helper puts the first
failure block in front of the body (tenth-pass rule).  The entries are read as `m_Entries[i].m_n[k]`; an entry
pointer local moves the base.  The settings base is only a vptr.  The service settings 0x100443a0- (type 0xc3b6;
`??_G` ICF-folded with 0x10038600) derive from it too.

**GSService's vtordisp thunks** (0x10046000 Process, 0x10046010 Stop, 0x10046150 Configure, 0x10046160 Start)
are cl's `$4PPPPPPPM@A@` COMDATs. They are annotated after the `??_G` lines and bind exactly.

**Item 20 attempts.**  `CLobbyRemote::Download`: dummy references give +1 or +2 to the session handle `net`, and
+1 to `this` at the first error store.  None of them flips this/net (the original keeps `this` in ebp and reloads
`net` from its stack slot at the end).  This is a range-shape case (OpenBigFile family), not a count case: STUB
kept.  The other controller STUBs of the task list were not attempted in this pass: StartGame, PollJoining,
PollConnecting, Process, CNTMessage::Serialize, Lobby Init, SessionInfo Pack/Unpack, Client
Receive/OnReceive_PlayerLeft, FileTransfer's four, the recorder's Write, ReadChunk, the writer's Open/SendNetChunk
and the CLobbyRemote ctor.  `SessionInfo Clear` was not an item 20 case (above).

## Twelfth pass (2026-11-04): the `.\Source` range 0x10041d70-0x10044b05, GameLobbyLan, the global timer

sh3match **852** over `SPLICE_TUS`; the hybrid splices 852 functions (76,224 bytes); the residue stays **1,165**;
`reloc_ballast` stays 3137 (`.reloc` 21,382: none of the new functions has an EH frame).  Tools: `re/tools/mp12_work.py`
(mp9_work with the scratch `E:\SH3\build\mp12s` and temp `E:\SH3\build\tmp_mp12`) and `re/tools/mp12_var.py` (mp11_var on
that scratch copy).

| TU | range | MATCH | contents |
|---|---|---|---|
| `GameService/Source/GSLobby.cpp` | 0x10041d70-0x10042233 | 20/20 | the lobby base `CGSLobby` with the virtual base (below) |
| `GameService/Source/GSSession.cpp` | 0x10042330-0x10042a87 | 9/10 | the session record `CGSSession` (0x254 bytes): Copy, Pack, Clear, the player slots |
| `GameService/Source/GSSessionList.cpp` | 0x10042a90-0x10042d57 | 8/9 | `CGSSessionList`: 64 records |
| `GameService/Source/GSConnect.cpp` | 0x10042d60-0x10043097 | 12/12 | `CGSConnectService`: a link service that resolves and connects |
| `GameService/Source/GSLinkMsg.cpp` | 0x100430a0-0x10043460 | 13/15 | `CGSLinkMsg`: the lobby message with typed parameters |
| `GameService/Source/GSLobbyMsgs.cpp` | 0x10043bc0-0x10044297 | 15/15 | `CGSLinkHandler`: message names, builders and readers |
| `GameService/Source/GSLobbyInfo.cpp` | 0x100442a0-0x10044398 | 3/3 | the 0x1d8-byte record (vftable 0x10054f68) |
| `GameService/Source/GSLink.cpp` | 0x100443a0-0x10044b05 | 24/26 | the client link service `CGSLinkService` and its settings (type 0xc3b6) |
| `GameService/Source/GameLobbyLan.cpp` | 0x10038660-0x10038ef7 | 19/19 | the whole LAN lobby (was the factory only) |
| `GameService/Source/GSResult.cpp` | + `.text$yc` | 9/9 | + the global timer 0x1006c048 (XCU 16): `$E` 0x1004dd40, atexit 0x1004de90 |
| `GSService.h`, `GSLink.h`, `GSLobby.h`, `GSSession.h`, `GSLinkMsg.h`, `GameLobbyLan.h` | | | new shared headers |

**The service class (0x100443a0-, GSLink.cpp).**  `CGSLinkService : CGSService` (0x2f6c bytes + the virtual base IGSService
at +0x2f70 with its vtordisp at +0x2f6c; vftables 0x10054f88/0x10054f78, vbtable 0x10054fac): a 4 KB receive fifo
(GSMessage.cpp's SByteFifo), GameServer.cpp's TCP link (+0x1038), a lobby message (+0x1074), a callback (+0x2284:
OnMessage, OnConnected, OnDisconnect), a millisecond timer with the last receive/send times (a keep-alive message every
30 s, a time-out after 120 s), the peer's address string, the two ciphers (SimpleCrypt.cpp's 0x24c-byte queue view) and a
0x820-byte packet buffer.  `CGSService`, `IGSService` and `GSERR_STATE` moved from GSService.cpp to the new `GSService.h`
(GSService.cpp still 16/16).  The settings record (`CGSLinkSettings`, type 0xc3b6: address and port) derives from the
lobby settings' base; its destructor is ICF-folded with 0x10038650 and is defined in GSLink.cpp (not annotated).  Shapes
that mattered: `IsReady` as two separate `if (..) return false;`; `Send` compares `n != m_Link.Send(..)`; Connect's two
separate state tests and `m_nLastRecv = m_nLastSend = Elapsed()`; Dispatch's loop with item 6's `goto top` and a
`CGSLinkMsg *msg` local (FITTED; edi).  STUB: Dispatch 0x100448a0 and KeepAlive 0x10044a70 (97%: a `push edi` placed
before the fifo address load; the scratch registers of the second time test and the failure call).
**The connecting service (GSConnect.cpp).**  A `CGSLinkService` with its own settings, an address resolver (GameServer.cpp's
0x2c-byte object: `Poll(addr, unsigned short port)`; the `unsigned short` parameter gives the `xor eax,eax; mov ax,..`
zero extension) and a pending flag.  The base members are called qualified (`CGSLinkService::DoStop()` is a direct call).
`CGSLinkService::Connect` takes the link to attach (`SPlayerLink *`).
**The lobby base (GSLobby.cpp).**  `CGSLobby : IGSLobby` (`IGSLobby : virtual IGSLobbyCore`, both all pure; the vftable of
IGSLobbyCore is the shared pure one 0x1004fff4): the lobby settings, configured/open/notify flags, the session list, a
name, the high-resolution timer and the callback; the virtual base at +0x95fc.  `CGSHiResTimer`'s base `CGSTimer` is 0x14
bytes; the `__int64` members make the derived timer 8-aligned (a view with `vptr + int[5]` in one class gets MSVC's
padded vfptr and shifts every later member by 8).  `Open` returns 1 on success (`m_bOpen = true; return 1;`).  Start/Stop
are ICF-folded with 0x10009b40 (not annotated).  The session record passed to the callback converts to its data base at
+4 (`p ? p + 4 : 0`): `CGSSession : SGSSessionInfo` with a vptr.
**The session record and list.**  The list calls the record's constructor, destructor, Clear and Copy out of line, so they
are separate objects (in one TU, /Ob2 inlines them).  `Pack(buf, size, write)` returns `(countA + countB) * 0x21 + 0xe1`.
The early `if (m_nCount <= 0) return true;` gives Purge's shared tail; AddPlayer's count test is unsigned.  STUB:
`FindPlayer` 0x10042860 and `CGSSessionList::Find` 0x10042ac0 (the original sinks two pushes below the count test and
preloads the result; seven and six loop forms tried).
**The lobby message and the handler.**  `CGSLinkMsg` (0x1210 bytes): four shorts (id, type 0x65..0x70, parameter count,
value), 256 typed parameters (type, offset, size) and a 2 KB data block; Add/Get of bool, short, int, string (a string
parameter is padded with the 16 bytes at 0x10054e54) and text.  The handler's object (0x10043bc0-) calls the message's small
members out of line: a separate object (GSLobbyMsgs.cpp).  Its members do not use `this`; `Dump` passes the incoming `ecx`
on to `GetName`.  STUB: `Clear` 0x100430b0 (zero/`this` register pair) and `AddString` 0x100432d0 (the original computes
`buf + n` twice).  Not written: the packer 0x10043460, WriteMsg 0x10043820 (with ReadMsg 0x10043a00) and the handler's
virtual 0x10043c90 (large).
**GameLobbyLan.cpp.**  `GameLobbyLan : CGSLobby` (0xa530 bytes + the virtual base): a UDP socket, two seek addresses (ports
0x496f/0x496e), the sender's address, flags, the seek time and id, a 0x20-byte "[SES_SEEK]" packet, a 2 KB receive buffer
("[SES_RPLY]" + time/id + a packed session), a 1 s seek timer and a session record.  The factory keeps line 18: the class is
in the new `GameLobbyLan.h` (included in place of GameService.h, whose old view is no longer used by this TU).  The session
constants 0x10054e00.. (0xe1, 0x21, 0x108, 3000 ms) are read from memory: `extern const` data of another object (FITTED
names).  Shapes that mattered: Seek's single exit and two separate send tests; Receive's `if (n != size) {..} else {..}`;
OnSession's update/players branches with one shared `s->m_n23C = time; return 0;` tail (cl duplicates it), a
`CGSSessionList *list` local (ebp) and `int id = list->m_n8++;` (FITTED forms, item 20).  The `.\Source` reference to the
`__FILE__` stays the factory's.
**The global timer (XCU 16).**  0x1006c048 is a `CGSTimer` that no code uses.  Defined in GSTimerBase.cpp, /Ob2 inlines the
constructor into the `$E` (33 bytes, the original 22); in another object the call stays.  Its `.bss` address (just
before ServerPlayer.cpp's packet buffer 0x1006c060) and its XCU slot (after GameServer.cpp's) put it in GSResult.cpp, the
object linked before ServerPlayer.cpp (FITTED object and name).  Both `$E` functions match.
**`??_E` 0x10046170 (not written).**  An unused inline `delete[]` of the 0x1d8-byte class in GSService.cpp emits no `??_E`
(tested); the record's own object (GSLobbyInfo.cpp, earlier in link order) would win the COMDAT if it emitted one.
Unexplained, as before.
**literal_scan.py** (`multiplayer -j 4`): 46 TUs, 486 literal references, 2 suspects, both a tool false positive: the 'bad cast' literal of the STL's `use_facet<ctype<char>>`/`use_facet<ctype<wchar_t>>` COMDATs that Client.cpp's <string>/<map> headers emit but nothing binds (unbound, not in the image; the same STL case seen in other images).
**Controller STUBs.**  `CReplayWriter::SendNetChunk`: four more forms (locals for the buffer and length in both orders, a
`FILE *` local, swapped fwrite counts: 84-97%) do not give the original's edx/eax/ecx.  The other controller STUBs of the task
list were not attempted in this pass.

## Thirteenth pass (2026-11-04): GameClient, GameLobbyRemote, the lobby message packers

sh3match **949** over `SPLICE_TUS`; the hybrid splices 949 functions (88,528 bytes); the residue stays **1,165**;
`reloc_ballast` stays 3137 (`.reloc` 21,382: none of the new functions has an EH frame).  No TU was added to
`SPLICE_TUS` (the new code is in TUs already listed).  Tools: `re/tools/mp13_work.py` (mp9_work with the scratch
`E:\SH3\build\mp13s` and temp `E:\SH3\build\tmp_mp13`) and `re/tools/mp13_var.py` (mp11_var on that scratch copy).

| TU | range | MATCH | contents |
|---|---|---|---|
| `GameService/Source/GameClient.cpp` | 0x10035660-0x100381c3 | 66/76 | the whole client (was the factory only) |
| `GameService/Source/GameLobbyRemote.cpp` | 0x10038f00-0x10039de9 | 29/29 | the whole ubi.com lobby (was the factory only) |
| `GameService/Source/GSLinkMsg.cpp` | + 0x10043460-0x10043bbf | 15/19 | + the parameter packers; WriteMsg/ReadMsg STUB |
| `GameService/Source/GSLobbyMsgs.cpp` | | 17/17 | + GetSessionNew 0x10043cb0, `??_G` 0x10043c90 |
| `GameClient.h`, `GameLobbyRemote.h`, `GSLobbyInfo.h`, `GSPacker.h` | | | new headers |

**Headers.**  GSLink.h includes GSLinkMsg.h and drops its own `CGSLinkMsg` view (GSLinkMsg.h gains WriteMsg/ReadMsg
and the 0x200-byte `m_Tmp`; `SGSParam::m_nType` is unsigned).  GSLink.h and GSLobby.h both define `CGSSettings` and
`CGSTimer`, now under the guards `GS_CLASS_CGSSETTINGS`/`GS_CLASS_CGSTIMER`, so a TU can include both.  The connecting
service (`CGSConnectService`, `SGSResolver`) moved from GSConnect.cpp to GSLink.h; `SGSAddress::GetPort`,
`SPlayerQueue::Encrypt/Decrypt/Init` added.  `CGSLobbyInfo` moved from GSLobbyInfo.cpp to GSLobbyInfo.h (the includer
declares `CGSItemBase` first).  `CGSPacker` (with `SGameResult`) moved from GSPacker.cpp to GSPacker.h.
`CGSLobby::NotifyJoin` and `IGSLobbyCallback::OnJoin` take `(short, bool)` (OnAuthReply pushes the short and the bool
slots as dwords).  GameService.h: `ClientPlayer` gets its fields (the old blob view), `SPlayerLink`/`SPlayerTimer`
the socket and address members the client calls, `SByteFifo::GetBuffer`.  Every other GameService TU is unchanged.

**GameLobbyRemote.cpp** (`GameLobbyRemote : CGSLobby, IGSLinkCallback`, 0xe880 bytes; vftables 0x100518d0, callback
0x100518c4, vbtable 0x100518f8): a `CGSConnectService` (+0x95fc), a `CGSLinkMsg` (+0xc628), 0xc00 unused bytes, the
handler (+0xe438), a busy flag, the ping time and id, a session record (+0xe448) and the LOBBYSESSIONNEW record
(`CGSLobbyInfo`, +0xe69c).  DoConfigure copies the lobby settings (type 2) into link settings; Start connects through a
loop over the link's pending flag with the busy flag set (OnDisconnect only reports a close when not busy); SetName
sends LOBBYAUTHREQUEST, Refresh LOBBYACTIVATE, DoProcess a LOBBYPING every 5 s; the callback's OnMessage dispatches the
nine lobby messages (case order of the original's blocks) and drops the link when a handler fails.  The handlers update
the session list (OnSessionNew: `(!)Session Update` or `Session New`).  The link's IGSService members are called
virtually (`m_Link.Configure(&s)` on the member object: cl 13.10 does not bind a call into a virtual base statically).
Shapes that mattered: Ping's two separate `if (..) return 0;`; OnPingReply's early returns (the `ebx` push after the
compares); OnSessionNew's `CGSSessionList *list` local (as GameLobbyLan::OnSession; FITTED, item 20) and `int id =
list->m_n8++`.  OnConnected is an empty in-class member (ICF 0x10025290, not annotated).  The WSAStartup helper
0x10039dc0 (`GSStartup`: CSimpleCrypt's Init, then WSAStartup 1.1) is the object's last function.

**GameClient.cpp** (`CGameClient : IGSClient`, 0x78e8 bytes, vftable 0x100512e8 with 30 slots; the class name and the
members ProcessMessage_UDPAddress and Poll_ReadTCPMessages are attested by its log texts).  The vptr comes from an
interface base: in one class the 8-aligned hi-res timer member gives MSVC's padded vfptr and moves every member by 4.
Members: the callback (+4; `IGSClientCallback`, 18 slots: the controller's CClient), the TCP link and the UDP socket,
the server's and the sender's address, a 10000-byte fifo, the own id (+0x2800), a send and a receive `CStaticMessage`
(0x1604 apart: the GSMessage.h view is 0x100 bytes short), the packer (+0x540c), ping/sync/UDP state, 16 clock samples,
the hi-res timer (+0x5d90), the player list (+0x5dd4), three ciphers, a 4 KB packet buffer and a 1 KB test buffer
(filled with 0x47).  Process reads the TCP stream (fifo, `CStaticMessage::ReadMsg`) and up to 20 UDP datagrams (from
the server: the system messages; from players, when direct: the peer messages after an address check), then sends the
clock sync (every 3 s), the UDP connect (1 s), the own UDP addresses and the UDPCK checks (1 s), pings (5 s, server and
peers), runs the bandwidth tests and checks the time-out.  Shapes that mattered: separate `if (..) return ..;` tests
for identical failure blocks (OnUdpCheck, OnUdpReply, OnTestEcho, OnPeerPingReply: the tenth-pass rule); the pings
measure from the member `m_nPingTime`, not the echoed time; `(unsigned int)size > 0x400` in OnTestData (`jl`, then
`ja`).  STUB: Send 0x10035780 (99%), ProcessMessage_UDPAddress, OnServerTime, Connect, SendToPlayer, PollUdpAddress,
PollTests, ProcessPeerMessage, Poll_ReadTCPMessages and the UDP filter 0x10038010 (notes in the source).

**The lobby message packers** (GSLinkMsg.cpp): `GSPackParam` 0x10043460 / `GSUnpackParam` 0x10043640 (cdecl, a byte
switch over the parameter types 0..4 and 0x81) match.  WriteMsg 0x10043820 (99%: the parameter pointer of the second
loop is reloaded into ecx, the original edx; six forms tried) and ReadMsg 0x10043a00 (55%: register allocation) stay
STUB.  ReadMsg calls `IsString` out of line and tests `al`, while IsString (0x10043380) returns an int in eax and
WriteMsg tests the range inline: a hint that the packers and Read/WriteMsg are a separate object with a `bool` view of
IsString (not split: no other evidence).
**The handler** (GSLobbyMsgs.cpp): its only virtual is the destructor (`??_G` 0x10043c90, earlier listed as "the
handler's virtual"); GetSessionNew 0x10043cb0 reads LOBBYSESSIONNEW into the 0x1d8-byte record.

**`??_E` 0x10046170.**  New observation: the record's vftable 0x10054f68 itself references `??_E` (slot 0), and that
vftable lies in GSLobbyInfo.cpp's `.rdata`.  So the TU that emitted the kept vftable saw a vector delete of the class,
yet the kept `??_E` body lies at the end of GSService.cpp's object.  Still unexplained; not written.

**Item 20 / STUB list.**  Not flipped this pass: GSLink Dispatch/KeepAlive, GSSession FindPlayer, GSSessionList Find,
GSLinkMsg Clear (ours moves `this` to edx because the closing `rep stosd` needs ecx; the original keeps `this` in ecx and
the zero in edx) and AddString, SimpleCrypt Scramble/Unscramble and the controller STUBs.
**literal_scan.py** (`multiplayer -j 4`): 46 TUs, 510 literal references, 0 suspects (2 informational, as before).

## Fourteenth pass (2026-11-04): the from-source link; Master's page objects, GSLinkPack.cpp, `??_E` 0x10046170

sh3match **961** over `SPLICE_TUS` (+12); the hybrid splices 961 functions (89,400 bytes); the residue stays **1,165**;
`reloc_ballast` stays 3137 (none of the new functions has an EH frame).  Tools: `re/tools/mp14_work.py` (mp9_work with the
scratch `E:\SH3\build\mp14s` and temp `E:\SH3\build\tmp_mp14`) and `re/tools/mp14_var.py` (mp11_var on that scratch copy,
with the whole status line; `MP14_SHOW=1` prints the differing listing lines).

### The from-source link (layouts/multiplayer_src.py)

`python re/tools/relink.py re/layouts/multiplayer_src.py`; test `re/tests/test_relink_multiplayer_src.py`.  Every game TU is
compiled as written (DIFF and STUB functions included, unwritten functions missing) with its project's build.json, as
sh3match compiles it: the 13 controllers `/O2 /Ob1` (FileTransfer.cpp and LobbyRemote.cpp `/YuStdAfx.h`; the `/Yc` object
StdAfx.obj is linked after the controllers, FITTED place: it has no contributions) and the 32 `.\Source` objects `/O2`.
The SDK TUs (GameServiceSDK/GSConfig.cpp, GSIniFile.cpp) are not compiled here: the blob holds their bytes.

| link input (in order) | contents |
|---|---|
| es_order.obj (es_actblob, FITTED) | no code or data: the import load order (the hybrid's `ref_order`), the phantom-import stubs (the hybrid's `multiplayer_phantoms.json` model, see below), the `.reloc` ballast (2927, tuned to the original's `.reloc` size) |
| mpsrc_alias.obj (FITTED) | weak externals, below |
| the 13 controller TUs (address order), each followed by its mpsrc_fill object | 0x10001000- |
| StdAfx.obj | the PCH object |
| es_sdk.obj (blob, FITTED) | the ubi.com SDK with both import thunk clusters: .text 0x10010060-0x10035660 (Kernel/property thunks, the SDK 0x100100e0-0x100355b8, the MessageNet thunks), `.text$yc` 0x1004d980-0x1004dd20 (the initializer of XCU slot 14, the reserved IPv4 table), .rdata 0x1004fce4-0x100512e8, `.CRT$XCU` slot 14, .data 0x10058130-0x100591e0, .bss 0x1005f988-0x1005facc |
| the 32 `.\Source` TUs (address order, GSLinkPack.cpp after GSLinkMsg.cpp), each followed by its mpsrc_fill object | 0x10035660- |
| mpsrc_fill99.obj | placeholders without an address |
| 94 empty 96/3077 objects | Rich 96/3077 x145 = 45 compiled + 3 blob objects + 3 CRT C++ members + 94 |
| the hybrid's libraries; es_late.lib after msvcrt.lib | es_late.obj: the SDK's late object 0x10046884-0x1004d6e0 (.rdata 0x10055464-, .bss 0x1006d070), as in the hybrid |

**Where the SDK goes.**  The original linked the game service from libraries, so link put the Kernel/property thunks in
front of the SDK and the MessageNet thunks behind it, and the SDK's data between the controllers' and the `.\Source`
objects' data.  The data ranges are where the referencing code changes owner (controller data up to 0x1004fce4: PageModes'
vftable ends there and "IRCPort%d" starts; `.\Source` data from GameClient's vftable 0x100512e8; .data and .bss likewise).
The blob carries the thunk clusters as bytes (`jmp [__imp_X]`).  Until the twenty-seventh pass it could not define the thunk
names as well (LNK2005 with the import members), so the compiled objects got link's own thunks after the last object
(0x126 bytes).  Since then the blobs define them and those import members are DATA imports ("Twenty-seventh pass").

**Names across the blob boundary** (computed at link time; the plan is written to `mpsrc_plan.json` in the output directory).
The names come from the sh3match reports: every annotated function and every relocation target of the MATCH functions;
a DIFF/STUB report's inference only when it is a function start or data (the others are garbage).
* A trial link of the compiled objects with `/FORCE:UNRESOLVED` lists what they leave undefined.  25 of those names lie in the
  SDK and the blob defines them (CGSLobbyLan/CGSLobbyRemote members, GSConfig's functions, the ICF survivor 0x10025290).
* 20 blob references into compiled ranges bind to the name a compiled object defines for that address (GSAlloc/GSFree, the
  game's operator new/delete, CLobbyRemote's vftable `??_7CLobbyRemote@@6BIGSRemoteBase1@@@`, literals).
* 48 names bind by **weak alias** (mpsrc_alias.obj, FITTED device): a view in one TU declares a name the defining TU compiles
  differently for the same original address.  Examples: the factories `CreateGSLobbyLan`/`CreateGSLobbyRemote`/
  `CreateGameClient(IGSClient **)` against GameLobbyLan's/GameLobbyRemote's/GameClient's own; `SPlayerQueue::*` (ServerPlayer's
  view) against `CSimpleCrypt::*`; `STraceLog::Print` returning void against bool; `CGSBitStream::WriteInt(int)` against
  `(unsigned int)`; and two bodies ICF folded in the original (`??1CSession`, `??1CPageRecord`... = 0x100085e0).  Each alias
  marks a view to unify with its definition (open item).
* 85 **placeholders** (mpsrc_fill*.obj, FITTED, no `@comp.id`): what is still undefined.  Code: a `ret` stub padded with int3
  to the original function's size, placed after the TU whose range holds the address: the unwritten `.\Source` code of
  0x1003b9f0-0x1003eab0 (the socket/address/resolver classes SPlayerLink/SGSSocket/SGSAddr/SGSResolver/SPlayerTimer, CGameServer's
  constructor 0x1003c9b0, Create, Disconnect) and 0x10044b10-0x10045450 (the registry, the player table).  Data: the original
  bytes or zeros up to the next named address (`g_GSRegistry`, `g_bGSConsole`, `g_GSPacket`, `g_GSSelectTimeout`, the
  session constants `g_nGSSession*`).  Names without an address (Client.cpp's `vfNN` slot placeholders, `CGSDownload::
  GetInterface`, ...) get 16-byte stubs after the last TU.
* **Phantoms.**  The compiled objects refer to 3 exports the original never imports outside MSVCP71 (Kernel 1, MSVCR71 2) plus
  52 MSVCP71 ones (the `<string>`/`<map>` locale COMDATs of Client.obj and StdAfx.obj that /OPT:REF drops; literal_scan's
  `bad cast` note).  Link loads them in pass 1, so they count in Rich Import0 like the original's discarded callers: as many
  fitted phantoms of the same DLL are dropped (Kernel 1, MSVCP71 1; MSVCR71's two named OLDNAMES phantoms stay for the
  105/2067 records).  Import0 is 380 against 296: MSVCP71 has only one fitted phantom to give.

**Result.**  360,448 bytes against 393,216; residue **374,780**.  `.text` 0x46a0a against 0x4ce9a, `.rdata` 0x7560 against
0x96b6, `.data` 0x1781c against 0x15084 (the data placeholders' sizes overestimate), `.reloc` 0x5386 (ballast).
Holds: the section names, every Rich record but Import0 (105/2067 x3, 95/3077 x9, 15/3077 x7, 93/2179 x6, 93/3077 x15,
96/3077 x145, 90/3077 x1), the import DLL order, every import (name, hint) is one of the original's except
`Kernel!?IsKindOf@sRuntimeClass@@UAE_NI@Z` (the shared Kernel.h declares sRuntimeClass::IsKindOf, so the runtime classes'
`CRuntimeProps::IsKindOf(id)` binds there; the original's binds to `sAutoList::IsKindOf`: a shared-header difference that
sh3match does not see, open item).  Bounded: Import0 <= 380; `.CRT$XCU` 13 of 16 slots (3/4 are not identified, 15 belongs to
the unwritten object of 0x10044b10-).  Missing imports (their users are STUBs or unwritten): Kernel `RandomSeed`, WS2_32
`accept`/`gethostname`/`listen`/`shutdown`, MessageNet `GetMessageDest`/`SetCrtWorldAsLocalMachine`, six FileManager save/load
functions, MSVCR71 `fseek`/`ftell`.

**How the STUBs and the unwritten code show.**  The residue is positional: every byte after the first size difference moves.
* 37 functions of the compiled TUs are STUB/DIFF (compiled as written): GameClient 10, Replay 4, FileTransfer 4, Client 2,
  LobbyRemote 2, PageNetSession 2, SessionInfo 2, SimpleCrypt 2, GSLink 2, GSLinkMsg 2, Pages 1, NetworkTester 1, LobbyLan 1,
  Lobby 1 (DIFF), GSLinkPack 1.  Most are near the original's size (register or scheduling misses), but the STUB bodies of
  FileTransfer's Serialize/SendFile and Replay's Write are a few bytes where the original has hundreds.
* About 98 functions (14,279 bytes) of the `.\Source` library are not written (the two gaps above); only the referenced ones
  get placeholders.
* /OPT:REF drops written code that only unwritten code reaches: the server side (GameServer.cpp 10/11, ServerPlayer.cpp
  11/11, GSSelect.cpp 7/7, GSTrace.cpp 5/6, GSNames.cpp 4/4, GSResult.cpp 6/9, GSPacker.cpp 11/48 annotated functions; their
  entry is CGameServer's unwritten constructor), CGSItemBase's Match/Clear, GSHtons/GSNtohs: 7,478 bytes in all
  (`mpsrc_plan.json` and the link map show which).
* The `.text` deficit (0x6490 bytes) is the unwritten and dropped `.\Source` code and the shorter STUBs, less the link's
  own import thunks for the compiled code after the last object.  The controllers are nearly complete (Master's page objects
  keep the page classes alive, below).

### Master's page objects (XCU 5-8)

The four page objects 0x1005b890, 0x1005f8fc, 0x1005f90c, 0x1005f91c (dynamic initializers 0x1004d800-0x1004d860, atexit
thunks 0x1004ddc0-0x1004ddf0) are now defined in Master.cpp (58/58, was 50/50): `CPageNetSession` (ctor 0x1000c540, 0x406c
bytes), `CPageModeA` (0x1000ee40), `CPageModeC` (0x1000fa60), `CPageModeB` (0x1000f1d0, 0x14 bytes).  The views have
out-of-line constructors and virtual destructors (the view's `CPageBase` needs its own virtual destructor: with a vptr only in
the derived view the base subobject moves to +4 and `Activate`/`SetSession` get `this + 4`).  The dynamic objects' `.bss`
order is the reverse of the walk order (clorder.py): the names `g_PageModeAObj`, `g_PageModeCObj`, `g_PageModeBMain` and
`g_MasterClassData` (was `g_MasterClass`) are a `clorder.solve` choice (FITTED).  Without the objects the from-source link had
no reference to the page constructors, and /OPT:REF dropped PageModes.cpp, most of PageNetSession.cpp and Pages.cpp.

### GSLinkPack.cpp (the lobby message's wire format)

The packers and Write/ReadMsg (0x10043460-0x10043bbf) are a separate object, `GSLinkPack.cpp` (FITTED name): ReadMsg calls
Clear, AddParam and IsString out of line, which GSLinkMsg.cpp's /Ob2 object would inline.  `CGSLinkMsg::IsString` returns a
**bool**: `return type > 0x80 && type < 0x100;` compiles to the original's `mov eax, 1` / `xor eax, eax`, and ReadMsg tests
`al`.  ReadMsg MATCH (was 55%).  WriteMsg stays STUB (99%: the second loop's parameter pointer in ecx, the original edx;
five more forms tried: direct field arguments, a source pointer, short locals, array forms).

### The search loops (GSSession FindPlayer, GSSessionList Find)

Both MATCH with a **result local set before a `break`**: `CGSSession *r = 0; for (..) if (..) { r = &m_Sessions[i]; break; }
return r;` (FindPlayer: `int r = -1;`).  cl preloads the result in eax and sinks the pushes of the loop's registers below the
count test, as the original does; `return &m_Sessions[i];` inside the loop (the previous thirteen forms) does not.

### `??_E` 0x10046170 explained

GSLobbyInfo.cpp emits the record's vftable with `??_E` only as a **weak alias of its `??_G`** (our compile: the map shows
`??_E` and `??_G` at one address).  A `new CGSLobbyInfo[n]` in a TU emits the **strong** `??_E` (the full vector deleting
destructor with the element loop), which replaces the weak alias wherever it is linked.  So GSService.cpp's object had an array
new of the record in a function that /OPT:REF dropped (unreferenced), and only its `??_E` COMDAT stayed, referenced through
the vftable: at the end of the object, after the vtordisp thunks.  `GSNewLobbyInfos(int n) { return new CGSLobbyInfo[n]; }`
(FITTED name and form) in GSService.cpp gives `??_ECGSLobbyInfo@@UAEPAXI@Z` MATCH (GSService.cpp 17/17).  A `delete[]`
alone does not: it calls `??_E` through the vftable; nor does an unused inline function (twelfth pass).

### STUBs not flipped

GameClient's ten (Send: `cmp eax, edi` operand order, six forms; ProcessUdpMessage: the original returns 0 with `xor eax, eax`
in a `short` function, five forms), GSLinkMsg Clear (five forms) and AddString, GSLink Dispatch/KeepAlive (the `push edi`
scheduling, item 2 territory; five forms), SimpleCrypt Scramble/Unscramble and the controller STUBs (Lobby Init: the
`SetCallback(this)` scratch registers, five forms).

## Fifteenth pass (2026-11-04): the socket and address objects, the session registry, CGameServer's constructor

sh3match **1021** over `SPLICE_TUS` (+60); the hybrid splices 1021 functions; the residue stays **1,165**;
`reloc_ballast` stays 3137 (no new function has an EH frame).  Three new `.\Source` objects are in `SPLICE_TUS` and in the
from-source `SOURCE` list.  Tools: `re/tools/mp15_work.py`/`mp15_var.py` (mp14's on the scratch `E:\SH3\build\mp15s`, temp
`E:\SH3\build\tmp_mp15`), `mp15_all.py` (sh3match of every scratch TU against the live reports, in parallel) and
`mp15_src.py` (the from-source link of the live tree or, `--scratch`, of the scratch copy, with a one-screen summary).

| TU | range | MATCH | contents |
|---|---|---|---|
| `GameService/Source/GSSocket.cpp` (new) | 0x1003de20-0x1003e51e | 16/20 | `CGSSocket` (0x3c bytes, vftable 0x10053454): a TCP/UDP winsock descriptor, a connected flag, the peer's address |
| `GameService/Source/GSAddress.cpp` (new) | 0x1003e530-0x1003eaa7 | 12/19 | `CGSAddress` (0x2c bytes, vftable 0x1005351c): the sockaddr record, its dotted text, the port; resolve/lookup |
| `GameService/Source/GSRegistry.cpp` (new) | 0x10044b10-0x10045446 | 25/28 | the LAN session registry `CGSRegistry` (`g_GSRegistry`, XCU 15), the id map `CGSIdMap`, the player table `CGSPlayerTable` |
| `GameService/Source/GameServer.cpp` | + 0x1003c9b0, 0x1003d750, the list template | 17/22 | `CGameServer` (was the `GameServer` view): the full member layout, the constructor and destructor (STUB) |
| `GameService/Source/GameClient.cpp` | | 67/76 | +1 (Connect: the socket's real `SetOption(int, bool)`) |
| `GSSocket.h`, `GSTimerBase.h` (new) | | | the socket/address classes; `CGSTimer` out of GSLobby.h/GSLink.h |

**The socket and the address.**  Two objects: the socket's constructor calls the address's constructor out of line, and the
address's Reset is inlined into Set/SetBroadcast/Lookup (/Ob2 inside one object).  0x1003e020 is the socket's `GetError`, a
`return WSAGetLastError();` tail call (`jmp [__imp_WSAGetLastError]`), not an import thunk.  The address copies 0x14 bytes
(five dwords) for a sockaddr: `SGSInAddr` (FITTED: a sockaddr_in and one more int).  Shapes that mattered: Reset through a
`SGSInAddr *a = &m_Addr` local (the stores go through the memset's pointer register); ParseIp/Resolve with two separate
`if (..) return 0;` tests; Accept with the success path nested (`if (to) { .. if (s != INVALID_SOCKET) { ..; return true; } }
return false;`) and `len` declared after the tests (cl puts it in the dead `to` argument slot, as the original); SetBuffers
takes (send, recv) (SO_SNDBUF 0x1001 first); IsPending/Listen/SetOption `? true : false`; SendTo/RecvFrom with an `int n = -1` result
local.  STUB (GSAddress): Format and its inlined copies in Set/SetFrom/SetBroadcast/GetLocalIpString (the original reloads
the ip argument for the low bytes; eight byte-extraction forms tried), GetLocalIp, Lookup; (GSSocket) Recv/Send (the
original saves every register at entry and merges the `return -1` into `return n`), RecvFrom's twin, GetLocal (block
order).
**One class for every view.**  `CGSSocket`/`CGSAddress` replace the views SPlayerLink, SPlayerTimer, SGSSocket, SGSAddr,
SGSAddress, SGSResolver, SGSUdpSocket and SPeerLink in GameService.h, GSLink.h, GSItem.h, GameLobbyLan.h, GameClient.*,
GameServer.cpp and ServerPlayer.cpp (GSSelect.cpp's SGSSocketView too); the members keep their addresses but take the real
names (Resolve 0x1003e5c0 -> ParseIp, SetMode -> SetOption, SGSAddr::SetPort 0x1003e830 -> SetBroadcast, SPlayerLink::Listen
-> Open, Accept(resolver) -> Connect, SGSResolver::Poll -> Lookup, SPeerLink::MoveTo -> Accept, SGSSocket::Init -> the
address's Set).  Every TU kept its MATCH count.
**The registry** (0x9db8 bytes, vftable 0x10055094): a UDP socket bound to port 0x496f, 64 session records, a 2 KB buffer,
a timer.  Receive answers up to ten "[SES_SEEK]" packets per call with one "[SES_RPLY]" packet per session (GameLobbyLan.cpp's
counterpart); Add/Remove/Update keep the records by name.  `g_GSRegistry` is its global: XCU slot 15 (`$E` 0x1004dd20, atexit
thunk 0x1004de80, both MATCH; the constructor 0x10044e50 stays out of line).  GameServer.cpp's `Close` calls its `Poll`
0x100450c0.  The id map (0x104 bytes) is 256 flags (`IsUsed`); the player table (0x2c bytes) holds eight ServerPlayer
pointers and hands out "ID:%d" names (`Add`, `Find` by id or name, `MakeName` with "_%d" suffixes, `Purge`).  Shapes: Add's two
separate tests, `Find`'s `ServerPlayer *p` local, the id map's byte loop (`rep stosd`).  STUB: Receive, MakeName (the
duplicated `CopyName` tail), Purge (eax/edx swapped).
**CGameServer** (0x5c70 bytes, vftable 0x10052b58, 18 slots: the destructor, Init 0x1003c2e0, Stop 0x1003d1b0, Close,
Dispatch, ten empty callbacks (ICF 0x100092f0/0x10025290/0x10006d20, inline empty bodies), Accepts, Shutdown 0x1003ddb0,
SetInfo 0x1003c3b0).  Members from the constructor and destructor: the two item lists (+0x30, +0x9f0), the hi-res timer
(+0xaf8), the bind address text (+0xb30, "0.0.0.0"), the port (+0xb40, 0x4970), three addresses, the TCP listener and the UDP
socket (+0xbc8, +0xc04), the select set (+0xc40), the player table (+0x1850), two CStaticMessage (+0x1880, +0x2e84: 0x1604
bytes each), the packer, a session record, the id map, the trace log (+0x50fc) and a cipher.  The members' classes are views
with the defining objects' names and sizes (CGSItemBase, SGameResult, CGSHiResTimer, CGSSelect, CGSPlayerTable,
CStaticMessage, CGSPacker, CGSSession, CGSIdMap, STraceLog, CSimpleCrypt).  The list template derives from CGSItemBase; its
Release (slot 1) clears the list; `CGSItemBig` holds an SGameResult and two flags.  TGSList<CGSItem>'s Find is instantiated
alone (`template int TGSList<CGSItem>::Find(..)`): with the whole class instantiated the constructor is emitted out of line.
STUB: the constructor (the original inlines TGSList<CGSItem>'s constructor, ours calls it), the destructor, the lists'
destructors and CGSItemBig's `??_G`.
**From-source effect.**  85 placeholders -> 30, 48 aliases -> 44 (the socket/address/registry/select/trace/list views), XCU
slots 13 -> 14, .data 0x1781c -> 0x15064 (the registry's placeholder was oversized), `.reloc` ballast 2927 -> 2801.  The
residue is positional and rose from 374,780 to 375,608 (the image is one page longer and every byte after the first shift
moves; RESIDUE_MAX 375,650).  The constructor alone does not bring the server code back: AcceptPeer, ServerPlayer and the
others are reached only from Init/Shutdown/Create and the ~30 unwritten members of 0x1003a0e0-0x1003b830 and
0x1003b9f0-0x1003de1x.
**Import0 (380).**  The 52 MSVCP71 phantoms come from `<string>`'s explicit instantiations `template _CRTIMP2 ...
operator>>/operator<</getline(..)` (char and unsigned short), whose COMDATs StdAfx.obj (the /Yc object) and Client.obj emit and
/OPT:REF drops (they pull locale, ctype, _Lockit, the stream buffers).  `<xstring>` has only the class instantiations.
Client.cpp compiles to the same 76/78 with `<xstring>` and Import0 drops to 377; StdAfx.h with `<xstring>` loses two matches
(FileTransfer, LobbyRemote).  Not applied: no evidence for either include, and the hybrid's phantom model gives MSVCP71 only
one phantom, so the original's discarded callers may well have been these.
**`sRuntimeClass::IsKindOf` (tried, reverted).**  An opt-in `KERNEL_CLIENT_RTC_INHERIT_ISKINDOF` in Kernel.h's client view
(sRuntimeClass without its IsKindOf declaration, so `CRuntimeProps::IsKindOf(id)` binds the inherited `sAutoList::IsKindOf`)
removes the from-source link's one extra import with no MATCH change.  But making room for the `#ifndef`/`#endif` moves the
declarations of the block by one or two lines, and that alone (macro off) moves SimData's PCH-sensitive layout from 86,990 to
99,487 (header_guard; reverted: 86,990).  A form that keeps every token on its line needs a macro definition in the PCH, which
changes its volume too.  Not applied; Kernel.h is unchanged.

**XCU 3/4.**  `$E` 0x1004d7e0/0x1004d7f0 only register empty atexit thunks (0x1004dda0, 0x1004ddb0: `ret`): two globals with
no constructor code and an empty user destructor, in an object linked between Client.obj and Master.obj (FileTransfer,
LobbyRemote, LobbyLan or Lobby).  Two PCH users (FileTransfer.cpp, LobbyRemote.cpp) fit a header-level static; not identified.
(Identified in the twenty-eighth pass: the ping streams of LobbyRemote.cpp and LobbyLan.cpp.)

## Sixteenth pass (2026-11-04): the IsKindOf import, the server side back in the from-source link, view aliases

sh3match **1037** over `SPLICE_TUS` (+16, all GameServer.cpp); the hybrid splices 1037 functions; the residue stays **1,165**;
`reloc_ballast` stays 3137 (no new function has an EH frame).  Tools: `re/tools/mp16_tools.py work|all|var|src` (the mp15 tools
on the scratch `E:\SH3\build\mp16s`, temp `E:\SH3\build\tmp_mp16`) and `re/tools/mp16_pad.py` (keeps a `__LINE__` anchor on its
line by growing or shrinking a run of blank padding lines).

**`sRuntimeClass::IsKindOf` (fixed, source-local).**  Master.cpp, NetworkMonitor.cpp and NetworkTester.cpp wrote the runtime
classes' `IsKindOf` as `classID == X || CRuntimeProps::IsKindOf(classID)`, which binds to the shared Kernel.h's
`sRuntimeClass::IsKindOf` import.  The original imports `sAutoList::IsKindOf`, which is what Client.cpp's runtime class already
calls: `|| sAutoList::IsKindOf(classID)` (same line, no Kernel.h edit, no guard run needed).  No MATCH changes; the
from-source link has no extra import left (`IMPORTS_EXTRA` is empty in test_relink_multiplayer_src.py).

**The server side.**  CGameServer's vftable slot 16 (0x1003ddb0, was named `Shutdown`) is the server's per-frame `Process`:
the timer reading, then CheckTimeout, SelectSockets, AcceptPeer, ReadPlayers, CheckPlayers, ReadTcpMessages, ChooseMaster,
ReadUdpMessages, SendLockState, CheckResults.  With the constructor's vftable linked, Process brings AcceptPeer and with it
ServerPlayer.cpp, GSSelect.cpp etc. back into the from-source link (WS2_32 `accept` is imported again).  Written (MATCH
unless noted): Process, Init 0x1003c2e0 (`(bool retry, bool registered)`), Stop 0x1003d1b0, SetInfo 0x1003c3b0 (returns
void; SetMaster inlined with id 0), Open 0x1003a0e0, CloseSockets 0x1003a240, SendToPlayer 0x1003a280, SendToOthers
0x1003a320, SendToAll 0x1003a3e0, SelectSockets 0x1003a630, LockSession 0x1003a6b0, SetMaster 0x1003ad10, DropPlayer
0x1003af90, DisconnectAll 0x1003b9f0, SendLockState 0x1003bb30, DestroySession 0x1003c490; STUB: ChooseMaster 0x1003ae70 (ours
tail-merges the two found branches and CSEs the constant 3), CheckTimeout 0x1003b830 (the original materialises `m_n220 != 0`
with `setne cl`/`test cl, cl`; eight forms including inline predicates fold identically), ReadPlayers 0x1003ba80 (96%: the
scratch registers of the three `lea`s; switch, if-chain and case-order forms tried).  Shapes that mattered: `vf06(unsigned
short)` and `vf10(bool)` (the original passes the argument unextended), SetMaster's `bool changed = false; if (GSStrCmp(..))
changed = true;`, `SendToPlayer(unsigned int, ..)` called with `(unsigned short)m_n8`, `bool g = m_n20 == 0;`, SendToOthers'
found branch first.  The views of the members' classes moved to the new `GameServer.h` (FITTED) so that line 363 keeps its
`__LINE__` (the padding before it ran out).
**View aliases (44 -> 32).**  Signature fixes in the views, each checked TU by TU (no MATCH change): Client.cpp's
`CGSBitStream::ReadInt/WriteInt(unsigned int)` and `short ReleaseGameClient`; GameClient.cpp's factory takes `IGSClient **`;
GameService.h's `CopyName(char *, const char *, int)`; GSMessage.h's `int GSSprintf`; Lobby.cpp's `CGSLobbySettings::Set(int,
const char *)`, `short CSession::Set` and `ReleaseGameLobbyLan(void *)` (was `ReleaseGSLobby`); Master.cpp's `bool SetPort`;
GSBitStream.h's helpers are GSItem.h's `GSCopyName`/`GSCopyNameZ`; GameServer.cpp includes `<winsock2.h>` like GSAddress.cpp
and Master.cpp, so both `SetPort`s are windows.h's `SetPortA` on every side.
**From-source effect.**  See the test constants: residue 375,608 -> 373,123 (RESIDUE_MAX 373,150), 364,544 -> 372,736
bytes, placeholders 30 (the new callees replace the vftable-slot ones), aliases 44 -> 32, `.reloc` ballast 2801 -> 2744.
Import0 stays 380 (the `<string>` locale COMDATs; not changed, see the fifteenth pass).

## Seventeenth pass (2026-11-04): gap2 annotations, the server's message dispatch and handlers

sh3match **1065** over `SPLICE_TUS` (+28: GameServer.cpp +27, FileTransfer.cpp +1); the hybrid splices 1065 functions; the
residue stays **1,165**; `reloc_ballast` stays 3137 (no new function has an EH frame).  Tools: `re/tools/mp17_tools.py
work|all|var|src` (the mp16 tools on the scratch `E:\SH3\build\mp17s`, temp `E:\SH3\build\tmp_mp17`).

**gap2_unannot.py.**  Over every Multiplayer TU it finds one exact, unclaimed match: FileTransfer.cpp's `_$E2` = 0x1004dd70, the
atexit destructor thunk of `CFileMessage::s_creator` (MATCH; the dynamic initializer 0x1004d7c0 was already annotated).  The
other hits are the empty interface constructors that all fold to 0x1000be70 (ICF, ambiguous: not annotated).

**GameServer.cpp (60/70).**  The message dispatch `HandleMessage` 0x1003d950 (the sender check, the "[---msg] ->" trace, a jump
table on the type: REGISTER 0xfa, SERVERTIME 0xf0, LOCKSESSION 0xdb, SESSIONINFO 0xda, KICK 0xd9, SERVERPING 0xdd, PLAYERDATA 0xd8,
UDPADDRESS 0xd4, STARTGAME 0xd7, GAMERESULT 0xcf, 0xcc (player connection info), anything else forwarded) and, MATCH:
* ReadTcpMessages 0x1003dca0 (the receive fifo at +0xa8, `ReadMsg(.., true, &p->m_QueueB)` until it returns <= 0);
* the handlers OnServerTime 0x1003c0a0, OnLockSession 0x1003c130, OnKick 0x1003c4e0, OnServerPing 0x1003c5b0, OnPlayerData
  0x1003d380, OnStartGame 0x1003d420, OnConnectionInfo 0x1003c810, OnForward 0x1003c1e0, OnUdpConnect 0x1003bf90, OnGameResult
  0x1003d820 (unpack, "BOO: Player(%s:%d) is not registered", the master check, then the action);
* the actions SendServerTime 0x1003ab80, RequestLock 0x1003abf0, Kick 0x1003b260, SendServerPing 0x1003b2f0, SetPlayerData
  0x1003b600, SetConnectionInfo 0x1003b6c0, StartGame 0x1003c640 (with the inlined game-state names), SetSessionInfo 0x1003b350,
  UdpReady 0x1003aac0, Route 0x1003ac30 (the forwarded message's destination: ALL, OTHERS, ONE, ALLPLAYERS, OTHERPLAYERS,
  ALLSPECTATORS) with SendToOtherPlayers 0x1003a460, SendToPlayers 0x1003a530, SendToSpectators 0x1003a5b0;
* Disconnect 0x1003aff0 (returns bool), `TGSList<CGSItemBig>::Add` 0x1003b7b0 (with an inline `CGSItemBig::Clear`).
STUB: ReadUdpMessages 0x1003db20 (24%: the original keeps both flags as stack bytes initialised from `bl = 1` and returns `bl`
on the early exit; ours folds them: `ok = false; more = false;` and `break` forms tried), OnSessionInfo 0x1003d250 (71%: cl
cross-jumps the not-master tail into the BOO tail; the original merges the final `return false` with the BOO tail; three
nestings tried).
Shapes that mattered:
* the forwarded message is passed as a **base subobject at +4**: `Accepts`, the handlers' slot 11 and `Route` take the message
  header (`msg ? msg + 4 : 0` in the original), so GameServer.h's CStaticMessage view derives from `SGSMsgHeader` (FITTED);
* `short -> unsigned short` arguments are pushed as `xor r, r; mov r16, [..]` (vf07, OnUdpReady, SendServerTime's id), while
  `(unsigned short)` casts to an int parameter give `movzx`;
* a cached loop bound in StartGame (`int n = m_Players.m_nCount;` gives the original's down-counter);
* an `unsigned short id = p->m_nId;` local in OnPlayerData (the id is extended before the pushes); `unsigned int now =
  m_Timer.Elapsed();` before the pack in SendServerTime; `msg->m_nId != (unsigned short)p->m_nId` (a 16-bit compare);
* `if (p) {..; return true;} return false;` in Disconnect (block order).
Strings to watch: "[--gsrv]    Info: %s\n" (four spaces), "Master options are limited\n" (no period).
**Still unwritten** (address placeholders in the from-source link): CheckPlayers 0x1003cb10, CheckResults 0x1003bbb0, Create
0x1003b060, OnRegister 0x1003ceb0, OnUdpAddress 0x1003b410, SetGameResult 0x1003d4c0, 0x1003a730 (898 bytes).
**From-source effect.**  .text 0x4991a -> 0x4b95a; 385,024 bytes (was 372,736); residue 373,123 -> 371,436 (RESIDUE_MAX 371,450);
placeholders 30 -> 29; aliases 32 -> 33 (+ `~SGameResult`, the ICF-folded empty destructor 0x100085e0, genuine); `.reloc`
ballast 2744 -> 2635 (the new code's relocations).  The new members are appended at the end of GameServer.cpp (sh3match notes 18
functions emitted before a lower-addressed one): an address-ordered source would lower the positional residue further.

## Eighteenth pass (2026-11-04): GameServer.cpp in address order, its last members, the constructor and destructor

sh3match **1076** over `SPLICE_TUS` (+11, all GameServer.cpp, now 71/77); the hybrid splices 1076 functions; the residue
stays **1,165**; `reloc_ballast` stays 3137 (no new EH frame).  Tools: `re/tools/mp18_tools.py work|all|var|src` (the mp17
tools on the scratch `E:\SH3\build\mp18s`, temp `E:\SH3\build\tmp_mp18`), `mp18_order.py` (the original functions of a range
next to a TU's annotations and its emission rank: `REPORT.json LO HI [OBJ]`), `mp18_diff.py` (the differing listing lines
of scratch functions without the relocation noise).

**Address order and line 363.**  Every function from 0x10039df0 to AcceptPeer 0x1003b8b0 (~650 lines) cannot sit before line
363, so AcceptPeer is *deferred* (it calls Disconnect, defined later) and the source is laid out as
`[A: Dispatch, Close, SetPort, Log] [padding] [AcceptPeer @363] [H: 0x1003b9f0..0x1003ddb0] [B: 0x10039f10..0x1003b830]`, each
part in address order.  A and B compile in place (every TU callee of a B function is earlier in B); every H function calls a
B function or an earlier H function, so H is deferred and the end phase emits AcceptPeer, then H, in IL order
(cl-emission-order.md).  `mp18_order.py` / sh3match: 18 out-of-order notes -> 5 (Dispatch, the two `Release` in-class
bodies, AcceptPeer's neighbour, the Big list's constructor, which waits for the item destructors).  The list members the
server calls out of line (`Find`/`Clear` of both lists, the Big list's constructor and `Add`) are **explicit
specializations** (FITTED): template instances go to the end of the object, and Reset/Create (in place in the original)
would wait for them.
**Written** (MATCH unless noted): 0x1003a730 `RegisterPlayer(unsigned short)` (FITTED name: the registration's second half,
called by OnRegister's accept case: RegisterPlayer2/NewPlayer/UdpAddress/NewMaster/SessionInfo/StartGame packets, the
session's AddPlayer, slot 5 and the handlers' slot 1), Create 0x1003b060 (11 arguments; Master.cpp's view now declares the
same `bool`/`unsigned short` parameters, no alias), OnUdpAddress 0x1003b410 (the P/E/I address log), CheckResults 0x1003bbb0,
OnRegister 0x1003ceb0, SetGameResult 0x1003d4c0; STUB CheckPlayers 0x1003cb10 (all but the `m_n220 != 0` test, which the
original materialises with `setne cl`/`test cl, cl` as in CheckTimeout; twelve forms tried, `(x != 0) & 1` and
`(bool)(x != 0) & (bool)1` come closest with `test cl, 1`).
**Flipped:** the constructor 0x1003c9b0, the destructor 0x1003d750, both list destructors 0x1003c8e0/0x1003c930, the item's
`??_G` 0x10039fc0 and both list `??_G`.
Shapes that mattered:
* `typedef CGSItemBase CGSItem` (the plain list stores the base class itself: no vptr store per item) and an inline
  `__forceinline` list constructor with the Big list's specialization `__declspec(noinline)`: the server's constructor inlines
  the plain list's constructor and calls the Big one;
* `__declspec(noinline) virtual ~TGSList() { Clear(); }` and a user-declared `~CGSItemBig() {}` (the vptr store per item);
* CheckResults' four result reports are one `__forceinline` helper `ReportResult(r)` (FITTED) with
  `char *info = .., *name = ..; int end = m_n2C, start = m_n28;` (that declaration order gives the original's
  edi/ebx/ebp and the spilled start);
* OnUdpAddress: `CGSAddress *in = &p->m_TimerB, *ex = &p->m_TimerA` pointer locals and an `unsigned short pid` local read
  before the log's GetString calls; OnRegister: an `unsigned short id` local for RegisterPlayer (movzx into edi);
* Create's `m_n220 = 0` before `m_nEnd = 0`; CheckResults' `bool all = true;` before `int n`;
* the inline `TGSList::Get(i)` (`i >= 0 && i <= m_nCount ? &m_Items[i] : 0`, the original's off-by-one bound);
* views: GameServer.h's CGSSession view takes GSSession.h's field layout (`m_Name`, the max/count fields as unsigned,
  `m_b60`, `m_Game`, `m_Key`), SGameResult/SResultEntry get GSResult.cpp's fields, the handler view slots `OnNewPlayer` (1),
  `OnPlayerLeft` (5), `OnResult` (10), `Handle(char *name, bool spectator)`; CGameServer's slots `Dispatch(char *, bool)`
  (the name check: 0 accept, 2 delay), `vf05(unsigned short, char *, bool)`, `vf09(unsigned short)`,
  `vf14(int, int, char *, char *, SGameResult *)`.
**From-source effect.**  393,216 bytes (the original size; was 385,024), `.text` 0x4c35a of 0x4ce9a; residue 371,436 ->
**354,179** (RESIDUE_MAX 354,190); placeholders 29 -> 23; aliases 33; `.reloc` ballast 2635 -> 2575; Import0 380.
**STUBs not flipped:** ChooseMaster (ours CSEs the constant 3 and tail-merges the two found blocks; the original keeps
`m_b80C` in bl; `return true` inside the loop changes nothing), ReadPlayers (scratch rotation of the three `lea`s),
CheckTimeout and CheckPlayers (the `setne` test above), ReadUdpMessages, OnSessionInfo (seventeenth pass).  The fourteenth
pass's STUB list (GameClient's nine, GSAddress Format, GSLinkMsg Clear/WriteMsg, GSLink Dispatch/KeepAlive, Lobby Init,
Scramble/Unscramble, the controllers), the aliases and Import0 were not attempted in this pass.

## Nineteenth pass (2026-11-09): Import0, the view aliases, the data placeholders

sh3match stays **1076** over `SPLICE_TUS` (no STUB flipped); the hybrid splices 1076 functions; its residue stays **1,165**;
`reloc_ballast` stays 3137.  Tools: `re/tools/mp19_tools.py work|all|var|src` (the mp18 tools on the scratch
`E:\SH3\build\mp19s`, temp `E:\SH3\build\tmp_mp19`), `mp19_iatfit.py` (es_iatfit with a fixed number of phantoms per DLL).

**Import0 (380 -> 295; the original 296).**  `<string>` is attested: the original imports `std::operator<` of two strings
(`??$?M...`, FileTransfer's map key compare), which only `<string>`'s `template _CRTIMP2 bool operator<(..)` gives, and the
PCH's c_str/find imports need `<istream>`'s class instantiations in the PCH (`<xstring>` + `<istream>` gives the same
matches; `<xstring>` alone inlines c_str: GetURL and the `_Tree` node destructor DIFF).  With this compiler every object that
compiles `<string>` emits its explicit function instantiations (operator+, the comparisons, `operator>>`, `getline`,
`operator<<`; char and unsigned short) as COMDATs: an empty TU with `#include <string>` references 56 imports, StdAfx.obj and
Client.obj 82 MSVCP71 + 4 MSVCR71 together.  So the original's StdAfx.obj referenced them too, and they are among its 93
phantoms.  The IAT order does not decide the phantoms' DLLs: `mp19_iatfit.py IMAGE 93 MSVCP71.dll=52 MSVCR71.dll=4` fits with
129 mismatches (seed 2), as good as a free fit (129) and better than the hybrid's model (135).  multiplayer_src.py now (a)
counts StdAfx.obj's own undefined imports as compiled phantoms (StdAfx.obj is not among the trial objects, so 30 were
missed) and (b) lets the compiled phantoms stand for fitted phantoms of any DLL once their own DLL's are used up (MSVCR71's
two named OLDNAMES phantoms stay).  Import0 295 (the imports of the placeholders' code are missing); `IMPORT0_MAX` 296.
`.reloc` ballast 2575 -> 2738 (fewer phantom stubs).  The hybrid's phantom model is not changed.
**Aliases (33 -> 13).**
* the cipher: `SimpleCrypt.h` (new, FITTED name) holds the one CSimpleCrypt declaration (with an `m_Pad[0x200]` filler to
  0x24c bytes); GameService.h, GSLink.h, GSMessage.h and GameServer.h include it instead of their SPlayerQueue/CSimpleCrypt
  views (the GSMessage.h/GameServer.h collision is gone); SPlayerQueue is renamed CSimpleCrypt everywhere;
* ServerPlayer.cpp's SGSMessage view is GSMessage.h's CStaticMessage (`Post(CStaticMessage *)`, `WriteMsg`; GameServer.cpp's
  casts follow; the include keeps the line count);
* Master.cpp: `CLobbyRemote(char *)`, `LoadServers()` (0x100053a0), `CReplayMux` (was CReplayRecorder), `SServerInfo` (was
  CSessionInfo) with SessionInfo.cpp's new empty `~SServerInfo()` (FITTED: the original DeleteSessionInfo 0x1000c4f0 calls the
  empty-member survivor 0x100085e0; one placeholder less), `CreateGSDownload`/`ReleaseDownload`/`GSStartup` (were
  NewGSConfig/DeleteNetObject/InitGameService), the page views' `virtual GetPage()` and `virtual SetB(int)` (were
  Activate/SetSession);
* Lobby.cpp: the factories `CreateGameLobbyLan/Remote`; CGSLobbySettings' destructor is virtual (`m_Data[0x8c - 4]`);
* GameClient.h includes `<winsock2.h>` (CGSAddress::SetPort is SetPortA, as in GSAddress.cpp and GameServer.cpp).
Left: 9 genuine ICF folds (the seven empty destructors on `~CGSBitStream`, `SByteFifo::GetBuffer` -> `CPageBase::GetId`,
`CPageBase::GetC` -> `SByteFifo::GetCount`); `ClientPlayer::SetName` (GameService.h's ClientPlayer view does not derive from
CGSItemBase, and GSItem.h's real class cannot be included next to GameServer.h's CGSItemBase view); the three
`Update(float)` -> `Poll(int)` (Master passes a float; Pages.h's `Poll(int)` passes dt on to the session-page handlers, so
a float there is a codegen change to check).
**Placeholders (23 -> 8).**  Defined: `g_bGSConsole` in GSTrace.cpp (.bss 0x1006c045, after SimpleCrypt.cpp's), `g_GSPacket`
in ServerPlayer.cpp (0x1006c060, after GSResult.cpp's timer), `g_GSSelectTimeout` in GSSelect.cpp (0x1006d060), the session
constants in GSSession.cpp (.rdata 0x10054e00-0x10054e0f before its vftable: 0xe1, 0x21 `g_nGSSessionName`, 0x108, 3000);
CClient's eight callbacks: `GetMessageCount()` (0x10007910 `mov eax, [ecx+0x1c]`: m_nMsgs seen from IClientMessages) and
the seven empty IClientEvents slots with the survivors' argument sizes (`ret 4` 0x10025290, `ret 0xc` 0x100092f0, `ret`
0x100085e0).  Left: CReplayConverter::Convert, CGSLobbyLan::CreateSession, CPageBase::GetB, CGSDownload::GetInterface,
CGSBitStream::ReadBytes/WriteBytes, CReplayWriter::SetN8, `_mpsrc_fill_1004ed74`.
**From-source effect.**  Residue 354,179 -> 354,111 (Import0/ballast) -> 354,077 (aliases) -> 354,016 (data) -> **354,431**
(the CClient callbacks: their ICF survivors land at other objects' empty members and the end stubs go, +415 positional;
RESIDUE_MAX 354,440).  Import0 380 -> 295, aliases 33 -> 13, placeholders 23 -> 8, ballast 2738.  `literal_scan` 0 suspects.
**Not attempted this pass:** the STUB list (GameServer's six, GameClient's nine, GSAddress Format, GSLinkMsg Clear/WriteMsg,
GSLink Dispatch/KeepAlive, Lobby Init, Scramble/Unscramble, the controllers) and the cbp_order.py order gaps.

## Twentieth pass (2026-11-09): six placeholders, the unwritten controller bodies, retscan

sh3match **1081** over `SPLICE_TUS` (+5); the hybrid splices 1081 functions; its residue stays **1,165**; `reloc_ballast`
stays 3137.  Tools: `re/tools/mp20_tools.py work|all|var|src` (the mp19 tools on the scratch `E:\SH3\build\mp20s`, temp
`E:\SH3\build\tmp_mp20`), `mp20_order.py [ROOT] [--show] [--tus A,B]` (cbp_order.py over every object, the nested
GameService project included).
**Placeholders (8 -> 2).**  The vftable-only virtuals had no address because no MATCH function references them:
* `CReplayConverter::Convert` 0x1000bd80 (slot 1 of the converter's vftable 0x1004f8f8): written, MATCH (the
  ftell/fseek/fread/fwrite copy loop: 2 on a short write);
* the writer's slot 8 is `SetOffset(float)` (`m_Timer.m_fOffset = t`, `mov [ecx+8]`; was `SetN8(int)`): an in-class body,
  ICF-folded with `CPageBase::SetB` 0x1000c080;
* `CGSDownload::GetInterface` is slot 0 of the TMPObject subobject's vftable 0x1004eca0 (`return 0`, ICF 0x10009ca0);
* `CPageBase::GetB` (slot 3 of 0x1004f988) is `return m_nB` (ICF with `CGSAddress::GetIp` 0x1003e630; in-class);
* `CGSBitStream::WriteBytes/ReadBytes`: SessionInfo.cpp's view now has GSBitStream.h's `(void *, int)` signatures, and
  with `unsigned char` length locals Pack and Unpack match (two STUBs flipped).
Left: `CGSLobbyLan::CreateSession` (its only caller, CLobbyLan::Process, is a STUB, so the SDK address 0x10032920 is never
bound) and `_mpsrc_fill_1004ed74` (the `"w"` literal of CLobbyRemote::Download, a STUB; the SDK's `"w"` is folded into it).
**Bodies written.**  `CGSDownload::SendFile` 0x10004b90 (MATCH: names check, the message under the local world, the file
read with `ReadBinaryFile` and copied when the path differs, the map entry, `OnFile`, the pending list; returns 1, 2, 100,
the SetNames code or 0), with it `Send` 0x10004ea0 matches (a `char *path = fn(..)` local now moves the constant push);
`CFileMessage::Serialize` 0x10003f50 (STUB: all but the chunk write, which loads m_n30 before m_n2C and reads the length
straight into ebx; 2 bytes long; `m_n2C`/`m_n30` are unsigned, FITTED names size/sent); `CReplayMux::Write` 0x1000adb0
(STUB: the chunk demultiplexer over the four streams with GetMessageDest; registers differ and ours is 0x1d bytes short;
`b`/`c`/`d` are bool).  The from-source link now imports every original import (GetMessageDest, ReadBinaryFile,
WriteBinaryFile, SetCrtWorldAsLocalMachine, fseek, ftell were missing).
**From-source effect.**  `.text` 0x4c29a -> 0x4ce3a (0x60 short of the original); residue 354,431 -> **342,093**
(342,555 with the socket forms below; RESIDUE_MAX 342,560); placeholders 2, aliases 13, Import0 295, ballast 2738.  `CPageBase::GetB` alone rose the residue by
108 (the 16-byte no-address stub goes: a shift of the code after Fill(-1), real structure).
**Per-object order (mp20_order.py, not changed).**  257 of 1126 out of place, mostly Client (43/78), FileTransfer (39/81),
LobbyRemote, Master, Replay, NetworkTester.  Client.obj starts and ends at the original addresses (0x10001000-0x10002e20)
and holds the most: the original emits the in-class virtual runs (GetPlayerCount..KickSlot 0x10001090, Send..OnSend
0x100013b0, IsConnected..SetChanged 0x10001570) right after Message/GetRuntimeClass/SendMessage, ours after the
constructor (cl-emission-order.md: vftable-only inline virtuals get their IL at the first out-of-line user of the
vftable), and `operator new/new[]/delete` first (header inlines) where the original has them at 0x100014b0.  A source
that reproduces it needs the bodies out of line in address order or an earlier vftable user; not attempted.
**STUBs tried, not flipped:** ProcessUdpMessage (`xor eax, eax` for the short 0: five switch/return forms),
CLobbyRemote::Download (dummy `net` references change the whole allocation), CLobbyLan::Process (the id is kept in edi
across WriteBytes: the original reads it once after the two reads), WriteString (block order only; same size).
**retscan.py (8 flagged -> 5).**  Fixed by the bodies above: SendFile, CReplayMux::Write, SerializeString (the report's
extent).  Noise (structure, not a wrong constant): `CGSSocket::Recv`/`RecvFrom` (the original returns -1 through the `n`
variable, `or edi, -1`; applied on the coordinator's policy that the original's structure beats a lower positional
residue: a single `return n` gives Recv 88% (was 60%) and RecvFrom 99% (was 15%); from-source residue 342,093 ->
**342,555**, RESIDUE_MAX 342,560), `CGameClient::ProcessPeerMessage`
(-1105 = 0xfbaf, the same short as 64431 loaded as a 32-bit constant), `CGameServer::ReadUdpMessages` and
`CGSRegistry::Receive` (the original returns a flag kept in bl; our early `return 1` is the folded form of the same value).

## Twenty-first pass (2026-11-10): the controllers' emission order, CLobbyLan::Process, the CreateSession placeholder

sh3match **1082** over `SPLICE_TUS` (+1); the hybrid splices 1082 functions; its residue stays **1,165**; `reloc_ballast`
stays 3137.  Tools: `re/tools/mp21_tools.py work|all|var|src` (the mp20 tools on the scratch `E:\SH3\build\mp21s`, temp
`E:\SH3\build\tmp_mp21`).
**Emission order (mp20_order.py, out of place before -> after).**  The original's controller objects are written with
every member *out of line, in address order*: the "in-class virtual runs" of the twentieth pass are not vftable-only
inline bodies (those come after the first out-of-line vftable user, the constructor) but plain definitions at their
place in the file.  Only the members the evidence puts after the constructor stay in-class (CClient's GetClassID/IsKindOf,
the ICF-folded empty callbacks; CLobby's destructor; Master's DeleteMe/Clone/GetMode).
* **Client 43 -> 11.**  Every CClient member out of line in address order.  `GetCallback` is an out-of-class `inline`
  (the destructor 0x10002520 inlines it: required by the code).  `operator new`/`new[]`/`delete` come after OnSend
  (0x100014b0/0x100014d0): `#define KERNEL_DEFER_OPERATORS` before Kernel.h and `#include "../Kernel/EngOperators.h"`
  after OnSend (FITTED include point; the same device as BezierWaypoint, LipsSync, input.cpp).  It also makes `??_GCClient`
  wait for the late `operator delete`, as the original's 0x10002d10 does.  `SStartInfo() {}` in-class (FITTED) puts the
  vector constructor iterator `??_H` first in the object (0x10001000).  Left: Receive/Disconnect wait for
  `~SClientMsg` (defined after them, as in the original addresses; the original compiles both in place, not explained),
  the constructor, SetBarrier..Action, CClientClass's GetClassID/IsKindOf (in-class: at the class).
* **Lobby 10 -> 3** (CLobby's in-class members out of line; ??_GILobby, the constructor and Refresh still differ).
* **NetworkTester 13 -> 9 -> 8** (Message, GetObjectType, GetID, GetInterface, then CNTMessage's GetObjectType and
  GetPhysicalDest out of line at their addresses).  From-source residue -4,358.
* **Master 18 -> 6** (Message, the Release*/Get*/Has* members, DisconnectClient, DeleteObject, NewSessionInfo out of line;
  the Release members `inline`: the destructor and the Create members inline them).  Positional +5,254: the reordered
  COMDATs move the ICF survivor of `mov eax, [ecx+8]; ret` (CPageBase::GetB, CLobby::GetLobby, CGSAddress::GetIp) from
  Lobby.obj (0x10007e00) to GSAddress.obj, which is the original's choice (0x1003e630), and the code after Lobby.obj
  16 bytes back.  Kept as the structural form (coordinator policy); RESIDUE_MAX re-bound.
* Not changed: FileTransfer (35; STL and ICF pairs), LobbyRemote (19; a /Yu TU whose in-class members sit among the
  template instances), Replay (16; deferrals), Pages (9: Pages.h's in-class CPageBase bodies are shared by four TUs; out of
  line in Pages.cpp would drop the other objects' COMDAT copies), the `.\Source` objects (their `__LINE__`s pin the text).
**Placeholders (2 -> 1).**
* `CLobbyLan::Process` 0x10006e40 **MATCH**.  Three findings: (1) cl 13.10 keeps an address-taken local in a register
  across a call only when it has compiled the function that took the address (probe: `S::R(&id)` defined in the TU gives
  `mov esi, id` across `S::B`; declared only, it reloads), so the received ID stays in edi across WriteBytes only if
  `CMPStream::ReadInt` is defined in the TU: LobbyLan.cpp has an inline copy of it (FITTED), defined after Process so
  that Process is deferred into the template instances, where the original has it; LobbyRemote.cpp's definition is
  `inline` too (the same COMDAT, which the link keeps at 0x10005a40); (2) `CGSLobbyLan::CreateSession` returns a GSbool
  (`unsigned char`) that Process tests `== 1` (`dec al; neg al; sbb`); (3) `s_From`/`s_Out`/`s_In` have `= { 0 }` so that
  .bss takes the definition order (the hash walk put `s_In` first).  With the MATCH the SDK address 0x10032920 is bound:
  the CreateSession placeholder goes (.text 0x20 shorter).
* `_mpsrc_fill_1004ed74` (the `"w"` literal) stays: CLobbyRemote::Download is still a STUB.  The original ranks `this`
  *fourth* (ebp, after the InternetReadFile import cached in ebx) and the session handle second (edi); +-1 references to
  `this` or the handle (dummy stores, a dropped `m_nState` store) do not move it: split live ranges (item 20 counterexample).
**STUBs tried, not flipped:** GameClient::Send (eight tail forms: `n` first gives the sete form with `cmp edi, eax`, the
call first gives the sbb form), GameServer::ReadPlayers (the eax/ecx/edx rotation of the three `lea X, [esi+0xbe]`: case
order, if-chain, `default`, a name local; a 0..63 ordinal-pin sweep of its three literals changes nothing, so it is not
an ordinal tie), CFileMessage::Serialize (five chunk-write forms), Lobby Init (a scratch eax/edx swap in SetCallback).
**From-source effect.**  342,555 -> 342,379 (Client) -> 342,213 (Lobby, LobbyLan; placeholder gone) -> 337,855
(NetworkTester) -> **343,109** (Master); RESIDUE_MAX 343,115; placeholders 1, aliases 13, Import0 295, ballast 2738,
.text 0xa0 short.  `literal_scan` 0 suspects.

## Twenty-second pass (2026-11-10): recipes 13/32 swept, GSAddress.cpp, merged tails, the base constructors

sh3match **1091** over `SPLICE_TUS` (+9); the hybrid splices 1091 functions; its residue stays **1,165**; `reloc_ballast`
stays 3137.  Tools: `re/tools/mp22_tools.py work|all|var|src` (the mp21 tools on the scratch
`E:\SH3\build\mp22s\pad_silent_hunter3_src_mp22\Multiplayer`, the live project path's length, 58 characters;
temp `E:\SH3\build\tmp_mp22`).
**Recipes 13 and 32 (swept, nothing to apply).**  The original code of every DIFF/STUB function was scanned for
`imul` followed by `lea r,[t+sym]` / `add r,sym` and for `fstp st(0)`: no non-matching function indexes a global record
array (the only `imul`s are PollTests' arithmetic and CheckPlayers' `lea eax,[eax+ebp+0x1c]`, a register base), and no
non-matching function has a kept-and-popped x87 scalar (the only `fstp st(0)` are in DrawGraph and NetworkTester::Action,
both MATCH).  Multiplayer has no `double` locals.
**GSAddress.cpp 12/19 -> 18/19.**
* `Format` reads the address through `in_addr *a = (in_addr *)&ip` (`a->S_un.S_un_b.s_b1..4`): the address-taken
  parameter is what makes the original reload `ip` for the low bytes (and store the inlined copy in SetFrom, a dead store
  of an address-taken temp); Format and GetLocalIpString match.
* `Set`, `SetFrom`, `Lookup`: a `SGSInAddr *p = &m_Addr;` local (as Reset has) keeps `this + 4` in esi for the later
  `p->addr`/`p->port` stores; Lookup's success path first (`if (ip) {..; return true;} return false;`).
* `SetBroadcast` is Set inlined with the constant 0xffffffff (four `push 0xff`); cl does not inline our Set there, so the
  body is written out in Set's form (FITTED form; .text +0xb0).
* Left: `GetLocalIp` (the original tests the inlined `host` pointer `&name` against 0; every form tried folds it).
**Merged tails (item 20).**  `CGSLinkService::KeepAlive` matches with its failure block written twice (cl tail-merges
them; the extra IL reference moves the scratch registers), `CGSPlayerTable::Purge` with one `m_nCount--` after the
inner if/else (instead of one per branch), `CGSPlayerTable::MakeName` with `if (i < 10) { CopyName(out, tmp, 0x10);
return; }` after the first loop (the original places the `i >= 10` test after the return).
**Per-object order (mp20_order.py, 198 -> 191 out of place).**
* LobbyLan 8 -> 4: CLobbyLan's `vf08`, `vf14`, `vf12`, `vf13`, `vf18` out of line after OnLeave (Lobbies.h declares
  them).  vf08/vf14 now sit after OnLeave; vf12/vf13/vf18 still fold into LobbyRemote.obj's survivors (the open ICF item).
* GSLink 7 -> 5, GSService 5 -> 4: explicit in-class `CGSSettings() {}` (GSLink.h and GSLobby.h) and `IGSService() {}`
  (GSService.h).  The implicit base constructors are generated with no source position, so the derived constructors
  waited for them and went to the end of the object; with inline ones the CGSLinkSettings and CGSLinkService
  constructors are compiled in place, as in the original.  From-source -731.
* Not changed: the vtordisp thunks and `??_G` of GSConnect/GSLink (the original has the thunks right before the
  constructor and `??_G` right after it, although the destructor comes first).  That shape fits a constructor and later
  members that are *deferred* (thunks compiled at the end of the IL, before the end phase), i.e. inline functions with late
  IL in the library (a PCH or templates); not attempted.
**STUBs tried, not flipped:** CLobbyRemote::Download (a probe copy `dl.cpp` reproduces ours: dummy references to the
handle (+1..+8), no `this` references at all, `NULL`-initialised and early-declared locals, five loop forms, an inline error
helper, closing/loading order: `f` always shares the register of `this`; the original's frame also has net below this, so
both the slot order and the registers say the original has *more* net references or fewer this references than any
equivalent form found), GSLink Dispatch (duplicated failure blocks: worse), GSLinkMsg Clear (helpers, pointer loop,
store order, chained stores), CheckTimeout (the `setne cl` test: bool/GSbool/ternary/`!!` helpers fold), WriteMsg,
SendNetChunk, Scramble.
**From-source effect.**  343,109 -> 344,372 (GSAddress: .text 0xa0 short -> 0x20 long, positional; kept, structural) ->
344,394 (LobbyLan) -> **343,663** (the base constructors); RESIDUE_MAX 343,670; placeholders 1 (the `"w"` of Download),
aliases 13, Import0 295, ballast 2738.  `literal_scan` 0 suspects; `retscan` 3 (Receive, ProcessPeerMessage,
ReadUdpMessages: the known noise); `gap2_unannot` only the generic interface constructors at 0x1000be70 (noise).

## Twenty-third pass (2026-11-10): where the residue is, Replay's order, the ReadChunk/~SReplayChunk puzzle

Tools: `re/tools/mp23_tools.py` (the mp22 tools on the scratch `E:\SH3\build\mp23s\pad_silent_hunter3_src_mp23\Multiplayer`,
temp `E:\SH3\build\tmp_mp23`), `re/tools/mp23_var.py TU VARIANTS.py ADDR.. [--show] [--order|--oshow] [--src]`
(multi-edit variants: `VARIANTS = [[(old, new), ...], ...]`, optional `FILES` for other files; sh3match status, the
object's cbp_order line or listing, the from-source residue).
**Where the residue is (343,663).**  By region: controllers 56,338, **ubi.com SDK blob 143,642** (of 153,088), `.\Source`
65,591, late object 27,428, .rdata 30,924, .reloc 12,052, .data 4,392.  The SDK blob is original bytes; it differs only
because the controllers end 96 bytes early (`gap_tumap.py multiplayer multiplayer_src.py --objs`: LobbyRemote +48,
LobbyLan -32, Master +48, NetworkMonitor -32, NetworkTester -64, Replay -80, Pages +32, PageModes -16).  Making the controllers'
total length exact is therefore worth ~140 KB at once, whatever their internal order.  What the -96 is made of:
* the DIFFs that are too short: CReplayMux::Write -32 (768 against 736 padded), CNTMessage::Serialize -32, ReadChunk -16;
* `??_GSReplayChunk` 0x1000b210 (32 bytes): compiled, but only the original's ReadChunk calls it (ours inlines it), so
  /OPT:REF drops it;
* the ICF survivors of the empty and `return 0` bodies move 16-byte blocks between objects (ours: the first object holding
  a copy; vftable comparison: the original's `ret 8`/`ret 0x14` are LobbyLan's 0x10006d10/0x10006d20, `ret 0xc` NetworkTester's
  0x100092f0, `ret 4` the SDK's 0x10025290).  Across the SDK boundary two groups move and cancel: `ret 4` (original in the
  SDK, ours in Pages.obj, +16) and NetworkTester::GetObjectType/CGSLobby::Start/Stop (original 0x10009b40 in the controllers,
  ours in GSLobby.obj, -16).  The survivors cannot be modelled while the SDK is one non-COMDAT blob (link710-icf.md: the
  qsort runs over every COMDAT, the SDK's included).
**sh3match binding fix.**  Three STUB lines sat 4+ comment lines above their definitions (binding needs <= 3), so the reports
compared the original with a nearby inline (Write 0x1000adb0 against `SerializeString`, ReadChunk 0x1000b740 against
`SerializeInt`, the CLobbyRemote ctor).  The annotation lines now sit directly above the definitions (comment-only change);
the reports now show the real functions (Write 9%, ReadChunk 22%, the ctor 98%).
**Replay order (16 -> 10 out of place).**  The reader's small members (Advance .. GetN804C, 0x1000b0b0-0x1000b200) moved from
after ReadChunk to right after the CReplayReader class (address order), and `SerializeBytes` is defined before Write instead
of a forward declaration plus a later definition.  No code bytes change (54/58); from-source 343,663 -> **341,280**.
**ReadChunk 0x1000b740 (not applied; findings).**
* The original keeps 0 in edi from the start (merged with `c = new SReplayChunk`, the two EngAlloc zero arguments and the
  zero stores of the inline constructors), `&c->m_Data` in ebx across Serialize, and in the failure path inlines
  `~SReplayChunk` (with a `push 1; call ??_GSReplayChunk` for the nested `delete m_pNext` and `[ebx+0xc]` for the data).
  Close and GetChunk call the destructor out of line.
* `SChunkData *d = &c->m_Data; d->Serialize(..)` plus an explicit failure path (`delete c->m_pNext; if (d->m_pData) delete
  d->m_pData; operator delete(c);`) gives the zero register, ebx and the original size (22% -> 66%), but our nested delete
  inlines `??_G`.  It is a FITTED spelling, stays DIFF and costs +4,135 positional (.text +16), so it is not applied.
* An `inline` ~SReplayChunk gives the failure path's shape but Close/GetChunk then inline it too: they are deferred and
  compiled after it.  Probes (python-launched cl, `build\tmp_mp23\probe`, removed): **a function compiled before an inline
  callee calls it, one compiled after inlines it**; `??_GX` of a non-polymorphic class gets its IL after the *first*
  function that deletes an X (that function is deferred, later deleters are in place), and an earlier inline function with
  a `delete` puts `??_G` before them.  But in every probe the destructor itself is then compiled before `??_G`, while the
  original has `??_G` 0x1000b210, Close, GetChunk, `~SReplayChunk` 0x1000b3a0, ..., ReadChunk.  Client has the same shape
  (Receive/Disconnect before `~SClientMsg` 0x10002320, in place).  The missing rule is the next lever for both objects.
* Probe caveat: build\ra\cc.py launched straight from bash gave other inlining decisions than the same command from a Python
  parent; sh3match and the tests always run cl from Python, so judge such probes only through a Python parent.
**Not flipped (forms tried):** Lobby Init 0x10007a60 (vptr/argument eax/edx swap in SetCallback: casts, a `cb` local before
the chain or the settings, `if (...||...)`, `ok = false; if (..) ok = true;`, an `IGSLobby *l` local); Writer SendNetChunk
0x1000bc20 (file/pos/buffer in edx/eax/ecx: `if (..) ok = true`, `== 1`, `!= 0`, split test); Download 0x10005460 (the
original: `this` in ebp with its home slot above net's, ebp reused for the cached fwrite in the loop, net and f share edi;
ours swaps this and net, as the twenty-second pass found).
**`.\Source` (helper worker, tools `mp23b_tools.py`/`mp23b_var.py`): sh3match 1091 -> 1096.**
* **CGameClient::OnServerTime 0x10036020 MATCH, logic fix:** the server packs `PackServerTime2(msg, now, t, v)` (its own time
  first), so the client unpacks `UnpackServerTime2(msg, &server, &key, &id)`; ours had key and server swapped (it compared
  the server time with m_nSyncKey and used the key as the time base).  Also the nested `if (m_bTime) {..}` body with the
  shared `return 0` tail, the not-synced branch as if/else, `m_nServerBase = now;` before the m_nServerTime store.
* ProcessUdpMessage 0x10038010 MATCH (a `short r` result local: `xor eax, eax`); Poll_ReadTCPMessages 0x10037ef0 MATCH
  (top-tested loop, item 6 `goto top`, FITTED; `if (n <= 0) break;`); ProcessMessage_UDPAddress 0x10035d70 MATCH (block
  order); CGSSocket::GetLocal 0x1003e1b0 MATCH (split ifs).
* ProcessPeerMessage 0x10037d70 46% -> 94% (`bool ok = .. || ..`, a `short r` result; left: this/p in edi/ebx, +1 dummy
  reference calibration only); CheckTimeout `<= 0` on the unsigned count (same size).
* Found, not applied (positional cost, no flip): PollTests 0x10037340 59% -> 99% (`> 0` tests, the m_bTest store first,
  item-6 send loop; +649), CGSSocket::Send 0x1003e470 63% -> 93% (two `return n;`; +290).
* Forms tried without a flip: GameClient::Send (sbb vs sete), SendToPlayer, Recv/RecvFrom, GSLink Dispatch, GSLinkMsg
  Clear/AddString, GetLocalIp, ReadUdpMessages (volatile flags give 85%: the flags live in memory in the original, but not
  as volatile), OnSessionInfo, WriteMsg, ReadPlayers, ChooseMaster.
**From-source effect.**  343,663 -> 341,280 (Replay) -> **345,313** (Poll_ReadTCPMessages: GameClient.obj 0x20 shorter,
`.text` now exactly the original's 0x4ce9a; positional, structural, kept).  RESIDUE_MAX 345,320; MATCH_MIN = SPLICE_MIN =
1096; hybrid residue 1,165.  Placeholders 1 (Download's `"w"`), aliases 13, Import0 295.  Order (mp20_order) 191 -> 185.

## Twenty-fourth pass (2026-11-10): the controllers' length, ReadChunk/~SReplayChunk, Write, CNTMessage::Serialize

Tools: `re/tools/mp24_tools.py`, `mp24_var.py` (as mp23, on `E:\SH3\build\mp24s\...`; `MP24_SIG="SUBSTR,ORIGADDR,N"` with
`--show` prints our size and an instruction-match count (N = -1) or a side-by-side listing via `mp24_sig.py`),
`mp24_icfsurv.py MAP` (annotated functions whose ICF survivor is in another object than the original's).  No logic
changes this pass (all edits are equivalent spellings).
* **ReadChunk 0x1000b740 MATCH; `??_GSReplayChunk` kept alive.**  ReadChunk is defined before Close (the first deleter
  of a chunk: `??_G` gets its IL there and is compiled in place in front of Close, as in the original); `~SReplayChunk`
  is `inline` and defined after GetChunk.  ??_G, Close and GetChunk are compiled before it and call it, ReadChunk waits
  for ??_G/Serialize, is compiled in the end phase and inlines it with the nested `delete m_pNext` left as the ??_G call
  (the original's shape).  The destructor's `SChunkData *d = &m_Data` local is FITTED (form required by the code: the
  inlined copy keeps `&c->m_Data`, Serialize's `this`, in ebx).  The rule: cl-emission-order.md, "A destructor compiled
  after its in-place callers".  Order: Replay out 9 -> 6; ReadChunk is emitted after the writer/converter code (the
  original: right after Open; unexplained, possibly a separate object for the writer).  Client's Receive/Disconnect
  need the same rule but `~CClient` calls Disconnect from after `~SClientMsg` (open).
* **CReplayMux::Write 0x1000adb0 MATCH** (helper worker).  FITTED spellings: the sources through
  `IReplaySource **ps = &m_pSourceA; ps[k]`, `ps[k + 1]`, `ps[k + 2]` with `int k = 0` (cl merges the null test's load
  with the call's unless the member is reached through a non-zero index; the original reloads it, 0x15 bytes, and that
  alone gives this/a/machine/r the original's registers), `head` in a block before the loop (its slot is shared with
  toB), `char *cbuf` declared at C's Init, `m_StreamD.pos = i` as a member store with the loop's other D accesses
  through `sd`.  Pointer-vs-member spelling of A/B/D elsewhere changes nothing (32 combinations identical).
* **CNTMessage::Serialize 0x1000a470 MATCH** (helper worker).  FITTED: the four float values through
  `SerializeFloatI`/`WriteFloatI(CMPStream *, float v)` (a float by-value parameter forwarded as
  `*(unsigned int *)&v`: the value goes to the parameter slot before the error test, the error flag is reloaded per
  path, the bytes are reloaded from the slot, and the 5th field's tail comes out as the original's), and
  `int i = 0; while (i < 4) SerializeFloatI(s, &m_Values[i++]);` (unrolled; per-field read locals in the `push ecx`
  slot, `mov ebp, 4` before `mov bl, 1`; a `for` loop swaps the two constants).
* **Length.**  Every controller function now has the original's size (Write 0x2f5, Serialize 0x2fc, ReadChunk 0xf3,
  ??_G 0x1d), .text 0x4cf0a against 0x4ce9a.  The SDK blob is still 16 bytes early (`sdk best shift -16`): what
  remains are ICF survivors (`mp24_icfsurv.py`): Lobby's 0x10007910 survivor is Client.obj's copy (+16 Client, -16
  Lobby), 0x100085e0 (Master), 0x100092f0 and 0x10009b40 (NetworkTester) survive in GSBitStream/GameServer/GSLobby
  (.\Source, -48 for the controllers), 0x10009ca0 in PageModes, 0x1000c080 in Replay, 0x1000fac0 in Master, and the
  SDK's `ret 4` (0x10025290) in the controllers (+16).  The survivors are decided by link's unstable qsort over every
  code COMDAT, the original SDK's included (its `ret 4` survivor shows the SDK objects were /Gy COMDATs); our SDK is
  one non-COMDAT blob, so they cannot come out right.  Modelling the SDK's visible functions as COMDATs would be an
  honest description (FITTED boundaries from the function list), but the SDK's folded-away copies are not in the image,
  so it can only be a fitted approximation; tried in the model in the twenty-fifth pass: it does not give the original survivors.
* **Download 0x10005460** (not flipped): redundant `if (net)` / `if (file)` tests around InternetCloseHandle are folded
  before register allocation (no change); this/net tie on reference count, `this` wins on first appearance.
**From-source effect.**  345,313 -> 344,188 (ReadChunk) -> 343,463 (Serialize) -> **339,874** (Write); controllers
57,458 -> 53,729, SDK region 143,101 (still shifted).  RESIDUE_MAX 339,880; MATCH_MIN = SPLICE_MIN = 1099.

## Twenty-fifth pass (2026-11-10): the SDK as COMDATs in the ICF model (negative, nothing applied)

Question: would splitting the ubi.com SDK blob into COMDATs at its real function boundaries give the original's
ICF survivors (Lobby 0x10007910, 0x100085e0, 0x100092f0, 0x10009b40, 0x10009ca0, 0x1000c080, 0x1000fac0, the SDK's
`ret 4` 0x10025290)?  Answered in the model only.  Tool: `re/tools/mp25_icfmodel.py BUILD [--sdk visible|full]
[--late] [--sweep N]` on a from-source relink directory.  It dumps link's real `.text` array once with
`icfcheck.real_icf_array`.
* **The base model reproduces our link.**  The array is 1,613 object nodes plus 16 library nodes.  Every fold group
  and survivor agrees with the map (0 mismatches).  Two input rules were needed: static COMDATs are per object
  (Replay's `SerializeBytes` is not the earlier object's), and the weak aliases of `mpsrc_plan.json` are resolved
  in relocation targets (Master's DeleteSessionInfo folds into Pages' DeleteRecord through `??1CPageRecord` ->
  `??1CGSBitStream`).
* **SDK nodes.**  982 nodes at es_sdk.obj's place.  Starts are 16-aligned only: the function list, int3-padding
  splits and call targets.  The function list's 5 unaligned entries (0x10013be9, ...) split real functions.
  Nodes carry the real bytes.  Their relocations are the `.reloc` DIR32s, the rel32 branches that leave the
  function, and self calls (the recursive `_Erase` copies at 0x1001dc00/30/60 differ only in the self call;
  link does not fold them).  No two SDK nodes fold, which agrees with the image.
* **Result: 2 of the 8 target groups right** (0x1000c080, 0x1000fac0), against 0 in the base.  The `ret 4` node
  joins its group but loses to PageModes' copy.  Groups that are right today flip (LobbyLan's `ret 8`/`ret 0x14`,
  Master GetMode, DeleteSessionInfo, the runtime classes' `??_G`): 20 groups right, 11 wrong, against 22/8.
  The other inputs also stay at chance: `full` (also the 8 controller/`.\Source` functions we lack, the
  original's key for 52 compiled nodes of another size, 7 nodes made live) gives 1 of 8, and `full --late` gives
  1 of 8.
* **Why it cannot work.**  The survivor is the run member that the unstable qsort puts first, so it depends on
  every key in the array.  Sensitivity (`--sweep 40`): leaving out any one of 40 random SDK nodes flips 1-5
  target groups in 27 of 40 cases.  The original's array certainly held SDK nodes that the image does not show:
  the folded-away copies (the SDK's `ret 4` survivor implies other copies), the COMDATs that /OPT:REF discarded,
  and inline copies selected away.  It is also unknown which SDK functions were COMDATs at all.  Inline and
  template functions are COMDATs without /Gy, other functions only with /Gy, and the image does not tell them
  apart.  So the visible SDK functions cannot decide these groups.  Fitting the missing nodes would be an
  error-cancelling fit (rejected), so the blob stays one non-COMDAT section and nothing changed in the link.
  Residue 339,874 (unchanged).

## Twenty-sixth pass (2026-11-10): the `.\Source` DIFFs, sizes, the SDK back at its addresses

Tools: `re/tools/mp26_tools.py`, `mp26_var.py` (as mp24, on `E:\SH3\build\mp26s\...`).  Two helpers worked on their own
copies (GameServer.cpp; SimpleCrypt/GSLinkMsg/GSLinkPack/GSRegistry).  The real size list comes from comparing each non-MATCH
function's padded size with the original's extent (the next function start): sh3match's report `size` is ours.
**sh3match 1099 -> 1114, from-source 339,874 -> 193,061 (.text 0x4cfaa).**  No logic fixes: every edit is an equivalent
spelling, the new ones marked FITTED in the sources.  Once the sizes were right, the SDK blob went back to the original
addresses (the per-object offsets at GameClient.obj are 0), and most of its 143 KB residue went away.  What is left of
the `.\Source` offset is ICF survivors (the GetB/GetIp group in Lobby.obj instead of GSAddress 0x1003e630: GSAddress.obj -16;
GSLobby.obj's group) and GameServer.obj's position.
* **GSSocket.cpp** Recv 0x1003ded0 and RecvFrom 0x1003df60 MATCH with a redundant `else n = -1;` on the invalid-socket path
  (the original's second `or edi, -1`, and RecvFrom's own `or eax, -1` exit; RecvFrom +16 bytes).  Send 0x1003e470 is at
  the original size (+16) and 93%: `return n;` inside the valid block and after GSLog.  The original's invalid-socket exit is
  `mov eax, edi` (a duplicated return block); every form we tried folds it to `or eax, -1`.
* **GameClient.cpp** PollUdpAddress 0x10037020 MATCH: the port is a single variable (`port = local.GetPort()`, no `lport`
  copy that was spilled), and the loop reads `int id = p->m_nId` once (FITTED: the compare's dword load is pushed for the
  first PackUdpCheck).  PollTests 0x10037340 is at the original size and 99%: `m_bTest = false` first, `> 0` tests, the
  send loop as item 6.  Only the frame slots of `size`/`quota` are swapped (operand orders, a shared variable with `avg`,
  and a split definition do not move them).
* **Client.cpp** OnReceive_PlayerLeft 0x10001920 MATCH (+16): the barrier loop indexes `m_Barriers[b]` directly instead of
  through a `bar` pointer.  This is not a fitted form: the original's `esi += 11` index and its `[ebx+(k+b*11)*4+0x24]`
  addresses are that form.
* **GameServer.cpp** (helper): CheckTimeout 0x1003b830, CheckPlayers 0x1003cb10 (`bool counting = false; if (m_bOpen &&
  m_b4FF4) counting = m_Queue.m_n220 != 0;` at both places: the `setne cl`), OnSessionInfo 0x1003d250 (the negated re-test
  `if (p->m_nId != m_n8) return false; return SetSessionInfo(2, info);`, which stops cross-jumping), ReadUdpMessages 0x1003db20
  (`bool ok = true; volatile bool more = true;`, the body inside `if (m_Listener.IsReadable(..)) do {..} while (more && count
  <= 20);`, `ok = false; break;`) and ChooseMaster 0x1003ae70 (item 37's shape, `>= 3`) MATCH.  All are FITTED, and the
  functions are now at the original sizes (GameServer.obj -144 -> 0).  The `volatile` on `more` stands for the original's
  stack-resident flag, which is re-tested and never threaded; it is FITTED (a form, not attested).  ReadPlayers 0x1003ba80
  is still 96% (the scratch-register rotation of three `lea`s; 64 ordinals, case orders and loop forms tried).
* **SimpleCrypt/GSLinkMsg/GSLinkPack/GSRegistry** (helper): WriteMsg 0x10043820 (the field locals read sz, off, type),
  Clear 0x100430b0 (a byte loop for the data block: `this` stays in ecx), AddString 0x100432d0 (both pads as byte loops in
  `if (pad > 0)`: +16), CGSRegistry::Receive 0x10044f20 (`volatile bool ok = true; volatile bool more = true;` in that order,
  `ok = false; break;`: +32), Scramble 0x10040a70 / Unscramble 0x10040c90 (`int left = size - i;` in the body, the short block
  copied by a byte loop: Unscramble -48) MATCH.  All FITTED.
* **Not flipped** (sizes already right):
  * GameClient::Send 0x10035780 (cmp operand order: 14 more tail forms);
  * SendToPlayer 0x10036af0 (the original keeps the *first* `return GSERR_PACK` copy; the ternary reaches 82% but promotes to int);
  * ProcessPeerMessage 0x10037d70 (calibration: +1 reference to both `msg` and `this` gives msg esi / this edi, but p then
    takes ebp; no natural form found);
  * GSLink Dispatch 0x100448a0 (push scheduling);
  * GetLocalIp 0x1003e920 (the original keeps the inlined Resolve's null test of `name`; a pointer local, casts and if/else
    forms all fold it);
  * Client Receive 0x10001eb0.  A `while (m) { if ((flags & 0x80) == 0x80 || m->m_nType == *type) goto found; prev = m; m =
    m->m_pNext; } return MPERR_FAILED; found:` loop plus a `next` local in the unlink gives the original's loop (the flag
    re-tested each pass) and its tail.  The registers still differ (the original: this edi, m ebx, prev ebp, type esi, flags
    ecx), and the function grows to 0x126 against the original's 0x11c, so the form is not applied.  `~SClientMsg` is already
    called out of line, as in the original.

## Twenty-seventh pass (2026-11-10): where `.text`'s +0x110 was, the thunks in the blobs, Client Receive's flags

Tools: `re/tools/mp27_tools.py`, `mp27_var.py` (as mp26; `MP27_SCRATCH`/`MP27_TMP` select a helper's own 58-character copy).
Two helpers worked on their own copies (GameClient.cpp; GSSocket/GSAddress/GSLink/GameServer).
**sh3match 1114 -> 1119, from-source 193,061 -> 189,863, `.text` 0x4cfaa -> 0x4ce8a (original 0x4ce9a), `.reloc` 0x53e6 ->
0x5386 (the original's).**
* **Where `.text`'s +0x110 was.**  No function has the wrong size.  The parts were: +0x126 of link-made import thunks
  (49 x 6) after GSService.obj, copies of thunks the SDK blob already carries as bytes (16 Kernel, 3 property and 28 MessageNet
  at 0x10010060/0x100355b8, `__WSAFDIsSet` at 0x10046884, and a bogus `?EngFree` thunk); +0x20 from the `.\Source` ICF
  survivors (GSBitStream +48, GSLobbySettings -48, GameServer +32, GSAddress -16, GSString -16, GSLobby +16, GSLink +16 per
  object); -0x40 from the unidentified XCU 3/4 globals (two `$E` and two `ret` atexit thunks, 0x20 each in `.text$yc`/`$yd`);
  and alignment.  The controllers net to 0 (Client +16, NetworkTester -48, Pages +32: ICF survivors as well).
* **`?EngFree` (model fix).**  es_actblob took every `jmp [IAT]` outside the blob ranges for a link thunk.  That
  included Client.obj's operator delete 0x100014d0 (`jmp [EngFree]`) and fifteen dllimport tail jumps, so the SDK's five
  operator delete calls bound to a link-made `?EngFree` thunk.  New optional cfg key `compiled_text` (es_actblob.Model): the
  ranges a from-source link fills with compiled code.  multiplayer_src passes GAME_TEXT, and the SDK now calls `??3@YAXPAX@Z`
  as in the original.  Residue -14.
* **The blob thunks (FITTED link device).**  The original linked the SDK and the game service from libraries, so link
  placed these thunks between their members and the compiled code calls them there.  multiplayer_src now has the blobs define
  the thunk names at their bytes (`THUNK_CLUSTERS`, `blob_thunks`).  `DataLib` copies each import library with those members
  turned into DATA imports (flags type 1: only `__imp_X`; same members, load order, hints and IAT; Import0 295 unchanged).
  es_late is a library member searched after the import libraries, so for `__WSAFDIsSet` the archive symbol-table entry is
  also renamed in place (last character + 1: same length and sort position).  Without that, link takes the DATA member for the
  code name and fails with LNK1113.  .text -0x120, .reloc exactly the original's, residue 193,047 -> 189,922.  The late
  object is still +0x24 (the ICF +0x20 and alignment), so its 28 KB stays shifted.
* **Client Receive 0x10001eb0 MATCH, logic fix.**  The original tests the flags with `test ch, 2` / `test ch, 1`, i.e.
  0x200 (return a copy) and 0x100 (leave the message queued); this file had 2 and 1 (codegen-recipes item 42).  With the
  constants right, the twenty-sixth pass's `while (m) { if (..) goto found; prev = m; m = m->m_pNext; }` loop plus a `next`
  local in the unlink give this/m/prev/type in edi/ebx/ebp/esi and the original's 0x11c.  FITTED: the goto form and `next`.
  Not in place yet: Receive and Disconnect are deferred, because `??_GSClientMsg` gets its IL after `~SClientMsg`.  The
  original has no earlier deleter.  Unused or used in-class inline deleters (`static void Free(SClientMsg *)`, `void Free()
  { delete this; }`) and class operator new/delete do not move them (the operators are emitted and land out of place).
  Positional residue unchanged.
* **GameClient (helper):** PollTests 0x10037340 MATCH.  `if (!p) continue; if (p->m_bTest && m_nNow > ...)` gives the
  original's jump target.  The size/quota frame slots move only when the quota reuses `pct` (FITTED: one variable for both).
  SendToPlayer 0x10036af0 MATCH with an explicit `else return Send(&m_Send);` (cl then keeps the first `return GSERR_PACK`).
  ProcessPeerMessage 0x10037d70 MATCH: a `short r` set per case with `break`, the GSLog/m_nUdp code in `default:`, one
  `return r;`.  The merged case tails give this/msg the references they need.  Both are natural forms.  GameClient::Send
  0x10035780 stays 99%: cl gives `sub/neg/sbb` with the call result on the left and `cmp edi,eax` with n on the left, never the
  original's `cmp eax,edi`.  About 40 forms were tried, plus ordinal pins.
* **GSSocket Send 0x1003e470 MATCH (helper):** a single `n = sendto(..)` / `else GSLog(..)` and one `return n;`.  cl duplicates
  the return block, which gives the invalid-socket exit's `mov eax, edi`.  Equivalent; not fitted.
* **Not flipped:**
  * Download 0x10005460.  It is not a pure count tie: +1/+2 dummy references to `net` anywhere, or -1 reference to
    `this`, change nothing.  A dummy `this` reference after the loop (a global store of `this` after fclose or after
    InternetCloseHandle/LoadServers) gives the original allocation exactly (96%, only the probe store differs), but a store
    of 0 does not.  So the original has one more post-loop `this` reference that leaves no code.  Not found: `return
    LoadServers() ? 0 : 0`, `if (!LoadServers()) return 0;`, a branch on InternetCloseHandle with merged tails, a duplicated
    full tail on the n == 0 exit, `m_nState = m_nState`.
  * GetLocalIp 0x1003e920 (45%).  More than 25 forms in a standalone probe that reproduces ours: array/pointer/cast spellings,
    a null-possible `host`, Resolve forms, inline, /Ob1, /Ox, /Og-.  The original passes a copy (`mov edx,ecx`) to
    inet_addr and a fresh `lea` to gethostbyname, so the tested value was an IL temp that cl did not know to be the array.
  * GSLink Dispatch 0x100448a0 (97%, the `push edi` after `lea ebx`; a 0..63 ordinal sweep gives 97% throughout).
  * GameServer ReadPlayers 0x1003ba80 (96%, the lea rotation; ordinals, result forms, case orders, accessors).
  * No other `.\Source` DIFF has the ReadUdpMessages stack-flag shape.
* **ICF survivor groups (task: GetB/GetIp, GSLobby.obj's group).**  No source change found.  The survivor is decided by the
  unstable qsort over every COMDAT, the SDK's invisible ones included (twenty-fifth pass).  Fitting dead nodes would be an
  error-cancelling fit.  The original's `ret` survivor is Master 0x100085e0 (ours GSBitStream.obj 0x10038550), and
  `??1CGSLobbySettings` survives in GSLobbySettings 0x10038650 (ours GSLink.obj).
RESIDUE_MAX 189,870; MATCH_MIN = SPLICE_MIN = 1119.

## Twenty-eighth pass (2026-11-10): XCU 3/4 are the ping streams

**sh3match 1119 -> 1119 (no function changes), from-source 189,863 -> 185,216, `.CRT$XCU` 14 -> 16 slots (all of the
original's), `.text` 0x4ce8a -> 0x4ceca (original 0x4ce9a), `.reloc` 0x5386 (ballast 2738 -> 2734), `.data` 0x1506c -> 0x1507c
(original 0x15084).**
* **XCU 3/4 (real source).**  The two `$E` (0x1004d7e0, 0x1004d7f0) only register `ret` thunks with atexit, and no code
  refers to their objects.  cl 7.1 makes that shape when a static object's inline constructor is all constant stores: it
  folds the constructor into the object's `.data`, and `$E` keeps only the registration of the (empty) destructor
  (codegen-recipes item 44; a standalone probe shows `_s DB ...` in `_DATA` and an atexit-only `_$E1`).  The ping streams
  of the remote and the LAN lobby are such objects: 0x24 bytes in `.data` (0x100580dc, 0x10058100) that are zero except the
  error flag at +0x18, i.e. a constructed stream without a buffer.  Their TUs (LobbyRemote, LobbyLan) are the next two
  objects after FileTransfer.obj (slot 2), so the slot order fits.  MPStream.h's `CMPStream` now has the default
  constructor (error = true) and the empty destructor, and the streams are `static CMPStream s_PingStream;`.  The FITTED POD
  mirror `CMPStreamData` and the casts are gone.  No behaviour change: the initial bytes are the same, and the empty destructor
  runs at exit.  `.data` is byte-identical to the original apart from relocated pointers.
* **The late region.**  XCU 3/4 lie in `.text$yc/$yd`, after the late object, so they do not move it.  It stays **+0x24**
  (0x100468a8 for 0x10046884): the `.\Source` ICF survivors' +0x20 (link's unstable COMDAT sort; not fitted, as the
  twenty-fifth pass showed) plus 4 of alignment.  `.text$yc` starts +0x30.  The residue fell because the `.CRT$XCU` table, the
  `$E`/thunk code after slot 2 and the `.data` pointers to them are now in place.
* **Download (tried, not flipped).**  `return m_nState * 0`, `this - this`, a `self` copy, both arms of an
  InternetCloseHandle branch calling LoadServers, `if (this)`, and an inline member path helper `IniPath` (in Download, and in
  Download and LoadServers).  None gives the original's ebp = this / edi = net (80%, 72 bytes).
RESIDUE_MAX 185,225; XCU_MIN 16; MATCH_MIN = SPLICE_MIN = 1119.

## Link model (layouts/multiplayer.py)

The game was linked from **libraries**: import thunks sit between groups of game code (each
import member's thunk is placed when the member is loaded).

| range | contents |
|---|---|
| 0x10001000-0x10010060 | game code (the plugin's controllers first) |
| 0x10010060-0x100100d2 | Kernel/property thunks (vftable entries) |
| 0x100355b8-0x10035660 | MessageNet thunks (CMessage vftable) |
| 0x100461e6-0x10046884 | Utils `Trace` and MSVCR71 `_purecall` thunks, then the CRT: dllsupp, atonexit, ti_inst (between the `??0exception(const&)` and `_CxxThrowException` thunks), ftol2, chkstk, crtdll, secchk, alldiv, allmul, aullshr, ehvecdtr, dllmain, sehprolg, seccinit |
| 0x10046884-0x1004d6e0 | game code loaded **after** the CRT (with the WS2_32 `__WSAFDIsSet` thunk) |
| 0x1004d6e0-0x1004de9a | `.text$x` (10 EH handlers) and `.text$yc/$yd` |

How the blob reproduces it (es_actblob):
* The thunk clusters inside game code are carried as blob bytes (their `jmp [IAT]` becomes an
  `__imp_` relocation), so link generates only the thunks the CRT region needs.
* The code after the CRT is a second blob object packaged as a library searched after
  msvcrt.lib (`lib_objects`), together with its `.rdata` (0x10055464-, after the CRT scope
  tables). Its 4-byte `.bss` (0x1006d070, align 8) also comes after the CRT's `.bss` and before
  the commons.
* **Pass-2 imports.** The hint/name order continues after `?terminate` with WSAIoctl,
  ExitProcess, the CRT's DisableThreadLibraryCalls/GetCurrentThreadId/... and then `_cprintf`,
  `gmtime`, `rename`, `remove`: the late game library referenced them in pass 1, after the
  WS2_32/KERNEL32/MSVCR71 libraries had been searched. They are referenced through weak aliases
  (es_actblob `late`, LateLib `mplate`; its prodid-0 Rich record is removed in POST).
* **OLDNAMES:** `_cprintf` is referenced as `cprintf` (alias). Rich has three 105/2067 records:
  the other two are phantom aliases (`phantom_names`; `__imp__strdup`, `__imp__stricmp`).
* **Libraries:** WS2_32 and WININET from the PSDK (Feb 2003), with the hints patched to the
  original's (`HintLib`: the PSDK WS2_32.lib gives WSAIoctl hint 40, the original 39); the
  93/2179 x6 and 93/3077 x15 records then match without an all-phantom DLL.
* **Phantoms:** Import0 296 = 203 imports + 93 phantoms; placement `es_iatfit.py fit 93 --seed 3`
  (`layouts/multiplayer_phantoms.json`, 135 model mismatches; seeds 1-7 give 131-135).
* **`.reloc` ballast** 3173 (3352 without phantom stubs; measured).
* The game's `operator delete` (0x100014d0, `jmp [EngFree]`) also serves ti_inst's `??_E`.
* `.CRT$XCAA` holds seccinit's `__security_init_cookie` (0x10058004); 16 `.CRT$XCU` slots.

## Splicing (tools/es_splice.py)

`cfg['splice']` lists reconstructed TUs. Each is compiled as sh3match compiles it, and every
function its sh3match report marks MATCH replaces the blob bytes at its address (its compiled
section and relocations; targets bound by the original address). The relinked image is unchanged
when the splice is right. The same mechanism is used by EnvSim and SH3Collisions.

## Fitted, not recovered

* The phantom import names and placement (`multiplayer_phantoms.json`), including the two
  OLDNAMES alias names.
* The late-library split of the blob and the weak-alias device for pass-2 imports (layout devices
  that reproduce the load order, not source).
* `NetworkMonitor.cpp`: file and member names (the class ID, strings and layout are attested);
  the virtual names DrawGraph/Update.
* The 140 empty Rich objects of the layout.
* `MultiplayerShared.h` (FITTED): `IMessengerStats` (a view of `MsgNet::IMessenger` with
  MessageNet's own types for slots 7, 15, 16) and `IIDManagerServer` (slot 18, `IsServer`, as
  `bool`), used through casts because the client view in IMessageNet.h has placeholder signatures
  there; the header and its name.
* `NetworkTester.cpp`: the file name, `TMPCreator` (name), the member names; `NetworkMonitor::Sample`
  (helper name; its shape is what the code requires).
* Third pass: the file names `Master.cpp`, `Lobby.cpp`, `SessionInfo.cpp`, `LobbyRemote.cpp`,
  `MPStream.h` and every class/member name in them except `CLobby` and the runtime class names; the
  views of the objects of other TUs (slot placeholders, `// FITTED` in the sources); Master's
  `MasterInstance`/`QueryClientInterface` inline helpers (FITTED: why the original has both an inline
  and an out-of-line form is unknown).
* The game-service project: the directory name `GameService`, `GameService.h` and all names in the
  library sources except the six file names; the blank lines that keep `__LINE__`.
* Fourth pass: the file names `Client.cpp`, `Replay.cpp`, `Pages.cpp`, `Pages.h`, `PageNetSession.cpp`,
  `LobbyLan.cpp` and every class/member name in them except CClient, CReplayReader and the runtime
  class name; the views of other TUs' objects (IGSClient, CGSBitStream, IMasterView,
  IClientPlayersView, IReplaySource: slot placeholders); the STL stand-ins `UseClientContainers`,
  `UseRemoteSessions`, `AddLanSession` and the element views `SLanSession`/`SRemoteSession` (only
  their sizes are attested); `CMPStream::Check`; the `reloc_ballast` retune (3143).
* Fifth pass: the file name `FileTransfer.cpp` and every name in it except `CFileMessage` (the
  templates `TMPCreator`/`TMPMessage`/`TMPObject`, `CMPQueuedMessage`, `CGSDownload`, `IGSDownload`,
  `CFileEntry`, `BuildPath`, `ReleaseDownload`, field names); its IClientPlayers view (placeholder
  slots); `SStartInfo`, `IGSClient::SetStarted`, `CClient::m_nStartParam`; MPStream.h's
  `CMPStream(buf, n, writing)` constructor, its +0x14 store and the `m_n1C/m_n20` tail, and the names
  `WriteBytes`/`ReadBytes`; the `goto` loop in BuildPath (item 6 device); the `reloc_ballast` retune
  (3137).
* Sixth pass: the file names `Lobbies.h`, `PageModes.cpp` and every class/member name in the lobby and
  page code (`CLobbyRemote`, `IRemoteLobby`, `CGSConnectInfo`, `CGSLobbyRemote` and its six base views,
  `SRemoteSession`, `SGameData`, `CRemoteSessions`/`CLanSessions` with `Reset()` standing for the
  inlined `_Tidy`, `CLobbyLan`, `CGSLobbyLan`, `CPageModeA/B/C`, `PAGE_LOCAL_SLOTS`, `Abort`,
  `IReplayWriterView`, `ILobbyView`, `IRemoteLobbyView`, the session page's clear/poll members and the
  helpers `GetConnection`/`GetLobby`/`GetRemoteLobby`); the library views (slot placeholders; inline
  empty virtuals that stand for the ICF survivors 0x10006780/0x10006790/0x100067a0/0x10006d10/
  0x10006d20); `CMPStreamData` (a POD mirror of CMPStream for the statically initialised ping
  streams); the `#pragma inline_depth(0)` around `CLobbyRemote::GetURL` (gone in the seventh pass: the PCH); `CPageBase::GetC`/`GetB`/
  `~CPageBase` out of line and the `QueryMaster` shape; the name `CreateGSDownload` in FileTransfer.cpp.

* Seventh pass: `StdAfx.h`/`StdAfx.cpp` (names and the include list `<string>`; the PCH itself is
  attested by the imported string calls) and the choice of PCH users (only the TUs with evidence);
  every name in the new Replay.cpp code (`SChunkData`, `SReplayFileHead`, `STimer`, `SReplayStream::Reset/
  Init/Begin/End`, `SerializeHead`, `SerializeBytes`, the record fields, `Format`/`Parse`) except
  CReplayReader; the Pages.h views (`IConnectionView`, `IConverterView`, `SSavePaths`, `QueryConnection`,
  the new IMasterView/IRemoteLobbyView/IReplayWriterView slots and fields), the session page's
  `Request2..6`, `PollGame` and the state handler names.
* Eighth pass: the `__forceinline` keyword and the `m ? m->GetClient() : 0` shape of the Pages.h query
  helpers (`QueryMaster`, `QueryConnection`, `QueryPlayers`, `QueryBarriers`; required by the code, form
  fitted); every new Pages.h view and name (`IBarrierView`, `IPageDownload`, `IRecorderView`,
  `IReplayOpenView`, `IIDManagerFlag`, `IIDManagerNet`, `SLobbySession`, `SClientPlayer`,
  `SSessionDescView`, `SStartParams`, the `SServerInfo`/`SGameData`/`SRemoteSession` copies, the new
  IMasterView/IConnectionView/IClientPlayersView/ILobbyView/IRemoteLobbyView slots, `CPageRecord::GetPort`,
  `GetMasterInstance`/`GetClientInterface` declarations), the handler names (`PollLobby`, `PollStarting`,
  `PollLoading`, `PollConnecting`, `CopyPlayers`, `StartRecording`, `Request2..6`), the casts of the session
  records to `CPageRecord`, the `goto top` of Request4 (item 6), `case 0` and the case order of Leave (the
  jump table's order is attested, the source form is not); GameServer.cpp's class view and every name in it
  (`SPeerLink`, `SListener`, `SPlayerTable`, `SGSSocket`, `STraceLog`, `SGSRegistry`/`g_GSRegistry`,
  `IGSHandler`, `CGSItem`/`CGSItemBig`, `TGSList` and its explicit instantiations, `SGSQueue`,
  `GSClearString`, `AcceptPeer`, `Dispatch`, `Close`, `Accepts`, `Reset`, `Log` as a static member), the
  plain `vsprintf` declaration, the blank lines that keep line 363, and GameService.h's `m_n80C`,
  `SetState`, `SetOption`; NetworkTester's TU-local stream helpers (`WriteIntI`, `ReadIntI`,
  `SerializeIntI`).

* Ninth pass: the file names `GSSelect.cpp`, `GSNames.cpp`, `GSConfig.cpp`, `GSIniFile.cpp`, `GSSdk.h`, the directory name
  `GameServiceSDK` and every class/function/member name in them; PageModes.cpp's new views and names
  (`Sync`, `Start`, `Run`, `Save`, `CPageModeC::Load`, `SLoadPaths`, `SLoadInfo`, `ILoadWriterView`,
  `IReplayReaderView`, `IReplayWriterRunView`, `IRecorderRunView`, `IMasterRunView`, `IIDManagerWalk`);
  NetworkTester's `g_nStaticA`/`g_nStaticB` (names; the values and addresses are attested), the unrolled copy
  loop and the doubled subtraction (forms required by the code), `MP_VK_F9`, DrawGraph's parameter names;
  ServerPlayer's member function names and the views `SGSUdpSocket`, `SGSMessage`, `g_GSPacket`, `GSLog`,
  `m_b80C`; the `? true : false` returns (form required by the code).


* Tenth pass: the file names `GSService.cpp`, `GSTask.h`, `GSBitStream.cpp/.h`, `GSMessage.cpp/.h`,
  `GSPacker.cpp`, `GSTimer.cpp`, `GSTrace.cpp`, `GSPlayerList.cpp`, `ClientPlayerList.h`.  Every class, member and
  function name in them, except CStaticMessage, MakeMsg, ReadMsg and ClientPlayerList: CGSTask, CGSService,
  IGSService, CGSItemBase, CGSBitStream's members, SByteFifo's members, CGSPacker and the Pack/Unpack names (taken
  from GSNames.cpp's message names), SGameResult/SResultEntry, CGSTimer/CGSHiResTimer, STraceLog's members, GSLog,
  g_bGSConsole, CGSPlayerList and its members, ClientPlayer's `OnRemove`/`Copy`/`Reset`/`m_nId`.  Also fitted:
  the inline helpers `CanRead`/`CanWrite` and `CStaticMessage::Is` (forms required by the code); the split `if`s
  and the `found`/`break` form (forms required by the code); the in-class inline accessors of ClientPlayerList and
  the compact layout of its first lines (line 30); the GameService build.json flags `/O2` without `/Ob1` (the
  evidence is the inlined deleting destructors).  The SDK range is a fitted blob of original bytes (a third-party
  library).

* Eleventh pass: the file names `SimpleCrypt.cpp`, `GSByteOrder.cpp`, `ClientPlayer.cpp`, `GSItem.cpp/.h`, `GSString.cpp`,
  `GSTimerBase.cpp`, `GSLobbySettings.cpp`, `GSResult.cpp`.  Every class, member and function name in them is FITTED except
  CSimpleCrypt, InitScrambleMatrix and ClientPlayer.  Also fitted:
  * the split of 0x100417e0-0x10041d66 into four objects.  The evidence is the calls that are not inlined.  The file
    boundaries follow it;
  * the `= 0` initialisers of SimpleCrypt's statics, which give the .bss order;
  * the inline helper `SGameResult::SameCount` and `memset(this, 0, 0x21)` in `CSessionDesc::Clear` (forms required by the code);
  * the `SPlayerTimer` view in GSItem.h and the virtual name `CGSItemBase::Release`;
  * the key tables and the permutation index list, written out from the binary as data.

* Twelfth pass: the file names `GSLink.cpp/.h`, `GSConnect.cpp`, `GSLobby.cpp/.h`, `GSSession.cpp/.h`, `GSSessionList.cpp`,
  `GSLinkMsg.cpp/.h`, `GSLobbyMsgs.cpp`, `GSLobbyInfo.cpp`, `GSService.h`, `GameLobbyLan.h`, and every class, member and
  function name in them except GameLobbyLan (the message type names LOBBYSESSIONNEW.. are attested strings).  Also fitted:
  * the object split of 0x10041d70-0x10044b05 (eight objects; the evidence is the out-of-line calls under /Ob2) and the
    choice of GSResult.cpp for the global timer `g_GSTimer` (evidence: its `.bss` address and XCU slot);
  * the views of other objects' classes (SByteFifo, SPlayerLink/SGSSocket, SGSAddress/SGSAddr/SGSResolver, SPlayerQueue,
    CGSTimer, CGSHiResTimer, the settings) and the `extern const` session constants `g_nGSSession*`;
  * the `CGSLinkSettings` destructor defined in GSLink.cpp (ICF-folded with 0x10038650);
  * forms required by the code: Dispatch's `goto top` and `CGSLinkMsg *msg` local, OnSession's `list`/`id` locals and the
    shared tail, `Open`'s `return 1`.

* Thirteenth pass: the file names `GameClient.h`, `GameLobbyRemote.h`, `GSLobbyInfo.h`, `GSPacker.h` and every class,
  member and function name in the new code except CGameClient, ProcessMessage_UDPAddress, Poll_ReadTCPMessages and
  GameLobbyRemote (the interfaces `IGSClient`, `IGSClientCallback` and their slot names, `GSPackParam`/`GSUnpackParam`,
  `GSStartup`, `GetSessionNew`, the handler names).  Also fitted:
  * the interface base `IGSClient` of CGameClient (required by the layout: the vptr is not padded);
  * the `m_Pad9`, `m_SendPad`/`m_RecvPad` and `m_Buf[0xc00]` fillers and the `AddrA`/`AddrB` casts of ClientPlayer's
    address blobs;
  * the `GS_CLASS_*` include guards and the header moves (GSLink.h, GSLobbyInfo.h, GSPacker.h);
  * GameService.h's extended views (`ClientPlayer` fields, `SPlayerLink`/`SPlayerTimer` members, `SetMode` as the bool
    view of SetOption) and the `(short, bool)` NotifyJoin/OnJoin parameters;
  * forms required by the code: OnSessionNew's `list` local, Ping's and the client's split `if`s, the `n != Send()` tail.

* Fourteenth pass:
  * the from-source link's devices (layouts/multiplayer_src.py): the SDK blob es_sdk.obj and its ranges (third-party code,
    original bytes), the place of StdAfx.obj, es_order.obj with the hybrid's phantom model less the phantoms the compiled
    objects stand for, the `.reloc` ballast 2927, the weak aliases of mpsrc_alias.obj and the placeholders of mpsrc_fill*.obj
    (stubs, data bytes, sizes, places), the 94 empty Rich objects;
  * Master.cpp: the page objects' views (CPageNetSession/CPageModeA/B/C with filler arrays, the view's virtual `~CPageBase`)
    and the names `g_PageModeAObj`, `g_PageModeCObj`, `g_PageModeBMain`, `g_MasterClassData` (a clorder.py solve for the
    `.bss` order);
  * the file name `GSLinkPack.cpp` and the split itself (the evidence is ReadMsg's out-of-line calls);
  * GSService.cpp's `GSNewLobbyInfos` and its `#include "GSLobbyInfo.h"` (the array new that emits the strong `??_E`;
    the original function is not attested);
  * forms required by the code: the result locals with `break` in FindPlayer and Find.

* Fifteenth pass:
  * the file names `GSSocket.cpp`, `GSSocket.h`, `GSAddress.cpp`, `GSRegistry.cpp`, `GSTimerBase.h` and every class, member and
    function name in them (`CGSSocket`, `CGSAddress`, `SGSInAddr` (a 0x14-byte sockaddr record), `CGSRegistry`, `CGSIdMap`,
    `CGSPlayerTable`, `GSSOCK_TCP/UDP`), the object split (socket / address / registry: the out-of-line calls under /Ob2);
  * GameServer.cpp: the member names of CGameServer, the empty callbacks `vf05..vf14`, `Stop`, `SetInfo`, the views of the
    members' classes (names and sizes are the defining objects'), CGSItemBig/CGSItem, the list template's base and `Release`,
    the member-level instantiation of `TGSList<CGSItem>::Find`;
  * forms required by the code: Reset's `SGSInAddr *a` local, the split `if`s of ParseIp/Resolve/Add, Accept's nested success
    path, the `n = -1` result locals, `? true : false` in IsPending/Listen, the id map's byte loop, Find's `p` local;
  * the from-source `.reloc` ballast 2801 and RESIDUE_MAX 375,650.

* Sixteenth pass:
  * the file name `GameServer.h` (the views of the server members' classes, moved out of GameServer.cpp) and the
    `<winsock2.h>` include of GameServer.cpp;
  * every new CGameServer member name (`Process`, `Open`, `CloseSockets`, `SendToPlayer`, `SendToOthers`, `SendToAll`,
    `SelectSockets`, `LockSession`, `SetMaster`, `ChooseMaster`, `DropPlayer`, `CheckTimeout`, `DisconnectAll`, `ReadPlayers`,
    `SendLockState`, `DestroySession`, `CheckResults`, `CheckPlayers`, `ReadTcpMessages`, `ReadUdpMessages`), the handler view
    slots `OnMaster`/`OnLock` and `hv1..hv5`, the session-record view fields (`m_Addr`, `m_Host`, `m_nPort`, `m_b61`, `m_nStart`);
  * forms required by the code: SetMaster's `changed` flag and `g` local, the `(unsigned short)m_n8` argument;
  * the from-source `.reloc` ballast 2744 and RESIDUE_MAX 373,150.

* Seventeenth pass:
  * every new CGameServer member name (`HandleMessage`, `ReadTcpMessages`/`ReadUdpMessages` bodies, `OnServerTime`, `OnLockSession`,
    `OnKick`, `OnServerPing`, `OnPlayerData`, `OnStartGame`, `OnConnectionInfo`, `OnForward`, `OnUdpConnect`, `OnGameResult`,
    `OnSessionInfo`, `SendServerTime`, `RequestLock`, `Kick`, `SendServerPing`, `SetPlayerData`, `SetConnectionInfo`, `StartGame`,
    `SetSessionInfo`, `UdpReady`, `Route`, `SendToOtherPlayers`, `SendToPlayers`, `SendToSpectators`, `SetGameResult`,
    `OnRegister`, `OnUdpAddress`, `m_UdpBuf`), the inline `GameStateName`, `TGSList::Add` and `CGSItemBig::Clear`;
  * GameServer.h: `SGSMsgHeader` as CStaticMessage's base at +4 (required by the `msg ? msg + 4 : 0` conversions; name and
    form fitted), the handler view slots `OnUdpReady`/`OnPlayerData`/`OnSessionInfo`/`OnGameStart`/`Filter`/`hv9`/`hv10`, the
    session view's `m_Info`, the packer view's new declarations; the CGameServer slot signatures `vf07(unsigned short)`,
    `vf08(unsigned short, void *, void *)`, `vf11(char *)`, `vf12(bool)`, `Accepts(SGSMsgHeader *)`;
  * forms required by the code: StartGame's cached `n`, OnPlayerData's `id` local, SendServerTime's `now` local, Disconnect's
    nested success path;
  * the from-source `.reloc` ballast 2635 and RESIDUE_MAX 371,450.

* Eighteenth pass:
  * GameServer.cpp's source order (the A/AcceptPeer/H/B layout above, chosen to reproduce the emission order; the original
    order is not attested) and the blank lines before line 363;
  * the explicit specializations of TGSList's Find/Clear/Add/constructor, the `__forceinline` generic constructor, the
    `__declspec(noinline)` Big-list constructor and list destructor, `typedef CGSItemBase CGSItem`, `~CGSItemBig() {}`;
  * the names `RegisterPlayer`, `Create`'s parameter names, `ReportResult` (`__forceinline`, form required by the code),
    `TGSList::Get`, the handler view slots `OnNewPlayer`/`OnPlayerLeft`/`OnResult`, `Dispatch(char *, bool)`/`Handle`,
    the CGSSession/SGameResult view fields in GameServer.h;
  * forms required by the code: the pointer/id locals of OnUdpAddress and OnRegister, the declaration order in ReportResult,
    the store order in Create and CheckResults;
  * the from-source `.reloc` ballast 2575 and RESIDUE_MAX 354,190.

* Nineteenth pass:
  * `SimpleCrypt.h` (file name, the `m_Pad` filler), the names `GetMessageCount`, `g_nGSSessionName`, the signatures of
    CClient's empty callbacks (from the survivors' `ret n`), SServerInfo's empty destructor, the places of `g_bGSConsole`,
    `g_GSPacket`, `g_GSSelectTimeout` and the session constants (from the .bss/.rdata order);
  * multiplayer_src.py: the compiled phantoms standing for fitted phantoms of any DLL; the `.reloc` ballast 2738 and
    RESIDUE_MAX 354,440.

* Twentieth pass: FileTransfer.cpp's `SerializeBytes` helper (an inline that pushes the chunk arguments once) and the names `m_n2C`/`m_n30` (size/sent, now unsigned); the writer's slot 8 name `SetOffset`; the `GetInterface`/`GetB` bodies (their shape is attested only by the ICF survivors 0x10009ca0, 0x1003e630); SessionInfo.cpp's bit stream view signatures; `CReplayMux::Write`'s stream pointer locals and bool flags.

* Twenty-first pass: the address order of the out-of-line controller members (Client, Lobby, NetworkTester, Master: the source order is FITTED to the emission order); the `KERNEL_DEFER_OPERATORS` include point after OnSend; `SStartInfo() {}`; LobbyLan.cpp's inline copy of CMPStream::ReadInt and its place after Process, LobbyRemote.cpp's `inline` on it; CreateSession's `unsigned char` (GSbool) return and `== 1`; the `= { 0 }` of the LAN ping buffers; the out-of-class `inline` of CClient::GetCallback and of Master's Release members (forms required by the code).

* Twenty-second pass: Format's `in_addr` view of the address and the `SGSInAddr *p = &m_Addr` locals of Set/SetFrom/Lookup/SetBroadcast (forms required by the code); SetBroadcast written out with Set's body (the original inlines Set; FITTED form); the duplicated failure block of KeepAlive and the shapes of Purge/MakeName (forms required by the code); the out-of-line CLobbyLan vf08/vf14/vf12/vf13/vf18 after OnLeave and the in-class `CGSSettings() {}`/`IGSService() {}` constructors (forms required by the emission order).

* Twenty-sixth pass (forms required by the code):
  * GSSocket's `else n = -1;` and Send's in-block returns;
  * PollUdpAddress's `int id` and PollTests' loop form;
  * GameServer's `counting` flags, OnSessionInfo's negated re-test, ReadUdpMessages' `volatile bool more` and its
    `if (..) do .. while` body, ChooseMaster's two ifs and `>= 3`;
  * the byte loops of GSLinkMsg Clear/AddString and SimpleCrypt, WriteMsg's field-local order, the two volatile flags of
    CGSRegistry::Receive, Scramble/Unscramble's `left` local.

* Twenty-eighth pass: `CMPStream`'s default constructor and empty destructor (MPStream.h; attested by the ping streams'
  `.data` bytes and XCU slots 3/4; the form of the stores is FITTED).  The sixth pass's `CMPStreamData` POD mirror is gone.
  `.reloc` ballast 2734.

* Twenty-fourth pass: the `SChunkData *d` local of ~SReplayChunk and ReadChunk's definition before Close (forms required by the code and the emission order); Write's `ps[k]` source array, the `head` block and `cbuf`; NetworkTester's `WriteFloatI`/`SerializeFloatI` helpers and the `while` loop over the four values (forms required by the code).

## Open items

* The IAT order (141 slots): the WS2_32 ordinal imports have no hint/name entry, so their load
  order is unknown to es_iatfit; a better phantom search.
* (Closed in the fourth pass: no TU needs /EHsc.)
* NetworkTester: CNTMessage::Serialize (STUB; Action, DrawGraph and BeforeRender match since the ninth pass).
* Client: STUBs Receive (0x10001eb0: the callee-saved ranks of this/m/prev/type differ; four loop
  forms tried) and OnReceive_PlayerLeft.  FileTransfer: STUBs Serialize, SendFile, Send (sixth pass:
  a named `path` local and an `int` flag do not move the constant push), WriteString (sixth pass: four
  failure-block forms tried);
  0x10004091 (a tail of Serialize).  (XCU 3/4: the ping streams, twenty-eighth pass.)
* Lobbies (sixth pass): STUBs `CLobbyRemote::Download` 0x10005460 (item 20), the remote lobby's
  constructor 0x10006510 (seventh pass: the string imports are solved by the PCH; two vptr stores are
  scheduled differently) and `CLobbyLan::Process` 0x10006e40.
* Pages (eighth pass: every session-page handler written): STUBs PollJoining 0x1000c900 (item 20: `this`
  and the GetRuntimeClass cache swap ebx/edi), PollConnecting 0x1000d8f0 (98%, the inline memcmp's
  `mov ecx, 9` order), `CPageBase::StartGame` 0x1000c2a0 (the local pages' large handlers match since the
  ninth pass).
* NetworkTester: CNTMessage::Serialize written (STUB, eighth pass; constant/flag registers).
* Replay: the recorder's Write; STUBs ReadChunk 0x1000b740, the writer's Open 0x1000bb20 and
  SendNetChunk 0x1000bc20 (seventh pass).
* The PCH: whether the other controller TUs were /Yu compiles too (eighth pass: no other TU calls an MSVCP71
  member, so no evidence either way).
* Lobby `Init` (register near miss), SessionInfo `Clear`/`Pack`/`Unpack`.
* The game-service library: the per-object map (~125 objects; eighth pass: 51 evidence segments from
  `mp8_gsmap.py`, 550 loose ones) and everything but the factories, GameServer.cpp's 11 functions,
  ServerPlayer.cpp, GSSelect.cpp, GSNames.cpp and the SDK's GSConfig.cpp (ninth pass).  Next candidates: the
  object after GSNames (0x10045f20-0x100461e6, a class with a virtual base, vftable 0x100553bc), the client's
  message packers in ClientPlayerList.cpp's range (0x1003f180-: a bit stream at +0x908, `Send` 0x1003ec00), the
  SDK's configuration file class (0x10010350-, ctor 0x10012230).  GSSelect's `??_G` (STUB, above).
  **Tenth pass:** the 0x10045f20 object, the packers, the stream, the message/fifo, the timer, the trace, the
  player list base and ClientPlayerList are done, and GSSelect's `??_G` matches.  The SDK is out of scope (a
  third-party blob).  Next `.\Source` candidates:
  * the CSimpleCrypt object 0x10040960-0x100413e3 (with SPlayerQueue);
  * the helper object from 0x100417e0: htons/ntohs, the big-endian helpers, the string helpers 0x10041bf0..,
    CGSItemBase 0x10041af0, ClientPlayer 0x100418c0..0x10041ac0, the timer base 0x10042240-0x10042310, the result
    object 0x10045450..;
  * the 0x1d8-byte class derived from CGSService (vftable 0x10054f68, 0x100443a0-0x10044a00).  Its `??_E` is
    0x10046170, at the end of GSService's object, which suggests that GSService.cpp has a `delete[]` of it.  That
    `??_E` is not written.
  * GameClient (0x100359e0-0x100381c3), the lobby settings 0x10038560-0x10038660, GameLobbyLan, GameLobbyRemote;
  * the vtordisp thunks of GSService (0x10046000, 0x10046010, 0x10046150, 0x10046160: compiler-generated, not
    annotated).
  The controller STUBs (item 20) were not attempted in this pass.
  **Eleventh pass:** done: the CSimpleCrypt object (Scramble/Unscramble STUB), the helper range (four objects), the
  timer base, the lobby settings 0x10038550, the result object, GSService's vtordisp thunks, SessionInfo `Clear`.
  Still open:
  * the service class at 0x100443a0-0x10044b10 (a CGSService with the settings record 0x100443a0-0x10044401, a TCP
    link, two ciphers, a timer, the 0x1d8-byte class's array).  Its own small members are easy, but they need
    CGSService in a shared header;
  * `??_E` 0x10046170 of the 0x1d8-byte class (dtor 0x100442a0, vftable 0x10054f68).  It is the COMDAT copy of
    GSService.cpp's object, and no code of that object makes such an array: unexplained;
  * the class with a virtual base at 0x10041d70-0x10042233 (vftables 0x10054d90-0x10054dd8; it uses the lobby
    settings and the hi-res timer);
  * 0x10042330-0x100443a0;
  * GameClient, GameLobbyLan and GameLobbyRemote (only their factories are written);
  * the global timer 0x1006c048 (XCU 16): its `$E` calls the constructor out of line, so it is defined in another
    object.
  The controller STUBs remain, except SessionInfo Clear.  Download was re-tried (item 20 calibration, no flip).
  **Twelfth pass:** done: the service class 0x100443a0- (GSLink.cpp, CGSService in GSService.h), the virtual-base class
  0x10041d70- (GSLobby.cpp), 0x10042330-0x100443a0 except three large functions (six objects), GameLobbyLan beyond the
  factory (19/19), the global timer (GSResult.cpp).  Still open:
  * `??_E` 0x10046170 (above);
  * the lobby message's packer 0x10043460, WriteMsg 0x10043820 / ReadMsg 0x10043a00, the handler's virtual 0x10043c90;
  * STUBs: GSLink Dispatch/KeepAlive (97%), GSSession FindPlayer, GSSessionList Find, GSLinkMsg Clear/AddString;
  * GameLobbyRemote (0x10038f00-0x10039df0: `GameLobbyRemote : CGSLobby, IGSLinkCallback` with a CGSConnectService at
    +0x95fc, a message, the handler, a session record and the 0x1d8-byte record; needs GSLink.h to use GSLinkMsg.h's message
    class) and GameClient (0x100359e0-0x10037e90, 53 functions): only their factories are written;
  * the controller STUBs of the task list (StartGame, PollJoining, PollConnecting, Process, CNTMessage::Serialize, Lobby Init,
    SessionInfo Pack/Unpack, Client Receive/OnReceive_PlayerLeft, FileTransfer's four, the recorder's Write, ReadChunk, the
    writer's Open/SendNetChunk, the CLobbyRemote ctor, SimpleCrypt Scramble/Unscramble): not flipped.
  **Thirteenth pass:** done: GameLobbyRemote (29/29), GameClient (66/76), the packers 0x10043460/0x10043640, the
  handler's `??_G` and GetSessionNew.  Still open:
  * `??_E` 0x10046170 (above; the vftable references it);
  * STUBs: GSLinkMsg WriteMsg (99%) / ReadMsg, GameClient's ten (Send 99%, SendToPlayer, Connect, OnServerTime, ...),
    GSLink Dispatch/KeepAlive, GSSession FindPlayer, GSSessionList Find, GSLinkMsg Clear/AddString, SimpleCrypt
    Scramble/Unscramble and the controller STUBs (none flipped this pass);
  * 0x10035660-0x100359e0 belongs to GameClient's object (the vftable has slots there), not to a separate object;
  * the IsString hint of a separate packer object (above).
  **Fourteenth pass:** done: the from-source link (`layouts/multiplayer_src.py`), Master's page objects (XCU 5-8), the packer
  object GSLinkPack.cpp (ReadMsg), FindPlayer and Find, `??_E` 0x10046170.  Still open:
  * the from-source residue (374,780): 37 STUB/DIFF functions (GameClient's ten, WriteMsg, GSLinkMsg Clear/AddString, GSLink
    Dispatch/KeepAlive, SimpleCrypt Scramble/Unscramble, the controller STUBs); the unwritten `.\Source` code
    0x1003b9f0-0x1003eab0 (the socket, address and resolver classes, CGameServer's constructor/Create/Disconnect: the
    server side is dropped until they exist) and 0x10044b10-0x10045450 (the registry of XCU 15, the player table);
  * the 48 view aliases (`mpsrc_plan.json` "alias"): unify the views with their definitions (factory signatures,
    SPlayerQueue = CSimpleCrypt, STraceLog's bool returns, CGSBitStream's unsigned ints, Master's and the pages' views);
  * XCU slots 3/4 (the two globals with empty destructors) are still not identified (done in the twenty-eighth pass);
  * `sRuntimeClass::IsKindOf` in the shared Kernel.h: the runtime classes' `CRuntimeProps::IsKindOf` call imports it, the
    original imports `sAutoList::IsKindOf` (a header guard edit, opt-in macro);
  * Import0 380 against 296: Client.obj's and StdAfx.obj's locale COMDATs import 52 MSVCP71 exports the original never
    referenced (which `<string>`/`<map>` use instantiates `use_facet` is not known);
  * the SDK TUs (GSConfig.cpp, GSIniFile.cpp) stay hybrid-only: the blob holds their bytes in the from-source link.
  **Fifteenth pass:** done: the socket and address objects (GSSocket.cpp, GSAddress.cpp; every socket/address view unified),
  the registry/id map/player table object (GSRegistry.cpp, XCU 15), CGameServer's layout, constructor and destructor (STUB).
  Still open:
  * GameServer.cpp's unwritten members (0x1003a0e0-0x1003b830, 0x1003b9f0-0x1003de1x: Init 0x1003c2e0, Create 0x1003b060, Stop
    0x1003d1b0, Shutdown 0x1003ddb0, SetInfo 0x1003c3b0, the message handlers dispatched by 0x1003d950, TGSList<CGSItemBig>::Add
    0x1003b7b0): until Init/Shutdown exist, AcceptPeer, ServerPlayer.cpp and the rest of the server side stay dropped in the
    from-source link;
  * the constructor's inlined TGSList<CGSItem> constructor; the STUBs of the three new objects (above);
  * Master.cpp's CGameServer view: `SetPort` is `SetPortA` there (windows.h's macro), GameServer.cpp's is `SetPort` (one alias
    and one placeholder);
  * Import0: `<string>` vs `<xstring>` in StdAfx.h/Client.cpp (above); XCU 3/4 (above);
  * the remaining 44 aliases (factory signatures, SPlayerQueue = CSimpleCrypt, CGSBitStream's unsigned ints, Master's and the
    pages' views, the ICF-folded empty destructors).
  **Sixteenth pass:** done: the IsKindOf import (source-local), the server side is linked again (Process and 15 more
  CGameServer members), 12 view aliases.  Still open:
  * GameServer.cpp's unwritten members: CheckPlayers 0x1003cb10, ReadTcpMessages 0x1003dca0, ReadUdpMessages 0x1003db20,
    CheckResults 0x1003bbb0, Create 0x1003b060, the message dispatch 0x1003d950 and its ~25 handlers (0x1003a460-0x1003a5b0,
    0x1003a730-0x1003ac30, 0x1003b260-0x1003b7b0, 0x1003bf90-0x1003c1e0, 0x1003c4e0-0x1003c810, 0x1003ceb0, 0x1003d250-0x1003d820);
    STUBs ChooseMaster, CheckTimeout, ReadPlayers (above);
  * the 32 aliases: SPlayerQueue = CSimpleCrypt (6; GSMessage.h and GameServer.h keep their own CSimpleCrypt views, a rename
    collides), the ICF-folded empty destructors (7, genuine), the factories CreateGSLobbyLan/Remote, Master's and the pages'
    views, CReplayRecorder/CReplayMux, CSessionInfo/SServerInfo, InitGameService/GSStartup, the CGSLobbySettings destructor
    (Lobby.cpp's view is not virtual);
  * Import0 380 (the `<string>` locale COMDATs, fifteenth pass); the STUB list of the fourteenth pass (not attempted).
  **Seventeenth pass:** done: gap2_unannot (one exact match), GameServer.cpp +27 (the dispatch, the TCP reader, 18 handlers and
  actions).  Still open:
  * GameServer.cpp: CheckPlayers 0x1003cb10, CheckResults 0x1003bbb0, Create 0x1003b060, OnRegister 0x1003ceb0, OnUdpAddress
    0x1003b410 (the P/E/I address log), SetGameResult 0x1003d4c0, 0x1003a730; STUBs ReadUdpMessages, OnSessionInfo (above),
    ChooseMaster, CheckTimeout, ReadPlayers, the constructor/destructor;
  * GameServer.cpp's function order (new members appended; address order would lower the from-source residue);
  * the STUB list of the fourteenth pass (not attempted this pass); the 33 aliases (32 above + `~SGameResult`, genuine ICF).
  **Eighteenth pass:** done: GameServer.cpp in address order (5 out-of-order notes left), every member written (71/77), the
  constructor/destructor and list destructors.  Still open:
  * GameServer.cpp STUBs: CheckPlayers and CheckTimeout (the `setne cl` test of `m_n220 != 0`), ChooseMaster, ReadPlayers,
    ReadUdpMessages, OnSessionInfo;
  * the remaining emission-order notes (the Big list's constructor waits for the item destructors; the in-class `Release`
    bodies);
  * the fourteenth pass's STUB list, the 33 aliases, Import0 380 against 296 (not attempted).
  **Nineteenth pass:** done: Import0 (295 of 296), 20 view aliases, 15 placeholders.  Still open:
  * the STUB list above (not attempted) and the per-object order gaps (cbp_order.py, not attempted);
  * aliases: `ClientPlayer::SetName` (the GameService.h/GSItem.h/GameServer.h views of ClientPlayer and CGSItemBase), the
    pages' `Update(float)`/`Poll(int)`; the nine ICF folds are genuine;
  * placeholders: CReplayConverter::Convert, CGSLobbyLan::CreateSession, CPageBase::GetB, CGSDownload::GetInterface,
    CGSBitStream::ReadBytes/WriteBytes, CReplayWriter::SetN8, the data at 0x1004ed74;
  * the hybrid's phantom model: 52 MSVCP71 + 4 MSVCR71 of its 93 phantoms are the `<string>` COMDATs (mp19_iatfit.py); a
    refit with them fixed would make the two links' phantom sets agree.
  **Twentieth pass:** done: six placeholders (Convert, SetOffset, GetInterface, GetB, the bit stream view), SendFile, Send,
  Pack/Unpack; Serialize and CReplayMux::Write written (STUB).  Still open:
  * placeholders CreateSession and the `"w"` literal (need CLobbyLan::Process and CLobbyRemote::Download to match);
  * the per-object order (Client.obj's in-class virtual runs, above), Serialize's chunk block, Write's registers;
  * the STUB list of the nineteenth pass except the five flipped; the aliases (SetName views, `Update(float)`/`Poll(int)`);
  * the hybrid's phantom refit (not attempted).
  **Twenty-first pass:** done: the controllers' emission order for Client (43 -> 11), Lobby (10 -> 3), NetworkTester (13 -> 8), Master (18 -> 6); CLobbyLan::Process; the CreateSession placeholder.  Still open:
  * the `"w"` placeholder (Download's register ranks, above); the STUB list of the nineteenth pass (none flipped);
  * Client's Receive/Disconnect/constructor deferral (`~SClientMsg` defined after its callers: the original compiles them in place), the order of FileTransfer, LobbyRemote, Replay and Pages (above);
  * the ICF survivors of the empty and `return 0` members: ours land in the first object that holds a copy (Client.obj's empty callbacks take the `ret` survivor at 0x10002810, Master's Clone/GetMode theirs), the original's are 0x100085e0, 0x100092f0, 0x10025290 and 0x10009ca0, although its Client.obj vftables show CClient overriding all 18 IClientEvents slots (its IClientEvents vftable is 18 `_purecall`s right after IClientMessages', 0x1004e414): the survivor rule or the original's form of those bodies is not known;
  * the two alias groups (SetName; Update/Poll) and the hybrid's phantom refit (not attempted).
  **Twenty-second pass:** done: GSAddress.cpp 18/19, KeepAlive, Purge, MakeName; LobbyLan and GSLink/GSService order. Still open:
  * the `"w"` placeholder (Download: see the twenty-second pass for what was ruled out); GetLocalIp's unfolded null test;
  * the vtordisp thunks/`??_G` placement of GSConnect, GSLink, GSService, GameLobbyLan, GameLobbyRemote (a deferred constructor shape: late-IL inlines, maybe a library PCH);
  * the STUB list of the nineteenth pass less the nine flipped; the ICF survivors and alias groups of the twenty-first pass; the hybrid's phantom refit (not attempted).
  **Twenty-sixth pass:** done: 15 functions, the `.\Source` sizes (GameServer.obj, GSSocket, GSLinkMsg, GSRegistry, SimpleCrypt), the SDK blob back at the original addresses. Still open in `.\Source`/Client:
  * at the original size but DIFF: GameClient Send (99%), SendToPlayer (66%), PollTests (99%, frame slots), ProcessPeerMessage (94%); GSSocket Send (93%); GameServer ReadPlayers (96%); GSLink Dispatch (97%); GetLocalIp (45%); Client Receive (8%; the goto-found form above is the next lever, it needs this/m/prev/type in edi/ebx/ebp/esi);
  * the ICF survivors of the GetB/GetIp group (Lobby.obj's copy against GSAddress 0x1003e630) and of GSLobby.obj's group; Download (the last placeholder).
  **Twenty-seventh pass:** done: Client Receive (flag logic fix), PollTests, SendToPlayer, ProcessPeerMessage, GSSocket Send; the
  link-made thunk copies (blob-defined thunks, DATA import members) and the `?EngFree` binding.  Still open:
  * GameClient Send (99%), GetLocalIp (45%), GSLink Dispatch (97%), ReadPlayers (96%), Download (one post-loop `this` reference);
  * Client.obj's order (Receive/Disconnect/ctor deferred: `??_GSClientMsg` needs IL before Receive);
  * XCU 3/4 (-0x40 of `.text$yc/$yd`) and the `.\Source` ICF +0x20: together they keep the late object (+0x24) and the tail shifted.
  **Twenty-eighth pass:** done: XCU 3/4 (the ping streams).  Still open:
  * the `.\Source` ICF +0x20 (link's unstable COMDAT sort, not fixable from the image): the late object stays +0x24
    (0x100468a8), `.text$yc` +0x30, `.text` 0x4ceca (+0x30);
  * `.bss` 8 bytes short before the late object's `.bss` (0x1006d068 for 0x1006d070);
  * Download's post-loop `this` reference (an inline member path helper does not supply it either), Client.obj's order;
  * GameClient Send, GetLocalIp, GSLink Dispatch, ReadPlayers (as in the twenty-seventh pass).

## Functional from-source build (P12, 2026-11-24)

`build_dll.py multiplayer OUT` builds the image from source alone (check_dll PASS), with the ubi.com SDK replaced by
a graceful stand-in (Q10 c) and every DIFF FUNC-EQ: docs/dll-rebuild/P12.md.  Source changes that the byte-level
layouts see too: the views now bind to the right functions (LobbyRemote.cpp's GSConfig names, Master.cpp's page
`Poll(int)` calls and its **swapped replay reader / writer views**, SessionInfo.cpp's CGSBitStream WriteString /
ReadString, GameClient.cpp's CGSItemBase::SetName), the CGSLobbyRemote view moved to GameServiceSDK/GSLobbyRemote.h, and the 19 STUB
annotations are FUNCTION annotations.  New TUs for the functional build only (not in the layouts): IcfFolds.cpp
(the seven ICF-folded empty destructors, CPageBase::GetC, SByteFifo::GetBuffer),
GameServiceSDK/GSLobbyStub.cpp and GameServiceSDK/Placeholder.cpp.  The view-alias device of multiplayer_src.py
(mpsrc_alias) has fewer names to bind; the code bytes of every compiled function are unchanged.
