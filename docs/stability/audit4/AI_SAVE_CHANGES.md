# Audit 4: AI-01, AI-02 and A3-REV-02 (changes since 6947a4d)

Date: 2026-11-28. Read-only audit by reading the source at HEAD (a12d6e5) against `v1.3` and the diff
`6947a4d..HEAD`. No build, no game run. Paths are relative to `src/silenthunter_root/silenthunter3/src/`.

Scope: `SH3Sim/AIShip.cpp`, `Sim/AICmdr.h`, `Mission/MisUnits.cpp`, `Mission/MisUnitsConfig.h`,
`Mission/CampaignRadioMessages.cpp`, `SH3/Pages/PageGame.cpp`, `SH3/Pages/PageCampaign.cpp`
(commits 524271e, 54076f2, 4df69e3, 1a3e186). Kill crediting is another agent's subject and is not covered.

Confidence words: **confirmed** (read in the source), **plausible** (follows from confirmed code, one link depends
on data or was not read to the end), **needs a run**.

## Result

Nothing serious. No crash path, no wrong offset or cast, no stale pointer, no save-format change and no
switch-off difference was found in the three fixes. Three small findings, one of them a code interaction with a
Community Patches hook, one a stale doc paragraph, one a readability note.

## Findings

### 1. AI-02 skips H.sie's wolfpack marker hook for a booked unit (low)

* **Where:** `Mission/MisUnits.cpp:850-852` (`UpdateUnits`).
* **Defect:** the new `continue` for a booked unit stands in front of
  `double d = DistanceToPlayer(unit); CP_MISUNITS_MARKER(i, unit)`. Before AI-02 every loose unit that was not
  spawned and inside its time window reached the hook; now a booked one does not.
  `cp::core::MarkerStep` (`CommunityPatches/CPHsieCoreCalc.cpp:94-116`) advances its phase only when the unit
  with **index 0** reaches the hook (first time: start collecting, second time: done).
* **Scenario:** wolfpack mod on. The first loose unit of the mission (`m_units[0]`) is booked as sunk and its
  wreck is not removed (it is a despawned record). In the session, or after any load (the replay sets the bit
  before the first unit pass), index 0 never reaches the hook again, so the phase never reaches 2: the collection
  of the parked pack boats never ends. With `[HSie] FixWolfpackDuplicateMarkers=1` (the default) this only means
  the scan goes on at every 91 s step without duplicates. With it set to 0 the same parked boats are registered
  again on every pass until the 12 slots are full, which is H.sie's own "first unit never reached" bug, now also
  reachable through a sunk unit 0. In 1.4b + H.sie the unit would have reached the hook as soon as it was
  despawned.
* **Confidence:** confirmed by reading for the hook being skipped; plausible for the effect (it needs unit 0 of
  the loose list to be a booked, unremoved wreck, and the duplicate fix off to be visible).
* **Smallest fix:** move the AI-02 test one line down, behind the marker line (`DistanceToPlayer` has no side
  effect), for example

  ```cpp
  double d = DistanceToPlayer(unit); CP_MISUNITS_MARKER(i, unit)
  if (STAB_FIX(FixSunkShipsReturn) && MisUnitIsSunk(unit))
      continue;
  ```

  `SpawnUnits` has no hook and needs no change.

### 2. STABILITY_FIXES.md still says A3-REV-02's order is "not settled; no code was changed" (doc only)

* **Where:** `docs/stability/STABILITY_FIXES.md:428` (the Notes line of the A3-SIDE-06 / SH3A-10 entry).
* **Defect:** the paragraph "**Needs a check** ... the code sets them before (PageCampaign.cpp:268-271) ... Not
  settled; no code was changed for this document" was left in when 524271e fixed the order. Line 426 of the same
  entry and `FIX_STATUS.md:595` describe the corrected order, so the entry contradicts itself.
* **Confidence:** confirmed.
* **Smallest fix:** replace the "Needs a check" sentences by one line: settled 2026-11-28 (524271e), the flags
  are set after `ReInitCareerFile`.

### 3. The kill bit is read through an untyped offset of the `SAIGroup` view (note, no defect)

