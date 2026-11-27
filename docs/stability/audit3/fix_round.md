# Audit 3: the fix round of the second audit (`git diff ecdef0a HEAD -- src`)

2026-11-27. Read-only review of the code written for the findings of [audit2](../audit2/README.md) (commits
40c2b6a, 576eea3, 92adcbb, the three default changes 475df33 / 37f437c and the zone-type work). Nothing was
built or run; every finding below was checked by reading the code at HEAD and, where Enabled=0 matters, against
`git show v1.3:<path>`. The objects under `build/b_full` are newer than the changed sources, so the round
compiles with VC7.1. Paths are relative to `src/silenthunter_root/silenthunter3/src/`.

Result: no crash, no save-format change and no Enabled=0 difference found. One finding of substance (A3-FIX-01:
the all-or-nothing commit covers four of the files a save writes), the rest are low-probability or stage-3
items.

## Findings

### A3-FIX-01: a refused or rolled-back save still replaces the save's side files (corruption: mixed save)

* **Severity:** corruption (a mixed save set), limited to a failed save over an existing name
* **Where:** `Multiplayer/PageModes.cpp:540` (the InstantSave loop), `:562-566` (discard / commit),
  `Stability/StabFile.h:153-208` (the set is `rsf psc isf sav` only); the writers:
  `SH3/Pages/PageSaveInGame.cpp:354` (`SaveCrewFile(0, crew)`, the `crew_config_<name>.cfg`, before
  `Command(0x12f)`), `:319` (`<name>.msf`), `game/gameinfo.cpp:178-188` (`CGameInfo::InstantSave`:
  `<name>.hlm .nav .wea .rad .son .wat`), `Menu/MapTools.cpp:946` (`<name>.map`)
* **Fix:** A2-MP-01 (all-or-nothing commit), A2-MP-02 (a broken `.isf` is not committed), A2-MP-08 (read-only
  refusal)
* **What is wrong:** the commit, its rollback and the crash recovery handle the four files Multiplayer writes
  itself. The other files of the same save are written in place under their final names: the crew file before
  the save command is sent, the `.msf` likewise, and the message lists and the map marks by the objects'
  `InstantSave` inside the loop at `:540`, i.e. before `StabCommitSaveSet` decides. When the save then fails
  (refusal at `:497`, a failed `SaveAs`, a broken `.isf` at `:562`, a failed commit at `:563`, or a crash in
  step 1 / 2 that the recovery rolls back), the old `.sav / .isf / .psc / .rsf` are in place again, but next to
  them are the new crew file, message lists and map file. `fixes_saves_mp.md` states "returns 0 with the old set
  in place"; that holds for four files only. Loading the old save then reads the later crew state
  (`PageLoadCareer.cpp:659` `LoadCrewFile`), map marks and message lists.
  For a new name the same failure leaves `crew_config_<name>.cfg` (the career list is built from these files,
  `gameinfo.cpp:4675-4687`) and the side files without a `.sav`.
* **Trigger:** A2-MP-08's own case. Write-protect `X.sav` in a career patrol folder, save over `X` in the
  mission. The commit refuses (`StabCanReplace`), the message is "save failed", the four old files stay, and
  `crew_config_X.cfg`, `X.map`, `X.hlm` ... are the new ones. Likewise: a full disk while the `.isf` is written.
* **Note:** v1.3 wrote everything in place, so a failed save there destroyed the old save altogether; the
  result is still better than the original. The gap is against the fix's stated guarantee. A complete fix
  would have the side-file writers use the temporary name too (or copy the old side files aside in step 1);
  the refusal at `:497` could at least run before `SaveCrewFile`, but that call is in sh3.exe.
* **Confidence:** confirmed by reading

### A3-FIX-02: the commit's pre-check deletes a stale `.sh3bak` before all checks have passed (data loss, very unlikely)

* **Severity:** data loss (needs two independent failures)
* **Where:** `Stability/StabFile.h:157-164` (`remove(bak)` at `:161` inside the "refuse before anything is
  touched" loop); related `Multiplayer/PageModes.cpp:503` (the result of the recovery before the save is not
  used)
