# Second audit: the sh3.exe fixes (SH3, Menu, game, sh3commands, menubase, Mission, MissionEngine)

2026-11-27. The CONFIRMED / CONFIRMED-DIFFERENT findings of [verification.md](verification.md) (A2-EXE-*) and
[b_fixes.md](b_fixes.md) (A2-B-*) in the sh3.exe modules. Nothing was built or run (the build and the tests run
after all agents finish). Paths are relative to `src/silenthunter_root/silenthunter3/src/`; line numbers are those
of the working tree after the change. Every change carries its finding id in a comment. Every category A change is
under `[Stability] Enabled` (STAB_* macros or `StabOn()`), with the original statement as the Enabled=0 path; the
B changes sit inside their existing `STAB_FIX` switch, so switch off = v1.3. Line endings of every file kept
(checked per file: CRLF / LF counts as at HEAD).

## Changed

| Id | File:line | Change |
|---|---|---|
| A2-EXE-01 | `SH3/Pages/PagePatrolHist.cpp:262-263` | The `STAB_ORIG(sprintf(buf, fmt, ...))` that sat inside the `//` comment is its own statement on the next line: with Enabled=0 the label is written again (v1.3's `sprintf`). |
| A2-EXE-02 | `game/gameinfo.cpp:4739` | `LoadCrewConfig`: `STAB_DO(if (i != 1) g_crew[i].m_grade = StabClamp(...))`, as `LoadCrewFile`. Record 1's Grad (H.sie's BdU tonnage) is no longer clamped to 8 on a barracks close. |
| A2-EXE-04 | `SH3/Pages/PageFinal.cpp:405, :410` | The SH3A-05 bound counts a NULL objective name as 6 (`"(null)"`, what `sprintf` prints) instead of calling `strlen(NULL)`. |
| A2-EXE-05 | `game/gameinfo.cpp:4679-4685` | `GetSavedFilesPerPatrol`, fixes on: the save name is cut from `fd.name + 12` into `name` (StabCopy) instead of first copying the whole `crew_config_<name>.cfg` into the 32-byte `m_saves[n]` slot (which spilled past `m_saves[99]`). Off: the two original `strcpy`. The stored name is the same. |
| A2-EXE-07 | `SH3/Pages/PageTransfer.cpp:109-110, :136` | `FillFlotillas`: the career's current flotilla is taken once before the loop as `m_flotList[m_flotSel]` (index 0 when `m_flotSel` is -1 or out of 0..9), as `UpdateCareerAfterDays` does; SH3B-21 stores that (`m_ids[0] = stabCur`) instead of the stale / uninitialised `m_ids[m_flotSel]`. Enabled=0 still `exit(0)`. |
| A2-EXE-08 | `Mission/UnitUtils.cpp:354-366, :372` | `ShowGameMessage`, fixes on: a new local `StabCopyMsgText` copies the menu string as text: NULL (id past the table) gives "", `%%` gives `%` (what the original `sprintf(text, str)` printed), cut to 512. |
| A2-EXE-09 | `sh3commands/StabFmt.h:174-182` | `StabFmtCut`: a 512-byte stack buffer when the bound fits, `new[]` only above it. The port's per-frame renown line (`PageBarracks.cpp` `Action`, bound ~340) no longer allocates. Output unchanged. |
| A2-EXE-11 | `SH3/Pages/PageBarracks.cpp:5633-5662` | `RecoverCrew`: the removal test is the original's `<= -1.0f` again in both modes (SH3A-40's `< 0.0f` changed the draws in finishing cases). Fixes on: the first loop returns after a pass that ticked nobody, the second returns before a draw when no listed member has `m_a0 >= 0`. Both are exactly the cases in which the original looped forever; every finishing case runs as the original (same count, same `Random32` draws). |
| A2-EXE-12 | `sh3commands/StabFmt.h:62-76` | `StabFmtNeed`: a loop over the size prefixes of the VC7.1 CRT: `h`, `N`, `F` skipped, `l` and `w` mark wide (a wide `%s` is refused), `L` / `I` refused, repeated prefixes (`%lld`, `%hhs`) consumed. `%Ns` with an int now fails the check (plain text) instead of passing. Every stock string still passes (none uses these prefixes). |
| A2-EXE-13 | `SH3/Pages/PageShell.cpp:514, 521, 528, 535, 542, 549` | The six SH3B-39 guards are `(unsigned)m_288[k].m_type < sizeof(m_300) / sizeof(m_300[0])` (11) instead of `>= 0`: a mod gun id >= 11 no longer writes past `m_300[11]`. |
| A2-EXE-14 | `SH3/Pages/PageUboat.cpp:2823` | `ShowCampaign`: SetCampaign's SH3B-26 expression (`n < 12`, else an empty price; the year row clamped to `m_nbYears`). Enabled=0: the original `sprintf`. |
| A2-EXE-15 | `SH3/Pages/PageTDC.cpp:217, :234` | `UpdateMode`: `STAB_RET(!g_pSubWeapon \|\| !g_pSubWeapon->m_pTDC)` moved to the top, before the first dereference (`IsManualSpeed`); the later copy removed. |
| A2-EXE-16 | `SH3/Pages/PageLoadCareer.cpp:675` | Load arm (save type 3): the delete arm's `STAB_DO(if (!GetFileWriteTime(...)) { date1 = time1 = 0x7fffffff; }) STAB_ORIG(GetFileWriteTime(...))`: an unreadable date of the selected save makes no other save "newer", so nothing is deleted. |
| A2-EXE-17 | `SH3/Pages/PageNetSession.cpp:625, :739, :749` | Session page: `Fill` of the chat list only with `m_chatList` set; the Start arm returns when the net state, the local player or the sync object (0xab0440ba) is missing; `m_118->m_focusable` guarded. Enabled=0: the original statements. |
| A2-EXE-18 | `game/TerUtils.cpp:44-45` | `RleDecode16`: `STAB_RETV(len < 2, -1)` before the count is read. |
| A2-EXE-19 | `Menu/UnitPicker.cpp:335-336, :346-347` | `Pick`: the active-camera query (0xce48e009) runs only while a zoom-out is pending (`s_stabZoomCam` set) or just before a zoom-in is issued (to remember the camera), not on every call. Same results. (The address-reuse remark of the finding is theoretical and not changed.) |
| A2-EXE-20 | `SH3/Game.cpp:2233` | `CNetText::Serialize`, the confirmed half: after reading the first 1000 bytes of an over-long peer text, the rest is skipped in the stream (`pos += full - len`), or, when it would pass the end, the stream's error is set and the call fails, as the full read would have. The second half of the finding (`m_text[999] = 0` cuts a correct text) is NOT A BUG per verification.md and is unchanged. |
| A2-B-01 | `SH3/Pages/PageCareerHist.cpp:10, :76-78, :106-107, :117-143, :151-199`; `sh3commands/StabFmt.h:21, :23` | Career summary, fixes on: every ship line (`CH_SHIP`) and every flotilla line is formatted with `StabFmtCut` and appended with `StabCat`, cut to `ships[0x400]` / `flot[0x200]`; the final text is `StabFmtCut(m_textBuf, 0x400, CH_FMT, kinds, slen, CH_ARGS)` with `slen` the longest of the 22 string arguments, i.e. the text is printed into a heap buffer of the worst-case size and cut to `m_textBuf`. Whenever the text fits, the output is byte-for-byte the old `sprintf`'s. Enabled=0: the original `sprintf` calls (format and arguments shared through the `CH_FMT` / `CH_ARGS` macros). `StabFmtNeed`'s slot table grew from 16 to 64 (the summary passes 33 arguments; with the old limit the check would have refused the format and printed it as text). |
| A2-B-02 | `SH3/Pages/PageBarracks.cpp:6853, 6924, 6934, 8529` | FixFreeHiring, all four sites: `(g_5f5fac > 0.0f \|\| (STAB_FIX(FixFreeHiring) && cost > 0.0f)) && g_5f5fac < cost`. A recruit that costs 0 is hired at any renown (as the original); with positive renown the test is the original's; switch off = v1.3. |
| A2-B-03 | `SH3/Pages/CampaignUtils.cpp:472-480`; `SH3/Pages/CareerUtils.cpp:1024-1028` | FixDepartureBaseLookup, in the "home base not in the flotilla's list" case only: the stored departure point is written back only when it was ever set (`m_1d9e50 != 0 \|\| m_departurePointLat != 0`); a point never set (new career: 0 / 0) is not written, so the player submarine file keeps its last departure point, as the original's failed unit lookup left it. The no-base (`m_base == -1`) branch of `UpdateCareerRank` writes as before. Not covered: a point left in memory by a previously loaded career (non-zero, but foreign); telling that apart needs a "valid" flag set by every writer of these members (the lookups, PageFinal's foreign-port docking, Careers.cfg load, SH3B-23's transfer), which is beyond a minimal fix. |
| A2-B-06 | `SH3/Pages/PageFinal.cpp:275`; `SH3/Pages/PageUboat.cpp:2282` | SH3A-35: a flotilla base id without a menu string is no match (no `strcmpi(x, NULL)`); SH3B-32: no compare when string 0x4ee is missing. Both inside their B switches. |

