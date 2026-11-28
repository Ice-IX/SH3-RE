# Aircraft rockets and the depth-under-keel ping

Read-only investigation, 2026-11-28. Nothing was built or run. Source paths are relative to
`src/silenthunter_root/silenthunter3/src/`. Line numbers are those of HEAD (4df69e3).
`SH3Sim/AIAirplane.cpp`, `SH3Sim/Turret.cpp` and `SH3Sim/Shell.cpp` are identical to tag v1.3; the
differences in the other files quoted here are crash guards and unrelated switches, so everything
below is also the original game's behaviour.

Confidence labels: **confirmed** (read in the source or the data), **plausible** (follows from the
code but depends on flight behaviour not computed here), **needs a run** (only the game can settle it).

## Short answers

| Question | Answer | Confidence |
|---|---|---|
| Do stock aircraft carry rockets? | No. Stock has no rocket weapon in code or data. | confirmed |
| Do GWX aircraft carry rockets? | Yes: five aircraft. The rockets are ordinary guns (`wpn_Cannon`) firing a shell with a smoke trail. | confirmed |
| Can the AI fire them? | Yes, through the normal gun fire control. No test excludes them. | confirmed (code path), needs a run (how often the firing window opens) |
| Is there a bug? | No bug. There are engine limits: no rocket weapon type, and the pilot flies only for bombs, never for guns. | confirmed |
| Does the depth-under-keel ping alert escorts? | No. It plays an interface sound and reports a number. Nothing in the simulation hears it. | confirmed |
| Can GWX data change that? | No. No data field connects the sounding to detection. | confirmed |

---

## Q1. Can AI aircraft fire their rockets?

### 1.1 The engine has no rocket weapon

A search of the whole source for `rocket` and `missile` (any case) finds nothing. The aircraft
weapons the simulation knows are:

- `amun_Bomb` (`SH3Sim/Bomb.cpp`): a depth charge held in the bomb bay until released.
- `wpn_Cannon` (`SH3Sim/Cannon.cpp`): every gun, with `type` = `Cannon` or `AAGun`.

Confidence: confirmed.

### 1.2 Stock data: no rockets

The stock aircraft are the 13 folders in `data\Air` (Stuka, Hurricane, Bf 109, P-38, Catalina,
Sunderland, B-24, Fw 200, Ju 88, SM.79, Wellington, Swordfish, Avenger). A search of the whole stock
`data` folder for "rocket" finds only three ship names in `Roster\American\Sea\LL.cfg` and `VV.cfg`
("Edward H. Crockett", "Davy Crockett", "Crockett Victory"). No stock aircraft carries rockets.

Confidence: confirmed.

### 1.3 GWX data: rockets are guns

GWX (`E:\SH3\GWX\data`) defines rockets as `wpn_Cannon` controllers.

Library launchers, `Library\guns.sim` (object names from `guns.dat`):

| Object | Class | type | Traverse | Elevation | shell_speed | Range | clip / ammo | reload | Fire tolerance | Muzzles |
|---|---|---|---|---|---|---|---|---|---|---|
| `3InchRocketGB` (barrel `3Inch_RocketProject_barrel`) | `wpn_Cannon` | 0 (Cannon) | 340..20 deg | -5..+1 deg | 480 m/s | 35260 m at 40 deg | 4 / 4 AP | 29 s | 2 / 3 deg | 4 |
| `5InchRocketUS` (barrel `5Inch_Rocket_barrel`) | `wpn_Cannon` | 0 (Cannon) | 340..20 deg | -5..+1 deg | 419 m/s | 23590 m at 45 deg | 3 / 3 AP | 15 s | 2 / 3 deg | 3 |

Only AP rounds are loaded; the HE, AA and star-shell slots are empty. The "Fire" sector list is empty,
so only the traverse and elevation limits restrict firing. `guns_SB.sim` holds near copies of both.

The AP round of `3InchRocketGB` is the object `x3Inch_rocketAP` in `Library\Shells_SB.dat`: an
`amun_Shell` with a `rocket_smoke_trail` child. Its damage record in `Shells_SB.zon` is
`AmmoDamageInfo` MinEF 15, MaxEF 28, AP 25, MinRadius 0.5, MaxRadius 5. The 5-inch round
(`5Inch_rocketAP`) has MinEF 17, MaxEF 35, AP 30, radius 1..6.

Aircraft that carry them (from the `.eqp` files):

