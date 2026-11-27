# Audit 3: sh3.exe game/, Mission/, Menu/, menubase/, sh3commands/, MissionEngine/

Status: read-only audit, 2026-11-27. No source was changed, nothing was built or run. Paths are relative to `src/silenthunter_root/silenthunter3/src/`.

Scope: bugs of the original game (the non-STAB path) that are not in `BUG_AUDIT.md`, `GROUNDWORK.md` section 4 or `audit2/*.md`. Each entry lists the search that was run against those documents. None of the faulty lines has a `STAB_*` fix next to it.

How it was made: five parallel line-by-line readings (Mission part 1, Mission part 2, Menu, menubase + sh3commands + MissionEngine, game). The load-bearing lines of findings 01-11, 13 and 15-16 and of the tool-tip nit (22) were read a second time in the merge; the others (12, 14, 17-21, 23-25) rest on the first reading only. Nothing was checked in a running game or against the binaries, except where an entry says so.

Categories as in BUG_AUDIT.md: **A** = the fix only removes a crash / corruption / undefined behaviour; **B** = the fix changes something a player can notice.

## Counts

| Severity | Count | IDs |
|---|---|---|
| crash / corruption | 2 | 01, 02 |
| wrong behaviour | 16 | 03-18 |
| nit | 7 | 19-25 |
| **total** | **25** | 19 confirmed by reading, 6 plausible (02, 10, 13, 18, 24, 25) |

Several "confirmed" entries have a confirmed code defect but an effect that depends on state that was not traced (11, 17); the entries say so.

## Findings

### A3-G2-01: Shift+Delete on an unfinished ruler / compass / protractor leaves a freed point in use
* Severity: crash / heap corruption. Category A. Visible to players: yes.
* Where: `Menu/MapTools.cpp:311-319`, `CMapTool::Hide` (SH3 0x004aa4b0; not overridden by CMapRuler / CMapRange / CMapAngle), reached through `CMapTools::HideTools` (`MapTools.cpp:890-902`) from `Menu/NavMap.cpp:1223` (`CNavMapView::Action`, Delete with Shift held).
* What: `Hide` deletes every point and clears `m_drag` and `m_hover`, but not `m_40` (the point of the unfinished line that follows the mouse) nor the angle tool's `m_44`.
  * The next Draw (`MapTools.cpp:1144-1149`, `1210-1215`, `1297-1302`) runs `if (m_40) { m_drag = m_40; ... OnMove(...) }`, and `CMapTool::OnMove` writes `m_drag->m_obj->m_dX / m_dZ` through the freed point every frame.
  * The next click's NewPoint (`MapTools.cpp:1262`, `1275`, `1354`) returns the freed `m_40` as `m_drag`. A later Delete runs `CMapRuler::OnClick` on an empty list and reads through NULL.
* Trigger: navigation map, pick the ruler (or compass / protractor), click once, press Shift+Delete (or Ctrl+Shift+Delete) before the second click.
* Effect: writes into freed heap memory every frame while the map is drawn; a crash then or later.
* Confidence: confirmed by reading.
* Search: `HideTools`, `CMapTool::Hide`, `CMapRuler`, `CMapRange`, `CMapAngle`, `m_40`: only UI-21 (odd point count from a file).

### A3-G2-02: Page Down on an empty list box selects row -1 and reports a selection change
* Severity: crash (plausible) / wrong behaviour. Category A. Visible to players: rarely.
* Where: `menubase/menucontrols.cpp:3128-3135`, `MenuListBox::Action` (SH3 0x004d3130). Example consumer: `SH3/Pages/PageSaveInGame.cpp:465-468`.
* What: `m_sel = m_visible + m_top - 1; if (m_sel > m_numItems - 1) m_sel = m_numItems - 1; m_top = m_sel; m_parent->Message(0xaaaa000e, ID[0], 0);`. With no items, `m_sel` and `m_top` become -1. The Down key tests `m_sel < m_numItems - 1`, and Page Up clamps to 0; Page Down has no test.
* Trigger: a patrol with no saved game yet: Esc, Save game, hover the empty list (focus follows hover), press Page Down. Other pages with an empty focused list take the same path; their handlers were not read.
* Effect: the save page does `strcpy(m_name, m_list->GetItem(m_list->m_sel))`; `GetItem(-1)` reads the word in front of the heap array as a string pointer. A crash or a garbage save name. The list keeps `m_top = -1` until the next selection.
* Confidence: the -1 selection and the notification are confirmed by reading; the crash depends on the heap word in front of `m_items` (plausible).
* Search: `VK_NEXT`, `Page Down`, `PageDown`, `m_items[-1]`, `GetItem(-1)`, `empty list`: GA-08, SH3B-16, UI-05, UI-11 are other defects.

