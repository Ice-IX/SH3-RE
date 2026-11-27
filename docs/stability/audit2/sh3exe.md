# Audit 2: sh3.exe modules (SH3, Menu, game, sh3commands, menubase, Mission, MissionEngine)

Scope: `git diff v1.3 HEAD` in `SH3/`, `Menu/`, `game/`, `sh3commands/`, `menubase/`, `Mission/`, `MissionEngine/`
(HEAD 7934581). Read-only: nothing was built or run. Paths are relative to
`src/silenthunter_root/silenthunter3/src/`; line numbers are HEAD's.

How it was read:

* `game/`, `Mission/`, `MissionEngine/`, `Menu/`, `menubase/`, `sh3commands/`, and in `SH3/`: `Game.cpp`, `Main.cpp`,
  the headers, `Pages/CampaignUtils.cpp` .. `PageAwards.cpp` and the first part of `PageBarracks.cpp`: by me, with
  the surrounding source.
* The rest of `SH3/Pages` (`PageBarracks.cpp` from line ~5390, `PageBinocular.cpp` .. `PageUboatAces.cpp`,
  `input.cpp`): by three delegated readers. Their findings are marked **(delegated)**. I re-read the code of
  A2-EXE-01, -04 and -09 myself; the other delegated findings are reported as they came, not re-verified by me.
* Every `StabFmt` / `StabFmtOk` / `StabFmtCut` call with a literal string id (88 of 107 calls) was checked by a
  script against the `en_menu.txt` of GWX and OneAlex Extended and GWX's `de` / `fr` files: no format fails its
  `kinds` string and no integer conversion lands on a string or double slot. The 19 calls with a variable id sit in
  generic helpers whose argument types are fixed by the code (checked by reading).

Counts: crash 3, corruption 1, wrong behaviour 6, Enabled=0 differs 1, perf 2, nit 7 (20 findings).

## Findings (most severe first)

### A2-EXE-01: Enabled=0 leaves the patrol list label unwritten (the STAB_ORIG is inside a comment) (delegated, verified)

* **Severity:** Enabled=0 differs (garbage text, possible read past a stack buffer)
* **Where:** `SH3/Pages/PagePatrolHist.cpp:262`; fix UI-12 / SH3B-12
* **What:** the line is
  `STAB_DO(StabFmtCut(buf, ...))   // UI-12: a checked format STAB_ORIG(sprintf(buf, fmt, ...m_number + 1))   // SH3B-12 ...`.
  The `STAB_ORIG(...)` is text of the `//` comment, so with the fixes off nothing writes `buf[28]`. v1.3 line 261
  is the plain `sprintf(buf, fmt, ...)`.
* **Trigger:** `[Stability] Enabled=0`, open the patrol history page with at least one patrol:
  `m_patrols->AddItem(buf)` gets uninitialised stack bytes for every line (garbage labels; a read past `buf` when
  it holds no NUL).
* **Confidence:** confirmed by reading. A search of the whole source tree for `// ... STAB_ORIG(` / `STAB_DO(` /
  `STAB_RET(` inside a trailing comment finds only this line.

### A2-EXE-02: LoadCrewConfig clamps crew record 1's Grad, which holds H.sie's BdU tonnage

* **Severity:** wrong behaviour, and it changes what is saved (WRITING_FIXES rule 1: H.sie's crew-record-1 data)
* **Where:** `game/gameinfo.cpp:4734` (`CGameInfo::LoadCrewConfig`); fix SH3A-46 / SH3A-13
* **What:** `LoadCrewFile` (line ~958) exempts record 1 (`if (i != 1)`), as SAVE_COMPAT_REVIEW's resolution says.
  `LoadCrewConfig` clamps every record: `STAB_DO(g_crew[i].m_grade = StabClamp(g_crew[i].m_grade, 0, 8))`. The
  review lists this site as "templates", but `LoadCrewConfig` reads whatever `g_crewIni_a` holds, and it is called
  from `CPageBarracks::OnClose` (`SH3/Pages/PageBarracks.cpp:10821`) on every close of the barracks page. In a
  career `g_crewIni_a` is the career's crew file (the load and the two save functions at gameinfo.cpp:950, 1035,
  1191 re-create it from that file). Record 1's Grad is live H.sie state: `CommunityPatchState.h:149`
  `bduLastTonnage`, used by `CPHsieRadio.cpp:85`.
