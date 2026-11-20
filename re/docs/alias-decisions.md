# ALIAS unification decisions (sh3exe)

`progress.py sh3exe` lists ALIAS entries: one address known under several decorated names.
This log records which name/type was chosen for each unified address, and why.
Rules applied:

- If one TU **defines** the symbol (owns the .bss/.data slot or the function body), its name and
  type win. Renaming a defined .bss global was avoided because cl orders a TU's .bss by name hash.
- Otherwise the name with the best evidence wins: ini keys, menu strings (en_menu.txt),
  command names (CMD_*), and what the code does.
- Names that differ only in case use the SH3-project spelling (`g_MainCfg`, defined in Main.cpp).
- User TUs keep their partial view structs. They declare the global with the owner's exact
  type (same struct/class keyword) and cast at the use sites, or they rename the view struct to
  the owner's type name when the struct has no other role. Casts between unrelated pointer
  types do not change the generated code. Line counts were preserved in every edited file
  (__LINE__ in `new(__FILE__, __LINE__)`).

Baseline before the edits: 251 ALIAS, 0 CONFLICT. After the edits: 205 ALIAS, 0 CONFLICT. No TU
lost a match. The baseline and recheck covered all 128 sh3exe TUs (sh3match, plus
mission_match for Mission). PageComMain.cpp was excluded because worker S owns it.

## Data globals (all data ALIAS entries are now resolved)

| address | chosen name / type | evidence | files changed |
|---|---|---|---|
| 0x541c5a | `bool g_Music` | ini [SOUND] Music; replaces placeholder `g_541c5a` | SH3/Game.cpp, SH3/Pages/PageAudioSettings.cpp, game/gameinfo.cpp |
| 0x541c5c..68 | `g_FullScreen`, `g_Synchronized`, `g_EventCamera`, `g_TextureResHigh`, `float g_ParticleDensity` | case only; SH3 spelling (ini keys FullScreen, ...) | game/gameinfo.cpp |
| 0x544698 | `CIniFile g_MainCfg` | defined in SH3/Main.cpp | game/gameinfo.cpp, gameinfo_decls.h, scene.cpp |
| 0x544878 | `CTimer g_Timer` (class) | defined in SH3/Timer.cpp; scene's "GetLoad" is CTimer slot 1 GetSeconds | game/scene_decls.h (CPerfCounter -> CTimer view), scene.h, scene.cpp |
| 0x55408c | `CRadioReports* g_pRadioReports` (class) | Defined in PageNetClassament.cpp, previously named `CWeather`/`g_pWeather`. The methods are: 0x491020 = menu text 4030 "Send Status Report" = CMD_Send_patrol_report; 0x492a30 = text 4031 "Send Contact Report"; also radio messages, crew sounds and the weather report. The ctor symbol is now `??0CRadioReports@@QAE@XZ` | SH3/Pages/PageNetClassament.cpp, PagesF_ext.h, PageRadioMessages.cpp, SH3/Game.cpp, Game.h; sh3commands MenuCmd_decls.h, MenuCmd.cpp, MisCmd_decls.h, MisCmd.cpp; Mission MisEvTrigObj.h, MisFight.cpp, MisUnitsConfig.h, MisUnitsConfig.cpp, MisEvTrigObj.cpp, CampaignRadioMessages.cpp (CMsgDisplay/CRadioDisplay views -> CRadioReports) |
| 0x554694 | `sUnitContact* g_pContactList` | defined in MisContacts.cpp | game/gameinfo_decls.h, gameinfo.cpp (cast to SContact view) |
| 0x554698 | `sUnitContact* g_pOwnContact` | defined in MisContacts.cpp | gameinfo (was g_pPlayerContact), SubCmd (g_pPlayerSim, cast to SimUnit), MenuCmd (CSubSim view renamed sUnitContact), PageNetSync_ext.h (CSyncOwnContact view renamed) |
| 0x5546a0 | `CContactsManager* g_pContactsMgr` (struct) | defined in MisContacts.cpp | Mission MisEvTrigObj.h (CContactsMgr), MisSelection.h (CMisContactsMgr), MisUnitsConfig.h (CContactsMgrView); sh3commands MisCmd_decls.h (class -> struct) |
| 0x5546c4 | `CSubTargeting* g_pSubWeapon` (struct) | defined in MisContacts.cpp | Mission MisFight.h/.cpp (SPlayerSub g_pPlayerSub); sh3commands SoundCmd_decls.h/.cpp (SPlayerSub), SubCmd_decls.h/.h/.cpp (PlayerCtl g_pPlayerCtl) |
| 0x5547e8 | `sUnitContact* g_pHighlighted` | defined in MisSelection.cpp | SubCmd_decls.h, SubCmd.cpp (g_pDefaultTarget, cast to SimUnit) |
| 0x5547f0 | `sUnitContact* g_pAimedContact` | defined in MisSelection.cpp | Mission/MisContacts.cpp (g_pTargetLockContact), sh3commands CameraCmd_decls.h (void*) |
| 0x554a88 | `CSimulation* g_pSim` (class) | defined in MisUnitsConfig.cpp; used under that name by 5 TUs | MisEvTrigObj.h, MisEvTrigObj.cpp (`g_pMissionMgr` -> `((CMissionMgr*)g_pSim)`) |
| 0x554a8c | `SGameTime g_MissionStartTime` (struct) | MisContacts/Sensors type | MisFight.h, MisFight.cpp (was char[]) |
| 0x565560 | `CMenuInput g_MenuInput` | defined in menubase/menumanagers.cpp | sh3commands MenuCmd_decls.h, MenuCmd.cpp (CMenuCursor g_menuCursor; Reset(0) -> ShowSystemCursor(false), 0x4ca090) |
| 0x566058 | `CMenuStrings g_MenuStrings`, `virtual char* GetString(int)` | defined in menubase.cpp; GetString is virtual in menuruntime.h (a call on the object is still direct) | sh3commands SubCmd_decls.h, SubCmd.cpp (CStringTable g_StringTable); AI_SM_Actions_decls.h, MisCmd_decls.h (GetString made virtual) |
| 0x566a70 | `CTorpRoomCfg g_TorpRoomCfg[]` (struct, 0xa5c bytes, 12 entries) | Neither name is defined anywhere. This is the name used by the majority (PageShell, PageTorpedo). The table holds per-submarine-type records (mode, version, tubes). | SH3/Pages/PageNetSession.cpp (CCampaignDesc g_campaignDescs) |
| 0x5f5f60 | `char g_PlayerName[]` | case only; ini [PLAYER] Name | gameinfo.cpp, gameinfo.h, gameinfo_decls.h |
| 0x5f5fa4 | `int g_PlayerRank` | case only | gameinfo |
| 0x5f5fac | `float g_PlayerRenown` | [PLAYER] Renown; matches g_PlayerName/g_PlayerRank | gameinfo |
| 0x5f603c | `int g_CampaignMode` | case only | gameinfo |
| 0x5f6040 | `int g_subVersion` | ini [PLAYER] SubmarineVersion; used as g_SubTypeNames[mode][version] | SH3 Game.cpp, PageAcademy, PageCampaign, PageLoadCareer, PageMuseum, PageNetSession, PageShell, PageTorpedo, PagesI_ext.h, PagesK_ext.h, PageTorpedo_ext.h (was g_CampaignFlag) |
| 0x5f6238 | `SCrewRec g_crew[]` (struct) | gameinfo LoadCrewConfig fills it from CREW_MEMBER_%d (Name/NrComp/Grad) | SH3 GameShared.h (CSlotDef -> SCrewRec view), Game.cpp, Pages/CareerUtils.cpp, PageBarracks.cpp, PageBarracks_ext.h |
| 0x5fcdfc/00/04 | `g_nOfficers`, `g_nPettyOfficers`, `g_nSeamen` | gameinfo counts the crew per grade and saves NrOff/NrPettyOff/NrSeamen. CareerUtils' CheckCampaignDate shows menu strings 417-422 "Not enough officers! / petty-officers / sailors". `g_CurYear/Month/Day` were wrong. | SH3/Pages/CareerUtils.cpp |
| 0x5fce08 | `char g_LastMission[]` | ini [PLAYER] LastMission; majority name | gameinfo.cpp (g_missionFile), Pages/NetSettings.cpp, NetSettings_ext.h (g_5fce08) |
| 0x5fd314 | `float g_AcademyResults[5]` | NavalAcademy.log key "Result%d" | gameinfo.cpp, gameinfo.h, gameinfo_decls.h (g_examScore) |
| 0x6307b8 | `SH3Commands::s_pSH3Commands` | defined in sh3commands/SH3Commands.cpp | SH3/_pending_game_decls.h (static member added on an existing line), PagesF_ext.h, PageInterior.cpp, Mission/Logging.cpp, MisFight.cpp (was g_pGameUI) |

## Functions (same function, different names)

| address | chosen name | evidence | files changed |
|---|---|---|---|
| 0x491020 / 0x491a00 / 0x492a30 | `CRadioReports::SendPatrolReport(CGameSim*)`, `HasPendingReport()`, `SendContactReport(CGameSim*)` | menu texts 4030/4031, CMD_Send_patrol_report/contact_report | PagesF_ext.h, PageRadioMessages.cpp, MisCmd_decls.h, MisCmd.cpp (cast `(CGameSim*)g_pGame->m_interface`) |
| 0x402900 | `NormalTimeCompression()` | CMD_Time_compr_normal | SH3/Game.cpp (was ResumeTime) |
| 0x404010 / 0x404080 | `IncreaseTimeCompression()` / `ReduceTimeCompression()` | CMD_Time_compr_increase/reduce | SH3/Game.cpp (were SetTimeCompr16/17) |
| 0x403c30 | `CGame::ManStation(int, int)` | CMD_Man_the_deck_gun etc. | SH3/Game.cpp, Game.h (was Forward100) |
| 0x4028a0 | `sRuntimeInstance* GetGameObject(unsigned)` | defined in Game.cpp | MenuCmd_decls.h, MenuCmd.cpp (was FindMenuObject) |
| 0x404400 | `MenuPage* ShowGamePage(unsigned, bool, float)` | defined in Game.cpp | MenuCmd_decls.h, MenuCmd.cpp (was ShowPage(..., int)) |
| 0x4b27e0 | `int GetPlayerContactPlatform()` | defined in MisContacts.cpp | SH3/Game.cpp, GameShared.h (was GetOption) |
| 0x417ee0 | `float RandomFloat(float, float)` | defined in PageBarracks.cpp | MisContacts.cpp, MisFight.cpp, Sensors.cpp, SubCmd_decls.h, SubCmd.cpp (were RandomRange) |
| 0x4bc400 | `float AddAngles(float, float)` | returns a+b wrapped to [0,360]; the name used by 5 TUs | Mission/MissionGenerator.cpp, .h (definition renamed from NormalizeAngle) |
| 0x4ca090 | `CMenuInput::ShowSystemCursor(bool)` | defined in menumanagers.cpp | MenuCmd_decls.h, MenuCmd.cpp |
| 0x4ca800 | `virtual char* CMenuStrings::GetString(int)` | menuruntime.h | sh3commands decl headers |
| 0x4fa9f0 | `CGameInfo::UpdateReports(int*, CGameSimView*, float)` | game/gameinfo.h (requested by the coordinator) | SH3/Pages/PageFinal.cpp (was CCareerFinalD::ReturnToMenu) |
| 0x50f1c0 / 0x50f2f0 | `SH3Commands::GetCommandID(const char*)` / `SH3Commands::GetCommandName(int)` | defined in SH3Commands.cpp | _pending_game_decls.h, PagesF_ext.h, PageInterior.cpp, PageExterior.cpp (were FindUnitID / free GetCommandName) |
| 0x50fa20 | `bool SendCommand(int, int, int, int)` | defined in SH3Commands.cpp | Mission MisContacts.cpp, MisFight.cpp, MisSelection.h, MisSelection.cpp (were void SendGameCommand) |

## Left alone / open

- **Legitimate folds (leave):** 49 `??_E`/`??_G` pairs of one class; 8 ICF folds where every name
  is defined by some TU; the TMisNetMsg<N> `??_E`/`??_G` cross pairs in MisNet.cpp (ICF folds of
  different template instances); 0x40d5b0 CPageNetObject/CTorpedoNet deleting dtors.
