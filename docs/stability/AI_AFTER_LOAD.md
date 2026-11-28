# AI ships that are "dumb" after loading a save

Date: 2026-11-28. Read-only investigation: the reconstructed source at HEAD and at tag `v1.3`, plus the original
`SH3Sim.act` and `sh3.exe` (disassembly of the functions named below). No build, no game run. Paths are relative to
`src/silenthunter_root/silenthunter3/src/`; line numbers are HEAD's. The code quoted is unchanged since `v1.3`
unless stated, so it is the original game's behaviour.

Confidence words used below:

* **confirmed**: read in the source and, where an address is given, also in the original binary;
* **plausible**: follows from confirmed code, but one link was not read to the end;
* **needs a run**: cannot be settled by reading.

## 1. The symptom

(Section 10 settles which units: those created where the mission or patrol began, in a career the home port, for as long as the boat stays near them, and every shore battery; ships met later at sea are not hit.)

After loading an in-mission save, AI ships that are near the boat keep the course they had when the game was saved:
they go straight on or turn in circles. They no longer react to anything: escorts do not hunt, guns do not fire,
ships do not evade. Ships that come into range later behave normally. Vanilla and GWX.

## 2. The cause in short

Three facts of the original code together:

1. **During a load every unit is a remote copy.** The save is replayed with the machine set up as a network client,
   so every 3D unit is created as a "slave" (`m_bMaster = false`). At the end of the load all objects are switched to
   "master" in one pass.
2. **An AI commander that runs once on a slave unit switches itself off for good.** `cmdr_AIUnit::Update` clears the
   controller's `running` flag when its unit is not the master copy. The engine never calls a controller whose
   `running` flag is clear, so the commander cannot switch itself on again.
3. **The switch back to master does not switch the ship commander on again.** The network side of the commander is
   meant to do that in `Refresh` (`CSimAIUnitNet::Refresh` and `CSimAIFightNet::Refresh` do). The ship commander's
   network class `CSimAIShipNet` overrides `Refresh` with a body that only clears its own counter and does not call
   the base. This is a bug in the original (a forgotten base call).

Whether a commander is hit depends on how often its object is updated while it is still a slave. The first update
only initialises the commander (`Init`); a second one runs `Update` and stops it. The load gives exactly two such
updates to **every unit that exists when the mission scene is built**, that is every unit within 34 km of the boat's
position at mission start. Units created later by the replay get one update and survive.

A ship whose commander is stopped keeps its last rudder order and engine order, which come back from the save. Nothing
steers it, looks out, aims the guns or drops depth charges any more.

A second, separate case has the same effect on **shore batteries**: their unit controller has no network side at all,
so the switch to master never reaches it. It stays a slave for ever, and its commander stops itself on the first frame
after the load.

## 3. The chain, link by link

### 3.1 A load runs as a network client (confirmed)

`Multiplayer/PageModes.cpp:280` `CPageModeB::Start` (request 0xC9, sent by the load pages):

```cpp
    idm->SetCrtWorld(0);
    ((IIDManagerNet *)idm)->SetLocalMachine(0);
    ((IIDManagerNet *)idm)->SetServer(false);          // :320
```

The master's mode is 3 while a save is loaded (`SH3/Pages/PageLoadInMission.cpp:213`, `PageLoadCareer.cpp:669`:
`mp->SetHost(3)`).

### 3.2 Units spawned in mode 3 are slaves (confirmed)

`Mission/MisNet.cpp:340` `CMisUnitsConfig::OnUnitSpawned`, called from `CGameSim::CreateUnitObject`
(`game/scene.cpp:242`):

```cpp
    if ((unit->m_nCommander == 1 || unit->m_nCommander == 0 && m_net.m_n2c20 == m_net.m_nLocalSlot)
        && GetMultiplayerMaster()->GetMode() != 2 && GetMultiplayerMaster()->GetMode() != 3)
        local = true;
    else
        local = false;
    ...
    ShowUnitObject(obj, true, local);
```

`ShowUnitObject` (`Mission/MisUnits.cpp:193`) sends message 0xF2127783 (`SIMMSG_SETNET`) with `{master, create}` to
every controller of the unit. `CSimController::Message` (`SH3Sim/Sim.cpp:219`, original 0x10001440):

```cpp
    case SIMMSG_SETNET: {
        bool *a = (bool *)p1;
        CSimNetCtl *net = m_pNet;
        if (a[1]) {
            m_bMaster = a[0];
            if (net)
                net->Refresh();
            else
                CreateNet();
            return 0;
        }
```

So in mode 3 every sim controller of every unit, the player's boat included, gets `m_bMaster = false` and its network
side.

### 3.3 In mode 3 a new unit is updated once at once (confirmed)

`Mission/MisUnits.cpp:384` `CMisUnitsConfig::SetupUnit`:

```cpp
    unit->m_pObject = g_pSim->CreateUnitObject(unit, unit->m_pszClass);
    if (unit != m_pPlayerUnit && GetMultiplayerMaster()->GetMode() == 3)
        ((SObjectClass*)unit->m_pObject)->SetActive(0);
```

The name `SetActive` is a reconstruction and it is misleading. The call is slot +0x24 of the unit's `sObject`, which
is `sObject::Action(float)` (`Kernel/Kernel.h:439`: "vtable: + [9] Action"). Original, sh3.exe 0x4BA5E4:
`mov ecx,[esi+0xBC]; mov eax,[ecx]; push 0; call [eax+0x24]`. So this is `obj->Action(0.0f)`: every controller of the
new unit runs once. For a sim controller the first run is `Init` (`SH3Sim/Sim.cpp:196`):

```cpp
void CSimController::Action(float dt)
{
    if (m_bStarted) {
        Update(dt);
        sRenderController::Action(dt);
        return;
    }
    switch (Init()) {
    case 0:
        m_bStarted = true;
```

After this call the commander is started, still running, and a slave.

### 3.4 The units of the mission start get a second update (confirmed)

