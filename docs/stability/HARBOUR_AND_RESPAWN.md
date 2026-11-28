# Enemy harbours after a load, and what "do not respawn sunk units" would change

Date: 2026-11-28. Read-only investigation: the reconstructed source at HEAD (the functions quoted differ from
tag `v1.3` only by switchable fix lines, marked `STAB_...`; without them the code is the original game's), the
stock campaign and single missions (`E:\SteamLibrary\...\Silent Hunter 3\data`, read only) and GWX's
(`E:\SH3\GWX\data`, read only). No build, no game run. Paths are relative to
`src/silenthunter_root/silenthunter3/src/`; **line numbers are HEAD's** (`SUNK_SHIPS_AFTER_LOAD.md` uses
`v1.3` numbers: its `MisUnits.cpp:555` is `:569` here). Builds on [AI_AFTER_LOAD.md](AI_AFTER_LOAD.md)
(called AAL below) and [SUNK_SHIPS_AFTER_LOAD.md](SUNK_SHIPS_AFTER_LOAD.md) (SSL).

Confidence words: **confirmed** (read in the source, and in the data where data is quoted), **plausible**
(follows from confirmed code, one link not read to the end), **needs a run**.

Distances from mission files: `Long` / `Lat` are 120000 units per degree and the game treats them as metres on a
flat map (the wrap in `cmdr_AIShip::vf38`, `SH3Sim/AIShip.cpp:1814-1821`, is 4.32e7 = 360 x 120000), so the 34 km
and 36 km spawn limits are plain distances in these units.

## Answers in short

**Q1.** A ship that drives onto the shore and keeps pushing has no running commander: a running ship commander
looks 30 s ahead for shallow water every frame and backs off (1.3). By reading, the only thing a load does that
stops a commander is AAL's two slave updates of the *start scene*, plus the shore battery that stays a slave.
So "enemy harbour units steam aground after a reload" is produced by:

1. **A mission whose start is within 34 km of the harbour's ships** (confirmed). The stock *Scapa Flow* single
   mission is the example: the mission file holds only the boat; the destroyer HMS Vesper of the campaign's
   scripted layer patrols the eastern entrance 26.9 km from the start and is the one start-scene ship. After any
   load in that mission it holds its last rudder and 14 kt and runs onto the coast it patrols along. Stock
   *Narvik* (14 ships under way in the fjord at the start) and several GWX missions are the same case.
2. **Every shore battery and searchlight, at every load, anywhere** (confirmed, AAL 3.8).
3. In a career the same thing at the **own** port only (AAL section 10). For an enemy harbour reached in a
   career, reading finds **no** load effect on the ships: waypoint index, speed, heading and position are saved
   and restored, the commander is running. If a career test shows it anyway, the cause is one not found here
   (2.4 lists the candidates).

**AI-01 covers 1, 2 and 3.** Nothing else needs a fix by reading, and no candidate fix needs a save-format
change. The formation reshift cannot ground a ship (1.4).

**Q2.** No. The kill bit lives only in the mission in memory, the mission is thrown away and read again from the
three campaign files every time the 3D game is entered (patrol start, single mission start, every load), and no
career file feeds sunk ships back into it. A "do not respawn booked units" fix therefore acts **within one
patrol only**, and only on units that were booked as sunk *and* whose wreck was still in the game when the boat
went more than 36 km away. In the next patrol the harbour is full again, exactly as now. Recommendation: **do
it**; it is per-patrol by construction, and it should stay that way (no persistence across patrols).

---

# Q1. What can make harbour units steer badly after a load

## 1.1 Route progress is saved and restored (confirmed)

The commander's "group record" `SAIGroup` is sh3.exe's mission unit `CUnit` seen from SH3Sim (`Sim/AICmdr.h:53-72`;
`SimData/SimData.h:1403-1436`): `m_nWaypoint` (+0x34) is `CUnit`'s next-waypoint index, `m_n7C` (+0x7C) is
`CUnit::m_fSpeed` (the speed of the current leg), +0x78 the heading, +0x08 / +0x10 the position, +0x28 the
waypoint list, +0x74 the group (`SAIFormation` is `CUnitGroup`).

