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