`game/scene.cpp:751` in `CGameSim::LoadScene`:

```cpp
    m_units->m_d28 = 0.0;
    m_units->SpawnUnits(true);
    m_units->m_d28 = 20000.0;
```

`SpawnUnits(true)` (`Mission/MisUnits.cpp:633`) creates every unit and group within 34 km of the player
(`d < 34000.0 && d > m_d28`) through `SetupUnit` / `SetupGroup`: first update, as in 3.3.

Then `SH3/Pages/PageGame.cpp:471` `CPageGame::LoadGame` (original 0x44CD65: `push 0; call [eax+0x24]` on the sim):

```cpp
    g_pGame->m_sim->LoadScene();
    ...
    g_pGame->m_sim->Action(0);                         // :482
```

`CGameSim::Action` (`game/scene.cpp:1376`) runs one sub-step even with `dt == 0` and updates every unit object in it:

```cpp
        for (sObject *o = STAB_SEL(m_814 ? m_814->sibling : 0, m_814->sibling); o; o = next)
        {
            next = o->sibling;
            o->Action(step);                           // :1424
        }
```

The unit objects are in that chain because their first update moved them there (`CSimController::Init`,
`SH3Sim/Sim.cpp:178`). This is the second update: the commander is started, so `Update(0)` runs.

### 3.5 The second update stops the commander (confirmed)

`SH3Sim/AIUnit.cpp:267`, original 0x1001E5A0 (`mov ecx,[esi+0x84]; mov al,[ecx+0x50]; test al,al; jne ...;
mov byte ptr [esi+0x3C],0; ret`):

```cpp
void cmdr_AIUnit::Update(float dt)
{
    if (!((CSimController *)m_Link.m_pTarget)->m_bMaster) {
        running = false;
        return;
    }
```

`cmdr_AIShip::Update` (`SH3Sim/AIShip.cpp:470`) calls it first and returns when `running` is clear. A controller with
`running == false` is skipped by the engine (`Kernel/Object.cpp:615` `sObject::Action`: `if (c->running)
c->Action(dt);`), so `Update` is never entered again.

On a real network client this is the intended behaviour: the commander runs only on the machine that simulates the
unit.

### 3.6 The end of the load makes everything master, but not running (confirmed)

`Multiplayer/PageModes.cpp:339` `CPageModeB::Run` (request 0xCB, from `CPageGame::ResetAlpha`,
`SH3/Pages/PageGame.cpp:581`, after `LoadGame`): it dispatches the whole `.sav` and then the `.isf` in two loops
without any frame in between (`Sync`, :253), sets mode 0, and then:

```cpp
            if (o && (sl = (MsgNet::ISaveLoad *)o->GetInterface(0xdc4d7b64, 0)) != 0)
                sl->ConfigObject(0);                   // :369
```

`CSimNetCtl::ConfigObject` (`SH3Sim/SimNet.cpp:255`, original 0x1002D3A0):

```cpp
        a[0] = cfg == 0;
        a[1] = 1;
        m_pCtl->Message(SIMMSG_SETNET, (unsigned int)a, 0);
```

That is `m_bMaster = true; net->Refresh();` (3.2). The commanders' `Refresh` is where `running` is set again
(`Sim/AICmdr.h:108` and :126, original 0x100246B0):

```cpp
    virtual void Refresh()
    {
        CSimController *c = m_pCtl;
        if (c->m_bMaster)
            c->running = true;
        else if (c->m_bStarted)
            c->running = false;
    }
```

But the ship commander creates a `CSimAIShipNet` (`SH3Sim/AIShip.cpp:403`, original 0x100196F0, vftable 0x10036D18),
and that class overrides the slot (`Sim/AICmdr.h:144`):

```cpp
    virtual void Refresh() { m_n84 = 0; }              // 16 (0x1002d580; P10: the original's override)
```

Original: slot 16 of vftable 0x10036D18 is 0x1002D580, whose whole body is `mov dword ptr [ecx+0x84],0; ret`. Slot 16
of `CSimAIFightNet` (0x10036920) and `CSimAIUnitNet` (0x10036810) is 0x100246B0. So for `cmdr_AIShip` the switch to
master sets `m_bMaster` and leaves `running == false`. Nothing else in SH3Sim or sh3.exe sets a commander's `running`
flag. The rebuild noticed the override (`docs/dll-rebuild/P10.md:63`) but not its effect on a load.

`cmdr_AIAirplane` and `cmdr_AIHumanSub` derive from `cmdr_AIShip` and do not override `CreateNet`
(`SH3Sim/AIAirplane.cpp:27`, `AIHumanSub.cpp:19`), so aircraft have the same net class and the same defect. The
player's boat is not hit: `SetupUnit` skips it, so `LoadGame`'s update is its first one (`Init` only).

### 3.7 What the ship does without its commander (confirmed for the state, plausible for the look)

The ship's state comes back from the `.isf`. `CSimShipNet::SerializeState` (`SH3Sim/SimNet.cpp:826`) restores position,
momentum, the rudder order and rudder state (`m_2D4.m_n1C[0..3]`) and the engine records (`SimSerShipRec`: the shaft
orders). The physics (`unit_Ship`) keeps running with these values. The rudder and throttle are only ever written by
the commander (`cmdr_AIShip::vf37`, `SH3Sim/AIShip.cpp:1467`: `Message(0, rudder)` and `Stop(...)` at its end), so:

* rudder amidships at the time of the save: the ship runs straight on for ever;
* rudder over at the time of the save (a turn to a waypoint, a zigzag leg, station keeping, an attack run): it
  circles;
* no detection scan (`vf30`), no gun or searchlight assignment (`vf33`), no target choice, hunt groups or depth-charge
  runs (`vf35`, `vf32`, `SimAIShipAttack`), no collision avoidance (`vf38`), no damage check (`vf39`: a sinking ship
  is never "abandoned").

