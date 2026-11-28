# audit3 fix round: the in-mission save set, the port torpedo loadout, LoadCareer mode 1

Ids: A3-FIX-01, A3-FIX-02, A3-G1-39, A3-G1-03 part (b). Paths are relative to
`src/silenthunter_root/silenthunter3/src/`; line numbers are those of the working tree after this round.

**Nothing was built, run or tested** (the brief forbids it). The changed files were read back and checked for
balanced braces / parentheses and unchanged line endings (all LF except `Menu/MapTools.cpp`, CRLF, kept). No
compiler has seen the code: see "Compile risks" at the end. No commit by me (the snapshot loop commits on its own).

Changed files: `Stability/StabFile.h`, `Multiplayer/PageModes.cpp`, `SH3/Pages/PageSaveInGame.cpp`,
`SH3/Pages/PageTorpedo.cpp`, `game/gameinfo.cpp`, `Menu/MapTools.cpp`, `src/tests/Stability/test_stab_file.cpp`.

## New switch (for communitypatches.ini, GAMEPLAY_FIXES.md, FIX_STATUS.md)

| name | default | id | files | where in the ini |
|---|---|---|---|---|
| FixPortTorpedoLoadout | **0** | A3-G1-39 | PageTorpedo.cpp, gameinfo.cpp | `[Stability]`, with FixLargeMessages / FixSaveWindowMessages (the fixes that change what a save contains) |

`FixNewCareerCancel` (default 1, A3-G1-03) is not new: `gameinfo.cpp` now declares the same switch a second time for
part (b). Its ini comment can stay; a possible addition: "...; "Continue" also restores the experience after a
change of player".

Proposed ini text:

```
; !! WARNING: SAVE COMPATIBILITY. With FixPortTorpedoLoadout=1 the career file gets one more entry: the key
; !! PortTorpedoLoadout in the section [CAREER nnn] of the current patrol in data\cfg\Careers\<player>\Careers_0.cfg.
; !! The original sh3.exe / GWX, and this build with the switch off or with [Stability] Enabled=0, load such a
; !! career normally: they ignore the key, show the default loadout after a restart (the original behaviour) and
; !! keep the key in the file without updating it. If you then switch it on again, the old arrangement comes
; !! back only when nothing has changed the renown since and the boat is the same; otherwise it is dropped.
; !! Nothing else in the career or in an in-mission save changes. Back up your careers before switching it on.
; The torpedo loadout you arrange (and pay for) in port is saved with the career and restored after a restart
; of the game, a visit to the museum and a change of the year in port. Without it the torpedo room goes back
; to the year's default loadout in those cases while the renown stays spent. After a patrol the room starts
; with the default loadout, as always (A3-G1-39). 1/0, default 0
FixPortTorpedoLoadout=0
```

---

## A3-FIX-01 (A): a refused / failed / rolled-back save leaves the old side files too

### Checked first ("Not checked" of verification.md)