| Aircraft | Rocket equipment | Dates |
|---|---|---|
| `AFB_Beaufighter` | `3InchRocketGB` on B01 and B03; `Rocket_rack1` (visual rack) on T01, T02; all other bomb nodes `BombDummy` | from 1942-11-02 (before that: two 250 kg bombs) |
| `ALB_Ventura` | `3InchRocketGB` on B13, B14; `Rocket_rack1` | from 1943-03-16 |
| `ALB_Wellington XIV` | `3InchRocketGB` on B16, B17; `Rocket_rack1` | no date limit |
| `ALBS_PB4Y2` | `3InchRocketGB` on B17..B22 (six launchers) | no date limit |
| `ALB_B24Liberator` | two launchers built into the aircraft's own `.sim` (`3Inch_Sergs_Rockets_Left_B`, `..._Rigt_B`): same values, but elevation -1..+1 deg and tolerance 1 / 1 deg; plus `Rocket_rack1` | always |

`5InchRocketUS` is in the library but no `.eqp` under `Air`, `Sea` or `Land` uses it.

All five aircraft have `level_bomber = 0` in `cmdr_AIAirplane`, so they attack as dive bombers.

`BombDummy` (`Library\Bombs.sim`) is a real `amun_Bomb` with `explosion_range` and
`explosion_impulse` of 0.002 and no effects: a harmless bomb. Section 1.5 explains why it matters.

The Beaufighter's recognition-manual text says "Ordnance in game: 2x500kg | 20 x 3" Rocket". The
equipment file gives two launchers of 4 rockets, so 8.

Confidence: confirmed (all values parsed from the files).

### 1.4 The code path that fires them

The aircraft's commander is a ship commander, so it runs the shared fire control every frame.
`SH3Sim/AIShip.cpp:533-550`:

```cpp
void cmdr_AIShip::Update(float dt)
{
    ...
    vf30(dt);      // detection
    vf31();
    vf33();        // fire control (guns)
    ...
    vf35();        // target choice
    vf36(dt);
    vf37(dt);      // the airplane's flying and bombing
```

`cmdr_AIFight::vf33` (`SH3Sim/AIFight.cpp:691`) gives every gun of the unit a target. There is no
test of the weapon's name or of the unit being an aircraft. The tests are:

1. The contact must be seen by a lookout (`AIFight.cpp:718`):
   ```cpp
   if (!(p->m_nFlags & 1) || prio[p->m_n1C] < 0)
       continue;
   ```
   Bit 0 is the visual sensor. A contact held only by radar is not fired at.
2. The priority table (`AIFight.cpp:77-85`). An aircraft is commander kind 5. A cannon without AA
   rounds uses the third row: `{ 0, 4, 4, 4, 4, -5, 0 }`. So the rocket launcher engages submarines
   (kind 1), warships (2), merchants (3) and kind 4, and never other aircraft.
3. Ammunition (`AIFight.cpp:754-763`): against a non-aircraft target it takes AP if any is left.
4. Range (`AIFight.cpp:766-770`):
   ```cpp
   SSimAIWeapon *w = &g_SimAIWeapons[g->m_nClass];
   if (best->m_fDist > w->fMaxFireRange) {
       g->m_n19C = 0;
       continue;
   }
   ```
   The launcher is class 0, `[AI Cannons]` of `Cfg\Sim.cfg`: 31000 m in GWX (6000 m in stock).
5. The order (`AIFight.cpp:799-801`): a burst of `clip_size` rounds after a delay of
   `((1 - skill) + 0.2) * U(0, Max fire wait)`; GWX's wait is 6 s. The aim error is
   `(1 - skill) * U(-3, +3)` degrees in yaw and in pitch.

The gun then fires only when it bears. `wpn_Cannon::Update` (`SH3Sim/Cannon.cpp:776-789`):

```cpp
bool ok = (m_n130 & 2) ? vf26(m_Yaw.m_f10, m_Pitch.m_f10) : vf26(m_Yaw.m_fC, m_Pitch.m_fC);
if (!ok) {
    if (m_b199)
        m_n19C = 0;
    return;
}
if (!(m_n130 & 2)) {
    if (!(SimAngDist2(m_Yaw.m_fC, m_Yaw.m_f14) < m_f1B0))
        return;
    if (!(fabs(m_Pitch.m_fC - m_Pitch.m_f14) < m_f1B4))
        return;
}
```

`obj_Turret::vf26` (`SH3Sim/Turret.cpp:388`) refuses any direction outside the traverse and
elevation limits. The limits are in the aircraft's own frame. So the rockets leave only while the
aim direction (line of sight plus ballistic elevation, lead and aim error) is within 20 degrees
either side of the nose and between 5 degrees below and 1 degree above it (B-24: 1 degree either way).
A wrapping arc (340..20) is handled correctly by `SimClampAngle` (`Turret.cpp:524`).