* **Fix:** A2-MP-01
* **What is wrong:** `CPageModeC::Load` runs `StabDiscardSaveSet` first, which finishes an interrupted commit.
  When that recovery cannot finish (`StabRecoverSaveSet` returns 0: a `.sh3bak` could not be renamed back or
  removed, e.g. held by a scanner), the save goes on anyway, `SaveAs` overwrites the temporaries the recovery
  rule relies on, and the pre-check loop then removes the stale `.sh3bak` files one by one while it is still
  checking. If file 0's `.sh3bak` (the only copy of the old `.rsf`, its final being absent) is removed and a
  later iteration refuses (`!StabCanReplace` of the `.sav`, a missing temporary), the function returns 0 with
  that old file gone. The rule "no temporary is removed while a `.sh3bak` of its set exists" is also not kept
  for the overwrite by `SaveAs`: with a stale `.sh3bak` and a save that fails while the temporaries are being
  written, the next recovery sees `anyTmp` with one temporary missing and moves a good final to `.sh3tmp`
  (`:138`), which a later discard deletes.
* **Trigger:** a crash in step 1 or 2 of a commit of name X; on the next save over X another process holds one
  of X's `.sh3bak` files during the recovery and releases it a moment later; that save then fails after the
  pre-check has started. Not reachable by a plain user action.
* **Suggested:** make `Load` refuse (`goto fail`) when the recovery before the save returns 0, and do the
  `remove(bak)` of the pre-check in a second loop after all four files have passed.
* **Confidence:** plausible (the code paths confirmed by reading; the trigger needs an outside lock)

### A3-FIX-03: `~SdMusic` waits without a cut-off; the thread-ended exit covers one music object only (hang at exit, plausible)

* **Severity:** wrong behaviour (endless wait at exit / unload), narrow
* **Where:** `SH3Sound/SdMusic.cpp:277-278` (one static handle and owner), `:288-296` (the wait), `:518-524`
* **Fix:** A2-CPK-07
* **What is wrong:** with the fixes on the destructor loops until `m_bLoaded`, and leaves early only when
  `s_stabLoadOwner == this` and that thread's handle is signalled. Two cases are not covered:
  1. A second SdMusic that called `StartLoad` in between has taken the slot (`:519-522` closes the first
     object's handle and sets the owner). The first object's destructor then has no handle; if its loader was
     terminated by `ExitProcess`, `m_bLoaded` never becomes true and the wait does not end (v1.3: 3 s).
  2. The destructor running under the loader lock while the loader thread has been created but has not started
     (`FreeLibrary` of the plugin with a live process: a new thread needs the loader lock before its start
     routine runs): the thread is alive, its handle is not signalled, `m_bLoaded` stays false. v1.3 gave up
     after 3 s.
* **Trigger:** (1) two music controllers alive at the same time (a scene change that creates the new scene's
  SdMusic before the old one is deleted), the older one still loading, then `exit()`; (2) the destructor called
  from a DLL detach that is not the process exit. Whether either occurs in the game was not established by
  reading (SdMusic is a scene controller; I found one class and no place that guarantees a single instance).
* **Suggested:** keep the handle in the object's own state (a small map keyed by `this`, or a member: the class
  is private to SH3Sound) and keep a long cut-off (e.g. the former 30 s) for the case that the thread is alive
  but cannot run.
* **Confidence:** plausible

### A3-FIX-04: `StabFileExists` is declared `extern "C"` and then defined `static` in sh3.exe's translation units (nit, stage 3)

* **Severity:** nit (compiles with VC7.1 by a Microsoft extension; an error in a conforming compile)
* **Where:** `Stability/Stability.h:22` (`extern "C" int __cdecl StabFileExists(const char *)`, STAB_EXE),
  `Stability/StabFile.h:19` (`static int StabFileExists(const char *name)`); both are seen by
  `game/gameinfo.cpp`, `SH3/Pages/PageLoadInMission.cpp`, `SH3/Main.cpp`
* **Fix:** A2-MP-08 / A2-MP-01 (the helper is new in this round)
* **What is wrong:** a function with external (C) linkage is redefined with internal linkage. VC7.1 accepts it
  (the extension "extern redefined as static"); `/permissive-` (the VS2022 default for new projects, implied by
  `/std:c++20`) reports C2375. In the exe's TUs the static copy is the one called; the exported-to-TUs function
  of `Stability.cpp:67` has the same body, so the behaviour is the same today. WRITING_FIXES.md rule 5 (stage 3
  compiles the same sources).
* **Suggested:** rename the header's helper (`StabFileThere`) or, under `STAB_EXE`, use the existing function
  instead of defining a second one.
