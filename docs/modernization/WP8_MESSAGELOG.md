# WP8 item 6: the message log and the replay comparison

Stage 3a must behave as v2.0 (the VC7.1 build of branch SH3-Premodernization) within float tolerance
([STAGE3A_WORKPLAN.md](STAGE3A_WORKPLAN.md) section 6, item 6). Everything the simulation shares goes through
MessageNet as serialised messages, so one way to check this is to play the same recorded message stream in both
builds and compare the messages the two builds send, receive and deliver.

## What was built

* **`communitypatches.ini` `[Debug] MessageLog=0/1`** (default 0), in both builds: v2.0 (SH3-Premodernization)
  and 3a (SH3-Modernization). With 1, `MessageNet.dll` writes `MessageNet.log` next to `sh3.exe` (rewritten at
  every start, flushed after every messenger update). The code is `MessageNet/MsgLog.h` and seven hooks in
  `MessageNet/Message.cpp`. With 0, or with no key, no file is opened and nothing is written or allocated; each hook
  costs one test of a cached value. The key is read once by MessageNet itself, from the ini next to sh3.exe. sh3.exe
  is not changed.
* **One line per message:**
  * `S` = written into a send stream.
  * `R` = read from a received packet.
  * `D` = delivered locally.

  Each line has its order number per letter and `g=` (all lines). `t=` is the messenger clock as float bits. `ty=`
  is the object type. There are flags, the length, and the message's wire bytes as hex. The full format is in the
  header comment of `MsgLog.h`.
* **`re\tools\msglog_compare.py A.log B.log`** aligns the lines by letter and order number and prints:
  * a summary per letter;
  * the first divergence, then the first real difference;
  * every difference.

  Each line pair is classed as one of these:
  * `equal`
  * `float-near`: only floats differ, by at most 255 ulp, `--bits 8`
  * `differ`: an integer, a flag, a length or a type differs
  * `missing`

  Message types whose layout is known are decoded field by field: SH3Sim, Mission, SH3Collisions, EnvSim, the time
  compression, and sh3.exe's game info / torpedo messages (the table `LAYOUTS` in the script, from the Serialize
  bodies). Other types are compared byte by byte, with 4- and 8-byte windows tried as near floats. Exit code:
  * 0: equal or float-near only;
  * 1: something differs or is missing.

## Which recording to replay: a saved game, not a .rep

A `.rep` cannot be used. Replays record nothing in the shipped game: no menu reaches them, and the replay file only
gets its header (GAMEPLAY_FIXES.md MP-07). Career replays are not playable either (SH3B-04). The recording that does
replay is a **saved game**:
* The `.sav` is the game's message log since the mission start.
* Loading it plays that log back through MessageNet as received packets, at the save's own recorded times
  (`CPageModeB::Sync`). The random generator is seeded from the save.
* Then the `.isf` (the objects' instant save) is applied.

So the whole load is a deterministic replay in both builds, which is exactly what the log compares. In the log:
* `R` lines are the save's own messages. They must be equal byte for byte. A difference there means the two builds
  wrote or read the stream differently.
* `S` / `D` lines are what the game does with them. They must be equal apart from `float-near` values.

Once the load has finished, the game runs on real frame times. From there on the two logs drift apart by design;
compare up to the end of the load only.

Use two or three saves:
1. A career patrol saved at sea, a few hours after leaving port, with ships nearby.
2. A single mission saved with a convoy or warships in contact (sensors, AI, guns; the more units the better).
3. Optional: a save made during an attack (a torpedo running or a depth-charge attack).

The saves can come from either build: loading does not change a save.

## How to run it (the user's machine)

1. **Two game folders.** Make two copies of the game folder (never your only install):
   * one with the v2.0 build: the output of `build.cmd` on branch SH3-Premodernization, at its commit with the
     message log;
   * one with the 3a build: `build_vs.cmd`.

   Both copies need the same data files and the same `communitypatches.ini`. In each `communitypatches.ini`, set:
   ```
   [Debug]
   MessageLog=1
   ```
   Both builds read the same save folder (`Documents\SH3`, or with GWX's `UserFolderName=KC`, `Documents\KC`), so the
   saves are the same files.
2. **v2.0 run.** Start the v2.0 copy and load save 1. Wait until the game view is up and the clock runs. Touch
   nothing, then quit to Windows at once (Esc, Exit, Quit to Windows; do not save). Rename `MessageNet.log` in that
   folder to, say, `save1_v20.log`.
3. **3a run.** Do the same with the 3a copy: load the same save, quit at once, and rename `MessageNet.log` to
   `save1_vs.log`.
4. **Compare:**
   ```
   python re\tools\msglog_compare.py save1_v20.log save1_vs.log > save1_cmp.txt
   ```
   The summary at the top tells the result. Expected:
   * `R` all equal;
   * `S` / `D` equal or float-near up to the end of the load;
   * differences only near the end of the logs, from the few live frames before you quit.

   To leave out the live frames:
   1. Look up the `t=` of the last `R` line of the load in either log (`python -c "import struct;print(struct.unpack('>f',bytes.fromhex('XXXXXXXX'))[0])"`).
   2. Add `--until-time <that value>` to the compare command.

   More options:
   * `--no-time` ignores the clock values altogether.
   * `--bits N` changes the float tolerance.
   * `--max 0` prints every difference.
5. **Report.** Send the `*_cmp.txt` files. If they are small, send the logs as well; a log is several MB per minute of
   play, and it compresses well.

Set `MessageLog=0` again afterwards: the log slows the game down a little and grows quickly.

## Checked here

* Both builds built:
  * VS2022 `build_vs.cmd -Project MessageNet`;
  * VC7.1 `build_dll.py messagenet --stability`, with the check against the 1.4b original passing. The four new
    imports are allowed in `check_dll.py`: GetModuleFileNameA, GetPrivateProfileStringA, fopen and fflush.
* A native test compiled MessageNet's sources with each toolchain and checked the log through a test transport:
  * no file without an ini, and none with `MessageLog=0`;
  * with `=1`, the exact S, D and R lines, including an unknown type.

  The VC7.1 and VS2022 logs are equal. The test lives in the session scratch folder and is not in the repository.
* The compare tool was checked on made-up logs: float-near f32 and f64 fields, an integer difference, a
  missing line, a byte-wise near float of an unknown type, and `--until-time`.

## Open

* Not yet run in the game. Whether the load is fully deterministic in one build (the same build twice gives equal
  logs) is the first thing to look at: run the same build twice and compare.
* The layouts tell most floats from integers. Some 4-byte fields whose kind the sources do not establish are
  compared as `x4`: equal, or float-near when both decode as normal floats. These are SH3Sim's sub-depth and
  tube values and the contact data. The following are compared byte by byte:
  * the multiplayer messages;
  * the variable parts (ship records, sub state, the flying-ammunition blocks);
  * sh3.exe's barracks object;
  * the raw little-endian blocks of the contact message 0xC317.
* `ty=` of an `R` line whose object was not found is `ffff`. For a kind-0 message the tool then takes the type from
  the message's own prefix.