* **Where:** `SH3Sim/AIShip.cpp:491` `*(unsigned long *)((char *)g + 0xC0) & 1`; `Sim/AICmdr.h:53-72`.
* The offset is right (see "checked" below), but `SAIGroup` is declared only up to +0x98 and nothing in the
  header says that the record is a 200-byte `CUnit`. A named member (`char _9c[0xC0 - 0x9C]; unsigned long
  m_nFlags; // +0xC0 CUnit::m_nFlags, bit 0: booked by RegisterKill`) would make the dependency visible to the
  next editor of `SimData.h`. Cosmetic.

## Checked and found correct

### Layouts, casts, offsets (confirmed)

* `SAIGroup` is `CUnit` and `SAIFormation` is `CUnitGroup`: `SimData/SimData.h` gives `CTypeID::m_lTypeID` +0x04,
  the coordinates +0x08 / +0x10, `CWaypointList` data / size at +0x28 / +0x2C, `m_eType` +0x4C, `m_nSide` +0x5C,
  `m_pGroup` +0x74, `m_nCrewRating` +0x98, `m_bDockedShip` +0xB5, `m_pObject` +0xBC, `m_nFlags` +0xC0;
  `CUnitGroup::m_units` data / size +0x28 / +0x2C, `m_pLeader` +0x34. All agree with the views in `Sim/AICmdr.h`
  and with the raw offsets `cmdr_AIShip::Init` already used. sh3.exe allocates 200 bytes per `CUnit`, so +0xC0 is
  inside every record a commander can be bound to (`CreateUnitObject` is the only source of unit records;
  air-strike planes are `CUnit`s too).
* `CUnit::m_lTypeID` as the commander pointer (`ReleaseSunkCommander`, `MisUnits.cpp:664`): the original uses
  the same word the same way, `obj_Hydro::Destroy` (`SH3Sim/Hydro.cpp:457`,
  `((sRefTarget **)m_p)[1]->Message(HYDRO_CLASSID, 0, 0)`). It is 0 from `CTypeID::CTypeID()` and `CUnit::Init`,
  set only at the end of a successful `cmdr_AIUnit::Init` (`AIUnit.cpp:121`), cleared by `Leave` (:181) and by the
  destructor (:61). `sVirtual::Message` is vtable slot 3 for the commander as for every `sVirtual`. No path was
  found that leaves a dead commander's address in the record.
* 0x2DD7AA02 with p1 0 is exactly the message of `obj_Hydro::Destroy`; only `cmdr_AIUnit::Message` has a case
  for it (`AIUnit.cpp:141`), reached through `cmdr_AIShip` / `cmdr_AIFight::Message`, and calls the virtual
  `Leave`. It is sent straight to the commander, not swept.
* `SIMMSG_QUERYKIND` / `SIMMSG_IID_TARGET` in `SimAIAfterLoadRefresh`: the same call and the same use of the
  result as `cmdr_AIUnit::Init` (`*(SAIGroup **)unit->Message(...)`); a unit that answered it for `Init` answers
  it here. A null answer, another record or a record whose `m_pCmdr` is not this commander all return early.
* The host interface: `CSimAIHost` +0x14 .. +0x24 are `CMisUnitsConfig`'s primary vtable slots 5-9
  (`OnWaypointReached`, `OnUnitDestroyed`, `DisbandGroup`, `DetachFromGroup`, `SetGroupLeader`), so
  `Leave` -> `LeaveFormation` (0x75 or 0x73), `DetachFromGroup` (0x74), `OnUnitDestroyed` (returns at the bit).
* `PageGame.cpp`'s local view `class CMisUnitsConfig` gains a non-virtual member; the name decorates like the
  real one and `m_sim->m_7ec` is the object's primary base, as for the existing `GetPlayerSlot`.
* `SObjectClass::SetActive(0)` in `SetupUnit` is vtable slot 9 of the object, `sRefTarget::Action(0)`: the
  controllers' `Init` does run inside `SetupUnit` in mode 3, which is what the reshift rests on.

### AI-01 (FixAIAfterLoad)

* `SimAIAfterLoadRefresh` is reached only from `CSimAIFightNet::Refresh` / `CSimAIShipNet::Refresh`, and both
  net classes are created only by `cmdr_AIFight::CreateNet` / `cmdr_AIShip::CreateNet`, so the cast to
  `cmdr_AIUnit` is safe. At a spawn (net constructor, `SIMMSG_SETNET` from `OnUnitSpawned`) the commander is not
  started: no effect in a running session. A despawn sends `SETNET` with create 0 (net deleted, no `Refresh`).
  A client, a replay (mode 2) and every unit during a load are slaves: early return. So the only effective call
  is `ConfigObject(0)` at the end of `CPageModeB::Run`.
