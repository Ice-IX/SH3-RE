# Sunk ships that are back after loading a save

Date: 2026-11-28. Read-only investigation: the reconstructed source at tag `v1.3` (the original game's behaviour) and
at HEAD, plus the text and unit data of the GWX install (`E:\SH3\GWX\data`, read only). No build, no game run, no save
file was available to inspect. Paths are relative to `src/silenthunter_root/silenthunter3/src/`. **Line numbers are
those of `v1.3`** (`git show v1.3:<path>`), because `Mission/*` and `SH3Sim/AI*` are being edited for AI-01 while this
is written; the quoted code is unchanged at HEAD unless stated.

Confidence words:

* **confirmed**: read in the source (the original's behaviour at `v1.3`);
* **plausible**: follows from confirmed code, one link not read to the end or depending on data;
* **needs a run**: cannot be settled by reading.

## 1. The symptom

Players report: sink ships near the boat, make an in-mission save, load it; some of the sunk ships are there again,
afloat and under way. The tonnage stays booked. Sinking such a ship again gives no credit.

## 2. Result in short

1. **The load path itself, as far as it can be read, restores a sunk ship correctly.** A ship that was sunk and
   removed before the save is removed again by the replay (its removal is in the message log). A ship that was still
   there when the game was saved (sinking, or a wreck) gets its sinking state back from the `.isf`: collision state,
   hit points, every damage zone with its flooding, position and momentum. No missing or misordered piece of the
   ship's physical state was found. (Section 4.)
2. **What brings a sunk ship back is the spawn layer, not the save.** Being sunk is not a property that the code
   which creates and removes 3D objects looks at:
   * the kill is one bit in the mission unit (`CUnit::m_nFlags & 1`) that is tested in exactly one place, to avoid
     booking the same kill twice;
   * the mission unit of a sunk ship stays in the mission until its 3D object is deleted, and that happens only at
     500 m depth, after 30 s of bottom contact while fully under water, or when the ship breaks in two;
   * a despawn (more than 36 km from the boat) throws the 3D object away with all its damage and keeps the mission
     unit; the next spawn (inside 34 km) clones the undamaged model. Nothing asks whether the unit is dead.

   So a sunk ship whose wreck is still in the game when it is despawned comes back intact, with the kill bit still
   set: afloat, under way along its old waypoints, worth nothing when sunk again. This needs no save and no load.
   (Section 5, confirmed.)
3. **A load makes this visible more often in two ways** (section 6): in the original game ships near the mission
   start lose their AI commander at a load (AI-01, `AI_AFTER_LOAD.md`); such a ship, when sunk afterwards, is never
   booked and never taken out of its convoy, so the convoy's next despawn puts it back in formation. And "dead" is
   stored only as "the commander has left", which a save does not contain: after a load every ship that is still a 3D
   object has a commander again until the commander's own damage test removes it.
4. **Things that really do reappear after every load** (section 7, confirmed): every gun, mast or deck house that
   broke off any ship during the whole mission is created again by the replay and floats for 20-30 s after the load;
   parts that "sank in place" slide down again.
5. **Not settled by reading:** whether a ship that was sunk and gone, or sinking, at the time of the save can be back
   intact right after the load with the boat never having been 36 km away. By reading it cannot. If a test shows it
   (test A, section 10), the cause is outside the designed path; the one candidate found is the order of network IDs
   (section 8), which is unproven.

## 3. How a sinking is recorded (all confirmed)

### 3.1 The ship dies in three independent steps

| step | where | what | message | in the `.sav` log |
| --- | --- | --- | --- | --- |
| hit points run out | `SH3Collisions/ColisionableObject.cpp:876` `Action` | `Sink()`: state 3, every zone damaged from a random point (`CSinkSweep`, :260) | 0x4D `CShipDiedMessage` | no (dest 5) |
| the commander leaves | `SH3Sim/AIShip.cpp:1807` `cmdr_AIShip::vf39`, about once a second | `Leave(0)`: out of its group, kill booked, commander off | 0x74 detach, 0x77 destroyed | yes (dest 7) |
| the 3D object goes | `SH3Sim/Hydro.cpp:330`, `ColisionableObject.cpp:857`, `:351` `Break` | deleted; its `CUnitInstance` deletes the mission unit | 0x96C, 0x4E, 0x4F | yes (dest 7) |

Which messages reach the save log is decided by `GetPhysicalDest`: `Multiplayer/Replay.cpp:267` copies a message to
the save writer only when bit 2 is set (`bool toC = (dest & 2) == 2;`). `SH3Collisions/SH3ColMessages.h:209-264`:
0x4B and 0x4C (a part broke off / sank in place), 0x4E (object destroyed) and 0x4F (ship broke) are 7; 0x4D (ship
died), 0x50 (ammunition damage), 0x52 (cargo explosion) and 0x4A (zone states) are 5; 0x53 (saved damage) is 2, the
`.isf` only. `SH3Sim/SimMessages.h:126`: 0x96C `sObjDestroyMsg` is 7. The mission messages 0x6f-0x79 are 7
(`Mission/MisNet.h`). So the log holds the **life cycle** of objects (created, removed, broke, part lost, kill
booked) and the `.isf` holds their **state**; damage itself is state.

### 3.2 The kill (the tonnage) is the commander leaving

`SH3Sim/AIShip.cpp:1774` (`vf39`), the only regular source of a kill:

```cpp
        if (w >= 0.8f || ((CSimUnit *)m_nF8)->m_Frame.r.m[1][1] < 0.5f)   // P10: the flooding weight, as the original (not d)
            Leave(0);
```

`w` is the summed flotation share of the compartments that hold any water; the second test is a list or trim beyond
60 degrees. `SH3Sim/AIUnit.cpp:172`:

```cpp
void cmdr_AIUnit::Leave(int p)
{
    if (m_bMaster) {
        LeaveFormation();
        if (m_bMaster)
            AIHost()->Leave(m_pGroup);
        AIHost()->Detach(m_pGroup, *(int *)((char *)m_Link.m_pTarget + 0x2c), p);
    }
    m_List.Remove();
    m_pGroup->m_pCmdr = 0;
    running = false;
}
```

`AIHost()` is the `CMisUnitsConfig` (`Sim/AICmdr.h`: `CGameSim + 0x7ec`); its slots +0x20 and +0x18 are
`DetachFromGroup` (message 0x74, the unit becomes a loose mission unit) and `OnUnitDestroyed`
(`Mission/MisUnits.cpp:700`: message 0x77, then `RegisterKill`). `RegisterKill` (:553) sets the bit, removes the map
contact and, for the player's kills, adds the entry to the patrol's destroyed list (`m_destroyed`, the tonnage):

```cpp
    unit->m_nFlags |= 1;
```

The bit is read in one place, `OnUnitDestroyed` (:702): `if (unit->m_nFlags & 1) return;`. A search of `Mission/`,
`MissionEngine/`, `SimData/`, `game/` and `Sensors/` finds no other reader. The two other ways into `Leave` are
`obj_Hydro::Destroy` (500 m, `Hydro.cpp:447`) and `obj_Hydro::vf32` (the break, :461), both through message
0x2DD7AA02 to the commander (`AIUnit.cpp:141`).

Two consequences that matter below: a ship that sinks without ever meeting the `vf39` test (few compartments holed,
upright) is **not booked and stays in its group** until it reaches 500 m; in water shallower than that it is never
booked. And "dead" exists nowhere else: no flag in the 3D object, nothing in the unit that the spawner reads.

`[DestroyedUnit n]` in a mission file (`SimData/Mission.cpp:88`, `m_destroyedNames`) is only the list of ship
**names** already used up in the campaign. It does not remove or mark any unit.

### 3.3 When the 3D object and the mission unit go

* `SH3Sim/Hydro.cpp:330`: `if (m_bMaster && m_Frame.t[1] < -500.0f) Destroy(true);` posts 0x96C
  (`SH3Sim/Sim.cpp:119`, `SimNet.cpp:214`).
* `ColisionableObject.cpp:852-875`: a timer that only runs while the hull keeps hitting something
  (`NotifyImpact`, :1213, sets `m_nSinkFrames = 3`; without a new impact within three frames `m_fSinkTime = 0`):

  ```cpp
            if (m_fSinkTime > 30.0f && m_pBody && !m_pBody->IsKindOf(NOSINK_CLASSID)) {
                m_nState = 2;
                m_fSinkTime = 5.0f;
                m_pBody->Stop();
                if (!m_bBreakable || !IsSubmerged(obj, 1))
                    return;
                ... post CObjectDestroyedMessage (0x4E) ...
                obj->parent->RemoveChild(obj, true, true);
  ```

  (`m_bBreakable` is the master flag: `ColisionableObject.h` `ConfigObject`.) A wreck that is not completely under
  water when the 30 s are up gets state 2 and is **never** looked at again (`if (m_nState != 2)`): it stays for good.
* `ColisionableObject.cpp:351` `Break`: the two halves replace the ship; the ship's root object is removed.

When the root object is deleted, `game/scene.cpp:293` runs:

```cpp
__forceinline CUnitInstance::~CUnitInstance() { if (m_object) m_scene->m_units->RemoveUnit(m_object); delete m_extra; }
```

which is `CMisUnitsConfig::OnUnitRemoved` (`MisUnits.cpp:355`): out of its group, `DeleteUnit`. Only now is the ship
gone from the mission. Until then it is an ordinary unit.

### 3.4 What the save writes for a ship that is still there

`Multiplayer/PageModes.cpp:465` `CPageModeC::Load` copies the log (`.sav`), then calls `InstantSave` on every object
that has a network ID (:517). For a ship:

* `ColisionableObject::Serialize` (`ColisionableObject.cpp:892`): `m_nState`, the remaining hit points, the sink
  timer.
* `DamageEffects::InstantSave` (`DamageEffects.cpp:619`) posts a `CSaveDamageMessage`; its `Serialize`
  (`DamageMessages.cpp:186`) writes the controller's state and, per zone, damage level, leak, the queued damage and
  its timers, the flooding and the damage type, in as many messages as it takes (flag 0x800). This is the water in
  the ship: the hull's buoyancy code reads the zones' flooding directly (`Hydro.cpp` Init, `e + 4 = q + 0x1C`).
  A `DamageEffects` controller exists on every object with damage zones from the moment the model is loaded
  (`SH3ZonesCtrl.cpp:657-664`, created stopped), so it has its network ID from the spawn. (The class name appears in
  no data file of the GWX install, in 185 `.zon` files `SH3ZonesCtrl` does: checked.)
* `CSimShipNet::SerializeState` (`SimNet.cpp:824`, `CSimUnitNet` :681): position, attitude, momentum, mass, rudder
  and engine records.
* the mission (`MisNet.cpp:840`): report timers, the waypoint index of 3D units, event states, the logic state.

Not written: anything about the AI commander except its group record and contacts (`AI_AFTER_LOAD.md` section 5), so
not whether it has left; the "body stopped" of a state-2 wreck; the per-zone cache `m_pLevels` of `DamageEffects`.

## 4. What a load does with a sunk ship (confirmed by reading; the conclusion needs a run)

(Added 2026-11-28, audit4/KILL_CREDIT.md D1: a ship hit but not yet booked at save time is booked for **nobody** at its commander's first damage check after the load, because the last attacker (ColisionableObject::m_nAttacker) is in neither the .isf nor the log; the kill bit then blocks any later credit. A new hit before it founders gives the credit as usual. Fixed behind a switch, 2026-11-28: AI-03, `[Stability] FixSaveLastAttacker`, default 0, stores the last attacker in the save's .isf as a message of a new type and puts it back at the end of the load, [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ai-03).)

The load builds the mission as at its start (`LoadScene`, `game/scene.cpp:752` `SpawnUnits(true)`), replays the log
with every unit a slave, applies the `.isf`, then makes everything master (`AI_AFTER_LOAD.md` section 3). No frame
of the simulation runs in between. Every 3D object therefore starts as a fresh clone of its model
(`CGameSim::CreateUnitObject`, `scene.cpp:241`) and has exactly the state that a replayed message or the `.isf` gives
it.

**Sunk and gone before the save.** The log holds 0x74 and 0x77 (booked) and 0x4E, 0x96C or 0x4F (removed). The
replay runs the same code as a network client would:

* 0x77: `MisNet.cpp:978` calls `RegisterKill`: bit set, tonnage list rebuilt.
* 0x4E: `ColisionableObject.cpp:1031`: `m_nState = 2; SetNetHierarchy(obj, false, ...); ...
  obj->parent->RemoveChild(obj, false, true);`
* 0x96C: `SimNet.cpp:229` `CSimNetCtl::OnNetMessage`: `obj->parent->RemoveChild(obj, false, true);`
* 0x4F: `ColisionableObject::Break`, which removes the root itself.

`RemoveChild(o, false, true)` (`Kernel/Object.cpp:681`) unlinks and deletes at once; the unit objects are reachable
from the world's child list (they are appended behind the "LastAction" node, `SH3Sim/Sim.cpp` `CSimController::Init`),
so the object is found. Its `CUnitInstance` deletes the mission unit. The ship is gone after the load. The order of
network IDs, on which "the message finds the same object" rests, is the same in the session and in the replay for
every creation and removal I traced (spawn, despawn, torpedo launch 0x979 and its 0x96C, break, part loss): each one
is done by the handler of a logged message, and the designers even log a message only for this (0x97A, dest 2).

**Still there when the game was saved** (sinking, or a wreck on the bottom). The replay creates it intact, detaches
it (0x74) and sets its kill bit (0x77). The `.isf` then gives it state 3 (or 2), its hit points, all zones with their
water, and its position. It goes on sinking. `ColisionableObject::Action` does not sink it a second time (`m_nState
== 0` is required). Its new commander, if it runs, leaves again on its first update (`vf39` runs on the first update:
`Init` sets `m_n188 = 0`), because the restored flooding or attitude meets the same test; `OnUnitDestroyed` returns
at the kill bit, so nothing is booked twice.

So for both cases the ship is not back after the load **by reading**. What is different after a load is listed in
sections 6 and 7.

## 5. The cause that is in the code: a despawn un-sinks (confirmed)

### 5.1 Despawn keeps the unit and drops the damage

`Mission/MisUnits.cpp:407`:

```cpp
void CMisUnitsConfig::ReleaseUnit(CUnit* unit)
{ MU_L1();
    unit->m_bPersistent = false;
    unit->m_bSpawned = true;
    if (unit->m_pObject) {
        ...
        SLogTarget* t = (SLogTarget*)FindDamageController((SObjRef*)unit->m_pObject);
        if (t)
            t->m_pObject = 0;
        ShowUnitObject(unit->m_pObject, false, m_bServer);
        SUnitObject* obj = (SUnitObject*)unit->m_pObject;
        obj->m_pClass->Destroy(obj, false, 1);
        unit->m_pObject = 0;
    }
}
```

`t` is the object's `CUnitInstance`; clearing its `m_object` is what keeps the mission unit alive when the 3D object
is destroyed. The despawn message carries position, heading, speed and waypoint index only (`MisNet.cpp:603`
`CRemove3DInstMsg::Init`; the view's `m_nClass` / `m_nFlags` / `m_nType` are `CUnit` +0x78 heading, +0x7C speed,
+0x34 waypoint). With `m_bSpawned` set (the name is the reverse of its meaning) the mission engine moves the unit on
along its waypoints (`MissionEngine/MissionEngine.cpp:183` `EvolveUnit`: `if (!unit->m_bSpawned) return;`).

### 5.2 Who is despawned

`MisUnits.cpp:600` `ReleaseDistantUnits`, every 91 s of game time:

```cpp
        if (unit->m_bPersistent && DistanceToPlayer(unit) > 36000.0) {          // loose units
            ...
            ReleaseUnit(unit);
        }
    ...
        if (leader && leader->m_bPersistent && DistanceToPlayer(leader) > 36000.0) {   // groups
            ...
            for (int k = 0; k < group->m_units.m_size; k++)
                ReleaseUnit(group->m_units.m_data[k]);
            group->AutoArrangeGroupUnits();
        }
```

A group is judged by its **leader's** distance alone. Every member goes with it, wherever it is, and is then put back
on its station.

### 5.3 Respawn does not ask

`MisUnits.cpp:633` `SpawnUnits` and :723 `UpdateUnits`:

```cpp
        if (unit->m_bPersistent || !IsInTimeWindow(unit))
            continue;
        ...
        double d = DistanceToPlayer(unit);
        if ((d < 34000.0 && d > m_d28) || human) {
            ...
            SetupUnit(unit);
        }
```

`SetupUnit` (:384) calls `CreateUnitObject`: a clone of the class model. No test of `m_nFlags`. (`m_d28` is 20 km
after the mission start: a unit is spawned in the ring from 20 to 34 km.)

### 5.4 The cases

* **Booked wreck, loose** (the normal kill: `Leave` detached it). It is despawned when the *boat* is more than 36 km
  from the wreck. From then on it is a unit like any other: it travels its copy of the convoy's waypoints at the
  recorded speed (plausible: `CUnit::m_fSpeed`, which the commander keeps at the waypoint speed,
  `AIUnit.cpp` `NextWaypoint`) and is spawned intact when it is next 20-34 km from the boat. Its kill bit is still
  set: sinking it again books nothing (`OnUnitDestroyed` returns). Precondition: the wreck had not been removed.
  That is the case while it is still on its way down, for good when it lies in less than 500 m of water without
  30 s of continuous impacts, and for good when it is not fully under water (state 2).
* **Sinking ship that is still in its group** (not booked yet: 3.2). When the group's leader is more than 36 km from
  the boat, the sinking ship is despawned with the convoy, even if the boat sits next to it, and placed back in
  formation. At the convoy's next spawn it is intact. The player sees a ship vanish while sinking, and later finds
  the convoy complete.
* **Removed wreck** (500 m, 30 s on the bottom under water, or broken in two): the unit is deleted; it cannot come
  back.
* **Sunk by the player or by others**: the same code. The killer only decides who gets the tonnage
  (`RegisterKill`: without a killer the bit is set and nothing is tallied; `OnUnitDestroyed` books nothing at all when
  the ship has no attacker record, :707).
* **Mission-file units or campaign traffic**: the same. A random group's instance becomes an ordinary group
  (`SpawnRandomGroups`, message 0x70) before any of its ships is spawned.
* **Near or far**: only "far" (36 km) triggers it. Nothing in a load despawns or respawns a unit: the replay repeats
  the despawns and spawns of the session one for one (messages 0x71 / 0x72, `MisNet.cpp:926`, :943) and the first
  logic step after the load sees up-to-date positions (the unit objects are updated before `UpdateLogic` in the same
  sub-step, `scene.cpp` `CGameSim::Action`).

This also undoes every other damage: a damaged, not sunk ship is repaired by a despawn. That part is a limit of the
design (the mission unit holds no damage), not specific to sunk ships.

## 6. What a load adds

### 6.1 With AI-01, ships sunk after a load are not booked and stay in the convoy (confirmed chain, needs a run for the look)

`AI_AFTER_LOAD.md`: in the original game the AI commander of every ship that existed at the mission start is switched
off by a load and never on again. The kill is the commander's act (3.2). So for such a ship, sunk **after** a load:

* `vf39` never runs: no 0x74, no 0x77, no tonnage, the map contact stays, the ship stays a member of its group;
* it is booked only if it reaches 500 m (`obj_Hydro::Destroy` sends the leave message to the commander, which still
  answers it); in shallower water never;
* as a group member it is despawned and re-formed with the convoy (5.2) and comes back intact;
* if it was the leader and its object is removed, the group has no leader any more
  (`RemoveUnitFromGroup`, `MisUnits.cpp:323`: `group->m_pLeader = 0`) and is skipped by spawn, despawn and the
  engine from then on (BUG_AUDIT MIS-08 describes the leaderless group).

In a single mission the ships hit are the convoy the mission is about; in a career the traffic around the home port.

### 6.2 "The commander has left" is not saved (confirmed)

After a load every ship that is a 3D object has a new commander that is linked into the commanders' list and into its
unit (`cmdr_AIUnit::Init`, `AIUnit.cpp`: `m_pGroup->m_pCmdr = this; m_List.Link(...)`). For a sunk ship that is still
there:

* if the commander runs (units created during the replay), it runs one full update (detection, guns, target choice,
  rudder and engine orders, `AIShip.cpp:469`) and then leaves in `vf39`, provided the flooding or the attitude still
  meets the test. A ship that was booked on the 60-degree test and has come upright again, and holds water in less
  than 80 % of its flotation, **keeps its new commander**: it is afloat, booked as sunk, and steams and fights again.
  This is the one way found in which a load by itself puts a "sunk" ship back under way. It needs a ship that was
  booked without really sinking (a heavy roll in a storm or from a hit). Plausible, rare.
* if the commander is stopped (AI-01, units of the mission start), it never leaves: the wreck is a live AI unit for
  everything that walks the commanders' list (the boat's sensors and watch, other ships), and gets a new map contact
  (the old one was cut from its unit by `RemoveContact`, `Mission/MisContacts.cpp:775`: `c->m_bRemoved = true;
  c->m_pUnit = 0;`). The hull itself is flooded and stays down.

### 6.3 Smaller differences of a restored wreck (confirmed)

* A state-2 wreck's body was stopped (`m_pBody->Stop()`); after the load it simulates again. It is full of water, so
  it stays where it is.
* The 30 s bottom timer starts again (`m_nSinkFrames` is not saved, so the first `Action` sets `m_fSinkTime = 0`).
* `DamageEffects::Flood` (`DamageEffects.cpp:765`) compares each zone's level with a cache that is empty after a
  load. The first message of a ship's saved damage refreshes the cache while the ship is still a slave
  (`HandleMessage` :690 runs `Action(0)` once); zones that arrive in a later message of the same ship are compared on
  the first frame after the load, as master: a destroyed zone with cargo explodes once more (`Explode`, message
  0x52). Plausible; it affects ships with more zones than fit one message (about 20).

## 7. What does reappear after every load: lost parts (confirmed)

When a part with its own damage zones is destroyed (a gun, a mast, a deck house), the master either breaks it off
(0x4B: it floats 20-30 s and fades) or sinks it in place (0x4C), and deletes it by timer
(`DamageEffects::Action`, `DamageEffects.cpp:819`). Both messages are in the log; the deletion is not a message. The
replay runs the handlers (`DamageEffects.cpp:700`, :714):

```cpp
    case 0x4B: {
        ...
        if (!Sink(m_vDir, m_pZones))
            Trace(" NET: Object %s couldn't create collisionable", obj->name ? obj->name : "NULL");
        m_nState = 3;
        m_fFadeTime = RandomRange(20.0f, 30.0f);
        SetNetHierarchy(obj, false, m_bMaster);
        return true;
    }
    case 0x4C:
        ...
        m_nState = 2;
```

and no frame runs until the load is over. So when the game continues, every part that broke off any ship since the
mission start exists again as a floating object and fades over the next 20-30 s; every part that sank in place slides
down again. A broken-off part is detached from its ship in the handler, at the place where the ship stood **in the
replay** (where it was spawned, since ships do not move during a replay), and it has no network ID, so the `.isf`
does not move it: the debris appears there, also when its ship was removed long ago. This matches "wreckage is
there again and sinks again"; it is cosmetic.

The two halves of a broken ship are handled correctly: they are created by the replayed 0x4F, have network IDs, and
are removed by their own 0x4E / 0x96C or restored from the `.isf`.

## 8. Not settled: the order of network IDs (unproven)

Every lifecycle message and every `.isf` record finds its object by network ID. IDs are handed out from a first-in
first-out free list (`MessageNet/IDManager.cpp:183` `ReleaseID`: a freed ID goes to the tail;
`RegisterObject` takes the head; 0x1000 slots, `DefaultIDManager.cpp`). The replay therefore gives every object the
ID it had in the session only if all registrations and releases happen in the same order. For the first 4096
registrations of a mission only the order of registrations matters; after that IDs are reused in the order they were
released.

All registrations and releases I traced are tied to logged messages (section 4). One difference in the order of
**releases** exists in principle: a controller that deletes itself on its first update (`CSimController::Action`,
`SH3Sim/Sim.cpp:196`, when `Init` fails; `ColisionableObject::Start` without geometry) releases its ID at that update.
In a session the first update of new units comes at the end of the frame, for all units spawned in that step,
newest first; in a replay it comes inside `SetupUnit`, unit by unit (`MisUnits.cpp:384`, mode 3). If stock or modded
units contain such controllers, the free list's order differs between session and replay, and after the 4096th
registration of a long mission new objects get other IDs in the replay than in the session. From then on a removal
message can miss its ship (the ship is there after the load, intact, because the `.isf` holds nothing for it) and
saved states can land on the wrong object. This would fit "some ships, sometimes, in long patrols with much traffic".
Whether such controllers exist was not established (it needs the unit data decoded or a log line in a run).

Also checked and found not to be a cause: the in-game pages register their IDs once, when the game is entered
(`SH3/Game.cpp` `EnterGame` calls every page's `OnOpen`), not when the player opens a station; a message that is
still queued when the save is written (`PageModes.cpp:493` copies the log before the next `Update`, MP-13) would be
missing from that save, but the queue is emptied at the end of every simulation sub-step, so nothing is pending when
the save page runs.

## 9. Existing fixes

No stage-2 fix touches any of this (searched FIX_STATUS.md, GAMEPLAY_FIXES.md, BUG_AUDIT.md for sink, sunk, destroyed,
DestroyedUnit, remains, respawn, despawn, InstantSave). Related entries: GE-07 (hydrophone sound of a sinking ship),
MIS-08 (leaderless group, the crash only), MIS-14 (tally of a side outside 0..2), MP-13 and MP-20 (what a save
contains; neither involved here by reading), COL-23 (parts at a break, unsettled).

**AI-01 (FixAIAfterLoad)** removes 6.1 and the second half of 6.2: with running commanders a ship sunk after a load
is booked and detached as in a mission played without loading, and a restored wreck's commander leaves on its first
update. It does not change section 5 or 7.

## 10. Tests that settle the open points

Original 1.4b or our build with the fixes off; a single mission with a convoy within 34 km of the start is easiest.

* **Test A, the load itself.** Deep water (more than 500 m). (a) Sink a ship, wait until it has gone down and its
  object is gone (external camera), save, load. Expected by reading: gone. (b) Sink a ship, save while it is going
  down, load. Expected: it goes on sinking; parts it had lost float up and fade (section 7). If in (a) or (b) the
  ship is afloat and intact after the load, section 8 or something not found applies; then log, in
  `CPageModeB::Run`, every message whose target ID is not found, and in `CMisUnitsConfig::InstantSave` the IDs.
* **Test B, the despawn, no load.** Sink a ship where the wreck stays: shallow water with part of it above the
  surface, or leave at once while it is going down. Go more than 36 km away from it, come back to within 30 km.
  Expected: the ship is there again, intact, under way or stopped; sinking it books no tonnage. Repeat with a save
  and load before leaving: expected the same, which shows the load is not needed.
* **Test C, the convoy member.** Hit a merchant so that it settles slowly without the "ship sunk" message. Stay with
  it and let the convoy leave. Expected: when the leader is 36 km from the boat the sinking ship vanishes; the convoy
  is complete when met again.
* **Test D, AI-01.** Single mission, save at once, load, sink a ship of the starting convoy in water shallower than
  500 m. Expected: no "ship sunk" message, no tonnage, the contact stays on the map.
* A direct check without playing: a log line in `SetupUnit` when `unit->m_nFlags & 1`.

## 11. What a fix has to do

None of these needs a new field in a save file.

1. **Do not respawn a booked unit** (the main fix, sh3.exe, `SpawnUnits` and `UpdateUnits`): skip a unit with
   `m_nFlags & 1` on the server side, i.e. do not post 0x72 for it. The decision is made only by the session, never by
   a replay (the replay obeys the 0x72 messages in the log), so old saves load as before and new saves load in the
   original game; they simply contain no respawn of a dead unit. The unit stays in the mission as a record that is
   never shown. To make it disappear from radio contact reports as well, either leave it out of
   `CampaignRadioMessages` (same bit) or stop its movement. Deleting the unit at its despawn instead would be cleaner
   but changes when a mission ID is released, in the session and in the replay of saves written without the fix;
   avoid it.
2. **Do not despawn a group over a sinking member** (optional, same file, `ReleaseDistantUnits`): while a member is
   within 36 km of the boat and its hull is sinking or broken (`ColisionableObject` state not 0, or hit points 0),
   keep the group. Again a server-side decision, no format change. Without it, a ship that sinks unbooked is still
   re-formed with its convoy.
3. **AI-01** (in work): books and detaches ships sunk after a load, which is the precondition of 1 for them.
4. **After a load, take the commander off a booked unit** (small, at load time): after request 0xCB, for every
   spawned unit with `m_nFlags & 1` whose record still has a commander, send the commander message 0x2DD7AA02.
   `Leave` then only unlinks the commander (`OnUnitDestroyed` returns at the bit). Closes 6.2 completely, also the
   60-degree case.
5. **Lost parts after a load** (cosmetic, optional): at the end of a load delete the objects whose `DamageEffects`
   is in state 2 or 3, or let the 0x4B / 0x4C handlers delete the part at once while the master's mode is 3.
6. If test A shows a real mismatch of IDs: make the replay release self-deleted controllers' IDs in the session's
   order, or (a format change, behind a switch that is off by default) write the unit's mission ID next to each
   object's state. Do not start this before a run shows it.

## 12. Summary of confidence

| claim | confidence |
| --- | --- |
| the kill is one bit, read only against double booking; spawn, despawn and the engine ignore it | confirmed |
| a sunk ship's unit lives until 500 m / 30 s on the bottom under water / the break; a wreck not under water stays for good | confirmed |
| a despawn drops all damage; a respawn is intact; a group is despawned by its leader's distance | confirmed |
| so a wreck (or a sinking convoy member) that is despawned comes back afloat, booked, worth nothing | confirmed by reading; test B / C |
| a load restores a sunk ship's hull state completely (removed: removed again; present: sinking again) | confirmed link by link; the conclusion needs test A |
| "the commander has left" is not saved; with AI-01 ships sunk after a load are not booked and stay in the convoy | confirmed chain; test D |
| a ship booked on the 60-degree test and afloat gets a working commander back at a load | plausible, rare |
| lost parts of every ship reappear and fade or sink again after every load | confirmed by reading |
| network IDs can differ between session and replay in long missions | unproven; only if test A fails |

## 13. Fix (AI-02, `FixSunkShipsReturn`, default 1, 2026-11-28)

Implemented: items 1 and 4 of section 11 and the radio filter of item 1, behind one category B switch (entry:
[GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ai-02)). Item 2 (keep a group spawned while a sinking member is near) was
rejected by the user and is not done; items 5 and 6 are untouched. Line numbers are HEAD's.

* **No respawn** (`Mission/MisUnits.cpp`): `UpdateUnits` (and the `!force` path of `SpawnUnits`, which has no
  caller) skips a loose unit with `m_nFlags & 1` before the create message 0x72 is posted. Units with
  `Commander` 1 or 2 are left to the original code. The loops run only with `m_bServer`, so a replay and a
  network client obey the 0x72 they are given, as before. A group that is about to spawn has its sunk members
  taken out first (`DetachSunkMembers`: the original messages 0x75 for a new leader and 0x74 for the detach, the
  sequence a sinking ship's commander produces itself). This is a guard: `cmdr_AIUnit::Leave` detaches before it
  books, so no group holds a booked unit in a normal game.
* **Radio reports** (`Mission/CampaignRadioMessages.cpp`): `ReportUnit` returns for a booked unit; `ReportGroup`
  counts the living members and reports from the first of them when the leader is booked.
* **End of a load** (`CMisUnitsConfig::ReleaseSunkCommanders`, called from `CPageGame::ResetAlpha` after request
  0xCB): the commander of every spawned, booked unit gets the leave message 0x2DD7AA02 (p1 0), as
  `obj_Hydro::Destroy` sends it; this closes 6.2 completely. It runs after AI-01's `SimAIAfterLoadRefresh`, which
  does not restart a commander that has left.

A correction to 5.4 ("sunk by the player or by others") and to HARBOUR_AND_RESPAWN.md 2.4: `OnUnitDestroyed`
returns without booking only when the unit's object has no `ColisionableObject` controller (class 0x3420F55B,
the lookup at `MisUnits.cpp:813`). A ship with the controller and **no attacker** (`m_nAttacker` -1, a nil id)
is booked: 0x77 is posted and `RegisterKill` sets the bit, with nobody tallied. So with the fix a ship sunk by a
collision, a grounding or another unit's fire does not come back either. What still comes back is the ship
that is never booked at all: the slow, upright sinker of 3.2 that stays in its group (the second case of 5.4).

Not changed: the mission unit of a booked ship stays in the mission as a record that the engine moves and that
is never shown; a save contains nothing new; the bit is gone with the mission at the next patrol start
(HARBOUR_AND_RESPAWN.md Q2). Not run in the game: PLAYTEST.md section 7.