The ship is still a valid target and contact for others: `m_pGroup->m_pCmdr` and the commanders' list entry stay.

### 3.8 Shore batteries: the unit stays a slave (confirmed)

`SH3Sim/CostalDefense.cpp:37`:

```cpp
    virtual void CreateNet() {}
```

Original: slot 24 of `unit_CostalDefense`'s vftable 0x10033D40 is 0x10026810, a bare `ret`. The unit has no network
object, so it has no ID, `ConfigObject(0)` never reaches it and its `m_bMaster` stays `false` after the load. Its
commander (`cmdr_AICostalDefense`, a `cmdr_AIFight` with `CSimAIFightNet`) is switched on correctly by `Refresh`, and
then `cmdr_AIUnit::Update` (3.5) switches it off again on the first frame because the unit is still a slave. This
hits every shore battery that exists at the end of the load, whether it was created at the mission start or during
the replay.

## 4. Why later units are fine (confirmed)

* A unit created **after** the load is created in mode 0: `OnUnitSpawned` gives `local = true`, the controllers are
  masters from the start, `SetupUnit` does not call `Action(0)`.
* A unit created **during** the replay (message 0x72 `CCreate3DInstMsg`, `Mission/MisNet.cpp:720`, dispatched inside
  `CPageModeB::Run`) gets the one update of `SetupUnit` (`Init`). No other update follows before `ConfigObject(0)`:
  `Sync` only pumps the messenger, and the only caller of `CGameSim::Action` during a load is `LoadGame`, which ran
  before. `CSimNetCtl::Start` (`SH3Sim/SimNet.cpp:307`) would update the object again only for a controller that is
  not started yet, and after `SetupUnit` the two sim controllers on a ship's root object (`unit_Ship`, `cmdr_AIShip`;
  checked in stock `NDD_C&D.sim`) are started. So its commander is still running when it becomes master.

So by reading, the ships hit are those that were within 34 km of the boat **at the start of the mission** and are
still the same 3D objects when the game is saved. In a single mission that is typically the convoy or task force the
mission is about. In a career patrol it is the traffic around the home port. See section 7 for what this leaves open.

## 5. Lesser effects of a load on AI units (all confirmed by reading, none makes a ship "dumb")

