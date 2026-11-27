# Audit 3: new original-game bugs in sh3.exe's SH3/ directory (game_sh3)

Status: read-only audit, 2026-11-27, branch SH3-Premodernization at 92adcbb. No source, doc or test was changed, nothing was built or run. This file is the only file written in the repo.

## Scope and method

* Target: `src/silenthunter_root/silenthunter3/src/SH3/` (SH3/Pages/*, Game.cpp, Main.cpp, input.cpp, Timer.cpp, Window.cpp). The code was read on its original path (the `STAB_ORIG` / fixes-off side); a `STAB_*` macro at a site was taken as "known".
* Not reported again: everything in `docs/stability/BUG_AUDIT.md` (577 entries), `GROUNDWORK.md` section 4 and `docs/stability/audit2/*.md`. Each entry below names the search that was made there. Where a finding touches a known entry (same function, another defect) the entry is named.
* The work was split into six slices read in parallel (one reader each: the career / save / station pages; Game.cpp with Main.cpp, input.cpp, CareerUtils.cpp, CampaignUtils.cpp; PageBarracks.cpp in three parts; the U-boat, torpedo, shell and layout pages). Every finding was traced to its callers or data by the reader of the slice; the claims marked "checked again" in the summary were re-read in the source afterwards.
* Data files: the stock 1.4b data are not in the repo. Where a trigger depends on data, the GWX or OneAlex copies of Basic.cfg / Flotilla.cfg in the repo were read (not run) and this is said in the entry.
* Confidence: "confirmed by reading" = the faulty path is shown in the code; "plausible" = depends on data, a state or an intent that was not confirmed.
* Category: A = the fix only removes a fault and changes nothing a player sees in normal play; B = a player could notice the fix.
* Notation in the barracks entries: `list[]` is a crew record's medal / qualification list. Medal index k: 0 Iron Cross 2nd class, 1 Iron Cross 1st class, 2 German Cross, 3 Knight's Cross, 4 front clasp, 5 U-boat badge, 6 wounded badge; stored as `list[4 + k] = k` for k <= 3 and `list[6 + k] = k + 2` for k >= 4 (docs/mechanics/career-campaign.md).

## Summary

46 findings: 27 wrong behaviour, 2 corruption (A3-G1-20 in part, A3-G1-43), 1 leak, 16 nits; no new crash and no new hang (the crash and hang paths of these files already carry `STAB_*` fixes). Category A: 11, category B: 34, one borderline. 39 are marked confirmed by reading, 7 plausible or confirmed only for the mechanism.

The ones that matter most in normal play:

1. A3-G1-39 / A3-G1-38: what the player buys or arranges in port is lost on reload. The torpedo loadout is never read back from the career file (lost at every program restart, after every museum visit, at a year change), and equipment, guns and coatings bought before the first patrol are reset by `InitBoat` when the career is loaded; the renown stays spent.
2. A3-G1-01: after one "Save and exit" in a session a later death leaves the game without ending the patrol or the career.
3. A3-G1-21: damage to the aft torpedo room never wounds or kills anyone (`cat >= 1 && cat < 8`).
4. A3-G1-10: every second click of a fast pair is dropped (`WM_LBUTTONDBLCLK` sets only the synthetic key 6).
5. A3-G1-27 / A3-G1-28: the wounded badge can mostly not be awarded (the "was wounded" flag is wiped when the awards view is opened from the barracks; front-clasp holders are refused).

Also notable: A3-G1-36 (torpedo supply limits do nothing), A3-G1-35 (wrong coating price shown), A3-G1-09 (silent flotilla change on day 31), A3-G1-15 (wounded count drifts and feeds the "not enough crew" end state), A3-G1-20 (BalanceGive reads `g_CrewRanges[-1]`), A3-G1-17 (torpedo-hit morale key never matches).

| ID | Severity | Cat | Confidence | Where | Title |
|---|---|---|---|---|---|
| A3-G1-01 | wrong behaviour (career data) | B | confirmed | PageSaveInGame.cpp / PageFinal.cpp | After one "Save and exit" a later death does not end the patrol or the career |
| A3-G1-02 | wrong behaviour (display) | B | confirmed | PageLoadCareer.cpp | The war-over patrol is shown as a patrol in progress |
| A3-G1-03 | wrong behaviour (career data) | B | confirmed | PageCareerNew.cpp | "New career" resets rank, experience and emblem before the confirmation; experience is not restored |
| A3-G1-04 | wrong behaviour | B | confirmed (trigger: GWX data) | PageCareerMain.cpp | A changed start year takes the boat type from the previous year's flotilla list |
| A3-G1-05 | wrong behaviour (display) | B | confirmed | PagePatrolHist.cpp | The patrol report names the current rank for a past promotion |
| A3-G1-06 | nit | A | confirmed | PageCareerMenu.cpp | Month and year written into the day text |
| A3-G1-07 | nit | A | confirmed | PageTDC.cpp / PageCaptainLog.cpp | `m_salvo[i][-2]` store; uninitialised member copied |
| A3-G1-08 | wrong behaviour | B | confirmed | PageGameplaySettings.cpp | Escape on the realism page keeps the changes that "Back" discards |
| A3-G1-09 | wrong behaviour (career data) | B | confirmed | CareerUtils.cpp | Day 31 of a flotilla's last month: silent move to another (possibly wrong) flotilla |
| A3-G1-10 | wrong behaviour (input) | B | confirmed, checked again | Main.cpp / Window.cpp | The second click of a fast pair is never seen |
| A3-G1-11 | wrong behaviour (input) | B | mechanism confirmed | Main.cpp | Press and release in the same frame are lost |
| A3-G1-12 | wrong behaviour (minor) | B | plausible | CareerUtils.cpp | Shared flak station freed only one way round |
| A3-G1-13 | nit | B | confirmed | Game.cpp | Overlay toggle tests VK_CONTROL twice |
| A3-G1-14 | nit | A | confirmed | Main.cpp | Screen saver left off after a crash or `exit(0)` |
| A3-G1-15 | wrong behaviour (saved counter) | B | confirmed | PageBarracks.cpp | A healing wounded man lost with his compartment stays in the wounded count |
| A3-G1-16 | wrong behaviour | B | plausible | PageBarracks.cpp | "Needs rest" never tests low morale for petty officers and officers |
| A3-G1-17 | wrong behaviour | B | confirmed (GWX / OneAlex data) | game/gameinfo.cpp (feeds PageBarracks.cpp) | Morale gain per torpedo hit is always 0 (key name) |
| A3-G1-18 | nit (mod data) | A | confirmed | PageBarracks.cpp | Name pool of 121 pairs filled with up to 200 |
| A3-G1-19 | nit | A | confirmed | PageBarracks.cpp | ShowPoolList tests the wrong control |
| A3-G1-20 | wrong behaviour / corruption | A | confirmed (source and original asm) | PageBarracks.cpp | BalanceGive goes on with `cats[c] == -1`: `g_CrewRanges[-1]`, `counts[-1]--` |
| A3-G1-21 | wrong behaviour | B | confirmed, checked again | PageBarracks.cpp | Damage to the aft torpedo room never causes casualties |
| A3-G1-22 | wrong behaviour | B | confirmed (rare) | PageBarracks.cpp | Dive with the first free post in a destroyed compartment: prompt, watch officer stays |
| A3-G1-23 | wrong behaviour | B | confirmed | PageBarracks.cpp | "Hire" for an officer tries only posts 8, 9 and 0 |
| A3-G1-24 | nit (balance) | B | confirmed | PageBarracks.cpp | Recruit petty officers never get a qualification |
| A3-G1-25 | nit | B | confirmed | PageBarracks.cpp | DropCrew adds the source category's fatigue step |
| A3-G1-26 | nit | B | confirmed | PageBarracks.cpp | Wrong name line hidden while a recruit is dragged |
| A3-G1-27 | wrong behaviour | B | confirmed, checked again | PageBarracks.cpp | "Was wounded" wiped at the second showing: no wounded badge after "Awards" |
| A3-G1-28 | wrong behaviour | B | confirmed, checked again | PageBarracks.cpp | A front-clasp holder can never get the wounded badge |
| A3-G1-29 | wrong behaviour | B | plausible | PageBarracks.cpp | Double click with the bridge selected tests the slot as a category |
| A3-G1-30 | nit | B | confirmed | PageBarracks.cpp | Promotion mark cleared on the vacated record |
| A3-G1-31 | nit | A | confirmed | PageBarracks.cpp | Swaps store the target's category in the source record's id |
| A3-G1-32 | nit | A | confirmed | PageBarracks.cpp | Check-box widths uninitialised for text languages above 2 |
| A3-G1-33 | nit | B | confirmed | PageBarracks.cpp | Hammer slow-swing test can never be true |
| A3-G1-34 | nit | A/B | plausible | PageBarracks.cpp | `maxZ` carried into a zone without children |
| A3-G1-35 | wrong behaviour | B | confirmed, checked again | PageUboat.cpp | The coating price shown is not the price charged (indices swapped) |
| A3-G1-36 | wrong behaviour | B | confirmed | PageUboat.cpp | The base's torpedo stock is drawn again at every opening of the torpedo tab |
| A3-G1-37 | wrong behaviour (labels) | B | confirmed | PageUboat.cpp | Stock lines share text buffers by row and by torpedo type |
| A3-G1-38 | wrong behaviour (career data) | B | confirmed, checked again | PageUboat.cpp | Purchases made before the first patrol are reset when the career is loaded again |
| A3-G1-39 | wrong behaviour (career data) | B | confirmed | PageTorpedo.cpp | The torpedo loadout arranged and paid for in port is never restored from the career file |
| A3-G1-40 | wrong behaviour | B | confirmed | PageTorpedo.cpp | After a drag and drop the frame and info show another slot than a purchase loads |
| A3-G1-41 | wrong behaviour (display) | B | confirmed | PageUboat.cpp | Highlighted coating row taken from the emblem index |
| A3-G1-42 | wrong behaviour (cosmetic) | B | confirmed | PageUboat.cpp | Snorkel picture looked up in a group that does not exist |
| A3-G1-43 | corruption (career record) | A | confirmed, checked again | PageTorpedo.cpp | InitRoom stores the aft tubes at the tube number, over the fore reserve record |
| A3-G1-44 | leak | A | confirmed | PageUboat.cpp | ScanEmblems never closes its file search |
| A3-G1-45 | nit (mod data) | A | confirmed | PageUboat.cpp | `NbPct` unbounded; the fifth point reads the next row |
| A3-G1-46 | nit | B | plausible | PageLayout.cpp | HUD clock shifts the hour to local time but not the date |


## Findings: Career, save and station pages

### A3-G1-01: after "Save and exit" was clicked once, a later death does not end the patrol or the career (the "quit after save" flag is never cleared)

- Severity: wrong behaviour (career data: a lost boat is not recorded)
- Where: SH3/Pages/PageSaveInGame.cpp:394 and :400 (`CPageSaveInGame::Message`, SH3 0x00470310, buttons 0x1a010003 / 0x1a010004); SH3/Pages/PageFinal.cpp:231-235 (`CPageFinal::Message`, 0x00455480) and :509-510 (`ResetAlpha`, 0x00455f60).
- What is wrong: `CCareer::m_1da37c` ("quitting after the save") is set to true when the "Save and exit" slot of the in-game menu is *clicked* (before a name is typed or anything is saved) and is set to false only by a click on "Exit patrol" (0x1a010003). Nothing else writes it: the only references in the whole source tree are these two stores, the three reads in PageFinal.cpp and the declaration (game/gameinfo.h has only a PAD at +0x1da37c). The career object lives as long as the process (`new CGameSim` in the CGame constructor, Game.cpp:241; `new CGameInfo` in the scene constructor, game/scene.cpp:93), so the flag survives the return to the main menu and the load of a save. `CPageFinal::Message` (button 0x20000004) tests it first: `if (m_1da37c) { g_pGame->m_7a0 = 0x63000000; g_pGame->LeaveGame(); break; }`, which skips the whole patrol end (CheckDamageStatus, Log_n.cfg, UpdateRenownInPatrol, StartNewPatrol, the "Finished" mark of the career record, SaveCareer).
- Trigger: in a career, (a) use "Save and exit" once, come back later in the same session with "Load" and play on; or (b) click "Save and exit", change your mind and return to the game (slot "back", Escape) or use plain "Save" instead. Then the boat is destroyed (or any other automatic end state above 0x4d: `CPageGame::Action` posts command 0x1b when `m_1fea58 >= 0x4d`). The final page appears with the death title, its button carries the text 0xaf (ResetAlpha :509) and a click leaves to the main menu without ending the patrol. A normal return to port is not affected, because "Exit patrol" clears the flag on the way to the final page.
- Gameplay effect: the dead captain's career is not closed: no career summary, the patrol stays "in progress" with its saves and can be continued or restarted from port.
- Second defect at the same place (PageSaveInGame.cpp:450-454): in a career `SaveCareerGame(crew)` returns without saving when the player answers "no" to "overwrite?" (or when the save command fails), but `if (m_934 == 2) QuitGame();` runs all the same; the single-mission arm returns before it (`if (!AddName(0x7a6)) return ...`). "Save and exit" with a refused overwrite therefore goes on to the exit page without a save (the player can still return to the game from there).
- Visible to players: yes (category B: a death that was ignored is now recorded).
- Confidence: confirmed by reading (all writers and readers of the flag; the lifetime of the object; the path to the final page on death).
- BUG_AUDIT search: `1da37c`, `save-and-quit`, `Save and exit`, `QuitGame`, `SaveCareerGame` in BUG_AUDIT.md, GROUNDWORK.md, audit2/*.md: only the GW-SaveCareerGame save-count entry (100 saves) and the phantom-save entry; nothing on the flag.

### A3-G1-02: the load-career page shows the last patrol of a finished war as a patrol in progress (entry type 6 falls into the wrong arm)

- Severity: wrong behaviour (display)
- Where: SH3/Pages/PageLoadCareer.cpp:159 (`CPageLoadCareer::UpdateInfo`, SH3 0x00468c40), also :444 (selection handler in `Message`, 0x0046a400) and :629 (patrol-log button).
- What is wrong: the list entry types are 0 completed, 2 career end, 6 career end with the war over, 1 in progress, 3 save (`PatrolStatus`: `m_5c8 ? (m_5c9 != 0) * 4 + 2 : 0`). UpdateInfo sends everything that is `!= 0 && != 2` to the "in progress" arm, which reads `[PATROL nnn]` of Patrols_0.cfg (the record written when the patrol *started*). Type 6 is a completed patrol and belongs in the else arm, which even computes its status text (`m_5c9 ? 6 : 2`): that value can never be used there. The delete handler (:470 `!= 0 && != 2 && != 6`) and the load handler (:645 `if (e->m_10 == 6)`) do treat 6 as completed.
- Trigger: a career that reaches the end of the war (the patrol record gets "WarOver"); open "Load career" and select the last patrol's line.
- Gameplay effect: the summary of that patrol shows the start date as the end date, 0 ships sunk, tonnage 0.00, the renown of the patrol start and the current boat type; the awards and patrol-log buttons are switched off for it (`m_focusable = 0` at the end of that arm), and the medals of the line are not loaded (:444).
- Visible to players: yes (category B, display only).
- Confidence: confirmed by reading.
- BUG_AUDIT search: `UpdateInfo`, `WarOver`, `m_5c9`, `type 6`, `0x6bb`: SH3B-05..10 cover other parts of this page; nothing on type 6.

### A3-G1-03: "New career" resets the player's rank, experience and emblem before the confirmation; "No" leaves them reset, and "Continue" does not restore the experience

- Severity: wrong behaviour (career data, until the next patrol end)
- Where: SH3/Pages/PageCareerNew.cpp:72-81 (`CPageCareerNew::Message`, button 0x3000001); game/gameinfo.cpp:2326-2333 (`CGameInfo::LoadCareer`, `if (mode != 1)`), :3425 (`ReInitCareerFile` restores only the rank).
- What is wrong: the handler does `g_daysAtBase = ...; g_playerExperience = 0; g_PlayerRank = 10; strcpy(m_e0[0], "NULL");` and only then asks "this deletes the current career" (string 0x20). On "No" (or Escape) it leaves with the globals changed. "Continue career" then calls `LoadCareer(m_curPatrol, saves > 0 ? 3 : 1)`: mode 1 (the normal state in port: the patrol's start record exists, no save game yet) restores the rank, the emblem and the renown, but `g_playerExperience` only `if (mode != 1)`. The same gap exists without the click: `g_playerExperience` is a single global read from main.cfg at program start; switching to another player on "Page SetPlayerName" loads that player's rank (`ReInitCareerFile`) but not his experience, so a mode-1 "Continue" runs with the previous player's value.
- Trigger: with a career that has completed at least one patrol and is in port: Career, "New career", answer "No", then "Continue career". Or: two player profiles, switch from A to B and continue B's career in port.
- Gameplay effect: `g_playerExperience` gates the emblems on the U-boat page (PageUboat.cpp:1143-1145, :2023: none below `m_firstRankRenown`, only the flotilla emblem below `m_secondRankRenown`): after the trigger the emblem choices are gone (or, with another player's value, present too early) for this stay in port, and main.cfg `[PLAYER] Experience` is written as 0 (gameinfo.cpp:1160). The value is set again from the career record at the next patrol end (`UpdateRenownInPatrol`, gameinfo.cpp:1691).
- Visible to players: yes (category B: the emblem list).
- Confidence: confirmed by reading (the order in the handler, the `mode != 1` test, every store to `g_playerExperience`); the length of the effect (one stay in port) is read from gameinfo.cpp:1691, not traced further.
- BUG_AUDIT search: `PageCareerNew`, `g_playerExperience`, `PageSetPlayerName`, `0x3000001`: only the GetSavedFilesPerPatrol notes and SH3B-14/15 (folder list).

### A3-G1-04: changing the start year of a new career takes the boat type from the previous year's flotilla list

- Severity: wrong behaviour (a new career can start with the wrong boat type)
- Where: SH3/Pages/PageCareerMain.cpp:404-410 (`CPageCareerMain::Message`, SH3 0x0044fe50, case 0x64000009) against :484-486 (`ResetAlpha`, 0x00450510) and :80-93 (`UpdateSubType`, 0x0044ed30).
- What is wrong: the year list handler runs `m_yearIdx = p; m_list234->Clear(); m_flotSel = 0; UpdateSubType(); UpdateFlotillas(true); UpdateBase();`. UpdateSubType reads `m_flotList[m_flotSel]`, but `m_flotList` is rebuilt for the new year only by UpdateFlotillas, one line later. So the boat type and version (`g_CampaignMode`, `g_subVersion`) come from the first flotilla of the *old* year's list, looked up for the new year; when that flotilla has no entry for the new year the search falls off (`i == m_nbDate`, the read SH3A-22 mentions) and an unloaded `m_subs[]` entry is used. ResetAlpha has the right order (UpdateFlotillas, UpdateBase, UpdateSubType). Nothing runs UpdateSubType again unless the player clicks a flotilla.
- Trigger: the first flotilla of the two years' lists differs. With the GWX Flotilla.cfg in the repo the 1st Flotilla (index 0) has the years 1939-1944 only and the 1945 list starts with the 7th: select 1945 and press Start without clicking a flotilla: the type comes from `m_subs[6]` of the 1st Flotilla, which was never loaded; select 1945 and then 1940: the 1st Flotilla is shown selected but the type is the 7th's VIIB instead of the IID. The stock Flotilla.cfg is not in the repo; if its first flotilla exists in every start year, stock is not affected.
- Gameplay effect: the career starts with a boat that does not belong to the chosen flotilla and year (SetCampaignDate, InitBoat and the patrol record use `g_CampaignMode` / `g_subVersion`).
- Visible to players: yes (category B).
- Confidence: confirmed by reading (order of the calls); the trigger is confirmed for the GWX data, not for stock.
- BUG_AUDIT search: `UpdateSubType`, `PageCareerMain`, `m_yearIdx`: SH3A-22 (starting entry indexed by year offset; mentions that UpdateSubType can fall off its search) and SH3A-36 (8-entry tables). The call order is not described.

### A3-G1-05: the patrol report shows the current rank as the rank of a past promotion

- Severity: wrong behaviour (display)
- Where: SH3/Pages/PagePatrolHist.cpp:160-163 (`CPagePatrolHist::ShowPatrol`, SH3 0x00462500).
- What is wrong: for a patrol whose record has the "rank changed" flag (SPatrol +0x6dd0, set by `EvolvePlayerRank`, game/gameinfo.cpp:1794-1801) the page prints the line "promoted to" with `MenuStr(g_PlayerRank + 0xa0)`, the player's rank *now*. The rank reached in that patrol is stored in the same patrol's career record (`m_careers[career][index].m_rank`, written by EvolvePlayerRank :1804) and is not used.
- Trigger: a career with two promotions (rank 11, later 12); open the patrol history and select the patrol of the first promotion.
- Gameplay effect: the old patrol's report names the later rank.
- Visible to players: yes (category B, display only).
- Confidence: confirmed by reading.
- BUG_AUDIT search: `ShowPatrol`, `PagePatrolHist`, `6dd0`, `promot`: SH3B-11/12 (emblem path, label buffer) and SH3A-25 (crew promotions) only.

### A3-G1-06 (nit): the career menu writes the month and the year into the day text when it opens

- Severity: nit (visible for at most 0.1 s)
- Where: SH3/Pages/PageCareerMenu.cpp:151 and :158 (`CPageCareerMenu::ResetAlpha`).
- What is wrong: copy-paste: `if (m_month != g_startMonth) sprintf(m_dayText, "%d", m_month);` and `if (m_year != g_startYear) sprintf(m_dayText, "%d", m_year);` write to `m_dayText`; `m_monthText` / `m_yearText` were meant (the else arms use them). While the calendar animation is behind the career date the day field therefore shows the year and the month and year fields keep their old text, until `Action` rewrites all four texts on its first 0.1 s tick.
- Trigger: return to the career menu after days have passed (after a patrol, a transfer, a refit).
- Gameplay effect: a one-frame to 0.1 s wrong calendar.
- Visible to players: hardly (category A).
- Confidence: confirmed by reading.
- BUG_AUDIT search: `m_dayText`, `PageCareerMenu`: only SH3A-11 (29 February in `Action`).

### A3-G1-07 (nit): TDC page: a missing salvo key writes two bytes in front of the caption; the captain's log constructor copies an uninitialised member

- Severity: nit (no effect found)
- Where: SH3/Pages/PageTDC.cpp, `CPageTDC::LoadSalvos` (`m_salvo[i - 1][strlen(m_salvo[i - 1]) - 2] = 0;`); SH3/Pages/PageCaptainLog.cpp, constructor (`m_pages = m_10c = m_page;`).
- What is wrong: LoadSalvos cuts the trailing ", " without testing for an empty caption. When the boat's .cfg has no `[Salvo]` key i (or an empty one) the store goes to `m_salvo[i - 1][-2]`: for i = 1 the top byte of `m_auto` (always 0), for the other rows byte 30 of the previous caption (captions are at most 29 characters). Harmless with this layout, undefined by the rules of stage 3. The captain's-log constructor reads `m_page` before anything has set it; all three members are set later by SaveScrollOrigin / InitLogText.
- Trigger: a boat with fewer than 8 salvo definitions (LoadSalvos); always (constructor).
- Visible to players: no (category A).
- Confidence: confirmed by reading.
- BUG_AUDIT search: `LoadSalvos`, `m_salvo`: only the coverage lists and the note on the constructor's `m_salvo[8][0]`; `CPageCaptainLog` constructor: no entry.

### A3-G1-08: Escape on the realism page keeps the changes that "Back" discards (no question, nothing saved)

- Severity: wrong behaviour
- Where: SH3/Pages/PageGameplaySettings.cpp:55-65 and :74-77 (`CPageGameplaySettings::Message`); menubase/menucontrols.cpp:3438-3442 (`MenuPage::Action`, the Escape path).
- What is wrong: every click on a realism check box writes the live settings at once (`case 0xaaaa0005: GameplayC()->m_switch[id - 0x6e020001] = p;`), and the preset buttons do the same (`LoadDefaultSettings`). The page then has two exits of its own: "Back" (0x6e00001c) reverts with `LoadCurrentSettings()`, "OK" (0x6e000020) asks (string 0x947) and saves. The third exit is the generic one: the callers set `m_escPage` (PageCampaign.cpp: 0x18000000, PageSingleMission.cpp: 0x66000000), so Escape runs `Open(m_escPage, 0)` in `MenuPage::Action` without reverting, asking or saving. Nothing reloads the settings before a mission starts (the only other `LoadCurrentSettings` call is for multiplayer, PageGame.cpp:149).
- Trigger: in port open the patrol briefing, "Realism", change some options and press Escape instead of "Back" or "OK".
- Gameplay effect: the changed options are in force for the coming patrol (the briefing page shows the new percentage, renown is scaled with it) although the player neither confirmed nor saved them; they are not in the settings file, so the next program start has the old ones again, unless something else saves them first (the video settings' "apply" calls `SaveCurrentSettings`, PageVideosettings.cpp:141).
- Visible to players: yes (category B: Escape would discard like "Back").
- Confidence: confirmed by reading.
- BUG_AUDIT search: `PageGameplaySettings`, `LoadCurrentSettings`, `0x6e000000`, `realism`: only GB-02/03 (multiplayer presets) and UI-30 (settings read from a save).

## Findings: Game.cpp, Main.cpp, input, CareerUtils, CampaignUtils

### A3-G1-09: on day 31 of a flotilla's last month the boat is moved to another flotilla without the transfer message (and can get the wrong flotilla)

- Severity: wrong behaviour (career data: flotilla and home base)
- Where: SH3/Pages/CareerUtils.cpp:1216-1217 (`UpdateCareerAfterDays`, SH3 0x00442760, test `date < end`) against
  :1259-1261 (`UpdateCareerDate`, SH3 0x00442a80, test `date <= end`, then the call of UpdateCareerAfterDays);
  the stale `flot` local at :1255 used by the base loop :1308-1322.
- What is wrong: `end` is `(endYear*100 + endMonth)*100 + 31`. UpdateCareerDate treats the current flotilla as
  valid up to and including day 31 (`<=`) and takes its first branch, which only calls UpdateCareerAfterDays.
  That function builds `m_flotList` with `date < end`, so on day 31 the current flotilla is left out: `sel` is not
  found, `m_flotSel` keeps its old numeric index, and that index now names whatever flotilla stands there in the
  shortened list (or, when the slot is -1, index 0). No message 0x39 ("transferred to flotilla ...") is shown,
  because that is only in the else branch. The base loop that follows still uses the old flotilla (`flot` was
  read before the call), so it finds nothing to do; ten seconds later (or at the next call) the new flotilla is
  "valid", and only the base-moved message 0x2d appears.
- Trigger: the career date is the 31st of the month in which the player's flotilla ends, while
  UpdateCareerDate runs: at sea it runs every 10 s (game/gameinfo.cpp:5194), in port at "start patrol"
  (PageCampaign.cpp:251). With the Flotilla.cfg in the repo (OneAlex copy; flotillas 0, 1, 5 and 6 all end
  1944-08) this is 31 August 1944: the list of 8 becomes [904, 905, 906, 909].
- Effect: a boat of flotilla index 0 gets 904 (the same one the correct path picks on 1 September, but with no
  transfer message). A boat of flotilla index 1 (903, Lorient) gets `m_flotList[1]` = 905, whose base at that date
  is Penang, instead of 904 (the first available flotilla, which the else branch would have chosen the next day).
  Index 5 and 6 fall to index 0 (904). The new flotilla and base go into the patrol and career records
  (`StartNewPatrol` :1451-1452, :1524).
- Visible to players: yes, category B (flotilla / home base after the transfer date, a missing message).
- Confidence: confirmed by reading (code path); the concrete flotilla numbers come from the mod's Flotilla.cfg,
  the stock file was not read.
- Search: BUG_AUDIT / GROUNDWORK / audit2 for `UpdateCareerAfterDays`, `UpdateCareerDate`, `date < end`.
  SH3A-10 names the `<` / `<=` inconsistency in one sentence, only as a way to reach `exit(0)` or
  `m_flotSel = -1`. The silent switch to a wrong flotilla on day 31 is not described anywhere.

### A3-G1-10: the second click of a fast pair is never seen (WM_LBUTTONDBLCLK does not set the button key)

- Severity: wrong behaviour (input)
- Where: SH3/Window.cpp:9 (`CS_DBLCLKS` in the window class); SH3/Main.cpp:140-142 (`MainWndProc`, SH3 0x00401830:
  `WM_LBUTTONDBLCLK: SetKey(6, 1.0f)`, `WM_LBUTTONDOWN: SetKey(VK_LBUTTON, 1.0f)`); consumer
  menubase/menumanagers.cpp:152-172 (clicks come only from `keys[1]`).
- What is wrong: with CS_DBLCLKS Windows delivers the second press of a double click as WM_LBUTTONDBLCLK instead
  of WM_LBUTTONDOWN (sequence DOWN, UP, DBLCLK, UP). The handler stores it only in the synthetic slot 6;
  `keys[VK_LBUTTON]` stays 0. The menu input manager starts a click only when `keys[1] == 1.0f`, and the only
  reader of slot 6 is one check-box notification (menubase/menucontrols.cpp:2053). So the second press produces
  no click, no drag and no release event.
- Trigger: click the same control twice within the system double-click time (500 ms by default) without moving
  the mouse more than the double-click rectangle: "+" / "-" style buttons, dial clicks, list arrows, map zoom,
  time compression buttons. Every second click of a fast series is dropped.
- Effect: buttons seem to ignore every other fast click; the same holds for the 3D view code that reads
  `keys[VK_LBUTTON]`.
- Visible to players: yes, category B (UI responsiveness; no data effect).
- Confidence: confirmed by reading.
- Search: BUG_AUDIT / GROUNDWORK / audit2 for `DBLCLK`, `double click`, `SetKey`, `WM_LBUTTONDOWN`: only SH3A-31
  (media keys) mentions SetKey.

### A3-G1-11: a press and release that arrive in the same frame are lost (key state is sampled once per frame)

- Severity: wrong behaviour (input)
- Where: SH3/Main.cpp:157-162 (`DoFrame`, SH3 0x00401c10: `memcpy(prevKeys, keys)`, then the whole message queue
  is dispatched), :120-122 / :137-144 (`MainWndProc` writes `keys[]` directly on key and button messages);
  consumers compare `keys` with `prevKeys` or test the level once per frame (menubase/menumanagers.cpp:152,
  Game.cpp:1415, Main.cpp:296).
- What is wrong: `keys[]` holds only the state after the last message of the frame. When WM_LBUTTONDOWN and
  WM_LBUTTONUP (or WM_KEYDOWN and WM_KEYUP) are both in the queue when DoFrame pumps it, the slot goes 1 and back
  to 0 before anything reads it, and `prevKeys` is also 0: the click or key press never happened for the game.
  Nothing latches a press for the frame (the wheel and the double click are latched, input.cpp:184-192).
- Trigger: a frame longer than the press. DoFrame itself allows frames up to 1/6 s and longer (the dt clamp at
  :171); such frames are normal at high time compression and during loading hitches. A normal click lasts
  60-120 ms.
- Effect: at low frame rates clicks and key presses are dropped at random (for example when trying to lower the
  time compression), the player has to hold the button down.
- Visible to players: yes, category B (UI responsiveness; no data effect).
- Confidence: mechanism confirmed by reading; how often it happens depends on the frame time (plausible). The
  keyboard command path in sh3commands was not traced, only the mouse path and the three sites named above.
- Search: BUG_AUDIT / GROUNDWORK / audit2 for `same frame`, `one frame`, `lost click`, `prevKeys`, `DoFrame`:
  nothing on input loss.

### A3-G1-12: CheckEquipmentCrewSlot frees the shared flak station only one way round (mounts 5 and 6 copy the test of mounts 3 and 2)

- Severity: wrong behaviour (minor)
- Where: SH3/Pages/CareerUtils.cpp:184-193 (`CheckEquipmentCrewSlot`, SH3 0x0043e050, cases 4 and 5 of the
  `gun == -1` switch) against :169-178 (cases 1 and 2).
- What is wrong: station 0x1a serves mounts 2 and 6, station 0x1b mounts 3 and 5. When mount 2 is emptied the
  test is `m_equip[2] == -1 && m_equip[6] < 0` (own mount empty, twin empty or not present). When mount 6 is
  emptied the same expression is used unchanged, so now the twin (mount 2) must be exactly -1; a twin that the
  tower does not have (-100) keeps the station. Cases 2 / 4 (mounts 3 / 5) repeat this. The mirrored tests
  `m_equip[6] == -1 && m_equip[2] < 0` and `m_equip[5] == -1 && m_equip[3] < 0` were meant.
- Trigger: a conning tower that has S02 / S03 but no A01 / A02, with S02 or S03 empty. In Basic.cfg this is
  CONING_TYPE8 (VIIC/4: S01, S02, S03 only). The function runs at career load and at boat setup
  (game/gameinfo.cpp:2390, :2567; CampaignUtils.cpp:643).
- Effect: the gun-crew station of a flak mount without a gun stays available in the crew layout
  (`m_compCrew` keeps the qualification instead of -1).
- Visible to players: yes but small, category B (a crew station for a missing gun).
- Confidence: code confirmed by reading; reaching it needs an empty S02 / S03 mount on that tower (plausible).
  PageUboat.cpp:795-815 has its own variant of these tests (both mounts must be -1); that file is outside
  this slice.
- Search: BUG_AUDIT / GROUNDWORK / audit2 for `CheckEquipmentCrewSlot`: no entry.

### A3-G1-13 (nit): the HUD toggle tests VK_CONTROL twice

- Severity: nit
- Where: SH3/Game.cpp:1415-1416 (`CGame::Action`, SH3 0x004040f0).
- What is wrong: `keys[VK_DECIMAL] > prevKeys[VK_DECIMAL] && keys[VK_CONTROL] == 0.0f && keys[VK_CONTROL] == 0.0f`.
  The second test repeats the first; another modifier (Shift or Alt) was presumably meant. The flag it toggles,
  `g_b5449a8_y9`, hides the gun sights and station overlays (Menu/GunSight.cpp:142, PageLayout.cpp:539, ...).
- Trigger / effect: keypad "." with Shift or Alt held still toggles the overlays.
- Visible to players: hardly; category B if changed.
- Confidence: confirmed by reading.
- Search: `VK_DECIMAL`, `g_b5449a8`: no entry.

### A3-G1-14 (nit): the screen saver is switched off for the whole system and switched back only on a clean exit

- Severity: nit
- Where: SH3/Main.cpp:197-198 and :321 (`WinMain`, SH3 0x00401e90).
- What is wrong: `SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, FALSE, ...)` changes the system setting, not a
  per-process one; the saved value is restored only at the end of WinMain. Every exit that does not return
  through WinMain leaves the screen saver off for the Windows session: a crash, and the game's own `exit(0)`
  calls (CareerUtils.cpp:1229, :1289; SH3A-10, SH3B-21).
- Visible to players: outside the game only; category A.
- Confidence: confirmed by reading.
- Search: `SCREENSAVE`, `screen saver`: only KRN-70 mentions a screen saver, for device loss.

## Findings: PageBarracks.cpp, lines 1-4000

### A3-G1-15: a wounded man who is healing is not taken off the wounded counter when he is lost with his compartment

- Severity: wrong behaviour (a career/save counter drifts; can end the patrol early)
- Where: SH3/Pages/PageBarracks.cpp:3561-3572, `CPageBarracks::RefreshCrewIfDue` (SH3 0x0041da30). The same test is written out in `RefreshAll` :6197-6222 (0x00429850) and for officer 11 in `UpdateCompartment` :6593-6599 (0x0042a770).
- What is wrong: the function decides "was he wounded?" from the hit points, not from `kind`:
  `if (m_a0 > 0) RefreshCrew(i); else if (m_a0 == 0) { g_5fd30c = --m_28; RefreshCrew(i); }`.
  A man is wounded (`kind = 1`, `m_28++`) when `m_a0` reaches (-1, 0] (`TickRecovery` :5567-5580), so `m_a0 == 0` is right only as long as he has not healed at all. `TickCategory` :6973-6996 (quarters 6/7 with a medic) adds 1 hit point per tick to every `kind == 1` man and makes him fit (`--m_28`) only at the full value. Between the first tick and the last he is `kind == 1` with `m_a0 >= 1`: still counted in `m_28`. If he is then lost through RefreshCrewIfDue, the `m_a0 > 0` branch runs: `m_2c` (lost) goes up, `m_28` (wounded) does not go down. He is counted twice from then on.
  (The reverse case: with fractional hit points, e.g. the medal bonus of SH3A-54, a wounded man with `m_a0` in (-1, 0) matches neither branch and survives the loss of his compartment.)
- Trigger: a crew member is wounded, lies in the bow or stern quarters with a medic (qualification 7) there and has had at least one healing tick; before he is fully fit, the compartment he is in reaches damage or flooding 0.99 (`UpdateCompartment` :6573-6575 calls RefreshCrewIfDue for everybody in it), or the whole crew is lost (`RefreshAll`).
- Gameplay effect: `m_28` / `g_5fd30c` stay one too high per such man for the rest of the patrol; the value is part of the page's saved state (`Serialize` :6735), so it survives save/load. Consumers: (1) `game/gameinfo.cpp:5211-5214`: `crew total - lost - wounded < minimum` sets end state 0x52, so the double count can end a patrol with heavy losses although enough fit crew is left; (2) `Action` :11349/:11363 repeats the "wounded crew" message while `m_28 != 0`, also when nobody is wounded any more.
- Visible to players: yes, in a rare situation (category B by the project's rule, since the end-state test changes; the fix itself is "test kind == 1").
- Confidence: confirmed by reading (counter path); the 0x52 consequence is read from gameinfo.cpp, not traced to a run.
- BUG_AUDIT search: `RefreshCrewIfDue` (only SH3A-39's "0x6d" addendum, line 1217), `wounded count`, `g_5fd30c`, `TickRecovery`, `m_28` in BUG_AUDIT.md, GROUNDWORK.md, audit2/*.md: no entry on this. SH3A-54 covers only the `==` healing test, SH3A-40 the fractional hit points in RecoverCrew.

### A3-G1-16: the "needs rest" mark never tests low morale for petty officers and officers (threshold formula)

- Severity: wrong behaviour
- Where: SH3/Pages/PageBarracks.cpp:2911-2937 (line 2926), `CPageBarracks::UpdateRestMark` (SH3 0x0041bea0); called from `GetSkill` for every fit man of a category.
- What is wrong: the mark is set when `m_50 (morale) <= t || m_54 (fatigue) >= FatigueMax * 0.9`, with `t = (MoraleMax - MoraleMin) * 1.1`. The fatigue side is "within 10 % of the maximum"; the morale side should be "within 10 % of the minimum" (`MoraleMin * 1.1`, or min + 10 % of the range), but the code multiplies the *width* of the range. Morale is clamped to [MoraleMin, MoraleMax] (`Train` :1669-1680), so the test can only be true when `(max - min) * 1.1 >= min`.
- Trigger / data: Basic.cfg [CREW_n] (GWX and OneAlex copies in the repo, same values as stock as far as I know): seamen 0.30/0.60 give t = 0.33 (works, by coincidence equal to min * 1.1); petty officers 0.40/0.70 give t = 0.33 < 0.40; officers 0.50/0.80 give t = 0.33 < 0.50. For grades 3..8 the morale test is never true.
- Gameplay effect: a petty officer or officer whose morale is on the floor (after wounded/dead crew) gets no rest mark (the exclamation icon, `m_138c` / `m_22b8`) and no `m_ac` flag; `FindBusy` (:1998) uses `m_ac` to pick whom a rotation replaces first, so those men are not rotated out for morale. Seamen are marked.
- Visible to players: yes (category B).
- Confidence: plausible (the code is as described; the intended formula is inferred from the symmetry with the fatigue test and from the result with the shipped values).
- BUG_AUDIT search: `UpdateRestMark`, `rest mark`, `needs rest`, `MoraleMin`, `1.1f`: no hits.

### A3-G1-17: the morale gain per torpedo hit is always 0: the loader reads "TorpedoImpact", Basic.cfg has "TorpedoHit" (outside SH3/, feeds Train)

- Severity: wrong behaviour
- Where: game/gameinfo.cpp:4118 (`g_crewTorpedoImpact[i] = ...GetPrivateProfileFloat(subkey, "TorpedoImpact", 0)`, the [CREW_%d] loader); consumer SH3/Pages/PageBarracks.cpp:1664-1665, `CPageBarracks::Train` (`if (c > m_2624) r->m_50 += (c - m_2624) * g_56f2d4[r->grade]`).
- What is wrong: the key name in the data is `TorpedoHit=0.05` (GWX/data/Cfg/Basic.cfg lines 179 ff., nine [CREW_n] sections; the OneAlex copy too; no .cfg in the repo contains "TorpedoImpact" except EventCamera.cfg). The read therefore returns the default 0 for every grade, and the fourth morale term of Train adds nothing. The neighbouring key "SunkShips" matches and works.
- Trigger: every torpedo hit in every patrol.
- Gameplay effect: the crew's morale never rises on a torpedo hit although the data file defines +0.05 per hit; only sinkings raise it. Side effect: SH3A-45 (m_2624 never initialised) has no effect while the factor is 0, and would start to matter if this were fixed.
- Visible to players: yes (category B; a fix must read the data's key, which changes crew morale in every patrol).
- Confidence: confirmed by reading (code and the two Basic.cfg copies in the repo; the stock 1.4b Basic.cfg is not in the repo, I assume it has the same key as GWX's).
- BUG_AUDIT search: `TorpedoImpact`, `TorpedoHit` in docs/: only docs/mechanics/crew-barracks.md (names the table, not the mismatch) and camera.md; nothing in docs/stability.
- Note: outside the slice (game/ directory); found while checking Train's tables.

### A3-G1-18 (nit): FillNamePool holds 121 (head, texture) pairs; the head tables allow 200 (mod data): the pool is scrambled

- Severity: nit / wrong behaviour with modded crew heads (no write outside the structure)
- Where: SH3/Pages/PageBarracks.cpp:227-238 `FillNamePool` (SH3 0x00412ae0); callers `BuildNamePool` :257-292 (0x00412bd0) and `PickCrewName` :4087-4089.
- What is wrong: `SCrewNamePool` is `first[121], last[121], n`. FillNamePool writes one entry per (head folder, head texture) pair of the career's head set (`SHeadSet`, game/gameinfo.h:306: up to 20 folders x 10 textures = 200 pairs; SIM-218 bounds the loader to exactly these 20 x 10) with no test against 121. At the 122nd pair `first[121]` is `last[0]` and `last[121]` is `n` itself: the count is replaced by the texture index and restarts at a small value, so the earlier pairs are overwritten. The writes stay inside the structure (two readers of this audit traced it; the first reading as a stack overflow was corrected).
- Trigger: data/Crew/Head/OFF or /POS with more than 121 textures in total (e.g. 13 head folders with 10 skins each). The GWX and OneAlex data in the repo have 3 and 5 pairs, so this needs a large crew-skin mod.
- Gameplay effect: the recruit generator then draws from a short, partly wrong list of (head, texture) pairs: repeated faces, pairs that do not exist.
- Visible to players: only with such a mod (category A: bound the fill at 121).
- Confidence: confirmed by reading (the missing bound and where the 122nd write lands); the trigger is data not seen in a mod.
- BUG_AUDIT search: `FillNamePool`, `BuildNamePool`, `SCrewNamePool`, `name pool`, `[121]`: no hits; SIM-218 covers only LoadCrewHeads' own tables.

### A3-G1-19 (nit): ShowPoolList tests the wrong control for "no specialisation"

- Severity: nit (no visible effect found)
- Where: SH3/Pages/PageBarracks.cpp:1314-1329 (line 1322), `CPageBarracks::ShowPoolList` (SH3 0x004178e0).
- What is wrong: `m_9dc[i]->m_current` gets the specialisation frame or -1, then `if (m_95c[i]->m_current == -1) m_9dc[i]->m_state = 0;` tests the uniform icon `m_95c[i]`, which was set to `mode` (0 or 2) two lines above and is never -1. The sibling code (`UpdateSlider` :1284/:1298, `ShowPoolRange` :3484/:3493) tests `m_9dc[k]->m_current`. So a petty officer without a specialisation keeps his specialisation icon "shown" with frame -1.
- Trigger: scroll the petty officer pool list down (PoolPageDown / the page-up path :5403) with an unqualified petty officer in view.
- Gameplay effect: none seen: `MenuStatBmpArray::Draw` (menubase/menucontrols.cpp:1165) skips frame -1. Only the control's state differs (it may take the mouse where the siblings do not).
- Visible to players: no (category A).
- Confidence: confirmed by reading.
- BUG_AUDIT search: `ShowPoolList`, `m_9dc`: only the SH3A-47 bounds entry.

## Findings: PageBarracks.cpp, lines 4000-8000

### A3-G1-20: BalanceGive keeps scanning with `cats[c] == -1` after it has emptied a source category

- Severity: wrong behaviour / corruption (crew placement, one stack int of the caller); latent crash in a relinked build
- Where: SH3/Pages/PageBarracks.cpp:5914 (loop bound), 5925-5926 and 5946-5947 (`cats[c] = -1`), 5924 / 5945 (`counts[cats[c]]--`); `CPageBarracks::BalanceGive` (SH3 0x00428b00), both arms (`low` and `!low`).
- What is wrong: inside `for (i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++)` a successful move does
  `counts[cats[c]]--; ... if (counts[cats[c]] == 0) cats[c] = -1;` and then only `break`s out of the target loop (k). The record
  loop goes on, and its bound is re-read through `cats[c]`, now -1: `i < g_CrewRanges[-1].last`. The original asm confirms the
  reload (loop tail at +0x35f: `mov ecx,[esp+14h]; mov esi,[ecx]; ... cmp eax,[esi*8+0x56e724]`), i.e. it reads 0x56e71c =
  `g_CrewRanges2[11].last` (gameinfo.cpp:6080-6081, the table right in front of `g_CrewRanges`; BUG_AUDIT SH3A-49 already
  names this neighbour). `g_CrewRanges2` is all 0 until `ArrangeCrewForSide` runs (CampaignUtils.cpp:197-227, only caller
  PageUboat.cpp:2743: buying a boat of another type); from then on `[11].last = 107 + DC quota` (115..119) for the rest of the
  process.
  - Table still 0 (no boat change in this session): `i < 0` is false, the loop ends. Harmless by luck.
  - After a boat change in the same session: the loop continues from the emptied category's record up to the end of the
    damage-control range, over the records of every category that lies behind it (quarters 7, aft torpedo room 8, the DC
    team 11, ...), whether or not they are sources of this watch plan. Each fit, rested seaman (or petty officer in the
    `!low` arm) found there is moved to a target with `MoveCrew`, and the bookkeeping is done with index -1:
    `counts[-1]--` (the int below `counts[12]` in the caller's frame: ClickCategory 7600-7602, Message 8873 / 9129,
    9848-9850, 11154) and `counts[target]++` with no decrement for the category the man really left. Later limit tests
    (`counts[cat] < g_CrewLimits[...]` in MoveCrew) and the `counts[cats[c]] == 0` tests then work on wrong numbers.
- Trigger: in port change to another boat type (U-boat page), start the patrol without restarting the game; at sea use a
  station check box or a watch-plan button (ClickCategory 7634-7635, Message 8883-8884 / 9152..9272, 9854-9855, 11460-11461)
  when the move empties a source category, e.g. the last two or three men resting in quarters 6 are sent to man the
  bridge / flak (targets 0, 9, 10 take men regardless of the skill level).
- Gameplay effect: men are pulled out of compartments that were not part of the order (aft torpedo room, damage control
  team, the second quarters ahead of its turn); one int of the caller's locals is decremented per extra move. In a build
  where something else precedes `g_CrewRanges` the bound is arbitrary (a large value walks `g_Crew[]` far past record 120).
- Visible to players: hardly as such (crew ends up somewhere else than ordered). Fix = `break` out of the record loop (or
  test `cats[c] == -1` in it): category A (the intended loop end; no case that works today changes).
- Confidence: confirmed by reading (source and original asm); the frequency depends on the boat change in the same session.
- Search done: BUG_AUDIT / GROUNDWORK / audit2 for `BalanceGive`, `cats[c] = -1`, `g_CrewRanges[-1]`, `Ranges2[11]`: only
  SH3A-41 (BalanceTake's `cats[k]`) and SH3A-49 (MoveToCategory(-1) from DistributeRecruits) are listed; BUG_AUDIT line 1337
  says of lines 5887-11741 "nothing new was found".

### A3-G1-21: Damage to the aft torpedo room (category 8) never causes casualties

- Severity: wrong behaviour
- Where: SH3/Pages/PageBarracks.cpp:6619-6624, `CPageBarracks::UpdateCompartment` (SH3 0x0042a770).
- What is wrong: the casualty branch is
  `if (cat >= 1 && cat < 8 || cat == 11) RecoverCrew(rise * m_enclosedComp * cap, cat); else if (cat == 0 || cat == 10 && open2) ...; else if (cat == 10 || cat == 9) ...;`
  Category 8 (aft torpedo room; exists on the VII and IX classes, `g_crewSlotPosDefault` gives it 6 / 8 slots, gameinfo.cpp:6055-6058)
  matches none of the three arms, so a rise of its damage calls no `RecoverCrew`. Category 11 in the first arm can never arrive
  (no zone type maps to 11: gameinfo.cpp:509-523 maps zones 24,25,29,30,31,32,36,37,42,43,44 to 6,7,3,4,0,2,5,8,1,9,10),
  which suggests the range was meant to cover 1..8. Only the "destroyed / flooded" block above (6577-6606) removes the crew there.
- Trigger: any hit that damages the aft torpedo room of a type VII or IX boat without destroying it (depth charges astern: common).
- Gameplay effect: the men (and the officer of post 10) in the aft torpedo room are never wounded or killed by compartment
  damage below 0.99, while every other enclosed compartment loses `rise * EnclosedComp * capacity` hits.
- Visible to players: yes, category B (casualties appear where there were none).
- Confidence: confirmed by reading (the function is a byte match); the intent (an off-by-one for `<= 8`) is plausible.
- Search done: BUG_AUDIT / GROUNDWORK / audit2 for `UpdateCompartment`, `casualt`, `cat < 8`, `category 8`, `stern torpedo`:
  only SH3A-38/39/40 (RecoverCrew list, the 0x6d start, the endless loop) and SH3A-60 (NULL boat). docs/mechanics/crew-barracks.md:150
  describes "the closed compartments (1..7, 11)" without noting the gap.

### A3-G1-22: Diving with the first free officer post in a destroyed compartment: prompt, and the watch officer stays on the bridge

- Severity: wrong behaviour
- Where: SH3/Pages/PageBarracks.cpp:7113-7122 `CPageBarracks::DistributeSailors` (SH3 0x0042d350); 5830-5837 `FillOfficer`
  (SH3 0x00428710); the refusal in `AssignOfficer` 5762-5766 (SH3 0x00428370).
- What is wrong: DistributeSailors takes the first *empty* post of `{8, 9, 7, 10, 2, 3, 4, 6, 5, 11, 12}`, calls
  `FillOfficer(0, k)` and `break`s. FillOfficer calls `AssignOfficer(0, k, 0)` (not quiet), which shows message 0x1a0 and
  returns without moving when `m_38[MapRankIndex(k)] >= 0.99` (compartment destroyed); FillOfficer does not notice
  (AssignOfficer is void), runs `AddFatigue(k, ..)` on the empty record, `UpdateOfficer(k)` and returns true. The caller then
  hides the empty-post frames `m_1d38[0]` and `m_1d38[k]` although post k is still empty, and never tries the next post.
  A destroyed compartment is exactly where a post is empty (UpdateCompartment 6577-6587 removes its officer), and posts 8 / 9
  (the quarters) head the list. Same pattern as SH3A-51 (FillSecondOfficer), other function.
  Also in FillOfficer 5834: `GetSkill(k, &m_74[k])` drops the returned level, so `career->m_30[k]` (the level the simulation
  reads) is not updated for the officer's new compartment as every other mover does (`m_30[k] = GetSkill(...)`).
- Trigger: a quarters compartment (or another one whose post is the first free in the list) is destroyed and its post is
  empty; every dive afterwards (UpdateWatch 10271, 11190).
- Gameplay effect: the "compartment destroyed" prompt pops up at each dive, the watch officer stays at post 0 while
  submerged (no rest; he is still the bridge officer), the empty-post frame of post k disappears.
- Visible to players: yes (prompt, officer position); fix = skip posts of destroyed compartments, category B (small).
- Confidence: confirmed by reading (path); rare in play (needs a destroyed compartment on a surviving boat).
- Search done: `DistributeSailors`, `FillOfficer`, `AssignOfficer`, `0x1a0` in BUG_AUDIT / GROUNDWORK / audit2: only SH3A-51
  (FillSecondOfficer) and SH3A-48 (FillOfficer's dead "Officer already set" test).

### A3-G1-23: The "Hire" button / double click for an officer candidate only tries posts 8, 9 and 0

- Severity: wrong behaviour (UI cannot do what it shows)
- Where: SH3/Pages/PageBarracks.cpp:6826-6841, `CPageBarracks::HireFromPoolAsk` (SH3 0x0042c770), `officer == true`;
  callers Message 8759 (double click) and 9404 (button 0x6700002a).
- What is wrong: the "first free post" search is `if (m_1358[8] free) k = 8; else if (m_1358[9] free) k = 9; else { i = 0; do { if (i >= 11 || m_1358[i]->m_state) break; k = i; i++; } while (i != 1); }`:
  the loop body runs for i = 0 only (the `i >= 11` bound shows a loop over all posts was meant). With posts 8, 9 and 0
  occupied k stays -1 and the function returns at 6837-6841 with no message, although posts 2..7, 10 are free and the
  officer count is below NrMaxOff.
- Trigger: in the port barracks, with officers at the bridge post and in both quarters (a usual layout), select an officer
  candidate and press Hire (or double-click him).
- Gameplay effect: nothing happens and nothing is said; the player has to drag the candidate onto a post.
- Visible to players: yes, category B (the button starts to work).
- Confidence: confirmed by reading (byte-matched function); that a full loop was intended is plausible.
- Search done: `HireFromPoolAsk` in BUG_AUDIT / audit2: only SH3A-55 (free hiring) and SH3A-46/47 (indices).

### A3-G1-24: Recruit petty officers of the top grade never get the qualification the generator prepares

- Severity: wrong behaviour (nit; game balance)
- Where: SH3/Pages/PageBarracks.cpp:4250-4259 and 4287-4296, `CPageBarracks::ShowCrewPage` (SH3 0x0041ed70), first sailor
  list (grade 5).
- What is wrong: `fb = (float)(8.5 * BK_RND());` draws a qualification index, then `f[i].m_24 = (int)BK_RND();` sets the
  qualification count from a uniform [0, 1) value with no multiplier: always 0. `if (f[i].m_24) { m_18 = (int)fb; ... }` is
  dead; GenerateCrew (line 213-216) copies `count = 0`. The original asm shows the same (third draw: `fild; fmul [2^-32]; call _ftol`
  with no second factor, then `je`), so it is not a reconstruction slip.
- Trigger: every recruit pool (each visit of the barracks in port).
- Gameplay effect: no petty officer in the recruit pool ever has a qualification; two random draws per grade-5 recruit are wasted.
- Visible to players: yes if fixed (qualified petty officers for hire), category B. Changing the draw count is not an issue
  (the pool is not replay-relevant), but the fix needs a decision on the intended chance.
- Confidence: confirmed by reading for the fact; plausible for the intent.
- Search done: `ShowCrewPage`, `PickFigureName`, `MatchFigureName`, `GenerateCrew`, `m_24` in BUG_AUDIT / GROUNDWORK / audit2: no entry.

### A3-G1-25: DropCrew adds the fatigue step of the source category, also when the man goes to the quarters

- Severity: nit (wrong variable, tiny effect with stock values)
- Where: SH3/Pages/PageBarracks.cpp:7255, `CPageBarracks::DropCrew` (SH3 0x0042d6e0).
- What is wrong: `AddFatigue(dst, *srcCat)`. Every other mover passes the category the man moves *into* and skips the
  quarters (`if (cat != 6 && cat != 7) AddFatigue(slot, cat)`: MoveToCategory 5718, MoveToOfficer 5748, MoveCrew 1933,
  PlaceSpecialists 6165, FillOfficer 5833). AddFatigue adds `g_56ef10[j].v[0]` ([FATIGUE_COEF] RegularFactor<j>0).
- Trigger: at sea, select a station check box and double-click a crew member (Message 9102), or double-click a wounded man
  (9047, moved to quarters 6).
- Gameplay effect: a man sent from a station to the quarters gets the station's step (0.001 in Basic.cfg), a man taken out
  of the quarters gets the quarters' value (no RegularFactor key: 0) instead of the target's. Unnoticeable with stock data.
- Visible to players: no in practice; category B by the rules (fatigue values change).
- Confidence: confirmed by reading (the inconsistency); intent plausible.
- Search done: `DropCrew`, `AddFatigue` in BUG_AUDIT / GROUNDWORK / audit2: only the H.sie record-move note (GROUNDWORK 2.5).

### A3-G1-26: Dragging a pool recruit hides the name line `row - m_1330[1]` instead of the row's own line

- Severity: nit (cosmetic)
- Where: SH3/Pages/PageBarracks.cpp:7954-7957, `CPageBarracks::Message` case 0xaaaa001e, arm `0x27300001 + k`.
- What is wrong: k is the visible row (0..11) and the three name lines `m_5e0[i]` / `m_5ec[i]` show the entries
  `m_1330[list] + i` (UpdateSlider 1262-1300), i.e. line i belongs to row i. The code hides line `k - m_1330[1]`: a scroll
  origin subtracted from a row index, and always list 1's origin, also when the seaman list (2) is shown.
- Trigger: scroll the petty officer list (origin 1..), switch or stay, and start dragging one of the first rows.
- Gameplay effect: the wrong name / grade line (or none) disappears during the drag.
- Visible to players: cosmetic only; category B (display).
- Confidence: confirmed by reading; low value.
- Search done: `m_5e0`, `0xaaaa001e`, "Barracks UI quirks" (SH3A-48) in BUG_AUDIT: not listed.

## Findings: PageBarracks.cpp, lines 8000-11945

### A3-G1-27: the "was wounded" flag is wiped the second time the port barracks page is shown: the wounded badge cannot be awarded after the "Awards" button

- Severity: wrong behaviour
- Where: PageBarracks.cpp:9763 (`CPageBarracks::ResetCrewState`, SH3 0x00435300), called from `ResetAlpha` :10947
  (0x00439860) on every showing of the page in port; second caller of ResetAlpha: the "Awards" button 0x6700002c,
  `Message` :9503-9516; consumer: the medal drop :8183 (`k != 6 || g_Crew[idx].m_5c`).
- What: ResetCrewState does `crew[i].m_5c = crew[i].kind == 1; crew[i].kind = 0;` for every living man. The first
  call after a patrol turns "wounded" (kind 1) into m_5c = true, kind 0. Every later call computes m_5c from the
  kind it has just cleared, so m_5c becomes false for everyone. ResetAlpha runs ResetCrewState each time the page is
  shown in port (MenuPage::Back -> p->ResetAlpha(), menucontrols.cpp:1071) and once more when the "Awards" button
  toggles the qualification view (:9515 calls ResetAlpha() directly).
- Trigger: return from a patrol with a wounded man and a wounded badge to award (CountCrewQualifications,
  CareerUtils.cpp:699/735, sets m_5c and quals[8] while kind is still 1). Open the barracks from the career menu
  (first ResetCrewState: m_5c true), press "Awards" (second ResetCrewState: m_5c false). The man is still
  highlighted for the badge (PB_HIGHLIGHT reads quals[8]), but the drop is refused with message 0x6e0. The same
  happens when the awards view is entered through the logs page (PageLogs.cpp:85) after the barracks were visited
  once, or when "Awards" is toggled off and on.
- Effect: the wounded badge (and its fatigue-cap effect, list[12] == 8) can only be given in the very first showing
  of the page after a patrol, which is the awards view only when the player goes there through the logs page first.
- Visible to players: yes, category B (awards that were refused become possible).
- Confidence: confirmed by reading (both ResetAlpha callers and the m_5c writers traced: CareerUtils 699/735,
  PageBarracks 9763/9827/9835 are all of them).
- Search: BUG_AUDIT.md / GROUNDWORK.md / audit2 for `m_5c`, `WasWounded`, `wound`, `0x6e0`, `ResetCrewState`:
  SH3A-50/54/58 name ResetCrewState (deleted men, m_a0 reset "whenever the page opens in port", grade index), none
  the m_5c line.

### A3-G1-28: a man who holds the front clasp can never receive the wounded badge (the two medal-slot tests are applied to every medal)

- Severity: wrong behaviour
- Where: PageBarracks.cpp:8136 and :8217, medal drop in `CPageBarracks::Message` (SH3 0x0042f3e0).
- What: the "does he hold it already" test is `list[k + 4] != k && list[k + 6] != k + 2`. The first half is the
  slot of medals 0..3, the second the slot of medals 4..6, but both are evaluated for every k. For k == 6 the first
  half reads `list[10] != 6`, and `list[10] == 6` is exactly the front clasp (medal 4). (For the other k the cross
  term is harmless: list[8] / list[9] are never written, and list[6] == 2 / list[7] == 3 imply the lower cross.)
- Trigger: a crew member who already has the front clasp is wounded, a wounded badge is available; drag the badge
  onto him. CountNewSkill (CareerUtils.cpp:653, `list[4 + idx] == idx` with idx 8) counted him as eligible and set
  quals[8], so he is highlighted; the drop falls into the else-if of :8217 and shows 0x6e4 ("already has").
- Effect: the badge cannot be given to him; the budget counted for him stays unused.
- Visible to players: yes, category B.
- Confidence: confirmed by reading.
- Search: `list[k + 4]`, `list[10]`, `k + 6`, `0x6e4`, "already has", "medal": only SH3A-57 (eligibility flag
  cleared wrongly) and SH3A-54 (hit point bonus) concern the medal drop; neither names this test.

### A3-G1-29: double-clicking a crew member with the bridge selected tests the slot index as a category

- Severity: wrong behaviour
- Where: PageBarracks.cpp:9068-9077, case 0xaaaa001f of `Message` (crew member arm; k = a - 0x27700001 is the crew
  slot 0..107). Sibling with the right variable: :8851-8863 (case 0xaaaa0021, where k is the source category).
- What: `if (m_261c == 0) { if (k == 9) { if (CountCategory(k) > 1) break; } else if (k == 10) { ... } else if
  (CountCategory(9) != 0 || CountCategory(10) != 0) break; }` is the category version's gun rule pasted into the arm
  where k is a slot. Slots 9 and 10 are records 22 and 23 (flak men); every other man, the gun crews included, takes
  the last branch.
- Trigger: surfaced, a deck gun or flak manned, the bridge check box ticked, double-click any crew member to send
  him to the bridge.
- Effect: nothing happens and no message is shown while any gun has a fit crew member (a gun crew member can never
  be sent this way, since his own category is not empty), except for the men in slots 9 / 10, who are tested against
  the count of the category with their slot's number. Dragging the man does not have the rule.
- Visible to players: yes, category B.
- Confidence: plausible (the wrong variable is certain; what the rule was meant to allow is inferred from the
  category version).
- Search: `aaaa001f`, "double", `CountCategory(k)`, `m_261c == 0`: no entry.

### A3-G1-30: promotion petty officer -> officer clears the promotion mark of the vacated record, not of the new officer

- Severity: nit (wrong behaviour, display)
- Where: PageBarracks.cpp:8269-8282, promotion drop in `Message`.
- What: `*d = *r; ... r->id = -1; ... r->m_d0 = false;` - the copy `d` (the officer post) keeps m_d0 == true; the
  other two promotion arms (:8311, :8342) clear the flag of the promoted man. MarkPromotions only ever sets m_d0.
- Trigger: promote a grade-5 petty officer in the awards view, then click any crew member or officer.
- Effect: PB_HIGHLIGHT (:7687, no experience test) keeps showing the new officer in the "can be promoted" frame 6
  (click handlers :9579, :9641, HasQual :2996); a second token dropped on him answers with the experience message.
  ShowQualPage (which also tests the experience) does not mark him.
- Visible to players: slightly, category B (or A if only the flag is cleared).
- Confidence: confirmed by reading (flag), plausible (how long the frame stays).
- Search: `m_d0`, SH3A-56 (the same block: the id of the new record) - the flag is not mentioned.

### A3-G1-31: drag-and-drop swaps store the target's category in the source record's id

- Severity: nit (saved value)
- Where: PageBarracks.cpp:8695-8699 (crew swap: `nid = dr->id != -1 ? dst : -1; ... g_Crew[k + 13].id = nid;`) and
  :8473-8477 (officer swap: `*pd = *pk; pd->id = md; if (!empty) *pk = tmp;` - tmp.id is md, pk's post is mk).
- What: the man who comes back into the source slot keeps id = the destination category; SwapCrew (:2024-2034)
  keeps the slot's own category, as HireOfficer / AssignOfficer do for posts.
- Trigger: drag a crew member onto an occupied slot of another compartment, or an officer onto an occupied post.
- Effect: the record's id (saved with the crew) names the wrong station. Its only reader, RefreshCrew (:3543-3555,
  figure detach of a killed man, by id 0/1/2/9/10), then skips the detach; CGame's slot update removes kind-2
  figures anyway (Game.cpp:2141), so nothing is seen. Same class as SH3A-56.
- Visible to players: no, category A.
- Confidence: confirmed by reading (value), effect none found.
- Search: `nid`, `pk->id`, "swap" with "id": SH3A-42 (SwapCrew's GetCategoryUsed argument) and SH3A-56 only.

### A3-G1-32: station check-box widths are uninitialised for a text language other than 0..2

- Severity: nit (wrong behaviour; sibling of SH3A-26)
- Where: PageBarracks.cpp:10471-10486 and :10522, `CPageBarracks::SetCampaignMode` (SH3 0x004378a0).
- What: `float widths[11]; switch (GetLanguage(0)) { case 0: ... case 1: ... case 2: ... }` has no default;
  `m_20ac[i]->MoveTo(x + 23.0f, ..., widths[i], 38.0f, 0.0f)` then uses stack garbage.
- Trigger: main.cfg [SETTINGS] TextsLanguage >= 3 (other localised releases, translation mods), any mission start
  or showing of the barracks page.
- Effect: the eleven station check boxes of the crew screen get random widths (zero, negative, NaN or huge hit
  areas): they cannot be clicked, or they cover other controls.
- Visible to players: only with such a language; category A (defined widths).
- Confidence: confirmed by reading (code), plausible (language values, as in SH3A-26).
- Search: `widths`, `GetLanguage`: only SH3A-26 (PageCredits).

### A3-G1-33: the repair hammer's slow-swing test can never be true

- Severity: nit (cosmetic)
- Where: PageBarracks.cpp:11238-11241, `CPageBarracks::Action` (SH3 0x0043a2d0).
- What: `if (v >= 0.25f && v <= 0.0f) v += dt * 0.6667f; else v += dt * 2.5f;` - no value is both >= 0.25 and <= 0;
  the first branch is dead (a range such as -0.25..0 or an `||` was meant).
- Effect: the hammer of the damage view (m_2c30 angle from |v|) always swings at the fast rate; nothing else.
- Visible to players: hardly; category B if changed at all.
- Confidence: confirmed by reading.
- Search: `0x2c34`, "hammer", `0.25f`: no entry.

### A3-G1-34: UpdateCrew carries the "largest damage" of the previous zone into a zone without equipment

- Severity: nit (display)
- Where: PageBarracks.cpp:9969, 10048-10049, 10124-10157, `CPageBarracks::UpdateCrew` (SH3 0x00435b30).
- What: `maxZ` is declared outside the zone loop and reset only inside `if (z->m_zone->m_nChildren)`. A zone without
  child zones starts with the value left by the zone before it; the damage-control display of that zone
  (`g_541c6c == c9`: repair picture and title when `maxZ > 0`, else the "<name> <string 0x29>" line) then follows
  the neighbour's damage.
- Trigger: the damage control team assigned to an undamaged compartment whose zone has no children, while the zone
  iterated before it is damaged (which zones have no children depends on the boat's .zon data: not checked).
- Effect: the page shows the repair hammer / compartment title as if work were going on there.
- Visible to players: display only; category A/B borderline.
- Confidence: plausible (code confirmed, data not).
- Search: `maxZ`, `UpdateCrew`: SH3A-58 / 59 / 60 only (indices, duplicate unit, NULL controller).

## Findings: U-boat, torpedo, shell and layout pages

### A3-G1-35: the price shown for a hull coating is not the price charged (indices swapped)

- Severity: wrong behaviour
- Where: `SH3/Pages/PageUboat.cpp:1202`, `CPageUboat::ShowEquipInfo` (0x45a5a0); the charge is
  `PageUboat.cpp:1413`, `CPageUboat::InstallEquip` (0x45afb0).
- What: the info box prints `m_special[i].m_renown[group]` (item index as the table index, group as the item
  index). The purchase tests and subtracts `m_special[g].m_renown[sel]` (group, item). The two agree only for
  group 0, item 0. Callers pass (group, list row): `PageUboat.cpp:3443` and `:3448`.
- Trigger: U-boat page, tab 5 (coatings / emblem), from August 1941. With the GWX Basic.cfg
  (`[SPECIAL0]` Alberich 1000, Alberich improved 2000; `[SPECIAL1]` Tarnmatte 1500):
  - "Alberich improved" (group 0, row 1) shows 1500, costs 2000;
  - "Tarnmatte" (group 1, row 0) shows 2000, costs 1500.
- Gameplay effect: the player is charged another amount than the page shows; with renown between the two
  values the purchase is refused although the shown price is covered (or goes through although it is not).
- Visible to players: yes (the shown price changes). Category B (or A if only the text is corrected: the
  charge stays as it is).
- Confidence: confirmed by reading (code); prices read from the GWX file.
- BUG_AUDIT search: `ShowEquipInfo`, `m_special[`, `InstallEquip` in BUG_AUDIT.md, GROUNDWORK.md, audit2/*.md.
  Only SH3B-30 (emblem set before the renown test) names InstallEquip; nothing on the price index.

### A3-G1-36: the base's torpedo stock is drawn again every time the torpedo tab is opened

- Severity: wrong behaviour
- Where: `SH3/Pages/PageUboat.cpp:2893-2894`, `CPageUboat::Message` (0x4602e0), case 0xaaaa0007, tab 3;
  `CPageUboat::FillTorpedoStock` (0x45ca80, line 1838); also `InitBoat` line 2510.
- What: selecting tab 3 calls `FillTorpedoStock(); FillItemList();`. FillTorpedoStock clears `m_items` and
  draws a new random count per torpedo type (`RandomRange(min, max)` of the flotilla's supply table). The
  counts that LoadTorpedo decrements (line 1483) live only in that list, so they are lost at the next tab
  click. Nothing of the stock is stored in the career.
- Trigger: career, in port, U-boat page: open the torpedo tab, note the counts, click another tab and the
  torpedo tab again. The counts differ. Buy the last torpedo of a rare type, switch tabs and back: it is in
  stock again.
- Gameplay effect: the supply limits of Flotilla.cfg (`T<type>_<flot><date>0/1`) do not limit anything; a
  type shown with 0 or 1 pieces can be bought any number of times by re-opening the tab.
- Visible to players: yes. Category B.
- Confidence: confirmed by reading.
- BUG_AUDIT search: `FillTorpedoStock`, `FillItemList`, "torpedo stock", "reroll" in BUG_AUDIT.md,
  GROUNDWORK.md, audit2/*.md, GAMEPLAY_FIXES.md: no entry (SH3B-31 is about the type returned to the stock).

### A3-G1-37: torpedo stock lines share text buffers by two different keys (list row vs torpedo type)

- Severity: wrong behaviour (wrong label on a stock line)
- Where: `SH3/Pages/PageUboat.cpp:1826`, `CPageUboat::FillItemList` (0x45c9b0) writes line text into
  `m_itemLines[row]`; `PageUboat.cpp:1485`, `:1498`, `:1503`, `CPageUboat::LoadTorpedo` (0x45b2c0) write
  `m_itemLines[torpedo type]`. Buffer `char m_itemLines[0x10][0x32]` (PageUboat.h:179).
- What: the list box 0x0700000A is `AllocationType=0` (menu_1024_768.ini `[G07 I42]`), so
  `MenuListBox::AddItem/InsertItem/SetItem` store the pointer, not a copy (menucontrols.cpp:2764, 2792, 2830).
  A row therefore shows whatever is in the buffer it points to. FillItemList gives row r the buffer r;
  LoadTorpedo rewrites buffer `type`. When the stock has a gap in the type numbers (row != type), buffer
  `type` is still the text of another row.
- Trigger: any date at which the available types are not 0..n without a gap. With the GWX tables: June to
  September 1942 (types 0 T I, 2 T II, 3 T III in service; type 1 T I FaT only from October), or any time a
  type draws 0 pieces (e.g. `T1_030=0`, `T1_031=5`). Rows: 0 = T I (buffer 0), 1 = T II (buffer 1),
  2 = T III (buffer 2). Load a T II: line 1485 writes "T II  n-1" into buffer 2, which row 2 (T III)
  points to; after InsertItem/RemoveItem rows 1 and 2 both read "T II".
- Gameplay effect: two lines with the same name; the T III line is mislabelled until a T III is loaded or
  returned. `m_items` stays right, so selecting the mislabelled row buys a T III (and charges its price)
  while the list says T II. Returning a torpedo (line 1498, 1503) has the same effect for buffer `old`.
- Visible to players: yes (labels). The fix only corrects the text: category A in effect, B by the rule.
- Confidence: confirmed by reading (code and the list's allocation type in the GWX menu ini).
- BUG_AUDIT search: `m_itemLines`, `FillItemList`, `LoadTorpedo`: only SH3B-31 (`m_itemLines[13]` for an empty
  slot) and UI-05/UI-11 (list box internals). Not this.

### A3-G1-38: equipment, guns and coatings bought before the first patrol are reset when the career is loaded again

- Severity: wrong behaviour / career data loss (renown spent, items gone)
- Where: `SH3/Pages/PageUboat.cpp:2506-2516`, `CPageUboat::InitBoat` (0x45f1f0). Callers on load:
  `PageCareerNew.cpp:104-105`, `:117`, `:121`; `PageLoadCareer.cpp:652`, `:704`, `:711`, `:719`.
- What: `if (m_curPatrol <= 0) { UpdateBoatType(false); ResetCrewSlots(); ResetEquipDefaults(); ResetGuns(); }`
  runs on every InitBoat, not only for a new career. On "continue career" the order is
  `LoadCareer(m_curPatrol, ...)` (restores `m_guns`, `m_upgrades[0..11]`, renown from Careers_0.cfg,
  gameinfo.cpp:2306-2319) and then `InitBoat()`. With `m_curPatrol == 0` (no patrol finished yet) the
  restored values are overwritten with the start year's defaults: `m_upgrades[0..7]` and the crew stations
  (ResetCrewSlots), the two coatings (ResetEquipDefaults), the six gun mounts (ResetGuns). The renown is
  not given back (SaveCareer stored the reduced value: CareerUtils.cpp:1138, called from
  `CPageUboat::Refresh`, line 986).
- Trigger: new career, in the office buy an engine upgrade / flak gun / coating (start renown: 500 in every
  GWX flotilla entry; several GWX items cost 0..500), leave to the main menu or quit, continue the career:
  the item is gone, the renown is still spent. The same when the first patrol is abandoned and the career is
  loaded "in base".
- Gameplay effect: purchases made before the first patrol are lost at the first reload.
- Visible to players: yes. Category B.
- Confidence: confirmed by reading (the load order and the `<= 0` test); not run.
- BUG_AUDIT search: `InitBoat`, "first patrol" in BUG_AUDIT.md, GAMEPLAY_FIXES.md, audit2/*.md. SH3B-28
  (wrong tower table index in ResetGuns in exactly this situation) and SH3B-27 are known; that the reset
  itself wipes saved purchases is not recorded. SH3B-28's fix does not change it (it picks the right default
  list, still the default).

### A3-G1-39: the torpedo loadout arranged and paid for in port is never restored from the career file

- Severity: wrong behaviour / career data loss
- Where: `SH3/Pages/PageTorpedo.cpp:151-176`, `CPageTorpedo::UpdateRoom` (0x40ac20); `:133-140`
  `CPageTorpedo::OnClose` (0x40abd0); `SaveScrollOrigin` line 105 (`m_8c8 = -1`).
- What: the loadout lives only in the page object (`m_28[39]` and the slot controls). UpdateRoom rebuilds it
  from the year's default table of g_subAmmoCfg whenever `m_8c8` (the configuration it was built for) is -1
  or the year index changed. `m_8c8` is -1 after program start, after every mission (CGame::LeaveGame calls
  OnClose on every page, Game.cpp:499-501) and after a museum visit (PageMuseum.cpp:75). The career file does
  hold the loadout (`ForeTube%d`, `ForeResIntern%d`, ...; written by SaveCareer, CareerUtils.cpp:1176-1195;
  read back into `CCareer::m_foreTube` etc. by LoadCareer, gameinfo.cpp:2350-2365), but nothing copies those
  arrays into the page: the only readers are the two record writers (CareerUtils.cpp:267-269, 1179-1182) and
  CGameInfo::Serialize.
- Trigger: in port, on the torpedo tab buy T III / T V torpedoes (renown is charged at once, LoadTorpedo
  line 1482, and saved when the page closes), quit the game, start it again, continue the career: the room
  shows the year's default loadout; the renown is still spent. Same within one session after viewing the
  museum, or when `AdvanceCareerDays` (any purchase) carries the date into the next year (year index
  changes: rebuild at the next tab click).
- Gameplay effect: bought torpedoes are lost; a rearranged loadout is lost.
- Visible to players: yes. Category B. (A fix needs no format change: the values are already in the file.)
- Confidence: confirmed by reading; not run.
- BUG_AUDIT search: "loadout", `UpdateRoom`, `m_8c8` in BUG_AUDIT.md, GAMEPLAY_FIXES.md, audit2/*.md: GA-02
  (wrong m_28 entry on some swaps), SH3B-36, SH3B-37 only. GA-02's text even relies on "UpdateRoom returns
  early while the boat and year are unchanged"; the reset on restart is not recorded.

### A3-G1-40: after a drag and drop in port the selection frame and info show another slot than the one a purchase loads

- Severity: wrong behaviour
- Where: `SH3/Pages/PageTorpedo.cpp:1741`, `CPageTorpedo::Message` (0x40e610), end of case 0xaaaa001d
  (the source comment says "m_6fc: original slip"); consumer `PageUboat.cpp:1447-1481`
  `CPageUboat::LoadTorpedo` (uses the torpedo page's `m_704` / `m_708`).
- What: `ShowInfo(m_258[m_6f8], m_2f4[m_6fc], m_2f4[m_6fc]->m_current)`. `m_6f8` is the dragged control's
  index inside its own group (m_2c4 / m_2f4 / m_350), `m_6fc` the group number 0..2. The frame is therefore
  put on fore-room frame number `m_6f8` whatever the group was, and the type shown is the one of fore-room
  slot 0, 1 or 2 (the group number used as a slot index). `m_704` / `m_708` (the slot LoadTorpedo fills) are
  not updated by a drop; only a click (line 1750-1766) sets them.
- Trigger: port, torpedo tab (opens with `m_704 = 17`, the first fore tube). Drag reserve torpedo 3 onto
  slot 5. The frame now sits on slot 3 and the info box describes the torpedo of fore slot 1. Double-click a
  type in the stock list: it is loaded into tube 1 (`m_704` is still 17) and paid, not into the framed slot.
  After dragging an external container (group 0, index 4..11) the frame sits on fore-room frame 4..11, which
  the boat may not have.
- Gameplay effect: the purchase goes to a slot the player did not expect; wrong description shown.
- Visible to players: yes. Category B.
- Confidence: confirmed by reading.
- BUG_AUDIT search: `m_6fc`, `ShowInfo`, "original slip" in BUG_AUDIT.md, STABILITY_FIXES.md, audit2/*.md:
  the line is quoted only as a side effect inside GA-16 (`ShowInfo(m_258[-1], m_2f4[-1])` after a stuck drag).
  The normal-case slip has no entry.

### A3-G1-41: the highlighted row of a coating list is taken from the emblem index

- Severity: wrong behaviour (display)
- Where: `SH3/Pages/PageUboat.cpp:3436`, `CPageUboat::Message` (0x4602e0), case 0xaaaa000e, tab 5.
- What: `m_list2->SetSelection(sel == 2 && m_1d9eb8[2] >= m_be4[2].m_count ? -1 : m_1d9eb8[2])` uses
  `m_1d9eb8[2]` (the emblem's list index) for all three groups. For the coating groups (sel 0 / 1) the
  installed item is `m_1d9eb8[sel]`, and that is a string id (1303..1305, set by InstallEquip line 1420), not
  a row. `Clear()` just before left `m_sel = 0`, so the result is: row 0 highlighted, or the row with the
  emblem's number when that is in range. `ShowEquipInfo(sel, m_list2->m_sel)` then describes that row.
- Trigger: buy "Alberich improved" (row 1 of group 0), reopen the coating group: "Alberich" (row 0) is
  highlighted and described as the installed one. Or: Alberich installed and the second emblem chosen
  (`m_1d9eb8[2] == 1`): "Alberich improved" is highlighted.
- Gameplay effect: the page marks a coating as installed that is not. The "already installed" test in
  InstallEquip compares the type and is right, so a second purchase of the real one is still refused.
- Visible to players: yes (highlight only). Category B (display).
- Confidence: confirmed by reading.
- BUG_AUDIT search: `m_1d9eb8`, `SetSelection(sel == 2` in BUG_AUDIT.md, audit2/*.md: no entry.

### A3-G1-42: the snorkel picture of the U-boat page is looked up in a group that does not exist and under keys the file does not have

- Severity: wrong behaviour (cosmetic) / uninitialised data
- Where: `SH3/Pages/PageUboat.cpp:404-435`, `CPageUboat::UpdateEquip` (0x457840), branch `i == 7`
  (line 416: `k = m_upgrades[7] - EQFIRST(GIU(), 3)`).
- What: `EQFIRST(c, 3)` is `m_equipCfg[7].m_nameIdx[0]`. Basic.cfg has 7 `[EQUIP%d]` groups (0..6,
  gameinfo.cpp:4453); entry 7 is the unloaded space behind the table (inside CCareer, never written). The
  snorkel is item 0x4ee (1262) of group 0. So `k` is 1262 minus that garbage (1262 with zeroed memory) and
  the keys asked are `Pos1262`, `Mat1262 0`, `Crop1262 0` of `[Snorkel]` in damage_<family>.cfg. The file has
  `Pos=`, `Mat 0=`, `Crop 0=` without a number (GWX damage_1.cfg:894-898; the developers' own comment there
  says one snorkel per boat type). Nothing is found: `sscanf("")` leaves `pos[4]` uninitialised, `file` is
  empty, and the control is made visible with `MoveTo(pos[0..3])` on stack leftovers and no bitmap.
- Trigger: buy the snorkel (1944) on the equipment tab (`SetEquip(7, e)` -> `UpdateEquip(7)`).
- Gameplay effect: the snorkel is never drawn on the boat picture (the radar and the radar-warning antenna,
  the two sibling branches, are). The control is moved to an arbitrary rectangle.
- Visible to players: yes (a picture appears that never did). Category B, cosmetic.
- Confidence: confirmed by reading (code); the key names were read in the GWX damage_1.cfg.
- BUG_AUDIT search: `UpdateEquip`, "Snorkel", `EQFIRST`, `m_equipCfg[7]`: SH3B-32 (snorkel purchase uses
  item 2 / wrong refit days) and SH3B-35 (m_bac[7]) only. Not the picture.
- Note: the same three branches (`i == 4, 5, 7`) and LoadGunPicture / ShowEmblem / ShowBoatType / SetupBoat /
  ShowEquipCfg / LoadEquipPictures all pass `sscanf` targets uninitialised to `MoveTo` when a `Pos` key is
  missing (mod layout files). Same pattern, no separate entry.

### A3-G1-43: InitRoom stores the aft tubes' torpedoes at the tube number, over the fore reserve record

- Severity: corruption (career record), not player-visible with what reads it today
- Where: `SH3/Pages/PageTorpedo.cpp:573`, `CPageTorpedo::InitRoom` (0x40c4b0).
- What: in the tube loop the aft arm writes `m_career->m_aftTubes[i] = m_28[35 + aft]` with `i` the overall
  tube number (fore tubes first), not `aft`. `m_aftTubes` has 2 entries (GameShared.h:373) and is followed
  by `m_foreResIntern[17]`. On a VII (4 fore, 1 aft) `i == 4`: the write lands in `m_foreResIntern[2]`; on a
  IX (4 + 2) in `m_foreResIntern[2]` and `[3]`. The fore-room loop that filled those entries correctly runs
  earlier in the same function, so they end up holding the aft tubes' types; `m_aftTubes[0..1]` keep their
  old values.
- Trigger: every patrol start on a boat with aft tubes (types VII and IX).
- Gameplay effect: none seen today: the arrays are only written to Careers.cfg / Careers_0.cfg
  (`ForeResIntern2/3`, `AftTubes0/1`) and into in-mission saves, and nothing reads them back into the page
  (A3-G1-39). It becomes a wrong loadout as soon as A3-G1-39 is fixed by using these arrays, so fix it first.
- Visible to players: no. Category A.
- Confidence: confirmed by reading.
- BUG_AUDIT search: `m_aftTubes[`, "aft tube", SH3B-36: SH3B-36 is the sibling slip two loops above
  (`m_foreResExtra[i]`); the aft tube line is not mentioned there or in audit2.

### A3-G1-44: ScanEmblems never closes its file search

- Severity: leak (one search handle per call)
- Where: `SH3/Pages/PageUboat.cpp:1146-1160`, `CPageUboat::ScanEmblems` (0x45a320).
- What: `_findfirst("data/emblems/subemblems/*.tga")` ... `while (_findnext(h, &fd) == 0);` and no
  `_findclose(h)` afterwards. The only `_findclose` is the one on the failure path, called with -1
  (line 1149), which also returns before the flotilla emblem is added (that part is SH3B-34).
- Trigger: every click on tab 5 of the U-boat page once the player's experience has reached the second
  rank threshold (FillEquipList line 2026).
- Gameplay effect: none; a find handle and its CRT block stay allocated per click.
- Visible to players: no. Category A.
- Confidence: confirmed by reading.
- BUG_AUDIT search: `ScanEmblems`, `_findclose`: SH3B-34 lists three other faults of this function; the
  missing close is recorded for FindHeadModels (2916) and LoadPlatforms (3367) only.

### A3-G1-45: equipment leader lines: `NbPct` is unbounded and the last point reads the next row

- Severity: nit (mod data only)
- Where: `SH3/Pages/PageUboat.cpp:1024-1029`, `CPageUboat::LoadEquipCfg` (0x459b90); `:1045`, `:1055`,
  `:1065`, `CPageUboat::DrawSlots` (0x459cd0).
- What: LoadEquipCfg reads `NbPct` points into `m_pctA[i][5]` / `m_pctB[i][5]` with no bound (6 or more
  points run into the next button's row; for button 7 from m_pctA into m_pctB and from m_pctB into m_9fc).
  DrawSlots tests `m_pctA[i][j + 1] < 0` for j = 4, i.e. `m_pctA[i + 1][0]` (for i = 7: `m_pctB[0][0]`), so a
  line with exactly 5 points gets no end marker.
- Trigger: an equip_<family>.cfg with `NbPct` >= 5 (the GWX files use 2 or 3).
- Gameplay effect: missing marker (5 points) or a wrong line / overwritten title text (6 or more).
- Visible to players: no with stock data. Category A.
- Confidence: confirmed by reading.
- BUG_AUDIT search: `LoadEquipCfg`, `DrawSlots`, `m_pctA`: no entry.

### A3-G1-46: the HUD clock shifts the hour to local time but not the date

- Severity: nit / wrong behaviour
- Where: `SH3/Pages/PageLayout.cpp:938-957`, `CPageLayout::UpdateClock` (0x47d160).
- What: `hour = wHour + round(x / 1.8e6)` (one hour per 15 degrees of longitude), wrapped into 0..23;
  `FormatDate(t->wDay, t->wMonth, t->wYear, ...)` prints the simulation's (unshifted) date in front of it.
- Trigger: boat west of 7.5 W (the whole Atlantic): from 00:00 game time until the local midnight the box
  shows the new date with a late-evening hour, e.g. at 30 W "May 5, 23:30" for what is May 4, 23:30 local.
  East of 7.5 E the date is one day behind during the last hours of the game day.
- Gameplay effect: the shown date is one day off for |offset| hours each day; nothing else reads the text.
- Visible to players: yes. Category B (display).
- Confidence: confirmed by reading; whether the developers meant the date to stay is not known (plausible).
- BUG_AUDIT search: `UpdateClock`, "local time": BUG_AUDIT.md:9069 lists UpdateClock as read in full with
  no finding; UI-12 covers its format string only.

---

## Checked and not reported (from the slices)

### Game.cpp, Main.cpp, input, CareerUtils, CampaignUtils: Checked, no issue (not reported)

- `ResetCampaignState` (CampaignUtils.cpp:105): the level tests (`>= 0x4ef`, `> 0`) match the id bases of the
  two factor tables (EQUIP1 "Energy" starts at 0x4ef, EQUIP0 at 0x4ec). It is not applied twice after a save
  load: the saved submarine state (SH3Sim/SimNet.cpp:1052-1057, fields +0x398, +0x3a0, +0x310, +0x318, +0x31c) is
  replayed after LoadGame (Multiplayer/PageModes.cpp `CPageModeB::Run`, command 0xcb) and overwrites the scaled
  values.
- `UpdateCareerRank` / `SetCampaignDate` `m_names[year][g_startMonth]`: the 1-based month is absorbed by the
  view's offset (GameShared.h +0x1604 = gameinfo.h `m_months` +0x16cc minus one month).
- `GetYearPeriod(year, side)` `side == 10`: the argument is the g_subAmmoCfg index, 10 = XXI.
- `GetFileWriteTime` `if (date || time)`: every caller passes both or neither.
- `ReloadCareerState` copying only upgrades 10 and 11 where `SaveCareer` copies 8 to 11: the record of the
  finished patrol already holds 8 and 9 from its start.
- `CTimer`, `CWindow`: nothing found.

### PageBarracks.cpp, lines 1-4000: Checked, not reported

- `GetCategoryUsed` (:1425) reads `officers[3]` and `crew[10]` (one past the tables) in its last iterations; the values are never used.
- `SonarSkill` / `RadioSkill` / `GetSkill` (:2983, :3006, :3170): the row search over `g_56f030` (NumberOfCrew%d) uses row 13 (one past the tables, the next table's first value) or row 12 when no row matches; needs a modded Basic.cfg [COMPARTMENT] without a 1- or 2-man row. Not written up (data-only, in-object read).
- `GetSpecialType` (:1847) has six slots; category 10 never has more with the shipped quotas.
- `ShowCrewDetails` (:3274): the health bar divides by the grade-8 value for every grade (looks like a deliberate absolute scale); the wounded-label frame is not set for text languages other than 0..2 (stale frame; same family as SH3A-26).
- `GetSelection` returning category 0 for the deck gun / flak slots matches `PlaceCrewSlots` (all three share row 0 of m_1734 / m_1a34).
- Outside the slice, seen in passing (for the reader of 4000+): `RecoverCrew` :5637-5645 removes a lost man from `list` inside the `for (i...)` loop and still increments `i`, so the man shifted into slot i misses his hit in that pass; `InitFigure` :3964 sets only two of the three specialisation fields (`m_20` is left as it was) although `GenerateCrew` copies `m_24` of them.

### PageBarracks.cpp, lines 4000-8000: Notes (not findings of this slice)

- Outside the slice, seen while tracing ShowCrewPage: `FillNamePool` (PageBarracks.cpp:227-239, also called from
  PickCrewName 4087-4089) writes `pool->first[pool->n]` / `last[pool->n]` for every (head folder, head texture) pair of
  the career's SHeadSet (up to 20 x 10 = 200) into `SCrewNamePool { int first[121]; int last[121]; int n; }`. At the 122nd
  pair `first[121]` is `last[0]` and `last[121]` is `n` itself, so the count restarts at a small value and early pairs are
  overwritten (no write leaves the struct). Stock data has a handful of pairs; only large crew-face mods reach it.
  Not found in BUG_AUDIT (SIM-218 covers the SHeadSet scanners only). Left to the fork that owns lines 1-4000.
- Checked and dropped: DropCrew's `BkUpdateSkill(this, m_261c)` with m_261c == -1 (only reached with `crew[dst].kind == 0`;
  the m_261c == -1 caller passes a wounded man); ShowCategoryInfo's 512-byte texts (at most 8 items per compartment in
  Basic.cfg); RecoverCrew's skipped list entry after a death (fairness only); MoveToCareer / ReturnOfficer using
  `m_1350` (callers switch the tab first); FillSecondOfficer's post-as-category index (already in SH3A-51).

### PageBarracks.cpp, lines 8000-11945: Looked at and dropped (no finding)

- :8536 `i <= last - 1` count loops: the ranges are half open, consistent with CountUsed / FindEmpty.
- :8907 / :9104-9107 `m_1da463[s * 3 + t]` for s 9 / 10 reaches m_1da47e.. / m_1da481[] by layout (intended overlay);
  :9104 uses the slot offset where :8903 uses GetSpecialType - only decides a DistributeRecruits call, not pursued.
- :10420 the deck gun quota set to 0 in the global table: RefreshPage / OnClose / ResetAlpha restore the defaults.
- :10719-10721 the item -> category bytes at +0x36dc are built from m_32d8 before SetCampaignMode refills it, but
  nothing reads them.
- :11601 / :11603 two members bound to control 0x67000130: one control (the experience bar), moved twice; harmless.
- :11477 the cached damage controller m_288c is cleared only by an Action frame outside a mission; a dangling
  pointer would need LeaveGame and EnterGame without such a frame - could not be shown.
- :9741-9751 the damage control officer moved to the first empty post 0..10 without the "post exists" test of
  :8257: needs more officers than posts on boat classes 0 / 3, not reachable with the stock limits.

### U-boat, torpedo, shell and layout pages: Leads outside this slice (not counted)

- `SH3/Pages/PageTDC.cpp:169` (`LoadSalvos`): `m_salvo[i - 1][strlen(m_salvo[i - 1]) - 2] = 0` with an empty
  caption writes at index -2. Happens for every missing `[Salvo]` key (GWX NSS_Uboat2A has 4 of 8; the XXI's
  cfg has no `[Salvo]` section). For i > 1 the byte is 0x1e of the previous row (harmless); for i == 1 it is
  the top byte of `m_auto` (+0x173, 0 anyway). A nit, no visible effect. Not found in BUG_AUDIT (`m_salvo`).
- `MenuUtils.cpp:328` `ParseIntList` does not step over '-' or '+': a `[Salvo]` value such as `1,+2` or `-1`
  makes the `while (list)` loop of LoadSalvos (PageTDC.cpp:158-167) spin forever (the pointer no longer
  advances and `tube` is not 0). Hand-edited data only.

### U-boat, torpedo, shell and layout pages: Checked, no issue (or already known)

- `MatchClassName`'s chained tests can turn class 1 into class 2 when the class list is [flak S, flak A]
  without a deck gun line; no stock tower has that combination (tower 8 has only S mounts).
- The validate button 0x0700000B would call `SwitchCampaign(0)` (p = 0: always list line 0), but the button
  is hidden in SaveScrollOrigin and never shown; double click passes the row.
- `FormatPosition`: the local names `lat` / `lon` are swapped, the output is right (string 0x10ae is "Long").
- `DrawMarker`: the unfilled form mirrors directions 2 / 3 against the filled form; every caller passes
  `filled = true`.
- `ResetCrewSlots` / `SetCampaignDate` index `m_comps[..][m_comps[..][c].m_type]`: only right when the type
  table is its own inverse; it is with the Type II table (Comp8=10, both flak stations rewritten by UpdateGun).
- PageShell.cpp: nothing beyond SH3B-38/39 and A2-EXE-13. PageUboatUpgr.cpp: nothing (GA-15 pattern only).
- UpdateRoom's `m_8c4 == 12` / unclamped year row: the SH3B-26 class (site not listed there).

## Coverage

Read in full for this audit (every line, on the original path):

* SH3/Game.cpp (code to line 2243; the rest is the page registry), SH3/Main.cpp, SH3/input.cpp, SH3/input.h, SH3/Timer.cpp, SH3/Timer.h, SH3/Window.cpp.
* SH3/Pages/CareerUtils.cpp, SH3/Pages/CampaignUtils.cpp.
* SH3/Pages/PageBarracks.cpp: lines 1-4720 and 5060-11945. Not read line by line: 4720-5060, the middle of the constructor (controls built in code inside `if (!g_5449b4)`, which does not run when the menus come from the menu ini); in 760-1010 (BuildQualPage) the repeated key / sscanf lines were filtered out of the view. SH3/Pages/PageBarracks_ext.h, SH3/CrewData.h in full; PageBarracks.h for its members.
* SH3/Pages/PageUboat.cpp (+ .h), PageTorpedo.cpp (+ PageTorpedo.h, PageTorpedo_ext.h), PageShell.cpp (+ .h), PageLayout.cpp, MenuUtils.cpp, PageUboatUpgr.cpp.
* Career and save pages: PageFinal.cpp, PageLoadCareer.cpp (+ .h), PageSaveInGame.cpp (+ .h), PageCareerMain.cpp, PageCareerMenu.cpp, PageCareerNew.cpp, PageCareer.cpp, PageCampaign.cpp, PageSetPlayerName.cpp (from ListCareers on), PagePatrolHist.cpp, PageCareerHist.cpp, PageAwards.cpp, PageCaptainLog.cpp, PageMissionOrder.cpp, PageTransfer.cpp, PageLogs.cpp, PageMessage.cpp.
* Mission and station pages: PageGame.cpp, PageInterior.cpp, PageDeckgun.cpp, PageTDC.cpp, PageRadioMessages.cpp, PageSingleMission.cpp, PageLoadInMission.cpp, PageReplay.cpp, PageMain.cpp, PageAcademy.cpp, PageNavalAcademy.cpp, PageGameplaySettings.cpp, PageSettings.cpp, PageVideosettings.cpp.

Read in part: PageRecognitionManual.cpp (to line 470: constructor, layout, LoadClasses, ShowClass, FirstUnit; the list navigation and ShowContact not), SH3/GameShared.h (SPatrol, SCareer, SFlotilla, CCareer fields).

Not read in this audit (they were read in full by BUG_AUDIT's gap passes; nothing new is claimed for them): the multiplayer pages (PageNet*.cpp, PageComMain.cpp, PageComLobby.cpp, NetSettings.cpp, NetStream.h, GroupComStatus.cpp), MenuMovie.cpp, PageMuseum.cpp, PageHelp.cpp, PageCredits.cpp, PageUboatAces.cpp, PageAudioSettings.cpp, PageIngameOptions.cpp, PageSettingsMenu.cpp, PageSelMission.cpp, PagePersFiles.cpp, PageStatus.cpp, PageBackground.cpp, PageEffects.cpp, PageConsole.cpp, PageSpectator.cpp, the remaining station pages (PageBinocular.cpp, PageUZO.cpp, PageAttackMap.cpp, PageNavigationMap.cpp, PageExterior.cpp, PageEventCamera.cpp, PageGuiEventCamera.cpp, PageGuiReplay.cpp, Page20mmGun.cpp, Page37mmGun.cpp, PageFore.cpp), and the rest of PageRecognitionManual.cpp.

Outside SH3/, read only to trace callers and data (not audited): game/gameinfo.cpp (career files, LoadCareer, SetDatesForCareer, the Basic.cfg / Flotilla.cfg loaders, UpdateRenownInPatrol, EvolvePlayerRank), game/gameinfo.h, game/scene.cpp (the CGameInfo allocation), menubase/menucontrols.cpp (MenuListBox, MenuStatBmpArray::Draw), menubase/menumanagers.cpp (click detection), SH3Sim/SimNet.cpp and Multiplayer/PageModes.cpp (save replay order), build/pb_show.txt (an existing listing with the sh3.exe column, for two barracks functions). Data read, not run: GWX/data/Cfg/Basic.cfg and Flotilla.cfg, the OneAlex copies of Basic.cfg, Flotilla.cfg and menu_1024_768.ini.
