# X1: the x64 audit (stage 3c)

Step X1 of STAGE3C_WORKPLAN.md: what has to change, per module, before the game builds and runs as x86_64. Done
2026-12-17 on branch `x64/audit` (from SH3-Modernization-x64 f7e788ac). No game source was changed; the build
plumbing it needed is listed in section 7 so that X2 can take it over or redo it.

The complete site list is **X64_AUDIT_SITES.tsv** (next to this file): one row per source line and class, with the
compiler's message and the source line. This document has the totals, the root causes, the risks and the order.

## 1. Method

1. A normal x86 build (`build_vs.cmd`, 557 translation units in 29 projects incl. sh3libm) leaves each project's exact
   cl command lines in its `CL.command.1.tlog`. `vs\x64\audit_compile.py` replays every one of them twice with the
   pinned toolset 14.44.35207: once with the x86 compiler, once with the x64 compiler (`bin\Hostx64\x64\cl.exe`,
   `/arch:SSE2` dropped: implicit on x64), both with `/w1` for C4311 C4312 C4302 C4267 C4244 C4826 C4334 C4319.
   A diagnostic counts when only x64 has it (same file, line, code), so the x86 build's own /W3 warnings are not
   findings.
2. The engine's layout assertions (934 `ENG_ASSERT_SIZE` / `ENG_ASSERT_OFFSET` / `ENG_STATIC_ASSERT`) are negative-size
   arrays: on x64 the failing ones stopped most TUs after 100 errors (first run: 490 of 557 TUs failed). The replay
   forces `vs\x64\audit_asserts.h` in first, which turns a failing assertion into warning C4996
   `SH3_X64_AUDIT_ASSERT_FAILS` at its line, so every TU compiles to the end and every failing assertion is listed.
3. Two TUs still hit the 100-error limit (Kernel/Load.cpp through `operator new(unsigned int, ...)`, game/SeaFFT.cpp
   through its `__asm`). They were compiled once more from a scratch copy of `src` with those two blockers patched
   (not committed), and their remaining warnings are in the list.
4. Patterns no compiler flags: a grep over all game sources (section 4).
5. Third-party and imports: `dumpbin /dependents` of every x86 image, the dynamic `LoadLibrary` calls, and an x64 build
   of libogg / libvorbis with `build_third_party.py --arch x64` (section 5).

Result of the replay: **x86 557 TUs, 0 failed; x64 557 TUs, 63 failed.** The 63 are: `vs\shared\ftol_compat.cpp`
(28 copies, x86-only by design), every Kernel TU and movietex.cpp (the `operator new` signature, cascading into
C2264 at each `new(__FILE__, __LINE__)`), Kernel/Math.cpp and game/SeaFFT.cpp (`__asm`), Intro/Windowless.cpp
(`GWL_WNDPROC`), and the sh3.exe TUs with hand-written size checks (MenuPages.h, 13 page `.cpp` files).

## 2. Totals

