# The career state: CGameInfo, renown, rank and crew reports (sh3.exe)

The object that holds a career's state, its configuration and player files, the end-of-patrol
renown, rank and player medals, and the crew's spoken and logged reports during a patrol.

The career state of Silent Hunter III - the player's careers and patrols, the renown and rank,
medals, the boat configuration, the crew roster and the crew's reports - is held by one huge
object, **`CGameInfo`** (0x281840 bytes), in **sh3.exe** (game static library,
0x4db650-0x50039f). The career *pages* of the front end (patrol start, end of patrol, transfer,
history, loading) are described in [career-campaign.md](career-campaign.md), the main career
page; they live in `SH3/Pages/` (mainly `CareerUtils.cpp`, `PageFinal.cpp`, `PageCampaign.cpp`)
and call into CGameInfo.

Source: `src/silenthunter_root/silenthunter3/src/` (files below):

| File | Contents |
|------|----------|
| `game/gameinfo.h` | `CGameInfo`, the patrol / career records (`SPatrol`, `SCareer`), message records, the basic.cfg / Flotilla.cfg configuration structs |
| `game/gameinfo_decls.h` | the views of other sh3.exe objects gameinfo reads (player unit, contacts, log book, crew records, configuration tables) |
| `game/gameinfo.cpp` | all of CGameInfo, the crew message lists, the .bss configuration files and the module's data (crew roster `g_crew[121]`, player globals) |
| `game/TU_MAP.md` | address map and reconstruction notes |

Names of members and globals are reconstruction guesses unless they mirror a configuration key;
many members are still called by their offset (`m_1fea58`).

## Where it sits

`CGameInfo` is created by the simulation front end (`CGameSimView::m_pGameInfo`). It is a
MessageNet object (`CMessage`, object type 0xf317) with an `ISaveLoad` interface and is a
listener of the game event source. Its constructor:

1. creates the companion message object `CGameInfoMsg` (object type 0x892e);
2. scans the crew head / helmet / headphone / body / casket model folders (`data/Crew/...`)
   into two `SHeadSet`s (officers, everyone else);
3. opens the current player's `Patrols.cfg` and `Careers.cfg` and allocates, for 111 careers,
   `[INIT] Size` patrol and career records each (75 when the files do not exist; the tables
   grow by 25 records when a career outgrows them);
4. calls `Init()`, which reads all static configuration (next section).

## Configuration files

All paths are relative to the game folder unless marked `<user>` (the user data folder of
`GetUserPath()`); `<player>` is the player (career) name.