* **Confidence:** confirmed by reading (the VS2022 diagnosis: plausible, not compiled)

### A3-FIX-05: a left worker's handle and the mutex are not released when the master is deleted (nit)

* **Severity:** nit (two handles leaked once, at shutdown only)
* **Where:** `Multiplayer/Master.cpp:543-566` (`StopThread`), `:807-810` (`~Master`)
* **Fix:** A2-MP-10
* **What is wrong:** `StopThread` does nothing when `m_hThread` is 0. After a timed-out stop
  (`m_hStabOld` set, mutex kept) with no later start, or when the final stop times out, `~Master` leaves
  `m_hStabOld` and `m_hMutex` open. No functional effect (the left worker still dereferences the deleted master,
  as in v1.3 and in the MP-14 version; not new).
* **Trigger:** a worker blocked in `Action` for more than 2 s at the last `StopThread`.
* **Confidence:** confirmed by reading

## Checked and found correct

* **Enabled=0 = v1.3:** `CPageModeC::Load` / `Save`, `CReplayWriter::Save`, `Master::StartThread` / `StopThread`
  and the four CommunityPatches sites (`RadarTurmsOf`, `PickGridOf`, `UTankerDockTextOf`, `PlaceOne`) compared
  statement by statement with v1.3; the other changed lines are each under `STAB_DO / STAB_ORIG / STAB_SEL /
  STAB_RET(V) / StabOn()` or inside an existing `STAB_FIX`. Ungated remainders are side-effect free (a counter
  in `CMessenger::Send`, `m_bStabLost = false` in `Open`, two locals in `FillFlotillas`, `stabTr` in
  `CStateMachineClass::Process`). `Modernization.cpp` has no switch by design. `RecoverCrew` is the original
  test (`<= -1.0f`) in both modes again.
* **`StabFile.h`:** every single-failure path of `StabCommitSaveSet` (pre-check, step 1, step 2, rollback) and
  a crash at each step with `StabRecoverSaveSet` traced: old set or new set, never a mix of the four files;
  recovery is idempotent (a crash inside the recovery repeats cleanly). A file that cannot be opened at all is
  treated as absent, step 2 then fails and rolls back. Buffer bounds of `StabSetPath` (0x800), the cleaner's
  `final[MAX_PATH]`, `IniFile.cpp`'s `path[0x108]` and the MAX_PATH test in `Load` (`+ 5 + 7 < 260`) are right.
  The cleaner runs before both list readers (`gameinfo.cpp:4670`, `PageLoadInMission.cpp:117`) and `Load`
  recovers per name; a normal save ends with the same four final files and no leftover. The known limit (a new
  name, crash in step 2) is documented in `fixes_saves_mp.md`.
* **New virtual slots 14 / 15 of `CReplayWriter`:** appended; the three view classes (`Master.cpp:160`,
  `PageModes.cpp:73`, `PageNetSession.cpp` `IReplayOpenView`) use lower slots or the same order; slot 9 is
  `IsClosed`. `GetWriterB` / `GetWriterC` always return `CReplayWriter` objects (`Master.cpp:909-921`), the
  reader is a different member. `m_bStabLost` at +0x8135 is inside the 0x8138 bytes (compile-time check). In
  single player the recorder has only source C, so writer B never gets a chunk and A2-MP-06's state 1 / 0 logic
  holds; a loaded game opens both writers (`PageModes.cpp:373-384`), which clears the flag.
* **`CMessenger` 0x50 -> 0x54:** created only by `new CMessenger` in MessageNet (`Message.cpp:1071, 1078`); no
  view of its members in another module. `Update` has no return between setting and clearing
  `m_bStabInUpdate`. The extended-length test `header > size - start` is unsigned-safe and agrees with the mux.
* **`Master`:** generation logic traced for stop-timeout / start / stop sequences (one worker of the current
  generation; the mutex stays while a left worker may hold it); the members are appended, the object is made by
  its own class.
* **`PageCareerHist.cpp` / `StabFmt.h`:** the kinds string matches the 33 arguments (34 slots, limit 62 / 64);
  `m_renown` is a float (one 'f'), the rest ints and strings; the bound is an upper bound, so the heap or the
  512-byte buffer cannot overflow; the text is the old `sprintf`'s when it fits. A cut inside a backtick tag is
  safe (`font.cpp` `ParseTag` stops at the terminator). The prefix loop always advances or leaves.
