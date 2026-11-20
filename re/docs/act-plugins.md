# .act plugins: survey and reconstruction order

The `.act` files are ordinary Win32 DLLs (link 7.10, base 0x10000000, `.reloc` present) that
Kernel loads as plugins. Each one registers controller/runtime classes with Kernel
(`sRuntimeClass`). Most use the `TRuntime<T, id, Base, RuntimeClass>` template from
`../Utils/TRuntime.h`, whose `RuntimeClass` statics are exported. sh3.exe imports only from
`movietex.act`.

Data: `python re/tools/act_survey.py [name.act ...]` prints the full report: sections, Rich, every
export (undecorated), imports per DLL with header coverage, `__FILE__` strings, and the GWX vs
Steam diff. `--tsv` prints one line per plugin. The survey uses no Ghidra export.

## Inputs and what is not a target

* **Reference copies:** `E:\SH3\vanilla\steam\*.act`, 17 files. Patched GWX copies are never
  reconstruction targets.
* **Matching copies:**
  * The SH3Sim.act in `vanilla\patch14b_download_us_starforce` and in `vanilla_extract\files` is
    identical to the Steam copy.
  * GWX's CameraBehavior, SH3Collisions and hsie.act are identical to the H.sie V16B1 supplement
    copies.
* **Excluded:**
  * `GWX\hsie.act` is H.sie's own code. It has no Steam copy and no Rich header. It is a MinGW
    build: its `__FILE__` strings are gcc-4.4.1 `cygming-shared-data.c` and `pseudo-reloc.c`, and
    it imports msvcrt.dll. It is not game source.
  * `GWX\data\Terrain\Pal\Terrain.act` is a colour palette file, not a PE.

## Survey (Steam copies)

Columns:
* **func**: rough function count from a byte scan (call targets ∪ int3-padded starts ∪ code
  pointers ∪ exports). It includes about 15-20 CRT startup functions and is accurate to about
  ±25%. For movietex the scan finds 50 and Ghidra 39.
* **C++ obj**: the Rich count for 96/3077. Each plugin's object counts include the CRT: every
  plugin has 95/3077 x7 (C) and 15/3077 x2-3 (masm) CRT startup objects, like the engine DLLs.
* **phantom**: the Rich Import0 count minus the real imports. These are imports referenced only
  by COMDATs that were discarded; see `sh3exe-link.md` and `utils.md`. A value of 0 means the IAT
  order follows directly from the source.
* **eng. imports**: the import count per engine DLL. All plugins also import MSVCR71 and KERNEL32.

| plugin | size | .text | func | C++ obj | exports | eng. imports (+ other) | phantom | GWX copy | Ghidra |
|---|---|---|---|---|---|---|---|---|---|
| BezierWaypoint | 13,312 | 0x14db | ~65 | 3 | 9: class `sBezier` (ctor, copy ctor, op=, vftable, 5 virtuals) | Kernel 27, property 32 | 0 | identical | no |
| movietex | 15,872 | 0x1d8b | 39 (Ghidra) | 3 | 10: class `movietex` | Kernel 32, property 18 (+ AVIFIL32 7, binkw32 9) | 0 | identical | **yes** |
| anim | 16,896 | 0x1fab | ~88 | 4 | 0 | Kernel 43, property 27, Utils 1 | 0 | identical | no |
| CameraManager | 18,944 | 0x1acb | ~86 | 4 | 25: `CCameraManager` + 2 statics + 1 TRuntime RuntimeClass | Kernel 69, property 14, Utils 5 | 0 | identical | **yes** |
| EventCamera | 24,064 | 0x2feb | ~99 | 4 | 5 | Kernel 55, property 18, FileManager 3, Utils 2 | 0 | identical | **yes** |
| Particles | 65,536 | 0x8f3b | ~73 | 4 | 0 | Kernel 86 (18 not used by sh3.exe: sPointSpriteGeometry, math), property 38 | 0 | identical | no |
| LipsSync | 36,864 | 0x3314 | ~101 | 9 | 0 | Kernel 38, property 36 (+ MSVCP71 5) | 81 | identical | no |
| StateMachineCtl | 45,056 | 0x4914 | ~201 | 12 | 0 | Kernel 59, property 32, StateMachine 15, Utils 9 (+ MSVCP71) | 83 | identical | no |
| EffectManagers | 45,056 | 0x45fb | ~166 | 11 | 3 | Kernel 43, property 35, StateMachine 12, Utils 3 (+ MSVCP71) | 82 | identical | no |
| SH3Sound | 73,728 | 0x91bb | ~238 | 15 | 11 | Kernel 68, property 32, FileManager 5, Utils 2 | 0 | **patched** | no |
| CameraBehavior | 86,016 | 0xad0b | ~461 | 23 | 55: CFollowPath/CFreeMove/COptical + 8 TRuntime RuntimeClass | Kernel 100, property 41, StateMachine 10, Utils 8 | 6 | **patched** | no |
| EnvSim | 147,456 | 0x139ab | ~368 | 24 | 0 | Kernel 122, property 37, MessageNet 35, FileManager 1, Utils 2 | 63 | **patched** | **yes** |
| SH3Collisions | 147,456 | 0x17040 | ~645 | 25 | 5 | Kernel 97, property 37, MessageNet 41, FileManager 12, Utils 15 (+ MSVCP71) | 81 | **patched** | **yes** |
| SH3Controllers | 147,456 | 0x13b0b | ~661 | 47 | 5 | Kernel 177, property 37, StateMachine 11, FileManager 23, Utils 5 | 65 | identical | no |
| Sound | 217,088 | 0x1cffb | ~510 | 18 + 1 (96/4035) | 72 | Kernel 43, property 34, Utils 2 (+ DSOUND, WINMM, ole32, USER32) | 7 | identical | no |
| SH3Sim | 278,528 | 0x31a5b | ~1067 | 3 + **38 LTCG** (100/3077) | 0 | Kernel 63, property 42, MessageNet 36, SimData 1, FileManager 3, Utils 1 | 116 | **patched** | **yes** |
| Multiplayer | 393,216 | 0x4ce9a | ~2300 | 145 | 0 | Kernel 35, property 6, MessageNet 44, FileManager 13, Utils 1 (+ WS2_32 29, WININET 4, MSVCP71 9) | 93 | identical | no |

Rich header, other notable entries:
* **`105/2067` (an oldnames alias object, as in FileManager):** EffectManagers, LipsSync,
  movietex, SH3Collisions, SH3Controllers and SH3Sound have one each; Multiplayer has 3 and
  Sound 2.
* **movietex: `25/9466 x2`.** An import library from an older linker, presumably RAD's
  `binkw32.lib`. It also has 2 extra `93/2179` entries, for AVIFIL32 from the PSDK.
* **SH3Sim: `100/3077 x38`.** prodid 100 is cl 13.10 **/GL (LTCG) C++**, verified 2026-10-28 by
  linking a `/GL` test DLL with link 7.10 /LTCG, which produced `100/3077`. 38 of SH3Sim's 41 C++
  objects were compiled with whole-program optimization, so code generation happens at link
  time.
* **Sound: `10/8966 x21`, `11/8168 x1`, `93/4035`, `96/4035`, `95/2179`.** These are objects
  from VC6 and from a pre-release or DDK 7.10 build. They are third-party static libraries, Ogg
  Vorbis and EAX (both strings are in the file), and cannot be rebuilt with our toolchain from
  source.
* **LipsSync: no int3 padding.** Only 3 padded starts, against about 100 call targets, most of
  them unaligned. Its own objects were therefore built without function-level linking (not
  `/O2`, which implies /Gy). Its flags must be determined first.

### Patched files (GWX vs Steam, same offsets)

| plugin | difference | source (STATUS.md) |
|---|---|---|
| CameraBehavior | 30 bytes, 3 runs: PE checksum (hdr 0x1ff), `.text` 0x10002683+5 (hook), 0x1000bfd0+25 (code in .text slack) | H.sie V16B1 (= supplement copy) |
| SH3Collisions | 70 bytes, 2 runs: `.text` 0x10001460+8, 0x10018050+78 (.text slack) | H.sie V16B1 (= supplement copy) |
| SH3Sound | 304 bytes, 4 runs: checksum, `.text` 0x100063da+7 (hook), 0x1000a1fb+217 and 0x1000a300+107 (code cave in .text slack) | Stiebler 4C (= kit copy) |
| EnvSim | +4 KB `.patch` section (exec), header/section-table edits, 292 bytes in 16 runs (`.text` 0x10003c06, 0x1000dc16-0x1000ddc4, 0x10014a00+289 ...) | H.sie + Stiebler 4C (= kit copy) |
| SH3Sim | +4 KB `.patch` section, 103 bytes in 20 runs (`.text` 0x10007cd2 ... 0x10032a70+34, 2 `.reloc` edits) | H.sie + Stiebler 4C (= kit copy) |