| File | Read by | What CGameInfo takes from it |
|------|---------|------------------------------|
| main configuration (`g_MainCfg`) | `Init`, `SavePlayerSettings` | `[SETTINGS]`, `[VIDEO]`, `[SOUND]` options, `[PLAYER]` name, rank, renown, experience, counts, boat type/version/name/emblem, conning tower, guns `M01`..`S03`, current year, last mission |
| `data/cfg/basic.cfg` | `Init` | `[RENOWN]` renown bonuses and side factors, `[MEDALS_CREW]`, `[PROMOTIONS] RenownStep%d`, `[NAVAL_ACADEMY]` grade limits, `[PLAYER_RENOWN]` (academy bonus, rank levels, medal settings, `MedalScore%d`), `[TIME]` (days in base, transfers), `[CREW_0..8]` morale/fatigue parameters, `[COLOR_%d]`, `[FATIGUE_COEF]`, `[COMPARTMENT]`, `[SUBMARINE%d]` (crew limits, versions, compartments and their crew slots), `[SUBMARINE_AMMO%d]` (tube/reload layout, guns and upgrades per year), `[DAMAGE]`, `[TORPEDO_TYPE%d]`, `[CONING_TYPE%d]`, gun sections `[Z01]`..`[S03]`, `[LINE_COLORS]`, `[AMMO_TYPE%d]`, `[SUBMARINE_AMMOLIMITS%d]`, `[EQUIP%d]`, `[SPECIAL%d]` |
| `data/cfg/UboatAces.cfg` | `LoadAces` | `[INIT] Nb`, `[ITEM%d]` name and dated tonnage values of the historical aces |
| `data/cfg/Flotilla.cfg` | `Init` | `[Flotilla]` flotillas: bases with date ranges and departure points, starting dates, boat types, names, per-month tables, start renown |
| `data/cfg/medals.cfg` | `Init` | `[AWARDED_MEDAL_%d] Idx / Cantity` |
| `data/cfg/submarine.cfg` | `Init` | `[EQUIPMENT_%d]`, `[WEAPON_%d] Idx / Idx_Version / Cantity` |
| `data/cfg/crew_config_<II/VII/IX/XXI>_<n>.cfg` | `SetCrewConfig`, `LoadCrewConfig` | the default crew (`CREW_MEMBER_%d`) of a boat type |
| `data/cfg/Message_<CH/NA/WE/RA/SO/WA>.cfg` | `LoadMessageTemplates` | 100 crew message templates per category |
| `<user>/data/cfg/playersettings.cfg` | `Init` | `[PLAYER_SUBMARINE]` class/unit name and current date |
| `<user>/data/cfg/NavalAcademy.log` | `LoadAcademyResults` / `SaveAcademyResults` | `[PLAYER] Exam%d` passed, `Result%d` |
| `<user>/data/cfg/Careers/<player>/Patrols.cfg` | `ReadPatrolsFile` / `SavePatrolsSection` | one `[PATROL %03d]` per completed patrol, with `[INIT]` counts |
| `<user>/data/cfg/Careers/<player>/Careers.cfg` | `ReadCareerFile`, `ReadCareerSectionFile` / `SaveCareerSection` | one `[CAREER %03d]` per patrol (the running career state after it) |
| `<user>/data/cfg/Careers/<player>/Patrols_0.cfg`, `Careers_0.cfg` | written by `SaveCareer` (CareerUtils.cpp) when a patrol starts; read by `LoadCareer`, `LoadCareerList` | the record of each started patrol: the restart point of a career ("backups" in the source comments) |
| `<user>/data/cfg/Careers/<player>/Crew_Career_<n>.cfg`, `Crew_Career_<n>0.cfg` | `LoadCrewFile` / `SaveCrewFile` | the 121 crew records after patrol n, and at its start |
| `<user>/data/cfg/Careers/<player>/Log_<n>.cfg` | the log book (Mission code) | the captain's log of patrol n |
| `<user>/data/cfg/Careers/<player>/<n>/` | `GetSavedFilesPerPatrol`, `SortSavesByDate` | the save games of patrol n: `<save>.sav` with `crew_config_<save>.cfg` (and `.msf` / `.dte`) |

Note: the reconstructed names of the 19 `CIniFile` globals do not all match the files they
hold (e.g. `g_careerIni_e` is basic.cfg, `g_basicIni_ey` is UboatAces.cfg); see the comment in
`Init`.

The boat type index (`g_CampaignMode`, main cfg `[PLAYER] SubmarineType`) is 0 type II, 1 VII,
2 IX, 3 XXI (the order `SetCrewConfig` uses).

## Data model

* **Careers** (`m_careers[career][slot]`, `SCareer`, 0x5d0 bytes): one record per patrol of a
  career, holding the career state *after* that patrol: running totals (tonnage, ships by
  class, aircraft), player name and rank, start / current date, flotilla, base and port,
  departure point (longitude, latitude as doubles, heading), losses, boat type/version,
  conning tower and guns (`Z01 M01 A01 A02 S01 S02 S03`), ten upgrades plus `ALB`/`TAR`,
  torpedo tube and reload slot contents, renown, experience, medals (`Medal%d`), the 44 boat
  equipment damage values, finished / war-over flags.
* **Patrols** (`m_patrols[career][slot]`, `SPatrol`, 0x6dd8 bytes): start, end and real
  dates, start/end locations, boat, patrol area, tonnage and counts per class (14 warship
  classes, 4 merchant classes, 7 aircraft classes; with side and class name of every unit),
  up to 100 sunk ships, objective flags, crew losses, medals and promotions given, hull
  integrity, renown gained (`DeltaRenown`), save games, days in base.
