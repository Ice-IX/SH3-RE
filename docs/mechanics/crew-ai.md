# The player's crew AI: order tasks (sh3.exe)

The player's officers react to orders through `CCrewAI`, a set of order tasks in sh3.exe. This
is not the AI of computer-controlled units (that is SH3Sim.act, see [ai.md](ai.md)); the crew's
simulation (fatigue, morale, stations) is in [crew-barracks.md](crew-barracks.md). Facts are read
from the reconstructed code; *(uncertain)* marks inferences.

Source: `src/silenthunter_root/silenthunter3/src/Mission/CrewAI.cpp` (classes in `MisFight.h`).

## Structure

One `CCrewAI` per boat with six tasks. An order is a 16-bit command id (the same ids as the
player's order buttons and keys; the exact names are in the sh3commands sources) passed to
`CCrewAI::Dispatch`, which offers it to every task; `CCrewAI::Update` runs all tasks each frame.
Tasks give orders back to the boat with `ForwardMessage` (commands executed by the unit). Before an
order, `Dispatch` finds the boat's weapon system and sensor root (own and enemy side) and refreshes
the mission time and the boat's position.

| Task | Orders | What it does |
|------|--------|--------------|
| CAttackTask | 0xa8-0xab, 0x9d | attack run: only if average hull damage, flooding and engine damage are all at most 20%; dive to 25 m if shallower, wait for 80% of maximum speed and depth within 2 m, then turn -90 / -180 / +90 / +180 degrees (0xa8 / 0xa9 / 0xaa / 0xab); done within 30 degrees of the new heading, abandoned after 450 s. 0x9d: turn by the given degrees (rudder rate 3x the heading error). Helm, depth and speed orders given directly cancel an attack. |
| CAlertTask | 0xb4 | follow the plotted course waypoint by waypoint (waypoints may branch with a chance); when the boat leaves the surface, command 0x9c and a crew sound once. |
| CGunCrewTask | 0xf2-0x10a | deck gun and AA guns: target the nearest merchant (types 100-104, 0xf2 `CMD_WA_Target_nearest_merchant`), warship (0-13, 0xf3), either (0xf4) or what is in the sights (0xf5); deck gun mode (0xf6/0xf7), range 1-3 (0xf8-0xfa), target choice (0xfb-0xfe), cease fire (0xff); AA mode (0x100/0x101), range 1-3 (0x102-0x104), two more settings (0x105-0x109), cease fire (0x10a). Aims and fires each frame; aim errors are random and scale with range and with the realism settings' gun / AA accuracy (at least 0.5). |
| CTargetTask | 0xe5-0xe8 | select for the attack view the nearest visual enemy merchant (100-104, 0xe5 `CMD_WP_Target_nearest_merchant`) / warship (0-13) / either within 8 km, or (0xe8) the best torpedo target: the visual sea-unit contact within the recommended torpedo range that needs the smallest gyro angle from the next tube (solution with a 30 kn torpedo). |
| CManGunsTask | 0x117-0x119 | man the gun stations that have crew and are not ready yet, for their man time, then unman them; 0x118/0x119 cancel. |
| CSpeedTask | 0x124-0x126 | keep the boat's stations of kind 8 trained on a contact: take the nearest contact with sensor flag 8 reported in the last 30 s within 25 km (0x126: only types 0-13), re-check it every 9.98 s, drop it when it is older than 30 s; 0x124 stops. |

Gun targets selected by the crew are only applied for the player's own boat. Crew sounds
(`PlayCrewSound` ids 0-8) report found / no target, tracking, lost target and the dive alarm.

## CrewAI.cfg (Data/Cfg/CrewAI.cfg, section [CrewAI])

| Key | Default (m) | Use |
|-----|-------------|-----|
| Cannon range 1 / 2 / 3 | 1000 / 3000 / 5000 | deck gun engagement range of the range orders |
| AA guns range 1 / 2 / 3 | 300 / 700 / 1000 | AA engagement range; range 3 also scales the AA aim error |
| Cannon Selection Range | 8000 | farthest deck gun target the player can assign |
| AAGuns Selection Range | 2500 | farthest AA target |
| Recomended Torpedo Range | 2000 | torpedo officer's target search radius |
| Recomended Deck Guns Range | 2000 | search radius of "target in sights" (0xf5): the visual enemy sea unit the gun can bear on, closest to beam-on |

## Weapon stations helper (CWeaponStations)

Also in CrewAI.cpp: the player-side helper over the boat's ten weapon stations (selected weapon,
manned state, automatic mode, turret bearing and ammunition, fire mode) and `EvaluateTarget`, which
checks whether a weapon can engage a unit: target class, range, traverse and elevation arcs, the
shell's arc against the target's superstructure and any ship in between, and terrain on the line of
fire.
