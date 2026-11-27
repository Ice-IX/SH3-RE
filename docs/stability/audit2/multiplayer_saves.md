# Audit 2: Multiplayer, MessageNet, FileManager and the save path

Date: 2026-11-27. Scope: `git diff v1.3 HEAD` in `Multiplayer/` (with `GameService/`), `MessageNet/`, `FileManager/`,
`Stability/StabFile.h`, and the sh3.exe save/load pages as far as the save path needs. Read-only: nothing was built or
run, so every finding is from reading the code. "Confirmed" means the code path is as described; whether the trigger
occurs in play is stated separately.

Paths are relative to `src/silenthunter_root/silenthunter3/src/`.

| Id | Severity | Fix | One line |
|---|---|---|---|
| A2-MP-01 | corruption | MP-04 | The four-file commit is not all-or-nothing: a failed or interrupted rename leaves a mixed save set |
| A2-MP-02 | corruption | MP-04 / MP-03 | A failed `.isf` write (or a running log that stopped) is not noticed before the commit |
| A2-MP-03 | wrong behaviour | MP-20 | An unreliable large message never arrives in multiplayer (server UDP buffer 0x400) |
| A2-MP-04 | wrong behaviour | MP-13 | A held remote-only follow-up is in neither file of the save being written |
| A2-MP-05 | save compatibility / determinism | MP-16 | After a double release the fixed build hands out other ids than the original |
| A2-MP-06 | wrong behaviour | MP-03 | A save is refused when the `.rsf` writer has no file, although nothing reads `.rsf` |
| A2-MP-07 | wrong behaviour | MP-05 | Two of the four MP-05 causes still stop the recording |
| A2-MP-08 | wrong behaviour | MP-04 | A read-only save file is now replaced, and its `.bak` stays |
| A2-MP-09 | wrong behaviour (diagnostic) | MP-13 | The MP-13 log line probably fires on ordinary saves |
| A2-MP-10 | wrong behaviour | MP-14 | After a timed-out StopThread the next StartThread starts no worker |
| A2-MP-11 | nit | MP-19 | The re-entry flag lives in bit 7 of a `bool` |
| A2-MP-12 | nit | GW-SaveFileAs | `StabCloseAndReplace` reads `FILE::_flag` |
| A2-MP-13 | nit / perf | MP-13 | `Post` makes one more virtual call per message, also with Enabled=0 |
| A2-MP-14 | nit | MP-20 | The two readers treat a damaged extended length differently |

No crash and no "Enabled=0 differs" finding in this scope.

## Findings

### A2-MP-01: the save set commit can leave a mixed set (corruption)

- **Where:** `Stability/StabFile.h:113-127` (StabCommitSaveSet), `:14-31` (StabReplaceFile), `:64-93`
  (StabCleanSaveLeftovers); caller `Multiplayer/PageModes.cpp:543`.
- **Fix id:** MP-04.
- **What is wrong:** StabCommitSaveSet replaces `.rsf`, `.psc`, `.isf`, `.sav` one after another. When one replace
  fails it sets `ok = 0` and carries on with the next file, and nothing puts back the files already replaced. So:
  - `.sav` fails (the last one): the new `.rsf`, `.psc`, `.isf` are in place next to the old `.sav`.
  - `.isf` fails: the loop still replaces `.sav`, which gives new `.sav` + old `.isf`, the set MP-04 exists to prevent.
  The same holds for a crash or power loss between the renames. The next folder listing then runs
  StabCleanSaveLeftovers, which deletes the remaining `<name>.sav.tmp` (`:89`), so the mixed set becomes permanent
  and loads without any warning (CPageModeB::Run applies the `.isf` after the `.sav` log).
- **Trigger:** another process holds the old `.sav` or `.isf` open without delete sharing (a backup or sync client on
  the Documents folder, a virus scanner) while the player saves over an existing name; `rename(final, bak)` then
  fails and so does `rename(tmp, final)`. Or a crash in the commit window.