A cannon firing AP fires all its muzzles in one shot (`Cannon.cpp:803`):

```cpp
int n = (m_n134 == 1 || type == 2 || type == 3) ? m_n1A4 + 1 : m_nAmmo;
```

So each launcher fires its four rockets as one salvo. The stock is 4, so there is one salvo per
launcher per sortie; the 29 s reload has nothing left to load.

The gun also refuses to work when damaged (`*m_pA4 >= 0.6`) or under water. Nothing else gates it.

Confidence: confirmed.

### 1.5 The pilot flies only for bombs

`cmdr_AIAirplane::vf37` (`SH3Sim/AIAirplane.cpp:145-149`):

```cpp
CAIPoint *t = (CAIPoint *)m_nFC;
CSimUnit *u = (CSimUnit *)m_nF8;
if (t && t->m_p14 && AP(u)->m_pBombs) {
    ... approach, dive, bomb release ...
} else {
    ... fly the group's waypoints ...
}
```

`m_pBombs` is the bomb bay list (`amun_Bomb::Init` links each bomb into it, `Bomb.cpp:65-67`). With
an empty bay the aircraft flies its waypoints and never turns towards a target. Guns then fire only
if the target happens to pass through their arc.

This is why GWX fills the Beaufighter's free bomb nodes with `BombDummy`: the dummies keep the bay
non-empty, so the aircraft makes attack runs, and the rockets fire during them. A dive bomber
releases one bomb per pass (`AIAirplane.cpp:221-227`), so twelve dummies give up to twelve passes.

When the firing window opens during an attack run (derived from `vf37`, lines 150-185):

- Far approach: the aircraft flies at the target at height `tan(15 deg) * 25 s * cruise speed`. For a
  cruise speed of 100 m/s that is about 670 m. The target is then more than 5 degrees below the nose
  until it is about 7.7 km away. Beyond that distance the library launcher can bear, and GWX's
  31 km cannon range allows the shot if a lookout has the target. A salvo from that distance, with up
  to 3 degrees of error, will almost always miss.
- Dive: inside half of the 25 s range the aircraft steers at a point at the target. The target is
  near the nose, so any rockets still aboard can fire at short range.

Which of the two happens first in practice depends on when the aircraft's lookout sensor sees the
boat and on the aircraft's real pitch attitude. Confidence: plausible; needs a run.

The B-24's own launchers (1 degree either way) can bear only in the dive.

### 1.6 What a hit does

The rocket is an `amun_Shell` (`SH3Sim/Shell.cpp:123-176`). It has no motor: it leaves at
`shell_speed` plus the aircraft's velocity and flies a drag-and-gravity path. A traced hit goes
through the hit manager like any shell (`Shell.cpp:162-173`):

```cpp
SSimHit *hit = mgr->Trace(obj->world.t, pos, 0, this);
if (hit) {
    ...
    SimHitMgr(m_pGame)->Explode(hit->m_vAt, 0, this, hit);
    break;
}
```

Damage is the shell's `AmmoDamageInfo` (section 1.3) against the zone's armour
(`SH3Collisions/AmmoDamageInfo.cpp`). With MinEF 15, MaxEF 28 and AP 25 a 3-inch rocket hits about
like a medium gun round. A miss into the sea makes a splash and the shell dies 5 m down
(`Shell.cpp:139-151`), with no underwater explosion.

Submerged boat: fire control needs a visual contact, so a boat no lookout sees is not fired at. A
boat at periscope depth that is seen can be fired at; rockets can reach a hull less than 5 m down.

Confidence: confirmed (code and data); the damage level in play needs a run.

### 1.7 Verdict

- Rockets are carried in GWX only, and the AI can fire them. No code path excludes them.
- Nothing here is a bug of the original code. The original has no rocket weapon; GWX built one from
  a fixed forward gun. This is a mod working inside an engine limit.
- Real limits a player will notice:
  - one salvo of four per launcher per sortie;
  - the salvo may be thrown away at very long range, because the only range test is GWX's 31 km
    `[AI Cannons]` limit;
  - the rockets fire only at a target a lookout sees;
  - an aircraft with guns but no bombs never makes an attack run (worked around by `BombDummy`);
  - the Beaufighter carries 8 rockets, not the 20 its manual page states.

### 1.8 Existing fixes that touch this

None changes rocket behaviour. Related entries in `FIX_STATUS.md` / `GAMEPLAY_FIXES.md`:

| Entry | Relation |
|---|---|
| AI-01 `FixAIAfterLoad` | Aircraft created at mission start lose their commander after a load. Without it they fire nothing, rockets included. |
| SIM-101 `FixNetMultiBarrelShots` | Multiplayer only: the client-side directions of multi-muzzle shots. A four-muzzle rocket salvo is such a shot. |
| SIM-108, SIM-109 | Bomb release crash guards (also cover `BombDummy`). |
| SIM-107, SIM-114, SIM-115 | Cannon crash guards. |
| SIM-03, GE-09, GE-12 | Airplane autopilot NaN, Stuka siren, airplane sound. Unrelated to weapons. |

### 1.9 Fix options (enhancements, not bug fixes)

Neither exists today. Both would be new switchable behaviour, default off.

1. **Attack run for forward guns.** In `cmdr_AIAirplane::vf37` take the attack branch also when
   the bay is empty but a non-AA cannon with a narrow traverse still has AP rounds. The bomb-release
   block is already guarded by `AP(u)->m_pBombs`. Line 171 already has a no-bombs term
   (`dist * 0.0033333334f`) that the outer condition makes unreachable, which suggests the
   developers once intended gun runs. This would make `BombDummy` unnecessary and would also make
   bomb-less fighters strafe, which changes stock behaviour. It needs its own decision.
2. **Rocket fire range.** Hold the fire order of a fixed forward cannon on an aircraft until the
   target is inside a set distance (for example 1500 m), so the single salvo is fired in the dive.
   The same effect is available in data alone by lowering the launcher's "Range" value, but
   `fMaxFireRange` is global per gun class, so data cannot limit rockets without limiting ship guns.

### 1.10 In-game test

GWX, single mission, date after 1942-11-02, one veteran `AFB_Beaufighter` group with a waypoint over
a surfaced, stopped U-boat in clear daylight. Watch from the external camera.

- Smoke trails from the wings: the rockets fire. Note the distance (far in level flight, or in the
  dive).
- No rockets on any pass until the aircraft leaves: the firing window never opens; the elevation
  limits are then the cause.
- Repeat with a novice crew (larger aim error and delay) and with `ALB_B24Liberator`.
- Repeat with the boat at periscope depth to check the visual-contact rule.

---

## Q2. Does the depth-under-keel ping give the boat away?

### 2.1 What the command does

The command is `CMD_Get_depth_under_sub_keel` (id 120, `sh3commands/Commands.h:130`;
`Get_depth_under_sub_keel` in `Cfg\Commands_en.cfg`). Three handlers react to it and to its reply
`CMD_Report_depth_under_keel` (id 187). A search for both ids finds no other user.

**1. The sound.** `sh3commands/InOutCmd/SoundCmd.cpp:154-157` and `:73-77`:

```cpp
case CMD_Get_depth_under_sub_keel:
case CMD_Sonar_ping:
    SonarPing();
    return 0;
...
void SoundCmd::SonarPing()
{
    if (g_pGame->m_sound)
        ((sVirtual *)g_pGame->m_sound->Message(SNDMSG_GET_CHANNEL, 0, 0))->Message(1000, 0x15, 1);
}
```

Message 1000 goes to `SdMenu::Message` (`SH3Sound/SdMenu.cpp:99-102`), which plays entry 0x15 of the
interface sound table (`SdMenu.cpp:6-12`): `"Menu.Echolot_ping"`, the file `Echolot_ping.wav` in
`Sound\Sh3.sdl`. It is an interface sound, in the same table as the menu click. It has no position
in the world and sends nothing to the simulation.

**2. The measurement.** `sh3commands/InOutCmd/SubCmd.cpp:193-204` and `:1158-1165`:

```cpp
float SubCmd::ReportDepthUnderKeel()
{
    float depth = ComputeSeaFloorDepth();
    PosObject *b = GetGame()->m_7f8;
    depth -= (b->m_28->m_74 + b->m_94) * 10.0f;
    float error = fabsf(depth) * 0.05f;
    depth += RandRange(-error, error);
    if (depth < -1000.0f)
        depth = -1000.0f;
    g_pSubWeapon->SetDepthOffset(depth);
    return fabsf(depth);
}
...
case CMD_Get_depth_under_sub_keel: {
    float depth = ReportDepthUnderKeel();
    if (!p1) {
        *(float *)&p1 = (float)fabs(depth);
        SendCommand(CMD_Report_depth_under_keel | CMDF_CREW, p1, 0, 0);
    }
    break;
}
```