* `m_curCareer` selects the career, `m_curPatrol` is the number of patrols (records) so far.
* **Crew**: `g_crew[121]` (`SCrewRec`): name, compartment (`NrComp`, -1: not aboard), type,
  grade 0..8 (0..2 seamen, 3..5 petty officers, 6..8 officers), renown, morale, fatigue,
  health, hit points, experience, qualifications, medals, head/body/helmet model indices.
  `m_compCrew[11][15]` maps compartment slots to crew records.

## Renown and experience at the end of a patrol

`UpdateRenownInPatrol` (called from the end-of-patrol page) walks the list of units destroyed
in the mission:

* realism factor `r = 0.25 + 0.0075 * realism%` (0.25 at 0 %, 1.0 at 100 %; exactly 0.25 when
  the realism setting is 0);
* for each destroyed unit found in the platform library:
  `renown += side_factor[unit side] * unit_renown_value * r`, where the side factors are
  basic.cfg `[RENOWN] NEUTRAL / ALLIED / AXIS` and the unit's renown value is a field of its
  platform record (the tonnage is a different field);
  the same product (if positive) is added to the patrol's *experience* (`SCareer::m_41c`);
* ships (types 0..104) go into the sunk-ship list; warships (0..13) and merchants (100..104)
  into tonnage and class counts; aircraft (300..306) into the planes-down count;
* objective bonuses, each times `r`: patrol grid reached (`RenownReachGridObjCompleted`),
  grid patrolled (`RenownPatrolGridObjCompleted`), patrol completed (`CompletedPatrol`, only
  if anything was sunk or shot down);
* the sum is the patrol's `DeltaRenown`, added to the player's renown.

`UpdateRenownForTest` recomputes the same from the stored class names (career test page),
without the realism factor.

`EvolveCrewExperience` then gives every crew member aboard `1 (completed patrol) + ships sunk +
aircraft / 3 + tonnage / 10000` experience (integer division).

## Rank and medals

* `EvolvePlayerRank`: rank 11 when the renown is above `m_rankRenown[0]` and up to
  `m_rankRenown[1]`, rank 12 above `[1]` up to `[2]` (basic.cfg `[PLAYER_RENOWN]
  RankLevel%d`); a change sets the patrol's `ChangedRank`. The other ranks are set by the
  career pages.
* `PlayerAwardMedals` fills the ten medal slots of the last career record (value = medal id,
  -1 none) and mirrors them into `g_PlayerMedals`:
  * slots 0..6: medals 4..10 once the summed per-patrol experience value of the career reaches
    `MedalScore0..6`;
  * slot 7: medal 1 with at least 3 completed patrols and one patrol of at least 10000 t;
  * slot 8: medal 2 with at least 2 completed patrols at hull integrity 100 and at least 2
    completed patrols without dead crew;
  * slot 9: medal 3, the same with 4 patrols each.
