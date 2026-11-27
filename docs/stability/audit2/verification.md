# Second audit, phase 2: verification of the unverified findings

2026-11-27, read-only, sources at 7cf6b65 (the code is that of 7934581). Every finding of
[sh3exe.md](sh3exe.md), [sim.md](sim.md), [multiplayer_saves.md](multiplayer_saves.md) and
[cp_kernel_rest.md](cp_kernel_rest.md) that [README.md](README.md) does not list as verified was re-read in the
code, with the v1.3 code where the finding claims something about the original. Nothing was built or run.
Paths are relative to `src/silenthunter_root/silenthunter3/src/`.

Verdicts: **CONFIRMED** (real as described), **CONFIRMED-DIFFERENT** (real, but severity, trigger or cause
differ), **NOT A BUG**, **UNSETTLED** (needs runtime evidence).

Counts (52 items: 50 findings, the call path of A2-EXE-02, the cross-report claim):
CONFIRMED 44, CONFIRMED-DIFFERENT 5, NOT A BUG 2, UNSETTLED 1.

## How an in-mission save and a multiplayer session compute their state (needed for the determinism findings)

Established from the code, because three findings depend on it:

* **Mission logic is lockstep.** The server posts `CUpdateLogicMsg` (0x6f) every 91 game seconds with a random
  tick and runs `ApplyLogicUpdate(91)` itself (`Mission/MisUnits.cpp:816-826`). Every other machine runs the same
  function when the message arrives, seeded with the tick (`Mission/MisNet.cpp:683-688`:
  `RandomSeed(m_logicMsg.m_nTick); ApplyLogicUpdate(91.0f);`). `ApplyLogicUpdate` (`MisUnits.cpp:766-800`) runs
  `m_pEngine->Evolve(dt)` (MissionEngine: all 2D traffic), `UpdateObjectives / UpdateTriggers / UpdateEvents` or
  `UpdatePatrolOrders`, `m_pRadio->Update` (campaign radio messages) and `UpdateUnits`. So **every machine**
  computes these results from its own code and switches. Only the air strikes are server-only
  (`MisFight.cpp:103`, `:1083`: `m_bServer`).
* **The message is in the save log.** Its physical destination is 7 (`MisNet.h:146`), i.e. also the save writer
  (`Replay.cpp` mux: `toC = (dest & 2)`). A load re-creates the mission with the saved seed
  (`PageModes.cpp` `CPageModeB::Start`: `RandomSeed(seed)`; `CMisUnitsConfig::Init` -> `CMissionEngine::Init` ->
  `DoInitialEvolve`), then `Sync` dispatches every logged chunk (`PageModes.cpp:249-270`: only
  `messenger->vf05()`, no world step), so each logged tick runs `ApplyLogicUpdate` again.
* **The `.isf` does not hold the traffic.** `CMisUnitsConfig::InstantSave` (`MisNet.cpp:617-670`) posts report
  times, the 3D data of persistent units, event states and `CMissLogicSaveMsg` (state bytes, score, date, time,
  elapsed, 12 counters: `MisNet.h:251-265`). No unit, group or random-instance position, waypoint index or
  instance list. The 2D traffic after a load is whatever the replay computed.
* **Frame-time simulation is not replayed.** SH3Sim physics and AI, the sensors, EnvSim's sun, CrewAI and the
  targeting code run in `Action(dt)`, which `Sync` never calls. Their state comes from the `.isf`
  (`CSimNetCtl::InstantSave` posts the full `SerializeState`) and from logged messages. In multiplayer each
  simulated object has one master machine; a remote copy runs the same physics and is pulled to the master's state
  every 4-5 s (`SH3Sim/SimNet.cpp:10-18`).

Consequences: a switch inside `ApplyLogicUpdate` changes (a) the replay of a save from a build without it and
(b) the shared state between peers with different values. A switch in frame-time code changes neither; in
multiplayer it only makes the machine that owns the computation behave differently.

## Summary table (most severe confirmed first)

