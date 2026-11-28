# Audit 3: review of the third fix round (`git diff 999c9e8 HEAD -- src dist`)

2026-11-27. Read-only review of the code written for the findings of [verification.md](verification.md)
(logs: [fixes_dlls.md](fixes_dlls.md), [fixes_sh3.md](fixes_sh3.md), [fixes_game.md](fixes_game.md),
[fixes_saveset.md](fixes_saveset.md)). Nothing was built, run or edited. Every finding was checked by reading the
code at HEAD (587d9c4) and, where `Enabled=0` / switch-off matters, against `git show v1.3:<path>`; the
reconstruction fixes were compared with the original DLLs (`vanilla\steam`, capstone), one sh3.exe function with
`vanilla\sh3.exe.vanilla` and our object under `build\b_full`. Paths are relative to
`src/silenthunter_root/silenthunter3/src/`.

**Result: no crash, no corruption, no save-format change beyond the documented key, and no behaviour-changing
`Enabled=0` / switch-off difference found.** The 13-file save set holds at every failure and crash point I traced
with this build's own Multiplayer.act. Twelve findings, all low or nit; the first four are the ones worth a
decision.

Counts: crash 0, corruption 0, wrong behaviour (low) 4, off-path deviation (nit, last bit) 1, pre-existing but
newly relevant (low) 1, nit 6.

## Findings

### A3-REV-01: with a foreign Multiplayer.act the save is not all-or-nothing, and one crash window is worse than v1.3 (low)

* **Severity:** wrong behaviour (mixed save set), only with a Multiplayer.act that is not this build's (unsupported
  by WRITING_FIXES.md, but `StabFinishSideFiles` exists for exactly this case)
* **Where:** `Stability/StabFile.h:315-329` (`StabFinishSideFiles`), `SH3/Pages/PageSaveInGame.cpp:352-360`
  (`StabSideEnd`), `Stability/StabFile.h:372-420` (the cleaner)
* **Fix:** A3-FIX-01
* **What is wrong:** sh3.exe and its objects write the nine side files as `.sh3tmp` whenever the rule holds; a
  foreign Multiplayer.act (the original's, GWX's) writes `.rsf .psc .isf .sav` in place and commits nothing. Then:
  1. Crash (or kill) after the save command has returned and before / inside `StabFinishSideFiles`: the core is
     the new save, the side files still wait as temporaries. The next `StabCleanSaveLeftovers` sees no `.sh3bak`
     and deletes them (`StabDiscardSaveSet`). Result: new `.sav` with the old crew file, map and lists; for a new
     name no `crew_config_<name>.cfg` at all, so the save is not in the career list (`GetSavedFilesPerPatrol`
     lists the crew files) and `PageLoadCareer.cpp:655` refuses it. v1.3 had every file in place at that point.
  2. Crash inside `StabReplaceFile` of one side file: its `.sh3bak` plus the later temporaries make the recovery
     roll that one file back and drop the rest: the side files before it are new, the rest old, the core new.
  3. The command fails after the foreign DLL has overwritten part of the core: `StabSideEnd(false)` removes the
     side temporaries, so the damaged core stands next to the old side files (v1.3: next to the new ones; broken
     either way).
* **Trigger:** GWX's or the stock Multiplayer.act next to this sh3.exe, and a crash in the window of case 1 (a few
  file operations long).
* **Suggested:** either drop the pretence (document that the guarantee needs our Multiplayer.act and let the
  cleaner *finish* side temporaries of a set whose four core files exist and have no temporary), or have sh3.exe
  ask the DLL once whether it commits the set (e.g. a `GetStat` id) and write the side files in place when not.
* **Confidence:** confirmed by reading (not run)

### A3-REV-02: FixLateWarQuit's "Finished" may not reach Careers.cfg (low)

* **Severity:** incomplete fix
* **Where:** `SH3/Pages/PageCampaign.cpp:265-272`
* **Fix:** A3-SIDE-06
* **What is wrong:** the new block sets `m_5c8 / m_5c9` of the last record and calls
  `CAREER->SaveCareer(last, false)`, which writes through `g_careersIni`. PageFinal does
  `ReInitCareerFile(NULL)` in front of its member `SaveCareer` (`PageFinal.cpp:248-249`); this block does not.
  `PageLoadCareer.cpp:81` and `:598` leave `g_careersIni` destroyed (no file name); with it in that state
  `SaveCareerSection` sets its keys in an empty object and `SaveFile` writes nothing. The summary page is shown,
  the career is open again after a restart.