It reads the terrain height under the boat, adds up to 5 % random error, and stores the number in
the player's targeting object (`CSubTargeting::SetDepthOffset`, `Mission/MisTargeting.cpp:676`:
`m_n1c = d;`). That is a single float on the player's side.

**3. The report.** `SubCmd.cpp:1152-1157` shows message text 0x1261 (or 0x1262 for "more than
1000 m"). `sh3commands/InOutCmd/AI_SM_Actions.cpp:308-309` hands the number to the crew speech as
the variable `"DepthUnderKeel"`.

No handler sets a flag, a timer or a noise value on the boat's simulation unit. No handler sends a
message to the simulation or creates a sensor event.

Confidence: confirmed.

### 2.2 What enemy detection reads

All AI detection of any unit is one function, `cmdr_AIFight::Detect`
(`SH3Sim/AIFight.cpp:327-500`). For each of the enemy's sensors it reads from the target:

| Input | Source | Line |
|---|---|---|
| Position, range, bearing, elevation | `o->m_Frame.t` | 334-357 |
| Exposed area | `o->GetWetArea(...)` | 358 |
| Height or depth | `o->m_v10C`, `o->m_Frame.t[1]` | 374-379 |
| Light on the target | `o->GetLight(d)` | 386 |
| Target speed | `o->m_vV` | 393-397 |
| Target noise | `o->vf39()` | 402-403 |

The rest is the enemy's own sensor, its own speed, fog and waves. No term reads the target's
equipment, its sonar state, or any "pinged" flag.

The noise term for a submarine is `unit_Submarine::vf39` (`SH3Sim/Submarine.cpp:584-590`):

```cpp
float unit_Submarine::vf39()
{
    float r = unit_Ship::vf39();
    if (!m_b4BC)
        r += m_f4B8;
    return r;
}
```

- `unit_Ship::vf39` (`SH3Sim/Ship.cpp:264`) is the propeller load: (rpm / max rpm) cubed times power.
- `m_f4B8` is a constant set once at start, `SH3Sim/AIHumanSub.cpp:87`:
  `*(float *)(sub + 0x4b8) = g_SimDetection[2].fSensitivity * 1.3f;`
- `m_b4BC` is silent running. Its only writer is message 0x900FDE93 (`Submarine.cpp:1047-1048`),
  sent only by the silent-running commands (`SubCmd.cpp:1130`, `:1136`).

So the boat's noise depends on shaft speed and on silent running, and on nothing else. The sounding
changes neither.

The player's active sonar ping (`CMD_Sonar_ping`) plays the same sound (`SoundCmd.cpp:155`) and
reports the target range (`SubCmd.cpp:1212-1214`). It also writes nothing that `Detect` reads. The
earlier finding holds: the player's S-Gerät and its ping play no part in enemy detection.

The radar warning receiver test (`Sensors/Sensors.cpp:541-544`) is in the player's own sensor code.
It tests whether the *target's* radar is on, to decide what the player detects. It is not an enemy
sensor, and there is no counterpart for sonar.

Escort tactics (`cmdr_AIShip`) act on contacts produced by `Detect`. They have no other source.

Confidence: confirmed.

### 2.3 GWX and other mods

- GWX's `Cfg\Sim.cfg` changes the hydrophone (Sensitivity 0.04, Noise factor 0.5, Speed factor 20)
  and sonar values against stock (0.03, 1.0, 15). They scale the terms in the table above. None
  refers to the sounding.
- The sound name `Menu.Echolot_ping` is fixed in the code. A mod can change the wave file, which
  changes only what the player hears.
- The H.sie / community patches reviewed in `SH3Sim/CPSim.cpp` hook `Detect` only for the wolfpack
  visual sensor. They add no ping rule.

No data field governs this. Confidence: confirmed.

### 2.4 Player answer

**No.** Ping the depth under the keel as often as you like: escorts cannot hear it, submerged or
surfaced, in stock or GWX. In the game it is a button that plays a sound in your own boat and reads
the chart depth with up to 5 % error. What escorts hear is your propellers (shaft speed, lower with
silent running), and what their sonar finds is your hull.

The real echo sounder was a possible giveaway. The game does not model that.

### 2.5 In-game test

Stock or GWX, single mission, one veteran escort stopped or patrolling slowly, calm sea. Place the
boat submerged at 2 knots on silent running, just outside the range at which the escort detects it
(find that range first by closing slowly without pinging). Hold there and give the depth-under-keel
order twenty times. The escort should not react. As a control, order flank speed: the escort should
then pick the boat up. The code leaves no doubt about the result, so this test is a formality.