* **`TEXMGR_dx.CPP` / `OTLENG_dx.CPP` / `Load.cpp`:** `StabLoadFailed` releases what `sTexture::Release` would
  and nothing twice; `SetRenderTarget` already skips a target without a texture; the texture-coordinate bound
  uses the bytes left after the count; the scratch block is a plain static pointer (no guard).
* **`StabSwitchValue`:** `0`, `0 ; x`, `off`, `false`, `no` (any case) are off, `00` and everything else on; the
  16-byte buffer of `ReadSwitch` keeps the first word. The four changed defaults agree in code,
  `dist/communitypatches.ini` and GAMEPLAY_FIXES.md.
* **Zone types (A2-SIM-01):** every site uses the macro, the static record is function-local in
  SH3ZonesProps.cpp, types >= 0 index as before; `StabColStep` returns the saved successor in today's cases.
* **Per-frame cost:** `SoundSourceCtl::Action` one test, `BeginPrimitives` one test, `SendNetChunk` one compare,
  `DamageEffects::Flood` the cached `StabOn()`; `CUnitPicker::Pick` now queries the camera less often.
* **Imports:** `kernel32!WaitForSingleObject` for sh3sound is in `re/tools/check_dll.py`'s allow-list (:73).

Stale documentation (not a code finding): `audit2/fixes_cp_kernel.md`, row A2-CPK-07, still describes the
version without the thread handle; 576eea3 added it.

## Coverage

Files read in full or in the changed regions with their context: `Stability/StabFile.h`, `Stability/Stability.h`,
`Stability/Stability.cpp`, `Multiplayer/PageModes.cpp`, `Replay.cpp`, `Master.cpp`, `MultiplayerShared.h`,
`MessageNet/Message.cpp`, `Messenger.h`, `FileManager/IniFile.cpp`, `sh3commands/StabFmt.h`,
`SH3/Pages/PageCareerHist.cpp`, `PageBarracks.cpp` (RecoverCrew, hiring), `PageTransfer.cpp`, `PageFinal.cpp`,
`PageLoadCareer.cpp`, `PageNetSession.cpp`, `PagePatrolHist.cpp`, `PageShell.cpp`, `PageTDC.cpp`,
`PageUboat.cpp`, `PageSaveInGame.cpp` (caller), `CampaignUtils.cpp`, `CareerUtils.cpp`, `SH3/Game.cpp`,
`game/gameinfo.cpp`, `game/TerUtils.cpp`, `game/font.cpp` (tag parser), `Menu/UnitPicker.cpp`,
`Mission/UnitUtils.cpp`, the three `STAB_SWITCH` defaults and `PageTorpedo.cpp`'s, `Kernel/TEXMGR_dx.CPP`,
`OTLENG_dx.CPP`, `Load.cpp`, `SH3Sound/SdMusic.cpp`, `Sound/SSource.cpp`, `Particles/ParticleGenerator.cpp`,
`SH3Collisions/ColisionableObject.cpp`, `DamageEffects.cpp`, `SH3ColManager.cpp`, `SH3ZonesProps.cpp`,
`SH3Controllers/SensorData.cpp`, `SH3Sim/SubTorpedoSys.cpp`, `EnvSim/CPEnvSim.cpp`, the CommunityPatches
`*Calc.cpp` / callers / headers, `Modernization/Modernization.cpp`, `StateMachine/StateMachine.cpp`,
`StateMachineCtl/SMActionInst.cpp`, `Utils/Geometry.cpp`, `anim/ExtAnim.h`, `BezierWaypoint/BezierWaypoint.cpp`.

Fix ids reviewed: A2-MP-01, -02, -03, -04, -06, -07, -08, -09, -10, -11, -12, -13, -14; A2-EXE-01, -02, -04,
-05, -06, -07, -08, -09, -11 .. -20; A2-B-01, -02, -03, -06, the default changes (MIS-18 / -28 / -31, GA-04);
A2-SIM-01 (both parts), -02, -03, -05, -06; A2-CPK-01 .. -10, -12 .. -16.

Not reviewed: the tests under `src/tests` (changed, but out of the game's code), the docs, and the run-time
behaviour (nothing was built or run): the trigger frequencies of A3-FIX-02 and -03 are estimates from reading.
