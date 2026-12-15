# Career and campaign (sh3.exe)

How Silent Hunter III runs a career between patrols: creation, the port, patrol start and end,
transfers, history, loading and saving, as reconstructed from the menu pages and career helpers of
`sh3.exe`. This is the main career page. The career state object itself (`CGameInfo`, seen by the
pages as `CCareer`), its files, the renown tally, rank, player medals and the crew reports are
described in [career.md](career.md); the crew screens in [crew-barracks.md](crew-barracks.md);
the boat purchases in [uboat-upgrades-equipment.md](uboat-upgrades-equipment.md). Values and
names marked *(uncertain)* are readings of the code that are not fully settled.

Source: `src/silenthunter_root/silenthunter3/src/` (files below):

| Topic | Files |
|---|---|
| Career helpers (dates, crew ranges, patrol records, save files) | `SH3/Pages/CareerUtils.cpp`, `SH3/Pages/CampaignUtils.cpp`, `SH3/Pages/CareerUtils.h` |
| Career creation | `SH3/Pages/PageSetPlayerName.cpp`, `PageCareerNew.cpp`, `PageCareerMain.cpp`, `PageCareer.cpp` |
| Career hub in port | `SH3/Pages/PageCareerMenu.cpp`, `PageCampaign.cpp` (patrol briefing), `PageLogs.cpp` |
| Patrol end | `SH3/Pages/PageFinal.cpp` |
| History pages | `PagePatrolHist.cpp`, `PageCareerHist.cpp`, `PageAwards.cpp`, `PageUboatAces.cpp`, `PageCaptainLog.cpp` |
| Flotilla transfer | `PageTransfer.cpp` |
| Loading / saving | `PageLoadCareer.cpp`, `PageSaveInGame.cpp`, `PageLoadInMission.cpp` |
| Single missions, academy, museum | `PageSelMission.cpp`, `PageSingleMission.cpp`, `PageNavalAcademy.cpp`, `PageAcademy.cpp`, `PageMuseum.cpp` |
| Career state layout | `SH3/GameShared.h` (`CCareer`, `SPatrol`, `SCareer`, `SFlotilla`), `game/gameinfo.cpp` |

## Conventions

* Dates are packed integers `yyyymmdd`, times `hhmm` (file times `hhmmss`). Date arithmetic goes
  through SimData's `AddMinutesToDateAndTime(date, time, minutes, ...)`; a day is 1440 minutes.
* The career date is the set of globals `g_startYear/Month/Day/Hour/Minute`.
* Flotilla ids are menu string ids starting at 0x386 (array index = id - 0x386). Base / location
  ids are menu string ids too; the career keeps the base as `id - 750`.