**Saved, per commander** (`SH3Sim/SimNetEx.cpp:236-251`, `CSimAIUnitNet::SerializeState`; the fight and ship
commanders' nets call it first, `:286`):

```cpp
    char *g = (char *)u->m_pGroup;
    if (g) {
        SimSerDouble(s, (double *)(g + 0x10));
        SimSerDouble(s, (double *)(g + 8));
        SimSerInt(s, g + 0x18);
        SimSerInt(s, g + 0x78);
        SimSerInt(s, g + 0x7c);
        if (s->writing)
            SimWriteInt(s, *(unsigned int *)(g + 0x34));
        else
            SimReadInt(s, g + 0x34);
```

**Saved a second time by the mission**, for every unit that is a 3D object and for every group through its
leader (`Mission/MisNet.cpp:617-647`, `CMisUnitsConfig::InstantSave`, message 0x7D; applied at `:324-335`):

```cpp
        if (unit->m_bPersistent) {
            C3DUnitsDataMsg* data = new(__FILE__, __LINE__) C3DUnitsDataMsg(); /*@852*/
            data->Init(m_id, ((SNetEntity*)unit)->m_netID, ((S3DInstance*)unit)->m_nType);   // m_nType: CUnit +0x34
    ...
    case SIMTYPE_GROUP:
        ... *(int*)((char*)obj->m_pLeader + 0x34) = m_data;
    case SIMTYPE_UNIT:
        *(int*)&obj->m_pLeader = m_data;                                                   // the unit's +0x34
```

**The waypoint list itself is not saved and does not need to be.** It comes from the mission files, or for a
random group from the instance, built with the seed the creating message 0x70 carries
(`MisNet.cpp:690-701`). Waypoints with a `Radius` are moved once at mission start
(`MissionEngine/MissionEngine.cpp:513`, `SimData/MissionObjects.cpp:799-801`) with the global generator, which a
load seeds with the save's seed at the same point of the start sequence as a new game does
(`SH3/Pages/PageGame.cpp:512` request 0x12D, `:524` request 0xCA; `Multiplayer/PageModes.cpp:445-460`, `:331`).
Same seed, same points: plausible (the draws between the seed and `m_units->Init(seed)`, `game/scene.cpp:679`,
were not compared one by one). The harbour patrols looked at below have `Radius=0`.

**Units that are not 3D objects at save time** have no state in the `.isf`; their route progress is rebuilt by
the replay: each recorded 0x6F runs one 91 s step of the mission engine with the recorded seed
(`MisNet.cpp:683-689`), and a recorded despawn 0x71 puts back position, heading, speed and waypoint index
(`MisNet.cpp:703-717`, written by `CRemove3DInstMsg::Init`, `:380-392`).

**Order at a load** (`Multiplayer/PageModes.cpp:339-354`): the whole `.sav` (all 0x72 creations) is dispatched,
then the `.isf`. So the unit exists, `SetupGroup` has copied the leader's waypoints and index to the members
(`SimData/Units.cpp:218-228`, `CopyWPFromUnit`: `ClearWaypoints()`, a fresh copy of each waypoint,
`m_nCurWaypoint = o->m_nCurWaypoint`), and then each commander's saved index, speed, heading and position land
on its record.

So a restored ship continues to the waypoint it was heading for, at the leg's speed. It does **not** start
again at waypoint 0.

What is *not* saved for a ship commander (AAL section 5): the order list (`m_p14C`: go-to, attack run, station,
zigzag, follow), the evasion flag, the hunt groups, the station offset `m_f16C` (computed again by `Init` from
the spawn positions, which the replay reproduces). After a load a ship that was off its route under an order
has no order for a moment and steers for its current waypoint until its next scan gives it orders again (the
contacts are restored).

## 1.2 A ship steers in a straight line for its waypoint, load or no load (confirmed)

`cmdr_AIShip::vf37` (`SH3Sim/AIShip.cpp:1533-1577`), no order pending:

```cpp
        if (g->m_nWaypoint < g->m_nWaypoints) {
            SSimPos *w = (SSimPos *)g->m_ppWaypoints[g->m_nWaypoint];
            ... d = waypoint - ship, horizontal, normalised ...
                rudder = (d[2] * u->m_Frame.r.m[0][2] - d[0] * u->m_Frame.r.m[2][2]) * 4.0f;
            ...
            if (dist < 1000.0f)
                NextWaypoint();
```

There is no route planning anywhere in the AI: not in the commander, not in the mission engine
(`MissionEngine.cpp:220-248` moves a non-3D unit along the straight leg too). A harbour patrol is safe only
because its author drew the legs through water. A ship that leaves its route (a hunt, an evasion, a collision
avoidance) comes back in a straight line from wherever it is. This is a weakness of the original at all times
and is not caused by a load; a load only removes the pending orders a little earlier than they would have ended.

## 1.3 A running commander does not drive onto the shore; a stopped one does (confirmed)

Every frame, last in `cmdr_AIShip::Update`, `vf38` (`AIShip.cpp:1691-1836`) probes the sea floor at a point
ahead and a point astern, each moved on by 30 s of the ship's velocity (`:1803-1830`):

```cpp
                float k = side * SHIP_F(u, 0x188) * 0.65f;                 // +-0.65 x length along the keel
                volatile float px = u->m_Frame.r.m[0][2] * k + u->m_Frame.t[0]; px = u->m_vV[0] * 30.0f + px;
                ...
                float ht = h->Height(wx, wz);
                if (((CSimUnit *)m_nF8)->m_Frame.t[1] - SHIP_F(m_nF8, 0x180) - 1.0f < ht) {
                    u = (CSimUnit *)m_nF8;
                    speed = (-0.5f - SHIP_F(u, 0x2A8)) * side * 0.970875f + SHIP_F(u, 0x2A8) / SHIP_F(u, 0x318);
                }
    ...
    if (speed != 3.402823466e+38f)
        ((CSimShipView *)m_nF8)->Stop(speed, -1);
```

Less than 1 m under the keel 30 s ahead: the engine order is reversed (it overrides `vf37`'s). The rudder is
not used, so a ship whose straight line crosses land stops short of it and hangs there, going ahead and astern;
it does not ram the beach. (The terrain height `m_fC0` of `cmdr_AIUnit::Update`, `AIUnit.cpp:281`, is a
different value: it is only the "more than 15 m of water" condition of a depth-charge drop, `AIShip.cpp:1483`,
and plays no part in steering.)

A **stopped** commander does none of this. The ship keeps the rudder and shaft orders the `.isf` gave back
(AAL 3.7) and runs on until it is aground, still pushing. That is the picture "lost their AI and steam aground",
and it points at AAL's defect rather than at a wrong waypoint.

Docked and static ships: a `DockedShip=true` unit has its engine switched off by the commander's `Init`
(`AIShip.cpp:457-458`: `*(float **)((char *)m_nF8 + 0x300) = &g_fSimNullRef;`), which runs at a load as at any
spawn; a `Speed=0` unit with one waypoint gets throttle 0 from `vf37`. Neither moves, with or without a
commander. Only ships that were **under way** at the save can run aground.

## 1.4 The formation reshift (AAL section 5, AI-01 part 3) cannot ground a ship (confirmed)

* While the leader has a commander, a member does not steer by its waypoints at all: `vf37` takes the
  station-keeping branch (`:1561`, `SimAIShipKeep(this, l, &m_f16C, ...)`). The member's copy of the route is
  used only for the 1 km test (`:1575`) and when the member later leads or sails alone.
* Without the reshift (the original after a load) the member's copy **is the leader's route**, the line the
  mission author drew. The shift moves it sideways by the member's station offset
  (`AIShip.cpp:440-455`: `x += k * dz; z -= k * dx` with `k = m_f16C / leg length`), i.e. *off* the drawn line.
  If either of the two can put a ship on a shoal in narrow water it is the shifted one, which is the normal
  state of every formation in a game played without loading.
* The 1 km test: a member that is abeam of the leader is farther from the unshifted waypoint than the leader,
  so it does not advance the formation's waypoint early; a member ahead of the leader does so with or without
  the shift (the shift has no fore-and-aft part).
* Harbour units are almost all loose units (stock scripted layer: 1942 loose ships, 30 in groups), which have
  no shift.

## 1.5 Nothing else in the load path turns a replay-created ship (confirmed, one link plausible)

* Speed and rudder: the `.isf` restores momentum, rudder state and shaft orders (AAL 3.7); the running
  commander writes rudder and throttle on its first frame (`vf37`, then `vf38`). No jump, no stale order.
* A second update as a slave would stop the commander. Every `Action(0)` in the tree was looked at again for
  one that reaches a unit's root object during the replay or the `.isf`: `CSimNetCtl::Start`
  (`SH3Sim/SimNet.cpp:307-316`, only for a controller that is not started), `SimRefresh`
  (`Sim/SimUnit.h:58-66`, only for an object with flag 4 of +0xB1, which only EnvSim's `Float` controller and
  `AimCannon` set, `EnvSim/Float.cpp:60`), the collision and damage controllers (their own `Action`, not the
  object's), the ammunition restore (`SimNet.cpp:501`, `:523`, new objects). None does for a ship whose root
  controllers started on the first update. The `Init`s that ask for a retry sit on gun and turret nodes
  (`Cannon.cpp:344`, `Turret.cpp:234`: an animation controller not ready) and on the submarine torpedo system
  (`SubTorpedoSys.cpp`); `Start` on a child node updates the child's subtree only. **Plausible**, as in AAL
  10.1(b): true for the classes, not checked for every model file. An AI submarine whose torpedo system sits on
  the root object would be the exception (GWX docks S-class boats in Scapa Flow; they do not move).
* The terrain maps are loaded before the replay runs (`PageGame.cpp:560`, the trace "After LoadTerrainMaps",
  then request 0xCB at `:581`), so land units placed by `SetupUnit` (`MisUnits.cpp:388-389`) get the right
  height.

## 1.6 Which harbour units are start-scene units (confirmed in the data)

AAL section 10: the units within 34 km of the boat's start position, inside their time window, are created by
`SpawnUnits(true)` (`game/scene.cpp:752`), updated twice as slaves, and stopped. A single mission reads the
three campaign layers as well as its own file (`game/gameinfo.cpp:2140-2151`), so campaign units near the start
count.

Units within 34 km of the start (ships: under way / all; the campaign columns are the scripted and land layers
at the mission's date):

| Mission | Mission file: ships, aircraft | Campaign layers: ships, land units | Remark |
|---|---|---|---|
| stock **Scapa Flow** (10 Oct 1939) | 0 / 0, 0 | 1 / 1, 0 | the one ship is HMS Vesper, see below |
| stock **Narvik** (13 Apr 1940) | 14 / 14, 1 | 0 / 0, 0 | Warspite's force and four German destroyers, all under way in the fjord |
| stock Malta | 14 / 14, 12 | 0 / 0, 0 | a convoy and air groups at sea |
| stock Gibraltar | 0 / 0, 0 | 2 / 2, 0 | start 125 km from the base: strait patrols |
| GWX Scapa Flow | 0 / 0, 0 | 1 / 12, 0 | Vesper again; the other 11 are block ships (static) |
| GWX Narvik I | 0 / 0, 0 | 4 / 21, 1 | start 18 km from the base |
| GWX Evacuation | 30 / 30, 4 | 0 / 12, 1 | start 18 km from a base |
| GWX U-1195 (Portsmouth 1945) | 10 / 10, 0 | 1 / 17, 22 | start 33 km from the base |
| GWX April Fool | 0 / 0, 0 | 4 / 20, 14 | starts in a port |

(The convoy missions have their convoy as start units; that is AAL's known case and not a harbour.)

**Scapa Flow, the example.** The mission file `SingleMissions/English/Scapa Flow/Scapa Flow.mis` contains one
unit, the boat, at 2.642 W 58.961 N; stock and GWX use the same file. Everything else is the campaign.
`Campaign_SCR.mis`, stock `[Unit 1503]`:

```
Name=HMS Vesper   Class=DDV&W   Type=4   Speed=14   GameEntryDate=19390801   GameExitDate=19451231
position 2.829 W 58.837 N; six waypoints between 2.815-2.871 W and 58.764-58.844 N, Loop=... back to 0
```

It is 26.9 km from the start, on an endless loop along the east side of the islands, in front of the entrances
the mission is about, and never more than 36 km from a boat that goes into the Flow. It is created with the
start scene; after any load in this mission its commander is stopped (original game) and it runs on at 14 kt
with the rudder of the moment of the save. The Flow's own ships (centre 3.1 W, 55 km from the start) are not
start units: they come into being when the boat is within 34 km, in the session, and a load brings them back
through their recorded 0x72 with a working commander. The 20 shore batteries and searchlights of the Flow
(stock land layer, type 403; GWX type 408) are dead after every load whichever way they were created.

So in the best-known enemy-harbour scenario of the game, a save and reload leaves the guard destroyer aground
and the coast defences silent, while the ships in the anchorage behave. Confidence that this is the mechanism
behind the recollection: **plausible to likely** for a single mission; for a career see 1.7.

## 1.7 A career patrol to an enemy harbour

The scene of a career load is the home port (AAL 10.1(a)); no enemy harbour is within 34 km of a German base.
The harbour's ships are replay-created: commander running, route state restored (1.1), shallow-water guard
active (1.3). By reading they patrol on after a load. What a load does break there in the original:

* every battery and searchlight in range (confirmed);
* pending orders are dropped (1.1), which matters only for ships that were chasing something.

**If a career test shows grounded harbour ships anyway**, the candidates, none of them supported by reading:
a second slave update through a root-level controller that needs a retry in some model (1.5); saved states
landing on the wrong objects in a long patrol (SSL section 8, the order of network IDs: a harbour with many
units is where it would show); or simply 1.2 seen after the load (ships that had been hunting the boat,
returning across land and hanging at the shore, which also happens without a load).

## 1.8 Does AI-01 cover it, and what would a further fix need

| Mechanism | Produces "aground after a reload" | Confidence | AI-01 |
|---|---|---|---|
| start-scene ship under way (single mission near a harbour; the own port in a career) | yes, the typical picture | confirmed chain; the look needs a run | fixed (commander restarted, it steers and backs off again) |
| shore battery / searchlight, every load | no grounding; "harbour defence lost its AI" | confirmed | fixed |
| waypoint index or route progress lost | would, but it is not lost | confirmed | not needed |
| formation members without the sideways shift | no | confirmed | restored anyway (part 3) |
| orders dropped at a load, then straight line to the waypoint | at most "hangs at the shore" | confirmed code, effect needs a run | not covered, not load-specific |
| retry controller on a root object / network-ID order | would stop or scramble ships | unproven | AI-01 restarts any stopped commander that still drives its unit, so the first is covered if it exists; the second is not |

No fix beyond AI-01 is indicated by reading. If the straight-line return (1.2) is to be improved, that is an AI
change in SH3Sim (for example: when the shallow-water guard fires, also steer for the deeper of the two sides),
with no save data involved. Saving the order list would be the only item here that needs new data in the `.isf`;
it is not needed for this symptom. Old saves in which a ship already sits aground load with AI-01 as any other:
the commander runs again and backs it off if it still floats.

## 1.9 Tests that settle what reading cannot

Original 1.4b, or our build with `FixAIAfterLoad=0`; external camera.

* **H1, Scapa Flow single mission.** Start, save at once, load. Follow HMS Vesper (east of the islands,
  27 km south-west of the start). Expected: it no longer turns at its waypoints and runs aground within
  minutes; with `FixAIAfterLoad=1` it keeps its loop. Then enter the Flow, save, load: expected the ships
  inside react as before, the batteries never fire (original) / fire (fix).
* **H2, career.** Sail to an enemy port with patrol traffic (Scapa Flow in autumn 1939: two or three
  destroyers on five-waypoint loops inside), save with a patrol ship in sight, load, watch it for two of its
  legs. Expected by reading: it turns at its waypoints. If it runs straight on: the case of 1.7, and the next
  step is the log line of AAL section 7 (`running` and `m_bMaster` of each `cmdr_AIShip` behind the
  `ConfigObject` loop), plus one in `CSimNetCtl::Start` naming any controller it has to start.
* **H3, the straight line.** No load: let a harbour patrol chase the boat away from its loop, break contact,
  watch its return. Expected: straight for its waypoint; where land is between, it stops at the shore and
  shuttles. This shows how much of the "aground" impression needs no load at all.

---

# Q2. Would "do not respawn sunk units" empty a harbour for the rest of the career?

## 2.1 How a patrol's mission is built, and when (confirmed)

`CGameSim::LoadScene` (`game/scene.cpp:633`; its only caller is `CPageGame::LoadGame`,
`SH3/Pages/PageGame.cpp:477`, run each time the 3D game is entered) at `:664-667`:

```cpp
    m_units->Reset();
    m_mission->Clear();
    m_gameInfo->LoadMission(m_mission);
    m_units->SetupPlayerUnit();
```

`CMission::Clear` empties units, groups, random groups and both name maps (`SimData/Mission.cpp:52-57`).
`CGameInfo::LoadMission` for a career (`game/gameinfo.cpp:2152-2163`):

```cpp
        m->Deserialize("data/Campaigns/Campaign/Campaign_RND.mis");
        m->Deserialize("data/Campaigns/Campaign/Campaign_SCR.mis");
        m->Deserialize("data/Campaigns/Campaign/Campaign_LND.mis");
        date = (g_startYear * 100 + g_startMonth) * 100 + g_startDay;
        SubstractMinutesFromDateAndTime(date, 0, 259200, &dateFrom, &time);
        AddMinutesToDateAndTime(date, 0, 172800, &dateTo, &time);
        m->FilterMissionByDates(dateFrom, dateTo);
```

The three files as shipped, cut down to what is in the game between 180 days before and 120 days after the
patrol's start date (`SimData/Mission.cpp:637-670`). Nothing else goes in: the only career input is the date
and the briefing text. A single mission adds its own file (`:2140-2151`).

So the mission, and with it every `CUnit::m_nFlags`, is new:

* at every **patrol start**;
* at every **load**, where the kill bits of the patrol so far are then set again by the replay: the kill is the
  logged message 0x77 (`Mission/MisNet.cpp:755-765`, `RegisterKill`);
* a **return to base** ends the scene; the next patrol is a new `LoadScene`.

## 2.2 Nothing about destroyed units survives a patrol (confirmed)

* **The kill bit** is `unit->m_nFlags |= 1;` (`Mission/MisUnits.cpp:569`), memory only. `CUnit::Save` does not
  write it, and a career never writes a mission anyway: the only caller of `CMission::Serialize` in sh3.exe is
  the multiplayer mission generator (`Mission/MissionGenerator.cpp:798`).
* **`[DestroyedUnit n]`** (`SimData/Mission.cpp:88-104`) is a list of *names*, read so that a random group
  does not give a new ship the name of a sunk one (`SimData/UnitNames.cpp:291-295`). It removes or marks no
  unit. `RegisterKill` adds to the map in memory (`MisUnits.cpp:573`); the map is cleared with the mission. The
  six campaign files (stock and GWX) contain no such section (searched).
* **The career files** keep, per patrol, the logbook: number, name, class and tonnage of the ships sunk
  (`game/gameinfo.cpp:1688-1695`, read back at `:3173-3179` and `:4080-4084`). `m_sunkShips` is used in
  `game/gameinfo.cpp` only: results, logbook, renown. It is never given to the mission.
* The patrol's destroyed list `m_destroyed` is cleared by `Reset` (`MisUnits.cpp:115`).

So the original campaign has no memory: a battleship sunk at her berth is there again in the next patrol as
long as her entry and exit dates include it.

## 2.3 Where a harbour's ships come from, and how each kind comes back

The layers in the data (counts over the whole file):

| Layer | Stock | GWX | Contents |
|---|---|---|---|
| `Campaign_LND.mis` (land) | 391 units | 2584 units | only types 400-408: naval bases, batteries, searchlights. No ships |
| `Campaign_SCR.mis` (scripted) | 1972 ships: 216 `DockedShip`, 22 with speed 0, 1734 under way | about 12400 ships and submarines, 5322 of them docked, 629 with speed 0; also aircraft | fixed units with entry and exit dates |
| `Campaign_RND.mis` (random) | 1716 groups | 2849 groups | traffic templates |

Scapa Flow, 14 Oct 1939, within 22 km of 3.1 W 58.9 N:

* **Stock scripted layer, 8 ships:** HMS Royal Oak (`Type=11`, speed 0, in the game 4 to 14 Oct 1939 only),
  HMS Gurkha, Blencathra, Atherstone (speed 0), HMS Jaguar, Hambledon, Holderness (12-14 kt on four- and
  five-waypoint loops, `Loop=0` at the last waypoint), a tug on a 14-waypoint route. **Land layer:** the base,
  15 batteries and searchlights in two groups, 5 loose searchlights. **Random layer:** one coastal traffic
  group passing 21 km off (one ship, an attempt every 23 h at 50 %).
* **GWX scripted layer, 20:** Royal Oak, Gurkha and three more destroyers docked, eight docked merchants, tankers,
  trawlers, fishing boats and a barge, a floating dock, a docked S-class submarine, four patrols (HMS Jaguar, two V&W on
  loops, an armed trawler on 30 waypoints), a tug. **Land layer:** the base and 21 batteries and searchlights.
  **Random layer:** "Scapa TF 39" (12 templates, starts in the Flow, an attempt every 37.5 days at 25 %),
  "Scapa Patrol 39" (every 7 h at 81 %), "North Sea Patrol 39" (every 5 days at 77 %), two coastal routes.

How each kind returns:

| Kind | Within a patrol | Next patrol |
|---|---|---|
| scripted unit, docked or on a loop (`[Unit n]`, one `CUnit` for the whole patrol) | 3D while within 34 km and in its time window (`MisUnits.cpp:746-756`); released past 36 km, the unit kept (`:621-626`, `ReleaseUnit` `:421-441`); created again **intact** at the next approach between 20 and 34 km (`SetupUnit` `:386-396` clones the model). No test of the kill bit (SSL 5.3) | read again from the file: back, if the date is inside `GameEntryDate`..`GameExitDate` |
| land unit | the same code path | back |
| random group | the mission engine rolls a new **instance** every `DelayMinInterv` minutes with `SpawnProbability` (`MissionEngine.cpp:451-476`); an instance within 45 km becomes a new group of new units (`MisUnits.cpp:289-294`, `SimData/Mission.cpp:1096-1135`), named so as not to repeat a sunk name. A sunk ship of one instance says nothing about the next | new rolls from the patrol's start (`DoInitialEvolve`, `MissionEngine.cpp:535-556`) |

A sunk scripted ship comes back within a patrol only if its mission unit still exists at the despawn, i.e. its
3D wreck was not removed (SSL 3.3: removed at 500 m, after 30 s of bottom contact fully under water, or when it
breaks in two). **A harbour is where the wreck stays**: the water is shallow, a large ship settles with her
upperworks out of the water, state 2, for good. So sunk at her berth, left behind by 36 km and approached
again, she is afloat and intact, with the kill bit still set: a target that costs torpedoes and books nothing
(`MisUnits.cpp:716-717`: `if (unit->m_nFlags & 1) return;`). This is the case the fix is for.

## 2.4 What the fix changes, exactly

The fix of SSL 11.1: in `UpdateUnits` (`MisUnits.cpp:746`) and `SpawnUnits` (`:654`), skip a loose unit with
`m_nFlags & 1` when the session decides to spawn, so no 0x72 is posted for it. A replayed 0x72 is obeyed as
before (`MisNet.cpp:720-728`), so old saves load unchanged and need no new data.

* **Scope in time: the running patrol.** The bit is gone with the mission at the next patrol start (2.1). At a
  load inside the patrol the replay sets it again (0x77) and the log contains no respawn of the unit, so the
  berth stays empty across loads of that patrol. The start scene of a load (`SpawnUnits(true)`) is built before
  any 0x77 is replayed, with all bits clear, exactly as the session built it: no difference there.
* **Scope in units:** scripted units and members of former random groups that were booked (by the player, by
  another unit, by any cause that reaches `RegisterKill`) and whose wreck was still present at the despawn.
  A booked unit is always loose (`cmdr_AIUnit::Leave`, `SH3Sim/AIUnit.cpp:172-183`, detaches it before the
  kill is booked), so the two loose-unit loops are the right place; `SetupGroup` needs no test.
* **Not changed:** the next patrol (full harbour again); new random instances; ships that sank without being
  booked (the unbooked convoy member of SSL 5.4) still come back; land units are never booked. (Corrected
  2026-11-28, AI-02: a ship with no attacker record IS booked: `OnUnitDestroyed` returns early only when the
  dying ship's own object has no ColisionableObject controller; with one, a nil attacker id is posted with 0x77
  and `RegisterKill` sets the bit. See SUNK_SHIPS_AFTER_LOAD.md section 13.)
* **Does a cleared harbour stay empty for the career? No.** For the rest of that patrol only, and only the
  ships actually sunk.

Gameplay points:

1. **A harbour raid's targets.** Today the player can sink the anchorage, leave by 36 km, come back and find
   it "restocked" with ships worth nothing; with the fix the berths of the sunk ships are empty and everything
   not sunk is still there. No legitimate target is lost: a unit with the bit cannot be booked a second time.
   The next patrol restocks the harbour as designed, with real targets.
2. **The wreck disappears.** After the despawn there is neither ship nor wreck at the berth (the 3D wreck is
   thrown away by every despawn today as well; the fix only stops the intact copy). Keeping the wreck would
   mean keeping damage in the mission unit, which is a different and much larger change.
3. **The ghost record.** The unit stays in the mission as a record that the engine may still move
   (`MissionEngine.cpp:189-219`: any unit with `m_bSpawned` and a speed) and that radio contact reports still
   name (`Mission/CampaignRadioMessages.cpp:561-568`, `ReportContacts`: only the time window is tested). The
   fix should leave booked units out of the reports with the same bit; a docked ship has speed 0 and does not
   move.
4. **Booked but afloat** (SSL 6.2: a ship booked on the 60-degree roll test that rights herself): today she
   returns after a despawn as a worthless target; with the fix she is gone. The tonnage was credited when she
   was booked.
5. A scripted one-off such as Royal Oak leaves the game by her exit date in any case.

Do **not** make the kill persistent across patrols. It would need a career file of sunk scripted units (a new
file, though not a save-format change) and would change the campaign's design: docked ships are in the game for
years (GWX: 5322 of them, most with an exit date in 1945), and a career would run out of harbour targets.

## 2.5 Confidence

| Claim | Confidence |
|---|---|
| the mission is cleared and read again from the three campaign files at every entry into the 3D game | confirmed |
| the kill bit is memory only; at a load it is set again by the replayed 0x77 | confirmed |
| `[DestroyedUnit n]` is a name list; no campaign file has one; a career never writes a mission | confirmed |
| the career stores only the logbook of sunk ships and does not feed it back | confirmed (`m_sunkShips` used in `gameinfo.cpp` only) |
| harbour ships are scripted-layer units (docked or on loops), the land layer holds no ships, random groups are re-rolled | confirmed in the data |
| a ship sunk at her berth usually keeps her wreck and so returns intact after a despawn | confirmed code (SSL); how often the wreck stays in a given harbour needs a run (SSL test B) |
| the fix acts within one patrol only | confirmed |

Test for the fix: SSL test B in a harbour (sink a docked ship in shallow water, go 36 km away, return): without
the fix she is afloat and books nothing; with it the berth is empty; after ending the patrol and starting the
next she is there again in both.