* **Trigger:** a path to "Start patrol" on which nothing reloaded `g_careersIni` since the load-career page. In
  the flows traced (LoadCareer, patrol end) it is loaded; nothing at the call site guarantees it.
* **Suggested:** `CAREER->ReInitCareerFile(0)` first, as PageFinal (it re-reads the records: set the two flags
  after it).
* **Confidence:** plausible (the missing reload confirmed; a real path that hits it not shown)

### A3-REV-03: FixFastSecondClick + FixOneFrameClick: a double click inside one message pump gives one click (low)

* **Severity:** wrong behaviour, only with both switches on (`FixFastSecondClick` is default 0)
* **Where:** `SH3/input.cpp:38-55` (`StabInputFrameStart`), `:220-234` (`SetKey`)
* **Fix:** A3-G1-10 with A3-G1-11
* **What is wrong:** DOWN, UP, DBLCLK, UP in one pump: frame N sees the left button down (the release waits in
  `s_stabUp`). At the start of frame N+1 the loop applies the release (`keys[1] = 0`) and the pending double
  click sets `keys[1] = 1` again in the same call, after the `prevKeys` copy. Frame N+1 therefore sees no edge:
  the first click's release and the second click's press cancel out.
* **Trigger:** a fast double click at a low frame rate on a control that does not take 0xaaaa0023. Better than
  v1.3 (no click at all), not what the two fixes promise together.
* **Suggested:** when a release was applied for `VK_LBUTTON` in this call, keep the double click pending one more
  frame.
* **Confidence:** confirmed by reading (traced by hand)

### A3-REV-04: FixPortTorpedoLoadout=1 can change the values of existing career keys (low / nit)

* **Severity:** deviation from the documented "only the key PortTorpedoLoadout changes"; no functional effect found
* **Where:** `SH3/Pages/PageTorpedo.cpp:314-317` (`s_portForce` -> `m_8c8 = -1`), the rebuild below it
  (`:383-470` write `m_career->m_aftResExtern / m_foreResExtern / m_foreResIntern / m_foreResExtra / m_foreTube /
  m_aftTubes / m_aftResIntern` and `m_tubeCounts`), `SH3/Pages/CareerUtils.cpp:1177` (`RECS.m_foreTubeSlot = ...`)
* **Fix:** A3-G1-39
* **What is wrong:** with the switch on every `LoadCareer` forces the next `UpdateRoom` in port to rebuild the
  room. The rebuild writes the year's default table into the career arrays that `LoadCareer` has just filled from
  the record (`gameinfo.cpp:2468-2490`), and `::SaveCareer` then writes those into `ForeTube%d`, `AftTubes%d`,
  `ForeResIntern%d` ... With the switch off no rebuild happens when the page was already built for the same boat
  and year in this session, and the keys keep the record's values. `StabPortApply` restores `m_28` and the
  controls only, not the arrays. So the file can differ from a switch-off file in more than the one key.
* **Trigger:** switch on; in one session open the torpedo tab in port, then load (load-career page) a record of
  the same boat type and year whose `ForeTube%d` ... are not the year's defaults (a record written at a patrol
  end holds the previous patrol's start loadout), open the tab, leave the career menu.
* **Effect:** none found: nothing reads these keys back except `LoadCareer` into the same arrays, which
  `InitRoom` overwrites at the start of the patrol. The original game does the same rebuild after a program
  start. The ini comment and fixes_saveset.md ("No other key changes its value") should say so, or the forced
  rebuild should save and put back the seven arrays.
* **Confidence:** confirmed by reading (the code path); the file difference itself not produced

### A3-REV-05: the 0x97A (end fire tube) receiver indexes the tube array with the peer's byte unchecked (low, not new)

* **Severity:** out-of-bounds read / write through a peer message; pre-existing, but A3-SIM-01 makes the byte a
  real index
