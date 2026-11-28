# audit3 fix round: sh3.exe pages, Game.cpp, Main.cpp, input.cpp (A3-G1-*, A3-SIDE-06, A3-SIDE-17)

Scope: `src/silenthunter_root/silenthunter3/src/SH3/` except `Pages/CareerUtils.cpp` and `Pages/CampaignUtils.cpp`
(another agent). Source of the findings: [verification.md](verification.md) sections 3, 4.2, 4.3, 4.4 and the two
A3-SIDE sections. Paths below are relative to `src/silenthunter_root/silenthunter3/src/`; line numbers are those of
the working tree after this round.

**Nothing was built, run or tested** (the brief forbids it). Every change was read back and the changed files were
checked for balanced braces / parentheses and unchanged line endings, but no compiler has seen them: the first
build may still show a missing declaration (the places that depend on one are named under "Compile risks" at the
end). No commit was made by me; the snapshot loop committed part of the work on its own (`fc653d8`).

Category A = under `[Stability] Enabled` only (`StabOn` / `STAB_DO` / `STAB_SEL`); category B = own `STAB_SWITCH`,
off = the original statement. No save or data format is changed; three fixes change *values* written to career
files (named in their entries: A3-G1-27, -31, -43) and one changes how a record-0 save loads (A3-G1-38).

## Deviations from the brief (decide)

| id | brief | done | why |
|---|---|---|---|
| A3-G1-42 (B part) | default 1 | `FixSnorkelPicture` default **0** | The picture could not be looked at. The data argue against the position: stock `[Snorkel] Pos=554,628,15,22` is the same in all four `damage_<family>.cfg`, while the radar-warning antenna on the same drawing moves with the tower (`conning_barracks_<n>.cfg` `Pos0` x = 509 .. 549, y = 623 .. 638); on towers 5, 6, 7 (antenna at 549,633,12,27) the two rectangles overlap. GWX uses another rectangle (`585,646,14,79`). The A part (no move to an unset rectangle) is in under `Enabled`. |
| A3-G1-10 | default 1 | `FixFastSecondClick` default 1, **not the form verification.md proposed** | Proposal (a) needs a change in `menubase/` (not my files) and names one double-click consumer; there are four (below). Implemented from the SH3 side with a one-frame delay. Never tried in game: verification.md asked for a hand test of the barracks and U-boat pages before default 1. |
| A3-G1-01 | "clear the flag ... or honour it only when `m_1fea58 == 0x4d`" | honoured unless the state is **worse than 0x4d** (`> 0x4d`), plus the clears | see the entry |
| A3-G1-37 | B default 1 | own switch `FixTorpedoStockLines` (verification.md calls it "A in substance") | as the brief lists it |
| A3-G1-03 (b) | `LoadCareer` mode 1 in `game/gameinfo.cpp` | done at the call site in `PageCareerNew.cpp` | `game/` belongs to another agent. The player-switch case (`PageSetPlayerName.cpp` / `ReInitCareerFile`) is **not** covered: see the entry |

## Not mine / left

* **A3-G1-09**: lives entirely in `Pages/CareerUtils.cpp` (`UpdateCareerAfterDays`, `UpdateCareerDate`,
  `UpdateAvailableFlotillas`); the other agent has it in (`FixFlotillaLastDay`, CareerUtils.cpp:388, :1215, :1257,
  :1294). Checked for readers of the same end date in my files: `PageCareerMain.cpp:255` and `:283` use
  `... * 100 + 31` with `<=` for the career-start lists (day 1 dates): no change needed.
* **A3-G1-12**: `CareerUtils.cpp` (and "no action" in 3.4).
* **A3-G1-17** (torpedo-hit morale): not in my list; the loader is `game/gameinfo.cpp`. Not touched. A fix must also
  sync `CPageBarracks::m_2624` (PageBarracks.cpp) at mission start and load, as verification.md says.
* **A3-G1-39**: not touched (later agent). A3-G1-43, its precondition, is in.
* **A3-G1-13** (NOT A BUG), **A3-G1-34** (UNSETTLED), **A3-G1-24, -25, -33** ("no action" in 3.4): not touched.
* Seen on the way, not changed (not in any finding): `PageTorpedo.cpp:218` `m_210[6]->m_state = 0;   // sic: the
  original writes m_228[0]`; the unguarded `m_258[m_6f8]` of the original arm of A3-G1-40 when the switch is off.

