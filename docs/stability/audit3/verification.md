# Audit 3: verification of the findings

2026-11-27. Read-only verification of every finding in `docs/stability/audit3/*.md` (115 numbered findings plus
the reports' nits, "known" sections and table spot-checks). Nothing was built, committed or run in the game.

How it was done, and what that means for trust:

* Eight sub-readers each verified one report slice against the v1.3 source (original behaviour), HEAD (ours), the
  original binaries (capstone disassembly of `vanilla/steam/*`, `vanilla/sh3.exe.vanilla` for sh3.exe) and the
  stock 1.4b data (`E:\SteamLibrary\...\Silent Hunter 3\data`) and GWX data. Their per-finding sections are
  reproduced in part 4 as written.
* The lead re-checked personally (code read and, for the reconstruction findings, own disassembly of the
  original) every finding marked crash / corruption / data loss and every confirmed reconstruction difference
  that changes behaviour. These are marked **[lead]** in the tables. Everything else rests on one sub-reader's
  reading and is marked **[sub]**: treat it as checked once, not twice.
* The precision question (A3-DLL-04) was settled by the lead with source, import tables and emulation runs
  (part 2).

## 1. Counts

| verdict | count | ids |
|---|---|---|
| CONFIRMED | 97 | all not listed below |
| CONFIRMED-DIFFERENT | 15 | A3-FIX-03; A3-G1-03, -09, -12, -25, -38, -39; A3-G2-06, -07, -08, -17, -18; A3-COL-02; A3-KES-01, -03 |
| NOT A BUG | 2 | A3-G1-13, A3-G2-24 |
| UNSETTLED | 1 | A3-G1-34 (code confirmed, trigger with stock zones not established) |

Two findings are confirmed but need no action because of what verification found: A3-COL-10 is already fixed
at HEAD (`Stability.h:82`), and A3-FIX-03 / A3-G1-12 / A3-G2-07 / A3-G2-08 are not reachable with the shipped
code and data. A3-SIDE has 17 entries here: the 9 numbered ones and the report's 8 nits as A3-SIDE-10..17.

Additional findings made during verification (not in the audit reports; all by reading, once):

* **V-01** (crash-class, category A): the at-sea career date tick still reaches a silent `exit(0)` when the
  last flotilla has ended. `game/gameinfo.cpp:5194` -> `UpdateCareerDate` -> `UpdateCareerAfterDays` ->
  `SH3/Pages/CareerUtils.cpp:1229 exit(0)` (and `:1289`, after a message box). SH3A-10's fix (FixLateWarQuit)
  guards only "Start patrol" and the patrol end. Stock data: 1 July 1945; GWX: 31 May 1945. [lead: code path
  read at HEAD, no guard present; not run]
* **V-02** (NaN only, reconstruction): `CZoneState::SetDamage` 0x10007120 returns 0 for a NaN sum in the
  original and NaN in ours (`DamageEffects.cpp:1029`). Same class as A3-COL-07. [sub]
* **V-03** (data loss, part of A3-G2-13): with no waypoint passed, a save made before the map was drawn lacks
  the boat-position head, and the next load drops the first waypoint. [sub; mechanism read by the lead]
* **V-04** (precision, Kernel): `sTransform3DController::Action`'s `ActionComposeOriginal` spills partial sums
  to doubles, so at 64-bit it is not strictly bit-identical to the original (rare 1 ulp). [sub]
* **V-05** (open row): the SH3Sim table row `CSimSubTorpedoNet::SerializeState` 0x1002bae0 says "see notes"
  and the report has no such note. Nobody read that function in this verification either. UNSETTLED.

## 2. A3-DLL-04: which x87 precision the game logic runs at

**Answer: 64-bit (extended) precision during every frame, in the original and in our build. The "exact at the
game's 24-bit precision" justification in docs/dll-rebuild is wrong, and the accepted "53-bit-only" exceptions
are live in the game.**

Evidence:

* `SH3/Main.cpp:156` (HEAD; v1.3 :153), first statement of `DoFrame`: `_controlfp(_PC_64, _MCW_PC);`. The
  function is MATCH (0x00401c10), so the original does the same at the start of every frame. `g_pGame->Update`
  (simulation, controllers' `Action`, menus, render) runs inside that frame.
* `Kernel/OTLENG_dx.CPP:424`: `pD3D->CreateDevice(0, D3DDEVTYPE_HAL, hwnd, VertexProcessing, ...)` with
  `VertexProcessing` = hardware / mixed / software only: no `D3DCREATE_FPU_PRESERVE`. Direct3D 9 therefore
  switches the calling thread to 24-bit precision when the device is created (and, as far as documented
  behaviour goes, again on `Reset`); it does not do so per call. DoFrame raises it again at the next frame.
  **Not measured:** that D3D9 leaves the control word alone between CreateDevice / Reset and the next call was
  not tested (no run, no network); it is the documented D3D9 behaviour, and the original developers' own
  per-frame `_controlfp` only makes sense if it holds.
* Other writers of the control word in the 27 original images (import scan of every image for `_controlfp`,
  `_control87`, `_clearfp`, `_fpreset`):
  * EnvSim.act `EnvDate::JulianDay` (`EnvSim/SEnvMgr.cpp:978-980`): `_clearfp(); _controlfp(0, 0x300);
    _controlfp(0, 0x30000);` = round to nearest, 64-bit precision, left set. It raises the precision, never
    lowers it.
  * Kernel.dll 0x10021afd / 0x10021b12 / 0x10021ba8: a constructor / destructor pair of statically linked
    library code that saves the word, sets 53-bit (`push 0x30000; push 0x10000`) and restores it in the
    destructor. A save / restore, not a persistent change. Which object it is was not identified.
  * No other image imports a control-word function. Inline `fldcw` sequences were not disassembled one by one
    (the byte-pattern counts in Kernel, SH3Sim, sh3.exe, binkw32 are consistent with float-to-int conversions
    that restore the word; not proven).
* Where the game is **not** at 64-bit: (a) between `CreateDevice` and the first `DoFrame` (engine and game
  start-up: 24-bit); (b) the rest of a frame in which the device was reset, if `Reset` lowers it (not
  measured); (c) other threads (music loader, network), which start at the CRT default of 53-bit. None of the
  collision or weather code runs on another thread.

So K3.md:37 is right, and DLL_OVERVIEW.md:220, P4.md:48/:85, P6.md:161, P7.md:174-183, P8.md:12/:191, K1.md:27-29,
K4.md:39, P11.md:190, EOS1_eosB.md:81/:196 are wrong where they call 24-bit "the game's" precision.

### What the accepted exceptions do at 64-bit (measured)

The packages' own evidence harnesses (unicorn emulation of the original function against ours, callees
stubbed) were re-run by the lead with control word 0x037f, next to 0x007f and 0x027f, on scratch copies of the
`build\eos_final` DLLs (v1.3-level sources). Every difference found at 53-bit is there at 64-bit too, with the
same cases and the same values:

| function | 24-bit | 53-bit | 64-bit | size of a difference |
|---|---|---|---|---|
| `CMoveConstraint::Constrain` 0x100050b0 | 120 / 120 equal | 8 of 120 differ | 8 of 120 differ | 1 float ulp |
| `RestrictMovement::Push` 0x10008c40 | 80 / 80 equal | 0 of 80 differ | 0 of 80 differ | (P6 reports 1 ulp at 53-bit; not reproduced with these 80 cases) |
| `CTerrainCollider::Collide` 0x10014bf0 | 3960 / 3960 equal | 41 of 3960 differ | 41 of 3960 differ | 1 float ulp in the pushed-out position |
| `ImpulseOnSurface` 0x1000b250 | 12 runs pass | 12 runs pass | 12 runs pass | (P7 reports 1 ulp in one run of twelve; not reproduced) |
| `ImpulseBetween` 0x1000b400 | 12 runs pass | 2 runs fail | 2 runs fail | 1 float ulp in the impulse (e.g. 0x4028db09 / 0x4028db08) |
| `CollidePair` 0x1000b630 | 16 runs pass | 3 runs fail | 3 runs fail | 1 float ulp in a stored contact value |
| `SweptSphere` 0x100157b0 | 11 runs pass | 4 runs fail (5 of 300 cases in the generic run) | the same 4 | returned time differs by about 1e-7 relative |
| `SH3ColManager::RayCollide` 0x1000c8b0 | 24 runs pass | 24 runs pass | 24 runs pass | (P7's "1 ulp, not located" not reproduced without `--fpx`) |
| EnvSim `SEnvMgr::RandomWeather` 0x100099e0 | 400 / 400 equal (two seeds) | 35 and 33 of 400 differ | 35 and 33 of 400 differ | 1 float ulp in `m_fSeason` (+0x3d8) and +0x3e4; P4 reports the weather hours can differ by 1 (47 / 48). **Restored 2026-11-29**: the flip of the stored float; 1200 of 1200 equal at 0x037f / 0x027f / 0x007f (../FLOAT_RESTORE.md) |

Limits of this measurement: single functions with generated inputs, callees not executed, the emulator's x87;
the DLLs are the end-of-stage-1 builds, not HEAD (HEAD changed these files only by STAB guards; not re-run).
Scripts and outputs: `C:\Users\imthe\AppData\Local\Temp\claude\audit3_verify\lead\` (`p7run.py`, `p7out.txt`).

### Does it change game state in our build, and how much

* Yes. In our build the collision response (position pushed out of terrain or an object, constraint, impulse,
  swept-sphere hit time) and the southern-hemisphere weather season differ from the original's in the last
  float bit in roughly 1 to 9 % of the calls that reach those paths. Each difference is 1 ulp (relative
  6e-8). Nothing was found where one of these values feeds a threshold in the same function.
* Over time a rigid-body simulation amplifies last-bit differences, so a long collision sequence in ours will
  not be bit-identical to the original's; it is not biased in any direction and nothing a player could tell
  apart. The weather case can move one weather change by an hour in rare cases (P4's observation).
* The same reasoning applies to the SH3Sim precision rows (part 3, A3-SIM "precision-only") and to
  `ParticleGenerator::BeforeRender` (A3-DLL-02, render only).
* **Where precision is not harmless: A3-KES-03.** `SoundSourceCtl::IsEnded` in ours compares a float-rounded
  position with the unrounded length; at 24-bit the two are equal, at 53 / 64-bit they are unequal for every
  sound whose length in seconds is not exactly a float (206 of the 211 stock wavs). That is a behaviour
  difference (playlists do not advance), not a last-bit one. It also gives a cheap empirical check of this
  whole section: in our build, if the harbour seagulls / ship sirens repeat and the gramophone moves on to a
  second track, the game is not at 64-bit there and this section is wrong; if they stall, it is right.
* Recommendation: (1) correct the wording in the documents listed above; (2) fix A3-KES-03; (3) for the eight
  collision functions and RandomWeather either accept them as documented 1-ulp differences "live at the game's
  64-bit precision" (my suggestion: P6 / P7 already tried the obvious spill forms), or reopen them on the
  Precrashfix line with 0x037f as the reference control word; (4) any future "FUNC-EQ" evidence run should
  include 0x037f, and float compares should be checked for "are both operands rounded at the same point".

## 3. The confirmed findings, ranked

Category: **R** = reconstruction error (restore the original, no switch), **A** = fault fix under
`[Stability] Enabled`, **B** = gameplay-visible, own switch (suggested default in brackets), **F** = defect in
our own stage-2 code. "lead" / "sub" = who checked (see the top).

### 3.1 Act on these

| # | id | what | severity | cat | fix | checked |
|---|---|---|---|---|---|---|
| 1 | A3-KES-03 | `SoundSourceCtl::IsEnded`: the original stores both values as floats and compares their bits (0x1000818c-ab); ours compares the rounded position with the unrounded length in st0 (0x10008088-9b). At the game's 64-bit precision playlists never advance (seagulls, sirens, gramophone) | wrong behaviour (audible), if part 2 holds | R | `return *(int *)&pos == *(int *)&size;` at `Sound/SSource.cpp:500`, then check both `fstp dword` are in the object code | lead |
| 2 | A3-COL-02 | `CZonesPropsData` reads `<cargo>ForceMultiplyer`; the original formats the key with the float factor (`"(null)ForceMultiplyer"`) and so always keeps Ammo 2.0 / Fuel 1.0. Stock Zones.cfg has Ammo 4.0, Fuel 0.5 (lines 2698 / 2700), GWX 1.5 / 0.5: with stock data our magazine explosions have twice the force, fuel explosions half (the report said weaker; it had GWX only) | wrong behaviour (damage model) | R, optional B | skip the read (or read the literal `"(null)ForceMultiplyer"` key) at `SH3ZonesProps.cpp:475-476`; honouring the file as a B switch, default 0 (it changes damage, and stock and GWX disagree on the direction) | lead |
| 3 | A3-COL-01 | `SH3CollisionEffects::OnImpact` stores the terrain normal in `h.m_vNormal`; the original stores it in `h.m_vDir` (0x10009f0e-21, h at esp+0x14). `ZoneDamage` reads `m_vDir`: uninitialised stack as the debris impulse, also sent to MP peers | wrong behaviour, non-deterministic, NaN possible | R | `h.m_vDir[i] = hit->m_vNormal[i]` at `SH3CollisionEffects.cpp:325-327` | lead |
| 4 | A3-G2-01 | Shift+Delete on an unfinished ruler / range / angle: `CMapTool::Hide` frees the points, `m_40` (and `m_44`) stay; next frame the range tool reads through NULL, ruler and angle write through freed points | crash / heap corruption | A | `Hide()` overrides that clear `m_40` / `m_44` (or clear them in `HideTools`) | lead |
| 5 | V-01 | at sea when the last flotilla ends: silent `exit(0)` from the 10-second career tick | exit to desktop, patrol lost | A | with fixes on, keep the current flotilla instead of `exit(0)` in `UpdateCareerAfterDays` / `UpdateCareerDate`; the patrol end then closes the career as "war over" | lead (read) |
| 6 | A3-SIM-01 | `CSimSubTorpedoNet::SendNetMessage` converts the tube index to bool (`(bool)(char)p1`); the original stores the byte (0x1002b8a4). MP mirrors act on tube 2 for tubes 3 to 6 | wrong behaviour (MP only) | R | `*(char *)&x->m_b38 = (char)p1;` at `SubTorpedoSys.cpp:1034 / 1039 / 1055` | lead |
| 7 | A3-G2-13 (+V-03) | a save made after a load and before the navigation map was drawn: `DropReached` runs on unattached points, deletes the course in the tool, the file and the live unit; second variant loses the first waypoint on the next load; NULL read when the tool has no points | data loss (course); latent crash | B [1] + A | `CMapWaypoint::Save`: `Attach(*m_40)` first, then `if (m_points) DropReached(...)`; no format change. Not established: that no hidden map draw happens after a load | lead (read) |
| 8 | A3-SIDE-17 | `PageBarracks.cpp:9326-9327`: `else STAB_DO(...) STAB_ORIG(sprintf...)` without braces: with `Enabled=0` the `sprintf` also runs after `SetTitle(k)` | wrong behaviour with Enabled=0 | F | braces around the pair | lead |
| 9 | A3-SIDE-01 | MP-101 fix: the master leaving now ends with reason 666 instead of 5, so the "server closed" box is lost | wrong behaviour (MP) | F | `STAB_DO(m_bConnected = false)` only, drop the -666 parking (`Multiplayer/Client.cpp:799`, `:1407`) | sub; lines seen by lead |
| 10 | A3-FIX-01 | a refused or rolled-back in-mission save still replaces the crew cfg, `.msf`, `.map` and the six message lists (written in place before `StabCommitSaveSet`) | corruption: mixed save set (still better than 1.4b, which lost the old save) | F / A | side-file writers use the temporary name too, or step 1 copies the old side files aside; at least correct the fix's stated guarantee | lead (read) |
| 11 | A3-SIDE-03 | FixReflectionClipRestore keeps the alpha test on reflected objects' materials (1.4b cleared it for good) and does not fix its documented ClipPlane case | wrong behaviour (rendering) | F / B | restore only materials whose stage 2 was set before; default 0 until corrected | sub |
| 12 | A3-G1-03 | "New career" zeroes rank / experience / emblem before the confirmation; "No" keeps the zero and `SaveCareer` writes it into the current record: the experience is lost for good (emblems, medals 4..10 delayed) | wrong behaviour (career data, permanent) | B [1] | resets after the confirmation; `LoadCareer` mode 1 also restores the experience | lead (read) |
| 13 | A3-G1-01 | after one "Save and exit" click the flag `m_1da37c` stays set: a later death does not end the patrol or career; a refused overwrite still quits | wrong behaviour (career data) | B [1] | clear the flag on the other save-page buttons and on load; `SaveCareerGame` returns bool | lead (read) |
| 14 | A3-G2-02 | Page Down on an empty list box: `m_sel = m_top = -1`, the save page then does `strcpy(m_name, GetItem(-1))` | crash plausible (rare) | A | skip the arm when `m_numItems <= 0` | lead (read) |
| 15 | A3-G1-39, -38, -43 | torpedo loadout arranged and paid in port is page state only and is lost on restart / museum / year change (39); purchases before patrol 1 are reset on reload while the renown stays spent, announced by string 1973 (38); `InitRoom` writes the aft tubes over `m_foreResIntern[2..3]` (43) | data loss of a purchase; latent corruption of two career values | 39 / 38: B, save decision needed [0 until decided]; 43: A | 43: `m_aftTubes[aft]` (`PageTorpedo.cpp:573`), first. 39 needs mirroring plus a marker key = save-format question: report, do not apply. 38: run the resets only on the new-career path | 43 lead; 38 / 39 sub, writers grepped by lead |
| 16 | A3-SIDE-06 | FixLateWarQuit: flotilla 7 on 1-7 June 1945 continued in 1.4b; a career saved in port then now gets the 0x79d box forever and is never closed | wrong behaviour in a 7-day window | F / B | close the career in the `PageCampaign.cpp:259` else branch | sub |
| 17 | A3-SIDE-02 | COL-26 bounds are too tight (texcoord index bound 32767 where the Kernel reads `unsigned short`; material 255 is valid) and three `Random32()` draws are skipped on refusal | cosmetic + determinism | F | bounds 65536 / 256; draw before refusing | sub |
| 18 | A3-FIX-02 | the commit pre-check removes a stale `.sh3bak` before all four files have passed; `Load` ignores a failed recovery | data loss, needs two outside failures | F | second loop for `remove(bak)`; `goto fail` when the recovery returns 0 (`StabFile.h:157-164`, `PageModes.cpp:503`) | lead (read) |
| 19 | A3-KES-01 | `CPlaylist::PrepareSound` stores the track index at +0x2b0; the original stores its second argument (0x10001bf7). No difference with stock data; with 2+ gramophone tracks (GWX has 29) tracks 1+ start without the original's lead-in | wrong behaviour, barely audible | R | `PrepareSound(int i, int prefill)`, `s->m_n2B0 = prefill;` (`Sound/Playlist.cpp:54, 80`) and the comments that say the argument is unread | lead (store), sub (effect) |

### 3.2 Game bugs worth a category B switch (user decision)

All confirmed in the v1.3 source (= the original). None is plausibly intended design unless said. [sub] unless
marked.

| id | what | stock-data trigger | suggested default |
|---|---|---|---|
| A3-G1-17 | morale gain per torpedo hit is always 0: the loader reads `TorpedoImpact`, Basic.cfg has `TorpedoHit=0.05` in all nine [CREW_n] sections [lead: 9 / 0 occurrences] | always | 1, but the fix must also sync `m_2624` at mission start and load, or every load gives a morale jump. Players have lived with 0 for 20 years: a real gameplay change |
| A3-G1-21 | damage to the aft torpedo room (category 8) never causes casualties (`cat < 8 \|\| cat == 11`) [lead: line 6619, stock `Comp8=8 SternTorpedo` on VII and IX] | VII, IX | 1 (slightly harder game) |
| A3-G1-27, -28 | wounded badge: the "was wounded" flag is wiped on the second showing of the port barracks; a front-clasp holder can never get it | always | 1 |
| A3-G1-35 | coating price shown is not the price charged (Alberich improved shows 1500, costs 2000; Tarnmatte the reverse) | from January 1944 | 1 |
| A3-G1-36, -37 | base torpedo stock is redrawn every time the tab opens; stock lines share text buffers by two keys (row buys the other type, June to September 1942) | yes | 36: 1 (removes an exploit); 37: A in substance |
| A3-G1-15, -16, -22, -23, -29 | crew: healing man counted lost; "needs rest" never tests low morale for grades 3..8; dive with the first free officer post destroyed; "Hire" tries posts 8, 9, 0 only; double click tests the slot as a category | yes | 1 each |
| A3-G1-02, -05, -08 | load-career list shows a finished war as in progress; patrol report shows the current rank; Escape on the realism page keeps changes | rare / cosmetic | 1 |
| A3-G1-04, -09 | start-year change takes the boat type from the previous year's list; day-31 flotilla transfer without message / wrong flotilla | latent in stock (all lists start with 902; same flotilla a day early); GWX: wrong boat type for 1945, 10th instead of 7th Flotilla | 1 |
| A3-G1-10, -11 | second click of a fast pair is lost; press + release in one frame is lost | always / low fps | 10: on only after trying the barracks and U-boat pages (double click is a designed gesture there); 11: 1 |
| A3-G1-40, -41, -42, -46, -26 | selection frame after a drag; coating row from the emblem index; snorkel picture keys (`%d` never matches `Pos`, `Mat 0`); HUD clock date not shifted; pool name line | cosmetic | 1, except 42 (look at the picture first) and 46 (0 or leave: arguably not a bug) |
| A3-G2-04 | rank follows unspent renown, rank 13 is never given | stock RankLevel 5000 / 15000 / 25000 | user decision; check table readers of `g_PlayerRank` before enabling 13 |
| A3-G2-03 | medals are awarded on the sum of running experience totals | always | 0: GWX's MedalScore values (up to 80000) look tuned to this sum; a fix makes GWX medals unreachable |
| A3-G2-05 | mines are placed half a depth interval too deep (stock fields -30 / -15 land at -37.5..-22.5 m) | always | 0 (known difficulty; changes every minefield) |
| A3-G2-06, -12, -16 | stern aspect 120..300; crew message timeout on HHMM numbers; sonar range noise halved per report | minor | 06, 12: 1; 16: 0 |
| A3-G2-09, -10 | quick-mission generator: shallow-water test on the wrong square; start time shifted by longitude the wrong way | always | 09: 1; 10: fix direction UNSETTLED (drop or negate; one run or a log line at `SEnvMgr.cpp:2296` settles it) |
| A3-G2-14, -15, -21, -22, -23, -25 | target marker arrows, map grid dark lines, dive alarm on an ignored crash dive, tool-tip fade, map key scroll speed, sound variant list | cosmetic | 1, or leave (23: no fix needed) |
| A3-G2-18 | reading the other profiles at start-up leaves the last profile's rank in `g_PlayerRank` for a profile without a finished patrol (medals are not affected; no career data damaged) | cosmetic + start-up cost | 1 |

### 3.3 Category A, small or latent (under Enabled)

A3-G2-11 (re-dated crew report copies an uninitialised date: use the arguments), A3-G1-20 (`BalanceGive`
keeps scanning with `cats[c] == -1`: leave the loop), A3-G1-44 (`ScanEmblems` never calls `_findclose`),
A3-G1-45 (`NbPct` unbounded; stock uses 2 and 3), A3-G1-18 (name pool bound 121; stock has 3 and 5 pairs),
A3-G1-06, -07, -14, -19, -30, -31, -32, A3-G2-17, -19, the two PageTDC / ParseIntList leads, A3-COL-08
(`CZonesCtrl *zones = 0;`), A3-KES-02 (our MSAA code: gate `MS_PRESENT` on `MsRequest | MsActive`; latent, the
only caller never passes 0), A3-SIDE-13, -14, A3-FIX-04 (stage-3 compile item; the VS2022 diagnosis itself is
unsettled). All [sub].

### 3.4 Confirmed, no action suggested

* Last-bit / NaN-only reconstruction differences: A3-COL-03 (log text), -04, -05 (association only; the
  "low not rounded" half is not a difference), -06, -07, -09; A3-KES-04, -05, -06, -07; A3-DLL-01, -02, -03;
  the seven SH3Sim precision rows (`unit_Airplane::vf35` can in theory take another branch at an exact float
  tie). They are live at 64-bit (part 2) and each is 1 ulp or NaN-only. Only the documents' wording needs
  correcting.
* Not reachable or deliberately left: A3-FIX-03, A3-FIX-05, A3-G1-12, A3-G1-24 and -33 (dead code that looks
  switched off on purpose), A3-G1-25, A3-G2-07 and -08 (nothing posts these commands; VoiceCommand.dll is in
  no install), A3-G2-20, A3-SIDE-04, -05 (doc corrections: "display only" in MIS-72 is wrong), -07, -08, -09
  (no stock or GWX trigger), -10, -11, -12, -15, -16, A3-COL-10 (fixed at HEAD).

### 3.5 Not a bug / unsettled

* A3-G1-13: the duplicated `VK_CONTROL` test is redundant, nothing follows from it.
* A3-G2-24: `m_tubeState[tube]` really is NULL when the menu item is missing and is dereferenced just below;
  the proposed `!*state` would stop the button from ever starting to follow.
* A3-G1-34 (UNSETTLED): `maxZ` is reset only inside `if (m_nChildren)`; which stock zones have no children was
  not checked (the `.zon` files were not parsed). Parsing them settles it.
* Open sub-questions inside confirmed findings: A3-G2-10's fix direction; A3-G2-13's "is the map drawn once
  after a load"; A3-FIX-04's VS2022 diagnosis; V-05; the D3D9 per-call behaviour in part 2.

## 4. Per-finding sections

The sections below are the sub-readers' results as written (verdict, evidence, corrected severity, category,
intended-design judgement, proposed fix and default, confidence, what was not checked). Where the lead's
re-check added or changed something it is said in part 3; in a conflict part 3 holds. Lead notes on top of
them:

* A3-COL-02: the lead read the format string (0x1001b514 `%sForceMultiplyer`), the pushed double
  (0x10011ca9-b0), the cargo table (0x10020150: None 0.0, Ammo 2.0, Fuel 1.0, Custom 1.0) and both Zones.cfg
  files. The sub-reader's "radius scales with factor^1.5" was not re-derived.
* A3-KES-03: the lead disassembled both `IsEnded` functions and the original `GetPlayPos` tail (it returns
  `GetPlaySize()`'s st0 when the sound has stopped). The 206-of-211 count is the sub-reader's.
* A3-KES-01: the lead confirmed the store from `[esp+0x18]` with four pushes on entry; the callers' values and
  the audible effect are the sub-reader's.
* A3-SIM-01, A3-COL-01: stores confirmed by the lead in the original; "ours" taken from the source line.
* The known-differences section of the collisions report: its "UNSETTLED at 64-bit" is settled by part 2.


---

## 4.1 Verification: audit3 fix_round.md (A3-FIX-01..05) and default_side_effects.md (A3-SIDE-01..17)

Read-only; nothing built or run. Paths relative to `src/silenthunter_root/silenthunter3/src/`. "v1.3" = `git show v1.3:<path>`.

## fix_round.md

### A3-FIX-01: a refused / rolled-back save still replaces the save's side files
- Verdict: CONFIRMED
- Evidence (HEAD): `Stability/StabFile.h:107` the set is `{ "rsf", "psc", "isf", "sav" }` only.
  `SH3/Pages/PageSaveInGame.cpp:354` `... CareerK()->SaveCrewFile(0, crew);` runs before `st->Command(0x12f, &args)` (`:366`);
  `:447` the same for the non-career path; `:320-321` `<name>.msf` written in place before `Command(0x12f)`.
  `Multiplayer/PageModes.cpp:540` `sl->InstantSave(msg, p->m_pPath, p->m_pFile)` runs before `StabCommitSaveSet` (`:563`);
  `game/gameinfo.cpp:183-186` writes `<name>.hlm/.nav/.wea/.rad/.son/.wat` in place, `Menu/MapTools.cpp:949` `<name>.map`.
  Loader reads the crew file of the save: `SH3/Pages/PageLoadCareer.cpp:659`, `PageLoadInMission.cpp:208`.
  Also (not in the report, original behaviour): `PageSaveInGame.cpp:355-359` adds a new name to the list and to
  `m_patrols[..].m_saves[]` before the save command, so a failed save of a new name stays listed.
- Corrected severity: corruption (mixed save set) only after a failed save over an existing name; v1.3 destroyed the old
  save entirely in the same case, so this is a gap against the fix's stated guarantee, not a regression.
- Category: A (completing A2-MP-01)
- Proposed fix: minimal = correct the statement in `fixes_saves_mp.md` (guarantee covers 4 files). Real fix: in
  `CPageModeC::Load`, when `tmpSet`, copy the existing side files (`crew_config_<name>.cfg`, `.msf`, `.map`, 6 message
  lists) aside as `.sh3bak` before `SaveAs`, restore them on `fail` / failed commit, delete them on success (all under
  `StabOn()`; the suffix is already known to `StabCleanSaveLeftovers`, whose generic `.sh3bak` rule "put back when the
  final is missing, else delete" would however delete them after a crash: needs the set-aware rule). Default: on (cat. A).
- Confidence: high for the paths. Not checked: whether a crew file written mid-patrol differs in a way that visibly
  breaks an older `.sav` when loaded (plausible: fatigue, casualties, positions).

### A3-FIX-02: the commit's pre-check deletes a stale `.sh3bak` before all checks have passed
- Verdict: CONFIRMED (code path); trigger needs an earlier crashed commit plus an outside file lock plus a second failure
- Evidence (HEAD): `StabFile.h:157-164`
  `remove(bak); if (StabFileExists(bak) || !StabFileExists(tmp) || !StabCanReplace(fin)) return 0;` inside the per-file
  loop, so file 0's `.sh3bak` is gone before file 1..3 are checked. `PageModes.cpp:503` `StabDiscardSaveSet(...)` is
  `void`; a recovery that returned 0 is not seen and `SaveAs` (`:507`) overwrites the temporaries.
  Second half also real: `StabRecoverSaveSet:134-135` `else if (!StabFileExists(tmp)) rename(fin, tmp);` with a stale
  `.sh3bak` of one file and a new save that failed after writing only some temporaries (order sav, rsf, psc, isf) moves
  the good old finals of the not-yet-written ones to `.sh3tmp`; if the stale `.sh3bak` can now be renamed, the function
  returns 1 and `StabDiscardSaveSet:208` deletes them. (The report cites `:138`; the rename is `:135`.)
- Corrected severity: latent data loss (not reachable by a user action alone)
- Category: A
- Proposed fix: as the report: `StabDiscardSaveSet` returns the recovery result, `Load` does `goto fail` when it is 0
  (before `SaveAs`); the pre-check's `remove(bak)` moves into a second loop after all four files passed. Default on.
- Confidence: high for the code; the stale-`.sh3bak` precondition (rename back fails) was only reasoned (outside lock).

### A3-FIX-03: `~SdMusic` waits without a cut-off; the thread-ended exit covers one music object
- Verdict: CONFIRMED-DIFFERENT: the code limitation is real, but neither trigger is reachable in the game as read
- Evidence (HEAD): `SH3Sound/SdMusic.cpp:277-278` one static handle/owner; `:288-294` endless loop with the fixes on,
  early exit only for `s_stabLoadOwner == this`; `:518-522` a second object's StartLoad takes the slot.
  Instances: the only creator is `SH3Sound/SHSound.cpp:259-261`
  `sController *m = (sController *)sRuntimeClass::Create("Music", 0, ...); ... m_pMusic = m;` (in `Action` when `dt == 0.0f`),
  deleted at `:165-166` (`~SHSound`) and `:329-330` (Message 1). If that block ran twice the older object is overwritten
  without delete (leaked, original behaviour) and is never updated or destroyed, so its destructor cannot hit case 1.
  SHSound is deleted from `SH3/Game.cpp:340-341` (game code, not a DLL detach), so case 2 (destructor under the loader
  lock) has no caller. No data file names the class (grep of the stock data for "SdMusic": none; the class name is "Music",
  created by code).
- Corrected severity: latent (hang only if a loader thread blocks forever in its file read, where v1.3 went on after
  3 s into a use-after-free)
- Category: A
- Proposed fix: optional hardening only: keep the handle in the object (a member; class is private to SH3Sound.act) so
  the owner test disappears. I would not add a cut-off: leaving the wait with a live loader is the original's
  use-after-free (KRN-44).
- Confidence: medium-high. Not checked: whether `SHSound::Action` can see `dt == 0` twice (it would only leak).

### A3-FIX-04: `StabFileExists` declared `extern "C"` then defined `static`
- Verdict: CONFIRMED (linkage conflict in the source); the VS2022 diagnostic itself UNSETTLED (not compiled)
- Evidence (HEAD): `Stability/Stability.h:22` `extern "C" int __cdecl StabFileExists(const char *name);` (STAB_EXE);
  `Stability/StabFile.h:19` `static int StabFileExists(const char *name)`; included together by `game/gameinfo.cpp:27`,
  `SH3/Main.cpp:30`, `SH3/Pages/PageLoadInMission.cpp:15`. `build/b_full/tus_cp/.../game/gameinfo.obj` is newer than
  both sources, so VC7.1 accepts it. `Stability.cpp:67` has the external definition with the same body.
- Corrected severity: none today / stage-3 compile item
- Category: A housekeeping (no behaviour)
- Proposed fix: in StabFile.h wrap the definition in `#if !(defined(STAB_ENABLED) && defined(STAB_EXE))` (the exe TUs
  then call Stability.cpp's), or rename the header helper. No switch.
- Confidence: high for the conflict. What would settle the rest: compiling one of the three TUs with VS2022 `/permissive-`.

### A3-FIX-05: a left worker's handle and the mutex are not released when the master is deleted
- Verdict: CONFIRMED as described, but NOT worth a fix (keeping the mutex is the safer behaviour)
- Evidence (HEAD): `Multiplayer/Master.cpp:544` `if (m_hThread) {` (nothing otherwise); `:548-554` a timed-out stop moves
  the handle to `m_hStabOld` and keeps `m_hMutex`; `:807-809` `~Master` only calls `StopThread()`.
- Corrected severity: none (two handles until process end). Closing the mutex in `~Master` while a left worker may
  still be inside `Action` would hand that worker a closed handle; the leak is preferable.
- Category: A (nit)
- Proposed fix: none; at most `CloseHandle(m_hStabOld)` in `~Master` (thread handle only, never the mutex).
- Confidence: high.

## default_side_effects.md

### A3-SIDE-01: the master leaving ends with reason 666 instead of 5
- Verdict: CONFIRMED (chain traced further than the report: reason -> page error -> box)
- Evidence: v1.3 `Multiplayer/Client.cpp` Action: `m_pClient->Process(); if (!m_bConnected) { if (m_nReason == 666) m_nReason = 5; Disconnect(); return 0; }`.
  The callback runs inside that `Process()` (`GameService/Source/GameClient.cpp:1290-1293 Process -> Poll_ReadTCPMessages
  -> :1232 ProcessMessage -> :1098 OnPlayerLeft -> :404 m_pCallback->OnPlayerLeft`), and v1.3's `Disconnect()` leaves
  `m_nReason` alone and sets `m_bConnected = false`, so the same Action call set 5.
  HEAD `Client.cpp:799` `STAB_DO(m_bConnected = false; if (m_nReason == 666) m_nReason = -666)` and `:1407`
  `STAB_DO(if (m_nReason == -666) { m_nReason = 666; Disconnect(); return 0; })`: reason stays 666.
  `GetDisconnectReason` (`:743-746`) returns 666 as is, else `reason | 0x80000000`. `Multiplayer/PageNetSession.cpp:652-653`
  (`PollHosting`) `cn->GetDisconnectReason(&code, 0); SetB(code);` then `OnMessage(0, 0)`; `Leave` does not reset B;
  `GetError` is that B (`Pages.h:438/473`, `NetSettings.h:180`); `SH3/Pages/PageNetSession.cpp:645-648`
  `if (err != 0x29a && !g_pExitPrompt_r3->m_running) ShowOK(title, GetNetErrorText(err))`; `NetSettings.cpp:185`
  `case 5: id = 0xc0d`. So 1.4b shows the 0xc0d box, HEAD shows none. The plain TCP-close path (`OnDisconnect`, `:833`)
  still gives 5 in both.
- Corrected severity: wrong behaviour (visible, multiplayer): a missing error box; no fault
- Category: A fix error (the fix must keep the non-faulting end state)
- Proposed fix: `Client.cpp:799` -> `STAB_DO(m_bConnected = false)` and drop the `-666` STAB_DO at `:1407`; the original
  lines after it then set 5 and disconnect once Process has returned. No switch.
- Confidence: high by reading. Not checked: the string 0xc0d's text in the stock menu.txt; that the server really sends
  PlayerLeft(master) before closing (taken from STABILITY_FIXES MP-101).

### A3-SIDE-02: COL-26 refuses decals the original accepted and skips three random draws
- Verdict: CONFIRMED (bound and draw position); reach low, and smaller than the report's scenario suggests
- Evidence (HEAD): `EnvSim/VisualDamage.cpp:186`
  `STAB_DO(if ((dst->vertices && dst->numMaterials >= 255) || dst->numVertices + nVerts + src->numTexCoords > 32767) { ...; return false; })`;
  the indices are stored through `(short (*)[3])` (`VisualDamage.h:82-83`, `.cpp:404-406`) but read as
  `unsigned short` (`Kernel/OTLENG_dx.CPP:29` `GEO_TCINDEX ... unsigned short *`, used `:1606, :2654`;
  `KernelImpl_Load.h:67`), so 32768..65535 are valid. `faceFlags` is a plain byte material index
  (`OTLENG_dx.CPP:1529` `g->materials[g->faceFlags[i]]`), so 255 is valid too. The three `Random32()` are at `:360-362`,
  after the early return; the earlier original returns (`:123-132`) are unchanged.
  Correction to the scenario: every accepted hit adds one material (`:189-190`), so the material bound stops decals at
  255 hits anyway; the 32767 bound comes first only when a ship collects more than about (32767 - T) / 254 decal
  vertices per hit. The original at hit 257+ did not fault here (`memset(flags + f0, mat, nf)` wraps the byte: the
  decal takes an older material's alpha), so COL-26 as a whole trades "wrong alpha" for "no decal", and from then on
  every hit on that ship consumes 3 fewer numbers of the Kernel's shared generator than 1.4b.
- Corrected severity: cosmetic (missing hit marks on one long-lived ship) + determinism against 1.4b / against a peer
  with Enabled=0 (peers with the same settings stay equal)
- Category: A fix error (minor)
- Proposed fix: bound `> 65536` instead of `> 32767`, `numMaterials >= 256` instead of `>= 255`, and in the refusal
  branch call `Random32()` three times before returning (keeps the stream). No switch.
- Confidence: high for the code. Not checked: texcoord counts of stock hull meshes, the per-hit vertex count, whether
  the draw list or another Kernel path has its own 16-bit limit for the decal object.

### A3-SIDE-03: FixReflectionClipRestore changes the alpha test of reflected objects, not the ClipPlane case
- Verdict: CONFIRMED (both halves)
- Evidence (HEAD): `Kernel/OTLENG_dx.CPP:1039-1041` `if (m->_unk_0xa7 != bAlphaTest) { ...SetRenderState(D3DRS_ALPHATESTENABLE, bAlphaTest); }`;
  set from material flag bit 6 (`Kernel/Object.cpp:903`) and for unit skins whose texture has flag 0x40
  (`game/scene.cpp:219-220`). Original AfterRender (`SH3Controllers/WaterReflection.cpp:100-103`) writes
  `_unk_0xa7 = 0; textures[2] = 0` for every material after each clipped reflection pass. Fix: BeforeRender `:200-203`
  saves `{textures[2], _unk_0xa7}` when `textures[2] != m_pTexture`; AfterRender `:94-97` restores them, so a material
  authored with alpha test keeps it (1.4b: lost after the first clipped reflection pass).
  Documented case: `ClipPlane.cpp:26` and `WaterReflection.cpp:66` both call `Tex.AddTexture("ClipPlane", ...)`;
  `Kernel/TEXMGR_dx.CPP:459-464, 482` `GetTexture(name)` returns the existing texture of that name, so an object with both
  controllers has `textures[2] == m_pTexture` from ClipPlane::Action on: nothing is saved (`m_pSaved` entries stay
  0 / false) and AfterRender writes 0 / false exactly as the original. The clipping is still lost.
- Corrected severity: wrong behaviour (visible, rendering) of unknown size; the fix does not do what its entry says
- Category: B (default-on switch); as shipped it is a B change with a wrong description
- Proposed fix: make the fix do the documented thing and nothing else: in BeforeRender record per material whether
  stage 2 was non-null (including "== m_pTexture" on the first pass before this controller ever wrote it); in
  AfterRender restore `{tex, a7}` only for those, and write 0 / false for the others as the original. Until then the
  honest default is 0. Suggested default after the correction: 1.
- Confidence: high by reading. Not checked: which stock materials carry flag bit 6 / texture flag 0x40 on objects with
  a WaterReflection (i.e. how visible the alpha-test difference is), and whether any stock object has both controllers.

### A3-SIDE-04: FixTdcEmptyTubeSpeed changes torpedo launch words
- Verdict: CONFIRMED (data flow); what the two words do inside the launched torpedo is only partly traced
- Evidence (HEAD): `Mission/MisTDC.cpp:549-550`
  `m_fTorpSpeed = torp ? torp->m_fSpeed : STAB_FIX_SEL(FixTdcEmptyTubeSpeed, 3.0f, 0.0f);` (and 30.0f / 0.0f), taken
  from the FIRST selected tube (`t = GetNextTube(-1)`, `:544`). Salvo loop `sh3commands/InOutCmd/SubCmd.cpp:695-720`:
  every selected READY tube `i` fires with
  `AimGun(m_sub, i, *(int *)&tdc->m_fTorpRunSpeed, *(int *)&tdc->m_fTorpSpeed, ...)`; `AimGun` `:158-159`
  `entry->object->SetFlags(target); entry->object->m_type = mode;`. The single-shot branch (`:631-655`) fires only the
  first selected tube, which must be ready, so there the words always come from a real torpedo. The difference exists
  only in salvo mode (`m_bManualSpeed`) with the first selected tube empty / reloading, a later selected tube ready,
  and a SelectTube call made in that state. `SetTorpSpeed` `:220` `if (m_fTorpSpeed == v) return false;`.
  GAMEPLAY_FIXES.md MIS-72 says "Display only" and "Firing is not affected (an empty tube cannot fire)": wrong for
  that case.
  Effect in the torpedo (SH3Sim, as far as read): `m_type` is +0xFC = `amun_Torpedo::m_vFC[0]`, which `Init`
  (`SH3Sim/Torpedo.cpp:405`) overwrites from the torpedo's own speed table; the `SetFlags` word (default 3.0;
  `CTDC::Observe` `:688` sets the field to `fabs(pos.m_fY)`, so it is a depth-like value despite its name) presumably
  becomes the running depth (`SetBC`, clamped 1..25 m): 1.4b would launch such a salvo at 0 -> 1 m, this build at 3 m.
- Corrected severity: wrong behaviour (visible only in a rare salvo sequence) plus a documentation error
- Category: B (stays B)
- Proposed fix: none needed in code if the user accepts "an empty first tube gives the defaults 3 / 30 also to a
  salvo" (saner than 0 / 0); correct the MIS-72 text. Default stays 1. If the launch must stay exactly 1.4b: keep
  0 / 0 in the fields and substitute 3 / 30 only in `CTDC::Solve`'s call (`MisTDC.cpp:411-412`).
- Confidence: medium-high. Not checked: which function virtual slot 28 (`SetFlags`) is on the torpedo object (the
  1 m vs 3 m statement is an inference); whether another call refreshes the fields between SelectTube and the shot
  (`UpdateTorpedoSpeed` `:297` is called from `:762` only).

### A3-SIDE-05: FixGridSquareNumbers also feeds the patrol objective
- Verdict: CONFIRMED
- Evidence (HEAD): `Menu/MapGrid.cpp:347-352` `GridSubPick` clamps the table index; `Mission/UnitUtils.cpp:132-138`
  `GetGridName` -> `g_pMapGrid->GetName`; `Mission/MisEvTrigObj.cpp:328-333`
  `if (!m_bReached && strcmp(m_pszGrid, GetGridName(m_pPos, false)) == 0) m_bReached = true;` ...
  `m_fTimeInGrid += 91.0f; if (m_fTimeInGrid >= 86400.0f) m_bDone = true;`.
- Corrected severity: minor wrong behaviour / cosmetic, only inside the edge strips where the original read past a
  table. There 1.4b compared the order with a neighbour's number or garbage, and with Enabled=0 that out-of-bounds read
  sees this build's layout, so "as 1.4b" is not reproducible in either setting.
- Category: B (stays); documentation gap
- Proposed fix: none in code. Add the patrol objective to GD-20's side effects (its "No save impact" is not exact: the
  objective state saved with the patrol can differ in those strips) and to the list of default-on switches that act
  in the logic step. Default stays 1.
- Confidence: high. Not checked: whether any campaign patrol grid lies in such a strip.

### A3-SIDE-06: FixLateWarQuit also ends careers the original let continue
- Verdict: CONFIRMED (the stock data confirms the flotilla date)
- Evidence: HEAD `SH3/Pages/PageFinal.cpp:95-97` `g_startYear * 10000 + g_startMonth * 100 + g_startDay >= 19450508`
  against the original `g_startYear == 1945 && g_startMonth >= 5 && g_startDay >= 8`; `PageCampaign.cpp:246-247`
  likewise; `:259-260` the else branch only shows `ShowOK(NULL, g_MenuStrings.GetString(0x79d))`; the Finished /
  WarOver flags are set only at `PageFinal.cpp:311-313`. Stock `data/Cfg/Flotilla.cfg:8221-8222`
  `Date7_0_1=1945` / `Month7_0_1=6` (flotilla 7 runs to June 1945; every other period ends 1945/05 or earlier). So in
  1.4b a flotilla-7 boat that docked on 1-7 June 1945 kept its career and could start one more patrol; here that dock
  ends the career (the intended meaning of "war over"), and a 1.4b career already saved in port on such a date gets
  the 0x79d box on every Start patrol without ever being closed. GAMEPLAY_FIXES.md:164 has "a career already past the
  war's end gets the box" but not that this covers a vanilla date the original allowed, nor that the career stays open.
- Corrected severity: wrong behaviour (visible); one flotilla, a 7-day window
- Category: B (stays)
- Intended-design note: the original per-field test is plainly a bug (8 May is meant); ending on 3 June is the intent.
- Proposed fix: default stays 1. In `PageCampaign.cpp:259-260`, with the fix on, close the career as PageFinal does
  (set `m_5c8` / `m_5c9` of the last record, SaveCareer, open the career summary) instead of only the box, so such a
  save is not stuck; document the flotilla-7 window. These are the existing cfg keys "Finished" / "WarOver"
  (`game/gameinfo.cpp:2874-2875`): no format change.
- Confidence: high. Not checked: `AdvanceCareerDays` (the doc says it refuses dates after 19450509), i.e. how a career
  gets an in-port date of 1-7 June other than by a patrol end.

### A3-SIDE-07: SaveFileAs as temp + replace differs in non-faulting cases
- Verdict: CONFIRMED (a and b); low weight
- Evidence (HEAD): `FileManager/IniFile.cpp:98-100` writes `<file>.sh3tmp`; `:167` `StabCloseAndReplace` =
  `MoveFileExA(tmp, final, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`, else `DeleteFileA(tmp)`
  (`Stability/StabFile.h:73-76`); v1.3: `fopen(path, m_bCrypted ? "wb" : "wt")` on the final name. `:180`
  `m_bModified = STAB_SEL(m_bModified && !ok, false);`.
  (a) a replace needs delete access to the target: a handle opened without FILE_SHARE_DELETE (any CRT `fopen` in
  another process, or in the game itself) blocks it, while the original's truncating open needed only
  FILE_SHARE_WRITE. Inherent in a replace and not in the report: the result is a new file (creation time, alternate
  streams, a hard link to the old file no longer follows). (b) as described.
- Corrected severity: latent (a cfg is not saved while a tool holds it open) / none
- Category: A
- Proposed fix: optional: when MoveFileExA fails and `StabCanReplace(final)` holds, write once more in place (the
  original path), so the only lost case is one the original also lost. Not required; no default change.
- Confidence: medium (Win32 sharing semantics from knowledge, not run). Not checked: UAC virtualisation; how often
  `SaveFile(false)` is called on a file whose save keeps failing.

### A3-SIDE-08: an overlong ini line no longer ends the read
- Verdict: CONFIRMED in code; NOT triggered by stock or GWX data
- Evidence (HEAD): `FileManager/IniFile.cpp:748` `while (STAB_SEL(1, i < INI_LINE_SIZE - 2))` and `:774`
  `STAB_DO(if (i >= INI_LINE_SIZE - 2) goto next)` (INI_LINE_SIZE 0x2b0c, i.e. 11018 characters). Original: the loop
  ends, `fclose`, the line and the rest of the file are not read (no fault). Data: a scan of every
  .cfg / .ini / .mis / .txt / .tsr / .upc ... file that is not 0xAE-scrambled for a line of >= 11018 bytes: stock data
  925 files, 0 hits; GWX 3580 files, 0 hits (`audit3_verify/vfs/longline.py`).
- Corrected severity: none for stock / GWX; latent for other mod data
- Category: A (the original case is a silent cut of the file, not a fault; the fix is still the better reading)
- Proposed fix: none; one sentence under the entry in STABILITY_FIXES.md.
- Confidence: high. Not checked: the decoded line lengths of scrambled (0xAE) files.

### A3-SIDE-09: threaded playlist preload runs on the game thread
- Verdict: CONFIRMED in code; NOT triggered by stock or GWX data
- Evidence (HEAD): `Sound/Playlist.cpp:532`
  `if (STAB_SEL(m_nPreloadMode == 0 || m_nPreloadMode == 1, m_nPreloadMode == 0)) { PrepareSound(i, 1); return; }`, so
  the worker branch `:536-560` (and its `m_nStatus |= 0x80` wait state) is dead with the fixes on. Data: the property
  record `PreloadMode` (4-byte value after the name) occurs 19 times in the stock data (the `Terrain/Locations/*.dsd`
  playlists) and 21 times in GWX: every value is 0 (`audit3_verify/vfs/preload.py`). The only playlist made by code is
  the gramophone, `SH3Sound/SdMusic.cpp:145` `FLD(int, m_pGramophone, 0x348) = 2` (CPL_UPDATE).
- Corrected severity: none for stock / GWX; latent (a frame hitch) for a mod that sets CPL_THREAD
- Category: A
- Proposed fix: none.
- Confidence: high for stock / GWX. Not checked: other mods.

## Nits of default_side_effects.md (numbered as the report numbers them)

### A3-SIDE-10: SIM-108, a save no longer decrements a plane's bomb counter
- Verdict: CONFIRMED (the difference is the fix's purpose; the original effect is a bug)
- Evidence (HEAD): `SH3Sim/SimNetEx.cpp:106-109`
  `STAB_DO(if (!s->writing) b->Release(b->m_fDelay)) STAB_ORIG(b->Release(b->m_fDelay))`; `SH3Sim/Bomb.cpp:76-81`
  `Release` does `m_List.Remove(); ...->m_nBombs--`; `SH3Sim/AIAirplane.cpp:211-212`
  `if (AP(u)->m_nBombs > 1) tol = (AP(u)->m_nBombs - 1) * 40.0f + tol;`.
- Corrected severity: none (a write of a state must not change it; 1.4b's extra decrement per save is the defect)
- Category: A. Proposed fix: none. Confidence: high.

### A3-SIDE-11: SIM-221 `FixLongOneLineText`, text in a box narrower than its first glyph
- Verdict: CONFIRMED by reading; no layout checked
- Evidence (HEAD): `game/font.cpp:244-252`: original branch `m_lineEnds[m_lineCount] = c.m_count - 1; m_lineCount++; cx = x; c.Prev();`
  repeats on the same glyph until the line limit (`:238`); with the fix `(fixLines && cx == x)` takes the glyph
  (`cx += m_spacing + gw`).
- Corrected severity: cosmetic, only for a layout with a text box narrower than one glyph
- Category: B (default-on switch, documented). Proposed fix: none. Confidence: high for the code. Not checked: whether a
  stock / GWX menu ini has such a box with text.

### A3-SIDE-12: COL-62 WrapAngle gives 0 instead of 360 for exact multiples of 360 above 720
- Verdict: CONFIRMED (positive side only: 1080 -> 0 here, 360 in 1.4b; negative multiples give 0 in both)
- Evidence (HEAD): `SH3Controllers/SensorData.cpp:24`
  `else if (r > 720.0f || r < -720.0f) r -= 360.0f * (float)(int)(r / 360.0f)` before the original loops
  `while (r > 360.0f) r -= 360.0f;`. For other values the two give the same float (each subtraction of 360 from a
  larger value is exact).
- Corrected severity: none in practice (needs angle + step above 720 and an exact multiple)
- Category: A. Proposed fix: optional, apply the fast path only for |r| > 1.0e6f (or subtract one turn less), so
  ordinary inputs go through the original loops. Confidence: high.

### A3-SIDE-13: KRN-05 short vertex-colour list leaves the rest uninitialised
- Verdict: CONFIRMED by reading
- Evidence (HEAD): `Kernel/Load.cpp:646-653` `n = n < geometry->numVertices ? n : geometry->numVertices;` ...
  `GEO_COLORS(geometry) = new(__FILE__, __LINE__) unsigned int[geometry->numVertices];`
  `for (i = 0; i < STAB_SEL(n, geometry->numVertices); i++, c++)`: with 0 < n < numVertices the entries n.. keep the
  allocator's content (the original read on past the chunk's colours).
- Corrected severity: cosmetic and data-dependent (per-run colours on such a mesh); latent
- Category: A. Proposed fix: after the loop, with the fixes on, fill `i = n .. numVertices-1` with `0xffffffff`.
  Confidence: high for the code. Not checked: whether any stock / GWX .dat has such a chunk.

### A3-SIDE-14: SH3B-41 a nested message box re-opens an outer box that was told to close
- Verdict: CONFIRMED by reading (failure path only)
- Evidence (HEAD): `SH3/Pages/PageNetSession.cpp:856-858`
  `if (g_pExitPrompt_r3 && g_pExitPrompt_r3->m_running) g_pExitPrompt_r3->m_done = true; StartGame();`;
  `SH3/Pages/PageMessage.cpp:51-67` the nested path ends with `Layout(oNum, ...); m_result = oResult; ResetAlpha();`
  (comment there: "shown, m_done false"), so the outer box's `m_done` set just before is lost when StartGame's own
  ShowOK ran nested.
- Corrected severity: cosmetic (an already-answered box must be closed once more), multiplayer start failure only
- Category: A. Proposed fix: in the nested path `bool oDone = m_done;` before the inner `Run`, and `if (oDone) m_done = true;`
  after `ResetAlpha()`. Confidence: medium-high (ResetAlpha's body not opened; relied on the comment).

### A3-SIDE-15: SH3B-42 / MP-106 PeekMessage in the barrier wait
- Verdict: CONFIRMED (Win32 semantics, not run): `PeekMessage`, also with PM_NOREMOVE, delivers pending sent messages
- Evidence (HEAD): `SH3/Pages/PageGame.cpp:572-575` `STAB_DO(MSG m; PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE))`; comment
  `:570-571` "nothing is taken or dispatched".
- Corrected severity: none (comment inaccuracy); window-procedure code for sent messages can run inside the wait
- Category: A. Proposed fix: correct the comment. Confidence: medium (which handlers can run was not traced).

### A3-SIDE-16: MP-205 the LAN list's copy lacks m_bTimed / m_nLeft
- Verdict: CONFIRMED by reading; no reader of the list copy found
- Evidence (HEAD): `Multiplayer/GameService/Source/GameLobbyLan.cpp:200-201` Add before NotifyNew with the fixes on;
  `GSLobby.cpp:88-89` NotifyNew sets `s->m_bTimed = s->m_nEnd != 0; s->m_nLeft = s->m_nEnd - GSTime();`;
  `GSSession.cpp:44-45` Copy copies both. The only other uses are NotifyUpdate (`GSLobby.cpp:106-108`, recomputes) and
  the remote lobby's reset.
- Corrected severity: none. Category: A. Proposed fix: optional, set the two fields before `list->Add`. Confidence: high.

### A3-SIDE-17: UI-12 `else STAB_DO(..) STAB_ORIG(..)` in PageBarracks.cpp (Enabled=0)
- Verdict: CONFIRMED
- Evidence (HEAD): `SH3/Pages/PageBarracks.cpp:9324-9327`
  `if (m_38[k] == 0.0f && n == m_32d8[k][15]) SetTitle(k); else STAB_DO(StabFmtCut(m_2850, ...)) STAB_ORIG(sprintf(m_2850, GetMenuString(k + 0xf5)))`;
  `Stability/Stability.h:74-75` `#define STAB_DO(stmt) if (StabOn()) { stmt; }` / `#define STAB_ORIG(stmt) if (!StabOn()) { stmt; }`:
  the STAB_ORIG `if` is a separate statement after the if / else, so with Enabled=0 the sprintf also runs after
  `SetTitle(k)`. Enabled=1 is right.
  Own scan of all sources (`audit3_verify/vfs/dangling.py`: a STAB statement macro directly under an unbraced
  if / else / for / while, or two of them after a control keyword): this is the only wrong site; the
  `for (...) STAB_ORIG(...)` sites of CareerUtils.cpp:1409-1426 and PageCampaign.cpp:90-111 are single statements and
  right; gameinfo.cpp:1616-1618 is braced.
- Corrected severity: wrong behaviour (visible) with Enabled=0 only
- Category: reconstruction of the gating (Enabled=0 must be the original). Proposed fix: braces:
  `else { STAB_DO(...) STAB_ORIG(...) }`. Confidence: high. Not checked: what SetTitle writes (i.e. how visible).

## "CommunityPatches at the shipped values" (skim)

Re-checked with scripts (`audit3_verify/vfs/sw.py` and grep):
- 149 option rows in `CommunityPatches/CommunityPatches.cpp` (146 at v1.3); the three new ones are exactly
  `[Stiebler] FixFoggyStormsMonthWrap`, `FixFoggyStormsRainTime`, `FixSpeechVoicePrefix`; code defaults 1 / 0 / 1 equal
  `dist/communitypatches.ini`; all three are in `docs/community-patches/communitypatches.ini.md` (:293-295). Correct.
- `dist/communitypatches.ini` sections: General 4 + HSie 71 + Stiebler 43 + Tycho 26 + GWX 5 = 149. Correct.
- STAB_SWITCH: 100 distinct switch names in the sources, every one with the same default in every file that
  declares it and equal to the ini; the ini's [Stability] section has 101 keys = these 100 + `Enabled`. So the
  section's "101 `STAB_SWITCH` defaults" is off by one in wording (101 keys, 100 switches); nothing else wrong.
- Not re-checked: the statements on CP_SHARED uses after the GwxCompat removal, the bounded `*Of` variants, KRN-60's
  IsMissionUnit and CPEnvSim's mid-month results.

## Summary

| Id | Verdict | Severity | Category |
|---|---|---|---|
| A3-FIX-01 | CONFIRMED | corruption (mixed save after a failed save; better than v1.3) | A |
| A3-FIX-02 | CONFIRMED (path) | latent data loss | A |
| A3-FIX-03 | CONFIRMED-DIFFERENT | latent (no reachable trigger: one SdMusic, deleted by game code) | A |
| A3-FIX-04 | CONFIRMED (VS2022 diagnostic unsettled) | none / stage 3 | A |
| A3-FIX-05 | CONFIRMED, no fix wanted | none | A |
| A3-SIDE-01 | CONFIRMED | wrong behaviour (missing "server closed" box) | A fix error |
| A3-SIDE-02 | CONFIRMED | cosmetic + determinism | A fix error |
| A3-SIDE-03 | CONFIRMED | wrong behaviour (rendering); documented case not fixed | B |
| A3-SIDE-04 | CONFIRMED | wrong behaviour in a rare salvo case; doc error | B |
| A3-SIDE-05 | CONFIRMED | minor; doc gap | B |
| A3-SIDE-06 | CONFIRMED (stock Flotilla.cfg) | wrong behaviour, 7-day window | B |
| A3-SIDE-07 | CONFIRMED | latent | A |
| A3-SIDE-08 | CONFIRMED in code, no stock / GWX trigger | none / latent | A |
| A3-SIDE-09 | CONFIRMED in code, no stock / GWX trigger | none / latent | A |
| A3-SIDE-10 | CONFIRMED (intended) | none | A |
| A3-SIDE-11 | CONFIRMED | cosmetic | B |
| A3-SIDE-12 | CONFIRMED | none | A |
| A3-SIDE-13 | CONFIRMED | cosmetic / latent | A |
| A3-SIDE-14 | CONFIRMED | cosmetic | A |
| A3-SIDE-15 | CONFIRMED | none (comment) | A |
| A3-SIDE-16 | CONFIRMED | none | A |
| A3-SIDE-17 | CONFIRMED | wrong behaviour with Enabled=0 | reconstruction (gating) |

Defaults / gating that should change: only A3-SIDE-03 (FixReflectionClipRestore: correct the fix, or default 0 until
then). Code corrections worth doing: SIDE-01, SIDE-02, SIDE-03, SIDE-17, FIX-02; small: SIDE-06 (close the stuck
career), SIDE-13, SIDE-14, FIX-04. Documentation only: FIX-01 (or the larger side-file fix), SIDE-04, SIDE-05,
SIDE-06, SIDE-08, SIDE-15.

---

## 4.2 Verification of A3-G1-01 .. A3-G1-14 (game_sh3.md)

Method: source read at HEAD (the cited lines are HEAD lines); `git diff v1.3 HEAD` checked per file for an
existing stage-2 fix; original binary = E:\SH3\vanilla\sh3.exe.vanilla (the Steam copy's .text is encrypted),
disassembled with capstone where stated; stock data = E:\SteamLibrary\...\Silent Hunter 3\data, GWX = E:\SH3\GWX\data.
Nothing was built or run. Scratch scripts: audit3_verify\g1a\ (bs.py byte search, xd.py disassembler, flot.py
Flotilla.cfg model).

### A3-G1-01: "Save and exit" flag m_1da37c never cleared; a later death does not end the patrol/career
- Verdict: CONFIRMED (main claim). Second defect (refused overwrite still runs QuitGame) CONFIRMED by reading.
- Evidence:
  - Writers: PageSaveInGame.cpp:394 `CareerK()->m_1da37c = false;` (0x1a010003 "Exit Patrol", en_menu 1925) and :400
    `= true;` (0x1a010004 "Save and exit", en_menu 1926; set on the click, before any name/save).
  - Byte search of the displacement `7c a3 1d 00` in sh3.exe.vanilla and every DLL/.act of vanilla\steam: exactly 5
    hits, all in sh3.exe: 0x470422, 0x47045c (the two stores in CPageSaveInGame::Message) and 0x455588, 0x455b4e,
    0x4562e7 (the three reads in PageFinal). No other writer in any image (a memset/ctor clear would not show; the
    CGameInfo object is created once: game/scene.cpp:93 `new CGameInfo`, Game.cpp:241 `new CGameSim`).
  - Reader: PageFinal.cpp:231 `if (...->m_1da37c) { g_pGame->m_7a0 = 0x63000000; g_pGame->LeaveGame(); break; }` in front
    of the whole patrol end (CheckDamageStatus .. StartNewPatrol .. SaveCareer); :509 sets the page text to string
    0xaf (en_menu 175 "Exit To Menu").
  - Path on death: PageGame.cpp:276 `if (m_1fea58 >= 0x4d) PostCommand(0x1b)` -> final page; it does not pass through
    button 0x1a010003, so the flag keeps its value. QuitGame (PageSaveInGame.cpp:167) itself only sets
    `m_1fea58 = 0x4d` in a career.
  - Second defect: SaveCareerGame (:343) `if (Ask(0x7a6 "Overwrite game save?") == 1) return;` then the caller :452-454
    `m_12c->m_state = 0; if (m_934 == 2) QuitGame();` runs regardless (the single-mission arm returns before it).
  - v1.3 = HEAD here (the diff of PageSaveInGame.cpp/PageFinal.cpp touches only SH3B-03, SH3A-18, SH3A-35, UI-12).
- Corrected severity: wrong behaviour (visible, career data): a death is not recorded; the career stays "in patrol".
- Category: B.
- Intended design? No. The flag's purpose is clearly "this visit of the final page is a save-and-quit"; a death page
  with the button text "Exit To Menu" and no career end is not designed. It works in the player's favour (the dead
  captain can reload), so nobody complains; players can reload a save after a death in any case, so the
  practical change of a fix is small: the death page then closes the career as it does in a fresh session.
- Proposed fix: (1) clear the flag where it cannot be meant any more: in CPageSaveInGame::Message cases 0x1a010005
  (back), 0x1a010001 (plain save) and 0x1a010002 (continue), and when a game is loaded/started; or more simply in
  PageFinal: honour the flag only when `m_1fea58 == 0x4d` (the state QuitGame sets) and clear it after use.
  (2) `SaveCareerGame` returns bool (false on refused overwrite / failed save) and the caller skips QuitGame.
  Switch e.g. `[Stability] FixSaveExitFlag`, default 1 (a death is a death; (2) only avoids an exit without a save).
- Confidence: high for the mechanism. Not checked: runtime; whether command 0x1b can reach the final page with
  `m_1fea58 == 0x4d` for a reason other than QuitGame (if so the simpler PageFinal test is not enough; use the clears).

### A3-G1-02: load-career page treats list type 6 (war over) as "in progress"
- Verdict: CONFIRMED.
- Evidence: PageLoadCareer.cpp:239 `return rec->m_5c8 ? (rec->m_5c9 != 0) * 4 + 2 : 0;` (types 0/2/6); :159
  `if (e->m_10 != 0 && e->m_10 != 2) {` -> the Patrols_0.cfg arm (start date printed twice, kills 0, tonnage 0.0,
  `m_146520/m_146524->m_focusable = 0`); the else arm computes `status = ...m_5c9 ? 6 : 2` which can never be 6 there;
  :444 and :629 use the same `== 0 || == 2` test; the delete handler :470 does `!= 0 && != 2 && != 6`, the load
  handler :645 `if (e->m_10 == 6) ShowOK(0x7a5)`. String 0x6b5+6 = en_menu 1723 "The war ended!" exists for the status.
  m_5c9 is set in PageFinal.cpp (`if (WAR_OVER()) REC.m_5c9 = true`). No stage-2 change at these lines.
- Corrected severity: wrong behaviour (visible, display only); rare (only a career that reached the war's end).
- Category: B (display).
- Intended design? No: the else arm's `? 6 : 2` and the two handlers that know type 6 show the intent.
- Proposed fix: treat 6 like 0 and 2 at :159, :444, :629 (`m_10 == 0 || m_10 == 2 || m_10 == 6`). Own switch
  (e.g. FixWarOverCareerInfo), default 1.
- Confidence: high (reading). Not checked: runtime; that Patrols_0.cfg still holds the section (if not, the page
  shows mostly empty values instead of the start values; same conclusion).

### A3-G1-03: "New career" resets rank/experience/emblem before the confirmation
- Verdict: CONFIRMED-DIFFERENT: the mechanism is right, the effect is worse and longer than reported.
- Evidence:
  - PageCareerNew.cpp:73-81: `g_daysAtBase = ...; g_playerExperience = 0; g_PlayerRank = 10; strcpy(m_e0[0], "NULL");`
    then `if (last >= 0) { if (Ask(MenuStr(0x20)) == 1) break; DeleteCurrentCareer(...) }` (en_menu 32 "Carrer name
    already used. Overwrite it?").
  - "Continue" (:97-101): `LoadCareer(m_curPatrol, saves > 0 ? 3 : 1)`. gameinfo.cpp:2311 restores the rank, :2323 the
    emblem, :2280 the renown for every mode, but :2326 `if (mode != 1) { ... g_playerExperience = ...m_41c; }`.
  - Not "until the next patrol end": the global is the carrier of the cumulative value. SaveCareer()
    (CareerUtils.cpp:1165 `RECS.m_experience = g_playerExperience;`, RECS = record m_curPatrol) runs when the career
    menu is left (PageCareerMenu.cpp:199), at "start patrol" (PageCampaign.cpp:252) and from the U-boat page (:987),
    so the zero is written into the current record and the careers cfg; the patrol then only adds to it
    (gameinfo.cpp:1648-1686 `m_41c += ...`) and :1691 `g_playerExperience = m_careers[career][patrol].m_41c;` takes it
    back. The earlier experience is lost for good.
  - Consumers: PageUboat.cpp:1143/1145/2023 (emblems; stock Basic.cfg FirstRankRenown=1000, SecondRankRenown=3500) and
    PlayerAwardMedals gameinfo.cpp:3094-3098 (`renown += m_careers[career][i].m_41c` over all patrols against
    MedalScore%d): the player medals 4..10 are delayed too.
  - Player switch: PageSetPlayerName.cpp:166-181 zeroes the experience only for a new slot; an existing player keeps
    the previous player's global (ReInitCareerFile :3425 restores only the rank). Same mode-1 gap. Confirmed by reading.
- Corrected severity: wrong behaviour (career data, permanent for that career; small: emblem choice and medal timing).
- Category: B.
- Intended design? No: a refused confirmation must not change anything; mode 1 skipping the experience looks like an
  oversight (mode 1 assumes the globals are current, which holds only when nothing touched them).
- Proposed fix: (a) PageCareerNew: do the three resets after the confirmation (before Open(0x64000000)); (b) LoadCareer
  mode 1: also `g_playerExperience = m_careers[career][idx].m_41c` (the record was just read from Careers_0.cfg by
  ReadCareerSectionFile(idx)); (b) also covers the player switch. One switch (e.g. FixCareerExperienceReset), default 1.
  No save-format change (same key "Experience").
- Confidence: high for (a) and the SaveCareer write-back; medium for "record idx's m_41c from Careers_0.cfg is always
  the right value in mode 1" (read, not traced for a first patrol, where PageCareerMain sets the start value: there the
  section is written by the same SaveCareer, so it should hold). Not checked at runtime.

### A3-G1-04: year change takes the boat type from the previous year's flotilla list
- Verdict: CONFIRMED for the code; NOT reachable with the stock Flotilla.cfg; reachable with GWX's.
- Evidence: PageCareerMain.cpp:405-410 `m_yearIdx = p; m_list234->Clear(); m_flotSel = 0; UpdateSubType();
  UpdateFlotillas(true); UpdateBase();` against ResetAlpha :484-486 (UpdateFlotillas, UpdateBase, UpdateSubType).
  UpdateSubType (:82-93) reads `m_flotList[m_flotSel]` and falls off to `m_subs[m_nbDate]` when the year is missing.
  - Stock data (flot.py): start years 1939-1943; the year lists are 1939 [902,904], 1940 [902,903,904], 1941
    [902,903,904,907], 1942/43 [902..907]. Entry 0 is the 1st Flotilla (902) in every year and it has a Date entry
    for each of them, so the stale list gives the same flotilla: no effect in stock.
  - GWX data: start years 1939-1945; 1945 list = [904,905,906,909] while every other year starts with 902, which has
    no 1945 entry (NbDate0=6: 1939-1944). Selecting 1945 reads `m_subs[6]` of the 1st Flotilla (never loaded); going
    back from 1945 to 1939/1940 gives the 7th's VIIB (1,0) instead of the 1st's IIA (0,0) / IID (0,1). 1945->1941..44
    give the same type by coincidence.
- Corrected severity: latent in stock; wrong behaviour (visible: wrong boat type at career start) with GWX data when the
  player picks 1945 (or leaves 1945 again) and does not click a flotilla afterwards.
- Category: B by the letter (visible with mod data), no effect on stock play.
- Intended design? No (ResetAlpha has the right order).
- Proposed fix: in case 0x64000009 call UpdateSubType() after UpdateFlotillas(true)/UpdateBase() when the fix is on.
  Default 1.
- Confidence: high. Not checked: what `m_subs[6]` holds at runtime for GWX (zero => type 0/version 0 = IIA, if the
  object is zeroed).

### A3-G1-05: patrol report prints the current rank for a past promotion
- Verdict: CONFIRMED.
- Evidence: PagePatrolHist.cpp:160-163 `if (*(bool*)((char*)&PH_PAT + 0x6dd0)) { sprintf(..., MenuStr(0x7a2),
  MenuStr(g_PlayerRank + 0xa0)); }`; EvolvePlayerRank gameinfo.cpp:1793-1804 sets `m_patrols[career][patrol].m_6dd0`
  and stores `m_careers[career][patrol].m_rank = g_PlayerRank` for the same patrol index. Only ranks 10/11/12 exist,
  so the only wrong case is: the patrol of the promotion to 11, viewed after the promotion to 12 (or with a
  different career state loaded).
- Corrected severity: cosmetic / wrong display, narrow.
- Category: B (display).
- Intended design? No.
- Proposed fix: `MenuStr(PH_REC(index).m_rank + 0xa0)` when the fix is on; default 1.
- Confidence: high. Not checked: that `m_rank` of old records is always loaded (the "Rank" read for every record
  was not opened).

### A3-G1-06: career menu writes month and year into the day text
- Verdict: CONFIRMED (nit).
- Evidence: PageCareerMenu.cpp:150-159 `if (m_month != g_startMonth) sprintf(m_dayText, "%d", m_month);` and
  `if (m_year != g_startYear) sprintf(m_dayText, "%d", m_year);`. Action (:209-220, :222-246) rewrites all four texts
  on the next frame when m_1d9cf7 is clear, else at its first 0.1 s tick.
- Corrected severity: cosmetic (at most 0.1 s).
- Category: A (nobody can see a behaviour change). Low value.
- Intended design? No (copy-paste). The intended targets are not certain either: the month arm prints "%d"
  although the month text is a name everywhere else.
- Proposed fix: under the master switch, fill the three texts as Action does (day number, month name, year) from
  m_day/m_month/m_year. Or leave it.
- Confidence: high.

### A3-G1-07: LoadSalvos `m_salvo[i-1][-2] = 0`; captain's log ctor copies an uninitialised member
- Verdict: CONFIRMED, harmless; the trigger is NOT rare: it happens with stock data.
- Evidence: PageTDC.cpp:169 `m_salvo[i - 1][strlen(m_salvo[i - 1]) - 2] = 0;` with no empty test; PageTDC.h:32-34
  `int m_auto; /* +0x170 */ char m_174; char m_salvo[8][0x20]; /* +0x175 */`. Stock [Salvo] key counts: IIA 4, IID 4,
  VIIB 7, VIIC 7, IXB/IXC/IXD2/XXI 8: every Type II and VII boat takes the path at each page open. Row i >= 2 clears byte
  30 of the previous caption (captions are cut to <= 29 characters, byte 30 is dead); row 1 would clear byte 3 of
  m_auto (0 or 1: already 0), only if key 1 is missing (not in stock). PageCaptainLog.cpp:50 `m_pages = m_10c = m_page;`
  before any store (m_page is set at :85 and by InitLogText :128).
- Corrected severity: none (latent UB only).
- Category: A.
- Proposed fix: `STAB_DO(if (strlen(m_salvo[i - 1]) >= 2))` in front of the store; ctor: `m_page = 0` first. Master switch.
- Confidence: high.

### A3-G1-08: Escape on the realism page keeps what "Back" discards
- Verdict: CONFIRMED.
- Evidence: PageGameplaySettings.cpp:75-77 `case 0xaaaa0005: ... GameplayC()->m_switch[id - 0x6e020001] = p;` (live),
  :56-58 Back `LoadCurrentSettings(); Open(m_escPage, 0.01f);`, :60-63 Accept (menu ini: 0x6E000020 "ACCEPT",
  0x6E00001C "BackB"; 0x947 = en_menu 2375 "Are you sure?") saves; menubase/menucontrols.cpp:3438-3442
  `if (m_escPage && g_MenuInput.m_released[VK_ESCAPE]) { PostEvent(1, 0x15, ID[0]); ...; Open(m_escPage, 0); }` with no
  call into the page; Refresh (:107-111) only hides. m_escPage is set by PageCampaign.cpp:187 and
  PageSingleMission.cpp:207. Other LoadCurrentSettings callers: only PageGame.cpp:149 (multiplayer).
- Corrected severity: wrong behaviour (visible): unconfirmed realism options are in force for the next mission
  (and scale the renown), not written to the file.
- Category: B.
- Intended design? Unlikely: Escape is the "back" key on every page and Back reverts here. Some players may have
  got used to Escape as a quick "apply for this session"; the effect of a fix is that Escape discards.
- Proposed fix: in CPageGameplaySettings::Action, before MenuPage::Action: `if (fix && m_state == 1 && m_escPage &&
  g_MenuInput.m_released[VK_ESCAPE]) GetGameplaySettings()->LoadCurrentSettings();`. Default 1.
- Confidence: high. Not checked: what PostEvent(1, 0x15) does in the event sink (sound/log presumably); runtime.

### A3-G1-09: day 31 of a flotilla's last month: silent flotilla change
- Verdict: CONFIRMED-DIFFERENT: the `<` / `<=` mismatch is real (also in the original's bytes); with the STOCK data
  the result is the right flotilla, only one day early and without the transfer message; the "wrong flotilla" case
  needs mod data (GWX: yes). A worse neighbour was found on the same path (see "Extra").
- Evidence:
  - CareerUtils.cpp:1217 `... && date < end)` (UpdateCareerAfterDays), :1260 `... && date <= end) { UpdateCareerAfterDays(); }`
    (UpdateCareerDate, marked STUB = not byte-matched, so checked in the binary): sh3.exe.vanilla 0x442846
    `cmp esi, ebp / jge 0x4428a5` (skip when date >= end) and 0x442b1e `cmp edi, ecx / jg 0x442c84`, then
    `call 0x442760`. `end = (endYear*100 + endMonth)*100 + 31`, so the two differ only on a real 31st.
  - At sea the date is the game clock: gameinfo.cpp:5185-5194 every 10 s `g_startDay = ...; UpdateCareerDate();`.
  - Stock Flotilla.cfg (flot.py): last periods end 902: 1944-09, 903: 1944-09, 904: 1945-05, 905: 1944-09, 906: 1945-05,
    907 (29th): 1944-08, 908 (12th): 1944-08, 909: 1945-06. September and June have 30 days, so only 907/908 on
    31 Aug 1944 and 904/906 on 31 May 1945 qualify. 907 (index 5) / 908 (index 6) of [902..908]: list on the 31st =
    [902,903,904,905,906], the old index is -1 -> index 0 = 902; the else branch on 1 September also picks 902.
    904/906 on 31 May 1945: list [909] -> 909, the same as on 1 June. So in stock: same flotilla, message 0x39
    (en_menu 57 "Flotilla is disbanded. You are transferred to %s.") is skipped and only 0x2d (en_menu 45 "The base was
    changed to: %s") appears on the next call.
  - GWX Flotilla.cfg: 902, 903, 907, 908 end 1944-08. A 903 boat (index 1) gets `m_flotList[1]` = 905 (10th) on
    31 Aug 1944, while the else branch would give 904 (7th). 902/907/908 get 904 as on the next day.
  - The stale `flot` local (:1255) for the base loop: confirmed by reading.
- Corrected severity: stock: cosmetic (a missing radio message / message box, one day early). GWX data: wrong
  behaviour (visible: another flotilla than the regular transfer picks) for one flotilla.
- Category: B.
- Intended design? No (two copies of one test). "First available flotilla" is itself arbitrary, so "wrong flotilla"
  means "not the one the regular path picks".
- Proposed fix: UpdateCareerAfterDays and UpdateAvailableFlotillas use `date <= end` when the fix is on (the flotilla
  then stays valid on the 31st, and the regular else branch with its message runs on the 1st). Check the other
  readers of the list on that day (the transfer page's flotilla list) for the same change. Default 1.
- Extra (not in the report, same code, more serious): SH3A-10's fix (FixLateWarQuit) guards only "Start patrol"
  (PageCampaign.cpp:246) and the patrol end (WAR_OVER). The at-sea caller gameinfo.cpp:5194 is not guarded and is not
  named in SH3A-10. A boat that is still at sea when the last flotilla ends reaches `exit(0)` (CareerUtils.cpp:1229,
  no message) from the 10-second tick: stock on 1 July 1945 (909 ends 1945-06), GWX already on 31 May 1945 (all four
  remaining flotillas end 1945-05, and the `<` empties the list on the 31st). By reading only; nothing ends a patrol
  at the war's end while at sea (no 1945 test in gameinfo.cpp / PageGame.cpp). Suggest: when fixes are on,
  UpdateCareerAfterDays / UpdateCareerDate keep the current flotilla instead of exit(0) when the list is empty
  (the patrol end then closes the career as "war over"). Category A in spirit (a silent exit to the desktop).
- Confidence: high for code and data; not run. Not checked: whether `sim->m_time` can pass those dates in a campaign
  mission (the campaign layers would have to run that long; players do stay out past May 1945).

### A3-G1-10: the second press of a double click never becomes a click
- Verdict: CONFIRMED (mechanism), with a caveat for the fix: the double click is a designed gesture.
- Evidence: Window.cpp:9 `m_class.style = CS_OWNDC | CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;`; Main.cpp:140-142
  `case WM_LBUTTONDBLCLK: g_GameInput.SetKey(6, 1.0f); break;` / `WM_LBUTTONUP: SetKey(VK_LBUTTON, 0.0f)` /
  `WM_LBUTTONDOWN: SetKey(VK_LBUTTON, 1.0f)`. menubase/menumanagers.cpp:152 `if (keys[1] == 1.0f && !m_lButton ...)
  { ClearKeys(); StartLeftClick(); }` is the only source of menu clicks; input.cpp:186-188 latches slot 6 for one
  frame. Readers of `keys[6]` in the whole source tree: one, menubase/menucontrols.cpp:2053 (check boxes with m_134
  send 0xaaaa0023; handled by PageBarracks.cpp:8747 and PageUboat.cpp:2928 = "activate" on a crew slot / a list
  line). NavMap.cpp:1200/2388/2537 read `keys[1] > prevKeys[1]` too, so the map loses the second press as well.
  No stage-2 change in Main.cpp/Window.cpp/input.cpp at these lines (input.cpp's diff is SH3A-31 only).
- Corrected severity: wrong behaviour (visible, input): every second press of a fast pair on the same spot
  (system double-click time and rectangle) is dropped for buttons, dials, the map.
- Category: B.
- Intended design? Partly. Swallowing the second press is what keeps a double click on a crew slot or an equipment
  line from also acting as a second single click (toggle / drag start). For ordinary buttons it is a side effect
  nobody wanted, and a quirk players know ("click slowly").
- Proposed fix: not simply `SetKey(VK_LBUTTON, 1.0f)` on WM_LBUTTONDBLCLK: on the m_134 check boxes that would add a
  click (toggle, drag start) to the 0xaaaa0023 action in the same frame. Either (a) set both keys on DBLCLK and let
  CMenuInput skip StartLeftClick when the control under the mouse is a double-click consumer (MenuCheckBox with
  m_134; the list box has its own timing at menucontrols.cpp:3179 and must be looked at), or (b) drop CS_DBLCLKS and
  synthesise slot 6 in CGameInput from two presses. (a) is smaller. Own switch (e.g. FixFastSecondClick); suggested
  default 1 only after the barracks and U-boat pages were tried by hand, else 0. Needs a user decision.
- Confidence: high for the mechanism (reading; the exe is byte-identical at v1.3). Not checked: DLL-side readers
  of `keys[1]`/`keys[6]` through sInput::Input (camera/interior plug-ins); the list box's own double-click path.

### A3-G1-11: press and release inside one frame are lost
- Verdict: CONFIRMED for the mechanism; frequency UNSETTLED (needs a run at low frame rate).
- Evidence: Main.cpp:160-165 `memcpy(g_GameInput.prevKeys, g_GameInput.keys, ...); while (PeekMessageA(...)) {...
  DispatchMessageA(&msg); }`; MainWndProc writes `keys[]` directly (SetKey, input.cpp:163-171 is a plain store).
  All consumers sample the level once per frame: CMenuInput::Update (menumanagers.cpp:118-147 keyboard map,
  :152-172 mouse), Game.cpp:1415, Main.cpp:296. No other input source exists (GetAsyncKeyState only for the Alt keys,
  input.cpp:181-182; no DirectInput in the tree). The keyboard goes the same way (the report had not traced it).
  DoFrame clamps dt at 1/6 s (:171), i.e. such frames are expected.
- Corrected severity: wrong behaviour (visible, input) at low frame rates only (a click of ~80 ms needs a frame
  longer than that: below ~12 fps, e.g. high time compression or a loading hitch).
- Category: B (input feel; nothing else changes).
- Intended design? No, a plain sampling limit. A quirk players know (hold the key at high time compression).
- Proposed fix: latch in CGameInput: SetKey(key, 1) marks "went down in this pump"; a SetKey(key, 0) for a marked key
  is deferred (kept in a pending-release set) and applied at the start of the next DoFrame, after the prevKeys copy.
  The marks are cleared in the same place. Only keys/buttons that would otherwise be invisible are affected. Default 1.
  Do it together with A3-G1-10 (DOWN, UP, DBLCLK, UP can also fall into one frame).
- Confidence: high for the mechanism; the rate was not measured.

### A3-G1-12: CheckEquipmentCrewSlot mounts 5 / 6 copy the test of mounts 3 / 2
- Verdict: CONFIRMED-DIFFERENT: the asymmetry is in the code, but it is NOT reachable with the stock or the GWX data
  (the report's "plausible" trigger does not occur). Latent.
- Evidence: CareerUtils.cpp:184-193 case 4 (mount 5 = S02): `gi->m_equip[3] == -1 && gi->m_equip[5] < 0`, case 5
  (mount 6 = S03): `gi->m_equip[2] == -1 && gi->m_equip[6] < 0`, identical to cases 2 / 1. With the own mount == -1
  the result differs from the mirrored test only when the twin (A02 / A01) is -100 (key absent). Mount order
  M01, A01, A02, S01, S02, S03 (gameinfo.cpp:3612).
  - Needed: S02 or S03 present and empty (-1) on a boat without A02 / A01. Sources of m_equip: Basic.cfg year tables
    (CampaignUtils.cpp:642), conning tower defaults (PageUboat.cpp:2054/2567), a bought gun (PageUboat.cpp:1349,
    always an id >= 0; a mount cannot be emptied by the player), the saved record, PageAcademy (sets -1 on all
    twins together). Stock Basic.cfg: no `S02*=-` / `S03*=-` line (0 matches; the only negative gun values are
    A01_x0=-1 and M01_x0=-1, which take the correct arms 1 and 0); the only tower with S02/S03, CONING_TYPE8 VIIC/4, has
    S01=4, S02=5, S03=5. GWX Basic.cfg: also 0 matches.
- Corrected severity: latent (mod data that sets S02/S03 to -1 on a tower without A01/A02).
- Category: A (no reachable change with stock/GWX data).
- Intended design? No (copy-paste), but PageUboat.cpp:795-815 has a third variant (both == -1), so the intent is not
  uniform.
- Proposed fix: optional; mirror the two tests (`m_equip[5] == -1 && m_equip[3] < 0`, `m_equip[6] == -1 &&
  m_equip[2] < 0`) under the master switch. Low value.
- Confidence: high for code and data. Not checked: other mods' Basic.cfg.

### A3-G1-13: overlay toggle tests VK_CONTROL twice
- Verdict: CONFIRMED as a redundancy; NOT A BUG in behaviour (nothing shown to be wrong).
- Evidence: Game.cpp:1415-1416 `in->keys[VK_DECIMAL] > in->prevKeys[VK_DECIMAL] && in->keys[VK_CONTROL] == 0.0f &&
  in->keys[VK_CONTROL] == 0.0f`. Stock Commands_en.cfg binds nothing to 0x6E; 0x2E (Delete, what the key sends
  with NumLock off) is "Lower_obs_periscope" and Ctrl+Del "Lower_whole_obs_periscope" (Cmd136/137), which explains
  the Ctrl exclusion. What the second term was meant to be (Shift? Alt?) cannot be told.
- Corrected severity: none / cosmetic.
- Category: B if changed; recommend no change (a guess would alter a key players use).
- Confidence: high.

### A3-G1-14: screen saver switched off system-wide, restored only on a clean exit
- Verdict: CONFIRMED (nit).
- Evidence: Main.cpp:196-198 `SystemParametersInfoA(SPI_GETSCREENSAVEACTIVE, 0, &screenSaver, 0);
  SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, FALSE, NULL, 0);`, :321 restore at the end of WinMain only.
  fWinIni is 0, so the profile is not rewritten: the effect lasts until logoff or until something sets it again.
  Not-restoring exits: any crash; `exit(0)` at CareerUtils.cpp:1229 and :1289 (see the extra note under A3-G1-09).
- Corrected severity: cosmetic, outside the game.
- Category: A.
- Proposed fix: under the master switch register the restore once (`atexit`, covers exit(0)) and call it from the
  crash path if the build has an unhandled-exception filter; or stop changing the system setting and swallow
  `WM_SYSCOMMAND` / `SC_SCREENSAVE` (and SC_MONITORPOWER) in MainWndProc while the game is active, which needs no
  restore at all.
- Confidence: high (reading). Not checked: whether the stage-2 crash handler exists and where.

## Summary table

| ID | Verdict | Severity | Cat | Note |
|---|---|---|---|---|
| A3-G1-01 | CONFIRMED | wrong behaviour (career data) | B | flag has exactly 2 writers in all images; fix default 1 |
| A3-G1-02 | CONFIRMED | wrong display, rare | B | type 6 in the wrong arm at 3 sites |
| A3-G1-03 | CONFIRMED-DIFFERENT | wrong behaviour (career data, permanent) | B | SaveCareer writes the zero back; medals also affected |
| A3-G1-04 | CONFIRMED (code) | latent in stock; visible with GWX (1945) | B | stock lists all start with 902 |
| A3-G1-05 | CONFIRMED | cosmetic | B | only rank 11 patrol seen after rank 12 |
| A3-G1-06 | CONFIRMED | cosmetic (<= 0.1 s) | A | low value |
| A3-G1-07 | CONFIRMED | none | A | happens with stock II/VII boats, dead byte |
| A3-G1-08 | CONFIRMED | wrong behaviour | B | Escape path never reverts |
| A3-G1-09 | CONFIRMED-DIFFERENT | stock: cosmetic; GWX: wrong flotilla for 903 | B | binary confirms jge / jg; extra: at-sea exit(0) not covered by SH3A-10 |
| A3-G1-10 | CONFIRMED | wrong behaviour (input) | B | fix must spare the double-click consumers; user decision |
| A3-G1-11 | CONFIRMED (mechanism) | wrong behaviour at low fps | B | rate unsettled |
| A3-G1-12 | CONFIRMED-DIFFERENT | latent | A | unreachable with stock and GWX data |
| A3-G1-13 | NOT A BUG (redundant test) | none | - | leave |
| A3-G1-14 | CONFIRMED | cosmetic (outside the game) | A | exit(0) and crashes skip the restore |

---

## 4.3 audit3 verification: A3-G1-15 .. A3-G1-34 (PageBarracks.cpp crew management)

Method: HEAD source read (line numbers below are HEAD unless marked v1.3); the load-bearing lines were compared
with `git show v1.3:.../PageBarracks.cpp` (scratch copy pb_v13.cpp): all quoted statements are identical at v1.3
(v1.3 lines given where looked up). No stage-2 fix at HEAD covers any of the 20 findings (the STAB_SWITCH list of
PageBarracks.cpp:44-58 and the STAB_ lines in the cited functions were checked). Original asm checked with capstone
on E:\SH3\vanilla\sh3.exe.vanilla where stated (vanilla\steam\sh3.exe has an encrypted .text; only its strings used).
Stock data: E:\SteamLibrary\steamapps\common\Silent Hunter 3\data.

Not done anywhere: no run of the game, no .zon parsing, no check of what is written to the crew career file
beyond `NrComp`.

---

### A3-G1-15: healing wounded man lost with his compartment stays on the wounded counter
- Verdict: CONFIRMED
- Evidence: PageBarracks.cpp:3561-3572 `RefreshCrewIfDue` (0x0041da30):
  `if (crew[i].m_a0 > 0.0f) RefreshCrew(i); else if (crew[i].m_a0 == 0.0f) { g_5fd30c = --m_28; RefreshCrew(i); }`
  Same test written out in `RefreshAll` :6203-6220 and for record 11 in `UpdateCompartment` :6594-6600.
  Wounding: `TickRecovery` :5571-5580 (`v <= 0 && v > -1 && kind == 0` -> `kind = 1; m_28++`). Healing: `TickCategory`
  :6978-6986 (`kind == 1`: `m_a0 += 1`, floor 1.0; `--m_28` only when full). So a kind-1 man with m_a0 >= 1 exists
  between the first healing tick and the last, and RefreshCrewIfDue then takes the `> 0` arm: m_2c++ (RefreshCrew
  :3540), m_28 unchanged. The other path that loses a wounded man (`TickRecovery` :5582-5586) does decrement m_28,
  which shows the intent.
  Consumers: game/gameinfo.cpp:5211-5214 (`m_6c - g_5fd310 - g_5fd30c < minimum` -> `*state = 0x52`);
  PageBarracks.cpp:11349 / :11363 (crew message while `m_28 != 0`). m_28 is saved (Serialize :6735) and reset at
  mission start / in port (:9788, :9806).
  Stock data: [CREW_n] Hp=10 for seamen (Basic.cfg:101), so healing takes about 10 ticks: the window is long.
- Corrected severity: wrong behaviour (counter drift for the rest of the patrol; rare: needs a medic, a partly healed
  man and the loss of his compartment on a surviving boat, or RefreshAll = whole crew lost, where it no longer matters)
- Category: B by the rule (the 0x52 end state and the repeated message change), but it is pure bookkeeping
- Intended design: no. The sibling path decrements; nothing gains from the double count.
- Proposed fix: in the three places test `kind == 1` instead of `m_a0 == 0`:
  `if (m_a0 >= 0 || kind == 1) { if (kind == 1) g_5fd30c = --m_28; RefreshCrew(i); }` under a new switch (e.g.
  FixWoundedCounter), keeping "already lost (kind 2 / m_a0 < 0 and kind != 1): nothing". This also covers the
  reverse case (wounded, m_a0 in (-1, 0) with fractional hit points: today he survives the loss). Suggested default 1.
- Confidence: high for the counter path. Not checked: how often TickCategory runs; the 0x52 state was read, not run.

### A3-G1-16: rest mark never tests low morale for petty officers and officers
- Verdict: CONFIRMED (code and stock values); the intended formula stays an inference
- Evidence: PageBarracks.cpp:2926-2928 (v1.3 :2834) `float t = (morale - low) * 1.1f; if (crew[i].m_50 <= t || crew[i].m_54 >= fat * 0.9f) ok = 1;`
  with `morale = g_56f16c[grade]` (MoraleMax), `low = g_56f148[grade]` (MoraleMin). Morale is clamped to [low, hi] in
  `Train` :1667-1677 and capped in `UpdateCategoryIcon` :3853-3872.
  Stock Basic.cfg: CREW_0..2 MoraleMin 0.30 / Max 0.60 (lines 91-92, 108-109, 125-126) -> t = 0.33, reachable;
  CREW_3..5 0.40 / 0.70 (142-143 ...) -> t = 0.33 < 0.40; CREW_6..8 0.50 / 0.80 (193-194 ...) -> t = 0.33 < 0.50.
  So for grades 3..8 the morale half can never be true with stock data (GWX has the same values per the report).
  Extra: a seaman holding the morale medal (`list[11] == 7`, IncreaseMoraleMin=0.1, Basic.cfg:42) has low = 0.33,
  t = 0.297: never marked either.
- Corrected severity: wrong behaviour (visible only when morale is on the floor: Wounded=-0.02 / Dead=-0.05 per event
  against MoraleStep=0.05 recovery, so it needs many casualties; the fatigue half works for everyone)
- Category: B
- Intended design: unlikely to be intended (the range width has no meaning as a threshold; with the seamen values it
  equals min * 1.1 by coincidence), but there is no proof which formula was meant.
- Proposed fix: `t = low * 1.1f` (mirror of `fat * 0.9f`; gives 0.33 / 0.44 / 0.55) under a new B switch. Effect: the
  exclamation icon and `m_ac`, which FindBusy / BalanceGive use to pick whom a watch rotation replaces. Suggested
  default 1 (small, matches the seamen behaviour players already see).
- Confidence: high (code, data). Not checked: every reader of m_ac.

### A3-G1-17: morale gain per torpedo hit is always 0 ("TorpedoImpact" read, "TorpedoHit" in the data)
- Verdict: CONFIRMED (settled with the stock data and the original binary)
- Evidence: game/gameinfo.cpp:4118 `g_crewTorpedoImpact[i] = g_careerIni_e.GetPrivateProfileFloat(subkey, "TorpedoImpact", 0);`
  (`g_careerIni_e` = data\cfg\basic.cfg, :3578). Original binary: the string "TorpedoImpact" sits at file offset
  0x12f76c directly in front of "SunkShips", "Dead", "Woun..." (the [CREW_%d] key block); "TorpedoHit" does not occur
  in sh3.exe at all. Stock Basic.cfg: `TorpedoHit=0.05` in all nine [CREW_0..8] sections (lines 104, 121, 138, 155,
  172, 189, 206, 223, 240); no "TorpedoImpact" key in any stock cfg except EventCamera.cfg's own section. GWX
  Basic.cfg: also TorpedoHit (lines 179 ff.).
  Consumer: PageBarracks.cpp:1664-1665 `if (c > m_2624) r->m_50 += (c - m_2624) * g_56f2d4[r->grade];`, c from
  `CareerB()->GetValue1feaa0(&v)` (:11344) = `m_1feaa0`, incremented in `CGameInfo::OnEvent` (gameinfo.cpp:2581) with
  crew report 0x255 = en_menu.txt 597 "Torpedo Impact!" (the developers' own name for the event).
- Corrected severity: wrong behaviour (a data-defined morale effect never applies, every patrol)
- Category: B
- Intended design: no; a key renamed on one side. Not a quirk players know (nothing visible is missing).
- Proposed fix: after the read, if the "TorpedoImpact" key is absent read "TorpedoHit" (keeps mods that already
  supply "TorpedoImpact" working), new B switch. Caveats the fix must handle:
  1. `m_2624` is not saved and not reset at mission start (only `m_2620` is, :9784 / :9802), while `m_1feaa0` is
     saved (gameinfo.cpp:5837). Loading a save would give one jump of (hits so far - stale m_2624) * 0.05 per man.
     Set `m_2624` to the current counter in InitCrewCounts / after a load (the same jump already exists for
     "SunkShips" through m_2620 = 0; worth a look in the same change).
  2. +0.05 per hit against a seaman range of 0.30..0.60 is large: two hits offset one dead man (Dead=-0.05) twice over.
  Suggested default: 1 if the user wants the shipped data honoured (my recommendation, with caveat 1 handled);
  otherwise 0. This one needs the user's decision.
- Confidence: high. Not checked: whether OnEvent counts only torpedo hits or every damaging hit on an enemy unit
  (the condition is `m_104 < m_100` on the target; gun hits may count too).

### A3-G1-18 (nit): FillNamePool has room for 121 pairs, the head tables allow 200
- Verdict: CONFIRMED (code); the trigger does not occur with stock or GWX data
- Evidence: PageBarracks.cpp:123-127 `struct SCrewNamePool { int first[121]; int last[121]; int n; }`; :227-238
  `for (i < t.n) for (j < t.nLast[i]) { pool->first[pool->n] = i; pool->last[pool->n] = j; pool->n++; }` with no
  bound. The table is the career's SHeadSet (game/gameinfo.h:306: `m_nNations`, `m_nHeadTga[20]`, 10 textures per
  folder). The 122nd write: `first[121]` is `last[0]`, `last[121]` is `n`. Inside the structure, as the report says.
  Stock data: data\Crew\Head\OFF has 3 folders, POS has 5, one `_D.tga` skin each (3 and 5 pairs).
- Corrected severity: latent (needs a head mod with more than 121 (folder, texture) pairs in OFF or POS)
- Category: A
- Intended design: no (121 = the number of crew records, an unrelated size).
- Proposed fix: `STAB_DO(if (pool->n >= 121) return)` inside the inner loop. Default: master switch.
- Confidence: high for the code. Not checked: whether CollectTgaFiles counts `_B` textures too (does not change the result).

### A3-G1-19 (nit): ShowPoolList tests the wrong control for "no specialisation"
- Verdict: CONFIRMED, no visible effect
- Evidence: PageBarracks.cpp:1318-1325 (v1.3 :1252): `m_95c[i]->m_current = mode; m_9dc[i]->m_current = ... : -1;
  if (m_95c[i]->m_current == -1) m_9dc[i]->m_state = 0; else ...`; siblings test `m_9dc[k]->m_current`
  (:1281, :1294, :3485, :3492). `MenuStatBmpArray::Draw` (menucontrols.cpp:1164) draws only `m_current >= 0`.
- Corrected severity: none / cosmetic (control state only)
- Category: A
- Intended design: slip.
- Proposed fix: test `m_9dc[i]->m_current` under StabOn; or leave it. Not worth a switch.
- Confidence: high. Not checked: whether a shown control with frame -1 takes mouse hits.

### A3-G1-20: BalanceGive keeps scanning with cats[c] == -1 after emptying a source category
- Verdict: CONFIRMED (source and original asm)
- Evidence: PageBarracks.cpp:5914 `for (int i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++)`;
  :5924-5927 / :5945-5948 `counts[cats[c]]--; start = k; if (counts[cats[c]] == 0) cats[c] = -1;` then only the
  inner `break`. Original loop tail: `00428e63 mov ecx,[esp+14h]; 00428e67 mov esi,[ecx]; 00428e70 cmp eax,[esi*8+0x56e724]`
  (cats[c] reloaded each pass), so with -1 it reads 0x56e71c = `g_CrewRanges2[11].last` (gameinfo.cpp:6080-6081).
  `g_CrewRanges2` is written only by `ArrangeCrewForSide` (CampaignUtils.cpp:201-227: `[11].last = quota + 107`),
  called only from PageUboat.cpp:2743 (change of boat type). Before that it is 0 and the loop ends at once.
  After it, the scan runs on to record 107 + DC quota and every later pass does `counts[-1]--` (the caller's stack
  slot below counts[]) and, in the `!low` arm, tests `cats[c] != 6` with -1. counts[] is the per-category occupancy
  (MoveCrew :1922), so "count 0" really means the category is empty.
- Corrected severity: wrong behaviour + one caller stack int corrupted per extra move, only in a session in which the
  boat type was changed; otherwise latent. (At HEAD the two tables are still adjacent: same file, same order.)
- Category: A
- Intended design: no.
- Proposed fix: after `cats[c] = -1` leave the record loop too when fixes are on (e.g. a flag tested after the k
  loop: `if (StabOn() && cats[c] == -1) break;`). Cases that work today (table 0) are unchanged. Master switch.
- Confidence: high. Not checked: the caller frames named in the report (which local sits below counts[]).

### A3-G1-21: damage to the aft torpedo room (category 8) never causes casualties
- Verdict: CONFIRMED
- Evidence: PageBarracks.cpp:6619-6624 (v1.3 :6453) `if (cat >= 1 && cat < 8 || cat == 11) RecoverCrew(... m_enclosedComp ...);
  else if (cat == 0 || cat == 10 && open2) ...; else if (cat == 10 || cat == 9) ...;` Category 8 matches no arm.
  The zone-type table (gameinfo.cpp:509-523) maps types 24,25,29,30,31,32,36,37,42,43,44 to 6,7,3,4,0,2,5,8,1,9,10:
  11 never arrives, 8 does (type 37). The same function's caller uses `>= 1 && <= 8` for the enclosed compartments
  (:10160 gauge / training block), which supports "1..8 was meant".
  Stock Basic.cfg: `Comp8=8; SternTorpedo` exists in [SUBMARINE1] (VII, line 591) and [SUBMARINE2] (IX, line 805);
  II and XXI have no category 8. [DAMAGE] EnclosedComp=0.1 (line 9).
- Corrected severity: wrong behaviour (gameplay): crew in the VII / IX aft torpedo room is immune to compartment
  damage below 0.99
- Category: B
- Intended design: very unlikely (no reason for one enclosed compartment to be exempt; dead `cat == 11` test).
  Not a quirk I know players to rely on.
- Proposed fix: `cat >= 1 && cat <= 8` under a new B switch (e.g. FixAftTorpedoRoomCasualties). Suggested default 1,
  but it makes the game slightly harder on VII / IX boats: user decision.
- Confidence: high.

### A3-G1-22: diving with the first free officer post in a destroyed compartment
- Verdict: CONFIRMED (by reading; rare)
- Evidence: `DistributeSailors` :7113-7122: `int slots[11] = { 8, 9, 7, 10, 2, 3, 4, 6, 5, 11, 12 }; ... if (g_Crew[slots[i]].id == -1)
  { FillOfficer(0, k); m_1d38[0]->m_state = 0; m_1d38[k]->m_state = 0; break; }`. `FillOfficer` :5830-5837 calls
  `AssignOfficer(a, cat, 0)` and returns true regardless; `AssignOfficer` :5762-5766
  `if (m_38[MapRankIndex(b)] >= 0.99f) { if (!quiet) ShowOK(0, MenuStr(0x1a0)); return; }` (en_menu 416
  "Compartment destroyed!"). Callers: UpdateWatch :10271, Action :11190 (each change to "submerged").
  FillOfficer :5834 also drops GetSkill's return value (the other movers store it in m_30[k]).
- Corrected severity: wrong behaviour (prompt at every dive, bridge officer stays at post 0, empty-post frame hidden)
- Category: B (small)
- Intended design: no (same pattern as SH3A-51).
- Proposed fix: in DistributeSailors skip a post whose compartment is destroyed
  (`m_38[MapRankIndex(slots[i])] >= 0.99f`) when the fix is on, so the next free post is taken; could share
  FixOfficerDropCompartment or get its own switch. Suggested default 1.
- Confidence: medium-high. Not checked: how often a compartment reaches 0.99 on a boat that survives; whether the
  stale m_30[k] matters (DistributeSailors refreshes skills of touched categories afterwards).

### A3-G1-23: "Hire" / double click for an officer candidate only tries posts 8, 9 and 0
- Verdict: CONFIRMED
- Evidence: `HireFromPoolAsk` :6826-6832 (v1.3 :6666): `if (m_1358[8]->m_state == 0) k = 8; else if (m_1358[9]->m_state == 0) k = 9;
  else { int i = 0; do { if (i >= 11 || m_1358[i]->m_state) break; k = i; i++; } while (i != 1); }` - the body runs
  for i = 0 only; then `if (k == -1 || k >= 11) { m_744 = -1; ShowPoolPage(idx); return; }` with no message.
  Stock NrMaxOff = 4 / 5 / 5 / 6 (Basic.cfg:311, 470, 676, 894), so with three officers at posts 0, 8, 9 there is
  still room and the button does nothing.
- Corrected severity: wrong behaviour (UI: silent no-op; drag and drop still works)
- Category: B
- Intended design: the `i >= 11` bound shows a loop over all posts was meant; a silent refusal is not a design.
- Proposed fix: with the fix on, continue the search over posts 0..10 that the boat class shows and that are free
  (`while (i < 11)`; skip posts with `g_crewSlotPos[mode][MapRankIndex(i)].x == 0` as the promotion code :8256 does).
  Suggested default 1.
- Confidence: high for the code. Not checked: asm of this function (v1.3 source taken as the original per the brief).

### A3-G1-24: grade-5 recruit petty officers never get the prepared qualification
- Verdict: CONFIRMED as a fact; probably NOT worth fixing
- Evidence: `ShowCrewPage` :4251-4259 and :4288-4296 (v1.3 :4158, :4195): `float fb = (float)(8.5 * BK_RND()); f[i].m_24 = (int)BK_RND();
  if (f[i].m_24) { m_18 = (int)fb; ... }` with `BK_RND() = Random32() * 2^-32` in [0, 1): always 0. The other
  petty officer grades get `m_24 = 0` explicitly (:4305, :4360); only officers get qualifications (:4166, :4181).
- Corrected severity: none in play (dead code, two wasted random draws)
- Category: B if changed
- Intended design: plausibly a deliberate switch-off (the multiplier removed, the code left). Every player knows
  recruit petty officers come unqualified and are qualified with the tokens earned on patrol; a fix would change the
  balance and has no known intended probability.
- Proposed fix: none. If wanted: a B switch with default 0 and a user-chosen chance.
- Confidence: high for the fact.

### A3-G1-25: DropCrew adds the fatigue step of the source category
- Verdict: CONFIRMED-DIFFERENT (the stock step is 0.01, not 0.001)
- Evidence: `DropCrew` :7254-7255 (v1.3 :7089) `if (*srcCat != -1) { AddFatigue(dst, *srcCat); ...`; the other movers pass the
  target and skip the quarters (:1933, :5718-5719, :5750-5751, :5832-5833). `AddFatigue` :1705-1712 adds
  `g_56ef10[j].v[0]` = [FATIGUE_COEF] RegularFactor<j>0. Stock Basic.cfg:1084-1139: 0.01 for categories 0-5 and 8-11,
  no key for 6 and 7 (0). Callers: double-click paths :9047 and :9102 only.
- Corrected severity: cosmetic-level gameplay nit (0.01 of a 0.5 / 0.6 fatigue range, wrong direction on double-click moves)
- Category: B
- Intended design: inconsistent with five siblings; not intended, but nobody can notice it.
- Proposed fix: `if (cat != 6 && cat != 7) AddFatigue(dst, cat)` under an existing barracks B switch; or leave.
  Suggested default 1 if done at all.
- Confidence: high.

### A3-G1-26: dragging a pool recruit hides name line `row - m_1330[1]`
- Verdict: CONFIRMED (cosmetic)
- Evidence: Message :7953-7956 `if (k - m_1330[1] >= 0 && k - m_1330[1] < 3) { m_5e0[k - m_1330[1]]->m_state = 0; m_5ec[...]->m_state = 0; }`
  where k is the visible row; `UpdateSlider` :1282-1287 / :1297-1302 fills line i with entry `m_1330[list] + i`, i.e.
  line i belongs to row i. A scroll origin is subtracted from a row index, and always list 1's.
- Corrected severity: cosmetic (wrong or no name line hidden during the drag when the list is scrolled)
- Category: B (display); could go under FixBarracksDisplay
- Intended design: slip.
- Proposed fix: `if (k < 3) { m_5e0[k]..., m_5ec[k]... }` when FixBarracksDisplay is on. Default 1.
- Confidence: medium-high. Not checked: why only three name lines exist for twelve rows (layout in menu_1024_768.ini not read).

### A3-G1-27: the "was wounded" flag is wiped the second time the port barracks page is shown
- Verdict: CONFIRMED (by reading)
- Evidence: `ResetCrewState` :9763-9764 (v1.3 :9576) `crew[i].m_5c = crew[i].kind == 1; crew[i].kind = 0;` for every living man,
  with no "already done" guard. Callers: `ResetAlpha` :10947 (port branch, unconditional; ResetAlpha runs on every
  showing: `MenuPage::Back` menucontrols.cpp:1071, and the "Awards" button :9503-9516 calls it directly) and
  PageCampaign.cpp:249. Other m_5c writers: CareerUtils.cpp:699 / :735 (true while kind == 1, at patrol end) and
  InitCrewCounts :9827 / :9835 (false when the mission page is active). Consumer: medal drop :8183
  `} else if (k != 6 || g_Crew[idx].m_5c) {` else message 0x6e0 (en_menu 1760 "Crewman not wounded during last patrol").
  So the second ResetCrewState after a patrol computes m_5c from the kind the first one cleared: false for everyone.
- Corrected severity: wrong behaviour (the wounded badge can only be awarded during the first showing of the page
  after a patrol; opening the barracks and then pressing "Awards" is already the second)
- Category: B
- Intended design: no. I believe "not wounded during last patrol" for a man who was wounded is a complaint players
  have had, but I have no source for that here.
- Proposed fix: `crew[i].m_5c = crew[i].m_5c || crew[i].kind == 1` when the fix is on (m_5c is cleared at the next
  mission start by InitCrewCounts, so it does not leak into the next patrol). New B switch or FixMedalHighlight's
  family. Suggested default 1.
- Confidence: high for the path. Not checked: whether m_5c / kind are written to the crew career file (a save and
  reload in port between the two showings); the exact page flow of a real patrol end.

### A3-G1-28: a holder of crew medal 4 can never receive the wounded badge
- Verdict: CONFIRMED
- Evidence: medal drop :8135-8136 (v1.3 :7970) `&& g_Crew[idx].list[k + 4] != k && g_Crew[idx].list[k + 6] != k + 2)` and the
  refusal :8217 `else if (list[k + 4] == k || list[k + 6] == k + 2)` -> 0x6e4 (en_menu 1764 "Already have the medal").
  Writers: :8150 `list[k + 4] = k` (k <= 3), :8187 `list[k + 6] = k + 2` (k >= 4). For k = 6 the first half reads
  `list[10] != 6`, and list[10] == 6 is exactly medal k = 4 (the one that adds the hit-point bonus, :8199). The other
  cross terms cannot hit (list[8] / list[9] are never written; list[6] == 2 / list[7] == 3 imply the lower medal).
  Eligibility counting (CareerUtils.cpp:653 `list[4 + idx] == idx`, idx 8) uses the right slot, so the man is counted
  and highlighted, then refused.
- Corrected severity: wrong behaviour (award impossible for such a man)
- Category: B
- Intended design: no.
- Proposed fix: with the fix on, test only the medal's own slot in both places:
  `(k <= 3 ? list[k + 4] != k : list[k + 6] != k + 2)`. Suggested default 1.
- Confidence: high. Not checked: which medal name medal 4 has in the UI (the report says front clasp).

### A3-G1-29: double click with the bridge selected tests the slot index as a category
- Verdict: CONFIRMED for the wrong variable; the intended rule is inferred
- Evidence: Message case 0xaaaa001f, crew arm (k = a - 0x27700001, slot 0..107) :9068-9077:
  `if (m_261c == 0) { if (k == 9) { if (CountCategory(k) > 1) break; } else if (k == 10) { if (CountCategory(k) > 1) break; }
  else if (CountCategory(9) != 0 || CountCategory(10) != 0) break; }`. The category version (k = source category)
  :8851-8863: `if (k == 9) { if (CountCategory(10) > 1) break; } else { n9 = CountCategory(9); if (k == 10) { if (n9 > 1) break; }
  else if (n9 != 0 || CountCategory(10) != 0) break; }`. In the crew arm slots 9 / 10 are records 22 / 23 (two flak
  men), and they are tested against their own gun's count instead of the other gun's.
- Corrected severity: wrong behaviour (silent no-op: nobody can be double-clicked to the bridge while a gun is
  manned, gun crews included, except two fixed slots)
- Category: B
- Intended design: the rule itself (bridge manning limited while guns are manned) looks intended; applying it to a
  slot number is not.
- Proposed fix: with the fix on use the man's category (`GetCategoryUsed(k, ..)` result / the range k + 13 lies in)
  and the category version's tests. Suggested default 1; low value.
- Confidence: medium-high. Not checked: that the drag path has no such rule (report's claim).

### A3-G1-30: promotion to officer leaves the promotion mark on the new officer
- Verdict: CONFIRMED (cosmetic)
- Evidence: :8268-8282 `SCrewRec* d = &g_Crew[s]; *d = *r; ... r->id = -1; ... r->m_d0 = false;` - the copy d keeps
  m_d0 == true; the other two promotion arms clear the promoted man's flag (:8311, :8342). `ResetCrewStats` (:2525-2531)
  does not touch m_d0, and `MarkPromotions` (CareerUtils.cpp:304-345) only ever sets it, so the stale flag stays
  until he is promoted again. Reader: PB_HIGHLIGHT :7687 (`m_d0 && m_1354 == 0`, no experience test), :1737, :2996.
- Corrected severity: cosmetic (the new officer keeps the "can be promoted" frame; a token dropped on him is refused
  by the experience test)
- Category: A/B borderline (display only); fits FixPromotedOfficerPost (SH3A-56, same block)
- Intended design: slip (the flag of the vacated record is cleared instead).
- Proposed fix: `d->m_d0 = false` inside the existing `STAB_FIX(FixPromotedOfficerPost)` block. Default 1.
- Confidence: high for the flag. Not checked: whether m_d0 is saved with the crew file.

### A3-G1-31: drag-and-drop swaps store the target's category in the source record's id
- Verdict: CONFIRMED (value); no visible effect found
- Evidence: crew swap :8695-8699 `*sp = *dr; int nid = dr->id != -1 ? dst : -1; *dr = tmp; g_Crew[k + 13].id = nid; dr->id = dst;`
  (sp = &g_Crew[k + 13], dst = target category, srcCat known at :8640). Officer swap :8473-8478
  `*pd = *pk; pd->id = md; if (!empty) { *pk = tmp; ...` (tmp.id is the target post's category). `SwapCrew` :2024-2034
  keeps each slot's own category. id is saved as `NrComp` (gameinfo.cpp:1042 / :1198, read :957 / :4737); its only
  value reader in the exe is `RefreshCrew` :3543-3555 (figure detach by id 0 / 1 / 2 / 9 / 10).
- Corrected severity: latent / none (a wrong NrComp in the crew file; a killed man's figure detach may be skipped)
- Category: A
- Intended design: slip.
- Proposed fix: under StabOn store `srcCat` (crew) and `MapRankIndex(k)` (officer) for the man who comes back. Does
  not change the file format, only the value. Master switch.
- Confidence: medium. Not checked: Game.cpp's own removal of kind-2 figures (the report's reason for "nothing seen");
  whether external tools read NrComp.

### A3-G1-32: station check-box widths uninitialised for a text language other than 0..2
- Verdict: CONFIRMED (code); trigger only by a hand-edited main.cfg
- Evidence: `SetCampaignMode` :10471-10485 (v1.3 :10284-10290) `float widths[11]; switch (GetLanguage(0)) { case 0: ... case 1: ... case 2: ... }`
  (no default), used at :10522 `m_20ac[i]->MoveTo(x + 23.0f, ..., widths[i], 38.0f, 0.0f)`. `SetLanguage(0, lang)`
  stores main.cfg [SETTINGS] TextsLanguage unclamped (Utils/Language.cpp:91-93, Game.cpp:246-247), while
  `GetLanguageStr` maps anything outside 0..2 to "en" (Language.cpp:35-39), so such a value loads en_menu.txt and
  otherwise works. Stock: en_menu.txt and de_menu.txt, Localization.cfg lists languages 0 and 1; code table "en", "de", "fr".
- Corrected severity: latent (stock and localised releases use 0..2; needs TextsLanguage < 0 or > 2 in main.cfg)
- Category: A
- Intended design: missing default.
- Proposed fix: `default:` = the `a[]` set (what "en" gets) under StabOn, or initialise widths from a[] first. Master switch.
- Confidence: high for the code. Not checked: the settings page (whether it can ever store a value above 2).

### A3-G1-33: the repair hammer's slow-swing test can never be true
- Verdict: CONFIRMED (dead branch), not worth a fix
- Evidence: `Action` :11238-11241 `if (PB_AT(float, 0x2c34) >= 0.25f && PB_AT(float, 0x2c34) <= 0.0f) ... += dt * 0.6667f; else ... += dt * 2.5f;`
- Corrected severity: cosmetic / none (the hammer always swings at one speed; that is the look players know)
- Category: B if changed
- Intended design: a slip, but which range was meant is unknown.
- Proposed fix: none.
- Confidence: high.

### A3-G1-34: UpdateCrew carries maxZ of the previous zone into a zone without children
- Verdict: CONFIRMED for the code; the trigger is UNSETTLED (data)
- Evidence: `UpdateCrew` :9969 `float maxZ = 0.0f;` outside the zone loop; :10048-10049 `if (z->m_zone->m_nChildren) { maxZ = 0.0f; ...`;
  :10124-10125 `if (maxZ < z->m_zone->m_damage && z->m_zone->m_damage < 0.99f) maxZ = z->m_zone->m_damage;`; display
  :10131-10157 (`if (g_541c6c != -1 && g_541c6c == c9) { if (maxZ > 0.0f) {...repair picture...} else {... MenuStr(0x29) ...}`,
  en_menu 41 "No damage to repair").
- Corrected severity: cosmetic (the damage-control line of an undamaged childless compartment shows "repairing")
- Category: A/B borderline (display)
- Intended design: slip (the reset belongs in front of the `if`).
- What would settle the trigger: which compartment zones (types 24, 25, 29-32, 36, 37, 42-44) have no child zones in
  the stock NSS_Uboat*.zon / .dat files and the order of g_FullSelNodes. The quarters (types 24 / 25) are the likely
  candidates (no equipment listed for Comp6 / Comp7 in Basic.cfg), but I did not parse the files.
- Proposed fix: reset `maxZ = 0.0f` at the top of each zone pass under StabOn (or FixBarracksDisplay). Default 1.
- Confidence: high for the code, low for how often it shows.

---

## Corrections to the report
- G1-25: stock RegularFactor is 0.01, not 0.001.
- G1-17: settled with stock Basic.cfg (TorpedoHit=0.05 in all nine sections) and the original exe's string table;
  add the m_2624 load/reset caveat to any fix.
- G1-18: stock has 3 (OFF) and 5 (POS) pairs.
- G1-32: the trigger is a hand-edited TextsLanguage only; "other localised releases" is not supported by the code
  (three language codes) or the stock data.
- G1-24 and G1-33: true as facts, but I recommend no fix.

---

## 4.4 audit3 verification: A3-G1-35 .. A3-G1-46 (+ leads of the U-boat / torpedo / layout slice)

Method: source at HEAD (SH3-Premodernization) read for every finding, v1.3 text compared (`git show v1.3:...`, the
STAB_ORIG arms at HEAD are the v1.3 statements). No disassembly was used: sh3.exe at v1.3 is byte-identical, and no
finding here hinges on a STUB function (FillGunLists is the only STUB nearby and is not involved). Stock data read from
`E:\SteamLibrary\steamapps\common\Silent Hunter 3\data`. Nothing was run. Paths below are relative to
`E:\SH3\src\silenthunter_root\silenthunter3\src\`.

None of the twelve findings is already fixed at HEAD (the STAB lines in the cited functions cover other entries:
UI-12, SH3B-26/28/30/31/34, GA-02, GA-15).

---

### A3-G1-35: shown coating price is not the charged price (indices swapped)

- Verdict: CONFIRMED (and it triggers with the stock data).
- Evidence:
  - HEAD `SH3/Pages/PageUboat.cpp:1202` (v1.3 :1189), `ShowEquipInfo(group, i)`:
    `sprintf(m_aac, fmt, GIU()->m_special[i].m_renown[group])`
  - HEAD `:1413` (v1.3 :1390), `InstallEquip`: `float* cost = &GIU()->m_special[g].m_renown[sel];`
  - Loader `game/gameinfo.cpp:4510`: `m_special[cnt].m_renown[i]` = `[SPECIAL<cnt>] Renown<i>`, so (group, item) is the
    right order and the display is the wrong one.
  - Stock `data\Cfg\Basic.cfg` 4301-4338: `[SPECIAL0]` Renown0=1000 (Alberich, 1941-08), Renown1=2000
    (AlberichImproved, 1944-02); `[SPECIAL1]` Renown0=1500 (Tarnmatte, 1944-01).
  - Result with stock data: Alberich improved (group 0, row 1) shows `m_special[1].m_renown[0]` = 1500, costs 2000;
    Tarnmatte (group 1, row 0) shows `m_special[0].m_renown[1]` = 2000, costs 1500. Alberich (0,0) is right.
- Corrected severity: wrong behaviour (visible), from January 1944 on only (not "from August 1941": until then only
  item (0,0) exists).
- Category: B by the rule (the shown number changes); the charge is untouched.
- Intended design: no. The charge follows the cfg, the text does not.
- Proposed fix: in ShowEquipInfo print `m_special[group].m_renown[i]` (STAB_FIX_SEL on a switch such as
  `CoatingPriceShown`). Suggested default: on. Do not touch the charge.
- Confidence: high. Not checked: nothing.

### A3-G1-36: torpedo stock is drawn again every time the torpedo tab is opened

- Verdict: CONFIRMED.
- Evidence:
  - HEAD `PageUboat.cpp:2892-2894` (Message, tab 3): `FillTorpedoStock(); FillItemList();`
  - `FillTorpedoStock` (:1838-1859): `m_items.Clear();` then per type
    `n = (int)RandomRange(m_t[0][t], m_t[1][t])`, types with n == 0 left out. Also called from InitBoat (:2510).
  - The counts live only in `m_items` (decremented in LoadTorpedo :1483); no career field or file holds them.
  - Stock `data\Cfg\Flotilla.cfg`: every pair is a real range, e.g. `T1_030=0 / T1_031=5`, `T5_040=0 / T5_041=5`,
    `T6_040=1 / T6_041=3` (422 `T<n>_` lines), so the redraw is visible and a type drawn at 0 can appear on the next click.
- Corrected severity: wrong behaviour (visible); the supply limit does not limit.
- Category: B.
- Intended design: a random stock per base visit looks intended; redrawing per tab click does not (the decrement code
  would be pointless). Players can use it to get rare torpedoes. Not checked whether the community knows it as an exploit.
- Proposed fix: draw once per stay in base. Minimal: a page member "stock drawn for (career, patrol number, start
  date)"; tab 3 calls FillTorpedoStock only when that key changed, otherwise only FillItemList (after `m_list` was
  cleared by the tab switch). InitBoat keeps its call and sets the key. The stock is then still redrawn after a game
  restart (not saved; saving it would be a career-file change, forbidden by WRITING_FIXES rule 1). Switch e.g.
  `TorpedoStockPerVisit`, suggested default on.
- Confidence: high (reading). Not checked: whether AdvanceCareerDays (date moves on each purchase) should count as a
  new draw; I would key on patrol number only.

### A3-G1-37: stock lines share text buffers by two keys (row vs torpedo type)

- Verdict: CONFIRMED (stock data triggers it).
- Evidence:
  - `FillItemList` HEAD :1822-1829: `sprintf(m_itemLines[i], ...); m_list->AddItem(m_itemLines[i]);` (i = row).
  - `LoadTorpedo` HEAD :1485-1486: `sprintf(m_itemLines[e->m_str], ...); m_list->InsertItem(m_itemLines[e->m_str], sel);`
    (index = torpedo type); same at :1498-1499 and :1503-1504.
  - `m_list` = control 0x700000a (:193); stock `data\Menu\menu_1024_768.ini` `[G07 I42]` ItemID=0x700000A,
    `AllocationType=0`; `MenuListBox::AddItem/InsertItem/SetItem` case 0 store the pointer
    (`menubase/menucontrols.cpp:2767, 2792, 2826`).
  - Type == table index in stock (`[TORPEDO_TYPE<n>] Idx=<n>`, Basic.cfg 3504-3578).
  - Stock trigger: T III in service 1942-06, T I FaT 1942-10 (Basic.cfg), and the 1942 table has
    `T1_030=0..5`, `T3_030=0..5`. June to September 1942 the rows are T I / T II / T III = buffers 0 / 1 / 2 for
    types 0 / 2 / 3. Loading a T II writes "T II n-1" into buffer 2, which row 2 (T III) points to. Later years: any
    type drawn at 0 (T1, T3, T4, T5 have a minimum of 0) makes the same gap.
- Corrected severity: wrong behaviour (visible): wrong label; `m_items` stays right, so the mislabelled row buys and
  charges the other type.
- Category: A in substance (text only, nothing a player relies on); B if the rule "anything visible" is applied strictly.
- Intended design: no.
- Proposed fix: index the buffer by type everywhere: in FillItemList use `m_itemLines[e->m_str]` (types 0..9, buffer
  has 16 rows). Under STAB_SEL; default on.
- Confidence: high. Not checked: nothing run.

### A3-G1-38: purchases made before the first patrol are reset when the career is loaded again

- Verdict: CONFIRMED-DIFFERENT. The mechanism is as reported, but the game announces it: the loss of pre-patrol
  changes is a limitation the developers knew and warn about. What is left as a defect is that the renown stays spent.
- Evidence:
  - `InitBoat` HEAD `PageUboat.cpp:2506-2516`: `if (GIU()->m_curPatrol <= 0) { UpdateBoatType(false); ResetCrewSlots();
    ResetEquipDefaults(); ResetGuns(); }`. ResetCrewSlots writes `m_upgrades[0..7]` from the year's default row
    (:662-720), ResetEquipDefaults `m_1d9eb8[0..3]` (= m_upgrades[10], [11] and the two fields after, :628-640),
    ResetGuns `m_equip[1..6]`.
  - Save: `SaveCareer` (`SH3/Pages/CareerUtils.cpp:1111-1199`, called from `CPageUboat::Refresh` :986 and
    `CPageCareerMenu::Refresh`) stores record `m_curPatrol` (0): guns, `m_upgrades[0..11]`, `RECS.m_renown` and
    `PATS(patrol).m_renown = g_PlayerRenown` into Careers_0.cfg / Patrols_0.cfg.
  - Load: `PageCareerNew.cpp:104-105` (continue): `LoadCareer(m_curPatrol, saves > 0 ? 3 : 1); InitBoat();`.
    `CGameInfo::LoadCareer` (`game/gameinfo.cpp:2306-2319`) restores `m_guns`, `m_upgrades[0..11]`; renown comes from
    `DeltaRenown` (:2275-2276, the reduced value; the `mode != 1` arm at :2325 also takes `m_patrols[0].m_renown`).
    InitBoat then overwrites the equipment. Same order at `PageLoadCareer.cpp:651-652`.
  - The warning: `CPageCareerMenu::Refresh` (`PageCareerMenu.cpp:193-194`):
    `if ((m_prevPage == 0x3000000 || m_prevPage == 0x63000000) && CareerC()->m_curPatrol == 0 && Ask(string 0x7b5) == 1) return;`
    Stock `data\Menu\en_menu.txt` line 1284: `1973=Must start a patrol for saving your changes. You want to quit?`
  - Stock start renown: `PlayerStartRenown=500` in all 28 entries of Flotilla.cfg; items at 0..500 exist
    (EQUIP0 Renown0=500, EQUIP1 Renown0=0, EQUIP4 250, EQUIP5 100), so the case is reachable.
- Corrected severity: wrong behaviour (visible), limited to the stay before patrol 1, and announced. The unannounced
  part: the renown paid is not given back.
- Category: B.
- Intended design: the reset on reload is a known limitation with its own message, i.e. accepted by the developers
  (probably a shortcut: InitBoat is also the new-career initialiser). Keeping the reduced renown is not plausible as
  intent.
- Proposed fix (two options, user decision):
  1. Keep purchases: run the four resets only on the new-career path (`PageCareerMain.cpp:357`), e.g.
     `InitBoat(bool fresh = false)` or a flag set there; the load paths then keep what LoadCareer restored (LoadCareer
     already rebuilds m_compCrew for every record, so no reset is needed). The message 1973 becomes untrue but
     harmless. Note WRITING_FIXES rule 1 ("nor make an old save load differently"): the file is unchanged, but a
     record-0 save now loads with its stored equipment instead of the defaults; needs the user's yes.
  2. Keep the reset, give the renown back: on the load paths with `m_curPatrol == 0` set g_PlayerRenown to the
     flotilla's start renown before InitBoat. Smaller, but crew bought with renown would then be free unless the crew
     is reset too (not traced). Option 1 is cleaner.
  Switch e.g. `KeepPrePatrolPurchases`, suggested default on (option 1).
- Confidence: high for the code path and the message; not run. Not checked: when `m_prevPage` has the two values
  (i.e. on which exits the question appears); whether crew changes survive the same reload; the `patrol - 1` index
  at PageCareerNew.cpp:112 when `m_curPatrol == 0` and Patrols_0.cfg has no `PATROL 000` section (looks like a
  `m_careers[career][-1]` read; outside my range, not followed).

### A3-G1-39: the torpedo loadout arranged and paid for in port is not restored

- Verdict: CONFIRMED-DIFFERENT. The loss is real, but the report's claim "the values are already in the file, a fix
  needs no format change" is wrong: the in-port arrangement is never written to the career arrays or the file.
- Evidence:
  - The loadout is page state: `m_28[39]` and the slot controls. `UpdateRoom` (HEAD `PageTorpedo.cpp:151-176`)
    rebuilds it from `g_subAmmoCfg` defaults when `m_8c8 != i` or the year index changed, else returns.
  - `m_8c8 = -1`: constructor (:105), `OnClose` (:139; `CGame::LeaveGame` calls OnClose on every page,
    `Game.cpp:499-501`), `ResetDrag` (:130, from `PageMuseum.cpp:75`), new career (`PageCareerMain.cpp:355`).
  - Writers of `CCareer::m_foreTube / m_aftTubes / m_foreRes* / m_aftRes*` in the whole tree: UpdateRoom (defaults,
    :228-310), InitRoom (patrol start, :511-573), LoadCareer and Serialize. Port edits do not write them:
    `CPageUboat::LoadTorpedo` (:1468-1481) and the drop handlers write only the controls and `m_28` / the page arrays.
    So `SaveCareer` in port (CareerUtils.cpp:1174-1195) stores the defaults UpdateRoom wrote, or the previous
    patrol's start loadout if the page was not rebuilt since.
  - No reader copies the career arrays into the page (grep over the source root: only CareerUtils.cpp writers,
    gameinfo.cpp load/save/Serialize).
  - Renown: charged in LoadTorpedo :1482, saved by SaveCareer.
- Corrected severity: data loss of a purchase (visible): after a program restart, a museum visit, or a year change
  caused by AdvanceCareerDays, the room shows the default loadout and the renown stays spent. Within one session
  without those events the arrangement survives (even across a main-menu round trip).
- Category: B, and it needs a save decision.
- Intended design: the default loadout after every patrol is normal SH3 behaviour and must stay. Losing a paid
  arrangement on restart is not intended (the keys `ForeTube%d` ... exist for it but are fed the wrong data).
- Proposed fix (not minimal; report as "needs a save-format decision"):
  1. mirror `m_28` into the career arrays whenever the port loadout changes (LoadTorpedo, the drop handlers), so
     SaveCareer writes the real arrangement;
  2. in UpdateRoom, when rebuilding after a career load in base, take the career arrays instead of the defaults if
     the counts match the boat;
  3. a way to tell "arrangement made in port" from "previous patrol's start loadout" in old records, otherwise an old
     save hands back last patrol's paid torpedoes for free. That needs a new key in the career record
     (WRITING_FIXES rule 1) or restoring only within records written by a fixed build.
  A3-G1-43 and SH3B-36 must be fixed first. Suggested default: off until the save question is decided.
- Confidence: high for the mechanism (every writer and reader grepped); not run. Not checked: the in-mission save
  path (Serialize) in detail; multiplayer.

### A3-G1-40: after a drag and drop in port the frame / info show another slot than a purchase loads

- Verdict: CONFIRMED.
- Evidence:
  - HEAD `PageTorpedo.cpp:1740-1743` (end of case 0xaaaa001d):
    `ShowInfo(m_258[m_6f8], m_2f4[m_6fc], m_2f4[m_6fc]->m_current);` with `m_6f8` = index inside its own group and
    `m_6fc` = group 0..2 (set at :1170-1213). Frame array `m_258` and control array `m_2f4` are the fore room's,
    whatever the group; the control index is the group number.
  - `m_704 / m_708` are set only in case 0xaaaa0004 (:1750-1766). `MenuStatBmpArray::Action`
    (`menubase/menucontrols.cpp:1250-1257`) sends 0xaaaa0004 after 0xaaaa001d only `if (IsMouseOver(this))`; the
    dragged control has been moved home by then, so after a real drag no click follows and the selection stays.
  - Consumer: `CPageUboat::LoadTorpedo` uses `TORP()->m_sel / m_group` (= m_704 / m_708).
- Corrected severity: wrong behaviour (visible), minor: wrong frame and description after a drop; a purchase made
  without clicking a slot again goes to the previously selected slot. ShowInfo returns early when
  `m_2f4[group]->m_current >= 11`, then nothing is shown at all.
- Category: B (display and selection), small.
- Intended design: no; the source comment already calls it a slip.
- Proposed fix: after a drop in port use the dragged control's own group: frames `m_228 / m_258 / m_2b4`, controls
  `m_2c4 / m_2f4 / m_350`, index `m_6f8`, and set `m_704 = m_6f8; m_708 = m_6fc` (guard `m_6f8 >= 0`, GA-16).
  Switch e.g. `PortDropSelection`, suggested default on.
- Confidence: high for the code; the exact message order on a tiny drag (press and release on the spot) was read,
  not run.

### A3-G1-41: highlighted row of a coating list is taken from the emblem index

- Verdict: CONFIRMED, narrower than it reads.
- Evidence: HEAD `PageUboat.cpp:3436-3438` (v1.3 :3390):
  `m_list2->SetSelection(sel == 2 && GIU()->m_1d9eb8[2] >= m_be4[2].m_count ? -1 : GIU()->m_1d9eb8[2]);`
  `if (GIU()->m_1d9eb8[sel] < 0) m_list2->m_sel = -1;`
  `MenuListBox::Clear` leaves `m_sel = 0`; `SetSelection` ignores an index out of range (menucontrols.cpp:3035).
  For sel 0 / 1 the installed item is a string id (1303..1305, InstallEquip :1420), so the row is 0, or the emblem's
  row when that is in range.
- Stock effect: group 1 has one item (always right). Group 0 is wrong only from 1944-02 (two rows): Alberich
  improved installed shows row 0 (Alberich) highlighted and described; or Alberich installed with emblem row 1 chosen
  shows row 1. Not installed (< 0) is handled correctly by the second line.
- Corrected severity: cosmetic (highlight and description; the "already installed" test is right).
- Category: B (display) / could pass as A.
- Intended design: no.
- Proposed fix: for sel < 2 select the row whose `m_be4[sel].GetAt(j)->m_type == m_1d9eb8[sel]`; keep the emblem
  arm. Default on.
- Confidence: high.

### A3-G1-42: snorkel picture looked up under keys the file does not have

- Verdict: CONFIRMED for the lookup (stock data); CONFIRMED-DIFFERENT on one detail: `m_equipCfg[7]` is not "space
  behind the table" in a harmful sense.
- Evidence:
  - HEAD `PageUboat.cpp:416-434`: `k = m_upgrades[7] - EQFIRST(GIU(), 3)` (`EQFIRST(c, g)` =
    `m_equipCfg[4 + g].m_nameIdx[0]`, :332), keys `"Pos%d"`, `"Mat%d %d"`, `"Crop%d %d"` in `[Snorkel]` of
    `data/menu/cfg/game/damage_<family>.cfg`.
  - Stock `data\Menu\cfg\game\damage_0..3.cfg` `[Snorkel]`: `Pos=554,628,15,22`, `Materials=1`,
    `Mat 0=data/menu/data/damage/coning.tga`, `Crop 0=...`: no number in any key. A `%d` key can never match, whatever
    k is. `sscanf("")` leaves `pos[4]` unset, `file` is "", the control gets `MoveTo(garbage)` and `m_state = 1`.
  - `m_equipCfg[7]`: sizeof(SEquipCfg) = 0x3708; 0x2029b0 + 7 * 0x3708 = 0x21aae8, and the gap up to `m_special`
    (0x225000) is exactly 3 * 0x3708, so the original array has 10 slots and [7] is an unloaded slot of it (the loader
    reads 7 groups, `game/gameinfo.cpp:4453`). In-object read of a never-written value; no memory fault.
- Corrected severity: cosmetic (the snorkel never appears on the boat drawing) plus a move to an undefined rectangle
  of a control without bitmap.
- Category: A for the uninitialised rectangle; B for making the picture appear.
- Intended design: unfinished feature. Caution: the stock `Pos` is the same 554,628 in all four family files although
  the drawings differ, and the section belongs to the damage page's cfg; the coordinates may not fit the U-boat page.
- Proposed fix: A part: initialise `pos` and leave `m_aa8` hidden when the key is missing (also for the sibling
  branches i == 4, 5). B part (read `Pos` / `Mat 0` / `Crop 0`): only after someone has looked at the result in game;
  suggested default off until then.
- Confidence: high for the lookup failure; not checked: what `SetBitmapChecked` does with an empty name, and where
  the picture would land.

### A3-G1-43: InitRoom stores the aft tubes at the overall tube number

- Verdict: CONFIRMED.
- Evidence: HEAD `PageTorpedo.cpp:573` (in the `else` arm of the tube loop, `i` = overall tube number):
  `g_pGame->m_sim->m_career->m_aftTubes[i] = m_28[35 + aft];`
  `SH3/GameShared.h:372-374`: `int m_foreTube[10]; int m_aftTubes[2]; int m_foreResIntern[17];`. With 4 fore tubes
  the write is `m_aftTubes[4]` = `m_foreResIntern[2]` (and [3] for a second aft tube), after the fore-room loop of the
  same function (:511) filled those entries correctly. The UpdateRoom sibling (:296) uses the right index.
- Corrected severity: corruption of two career-record values (`ForeResIntern2/3`, `AftTubes0/1` in Careers.cfg and
  the in-mission save), latent: nothing reads them back into play (see G1-39).
- Category: A.
- Intended design: no.
- Proposed fix: `m_aftTubes[STAB_SEL(aft, i)]`. It changes two values written to the career file (their content, not
  the format); say so in FIX_STATUS. Required before any G1-39 fix.
- Confidence: high. Not checked: external tools that read those keys.

### A3-G1-44: ScanEmblems never closes its file search

- Verdict: CONFIRMED.
- Evidence: HEAD `PageUboat.cpp:1146-1161`: `long h = _findfirst(...); if (h == -1) { _findclose(h); return; }
  do { ... } while (_findnext(h, &fd) == 0);` and no `_findclose(h)` after the loop. Caller FillEquipList (:2026,
  :2029) on every tab-5 fill; the search runs only with `g_playerExperience >= m_secondRankRenown`.
- Corrected severity: leak (one find handle per tab click); no visible effect.
- Category: A.
- Proposed fix: `STAB_DO(_findclose(h))` after the loop. (The `_findclose(-1)` and the early return that skips the
  flotilla emblem are SH3B-34's.)
- Confidence: high.

### A3-G1-45: equipment leader lines: `NbPct` unbounded, last point reads the next row

- Verdict: CONFIRMED, latent with stock data.
- Evidence: HEAD `PageUboat.cpp:1024-1029`: `for (j = 0; j < n; j++) ... sscanf(v, "%g,%g", &m_pctA[i][j], &m_pctB[i][j]);`
  with `float m_pctA[8][5]; float m_pctB[8][5]; char m_9fc[0x64];` (PageUboat.h:220-222); DrawSlots :1045/1055/1065
  `if (m_pctA[i][j + 1] < 0)` for j up to 4.
  Stock `data\Menu\cfg\menu\equip_0..3.cfg`: `NbPct=2` (16 times) and `NbPct=3` (16 times); never 5 or more.
- Corrected severity: latent (mod data only): missing end marker at 5 points, overwritten neighbours from 6.
- Category: A.
- Proposed fix: clamp n to 5 in LoadEquipCfg; in DrawSlots test `j == 4 || m_pctA[i][j + 1] < 0`.
- Confidence: high.

### A3-G1-46: the HUD clock shifts the hour to local time but not the date

- Verdict: CONFIRMED as code; whether it is a bug is a judgement.
- Evidence: HEAD `PageLayout.cpp:942-953`: `hour += (int)ceil((float)(x * 5.555555555555555e-07) - 0.5f);` wrapped
  into 0..23, then `FormatDate(t->wDay, t->wMonth, t->wYear, m_5cc);` with the unshifted date.
- Corrected severity: cosmetic: the date is a day off for |offset| hours per day (3 hours at 45 W).
- Category: B (display).
- Intended design: unclear. The local hour is deliberate; leaving the date on the game clock may be an oversight or
  a simplification. The log and the save names use the game date, so a fixed HUD date would differ from them near
  midnight.
- Proposed fix (if wanted): carry the wrap into the date (day +/- 1 with month and year carry) before FormatDate.
  Suggested default: off, or leave it; low value.
- Confidence: high for the code. Not checked: where world x = 0 lies (Greenwich assumed), FormatDate's handling.

---

## Leads of the slice ("not counted")

### Lead: PageTDC.cpp:169 LoadSalvos writes at index -2 for an empty caption

- Verdict: CONFIRMED, harmless.
- Evidence: HEAD `SH3/Pages/PageTDC.cpp:169`: `m_salvo[i - 1][strlen(m_salvo[i - 1]) - 2] = 0;` with
  `char m_174; char m_salvo[8][0x20];` at +0x175 after `int m_auto` (+0x170) (PageTDC.h:32-34).
  Stock `data\Submarine\*\*.cfg` `[Salvo]`: all eight boats have the section; II A / II D have keys 1..4, VII B / VII C
  1..7, the IX boats and the XXI 1..8. So in stock the missing keys are always i >= 5: the byte written is
  `m_salvo[i - 2][0x1e]`, behind that row's text (the length test keeps a caption at 0x1d characters after the cut).
  i == 1 missing (a boat without the section) would clear the top byte of `m_auto`, which is 0 or 1.
- Severity: none / latent. Category A. Fix: `if (strlen(...) >= 2)` around the cut. Worth one line in a fix round, not
  a finding of its own.

### Lead: MenuUtils.cpp:328 ParseIntList does not step over a sign

- Verdict: CONFIRMED as code, hand-edited data only.
- Evidence: HEAD `SH3/Pages/MenuUtils.cpp:328-337`: `*value = atoi(*p); while (isdigit(**p) || isspace(**p)) (*p)++;
  if (**p == ',') (*p)++; return **p ? *p : NULL;`. On "+2" or "-1" atoi returns non-zero and the pointer does not
  move; the only caller (`PageTDC.cpp:158-167`) loops while `list` is non-null and `tube != 0`: endless loop when the
  TDC page loads the boat (for "-1" also `1 << -2`). Other junk ("1;2") ends the loop (atoi gives 0).
  Stock `[Salvo]` values are digits and commas only (all 8 files listed); a grep of the GWX copies for other
  characters found none.
- Severity: hang, mod / hand-edited data only. Category A. Fix: in ParseIntList step over one leading '+' / '-'
  before the digit loop, and in LoadSalvos stop when the pointer did not advance or `tube` is outside 1..10.

### Seen on the way (outside the range, not verified further)

- `PageCareerNew.cpp:92, 112-120`: "continue" with `m_curPatrol == 0` and a Patrols_0.cfg without `PATROL 000` uses
  `m_careers[career][patrol - 1]` and `SetDatesForCareer(patrol - 1, 0)` with patrol - 1 == -1. Whether that state can
  exist (SaveCareer writes the section on the first exit from the office) was not traced.
- G1-39 side effect: because the page keeps `m_28` while `m_8c8` and the year are unchanged, loading another career
  with the same boat and year in the same session shows the previous career's arrangement.

---

## 4.5 Verification of A3-G2-01 .. A3-G2-25 (game_other.md)

Read-only. Paths relative to `src/silenthunter_root/silenthunter3/src/`. "v1.3" = `git show v1.3:<path>` (= original
sh3.exe); HEAD = branch SH3-Premodernization. Stock data = `E:\SteamLibrary\steamapps\common\Silent Hunter 3\data`.
Nothing was built or run. None of the findings below has a stage-2 fix at HEAD unless an entry says so (checked with
`git diff v1.3 HEAD` on each cited file).

### A3-G2-01: Shift+Delete on an unfinished ruler / range / angle leaves a freed point in use
- Verdict: CONFIRMED (traced fully).
- Evidence (HEAD = v1.3 for all these lines; the only MapTools.cpp changes are UI-21/22/23/39):
  - `Menu/NavMap.cpp:1220-1224` (`CNavMapView::Action`): `if (keys[0x2e] > prevKeys[0x2e]) { if (keys[0x10] == 0.0f) m_tools->ClickTool(); else m_tools->HideTools(keys[0x11] == 0.0f); }`. Reached whenever a tool is current and the left button is neither pressed this frame nor held (the two earlier branches `return`), so it is reached while the second point follows the mouse. Raw key state: the Commands cfg binding of Delete does not matter.
  - `Menu/MapTools.cpp:890-902` `HideTools` -> `m_tools[m_cur]->Hide()`; `MapTools.h:77,98-138`: only `CMapWaypoint` overrides `Hide`; Ruler / Range / Angle use `CMapTool::Hide` (`MapTools.cpp:311-319`): `m_drag = 0; m_hover = 0; while (m_points) delete m_points;`. `m_40` (and the angle's `m_44`) are not cleared. `~CMapPoint` (`:270-274`) also deletes the unshared `m_obj`.
  - Next frame, `CMapRuler::Draw` `:1144-1150`: `if (m_40) { m_drag = m_40; ... OnMove(...) }` -> `CMapTool::OnMove` `:322-329` `m_drag->m_obj->m_dX = x; m_drag->m_obj->m_dZ = y;` : a write through a pointer read from a freed block into another freed block, every frame the map is drawn.
  - Range: `CMapRange::OnMove` `:478-495` starts `CMapPoint* a = m_points; ... (b = (CMapPoint*)a->next)` with `m_points == 0`: an immediate NULL read (crash on the next frame, no heap luck needed).
  - Angle: same Draw prologue (`:1297-1303`), plus `m_44` stays 2 or 3, so the next click goes on with a triple that no longer exists.
  - Next click: `CMapRuler::NewPoint` `:1260-1264` returns the freed `m_40` as `m_drag`.
  - Paths that are safe: plain Delete (`ClickTool` -> `CMapRuler::OnClick` sets `m_40 = 0`), right click (`Cancel` -> `OnClick`), tool change / `EndTool` / `CMapTools::Clear` (`Deactivate` clears `m_40`, `m_44`), eraser mode 6 (`ActivateTool(click)` -> `Hide`: the tool was deactivated when mode 6 was entered).
- Corrected severity: crash / heap corruption (range tool: certain NULL crash; ruler / angle: use after free).
- Category: A.
- Intended design: no.
- Proposed fix: in `CMapTools::HideTools`, under the master switch, clear the pending state of each tool it hides. Smallest form: give `CMapRuler`, `CMapRange`, `CMapAngle` a `Hide()` override `{ STAB_DO(m_40 = 0) [angle: m_44 = 0] return CMapTool::Hide(); }` (new virtual overrides are allowed now), or in `CMapTool::Hide` itself is not possible (m_40 is not a base member). Default: on with `Enabled`.
- Confidence: high. Not checked: a running game (that the Delete key event reaches `keys[0x2e]` with Shift held is assumed from the plain-Delete path, which is known to work).

### A3-G2-02: Page Down on an empty list box selects row -1 and reports a selection change
- Verdict: CONFIRMED (the -1 selection and the message); the crash is plausible, not proven.
- Evidence: `menubase/menucontrols.cpp:3128-3135` (HEAD = v1.3): `m_sel = m_visible + m_top - 1; if (m_sel > m_numItems - 1) m_sel = m_numItems - 1; m_top = m_sel; m_parent->Message(0xaaaa000e, ID[0], 0);` : with `m_numItems == 0` both become -1. Up / Down / Page Up are guarded.
  - Focus follows hover: `SH3/Game.cpp:1409` `MenuItem::SetFocus(g_MenuHover_m5, false);` every frame, `menucontrols.cpp:662` sets the hover.
  - Consumer `SH3/Pages/PageSaveInGame.cpp:465-468`: `strcpy(m_name, m_list->GetItem(m_list->m_sel));` with `GetItem(i) { return m_items && m_items[i] ? m_items[i] : ""; }` (`menucontrols.h:478`); `m_items` is a `malloc` block (`Kernel/Object.cpp:16` EngAlloc = malloc), so `m_items[-1]` is the last 4 bytes of the heap entry header. `m_name` is `char[0x100]` (`PageSaveInGame.h:39`), so a readable garbage pointer can also overrun it.
  - The list can be empty: `FillList` (`PageSaveInGame.cpp:81-107`) adds the patrol's saves; `SetSelection(m_numItems - 1)` returns early for -1, so the empty list sits at `m_sel == 0` until Page Down.
  - `MenuListBox::Draw` treats `m_sel == -1` as "no selection" and starts at `m_top > 0 ? m_top : 0`, so the -1 state itself draws without a fault; the hit loop `:3165-3169` has `if (i < 0) continue` after the `m_items[i]` test, i.e. it reads `m_items[-1]` too (only a read).
- Corrected severity: crash (plausible) / garbage save name; needs an empty list, the mouse over it and Page Down, so rare.
- Category: A.
- Intended design: no.
- Proposed fix: in the VK_NEXT arm `STAB_DO(if (m_numItems <= 0) { skip the arm })` (no state change, no message), matching the Down arm's guard. Default on with `Enabled`. Optionally also guard `GetItem` for `i < 0` under StabOn.
- Confidence: high for the code; the other eleven consumers of 0xaaaa000e were not read (each indexes with `m_sel` and would get -1 the same way).

### A3-G2-03: Medals are awarded on the sum of running experience totals
- Verdict: CONFIRMED.
- Evidence (HEAD; the lines are unchanged from v1.3):
  - `game/gameinfo.cpp:3094-3098`: `for (i = 0; i < m_curPatrol; i++) renown += m_careers[career][i].m_41c; for (i = 0; i < 7; i++) if (renown >= m_medalRenown[i]) ...m_420[i] = 4 + i;`
  - `m_41c` is cumulative: `ResetCareerRecord` `:3499` `m_41c = g_playerExperience;`, `SaveCareer()` at patrol start `SH3/Pages/CareerUtils.cpp:1165` `RECS.m_experience = g_playerExperience;` (patrol = m_curPatrol), `UpdateRenownInPatrol` adds the patrol's gains to that record (`:1648-1686`) and ends `g_playerExperience = m_careers[career][patrol].m_41c;` (`:1691`), `ReloadCareerState` writes the global into the finished patrol's record again (`CareerUtils.cpp:498`) right before `PlayerAwardMedals()` (`:514`). `g_playerExperience` is never reset between patrols (only for a new career / new player; `PageCareerMain.cpp:370-379` seeds it with `PlayerStartRenown`).
  - Stock `Cfg/Basic.cfg [PLAYER_RENOWN]`: `MedalScore0..6 = 3000, 6000, 10000, 15000, 20000, 25000, 30000`; `Flotilla.cfg PlayerStartRenown.. = 500`. With 500 start and e.g. 1500 experience per patrol the totals are 2000, 3500, 5000, 6500, 8000, 9500 and their sums 2000, 5500, 10500, 17000, 25000, 34500: all seven medals after patrol 6; a plain total would need 20 patrols.
  - GWX `data/Cfg/Basic.cfg`: `MedalScore = 3000, 7000, 15000, 25000, 37000, 50000, 80000`: clearly raised to slow the quadratic sum down (80000 as a plain total is out of reach).
  - `MedalSettings0..2` is read (`:4091`) but never applied.
- Corrected severity: wrong behaviour (visible, every career).
- Category: B.
- Intended design: the local is named for a sum of per-patrol values, the record holds a running total: a bug, not a design. But it is the pacing every player and every mod has had since 2005, and mod thresholds (GWX) are tuned to it.
- Proposed fix: switch e.g. `FixMedalExperienceSum`: with the fix `renown = m_careers[career][last].m_41c` (the running total). No save-format change (m_420 is recomputed per patrol). Suggested default: **0 (off)**: with the fix on, GWX-type thresholds become unreachable (80 patrols) and stock medals come 3x later; the user should decide, and "on" is only sensible together with stock-like thresholds.
- Confidence: high. Not checked: the award display path; `UpdateRenownForTest` (career test page) uses `+=` on the global (`:1781`), a different (test-only) path.

### A3-G2-04: Player rank follows unspent renown inside two windows; rank 13 is never given
- Verdict: CONFIRMED.
- Evidence: `game/gameinfo.cpp:1793-1802` (HEAD = v1.3): the two window tests on `g_PlayerRenown`, nothing above `m_rankRenown[2]`. `m_rankRenown[0..2]` = `RankLevel1..3` (`gameinfo.h:468-471`, read at `:4088`). Stock Basic.cfg: `RankLevel0=0, 1=5000, 2=15000, 3=25000` (GWX: 1499 / 7999 / 14999). All assignments of `g_PlayerRank` in the tree: 10 (new player), 11 / 12 here, copies from records / main.cfg. `SH3/Pages/PageTransfer.cpp:69` `if (g_PlayerRank == 13) return true;` is dead. Menu strings 170-173 (en_menu.txt) name four ranks (Lieutenant Jr., Lieutenant Sr., Lieutenant Commander, Commander), i.e. rank 13 was meant to exist.
  - `g_PlayerRenown` is the spendable balance (`:1690` adds the patrol renown; the U-boat page spends it), so rank 12 with a balance back inside (RankLevel1, RankLevel2] becomes 11 with ChangedRank set (`m_6dd0`, saved as "ChangedRank").
  - `inCareer == false` (academy, `PageFinal.cpp:349`) writes the flag to `m_patrols[0][0].m_6dd0` (career 0's first patrol record): confirmed, minor.
- Corrected severity: wrong behaviour (visible): demotion after spending, no fourth rank.
- Category: B.
- Intended design: the missing `> RankLevel3` branch is an omission (RankLevel3 is the top of a window and nothing follows; string 173 and the PageTransfer test wait for 13). Rank from the *balance* may have been accepted by the developers; players know "rank drops when you buy a boat" as a quirk.
- Proposed fix: switch `FixPlayerRankEvolution`: (a) add `if (g_PlayerRenown > m_rankRenown[2]) -> 13`; (b) never lower the rank (`newRank > g_PlayerRank` only). Rank is stored in Careers.cfg / main.cfg as an int that already allows 13, so no format change; 13 makes `PageTransfer`'s "may always transfer" branch live, which is a gameplay change. Suggested default: 1 for (b) (no demotion); (a) is a user decision (it unlocks free transfers); suggest 1.
- Confidence: high. Not checked: every reader of `g_PlayerRank` for an array indexed by rank (a rank of 13 that never occurred before could index past a 3-entry table): must be checked before enabling (a).

### A3-G2-05: Mines are placed half a depth interval too deep
- Verdict: CONFIRMED.
- Evidence: `game/MineFields.cpp:82,98-100,115` (HEAD = v1.3): `RANDOM_PERCENT()` is [-50, 50); `minDepth = m_owner->m_minDepth; depthRange = m_owner->m_maxDepth - minDepth; pos.m_fY = RANDOM_PERCENT() * depthRange * 0.01 + minDepth;`. `m_minDepth` (+0x68) = `HeightIntervalMin`, `m_maxDepth` (+0x6c) = `HeightIntervalMax` (`SimData/OrdnanceUnit.cpp:135-136`, `SimData.h:924`).
  - Stock `Campaigns/Campaign/Campaign_SCR.mis` (78 Minefield units; LND / RND have none): Min/Max = -30/-15 (25 fields), -30/-12 (19), -30/-13 (6), -30/-5 (4), -17/-12 (6), -16/-12 (5), -20/-12 (6), -18/-12 (2), -25/-12 (2), -16/-15 (2), -40/-12 (1). So the common field is placed at -37.5..-22.5 m instead of -30..-15; the four -30/-5 fields at -42.5..-17.5 instead of -30..-5.
- Corrected severity: wrong behaviour (visible only as "mines are deeper than the mission file says"; in water shallower than the band the mines are under the sea bed, i.e. harmless).
- Category: B.
- Intended design: a copy of the centred x/z jitter; not intended. Effect on play is real: with the stock data a surfaced or periscope-depth boat is below no mine either way (the shallowest configured mine is 12-15 m, 5 m in four fields), but the fix moves every field up by half its interval (7.5-12.5 m), into the keel depth of a boat at 15-25 m, and the four -5 fields into the draught of surface ships.
- Proposed fix: switch `FixMineDepthBand`: `pos.m_fY = (RANDOM_PERCENT() + 50.0f) * depthRange * 0.01 + minDepth` (same number of random draws, so x/z of every mine stay as they are). Suggested default: **0**: it makes mine fields more dangerous than the game has ever been and mod campaigns were laid by trial against the current behaviour; user decision.
- Confidence: high. Not checked: the mine's collision / trigger radius, GWX's mine data.

### A3-G2-06: IsSternAspect accepts 120..300 degrees instead of 120..240
- Verdict: CONFIRMED-DIFFERENT (code as reported; the visible effect is identified: it is the "Closing / Moving away" word, not a "stern aspect" string).
- Evidence: `Menu/RadioReports.cpp:234-249` (v1.3 and HEAD): bow `IsAngleBetween(b, 360 - limit, limit)`, stern `IsAngleBetween(b, 180.0f - limit, limit)` with `limit *= 0.5f` (callers pass 120 -> 60). `IsAngleBetween` (`:52-63`) with `to < from`: `hi = to + 360; if (a <= to) x = a + 360; return x >= from && x <= hi;` -> accepts everything but (60, 120). After the bow test (300..60) the stern arm is 120..300.
  - Callers: `RadioReports.cpp:696-699`, `:835-838`, `sh3commands/InOutCmd/MisCmd.cpp:137-140`: aspect string `0x348 + aspect`. Stock `data/Menu/en_menu.txt`: 840 = "Constant distance!", 841 = "Closing!", 842 = "Moving away!".
  - So a contact whose port beam faces the boat (the boat bears 240..300 from its bow) is reported "Moving away!" where the mirrored starboard case says "Constant distance!".
- Corrected severity: wrong behaviour (visible, minor: one word of the sonar / watch contact report in 1/6 of all geometries).
- Category: B.
- Intended design: no (asymmetric port / starboard; the bow twin shows the intended form).
- Proposed fix: switch `FixContactAspectStern`: `IsAngleBetween(b, 180.0f - limit, 180.0f + limit)`. Suggested default: 1 (pure report wording, no balance effect; "Closing / Moving away" from the aspect alone stays the approximation it is).
- Confidence: high. Not checked: the speech index that goes with the string.

### A3-G2-07: "Select tube N" commands select tube N+1; the highest number does nothing
- Verdict: CONFIRMED-DIFFERENT: the code is as reported, but in the shipped game nothing posts these commands.
- Evidence: `sh3commands/InOutCmd/SubCmd.cpp:951-971` (v1.3 :949-969): `case CMD_Select_torpedo_tube: tdc->SelectTube(p1, true);` and `case CMD_Select_tube_1: ExecuteCmd(CMD_Select_torpedo_tube, 1, 0, 0);` .. `_6: 6`. `Mission/MisTDC.cpp:522-533` `SelectTube`: `if (tube < 0 || tube >= GetTubeCount()) return false; ... m_nSelected = 1 << tube;` (0-based; `PeriscopePage.cpp:215` posts `id - m_id - 0x10001`, `SelectTubeKey` does `n--`).
  - Data: stock `Cfg/Commands_en.cfg` / `Commands_de.cfg` `[Cmd315]..[Cmd320] Name=Select_tube_1..6` have only `Ctxt=1`, no `Key`, no `MnID`; the same in GWX's Commands_en/de/fr.cfg. No menu code posts 205-210 (grep).
  - The only other poster is `VoiceCmd.cpp:77-82`, and `VoiceCmd::Init` needs `VoiceCommand.dll` (`LoadLibraryA("VoiceCommand.dll")`, `m_voice = s_pfnCreateObject ? ... : 0`): that DLL is not in the Steam 1.4b install (nor in vanilla/ or GWX), and stock `main.cfg` has `VoiceCommand=No`. The voice module is a cut feature.
- Corrected severity: latent (wrong behaviour only for a user who adds a `Key` to Select_tube_N in a Commands cfg).
- Category: B (trivial).
- Intended design: no.
- Proposed fix: switch `FixSelectTubeCommands`: pass 0..5. Suggested default: 1 (no stock or GWX binding is affected; a user binding today cannot select tube 1 at all).
- Confidence: high. Not checked: third-party key-map mods.

### A3-G2-08: Voice "Open torpedo tube" / "Close torpedo tube" always act on tube 1
- Verdict: CONFIRMED-DIFFERENT: code as reported, unreachable in the shipped game.
- Evidence: `VoiceCmd.cpp:75-76` binds the phrases to `CMD_Open_torpedo_tube` / `CMD_Close_torpedo_tube`; `:137-140` `OnVoiceCommand` posts `(cmd, 0, 0, 0)`; `SubCmd.cpp:910-915` `SelectTubes(true / false, p1)`; `:528-545` reports tube `tube + 1`. Reachability: only through `VoiceCommand.dll`, which the game does not ship (see G2-07). Stock Commands cfg: `[Cmd308] Open_torpedo_tube` / `[Cmd309] Close_torpedo_tube` have no key either (a user key would post p1 = 0 the same way).
- Corrected severity: latent / none in the shipped game.
- Category: B.
- Intended design: probably a slip (the "sel" commands exist), irrelevant while the voice module is absent.
- Proposed fix: none needed. If wanted: map the two phrases to `CMD_Open_sel_torpedo_tube` / `CMD_Close_sel_torpedo_tube` (no switch needed while unreachable; else a B switch, default 1).
- Confidence: high.

### A3-G2-09: The quick-mission generator tests the wrong area for shallow water
- Verdict: CONFIRMED.
- Evidence: `Mission/MissionGenerator.cpp:292-321` (HEAD; unchanged from v1.3, the diff touches other functions): `c.m_dX = center.m_dX - 10000.0; c.m_dZ = center.m_dZ + 10000.0;` then snapped: `GetMapSquare` (`game/TerUtils.cpp:11`, same inline in MissionGenerator.cpp:115) gives `latSq = ceil((z + 10800000) / 120000) - 90`, `subZ = floor((latSq * 120000 - z) / 200)` (counted southwards from the square's top edge), so `c.m_dZ = (latSq * 600 - subZ) * 200` is z rounded up to the 200 m grid and `c.m_dX` is x rounded down. Loops: `x = j + c.m_dX; z = di + c.m_dZ` for 0..9800 each. Tested square: x in [cx - 10 km, cx - 0.2 km], z in [cz + 10 km, cz + 19.8 km]: north-west of the point, not containing it (z is north-positive: +10 800 000 = 90 N).
  - Callers `:912`, `:918` (`PickTargetGroup`): the only depth test of the generator.
- Corrected severity: wrong behaviour (generated missions can start in shallows / reject good groups).
- Category: B.
- Intended design: no; the corner offset (-10 km, +10 km) shows a 20 km square centred on the point was meant (x up, z down), with the loop bounds and the z sign wrong.
- Proposed fix: switch `FixMpGeneratorShallowTest` (next to the two existing generator switches): test the square centred on the point, e.g. corner (cx - 10 km, cz + 10 km), `x = c.x + j`, `z = c.z - i`, i and j 0..19600 in 400 m steps (the same 2500 height samples). Suggested default: 1 (no tuning depends on it; it only changes which random groups are accepted).
- Confidence: high for the geometry. Not checked: `CTerrainTiles::GetHeight`'s own axis convention (assumed the same world x/z as everywhere else).

### A3-G2-10: The quick-mission generator shifts the start time by longitude in the wrong direction
- Verdict: CONFIRMED that the shift is wrong; UNSETTLED which correction is right (drop it, or negate it).
- Evidence: `Mission/MissionGenerator.cpp:770-771` (HEAD = v1.3): `float tzHours = (float)(target->m_pLeader->m_dX * 5.555555555555555e-07); AddMinutesToDateAndTime(date, hour * 100 + minute, (int)(tzHours * 60.0f), ...)` = + longitude/15 hours, east positive. `GetStartTime` (`:130-148`) rolls hours per time of day (5-8, 9-17, 18-21, 22-8).
  - `EnvSim/SEnvMgr.cpp:2296-2311`: `m_date.SetZoneFromLongitude(m_fLongitude); m_date.SetTime(hour, minute); m_date.SetZone(0);` with `zone = round(lon / 15)` and `SetZone` moving the clock by (new - old) hours (`:915-937`): the mission start time is taken as zone time at `m_fLongitude` and converted to GMT. With the player's longitude there, the generator's hour would be right without any shift; if `m_fLongitude` is still 0 at that point (the `root == 0` arm), the start time is GMT and the right shift would be -lon/15. +lon/15 is wrong in both cases (2 h early at 30 W, 4-5 h at the US coast, 1-2 h late in the Mediterranean).
- Corrected severity: wrong behaviour (visible: the chosen time of day is off by lon/15 or 2 x lon/15 hours in generated missions).
- Category: B.
- Intended design: the intent (local solar time) is clear from the code; the sign is a slip.
- Proposed fix: switch `FixMpGeneratorStartTime`; which form (no shift / negated shift) must be settled first by one run: generate a "morning" mission far west (e.g. 60 W) and compare the sun with the start hour, or log `m_pRoot` / `m_fLongitude` at SEnvMgr.cpp:2296. Suggested default 1 once settled.
- Confidence: medium-high. Not checked: whether `m_pRoot` and the player position are set when that EnvSim init runs; the MATCH status of that EnvSim function in re/progress.

### A3-G2-11: A repeated crew report re-dates the queued one with an uninitialised date and time
- Verdict: CONFIRMED.
- Evidence: `game/gameinfo.cpp:2163-2170` (HEAD; identical at v1.3 apart from the SIM-207 lines below it): `if (q->m_id == rec->m_id) { q->m_date = rec->m_date; q->m_time = rec->m_time; delete rec; return; }`; `rec->m_date = date; rec->m_time = time;` only follow for an inserted record. `QueueMessage` `:5534-5548` fills id / priority / timeout / params and calls `Insert(rec, date, time)`; the constructor (`gameinfo.h:36`) sets only `m_priority`, `m_timeout`; the block is `malloc` (EngAlloc). The scan starts at the first node with priority >= rec's, so the same-id node (same template priority) is always inside it. (`CMsgList::Load` sets `rec->m_date / m_time` before Insert, so that path is fine.)
- Effect: `GetActive` (`:260-262`) tests `(float)(time - p->m_time) <= p->m_timeout`: a garbage `m_time` of 0 or a negative value drops the waiting report at once; a large positive value (a heap pointer) keeps it until it is spoken. Also written to the save's message file as CrtDate / CrtTime.
- Corrected severity: wrong behaviour (minor, non-deterministic; an uninitialised read, no memory fault).
- Category: A (the original result is undefined; the fix gives the evidently intended "re-date").
- Intended design: no.
- Proposed fix: `STAB_SEL` in the duplicate arm: `q->m_date = date; q->m_time = time;`. Default on with `Enabled`.
- Confidence: high. Not checked: how often the same template is queued twice while waiting (needs a busy speech queue).

### A3-G2-12: Crew message timeout is computed on HHMM numbers and ignores the date
- Verdict: CONFIRMED.
- Evidence: `game/gameinfo.cpp:258-262` (HEAD = v1.3): `GetDateTimeFromSystemTime(&sim->m_time, &date, &time); ... if ((float)(time - p->m_time) <= p->m_timeout) return p;` with `*time = st->wHour * 100 + st->wMinute` (`SimData/SimData.cpp:45-46`); `date` is unused. Stock `Cfg/Message_*.cfg`: `Timeout=20` (31 entries), `Timeout=5` (3).
- Effect: a report queued at hh:45 with Timeout 20 expires at (hh+1):00 (difference 55 > 20) instead of (hh+1):05; a report queued at 23:50 never expires on the next day (negative difference). Only matters while a report waits (speech queue busy / time compression).
- Corrected severity: wrong behaviour (minor).
- Category: B.
- Intended design: no (same class as MIS-18).
- Proposed fix: switch `FixCrewReportTimeout`: minutes between (m_date, m_time) and now (`MinutesBetweenDates`, already used by MissionEngine) `<= m_timeout`. No save-format change (CrtDate / CrtTime are already saved). Suggested default 1.
- Confidence: high.

### A3-G2-13: Saving drops the loaded course when the navigation map was not drawn since the load
- Verdict: CONFIRMED, and wider than reported (traced fully).
- Evidence (`Menu/MapTools.cpp`, HEAD; v1.3 differs only by UI-22's `while (m_points) delete m_points` at the top of `CMapWaypoint::Load`):
  - Load `:695-701`: `m_44 = false; m_45 = true; CMapTool::Load(ini); delete m_points;` -> the list is the loaded copies W1'..Wn' (unshared, own CEarthCoords), without the boat-position head, not attached.
  - `Attach` (`:1585-1599`) is only called from the constructor, `AddPattern` and `CMapWaypoint::Draw` (`:1687`), and Draw only runs from `CNavMapView::Draw` (`NavMap.cpp:2544/2549`), i.e. while the navigation map page is drawn.
  - Save `:1640-1645`: `if (*m_40 && ...m_pUnit) DropReached(unit); CMapTool::Save(ini);` : no Attach, no `m_points` test.
  - `DropReached` `:1503-1525`: `cur = unit->m_nCurWaypoint; if (cur <= 0 || cur == 1000000) return false; w = cur < size ? unit->m_waypoints[cur] : 0; while ((p = (CMapPoint*)m_points->next) != 0 && p->m_obj != w) { ... delete p; r = true; } if (r) { WriteUnit(*m_40); unit->m_nCurWaypoint = 0; }`. Unattached, `p->m_obj` is a loaded copy and never equals the unit's own waypoint, so every point after the first is deleted; `WriteUnit` (`:1455-1472`) then does `v.clear()` and re-inserts `m_points->next ...` = nothing: **the live unit loses its whole course at the moment of saving** (the pointers are dropped, not freed), and the .map file gets one point.
  - Who advances `m_nCurWaypoint` of the player's unit: not MissionEngine (`MissionEngine.cpp:193` skips `m_nCommander == 1 / 2`), but the sim's AI commander: `SH3Sim/AIUnit.cpp:239-248` `cmdr_AIUnit::NextWaypoint` writes `m_pGroup->m_nWaypoint` (`Sim/AICmdr.h:58-61`: waypoints +0x28, count +0x2c, index +0x34 = `CUnit::m_waypoints` / `m_nCurWaypoint`, `SimData.h:1470`), called from `AIShip.cpp:1509-1510` when the unit is within 1000 m of its waypoint. So "pass a waypoint" is the normal course-following case. (Assumed, not traced: that the player boat's course following runs through this AIShip code.)
  - Second, unreported variant (no waypoint passed, `cur == 0`): `DropReached` returns false and `CMapTool::Save` writes W1'..Wn' with no boat-position head; the next `Load` does `delete m_points` and so drops W1': **the first remaining waypoint is lost on the next load** (the boat then steers straight for W2 after `Attach` -> `CopyToUnit`).
  - NULL read: with `m_points == 0`, a unit that has waypoints and `cur > 0` gives `(CMapPoint*)m_points->next` through NULL. Needs a player unit with waypoints while the tool has no points (tool never attached, e.g. a mission whose player boat has scripted waypoints, saved before the map was ever drawn): plausible, not traced to a stock mission.
- Corrected severity: data loss (course) in the save and in the running game; latent crash (NULL) in the third case.
- Category: B for the course (visible), A for the NULL read.
- Intended design: no; Draw does `Attach` + the `m_points` test before `DropReached`, Save forgot both.
- Proposed fix: in `CMapWaypoint::Save`, under StabOn: `Attach(*m_40);` first (exactly what the first map draw would have done: adds the boat-position head and gives the unit the loaded copies), then `if (m_points) DropReached(unit)`. No file-format change (the file then has the normal "head + waypoints" form). Gating: the NULL guard under the master switch; the Attach under a B switch (e.g. `FixSaveKeepsCourse`), suggested default 1 (it only prevents a loss).
- Confidence: high for the mechanism in the code. Not checked in a running game: that the navigation map is really not drawn at least once after a load (e.g. a hidden first-frame draw of page 0x31000000), and the order "tool constructed / unit created / load message" at v1.3, where without UI-22 a tool that was already attached keeps its shared points in front of the loaded ones (then the list is W1..Wn shared + own' + W1'..Wn' and Save behaves differently: UI-22's own case).

### A3-G2-14: Periscope / UZO target marker
- Verdict: CONFIRMED in two of three points; the "mixed coordinates" point is CONFIRMED-DIFFERENT (wrong only when the scope viewport's left edge is not 0).
- Evidence: `Menu/PeriscopeView.cpp:686-725` (HEAD = v1.3 here), `m_cx / m_hw` = centre / half width of the camera viewport (`:438-440`), `ProjectToViewport` (`Kernel/OTLENG_dx.CPP:1815-1827`) returns x in 0..viewport width, depth = p[2], horizontal = p[0].
  - `if (!c->ProjectToViewport(out, v)) { out[0] = (float)Sign(v[1]); ...}`: the side of a contact outside the depth range comes from the camera-space vertical component.
  - `else if (m_hw + m_cx < out[0]) { out[0] = 1.0f; out[1] = 0; }` then `x = out[0] + m_cx - m_hw` = left edge + 1 with `dir = 1`; `DrawMarker` (`SH3/Pages/MenuUtils.cpp:201-206`) draws dir 1 with its tip at x and its base at x - 2 * size, i.e. a right-pointing triangle just outside the left edge. The left case (`out[0] = -1`, dir 0, base to the right) is right.
  - The two edge tests compare the viewport-relative `out[0]` with absolute edges `m_cx - m_hw` / `m_cx + m_hw`; the draw adds the left edge. Consistent only for a viewport that starts at x = 0.
- Corrected severity: cosmetic (the off-screen pointer for a contact to the right / behind is missing or on the wrong side; automatic targeting only, `!g_bRealismRecognition`).
- Category: B (display only).
- Intended design: no.
- Proposed fix: switch `FixScopeTargetPointer`: side from `v[0]`; right case `x = m_cx + m_hw - 1`; edge tests against 0 and `2 * m_hw`. Suggested default 1.
- Confidence: medium (read once more here, not seen in a running game; the stock periscope / UZO viewport rectangle was not looked up).

### A3-G2-15: Navigation map fine grid: the dark vertical lines are counted from the screen edge
- Verdict: CONFIRMED.
- Evidence: `Menu/NavMap.cpp:1041-1042` (HEAD = v1.3 except the GD-17 guard): `int x0 = (int)l; int n = (int)(sx - ((int)(l / sx * sx) - x0) - 1.0f);` : `(int)(l / sx * sx) == x0` (up to one ulp), so `n = sx - 1` and the first line of every frame is the dark one. The y form `:1058` `n = (int)(sx - ((int)(x0 / sx) * ny - x0) - 1.0f)` gives `sx - 1 + (x0 mod sx)`: map-anchored (plus the first line, which lies at or below the bottom edge).
- Corrected severity: cosmetic.
- Category: B (display only).
- Intended design: no (the y loop shows the intended form).
- Proposed fix: switch (or one general "map display fixes" switch): `n = (int)sx - 1 + (x0 - (int)(x0 / sx) * (int)sx)` with a floor for negative x0. Suggested default 1.
- Confidence: high for the arithmetic; not seen in a running game; negative map x (west of Greenwich, truncation towards zero) not worked through.

### A3-G2-16: A sonar contact's range noise is halved again on every report
- Verdict: CONFIRMED.
- Evidence: `Mission/MisContacts.cpp:322-329` (HEAD = v1.3): `if ((flags & 0x3c) && !(flags & 0xffffffc3)) { if (c->m_fNoise == 0.0f) c->m_fNoise = RandomFloat(-0.1f, 0.1f); if (flags & 4) c->m_fNoise *= 0.5f; } else c->m_fNoise = 0.0f;`. Reader: the same field (+0x120, `NavMap.cpp:319` `m_fVectorLen`) is `ext` of `CMapView::DrawVector` (`NavMap.cpp:979-986`: the bearing line runs from the boat through the contact to `(1 + ext)` times the distance), drawn for sensor-only contacts (`:1929-1931`, `:2460-2462`). Saved at `MisContacts.cpp:973`.
- Effect: for flag-4 contacts the line ends on the true position after a few reports, with a new +-10 % draw about every 146 reports.
- Corrected severity: wrong behaviour (minor; gives the player more exact information than designed).
- Category: B.
- Intended design: +-10 %, or +-5 % for the flag-4 sensor, was evidently meant; the compounding is a slip.
- Proposed fix: switch `FixContactRangeNoise`: draw once, `RandomFloat(-0.1f, 0.1f) * ((flags & 4) ? 0.5f : 1.0f)`, no further halving. No save-format change. Suggested default: user decision (it makes the map slightly less exact); suggest 0 unless the user wants the designed inexactness.
- Confidence: high for the code. Not checked: which sensor sets flag 4.

### A3-G2-17: ReadPatrolsFile reads NbDaysInBase from the wrong ini object
- Verdict: CONFIRMED-DIFFERENT: the wrong object is confirmed; the claimed visible effect could not be shown and is at most a debug-page case.
- Evidence: `game/gameinfo.cpp:3054` (HEAD = v1.3; our comment says "(sic)"): `m_patrols[career][idx].m_6dd4 = g_subIni_8.GetPrivateProfileInt(section, "NbDaysInBase", 0);` between `g_patrolsIni` reads.
  - The member is written to a file only by `SavePatrolsSection` (`:687`). Its callers: `CareerUtils.cpp:1153` (Patrols_0.cfg, member set at `:1148`), `CareerUtils.cpp:1556` (member set to `g_daysAtBase` at `:1555`), `PageCampaign.cpp:151` and `:221` (the latter directly after `ReInitPatrolsFile(0)`, i.e. after this read, on the Notepad career-test path).
  - The readers that decide the stay in port read the ini key itself, not the member: `:2474` (`g_patrolsIni`), `:2289-2293`.
  - The start-up reader of Patrols.cfg (`Init`, `:3942` region) does not read the key at all, so the member is 0 after every start anyway.
- Corrected severity: latent / cosmetic (a 0 written back for the last patrol on the `PageCampaign` paths; whether line 151's path runs after a ReadPatrolsFile in normal play was not traced).
- Category: A-like data fix (no visible change expected); formally B if the written value changes a later port stay.
- Intended design: no (copy from LoadCareer, which reads Patrols_0.cfg).
- Proposed fix: `STAB_SEL(g_patrolsIni, g_subIni_8)` for this one read, under the master switch; not a format change (same key; the value that is in the file is kept instead of 0).
- Confidence: high for the defect, low for any player-visible effect.

### A3-G2-18: Reading the other profiles at start-up overwrites the current player's rank and medals
- Verdict: CONFIRMED for the rank; the medals part is CONFIRMED-DIFFERENT (reset to "none", not another profile's, in the main case).
- Evidence (`game/gameinfo.cpp`, HEAD; these lines are v1.3's except the SIM-206 name-list guard):
  - `Init` `:3597` `g_PlayerRank = main.cfg [PLAYER] Rank`, then `:3611` `LoadCareerList()`.
  - `LoadCareerList` `:2771-2779`: for every other folder `ReInitPatrolsFile(names[i]); ReInitCareerFile(names[i]); m_curCareer++;`, then the same for `g_PlayerName`.
  - `ReInitPatrolsFile(name)` sets `m_curPatrol` from that profile's Patrols.cfg; `ReadCareerFile` then runs for `i < m_curPatrol`: `g_PlayerMedals[k] = m_careers[career][i].m_420[k]` for every i (`:3377-3380`) and, at `i == m_curPatrol - 1`, `LoadCrewFile(i, "<user>\data\cfg\Careers\<g_PlayerName>\Crew_Career_<i>.cfg"); g_PlayerRank = m_careers[career][i].m_rank;` (`:3421-3426`): the *current* player's folder with the other profile's patrol index, and the other profile's rank into the global.
  - Current profile without Patrols.cfg / Careers.cfg: `ReInitPatrolsFile` takes `else { ResetCareerRecord(career, m_curPatrol); m_curPatrol = 0; }` (`:2701-2704`) and `ReInitCareerFile` its `else ResetCareerRecord(...)` (`:2647`); `ResetCareerRecord` sets `g_PlayerMedals[i] = -1` (`:3500`) but does not touch `g_PlayerRank`. So the rank global stays the last other profile's; the medals become "none".
  - Current profile with a career file but `m_curPatrol == 0`: the read loop does not run and nothing resets the medals: then both rank and medals are the other profile's.
  - Where it shows / persists: the main menu and ten other pages print `MenuStr(g_PlayerRank + 0xa0)` (`PageMain.cpp:260`, ...); `SaveSettings` writes it to main.cfg (`:1159`). Starting a career sets it back to 10 (`PageCareerNew.cpp:75`), switching the player too (`PageSetPlayerName.cpp:170/179`), so the wrong rank lives from a game start until then.
  - Load time: every other profile costs a full Patrols.cfg + Careers.cfg read (and a crew file load) at every start; with several long careers this is a real share of the start-up (input for the load-time work, GROUNDWORK 5.3a).
- Corrected severity: wrong behaviour (visible but cosmetic: the rank label of a profile without a finished patrol; no career data is damaged, as far as traced). Less severe than "overwrites rank and medals" suggests.
- Category: B (display), trivial.
- Intended design: no; the other profiles are read only to fill `m_careers[n]` / `m_patrols[n]` for the career list.
- Proposed fix: in `LoadCareerList`, under StabOn: remember `g_PlayerRank` and `g_PlayerMedals[0..9]` before the loop over the other profiles and restore them before the current profile's own two calls; and skip `LoadCrewFile` in `ReadCareerFile` when the file being read is not the current player's (a flag set by `ReInitCareerFile(player)` when `player` is another name). Suggested default 1.
- Confidence: high for the rank path. Not checked: what `LoadCrewFile` does with a missing file, and whether the crew globals it fills can survive into a later save for a careerless profile; whether PageSetPlayerName runs `LoadCareerList` again when the player is switched in the menu.

### A3-G2-19 (nit): ReInitPatrolsFile resets the career record instead of the patrol record
- Verdict: CONFIRMED.
- Evidence: `game/gameinfo.cpp:2701-2704` (HEAD = v1.3): `} else { ResetCareerRecord(career, m_curPatrol); m_curPatrol = 0; }` : the same statement as `ReInitCareerFile`'s else (`:2647`); `ResetPatrol` is not called, and `m_curPatrol` is still the previous profile's count when it is used as the index (inside the allocated range: it was valid for the previous read). Side effect: `ResetCareerRecord` also clears `g_PlayerMedals` (see G2-18).
- Corrected severity: latent (a stale patrol record of a profile without Patrols.cfg stays in memory; no reader found that uses it with `m_curPatrol == 0`).
- Category: A.
- Proposed fix: optional: `STAB_DO(ResetPatrol(career, 0))` after `m_curPatrol = 0`. Low value.
- Confidence: medium (the effect search was not exhaustive).

### A3-G2-20 (nit): CSpeedTask::OnMessage's "order changed" test is always true
- Verdict: CONFIRMED (dead test); no fix recommended.
- Evidence: `Mission/CrewAI.cpp:132-141` (v1.3 the same but for the MIS-65 guard): `Reset(); if (m_nOrder != msg) { ...m_nSpeedCmd = 0; m_n0c = 0; } m_nOrder = msg;` and `Mission/MisFight.h:314` `virtual void Reset() { m_nOrder = 0; }`; msg is 0x125 / 0x126, never 0.
- Corrected severity: cosmetic / none (a repeated identical tracking order restarts the tracking).
- Category: B if changed.
- Intended design: the test was meant to keep the tracked contact on a repeated order; the effect of the slip is small and arguably fine (repeat = re-acquire).
- Proposed fix: none. As the report says, the unconditional clear is what empties MIS-60's raw contact pointer on every order; making the test live would widen MIS-60.
- Confidence: high.

### A3-G2-21 (nit): The dive alarm sounds for a crash dive order that the boat ignores
- Verdict: CONFIRMED (for the two handlers read).
- Evidence: `sh3commands/InOutCmd/SoundCmd.cpp:82-84`: `case CMD_Crash_dive: sound->Message(SNDMSG_DIVE_ALARM, 1, 0); return 0;` (no test); `SubCmd.cpp:892-898`: `p1 = crashDepth (or 70); if (p1 > m_sub->m_keelDepth - m_sub->m_depth) { Set_depth; Ahead_flank; }`.
- Corrected severity: cosmetic.
- Category: B.
- Intended design: probably unnoticed rather than intended; harmless.
- Proposed fix: optional switch: SoundCmd applies the same depth test before the alarm. Suggested default 1 if done; low value.
- Confidence: high for these two; other handlers of CMD_Crash_dive (crew speech, menu) not read.

### A3-G2-22 (nit): The tool tip fade-in starts at about 71 % opacity
- Verdict: CONFIRMED.
- Evidence: `menubase/menucontrols.cpp:549-558` (HEAD = v1.3): `if (g_MenuTipTimer_g9 < g_MenuTipFade + g_MenuTipDelay) return g_MenuTipTimer_g9 / (g_MenuTipFade + g_MenuTipDelay);` with `g_MenuTipDelay = 0.5f`, `g_MenuTipFade = 0.2f` (`:91-92`): 0.714 .. 1.0. The fade-out arm is `(end - timer) / fade`.
- Corrected severity: cosmetic.
- Category: B (display only).
- Proposed fix: `(timer - delay) / fade` under a display switch (could share one "menu display fixes" switch with G2-15). Suggested default 1. Low value.
- Confidence: high.

### A3-G2-23 (nit): Map key scrolling speed is 5 x the command id
- Verdict: CONFIRMED.
- Evidence: `Menu/NavMap.cpp:693-698` (HEAD = v1.3): `float v = cmd * 5.0f; switch (cmd) { case 0x4b: m_b0 = -v; ...` : 375 / 390 / 405 / 420 px/s for the four directions.
- Corrected severity: cosmetic (12 % speed difference between directions; nobody notices).
- Category: B.
- Intended design: a slip, harmless.
- Proposed fix: none needed (or one constant, 400, under the display switch).
- Confidence: high.

### A3-G2-24 (nit): The torpedo-follow buttons test the state pointer, not the state
- Verdict: NOT A BUG as stated (UNSETTLED whether a toggle was intended).
- Evidence: `Menu/PeriscopePage.cpp:217-232`: `if (!VIEWP(m_view)->m_tubeState[tube]) { ...s_current = 0; return; } ... s_current = t; *VIEWP(m_view)->m_tubeState[tube] = 1;`. `m_tubeState[i]` is `int*`, set to `it ? &((MenuStatBmpArray*)it)->m_current : 0` (`PeriscopeView.cpp:279`): it IS NULL when the menu ini has no such item, and the function dereferences it a few lines later, so the test is a valid NULL guard (the same guard is in `UpdateTorpedoStates`, `PeriscopeView.cpp:345`). The reporter's reading (`!*m_tubeState[tube]`) would make the branch run for every running torpedo that is not followed (state 0) and the button could never start following: not a credible intent. A toggle would be `*state == 1`; nothing in the code shows that it was meant.
- Corrected severity: none.
- Category: -
- Proposed fix: none. (A "click again to stop following" toggle would be a new feature.)
- Confidence: medium-high.

### A3-G2-25 (nit): SetSoundVariant lists state 4 twice and never state 6
- Verdict: CONFIRMED, and state 6 does occur.
- Evidence: `Menu/SoundSM.cpp:148` (HEAD = v1.3 apart from UI-27's guard): `int types[20] = { 1, 3, 4, 4, 7, 8, 11, ... }` (K), S = { 58, 61, 63, 66 }, P = { 2, 5, 9, 10, 14, ... }: 6 is in none. The value is `CGameInfo::m_1fea58`, the monitoring state (not a boat type, as our comment says): `game/gameinfo.cpp:5078-5083` `*msg = a3 + 1` (1-3) / `*msg = a3 + 4` (4-6) with a3 = 0..2 (`ReportVariant` tests `a3 == 2`), so 6 = "contact" state with a3 == 2. The neighbours show the pattern (1 K, 2 P, 3 K; 4 K, 5 P): 6 was meant to be K ("4, 6").
- Corrected severity: cosmetic (in that state the crew sound keeps the variant letter of the name it was called with).
- Category: B (sound variant only).
- Proposed fix: under StabOn / a small switch, treat 6 as K. Suggested default 1. Low value.
- Confidence: high for the table; the audible difference between the K / S / P variants was not looked up.

## Summary table

| id | verdict | severity | cat | note |
|---|---|---|---|---|
| 01 | CONFIRMED | crash / heap corruption | A | Hide leaves m_40 (m_44); range tool: NULL crash next frame |
| 02 | CONFIRMED (crash plausible) | crash (rare) | A | Page Down on an empty list posts sel -1; GetItem(-1) |
| 03 | CONFIRMED | wrong behaviour | B, default 0 | sum of running totals; GWX thresholds are tuned to it |
| 04 | CONFIRMED | wrong behaviour | B | no branch above RankLevel3; rank from the spendable balance |
| 05 | CONFIRMED | wrong behaviour | B, default 0 | stock fields -30/-15 are placed at -37.5..-22.5 |
| 06 | CONFIRMED-DIFFERENT | wrong behaviour (minor) | B, default 1 | the word is "Moving away!" vs "Constant distance!" |
| 07 | CONFIRMED-DIFFERENT | latent | B, default 1 | unbound in stock and GWX cfg; VoiceCommand.dll is not shipped |
| 08 | CONFIRMED-DIFFERENT | latent / none | B | voice module absent in the shipped game |
| 09 | CONFIRMED | wrong behaviour | B, default 1 | tested square is 10-20 km north, 0-10 km west |
| 10 | CONFIRMED (fix direction UNSETTLED) | wrong behaviour | B | +lon/15 is wrong under both readings; needs one run |
| 11 | CONFIRMED | wrong behaviour (minor, uninitialised read) | A | q gets rec's unset date / time |
| 12 | CONFIRMED | wrong behaviour (minor) | B, default 1 | HHMM subtraction; stock Timeout 20 / 5 |
| 13 | CONFIRMED (wider) | data loss (course) + latent NULL | B default 1 + A | also: first waypoint lost on the next load when cur == 0 |
| 14 | CONFIRMED (one point only for viewport left != 0) | cosmetic | B, default 1 | right / behind pointer wrong |
| 15 | CONFIRMED | cosmetic | B, default 1 | n is always sx - 1 |
| 16 | CONFIRMED | wrong behaviour (minor) | B, default 0 | noise halves per report |
| 17 | CONFIRMED-DIFFERENT | latent / cosmetic | A-like | wrong ini object; no visible effect shown |
| 18 | CONFIRMED (rank), DIFFERENT (medals) | wrong behaviour (cosmetic) + start-up cost | B, default 1 | rank label of a careerless profile; medals are reset, not copied, in the main case |
| 19 | CONFIRMED | latent | A | nit |
| 20 | CONFIRMED | none | - | no fix (interacts with MIS-60) |
| 21 | CONFIRMED | cosmetic | B | nit |
| 22 | CONFIRMED | cosmetic | B | nit |
| 23 | CONFIRMED | cosmetic | B | nit, no fix needed |
| 24 | NOT A BUG | none | - | the pointer test is a real NULL guard |
| 25 | CONFIRMED | cosmetic | B | state 6 occurs (contact, a3 == 2) |

## Not checked anywhere in this pass
- Nothing was run; no disassembly was needed (all findings are in sh3.exe sources that are byte-identical at v1.3, plus source reads of EnvSim / SH3Sim / MissionEngine for context; the MATCH status of those DLL functions in re/progress was not looked up: `EnvDate::SetZone*` / the SEnvMgr init for G2-10, `cmdr_AIUnit::NextWaypoint` for G2-13).
- G2-13: that the player boat's course following goes through `cmdr_AIUnit::NextWaypoint`, and that no hidden map draw happens after a load.
- G2-04: readers of `g_PlayerRank` that would index a table with 13.

---

## 4.6 Audit 3 verification: dll_sh3sim.md and dll_rest.md (reader: v_sim_dll)

Method: original functions disassembled with capstone from `E:\SH3\vanilla\steam\<image>`; ours from
`E:\SH3\build\eos_final\<image>\<image>` + its .map (scripts: `audit3_verify\vsd\pair.py`, `sig.py`, `xdis.py`;
listings `vsd\*_o.txt` = original, `*_u.txt` = ours). Source at v1.3 via `git show v1.3:...`, HEAD = working tree.
Precision items are judged at 64-bit x87 precision (the lead's note: DoFrame sets _PC_64).
Nothing was built, run or edited.

## Part 1: dll_sh3sim.md

### A3-SIM-01: the tube messages carry a bool instead of the tube index
- Verdict: CONFIRMED (reconstruction error, still in HEAD).
- Evidence, original `CSimSubTorpedoNet::SendNetMessage` 0x1002b770 (SH3Sim.act):
  - 0x978: `1002b8a4 mov al,[esp+0x10]` / `1002b8a8 mov [esi+0x38],al`
  - 0x979: `1002b7fd mov al,[esp+0x10]` / `1002b801 movsx edx,al` / `1002b804 mov [esi+0x38],al`
  - 0x97A: `1002b7c2 mov al,[esp+0x10]` / `1002b7c6 mov [esi+0x38],al`
  The raw low byte of p1 is stored. (For comparison `1002b8af test eax,eax; setne cl; mov [esi+0x39],cl` is the real
  bool, m_b39 = open.)
- Ours (eos_final SH3Sim.act 0x10015620): `1001564d mov dl,[esp+0x10]; test dl,dl; setne cl; mov [eax+0x38],cl`,
  `10015695 mov al,[esp+0x10]; test al,al; movsx eax,al; setne cl; ... 100156a4 mov [esi+0x38],cl`,
  `10015748 mov cl,[esp+0x10]; test cl,cl; setne cl; mov [eax+0x38],cl`.
- Source, identical at v1.3 and HEAD (`src/SH3Sim/SubTorpedoSys.cpp:1034, 1039, 1055`):
  `o->m_b38 = (bool)(char)p1;` / `f->m_b38 = (bool)(char)p1;` / `e->m_b38 = (bool)(char)p1;`
  `git diff v1.3 HEAD -- SubTorpedoSys.cpp` touches other lines only (SIM-102/106/115, A2-SIM-03); the SIM-106 range
  guard in OnNetMessage (`m_b38 >= w->m_nTubes`) does not help: 1 is always in range.
- Senders (master only: `CSimNetCtl::Message` forwards only when `m_pCtl->m_bMaster`):
  `vf28` :577 `m_pNet->Message(0x978, i, open)` (door), `Launch` :936 `Message(0x979, i, 0)` (launch starts),
  :955 `Message(0x97A, i, 0)` (torpedo leaves the boat). `i` = tube index 0..m_nTubes-1.
- Wire: `sOpenTubeMsg/sFireTubeMsg/sEndFireTubeMsg::Serialize` send +0x38 as one byte (SimMessages.cpp:266/275/286).
- Receiver, original `CSimSubTorpedoNet::OnNetMessage` 0x1002b8f0 (runs only on non-master copies, HandleMessage):
  `1002b971 movsx edi,byte [ebx+0x38]; imul edi,edi,0x38; add edi,[ebp+0xac]` (0x979), `1002b92a movsx edi,byte
  [ebx+0x38]; ... imul edi,edi,0x38` (0x97A): the byte indexes `m_pTubes` (stride 0x38). Our source :1075-1101 the same.
- Real effect (multiplayer only, on the other players' machines that mirror the firing boat; tube index >= 2, i.e.
  tubes 3..6; index 0 and 1 are unaffected because bool == index there):
  - 0x978: the mirror sets the door flag and runs the door controllers (`m_p18`, `m_p1C`) of tube 2 instead of the
    real tube: the wrong outer door opens/closes on the other players' view.
  - 0x979: `vf34(tube[1], type)` loads tube 2 with the torpedo type of the real tube if it holds another type (deleting
    its own), copies the master's settings into it, starts the launch (`TUBE_F(t,0x30)=1`), clears the bank wait of
    tube 2's side. `Launch()` then pushes that torpedo out of tube 2's mouth in tube 2's direction (the sign of
    `TUBE_F(t,0x14)`): a stern shot leaves the bow on the mirror. The real tube stays loaded on the mirror.
  - 0x97A: detaches tube 2's torpedo into the world.
  - After that the torpedo's own net (CSimTorpedoNet, message 0x97D TORPEDOPOS, SimNetEx.cpp:593-621) overwrites the
    mirror torpedo's position/course with the master's, so the track converges; hits are decided by the master
    (TORPEDOEXPL 0x97F). So: wrong door, wrong launch point/direction for the first moments, wrong tube load states on
    the mirror until the next full state sync. The firing player's own game and single player: no effect
    (the sender indexes with the raw `(char)p1`, `movsx eax,al` on both sides).
  - Mixed sessions: our build as master sends 1 for tubes 3..6 to original clients too (same wrong mirror there).
- Corrected severity: wrong behaviour (visible), multiplayer only.
- Category: reconstruction (restore the original, no switch).
- Proposed fix: the three lines become a raw byte store, as KGun.cpp:309 already does:
  `*(char *)&o->m_b38 = (char)p1;` (and `f->`, `e->`). No gating, no default.
- Confidence: high. Not checked: a rebuild to confirm the fix gives the original bytes; whether a periodic
  SerializeState resync exists (only that TORPEDOPOS corrects the torpedo).

### Precision-only section (verdict per row)
All seven rows were checked at the cited instructions on both sides. None has a different constant, compare class,
call or store target at the cited place. All are real at 64-bit precision (the game's), so "vanish at 24-bit" in the
report is no comfort; the reassociation cases (Torpedo rows, Detect) differ at any precision.

| row | verdict | what I saw |
|---|---|---|
| `amun_Torpedo::Update` 0x10021fc0 | CONFIRMED precision-only (game state: torpedo position / bounce velocity, last bits) | orig `10022345 fstp [esp+0x18]` rounds a[0]; ours keeps `dt*v[0]` on the stack (`10024bef fld; fmul [ebp+0x114]`, no store) although the source says `volatile float a[3]`. Row 1: orig (a0*m10 + a1*m11) + a2*m12, ours (a2*m12 + a0*m10) + a1*m11; row 2 likewise. Bounce: orig rounds d[0..2] to float before k (`100229cd/d5/dd fstp`), ours keeps d[0], d[1] on the stack; k summed (-d2n2 - d1n1) - d0n0 in orig, (-d1n1 - d2n2) - d0n0 in ours; also uv[0] is rounded in ours and not in orig (not in the report, same class). The call sequence of the whole function is 1:1 equal (26 calls). Not walked: every other x87 instruction of the 3.4 KB function. |
| `cmdr_AIFight::Detect` 0x10016d40 | CONFIRMED precision-only | orig `10017782 fmul [esp+0x2c]` (inv) then `fmul [esp+0x74]` (x); ours `1001a5f2 fmul [esp+0x68]` (x) then `fmul [esp+0x24]` (inv). The source text is `* inv * x` (the original's order); cl commuted it. Feeds one `<` test (hull blocks the line of sight) at the last bit. |
| `unit_Airplane::vf35` 0x10003990 | CONFIRMED-DIFFERENT (precision, but one branch is involved) | orig rounds h2 (`10003a18 fst [esp+0x1c]`, reloaded `10003c46`) and keeps d[1] unrounded on the stack until `10003c42`; ours the reverse. The test `h2 != s*s` therefore compares the float h2 in orig and the unrounded h2 in ours: when float(h2) == s*s exactly, orig skips the rescale of d[0], d[2] and ours applies it (a factor 1 +- the fast-rsqrt error, about 1e-3, not a last-bit effect). Needs s*s to be exactly a float: very rare, AI aircraft steering only, one frame. No practical effect. |
| `amun_AcousticTorpedo::vf29` 0x100236b0 | CONFIRMED precision-only | orig `100237a7 fstp [esp+0x20]` rounds `t1 - k*m12` before `- T.t1*10`; ours keeps it on the stack (`10026403 fsubr ... 10026441 fsubp`). Only d[1]^2 in the distance uses it. |
| `obj_Pendulum::Update` 0x1002f2f0 | CONFIRMED precision-only (visual object) | orig `1002f55d fstp [esp+0x44]`, `1002f567 fstp [esp+0x48]` round kk*c[1], kk*c[2]; c[0]'s product stays unrounded. Ours: all three unrounded (`1002ea0e fld; fmul st(3); faddp`). |
| `cmdr_AIShip::Init` 0x10019740 | CONFIRMED precision-only | orig: dx = x(double) - px unrounded, l2 from it, `10019926 fstp [esp+0x18]` rounds k*dx; ours: `1001c99d fstp [esp+0x14]` rounds dx, `1001c9ec fst [esp+0x18]` rounds k, product unrounded. Waypoint doubles shifted by the formation offset differ by about 1e-7 relative of the offset (sub-millimetre). The original's dead `0*k` value is never used. |
| `wpn_Cannon::Update` 0x1000df30 | CONFIRMED: cannot change the result (codegen-only) | orig `1000e483 fsub; fst [esi+0x1ac]; fcomp 0.0`, ours `fstp; fld; fcomp 0.0`. The value is a difference of two floats; rounding it to float keeps sign and zero. Same at 1000e2ae. |

- Category: reconstruction (precision). No fix proposed: none changes a decision except at an exact tie; matching the
  original's rounding points would need FITTED source devices per function. If the lead wants bit-equal torpedo
  positions with the original (replays / MP mirrors), `amun_Torpedo::Update` is the only one that touches persistent
  game state every frame.

### Spot checks of "codegen-only" rows of the SH3Sim DIFF table (12 read, original vs ours)
Picked for weak justification (low ratio "automated" rows, "same value" claims about reordered sums, mis-paired rows).

| address | function | my verdict | what I checked |
|---|---|---|---|
| 0x1001c930 | `SimAIShipFollow` | CONFIRMED codegen-only | r = d2*f178 - d0*f180 on both sides (ours via fxch/fsubp, traced). Heading dot: orig (d2*f180 + d1*f17C) + d0*f178, ours (d1*f17C + d0*f178) + d2*f180; d[1] is stored 0 and stays 0 through Normalize, so both are the same two-term sum. |
| 0x10030f50 | `CSimUnitBase::ToTarget` | CONFIRMED | three rows, each (a+b)+c with only the first pair commuted; `fsub st(2)` vs `fsubr [mem]` subtract the same row from the same component (stack traced). |
| 0x1001bc50 | `SimAIShipBox` | CONFIRMED | min/max compares with swapped operands (0x41/jne vs 5/jp): differ only at equality (ours stores the equal value and skips the max test; original falls to the max test, which can only store the same value) and both skip on NaN. |
| 0x10015070 | `obj_Turret::vf26` | CONFIRMED | the original reuses the clamped yaw (stored back into the argument slot at 100150d6) and the clamped pitch local for the sector loop; ours uses yaw/pitch. Reached only when clamped == unclamped, so equal except for the sign of a zero. First test `fcomp 0.6; test ah,1` same polarity. |
| 0x10031060 | `CSimUnitBase::MoveTo` | CONFIRMED | per row only the first two products commuted; early stores go to this+0xb0..0xb8, which no later load reads (loads are obj+0x38..0x64 and this+0x80..0x88). |
| 0x100305b0 | `CSimUnitBase::GetEnergy` (ratio 0.368) | CONFIRMED | six products, same order of addition, each fmul commuted. |
| 0x1001e250 | `cmdr_AIUnit::Message` (ratio 0.685) | CONFIRMED | same three cases (0x2DD7AA02 -> vf+0x68; ..03 -> leader compare, 86400.0 into +0xc8; 0x3FD9A7C3 -> vf+0x64, Remove, vf+0x28, return 0), block order only. |
| 0x10025560 | `SimPutDouble` (ratio 0.696) | CONFIRMED | 8 big-endian bytes, high dword first, both sides. |
| 0x1002cd10 | `CSimBoldsNet::SerializeState` | CONFIRMED | +0xb0 written / read, `+0xac = 0` when reading and +0xb0 == 0 (orig 1002cd4b, ours 1000c123). |
| 0x10023950 | `SimNetPost` | CONFIRMED | ours drops the original's null test of the message before the `+4` base cast; the pointer is dereferenced two instructions earlier on both sides. |
| 0x10026610 + 0x10025a70 | `TSimCreator<sAirplaneCmdMsg>::CreateObject` (ratio 0.267) and the mis-paired `_$E13` | CONFIRMED | original CreateObject = EngAlloc(0x78) + `jmp 0x10025a70`; that function's stores (+0x3c, two vftables, doubles +0x50/+0x58 = 0.0, +0x4c, +0x60, +0x48 vftable, +0x44, +0x40, +0x70, +0x6c, +0x68) are the ones inlined in ours at 10028f97-10028fd7. |
| 0x1001aae0 | `cmdr_AIShip::vf32` (role-4 dot product only) | CONFIRMED for that claim | orig (z*f180 + f17C*0.0) + x*f178, ours (z*f180 + x*f178) + f17C*0.0: the zero term cannot change the sum. The rest of the 4.3 KB function was not read. |

Not checked: `CSimSubTorpedoNet::SerializeState` 0x1002bae0 (the row says "see notes" and the report has no such note;
4 KB, a FITTED stream-run-out device: the weakest row of the table, UNSETTLED), `amun_DepthCharge::Update` 0x1001f970,
and every "automated" row not listed above. Tool note: `re/progress` sizes are shorter than the real functions for
several of these (e.g. Torpedo::Update, SimPutDouble), so a comparison bounded by that size misses the tail.

## Part 2: dll_rest.md (A3-DLL-04 is the lead's)

### A3-DLL-01: SonarCtl::Action compares the rounded m_fDot, the original the unrounded value
- Verdict: CONFIRMED.
- Evidence: original SH3Sound.act `100094a7 faddp st(1)` / `100094a9 fcom dword [0x1000b36c]` (0.0) /
  `100094af fst dword [esi+0x6c]` / `100094b9 fcomp st(1)` (st1 = limit, itself unrounded from `1000948e fdivp`) /
  `100094db fld dword [esi+0x6c]`. Ours (eos_final, 0x10008dd0): `10009025 faddp` / `10009027 fstp [esp+0x18]` /
  `1000902b fld [esp+0x18]` / `10009033 fcomp 0.0` / `10009039 mov [esi+0x6c],ecx` / `10009043 fld [esp+0x18]` /
  `10009047 fcomp st(1)`. limit is unrounded on both sides; only dot differs.
- Restored 2026-11-29 (../FLOAT_RESTORE.md): the two beam tests on the unrounded dot (`fcom 0.0` / `fcom st(1)`), then
  the member store, and the volume term reloads the member, as the original.
  Source `src/SH3Sound/SonarCtl.cpp:190-191`, same at v1.3 and HEAD (no diff v1.3..HEAD in this file).
- Effect at 64-bit precision: `dot > limit` can differ when dot lies within half a float ulp of limit; `dot > 0`
  only if the unrounded dot underflows float (never in practice). One contact, one frame, at the exact beam edge:
  m_bHeard / that contact's volume. Not audible.
- Corrected severity: none (cosmetic at most). Category: reconstruction (precision).
- Proposed fix: none. A `double` temporary would be exact at 53-bit only, not at the game's 64-bit; getting the
  original's shape needs a FITTED device for no audible gain. Record it as an accepted exception.
- Confidence: high for the code. Not checked: a rebuild; the P2 harness was not re-run by me.

### A3-DLL-02: ParticleGenerator::BeforeRender, rotated LOOKATCAMERA quads
- Verdict: CONFIRMED as a code difference (x87 spill pattern); the measured numbers (61 of 300 at 64-bit, largest
  relative error) were NOT re-measured by me.
- Evidence: Particles.act 0x10008f40 vs ours 0x10008f40 (eos_final). My counts, original / ours: `fmul dword [esp+..]`
  27 / 15, `faddp` 42 / 30, `fmul` total 99 / 87, `fadd` 57 / 65, float stores to stack slots 29 / 33; identical call
  list, compare masks, constants apart from 0.0 loads (54 / 48). That matches the report's mix (its `fadd st` 16 / 8
  I count as 12 / 8, immaterial). docs/dll-rebuild/P4.md:82-87 documents the exception with the wording "exact at
  the game's 24-bit precision", which is the wrong premise (A3-DLL-04).
  HEAD: `git diff v1.3 HEAD -- ParticleGenerator.cpp` changes only pool allocation / owner / sprintf guards
  (COL-66/68/69/88, A2-CPK-16), not the corner maths.
- Corrected severity: cosmetic (sub-pixel vertex positions, no game state). Category: reconstruction (precision).
- Proposed fix: none in code; correct the P4.md sentence so it says the difference is live at the game's 64-bit
  precision and render-only.
- Confidence: high that the difference is real and render-only (values go to `sCamera::DrawPrimitive`); medium on
  its size (not re-run).

### A3-DLL-03 (latent): LipsSync::Action reads the queue head after Play(), the original before
- Verdict: CONFIRMED, latent, no behaviour difference today.
- Evidence: original LipsSync.act `100035f0 mov eax,[esi+0x48]` / `100035f3 mov edi,[eax]` / `100035fa call c_str` /
  `10003603 call [ebx+0x38]` (Play, vtable slot 14) / `10003606 push edi` / `1000360f call 0x100030c1` (erase).
  Ours 0x10003543: `10003735 mov eax,[eax]` ... `10003745 call [edi+0x38]` / `10003748 lea ecx,[esi+0x44]` /
  `1000374b mov eax,[ecx+4]` / `1000374e push dword [eax]` / `10003754 call list::erase`.
  Source LipsSync.cpp:276-277 (v1.3 and HEAD): `Play((char *)m_Queue.front().c_str()); m_Queue.pop_front();`.
  Play (LipsSync.cpp:49-66, including the HEAD KRN-50 early return) and `SdSpeechCtl::Speak` (SdSpeechCtl.cpp:54) do
  not touch m_Queue; no class derives from LipsSync, so the virtual call cannot land elsewhere.
- Corrected severity: latent / none. Category: reconstruction.
- Proposed fix (optional, no switch): `std::list<std::string>::iterator it = m_Queue.begin(); Play((char *)it->c_str());
  m_Queue.erase(it);` which is the original order and also the safer one.
- Confidence: high.

### Smaller observations
| item | verdict | evidence |
|---|---|---|
| `SdAirplane::Init` `(char)n->index != 2` | CONFIRMED, no effect | orig `1000137a mov eax,edx; cmp eax,2`; ours `1000131a mov al,dl; cmp al,2`; the table is {0,1,2} (SdAirplane.cpp:79). |
| `EvLaunchBomb::Action` `* 1.0f` | CONFIRMED, same value | orig `10003309 fld [ecx+0x2a8]; 1000330f fmul dword [0x100043f8]` (1.0f); ours has 7 fmul against 8 and no 1.0 constant. Multiplying a loaded float by 1.0 is exact at any precision. |
| `FastParticleGenerator::Update` dead strcmp | CONFIRMED | orig `10003aef mov edi,"btf"; mov ecx,4; 10003af9 repe cmpsb`, flags unused (the next test is of [edi+0xbc]); ours has no such compare. Only difference: the original reads 4 name bytes. |
| `CReplayWriter::Open` extra error test | CONFIRMED, no effect | ours on the append path jumps to the `cmp byte [esi+0x8128],bl` test; `[eax+0x18]` (= esi+0x8128) was set to 0 just above with no call in between. fopen mode, fwrite arguments and both exits equal. |
| registers kept across a same-TU call | CONFIRMED for `CFileMessage::Serialize` | ours omits `mov ecx,esi` before SerializeShort at 100037d3 (orig 100040c1 has it); our `CMPStream::SerializeByte` 0x10003010 never writes ecx on any path. SdAirplane::Action and SonarCtl::Action not checked. |
| report artefacts | CONFIRMED for 2 of 7 | EffectManagers 0x10001a20 and Utils 0x10001ac0 are `add ecx,0xc; jmp [basic_string::c_str]` = `logic_error::what`; ours (EffectManagers 0x100018b0) is the same code. The other five not checked. |

### Spot checks of the dll_rest DIFF table (10 rows read, 3 more by feature comparison)
| image / address | function | my verdict | what I checked |
|---|---|---|---|
| multiplayer 0x1000c900 | `CPageNetSession::PollJoining` (0.092) | CONFIRMED for the signedness claim | orig `movsx eax,ax; cmp eax,0xfffffbae; jl` / `cmp eax,0xfffffbb4; jg`, ours `cmp ax,0xfbae; jl` / `cmp ax,0xfbb4; jg`: the same signed 16-bit range test; vf60 as `call` vs tail `jmp`. Rest by feature comparison only. |
| multiplayer 0x100103b0 | `GSParseSection` (0.077) | CONFIRMED | same skip of tab/space, '[' test, copy until ']' or NUL, terminator and return values. |
| multiplayer 0x1003e920 | `CGSAddress::GetLocalIp` | CONFIRMED | the extra `lea ecx,[esp]; test ecx,ecx` of the original can never be zero. |
| multiplayer 0x1000bb20 | `CReplayWriter::Open` | CONFIRMED | whole function read (see above). |
| statemachinectl 0x100033e0 | `SMActionInst::WaitUntilElapsed` | CONFIRMED | instruction-identical except `fld qword 0.0` vs `fld dword 0.0`. |
| utils 0x100050d0 | `utl::IntersectSphereWithBB` | CONFIRMED | ours keeps out[2] with `fst` (a value just loaded from a float, so no rounding difference); the sum is (dz^2 + dy^2) + dx^2 on both sides (stack traced). |
| messagenet 0x100036a0 | `CMessenger::BeginBuffers` (0.084) | CONFIRMED | byte written = i - (i >= count ? count : 0) on both sides (sbb/not/and), same stream resets and overflow flag. |
| missionengine 0x10001320 | `CMissionEngine::GetInGameTime` | CONFIRMED | ms*0.001 + minutes*60 with the two fild in the other order: a two-term sum. Range tests equal. |
| sh3sound 0x10001280 | `SdAirplane::Init` | CONFIRMED | see above. |
| eventcamera 0x100031e0 | `EvLaunchBomb::Action` | CONFIRMED (the cited spot + feature level) | the only differing features are the 1.0f constant and one fmul. |
| sh3sound 0x10003ec0, effectmanagers 0x10003730, camerabehavior 0x100072b0 | `SdMusic::GetState`, `PlayRandomEffectsAction::Execute`, `CFreeMove::Action` | consistent, not read | my feature comparison (constants, calls, compare masks, field offsets by width and direction, x87 mix) shows no difference; the instructions were not read. |

No row of either table that I read hides a behaviour difference.

## Not checked (both parts)
- No rebuild and no emulation re-run: the 61/300 of A3-DLL-02 and the "all PASS" tables of the reports are taken as stated.
- SH3Sim: `CSimSubTorpedoNet::SerializeState`, `amun_DepthCharge::Update`, most of `cmdr_AIShip::vf32`, the rest of
  `amun_Torpedo::Update` beyond the cited places and the call sequence, and all automated rows not listed.
- "Ours" is the eos_final build of 2026-11-25; Torpedo.cpp and AIFight.cpp are unchanged between that build's commit
  (50ca963) and v1.3 (checked by diff); for the other files I relied on the auditors' statement.

---

## 4.7 audit3 verification: dll_collisions_controllers_simdata.md (A3-COL-01..10, known differences, spot-checks)

Method: original = E:\SH3\vanilla\steam\{SH3Collisions.act,SH3Controllers.act,SimData.dll} disassembled with capstone
(scratch tool `audit3_verify\col\cmp.py`, listings `audit3_verify\col\<image>_<addr>.txt`). "Ours" object code = the
linked DLLs + .map of `E:\SH3\build\eos_final\<image>` (built 2026-11-25 22:50; the SH3Collisions sources of that build
equal v1.3 except StaticObject.cpp's Collide2 fix and the CP hooks, `git diff 50ca963 v1.3`). Source read at HEAD
(b167414) and v1.3. Nothing was built or run. Offsets below are function-relative, as in the audit report.

Precision note (from the lead, checked): sh3.exe `DoFrame` does `_controlfp(_PC_64, _MCW_PC)` every frame
(SH3/Main.cpp:156 HEAD, :153 v1.3 = original). So simulation code runs with extended x87 precision, not 24-bit.
This matters for the "known differences" section (see there): last-bit items are live in the game, not
"53-bit only = never in the game".

## Findings

### A3-COL-01: OnImpact stores the terrain normal in SRayHit::m_vNormal instead of m_vDir
- Verdict: CONFIRMED (as reported). Unchanged at HEAD, no STAB switch.
- Evidence:
  - Original 0x10009eb0 (frame: `SRayHit h` at esp+0x14 with 3 pushes; proof: `0127 lea edx,[esp+0x1c]` after
    `push 3` with 4 pushes is the `&h` argument of HitDamage, and `0065 mov [esp+0x6c],eax` is h+0x58 m_pBody):
    `0055 mov eax,[edi+0x18]; 0058 mov ecx,[edi+0x1c]; 005b mov edx,[edi+0x20]; 005e mov [esp+0x38],eax;
    006d mov [esp+0x3c],ecx; 0071 mov [esp+0x40],edx` = h+0x24..0x2c = `m_vDir` (ColisionableObject.h:222).
  - Ours (eos_final 0x10009e00, same frame): `005e mov [esp+0x2c],eax; 006d mov [esp+0x30],ecx; 0071 mov [esp+0x34],edx`
    = h+0x18 = `m_vNormal`. Source HEAD SH3CollisionEffects.cpp:325-327 `h.m_vNormal[i] = hit->m_vNormal[i];`.
    h+0x24..0x2c is never written in ours (uninitialised stack).
  - Reader, original: `ZoneDamage` 0x10002bd0 `0201 fld [ebp+0x2c] (ammo->m_fEF); fmul 100.0; 020c fmul [ebx+0x24];
    0215 fmul [ebx+0x28]; 021c fmul [ebx+0x2c]; 0223 call CreateDamage` (ebx = hit). OnImpact sets
    `info.m_fMaxRadius = 0.5f`, so HitDamage (ColisionableObject.cpp:789 HEAD) always takes the ZoneDamage arm.
  - Downstream: CreateDamage (ColisionableObject.cpp:259-263) copies dir to DamageEffects+0x9C (m_vDir) whenever the
    zone has level > 0 or flood > 0; DamageEffects::Action :919 `Sink(m_vDir, m_pZones)` and :940-942 put m_vDir into
    the network message (HandleMessage :714-717 calls Sink with it on the peer). Sink (DamageEffects.cpp:464-471) adds
    dir to the break-off impulse and clamps the length to 6000 only via `if (l > 3.6e7f)` (a NaN passes unclamped).
  - Corroboration: the sibling OnCollision (original and ours) zeroes `h.m_vDir`; nothing on the path reads h.m_vNormal.
- Corrected severity: wrong behaviour (visible, non-deterministic): after grounding damage, parts that break off get an
  impulse from three leftover stack dwords instead of normal * 100 * EF; mostly small garbage, worst case a NaN
  impulse into the debris rigid body, and it is sent to MP peers. Finite garbage is capped at length 6000.
- Category: reconstruction (restore the original, no switch).
- Proposed fix: SH3CollisionEffects.cpp:325-327 `h.m_vDir[0..2] = hit->m_vNormal[0..2];`.
- Confidence: high. Not checked: I did not compile the changed copy (the report says the stores become byte-identical).

### A3-COL-02: CZonesPropsData reads <Cargo>ForceMultiplyer; the original never does
- Verdict: CONFIRMED-DIFFERENT. The code difference is exactly as reported, but the in-game effect with STOCK data is
  the opposite of the report's headline: stock Zones.cfg makes OUR ammunition explosions twice as strong (not 75 %),
  and the radius scales with factor^1.5, not linearly.
- Evidence:
  - Original 0x100115c0: `06e9 fld dword [eax+esi+0x14]; 06ed sub esp,8; 06f0 fstp qword [esp]; 06f3 lea ecx,[esp+0x40];
    06f7 push 0x1001b514 "%sForceMultiplyer"; 06fc push ecx; 06fd call edi (sprintf); ... 0705 mov ecx,[eax+esi+0x14];
    070c push ecx (default = current factor); 0712 push "Global Params"; 071e call GetPrivateProfileFloat;
    072e fstp dword [ecx+esi+0x14]`. The `%s` argument is the float factor pushed as a double (the line before,
    `0666 lea edx,[ecx+esi+4]` for "%sExplosion", passes the name).
  - Image data 0x10020150 (stride 0x18): None 0.0, Ammo 2.0, Fuel 1.0, Custom 1.0 (bytes read). The loop starts at
    c = 1. The low dword of (double)2.0 / 1.0 is 0, so `%s` gets NULL and msvcr71 prints "(null)": the key is
    "(null)ForceMultiplyer" for all three, absent from every cfg, so the factors stay 2 / 1 / 1. (m_pCargo points at
    this static table, SH3ZonesProps.cpp:334, so a second construction still sees 2 / 1 / 1.)
  - Ours: `06e9 lea ecx,[eax+esi+4]; push ecx`; source HEAD SH3ZonesProps.cpp:475-476 (v1.3 :460-461)
    `sprintf(buf, "%sForceMultiplyer", m_pProps->m_pCargo[c].m_szName); ...m_fFactor = ini.GetPrivateProfileFloat(...)`.
  - Data: stock `data\Zones.cfg` [Global Params] line 2698 `AmmoForceMultiplyer=4.0; ...`, line 2700
    `FuelForceMultiplyer=0.5; ...`, no CustomForceMultiplyer, no "(null)" key. GWX `E:\SH3\GWX\data\Zones.cfg` :3007
    `AmmoForceMultiplyer=1.5`, :3009 `FuelForceMultiplyer=0.5`, no Custom key. (CIniFile cuts the `;` comment.)
    Stock zone types: 18 CargoType=Ammo, 9 Fuel, 4 Custom, 162 None.
  - Use (original 0x100054b0 `00f1 fmul [ebx+0x14]` and `01bc fmul [ebx+0x14]`; DamageEffects.cpp:350, 371 HEAD):
    `EF = volume*1000*factor*0.5` and `MaxRadius = range * factor * ~sqrt(EF*0.01)`: force ~ factor, radius ~ factor^1.5.
  - Effect (ours relative to the original 1.4b):

    | data | cargo | original factor | ours | explosion force | explosion radius |
    |---|---|---|---|---|---|
    | stock | Ammo | 2.0 | 4.0 | x2.0 | x2.83 |
    | stock | Fuel | 1.0 | 0.5 | x0.5 | x0.35 |
    | GWX | Ammo | 2.0 | 1.5 | x0.75 | x0.65 |
    | GWX | Fuel | 1.0 | 0.5 | x0.5 | x0.35 |
    | both | Custom | 1.0 | 1.0 | same | same |
- Corrected severity: wrong behaviour (visible gameplay): magazine explosions far bigger than 1.4b with stock data
  (weaker with GWX), fuel-bunker explosions much smaller with both. `docs/mechanics/sh3collisions.md:72` is wrong for the original.
- Category: reconstruction (the default must be the original's effective 2 / 1 / 1). Honouring the file would be a
  gameplay change = category B, if wanted at all.
- Proposed fix: restore the original. The literal original (`sprintf(buf, "%sForceMultiplyer", m_fFactor)`) is
  undefined behaviour; equivalent and safe: read the key "(null)ForceMultiplyer" (or skip the read). Optional B switch
  (e.g. HonourCargoForceMultiplyer), suggested default OFF: the shipped game and GWX were balanced against 2 / 1 / 1,
  and stock's 4.0 would nearly triple the magazine blast radius.
- Confidence: high (both listings, table bytes, both cfg files read). Not checked: msvcr71 printing "(null)" for a
  NULL `%s` is CRT knowledge, not run. SaveConfig (writes the factors back under the proper names) callers not traced.

### A3-COL-03: "no explosion effect" log line prints the effect text instead of the key; one buffer instead of three
- Verdict: CONFIRMED.
- Evidence: original `066b lea eax,[esp+0x3c]` (one push pending: key buffer at esp+0x38) for sprintf "%sExplosion";
  `067c lea ecx,[esp+0x5c]` (text buffer esp+0x58) for GetPrivateProfileString; log call `06cd lea ecx,[esp+0x38];
  push ecx; add eax,4; push eax; push "There is no explosion effect associated with %s. %s was specified but not
  found"` = (name, key buffer). Ours `06cd lea ecx,[esp+0x74]` = text; source HEAD SH3ZonesProps.cpp:474
  `WriteLog("...", m_szName, text)`. Key buffer esp+0x38..0x58 = 32 bytes in the original; the keys written there
  ("AmmoExplosion", "(null)ForceMultiplyer" = 21 chars) fit, so the buffer layout difference is unobservable.
- Corrected severity: cosmetic (log text). Category: reconstruction. Fix: pass `buf` instead of `text` at :474.
- Confidence: high. Not checked: the 8-byte "%d" buffer size (only saw `0108 lea edx,[esp+0x18]` for "%d").

### A3-COL-04: CZonesCtrl::FindNearest box-distance sum order
- Verdict: CONFIRMED. Original 0x1000ff30 `00bd fld lp0-cp0; 00c5 fld lp1-cp1; 00cd fld lp2-cp2; 00d5 fld st0; fmul st1;
  00d9 fld st2; fmul st3; faddp; 00df fld st3; fmul st4; faddp; fsqrt` = sqrt((dz2+dy2)+dx2). Ours (eos_final) loads
  dz, dy, dx and computes (dx2+dy2)+dz2; source SH3ZonesCtrl.cpp:744 HEAD.
- Severity: cosmetic (last float bit of `d`; matters only on an exact tie in `d < *dist`). Category: reconstruction.
- Fix: write the sum z, y, x. Confidence: high; fix not compiled by me.

### A3-COL-05: CSinkingEffects::Action association of ha / hb
- Verdict: CONFIRMED for the association; the "low not rounded" part is NOT a difference.
- Evidence: original 0x10012fc0 (x87 stack ty,m2,m1,m0,..): `0106 fld st1 (m2); fmul [esp+0x24] (a2); 010c fld st3 (m1);
  fmul [esp+0x20] (a1); faddp; 0114 fld st4 (m0); fmul st7 (a0); faddp; fadd st1 (ty)` = (m2*a2+m1*a1)+m0*a0+ty.
  Ours `00fa fld st3 (m0); fmul [a0]; 0100 fld st2 (m2); fmul [a2]; faddp; 0108 fld st3 (m1); fmul st7; faddp; fadd st1`
  = (m0*a0+m2*a2)+m1*a1+ty. Source SinkingEffects.cpp:136-137 HEAD.
  `low`: original `fabs; fstp [esp+0x10]` then `fdivr [esp+0x10]`; ours `fabs; fst [esp+0x10]` and divides the stack
  value. `low` is fabs of a float32 load, exactly representable: rounding it changes nothing at any precision.
- Severity: cosmetic (last bit of ha/hb: at most one particle one tick earlier or later). Category: reconstruction.
- Fix: reorder the source sums to the original's association. Confidence: high.

### A3-COL-06: SH3ColManager::Action second inlined UpdateCenter grouping
- Verdict: CONFIRMED. Original second copy `067d fld [ebp+0xe8] (l5); fmul [eax+8] (c2); fld [ebp+0xe0] (l3); fmul [eax]
  (c0); faddp; fld [ebp+0xe4] (l4); fmul [eax+4] (c1); faddp; fadd [ebp+0xfc]` = (l5c2+l3c0)+l4c1+t, same shape for z
  (06a1..06bf). First copy `0124 l4*c1; 012d l5*c2; faddp; 0138 l3*c0; faddp` = (l4c1+l5c2)+l3c0 = the source's
  UpdateCenter (ColisionableObject.h:375-378 HEAD), which ours calls at both sites (SH3ColManager.cpp:1166, 1234).
  x of the second copy and the three world-centre rows only commute the first pair (exact).
  (Note: the progress size 2298 cuts this function at 0x8fa; its real end is 0xaf7 as the report says.)
- Severity: cosmetic (<= 1 ulp of m_vLocalCenter y/z for the rest of that Action call). Category: reconstruction.
- Fix (optional): a second inline with the (l5c2+l3c0)+l4c1 grouping at :1234. Confidence: high.

### A3-COL-07: NaN-only compare forms
- Verdict: CONFIRMED for the five entries I disassembled; RayBoxExit not re-checked (taken from the report).
  - BoxCorner 0x10007370: original `test ah,5; jp -> box[i+3]` (NaN -> box[3] / box[4]); ours `test ah,1; jne -> box[i]`.
    Source DamageEffects.cpp:1058-1059 `dir[0] >= 0.0f ? box[3] : box[0]` (the z line :1060 already has the original form).
  - StartEffect 0x10006480: original `001e test ah,1; jne return` (NaN returns); ours `test ah,5; jnp return`
    (NaN goes on); source :644 `if (level < 0.0f) return;`.
  - Action 0x0988: original `fld a.reb [ebp+0xbc]; fcomp b.reb [ebx+0xbc]; test ah,5; jp -> b` (ebp = a: its body is
    ImpulseBetween's first argument) = `a < b ? a : b`; ours the mirrored `b < a ? b : a` (:1297). Equal for every
    non-NaN pair.
  - CTerrainCollider::Collide 0x04d2: original `fld st1; fmul st2 (r*r); fcompp (vs dist2); test ah,5; jnp skip`
    = skip only if r*r < dist2; source :269 `if (d2 <= r*r)`. 0x05da: `fcom 1.0; test ah,0x41; je skip` = skip only
    if q > 1; source :279 `if (q <= 1.0f)`.
- Severity: none for finite input (latent: only once a position is already NaN). Category: reconstruction (cheap to
  restore by writing each compare in the original's sense). P7's "same incl. NaN" for the rebound is wrong, as reported.
- Confidence: high.

### A3-COL-08: ApplyDamage passes an uninitialised `zones` to HitDamage
- Verdict: CONFIRMED (latent).
- Evidence: original 0x10003d60 `000a xor ebp,ebp ... 0043 mov [esp+0x68],ebp` (the arg-3 home slot reused as `zones`,
  zeroed before the branches), `03f1 mov ecx,[esp+0x68] ... 03fb push ecx; call HitDamage`. Ours: the same slot
  ([esp+0x6c]) is written only at `009b mov [esp+0x6c],ebp`, which the `0061 jne` (hit->m_pZone != 0) path skips, so
  `03f3 mov ecx,[esp+0x6c]; push ecx` passes the incoming `hit` pointer. Source HEAD ColisionableObject.cpp:933
  `CZonesCtrl *zones;` and :1010 `HitDamage(ammo, (sRuntimeInstance *)zones, hit, 1);`.
  HitDamage reads `zones` only in CPCOL_HULL_BEGIN / END (AmmoDamageInfo.h:92-95: `(zones) && (type) == 3 && ...`);
  ApplyDamage passes type 1. No effect today.
- Severity: latent. Category: reconstruction. Fix: `CZonesCtrl *zones = 0;` at :933. Confidence: high.

### A3-COL-09: CTerrainCollider::Collide, two unobservable differences
- Verdict: CONFIRMED (no effect).
- Evidence: (1) original `027c lea ecx,[esp+0x20]; push ecx` as SphereObjectHit's `point`; source :214 passes `lp`;
  lp / bp are not read after :214 (last uses :197-202; lp is rewritten per static object).
  (2) FLT_MIN test: original `0070 fld d1; fmul d1; 0078 fld d0; fmul d0; faddp; 0082 fld d2; fmul d2; faddp`
  = (d1d1+d0d0)+d2d2; ours (eos_final) `006d fst [d2]; fmul [d2]; fld d1*d1; faddp; fld d0*d0; faddp` = (d2d2+d1d1)+d0d0.
  Side note: the SOURCE (:177) is already written in the original's order (`d[1]*d[1] + d[0]*d[0] + d[2]*d[2]`);
  VC7.1 itself reorders it. Only compared with 1.18e-38.
- Severity: none. Category: reconstruction (leave). Confidence: high.

### A3-COL-10: non-STAB `STAB_SEL` without parentheses
- Verdict: CONFIRMED for 92adcbb (the commit the report names); ALREADY FIXED at HEAD.
- Evidence: `git show 92adcbb:.../Stability/Stability.h` line 82 `#define STAB_SEL(fixed, orig)   orig`.
  ColisionableObject.cpp:67 / DamageEffects.cpp:71 `#define STAB_ZONETYPE(types, type) STAB_SEL(..., &(types)[type])`,
  users `STAB_ZONETYPE(props->m_pTypes, type)->m_bCritical` (ColisionableObject.cpp:195, 198; DamageEffects.cpp:1077;
  6 `STAB_ZONETYPE(...)->` uses in all). Without STAB_ENABLED this expands to `&(props->m_pTypes)[type]->m_bCritical`;
  `->` binds tighter than unary `&`, so `->` is applied to a CZoneTypeV object: a compile error (C2819), not a silent
  mis-evaluation. Judged by reading only; not compiled.
  HEAD (b167414; changed in snapshot 81546e5): Stability.h:82
  `#define STAB_SEL(fixed, orig)   (orig)      /* parenthesised as the enabled form ... (audit3 A3-COL-10) */`.
- Severity: none (build-only, non-STAB configuration; fixed). Category: n/a. Nothing further to do (STAB_FIX_SEL is
  parenthesised in both configurations).
- Confidence: high.

## Extra finding from the spot-checks (not in the report)

### A3-COL-07 addendum: CZoneState::SetDamage 0x10007120 has a NaN-only difference too
- The report's row says "both paths, clamps and returned excess equal". For finite input yes; for NaN no.
- Original (queued path): `0131 fadd [esp+4] (l + damage); 0135 fcom 1.0; 013d test ah,0x41; 0140 jne -> 014a fstp; fld 0.0`
  = `rest = (l + damage > 1) ? l + damage - 1 : 0` (NaN -> 0). Ours (eos_final 0x10005a90): `0133 fcom 1.0;
  013b test ah,0x41; 013e jp -> 014a fsub 1.0` (taken for > and for unordered) = source DamageEffects.cpp:1029
  `if (l + damage <= 1.0f) rest = 0.0f; else rest = l + damage - 1.0f;` (NaN -> NaN returned).
- Severity: none for finite input (latent, same class as A3-COL-07). Category: reconstruction. Fix: write
  `if (l + damage > 1.0f) rest = l + damage - 1.0f; else rest = 0.0f;`. Confidence: high.
- Same class, already disclosed in the report's table: CSinkSweep::Message 0x10001ad0 (original `test ah,0x41; jne ->
  Random` = flotation > 0 ? 1.0 : random, NaN -> random; ours `jp -> 1.0`, NaN -> 1.0; source :294
  `if (m_fFlotation <= 0.0f) random else 1.0`). Confirmed NaN-only.

## "Known differences, re-confirmed (not new)": verdict per item

1. 53-bit-only precision exceptions (Constrain 0x100050b0, Push 0x10008c40, ImpulseOnSurface 0x1000b250, ImpulseBetween
   0x1000b400, CollidePair 0x1000b630, RayCollide 0x1000c8b0, CTerrainCollider::Collide 0x10014bf0, SweptSphere 0x100157b0):
   the LIST matches the docs (P6.md:59, 81, 95, 145-151; P7.md:89-93, 121, 174-185). The CONCLUSION "equal at the
   game's 24-bit x87 control word" is NOT ACCURATE as a statement about the game: `DoFrame` sets `_PC_64` every frame
   (SH3/Main.cpp:153 at v1.3 = byte-identical original; P7.md:184-185 and KERNEL_ASSESSMENT 9.4 assume D3D's
   single-precision word). The differential runs were made at 53-bit and 24-bit only; at 53-bit these eight differ by
   up to 1 ulp, and 64-bit is the same class (unrounded intermediates), so in the running game these are most likely
   live last-bit differences in collision response (impulses, constraint push, swept sphere). Severity: cosmetic
   numeric (1 ulp of float32 results), but they are not "no difference in game". UNSETTLED part: nobody ran them at
   64-bit (fpcw 0x037f), and whether a D3D call lowers the precision again inside a frame before the simulation runs
   was not traced. What would settle it: emucheck at fpcw 0x037f for these eight, and a look at the frame order
   (simulation before / after the first D3D call). The same caveat applies to the report's own "53-bit only" remarks
   (CollidePair normal reload, ImpulseBetween unrounded j, ImpulseOnSurface two-step rounding, BirdCtrl denormal note).
   I did not re-derive any of the eight.
2. Original bugs on both sides: ACCURATE for v1.3, with one HEAD update.
   - OnCollision reads COL_MASS(b) without testing b's body: original 0x10009c60 `00a8 mov ecx,[edi+0xc8]; cmp ecx,ebp;
     je` (a's body tested) then `00b6 mov edx,[ebx+0xc8]; 00c0 fmul [edx+0x58]` (b's body dereferenced untested);
     source SH3CollisionEffects.cpp:272 HEAD `if (COL_BODY(a) && COL_MASS(b) * e > 0.1f)`: still unguarded at HEAD
     (a null read at 0x58 if b has no rigid body; reachability not traced by me).
   - TerrainCollide wraps z with the longitude rule: SH3ColManager.cpp:831 `wrap |= WrapLon(iz);` (kept).
   - Explode reads geometry->radius before testing geometry and uses m_vLocal - p: SH3ColManager.cpp:1092 and
     :1102-1104. HEAD now guards the first under the master switch (:1091 `STAB_SEL(target && obj->geometry, target)`,
     COL-02); the local-minus-world direction is kept.
   - Collide2 walks only the first x column: StaticObject.cpp:496-497 `for (int &z = z0; ...)   // original bug (kept)`.
   Original side re-read by me only for OnCollision; the other three taken from the source and its comments.
3. SH3Controllers P5 FITTED rounding points: NOT RE-CHECKED (no disassembly of BirdCtrl::UpdateFlock / BumpMap::Action /
   SearchLightEffect::AfterRender by me). The BirdCtrl "53-bit only, denormal y" note is live at 64-bit too, still denormal-only.
4. SimData misbindings: ACCURATE. The code at 0x10015bf0 / 0x100162a0 / 0x10016b50 has the same instruction count as
   our `??4CCountry` (0x10015a30, 67 / 67 instructions), `??4CMission` (0x10015b80, 344 / 344) and `??0CCountry(const&)`
   (0x100169a0, 64 / 64) in eos_final; every differing line is register choice / scheduling of the EngAlloc size and
   rep movsd setup (same field offsets, e.g. +0x27ac / +0x27b4 / +0x27b8).

## Spot-check of "codegen-only" rows (17 rows, the least convincing ones; original vs eos_final, normalised diff)

| image | address | function | result |
|---|---|---|---|
| Collisions | 10001c80 | CanBreak | OK. Both arms re-read: g == 0 -> `d > 0.3` false; g != 0 -> `d / len > 0.1` false; constants 10, 0, -1, 0.1, 0.3, 100; only block order |
| Collisions | 10003600 | HitDamage | OK. Original read in full against the source: direct / splash hull damage, `!(dmg < FLT_MIN)`, max(0, -hp), ZoneDamage args, zone arm (SetDamage(dmg*factor, 0, type, 0), value sum, m_pHit else m_pObject, dir = dmg*100*m_vDir at +0x24), CanBreak, *1000, 2/mass cap, AddBreak (0, total, 0) |
| Collisions | 10007120 | CZoneState::SetDamage | NOT fully codegen-only: NaN-only difference in the returned excess (see addendum) |
| Collisions | 10001ad0 | CSinkSweep::Message | OK as the row says (NaN-only flotation test, confirmed) |
| Collisions | 1000efa0 | CZonesMesh::RayIntersect | OK. One line: `lea edx,[edx+eax+0x1c]` vs `[eax+edx+0x1c]` |
| Collisions | 1000fda0 | UpdateZones | OK. `cmp [edx+8],eax; jl` vs `cmp eax,[edx+8]; jg` |
| Collisions | 1000f2a0 | CZonesCtrlClass ctor | OK. All 75 pushed immediates / strings compared by content from both images, same order (property names, types, defaults); rest ebx/edi swap |
| Controllers | 10002020 | BirdCtrl::FindBirdGroup | OK. `cmp 1; jg` vs `cmp 2; jge`; one lea folded |
| Controllers | 1000a470 | Label::FindLabel | OK. One byte load (the terminator of "No") scheduled before a store to another address |
| Controllers | 1000ab80 | Lod::Action | OK. Two stores before instead of after `add eax,0x70` |
| Controllers | 1000b480 | MeshAnimation::Action | OK. eax / ecx for the EngAlloc sizes |
| Controllers | 1000c590 | CRadarView::DrawScale | OK. `(fh-2) vs d*h; test ah,5; jnp draw` and `d*h vs (fh-2); test ah,0x41; je draw`: same incl. unordered |
| Controllers | 1000d010 | CRadarView::Init | OK. `test; jle` vs `cmp 1; jge` arm order; Update(1.0, 5.0) on both sides (the `__real@3c0efa35` label on 0x3f800000 is a naming artefact of the inferred map) |
| SimData | 10004360 | CWaypointList::Load | OK. One store scheduled earlier; strings equal |
| SimData | 1000ac90 | SaveDestroyedNames | OK. `mov ebx,1` scheduling |
| SimData | 10014350 | CSimData ctor | OK. One push scheduled earlier |
| SimData | 10010980 | CRandomUnitGroup copy ctor | OK. Only vtable / string naming and one reload |

Caveat: the Controllers / SimData "ours" is the eos_final build (2026-11-25), i.e. the v1.3-level source (only
BirdCtrl.cpp changed between that build's commit and v1.3); HEAD has stage-2 edits in these files that I did not diff per function.

Not spot-checked although on my list: Break 10001e70, CrashDamage 10002e70, Sink 10005780, CCellGrid::GetRange 100135c0
(diff looked like x87 / push interleaving only, not read to the end), CStaticObject::BeforeRender 10013f60 (the
report itself only skimmed it), RayTracedHalo::BeforeRender 1000d4e0, FilterMissionByDates 10008280.
The one miss among 17 (SetDamage) is of the NaN-only class, so the report's table held for finite-input behaviour
in everything sampled, but its NaN statements should not be relied on.

## One line per finding

- A3-COL-01: CONFIRMED, wrong behaviour (visible, non-deterministic debris impulse after grounding), reconstruction; original stores the hit normal to h+0x24 (m_vDir), ours to h+0x18, ZoneDamage reads +0x24.
- A3-COL-02: CONFIRMED-DIFFERENT, wrong behaviour (visible gameplay), reconstruction (optional B switch, default off); original's key is "(null)ForceMultiplyer" so the factors stay 2/1/1; stock cfg has Ammo 4.0 / Fuel 0.5, so ours is x2 force / x2.8 radius for ammo (not weaker) and x0.5 / x0.35 for fuel; GWX 1.5 / 0.5.
- A3-COL-03: CONFIRMED, cosmetic (log text), reconstruction; original logs the key buffer, ours the effect name.
- A3-COL-04: CONFIRMED, cosmetic (last bit), reconstruction; (dz2+dy2)+dx2 vs (dx2+dy2)+dz2.
- A3-COL-05: CONFIRMED (association only; "low not rounded" is no difference), cosmetic, reconstruction.
- A3-COL-06: CONFIRMED, cosmetic (1 ulp, transient), reconstruction; second inlined UpdateCenter grouping.
- A3-COL-07: CONFIRMED (5 of 6 disassembled) plus one more instance found (SetDamage), none / latent (NaN only), reconstruction.
- A3-COL-08: CONFIRMED, latent, reconstruction; `zones` uninitialised on the m_pZone-preset path, argument unread for type 1.
- A3-COL-09: CONFIRMED, none, reconstruction (leave).
- A3-COL-10: CONFIRMED at 92adcbb, already fixed at HEAD (Stability.h:82 `(orig)`), none.
- Known differences: bug list and SimData misbindings accurate; the "equal at the game's 24-bit control word" premise for the eight precision exceptions is wrong (the game runs _PC_64): UNSETTLED until run at 64-bit.

---

## 4.8 Verification of audit3 dll_kernel_envsim_sound.md (A3-KES-01 .. 07, known items, notes, spot-check)

Method: own capstone script (`audit3_verify\kes\dz.py`) on the original images (`E:\SH3\vanilla\steam\{Kernel.dll,EnvSim.act,Sound.act}`)
and on the builds the audit used (`build\fix_env2\kernel`, `build\fix_env2\envsim`, `build\native_final\sound`, with their maps).
Sources read at HEAD (the cited statements are unchanged since v1.3 unless said). Nothing was built or executed.

### A3-KES-01: CPlaylist::PrepareSound stores the track index where the original stores its second argument
- Verdict: **CONFIRMED-DIFFERENT** (the code difference is real; the report's effect description is wrong in mechanism and
  overstated: with stock data there is no effect at all).
- Evidence, original (Sound.act 0x10001ae0; edi, ebx, ebp, esi are pushed before this point, so arg1 = [esp+0x14], arg2 = [esp+0x18]):
  ```
  10001bab  mov eax, [esp+0x14]          ; i  (file name m_pFiles[i])
  10001bf7  mov eax, [esp+0x18]          ; second argument
  10001c07  mov [esi+0x2b0], eax         ; s->m_n2B0 = arg2
  10001c4e  mov ebx, [esp+0x14] / 10001c58 mov [ecx+ebx*4], esi   ; m_ppSounds[i] = s
  ```
  Ours (build\native_final Sound.act 0x10001c70): `10001c82 mov ebp,[esp+0xc]` (i) ... `10001d96 mov [esi+0x2b0], ebp`.
  Source HEAD = v1.3, `Sound/Playlist.cpp:54` `void CPlaylist::PrepareSound(int i, int)` and `:80` `s->m_n2B0 = i;`.
- Callers (original, all three; our source passes the same values):
  - PrepareThread 0x10001e50: `10001e5a push 1 / push eax(i) / call 0x10001ae0` (CPL_THREAD) -> 1 (`Playlist.cpp:158`)
  - Prepare 0x10002490, mode 2 (CPL_UPDATE): `100024b2 push 0 / push edi / call` -> 0 (`Playlist.cpp:564`)
  - Prepare, mode 0 (CPL_IMMEDIATELY): `100025bf push 1 / push ecx / call` -> 1 (`Playlist.cpp:533`; at HEAD with Stability on,
    KRN-41 routes mode 1 here too, still 1)
- Consumer: +0x2b0 is read at three places in the original (0x10001448 and 0x10007d26 copies; 0x10007e49 SoundSourceCtl::Create,
  which pushes it as the 6th argument of the CSSource constructor 0x10005130). In the constructor (original):
  `1000530a cmp [ecx+0x18],eax / ja` (file longer than 16 s?), else `1000531d mov ebp,1` (prefill forced);
  long file: `1000538e mov ebp,[esp+0x4c]`; `10005479 cmp ebp,ebx / je -> mov [esi+0x178],0 ; call Clear (0x10004970)`,
  else `push 1 / push 1 / call Rewind (0x10004730)`. So it only matters for files longer than 16 s (Sound.cpp:560-618, same).
- What "no prefill" really does. A playlist starts its track with `SoundSourceCtl::Play(true, ..)` -> state 2 -> `CSSource::Restart`
  (SSource.cpp:578, :821), NOT `CSSource::Play` (that is only state 4 = Resume). Restart (original 0x10004ed0):
  `10004f48 mov al,[esi+0x29] / test / jne -> skip` ... `push [esi+0x178] / push 1 / call Rewind`: it refills only when m_b29 is 0,
  and the constructor sets m_b29 = 1 (`10005187 mov byte [esi+0x29],1`). So a non-prefilled long track starts on the cleared
  (silent) 2-second buffer; the first streaming refill (`Rewind(false,1)` from SoundSourceCtl::Action, Sound.cpp:189-246) fills the
  SECOND half. Result: about 1 second of silence, then the track from its beginning. A prefilled track starts at once.
  The report's "first decode moves to CSSource::Play() on the caller's thread" is not what happens on the playlist path.
- The behaviour difference per case (long files only):

  | PreloadMode | track | original prefill | ours | difference |
  |---|---|---|---|---|
  | 0 / 1 (immediate / thread) | 0 | 1 | 0 | ours: ~1 s of silence before track 0, no 2-s decode at prepare |
  | 0 / 1 | >= 1 | 1 | i (non-zero) | none |
  | 2 (update) | 0 | 0 | 0 | none |
  | 2 | >= 1 | 0 | i (non-zero) | ours: 2 s decoded synchronously in Prepare (main thread); m_n178 = 1, so IsLoaded/WaitLoaded are true at once (no 0x82/0x84 wait); the track starts WITHOUT the original's ~1 s silent lead-in |

- Reachability with data (the auditors did not have it):
  - Stock 1.4b: 19 "SoundPlaylist2" controllers in data (scene.dsd "Animations.Seagulls.Seagull", 18 Terrain\Locations\*.dsd
    "Ambient.ShipSirens.ShipSiren"), all PlayMode 2, Preload 1, PreloadMode 0, WaitMode 0; their files are Seagull_0..6.wav
    (1.2-2.8 s) and ShipSiren_01..05.wav (3.9-7.8 s): all under 16 s, prefill is forced to 1 -> no difference.
  - The only code-created playlist is the gramophone (SH3Sound/SdMusic.cpp:134-150: Directory "Gramophone", PlayMode 1, Preload 0,
    PreloadMode 2, WaitMode 1). Stock data\Sound\Gramophone holds ONE file (Gramophone1.mp3) = track 0 in mode 2 -> prefill 0 on
    both sides -> no difference.
  - => With stock data A3-KES-01 has no observable effect. The music proper (SdMusic states) does not go through CPlaylist.
  - It shows as soon as the Gramophone folder has 2 or more tracks (the usual way players add music; GWX ships 28 .ogg + the
    mp3 = 29 files): every track but the first found starts about 1 s earlier than in the original (no silent lead-in, no load
    wait) and its first 2 s are decoded inside Prepare. Audio content is the same. A mod playlist in a .dsd with mode 0/1 and a
    first file over 16 s would get a 1 s lead-in the original does not have (none in stock or GWX data: GWX has the same
    kind of 21 seagull/siren playlists, all mode 0).
- Corrected severity: wrong behaviour, barely audible (start timing of gramophone tracks when user/GWX tracks are present); none
  with stock data.
- Category: reconstruction (restore, no switch).
- Proposed fix: `Playlist.cpp:54` `void CPlaylist::PrepareSound(int i, int prefill)` and `:80` `s->m_n2B0 = prefill;`; correct the
  comments that say the argument is unread (Playlist.h:128, Playlist.cpp:533, re/docs/sound.md:216/345, docs/dll-rebuild/P11.md:165).
  The header's name "threaded" is misleading: it is the CSSource prefill flag (1 = decode now, 0 = CPL_UPDATE decodes per frame).
- Confidence: high on the code difference and the caller values (read on the original bytes); high on the data survey (all .dsd/
  .dat/.sim/.zon/.cam/.val under stock data and GWX scanned for PreloadMode); medium-high on the "1 s silent lead-in" (derived
  from the original's Restart and constructor disassembly plus our Rewind source; Rewind 0x10004730 and Clear were not
  re-disassembled, nothing was run).

### A3-KES-02: MSAA: withdrawing the request while the target is active stops the resolve (our code, latent)
- Verdict: **CONFIRMED** (latent, not reachable from the game at HEAD).
- Evidence (HEAD): `Kernel/KernelImpl_D3D.h:156` `#define MS_PRESENT() if (MsRequest) MS_Frame();`, used at `OTLENG_dx.CPP:747`
  right before `Present`. `MultiSample.cpp` SetMultiSampling: `MsRequest = ms::NormalizeRequest(samples); ... if (!MsActive) MsStatus = ...`:
  it neither destroys the target nor keeps the hook alive. MS_Frame is the only place that StretchRects MsTarget into the back
  buffer; the device's render target stays MsTarget (only Destroy(), called from MS_BeforeReset / MS_Close, both gated on MsActive,
  puts the back buffer back). So after SetMultiSampling(0, q) with MsActive != 0, Present shows the last resolved back buffer until
  the next ResetDevice. `MultiSample.h:14` documents 0 = off as a valid call, so the contract invites it.
  A second, smaller hole of the same kind (not in the report): a changed non-zero count while active is ignored until the next
  reset (Create() returns early on MsActive); harmless, only "not applied".
- Reach: the only caller in the tree is `Modernization/Modernization.cpp:189-204` RequestAntiAliasing: it returns before the call
  when `g.cfg.antiAliasing <= 0` and calls `set(g.cfg.antiAliasing, 0)` once. No other source references the export.
- Corrected severity: latent (frozen picture if a future caller turns MSAA off at run time).
- Category: defect in our own stage-2 addition (A-like; no original behaviour involved, no switch needed).
- Proposed fix: `#define MS_PRESENT() if (MsRequest | MsActive) MS_Frame();` and in MS_Frame, when `MsActive && !MsRequest`:
  resolve this frame, then Destroy() and set MsStatus = KERNEL_MS_OFF. Mind MultiSample.cpp's note on the LTCG inline budget:
  the macro change adds one load to PresentFrame only.
- Confidence: high (source reading of all hooks); not run.

### A3-KES-03: SoundSourceCtl::IsEnded compares floats where the original compares their bits
- Verdict: **CONFIRMED-DIFFERENT, and much worse than reported.** The report says the two differ "only for NaN and +0 against -0".
  That is wrong: ours compares a ROUNDED float with an UNROUNDED x87 value, so at 53- or 64-bit x87 precision (the game's frames:
  `SH3/Main.cpp:156` DoFrame `_controlfp(_PC_64, _MCW_PC)`, same in the original sh3.exe) ours returns false at the end of almost
  every sound, where the original returns true.
- Evidence, original (Sound.act 0x10008170): both results are stored as floats, then their bits compared:
  ```
  10008187  call 0x10004e30            ; GetPlayPos
  1000818c  fstp dword ptr [esp+4]
  10008196  call 0x100045a0            ; GetPlaySize
  1000819b  fstp dword ptr [esp+8]
  1000819f  mov ecx,[esp+4] / mov edx,[esp+8] / xor eax,eax / cmp ecx,edx / sete al
  ```
  Ours (build\native_final Sound.act 0x10008070; the same bytes are in today's build\b_full\Sound.act at 0x10008418):
  ```
  10008083  call GetPlayPos
  10008088  fstp dword ptr [esp+4]     ; pos rounded to float
  10008092  call GetPlaySize           ; size stays in st0, NOT rounded
  10008097  fld dword ptr [esp+4]
  1000809b  fucompp / fnstsw ax / test ah,0x44 / jp -> return 0
  ```
  GetPlaySize ends `fdivp st(1) / pop ecx / ret` (ours 0x100045f9, original the same shape): it returns the quotient
  bytes / bytesPerSec at the current precision control. At the end of a sound GetPlayPos returns the SAME quotient
  (Sound.cpp:409-411: `m_nPlayPos / m_nBytesPerSec` with m_nPlayPos = the stream size, or `return GetPlaySize()` when stopped).
  Original: float(q) == float(q) -> true. Ours: float(q) == q -> true only when q is exactly representable in 24 bits.
  Source HEAD `Sound/SSource.cpp:494-501`: `float pos = ...; float size = ...; return pos == size;` (flags /O2, no /Op:
  Sound/build.json), so cl keeps `size` in the register.
- Data: of the 211 .wav files in stock data\Sound, 5 have a float-exact length; all 12 playlist files (Seagull_0..6, ShipSiren_01..05:
  e.g. 122600 / 44100) are inexact. So at 64-bit (and 53-bit) precision IsEnded() stays false for them in our build.
- Consumers: `CPlaylist::Update` (Playlist.cpp:515: `if (!IsEnded()) { if (s->m_pSound && (!s->m_b298 || !m_bStreamed)) return; }`
  -> PlayNext is never reached) and `CPlaylist::Message` case 5 (Playlist.cpp:700). Expected symptom in our Sound.act when the
  call runs at 53/64-bit precision: a playlist plays its first track and never advances (seagulls: one cry; harbour ship sirens:
  one; gramophone: no next track / no repeat). IsEnded is virtual slot [27] of an exported class; callers in other images through
  the vtable were not searched.
- What decides it: the x87 precision control at the time Sound.act controllers run. If it is 24-bit (D3D9 sets that at CreateDevice
  without D3DCREATE_FPU_PRESERVE) the quotient is rounded to 24 bits by the divide and both builds agree; the game sets 64-bit at
  the top of every frame, so after the first DoFrame it should be 64-bit. I did not run anything: the instruction difference and the
  arithmetic are certain, the precision in force is from source reading (and the lead's note). A 10-minute listening test (seagulls
  in harbour, gramophone with 2 tracks) or a debugger look at the control word in IsEnded would settle the visible effect.
- Corrected severity: wrong behaviour (audible: playlists do not advance), conditional on 53/64-bit precision; the NaN / -0 point of
  the report is real too but irrelevant.
- Category: reconstruction (restore, no switch).
- Proposed fix (also restores the NaN / -0 behaviour): compare the bits as the original does, e.g.
  `float pos = m_pSound->GetPlayPos(); float size = m_pSound->GetPlaySize(); return *(int *)&pos == *(int *)&size;`
  (or volatile floats). Then re-check the object code: both results must be stored (`fstp dword`) before the compare.
- Confidence: high on the code and the arithmetic; medium on the in-game effect (precision mode not measured). The earlier audit
  (and re/docs/sound.md:93, P11) missed this because the compare was judged by its form, not by the rounding of its operands; other
  "codegen" verdicts on float compares deserve the same question (see the spot-check).

### A3-KES-04: sObject::RecCloneSubHierarchy sums the child translation in another order
- Verdict: **CONFIRMED** (as reported).
- Evidence: original Kernel.dll 0x1000ec1a-0x1000ec49 (inlined ComposeTransform, rows y and z):
  `fld [eax+0xc] / fmul [ecx+0x24] / fld [eax+0x10] / fmul [ecx+0x28] / faddp / fld [eax+0x14] / fmul [ecx+0x2c] / faddp / fadd [eax+0x28]`
  = ((m10*t0 + m11*t1) + m12*t2) + T1 (row x at 0x1000ebf6 is (m01*t1 + m02*t2) + m00*t0 + T0).
  Ours 0x1000eba0 calls `ChangeParent` (0x1000ebd6) -> out-of-line ComposeTransform 0x100044d0:
  `fmul [ecx+0x28] ... fmul [ecx+0x2c] / faddp / ... fmul [ecx+0x24] / faddp / fadd [eax+0x28]` = ((m11*t1 + m12*t2) + m10*t0) + T1.
- At the game's 64-bit precision the two sums differ only in the last bits of the extended result and then round to float: a 1-ulp
  difference of world.t is possible but rare (the audit measured 0 of 300 at 64-bit, 145 of 300 at 24-bit; not repeated here).
- Corrected severity: none / cosmetic (1 ulp of a translation that the next transform update recomputes; that recomputation was
  not traced by me either).
- Category: reconstruction (documented FITTED choice). Fix: none needed; correct K3.md:69 "bit-exact world transforms" to
  "bit-exact except the 1-ulp sum order of rows y/z".
- Confidence: high on the disassembly; the measurement is the audit's.

### A3-KES-05: sCamera::LowRender sums the mirror determinant in another order
- Verdict: **CONFIRMED** (as reported).
- Evidence: original 0x100130df-0x100130f5: `fld [esp+0x48] / fmul st(1) / fld [esp+0x44] / fmul st(3) / faddp / fld [esp+0x40] /
  fmul st(4) / faddp / fcomp 0.0` = (m22*n2 + m21*n1) + m20*n0. Ours (0x10012b90 + same offset, 0x10012fdf-0x10012ff5):
  `fld [esp+0x44] / fmul st(2) / fld [esp+0x40] / fmul st(4) / faddp / fld [esp+0x48] / fmul st(2) / faddp / fcomp 0.0`
  = (m21*n1 + m20*n0) + m22*n2. The three cross products before it use the same slots and the same operands on both sides
  (operand order of commutative products differs only). The stack positions were re-derived by hand (st0 = n2, st1 = n1, st2 = n0).
- Effect: only the sign against 0 is used; it can differ only for a determinant within rounding of 0 (degenerate transform).
- Corrected severity: none. Category: reconstruction (LTCG association; no source change can be recommended, the source has the
  original order). Fix: none; note in K4.md that LowRender is not bit-identical in this sum.
- Confidence: high.

### A3-KES-06: precision-only differences in EnvSim
- Verdict: **CONFIRMED** for the three rows I re-read on the bytes; the other four accepted on a source-level argument only.
- Checked on the bytes:
  - `EnvDate::JulianDay`: original 0x10007643-0x10007656 `fld [jd] / fadd [d] / faddp st(1) / fadd [b] / fsub 1524.5`; ours
    0x10007863-0x10007874 `fadd / fadd / fadd / fsub` in the order floor, jd, then the two argument-area doubles. Note the function
    itself sets 64-bit precision and round-to-nearest right before (`_controlfp(0,0x300); _controlfp(0,0x30000)`, both images):
    three of the four terms are integers, so the orders differ by at most 1 ulp of the extended sum.
  - `SEnvMgr::RandomWeather`: original 0x10009a57 `fst dword [esp+0x20]` ... 0x10009a6e `fstp st(0) / fld 1.0 / fsub dword [esp+0x20]`
    (1 - (float)year, southern hemisphere), ours 0x10009c74 `fsubr dword [1.0]` on the unrounded value. Relative 6e-8, then stored
    as float (+0x3e4) and used further on the stack. Ours also stores the latitude degrees to a double and keeps computing
    (`fst qword [esp+0x18]`, a store without reload: no effect).
  - `ShipWake::Action`: original 0x1000ffe7 `fsub [ebp+0xc8] / fstp dword [esp+0x24]` ... `fld [esp+0x2c] / fmul dword [esp+0x24]`
    (z difference rounded to float before * 1/dt; x and y are not rounded), ours `fsub [ebp+0xc8] / fmul st(1)`. At most 1 ulp of a
    velocity that is then smoothed by 5 % per frame.
- Not re-read on the bytes: Nutation, MoonEquatorial (a double store/reload against an extended register inside trigonometric
  series: 1e-16 relative), SEnvMgr::Init (clamp `if (alt < min) alt = min`: comparing the unrounded or the rounded product gives
  the same final value, because rounding is monotone and the only disputed case is rounded == min), EnvColors::FindWeather (the
  audit's own argument; I agree from the source: `f = weather - *lo` is exact for unclamped lo).
- Corrected severity: none. Category: reconstruction (no action). Confidence: high for the three, medium for the four.

### A3-KES-07: compare forms that differ only for NaN
- Verdict: **CONFIRMED** (all four re-read on both images; in each, the operands are the same values with the same rounding on
  both sides, so unlike KES-03 only the unordered case differs).
  - DeltaT: the SECOND compare with 948.0 (original 0x1000638c `fcom 948 / test ah,1 / jne`, ours 0x1000659c `test ah,5 / jnp`);
    the first one (`test ah,5 / jp`) is identical. The 1620 and 2000 tests have other jump forms with the same ordered outcome.
  - SEnvMgr::UpdateSun: original 0x10008bf2 `test ah,1 / jne` then `fdiv [esi+0xec]` on fall-through; ours 0x10008dc2
    `test ah,5 / jp` then `fdiv [esi+0xf0]` on fall-through (branches swapped consistently).
  - VisualDamage::OnHit: original 0x10012d0e `fld [esi+edx*8] / fcompp / test ah,5 / jnp`, ours `fadd / fcomp [esi+edx*8] /
    test ah,0x41 / jp` (expression unrounded on both sides).
  - CPlaylist::Action case 0x84: original 0x10002c9e `fcomp [esi+0x358] / test ah,1 / jne`, ours 0x1000320e `test ah,5 / jp`
    (both compare the unrounded `m_fTime + dt` kept by `fst`).
- Corrected severity: none (NaN only). Category: reconstruction, no action. Confidence: high.

## "Known before this audit, confirmed"

### KNOWN-1: sCamera::LoadModelViewMatrix texgen translation sum order (KERNEL 0x10012a90)
- Verdict: **CONFIRMED** as described. Re-derived from both listings (esi = the Transform3D, m at +0..+0x20, t at +0x24/28/2c):
  - x (stored [..+0x4c], negated): original and ours both (m10*t1 + m20*t2) + m00*t0.
  - y ([..+0x50], negated): original (m21*t2 + m01*t0) + m11*t1; ours (t1*m11 + m21*t2) + t0*m01.
  - z ([..+0x54]): original (m02*t0 + m12*t1) + m22*t2; ours (t0*m02 + t2*m22) + t1*m12.
  The three negated rotation entries (+8, +0x14, +0x20) are stored the same on both sides; nothing else differs in the listing.
- Severity: none (1 ulp of the texgen matrix translation, rare at 64-bit precision). Category: reconstruction, documented (K4). No fix.
- Confidence: high.

### KNOWN-2: sTransform3DController::Action calls ActionComposeOriginal (KERNEL 0x10005310)
- Verdict: **CONFIRMED-DIFFERENT in one detail**: the helper has the original's sum ORDER in both compositions (checked term by
  term: first x = (m01*t1 + m02*t2) + m00*t0 + T0, y/z = (m?0*t0 + m?1*t1) + m?2*t2 + T; second x = (m02*t2 + m01*t1) + m00*t0 + T0,
  y/z = (m?2*t2 + m?0*t0) + m?1*t1 + T), but our helper (0x1001c980, ActionOrder.obj) spills every partial sum to a DOUBLE
  (`fstp qword [esp+0x1c]` / `fadd qword [esp+0x1c]`), where the original keeps them in the x87 register. At 24- and 53-bit precision
  that is exact; at the game's 64-bit precision the partial sums are rounded to 53 bits first, so the float result can differ by
  1 ulp in rare double-rounding cases (order of 1 in 2^29 per component; the audit's 0 of 1,200 at 64-bit is consistent with that
  and does not prove bit identity).
- Severity: none. Category: reconstruction (FITTED helper). No fix needed; if bit identity at 64-bit is wanted, the helper's
  temporaries would have to be long double / kept in registers.
- Confidence: high on the listing; the emulation numbers are the audit's.

## "Notes on the reports and docs"

- NOTE-1 (report entry `??1CMp3File@@UAE@XZ` at 0x10006320 is really OggRead): **CONFIRMED.**
  `re/progress/sound/silenthunter3/src/Sound/SoundFile.json` has `"address": "10006320", "line": 621, "symbol": "??1CMp3File@@UAE@XZ",
  status DIFF, size 41`; line 621 of SoundFile.cpp is the annotation of the static `OggRead`, and the original bytes at 0x10006320
  are OggRead (`mov ebx,[esp+0x14]` ds / `mov edi,[esp+0xc]` ptr / `sub eax,esi ; xor edx,edx ; div ecx` / `rep movsd`). Ours is at
  0x10006530 (map `?OggRead@@YAIPAXII0@Z`): same instructions, the two "return 0" exits placed differently. The claim about the
  CMp3File scalar deleting destructor being identical was not re-checked.
- NOTE-2 (layer3 ".rdata#3 contents" relocation errors are layout only; tables equal): **NOT RE-CHECKED** (I did not compare the
  tables). Nothing I read contradicts it.
- NOTE-3 (ENVSIM_CP gate blocks in SEnvMgr::Animate): **CONFIRMED by source**: `EnvSim/SEnvMgr.cpp` blocks under `#ifdef ENVSIM_CP`
  test `g_cpEnvSim.foggyStorms`, `g_cpEnvSim.randomFirstPeriod`, ... first (lines 2518-2610 at HEAD). The equivalence of Animate
  with the gates 0 was not re-derived by me.

## Spot-check of "codegen" rows (13 rows; picked for float compares / rounding points, the class that hid KES-03)

| Image | Address | Function | Result | What was looked at |
|---|---|---|---|---|
| Sound | 10001cb0 | CPlaylist::IsLoaded | codegen OK | whole listing; float compares identical (same operands, same rounding), only the "return 1" block moved |
| Sound | 100080d0 | SoundSourceCtl::ApplyVolume | codegen OK | constant is double 0x3f847ae140000000 = (double)0.01f exactly; same multiply order |
| Sound | 10007d80 | SoundSourceCtl::Create | codegen OK | same constant; `fmul st(1)` + later `fstp st(0)` against `fmulp` |
| Sound | 10004e30 | CSSource::GetPlayPos | codegen OK | m_nPlayPos signed, divisor with the unsigned +2^32 fix on both sides; quotient returned unrounded on both sides |
| Sound | 10002870 | CPlaylist::PlayNext | codegen OK | all float compares identical; only `dec eax` against `cmp eax,1` |
| Sound | 100084d0 | SoundSourceCtl::Action | codegen OK | all 28 differing lines: state 4 -> CSSource::Play, else Restart on both sides (the report says "inverted branch"; both use `jne` with the blocks laid out consistently), m_b2D0 = 0 block moved, pitch passed through a temp |
| EnvSim | 10007380 | EnvDate::SetZone | codegen OK | original compares the reloaded float, ours the register; every term is an integer below 2^24, so no rounding exists |
| EnvSim | 10009150 | SEnvMgr::UpdateWaves | codegen OK | both limiters traced on the raw listings incl. the x87 stack depth: same d = target - cur, same unrounded abs(d) against dt*0.1, same sign test (ours on the float-rounded d: sign unchanged); ours keeps the second floor() result in the register (an integer, float-exact) |
| EnvSim | 100127f0 | VisualDamage::AfterRender | codegen OK | products of the same two floats stored once and reused instead of recomputed: same bits |
| Kernel | 1000fe30 | sCamera::Pick | codegen OK | ray origin/direction stores and the three hit-point products: same operands, each rounded once at its store |
| Kernel | 100125d0 | sCamera::EnableTexGen | codegen OK | projected-mode column copy: `fst [..+0x2c]` + `fstp [..+0x28]` stores the same value the original copies by `mov` |
| Kernel | 100142f0 | sCamera::ProjectToViewport | codegen OK | whole listing; 1.0 loaded before instead of after the z test, same paths |
| Kernel | 100139d0 | sCamera::RenderStripList | codegen OK | the sums are (a*b + c*d) + e*f on both sides with the first two products swapped (commutative): bit-identical |

No further behaviour difference found in the 13. One by-product, not a reconstruction difference: `CPlaylist::Action`'s
"no decode progress" test (`before == GetPlayed()`, original 0x10002b90 and ours alike: `fstp dword [esp+0x10]` ... `call GetPlayed /
fld dword [esp+0x10] / fucompp`) compares a rounded float with an unrounded quotient in the ORIGINAL as well, so at 64-bit precision
that test rarely fires in the original game either. It shows the pattern is real in this code base and that IsEnded's integer
compare in the original is what makes "ended" work there.

## Summary of corrections to the report
- Headline "one real behaviour difference" is wrong: there are two in Sound.act. A3-KES-03 (IsEnded) is a real one at the game's
  x87 precision and is the more audible of the two; A3-KES-01 has no effect with stock data.
- The audit's "NaN / -0 only" class should be re-read with one question per float compare: are both operands rounded at the same
  point in both builds? (KES-07's four rows pass that test; the 13 spot-checked rows pass it.) Not re-read by me for this
  question: the remaining ~150 rows, in particular the Sound and EnvSim functions that were not executed by the audit.