| Id | Verdict | Corrected severity | One line |
|---|---|---|---|
| A2-MP-02 | CONFIRMED | corruption (not worse than v1.3, but MP-04's promise is broken) | a failed `.isf` write is not noticed; the commit replaces the old complete set |
| A2-MP-08 | CONFIRMED-DIFFERENT | corruption (worse than reported) | a read-only save is replaced, its `.bak` cannot be removed, and the **next** save over that name leaves a mixed set |
| A2-EXE-02 (call path) | CONFIRMED | corruption of H.sie's saved value (H.sie BdU mode only) | barracks close in a career reloads the career's crew ini and clamps record 1's Grad to 8 |
| A2-EXE-03 | CONFIRMED-DIFFERENT | save replay / multiplayer desync, for 3 of the 8 switches | MIS-28, MIS-18, MIS-31 are lockstep and replayed; MIS-61/62/72/73, SIM-207 are not |
| A2-EXE-06 | CONFIRMED | data loss (a player's own `*.sav.bak` etc.) | the cleaner cannot tell its leftovers from foreign files |
| A2-EXE-16 | CONFIRMED | data loss (rare I/O fault) | Load arm: an unreadable date is now 0, so every other save of the patrol is deleted |
| A2-MP-06 | CONFIRMED | wrong behaviour (every save refused) | MP-03 also fails the save for writer B (`.rsf`), which nothing reads |
| A2-MP-07 | CONFIRMED | wrong behaviour (recording stops) | `cur` is taken after the copies; the two Open results at mission start are still ignored |
| A2-MP-10 | CONFIRMED | wrong behaviour (no worker thread) | StartThread during a timed-out worker's last Action starts nothing |
| A2-CPK-04 | CONFIRMED | crash (mod `.dat`) | `numTexCoords` unbounded in `sGeometry::Load` |
| A2-CPK-03 | CONFIRMED | crash (NULL call instead of the use after free) | `SMActionInst::PlayAnim` uses `GetClass()` unchecked |
| A2-EXE-07 | CONFIRMED | wrong behaviour / wild index (mod data, first page open) | SH3B-21 stores a stale `m_ids[]` value |
| A2-CPK-05 | CONFIRMED | wrong behaviour (device appears later) | GE-06 marks the controller created without a sound |
| A2-CPK-07 | CONFIRMED | hang 30 s, then the original's write to freed memory | `~SdMusic` gives up and the object is freed under the loader |
| A2-SIM-02 | CONFIRMED | wrong behaviour (one frame) | COL-17: the pass ends when the saved next ship is the one that breaks |
| A2-SIM-03 | CONFIRMED | hang of seconds (corrupt stream) | SIM-106 loops over the stream's count after the stream is in error |
| A2-MP-04 | CONFIRMED | wrong behaviour (switch default 0, no known trigger) | a held follow-up is in neither file of this save |
| A2-SIM-06 | CONFIRMED | corruption, latent (switch off + a cloned run sensor) | `g_nSensors[mask]++` unbounded with FixSensorStationCount=0 |
| A2-EXE-12 | CONFIRMED | crash (odd mod format strings only) | `StabFmtNeed` does not know `w`, `N`, `F` nor repeated prefixes |
| A2-EXE-13 | CONFIRMED | nit (mod gun id >= 11) | `m_300[type]` guarded only for `>= 0` |
| A2-EXE-14 | CONFIRMED | nit (read past a table) | `ShowCampaign` lacks SetCampaign's guard |
| A2-EXE-15 | CONFIRMED | nit | the GA-15 guard follows the dereference |
| A2-EXE-08 | CONFIRMED | nit (faults as the original) | `StabCopy(text, NULL)`; `%%` now shown as `%%` |
| A2-EXE-17 | CONFIRMED | nit (faults as the original) | unguarded pointers left in the session page |
| A2-EXE-18 | CONFIRMED | nit | the count is read before the length test |
| A2-EXE-11 | CONFIRMED | nit (category A changes a non-hanging case, mod data) | SH3A-40 |
| A2-EXE-10 | CONFIRMED | nit (documented; Careers_0.cfg values differ until patrol start) | SH3B-23 |
| A2-CPK-10 | CONFIRMED | nit (category A changes a result) | MIS-41 keeps the last character of an unterminated last string |
| A2-CPK-08 | CONFIRMED | Enabled=0 differs (object structure only) | `m_Ref.Assign` is not gated |
| A2-CPK-09 | CONFIRMED | Enabled=0 differs (out-of-bounds cases only) | KRN-60 / KRN-62 not gated |
| A2-EXE-09 | CONFIRMED | perf | one `new[]` / `delete[]` per frame in port |
| A2-EXE-19 | CONFIRMED | perf (small) | one game query per `Pick` |
| A2-MP-09 | CONFIRMED | wrong diagnostic | the MP-13 log counts send passes |
| A2-MP-11 | CONFIRMED | nit (rule 5) | re-entry flag in bit 7 of a `bool` |
| A2-MP-12 | CONFIRMED | nit (stage 3) | `f->_flag & _IOERR` |
| A2-MP-13 | CONFIRMED | nit | one virtual call per Post, also with Enabled=0 |
| A2-MP-14 | CONFIRMED | nit (no effect) | the two readers differ on a damaged extended length |
| A2-CPK-12 | CONFIRMED | nit (rule 5 / stage 3) | walk from `bboxMin` into `bboxMax`; null-pointer member offset |
| A2-CPK-13 | CONFIRMED | nit | only the exact value `0` turns a switch off |
| A2-CPK-14, A2-SIM-05, cross-report claim | CONFIRMED | nit (comment wrong, code dead) | the per-field size tests cannot fail |
| A2-CPK-15 | CONFIRMED | nit | 4-entry camera table, round-robin, never cleared |
| A2-CPK-16 | CONFIRMED | nit | three unchecked results in fallback code |
| A2-CPK-17 | CONFIRMED | note (no defect) | linear query table that never shrinks |
| A2-CPK-18 | CONFIRMED | note (limits of a check) | alignment check: eight names, sh3.exe only; `/FORCE:MULTIPLE` |
| A2-SIM-07 | CONFIRMED-DIFFERENT | asymmetry between players, no shared-state divergence, no save effect | the listed switches are frame-time code |
| A2-CPK-06 | CONFIRMED-DIFFERENT | theoretical (no writer produces such a block) | COL-100's 24-byte limit |
| A2-EXE-20 | CONFIRMED-DIFFERENT | none (hostile peer; second half of the finding is wrong) | CNetText over-long length |
| A2-MP-05 | UNSETTLED | - | MP-16: no replayed double release is known |
| A2-SIM-04 | NOT A BUG | - | nothing reads the stream after the block list |
| A2-CPK-11 | NOT A BUG | - | no registered condition inserts a transition and returns false |

## Confirmed findings

### A2-MP-02 (CONFIRMED, corruption)

`Multiplayer/PageModes.cpp` `CPageModeC::Load`: the `.isf(.tmp)` is the writer's own file between
`w->Open(name, 0, false)` and

```cpp
ok = w->Open(cur, 0, true);         // closes the .isf(.tmp) writer and reopens the running log
if (tmpSet && !StabCommitSaveSet(p->m_pPath, p->m_pFile))
```

`CReplayWriter::Open` starts with `Close()`, and `Close` (`Replay.cpp:742-754`) is `fflush(m_pFile);
fclose(m_pFile);` with both results dropped and `m_bClosed = true` set unconditionally, so the error state that
`SendNetChunk` recorded (`if (!ok) { m_bClosed = true; return 0; }`, `:844-847`) is overwritten before anyone
reads it. `IsClosed()` has no caller in Multiplayer (`grep`: only its declaration and body). `ok` is the result of
reopening save.tmp. Trace: disk fills while the InstantSave messages are written -> `fwrite` fails (or only
`fclose` does) -> `Open(cur)` succeeds -> the commit renames the short `.isf.tmp` over the old `.isf` -> "saved".
v1.3 has the same unchecked writes but wrote in place, so the outcome is the same as the original's; the defect is
that MP-04 ("replace the old set only when all four are complete") does not cover the fourth file. The second case
of the finding (a write error on save.tmp during play, then the next save copies the short log and `Open` clears
`m_bClosed`) is also as described and is the original's behaviour; the MP-03 entry's "refuse to start when writer
C `IsClosed()`" was not implemented.

**Fix:** with the fixes on, (1) before the first `SaveAs`: `if (w->IsClosed()) goto fail;` (2) make `Close`
remember `ferror || fflush != 0 || fclose != 0` in a new member and read it after `w->Open(cur, 0, true)`; a
failed `.isf` goes to the `fail` path (StabDiscardSaveSet) instead of the commit.

### A2-MP-08 (CONFIRMED-DIFFERENT, corruption)

`Stability/StabFile.h:14-30`. As reported: `rename(final, bak)` moves a read-only file (MoveFile does not look at
the attribute), `rename(tmp, final)` succeeds, `remove(bak)` fails (DeleteFile refuses read-only), so the
protected save is replaced and `<name>.sav.bak` stays; `StabCleanSaveLeftovers` cannot delete it either. v1.3:
`fopen(name, "wb")` failed and the save was refused before any file changed.

Worse than reported: the **next** save over the same name. For the `.sav` (the last of the four):
`remove(bak)` fails, `rename(final, bak)` fails because the `.bak` exists (`had = 0`), `rename(tmp, final)` fails
because `final` exists -> `return 0`. `StabCommitSaveSet` has already replaced `.rsf`, `.psc`, `.isf`
(A2-MP-01: no rollback), so the folder holds the old `.sav` with the new `.isf`: the mixed set, from a plain
user action (write-protect a save, save over it twice). Win32 semantics, not run.

**Fix:** in `StabReplaceFile`, before touching anything: when `final` exists with `FILE_ATTRIBUTE_READONLY`,
return 0 (the original's refusal); and clear the attribute of a leftover `.bak` before `remove`. Together with
A2-MP-01's all-or-nothing commit.

### A2-EXE-02, the call path (CONFIRMED)

* `CPageBarracks::OnClose` (`SH3/Pages/PageBarracks.cpp:10821`) calls `LoadCrewConfig()` unconditionally.
* `g_crewIni_a` is only re-created by `LoadCrewFile` (gameinfo.cpp:950), `SaveCrewFile` (:1035),
  `SaveCrewTemplate` (:1191) and `SetCrewConfig` (:4558, the templates). In a career the last of these to run is
  `LoadCrewFile` (career / save load: PageLoadCareer.cpp:659, gameinfo.cpp:2416/2569/3424) or `SaveCrewFile`
  (`SaveCareer()`, CareerUtils.cpp:1154, called from the barracks itself at PageBarracks.cpp:2823, from
  `CPageCareerMenu::Refresh`, PageUboat.cpp:987). `SetCrewConfig` runs only for a new career, the academy, single
  missions and network sessions. So at a barracks close in a running career the ini is the career's crew file,
  and `SaveCrewFile` has written the unclamped `Grad` of record 1 into it (`SetPrivateProfileInt(sec, "Grad",
  g_crew[i].m_grade, 0)`, :1044).
* `LoadCrewConfig` (:4734): `g_crew[i].m_grade = GetPrivateProfileInt(sec, "Grad", 0); STAB_DO(g_crew[i].m_grade
  = StabClamp(g_crew[i].m_grade, 0, 8))`, no `i != 1`. Record 1's `m_grade` is `HsieSaved::bduLastTonnage`
  (`CommunityPatchState.h:149`), never reset at patrol start (the only writer is `BdUReplyOf`,
  `CPHsieRadioCalc.cpp:41`: `*lastTonnage = in.stiebler ? 0 : ton`).

Effect: after any barracks visit the stored tonnage is 8; the next `SaveCareer` writes `Grad=8`; the first BdU
answer of the next patrol is chosen from `delta = ton - 8`. Only with H.sie's BdU messages and without Stiebler's
improvement (which stores 0). SAVE_COMPAT_REVIEW's "LoadCrewConfig reads the templates, not saves" is wrong.

**Fix:** `STAB_DO(if (i != 1) ...)` as in `LoadCrewFile`.

### A2-EXE-03 (CONFIRMED-DIFFERENT)

By the section above, the question per switch is whether it runs inside `ApplyLogicUpdate` / the mission
start, or in frame-time code.

| Switch (default) | Where | Machine that computes it | Replayed at load? | Verdict |
|---|---|---|---|---|
| MIS-28 FixTrafficSkipAfterRemoval (1) | `MissionEngine.cpp` `DoInitialEvolve`, `EvolveObjects`, `EvolveRandomGroup` | every machine | yes (mission start with the saved seed, then every logged tick); not in the `.isf` | real |
| MIS-18 FixMissionTimeTrigger (1) | `MisEvTrigObj.cpp:106-113`, from `UpdateTriggers` (MisUnits.cpp:785; not in career patrols) | every machine | yes; `m_bTriggered` is not in the `.isf`, the event states are | real (single / multiplayer missions with a time trigger on a later day) |
| MIS-31 FixRadioQueueSkip (1) | `CampaignRadioMessages.cpp:434-449`, from `m_pRadio->Update` in `ApplyLogicUpdate` | every machine | yes | real, small (a queued radio message one tick earlier) |
| MIS-61 FixGunCrewFriendlyTargets (1) | `CrewAI.cpp:1793/1902`, `CGunCrewTask::DeckGunAim` from `CCrewAI::Update(dt)` | the boat's own machine | no (its shots are logged messages) | not a replay or sync issue |
| MIS-62, MIS-73 | `MisTargeting.cpp` (the player's gun sight / lock) | the player's machine | no | same |
| MIS-72 FixTdcEmptyTubeSpeed (1) | `MisTDC.cpp:546-551` | the player's machine | no | same |
| SIM-207 FixMessageQueueOverflow (1) | `gameinfo.cpp:2175-2182` (the crew message lists, saved as side files) | the player's machine | no | same |

MIS-28 concretely: the instance loop of `EvolveRandomGroup` and the three loops of `EvolveObjects` now evolve
the entry that slid into a removed entry's place (`MIS28_STEP_BACK`), where the original skipped it for that 91 s
step; `EvolveRandomGroupInstance` / `EvolveUnit` remove at the last waypoint (`:261-276`, `:335-339`), which
stock campaign traffic does all the time, and they draw `RandomInt(100)` at loop waypoints (`:281`, `:345`). In
`DoInitialEvolve` the entry after a removed unit or group additionally gets `UpdateRandomWaypoints` /
`RandomizeWithDistance`. So a save recorded by 1.4b, GWX, v1.3 or this build with the switch off, loaded with the
switch on, replays every such step differently: the skipped instance is 91 s further along its route per
occurrence, and where a random draw moves, later spawn decisions (`RandomInt(100) < m_nSpawnChance`, `:454`) of
that tick differ, which changes the set of instances and therefore the net ids that later logged messages
(`CCreateRndGrpInstMsg` looks its group and instance up by id, `MisNet.cpp:691-700`) and the `.isf`'s
`CUnitsReportTimeISMsg` refer to. The same divergence arises between multiplayer peers with different values.
Not established (needs a run): how often a removal with a following entry occurs before a typical save, i.e. how
large the difference is in practice.

GAMEPLAY_FIXES.md MIS-28 ("No save-format change") and MIS-18 ("no save impact") are therefore wrong about
in-mission saves; MIS-61's "no save impact" is right.

**Fix:** not a code fix. Decide per switch: (a) default 0 for MIS-28 / MIS-18 / MIS-31, or (b) keep the defaults
and document that an in-mission save made without them (any other build) may load with shifted traffic, and
that multiplayer peers need equal values for these three; a session-level check would have to send the three
values with the game settings message.

### A2-EXE-06 (CONFIRMED, data loss)

`Stability/StabFile.h:64-92`: for every `*.bak` and `*.tmp` of the current folder whose name without the last
four characters ends in a save extension, `DeleteFileA`, or for a `.bak` without its file `MoveFileExA(bak,
final)`. No marker ties the file to StabReplaceFile. Both callers change into a save folder first
(`gameinfo.cpp:4663-4670` returns when `chdir` fails; `PageLoadInMission.cpp:144-145`), so only career patrol
folders and `SingleMissions` are swept. A player's `MySave.sav.bak` there is deleted when the list is opened.
(`*.bak` also matches the 8.3 alias of `x.sav.bak2`; the strip of four characters then leaves `x.sav.`, whose
extension is empty, so such names are skipped.)

**Fix:** give the temporaries names no user or tool makes (`<name>.<ext>.~sh3tmp` / `.~sh3bak`) and sweep only
those; no behaviour change for a normal save.

### A2-EXE-16 (CONFIRMED, data loss in a rare fault)

`PageLoadCareer.cpp` Load arm (save type 3): `GetFileWriteTime(h, date, &date1, &time1);` with no test, where
the delete arm (:493) has `STAB_DO(if (!GetFileWriteTime(...)) { date1 = 0x7fffffff; time1 = 0x7fffffff; })`.
With SH3B-06 (`CareerUtils.cpp:1090`) a failure now gives `date1 = 0`, so `date2 > date1` holds for every other
readable save and the loop removes their crew files and `DeleteSaveFiles` them. v1.3 compared against
uninitialised stack bytes. Trigger: the `.sav` cannot be opened for reading right after command 0xc9 succeeded
(another process with an exclusive handle).

**Fix:** the delete arm's line in the Load arm.

### A2-MP-06 (CONFIRMED)

`Replay.cpp:765`: `if (!m_pFile) return STAB_SEL(false, true);` applies to every writer. Writer B is opened at
`PageModes.cpp:445` (`m->GetWriterB()->Open(name, seed, false);`, result dropped) and never written
(`rec->SetSourceB(0)`), and `CPageModeC::Load` does `if (!wb->SaveAs(name)) goto fail;`. If replay.tmp could not
be opened, v1.3 wrote an empty `.rsf` and saved; now every save of the mission fails.

**Fix:** keep the MP-03 result for writer C only: in `CPageModeC::Load`, with the fixes on, a failed `.rsf`
`SaveAs` of a writer without a file (`!wb->GetName()[0]`) is not an error (write the empty file as the original).

### A2-MP-07 (CONFIRMED)

`PageModes.cpp`: `char cur[0x400]; STAB_DO(cur[0] = 0)` ... three copies ... `strcpy(cur, w->GetName());`. When
`w->SaveAs` fails because `CReplayWriter::Save`'s reopen `m_pFile = fopen(m_Name, "ab")` failed
(`Replay.cpp:785`), the `fail` path runs `if (cur[0]) { w->Open(cur, 0, true); ... }` with `cur[0] == 0`: no
retry, writer C stays without a file. `CPageModeC::Save` (:445, :448) still drops both `Open` results.

**Fix:** `strcpy(cur, w->GetName())` before the first `SaveAs`; on the fail path reopen when the writer has no
file; in `Save`, with the fixes on, return false when writer C's `Open` fails.

### A2-MP-10 (CONFIRMED)

`Master.cpp:489-503`. After `STAB_RET(WaitForSingleObject(m_hThread, 2000) == WAIT_TIMEOUT)` the handle stays and
`m_nStop` is non-zero. `StartThread`: `if (m_hThread && WaitForSingleObject(m_hThread, 0) == WAIT_OBJECT_0) {...}`
is false while the old worker is still in `Action`, then `if (!m_hThread)` is false: nothing starts and `m_nStop`
is not cleared; the old worker leaves at its next `while (!m->m_nStop)` test. No worker until the next
`StartThread`.

**Fix:** a stop generation instead of a flag: the worker captures the generation it was started with and runs
`while (gen == m->m_nGen)`; `StopThread` increments it; `StartThread` always starts a worker when none of the
current generation runs (the old one ends by itself and its handle is closed then).

### A2-CPK-04 (CONFIRMED, crash on a malformed `.dat`)

`Kernel/Load.cpp` `sGeometry::Load`: `numVertices` and `numFaces` are bounded, then
`if ((numTexCoords = *(int *)(data + numFaces * 13)) != 0)` ... `texCoords = new char[numTexCoords * 8];
memcpy(texCoords, data, numTexCoords * 8);` with no test, and `while (n != size) { if (*(int *)data == 'PAMT')`
reads four bytes whatever is left.

**Fix:** `STAB_DO(if (numTexCoords < 0 || numTexCoords > (size - (int)(data - p)) / 8) { numTexCoords = 0; return
0; })` before the allocation, and leave the block loop when fewer than 4 bytes remain.

### A2-CPK-03 (CONFIRMED, crash; not a new case)

`StateMachineCtl/SMActionInst.cpp:147-149`: `SME::IStateMachineClass *cls = m_pMachine->GetClass(); ... if
(!cls->GetStateData(state))`. `GetClass` is `return *m_ppClass;` (`StateMachine.cpp:463-466`) and MIS-47 sets the
cell to NULL in `~CStateMachineClass`. `PlayAnim` is also reached outside `Process` (`PlayAnimIntr`, :179).

**Fix:** `STAB_RETV(!cls, true)` after `GetClass()`.

### A2-EXE-07 (CONFIRMED)

`PageTransfer.cpp:108-136`: the whole body sits in `for (k = 0; k < 8; k++)`, which sets only `m_ids[k]` before
`int cur = m_ids[CareerI()->m_flotSel];`. At k = 0 with `m_flotSel != 0` that element is what the previous call
left, or, on the first call, uninitialised (the constructor sets `m_sel` only; pages come from `EngAlloc`). The
original has the same stale read; SH3B-21 now stores it: `{ STAB_DO(m_ids[0] = cur) STAB_ORIG(exit(0)) }`, and
later passes keep it (`cur = m_ids[0]`). Then `m_icons[0]->m_current = m_ids[0] - 0x386` and, on a transfer,
`m_flotillas[m_ids[...] - 0x386]`. The right value is the one `UpdateCareerAfterDays` uses
(`CareerUtils.cpp:1210`): `m_flotList[m_flotSel]`.

**Fix:** with the fixes on, take `int stabCur = CareerI()->m_flotList[flotSel]` before the loop and store that.

### A2-CPK-05 (CONFIRMED)

`Sound/SSource.cpp:730`: `STAB_SEL((m_pSound && m_pSound->m_bValid) || (!g_bSoundOK && (m_b2EC = true)), ...)`.
`m_b2EC` guards the whole creation block (`if (!m_b2EC) {`), so the controller never calls `Create` again; later
frames end at `if (!s || !g_bSoundOK || !s->m_bValid) return;`. `SoundSystemInit` is called from every sound
object's constructor (`Sound.cpp:503`, `:630`) and tries `DirectSoundCreate8` again while `g_bSoundOK` is false,
so the device can appear later; controllers created after that play, the earlier ones never do. v1.3 retried each
frame.

**Fix:** at the top of `Action`, with the fixes on: `if (m_b2EC && !m_pSound && g_bSoundOK) m_b2EC = false;`
(one retry when the device has appeared; still no per-frame retry without a device).

### A2-CPK-07 (CONFIRMED)

`SH3Sound/SdMusic.cpp:279-281`: `for (n = 0; STAB_SEL(n < 2000, n < 200) && !m_bLoaded; n++) Sleep(15);
STAB_DO(if (!m_bLoaded) return)`. The destructor returns, the object is freed, and the loader's last statement
writes into it (`:469`: `m_Load.m_bOwned = true ... m_bLoaded = true`). FIX_STATUS says "waits until the loader
thread is done (no 3 s cut-off)"; the code has a 30 s cut-off.

**Fix:** keep the thread handle in a new member and `WaitForSingleObject(handle, INFINITE)` in the destructor
(the load is one bounded file read; `:378` and `:486` already wait without a limit).

### A2-SIM-02 (CONFIRMED)

`SH3Collisions/SH3ColManager.cpp:1151/1226`: `for (n = ...; n; n = STAB_SEL(stabNext, n->next)) {
STAB_DO(stabNext = n->next)`. `ColisionableObject::Break` ends with `m_Node.Remove()`
(`ColisionableObject.cpp:404`), and `sAutoList::Remove` sets `pprev = 0; next = 0` (`Kernel/Runtime.cpp:47-55`).
Pair loop: a = n, b = `stabNext`; a listener breaks b; the inner loop goes on with its own saved `stabNextM`; the
outer loop then steps onto b (unlinked), whose `next` is 0, and the pass ends. v1.3 continued with `a->next`
(= c). The grounding loop has the same step.

**Fix:** with the fixes on, at the end of each outer body: when the saved `stabNext` has been unlinked
(`!stabNext->pprev`) and the current node is still linked, take the successor from the current node again
(`stabNext = n->next`); when the current node was unlinked, keep the saved one (today's case).

### A2-SIM-03 (CONFIRMED)

`SH3Sim/SubTorpedoSys.cpp:1184/1210`: `int n = 0; SimSerIntI(s, &n); for (int x = 0; x < n; x++) {
SimSerIntI(s, &i); if (x < k->m_n0) ... }`. `SimSerIntI` returns at once when `s->error` is set
(`Sim/SimSer.h:33-34`), so a count of 0x7FFFFFFF spins 2^31 times per record (four records).

**Fix:** `x < n && !s->error` in both loops.

### A2-MP-04 (CONFIRMED, design gap)

`MessageNet/Message.cpp:958-962`: inside the window a message posted from within `Update` with `dest != 2` goes
to `s_stabHeld`; `GetStat(0x1300)` splices it into the queue (`:570-578`); `CPageModeC::Load` closes the window
before `w->Open(cur, 0, true)`, and the next `Update` sends it to save.tmp. The `.sav` of this save was copied
from save.tmp before the window (`w->SaveAs`), so the message is in neither file of this save, where the
original had it in this `.isf` (and missing from every later save). FixSaveWindowMessages defaults to 0 and no
such handler is known.

**Fix:** when the window closes, send the held messages while the writer is still the `.isf`, and append the
same chunks to save.tmp after the reopen (both files then hold them).

### A2-SIM-06 (CONFIRMED, latent)

`SH3Controllers/SensorData.cpp:211-212`: `} else g_nSensors[m_nSensorType]++;` (v1.3 line 190, the same
statement). After its first `Action` a sensor's type is the mask (`m_nSensorType = 1 << m_nSensorType`, :251),
so a copy of a run sensor of type 3..5 increments `g_nSensors[8 / 16 / 32]` of a 6-entry array. The B fix
replaces the counting; with `FixSensorStationCount=0` nothing bounds it. No path that clones a run sensor was
looked for here (the auditor found none).

**Fix:** `else if (!StabOn() || (unsigned)m_nSensorType < 6) g_nSensors[m_nSensorType]++;` (in-bounds values
count as the original does).

### A2-EXE-12 (CONFIRMED; the CRT part checked in the source)

`sh3commands/StabFmt.h:63-71` handles `h`, `l`, `L`, `I`. The CRT source of the tool set
(`psdk2003/src/crt/output.c`) classes `'h', 'l', 'L', 'N', 'F', 'w'` as size prefixes (`CH_SIZE`, line 149; the
table entries of `F`, `N`, `w` are 0x07) and `case _T('w'): flags |= FL_WIDECHAR`. Size prefixes may also repeat
(`%lld`, `%hhs`): the state stays `ST_SIZE`. `StabFmtNeed` takes `%N`, `%F`, `%w` and the second letter of a
repeated prefix as "not a conversion", counts no argument slot and reads the following conversion letter as text.
So `%Ns` with kinds `"d"` passes and `sprintf` dereferences the number; after `%lld` every later slot is checked
against the wrong argument.

**Fix:** loop over the prefixes: `h`, `N`, `F` skipped, `l` and `w` set `wide`, `L` / `I` return 0.

### A2-EXE-13, -14, -15, -17, -18 (CONFIRMED, nits)

* **-13** `PageShell.cpp:513-548`: `if (m_288[k].m_type >= 0) m_300[m_288[k].m_type].m_count[j] += ...`;
  `CShellRow m_300[11]` (PageShell.h:62). Fix: `(unsigned)m_288[k].m_type < 11`.
* **-14** `PageUboat.cpp:2823`: `g_subAmmoCfg[n].m_renown[g_startYear - g_subAmmoCfg[n].m_year[0]]` after a
  `do ... while (++n < 12)` that can leave n = 12; `SetCampaign` (:1553) has `if (i < 12)` and the clamped year.
  Fix: the same expression as SetCampaign.
* **-15** `PageTDC.cpp:217`: `g_pSubWeapon->m_pTDC->IsManualSpeed()` precedes `STAB_RET(!g_pSubWeapon ||
  !g_pSubWeapon->m_pTDC)` at :233. Fix: move the STAB_RET to the top.
* **-17** `PageNetSession.cpp`: `((CSubTypeList*)&m_lines)->Fill((CSubTypeListCtl*)m_chatList, 0);` after the
  guarded `m_chatList->m_focusable`; the Start arm's `state->GetPlayerCount(0)`, `state->GetLocalPlayer()->m_id`,
  `GetLocalObject(0xab0440ba))->Begin`, `m_118->m_focusable`. Fix: guard them like the lines above.
* **-18** `game/TerUtils.cpp:44`: `short n = *(short *)src; STAB_RETV(len < 2, -1)`. Fix: the test first.

### A2-EXE-08 (CONFIRMED, nit)

`Mission/UnitUtils.cpp:358`: `STAB_DO(StabCopy(text, GetMenuString(id), sizeof text))`; `StabCopy` reads `s[i]`
with no NULL test and `CMenuStrings::GetString` returns 0 past the table. v1.3: `sprintf(text,
GetMenuString(id))`, which faults the same way. The eight ids are fixed (MisTargeting.cpp:617-669). The `%%`
difference is real for a string that contains it. Fix: `StabFmtPlain(text, GetMenuString(id), sizeof text)`
(takes NULL); if the `%%` output must stay, collapse `%%` in the copy.

### A2-EXE-11 (CONFIRMED, nit)

`PageBarracks.cpp:5641`: `STAB_SEL(g_Crew[list[i]].m_a0 < 0.0f, g_Crew[list[i]].m_a0 <= -1.0f)`. With a mix of
entries the original finishes (an entry in (-1, 0) stays in `list`, is skipped by `m_a0 >= 0`, and the second
loop may draw it and draw again); the fix removes it, which changes `count` and the number of `Random32()`
draws. Fractional hit points only. Fix that keeps the original in every finishing case: leave `<= -1.0f` and
return from each loop when a pass found no entry with `m_a0 >= 0`.

### A2-EXE-10 (CONFIRMED, nit)

`PageTransfer.cpp:219-220` as described; `CPageCareerMenu::Refresh` (leaving the career menu) calls
`SaveCareer()`, which writes `RECS.m_170 = m_1d9e50; RECS.m_178 = m_departurePointLat` (CareerUtils.cpp:1132),
so Careers_0.cfg differs from v1.3's between a transfer and the next patrol start. Both documents list the fix
as "no visible change"; rule 1 of WRITING_FIXES is touched in the letter. Fix: none needed in code; add the row
to SAVE_COMPAT_REVIEW.md ("career file values differ, recomputed at patrol start").

### A2-CPK-10 (CONFIRMED, nit)

`StateMachine/StateMachine.cpp:83`: `STAB_SEL(dst[n], dst[n - 1]) = 0;`. v1.3: `dst[n - 1] = 0;`. For a string
that ends at the end of the stream with n >= 1 the original cut its last character without a fault. Fix:
`dst[n ? n - 1 : 0] = 0` with the fixes on (only the n = 0 write before the buffer changes).

### A2-CPK-08, A2-CPK-09 (CONFIRMED, Enabled=0 differs)

* **-08** `anim/ExtAnim.h:86`: `ExtAnimLink(...) : sAutoList(list) { m_pCtl = ctl; m_Ref.Assign(ctl, NULL, NULL,
  0); }`, only `Ctl()` tests `StabOn()`. Fix: `if (StabOn()) m_Ref.Assign(...)`.
* **-09** the diff of `CPWolfpack.cpp` (`!IsMissionUnit(u)`), `CPHsieCrewCalc.cpp` (`HasPrefix`),
  `CPPatrolGridCalc.cpp` (`SameGrid`), `CPStieblerSimCalc.cpp` (`RadarTurmsOf`) has no `StabOn()`. All four
  change only reads past a terminator or through a stale pointer (for `r` of exactly 4 characters `r[4]` is the
  terminator in both versions). This is our own community-patch code, not the original game's. Fix: gate them,
  or state in WRITING_FIXES that CommunityPatches bounds fixes are not switched.

### A2-EXE-09, A2-EXE-19 (CONFIRMED, perf)

* **-09** `StabFmtCut` (`StabFmt.h:155-171`): `if (n) for (k = kinds; *k; k++) if (*k == 'f') n += 310;` then
  `else { char *t = new char[n]; ...}` whenever `n > size`; `PageBarracks.cpp:11489` passes `sizeof(m_314)` = 100
  and one `'f'`, in the port branch of `CPageBarracks::Action`. Fix: a 512-byte stack buffer in `StabFmtCut` for
  `n <= 512`.
* **-19** `Menu/UnitPicker.cpp:335`: the query runs on every `Pick` when the switch is on. Fix: query only when
  `s_stabZoomCam` is set or a zoom-in is about to be issued.

### A2-MP-09, -11, -12, -13, -14 (CONFIRMED, nits)

* **-09** `Message.cpp:645-648`: `m_sendStats.count++` once per successful pass of `Send`'s loop; a message that
  sets 0x800 (`DamageMessages.cpp:234`, `SimNet.cpp:434`) makes another pass. `CPageModeC::Load` compares that
  growth with the queue growth. Not run. Fix: count in the diagnostic only a message's first pass (a counter
  raised where `first` is true), or drop the line.
* **-11** `Message.cpp:808/923/959`: `*(unsigned char *)&m_enabled |= 0x80`. Fix: a `bool` member at the end of
  `CMessenger` (allowed since 2026-11-27).
* **-12** `StabFile.h:38`: `(f->_flag & _IOERR)`. Fix: `ferror(f)`. (`CampaignRadioMessages.cpp:231` has the
  original's `fp->_flag & _IOEOF`, the same stage-3 issue.)
* **-13** `Message.cpp:958`: `unsigned short dest = msg->CheckFlags(3);` before the window test. Fix: call it
  inside the condition, after `StabInSaveWindow(this)`.
* **-14** as described; damaged data only, both readers stay in bounds. No fix needed (optionally `len < 4` for
  the escape in `CReplayMux::Write`).

### A2-CPK-12, -13, -15, -16, -17, -18 (CONFIRMED, nits and notes)

* **-12** `Utils/Geometry.cpp:113`: `float (*gb)[3] = (float (*)[3])obj->geometry->bboxMin;     // bboxMin,
  bboxMax (adjacent)` then `gb[k & 1]`; `StateMachine.cpp:883`: `(char *)cond - (int)&((CTransition *)0)->m_cond`.
  Fix: `const float *gb[2] = { bboxMin, bboxMax }`; `CTransition *tr = *it;` before the condition runs.
* **-13** `Stability.h` `StabSwitchValue`: `return !(v[0] == '0' && v[1] == 0);`, read into `char buf[16]` by
  `GetPrivateProfileStringA` (which keeps an inline comment). Fix: off when the value starts with `0` followed by
  the end, a blank or `;`, or equals `off` / `false` / `no`.
* **-15** `Modernization.cpp:44`: `kMaxViewCams = 4`; `e = &g.vent[g.vnext]; g.vnext = (g.vnext + 1) %
  kMaxViewCams;`; no entry is cleared when a camera dies. The number of cameras that pass through
  `Mod_SceneSetParameters` was not counted.
* **-16** `OTLENG_dx.CPP:890` (`s_PrimScratch = (float *)malloc(...)`, used as `PrimLock`), 
  `ParticleGenerator.cpp:324` (the fallback `EngAlloc(size, ...)`), `OTLENG_dx.CPP:3143` (`Lock` result unused,
  `p` uninitialised on failure). Fix: test each and return.
* **-17**, **-18** as described; no defect.

### A2-CPK-14, A2-SIM-05 and the cross-report claim (CONFIRMED)

`CommunityPatches/CPInterface.h:144-145`: `CPFindInterface` keeps an interface only when `cp->options->size >=
sizeof(CPPluginOptions)`. The only per-field tests in the tree are the two of `EnvSim/CPEnvSim.cpp:76/79`
(`o->size > offsetof(CPPluginOptions, fixFoggyStormsMonthWrap)` / `...RainTime`); with `o` taken from
`CPFindInterface` both are always true. The comment "an older exe's 0x40 block has no such field, off" describes
a case in which the whole interface is refused. Fix: either drop the two tests and correct the comment, or let
`CPFindInterface` accept `size >= 0x40` (the first released size) so that the per-field tests mean something.

## Confirmed, but different

### A2-SIM-07 (CONFIRMED-DIFFERENT)

The per-machine read is as described. But every listed site is frame-time code: `SunHorizontal`
(`EnvSim/SEnvMgr.cpp:1089`), the sensor tests (`Sensors/Sensors.cpp:567-584`, `:644`, `:669`), `Hydro.cpp:264`,
`Torpedo.cpp:617`, `AIShip.cpp:968`, `AIFight.cpp:880`. None runs inside `ApplyLogicUpdate`; the one mission-logic
user of darkness, `UpdateAirStrikes`, is server-only. So with different ini files each result is still computed
once, by the machine that owns it (the AI and its sensors on their master, a player's watch crew on his own
machine); a remote copy's physics is corrected by the master's state messages. The effect is an asymmetry
between players (like different realism settings), not diverging shared state, and nothing here is recomputed at
load, so **in-mission saves are not affected**. Two of the seven switches default to 0 (FixAswWaitAndListen,
FixStarShellFlareCheck). README's line "(MIS-28's random sequence, FixSunDeclination, ...) saves from other
builds replay differently" holds for MIS-28 only (A2-EXE-03).

### A2-CPK-06 (CONFIRMED-DIFFERENT)

`BezierWaypoint.cpp:295`: `STAB_RETV(size < 24, 0) char *p = data + 8;` does reject a 17..23-byte block that v1.3
accepted. But the layout is not "ID (8) + name": a property block is `[total][record size]["BezierWP\0"][child
records]` (`property/property.cpp:64-72`, `:186-196`), and `CProperty::Store` writes every declared property
(Link 8 bytes, Tangent 12, Speed, WaitTime, Flags, Events), so every block the engine writes is far above 24
bytes. A shorter one can only be hand-made and would set no property. Fix (optional): `size < 17`, and the
24-byte test only on the old-record path.

### A2-EXE-20 (CONFIRMED-DIFFERENT)

`SH3/Game.cpp:2233`: a peer length above `sizeof(m_text)` is cut and the rest is not read. That is harmless:
the messenger repositions after every message (`Message.cpp:863-864`: `if (start + header != in.m_pos) in.m_pos =
start + header;`). The second half of the finding is wrong: `m_text` is `char[1000]`, a sender's text has at
most 999 characters plus the NUL, so `m_text[sizeof(m_text) - 1] = 0` cuts nothing a correct peer sends.

## Unsettled

### A2-MP-05 (UNSETTLED)

The mechanism is right: in v1.3 a second release of a free, in-range id relinks it at the tail, sets its `next`
to 0xFFFF and lowers the count, which cuts the free list without a fault; `IDManager.cpp:188` now ignores it.
`SetObject` is dead (`m_allowSet` is never set), so ids are allocated locally and every machine and every replay
must allocate in the same order: the id sequence does matter.

What is not established is a double release that the **replay** reproduces. A replay runs message handlers and
`ApplyLogicUpdate`, not the menus. The two known candidates are outside it: GA-10 (the net sync page's
`Refresh`) and objects released after `idm->vf08()` at a mission end or load. For those the original's own
replay does not repeat the release either, so the fixed build replays an original log exactly as the original
does, and the fix cannot add a difference. A difference needs a double `ReleaseID` made by a message handler or
by mission logic in stock play. To settle: count, in a debug build, `ReleaseID` calls whose slot is not in use
(`next != 0xFFFE`, in range) during a stock mission and during a load, with the caller. SAVE_COMPAT_REVIEW's
row ("changes only a faulting case") is imprecise either way: an in-range double release is not a fault by that
document's own criteria.

## Not a bug

### A2-SIM-04 (NOT A BUG)

`SH3Sim/SimNet.cpp:489`: the `break` does leave `s->pos` behind the two ints. But the block list is the last
thing `CSimManNet::SerializeState` reads, `SerializeState` is the last call of the message's `Serialize`
(`:335-341`), and `CMessenger::Update` sets the stream to the message's end afterwards (`Message.cpp:863-864`,
quoted above). Nothing reads from the wrong offset.

### A2-CPK-11 (NOT A BUG)

`CStateMachineClass::Process` would advance a stale iterator only if a condition inserted a transition and
returned false. `AddTransition` has two callers: the script loader (`StateMachine.cpp:725`) and
`SMActionInst::PlayAnim` (`SMActionInst.cpp:150`). The only condition that reaches `PlayAnim` is `WaitForAnim`,
and on that path it returns true (`SMActionInst.cpp:111-118`: `PlayAnim(...); ...; return true;`), so the loop
breaks. There is no negating wrapper. A plugin's own condition could do it; none of the eleven files that
register actions does.