* *"whether a crew file written mid-patrol differs in a way that visibly breaks an older `.sav`"*: yes.
  `CGameInfo::SaveCrewFile` (`game/gameinfo.cpp:1106-1160`) writes, per man, `NrComp` (the station), `Morale`,
  `Fatigue`, `HealthStatus`, `WasWounded`, `HitPoints`, `Experience`, rank, qualifications, medals. The save's
  `.isf` does not carry any of that: `CPageNetObject::Serialize` (`SH3/Pages/PageBarracks.cpp`, "MessageNet save/load
  of the page's crew state") carries the casualty counters and the per-compartment values only. Both loaders read
  the crew file before the save command (`PageLoadCareer.cpp:663`, `PageLoadInMission.cpp:208`). So an old `.sav`
  next to a later crew file loads with the later stations, fatigue, wounds and deaths against the old counters.
* How each side file is written (decides what "byte-identical" needs):
  * crew file: `SaveCrewFile` **reads the existing file first** (`g_crewIni_a.CreateIniData(file)`), sets its keys
    in it and saves. Keys and comments the file already has stay, and nothing is written when nothing changed. A
    temporary therefore has to start as a copy of the old file.
  * `.msf`: `CReplayConverter::ConvertFile` (`Multiplayer/Replay.cpp:964`), a plain copy of the mission file;
    written only for a single mission (`SaveGame(true)`), not for a career save.
  * six message lists: `CMsgList::Save` (`gameinfo.cpp:347`) writes **only when a message is active**; otherwise
    the old file of that name stays (original behaviour).
  * `.map`: `CMapTools::Save` deletes the old file, then writes through `CIniFile::SaveFile(false)`. Every tool
    writes at least `PointsNb`, so the file is written whenever a tool exists; without one the old file is gone and
    none is written.
  * `CIniFile::SaveFileAs` refuses names of 256 characters or more when the fixes are on, and writes through its
    own `<file>.sh3tmp` (so a temporary of ours is written through `<file>.sh3tmp.sh3tmp`).
* Callers: `ISaveLoad::InstantSave` is called only from `CPageModeC::Load` (`PageModes.cpp:546`); command `0x12f`
  only from `PageSaveInGame.cpp` (two places); the arguments are the page's own `m_saveDir` / `m_name` pointers
  (`SSaveArgsK` = `SSavePaths`), so every writer sees the same two strings. The other eleven `InstantSave`
  implementations write no file. The replay save (`0x130`, `SaveReplay`, the Replays folder) is another path and
  is not touched.
* The career save list is built from `crew_config_*.cfg` (`gameinfo.cpp` `GetSavedFilesPerPatrol`), the in-mission
  load list from `*.sav`: both must not see a half set.

### Form chosen

The first of the brief's two forms: every side file is written as `<file>.sh3tmp` and is part of the same commit,
rollback and recovery as the four core files. ("Move aside and back" cannot keep the three per-file rules above
apart after a crash.)

### What changed

`Stability/StabFile.h` (the save-set part, `:92-411`, is rewritten):

* `:119-123` the set is 13 files: `crew_config_<name>.cfg`, `.msf`, `.map`, `.hlm .nav .wea .rad .son .wat`, then
  the core `.rsf .psc .isf .sav` (the `.sav` still last). `StabSetPath` (`:134`) builds the names.
* `:129` **`StabSaveSetUsesTmp(dir, name)`**: the one rule every writer asks. On when the fixes are on and the
  longest temporary name (`<dir>/crew_config_<name>.cfg.sh3tmp`) is shorter than 0x100. **Changed limit**: before,
  the rule was "`<dir>/<name>.psc.sh3tmp` under 260"; now `strlen(dir) + strlen(name) + 24 < 256`. Saves whose
  path is between about 232 and 247 characters are now written in place (the original way, as the longer ones
  always were). The reason is CIniFile's 0x100 limit for the crew file's temporary.
* A side file is optional: without a temporary it is not part of the commit and stays as it is (the message
  lists' and the `.msf`'s original rule). `.map`: a zero-length `<name>.map.sh3tmp` means "this save has no map
  file": the commit removes the old one and moves nothing in (the original's delete-then-write).
* `StabCommitSaveSet` (`:239-294`): pre-check over all 13 (core temporaries present, every file that gets replaced
  writable, no `.sh3bak` left: A3-FIX-02); step 1 moves the old files aside; a file that has **no old version**
  gets a small marker as its `.sh3bak` (`SH3NOFILE`, `StabWriteNoFileMark :157`), so that a rollback, also the
  one after a crash, removes the new file instead of leaving it (a new name leaves nothing behind; a new `.hlm`
  does not stay next to the old `.sav`); step 2 moves the temporaries in; step 3 removes the `.sh3bak` files.
* `StabRecoverSaveSet` (`:199-236`): same rule as before (a temporary left = step 2 unfinished = everything back;
  none left = the new set stays), over 13 files, with the marker handling (`StabRestoreBak :189`) and the
  A3-FIX-02 correction below.
* `StabDiscardSaveSet` (`:299`) removes all 13 temporaries and now returns the recovery's result.
* `StabFinishSideFiles` (`:315`): for sh3.exe after a successful save command. With this build's Multiplayer.act
  no temporary is left and it does nothing; if the save was written by a Multiplayer.act without the set commit
  (the original's, GWX's) the waiting side files are put in place one by one, so sh3.exe does not depend on the
  DLL being ours.
* `StabCopyFile` (`:333`), `StabFileEmpty` (`:145`): fopen family only.
* `StabCleanSaveLeftovers` (`:372-411`): the side files' extensions and `crew_config_<x>.cfg` are recognised as
  members of set `<x>` and go through `StabDiscardSaveSet(".", <x>)` (recovery, then the temporaries). Other
  `.sh3tmp` / `.sh3bak` files as before.

`SH3/Pages/PageSaveInGame.cpp`:

* `:4` include; `:312-361` `s_stabSetTmp`, `StabSideBegin` (asks the rule, runs `StabDiscardSaveSet` first so no
  leftover of an earlier save of the name is committed with this one), `StabSideCrew` (copies the old crew file to
  the temporary, then `SaveCrewFile(0, <crew>.sh3tmp)`), `StabSideEnd` (failed: discard; saved:
  `StabFinishSideFiles`).
* `:363-380` `SaveGame`: the `.msf` goes to `<name>.msf.sh3tmp`; a failed `.msf` write or a failed command
  discards the set.
* `:420-424`, `:437` `SaveCareerGame`; `:523-528` the single-mission arm of `Message`.

`game/gameinfo.cpp:246-254` `CGameInfo::InstantSave`: the six lists to `<file>.sh3tmp` under the rule.

`Menu/MapTools.cpp:34` include, `:988-1009` `CMapTools::Save`: the `.map` to `<file>.sh3tmp` under the rule; the
empty marker when nothing was written.

`Multiplayer/PageModes.cpp:486-490`: `tmpSet` is `StabSaveSetUsesTmp(...)`.

`src/tests/Stability/test_stab_file.cpp`: new `TestSideFiles` (refused, rolled back, read-only side file, commit
with optional files, the empty `.map` marker, discard, `StabFinishSideFiles`, `StabCopyFile`, the path-length
rule) and three more leftover cases in `TestCleanLeftovers` (cut in step 2 with side files and a marker, cut in
step 3, a new name cut in step 2). One existing case had to change: `crew_config_y.cfg.sh3tmp` next to set `y`'s
`.sh3bak` files now means "y's commit had not finished" (it was an unrelated ini temporary before), so that case
uses the name `u`. Not compiled, not run.

### Behaviour

* Normal save: the final files are the same bytes as before (crew file from the copy of the old one; `.msf` the
  same copy; lists and map written by the same code under another name, then renamed).
* `Enabled=0`, or a path too long for the rule: every writer writes in place, the original.
* Refused / failed / rolled back: all old files of the name stay, no new one appears, also for a new name (no
  `crew_config_<name>.cfg` without a `.sav`). Not changed: `SaveCareerGame` still adds a new name to the list and
  to `m_saves[]` before the command (original, verification.md notes it).
* **New refusal**: a read-only `crew_config_<name>.cfg`, `.map`, `.msf` or message list now refuses the save like
  a read-only `.sav` does (A2-MP-08's rule applied to the whole set). Before, that file was silently not updated.
* Left open, on purpose: a crash while a "no old file" marker is being written (a few bytes, step 1) leaves an
  empty or short `.sh3bak`; it is treated as a marker, except for the `.rsf`, whose old file may really have been
  empty, so there an empty `.rsf` can appear where none was (harmless: nothing reads it).

### For the docs (not edited by me)

`fixes_saves_mp.md` "returns 0 with the old set in place" is now true for the whole save. FIX_STATUS: A3-FIX-01
done; the changed path-length limit and the new read-only refusal belong there. PLAYTEST: a save over an existing
name with a write-protected `.sav` must leave `crew_config_X.cfg`, `X.map`, `X.hlm` ... untouched.

---

## A3-FIX-02 (A): stale `.sh3bak` removed before all checks passed; failed recovery ignored

### Checked first

* *"the stale-`.sh3bak` precondition (rename back fails) was only reasoned (outside lock)"*: the mechanism is
  what the existing native test already uses (`test_stab_file.cpp`, "the last old file cannot be moved": a handle
  opened without delete sharing makes `rename` fail). A test for exactly this case is added (a held `.sh3bak`:
  `StabDiscardSaveSet` returns 0 and keeps the temporaries; after the handle is closed it finishes). Not run.
* The second half verification.md describes (`StabRecoverSaveSet` moving good old finals to `.sh3tmp`) is real in
  the old code and is fixed here too.

### What changed

* `Multiplayer/PageModes.cpp:504-509`: `if (tmpSet && !StabRecoverSaveSet(...)) goto fail;` in front of `SaveAs`.
  (Recovery only, not the discard: sh3.exe has written the crew file's and the `.msf`'s temporaries by then; it
  ran the discard itself before writing them.)
* `SH3/Pages/PageSaveInGame.cpp:322-333`, `:420-423`, `:523-524`: sh3.exe refuses the save before it writes
  anything when `StabDiscardSaveSet` returns 0 (the "save failed" box, 0xbcf).
* `Stability/StabFile.h:217-227` `StabRecoverSaveSet`: in a rollback only a file **that has a `.sh3bak`** is moved
  (`fin -> .sh3tmp`, `.sh3bak -> fin`); a file without one was not part of the commit and is never touched.
* `Stability/StabFile.h:245-253` `StabCommitSaveSet`: **deviation from the proposal, the safer form.** The
  proposal was "do the `remove(bak)` in a second loop". A second loop still removes file 0's `.sh3bak` before it
  finds that file 3's cannot be removed. The commit now removes nothing in the pre-check and refuses while any
  `.sh3bak` of the set exists. In the game this changes nothing: `Load` (and sh3.exe before it) has finished the
  recovery or failed the save by then, so no `.sh3bak` can be there. The old removal was reachable only after an
  ignored failed recovery, the case this finding is about.
* One state no commit can leave (a file in place, its temporary and its `.sh3bak` all present) is resolved by
  keeping the file in place and dropping the `.sh3bak` (`:223-225`), so that a name cannot be refused for good.

---

## A3-G1-39 (B, `FixPortTorpedoLoadout`, default 0): the port torpedo loadout is saved and read back

### Checked first

* A3-G1-43 is in place: `PageTorpedo.cpp:745-751` (`m_aftTubes[aft]`, `aft < 2`). SH3B-36 (InitRoom's
  `m_foreResExtra[i]`) is not fixed. **Neither matters for this fix**: it does not use the career arrays
  (`m_foreTube` ...) at all, see below. ("External tools that read those keys": not followed, not needed.)
* *"Not checked: the in-mission save path (Serialize) in detail"*: `CTorpedoNet::Serialize` (the 39 `m_28` values
  and the counts, into the `.isf`) and `CGameInfo::Serialize` (`m_tubeCounts`, the career arrays) are not touched
  and nothing they write changes. Loading an in-mission save (`g_gameMode` 6 / 7) does not call `InitRoom`
  (`PageGame.cpp:478`); the room comes from `Serialize`. The fix acts only when `g_gameMode == 1`.
* *"multiplayer"*: `g_gameMode` is not 1 there and no career record is written; `PageNetSession.cpp:503` calls
  `SetCrewConfig`, which only forgets the remembered arrangement. The `CTorpedoNet` message is unchanged.
* Where the record goes: `::SaveCareer()` (`CareerUtils.cpp:1112`; career menu left, start patrol, U-boat page,
  barracks, PageFinal, end of `LoadCareer`) loads `Careers_0.cfg`, calls
  `SaveCareerSection(m_curPatrol, 0, &g_careers0Ini_0j)` and the ini is saved. `LoadCareer` reads
  `[CAREER nnn]` of the same file for every mode. "Continue" uses mode 3 when the patrol has in-mission saves, else
  1, and lands in port in both; so the arrangement is read for every mode.
* The file is loaded before it is rewritten (`CreateIniData`, also in v1.3 `CareerUtils.cpp:1128-1168`), so a
  game that does not know the key keeps it in the file.
* The museum (`PageMuseum.cpp:505-511`) sets boat type 0 / 1939 and calls `InitRoom`; it is entered from the main
  menu, so the career is loaded again afterwards. `PageCareerMain.cpp:355` (new career) calls `UpdateRoom` and
  then sets `m_8c8 = -1`.
* In port a slot holds a torpedo type 0..10 (`LoadTorpedo` writes the list entry's type; the defaults come from
  the table; `InitRoom` rejects 11 and above).

### What the switch does

`SH3/Pages/PageTorpedo.cpp`:

* `:24-170` the switch and the page side: a remembered "port arrangement of patrol N" (boat type, version, the six
  slot counts, the 39 `m_28` values), `StabPortCapture` (page to memory), `StabPortApply` (memory into the freshly
  built room: the slot controls and `m_28`, as a drop or a purchase sets them), and the three functions
  `gameinfo.cpp` calls: `StabPortLoadoutGet`, `StabPortLoadoutLoaded`, `StabPortLoadoutReset`.
* `:176` destructor; `:308-322`, `:330-331`, `:477-483` `UpdateRoom`: in a career in port a loaded career rebuilds
  the room once; before any rebuild the arrangement the page shows for this patrol is kept; after the default
  build it is put back when it was made for this patrol and this boat.
* `:656-661` `InitRoom`: at the start of the patrol the arrangement that goes to sea is remembered and the page
  stops counting as "in port".

`game/gameinfo.cpp`:

* `:36-37` switches; `:39-87` the key's form, `StabPortParse`, `StabPortRenown`.
* `:2402-2419` `LoadCareer`: reads the key of the record and hands it to the page (or "none").
* `:3040-3054` `SaveCareerSection` (its unnamed parameter is now `flag`): writes the key for `flag == 0` and
  `idx == m_curPatrol` only.
* `:4705`, `:5794` `SetCrewConfig`, `DeleteCurrentCareer`: the remembered arrangement is forgotten (a new career,
  a single mission, the academy, a network game, a deleted career).

### Precisely: what changes in the career file

With `FixPortTorpedoLoadout=1` (and `Enabled=1`) **one key is added** to the section `[CAREER nnn]` (nnn = the
current patrol's number) of `data\cfg\Careers\<player>\Careers_0.cfg`, every time the game saves the career in
port or at sea (`::SaveCareer`):

```
PortTorpedoLoadout=1,<renown>,<boat type>,<version>,<aft ext>,<fore ext>,<fore room>,<fore tubes>,<aft tubes>,<aft room>,<39 slot types>
PortTorpedoLoadout=0            (no arrangement known for this patrol)
```

`1` = the form's number; `<renown>` = the record's renown rounded to a whole number; the 39 values are the
page's `m_28` order (0..3 aft external, 4..11 fore external, 12..28 fore room, 29..34 fore tubes, 35..36 aft tubes,
37..38 aft room), -1 for a slot the boat does not have.

* **No other key changes its value or meaning.** `ForeTube%d`, `AftTubes%d`, `ForeResIntern%d` ... hold what the
  original writes there; the career arrays behind them are not written by the fix.
* `Careers.cfg`, `Patrols*.cfg`, the crew files and every file of an in-mission save are unchanged.
* The key is bound to its patrol: the next patrol's record gets `0` until something is arranged, and the room
  starts with the year's default loadout after a patrol, as always.

What reads it back: `LoadCareer` takes the key only when the text has exactly this form, `<renown>` equals the
renown of the same record (+-1), and, when the room is built, the boat type, version and all six slot counts are
the current boat's and every used slot holds a type 0..10. Anything else: the default loadout, the original
behaviour.

**An original 1.4b / GWX sh3.exe, this build with the switch off, or with `Enabled=0`**, given such a file:

* loads the career exactly as before (the key is unknown and ignored; the loadout after a restart is the year's
  default, the original behaviour);
* **keeps the key in the file** when it saves the career (it loads the whole file and rewrites it) but never
  updates it, so the key goes stale there;
* a stale key is taken by a later switch-on session only if it is still the same patrol record, the same boat
  and the same renown (+-1). Any purchase or sale in between changes the renown, and a finished patrol moves to
  another record, so the stale arrangement is then dropped and overwritten at the next save. Not excluded: the
  player rearranged torpedoes without buying anything in the other game (that game lost the rearrangement at its
  own restart anyway), or an abandoned course of the career left a key in a later record and the renown happens
  to match when the career reaches that record again without the switch; then an arrangement that was paid for
  once comes back.

### Limits (say so in GAMEPLAY_FIXES)

* The arrangement is saved when the game saves the career (`::SaveCareer`), as the renown is: leaving the game from
  port without leaving the career menu loses both, as before.
* With the switch on, loading a career rebuilds the room (the saved arrangement or the defaults). The original
  kept whatever the page held from another career of the same boat and year in the same session; that carry-over
  is gone with the switch on. One original carry-over stays: "New career" right after another career of the
  same boat type and year, when no career was loaded in between, still starts with the page's last arrangement
  (`PageCareerMain.cpp:355`, `UpdateRoom` returns early; not my file).
* A change of the year in port keeps the arrangement (verification.md lists it as a loss); a change of the boat
  gives the new boat's defaults.
* The 39 values are `m_28`, i.e. what `InitRoom` loads into the boat. With `PortTorpedoSwapRecord=0` (GA-02 off)
  `m_28` can differ from what the page shows after some swaps (the original slip); after a restore the page shows
  `m_28`.
* Not tried in the game. verification.md's proposal (mirror into the career arrays, read them back) was **not**
  followed: it needs A3-G1-43 and SH3B-36 and changes the values of existing keys; the separate key does not.

---

## A3-G1-03 part (b) (B, `FixNewCareerCancel`, default 1): LoadCareer mode 1 restores the experience

* Checked: fixes_sh3.md's reasoning (the record's `Experience` is written by `::SaveCareer` in the same call as
  the `PATROL` section) holds: `CareerUtils.cpp` `RECS.m_experience = g_playerExperience`, read back by
  `ReadCareerSectionFile` (`gameinfo.cpp`, key "Experience"). I added one guard the call-site form does not have:
  the value is taken only when `Careers_0.cfg` existed and the record was read in this call (`stabRecRead`);
  without the file the global stays as it was (the original).
* Changed: `game/gameinfo.cpp:36` (`STAB_SWITCH(FixNewCareerCancel, 1)`), `:2402`, `:2406`, `:2443-2449`
  (`else if (stabRecRead && STAB_FIX(FixNewCareerCancel)) g_playerExperience = m_careers[career][idx].m_41c;`).
* This covers the change of player (`PageSetPlayerName.cpp`): "Continue" of the other player now sets his
  experience in mode 1 as mode 3 always did. The SH3 agent's line in `PageCareerNew.cpp:124-125` now repeats it
  and can stay.
* Not changed: mode 3 with `idx == 0` still sets the experience to 0 (original quirk, fixes_sh3.md).

---

## Compile risks (nothing was compiled)

* `Stability/StabFile.h` is included by three more TUs now (`PageSaveInGame.cpp`, `MapTools.cpp`; `gameinfo.cpp`
  and `PageLoadInMission.cpp`, `PageModes.cpp`, `IniFile.cpp` had it). It includes `<windows.h>`; both new TUs use
  Win32 names already (`MAX_PATH`, `DeleteFileA`). Unused static functions of the header give C4505 at most.
* Imports: only CRT functions the images already use (`fopen fclose fread fwrite remove rename sprintf strlen
  strrchr memcpy`; `ferror` is a macro in VC7.1) and, in `StabCleanSaveLeftovers`, the kernel32 calls it had.
  Multiplayer.act: `fread` / `fwrite` were already imported (`CReplayConverter::Convert`). If `check_dll.py`
  reports a new import of Multiplayer.act anyway, it is from `StabIsNoFileMark` / `StabWriteNoFileMark`.
* `gameinfo.cpp` references three functions defined in `PageTorpedo.cpp` (`StabPortLoadoutGet`,
  `StabPortLoadoutLoaded`, `StabPortLoadoutReset`; declared in both files, no header). The native test
  `src/tests/game/gameinfo` links `gameinfo.cpp` alone and stubs what is undefined: it should stub these three as
  it does `::SaveCareer`; if it lists symbols by hand they must be added.
* `CPageModeC::Load`: the new `goto fail` is in front of `SaveAs`, like the existing ones (no new jump over an
  initialisation).
* `PageSaveInGame.cpp`: `StabSideCrew` passes `const char*` to `SaveCrewFile(int, const char*)`.

## Left / for others

* `docs/stability/*.md` and `dist/communitypatches.ini` not edited (the switch row and the texts above).
* `fixes_saves_mp.md`'s statement and FIX_STATUS entries for A3-FIX-01 / -02 (see the sections).
* PLAYTEST: (1) save over a write-protected name: all files of the old save unchanged; (2) normal save, then
  load in the original 1.4b; (3) kill the game during a save, restart, open the load list; (4) with
  `FixPortTorpedoLoadout=1`: buy torpedoes, leave to the main menu, quit, restart, continue: the room shows them;
  start the patrol without opening the torpedo tab: the boat has them; after the patrol: defaults; the same career
  loaded with the switch off: defaults, no error.