* **Where:** `SH3Sim/SubTorpedoSys.cpp:1101` (`&w->m_pTubes[(signed char)...->m_b38]`); the 0x978 / 0x979 arms at
  `:1075`, `:1085` have the SIM-106 bound
* **Fix:** A3-SIM-01 (neighbouring path)
* **What is wrong:** before A3-SIM-01 our sender put 0 or 1 into this byte, so the missing bound could only be
  reached by a foreign peer. Now the byte is the tube index as in the original, and the third receiver is the one
  without `STAB_RETV(index < 0 || index >= w->m_nTubes, 1)`.
* **Trigger:** a malformed or version-mismatched EndFireTube message in multiplayer.
* **Confidence:** confirmed by reading

### A3-REV-06: FixMineDepthBand off is not v1.3 to the last bit (nit)

* **Severity:** switch-off deviation, last bit of a float (micrometres of mine depth)
* **Where:** `game/MineFields.cpp:120-121`
* **Fix:** A3-G2-05
* **What is wrong:** `float ry = RANDOM_PERCENT();` in front of the `STAB_FIX` test makes the compiler store the
  draw as a float across the switch call. Our object: `fstp dword [esp+0x18]` / `call` / `fld dword [esp+0x18]`
  (`MineFields.obj`, `CMineItem::Place` +0x197..+0x1a0). The original keeps the value on the x87 stack
  (`sh3.exe.vanilla` 0x50b8d1 `fsub [0x520628]`, then the multiplies and `fstp dword [esp+0x68]`, no store in
  between). At the game's 64-bit precision (verification.md section 2) the extra rounding moves the stored depth
  by one ulp in a share of the mines, switch off included.
* **Suggested:** evaluate the switch first (`bool fix = STAB_FIX(FixMineDepthBand);` above the draw) and write
  `(fix ? RANDOM_PERCENT() + 50.0f : RANDOM_PERCENT())` as one expression, or accept it with the other 1-ulp rows.
* **Confidence:** confirmed (both disassemblies read)

### A3-REV-07: a read-only side file now refuses the whole save (nit, documented)

* **Severity:** category A changes a non-faulting case (WRITING_FIXES rule 4); stated in fixes_saveset.md
* **Where:** `Stability/StabFile.h:252` (`part[i] && !StabCanReplace(fin)` for the nine side files)
* **Fix:** A3-FIX-01
* **What is wrong:** v1.3 saved with a write-protected `crew_config_<name>.cfg`, `.map`, `.msf` or message list
  and silently kept the old file; with the fixes on the save fails with "save failed". Consistent with A2-MP-08
  for the `.sav`, but it is a new refusal and belongs in FIX_STATUS / PLAYTEST (the log asks for that; not done).
* **Confidence:** confirmed by reading

### A3-REV-08: statements added outside any gate (nit, all without effect on the original path)

* **Where / what:**
  * `SH3/Game.cpp:1411-1415`: a virtual `IsKindOf(0x411)` on the hovered / focused control in every frame with
    the double-click slot set.
  * `SH3/Pages/PageUboat.cpp:1876-1878`: `s_stabStockKey[1] = m_flotList[m_flotSel]` (with `m_flotSel == -1` it
    reads the member in front of the array; value unused when the switch is off); `:2943-2944`: an extra
    `GetStartInfo` per click on tab 3.
  * `SH3/input.cpp:220-234`, `StabInputFrameStart` (a 256-entry loop per frame), `SH3/Main.cpp:127`,
    `SH3/Pages/PageBarracks.cpp:8797`, `SH3/Pages/PageUboat.cpp:2984`: bookkeeping; with both switches off
    `keys[]` is written exactly as in v1.3 (traced).
  * `game/gameinfo.cpp:5996` (`s_stabHitBase` in `Serialize`), `:1178`: a static only read under the switch.
  * `SH3/Pages/PageTorpedo.cpp:176-177`, `SH3/Pages/PageSaveInGame.cpp:407 / 413 / 438` (`s_stabCareerSave`).
* **Confidence:** confirmed by reading

### A3-REV-09: a tube index is stored in a `bool` member (nit, stage 3)