---

## Per finding

### A3-SIDE-17 (F): `else STAB_DO(..) STAB_ORIG(..)` without braces
* Changed: `SH3/Pages/PageBarracks.cpp:9391-9393`: braces around the pair.
* "Not checked: what SetTitle writes": not followed; irrelevant for the fix (with `Enabled=0` the `sprintf` no longer
  runs after `SetTitle(k)`, which is the original).

### A3-SIDE-06 (F / B, `FixLateWarQuit`): a career standing in port past the war's end is never closed
* Checked ("how a career gets an in-port date of 1-7 June other than by a patrol end"): `AdvanceCareerDays`
  (`CampaignUtils.cpp:517`) refuses only dates `> 19450509`, so refit days can bring a career to 8 or 9 May 1945 in
  port. Together with a 1.4b save docked on 1-7 June (or with the switch off) these are the stuck cases; in 1.4b the
  8 / 9 May case was stuck as well.
* Checked how "Finished" reaches the file: `PageFinal.cpp` sets `m_5c8` / `m_5c9` of the *finished* patrol's record
  (`patrol` is taken before `StartNewPatrol`), and `ReloadCareerState` (`CareerUtils.cpp`) writes that record with
  `CGameInfo::SaveCareer(m_curPatrol - 1, true)` -> `SaveCareerSection(idx, 1, &g_careersIni)` (keys "Finished" /
  "WarOver", `game/gameinfo.cpp:2926-2927`). The free `SaveCareer()` writes only the *current* record, so the proposal's
  "SaveCareer" must be the member. `PageCareerNew.cpp` ResetAlpha disables "Continue" when the last record has `m_5c8`.
* Changed: `SH3/Pages/PageCampaign.cpp:259-274`: after the 0x79d box, with `FixLateWarQuit` on and `m_curPatrol > 0`:
  `m_careers[career][m_curPatrol - 1].m_5c8 = m_5c9 = true`, `CAREER->SaveCareer(m_curPatrol - 1, false)`, summary
  page `0x9000000` with `m_escPage = 0x63000000` (as PageFinal). `ReloadCareerState` is not called (it would rebuild
  the finished record from the in-port state and award medals again). With `m_curPatrol == 0` only the box, as before.
* Not done: `SetDatesForCareer(last, 0)` before the summary (PageCareerNew does it for a finished career; PageFinal
  does not). The 7-day window still has to be documented in GAMEPLAY_FIXES.md (not my file).

### A3-G1-01 (B, `FixSaveExitFlag`, 1): "Save and exit" flag never cleared
* Checked ("can command 0x1b reach the final page with `m_1fea58 == 0x4d` for another reason than QuitGame"):
  writers of 0x4d: `PageSaveInGame.cpp:172 / :200` (QuitGame), `Game.cpp:1490` (HandleEscape, only in the modes that
  are not 0, 1, 6, 7: careers take the save page instead), `game/gameinfo.cpp:5278` (`g_gameMode == 0 || == 6` only).
  In a career 0x4d comes from QuitGame only. But `UpdateReports` runs on the state between QuitGame and the button
  (`PageFinal.cpp:131`, `scene.cpp:1458`) and I could not show it stays exactly 0x4d; a test `== 0x4d` that fails
  on a real save-and-exit would end the patrol the player wanted to keep. So the flag is ignored only when the state
  is `> 0x4d` (boat lost: the same test PageFinal uses to end the career at :312).
* Changed:
  * `SH3/Pages/PageFinal.cpp:93-98` `SAVE_AND_QUIT()`; used at `:237`, `:322`, `:515` (the three reads).
  * `SH3/Pages/PageSaveInGame.cpp:393, :404, :420`: the flag is cleared on "Save" (0x1a010001), "Continue"
    (0x1a010002) and "Back" (0x1a010005). Not cleared by Escape (handled in `Game.cpp`, which closes the page
    without a message); the PageFinal test covers that.
  * `PageSaveInGame.cpp:339-344, :352, :358, :376-378, :466-475`: `SaveCareerGame` records its result in a file
    static (0 saved, 1 overwrite refused, 2 not saved) instead of returning bool (no header change); with the fix
    "Save and exit" does not call `QuitGame` after a refused overwrite (the name panel stays, as `AddName`'s refusal
    in the single-mission arm) or a failed save (panel closes, flag cleared, the game goes on). The save command's
    result is now read into a local first (`bool saved = st->Command(0x12f, &args) != 0;`): same in both modes.