### A3-G2-03: Medals are awarded on the sum of running experience totals
* Severity: wrong behaviour. Category B. Visible to players: yes, in every career.
* Where: `game/gameinfo.cpp:3094-3098`, `CGameInfo::PlayerAwardMedals` (SH3 0x004e86a0).
* What: `for (i = 0; i < m_curPatrol; i++) renown += m_careers[career][i].m_41c;`, then the sum is compared with the `MedalScore%d` thresholds. `m_41c` ("Experience") is a running career total, not a per-patrol value:
  * `SaveCareer` sets the new patrol's record to `g_playerExperience` at each patrol start (`SH3/Pages/CareerUtils.cpp:1165`).
  * `UpdateRenownInPatrol` adds the patrol's renown to that record and copies it back to the global (`gameinfo.cpp:1647`, `1691`).
  * `LoadCareer` / `SetDatesForCareer` read the record as the player's total.
  So the test uses E0 + E1 + ... + En, which grows with the square of the patrol count.
* Trigger: any career after the second patrol.
* Effect: medals arrive far too early. With a start of 500 and 1000 renown per patrol against the GWX thresholds: Iron Cross 2nd class after patrol 2 instead of 3, Knight's Cross after 5 instead of 15, all seven medals after 12 instead of 80.
* Confidence: confirmed by reading (the sum in the merge; the three sites that make `m_41c` a running total by the first reading, two of them re-read).
* Search: `PlayerAwardMedals`, `MedalScore`, `m_420`, `Experience`, `m_41c`: only GAMEPLAY_FIXES line 1352 (a different medal test).

### A3-G2-04: Player rank follows unspent renown inside two windows; rank 13 is never given
* Severity: wrong behaviour. Category B. Visible to players: yes.
* Where: `game/gameinfo.cpp:1785-1806`, `CGameInfo::EvolvePlayerRank` (SH3 0x004e3290).
* What: `if (g_PlayerRenown > m_rankRenown[0] && g_PlayerRenown <= m_rankRenown[1]) g_PlayerRank = 11;` and the same for `[1]..[2]` giving 12.
  * There is no branch above `RankLevel3`: rank 13 is never assigned anywhere in the tree (the only other assignments are 10 for a new player and copies from the record). Menu string 173 exists for it and `SH3/Pages/PageTransfer.cpp:69` tests `g_PlayerRank == 13`, which is dead.
  * `g_PlayerRenown` is the spendable renown. A rank-12 player who buys a boat or upgrades and ends the next patrol inside (RankLevel1, RankLevel2] is set back to 11, with "changed rank" flagged.
  * With `inCareer == false` the flag is written to `m_patrols[0][0].m_6dd0`.
* Trigger: spend renown so that the balance falls back into the lower window, then finish a patrol; or earn more than RankLevel3.
* Effect: demotion after shopping; no promotion past rank 12, and above RankLevel3 the rank simply stops being updated.
* Confidence: confirmed by reading.
* Search: `EvolvePlayerRank`, `RankLevel`, `rank 13`, `demot`, `PlayerRank`: SH3A-19 / SH3A-35 are `UpdateCareerRank`, a different function.

### A3-G2-05: Mines are placed half a depth interval too deep
* Severity: wrong behaviour. Category B. Visible to players: yes.
* Where: `game/MineFields.cpp:115`, `CMineItem::Place` (SH3 0x0050b740).
* What: `pos.m_fY = RANDOM_PERCENT() * depthRange * 0.01 + minDepth;` with `RANDOM_PERCENT()` in [-50, 50) (`MineFields.cpp:82`), `minDepth = m_minDepth`, `depthRange = m_maxDepth - minDepth`. The band is [min - range/2, min + range/2), not [min, max]. The x/z jitter needs the centred random number; the depth does not.
* Trigger: every mine field. Examples: -12 / -6 gives -15..-9 m; -30 / -8 gives -41..-19 m; -15 / -4 gives -20.5..-9.5 m.
* Effect: the upper half of each configured band is empty and mines sit up to half a range below the configured minimum, so fields meant for surfaced or periscope-depth boats are deeper than designed.
* Confidence: confirmed by reading.
* Search: `MineFields`, `CMineItem`, `PlaceMines`, `HeightInterval`: only SIM-225.