- **0x471420 (fableA6, left open, not renamed):** the only body is `CReplayList::Get(int)` in
  PageLoadInMission.cpp; `CChatLines::Get` (PageNetSession.h) and `TNodeList<T>::GetAt`
  (PageUboat.h, two instances) are declarations without a body that bind to the same address.
  The lists are one shape (count +0, head +4, `sAutoList` nodes) with different element types, so
  one decorated name cannot serve all callers without casts at every call site; PageUboat.h's
  `TNodeList<T>` already carries the same body as the inline `Get` (and `Remove` 0x456fb0 is
  emitted from it), which reads as one list template whose out-of-line instances /OPT:ICF folded.
  The natural unification is therefore `CReplayList` / `CChatLines` as `TNodeList<..>` instances
  with `GetAt` defined in the template (every name then has a body and the fold is the linker's),
  a rename across PageReplay, PageSingleMission, PageLoadInMission, PageLoadCareer, PageNetSession
  and PageUboat; not done in this pass (no probe of the COMDAT emission order yet).
- **Signature conflicts that cannot be unified without changing code:** 0x4028d0
  IsTimeStopped() vs IsGamePaused(int); 0x403f90 StopTime(bool,bool) vs SetGamePaused(bool);
  0x402b00 IsPageActive returns int (Game.cpp) vs bool (PageConsole, MenuCmd); 0x402b50
  SendGameMessage vs PostMenuMessage vs QueueRadioMessage(float, ...). Each one is the same
  function, but the caller-side codegen depends on the declared parameter or return types.
- **Same class known by two names, with methods defined in both TUs:** CMissionMgr
  (MisEvTrigObj.cpp) and CMisUnitsConfig (MisUnitsConfig.cpp) at 0x4b5580..0x4b6000 and 0x4b9d00.
  `g_pSim` (0x554a88, "CSimulation") may be a pointer to this same object. Merging them means
  renaming defined methods and checking the vtables.
- **Views with inline ctors/dtors or virtuals:** CMisLog / CNetLogFile vs CLogbook (0x4b7a50,
  vtable 0x5237a4); CMisDestroyedList vs CDestroyedUnits (0x4c81c0..); CCampaignRadio vs
  CRadioMessageList (0x4c8710; CampaignRadioMessages.cpp sees both headers). Renaming them would
  move vtable or inline-dtor symbols, so they were not renamed.
- **Archive/stream helpers** (ReadInt/WriteInt/SerializeByte/Serialize at 0x409430, 0x429230,
  0x4100a0, 0x485d50, 0x4b36b0, ...): CNetStream (NetSettings.cpp), CTorpStream, CNetSyncStream,
  CContactArchive, CNetArchive, CSensorArchive are all one MsgNet stream class. The real class
  name is not known (IMessageNet.h has no definition). Unified 2026-11-10 as `CNetStream`
  (SH3/Pages/NetStream.h; see "Archive helpers" below).
- **Unit-class filters** 0x4672e0..0x467360: PageMuseum defines IsSubmarineType / IsSurfaceType /
  IsLandType / IsOrdnanceType, and Mission calls them IsSubmarineClass / IsWarshipClass /
  IsAircraftUnitClass / IsLandClass / IsUnpickableClass. The meanings disagree
  (0x467360 = land? ordnance? unpickable?) and need a look at the code.
- **Font family** (0x50de00, 0x50e280, 0x50d9d0, 0x50de60, 0x50ec20): CFontBase/CFont in
  game/font.cpp vs the page views CMenuFont/CSyncFont/CFontF/MenuFont. These are fixable by
  renaming the views, but the parameter types also differ (flags `unsigned` vs `unsigned short`).
- **CTDC / PlayerSelection** (SubCmd.cpp): PlayerSelection maps onto CTDC and CTargetPtr methods
  (0x4b6080..0x4b6fa0). The SubCmd view mixes two classes.
- **CSubTargeting methods** used by the commands views (0x4b4110 GetSelectionB vs GetSub vs
  GetSensorStations; 0x4b49d0 SetMode vs SetDepthOffset(float)): the parameter types differ.
- **CareerUtils `g_CampaignDates` (0x5fd330):** the fields are the crew min/max per category, not
  dates (strings 417-422). Not renamed because it is not an alias.
- **PageBarracks_ext.h `g_CrewData`:** one big struct that macro-maps many globals
  (0x56ef10..0x5fd860). It is not an alias yet, but it hides real names such as g_crew and
  g_CampaignMode.

## Second round (worker AW)

Baseline: 214 ALIAS, 0 CONFLICT. After: 143 (82 legitimate, 61 unresolved, listed below) ALIAS, 0 CONFLICT. No TU lost a match: every touched
TU was rechecked against a snapshot of all 145 progress counts (sh3match; for Mission the better of
mission_match and sh3match, since some Mission baselines come from sh3match). `header_guard.py`:
saved before the first shared-header edit and rerun at the end. It reported no regression from these edits. The only two flags were test_relink_sh3sound OK -> FAIL and the sh3sound layout residue +55 bytes. They come from another worker's concurrent SH3Sound edits (no header that SH3Sound includes was touched here).

Same rules as round 1, plus two lessons:

- **No inline adapter overloads.** `inline unsigned long SecondsBetween(SGameTime* a, SGameTime* b)
  { return SecondsBetween((_SYSTEMTIME*)a, (_SYSTEMTIME*)b); }` looks free, but it changed the codegen
  of MisFight, MisContacts and Sensors (âˆ’3 to âˆ’6 matches). Cast at every call site instead.
- **Do not add members to CGame (SH3/Game.h).** Adding three non-virtual member declarations to
  `class CGame`, at any position, flips the stack slots of PageVideosettings 0x471cd0 (the same
  effect that is known for GameShared.h). Run all SH3 TUs after any edit to Game.h or GameShared.h.

### Unified

| address | chosen name / signature | evidence | files changed |
|---|---|---|---|
| 0x4a50f0 | `CSensorParams* CSensorsObj::GetSensor(int)` | defined in Menu/NavMap.cpp; the holder is tested with IsKindOf(0xe3515253), the sensors node id | Sensors/Sensors.cpp (SDetectHolder/SRadarState/GetRadar views renamed), Sensors.h (Detect's parameter) |
| 0x402b50 | `sRuntimeInstance* SendGameMessage(unsigned, int, unsigned, unsigned, int*)` | defined in SH3/Game.cpp. MisCmd's `QueueRadioMessage(0.5f, ...)` was the object id 0x3f000000 read as a float | sh3commands MenuCmd_decls.h, MenuCmd.cpp (PostMenuMessage), MisCmd_decls.h, MisCmd.cpp |
| 0x403ed0 | `char* GetMenuString(int)` (`GetMenuStringA`: windows.h renames it) | defined in Game.cpp | Mission/Logging.cpp (GetString) |
| 0x4b6080/90/fa0 | `CTargetPtr::Get/Clear/Set(sRuntimeInstance*)` | defined in Mission MisEvTrigObj.cpp | sh3commands SubCmd_decls.h, SubCmd.cpp (PlayerSelection split into the views CTargetPtr + CTDC; `m_selection->m_target.Get()`) |
| 0x4b60a0/61e0/6280/6350 | `CTDC::IsTubeSelected/IsTubeReady/IsTubeOpen/GetTubeCount` | MisEvTrigObj.cpp | SubCmd (IsAvailable/IsSelected/IsReady/GetCount). IsTubeSelected stays an alias (see below) |
| 0x4b6c50, 0x4b6df0 | `CTDC::ApplyObservation(bool,bool)`, `CTDC::IsInFiringEnvelope(bool)` | MisEvTrigObj.cpp | Mission/MisContacts.cpp (UpdateLock, Lock) |
| 0x4b6050 | `sRuntimeInstance* FindTubeSystem(sRuntimeInstance*)` | MisEvTrigObj.cpp | SubCmd (FindCompartment) |
| 0x477c30 | `sObject* FindTaggedObject(sObject*, int)` | defined in SH3/Pages/PageDeckgun.cpp | SubCmd (GetCompartmentID), CameraCmd_decls.h, CameraCmd.cpp (FindUnitSensorByID) |
| 0x4b4110 | `void* CSubTargeting::GetSelectionB()` | MisContacts.cpp | SubCmd.h (GetSub), SoundCmd_decls.h, SoundCmd.cpp (GetSensorStations) |
| 0x4b4530 | `sUnitContact* CSubTargeting::FindContactInView(SCamera*, bool)` | MisContacts.cpp | SH3/Pages/PagesF_ext.h, PageBinocular.cpp, Menu/PeriscopePage.cpp (DrawOverlay(void*, int)) |
| 0x4bbd80/d90/e70/f30 | `CGunTargeting::IsActive/SetActive/SetElevate(float)/ReportTarget` | Mission MisUnitsConfig.cpp (CSubTargeting+0x20 is CGunTargeting) | SoundCmd_decls.h, SoundCmd.cpp (CHydrophone, RotateSonar), SubCmd (TargetHolder::Refresh) |
| 0x4b6310 | `CTorpedo* CTDC::GetTorpedo(int)` (class CTorpedo) | MisEvTrigObj.cpp | SH3/Pages/PagesG_ext.h, PageTDC.cpp (returned sRuntimeInstance*), PagesF_ext.h (struct CTorpedo -> class) |
| 0x4b83b0 | `unsigned long SecondsBetween(SYSTEMTIME*, SYSTEMTIME*)` | Logging.cpp defines it (its return type changed from long to unsigned long, like all five callers; same code) | Logging.cpp, MisContacts.cpp, MisFight.h/.cpp, Sensors.cpp (SGameTime*/void* -> casts) |
| 0x4b7f20 | `float GetUnitHeading(SUnitSim*)` | Logging's GetSubF78 was a placeholder; MisFight uses it as the unit heading | Logging.cpp (definition renamed), MisFight.cpp |
| 0x4b7f40 | `float GetObjectHeading(SObj2c*)` | Logging.cpp (atan2 of the object's z axis) | MisFight.cpp, Sensors.cpp (GetCrewEfficiency) |
| 0x4b7f90 | `float GetSpeedKnots(SUnitSim*)` | Logging.cpp (m/s * 1.94175) | MisFight.cpp, MisContacts.cpp, MisUnitsConfig.cpp (GetSensorRange) |
| 0x4b7fb0 | `float GetValue318(SUnitSim*)` | Logging.cpp | Sensors.cpp (GetCrewFatigue) |
| 0x4b81a0, 0x4b8260 | `bool HasDeckGun(SUnitSim*)`, `bool HasAAGun(SUnitSim*)` | Logging's HasComponentFlag0/1 were placeholders; component kind 0/1 = deck/AA gun | Logging.cpp (definitions renamed), MisFight.cpp |
| 0x4b82a0 | `sRuntimeInstance* FindDamageController(SObjRef*)` | Logging.cpp | MisUnitsConfig.h/.cpp (FindLogTarget) |
| 0x4b8030 | `char* GetGridName(CEarthCoords*, bool)` | Logging.cpp | MisEvTrigObj.h (returned const char*) |
| 0x4b8480 | `SMessageBox* GetGameMessageBox()` | Logging.cpp | SubCmd (GetGameInstance) |
| 0x4b84f0 | `void GetUnitPosition(void*, SUnitPos*, CEarthCoords*)` | Logging.cpp | MisFight.h/.cpp (GetUnitCoords) |
| 0x4efb40 | `void CGameInfo::PostLogMessage(const char*, int, CGameSimView*, int, bool, int*)` | defined in game/gameinfo.cpp; the object at interface+0x83c is the CGameInfo | sh3commands AI_SM_Actions_decls.h/.cpp, MisCmd_decls.h/.cpp (CMessageBox::Show), SubCmd (GameInterface::ShowMessage), Mission/Logging.cpp (CMsgDisplay::Show) |
| 0x4e33f0 | `bool CGameInfo::IsCrewSlotFilled(int)` | gameinfo.cpp | AI_SM_Actions (IsStationManned) |
| 0x4b2a40, 0x4b2ad0, 0x4b29f0 | `sUnitContact* CContactsManager::FindContact(SContactUnit*)`, `void ForgetUnit(SContactUnit*)`, `bool SelectContact(SContactUnit*)` | MisContacts.cpp | MisUnitsConfig.h/.cpp, MisFight.h/.cpp, MisNet.cpp, MisEvTrigObj.h/.cpp (RemoveTarget), MisSelection.h/.cpp (SelectByUnit), Sensors.cpp |
| 0x4b8600 | `SelTarget::SelTarget()` | defined in MisSelection.cpp | MisContacts.h/.cpp (SContactTarget) |
| 0x4b8650 | `void Selection_OnContactRemoved(sUnitContact*)` | MisSelection.cpp | MisContacts.cpp |
| 0x440180 | `void CountCrewGrades(int*, int*, int*)` | defined in SH3/Pages/CareerUtils.cpp (counts officers / petty officers / seamen) | Mission/MisUnitsConfig.cpp (GetCampaignDate(long*...); its m_nCampaignDay/Month/Year fields are really these counts) |
| 0x445a60 | `void AdvanceCareerDays(int)` | CareerUtils.cpp | PageUboat.cpp, PagesI_ext.h, PageTransfer.cpp, game/gameinfo_decls.h, gameinfo.cpp (AdvanceDays) |
| 0x5f5fc8 | `int g_daysAtBase` | ini key NbDaysInBase; neither TU defines it | game/gameinfo.cpp (g_leaveDays) |
| 0x566644 | `bool g_bSceneDirty` | not defined anywhere; game/scene.cpp's .bss neighbourhood (0x566639 g_bHideParticles); scene tests/clears it | SH3/Game.cpp (g_bQuitSim) |
| 0x4b8d60..0x4bbc70 (11) | `CMisUnitsConfig::...` (GetPlayerPlatformValue returns int, cast to char* at the use) | Mission/MisUnitsConfig.cpp defines the class | game/scene_decls.h, scene.h, scene.cpp (CUnitManager view renamed; ctor `CMisUnitsConfig(CSimulation*)`, `this` cast) |
| 0x4c3eb0 | `CCrewAI::CCrewAI(char*)` | Mission/MisFight.cpp | game/scene_decls.h, scene.h, scene.cpp (CSimStepper) |
| 0x4fa9f0, 0x4fb150 | `CGameInfo::UpdateReports(int*, CGameSimView*, float)`, `CheckDepthReports(CGameSimView*, float)` | gameinfo.h now has the right argument lists | scene.cpp (CGameInfoCalls cast dropped; CGameInfoCalls stays declared, unused) |
| 0x4d7670 | `bool CGameSim::IsInRange(sObject*, bool)` | defined in game/scene.cpp | SH3/GameShared.h, Game.cpp, PageBarracks.cpp, PageLayout.cpp (HasOption(int, bool)) |
| 0x4d8a00 | `void CGameSim::LoadMuseumScene()` | scene.cpp | GameShared.h, PageMuseum.cpp (ResetMuseum) |
| 0x4daba0 | `CGameSim::CGameSim(char* (*)(int))` | Game.cpp passes GetMenuString; scene stored it as int | game/scene.h, scene.cpp (definition: parameter type only, `m_948 = (int)arg`) |
| 0x500a50, 0x500ba0 | `bool InitRanks(const char*)`, `void ReleaseRanks()` | game/ConfigureMan.cpp | Game.cpp (LoadCrewBody / ReleaseCrewBody) |
| 0x4e1270 | `void SavePlayerSettings()` | gameinfo.cpp | Game.cpp (ReleaseMissionData) |
| 0x4cebd0 | `bool MenuPage::IsActive()` | menubase/menucontrols.h | sh3commands MenuCmd_decls.h, MenuCmd.h, MenuCmd.cpp (CMenuPage view renamed) |
| 0x4cb730 | `static void MenuItem::SetFocus(MenuItem*, bool)` | menubase.h | menucontrols.h (free SetMenuFocus declaration removed, line kept as a comment), menucontrols.cpp, PageMessage.cpp, PageNetSync.cpp, PageSetPlayerName.cpp |
| 0x4497b0/9850/98c0 | `LayoutLogText(CLogMessage*, MenuItem*, int*, int, char*)`, `CountLogPages(int*, CLogMessage*, MenuItem*)`, `DrawLogText(void*, int, int, MenuItem*, CLogMessage*, char*)` | defined in SH3/Pages/MenuMovie.cpp | PagesF_ext.h, PageCaptainLog.cpp (PageLogText), PageAcademy.cpp |
| 0x449b80 | `CMenuAnimScroll::Restart()` | MenuMovie.cpp | PagesE_ext.h, PageCredits.cpp (CMenuAnimScrollE view renamed) |
| 0x45a7d0 | `CPageUboat::ShowTorpedo(int)` | PageUboat.cpp | PageTorpedo_ext.h, PageTorpedo.cpp (CTorpInfoTarget) |
| 0x50de00 | `int CFontBase::GetLinesFit(float, float)` | game/font.cpp | MenuMovie.cpp (CMenuFont), PageNetSync_ext.h/.cpp (CSyncFont), PagesF_ext.h, PageConsole.cpp, PageLayout.cpp (CFontF, GetVisibleLines -> GetLinesFit, CountLines -> ComputeLines) |
| 0x4672e0..0x467360 | `IsSubmarineType` (100-104), `IsSurfaceType` (0-13), `IsAirType` (200-203), `IsLandType` (300-306), `IsOrdnanceType` (400-408) | defined in PageMuseum.cpp; the ranges in the bodies settle the open question of round 1 (Mission's IsAircraftUnitClass was 300-306, IsLandClass and IsUnpickableClass 400-408) | MisFight.cpp, MisUnitsConfig.cpp, SM_Mission.cpp, MisContacts.cpp, MisEvTrigObj.h/.cpp (incl. IsMerchantClass), sh3commands MisCmd_decls.h/.cpp. MisEvTrigObj.h's TU-local inlines IsAircraftClass/IsLandClass were left alone |
| 0x4ba650 | `CMisUnitsConfig::ReleaseUnit(CUnit*)` | Mission MisUnitsConfig.cpp | SH3/Pages/PagesI_ext.h, PageMuseum.cpp (CMuseumUnitsConfig view renamed, `(CUnit*)` cast) |
| 0x402b00 | (name only) `IsPageActive` | Game.cpp | MenuCmd (IsPageOpen). The alias stays (see below) |

### Still listed, left as they are

**Legitimate (/OPT:ICF folds or one body under two compiler names):** 82 entries. These are the
`??_E`/`??_G` pairs, the TMisNetMsg/TNetMessage/TSaveMsg cross pairs, CPageNetObject/CTorpedoNet
(0x40a690, 0x40d490/4a0/5b0), the identical page virtuals Refresh (0x456e50, 0x48f060), Action
(0x476980), Back (0x477500), MenuButton/MenuEditBox::SetPartBitmap (0x4d1820), the empty
~CSeaEnv / MenuGroup::OnClose (0x4c4d80), and the node-list template instances (0x456f80 Clear,
0x471420 Get/GetAt, 0x4708c0 ~CMissionUnitList/~CReplayList, 0x4b7e20 Get/GetEntry), which are
probably `TNodeList<T>` instances for different T.

**Not unifiable without changing the generated code (genuine original declaration
mismatches):**

- 0x402b00 IsPageActive: Game.cpp's body returns BOOL (`mov eax,1`), the callers test only `al`.
- 0x4028d0 IsTimeStopped() vs IsGamePaused(int): MenuCmd pushes an argument.
- 0x403f90 StopTime(bool, bool) vs SetGamePaused(bool).
- 0x4b60a0 CTDC::IsTubeSelected: `int` in MisEvTrigObj.cpp, `bool` in SubCmd and PageTDC (callers test al).
- 0x4b6230 CTDC::IsTubeBusy: int / bool / char.
- 0x4b6d90 CTDC::SetTubesSpeed: float in MisEvTrigObj.cpp, bool in SubCmd (name unified, parameter not).
- 0x4b49d0 CSubTargeting::SetMode(int) vs SetDepthOffset(float).
- 0x4bbe40 CGunTargeting::Order(int) vs Rotate(float); 0x4bc000 IsReloaded() int vs IsMuted() bool;
  0x4bc2b0 Update(int) vs Update(float).
- 0x50e280 CFontBase::ComputeLines: `unsigned int flags` in font.cpp, `unsigned short` in the three
  page views. Tested: switching the views to unsigned int costs 6 matches in MenuMovie, PageNetSync,
  PageConsole and PageLayout. The class name is unified, so only the parameter type differs.
- 0x4c4bd0, 0x4c6d40 CLocationReachedMsg (MisNet) vs CMsgZoneReached (MisEvTrigObj): (SIDNet, SIDNet) vs
  (int, SIDNet), and ctor(bool) vs ctor(int).
- 0x4b87a0: one name since 2026-11-15 (fableC2): MisSelection.cpp defines `CMisSelection::Destroy` (was the free
  `Selection_Reset()`), so a full MisTargeting object links against the full MisSelection object. 0x4b8880
  CTargetLockR::GetTarget (member) vs Selection_GetPart() (free).
- 0x4b6f80 ~CTargetPtr vs CTDC::Destroy (MisContacts calls the destructor as a plain member, so that
  no ??_G is emitted).
- 0x4bee10 SAirStrikeOdds::OnPlayerDetected vs CMisUnitsConfig::UpdateAirStrikeOdds: different
  `this` classes.

**Not unifiable because of header collisions or stack-slot sensitivity:**

- 0x402a70/aa0/ad0 GetObj*: free functions in Game.cpp; PageMuseum calls them as members of g_pGame
  (ecx). The fix is to make them CGame members. Adding the declarations to Game.h flips
  PageVideosettings 0x471cd0 (âˆ’1), so the change was reverted.
- 0x40ab90/0x40abb0/0x41baa0 (CGameObj40000000/67000000 views vs CPageTorpedo::Notify/ResetDrag,
  CPageBarracks::Notify), 0x435950 (CPage67K vs CPageBarracks::ReloadOfficerFaces): the views live in
  `_pending_game_decls.h` / PagesK_ext.h. Those headers are also included next to the real
  PageTorpedo.h / PageBarracks.h (PageBarracks.cpp, PageFinal.cpp, PageUboat.cpp), so naming the
  views after the real classes would redefine those classes.
- 0x4b5580..0x4b6000, 0x4b9d00, 0x4b5720, 0x4b5d20 (CMissionMgr in MisEvTrigObj vs CMisUnitsConfig;
  PageSaveInGame CMissionState::Check): MisUnitsConfig.h includes MisEvTrigObj.h, and both TUs define
  methods. A merge needs one class with both layouts, and the trigger parameter types also differ
  (CTrigger vs CCountTrigger, CObjective vs CDestroyObjective).
- 0x4b7df0 CLogbook::AddEntry(CLogText*): declared in SH3/GameShared.h (PageVideosettings-sensitive).
- 0x4b2e80 / 0x4b4c20 CContactsManager / CSubTargeting ctor and dtor vs Game.cpp CGameB2E80/CGameE0 and
  PageMuseum CMuseumUnitScene/CMuseumScene. The views pass `struct CPlatformsInfo` (Game.h), while
  Mission declares `class CPlatformsInfo`, and fixing that needs a Game.h edit.
- 0x4d7a90 CGameSim::LoadUnit (scene) vs CSimulation::AddUnitNames (MisUnitsConfig): g_pSim's class
  CSimulation is probably CGameSim. A rename touches a defined .bss global's class and many Mission
  TUs (open).
- 0x4b2e40 sUnitContact::DistanceTo vs gameinfo's SContact::Distance view. gameinfo also declares
  sUnitContact, so a rename would define it twice.
- 0x4b3710 UpdateContact (data alias; the defining function does not match yet),
  0x44c160 GetMultiplayerValue vs GetSavePrompt,
  0x50d9d0/0x50de60/0x50ec20 (MenuFont/MenuFontMetrics are menubase classes: menumanagers.cpp
  defines `MenuFont::MenuFont`, the same bytes as font.cpp's CFont ctor, so they are an ICF fold or
  one class with two names across DLL boundaries), 0x507420/0x507450 CTerrainSampler (MissionGenerator)
  vs CTerrainTiles (TerUtils), 0x4c81c0..0x4c83b0, 0x4c8710 and 0x4b7a50 (views with inline bodies,
  see round 1).

**Archive helpers (0x409430, 0x409660, 0x4096f0, 0x4100a0, 0x429230, 0x485d50, 0x486390, 0x4b36b0,
0x4856b0): unified 2026-11-10 as `CNetStream`, a UNIFIED NAME (real name unknown, chosen to unify).**
sh3.exe has one copy of each helper, so the original had one class. No decorated name survives;
`CNetStream` was already the NetSettings.h name (and MessageNet.dll's own private stream, Messenger.h,
is also called CNetStream there, also invented). The class is in a new SH3-side header
`SH3/Pages/NetStream.h` (derived from `MsgNet::CMsgStream`), not in IMessageNet.h: NetSettings.h
includes it (so it is in the Pages PCH through Game.h), and MapTools.cpp, SaveMsgs.cpp, MisContacts.cpp,
Mission/MisNet.h, game/GameInfoSensor_decls.h and Pages/PageTorpedo.h include it by path. The views:
CNetSyncStream (PageNetSync_ext.h, SaveMsgs.cpp), CContactArchive (SaveMsgs.cpp, MisContacts.cpp),
CSensorArchive and CChatStream are now `typedef CNetStream`; MapTools' and SaveMsgs' local CNetStream
classes are gone. Kept as thin derived views that only add TU-local helpers (never emitted, or emitted
only in their TU): CTorpStream (forceinline int forms), CNetArchive (WriteDouble/ReadDouble 0x4c61a0/
0x4c6270 and the int&/float/double wrappers), CBarracksStream and CNetStreamS (PageNetSession, not
edited).

Names and parameter types chosen (call sites cast where needed; all compile identically):
* 0x4100a0 `SerializeUChar(unsigned char*)` (4 of 6 caller views passed `unsigned char*`;
  MisContacts' and PageTorpedo's `bool` fields are cast). The name SerializeByte stays the
  NetSettings/PageNetSession forceinline `SerializeByte(void*)` (calls WriteByte/ReadByte; no copy).
* 0x4096f0 `ReadString(char*)`; MisContacts' `ReadStringPtr(const char*)` is `ReadString((char*)s)`
  inside `SerializeName(const char*)`. 0x486390 (ReadByteI + ReadBytes) is `ReadStr(char*)`;
  MisContacts' former `ReadString(char*)` calls it.
* 0x485d50 `Serialize(SIDNet*)` (MisContacts' SerializeID). MisContacts/SaveMsgs' inline
  `SerializeBytes(data, n)` (WriteBytes/ReadBytes) is renamed `SerializeBlock`: SerializeBytes is
  NetSettings' byte loop 0x409490.

Kept copies (first object in link order that emits the name, checked on build/tus with
build/arch-style scans; sh3.exe address in brackets): ReadInt/WriteByte/ReadByte/SerializeBytes/
WriteString/ReadString NetSettings [0x409430-0x4096f0]; SerializeUChar PageTorpedo [0x4100a0];
WriteInt PageBarracks only [0x429230]; WriteBytes/Serialize(SIDNet)/ReadStr PageNetSync
[0x4856b0/0x485d50/0x486390]; ReadBytes MisContacts only [0x4b36b0]. Not all of these follow from a
plain inline body visible everywhere:
* WriteInt stays declared in the class and defined out of line in PageBarracks.cpp (as before):
  NetSettings calls it (0x4093ec), so with an inline body NetSettings would be the first definer. The
  original placement is an ICF/unknown effect (TU_MAP_409430-41fe00.md "an ICF copy in the barracks TU").
* ReadBytes likewise stays defined in MisContacts.cpp: NetSync's ReadStr calls it, so an inline body
  would put the kept copy in NetSync.
* SerializeUChar is declared in the class and defined `inline` (out of class) in PageTorpedo.cpp only:
  Torpedo inlines it and emits it, the other callers call it.
* WriteBytes (0x4856b0) is an in-class noinline body; NetSync emits it only through
  `(void)&CNetStream::WriteBytes;` in CPNSTextMessage::Serialize. **FITTED**: no real reference was
  found (CPNSTextMessage's vtables 0x525700/0x52576c hold nothing that calls it; NetSync never calls
  it), so the construct stands for the unknown one.
Result: these 8 ALIAS lines are gone (141 -> 133), 0 CONFLICT, no match lost; PageNetSync 35/35.

## CSimulation = CGameSim (worker AY)

Mission's `CSimulation` (global `g_pSim`, 0x554a88) is SH3's `CGameSim` (game/scene.cpp; SH3/GameShared.h).
Evidence:

- The only store of a non-null value to 0x554a88 is in the CMisUnitsConfig ctor 0x4ba830
  (`mov [0x554a88], ecx` with ecx = the ctor argument, 0x4ba972). The CMisUnitsConfig dtor
  0x4baa50 clears it (0x4baa66). The only caller of 0x4ba830 is the CGameSim ctor 0x4daba0
  (0x4dae11 `push ebp` = this, result stored to `[ebp+0x7ec]` = CGameSim::m_units).
  So g_pSim is always the CGameSim object (vftable 0x52d830, set at 0x4dabde).
- The vftable slot 17 (+0x44) of 0x52d830 is 0x4db4e0 = `CGameSim::CreateUnitObject`. Mission calls
  `g_pSim->CreateUnitObject` through +0x44.
- Mission and SH3 use the same field offsets: +0xc4 loader (Mission: renderer/world, camera at +0x2240),
  +0x79c terrain, +0x7e4 CMission, +0x7e8 CSimData, +0x7ec CMisUnitsConfig (MisConsole: "spawner"),
  +0x7f8/+0x800/+0x808 player/sky objects, +0x82c SYSTEMTIME game time, +0x840 id manager, +0x92c CTimer.
- Mission calls CGameSim methods directly on g_pSim: 0x4d7a90 `LoadUnit` (Mission: AddUnitNames) and
  0x4d7670 `IsInRange` (MisContacts: IsWeaponBlocked).

Renamed (CSimulation -> CGameSim everywhere; line counts and line endings kept): Mission/MisUnitsConfig.h
(view; `AddUnitNames(char*, char*, long, long)` -> `LoadUnit(char*, char*, int, int)`), MisUnitsConfig.cpp
(6 call sites, `(long)` -> `(int)`), MisConsole.cpp, MisContacts.cpp (`IsWeaponBlocked(int, int)` ->
`IsInRange(sObject*, bool)`, call sites cast), MisSelection.h, MisFight.h/.cpp, MisEvTrigObj.h,
Sensors/Sensors.cpp, game/scene_decls.h, game/scene.cpp (the `CMisUnitsConfig(CGameSim*)` ctor argument).
The Mission views stay local partial views named CGameSim. No TU includes both a view and game/scene.h.
Result: ALIAS 143 -> 142 (0x4d7a90 resolved), 0 CONFLICT. All TU counts are unchanged.

Notes:
- MisEvTrigObj.cpp passes `(CMissionMgr*)g_pSim` as the `mgr` argument of DoMessageEvent / DoObjectiveEvent /
  DoUnitEntryEvent and reads `->m_pMission` (+0x7e4) through it. That argument is really the CGameSim.
  It was not retyped, because these are defined functions of the open CMissionMgr/CMisUnitsConfig
  duplicate (see "Left alone / open").
- Tool pitfall: `mission_match.py` and `sh3match.py` write the same progress json. On MisUnitsConfig.cpp,
  mission_match assigns `??_G?$TNetMessage@V?$TMisNetMsg@$0GP@@@$06@@` to the body-less marker 0x4bb720
  (CMisUnitsConfig scalar deleting dtor). This produced a false CONFLICT with MisNet.cpp.
  Fixed 2026-10-28: mission_match now writes to E:\SH3\build\mission_match, never to re/progress
  (tests/test_mission_match_report.py).

## Worker AZ (Menu queue, Task A)

| address | chosen name / signature | evidence | files changed |
|---|---|---|---|
| 0x4028d0, 0x403f90 | `bool IsTimeStopped()`, `void StopTime(bool stop, bool force)` | defined in SH3/Game.cpp. MenuCmd's "argument" of `IsGamePaused(0)` was StopTime's second argument: 0x5102ce `push 0; call 0x4028d0; neg/sbb/inc al; push eax; call 0x403f90; add esp,8`, i.e. `StopTime(!IsTimeStopped(), false)` | sh3commands MenuCmd_decls.h, MenuCmd.cpp (19/19 unchanged) |
| 0x4b60a0 | `bool CTDC::IsTubeSelected(int)` | the body's `neg/sbb/neg` is what cl emits for a bool `(m & (1 << t)) != 0` too (MisEvTrigObj still MATCHes); every caller tests al | Mission MisEvTrigObj.h/.cpp (int -> bool), SubCmd_decls.h (comment) |
| 0x4b6230 | `bool CTDC::IsTubeBusy(int)` | the full-eax `xor eax,eax / mov eax,1` comes from a bool `return reload != 0.0f \|\| flooding != 0.0f;` (the if/return 0/1 form as bool gives `xor al,al`); callers test al | MisEvTrigObj.h/.cpp (int -> bool, body rewritten, line count kept), SH3/Pages/PageTorpedo_ext.h (char -> bool) |
| 0x4917d0 | `void CRadioReports::ShowRadioMessage(CGameSim* sim, CLogbook* log, char* text, bool sound, char* from, char* title)` | the body (now MATCH): sim->m_7ec, the log book's AddEntry, `if (sound)` byte test | Menu/RadioReports.cpp (definition), Mission/MisUnitsConfig.h, CampaignRadioMessages.cpp (casts at the two calls), SH3/Pages/CareerUtils.cpp. Mission spells `class CGameSim` (PAV) where SH3's GameShared.h has `struct CGameSim` (PAU): the Mission caller 0x4c8e10 (STUB) still decorates differently, as for OnMissionStart/OnUnitKilled/Update |

Result: ALIAS 145 -> 142, 0 CONFLICT; sh3recheck 0 TUs with losses.

After Task B (same worker): ALIAS 142 -> 144. The new RadioReports MATCHes expose existing caller
spellings, not new decisions: 0x490b90 OnMissionStart / 0x4915d0 OnUnitKilled (`PAUCGameSim`, from
SH3/GameShared.h's `struct CGameSim`, versus Mission MisUnitsConfig.h's `class CGameSim` view: PAV), and
0x4917d0 (MisEvTrigObj.cpp still calls it `CRadioReports::Show(CMissionMgr*, void*, const char*, bool, int, int)`).
To unify the first two, give the Mission view the `struct` key, or GameShared.h the `class` key (scene.h
defines `class CGameSim`). That is a shared-header decision for the coordinator.

## Worker BD (Task A: CGameSim class key and follow-ups)

### CGameSim class key: `class`

Evidence searched (2026-11-03): no decorated name and no RTTI type descriptor of CGameSim survives.
sh3.exe .rdata holds only two RTTI descriptors (`.?AVexception@@`, `.?AVtype_info@@`), and no
string containing `GameSim` occurs in sh3.exe.vanilla or in any GWX DLL/.act/.exe (Kernel.dll,
SimData.dll, MissionEngine.dll, ...). With no evidence either way, the key follows the defining
header, game/scene.h (`class CGameSim : public sObject`), and the Mission views (`class CGameSim`).

Applied (line counts and line endings kept): SH3/GameShared.h (forward declaration and the
definition, now `class CGameSim : public sObject { public:`), SH3/Game.h (2 forward declarations),
SH3/Game.cpp, SH3/Pages/PageFinal.h, sh3commands/InOutCmd/MisCmd_decls.h. No `struct CGameSim`
remains in the tree. PageBarracks.cpp/.h/_ext.h do not spell the key.

Result: 0x490b90 OnMissionStart and 0x4915d0 OnUnitKilled unified (`PAVCGameSim`). header_guard:
no regressions; sh3recheck: 0 TUs with losses; MisCmd.cpp 17/19 unchanged. The progress of
PageFinal, PageRadioMessages and MisCmd still held the old `PAUCGameSim` spellings (sh3recheck
writes to a scratch dir), which raised a transient ALIAS at 0x491020; re-running sh3match on the
three TUs cleared it.

### Other decisions

| address | chosen name / signature | evidence | files changed |
|---|---|---|---|
| 0x4917d0 | `void CRadioReports::ShowRadioMessage(CGameSim*, CLogbook*, char* text, bool sound, char* from, char* title)` | the RadioReports definition (MATCH); MisEvTrigObj's DoMessageEvent passes `mgr` (really the CGameSim, see "CSimulation = CGameSim") and `mgr->m_pRemover + 0x27d8` (the radio log book, SMissionStateV::m_logRadio) | Mission/MisEvTrigObj.h (view renamed; was `Show(CMissionMgr*, void*, const char*, bool, int, int)`), MisEvTrigObj.cpp (casts at the call; 63/72 unchanged) |
| 0x4b4510, 0x4b4520 | `void CSubTargeting::SetObservedBearing(float)`, `bool CSubTargeting::SetObsBearing(float)` | `mov ecx,[ecx]; jmp` CTDC::SetObservedBearing 0x4b6c30 / SetObsBearing 0x4b6690; names as in PeriscopeView's view | Mission/MisContacts.cpp (definitions, both MATCH; 55/69 -> 57/71) |
| 0x4e1a00, 0x4ef9e0 | `void CGameInfo::GetValue1feaa0(int* out)`, `void CGameInfo::QueueMessage(int cat, int idx, long date, long time)` | game/gameinfo.h / gameinfo.cpp | SH3/GameShared.h (class CGameInfo, appended to existing lines). PageBarracks's `CGameInfoMsgV` view is switched by its owner |
| 0x491f70 | `void CRadioReports::AddContact(sUnitContact*)` | the crew's contact reports (strings 0x32a-0x331, radio report 0x330/0x1063); the MisContacts caller used `SContactDisplay::AddContact` on `g_pContactDisplay` (0x55408c = g_pRadioReports) | Mission/MisContacts.cpp (view renamed to `class CRadioReports` / `g_pRadioReports`), Menu/RadioReports.cpp (STUB with complete body) |

ALIAS 144 -> 141 (0x490b90, 0x4915d0, 0x4917d0), 0 CONFLICT.

### Unnamed globals used by PageBarracks (0x547084, 0x54708c, 0x5470b8, 0x5470e8)

They are .bss (beyond the raw size of .data), not initialised .data. Every code reference in
sh3.exe (refs.tsv and an immediate-operand scan of the whole image) lies in PageBarracks.cpp
(0x42a409-0x42a422, 0x4361c2, 0x4365bd-0x4365cf, 0x436860-0x436870, 0x43a31c/0x43a328, 0x43bd96).
Pages/CareerUtils does not use them. So PageBarracks is the first-use and only TU, and the slots
lie between NetSettings' .bss (0x547000) and MenuUtils' (0x5471b8), that is, in the barracks page's
own .bss range. Names (from what the code does; not original):

| address | name / type | use |
|---|---|---|
| 0x547084 | `int g_crewSkillsLoaded` | Action 0x43a2d0: `if (!x) { x = 1; load the 12 skill values (GetSkill) }`; cleared at 0x43bd96 next to g_547088 |
| 0x54708c | `float g_officerTrainTime[]` | UpdateCrew 0x435b30: per-category officer training accumulator (TryTrainOfficer) |
| 0x5470b8 | `float g_skillTrainTime[]` | UpdateCrew: skill training accumulator for categories 1..8 (TrainSkill) |
| 0x5470e8 | `float g_itemTrainTime[]` | UpdateItem 0x42a3e0 / UpdateCrew: per-special-type item accumulator (TryTrainItem) |

Only PageBarracks.cpp / PageBarracks_ext.h declare them; their owner applies the rename. No
DATA_NAMES entry is needed (the delinker names data referenced from MATCH functions). If
PageBarracks ever defines them, the .bss hash order decides the final names.

## Worker BF-2 (Task A: two bool returns)

| address | chosen signature | evidence | files changed |
|---|---|---|---|
| 0x4b6940 | `bool CTDC::IsWireGuided(int)` | Every caller tests `al`: Dials 0x4a25c1 (`call; test al,al; je`). The body's full-eax `mov eax,1` / `xor eax,eax` is what cl emits for a bool `return torp && torp->IsKindOf(0xb383d103);`. The old `if (...) return 1; return 0;` form as bool gives the 15-byte DIFF (`mov al,1` / `xor al,al`). This is the same rule as IsTubeBusy 0x4b6230 (worker AZ). | Mission/MisEvTrigObj.h (int -> bool), MisEvTrigObj.cpp (body as `return a && b;`, line count kept, still MATCH, 63/72), Menu/Gui/Dials.cpp (comments only) |
| 0x4c04a0 | `bool CWeaponStations::IsSelectedWeaponManned()` | All four callers test `al`: Dials 0x4a23d7, 0x4addaa, sh3commands 0x513573 and 0x5135ae (`call; test al,al; jne/je`). The body ends in the same full-eax 0/1. `int i = m_nSelected = FindSelectedWeapon(); return i != -1 && m_pWeapons->IsManned(i);` now MATCHes; it was a STUB before (the `[esi+eax]` base/index order needs the local `i`). | Mission/MisFight.h (int -> bool), MisFight.cpp (STUB -> FUNCTION, 91 -> 92/109) |

ALIAS 142 -> 141 (0x4b6940), 0 CONFLICT.

## Worker BI (Task A: three bool returns and the follow-up ALIASes)

Baseline: 148 ALIAS, 0 CONFLICT (`progress.py`; worker BH's Menu.cpp and RadioReports matches had
exposed new caller spellings). After: 143 ALIAS, 0 CONFLICT. `header_guard.py`: saved before the
Mission header edits, rerun after: no regressions. `sh3recheck.py` (all 117 SH3/Menu/Mission TUs):
0 TUs with losses. Line counts and line endings kept in every edited file.

| address | chosen name / signature | evidence | files changed |
|---|---|---|---|
| 0x4c0680 | `bool CWeaponStations::IsSelectedWeaponEnabled()` | The body ends in the full-eax `mov eax,1` / `xor eax,eax`; the Menu caller (CMenu::Update 0x4ad920) tests `al`. As for IsSelectedWeaponManned (BF-2): a bool `return a && b && c;` gives the full-eax form (still MATCH); the old if/return 1/0 as bool would give `mov al`. | Mission/MisFight.h, MisFight.cpp (92/109 unchanged), Menu/Menu.cpp (comments) |
| 0x4bc030, 0x4bc060 | `bool CGunTargeting::IsAAGunManned()`, `bool CGunTargeting::IsGunManned()` | Same body shape and rule; the Menu callers test `al`. The only Mission caller is the inlined test in UpdateTarget 0x4bc120 (STUB), unchanged. | Mission/MisUnitsConfig.h, MisUnitsConfig.cpp (53/59 unchanged), Menu/Menu.cpp (comments) |
| 0x4b8010 | `float GetUnitDepth(SUnitSim*)` | Logging.cpp defines it, but `GetDiffB4` was a placeholder (like GetSubF78 -> GetUnitHeading in round 2). Body: `u ? u->+0xb4 - u->+0x180 : 0`. Both callers use it as the depth: RadioReports AreRadioReportsOn 0x491980 (`< -20.0f`: radio reports need the boat above 20 m) and MisFight CAttackTask::Attack 0x4c2440 (`m_n1c >= -25.0f` -> periscope depth). Parameter type from the definition. | Mission/Logging.cpp (definition renamed), MisFight.cpp, Menu/RadioReports.cpp (declarations `struct SUnitSim*`, casts at the 3 calls) |
| 0x491980 | `bool CRadioReports::AreRadioReportsOn()` | Defined (MATCH) in Menu/RadioReports.cpp; MisEvTrigObj's `IsShowing` was the view name. | Mission/MisEvTrigObj.h (view), MisEvTrigObj.cpp (call; 63/72 unchanged) |

Also: `void CPageRecognitionManual::ShowContact(sUnitContact*)` (0x47a880, name from Menu/PeriscopePage.cpp,
invented) is now declared in SH3/Pages/PageRecognitionManual.cpp (the function is not reconstructed;
not an ALIAS, since the definition is missing). PageRecognitionManual 6/8 unchanged.

### Still listed

- **0x4e4180 `CGameInfo::IsFlagSet46a`, 0x4e41a0 `CGameInfo::HasPendingFlags`** (game/gameinfo.cpp `int`
  vs Menu.cpp `bool`): decision `bool`. All four callers test `al`: Menu 0x4adb30 and 0x4adbf9, and the
  page code at 0x47dbfc and 0x47dc29 (`call; test al,al; je`). The bodies end in the full-eax 0/1, which a
  probe reproduces as `bool` with `return m_flags1da43c[0x2e] && !m_reported[0];` and
  `return (a && !b) || (c && !d) || (e && !f);` (byte-identical to 0x4e4180/0x4e41a0; the if/return
  true chain gives `mov al,1`). Not applied: game/gameinfo.h is off limits for this worker. **Request**
  to the gameinfo owner: gameinfo.h:709/710 `int` -> `bool`, and gameinfo.cpp 2050-2066 rewritten to
  those `return` expressions (pad with blank lines to keep the line count).
- **0x4b7df0 CLogbook::AddEntry**: Logging.cpp `AddEntry(CLogEntry*)` vs `AddEntry(CLogText*)`, now
  exposed by RadioReports.cpp through SH3/GameShared.h's CLogbook (off limits, PageVideosettings-sensitive;
  see round 2). Needs a GameShared.h `class CLogEntry;` and `void AddEntry(CLogEntry*)` with casts at the
  callers (RadioReports, gameinfo.cpp).
- **0x4d4320** `??_GMenuCheckBox` / `??_GMenuControl` (both menucontrols.cpp, annotated twice there):
  legitimate ICF fold of two identical scalar deleting destructors.
- Latent (no ALIAS yet, the caller is a STUB): 0x4b7fe0 is Logging's placeholder `GetValue388(SUnitSim*)`
  (`n324 * f388`) and MisFight's `GetMaxSpeedKnots(void*)` (CAttackTask::Attack compares 0.8 x it with
  the speed in knots). It will show up once 0x4c2440 matches; MisFight's name has the better evidence.

## Worker BJ (Task A: the gameinfo bools, GetFileWriteTime, CLogbook::AddEntry)

Baseline 144 ALIAS, 0 CONFLICT. Each change was made alone: `header_guard.py --save` before,
`header_guard.py` after (no regressions each time), then `build/sh3recheck.py` (130 SH3 / Pages /
Menu / Mission / game TUs: 0 with losses each time). Line counts and line endings kept.

| address | chosen signature | evidence | files changed |
|---|---|---|---|
| 0x4e4180, 0x4e41a0 | `bool CGameInfo::IsFlagSet46a()`, `bool CGameInfo::HasPendingFlags()` | Worker BI's analysis above: all four callers test `al`; the bodies end in the full-eax 0/1. Bodies are now `return m_flags1da43c[0x2e] && !m_reported[0];` and `return (a && !b) \|\| (c && !d) \|\| (e && !f);` (both still MATCH, gameinfo 134/156). Padding comment lines inside the functions keep the line count. | game/gameinfo.h:709/710, game/gameinfo.cpp, SH3/GameShared.h and SH3/Pages/PageLayout.cpp (comments only) |
| 0x4415e0 | `bool GetFileWriteTime(HANDLE, char*, long*, long*)` | The original returns `xor al,al` / `mov al,1` (CareerUtils MATCH as bool). gameinfo.cpp's only call ignores the result. | game/gameinfo_decls.h:268 |

| 0x4b7df0 | `void CLogbook::AddEntry(CLogEntry*)` (Logging.cpp's signature) | Logging.cpp defines it with `CLogEntry*` (CLogText derives from CLogEntry at offset 0, so the call code is the same). The client views now forward-declare `class CLogEntry;` and the callers cast their `CLogText*` (`AddEntry((CLogEntry*)new CLogText(...))`); no code change (RadioReports 29/32, gameinfo 134/156, PageBarracks 134/215 unchanged; PageVideosettings' ordinal pin still holds, 5/6). | SH3/GameShared.h, game/gameinfo_decls.h (views), casts in game/gameinfo.cpp (13 calls), SH3/Pages/PageBarracks.cpp (14), Menu/RadioReports.cpp (8, call lines only) |

ALIAS 144 -> 142 (gameinfo bools) -> 141 (GetFileWriteTime). 0x4b7df0 is still listed, now as Logging/RadioReports
(`CLogEntry*`) vs **sh3commands/InOutCmd/MisCmd.cpp** (`CLogText*`, MisCmd_decls.h:108). **Request** to the
sh3commands owner: MisCmd_decls.h `void AddEntry(CLogEntry *e);` with `class CLogEntry;`, and a `(CLogEntry*)`
cast at MisCmd.cpp:65; that clears the ALIAS.

## Worker BL (Task A: CLogbook::AddEntry in sh3commands)

Baseline 141 ALIAS, 0 CONFLICT. `header_guard.py --save` before, `header_guard.py` after: one REGRESSION,
`test_relink_sh3collisions_src` (layout 135,087 -> 136,091), caused by another agent's concurrent SH3Collisions
edits (ColisionableObject, SH3ZonesCtrl, ... modified during the run); MisCmd_decls.h is included only by
MisCmd.h / MisCmd.cpp, so nothing else sees the edit. `build/sh3recheck.py` (SH3, Pages, Menu, Mission, game and
sh3commands TUs): 139 TUs checked, 0 with losses. Line counts and line endings kept.

| address | chosen signature | evidence | files changed |
|---|---|---|---|
| 0x4b7df0 | `void CLogbook::AddEntry(CLogEntry*)` (Logging.cpp's signature, as worker BJ chose) | Worker BJ's evidence above. The sh3commands view now forward-declares `class CLogEntry;` (in place of a blank line) and MisCmd's call casts its `CLogText*`: `AddEntry((CLogEntry*)new(__FILE__, __LINE__) CLogText(...))`. No code change: MisCmd 17/19 unchanged. | sh3commands/InOutCmd/MisCmd_decls.h:102/108, MisCmd.cpp:65 |

ALIAS 141 -> 140, 0 CONFLICT.

## Worker TQ (Task A: TransformPoint, Selection GetPart; related field names)

Baseline 143 ALIAS, 0 CONFLICT. Each change alone; for the MisSelection.h edit `header_guard.py`
(own `--state` baseline, saved with `--force` because `test_relink_sh3sim_src` failed at save time
from another agent's SH3Sim work) reported no regressions, and `build/sh3recheck.py` 139 TUs, 0 with
losses. Line counts and line endings kept.

| address | chosen signature | evidence | files changed |
|---|---|---|---|
| 0x44c080 | `void TransformPoint(float* out, Transform3D* tr, float* v)` (PageGame.cpp, the defining TU; same body as camera/AxisRender.cpp) | NavMap's only call `Project` 0x4a7120 passes `&m_xform` (a Transform3D member) as a plain cdecl pointer argument; no register difference. NavMap 78/90 unchanged. | Menu/NavMap.cpp:1948 (declaration), 1953 (cast dropped) |
| 0x4b8880 | `int CMisSelection::GetPart()` (Mission's defining name Selection_GetPart, as a member of Mission's own CMisSelection) | The body (`mov eax,[g_nSelPart]; ret`) ignores `this`, but both callers (PageRecognitionManual 0x47985a, 0x47acf0) load ecx = g_pSubWeapon->m_pSelection before the call, so the call is a thiscall on the selection object (CSubTargeting::m_pSelection is CMisSelection* in MisContacts.cpp). A free function would drop the ecx load. MisSelection 16/18, PageRecognitionManual 15/20 unchanged. | Mission/MisSelection.h (declaration in CMisSelection), MisSelection.cpp:173 (definition), SH3/Pages/PageRecognitionManual.cpp (CTargetLockR view replaced by a CMisSelection view, GetTarget -> GetPart) |
| 0x4c2310 | `bool CheckGunTarget(...)` | MisFight.cpp's body returns bool in al; MisContacts.cpp declared it `void` (its two callers ignore the result). Not an ALIAS entry (the parameter views still differ and MisFight's copy is a STUB). | Mission/MisContacts.cpp:157 |

ALIAS 143 -> 141 from these two. New in the same period: 0x40c4b0 (PageTorpedo InitRoom now MATCH vs
Game.cpp's `CGameObj40000000::Method40c4b0` view, `_pending_game_decls.h`; request to the Game.cpp
owner: unify the name; note 0x402a70 tail-calls 0x40c4b0 and returns `xor eax,eax` when g_pGame is
null, so its wrapper returns a value while InitRoom's body is void: needs a decision) and five
`CGameInfoCM` entries from the concurrent PageCareerMain work.

## Header worker (2026-11-04: CGameInfo career methods, InitRoom, 0x5fefc0)

Baseline 147 ALIAS, 0 CONFLICT. After: 141 ALIAS, 0 CONFLICT. For each shared-header edit,
`header_guard.py` ran with its own `--state` baseline, and `build/sh3recheck.py` ran over 139 TUs.
The guard flagged no regressions from these edits. The ones it did flag (envsim_src, sh3sim,
particles, camerabehavior_src, sh3collisions_src, sound_src) came from other agents' concurrent
.cpp edits in images that do not include the edited headers. sh3recheck found 0 TUs with losses.
Line counts and line endings were kept throughout.

| address | chosen name / signature | evidence | files changed |
|---|---|---|---|
| 0x4e2350, 0x4e2590, 0x4f8b90, 0x4f8d70 | `CGameInfo::DeleteCareerFiles(bool)`, `ApplyAcademyBonus()`, `FindCareerSlot(int*)`, `NewCareerSlot(int*)` | game/gameinfo.h / gameinfo.cpp signatures | SH3/GameShared.h (declarations appended to existing lines); the views CGameInfoCM (PageCareerMain.cpp), CGameInfoSPN (PageSetPlayerName.cpp) and CGameInfoCN (PageCareerNew.cpp) are removed, and their lines are kept as comments |
| 0x4e24a0, 0x4e24e0 | `void CGameInfo::DeleteCareersCfg()`, `void CGameInfo::RemovePlayerFolder()` | Both callers load ecx = career (PageCareerMain 0x44fe50, PageSetPlayerName 0x452a20). The bodies ignore `this`, so they were turned from free functions into members. gameinfo.cpp still MATCHes both (139/156 unchanged), and its line layout is unchanged. | game/gameinfo.h:702, game/gameinfo.cpp:1511/1519, SH3/GameShared.h |
| (fields) | `SFlotilla::m_playerStartRenown[10]` (+0x14f8), `CGameInfo::m_flotillasByYear[10][11]` (+0x281358) | gameinfo.h names. PageCareerMain's raw-offset macros FlotStartRenownCM / FlotByYearCM are gone. | SH3/GameShared.h, PageCareerMain.cpp |
| 0x40c4b0 | `void CPageTorpedo::InitRoom()` | See "InitRoom" below. | SH3/Game.cpp (`GetObj40000000_40c4b0` now `void` and calls `((CPageTorpedo*)...)->InitRoom()`, still MATCH), PageGame.cpp (CGameI view returns void) |
| 0x5fefc0 | `CGameSim* g_pMonitorSim` (invented name) | game/GameInfoSensor.cpp defined it as `g_pSim`, which clashes with the unified `g_pSim` at 0x554a88. It is a different global holding the same CGameSim: PageGame LoadGame 0x44ccda stores `g_pGame->m_sim` into it, and CGameInfoTorpedo's ctor/dtor bump the career's monitoring counters through it. The name was chosen so the .bss hash order stays the same: its bucket is 44, which sits between g_bShowSensors (6) and `s_head` (86), so the .obj .bss order is g_bShowSensors, g_pMonitorSim, s_head, s_current as before. GameInfoSensor 36/36 unchanged. | game/GameInfoSensor.cpp, GameInfoSensor.h; PageGame.cpp (absolute-address macro GAMEINFOSENSOR_SIM removed) |

Also: PageCaptainLog's `CareerLogCL()` raw-offset helper is replaced by `g_pGame->m_sim->m_career->m_log`
(9/10 unchanged). The `CGameObj40000000::Method40c4b0` declaration in `_pending_game_decls.h` is now unused.
It was left in place, because edits to that header can flip PageVideosettings.

### InitRoom 0x40c4b0: `void`

- **InitRoom's own body.** InitRoom has a single exit, at 0x40cb9b-0x40cba2 (`pop`s, `add esp,0x68`, `ret`). The
  last write to eax before that exit is the loop index step `add eax,4` at 0x40cb85, so eax holds no
  meaningful value. The two error paths end in `exit(0)`. PageTorpedo's `void InitRoom()` MATCHes.
- **Callers of 0x40c4b0.** refs.tsv lists only two: the wrapper's two `jmp`s, at 0x402a8d and 0x402a96.
- **The wrapper 0x402a70.** It is a separate function, not an ICF fold of InitRoom:
  `mov eax,[g_pGame]; test; je L; ecx = FindByID(0x40000000); jmp InitRoom; L: xor eax,eax; mov ecx,eax; jmp InitRoom`.
  The `xor eax,eax` is the null object pointer that ends up in ecx (FindGameObject's `g_pGame ? ... : 0`), not a
  return value. Both paths tail-call InitRoom.
- **Callers of the wrapper.** It has two: 0x44cd43 (PageGame LoadGame) and 0x467fb2 (PageMuseum). Neither uses eax after the call: both
  reload `mov eax,[g_pGame]` right away. So the wrapper's `int` was not supported either. It is now `void`
  in Game.cpp and the code is identical (still MATCH).
- **Result.** The 0x40c4b0 ALIAS is resolved. The 0x402a70 ALIAS remains: it is the known open issue that Game.cpp's
  free function is called as a CGame member through a view (`CGameI`; PageMuseum's view still says `int`; see
  round 2 "header collisions").

## Pages/Menu worker (2026-11-10): 0x4769e0 AddOrdersLogEntry / ShowObjectives

**Verdict: one function under two names, not an ICF fold.**

* **One body.** sh3.exe has a single body at 0x4769e0, 0x7f bytes, and it MATCHes
  `AddOrdersLogEntry(CGameSim*)` in SH3/Pages/PageMissionOrder.cpp. Mission/MisUnitsConfig.cpp has no
  body: it only declares `void __cdecl ShowObjectives(CGameSim*)` and calls it.
* **One caller.** The only caller is 0x4bbbe3 in CMisUnitsConfig::ApplyLogicUpdate. It calls the
  function once all objectives are complete (the first time, `m_b30`) and the mission has objectives.
* **What it does:** when crew slot 2 is filled, it adds log entry 0x1077 with the current date and time.
* **Name chosen:** `AddOrdersLogEntry`, the name of the definition. "ShowObjectives" does not describe the
  body, which draws nothing.
* **Request to the Mission owner:** in MisUnitsConfig.cpp, rename the declaration (line 700) and the call
  (line 734) to `AddOrdersLogEntry`. This changes no code, only the relocation symbol name.

## pb35 (2026-11-13): full-link alias sweep

Scan: every buildtus object's undefined externals that no object defines, matched by sh3.exe address (the match reports'
symbol/inferred bindings) against the names other objects define there (scratch tool, not kept). Each such name is an
LNK2001/2019 once both objects are full members (the default link only works because blobs define the report names).
Rule as in round 1: the defining TU's name and parameter types win; the callers cast. No code changed (full sh3recheck
156 TUs, 0 losses; every new reference checked against the definer's decorated name on the compiled objects).

| address | chosen name | evidence | files changed |
|---|---|---|---|
| 0x4b2e80 | `CContactsManager::CContactsManager(sRuntimeInstance**, SOwner*, CPlatformsInfo*)` | MisContacts.cpp (MATCH) | SH3/Game.cpp (CGameB2E80 view), SH3/Pages/PagesI_ext.h + PageMuseum.cpp (CMuseumUnitScene view); SH3/Game.h `class CPlatformsInfo* m_platforms` (Mission's class key: the ctor's PAVCPlatformsInfo) |
| 0x4b5320 | `CPlatformsInfo::CPlatformsInfo(SPlatformLists*)` | Mission/PlatformsInfo.cpp | Game.cpp's view (`class`, `(SPlatformLists*)m_sim->m_7e8`) |
| 0x4b4c20 | `CSubTargeting::~CSubTargeting()` | MisTargeting.cpp | PageMuseum.h / PagesI_ext.h / PageMuseum.cpp (CMuseumScene view). Game.cpp's CGameE0 is left: Game.cpp sees PagesG_ext.h's `struct CSubTargeting` view, so the ctor/dtor would have to be declared there (a shared Pages header) |
| 0x5546a0 / 0x5546c4 | `struct CContactsManager*`, `struct CSubTargeting*` | the definers' struct key | PageGame.cpp (class -> struct) |
| 0x554a8c | `SYSTEMTIME g_StartDate` | defined in Mission/MisUnits.cpp (pb27 split; .bss hash order) | RadioReports, NavMap, MisTargeting, MisContacts, Sensors, MisFight.h (CrewAI) (were `SGameTime g_MissionStartTime`; all uses already cast to SYSTEMTIME*) |
| 0x554694 | `sUnitContact* g_pContactList` | MisContacts.cpp | CrewAI.cpp (SSightContact view; cast at the use) |
| 0x554698 | `sUnitContact* g_pOwnContact` | MisContacts.cpp | sh3commands AI_SM_Actions_decls.h (view struct sOwnUnit renamed) |
| 0x4b8490 | `ShowGameMessage(int, int, int)` | Mission/UnitUtils.cpp | MisTargeting.cpp, MisContacts.cpp (ShowMessage) |
| 0x4b7600 | `CTDC::Observe(STdcContact*, STdcContact*, bool, bool)` | MisTDC.cpp | MisTargeting.cpp, MisContacts.cpp (CTDC::Update view) |
| 0x4c23e0 | `IsInRange(sController*, SContactView*, float)` | CrewAI.cpp | MisTargeting.cpp, MisContacts.cpp (CanTargetWithGun) |
| 0x47b6b0 | `GetUnitCategory(int)` | PageLayout.cpp | MisContacts.cpp, MisTargeting.cpp (GetContactClass) |
| 0x4a5010 | `LerpVector(float*, float*, float*, float)` | NavMap.cpp | CrewAI.cpp (ComputeLead) |
| 0x44c080 | `TransformPoint(float*, Transform3D*, float*)` | PageGame.cpp | CrewAI.cpp (VecTransform), MisSelection.h/.cpp |
| 0x4b7fe0 | `GetValue388(SUnitSim*)` | Mission/UnitUtils.cpp (definer's name, placeholder; the maximum speed in knots) | CrewAI.cpp (GetMaxSpeedKnots) |
| 0x4434a0 | `StartNewPatrol()` | CareerUtils.cpp | PageFinal.cpp (UpdateCareerEnd) |
| 0x490920 | `IsSeaUnitClass(int)` | Menu/RadioReports.cpp | SM_Mission.cpp (IsSurfaceShipType) |
| 0x490a10 / 0x490a70 / 0x490ac0 | `BearingTo` / `IsBowAspect` / `IsSternAspect(CEarthCoords*, ...)` | RadioReports.cpp | sh3commands MisCmd_decls.h/.cpp (GetRelativeBearing, sContactPos), game/gameinfo_decls.h/.cpp (IsInViewCone) |
| 0x4b3710 | `CContactsManager::UpdateContact(SContactUnit*, ...)` | MisContacts.cpp | Sensors.cpp (CUnit* view, casts at the 6 calls) |

Real link (run_members, private dirs) of the default members + PageMuseum + MisEvTrigObj + MisContacts: **no unresolved
externals** (before: LNK2001 `??0CMuseumUnitScene`), original size.

Left (with the reason): CCampaignRadio (MisUnitsConfig.h; MisUnits and CampaignRadioMessages: view with a virtual dtor,
also UpdateContact's SRadioContact view there), CMisLog/CNetLogFile::Clear (views with inline bodies), CGameE0 (above),
IGamePanel(int) = SH3Commands ctor (Game.h vs _pending_game_decls.h's SH3Commands view), CSubTargetingR::CanTarget =
LockTDC (PageRecognitionManual: needs a member in PagesF_ext.h's view), SimStrDup = StrDup (MisUnitsConfig.h: the
same-named inline in SimExternalData.h would be inlined), CGeoPoint::Update = CEarthCoords::NormalizeCoords (MisSelection:
the view is also in a defined function's signature), CMsgZoneReached, CGunTargeting::Update/Rotate/IsMuted, SetTubesSpeed,
SetDepthOffset, Destroy (CMisSelection/CTDC), ManDeckGun/ManFlakGun, the CGameObj/CPage67K/CGameI views, the font and
MenuFont views, GetSavePrompt, FindNearestEx's callback type, CCrewMsgHandler::HandleMessage (signature conflicts listed
in rounds 1/2), CTerrainSampler (MissionGenerator view class), and the ICF folds (SSaveDate, TNodeList Get/GetAt/Remove/Clear).

## pb36 (2026-11-13): the pb35 leftovers

Same rule (the definer's name and parameter types win; callers cast). Each name below was checked on freshly compiled
objects (pb36 private dirs): the caller's undefined external is now the definer's decorated name. No code changed (full
sh3recheck 156 TUs, 0 losses; per-function size/byte_diffs/similarity unchanged in every report; only MisSelection's
0x4b8b10 symbol and MisNet's thunk bindings differ, see below).

| address | chosen name | evidence | files changed |
|---|---|---|---|
| 0x4b4bd0 / 0x4b4c20 | `CSubTargeting::CSubTargeting(SContactObject*, SContactObject*, void*, void*)` / `~CSubTargeting()` | Mission/MisTargeting.cpp (MATCH) | SH3/Pages/PagesG_ext.h (the shared view: ctor/dtor declared, `struct SContactObject;`, 0x28 bytes with the +0x24 station view whose font EnterGame sets), Game.cpp (CGameE0 view removed: 6 comment lines; `new CSubTargeting((SContactObject*)m_sim, (SContactObject*)m_sim->m_7f8, m_sim->m_7ec, (void*)m_sim->m_79c)`, `m_e0->m_pStations->font`), Game.h (`struct CSubTargeting* m_e0`) |
| 0x50fa50 | `SH3Commands::SH3Commands(sRuntimeInstance**)` | sh3commands/SH3Commands.cpp | _pending_game_decls.h (the SH3Commands view declares the ctor and its size 0x6dc: one line), Game.cpp (`m_panel = (IGamePanel*)new SH3Commands(0)`), Game.h (IGamePanel(int) removed: comment line) |
| 0x4c8710 / 0x4c87d0 / 0x4c8940 / 0x4c8e10 | `CRadioMessageList::CRadioMessageList()`, `Seek(int, int)`, `Load(char*)`, `Update(int, int, long, long)` | Mission/CampaignRadioMessages.cpp | MisUnitsConfig.h (CCampaignRadio view -> `struct CRadioMessageList` under `#ifndef CAMPAIGNRADIOMESSAGES_H`: CampaignRadioMessages.cpp sees the real class; same 10 lines; `m_pRadio` retyped), MisUnits.cpp (`new CRadioMessageList`, `Update((int)g_pSim, (int)&m_log2, ..)`: the definer takes the sim and the log as ints and casts them back) |
| 0x4b3710 | `CContactsManager::UpdateContact(SContactUnit*, unsigned long, CEarthCoords*, float*, float, float, unsigned, int, int, int)` returning `sUnitContact*` | Mission/MisContacts.cpp | MisUnitsConfig.h's CContactsManager view (was `SRadioContact* (void*, .., void* pos, ..)`), MisUnits.cpp (2 calls: `(SRadioContact*)` result cast, `(SContactUnit*)`/`(CEarthCoords*)` argument casts), CampaignRadioMessages.cpp (3 calls; CUnit and SRandomInstView convert to CEarthCoords at offset 0, CUnitGroup is cast) |
| 0x4b4750 | `CSubTargeting::LockTDC()` | Mission/MisTargeting.cpp | PagesF_ext.h (declared on GetSelectionB's line), PageRecognitionManual.cpp (`g_pSubWeapon->LockTDC()`; CSubTargetingR::CanTarget removed) |
| 0x403e00 | `StrDup(const char*)` (SimExternalData.h's inline) | Game.cpp's out-of-line copy (MATCH) | MisUnitsConfig.h (SimStrDup declaration -> comment), MisUnitsConfig.cpp (5 calls). Measured: cl does **not** inline the header's StrDup in SetupPlayerUnit / ApplyPlayerNames (both MATCH with it, byte-identical); the object emits its own ANY COMDAT `?StrDup@@YAPADPBD@Z` (Game.obj's, earlier in the link order, is kept). pb35's "would be inlined" was not measured. |
| 0x4b8b10 / 0x4ab1e0 | `Selection_GetWorldPos(CEarthCoords*)`, `CEarthCoords::NormalizeCoords()` | Menu/MapTools.cpp defines NormalizeCoords; MisSelection is 0x4b8b10's definer, MisTDC its only caller | MisSelection.h (CGeoPoint view removed: comment lines), MisSelection.cpp (`out->m_dX/m_fY/m_dZ`, `out->NormalizeCoords()`), MisTDC.cpp (declaration, `Selection_GetWorldPos(&pos)`); 0x4b8b10's decorated name changes to `?Selection_GetWorldPos@@YA_NPAVCEarthCoords@@@Z` in both objects |

Left from pb35's list: CMisLog/CNetLogFile::Clear (views with inline bodies), CMsgZoneReached, CGunTargeting::Update/Rotate/
IsMuted, SetTubesSpeed, SetDepthOffset, Destroy, ManDeckGun/ManFlakGun, the CGameObj/CPage67K/CGameI views, the font and
MenuFont views, GetSavePrompt, FindNearestEx's callback type, CCrewMsgHandler::HandleMessage, CTerrainSampler, the ICF folds.

**MisNet thunk bindings (not an alias, same pass).** A fresh MisNet compile emitted the 15 TMisNetMsg `??_E` thunks in the
order 70,73,6f,7d,76,7a,79,72,7c,71,74,75,78,77,7b; the committed annotation lines 126-140 (in the order of the compile before
the opt-in) made sh3match bind 11 of them to other classes' addresses while still reporting 260/260 (with the
pre-pb36 MisUnitsConfig.h restored the fresh order is the same, so this pass's header edits did not cause it; pb35 traced it to its
MISUNITS_ORDER opt-in). Lines 126-140 permuted
to the fresh order (each line keeps its address/jmp text); the fresh report's bindings then equal the old correct ones,
vftable_check on the fresh object: 0 mismatched slots.

## fableC4 pass (2026-11-15): the names an all-members link needs (Mission/, sh3commands/)

Found by linking every fullcheck-OK TU as a full member at once (sh3exe-link.md, fableC4 handover): a full member defines its
functions under its own names, so a caller (a blob or another full member) that uses another name for the same address is
unresolved (LNK2019). Rule applied: the definer's symbol wins; the parameter type is the one **both** bodies compile with (when
the caller pushes a float and the definer only stores or forwards the dword, the definer takes the float). Line counts kept.

| address | chosen | was | files |
|---|---|---|---|
| 0x4b49d0 | `void CSubTargeting::SetDepthOffset(float d)`, member `float m_n1c` | definer `SetMode(int)`; SubCmd passes the depth under the keel | Mission/MisTargeting.cpp, MisContacts.cpp (view) |
| 0x4b47b0 / 0x4b48c0 | `bool TargetWithDeckGun(sUnitContact*)` / `TargetWithAAGun` | SubCmd `void ManDeckGun(GameObject*)` / `ManFlakGun` | sh3commands SubCmd_decls.h, SubCmd.cpp (cast, result unused) |
| 0x4bbd20 | `CGunTargeting(sRuntimeInstance* boat)` | MisTargeting / MisContacts view `(SContactObject*)` | Mission/MisTargeting.cpp, MisContacts.cpp |
| 0x4b77d0 | `CTDC(CTubeSystem* tubes)` | MisTargeting / MisContacts view `CTDC(int)` | Mission/MisTargeting.cpp, MisContacts.cpp |
| 0x4bc2b0 | `void CGunTargeting::Update(float)` | definer `Update(int)`; with it `Aim(float)` and the gun control's `Fire(int, float)` (CrewAI's stations call `w->Fire(0, dt)`) | Mission/MisUnits.cpp, MisUnitsConfig.h |
| 0x4bbe40 | `void CGunTargeting::Order(float)` | definer `Order(int)`, SoundCmd `Rotate(float)` | Mission/MisUnits.cpp, MisUnitsConfig.h; sh3commands SoundCmd_decls.h, SoundCmd.cpp |
| 0x4b6d90 | `void CTDC::SetTubesSpeed(bool v, int tube)` | definer `(float, int)`; the tube system's `SetTubeSpeed(int, bool)` with it | Mission/MisTDC.cpp, MisEvTrigObj.h |
| 0x4bc000 | `int CGunTargeting::IsReloaded()` | SoundCmd `bool IsMuted()`. The definer sets eax (a `bool` body is 3 bytes shorter), SoundCmd's two callers test al: they read `(char)x->IsReloaded()` | sh3commands SoundCmd_decls.h, SoundCmd.cpp |

Measured and left: **0x4b6f80** (`CTargetPtr::~CTargetPtr` in MisTDC.cpp, `CTDC::Destroy()` in MisTargeting.cpp): calling the real
destructor from ~CSubTargeting, explicitly or through an inline `Destroy`, compiles to the same bytes but moves ~CSubTargeting
0x4b4c20 in MisTargeting's emission order (fullcheck), as fableC2 found for ~CMisSelection; the plain member stays.
**0x4b7a50 / 0x4b7e20** (`CLogbook::Clear` / `GetEntry` in Logging.cpp; `CMisLog::Clear` in MisUnits, `CNetLogFile::Clear` in
MisNet, `CCrewListL::Get` in PageLayout): three views of one class with different virtuals and inline bodies; needs the class
(and its vftable 0x5237a4) unified, not a rename. **0x471420** (`CReplayList::Get` in PageLoadInMission; `CChatLines::Get`,
`TNodeList<CUboatEquip>::GetAt` in SH3/Pages): agent A's files.

ALIAS 122 -> 113, 0 CONFLICT. Private sh3recheck over all TUs: 0 LOST / FAIL / MISBIND (MisNet's thunk bindings unchanged);
buildtus + fullcheck: no all-MATCH TU regressed.

**fableS1 pass (2026-11-15): 0x4b7e20 resolved on PageLayout's side.** `CCrewListL::Get` (SH3/Pages/PageLayout.cpp) was
a view of `CLogbook::GetEntry`: the units config's member at +0x27e8 is the log book (vftable, `m_nCount` +0x27ec = the
former `m_27ec`, `m_08` +0x27f0 = the former `m_27f0`). PageLayout now declares `CLogbook m_list` (SH3/GameShared.h's
class) and calls `(SCrewNodeL*)m_list.GetEntry(i)`; same sections in the same order, 36/36. An inline wrapper around
`((CLogbook*)this)->GetEntry(i)` is NOT code-neutral (FitCrewBar and Update47cad0 change). The 0x4b7a50 half
(`CLogbook::Clear` against the `CMisLog` / `CNetLogFile` views) still needs the class unified across game/ and Mission/
(fableC6's measurement). 0x4b6f80 unchanged (the real destructor moves ~CSubTargeting in the emission order).

## fableL8 pass (2026-11-17): three alias names of the exact-array link, and why the other thirteen are not renames

Rule as before: the definer's symbol wins; every caller byte-identical (only the relocation's name changes).

| address | chosen | was | files |
|---|---|---|---|
| 0x512570 | `int SubCmd::ExecuteCmd(int, int, int, int)` | CrewAI's view `void CCrewMsgHandler::HandleMessage(unsigned, int, int, int)` | Mission/CrewAI.cpp: a one-line view of `SubCmd` (line 16) and the cast in `CCrewTask::ForwardMessage` 0x4c1460. MisFight.h's `CCrewMsgHandler` stays as the type of `m_pHandler` (it is in `CCrewAI::Dispatch`'s decorated name) |
| 0x4b3270 | `FindNearestEx(.., bool (*accept)(sUnitContact*, void*))` | MisFight.h's view with `bool (*)(void*, void*)` (another symbol) | Mission/MisFight.h line 345; the three casts in CrewAI.cpp (DeckGunAim, AAGunAim, `CSpeedTask::Execute`) |
| 0x4b2e40 | `float sUnitContact::DistanceTo(CEarthCoords*)` | gameinfo's view `float SContact::Distance(void*)` | game/gameinfo_decls.h (the declaration moved from `SContact` to the header's `sUnitContact` view), game/gameinfo.cpp (CheckShipsInRange 0x4e1f00, CheckContactsInRange 0x4efd50) |

Measured on the way: **adding** the member declaration to `sUnitContact` without removing `SContact::Distance` flips the
order of gameinfo.cpp's four `??_E` adjustor thunks (a heap tie of the header); moving it (one declaration out, one in)
keeps it. Full recheck clean, MisNet's thunk batch did not move.

Left, with the reason each is not a rename:
* **`CFontBase::ComputeLines(.., unsigned short, ..)`** (MenuMovie, PageConsole, PageLayout, PageNetSync): with the
  definer's `unsigned int` every caller is 2 .. 3 bytes shorter (five functions, also with an explicit `(unsigned short)`
  cast at the call): the callers were compiled against a 16-bit parameter while font.cpp's body (MATCH) reads a
  32-bit one. Not a rename; the parameter's real type is open.
* **`MenuFontMetrics::GetTextWidth` / `MenuFont` ctor / `MenuFont::Load`**: menubase's `MenuFont` and game/font.h's
  `CFont` are one class, and DrawLib.dll's own import names it: `font::CFont` (`CDrawingText::SetFont(font::CFont*)`,
  DrawLib/DrawingObjects.h; NavMap.cpp already uses that name for the call). So neither spelling in the tree is the
  original's; unifying means `namespace font { class CFont }` in font.h and in every menu header that names the type
  (`MenuFont*` is in the decorated names of menubase's own functions), a rename across about 40 TUs with the known
  heap-tie risk. Not started.
* **`TNodeList<..>::GetAt` / `CChatLines::Get` / `Clear` / `CReplayList::Remove`, `??1SSaveDate`, `GetSavePrompt`**:
  fold twins. Each is a member some page object must *define* (a COMDAT that ICF folded into another object's
  identical copy), not a name for another object's function. The four list classes (`CReplayList`, `CChatLines`,
  `CMissionUnitList`, PageUboat's `TNodeList<T>`) have the same members with the same bodies: they are instances of
  one class template, whose members cl compiles behind the TU's text (which is why every user calls them out of line).
  The source fix is `TNodeList<CReplayEntry>` etc. in PageReplay.h / PageNetSession.h / PageSingleMission.h with the
  member bodies in the template (PageUboat.h's), so each user object emits its own instance; it changes the dead and
  live COMDAT sets of six page objects, three of them default full members (fold race). Not started.
* **`CTDC::Destroy`** (= `~CTargetPtr`): fableC4's measurement stands (the real destructor moves `~CSubTargeting`).
* **`g_CrewData` = `g_CrewRanges`** and **`g_CrewQuota`** (0x5fd6b4): `CCrewData` (SH3/CrewData.h) is a view the pages'
  codegen needs (reloads after stores through crew records), but it is not the object either: its own comment keeps
  the recruit pools 0x56f320 and the quota table as separate objects inside its range, and gameinfo.obj's layout
  (8-byte alignment of every object of 64 bytes or more, fableL3) says `g_crewSlotPos` 0x5fd6b0 starts an object while
  the quota view starts 4 bytes into it. A struct in gameinfo.cpp that satisfies both views does not exist; the fix
  is on the pages' side (PageBarracks / CareerUtils / CampaignUtils, with DIFF functions of other agents): their
  accesses rewritten on gameinfo's objects. Not started.
* **`SetSecondsUntilReport@CUnitGroupRT`** (MisNet, a call through SimData's import thunk 0x4d6862): needs
  `CUnitGroup` declared without `dllimport` in MisNet.cpp's view only; any header-level change in that TU moves its
  heap-tied thunk batch (measured again in this pass: one `#include` line, 13 bindings). Not started.

## fableL17 pass (2026-11-17): `g_CrewQuota` is gameinfo's `g_crewSlotPos`

| address | chosen | was | files |
|---|---|---|---|
| 0x5fd6b4 | a view of gameinfo.cpp's object `SSlotPos g_crewSlotPos[4][12]` (0x5fd6b0) from its first `.y` on: `#define g_CrewQuota ((CCrewQuota*)&g_crewSlotPos[0][0].y)` (FITTED: the original source presumably read `g_crewSlotPos[mode][k].y`) | `extern CCrewQuota g_CrewQuota[]`, a name no object defines | SH3/Pages/CareerUtils.cpp, CampaignUtils.cpp (lines 18-19), PageBarracks_ext.h (lines 61 / 199) |
| 0x5fd6b0 | `extern SSlotPos g_crewSlotPos[4][12]` in PageBarracks_ext.h (gameinfo's object) | a view into `g_CrewData` | PageBarracks_ext.h line 61 |

Measured on a private tree copy over all 169 TUs: CareerUtils.obj and CampaignUtils.obj are byte-identical in every
COMDAT (the relocation names `g_crewSlotPos` + 4 + n instead of `g_CrewQuota` + n); PageBarracks.obj: every MATCH
function identical (RefreshPage, OnClose, ResetAlpha name `g_crewSlotPos` instead of `g_CrewData` + 0x8ef90), the
DIFF `Message` 0x42f3e0 changes one register byte at +0x55fc (18237 differing bytes before and after). The quota
stays an object apart from `g_CrewData` for cl's alias analysis (PageBarracks_ext.h's note on UpdateCrewRanges
holds: it is a different symbol). Exact-array link: unresolved names 18 -> 17, one known-address name left.

Still open: `g_CrewData` = `g_CrewRanges` (the pages' struct view of gameinfo's separate arrays) and
`SetSecondsUntilReport@CUnitGroupRT`. For the second, read again: MisNet.obj names no other member of `CUnitGroup`
as an import and calls this one through the import library's thunk, so the original TU saw that member without
`dllimport` while SimData.h's class is `SIMDATA_API` as a whole; inside MisNet.cpp alone the decorated name
`?SetSecondsUntilReport@CUnitGroup@@QAEXN@Z` cannot be had without `dllimport` (the class is complete there
through MisUnitsConfig.h). It needs SimData.h's client view (not this scope's file).

## fableL18 pass (2026-11-17): `g_crewSkillsLoaded` is PageBarracks.cpp's own `g_547084`

| address | chosen | was | files |
|---|---|---|---|
| 0x547084 | the object PageBarracks.cpp defines on line 8, `int g_547084` (`.bss` offset 4 of the object); the page's name for it is a `#define g_crewSkillsLoaded g_547084` | `extern int g_crewSkillsLoaded`, a name no object defines, next to a defined and never used `g_547084` at the same address | SH3/Pages/PageBarracks.cpp line 10467 |

The definition keeps its name: the `.bss` order of the object is a hash of the names (cl-data-order.md), so renaming
the definition could move the other four. Measured: every COMDAT of PageBarracks.obj byte-identical, three
relocations of `CPageBarracks::Action` name `g_547084` instead; the data sections are unchanged. This was the
exact-array link's one name without an address.

## fableL19 pass (2026-11-18): `SetSecondsUntilReport` is SimData's `CUnitGroup` member, called by its real name

| address | chosen | was | files |
|---|---|---|---|
| 0x4d6862 (the import library's thunk) | `void CUnitGroup::SetSecondsUntilReport(double)`, SimData.h's own declaration | MisNet.cpp's view `CUnitGroupRT::SetSecondsUntilReport`, a name no object defines | Mission/MisNet.cpp line 528: the cast names `CUnitGroup` |

The two earlier records (fableL8, fableL17) said the name needs SimData.h's client view changed. It does not:
SimData.h's `SIMDATA_API` is empty for clients (the header's own note: sh3.exe calls every SimData function through
the import thunk), so `((CUnitGroup*)obj)->SetSecondsUntilReport(..)` already compiles to a call of the plain
decorated name, which the import library's thunk defines, exactly as CampaignRadioMessages.cpp's `SetReportTimer`
does. Measured on a private tree copy: every section of MisNet.obj is byte-identical and in the same order (the
heap-tied thunk batch included); one relocation of `CUnitsReportTimeISMsg::OnReceive` names the real symbol. The
view class `CUnitGroupRT` (lines 41-44) is unused and left in place: a declaration less redraws the thunk batch.
The exact-array link's last name at a known address without a definer is gone (16 -> 15 unresolved names, all 15
aliases); progress.py's ALIAS count 98 -> 97.

Also bound here: 0x4c4d80, the survivor of sh3.exe's 1-byte `ret` fold group, has an annotation in MisNet.cpp
(line 9; the binder takes `vf03@TObjectCreator<CUpdateLogicMsg, 0x6f>`, a referenced twin). `??1SSaveDate` and
`MenuGroup::OnClose` are names of that group; a hybrid link with MisNet as a whole member defines them through the
layout's `FULL_HOME_ALIASES` (docs/sh3exe-link.md, fableL19).

## fableL20 pass (2026-11-18): seven of the exact-array link's fifteen alias names (15 -> 8)

Two kinds. A *rename*: the caller names the definer's symbol (every caller byte-identical, one relocation name
changes). A *fold twin*: the image has no address for the member because ICF folded it into another object's
identical copy, so some object has to define it under its own name; it is defined where its class's other members
are, on one line, and the link folds it.

| address | chosen | was | files |
|---|---|---|---|
| 0x4b36b0 / 0x409660 | `CNetStream::ReadBytes` / `CNetStream::WriteString` (the definers' names: MisContacts.obj, Game.obj) through a two-member view `class CNetStream : public MsgNet::CMsgStream` that gameinfo.cpp's `CGameInfoStream` derives from | `CGameInfoStream::ReadBytes` / `WriteString`, names no object defines | game/gameinfo.cpp lines 5666, 5673-5674 (no function body touched; `Serialize`, `ReadString`, `SerializeString` name the other symbol; the four `??_E` thunks keep their order on the real tree) |
| 0x44c160 | `int GetMultiplayerValue(sVirtual*)` (PageGame.cpp), its result cast to the save prompt interface | PageNetSession.cpp's `ISavePrompt* GetSavePrompt(int)` | SH3/Pages/PageNetSession.cpp lines 93, 413, 518 |
| 0x4c4d80 (the 1-byte `ret` group) | `SSaveDate::~SSaveDate() {}` out of line in MapTools.cpp, behind the constructor | declared, defined nowhere (PageSaveInGame / PageReplay call it) | Menu/MapTools.cpp line 184 |
| 0x456f80 / 0x471420 | `CChatLines::Clear`, `CChatLines::Get` defined in PageNetSession.cpp (44 / 56 bytes, the sizes of the survivors) | declared, defined nowhere | SH3/Pages/PageNetSession.cpp lines 405, 455 |
| 0x456fb0 | `CReplayList::Remove` defined in PageLoadInMission.cpp behind `Get` (64 bytes) | declared, defined nowhere (PageLoadCareer / PageLoadInMission call it) | SH3/Pages/PageLoadInMission.cpp line 102 |

Measured: every COMDAT of the four objects byte-identical and in the same order but the new ones; the default relink
with the four probe objects 951 bytes / 13 groups before the real files were edited, and again after. The page
projects compile /Ob1, so a plain member defined in front of its caller is not expanded.

The eight left: `TNodeList<CUboatEquip / CUboatItem>::GetAt` (PageUboat.h's template declares `GetAt` without a
body beside an in-class `Get`; with `__declspec(noinline) T* GetAt(int i) { return Get(i); }` the two instances are
56 bytes each and the names resolve, **but the DIFF `CPageUboat::Message` grows by 16 bytes and five users move
behind the template block**: left to the structural pass that owns that function), `CTDC::Destroy` (= `~CTargetPtr`,
fableC4), the four font names (`MenuFont` / `MenuFontMetrics` / `ComputeLines(.., unsigned short, ..)`: one class
`font::CFont`, fableL8) and `g_CrewData` = `g_CrewRanges` (the pages' struct view of gameinfo's arrays; PageBarracks
has DIFF rows).

## fableL22 pass (2026-11-18): three of the four font names (exact-array aliases 6 -> 3, progress.py ALIAS 91 -> 88)

| address | chosen | was | files |
|---|---|---|---|
| 0x50de60 | `CFont::CFont(char *)` (font.cpp, the definer) | `MenuFont::MenuFont(char*)`, menuruntime.h's view, named only by `CMenuFontList::Add` | menubase/menumanagers.cpp |
| 0x50d9d0 | `CFontBase::IsLoaded()` (font.cpp) | `MenuFont::Load()`, same caller | menubase/menumanagers.cpp |
| 0x50e280 | `CFontBase::ComputeLines(float, float, float, float, char *, unsigned short, float, float)`: the type the four callers' views declare | `.., unsigned int flags, ..` in font.h / font.cpp | game/font.h, game/font.cpp |

* **menumanagers.cpp** includes `../game/font.h` (line 9, a blank line used) and `CMenuFontList::Add` news a
  `CFont` and asks `IsLoaded()` through two casts (lines 585-586; `m_fonts` stays `MenuFont**`, menuruntime.h is
  untouched). Measured on the tree copy: 66 sections, one differs (`Add`: byte-identical, its two relocations name
  `??0CFont@@QAE@PAD@Z` / `?IsLoaded@CFontBase@@QAE_NXZ`), COMDAT order unchanged, the undefined externals in the
  same order with the two names replaced. 36/37 as before (the DIFF `CMenuInput::Update` is not touched).
* **`ComputeLines`: the definer takes the callers' type.** With `unsigned short flags` font.cpp's function is
  byte-identical (675 bytes, same relocations) and its one caller in the object (`Render`, which passes its
  `unsigned int flags`) is byte-identical too, with the new name in one relocation. MenuMovie / PageConsole /
  PageLayout / PageNetSync, which declare the parameter `unsigned short` in their views because their call sites
  need it, now name the function font.obj defines. 20/20; anncheck's one "mismatch" is the changed text of the
  definition line the annotation binds.
* Neither object is a default full member. Default relink after the real edits: 951 bytes / 13 groups / 0 flipped.
* **Left (3).** `MenuFontMetrics::GetTextWidth(const char*, float)` (= `CFontBase::GetTextWidth(char*, float)`
  0x50ec20): the view class lives in menucontrols.h and is named by twelve objects, six of them default full
  members, while MenuMovie / PageConsole / PageLayout / PageNetSync / NavMap have local view classes that are
  already called `CFontBase`: renaming the shared view collides with them, so the fix is one shared font view
  header for all of them (not started; every default full member's symbol table changes, to be measured through
  the default relink first). `CTDC::Destroy` (= `~CTargetPtr`, fableC4's measurement stands) and `g_CrewData` =
  `g_CrewRanges` (PageBarracks / CareerUtils / CampaignUtils name the struct view in 61 places; a rewrite on
  gameinfo's objects changes alias-analysis-sensitive code in TUs with DIFF rows; not started).
