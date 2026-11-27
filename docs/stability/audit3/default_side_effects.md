# Third audit: side effects of the shipped defaults

2026-11-27, read-only, sources at 92adcbb. Question: with the shipped defaults (`[Stability] Enabled=1`, every
`STAB_SWITCH` at its default, `dist/communitypatches.ini` as shipped), does the game behave like the original 1.4b
in normal play, except where a fix intends and documents a change? Method: the whole `git diff -w v1.3 HEAD -- src`
(without `src/tests`, `src/dll`) was read hunk by hunk in four module groups; HEAD and `git show v1.3:` were opened
where the hunk was not enough. Nothing was built or run. Findings already listed in `docs/stability/audit2/*.md`
are not repeated.

Paths are relative to `src/silenthunter_root/silenthunter3/src/`. "Confirmed by reading" = the code path was read
at HEAD and at v1.3; whether stock or mod data reaches it was usually not measurable (no vanilla data was read).

**Result: 17 findings.** 1 wrong behaviour, 1 determinism, 4 undocumented changes of a default-on B fix, 3
undocumented changes of a category A fix (mod data / file handling), 8 nits. No changed float expression, no
changed message order or reliability, and no changed timing was found on a non-faulting default path; the only
changed random-draw count is A3-SIDE-02.

| Id | Severity | Fix | What |
|---|---|---|---|
| A3-SIDE-01 | wrong behaviour (multiplayer) | MP-101 | the host leaving gives disconnect reason 666 ("none") instead of 5: no error box in the session room |
| A3-SIDE-02 | determinism + wrong behaviour | COL-26 | decals refused at half the valid index range, and each refused decal skips 3 shared Random32 draws |
| A3-SIDE-03 | undocumented change (rendering) | COL-78 `FixReflectionClipRestore`=1 | keeps the alpha-test flag of every reflected object's materials; does not fix its documented case |
| A3-SIDE-04 | undocumented change (gameplay) | MIS-72 `FixTdcEmptyTubeSpeed`=1 | the TDC speed fields are launch parameters of a salvo, not only a display |
| A3-SIDE-05 | undocumented change / determinism (minor) | GD-20 `FixGridSquareNumbers`=1 | the grid name also decides the patrol objective (logic step) |
| A3-SIDE-06 | undocumented change | SH3A-10 `FixLateWarQuit`=1 | vanilla careers on 1-7 June 1945 now end; a saved career there cannot continue |
| A3-SIDE-07 | undocumented change (file handling) | GW-SaveFileAs | every cfg save is temp + replace: a target held open is no longer rewritten; a failed save repeats |
| A3-SIDE-08 | undocumented change (mod data) | GW-CreateIniData | a file with an overlong line is now read to its end (the original stopped there) |
| A3-SIDE-09 | undocumented change (mods, timing) | KRN-41 / KRN-43 | a CPL_THREAD playlist prepares its track on the game thread |
| A3-SIDE-10 | nit | SIM-108 | a save no longer decrements a plane's bomb counter (original side effect of the writer) |
| A3-SIDE-11 | nit | SIM-221 `FixLongOneLineText`=1 | text in a box narrower than its first glyph is now drawn (one character per line) |
| A3-SIDE-12 | nit | COL-62 | WrapAngle gives 0 instead of 360 for exact multiples of 360 above 720 |
| A3-SIDE-13 | nit (mod data) | KRN-05 | short vertex-colour list: the rest of the array is uninitialised instead of read from the chunk |
| A3-SIDE-14 | nit | SH3B-41 | a nested message box re-opens an outer box that was told to close |
| A3-SIDE-15 | nit | SH3B-42 / MP-106 | PeekMessage in the barrier wait delivers sent messages earlier; the comment is wrong |
| A3-SIDE-16 | nit | MP-205 | the LAN session list's copy lacks m_bTimed / m_nLeft (no reader found) |
| A3-SIDE-17 | nit (Enabled=0, outside this lens) | UI-12 | PageBarracks.cpp:9327: `else STAB_DO(..) STAB_ORIG(..)`: the STAB_ORIG is outside the else |

## Findings