* **The commander's tactical state is not saved.** The `.isf` holds the group record (position, heading, speed,
  waypoint index: `CSimAIUnitNet::SerializeState`, `SH3Sim/SimNetEx.cpp:236`) and the fight commander's flags, scan
  timer and contact list (`CSimAIFightNet::SerializeState`, :284). `CSimAIShipNet` has no `SerializeState` of its own,
  so the order list, the hunt / search groups, the chosen target, the "evading a torpedo" state, the attack-run state
  and the remembered damage level start empty. A live commander rebuilds them from the restored contacts at its next
  scan (`vf35` calls the leader's `vf32` for every contact), with newly drawn roles. An escort that was in an attack
  run starts over.
* **Contact ages are reset.** Each restored contact gets `p->m_n10 = 0` (`SimNetEx.cpp:384`), so a contact that was
  nearly lost has the full "Lost contact time" again.
* **Formation members lose their sideways waypoint shift.** Normally all units of a group are created, the leader's
  waypoints are copied to them (`SetupGroup`, `Mission/MisUnits.cpp:397-401`: `CopyWPOnAllUnits`), and on the next
  frame each ship commander's `Init` moves its copy sideways by its station offset (`SH3Sim/AIShip.cpp:411`). In
  mode 3 `Init` runs inside `SetupUnit`, before `CopyWPOnAllUnits`, so the copies stay unshifted. Station keeping does
  not use them; they matter for the 1 km waypoint test and when a ship later steers alone.

## 6. Existing fixes

No stage-2 fix touches this. SIM-04, SIM-16 and SIM-116 (FIX_STATUS.md) are in the same files but concern a missing
leader commander and `Init` failures. `Sim/AICmdr.h:144` carries the override as the original has it.

## 7. Not settled, and the test that settles it

1. **Are units that the replay created really unaffected in the game?** Reading says yes (section 4). The symptom as
   players describe it ("ships near the boat when loading") would also cover a convoy met in mid-ocean in a career,
   which the replay creates. If such ships are dumb too, there is another update of a slave unit, or another cause,
   that I did not find. Test A decides it.
2. **Career loads:** I assumed the patrol's scene is built with the boat at the patrol's start position (the port), as
   the message log is replayed from the patrol start. Not read in `gameinfo.cpp`.
3. **The exact look** (how many ships circle) depends on the rudder at the time of the save. Needs a run.

Tests (original 1.4b or our build, no fix):

* **Test A, single mission with ships close at the start** (within 34 km): start, save at once, load. Expected: these
  ships hold course, do not zigzag when a torpedo passes and do not fire at a surfaced boat. Then let a unit that was
  farther than 34 km at the start come into range, save and load again. Expected: that unit still reacts, the first
  ones do not.
* **Test B, career:** meet a convoy at sea, save while it is within 34 km, load. Expected by reading: the escorts
  react (with a fresh tactical state). If they are dumb, item 1 above is open.
* **Test C, shore battery:** save and load within gun range of a defended port by day, surfaced. Expected: the battery
  never fires after the load; it does in a mission played without loading.
* A direct check without playing: after a load, read `running` (+0x3C) and `m_bMaster` (+0x50) of the `cmdr_AIShip`
  controllers in a debugger or with a temporary log line in `CPageModeB::Run` behind the `ConfigObject` loop.

## 8. What a fix has to do

None of the options changes a save file. The stopped state is not stored anywhere: it is produced again at every load.
Saves written by the original or by a session that already had dumb ships load correctly once the fix is in (the ships
then steer back to their waypoints from wherever they drifted).

1. **Ship commanders (the main fix), SH3Sim, at load time.** Make `CSimAIShipNet::Refresh` do what its base does:

   ```cpp
   virtual void Refresh() { m_n84 = 0; STAB_DO(CSimAIFightNet::Refresh()) }
   ```

   with a guard so that a commander that has left its unit is not started again (`Leave` also clears `running`,
   `SH3Sim/AIUnit.cpp:172-183`): only when `m_pGroup && m_pGroup->m_pCmdr == the commander`. `Refresh` is called only
   from `SIMMSG_SETNET`, that is at spawn and at the end of a load in single player, so nothing else changes. It also
   repairs a host change in multiplayer, where the same defect must exist.
2. **Alternative or addition, SH3Sim.** `cmdr_AIUnit::Update` returns while its unit is a slave without clearing
   `running`. The commander then starts by itself as soon as the unit is master. This costs one early-out call per
   commander and frame on network clients and in replays. It does not need the guard of option 1.
3. **Shore batteries.** The unit has to become master. Either in SH3Sim (when a commander's net is refreshed as
   master and its unit has no network side, set the unit's `m_bMaster` too), or in sh3.exe (after request 0xCB in
   `CPageGame::ResetAlpha`, send `ShowUnitObject(obj, true, true)` to every spawned unit: it sets `m_bMaster` on every
   controller, also those without a network side, and refreshes the nets as `ConfigObject(0)` already did). With
   option 2 in place the battery's commander then starts on the next frame; with option 1 alone the SH3Sim variant is
   needed.
4. **Optional, small:** redo the waypoint shift of section 5 after a load (run the shift of `cmdr_AIShip::Init` once
   more after `CopyWPOnAllUnits` in mode 3). Saving the ship commander's tactical state would need new data in the
   `.isf` (a save-format change) and is not needed for the symptom.

Avoiding the second update instead (not calling `Action(0)` in `LoadGame` in mode 3, or dropping the one in
`SetupUnit`) is not a good fix: the player's boat needs `LoadGame`'s update to be initialised before the replay, and
the units need theirs so that the replayed and saved state has started controllers to land on.

Multiplayer and replays: options 1 and 3 only act where a controller becomes master, which on a client or in a replay
playback (mode 2) never happens; option 2 does not change what a slave commander does.

## 9. Fix (2026-11-28)

Implemented as **AI-01**, one category B switch `[Stability] FixAIAfterLoad`, default 1 (the user's decision). The
player-facing entry is [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ai-01); the tests of section 7 are in
[PLAYTEST.md](PLAYTEST.md) section 6. Not tried in the game.

* **Ships and aircraft (option 1 of section 8).** `CSimAIShipNet::Refresh` (`Sim/AICmdr.h`) keeps `m_n84 = 0` and
  calls `SimAIAfterLoadRefresh(m_pCtl)` (`SH3Sim/AIShip.cpp`). For a started commander that is master it sets
  `running = true`, but only if the commander still drives its unit: the unit's live record (asked from the unit
  with SIMMSG_QUERYKIND 0x4B911073) is the commander's `m_pGroup` and its `m_pCmdr` is this commander. `Leave`
  clears that pointer, so a commander that has left its unit stays stopped. The slave half of the base's `Refresh`
  (`running = false` for a started slave) was not added: a slave is not touched at all.
* **Shore batteries (option 3, the SH3Sim variant).** `CSimAIFightNet::Refresh` calls the same function after its
  original body. When the commander is master, started and still drives its unit, a unit controller without a
  network side gets `m_bMaster = true`. `unit_CostalDefense` is the only unit class without one. The original
  `Refresh` has already set `running`, so the battery's commander runs from the next frame on. The sh3.exe sweep
  was not used: it would send SIMMSG_SETNET a second time to every controller of every unit (the collision
  controllers listen to the same id), run every `Refresh` twice and call `CreateNet` on every controller that has
  no network side.
* **Waypoint shift (option 4).** `CMisUnitsConfig::SetupGroup` (`Mission/MisUnits.cpp`) sends, in mode 3 only and
  after `CopyWPOnAllUnits`, the new message SIMMSG_AI_RESHIFT (0xA1F7E501) to the object of every unit of the group
  but the leader. `cmdr_AIShip::Message` answers with `ReshiftWaypoints()`: the waypoint loop of `Init` with the
  station offset `Init` stored. It is done there and not at the end of the load because at that point the leader's
  record and the world origin are still the ones `Init` used; at the end of the load both have moved.
* **Option 2 was not used** (it changes what a slave commander does on every frame on network clients).
* **Multiplayer and replays.** Parts 1 and 2 act only on a commander whose `m_bMaster` is set, which a client's
  copy of a host unit and a replay's units (mode 2) never have. Part 3 is sent only in mode 3, which only the two
  load pages set. With the switch off, or `[Stability] Enabled=0`, the function returns at once and the message is
  not sent.
* **Open points of section 7.** The fix does not depend on them: it restarts any stopped commander that still
  drives its unit when it becomes master, whether the unit came from the mission start or from the replay, in a
  single mission or a career. Still to be seen in the game: tests A, B and C.

## 10. Follow-up: which units, and the reshift message

Date: 2026-11-28. Read-only: the source at HEAD (`Mission/MisUnits.cpp` differs from `v1.3` only by the 14 lines
of AI-01, so the spawn code quoted here is the original's), the original images for the id scan. No build, no
game run. This section settles items 1 and 2 of section 7 by reading; test B is still worth doing.

### 10.1 Which units the original breaks

**Answer.** A load builds the scene of the mission's or patrol's **start** (the boat at its start position, the
start date and time), and only then replays the save. The units this start scene contains get two updates as
slaves and lose their commander. Every unit that comes into being later comes from the replay, gets one update
and keeps it. In a career the start position is the home port. So the original breaks the ships of the home
port, and only while the save is made before the boat has left them behind; a convoy met at sea is not broken.
This is the user's recollection ("harbour units yes, convoys at sea no").

**(a) Where the boat is when the scene is built (confirmed).**

* The load pages set mode 3 and send request 0xC9 (`SH3/Pages/PageLoadCareer.cpp:669-670`,
  `PageLoadInMission.cpp:213-222`). `CPageModeB::Start` copies the save's `.psc` over `PlayerSettings.cfg`
  (`Multiplayer/PageModes.cpp:304-307`; `GetDataPath()` is `<user>\data\cfg`, `FileManager/UserPath.cpp:53-57`):

  ```cpp
      sprintf(name, "%s/%s.psc", p->m_pPath, p->m_pFile);
      sprintf(src, "%s/PlayerSettings.cfg", GetDataPath());
      if (conv->ConvertFile(name, src))
  ```

  The `.psc` is the `PlayerSettings.cfg` of the moment of the save (`PageModes.cpp:520`). Nothing rewrites the
  boat's position in that file during a patrol: `DeparturePointLong / Lat / Heading` are written only by the base
  menus (`SH3/Pages/CampaignUtils.cpp:477-499`, `CareerUtils.cpp:1014-1028`: the flotilla base's unit in
  `Campaign_LND.mis`, or the stored departure point).
* `CGameSim::LoadScene` (`game/scene.cpp:666-667`) then calls `LoadMission` and `SetupPlayerUnit`. For a career
  load (game mode 7) `CGameInfo::LoadMission` (`game/gameinfo.cpp:2153-2163`) reads the three campaign layers
  only, and `CMisUnitsConfig::SetupPlayerUnit` (`Mission/MisUnitsConfig.cpp:40-58`) takes the start date and time
  (`CrtYear` .. `CrtMin`) and the boat's position from that file:

  ```cpp
          double lon = ini.GetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLong", 0.0);
          double lat = ini.GetPrivateProfileDouble("PLAYER_SUBMARINE", "DeparturePointLat", 0.0);
          ...
          CUnit* unit = new (...) CUnit((EUnitType)200, "German", cls, name, (EUnitSide)2, (EUnitCommander)1, ...
                                        lon, lat, 0.0f, heading, 0.0f, 0, (ECrewRating)3);
  ```

  So the scene is the patrol's start: the boat at the departure point (the home port), the campaign as it was
  at the patrol's start date. The assumption of section 4 was right.
* `SpawnUnits(true)` with `m_d28 = 0` (`scene.cpp:751-753`, `Mission/MisUnits.cpp:647-684`) then creates every
  loose unit and every group (by its leader) of the scripted and land layers whose time window contains the start
  time and that lies within 34 km of that point: the naval base and the shore installations of the port (land
  layer), the docked ships, the harbour traffic and the escort that leads the boat out (scripted layer). No
  random-layer traffic: a random group becomes a mission group only in `SpawnRandomGroups` (`MisUnits.cpp:281`,
  server only) or by its message 0x70. Illustration (GWX data, approximate count, not the stock campaign):
  around Wilhelmshaven on 1 Oct 1939 the land layer has the base and 13 shore installations (type 408), the
  scripted layer about 20 docked ships and a few moving ones within 34 km.
* Each of these units gets update 1 in `SetupUnit` (`obj->Action(0)`, section 3.3) and update 2 in `LoadGame`
  (`g_pGame->m_sim->Action(0)`, section 3.4; `CGameSim::Action` does not return early for `dt == 0` and runs one
  sub-step). Nothing between `LoadGame` and request 0xCB updates the scene (`CPageGame::ResetAlpha`,
  `SH3/Pages/PageGame.cpp:535-581`; the only `m_sim->Action` of the load is `PageGame.cpp:482`). **Two updates as
  slaves: the commander is stopped** (section 3.5).

**(b) How units met later come back (confirmed, one link plausible).**

* While a save loads this machine is not the mission server (`MisUnits.cpp:511`:
  `m_bServer = ... GetMode() != 2 && GetMode() != 3`), so nothing spawns by distance during the replay:
  `SpawnRandomGroups`, `ReleaseDistantUnits` and `UpdateUnits` return at once (`MisUnits.cpp:283`, `:616`, `:741`),
  and `SpawnUnits` is called nowhere else. There is no "34 km bubble" moving with the boat during the
  fast-forward. `m_bServer` becomes true again in `CMisUnitsConfig::ConfigObject(0)` (`Mission/MisNet.cpp:74-79`)
  at the end of the load.
* What moves the mission forward in the replay are the recorded messages (`CMisUnitsConfig::HandleMessage`,
  `Mission/MisNet.cpp:679-730`): 0x6F runs one step of the mission logic, 0x70 turns a random-group instance
  into a group, 0x72 creates the 3D units and 0x71 removes them:

  ```cpp
      case 0x71: { ...
          if (((CUnit*)unit)->m_pGroup)
              ReleaseGroup(((CUnit*)unit)->m_pGroup);
          else
              ReleaseUnit((CUnit*)unit);
      case 0x72: { ...
          if (unit->m_pGroup)
              SetupGroup(unit->m_pGroup);
          else
              SetupUnit(unit);
  ```

  These were recorded when the game was played: `UpdateUnits` posts 0x72 for every unit or group that comes
  within 34 km (`MisUnits.cpp:752-769`), `ReleaseDistantUnits` posts 0x71 for everything farther than 36 km
  (`MisUnits.cpp:621-640`). The units of the mission start were created without a message (`SpawnUnits(true)`:
  `if (!force)` around the post), which is why the load has to build them itself.
* So a convoy met at sea, and every other unit near the boat at save time that was not in the start scene, is
  created by its 0x72 inside `CPageModeB::Run`: `SetupUnit` gives it update 1 (`Init`). No update 2 follows:
  `Sync` (`PageModes.cpp:253-273`) only moves the replay clock and pumps the messenger; the `.isf` state lands
  on started controllers. **One update as a slave: the commander is still running when `ConfigObject(0)` makes
  it master, and it works after the load.**
* The one link not read to the end (plausible): `CSimNetCtl::Start` (`SH3Sim/SimNet.cpp:307-316`) updates the
  controller's object twice more when a state or a network message arrives for a controller that is not started.
  That would be a second update of the commander only if a sim controller on the unit's **root** object were
  still not started after `SetupUnit`. The `Init`s that can ask for a retry (return 2) are the gun's and the
  turret's (`SH3Sim/Cannon.cpp:344`, `Turret.cpp:234`), which sit on child objects; `Start` on them updates the
  child's subtree only (`sObject::Action`, `Kernel/Object.cpp:615-630`, goes down, not up). Checked for the
  classes, not for every model file of every mod.
* The start units do not stay for ever either: when the boat has left them more than 36 km behind, the recorded
  0x71 destroys their objects during the replay. If the boat comes back later (the return to port), they are
  created again by a recorded 0x72 with one update, and work.

**(c) A single mission (confirmed).** The save's `.msf` is a copy of the mission file as it was started
(`SH3/Pages/PageSaveInGame.cpp:370-372`: `Write(g_LastMission, path)`), written back to `data/mission.mis` before
the load (`PageLoadInMission.cpp:215-218`). `LoadMission` (game mode 6, `gameinfo.cpp:2140-2151`) reads the three
campaign layers and that file; the boat is the mission's own player unit at its start position. Paths (a) and
(b) are the same: the units within 34 km of the boat at the mission start get two updates; anything spawned
later comes from a recorded 0x72 with one.

**Conclusion.**

| Unit at the moment of the save | Created at the load by | Updates as a slave | Original after the load |
|---|---|---|---|
| ship or aircraft of the start scene (within 34 km of the start position, in its time window), never more than 36 km from the boat since | `SpawnUnits(true)` in `LoadScene` | 2 (`SetupUnit`, `LoadGame`) | commander stopped: **broken** |
| the same unit after the boat was away (released) and came back | recorded 0x71, then 0x72, in the replay | 1 | works |
| any unit met later: a convoy at sea, its escorts, aircraft of an air strike | recorded 0x72 in the replay | 1 | works |
| unit that appears after the load | `UpdateUnits`, mode 0 | 0 (a master from the start) | works |
| shore battery, any of the above | either path | 1 or 2 | **broken**: its unit stays a slave (section 3.8) |

* Career: broken are the ships (and aircraft) in and around the home port in a save made before the boat is more
  than 36 km away from them, typically a save made in or just outside the harbour at the start of a patrol; and
  every shore battery in range of any load. A convoy and its escorts met at sea are not broken. **This matches
  the recollection.** The symptom text of section 1 ("AI ships that are near the boat") is too wide for the
  original game: it holds for the start-scene ships only.
* Single mission: the ships within 34 km of the mission start (often the convoy or task force itself) are
  broken for as long as the boat stays within 36 km of them.
* Confidence: (a) and (c) confirmed; (b) confirmed except the `Start` link above (plausible); the whole still
  **needs a run** to be certain (test B of section 7: expected now with more reason, escorts of a convoy met at
  sea react after a load in the original).

**Does AI-01 cover every broken case? Yes (confirmed by reading).** The restart does not depend on how the unit
was created: `ConfigObject(0)` reaches every registered net object, `CSimAIShipNet::Refresh` /
`CSimAIFightNet::Refresh` call `SimAIAfterLoadRefresh`, and that sets `running` for every started master commander
that still drives its unit, and makes a net-less unit (the shore battery) master. Start-scene ships and aircraft,
and every battery, are covered; replay-created units were never stopped and are not changed (`running` is already
true). The waypoint reshift is sent from `SetupGroup`, which both creation paths go through.

The ini comment and the "Where it shows" line of AI-01 said "those of the mission start", which is right but
hides that in a career the "mission start" is the home port and that batteries are hit everywhere. Both lines
now say so.

### 10.2 The reshift message 0xA1F7E501

**Answer.** Nothing but `cmdr_AIShip::Message` (and the two classes that inherit it, `cmdr_AIAirplane` and
`cmdr_AIHumanSub`) acts on the new id. No change to the code is needed.

**Who receives it (confirmed).** `SetupGroup` sends it exactly as `ShowUnitObject` (`MisUnits.cpp:193-204`) has
always sent 0xF2127783 at every spawn: `utl::FullHSweep::Sweep(obj, &cb, 0, 0x1d)` with a `CMessageFinder` whose
replies are ignored (`m_enabled == false`, `SH3/Pages/PageGame.cpp:22-26`), so the sweep never stops early.

* `FullHSweep::Sweep` (`Utils/ObjectUtils.cpp:164-168`) calls `root->HierarchySweep(&f, 0, mode & 1)`, that is
  mode 1. `sObject::HierarchySweep` (`Kernel/Object.cpp:811-823`):

  ```cpp
      sObject *r = (sObject *)finder->Message(flags, (unsigned int)this, 0);
      ...
      if ((mode & 1) && child && (r = child->HierarchySweep(finder, flags, 3)) != 0)
          return r;
      if (mode & 2)
          for (sObject *o = sibling; o; o = o->sibling)
  ```

  The root is visited with mode 1: its children (and, below the root, their siblings) but **not the root's own
  siblings**. A unit's root is a child of the world (`CGameSim::CreateUnitObject`, `game/scene.cpp:249`), its
  siblings are the other units. They are not reached.
* Per visited object, `CFullHSweepFinder::Message` (`ObjectUtils.cpp:93-106`) with flags 0x1d = 1 + 4 + 8 + 0x10:
  not the object itself (bit 2 is clear), but every element of its `subObjects` list (4), its `controllers` list
  (8) and its `+0xA0` list (0x10); `sAutoList::Sweep` (`Kernel/Runtime.cpp:58-66`) walks one list, flat. The
  controllers a controller owns itself (for example a sim controller's net object, linked into
  `ctl->controllers`, `SH3Sim/SimNet.cpp:52`) are not reached unless their owner forwards.
* The receivers are therefore the same instances that got 0xF2127783 a moment earlier in `OnUnitSpawned`. The
  message is sent with `p1 = p2 = 0`; no implementation below reads through `p1` or `p2` before it has tested
  the id.

**The id collides with nothing (confirmed for immediates).** The source has it only in `Sim/AICmdr.h:103`,
`SH3Sim/AIShip.cpp:566` and `Mission/MisUnits.cpp:411` (also searched as decimal, signed and unsigned). The byte
pattern `01 E5 F7 A1` occurs in none of 247 `.exe` / `.dll` / `.act` images of the original game (`vanilla/`,
with the unpacked `sh3.exe.vanilla`; the scan finds 0xF2127783 there), of the 1.4b patch, of GWX (with
`hsie.act`) and of OneAlex Extended; no other id of the form 0xA1F7E5xx occurs in the original `sh3.exe` or its
plugins either. A compare coded as a subtraction from a range base would not show in such a scan; the audit of
every implementation below covers that.

**Every `Message(int, unsigned int, unsigned int)` implementation** (185 in the tree, found by script over all
`.cpp` / `.h`; every class not listed inherits `sVirtual::Message`, `Kernel/Kernel.h:297`, `return 0`).
"ignore" = the id falls through every test and 0 is returned, nothing is touched.

*SH3Sim*

| Implementation | Unknown id |
|---|---|
| `cmdr_AIShip::Message` (`AIShip.cpp:563`; inherited by `cmdr_AIAirplane`, `cmdr_AIHumanSub`) | **the receiver**: `ReshiftWaypoints()` if the fix is on, the commander is started and a slave; returns 0 without going to the bases |
| `cmdr_AIFight::Message` (`AIFight.cpp:290`), `cmdr_AIUnit::Message` (`AIUnit.cpp:138`) | to the base; `default:` only tests SIMMSG_LINKDELETED; ignore |
| `CSimLinked::Message` (`Sim.cpp:291`), `CSimController::Message` (`Sim.cpp:219`) | ignore (`return 0`) |
| `CSimUnitBase` (`SimUnit.cpp:363`), `obj_Hydro` (`Hydro.cpp:121`), `unit_Ship` (`Ship.cpp:621`), `unit_Airplane` (`Airplane.cpp:353`), `unit_Submarine` (`Submarine.cpp:1033`), `unit_CostalDefense` (`CostalDefense.cpp:81`) | to the base, ignore. `unit_Ship` treats id 0 as the rudder order and `unit_Airplane` / `unit_Submarine` ids 1 to 3 as control orders: small ids, not ours |
| `wpn_Cannon` (`Cannon.cpp:833`), `wpn_SubTorpedoSys` (`SubTorpedoSys.cpp:977`) | to the base, ignore |
| `CSimNetCtl::Message` (`SimNet.cpp:198`) | **forwards any id** to `SendNetMessage` when its controller is master (default `return 0`, `SimNet.cpp:214-226`). Not in a swept list (see above), and in mode 3 nothing is master. Not reached |
| `_SimMan::Message` (`Sim.cpp:465`) | ignore; scene manager, not on a unit |

*SH3Collisions*

| Implementation | Unknown id |
|---|---|
| `ColisionableObject` (`ColisionableObject.cpp:564`), `CTerrainCollider` (`TerrainCollider.cpp:377`), `DamageEffects` (`DamageEffects.cpp:495`) | to the base (`sVirtual`), ignore |
| `CZonesCtrl` (`SH3ZonesCtrl.cpp:196`), `CZonesCtrlClass` (`:155`), `CZonesPropsData` (`SH3ZonesProps.cpp:307`), `ColisionableObjectClass` (`ColisionableObject.cpp:1333`), `CSinkingEffectsClass` (`SinkingEffects.cpp:80`), `sRuntimeAmmoDamageInfo` (`AmmoDamageInfo.cpp:170`), `CExplossive` (`Explossive.cpp:91`), `CObjectRemains` (`ObjectRemains.cpp:103`), `RestrictMovement` (`RestrictMovement.cpp:71`), `ScalableParticleEffect` (`ScalableParticleEffect.cpp:150`), `SH3ColManager` (`SH3ColManager.cpp:181`) | ignore |
| `CMsgSender` (`ColisionableObject.cpp:220`), `CSinkSweep` (`:269`), `CMsgFinder` (`SH3ColManager.cpp:201`) | sweep callbacks (they are the sender, `p1` is the swept instance); never in an object's lists |

*SH3Controllers, EnvSim, Particles, EffectManagers, Sensors*

| Implementation | Unknown id |
|---|---|
| `BirdCtrl` (`BirdCtrl.cpp:66`), `Dial` (`Dial.cpp:196`), `Focusable3DObj` (`Focusable3DObj.cpp:93`), `MoveCannon` (`MoveCannon.cpp:159`), `EffectChoices` (`EffectChoices.h:33`), `WatchMan` (`WatchMan.h:22`) | ignore (`MoveCannon` copies `p1`'s bits into a float before its switch; no effect) |
| `WaterReflection` (`WaterReflection.cpp:111`) | ignore (acts on ids 0 and 1) |
| `ShipWake` (`EnvSim/ShipWake.cpp:737`) | to the base, ignore |
| `ParticleGenerator` (`Particles/ParticleGenerator.cpp:965`), `FastParticleGenerator` (`FastParticleGenerator.cpp:1179`) | ignore |
| `FastParticleGeneratorClass` (`FastParticleGenerator.cpp:455`) | ignore (acts on id 0); a runtime class, not on a unit |
| `CSensorsCtl` (`Sensors/Sensors.cpp:309`) | ignore |
| EffectManagers, the rest of EnvSim, sh3.exe's `CUnitInstance` and `GameInfoMonitoringSensors` | no `Message` of their own: `sVirtual`'s, ignore |

*Sound, SH3Sound*

| Implementation | Unknown id |
|---|---|
| `SoundSourceCtl` (`Sound/SSource.cpp:511`), `SMicrophone` (`SMicrophone.cpp:128`), `CPlaylist` (`Playlist.cpp:670`), `SdPlaylist` (`SdPlaylist.cpp:199`), `SoundMgr` (`SoundMgr.cpp:64`), `SoundList.h:52` | ignore (small ids, -1, -2, 0x4A342CBD and three track ids only) |
| `SdAirplane` (`SH3Sound/SdAirplane.cpp:64`) | to the base, ignore |
| `SdSubCtl` (`SdSubCtl.cpp:105`), `SdMusic` (`SdMusic.cpp:531`), `SHSound` (`SHSound.cpp:317`) | ignore |
| `SdMenu` (`SdMenu.cpp:81`) | **any id**: `if (!m_bFlag) Action(0);` before its switch, then ignore. The menu sounds, owned by `SHSound`; not on a unit. Not reached |
| the two finders in `SdCommon.h:92`, `:112` | sweep callbacks |

*anim, LipsSync, StateMachineCtl, BezierWaypoint, Utils, Kernel*

| Implementation | Unknown id |
|---|---|
| `AnimationControl` (`anim/Anim.cpp:327`), `ExtAnimCtl` (`ExtAnim.cpp:67`), `MngExtAnim` (`ExtAnim.cpp:306`) | ignore (`AnimationControl` acts on ids 1 to 3) |
| `EyeBall`, `FacialExpression`, `LipsSync`, `LipsSyncMng` (`LipsSync/*.cpp`) | ignore |
| `SMActionInst` (`StateMachineCtl/SMActionInst.cpp:381`), `StateMachineWrapper` (`StateMachineWrapper.cpp:166`) | ignore |
| `BezierWP` (`BezierWaypoint.cpp:282`) | ignore |
| `CLookAtCtl` (`Utils/RuntimeCtl.cpp:141`), the class in `Utils/Language.cpp:165` | ignore |
| `sVirtual` (`Kernel.h:297`), `sCamera` (`Kernel/Object.cpp:1339`) | ignore. `sObject` has none of its own, and the sweep does not message objects anyway |
| `sStdIDFinder`, `sStdNameFinder`, `CBBoxFinder`, `CBSphereFinder`, `CMsgFinder`, `CFullHSweepFinder`, the configurator finder of `Utils/TRuntime.h:73` | sweep callbacks |

*CameraBehavior, CameraManager, EventCamera* (camera objects; the unit files `*.cam` of GWX carry only
`Focusable3DObj`, `HideObj`, `UnitMark` and the user-data records, none of the classes below)

| Implementation | Unknown id |
|---|---|
| `CAxisRotation`, `CCameraEffects` (and `CameraEffects.h:50`), `CCameraParams`, `CFollowPath`, `CFollowPathMonitor`, `CFollowPathMsgMonitor`, `CFreeMove`, `COptical`, `CReportCamera` (and `CReportShared`, `ReportCamera.cpp:35`), `CRestrictedRotation`, `CShocksCollision` (and `ShocksCollision.h:65`), `CSphericalMove`, `CRotSpring`, `CSubFolow` | ignore |
| `CCameraPositioner` (`CameraPositioner.cpp:121`) | **any id**: on its first message it looks up the camera manager (and deletes itself if there is none) and stores its object's local transform; later messages do nothing but test 0xCE48E005. If one were on a unit, 0xF2127783 at the spawn was already that first message: nothing new |
| `CCommandForward` (`CommandForward.cpp:66`) | **forwards any id** to the tree of the camera it is bound to (sweep 0x19) and returns 1 (ignored by the sender). The target is a camera of the camera set, not a unit; every class it can reach is in this list. It forwards 0xF2127783 in the same way today |
| `CCameraManager` (`camera/CameraManager.cpp:302`) | `default:` **forwards any id** to the active camera's tree. A game-level object, not on a unit. Not reached |
| `CEventCamera` (`EventCamera/EventCamera.cpp:446`) | `default:` returns 0 without waypoints, else falls into a second switch without a matching case; ignore. Game-level |
| the `sMessageSweep` / id finders of `CBCommon.h:49`, `CameraManager.cpp:10`, `FreeMove.cpp:14`, `ShocksCollision.cpp:24`, `:308` | sweep callbacks |

*sh3.exe, Menu, Multiplayer* (none of them is in an object's sub-object or controller list of a unit)

| Implementation | Unknown id |
|---|---|
| `CGameSim` (`game/scene.cpp:1213`), `CWaterObject` (`game/WaterObject.cpp:261`) | ignore; objects (the scene, the water), and objects are not messaged by this sweep |
| `CCrewFigure` (`game/ConfigureMan.cpp:129`) | ignore |
| `CGame` (`SH3/Game.cpp:890`), `Master`, `CClient`, `NetworkTester` (`Multiplayer/*.cpp`) | game-level objects; not reached |
| the 69 menu pages and groups of `SH3/Pages/*.cpp`, `CPageLoadMenu`, `CLoadingPage`, `CPeriscopePage` (`Menu/*.cpp`), `MenuGroup` (`menubase/menucontrols.cpp:928`) | menu items in the menu tree; not reached (not read one by one) |
| `CMessageFinder`, `CChildSweeper` (`SH3/Pages/PageGame.cpp:22`, `:66`) | sweep callbacks |

**Verdict.** Four implementations do something for an arbitrary id (`CSimNetCtl`, `SdMenu`, `CCameraPositioner`,
and the forwarders `CCommandForward` / `CCameraManager`). None of them is reached by this sweep on a unit's tree
in a way that has an effect: the first is not in a swept list and is inert on slaves, the second and the camera
manager are not on units, and the camera behaviours have already had their "first message" from 0xF2127783,
which every spawn sends to the same instances with the same sweep. No implementation asserts, logs or switches
on a range or mask that contains 0xA1F7E501 (the only range test is `CCommandForward`'s 0xCE48E004..5).
Confidence: confirmed for the classes of this source tree (which is every image of the native build); a
third-party plugin that is not in the tree was not, and cannot be, audited.