* Not checked: whether the flag is part of the `.sav` (it is set before the save is written). If it is, a loaded
  "save and exit" save starts with the flag set: the PageFinal test covers that too.

### A3-G1-02 (B, `FixWarOverCareerInfo`, 1): list type 6 treated as "in progress"
* "Not checked: that Patrols_0.cfg still holds the section": moot, type 6 no longer reads it.
* Changed: `SH3/Pages/PageLoadCareer.cpp:22-25` (`LC_FINISHED`), `:163`, `:448`, `:633`. The load handler (:647) already
  knows type 6 and is unchanged.

### A3-G1-03 (B, `FixNewCareerCancel`, 1): "New career" resets before the confirmation
* Checked (verification's "medium" point: is record `idx`'s experience from Careers_0.cfg right in mode 1):
  `SaveCareer()` (`CareerUtils.cpp:1111-1199`) writes the `PATROL %03d` section of Patrols_0.cfg and the career section
  of Careers_0.cfg in one call, with `RECS.m_experience = g_playerExperience`; "Continue" takes the LoadCareer arm only
  when that Patrols_0 section exists; `LoadCareer` reads the record with `ReadCareerSectionFile(idx)` (key "Experience",
  `gameinfo.cpp:3295`). For the first patrol the value is the start renown (`PageCareerMain.cpp:370-379`), saved the
  same way. So the record is current whenever the arm runs.
* Changed: `SH3/Pages/PageCareerNew.cpp:14-15` (include + switch), `:75-99` (the four resets, days in base included,
  run after the "overwrite?" answer, still in front of `DeleteCurrentCareer`), `:122-125` (after `LoadCareer(.., 1)`:
  `g_playerExperience = m_careers[career][m_curPatrol].m_experience`).