All five have a clean Steam original, so patch status does not block any of them. The Steam
copy is the target. A patch layer, as for sh3.exe, can be extracted later.

### Imports versus our headers

* **Kernel.h:**
  * It declares all 637 exports, so every Kernel import is at least declared.
  * Imports that sh3.exe does not use have an unverified import form (dllimport versus thunk):
    sPointSpriteGeometry, sConicLight, sCamera statics (fog, dLightState, LineTo3D/MoveTo3D),
    the free math functions (MatrixProduct*, GetMatrix, VectorialProduct, Quat*), the
    sRenderController and sRuntimeInstance copy constructors, gliReadTGA, and others.
    `act_survey.py` lists them per plugin.
  * Kernel.h lacks:
    * `sController::operator=` (used by CameraBehavior, CameraManager, Sound, movietex);
    * `sRefTarget::operator=` (CameraManager);
    * the **vftable data imports** `sInput::`vftable'` (CameraBehavior) and
      `sAutoPointer::`vftable'` (CameraManager). These mean the client inlines the constructor
      of a dllimport class.
* **property.h:** every property import is named in it. sh3.exe imports nothing from
  property.dll, so the .act files are its first clients and the import form is unverified.
* **Utils.h:** all names are present, including `Trace`, `GetVoiceShortPath` and the `utl::`
  geometry helpers. **`TRuntime.h`** (reconstructed 2026-10-28 from CameraManager/EventCamera,
  see `cameramanager.md`) is attested as `../Utils/TRuntime.h`,
  `../../Utils/TRuntime.h` and `...\src\utils\TRuntime.H` in CameraBehavior, CameraManager,
  EventCamera and SH3Sound. The exported `TRuntime<...>::RuntimeClass` statics and
  `TConfiguratorCtl<...>` fix its template signature.
* **StateMachine.h, MessageNet (IMessageNet.h), FileManager.h, SimData.h:** all imports are
  named. A few are not used by sh3.exe:
  * `SME::CAction::RegisterManual/UnRegisterActions`,
    `IStateMachineClass::NewStateMachineClass`, `CGraphElem::DeleteMe`,
    `CArgsParser::GetIntParam`;
  * `MsgNet::IObjectCreator::Create`, `GetMessageDest`, `IIDManager::IsObjectServer`;
  * FileManager `RemoveFile/SetSaveLoadFile/SetSaveLoadPath`;
  * `CUnit::CUnit()`.
* **System:** AVIFIL32 and WININET come from the PSDK. binkw32 needs a generated import library
  (`mkimplib.py`) restamped to comp.id 25/9466.

## Recommended order

