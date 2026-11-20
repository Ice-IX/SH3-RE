# Crew management and the barracks (sh3.exe)

The crew screen of Silent Hunter III - the barracks in port (recruit pool, hiring, courses,
medals, promotions) and the crew management screen during a patrol (stations, watches,
casualties, damage control) - is one menu page, **"Page barracks"** (`CPageBarracks`, menu id
0x67000000), in **sh3.exe**. The page is more than a view: it also runs the per-tick crew
simulation (fatigue, morale, health, compartment efficiency, repairs) and publishes the results
through the career object (`CGameInfo`, see [career.md](career.md)), which the rest of the game
reads.

Source files (under `src/silenthunter_root/silenthunter3/src/`):

| File | Contents |
|------|----------|
| `SH3/Pages/PageBarracks.cpp` | the whole page, 0x412890-0x43d32f (about 210 functions) |
| `SH3/Pages/PageBarracks.h` | `CPageBarracks` and its network/save part `CPageNetObject` |
| `SH3/Pages/PageBarracks_ext.h` | the foreign declarations; the crew globals as views of `g_CrewData` |
| `SH3/CrewData.h` | `CCrewData`: the crew configuration tables, counters and the crew records as one object |
| `SH3/GameShared.h` | `SCrewRec` (one crew record) |
| `game/gameinfo.cpp`, `game/gameinfo_decls.h` | the loader of the configuration tables (key names) |
| `SH3/Pages/CareerUtils.cpp`, `CampaignUtils.cpp` | end-of-patrol crew medals / promotions, crew layout per boat type |

Most function and member names in PageBarracks are reconstruction guesses, and several were
given before the code was understood (`RecoverCrew` actually distributes casualties,
`TrainOfficer` / `TrainItem` / `TrainSkill` repair damage, `TryPromote` sends crew to rest).
The comments in the source give the actual behaviour. Statements below marked *(inferred)*
rest on how values are used, not on a name or a string in the binary.

## Configuration

All tables are read from `data/cfg/basic.cfg` by `CGameInfo::Init` (game/gameinfo.cpp):

| Section / key | Table (CrewData.h) | Used for |
|---------------|--------------------|----------|
| `[CREW_0..8]` `MoraleMin`, `MoraleMax`, `MoraleStep` | `f_56f148`, `f_56f16c`, `f_56f100` | morale range and daily recovery per grade |
| `FatigueMin`, `FatigueMax`, `FatigueStep` | `f_56f190`, `f_56f1b4`, `f_56f124` | fatigue range and recovery while resting |
| `CoefMorale`, `CoefFatigue` | `f_56f1d8`, `f_56f1fc` | weight of morale / fatigue in the effectiveness formula |
| `QualEffect` | `f_56f220` | bonus factor for a matching specialisation |
| `Hp` | `f_56f244` | full health of a crew member |
| `Wounded`, `Dead`, `SunkShips`, `TorpedoImpact` | `f_56f268` .. `f_56f2d4` | morale change per event |
| `Experience` | `f_56f2f8` | experience needed to reach each grade |
| `[FATIGUE_COEF]` `RegularFactor%d0/1`, `SpecificFactor%d0/1`, `BadWeather%d`, `BadWeather%d1` | `f_56ef10[cat]` | fatigue rates per station |
| `[COMPARTMENT]` `NumberOfCrew%d`, `Interval1_%d` .. `Interval3_%d` | `i_56f030`, `f_56f064` .. `f_56f0cc` | the efficiency thresholds by crew size |
| `[SUBMARINE%d]` `NrMinOff`, `NrMaxOff`, `NrMinPO`, `NrMaxPO`, `NrMinSeamen`, `NrMaxSeamen` | `modes[4]` | crew limits per boat type |
| `[MEDALS_CREW]` `HpStep`, `HpStep1stClass`, `Experience`, `IncreaseMoraleMin`, `DecreaseFatigueMax` | career members | medal effects |
| `[DAMAGE]` `OpenComp`, `PartiallyOpenComp`, `EnclosedComp` | career members | casualty factors |