### A3-SIDE-01: the master leaving ends with reason 666 instead of 5
- **Severity:** wrong behaviour (multiplayer). **Fix:** MP-101 (category A).
- **Where:** `Multiplayer/Client.cpp:799` (OnReceive_PlayerLeft) and `:1407` (Action).
- **What differs:** the original called `Disconnect()` inside the callback; the same `CClient::Action` then saw
  `!m_bConnected` with `m_nReason == 666`, set it to 5 and disconnected again, so `GetDisconnectReason` returned
  `5 | 0x80000000`. The fix parks 666 as -666 and restores **666** in Action before `Disconnect(); return 0;`, so
  the reason stays "none" (0x29a). `SH3/Pages/PageNetSession.cpp:645-648` and `NetSettings.cpp:264` show the error
  text only when the code is not 0x29a.
- **Scenario:** the host leaves the session room before the start. 1.4b (when it survived the use-after-free the
  fix removes): error box "the server was closed" (string 0xc0d). Now: the clients fall back to the previous page
  without a message. In a running mission the 0xc16 box of `PageGame.cpp:214-222` appears in both.
- audit2 `multiplayer_saves.md:240` calls the MP-101 end states equal; they are not. Suggested: restore as 5.
- **Confidence:** the reason code confirmed by reading (both versions); the missing dialog plausible (the link from
  the reason to the page's error value was not traced through the net-state object).

### A3-SIDE-02: COL-26 refuses decals the original accepted and skips three random draws
- **Severity:** determinism (draw count) and wrong behaviour (missing damage decals). **Fix:** COL-26 (category A).
- **Where:** `EnvSim/VisualDamage.cpp:186`; the draws at `:360-362`.
- **What differs:** the fix returns false when `dst->numVertices + nVerts + src->numTexCoords > 32767` ("the short
  texcoord indices would wrap"). VisualDamage writes the indices through `short` views (`VisualDamage.h:82-83`),
  but the Kernel reads them only as `unsigned short` (`Kernel/OTLENG_dx.CPP:29` GEO_TCINDEX, `Object.cpp:279`), so
  32768..65535 worked in 1.4b. Likewise `numMaterials >= 255` refuses the decal whose byte material index would be
  255, which still fits. The early return is before the three `Random32()` calls (the Kernel's shared generator),
  so each refused decal that 1.4b accepted shifts all later draws by three.
- **Scenario:** a large ship under long gunfire: with T texture coordinates in the hull mesh it takes 32767 - T
  decal vertices instead of 65536 - T, so it stops getting hit marks after about half the hits; from then on
  every hit consumes 3 fewer random numbers than in 1.4b.
- Suggested: bound at 65535 (and 256 materials), or draw the three numbers before returning.
- **Confidence:** bound, signedness and draw position confirmed by reading; whether stock meshes reach 32767 is
  plausible, not measured.

### A3-SIDE-03: FixReflectionClipRestore changes the alpha test of reflected objects, not the ClipPlane case
- **Severity:** undocumented change (rendering); the documented purpose is not achieved.
  **Fix:** COL-78 B part, `[Stability] FixReflectionClipRestore=1`.
- **Where:** `SH3Controllers/WaterReflection.cpp:89-98` (AfterRender), `:186-204` (BeforeRender, test at `:200`).
- **What differs:** `sMaterial::_unk_0xa7` is the material's alpha-test enable (`Kernel/OTLENG_dx.CPP:1039-1041`;
  set from material flag bit 6, `Kernel/Object.cpp:903`, and for unit skins, `game/scene.cpp:219-220`). 1.4b's
  AfterRender writes 0 to it on all materials of the object after its first clipped reflection pass, for good.
  The fix saves `{textures[2], _unk_0xa7}` whenever stage 2 is not the controller's own texture (the normal case:
  empty) and puts the flag back, so alpha-tested materials keep the test in the main view. The documented case
  (an object with ClipPlane and WaterReflection) is not fixed: both controllers call
  `Tex.AddTexture("ClipPlane", ...)`, which returns the existing texture of that name
  (`Kernel/TEXMGR_dx.CPP:459-482`), so `textures[2] == m_pTexture`, nothing is saved, and AfterRender writes
  0 / false as the original.
- **Scenario:** any ship with a WaterReflection and an alpha-test material (rigging, railings, flags): after its
  reflection was drawn once, 1.4b blends those materials without alpha test, this build keeps the test.
- **Confidence:** confirmed by reading; how visible depends on which stock materials carry the flag (not checked).

### A3-SIDE-04: FixTdcEmptyTubeSpeed changes torpedo launch words
- **Severity:** undocumented change (gameplay). **Fix:** MIS-72, `FixTdcEmptyTubeSpeed=1`.
- **Where:** `Mission/MisTDC.cpp:549-550`; consumer `sh3commands/InOutCmd/SubCmd.cpp:719` (salvo loop) and
  `AimGun` `:151-165`.
- **What differs:** SelectTube leaves `m_fTorpSpeed` / `m_fTorpRunSpeed` at 3.0 / 30.0 instead of 0 / 0 when the
  first selected tube has no torpedo. The salvo loop passes these two fields, as raw words, to `AimGun` for every
  ready tube (`SetFlags(m_fTorpSpeed bits)`, `m_type = m_fTorpRunSpeed bits`). GAMEPLAY_FIXES.md says "Display
  only", "Firing is not affected". Also `SetTorpSpeed` (`MisTDC.cpp:218`) returns early when the dial equals the
  field, so choosing speed 3.0 in that state is now a no-op.
- **Scenario:** fire tube 1, add tube 2 or 3 to the salvo while tube 1 (the first selected) is empty, fire:
  1.4b launches with 0 / 0, this build with 3.0 / 30.0.
- **Confidence:** data flow confirmed by reading; the trigger sequence plausible.

### A3-SIDE-05: FixGridSquareNumbers also feeds the patrol objective
- **Severity:** undocumented change / determinism (minor). **Fix:** GD-20, `FixGridSquareNumbers=1`.
- **Where:** `Menu/MapGrid.cpp:346-354` (GridSubPick); consumer `Mission/MisEvTrigObj.cpp:328-333`
  (`CMisUnitsConfig::UpdatePatrolOrders`) via `GetGridName` (`Mission/UnitUtils.cpp:132`).
- **What differs:** the doc lists the map readout, the report texts and the patrol-grid patch, "No save impact".
  UpdatePatrolOrders compares the ordered grid with the same name every 91 s logic step and sets `m_bReached`,
  `m_fTimeInGrid`, `m_bDone`. In the edge strips where the fix changes the number, "patrol grid reached" and the
  24 h counter are credited differently from 1.4b. This is one more default-on switch in the lockstep logic step
  (audit2 verification.md names UpdatePatrolOrders; A2-EXE-03's list has only MIS-18/28/31).
- **Scenario:** a patrol square that borders an irregular-square edge strip; a 1.4b save replayed here can end with
  another objective state; multiplayer peers with different switch values can differ.
- **Confidence:** call chain confirmed by reading; reach is small (the doc: the strips are mostly over land).

### A3-SIDE-06: FixLateWarQuit also ends careers the original let continue
- **Severity:** undocumented change. **Fix:** SH3A-10, `FixLateWarQuit=1`.
- **Where:** `SH3/Pages/PageFinal.cpp:95-97` (WAR_OVER, used at 308-313), `SH3/Pages/PageCampaign.cpp:246-247`.
- **What differs:** the original tested month and day separately (`month >= 5 && day >= 8`); the fix compares the
  full date `>= 19450508`. The doc describes only the dates where the original quit to the desktop. Its own
  developer notes say vanilla flotilla 7 runs to 1945/06, so on 1-7 June 1945 the original neither ended the
  career nor quit.
- **Scenarios:** (1) vanilla, flotilla 7, dock on 3 June 1945: 1.4b shows the career hub, this build the career
  summary. (2) a 1.4b career saved in port on such a date: "Start patrol" shows "The war ended!" (0x79d) every
  time, but the career is not marked finished (those flags are set only in PageFinal), so it can neither continue
  nor close.
- **Confidence:** code confirmed by reading; the vanilla flotilla date is from the doc (no vanilla Flotilla.cfg
  read). GWX ends every flotilla in 1945/05, so there the fix only improves.

### A3-SIDE-07: SaveFileAs as temp + replace differs in non-faulting cases
- **Severity:** undocumented change (file handling). **Fix:** GW-SaveFileAs (category A).
- **Where:** `FileManager/IniFile.cpp:96-98`, `:167`, `:180`.
- **What differs:** (a) a target another handle holds open without FILE_SHARE_DELETE (an editor, a mod tool) was
  rewritten in place by the original (`fopen "wt"`); now the `MoveFileExA` fails and the save is dropped. audit2
  A2-MP-01 names this only for the save set. (b) after a failed save `m_bModified` stays true (the original
  cleared it), so every later `SaveFile(false)` writes and deletes a temporary again (e.g. a read-only cfg).
  Still open from audit2 (`multiplayer_saves.md:247`): the replace under UAC file virtualisation.
- **Confidence:** code confirmed by reading; frequency plausible.

### A3-SIDE-08: an overlong ini line no longer ends the read
- **Severity:** undocumented change (mod data). **Fix:** GW-CreateIniData (category A).
- **Where:** `FileManager/IniFile.cpp:748`, `:774`.
- **What differs:** at a line of 11018+ characters the original stopped reading the file without a fault and
  dropped that line; the fix cuts the line, adds it, and loads the rest. Mentioned only in
  `SAVE_COMPAT_REVIEW.md:141`.
- **Scenario:** a mod cfg with one overlong line now yields sections and keys 1.4b never saw.
- **Confidence:** confirmed by reading.

### A3-SIDE-09: threaded playlist preload runs on the game thread
- **Severity:** undocumented change (mods, timing). **Fix:** KRN-41 / KRN-43.
- **Where:** `Sound/Playlist.cpp:532`.
- **What differs:** with `PreloadMode = CPL_THREAD` the track is prepared in the frame (file open, buffer
  creation) instead of on a worker; the original's wait state (`m_nStatus |= 0x80`) is skipped.
  `FIX_STATUS.md:178`: "stock never uses mode 1"; GWX and mod data were not checked.
- **Confidence:** code confirmed by reading; effect plausible (mod data only).

### Nits
- **A3-SIDE-10** (SIM-108, `SH3Sim/SimNetEx.cpp:108`): in 1.4b writing the state of a bomb inside its release
  delay calls `Release()` again, so the plane's `m_nBombs` drops per save (`Bomb.cpp:81`) and widens its bomb-run
  tolerance (`AIAirplane.cpp:211-212`). The fix removes that; a save in that sub-second window leaves the plane's
  later tolerance different from 1.4b. Documented as a fix; listed as a non-faulting change under category A.
  Confirmed by reading.
- **A3-SIDE-11** (SIM-221, `game/font.cpp:245`): wrapped text in a box narrower than its first glyph gave 1024
  empty lines and nothing drawn; now each glyph gets its own line. A mod layout hiding a text by zero width
  would show a column of characters. Confirmed by reading; no layout checked.
- **A3-SIDE-12** (COL-62, `SH3Controllers/SensorData.cpp:24`): the fast path for |r| > 720 returns 0.0 where the
  original loop stopped at 360.0, for exact multiples of 360 only. Needs a sweep step above 360 degrees in one
  call. Confirmed by reading; negligible.
- **A3-SIDE-13** (KRN-05, `Kernel/Load.cpp:647-653`): with 0 < n < numVertices colours in the chunk the fixed loop
  fills n entries and leaves the rest of the malloc'ed array uninitialised (the original read on into the chunk
  data): colours differ per run. A fill with 0xffffffff would be deterministic. Plausible (no file checked).
- **A3-SIDE-14** (SH3B-41 with GB-07, `SH3/Pages/PageMessage.cpp:51-67`, `PageNetSession.cpp:855-858`): Action sets
  `m_done` on a running box and calls StartGame; if that fails, its ShowOK takes the nested path, whose
  `ResetAlpha()` clears `m_done`, so the outer box is back. Failure path only. Confirmed by reading.
- **A3-SIDE-15** (SH3B-42 / MP-106, `SH3/Pages/PageGame.cpp:574`): PeekMessage(PM_NOREMOVE) delivers pending sent
  messages, so WM_ACTIVATEAPP runs inside the barrier loop instead of at the next frame; the handlers are benign.
  The comment "nothing is taken or dispatched" is inaccurate. Win32 semantics, not run.
- **A3-SIDE-16** (MP-205, `Multiplayer/GameService/Source/GameLobbyLan.cpp:200-201`): `Add` before `NotifyNew`, so
  the list's copy lacks the `m_bTimed` / `m_nLeft` NotifyNew computes; no reader found. Confirmed by reading.
- **A3-SIDE-17** (UI-12, `SH3/Pages/PageBarracks.cpp:9326-9327`; Enabled=0, outside this audit's lens):
  `else STAB_DO(StabFmtCut(...)) STAB_ORIG(sprintf(m_2850, ...))`: only the STAB_DO's `if` belongs to the `else`;
  the STAB_ORIG is a separate statement. Enabled=1 is correct; with Enabled=0 the sprintf also runs after
  `SetTitle(k)` in the if branch. Found by a scan for STAB macros under an unbraced if / else / for; the scan's
  other hits (CareerUtils.cpp:1410-1427, PageCampaign.cpp:91-112: `for (...) STAB_ORIG(...)`) are correct.

## CommunityPatches at the shipped values

A script compared the 149 `CP_OPT` rows (code default, vanilla value, range), `dist/communitypatches.ini` and the
key tables of `docs/community-patches/communitypatches.ini.md`: no value, key name or range differs. Since v1.3
three [Stiebler] keys are new: `FixSpeechVoicePrefix=1` and `FixFoggyStormsMonthWrap=1` change Stiebler's original
behaviour by default (voice folders 10+; the 72 h rain-fog window across a month end), both are in the ini and the
doc's fix-key table; `FixFoggyStormsRainTime=0` is off. The GwxCompat removal leaves every former CP_SHARED use
unchanged; the bounded `*Of` variants give the same result for well-formed strings; KRN-60's IsMissionUnit scans
the list the markers come from; CPEnvSim's mid-month results are identical. The 101 `STAB_SWITCH` defaults in the
code equal the ini (same default in every file that declares a switch twice). Not checked: whether the native
plugins equal GWX's binary plugins (NATIVE_DLLS.md scope).

## Coverage

Read in full (the -w diff of every changed file) and clean unless a finding above names it.

**Cross-cutting**
- Random draws: no `Random32` / `RandomRange` call added or removed (the only changed call line is CPPatrolGrid's
  PickGridOf argument); draw counts on non-faulting paths unchanged except A3-SIDE-02. SH3/ sites
  (SetCampaignDate, RecoverCrew, `Begin(1, Random32())`), SdMusic KRN-45, MissionGenerator, MissionEngine checked.
- Float expressions: the STAB_SEL variants keep the original expression on the hot paths; UnitMark / FollowParent
  (COL-88) give the same values; camera per-frame maths unchanged apart from the documented B switches.
- Message traffic: MP-13 / MP-20 off by default; no change of order or reliability in the default path; MIS-10
  keeps the removal order.
- Stability.h / Stability.cpp / StabFmt.h read; a scan of all sources for a STAB macro followed by `else` or under
  an unbraced `if` / `else` / `for` (dangling-else hazard) found only A3-SIDE-17.
- UI-12 checked formats: every call site in SH3/ with a constant string id was run through a mirror of the
  checker against GWX en/de/fr and OneAlex menu.txt: all take the formatted path (computed ids not covered).

**SH3 (exe pages, 70 files)**: Game.cpp (SH3A-13/14/15/32, CNetText / CNetSettings bounds, FixMenuBarDir),
Main.cpp (screenshot rows, KRN-70 off, main-loop order), input.cpp, CareerUtils.cpp (SH3A-23/09/12/19/25),
MenuMovie.cpp, PageBarracks.cpp (SH3A-38..61, medal bonus conditions, pool clamps), PageLayout.cpp (GA-09, GA-01),
PageNetSession.cpp, PageNetSync.cpp, PageTorpedo.cpp (GA-07 clamps, GA-02/03, SH3B-37), PageShell.cpp,
PageUboat.cpp, PageLoadCareer.cpp (SH3B-06/08/09/10), PageSaveInGame, PageReplay, PageMuseum, PageHelp,
PageConsole, PageCareerHist/Main/Menu, PageFinal (SH3A-05/06; SH3A-35 off), PageTransfer, and the remaining pages
and headers (NULL and bound guards on faulting paths). Year rows (SH3B-26, SH3A-20): GWX and OneAlex Basic.cfg
cover every offered year.

**Mission / MissionEngine**: CampaignRadioMessages (MIS-21; MIS-31 off), CrewAI (MIS-61/65/66/77), MisContacts
(MIS-57..60, 67, 69, 71), MisEvTrigObj (MIS-07, 10, 20; MIS-18 off), MisFight, MisNet, MisTDC (MIS-76),
MisTargeting (MIS-62, 73; MIS-63 off), MisUnitsConfig, MisUnitsDestroyed, PlatformsInfo, SM_Mission, Logging,
UnitUtils, MissionGenerator (MIS-17, 38; no draw outside those), MissionEngine (MIS-28 off; MIS-11, 29, 01, 08).

**game**: ConfigureMan, Env, Sea, SunHalo, Terrain (SIM-226, 227), TerrainMaps, TerUtils (RLE bounds), WaterObject,
scene.cpp, gameinfo.cpp (SIM-207/208; flotilla and message clamps against GWX, GWX KC and OneAlex data; crew
clamps; save-name filter: the edit box is bounded by a 0x20 buffer; SIM-211), font.cpp.

**Menu / menubase / sh3commands**: Dials, GunSight, ListModelCtl, PageLoading, PeriscopeView (UI-33/34),
TerrainPal, SaveMsgs, SoundSM, MapGrid (UI-24 accepted as commented), MapTools (UI-39, 21, 22), NavMap,
RadioReports (UI-12, MIS-67, UI-29), UnitPicker (GD-13); menubase UI-05..16, 32, 35, 48; sh3commands UI-45 (not
re-verified beyond the fix text), UI-04 (key counts 183 / 194 of 216), UI-25, 26, 46, SH3A-32, SH3B-48.

**SH3Sim / Sim**: AIFight / AIShip (SIM-04/05/16; SIM-07, 08 off), Cannon (SIM-114, 107), SubTorpedoSys (SIM-106),
SimNet (SIM-105), WaveHeight (SIM-02), Extensible, Sensor, Submarine (SIM-11), Torpedo, KGun / DCRack / Hedgehog /
Bomb guards. Not checked against data: Funnel SIM-12.

**SH3Collisions**: COL-17 loops (identical when nothing breaks), COL-03, COL-05..12, 16, 18..21, the STAB_ZONETYPE
sites, COL-15, COL-14 (B, as documented); COL-13, 23 off. COL-22 is already noted in STABILITY_FIXES.

**SH3Controllers**: SensorData (COL-62), COL-60, FollowParent, UnitMark, GenSpeedControl, Dial, FadeObject,
Focusable3DObj, the default-on B switches (FixAllFlagModels, FixSearchlightFalloff, FixLookoutDeadAhead,
FixLookoutSweepSpeed, FixWaterCrossingDepth, FixSensorStationCount, FixIndicatorLamps) match their entries.

**EnvSim / Particles / Sensors / SimData / EffectManagers / anim / BezierWaypoint / Utils / property**: GC-02, 04,
05, 06, 07..10, 12, COL-27, 28, 30 (COL-29 switches off); COL-59, 68, 69, 88, 98; MP-23..26; the SimData MIS
guards; COL-54..58, 83, 84, 91 (off), 94, 97, 100; GE-17 / 18 (GE-16 off); COL-70..72.

**MessageNet / Multiplayer / GameService**: Message.cpp, IDManager.cpp (MP-15..22 as audit2); Client.cpp (MP-106
barrier limits 120 s / 900 s, MP-107), Master.cpp, PageModes.cpp, Replay.cpp, FileTransfer.cpp (MP-108), lobby
files, SessionInfo; MP-203, MP-206.

**FileManager / Kernel**: BigFile.cpp KRN-23 (differs only on a real hash collision; not checked against stock
data), IniFile.cpp KRN-20..22, GW-NewSection; Kernel.cpp (KRN-08, 09, FixKernelControllers), Load.cpp / cServer.cpp
(KRN-14), OTLENG_dx.CPP (CreateDrawList, GE-22; KRN-70 off), Math, MultiSample, Object, TEXMGR_dx, tga.

**camera / EventCamera / sound / state machines / rest**: camera behaviours (appended members, GD-02, 07, 09,
ClampCameraZoom, FixAxisRotationReset; GD-08 off), CameraManager, GameCameras, EventCamera (UI-38); SH3Sound
(FixSonarPingRanking, FixSinkingShipHydrophone, GE-12, SdMusic), Sound (SSource GE-06, Mp3Stream, SdPlaylist);
StateMachine / StateMachineCtl (MIS-47, MIS-48 documented); movietex, Intro, LipsSync; Modernization.cpp (the
[Display] feature, not gated by [Stability], not 1.4b behaviour); CommunityPatches (section above).

**Not covered**: runtime behaviour (nothing was run), vanilla data files, GWX / mod data beyond the checks named
above, UAC virtualisation, `src/tests` and `src/dll`.
