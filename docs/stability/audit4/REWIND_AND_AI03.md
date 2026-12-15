# Audit 4: review of efc1cc5 (FixFoggyStormsCycleRewind) and 7c28250 (AI-03 FixSaveLastAttacker)

Date: 2026-11-28. Read-only review of the two unpushed commits against the code they call, tag `v1.3` and the
original `MessageNet.dll` (`vanilla/steam`). No build, no game run. Paths are relative to
`src/silenthunter_root/silenthunter3/src/` unless they start with `docs/`, `dist/`, `re/` or `src/`.

Confidence words: **confirmed** = read in the code (or the binary where stated); **plausible** = follows from
confirmed code, one link not read to the end; **needs a run** = cannot be settled by reading.

Runs done: `python -m pytest -q re/tests` (253 passed, 216 skipped); `src/tests/Stability/run_tests.py` (all seven
pass, `test_last_attacker` and `test_last_attacker_off` 440 checks each); both inis compared by script (315 keys
each, identical key sets and order, `FixSaveLastAttacker=0`, `FixFoggyStormsCycleRewind=1` in both).

## 1. Verdict

**Nothing serious.** No defect was found that corrupts a save, breaks a load, changes multiplayer, or changes
behaviour with a switch off beyond what the docs state. The findings are one gap between the stated intent and
what the weather fix achieves, one documented deviation from the switch rule, and test coverage.

## 2. Findings, most severe first

### F1 (low to medium, intent not fully met): a load can still re-roll the weather; the fix only removes the instant change after a backwards jump

`EnvSim/CPEnvSim.cpp:267-270` (the new branch), `:50` (`g_cpStiebler` starts with `lastChange = 0`), `:271`.

