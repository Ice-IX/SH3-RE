# Mod API: decisions before implementation

For [MOD_API_DESIGN.md](MOD_API_DESIGN.md), section 17. Write your answer after each "Answer:". "agree" takes the
recommendation; anything else replaces it. Questions 1-5 are needed before step 1; 6-9 can be answered later.

## Needed before step 1

### 1. Scope of the first version

Options:
- (a) step 1 only: mods that don't change the simulation (HUD, telemetry, input, radio);
- (b) step 1, then the moon-mod filters (section 6.5);
- (c) (b) plus the weather provider (step 3).

Recommended: (b). Step 1 alone is groundwork that no real mod uses yet.

Answer: agree

### 2. Which builds get the API

Options:
- (a) VS2022 x86 and x64 only; in the VC7.1 build the hooks compile to nothing, so its matching against the
  original binaries stays intact;
- (b) all three builds, VC7.1 included.

Recommended: (a).

Answer: agree

Correction (2026-12-20, after the answer): the reason given in (a) is wrong. The VC7.1 build has not been
byte-matching since 2026-11-27 (functional builds only), so there is no matching to keep intact. (a) still holds for
other reasons: the VC7.1 build is the comparison toolchain of the test differentials, and the API's x64 half can't be
tested there. The host code is written so that VC7.1 could compile it if this changes.

### 3. Mods folder and ini layout

Recommended: a `mods\` folder next to `sh3.exe`, one subfolder per mod (a DLL, or a `mod.lua` with its scripts,
plus the mod's files). A `[Mods]` section in `communitypatches.ini` sets the load order and `Disable=`; without the
section, every mod folder loads in alphabetical order. `[Mods] Enabled=0` turns the system off.

Answer: JSGME already has a MODS folder, rather we should just look for DLLs that are next to the executable when it's run.  Lua scripts can go into a Scripts folder.

Follow-up (2026-12-20): mod DLLs are recognized by a naming rule, `*.sh3mod.dll`. Taken as recommended: a DLL mod's
files in a folder with its name next to the exe; one subfolder per script mod (`Scripts\<name>\mod.lua`); the
optional `[Mods]` section in `communitypatches.ini` for load order and switches, alphabetical otherwise.

### 4. Loading a save made with a different set of simulation mods

Options:
- (a) warn and continue: shown once on screen and in the log, naming the missing, extra or changed mods;
- (b) refuse to load.

Recommended: (a).

Answer: agree

### 5. Where the mod record and mod save data live

Recommended: a side file next to each save, in a format of our own (versioned, one block per mod). It holds the
list of simulation mods with their versions, and each mod's save data and per-unit data.

Answer: agree

## Can wait

### 6. Contacting the mod authors (Rik007, the weather mod's author, the Prize Rules author)

Recommended: once step 1 and the moon-mod filters work, so they see a working sample, not only a design. You do the
contacting.

Answer: I will handle all of this myself, don't worry about it.  Remember that you are only making the API interface, you are not doing any work of actually porting the mods.

### 7. Possible native fixes (independent of the API)

- (a) the underwater visual glitch below 5 m waves (moon mod feature 14);
- (b) escorts out of depth charges stalking forever (feature 15);
- (c) aircraft not detected at high time compression (feature 16; the cause has to be traced first).

For each: do it (as a switched fix), trace first, or not now.

Answer:  Just note that these may possibly be integrated later.

### 8. Pinning LuaJIT (needed at step 6)

LuaJIT 2.1 has no numbered releases, only a rolling branch.

Recommended: pin one commit and keep its source archive in `third_party\_downloads` with a checksum, as with musl
(MIT licence).

Answer: Agree

### 9. Multiplayer with mods

Recommended: at first, only mods that don't change the simulation are allowed in multiplayer sessions; simulation
mods follow once the comparison of mod lists between machines is built.

Answer: Agree

## Other

### 10. Anything before starting

The design says the API "fits after the x64 close-out". `origin/main` and SH3-Modernization-x64 are the same commit,
so main has all the x64 work. Still open from the x64 plan:

- **SH3-Modernization** (the Stage 3 branch x64 split from on 2026-12-17) is 111 commits behind the x64 branch on
  origin and has nothing of its own, so a merge would only move it forward. Options: (a) move it forward to the x64
  commit (`git branch -f`, then you push); (b) retire it, since main and the x64 branch carry the work; (c) leave it.
- **The replay checksum** (parked, not built): before the API, or later?

Answer:  We're going to leave everything else as-is for now and work on the SH3-Modding-API branch