* `g_gameMode`: 0 single mission, 1 career, 2 academy exam, 6 loaded single-mission save,
  7 loaded career save (the full list, with the museum and replay modes, is in
  [README.md](README.md#conventions-used-throughout)).
* `g_CampaignMode` is the boat type of the career (also called campaign / nation index in the
  code), `g_subVersion` the boat version.
* Menu pages are identified by ids of the form 0xNN000000 (see the table in the page flow below);
  menu messages: 0xaaaa0002 focus received, 0xaaaa0004 button released, 0xaaaa0005 check box,
  0xaaaa0007 radio/tab checked, 0xaaaa0008 / 0xaaaa0009 edit box opened / closed,
  0xaaaa000c list selection validated, 0xaaaa000e list selection changed.

## Configuration read

| File | What the career code uses |
|---|---|
| `data/cfg/basic.cfg` | `[TIME]` NbDaysInBase (days in port between patrols), TransferFlotilla (travel days of a transfer), NbPatrolsInFlotilla / NbMonthsInFlotilla (transfer eligibility); `[RENOWN]` side factors, CompletedPatrol, objective bonuses, FirstRankRenown / SecondRankRenown, EndCampaign; `[PROMOTIONS]` RenownStep0..3; `[MEDALS_CREW]` RenownStep, SunkInPatrol, RenownStep2ndClass, SunkInPatrol1stClass, SunkInPatrolGerman, SunkInPatrolKnights (and morale / fatigue keys); `[NAVAL_ACADEMY]` exam grade limits; `[PLAYER_RENOWN]` AcademyBonus, rank levels, medal scores; `[CREW_<g>]` Experience (promotion thresholds per grade) |
| `data/cfg/Flotilla.cfg` | flotillas: periods with bases, start dates, boats per year (TypeSub / VersionSub), PlayerStartRenown per year, patrol area names per year / month / campaign (five choices each) |
| `data/menu/cfg/menu/flotillas.cfg` | positions of the flotilla / base buttons on the career-start map (`[FLOT<id>]` PosFlot<k>, PosBase<k>, PosBitmap<k>, PosSubm<k>) |
| `data/Campaigns/Campaign/Campaign_LND.mis` | land units; the departure point of a base is the position / heading of the unit named like the base |
| `data/cfg/Localization.cfg` | per-language folders: `[SingleMissions]`, `[NavalAcademy]`, `[NavalAcademyManual]` |
| `data/NavalAcademy/<course>/...` | academy manuals (log book files with `[PageImg]` pictures) and exam folders (`<name>.mis`, `<name>.wmv`) |

The player files below `<user>/data/cfg/Careers/<player>/` (`Patrols.cfg`, `Careers.cfg`, their
patrol-start copies `Patrols_0.cfg` / `Careers_0.cfg`, the crew files, logs and save folders) are
listed in [career.md](career.md#configuration-files). The career pages treat a section of
`Patrols_0.cfg` for the current patrol as "patrol in progress".

The player's boat for the next mission is written to `<user>/data/cfg/playersettings.cfg`
(`[PLAYER_SUBMARINE]`) and `Main.cfg` (`[PLAYER]`), see "Boat setup" below.

## Page flow of a career

| Page | Id | Role |
|---|---|---|
| SetPlayerName | 0x65000000 | type or pick the captain's name (one folder per career); delete a career |
| Career new | 0x03000000 | new career / load / continue |
| Career main | 0x64000000 | new-career settings: start year, flotilla (shown on a map with its base) |
| Career menu | 0x04000000 | the hub in port: U-boat, barracks, logs, start patrol, settings, main menu |
| Campaign | 0x18000000 | patrol briefing (description, date, realism) and "start patrol" |
| Game | 0x6b000000 | the patrol itself |
| Final | 0x20000000 | end of patrol / mission |
| Logs | 0x06000000 | patrol reports (0x08000000), career summary (0x09000000), awards (0x12000000), aces (0x13000000), crew files (barracks), transfer (0x15000000) |
| Load career | 0x17000000 | list of patrols and saves of the career |

### Creating a career

1. **SetPlayerName**: the name is trimmed; empty or all-space names are refused. A new name gets
   a new career slot with experience 0 and rank 10 (the lowest rank index used by the code).
2. **Career main**: the year list comes from the flotillas' start years. Picking a flotilla sets
   the boat type and version from the flotilla's entry for that year and the base valid at the
   start date (the flotilla period whose date range contains it).
3. **Start**: old files of that name are removed, the date becomes the 1st of the flotilla's
   start month in the chosen year, `SetCampaignDate` loads the year's boat (below), the crew is
   set up for the war period, and renown starts at the flotilla's `PlayerStartRenown` for that
   year plus the academy bonus (`AcademyBonus` once, if any academy exam has a score and its flag
   set). The game then opens the career hub.

War period (`GetYearPeriod`): 1939-40 -> 1, 1941-42 -> 2, 1943-45 -> 3; campaign mode 3 starts
late: 1943 -> 1, 1944 -> 2, 1945 -> 3.

### In port

* The hub shows a calendar that counts up one day every 0.1 s from the last shown date to the
  career date (no leap years in that animation), the captain's name, rank, renown, boat and
  flotilla.
* **Days in port** (`UpdatePortDate`, `NewPatrol`): when fewer than `NbDaysInBase` days have
  passed in port, the career date is reset to *end of last patrol + NbDaysInBase days*. The start
  hour and minute of the next patrol are random (0..23, 0..59).
* `AdvanceCareerDays(days)` moves the date on (used by the transfer); dates after 9 May 1945 are
  refused with a message.
* **Flotilla availability**: a flotilla exists from day 1 of its start month to day 31 of the end
  month of its last period. When the career date leaves the selected flotilla's range the game
  picks the first available flotilla and tells the player; when a flotilla's period changes base,
  the base moves with a message. If no flotilla exists at all the game exits.
* **Starting a patrol** (Campaign page): refused from late 1945 on (the test is
  year > 1945, or 1945 with month >= 5 and day >= 8, field by field - so e.g. 3 June 1945
  still passes). The crew is recounted and checked against the boat's limits (NrMin/NrMax of
  officers, petty officers, seamen); then `SaveCareer` writes the patrol start record
  (`Patrols_0.cfg`, `Careers_0.cfg`, `Crew_Career_<n>0.cfg`) and the game page opens.
  The patrol description is menu string 0x2e filled with boat, position, heading, patrol area,
  port and destination. The patrol area is one of five random names from the flotilla table for
  the year, month and campaign.

### Boat setup (`SetCampaignDate`, `LoadPlayerSubmarine`)

The per-boat, per-year table (`g_subAmmoCfg`, the entry matching campaign and version) gives for
year index `year - first year`: engine level, hull level, six special-equipment levels and the
gun row (conning tower, then mounts M01, A01, A02, S01, S02, S03). Negative levels mean "none".
Each compartment slot of the boat is reset to -100 (no slot) and then to the boat's layout;
special equipment enables the crew station that operates it. `LoadPlayerSubmarine` then writes:

* `Main.cfg [PLAYER]`: SubmarineType, SubmarineVersion, CurrentYear, ConingTower, M01..S03 (ids;
  -1 empty, -100 not available);
* `[PLAYER_SUBMARINE]`: ClassName, UnitName, Z01, the mount equipment names, E01/E02, and the
  special equipment keys SNK / SNK_MASK, H01 / H02, N01, R01, C01, BLD, ALB, TAR - each only when
  the boat has the crew station and the upgrade is fitted, otherwise "NULL"; in careers also the
  patrol area and the departure point (DeparturePointLong / Lat in degrees, Heading).

At mission start `ResetCampaignState` scales fields of the player boat object by the hull and
engine upgrade factors (the engine factor is applied once to one field and cubed to another);
what those boat fields are is not established *(uncertain)*.

### Ending a patrol (Final page)

The outcome code is `CCareer::m_1fea58`: 0x4d is a normal end; larger values are other ends
(boat lost and similar; their titles are a table in `CPageFinal::ResetAlpha`) *(exact meaning of
each value uncertain)*. On "end patrol" in a career:

1. The damage state is checked, the patrol log is saved to `Log_<n>.cfg`, crew qualifications,
   the patrol renown and crew experience are updated (`UpdateRenownInPatrol`, see
   [career.md](career.md#renown-and-experience-at-the-end-of-a-patrol)), and the patrol record is
   closed (`StartNewPatrol`, below).
2. **Docking**: `FindNearbyBase` looks for a friendly base unit (type 0x197 = 407, a land unit)
   of the player's side within 25000 map units (metres) that exists at the current date and
   time.
   * the flotilla's own base: the career keeps its home base;
   * another friendly base: it becomes the departure point of the next patrol (the career has
     no home base, `m_base = -1`, and keeps the port name);
   * no base in range: below 100% realism the boat is brought home anyway; at 100% realism the
     career is marked finished.
3. The **career ends** (career summary page, "Finished" flag) when the outcome is worse than
   0x4d, when the patrol renown is below `[RENOWN] EndCampaign`, or when the war is over (same
   date test as above; also sets "WarOver").
4. The career record is rebuilt (`ReloadCareerState`), a new patrol area is picked, the rank is
   evolved, the simulation clock is set to the career date and the next patrol start is saved.

**Player rank**: evolved by `EvolvePlayerRank` ([career.md](career.md#rank-and-medals)); the
"rank changed" flag is shown in the patrol report. Rank 13 exists (it bypasses the transfer
rules) but is not assigned in these files *(uncertain)*.

### The patrol record (`StartNewPatrol`)

Filled at patrol end: end date / time (simulation clock), real-world time, campaign, boat, end
location (the flotilla base valid at that date), patrol area, hull state in percent of the boat's
hull, renown, and:

* **Crew losses**: dead officers / petty officers / seamen and wounded per class
  (`SCrewRec::kind` is the health status: 1 wounded, 2 dead; grades 0..2 seamen, 3..5 petty
  officers, 6+ officers).
* **Crew medals budget** (`m_5f1c[7]`: Iron Cross 2nd class, 1st class, German Cross, Knight's
  Cross, front clasp, U-boat badge, wounded badge). With T = warship + merchant tonnage of the
  patrol (`[MEDALS_CREW]` keys):
  U-boat badge <= renown / RenownStep; front clasp <= T / SunkInPatrol; 2nd class <=
  T / RenownStep2ndClass; 1st class <= T / SunkInPatrol1stClass; German Cross <=
  T / SunkInPatrolGerman; Knight's Cross <= T / SunkInPatrolKnights; zero below one step. Each
  count is also capped by the number of crew members eligible for that medal (not holding it;
  for the graded crosses, holding all lower ones; the wounded badge only for wounded men).
* **Promotions**: 0..4 by renown against `[PROMOTIONS] RenownStep0..3`, capped by the number of
  crew members eligible (`MarkPromotions`: experience >= the next grade's `[CREW_<g>]
  Experience`, at least one patrol made, and for the seaman -> petty officer and petty officer ->
  officer steps the boat's NrMax / NrMin limits must allow the change; grade 8 is the top).
* A flag whether any crew member can still receive a qualification.

The patrol and career tables are per career (111 careers) and grow in steps of 25 patrols.

The **career record** (`ReloadCareerState`) is a running total over all patrols: tonnage and ship
counts (total, merchants, warships, and per warship class), aircraft shot down, crew losses, first
and last dates, last flotilla and location, the flotillas served in (each with its first date and
patrol count), renown, experience, boat, guns, upgrades and the torpedo loadout. Medals are
awarded to the player at this point (`PlayerAwardMedals`, gameinfo.cpp).

## Flotilla transfer (Transfer page)

The list shows the flotillas that exist 28 days after the career date. A transfer request is:

* refused when the date 21 days ahead is past 9 May 1945;
* always granted at rank 13 or when the player holds the medal with string id 0x14f;
* refused before the first patrol;
* otherwise granted when the player has made at least `NbPatrolsInFlotilla` patrols in his
  current flotilla, or `NbMonthsInFlotilla` x 31 days have passed since he joined it.

A granted transfer changes the flotilla, moves the base, spends `TransferFlotilla` days in port,
and takes over the new flotilla's departure point and a random patrol area.

Source note: `PageTransfer.cpp` and `PageSaveInGame.cpp` keep the comments they had before the
documentation pass. In these two TUs cl's function emission order depends on the source text
itself (comment length included, see re/archive/docs/cl-emission-order.md), so added comments changed
the compiled objects; this section and "Loading and saving" stand in for them.

## History pages

* **Patrol report**: per patrol the dates, start and end location, boat, flotilla, equipment,
  merchant and warship counts and tonnage, ships sunk per class (largest class first), aircraft,
  losses, hull state, renown, the medals received in that patrol (held in this patrol's career
  record and not in the previous one) and "promoted" / "crew decorated" notes.
* **Career summary**: the last career record (totals as above, flotillas served in). Two quirks
  of the original are kept: the status line uses an empty format string (always empty) and the
  per-class ship counts are read from another record index *(original bug, kept)*.
* **Awards**: medal pictures for the medals of all patrols up to the current one; ids 1..5 have a
  picture each, ids >= 6 share the sixth picture (frame id - 6).
* **U-boat aces**: aces ranked by the tonnage they had sunk before the career date (entries dated
  earlier), best 15 shown in thousands of tons, then the player's own total.
* **Captain's log**: in game the running mission log, from the menus `Log_<n>.cfg`; the player
  can add own entries with the current game date.

## Loading and saving

* **Load career** list entry types: 0 completed patrol, 1 patrol in progress (section in
  `Patrols_0.cfg`), 2 patrol that ended the career, 6 the same with the war over, 3 a save game.
  Loading a save reloads the career at that patrol, its crew file and the save itself (game-state
  command 0xc9) and deletes the newer saves of that patrol. Loading a completed patrol rolls the
  career back to port after it. Deleting removes the entry and everything after it (all four
  career files are rewritten, later patrol folders deleted).
* **In-game menu** (SaveInGame page): save (name up to 10 characters), resume, quit, save and quit.
  Saves go through game-state command 0x12f (0x130 for replays); career saves are recorded in the
  patrol's save list and written to `<player>/<patrol>/`, single-mission saves to
  `<data>/SingleMissions`.

## Single missions, academy, museum

* **Single missions**: one folder per mission under the language's root (`Localization.cfg
  [SingleMissions]`, default `data/SingleMissions/English/`) with `<folder>/<folder>.mis`. The
  player picks one of the mission's player boats (class / year); the year's equipment and crew are
  set up as for a career and the crew limits are checked.
* **Naval academy**: five courses (Navigation, Naval Artillery, Flak Artillery, Torpedoes, Convoy
  Attack). An exam is a mission on 1 September 1939, campaign 1 / version 0, with only the mounts
  the course needs; afterwards the course score is updated and graded 1..4 against the three
  `[NAVAL_ACADEMY]` limits of the course.
* **Museum**: loads its own 3D scene and shows the units of each side by category, class and year
  with a description from the unit's `<log>_en|_ge|_fr.log` (`[MUSEUM] Text`). Its categories
  are the unit type ranges 0..13 (warships) and 100..104 (merchants) in one list, 200..203
  (submarines) and 300..306 (aircraft); the numbering is settled in
  [README.md](README.md#conventions-used-throughout). The predicate names in `PageMuseum.cpp`
  (`IsSubmarineType` for 100..104, `IsAirType` for 200..203) are older reconstruction names.