* **Where:** `SH3Sim/SubTorpedoSys.cpp:1034, 1039, 1055` (`*(char *)&x->m_b38 = (char)p1`), read back as
  `(signed char)o->m_b38` at `:1075, :1076, :1085, :1101`
* **Fix:** A3-SIM-01
* **What is wrong:** equals the original bytes with VC7.1. A `bool` object holding 2..5 is undefined in C++;
  VS2022 may normalise the read (WRITING_FIXES rule 5). `KGun.cpp:309` has the same pattern. Suggested: declare
  the member `char` in the three tube messages.
* **Confidence:** confirmed by reading; the VS2022 effect is a suspicion

### A3-REV-10: the address annotation of `InitBoat` sits on the new wrapper (nit)

* **Where:** `SH3/Pages/PageUboat.cpp:2538-2548`: `// FUNCTION: SH3 0x0045f1f0` and the comment block now head
  `InitBoatLoaded`; `InitBoat` below has none.
* **Fix:** A3-G1-38
* **Confidence:** confirmed by reading

### A3-REV-11: dist/communitypatches.ini comments (nit)

* **Where:** `dist/communitypatches.ini`, the "third audit" block
* **What is wrong:** names and defaults agree with the code for all 141 switches (script over every
  `STAB_SWITCH`; no switch has two defaults in two TUs; every "default n" in a comment equals its value). Wording
  only:
  * 22 comments carry the id twice ("... (A3-G1-21). (A3-G1-21). 1/0, default 1").
  * `FixMineDepthBand`: "...; off: makes every minefield more dangerous" reads as if *off* did that; meant is
    "default off: on makes every minefield more dangerous". `FixMedalExperienceSum` has the same "(off: ...)" form.
  * `FixPortTorpedoLoadout`: see A3-REV-04 for "one extra key".
* **Confidence:** confirmed by reading

### A3-REV-12: stale documentation (nit, not code)

* `docs/stability/GAMEPLAY_FIXES.md:190`: the COL-78 row still says default 1 (`:121`, the code and the ini
  say 0).
* `docs/stability/GAMEPLAY_FIXES.md:157` and `:1938`: the description of `FixPortTorpedoLoadout` is the
  "where in the ini" cell of the agent's table ("[Stability]`, with FixLargeMessages / ...") instead of what the
  switch does.
* `fixes_sh3.md` gives default 1 for `FixFastSecondClick` and `FixHudClockDate`; `fixes_game.md` gives 1 for
  `FixContactRangeNoise`. Code and ini have 0 for all three.

## Checked and found correct

### The save set (A3-FIX-01, A3-FIX-02), with this build's Multiplayer.act

* **Rule:** `StabSaveSetUsesTmp` is asked with the same two strings by all four writers (`PageSaveInGame.cpp`
  `m_saveDir` / `m_name` -> `SSaveArgsK` -> `p->m_pPath` / `m_pFile` -> `InstantSave(msg, path, file)`), so they
  agree. Longest name `<dir>/crew_config_<name>.cfg.sh3tmp` <= 255: accepted by `CIniFile::CreateIniData` /
  `SaveFileAs` (0x100) and `fopen`; `SaveFileAs` writes through its own `.sh3tmp.sh3tmp` only up to 252 and
  directly above, so no name over MAX_PATH is opened. `crew` (backslash) and `StabSetPath` (slash) name the same
  file. Buffers: `tmp[0x400 + 8]`, `name[MAX_PATH + 8]`, `path[1024]`, `StabSetPath` 0x800.
* **Enabled=0:** `StabSaveSetUsesTmp` is 0, so `StabSideBegin` returns 1 without touching a file,
  `StabSideCrew` is `SaveCrewFile(0, crew)`, `SaveGame`, `CMapTools::Save`, `CGameInfo::InstantSave` and
  `CPageModeC::Load` format the original names; statement order as v1.3 (compared). `Command` returns `bool`, so
  the new local changes nothing.
* **Same final files:** crew file = copy of the old file + `SaveCrewFile`'s read-modify-write (nothing written
  when unmodified: the copy is the old bytes; no old file: written from scratch as before); `.msf` the same
  `ConvertFile`; lists only when a message is active (else the old file stays, no temporary, not part of the
  commit); `.map` deleted-then-written becomes "empty temporary = remove the old one", also when several
  `CMapTools` objects save in turn (the last one decides, as in v1.3). `g_crewIni_a` keeps the temporary's name
  afterwards; every user starts with `Destroy` / `CreateIniData`.
