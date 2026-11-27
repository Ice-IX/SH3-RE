# Audit 2 fixes: the save path, Multiplayer and MessageNet

2026-11-27. Fixes for the confirmed findings of [verification.md](verification.md) in `Multiplayer/` (with
`GameService/`), `MessageNet/`, `FileManager/` and `Stability/StabFile.h`, plus A2-EXE-06. Not built and not run
(the user's session builds and tests after all agents finish). Paths are relative to
`src/silenthunter_root/silenthunter3/src/`; line numbers are those after the change. Every change is gated by
`[Stability] Enabled` (StabOn / STAB_* macros); with `Enabled=0` the original statements run. No save-format or
data-format change, no DLL export change, no new import (checked against the import tables of `build/b_full`; see
"Imports" below).

## Per finding

### A2-MP-01: the four-file commit is all-or-nothing

* `Stability/StabFile.h:94-208`: `StabCommitSaveSet` rewritten. Before anything is touched: every temporary must
  exist, a stale `.sh3bak` of the name is removed (it must be gone), and every old file must be replaceable
  (A2-MP-08). Step 1 moves all old files to `<name>.<ext>.sh3bak`, step 2 moves all temporaries in, step 3 removes
  the `.sh3bak` files. A failure in step 1 or 2 moves the new files back to their temporaries and the old ones back
  from `.sh3bak`; the function returns 0 with the old set in place and the temporaries left.
* New `StabRecoverSaveSet` (`:114-152`): finishes an interrupted commit (crash, power loss) with the same rule:
  while one temporary of the set is left, step 2 had not finished, so everything goes back (a final whose
  temporary is gone is a moved-in new file -> back to its temporary; every `.sh3bak` -> its final); with no
  temporary left only step 3 was cut, so the `.sh3bak` files go and the new set stays. Relies on: all four
  temporaries exist when step 1 starts, and no temporary is deleted while a `.sh3bak` of its set exists.
* `StabDiscardSaveSet` (`:198-208`) first runs `StabRecoverSaveSet` and keeps the temporaries while a `.sh3bak` is
  left (the next `StabCleanSaveLeftovers` retries); `StabCleanSaveLeftovers` hands every `.sh3bak` / `.sh3tmp` of
  the four set extensions to it (`:210-258`).
* `Multiplayer/PageModes.cpp:502-503`: `CPageModeC::Load` finishes an earlier interrupted commit of the same name
  before it writes the new temporaries (otherwise `SaveAs` would overwrite the temporaries the recovery needs);
  `:563-566`: a failed commit discards the temporaries at once (the old set is already back).
* Tests: `src/tests/Stability/test_stab_file.cpp` TestSaveSet (missing temporary, locked `.sav` in step 1 with
  rollback, new name) and TestCleanLeftovers (crash in step 1, 2 and 3).
* Limit: a new name (no old set) that crashes in step 2 can leave the first files of the new set without its
  `.sav` (no `.sh3bak` marks it). The `.sav` is moved last, so such a set is never listed; the next save over the
  name replaces it.

### A2-MP-02: the `.isf` writer and the running log are checked before the commit

* `Multiplayer/Replay.cpp:666`: new `bool m_bStabLost` in `CReplayWriter` at +0x8135 (the padding: Master.cpp's
  view allocates the original's 0x8138 bytes; `:689` a compile-time size check). Set when `SendNetChunk` drops a
  chunk (`:939`) and when `Save`'s close of the running log fails (`:850-855`, also `ferror`); cleared by `Open`
  (`:897`) and the constructor (`:885`). `Save` returns false when the log has lost data (`:875`).
* New virtual slot 14 `StabState()` (`:691-704`): 0 = file open and complete (`ferror` clear and `fflush`
  succeeded), 1 = no file and nothing lost, 2 = data lost. (Close itself is unchanged; the state is read before
  each `Open` that would close the file, which is equivalent to the verification's "make Close remember".)
* `PageModes.cpp:81, 86`: the view gains slot 9 `IsClosed` (its first caller) and slot 14.
* `PageModes.cpp:497`: before the first `SaveAs` the save is refused while writer C `IsClosed()` or its state is not
  0 (the MP-03 entry's "refuse when writer C IsClosed()"). `:521`: the running log is checked again before it is
  closed for the `.isf` (the Update in between wrote to it). `:560-566`: after the InstantSaves the `.isf`'s state
  is read before `Open(cur)` closes it; a broken `.isf` sets `ok = false` and discards the temporaries instead of
  committing (in-place saves with over-long names: `ok = false` only).

### A2-MP-03: large messages always reliable (MP-20, FixLargeMessages)

* `MessageNet/Message.cpp:533`: `StabSendLarge` sends with `reliable = true` whatever flag 0x100 says; comment
  `:488-498` explains GameServer's 0x400-byte UDP buffer. The save log is unchanged: the replay mux passes the
  reliable bit to `SendNetChunk`, which does not store it, and the order of Send calls is the same. A large
  unreliable message may now reach a peer before reliable messages still waiting in their stream (unreliable and
  reliable messages had no common order before either).
* Test: `test_msgnet_save.cpp` (an unreliable 2000-byte message arrives on the reliable path).
* Not changed: GAMEPLAY_FIXES.md / FIX_STATUS.md text for MP-20 ("a network packet may be 0x1000 bytes") - docs are
  not mine; the line should say "always sent reliably (the server's UDP buffer is 0x400 bytes)".

### A2-MP-04: a held follow-up reaches this save too (MP-13, FixSaveWindowMessages)

* `PageModes.cpp:554-558`: when closing the window (GetStat 0x1300) returns held messages, one more Update runs
  while writer C is still the `.isf`, so the held messages go into this save's `.isf` (as the original), and the
  writer keeps a copy of the chunks it writes meanwhile (`StabCapture(1)` / `(3)`). After the running log is reopened
  and its time set, the copy is appended to save.tmp (`:569`, `StabCapture(2)`), so every later save has them as
  well (as MP-13 intended). The fail path drops a copy (`:571`). Without held messages (always with the switch off,
  default 0) nothing changes.
* `Replay.cpp:707-760`: `StabCapture` (new slot 15) and the capture buffer (file statics: one save at a time on the
  game thread; `realloc`/`free`; a failed allocation marks the running log lost instead of writing a partial copy);
  `SendNetChunk` copies a written chunk only while capturing (`:934-935`).
* Second-order follow-ups posted during that Update (window closed) are sent in the same pass and copied too: in
  the original they were in the `.isf` as well.

### A2-MP-06: an empty `.rsf` is no failure

* `PageModes.cpp:511`: when writer B's `SaveAs` fails and writer B has no file (`StabState() == 1`), the save goes on
  (SaveAs has created the empty `.rsf` temporary, as the original wrote an empty `.rsf`). MP-03's check stays for
  writer C.

### A2-MP-07: the recording survives the two remaining causes

* `PageModes.cpp:497`: `cur` and `t` are taken before the first `SaveAs` (with the fixes on; the original statements
  at `:519-520` stay). `:571`: on the fail path the running log is reopened when this save started with it intact
  (`stabRetry`) and the writer is left without a file (`StabState() == 1`: Save's reopen or the `.isf` Open failed);
  a writer that lost data is not reopened, so later saves keep refusing a log with a hole.
* `PageModes.cpp:451, 462`: `CPageModeC::Save` returns false when save.tmp cannot be opened (the mission still starts
  as before; sh3.exe's `CPageGame::ResetAlpha` ignores the result, so nothing else changes; every save then refuses
  via A2-MP-02).

### A2-MP-08: a read-only target is refused

* `StabFile.h:28-37`: `StabCanReplace`: an existing final that `fopen(final, "r+b")` cannot open (read-only, or locked
  against writing) is refused, as the original's `fopen(final, "wb")` refused it. Used by `StabReplaceFile` (`:49`)
  and by the commit's pre-check (`:157-164`) before anything is renamed. (CRT only: Multiplayer imports no
  GetFileAttributesA.)
* The verification's "clear the attribute of a leftover `.bak`" is not needed: a read-only final is never moved
  now, so no read-only `.sh3bak` arises; old `.bak` files are no longer ours (A2-EXE-06).

### A2-MP-09: the MP-13 diagnostic counts messages

* `Message.cpp:484-486, 573, 619, 645, 660`: new counter `s_stabSentMsgs` (GetStat 6), raised once per message in
  `Send` (also for a large message), whatever the number of send passes; `m_sendStats` is unchanged (the network
  monitor shows it). `Multiplayer/MultiplayerShared.h:75-76` `STAB_MSGSTAT_SENTMSGS`; `PageModes.cpp:543-548` uses it.
  An original MessageNet answers 0, so the line never fires with one. Test: `test_msgnet_save.cpp` (a 0x800 message:
  two passes, one message).

### A2-MP-10: a worker after a timed-out StopThread

* `Multiplayer/Master.cpp:291-294`: new members `m_nStabGen` (volatile) and `m_hStabOld`; `:347, :492-506`:
  `StabThreadProc` gets a malloc'ed {master, generation} and runs while its generation is current; `:508-531`
  `StartThread` (fixes on): closes the left worker's handle once it has ended, starts a worker of the current
  generation whenever none runs, and keeps the existing mutex (a left worker still in Action locks and releases
  it); `:543-567` `StopThread` (fixes on): raises the generation, and on a timeout keeps the worker as `m_hStabOld`
  and the mutex open; the mutex is closed only when no worker is left. The constructor zeroes both (`:800-801`).
  `Enabled=0`: the original code (the earlier MP-14 statements were replaced by this).

### A2-MP-11: the re-entry flag is a member

* `MessageNet/Messenger.h:149`: `bool m_bStabInUpdate` at the end of CMessenger (private to MessageNet.dll, made by
  its own `new`; size 0x54 now, `:5`); `Message.cpp:824, 939, 974, 1065` use it instead of bit 7 of `m_enabled`.

### A2-MP-12: no `FILE::_flag` read

* `StabFile.h:63-75`: `StabCloseAndReplace` uses `ferror(f)`. In VC7.1 `ferror` is a stdio.h macro over the same
  flag (Multiplayer.act's `Save` already uses `ferror`/`feof` and imports neither), so FileManager gets no new
  import; VS2022 has the function.
* Not mine: `Mission/CampaignRadioMessages.cpp:231` (`fp->_flag & _IOEOF`, the original's) needs `feof(fp)` in stage 3.

### A2-MP-13: CheckFlags only inside the window

* `Message.cpp:974`: `msg->CheckFlags(3)` is evaluated inside the condition, after `StabInSaveWindow(this)`; with
  `Enabled=0` (the window never opens) Post makes no extra call.

### A2-MP-14: the two readers agree on a damaged extended length

* `Message.cpp:847`: Update also drops the rest of a packet when the extended length runs past the packet;
  `Multiplayer/Replay.cpp:265-270`: the mux treats an extended length below 4 as the end of the chunk. Damaged data
  only; well-formed packets read as before. Test: `test_msgnet_save.cpp`.

### A2-EXE-06: only our own temporaries are touched

* `StabFile.h:11-16`: `STAB_TMP_SUFFIX ".sh3tmp"`, `STAB_BAK_SUFFIX ".sh3bak"` (`STAB_SUFFIX_LEN` 7), used by
  `StabReplaceFile`, the commit, the recovery and the cleaner. `StabCleanSaveLeftovers` (`:210-258`) looks only for
  `*.sh3bak` / `*.sh3tmp` (and checks the long name really ends so); `StabIsSaveExt` and its `_stricmp` are gone.
  A player's `MySave.sav.bak`, `x.sav.tmp`, `crew_config_x.cfg.tmp` stay (test: TestCleanLeftovers).
* Writers: `FileManager/IniFile.cpp:92, 98-99` (the ini temporary `<file>.sh3tmp`; MAX_PATH test with the longer
  suffix); `Multiplayer/PageModes.cpp:486-488, 507, 510, 514, 518` (the four save temporaries; the MAX_PATH test
  `strlen(dir) + strlen(file) + 5 + 7 < 260`).
* The final names are unchanged, so a normal save writes the same files as before. Leftovers named `.tmp` / `.bak`
  by the build before this change are no longer cleaned (they are not listed: SH3B-49 lists only `*.sav`).

## Imports

No new import in any image: Multiplayer.act already imports `fopen fclose fflush rename remove sprintf malloc
realloc free memmove` (msvcr71) and `CreateThread CreateMutexA WaitForSingleObject CloseHandle Sleep` (kernel32);
`ferror` is a macro; `memmove` is used instead of `memcpy` (not imported). FileManager.dll uses only
`StabCloseAndReplace` of StabFile.h (unreferenced static functions are not emitted: Multiplayer never imported the
cleaner's FindFirstFileA / `_stricmp`). The exe's cleaner now also calls `fopen`/`rename`/`remove` (msvcr71, already
imported by sh3.exe).

## Layout changes (all inside one module)

* `CReplayWriter` (Multiplayer.act): one bool in the padding (size stays 0x8138, checked at compile time); two new
  virtual slots (14, 15) at the end of its own vftable (not exported).
* `Master` (Multiplayer.act, a function-local static): two members at the end.
* `CMessenger` (MessageNet.dll, private, not exported): one bool at the end (0x50 -> 0x54).

## Tests updated

* `src/tests/Stability/test_stab_file.cpp`: new suffixes; A2-MP-08 (read-only final, `StabReplaceFile` and the set);
  A2-MP-01 (missing temporary, locked `.sav` with rollback, new name; crash recovery in steps 1, 2, 3); A2-EXE-06
  (foreign `.bak` / `.tmp` files survive).
* `src/tests/Stability/test_msgnet_save.cpp`: A2-MP-14 (escape past the packet), A2-MP-03 (unreliable large message
  sent reliably, switch on), A2-MP-09 (GetStat 6 vs. send passes).

## Outside my files (not changed)

* `src/tests/FileManager/test_fm_inifile_stab.cpp:76` still checks that `stab_save.ini.tmp` does not exist; it passes
  but should test `stab_save.ini.sh3tmp` now.
* `Mission/CampaignRadioMessages.cpp:231`: `fp->_flag & _IOEOF` (A2-MP-12's stage-3 note).
* No SH3/Pages caller needs a change: `gameinfo.cpp:4670` and `PageLoadInMission.cpp:117` call
  `StabCleanSaveLeftovers()` with the same signature and in the same folder.
* Docs (GAMEPLAY_FIXES / FIX_STATUS / SAVE_COMPAT_REVIEW): MP-20 should say large messages always go reliably;
  MP-04 should describe the `.sh3tmp` / `.sh3bak` names and the all-or-nothing commit; MP-13 that held messages go
  to this save's `.isf` and to the running log.

## Left

* A2-MP-05: not mine (left unresolved by the user).