## Left

| Id | Why |
|---|---|
| A2-EXE-10 | verification.md: no code fix needed. What remains is a documentation row in `SAVE_COMPAT_REVIEW.md` ("career file values differ between a transfer and the next patrol start, recomputed at patrol start"); not mine to edit (docs other than this log are out of scope). |
| A2-B-07 | No clear minimal fix: b_fixes.md only suggests "a neutral default (no upgrades, the entry's first tower row)". For a boat without a `SUBMARINE_AMMO` entry (idx 12) there is no table row whose tower type and mounts could serve as that default, and for a mission dated before `Year0` the choice between the nearest year row and "no upgrades" is a gameplay decision. Left as documented ("on a new career: what is in memory"); a decision for the user. |

Not mine (as assigned): A2-EXE-03, A2-EXE-06 (`Stability/StabFile.h`), A2-B-04, A2-B-05, every A2-MP / A2-SIM / A2-CPK.

## Notes for the build and tests

* `src/tests/sh3commands/test_commands.cpp` tests `StabFmt.h` (outside my directories, not changed). Suggested
  extra checks: `StabFmtNeed("%Ns", "d", 0) == 0`, `StabFmtNeed("%ws", "s", 5) == 0`,
  `StabFmtNeed("%lld %s", "ds", 3) == 17` (12 + 1 + 3 + the terminator), and a StabFmtCut call with more than 14 slots.
* Stage 3 (VS2022): the VS2022 CRT reads `ll`, `z`, `j`, `t` as sizes (`ll` = 8 bytes, two slots) and `%F` / `%a`
  as conversions; `StabFmtNeed` follows the VC7.1 rules (`F` a size prefix, `ll` one slot). Needs revisiting with
  the toolset change.
* A2-B-01's Enabled=1 path allocates one heap buffer of the worst-case size (about 22 x the longest string) per
  `FillText`; it runs on page refresh, not per frame.
