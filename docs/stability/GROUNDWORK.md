# Stage 2 groundwork: crashes to desktop and save corruption

Status: investigation and design only (2026-11-21). No source was changed for this document. It is the
starting point for stage 2 of the roadmap (root out the original game's crashes-to-desktop and save
corruption) and collects what stage 3 (x86_64) needs to know about the save and data formats.

Sources read: the reconstructed source under `src/silenthunter_root/silenthunter3/src/`, `docs/mechanics/*.md`,
`docs/dll-rebuild/*.md`, `docs/community-patches/*.md`, the text files shipped with the GWX install and the
patch kits (`GWX/documentation/...`, the official 1.4 readme, SH3 Commander / JSGME change logs,
`HSIEContents.txt`), and string / PE-header scans of the shipped binaries (read only; nothing was executed).

Tags used throughout:

* **[E]** evidenced: read in the reconstructed source (which is byte-identical or functionally equivalent to
  the original at the cited function) or stated in a shipped document.
* **[H]** hypothesis: a plausible mechanism derived from the code, not reproduced.
* **[F]** folklore: community lore that the repo does not document; recorded so it can be tested, not because
  it is true.

Addresses are sh3.exe VAs (0x4xxxxx), DLL VAs (0x10xxxxxx) as in the `FUNCTION:` annotations.

---

## 1. Crash capture

### 1.1 What the game does today

* **The only crash handler is Utils.dll's MiniDumper, and nothing calls it.** [E]
  `Utils/MiniDumper.cpp`: `InitMiniDumper(appName)` (0x10003830) installs `TopLevelFilter` (0x100032d0)
  with `SetUnhandledExceptionFilter`, once. A string scan of every shipped image (Steam 1.4b, the retail
  `sh3.exe.vanilla`, the H.sie exe, all GWX `.exe/.dll/.act`) finds the name `InitMiniDumper` only inside
  Utils.dll itself (its export). sh3.exe's import table does not name it, and no plugin imports it. In our
  tree the only caller is `SH3Collisions/Placeholder3.cpp`, a FITTED dead caller for the from-source link.
  So in 1.4b the handler is **never installed**: a crash goes to Windows (WER / "has stopped working"), no
  dump is written by the game.
* What the filter would do if installed [E]:
  * load `DBGHELP.DLL` from the exe folder first (the Steam folder ships dbghelp **5.1.2600.1106, XP SP1**;
    GWX ships one too), else the system one;
  * write `<exe folder>\<appName>.dmp` (fixed name, overwritten every time), `MiniDumpNormal`, no user
    streams, `ClientPointers = FALSE`, from inside the crashing thread;
  * show a modal report dialog (resource 0x84) and offer to mail the dump through Simple MAPI to a built-in
    Ubisoft Romania address (`CrashReport.cfg [MiniDumpReport] Email= / Label=` override it);
  * a final `MessageBox`; returns `EXCEPTION_EXECUTE_HANDLER` only when the dump was written.
  Problems for our use: fixed file name in the (possibly read-only, Program Files) game folder, an old
  dbghelp, UI from a crashed full-screen D3D process (the dialog is invisible behind an exclusive-mode
  device: looks like a freeze), MAPI, and no build identity.
* Other `SetUnhandledExceptionFilter` users [E] (string scan): `msvcr71.dll`, and the static-CRT images
  `StateMachine.dll`, `Intro.dll`, `EaxMan.dll`, GWX's `d3d9.dll` proxy, `HsieOptionsSelector.exe`. In
  these it is the VC CRT's C++-exception filter (`__CxxUnhandledExceptionFilter`, installed at CRT init,
  chains to the previous filter for non-C++ exceptions). Consequence: whoever calls
  `SetUnhandledExceptionFilter` last wins; a filter installed early can be replaced by a DLL loaded later.
* The engine's own log is discarded [E]: `SH3/Main.cpp` WinMain sets `WriteMessage = IgnoreMessage`
  (Kernel's message hook, e.g. "Incompatible input data." from `cEngAnswer::CheckVersion`). Utils'
  `WriteLog`/`Trace` and MessageNet's `SetTraceFile` are compiled out of the release DLLs (docs/mechanics
  utils.md, messagenet.md).