* **Commit / rollback, each failure point:** pre-check refuses before anything is touched (a `.sh3bak`, a missing
  core temporary, an unwritable final; nothing is removed there any more). Step 1 failure: only files already
  moved have a `.sh3bak` (or a marker) and go back. Step 2 failure at file i: files moved in go back to their
  temporaries, every `.sh3bak` is restored, markers remove nothing but themselves; the consumed empty `.map`
  temporary is not needed again. A rename back that fails ends in `StabRecoverSaveSet` and a 0 result; the
  caller discards. New name: nothing is left (markers), no `crew_config_<name>.cfg` without a `.sav`.
* **Crash points:** before step 1 (temporaries only): removed, old set. In step 1 (also inside a marker write):
  all temporaries present -> everything with a `.sh3bak` back. In step 2 (also right after the `.map`
  temporary was removed): at least the `.sav` temporary is left -> new files back to temporaries, old ones
  restored, then discarded. After step 2 / in step 3: no temporary -> the `.sh3bak` files go, new set. A crash
  inside the recovery or inside the commit's own rollback repeats to the same end (traced for each order).
  `StabIsNoFileMark`: 9-byte marker, a cut marker, an empty file except the `.rsf`'s; an 11-byte read buffer, no
  overrun.
* **Refusals:** `StabSideBegin` (sh3.exe, before the first file) and `CPageModeC::Load` (before `SaveAs`) refuse
  while a `.sh3bak` of the name is left; the page shows "save failed" and writes nothing; `s_stabSetTmp` is
  reset on every exit. `s_stabCareerSave` stays 2 on these paths, so "Save and exit" does not leave.
* **Cleaner:** `crew_config_<x>.cfg` and the twelve extensions map to set `<x>` (names with dots handled by the
  last dot); CIniFile's inner `*.sh3tmp.sh3tmp` falls to the plain delete; both list readers
  (`gameinfo.cpp:4827`, `PageLoadInMission.cpp:117`) run it before listing; the list filter requires names ending
  in `.cfg` / `.sav`.
* **PageModes.cpp:** `tmpSet` from the shared rule; recovery (not discard) before `SaveAs`, so sh3.exe's two
  temporaries survive; every `goto fail`, the broken-`.isf` path and a failed commit discard all 13.

### FixPortTorpedoLoadout (A3-G1-39)

* **Off = v1.3:** every new statement in `UpdateRoom`, `InitRoom`, `LoadCareer`, `SaveCareerSection`,
  `SetCrewConfig`, `DeleteCurrentCareer` is under `STAB_FIX`; the changed `else { if (...) {...} }` in
  `UpdateRoom` is the original with the switch off; `SaveCareerSection`'s parameter only got a name. Both
  declarations of the switch are 0.
* **On:** the key is written only for `flag == 0 && idx == m_curPatrol` (the one caller with 0 is
  `::SaveCareer`, Careers_0.cfg); 768-byte buffers hold the longest text (577); `StabPortParse` bounds its array
  and the number size; `LoadCareer`'s `section` is not used again after the new `sprintf`. State machine traced:
  load -> forced rebuild -> apply only for the same patrol, boat type, version and six counts; capture before a
  rebuild only when the page shows this patrol's port arrangement; `InitRoom` captures what goes to sea; at sea
  and in game modes other than 1 nothing is captured or applied; patrol end, new career, deleted career, single
  mission forget it; `s_portPage` is cleared in the destructor. Index ranges of `StabPortApply` match the
  controls (12 / 23 / 4). See A3-REV-04 for the one inexact claim.

### sh3.exe pages (fixes_sh3.md)