* The order of `ConfigObject(0)` over the ID list does not matter: no frame runs before every object is master,
  so a commander set running before its unit is master is not stopped again by `cmdr_AIUnit::Update`.
* `running` is cleared on a commander in two places only (`AIUnit.cpp:182` `Leave`, :270 slave update); `Leave`
  also clears `m_pCmdr`, which the function tests. Nothing else is restarted by mistake.
* The shore battery: `unit_CostalDefense::CreateNet` is the only empty override among the classes whose code
  tests `m_bMaster`; in a session that was never loaded its unit is master from the spawn, so `m_bMaster = true`
  restores that state. A booked battery is left as in v1.3.
* The kill-bit guard (1a3e186) is right for both settings of AI-02: with AI-02 off a booked start unit's
  commander stays stopped as in v1.3; a replay-created one was never stopped and is not touched.
* The player's `cmdr_AIHumanSub` is restarted too; its `Update` is `cmdr_AIUnit::Update` only
  (`AIHumanSub.cpp:32`), as in a session without a load.
* `ReshiftWaypoints` is the waypoint loop of `cmdr_AIShip::Init` term for term (same origin object, same
  `px` / `pz` start, same fast inverse root, same `m_f16C`). It cannot shift twice: it needs `m_bStarted` (so
  `Init` has run and will not run again) and is sent once per `SetupGroup`, right after `CopyWPOnAllUnits`
  replaced the copies `Init` had shifted (`CopyWPFromUnit` deletes and re-creates the waypoints). A commander
  whose `Init` has not run yet is skipped and shifts later in `Init`. The leader and the player's unit are
  skipped on both sides. `cmdr_AIAirplane` uses `cmdr_AIShip::Init`, so it is treated the same; the battery's
  `cmdr_AIFight` ignores the id.
* The message 0xA1F7E501: sent only in mode 3 (the two load paths; `SpawnUnits(true)` in `LoadScene` and the
  replayed 0x72), never in a multiplayer session. The id occurs nowhere else in the source and in none of the
  original images in `vanilla/steam` (byte scan repeated for this audit). The receiver audit in
  AI_AFTER_LOAD.md 10.2 was not repeated class by class; the points sampled (`CSimNetCtl::Message` inert on a
  slave, the sweep being the one `ShowUnitObject` already does on the same objects) hold.
* Null cases: `u->m_pObject` is tested before the sweep (a missing model); the handler tests `m_pGroup`, `m_nF8`,
  `m_pGame`, `m_pGame->m_pScene`; `ReshiftWaypoints` tests the formation, its leader and the record.
* Performance: nothing per frame. One sweep per group member per `SetupGroup` during a load.

### AI-02 (FixSunkShipsReturn)

* The bit: `CUnit::m_nFlags` is 0 from `CUnit::Init`, set only by `RegisterKill` (`OnUnitDestroyed` and the 0x77
  handler), not loaded from a mission file. `OnUnitDestroyed` has two callers: the commander's `Leave` and
  `gameinfo.cpp:5365` for the player's own boat (commander 1, which `MisUnitIsSunk` leaves out).
* The spawn filter sits behind `if (!m_bServer) return;` in `UpdateUnits` and behind `!force` in `SpawnUnits`
  (both callers pass `true`, at a scene start). A replay or a client builds what 0x72 says, unchanged
  (`MisNet.cpp` 0x72 handler calls `SetupUnit` / `SetupGroup` directly). So no host-side decision changes a
  client, and a save holds only original message types.
* `DetachSunkMembers`: terminates (every counted unit has `m_pGroup == group`, `DetachFromGroup` then removes
  it, so the second look at the same index finds none); the `last` test avoids touching a group deleted with its
  last unit; the heir is a living member of the same group; `SetGroupLeader` before the detach keeps the group's
  leader and its waypoint block; the callers `continue` without using the stale `leader`. `i--` at index 0 is
  safe. In a normal game the function finds nothing (a booked unit is always loose), so it costs one pass over
  the members of a group that is about to spawn, every 91 s.