* **Left**: the player-switch case of (b) (`PageSetPlayerName.cpp:166-181`: an existing player keeps the previous
  player's `g_playerExperience` until a LoadCareer in a mode other than 1). With the call-site form it is repaired
  when that player presses "Continue"; the emblem tab opened through another path before that still sees the old
  value. The full form is one line in `CGameInfo::LoadCareer` (`game/gameinfo.cpp:2326`), for the `game/` agent.
* Note: mode 3 with `idx == 0` sets the experience to 0 (`gameinfo.cpp:2328`), not the start renown: an original
  quirk outside this finding.

### A3-G1-04 (B, `FixStartYearBoatType`, 1): year change reads the previous year's flotilla list
* "Not checked: what `m_subs[6]` holds for GWX": moot, the stale list is no longer read.
* Changed: `SH3/Pages/PageCareerMain.cpp:323`, `:409-416`: `UpdateSubType()` after `UpdateFlotillas(true)` /
  `UpdateBase()` (ResetAlpha's order) instead of before.

### A3-G1-05 (B, `FixPatrolReportRank`, 1): patrol report prints the current rank
* Checked ("that `m_rank` of old records is always loaded"): `gameinfo.cpp:3304` reads "PlayerRank" for every record
  (default 10), `:3166` for a single one; `EvolvePlayerRank` (:1804) stores the new rank in the promotion patrol's
  record. `SaveCareerSection` (:2820) overwrites `m_rank` of the record it saves with the current rank, so a record
  re-saved later could carry a newer rank; I found no caller that re-saves an old patrol's record.
* Changed: `SH3/Pages/PagePatrolHist.cpp:10`, `:163-169`: the record's rank when it is 10..13, else the current one.

### A3-G1-06 (A): career menu writes month and year into the day text
* Changed: `SH3/Pages/PageCareerMenu.cpp:161-168`: under `StabOn` the three texts are written from `m_day` / `m_month`
  / `m_year` as `Action` does (month name only for 1..12).

### A3-G1-07 (A) and the two leads (PageTDC / ParseIntList)
* Changed: `SH3/Pages/PageTDC.cpp:170-171` (the cut only when the caption has 2+ characters), `:164` (a tube number
  outside 1..32 ends the list: `1 << (tube - 1)`; verification.md says 1..10, I kept every value that does not fault);
  `SH3/Pages/PageCaptainLog.cpp:50` (`m_page = 0` first); `SH3/Pages/MenuUtils.cpp:333-338` (`ParseIntList` steps over
  blanks and one sign under `StabOn`: "+2" / "-1" no longer loop for ever).
* The lead's "stop when the pointer did not advance" is not added: with the sign stepped over every other junk ends
  the loop already (`atoi` gives 0).

### A3-G1-08 (B, `FixRealismEscape`, 1): Escape keeps what "Back" discards
* Checked ("what PostEvent(1, 0x15) does"): `MenuGroup::PostEvent` (`menubase/menucontrols.cpp:916`) forwards to
  `g_MenuEventSink->Message` (sounds / log); it does not call the page.
* Changed: `SH3/Pages/PageGameplaySettings.cpp:5-6`, `:33-40`. Not the proposed test in front of `MenuPage::Action`:
  the page notes `m_escPage && m_released[VK_ESCAPE]` before the call and reloads the settings after it only when
  the flag was cleared, i.e. when `MenuPage::Action` really took the Escape branch (it does not while `m_delay` runs).

### A3-G1-10 (B, `FixFastSecondClick`, 1): second press of a double click
* Checked ("whether the barracks page relies on the double-click key", "the list box's own path", "DLL-side
  readers"): the double-click slot `keys[6]` has **four** readers, all in `menubase/menucontrols.cpp`, three of them
  through the raw offset `sInput::Input + 0x41c` (which is why a grep for `keys[6]` finds one):
  1. `:1214` `MenuStatBmpArray` with `m_wheel` -> 0xaaaa0023 (the barracks' crew slots: **yes, the page relies on it**,
     `PageBarracks.cpp` case 0xaaaa0023);
  2. `:2054` `MenuCheckBox` with `m_134` -> 0xaaaa0023;
  3. `:3183` `MenuListBox` with `m_158` -> 0xaaaa0023 (`PageUboat.cpp` case 0xaaaa0023: buy / install);
  4. `:3577` `MenuHorizListBox`: `HasEvent(0) || keys[6]`: its arrows take the double click as a click already.
  No reader of `keys[6]` / `+0x41c` outside menubase in the whole source tree (DLLs included). Only two pages handle
  0xaaaa0023 (barracks, U-boat).
* Changed: `SH3/input.cpp:20-69` (state, `StabInputFrameStart`, `StabInputReset`, `StabDoubleClickConsumed`),
  `:220-234` (`SetKey`); `SH3/input.h:24-27`; `SH3/Main.cpp:170` (frame start), `:127` (reset on focus change);
  `SH3/Game.cpp:1409-1415`; `SH3/Pages/PageBarracks.cpp:67, :8797`; `SH3/Pages/PageUboat.cpp:43, :2984`.
  A WM_LBUTTONDBLCLK sets `keys[6]` as before and is remembered. If nothing took it during that frame (the two
  pages' 0xaaaa0023 handlers, or a horizontal list under the mouse: `Game.cpp`), the next frame starts with a left
  press, released one frame later unless the button is still held. `CS_DBLCLKS` and `menubase/` are untouched.
* Behaviour to expect and to try by hand: a double click on a toggle now toggles twice; a double click on a button
  that closes a box puts the second click on whatever lies under the mouse afterwards; a check box / stat bitmap /
  list with the double-click flag on a page that ignores 0xaaaa0023 gets the second click (nothing consumed it).

### A3-G1-11 (B, `FixOneFrameClick`, 1): press and release inside one frame
* Changed: same `input.cpp` / `Main.cpp` places. A key or button that went down in this pump keeps its level for
  the frame; its release is stored at the next frame start, after the `prevKeys` copy, so both edges are seen. A new
  press cancels a waiting release. Cost: the release of a key whose auto-repeat KEYDOWN falls into the same pump is
  one frame late. The rate at which the original loses clicks was not measured (needs a run).

### A3-G1-14 (A): screen saver restored only on a clean exit
* Checked ("whether the stage-2 crash handler exists and where"): `Utils/MiniDumper.cpp` has an unhandled-exception
  filter; not my file, **not hooked**: a crash still leaves the screen saver off until logoff.
* Changed: `SH3/Main.cpp:31-42`, `:212`, `:336`: under `StabOn` the restore is registered with `atexit` (covers the
  `exit(0)` paths). No new import expected: Main.cpp already has a static local with a destructor, which uses the
  same CRT `atexit`. `StabOn()` reads the ini itself, so the call in front of `CP_STARTUP` is safe.

### A3-G1-15 (B, `FixWoundedCounter`, 1): healing man lost with his compartment
* "Not checked: how often TickCategory runs; the 0x52 state": not settled (needs a run); not needed for the fix.
* Changed: `SH3/Pages/PageBarracks.cpp:60`, `RefreshCrewIfDue` `:3577-3584` (wounded = `kind == 1`: counter down and
  lost; otherwise lost when `kind != 2 && m_a0 >= 0`), and the three written-out copies call it: `RefreshAll` `:6226`,
  `:6240`, `UpdateCompartment` `:6620`.

### A3-G1-16 (B, `FixRestMarkMorale`, 1): rest mark never tests low morale for grades 3..8
* Checked ("every reader of `m_ac`"): the rest icons (:1592, :3517, :5558, :6242, :7246, :7253) and the watch
  rotation (`FindBusy` :2003, `BalanceGive` / `BalanceTake` :5858 .. :5983, :7345, :7380). No other effect.
* Changed: `PageBarracks.cpp:2937-2938`: `t = low * 1.1f`. The intended formula stays an inference.

### A3-G1-18 (A): name pool bound
* Changed: `PageBarracks.cpp:242`: `STAB_RET(pool->n >= 121)` in the inner loop.

### A3-G1-19 (A): ShowPoolList tests the wrong control
* "Not checked: whether a shown control with frame -1 takes mouse hits": not followed; the fix removes the case.
* Changed: `PageBarracks.cpp:1332`: `STAB_SEL(m_9dc[i]->m_current, m_95c[i]->m_current) == -1`.

### A3-G1-20 (A): BalanceGive scans on with `cats[c] == -1`
* "Not checked: the caller frames": not followed (which local sits below `counts[]` does not matter once the scan
  stops).
* Changed: `PageBarracks.cpp:5979-5980`: `if (StabOn() && cats[c] == -1) break;` at the end of the record loop.

### A3-G1-21 (B, `FixAftRoomCasualties`, 1): category 8 never causes casualties
* Changed: `PageBarracks.cpp:6647`: `cat < 9` with the switch on.

### A3-G1-22 (B, `FixDiveOfficerPost`, 1): dive with the first free post destroyed
* "Not checked: how often a compartment reaches 0.99; the stale `m_30[k]`": not settled; `DistributeSailors`
  refreshes the skills of touched categories afterwards, as verification.md notes.
* Changed: `PageBarracks.cpp:7150-7151`: a free post whose compartment is at 0.99 or more is skipped.

### A3-G1-23 (B, `FixHireOfficerPost`, 1): "Hire" tries posts 8, 9, 0 only
* "Not checked: asm of this function": the function carries a plain `// FUNCTION: SH3 0x0042c770` (no STUB / FITTED
  note), i.e. it is byte-matched; not disassembled again.
* Changed: `PageBarracks.cpp:6859-6865`: after 8 and 9, the first of posts 0..10 that is free and that the boat class
  shows (`g_crewSlotPos[g_CampaignMode][MapRankIndex(i)].x != 0`, as the promotion code).

### A3-G1-26 (B, existing `FixBarracksDisplay`): pool name line
* Checked ("why only three name lines for twelve rows"): `m_5e0[3]` / `m_5ec[3]` are filled for `i < 3` with entry
  `m_1330[list] + i` in every list (:1164-1170, :1285-1290): line i belongs to visible row i.
* Changed: `PageBarracks.cpp:7990-7995`: `if (k < 3)` hides line k.

### A3-G1-27, -28 (B, `FixWoundedBadge`, 1)
* Checked ("whether `m_5c` / kind are written to the crew file"): `m_5c` is the key "WasWounded"
  (`gameinfo.cpp:967 / :1050 / :1206 / :4766`). So with the fix a save and reload in port keeps the flag (the original
  wiped it at the first showing after the reload as well). **Value change in the crew file**: "WasWounded" stays
  yes until the next mission start (`InitCrewCounts` clears it) instead of flipping to no at the second showing.
  "The exact page flow of a real patrol end": not run.
* "Which medal name medal 4 has": not looked up.
* Changed: `PageBarracks.cpp:9829` (-27: the flag is kept once set), `:8178-8180` and `:8261-8263` (-28: only the
  medal's own slot is tested).

### A3-G1-29 (B, `FixBridgeDoubleClick`, 1)
* Checked ("that the drag path has no such rule"): `CountCategory(9 / 10)` is called only by the two double-click
  arms (:8900 ff., :9118 ff.) and by the watch-plan helpers (:2106, :7430-7465); the drop handlers do not call it.
* Changed: `PageBarracks.cpp:9118-9132`: the man's category (`GetCategoryUsed`) and the category version's tests.

### A3-G1-30 (existing `FixPromotedOfficerPost`)
* "Whether `m_d0` is saved": no key for it in `gameinfo.cpp`'s crew section; not followed further.
* Changed: `PageBarracks.cpp:8316-8319` (the added line is :8318): `d->m_d0 = false` in the existing block.

### A3-G1-31 (A): swaps store the target's category
* "Game.cpp's own removal of kind-2 figures; external tools reading NrComp": not followed.
* Changed: `PageBarracks.cpp:8745` (crew: `STAB_SEL(srcCat, dst)`), `:8526` (officer: `pk->id = mk`).
  **Value change**: the "NrComp" written for the man who comes back is now his real category.

### A3-G1-32 (A): station check-box widths
* "The settings page": not followed; the widths now have the "en" set before the switch.
* Changed: `PageBarracks.cpp:10541-10542`.

### A3-G1-35, -41 (B, `FixCoatingDisplay`, 1)
* Changed: `SH3/Pages/PageUboat.cpp:1232-1233` (-35: the shown price is `m_special[group].m_renown[i]`, what
  `InstallEquip` charges), `:3495-3501` (-41: for the two coating groups the row whose type id is the installed one;
  when none matches, the original choice stays).

### A3-G1-36 (B, `FixTorpedoStockReroll`, **0**, user decision)
* "Whether AdvanceCareerDays should count as a new draw": decided as: a new draw when the patrol number, the
  flotilla or the month changes (verification.md suggests the patrol number only; with that, torpedo types coming
  into service during a long refit would never show).
* Changed: `PageUboat.cpp:33`, `:41`, `FillTorpedoStock` `:1876-1878` (remembers what it drew for), tab 3
  `:2940-2948`. Not saved: after a restart or a career load `InitBoat` draws again, as before.

### A3-G1-37 (B, `FixTorpedoStockLines`, 1)
* Changed: `PageUboat.cpp:1856-1860`: `FillItemList` uses the buffer of the torpedo type (types 0..15), as
  `LoadTorpedo` and `FillTorpedoStock` do.

### A3-G1-38 (B, `KeepPrePatrolPurchases`, 1): option 1 of verification.md
* Checked: "when `m_prevPage` has the two values": not followed (the question 1973 is untouched; it stays partly
  true, the torpedo loadout is still lost: A3-G1-39). "Whether crew changes survive": mode 1 loads
  `Crew_Career_<n>0.cfg`, which `SaveCareer` writes in the same call (`CareerUtils.cpp:1156`): they survive.
  "LoadCareer rebuilds `m_compCrew`": confirmed, `gameinfo.cpp:2380-2412` (table, `CheckEquipmentCrewSlot(1..6)`, the
  stations of missing equipment). The `patrol - 1 == -1` lead of `PageCareerNew.cpp:134`: not followed.
* Changed: `PageUboat.cpp:35`, `:39`, `:2542-2548` (`InitBoatLoaded`), `:2557-2563` (the three resets are skipped only
  behind a LoadCareer; `UpdateBoatType(false)` still runs, it resets nothing); `PageUboat.h:171`; the two callers that
  follow a `LoadCareer`: `PageCareerNew.cpp:126`, `PageLoadCareer.cpp:656`. The other five `InitBoat` callers (new
  career, the paths without LoadCareer) are unchanged.
* **Changes how an old save loads** (WRITING_FIXES rule 1, accepted in the brief): a record-0 save now comes back with
  its stored equipment, guns and tower instead of the year's defaults. Also for an in-mission save of the first
  patrol (mode 3).

### A3-G1-40 (B, `FixPortDropSelection`, 1)
* Changed: `SH3/Pages/PageTorpedo.cpp:23`, `:1747-1763`: frame and info of the dragged slot in its own group, and
  `m_704` / `m_708` set to it (bounds 12 / 23 / 4).

### A3-G1-42
* Checked ("what SetBitmapChecked does with an empty name, where the picture would land"): `SetBitmapChecked`
  (`menucontrols.cpp:1149`) calls `SetBitmap` when the index exists; `MenuStatBmpArray::Draw` draws only when
  `m_mats[m_current]` is set, so the original shows nothing. Where it would land: see "Deviations".
* Changed: A part, `PageUboat.cpp:37` (`UB_NOPOS`), `:368`, `:402`, `:442`: a missing "Pos" key hides the control and
  returns (radar antenna, radar warning receiver, snorkel). B part (`FixSnorkelPicture`, 0), `:434-441`, `:446-451`:
  the keys "Pos", "Mat 0", "Crop 0" when the numbered ones are missing.

### A3-G1-43 (A): InitRoom writes the aft tubes at the overall tube number
* "External tools that read those keys": not followed.
* Changed: `PageTorpedo.cpp:574-579`: `m_aftTubes[aft]` (only `aft < 2`). **Value change** in "AftTubes0/1" and
  "ForeResIntern2/3" of the career record and the in-mission save.

### A3-G1-44 (A), A3-G1-45 (A)
* Changed: `PageUboat.cpp:1190` (`_findclose` after the loop), `:1053` (`NbPct` capped at 5), `:1074 / :1084 / :1094`
  (`j == 4 ||` in front of the next-point test).

### A3-G1-46 (B, `FixHudClockDate`, 1)
* "Where world x = 0 lies; FormatDate's handling": not settled. `FormatDate(unsigned short, ..)` (`MenuUtils.cpp:686`)
  takes the three numbers as given. Note verification.md's reservation (suggested 0 or leave: the log and the save
  names use the game date, the HUD date now differs from them near midnight); default 1 is the brief's.
* Changed: `SH3/Pages/PageLayout.cpp:937-944`, `:951-975`, `:979`: the hour wrap carries into day, month and year.

---

## New switches (for communitypatches.ini and GAMEPLAY_FIXES.md)

| name | default | ids | file(s) | ini comment |
|---|---|---|---|---|
| FixSaveExitFlag | 1 | A3-G1-01 | PageSaveInGame.cpp, PageFinal.cpp | `; "Save and exit": a later loss of the boat ends the patrol and career as usual; no exit after a refused or failed save (A3-G1-01). 1/0, default 1` |
| FixWarOverCareerInfo | 1 | A3-G1-02 | PageLoadCareer.cpp | `; Load career: a career that ended with the war shows its record and patrol report instead of "in progress" values (A3-G1-02). 1/0, default 1` |
| FixNewCareerCancel | 1 | A3-G1-03 | PageCareerNew.cpp | `; "New career" answered with "No" no longer resets rank, experience and emblem of the current career (A3-G1-03). 1/0, default 1` |
| FixStartYearBoatType | 1 | A3-G1-04 | PageCareerMain.cpp | `; New career: changing the start year takes the boat type from that year's flotilla list (A3-G1-04). 1/0, default 1` |
| FixPatrolReportRank | 1 | A3-G1-05 | PagePatrolHist.cpp | `; Patrol report: a promotion shows the rank given on that patrol, not the current one (A3-G1-05). 1/0, default 1` |
| FixRealismEscape | 1 | A3-G1-08 | PageGameplaySettings.cpp | `; Realism page: Escape discards unconfirmed changes as "Back" does (A3-G1-08). 1/0, default 1` |
| FixFastSecondClick | 1 | A3-G1-10 | input.cpp (+ Main.cpp, Game.cpp, PageBarracks.cpp, PageUboat.cpp) | `; The second click of a fast pair is no longer lost (double clicks on crew slots and equipment lists work as before) (A3-G1-10). 1/0, default 1` |
| FixOneFrameClick | 1 | A3-G1-11 | input.cpp (+ Main.cpp) | `; A click or key press shorter than one frame is no longer lost at low frame rates (A3-G1-11). 1/0, default 1` |
| FixWoundedCounter | 1 | A3-G1-15 | PageBarracks.cpp | `; A healing wounded man lost with his compartment leaves the wounded count (A3-G1-15). 1/0, default 1` |
| FixRestMarkMorale | 1 | A3-G1-16 | PageBarracks.cpp | `; "Needs rest" mark: low morale also counts for petty officers and officers (A3-G1-16). 1/0, default 1` |
| FixAftRoomCasualties | 1 | A3-G1-21 | PageBarracks.cpp | `; Type VII / IX: damage to the aft torpedo room can wound its crew like any other compartment (A3-G1-21). 1/0, default 1` |
| FixDiveOfficerPost | 1 | A3-G1-22 | PageBarracks.cpp | `; Diving: the bridge officer takes the next free post when the first one is in a destroyed compartment (A3-G1-22). 1/0, default 1` |
| FixHireOfficerPost | 1 | A3-G1-23 | PageBarracks.cpp | `; Barracks: "Hire" finds any free officer post, not only three of them (A3-G1-23). 1/0, default 1` |
| FixWoundedBadge | 1 | A3-G1-27, -28 | PageBarracks.cpp | `; Wounded badge: can be awarded after the barracks was opened twice, and to a holder of the front clasp (A3-G1-27, -28). 1/0, default 1` |
| FixBridgeDoubleClick | 1 | A3-G1-29 | PageBarracks.cpp | `; Barracks: double-clicking a man to the bridge follows the gun-crew rule by his station, not his slot number (A3-G1-29). 1/0, default 1` |
| FixCoatingDisplay | 1 | A3-G1-35, -41 | PageUboat.cpp | `; U-boat page: coatings show the price that is charged and highlight the installed one (A3-G1-35, -41). 1/0, default 1` |
| FixTorpedoStockReroll | **0** | A3-G1-36 | PageUboat.cpp | `; U-boat page: the base's torpedo stock is drawn once per stay, not at every click on the torpedo tab (A3-G1-36). 1/0, default 0` |
| FixTorpedoStockLines | 1 | A3-G1-37 | PageUboat.cpp | `; U-boat page: a torpedo stock line keeps its own text when another type is loaded (A3-G1-37). 1/0, default 1` |
| KeepPrePatrolPurchases | 1 | A3-G1-38 | PageUboat.cpp (+ PageUboat.h, PageCareerNew.cpp, PageLoadCareer.cpp) | `; Equipment bought before the first patrol is kept when the career is loaded again (A3-G1-38). 1/0, default 1` |
| FixSnorkelPicture | **0** | A3-G1-42 (B part) | PageUboat.cpp | `; U-boat page: the fitted snorkel is drawn on the boat picture (position not checked in game) (A3-G1-42). 1/0, default 0` |
| FixPortDropSelection | 1 | A3-G1-40 | PageTorpedo.cpp | `; Port torpedo loadout: after a drag and drop the dragged slot is the selected one (A3-G1-40). 1/0, default 1` |
| FixHudClockDate | 1 | A3-G1-46 | PageLayout.cpp | `; HUD clock: the date follows the local time shown (A3-G1-46). 1/0, default 1` |

Existing switches that got an addition: `FixLateWarQuit` (A3-SIDE-06), `FixBarracksDisplay` (A3-G1-26),
`FixPromotedOfficerPost` (A3-G1-30). `FixFlotillaLastDay` (A3-G1-09) is the other agent's.

Under `[Stability] Enabled` only (category A): A3-SIDE-17, A3-G1-06, -07 (+ the PageTDC / ParseIntList leads), -14,
-18, -19, -20, -31, -32, -42 (A part), -43, -44, -45.

## Compile risks (nothing was built)

* `PageGameplaySettings.cpp`: uses `g_MenuInput.m_released[VK_ESCAPE]` (menubase/menubase.h, menuruntime.h) for the
  first time in this file; `g_MenuFocus_p3` from the same headers is already used there.
* `Game.cpp`: `StabDoubleClickConsumed()` through `input.h` (included), `IsKindOf(0x411)` on a `MenuItem*`.
* `PageBarracks.cpp` / `PageUboat.cpp`: local prototype `void StabDoubleClickConsumed();` (C++ linkage, defined in
  `input.cpp`).
* `Main.cpp`: `atexit` (`<stdlib.h>` added); `__LINE__` values of the allocator calls below the insertions moved
  (allowed on this branch).
* `PageCareerNew.cpp`: new `#include "../../Stability/Stability.h"`.
* `re/tests/test_stab_switches.py` will fail until the ini and GAMEPLAY_FIXES.md rows exist.


## Default changes after this log (the user, 2026-11-27)

`FixFastSecondClick`, `FixHudClockDate`, `FixSnorkelPicture`: default 0 (the verifier's suggestion). The code and the ini have 0.