* Crew medals and promotions per patrol (`[MEDALS_CREW]`, `[PROMOTIONS] RenownStep%d`: 1..4
  promotions by patrol renown) are computed in `SH3/Pages/CareerUtils.cpp`, not here: see
  [career-campaign.md](career-campaign.md#the-patrol-record-startnewpatrol) and
  [crew-barracks.md](crew-barracks.md#the-barracks-in-port).
* Naval academy: `GetExamGrade` gives grade 1 (best) .. 4 from `[NAVAL_ACADEMY]` limits;
  `ApplyAcademyBonus` adds `AcademyBonus` renown once if any exam was passed;
  `UpdateExamScore` scores an exam mission as the renown values of the sunk ships (or
  aircraft) plus the mission's scored items, keeping the best result.

## Time in base

`ComputeCrewQualification` (end of patrol) sets the days of leave: one day per percent of hull
integrity lost, plus for each damaged equipment item whose crew slot is manned the
`TimeRecovery%d%d` days of that slot (basic.cfg `[SUBMARINE%d]` compartment records); the
career date is advanced by that many days.

## Loading and restarting a career

* `LoadCareerList` scans `<user>/data/Cfg/Careers` for player folders (`Careers_0.cfg`
  present), prunes folders without a `Careers.cfg` when there are more than 110, and loads
  every player's patrols and careers (`ReInitPatrolsFile`, `ReInitCareerFile`).
* `LoadCareer(idx, mode)` restarts at patrol idx from the `_0` backups: later patrols are
  dropped (mode 3 also deletes their save folders), date, flotilla, base, boat configuration,
  medals, torpedo loads and compartment crew are restored; crew slots of specialists whose
  equipment the boat lacks are freed; mode 1 also reloads the crew.
* `SetDatesForCareer` does the same from `Careers.cfg` itself.
* `FindCareerSlot` / `NewCareerSlot` / `DeleteCurrentCareer` manage career slots by player
  name.

## Crew messages and reports

Crew speech and log entries during a patrol:

* **Templates**: 6 categories x 100 `CMsgRecord`s (`MsgId`, `Priority`, `Timeout` in minutes
  of game time, up to 7 parameters with ogg file variants `MsgOgg%d%d` and values `Val%d`).
  Category order (from the save file extensions and the `Message_XX.cfg` names): 0 `.hlm` CH,
  1 `.nav` NA, 2 `.wea` WE, 3 `.rad` RA, 4 `.son` SO, 5 `.wat` WA.
* **Queue**: `QueueMessage(cat, idx)` copies a template into the priority-sorted list of its
  category (`CMsgList::Insert`): a message already queued only gets the new date; at most 20
  entries. `GetActive` drops messages older than their timeout.
* **Reports**: a report writes a log book entry (text id from the string table) if the crew
  slot responsible for the category is manned (`IsCrewSlotFilled`: crew records 2, 3, 4, 29,
  28, 0 for categories 0..5, not in health state 2), then queues the message.
* **Save games**: `InstantSave` writes the pending messages as `<save>.hlm .nav .wea .rad .son
  .wat`; on load (`CGameInfoMsg::OnReceive` -> `ResetMessages`) they are read back.
* **The report state machine** `UpdateReports(&m_1fea58, sim, dt)` runs every frame (from the
  scene, `game/scene.cpp`) and evaluates every 10 s of game time:
  * time compression is limited by the current report state; a compartment state below 0.33
    adds another limit;
  * in career modes the career date follows the game clock;
  * `CheckDamageStatus` compares the boat's damage gauges, damage zones and hull integrity
    with the previous evaluation (`g_gaugeRecord`, `g_gaugeRecord2`, `g_lastHull`) and
    reports hull damage and worsening damage;
  * state 0x4e and above: the boat is lost (the unit is reported destroyed; the patrol ends);
  * otherwise, in priority order: hits on enemy units (game events, `OnEvent`), new identified
    enemy contacts, then per state the monitoring step `UpdateMonitoring`, which picks hull,
    damage or contact reports (`CheckHullReports`, `CheckDamageReports`) by the danger tests:
    enemy ship within 1000 m while damaged, within 4500 m while flooding
    (`CheckShipsInRange`, `CheckContactDistance`), and the close-range alarms of
    `CheckContactsInRange` (visually seen warship within 250 m at periscope depth, any ship
    within 150 m showing its bow).
  * `CheckDepthReports` reports crossing depth thresholds (`depth < -15`, `< -17` in scene
    units, which are 10 m each: 150 / 170 m; see [README.md](README.md#conventions-used-throughout)).
  The state value is also read by `Menu/SoundSM.cpp` to choose sound variants and by
  `game/GameInfoSensor.cpp`.

## Network / save state

`CGameInfo::Serialize` (one routine for both directions) streams the compartment states,
event and report flags, gauge and hull memories, the counters of the report machine, the boat
type/version/class, the compartment crew, conning tower, guns, upgrades, torpedo loads and the
career date.

## Open points

* Many members are known only by offset and use (`m_1fea..` report counters and flags).
* Several basic.cfg values are read but not used in this file. (`[CREW_0..8]` are per crew
  grade, as their use in [crew-barracks.md](crew-barracks.md#configuration) shows.)