* **Trigger:** a career with a BdU tonnage above 8 stored (any patrol report sent), save, visit and leave the
  barracks: `g_crew[1].m_grade` becomes 8, the next BdU reply computes from tonnage 8, and the next save writes
  `Grad=8`.
* **Confidence:** the unexempted clamp and the call from OnClose are confirmed by reading; that `g_crewIni_a`
  holds the career file at that moment is plausible (read from the create/save sites, not traced through every
  path).

### A2-EXE-03: default-on gameplay switches change the replay of an in-mission save made without them

* **Severity:** wrong behaviour (save compatibility / determinism)
* **Where:** `MissionEngine/MissionEngine.cpp:14-16, 431, 488-498, 517-533` (MIS-28 FixTrafficSkipAfterRemoval),
  `Mission/MisEvTrigObj.cpp:106-113` (MIS-18), `Mission/CrewAI.cpp:1793, 1902` (MIS-61),
  `Mission/MisTargeting.cpp:813-819` (MIS-62), `:687-698` (MIS-73), `Mission/MisTDC.cpp:546-551` (MIS-72),
  `Mission/CampaignRadioMessages.cpp:434-449` (MIS-31), `game/gameinfo.cpp:2175-2182` (SIM-207)
* **What:** an in-mission load replays the message log with the saved seed (GROUNDWORK 5, items 9-10), so the
  simulation must come out the same. These switches default to 1 and change simulation results. The clearest is
  MIS-28 in `DoInitialEvolve`: after a unit is removed during the initial fast-forward, the next unit is now also
  given `UpdateRandomWaypoints` / `RandomizeWithDistance`, so the seeded random sequence shifts for everything
  after it (GAMEPLAY_FIXES MIS-28 says "the random sequence also shifts", yet "No save-format change"; MIS-18 and
  MIS-61 say "no save impact").
* **Trigger:** an in-mission save written by 1.4b, GWX, v1.3 or this build with other switch values, loaded with
  the defaults: traffic positions, trigger times and gun-crew targets during the replay differ from the saved run.
  The same holds in multiplayer when peers use different values (documented only for MIS-18, MIS-28, GC-06).
* **Confidence:** plausible. The code changes are confirmed; how much of the difference the `.isf` state then
  overwrites was not established.

### A2-EXE-04: FillResults faults on an objective without a name (delegated, verified)

* **Severity:** crash (regression; needs mod / mission data)
* **Where:** `SH3/Pages/PageFinal.cpp:404` and `:409`; fix SH3A-05
* **What:** the new bound test calls `strlen(o->m_name)` unguarded; the same expression guards a NULL
  `MenuStr(...)` (counted as 6). The original `sprintf("%s -> %s\n", NULL, ...)` printed "(null)".
* **Trigger:** a mission objective without an `ObjName` key (`CObjective::Load` stores `StrDup(NULL)` = 0) in
  state 0 or 1 when the final page fills its results.
* **Confidence:** the NULL dereference is confirmed by reading; that such an objective reaches the page without
  faulting earlier is plausible.

### A2-EXE-05: the save list still overflows m_saves at the 100th entry