Distinct source lines per class (the TSV's `class` column; the class is a heuristic of the line, X3 confirms each):

| class | what | lines |
|---|---|---:|
| a | a pointer through an int interface: `Message(int, unsigned, unsigned)` arguments and result, `CreateInstance(list, unsigned id0, unsigned id1)`, `sRuntimeClass::Create`, `Query`, `SendCommand`, `OnSlotEvent`, `Connect(int ...)`, `Update(int, int, ...)` | 514 |
| b | a pointer kept in an `int` / `unsigned` / `long` field or array (section 3.2) | 402 |
| c | a cast in arithmetic, hashing, formatting, a string literal passed as an int, `_findfirst` handles kept in `long` (33), SOCKET / timer ids in `int` (13) | 101 |
| d | `size_t` / `ptrdiff_t` to `int` (C4267, C4244 `__int64`): mostly `strlen`, `std::vector::size()`, pointer differences; harmless at game sizes | 197 |
| assert | a layout assertion that fails on x64: 812 `ENG_ASSERT_*` lines, 26 hand-written size checks | 838 |
| e | compile errors: 177 lines, **8 root causes** (section 3.4) | 177 |

Per module (the source folder of the line; a header is counted once, in its own folder):

| module | a | b | c | d | assert | e (lines) |
|---|---:|---:|---:|---:|---:|---:|
| Kernel | 23 | 12 | 11 | 9 | 57 | 126 |
| property | 2 | 1 | 7 | 20 |  |  |
| StateMachine |  |  |  | 4 | 2 |  |
| MessageNet |  |  |  | 8 | 10 |  |
| FileManager |  | 3 | 2 | 29 | 12 |  |
| Utils | 12 |  | 1 | 8 | 3 |  |
| SimData |  |  | 3 | 2 | 56 |  |
| MissionEngine |  |  |  |  | 5 |  |
| DrawLib |  |  |  | 3 | 7 |  |
| Intro |  |  | 1 |  |  | 4 |
| anim | 8 | 1 |  | 1 |  |  |
| BezierWaypoint | 3 |  |  |  | 1 |  |
| Particles | 5 |  |  | 1 | 21 |  |
| EffectManagers | 1 |  |  |  | 10 |  |
| LipsSync | 6 | 2 |  | 3 |  |  |
| StateMachineCtl | 12 |  |  | 1 | 8 |  |
| EventCamera | 20 | 3 |  |  | 8 |  |
| camera (CameraBehavior, CameraManager) | 40 | 6 | 2 | 2 | 79 |  |
| Sound | 19 |  | 2 | 7 | 23 |  |
| SH3Sound | 45 | 5 |  | 1 | 6 |  |
| EnvSim | 12 |  | 1 | 3 | 115 |  |
| SH3Controllers | 19 | 9 |  | 4 | 143 |  |
| SH3Collisions | 46 | 15 | 3 | 5 | 45 |  |
| movietex | 1 |  |  |  | 2 | 10 |
| Multiplayer | 37 | 7 | 15 | 12 | 1 |  |
| SH3Sim | 72 | 193 | 3 |  | 147 |  |
| Sim (headers shared by SH3Sim / sh3.exe) | 11 | 4 |  |  |  |  |
| SH3 (sh3.exe: Game, Main, Pages) | 46 | 46 | 22 | 40 | 45 |  |
| game (sh3.exe) | 11 | 7 | 23 | 10 | 31 | 36 |
| Menu (sh3.exe) | 14 | 15 | 4 | 7 |  |  |
| Mission (sh3.exe) | 6 | 66 | 1 | 6 |  |  |
| sh3commands (sh3.exe) | 41 | 4 |  | 3 |  |  |
| Sensors (sh3.exe) | 1 | 3 |  |  |  |  |
| menubase (sh3.exe) | 1 |  |  | 8 |  |  |
| CommunityPatches |  |  |  |  | 1 |  |
| vs\shared (ftol_compat.cpp) |  |  |  |  |  | 22 |
| **total** | **514** | **402** | **101** | **197** | **838** | **177** |

## 3. Findings

### 3.1 (a) The message interface, and the `uintptr_t` mangling claim

`sVirtual::Message(int msg, unsigned int p1, unsigned int p2)` returns `int`; both parameters and the result carry
pointers in about half the messages. **358** declarations / definitions of `Message(int, unsigned int, ...)` and
**183** of `CreateInstance(sRuntimeInstance **, unsigned int, unsigned int)` exist; 514 call / cast lines are flagged.
Further int-typed interfaces that carry pointers: `sRuntimeClass::Create(name, list, unsigned, unsigned)`,
`CCameraManager::Query`, `SendCommand` / `SendGameMessage`, `CGame::OnSlotEvent`, `IClientConnection::Connect(int
addr, ..., int user, int password)` (strings as ints, Multiplayer), `CRadioReports::Update(int sim, int log, ...)`,
`CMapTools(int)`, the camera message structs `{ int m_nMsg; unsigned int m_p1, m_p2; }`, `sBind::user` (Kernel).

**The claim holds, with one trap** (checked with cl 19.44 x86 and x64, `dumpbin /symbols`):

| parameter type | x86 mangling | x64 mangling |
|---|---|---|
| `unsigned int` | `I` | `I` |
| `uintptr_t`, `UINT_PTR`, `size_t` | `I` (same name as today) | `_K` |
| `int` | `H` | `H` |
| `intptr_t`, `INT_PTR`, `ptrdiff_t` | `H` (same name as today) | `_J` |
| `ULONG_PTR`, `DWORD_PTR` | **`K`** (unsigned long: a different name on x86) | `_K` |
| `LONG_PTR` | **`J`** (long) | `_J` |

`?Message@C@@UAEHHII@Z` is the same for `(int, unsigned int, unsigned int)` and `(int, uintptr_t, uintptr_t)`, and an
`int` → `intptr_t` result keeps `H`. So `uintptr_t` / `intptr_t` / `size_t` (and the Windows `UINT_PTR` / `INT_PTR`)
keep every x86 export name and the x86 code; **`ULONG_PTR` / `DWORD_PTR` / `LONG_PTR` must not be used** in exported
signatures (they are `unsigned long` / `long` on x86). The same applies to exported data: a `long` member or variable
retyped `intptr_t` changes an exported *data* name (`J` → `H`), e.g. `CTypeID::m_lTypeID` if it were exported as data.

Consequence for X3: the virtual's parameter types must be the same in the base and every override, or on x64 the
"override" silently becomes a new function (on x86 both spell `unsigned int`, so nothing shows). The interface
change is therefore one mechanical commit across all modules (all 358 + 183 signatures), not module by module, and
the x64 compile should add `/w14263 /w14264` (member function does not override / hides a base virtual) to prove it.

### 3.2 (b) Pointers kept in integer fields

The fields with the most sites (TSV for all; declared type `int` unless noted):

| field | declared in | sites | serialised? |
|---|---|---:|---|
| `SSimAutoList::m_nMember` (the list entry's object) | Sim/Sim.h:281 | 76 | no (in memory) |
| `cmdr_AIShip::m_nShip` (+0xF8, the commanded `CSimUnit`) | Sim/AICmdr.h:297 | 76 | no |
| `cmdr_AIShip::m_nTargetPoint` (+0xFC, `CAIPoint *`) | Sim/AICmdr.h | 30 | no |
| `CGunCrewTask::m_nAATarget`, `m_nDeckTarget`, `m_nRangefinder` (`sUnitContact *`) | Mission/MisFight.h | 32 | no (the settings beside them are, field by field) |
| `sRuntimeInstance::ID[0..1]` reused as pointers (Kernel's bind hash entries, late-binding notify, Label.h) | Kernel/Kernel.h, Runtime.cpp | 15 | the IDs of chunks are 2 x 32-bit file values; the pointer uses are in memory only |
| `CTypeID::m_lTypeID` (**`long`**, 32-bit on Win64 too) holding a controller / zone / objective pointer | SimData/SimData.h | 11 | the ContactSample form writes it as 4 bytes (TD-13); for contacts it is a type id; the pointer uses are in memory |
| `m_nSoundCtl`, `m_nRackObj`, `m_nFireEffect`, `m_nMuzzleFlash`, `m_nWaitList`, `m_nEventCamera`, `m_nTorpedoSeen`, `m_nScanMark`, `m_nTargetPos` | Sim/*.h, SH3Sim | 25 | no |
| `CZonesCtrl::m_nOwner`, `CObjectRemains::m_nTemplate`, Debris `m_nOwner` | SH3Collisions | 12 | no |
| `sController::changedFlag` / `enableFlag` (bool pointers in ints) | Kernel/Kernel.h:1468 | 5 | no |
| `CSimManNet::m_nSaveNext` (the next world child InstantSave writes) | Sim/Sim.h | 3 | no (an iterator) |
| `CGameInfo::m_lastDetector` (`cmdr_AIFight *`) | game/gameinfo.h | 2 | no (not in CGameInfo::Serialize) |
| `CUnitPicker::m_units[6]`, `m_page`, `m_nUnitId`, `m_nSavedColors`, Multiplayer Pages.h `m_nOwner` / `m_nValue` / `m_nY` | Menu, SH3Controllers, Multiplayer | ~12 | no |

**Save / network structures holding pointers** (cross-checked with src/tests/layout/LAYOUT_TABLE.tsv, whose 333 rows
already give the x64 sizes): only one real case was found beyond what T5 settled.

* **`CAIPoint::m_pNotify`** (Sim/AICmdr.h:119, `union { void *m_pNotify; unsigned m_nFlags; unsigned char m_cFlags; }`)
  is written to saves and messages as one int (`SimPutInt(s, (unsigned)p->m_pNotify)`, SH3Sim/SimNetEx.cpp:296;
  `sContactMsg::m_nNotify`, SimMessages.h:293) and read back with `SimGetIntI(s, &p->m_pNotify)` (SimNetEx.cpp:349),
  which stores **4 bytes into an 8-byte slot** on x64 (upper half stale). The value is the flags word in practice;
  X3: serialise `m_nFlags` and clear the union first. The file format does not change.
* Everything else in the "save" / "net" rows that moves on x64 (CGameInfo, CMsgRecord, CPageBarracks, SReplayStream,
  CReplayWriter, CMessage) is serialised value by value; ContactSample is settled by TD-13 (x86 form on every build).
  The layout test's notes (src/tests/layout/run_tests.py NOTES) stand.
* `long`: **32-bit on Windows x64 as on x86** (LLP64), so the 189 `long` declarations (the `.dte` / `.isf` ints and
  others) keep their size; only a `long` that holds a pointer (CTypeID above, the `_findfirst` handles in 3.3) is a
  problem.

### 3.3 (c) Casts and handles

* **`_findfirst` handles kept in `long`** (33 sites: game/gameinfo.cpp 15, game/scene.cpp 2, 9 SH3 pages, FileManager
  BigFile / LocalProto, SimData Platforms / UnitsRoster, Sound/Playlist, Utils/Language): the handle is an
  `intptr_t` that the UCRT makes from a heap pointer, so on x64 the truncation is real and `_findnext` / `_findclose`
  would get a bad handle. Mechanical (`intptr_t h`), but every file list of the game goes through it: risk high if
  missed, effort small.
* SOCKET in `int` / `unsigned` (Kernel cServer 3, Multiplayer GameService / Lobby 6, plus 5 `INVALID_SOCKET`
  constant truncations in gssocket.cpp): small socket values in practice; fix with `SOCKET`.
* `SetTimer` id, `WPARAM` to `int` (SH3/Game.cpp, Main.cpp): harmless values; cast explicitly.
* Strings passed as ints: `(int)"ABC..."` (SH3/Game.cpp:1650 the font charset, PageSaveInGame), Kernel's
  `GetVSVersion` / `GetPSVersion` returning `(unsigned int)""` / a string, Multiplayer `Connect((int)"127.0.0.1", ...)`.
* Hashing pointers: Kernel's bind hash `HashFunc((unsigned int)this)`; truncation is fine for a hash, but the result
  type and the stored entry (3.2) must change.
* `(int)m_pOffset` in property.h / property.cpp: an offset kept as `void *`; becomes `(intptr_t)`.
* Debug formats: `CmdLog("p=%x,%x", p1, p2)` etc. (sh3commands, SH3/Game.cpp): once p1 / p2 are 64-bit, `%x` reads
  the wrong vararg width. Our own logger, so no C4477; 5 calls (SH3/Game.cpp:698, sh3commands CameraCmd.cpp:420, MenuCmd.cpp:103 / 139 /
  168) need `%Ix` / `%p` once the parameters are pointer-sized.

### 3.4 (e) Compile errors: the 8 root causes

1. **`operator new(unsigned int size, char const *, int)`** / `new[]` (Kernel/Kernel.h:204-205, Kernel/Object.cpp:21-22)
   and movietex.cpp:15's placement `operator new(unsigned int, void *)`: C2821 "must be size_t", and C2264 at every
   `new(__FILE__, __LINE__)` (~150 lines). `size_t` keeps the x86 names (3.1).
2. **Inline asm, Kernel/Math.cpp**: `copyoverlap` (rep movsb, overlapping copy: `memmove` semantics are different for
   dst > src; must copy forward byte by byte as rep movsb does) and `shiftright` (dword loop).
3. **Inline asm, game/SeaFFT.cpp**: 7 `__asm` blocks of SSE code (`SeaFFT_SSE` and helpers: movaps / shufps / mulps /
   addps). Note: the last block of `SeaFFT_SSE` uses eax / xmm2 left by the previous block. Intrinsics with the same
   operation order give the same bits (no FMA, packed single); a test against the x86 asm is needed.
4. **Naked x87 helpers, vs\shared\ftol_compat.cpp** (`_ftol2`, `_ftol2_sse`, `_ftoui2`, ...: VC7.1 cast semantics for
   the x86 images): x86 only by design; the x64 projects leave the file out. x64's casts are cvttsd2si (truncation;
   the 64-bit conversions differ from x87's for out-of-range values: see open question 5).
5. **`SetWindowLong(…, GWL_WNDPROC, (LONG)WndMainProc)`** (Intro/Windowless.cpp:593-619, 4 lines): `SetWindowLongPtr`
   / `GWLP_WNDPROC`, `g_lOldWndProc` a `LONG_PTR`. No other Get/SetWindowLong / GetClassLong in the sources.
6. **Hand-written negative-array size checks** (x86 sizes): 13 page classes (`size_check_CPage*`, PageUboat.h,
   PageLayout.h), Replay.cpp:545 (`sizeof(CReplayWriter) <= 0x8138`), EnvSim/CPEnvSim.cpp:56 (`offsetof(SEnvMgr,
   m_fog) == 0x2B8`, a GWX-compat offset). Make them x86-only, as the ENG ones (3.5).
7. **`MENU_PAGE_CLASS` placeholders** (SH3/MenuPages.h, 27 classes): Game.cpp registers the menu pages through opaque
   stand-ins `class X : MenuItem { char _data[size - sizeof(MenuItem)]; }` with the x86 object size, while the real
   classes are defined in the page `.cpp` files. 8 fail to compile on x64 (negative size); **the other 19 compile and
   are too small on x64**: Game.cpp's `new` would allocate the x86 size and the real constructor write past it (heap
   corruption). This is the most dangerous silent item of the audit. Fix: each page TU exports a factory (or Game.cpp
   includes the real headers), the placeholder goes.
8. **`_controlfp(…, _MCW_PC)`** (SH3/Main.cpp:166 `_controlfp(SH3_X87_PC, _MCW_PC)`, EnvSim/SEnvMgr.cpp:979
   `_controlfp(SH3_X87_PC, 0x30000)`): compiles, but x64's CRT does not support the precision mask and calls the
   invalid-parameter handler (a crash at the first frame). Guard with `#ifndef _WIN64`; `_controlfp(0, 0x300)` (the
   rounding mask) and `_clearfp` are fine. (Modernization/FloatState.h already notes it.) EnvSim/CPEnvSim.cpp's
   `fld/fistp` is already `_mm_cvtsd_si32` under VS2022 (no x64 work); Modernization.cpp has no asm.

### 3.5 Layout assertions

812 of the 934 `ENG_ASSERT_*` lines fail on x64 (87 %), in 128 files; nearly all are the original's in-memory x86
layout of exported or engine classes (category `dll`), which is expected to differ. Plus the 26 hand-written checks
of 3.4 (6, 7). By header: Kernel/Kernel.h 38 types, SimData/SimData.h 23, MessageNet/IMessageNet.h 7, FileManager.h 6,
DrawLib, Particles, StateMachine, MissionEngine, movietex, BezierWaypoint, EventCamera, camera, game/GameSim.h,
game/gameinfo.h (CMsgRecord), SH3/Pages/PageBarracks.h, CommunityPatches/CPInterface.h, SH3Collisions/ShipDamageState.h;
then one or two per controller `.cpp` (the class size of each `.act` controller). Recommendation for X3: the existing
macros become x86-only (`#if !defined(_WIN64)` inside the three `ENG_*` definitions of the 8 headers), and the
structures of the `save` / `net` / `mod` rows keep architecture-neutral assertions (fixed-width fields) checked on both,
with src/tests/layout as the x64 proof.

### 3.6 Further patterns (grep; not flagged by the compiler)

* `sizeof(void *)` / `sizeof(int)`: 22, all correct as written (qsort of pointer arrays; MapTools' date ints; SubTorpedoSys'
  `sizeof(int)` torpedo-type properties, settled by T5's test_x64_blockers.cpp).
* `(int)&x` / `(unsigned)&x`: 61, all Message / Query arguments (class a).
* `& 0xFFFFFFFF` on addresses, `va_arg(…, int)` for pointers, function pointers through `int`, `__stdcall` thunks:
  none. `__stdcall` / `WINAPI` / `CALLBACK` appear 83 times as plain declarations (ignored on x64).
* Raw struct I/O: `fread` / `fwrite` of whole structs only for fixed-width headers (Kernel/Load.cpp's file header,
  the BMP header in Main.cpp, the `.dte` ints, BigFile's index); `SerializeBlock(&x, 4)` only on `int` fields
  (MisContacts, SaveMsgs SGunSettings). The `.sim` / `.dat` property system copies per property with its declared
  size and `offsetof` targets; a property whose declared size is not the member's (the SubTorpedoSys kind, fixed in
  T5) is not visible to the compiler: X3 could add a debug check (registered size vs. the member's size) instead of
  reading all property tables.
* `GetProcAddress` casts: 14, all to typed function pointers (no int).
* `Stability.h` / `StabFile.h` (`StabFileExists` C2375) and `CampaignRadioMessages.cpp`'s `_flag & _IOEOF` (STAGE3_PLAN
  "Known items for the port"): no x64 diagnostic, already resolved for VS2022.

## 4. Interfaces with a fixed x86 layout (in-process only)

`CPLiveState` / `CPInterface` (CommunityPatches/CPInterface.h), `CGameSim` / `CSceneLoader` (read by H.sie / Stiebler
at x86 offsets: x86 only), `CShipDamageState::m_pColObject`, the exe's exports: they hold pointers and move on x64,
which is allowed (no x86 module talks to an x64 one); LAYOUT_TABLE.tsv has both columns. Nothing new found.

## 5. Third-party and imports

| item | x64 | note |
|---|---|---|
| libogg 1.3.6 / libvorbis 1.3.7 (`sound_ogg.lib`, `sound_vorbis.lib`) | **builds**: `build_third_party.py --arch x64` (21 + 2 sources, all `8664 machine (x64)`) | `vorbis_ftoi_sse2.h` is a no-op on x64; only `/fp:precise` is passed |
| dr_mp3 0.7.4 (header) | compiles (Sound.act's x64 replay: no diagnostic) | |
| musl 1.2.6 / sh3libm (vs\thirdparty\musl) | compiles (24 TUs, no diagnostic) | sh3libm.vcxproj has `MachineX86` and the x86 `/Gv` note: X2 adds the x64 configuration |
| D3DX9 | `E:\tools\dxsdk_jun10\Lib\x64\d3dx9.lib` present; `d3dx9_43.dll` x64 is part of the June 2010 runtime | sh3.common.props' LibraryPath has `Lib\x86` fixed; the SH3Require hint names `Lib\x86` |
| `binkw32.dll` (movietex.act: `_BinkOpen@8`, `_BinkClose@4`, `_BinkDoFrame@4`, `_BinkNextFrame@4`, `_BinkWait@4`, `_BinkService@4`, `_BinkGoto@12`, `_BinkCopyToBuffer@28`, `_BinkSetSoundTrack@8`; import lib from `make_binkw32_lib.py`, x86 stdcall names) | **none** (RAD's DLL is 32-bit) | x64: the FFmpeg loader of STAGE3C_WORKPLAN section 2 replaces these nine calls; x86 keeps Bink (D5) |
| `VoiceCommand.dll` (sh3commands/InOutCmd/VoiceCmd.cpp:153, `CreateObjectImp`) | none | D2: unavailable on x64, one log line |
| Mods' `.act` / GWX DLLs (`CP_LOAD_ACT` in SH3/input.h, CommunityPatches.cpp:566 `LoadLibraryA`) | 32-bit files cannot load | D3: check the PE machine before `LoadLibrary` and log each skipped file |
| System DLLs: d3d9, dsound, winmm, ws2_32, wsock32, wininet, avifil32, ole32, shlwapi, version, advapi32, shell32, user32, gdi32; dynamic: shfolder, dbghelp, mapi32 | all exist in x64 System32 | |
| The CRT (vcruntime140, msvcp140, UCRT) | x64 redistributable | |
| ubi.com GameService (Multiplayer/GameService) | our source | SOCKET sites (3.3) |

## 6. Effort and the order for X3

"Real sites" = a + b + c + the error root causes; d is counted, not listed. Effort: S < 1 day, M 1-3 days, L > 3 days
(of agent work, incl. x86 V1 proof).

| order | module | real sites | risk | effort | notes |
|---|---|---:|---|---|---|
| 0 | **all: the interface commit** | 541 signatures | high (silent non-override) | M | `Message` / `CreateInstance` / `Create` / `Query` to `uintptr_t` / `intptr_t` everywhere in one commit; x86 names and code unchanged (3.1); x64 with C4263/C4264 |
| 0 | all: layout assertions x86-only | 838 | low | S | the 8 `ENG_*` blocks + 26 hand checks; neutral assertions for save/net structs |
| 1 | Kernel | 46 + 3 causes | high | M | operator new, Math.cpp asm, bind hash / ID[] entries, sBind user, changed/enableFlag, cServer SOCKET, GetVSVersion strings |
| 2 | property | 10 | low | S | `m_pOffset` arithmetic, sizes |
| 3 | StateMachine, MessageNet, MissionEngine, DrawLib | 0 | low | S | d only (+ assertions) |
| 4 | FileManager, Utils, SimData | 22 | medium | S | `_findfirst` handles, CTypeID::m_lTypeID (`long` holding pointers), minidumper |
| 5 | Intro | 5 | low | S | SetWindowLongPtr |
| 6 | anim, BezierWaypoint, Particles, EffectManagers, LipsSync, StateMachineCtl | 47 | low | S | mostly class a |
| 7 | EventCamera, camera | 71 | low | S | a; camera message structs `m_p1, m_p2` |
| 8 | Sound, SH3Sound | 71 | low | S | a (`&float` as message args) |
| 9 | EnvSim | 13 + 1 cause | medium | S | `_controlfp` precision guard |
| 10 | SH3Controllers, SH3Collisions | 92 | medium | M | zones owner, remains template, Label `ID[1]` |
| 11 | movietex | 1 + cause | medium | M | placement new; the FFmpeg loader (section 2 of the work plan) |
| 12 | Multiplayer | 59 | medium | M | `Connect(int ...)` string args, SOCKET, replay stream casts |
| 13 | SH3Sim (+ Sim headers) | 283 | **high** | L | `m_nShip`, `m_nTargetPoint`, `SSimAutoList::m_nMember`, `CAIPoint::m_pNotify` (save), sound / rack / effect ints |
| 14 | sh3.exe: SH3, game, Menu, Mission, sh3commands, Sensors, menubase, CommunityPatches | 427 + 4 causes | **high** | L | MenuPages placeholders (heap overflow), SeaFFT asm, `_controlfp`, `_findfirst`, CrewAI targets, page size checks, CmdLog formats |

Total real work is dominated by the interface commit (mechanical), SH3Sim and sh3.exe. A reasonable X3 sequence of
commits: (0) interface + assertions, (1-5) the DLLs, (6-12) the plugins, (13) SH3Sim, (14) sh3.exe in 3-4 commits
(MenuPages first: it is also an x86 ODR issue).

## 7. Build plumbing added for the audit (commit "X1 plumbing")

* `vs\x64\audit_compile.py`: the replay of section 1 (`--x86-obj <x86 build>\obj`, `--out`, `--arch x64|x86|both`);
  output `findings_x86.tsv`, `findings_x64.tsv`, `x64_only.tsv` and the raw logs in `build\x64_audit`.
* `vs\x64\audit_asserts.h`: the assertion shim (audit only; never part of a build).
* `vs\vs_toolset.py`: `toolset(arch='x86')`, `'x64'` gives `bin\Hostx64\x64` and the x64 library folders.
* `vs\thirdparty\build_third_party.py`: `--arch x64` (default x86; the x86 flags and stamp are unchanged).
* `vs\shared\toolchain_check.h`: accepts `_M_X64` (SSE2 implicit; AVX still refused); x86's checks unchanged.
* `re\tests\test_vs_projects.py`: accepts `vs_toolset.toolset(arch)`.

What X2 still has to do: the `Release|x64` configuration in vs\gen_projects.py (ProjectConfiguration, sln, `MachineX64`,
`Lib\x64` for D3DX, `ftol_compat.cpp` and the binkw32 import library left out on x64), Directory.Build.targets'
Platform / `x86\cl.exe` / `um\x86\kernel32.lib` / `atlmfc\lib\x86` checks, sh3libm's x64 configuration, an output folder
per platform, build_vs.ps1 `-Platform`. (Done in X2: STAGE3C_WORKPLAN.md section 5; the switch is `-Arch`.)

**x86 unchanged:** the full x86 build before (f7e788ac) and after the plumbing, compared image by image with the link
timestamp, checksum and PDB GUID masked: all 28 images identical; the third-party stamp identical.

## 8. Open questions for the user

1. **The interface change as one commit across all modules** (3.1) instead of module by module: the override rules
   force it. OK?
2. **Layout assertions**: make the 934 `ENG_*` assertions x86-only and keep neutral ones only for save / net / mod
   structures, or generate x64 values for all of them from LAYOUT_TABLE-style probes (more work, little gain for
   in-memory classes)?
3. **MenuPages placeholders**: replace the 27 by factory functions in the page TUs (x86: a call instead of an inline
   `new` in Game.cpp's registration, a codegen-only V1 difference) — or include the real headers in Game.cpp?
4. **`/w14263 /w14264` and the audit warnings as errors** in the x64 configuration from X2 on, so that no new
   truncation comes in? (The x86 build's /W3 stays.)
5. **Float-to-int conversions on the x87 path**: the x86 images still convert a value that arrives on the x87 stack
   (`(int)floor(x)` and the like: CommunityPatches / PageBarracks, EnvSim SEnvMgr, SH3Collisions StaticObject,
   libvorbis' rint) through ftol_compat, i.e. VC7.1's 64-bit conversion with the low dword kept: `(int)3e9` is
   -1294967296 there, 0x80000000 on x64 (cvttsd2si). In range both agree. Accept the x64 result, or give those few
   casts an explicit helper with VC7.1's result on both architectures? (X4's differential will show whether any
   reachable value is out of range.)