Screen layout files: `data/menu/cfg/game/conning_barracks_<boat type>.cfg` (conning tower,
installed guns, radar and radar warning receiver pictures) and
`data/menu/cfg/game/damage_<boat class>.cfg` (compartment pictures and item icons of the damage
view). Officer faces: `DATA/Menu/Data/ofaces/<face>.tga` and `<face>_0.tga`.

## Data model

**Crew records** `g_crew[121]` (`SCrewRec`, 0xe4 bytes): records 0..12 are the officer posts,
13..120 the crew slots. A record is empty when `id == -1`; otherwise `id` is its **category**
(station). Fields used here: `grade` (0..2 seamen, 3..5 petty officers, 6..8 officers),
`m_50` morale and `m_54` fatigue (0..1), `m_a0` health (starts at `Hp`), `kind` health status
(0 fit, 1 wounded, 2 lost), `m_exp` experience, `m_3c` renown, `m_40` patrols, `count` /
`list[0..2]` the specialisations (qualification indices), `list[4..12]` the awarded medals,
`quals[]` / `m_d0` / `m_da[]` the "may receive" flags shown on the qualification view, `m_ac`
"needs rest" mark, `m_5c` was wounded.

**Categories** 0..11. Each has a record range `g_CrewRanges[cat]` laid out per boat class
(`UpdateCrewRanges`, `SetCampaignMode`) and a capacity per boat class (`g_CrewLimits`). What
each category is follows from the code *(inferred where noted)*:

| Cat | Station | Evidence |
|-----|---------|----------|
| 0 | bridge watch | manned on surfacing (`FillSailors`), cleared on diving; officer post 0 |
| 1, 2 | the two single-post rooms (sonar / radio; which is which not confirmed) | specialisations 3 and 4; posts 1 and 2..4 |
| 3 | diesel engine room *(inferred)* | crew moved here on surfacing (`SwapWatch`), "low skill" log only on the surface |
| 4 | electric motor room *(inferred)* | the counterpart of 3 |
| 5 | bow torpedo room | specialisation 6 (torpedo), shared with 8 |
| 6, 7 | the two crew quarters | the only categories where crew rests; medics (specialisation 7) |
| 8 | aft torpedo room | absent on boat classes 0 and 3 |
| 9 | deck gun crew | absent on boat classes 0 and 3; career flag `m_1da47e` blocks it |
| 10 | flak (AA) crews | slots depend on the installed AA mounts (`GetSpecialType`) |
| 11 | damage control team | officer posts 11 and 12; only fit crew; works in compartment `g_541c6c` |

Officer posts map to categories with `MapRankIndex` (CareerUtils.cpp):
`{0, 1, 2, 2, 2, 3, 4, 5, 6, 7, 8, 11, 11}` for posts 0..12; the bridge post 0 also leads the
deck gun and flak crews.

The boat class `g_CampaignMode` is 0 type II, 1 VII, 2 IX, 3 XXI (see career.md).

**Counters**: officers `g_5fcdfc`, petty officers `g_5fce00`, seamen `g_5fce04` on board; the
player's renown `g_5f5fac`; the wounded (`m_28`) and lost (`m_2c`) counts of the patrol, also
copied into `g_5fd30c` / `g_5fd310`.

**Per compartment**, in the page's network part (saved with the game by `Serialize`):
`m_38[cat]` damage and `m_68[cat]` flooding (0..1; at 0.99 the compartment is destroyed /
flooded). The split between the two arrays is *(inferred)* from the damage view and
`UpdateCompartment`.

**Results published to the career**: `m_30[cat]` the station's efficiency level
(0, 0.33, 0.66, 1) and `m_74[cat]` its continuous efficiency fraction; `+0x60[3]` and
`+0x6c[2]` per-post levels of categories 10 and 1.

## Effectiveness and station efficiency

The effectiveness of one fit crew member of grade g (`CrewSkill`, inlined in `GetSkill`):

    e = (1 - (1 - CoefFatigue[g]) * fatigue) * ((1 - CoefMorale[g]) * morale + CoefMorale[g])

so `CoefMorale` is the effectiveness left at morale 0 and `CoefFatigue` the part left at
fatigue 1. A petty officer whose first specialisation suits the station (table
`{0, 3, 4, 5, 5, 6, 7, 7, 6, 1, 2, 8}` per category; `GetCrewTarget`) counts `e * QualEffect[g]`.
Wounded or lost members count 0.