**Hybrid relinks (2026-10-29).** CameraBehavior, SH3Controllers, Sound, EnvSim, SH3Collisions,
SH3Sim and Multiplayer relink as a *hybrid*: the original's code and data bytes, with only the
sh3match MATCH functions compiled from source and spliced in at their original addresses. Their
residues (CameraBehavior's 0 included) measure the harness, not the reconstruction. Hybrid: compiled
functions of the survey count: CameraBehavior 342 of ~461 (2026-11-10, cps pass: FreeMove Initialize, SetFromTarget, three `??_E` through the `KERNEL_CTL_DTOR_SPEC` opt-in, FreeMove::Action at its original size and frame; from-source 63,654; 334 cbr pass; 328 2026-11-04, gap2 pass; 324 2026-11-03: all 20 TUs written), SH3Controllers 501 of ~661 (2026-11-10, scs3 pass: BirdCtrl, Focusable3DObj, Flag; 485 2026-11-04, gap2 annotations: +16 exact matches; scs pass 469: 42 TUs, RadarView, SensorData and the ShellCounter TU written; BirdCtrl's flock and the Actions of SearchLightEffect, MoveCannon, MeshAnimation, GenControl, UnitMark, WatchMan, WaterReflection), Sound 187 of
~510 (2026-11-10, cps pass: InitBufferDesc/SafeRelease without `static` (register convention), SoundSystemInit, CSSource::Play; from-source 146,913; 2026-11-10, rb pass: CSSource::SetRange; 182 2026-11-10, scs3 pass: Mp3Stream, SdPlaylist, Playlist, SMicrophone; 167 2026-11-04, gap2 annotations: +15 exact matches; scs pass 152: CSSource, the file readers, SoundSourceCtl::Action), EnvSim 262 of ~368 (2026-11-04, gap2 pass; 254 .text gap pass; no STUB left), SH3Collisions 401 of ~645 (2026-11-04, gap2 pass; 360 .text gap pass; every function body written: the ColisionableObject and DamageEffects controllers, StaticObject, TerrainCollider, the Zones.cfg load/save, the Serializes), SH3Sim 675 of ~1067 (2026-11-10, twentieth pass: wpn_SubTorpedoSys's slots vf26-vf32/vf34, Update and three new helpers (LoadTube, Reload, Launch) written, the weapons' Init/Fire (KGun Init/Fire, Searchlight Init/SetOn, Hedgehog Fire, BoldsLauncher Init/Fire, DCRack Init) and CSimUnitBase::CreateNet; 55 -> 37 STUBs; recipes 13/32 swept (no recipe-13 site; one recipe-32 `double`, BoldsLauncher Fire); hybrid residue 2,433 unchanged, from-source 199,593 -> 198,427; 663 nineteenth pass; 655 eighteenth pass: ten more matches from size and structure fixes (CopyFrom, Message, CAIShipGroup::Update, SimLinkDrop, CSimCountLink::Set, Hedgehog's ??_G/copy ctor, three nets' SendNetMessage with the `Post` null test); hybrid residue 2,433 unchanged, from-source 208,515 -> 206,336; 645 (2026-11-09, seventeenth pass: every cmdr_AIShip slot written (the group and order classes, Message, vf30, vf32, vf36-vf39 and their helpers), the vf40 debug text of unit_Ship/unit_Submarine/unit_Airplane, `cmdr_AIUnit::NextWaypoint`, `SimMadV`, the net ??_G group placed at 0x1001ee80; hybrid residue 2,433 unchanged, from-source 211,968 -> 208,515; 637 (2026-11-04, gap2 annotations: +28 exact matches found with `tools/ann_ltcg_unannot.py`, and obj_Hydro::vf40 recovered; sixteenth pass 608: cmdr_AIFight complete (Init, the scan vf30 with the sensor model Detect, the contact sharing vf31, the fire control vf33, ReleaseUnits, Engage/Assign and the point helpers), the parts' Init/Update (Extensible, Snorkel, Pendulum, Funnel, Sensor) with the Sim.cpp point transforms, eight cmdr_AIShip members (dtor, Init, Update, Leave, LeaveFormation, NewPoint, the target choice vf35, the follow helpers); hybrid residue 2,433 unchanged, from-source 213,829; fifteenth pass: the large net Serialize functions, the KGun/Hedgehog/SubTorpedo nets, the AI nets' members, no from-source placeholder left; fourteenth pass: amun_Torpedo::Update and copy ctor, TU 30's unit and weapon net members, 17 from-source placeholders left of 53; thirteenth pass: TU 30's helpers, the double helpers and CSimExtensibleNet::Action written; a from-source /LTCG link `layouts/sh3sim_src.py` beside the hybrid; twelfth pass: STUBs replaced by real bodies in the ammunition, the bomb/torpedo nets, AIUnit and Extensible; eleventh pass: every /GL TU now has a source file: 36 TU files for the 38 objects, Snorkel/ConningTower/Pendulum sharing Extensible.cpp: Sim, Airplane, CostalDefense, Hydro, Ship, Submarine, the seven weapons BoldsLauncher..SubTorpedoSys, Turret (in part), the six AI commanders AIAirplane, AICostalDefense, AIFight, AIHumanSub, AIShip, AIUnit (class skeletons, large members STUB), the eight ammunition TUs Bold, Bomb, DepthCharge, Shell, Torpedo, LuTorpedo, FaTorpedo, AcousticTorpedo (class skeletons, large members STUB), the code-only SimNetEx (the region before SimMessages: the later classes' net members and the stream helpers, partly), SimMessages, SimNet (TU 30, partly), SimLabel (TU 31, with the weapon base's members and its attaching ctor), Extensible (with Snorkel, ConningTower, Pendulum and unit_Ship's two rotating parts' Action), Funnel, Sensor, SimUnit (TU 38); the shared helpers of Hydro/Ship/Submarine/Cannon/Turret; plus the FITTED caller stand-in SimRefs.cpp; LTCG: the spliced code is the generated code of a scratch /LTCG link, `tools/sim2_splice.py`, not object sections), Multiplayer 1091 of ~2300 (2026-11-10, twenty-second pass: GSAddress.cpp 12/19 -> 18/19 (Format through `in_addr`, the `&m_Addr` pointer locals, SetBroadcast written out), KeepAlive, Purge and MakeName (merged tails), recipes 13/32 swept (no site in Multiplayer), per-object order 198 -> 191 out of place (CLobbyLan's empty virtuals, inline base constructors); from-source residue 343,109 -> 343,663 (.text now 0x20 long); hybrid 1091 spliced, residue 1,165; twenty-first pass: Client.cpp, Lobby.cpp, NetworkTester.cpp and Master.cpp in address order with out-of-line members (out of place 43 -> 11, 10 -> 3, 13 -> 8, 18 -> 6), CLobbyLan::Process matches (a TU-local inline ReadInt; the CGSLobbyLan::CreateSession placeholder goes), from-source residue 342,555 -> 343,109 (337,855 without Master.cpp: an ICF survivor move), placeholders 1, aliases 13; hybrid 1082 spliced, residue 1,165; twentieth pass: six from-source placeholders written (CReplayConverter::Convert, the writer's SetOffset, CGSDownload::GetInterface, CPageBase::GetB, the bit stream view: Pack/Unpack match), SendFile and Send match, CFileMessage::Serialize and CReplayMux::Write written (STUB); from-source residue 354,431 -> 342,555 (342,093 before the socket forms that return -1 through n), .text 0x60 short of the original, placeholders 2, aliases 13; hybrid 1081 spliced, residue 1,165; eighteenth pass 1076: GameServer.cpp 71/77, in address order (AcceptPeer still on line 363, deferred; 18 -> 5 out-of-order notes), its last seven members written (RegisterPlayer 0x1003a730, Create, OnUdpAddress, CheckResults, OnRegister, SetGameResult; CheckPlayers STUB), the constructor/destructor and the list destructors match; from-source residue 371,436 -> 354,179, 393,216 bytes (the original size; was 385,024), 23 placeholders, 33 aliases, ballast 2575; hybrid 1076 spliced, residue 1,165; seventeenth pass 1065: GameServer.cpp +27 (the message dispatch and its handlers), FileTransfer +1 (gap2 exact match); from-source residue 371,436, 29 placeholders; sixteenth pass 1037: the server side linked again; fifteenth pass: three new `.\Source` objects GSSocket.cpp 16/20, GSAddress.cpp 12/19 and GSRegistry.cpp 25/28 (the socket/address classes with every view of them unified, the LAN session registry of XCU 15, the id map and player table), CGameServer's layout, constructor and destructor (STUB); from-source placeholders 85 -> 30, aliases 48 -> 44, residue 375,608 (positional; was 374,780); hybrid residue 1,165 unchanged; fourteenth pass: a from-source link `layouts/multiplayer_src.py` beside the hybrid (360,448 bytes against 393,216, residue 374,780: the ubi.com SDK a FITTED blob at its original link position, 44 controller and `.\Source` TUs compiled as written; 37 STUB/DIFF functions and ~14 KB of unwritten `.\Source` code, plus the server-side objects /OPT:REF drops); Master's page globals (XCU 5-8), GSLinkPack.cpp split off GSLinkMsg.cpp (ReadMsg matches), GSSession FindPlayer and GSSessionList Find (a result local set before `break`), CGSLobbyInfo's `??_E` 0x10046170 explained (a strong ??_E from an array new in GSService.cpp); hybrid residue 1,165 unchanged; thirteenth pass: GameClient.cpp 66/76 and GameLobbyRemote.cpp 29/29, the lobby message packers; twelfth pass: eight more `.\Source` objects and GameLobbyLan.cpp: the client link service GSLink.cpp 24/26 (CGSService moved to the shared GSService.h), its connecting subclass GSConnect.cpp 12/12, the lobby base with the virtual base GSLobby.cpp 20/20, the session record and list GSSession.cpp 9/10 and GSSessionList.cpp 8/9, the lobby message GSLinkMsg.cpp 13/15 and its handler GSLobbyMsgs.cpp 15/15, the 0x1d8-byte record GSLobbyInfo.cpp 3/3, GameLobbyLan.cpp 19/19 (the whole LAN lobby), the global timer of XCU 16 in GSResult.cpp (9/9); no controller STUB flipped; eleventh pass: eight new `.\Source` objects SimpleCrypt.cpp 17/19 (the message cipher; Scramble/Unscramble STUB), GSByteOrder.cpp 8/8, ClientPlayer.cpp 5/5, GSItem.cpp 7/7, GSString.cpp 10/10 (the helper range 0x100417e0-0x10041d66 is four objects: their calls are not inlined under /Ob2), GSTimerBase.cpp 10/10, GSLobbySettings.cpp 7/7, GSResult.cpp 7/7; GSService.cpp + the four vtordisp thunks (16/16); SessionInfo `Clear` matches; the controllers are confirmed `/O2 /Ob1` (plain /O2 loses 7 matches in Client, FileTransfer, Replay and Pages and gains none: `tools/mp11_flags.py`); tenth pass: the `.\Source` library is built with /O2 alone (= /Ob2: its deleting destructors inline the out-of-line destructors of their own TU); new `.\Source` objects GSService.cpp 12/12 (the task class and the service with a virtual base, 0x10045f20), GSBitStream.cpp 16/16, GSMessage.cpp 16/16 (SByteFifo, CStaticMessage), GSPacker.cpp 48/48 (the system message packers from 0x1003f180), GSTimer.cpp 6/6, GSTrace.cpp 6/6, GSPlayerList.cpp 12/12, ClientPlayerList.cpp 13/13, GSSelect 7/7; the ubi.com SDK (0x100100e0-0x10035000) is now treated as a third-party blob (no further SDK work; its evidence is recorded in multiplayer.md); ninth pass: the local pages' large handlers (PageModes.cpp 25/25: the load/save/replay handlers and the chunk-time sync 0x1000f230), NetworkTester.cpp 33/34 (Action, DrawGraph, BeforeRender), ServerPlayer.cpp 11/11; two new `.\Source` objects GSSelect.cpp (the select() set, 6/7) and GSNames.cpp (4/4); the /GS ubi.com SDK has its own project `Multiplayer/GameServiceSDK/` (build.json with /GS; GSConfig.cpp 4/4, the first SDK object, and GSIniFile.cpp 2/3); eighth pass: the session page's handlers (PageNetSession.cpp 38/40: PollLobby, PollStarting, PollLoading, the five requests, Leave, PollGame, CopyPlayers, StartRecording; the master/connection/players/barrier queries are flat `__forceinline` helpers of the form `c = m ? m->GetClient() : 0; if (!c) return 0;`), Pages.cpp 16/17; the six `.\Source` objects are compiled WITHOUT /GS (no cookie at all in 0x10035660-0x100461e6; the /GS code is the ubi.com SDK before them and the late object), GameServer.cpp 11/11 (AcceptPeer 0x1003b8b0 on line 363, Log, SetPort, Close, Dispatch, Reset, the list template's Find/Clear); a provisional object map of the library (`tools/mp8_gsmap.py`: 51 evidence segments); no other controller TU calls an MSVCP71 member (only FileTransfer and LobbyRemote are attested PCH users); seventh pass: the std::string imports are a precompiled header (FileTransfer.cpp and LobbyRemote.cpp `/YuStdAfx.h`); other TUs as in multiplayer.md; `reloc_ballast` 3137 (unchanged, .reloc 21,382); not started: the local pages' large handlers and most of the game-service library).
The other plugins (items 1-8) are linked entirely from compiled source.  EnvSim then also has a
from-source link (2026-11-02, `layouts/envsim_src.py`, STUBs compiled as written) with residue
139,843 bytes (81,920 of 147,456 bytes; `envsim.md`, fifth pass); sixth pass (2026-11-03): the star
catalogue and Delta T tables, the astronomy, Clouds/Rain/ShipWake/ShipWakeRender/GeneratorControl
Action/BeforeRender and VisualDamage::Action written: 106,496 bytes, residue 138,258 (the residue
only falls much once `.text` reaches the original size; `envsim.md`); seventh pass (2026-11-03):
SEnvMgr's manager code, the EnvColors lookups and VisualDamage::OnHit written, no STUB left:
147,456 bytes (the original size), `.text` 0x1365b of 0x139ab, residue 105,859; `??1IBaseObject`
no longer imported (IMessageNet.h opt-in `MSGNET_INLINE_IBASEOBJECT_DTOR`).  `.text` gap pass (2026-11-03): `.text` 0x1380b (416 bytes short, from 848), residue 105,501; OnHit's
face classification, Animate's weather update, the star/compass point tails (inline memset), UpdateWaves'
indexed waves, the VC7.1 `_Tree::find` shape of the ship map (`envsim.md`, ".text gap pass"). CameraBehavior too (2026-11-03,
`layouts/camerabehavior_src.py`, the 20 TUs plus two FITTED placeholders for the 6 phantom imports):
residue 64,851 bytes (63,123 after the cbr pass, 2026-11-10), same size (86,016), section layout, Rich header (Import0 included) and import
directory and export names as the original (`camerabehavior.md`, fifth pass). The /Yu hypothesis (cbp pass, 2026-11-04) was tested on CameraBehavior, Particles and SH3Sound by per-object emission order: no PCH reproduces more of the original order. It was rejected for CameraBehavior and SH3Sound; for Particles it is equivalent to the current fit and not applied (`pch-survey.md`, "cbp pass").
SH3Controllers too (2026-11-03, `layouts/sh3controllers_src.py`, the 41 TUs plus a generated FITTED
object of discardable stubs for the 65 phantom imports, all modelled as MSVCP71 imports as in the
hybrid): residue 139,817 bytes (106,496 of 147,456 bytes), same import DLL order, export names
and module name; `sh3controllers.md`, fifth pass.  2026-11-04 (scs pass): 135,168 bytes, `.text`
0x11bdb of 0x13b0b, residue 138,820, 11 imports missing (`sh3controllers.md`, "scs pass").
Sound too (2026-11-03, `layouts/sound_src.py`, the 10 game TUs plus a FITTED placeholder for the 7
phantom imports; the third-party code stays original bytes as FITTED blobs: the wave reader and
mpglib after the game TUs, the constant pool, the VC6 Vorbis/EAX library and libogg's bitwise.c):
residue 179,852 bytes (208,896 of 217,088 bytes: STUBs), same section names, import DLL order and
names with hints except `_purecall`, Rich Import0 (141), and export names (`sound.md`, fourth pass).
2026-11-04 (scs pass): the original size (217,088 bytes), `.text` 0xc0 short, every import with
its hint (`_purecall` included), residue 148,997 (`sound.md`, "scs pass").
SH3Collisions too (2026-11-03, `layouts/sh3collisions_src.py`, the 18 game TUs plus four FITTED
placeholders for the 81 phantom imports, no blobs): residue 141,249 bytes (73,728 of 147,456 bytes:
ColisionableObject, DamageEffects and SH3ColManager are mostly unwritten), same section names, Rich
records but Import0 (259 against 313), import DLL order, import names with hints a subset of the
original's, and export names (`sh3collisions.md`, fifth pass).  Sixth pass (2026-11-03): the
initialised `.data` is complete (SH3ColManager's name and axis/triangle tables, StaticObject's cube
corners): byte-identical to the original's apart from relocated pointers; residue 141,238.  Seventh
pass (2026-11-03): SH3ColManager's collision code, the zones mesh virtuals, RestrictMovement's Action
and the geometry helpers written (all within a few bytes of their size); 98,304 bytes, `.text` 0xdb60
of 0x17040, residue 141,089.  Eighth pass (2026-11-03): every remaining body written (the
ColisionableObject and DamageEffects controllers, StaticObject's grid, TerrainCollider::Collide, the
Zones.cfg load/save, CZonesCtrl::Load/UpdateZones, the message Serializes, CExplossive::Explode,
SinkingEffects/SH3CollisionEffects); 143,360 bytes, `.text` 0x16bb0 (1,132 bytes of game code short),
residue 136,249.  `.text` gap pass (2026-11-03): `.text` 0x16c20 (1,056 short), residue 136,213; the
class's default sAmmoDamageInfo global and ColisionableObject's `.bss` layout recovered; the remaining
gap is mostly VC7.1 STL inlining (`vector<IExplosive*>::_Insert_n`, `sh3collisions.md`, ".text gap pass").
gap2 pass (2026-11-04): `_Insert_n` closed (it is compiled after its in-class virtual caller and
inlines from IL; `sh3collisions.md`, "gap2 pass", cl-emission-order.md); `.text` 0x16cc0 (896 short),
residue 135,997; hybrid 401 spliced, residue 674.  EnvSim hybrid 262 spliced (563), CameraBehavior
hybrid 328 spliced (0); their from-source links unchanged (`tools/gap2_unannot.py` finds unannotated
exact matches).
gap2 annotations on the other plugins (2026-11-04): `gap2_unannot.py` over every annotated TU; exact matches
annotated where sh3match/ltcgmatch confirm MATCH: SH3Sound 141 -> 166 MATCH, Sound 152 -> 167 (hybrid spliced
167, residue 3,733), SH3Controllers 469 -> 485 (spliced 485, residue 813), Particles 27 -> 33, BezierWaypoint
46 -> 48, movietex none, SH3Sim 608 -> 637 spliced (residue 2,433; LTCG variant `tools/ann_ltcg_unannot.py`).
Whole-file residues unchanged (annotations only).  See each plugin's doc, "gap2 annotations".

1. **BezierWaypoint.act.** It is the smallest file (13 KB, about 45 functions of its own) and a
   single TU (`.\BezierWaypoint.cpp` plus `bezierwaypoint\BezierWaypoint.h`). It exports one
   class (`sBezier`, 9 exports) and imports only Kernel (25 of 27 imports verified through
   sh3.exe) and property. It has no phantom imports, no oldnames alias, no STL and no TRuntime.
   The Rich header (3 C++ objects = TU + CRT + placeholder) has the same shape as MissionEngine.
   **Done 2026-10-28** (48 functions of its own, 46 match; relink 866 bytes off, same layout):
   see `bezierwaypoint.md`.
2. **movietex.act.** A Ghidra export and the original-named header `movietex.h` already exist,
   and sh3.exe's use of it is verified by check_imports. It is a single TU (`.\movietex.cpp`)
   with no phantom imports. What it adds is two external import libraries: binkw32 with comp.id
   25/9466, and AVIFIL32 from the PSDK, which accounts for the 93/2179 x4. It also needs one
   oldnames alias and `sController::operator=` in Kernel.h.
3. **anim.act.** It has 2 TUs (`Anim.cpp` and `ExtAnim.cpp`, plus `anim.h` and `ExtAnim.h`),
   no exports, no phantom imports and no oldnames alias. Its Kernel imports are almost all
   verified.
   **Done 2026-10-28** (66/68 functions match, every IAT identical; relink 3220 bytes off, same
   size, 2026-11-04; `/O2 /Ob2`; ICF: 5/11 groups wrong): see `anim.md`.
4. **CameraManager.act.** It introduces **TRuntime.h** (`utils\TRuntime.H`) on a small binary
   (2 TUs, 25 exports, no phantom imports). It needs `sRefTarget/sController::operator=` and the
   `sAutoPointer` vftable import in Kernel.h. Once TRuntime.h is right, every later TRuntime
   plugin becomes easier.
   **Done 2026-10-28** (source in `src\camera`; CameraManager.cpp 30/30, GameCameras.cpp 25/32
   match; relink 6,302 bytes off, same size): see `cameramanager.md`. TRuntime.h written.
   **ICF 2026-11-03:** 0/5 groups wrong (2 undecided) with one FITTED dead node; relink 4,923 bytes off. **2026-11-04:** 4,513 (runtime-class name at the definition, cameramanager.md).
5. **EventCamera.act.** Two TUs (EventCamera.cpp, EvLaunch.cpp) using TRuntime.h and FileManager,
   with no phantom imports.
   **Second pass 2026-10-28** (82/88 match; same size, section table, .CRT$XCU and .data layout;
   relink 12,559 bytes off, mostly two ICF survivor positions): see `eventcamera.md`.
   **2026-11-03 (item 20):** GetEventSetup matches (a duplicated, merged tail adds one reference
   to `identity`): 83/88, relink 12,289 bytes off.
   **ICF 2026-11-03:** still 4/12 groups wrong, 2 undecided; the `??1TRuntime<EvLaunch*>` drop has no
   source form and breaks a visible `??_G` survivor; TRuntime.h unchanged (see `eventcamera.md`).
   **2026-11-04:** relink 11,495 (Random helpers `static inline` at the top, .rdata order; eventcamera.md).
6. **Particles.act.** 2 TUs and no phantom imports. It exercises the unverified Kernel geometry
   and math imports (sPointSpriteGeometry, MatrixProduct, QuatToMatrix, ...).
   **First pass 2026-10-28** (every function reconstructed; sh3match 12/19 + 15/23, the two
   property-tree constructors generated by `pt_props.py`/`pt_gen.py` and exact; relink 41,252 bytes
   off, same size, Rich/sections/imports/.data structurally equal; the big x87 render functions
   and the end-phase order are open): see `particles.md`.
   **cbr pass 2026-11-10:** FastParticleGenerator::Message reads the offset vector of 0x4a342cbd from
   `p2` (was `p1`, a logic error); residue 42,059 unchanged; the x87 "third operand" pattern of
   InitParticle and the 2 ICF groups stay open (`particles.md`, "cbr pass").
   **rb pass 2026-11-10:** codegen-recipes item 32 in UpdateBitmapParticle and UpdateObjectParticle (`double r`,
   `double sn`; both still DIFF, instruction diffs 411 -> 399 and 335 -> 331); residue 42,056 -> 41,902
   (`particles.md`, "rb pass").
   **cps pass 2026-11-10:** PG BeforeRender's first VecScaleAdd has the original block (a `double` scale parameter with
   narrowed products, FITTED); residue 41,902 -> 42,028 (positional); UpdateBitmapParticle and FPG Update examined
   (`particles.md`, "cps pass").
7. **SH3Sound.act.** 8 TUs and no phantom imports. The Steam copy is clean (GWX has the Stiebler
   hook).
   **First pass 2026-10-28** (13 TUs, not 8: five have no `__FILE__`; every function
   reconstructed, sh3match 110/163; relink 50,138 bytes off, same size, Rich/sections/imports with
   hints/exports identical; `/O2 /Ob2`): see `sh3sound.md`.
   **Second pass 2026-10-28**: sh3match 140/167, relink 48,717 bytes off; SdAirplane/SdAlgo/SdAmbient
   now end at the original addresses; open: in-object emission order (template members first),
   ICF survivors, IAT order, SonarCtl/SdSubCtl/SHSound Action sizes.
   **ICF 2026-11-03:** 3/21 groups wrong (6 before; 4 undecided) with one FITTED dead node in
   SHSound.cpp; relink 49,729 bytes off (+18).
   **sss pass 2026-11-09:** relink 49,418 -> 47,253 bytes off, sh3match 166 -> 170 (Speak, SonarCtl::BeforeRender, SetWorld, RenderStats).
   Logic fixes: Speak toggles the voice only when one was created; SdSubCtl::Init creates the interior sounds
   with `("", 4, true, true)`; SdSubCtl::Action passes `k * volume` to the engine sound and scales the wake by
   the volume; SdMusic::Action's switch limit and its unconditional `<= 0` re-test; SonarCtl::BeforeRender
   uses `ang[1]`; RenderStats prints the stats in the original order. SdSubCtl Init/Action and SdMusic/SdAmbient Action now have the original sizes; SonarCtl's
   circle table and flag are local statics (.bss). ICF is still 3/21 groups wrong, and it is now the main
   positional error (SdAmbient.obj +0x60). See `sh3sound.md`, "sss pass".
   **ss4 pass 2026-11-10:** relink 47,253 -> 45,866 bytes off, sh3match 170 -> 172 (SdDetect::Action: `target`
   test, a ping local, NaN-exact compares; SHSound::Message: case order and the clears inside the `if`). The static
   FindSoundSource is now defined after its users in SdAmbient.cpp/SdSubCtl.cpp, as the original's function order
   shows. The FITTED ICF node moved: two 6-byte dead nodes first in SdAirplane.obj and SdProxyStop.obj replace
   IcfFitSHSound. ICF 3 -> 1 wrong group (the `??_G TRuntime` Controller group). SonarCtl::Action gets NaN-exact
   compares and the unfolded `/ -near` (still DIFF). See `sh3sound.md`, "ss4 pass".
   **Third pass 2026-10-29**: a fitted StdAfx.h (SdAmbient/SdProxyStop/SdSubCtl, 47,253) was
   reverted because its gain did not reproduce the original's structure; relink 49,711, sh3match 141/167;
   a PCH does not reproduce the template-first order (still open), CreateSoundSource in SdSubCtl.cpp
   tried and rejected.
8. **StateMachineCtl.act, EffectManagers.act, LipsSync.act.** These are medium-sized and use
   STL (MSVCP71), so they have about 80 phantom imports each.
   **LipsSync 2026-10-28: survey only, not reconstructed.** The Ghidra export is in
   `re/analysis/LipsSync/` and `ss_funcs.py lipssync` / `ss_dis.py lipssync` work on it. Contents:
   EyeBall, FacialExpression and LipsSync (+ "LipsSyncMng") controllers with property trees,
   `std::list`/`std::map`/`std::string` and C++ EH (`_CxxThrowException`, `length_error`). Code
   observations for the flags: `push ebp; mov ebp, esp` frames with `leave`; strlen/strcmp/memcpy
   called through their import thunks (so no /Oi); `pop ecx; pop ecx` stack cleanup (/Os style);
   no int3 padding (no /Gy). These point to `/Og /Os` (or `/Os`) without /Oy, /Oi and /Gy, plus
   /EHsc. This is still unverified. Reuse the phantom model from
   Utils/sh3.exe. For LipsSync, establish the non-/Gy flags first.
   **LipsSync first pass 2026-10-28** (4 TUs + PCH, `/O1`: its COMDATs are 1-byte aligned, hence
   no padding; sh3match 128/132; relink 13,264 bytes off (13,963 before the fitted StdAfx.h that
   puts the head-node `_Buynode()`s one sweep late), same size, section table, import
   directory with IAT positions and hints, `.CRT$XCU` and the whole Rich header including the 81
   phantom imports; three functions differ in register allocation and size, which shifts
   everything after them): see `lipssync.md`. **2026-11-03 (item 20):** FindMorphCtl matches
   (a named `len`), sh3match 129/132, relink 10,665 bytes off; the two Action functions stay open
   (not a reference-count case, `lipssync.md` "Register allocation").
   **StateMachineCtl second pass 2026-10-28** (7 TUs + PCH; sh3match 151/159; relink 23,632 bytes
   off (first pass 24,649), same size, section table, import directory with IAT positions and
   hints, `.CRT$XCU`, whole Rich header (Import0 225: two Kernel phantoms from Placeholder1.cpp);
   emission order and map ICF survivors open): see `statemachinectl.md`.
   **ICF 2026-11-03:** 4/19 groups wrong, 4 undecided, 1 ORDER (no acceptable fit; the ORDER line is a
   wrong `~length_error`/`~out_of_range` survivor; see `statemachinectl.md`).
   **ICF 2026-11-03 (icf4):** FITTED `<fvec.h>` in the PCH (both map head nodes late, as in the
   original): relink 22,986 bytes off, 4/19 wrong, 4 undecided, 0 ORDER (the `~out_of_range` survivor is
   right); Utils.h in the PCH would leave 1 wrong but moves the visible `IInit::vf01` (rejected).
   **2026-11-04:** StateMachineClass name at the definition (source fact, codegen-recipes item 28): relink
   23,644, 6/19 wrong; ICF refit open (statemachinectl.md).
   **EffectManagers second pass 2026-10-28** (6 TUs + PCH; sh3match 88/105; relink 19,068 bytes
   off (first pass 27,644), same size, section table, `.text`/`.rdata` sizes, exports, import
   directory with IAT positions and hints, whole Rich header (Import0 200: an MSVCR71 phantom);
   the map<string, float> copies come from CTimers::Start/IsElapsed as in-class inline virtuals;
   the actions are a separate object (InteriorActions.cpp); three .CRT$XCU slots, PE header offset,
   emission order and ICF survivors open; `TRUNTIME_PLAIN_NEW` in Utils/TRuntime.h): see
   `effectmanagers.md`.
   **2026-11-04:** relink 14,772 (CInteriorTimers with its implicit destructor: vftable emission; 16,033 before).
   **EffectManagers third pass 2026-10-29** (7 TUs + PCH: LightEffect.cpp is its own object,
   Placeholder1.cpp dropped; sh3match 88/105; relink 16,436 bytes off, all in `.text` but one header
   byte: `.CRT$XCU`, `.data`/`.bss` and the PE header offset now match; HullIntegrity still held back,
   object lengths only add up by compensation): see `effectmanagers.md`.
   **ICF 2026-11-03:** 5/19 groups wrong, 3 undecided (no acceptable fit; see `effectmanagers.md`).
9. **CameraBehavior.act.** 19 TUs and heavy TRuntime/TConfiguratorCtl use. It needs the
   `sInput` vftable import. Use the Steam reference; the GWX copy is H.sie's.
   **First pass 2026-10-28 (documented partial):**
   * Ghidra export done. The 18 TUs are mapped (`cb_tus.py`).
   * `AxisRender.cpp` is reconstructed (sh3match 11/12).
   * The blob relink harness (`layouts/camerabehavior.py`, `tools/cb_actblob.py`) is
     **byte-identical as a hybrid** (original bytes plus spliced matches, not built from source). It models the phantom imports (1 CameraManager.act + 5 Kernel), the
     pull order, `__fltused` and the `.reloc` size.
   * The `sInput` vftable import is located: ReportCamera's dynamic initializer. Kernel.h is not
     changed yet.
   * See `camerabehavior.md`.
   **cbr pass 2026-11-10:** sh3match 334 (hybrid 334 spliced, byte-identical); from-source residue
   65,070 -> 63,123 (min-twice macros, function-scope arrays, branch order, `CAxisRotation::IsKindOf`
   out of line); `camerabehavior.md`, "cbr pass".
   **Third pass 2026-10-28:** 7 of 18 TUs (+ CameraPositioner 15/15, CommandForward 11/11,
   EditObjPos 23/26); sh3match 117/139; 116 MATCH functions spliced into the still byte-identical hybrid
   relink. Next: ElasticPendulum.
10. **EnvSim.act, SH3Collisions.act, SH3Controllers.act.** 24-47 TUs, 60-80 phantom imports, and
    MessageNet/StateMachine clients. Use the Steam references.
    **SH3Controllers first pass 2026-10-28 (documented partial, no source):**
    * Ghidra export done. 34 `__FILE__` TUs are mapped.
    * Blob relink harness: 813 bytes off, all IAT order. Same size, sections, import names and
      hints, and exports.
    * The 65 phantom imports are modelled as MSVCP71 (the hint/name table keeps `MSVCP71.dll`).
      Their real split is open.
    * See `sh3controllers.md`.
    **SH3Controllers third pass 2026-11-03:** 9 TUs (CityLights, ClipPlane and SelfColor added),
    101 MATCH functions spliced, residue still 813. Flags still /O2 /Ob1 vs plain /O2 open.
    **SH3Controllers fourth pass 2026-11-03:** 16 TUs (Caustics, ConfigureBumpMap, EffectChoices,
    Label, Lod, LookAt added; BumpMap.h declarations only), 161 MATCH functions spliced, residue
    still 813. /O2 /Ob1 and /O2 (= /Ob2) still give identical code in every TU. The from-source
    link waits for the remaining ~31 TUs (`sh3controllers.md`, "Fourth pass").
    **SH3Controllers fifth pass 2026-11-03:** 41 TUs (25 added: AimCannon, BirdCtrl, Blend, BumpMap,
    Dial, EnvData, EnvMap, Flag, FloatingObject, Focusable3DObj, GenControl, MeshAnimation, MoveCannon,
    RadarView and SensorData as placeholders, RayTracedHalo, SearchLightEffect, ShellManager,
    ShiftTexture, SM_WatchMan, SpecularMask, UnderWaterObj, UnitMark, WatchMan, WaterInteraction,
    WaterReflection); 436 MATCH, 436 spliced, hybrid residue 813; first from-source link (residue
    139,817).
    **SH3Controllers scs pass 2026-11-04:** RadarView, SensorData and ShellCounter written; BirdCtrl,
    SearchLightEffect, MoveCannon, MeshAnimation, GenControl, UnitMark, WatchMan and WaterReflection
    bodies; 469 MATCH, 469 spliced, hybrid residue 813; from-source 135,168 bytes, residue 138,820.
    **SH3Controllers scs2 pass 2026-11-09:** every STUB written (BumpMap Action/BeforeRender, Flag and
    SynchroMesh Actions, Focusable3DObj::HitTest, UnitMark::BeforeRender, RayTracedHalo::BeforeRender,
    WaterInteraction::Action); local sGeometry/sMaterial vtable copies (FITTED `LocalGeometry`/
    `LocalMaterial`); 492 MATCH, 492 spliced, hybrid residue 813; from-source 143,360 bytes, `.text`
    0x1391b of 0x13b0b, no import missing, residue 124,597 (sh3controllers.md, "scs2 pass").
    **SH3Controllers scs3 pass 2026-11-10:** BirdCtrl rewritten with inline pointer-parameter vector helpers
    (both constructors, Scatter, SyncPositions, GetCenter, FindBirdUnit, BirdAhead match; UpdateFlock 2424 of 2455,
    Action 2237 of 2236), Focusable3DObj CreateInstance/RayPlane, Flag's `dt` clamp; 501 MATCH, 501 spliced, hybrid
    residue 813; from-source `.text` 0x13b1b of 0x13b0b, residue 116,625 (the file stays 4,096 bytes short by
    `.reloc`: no discarded-COMDAT relocations) (sh3controllers.md, "scs3 pass").
    **SH3Controllers rb pass 2026-11-10:** the from-source link has a FITTED `.reloc` ballast (402 DIR32
    relocations in one unreferenced COMDAT of SC_Phantoms.obj, a stand-in for the dead code's relocations): `.reloc`
    0x3184 and the file size (147,456) equal the original's, residue 116,625 -> 112,524 (sh3controllers.md, "rb pass").
    **EnvSim first pass 2026-10-28.** The all-blob relink (`tools/es_actblob.py`) is 563 bytes
    off. Size, PE header, section table, Rich record set, imports with hints and `.reloc` are
    identical; the residue is IAT order. FogDistance.cpp matches 10/10 (`envsim.md`).
    **SH3Collisions first pass 2026-10-28.** The relink is 674 bytes off. The whole PE header
    including Rich, the exports, imports and `.reloc` are identical. RestrictMovement.cpp is
    8/10 (`sh3collisions.md`).
    **EnvSim and SH3Collisions second pass 2026-10-28.** Reconstructed TUs are now spliced into
    the blob relinks (`tools/es_splice.py`: each MATCH function's compiled section and relocations
    replace its original bytes). EnvSim: 6 TUs (DisableTransparentSorting, FogDistance,
    GlobalWind, Moon, RangeFog, Sun), sh3match 50/54, 50 functions spliced, residue 563.
    SH3Collisions: ObjectRemains (9/11) and RestrictMovement (8/10), 17 spliced, residue 674.
11. **Sound.act.** Its game TUs are about 7 files, but it contains VC6-built Vorbis/EAX
    libraries. Those need the original binary libraries (or treating them as blobs), not
    reconstruction.
    **First pass 2026-10-28 (documented partial, no source):**
    * Ghidra export done.
    * Three-blob relink harness: the game objects, the Vorbis/EAX code as a library member after
      the first thunk run, and libogg `bitwise.c` after the CRT. 3,734 bytes off, same size,
      sections, imports with hints, and exports.
    * The game's own DllMain and no SafeSEH (VC6 objects) are modelled.
    * Open: the CRT member order (memmove) and the phantom split.
    * See `sound.md`.
    **2026-11-03:** SoundDataLib::Serialize written (a DIFF); still 68 spliced, residue 3,734.
    **2026-11-03, fourth pass:** every game TU exists (Mp3Stream, Playlist, SdPlaylist, SMicrophone,
    Sound, SoundFile, SysMain; SoundSourceCtl::Action as a STUB): 136 MATCH, 136 spliced, hybrid
    residue still 3,734; first from-source link (`layouts/sound_src.py`), residue 179,852.
    **2026-11-04, scs pass:** CSSource (ctor, Rewind, CreateBuffer, ...), the wave/Ogg/MP3 readers,
    MemoryFileCache::Load and SoundSourceCtl::Action: 152 MATCH, 152 spliced, hybrid residue 3,734;
    the from-source link has the original size (217,088 bytes), residue 148,997.
    **2026-11-09, scs2 pass:** CSSource SetVolume/SetPitch/GetPlaySize, CSListener::SetEnvironment (the
    `return 0` the STUB lacked), SMicrophone order (constructor first, in-class GetRuntimeClass) and
    TransformPoint; 170 MATCH, 170 spliced, hybrid residue 3,733; from-source `.text` 0x1cfcb of 0x1cffb,
    residue 146,577 (positional: an intermediate state measured 67,109; sound.md "scs2 pass").
    **2026-11-10, scs3 pass:** Mp3Stream (NextFrame, the constructor) and SdPlaylist (Select, RandInt, Message,
    Enable, Action) at their original sizes, Playlist Message (case constant 0x66FC3929, an inverted compare),
    WaitLoaded, Update and Setup (were STUBs), PrepareSound's second argument, SMicrophone MulTransform (item 20);
    182 MATCH, 182 spliced, hybrid residue 3,733; from-source `.text` 0x1cfeb of 0x1cffb, residue 146,662
    (positional; sound.md "scs3 pass").
    **2026-11-10, rb pass:** CSSource::SetRange MATCH (the compares are the original's early return, which lets
    NaN ranges through), Playlist LoadDirectory at its original size (799, was 820: `first` and `last` declared
    together at the top); 183 MATCH, 183 spliced, hybrid residue 3,733; from-source `.text` 0x1cfcb, residue 147,879
    (positional +1,217: Playlist is 16 bytes long instead of 32, so the later objects lose the error cancellation;
    sound.md "rb pass").
12. **SH3Sim.act.** 38 /GL objects: LTCG means code generation, inlining and calling
    conventions are decided across TUs at link time. Function-level matching against single
    .obj files does not work. The pipeline would have to compile `/GL` and match after
    `link /LTCG`.
    **First pass 2026-10-28.** This is an all-blob relink reproducing the LTCG link order: the
    data blob is a library searched after msvcrt, and the late CRT members are pulled through
    weak aliases. It is 2,433 bytes off. Size, section table, Rich record set, imports with
    hints and `.reloc` are identical.
    **Second pass 2026-11-03.** TU map from the `.CRT$XCU` initializers (`sh3sim.md`); the
    LTCG pipeline is `ltcgmatch.py` with the `sh3sim` image key; SimMessages.cpp (the 21
    network messages and their creators) gives 89 MATCH functions, spliced into the hybrid by
    `tools/sim2_splice.py` (residue unchanged, 2,433). Test: `tests/test_relink_sh3sim_ltcg.py`.
    **Third pass 2026-11-03.** The first object, Sim.cpp with `Sim/Sim.h` (the base
    controllers, `_SimMan`, Sim.cfg, the hierarchy helpers: 50 of 64), and CostalDefense.cpp
    (7 of 11, on the FITTED unit base header `Sim/SimUnit.h`); 143 functions spliced, residue
    still 2,433. No from-source link yet (35 of 38 TUs missing).
    **Fourth pass 2026-11-03.** TU 38, the unit base classes (`SimUnit.cpp`, the rigid-body
    base `CSimUnitBase`, `CSimUnit` with its bounding box, the delayed-impulse controller
    `CSimImpulse`): 20 of 31. The unit constructors and Clone now match with their LTCG
    conventions (CostalDefense 11 of 11). 167 functions spliced, residue still 2,433. TU 30
    (the network controllers) and the other TUs are still missing (34 of 38).
    **Fifth pass 2026-11-03.** TU 30, the network controllers (`SimNet.cpp`): CSimNetCtl's
    ctor, Send, Message, HandleMessage, the destroy message pair, GetInterface and the
    ISaveLoad members, and CSimManNet's (13 of 15; the per-unit net classes
    0x10027170-0x1002cd8f are not written). With it, Sim.cpp's Destroy and `_SimMan::CreateNet`
    match (52 of 65). 182 functions spliced, residue still 2,433.
    **Sixth and seventh passes 2026-11-03.** CSimNetCtl's adjustor thunks (Sim 55 of 68); then
    the unit chain, in map order: Airplane.cpp (TU 2, 39 of 51: the units' net classes
    `CSimUnitNet`/`CSimHydroNet`/`CSimAirplaneNet` of the new FITTED `Sim/SimUnitNet.h`, the
    unit IsKindOf chains, unit_Airplane and its property tree, CSimNetVal), Hydro.cpp (TU 4,
    obj_Hydro, 7 of 16) and Ship.cpp (TU 5, unit_Ship, 6 of 19) on the FITTED `Sim/Hydro.h`;
    SimMessages 89 and SimNet 15 (the units' Refresh). 242 functions spliced, residue still
    2,433. 30 of 38 TUs are still missing (sh3sim.md, "Seventh pass").
    **Eighth to eleventh passes 2026-11-03.** Every /GL object now has a source file (36 TU
    files; Snorkel, ConningTower and Pendulum share Extensible.cpp; the code-only region before
    SimMessages is SimNetEx.cpp). 556 functions spliced, residue 2,433. The from-source /LTCG
    link plan is in sh3sim.md, "From-source link plan".
    **Thirteenth pass 2026-11-03: two links.** The *hybrid* (`layouts/sh3sim.py`, the original's
    bytes with 571 MATCH functions spliced in) stays the residue reference: 2,433 bytes. The
    *from-source* link (`layouts/sh3sim_src.py`, `tests/test_relink_sh3sim_src.py`) generates
    every game byte: the 36 TU files compiled /GL and linked /LTCG with the hybrid's libraries,
    CRT and FITTED phantom imports, plus FITTED `ret` placeholders for the 53 names no TU defines
    yet, int3 fillers that keep each TU at its original start, data-group fillers and an /ORDER
    file of every annotated function. Its residue (~220,000 bytes) is positional and is mostly the
    code not reconstructed yet; file size, section table, Rich records (38 /GL objects: 36 compiled
    + 2 empty), imports with hints and IAT positions, the 57 initializer slots and all TU starts
    already match (sh3sim.md, "From-source link").
    **Fourteenth pass 2026-11-04.** Real bodies for amun_Torpedo::Update (0xdbc bytes, right size),
    its copy ctor, Explode and the detonation helper, and for most of TU 30's per-unit and weapon net
    members (unit/hydro/ship/airplane/sub/turret/searchlight/cannon/DCRack/bolds nets, the AI unit
    net's SerializeState). Hybrid: 591 MATCH functions spliced (571), residue 2,433 (unchanged).
    From source: 17 placeholders left (53), residue 218,741 (220,039).
    **Fifteenth pass 2026-11-04.** The four large Serialize functions (airplane, sub, cannon and
    sub-torpedo nets, about 11 KB, right size), the KGun, Hedgehog and SubTorpedo nets, the cannon
    net's OnNetMessage with the shot helper `wpn_Cannon::Shoot` 0x1000dd10, the AI fight net's
    SerializeState and the AI ship net's two members, `g_fSimNullRef`. Hybrid: 595 MATCH functions
    spliced (591), residue 2,433 (unchanged). From source: no placeholder left (17), residue 217,267
    (218,741).
    **Eighteenth pass 2026-11-10.** Size gaps and small structural fixes (sh3sim.md, "Eighteenth
    pass"): `CAIShipGroup::Update`, `CAIPoint::CopyFrom` (returns `*this`), `cmdr_AIFight::Message`,
    `SimLinkDrop` (returns bool), `CSimCountLink::Set`, wpn_Hedgehog's ??_G and copy ctor, and the
    Bolds/Hedgehog/KGun nets' SendNetMessage (the `Post` null test: the ID stored through a `SIDNet &`)
    now match; Hedgehog's class-ctor STUB binds 0x1000f530 again. Hybrid: 655 MATCH functions spliced
    (645), residue 2,433 (unchanged). From source: residue 206,336 (208,515).
    **Nineteenth pass 2026-11-10.** STUB bodies (sh3sim.md, "Nineteenth pass"): the nine STUB class
    ctors' property lists (recovered by `tools/sim19_props.py`; unit_ShipClass also trims obj_Hydro's
    drag groups), wpn_Cannon's slots 28-35/37 (vf29-32, vf35, vf37 and Message **MATCH**), Init, Update,
    the elevation solvers vf33/vf34 and `SimAngDist2`, obj_Turret's vf26/vf27/Update, unit_Ship's
    GetLight/GetWetArea/Message. The from-source layout no longer carries the hybrid's 2,361-slot
    `.reloc` ballast in es_order.obj (sim13_fill's own ballast restores the size). Hybrid: 663 MATCH
    functions spliced (655), residue 2,433 (unchanged). From source: residue 199,593 (206,336).
13. **Multiplayer.act.** 145 C++ objects (about 2,300 functions), ws2_32/wininet, and 93
    phantom imports. It is the largest by far.
    **First pass 2026-10-28.** The all-blob relink (`layouts/multiplayer.py`) is 1,165 bytes off:
    size, the whole PE header with the Rich header, sections, imports with hints and ordinals,
    CRT addresses and `.reloc` are identical; the residue is IAT order. The game was linked from
    libraries (thunk clusters inside the game code; a game library loaded after the CRT, modelled
    by a library blob object and weak aliases for its pass-2 imports). NetworkMonitor.cpp is 7/10
    and spliced (`multiplayer.md`).
    **Second pass 2026-11-03.** TU map (`multiplayer.md`): ~15 controller TUs at 0x10001000-0x10010060
    (no /GS) and the ubi.com game-service library code after the Kernel thunks (/GS: all 109 cookie
    sites are there). NetworkMonitor.cpp 12/12, NetworkTester.cpp 29/33; 41 functions spliced,
    residue 1,165.
    **Third pass 2026-11-03.** Master.cpp 50/50, Lobby.cpp (CLobby) 18/19, SessionInfo.cpp 7/10,
    LobbyRemote.cpp 5/5; the game-service library (/GS; eighth pass: not the six `.\Source` objects) is a nested project `Multiplayer/GameService/`
    (`__FILE__` = `.\Source\X.cpp`) with GameClient, GameLobbyLan, GameLobbyRemote, ClientPlayerList,
    ServerPlayer (one function each, MATCH) and GameServer (STUB). 126 functions spliced, residue 1,165.
    **Fourth pass 2026-11-03.** No /EHsc anywhere: the EH frames of the controllers are the STL's
    try/catch(...) blocks, which cl 13.10 compiles without /EHsc (no `Unwind@` funclet exists; the
    CClient constructor has none). New TUs Client.cpp 92/94, Replay.cpp 34/36, Pages.cpp 14/15,
    PageNetSession.cpp 11/11, LobbyLan.cpp 11/11; LobbyRemote.cpp 15/15. Spliced EH-framed functions
    add DIR32 relocations of discarded COMDATs: `reloc_ballast` 3173 -> 3143. 298 functions
    spliced, residue 1,165.
    **Sixth pass 2026-11-03.** Both lobbies' own code (LobbyRemote.cpp 53/55, LobbyLan.cpp 24/25,
    shared Lobbies.h), the three local page classes (PageModes.cpp 19/24), the session page's
    destructor, Poll and clean-up members (PageNetSession.cpp 22/23), the stream helpers ReadInt and
    WriteInt, the download factory moved to FileTransfer.cpp. 440 functions spliced, residue 1,165,
    `reloc_ballast` 3137 unchanged (`.reloc` 21,382).
    **Twelfth pass 2026-11-04.** The `.\Source` range 0x10041d70-0x10044b05 is written (eight new
    objects: the lobby base, the session record and list, the connecting and the client link
    services, the lobby message and its handler, a 0x1d8-byte record), GameLobbyLan.cpp 19/19 and the
    global timer of XCU 16 (GSResult.cpp). 852 functions spliced, residue 1,165, `reloc_ballast` 3137
    unchanged (`.reloc` 21,382: none of the new functions has an EH frame).
    **Thirteenth pass 2026-11-04.** The `.\Source` client and ubi.com lobby: GameClient.cpp 66/76 (the
    whole CGameClient, 0x10035660-0x100381c3, behind an interface base IGSClient), GameLobbyRemote.cpp
    29/29 (CGSLobby + link callback), the lobby message's parameter packers (GSLinkMsg.cpp 15/19, WriteMsg
    and ReadMsg STUB) and the handler's GetSessionNew and `??_G` (GSLobbyMsgs.cpp 17/17). GSLink.h now uses
    GSLinkMsg.h's message class. 949 functions spliced, residue 1,165, `reloc_ballast` 3137 unchanged
    (`.reloc` 21,382: no new EH frame).
    **Fourteenth pass 2026-11-04.** The from-source link `layouts/multiplayer_src.py`
    (`tests/test_relink_multiplayer_src.py`): 44 TUs compiled with their projects' flags (the controllers
    /O2 /Ob1 with the StdAfx.h PCH, the `.\Source` objects /O2), the SDK 0x10010060-0x10035660 (with both thunk
    clusters) as a FITTED blob object between them and its late object as a library member after msvcrt.lib,
    es_actblob's order object (import load order, phantom stubs, ballast), FITTED placeholders and weak-alias
    bindings for the names the views and the unwritten code leave undefined. 360,448 bytes, residue 374,780;
    section names, every Rich record but Import0 and the import DLL order hold. Master.cpp defines the four
    page objects (58/58), GSLinkPack.cpp (ReadMsg), FindPlayer/Find, the `??_E` 0x10046170 (GSService.cpp
    17/17). 961 functions spliced, hybrid residue 1,165, `reloc_ballast` 3137 unchanged.
    **Fifteenth pass 2026-11-04.** GSSocket.cpp/GSAddress.cpp (the winsock socket and address classes; the eight
    views of them in other TUs replaced by GSSocket.h), GSRegistry.cpp (the LAN session registry `g_GSRegistry`, XCU 15,
    with the id map and the player table), CGameServer's full member layout with its constructor/destructor (STUB).
    1021 functions spliced, hybrid residue 1,165; from-source 364,544 bytes, residue 375,608, 30 placeholders, 44
    aliases, 14 XCU slots, ballast 2801 (multiplayer.md "Fifteenth pass").
    **Sixteenth pass 2026-11-04.** The runtime classes call `sAutoList::IsKindOf` (no extra import left); CGameServer's
    Process (slot 16) and 15 more members bring the server side (AcceptPeer, ServerPlayer.cpp, GSSelect.cpp) back into the
    from-source link; 12 view aliases unified.  1037 functions spliced, hybrid residue 1,165; from-source 372,736 bytes,
    residue 373,123, 30 placeholders, 32 aliases, Import0 380, ballast 2744 (multiplayer.md "Sixteenth pass").
    **Seventeenth pass 2026-11-04.** gap2_unannot: one exact match (FileTransfer.cpp `_$E2` 0x1004dd70, the
    s_creator atexit thunk). GameServer.cpp +27: the message dispatch 0x1003d950, the TCP reader, 18 handlers and
    actions, Disconnect, the list's Add; STUB ReadUdpMessages, OnSessionInfo.  1065 functions spliced, hybrid residue
    1,165; from-source 385,024 bytes, residue 371,436, 29 placeholders, 33 aliases, ballast 2635 (multiplayer.md
    "Seventeenth pass").
    **Nineteenth pass 2026-11-09.** Import0 380 -> 295 (original 296): the `<string>` COMDATs of StdAfx.obj/Client.obj
    (attested: the imported `operator<`) stand for fitted phantoms of any DLL (mp19_iatfit.py: the IAT order allows it);
    SimpleCrypt.h unifies the cipher views; 20 view aliases (33 -> 13, 9 genuine ICF left) and 15 placeholders (23 -> 8)
    written.  Hybrid 1076 spliced, residue 1,165; from-source residue 354,431, ballast 2738 (multiplayer.md "Nineteenth pass").
    **Twenty-second pass 2026-11-10.** GSAddress.cpp 18/19, KeepAlive, Purge, MakeName (1082 -> 1091); recipes 13 and 32 swept (no global record array or kept x87 scalar in any non-matching function); order 198 -> 191 out of place.  Hybrid 1091 spliced, residue 1,165; from-source residue 343,663, 1 placeholder (multiplayer.md "Twenty-second pass").

## Prerequisites

* **Ghidra exports:** `re/analysis/movietex/`, `BezierWaypoint/`, `anim/`, `Particles/`, `CameraBehavior/`, `SH3Controllers/`, `Sound/` and `Multiplayer/` exist. Create the others with
  `re/ghidra_scripts/ExportProgram.java`, in the same format as `analysis/MissionEngine`, from
  the **Steam** copies:
  `E:\tools\ghidra_12.1.4_PUBLIC\support\analyzeHeadless.bat <proj> <name> -import E:\SH3\vanilla\steam\<X>.act -scriptPath E:\SH3\re\ghidra_scripts -postScript ExportProgram.java E:\SH3\re\analysis\<X>`.
  Do BezierWaypoint, anim and CameraManager first. `srcmap.py <image> <export-dir>` needs these
  exports. `act_survey.py` only lists the `__FILE__` strings, without per-function attribution.
* **Headers:**
  * `Utils/TRuntime.h`: TRuntime and TConfiguratorCtl, from the CameraManager, CameraBehavior
    and EventCamera exports.
  * Per-plugin headers with original paths (`bezierwaypoint\BezierWaypoint.h`, `anim\anim.h`,
    `anim\ExtAnim.h`, `camera\CameraManager.h`, `camera\GameCameras.h`, ...). The lowercase
    absolute `__FILE__` form means these headers were included relative to the includer, as with
    `simdata\SimExternalData.h`.
  * Kernel.h additions: `sController::operator=`, `sRefTarget::operator=`, and inline
    ctors/vftable imports for `sInput` and `sAutoPointer`. These go through
    `_pending_engine_decls.h` per the ownership rules.
* **Tools (planned names):**
  * `re/tools/act_imports.py`: check_imports for .act clients. It verifies the dllimport/thunk
    form of each plugin import, especially property.h, which has no other client.
  * `re/layouts/<plugin>.py`: relink layouts in the MissionEngine/DrawLib form.
  * `sh3match.py` `IMAGES` entries for each plugin.
* **Libraries:** a binkw32 import library (comp.id 25/9466) for movietex, and the PSDK
  `vfw32.lib`/`avifil32.lib` and `wininet.lib`.