### A3-G2-06: IsSternAspect accepts 120..300 degrees instead of 120..240
* Severity: wrong behaviour. Category B. Visible to players: yes, in normal play.
* Where: `Menu/RadioReports.cpp:243-249`, `IsSternAspect` (SH3 0x00490ac0). Callers: `RadioReports.cpp:698` (`CRadioReports::FormatContactReport`), `:837` (`AddContact`), `sh3commands/InOutCmd/MisCmd.cpp:139` (`MisCmd::ReportContact`).
* What: `limit *= 0.5f; if (IsAngleBetween(BearingTo(pos, *heading, viewer), 180.0f - limit, limit))`. The bow version above it uses `(360.0f - limit, limit)`; the stern copy should end at `180.0f + limit`. With the callers' limit 120 this is `IsAngleBetween(a, 120, 60)`, which wraps (`RadioReports.cpp:52`) and accepts everything except 60..120. The callers test the bow first (300..60), so 120..300 is "stern".
* Trigger: any contact report for a ship that shows its port beam (the boat bears 240..300 from the target's bow).
* Effect: the report uses the stern-aspect string and speech index (0x34a) for a ship crossing on its port side; the mirror case on the starboard beam correctly gets the neutral one (0x348). A quarter of all geometries. The wording of the strings was not read.
* Confidence: confirmed by reading (found independently by two readers).
* Search: `IsSternAspect`, `IsBowAspect`, `stern aspect`, `IsAngleBetween`: only MP-26 (another function) and UI-17.

### A3-G2-07: "Select tube N" commands select tube N+1; the highest number does nothing
* Severity: wrong behaviour. Category B. Visible to players: with voice commands or custom key bindings.
* Where: `sh3commands/InOutCmd/SubCmd.cpp:954-971`, `SubCmd::ExecuteCmd` (SH3 0x00512570), cases `CMD_Select_tube_1..6`; consumer `Mission/MisTDC.cpp` `CTDC::SelectTube` (0x004b6ff0); posted by `sh3commands/InOutCmd/VoiceCmd.cpp:77-82`.
* What: `case CMD_Select_tube_1: ExecuteCmd(CMD_Select_torpedo_tube, 1, 0, 0);` ... `_6: ... 6`, and `CMD_Select_torpedo_tube` calls `tdc->SelectTube(p1, true)`, which takes a 0-based index (`if (tube < 0 || tube >= GetTubeCount()) return false; ... m_nSelected = 1 << tube;`). The other users are 0-based: `Menu/PeriscopePage.cpp:215` posts `id - m_id - 0x10001`, `SelectTubeKey` does `n--`. `sh3commands/TU_MAP.md:290` notes the same bytes in sh3.exe (`push 1 / push 0xcc`).
* Trigger: voice commands on (`main.cfg [SETTINGS] VoiceCommand=Yes`), say "Prepare tube one"; or bind a key to `Select_tube_1..6` in Commands_xx.cfg (unbound by default).
* Effect: "tube one" selects tube 2, and so on. Tube 1 cannot be selected this way; the highest number is refused silently ("six" on a six-tube boat, "five" on a VII, "three" on a II).
* Confidence: confirmed by reading.
* Search: `Select_tube`, `Select_torpedo_tube`, `Prepare tube`: no entry. MIS-72 and MIS-76 are other SelectTube paths.

### A3-G2-08: Voice "Open torpedo tube" / "Close torpedo tube" always act on tube 1
* Severity: wrong behaviour (low). Category B. Visible to players: voice commands only.
* Where: `sh3commands/InOutCmd/VoiceCmd.cpp:75-76` (phrase table) and `:137` `VoiceCmd::OnVoiceCommand` (SH3 0x00515f70); `sh3commands/InOutCmd/SubCmd.cpp:910-915` and `:528` `SubCmd::SelectTubes` (0x00511990).
* What: the phrases are bound to `CMD_Open_torpedo_tube` / `CMD_Close_torpedo_tube`, whose p1 is a tube index, and every phrase is posted as `PostCommand(cmd, 0, 0, 0)`. `SelectTubes(on, 0)` takes the `tube >= 0` path. The commands for the selected tube are `CMD_Open_sel_torpedo_tube` / `CMD_Close_sel_torpedo_tube` (the Q key), which pass -1.
* Trigger: voice commands on, tube 3 selected, say "Open torpedo tube".
* Effect: tube 1 opens and is reported open; the selected tube stays closed, so the shot still pays the door delay.
* Confidence: confirmed by reading.
* Search: `voice`, `Open_torpedo_tube`, `VoiceCmd`: no entry on this.

### A3-G2-09: The quick-mission generator tests the wrong area for shallow water
* Severity: wrong behaviour (can give a grounded start). Category B. Visible to players: generated multiplayer / quick missions.
* Where: `Mission/MissionGenerator.cpp:292-321`, `CMissionGenerator::IsNearShallows` (SH3 0x004bcbb0); caller `PickTargetGroup` (0x004bdc30).
* What: the start corner is `c.m_dX = center.m_dX - 10000.0; c.m_dZ = center.m_dZ + 10000.0;`, snapped to the 200 m grid; both loops then add 0..9800 (`double x = j + c.m_dX; double z = di + c.m_dZ;`). The tested square is x in [cx - 10 km, cx), z in [cz + 10 km, cz + 20 km): north-west of the target and not containing it. (z grows northwards: `GetMapSquare` rounds latitude up.)
* Trigger: host a generated mission whose target group is near a coast.
* Effect: a group is accepted when the square 10-20 km to its north is deeper than 20 m, whatever the depth at the group, so the target and the player boats (placed 2-6 km around it at -16 m) can start in shallows or beside land to the south or east. Valid groups south of a coast are discarded, so the generator evolves another day and the date drifts.
* Confidence: confirmed by reading. The generator has no other depth test.
* Search: `IsNearShallows`, `MissionGenerator`, `shallow`: MIS-01/02/03/08/12/15/16/17/23/38 cite the file, none this function.

### A3-G2-10: The quick-mission generator shifts the start time by longitude in the wrong direction
* Severity: wrong behaviour. Category B. Visible to players: generated missions.
* Where: `Mission/MissionGenerator.cpp:768-773`, `CMissionGenerator::Generate` (SH3 0x004be820).
* What: `GetStartTime` rolls an hour for the chosen time of day. Then `float tzHours = (float)(target->m_pLeader->m_dX * 5.555555555555555e-07); AddMinutesToDateAndTime(date, hour * 100 + minute, (int)(tzHours * 60.0f), ...)` adds longitude/15 hours (x is east-positive). EnvSim treats the mission start time as zone time at the player's longitude and converts it itself (`EnvSim/SEnvMgr.cpp:2306-2308`), so local time becomes hour + lon/15. If the start time were GMT the right correction would be hour - lon/15, so the sign is wrong under either reading.
* Trigger: any generated mission away from Greenwich: -2 h at 30 W, -5 h at 75 W.
* Effect: the "time of day" option does not give that time of day: a mid-Atlantic "morning" starts at 3-6 local.
* Confidence: plausible (high). The generator arithmetic is confirmed; on the EnvSim side only the cited lines were read, not whether the player is already placed when that init runs.
* Search: `tzHours`, `GetStartTime`, `time zone`, `solar`, `Generate`: only MIS-17 and MIS-23, for other things.

### A3-G2-11: A repeated crew report re-dates the queued one with an uninitialised date and time
* Severity: wrong behaviour (uninitialised read). Category A. Visible to players: yes, as a lost or stuck report; effect depends on heap contents.
* Where: `game/gameinfo.cpp:2163-2170`, `CMsgList::Insert` (SH3 0x004e45e0).
* What: when a record with the same id already waits: `q->m_date = rec->m_date; q->m_time = rec->m_time; delete rec; return;`. `rec->m_date / m_time` are only set further down (`rec->m_date = date;`) for a record that is really inserted. `QueueMessage` (`gameinfo.cpp:5534`) does not set them, the constructor does not, and the allocation is plain malloc.
* Trigger: the same report queued again while the first still waits. Normal play.
* Effect: `GetActive` drops the waiting report as timed out (never spoken) or keeps it forever; garbage `CrtDate` / `CrtTime` also go into the save's message files.
* Confidence: the uninitialised copy is confirmed by reading; the effect is plausible.
* Search: SIM-207 (the double decrement in the same function) says the scan "only re-dates", not that the date is unset; SIM-208 is the Save loop.

### A3-G2-12: Crew message timeout is computed on HHMM numbers and ignores the date
* Severity: wrong behaviour (minor). Category B. Visible to players: slightly.
* Where: `game/gameinfo.cpp:260-266`, `CMsgList::GetActive` (SH3 0x004dba50).
* What: `(float)(time - p->m_time) <= p->m_timeout` with `time = wHour * 100 + wMinute` (`SimData/SimData.cpp:45`).
* Trigger: a report queued shortly before a full hour, or before midnight.
* Effect: crossing an hour costs 40 "minutes" (queued at hh:45 with Timeout 20, it dies at hh+1:00); after midnight the difference is negative, so an unspoken 23:50 report stays valid the whole next day.
* Confidence: confirmed by reading (first reading only).
* Search: `GetActive`, `Timeout`, `HHMM`, `midnight`: nothing for CMsgList (MIS-18 is the same class of error in the mission triggers).

### A3-G2-13: Saving drops the loaded course when the navigation map was not drawn since the load
* Severity: wrong behaviour (course lost) / NULL read. Category B (course) and A (NULL). Visible to players: yes, if the precondition holds.
* Where: `Menu/MapTools.cpp:1640-1645`, `CMapWaypoint::Save` (SH3 0x004ace40), into `DropReached` (`:1503-1525`, 0x004ac9c0).
* What: `Save` calls `DropReached` without the attach step and without Draw's `m_points` test.
  * After a load, until the map is drawn, the map points are unshared loaded copies, so `p->m_obj != w` can never match the unit's own waypoint. With `m_nCurWaypoint > 0` every point after the first is deleted and `WriteUnit` clears the unit's waypoints.
  * With `m_points == 0`, `(CMapPoint*)m_points->next` reads through NULL.
* Trigger: load a save with a plotted course, do not open the navigation map, pass a waypoint, save again.
* Effect: the saved game has lost the rest of the course.
* Confidence: plausible. Not found: where the player unit's `m_nCurWaypoint` advances (the mission engine does it for mission units).
* Search: `DropReached`, `CMapWaypoint`, `AddPattern`: only UI-22, whose fix does not touch Save / DropReached.

### A3-G2-14: Periscope / UZO target marker: mixed coordinates, right arrow at the left edge, wrong axis for "behind"
* Severity: wrong behaviour (display). Category B. Visible to players: yes.
* Where: `Menu/PeriscopeView.cpp:686-725`, `CPeriscopeView::DrawTargetMarker` (SH3 0x004b14c0).
* What:
  * `ProjectToViewport` returns a viewport-relative x (`Kernel/OTLENG_dx.CPP:1815`), and line 708 adds the left edge, but lines 700 / 703 compare it with absolute edges.
  * Every "off to the right" case sets `out[0] = 1.0f`, so the right-pointing triangle is drawn at the left edge.
  * Line 698, `out[0] = (float)Sign(v[1]);`, takes the side from the camera-space vertical component; `v[0]` is the horizontal one.
* Trigger: a selected or locked contact whose model origin is near the left edge or outside the view to the right (a close, long ship with the scope on its bow or stern).
* Effect: the off-screen arrow shows on the wrong side or not at all. No effect on the TDC.
* Confidence: confirmed by reading (first reading only). The stock scope viewport rectangle was not checked; both cases (left = 0, left > 0) are wrong as described.
* Search: `DrawTargetMarker`, `target marker`, `Sign(v`, `ProjectToViewport`: no entry.

### A3-G2-15: Navigation map fine grid: the dark vertical lines are counted from the screen edge
* Severity: wrong behaviour (cosmetic). Category B. Visible to players: at the closest zoom levels while panning.
* Where: `Menu/NavMap.cpp:1042`, `CMapView::DrawGrid` (SH3 0x004a4620).
* What: `int n = (int)(sx - ((int)(l / sx * sx) - x0) - 1.0f);`. `l / sx * sx` is `l` and `x0 = (int)l`, so n is always sx - 1 and the first line drawn is always the dark one. The y form at `:1058`, `(int)(x0 / sx) * ny`, is anchored to the map (it uses sx where sy belongs, harmless with the stock 5 x 5).
* Trigger: pan the map sideways at a zoom level that shows the fine grid.
* Effect: horizontal dark lines move with the map; vertical ones stay near their screen position and jump.
* Confidence: confirmed by reading; not seen in a running game.
* Search: `DrawGrid`: only GD-17 (the zero-cell hang).

### A3-G2-16: A sonar contact's range noise is halved again on every report
* Severity: wrong behaviour (minor). Category B. Visible to players: slightly, on the map.
* Where: `Mission/MisContacts.cpp:322-329`, `CContactsManager::UpdateContact` (SH3 0x004b3710).
* What: `if (c->m_fNoise == 0.0f) c->m_fNoise = RandomFloat(-0.1f, 0.1f); if (flags & 4) c->m_fNoise *= 0.5f;`. The noise is drawn once and kept, but the halving is applied to the stored value on every report with flag 4: after n reports it is r * 0.5^n, and after it underflows to 0 it is drawn anew. Readers: `Menu/NavMap.cpp:1931` and `2462` (the bearing line's length factor); it is also saved (`MisContacts.cpp:973`).
* Trigger: a contact held only by imprecise sensors with flag 4 in the report, over several sensor ticks.
* Effect: the map's bearing line for such a contact ends on the true range almost all the time, with a jump about every 150 reports. Contacts without flag 4 keep their +-10 %.
* Confidence: confirmed by reading.
* Search: `m_fNoise`, `fNoise`, `m_fVectorLen`, `noise`: no entry for this field.

### A3-G2-17: ReadPatrolsFile reads NbDaysInBase from the wrong ini object
* Severity: wrong behaviour (minor career data). Category B. Visible to players: possibly, as a wrong stay in port.
* Where: `game/gameinfo.cpp:3054`, `CGameInfo::ReadPatrolsFile` (SH3 0x004e7090).
* What: `m_patrols[career][idx].m_6dd4 = g_subIni_8.GetPrivateProfileInt(section, "NbDaysInBase", 0);`. Every other key in the function reads `g_patrolsIni`. `g_subIni_8` is the Patrols_0.cfg scratch object, normally closed (value 0); through `SH3/Pages/PageCareerNew.cpp:97-104` it is open on Patrols_0.cfg and that file's value is taken.
* Trigger: any read of Patrols.cfg; the value matters when `SavePatrolsSection` writes the member back.
* Effect: the key can be written back as 0 or as another file's value, and `SetDatesForCareer` (`gameinfo.cpp:2474-2476`) / `LoadCareer` (`:2293`) later read it for the port stay.
* Confidence: the wrong object is confirmed by reading (first reading only); the write-back is plausible.
* Search: `NbDaysInBase`, `g_subIni`, `Patrols_0`, `ReadPatrolsFile`: SIM-214, SH3A-34, A2-EXE-05, none on this.

### A3-G2-18: Reading the other profiles at start-up overwrites the current player's rank and medals
* Severity: wrong behaviour, plus start-up time. Category B. Visible to players: with two or more profiles.
* Where: `game/gameinfo.cpp:2771-2779`, `LoadCareerList`, into `ReInitCareerFile(names[i])` and `ReadCareerFile` (`:3379`, `:3422-3426`).
* What: for every other profile `ReadCareerFile` sets `g_PlayerMedals[k]` and `g_PlayerRank = m_careers[career][i].m_rank`, and calls `LoadCrewFile` on the current player's folder with the other profile's index. `Init` reads the rank from main.cfg (`:3597`) before `LoadCareerList` (`:3611`); only the current profile's own read repairs the globals, and it does nothing when that profile has no Careers.cfg.
* Trigger: two or more profiles, the active one without a career.
* Effect: the menu shows another profile's rank and medals, and they are saved. Each extra profile also costs a full Patrols.cfg + Careers.cfg parse and a crew load at every game start (relevant to the load-time work).
* Confidence: the code path is confirmed by reading (first reading only); the visible effect is plausible.
* Search: `LoadCareerList`, `ReadCareerFile`, `g_PlayerRank`, `g_PlayerMedals`: SIM-206, SIM-201(b), SH3A-48, none on the globals.

### A3-G2-19 (nit): ReInitPatrolsFile resets the career record instead of the patrol record
* Category A. Where: `game/gameinfo.cpp:2701-2704` (SH3 0x004f05c0).
* What: `else { ResetCareerRecord(career, m_curPatrol); m_curPatrol = 0; }`, pasted from `ReInitCareerFile`; `ResetPatrol` is never called and `m_curPatrol` is the previous profile's. No player effect found. Confirmed by reading (first reading only).
* Search: SIM-201 covers the growth code of the same function only.

### A3-G2-20 (nit): CSpeedTask::OnMessage's "order changed" test is always true
* Category B if changed. Where: `Mission/CrewAI.cpp:134-141` (SH3 0x004c3be0).
* What: `Reset(); if (m_nOrder != msg) { ...m_nSpeedCmd = 0; m_n0c = 0; }`; `Reset()` (`MisFight.h`) zeroes `m_nOrder` on the line before.
* Effect: repeating the same sonar-tracking order (0x125 / 0x126) drops the tracked contact and picks the nearest hydrophone contact again. This clear is also what empties MIS-60's raw pointer on a new order, so a fix interacts with MIS-60. Confirmed by reading (first reading only).
* Search: `CSpeedTask`, `m_nOrder != msg`: MIS-60 and MIS-65 are other defects.

### A3-G2-21 (nit): The dive alarm sounds for a crash dive order that the boat ignores
* Category B. Where: `sh3commands/InOutCmd/SoundCmd.cpp:82-84` (SH3 0x005147f0) against `SubCmd.cpp:892-898`.
* What: SubCmd acts only when the boat is above crash depth; SoundCmd sends `SNDMSG_DIVE_ALARM` for the same command with no test.
* Trigger: press C while already below crash depth. The alarm rings; depth and speed do not change. Confirmed by reading for these two handlers (first reading only).
* Search: `dive alarm`, `DIVE_ALARM`, `Crash_dive`: no entry.

### A3-G2-22 (nit): The tool tip fade-in starts at about 71 % opacity
* Category B (cosmetic). Where: `menubase/menucontrols.cpp:549-558`, `MenuLabel::GetTipAlpha` (SH3 0x004ce1c0).
* What: the fade-in arm returns `g_MenuTipTimer_g9 / (g_MenuTipFade + g_MenuTipDelay)` (0.5 / 0.7 rising to 1) instead of `(timer - delay) / fade`. The fade-out arm is right. Confirmed by reading.
* Search: `GetTipAlpha`, `tool tip`, `g_MenuTipFade`: only UI-14.

### A3-G2-23 (nit): Map key scrolling speed is 5 x the command id
* Category B. Where: `Menu/NavMap.cpp:695`, `CMapView::OnCommand` (SH3 0x004a37a0).
* What: `float v = cmd * 5.0f;` with cmd 0x4b / 0x4e / 0x51 / 0x54 gives 375 / 390 / 405 / 420 px/s for left / right / up / down. Confirmed by reading (first reading only).
* Search: `cmd * 5`, `To_left`, `scroll speed`: no entry.

### A3-G2-24 (nit): The torpedo-follow buttons test the state pointer, not the state
* Category B. Where: `Menu/PeriscopePage.cpp:219`, `CPeriscopePage::OnButton` (SH3 0x004ae1b0).
* What: `if (!VIEWP(m_view)->m_tubeState[tube])` tests an address that is never NULL here; `*m_tubeState[tube]` was probably meant. The "stop following" branch is dead, so a second click on the followed torpedo's button does not stop following. Plausible.
* Search: `m_tubeState`, `0x50001`, `torpedo-follow`: no entry.

### A3-G2-25 (nit): SetSoundVariant lists state 4 twice and never state 6
* Category B. Where: `Menu/SoundSM.cpp:148`, `SetSoundVariant` (SH3 0x00494300).
* What: the K list is `{ 1, 3, 4, 4, 7, 8, ... }`; the K / S / P lists cover every value 1..66 except 6, so in state 6 the crew sound name keeps the caller's variant letter. Plausible: whether state 6 occurs was not checked.
* Search: `SetSoundVariant`, `variant letter`: only UI-27.

## Notes outside the audited directories (not counted)

* **SimData/Mission.cpp:1158**, `CMission::CreateGroupFromRndGroupInst` (SIMDATA 0x1000a8f0): `unit->m_dReportTimer = inst->m_nReportInterval;` stores minutes in a seconds timer (the other sites use `* 60`, e.g. `SimData/Units.cpp:210`) and drops the instance's running timer. A random group that becomes a real group is due for a radio contact report at the next pass of `CMisUnitsConfig::UpdateRadioReports`, whatever its ReportPosMin. Read once; searched `ReportTimer`, `SecondsUntilReport`, `ReportPosMin`: not in the audits.
* **Mission/MisNet.cpp:204-282**, `CMissLogicSaveMsg`: the save does not carry the logic timer, the radio-report pass countdown or the air-strike countdown (a load restarts the last two), nor the queued type-1 radio messages.
* **SH3/Pages/PageCampaign.cpp:117-121** reads `m_patrols[career][idx - 1]` with `idx = m_curPatrol - 1` under `m_curPatrol != 0`: seen in passing, not verified.

## Examined and dropped (do not re-report)

* `CampaignRadioMessages.cpp:551` `ReportRandomGroup` passing speed and heading in "swapped" order: only the field names of the reconstruction view are swapped (`SimData.h:1053-1054`).
* `SubCmd::m_bMaster` / `m_bMultiplayerMaster` at +0x1fea5c is the silent-running flag: a naming error of ours, no code effect.
* `CTDC::Observe` writing `fabs(pos.m_fY)` into `m_fTorpSpeed`: the field is really the torpedo depth (default 3 m); naming only.
* `CAttackTask::Attack`'s speed wait, `CWeaponStations::EvaluateTarget`'s bearing compare, `DeckGunFire`'s kept aim error, `UpdateAirStrikes`' odds scale, `CreateAirStrike`'s degrees: suspicious, not supportable.
* `KeyCmd::LoadConfig` key flags carried to a command's later keys; `MenuStatBmpArray::Action` `% m_count`; `DrawMenuBitmap` `uv[3]`; the uneven salvo fan in `SubCmd::FireTorpedo`: no supportable defect.
* `~CGameInfoTorpedo` letting a counter reach -1; `ReadCareerFile` omitting the DeparturePoint keys; `LoadCareer(0)` zeroing the start experience: no effect found.
* Mine field / net dates are only tested when the terrain sector is built, and the terrain season comes from the mission start date: design, not counted.

## Coverage

Read in full:
* Mission/: MisTDC.cpp, MisEvTrigObj.cpp, MisUnits.cpp, MisUnitsConfig.cpp, MissionGenerator.cpp, CampaignRadioMessages.cpp + .h, UnitUtils.cpp, MisNet.cpp (creator boilerplate skimmed), MisUnitsDestroyed.cpp, SM_Mission.cpp, Logging.cpp, PlatformsInfo.cpp, MisConsole.cpp, MisTargeting.cpp, MisContacts.cpp + .h, MisSelection.cpp, ContactSettings.cpp, MisFight.cpp + .h, CrewAI.cpp.
* Menu/: MapTools.cpp + .h, NavMap.cpp, PeriscopeView.cpp, PeriscopePage.cpp, RadioReports.cpp, Gui/Dials.cpp + .h, PageLoading.cpp, SaveMsgs.cpp, Menu.cpp, SoundSM.cpp, UnitPicker.cpp, MenuCtlFactory.cpp, ListModelCtl.cpp, GunSight.cpp, MapQuad.cpp, TerrainPal.cpp.
* menubase/: menucontrols.cpp, menubase.cpp, menumanagers.cpp.
* sh3commands/: SH3Commands.cpp + .h, InOutCmd/SubCmd.cpp + .h, MisCmd.cpp, KeyCmd.cpp, InOutCmd.cpp, MenuCmd.cpp, CameraCmd.cpp + .h, SoundCmd.cpp, VoiceCmd.cpp, AI_SM_Actions.cpp.
* MissionEngine/: MissionEngine.cpp + .h (nothing new beyond MIS-01, -08, -11, -12, -28, -29).
* game/: MineFields.cpp, Locations.cpp, GameInfoSensor.cpp, TerUtils.cpp, TerHeights.h, Env.cpp, TerrainMaps.cpp, Sea.cpp, SeaFoam.cpp, ConfigureMan.cpp.

Read in part (gaps for a later pass):
* game/gameinfo.cpp: read 1-945, 1085-1147, 1240-1832, 2033-3150, 3287-3432, 3564-3700, 3938-4330, 4548-4660, 4859-5760. Not read: crew file load/save 945-1085, settings and crew template 1147-1240, head models 1833-2032, ReadCareerSectionFile 3150-3287, resets 3433-3563, Init patrol read 3700-3938, Init tail 4330-4548, saves list / LoadCrewConfig 4660-4858, Serialize and data 5760-6151.
* game/scene.cpp (all but the last 80 lines), SunHalo.cpp (to RenderPostEffect case 2), WaterObject.cpp (to the start of Render), Terrain.cpp (logic functions only; render / geometry not read).
* Menu/MapGrid.cpp: GetSquareIndex, AppendSubSquare, DrawRow9/10, DrawRegion_*, DrawGrid, Draw, head of DrawNames; the AppendSub_* / DrawPart_* / DrawLabels_* table bodies were not re-read.
* Headers: read where a member or inline body was needed, not line by line (MisUnitsConfig.h, MisNet.h, MissionGenerator.h, MisEvTrigObj.h, MisSelection.h, menucontrols.h, menubase.h, menuruntime.h, Commands.h, CommandList.h, the `*_decls.h` files).

Not read: game/font.cpp, game/SeaFFT.cpp; sh3commands/StabFmt.h (our own code).