- **Compared with the original:** the original opens `.sav` first, so a locked `.sav` failed the save before any file
  was touched. Here the same lock gives a mixed set, so this case is worse than v1.3.
- **Confidence:** confirmed by reading; the trigger is plausible, not observed.
- **Direction:** keep all four `.bak` files until all four renames succeeded and roll back on any failure; stop at the
  first failure.

### A2-MP-02: a broken `.isf` or a stopped running log is committed as a good save (corruption)

- **Where:** `Multiplayer/PageModes.cpp:540-545`; `Multiplayer/Replay.cpp:742-754` (Close: `fflush` / `fclose`
  results dropped), `:827-848` (SendNetChunk only sets `m_bClosed`).
- **Fix id:** MP-04 (and the second half of MP-03's fix text: "refuse to start when writer C IsClosed()").
- **What is wrong:** the `.sav`, `.rsf` and `.psc` temporaries have their writes and closes checked, the `.isf` does
  not. The `.isf` is written by SendNetChunk; a failed write sets `m_bClosed` and every later chunk is dropped.
  `w->Open(cur, 0, true)` then closes the `.isf.tmp` through Close, which ignores `fflush` and `fclose`, and `ok` only
  says whether save.tmp reopened. The commit runs regardless and replaces the old `.isf`. Nothing calls `IsClosed()`
  (slot 9), neither after the InstantSave loop nor before SaveAs. The second case: a write error on save.tmp during
  play closes writer C; the next save copies the truncated log, reopens the writer and reports success, with a hole in
  the log from then on.
- **Trigger:** the disk fills while the `.isf` is written (it is the last file, after the big `.sav.tmp`), saving over
  an existing name. The old complete set is replaced by a new `.sav` with a truncated `.isf`, and the page says
  "saved".
- **Confidence:** confirmed by reading. Note that a buffered `fwrite` often reports the error only at `fclose`, so
  the test must include Close's result, not only `IsClosed()`.

### A2-MP-03: an unreliable large message is lost in multiplayer (wrong behaviour)

- **Where:** `MessageNet/Message.cpp:493-529` (StabSendLarge passes `reliable` on);
  `Multiplayer/Client.cpp:636-642, 605` (OnSend, `SendA(..., u, 0)`: never direct);
  `Multiplayer/GameService/Source/GameClient.cpp:62-78` (unreliable goes to the server by UDP);
  `GameService/Source/GameServer.cpp:1193` (`RecvFrom(m_UdpBuf, 0x400, ...)`).
- **Fix id:** MP-20 (FixLargeMessages).
- **What is wrong:** the comment and GAMEPLAY_FIXES.md say a network packet may be 0x1000 bytes. That is true for TCP
  and for the client's own receive buffer, but every unreliable game packet goes through the server's UDP socket,
  whose receive buffer is 0x400 bytes. A larger datagram fails with WSAEMSGSIZE, is logged as "UDP Socket error" and
  dropped, and that read pass ends. A large message is always above 0x3FF bytes, so an unreliable one (flag 0x100
  clear) can never arrive. The sender counts it as sent (no MP-20 line) and records it in its own log.
- **Trigger:** a multiplayer session with FixLargeMessages=1 and an unreliable message above about 1 KB.
- **Confidence:** confirmed by reading. (The original has the same limit for an unreliable packet of 0x3F5 to 0x3FF
  bytes.) Saves and reliable messages are not affected: mux streams 0x1000, chunk size field 16 bits, reader and
  writer buffers 0x8000, `GS_MSG_DATA` 0xff4, `m_Packet` 0x1000 all hold 0xE00.
- **Direction:** send a large message reliably whatever its flag, or count it as dropped when it is unreliable and a
  network transport is attached.

### A2-MP-04: MP-13 moves a follow-up message out of the save being written (wrong behaviour)

- **Where:** `MessageNet/Message.cpp:958-962` (Post holds), `:570-578` (the splice at 0x1300);
  `Multiplayer/PageModes.cpp:496` (the `.sav` copy) and `:540`.
- **Fix id:** MP-13 (FixSaveWindowMessages).
- **What is wrong:** the `.sav` of this save is copied from save.tmp before the window opens. A held message is
  queued after the window and reaches save.tmp on the next Update, so it is in later saves but in neither the `.sav`
  nor the `.isf` of the save being written. The original put it in this save's `.isf`. For a message with a local
  part the load regenerates it (the handler reacts to the `.isf` message again). For a remote-only follow-up (class
  0 or 3) it does not: during a load a sent packet goes to the reader's SendNetChunk and is dropped, so that state
  change is applied by an original save and missing from a save made with the switch on. The documents say only that
  the held messages "go to the running log".
- **Trigger:** a handler that posts an undelayed remote-only message in reaction to a message delivered in the save
  window. None is known (the MP-13 entry says the same), so this is a design gap, not an observed loss.
- **Confidence:** confirmed by reading; occurrence unknown.
- **Direction:** write held messages to both writers, or to the `.isf` as well as the running log.
- **Also checked:** saves happen only in master mode 0, where source A is always empty (`PageModes.cpp:450, 356`),
  so "no network reads in the window" changes nothing today.

### A2-MP-05: MP-16 changes id allocation after a double release (save compatibility / determinism, plausible)

- **Where:** `MessageNet/IDManager.cpp:188`.
- **Fix id:** MP-16 / GA-10.
- **What is wrong:** in the original a second release of a free id does not fault: it cuts the free list and lowers
  the count, and later RegisterObject calls hand out other ids (the table grows early). With the fix the second
  release is ignored and the ids continue as if it had not happened. Messages in a save log address objects by id.
  If a double release happens before the save point, a log recorded by the original replays against different ids
  in this build, and the other way round. In multiplayer two peers with different `Enabled` values diverge the same
  way. SAVE_COMPAT_REVIEW.md lists MP-16 as "changes only a faulting case", but by that document's own criteria a
  cut free list is not a fault.
- **Trigger:** needs a stock double or stale release inside a mission. GA-10 (the chat page's Refresh) is the one
  known candidate and its frequency is "not confirmed".
- **Confidence:** plausible; the mechanism is confirmed by reading, the occurrence is not.

### A2-MP-06: MP-03 also fails the save for the unused `.rsf` writer (wrong behaviour)

- **Where:** `Multiplayer/Replay.cpp:765`, reached from `Multiplayer/PageModes.cpp:500` (`wb->SaveAs`).
- **Fix id:** MP-03.
- **What is wrong:** `Save` now returns false for any writer without a file. Writer B (replay.tmp) is opened at
  `PageModes.cpp:445` with the result ignored and is never attached to the recorder (MP-07). If that open failed, the
  original wrote an empty `.rsf` and completed the save; now every save of the mission is refused, for a file MP-07
  declares unread.
- **Trigger:** replay.tmp cannot be created or appended at mission start or after a load while save.tmp can (a
  read-only or locked replay.tmp).
- **Confidence:** confirmed by reading; the trigger is rare.

### A2-MP-07: MP-05 covers two of its four causes (wrong behaviour)

- **Where:** `Multiplayer/PageModes.cpp:508` (`cur` is taken only after the three copies), `:548`;
  `Multiplayer/Replay.cpp:785`; `PageModes.cpp:445, 448`.
- **Fix id:** MP-05 (FIX_STATUS.md: "fixed").
- **What is wrong:** cause 4 of the entry: `Save`'s own reopen `fopen(m_Name, "ab")` fails, `m_pFile` stays 0,
  SaveAs returns false, and the fail path does nothing because `cur[0]` is still 0. Cause 3: CPageModeC::Save still
  ignores both Open results. In both cases the mission is no longer recorded. Thanks to MP-03 each later save now
  reports failure instead of writing an empty `.sav`, but the log is lost.
- **Trigger:** a lock on save.tmp at the moment of the reopen, or an unwritable data folder at mission start.
- **Confidence:** confirmed by reading.
- **Direction:** take `cur` before the first SaveAs; retry the reopen on the fail path.

### A2-MP-08: a read-only save is replaced (wrong behaviour)

- **Where:** `Stability/StabFile.h:21-30`.
- **Fix id:** MP-04.
- **What is wrong:** `rename` moves a read-only file, so StabReplaceFile replaces a write-protected `.sav` / `.isf`.
  The original's `fopen(name, "wb")` failed on it and the save was refused. `remove(bak)` then fails on the
  read-only `.bak`, and StabCleanSaveLeftovers cannot delete it either, so `<name>.sav.bak` stays in the folder.
  (The ini writer is not affected: MoveFileExA refuses a read-only target.)
- **Trigger:** a player who write-protects save files and saves under the same name.
- **Confidence:** confirmed by reading (Win32 rename semantics, not run).

### A2-MP-09: the MP-13 diagnostic counts send passes, not messages (wrong diagnostic)

- **Where:** `Multiplayer/PageModes.cpp:523-538`; `MessageNet/Message.cpp:645-648` (the count per pass).
- **Fix id:** MP-13 (the diagnostic runs with Enabled=1, not behind the switch).
- **What is wrong:** `sent` is the growth of the send counter, which Send raises once per successful pass. A message
  that splits itself with flag 0x800 (CSaveDamageMessage splits at about 22 zones, CSimManNet) is posted once and
  counted two or more times. `sent > posted` is then true for an ordinary save, and the line "MP-13: ... messages
  written to the .isf" is logged although nothing foreign went into the `.isf`. That contradicts "a normal session
  leaves no file" (MultiplayerShared.h) and uses up the 200-line limit of MPStability.log that MP-20 and MP-106
  share.
- **Trigger:** probably any save with a unit of more than about 22 damage zones.
- **Confidence:** plausible (arithmetic from the code; not run).

### A2-MP-10: no worker thread after a timed-out StopThread (wrong behaviour)

- **Where:** `Multiplayer/Master.cpp:489-496, 503`.
- **Fix id:** MP-14.
- **What is wrong:** after a timeout StopThread keeps `m_hThread` and leaves `m_nStop` set. A StartThread that comes
  before the old worker has left Action sees a live handle, starts nothing and does not clear `m_nStop`; the old
  worker then exits. No worker runs until the next StartThread, so the network is not served during that load. The
  original started a second worker here (the MP-14 bug).
- **Trigger:** a worker Action longer than 2 s at StopThread (a blocking connect or download), then a load.
- **Confidence:** plausible, by reading.

### A2-MP-11: the Update re-entry flag is bit 7 of `bool m_enabled` (nit)

- **Where:** `MessageNet/Message.cpp:808, 923, 959`.
- **Fix id:** MP-19 (MP-13 depends on it).
- **What is wrong:** WRITING_FIXES.md rule 5 forbids such tricks and now allows a new member. `SetEnabled`
  (`:381-384`) would clear the bit. No caller of SetEnabled exists, so there is no failure today.
- **Confidence:** confirmed by reading.

### A2-MP-12: `StabCloseAndReplace` reads `f->_flag & _IOERR` (nit, stage 3)

- **Where:** `Stability/StabFile.h:38`.
- **Fix id:** GW-SaveFileAs.
- **What is wrong:** `FILE` has no `_flag` member in the VS2022 runtime, so this does not compile in stage 3;
  `ferror` is the portable form.
- **Confidence:** confirmed by reading.

### A2-MP-13: one more virtual call in every Post (nit / perf)

- **Where:** `MessageNet/Message.cpp:958`.
- **Fix id:** MP-13.
- **What is wrong:** `msg->CheckFlags(3)` runs for every posted message, also with Enabled=0 and with the switch off;
  it is needed only inside the window. No side effect, so Enabled=0 behaves as v1.3.
- **Confidence:** confirmed by reading.

### A2-MP-14: the two readers disagree on a damaged extended length (nit)

- **Where:** `MessageNet/Message.cpp:829-833`; `Multiplayer/Replay.cpp:265-267`.
- **Fix id:** MP-20.
- **What is wrong:** Update drops the rest of the packet for an extended length below 4 and does not compare it with
  the packet size; the mux accepts 2 and 3 and stops only when the length passes the chunk. Only damaged data is
  concerned and both stay in bounds. For well-formed packets the two parse the escape the same way (16-bit length of
  the whole message, both header words included), and the replay reader does not walk packets.
- **Confidence:** confirmed by reading.

## Checked, no issue

- **Enabled=0 equals v1.3:** every change in Message.cpp, IDManager.cpp, MessageNetImpl.h, Replay.cpp, PageModes.cpp,
  Client.cpp, Master.cpp, FileTransfer.cpp, the lobby and session files, GameService and IniFile.cpp is behind
  `StabOn()` or a STAB macro, apart from side-effect-free extras (A2-MP-13, zeroing `m_nStabWaitStart`,
  `s_pStabMaster`). The save window cannot open and the 0x3FF escape is not read with Enabled=0.
- **MP-20:** the escape value cannot occur in the original format (stream 0x3FF, machine byte, so at most 0x3FE);
  only CMessenger::Send produces packets. StabSendLarge's stream handling, header bits and ordering (the stream is
  flushed before the large packet) are right. The self-splitting messages (0x800) never reach it. No reader of the
  stream's length field at +0 was found.
- **MP-13:** CancelMessage, Reset and the destructor handle the held list; the window is always closed (no exit
  between 0x1301 and 0x1300); the statics are initialised; switch off means 0x1301 answers 0. Repeat messages (0x400)
  stay in the queue and are not held.
- **MP-19:** no call path was found that runs the save (0x12F, a menu button) or the load fast-forward (0xCB, from
  CPageGame's Show) from inside Update, so the guard does not empty a save or stall Sync.
- **CPageModeC::Load exit paths:** every `goto fail` discards the temporaries; `w`, `t` and `cur` are not used before
  they are set; after a load nothing keeps `<name>.sav` / `.isf` open (the reader is deleted in Run), so saving over
  the loaded name works.
- **MP-06, MP-07, MP-09, MP-10, MP-103, MP-01:** as described in SAVE_COMPAT_REVIEW.md.
- **MP-15, MP-17, MP-22:** in-use ids are always below `size()`; IsNil's header body is not compiled for a
  dllimport class.
- **MP-18:** the known open question of SAVE_COMPAT_REVIEW.md (kept by decision); nothing new.
- **MP-21:** the messenger is leaked at exit with the fixes on; Enabled=0 deletes it as before.
- **MP-101, MP-102, MP-104, MP-105, MP-106, MP-107, MP-116, MP-117, MP-118:** end states equal the original's in the
  non-faulting cases; `m_nStabWaitStart` is zeroed through Reset; the client lock is recursive and absent without a
  worker.
- **MP-108 to MP-115, MP-02, MP-28, MP-201 to MP-208:** faulting cases only. MP-203's 0x1000 limit equals the
  buffers.
- **FileManager (GW-SaveFileAs, GW-CreateIniData, GW-SetPrivateProfileString, GW-NewSection, KRN-20 to KRN-23):**
  same bytes written; the section map is a multimap and DeleteSection erases its entry, so KRN-20 finds re-created
  sections. Not checked: the temporary-and-rename ini save under UAC file virtualisation (a game installed in
  Program Files).
- **StabCleanSaveLeftovers:** both callers change into the save folder first and skip the call when that fails.
- **Layout:** `CClient` grew at its end and is created only inside Multiplayer.act; no new dependence on alignment or
  on neighbouring globals in this scope (`CReplayMux::Write` walks `&m_pSourceA` as an array, unchanged from v1.3).
- **Hot paths:** per message a few `StabOn()` tests; `StabMpPoll` once per master Action. Nothing measurable.