* No `__try`/SEH anywhere in the reconstructed source (grep), no `_set_security_error_handler`, no
  `set_terminate`/`_set_purecall_handler`. An uncaught C++ exception ends in `terminate()` -> `abort()`
  (the CRT's "requested the Runtime to terminate it in an unusual way" box); a `/GS` failure (VC7.1) shows
  "Buffer overrun detected" and exits. Neither path reaches an unhandled-exception filter. [E for the
  absence; which images are /GS is not established here: Multiplayer.act is not.]
* PE facts [E]: sh3.exe 1.4b (Steam and retail) has characteristics 0x010f (relocations stripped: fixed
  base 0x400000; **not** large-address-aware), TimeDateStamp 0x42ae9b3e. GWX's exe: 0x012f (LAA set by
  H.sie's selector), same TimeDateStamp. Our `build_cp.py` sets `/LARGEADDRESSAWARE` by default
  (`--no-laa` to omit). Note: GWX's exe and the byte-identical vanilla build have the same TimeDateStamp
  as the original, so the timestamp alone cannot identify a build.
* What exists for users today: docs/dll-rebuild/KERNEL_TEST.md section 5 tells testers to enable WER
  LocalDumps (`HKLM\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps`, `DumpType=2`) and send
  the dump with `Kernel.map`, `check.json` and the commit.
* Community crash logs: none are kept in the repo, and no kit ships a crash log format. The GWX
  credits / change log name **data-side** CTD fixes only (see section 3).

### 1.2 Design: a dump for every crash, with build identity

Goals: every crash, hang or abnormal exit of our builds leaves a dump plus a text sidecar that identifies
the exact binaries and map files; the vanilla behaviour (what the player sees, what is written to disk) is
unchanged until something actually crashes.

**Component: `CrashCapture` (new source, e.g. `src/.../Stability/CrashCapture.cpp`)**, plain Win32 C++
compiled with our toolchain, no dependency on game objects at crash time.

Install points (two deliveries of the same code):

1. **Our sh3.exe (cp / mod / cp+mod builds; not the byte-identical vanilla build).** Install in WinMain at
   the existing `CP_STARTUP(g_ExeDir.m_path)` hook (SH3/Main.cpp line 200), i.e. before `CActLoader` loads
   the `.act` plugins, right after the cwd is set to the exe folder. Re-assert after the plugin scan and
   after the device exists (`MOD_AFTER_DEVICE`), and once per mission start (the `CGameSim::LoadScene`
   path the community patches already hook). Each re-assert logs the previous filter if it was not ours,
   with the module that owns it (`GetModuleHandleEx(FROM_ADDRESS)`), so we learn who overrides it.
2. **`crashcapture.act` plugin** for the original / GWX exe: `CActLoader` (0x401000) `LoadLibrary`s every
   `*.act` in the game folder at the start of WinMain, so a plugin whose `DllMain(PROCESS_ATTACH)` calls
   `Install()` gets the same coverage with an unmodified exe. It registers no runtime class and does
   nothing else, so the game cannot tell it is there until a crash. (It cannot re-assert at mission start;
   it can re-assert once from a short-lived timer thread a few seconds after load. Optional.)

Do **not** make Utils.dll's own `InitMiniDumper` the vehicle: Utils.dll must stay a drop-in for the
original (exports, behaviour), and its UI/MAPI design is wrong for us. Our rebuilt Utils.dll keeps it
unchanged and uncalled.

Handlers to install:

* `SetUnhandledExceptionFilter(Filter)`: the main path (access violation, divide by zero, illegal
  instruction, stack overflow, `0xC0000409`, ...).
* `set_terminate`, `_set_purecall_handler`, `signal(SIGABRT)` and, for /GS images built by us,
  `_set_security_error_handler` (VC7.1 name): each raises a private exception code (e.g. `0xE0534833`) so
  that the filter writes the dump with a real context.
* Optional (debug variant only): an `AddVectoredExceptionHandler` that only records the last few
  first-chance fatal-looking exceptions (code, address, module+offset) into a ring buffer; it never
  writes a dump itself (drivers and the DRM layer may raise and handle access violations legitimately).
* **Hang watchdog** (optional, off by default): a thread that watches `sObject::sFrame` (Kernel's frame
  counter, incremented in the swap function) and writes a no-exception dump of all threads if it does not
  advance for N seconds while the window is foreground. This covers "freezes", including the device-lost
  loop in section 3.

Writing the dump (the filter):

* Pre-allocate everything at `Install()`: the output folder path, file name buffers, the sidecar text
  except the crash-time fields, a pre-created **writer thread** waiting on an event. The filter stores the
  `EXCEPTION_POINTERS` and thread id, signals the writer and waits (with a timeout). The writer calls
  `MiniDumpWriteDump` for the crashed process from a healthy stack (stack overflows and heap corruption
  make in-thread dumping unreliable).
* dbghelp: load the **System32** copy by full path (`GetSystemDirectory` + `\dbghelp.dll`), not the XP SP1
  copy in the game folder; fall back to the game folder copy only if that fails.
* Dump type: `MiniDumpWithDataSegs | MiniDumpWithHandleData | MiniDumpWithUnloadedModules |
  MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo` (drop flags the loaded dbghelp does not
  know). `WithDataSegs` captures every module's .data/.bss: `g_crew[121]`, the career globals, the CIniFile
  globals, H.sie's `.pdata` block. A "full" variant (`MiniDumpWithFullMemory`) only when the user enables it
  (CGameInfo alone is 2.6 MB of heap; full dumps are 1-2 GB).
* Embed the sidecar text in the dump as a `CommentStreamA` user stream as well, so the dump is
  self-describing even if the `.txt` is lost.
* Return `EXCEPTION_CONTINUE_SEARCH`: WER and its LocalDumps still run as in vanilla, so the player sees
  the same "stopped working" result. Do not show UI.
* After a crash do not let normal shutdown code run in the corrupted process: Utils.dll's static
  `GameplaySettings` destructor writes `GameplaySettings.cfg` at DLL unload (Utils/GameplaySettings.cpp
  0x10001940), and the CRT's atexit chain runs other destructors. Whether Windows runs DLL detach after an
  unhandled exception differs by version and WER setting; if our filter is the last stop (WER disabled) it
  should end with `TerminateProcess` rather than letting `ExitProcess` run them. [H: verify on Win10/11.]

File naming and location:

* Folder: `<user path>\Crashes\` where the user path is FileManager's `GetUserPath()` captured at
  `Install()` (`<Documents>\SH3`, or `<Documents>\KC` with GWX's patched FileManager). Fallback: the exe
  folder, then `%TEMP%`.
* Names: `SH3_<buildtag>_<yyyymmdd>_<hhmmss>_<pid>.dmp` and the same name with `.txt`. Keep the newest 20
  pairs (delete older ones at `Install()`, never at crash time). `<buildtag>`: `orig` (unmodified exe),
  `van` (our byte-identical build), `cp`, `mod`, `cpmod`, plus a short commit hash for ours.

Build identity (the "map files" requirement):

* Each of our binaries gets a build-identity string in a named place (a `SH3BUILDID` resource or an
  exported `const char SH3BuildId[]`; for sh3.exe cp/mod builds in a section the build already adds, so
  original addresses do not move): tool name, git commit, dirty flag, flavour, build time, and the names
  of the map files the build wrote (`sh3.map`, `Kernel.map`, ...). The vanilla build cannot carry it
  (byte identity); it is recognised by file size + CRC.
* At `Install()` a background thread walks the loaded modules (Toolhelp32 or `EnumProcessModules`, plus a
  late re-walk at mission start for plugins loaded later) and records per module: base, size, path
  relative to the game folder, PE TimeDateStamp, CheckSum, SizeOfImage, file size, CRC32 of the file, and
  the build-id string if present. The CRC is what matches a module to `build\...\*.map` when timestamps are
  equal (vanilla, GWX).
* Known-binary table (`re/tools/data/stability/known_binaries.json`, new): CRC32/size of the Steam 1.4b
  images, GWX's patched images, H.sie V16B1 exe, and every published build of ours -> name + map file. A
  small tool (`re/tools/dumpsym.py`, new) reads a minidump's module and exception streams, looks the
  modules up in that table and turns the crash address and the stack-walk return addresses into
  `function+offset` using the right `.map` (for original modules: our reconstruction's map of the
  byte-identical build, whose addresses equal the original's).

Sidecar contents (`.txt`, also the comment stream; ASCII):

* exception code, address, module+offset, the faulting thread's registers, and the private code reason
  (terminate / purecall / abort / gs / hang);
* the module table above; `communitypatches.ini` CRC; GWX detection (H.sie's version bytes "1.6B1" at
  0x63cc02 present or not); the list of `.act` files loaded;
* process memory: `GlobalMemoryStatusEx` `ullAvailVirtual` and `ullTotalVirtual` (2 GB vs 4 GB), private
  bytes, handle count. This directly tests the memory-exhaustion folklore (section 3);
* game state read defensively (each read wrapped, values copied at a safe point once per frame into a
  plain struct by our exe build): `g_gameMode`, the active menu page id, the time compression, the
  multiplayer master mode, career index / patrol number, whether a save or load is in progress and which
  (from the journal below), the last 64 journal lines;
* Windows version, the GPU adapter string captured at device creation, display mode, window/full-screen.

Privacy: dumps contain module paths (user names in `C:\Users\<name>\...`), the Documents path and, with
`WithDataSegs`, career and crew names. They are for private exchange with the user, never committed to the
public repo. `dumpsym.py` should print paths relative to the game folder only.

Vanilla compatibility: nothing is written until a crash; no file in the game folder is created or changed;
the UEF chain still ends in WER; with the `.act` delivery an unmodified exe works. The only observable
difference is the `Crashes` folder and a few hundred KB per crash.

Zero-code baseline for now: WER LocalDumps (already in KERNEL_TEST.md) works with every exe today; ask the
user to enable it with `DumpType=2` and `DumpCount=20` while playing normally (section 5.4).

---

## 2. Save/load map

### 2.1 How an in-mission save works (the key fact)

An in-mission save is **not** a snapshot of the game state. It is a **message log plus an instant save**,
both written by Multiplayer.act's recorder [E] (`Multiplayer/PageModes.cpp`, `Replay.cpp`; docs/mechanics
multiplayer.md "Recording, replays and saved games"):

* While a local game runs (master mode 0), every MessageNet message the game sends is recorded to
  `<data path>/save.tmp` (writer C) and `<data path>/replay.tmp` (writer B). `<data path>` = `<user
  path>\data\cfg`.
* Save (`CPageSaveInGame` -> game-state command 0x12f -> `CPageModeC::Load` 0x1000fc40; the names are
  swapped relative to their roles): copy `save.tmp` -> `<dir>/<name>.sav` and `replay.tmp` ->
  `<name>.rsf` (`CReplayWriter::SaveAs` 0x1000b880 / `Save` 0x1000b980: close, copy, reopen in append
  mode), copy `PlayerSettings.cfg` -> `<name>.psc`, then reopen writer C on `<name>.isf`, walk every object
  of every world through the ID manager and call `ISaveLoad::InstantSave(messenger, dir, name)`; the
  messages those post are flushed into the `.isf`; finally writer C is reopened on `save.tmp` in append
  mode.
* Load (command 0xc9 -> `CPageModeB::Start` 0x1000f320; 0xca reseed; 0xcb `Run` 0x1000f610): copy the
  `.sav`/`.rsf`/`.psc` back to `save.tmp`/`replay.tmp`/`PlayerSettings.cfg`, open the `.sav` as the
  recorder's only source, seed the random generator from its header, **fast-forward through every
  recorded chunk** (`Sync`), then through the `.isf`, call `ConfigObject(0)` on every ISaveLoad object, and
  continue recording into `replay.tmp`/`save.tmp` (append).
* So a save's correctness depends on deterministic replay of the whole mission's message traffic from the
  start of the mission (or from the previous load, since the log is appended after a load), with the same
  data files and the same code. This is consistent with the official 1.2/1.3/1.4 readme warning
  "the saves that are made while in missions will not work properly" after a patch that changes game data
  [E, readme EMEA EN lines 9, 45, 85].

### 2.2 Inventory of writers and readers

| File(s) | Written by | Read by | Format | Notes |
|---|---|---|---|---|
| `<save>.sav`, `.rsf` | `CReplayWriter::Save/SaveAs` (Multiplayer.act 0x1000b980 / 0x1000b880) from `save.tmp`/`replay.tmp` | `CReplayReader::Open` 0x1000b620, `NextFile`, `GetChunk` | replay file: length-prefixed tag `SH3/REP/FLE`, int version 1, int seed; chunks `{float end, float start, u8 machine, u16 size, bytes}` big-endian (`SChunkData::Serialize` 0x1000b5a0); body = MessageNet packets | in place `fopen("wb")`, no temp/rename; copy errors leave a truncated file; no checksum; floats for times |
| `save.tmp`, `replay.tmp` | `CReplayWriter::Open` 0x1000bb20 / `SendNetChunk` 0x1000bc20 (one `fwrite` per packet) | as above (copied back on load) | same | a write error closes the writer "for good" (`m_bClosed`): the rest of the session is not recorded, silently |
| `<save>.isf` | the same writer during the InstantSave walk | `CPageModeB::Run` | same; content = messages posted by `InstantSave` | see 2.3 |
| `<save>.psc`, `.p00..`, `.nop` | `CReplayConverter::ConvertFile` 0x1000bd10 (file copy), `CPageBase::StartGame` (`.nop`: raw 4-byte int) | `CPageModeA::Load` 0x1000ee60 | copies of `PlayerSettings*.cfg`; `.nop` raw LE int | `.nop`: `fopen` result not checked before `fread` (crash when missing) |
| `<save>.hlm .nav .wea .rad .son .wat` | `CGameInfo::InstantSave` 0x4db7f0 -> `CMsgList::Save` 0x4dbae0 | `CMsgList::Load` 0x4e46b0 (on the replayed CGameInfoMsg) | ini, `[Msg%d]` MsgId, Priority, Timeout, NbParam, Param%d, Val%d, MsgOgg%d%d, CrtDate, CrtTime | file only written when a message is active: a stale file from an older save of the same name survives |
| `<save>.map` | `CMapTools::InstantSave` 0x4ab030 -> `Save` 0x4ab0a0 (`DeleteFileA` then CIniFile) | `CMapTools::OnReceive` 0x4ab070 -> `Load` | ini, one section per map tool point | delete-then-write window |
| `<save>.dte` | `SSaveDate::Save` (0x4aa390, Menu/MapTools.cpp) from `CPageSaveInGame::Message` (replay saves of careers) | `SSaveDate::Load` 0x4aa340 | 5 raw LE ints (y, m, d, h, min) | raw `fwrite`, results checked |
| `<save>.msf` | the mission writer (`IMissionWriter::Write(g_LastMission, path)`, `PageSaveInGame::SaveGame` 0x46ffa0) | `PageLoadInMission::Message` 0x471730 (copies to `<data>/mission.mis`) | the mission file (ini/.mis) | single missions and replays |
| `crew_config_<save>.cfg` | `CGameInfo::SaveCrewFile` 0x4e0cc0 (before the 0x12f command) | `LoadCrewFile` 0x4e0770 (before 0xc9) | ini, 121 `[CREW_MEMBER_%d]` | written even if the save command then fails |
| `Patrols.cfg`, `Careers.cfg` | `SavePatrolsSection` (gameinfo.cpp:556), `SaveCareerSection` (gameinfo.cpp:2759), `SaveFile` calls in gameinfo.cpp, `PageLoadCareer.cpp` | `ReadPatrolsFile` (gameinfo.cpp:2903), `ReadCareerFile`, `ReadCareerSectionFile`, `ReInit*File` | ini `[PATROL %03d]` / `[CAREER %03d]` with `[INIT]` counts; SPatrol 0x6dd8 / SCareer 0x5d0 in memory | the whole file is rewritten (`SaveFile(true)`) on every change |
| `Patrols_0.cfg`, `Careers_0.cfg`, `Crew_Career_<n>0.cfg` | `SaveCareer` 0x4416c0 (CareerUtils.cpp, patrol start) | `LoadCareer` 0x4fe8d0, `LoadCareerList` | ini | the "restart point" of a career |
| `Crew_Career_<n>.cfg` | `SaveCrewFile` | `LoadCrewFile` | ini | H.sie's state hides in record 1 (2.5) |
| `Log_<n>.cfg` | `CLogbook::Save` 0x4b7ca0 (Mission/Logging.cpp) | `CLogbook::Load` | ini `[LogEntry%d]` Type, EntryText, EntryTitle, Date, Time, Categ | player-typed text goes into ini values (2.4) |
| `<player>/<n>/` folder | `CPageSaveInGame::SetupDirs` 0x46f6c0 (`_mkdir`) | `GetSavedFilesPerPatrol` 0x4f8f80, `SortSavesByDate` 0x4ef240 | the save list is rebuilt from the `crew_config_*.cfg` names | see 2.4 |
| `main.cfg` (`<user>\data\cfg\`) | `g_MainCfg.SaveFile` (gameinfo.cpp:1164 `SavePlayerSettings`, CampaignUtils.cpp:481) | WinMain (`CopyFileA` from the game folder only if missing), `CGameInfo::Init` | ini | |
| `playersettings.cfg` / `PlayerSettings<slot>.cfg` | `CampaignUtils.cpp:480`, `CareerUtils.cpp:1009`, `PageAcademy.cpp:210` (`g_playerSubIni_7`); MP file transfer (FileTransfer.cpp) | `CGameInfo::Init`, the scene loader | ini `[PLAYER_SUBMARINE]` | the boat of the next mission |
| `GameplaySettings.cfg` (user) | Utils `SaveSettings`/`SaveMiscSettings`, also the static destructor at DLL unload | `Init`, `LoadSettings`, `LoadMiscSettings` | ini `[Current]`, `[MiscSettings]` | written at process exit |
| `Data/Cfg/GameplaySettings.cfg` (game folder) | `SaveSettingsPercentages` (if called) | `LoadSettingsPercentages` | ini | a write into the game folder (Program Files virtualisation) |
| `NavalAcademy.log` | `SaveAcademyResults` (gameinfo.cpp:846) | `LoadAcademyResults` | ini | |
| `data/menu/menu_<w>_<h>.ini` (game folder) | `CGame` menu editor (Game.cpp:350, 743) | `CGame::InitMenus` | ini `[Menu Editor] Saved=Yes` | game folder write |
| net login file (`<data path>/<s_szUserFile>`) | `CPageComMain::LoadSave` 0x488740 (`WriteBinaryFile` twice: 0x11 + 0x12 bytes, second appends) | same, accepted only when 0x23 bytes | scrambled raw records | two-step write; a crash between leaves 0x11 bytes (then ignored) |
| `SH3Img@...bmp`, `Sh3_Seq...bmp` | `SaveScreenshot` (SH3/Main.cpp:91) | - | BMP | game folder (GWX: `Screenshots\`) |
| scene data `.dat/.sim/.zon/.cam/...` | (tools) | Kernel `cEngAnswer::Load`, `CheckVersion` 0x100075f0 | chunked binary, magic 0x716d0da4, version check | read only by the game |
| `TerrainData.BFI/.BFD`, single-file archives | (tools: `CreateBigFile`) | FileManager `CBigFileManager`, `CArchiveProto` | u32 counts/sizes; index 0x7d00 bytes | read only; hash-only lookup (filemanager.md) |
| roster, platforms, `basic.cfg`, `Flotilla.cfg`, campaign `.mis/.scr/.rnd` | editor paths only (`UnitsRoster.cpp:309`, `Platforms.cpp`, `Mission.cpp`, `Equipment.cpp`, `Sides.cpp` `SaveFile(true)`) | SimData `Deserialize`, `CGameInfo::Init` | ini | the game never writes them; mods change them (2.1: in-mission saves depend on them) |

All ini files go through FileManager's `CIniFile` (`FileManager/IniFile.cpp`); the scrambled form
(`CCfgCrypt`, marker 0xAE) is the same parser over decoded bytes.

### 2.3 What the instant save (`.isf`) contains

Objects with an `ISaveLoad` interface (grep of `::InstantSave(`) [E]:

| Object | Image / file | Posts |
|---|---|---|
| `CGameInfo` | sh3.exe game/gameinfo.cpp 0x4db7f0 | itself (`CGameInfo::Serialize`: compartment states, report flags, gauge/hull memories, boat type/version/class, compartment crew, guns, upgrades, torpedo loads, career date) and `CGameInfoMsg`; side files `.hlm...` |
| `CMisUnitsConfig` | sh3.exe Mission/MisNet.cpp 0x4c78e0 | per unit/group/random-group instance a report-time message, per persistent unit `C3DUnitsDataMsg`, per event `CEventsStateISMsg`, the mission-logic state (`.clg .rms .rmr .crp`, mission-logic.md) |
| `CContactsManager` | sh3.exe Mission/MisContacts.cpp 616 | the own-boat contact and every `sUnitContact` (`sUnitContact::Serialize` 0x4b3c10) |
| `CMapTools` | sh3.exe Menu/MapTools.cpp 0x4ab030 | itself; side file `.map` |
| `SubCmd` | sh3.exe sh3commands/InOutCmd/SubCmd.cpp 229 | every `CGameInfoTorpedo` (torpedoes in the water) |
| `SEnvMgr` | EnvSim.act SEnvMgr.cpp 1728 | weather (with a fresh `Random32()`), time scale, date/time |
| `CSimNetCtl` / `CSimManNet` | SH3Sim.act SimNet.cpp 266 / 352 | started controllers; the manager walks the world's flying ammunition (`SerializeState` 0x1002d5e0) |
| `DamageEffects` | SH3Collisions.act DamageEffects.cpp 620 | `CSaveDamageMessage` when started |
| `CPageNetObject` (barracks) | sh3.exe PageBarracks | compartment crew state (crew-barracks.md) |

Serialisation rules [E] (SH3/Pages/NetStream.h): ints big-endian, SIDNet 16-bit, strings one length byte
(<= 255) + bytes, sticky `error` flag on overrun; **no version field, no per-object length, no checksum**;
`IMessage::Serialize` is one routine for both directions, so the read side must take exactly the same
branch decisions as the write side.

### 2.4 Where corruption is plausible

Ordered by how directly the code shows it.

1. **Every file is written in place, without temp file + rename, and most writes are unchecked.** [E]
   `CIniFile::SaveFileAs` 0x10004d80 opens the target with `fopen("wt"/"wb")` (truncating), ignores every
   `fwrite` result and `fclose`'s, and returns true; `SaveFile` 0x10005170 clears `m_bModified` even when
   the write failed. `CReplayWriter::SaveAs` truncates the old `.sav` before copying. `CMapTools::Save`
   deletes the old `.map` first. A crash, power loss, full disk or antivirus lock during any of these
   leaves a truncated or empty career/crew/patrol/save file, and nothing detects it later.
2. **A long line silently truncates the rest of an ini file on load.** [E] `CIniFile::CreateIniData`
   0x10005dc0: the read loop runs `while (i < 0x2b0c - 2)`; a line that reaches that length ends the loop,
   the file is closed and **everything after it is dropped** with success returned. The next `SaveFile`
   writes the truncated content back. Which values can get that long (log entries with many `|` joins,
   tool-edited files) is to be measured on real careers.
3. **Player text is not escaped in ini values.** [E] The parser (same function) treats `[` ... `]` as a
   section header wherever it appears before a `;`, `;` as a comment start, the **last** `=` as the key
   separator and `|` as a newline. Values are written back raw (`"%s=%s"`, newline -> `|`). So a captain's
   log entry (`CLogbook::Save`: `EntryText`, `EntryTitle`), a save name, a career name or a crew name
   containing `[`...`]` turns the line into a new section on the next load (the entry is lost and the
   following keys move to a bogus section); `;` cuts the value; `|` becomes a line break. Whether the edit
   boxes filter these characters is not established here [H for reachability].
4. **Unbounded counts from files index fixed arrays.** [E]
   * `CGameInfo::LoadCrewFile`: `NrQual` is not checked against `m_qual[3]`
     (game/gameinfo_decls.h); larger values write into the following SCrewRec fields / the next record.
   * `CMsgList::Load` 0x4e46b0: `NbParam` (array of 7) and `Param%d` (7 x 7 ogg names of 0x3c bytes) are
     not checked.
   * `GetSavedFilesPerPatrol` 0x4f8f80: every `*.cfg` in the patrol folder is copied into
     `m_saves[n]` (100 x 0x20 bytes) with no bound on `n` and `strcpy` of the full file name (up to 259
     characters) into a 32-byte slot; `+ 12` and `strlen - 4` assume the `crew_config_` prefix and `.cfg`
     suffix, so a foreign `.cfg` file shorter than 4 characters writes before the buffer. More than 100
     saves in one patrol, or a long file name dropped into the folder, overwrite `NbSaves` (`m_nEvents`
     +0x6dcc), `ChangedRank`, `NbDaysInBase` and the next patrol record.
   * `CPageSaveInGame::SaveCareerGame` 0x4700f0: appends to `m_saves[i]` and increments the count with no
     check against 100.
   * `LoadCrewFile`: head/body indices are reduced `% m_nNations` / `% m_nTga[...]` only when too large; a
     **zero** count (crew model folders missing, a broken crew mod) is an **integer divide by zero** (CTD),
     and negative indices are not checked.
   * `sUnitContact::Serialize`: `m_nSamples` is read without a bound (array of 3).
   * `CNetStream::ReadString` writes up to 256 bytes into a caller buffer whose size it does not know
     (e.g. `CGameInfo::m_subClassName`).
5. **Raw memory images with a vtable pointer and padding go into saves and network packets.** [E]
   `sUnitContact::Serialize` writes `m_samples` (3 x `ContactSample`, 0x40 bytes each, Mission/MisContacts.h)
   with `SerializeBlock` as raw bytes. `ContactSample` embeds a `CEarthCoords`, which derives from
   `CTypeID` and has virtual functions: each sample carries **a vftable pointer** (+0x08) and alignment
   padding (CEarthCoords +0x1c, documented in SimData.h). On load the saved bytes overwrite the live
   objects' vftable pointers. It works only because sh3.exe has a fixed base and the vftable stays at the
   same address; a save or a multiplayer peer from a build where that vftable moved plants a wrong vptr
   (CTD on the next virtual call through it). Uninitialised padding is written to disk. Our cp/mod builds
   must keep that vftable at the original address (to verify in the build checks); x64 cannot read these
   saves without a translation layer.
6. **Save after a failed or partial step.** [E] `SaveCareerGame` writes the crew file and records the save
   name in the patrol record before the 0x12f command; if the command fails ("save failed" message) the
   patrol still lists the save. `CPageModeC::Load` resets the save/load paths on failure but leaves any
   `.sav/.rsf/.psc` it already wrote. `PageLoadInMission` loads the crew file before the 0xc9 command can
   fail.
7. **Deleting one save deletes other saves' files.** [E] `CGameInfo::DeleteFiles(dir, name)` 0x4e2200
   removes every file whose name **contains** `"<name>."` (`strstr`, not a prefix test). Deleting save `at1`
   also removes `Sat1.sav`, `Sat1.isf`, `crew_config_Sat1.cfg`, ... Used by the load/delete pages
   (`PageLoadInMission.cpp:191`, `PageLoadCareer.cpp:481/555/560`), including the official "loading an older
   save deletes the newer ones" path. A clear data-loss bug that matches "my saves disappeared" reports.
8. **The replay log is a float timeline.** [H] Chunks are stamped with `float` times (`m_fEnd`, `m_fStart`,
   accumulated `+= dt`). Over a long patrol with high time compression the float resolution degrades (at
   2^22 s, about 48 days of game time, the step is 0.5 s if the clock is game time; if it is real time the
   issue is smaller). Playback releases a chunk when `start <= offset`; reduced resolution can reorder or
   merge chunk delivery relative to the original run, breaking deterministic replay. The clock's unit is the
   transport's (`INetTransport::GetTime`), not established here.
9. **Determinism on load.** [H] Load replays the whole log with the original seed. Anything not driven by
   recorded messages or by the seeded generator (wall-clock time, frame-time-dependent physics, data
   files changed by a mod, a different exe or DLL build) desynchronises the replay, and the `.isf` then
   overwrites part of the state. The official readme confirms the data-file dependency (2.1).
10. **Instant save while things are in flight.** [H] `CSimManNet::InstantSave` 0x1002d590 stores a raw
    `sObject*` cursor (`m_n84 = (int)world->child`) that `SerializeState` walks across continuation
    messages (flag 0x800). If those continuation messages are dispatched after writer C has been switched
    back to `save.tmp`, part of the flying-ammunition state lands in the running log instead of the
    `.isf`; if an object dies in between, the cursor dangles. Matches the folklore "do not save with shells,
    depth charges or torpedoes in flight" (section 3); needs a trace.
11. **Text conversions lose precision.** [E] Floats and doubles are written with `"%f"` (6 decimals):
    `Fatigue`, `Morale`, `Renown`, coordinates in degrees. Values below 5e-7 become 0; a save/load round
    trip is not exact. Not corruption, but round-trip tests must allow it.
12. **Stale side files.** [E] `CMsgList::Save` writes a category file only when it has an active message,
    and `CMapTools::Save` deletes before writing, but the `.hlm...` files are not deleted first: a save
    overwritten under the same name keeps the previous save's message file for an empty category, which is
    then loaded.
13. **Paths.** [E] FileManager path helpers use 0x100-byte buffers and truncate silently; sh3.exe builds
    many paths with `sprintf` into 0x400 buffers from `GetUserPath()` and the player name. A long
    Documents path (OneDrive redirection) or non-ANSI user/folder names can make paths wrong or failing;
    `SetUserPath` uses an uninitialised buffer when `shfolder.dll` is missing (filemanager.md).
    `CTextFile::AssignFile` and `CIniFile::FindSection` `strcpy`/`strncpy` into 0x100-byte buffers.
14. **Writes into the game folder.** [E] `menu_<w>_<h>.ini`, the game-folder `GameplaySettings.cfg`
    (percentages), screenshots: under Program Files these go to the VirtualStore or fail. Not save data, but
    "settings lost" reports.
15. **Multiplayer and session files.** [E] `CPageModeA::Load`: `fopen(".nop")` is not checked before
    `fread` (CTD when the file is missing). `CReplayConverter::Convert` 0x1000bd80 loops `while (left)` on
    `fread`: if the source file shrinks between `ftell` and the read (another process, a network drive),
    `fread` returns 0 forever: **a hang**. The official readme says modified campaign files crash
    multiplayer clients (generated missions) [E readme 4.3].
16. **No version fields** in any save file except the replay header's constant 1 and the scene data's
    `CheckVersion`; a save cannot tell which exe/DLL/data wrote it.

### 2.5 H.sie's crew-record-1 state (GWX careers)

[E] (docs/community-patches/INVENTORY.md "hsie.helper.savegame_store", WP3.md): H.sie V16B1 keeps its
persistent BdU / wolfpack / oxygen / U-tanker state in `g_crew[1]` (0x5f631c), fields Type (+0x44, pending
BdU reply id), Grad (+0x48, BdU net tonnage), HealthStatus (+0x58, wolfpack episode word), Rank (+0x64,
wolfpack day), Renown (+0x3c, oxygen deficit float), Patrols (+0x40, last tanker day); Stiebler's null-grid
patch uses bytes +2..+6 of record 1's **name** as a 4-character grid buffer. Vanilla saves and loads these as
ordinary crew-file keys of `[CREW_MEMBER_1]`, in every crew file (career and in-mission saves). Our
community-patch build keeps this layout (user decision, GWX compatibility; `HsieSaved`, `cp::core::Saved()`).

Corruption risks:

* If record 1 is ever a real crew member (officer post 1), his Type / Grade / health / rank / renown /
  patrols and name are overwritten, and `LoadCrewFile` then reads qualifications only when Type != 0 and the
  special ability when Type == 2, so the man's data shifts meaning. Not verified whether record 1 is always
  empty; vanilla code does read record 1 (`CPageBarracks::ShowQualPage` 0x41b5a2) and moves records
  (`MoveToCareer` 0x426237, `DropCrew` 0x42d940 memmove i+1 -> i), which would move H.sie's state into
  another record. [E for the code, H for occurrence]
* Stiebler's null grid installs a static buffer as `CMisUnitsConfig::m_pszPatrolArea`, which
  `CMisUnitsConfig::Reset` (MisUnits.cpp:85) later passes to `EngFree`: freeing a non-heap pointer, a CTD or
  heap corruption candidate in GWX (INVENTORY.md hazard 2; our implementation uses a heap copy). [E]
* A GWX save loaded by vanilla (or the reverse) reinterprets those fields silently.

Stage-2 recommendation: keep reading record 1 for compatibility, but write our own copy of the state into a
dedicated section (e.g. `[COMMUNITY_PATCHES]` in the crew file) and add a check that warns when record 1 has a
name or a compartment while H.sie state is non-zero.

**Planned (user decision, 2026-11-26), after the stage-2 bug fixes:** a new opt-in communitypatches.ini option
that saves H.sie's and Stiebler's persistent data to its own separate area instead of crew record 1, if the user
wishes. The default stays the record-1 layout (GWX compatibility). See BUG_AUDIT.md, "Community-patch related".

---

## 3. Known crash and corruption reports

| Report | Status | Mapped to |
|---|---|---|
| In-mission saves break after patches or data changes ("all Captains should return to base") | [E] official readme 1.2-1.4 | the replay-based save (2.1, 2.4 item 9); also applies to mods enabled or disabled mid-patrol (JSGME) |
| Modified campaign files crash MP clients with generated missions | [E] readme 4.3 | mission generator on clients, MisNet replication of units the client's data does not have |
| Crash when chatting in the session menu (fixed in 1.2) | [E] readme | Multiplayer chat (`CNetChat`, Menu/ListModelCtl.cpp) |
| Game Editor crashes on terrain data, objectives, triggers (fixed in 1.2) | [E] readme | editor only |
| Data-side CTDs fixed by GWX: "Zone file correction CTD prevention", "Beaufort Harbour CTD fix", "Contact CTD Fix", "German GUI text CTD bug fix", "PCTrawler fix ... depth charge self-destruction CTD" | [E] GWX credits / 3.0 change log (names only, no mechanism) | engine-side code that trusts data: Kernel `sGeometry::Load` TMAP index (K2 bug), SH3Collisions zone loading, menu text handling, depth-charge/ammo controllers in SH3Sim; candidates for fuzzing the loaders with broken data |
| NULL patrol grid after docking at a milk cow / friendly base | [E] SH3 Commander docs (`Tips.txt`, `JoneSoft.txt`) | `SaveCareer` 0x4416c0 copies `m_baseName` into the 0x0c-byte `PatrolArea`; Stiebler's null-grid hazards (2.5) |
| Memory exhaustion CTDs in busy harbours / large convoys / long sessions; "use the 4 GB patch" | [F]; supported by GWX shipping the LAA flag [E] | vanilla is not LAA (2 GB). Our cp builds set LAA. Measure `ullAvailVirtual` at crash (1.2). LAA risk: code that treats pointers as signed ints (2.4, 6) |
| "Save only surfaced, far from contacts, at time compression 1, with nothing in flight" | [F] | 2.4 items 8-10 (replay determinism, flying ammo cursor, torpedo objects) |
| "Mid-patrol saves corrupt the career / saves disappear" | [F] | 2.4 items 1, 6, 7 (DeleteFiles substring match is evidenced data loss) |
| "Too many saves in one patrol corrupt the career; delete old saves" | [F] | 2.4 item 4: `m_saves[100]` with no bound in `GetSavedFilesPerPatrol` / `SaveCareerGame` (evidenced overflow at 101 saves) |
| "Avoid special characters / long names for careers and saves" | [F] | 2.4 items 3, 13 |
| Alt-Tab in full screen crashes or freezes | [F] | Kernel `OTLENG_dx.CPP` swap path: `while (TestCooperativeLevel() == D3DERR_DEVICELOST) GetMessage...` (blocks; a `WM_QUIT` while lost is consumed and the loop spins forever = hang [E]), then `ResetDevice()`: whether every D3DPOOL_DEFAULT resource is released and recreated is to be reviewed; GWX's d3d9 proxy changes the picture |
| CTD on exit | [F] | static destructors writing files at DLL unload (`GameplaySettings`), plugin unload order, MessageNet/ID manager teardown |
| "Microsoft Visual C++ Runtime Library: requested the Runtime to terminate" boxes | [F] | uncaught C++ exceptions -> `abort` (1.1); need the terminate handler to learn where |
| Settings lost on Vista+ when installed in Program Files | [F] | 2.4 item 14 |
| H.sie crew-record-1 collisions | [E] as a code hazard, never observed in-game | 2.5 |
| GWX collision-damage fix silently off with rebuilt Kernel | [E] (docs/dll-rebuild KERNEL_ASSESSMENT section 12) | not a crash; listed because it is a "silent behaviour change across builds" of the same class as 2.4 item 5 |

---

## 4. Bugs already found (crash or data relevance)

From the Kernel review (docs/dll-rebuild KERNEL_ASSESSMENT.md 9.5, K1-K7) [E]:

| Function (Kernel.dll) | Bug | Effect | Found |
|---|---|---|---|
| `sCamera::SetRenderTarget` 0x100156d0 | dereferences `t->data` (0x100156f7) before the null test (0x10015730) | CTD with a null texture and NumTMU > 0 | K4 |
| `sGeometry::Load` (TMAP chunk) | signed set number only tested `< 4` | set 0 or >= 0x80 writes into other `sGeometry` fields (memory corruption from bad data) | K2 |
| `sGeometry::ComputeNormals` | vertex sum writes `normals` without the memset's null test | CTD when `normals` is null | K3 |
| `sGeometry::CreateDrawList` | only warns at 0xffff vertices, then wraps 16-bit indices | garbage geometry from large meshes | K4 |
| `gliReadTGA` / `sTexture::Load` | no bounds checks of header sizes / RLE runs; palette index not checked; colour-map offset bug | out-of-bounds reads/writes from a bad TGA (mods) | K5 |
| `WriteSurface` / `UploadSurface` | DataFormat 7 uses uninitialised colours | undefined texture content | K5 |
| `sHashTable::Clean` (key mode 0) | stores through the entry's ID[1] (0) | CTD when a mode-0 table with entries is cleaned/destroyed (game uses mode 3) | K7 |
| `sHashTable::Find` (modes 0-2) | `FindByID` on a null bucket head | works only because Sweep tests `this` | K7 |
| `copyoverlap` | forward `rep movsb` | overlapping copy repeats the pattern. **Not a bug** (cause review 2026-11-27): sObject::Load relies on the forward-repeat fill; a memmove would break it | K7 |
| `sFloatController/sVectorController::ComputeValue`, `sFloatArrayController::Reset`, `sTransform3DController::Action`, `SetSwapTarget/Source` | missing interpolation cases, NaN from equal values, wrong sub-controller, `y + w` | wrong values, NaN propagation | K1, K4 |
| `InitRenderStates` (OUR bug, fixed) | null `Tex+4` read at start-up | the first game test crashed; fixed, then FUNC-EQ | KERNEL_TEST / section 10 |

From the save/load reading of this document (new, all [E], original behaviour):

| Location | Bug | Effect |
|---|---|---|
| FileManager `CIniFile::SaveFileAs` 0x10004d80, `SaveFile` 0x10005170 | in-place truncating write, `fwrite`/`fclose` unchecked, returns true, modified flag cleared on failure | truncated configs/careers after a crash or full disk |
| `CIniFile::CreateIniData` 0x10005dc0 | a line of 0x2b0a characters ends the parse; the rest of the file is dropped, success returned | silent loss of the file's tail, written back on the next save |
| `CIniFile::CreateIniData` / `SaveFileAs` | no escaping of `[ ] ; = |` in values | player text turns into sections/comments/line breaks |
| `CIniFile::SaveFileAs`, `SetPrivateProfileString` 0x10006090 | `strcpy`/`sprintf` into 0x100/0x200/0x2800/0x2b0c stack buffers without length checks | stack overflow (CTD) for long keys/values/comments |
| `CIniFile::NewSection` 0x10005c50 | comment-only section leaves `hash` uninitialised (used as the section map key) | lookups of other sections can hit or miss at random; GWX's FileManager patch fixes it (`gwx.filemanager_newsection_fix`) |
| `CGameInfo::LoadCrewFile` 0x4e0770 | `NrQual` unbounded vs `m_qual[3]`; `%` by a zero model count; negative indices | memory corruption; divide-by-zero CTD with broken crew mods |
| `CMsgList::Load` 0x4e46b0 | `NbParam`, `Param%d` unbounded (7 / 7x7) | memory corruption from a damaged `.hlm...` file |
| `CGameInfo::GetSavedFilesPerPatrol` 0x4f8f80, `SortSavesByDate` 0x4ef240 | no bound on saves (100), `strcpy` of file names into 32 bytes, prefix/suffix assumptions | patrol-record overflow at 101 saves or with foreign `.cfg` files; `GetFileWriteTime` on a missing `.sav` leaves the dates uninitialised (wrong order) |
| `CPageSaveInGame::SaveCareerGame` 0x4700f0 | no bound on `m_nSaves`; save recorded before the save command succeeds | overflow; phantom saves |
| `CGameInfo::DeleteFiles` 0x4e2200 | `strstr(fd.name, "<name>.")` substring match | deleting/loading one save deletes other saves' files |
| `CGameInfo::DeleteFiles`, `GetSavedFilesPerPatrol` | `chdir` into the folder and no `chdir` back on the `_findfirst` failure path | later relative paths (`data\...`) resolve in the wrong folder |
| `sUnitContact::Serialize` 0x4b3c10 | raw `ContactSample` blocks (vptr + padding); `m_nSamples` unbounded | cross-build CTD, garbage padding on disk, overflow |
| `CNetStream::ReadString` (NetStream.h) | writes up to 256 bytes into an unsized buffer | overflow from a damaged stream |
| `CSimManNet::InstantSave` 0x1002d590 | raw `sObject*` cursor kept across messages | dangling pointer if the object dies before the continuation is serialised [H for occurrence] |
| Multiplayer `CPageModeA::Load` 0x1000ee60 | `fread` on an unchecked `fopen` of `.nop` | CTD when the session file is missing |
| Multiplayer `CReplayConverter::Convert` 0x1000bd80 | `while (left)` with `fread` returning 0 | infinite loop (hang) if the file shrinks |
| Multiplayer `CReplayWriter::SendNetChunk` 0x1000bc20 | one write error closes the writer for the session, silently | the rest of the mission is not recorded: later saves of the session miss events |
| Kernel `OTLENG_dx.CPP` swap (around line 675) | device-lost loop blocks in `GetMessage` and swallows `WM_QUIT` | hang when quitting while minimised / lost |
| Utils `MiniDumper` | never installed; XP SP1 dbghelp from the game folder first; UI from a crashed full-screen process | no dumps in 1.4b |
| `SetUserPath` (FileManager) | uninitialised buffer when `shfolder.dll` is missing | wrong user path |

From the community-patch work [E] (INVENTORY.md, WP docs; GWX/H.sie/Stiebler code, not vanilla):

| Patch | Bug | Our status |
|---|---|---|
| H.sie crew-record-1 store | assumes record 1 is never a real crew member | kept for compatibility (2.5) |
| Stiebler null grid | static buffer installed as `m_pszPatrolArea`, later `EngFree`d; grid buffer inside record 1's name; reads a dead stack buffer for year/flotilla | not reproduced (heap copy, direct reads) |
| `hsie.act` ini loader | a missing `Adr%d` pokes address 0 (CTD); `ReadString` leaks; one modal box per bad entry | replaced by the exe's own loader |
| H.sie crew/boat tables | out-of-bounds table reads for a boat class outside 0..3 (WP4, CPHsieCrewCalc.cpp:59) and past AimGun's tube count (CPHsieSensors.cpp:56) | guarded in our code |
| GWX FileManager `NewSection` | (a fix, see above) | rebuildable from source |

From the DLL rebuild and the in-game tests of our builds [E] (original behaviour, reproduced on purpose; each
needs a switchable fix in stage 2):

| Location | Bug | Effect | Found |
|---|---|---|---|
| EnvSim `VisualDamageManager` copy constructor (`Clone` 0x10013d30) | sets only the two vftable pointers; `m_pOwner` (+0x44) stays uninitialised heap memory | the destructor (0x10013df0) dereferences `m_pOwner` (`FindByID` on its sub-objects) when a cloned manager is destroyed: a CTD or a wild read, depending on what the heap block held before (in 1.4b probably zero by chance; different heap layouts expose it). Fix idea: copy the owner and register the clone as a listener, or zero it so the destructor skips the removal | in-game crash analysis 2026-11-26 (docs/dll-rebuild/CRASH_2026-11-26.md, "Second crash": that crash itself was OUR vftable bug, fixed; this one was found reading the same code) |

More original bugs that the stage-1 packages kept on purpose (gameplay as well as crash relevance) are listed
in each package doc under "Original bugs found" / "Original bugs (kept)" (docs/dll-rebuild/P1.md-P13.md,
EOS1_*.md, KERNEL_ASSESSMENT.md). Review them for crash relevance when stage 2 starts.

**The full read-only audit of 2026-11-26 is [BUG_AUDIT.md](BUG_AUDIT.md)**: 577 findings over every module (two passes),
sorted into fixes without gameplay effect (A) and fixes with gameplay effect (B). What each B bug does today and what
its fix changes (for the user documentation): [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md). The cause, trigger, fix and test
of every category A bug (the work plan): [STABILITY_FIXES.md](STABILITY_FIXES.md).

---

## 5. Plan for stage 2

### 5.1 Instrumentation (our builds only; off or log-only by default)

1. **Crash capture** as in 1.2 (first deliverable: it needs no knowledge of the bugs).
2. **Save/load journal** `<user path>\SH3Stability.log` (rotated at 1 MB, last 64 lines also in the dump):
   one line per operation with time, operation, path relative to the user path, size before/after, result,
   CRC32 of the written bytes, and the game mode. Hooks:
   * FileManager (our rebuilt DLL): `CIniFile::CreateIniData` (bytes read, lines, longest line, sections,
     "stopped at line N" when the length limit cut the file), `SaveFileAs` (bytes, fwrite failures, fclose
     result);
   * Multiplayer.act: `CPageModeC::Load` (save), `CPageModeB::Start/Run` (load: chunks replayed, time of
     the last chunk, `.isf` chunks), `CReplayWriter::SendNetChunk` failures, `Save` copy results,
     converter results;
   * sh3.exe: `CPageSaveInGame::SaveCareerGame/SaveGame`, `PageLoadInMission`/`PageLoadCareer` load and
     delete (list the files `DeleteFiles` removes), `SaveCareer`, `LoadCareer`, `SaveCrewFile`,
     `LoadCrewFile` (counts, out-of-range values), `GetSavedFilesPerPatrol` (count, foreign names);
   * the Kernel message hook: route `WriteMessage` to the journal instead of `IgnoreMessage` (cp/mod
     builds), so "Incompatible input data." and similar engine messages are kept.
3. **Replay divergence probe** (debug variant): during load, compare the replayed state at the end of the
   `.sav` with a digest stored at save time (a new side file `<save>.chk` with a few hashed values: player
   position, time, unit count, contact count). A mismatch proves non-deterministic replay (2.4 items 8-10).
4. **Debug-variant asserts** (a `STAB_ASSERT` that logs + breaks under a debugger, never in release): every
   unbounded count in 2.4 item 4 and section 4; ini line/value lengths; `DeleteFiles` matches (exact
   `<name>.<ext>` expected); `ReadString` destination sizes; vptr of every `CEarthCoords` in contacts after
   load equals the class's vftable; `ullAvailVirtual` below 200 MB logged once.
5. **Fixes, each behind a `communitypatches.ini [Stability]` switch** (default on in our builds, all
   format-compatible with vanilla so saves stay interchangeable):
   * atomic writes: write `<file>.tmp`, check every write and `fclose`, `FlushFileBuffers` for career
     files, `MoveFileEx(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`, keep one `<file>.bak`;
     applies to `CIniFile::SaveFileAs`, `CReplayWriter::SaveAs`, `CMapTools::Save`, `SSaveDate::Save`;
   * `DeleteFiles`: exact base-name match;
   * bounds on every count listed; refuse the 101st save with a message;
   * ini: escape on write (a reversible encoding for `[ ] ; | =` in values that vanilla reads as harmless
     text, or at least strip them from player input at the edit boxes), no silent truncation (grow the line
     buffer);
   * sanitise `ContactSample` on load (restore the live vptr, zero the padding on write).
   Each fix needs a test that shows vanilla behaviour without the switch and the fixed behaviour with it.

### 5.2 Test strategy

* **Native round-trip tests** (new `src/tests/Stability/`, same harness as `src/tests/CommunityPatches/`):
  * `CIniFile` (compiled from FileManager source): write -> read equality for all value types; the
    special characters; lines at 0x2b09/0x2b0a/0x2b0b; comment-only sections; crypted files; documented
    `%f` precision loss as an expected tolerance;
  * crew file: 121 records written by `SaveCrewFile`'s key list and read back; H.sie record-1 values;
  * patrol/career sections: `SavePatrolsSection` / `ReadPatrolsFile` and `SaveCareerSection` /
    `ReadCareerSectionFile` on synthetic careers (needs the gameinfo globals faked);
  * replay files: writer -> reader round trip, `Save` while recording, truncated files, the converter's
    shrink case (must terminate);
  * NetStream: serialise/deserialise sequences shaped like `CGameInfo::Serialize`, truncated and
    bit-flipped streams must set `error` and never write outside the target objects.
* **Differential runs with emucheck** (`re/tools/emucheck.py`, as for the Kernel review): the original
  functions vs ours on mutated inputs (`CreateIniData`, `CMsgList::Load`, `LoadCrewFile` over a fake ini
  object, `ReadString`), to confirm that our sources reproduce the original faults exactly (so a crash in
  the field can be attributed), then that the fixed variants do not fault.
* **Fuzzing**: compile the portable parsers (IniFile.cpp, CfgCrypt.cpp, the replay reader, NetStream)
  with a modern compiler (clang-cl + libFuzzer + ASan) in a separate test target; seed corpora from GWX's
  shipped ini files and from copies of real careers kept **outside the repo**. Data-side CTDs (section 3):
  fuzz Kernel's scene chunk loader (`cEngAnswer::Answer`, `sGeometry::Load`) and `gliReadTGA` the same way.
* **Save-compatibility matrix** (by the user, with a backup of Documents\SH3 first): save with exe A /
  load with exe B for {original, our vanilla build, cp, cp+mod} x {Steam, GWX}; compare the replay probe
  digests and the journal.
* **Reproduction scenarios** (user, with crash capture and the journal on): 101 saves in one patrol; delete
  `at1` next to `Sat1`; a captain's log entry with `[x]`; save with a torpedo running, with shells in flight,
  submerged near a convoy, at high time compression after a long patrol; Alt-Tab in full screen and quit
  while minimised; a long Documents path; a crew mod with an empty head folder.

### 5.3 Order of work

1. Crash capture (`crashcapture.act` + the exe build hook) and `dumpsym.py` with the known-binary table.
2. The journal in our FileManager.dll and Multiplayer.act builds (they are rebuilt from source in stage 1)
   and in the cp/mod exe.
3. Round-trip and fuzz tests for CIniFile and the replay format; differential emucheck runs.
4. The evidenced data-loss fixes behind switches: `DeleteFiles`, atomic writes, save-count bound,
   `LoadCrewFile` / `CMsgList::Load` bounds.
5. Replay determinism investigation with the divergence probe (items 8-10), then the contact vptr issue.
6. Device-lost / exit hangs (Kernel), memory headroom measurements.

### 5.3a After the fixes: load performance (user decision, 2026-11-27)

Once all the BUG_AUDIT fixes are implemented, the next goal is to shorten SH3's notoriously long load times.
Hypotheses, none measured yet (measure first: a per-phase / per-file timing log in our builds, like the
save/load journal):

1. Text parsing: FileManager's `CTextFile::NewLine` (0x10004b10) reads every character with `fgetc` (a locked
   CRT call) and calls `ftell` per line; stock data has ~11 MB of .cfg/.mis/.upc text, the campaign layers
   alone 9 MB (Campaign_RND.mis 6 MB), parsed at every patrol start, then hashed into CIniFile's lists.
2. In-mission save loads replay the whole recorded message log from the mission start (2.1), and the log
   keeps growing across save/load cycles: late-patrol loads should be much slower than early ones.
3. Mission start creates every active campaign unit of the date, not only those near the player, with their
   ship classes (stock: ~600 MB of .dat/.sim/.zon, ~300 MB of textures).
4. Smaller: 1 KB `fread` copies, CPU TGA decoding, EngAlloc's per-allocation bookkeeping, single-threaded
   loading.

Constraint: any change must keep the loaded state identical (the in-mission save format and its replay
determinism depend on it), and stay switchable like the other fixes.

Started 2026-12-17: the timing log `[Debug] LoadTimeLog` (per load: phases, files by kind, the 20 slowest files,
every late-binding pass) and a fifth hypothesis, the scene loader's late binding (Kernel `SolveLateBindings`: a full
linear search per pending binding at the end of every loaded file), with an index-based solver behind
`[Stability] FixLateBindingIndex`: [LOAD_TIMES.md](LOAD_TIMES.md), which also says what to measure in the game.

### 5.4 What to ask the user to collect while playing

* Enable WER LocalDumps now (works with every exe, no install): `DumpType=2`, `DumpCount=20`; after any
  CTD send the newest `.dmp` from `%LOCALAPPDATA%\CrashDumps` plus the Event Viewer "Application Error"
  entry (faulting module and offset), which exe/DLL build was used (original / ours / which commit), GWX or
  not, the JSGME mod list, and what happened right before (menu or mission, surfaced/submerged, time
  compression, saving/loading, Alt-Tab).
* Once crash capture exists: the `Crashes\*.dmp` + `.txt` pairs instead.
* For save problems: **before loading a suspicious save, zip the whole career folder**
  (`Documents\SH3\data\cfg\Careers\<name>\`, for GWX `Documents\KC\...`) and again after the problem shows;
  include `save.tmp`/`replay.tmp` from `data\cfg` and the journal. Note the number of saves in the patrol,
  whether SH3 Commander or another tool touched the career since, and the save names used.
* Memory: on long sessions note Task Manager's commit size of sh3.exe when it crashes (until the sidecar
  records it).
* These files contain the Windows user name and career names: share them privately, not in the public
  repository.

---

## 6. x86_64 notes (stage 3)

Formats and code that depend on 32-bit pointers or on struct layout:

| Item | Where | Issue on x64 |
|---|---|---|
| `ContactSample` raw blocks | Mission/MisContacts.cpp `sUnitContact::Serialize` (`SerializeBlock(m_samples, sizeof(m_samples))`) | contains a `CEarthCoords` with a vptr: 0x40 bytes on x86, larger on x64; saves and MP packets hold 32-bit vptr values and padding. Needs an explicit field-wise 32-bit format (and a reader for the old raw one: skip the vptr slot, read doubles/floats at the x86 offsets) |
| 4-byte raw blocks of ints/enums | MisContacts (`m_type`, `m_side`, `m_nSizeClass`, `m_kind`), Menu/SaveMsgs.cpp (`m_44.*`, `m_58.*`) | little-endian raw, fine while the fields stay 32-bit (enums are 32-bit in MSVC x64); keep `int32_t` types |
| `.dte` (5 raw ints), `.nop` (raw int), net login file (raw 0x11 + 0x12 byte records) | MapTools.cpp `SSaveDate`, Multiplayer Pages.cpp / PageModes.cpp, PageComMain.cpp | fine with fixed-width types (`long`/`int` are 32-bit on Win64 LLP64) |
| Replay chunk header and file head | Multiplayer Replay.cpp `SChunkData`, `SReplayFileHead` | explicit big-endian ints/short/byte; floats through int casts: portable; the in-memory `m_pData` is not written |
| MessageNet packets and message bodies | MessageNet, SH3/Pages/NetStream.h | explicit big-endian; portable except the raw blocks above; MP with original 32-bit peers requires byte-identical bodies |
| Pointers passed as `int` across interfaces | Replay.cpp `GetChunk(int *data, ...)`, `SendNetChunk(int data, ...)`, PageModes.cpp `SetSourceA((int)w)`, `msg->vf10((int)rec)`; SH3Sim `CSimManNet::m_n84 = (int)world->child`, `CSimDCRackNet::m_n84` as a list head; many `*(int *)` casts in Kernel `cEngAnswer::Answer` over chunk data | pointer truncation; must become `intptr_t`/typed pointers. Not on disk, but every such site breaks |
| LAA (already in our 32-bit builds) | any `(int)pointer` compared with `< 0` or used in signed arithmetic | addresses above 2 GB turn negative; audit the same sites before relying on LAA |
| Kernel scene data `.dat/.sim/.zon` | Kernel Load.cpp `cEngAnswer::Answer`, `sGeometry::Load`, controllers' `Load(data, size)`, `sRuntimeClass::GetInfo` blocks (`memcpy(p, d, *d + 4)`) | the files hold 32-bit IDs, not pointers (objects are linked by `ID[2]`); but property descriptors (property.dll `CProperty`, `CArrayProp::GetElemAddr`) address members by offset inside controller objects: any raw copy of a controller struct from file data breaks when the struct layout changes. To audit before stage 3 |
| Big file / archive indices | FileManager BigFile.cpp, Archive.cpp | u32 sizes/counts, 0x28-byte entries: portable with fixed-width types |
| In-memory record layouts saved field by field | `SPatrol` 0x6dd8, `SCareer` 0x5d0, `SCrewRec`, `CMsgRecord`, `CGameInfo` 0x281840 (ini keys) | text formats are layout-free; only the `ENG_ASSERT_SIZE` checks and offset-named members (`m_1fea58`) need care; H.sie's absolute addresses (0x5f631c, 0x63e000 block) have no meaning on x64: the record-1 state must be expressed by key, as recommended in 2.5 |
| CIniFile in-memory | FileManager IniFile.cpp (`strSection`/`strEntry` with pointers, `hash` int, `EngAlloc`) | memory only; fine |
| Crash capture | section 1.2 | dumps and `dumpsym.py` must handle both architectures; the known-binary table gets x64 entries |

General rule for stage 3: before porting, give every save-relevant message body and side file a documented
field-wise layout (this document's section 2 is the inventory), add a version byte to new files, and keep a
reader for the vanilla 32-bit forms so existing careers and in-patrol saves load.
