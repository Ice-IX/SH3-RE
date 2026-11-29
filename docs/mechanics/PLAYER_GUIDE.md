# Silent Hunter III mechanics for players

What actually happens under the hood when you play Silent Hunter III 1.4b, explained in player
terms. Everything here is read from the reconstructed source code of the game (see
[README.md](README.md) for the programmer's overview). Each section ends with a "Details:" line
that points to the in-depth page for modders and programmers.

How to read this guide:

* **Numbers written into the code** (fixed in `sh3.exe` or a plugin) are given as they are.
* **Numbers that come from the game's data files** (for example `data/cfg/basic.cfg`,
  `Data/Cfg/Sim.cfg`, `Data/Cfg/Sensors.cfg`, the ship and torpedo files) are not quoted here,
  because they belong to the game, not to this project, and because mods change them. The guide
  says which file holds them; open your own copy to see the values your installation uses.
* **"Built-in default"** means the value the code uses when the key is missing from its file.
  The shipped file may set a different value.
* *(uncertain)* marks points the code does not settle.
* Units: knots (kt), metres (m), kilometres (km), seconds (s), minutes, hours (h). 1 kt =
  0.515 m/s. Tons are long tons.

## Contents

1. [The ten facts most worth knowing](#the-ten-facts-most-worth-knowing)
2. [Realism settings and the renown multiplier](#realism-settings-and-the-renown-multiplier)
3. [How the enemy detects you](#how-the-enemy-detects-you)
4. [Your own sensors and the watch](#your-own-sensors-and-the-watch)
5. [Contacts and the map](#contacts-and-the-map)
6. [Torpedoes](#torpedoes)
7. [The TDC and targeting](#the-tdc-and-targeting)
8. [Deck gun and flak](#deck-gun-and-flak)
9. [Escorts and depth charges](#escorts-and-depth-charges)
10. [Aircraft and air cover](#aircraft-and-air-cover)
11. [Diving, depth, battery, air and oxygen](#diving-depth-battery-air-and-oxygen)
12. [Damage, flooding and repairs](#damage-flooding-and-repairs)
13. [Your crew](#your-crew)
14. [Time compression](#time-compression)
15. [The world around you: spawning, convoys, radio](#the-world-around-you-spawning-convoys-radio)
16. [Weather and time of day](#weather-and-time-of-day)
17. [The career](#the-career)
18. [Quick (random) missions](#quick-random-missions)
19. [Multiplayer basics](#multiplayer-basics)
20. [What is not in the game](#what-is-not-in-the-game)

## The ten facts most worth knowing

1. **Renown is multiplied by `0.25 + 0.0075 x realism %`**: 0.25 at 0 %, 0.625 at 50 %, 1.0 at
   100 %. Everything you sink and every patrol bonus is scaled by it.
2. **Propeller noise grows roughly with the cube of your speed.** At 2 kt you make about 4 %
   of the propeller noise of 7 kt; at 4 kt about 22 %.
3. **Silent running** drops you to ahead slow once and removes a fixed extra noise that your boat
   otherwise always makes. It does not stop you from ordering more speed afterwards.
4. **Escorts remember a lost contact for 15 minutes** (built-in default) and an anti-submarine
   group hunts for at most one hour.
5. **Before 1942 escorts set their depth charges no deeper than 100 m**; from 1942 the limit is
   500 m.
6. **Only the T I family leaves a wake that ships spot**, and only within 600 m. Electric
   torpedoes are never spotted.
7. **A damaged hull crushes shallower.** The crush depth shrinks with the hull integrity, and
   pressure damage starts at 70 % of the (reduced) crush depth.
8. **Being detected, or sending a radio message, raises the chance of an enemy air strike** for
   many hours afterwards. A contact report raises the chance of a *friendly* air strike.
9. **A patrol only counts as completed if you end it within 25 km of a friendly base and sank or
   shot down at least one thing.** At 100 % realism, ending a patrol away from a base ends the
   career.
10. **Ships exist as 3D objects only within 34 km of your boat.** Nothing beyond that can be seen,
    heard or shot.

## Realism settings and the renown multiplier

The realism page has 17 switches. What each one does in the code:

| Switch | Effect when ON |
|---|---|
| Limited batteries | the battery drains and must be recharged; OFF keeps it full |
| Limited compressed air | blowing tanks uses up air; OFF keeps it full |
| Limited O2 | the air goes bad while submerged; the whole crew dies when it runs out (see [Diving](#diving-depth-battery-air-and-oxygen)) |
| Limited fuel | the diesels burn fuel; OFF keeps the tanks full |
| Realistic vulnerability | *(uncertain: not traced in the reconstructed code)* |
| Realistic repair time | repairs run at normal speed; OFF doubles the repair speed |
| Realistic ship sinking time | *(uncertain: not traced in the reconstructed code)* |
| Manual targeting | no automatic TDC lock; you measure range, AoB and speed yourself |
| No map update | sensor contacts are not drawn on the maps; on the navigation map only radio-reported contacts remain |
| Realistic sensors | turns on most terms of your own detection model (range, waves, speed, noise, aspect, sensor height, line of sight) |
| Dud torpedoes | full dud and premature-detonation chances; OFF divides them by 4 |
| Realistic reload | torpedo loading and transfer times x6 |
| No event camera | no picture-in-picture camera for launches, hits and sinkings |
| No external view | the free external camera is not available |
| No stabilize view | the view is not stabilised against the boat's motion |
| No noise meter | the noise meter marks are hidden |
| No weapon officer assist | the weapons officer will not identify targets or send a solution to the TDC |

**Realism percentage.** The number shown is the sum of the weights of the switches that are on.
The weights are in `Data/Cfg/GameplaySettings.cfg` in the game folder (section
`[RealismPercentage]`), so a mod can change how much each switch is worth.

**Renown multiplier.** At the end of a patrol all renown is multiplied by

    r = 0.25 + 0.0075 x realism %        (exactly 0.25 at 0 %)

| Realism | 0 % | 25 % | 50 % | 75 % | 100 % |
|---|---|---|---|---|---|
| Renown multiplier | 0.25 | 0.44 | 0.625 | 0.81 | 1.0 |

So a captain at 100 % earns four times the renown of one at 0 % for the same sinkings.

Details: [utils.md](utils.md), [career.md](career.md).

## How the enemy detects you

Every enemy ship, aircraft and shore battery has up to four sensors: **lookouts**, **radar**,
**hydrophone** and **active sonar** (asdic). Each sensor has a minimum and maximum range, a
height band it looks into (a band below the surface for hydrophone and sonar), bearing and
elevation sectors, and a minimum target area. These come from each unit's sensor data; the
factors that shape the odds come from `Data/Cfg/Sim.cfg` (sections `[Visual]`, `[Radar]`,
`[Hydrophone]`, `[Sonar]`). A factor that is not set there switches its term off.

**How often they look.** Each enemy re-checks you every 0.7 to 1.3 s (random), ten times less
often when no enemy at all is within any of its sensors' ranges.

**The odds of one look.** For each sensor:

1. **Gates.** You must be inside the range, the sectors and the height band, and the part of you
   inside the band must be larger than the sensor's minimum area. If any gate fails, that sensor
   cannot see or hear you at all.
2. **Range.** The base chance falls with distance: 1 at the minimum range, down to the sensor's
   "sensitivity" at the maximum range, along the curve `P = 1 / ((1/S - 1) f^2 + 1)` with `f` the
   fraction of the range band.
3. **Multipliers**, each only if its Sim.cfg factor is set:

| Term | What it does in player terms |
|---|---|
| Height | how far your hull (or periscope) reaches into the sensor's height band. Less of you showing = lower odds |
| Fog | thick fog cuts the odds beyond the fog range |
| Light | the light falling on your boat (sun, ambient light, and any point or spot light such as a searchlight or star shell that reaches you). Night = low odds |
| Waves | rough seas lower the odds: `1 / ((sea state x factor)^2 + 1)` |
| Your area | a bigger visible area is easier to see (capped at 5x) |
| Your speed | moving makes you up to **twice** as easy to detect: `2 - 1 / ((your speed / x)^2 + 1)` |
| Their speed | a fast-moving observer detects worse: `1 / ((their speed / x)^2 + 1)` |
| Noise | your noise (see below), clamped to 0..1 |

4. The rate of detection is then `1 / Detection time` (Sim.cfg) times the odds. Detection is a
   random process: the longer you stay in view at given odds, the surer it becomes.

**Once they have you.** A sensor that already tracks you detects **200 times faster**; if another
of the unit's sensors tracks you, also 200 times faster. Near the last known position (within
150 m) detection is up to 10 times faster, fading with time. So breaking contact is hard, and
the place you were last seen is the worst place to be.

**Losing you.** A contact missed for more than 3 s becomes "lost". The enemy keeps it for
`Lost contact time` (Sim.cfg; built-in default **15 minutes**) and moves it forward with its
last course while its estimated speed decays by 0.15 m/s every second (so after a few seconds
the estimate stands almost still). After that time the contact is forgotten.

**Sharing.** A unit that finds you passes the contact to an idle ship of its own formation, or
to the leader of another formation within 20 km.

**Blocking the view.** An enemy lookout cannot see you when another ship is between you that is
wide and tall enough to hide you.

### Your noise and silent running

What enemy hydrophones hear is your **propeller load**: for each propeller
`(shaft speed / max shaft speed)^3 x engine power`, divided by a fixed reference of 2,238,000 W
per propeller. Because the shaft speed for a given boat speed is set by the hull drag, this works
out to roughly `(v + 1) x v^2` (v in m/s), i.e. close to the **cube of your speed**:

| Your speed (steady) | 1 kt | 2 kt | 3 kt | 4 kt | 5 kt | 7 kt |
|---|---|---|---|---|---|---|
| Propeller noise relative to 7 kt | 0.7 % | 3.6 % | 10 % | 22 % | 40 % | 100 % |

*(approximation: steady speed, one engine type; the real ratio also depends on the boat's
electric motor data)*

On top of that, your U-boat always adds a **fixed extra noise** of 1.3 x the hydrophone
sensitivity of Sim.cfg, **unless you are rigged for silent running**. "Rig for silent running":

* sets the telegraph to ahead slow (or back slow when going astern), once;
* removes the fixed extra noise until you secure from silent running.

Nothing in the code holds you at slow speed afterwards: if you order more speed, the propeller
noise comes back even while rigged.

### What depth, periscopes and masts do

* **There is no direct "depth" term.** Depth matters through the height bands of the enemy
  sensors: if your hull is outside a sensor's band, that sensor cannot detect you, and the height
  term changes with how much of you is inside it *(uncertain: which edge of an underwater band
  counts)*.
* Your visible area includes your **raised masts** up to their current height: periscopes, radar
  and radio antennas, snorkel. A periscope only partly raised shows less, and may fall below an
  enemy sensor's minimum area altogether.
* There is **no separate wake term**. A periscope "feather" or a surface wake is covered by the
  your-speed term above.

### Radar

Enemy radar is a sensor like the others, with its own Sim.cfg section; which terms apply to it
(light, fog, waves...) depends on which factors that section sets. A surfaced boat shows its hull
and tower; a boat at periscope depth only its masts. Your own radar warning receiver hears an
enemy radar only while that radar is switched on (next section).

### Tips that follow from the mechanics

* Submerged and close to escorts, keep your speed at 2 kt or less: your propeller noise is a few
  percent of what it is at 7 kt, and you are also harder to see or hear through the your-speed
  term.
* Rig for silent running whenever escorts are near; it removes a noise floor you cannot remove
  any other way.
* Escorts at high speed hear worse (their-speed term). The moment they slow down to listen is
  the dangerous one.
* After you have been detected, change course and depth: the enemy's memory moves along your
  last course and slows to a stop, and the area around your last known position gets a 10x
  detection bonus.
* Raise the periscope only as far and as long as needed.
* Night, fog and heavy seas all work for you, if their factors are set in Sim.cfg.

Details: [simulation.md](simulation.md) (section "Sensors in SH3Sim"), [ai.md](ai.md).

## Your own sensors and the watch

Your boat's sensors (lookouts, periscopes, radar, radar warning receiver, hydrophone, sonar,
radio direction finding) are separate objects in your boat's data, each with a type, ranges,
height windows, bearing and elevation sectors and a sweep. The factors that shape the odds are in
`Data/Cfg/Sensors.cfg` (section `[SensorParameters]`).

**When a sensor works at all.**

* Visual, radar, radar warning and radio DF must be **above** the waves; sonar and hydrophone
  **below** them. A sensor whose height is outside its own height window is off.
* A sensor with **60 % damage or more is useless**. Damage is the larger of the sensor object's
  own damage and the boat equipment damage the career keeps for radar, radar warning, sonar and
  hydrophone.
* The radar warning receiver only detects units whose radar is switched on.
* Radio DF never detects anything by itself in this code.

**Crew efficiency.** Each sensor whose Sensors.cfg entry says "uses crew efficiency" is multiplied
by its station's crew efficiency: the radio operator for radar, radar warning and DF, the sonar
operator for sonar and hydrophone, the best watch crew member for the lookouts. **A manned station
never goes below 0.5**, so a poor crew halves your detection rate at worst, while an empty station
detects nothing. **This works only with `[Stability] IniParserFix=1`** in communitypatches.ini (the
default): the stock, GWX and OneAlex files pad that key with tabs, and the original game (or
IniParserFix=0) misreads it as "false", so there the crew's efficiency does not change those sensors.

**The odds.** Each frame a sensor starts from `1 / sweep period` per second (active sensors from
their sweep speed, arc and power) and multiplies terms for fog, light, waves, range, the target's
apparent size, your speed, the target's speed and noise, the sensor height against the waves, and
crew efficiency. Most of these terms, the active sensors' sweep arc and the line-of-sight checks
apply **only with the "realistic sensors" switch on**. Without it, detection depends mainly on
range, fog, light and crew.

**Line of sight** (realistic sensors only): other ships can hide a target behind them, and a ray
to 30 % of the target's height is tested against the terrain, so islands and headlands block
your view.

**Tips.**

* Low eye height against high waves hurts: the sensor-height term is `min(1, height x factor /
  wave height)`.
* Keep the hydrophone and radio rooms manned with your best men; their efficiency multiplies
  everything those sensors do.
* A damaged radar or hydrophone at 60 % is dead: repair it before relying on it.

Details: [sensors.md](sensors.md), [crew-barracks.md](crew-barracks.md).

## Contacts and the map

Everything your sensors detect, and everything the radio reports, becomes a **contact**.

| Source | How long the contact lives (built-in default, `Data/Cfg/Contacts.cfg`) |
|---|---|
| Visual or radar report | 60 s after the last report |
| Hydrophone, sonar, radar warning, radio DF | 600 s (10 minutes) |
| Radio report of a warship | 48 h |
| Radio report of anything else | 9 h |

* Only a **visual** report (or a radio report) tells the class and side. A sound or radar contact
  is shown only as "warship" (warships and submarines) or "merchant" (everything else).
* Reports from the imprecise sensors only (hydrophone, sonar, radar warning, radio DF) carry a
  random error of up to +-10 % (+-5 % for active sonar).
* Radio contact reports are shown out to 1000 km for warships and 100 km for other units
  (built-in defaults).
* A new visual contact within 100 km, or a new sensor or radio contact, drops the time
  compression.
* With **"no map update"**, sensor contacts are not drawn at all on the maps; radio reports still
  appear on the navigation map.

Details: [contacts-targeting.md](contacts-targeting.md), [mission-logic.md](mission-logic.md).

## Torpedoes

There are 11 torpedo types: T I, T I FAT, T I LUT, T II, T III, T III FAT, T III LUT, T IV, T V,
T XI and T VII. **Speeds and ranges** of each type are in its own data (a list of speed/range
pairs); the date each type enters service and its price are in `data/cfg/basic.cfg`
(`[TORPEDO_TYPE..]`).

**The run.**

* Running depth: 1 to 25 m. The torpedo pitches towards its set depth at up to its dive angle.
* After 10 m of run it turns onto the gyro course with a **95 m turning radius**.
* **Gyro limit: +-95 degrees before May 1941, +-135 degrees from May 1941.**
* At the end of the range of its speed setting the torpedo stops, becomes a dud and sinks.
* Detonation damages everything within the hit manager's 15 m explosion radius, and lifts and
  drops the target hull.

**Arming distance.** Before it has run this far, a hit is always a dud:

| Pistol model | Torpedoes | Arming distance |
|---|---|---|
| 1 | T I (incl. FAT, LUT) before July 1943, T II | 250 m |
| 2 | T III (incl. FAT, LUT) | 150 m |
| 3 | T I family from July 1943 (improved pistol) | 150 m |
| 4 | T IV | 400 m |
| 5 | T V | 300 m |
| 6 | T XI, T VII | 150 m |

**Duds on contact.** The chance of a dud depends on the impact angle measured from square to the
hull (0 degrees = perpendicular):

| Impact angle from square | Model 1 | Models 2, 3 | Models 4, 5, 6 |
|---|---|---|---|
| 0 - 40 deg | 1 % | 1 % | 1 % |
| 40 - 69 deg | 33 % | 5 % | 1 % |
| 69 - 85 deg | 100 % | 100 % | 1 % |
| 85 - 90 deg | 100 % | 100 % | 50 % |
| 90 deg and more (glancing from behind) | 100 % | 100 % | 100 % |

With the **dud torpedoes switch off**, every chance in the table except the last row is divided
by 4 (so 100 % becomes 25 %, 33 % becomes about 8 %). A hard dud stops the torpedo's engine; a
soft one bounces off along the hull.

**Magnetic pistol.** In the reconstructed simulation every torpedo also carries a proximity
trigger: it fires once the torpedo has passed its closest point to a hull, within a few metres
*(uncertain: the exact geometry)*. The TDC's pistol setting writes a flag into the torpedo's
settings, but how that flag reaches the torpedo's trigger is not traced *(uncertain)*.

**Premature detonations** happen at random with a rate per second of `sea state x k`, with
`k` = 0.5 for model 1, 0.15 for models 2 and 3, 0.05 for models 4 to 6 (a quarter of that with
the dud switch off). In a calm sea they practically never happen; in a heavy sea early T I
torpedoes are the worst *(uncertain: the scale of the sea-state value)*.

**Pattern runners.**

* **LUT**: runs straight (built-in default 2500 m), then turns onto its base course and
  zig-zags in legs (built-in default 800 m) at +-90 degrees to it, with a 105 m turn radius.
* **FAT**: legs always at 90 degrees to the base course, left or right ladder, leg length snapped
  to the nearest allowed value (built-in defaults 800 m and 1600 m).
* **Acoustic** (by its runner class in the torpedo data; presumably the T V and T XI): the minimum straight run is 400 m; the homing logic itself is not
  located in the reconstructed code *(open point)*.

**How ships react.** Ships spot the **wake of the T I family only** (T I, T I FAT, T I LUT; by
their type, presumably the steam torpedoes' bubble trail). A wake is spotted only when the
torpedo is within the visibility range, clamped to **10 - 600 m**; the mean time to spot it is
about `30 x distance / visibility / light x (waves + 1)` seconds, 2.5 times faster when the ship
already has contacts. A ship that spots a torpedo turns hard at full speed and, if it had no
contact, puts one 1.5 - 2.5 km out along the torpedo's track. A ship hit by an unseen attacker
also puts a contact 1.5 - 2.5 km out in the attacker's direction; at night its guns may open
fire on it at once.

**Reloading.** Each tube is loaded from its room's internal reloads, and external (deck)
torpedoes can be moved inside when there is room. The times are in the boat's data (minutes),
**x6 with realistic reload**, and run at the room's crew efficiency: a poor torpedo crew loads
slower, an empty or badly damaged room (above 60 % damage; 50 % for transfers) does not load at
all. There are at least 3 s between two launches from the same room.

**Tips.**

* Shoot so the torpedo hits close to square; with early pistols anything beyond 40 degrees from
  square is a gamble.
* Fire from beyond the arming distance, and remember the T IV needs 400 m.
* In daylight and calm water use electric torpedoes against alert targets; the T I wake can be
  spotted inside 600 m.
* Expect more prematures in heavy seas, especially before mid-1943.

Details: [weapons.md](weapons.md).

## The TDC and targeting

The TDC holds two sets of values: the **observation** (bearing, range, angle on the bow, speed,
from the periscope, UZO or binoculars) and the **solution inputs**. It computes the gyro angle and
run time for the selected torpedo speed, corrected for the 95 m turn and the launch delay.

**Without manual targeting** the observation is copied into the solution, and the TDC locks
automatically on a target inside the envelope: **range 300 - 1000 m, gyro angle within +-15
degrees, angle on the bow 45 - 100 degrees**.

**With manual targeting** only the bearing is copied; the angle on the bow then follows bearing
changes as if the target held its course. You measure the rest:

* **Stadimeter**: range = mast height / tan(angle), at most 9000 m. The mast height comes from
  the recognition manual's class.
* **Speed**: with range and AoB set, run the stopwatch for at least 5 s while the bearing
  changes; the game works out the distance the target moved and corrects for your own motion.
* The recognition manual can identify the locked contact as the class shown and lets you pick a
  part of the ship to aim at.

**Weapons officer.** Unless "no weapon officer assist" is on, he can identify the target and send
a solution to the TDC. He also finds targets for you: the nearest visual merchant or warship
within 8 km, or the best torpedo target within the recommended torpedo range (built-in default
2000 m, `Data/Cfg/CrewAI.cfg`), i.e. the one needing the smallest gyro angle from the next tube.

**Attack turns.** The "attack" orders turn the boat 90 or 180 degrees to either side for a stern
or bow shot: only if hull, flooding and engine damage are each at most 20 %; the boat first dives
to 25 m if it is shallower, waits for 80 % of maximum speed and its depth, and gives up after
450 s.

Details: [contacts-targeting.md](contacts-targeting.md), [stations.md](stations.md),
[menu.md](menu.md), [crew-ai.md](crew-ai.md).

## Deck gun and flak

* Shells fly with gravity and a simple air drag, tuned so that each gun reaches its listed range
  at its listed elevation. A shell that enters the water explodes 5 m down at most; you cannot
  hit deep below the waterline.
* A gun mount does not move or fire while it is more than 2 m under water, or when it is damaged.
* Ammunition (AP, HE, star shells for the deck gun; AP and AA rounds for the flak, AP only on
  some mounts) comes from the gun's
  allowance in `basic.cfg` and is loaded at patrol start.
* **Crew orders** (built-in defaults of `CrewAI.cfg`): deck gun engagement range 1000 / 3000 /
  5000 m, flak 300 / 700 / 1000 m; you can assign a deck gun target out to 8000 m and a flak
  target out to 2500 m. Aircraft always go to the flak, everything else to the deck gun.
* The crew's aim errors grow with range.
* Hitting a ship's **ammunition or fuel cargo** zone can set off a cargo explosion that damages
  the whole ship and its neighbours; ammunition cargo hits twice as hard as fuel.

**Enemy guns** (built-in defaults of `Sim.cfg`): cannons fire out to 4000 m, AA guns to 500 m.
Their aim error and delays shrink with the crew rating, which runs from 0.2 (poor) to 1.0
(elite). At night (light level below 0.21) enemy ships use **searchlights** on contacts within
2 km and fire **star shells** that burst 250 - 350 m up over the contact.

Details: [weapons.md](weapons.md), [crew-ai.md](crew-ai.md), [ai.md](ai.md),
[sh3collisions.md](sh3collisions.md).

## Escorts and depth charges

**How a hunt starts.** When the leader of a formation (for example a convoy) gets a submarine
contact, it assigns free escorts to an anti-submarine group with a random role:

* **hunt**: up to the 3 nearest escorts go after a confirmed contact;
* **hunt with a waiting leader**;
* **search**: the contact is not confirmed, the group searches for it;
* **night search** ahead of the convoy.

A group ends when its **1-hour timer** runs out, when its members drift away, or, for some roles,
when the contact is confirmed or night falls. Group members share their contact information;
at night they may fire star shells towards it. A unit that strays more than 25 km from its
formation leader leaves the formation.

**The attack run.**

* The escort aims ahead of your position by its estimate of your movement while its charges
  sink (`skill x speed x depth / 3`), zig-zags between 0.5 and 3 km out, and only one ship at a
  time takes the attack slot 50 - 500 m ahead of you.
* Approach speed: flank, **except when it only hears you**: then your speed + 5 kt, at least
  12 kt.
* Depth-charge racks are used only above **6 kt** of own speed and in water deeper than **15 m**.
  K-guns throw when you are abeam; the hedgehog fires at its range (built-in defaults: 24 bombs,
  172 m range, 61 m pattern, 180 s reload).
* **Charge depth**: your depth +-25 m, capped at **100 m before 1942** and **500 m from 1942**.
* Each charge sinks at its fall speed and explodes at its set depth with a random error, pushing
  and damaging what is inside its range (built-in defaults: 3 m/s, +-5 m, 30 m). The hull then
  shakes with two delayed opposite impulses.
* An escort with 80 % damage, or listing beyond 60 degrees, stops acting.

**The sonar decoy (Bold).** It floats for 15 minutes (built-in default) and shows active sonar a
large false surface (built-in default 300 square metres) and makes noise of its own. The AI
treats it as a submarine contact.

**Tips.**

* Before 1942, depth is armour: with the built-in charge values a charge capped at 100 m cannot
  reach a boat much below 135 m. Check your crush depth first (see [Diving](#diving-depth-battery-air-and-oxygen)).
* An escort that only hears you comes in slower, which also helps its hydrophone. Silent running
  and a crawl make it work hardest.
* Turn hard and change depth when the escort runs in over you: its aim point is your movement
  extrapolated over the charges' sinking time.
* Drop a decoy and move away from it: the decoy holds the escort's sonar while it lives.
* Outlast the hunt: after the group's hour, or the 15-minute contact memory with no new
  detection, the escorts give up.

Details: [ai.md](ai.md), [weapons.md](weapons.md).

## Aircraft and air cover

Air attacks are created by the mission logic, not flown in from a fixed patrol schedule.

**Air sessions.** Every 10 logic steps (built-in default; one logic step is 91 s of game time,
so one session about every **15 minutes**) the game checks every enemy air base and carrier
within the maximum aircraft range (built-in default **1500 km**) of your boat. **No sessions run
in bad weather** (a mission weather value above 1; *uncertain* which value exactly).

**The odds.** There are two odds values, against your side and for it. Built-in defaults of
`Data/Cfg/AirStrike.cfg`:

| Event | Effect |
|---|---|
| Normal | odds stay at the floor of 3 |
| Any enemy lookout, radar, hydrophone or sonar detects you (checked every logic step) | enemy odds at least 3 + 45 = 48 |
| You send a radio message | enemy odds at least 3 + 15 = 18 |
| You send a contact report | **friendly** odds at least 3 + 45 = 48 |
| Each air session | both odds fall by 1, not below 3 |

So after a detection the enemy odds take about 45 sessions, roughly **11 hours** of game time, to
fall back to normal.

For each base and target within the base's air group range, the strike chance grows with the
number of planes, the base's crew rating (built-in modifiers 0.2 poor to 1.0 elite), the
inverse square of the aircraft range, and how close the base is. At night (light below 0.21) it
is halved (built-in night modifier 0.5).

**The strike.** Half the target group's size, clamped to 4 - 12 planes and scaled by closeness
and crew, then a random count of that. The planes appear **41 km** from the target on the line
towards their base, fly in at 80 % of their speed at 100 m altitude, attack, and leave at
1500 m.

**The attack.** A bomber starts its attack 25 s of flight out, either as a level bomber (keeps
its altitude, drops the whole stick) or as a dive bomber (one bomb at a time). Bombs behave like
depth charges. An aircraft goes down when it drops below 2 m, when a wing part is more than half
destroyed, or when its hull records are half destroyed.

**Tips.**

* Do not linger near enemy air bases after being spotted; the raised odds last for hours.
* Radio messages cost you: each one raises the enemy air odds.
* Contact reports can bring friendly aircraft against the enemy.
* Bad weather grounds both sides' strikes.

Details: [mission-logic.md](mission-logic.md), [ai.md](ai.md).

## Diving, depth, battery, air and oxygen

**Engines and the air intake.**

* The diesels need air. The intake is open while your keel is shallower than the submerged
  draught + 1.5 m, or at the snorkel head's height with the snorkel fully raised. It opens and
  closes over 8 s.
* **5 s after the intake closes the boat switches to the electric motors**; it switches back when
  the intake is fully open again.
* Each diesel shaft can drive, drive and charge, or charge only. Going astern gives 60 % of the
  thrust (90 % for surface ships).
* Engine damage above 20 % starts to reduce the power you get; propeller damage reduces it
  directly.

**Fuel and battery** are stored as energy, so the boat's listed ranges (miles at a given speed,
surfaced and submerged, in its data) come out of the physics: at higher speed the drag grows
with the square of speed and the range drops sharply. A damaged fuel tank leaks; battery damage
reduces the usable capacity. The diesels refill the compressed air while the intake is open.

**Depth keeping.** Ordered depths are held by the dive tank and the planes (+-30 degrees,
3 degrees/s). The outside pressure is `1 + depth x 0.0968` atm. Venting floods a tank faster the
deeper you are (nothing at the surface); the pumps get weaker with depth and fail below crush
depth; blowing a tank works only while the air bottles' pressure is above the outside pressure.

**Crush depth.** Each boat has a crush depth in its data. The code:

* shrinks it with the hull integrity: effective crush depth = `10 m + (crush depth - 10 m) x
  remaining hull fraction`;
* starts pressure damage at **70 %** of that effective depth for the hull and **80 %** of each
  compartment's own limit, growing linearly to the boat's crash-damage rate at the limit (and
  beyond).

Example: a boat with a 200 m crush depth at 50 % hull integrity has an effective crush depth of
about 105 m and starts taking pressure damage at about 74 m.

The crew reports when you pass 150 m and 170 m.

**Oxygen** (only with "limited O2"): every crew tick (600 s of game time) submerged adds a
fixed amount to a counter; when it reaches 1 the whole crew is lost. That is **30 h for the
type II, 36 h for the type VII, 40 h for the type IX and 46 h for the type XXI** of continuous
submerged time *(numbers from the crew page's reading of the code; reset by surfacing as
presumed)*.

**Tips.**

* After damage, stay well shallower than your nominal crush depth: it has shrunk.
* On the snorkel, keep the head above the waves; a closed intake drops you to the batteries
  after 5 s.
* Battery range falls steeply with speed: creep, do not sprint, submerged.

Details: [simulation.md](simulation.md), [sh3collisions.md](sh3collisions.md),
[crew-barracks.md](crew-barracks.md).

## Damage, flooding and repairs

**How hits do damage.** Every ship, including yours, is divided into damage zones (spheres and
boxes) whose types are defined in `Data\Zones.cfg` (damage multiplier, armour, hit points,
flooding time, cargo). A shot:

* rolls its explosive force between the ammunition's minimum and maximum and its armour
  penetration +-20 % (built-in default spread);
* has to penetrate the zone's armour to do full damage;
* does full damage up to its inner radius and falls to 1/16 at its outer radius;
* subtracts from the hull's hit points; at 0 the ship sinks, and is removed 30 s later.

A heavy hit (damage at least 10) at or below the waterline within 10 % of the hull length of a
ship's break line can **break it in two**. A destroyed zone with ammunition or fuel cargo
**explodes** and damages nearby ships. Collisions and groundings turn the lost energy of motion
into damage; grounding always penetrates.

**Flooding.** A leaking zone floods at `leak / flooding time` per second while it is under water;
a destroyed zone leaks fully. Flooding adds weight, so a flooded boat gets heavy.

**Your compartments and repairs.** Each compartment has a damage and a flooding value.

* The repair rate of a compartment is `crew strength x 0.2`, where the strength is the
  compartment crew's efficiency (0 to 1) plus the damage control team's (0 to 1) when they work
  there. Each second the damage falls by `rate / 60`.
* So a fully damaged compartment (damage 1) with an efficient crew takes about **5 minutes**;
  with the damage control team working there too, about **2.5 minutes**. **Realistic repair time
  off doubles the speed.**
* A compartment needs at least 2 able crew (4 in the diesel room, *inferred*) to repair. Repairs also lower
  the damage of the compartment's equipment items.
* A destroyed or flooded compartment kills its whole crew, its officers and the damage control
  team working there, and rates 0 efficiency.

**Crew injuries.** Any rise of a compartment's damage causes hits on the crew there, more in open
stations (deck gun, flak) than in enclosed rooms (factors in `basic.cfg [DAMAGE]`). A hit takes
one health point; at 0 a man is wounded, at -1 he is lost. Wounded men need a **medic** (a petty
officer or officer with the medic qualification) in the quarters to heal: 1 health per crew tick
(600 s of game time). Fit men regain 2 health per tick.

**Time in port** after a patrol: one day per percent of hull integrity lost, plus repair days for
each damaged equipment item (from `basic.cfg`).

Details: [sh3collisions.md](sh3collisions.md), [crew-barracks.md](crew-barracks.md),
[career.md](career.md).

## Your crew

The boat carries up to 121 crew: 13 officer posts and 108 crew slots, in grades 0 - 2 seamen,
3 - 5 petty officers, 6 - 8 officers. Each man has morale, fatigue, health, experience, up to
three qualifications and medals. The per-grade parameters (morale and fatigue ranges and steps,
their weights, qualification bonus, health, experience steps) are in `basic.cfg`
(`[CREW_0]` .. `[CREW_8]`).

**Effectiveness of one man.**

    e = (1 - (1 - CoefFatigue) x fatigue) x ((1 - CoefMorale) x morale + CoefMorale)

A petty officer whose qualification suits the station counts `e x QualEffect`; an officer with a
suitable qualification multiplies the whole station's sum by his `QualEffect`. Wounded or lost men
count 0.

**Station efficiency.** The station's sum is rated against thresholds for its crew size
(`basic.cfg [COMPARTMENT]`) into four levels: **0, 0.33, 0.66 or 1**. It feeds:

* the sensors of that station (but never below 0.5 while manned);
* the torpedo reload speed of the torpedo rooms;
* the repair rate of the compartment.

**Fatigue and morale** are updated every crew tick (a new game day or 600 s of game time):

* men in the **quarters** lose fatigue and regain morale; men at a working station gain
  fatigue, more in bad weather *(uncertain: a weather value above 6, presumably wind or sea
  state)*;
* everybody's morale changes with each man wounded or lost, each ship sunk and each torpedo hit
  (per-grade amounts in `basic.cfg`);
* a man is marked as needing rest when his morale is very low or his fatigue reaches 90 % of
  its maximum.

**Watches.** On surfacing the bridge is manned with four lookouts and the engine crew moves to
the diesel room; on diving the bridge, deck gun and flak crews come below and the engine crew
moves to the electric motor room.

**Qualifications.** One course per patrol; a seaman cannot take one, a petty officer gets one
qualification, an officer up to three.

**End of patrol.** Every man aboard gains experience:

    1 (only if the patrol was completed) + ships sunk + aircraft / 3 + tonnage / 10,000

(whole numbers). Survivors return to minimum fatigue, maximum morale and full health.

**Promotions** per patrol: 0 to 4, by the patrol's renown against `[PROMOTIONS] RenownStep0..3`,
and only for men with enough experience for the next grade and at least one patrol; the boat's
limits of officers and petty officers must allow the change.

**Crew medals** per patrol are budgeted by tonnage (and the U-boat badge by renown) against the
steps in `[MEDALS_CREW]`, and limited to men eligible for each (a higher cross needs the lower
ones; the wounded badge needs a wound). Their effects: more experience, more health, cancelled
fatigue, a higher morale floor or a lower fatigue cap.

**Tips.**

* Rotate tired men into the quarters; fatigue only falls there.
* Always carry a medic in the quarters; without one the wounded do not heal.
* Put qualified petty officers and officers where their qualification matches: the bonus
  multiplies the whole station.

Details: [crew-barracks.md](crew-barracks.md), [career.md](career.md),
[career-campaign.md](career-campaign.md).

## Time compression

The time compression you choose is clamped every frame by the most restrictive active cause.
There are 15 causes, each with its own limit in `main.cfg`, section `[TIME COMPRESSION]` (in
your `My Documents\SH3\data\cfg` folder):

TimeStop, RealTime, SoundEffects, Particles, 3DRender, LandProximity, CriticalDamage,
CrewEfficiency, HunterState, PrayState, RadioReport, EnemyDetected, AirEnemyDetected,
CharacterAnim, Maximum.

What drops it in practice:

* a new contact (visual within 100 km, sensor or radio);
* a radio message;
* terrain ahead: every 0.78 s the game checks 200 m ahead along your course for terrain higher
  than your depth minus 5 m;
* critical damage, a compartment below efficiency 0.33, the crew's report state;
* being in a 3D view, particles and sound effects (by their own limits).

The keys double or halve the compression (halving from 1 gives a time stop). The crew tick does
not run above a time-compression limit, and above the watch limit the wounded are moved to the
quarters automatically.

Details: [utils.md](utils.md), [contacts-targeting.md](contacts-targeting.md),
[career.md](career.md).

## The world around you: spawning, convoys, radio

**What exists.** All ships move along their routes on the strategic map all the time, but a unit
becomes a real 3D object (one you can see, hear and hit) only when it is **within 34 km** of your
boat, and it is released again beyond **36 km**. Random groups are rolled into real groups within
45 km.

**The logic step.** Every **91 s of game time** the mission logic advances all units, checks the
mission's triggers and objectives (in a career: the patrol orders), plays scripted radio messages,
spawns and removes units and runs the air strikes.

**Convoys.** A convoy is a grid of merchants with escorts on a circle around it. Escorts follow
their formation stations and waypoints, avoid collisions and shallow water.

**Radio reports.** Units report themselves through the radio at intervals set in the mission, with
a chance per report, if radio reports are on and the unit is within the display range (above).
Campaign radio messages are played at their scheduled time with their chance; one more than 5
minutes late is skipped.

**Neutral ships.** A neutral ship you shoot at marks you hostile for 24 h *(the renown effect of
sinking neutrals depends on the side factors in `basic.cfg [RENOWN]`)*.

Details: [mission-logic.md](mission-logic.md), [missionengine.md](missionengine.md),
[simdata.md](simdata.md).

## Weather and time of day

* **Weather types**: clouds clear, overcast or rain clouds; fog none, light, medium or heavy;
  rain only under rain clouds. Fog is at most light under clear or overcast skies, and heavy
  while it rains.
* **Changes**: every weather period the wind, clouds, rain and fog change by random steps. In
  single player and in multiplayer the period and the variation come from the season, not from the
  mission file (see below); the mission file sets only the weather at the start. Rain clouds raise the wind target by
  7.5 m/s. Lightning appears in storms.
* **Sea state** follows the wind: the wave height, shape and foam are blended from four entries
  keyed by wind speed.
* **Seasonal weather** (single player and multiplayer, generated by the host in multiplayer) comes
  from the season and the ships' mean latitude, with full variation: longer weather periods in winter (about 96 h) than in summer (about 9.6 h), wind
  0.45 - 15 m/s (at least 7.5 m/s beyond 60 degrees latitude).
* **Sun and moon** positions are computed astronomically for your position and date; the moon has
  16 phase pictures.
* **Night** for the AI is a scene light level below 0.21: searchlights, star shells, and the air
  strike night modifier all use it.

What weather does to the mechanics: fog and light enter both sides' detection, waves lower both
sides' detection odds, raise torpedo premature detonations and raise crew fatigue, and bad
weather stops air strikes.

Details: [envsim.md](envsim.md).

## The career

**Starting.** You choose a start year and a flotilla. The flotilla (from `data/cfg/Flotilla.cfg`)
gives your base, your boat type for that year and your starting renown; a passed naval academy
exam adds a one-time academy bonus. The career date starts on the 1st of the flotilla's start
month.

**In port.**

* Between patrols you stay at least `NbDaysInBase` days in port (`basic.cfg [TIME]`), plus the
  repair days of the last patrol.
* Every purchase (a new boat, a conning tower, a gun, equipment, coatings) **costs renown and
  advances the calendar** by its refit days.
* Torpedoes: the base has a random stock per type for the year (from the flotilla table); each
  torpedo loaded costs renown. Rearranging torpedoes is free.
* Items become available by date and boat type, as listed in `basic.cfg`. Once you have a larger
  boat you cannot go back to a type II.
* **Emblems** are a renown reward: none below `FirstRankRenown`, only the flotilla emblem below
  `SecondRankRenown`, all of them above.
* **Flotilla transfer**: granted after `NbPatrolsInFlotilla` patrols or `NbMonthsInFlotilla`
  months (31 days each) in the current flotilla; it costs `TransferFlotilla` days. Not before the
  first patrol, and not when it would run past 9 May 1945.

**The patrol.** Your orders name one of five random patrol areas of your flotilla for the date.
The patrol orders are met by **reaching the ordered grid square** and then **staying in it for
24 h** of game time (counted in 91 s steps). The start hour and minute are random.

**Renown at the end of a patrol.**

    renown = sum over everything destroyed of (side factor x unit's renown value x r)
           + r x (grid reached bonus) + r x (grid patrolled bonus)
           + r x (patrol completed bonus)

* `r` is the realism multiplier `0.25 + 0.0075 x realism %`.
* The side factors (neutral, allied, axis) and the three bonuses are in `basic.cfg [RENOWN]`; the
  renown value of each class is in its unit data. A negative side factor subtracts renown.
* The **patrol completed** bonus is paid only if you end the patrol within 25 km of a friendly
  base **and** sank at least one ship or shot down at least one aircraft.

**Docking.** At the end of a patrol the game looks for a friendly base within **25 km** that
exists at the date:

* your flotilla's base: you stay there;
* another friendly base: it becomes the starting point of your next patrol;
* no base in range: **below 100 % realism you are brought home anyway** (without the completed
  patrol bonus); **at 100 % realism the career ends**.

**End of the career.** The career also ends when the boat is lost, when a patrol's renown is
below `[RENOWN] EndCampaign`, or when the war is over (no patrol starts from 8 May 1945; the
date is compared field by field, so a few later dates such as 3 June 1945 still pass).

**Rank and medals.**

* Your rank follows renown thresholds (`basic.cfg [PLAYER_RENOWN] RankLevel..`) *(uncertain:
  only two of these steps are set in the code read so far; the others by the career pages)*.
* Seven medals come from your career score, the sum over all patrols of the realism-scaled
  positive renown of your sinkings and bonuses, reaching `MedalScore0..6`.
* One medal needs at least 3 completed patrols and one patrol of at least 10,000 t.
* Two medals need completed patrols at 100 % hull integrity and patrols without dead crew: 2 of
  each for the first, 4 of each for the second.
* Which in-game medal each of these is, is not named in the code.

**Tips.**

* Reach the patrol grid and spend the 24 h in it; both bonuses are cheap renown.
* End every patrol near a friendly base, and sink at least one thing, or you lose the completed
  patrol bonus (and at 100 % realism, possibly the career).
* Hull damage costs days in port: one day per percent lost.
* Avoid sinking ships whose side factor is negative in your `basic.cfg`.

Details: [career-campaign.md](career-campaign.md), [career.md](career.md),
[uboat-upgrades-equipment.md](uboat-upgrades-equipment.md).

## Quick (random) missions

The quick mission builds a real mission from the campaign files:

* it steps the campaign forward one day at a time (at most 186 days) from the 1st of the chosen
  month until it finds an enemy group that fits: a **convoy** (a merchant-led group of more than
  two merchants) or a **warship group**, inside or outside enemy air cover as chosen, at least
  100 km from its last waypoint and in water deeper than 20 m over a 10 x 10 km square;
* it trims or clones escorts and traffic to your choice (escorts 4 - 8, 9 - 15, 15 - 25 or
  4 - 25; traffic 0, 1 - 2, 3 - 5, 6 - 17 or 0 - 15) and gives the escorts the **top crew
  rating**;
* it places your boat at 16 m depth, **2 - 3, 3 - 5 or 5 - 6 km** ahead of the group (plus the
  group's radius), within 45 degrees of its course, facing it;
* the start hour comes from the time of day: morning 05 - 08 h, day 09 - 17 h, evening
  18 - 21 h, night 22 - 08 h, in local solar time at the target's longitude.

Details: [random-missions.md](random-missions.md).

## Multiplayer basics

* **Up to 8 players**, over a LAN (discovery by broadcast on UDP ports 18799 / 18798, game port
  18800) or through the Ubi.com lobby service.
* The host sets the session name, the maximum players, the **realism preset every player uses**,
  the chat range, and whether players choose their own boat and side.
* Missions come from the multiplayer mission folder, or are **generated** like a quick mission
  (dates September 1939 to October 1944).
* The host's machine runs the mission logic (spawning, the 91 s step, air strikes, weather) and
  sends it to everyone with its random seed, so all machines compute the same world.
* **Results**: every sinking is listed per player; renown per sinking is the class's renown value
  times the side factor, without the realism multiplier.

Details: [multiplayer.md](multiplayer.md), [multiplayer-pages.md](multiplayer-pages.md).

## What is not in the game

Things players often assume, which the reconstructed code does not contain:

* **No thermal layers.** Nothing in the code models a temperature layer; depth only matters
  through the enemy sensors' height bands.
* **No separate wake or periscope-feather detection.** Your speed and your visible area (including
  raised masts) are what count.
* **No moon-phase light term was found.** The scene light comes from the sun's altitude and the
  weather; the moon phase chooses the moon's picture *(uncertain: whether the moon adds light)*.
* **Silent running does not lock your speed.** It sets ahead slow once and removes a noise
  floor; more speed is still heard.

Open points of this guide (see the detailed pages): the realistic vulnerability and realistic
sinking time switches are not traced; the acoustic torpedoes' homing is not located; how the
TDC's pistol setting reaches the torpedo is not traced; the scale of the sea-state value used by
the premature detonations and by the AI wave term is not established.