A3-G1-01 (the three `SAVE_AND_QUIT` uses and the page's clears; off = v1.3), -02, -03 (both parts; `LoadCareer`
mode 1 has only the "Continue" / load-list callers, so the record read is current), -04 (off = v1.3), -05, -06,
-07 with the PageTDC / ParseIntList leads, -08, -10 / -11 (no stuck key: focus change resets, a made press is
released the next frame; `PageMessage.cpp`'s modal loop runs the frame start too; both off = v1.3), -14 (one
`atexit`, no double restore), -15 (the three written-out copies keep their v1.3 code when off), -16, -18 .. -23,
-26 .. -32, A3-SIDE-17, -35, -36, -37 (index < 0x10), -38 (the flag lives only inside `InitBoatLoaded`), -40
(bounds 12 / 23 / 4; off = the original statement), -41, -42 (both parts), -43 (`aft < 2`; off = the original
store), -44, -45, -46 (month lengths, leap year, carries both ways).

### game / Menu / Mission / menubase / sh3commands (fixes_game.md)

A3-G2-01 (three overrides of an existing virtual), V-01 (`exit(0)` left only without flotilla data or with
`Enabled=0`; the skipped branch leaves list, selection and base as they are; the tick costs one scan per 10 s),
A3-G2-02, -03, -04, -05 (see A3-REV-06), -06, -09, -11, -12 (the inner `if` is braced, so the `else` belongs to
the switch test; `Insert` sets date and time of every linked record), -13 / V-03 (`Attach`, `ReadUnit`,
`CopyToUnit` are NULL-safe; same file form), -14, -15, -16, -17, -18 (the recursion of `LoadCareerList` keeps
the right rank), -19 (the reset equals the state after a program start for a first-patrol career, whose
Patrols.cfg does not exist yet; `LoadCareer` re-reads the record from Patrols_0.cfg), -21 (the same test, boat
and settings as SubCmd's case), -22, -23, -25, A3-G1-09, A3-G1-17 (the hit base traced for load / reload / same
value / reset sequences against `PageBarracks.cpp:1674, 11412-11422`).

### DLLs (fixes_dlls.md), against the original images

A3-KES-03 (0x10008170: two `fstp dword`, `cmp`, `sete`), A3-KES-01 (0x10001bf7 / 0x10001c07; the three callers
agree), A3-COL-01 (0x10009f05-21), A3-SIM-01 (0x1002b7c6 / 0x1002b804 / 0x1002b8a8 plain byte stores; `m_b39`
is a `setne` in the original too), A3-COL-02 (0x10011ca9-bd: a float widened to double pushed for `%s`, low
dword always 0, default = the current factor; the off path's literal key is that behaviour; switch declared
once, 0), A3-COL-08 (0x10003d6a), V-02 (0x10007255-6c, NaN included), A3-SIDE-01 (Enabled=0 = v1.3 text at both
sites), A3-SIDE-02 (limits exact; the refusal draws the same three `Random32()` the accepted path draws; whole
statement under `STAB_DO`), A3-SIDE-03 (off = v1.3's statements; `m_bStage2Ours` cannot take our own write for
ClipPlane's; one TU; class created inside the DLL only), A3-FIX-03 (Enabled=0: 200 x 15 ms and the handle
closed in `StartLoad` as v1.3; on: handle per object, closed once, zeroed by the copy constructor, 30 s cut-off),
A3-KES-02 (`MS_PRESENT` is a complete `if`; destroy only without a texture target), A3-SIDE-13 (fill from `n` to
`numVertices` of a new array only).

### Interactions between agents

* `PageSaveInGame.cpp` (A3-G1-01 + A3-FIX-01 / -02): every early return of `SaveCareerGame` leaves
  `s_stabCareerSave` = 1 or 2 and `s_stabSetTmp` false; the "Save and exit" test runs after `StabSideEnd`.
* `MapTools.cpp` (A3-G2-13 + A3-FIX-01): `CMapWaypoint::Save` attaches before the tool writes into the
  temporary's ini; the ini object is destroyed before the "nothing written" test.
* `gameinfo.cpp` (game + save-set agents): `FixNewCareerCancel` is declared with 1 in both TUs and both
  assignments give the same value; `LoadCareerList`'s rank restore does not touch `LoadCareer`.
* `PageTorpedo.cpp` (A3-G1-40, -43 + A3-G1-39): the port snapshot uses `m_28` only, so the corrected
  `m_aftTubes` store and the drop selection do not meet it.