* **Severity:** corruption (low likelihood)
* **Where:** `game/gameinfo.cpp:4678` (`CGameInfo::GetSavedFilesPerPatrol`); fix GW-GetSavedFilesPerPatrol
* **What:** `m_saves` is `char[100][0x20]` (gameinfo.h:172). The check lets a file name of up to 47 characters
  through (`strlen(fd.name) >= 12 + 4 + 0x20` rejects), and the next statement still copies the whole
  `crew_config_<name>.cfg` into the 32-byte slot before the shortened name replaces it. For n < 99 the spill lands
  in the next slot (harmless). For n == 99 up to 16 bytes go past the array: `m_nEvents` (rewritten after the
  loop), `m_6dd0` (ChangedRank), `m_6dd4` (NbDaysInBase) and 4 bytes of the next SPatrol record or of the heap.
* **Trigger:** 100 or more saves in one patrol folder, the 100th listed having a name of 16..31 characters.
* **Confidence:** confirmed by reading.

### A2-EXE-06: StabCleanSaveLeftovers removes or renames files it did not create

* **Severity:** wrong behaviour (possible loss of a user's backup files)
* **Where:** `Stability/StabFile.h:64-92`, called from `game/gameinfo.cpp:4670` and
  `SH3/Pages/PageLoadInMission.cpp:117`; MP-04 support code
* **What:** in the current save folder every `<x>.<ext>.bak` and `<x>.<ext>.tmp` whose `<ext>` is a save extension
  (sav, isf, psc, rsf, cfg, map, ...) is deleted, or for a `.bak` without its final file renamed into place,
  whoever made it. There is no marker that the file is a leftover of this build's own replace.
* **Trigger:** a player keeps `MySave.sav.bak` or `crew_config_MySave.cfg.bak` next to the save (a hand-made
  backup or a tool's), then opens the load or save list of that patrol: the backup is deleted, or, when the
  original is missing, becomes a listed save.
* **Confidence:** confirmed by reading (the behaviour); how common such files are is a guess.

### A2-EXE-07: SH3B-21 takes the current flotilla from a stale array (delegated)

* **Severity:** wrong behaviour (mod data only)
* **Where:** `SH3/Pages/PageTransfer.cpp:134` (with 118, 132); fix SH3B-21
* **What:** the fix is `m_ids[0] = cur`, but `cur` is `m_ids[m_flotSel]` read inside the `for k` loop; at k = 0
  only `m_ids[0]` has been refreshed, and the constructor does not set `m_ids`. Line 132 has already set the
  career's `m_flotSel = 0`.
* **Trigger:** no flotilla active at date + 28 days while `m_flotSel != 0` on entry (a modded Flotilla.cfg):
  `m_ids[0]` is stale or uninitialised, the icon frame is `garbage - 0x386`, a later transfer indexes
  `m_flotillas[garbage - 0x386]`.
* **Confidence:** reported as confirmed by reading by the delegated reader; not re-verified by me.

### A2-EXE-08: ShowGameMessage still faults on a missing string and no longer formats

* **Severity:** crash (not a regression: the original faults too), plus a small output change
* **Where:** `Mission/UnitUtils.cpp:358`; fix MIS-27
* **What:** `StabCopy(text, GetMenuString(id), sizeof text)` dereferences a NULL source; `GetMenuString` returns 0
  for an id outside the table (`CMenuStrings::GetString`, menumanagers.cpp:652). The other UI-12 sites use
  `StabFmtPlain`, which takes NULL. Also, the original `sprintf(text, str)` turned `%%` into `%`; the copy shows
  `%%`.
* **Trigger:** `ShowGameMessage` with an id at or past the string count (a shortened `*_menu.txt`).
* **Confidence:** confirmed by reading.

### A2-EXE-09: one heap allocation per frame in port (delegated, verified)

* **Severity:** perf
* **Where:** `SH3/Pages/PageBarracks.cpp:11489` (`CPageBarracks::Action`); fix UI-12
* **What:** `StabFmtCut(m_314, sizeof(m_314) /*100*/, MenuStr(0x56), "f", 0, (double)g_5f5fac)`. `StabFmtCut` adds
  310 to the bound for each `'f'` argument, so the bound always exceeds 100 and the `new char[n]` / `vsprintf` /
  copy / `delete[]` path runs every time. The original was one `sprintf`.
* **Trigger:** Enabled=1, any time in the port menus: one new/delete per frame. The same pattern at `:10944` and
  `:8343` runs once per event.
* **Confidence:** confirmed by reading.

### A2-EXE-10: SH3B-23 changes saved departure values under the master switch only (delegated)

* **Severity:** wrong behaviour (category A changing state in a non-faulting case)
* **Where:** `SH3/Pages/PageTransfer.cpp:219-220`; fix SH3B-23
* **What:** with Enabled=1 a transfer stores `Long[j]` / `Lat[j]` into `m_1d9e50` / `m_departurePointLat`; v1.3
  left `m_1d9e50 = m_departurePoint[j][1]` and did not touch the latitude. Both are copied into the career record
  by `SaveCareer` (`CareerUtils.cpp:1132-1133`).
* **Trigger:** transfer, then a career save before the next patrol start: Careers.cfg holds other
  DeparturePointLong/Lat than v1.3 writes (recomputed at patrol start, so harmless in practice).
* **Confidence:** code confirmed by the delegated reader; which actions save in that window was not traced.

### A2-EXE-11: SH3A-40 changes the casualty draw in a case that did not hang (delegated)

* **Severity:** wrong behaviour (category A; mod data only)
* **Where:** `SH3/Pages/PageBarracks.cpp:5641` (`RecoverCrew`); fix SH3A-40
* **What:** an entry is now dropped at `m_a0 < 0` instead of `<= -1`. The original hangs only when every
  remaining entry is in (-1, 0); with a mix it finishes, and the fix then changes the rounds and the number of
  `Random32()` draws.
* **Trigger:** fractional hit points (a modded Basic.cfg or an edited crew file); stock integer values cannot
  reach it.
* **Confidence:** reported as confirmed by the delegated reader; not re-verified by me.

### A2-EXE-12: StabFmtNeed does not know three size prefixes of the VC7.1 printf

* **Severity:** crash (deliberately odd format strings only)
* **Where:** `sh3commands/StabFmt.h:63-102`; fix UI-12
* **What:** the check handles `h`, `l`, `L`, `I`. The VC7.1 CRT also takes `w`, `N` and `F` as size prefixes: a
  `%ws` reads its argument as a wide string, `%Ns` / `%Fs` are `%s`. The check treats `%w`, `%N`, `%F` as "not a
  conversion" and the following letter as text, so no argument slot is counted or type-checked. Stage 3 note: the
  VS2022 CRT adds `ll`, `z`, `j`, `t`, `%a`, which the check also reads as text.
* **Trigger:** a mod's menu string with `%Ns` where the call passes an int (kinds `"d"`): the check passes and
  `sprintf` dereferences the number. With `"s"` the output length is not counted.
* **Confidence:** plausible (the check's handling is confirmed by reading; the CRT behaviour is from memory of the
  VC6/7 `output.c`, the source was not at hand).

### A2-EXE-13: a second-pass bound in SH3B-39 is half (delegated)

* **Severity:** nit (mod data)
* **Where:** `SH3/Pages/PageShell.cpp:513-548`; fix SH3B-39
* **What:** the guard is only `m_288[n].m_type >= 0`; `m_300` is `CShellRow[11]`, so a gun id of 11 or more still
  writes past it (11 lands in `m_434`, 20 and up reach the `m_534[]` pointers).
* **Trigger:** a mod gun id above 10 (stock ids are 0..10).
* **Confidence:** code confirmed by the delegated reader; the trigger plausible.

### A2-EXE-14: sibling site of SH3B-26 left (delegated)

* **Severity:** nit
* **Where:** `SH3/Pages/PageUboat.cpp:2823` (`ShowCampaign`); fix SH3B-26
* **What:** the same lookup as `SetCampaign` (line 1555, which got `i < 12` and the year clamp):
  `g_subAmmoCfg[n].m_renown[g_startYear - g_subAmmoCfg[n].m_year[0]]` with `n == 12` possible and the year row
  unclamped.
* **Trigger:** a boat without a SUBMARINE_AMMO entry, or a career year outside the table: a read past the table,
  a garbage price shown.
* **Confidence:** reported as confirmed by the delegated reader.

### A2-EXE-15: the GA-15 guard in UpdateMode comes after the dereference (delegated)

* **Severity:** nit
* **Where:** `SH3/Pages/PageTDC.cpp:233` (line 217); fix GA-15
* **What:** `STAB_RET(!g_pSubWeapon || !g_pSubWeapon->m_pTDC)` follows line 217's unguarded
  `g_pSubWeapon->m_pTDC->IsManualSpeed()`.
* **Trigger:** no targeting helper or TDC while the TDC page is active: the fault at 217 remains.
* **Confidence:** reported as confirmed by the delegated reader.

### A2-EXE-16: SH3B-06's zeroed outputs make an unguarded caller delete more (delegated)

* **Severity:** nit (rare fault case; the original compared against uninitialised values)
* **Where:** `SH3/Pages/PageLoadCareer.cpp` ~676 (the Load arm, save type 3), with `CareerUtils.cpp:1090`
* **What:** on a failed `GetFileWriteTime` the outputs are now 0; the delete arm (line 495) sets `0x7fffffff` on
  failure, the Load arm does not, so every other save of the patrol passes `date2 > date1`.
* **Trigger:** the selected `.sav` cannot be opened at that moment (a sharing violation) after command 0xc9
  succeeded: the later saves' files are deleted.
* **Confidence:** plausible (delegated reader).

### A2-EXE-17: GB-04 / GB-15 guards incomplete in the session page (delegated)

* **Severity:** nit (faults only where the original faulted)
* **Where:** `SH3/Pages/PageNetSession.cpp:738-748`, `:627/:637`
* **What:** the Start button arm still uses `state->GetPlayerCount`, `GetLocalPlayer()->m_id`,
  `GetLocalObject(0xab0440ba)->Begin` and `m_118->m_focusable` unguarded; `ResetAlpha` guards
  `m_chatList->m_focusable` and then passes `m_chatList` on.
* **Confidence:** reported as confirmed by the delegated reader.

### A2-EXE-18: RleDecode16 reads the count before the length test

* **Severity:** nit
* **Where:** `game/TerUtils.cpp:44`; fix SIM-204
* **What:** `short n = *(short *)src; STAB_RETV(len < 2, -1)`: with one byte left the read takes one byte past the
  source block before the test returns.
* **Trigger:** a mask stream cut in the middle of a count.
* **Confidence:** confirmed by reading.

### A2-EXE-19: one extra game query per frame for FixCrewHoverZoom

* **Severity:** perf (small)
* **Where:** `Menu/UnitPicker.cpp:335`; fix GD-13
* **What:** `CUnitPicker::Pick` now calls `Query(0xce48e009, 0, 0)` on every call when the switch is on (default
  1), also when nothing is hovered. `s_stabZoomCam` is compared by address only, so a freed camera whose address
  is reused would still receive the zoom-out.
* **Confidence:** confirmed by reading (the call); the address reuse is theoretical.

### A2-EXE-20: SerializeBytes leaves the rest of an over-long chat text in the stream

* **Severity:** nit
* **Where:** `SH3/Game.cpp:2232` (`CNetText::Serialize`); fix SH3A-03
* **What:** a peer length above `sizeof(m_text)` is cut to it and only that many bytes are read; the remaining
  bytes of the message stay in the stream for whatever is read next. Also `m_text[sizeof - 1] = 0` cuts a text of
  exactly 1000 characters by one.
* **Trigger:** a peer sending a length above 1000 (a hostile or broken client).
* **Confidence:** confirmed by reading; what follows in the stream was not traced.

## Checked, no issue

Layout dependence (today's crash class):

* `game/Sea.cpp` / `SeaFFT.cpp`: every `movaps` operand is covered. `g_seaDisp`, `g_seaSlope_b2`,
  `g_seaHeight_a7` (the only arrays passed to `g_seaFFT2D`, Sea.cpp:197-199), `g_seaTmp0_g7`, `g_seaTmp1_m2`,
  `g_seaTwiddle_p0`, `g_sseSign`, `g_sseLast` are all `__declspec(align(16))`. No other SSE aligned access, no
  `0x4xxxxx`-`0x6xxxxx` literal used as a pointer, in the seven modules.
* GD-20 (`Menu/MapGrid.cpp`): with the switch on no read leaves a table; switch off reads past
  `g_t5288a0`..`g_t528910` into the next table of the same file, as WRITING_FIXES describes.
* Header changes: `CrewData.h` (`f_5fd860[44]` + pad), `GameShared.h` (`m_flotList[10]` + pad), `PageBarracks.h`
  (`m_694[36]`) keep size and later offsets. `PageMessage.h` `m_stabLabels` and `PageNetSession.h`
  `m_startFailed` are initialised and nothing depends on the sizes (delegated). `PageUboat.h` `m_bac[8]` (+8):
  no raw-offset access to the later members anywhere in the tree (delegated).
* `Stability.cpp`: `StabOn()` and the switch cache have no static-initialisation dependency.

Fix ids reviewed without a finding:

* **sh3commands:** UI-04, UI-12 (all sites), UI-25, UI-26, UI-45, UI-46, SH3A-32, SH3B-48.
* **menubase:** UI-05, UI-06, UI-07, UI-08, UI-10a/b, UI-11, UI-13, UI-14, UI-16, UI-32, UI-35, UI-48.
* **MissionEngine:** MIS-01, MIS-08, MIS-11, MIS-29 (MIS-28: see A2-EXE-03).
* **game:** SIM-201..206, SIM-208..218, SIM-220..228, SH3A-23, SH3B-38, GB-08, GW-DeleteFiles, GW-LoadCrewFile,
  GW-CMsgList::Load, the Sea alignment.
* **Mission:** MIS-03, -04, -05, -07, -08, -10, -13..-17, -20, -21, -23, -25, -26, -32..-35, -38, -57..-60,
  -63..-67, -69, -71, -76, -77, GA-09.
* **Menu:** UI-01, UI-12, UI-15, UI-20..24, UI-27, UI-29, UI-30, UI-33, UI-34, UI-36, UI-39, UI-41..44, GD-13
  (logic), GD-17..20, GA-14, MIS-49, MIS-67.
* **SH3 (mine):** SH3A-01, -02, -03, -04, -09, -12..-21, -25, -27, -28, -30, -33, -34, -37, GB-03, GB-10, GA-15,
  KRN-70, SH3B-06 (the function).
* **SH3/Pages (delegated):** SH3A-05..08, -10, -11, -22, -26, -29, -31, -35, -38, -39, -41..-61; SH3B-01..05,
  -08..-20, -22, -25..-35, -37, -41, -42, -44..-47, -49, -50, -52; GA-01..08, GA-10..13, GA-16, GA-17;
  GB-01..07, GB-09, GB-12..18; UI-09; apart from the findings above.

Hot paths: the switch reads are one cached test (`StabOn()` is a call into Stability.cpp, `STAB_FIX` a static);
no file I/O or logging was added to per-frame code other than A2-EXE-09 and A2-EXE-19.

Cross-module notes (not audited here): `Stability/StabFile.h` (A2-EXE-06) is shared with FileManager and
Multiplayer; `CareerUtils.cpp:1227` still has an unconditional `exit(0)` for the SH3B-21 condition (delegated
note); the multiplayer rule that peers need the same switch values is documented for three switches only.