`GetSkill(cat)` sums the crew and the officer(s) of the station; an officer with a suitable
specialisation multiplies the whole sum by his `QualEffect` (the first of grade 8, 7, 6 that
applies). The sum is rated against the `[COMPARTMENT]` row j whose `NumberOfCrew` equals the
station's quota for the boat class:

* sum < `Interval1[j]`: level 0; < `Interval2[j]`: 0.33; < `Interval3[j]`: 0.66; else 1;
* fraction `m_74[cat] = min(1, sum / Interval3[j])`.

A destroyed or flooded compartment rates 0. The quarters (6, 7) are not rated. When the
diesel (3, surfaced) or electric (4, submerged) rating drops below level 0.33 in a mission, a
"low skill" entry goes to the patrol log once.

## Fatigue and morale

The crew tick runs once per game day change or 600 seconds of game time (`UpdateWatch`), and
not at all above a time-compression limit:

* **Fatigue** (`ShowWatchCrew`): crew in the quarters lose `FatigueStep[g]` down to
  `FatigueMin[g]`; everybody else gains `BadWeather` + `SpecificFactor` of his station (the
  weather flag is a simulation value above 6, *inferred* to be the wind or sea state), nothing
  while the compartment damage plus `RegularFactor` is above 0.5. Moving into a working station
  also adds that station's `RegularFactor0` once. Fatigue is capped at `FatigueMax[g]`.
* **Morale**: crew in the quarters recover `MoraleStep[g]` per tick up to `MoraleMax[g]`.
  In a mission, every change of the wounded / lost counters, the ships sunk or the torpedo hits
  adds `(new - old) * Wounded / Dead / SunkShips / TorpedoImpact[g]` to everybody's morale
  (`Train`, called from `Action`), clamped to `[MoraleMin[g], MoraleMax[g]]`.
* A crew member is marked **needs rest** (`m_ac`) when morale is at most
  `1.1 * (MoraleMax - MoraleMin)` or fatigue reaches 90 % of `FatigueMax`.
* Medal effects (see below) cancel fatigue, raise the morale floor
  (`* (1 + IncreaseMoraleMin)`) or lower the fatigue cap (`* (1 - DecreaseFatigueMax)`).

## Casualties, health and medics

`UpdateCrew` (every frame in a mission) reads the boat's damage zones and calls
`UpdateCompartment` per compartment:

* a compartment that becomes destroyed or flooded loses its whole crew, its officer(s) and the
  damage control team working there;
* any rise of its damage causes `rise * factor * capacity` hits, where factor is `[DAMAGE]
  EnclosedComp` for the closed compartments (1..7, 11), `PartiallyOpenComp` for the bridge (and
  for the flak when certain gun types are installed), `OpenComp` for the deck gun and flak;
* the hits are spread over the crew there (`RecoverCrew`): everybody takes one while hits are
  left for all, the rest go to random members. A hit lowers health by 1; at 0 a fit member is
  wounded (kind 1, fatigue set to the maximum), at -1 he is lost (kind 2).

Healing (`TickCategory`, per crew tick): with a medic (a petty officer or officer with
specialisation 7) in a quarters, the wounded there gain 1 health per tick and are fit again at
full `Hp`; fit members regain 2 health per tick in any case. Above the watch time compression
the wounded are moved to the quarters automatically.