* **Program start, then load (the most common load).** The cycle's state is per process and is not in a save.
  After a program start `lastChange` is 0, every real stamp is far above `0 + ChangeHours` in both stamp domains,
  so the first master frame after any load starts a weather change (`:271` true). The new branch is not involved
  (`now < 0` is false). Quit, start, load therefore re-rolls the weather at once, every time. This is the behaviour
  from before the commit (and OneAlex's), but it is exactly the re-roll the commit message says a reload must not
  give. Confirmed by reading.
* **Same session, forward jump.** Loading a save whose time is more than ChangeHours after `lastChange` changes
  the weather at once as well (`:271`). Confirmed.
* **Same session, backwards jump (the fixed case).** No instant change. The next change comes at loaded time +
  ChangeHours, with a new random result, so reloading and playing to the due hour again is still a re-roll, only a
  slow one. The reload also moves the due time later than it was on the saved timeline (the save's own
  `lastChange` is unknown, so the clock restarts at the loaded hour): up to ChangeHours more of the saved weather.
  Confirmed.
* **A new mission dated earlier than the last change, same session** (a 1943 single mission, then a 1939 one or
  another career). The new branch takes it: no first-frame change, the mission's start weather holds for
  ChangeHours. After a program start the same mission begins with a change in its first frame. Before this commit
  the fix gave the first-frame change here too. Inconsistent, harmless. Confirmed.

Smallest fix, if "a load never changes the weather by itself" is wanted: it needs a user decision, because the
first-frame change of a new game is OneAlex's behaviour. Either (a) with the switch on, treat `lastChange == 0`
like the rewind (`lastChange = now`, no change), which also removes the first-frame change of a new mission and
makes the earlier-dated-mission case consistent; or (b) keep `lastChange` in a save (the planned separate patch
state area), which is the only way to keep the saved timeline's due time. If neither is wanted, the ini text
should say that the rule covers only an older save loaded in the same session (it does say "older save ... in the
same session", so the text is correct as it stands; the commit message's general claim is not).

### F2 (low, rule deviation, documented): with FixSaveLastAttacker=0 and Enabled=1 a save's entries are still used

`Mission/MisUnits.cpp:773-791` (`OnReceive`: `StabOn()` only), `:864-886` (`RestoreLastAttackers`: `StabOn()` only).

The switch gates writing only (`:840`). A save made with 1 and loaded with 0 (Enabled=1) gets its attackers back,
which is not v1.3 behaviour with the switch off (WRITING_FIXES: switch off = v1.3). The ini warning, GAMEPLAY_FIXES
AI-03 and PLAYTEST test C all say so, and FixLargeMessages reads the same way, so this is a recorded decision, not
an oversight. Confirmed. Smallest fix if the strict rule is wanted: `STAB_FIX(FixSaveLastAttacker)` instead of
`StabOn()` in `RestoreLastAttackers` (one line; the records are then read and dropped).

### F3 (low, tests): the tests cover the record format and the messenger, not the game side; the rewind branch has no test

* `src/tests/Stability/test_last_attacker.cpp:42-64`: the message is a test copy (`AtkMsg`), not sh3.exe's
  `CUnitAttackerISMsg`; its `OnReceive` has neither the `StabOn()` nor the mode-3 gate. Nothing of
  `PostLastAttacker` / `PostLastAttackers` (which units are stored, booked units, group members),
  `RestoreLastAttackers` (booked, no object, already has an attacker, multiplayer) or the order in
  `CPageGame::ResetAlpha` is executed by any test. `SH3_StabilityEnabled` always returns 1: no Enabled=0 run.
* `:232-263`, "the switch off: the save is the original's, byte for byte": `saved` is compared with `plain`, which
  the test builds itself from the same two stand-in messages. It proves that the test's own `if
  (LastAttackerWrites(...))` posted nothing; it does not compare against `CMisUnitsConfig::InstantSave` or v1.3
  output. (By reading, the claim is true: `PostLastAttackers` returns before any post, `:839-841`.)
* What the tests do prove (confirmed): they run through the real `CMessenger` compiled from MessageNet's sources;
  wire format and length 28; a reader without a creator for 0x7E skips the entry and reads the messages around
  it; damaged, short, long and truncated entries give no record and do not disturb the next message; the
  kind and resolve rules.
* `re/archive/experiments/cpdll/envsim/wx_caves.py:139-142`: game time only moves forward there, so the 24,000 steps show
  that the switch changes nothing in a forward run; the new branch itself (`now < lastChange`) is never executed.

Smallest fix: one rewind step in the weather harness (set the state's `lastChange` above the stamp, expect no
change and `lastChange == now`); for AI-03 the game-side logic can only be covered by the play tests of PLAYTEST
section 9.

### F4 (information, needs a run): AI-03 has not been played; two links are plausible only

* `Mission/MisUnits.cpp:808-811`: the save and the restore look the collision controller up on
  `unit->m_pObject`; `OnUnitDestroyed` (`:1002`) looks it up on the commander's unit object
  (`SH3Sim/AIUnit.cpp:178`). Both are the unit's root object by `game/scene.cpp:242` (`CreateUnitObject`) and
  `game/gameinfo.cpp:1383` reads the same class from the player's model root. Plausible; if they were different
  objects the fix would do nothing (no harm).
* Loading a save with entries in the original game: the MessageNet side is confirmed in the binary (below). The
  replay mux and reader were read in the matched source only (`Multiplayer/Replay.cpp:233-290`: length and
  destination, no type). PLAYTEST section 9 test D covers it; the ini warning already says it is untried.

### F5 (very low, notes)

* `Mission/MisUnits.cpp:864-870`: `RestoreLastAttackers` also runs after a failed `CPageModeB::Run` and applies
  whatever part of the `.isf` was read. Harmless (it only writes attacker ids of unbooked units). Confirmed.
* `:744-745`: the record buffer is never freed (at most 0x8000 * 16 bytes, normally 1 KB). Harmless.
* `Mission/LastAttacker.h:57-66`: the victim is identified by id, class name and unit type, not by name. Two ships
  of one class whose ids were swapped between session and replay would exchange attackers. The rest of the `.isf`
  (0x7B, 0x7D) relies on the same ids, so this adds no new assumption. Plausible only as a risk.

## 3. Checked and found correct

### efc1cc5, FixFoggyStormsCycleRewind

* **Stamp domains.** `GameHourStamp` (MonthWrap=0: year-1938 and month in the high word, day*24+hour in the low
  word, at most 767) and `GameHourCount` (MonthWrap=1: real hours) are both monotonic in game time for 1939-1945
  and positive, and the choice is fixed per process (`CPEnvSimInit`). The month wrap with MonthWrap=0 jumps
  forward, never back. Confirmed.
* **No clock that keeps being reset, no cycle that never fires.** The branch needs `now < lastChange` and sets
  `lastChange = now`, so the next frame cannot take it again; the next change is due at the first frame of the
  (ChangeHours+1)-th clock hour after it, which matches "18 to 19 hours" in PLAYTEST. Confirmed.
* **The game time cannot go backwards in a running game.** `game/scene.cpp:1451-1457` only adds; the other writers
  are the two mission initialisations (`:668`, `:836`) and the save's time message (`Menu/SaveMsgs.cpp:189-196`).
  Confirmed.
* **A load does not run the cycle with the mission's start time.** During a load the id manager is not the server
  and the master's mode is 3, so `SEnvMgr` is not master (`EnvSim/SEnvMgr.cpp:2451`) until `ConfigObject(0)`, which
  comes after the `.isf` (and with it the saved game time) has been dispatched (`Multiplayer/PageModes.cpp:345-365`);
  the first frame after the load runs as non-master (`m_bMPMode3`, `SEnvMgr.cpp:2487`, `:2767`). So the stamp the
  branch sees after a load is the loaded time. Confirmed.
* **First frames with `lastChange` 0, zero date.** A zero SYSTEMTIME gives a negative hour count (branch taken,
  `lastChange` negative, then a normal first change) or a huge packed stamp (change at once, then the branch
  restarts the clock at the real date; without the switch there would be no change for the rest of the session).
  No misbehaviour. Confirmed by arithmetic; whether a zero date ever reaches a master frame was not traced.
* **Timer bookkeeping.** The branch returns after `m_fWeatherTimer = t` and after the random first period's draw,
  exactly as the original's no-change path (`:261-265`, `:271-272`); only a change subtracts a period. Same number
  of `Random32` calls as a no-change frame. Confirmed.
* **Gates.** `foggyStormsCycleRewind = StabOn() && option` (`CPEnvSim.cpp:89`); the function is reached only with
  `foggyStormsCycle`, set only under `FoggyStormsWeather` and `ChangeHours > 0` (`:93-95`, `SEnvMgr.cpp:2542`), on
  the master only. With the switch 0 or Enabled=0 the code is the previous `:271` test alone. Confirmed.
* **Docs and inis.** Both ini texts, N3.md, communitypatches.ini.md and PLAYTEST section 8 describe the code
  (restart at the loaded time, no change at the load, no effect with ChangeHours=0, default 1). Confirmed.

### 7c28250, AI-03

* **Meaning of the attacker.** `SH3Collisions/ColisionableObject.cpp:986-992`: the shooter's unit record +0x3C, the
  SimData unit id (`SNetEntity::m_netID.id`). Other writers: the constructors (-1) and the network copy of a hit
  (`:1094`); message 0x50 has destination 5, so it is not in the save's log. `OnUnitDestroyed` (`MisUnits.cpp:1005-1013`)
  resolves the same value with SimData's id manager, machine 0, as `LastAttackerUnit` does. Stored and restored
  values are the same kind of id. Confirmed.
* **The player and other units after a load.** Kind "player" is decided at save time by `m_pPlayerUnit`'s id and
  resolved to `m_pPlayerUnit`'s id at restore (`LastAttackerResolve`); no player unit gives no restore. Kind "unit"
  needs a unit (type id 0x20001000, the idiom of `MisNet.cpp:17/300`) with the same class+type hash and an id that
  is not the player's. The victim needs the same hash, must be unbooked, have an object and no attacker yet.
  Confirmed.
* **Write path.** One call at the end of `CMisUnitsConfig::InstantSave` (`MisNet.cpp:675`), behind 0x7B/0x7D/0x7C/0x7A.
  The message mirrors the original IS messages: `m_Flags = 0`, physical destination 2, `m_To` = the mission's id,
  two id bytes first. Destination 2 is writer C only in the replay mux (`Replay.cpp:273-281`), never stream A (the
  network). Gates: switch, `m_bServer`, mission type 0 (`:839-841`); mission type is 0 for every single-player
  mission and 1 only for multiplayer missions (238 GWX mission files checked: 175 with 0, 63 with 1, all of the
  latter under MultiMissions). `m_bServer` is true again after a load (`MisNet.cpp:78`), so a save made after a
  load gets entries. Loose units are in the mission's list and members only in their group's list
  (`MisUnits.cpp:327-331`), so nothing is posted twice. Units without object or controller are skipped. Cost: one
  controller lookup and one id lookup per unit, 28 bytes per hit ship; the queue limit is 10000 and a full queue
  flushes into the `.isf`. `InstantSave` has one caller (`PageModes.cpp:546`). Confirmed.
* **Read path.** `TObjectCreator`'s constructor registers the type; 0x7E is used by no other creator in the source
  tree. `CMessenger::Update` sets `in.m_length` around `Serialize` (original code, also in v1.3) and moves to
  `start + header` whatever was read; the record is accepted only when exactly 22 bytes are left in the message.
  `OnReceive` always consumes the message and stores a record only with `StabOn()`, a valid record and master
  mode 3; the mode is 3 for the whole `.isf` dispatch and 0 at a save (`PageModes.cpp:354-355`, `:487`), and a
  saved message is sent, not delivered locally (flags 0). Confirmed.
* **The original skips type 0x7E.** `vanilla/steam/MessageNet.dll`: at 0x10004734-0x1000473e the creator map's
  find result is compared with its end and `je 0x100049c0`; at 0x100049c0 `pos = start + (header & 0x3FF)` and the
  loop continues. The same in v1.3's `Message.cpp:769`. Confirmed in the binary.
* **Switch off and Enabled=0.** Switch off: nothing is posted, `InstantSave` is otherwise unchanged. Enabled=0:
  nothing posted; a 0x7E message is created, read and dropped in `OnReceive`; `RestoreLastAttackers` clears the
  count and returns; no state is kept. Confirmed.
* **Lifetime of the records.** Cleared before request 0xCB, consumed (count zeroed) by the restore, so a second
  load, a failed load or records that arrive after a failed `Run` cannot reach a later load. Request 0xCB has one
  sender. Confirmed.
* **Order at the end of a load.** `Sync` only pumps the messenger, no frame runs (`PageModes.cpp:253-273`);
  `ConfigObject(0)` and AI-01's `SimAIAfterLoadRefresh` only set flags (`SH3Sim/AIShip.cpp:479-497`); the restore
  comes before AI-02's `ReleaseSunkCommanders`, which acts only on booked units, which the restore skips.
  Confirmed.
* **Robustness.** Magic, version, checksum over the 14 bytes from the version on, kind 1 or 2, no nil id; bytes are
  packed and unpacked one by one, big-endian, no alignment or sign dependence; a short write sets the stream's
  error flag and writes nothing; a record for a unit that is not spawned, is booked or has an attacker is ignored.
  Confirmed (and covered by the tests).
* **Save compatibility.** (a) this build, switch on: written and restored. (b) switch off, Enabled=1: not
  written, read and restored (F2). (c) original / v1.3 / Enabled=0: skipped or dropped, nothing restored. Older
  saves and saves made with 0: no record, the restore loop does nothing. Confirmed by reading; (c) in the original
  game needs a run (F4).
* **Multiplayer and other modes.** Nothing is written or restored in a multiplayer mission; a destination-2
  message never reaches the network stream; the replay viewer (mode 2) reads no `.isf`. Whether a Naval Academy
  exam can be saved was not read; if it can, it is a single-player mission and is treated like any other.
* **Docs and inis.** The ini warning, GAMEPLAY_FIXES AI-03, FIX_STATUS, PLAYTEST section 9 and KILL_CREDIT D1 match
  the code (28 bytes, type 0x7E, written only with 1, read with Enabled=1, default 0). Both inis have the same 315
  keys; `re/tests` (with `test_stab_switches.py`) passes.