* `ReleaseSunkCommanders`: runs only when the mode was 3 before request 0xCB and the mission is the server again
  (`ConfigObject(0)` reached). `this` cannot be null there (`m_7ec` is used unguarded by the same function two
  lines later and elsewhere). The three loops walk backwards with index guards; the group loop compares the
  group pointer before it touches the group again, so a group deleted by a `Leave` (disband, or the last
  detach) is not dereferenced; units made loose by that are caught by the third loop; a released commander has
  no pointer left, so nobody gets the message twice. For the normal case (a loose booked wreck) `Leave` posts
  nothing for the mission: no formation, `DetachFromGroup` returns at `m_pGroup == 0`, `OnUnitDestroyed` returns
  at the bit.
* Failed loads: `Start` / `Seed` / `Run` failing before `ConfigObject(0)` leaves `m_bServer` false: no effect.
  `Run` failing after it (replay.tmp or save.tmp not opened) lets the release run on a consistent, all-master
  scene: harmless.
* Radio: `ReportUnit` / `ReportGroup` draw no random number (the chance roll is in the caller), so the per-step
  random sequence of host and clients is not changed by the switch; with the switch off `count` and `leader`
  are the original values.
* Modes: mode 2 (replay viewer), museum, Naval Academy and a multiplayer client never reach the new server-side
  code; a multiplayer host uses the spawn filter only (multiplayer has no load).
* Interaction of the two fixes: with both on, AI-01 does not restart a booked unit's commander and AI-02 then
  takes it off the record; with AI-01 off and AI-02 on the stopped commander of a start unit is still master
  after `ConfigObject(0)`, so `Leave` does its full work.

### A3-REV-02 (PageCampaign.cpp:265-278)

* `ReInitCareerFile(NULL)` ends in `ReadCareerFile`, which reads records `0 .. m_curPatrol - 1`, including
  `last`, and with them "Finished" / "WarOver" (`gameinfo.cpp:3524-3525`). Flags set before it were lost; set
  after it they are written by `SaveCareer(last, false)` -> `SaveCareerSection(last, 1, &g_careersIni)`, which
  ends in `SaveFile`. The file is the player's `Careers.cfg` (`g_PlayerName`), the same one `PageFinal` uses.
* The record is the right one: `last = m_curPatrol - 1` is the record `PageFinal` flags (`[cur][patrol]` before
  `StartNewPatrol` raises `m_curPatrol`) and the one the readers test (`PageCareerNew.cpp:134`, :213,
  `PageLoadCareer.cpp:204`, :342, `PageCareerHist.cpp:110`). So the closed career is refused by "load career"
  and shown as ended.
* The re-read also reloads the crew file of `last` and `g_PlayerRank` / `g_PlayerMedals` from the file
  (`gameinfo.cpp:3560-3563`). That discards in-port changes in memory, which does not matter for a career that
  is closed in the same step; nothing else is written (`crew` is false).
* The other career ends (death, renown, war over at a patrol end, 100 % realism without a base) go through
  `PageFinal.cpp`, which is not changed in this range: flags, then `ReloadCareerState`, whose last line saves
  record `m_curPatrol - 1`.
* The path is behind `STAB_FIX(FixLateWarQuit) && m_curPatrol > 0`; `FixLateWarQuit` has default 1 in both
  files that declare it.

### Switches

* `FixAIAfterLoad`: `AIShip.cpp:33` and `MisUnits.cpp:13`, default 1 in both. `FixSunkShipsReturn`:
  `MisUnits.cpp:14` and `CampaignRadioMessages.cpp:8`, default 1 in both. `dist/communitypatches.ini` and
  `communitypatches_onealex.ini` carry both keys with 1.
* Off (either switch 0, or `Enabled=0`): every added statement is behind `STAB_FIX`; `SimAIAfterLoadRefresh`
  and `ReleaseSunkCommanders` return on their first test; the reshift is neither sent nor answered. The code
  that remains is v1.3's.

### Docs and ini against the code

* ini text of both switches, GAMEPLAY_FIXES AI-01 / AI-02, SUNK_SHIPS_AFTER_LOAD.md section 13 and the comments
  in the code agree with what the code does (parts, order, the 34 / 36 km figures, "for the running patrol
  only", the old-save case, the multiplayer statement).
* The one mismatch is finding 2.

## Not settled by reading

* Whether the start units are really stopped by a slave update between `LoadScene` and request 0xCB, and the
  look of the reshifted convoy after a load (PLAYTEST.md sections 6 and 7 cover both).
* Finding 1's effect in a game with the wolfpack mod.