* `PageBarracks.cpp`: `GetValue1feaa0`'s new meaning agrees with the page's `m_2624` handling.

## Not verified (suspicions, no finding)

* `SH3/Pages/PageCareerMain.cpp:413-416` (A3-G1-04 on): `UpdateSubType()` after `UpdateFlotillas(true)` indexes
  `m_flotillas[m_flotList[m_flotSel] - 0x386]`; a start year without any flotilla would give index -1 - 0x386.
  `UpdateBase()` and `ResetAlpha` have the same exposure in v1.3; stock and GWX have flotillas for every start
  year. Mod data was not checked.
* `SH3/Pages/PageGameplaySettings.cpp:36-39` (A3-G1-08): a child control that consumed Escape without leaving
  the page would also trigger the revert; none found on this page.
* A3-G1-17 in multiplayer: if `CGameInfo::Serialize` is also used to stream state to a client, hits arriving
  that way move the base and are not counted for morale there (the agent's own note).
* A crash that leaves a save set half committed, followed by a session with `Enabled=0` that saves over the same
  name in place, followed by `Enabled=1`: the recovery then mixes that newer file with restored old ones. Needs
  three steps by hand; not followed further.
* Run-time behaviour of everything (nothing was run): the MSAA switch-off, the reflection restore, the 30 s music
  cut-off, the double-click handling on the barracks and U-boat pages, msvcr71's "(null)".
* `src/tests` (changed, not reviewed) and the docs beyond the three stale rows above.

## Coverage

Read in the changed regions with their context, each against v1.3 where an off path exists:
`Stability/StabFile.h` (whole), `Stability/Stability.h`, `FileManager/IniFile.cpp` (SaveFileAs, SaveFile,
CreateIniData, constructor), `Multiplayer/PageModes.cpp` (`CPageModeC::Load`), `Multiplayer/Client.cpp`,
`SH3/Pages/PageSaveInGame.cpp`, `PageTorpedo.cpp`, `PageUboat.cpp / .h`, `PageBarracks.cpp`, `PageCampaign.cpp`,
`PageFinal.cpp`, `PageCareerMain.cpp`, `PageCareerMenu.cpp`, `PageCareerNew.cpp`, `PageLoadCareer.cpp`,
`PagePatrolHist.cpp`, `PageGameplaySettings.cpp`, `PageLayout.cpp`, `PageTDC.cpp`, `PageCaptainLog.cpp`,
`MenuUtils.cpp`, `CareerUtils.cpp`, `SH3/input.cpp / .h`, `Main.cpp`, `Game.cpp`, `game/gameinfo.cpp`,
`game/MineFields.cpp`, `Menu/MapTools.cpp / .h`, `NavMap.cpp`, `PeriscopeView.cpp`, `RadioReports.cpp`,
`SoundSM.cpp`, `Mission/MisContacts.cpp`, `MissionGenerator.cpp`, `menubase/menucontrols.cpp`,
`sh3commands/InOutCmd/SoundCmd.cpp`, `SubCmd.cpp`, `EnvSim/VisualDamage.cpp`, `Kernel/KernelImpl_D3D.h`,
`Load.cpp`, `MultiSample.cpp`, `SH3Collisions/ColisionableObject.cpp`, `DamageEffects.cpp`,
`SH3CollisionEffects.cpp`, `SH3ZonesProps.cpp`, `SH3Controllers/WaterReflection.cpp / .h`,
`SH3Sim/SubTorpedoSys.cpp`, `SH3Sound/SdMusic.cpp`, `Sound/Playlist.cpp / .h`, `SSource.cpp`,
`dist/communitypatches.ini`.

Binary evidence: the seven reconstruction fixes against `vanilla\steam\Sound.act`, `SH3Collisions.act`,
`SH3Sim.act` (addresses above); `CMineItem::Place` in `vanilla\sh3.exe.vanilla` (0x50b740) against
`build\b_full\tus_cp\...\game\MineFields.obj`. `vanilla\steam\sh3.exe` itself is not readable at the game's
addresses (wrapped), so no other sh3.exe function was compared; none of the sh3.exe changes is a reconstruction
fix.

Scratch files: `C:\Users\imthe\AppData\Local\Temp\claude\audit3_review\`.
