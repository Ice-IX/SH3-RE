# FITTED devices and unmatched functions

This page lists what is *not* plain, natural source in the reconstruction, and what does not yet
match:

* (a) functions that match only with the help of a FITTED device;
* (b) the 25 `sh3.exe` functions that are not byte-identical;
* (c) the link-level FITTED devices of the from-source `sh3.exe`;
* (d) the other images.

State of 2026-11-20. Sources: `re/archive/tools/data/pinned_matches/sh3exe.json`, the `FITTED` markers in
`src/`, the sh3match reports in `re/progress/` (not tracked), `re/progress/diff_classes.md` (not
tracked; summarised in (b)), `re/archive/docs/sh3exe-link.md`, `re/archive/layouts/sh3exe.py` and
`re/archive/tools/fullarray.py`.

## What FITTED means

**Names (since the cleanup's C1, 2026-12-08, SH3-Modernization):** a name, file name or view the reconstruction
chose, because the original's is not known, is marked **"our name"** / "ours" in the source (it was "FITTED name").
Names without that mark are attested (exports, RTTI, `__FILE__` strings, property and message names, the
original's text). The rest of this section is about the code-steering devices; the cleanup removes them
(docs/cleanup/CLEANUP_WORKPLAN.md).

A **FITTED** device is source (or a link option) that does not change what the program does. It
changes only a choice the compiler or linker makes among equivalent outputs: register colouring
order, the numbering of temporaries, the order of functions in an object, loop alignment, which
copy of a folded function survives. Some examples:

* a zero-trip loop that adds IL locals;
* an empty inline function that delays the emission of its callers;
* a by-reference read;
* a header included in a different place.

The project's rule is that a MATCH must come from believable source. Errors that cancel each other
are not allowed, and no `volatile` may be invented to make a function match. Every code-neutral
steering device is marked `// FITTED: <why>` in the source. The user decided on 2026-11-11 that
*large* devices are allowed, but each one must be listed in
`re/archive/tools/data/pinned_matches/<image>.json`, and `progress.py` reports those matches on a separate
line. An entry is removed when a natural form replaces it. The user also decided, on 2026-11-19,
that the remaining unmatched `sh3.exe` functions may use FITTED *length devices* (some of them
`volatile` locals) to reach the original's exact length. Those functions stay DIFF and are listed in
(b).

FITTED devices are evidence about the compiler, not about the original source. Each one stands for
some unknown property of the original source (an inline helper, a different statement order, a
header layout) that produced the same compiler decision.

## (a) Functions that match through a FITTED device

### Pinned matches (large devices)

These are the 12 entries of `re/archive/tools/data/pinned_matches/sh3exe.json`: 45,588 bytes of MATCH code.
No other image has a pinned-match list.

| address | function | source file | device | compiler decision it steers |
|---|---|---|---|---|
| 0x4e4940 | `SaveCareerSection` | game/gameinfo.cpp | `GI_SCS_PINS`: 24 zero-trip loops | The loops add IL locals, which sets c2's local / temporary numbering, and with it the register and operand-order picks (codegen-recipes item 92). |
| 0x4eb490 | `ReadCareerFile` | game/gameinfo.cpp | `GI_RCF_PINS`: 96 zero-trip loops | The same mechanism (item 92). |
| 0x41d7c0 | `CPageBarracks::UpdateOfficer` | SH3/Pages/PageBarracks.cpp | `PB_UO_PINS`: 19 zero-trip loops on the opening-brace line | The IL-local count. It matches for 15, 19, 23, ... loops (period 4) (item 94). |
| 0x41cdc0 | `CPageBarracks::ShowCrewDetails` | SH3/Pages/PageBarracks.cpp | `PB_SCD_PINS`: 28 zero-trip loops | The IL-local count; any count in the window 19..40+ works (item 94). |
| 0x49c270 | `CMapGrid::DrawLabels` (0x49c270) | Menu/MapGrid.cpp | `MG_DL_PINS`: 30 zero-trip loops | The IL-local count; windows 4..6, 15..22 and 25..40 work (item 94). |
| 0x465130 | `CPageUboatAces::FillList` | SH3/Pages/PageUboatAces.cpp | `UA_FL_PINS`: 64 zero-trip loops | The IL-local count; 59..104 works, except counts that are 2 mod 4 (item 94). |
| 0x46df70 | `CPageAcademy::StartExam` | SH3/Pages/PageAcademy.cpp | `PA_SE_PINS`: 27 zero-trip loops at the head of the equipment loop body | The IL-local count; only 27 works (item 94). |
| 0x4aa800 | `CMapRuler::OnClick` | Menu/MapTools.cpp | The search loop written as a first step plus a flag loop (`bool more`) | c2 threads the flag and merges the loop into the first step late. This gives sh3.exe's unaligned `jmp head` loop (item 182). No natural spelling was found. |
| 0x4e10e0 | `CGameInfo::ResetPatrolState` | game/gameinfo.cpp | The `m_reported` fill written as a dword + word copy from a local cleared by `memset` (`bool none[6]`) | The fill's zero becomes a colourer variable instead of a rotation temporary. This leaves the scratch-register cursor where sh3.exe has it (item 190). |
| 0x4602e0 | `CPageUboat::Message` | SH3/Pages/PageUboat.cpp | 620 dead locals (`int z0=0,..,z619=0;`) on the opening-brace line, plus a `MenuString()` inline helper in one `SetText` call | The locals set the optimizer-temporary numbering of the ten mark loops (their operand orders; the window is 588..650). The helper supplies one colourer priority unit at one site (c2-internals "A preference that needs a pending round"). |
| 0x4fb440 | `CGameInfo::Serialize` | game/gameinfo.cpp | `GiPadA` / `GiPadB`: 3,040 + 540 dead stores to one local in two `__forceinline` helpers | These IL tuples put c2's two inline cuts where sh3.exe has them (items 200 / 203 / 204). |
| 0x4c4490 | `CTargetTask::SelectAttackTarget` | Mission/CrewAI.cpp | In-TU inline COMDAT copies with the real bodies of `BearingTo`, `RelativeBearing`, `CEarthCoords::DistanceTo` and `AngleTo` (byte-identical to sh3.exe's out-of-line copies), placed before the function | c2 then knows that the callees do not keep `&pos`, so one load gets alias class 5 (no store edge). At link level the duplicates resolve to the first definer (see (c)). |

The "item" numbers refer to `re/archive/docs/codegen-recipes.md`.

### Smaller FITTED markers in sh3.exe source

The `sh3.exe` TUs have 522 `FITTED` markers that follow the annotation of **411 functions** (393
MATCH, 18 of the DIFF rows of (b)). Another 124 markers stand at file level in 61 TU files: in front
of the first annotated function, in TU headers, or in declarations. Headers carry more markers (the
whole `src/` tree has 1,839 lines that contain `FITTED`, all images together).

The table below groups these 411 functions by source file. It was built mechanically: each marker
line is assigned to the nearest preceding `// FUNCTION:` / `// STUB:` annotation in the same file.
"Device kinds" is a keyword classification of the marker texts. Read it as an index into the
source, not as a proof that a function needs its marker: some markers describe a neighbour, and
some note a device that is already retired. The common kinds are:

* **emission order**: an empty `inline` defined late in the TU, a dead reference, or a PCH set.
  These move the function's place in the object, not its bytes (`re/archive/docs/cl-emission-order.md`).
* **length device**: a code-neutral form that sets the code size or the loop alignment.
* **count device**: zero-trip loops or dead locals that set c2's IL numbering.
* **inline form**: `__forceinline` / `inline` / an in-TU copy of a helper.
* **frame/slot layout**: local placement for the frame packer's density ties.
* **register/temp**: a copy, reference or temporary that changes one colourer choice.
* **operand/statement order**: ordering only.
* **data/layout**: `extern` / placement of data for `.rdata` / `.data` order.

The full text of each marker is next to the code.

| source file | functions (MATCH / DIFF) | markers | device kinds (functions) | functions (address, name; D = not byte-identical) |
|---|---|---|---|---|
| Menu/Gui/Dials.cpp | 1 (1 / 0) | 1 | operand/statement order 1 | 0x4a2960 ~CGuiDials |
| Menu/ListModelCtl.cpp | 6 (6 / 0) | 7 | emission order 6, inline form 3, operand/statement order 3 | 0x4af6b0 ConfigObject; 0x4af700 AddLine; 0x4af900 SetLineText; 0x4afc00 OnReceive; 0x4afcc0 RemoveLine; 0x4afd70 Serialize |
| Menu/MapGrid.cpp | 5 (5 / 0) | 5 | other 4, count device 1, register/temp 1 | 0x49c1b0 DrawLabels_49c1b0; 0x49ca80 AppendSub_49ca80; 0x49cd30 AppendSub_49cd30; 0x49f980 GetName; 0x4a0e60 Draw |
| Menu/MapTools.cpp | 3 (3 / 0) | 3 | frame/slot layout 2, other 1 | 0x4aa800 OnClick; 0x4aaa30 Cancel; 0x4ad050 Draw |
| Menu/MenuCtlFactory.cpp | 1 (1 / 0) | 1 | register/temp 1 | 0x496c40 CreateMenuTitle |
| Menu/NavMap.cpp | 4 (3 / 1) | 6 | frame/slot layout 2, other 2, length device 1 | 0x4a4ef0 DrawCoarseGrid; 0x4a61a0 DrawShape; 0x4a7120 Project; 0x4a7190 DrawAttackView (D) |
| Menu/PageLoading.cpp | 1 (1 / 0) | 1 | other 1 | 0x493ce0 Start |
| Menu/PeriscopeView.cpp | 11 (11 / 0) | 11 | emission order 8, inline form 7, other 2, data/layout 1, operand/statement order 1 | 0x4b0eb0 ResetAlpha; 0x4b1000 UpdateDisplay; 0x4b1970 CanZoomOut; 0x4b1ff0 Draw; 0x4b20e0 CPeriscopeKeys; 0x4b2120 Action; 0x4b2340 Draw; 0x4b23e0 IsActive; 0x4b2430 Action; 0x4b25b0 Update; 0x4b2630 DrawZoom |
| Menu/RadioReports.cpp | 1 (1 / 0) | 1 | inline form 1, register/temp 1 | 0x491f00 TVector resize (template) |
| Menu/SaveMsgs.cpp | 8 (8 / 0) | 11 | emission order 7, inline form 6, operand/statement order 1, other 1 | 0x495990 TObjectCreator scalar deleting dtor (template); 0x4959d0 CSaveGameDataMsg; 0x495a50 CSaveDifficultySettingsMsg; 0x495ad0 CSaveAIOfficersSettingsMsg; 0x495b80 SaveMessages; 0x495d10 Serialize; 0x495db0 Serialize; 0x495e70 Serialize |
| Menu/SoundSM.cpp | 1 (1 / 0) | 1 | other 1 | 0x494a70 CSoundSMRegister |
| Mission/CampaignRadioMessages.cpp | 3 (3 / 0) | 3 | operand/statement order 2, other 1, inline form 1, emission order 1 | 0x4c87d0 Seek; 0x4c9280 ReportRandomGroup; 0x4c9550 UpdateRadioReports |
| Mission/ContactSettings.cpp | 2 (2 / 0) | 6 | inline form 2 | 0x4c0090 Load; 0x4c0370 GetSpeedClass |
| Mission/CrewAI.cpp | 11 (11 / 0) | 16 | other 6, operand/statement order 2, inline form 2, frame/slot layout 1 | 0x4c1480 CanAttack; 0x4c1700 Start; 0x4c18f0 AAGunStop; 0x4c1990 ComputeDeckGunAim; 0x4c2200 CGunCrewTask; 0x4c2310 CheckGunTarget; 0x4c2740 Turn; 0x4c2840 FollowCourse; 0x4c3c40 Execute; 0x4c4490 SelectAttackTarget; 0x51ca60 _$E2 |
| Mission/Logging.cpp | 2 (2 / 0) | 2 | data/layout 1, register/temp 1 | 0x4b7a50 Clear; 0x4b7a80 Load |
| Mission/MisContacts.cpp | 8 (8 / 0) | 9 | other 5, emission order 3, operand/statement order 3 | 0x4b2710 GetCreator (template); 0x4b2720 GetName (template); 0x4b2730 Init; 0x4b2c70 GetObjectType; 0x4b2cf0 sUnitContact; 0x4b3350 CreateObject (template); 0x4b36b0 ReadBytes; 0x4b3c10 Serialize |
| Mission/MisFight.cpp | 1 (1 / 0) | 5 | inline form 1 | 0x4bee10 UpdateAirStrikeOdds |
| Mission/MisNet.cpp | 26 (26 / 0) | 36 | emission order 26, inline form 22, operand/statement order 3, register/temp 1 | 0x4c4bd0 Init; 0x4c4c00 GetInterface; 0x4c4c20 ConfigObject; 0x4c4c90 NetSwap64; 0x4c4d80 vf03 (template); 0x4c5690 Serialize; 0x4c56d0 Serialize; 0x4c5720 Serialize; 0x4c5750 Init; 0x4c57e0 OnReceive; 0x4c5970 OnSend; 0x4c5ae0 OnReceive; 0x4c5b50 OnReceive; 0x4c5b80 OnReceive; 0x4c5bd0 OnUnitSpawned; 0x4c6820 Init; 0x4c6880 Serialize; 0x4c6cd0 Serialize; 0x4c6ec0 Serialize; 0x4c7090 Serialize; 0x4c7330 Serialize; 0x4c7410 Serialize; 0x4c74e0 Serialize; 0x4c7530 HandleMessage; 0x4c78e0 InstantSave; 0x51cc30 _$E44 |
| Mission/MisSelection.cpp | 5 (5 / 0) | 6 | other 3, emission order 2, operand/statement order 2 | 0x4b8600 SelTarget; 0x4b8880 GetPart; 0x4b88b0 SelEntry scalar deleting dtor; 0x4b8920 Update; 0x4b8b10 Selection_GetWorldPos |
| Mission/MisTDC.cpp | 3 (3 / 0) | 3 | other 2, register/temp 1 | 0x4b6ff0 SelectTube; 0x4b71e0 SetTubeMask; 0x4b7600 Observe |
| Mission/MisTargeting.cpp | 1 (1 / 0) | 1 | other 1 | 0x4b4bd0 CSubTargeting |
| Mission/MisUnits.cpp | 4 (4 / 0) | 4 | emission order 3, operand/statement order 3, other 1 | 0x4b9e20 ApplyGroupLeader; 0x4ba6e0 ReleaseGroup; 0x4bc120 UpdateTarget; 0x4bc2b0 Update |
| Mission/MissionGenerator.cpp | 4 (3 / 1) | 4 | frame/slot layout 2, register/temp 1, other 1, length device 1 | 0x4bc480 GetMapSquare; 0x4bc5f0 GetStartTime; 0x4bc9f0 PlaceNear; 0x4bdc30 PickTargetGroup (D) |
| Mission/SM_Mission.cpp | 2 (2 / 0) | 2 | frame/slot layout 2 | 0x4c9c60 FindContactInSector; 0x4c9e90 Execute |
| SH3/Game.cpp | 7 (6 / 1) | 7 | data/layout 2, frame/slot layout 2, other 1, register/temp 1, emission order 1, inline form 1 | 0x402de0 SaveScrollOrigins; 0x402e20 LoadFonts; 0x404480 HandleEscape; 0x4047b0 LoadMenus (D); 0x406f10 ReturnToGame; 0x408620 IsKindOf; 0x4096f0 ReadString |
| SH3/Pages/CareerUtils.cpp | 6 (5 / 1) | 7 | other 4, register/temp 1, length device 1, frame/slot layout 1 | 0x43df60 FindCrewSlotForQual; 0x43ea60 MarkPromotions; 0x43ebb0 InitQualificationFlags; 0x4412d0 UpdateCareerStatus; 0x442a80 UpdateCareerDate (D); 0x443250 UpdateFlotillaBase |
| SH3/Pages/GroupComStatus.cpp | 1 (1 / 0) | 1 | frame/slot layout 1 | 0x48d3e0 Action |
| SH3/Pages/MenuUtils.cpp | 1 (1 / 0) | 1 | other 1 | 0x447960 SplitDegrees |
| SH3/Pages/NetSettings.cpp | 1 (1 / 0) | 1 | other 1 | 0x409a40 Broadcast |
| SH3/Pages/PageAcademy.cpp | 3 (3 / 0) | 5 | emission order 2, inline form 2, count device 1, register/temp 1 | 0x46df30 scalar deleting dtor; 0x46df70 StartExam; 0x46ec10 ResetAlpha |
| SH3/Pages/PageAttackMap.cpp | 1 (1 / 0) | 1 | emission order 1 | 0x474490 UpdateMarker |
| SH3/Pages/PageAudioSettings.cpp | 1 (1 / 0) | 1 | emission order 1, inline form 1 | 0x453f80 Refresh |
| SH3/Pages/PageBarracks.cpp | 23 (17 / 6) | 38 | other 8, frame/slot layout 5, data/layout 4, length device 4, inline form 3, emission order 3, unroll 2, count device 2, register/temp 2, operand/statement order 1 | 0x412bd0 BuildNamePool; 0x413800 ResetPoolList; 0x413890 BuildCrewPage; 0x414450 BuildQualPage (D); 0x41cb90 ResetCrewView; 0x41d4a0 ShowPoolRange (D); 0x41dbe0 FormatHours; 0x41e6f0 vector deleting dtor; 0x41ed70 ShowCrewPage (D); 0x41fee0 CPageBarracks; 0x428b00 BalanceGive; 0x428eb0 BalanceTake; 0x429e20 TrainOfficer; 0x42a130 TrainItem; 0x42ad00 TryPromote (D); 0x42b060 Serialize; 0x42d6e0 DropCrew; 0x42f3e0 Message (D); 0x435a20 TrainSkill; 0x435b30 UpdateCrew; 0x439860 ResetAlpha; 0x43a2d0 Action (D); 0x43c010 SaveScrollOrigin |
| SH3/Pages/PageBinocular.cpp | 1 (1 / 0) | 1 | inline form 1, operand/statement order 1 | 0x475d00 Draw |
| SH3/Pages/PageCampaign.cpp | 1 (1 / 0) | 2 | emission order 1, inline form 1 | 0x46c550 NewPatrol |
| SH3/Pages/PageCareerMenu.cpp | 3 (3 / 0) | 5 | emission order 3, operand/statement order 2, inline form 1 | 0x4516c0 ResetAlpha; 0x451970 Refresh; 0x451a00 Action |
| SH3/Pages/PageComMain.cpp | 5 (5 / 0) | 5 | emission order 2, operand/statement order 2, other 2, inline form 1 | 0x488330 ResetAlpha; 0x488560 scalar deleting dtor; 0x4885a0 Refresh; 0x488e90 Action; 0x48ade0 CStringT ctor (template) |
| SH3/Pages/PageDeckgun.cpp | 1 (1 / 0) | 1 | emission order 1, inline form 1 | 0x477e20 Action |
| SH3/Pages/PageEffects.cpp | 1 (1 / 0) | 2 | register/temp 1 | 0x46c160 OnEvent |
| SH3/Pages/PageExterior.cpp | 1 (1 / 0) | 1 | inline form 1, operand/statement order 1 | 0x475430 Draw |
| SH3/Pages/PageFinal.cpp | 1 (1 / 0) | 1 | register/temp 1 | 0x455f60 ResetAlpha |
| SH3/Pages/PageGame.cpp | 1 (1 / 0) | 1 | inline form 1, operand/statement order 1 | 0x44c1c0 CChildSweeper scalar deleting dtor |
| SH3/Pages/PageHelp.cpp | 1 (1 / 0) | 1 | emission order 1 | 0x473700 LoadHelp |
| SH3/Pages/PageInterior.cpp | 4 (4 / 0) | 4 | operand/statement order 3, emission order 1, inline form 1 | 0x474a90 scalar deleting dtor; 0x474ad0 PickUnit; 0x474d00 OnRightClick; 0x474ff0 Draw |
| SH3/Pages/PageLayout.cpp | 19 (19 / 0) | 20 | emission order 18, inline form 17, operand/statement order 1, other 1 | 0x47b0c0 ShowLayoutItem; 0x47b190 IsCrewBarShown; 0x47c130 UpdateCursor; 0x47c250 OnScrollButton; 0x47c380 Update47c380; 0x47c670 Update47c670; 0x47cad0 Update47cad0; 0x47ce20 Update47ce20; 0x47d020 CloseCrewMenu; 0x47d0c0 ShowHint; 0x47d160 UpdateClock; 0x47d260 scalar deleting dtor; 0x47d2b0 OnOpen; 0x47d450 ResetAlpha; 0x47d5b0 Refresh; 0x47d670 Action; 0x47d750 OnLayoutButton; 0x47db50 OpenCrewMenu; 0x47dd10 Message |
| SH3/Pages/PageLoadCareer.cpp | 2 (0 / 2) | 3 | register/temp 2, length device 1 | 0x4693e0 FillList (D); 0x46a400 Message (D) |
| SH3/Pages/PageMissionOrder.cpp | 5 (5 / 0) | 5 | other 5 | 0x4769e0 AddOrdersLogEntry; 0x476a80 DrawOrders; 0x476ea0 DrawObjectives; 0x477140 DrawObjectiveStates; 0x477460 Draw |
| SH3/Pages/PageMuseum.cpp | 3 (3 / 0) | 3 | other 2, inline form 1, register/temp 1 | 0x467480 LoadSides; 0x467a70 SelectClass; 0x468360 ~CPageMuseum |
| SH3/Pages/PageNavigationMap.cpp | 1 (1 / 0) | 1 | inline form 1, operand/statement order 1 | 0x473ec0 Action |
| SH3/Pages/PageNetLobby.cpp | 1 (1 / 0) | 1 | other 1 | 0x481420 OnNetEvent |
| SH3/Pages/PageNetMain.cpp | 1 (1 / 0) | 1 | inline form 1 | 0x480f10 scalar deleting dtor |
| SH3/Pages/PageNetResults.cpp | 1 (1 / 0) | 1 | other 1 | 0x48d6c0 IsEnemySide |
| SH3/Pages/PageNetSession.cpp | 23 (23 / 0) | 29 | emission order 19, operand/statement order 17, other 2, register/temp 2, inline form 2 | 0x482460 CListBinder; 0x482560 GetInterface; 0x4825b0 TNetSessMsg vector deleting dtor (template); 0x4825c0 GetSelText; 0x4825e0 Action; 0x482620 CPageNetSession; 0x482700 RemapText; 0x4827c0 UpdateInfo; 0x482910 Refresh; 0x482a50 OnNetEvent; 0x482b10 StartGame; 0x482ec0 CGameSettingsMessage; 0x482f10 SendSettings; 0x4830a0 HandleMessage; 0x483280 CreateObject (template); 0x4832d0 ResetAlpha; 0x4836d0 Serialize; 0x4838d0 ReadShort; 0x483910 Message; 0x483cf0 Action; 0x4850d0 FormatRow; 0x485160 SaveScrollOrigin; 0x485400 scalar deleting dtor |
| SH3/Pages/PageNetSessionSettings.cpp | 1 (1 / 0) | 1 | inline form 1, register/temp 1 | 0x486fe0 scalar deleting dtor |
| SH3/Pages/PageNetSync.cpp | 12 (12 / 0) | 13 | emission order 11, operand/statement order 10, other 1, inline form 1 | 0x4855b0 Clear; 0x4856b0 WriteBytes; 0x485700 CPNSTextMessage scalar deleting dtor; 0x485910 ResetAlpha; 0x485c40 IsOutOfRangeA; 0x485cb0 IsOutOfRangeB; 0x485df0 Message; 0x485ec0 Action; 0x4861f0 RemoveLine; 0x486270 HandleMessage; 0x486390 ReadStr; 0x4863e0 Serialize |
| SH3/Pages/PageRadioMessages.cpp | 1 (1 / 0) | 1 | emission order 1, operand/statement order 1 | 0x477a70 Action |
| SH3/Pages/PageRecognitionManual.cpp | 12 (12 / 0) | 14 | emission order 10, inline form 10, register/temp 1, other 1 | 0x4798d0 LoadClasses; 0x479bc0 DrawScale; 0x479eb0 ShowClass; 0x47a1f0 FirstUnit; 0x47a2e0 LastUnit; 0x47a420 NextUnit; 0x47a560 PrevUnit; 0x47a690 scalar deleting dtor; 0x47a6e0 Draw; 0x47a7e0 StepClass; 0x47a880 ShowContact; 0x47aa80 Message |
| SH3/Pages/PageReplay.cpp | 1 (1 / 0) | 1 | emission order 1 | 0x470d90 Refresh |
| SH3/Pages/PageSaveInGame.cpp | 1 (1 / 0) | 1 | emission order 1, inline form 1 | 0x46fb70 FindSave |
| SH3/Pages/PageSetPlayerName.cpp | 1 (1 / 0) | 1 | data/layout 1, register/temp 1 | 0x4529c0 GetItem |
| SH3/Pages/PageShell.cpp | 1 (1 / 0) | 1 | length device 1, frame/slot layout 1 | 0x4109f0 LoadLayout |
| SH3/Pages/PageSingleMission.cpp | 1 (1 / 0) | 1 | emission order 1, inline form 1 | 0x4547b0 scalar deleting dtor |
| SH3/Pages/PageStatus.cpp | 1 (1 / 0) | 2 | other 1 | 0x480760 Close |
| SH3/Pages/PageTorpedo.cpp | 4 (3 / 1) | 8 | length device 2, frame/slot layout 2, operand/statement order 2, unroll 1, register/temp 1 | 0x40bba0 LoadLayout; 0x40ddf0 HideButtons; 0x40de40 Action; 0x40e610 Message (D) |
| SH3/Pages/PageTransfer.cpp | 1 (0 / 1) | 1 | length device 1 | 0x4664f0 Message (D) |
| SH3/Pages/PageUboat.cpp | 7 (6 / 1) | 8 | other 2, length device 2, count device 2, frame/slot layout 1, operand/statement order 1, register/temp 1 | 0x459410 LoadGunPicture; 0x45a7d0 ShowTorpedo; 0x45ccc0 FillGunLists (D); 0x45d8b0 LoadEquipPictures; 0x45e6a0 SetupBoat; 0x45f880 SwitchCampaign; 0x4602e0 Message |
| SH3/Pages/PageUboatAces.cpp | 2 (2 / 0) | 2 | count device 1, register/temp 1, emission order 1, inline form 1 | 0x4650f0 scalar deleting dtor; 0x465130 FillList |
| Sensors/Sensors.cpp | 1 (1 / 0) | 1 | emission order 1, operand/statement order 1 | 0x519a10 Action |
| game/GameInfoSensor.cpp | 8 (8 / 0) | 9 | emission order 7, inline form 7, other 1 | 0x500c40 Init; 0x501200 CGameInfoTorpedo; 0x501250 CGameInfoTorpedo; 0x5012a0 ~CGameInfoTorpedo; 0x501330 Insert; 0x5014a0 Action; 0x501590 AttachToTarget; 0x5016a0 Serialize |
| game/Locations.cpp | 2 (2 / 0) | 2 | emission order 1, operand/statement order 1, other 1 | 0x50d390 Clear; 0x50d420 Load |
| game/MineFields.cpp | 7 (7 / 0) | 9 | emission order 5, operand/statement order 4, other 2, inline form 1 | 0x50b740 Place; 0x50c2b0 Clear; 0x50c320 Clear; 0x50c390 AddLine; 0x50c6c0 Load; 0x50cb00 Load; 0x50cd00 CNets |
| game/Sea.cpp | 2 (2 / 0) | 2 | register/temp 1, operand/statement order 1 | 0x504800 Gauss; 0x504b30 Update |
| game/SeaFFT.cpp | 1 (0 / 1) | 1 | length device 1, count device 1 | 0x505710 SeaFFT (D) |
| game/SeaFoam.cpp | 1 (1 / 0) | 4 | other 1 | 0x505240 Update |
| game/SunHalo.cpp | 3 (3 / 0) | 4 | other 2, emission order 1, operand/statement order 1 | 0x503920 sOcclusionQuery scalar deleting dtor; 0x503940 Render; 0x503ce0 Update |
| game/TerUtils.cpp | 3 (2 / 1) | 3 | register/temp 1, count device 1, operand/statement order 1, length device 1 | 0x5070f0 BezierPatch; 0x5074b0 AddPolarIce; 0x507670 UpsampleHeights (D) |
| game/Terrain.cpp | 9 (9 / 0) | 13 | emission order 7, operand/statement order 5, inline form 2, frame/slot layout 1, other 1 | 0x508920 UpdateNormals; 0x509230 CTerrainSector; 0x5096c0 CLocationRef scalar deleting dtor; 0x509770 ~CTerrain; 0x509870 Clear; 0x5098f0 CreateSectors; 0x509990 find (template); 0x50a1d0 EditLocations; 0x50a9c0 Update |
| game/WaterObject.cpp | 1 (1 / 0) | 1 | register/temp 1, operand/statement order 1 | 0x501870 CWaterObject |
| game/font.cpp | 4 (4 / 0) | 4 | other 2, emission order 2, operand/statement order 2 | 0x50d9d0 IsLoaded; 0x50dd30 Prev; 0x50de30 CFont scalar deleting dtor; 0x50dec0 Reload |
| game/gameinfo.cpp | 17 (17 / 0) | 25 | other 7, register/temp 3, data/layout 2, frame/slot layout 2, count device 2, operand/statement order 1, length device 1, inline form 1, unroll 1 | 0x4e10e0 ResetPatrolState; 0x4e3290 EvolvePlayerRank; 0x4e3a30 LoadCrewHeads; 0x4e3fb0 LoadMission; 0x4e41f0 CGameInfoMsg; 0x4e45b0 vector deleting dtor; 0x4e4940 SaveCareerSection; 0x4e86a0 PlayerAwardMedals; 0x4e8e90 ReadCareerSectionFile; 0x4eb490 ReadCareerFile; 0x4ef450 LoadCrewConfig; 0x4efd50 CheckContactsInRange; 0x4f0920 LoadCareerList; 0x4f0c60 Init; 0x4fa9f0 UpdateReports; 0x4fb150 CheckDepthReports; 0x4fb440 Serialize |
| game/scene.cpp | 7 (7 / 0) | 9 | inline form 3, other 3, emission order 1, register/temp 1, operand/statement order 1 | 0x4d7780 Load; 0x4d77c0 LoadQuiet; 0x4d7fe0 LoadScene; 0x4d8a00 LoadMuseumScene; 0x4d90f0 DrawMuseum; 0x4d9eb0 Message; 0x4da190 Answer |
| menubase/menubase.cpp | 7 (7 / 0) | 8 | other 6, operand/statement order 1 | 0x4caf10 MenuTexName; 0x4cb480 MoveTo; 0x4cba40 DrawFrame; 0x4cc5d0 Free; 0x4cc640 Action; 0x4cc810 SetAnimation; 0x4cc920 MenuItem |
| menubase/menucontrols.cpp | 19 (19 / 0) | 21 | emission order 9, other 7, inline form 6, operand/statement order 6, frame/slot layout 1, register/temp 1 | 0x4cce80 LinkMenuItemsH; 0x4ccee0 LinkMenuItemsV; 0x4ce660 SaveScrollOrigin; 0x4d3920 SetType; 0x4d3eb0 Draw; 0x4d4300 SetSelection; 0x4d4400 Place; 0x4d4540 Layout; 0x4d4630 MenuControl; 0x4d46e0 MenuControl; 0x4d5010 MenuButton; 0x4d5250 MenuCheckBox; 0x4d5570 MenuSlider; 0x4d5960 MenuListBox; 0x4d5bb0 MenuListBox; 0x4d6220 UpdateMenuTooltip; 0x4d6350 Action; 0x4d6580 CMenuRuntimeClass; 0x4d6620 Find |
| menubase/menumanagers.cpp | 2 (1 / 1) | 4 | operand/statement order 1, length device 1, frame/slot layout 1 | 0x4ca120 UpdateMouse; 0x4cac30 Update (D) |
| sh3commands/InOutCmd/AI_SM_Actions.cpp | 11 (11 / 0) | 15 | emission order 11, inline form 11 | 0x516b20 Report; 0x516be0 Execute; 0x516c90 PopOrder; 0x516ee0 PeekOrder; 0x517130 CAIActionRegister; 0x5172c0 Execute; 0x5172f0 Execute; 0x5173b0 Execute; 0x517400 Execute; 0x517450 Execute; 0x51cf60 _$E2 |
| sh3commands/InOutCmd/CameraCmd.cpp | 3 (3 / 0) | 4 | emission order 2, operand/statement order 2, register/temp 1 | 0x514d40 IsViewLocked; 0x515030 SelectTarget; 0x51cf20 _$E2 |
| sh3commands/InOutCmd/KeyCmd.cpp | 3 (3 / 0) | 5 | emission order 3, operand/statement order 3 | 0x516210 LoadConfig; 0x516510 Update; 0x51cf40 _$E2 |
| sh3commands/InOutCmd/MenuCmd.cpp | 4 (4 / 0) | 5 | emission order 3, operand/statement order 3, other 1 | 0x50fbf0 Stop; 0x50fd20 CloseEventCam; 0x50fef0 HandleCommand; 0x5107b0 scalar deleting dtor |
| sh3commands/InOutCmd/MisCmd.cpp | 1 (1 / 0) | 1 | emission order 1, inline form 1 | 0x514590 Execute |
| sh3commands/InOutCmd/SoundCmd.cpp | 1 (1 / 0) | 1 | other 1 | 0x5147e0 Update |
| sh3commands/InOutCmd/SubCmd.cpp | 12 (12 / 0) | 18 | emission order 10, operand/statement order 10, other 1, register/temp 1, inline form 1 | 0x510e40 GetCrewMask; 0x510fd0 Reset; 0x5110c0 ShowMessage; 0x5111a0 ShowMessageText; 0x511270 ShowMessage2f; 0x511310 ShowMessageValue; 0x511380 SelectGunCompartment; 0x5115c0 GetRouteInfo; 0x511ba0 FireTorpedo; 0x512570 ExecuteCmd; 0x513980 Execute; 0x51cef0 _$E2 |
| sh3commands/InOutCmd/VoiceCmd.cpp | 1 (1 / 0) | 1 | emission order 1, operand/statement order 1 | 0x515f90 Init |
| sh3commands/SH3Commands.cpp | 2 (2 / 0) | 3 | emission order 1, other 1 | 0x50f660 PopContext; 0x50fa50 SH3Commands |

The mechanical assignment has one visible slip. Because of the order of the comment lines in
MapGrid.cpp, the pinned `MG_DL_PINS` device of `DrawLabels` 0x49c270 is counted under its
neighbour 0x49c1b0. The same can happen elsewhere.

**Per-TU options that are FITTED.** Some `build.json` files hold FITTED per-TU options, mostly
per-TU precompiled-header sets (`tu_options` ... `"pch"`). For example SH3's
`PageAudioSettings`, `PageTDC`, `PageCaptainLog`, `PageFore`, `MenuMovie`, `PageShell` and
`PageTransfer` use them. Under `/Yu` a PCH's inline functions get their IL at the end of the TU,
which moves the end-phase functions (for example `??_G` deleting destructors) to sh3.exe's place in
the object. The code of every function is unchanged. These are emission-order devices, so they act
on the link layout and not on any function's bytes.

## (b) The 25 sh3.exe functions that are not byte-identical

All 25 are **DIFF** in sh3match, and all 25 have **exactly the original's length**. Each was checked
for the same behaviour by the size-func passes of 2026-11-19 (opus-sizefunc1..4) and the
sonnet-<address> oracle passes. The method, for every row:

1. The original's exact size is the slot up to the next annotated function minus the trailing
   `0xCC` padding, with jump and index tables included.
2. The compiled object, with relocations resolved, is compared with sh3.exe's bytes as register- and
   frame-agnostic token streams: calls in order with their targets, every global or field access with
   width and read/write role, immediates, string and float literals, conditional-jump count, and
   `ret` forms.
3. At every token difference the two listings are read side by side.

In the table, "length device" means a FITTED code-neutral form that was applied only to reach the
exact length (a `volatile` counter, a re-ordered independent store, an equivalent unsigned range
test). Each such form comes with an equivalence argument in the record.

Byte columns: **sh3match** is the report's `byte_diffs` (current tree, unlinked object). **from
source** is the number of non-address bytes that differ inside the function in the from-source
`sh3.exe` (`build/fromsource2/compare.json`). The from-source column sums to 49,446 bytes.

| address | function | source file | size | sh3match | from source | what differs | functionality check |
|---|---|---|---|---|---|---|---|
| 0x4047b0 | `CGame::LoadMenus` | SH3/Game.cpp | 5,028 | 2,712 | 3,238 | `this + 0x670` formed with `add` instead of `lea`; one reload of a zero / ini field fewer; frame (76 against 74 accesses); registers (`this` in ebx, ini in edi in sh3.exe). Length reached with a FITTED re-definition of the ini pointer at the group-loop latch. | Calls 173 = 173 in the same order; stores and immediates equal; the string-literal rows that differ are naming only (same addresses pushed). |
| 0x40e610 | `CPageTorpedo::Message` | SH3/Pages/PageTorpedo.cpp | 6,640 | 4,142 | 4,366 | Block placement / cross-jumping of the merged tube-swap tails (rel8 against rel32 jumps). Length device: one three-line swap reads the other side first (same final values, including h == k). | Token multisets fully equal; calls 100 = 100 in the same order. |
| 0x4119a0 | `CPageShell::Action` | SH3/Pages/PageShell.cpp | 2,996 | 15 | 15 | One register choice in the last loop. The IL oracle names it: forcing the second popped node of `j` to edx (`col:5:edx:1`) gives a MATCH, so it is one colourer decision caused by the ternary temporary's colour in the first round. | Token multisets fully equal; calls equal. Three oracle rounds (sonnet-4119a0 a..c), no source form found. |
| 0x414450 | `CPageBarracks::BuildQualPage` | SH3/Pages/PageBarracks.cpp | 8,960 | 2,229 | 2,494 | Structure at equal size: frame and scratch-register choices; string bytes addressed as `literal + n` (naming); `[x*4 + 0x2c10]` against `lea` + `[x]`. | Calls 224 = 224 equal. |
| 0x41d4a0 | `CPageBarracks::ShowPoolRange` | SH3/Pages/PageBarracks.cpp | 798 | 661 | 669 | Register and frame allocation (`this` in ebx, `a` in edi, frame 0x18 against 0x14). Three FITTED length devices: `on = i < n` hoisted; one independent store moved behind the j loop; `on & (grade >= 3)` instead of `grade < 3 ? 0 : on`. | Equivalence proved per device (`on` is 0/1; the moved store writes another object that the loop does not touch). Same calls (MoveTo), stores, constants (32.0, 40.0, 0.0, 9, 3, 6, the record offsets). |
| 0x41ed70 | `CPageBarracks::ShowCrewPage` | SH3/Pages/PageBarracks.cpp | 4,341 | 2,719 | 3,390 | Length devices: `int full` instead of `bool full` (dword slot against byte slot); one if-chain as a single ternary assignment (one store through eax instead of an immediate per arm). The rest is register / frame allocation. | Listings side by side; calls 265 = 265 in the same order; same constants and name-table pushes; the two compares in the same order. |
| 0x426010 | `CPageBarracks::MoveToCareer` | SH3/Pages/PageBarracks.cpp | 747 | 284 | 326 | `g_Crew[k]` (`imul 0xe4`) computed 8 times against 10 (CSE, same addresses); `high` kept in bl in sh3.exe. | Calls 10 = 10 equal. |
| 0x42ad00 | `CPageBarracks::TryPromote` | SH3/Pages/PageBarracks.cpp | 410 | 50 | 50 | `this` / record pointer in edi / ebx exchanged. Length device: the `all` loop's bound read through `int* volatile plast`, as sh3.exe spills `&ranges[cat].last`. | Token multisets fully equal (calls, the bound read at entry and per iteration, stores, float constants, jcc); call sequence equal. |
| 0x42f3e0 | `CPageBarracks::Message` | SH3/Pages/PageBarracks.cpp | 24,352 | 17,125 | 20,233 | Spread over the function: one pointer that sh3.exe keeps in edi (the oracle force `col:11171:edi` gives the right size), so it is register allocation, frame, address forms (`g_Crew + k*0xe4` as `lea` against an immediate) and cached 0 / -1 constants. One `ResetCrewIcons` tail is shared by cross-jumping in sh3.exe and duplicated in ours (block placement only). Length devices: two `(unsigned)x < N` range tests instead of `x >= 0 && x < N`. | Calls in the same order; every path makes exactly one ResetCrewIcons call in both (listings read at each call site); jcc 732 against 731; the range tests branch identically for every int value. Nine structural passes (opus-42f3e0 a..i). |
| 0x4378a0 | `CPageBarracks::SetCampaignMode` | SH3/Pages/PageBarracks.cpp | 4,973 | 674 | 762 | A zero / one held in a register against an immediate; the pop order of cached constants. | Calls 29 = 29 equal. |
| 0x43a2d0 | `CPageBarracks::Action` | SH3/Pages/PageBarracks.cpp | 7,488 | 1,050 | 1,253 | 1 / -1 cached in other registers; one zero held in a register against an immediate. | Calls 110 = 110 equal. |
| 0x440900 | `PrepareCareerStart` | SH3/Pages/CareerUtils.cpp | 535 | 209 | 381 | Three independent global stores in another order (no read in between); sh3.exe keeps `g_CampaignMode` in edx. | Listings aligned line by line: the same stores to the crew-range table and the counters, the same constants and loops. |
| 0x442a80 | `UpdateCareerDate` | SH3/Pages/CareerUtils.cpp | 1,495 | 807 | 925 | sh3.exe re-reads one pointer chain twice more where ours reuses it (no store in between); frame accesses 36 against 28; registers. Length device: `int volatile n` for the flotilla-scan counter. | Calls 17 = 17 equal; stores (the year index, the eight flotilla entries = -1, selection), literals and jcc count equal. |
| 0x44c860 | `DrawPlayerName` | SH3/Pages/PageGame.cpp | 489 | 18 | 18 | One colourer priority order: two values exchange registers. Oracle verdict; no source form found (an EQUIV-TIE candidate). | Token multisets fully equal; calls equal. |
| 0x45ccc0 | `CPageUboat::FillGunLists` | SH3/Pages/PageUboat.cpp | 983 | 497 | 602 | Only where `n = 0` is stored (before the switch instead of before the j loop: a length device). The bytes in between are offset by 4. | Listings side by side: same calls, stores, constants, switch tables and branch structure; `n` is a local read only by the j loop and the final test. |
| 0x4664f0 | `CPageTransfer::Message` | SH3/Pages/PageTransfer.cpp | 1,656 | 755 | 865 | The shared `MenuGroup::Message(..); ret 0xc` tail placed behind another case (block order); frame accesses 23 against 20; msg / id registers. Length device: `int volatile r` for the random pick. | Calls 18 = 18 with the same targets; stores, literals (2^-32, 5.0, the strings), immediates and jcc count equal. |
| 0x4693e0 | `CPageLoadCareer::FillList` | SH3/Pages/PageLoadCareer.cpp | 3,854 | 1,643 | 2,030 | Ours reads one member once more; `[x + 0x5c8]` against `[x + y*1 + 0x5c8]` (same address); frame slot order (sh3.exe has eleven 4-byte slots under a 36-byte buffer). | Calls 99 = 99 equal; string rows naming only. |
| 0x46a400 | `CPageLoadCareer::Message` | SH3/Pages/PageLoadCareer.cpp | 6,168 | 3,395 | 4,250 | Redundant re-reads (ours reads `g_pGame` 55 times against 52), a value in a frame slot where sh3.exe re-reads it, frame 0x172c against 0x1734, registers (edi / ebp exchanged). FITTED size form: one row pointer read once into a local in each save-compare loop. | Calls 185 = 185 in the same order with the same targets; every store, literal and immediate equal; jcc count and `ret 0xc` paths equal. |
| 0x4a7190 | `CAttackMapView::DrawAttackView` | Menu/NavMap.cpp | 3,373 | 585 | 635 | The FITTED `volatile` up-counter has an entry test that is never taken (sh3.exe has a down-counter in a frame slot); one sum computed as `fld / fadd st(1) / fstp st(0)` against adding from memory (same value); the order of two products; registers. | Calls 54 = 54 equal; stores, float and string literals equal. |
| 0x4bdc30 | `CMissionGenerator::PickTargetGroup` | Mission/MissionGenerator.cpp | 3,051 | 1,624 | 1,733 | sh3.exe re-reads one waypoint count that ours reuses; `shl` + `[x*1]` against `[x*4]`; zero stores against a zeroed register; registers. A logic fix was found on the way (the zone test re-reads the leader after a call). Length device: `int volatile enemy`. | Calls 45 = 45 equal; stores, literals and jcc count equal. |
| 0x4bf4d0 | `CMisUnitsConfig::UpdateAirStrikes` | Mission/MisFight.cpp | 3,005 | 9 | 9 | Two registers exchanged in the squadron loop: one colourer pop order. The oracle window is exact: the `def` node popping 32..150 priority units lower gives a MATCH (`pri:336:-32`), and no other single forced decision closes the row. | Calls 44 = 44 equal (one ICF-folded callee); stores and literals equal. Five oracle passes (sonnet-4bf4d0 a..e, about 1,000 source variants and a full node-force sweep); reachability rated LOW. |
| 0x4cac30 | `CMenuInput::Update` | menubase/menumanagers.cpp | 707 | 65 | 77 | 65 bytes of register / frame-slot differences. Length device: the key array read once per iteration through a `volatile` read, as sh3.exe reloads it from its frame slot. | Same calls, stores, constants (0.25f, 1.0f, 0.2) and jcc count; the key array is read the same number of times per iteration. |
| 0x505710 | `SeaFFT` | game/SeaFFT.cpp | 672 | 99 | 122 | One `fxch` more (ours 2, sh3.exe 1): the operand order of one product pair, same values. Length device: two zero-trip loops (IL-local count). | Token multisets equal except that `fxch`; the recursive call sequence is equal. |
| 0x5059b0 | `SeaFFTInv` | game/SeaFFT.cpp | 670 | 47 | 50 | x87 operand order / stack-slot choice in the butterfly. | Token multisets fully equal. |
| 0x507670 | `UpsampleHeights` | game/TerUtils.cpp | 1,035 | 938 | 953 | Register and frame allocation: sh3.exe keeps k / dim / out / stride in ebp / edi / esi / ebx and spills two of the four row pointers. Length device: the four row pointers per row as locals, three of them `volatile` (same addresses read in the same order). | The 4 calls (two `operator new` with the same sizes, `BezierPatch`, `delete[]`) the same in order and arguments; the same guards and loops; the 16 control loads from the same addresses in the same order; the same copy loop. |

A player test of the from-source build should cover the code paths of these functions first. The
list is in `re/archive/docs/sh3exe-link.md` (opus-build1, "Test readiness").

## (c) Link-level FITTED devices of the from-source build

The from-source `sh3.exe` (see [PROJECT_STATUS.md](PROJECT_STATUS.md#the-from-source-sh3exe)) is
linked by `re/archive/tools/fullarray.py` with options that are all off by default. No device puts an
original byte into the image. Each one either orders sections, renames or re-marks sections in a
private *linked copy* of an object, or generates a small object. The compiled objects themselves are
never modified.

**The `/ORDER` file** (`re/archive/tools/fromsource_order.py`, `fromsource_rdata_order.py`). link 7.10 lays
out COMDATs that an order file names in front of all unordered contributions to the section, in
order-file order. The generated file (8,240 entries in the rdataA build) lists every function below
0x517586 (the game code in front of the import thunks, msvcrt, atls.lib and the CRT tail) in
sh3.exe's address order. It also lists:

* each ICF fold mate next to its name;
* the `.text$yc` / `.text$yd` initializers;
* behind the code, the data COMDATs of `.rdata` in sh3.exe's order: 3,176 of 3,240 units placed by
  reference, 64 by content.

This single device replaces three open problems of the plain object-order link: the emission-order
breaks inside objects, link's ICF survivor race (139 fold groups) and the padding that follows from
them. Code from 0x517586 on keeps link's own order and lands right without help. Static code COMDATs
cannot be ordered (LNK4037), so they become uniquely named externals (`NAME$s_MEMBER`) in the linked
copies (`externalize_statics`).

**Generated import thunks** (`--thunks`, `thunks.obj`). sh3.exe has 139 import thunks in the middle
of `.text`: the MessageNet / SimData / FileManager / movietex thunks at 0x4d66c0 and the Utils
thunks at 0x50ecd4. An import library's own thunk always lands behind all ordered code, so the
build generates these thunks as `jmp [__imp_X]` COMDATs that `/ORDER` can place. The import members
define the same names, so the link runs with `/FORCE:MULTIPLE` (LNK4006; ours are kept). The object
carries `@feat.00`, without which link drops `__load_config_used` and the image loses its
LOAD_CONFIG directory. `/FORCE:MULTIPLE` also settles CrewAI.cpp's four FITTED in-TU copies (see
(a), `SelectAttackTarget`): the first definer wins, which is sh3.exe's binding (CrewAI's calls were
checked against sh3.exe's call targets).

**`--rdata-comdat`** (`fullarray.comdat_plain_rdata`). `/ORDER` places only COMDATs, and an object's
plain `.rdata` (its namespace-scope constants) is not one. In the linked copy, each object's plain
`.rdata` therefore becomes a NODUPLICATES COMDAT led by its first symbol (a static leader becomes
`NAME$r_MEMBER`). The copy is kept alive by an `/INCLUDE` written into the object's own `.drectve`.
On the command line, `/INCLUDE` would load the library member at the start of the link and change
the import order. Bytes, relocations and the symbol order are unchanged. Together with the order
file this makes the `.rdata` group byte-identical (55,544 differing bytes before, 0 after).

**`--pull-refs`** (`fullarray.pull_refs`, data from `re/archive/tools/fromsource_pull.py`). link pulls
library members in the order of an object's undefined externals in its symbol table
(`re/archive/docs/link710-search-order.md`). In 36 places the pull order differed from sh3.exe's, because
`thunks.obj` is read with the command line and some of our objects reference a name first in
another place. The device moves or adds 73 undefined names in 10 linked copies (thunks.obj, nine
members and one oldnames alias), without relocations. This makes the hint/name table identical and
puts the import thunks behind the ordered code at sh3.exe's addresses. Code, data and relocations
are unchanged. The IAT / INT slot order (538 bytes) is still not reproduced. It also depends on 60
imports that the original link pulled and then discarded, and on 18 null thunks, and sh3.exe's
image does not record either.

**`FITTED_ICF_NODES`** (`re/archive/layouts/sh3exe.py`, generated by `re/archive/tools/icf_steer.py`; used by the
*hybrid* relink, not by the from-source build). link's `/OPT:ICF` keeps, of each group of identical
COMDATs, the copy that comes first after an unstable qsort of *all* code COMDATs by (relocation
count, size), discarded ones included (`re/archive/docs/icf-rule.md`). Every full member added to the hybrid
link therefore redraws the survivors of all 13 fold groups. The device emits eight dead `0xCC`
COMDATs, of which only the sort keys matter, in front of chosen blob members' own COMDATs. Together
they stand for the discarded COMDATs of the objects that are still blobs, which the image does not
show. It encodes about 16 bits (which copy survives in each group) and is one of many solutions; it
is not evidence about the original. It was re-searched on 2026-11-20 after a source change in
Game.cpp. A fingerprint test (`test_fitted_icf_nodes_match_the_array`) fails loudly whenever the
ICF key sequence changes and the nodes must be searched again. `SH3_FITTED_ICF=0` links without
them. In the from-source build, `/ORDER` takes over this job.

**The section-order device** (`FULL_SECTION_ORDER` in `re/archive/layouts/sh3exe.py`, applied by both the
hybrid and the from-source link via `section_ordered`). cl writes MisNet.obj's fourteen
`TMisNetMsg<N>` adjustor thunks into consecutive section slots. Their order is a hash of c1xx heap
addresses (399 neutral paddings gave 399 orders; `re/archive/docs/cl-emission-order.md`), and link lays out
an object's COMDATs in section-table order. The linked copy of MisNet.obj therefore has the 40-byte
headers of those fourteen sections permuted among their own slots into sh3.exe's order. Bytes,
relocations, symbol table and file length stay the compiled object's (checked by
`re/archive/tools/permsec.py` and `re/archive/tests/test_section_order.py`). `SH3_SECTION_ORDER=0` turns it off.

**Home aliases.** Two mechanisms cover names that no compiled object defines.

* In the hybrid layout, `FULL_HOME_ALIASES` gives a full member's linked copy a weak alias external
  for each name the reports put at an address inside that member, when the member's object defines
  the code only under its own name (for example the other names of a fold group).
* In the from-source build, three alias names stay weak externals, each pointing to the definition
  at the same sh3.exe address: `CTDC::Destroy` -> `CTargetPtr::~CTargetPtr` (0x4b6f80),
  `MenuFontMetrics::GetTextWidth` -> `CFontBase::GetTextWidth` (0x50ec20), `g_CrewData` ->
  `g_CrewRanges` (0x56e720).

These aliases add no bytes, but they are a source-level naming debt: one address still has two names
in the source (`re/archive/docs/alias-decisions.md`).

## (d) The other images

Reports exist for every DLL / plugin image (`re/progress/<image>/`). The images with up to 20
unmatched functions are listed function by function. The larger ones are summarised per source
file. None of these images has a pinned-match list.

### FITTED markers

A FITTED marker after a function's annotation was found in these images. The list gives the files
and the number of functions (MATCH / DIFF), counted the same way as in (a):

* **camerabehavior** 17 (15 / 2): AxisRender 2, AxisRotation 2, CameraParams 1, ElasticPendulum 4,
  FollowPath 1, FreeMove 1 (D), ReportCamera 1, ShocksCollision 3, Spherical 2.
* **effectmanagers** 1 (1 / 0): LightEffect 1.
* **envsim** 7 (2 / 5): SEnvMgr 6, ShipWakeRender 1.
* **kernel** 16 (12 / 4): Kernel 1, Lights 3, Math 3, OTLENG_dx 2, Object 3, TEXMGR_dx 4 (recounted
  2026-11-20 against the deduplicated LTCG reports; the earlier 20 (12 / 8) counted stale plain reports).
* **multiplayer** 63 (60 / 3): PageNetSession 15, GameServer 9, PageModes 5, Replay 3,
  GameClient 3, and 1 or 2 each in 20 other files.
* **particles** 10 (5 / 5): FastParticleGenerator 4, ParticleGenerator 6.
* **sh3collisions** 19 (9 / 10): ColisionableObject 6, DamageEffects 3, DamageMessages 3,
  StaticObject 3, SH3ColManager 2, RestrictMovement 1, SH3ZonesProps 1. Another 93 markers stand at
  file level or in headers (`SH3ZonesCtrl.h`, `ColisionableObject.h`, `SH3ColMessages.h`).
* **sh3controllers** 17 (12 / 5) in 13 files.
* **sh3sim** 137 (69 / 67, 1 MISSING) in 27 files, the most in SimNet 14, SimNetEx 14,
  SubTorpedoSys 11, AIShip 10, Cannon 10, Ship 9, Submarine 9. Another 139 markers stand at file
  level, and the shared headers in `src/.../Sim/` (AICmdr.h, Torpedo.h, Hydro.h, Amun.h, Sim.h, ...)
  carry many more.
* **sh3sound** 7 (6 / 1), **simdata** 10 (8 / 2; 7 in MissionObjects.cpp), **sound** 3 (2 / 1).
* None in anim, bezierwaypoint, cameramanager, drawlib, eventcamera, filemanager, lipssync,
  messagenet, missionengine, movietex, property, statemachine, statemachinectl or utils. A few of
  these have file-level markers only.

At link level the plugin layouts use their own FITTED devices: ICF nodes (for example
CameraManager's FITTED ICF node of 2026-11-03), `.reloc` ballast (SH3Controllers), pull-order files
(`re/archive/layouts/*_pull.json`) and phantom-import files (`re/archive/layouts/*_phantoms.json`). They are
described in each image's doc in `re/archive/docs/`.

### Unmatched functions

"byte diffs" is sh3match's count. 0 means the function is byte-identical but bound or checked
wrongly, for example a tie between identical candidates or a relocation or data mismatch.

**anim.act**: 2, 1,783 bytes.

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x10001470 | `AnimationControl::Overlaps` | anim/Anim.cpp | 239 | 4 |
| 0x10001760 | `AnimationControl::Play` | anim/Anim.cpp | 1,544 | 586 |

**BezierWaypoint.act**: 2, 352 bytes.

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x100017a0 | `BezierWP::Load` | BezierWaypoint/BezierWaypoint.cpp | 163 | 42 |
| 0x10001bd0 | `BezierWP::BezierWP` | BezierWaypoint/BezierWaypoint.cpp | 189 | 47 |

**CameraBehavior.act**: 7, 2,826 bytes.

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x10001730 | `CAxisRotation::Message` | AxisRotation.cpp | 388 | 216 |
| 0x10005880 | `CFollowPath::Initialize` | FollowPath.cpp | 503 | 13 |
| 0x100072b0 | `CFreeMove::Action` | FreeMove.cpp | 1,117 | 49 |
| 0x10009150 | `CRestrictedRotation::Init` | RestrictedRotation.cpp | 114 | 9 |
| 0x1000a030 | `CMechShocksPendulum::OnExplosion` | ShocksCollision.cpp | 250 | 55 |
| 0x1000aa90 | `CSpring::Action` | Springs.cpp | 349 | 2 |
| 0x1000aeb0 | `CRuntimeRotSpring::CreateInstance` | Springs.cpp | 105 | 26 |

**CameraManager.act**: 7, 213 bytes, all in camera/GameCameras.cpp (template runtime-class helpers).

| address | function | size | byte diffs |
|---|---|---|---|
| 0x10001f40 | `TConfiguratorCtl<..>::~TConfiguratorCtl` | 73 | 46 |
| 0x10001f90 | `CRuntimeCamUserData::~CRuntimeCamUserData` | 12 | 4 |
| 0x100020e0 | `operator delete` | 6 | 2 |
| 0x100021c0 | `RuntimeClass::~RuntimeClass` | 12 | 4 |
| 0x10002320 | `Accept` (template member) | 23 | 4 |
| 0x10002510 | `CCamUserData` scalar deleting dtor | 55 | 30 |
| 0x10002610 | `TRuntime<..>` scalar deleting dtor | 32 | 0 |

**EffectManagers.act**: 17, 2,827 bytes.

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x10001070 | `TransformPoint` | EffectLauncher.cpp | 94 | 10 |
| 0x100012f0 | `EffectLauncher::Action` | EffectLauncher.cpp | 256 | 30 |
| 0x10001420 | `EffectLauncherClass::CreateInstance` | EffectLauncher.cpp | 94 | 40 |
| 0x10001a20 | `_Node::~_Node` | InteriorEffectsManager.cpp | 9 | 0 |
| 0x10001b70 | `InteriorEffectsManager::PlayEffect` | InteriorEffectsManager.cpp | 382 | 277 |
| 0x100029a0 | `InteriorEffectsManager::~InteriorEffectsManager` | InteriorEffectsManager.cpp | 180 | 148 |
| 0x10003410 | `InteriorEffectsManager::InteriorEffectsManager` | InteriorEffectsManager.cpp | 266 | 13 |
| 0x10003540 | `InteriorEffectsManager::InteriorEffectsManager` | InteriorEffectsManager.cpp | 270 | 19 |
| 0x10003730 | `PlayRandomEffectsAction::Execute` | InteriorActions.cpp | 135 | 101 |
| 0x10003a90 | `CInteriorSMProxy::Action` | InteriorSMProxy.cpp | 376 | 172 |
| 0x10003c50 | `HullIntegrity::Execute` | InteriorSMProxy.cpp | 97 | 14 |
| 0x10003cd0 | `HasFloodIn::Execute` | InteriorSMProxy.cpp | 92 | 49 |
| 0x10003d30 | `HasDamageOn::Execute` | InteriorSMProxy.cpp | 92 | 49 |
| 0x10003db0 | `NoFloodIn::Execute` | InteriorSMProxy.cpp | 97 | 9 |
| 0x10003e70 | `PlayLightEffect::Execute` | InteriorSMProxy.cpp | 114 | 2 |
| 0x10004480 | `CLightEffect::CLightEffect` | LightEffect.cpp | 191 | 126 |
| 0x10004e20 | `CreateInstance` (template member) | TextureChanger.cpp | 82 | 2 |

**EventCamera.act**: 4, 3,657 bytes.

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x10001f50 | `CEventCamera::Message` | EventCamera.cpp | 1,214 | 501 |
| 0x10002470 | `CEventCamera::CEventCamera` | EventCamera.cpp | 1,497 | 50 |
| 0x10002dc0 | `EvLaunchTorpedo::Action` | EvLaunch.cpp | 425 | 293 |
| 0x100031e0 | `EvLaunchBomb::Action` | EvLaunch.cpp | 521 | 201 |

**FileManager.dll**: 2, 1,459 bytes (2026-11-20: the seven `IniFile_hi.cpp` rows listed here before came
from a stale report of a TU that no longer exists; those addresses are MATCH in `IniFile.cpp`).

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x10002390 | `CBigFileManager::OpenBigFile` | BigFile.cpp | 749 | 68 |
| 0x10005dc0 | `CIniFile::CreateIniData` | IniFile.cpp | 710 | 492 |

**LipsSync.act**: 3, 1,083 bytes.

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x10001fbd | `FacialExpression::Action` | FacialExpression.cpp | 434 | 374 |
| 0x10002566 | `_Node::~_Node` | LipsSync.cpp | 9 | 0 |
| 0x100033fe | `LipsSync::Action` | LipsSync.cpp | 640 | 568 |

**MessageNet.dll**: 2, 1,418 bytes, both in Message.cpp: `MsgNet::CMessenger::BeginBuffers`
0x100036a0 (154 bytes, 141 differing) and `MsgNet::CMessenger::Update` 0x100045a0 (1,264, 390).

**MissionEngine.dll**: 1, `CMissionEngine::GetInGameTime` 0x10001320 (309 bytes, 126 differing).

**movietex.act**: 1, `movietex::Action` 0x10001c30 (3,196 bytes, 50 differing).

**Multiplayer.act**: 15, 4,543 bytes.

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x100036c0 | `CMPStream::WriteString` | FileTransfer.cpp | 90 | 31 |
| 0x10003f50 | `CFileMessage::Serialize` | FileTransfer.cpp | 432 | 207 |
| 0x10005460 | `CLobbyRemote::Download` | LobbyRemote.cpp | 353 | 72 |
| 0x10006510 | `CLobbyRemote::CLobbyRemote` | LobbyRemote.cpp | 597 | 13 |
| 0x10007a60 | `CLobby::Init` | Lobby.cpp | 286 | 4 |
| 0x1000bb20 | `CReplayWriter::Open` | Replay.cpp | 247 | 109 |
| 0x1000bc20 | `CReplayWriter::SendNetChunk` | Replay.cpp | 234 | 6 |
| 0x1000c2a0 | `CPageBase::StartGame` | Pages.cpp | 590 | 482 |
| 0x1000c900 | `CPageNetSession::PollJoining` | PageNetSession.cpp | 458 | 416 |
| 0x1000d8f0 | `CPageNetSession::PollConnecting` | PageNetSession.cpp | 605 | 10 |
| 0x100103b0 | `GSParseSection` | GameServiceSDK/GSIniFile.cpp | 91 | 84 |
| 0x10035780 | `CGameClient::Send` | GameService/Source/GameClient.cpp | 122 | 1 |
| 0x1003ba80 | `CGameServer::ReadPlayers` | GameService/Source/GameServer.cpp | 167 | 6 |
| 0x1003e920 | `CGSAddress::GetLocalIp` | GameService/Source/GSAddress.cpp | 98 | 54 |
| 0x100448a0 | `CGSLinkService::Dispatch` | GameService/Source/GSLink.cpp | 173 | 6 |

**Particles.act**: 8, 16,418 bytes. These are the large x87 render / update functions, with register
and stack-slot differences (`re/archive/docs/particles.md`).

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x10002120 | `FastParticleGenerator::BeforeRender` | FastParticleGenerator.cpp | 3,764 | 3,096 |
| 0x100033d0 | `FastParticleGenerator::Message` | FastParticleGenerator.cpp | 632 | 421 |
| 0x10003930 | `FastParticleGenerator::Update` | FastParticleGenerator.cpp | 1,355 | 1,194 |
| 0x10003eb0 | `FastParticleGenerator::Action` | FastParticleGenerator.cpp | 1,876 | 298 |
| 0x10006cb0 | `UpdateBitmapParticle` | ParticleGenerator.cpp | 3,216 | 2,662 |
| 0x100079a0 | `UpdateObjectParticle` | ParticleGenerator.cpp | 1,489 | 1,248 |
| 0x10008960 | `ParticleGenerator::Action` | ParticleGenerator.cpp | 1,463 | 691 |
| 0x10008f40 | `ParticleGenerator::BeforeRender` | ParticleGenerator.cpp | 2,623 | 1,913 |

**SH3Sound.act**: 10, 10,287 bytes.

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x10001280 | `SdAirplane::Init` | SdAirplane.cpp | 337 | 70 |
| 0x100013e0 | `SdAirplane::Action` | SdAirplane.cpp | 746 | 551 |
| 0x10002330 | `SdAmbient::Action` | SdAmbient.cpp | 1,679 | 74 |
| 0x10003ec0 | `SdMusic::GetState` | SdMusic.cpp | 324 | 298 |
| 0x10005c90 | `SdShipCtl::Action` | SdShipCtl.cpp | 1,486 | 20 |
| 0x10006c80 | `IsSubmerged` | SdSubCtl.cpp | 244 | 51 |
| 0x10006fe0 | `SdSubCtl::Init` | SdSubCtl.cpp | 1,143 | 70 |
| 0x10007460 | `SdSubCtl::Action` | SdSubCtl.cpp | 1,861 | 1,081 |
| 0x10008170 | `SHSound::Action` | SHSound.cpp | 1,587 | 816 |
| 0x10009250 | `SonarCtl::Action` | SonarCtl.cpp | 880 | 735 |

**SimData.dll**: 20, 9,355 bytes.

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x10003770 | `CObjDestroyClass::CObjDestroyClass` | MissionObjects.cpp | 73 | 4 |
| 0x10003950 | `CObjReach::CObjReach` | MissionObjects.cpp | 67 | 8 |
| 0x10003b00 | `CObjTonnage::CObjTonnage` | MissionObjects.cpp | 77 | 8 |
| 0x10004360 | `CWaypointList::Load` | MissionObjects.cpp | 303 | 11 |
| 0x10004b50 | `CEvent` vector deleting dtor | MissionObjects.cpp | 208 | 0 |
| 0x10008280 | `CMission::FilterMissionByDates` | Mission.cpp | 310 | 25 |
| 0x100083c0 | `CMission::UpdateUnitsConfiguration` | Mission.cpp | 649 | 84 |
| 0x1000a1b0 | `CMission::AddUnitsToGroupFromRandomEntry` | Mission.cpp | 1,114 | 352 |
| 0x1000ac90 | `CMission::SaveDestroyedNames` | Mission.cpp | 244 | 12 |
| 0x1000b000 | `CMission::SaveLayer` | Mission.cpp | 2,256 | 1,868 |
| 0x1000e350 | `ComparePlatforms` | Platforms.cpp | 458 | 258 |
| 0x10010980 | `CRandomUnitGroup::CRandomUnitGroup` | RandomUnits.cpp | 954 | 6 |
| 0x10010d40 | `CRandomUnitGroup::Load` | RandomUnits.cpp | 998 | 6 |
| 0x10013610 | `CompareRosters` | UnitsRoster.cpp | 458 | 258 |
| 0x10014350 | `CSimData::CSimData` | SimData.cpp | 308 | 21 |
| 0x100158a0 | `TVector<CEquipment*>::operator=` | StdAfx.cpp | 100 | 11 |
| 0x10015bf0 | `CMissObjID` vector deleting dtor | StdAfx.cpp | 99 | 80 |
| 0x100162a0 | `CUnitNamesList` vector deleting dtor | StdAfx.cpp | 99 | 80 |
| 0x10016b50 | `CEvent` vector deleting dtor | StdAfx.cpp | 100 | 82 |
| 0x100188e0 | `CUnitGroup::ComputeCenterPoint` | Units.cpp | 480 | 168 |

**StateMachine.dll**: none (2026-11-20). The one DIFF listed here before, `SME::CAction::RegisterAction`
0x10004680, came from the stale report `_v_u2.json` of a TU that no longer exists; StateMachine.cpp's
report has it as a MATCH (74/74).

**StateMachineCtl.act**: 8, 1,048 bytes.

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x100010a0 | `CFakeAction::Execute` | FakeActionCtl.cpp | 245 | 81 |
| 0x10001290 | `_Node::~_Node` | FakeActionCtl.cpp | 9 | 0 |
| 0x10002360 | `SayNumber` | StateMachineCtl.cpp | 252 | 39 |
| 0x10002ee0 | `SMActionInst::PlayAnim` | SMActionInst.cpp | 317 | 1 |
| 0x100033e0 | `SMActionInst::WaitUntilElapsed` | SMActionInst.cpp | 133 | 1 |
| 0x10003ee0 | `StateMachineWrapper::GetRuntimeClass` | StateMachineWrapper.cpp | 6 | 0 |
| 0x10004010 | `StateMachineClassInst::GetRuntimeClass` | StateMachineWrapper.cpp | 6 | 0 |
| 0x100050b0 | `FindInHierarchy` | ObjFind.cpp | 80 | 0 |

**Utils.dll**: 15, 7,423 bytes.

| address | function | file | size | byte diffs |
|---|---|---|---|---|
| 0x10001090 | `CDatRead::ReadString` | DatStream.cpp | 107 | 10 |
| 0x10001990 | `GameplaySettings::Init` | GameplaySettings.cpp | 191 | 104 |
| 0x10001ac0 | `std::logic_error::what` | InitManager.cpp | 14 | 12 |
| 0x10002d20 | `GetLanguage` | Language.cpp | 36 | 0 |
| 0x10002d50 | `SetLanguage` | Language.cpp | 328 | 14 |
| 0x10002ea0 | `GetVoiceShortPath` | Language.cpp | 6 | 0 |
| 0x10002f30 | `CLocalVars::~CLocalVars` | Language.cpp | 29 | 3 |
| 0x10003000 | `ReportDlgProc` | MiniDumper.cpp | 710 | 0 |
| 0x100032d0 | `TopLevelFilter` | MiniDumper.cpp | 1,366 | 519 |
| 0x10003830 | `InitMiniDumper` | MiniDumper.cpp | 99 | 0 |
| 0x10004150 | `utl::GetDistance` | Geometry.cpp | 308 | 26 |
| 0x10004290 | `utl::GetDistance` | Geometry.cpp | 1,464 | 517 |
| 0x10004850 | `utl::IntersectBBwithBB` | Geometry.cpp | 2,165 | 276 |
| 0x100050d0 | `utl::IntersectSphereWithBB` | Geometry.cpp | 197 | 56 |
| 0x100051a0 | `utl::IntersectSphereMesh` | Geometry.cpp | 403 | 6 |

DrawLib.dll, property.dll and StateMachine.dll have no unmatched function.

**Larger images, per source file** (count of unmatched functions, bytes):

* **EnvSim.act**: 54, 39,710 bytes. SEnvMgr.cpp 34 (22,071), ShipWake.cpp 3 (6,141),
  VisualDamage.cpp 4 (5,016), Rain.cpp 4 (2,816), ShipWakeRender.cpp 1 (1,304),
  GeneratorControl.cpp 2 (1,029), EnvColors.cpp 3 (569), Float.cpp 1 (560),
  VisualDamageManager.cpp 1 (143), GlobalWind.cpp 1 (61).
* **Kernel.dll**: 73, 50,497 bytes (2026-11-20, the LTCG reports only; the earlier 255 / 94,836
  counted the plain non-/GL reports and a stale `OTLENG_dx_a` report as well). OTLENG_dx.CPP 18
  (15,715), Object.cpp 14 (8,886), Load.cpp 2 (8,219), TEXMGR_dx.CPP 8 (6,613), Kernel.cpp 18 (4,482),
  Math.cpp 7 (3,503), Lights.cpp 3 (1,204), tga.cpp 1 (1,112), cServer/cServer.cpp 1 (616),
  Runtime.cpp 1 (147). Every game function is annotated except 15 small compiler-emitted ones; the
  per-function list and the review plan (FUNC-EQ) are in
  [dll-rebuild/KERNEL_ASSESSMENT.md](dll-rebuild/KERNEL_ASSESSMENT.md).
* **SH3Collisions.act**: 119, 55,415 bytes. SH3ColManager.cpp 15 (14,715), ColisionableObject.cpp 22
  (9,163), DamageEffects.cpp 18 (7,329), SH3ZonesCtrl.cpp 24 (6,670), StaticObject.cpp 9 (4,867),
  DamageMessages.cpp 14 (3,427), SH3ZonesProps.cpp 3 (3,292), TerrainCollider.cpp 6 (2,904),
  SH3CollisionEffects.cpp 2 (1,040), SinkingEffects.cpp 1 (731), Explossive.cpp 1 (670),
  RestrictMovement.cpp 3 (508), ObjectRemains.cpp 1 (99).
* **SH3Controllers.act**: 40, 25,011 bytes in 21 files. The largest are BirdCtrl.cpp 3 (4,889),
  SearchLightEffect.cpp 2 (3,078), BumpMap.cpp 3 (2,453), SensorData.cpp 3 (2,126) and
  RadarView.cpp 5 (2,078).
* **SH3Sim.act**: 263 (262 DIFF, 1 MISSING), 132,947 bytes in 34 files. The largest are AIShip.cpp
  22 (16,963), SimNet.cpp 24 (12,412), SubTorpedoSys.cpp 11 (11,354), Cannon.cpp 14 (10,390),
  Submarine.cpp 11 (10,315), SimNetEx.cpp 25 (6,887), Hydro.cpp 7 (6,686) and Torpedo.cpp 9
  (6,560). These are LTCG objects matched with `ltcgmatch.py` (`re/archive/docs/sh3sim.md`).
* **Sound.act**: 41, 12,856 bytes. SSource.cpp 8 (3,515), Sound.cpp 12 (2,985), Playlist.cpp 7
  (2,701), SoundFile.cpp 8 (2,144), SdPlaylist.cpp 1 (689), SMicrophone.cpp 3 (568),
  Mp3Stream.cpp 2 (254).

For these images the annotated set is not yet the whole image. The survey counts in
[PROJECT_STATUS.md](PROJECT_STATUS.md#per-image-function-counts) show roughly how many functions are
still unannotated. The DLL reports have no recorded per-function functionality checks like those of
(b).
