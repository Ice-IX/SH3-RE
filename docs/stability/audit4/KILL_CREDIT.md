# Audit 4: do the save / load and "resurrection" fixes change kill credit?

Date: 2026-11-28. Read-only: the source at HEAD (`a12d6e5`) against tag `v1.3` (the original game's behaviour) and
the diff `6947a4d..HEAD`. No build, no game run. Paths are relative to `src/silenthunter_root/silenthunter3/src/`;
line numbers are HEAD's. Scope: AI-01 `FixAIAfterLoad`, AI-02 `FixSunkShipsReturn`, and where they touch the same
paths MP-13, MP-20, `FixPortTorpedoLoadout` and A3-REV-02.

Confidence words: **confirmed** = read in the code of both versions; **plausible** = follows from confirmed code,
one link not read to the end; **needs a run** = cannot be settled by reading.

## 1. Plain summary

**Yes, in one situation, and it is a gain, not a loss. AI-02 changes no credit at all.**

1. **AI-01 (`FixAIAfterLoad`, default 1) changes credit for one class of ships: those of the start scene, sunk after
   an in-mission load.** The start scene is everything within 34 km of where the mission or patrol began (single
   mission: often the target convoy or harbour; career: the home port), for as long as the boat has not been more
   than 36 km away from them.
   * Original: such a ship has no running commander after a load, and the commander is what books a kill. The ship
     is booked only if its hull later passes 500 m depth or breaks in two. In water shallower than 500 m, without a
     break, it is **never booked**: no tonnage, no log entry, no renown, no objective or trigger, the map contact
     stays, the ship stays in its group.
   * With AI-01: it is booked when it founders (80 % flooding weight or a 60 degree list), as in a game that was
     never loaded. Same attacker rule as always (the last unit whose weapon hit it).
   * Consequences that follow: single-mission objectives and kill triggers on start-scene ships can complete after a
     load; kills by other units (escorts, batteries and aircraft work again) are booked for them; a friendly or
     neutral ship of the home port that the player sinks after a load is now booked against him (renown), which the
     original missed.
   * Nothing is booked twice and nothing is booked for a wrong attacker (section 4.3).
2. **AI-02 (`FixSunkShipsReturn`, default 1) changes no credit, no objective and no trigger** (confirmed). It acts
   only on units that already carry the kill bit. Such a unit can never be booked again in the original either
   (`OnUnitDestroyed` returns at the bit), so not rebuilding it takes nothing away. Its load-time release cannot
   book anything. Objectives and triggers do not read group membership, so the (guard-only) detach changes none.
3. **MP-13, MP-20, `FixPortTorpedoLoadout` (all default 0) and A3-REV-02: no effect on kills, tonnage, the patrol
   log or the career statistics** (confirmed for the kill path; A3-REV-02 lives in a branch the original does not
   have and only changes two flags).
4. **One weakness of the original remains, and AI-01 widens where it applies (not a regression of the fixes):** the
   "last attacker" of a ship is not stored in a save. A ship that was hit before the save and is booked only after
   the load, without a new hit, is booked for nobody. In the original this holds for ships met at sea; with AI-01 it
   also holds for start-scene ships (where the original booked nothing at all unless 500 m or a break). Section 6,
   D1. Needs a run to see how often the window is hit.

With `[Stability] Enabled=0`, or both switches 0, every path below is the original's (confirmed, section 4.6).

## 2. Per-case table

"v1.3" = the original. "HEAD" = both switches at their default 1 unless stated.

| # | Case | Credit compared with v1.3 | Confidence |
|---|---|---|---|
| 1 | Ship sunk normally, game never loaded | **Same.** AI-01 code is not reached (it runs only at the end of a load); AI-02 acts only on units that already have the bit | confirmed |
| 2a | Start-scene ship, after an in-mission load, sunk by the player, AI-01 **on** | **Different: booked** at the founder test, to the player. v1.3: booked only at 500 m or on a break; in shallow water never | confirmed (the chain); needs a run for the look |
| 2b | The same, AI-01 **off** | Same as v1.3 | confirmed |
| 2c | Ship created by the replay (met at sea), after a load, sunk by the player | Same (its commander was never stopped) | confirmed; one link plausible (AI_AFTER_LOAD.md 10.1 b) |
| 3a | Ship sinking at save time, **already booked** (0x77 in the log), loaded | Same: the replay books it again from the log, for the same killer; nothing is booked a second time. HEAD only removes the wreck's commander earlier | confirmed |
| 3b | Ship hit before the save, **not yet booked**, loaded, founders without a new hit | Met at sea: same as v1.3 (booked for **nobody**). Start scene: v1.3 books nothing (or nobody at 500 m); HEAD with AI-01 books for nobody. Player credit is none in both, except the v1.3-only chance in D1 | confirmed by reading; needs a run |
| 4 | Ship sunk and booked before the save, loaded | Same: credit list rebuilt from the logged 0x77; log texts from the saved `.clg` / `.crp` files | confirmed |
| 5 | Booked wreck despawned at 36 km, boat returns | Same credit. v1.3 and AI-02 off: it is rebuilt intact and is worth nothing. AI-02 on: it is not rebuilt | confirmed |
| 6 | Sunk convoy member / leader | Never loaded: same. After a load, start-scene convoy: v1.3 neither books nor detaches nor hands over the lead; AI-01 does all three (0x75, 0x74, 0x77), as in a game never loaded | confirmed |
| 7 | Sunk by another AI unit, by collision or grounding, no attacker | Same rule (last weapon hit; no hit = booked for nobody). After a load AI-01 lets start-scene units fire again, so they can be the last attacker, and their victims are booked | confirmed |
| 8 | Multiplayer host and client | Same. AI-01 acts only at the end of a load (single player). AI-02's skip runs on the server only, never for human boats; clients obey 0x72 as before | confirmed |
| 9 | Single-mission goals | Fed only by kills of the local player. Change only through case 2a (they can now complete after a load) and D1 | confirmed |
| 9b | Naval Academy | Same. The exam score is taken only in game mode 2; a loaded save runs as mode 6, in both versions | confirmed (whether an exam can be saved at all was not read) |
| 10 | Switch combinations | Section 4.6 | confirmed |

## 3. How a kill is recorded (both versions unless stated)

### 3.1 The one booking function

`Mission/MisUnits.cpp:813` `CMisUnitsConfig::OnUnitDestroyed(unit, killer, cause)`:

```cpp
    if (unit->m_nFlags & 1)
        return;
    int tonnage = (int)(...FindPlatform(unit))->m_fTonnage;
    SKillerCtl* ctl = (SKillerCtl*)utl::FindCtl(killer, 0x3420f55b, false);
    if (!ctl)
        return;
    sid.id = ctl->m_nNetID;
    ...
    msg->Init(m_id, (SNetEntity*)unit, sid, cause, tonnage);          // 0x77
    MsgNet::GetDefaultMessenger()->Post(msg, 0, 0);
    CUnit* killerUnit = 0;
    if (!sid.IsNil())
        killerUnit = (CUnit*)(...)->m_pIDs->FindObject(sid);
    RegisterKill(unit, tonnage, killerUnit, cause);
```

`killer` is the dying unit's **own** 3D object (`SH3Sim/AIUnit.cpp:178`: `AIHost()->Detach(m_pGroup, *(int*)((char*)m_Link.m_pTarget + 0x2c), p)`); the attacker is read from its `ColisionableObject` (+0x174, `m_nAttacker`).

`MisUnits.cpp:568` `RegisterKill` is everything a kill feeds:

```cpp
    unit->m_nFlags |= 1;
    ... m_destroyedNames.AddUnit(...); m_usedNames.AddUnit(...);
    g_pContactsMgr->RemoveContact(unit);
    if (!killer)
        return;
    ... if (m_pPlayers[slot] == killer) { m_playerDestroyed[slot].Add(...); break; }      // multiplayer score
    if (killer == m_pPlayerUnit) {
        CDestroyedUnit* d = new CDestroyedUnit(...);
        ResolveKillEvent((SUnitKilledEvent*)d);                 // objectives and kill triggers
        g_pRadioReports->OnUnitKilled(g_pSim, g_pSim->m_pMission, d);   // captain's log + crew log line
        m_destroyed.Add(d);                                     // the patrol's sunk list and tonnage tallies
    }
```

Consumers, all downstream of this function (confirmed):

* `m_destroyed` (+0x27f8): `game/gameinfo.cpp:1659` `UpdateRenownInPatrol` (tonnage, ship counts per type, the
  sunk-ships list of the patrol record, renown; called from `SH3/Pages/PageFinal.cpp:262`), `gameinfo.cpp:5275`
  `UpdateExamScore`, `Menu/RadioReports.cpp:373/444` (patrol report). Medals, promotions and the career totals are
  computed from these patrol records.
* `m_playerDestroyed[32]` (+0x2818): `SH3/Pages/PageNetResults.cpp:173`, `PageNetClassament.cpp:150`.
* `ResolveKillEvent` (`MisUnits.cpp:224`): destroy objectives (by name, by tonnage) and the three kill triggers
  (`Mission/MisEvTrigObj.cpp:73`, `:82` and the tonnage trigger). They compare the victim's unit name, class name
  and tonnage (`SUnitKilledEvent`: name +0x0c, class +0x10, tonnage +0x14). **None reads `unit->m_pGroup`.**
* `Menu/RadioReports.cpp:490` `OnUnitKilled`: the "ship sunk" line of the captain's log and the crew log.

Only the local player's kills reach the objectives, triggers and logs. A kill with another killer, or with none,
sets the bit, uses up the name and removes the map contact.

The bit is set only here, never cleared (`SimData/Units.cpp:45`, `:152` initialise it; the `m_nFlags` of
`Mission/MisNet.cpp:709` is another field, +0x7c of the despawn view), and read in the original only at
`MisUnits.cpp:815`.

### 3.2 Who calls it

1. `SH3Sim/AIShip.cpp:1846` `cmdr_AIShip::vf39`, about once a second from `cmdr_AIShip::Update`, **only while the
   commander's `running` flag is set**:

   ```cpp
        if (w >= 0.8f || ((CSimUnit *)m_nF8)->m_Frame.r.m[1][1] < 0.5f)
            Leave(0);
   ```

   (aircraft: `SH3Sim/AIAirplane.cpp:317`). `SH3Sim/AIUnit.cpp:172`:

   ```cpp
   void cmdr_AIUnit::Leave(int p)
   {
       if (m_bMaster) {
           LeaveFormation();                       // 0x75 new leader or 0x73 disband
           if (m_bMaster)
               AIHost()->Leave(m_pGroup);          // DetachFromGroup, 0x74
           AIHost()->Detach(m_pGroup, ..., p);     // OnUnitDestroyed, 0x77
       }
       m_List.Remove();
       m_pGroup->m_pCmdr = 0;
       running = false;
   }
   ```

   So a unit is always detached before it is booked: **a booked unit is a loose unit** (confirmed).
2. `SH3Sim/Hydro.cpp:337`: `if (m_bMaster && m_Frame.t[1] < -500.0f) Destroy(true);` and `:454` `Destroy`:
   `((sRefTarget **)m_p)[1]->Message(HYDRO_CLASSID, 0, 0);`, the leave message 0x2DD7AA02 to the unit record's
   commander pointer (`AIUnit.cpp:141`). It does not need `running`.
3. `Hydro.cpp:503` (the break in two): the same message with p1 1.
4. `game/gameinfo.cpp:5365`: the player's own boat is lost.
5. `Mission/MisNet.cpp:755`, the handler of 0x77 (a network client, and the replay of a save): `RegisterKill`
   directly, with the killer looked up by the id in the message.

Not a booking: the wreck removed after 30 s on the sea bed (`SH3Collisions/ColisionableObject.cpp:866`), or any
other deletion of the object. `game/scene.cpp` `~CUnitInstance` calls `OnUnitRemoved` (`MisUnits.cpp:358`), which
deletes the mission unit and books nothing.

### 3.3 The attacker

`ColisionableObject.cpp:986-992`, in `ApplyDamage`, for a hit by a weapon whose shooter has a crew link:

```cpp
        if (expl->m_pCrew) {
            int *r = (int *)expl->m_pCrew->Message(0x9B191BF3, 0x4B911073, 0);
            if (!r || !*r)
                m_nAttacker = -1;
            else
                m_nAttacker = *(short *)(*r + 0x3C);
        }
```

Other writers: the two constructors (`:1175`, `:1225`: -1) and the network copy of a hit (`:1094`). Collision and
grounding damage do not touch it. So the kill goes to **the last unit whose weapon hit the ship**, whatever sinks
it in the end; a ship nobody hit is booked with a nil id, for nobody. Unchanged by every fix.

`ColisionableObject::Serialize` (`:901`) writes three values, state, hit points, sink timer:

```cpp
    cs->SerializeInt(m_nState);
    cs->SerializeInt(*(int *)&m_fMaxHitPoints);
    cs->SerializeInt(*(int *)&m_fSinkTime);
```

The attacker is not among them, and the hit message 0x50 that carries it is not in the save log
(`SH3Collisions/SH3ColMessages.h`: `COLMSG_COMMON(CAmmoDamageMessage, 0x50, 5)`; `Multiplayer/Replay.cpp`:
`bool toC = (dest & 2) == 2;`, writer C is the `.sav`, `Multiplayer/PageModes.cpp` `CPageModeC::Load`). A load
builds every ship as a fresh clone, so **after a load every ship's attacker is "nobody" until it is hit again**
(confirmed by reading; this is the original). See D1.

### 3.4 What a load does with the credit

`Multiplayer/PageModes.cpp:339` `CPageModeB::Run`: replay the `.sav`, apply the `.isf`, mode 0, `ConfigObject(0)` on
every net object, no frame in between. The replay runs the 0x74 / 0x75 / 0x77 handlers, so the bit, `m_destroyed`,
the multiplayer lists and the objective / trigger state are **rebuilt from the log**. The log texts are then
replaced by the saved files (`MisNet.cpp:217` `CMissLogicSaveMsg::OnReceive`: `m_clg.Clear(); m_clg.Load(...)`,
likewise `.rms`, `.rmr`, `.crp`). Neither fix changes any of this.

## 4. The fixes, traced

### 4.1 AI-01: what the original loses after a load

The mechanism is in AI_AFTER_LOAD.md sections 3 and 10; the links that matter for credit were re-read:

* `SH3Sim/AIUnit.cpp:267`: `if (!((CSimController *)m_Link.m_pTarget)->m_bMaster) { running = false; return; }`
* `Kernel/Object.cpp:623`: `if (c->running) c->Action(dt);`
* v1.3 `Sim/AICmdr.h`: `virtual void Refresh() { m_n84 = 0; }` for `CSimAIShipNet`: master again, not running.

A stopped commander never reaches `vf39`. For a start-scene ship sunk after a load the original therefore has:

| Water / fate of the hull | Original | AI-01 on |
|---|---|---|
| passes 500 m | booked then (`Hydro.cpp:337`, `:454`; `Leave` runs because the commander is master again), for the last attacker; the log entry comes when the wreck passes 500 m | booked at the founder test, earlier |
| breaks in two | booked at the break | booked at the founder test or the break, whichever is first |
| shallower than 500 m, under water, 30 s on the bottom | object deleted, **never booked** | booked at the founder test |
| not fully under water (state 2 wreck) | stays for ever, **never booked**, still in its group, map contact stays | booked at the founder test |

"Never booked" means all of section 3.1 is missing: tonnage, counts, renown, sunk list, log lines, objectives,
triggers, the multiplayer list (not relevant, loads are single player), the used-up name, the contact removal, and
the 0x74 / 0x75 group messages. Confirmed by reading; SUNK_SHIPS_AFTER_LOAD.md 6.1 says the same and is right. Test D
there shows it in the game.

Which ships: AI_AFTER_LOAD.md 10.1 (start scene only; a convoy met at sea is created by the replay with one update
and keeps its commander). Re-read here: `Mission/MisUnits.cpp:740` `SpawnUnits(true)` is the only creation without a
0x72, and the load's second update is `CGameSim::Action(0)` in `LoadGame`. I did not re-derive the
`CSimNetCtl::Start` link that the document marks plausible.

### 4.2 AI-01: what the fix does

`SH3Sim/AIShip.cpp:479` `SimAIAfterLoadRefresh`, called from `CSimAIShipNet::Refresh` and `CSimAIFightNet::Refresh`:

```cpp
    if (!STAB_FIX(FixAIAfterLoad) || !c || !c->m_bMaster || !c->m_bStarted)
        return;
    ...
    if (!rec || *rec != g || g->m_pCmdr != cmdr)
        return;
    if (*(unsigned long *)((char *)g + 0xC0) & 1)   // booked as sunk: stays stopped
        return;
    if (!unit->m_pNet)
        unit->m_bMaster = true;
    c->running = true;
```

`Refresh` is reached with a started commander only from `CSimNetCtl::ConfigObject` (`SH3Sim/SimNet.cpp:255`), and
the only caller of `ConfigObject` in the tree is the end of a load (`PageModes.cpp:369`). So in a game never loaded
and in multiplayer this function does nothing (confirmed: at a spawn the commander is not started yet).

`+0xC0` is `CUnit::m_nFlags` (`SimData/SimData.h:1436`); the record the commander holds is the `CUnit` (it is what
`OnUnitDestroyed` receives).

The waypoint reshift (`MisUnits.cpp:408`, `AIShip.cpp:568`) moves waypoints of slaves during the load and touches
no booking path.

### 4.3 AI-01: twice, or for the wrong attacker?

* **Twice: no** (confirmed). Every booking goes through `OnUnitDestroyed`, which returns at the bit. After `Leave`
  the record's commander pointer is 0, so the later 500 m / break message finds no commander at all. A unit that the
  replay booked (0x77) carries the bit before `ConfigObject(0)` runs, and AI-01 does not restart its commander; a
  commander that runs anyway (a ship created by the replay, as in the original) leaves at its first `vf39` and
  `OnUnitDestroyed` returns. The 0x77 handler has no test of the bit, but AI-01 posts no 0x77 of its own and the
  session does not receive its own post (otherwise the original would double every kill).
* **Wrong attacker: no new case** (confirmed). The attacker is read at booking time from the dying ship (3.3). With
  AI-01 the booking comes earlier than in the original (founder test instead of 500 m), so a hit by somebody else
  between the two moments no longer changes the credit; that is the behaviour of a game never loaded.
* **For nobody: yes, in the window of D1.** Not new for ships met at sea.

### 4.4 AI-02: can the player lose credit he could get before?

**No** (confirmed).

* The fix tests one thing, `MisUnits.cpp:615`: `(unit->m_nFlags & 1) && unit->m_nCommander != 1 && unit->m_nCommander != 2`.
* A unit with the bit cannot be booked again in the original: `OnUnitDestroyed` returns in its first line, before
  the 0x77 and before `RegisterKill`. The resurrected ship of the original really gave no second credit, to nobody,
  whoever had the first one (the player, another unit, or nobody). Its second sinking fed no objective and no
  trigger either, because those are called only from `RegisterKill`.
* So skipping the rebuild (`MisUnits.cpp:752`, `:850`) removes an object that could not produce any credit.
* An objective or trigger that waits for unit X: if the player booked X, it fired at that moment; if somebody else
  or nobody booked X, it could never fire afterwards in the original (the bit), and cannot with the fix. No
  difference. An event that sets a new entry time for a booked unit (`MisEvTrigObj.cpp:146`, `DoUnitEntryEvent`) made the original
  rebuild a worthless ship; with the fix nothing appears. No credit either way.
* Ships that are **not** booked (the slow upright sinker of SUNK_SHIPS_AFTER_LOAD.md 3.2, the start-scene ship with
  AI-01 off) are not touched by AI-02: they come back as in the original and can be sunk for credit as in the
  original.

### 4.5 AI-02: the detach and the release

* `DetachSunkMembers` (`MisUnits.cpp:628`) acts on a group member that has the bit. By 3.2 item 1 no such member
  exists in a session (detach comes before the booking in `Leave`, and the replay repeats 0x74 before 0x77). I found
  no path that books a grouped AI unit: the other direct caller (`gameinfo.cpp:5365`) is the player's boat, which
  `MisUnitIsSunk` excludes. It is a guard (confirmed). If it ever ran it would post the original's 0x75 / 0x74 and
  book nothing; and since no objective or trigger reads group membership (3.1), it could not change one.
* `ReleaseSunkCommanders` (`MisUnits.cpp:677`, called at `SH3/Pages/PageGame.cpp:586` after request 0xCB) sends
  0x2DD7AA02 to the commander of each spawned unit **that has the bit**. `Leave` then calls `LeaveFormation` (a
  loose unit has no formation: returns), `DetachFromGroup` (`MisUnits.cpp:797`: needs `unit->m_pGroup`: nothing) and
  `OnUnitDestroyed`, which returns at the bit. **The release cannot book anything** (confirmed): the unit it is sent
  to is chosen by the very bit that stops the booking. It posts no 0x77.
* The radio filters (`Mission/CampaignRadioMessages.cpp:502`, `:529`) concern contact reports only.
* What the release changes in play: a ship that was booked on the 60 degree test and is upright again is stopped
  after a load instead of steaming on with a new commander. It was booked before and stays booked; credit unchanged.

### 4.6 Switch combinations

`Stability/Stability.h:128-136`: a switch reads as `StabOn() && StabSwitchRead(...)`, so `[Stability] Enabled=0`
turns both off.

| FixAIAfterLoad | FixSunkShipsReturn | Credit |
|---|---|---|
| 0 | 0 (or `Enabled=0`) | The original in every case. The unswitched edits are neutral: `ReportGroup` uses `leader` / `count`, which equal `group->m_pLeader` / `m_units.m_size` with the fix off; `ReleaseSunkCommanders` and `SimAIAfterLoadRefresh` return in their first line; the reshift message is not sent |
| 1 | 0 | The original, plus case 2a (start-scene ships sunk after a load are booked). Booked wrecks come back as in the original and are worth nothing. A booked start-scene unit's commander stays stopped (the `+0xC0` test), as in the original |
| 0 | 1 | The original's credit exactly. Start-scene ships sunk after a load stay unbooked, so AI-02 does not see them and they come back as in the original |
| 1 | 1 (default) | As 1 / 0 for credit; booked wrecks do not come back |

### 4.7 The other save-related fixes

* **MP-13 `FixSaveWindowMessages` (default 0)**, `MessageNet/Message.cpp:575`: holds back messages that a handler
  posts while the save window is open and puts them into the running log instead of the `.isf`. A kill is posted
  from the simulation step (`vf39`), no frame runs inside `CPageModeC::Load`, and the queue is flushed
  (`msg->vf05()`) before the `.isf` is opened. No 0x77 can be in the window. No effect on credit (confirmed for the
  kill path).
* **MP-20 `FixLargeMessages` (default 0)**, `Message.cpp:642`: only messages longer than a send stream. 0x74, 0x75
  and 0x77 are a few words long. The kill list is not stored as a message at all (it is rebuilt from the 0x77s), and
  the log texts are side files. No effect on credit (confirmed).
* **`FixPortTorpedoLoadout` (default 0)**, `game/gameinfo.cpp:2408-3043`, `SH3/Pages/PageTorpedo.cpp`: one more key
  with the torpedo arrangement in the career record. It reads and writes no statistic (confirmed by its uses).
* **A3-REV-02** (`SH3/Pages/PageCampaign.cpp:265-276`, commit 524271e): the whole block exists only with
  `FixLateWarQuit` and only when "Start patrol" is pressed in a career standing in port after 8 May 1945; the
  original shows a message box there and nothing else. The commit moved `ReInitCareerFile(NULL)` in front of the two
  assignments `m_5c8` / `m_5c9` ("Finished", "WarOver") of the last patrol's record. `ReInitCareerFile` ends in
  `ReadCareerFile` (`gameinfo.cpp:3438`), which reads every finished record back from `Careers.cfg`, tonnage, ship
  counts, renown and medals included; `SaveCareer(last, false)` then writes record `last` again. The statistics
  written are the ones just read from the same file, before and after the commit; only the two flags differ. No
  kill, tonnage or log is involved; the patrol log file is not touched here. (Confirmed for the order change. That
  the read-back and re-write of a record is value-neutral rests on the ini number formats, which I did not read:
  plausible, and it was the same before the commit and in `PageFinal`'s own use.)

## 5. Claims of the reference documents

| Claim | Result |
|---|---|
| AI_AFTER_LOAD.md 3.7: a stopped commander runs no damage check, "a sinking ship is never abandoned" | right; add: so it is never booked except at 500 m or a break |
| SUNK_SHIPS_AFTER_LOAD.md 3.2: the bit is read in one place | right |
| same, 5.4: "`OnUnitDestroyed` books nothing at all when the ship has no attacker record" | wrong as written, corrected in its section 13: it returns only without a `ColisionableObject`; with a nil attacker it books for nobody. Section 13 is right |
| same, 6.1 (heading says "With AI-01", meaning the defect AI-01 fixes): ships sunk after a load are not booked and stay in the convoy | right for the original; the heading is misleading |
| same, 4: a restored sinking ship's new commander leaves at its first update, nothing booked twice | right if it was booked before the save. If it was **not** booked, that first leave books it for nobody (D1); the document does not say so |
| GAMEPLAY_FIXES AI-02: "still credited to you, and worth nothing when sunk again" | right |
| GAMEPLAY_FIXES AI-01: does not mention that kills of start-scene ships after a load are now credited | an omission worth one sentence (it is the most visible change for the player) |

## 6. Defects

No defect was found in the code of AI-01 or AI-02: no kill can be doubled, and none is misattributed by them.

### D1 (original behaviour, widened by AI-01): the attacker is lost at a load

**Fixed behind a switch (2026-11-28): AI-03, `[Stability] FixSaveLastAttacker`, default 0.** With the switch on a save
records each hit ship's last attacker as a message of a new type (0x7E) in the `.isf`, and the end of a load puts it
back before any frame runs (Mission/LastAttacker.h, Mission/MisUnits.cpp, SH3/Pages/PageGame.cpp; entry:
[GAMEPLAY_FIXES.md](../GAMEPLAY_FIXES.md#ai-03)). Not the side file suggested below: the user decided for an entry in
the save file. With the switch off, and for saves without the entries, everything in this section still holds.

**What.** 3.3: the last attacker of a ship is neither in the `.isf` nor in the log. A ship that is hit before a
save and booked only after the load, with no new hit in between, is booked with a nil killer: the bit is set, the
name is used up, the contact goes, and nobody gets tonnage, a log line, renown or the objective. The bit then
blocks any later credit.

**Scenario.** Career, a convoy at sea. Torpedo a merchant; it settles slowly. Save before the "ship sunk" entry
appears (the booking comes at 80 % flooding weight or a 60 degree list, `AIShip.cpp:1879`, which can be minutes
after the hit). Load. The ship goes on sinking, founders, and is booked for nobody. This is the original's
behaviour for every ship met at sea (confirmed by reading; needs a run for how long the window is in practice).

**What AI-01 changes.** For start-scene ships the original did not book at all after a load, which left two rare
ways to a credit: hit the ship again after the load (the attacker is the player again) and have the hull pass 500 m
or break. With AI-01 such a ship is booked for nobody at its first `vf39` after the load if it is already past the
founder test (possible only in a save from a session that already had stopped commanders, i.e. an older save or
one made with the switch off), or later when the flooding gets there by itself. In a session that always had AI-01
on, the start-scene ships simply behave like the ships at sea. In every case a new hit by the player before the
ship founders gives him the credit, as in a game never loaded.

**Judgement.** Not a regression in the sense of "the fix takes away a kill the original gave": the original gave
none for these ships in the normal course. It is the remaining way to lose a kill around a save.

**Smallest fix (not done, a suggestion).** Keep the attacker over a save without touching the `.isf` format: at save
time write one small side file to the save set (it already has side files: `.clg`, `.crp`, `.rms`, `.rmr`, `.msf`)
with the pairs (collision controller's net id, `m_nAttacker`) of every `ColisionableObject` whose attacker is not
-1, and at the end of a load (where `ReleaseSunkCommanders` is called) put the values back. The original ignores
the extra file and a save without it loads as today. The alternative, one more value in
`ColisionableObject::Serialize`, changes the `.isf` and would have to be a default-0 save-format switch like MP-13
and MP-20. Either needs the net ids to match between session and replay, which the rest of the `.isf` already
relies on.

### Notes, not defects

* **Friendly ships of the home port.** With AI-01 a friendly or neutral ship the player sinks in port after a load
  is booked against him (`UpdateRenownInPatrol` multiplies by the side factor). The original missed it in shallow
  water. This is the never-loaded behaviour.
* **Old saves.** A save from a session with stopped commanders can contain start-scene ships that are sunk and not
  booked. Loaded with AI-01 they are booked for nobody right after the load. No credit is lost compared with what
  the original would have given in the normal course (none).

## 7. What only a run can tell

1. **Case 2a.** Single mission with ships within 34 km of the start, water shallower than 500 m. Save at once, load,
   sink one. `FixAIAfterLoad=0`: no log line, no tonnage, contact stays. `=1`: booked. (Test D of
   SUNK_SHIPS_AFTER_LOAD.md.)
2. **D1.** At sea, torpedo a ship, save before the sunk entry, load, do not fire again. Expected in the original
   and at HEAD: it sinks, no credit. Then the same with one more hit after the load: credit.
3. **Case 5.** Sink a ship where the wreck stays, go 36 km away, return. Switch 0: the ship is back and worth
   nothing; switch 1: it is not there; the tonnage list is the same in both.
4. **Not read:** whether a Naval Academy exam can be saved; the ini number formats of the career file; the id-order
   question of SUNK_SHIPS_AFTER_LOAD.md section 8 (if a replayed 0x77 ever hit the wrong unit, that unit would
   carry the bit: in the original it could not be credited, with AI-02 it would also not be rebuilt and would be
   stopped after a load. Unproven, and no sign of it in the code read here).