Air: with gameplay switch 2 (`LimitedO2`, see [utils.md](utils.md#gameplay-realism-settings))
enabled and the boat not at surface level, a career
counter rises per crew tick by 1/180, 1/216, 1/240 or 1/276 by boat class (30, 36, 40, 46 hours);
at 1 a log entry is written and the whole crew is lost.

## Damage control and repairs

The work rate of a compartment is `crew strength * 0.2` (`FatigueRate`; the time display treats
it as damage per minute; doubled when gameplay switch 5, `RealisticRepairTime`, is off; zero
while a career flag is set), where the strength
is the compartment's `m_74` plus the damage control team's when it works there. A compartment
repairs only with enough able hands (`IsCategoryFull`: at least 2, 4 in category 3), and the
deck stations only under a further career condition. Each repair step (when the work
accumulator, fed with the frame time, reaches 1) lowers the compartment damage
and the damage of each of its equipment items (`g_5fd860`, published for the simulation) by
rate / 60; reaching 0 writes a "repaired" log entry, an item reaching 0.99 a "destroyed" one.
The info text shows the time left as `damage / rate * 60` seconds.

## Watches and automatic transfers

* Surfacing (`UpdateWatch` mode 2): the bridge is manned with four lookouts (marked crew first,
  then fit seamen from the quarters and the engine / torpedo rooms), the deck-station controls
  appear and the engine crews move to the diesel room. Diving: bridge, deck gun and flak crews
  go below (quarters first), the engine crews move to the electric motor room.
* The station check box (`ClickCategory`) mans a station from the quarters (suitable petty
  officers first, then the tired / hurt are replaced and weak stations reinforced). The gun
  stations are refused while the boat cannot man them.
* The watch plan buttons (0x67000300 + k) run the same balancing with fixed source / target
  category tables.
* Drag and drop moves single members; destroyed, flooded or full stations refuse with a message.

## The barracks in port

**Recruit pool** (two pools, `g_CrewPools[g_CrewPoolSel]`): up to 32 officer candidates,
30 petty officers and 59 seamen, generated by `ShowCrewPage` (4..7 officers of grades 6..8,
10..19 petty officers, 10..19 seamen) with random names from the career's name tables. Hiring
pays the recruit's renown from the player's renown (refused if the renown is positive and too
low) and respects the boat type's `NrMaxOff`, `NrMaxPO`, `NrMaxSeamen` and the station
capacity; every hire is confirmed. Returning a crew member puts him back into the pool sorted by
grade and renown.

**Courses** (the nine buttons 0x67000642 + k; one course available per patrol, career
`m_1feb00`): seamen cannot take one; a petty officer gets exactly one specialisation; an officer
up to three, not course 3, no duplicates.

**Medals** (the seven slots 0x67000612 + k, counts per patrol `m_medalsInPatrol`): medals
0..3 form a chain (medal k requires k - 1) and are stored as `list[4 + k] = k`; medals 4..6 as
`list[6 + k] = k + 2`; medal 6 requires `m_5c` (was wounded). Effects: medal 0 multiplies the
experience by `[MEDALS_CREW] Experience`, medal 1 adds `HpStep1stClass` health, medal 4 adds
`HpStep`; medals 2 and 3 cancel fatigue and keep morale at 1; medal 5 raises the morale floor,
medal 6 lowers the fatigue cap. Which in-game medal each index is, is not named in this code.

**Promotions** (the token 0x67000640, count career `m_1feaf8`, set per patrol by CareerUtils):
needs at least one patrol and `m_exp >= Experience[grade + 1]`, up to grade 8. Seaman to petty
officer (grade 2 to 3) needs room under `NrMaxPO` (warning below `NrMinSeamen`); petty officer to
officer (grade 5 to 6) needs room under `NrMaxOff` and a free officer post that exists on the
boat (warning below `NrMinPO`), and moves the record into that post. A promotion resets fatigue
and morale to the grade's start values. The qualification view highlights the eligible crew
(`ShowQualPage`).

At the end of a patrol `ResetCrewState` restores the survivors (fatigue minimum, morale maximum,
full health, wounded flag kept as "was wounded") and removes the lost from the counters.

## Messages handled

`CPageBarracks::Message` handles the menubase messages 0xaaaa0002 (focus: help texts and
icons), 0x03 / 0x04 (button press / release: selections, hire 0x6700002a, return 0x6700002b,
display mode 0x6700002c, OK 0x67000416, watch plans), 0x05 (check boxes), 0x06 (slider), 0x07
(radio buttons: pool and qualification tabs), 0x1d (drops: courses, medals, promotion, crew),
0x1e (drag start) and the text scroll / remaining drag cases. All refusals are message boxes
with menu strings.

## Open points

* Categories 1 and 2: which is sonar and which radio is not settled by this code.
* The meaning of several career flags (`m_1da47e`, `m_1da481[]`, `m_1fea5c`) and of
  `g_CrewPools[].m_0` generation details beyond the counts.
* The function names, as noted above.
