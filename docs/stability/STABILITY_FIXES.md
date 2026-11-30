# Stability fixes: cause, trigger and fix of every category A bug

Status: review of 2026-11-26/27, read-only (no source changed). It covers every category A entry of [BUG_AUDIT.md](BUG_AUDIT.md), the entries the behaviour review moved to category A ([GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md), "Not visible to players"), and the Kernel bugs K1-K7 (GROUNDWORK.md section 4). Each entry was re-checked in the source; stock Steam 1.4b data was used where it decides whether a path is reachable. Category A fixes take no ini switch: they remove a crash, hang, corruption or leak and keep the original behaviour in every case that does not fault.

How a fix is written without changing the reference build: [WRITING_FIXES.md](WRITING_FIXES.md). Per-entry status: [FIX_STATUS.md](FIX_STATUS.md).

This is the work plan for the fixes. Entries are grouped by the class of their cause, because one technique (a bound, a null test, an atomic write) fixes a whole class at once. "Test" says how each fix can be checked.

## Progress

| Date | Done | Verification |
|---|---|---|
| 2026-11-27 | Our own code: KRN-13 (MSAA query table grows), KRN-60 (wolfpack markers checked against the mission's unit list), KRN-62 (bounded string compares), KRN-65 / KRN-66 (per-camera view and layout state), MP-22 (header IsNil = the DLL's), MIS-74 (misleading names corrected in comments and docs: a rename would touch 126 uses), SH3A-61 (view arrays sized to their use; the two aliased cases m_2760/m_278c and m_1da452/m_1da463 are noted for the port: unions in the PCH headers change the vanilla exe's bytes) | -Mode vanilla sh3.exe byte-identical (9914dace...); -Native cp+mod build, Kernel and 26 DLLs check PASS; native tests (CommunityPatches incl. new short-string cases, Modernization, Kernel MSAA) pass |
| 2026-11-27 | The master switch ([Stability] Enabled, Stability/Stability.h: STAB_RET / STAB_RETV / STAB_DO / STAB_SEL on existing lines; exe export SH3_StabilityEnabled; build_cp.py every mode, build_dll.py --stability except -Mode vanilla). First fixes: UI-01 (chat hang), UI-03 (camera tag stack write, CameraManager.act) | vanilla sh3.exe byte-identical with the fixes in the source; -Native build: exe exports, CameraManager imports the lookup, Kernel + 26 DLLs check PASS |
| 2026-11-27 | Saves and files: MP-03 / MP-04 / MP-05 (in-mission save set written to .tmp, replaced only when complete; save.tmp reopened after a failure); the GROUNDWORK section 4 save bugs (ids GW-<function>): GW-SaveFileAs (CIniFile writes a temporary, MoveFileExA replace), GW-DeleteFiles (exact <name>.* / crew_config_<name>.* match, cwd restored), GW-GetSavedFilesPerPatrol (100 saves, only names that fit), GW-SaveCareerGame (101st save refused), GW-LoadCrewFile (also LoadCrewConfig), GW-CMsgList::Load, GW-NewSection, GW-CreateIniData (long lines cut, not the file; path bounds), GW-SetPrivateProfileString; KRN-22, MIS-24, MP-108, MP-114, GA-13, SH3A-30, KRN-04 | each batch: vanilla sh3.exe byte-identical and its DLLs; -Native Kernel + 26 DLLs check PASS; native tests (Stability file helpers 30 checks; FileManager --stability incl. test_fm_inifile_stab) |
| 2026-11-27 | Parallel round: seven module agents (P1-P7) and a cross-module pass (PX) applied the rest of the fixable list; per-entry status in [FIX_STATUS.md](FIX_STATUS.md) (405 fixed, some partly; 29 not fixed with reasons; 2 moved to B). Integration found and fixed three exe-link effects in build_cp.py (an ICF fold keeping an unordered copy; a function-local static renamed by the added blocks; associative data) and two rules (no new import references from an exe TU: Stability.cpp StabFileSize / StabFileExists; no large static data in a DLL); stabcc.py checks per TU | vanilla sh3.exe byte-identical; -Native: no reference symbol moved, import table identical, Kernel + 26 DLLs check PASS; native tests pass |
| 2026-11-27 | Native only, relaxed rules ([WRITING_FIXES.md](WRITING_FIXES.md)); save-compatibility review ([SAVE_COMPAT_REVIEW.md](SAVE_COMPAT_REVIEW.md)) and its fixes (H.sie record 1 kept, long paths, MP-04 order); phantom saves (StabCleanSaveLeftovers); round 2 (R1-R4) fixed 23 of the 29 entries the first round left, the rest below | sh3.exe links (5 new imports, listed), Kernel + 26 DLLs check PASS; re/tests and every native suite pass; not yet run in the game |
| 2026-11-27 | Category B round (B1-B6): 97 [Stability] switches and 2 [Stiebler] options, the user's defaults ([GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md)); SIM-15 and MIS-70 not applied; the category A parts of SH3A-47, SIM-207, MIS-63, COL-96, K-Controllers and GD-20 fixed without a switch | sh3.exe links (exports + SH3_StabilitySwitch), Kernel + 26 DLLs check PASS; re/tests and the native suites pass (game/gameinfo and game/Sea fail to link since v1.0); not yet run in the game |
| 2026-11-27 | UI-12 round 3: the remaining 66 sprintf sites that take a localised menu string as the format (SH3/Pages, mostly PageBarracks and PageUboat) checked with the new StabFmtCut (sh3commands/StabFmt.h: plain text for a NULL or mismatched format, a cut instead of an overflow); the RadioReports 0x103b conversion corrected (a %s grid name) | the kinds of every literal-id site checked against the stock en/de/fr strings (all accepted, so stock output is unchanged); sh3commands native tests (StabFmtCut cases) pass; sh3.exe links |
| 2026-11-27 | Second audit of the stage-2 diff (docs/stability/audit2/): the confirmed findings fixed, most of them defects of our own stage-2 fixes (ids A2-EXE, A2-SIM, A2-CPK, A2-MP, A2-B); three mission-logic switches set to default 0 | per finding in audit2/fixes_*.md; entries in the cause classes below |
| 2026-11-27 | Third audit (docs/stability/audit3/): the whole source and the DLLs compared with the original again. Reconstruction errors restored (section Reconstruction corrections), category A bugs of the original game fixed under Enabled (ids A3-G1, A3-G2), defects of the second round fixed (A3-FIX, A3-SIDE), new category B switches ([GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md)); then a review of that round (A3-REV) | audit3/verification.md, fixes_*.md, review.md; not yet run in the game |
| 2026-11-28 | Documentation: the 91 entries of the second and third audits and the GW-* save bugs added to the cause classes, the section Reconstruction corrections (7 entries) added, one FIX_STATUS.md row per id in the code | doc coverage script: every id of the stage-2 code maps to an entry |


## Not applied after both rounds (2026-11-27)

MP-20 and MP-13 are implemented since, each behind its own switch, default off (they change saves).

| ID | What | Why not applied | Severity |
|---|---|---|---|
| [MP-20](#mp-20) | MessageNet silently drops a message bigger than its ~1 KB send stream; an object whose save state is that large reloads without it | implemented 2026-11-27 behind `[Stability] FixLargeMessages`, default 0: a save that holds such a message cannot be read by the original game ([GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mp-20)) | unknown, possibly moderate: the drops are counted and logged (`MP-20` lines in MPStability.log) |
| [MP-13](#mp-13) | messages sent while a save is written go to its `.isf` instead of the running log | implemented 2026-11-27 behind `[Stability] FixSaveWindowMessages`, default 0: it changes what a save contains ([GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mp-13)) | low: a diagnostic logs it (`MP-13`) |
| [MIS-68](#mis-68) | contacts keep raw unit pointers; a unit deleted without notifying the contact manager would crash a save or the periscope view | needs a unit-deletion hook across SimData.dll and sh3.exe | low as far as known: no unhooked deletion path is known |
| [MP-118](#mp-118) | received multiplayer messages queue without a limit while the messenger does not pump | a cap would drop real game messages | low (multiplayer only); the queue length is logged as it grows |
| [GB-11](#gb-11) | the session page leaks one MessageNet id per visit | the leaked ids are used on the wire (messages are addressed by them); releasing them breaks delivery, also with unpatched peers | very low (a few bytes per visit) |
| [COL-95](#col-95) | all searchlights light the water with the first one's falloff | visible with GWX: moved to category B ([GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-95)) | cosmetic |
| [GC-14](#gc-14) | ShipWakeRender render state after a failed vertex program | not a bug: both paths behave the same, as in the original | none |

Unreachable: the console page's leaked GameConsole instance (SH3A-37 c): no shipped module provides the
"GameConsole" runtime class (sh3.exe and StateMachineCtl.act only create it; a developer plugin never released), so
the console page returns without opening.

Done (2026-11-27): the sprintf sites that take a localised format outside the UI-12 entry (UI-12 round 3: 66 sites,
see FIX_STATUS.md), and the GWX-compatibility leftovers in CommunityPatches (GwxCompat::Fill and the 0x63c000
block, the `sh3simBase + 0x45998` fallback, CPGwxSceneAction.cpp, Kernel's collision layout device) are removed;
the live state is `CPLiveState` / `CP_SHARED` (CPShared.h); the compat code is on tag v1.3. Per-entry status:
[FIX_STATUS.md](FIX_STATUS.md).

### Third-audit findings of the game code that were not applied

Findings of the third audit (game_sh3.md, game_other.md) that are confirmed or unsettled but carry no fix; the code has no id for them.

| ID | What | Why not applied / status |
|---|---|---|
| A3-G1-12 | The "is this gun mount fitted and empty" test for the flak mounts S02 / S03 copies the test of the mounts A02 / A01 (CareerUtils.cpp CheckEquipmentCrewSlot) | confirmed in the code, but not reachable with stock or GWX data (no tower has S02 / S03 empty without A01 / A02); verification.md 3.4 "no action"; not touched |
| A3-G1-13 | The overlay toggle (numeric-pad Del) tests the Ctrl key twice (Game.cpp) | not a bug: a redundant test; what the second key was meant to be cannot be told, and a guess would change a key players use |
| A3-G1-24 | Recruit petty officers of grade 5 never get the prepared qualification (the random draw is always 0) | confirmed as a fact; looks switched off on purpose (dead code); a fix would change the balance and has no known intended chance; no action |
| A3-G1-25 | A double-click crew move adds the fatigue step of the source compartment instead of the target's | confirmed (step 0.01 in stock Basic.cfg); nobody can notice it; verification.md 3.4 "no action"; not touched |
| A3-G1-33 | The repair hammer's "slow swing" test can never be true (>= 0.25 and <= 0) | confirmed dead branch; the intended range is unknown and the single speed is the look players know; no fix |
| A3-G1-34 | The damage-control line can carry the damage value of the previous compartment into a compartment without sub-parts | unsettled: the code is confirmed, but which stock compartments have no sub-parts was not checked (the .zon files were not parsed); not touched |
| A3-G2-07 | The commands Select_tube_1..6 select tube N+1; the highest number does nothing | confirmed in the code, but nothing posts these commands: no key in the stock or GWX Commands cfg, and VoiceCommand.dll is in no install; no action |
| A3-G2-08 | The voice commands "Open / Close torpedo tube" always act on tube 1 | confirmed in the code, unreachable: only the voice module (VoiceCommand.dll, not shipped) posts them; no action |
| A3-G2-10 | The quick-mission generator shifts the start time by the longitude in the wrong direction | confirmed that the shift is wrong; the direction of the correction (drop it or negate it) is unsettled and needs one run or a log line in EnvSim/SEnvMgr.cpp; not implemented, no switch |
| A3-G2-20 | The crew speed task's "order changed" test is always true | confirmed dead test; no fix: the unconditional clear is what empties the raw contact pointer of MIS-60 on every order |
| A3-G2-24 | The torpedo-follow buttons test the state pointer, not the state | not a bug: the pointer test is a real NULL guard (the pointer is NULL when the menu item is missing) |

### Audit items that changed a default or a document only, or were left

Items of the fix-round audits (A3-FIX, A3-SIDE) and of the review (A3-REV) without an entry of their own.

| ID | What | Outcome |
|---|---|---|
| A3-FIX-04 | `StabFileExists` is declared `extern "C"` in Stability.h and defined `static` in StabFile.h | no code change; VC7.1 accepts it; listed for stage 3 (docs/modernization/STAGE3_PLAN.md; the VS2022 diagnosis itself is unsettled) |
| A3-FIX-05 | a left worker thread's handle and the mutex are not released when the multiplayer master object is deleted | confirmed; no fix wanted (closing the mutex could hand a still-running worker a closed handle; two handles stay until the process ends) |
| A3-SIDE-03 | FixReflectionClipRestore (COL-78) kept the alpha test on reflected objects' materials and did not fix its documented ClipPlane case | the fix was corrected (SH3Controllers/WaterReflection.cpp / .h) and the default changed to 0 (mods only: no stock or GWX object has a ClipPlane controller); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-78) |
| A3-SIDE-04 | FixTdcEmptyTubeSpeed (MIS-72) also changes torpedo launch data in a rare salvo case | confirmed; documentation correction only ("display only" in MIS-72 was wrong); no code change |
| A3-SIDE-05 | FixGridSquareNumbers (GD-20) also feeds the patrol objective's grid square | confirmed, minor; documentation only |
| A3-SIDE-07 | GW-SaveFileAs: writing a temporary and replacing differs from the original in some non-faulting cases | confirmed, latent; no action |
| A3-SIDE-08 | an overlong ini line no longer ends the read (FileManager) | confirmed in code; no stock or GWX trigger; no action |
| A3-SIDE-09 | the threaded playlist preload runs on the game thread (KRN-41) | confirmed in code; no stock or GWX trigger; no action |
| A3-SIDE-10 | SIM-108: a save no longer decrements a plane's bomb counter | confirmed, intended; no action |
| A3-SIDE-11 | SIM-221 FixLongOneLineText: text in a box narrower than its first glyph | confirmed, cosmetic; no action |
| A3-SIDE-12 | COL-62 WrapAngle gives 0 instead of 360 for exact multiples of 360 above 720 | confirmed, no effect; no action |
| A3-SIDE-14 | SH3B-41: a nested message box re-opens an outer box that was told to close (multiplayer start failure only) | confirmed, cosmetic; a small fix was proposed; no code line carries the id (not applied as far as the sources show) |
| A3-SIDE-15 | SH3B-42 / MP-106: PeekMessage in the barrier wait can deliver sent messages; the comment said nothing is dispatched | confirmed; comment inaccuracy only |
| A3-SIDE-16 | MP-205: the LAN list's copy of a session lacks two timing fields | confirmed; no reader of the copy found; no action |
| A3-REV-01 | with a foreign (original or GWX) Multiplayer.act the save set is not all-or-nothing; one crash window is worse than v1.3 | not changed; unsupported configuration; recorded in FIX_STATUS.md |
| A3-REV-03 | FixFastSecondClick together with FixOneFrameClick: a double click inside one message pump gives one click | not changed (FixFastSecondClick is default 0; still better than 1.4b's no click) |
| A3-REV-04 | FixPortTorpedoLoadout=1 can change the values of existing career keys (the forced rebuild writes the year's default table into the career arrays) | no functional effect found; documentation wording ("one extra key") corrected in the ini comment |
| A3-REV-07 | a read-only side file now refuses the whole in-mission save | kept; documented (FIX_STATUS.md, PLAYTEST.md section 5); see [A3-FIX-01](#a3-fix-01) |
| A3-REV-08 | a few statements added outside any gate (bookkeeping, statics) | no effect on the original path; left |
| A3-REV-09 | the tube index of the tube messages is stored in a `bool` member | equals the original bytes with VC7.1; stage 3 item (STAGE3_PLAN.md) |
| A3-REV-11 | ini comment wording (doubled ids, the FixMineDepthBand / FixMedalExperienceSum "off:" wording) | comments corrected in commit 6947a4d |
| A3-REV-12 | stale documentation (COL-78 default, FixPortTorpedoLoadout text, three defaults in the fix logs) | documents corrected in commit 6947a4d |

## Counts

The numbers include the entries added by the second and third audits (2026-11-28: 91 in the cause classes, 7 reconstruction corrections).

| Class | Fix | Not fixed (not a bug / unreachable / should be B) |
|---|---|---|
| Our own code (reconstruction or community-patch code we wrote) | 28 | 0 |
| File, handle and working-directory handling (saves and configs) | 22 | 0 |
| Object lifetime: use after free, dangling pointers, double free | 47 | 8 |
| Array and index bounds | 110 | 5 |
| String and format copies into fixed buffers | 53 | 2 |
| Null pointer dereferences | 112 | 6 |
| Uninitialised data | 24 | 5 |
| Integer errors: divide by zero, overflow, sign | 14 | 0 |
| Floating point: NaN, infinity, domain errors | 12 | 1 |
| Hangs: loops and waits that never end | 29 | 2 |
| Threads and races | 5 | 0 |
| Leaks | 15 | 3 |
| Struct, vtable and view layout mismatches | 2 | 0 |
| Wrong tests and wrong variables (no gameplay effect) | 58 | 16 |
| Reconstruction corrections (differences from the original binaries, restored) | 7 | 20 |
| **total** | **538** | **68** |

Verdicts of the 488 entries of the first review (the entries added by the audits state theirs: an original bug found by an audit, or "ours" for a defect of a stage-2 fix or of the reconstruction): confirmed 337, milder than the entry 60, unreachable 37, unsettled 17, worse than the entry 12, ours 9, not a bug 7, should be b 4, confirmed, with a real caller 1, confirmed for the null tests and the dangling links 1, confirmed for the overflow 1, confirmed for the delete path 1, confirmed, but partly ours 1.

## Our own code (reconstruction or community-patch code we wrote) (28)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [MIS-74](#mis-74) | Mission / SimData / StateMachine | Reconstruction naming errors in MisContacts.h and the docs (ours, no code effect) | none at run time; it misleads anyone writing fixes against these names (MIS-57, MIS-73 and the contacts docs u... |
| [MP-22](#mp-22) | Multiplayer (saves) / MessageNet / Sensors | SIDNet::IsNil uses AND in the client header and OR in the DLL (ours) | none in the current builds; certain in a port that uses the inline body. |
| [SH3A-61](#sh3a-61) | sh3.exe core / careers | Reconstruction views smaller than their real use (latent, ours) | none in the matched x86 build (the bytes land where the original put them); a rebuild with bounds checking, an... |
| [KRN-13](#krn-13) | Kernel / FileManager / Utils / sound / our code | MSAA occlusion-query scale table is 32 slots round-robin | [Display] AntiAliasing on and > 32 live sOcclusionQuery objects. In the game only game/SunHalo.cpp creates que... |
| [KRN-60](#krn-60) | Kernel / FileManager / Utils / sound / our code | wolfpack marker list keeps raw CUnit pointers for the whole scene; PlaceOne writes through them | a parked Wolf unit (GWX Campaign_SCR.mis Wolf1..12; not in stock SH3 data) removed from m_pMission->m_units be... |
| [KRN-62](#krn-62) | Kernel / FileManager / Utils / sound / our code | fixed-length compares on strings that may be shorter | short texts/keys/names (e.g. an empty or 2-character order, an equipment key "R1"); the strings are heap or .r... |
| [KRN-65](#krn-65) | Kernel / FileManager / Utils / sound / our code | Mod_SceneSetParameters remembers only one camera (possible compounding remap) | none today: MOD_CAM_SETPARAMS has one call site (game/scene.cpp:969, the scene's own m_camera), per the GAMEPL... |
| [KRN-66](#krn-66) | Kernel / FileManager / Utils / sound / our code | Mod_ViewEnterLayout overwrites its single saved state on nested or unmatched brackets | none today: MOD_VIEW_ENTER_LAYOUT is used at PeriscopeView.cpp 434/687/771/856 and PageBinocular.cpp:135, each... |
| [K-InitRenderStates](#k-initrenderstates) | Kernel (K1-K7 review) | InitRenderStates read Tex+4 as a pointer at start-up (OUR bug, fixed) | every start of the rebuilt Kernel.dll build 2 (first game test). |
| [A2-EXE-01](#a2-exe-01) | sh3.exe / patrol history page | With the fixes off, the patrol list labels were never written (the original statement sat inside a comment) | `[Stability] Enabled=0`, open the patrol history page with at least one patrol |
| [A2-EXE-09](#a2-exe-09) | sh3commands / StabFmt | The checked text formatter allocated memory once per frame in the port menus | fixes on, any time in the port menus (the renown line of the barracks page) |
| [A2-EXE-19](#a2-exe-19) | Menu / crew hover zoom | The crew hover zoom fix asked the game for the active camera on every frame | `FixCrewHoverZoom=1` (the default), any 3D station view |
| [A2-SIM-05](#a2-sim-05) | EnvSim / community-patch interface | Two size tests in EnvSim's option reader could never fail, and the comment promised an older-exe case that does not exist | none in a full build of this branch (all modules ship together) |
| [A2-CPK-08](#a2-cpk-08) | anim / ExtAnim | With the fixes off, a linked ExtAnim controller still got the extra reference entry of COL-96 | [Stability] Enabled=0 and any object with an ExtAnim link |
| [A2-CPK-09](#a2-cpk-09) | CommunityPatches | The bounds fixes KRN-60 and KRN-62 were not behind the master switch | [Stability] Enabled=0 together with a short string or a stale unit pointer in the community-patch features |
| [A2-CPK-12](#a2-cpk-12) | Utils / StateMachine | Two stage-2 fixes used constructs that are undefined behaviour or truncate on x64 | none in the x86 build; the VS2022 / x64 port (stage 3) |
| [A2-CPK-14](#a2-cpk-14) | CommunityPatches / plugin interface | A comment promised that a plugin works with an older exe's smaller options block; the code refuses the whole interface | none while all images are built together |
| [A2-CPK-15](#a2-cpk-15) | Modernization / camera views | The per-camera view table of KRN-65 had 4 entries and evicted round-robin | a fifth camera passing through Mod_SceneSetParameters (the game's camera count was not measured) |
| [A2-MP-11](#a2-mp-11) | MessageNet | The re-entry flag of MP-19 lived in bit 7 of a bool member | none today (no caller of SetEnabled exists) |
| [A2-MP-12](#a2-mp-12) | Stability file helpers | StabCloseAndReplace read the CRT's private FILE::_flag | none at run time; it does not compile with the VS2022 runtime (stage 3) |
| [A2-MP-13](#a2-mp-13) | MessageNet | MP-13 added one virtual call to every posted message, also with the fixes off | every Post |
| [A3-KES-02](#a3-kes-02) | Kernel (our MSAA code) | Switching anti-aliasing off at run time would freeze the picture | none in the game: the only caller sets the sample count once and never passes 0 |
| [A3-COL-10](#a3-col-10) | Stability.h | The fixes-off form of STAB_SEL had no parentheses | none at run time: a compile error in a build without STAB_ENABLED |
| [A3-SIDE-01](#a3-side-01) | Multiplayer.act | Multiplayer: no "Server closed" message when the host left | a client in a session whose host leaves (with the fixes on, before this correction) |
| [A3-SIDE-06](#a3-side-06) | sh3.exe careers | A career standing in port after the war's end got the "war ended" box at every "Start patrol" and was never closed | FixLateWarQuit on: a career saved in port on 1-7 June 1945 (flotilla 7, stock data) or brought to 8 / 9 May 1945 by refit days |
| [A3-SIDE-17](#a3-side-17) | sh3.exe barracks | With Enabled=0 one barracks text was also written after the title was set | [Stability] Enabled=0 only |
| [A3-REV-06](#a3-rev-06) | sh3.exe mines | With FixMineDepthBand off, mine depths differed from 1.4b in the last bit | every mine placement, switch off |
| [A3-REV-10](#a3-rev-10) | sh3.exe (source comment) | The address note of InitBoat sat on the new wrapper function | none (source annotation only) |

<a id="mis-74"></a>
### MIS-74: Reconstruction naming errors in MisContacts.h and the docs (ours, no code effect)

- **Verdict:** ours (reconstruction bug)
- **Cause:** names only: ContactSample::m_fSpeed (+0x34) holds the heading and m_fRange (+0x38) the speed; SContactUnit::m_pReporter (+0x74) is CUnit::m_pGroup and m_pData (+0x34) on a group is m_pLeader; EContactKind values mean 0 = group, 1 = unit in a group, 2 = loose unit, 3 = random-group report (not "own/sensor/reported/friendly"); `visual = flags & 0x40` is the radio flag. The generated code is unaffected.
- **Trigger:** none at run time; it misleads anyone writing fixes against these names (MIS-57, MIS-73 and the contacts docs use them).
- **Effect:** none in the binary.
- **Fix:** rename the fields and enum values in MisContacts.h (and the views in MisTDC/ContactSettings/CrewAI) and correct docs/mechanics/contacts-targeting.md; rebuild and confirm the byte-identical comparison is unchanged.
- **Test:** build comparison (sh3match) unchanged after the rename.
- **Notes:** do this before the other contact fixes so they are written against correct names.

<a id="mp-22"></a>
### MP-22: SIDNet::IsNil uses AND in the client header and OR in the DLL (ours)

- **Verdict:** ours (reconstruction bug)
- **Cause:** MessageNet/IMessageNet.h:73 (client side, `#ifndef MESSAGENET_EXPORTS`) has `__declspec(noinline) bool IsNil() { return id == 0xFFFF && machine == 0xFF; }`, while the DLL's IDManager.cpp:75-78 has `id == 0xFFFF || machine == 0xFF`. Today the call sites go through `__imp_` (the DLL body), so the header body is unused. Any build that compiles the header body changes the semantics (a static MessageNet, the VS2022/x64 port, LTCG).
- **Trigger:** none in the current builds; certain in a port that uses the inline body.
- **Effect:** in such a build, for example, the walks in CPageModeB::Run / CPageModeC::Load (PageModes.cpp:362, 513), `for (id.id = GetNextID(...); !id.IsNil(); ...)`, end only on {0xFFFF, 0xFF}. GetNextID returns {0xFFFF, world}, so the loop calls FindObject({0xFFFF, k}) (out of range, MP-15) and starts again at slot 0: every save and every load loops forever. FindObject's own nil test would also miss {k, 0xFF}.
- **Fix:** make the header body `id == 0xFFFF || machine == 0xFF` (identical to the DLL), keeping the noinline/import shape.
- **Test:** native unit test compiled against the header: `SIDNet(0xFFFF, 3).IsNil()` must be true.
- **Notes:** the save/load endless loop is a concrete consequence the audit did not name.

<a id="sh3a-61"></a>
### SH3A-61: Reconstruction views smaller than their real use (latent, ours)

- **Verdict:** ours (reconstruction bug)
- **Cause:** the declared arrays are shorter than the original's use, which reaches the following members/pads at the original offsets: `CrewData.h f_5fd860[16]` indexed up to 43 (PageBarracks.cpp 9888, 6353, `i < 44` loops); `PageBarracks.h m_694[32]` written at [35] (SaveScrollOrigin: `m_694[24 + i]`, i < 12); `m_2760[11]` used at [11] (= m_278c); `GameShared.h m_1da452[17]` cleared with `i < 44` in Action. Also found here: `GameShared.h:424 int m_flotList[8]` while gameinfo.h:571 and every loop use 10 (see SH3A-36).
- **Trigger:** none in the matched x86 build (the bytes land where the original put them); a rebuild with bounds checking, another layout, VS2022 or x64 corrupts the neighbours.
- **Effect:** latent corruption of adjacent members.
- **Fix:** size the views to their real extent (f_5fd860[44+], m_694[36], m_2760[12] with m_278c as its alias, m_1da452 to 0x1da47e - 0x1da452, m_flotList[10]) and re-run the offset checks (SH3_CHK_OFS) so the layout stays identical.
- **Test:** build-time SH3_CHK_OFS / static_assert on the offsets after resizing; matched-function comparison unchanged.
- **Notes:** none.

<a id="krn-13"></a>
### KRN-13: MSAA occlusion-query scale table is 32 slots round-robin

- **Verdict:** ours (reconstruction bug)
- **Cause:** Kernel/MultiSample.cpp (ours): `MS_QueryBegin` keys a 32-entry table `QueryKey[]/QueryOnTarget[]` by the query's address and on a miss overwrites slot `QueryNext` round-robin; `MS_QueryResult` returns the raw sample count when the query is no longer in the table (`i < 0`). With more than 32 queries alive at once, an evicted query's result is returned unscaled (MsScale times too large) or another query's flag is used. A freed query whose address is reused inherits its old slot until Begin rewrites the flag (harmless, as Begin always rewrites it).
- **Trigger:** [Display] AntiAliasing on and > 32 live sOcclusionQuery objects. In the game only game/SunHalo.cpp creates queries (one per SunHalo), so never with stock or known plugins (GAMEPLAY_FIXES review).
- **Effect:** none today; potentially a wrong (too large) visibility count for a flare/halo if many queries existed.
- **Fix:** store the "begun on the multisampled target" flag in the sOcclusionQuery object (a spare field, set in StartCounter, read in Poll), removing the table; or a map keyed by object and cleared in the query destructor. No change with fewer than 33 queries.
- **Test:** native unit test: create 40 queries, Begin all with MS active, then Result each: all scaled after the fix (the table version leaves 8 unscaled).
- **Notes:** fix first (our code). The 32 was a sizing assumption, not a design need.

<a id="krn-60"></a>
### KRN-60: wolfpack marker list keeps raw CUnit pointers for the whole scene; PlaceOne writes through them

- **Verdict:** ours (reconstruction bug) (logic reproduced from H.sie V16B1; occurrence unsettled)
- **Cause:** CommunityPatches/CPHsieCoreCalc.cpp MarkerStep, called from Mission/MisUnits.cpp:737 (CMisUnitsConfig::UpdateUnits, via CP_MISUNITS_MARKER), stores up to 12 `CUnit*` of m_pMission->m_units parked at X = -1e7, Z = 7e6 into `g_cps.hsie.markers[]` during the first unit pass of a scene (markerPhase 0 -> 2; reset only by SceneLoad's ResetSceneState). CPWolfpack.cpp PlaceOne later reads `u->m_dX/m_dZ` of `markers[markerCount - 1]` and writes new coordinates through it, possibly hours of game time later, with no check that the CUnit still exists.
- **Trigger:** a parked Wolf unit (GWX Campaign_SCR.mis Wolf1..12; not in stock SH3 data) removed from m_pMission->m_units between collection and placement: e.g. by a mission event trigger (MisEvTrigObj.cpp:156-159 RemoveUnit/DeleteUnit) or another campaign-layer removal. Parked units are far from the player and never spawned, so the usual removal paths (sunk, out of range) do not apply; whether any GWX trigger removes them is not settled. Only with WolfpackMod on.
- **Effect:** if it happens: an 8-byte read of freed memory and, when it happens to hold the parking coordinates, two 8-byte writes into a freed/reused heap block (heap corruption).
- **Fix:** before use, check that the pointer is still an element of `g_pSim->m_pMission->m_units` (linear scan of <= a few hundred entries, once per placement), or store the unit's index/ID and look it up; skip the marker otherwise. No effect while the units exist (the normal case).
- **Test:** native unit test of PlaceOne with a marker pointer not in a fake units list (skipped with the fix); in-game with GWX only.
- **Notes:** proposed switch key from the audit (FixWolfpackStaleUnits) is not needed: the check never changes the outcome when the unit exists, and H.sie's behaviour on a deleted unit is undefined. Fix first (our code).

<a id="krn-62"></a>
### KRN-62: fixed-length compares on strings that may be shorter

- **Verdict:** ours (reconstruction bug) (harmless in practice)
- **Cause:** CommunityPatches/CPHsieCrewCalc.cpp UTankerDockTextOf: `!memcmp(text, "Dock at: U-", 11) || !memcmp(text, "Anlegen in: U-", 14)` on a button text that can be shorter; CPPatrolGridCalc.cpp PickGridOf: `memcmp(t + 4 * k, current, 4)` with `current` an order string that can be shorter than 4 characters; CPStieblerSimCalc.cpp RadarTurmsOf: `key[4] != 'T'` after only testing `key[0]`, and `r[4] != '2'` on an equipment name, both possibly shorter than 5 characters. memcmp is allowed to read all n bytes (msvcr71's memcmp compares dword-wise), so these read past the terminator.
- **Trigger:** short texts/keys/names (e.g. an empty or 2-character order, an equipment key "R1"); the strings are heap or .rdata strings with more bytes after them in the same block in practice.
- **Effect:** a few bytes over-read; a crash only if the string ends exactly at the end of a committed page (practically never). The comparison result is unaffected because the strings already differ at or before the terminator.
- **Fix:** `strncmp` for the two prefixes and for PickGridOf (or test `strlen(current) >= 4`), and `strlen(key) > 4` / `strlen(r) > 4` before indexing. No behaviour change.
- **Test:** native unit tests of the three Calc functions with short strings placed at the end of a guard page.
- **Notes:** fix first (our code), trivial.

<a id="krn-65"></a>
### KRN-65: Mod_SceneSetParameters remembers only one camera (possible compounding remap)

- **Verdict:** ours (reconstruction bug) (latent: unreachable with the current callers)
- **Cause:** Modernization/Modernization.cpp Mod_SceneSetParameters keeps a single `g.vcam / g.vlog / g.vapp` triple; the "start again from the logical view" undo (`if (g.vvalid && g.vcam == cam) { if (l == g.vapp.l && ...) in = g.vlog; if (sx == g.vapp.sx) in.sx = g.vlog.sx; }`) works only for the camera remembered last. A second camera passing back values read from itself would be remapped (Hor+/Fit) again on every call; Mod_SceneEnd restores sx only for g.vcam.
- **Trigger:** none today: MOD_CAM_SETPARAMS has one call site (game/scene.cpp:969, the scene's own m_camera), per the GAMEPLAY_FIXES review; the l/t/r/b come from the scene's camParams, not read back.
- **Effect:** none today; with a second camera, a drifting FOV/viewport.
- **Fix:** a small per-camera table (e.g. 4 entries keyed by sCamera*, LRU) for the logical/applied pair, as loadCams does; Mod_SceneEnd looks the camera up. Identical results for the single current camera.
- **Test:** native unit test calling Mod_SceneSetParameters alternately for two cameras with values read back from each: the applied values must be stable after the first call.
- **Notes:** fix first (our code) or add an assert/log when a second camera arrives.

<a id="krn-66"></a>
### KRN-66: Mod_ViewEnterLayout overwrites its single saved state on nested or unmatched brackets

- **Verdict:** ours (reconstruction bug) (latent: every current bracket is matched)
- **Cause:** Modernization/Modernization.cpp Mod_ViewEnterLayout stores `g.ecam = cam; g.esaved[] = current fields; ... g.evirtual[] = new fields` with no test of an open bracket. A second Enter before LeaveLayout saves the already-virtual fields into `esaved`, so the later restore writes layout-pixel values back; an Enter for camera B while A's bracket is open loses A's saved state (LeaveLayout(A) then returns at `g.ecam != cam`, leaving A in layout pixels).
- **Trigger:** none today: MOD_VIEW_ENTER_LAYOUT is used at PeriscopeView.cpp 434/687/771/856 and PageBinocular.cpp:135, each followed by MOD_UI_REAPPLY (Mod_UiResume -> LeaveLayout) on the same camera in the same function, no nesting (GAMEPLAY_FIXES review). PageGuiEventCamera.cpp:78 calls Resume without Enter, which LeaveLayout ignores.
- **Effect:** none today; otherwise markers/reticles offset until the next SetParameters.
- **Fix:** ignore an Enter while `g.ecam` is set (one line; or a 2-4 deep stack keyed by camera). No change for matched brackets.
- **Test:** native unit test: Enter(A), Enter(A), Leave(A) must restore the original fields; Enter(A), Enter(B), Leave(B), Leave(A) likewise.
- **Notes:** fix first (our code).

<a id="k-initrenderstates"></a>
### K-InitRenderStates: InitRenderStates read Tex+4 as a pointer at start-up (OUR bug, fixed)

- **Verdict:** ours (reconstruction bug) (already fixed)
- **Cause:** our Kernel/OTLENG_dx.CPP InitRenderStates (0x100177f0) re-activated the stage textures through `FLDP(&Tex, sTexture **, 4)[i]`, i.e. loaded the dword at Tex+4 as a pointer and indexed through it, where the original tests the slot array in place (`cmp [esi*4 + Tex+4], 0`). At start-up Tex+4 is NULL. Fixed to `TEX_ACTIVE(i) && TEX_ENABLED` (the form of the other sites), KERNEL_ASSESSMENT section 10.
- **Trigger:** every start of the rebuilt Kernel.dll build 2 (first game test).
- **Effect:** CTD at start-up (before the fix).
- **Fix:** done. The process fix (emucheck now compares the set of memory reads, section 10.2) is in place.
- **Test:** emucheck with read comparison on 0x100177f0 (PASS after the fix); game start.
- **Notes:** nothing left to do; listed so the table row has a block. No other `FLDP(&Tex` use remains in Kernel (grep).

<a id="a2-exe-01"></a>
### A2-EXE-01: With the fixes off, the patrol list labels were never written (the original statement sat inside a comment)

- **Verdict:** ours: defect of the stage-2 fix UI-12 / SH3B-12 (found by audit 2, confirmed by reading; severity "Enabled=0 differs").
- **Cause:** In SH3/Pages/PagePatrolHist.cpp the fixed line was `STAB_DO(StabFmtCut(buf, ...))   // UI-12: a checked format STAB_ORIG(sprintf(buf, fmt, ...))   // SH3B-12 ...`. The `STAB_ORIG(...)` was part of the `//` comment, so with the fixes off nothing wrote `buf[28]`. v1.3 had the plain `sprintf(buf, fmt, ...m_number + 1)`.
- **Trigger:** `[Stability] Enabled=0`, then open the patrol history page of a career with at least one patrol. Never with the fixes on.
- **Effect:** every line of the patrol list got uninitialised stack bytes as its label (garbage text), with a read past the 28-byte buffer when it held no NUL.
- **Fix:** the `STAB_ORIG(sprintf(buf, fmt, ...))` is a statement of its own on the next line (PagePatrolHist.cpp:269). With Enabled=0 the label is v1.3's again; the Enabled=1 path is unchanged.
- **Test:** by reading. The audit searched the whole source tree for `STAB_ORIG(` / `STAB_DO(` / `STAB_RET(` inside a trailing comment and found only this line; the B-fix audit scanned its 21 files the same way. Not run in the game.
- **Notes:** the rule is in [WRITING_FIXES.md](WRITING_FIXES.md) ("Lessons of the second audit"): never put the `STAB_ORIG(...)` of a one-line fix after a `//` on the same line. Parent entries: [UI-12](#ui-12), [SH3B-12](#sh3b-12).

<a id="a2-exe-09"></a>
### A2-EXE-09: The checked text formatter allocated memory once per frame in the port menus

- **Verdict:** ours: performance defect of the stage-2 fix UI-12 (found by audit 2, CONFIRMED, perf).
- **Cause:** `StabFmtCut` (sh3commands/StabFmt.h) adds 310 characters to its worst-case length for every floating-point argument. For the renown line of the barracks page (`CPageBarracks::Action`, a 100-byte target and one float) the worst case always exceeded the target, so the slow path ran every time: `new char[n]`, format, copy, `delete[]`. The original was one `sprintf`.
- **Trigger:** `[Stability] Enabled=1`, any time in the port menus: one allocation per frame. Two more sites of the same pattern run once per event.
- **Effect:** no fault and no wrong output; needless heap traffic in a per-frame path.
- **Fix:** `StabFmtCut` uses a 512-byte stack buffer when the worst case fits and allocates only above that (StabFmt.h:174). The output is unchanged.
- **Test:** by reading; the sh3commands native tests (src/tests/sh3commands/test_commands.cpp, the StabFmtCut cases) cover the function's output. Not profiled in the game.
- **Notes:** parent entry: [UI-12](#ui-12). The career summary (A2-B-01) still allocates one worst-case buffer per page refresh, which is not a per-frame path.

<a id="a2-exe-19"></a>
### A2-EXE-19: The crew hover zoom fix asked the game for the active camera on every frame

- **Verdict:** ours: small performance defect of the category B fix GD-13 (`FixCrewHoverZoom`). Found by audit 2, CONFIRMED (perf, small).
- **Cause:** with the switch on, `CUnitPicker::Pick` (Menu/UnitPicker.cpp) queried the active camera on every call, also when no crew member was highlighted.
- **Trigger:** `[Stability] FixCrewHoverZoom=1` (default), every frame in a view that picks crew.
- **Effect:** one extra game query per frame; no wrong result.
- **Fix:** the query runs only while a zoom-out is pending (a camera is remembered) or just before a zoom-in is issued, to remember the camera (UnitPicker.cpp:335-336, :346-347). The results are the same.
- **Test:** by reading. Not run in the game.
- **Notes:** the finding also remarked that the remembered camera is compared by address only, so a freed camera whose address is reused would still get the zoom-out; judged theoretical and not changed. Player-visible behaviour: [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gd-13).

<a id="a2-sim-05"></a>
### A2-SIM-05: Two size tests in EnvSim's option reader could never fail, and the comment promised an older-exe case that does not exist

- **Verdict:** ours: dead code and a wrong comment in the community-patch code (COL-29's two options). Found by audit 2 together with A2-CPK-14 and the cross-report claim, CONFIRMED (nit).
- **Cause:** `CPEnvSimInit` (EnvSim/CPEnvSim.cpp) tested `o->size > offsetof(CPPluginOptions, fixFoggyStormsMonthWrap)` and the same for `fixFoggyStormsRainTime`, "so that an older exe's smaller options block has no such field". But `CPFindInterface` (CommunityPatches/CPInterface.h) only returns the interface when the options block is at least the current `sizeof(CPPluginOptions)`, so a smaller block never arrives here.
- **Trigger:** none at run time. With a plugin of this build beside a sh3.exe built before the options block grew, the whole community-patch interface is refused and every plugin feature is off, not only the new fields. Not reachable with a full build of this branch.
- **Effect:** none on behaviour; the comment misled about compatibility with an older exe.
- **Fix:** the two tests are removed and the comment says what happens (CPEnvSim.cpp:73-81). The resulting values are the same. Not gated (no behaviour change).
- **Test:** by reading.
- **Notes:** the interface-side half of the same observation is A2-CPK-14. The player-visible options are in [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-29).

<a id="a2-cpk-08"></a>
### A2-CPK-08: With the fixes off, a linked ExtAnim controller still got the extra reference entry of COL-96

- **Verdict:** ours: defect of the stage-2 fix COL-96 (A part): "Enabled=0 differs" (object structure only); confirmed by the audit 2 verification.
- **Cause:** `ExtAnimLink`'s constructor ran `m_Ref.Assign(ctl, NULL, NULL, 0)` unconditionally; only the reader `Ctl()` tested `StabOn()`. With Enabled=0 every linked `ExtAnimCtl` still got an extra entry at the head of its `subObjects` list.
- **Trigger:** [Stability] Enabled=0.
- **Effect:** none found (sweeps and `Clone` handle an `sAutoPointer`), but it was not the v1.3 state that Enabled=0 promises.
- **Fix:** anim/ExtAnim.h:86: `if (StabOn()) m_Ref.Assign(...)`.
- **Test:** by reading.
- **Notes:** related: [COL-96](#col-96).

<a id="a2-cpk-09"></a>
### A2-CPK-09: The bounds fixes KRN-60 and KRN-62 were not behind the master switch

- **Verdict:** ours: defect of the stage-2 fixes KRN-60 / KRN-62 ("Enabled=0 differs", only in the cases that read out of bounds or through a stale pointer); confirmed by the audit 2 verification. The code is our own community-patch code, not the original game's.
- **Cause:** four changes had no `StabOn()` test: `IsMissionUnit` (CPWolfpack.cpp), `HasPrefix` (CPHsieCrewCalc.cpp), `SameGrid` (CPPatrolGridCalc.cpp), `RadarTurmsOf` (CPStieblerSimCalc.cpp). WRITING_FIXES.md says every fix stays behind [Stability] Enabled.
- **Trigger:** Enabled=0 and one of the out-of-bounds cases. One visible difference: `RadarTurmsOf` with a name shorter than 5 characters always hid the node, where the v1.3 code compared the byte after the terminator.
- **Effect:** Enabled=0 did not run the v1.3 code in those cases. Results are the same wherever the v1.3 code stayed in bounds.
- **Fix:** the three pure `*Calc.cpp` functions take a new last parameter `bool bounded = true` (the default keeps the unit tests of `src/tests/CommunityPatches`, which build without STAB_ENABLED, on the fixed path); `bounded == false` runs the v1.3 test. The callers pass `StabOn() != 0`. `IsMissionUnit` is called as `(StabOn() && !IsMissionUnit(u))`. No new import (the exe's existing `StabOn`).
- **Test:** the CommunityPatches native tests cover the bounded path; the gating by reading.
- **Notes:** related: [KRN-60](#krn-60), [KRN-62](#krn-62). WRITING_FIXES.md ("Lessons of the second audit") records the rule.

<a id="a2-cpk-12"></a>
### A2-CPK-12: Two stage-2 fixes used constructs that are undefined behaviour or truncate on x64

- **Verdict:** ours: defect of the stage-2 fixes GE-18 and MIS-46 (WRITING_FIXES.md rule 5); confirmed (nit) by the audit 2 verification.
- **Cause:** (1) Utils/Geometry.cpp walked from `bboxMin` into the adjacent `bboxMax` through one pointer (`(float (*)[3])bboxMin`, index 1). (2) StateMachine/StateMachine.cpp computed a member offset as `(int)&((CTransition *)0)->m_cond`, a pointer-to-int truncation on x64.
- **Trigger:** none at run time in the x86 build.
- **Effect:** none today; stage 3 compiles the same sources with VS2022 and for x64.
- **Fix:** Geometry.cpp:113: an array of the two pointers in GE-18's fixed path (the original 2-corner path is the v1.3 code, unchanged). StateMachine.cpp:876: the transition pointer is taken before the condition runs and MIS-46 uses `stabTr->m_actions`.
- **Test:** by reading.
- **Notes:** related: [GE-18](GAMEPLAY_FIXES.md#ge-18), [MIS-46](#mis-46).

<a id="a2-cpk-14"></a>
### A2-CPK-14: A comment promised that a plugin works with an older exe's smaller options block; the code refuses the whole interface

- **Verdict:** ours: a wrong comment in our community-patch interface; confirmed (nit) by the audit 2 verification.
- **Cause:** CPInterface.h said a plugin built for the 0x44-byte `CPPluginOptions` treats the new field as off with an older 0x40 exe. `CPFindInterface` rejects the interface when `options->size < sizeof(CPPluginOptions)`, so with such an exe every plugin-side community-patch feature would be off, not only `fixFoggyStormsRainTime`. The per-field size tests in EnvSim/CPEnvSim.cpp can therefore never fail (A2-SIM-05).
- **Trigger:** mixing a plugin with an older exe. All images are built and shipped together.
- **Effect:** none in a shipped set; the comment misled.
- **Fix:** comment only (CPInterface.h:68-71, :131-133). Not gated (no code change).
- **Test:** none needed.
- **Notes:** related: A2-SIM-05 (the dead per-field tests in EnvSim).

<a id="a2-cpk-15"></a>
### A2-CPK-15: The per-camera view table of KRN-65 had 4 entries and evicted round-robin

- **Verdict:** ours: weakness of our own fix KRN-65 (Modernization code is ours); confirmed (nit, plausible) by the audit 2 verification.
- **Cause:** the table that remembers each camera's view parameters had 4 entries and replaced them in turn. With a fifth camera, the evicted camera's read-back values are remapped again, which is the bug KRN-65 fixes. Entries are never cleared when a camera is deleted.
- **Trigger:** more than 4 cameras alive that pass through `Mod_SceneSetParameters`. Not counted.
- **Effect:** a wrong view mapping for the evicted camera (display), no crash.
- **Fix:** Modernization/Modernization.cpp: 16 entries; a new camera takes the least recently used entry (wrap-safe age compare). Entries are still never cleared (the file has no hook for a deleted camera); a new camera at a dead one's address reuses its entry. Modernization is not the original game's code, so it has no switch (as KRN-65 / KRN-66).
- **Test:** by reading. Not run.
- **Notes:** related: [KRN-65](#krn-65), [KRN-66](#krn-66). A2-CPK-17 (KRN-13's query table is searched linearly and never shrinks) is a note without a defect: no change.

<a id="a2-mp-11"></a>
### A2-MP-11: The re-entry flag of MP-19 lived in bit 7 of a bool member

- **Verdict:** ours: defect of the stage-2 fix MP-19 (WRITING_FIXES.md rule 5); confirmed (nit).
- **Cause:** MP-19 marked "inside Update" with `*(unsigned char *)&m_enabled |= 0x80`, from the time when a fix could not add a member. `SetEnabled` would clear the bit.
- **Trigger:** none today: nothing calls `SetEnabled`.
- **Effect:** none today; a trap for later changes and for the port.
- **Fix:** a member `bool m_bStabInUpdate` at the end of `CMessenger` (private to MessageNet.dll, created only by its own `new`; not exported).
- **Test:** the MessageNet native tests; by reading.
- **Notes:** related: [MP-19](#mp-19), MP-13.

<a id="a2-mp-12"></a>
### A2-MP-12: StabCloseAndReplace read the CRT's private FILE::_flag

- **Verdict:** ours: defect of the stage-2 fix GW-SaveFileAs (stage-3 portability); confirmed (nit).
- **Cause:** `(f->_flag & _IOERR)`: `FILE` has no `_flag` member in the VS2022 runtime.
- **Trigger:** none at run time.
- **Effect:** none in this build.
- **Fix:** `ferror(f)`. In VC7.1 `ferror` is a stdio.h macro over the same flag, so FileManager.dll gets no new import.
- **Test:** `src/tests/Stability/test_stab_file.cpp`.
- **Notes:** `Mission/CampaignRadioMessages.cpp:231` has the original's `fp->_flag & _IOEOF`, the same stage-3 issue (not changed). Related: [GW-SaveFileAs](#gw-savefileas).

<a id="a2-mp-13"></a>
### A2-MP-13: MP-13 added one virtual call to every posted message, also with the fixes off

- **Verdict:** ours: defect of the stage-2 fix MP-13 (nit / performance); confirmed.
- **Cause:** `msg->CheckFlags(3)` ran for every posted message before the save-window test, also with Enabled=0 and with the switch off. It has no side effect.
- **Trigger:** every `Post`.
- **Effect:** one needless virtual call per message; behaviour as v1.3.
- **Fix:** the call sits inside the condition, after `StabInSaveWindow(this)`. With Enabled=0 (the window never opens) `Post` makes no extra call.
- **Test:** by reading.
- **Notes:** related: MP-13 ([GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mp-13)).

<a id="a3-kes-02"></a>
### A3-KES-02: Switching anti-aliasing off at run time would freeze the picture

- **Verdict:** ours: defect in our own multisampling code (no original code path involved); latent. Audit 3 verdict: CONFIRMED, not reachable from the game.
- **Cause:** `MS_PRESENT()` called `MS_Frame()` only while a request was set (`if (MsRequest)`). `SetMultiSampling(0, q)` while the multisample target was active cleared the request but neither destroyed the target nor kept the hook alive. `MS_Frame` is the only place that copies the target into the back buffer.
- **Trigger:** a caller that turns multisampling off at run time. The only caller, `Modernization.cpp` RequestAntiAliasing, returns before the call when anti-aliasing is 0 or less and sets the count once. `MultiSample.h` documents 0 = off as a valid call.
- **Effect:** Present would show the last resolved frame until the next device reset.
- **Fix:** Kernel/KernelImpl_D3D.h:156 `MS_PRESENT()` tests `MsRequest | MsActive`; Kernel/MultiSample.cpp:314-322: `MS_Frame` resolves the frame, then, when the request was withdrawn and no texture target is set, destroys the target and sets the status to off. Not gated by `[Stability] Enabled` (the code is ours).
- **Test:** read by the fix-round review (`MS_PRESENT` is a complete `if`; destroy only without a texture target). Not run.
- **Notes:** a second hole of the same kind is left: a changed non-zero sample count while active is ignored until the next reset (harmless, "not applied").

<a id="a3-col-10"></a>
### A3-COL-10: The fixes-off form of STAB_SEL had no parentheses

- **Verdict:** ours: defect of the stage-2 macro. Audit 3 verdict: CONFIRMED for commit 92adcbb, already fixed at the time of the verification.
- **Cause:** without STAB_ENABLED, `#define STAB_SEL(fixed, orig) orig`. Uses such as `STAB_ZONETYPE(props->m_pTypes, type)->m_bCritical` (ColisionableObject.cpp, DamageEffects.cpp; six uses) expanded to `&(props->m_pTypes)[type]->m_bCritical`, where `->` binds tighter than `&`.
- **Trigger:** compiling those files without STAB_ENABLED (the unit-test configuration).
- **Effect:** a compile error (C2819), not a silent wrong evaluation. Judged by reading, not compiled.
- **Fix:** Stability/Stability.h:82 `#define STAB_SEL(fixed, orig)   (orig)`, parenthesised as the enabled form.
- **Test:** by reading. `STAB_FIX_SEL` is parenthesised in both configurations.
- **Notes:** build-only; no behaviour.

<a id="a3-side-01"></a>
### A3-SIDE-01: Multiplayer: no "Server closed" message when the host left

- **Verdict:** ours: defect of the stage-2 fix MP-101. Audit 3 verdict: CONFIRMED (the chain reason -> page error -> message box traced).
- **Cause:** MP-101 moved the disconnect out of the library callback. To do so it parked the reason as -666 and later restored 666, where the original's `Action` turns 666 into 5 in the same call. Reason 666 is passed on as it is and the session page shows no box for it.
- **Trigger:** the host leaves and the server sends "player left" for the host before the connection closes. The plain connection-closed path gave 5 in both versions.
- **Effect:** the client's session ended without the "Server closed" box (menu string 3085) that 1.4b shows. No fault.
- **Fix:** under `[Stability] Enabled`, Multiplayer/Client.cpp:799 `STAB_DO(m_bConnected = false)` only; the -666 branch at :1407 is removed. The original lines after `Process()` then set 5 and disconnect, outside the callback as MP-101 intended.
- **Test:** by reading; the review checked that `Enabled=0` is the v1.3 text at both sites. Not run in a multiplayer session.
- **Notes:** not settled by reading: whether a hosting player's own shutdown produces the "player left" message before the TCP close; both paths now end with reason 5, so it does not decide the fix. Related: MP-101.

<a id="a3-side-06"></a>
<a id="a3-rev-02"></a>
### A3-SIDE-06: A career standing in port after the war's end got the "war ended" box at every "Start patrol" and was never closed

- **Verdict:** ours: incomplete stage-2 fix ([SH3A-10](GAMEPLAY_FIXES.md#sh3a-10), `[Stability] FixLateWarQuit`). Audit 3 verdict: CONFIRMED with the stock Flotilla.cfg. The follow-up A3-REV-02 is from the review of the fix round.
- **Cause:** FixLateWarQuit made the two war-end tests real date comparisons (on or after 8 May 1945). At "Start patrol" a career already past that date only got the message box (menu string 0x79d); the Finished / WarOver marks are set only at a patrol end.
- **Trigger:** with the switch on: a career that stands in port past the war's end. Stock data: flotilla 7 runs to June 1945, so in 1.4b a boat that docked on 1-7 June 1945 kept its career and could start one more patrol; such a save, or one made with the switch off, is the stuck case. Refit days can also bring a career to 8 or 9 May 1945 in port (the day counter refuses only dates after 9 May 1945); in 1.4b that case was stuck as well.
- **Effect:** the box at every "Start patrol"; the career stayed open and could neither go on nor end.
- **Fix:** SH3/Pages/PageCampaign.cpp:259-274, with FixLateWarQuit on and at least one finished patrol: after the box the career file is re-opened (`ReInitCareerFile`, A3-REV-02), then the last patrol's record is marked Finished and WarOver and saved (in that order: the re-open reads both flags back from the file, so set before it they were lost; corrected 2026-11-28), and the career summary opens as at a normal war end. These are the existing Careers.cfg keys "Finished" / "WarOver": no format change. With no finished patrol only the box, as before.
- **Test:** by reading (fix log fixes_sh3.md; review). Not run.
- **Notes:** this is a visible behaviour of a category B switch; the player-facing description belongs to [SH3A-10](GAMEPLAY_FIXES.md#sh3a-10) (the 7-day window of flotilla 7: with the switch on, docking on 1-7 June 1945 ends the career, which 1.4b let continue). A3-REV-02: the first version saved without re-opening Careers.cfg; on a path where the file object had been released by the load-career page nothing would have been written, and the career would have been open again after a restart (plausible, no real path shown). Settled 2026-11-28 (524271e): the first version set the two flags before `ReInitCareerFile`, whose `ReadCareerFile` read them back as false; the file is now re-opened first, then the flags are set and saved (checked again in audit4/AI_SAVE_CHANGES.md).

<a id="a3-side-17"></a>
### A3-SIDE-17: With Enabled=0 one barracks text was also written after the title was set

- **Verdict:** ours: defect in the gating of the stage-2 fix UI-12 (`Enabled=0` must be the original). Audit 3 verdict: CONFIRMED; checked by the lead.
- **Cause:** `if (...) SetTitle(k); else STAB_DO(...) STAB_ORIG(sprintf(...))` without braces. Both macros expand to an `if` statement of their own, so the `STAB_ORIG` statement was not part of the `else`.
- **Trigger:** `[Stability] Enabled=0`. With the fixes on the code was right.
- **Effect:** the `sprintf` into the text buffer also ran after `SetTitle(k)`. How visible that is was not followed (what SetTitle writes was not read).
- **Fix:** SH3/Pages/PageBarracks.cpp:9391-9393: braces around the pair.
- **Test:** the verifier scanned all sources for a STAB statement macro directly under an unbraced `if` / `else` / `for` / `while`: this was the only wrong site. Not run.
- **Notes:** WRITING_FIXES.md has the related rule for `//` comments (A2-EXE-01).

<a id="a3-rev-06"></a>
### A3-REV-06: With FixMineDepthBand off, mine depths differed from 1.4b in the last bit

- **Verdict:** ours: switch-off deviation of the category B fix A3-G2-05 (`[Stability] FixMineDepthBand`). Found by the review; confirmed on both disassemblies.
- **Cause:** the fix drew the random number into a `float` variable in front of the switch test. The compiler then stored the draw as a 32-bit float across the call, where the original keeps it on the x87 stack through the following multiplies.
- **Trigger:** every mine placed, also with the switch off.
- **Effect:** at the game's 64-bit precision the extra rounding moved the stored depth by one unit in the last place in a share of the mines (micrometres).
- **Fix:** game/MineFields.cpp:120-121: with the switch off the original expression is evaluated as one expression.
- **Test:** the review compared `CMineItem::Place` in the original sh3.exe (0x50b740) with our object file before the correction; the object code after the correction is not recorded as re-read.
- **Notes:** player-facing entry of the switch: [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#a3-g2-05).

<a id="a3-rev-10"></a>
### A3-REV-10: The address note of InitBoat sat on the new wrapper function

- **Verdict:** ours: nit of the fix A3-G1-38 (KeepPrePatrolPurchases); found by the review.
- **Cause:** A3-G1-38 added the wrapper `InitBoatLoaded` in front of `InitBoat`; the `// FUNCTION: SH3 0x0045f1f0` annotation and its comment block ended up on the wrapper.
- **Trigger:** none at run time.
- **Effect:** none in the game; the tools and readers that map source functions to the original's addresses would take the wrong function.
- **Fix:** SH3/Pages/PageUboat.cpp:2538-2548: the annotation heads `InitBoat` again.
- **Test:** by reading.
- **Notes:** no code changed.

## File, handle and working-directory handling (saves and configs) (22)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [MIS-24](#mis-24) | Mission / SimData / StateMachine | Directory scans: uninitialised _finddata_t on a missing folder; find handles never closed | a missing Data\Air/Sea/Submarine/Land/Ordnance folder (stripped install) for the garbage pass; the handle leak... |
| [MP-03](#mp-03) | Multiplayer (saves) / MessageNet / Sensors | CReplayWriter::Save reports success when its own file is not open, so a save truncates `<name>.sav` to 0 bytes | after one of the failures above (unwritable or full disk, AV lock on save.tmp, too-long path), the next in-mis... |
| [MP-04](#mp-04) | Multiplayer (saves) / MessageNet / Sensors | A save is several files written in place and one after another; any failure leaves a destroyed or mixed save set | disk full, an AV/backup lock, a removed medium, or a crash/power loss during an in-mission save over an existi... |
| [MP-05](#mp-05) | Multiplayer (saves) / MessageNet / Sensors | A failed `.isf` open, a failed save.tmp reopen or a failed save.tmp create silently stops recording the mission | a save name/path for which the `.isf` cannot be created (read-only or full disk, path too long, invalid charac... |
| [MP-108](#mp-108) | Multiplayer (saves) / MessageNet / Sensors | CFileMessage::OnReceive uses the peer-supplied file name as a path (traversal) | MP: any peer in the session. The transfer runs during loading, for PlayerSettings and the map. |
| [MP-114](#mp-114) | Multiplayer (saves) / MessageNet / Sensors | CLobbyRemote: uninitialised socket on early exits, unchecked fopen, leaked handle, synchronous download | opening the ubi.com page (Master::CreateRemoteLobby) with: - a modified ini whose ConnectURL lacks "dp=%s" or ... |
| [GA-13](#ga-13) | sh3.exe pages (gap pass) | Net game settings OK: themap.map write result ignored; a mission with 0 human slots sets the session maximum to "0" | a read-only or full data folder (host), or a broken .mis without human player slots. |
| [SH3A-30](#sh3a-30) | sh3.exe core / careers | SaveScreenshot writes BMP rows without the 4-byte row padding | any back-buffer width with `width * 3 % 4 != 0`, i.e. width not a multiple of 4 (1366x768, 1600x900 is fine, 1... |
| [KRN-04](#krn-04) | Kernel / FileManager / Utils / sound / our code | cEngAnswer::CreateTexture: unchecked fopen, unbounded strcat into path[0x200], dangling sTexture::pixels | fopen failing after a successful stat: the texture file locked by another program (an editor, antivirus, a mod... |
| [KRN-22](#krn-22) | Kernel / FileManager / Utils / sound / our code | CreateIniData returns early without fclose, leaving an empty but named file object that SaveFile writes back | a CIniFile with m_bCrypted already true (constructed crypted, or reused after loading a crypted file: CreateIn... |
| [A2-EXE-02](#a2-exe-02) | game / crew files, H.sie data | Leaving the barracks cut H.sie's stored BdU tonnage (crew record 1) to 8 | a career with H.sie's BdU messages (without Stiebler's improvement) and a stored tonnage above 8: visit and leave the barracks |
| [A2-EXE-06](#a2-exe-06) | Stability / save folders | Opening a save or load list deleted or renamed a player's own `.bak` / `.tmp` backups of saves | a hand-made `MySave.sav.bak` (or `.tmp`) in a career patrol folder or SingleMissions, then open the list |
| [A2-MP-01](#a2-mp-01) | Multiplayer.act / in-mission saves | The four-file save commit of MP-04 could leave a mixed set of old and new files | saving over an existing name while another program holds the old `.sav` or `.isf` open, or a crash between the renames |
| [A2-MP-02](#a2-mp-02) | Multiplayer.act / in-mission saves | A broken `.isf` or a running log that lost data was committed as a good save | the disk fills while the `.isf` is written, or a write error on save.tmp earlier in the mission |
| [A2-MP-06](#a2-mp-06) | Multiplayer.act / in-mission saves | MP-03 refused every save of a mission when the unused replay file could not be opened | replay.tmp cannot be created at mission start or after a load (read-only or locked) while save.tmp can |
| [A2-MP-07](#a2-mp-07) | Multiplayer.act / in-mission saves | MP-05 covered two of its four causes: the mission could still stop being recorded | a lock on save.tmp at the moment a save reopens it, or an unwritable data folder at mission start |
| [A2-MP-08](#a2-mp-08) | Stability file helpers / in-mission saves | A write-protected save was replaced, and a second save over it left a mixed set | a player write-protects a save file and saves under the same name |
| [GW-SaveFileAs](#gw-savefileas) | FileManager / ini files (configs, careers, crew files) | An ini file is rewritten in place with unchecked writes; long keys or values overflow stack buffers | a crash, power loss or full disk while a config or career file is saved; a key, value or comment longer than its buffer |
| [GW-CreateIniData](#gw-createinidata) | FileManager / ini files | A very long line ends the reading of an ini file, and the rest is lost at the next save; long paths overflow | an ini file with a line of about 11000 characters or more; a file path of 255 characters or more |
| [GW-DeleteFiles](#gw-deletefiles) | sh3.exe / career saves | Deleting or loading a save also deletes the files of other saves whose names contain its name | two saves in one patrol folder where one name ends with the other (deleting "at1" removes "Sat1") |
| [A3-FIX-01](#a3-fix-01) | saves / sh3.exe, Multiplayer.act | A refused or failed in-mission save still replaced the crew file, map and message lists of the old save | an in-mission save over an existing name that fails or is refused (read-only file, disk error) |
| [A3-FIX-02](#a3-fix-02) | saves / Multiplayer.act, sh3.exe | An interrupted save commit that cannot be finished could cost the old save | a crashed commit, then an outside lock on a leftover file, then a second failing save of the same name (very unlikely) |

<a id="mis-24"></a>
### MIS-24: Directory scans: uninitialised _finddata_t on a missing folder; find handles never closed

- **Verdict:** milder than the entry
- **Cause:** CPlatformsLibrary::LoadPlatforms (Platforms.cpp:839-904) does `long h = _findfirst(mask, &fd); if (h == -1) _findclose(h);` and then falls into `do { ... } while (_findnext(h, &fd) == 0);`, so one iteration runs on the uninitialised stack `fd`; `_findnext(-1)` then fails and ends the loop. Neither LoadPlatforms nor CCountry::LoadRoster (UnitsRoster.cpp:612-636) calls `_findclose(h)` after a successful scan.
- **Trigger:** a missing Data\Air|Sea|Submarine|Land|Ordnance folder (stripped install) for the garbage pass; the handle leak happens on every start with stock data.
- **Effect:** the garbage pass normally does nothing: it needs `fd.attrib & _A_SUBDIR` set by stack garbage, and then `fopen` of a garbage path fails. Only if the garbage name is unterminated and long does `strcat` overrun the 256-byte `path`/`file` buffers (stack overflow, CTD). The leak is 5 + one per country find handles (each an open directory handle) for the life of the process: harmless in practice.
- **Fix:** `if (h == -1) return;` instead of the `_findclose(-1)`, and `_findclose(h);` after the loop in both functions.
- **Test:** native unit test on a temp directory tree (missing folder; handle count before/after with GetProcessHandleCount).
- **Notes:** the audit's "possible stack overflow from the unterminated name" is possible but unlikely; the realistic effect is a leak of a few handles. CCountry::LoadRoster does return on h == -1 (only the leak applies there).

<a id="mp-03"></a>
### MP-03: CReplayWriter::Save reports success when its own file is not open, so a save truncates `<name>.sav` to 0 bytes

- **Verdict:** confirmed
- **Cause:** Replay.cpp:761 `if (!m_pFile) return true;` in CReplayWriter::Save, called by SaveAs (Replay.cpp:702) after `fopen(name, "wb")` has already truncated the target. Writer C has m_pFile == 0 whenever: CPageModeC::Save's Open(save.tmp) failed at mission start (result ignored, MP-05); a previous save's `Open(.isf)` failed (Open calls Close first, which also clears m_Name, so save.tmp is never reopened); a previous save's final `Open(cur, append)` failed; or Save's own `fopen(m_Name, "ab")` reopen failed. Note that a SendNetChunk write error only sets m_bClosed and keeps m_pFile, so it does not hit this path.
- **Trigger:** after one of the failures above (unwritable or full disk, AV lock on save.tmp, too-long path), the next in-mission save. With an existing save of the same name (the UI asks "overwrite?": PageSaveInGame SaveCareerGame / AddName(0x7a6)) the previous `.sav` is destroyed. Rare, but it silently loses a save.
- **Effect:** wrong data saved: `<name>.sav` = 0 bytes counted as success; `.rsf` and `.psc` are written; then (in the m_Name-cleared case) `strcpy(cur, "")`, the `.isf` is written anew, and `Open("", 0, true)` fails, so the page shows "save failed" (0xbcf). If the writer was closed with m_Name still set (failed "ab" reopen), Save returns true for the `.sav`, and the .isf/cur steps may even succeed, so the player is told "saved" with an empty `.sav`. Loading: CReplayReader::Open rejects the empty `.sav` (header read error), the load reports an error. The crew file (and the `.msf` of a single mission) were written before the command, so they no longer match the old save.
- **Fix:** `if (!m_pFile) return false;` in CReplayWriter::Save, and in CPageModeC::Load refuse to start (before SaveAs) when writer C `IsClosed()` or has no file. Normal saves (file open) are unchanged.
- **Test:** emucheck harness on CReplayWriter::Save/SaveAs (0x1000b980/0x1000b880) with m_pFile = 0 and a target file of known content: must return false and (with the MP-04 fix) leave the target intact; native unit test of the rebuilt CReplayWriter.
- **Notes:** the full write-to-temp scheme is MP-04; the cause of the closed writer is MP-05.

<a id="mp-04"></a>
### MP-04: A save is several files written in place and one after another; any failure leaves a destroyed or mixed save set

- **Verdict:** confirmed
- **Cause:** every file of a save is opened "wb" on its final name and so truncated before its new content exists: SaveAs (Replay.cpp:702) for `.sav`/`.rsf`, ConvertFile (Replay.cpp:870) for `.psc`, Open (Replay.cpp:809) for `.isf`. The order is crew_config_<n>.cfg (and `<n>.msf` for a single mission, PageSaveInGame.cpp:318) -> `.sav` -> `.rsf` -> `.psc` -> `.isf`, and each step `goto fail`s without undoing the earlier ones. Write errors are partly invisible: ConvertFile ignores `fclose(out)` (Replay.cpp:876), where the buffered tail is written, and Convert checks fwrite only per 32 KB block; SaveAs ignores `fclose(f)` (Replay.cpp:706); CReplayWriter::Close ignores fflush/fclose.
- **Trigger:** disk full, an AV/backup lock, a removed medium, or a crash/power loss during an in-mission save over an existing name. Rare; the `.sav` is the big file (the whole message log since mission start), so "disk full" is the realistic case.
- **Effect:** wrong data saved. Either the old save is lost (truncated `.sav`/`.isf`), or a mixed set remains: new `.sav` + old `.isf` (failure at `.rsf`/`.psc`/`.isf` open). Loading the mixed set replays the new message log and then applies the old instant state (CPageModeB::Run): objects get old positions/states, messages may address ids that do not exist (FindObject returns 0, so mostly dropped). A truncated tail (fclose failure) gives a `.sav` that ends mid-chunk: ReadChunk stops there, so the load silently loses the end of the log.
- **Fix:** write each file to `<name>.<ext>.tmp`, check fwrite, fflush and fclose results, and only when all files are complete rename them over the old ones (MoveFileEx MOVEFILE_REPLACE_EXISTING), `.sav` last. The content and order of the data are unchanged, so normal saves are identical.
- **Test:** crafted environment: a native test of the rebuilt CPageModeC::Load against a directory with an existing save and a failing write (e.g. a read-only `.isf` target or a hook that fails the 3rd fopen): the old four files must stay byte-identical. In-game for disk-full.
- **Notes:** the crew file and `.msf` are written by sh3.exe before Command 0x12F, so a full fix also needs PageSaveInGame to write them to temporaries (or after the command succeeded). On a failed save with m_934 == 2 ("save and quit") the game quits anyway.

<a id="mp-05"></a>
### MP-05: A failed `.isf` open, a failed save.tmp reopen or a failed save.tmp create silently stops recording the mission

- **Verdict:** confirmed
- **Cause:** (1) PageModes.cpp:507 `if (!w->Open(name /*.isf*/, 0, false)) goto fail;`: Open (Replay.cpp:801) starts with Close(), which fcloses save.tmp, sets m_bClosed and clears m_Name; the fail path never reopens `cur`. (2) PageModes.cpp:521 `ok = w->Open(cur, 0, true)`: a failure closes the writer for good. (3) PageModes.cpp:445/448: CPageModeC::Save ignores both Open results. (4) Save's `fopen(m_Name, "ab")` (Replay.cpp:782) failing leaves m_pFile == 0. In every case SendNetChunk's `if (!m_bClosed && m_pFile)` drops each later chunk without any report.
- **Trigger:** a save name/path for which the `.isf` cannot be created (read-only or full disk, path too long, invalid characters that passed the edit box), an AV lock of save.tmp, or a data folder that is not writable (Program Files under UAC without virtualisation) at mission start. Rare.
- **Effect:** wrong data saved: from that point the mission's message log is no longer recorded; every later save of this mission either fails or truncates its slot (MP-03). The player learns it only when a load fails or misses everything after the failure point.
- **Fix:** in CPageModeC::Load save `cur` before step 5 and on every failure after it reopen it with `w->Open(cur, 0, true)` plus SetOffset/SetTime(t); make CPageModeC::Save check both Open results and report (Trace + a flag the save page can show). No change when all opens succeed.
- **Test:** native unit test of the rebuilt Load with an `.isf` name that cannot be opened: afterwards writer C must have m_pFile != 0 on save.tmp, and a following SendNetChunk must append.
- **Notes:** related MP-03 (consequence), MP-06 (load side).

<a id="mp-108"></a>
### MP-108: CFileMessage::OnReceive uses the peer-supplied file name as a path (traversal)

- **Verdict:** confirmed
- **Cause:** FileTransfer.cpp:483-487 builds `sprintf(m_Path, "%s/%s", GetUserPath(), m_Name)` (or uses BuildPath) from m_Name read off the network (Serialize case 1). It then calls `RemoveFile(m_Path)`, and every later chunk does WriteBinaryFile(m_Path, ..., append). Nothing rejects `..\` or `../`.
- **Trigger:** MP: any peer in the session. The transfer runs during loading, for PlayerSettings and the map.
- **Effect:** deletion or overwrite of any file the game process can write.
- **Fix:** accept only the names the game sends (Data/Cfg/PlayerSettings.cfg and Data/Cfg/themap.map, compared case-insensitively), and reject `..`, `:` and leading separators.
- **Test:** native unit test of the name check.
- **Notes:** security rather than stability; low priority while MP is LAN-only.

<a id="mp-114"></a>
### MP-114: CLobbyRemote: uninitialised socket on early exits, unchecked fopen, leaked handle, synchronous download

- **Verdict:** confirmed
- **Cause:**  - LobbyRemote.cpp:515-551: `if (!ini) return;` and the error-5000 return happen before `m_nSocket = socket(...)`, and ~CLobbyRemote (:566) closes the garbage value. - Download (:181-210) does `FILE *f = fopen(path, "w"); ... fwrite(buf, 1, n, f); fclose(f);` with no null test. - The InternetOpenUrlA handle `file` is never closed, only `net`. Closing the parent should also release the child, so this leak is small. - The download runs synchronously on the game thread.
- **Trigger:** opening the ubi.com page (Master::CreateRemoteLobby) with: - a modified ini whose ConnectURL lacks "dp=%s" or "user=%s" (error 5000); - an unwritable data folder (fopen returns NULL, then fwrite(NULL) crashes); - a network where gsconnect.ubisoft.com resolves but does not answer (freeze until the WinINet timeouts).
- **Effect:** CTD (the fopen case), closesocket on a random handle, or a UI freeze.
- **Fix:** initialise m_nSocket = -1 first; test f; close `file`; set short WinINet timeouts, or skip the download when the remote service is known to be dead.
- **Test:** native unit test with an unwritable data path and a bad URL.
- **Notes:** none.

<a id="ga-13"></a>
### GA-13: Net game settings OK: themap.map write result ignored; a mission with 0 human slots sets the session maximum to "0"

- **Verdict:** confirmed
- **Cause:** `WriteBinaryFile(mapPath, data, size, false)` (SH3/Pages/PageNetGameSettings.cpp:130) is not tested and StartNetGame() runs anyway; when `m_humanPlayers < atoi(m_maxPlayers)` and the player accepts, `itoa(m_humanPlayers, m_maxPlayers, 10)` (:124) stores "0" for a mission without human slots.
- **Trigger:** a read-only or full data folder (host), or a broken .mis without human player slots.
- **Effect:** the clients receive the previous themap.map (looks like a desync); a session with maximum 0 players that nobody can join.
- **Fix:** test the write and show the 0xc14 message (as for the read failure) instead of starting; clamp the maximum to at least 1 (or refuse the mission). Only the failure cases change.
- **Test:** native test with a failing write stub; crafted .mis without human slots.
- **Notes:** the 0-player clamp only changes broken-mission behaviour; A is acceptable.

<a id="sh3a-30"></a>
### SH3A-30: SaveScreenshot writes BMP rows without the 4-byte row padding

- **Verdict:** confirmed
- **Cause:** `SaveScreenshot` (0x004016f0) writes `fwrite(data, width, height * 3, f)`: the tightly packed 24-bit rows that `GetScreenPixels` -> `ReadSurface` return, while a BMP requires every row padded to a multiple of 4 bytes. `bfSize = pixels * 3 + 56` is 2 bytes too large and ignores the padding; `biSizeImage = 0` is legal for BI_RGB. The EngAlloc result and fwrite/fclose results are not tested.
- **Trigger:** any back-buffer width with `width * 3 % 4 != 0`, i.e. width not a multiple of 4 (1366x768, 1600x900 is fine, 1366 is not; odd window sizes). F11 screenshots and Shift+F11 sequence captures. Stock 4:3 modes (800, 1024, 1280) are multiples of 4.
- **Effect:** the file is written but readers interpret it with padded rows: skewed / sheared images or a "corrupt file" error. No crash, no game state affected.
- **Fix:** write row by row with `(4 - width * 3 % 4) % 4` zero bytes after each row and set `bfSize = 54 + rowStride * height`; test `data` for NULL. Widths that are multiples of 4 produce identical files except for the corrected bfSize.
- **Test:** native unit test of the writer with a 13x3 synthetic buffer, then open the BMP with a standard decoder.
- **Notes:** not player-visible gameplay; output-file correctness only. GetBackBuffer's surface is also used untested in GetScreenPixels (TEXMGR_dx.CPP:695), a separate Kernel nit.

<a id="krn-04"></a>
### KRN-04: cEngAnswer::CreateTexture: unchecked fopen, unbounded strcat into path[0x200], dangling sTexture::pixels

- **Verdict:** confirmed (fopen, strcat, case-3 fwrite); the dangling-pixels part is milder (practically unreachable)
- **Cause:** Kernel/Load.cpp CreateTexture (0x10007690): `strcpy(path, "tex/"); strcat(path, name);` with `path` = `char path[0x200]` (Kernel.h:2058, cEngAnswer+0x2020) and `name` straight from the chunk (data+0x24 / +0x2c), no bound. After `!_stat(path, &st)` it does `FILE *f = fopen(path, "rb"); fseek(f, ...)` with no `if (!f)`. In Answer case 3, `if (!(f = fopen(path, "wb")) && WriteMessage) { ...return 0; }` falls through to `fwrite(data, 1, dataSize, f)` with f NULL when WriteMessage is NULL. NewTexture stores the caller's buffer as `pixels` (TEXMGR_dx.CPP:48) and CreateTexture then `delete buf`; sTexture::Load re-reads pixels (`gliReadTGA((char *)pixels)`) only when it is called again with `renderTarget == false`, i.e. via sTexture::Update after a failed first load.
- **Trigger:** fopen failing after a successful stat: the texture file locked by another program (an editor, antivirus, a mod manager replacing files) or no read rights; rare. Over-long name: a model chunk with a texture name > ~0x1fb characters (only crafted/damaged files; real names are short). The case-3 write path needs `fromFile == 0` (texture data embedded and written out) plus a failing write in tex/ (read-only game folder, Program Files without rights) and no WriteMessage callback. The pixels path needs a texture whose first Load failed and that is later Updated; not found in practice.
- **Effect:** NULL FILE* into fseek/ftell/fread (msvcrt asserts/AV) = CTD while loading a model; stack-free but object-internal overflow of cEngAnswer fields after +0x2220 (heap corruption) for long names; CTD in fwrite(NULL); use-after-free read for pixels.
- **Fix:** `if (!f) return 0;` (the caller already handles a NULL texture by creating a pending slot); bound the path with `_snprintf(path, sizeof path - 1, "tex/%s", name)` and terminate; in case 3 `if (!f) return 0;` independent of WriteMessage; after a successful upload in CreateTexture/case 3 set `t->pixels = 0` only if the texture is never re-Loaded from pixels (or keep a private copy). Normal loads unchanged.
- **Test:** emucheck harness on 0x10007690 with a stubbed _stat returning 0 and fopen returning NULL (original faults in fseek); crafted .dat with a 600-character texture name checked for the 0x200 overflow; native test for case 3 with a read-only tex folder.
- **Notes:** related KRN-02 (same slot/texture path). The dangling pixels item could be dropped from the fix plan or handled as a hardening note.

<a id="krn-22"></a>
### KRN-22: CreateIniData returns early without fclose, leaving an empty but named file object that SaveFile writes back

- **Verdict:** confirmed
- **Cause:** FileManager/IniFile.cpp CreateIniData (0x10005dc0): `strcpy(m_szFileName, file)` and `fp = fopen(path, "rb")` happen first; then `if (m_bCrypted) { if (!crypted) return false; ch = fgetc(fp); if (ch == -1) return false; ... }` returns without `fclose(fp)` and with m_szFileName still set and no sections loaded. Callers (Main.cpp:241, CareerUtils.cpp:285/1122/1129, PageLoadCareer.cpp:73-95, PageCareerNew.cpp:98, ...) ignore the return value.
- **Trigger:** a CIniFile with m_bCrypted already true (constructed crypted, or reused after loading a crypted file: CreateIniData does not reset m_bCrypted) given a plain-text file (a user or tool decrypted/edited a crypted career file), or a crypted file of exactly 1 byte (truncated by a crash/full disk). Uncommon; the reuse case is the most plausible (the same global CIniFile objects are reused for many files in PageLoadCareer).
- **Effect:** one leaked FILE handle per occurrence (CRT has 512 streams); the object is empty but named after the file, so the next SetPrivateProfile* + SaveFile writes a file holding only the new keys, overwriting the user's whole file (career/config data loss).
- **Fix:** `fclose(fp)` on every early return; on failure clear `m_szFileName[0] = 0` so SaveFile refuses; optionally reset `m_bCrypted` from the constructor value per load. Successful loads unchanged.
- **Test:** native unit test: CIniFile(crypted=true) + CreateIniData(plain file) then SaveFile: original truncates the file and leaks the handle (check with _fcloseall count), fix leaves the file untouched.
- **Notes:** the same function also overflows `path[0x100]`/`m_szFileName` with long paths (strcpy) and drops the file tail after a 0x2b0a-character line (GROUNDWORK table 2); fix those in the same change.

<a id="a2-exe-02"></a>
### A2-EXE-02: Leaving the barracks cut H.sie's stored BdU tonnage (crew record 1) to 8

- **Verdict:** ours: defect of the stage-2 fixes SH3A-46 / SH3A-13 (found by audit 2; the call path CONFIRMED by the verification: corruption of H.sie's saved value).
- **Cause:** `CGameInfo::LoadCrewConfig` (game/gameinfo.cpp) clamped the grade of every crew record to 0..8 after reading it. Crew record 1's `Grad` is not a grade: H.sie's patch keeps the last tonnage reported to BdU there (`bduLastTonnage`). `LoadCrewFile` already exempted record 1; `LoadCrewConfig` did not. The save-compatibility review had listed this site as "reads the templates", but `CPageBarracks::OnClose` calls it on every close of the barracks, and in a running career the ini it reads is the career's own crew file.
- **Trigger:** a career with H.sie's BdU messages on and without Stiebler's improvement (which stores 0), a stored tonnage above 8 (any patrol report sent), then visit and leave the barracks.
- **Effect:** the stored tonnage became 8, the next career save wrote `Grad=8` into the crew file, and the first BdU answer of the next patrol was chosen from the wrong tonnage difference. This changed what is saved (rule 1 of WRITING_FIXES: H.sie's crew-record-1 data). No crash.
- **Fix:** `STAB_DO(if (i != 1) g_crew[i].m_grade = StabClamp(g_crew[i].m_grade, 0, 8))` (gameinfo.cpp:4896), the same exemption as in `LoadCrewFile`. Under [Stability] Enabled; with Enabled=0 there is no clamp at all, as in the original.
- **Test:** by reading (the verification traced which function last re-creates the crew ini before a barracks close). Not run in the game. A check in the game: note record 1's `Grad` in the career's crew file, open and leave the barracks, save, and compare.
- **Notes:** [SAVE_COMPAT_REVIEW.md](SAVE_COMPAT_REVIEW.md)'s statement "LoadCrewConfig reads the templates, not saves" is wrong (audit2/README.md lists it as a document to correct). Parent entries: [SH3A-46](#sh3a-46), SH3A-13.

<a id="a2-exe-06"></a>
### A2-EXE-06: Opening a save or load list deleted or renamed a player's own `.bak` / `.tmp` backups of saves

- **Verdict:** ours: defect of the stage-2 support code of MP-04 (the leftover cleaner `StabCleanSaveLeftovers`); found by audit 2, CONFIRMED by the verification (data loss).
- **Cause:** stage 2 writes a save to temporaries and replaces the old files only when the set is complete ([MP-04](#mp-04)). The cleaner that removes what an interrupted save left behind looked, in the current save folder, for every `<x>.<ext>.bak` and `<x>.<ext>.tmp` whose `<ext>` is a save extension (sav, isf, psc, rsf, cfg, map ...). It deleted them, or renamed a `.bak` without its final file into place. Nothing told it whether the file was its own leftover.
- **Trigger:** a player (or a tool) keeps a backup such as `MySave.sav.bak` or `crew_config_MySave.cfg.bak` next to the save, then opens the load or save list of that patrol. Only career patrol folders and `SingleMissions` are swept.
- **Effect:** the backup was deleted, or, when the original file was missing, became a listed save.
- **Fix:** this build's temporaries have names no player or tool makes: `<file>.sh3tmp` and `<file>.sh3bak` (Stability/StabFile.h:11-16, `STAB_TMP_SUFFIX` / `STAB_BAK_SUFFIX`). `StabReplaceFile`, the save-set commit, the recovery and the cleaner use them, and `StabCleanSaveLeftovers` (StabFile.h:372) looks only for `*.sh3bak` / `*.sh3tmp` and checks that the long name really ends so. The writers were changed with it: the ini temporary (FileManager/IniFile.cpp:92, :99) and the four save temporaries (Multiplayer/PageModes.cpp). A normal save behaves as before. Under [Stability] Enabled (the cleaner and the replace run only with the fixes on).
- **Test:** native test `TestCleanLeftovers` in src/tests/Stability/test_stab_file.cpp: foreign `.bak` / `.tmp` files survive, our own leftovers are handled. Not run in the game.
- **Notes:** a `.bak` / `.tmp` left by an interrupted save of an earlier build of this branch (before the rename) is no longer cleaned up; it is no longer treated as ours. The fix log notes that src/tests/FileManager/test_fm_inifile_stab.cpp still checks the old name `stab_save.ini.tmp` (passes, but should test `.sh3tmp`); not checked whether that was updated since. The later save-set work is in A3-FIX-01 / A3-FIX-02.

<a id="a2-mp-01"></a>
### A2-MP-01: The four-file save commit of MP-04 could leave a mixed set of old and new files

- **Verdict:** ours: defect of the stage-2 fix MP-04 (corruption; in this case worse than the original); confirmed (verified by the reviewing session of audit 2).
- **Cause:** `StabCommitSaveSet` replaced `.rsf`, `.psc`, `.isf`, `.sav` one after another. When one replace failed it carried on with the next file and nothing put back the files already replaced. A crash between the renames had the same result, and the next folder listing then deleted the remaining temporary, which made the mixed set permanent.
- **Trigger:** another process holds the old `.sav` or `.isf` open without delete sharing (a backup or sync client on the Documents folder, a virus scanner) while the player saves over an existing name; or a crash or power loss in the commit window. Plausible, not observed.
- **Effect:** a new `.sav` with an old `.isf` (or the reverse): a save that loads without a warning into a wrong state. The original opens `.sav` first, so the same lock failed the save before any file was touched.
- **Fix:** Stability/StabFile.h. Before anything is touched: every temporary must exist, a stale `.sh3bak` of the name is removed, and every old file must be replaceable ([A2-MP-08](#a2-mp-08)). Step 1 moves all old files to `<name>.<ext>.sh3bak`, step 2 moves all temporaries in, step 3 removes the `.sh3bak` files. A failure in step 1 or 2 moves everything back; the old set stays and the save reports failure. `StabRecoverSaveSet` finishes an interrupted commit after a crash by the same rule (while a temporary of the set is left, everything goes back; with none left only the `.sh3bak` files go). `CPageModeC::Load` (Multiplayer/PageModes.cpp:504) finishes an earlier interrupted commit of the same name first; a failed commit discards its temporaries (:571). Audit 3 extended the set to the save's side files (crew file, `.msf`, map, message lists: A3-FIX-01) and moved the removal of a stale `.sh3bak` behind all checks (A3-FIX-02). Gated by [Stability] Enabled. No save-format change: the final file names and contents are the same.
- **Test:** `src/tests/Stability/test_stab_file.cpp` TestSaveSet (missing temporary, locked `.sav` in step 1 with rollback, new name) and TestCleanLeftovers (crash in step 1, 2 and 3). Not run in the game.
- **Notes:** limit: a new name (no old set) that crashes in step 2 can leave the first files of the new set without its `.sav`; such a set is never listed and the next save over the name replaces it. Related: [MP-04](#mp-04), [A2-MP-02](#a2-mp-02), [A2-MP-08](#a2-mp-08), A2-EXE-06 (the `.sh3tmp` / `.sh3bak` names), A3-FIX-01, A3-FIX-02, A3-REV-01 (with a foreign Multiplayer.act the save is not all-or-nothing; unsupported).

<a id="a2-mp-02"></a>
### A2-MP-02: A broken `.isf` or a running log that lost data was committed as a good save

- **Verdict:** confirmed (corruption) by the audit 2 verification. The unchecked writes are the original's (it wrote in place with the same outcome); the defect is that the stage-2 fix MP-04 ("replace the old set only when all four files are complete") did not cover the fourth file, and that MP-03's "refuse when the log writer is closed" was not implemented.
- **Cause:** the `.sav`, `.rsf` and `.psc` temporaries had their writes and closes checked, the `.isf` did not. A failed `.isf` write sets `m_bClosed` in `SendNetChunk` and every later chunk is dropped; `Open` of the running log then closes the `.isf` through `Close`, which ignores `fflush` / `fclose` and overwrites the flag. Nothing called `IsClosed()`. Second case: a write error on save.tmp during play closes the log writer; the next save copied the truncated log, reopened the writer and reported success.
- **Trigger:** the disk fills while the `.isf` is written (the last file, after the large `.sav`), or an earlier write error on save.tmp.
- **Effect:** the old complete save is replaced by a new `.sav` with a truncated `.isf`, and the page says "saved"; or every later save of the mission has a hole in its log.
- **Fix:** Multiplayer/Replay.cpp: a new flag `m_bStabLost` in `CReplayWriter` (in the padding; the size stays 0x8138, checked at compile time), set when `SendNetChunk` drops a chunk and when `Save`'s close of the running log fails; `Save` returns false when the log has lost data. A new virtual slot 14 `StabState()` (0 = file open and complete, 1 = no file and nothing lost, 2 = data lost). Multiplayer/PageModes.cpp: before the first copy the save is refused while the log writer is closed or its state is not 0; the log is checked again before it is closed for the `.isf`; after the instant saves the `.isf`'s state is read before the log is reopened, and a broken `.isf` discards the temporaries instead of committing. Gated by [Stability] Enabled. No save-format change.
- **Test:** by reading (audit 3 fix_round.md: found correct). Not run with a full disk.
- **Notes:** a writer that lost data is not reopened, so later saves of that mission keep refusing a log with a hole ([A2-MP-07](#a2-mp-07)). Related: [MP-03](#mp-03), [MP-04](#mp-04), [MP-05](#mp-05).

<a id="a2-mp-06"></a>
### A2-MP-06: MP-03 refused every save of a mission when the unused replay file could not be opened

- **Verdict:** ours: defect of the stage-2 fix MP-03; confirmed by the audit 2 verification.
- **Cause:** with MP-03, `CReplayWriter::Save` returns false for any writer without a file. Writer B (replay.tmp, the `.rsf`) is opened with the result ignored and is never attached to the recorder (MP-07: nothing reads `.rsf`). If that open failed, the original wrote an empty `.rsf` and completed the save.
- **Trigger:** replay.tmp cannot be created or appended at mission start or after a load while save.tmp can. Rare.
- **Effect:** every save of that mission was refused, for a file that is not read.
- **Fix:** Multiplayer/PageModes.cpp:517: when writer B's `SaveAs` fails and writer B has no file (`StabState() == 1`), the save goes on with the empty `.rsf`. MP-03's check stays for writer C (the log that matters). Gated by [Stability] Enabled.
- **Test:** by reading (audit 3 fix_round.md checked the state logic). Not run.
- **Notes:** related: [MP-03](#mp-03), [MP-07](#mp-07), [A2-MP-02](#a2-mp-02).

<a id="a2-mp-07"></a>
### A2-MP-07: MP-05 covered two of its four causes: the mission could still stop being recorded

- **Verdict:** ours: the stage-2 fix MP-05 was incomplete (FIX_STATUS said "fixed"); the two remaining causes are the original's behaviour. Confirmed by the audit 2 verification.
- **Cause:** (cause 4 of MP-05) when `Save`'s own reopen of save.tmp fails, the fail path did nothing because the log's name was taken only after the three copies. (cause 3) `CPageModeC::Save` ignored both `Open` results at mission start.
- **Trigger:** a lock on save.tmp at the moment of the reopen, or an unwritable data folder at mission start.
- **Effect:** the mission is no longer recorded. Since MP-03 each later save reports failure instead of writing an empty `.sav`, but the log is lost.
- **Fix:** Multiplayer/PageModes.cpp: the log's name and time are taken before the first `SaveAs` (with the fixes on). On the fail path the running log is reopened when this save started with it intact and the writer is left without a file; a writer that lost data is not reopened, so later saves keep refusing a log with a hole. `CPageModeC::Save` returns false when save.tmp cannot be opened; the mission still starts as before (the caller ignores the result) and every save then refuses through [A2-MP-02](#a2-mp-02). Gated by [Stability] Enabled.
- **Test:** by reading. Not run.
- **Notes:** related: [MP-05](#mp-05), [MP-03](#mp-03).

<a id="a2-mp-08"></a>
### A2-MP-08: A write-protected save was replaced, and a second save over it left a mixed set

- **Verdict:** ours: defect of the stage-2 fix MP-04; confirmed-different (worse than reported) by the audit 2 verification.
- **Cause:** `rename` moves a read-only file, so `StabReplaceFile` replaced a write-protected `.sav` / `.isf`. The original's `fopen(name, "wb")` failed on it and the save was refused. The backup copy then could not be removed (read-only), and on the next save over the same name the `.sav` replace failed after the other three files had been replaced.
- **Trigger:** write-protect a save file, then save over that name (twice for the mixed set). A plain user action.
- **Effect:** the protected save is overwritten and a `.bak` stays in the folder; after the second save the folder holds the old `.sav` with the new `.isf`.
- **Fix:** Stability/StabFile.h: `StabCanReplace` refuses an existing file that cannot be opened for writing (read-only, or locked), as the original refused it. It runs in `StabReplaceFile` and in the commit's pre-check, before anything is renamed. CRT calls only (Multiplayer.act imports no GetFileAttributesA). Audit 3 applied the same rule to the save's side files: a save is refused when any of its files is read-only (A3-REV-07; 1.4b saved and silently kept a read-only side file). Gated by [Stability] Enabled.
- **Test:** `src/tests/Stability/test_stab_file.cpp` (read-only final, `StabReplaceFile` and the set). Win32 semantics; not run in the game.
- **Notes:** related: [MP-04](#mp-04), [A2-MP-01](#a2-mp-01), A3-FIX-01, A3-REV-07.

<a id="gw-savefileas"></a>
### GW-SaveFileAs: An ini file is rewritten in place with unchecked writes; long keys or values overflow stack buffers

- **Verdict:** confirmed (original 1.4b bug, found by the save/load reading of GROUNDWORK.md section 4).
- **Cause:** `CIniFile::SaveFileAs` (0x10004d80) and `SaveFile` (0x10005170) open the target with truncation and write section by section; `fwrite` / `fclose` results are ignored, true is returned and the modified flag is cleared whatever happened. Names, keys, values and comments are copied with `strcpy` / `sprintf` into stack buffers of 0x100 / 0x200 / 0x2800 bytes.
- **Trigger:** a crash, power loss or full disk during the write of any ini-format file (main.cfg, Careers_*.cfg, Patrols.cfg, crew_config files ...); or an over-long key, value or comment.
- **Effect:** a truncated config or career file; a stack overflow (crash) for over-long strings.
- **Fix:** FileManager/IniFile.cpp: with the fixes on the same bytes go to a temporary `<file>.sh3tmp` (when the name fits MAX_PATH), and `StabCloseAndReplace` moves it over the old file (MoveFileExA) only when every write and the close succeeded; otherwise the old file stays and the object stays "modified". `StabCopy` cuts only where `strcpy` overflowed. Gated by [Stability] Enabled. No format change.
- **Test:** native tests: Stability file helpers; FileManager `--stability` (`test_fm_inifile_stab`).
- **Notes:** behaviour differences recorded in SAVE_COMPAT_REVIEW.md: a path too long for the suffix is written in place as before (the first version refused 252-254 characters); a read-only target is refused (MoveFileExA). The temporary was `<file>.tmp` until audit 2 (A2-EXE-06: only names of our own, `.sh3tmp` / `.sh3bak`, are cleaned up). A2-MP-12: `ferror` instead of `FILE::_flag`. Not checked: the temporary-and-rename save under UAC file virtualisation (a game installed in Program Files). The missing escaping of `[ ] ; = |` in values (GROUNDWORK section 4) is not changed: it would change the file format.

<a id="gw-createinidata"></a>
### GW-CreateIniData: A very long line ends the reading of an ini file, and the rest is lost at the next save; long paths overflow

- **Verdict:** confirmed (original 1.4b bug, GROUNDWORK.md section 4).
- **Cause:** `CIniFile::CreateIniData` (0x10005dc0) stops parsing at a line that fills its line buffer (0x2b0a characters) and reports success; the file name is copied into `m_szFileName[0xff]` and a local path buffer without a length test.
- **Trigger:** a line of 11018 or more characters (no SH3 writer can produce one: the longest is key 255 + `=` + value 10239 + `;` + comment 511 = 11007); a path of 255 or more characters.
- **Effect:** the tail of the file is silently dropped and written back short on the next save; a buffer overflow for a long path.
- **Fix:** FileManager/IniFile.cpp: with the fixes on the over-long line is cut and the following lines are read; a path that does not fit is refused (returns false). Gated by [Stability] Enabled. No format change.
- **Test:** FileManager native tests with `--stability`.
- **Notes:** audit 3 (A3-SIDE-08) records the non-faulting difference: an overlong line no longer ends the read. Related: [GW-SaveFileAs](#gw-savefileas).

<a id="gw-deletefiles"></a>
### GW-DeleteFiles: Deleting or loading a save also deletes the files of other saves whose names contain its name

- **Verdict:** confirmed (original 1.4b bug, GROUNDWORK.md section 4).
- **Cause:** `CGameInfo::DeleteFiles` (0x4e2200) matches the files to delete with `strstr(fd.name, "<name>.")`, a substring match. It also changes into the save folder and does not change back when the folder search finds nothing.
- **Trigger:** two saves of one patrol where one name is the tail of another; an empty or missing folder for the directory part.
- **Effect:** the other save's files are deleted (data loss); later relative paths (`data\...`) resolve in the wrong folder.
- **Fix:** game/gameinfo.cpp: with the fixes on only names that start with `<name>.` or with `crew_config_<name>.` match; the working directory is restored. Every side file of a save is named `<name>.<ext>`, so nothing of the deleted save is left behind. Gated by [Stability] Enabled. No format change.
- **Test:** by reading (SAVE_COMPAT_REVIEW.md). Not run in the game.
- **Notes:** the same substring match in the in-mission load page is SH3B-49.

<a id="a3-fix-01"></a>
### A3-FIX-01: A refused or failed in-mission save still replaced the crew file, map and message lists of the old save

- **Verdict:** ours: gap of the stage-2 fix A2-MP-01 (the all-or-nothing save set). Audit 3 verdict: CONFIRMED; not a regression (1.4b destroyed the old save entirely in the same case). Read by the lead.
- **Cause:** A2-MP-01 wrote only the four core files (`.rsf .psc .isf .sav`) as temporaries and committed them together. The side files were still written in place before the commit: `crew_config_<name>.cfg` and `<name>.msf` by sh3.exe before the save command, the six message lists (`.hlm .nav .wea .rad .son .wat`) and `<name>.map` during it.
- **Trigger:** an in-mission save over an existing name that is refused or rolled back.
- **Effect:** a mixed save: the old `.sav` next to a newer crew file (stations, fatigue, wounds, deaths), map and message lists. The fix log checked that the crew file really differs in ways an older `.sav` does not carry.
- **Fix:** under `[Stability] Enabled`. Every side file is written as `<file>.sh3tmp` and is part of the same commit, rollback and crash recovery as the core files (Stability/StabFile.h: 13 files, the `.sav` last; `StabSaveSetUsesTmp` is the one rule all writers ask). Side files are optional (a message list is written only when a message is active; the `.msf` only for a single mission). A zero-length `<name>.map.sh3tmp` means "this save has no map file". A file without an old version gets a small marker as its `.sh3bak`, so a rollback removes the new file instead of leaving it. Writers: SH3/Pages/PageSaveInGame.cpp (crew file from a copy of the old one, `.msf`), game/gameinfo.cpp:246-254 (lists), Menu/MapTools.cpp:988-1009 (`.map`), Multiplayer/PageModes.cpp:486-490. `StabFinishSideFiles` puts waiting side files in place when the save was written by a Multiplayer.act that does not commit the set. A normal save produces the same bytes as before. With `Enabled=0`, or a path too long for the rule, every writer writes in place as the original.
- **Test:** native test `src/tests/Stability/test_stab_file.cpp` (new `TestSideFiles`, three more leftover cases); the fix log says it was not compiled or run by the fixing agent, the later commit messages report the native suites passing. The review read the set with this build's Multiplayer.act and found it correct. Not run in the game (PLAYTEST.md section 5).
- **Notes:** changed limit: the temporaries are used when `strlen(dir) + strlen(name) + 24 < 256` (before: `<dir>/<name>.psc.sh3tmp` under 260); saves with a path of about 232 to 247 characters are now written in place. New refusal (A3-REV-07): a read-only crew file, `.map`, `.msf` or message list refuses the whole save with "save failed"; 1.4b saved and silently kept the old file. With a foreign (original or GWX) Multiplayer.act the save is not all-or-nothing and a crash right after the save command can leave a new core with old side files (A3-REV-01; unsupported configuration, not changed). Left open on purpose: a crash while a "no old file" marker is written can leave an empty `.rsf` (nothing reads it). `SaveCareerGame` still adds a new name to its list before the command (original). Related: [A3-FIX-02](#a3-fix-02), A2-MP-01, A2-MP-08.

<a id="a3-fix-02"></a>
### A3-FIX-02: An interrupted save commit that cannot be finished could cost the old save

- **Verdict:** ours: defect of the stage-2 fix A2-MP-01. Audit 3 verdict: CONFIRMED for the code path; the trigger needs an earlier crashed commit plus an outside file lock plus a second failure (latent data loss). Read by the lead.
- **Cause:** (1) the commit's pre-check removed a stale `.sh3bak` of each file inside the per-file loop, so file 0's backup was gone before files 1 to 3 were checked. (2) `Load` ignored a failed recovery of an earlier interrupted commit and went on to write new temporaries. (3) In a rollback `StabRecoverSaveSet` also moved good old files that had no backup to `.sh3tmp`, where the discard deleted them.
- **Trigger:** see the verdict; not reachable by a user action alone.
- **Effect:** the old save's files could be deleted although the new save failed.
- **Fix:** under `[Stability] Enabled`. `Multiplayer/PageModes.cpp:504-509`: when the recovery of an earlier commit fails, the save fails (`goto fail`) before anything is written. `SH3/Pages/PageSaveInGame.cpp`: sh3.exe refuses the save (the "save failed" box) before it writes its own files when `StabDiscardSaveSet` returns 0. `StabFile.h:217-227`: in a rollback only a file that has a `.sh3bak` is moved. `StabFile.h:245-253`: the commit removes nothing in its pre-check and refuses while any `.sh3bak` of the set exists. This is stricter than the audit's proposal (a second loop for the removal), which would still have removed file 0's backup before finding that file 3's cannot be removed. One state no commit can leave (a file, its temporary and its backup all present) is resolved by keeping the file and dropping the backup, so a name cannot be refused for good.
- **Test:** native test added (a held `.sh3bak`: `StabDiscardSaveSet` returns 0 and keeps the temporaries; after the handle is closed it finishes). The review read the code and found it correct. Not run in the game.
- **Notes:** in the game the stricter pre-check changes nothing: the recovery has finished or the save has failed before the commit runs. Related: [A3-FIX-01](#a3-fix-01).

## Object lifetime: use after free, dangling pointers, double free (47)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [COL-03](#col-03) | SH3Collisions / EnvSim / controllers | An Explossive object deletes itself immediately, inside the scene traversal (possible chain-explosion CTD) | a shell/depth charge/torpedo hitting an explosive scene object (mine, ammo barrel, explosive harbour part) tha... |
| [COL-07](#col-07) | SH3Collisions / EnvSim / controllers | DamageEffects can delete itself inside Action(0), and three callers keep using `this` | a DamageEffects on an object without zones, or a missing/empty Zones.cfg, that receives a network message or i... |
| [COL-12](#col-12) | SH3Collisions / EnvSim / controllers | ShipDamageState registers as a hit listener and never unregisters | the only creator is CInteriorSMProxy::Action (EffectManagers/InteriorSMProxy.cpp:62-66), once per session, int... |
| [COL-16](#col-16) | SH3Collisions / EnvSim / controllers | CHitListeners::OnHit iterates the live vector | no stock listener changes the registry inside OnHit: ShipDamageState registers in Action, ShocksCollision/CMec... |
| [COL-22](#col-22) | SH3Collisions / EnvSim / controllers | Sphere queries can return a stale m_pHit (dangling object) | amun_Torpedo's near-bottom test (SH3Sim/Torpedo.cpp:599 `mgr->Trace(0, pos, 0.2f, this)`) detonates with that ... |
| [COL-76](#col-76) | SH3Collisions / EnvSim / controllers | FadeObject deletes a parentless object from inside that object's render-controller loop | a FadeObject with DeleteMe set on a parentless object that is still run (a separate root such as a camera or i... |
| [COL-94](#col-94) | SH3Collisions / EnvSim / controllers | BezierWP ClearLink / SetLink keep the old resolved next waypoint | only editor/interface code calls SetLink/ClearLink (declarations in BezierWaypoint.h and camera/CameraBehavior... |
| [MIS-43](#mis-43) | Mission / SimData / StateMachine | Console "reload": the detached class's freed name is used as a map key | the developer console command `reload <file> <graph>...`, only if the game console is reachable in the retail ... |
| [MIS-45](#mis-45) | Mission / SimData / StateMachine | FakeActionCtl: a refused registration leaves a deleted action in the local map, and the next entry of the same name writes into it | a FakeActionCtl whose Inputs list has two entries with one InputName that is already registered (a second obje... |
| [MIS-46](#mis-46) | Mission / SimData / StateMachine | A condition can insert a transition into the state vector that Process is iterating | a graph state with its own scripted `WaitForAnim` self-loop, entered with queued animations before any PlayAni... |
| [MIS-47](#mis-47) | Mission / SimData / StateMachine | Instances keep a pointer to the class's handle cell, and ~CStateMachineClass frees it | a "StateMachineClass" global-list instance deleted while a character's StateMachineWrapper / SMActionInst stil... |
| [MIS-56](#mis-56) | Mission / SimData / StateMachine | At DLL unload, CActionsCleanup calls DeleteMe on actions whose code may already be unloaded | process exit with such a controller never destroyed. The plugins are never FreeLibrary'd (see MIS-55), so at E... |
| [MIS-58](#mis-58) | Mission / SimData / StateMachine | g_pHighlighted is never cleared when its contact is deleted (dangling contact into the selection slots) | highlight a ship in the binoculars/UZO/periscope, leave the view, wait past the contact's lifetime (60 s for a... |
| [MIS-59](#mis-59) | Mission / SimData / StateMachine | m_pClosest[] keeps deleted contacts; MisCmd posts the pointer to the UI | the message is not delivered (sent == 0: no receiver in the current view/state) until the contact expires. In ... |
| [MIS-60](#mis-60) | Mission / SimData / StateMachine | The sonar-tracking target (CGunTargeting::m_n1c) is a raw contact pointer that deletion does not clear | a contact lifetime shorter than about 40 s: the tracking candidates carry sensor flag 8, whose lifetime is the... |
| [MIS-68](#mis-68) | Mission / SimData / StateMachine | Contacts hold raw unit / 3D-holder pointers; their validity rests on every deletion path calling ForgetUnit/RemoveContact | any path that deletes a unit, group or 3D object without ForgetUnit/RemoveContact. Paths found that do call th... |
| [MP-19](#mp-19) | Multiplayer (saves) / MessageNet / Sensors | Post() runs a nested Update() when the queue is full, even from inside Update's own walk | only with a full queue (the MP-18 condition). |
| [MP-21](#mp-21) | Multiplayer (saves) / MessageNet / Sensors | At exit, ~CMessenger deletes still-queued messages through code and statics of modules already detached | quitting the game after having played a mission (from the main menu or in game). |
| [MP-101](#mp-101) | Multiplayer (saves) / MessageNet / Sensors | OnReceive_PlayerLeft frees the library client from inside the library's own callback | MP: the session's master player leaves while this client stays connected (the server announces it before the c... |
| [MP-112](#mp-112) | Multiplayer (saves) / MessageNet / Sensors | The download manager is found by id and cast without a type check; its id dangles after delete | MP: the manager is deleted (load aborted, a peer left, DeleteObject) while file messages are still queued or s... |
| [MP-207](#mp-207) | Multiplayer (saves) / MessageNet / Sensors | CGSSocket::Open keeps a closed handle after a bind failure | a bind failure (port in use, without retry) followed by a use of the socket object. Today's callers are gated ... |
| [SIM-13](#sim-13) | SH3Sim / Sim / game | unit_Ship / unit_Submarine copy constructors share the engines' owned arrays | only cloning a unit after its Init ran. Units are cloned from library templates that never ran Init (arrays 0)... |
| [SIM-116](#sim-116) | SH3Sim / Sim / game | Weapons keep a pointer to the fight commander's skill after it is gone | data that puts cmdr_AIShip (or AIAirplane / AIHumanSub, which chain to it) on a unit that is not a unit_Ship (... |
| [SIM-212](#sim-212) | SH3Sim / Sim / game | ~CGameInfo frees new[] arrays with delete and never removes itself as a game event listener | only the CGameSim teardown at exit (~CGameSim deletes m_gameInfo, scene.cpp:322, before its sub-objects that h... |
| [SIM-228](#sim-228) | SH3Sim / Sim / game | The per-frame object loop keeps a raw `next` pointer while objects act | not shown: unit removal is done by the mission/unit logic after this loop (m_units->UpdateLogic, :1428), and A... |
| [GA-09](#ga-09) | sh3.exe pages (gap pass) | Crew order prompt keeps the raw contact pointer while it is open | the "engage?" prompt left open while game time runs (the "ModalMsg" context only restricts commands; no pause ... |
| [GA-10](#ga-10) | sh3.exe pages (gap pass) | Net sync page releases its MessageNet ID on every Refresh without marking it nil | Refresh twice without a ResetAlpha in between (a second close/reset of the chat page). Not confirmed how often... |
| [GA-17](#ga-17) | sh3.exe pages (gap pass) | Interior page keeps its map-view pointer after the page closes; a later ReleaseScreen can call into a deleted view | end a mission in an interior view with a screen (conning tower / navigator / weapons officer), then load a mis... |
| [UI-01](#ui-01) | Menu / camera / commands / movies | CNetChat::Action loops forever (or reads freed memory) once the chat reaches 64 KB | the multiplayer session room chat. CPageNetSession sends with `m_chat->m_input.Send(edit->m_text, 1, 0)` (time... |
| [UI-03](#ui-03) | Menu / camera / commands / movies | CCamUserData::Action links its list node into a local variable; the destructor later writes to that dead stack slot | every CamUserData controller in cameras.dat (stock data) runs Action once. The stray write happens when the ta... |
| [UI-13](#ui-13) | Menu / camera / commands / movies | Deleting a menu item leaves dangling global pointers (modal item, hover item, tooltip owner) | a control deleted at run time while it is focused-with-tooltip, modal (pressed, dragging, editing) or hovered ... |
| [UI-22](#ui-22) | Menu / camera / commands / movies | CMapWaypoint::Load appends to points that ReadUnit already shares with the unit; CopyToUnit then frees waypoints those points still use | the order decides it. CPageGame::ResetAlpha (SH3/Pages/PageGame.cpp:532-558) runs LoadGame and then CreateMapV... |
| [UI-38](#ui-38) | Menu / camera / commands / movies | Event camera listener and detector pointers not cleared on destruction | depends on the teardown order: a hit dispatched after the event camera is gone (the collision manager, a contr... |
| [UI-48](#ui-48) | Menu / camera / commands / movies | CMenuStrings language reload leaves old string pointers dangling outside MenuText items | changing the text language in Options (PageSettings.cpp:111-115 -> SetTextLanguage -> g_MenuStrings.Load) with... |
| [GB-06](#gb-06) | sh3.exe net pages | Classament/results pages sort row pointers into the vector Fill has just cleared and refilled | open results or the classament, sort by another column, leave, and re-open after the list has grown past its c... |
| [GB-16](#gb-16) | sh3.exe net pages | Session room and LAN lobby read player/session records the master has just freed | the selected player leaves, or a LAN session disappears, in the same frame. Multiplayer only, rare. |
| [GB-17](#gb-17) | sh3.exe net pages | UZO page keeps a raw pointer into the selected UZO object's data; g_pSubWeapon used unchecked | the UZO station object destroyed while the UZO view stays open (for example at sinking or mission end without ... |
| [GB-18](#gb-18) | sh3.exe net pages | Help text item keeps a pointer to a section freed by a language reload; NULL sections when the help file is missing | a text-language change in Options (UI-48 path) while the help page's text item still holds a section. The help... |
| [GD-07](#gd-07) | camera behaviours / map / GameService | CFollowPathMonitor keeps a raw IFollowPath pointer; Freeze/GoNow may call a deleted FollowPath | a scripted camera using the monitor's Freeze/GoNow actions after the path that sent the last event was deleted... |
| [GD-09](#gd-09) | camera behaviours / map / GameService | MechShocksPendulum / ShocksCollision keep raw pointers to the boat's mechanics and collision manager; the unregister can be skipped | needs an order in which the player boat (or its mechanics controller) is destroyed while the camera's pendulum... |
| [GD-24](#gd-24) | camera behaviours / map / GameService | RotSpring keeps a raw pointer to its target object across frames | RotSpring is in stock Cameras.dat; the sender is CUnitPicker::Pick (UnitPicker.cpp:345), which sends the picke... |
| [KRN-01](#krn-01) | Kernel / FileManager / Utils / sound / our code | ResetDevice failure leaves PrimVB NULL and the remap draw-list VBs released but not nulled | Reset fails: device lost again between PresentFrame's TestCooperativeLevel and Reset (alt-tab/sleep/UAC/lock s... |
| [KRN-14](#krn-14) | Kernel / FileManager / Utils / sound / our code | cAnswer::Load passes the previous chunk's data to Answer for a 0-size chunk | a scan of all 736 stock chunk files (data\, read-only) finds empty chunks only of types (0,0) begin (667), (0,... |
| [KRN-40](#krn-40) | Kernel / FileManager / Utils / sound / our code | CSSource: a failed CreateSoundBuffer removes the list entry but keeps the pointer; the destructor removes it again | any sound whose DirectSound buffer cannot be created: a stereo (or non-PCM-compatible) file used for a 3D sour... |
| [KRN-44](#krn-44) | Kernel / FileManager / Utils / sound / our code | SdMusic destructor waits at most 3 s for the loader thread, then frees what the thread writes | leaving the 3D scene/quitting while a music track is being read (StartLoad runs at state changes and track end... |
| [A2-CPK-01](#a2-cpk-01) | Kernel / graphics device reset | A second device reset after a failed one releases a render target's depth surface twice | a render target with a depth buffer exists and the device reset fails once (alt-tab twice, lock screen, UAC prompt) |
| [A3-G2-01](#a3-g2-01) | Menu / navigation map tools | Shift+Delete on an unfinished ruler, compass or protractor line leaves freed points in use | Shift+Delete on the navigation map while the second point of a ruler / range / angle still follows the mouse |

<a id="col-03"></a>
### COL-03: An Explossive object deletes itself immediately, inside the scene traversal (possible chain-explosion CTD)

- **Verdict:** confirmed (the mechanism; the frequency is unknown)
- **Cause:** Explossive.cpp:192-197: `obj->parent->RemoveChild(obj, false, true)` unlinks and DeleteMe()s the struck object at once (Kernel/Object.cpp:681-699). The call chain is a projectile controller's Action -> SH3ColManager::Explode -> FindExplosive(hit->m_pHit)->OnHit -> CExplossive::Explode, which runs inside sObject::Action's child loop of the projectile's parent (Object.cpp:629-632: `next = o->sibling; o->Action(dt);`). If the deleted object is that saved `next`, the loop calls Action on freed memory. The recursive mgr->Explode (:179) can reach further explosives in the same traversal. The CExplossive itself (a subObject of obj) is freed during its own Explode, but no member is read after the RemoveChild, so that part is safe.
- **Trigger:** a shell/depth charge/torpedo hitting an explosive scene object (mine, ammo barrel, explosive harbour part) that follows the projectile in the same parent's child list. Stock harbours/minefields contain such objects, so it is reachable in single player, rare (depends on list order and heap reuse).
- **Effect:** use-after-free in sObject::Action (vtable call through a freed object): CTD or silent heap damage, depending on what reused the block.
- **Fix:** use the deferred form `obj->parent->RemoveChild(obj, true, true)` (the object is removed at the end of its own next Action) and keep the immediate `CCellGrid::RemoveObject`; set a "spent" flag (e.g. clear m_pOwner) so the object cannot explode a second time in the frame(s) before the deferred removal.
- **Test:** native unit test of the Kernel loop with a stub controller that deletes its next sibling (shows the UAF) vs. the deferred form; in-game for the chain explosion.
- **Notes:** without the spent flag the deferred form would change gameplay (a second shell in the same frame would re-run mgr->Explode: double damage). With it, the only difference is that the object lives until its next Action. The `obj->parent->world.t` read at :150 has no parent test (falls under COL-19's Fix too). Related: COL-19, COL-22.

<a id="col-07"></a>
### COL-07: DamageEffects can delete itself inside Action(0), and three callers keep using `this`

- **Verdict:** confirmed (rare)
- **Cause:** DamageEffects::Action (DamageEffects.cpp:828-832): with no SH3ZonesCtrl on the object, or `g_pZonesProps == 0`, it does `sAutoList::Remove(); sRefTarget::DeleteMe(); return;`, and DeleteMe frees the controller at refcount 0 (Kernel.h:462). HandleMessage (:694-697) calls `Action(0)` when not started and then reads `m_pZones`, `m_pRemains`, `m_nState` of the freed object; CDamageMessage::OnReceive (:529-533) reads `m_pOwner->m_pZones` afterwards; CSaveDamageMessage::Serialize (DamageMessages.cpp:197-207) reads `de->m_bStarted` and `de->m_pZones` from the freed block.
- **Trigger:** a DamageEffects on an object without zones, or a missing/empty Zones.cfg, that receives a network message or is saved/loaded before its first tick (a save in the frame a unit spawned, loading such an object, MP messages for a freshly created object). Intact stock install: practically never; with a broken Zones.cfg: every damageable object.
- **Effect:** use-after-free reads (usually still the old values, so often silent); a CTD when the block was reused; the 0x52/0x4B branches also write into the freed block.
- **Fix:** factor the start-up test into a `bool CanStart()` (zones present and g_pZonesProps != 0); the three callers test it before calling Action(0) and return false / skip when it fails, leaving the self-delete to the normal tick. Valid data is unchanged.
- **Test:** native unit test (object without zones; HandleMessage with a 0x53 message under a debug heap that poisons freed blocks); emucheck on 0x100066c0 with a stub object.
- **Notes:** related COL-08 (missing Zones.cfg).

<a id="col-12"></a>
### COL-12: ShipDamageState registers as a hit listener and never unregisters

- **Verdict:** milder than the entry (latent: no path found that deletes the controller on its own)
- **Cause:** CShipDamageState::Action (ShipDamageState.cpp:184-188) does `mgr->Register(this)` on the ColisionableObject's CHitListeners (MSG_GET_COLMGR), and the class has no destructor that calls Unregister. Any deletion of the controller while the ColisionableObject lives leaves a dangling IExplosive* in the vector, called by CHitListeners::OnHit at the next hit (ColisionableObject.cpp:1004).
- **Trigger:** the only creator is CInteriorSMProxy::Action (EffectManagers/InteriorSMProxy.cpp:62-66), once per session, into the player unit's `controllers` list; nothing deletes it apart from the unit itself. When the unit is deleted, ~sObject frees the RCL (with the ColisionableObject) before `controllers` (Kernel/Object.cpp:606-607), and no hit is delivered during that. A copy of the unit (Clone) re-registers with the clone's own ColisionableObject, which is fine. So: not reachable with stock code; reachable by a future/mod plugin that removes the controller.
- **Effect:** (if reached) virtual call through a freed object at the next hit: CTD.
- **Fix:** keep the registry pointer (or the ColisionableObject through an sAutoPointer) and Unregister in a new destructor when it is still alive. No change while the controller lives.
- **Test:** native unit test (register, delete the controller, call CHitListeners::OnHit with a debug heap).
- **Notes:** low priority; do it together with COL-16.

<a id="col-16"></a>
### COL-16: CHitListeners::OnHit iterates the live vector

- **Verdict:** confirmed (latent)
- **Cause:** CHitListeners::OnHit (ColisionableObject.cpp:819-823) loops `for (it = m_List.begin(); it != m_List.end(); ++it) (*it)->OnHit(hit);` over the live std::vector, while NotifyImpact (:1216) and SH3ColManager's OnImpact/OnCollision sites copy the vector first. A Register (push_back may reallocate) or Unregister (erase) from inside a listener's OnHit invalidates `it`.
- **Trigger:** no stock listener changes the registry inside OnHit: ShipDamageState registers in Action, ShocksCollision/CMechShocksPendulum register/unregister in Message 0xCE48E005/4 and destructors (camera/CameraBehavior/ShocksCollision.cpp:53-60, 120-131, 286-293). A listener whose OnHit destroys an object owning another listener (destructor unregistering) would trigger it. Latent.
- **Effect:** (if reached) skipped listener, double call, or iteration past end(): calls through garbage pointers, CTD.
- **Fix:** iterate a copy (`std::vector<IExplosive *> list(m_List);`) exactly as NotifyImpact does. Same call order, same listeners.
- **Test:** native unit test with a listener that unregisters itself in OnHit.
- **Notes:** the copy alone still calls a listener that was unregistered and deleted earlier in the same loop; acceptable (matches the other two sites).

<a id="col-22"></a>
### COL-22: Sphere queries can return a stale m_pHit (dangling object)

- **Verdict:** confirmed, with a real caller (Torpedo), but low likelihood of a dangling value
- **Cause:** SH3ColManager::RayCollide (SH3ColManager.cpp:872-1049), sphere form (from == 0): `s_RayHit.m_pHit` is written only for a ship within `radius + geometry->radius`. If no ship is near and TerrainCollide hits, the returned static record keeps m_pHit from the previous query (the terrain branch and the tail clear m_pZone/m_pObject/m_pBody/m_pColObj, not m_pHit).
- **Trigger:** amun_Torpedo's near-bottom test (SH3Sim/Torpedo.cpp:599 `mgr->Trace(0, pos, 0.2f, this)`) detonates with that record (`Detonate(hit)` -> SH3ColManager::Explode(at, 1.5f, this, hit)), whose tail runs `FindExplosive(hit->m_pHit, 0x1C)` and its OnHit. The stale value is normally 0 or a live object, because the ray queries of shells/torpedoes in the same frame reset it per ship; it dangles only if the object of the last successful query was deleted in between (e.g. an explosive part deleted by COL-03 in the same frame). Rare.
- **Effect:** FindExplosive/OnHit on a freed object (CTD), or a chain explosion of an unrelated live explosive object.
- **Fix:** set `s_RayHit.m_pHit = 0` at the start of RayCollide's sphere path (or in the terrain branch). A terrain hit then never names an object, which is what the record means.
- **Test:** native unit test: one query that hits an object, then a sphere query near terrain only; check m_pHit == 0.
- **Notes:** the "unrelated live explosive" case is in principle a visible change (a spurious chain explosion disappears); it is a defect, not a design, so it stays A.

<a id="col-76"></a>
### COL-76: FadeObject deletes a parentless object from inside that object's render-controller loop

- **Verdict:** confirmed (mods only: no stock object uses FadeObject)
- **Cause:** FadeObject::Action (SH3Controllers/FadeObject.cpp:41-48), a render controller run from obj's own RCL loop in sObject::Action (Kernel/Object.cpp:621-640): with a parent it uses the deferred `obj->parent->RemoveChild(obj, true, true)`, without one it calls `obj->DeleteMe()` directly. If that frees obj (refcount <= 0), sObject::Action continues with `n` (the next RCL controller, freed with obj), `UpdateMatrix`, the child loop and the `_unk_0xae` tests on freed memory.
- **Trigger:** a FadeObject with DeleteMe set on a parentless object that is still run (a separate root such as a camera or interior root object). Stock: FadeObject is not used anywhere in the data or code (see GAMEPLAY_FIXES COL-90).
- **Effect:** use-after-free in sObject::Action: CTD when the fade ends. If the root is held by another reference (refcount > 1), DeleteMe only decrements it and the holder later double-frees.
- **Fix:** for the parentless case set the deferred delete flags (`obj->_unk_0xae |= 0x18`), which sObject::Action applies after its loops; it already handles a parentless object (it skips RemoveChild and calls DeleteMe). Parented objects are unchanged.
- **Test:** native unit test of sObject::Action with a stub RCL controller doing the parentless delete (debug heap).
- **Notes:** related COL-90.

<a id="col-94"></a>
### COL-94: BezierWP ClearLink / SetLink keep the old resolved next waypoint

- **Verdict:** confirmed (not player-visible: SetLink/ClearLink have no run-time caller; see GAMEPLAY_FIXES)
- **Cause:** UpdateBezier (BezierWaypoint/BezierWaypoint.cpp:98-108) resolves m_pNext only `if (!m_pNext && !IsNilID(m_Link))`, and neither SetLink (:145-163) nor ClearLink (:167-178) resets m_pNext, so the curve and GetNext keep the old waypoint. m_pNext is a raw pointer kept for the controller's life, so a deleted next waypoint would be used again.
- **Trigger:** only editor/interface code calls SetLink/ClearLink (declarations in BezierWaypoint.h and camera/CameraBehavior/FollowPath.h); event camera paths are not re-linked or deleted while in use in the game.
- **Effect:** none in the game; in editor-like use, the old route and a possible use-after-free.
- **Fix:** clear m_pNext (and m_bComputed) in SetLink and ClearLink; optionally hold the next waypoint's object through an sAutoPointer.
- **Test:** native unit test: SetLink to B, UpdateBezier, SetLink to C, UpdateBezier: the end point must be C.
- **Notes:** reclassified from B.

<a id="mis-43"></a>
### MIS-43: Console "reload": the detached class's freed name is used as a map key

- **Verdict:** confirmed
- **Cause:** CReloadCmd::Execute (StateMachineWrapper.cpp:369-375) takes `name = found->m_pClass->GetName()` (the class's heap name, CGraphElem::m_pName), then `found->Remove(); delete found;` (the instance's destructor DeleteMe()s the class, which frees m_pName), and then builds std::string keys from `name` in `handles.find(name)` / `handles.insert(...(name, handle))`.
- **Trigger:** the developer console command `reload <file> <graph>...`, only if the game console is reachable in the retail build (not settled). Never in normal play.
- **Effect:** usually a garbled map key (harmless, re-attachment compares the handle's own name copy); a CTD if the freed block was decommitted.
- **Fix:** copy the name into a std::string before `delete found` (or use `((CGraphElem*)handle)->GetName()`).
- **Test:** native unit test with a fake class whose name buffer is freed and poisoned.
- **Notes:** handles whose graph is not reloaded are never re-attached or freed (those characters keep a stale state; the audit's note stands).

<a id="mis-45"></a>
### MIS-45: FakeActionCtl: a refused registration leaves a deleted action in the local map, and the next entry of the same name writes into it

- **Verdict:** confirmed
- **Cause:** FakeActionCtl::Action (FakeActionCtl.cpp:160-179) does `action = new CFakeAction; actions[name] = action; ok = RegisterAction(name, action, 0);`. When the name is already registered, CAction::RegisterAction (StateMachine.cpp:278-281) calls `action->DeleteMe()` and returns false, but the local map keeps the pointer. A later Inputs entry with the same InputName finds it, leaves `ok = true`, and runs `new CFakeCond(..., &action->m_pConds)`, whose sAutoList::Link writes into the freed CFakeAction.
- **Trigger:** a FakeActionCtl whose Inputs list has two entries with one InputName that is already registered (a second object with the same FakeActionCtl, or a name like "true"/"random"). Stock data: no FakeActionCtl anywhere in data\. Mods only.
- **Effect:** write to freed heap memory = heap corruption, random later CTDs.
- **Fix:** `if (!ok) actions[name] = NULL;` and skip entries whose action is NULL.
- **Test:** native unit test with a stub registry that refuses the name.
- **Notes:** none.

<a id="mis-46"></a>
### MIS-46: A condition can insert a transition into the state vector that Process is iterating

- **Verdict:** confirmed
- **Cause:** CStateMachineClass::Process (StateMachine.cpp:858-878) iterates `for (it = state->m_transitions.begin(); ...)`, sets `sm->m_pNext = (*it)->m_pTarget` and calls the condition. The "WaitForAnim" condition (SMActionInst.cpp:111-120) calls PlayAnim when nothing plays and the queue is not empty, and returns true; PlayAnim (:147-151) does `cls->AddTransition(state, state, "WaitForAnim", 0, 1, 10)` on the state `m_pNext` if its state data is still 0. When the transition being tried is a scripted WaitForAnim self-loop, m_pNext is the current state, so the std::vector insert reallocates or shifts the vector under `it`, and `(*it)->m_actions` is then read through the stale iterator.
- **Trigger:** a graph state with its own scripted `WaitForAnim` self-loop, entered with queued animations before any PlayAnim ran in it (state data 0). Stock: no scripted WaitForAnim transition in any stock graph (the WaitForAnim transitions are only the ones PlayAnim adds itself, which set the state data). Mods only.
- **Effect:** reallocation = read of freed memory (CTD); shift = the actions of another transition run (wrong crew behaviour).
- **Fix:** in Process, copy `CTransition* tr = *it;` before calling the condition and use `tr->m_actions` afterwards, and `break` (already done) so the stale iterator is never advanced. Behaviour without insertion is identical.
- **Test:** native unit test with a condition stub that inserts a transition into the current state.
- **Notes:** none.

<a id="mis-47"></a>
### MIS-47: Instances keep a pointer to the class's handle cell, and ~CStateMachineClass frees it

- **Verdict:** unsettled
- **Cause:** CStateMachineClass's ctor allocates `m_ppHandle = new CStateMachineClass*` and every instance keeps it as m_ppClass; the destructor (StateMachine.cpp:820-826) does `delete m_ppHandle` without clearing the cell or detaching the instances, so a surviving instance's CStateMachine::Update/Reset/GetClass (:462-496) read `*m_ppClass` from freed memory and may call Process on a freed class.
- **Trigger:** a "StateMachineClass" global-list instance deleted while a character's StateMachineWrapper / SMActionInst still runs (graph unloaded at a scene change before the characters). Depends on the engine's teardown order, which was not settled; the console reload (MIS-43) detaches first and is safe.
- **Effect:** if reached, a call into freed memory = CTD at scene change or exit.
- **Fix:** in the destructor set `*m_ppHandle = NULL` and leave the cell to the instances (reference-count it, or keep it allocated); the instances already test `*m_ppClass` and stop updating.
- **Test:** native unit test: create class + instance, delete the class, call Update.
- **Notes:** none.

<a id="mis-56"></a>
### MIS-56: At DLL unload, CActionsCleanup calls DeleteMe on actions whose code may already be unloaded

- **Verdict:** milder than the entry
- **Cause:** CActionsCleanup::~CActionsCleanup (StateMachine.cpp:617-626) DeleteMe()s every still-registered action through its vtable at StateMachine.dll's process detach. Actions registered with RegisterManual (FakeActionCtl's CFakeAction, CameraBehavior's CFollowPathMonitor) belong to plugins that are detached earlier if their owners were not destroyed.
- **Trigger:** process exit with such a controller never destroyed. The plugins are never FreeLibrary'd (see MIS-55), so at ExitProcess their images stay mapped while the detach notifications run: the vtable call still lands in mapped code. Only actions whose DeleteMe touches the plugin's already-destroyed statics could fault. FakeActionCtl is unused in stock data.
- **Effect:** at worst a crash during game exit (no data loss); not observed.
- **Fix:** skip the cleanup when DllMain gets DLL_PROCESS_DETACH with lpReserved != NULL (process exit), or have the owners unregister reliably.
- **Test:** in game only (exit with a camera behaviour active), low priority.
- **Notes:** the "code already unloaded" premise does not hold for ExitProcess.

<a id="mis-58"></a>
### MIS-58: g_pHighlighted is never cleared when its contact is deleted (dangling contact into the selection slots)

- **Verdict:** confirmed
- **Cause:** g_pHighlighted is a raw sUnitContact* set by FindContactInView (MisTargeting.cpp:543/577, reset to 0 at each call, i.e. only while the periscope/UZO/binocular view is drawn) and by PickContact (:800). CContactsManager::Action (MisContacts.cpp:515-539) deletes expired contacts after calling Selection_OnContactRemoved (MisSelection.cpp:53-66), which clears g_pSourceContact, g_pAimedContact, the deck and AA targets but not g_pHighlighted; ForgetUnit/RemoveContact do not clear it either. LockTargetInView (MisTargeting.cpp:807-816) then does `if (!g_pHighlighted && g_pSubWeapon) PickContact(...); Selection_Set(g_pHighlighted, 2, 0);` with the stale pointer.
- **Trigger:** highlight a ship in the binoculars/UZO/periscope, leave the view, wait past the contact's lifetime (60 s for a precise contact with stock Contacts.cfg) without the view being drawn again, then press the lock-target key outside that view (or SubCmd::ReportTargetRange reads `g_pHighlighted` when nothing is locked). Reachable with stock data; uncommon key sequence.
- **Effect:** g_pAimedContact becomes a freed block; CSubTargeting::Update reads `aimed->m_flags` / `m_samples` from it every frame (usually garbage, so the next test clears it, or a reused block = silently wrong target into the TDC); a CTD if the block was decommitted.
- **Fix:** add `if (g_pHighlighted == c) g_pHighlighted = 0;` to Selection_OnContactRemoved (called by Action, ForgetUnit and RemoveContact before every contact deletion or unlink).
- **Test:** native unit test of Selection_OnContactRemoved; in game: the key sequence above.
- **Notes:** the audit's second fix (clear it when the binocular page closes) is not needed for safety and would change the lock key's behaviour after leaving the view (B).

<a id="mis-59"></a>
### MIS-59: m_pClosest[] keeps deleted contacts; MisCmd posts the pointer to the UI

- **Verdict:** confirmed
- **Cause:** UpdateClosest (MisContacts.cpp:738-771) stores raw contact pointers in `m_pClosest[cls]`; only ClearClosest (:607-611), called by MisCmd::CheckClosestContacts (sh3commands/InOutCmd/MisCmd.cpp:99-111) after a delivered `SendGameMessage(..., 0xaaaa1003, 0x200, (unsigned)c, &sent)`, clears an entry. Action deletes expired contacts without clearing a matching m_pClosest entry.
- **Trigger:** the message is not delivered (sent == 0: no receiver in the current view/state) until the contact expires. In normal play delivery evidently succeeds (otherwise time compression would be dropped every frame, which players would notice), so this needs a state without a receiver lasting longer than the contact lifetime. Low likelihood.
- **Effect:** CheckClosestContacts keeps posting a freed pointer and the receiver formats a "new contact" report from freed memory: a bogus report or a CTD.
- **Fix:** in Action, before `delete expired`, `for (k = 0; k < 5; k++) if (m_pClosest[k] == expired) m_pClosest[k] = 0;`.
- **Test:** native unit test of Action with a closest entry pointing at an expiring contact.
- **Notes:** none.

<a id="mis-60"></a>
### MIS-60: The sonar-tracking target (CGunTargeting::m_n1c) is a raw contact pointer that deletion does not clear

- **Verdict:** confirmed
- **Cause:** CSpeedTask::Execute (CrewAI.cpp:2292-2343) stores the nearest contact in `g_pSubWeapon->m_pCtl->m_pTarget` and on every later frame does `FindContact(t->m_pUnit)` through it; the "older than 30 s -> lost" check runs only when m_n0c wraps (every 9.98 s). Neither Action's delete nor Selection_OnContactRemoved clears the slot.
- **Trigger:** a contact lifetime shorter than about 40 s: the tracking candidates carry sensor flag 8, whose lifetime is the imprecise-sensor decay (600 s stock) or the precise one (60 s stock) when flag 1/2 is also set, so stock Contacts.cfg values are safe. A mod Contacts.cfg with "Decay Time For Precise/Imprecise Sensor Contacts" below ~40 s makes it reachable.
- **Effect:** `t->m_pUnit` read from freed memory every frame; PlayCrewSound(7/8) -> FormatContactReport then formats from freed memory: wrong report or CTD.
- **Fix:** in Selection_OnContactRemoved (or in Action before the delete) clear the slot when it equals the contact: `if (g_pSubWeapon && g_pSubWeapon->m_pCtl && g_pSubWeapon->m_pCtl->m_pTarget == c) ...m_pTarget = 0;`. With stock decays the slot is always dropped first, so nothing changes.
- **Test:** native unit test with a deleted tracked contact; in game with a 20 s decay in Contacts.cfg.
- **Notes:** if ForgetUnit zeroes the contact's m_pUnit, FindContact(0) may match another unit-less contact; minor, not a fault.

<a id="mis-68"></a>
### MIS-68: Contacts hold raw unit / 3D-holder pointers; their validity rests on every deletion path calling ForgetUnit/RemoveContact

- **Verdict:** unsettled
- **Cause:** sUnitContact::m_pUnit (a CUnit, CUnitGroup or CRandomUnitGroupInst) and m_pSubObj (a controller inside the unit's 3D tree) (MisContacts.h:108-109) are not reference-counted; only ForgetUnit / RemoveContact zero them. Users dereference them: Serialize write `m_pUnit->GetClassID()` (MisContacts.cpp:912), FindContactInView `c->m_pSubObj->m_pTarget`, `c->m_pUnit->m_pNode` (MisTargeting.cpp:561-573), CrewAI TrackTargets.
- **Trigger:** any path that deletes a unit, group or 3D object without ForgetUnit/RemoveContact. Paths found that do call them: OnUnitRemoved, RemoveGroup, RemoveUnitFromGroup, RegisterKill, ReleaseUnit (clears m_pSubObj), MisNet case 0x71, DoUnitEntryEvent. The mission engine's own deletions (EvolveUnit exit/last waypoint -> m_pfnUnitRemoved = OnEngineUnitRemoved) also go through the callback. No unhooked path was identified in this review; the 3D-object rebuild without ReleaseUnit was not traced.
- **Effect:** if a path is missed, a virtual call through freed memory on the next save (InstantSave posts every contact) or in the periscope view = CTD.
- **Fix:** a central "unit deleted" hook (SimData delete callback into CContactsManager::ForgetUnit) so no deletion path can miss it; ForgetUnit is idempotent, so calling it twice is harmless.
- **Test:** in game only (save after units despawn through every path); or an audit of all DeleteUnit/DeleteGroup call sites.
- **Notes:** kept as a robustness item; no concrete trigger found.

<a id="mp-19"></a>
### MP-19: Post() runs a nested Update() when the queue is full, even from inside Update's own walk

- **Verdict:** confirmed (rare)
- **Cause:** Message.cpp:833 `if (m_queue.size() >= m_maxQueue && (unsigned)Update() >= m_maxQueue) return false;`. Update has no re-entry guard. If a handler run from Deliver inside Update (phase 1 :757, phase 2 :802) posts while the queue is full, it starts a nested Update, which: (a) calls Receive again; with the replay reader as transport, GetChunk deletes the previous chunk buffer (Replay.cpp:520-523), which is the `buf` the outer loop is still parsing; (b) resets every write stream in BeginBuffers, losing the outer pass's unflushed data; (c) dispatches and erases due queue entries, including the due one the outer `it` points to. The outer loop then carries on with a freed buffer, or calls Dequeue(it) on an erased list node.
- **Trigger:** only with a full queue (the MP-18 condition).
- **Effect:** use-after-free in std::list or the packet buffer (CTD or heap corruption); lost outgoing messages, i.e. lost save-log chunks.
- **Fix:** add a member flag `m_inUpdate`. While it is set, Update returns m_queue.size() without doing anything, and Post fails as it does today when Update cannot drain the queue.
- **Test:** native unit test: a queue at m_maxQueue and a message whose HandleMessage posts.
- **Notes:** the audit did not have part (a).

<a id="mp-21"></a>
### MP-21: At exit, ~CMessenger deletes still-queued messages through code and statics of modules already detached

- **Verdict:** unsettled (the mechanism is confirmed, occurrence is not proven)
- **Cause:** MessageNet/MessageNetImpl.h:30-34 `~CDefaultMessenger() { delete m_p; }` runs at MessageNet.dll's DLL_PROCESS_DETACH. ~CMessenger (Message.cpp:902-904) sets m_idManager = 0, and Reset() calls `msg->ResetFlags(); msg->DeleteMe();` (virtual) on every queued message. Only Reset clears the queue (at mission start, from PageModes), so the last mission's messages (sh3.exe, SimData and .act plugin classes) are still queued at exit. MessageNet is statically imported, so it detaches after sh3.exe's atexit destructors and after the dynamically loaded .act plugins. Their DeleteMe/destructors (EngFree into Kernel, ReleaseID, plugin globals) then run on destroyed statics, possibly also on Kernel's allocator after Kernel's own detach.
- **Trigger:** quitting the game after having played a mission (from the main menu or in game).
- **Effect:** CTD on exit (sometimes, depending on what the destructors touch). No data loss: the saves are already closed.
- **Fix:** in WinMain's shutdown, before returning, call the default messenger's Reset() (vf06) while all modules are still alive; or make ~CDefaultMessenger leak the messenger at exit. No gameplay effect.
- **Test:** in-game only (quit after a mission with a debugger attached), or a native harness that unloads a plugin DLL before MessageNet.
- **Notes:** our sources do not show whether the .act plugins are ever FreeLibrary'd before exit (no FreeLibrary in Kernel). If they are not, plugin code stays mapped and only their statics are gone.

<a id="mp-101"></a>
### MP-101: OnReceive_PlayerLeft frees the library client from inside the library's own callback

- **Verdict:** confirmed
- **Cause:** Client.cpp:759-760 `if (m_Players[i].m_bMaster) Disconnect();` reaches Disconnect (:1045-1052) `m_pClient->Close(); ...; ReleaseGameClient(m_pClient)`, which is `operator delete(client)` (GameClient.cpp:554-561). The call chain is CGameClient::Process -> Poll_ReadTCPMessages -> CGameClient::OnPlayerLeft (GameClient.cpp:398-406) -> the callback. After the callback returns, OnPlayerLeft runs `m_Players.RemoveById(id)` on the freed object, and Process continues its message loop through the freed `this`.
- **Trigger:** MP: the session's master player leaves while this client stays connected (the server announces it before the connection drops). It hits every remaining client.
- **Effect:** use-after-free in the library object: CTD or heap corruption.
- **Fix:** in the callback only mark the state (set m_bConnected = false and the reason). CClient::Action already calls Disconnect after Process returns when !m_bConnected (:1325-1329).
- **Test:** native unit test with a fake IGSClient whose Process calls back OnReceive_PlayerLeft(master) and then touches itself (ASan/page heap).
- **Notes:** Disconnect also clears the barriers, so the PageGame barrier wait ends (relevant to MP-106).

<a id="mp-112"></a>
### MP-112: The download manager is found by id and cast without a type check; its id dangles after delete

- **Verdict:** confirmed (the open origin question is settled: original)
- **Cause:**  - FileTransfer.cpp:458-460 and :474-476 do `static_cast<CGSDownload *>(FindObject(m_Owner))`, with m_Owner from the network (Serialize case 1) and no GetObjectType() == 0x1F6 test. - SendFile (:549-551) `msg->m_ID = RegisterObject(this)` registers the manager (this) again for every file. The original does the same: the disassembly at 0x10004c41 (`add edi, 4` = the manager's IBaseObject, pushed for RegisterObject) shows it, so it is not ours. - ~CGSDownload (:630-640) releases neither those ids nor the queued repeating file messages, so their m_Owner and the table entries keep pointing to the freed manager.
- **Trigger:** MP: the manager is deleted (load aborted, a peer left, DeleteObject) while file messages are still queued or still arriving; or a peer sends the owner id of another object.
- **Effect:** method calls on a freed or wrong-type object: CTD or heap corruption.
- **Fix:** check `o->GetObjectType() == 0x1F6` before the cast. In ~CGSDownload, ReleaseID the ids it registered and cancel its pending messages (CancelMessage).
- **Test:** native unit test: delete the manager, then deliver a queued file message.
- **Notes:** the extra RegisterObject per file also uses up ids on every transfer (a small leak).

<a id="mp-207"></a>
### MP-207: CGSSocket::Open keeps a closed handle after a bind failure

- **Verdict:** confirmed (latent)
- **Cause:** GSSocket.cpp:241-245 does `closesocket(s); return false;` after `m_hSocket = s` (:203). The member keeps the closed handle value, and Send/Close only test `m_hSocket != INVALID_SOCKET`.
- **Trigger:** a bind failure (port in use, without retry) followed by a use of the socket object. Today's callers are gated on the result of Open.
- **Effect:** a later close or send on a handle value that another socket may have reused.
- **Fix:** `m_hSocket = INVALID_SOCKET;` after the closesocket.
- **Test:** native unit test.
- **Notes:** none.

<a id="sim-13"></a>
### SIM-13: unit_Ship / unit_Submarine copy constructors share the engines' owned arrays

- **Verdict:** confirmed (latent; no stock path found)
- **Cause:** `m_300(other.m_300)` (Ship.cpp:112) and `m_370 = other.m_370` (Submarine.cpp:187) copy SShip300 by value, including m_p8 / m_pC, which SShip300::Init EngAllocs and ~SShip300 (Sim/Hydro.h:109-115) / ~unit_Submarine (Submarine.cpp:212-215) EngFree. Two objects then own the same blocks.
- **Trigger:** only cloning a unit after its Init ran. Units are cloned from library templates that never ran Init (arrays 0), so no stock path was found.
- **Effect:** double EngFree when both are destroyed (heap corruption at mission end); a clone also floods by the source's tank pointers (m_p298 entries).
- **Fix:** in the copy constructors set `m_300.m_p8 = m_300.m_pC = 0` (and the same for m_370); SShip300::Init reallocates them. Template clones (arrays already 0) are unchanged.
- **Test:** native unit test: copy a started SShip300 and destroy both (one free each); or emucheck of the copy ctor 0x10006d00 checking the copy's +0x308/+0x30C.
- **Notes:** the m_p298 pointer rebuild is a separate change, only needed if live clones are ever made; low priority.

<a id="sim-116"></a>
### SIM-116: Weapons keep a pointer to the fight commander's skill after it is gone

- **Verdict:** confirmed (narrower trigger than the entry)
- **Cause:** cmdr_AIFight::Init redirects every weapon's crew factor to the commander, `((CSimAttached *)w->m_nC)->m_pA8 = &m_fSkill` (AIFight.cpp:276-277); neither ReleaseUnits (AIFight.cpp:642-660) nor ~cmdr_AIFight (:156) restores &g_fSim108. A concrete path: cmdr_AIShip::Init (AIShip.cpp:410-416) calls cmdr_AIFight::Init successfully (pointers redirected) and then returns 1 when the unit is not a unit_Ship (`!m_Link.m_pTarget->IsKindOf(0x2DD99997)`); CSimController::Action deletes the commander (Sim.cpp:207-210) while the unit and its weapons live on. The weapons then read freed memory every frame (Cannon.cpp:420/757, KGun.cpp:233, Hedgehog.cpp:275).
- **Trigger:** data that puts cmdr_AIShip (or AIAirplane / AIHumanSub, which chain to it) on a unit that is not a unit_Ship (mods, or a land/coastal object given the wrong commander). Death of a unit removes weapons and commander together, so normal stock play does not reach it.
- **Effect:** reload rate / "no crew" test from freed heap memory (random gun behaviour), a read fault only if the page is released.
- **Fix:** before each `return 1` after a successful cmdr_AIFight::Init, and in ~cmdr_AIFight while m_pD8 is valid, reset `m_pA8 = &g_fSim108` for the weapons whose m_pA8 is `&m_fSkill`. Running commanders are unaffected.
- **Test:** emucheck/native: run cmdr_AIShip::Init on a fake non-ship unit with one weapon; after the commander is deleted the weapon's m_pA8 must be &g_fSim108.
- **Notes:** in the destructor path from a unit's death m_pD8 may already be gone; do the reset only in the Init-failure path and in Leave/ReleaseUnits, not blindly in the destructor.

<a id="sim-212"></a>
### SIM-212: ~CGameInfo frees new[] arrays with delete and never removes itself as a game event listener

- **Verdict:** milder than the entry
- **Cause:** `delete m_patrols[i]` / `delete m_careers[i]` (gameinfo.cpp:2130-2133) free `new(__FILE__, line) SPatrol[n]` blocks; the types are POD (no destructors, no array cookie) and both forms reach the same engine free, so this is formally UB but benign. The constructor's `src->AddListener(this)` (gameinfo.cpp:479-484) has no RemoveListener (the interface has one, EnvSim/GameEvents.h:20).
- **Trigger:** only the CGameSim teardown at exit (~CGameSim deletes m_gameInfo, scene.cpp:322, before its sub-objects that hold the source). No event is known to be sent during that window.
- **Effect:** none observed; a CTD on exit if the source ever notifies after the delete.
- **Fix:** use delete[] (no code change in effect), and call RemoveListener in ~CGameInfo after finding the source again (m_sim->m_20 is still alive at that point). No gameplay effect.
- **Test:** native test only (teardown order); in-game: quit to desktop under a debugger.
- **Notes:** low priority.

<a id="sim-228"></a>
### SIM-228: The per-frame object loop keeps a raw `next` pointer while objects act

- **Verdict:** unsettled
- **Cause:** CGameSim::Action (game/scene.cpp:1420-1425) iterates `for (o = m_814->sibling; o; o = next) { next = o->sibling; o->Action(step); }`; if an object's Action deletes or unlinks its next sibling, `next` dangles. m_814 is 0 between Answer type 0 (scene.cpp:1618) and LoadScene's `new CSiblingSwitch` (:735-736, :869).
- **Trigger:** not shown: unit removal is done by the mission/unit logic after this loop (m_units->UpdateLogic, :1428), and Action is not known to run during a load.
- **Effect:** if reached, a use-after-free on the next iteration (CTD).
- **Fix:** a guard that tolerates deletion (re-read the sibling from a kept reference, or deferred deletion), and `if (!m_814) return;`. No behaviour change.
- **Test:** in-game only (needs a self-removing top-level object).
- **Notes:** keep as robustness work; low priority.

<a id="ga-09"></a>
### GA-09: Crew order prompt keeps the raw contact pointer while it is open

- **Verdict:** confirmed
- **Cause:** OpenCrewMenu stores `m_5c8 = (int)unit` (SH3/Pages/PageLayout.cpp:1198), an sUnitContact* from the contact manager; nothing clears it when the contact is deleted. CloseCrewMenu (:899-913) reads `*(int *)(m_5c8 + 0xfc)` and OnCrewEvent(2) posts `SendCommand(0x20111, m_5c8)` (:284), which makes it the deck/flak gun target.
- **Trigger:** the "engage?" prompt left open while game time runs (the "ModalMsg" context only restricts commands; no pause found) until the contact expires, then answered. Stock-reachable but needs the player to ignore the prompt for the contact's lifetime.
- **Effect:** a freed contact as gun target: wild aiming or a CTD in the gun crew code.
- **Fix:** keep the contact's id/handle (or re-validate the pointer against the contact manager's list) at close; or close the prompt from the contact-removal hook. With a live contact the result is the same.
- **Test:** in-game only (open the prompt, accelerate time until the contact is dropped, answer "engage").
- **Notes:** none.

<a id="ga-10"></a>
### GA-10: Net sync page releases its MessageNet ID on every Refresh without marking it nil

- **Verdict:** confirmed
- **Cause:** CPageNetSync::Refresh (SH3/Pages/PageNetSync.cpp:29-46) calls `mgr->ReleaseID(m_id)` under `if (!m_id.IsNil())` but never sets m_id nil; ResetAlpha registers a new ID each opening (:138-152). CIDManager::ReleaseID (MessageNet/IDManager.cpp:183-198) appends the slot to the free-list tail and decrements the count without testing whether it is already free.
- **Trigger:** Refresh twice without a ResetAlpha in between (a second close/reset of the chat page). Not confirmed how often the menu code does this.
- **Effect:** second release: count off by one; if other IDs were released in between, `tail.next = id; id.next = 0xFFFF` cuts the free list (IDs leak); if the ID was handed to another object in between, that object's table entry is cleared (`obj = 0`) and the ID can be given out twice: messages go to the wrong object or are lost.
- **Fix:** `m_id.SetNil();` after ReleaseID (as CTorpedoNet::Unregister does). No effect on the normal single close.
- **Test:** native test of the ID manager: register, release twice, register two objects; they must get different IDs.
- **Notes:** none.

<a id="ga-17"></a>
### GA-17: Interior page keeps its map-view pointer after the page closes; a later ReleaseScreen can call into a deleted view

- **Verdict:** confirmed (mod/broken data only)
- **Cause:** Message 0xaaaa1005 (SH3/Pages/PageInterior.cpp:167-180) sets m_screen to a CMapView via SetupScreen; Refresh/OnClose (:94-98, :319-327) keep it, and DestroyMapViews (Menu/NavMap.cpp:2316-2324) deletes the views at mission end. In the next mission ResetAlpha's loop (:303-310) calls SetupScreen for every view: a call with a NULL view/library runs ReleaseScreen (`m_screen->Release()`, :103) on the stale pointer, and if no view finds its screen object (SetupScreen returns before replacing m_screen, :119-120) the final ReleaseScreen() after the loop does the same.
- **Trigger:** end a mission in an interior view with a screen (conning tower / navigator / weapons officer), then load a mission where an interior library (sim m_7fc / +0x804) is missing or none of the views' screen objects is found. With stock data some view always matches first, so not stock-reachable as far as seen.
- **Effect:** virtual call (slot 6) on a deleted view: CTD on the first interior opening.
- **Fix:** zero m_screen / m_screenTex / m_screenObj without calling Release in OnClose (or in a hook of DestroyMapViews). No visible change.
- **Test:** in-game with a test data folder lacking one interior library; native test of the page with a deleted view stub.
- **Notes:** none.

<a id="ui-01"></a>
### UI-01: CNetChat::Action loops forever (or reads freed memory) once the chat reaches 64 KB

- **Verdict:** confirmed
- **Cause:** In CNetChat::Action (Menu/ListModelCtl.cpp:96-117) the loop walks from m_tail to older lines. In the arm `if (total >= 0x10000) RemoveLine(n->m_id);` there is no `n = prev;`. RemoveLine frees the node and its text (`delete[] n->m_text; delete n;`), so the next pass reads `n->m_prev`, `n->m_text` and `n->m_id` from freed blocks. If the freed bytes are unchanged, `total` is again >= 64 KB, RemoveLine finds no node with that id and returns false, and `n` never changes.
- **Trigger:** the multiplayer session room chat. CPageNetSession sends with `m_chat->m_input.Send(edit->m_text, 1, 0)` (time 0 = kept until removed), and each line is at most about 255 + "(name): " characters. About 250 or more untimed lines add up to 64 KB. Needs a long session-room chat, so rare but reachable with stock data.
- **Effect:** the game hangs (an endless loop in the menu thread). If the heap block was reused, strlen of a wild pointer gives a CTD, or the loop removes or relinks an unrelated node.
- **Fix:** add `n = prev;` after `RemoveLine(n->m_id)` in the too-long arm. Lines that still fit (and `len`) are handled exactly as before.
- **Test:** a native unit test or an emucheck harness on 0x004af420: build a CNetChat with 300 untimed 250-character lines and call Action(dt) once. The original never returns; the fixed version returns with the total under 64 KB.
- **Notes:** none. The source comment documents that the missing `n = prev` is in sh3.exe.

<a id="ui-03"></a>
### UI-03: CCamUserData::Action links its list node into a local variable; the destructor later writes to that dead stack slot

- **Verdict:** confirmed
- **Cause:** CCamUserData::Action (camera/GameCameras.cpp:37-45) does `sPtrList *p = CCameraManager::g_pDummiesList; ... m_Dummy.Link((sAutoList **)&p);`. sAutoList::Link (Kernel/Runtime.cpp:32-44) stores `pprev = list` (the address of the local `p`) and writes `*list = this` into the local, so the global stays NULL. The list is never built, and nothing else reads g_pDummiesList. `~sAutoList()` calls Remove(), which does `*pprev = next`: it writes 0 (next is always 0, because p is always NULL) to the old stack address of `p` in the Action frame.
- **Trigger:** every CamUserData controller in cameras.dat (stock data) runs Action once. The stray write happens when the tag object is destroyed (cameras.dat unload at mission end or exit). Whether it hits a live frame depends on the stack depth at destruction. It is harmless if the destructor runs higher on the stack than the old Action frame. Every session reaches it; actual corruption is unlikely.
- **Effect:** one aligned dword of the stack is set to 0. If that address is inside a live frame at teardown, a local or saved register is corrupted, which can give a random CTD on exit or unload. Usually there is no visible effect.
- **Fix:** drop the link: keep `m_Dummy.m_pData = this;` and remove `m_Dummy.Link(...)` (or call `Link(NULL)`, which sets pprev = 0). The list was always empty, so behaviour is unchanged. Do not link into the real global: that would start a list the code never had.
- **Test:** an emucheck harness on CAMERAMANAGER 0x10001fc0 followed by the m_Dummy destructor, with a write watch on the old stack slot. The original writes there; the fixed version does not.
- **Notes:** the entry's first two fix ideas (linking into the global) would change state that nothing reads today, but they are not needed. Use the "drop the link" option.

<a id="ui-13"></a>
### UI-13: Deleting a menu item leaves dangling global pointers (modal item, hover item, tooltip owner)

- **Verdict:** milder than the entry (latent: no stock path found that deletes a live control while the menus keep running)
- **Cause:** MenuItem::~MenuItem (menubase/menubase.cpp:796-803) clears only `g_MenuFocus_p3`. `g_MenuInput.m_modal`/`m_prevModal` (SetModal, menumanagers.cpp:358-359), `g_MenuHover_m5` (menucontrols.cpp:661; cleared by Game.cpp:1410-1411 only when no mouse button is down) and `g_MenuTipControl_z5` (UpdateMenuTooltip, menucontrols.cpp:3363-3375) keep the address. On the next frame UpdateMenuTooltip sees `focus != g_MenuTipControl_z5` and does `g_MenuTipControl_z5->m_label.left->SetText("")` through the freed control. AcceptsInput/IsMouseOverActive walk `m_modal->m_children` of a freed item, and `SetFocus(g_MenuHover_m5)` passes a freed item.
- **Trigger:** a control deleted at run time while it is focused-with-tooltip, modal (pressed, dragging, editing) or hovered with a button held. The stock menu tree comes from the menu ini and lives until exit. The run-time deletions found in the pages (PageGame's GuiDials/UnitList/UnitPicker, which are not MenuItems; chat objects; movies) do not delete MenuControls. Also, contrary to the audit, there is no code that zeroes g_MenuTipControl_z5 in MenuLabel's constructor (it only zeroes its own text/left/right).
- **Effect:** reads (and a SetText write) through freed memory: a CTD or a silent write into the freed block.
- **Fix:** in ~MenuItem, also clear `g_MenuHover_m5`, `g_MenuTipControl_z5` (when == this), and `m_modal`/`m_prevModal` (call RestoreModal if m_modal == this). This changes nothing while no item is deleted.
- **Test:** a native unit test: create a control, make it the tooltip owner and modal, delete it, and check that the globals are NULL.
- **Notes:** the audit names "message boxes or dynamic lists" as triggers, but I found no stock code that deletes those controls during play.

<a id="ui-22"></a>
### UI-22: CMapWaypoint::Load appends to points that ReadUnit already shares with the unit; CopyToUnit then frees waypoints those points still use

- **Verdict:** unsettled
- **Cause:** CMapWaypoint::Load (Menu/MapTools.cpp:684-690) sets `m_44 = false; m_45 = true;`, calls CMapTool::Load (which appends after GetTail and does not clear the list), then `delete m_points` (the head only). If the tool already holds the points built by ReadUnit (1392-1404: the contact position plus one shared CMapPoint per `unit->m_waypoints[i]`, m_bShared), then the next Attach (1575-1589, m_45 path) calls CopyToUnit (1467-1489). CopyToUnit first does `delete unit->m_waypoints[i]` for all of them, then for every point after the head, including the old shared ones, runs `new CWaypoint(p->m_obj->m_dX, ...)` (a read of freed memory) and `delete p->m_obj` (a double free).
- **Trigger:** the order decides it. CPageGame::ResetAlpha (SH3/Pages/PageGame.cpp:532-558) runs LoadGame and then CreateMapViews. That builds CMapTools, whose CMapWaypoint ctor already calls `Attach(*contact)` (1646) before `RegisterObject(this)`, the call that lets the save's map message (OnReceive -> Load) reach it. If g_pOwnContact (set in Mission/MisContacts.cpp:416/638) and its unit's waypoints already exist at CreateMapViews time, the bad order happens on every load of a save with a plotted course. Then players would see doubled courses and crashes, and that is not a known vanilla symptom, which suggests the contact is set later (Attach returns at `!c`). I could not settle when g_pOwnContact is first set relative to CreateMapViews, nor when the queued save message is delivered.
- **Effect:** if reachable: heap corruption (double free) and a doubled course after loading a save with waypoints. A CTD is likely.
- **Fix:** at the top of CMapWaypoint::Load add `while (m_points) delete m_points;` (shared points do not free their objects), so the loaded points always replace the list. In the benign order the list is already empty, so behaviour is unchanged.
- **Test:** in-game: load a save with a plotted course under a debug heap or page heap. Or a breakpoint or log in CMapWaypoint::Load that reports whether m_points is non-NULL on entry (this settles the order).
- **Notes:** worth one logging run to settle. The fix is safe either way.

<a id="ui-38"></a>
### UI-38: Event camera listener and detector pointers not cleared on destruction

- **Verdict:** unsettled
- **Cause:** CEventCamera registers `m_pListener` with the collision manager's hit-listener list (EventCamera/EventCamera.cpp:329-335: `game->Message(0x095BC8D4)` -> CHitListeners::Register, SH3Collisions/ColisionableObject.h:31-60). ~CEventCamera (268-272) does `delete m_pListener` without the Unregister that PageEffects.cpp:73 does for its own listener. SH3ColManager then calls `m_pListeners->OnHit(...)` (SH3ColManager.cpp:1119) through the stale pointer. The detectors cache a raw `m_pEventCamera` (EvLaunch.cpp:167, 208, 230, 248, 284), and ~EvLaunchTorpedo (143-157) calls `m_pEventCamera->Message(6..9)` from its destructor.
- **Trigger:** depends on the teardown order: a hit dispatched after the event camera is gone (the collision manager, a controller of the root object, outliving the event camera), or a torpedo controller destroyed after the event camera at mission unload with a torpedo running within 20 m of its target. I could not settle the relative lifetimes. No vanilla crash reports point to it.
- **Effect:** a virtual call through a freed object: a CTD at mission exit or reload, or on the first hit after it.
- **Fix:** in ~CEventCamera, fetch the registry again and Unregister(m_pListener) before the delete. In the detectors, re-find the event camera (`m_pOwner->subObjects->FindByID(...)`) in the destructor instead of using the cached pointer, or hold it in an sAutoPointer. This has no effect while both objects live.
- **Test:** in-game only (exit a mission with a torpedo just about to hit). Or a native test of the unregister with a fake CHitListeners.
- **Notes:** the listener part is a sure defect (a dangling entry in a list). Whether it is ever dispatched is open.

<a id="ui-48"></a>
### UI-48: CMenuStrings language reload leaves old string pointers dangling outside MenuText items

- **Verdict:** confirmed (milder mechanism than the title)
- **Cause:** CMenuStrings::Load (menubase/menumanagers.cpp:625-653) runs `m_ini.Destroy()` (freeing every old string) before building the new table. RemapTexts then only compares pointer values against m_old[] (no dereference, so the comparison itself is harmless), and remaps the items whose MenuText/RemapText overrides recognise the old pointer. Every other holder of a GetString pointer is left pointing into the freed ini: page members, the help page (GB-18), crew-message and radio caches, MenuListBox type-0 entries that are not table strings, and so on. m_count is fixed by the first file, so a second language with a different MaxStrings is cut or padded with "" (with a warning box).
- **Trigger:** changing the text language in Options (PageSettings.cpp:111-115 -> SetTextLanguage -> g_MenuStrings.Load) without a restart. Stock en/de both have MaxStrings=5000.
- **Effect:** garbage text, or a CTD where a stale pointer is later read (help page, cached messages).
- **Fix:** keep the old ini alive until after RemapTexts: load into a second CIniFile, remap, then destroy the old one. That alone does not fix the holders that are never remapped, so also refresh the known ones (GB-18's ShowSection) or advise a restart. The visible text after the change is unchanged for the remapped items.
- **Test:** in-game only: switch the language in Options and open the help page. Or a native test with a fake menu tree holding a raw pointer.
- **Notes:** related to GB-18.

<a id="gb-06"></a>
### GB-06: Classament/results pages sort row pointers into the vector Fill has just cleared and refilled

- **Verdict:** confirmed (mild)
- **Cause:** CPageNetResults::ResetAlpha (PageNetResults.cpp:229-237) and CPageNetClassament::ResetAlpha (PageNetClassament.cpp:197-205) call `m_model->Fill()` (`m_entries.clear()` + push_back, which reallocates once the count exceeds the old capacity) and then `m_model->Sort(col)` on the old `m_rows`. Their `m_item` pointers (`&m_entries[i]` from GetItem) point into the old buffer. Sort (ListModel.h:105-118) only sorts when `m_sortCol != col`, that is after the player clicked another header on an earlier visit. Then Compare reads `a->m_unit->m_name` etc. through freed memory. Rebuild (56-69) runs later (CListModelCtl::Action) and rebuilds and re-sorts correctly.
- **Trigger:** open results or the classament, sort by another column, leave, and re-open after the list has grown past its capacity (other players still sinking units after the local end). Multiplayer only.
- **Effect:** reads of freed heap during the sort. Usually harmless (the order is discarded by the next Rebuild). A CTD if the freed block was reused and holds a bad m_unit.
- **Fix:** clear `m_rows` at the start of Fill (or call Rebuild instead of Sort in ResetAlpha). Rebuild applies `m_sortCol` (it is set by Sort even on an empty vector), so the displayed order is the same.
- **Test:** a native unit test of TListModel with a fake model: Fill three times past capacity with a sort column change, under a debug heap.
- **Notes:** none.

<a id="gb-16"></a>
### GB-16: Session room and LAN lobby read player/session records the master has just freed

- **Verdict:** confirmed (multiplayer, timing-dependent)
- **Cause:** the models' rows hold raw record pointers taken from the master's lists (TListModel::Rebuild, ListModel.h:56-69, `r.m_item = GetItem(i)`). CPageNetSession::Action first runs the master's Update (PageNetSession.cpp:765). That may run PollGame -> ClearPlayers (Multiplayer/PageNetSession.cpp:479-490, 628) and delete the records. Action then reads `m_model->GetSelectedItem()->m_id` (816-817) before the list's next Rebuild in CListModelCtl::Action. The kick (Message, 717-722) and the lobby join (PageNetLobby.cpp:209-230: s->m_inProgress, m_locked, m_id, m_password, after PollConnecting -> ClearSessions) read the same stale pointer when the button press lands in that window.
- **Trigger:** the selected player leaves, or a LAN session disappears, in the same frame. Multiplayer only, rare.
- **Effect:** reads of freed memory: a wrong kick-button state, a kick or join with a garbage id. A CTD only if the freed block was reused.
- **Fix:** keep the selection by key. In these handlers, look the record up again with `state->FindPlayer(m_model->GetSelectedKey(), 0)` (or the session-by-id equivalent) and ignore it if NULL. Or call `m_model->Rebuild()` right after the master Update when its version changed. Valid selections give the same record.
- **Test:** a native harness: a fake state that deletes the selected record inside Update, then Action, under a debug heap.
- **Notes:** related to GB-06 (the same row-pointer lifetime pattern).

<a id="gb-17"></a>
### GB-17: UZO page keeps a raw pointer into the selected UZO object's data; g_pSubWeapon used unchecked

- **Verdict:** unsettled (one sub-claim is wrong)
- **Cause:** CPageUZO::ResetAlpha (SH3/Pages/PageUZO.cpp:40-47) does `sel = g_pSubWeapon->GetSelectionB(); m_wetness = sel && sel->GetData() ? (float*)(sel->GetData() + 0xdac) : 0;` and Action (58-70) reads `*m_wetness` every frame. The pointer is not refreshed if the selected object is destroyed or reselected while the page is open. g_pSubWeapon itself is not tested. The selection and its data ARE tested, contrary to the audit's "used unchecked".
- **Trigger:** the UZO station object destroyed while the UZO view stays open (for example at sinking or mission end without leaving the view). I could not confirm that the object can die before the page closes. g_pSubWeapon is always set during a patrol.
- **Effect:** if reachable, a read of a float from freed memory: a wrong overlay alpha, or a CTD only if the page was unmapped.
- **Fix:** re-read the selection in Action (`sel = g_pSubWeapon ? ... : 0`) instead of caching the pointer, and test g_pSubWeapon in ResetAlpha. The values are the same while the object lives.
- **Test:** in-game only (die or end the mission in the UZO view under a debug heap).
- **Notes:** the read is a single float, so the worst realistic effect is visual.

<a id="gb-18"></a>
### GB-18: Help text item keeps a pointer to a section freed by a language reload; NULL sections when the help file is missing

- **Verdict:** confirmed (latent in stock play)
- **Cause:** CPageHelp::ShowSection (SH3/Pages/PageHelp.cpp:67-75) hands the text item `m_sections[i]` by pointer (MenuText::SetText, menubase/menubase.cpp:214-218, stores it without a copy). RemapText (209-212) runs LoadHelp (177-206), which `EngFree`s every section and reads new ones but does not call ShowSection, so the item keeps a freed pointer until the next ResetAlpha (86-92, which calls ShowSection(0)). When the help file is missing, LoadHelp returns after a message box: the first time with all sections NULL, later keeping the old ones.
- **Trigger:** a text-language change in Options (UI-48 path) while the help page's text item still holds a section. The help page is shown only in game, and the language can be changed only from the main menu, so the stale pointer is replaced at the next game start before it is drawn. Latent. A missing DATA/Menu/<lang>_help.txt gives an empty help page and a box at every reload.
- **Effect:** none in stock play. A draw of freed memory if a future path (or mod) reloads while the page is visible.
- **Fix:** at the end of LoadHelp, call `ShowSection(m_current)` (or SetText(0) on the item before freeing). Behaviour is unchanged when the page is reopened.
- **Test:** a native harness: LoadHelp twice and check that the text item's pointer equals the new m_sections[0].
- **Notes:** related to UI-48.

<a id="gd-07"></a>
### GD-07: CFollowPathMonitor keeps a raw IFollowPath pointer; Freeze/GoNow may call a deleted FollowPath

- **Verdict:** confirmed (code); unreachable with stock data
- **Cause:** `CFollowPathMonitor::Message` (FollowPathMonitor.cpp:96-105, 0x100063e0) stores the sender `m_pFP = (IFollowPath *)p2` without a reference; the state-machine actions `CFPMFreezeAction/CFPMGoNowAction::Execute` (20-38) later call `m_pMon->m_pFP->Freeze/GoNow`. Events relayed through CFollowPathMsgMonitor carry the target FollowPath's interface, which dies with its owner (GD-01: event FollowPaths are deleted at the end of each event).
- **Trigger:** a scripted camera using the monitor's Freeze/GoNow actions after the path that sent the last event was deleted. No "FollowPathMonitor", "FreezeFuncName" or "GoNowFuncName" occurs in stock data; mods only.
- **Effect:** a virtual call through freed memory: CTD or worse.
- **Fix:** keep the sender through an sAutoPointer on its controller (or clear `m_pFP` from the FollowPath destructor via a notification). Behaviour-neutral.
- **Test:** native test: monitor receives an event, the FollowPath is deleted, the action runs (must be a no-op).
- **Notes:** none.

<a id="gd-09"></a>
### GD-09: MechShocksPendulum / ShocksCollision keep raw pointers to the boat's mechanics and collision manager; the unregister can be skipped

- **Verdict:** unsettled
- **Cause:** `CMechShocksPendulum::Action` (ShocksCollision.cpp:296-305) finds `m_pMech = FindCtl(m_pOwner->+0x7F8, MECHCONTROLLER)` once and registers itself with that boat's collision manager; `~CMechShocksPendulum` (287-294) unregisters only when `m_pOwner->+0x7F8` is still set and dereferences the cached raw `m_pMech->target`. `CShocksCollision::Message` E004/E005 (119-134) call through a cached `m_pMgr`.
- **Trigger:** needs an order in which the player boat (or its mechanics controller) is destroyed while the camera's pendulum lives on with its cached pointer, or the camera is destroyed while the boat lives and `+0x7F8` is already cleared. Both behaviours are in stock Cameras.dat ("MechShocksPendulum", "ShocksCollision"); whether the mission teardown or a mission reload (new boat, same camera objects, `m_bInit` not reset) produces such an order was not established.
- **Effect:** if reached: a hit on the boat calls a freed listener, or the destructor reads freed memory: CTD at mission end/reload or on a collision.
- **Fix:** register through and remember the collision manager pointer (refcounted / sAutoPointer) and unregister from that saved pointer, not one re-found through the owner; drop `m_pMech` when the owner's unit changes. Behaviour-neutral.
- **Test:** in-game only (mission end/reload with the shocks camera active), or a native lifetime test with mock boat and camera objects.
- **Notes:** trace the camera reset on mission load before spending effort; if `m_bInit` is cleared on every mission start the window is small.

<a id="gd-24"></a>
### GD-24: RotSpring keeps a raw pointer to its target object across frames

- **Verdict:** unsettled
- **Cause:** `CRotSpring::Message` 0xCE48E007 (Springs.cpp:167-175) stores `m_pTarget = (sObject *)p1` with no reference and no death notice; every `Action` (150-163) reads `m_pTarget->world`.
- **Trigger:** RotSpring is in stock Cameras.dat; the sender is CUnitPicker::Pick (UnitPicker.cpp:345), which sends the picked unit's object or 0. A sunk or removed unit whose object is deleted while the camera is still locked on it, without the picker or camera code sending 0 first, would leave the pointer dangling. Whether unit removal always clears the pick (m_4) and re-sends 0 was not established.
- **Effect:** if reached: Action reads freed memory: a wild view or CTD.
- **Fix:** hold the target through an sAutoPointer (or an ID looked up each frame) and drop it when the object dies. Normal locking unchanged.
- **Test:** in-game: lock the external camera on a ship, let it sink and be removed; or a native lifetime test.
- **Notes:** same open question as GD-16; resolve both by tracing CUnitPicker's m_4 reset on unit removal.

<a id="krn-01"></a>
### KRN-01: ResetDevice failure leaves PrimVB NULL and the remap draw-list VBs released but not nulled

- **Verdict:** confirmed
- **Cause:** Kernel/OTLENG_dx.CPP ResetDevice (0x10011350) runs `PrimVB->Release(); PrimVB = 0;` and, for every `dl->remap` draw list, `dl->vb->Release()` without `dl->vb = 0`, before `pD3DDevice->Reset(&PresentParams)`. Only the `>= 0` branch recreates them (PrimVB in InitRenderStates line ~3294, the dl->vb loop); the failure branch `return 0` leaves PrimVB NULL and dl->vb dangling. ResetDevice itself does not test PrimVB, so it is not re-entrant.
- **Trigger:** Reset fails: device lost again between PresentFrame's TestCooperativeLevel and Reset (alt-tab/sleep/UAC/lock screen), D3DERR_INVALIDCALL because some D3DPOOL_DEFAULT resource is still alive (a d3d9 wrapper/overlay, a plugin's own DEFAULT resource, a K-07 resource created by MultiSample), or OUTOFVIDEOMEMORY. Rare but real (hardware/driver/wrapper).
- **Effect:** CTD. Either the next BeginPrimitives (line 815) does `PrimVB->Lock` on NULL, or the next PresentFrame again sees D3DERR_DEVICENOTRESET and calls ResetDevice, which does `PrimVB->Release()` on NULL and releases the stale dl->vb a second time. The 0 return is ignored (CGame::Idle / Main.cpp:278 only tests for 2).
- **Fix:** in ResetDevice `if (PrimVB) PrimVB->Release();` and `dl->vb = 0` after each Release; in BeginPrimitives/FlushPrimitives and the draw-list draw path skip when PrimVB / dl->vb is NULL; keep a "reset pending" flag so PresentFrame retries Reset each frame (skipping Present/rendering) until it succeeds. The success path is unchanged.
- **Test:** native unit test with a fake IDirect3DDevice9 whose Reset returns D3DERR_DEVICELOST once, then S_OK: call ResetDevice twice and a BeginPrimitives in between; with the original code this faults, with the fix it recovers. Also emucheck on the original 0x10011350 with a stub device returning failure, checking that PrimVB is 0 and dl->vb unchanged afterwards.
- **Notes:** related KRN-07 (the success path's CreateVertexBuffer/Lock are unchecked too) and K-SetSwap (SetSwapInterval calls ResetDevice). Separate open point found while checking the callers: Main.cpp:278 calls RequestQuit() (g_bQuitGame) when Idle()/BufferSwap returns 2, and 2 is exactly ResetDevice's success value, i.e. a successful device reset after alt-tab ends the scene/game. This is original behaviour (the familiar "alt-tab quits SH3"), gameplay-visible, so B, not part of this fix. The device-lost GetMessage loop (GROUNDWORK table 2, WM_QUIT swallowed) is in the same function and should be fixed together.

<a id="krn-14"></a>
### KRN-14: cAnswer::Load passes the previous chunk's data to Answer for a 0-size chunk

- **Verdict:** milder than the entry (stock files have many 0-size chunks, all harmless; only damaged files reach the stale-data path)
- **Cause:** Kernel/cServer/cServer.cpp cAnswer::Load (0x10047270): `dataSize = header[2]; if (header[2]) { EngFree(data); data = operator new(header[2]); fread... }  Answer(header[0], header[1], header[2]);` keeps the previous chunk's buffer in `data` for an empty chunk, and Answer's cases that do not test `size` (4, 2, 13, 3, 8, 11, 10, 12, 6) parse those stale bytes as the new record.
- **Trigger:** a scan of all 736 stock chunk files (data\, read-only) finds empty chunks only of types (0,0) begin (667), (0,1) end (667), (1002,0) (187) and (5,0) (35). (0,0)/(0,1) do not read `data`; Answer has no case for cmd 5 or 1002 (falls through to `return 0`). So stock data never reaches it; a damaged or mis-exported file with an empty type-4/2/10/... chunk does.
- **Effect:** duplicate or garbage objects/materials/controllers built from the previous record; with mismatched layouts, out-of-bounds reads (KRN-05 class) and a possible CTD.
- **Fix:** for `header[2] == 0` free and null `data` before calling Answer, still dispatching the chunk (the begin/end chunks (0,0)/(0,1) MUST still reach Answer, so "skip empty chunks" as the audit suggests would break every scene load); make the data-reading cases return 0 when `size` is smaller than their fixed header (or data is NULL).
- **Test:** stock files: load trace identical (begin/end still seen); crafted .dat with an empty type-4 chunk after a valid one: the original creates a second object from stale data (emucheck harness on 0x10047270 + Answer, counting created objects), the fix creates none.
- **Notes:** correction to the audit's fix idea (skipping would drop the begin/end chunks). Related KRN-05.

<a id="krn-40"></a>
### KRN-40: CSSource: a failed CreateSoundBuffer removes the list entry but keeps the pointer; the destructor removes it again

- **Verdict:** confirmed (worse than the entry in one detail: the second Remove also truncates the list)
- **Cause:** Sound/Sound.cpp CSSource::CSSource (0x10005130): `m_pEntry = g_SoundList.Add(this, bList); ... if (!CreateBuffer(&d, 0)) { Trace(...); g_SoundList.Remove(m_pEntry); m_pStream->Close(); delete m_pStream; m_pStream = 0; m_n178 = 1; return; }` leaves m_pEntry pointing at the deleted SoundListEntry. ~CSSource (0x10004d80) runs `g_SoundList.Remove(m_pEntry)` before its `if (!m_bValid) return;`. SoundList::Remove (SoundList.cpp:133) set `e->next = 0` in the first call, so the second call does `e->prev->next = e->next (0)` through the freed entry (truncating the list after the old predecessor, if it still exists), `m_pTail = m_pTail->prev` (moving the tail back one node), and `delete e` again (double free).
- **Trigger:** any sound whose DirectSound buffer cannot be created: a stereo (or non-PCM-compatible) file used for a 3D source (DSBCAPS_CTRL3D requires mono: DSERR_INVALIDPARAM), out of hardware/software buffers, out of memory, a broken audio driver. Stereo 3D sounds are a classic modding mistake; stock behaviour not checked file by file.
- **Effect:** double free and a corrupted global sound list when the owning SoundSource is destroyed: later sounds go silent (dropped from the list) or the game crashes at random in the sound list iteration (DisableAll/EnableAll) or in the heap.
- **Fix:** `m_pEntry = 0;` right after the Remove on the failure path (SoundList::Remove already ignores 0). No other change.
- **Test:** native unit test with a stub DirectSound whose CreateSoundBuffer fails: construct and destroy a CSSource, then check the list head/tail and that the entry is freed once (debug heap). Or an emucheck harness on 0x10005130/0x10004d80 with a fake IDirectSound8.
- **Notes:** also check the Duplicate path (Sound.cpp:529-532) and CreateBuffer(0, src) path for the same pattern.

<a id="krn-44"></a>
### KRN-44: SdMusic destructor waits at most 3 s for the loader thread, then frees what the thread writes

- **Verdict:** confirmed (rare with stock data)
- **Cause:** SH3Sound/SdMusic.cpp ~SdMusic (0x10003e30): `for (int n = 0; n < 200 && !m_bLoaded; n++) Sleep(15);` (3 s) and then frees m_pStates and the object. StartLoad (0x10004540) starts MusicLoadThread with `this` and closes the handle; SdMusic::Load (0x100039d0) on that thread writes `m_Load.m_nSize`, `m_Load.m_pData` (EngAlloc of the whole file), `m_bLoaded`, `m_bOwned` into the object. If the read takes longer than 3 s, the thread writes into the freed SdMusic and its buffer leaks.
- **Trigger:** leaving the 3D scene/quitting while a music track is being read (StartLoad runs at state changes and track ends). Stock tracks are .ogg files of a few MB (data\Sound\Music, 35 files), read in well under 3 s from any disk; music mods with large WAV tracks on a slow/sleeping HDD, network drive, or with an on-access virus scanner can exceed it.
- **Effect:** heap corruption (a few dword writes into the freed 0x1c0-byte object, plus a leaked file-size block), later random CTD on exit or in the next scene.
- **Fix:** keep the thread handle from CreateThread (instead of closing it) and `WaitForSingleObject(h, INFINITE)` in the destructor (and in StartLoad instead of the `while (!m_bLoaded) Sleep(15)` spin), then close it. Identical behaviour whenever the load finishes within 3 s.
- **Test:** native unit test with a stubbed Load that sleeps 5 s: destroy the SdMusic during the load under page heap (original: write to freed memory; fix: destructor blocks).
- **Notes:** related KRN-46 (same thread, CreateThread unchecked).

<a id="a2-cpk-01"></a>
### A2-CPK-01: A second device reset after a failed one releases a render target's depth surface twice

- **Verdict:** confirmed (verified by the reviewing session of audit 2). An original 1.4b omission that the stage-2 fix KRN-01 left at a sibling site: KRN-01 made the vertex buffers safe for a repeated reset, and KRN-70 (`FixDeviceResetRetry`) relies on that path.
- **Cause:** `ResetDevice` (Kernel/OTLENG_dx.CPP) and `sTexture::Release` (Kernel/TEXMGR_dx.CPP) release `d->tex`, `d->depthSurf` and `d->depthTex` of every render target, then zero only `d->tex` and `d->depthTex`. `d->depthSurf` keeps the released pointer. It is overwritten only by `t->Load()`, which runs only after a successful `Reset`.
- **Trigger:** a render target with a depth buffer exists (`texFormat & 0x40` or format 12) and `IDirect3DDevice9::Reset` fails once. The next `ResetDevice` (the original retries once per frame, KRN-70 every 100 ms) releases the freed surface again. The same happens when such a texture is deleted between the failed reset and the next good one. Whether the game has a depth render target alive at that moment, and how often `Reset` fails, was not measured.
- **Effect:** a COM `Release` on a freed object: a crash or heap corruption after alt-tab / lock screen.
- **Fix:** `STAB_DO(d->depthSurf = 0)` after the release in both places (OTLENG_dx.CPP:602, TEXMGR_dx.CPP:87). Gated by [Stability] Enabled.
- **Test:** by reading (audit 2, re-read in audit 3's fix_round.md, "checked and found correct"). Not run in the game; a test needs a forced `Reset` failure.
- **Notes:** related: [KRN-01](#krn-01), KRN-70 ([GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#krn-70)), [A2-CPK-02](#a2-cpk-02).

<a id="a3-g2-01"></a>
### A3-G2-01: Shift+Delete on an unfinished ruler, compass or protractor line leaves freed points in use

- **Verdict:** confirmed, traced fully (original 1.4b bug, found by audit 3; verifier: crash / heap corruption)
- **Cause:** Menu/NavMap.cpp CNavMapView::Action: Shift+Delete calls `m_tools->HideTools(...)`, which calls `Hide()` of the current tool. Only the waypoint tool overrides `Hide`; the ruler, range (compass) and angle (protractor) tools use `CMapTool::Hide` (Menu/MapTools.cpp), which deletes all points but does not clear the derived tools' "line in progress" pointer `m_40` (and the angle tool's point count `m_44`).
- **Trigger:** on the navigation map, start a ruler, compass or protractor line (first point set, second point following the mouse) and press Shift+Delete. Plain Delete, a right click, a tool change and the eraser are safe: they clear the pointer.
- **Effect:** on the next frame the map is drawn: the range tool reads through a NULL point list (a certain crash); the ruler and the angle tool write the mouse position through the freed point on every frame (heap corruption), the next click reuses the freed point, and the angle tool continues a triple that no longer exists.
- **Fix:** Menu/MapTools.h:108, 125, 140 and Menu/MapTools.cpp:322-343: the three tools get a `Hide()` override that forgets the unfinished line (`m_40 = 0`, angle also `m_44 = 0`) and then calls `CMapTool::Hide()`. The clears are gated by [Stability] Enabled; with Enabled=0 the overrides do exactly what `CMapTool::Hide` does. No new vtable slot (overrides of an existing virtual).
- **Test:** code reading of the whole path (verification.md 4.5); the review of the fix round checked the three overrides. Not run in the game: that the Delete key reaches the handler with Shift held is assumed from the plain-Delete path; the fix does nothing if it does not.
- **Notes:** none.

## Array and index bounds (110)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [COL-04](#col-04) | SH3Collisions / EnvSim / controllers | Loading a save made with other zone data overflows the zone-state array | a career save whose objects had a different number of zones when it was written (a mod that changes a ship's .... |
| [COL-06](#col-06) | SH3Collisions / EnvSim / controllers | A received damage-state message can be read into a buffer sized for the local zone count | multiplayer with different zone data for the same ship on the two machines (mod mismatch, or the COL-05 trunca... |
| [COL-08](#col-08) | SH3Collisions / EnvSim / controllers | Zone type indices and the shared zone properties are used without checks (Zones.cfg / .zon data) | a .zon file with a negative type other than -1 (or a type >= the type count that is used before UpdateZones re... |
| [COL-18](#col-18) | SH3Collisions / EnvSim / controllers | The static-object grid builder writes one entry past its array when it fills up | a static object (harbour, port, nets) whose child parts cover many grid cells on average (small SquareLength o... |
| [COL-27](#col-27) | SH3Collisions / EnvSim / controllers | Received multiplayer weather is applied without range checks or null tests | an MP client receiving a weather packet from a host with other data (version or mod mismatch), a damaged packe... |
| [COL-30](#col-30) | SH3Collisions / EnvSim / controllers | Rain's DropsNumber is not bounded against the fixed 2000-drop array | an environment mod raising DropsNumber for denser rain (a common tweak) or setting HalfHeight 0. Stock: DropsN... |
| [COL-58](#col-58) | SH3Collisions / EnvSim / controllers | InteriorEffectsManager::PlayRandomEffects trusts the category number and the object pointers | an interior state-machine graph with "PlayRandomEffects" without arguments or with category 0/negative, a cate... |
| [COL-59](#col-59) | SH3Collisions / EnvSim / controllers | FastParticleGenerator writes vertex index -1 when MaxParticles <= 0 | a particle description (.dat/.sim, e.g. in particles.dat) with MaxParticles 0 or negative. For the first descr... |
| [COL-65](#col-65) | SH3Collisions / EnvSim / controllers | CRadarView::AddContact lets the contact count pass 10 | more than ten radar echoes in one update (a convoy in range), stock. |
| [COL-66](#col-66) | SH3Collisions / EnvSim / controllers | ParticleGenerator destructor reads the bitmap list for object-particle reports | a generator whose object-particle description has Report set (a modder's debug flag) and fewer bitmap descript... |
| [COL-99](#col-99) | SH3Collisions / EnvSim / controllers | Dial value table index and zero ranges | a modded dial with a Type beyond the game's value table (or negative), or equal min/max values. |
| [MIS-03](#mis-03) | Mission / SimData / StateMachine | RndGroup CommandEntry is used as an index without a bound | mod/hand-edited mission with CommandEntry < 0 or >= RndUnit count. Stock: all in range. Low likelihood. |
| [MIS-12](#mis-12) | Mission / SimData / StateMachine | Negative NextWP from a file indexes before the waypoint array | hand-edited mission/campaign file with `NextWP` < 0. Stock: none. Low likelihood. |
| [MIS-13](#mis-13) | Mission / SimData / StateMachine | Cargo texture key "K" indexes the cargo list with CargoExt = -1 | CGameSim::PlaceEquipment (game/scene.cpp:136/204) calls it for every `cfg#K..` node/material of a unit model w... |
| [MIS-14](#mis-14) | Mission / SimData / StateMachine | Side values outside 0..2 write past 3-element arrays | a mission/campaign unit with `Side=` other than 0/1/2, or a DefSide.cfg entry with such a side. Stock: all Sid... |
| [MIS-32](#mis-32) | Mission / SimData / StateMachine | Air strike crew modifier indexed by an unbounded crew rating | an air base unit with CrewRating outside 0..4. Stock: all 0..4. Mods/hand edits only. |
| [MIS-39](#mis-39) | Mission / SimData / StateMachine | Graph loader: the state index of TAG_STATENAME is not bounds-checked | a malformed, truncated or hand-made graph blob in a .dat/.grf (mods). Stock: the 22 stock graphs parse cleanly. |
| [MIS-40](#mis-40) | Mission / SimData / StateMachine | AddAction does not check for a negative state or transition (OOB read, then a heap write through a garbage pointer) | a TAG_ACTION chunk (0x7e03767b) with a negative state or transition index in a corrupt/mod graph. SetTransitio... |
| [MIS-42](#mis-42) | Mission / SimData / StateMachine | CArgsParser::Assign: no limit on 40 parameters (overwrites m_nParams, then wild writes) and a 256-byte static buffer filled by strcpy | an action/condition argument string with more than 40 words (only ~82 characters, "a b c ...") or 256+ charact... |
| [MIS-50](#mis-50) | Mission / SimData / StateMachine | Key codes from data index sInput::keys[256] without a bound | a mod .dat/.sim with a bad key code on a StateMachineCtl (ShowDebug) or FakeActionCtl (Key); also MIS-44 can o... |
| [MIS-76](#mis-76) | Mission / SimData / StateMachine | GetTube/SelectTube can index m_pTubes[-1] when no selected bit is inside the tube count | SelectSalvo with salvo data (m_nTubeData) whose mask has no bit below the boat's tube count. The masks are reb... |
| [MP-15](#mp-15) | Multiplayer (saves) / MessageNet / Sensors | CIDManager::FindObject (and GetNumIDs/GetMaxID) index the tables with unchecked world and id | a damaged `.sav`/`.isf` chunk during a load (an id above the table size, or a machine byte >= the world count)... |
| [MP-17](#mp-17) | Multiplayer (saves) / MessageNet / Sensors | CMessenger::Send indexes m_streams with an unchecked destination machine | a remote-class message whose target id carries a machine >= the world count, e.g. an id read from a damaged sa... |
| [MP-102](#mp-102) | Multiplayer (saves) / MessageNet / Sensors | The player count of the start-of-game message is not bounded (stack and object overflow) | MP: a damaged or malicious 0x65 message from a peer acting as host. A real SH3 host sends only its own <= 8 pl... |
| [MP-104](#mp-104) | Multiplayer (saves) / MessageNet / Sensors | OnDeleteBarrier clears m_Barriers[id] with an unchecked or uninitialised id | MP: a short or damaged 0x67 message from a peer. |
| [MP-105](#mp-105) | Multiplayer (saves) / MessageNet / Sensors | OnReceive_PlayerPing stores through m_Players[-1] for an unknown id | MP: a ping report for a player who already left (a normal race). |
| [MP-109](#mp-109) | Multiplayer (saves) / MessageNet / Sensors | BuildPath walks before the start of the name when it has no '.' | MP: a per-player file message (m_bPerPlayer) from a peer with an extensionless or empty name. Stock senders al... |
| [MP-111](#mp-111) | Multiplayer (saves) / MessageNet / Sensors | OnFile/SetStatus index the per-file slot vector with an unchecked machine number | MP: a packet whose machine byte is >= the player count, or a player slot beyond the count when the vector was ... |
| [MP-116](#mp-116) | Multiplayer (saves) / MessageNet / Sensors | OnSetBarrier: m_Sources[8] has no bound on m_nSources | MP, rare: a 0x66 message from more than 8 distinct ids within one barrier. That takes forged ids, or a sender ... |
| [MP-202](#mp-202) | Multiplayer (saves) / MessageNet / Sensors | Off-by-one bounds in the server's player table and result list (latent) | a 9th player in the table. GameServer::Accept (:368-377) first rejects on m_nConnections >= m_nMaxConnections,... |
| [GC-09](#gc-09) | EnvSim (gap pass) | FindSkyTextures / FindSkyEntries can return hi = 13 (one past the 13-entry Sky table) | a Sky table (scene.dat / SkyColors) whose last entry is above the lowest sun altitude reached (it should be -9... |
| [SIM-01](#sim-01) | SH3Sim / Sim / game | _SimMan collects scene lights into m_aLights[50] without a bound | a world with more than 48 non-ambient, non-sun lights at a light-state change (large night convoy with searchl... |
| [SIM-09](#sim-09) | SH3Sim / Sim / game | obj_Extensible / obj_Snorkel register at sub+0x4A0 + type*4 with the data's type unbounded | mod / hand-edited .sim data with a mast type outside 0..5 (the editor offers only the 6 enum values; stock dat... |
| [SIM-10](#sim-10) | SH3Sim / Sim / game | obj_Sensor registers at m_apSensors[Type] with the data's type unbounded | mod / hand-edited .sim with Type >= 4 or negative. Stock data presumably in range (not scanned). |
| [SIM-11](#sim-11) | SH3Sim / Sim / game | unit_Submarine assumes two propellers (SetEngines writes m_pRecs[1], Vent reads it) | a submarine with one propeller record (mod boats, e.g. a single-screw Type XXIII) on every diesel/electric swi... |
| [SIM-12](#sim-12) | SH3Sim / Sim / game | obj_Funnel binds its smoke to m_p8[-1] or to a NULL array for a ship without propellers | a ship model with a funnel and no "Propellers" entries (mods, static harbour hulks). Stock not verified; presu... |
| [SIM-106](#sim-106) | SH3Sim / Sim / game | Torpedo room state reader trusts counts and indices from the stream | loading an in-mission save after a mod changed the boat's torpedo storage places (saves depend on the data fil... |
| [SIM-107](#sim-107) | SH3Sim / Sim / game | Weapon net/state readers index arrays with values from the stream | damaged save / MP peer with different unit data (receivers); mod guns with more than 8 muzzles or ships with m... |
| [SIM-110](#sim-110) | SH3Sim / Sim / game | The ammunition slot table has no overflow handling (slot 1024 aliases the next global) | more than 1024 live ammunition prototypes (root CSimAmmo instances: shells, charges, bombs, torpedoes) at once... |
| [SIM-201](#sim-201) | SH3Sim / Sim / game | The patrol/career tables grow, but m_nPatrols / m_nCareerSlots are never updated, and the careers reset loop uses the patrol count | (a) a Careers.cfg that exists without (or with 0) `[INIT] Size` (damaged/truncated file): m_nCareerSlots = 0, ... |
| [SIM-206](#sim-206) | SH3Sim / Sim / game | LoadCareerList indexes names[-1], overflows names[100], and can recurse without end | stock-reachable: ReInitPatrolsFile/ReInitCareerFile (gameinfo.cpp:2584-2591, 2648-2653) mkdir the current play... |
| [SIM-210](#sim-210) | SH3Sim / Sim / game | Counts read from data files (mods) are not bounded against the fixed CGameInfo tables | campaign/flotilla/basic.cfg mods with larger counts or dates outside 1939..1948. Stock Flotilla.cfg: NbFlotill... |
| [SIM-211](#sim-211) | SH3Sim / Sim / game | CGameInfo::Serialize trusts the tube counts and the boat type in the save; unused compartments write index -1 | a damaged or foreign save, or one from a mod with other tube counts (read part); the [-1] store happens with s... |
| [SIM-214](#sim-214) | SH3Sim / Sim / game | The per-class lists read from Patrols.cfg are not bounded | stock-reachable but rare: more than 20 warships of one class sunk in one patrol (e.g. many patrol craft); othe... |
| [SIM-218](#sim-218) | SH3Sim / Sim / game | LoadCrewHeads overflows the SHeadSet tables and leaks find handles | crew mods with more than 20 head folders, more than 10 textures in one, or long folder/file names. Stock: 3 OF... |
| [SIM-222](#sim-222) | SH3Sim / Sim / game | The near-plane horizon list m_horizon[32] has no bound; an overflow overwrites m_horizonCount | more than 16 kept triangles crossing the near plane in one frame. The kept crossings lie along the near plane'... |
| [SIM-224](#sim-224) | SH3Sim / Sim / game | The terrain type raster is indexed without a bound against its file size | a terrain mod with a smaller raster, mismatched TypeImageDimX/Y, or a missing raw file. |
| [GA-07](#ga-07) | sh3.exe pages (gap pass) | Torpedo page network/save form: counts and slot types read from the stream are used unchecked | a damaged in-mission save, or one made with another mod's boat configuration (counts larger than this install'... |
| [GA-08](#ga-08) | sh3.exe pages (gap pass) | Recognition manual: "previous class" on a side whose first list entry is not a warship reads m_items[-1] | a side/nation whose list 0 starts with a non-warship (a side with merchants but no warships), then "previous c... |
| [UI-04](#ui-04) | Menu / camera / commands / movies | KeyCmd::LoadConfig checks the key-table bound once per command, not once per key | stock Commands_en/de.cfg have MaxKeyCommandsNb=170 and 159 keys, so they are safe. Reachable with key-binding ... |
| [UI-05](#ui-05) | Menu / camera / commands / movies | MenuListBox::InsertItem shifts one slot past the end of the item array | the only caller is the U-boat page torpedo list (SH3/Pages/PageUboat.cpp:1463, list 0x700000a, MaxNumItems=20 ... |
| [UI-07](#ui-07) | Menu / camera / commands / movies | Ease() indexes g_MenuEaseKeys far out of bounds after a long frame | a menu move (MoveTo with time > 0, the button-column slides of about 0.24 s) whose last frame overshoots the e... |
| [UI-19](#ui-19) | Menu / camera / commands / movies | CCameraManager: camera index from cameras.dat unbounded; two off-by-one reads past the camera table | the write: a cameras.dat (mod) whose CamUserData Camera value is 28 or more. The stock enum ends at Cam_ObsPer... |
| [UI-24](#ui-24) | Menu / camera / commands / movies | CMapGrid::GetName reads g_gridBandsA[-3..-1] for bands 72-74 | the navigation map cursor in that latitude band (26.7-29.4 N) on the side that fails `lon > 0`. Stock data, oc... |
| [UI-27](#ui-27) | Menu / camera / commands / movies | SoundSM speech actions: NULL speech controller, short names and unbounded value index | a modded crew AI state-machine graph (missing or short arguments), a crew unit without a speech controller, or... |
| [UI-41](#ui-41) | Menu / camera / commands / movies | Gun sight: m_items indexed by the gun's ammo index without a bound | a gun (mod) with more than 4 ammo types whose current ammo index is 4 or more. Stock guns have at most 4 ammo ... |
| [UI-42](#ui-42) | Menu / camera / commands / movies | Map icons indexed by the contact's size class, which can be -1 or come raw from a save | the contact-report path that sets the flags a contact needs to be drawn also sets `m_nSizeClass = GetSizeClass... |
| [GB-02](#gb-02) | sh3.exe net pages | LAN lobby: realism preset and session type from the remote host's description index 4- and 2-entry tables | a LAN session announced by a host with a non-stock or damaged description, including SH3A-04 (a long g_LastMis... |
| [GB-03](#gb-03) | sh3.exe net pages | Clients load the realism preset with the host's byte unchecked; other settings bytes index short tables | a non-stock, damaged or hostile host message. Stock hosts send 0..3 / 0..1 (CListBinder). |
| [SH3B-01](#sh3b-01) | sh3.exe pages F-Z | Save page writes past the object when SingleMissions holds more than 50 saves | FillList is only ever called with "sav" (lines 385 and 401), and ScanDir only runs outside career modes 1/7, i... |
| [SH3B-05](#sh3b-05) | sh3.exe pages F-Z | Load-career list overflows m_saveLines[patrol][50] above 50 saves per patrol | 51 or more saves in one patrol folder. Uncommon but plausible for players who save very often on long patrols;... |
| [SH3B-13](#sh3b-13) | sh3.exe pages F-Z | U-boat aces page writes the player row past the ace tables when UboatAces.cfg has 40 entries | a UboatAces.cfg with Nb = 40 (stock Nb = 32; GWX 32). Nb > 40 already overflows inside LoadAces (gameinfo modu... |
| [SH3B-16](#sh3b-16) | sh3.exe pages F-Z | Museum: changing the side keeps category 0 without matching it to the list; sides without warships/merchants index an empty list | a side (nation) in the unit library whose list 0 (types 0..13 and 100..104) is empty, e.g. a mod nation with o... |
| [SH3B-20](#sh3b-20) | sh3.exe pages F-Z | Transfer page: more than 8 flotillas overflow m_ids[8] into the icon pointers | Flotilla.cfg with NbFlotilla > 8. Stock has 8 (checked: `NbFlotilla=8`); GWX and GWX KC Alternative Flotillas ... |
| [SH3B-22](#sh3b-22) | sh3.exe pages F-Z | Transfer with no flotilla checked sets m_flotSel = -1 | on Logs > Transfer, click another flotilla, click it again (unchecked), press Transfer, with CanTransfer true ... |
| [SH3B-25](#sh3b-25) | sh3.exe pages F-Z | ResetCrewSlots writes m_compCrew[-1][-1] when the paired crew station is missing | a Basic.cfg in which a boat family has the hydrophone station (4) without Hydrophones_Receivers (43), or the r... |
| [SH3B-26](#sh3b-26) | sh3.exe pages F-Z | Boat config lookups not found: g_subAmmoCfg[-1] / [12] | a boat family/version without a SUBMARINE_AMMO entry (more than 12 boat versions, or a mod that adds a version... |
| [SH3B-31](#sh3b-31) | sh3.exe pages F-Z | Loading a torpedo into an empty slot returns "type 13" to the stock | a port loadout with an empty or missing slot. GAMEPLAY_FIXES checked that every stock and GWX SUBMARINE_AMMO s... |
| [SH3B-36](#sh3b-36) | sh3.exe pages F-Z | InitRoom stores the fore extra reserve torpedoes at the wrong index | every patrol start in a VII or IX (stock ForeResIntern=4, ForeResExtra=2; GWX IXD2 4+4). The aft-external loop... |
| [GD-11](#gd-11) | camera behaviours / map / GameService | AxisRotation: "Axe" is clamped with `> 3`, so Axe = 3 indexes past the 3-float arrays (one of them a stack write) | a camera file with Axe >= 3 or negative (the property is an enum X/Y/Z). Stock values are 0..2 (Cameras.dat an... |
| [GD-18](#gd-18) | camera behaviours / map / GameService | DrawAttackView writes the spread fan into `float pts[6][3]` for every selected tube, without a bound | a modded boat with 7 or more tubes, a salvo/spread of 7+ selected tubes, attack map open. Stock boats have at ... |
| [SH3A-02](#sh3a-02) | sh3.exe core / careers | SetCampaignDate writes m_compCrew[-1][-1] when the boat has no station for qualification 0x2b or 3 | mods only. Stock Basic.cfg: all four [SUBMARINE0..3] list RadarAntenna=3, Hydrophone=4, Radar=6 and Hydrophone... |
| [SH3A-06](#sh3a-06) | sh3.exe core / careers | PageFinal::ResetAlpha indexes titles[8] with any end state | the page is opened only when `m_1fea58 >= 0x4d` (PageGame.cpp:275). Every writer keeps it in 0x4d..0x55: Game.... |
| [SH3A-12](#sh3a-12) | sh3.exe core / careers | InitQualificationFlags writes a byte at an offset taken from the crew file | a crew file whose Qualification value is outside 0..8 (hand edits, crew tools, mods that add qualifications). ... |
| [SH3A-13](#sh3a-13) | sh3.exe core / careers | CGame::SetupSlot indexes stack tables with the crew file's grade and medal values | crew file with Grad outside 0..8 or a model-part/medal index outside -1..8 (edits, mods with more ranks). Not ... |
| [SH3A-23](#sh3a-23) | sh3.exe core / careers | Career tables: patrol and career slot counts assumed equal; Size=0 from a truncated Patrols.cfg | a Patrols.cfg or Careers.cfg truncated by the in-place SaveFile (KNOWN) or restored from another state, so Siz... |
| [SH3A-27](#sh3a-27) | sh3.exe core / careers | Attack map tube names: fixed 6 entries, loop bound is the boat's tube count | a modded boat with 7 or more tubes, every frame while the attack map is open. Stock boats have at most 6. |
| [SH3A-28](#sh3a-28) | sh3.exe core / careers | PageAwards indexes m_medals[medal - 1] with any value from Careers.cfg | g_PlayerMedals comes from Careers.cfg "Medal%d" (default -1 when the key is missing, gameinfo.cpp:3216/3354) a... |
| [SH3A-36](#sh3a-36) | sh3.exe core / careers | Several menu flotilla tables hold 8 entries while the data allow 10 (or any number) | a flotilla mod with NbFlotilla >= 9 (stock and GWX have 8), on the career-start page and on every career date ... |
| [SH3A-38](#sh3a-38) | sh3.exe core / careers | RecoverCrew overflows its list[25] stack array into the return address (CTD) | Type VII, IX or XXI with the damage-control team working in a crew-quarters compartment (cat 6, or 7 on XXI) w... |
| [SH3A-46](#sh3a-46) | sh3.exe core / careers | Crew-file Grad and officer Index used unchecked as table indices in the barracks | a crew file with Grad outside 0..8 or an officer Index outside 0..51 (hand edits, tools, mods with more ranks ... |
| [SH3A-49](#sh3a-49) | sh3.exe core / careers | DistributeRecruits can call MoveToCategory(-1): wild pointer write (CTD) | MoveToCategory fails only when the category is at its quota or has no free record (CanUseSlot never refuses ca... |
| [SH3A-58](#sh3a-58) | sh3.exe core / careers | Indices past their tables in UpdateCrew / RefreshPage / ResetCrewState | (1) a Zones.cfg with zone ids >= 200 (stock ids end at 191). (2) a boat type/version without a [SUBMARINE_AMMO... |
| [GE-01](#ge-01) | Kernel render / math / sound | LowRender pushes local lights into sCamera::lights[20] without a bound | more than 20 simultaneously stacked lights: many local/flag-2 lights in one sibling chain (harbour/city lights... |
| [GE-22](#ge-22) | Kernel render / math / sound | SetStageState reads past ArgSource[5] for argument codes 5..15 | a material (.dat) whose stage combiner uses a source code above 4: hand-made or tool-made mod materials. Read ... |
| [KRN-05](#krn-05) | Kernel / FileManager / Utils / sound / our code | scene chunk counts are not bounded by the chunk size | corrupted or hand-edited .dat/.sim/.zon files, or exporters writing inconsistent counts. Stock data is consist... |
| [KRN-08](#krn-08) | Kernel / FileManager / Utils / sound / our code | sKeyController::Action key search runs below key 0; equal key times divide by zero | animation data from mods/exporters whose first key is after t=0, or with duplicate key times (a duplicated end... |
| [KRN-09](#krn-09) | Kernel / FileManager / Utils / sound / our code | key controllers with 0 or 1 keys read past their keys; sQuatController's cache is NULL | a rotation track with one key (a static pose exported as a track) in a .dat; a 0-key track already crashes in ... |
| [KRN-45](#krn-45) | Kernel / FileManager / Utils / sound / our code | SdMusic indexes music states and tracks without bounds or NULL tests | a music.cfg removed, emptied, cut to fewer than 8 states, or with a state set to Tracks=0 (a common way to dis... |
| [K-TMAP](#k-tmap) | Kernel (K1-K7 review) | sGeometry::Load TMAP chunk: signed texture-set number only tested `< 4` | a damaged or mis-exported model with a TMAP set number 0 or >= 0x80 (valid files use 1..4; stock files are con... |
| [K-gliReadTGA](#k-glireadtga) | Kernel (K1-K7 review) | no bounds checks of header sizes / RLE runs; palette index not checked; colour-map offset bug | a truncated or malformed .tga texture (damaged mod files, bad converters); a paletted TGA whose pixels use ind... |
| [A2-EXE-05](#a2-exe-05) | game / save list | The save list still wrote past its 100 slots at the 100th save | 100 or more saves in one patrol folder, the 100th with a name of 16 to 31 characters |
| [A2-EXE-13](#a2-exe-13) | sh3.exe / shell (gun ammunition) page | The ammunition page still wrote past its table for a gun id of 11 or more | a mod gun id above 10 (stock ids are 0..10) |
| [A2-EXE-14](#a2-exe-14) | sh3.exe / U-boat page | The boat price shown on the U-boat page read past the boat table (sibling of SH3B-26) | a boat without a SUBMARINE_AMMO entry, or a career year outside the boat's table (mods) |
| [A2-EXE-18](#a2-exe-18) | game / terrain masks | The terrain mask decoder read its count before the length test | a mask stream cut in the middle of a count (a damaged terrain data file) |
| [A2-SIM-01](#a2-sim-01) | SH3Collisions / damage zones | COL-08 was incomplete: a hit without zone properties still faulted, and zones of type -1 read in front of the type table | (1) no Zones.cfg / empty zone list and a shell or torpedo hits a zoned ship; (2) a type -1 zone kept by the editor mode |
| [A2-SIM-06](#a2-sim-06) | SH3Controllers / sensor counters | With FixSensorStationCount off, copying a used sensor could count past the six sensor counters | `FixSensorStationCount=0`, fixes on, and a sensor that already ran is cloned (no stock path found) |
| [A2-CPK-04](#a2-cpk-04) | Kernel / model loading | The texture-coordinate count of a geometry chunk is not checked against the chunk size | a mod's `.dat` geometry chunk with a wrong (too large or negative) texture-coordinate count |
| [GW-GetSavedFilesPerPatrol](#gw-getsavedfilesperpatrol) | sh3.exe / career saves | The list of a patrol's saves has no limit and copies file names into 32-byte slots | more than 100 saves in one patrol, or a foreign `.cfg` file in a patrol's save folder |
| [GW-SaveCareerGame](#gw-savecareergame) | sh3.exe / career saves | The 101st in-mission save of a patrol writes past the patrol's save list | saving a new name when the patrol already has 100 saves |
| [GW-LoadCrewFile](#gw-loadcrewfile) | sh3.exe / crew files | Crew-file values index tables without a bound and can divide by zero | a crew file (or crew mod) with NrQual above 3, a BodyIdx outside 0..1, a negative index, or a head set without models |
| [GW-CMsgList](#gw-cmsglist) | sh3.exe / message lists of a save | The saved message lists are read with unbounded parameter counts | a damaged `.hlm` / `.nav` / `.wea` / `.rad` / `.son` / `.wat` file of a save |
| [A3-G1-07](#a3-g1-07) | sh3.exe / TDC page, captain's log | Salvo captions cut at index -2 when empty; the captain's log copies a page number before it is set | TDC page load on every Type II and VII boat (stock data); every creation of the captain's log page |
| [A3-G1-18](#a3-g1-18) | sh3.exe / barracks | Crew name/face pool holds 121 pairs, the head tables allow 200 | a crew head mod with more than 121 (folder, texture) pairs for officers or petty officers; stock has 3 and 5 |
| [A3-G1-20](#a3-g1-20) | sh3.exe / barracks (automatic crew rotation) | Automatic crew balancing keeps scanning with category -1 after it emptied a source compartment | automatic crew moves empty a compartment, in a session in which the boat type was changed in port |
| [A3-G1-43](#a3-g1-43) | sh3.exe / torpedo page, career record | Torpedo page stores the aft tubes at the overall tube number, over two fore-reserve values | every set-up of the port torpedo page on a boat with aft tubes (4 fore tubes: VII, IX) |
| [A3-G1-45](#a3-g1-45) | sh3.exe / U-boat page | Equipment leader lines: the point count is not bounded and the last point reads the next row | a mod equip_N.cfg with NbPct of 5 or more (stock uses 2 and 3) |
| [A3-G2-02](#a3-g2-02) | menubase / list boxes | Page Down on an empty list box selects row -1 and reports a selection | mouse over an empty list (e.g. the in-mission save list of a patrol without saves) and Page Down |
| [A3-SIDE-02](#a3-side-02) | EnvSim.act | Hit marks: the COL-26 limits were tighter than the engine's and a refused mark changed the random sequence | a ship with a very large mesh or very many hits; GWX has unit meshes above the old limit |
| [A3-REV-05](#a3-rev-05) | SH3Sim.act (multiplayer) | The "torpedo left the tube" message's tube number was used without a range check | a malformed or version-mismatched multiplayer message |

<a id="col-04"></a>
### COL-04: Loading a save made with other zone data overflows the zone-state array

- **Verdict:** confirmed
- **Cause:** SH3Collisions/DamageMessages.cpp:200-239, CSaveDamageMessage::Serialize. In read mode `s->SerializeInt(*cur)` and `s->SerializeInt(count)` replace the local values with the saved ones, and the loop writes 9 ints per record into `&de->m_pZones->m_pStates[*cur]` (stride 0x68) for `i < count` with no test against `de->m_pZones->GetZoneCount()` and no test of `*cur >= 0`. The saved total zone count (`SerializeInt(n)` in the start == 0 record) is read and thrown away, so the mismatch is never detected.
- **Trigger:** a career save whose objects had a different number of zones when it was written (a mod that changes a ship's .zon between saving and loading, a mod removed mid-career), or a damaged save. An unchanged install never triggers it. Fairly likely for mod users who swap ship packs mid-career.
- **Effect:** heap overflow past the CZoneState array: 36 bytes of saved floats/ints per extra zone written over the following heap blocks, then a random CTD or wrong damage; a negative start writes before the array.
- **Fix:** when reading, reject `*cur < 0 || *cur > GetZoneCount()`, and for records with index >= GetZoneCount() read the 9 ints into a scratch record instead of the zone state (so the stream stays in step); optionally log the mismatch. Matching saves are applied exactly as now.
- **Test:** emucheck harness on 0x100161e0 with a crafted read stream (count = zone count + 5) against a stub DamageEffects with a guard page after m_pStates; a crafted save as an in-game check.
- **Notes:** related COL-06 (the same mismatch over the network).

<a id="col-06"></a>
### COL-06: A received damage-state message can be read into a buffer sized for the local zone count

- **Verdict:** confirmed (the entry's open point is settled: an ID-addressed message is deserialised into the registered object)
- **Cause:** DamageMessages.cpp:139-153: `s->SerializeByte(&m_nStates); if (!m_pStates) SetStates(m_nStates);` then the loop writes 2 bytes per state for `i < m_nStates`. MessageNet (MessageNet/Message.cpp:735-751) looks the destination up by its net ID (`m_idManager->FindObject(id)`) and calls `msg->Serialize` on that existing object, i.e. on the DamageEffects' own CDamageMessage base, whose m_pStates was already allocated in Action for the local count. A remote count larger than the local `n & 0xFF` writes past the buffer. (A creator-made copy would have m_pOwner == 0 and do nothing in OnReceive, which confirms that the registered object is the receiver.)
- **Trigger:** multiplayer with different zone data for the same ship on the two machines (mod mismatch, or the COL-05 truncation on one side), or a crafted/damaged packet. Not reachable in single player.
- **Effect:** heap overflow of up to (255 - local) * 3 bytes on the receiving machine: heap corruption, CTD.
- **Fix:** in read mode, when the received count is larger than the allocated one, read the surplus states into a scratch 3-byte record (and keep the local m_nStates for the local sender afterwards); OnReceive already limits the apply to the local zone count. Matching data behaves as today.
- **Test:** native unit test of CDamageMessage::Serialize with a stream claiming 200 states into an object allocated for 10; emucheck on 0x10015ea0.
- **Notes:** reallocating to the remote size (the entry's other idea) would then make the local Flood packing use a buffer whose m_nStates is the remote one; the scratch-read variant avoids that.

<a id="col-08"></a>
### COL-08: Zone type indices and the shared zone properties are used without checks (Zones.cfg / .zon data)

- **Verdict:** confirmed
- **Cause:** (a) every user indexes `ZPROPS->m_pTypes[zone->m_nType]` directly. The only check, UpdateZones (SH3ZonesCtrl.cpp:702) `max <= m_nType` (an unsigned short promoted to int against an int), lets negative types through; it runs per zone just before that zone's FindLinkObject/LinkZones, and LinkZones (DamageEffects.cpp:1212) compares other, not yet checked zones and indexes `m_pTypes[m_pZone->m_nType]` for its own zone even when that is -1 (LinkTo tests `type < 0`, LinkZones does not). (b) CZonesPropsData (SH3ZonesProps.cpp:377) returns without creating g_pZonesProps when [Zones List] is empty or Data\Zones.cfg is missing; then UpdateZones -> LinkZones dereferences ZPROPS (null), SH3CollisionEffects::OnCollision reads `*(float *)((char *)g_pZonesProps + 0x44)`, and CheckZone reads `props->m_pTypes` through a null m_pProps. The [Zones List] "Default" index (m_nDefault, used by ApplyDamage) is not validated either.
- **Trigger:** a .zon file with a negative type other than -1 (or a type >= the type count that is used before UpdateZones resets it), a Zones.cfg with fewer types than the .zon files use, a bad Default, or a missing Zones.cfg (damaged install). Stock data: none of these. Mod data: plausible.
- **Effect:** out-of-bounds reads of type records (garbage effect-vector pointer, cargo index, link type) and a CTD at mission load or at the first hit; a null-deref CTD with no Zones.cfg.
- **Fix:** before any linking (start of UpdateZones for the whole hierarchy, or right after the zones are loaded) set every type outside -1..m_nTypes-1 to 0, as the existing check does; in LinkZones return when its own type < 0; clamp m_nDefault to 0..m_nTypes-1; when g_pZonesProps is null make UpdateZones' linking, OnCollision and CheckZone return early. Valid data keeps its exact behaviour.
- **Test:** native unit test of UpdateZones with a stub zone list (types -5, 999, -1) and with g_pZonesProps == 0; a crafted .zon / a renamed Zones.cfg in a scratch copy of the data for an in-game check.
- **Notes:** the m_pTypes[-1] read for type -1 zones in LinkZones is stock-reachable but only reads the allocation header (a garbage link type, a chance link to a -1 zone); fold it into this fix. GWX's "zone file correction CTD prevention" is plausibly this class (not verified).

<a id="col-18"></a>
### COL-18: The static-object grid builder writes one entry past its array when it fills up

- **Verdict:** confirmed
- **Cause:** CCellGrid::CCellGrid (StaticObject.cpp:340-371) allocates `e = new SCellEntry[max]`, max = 6 * children. Per covered cell it writes `e[s].m_nNext = m_nFaces` (chain case) and `e[m_nFaces].m_pObj = c` before any check; the check `if (m_nFaces >= max)` comes after `m_nFaces++`, but the first entry of a cell then sets `m_nFaces = i + 2` (skipping one slot). With i == max - 2 in the first-entry case m_nFaces becomes max without being caught, and the next covered cell writes e[max] (and links a chain to index max). Cell links are shorts, so > 32767 entries would also wrap.
- **Trigger:** a static object (harbour, port, nets) whose child parts cover many grid cells on average (small SquareLength or long parts), reaching the "Array overflow" situation with that parity. Stock: not established (the stock logs would show "Array overflow" lines if the limit is ever reached); mods with large static models: plausible.
- **Effect:** heap overflow by one SCellEntry (8 bytes: object pointer + next index) at load; later random crash, or a garbage object pointer in the grid.
- **Fix:** test `if (m_nFaces >= max) { WriteLog(...); goto done; }` at the top of the per-cell body, before the chain link and the entry write (keep the existing post-increment test). In every case where the original stays inside the array it behaves the same.
- **Test:** native unit test of CCellGrid with a stub parent whose children produce exactly max - 2 entries followed by a first-entry cell; emucheck on 0x100143a0.
- **Notes:** `m_fCell = SquareLength * 0.1` of 0 gives an infinite width (`(int)floor(inf)`) and a garbage allocation size; add a `m_fCell > 0` guard in the same fix.

<a id="col-27"></a>
### COL-27: Received multiplayer weather is applied without range checks or null tests

- **Verdict:** confirmed (MP with a mismatched or misbehaving peer only)
- **Cause:** SEnvMgr::Animate's client branch (EnvSim/SEnvMgr.cpp:2638-2690) copies m_net, filled by CNSEnvMgrMsg::OnReceive (:1998-2050) straight from the packet, into `m_pClouds->m_nCurrentWeather / m_nFromWeather / m_nToWeather / m_nChangeToWeather` and `m_fog.m_nCurrent / m_nTarget`, which index 3-entry tables in Clouds.cpp (`m_pTextures[m_nCurrentWeather]`, `m_scene[m_nToWeather]`) and the fog tables; there is no range test, and m_pRain / m_pClouds are written without the null test the master branch has.
- **Trigger:** an MP client receiving a weather packet from a host with other data (version or mod mismatch), a damaged packet, or a client scene without the rain/clouds objects. Same-version stock games send in-range values.
- **Effect:** out-of-bounds table reads (a wild texture/scene pointer, then a CTD in rendering) or a NULL write: client CTD.
- **Fix:** clamp the received cloud indices to 0..2 and the fog indices to the fog table range before storing them, and test m_pRain / m_pClouds as the master branch does. In-range values are applied unchanged.
- **Test:** native unit test of the client branch with m_net values of 7 / -1 and null rain/clouds; emucheck on OnReceive + Animate is harder (scene state), so unit test is preferred.
- **Notes:** the client branch also writes `m_pRain->m_vCamPos[0] = m_net.m_vRainCam[2]` (index 2 into [0], so [2] is never set): an original slip, harmless (Rain::Action overwrites m_vCamPos every frame); leave it. Related: COL-28.

<a id="col-30"></a>
### COL-30: Rain's DropsNumber is not bounded against the fixed 2000-drop array

- **Verdict:** confirmed (mods only; stock scene.dat sets DropsNumber = 2000, exactly the array size)
- **Cause:** Rain has `RainDrop m_drops[RAIN_MAXDROPS]` (2000, Rain.h); InitDrops fills 2000, but Rain::Action loops `for (unsigned short i = 0; i < m_nDrops; i++)` (Rain.cpp:213) and BeforeRender draws `__min(m_nDrops, (int)(m_nDrops * m_fIntensity))` drops, with m_nDrops the unclamped int property "DropsNumber" (+0x58). Values > 2000 index past m_drops (32 bytes each) into the heap after the controller; values > 65535 never end the unsigned-short loop. `drop->pos[1] / m_fHeight` divides by zero for HalfHeight 0 (m_fHeight = 2 * HalfHeight, :169).
- **Trigger:** an environment mod raising DropsNumber for denser rain (a common tweak) or setting HalfHeight 0. Stock: DropsNumber 2000 (checked in data\scene.dat), so stock is exactly at the limit and safe.
- **Effect:** heap read/write overflow while it rains (random CTDs), a freeze (infinite loop) for values > 65535, NaN drop positions for HalfHeight 0 (drops vanish).
- **Fix:** clamp m_nDrops to 0..RAIN_MAXDROPS once after loading (or in InitDrops), and use m_fHalfHeight = max(m_fHalfHeight, a small epsilon). The stock value 2000 is unchanged.
- **Test:** native unit test of Rain::Action with m_nDrops = 5000 on a guarded allocation; crafted scene.dat in a scratch data copy for an in-game check.
- **Notes:** a mod that relied on > 2000 drops being drawn got heap garbage as drops; after the clamp it gets 2000. Raising RAIN_MAXDROPS would be a feature.

<a id="col-58"></a>
### COL-58: InteriorEffectsManager::PlayRandomEffects trusts the category number and the object pointers

- **Verdict:** confirmed (mods only; the stock graph uses "PlayRandomEffects 1,1")
- **Cause:** PlayRandomEffects (InteriorEffectsManager.cpp:104-125) rejects only `category > m_nCategories`; category <= 0 (a missing argument parses as 0) reads `m_pCategories[-1]` (or NULL - 0x?? with no categories); `cat.m_pObjects[i]->refcount` dereferences unresolved (NULL) CInstanceProp references; `idx[n++] = i` overflows the 30-entry stack array for a category with more than 30 objects.
- **Trigger:** an interior state-machine graph with "PlayRandomEffects" without arguments or with category 0/negative, a category whose object reference did not resolve, or more than 30 objects in a category. Stock: Library\GraphLight_Dial.dat uses "PlayRandomEffects 1,1" (valid).
- **Effect:** out-of-bounds read of a garbage category (wild m_pObjects pointer, CTD), NULL read, or stack overflow (CTD).
- **Fix:** reject `category < 1` with the same warning, skip NULL objects, and stop collecting at 30. Valid calls behave as now.
- **Test:** native unit test with category 0, with a NULL object entry, and with 40 objects.
- **Notes:** none.

<a id="col-59"></a>
### COL-59: FastParticleGenerator writes vertex index -1 when MaxParticles <= 0

- **Verdict:** confirmed (mods / bad data only)
- **Cause:** FastParticleGenerator::Update (Particles/FastParticleGenerator.cpp:501-591) reserves `m = MaxParticles > 0 ? MaxParticles : 1` vertices per description (m_nBase), but the ring arithmetic uses the raw value: `if (--first < 0) first = b->m_MaxParticles - 1;` and `if (--last < 0) last = b->m_MaxParticles - 1;`. With MaxParticles 0 that is -1, so the spawn writes `geo->vertices[m_nBase - 1]`, the colour array `_unk_0x64[m_nBase - 1]` and both texcoord sets at `m_nBase - 1` (and `m_nBase + numVertices - 1`); negative MaxParticles reach further back.
- **Trigger:** a particle description (.dat/.sim, e.g. in particles.dat) with MaxParticles 0 or negative. For the first description of a generator (m_nBase 0) the writes land before the start of the geometry arrays (heap corruption); for later ones they overwrite the previous description's last particle (a visual glitch). Stock values not checked exhaustively (no known stock case).
- **Effect:** heap corruption (16-32 bytes before the vertex/colour/texcoord blocks), later random CTD; or a stray particle.
- **Fix:** a description with MaxParticles <= 0 emits nothing (skip the spawn and the expiry loop for it); its reserved vertex stays unused. Descriptions with MaxParticles > 0 are unchanged.
- **Test:** native unit test of Update with a stub geometry and a description of MaxParticles 0, with guard bytes before the arrays.
- **Notes:** the entry's fix ("use the clamped size m for the ring") would make such a description draw one particle, which the original never drew in its own slot; skipping is closer to the data's intent. Either is A (the original path is corrupt).

<a id="col-65"></a>
### COL-65: CRadarView::AddContact lets the contact count pass 10

- **Verdict:** milder than the entry (the count reaches 11 and stops; the read stays inside the object)
- **Cause:** AddContact (RadarView.cpp:140-156): with 10 stored contacts and a nearer new one, the shift loop skips `m_Contacts[10]`, the new one is stored at i < 10, and `m_nContacts++` makes 11. The next call starts at `m_Contacts[m_nContacts - 1]` = m_Contacts[10], which is the following members {m_pSteps as a float, m_nMode}; a pointer read as a float is a tiny positive number, so `!(dist < that)` breaks at i = 11 and the call returns -1: the count never passes 11. Update (:224-226) reads that 11th entry once (distance ~1e-33, value ~0).
- **Trigger:** more than ten radar echoes in one update (a convoy in range), stock.
- **Effect:** none visible (at most a zero-height spike next to the tenth echo); no read leaves the object, no crash. The entry's "walk into an unmapped page" does not happen.
- **Fix:** in AddContact increment only while `m_nContacts < 10`. The scope looks the same.
- **Test:** native unit test: 12 AddContact calls with decreasing distance; m_nContacts must stay 10.
- **Notes:** reclassified from B (see GAMEPLAY_FIXES).

<a id="col-66"></a>
### COL-66: ParticleGenerator destructor reads the bitmap list for object-particle reports

- **Verdict:** confirmed (needs Report set in the data)
- **Cause:** ~ParticleGenerator (Particles/ParticleGenerator.cpp:493-504), object-particle loop: `if (m_bInit && m_pObjectParticles[i].m_Report) sprintf(report, "Generator:%s, Particle:%s, MaxParticles:%d", obj->name, m_pBitmapParticles[i].m_Name, m_pBitmapParticles[i].m_nMaxUsed);` indexes the bitmap array with the object index: past its end when there are more object than bitmap descriptions, NULL when there are none; m_Name (16 bytes) need not be terminated; `report[256]` also takes obj->name unbounded.
- **Trigger:** a generator whose object-particle description has Report set (a modder's debug flag) and fewer bitmap descriptions than object descriptions; or a very long object name with Report. Stock: Report is believed to be off.
- **Effect:** out-of-bounds or NULL read in the destructor (CTD when the generator dies); a stack overflow for a long name.
- **Fix:** use `m_pObjectParticles[i]` (its own name and m_nMaxUsed) and _snprintf with sizeof(report) and `%.16s` for the names. The report text then names the right description.
- **Test:** native unit test: destroy a generator with 1 object description (Report = 1) and 0 bitmap descriptions.
- **Notes:** the report string is built but only the last one is written (as the source comment says); unchanged.

<a id="col-99"></a>
### COL-99: Dial value table index and zero ranges

- **Verdict:** confirmed (mods only)
- **Cause:** Dial setup (SH3Controllers/Dial.cpp:66/70) uses `g_pDialValues + m_nType` with m_nType ("Type") not bounded against the table the game hands over (SetValues, :46); CDial::GetValue / SetAngle (:112, :132) divide by `m_valMax - m_valMin` and `m_max - m_min` without a zero test.
- **Trigger:** a modded dial with a Type beyond the game's value table (or negative), or equal min/max values.
- **Effect:** a read outside the value table (wrong reading, or a CTD for a far index); NaN needle angles and a NaN value sent with the dial command.
- **Fix:** clamp/ignore an out-of-range Type (dial inactive) given the table size from sh3.exe; for an empty range return the minimum (needle at its min angle) instead of dividing. Valid dials unchanged.
- **Test:** native unit test of GetValue/SetAngle with equal ranges, Setup with Type = 1000.
- **Notes:** the table size is defined by the caller of SetValues in sh3.exe; look it up when writing the fix.

<a id="mis-03"></a>
### MIS-03: RndGroup CommandEntry is used as an index without a bound

- **Verdict:** confirmed
- **Cause:** CRandomUnitGroup::Load (RandomUnits.cpp:348) reads `m_nCommandEntry = GetPrivateProfileInt(sec, "CommandEntry", 0)` and never compares it with the number of [RndGroup n.RndUnit m] sections loaded afterwards. CMission::CreateRndGroupInst uses `rg->m_units[rg->m_nCommandEntry]` (Mission.cpp:1110; TVector::operator[] is unchecked), as do CMissionGenerator::PickTargetGroup and CMisUnitsConfig::ReportRandomGroup (`group->m_ppDefs[group->m_nLeaderDef]`, CampaignRadioMessages.cpp:537, the same field in an sh3.exe view).
- **Trigger:** mod/hand-edited mission with CommandEntry < 0 or >= RndUnit count. Stock: all in range. Low likelihood.
- **Effect:** a heap word outside the vector is used as a CRandomUnit* and dereferenced (AddUnitsToGroupFromRandomEntry reads m_nCount etc.) = CTD, or a garbage leader, at instantiation / radio report / quick-mission generation.
- **Fix:** at the end of CRandomUnitGroup::Load, after the RndUnit loop: `if (m_nCommandEntry < 0 || m_nCommandEntry >= m_units.size()) m_nCommandEntry = 0;` (an empty unit list is already rejected by CreateRndGroupInst's `!rg->m_units.size()` test; ReportRandomGroup and PickTargetGroup must then test size() too).
- **Test:** native unit test of Load with a crafted ini; emucheck on CreateRndGroupInst with CommandEntry 5 and one RndUnit.
- **Notes:** none.

<a id="mis-12"></a>
### MIS-12: Negative NextWP from a file indexes before the waypoint array

- **Verdict:** confirmed
- **Cause:** CWaypointList::Load (MissionObjects.cpp:1346) stores `m_nCurWaypoint = GetPrivateProfileInt(sec, "NextWP", 0)` unbounded. TVector::size() is signed `long` (lib/include/TVector.h:50), so the engine's guard `m_nCurWaypoint >= m_waypoints.size()` (MissionEngine.cpp:213/305) is false for -1 and `m_waypoints[-1]` (the heap word before the buffer) is used as a CWaypoint*.
- **Trigger:** hand-edited mission/campaign file with `NextWP` < 0. Stock: none. Low likelihood.
- **Effect:** wild CWaypoint* dereference at the first Evolve = CTD (or garbage course).
- **Fix:** in CWaypointList::Load, `if (m_nCurWaypoint < 0) m_nCurWaypoint = 0;` (values >= size are already handled as "no waypoint left").
- **Test:** native unit test of the clamped Load / emucheck on EvolveUnit with m_nCurWaypoint = -1.
- **Notes:** MissionGenerator.cpp also reads m_nCurWaypoint (PickTargetGroup); the load-time clamp covers it.

<a id="mis-13"></a>
### MIS-13: Cargo texture key "K" indexes the cargo list with CargoExt = -1

- **Verdict:** confirmed
- **Cause:** CMisUnitsConfig::GetUnitTexture (MisUnitsConfig.cpp:141-148), for a "K..." key on a unit of type 100..104: `int flotilla = unit->m_n64; if (flotilla < sd->m_nFlotillas) { f = sd->m_ppFlotillas[flotilla]; ... }`. m_n64 is CUnit::CargoExt (Units.cpp:192, default -1; RandomUnits.cpp:128 likewise) and the list is CSimData::m_cargo (CargoDef.cfg entries). Only the upper bound is tested (signed compare), so -1 reads `m_data[-1]`, the 4 bytes of the malloc heap header in front of the vector buffer (EngAlloc is plain malloc, Kernel/Object.cpp:16), and uses them as a CEquipment* (`f->m_nIndex` at +0x18, `f->m_pszTexture` at +8).
- **Trigger:** CGameSim::PlaceEquipment (game/scene.cpp:136/204) calls it for every `cfg#K..` node/material of a unit model when the unit spawns. Stock: only type 102 cargo ships have cfg#K nodes (NKC3, NKLS_, NKSQ_, NKSs_, NLL_, NVV); the 744 stock merchants with CargoExt=-1 are all types 101/103/104, and every stock type 102 entry has CargoExt >= 0, so stock data does not reach it. A mod type 102 unit/RndUnit without CargoExt (or a mod model with K nodes on another merchant type) does.
- **Effect:** heap header word dereferenced as a pointer: access violation = CTD at spawn in most cases, otherwise a garbage texture name / index.
- **Fix:** `if (flotilla >= 0 && flotilla < sd->m_nFlotillas)`; for a negative value return 0 as for an out-of-range one (PlaceEquipment then logs "Equipment ... not found" and drops the node, the same path as CargoExt >= count).
- **Test:** emucheck on GetUnitTexture (0x4b9260) with a stub unit (type 102, m_n64 = -1) and a stub SSimData; native unit test.
- **Notes:** the field names in MisUnitsConfig.h (m_ppFlotillas / m_nFlotillas, SFlotillaSkin) are ours and misleading: it is the cargo list.

<a id="mis-14"></a>
### MIS-14: Side values outside 0..2 write past 3-element arrays

- **Verdict:** confirmed
- **Cause:** CUnit::Load reads `m_nSide = GetPrivateProfileInt(sec, "Side", 0)` (Units.cpp:190) and UpdateSides copies DefSide.cfg values, both without a range check. CDestroyedUnits::Add (MisUnitsDestroyed.cpp:14 and :62) does `m_nTonnage[category] += ...; m_nUnits[category]++;` with category = the victim's side (RegisterKill, MisUnits.cpp:572/578); m_nUnits[3] is the last member of the 0x20-byte object, so side 3 increments the next object's first word (m_destroyed is followed by m_playerDestroyed[0], whose first word is its vftable pointer). UpdateAirStrikes (MisFight.cpp:125/147/164/201/213/225) indexes the stack arrays `nearestSub[u->m_nSide]`, `sideCount[u->m_nSide]`, `sideShare[base->m_nSide]`.
- **Trigger:** a mission/campaign unit with `Side=` other than 0/1/2, or a DefSide.cfg entry with such a side. Stock: all Side values are 0..2 (missions and DefSide.cfg). Mods/hand edits only.
- **Effect:** a kill of such a unit corrupts the following CDestroyedUnits' vptr (or count/tonnage of the next field for other values), giving a CTD at the next virtual call (e.g. Clear/destructor); in an air session, a write to neighbouring stack slots (other locals of UpdateAirStrikes), with garbage odds or a crash.
- **Fix:** clamp at the index sites: `if ((unsigned)side > 2) side = 0;` (or skip the tally) in both CDestroyedUnits::Add and for the three air-strike arrays (skip such units/bases). Valid sides are untouched.
- **Test:** native unit test of CDestroyedUnits::Add with category 3 (guard object after it); emucheck on Add (0x4c8200).
- **Notes:** a negative side writes before the arrays (m_nCount / tonnage fields), same fix.

<a id="mis-32"></a>
### MIS-32: Air strike crew modifier indexed by an unbounded crew rating

- **Verdict:** confirmed
- **Cause:** UpdateAirStrikes (MisFight.cpp:171) reads `float crew = (&g_AirStrike.m_fPoorAirbase)[base->m_nCrewRating];` treating the five modifiers Poor..Elite as an array; m_nCrewRating is `CrewRating` from the mission (Units.cpp:206, default 2) with no clamp. The same value is passed on to the strike's aircraft (CreateAirStrike :302).
- **Trigger:** an air base unit with CrewRating outside 0..4. Stock: all 0..4. Mods/hand edits only.
- **Effect:** the following members of g_AirStrike (night modifier, probabilities, ...) or memory before it are used as the crew modifier: wildly wrong strike odds and plane counts (bounded by the squadron size). No crash for small out-of-range values; a huge value could read unmapped memory (CTD).
- **Fix:** `int r = base->m_nCrewRating; if (r < 0) r = 0; if (r > 4) r = 4;` before the lookup.
- **Test:** emucheck on UpdateAirStrikes is heavy; native unit test of the clamped lookup.
- **Notes:** none.

<a id="mis-39"></a>
### MIS-39: Graph loader: the state index of TAG_STATENAME is not bounds-checked

- **Verdict:** confirmed
- **Cause:** CStateMachineClass::Load (StateMachine.cpp:724-731), case TAG_STATENAME: `s->Read(&n, 4); s->ReadString(name, 260); m_states[n]->SetName(name);` with no test of n, unlike SetInitialState / AddTransition / SetStateData. An n outside [0, m_states.size()) (or this chunk before TAG_STATES, when the vector is empty) yields a garbage CState* and a virtual call through it. No Read result is tested: on a truncated file `n` stays uninitialised.
- **Trigger:** a malformed, truncated or hand-made graph blob in a .dat/.grf (mods). Stock: the 22 stock graphs parse cleanly.
- **Effect:** wild virtual call = CTD in StateMachine.dll while the scene's graphs load.
- **Fix:** `if (n >= 0 && n < (int)m_states.size()) m_states[n]->SetName(name);` and stop the loop when any `Read(&x, 4)` returns less than 4 (initialise the ints to -1).
- **Test:** native unit test / emucheck on Load (0x10002030) with a crafted blob (TAG_STATENAME index 5, no states; and a blob cut after a tag).
- **Notes:** related MIS-41 (strings), MIS-51 (state count).

<a id="mis-40"></a>
### MIS-40: AddAction does not check for a negative state or transition (OOB read, then a heap write through a garbage pointer)

- **Verdict:** confirmed
- **Cause:** CStateMachineClass::AddAction (StateMachine.cpp:1036-1057) guards only `state >= (int)m_states.size()` and `transition >= (int)s->m_transitions.size()`; negative values pass, `m_states[state]` / `s->m_transitions[transition]` read heap words before the vectors, and `tr->m_actions.push_back(call)` then writes through the garbage CTransition*. SetTransitionTarget (:659-673) has the same missing `transition < 0` test.
- **Trigger:** a TAG_ACTION chunk (0x7e03767b) with a negative state or transition index in a corrupt/mod graph. SetTransitionTarget has no caller (latent).
- **Effect:** CTD, or silent heap corruption that crashes later elsewhere.
- **Fix:** add `state < 0 ||` and `transition < 0 ||` to the guards (both functions).
- **Test:** native unit test of AddAction(-1, 0, ...) and AddAction(0, -1, ...) on a class with one state and one transition.
- **Notes:** none.

<a id="mis-42"></a>
### MIS-42: CArgsParser::Assign: no limit on 40 parameters (overwrites m_nParams, then wild writes) and a 256-byte static buffer filled by strcpy

- **Verdict:** confirmed
- **Cause:** (a) CArgsParser::Assign (StateMachine.cpp:538-575) stores `m_apParams[m_nParams++] = p;` with no `m_nParams < 40` test. The class has no vtable (m_apParams[40] at +0, m_nParams at +0xA0), so the 41st word is written over m_nParams; the original code (StateMachine.dll 0x100014b8: `mov [ecx+edx*4], eax; inc dword [ecx+0xa0]`) stores first and then increments, so m_nParams becomes pointer+1 and the 42nd word is written at `this + 4*(pointer+1)`, a wild write. (b) `strcpy(s_argsBuffer, args)` into `static char s_argsBuffer[256]` overruns the following .bss for argument strings of 256+ characters (Load accepts up to 260, more via MIS-41).
- **Trigger:** an action/condition argument string with more than 40 words (only ~82 characters, "a b c ...") or 256+ characters, in a graph whose action parses its arguments with CArgsParser (StateMachineCtl VarActions, sh3.exe InteriorActions, SoundSM, AI actions). Stock: at most 2 words, 57 characters. Mods only.
- **Effect:** (a) access violation or heap corruption the first time that transition is tried; (b) corruption of the static data after s_argsBuffer.
- **Fix:** `if (m_nParams == 40) break;` before storing a 41st word; `strncpy(s_argsBuffer, args, 255); s_argsBuffer[255] = 0;`. Strings within the limits parse identically.
- **Test:** native unit test / emucheck on Assign (0x10001450) with 45 words and with a 300-character string.
- **Notes:** none.

<a id="mis-50"></a>
### MIS-50: Key codes from data index sInput::keys[256] without a bound

- **Verdict:** confirmed
- **Cause:** CFakeCond::IsActive (FakeActionCtl.cpp:31-35) and StateMachineWrapper::Action (StateMachineWrapper.cpp:268) read `sInput::Input->keys[m_nKey]` / `prevKeys[m_nKey]` (float[256] each) with m_nKey / m_nDebugKey taken from the "Key" / "ShowDebug" object properties, no 0..255 test.
- **Trigger:** a mod .dat/.sim with a bad key code on a StateMachineCtl (ShowDebug) or FakeActionCtl (Key); also MIS-44 can overwrite m_nDebugKey. Stock: FakeActionCtl is unused; stock ShowDebug values were not found to be out of range.
- **Effect:** an out-of-bounds read every frame: values 256..511 read the wrong array (spurious key edges, the debug overlay toggling), larger or negative values can leave mapped memory = CTD.
- **Fix:** `(unsigned)k < 256 ? test : false` at both sites.
- **Test:** native unit test with key 100000 (guarded input struct).
- **Notes:** none.

<a id="mis-76"></a>
### MIS-76: GetTube/SelectTube can index m_pTubes[-1] when no selected bit is inside the tube count

- **Verdict:** confirmed
- **Cause:** CTDC::SetTubeMask (MisTDC.cpp:553-574) only sets/clears bits below GetTubeCount(), so a mask whose bits are all at or above the count leaves no selected tube inside the count; GetNextTube(-1) then returns -1. SelectTube (:543-548) guards `t == -1` for the fire angle but then reads `m_pTubes->m_pTubes[t].m_pTorpedo` at line 548, and GetTube/GetTorpedo (:119-130) index `m_pTubes[t]` after GetNextTube(-1) without a test.
- **Trigger:** SelectSalvo with salvo data (m_nTubeData) whose mask has no bit below the boat's tube count. The masks are rebuilt with the TDC in CSubTargeting::Init for the current boat, so this needs inconsistent salvo data; very unlikely.
- **Effect:** reads one STube before the tube array: garbage torpedo pointer -> CTD or a wrong torpedo readout.
- **Fix:** in SetTubeMask, keep the previous m_nSelected (or return 0) when no bit below the count is in the mask; in SelectTube/GetTube/GetTorpedo return early / 0 when t == -1.
- **Test:** native unit test of SetTubeMask(1 << 10) on a 4-tube TDC followed by SelectTube.
- **Notes:** none.

<a id="mp-15"></a>
### MP-15: CIDManager::FindObject (and GetNumIDs/GetMaxID) index the tables with unchecked world and id

- **Verdict:** confirmed
- **Cause:** MessageNet/IDManager.cpp:203-205 `if (id.IsNil()) return 0; return (*m_tables[id.machine])[id.id].obj;` has no `id.machine < m_tables.size()` and no `id.id < m_tables[machine]->size()` test (GetNextID and SetObject have them). GetMaxID (:211-213) and GetNumIDs (:235-237) map world 0xFF to m_crtWorld, which is 0xFF after an invalid SetCrtWorld (:121-122), so they index m_tables[255] / m_worlds[255]. CMessenger::Update (Message.cpp:731-747) calls FindObject with `id.id` and (kind 0xC) `id.machine` read from the packet, or with the packet's first byte as the machine (kind 4).
- **Trigger:** a damaged `.sav`/`.isf` chunk during a load (an id above the table size, or a machine byte >= the world count), or a network packet in MP; also FileTransfer's peer-supplied m_Owner (MP-112). Not reachable from well-formed data.
- **Effect:** a wild read past the std::vector storage, then a `GetInterface` virtual call on garbage: CTD.
- **Fix:** `if (id.IsNil() || id.machine >= m_tables.size() || id.id >= m_tables[id.machine]->size()) return 0;`, and in GetMaxID/GetNumIDs return 0xFFFF/0 for an invalid world. Valid ids behave as now.
- **Test:** native unit test on the rebuilt CIDManager (FindObject({0x2000, 0}), ({0, 9})); a crafted `.sav` chunk addressing id 0xF000.
- **Notes:** Run/Load's walks use GetNextID, which is bounded.

<a id="mp-17"></a>
### MP-17: CMessenger::Send indexes m_streams with an unchecked destination machine

- **Verdict:** confirmed (low likelihood)
- **Cause:** MessageNet/Message.cpp:509-518: `known = Get_ToMacID() < m_numMachines` only stops the broadcast class 3. For the other classes `dest = msg->Get_To().machine` is used as it is unless it is 0xFF, and `m_streams[dest + (!reliable ? m_numMachines : 0)]` indexes a heap array of 2 * m_numMachines pointers (Reset, :886-895).
- **Trigger:** a remote-class message whose target id carries a machine >= the world count, e.g. an id read from a damaged save or packet and copied into a reply, or an uninitialised SIDNet machine in a message class. In SP the recorder is the transport, so Send runs every frame. No stock case found.
- **Effect:** a wild CNetStream* is dereferenced (Begin/Serialize): CTD.
- **Fix:** `if (dest >= m_numMachines) return;` (drop the message; 0xFF keeps the current mapping).
- **Test:** native unit test of the rebuilt Send with a message to machine 20.
- **Notes:** none.

<a id="mp-102"></a>
### MP-102: The player count of the start-of-game message is not bounded (stack and object overflow)

- **Verdict:** confirmed
- **Cause:** Client.cpp:1105-1112 `for (i = 0; i < m_nPlayers; i++) m_Players[i].Serialize(s);`, where m_nPlayers is a 16-bit wire value and `m_Players[8]` sits in the stack local SStartInfo. OnStartGame only checks `size > 0x400`. A serialised player takes at least 16 bytes, so about 60 entries fit: up to ~1.7 KB written past the 8-entry array, over the frame and the return address (no /GS). The deserialise error check only comes afterwards. Then `m_nPlayers = info.m_nPlayers;` and the copy loop `m_Players[k++]` write the CClient array (8 entries at +0xCC) up to index n-1, or index n when the local id is absent. Index 8 overlaps m_nPlayers / m_Session.
- **Trigger:** MP: a damaged or malicious 0x65 message from a peer acting as host. A real SH3 host sends only its own <= 8 players.
- **Effect:** stack smash (CTD, or code execution by a LAN peer); CClient corruption.
- **Fix:** in Serialize, fail (set s->error) when `m_nPlayers > 8`. In OnStartGame, reject it and bound k to 8.
- **Test:** native unit test of the rebuilt SStartInfo::Serialize with m_nPlayers = 9 and 60; emucheck on 0x10002350.
- **Notes:** fix together with MP-103.

<a id="mp-104"></a>
### MP-104: OnDeleteBarrier clears m_Barriers[id] with an unchecked or uninitialised id

- **Verdict:** confirmed
- **Cause:** Client.cpp:1288-1299: on the read-failure path `Trace(...); m_Barriers[id].Clear(); return;` runs before the `id >= CLIENT_BARRIERS` test, with `id` uninitialised (the first read failed) or any 32-bit value (the second read failed).
- **Trigger:** MP: a short or damaged 0x67 message from a peer.
- **Effect:** memory corruption: Clear writes 1+1+4+4 bytes (m_bSet, m_bTimed, m_nTime, m_nSources) at `this + 0x44 + id * 0x2c`, an arbitrary heap (or wild) address. CTD or silent corruption.
- **Fix:** on the failure path, only Trace and return (no Clear). Keep the range test for the success path.
- **Test:** native unit test with a 2-byte 0x67 body.
- **Notes:** the audit's "0x2c zero bytes" overstates the size of the write.

<a id="mp-105"></a>
### MP-105: OnReceive_PlayerPing stores through m_Players[-1] for an unknown id

- **Verdict:** confirmed (harmless in practice)
- **Cause:** Client.cpp:828-831 `if (i < 0) Trace(...); m_Players[i].m_nPing = ping;` has no return. m_Players[-1] plus the ping offset is CClient+0xC0 = m_Barriers[2].m_Sources[7].
- **Trigger:** MP: a ping report for a player who already left (a normal race).
- **Effect:** overwrites barrier 2's 8th source id. That entry is only read when barrier 2 has 8 sources (an 8-player game at the third barrier); at worst a wrong duplicate test there.
- **Fix:** `return;` after the Trace.
- **Test:** native unit test.
- **Notes:** none.

<a id="mp-109"></a>
### MP-109: BuildPath walks before the start of the name when it has no '.'

- **Verdict:** confirmed
- **Cause:** FileTransfer.cpp:70-73 `while (name[len] != '.') len--;` (`unsigned int len`) has no lower bound. For a name without a dot, the scan reads backwards before `name` until it meets some '.' byte, len wraps to a huge value, and `strncpy(p, name, len)` overflows the static s_Path[0x500]. The caller does not test the NULL returns (:60-68): `strcpy(m_Path, BuildPath(...))` (:484).
- **Trigger:** MP: a per-player file message (m_bPerPlayer) from a peer with an extensionless or empty name. Stock senders always send "PlayerSettings.cfg".
- **Effect:** overwrite of static data (s_Path and beyond, up to a fault), or strcpy from NULL: CTD.
- **Fix:** stop at len == 0 (with no dot, append the slot number at the end), and test the result before the strcpy (skip the file when it is NULL).
- **Test:** native unit test BuildPath("abc", 0, 1).
- **Notes:** the audit's open question (whether ordinary data packets take the first-packet path) stays open. Later packets are addressed to the registered message id, so most likely they do not.

<a id="mp-111"></a>
### MP-111: OnFile/SetStatus index the per-file slot vector with an unchecked machine number

- **Verdict:** confirmed
- **Cause:** FileTransfer.cpp:436-446 `unsigned int slot = msg->m_ID.machine; ... (*e)[slot]` and SetStatus (:415-421) `(*it->second)[slot] = state`, with slot = m_From.machine or m_ID.machine, are never compared with `e->size()` (the player count when the vector was built). OnReceive registers the message with `SetCrtWorld(m_From.machine)`. An invalid world gives the nil id {0xFFFF, 0xFF}, so slot 255.
- **Trigger:** MP: a packet whose machine byte is >= the player count, or a player slot beyond the count when the vector was built with fewer players.
- **Effect:** a 4-byte heap write past the vector (value 2 or 4): heap corruption.
- **Fix:** `if (slot >= e->size()) return 3;` in OnFile, and the same test in SetStatus.
- **Test:** native unit test.
- **Notes:** none.

<a id="mp-116"></a>
### MP-116: OnSetBarrier: m_Sources[8] has no bound on m_nSources

- **Verdict:** worse than the entry (rare trigger)
- **Cause:** Client.cpp:1281-1282 `m_Barriers[id].m_Sources[m_Barriers[id].m_nSources] = from; m_nSources++;` follows only a duplicate test. The 9th distinct sender writes m_Sources[8], which is m_nSources itself (+0x28). m_nSources then becomes `from + 1` (a 16-bit player id), so the next store goes to m_Sources[from + 1], up to ~256 KB past the barrier, inside or beyond the heap CClient.
- **Trigger:** MP, rare: a 0x66 message from more than 8 distinct ids within one barrier. That takes forged ids, or a sender whose id PlayerLeft had already removed (ids are removed from the sources only while m_bSet is set).
- **Effect:** heap corruption at a peer-chosen offset; an early barrier release (m_nSources >= m_nPlayers).
- **Fix:** ignore `from` when it is not in m_Players (FindIndex < 0) or when m_nSources >= 8.
- **Test:** native unit test with 9 senders.
- **Notes:** none.

<a id="mp-202"></a>
### MP-202: Off-by-one bounds in the server's player table and result list (latent)

- **Verdict:** confirmed (latent)
- **Cause:** GSRegistry.cpp:301-305 `if (m_nCount > 8) return 0; m_Players[m_nCount] = p;` writes m_Players[8] when the count is 8 (the member after the 8-pointer array: the audit's CGameServer+0x187C lock flags). GameServer.cpp:49 `Get(int i) { return i >= 0 && i <= m_nCount ? ...` allows i == count.
- **Trigger:** a 9th player in the table. GameServer::Accept (:368-377) first rejects on m_nConnections >= m_nMaxConnections, so this needs the connection count and the table count to drift apart.
- **Effect:** the following member (lock state) is overwritten; Get reads the item after the last.
- **Fix:** `>= 8` in Add, `< m_nCount` in Get.
- **Test:** native unit test.
- **Notes:** none.

<a id="gc-09"></a>
### GC-09: FindSkyTextures / FindSkyEntries can return hi = 13 (one past the 13-entry Sky table)

- **Verdict:** confirmed (mods only)
- **Cause:** EnvSim/SEnvMgr.cpp:1161-1189: when no entry 1..12 has `m_fSunAltitudeAngle * ENV_DEG < alt`, the loop ends with i = 12 and `*hi = i + 1 = 13` (FindSkyTextures' `while (*hi < 12 ...)` does not pull it back). Then `m_sky[13]` (the member after `EnvSkyParams m_sky[13]`) is read for the blend and for the sun size (:1432-1434), and Sky::SetBlend (Sky.cpp:81-86) reads `m_aTiles[13]`, which is m_pTexture (a pointer) used as a tile index. Equal adjacent angles make `a - sky[hi]...` 0, so t is inf or NaN.
- **Trigger:** a Sky table (scene.dat / SkyColors) whose last entry is above the lowest sun altitude reached (it should be -90 degrees), or duplicate angles. With stock data the night sky shows no garbage, so the stock table is presumably fine (the values were not decoded).
- **Effect:** garbage sky tile offsets (the sky drawn from a random part of the atlas), a garbage sun size, NaN blends. Reads stay inside the objects; no crash expected (the tile index is only used in `%` and `/` with a positive perRow).
- **Fix:** clamp `*hi` to 12 and `*lo` to <= *hi; when the denominator is 0, use t = 0. Identical for tables that end at -90 degrees.
- **Test:** native unit test of both functions with a table whose angles all lie above the altitude.
- **Notes:** related GC-10 (the same tile values are used there).

<a id="sim-01"></a>
### SIM-01: _SimMan collects scene lights into m_aLights[50] without a bound

- **Verdict:** confirmed
- **Cause:** `_SimMan::Message(SIMMSG_LIGHT)` (SH3Sim/Sim.cpp:476) stores every light that is neither class 0xD nor 0xE with `m_aLights[m_nLights++].Set(light)`; nothing tests `m_nLights < 50` (Sim/Sim.h:223-224). Update (Sim.cpp:419) resets the count to 2 and re-sweeps the whole world hierarchy each time `sCamera::dLightState` changes, so the count is the number of light objects in the world, not of active ones.
- **Trigger:** a world with more than 48 non-ambient, non-sun lights at a light-state change (large night convoy with searchlights, star shells, fires, mod light sources). Rare in stock, plausible with mods; the light count of a real scene was not measured.
- **Effect:** slot 50 lies on m_fLight/m_fDB0/m_fDB4/m_fWaves (+0xDAC..); CSimLink::Set first calls Remove() on that "link" and so follows float bits as list pointers (AV or a wild write), then links it into the light's subObjects list, so the light's list points into _SimMan's tail / the next heap block. Delayed CTD or heap corruption. The readers (AIFight.cpp:873, SimUnit.cpp:457, Update :425) then also walk past the array.
- **Fix:** `if (m_nLights < 50) m_aLights[m_nLights++].Set(light);` (drop extra lights). Identical in every scene with <= 48 such lights.
- **Test:** emucheck harness on 0x10001db0 with a fake _SimMan block and 60 fake class-0xB lights; check that nothing past +0xDAC changes.
- **Notes:** none.

<a id="sim-09"></a>
### SIM-09: obj_Extensible / obj_Snorkel register at sub+0x4A0 + type*4 with the data's type unbounded

- **Verdict:** confirmed
- **Cause:** `m_ppSelf = (CSimAttached **)((char *)sub + 0x4A0 + m_nType * 4); *m_ppSelf = this;` (SH3Sim/Extensible.cpp:184 and :265). m_nType is the raw "type" enum property (6 values, Extensible.cpp:151) copied from the .sim file; nothing tests 0..5, and the `if (m_ppSelf)` test is always true.
- **Trigger:** mod / hand-edited .sim data with a mast type outside 0..5 (the editor offers only the 6 enum values; stock data presumably in range). Rare.
- **Effect:** type 6 writes the part pointer over unit_Submarine::m_f4B8 (the noise term), 7 over m_b4BC, larger/negative values write past the 0x4C0-byte object (heap corruption); the destructor later zeroes the same wrong address.
- **Fix:** `if ((unsigned)m_nType > 5) return 1;` after the FindController test in both Inits. In-range types are unaffected.
- **Test:** emucheck on 0x1002e960 with m_nType = 6 and a fake 0x4C0-byte submarine; check +0x4B8 is untouched and Init returns 1.
- **Notes:** none.

<a id="sim-10"></a>
### SIM-10: obj_Sensor registers at m_apSensors[Type] with the data's type unbounded

- **Verdict:** confirmed
- **Cause:** `a->m_apSensors[m_nType] = this;` (SH3Sim/Sensor.cpp:82-84) with m_nType the raw "Type" enum (LOOKOUT, RADAR, HYDROPHONE, SONAR; Sensor.cpp:52); the 4-slot table has no bound test. Detect indexes g_SimDetection[s->m_nType] / m_afRate[s->m_nType] (AIFight.cpp:349/364) with the same value.
- **Trigger:** mod / hand-edited .sim with Type >= 4 or negative. Stock data presumably in range (not scanned).
- **Effect:** Type 4 overwrites the next armament field (per the audit, the rudder part pointer read every sub-step by SAirWing::Act and EngFree'd by the root destructor): garbage forces, then a crash or a bad free; larger values corrupt the heap.
- **Fix:** `if ((unsigned)m_nType > 3) return 1;` at the top of obj_Sensor::Init (after CSimAttached::Init). In-range sensors are unaffected.
- **Test:** emucheck on 0x1002ff40 with Type = 4 and a fake SSimArmament; check +0x2D4 unchanged.
- **Notes:** I did not re-check which member sits at +0x2D4; the overwrite itself is certain.

<a id="sim-11"></a>
### SIM-11: unit_Submarine assumes two propellers (SetEngines writes m_pRecs[1], Vent reads it)

- **Verdict:** confirmed
- **Cause:** SetEngines (SH3Sim/Submarine.cpp:605) does `m_pRecs[1].m_n0 = m_pRecs[0].m_n0;` and Vent (:847-848) reads `m_pRecs[1].m_pOwner` / `.m_n8`, while m_pRecs is an EngAlloc of `m_nRecs * 0x20` bytes (Ship.cpp:115-118). vf35 (:943/:949) reads `m_pRecs->m_pOwner`, which is NULL with m_nRecs = 0.
- **Trigger:** a submarine with one propeller record (mod boats, e.g. a single-screw Type XXIII) on every diesel/electric switch (surface/dive); with no records, the first sub-step. Stock: all stock boats (II A/D, VII B/C, IX B/C/D2, XXI) are twin-screw, so unreachable in stock.
- **Effect:** one record: 4-byte write past the heap block on every engine switch (heap corruption, later CTD) and a garbage blow rate in Vent. Zero records: NULL read, CTD.
- **Fix:** SetEngines `if (m_nRecs > 1) m_pRecs[1].m_n0 = m_pRecs[0].m_n0;`; Vent sums records `i < min(m_nRecs, 2)`; vf35 skips the engine switch when `m_nRecs == 0`. Identical for two-screw boats.
- **Test:** emucheck on 0x10009d70 with m_nRecs = 1 and a 0x20-byte block followed by a canary.
- **Notes:** the vf40 half is KNOWN (P8.md).

<a id="sim-12"></a>
### SIM-12: obj_Funnel binds its smoke to m_p8[-1] or to a NULL array for a ship without propellers

- **Verdict:** confirmed
- **Cause:** `int n = *(int *)(ship + 0x324) - 1; if (i < 0) i = 0; else if (i > n) i = n;` (SH3Sim/Funnel.cpp:165-172) gives i = -1 when m_nRecs = 0, and SShip300::Init allocates m_p8 only `if (ship->m_nRecs)` (Ship.cpp:210), so the emitter value pointer `*(char **)(ship + 0x308) + i * 4` is (char *)-4.
- **Trigger:** a ship model with a funnel and no "Propellers" entries (mods, static harbour hulks). Stock not verified; presumably every stock funnel ship has propellers.
- **Effect:** the smoke controller dereferences that pointer every frame: CTD once the smoke runs.
- **Fix:** `if (n < 0 || !*(char **)(ship + 0x308)) return 1;` before the Attach (no smoke binding). Ships with propellers are unaffected.
- **Test:** emucheck on 0x1002f980 with ship+0x324 = 0 and ship+0x308 = 0; check Attach is not called.
- **Notes:** none.

<a id="sim-106"></a>
### SIM-106: Torpedo room state reader trusts counts and indices from the stream

- **Verdict:** confirmed
- **Cause:** (a) `SimSerIntI(s, &k->m_n0); for (u = 0; u < k->m_n0; u++) ((amun_Torpedo **)k->m_p4)[u] = ...` (SubTorpedoSys.cpp:1183-1188, and the same for the reserves m_Pairs with m_p4 and m_p8, :1204-1214) overwrites the allocated place count with the stream's and writes into the existing blocks. (b) `k->m_n18 = u < 0 ? 0 : (int)&w->m_pTubes[u]` (:1191) with u unbounded; Reload later writes through it. (c) OnNetMessage (:1074-1093) indexes `m_pTubes[(signed char)m_b38]` unbounded, and for 0x979 vf34 leaves t->m_pTorpedo 0 for a type outside 0..10 or a missing prototype, after which `tp->m_vFC[0] = ...` writes through NULL.
- **Trigger:** loading an in-mission save after a mod changed the boat's torpedo storage places (saves depend on the data files), a damaged save, or (c) an MP peer with other data / a bad message. Plausible for mod users who change boat files mid-campaign.
- **Effect:** heap overflow of the place blocks (later random CTD), wild writes via m_n18, or a NULL write: CTD.
- **Fix:** read the count into a local, read min(count, allocated) entries into the block and skip the rest (still consuming them from the stream), keep the allocated count; bound u to `0..m_nTubes-1` (else 0); in OnNetMessage bound m_b38 and return if t->m_pTorpedo is 0 after vf34. Matching saves read exactly as now.
- **Test:** emucheck on 0x1002bae0 with a stream whose bank count exceeds the allocation (canary after the block); a crafted 0x979 message with m_b38 = 100.
- **Notes:** none.

<a id="sim-107"></a>
### SIM-107: Weapon net/state readers index arrays with values from the stream

- **Verdict:** confirmed
- **Cause:** receivers use stream values directly: CSimCannonNet::OnNetMessage passes the type byte and barrels 0..7 to Shoot, which does `muzzle = &m_pAmmo[barrel]` and `proto = m_n138[type * 2]` (Cannon.cpp:883-885, no test against m_nAmmo or 0..3); SerializeState reads m_n1A0/m_n1A4 (the barrel index used by Update/Shoot) unbounded (Cannon.cpp:1013-1014); CSimKGunNet::OnNetMessage `m_pRecs[(signed char)m_b38]` (KGun.cpp:343), KGun/DCRack SerializeState record indices. Senders: `m_Fire.m_b41 |= 1 << c->m_n1A4` and `m_Fire.m_Data + c->m_n1A4 * 12` (Cannon.cpp:932-934) with m_Data holding 8 entries, so a gun with more than 8 "Muzzles" writes past the message; CSimShipNet Refresh/Action put m_nRecs dwords into sShipCmdMsg::m_Data[8].
- **Trigger:** damaged save / MP peer with different unit data (receivers); mod guns with more than 8 muzzles or ships with more than 8 propeller records (senders; stock mounts have at most 4 barrels). Whether the senders run in single player depends on the net side existing there (CreateNet on SIMMSG_SETNET; not settled).
- **Effect:** shell prototype or muzzle taken from garbage (Clone through a wild pointer: CTD), heap writes past the message objects.
- **Fix:** receivers: clamp type to 0..3, ignore barrels `>= m_nAmmo`, bound record indices to `m_nRecs`; senders: skip barrels >= 8 / records > 8 in the message (or widen the message in a versioned format). Valid data is unaffected.
- **Test:** emucheck on 0x10029f00 / 0x1000dd10 with type 7 and a 1-muzzle gun; native test of the sender with m_n1A4 = 9 (canary after the message).
- **Notes:** none.

<a id="sim-110"></a>
### SIM-110: The ammunition slot table has no overflow handling (slot 1024 aliases the next global)

- **Verdict:** confirmed
- **Cause:** the CSimAmmo constructor (SH3Sim/Bold.cpp:42-52) leaves `m_nSlot == 1024` when no slot is free, and ~CSimAmmo (Sim/Amun.h:106-112) does `s_ap44988[m_nSlot] = 0` for roots, i.e. s_ap44988[1024], which in the original's .bss (0x10044988 + 0x1000) is s_p45988, the head of the AI commander list. GetSlot() = 1024 is also written into saves and resolved by Get44988(1024) on load.
- **Trigger:** more than 1024 live ammunition prototypes (root CSimAmmo instances: shells, charges, bombs, torpedoes) at once: very large missions / heavy mods. Not reached in stock play as far as known.
- **Effect:** destroying an unregistered prototype clears the commander list head (the AI stops seeing other commanders: no contact sharing, no formations) or a wrong object is treated as ammo on load (CTD).
- **Fix:** use a "no slot" value (e.g. -1 / 0xFFFFFFFF) when the table is full, test it in the destructor and in the CSimManNet writer (skip the block) and bound `slot < 1024` on read (SIM-105). Normal missions keep their slots.
- **Test:** native unit test: fill the table, create one more, destroy it; check s_ap44988[1024]'s neighbour unchanged.
- **Notes:** in our rebuild the neighbour of the array depends on our link order; the defect is the same.

<a id="sim-201"></a>
### SIM-201: The patrol/career tables grow, but m_nPatrols / m_nCareerSlots are never updated, and the careers reset loop uses the patrol count

- **Verdict:** confirmed
- **Cause:** when the record count read from the file is >= the in-memory size, ReInitCareerFile / ReInitPatrolsFile / Init reallocate all 111 tables with `size + 25` records and write `[INIT] Size = size + 25`, but never store the new size in m_nCareerSlots / m_nPatrols (gameinfo.cpp:2601-2620, 2656-2675, 3612-3626). The careers branch resets `for (int j = m_nPatrols; j < m_nPatrols + 25; j++) ResetCareerRecord(i, j)` (marked "sic") in arrays of `m_nCareerSlots + 25` SCareer (0x5d0 bytes) records. Init takes the sizes from `[INIT] Size` with default 0 when the file exists (gameinfo.cpp:438-452).
- **Trigger:** (a) a Careers.cfg that exists without (or with 0) `[INIT] Size` (damaged/truncated file): m_nCareerSlots = 0, the growth branch always runs (`0 >= 0`), and records 75..99 are reset in 25-record arrays: 25 x 0x5d0 bytes written past each of 111 heap blocks, on every start. (b) stock-reachable: a long career where Patrols.cfg already grew (Size 100) while Careers.cfg still has Size 75; the next careers growth writes records 100..124 into 100-record arrays. (c) more than 25 growths' worth of records in one session overruns, since the size never increases in memory.
- **Effect:** massive heap corruption of the career tables at startup or career load: CTD, or damaged career data written back to the files.
- **Fix:** after growing, set the member (`m_nCareerSlots += 25`, `m_nPatrols += 25`), grow to `max(count + 1, size + 25)`, reset `j = oldSize .. newSize - 1` of that same table, and treat a missing/zero Size as 75 (or as the stored count). Files with consistent sizes behave exactly as now.
- **Test:** crafted profile folders: Careers.cfg without [INIT] Size; Patrols Size 100 with Careers Size 75 and 75 career entries; run the Init/ReInit functions under an emucheck harness or a native test with a canary after each block.
- **Notes:** none.

<a id="sim-206"></a>
### SIM-206: LoadCareerList indexes names[-1], overflows names[100], and can recurse without end

- **Verdict:** confirmed
- **Cause:** in LoadCareerList (game/gameinfo.cpp:2686-2756) `last` starts at -1 and CountCareerFiles increments it only for a folder holding a Careers_0.cfg, but `strcpy(names[last], fd.name)` runs for every folder: a first folder without that file writes 50 bytes before `char names[100][50]`, later such folders overwrite the previous name, and more than 100 counted folders overflow the array. The cleanup runs only above 110, deletes only folders without Careers.cfg (HasCareersFile, a different test) and then calls LoadCareerList again without checking whether anything was deleted. Also `getcwd(cwd, 260)` into `char cwd[256]`.
- **Trigger:** stock-reachable: ReInitPatrolsFile/ReInitCareerFile (gameinfo.cpp:2584-2591, 2648-2653) mkdir the current player's folder before any career exists, so a player name that never started a career (no Careers_0.cfg) has a folder; if it sorts first in the listing, names[-1] is written at every start. Over 100 / 110 career folders: rare.
- **Effect:** stack corruption of the neighbouring locals (per the audit: dir / cwd, which is used for the chdir back), wrong names re-initialised under the wrong career index (other players' tables read into the wrong m_careers slot); >110 folders with Careers.cfg: endless recursion, stack overflow CTD.
- **Fix:** keep a separate folder index, store a name only when the folder was counted (index == last after the call), bound it to 100 (and g_nbCareer to 110 for m_careers[111]), use the same file test for counting and deleting, and stop the recursion when no folder was deleted. With <= 100 valid folders and no uncounted ones the result is unchanged.
- **Test:** crafted Careers directory in a test user path: "AAA" without Careers_0.cfg plus two real careers; native test harness on the function with a canary around names.
- **Notes:** whether a 50-byte write at names[-1] hits `dir` or `cwd` depends on the frame layout of 0x4f0920 (not re-checked).

<a id="sim-210"></a>
### SIM-210: Counts read from data files (mods) are not bounded against the fixed CGameInfo tables

- **Verdict:** confirmed (mod data only)
- **Cause:** every count read in CGameInfo::Init / LoadAces / LoadMessageTemplates is used as a loop bound over a fixed table without a test, e.g. Flotilla.cfg `m_nbFlotilla`, `m_nbBases`, `m_nbDate`, `m_iNbName`, `m_nbUboats` (gameinfo.cpp:3938-4019), and the year row `int y = m_flotillas[k].m_date[cnt] - 1939;` used as `m_flotillasByYear[y]` for starting dates, with the slot search `for (i = 0; i < 10; i++) if (...== -1) break; m_flotillasByYear[y][1 + i] = ...` writing [y][11] (the next row's year) when 10 are taken.
- **Trigger:** campaign/flotilla/basic.cfg mods with larger counts or dates outside 1939..1948. Stock Flotilla.cfg: NbFlotilla 8, NbDate <= 7, NbBases <= 3, NbUboats <= 3, iNbName 3, starting years 1939-1945: in bounds.
- **Effect:** writes over neighbouring CGameInfo members or past it: wrong career data or crashes far from the cause.
- **Fix:** clamp each count to its array size and y to 0..9 (skip the entry otherwise), with one log line per clamped key. Stock data is unaffected.
- **Test:** crafted Flotilla.cfg with NbFlotilla=12 and a Date of 1950 in a test data folder; native test of Init's parsing.
- **Notes:** not every listed basic.cfg key was re-read; the pattern is the same at each.

<a id="sim-211"></a>
### SIM-211: CGameInfo::Serialize trusts the tube counts and the boat type in the save; unused compartments write index -1

- **Verdict:** confirmed
- **Cause:** on read, `m_tubeCounts[0..6]` come from the stream and bound the loops `for (i = 0; i < m_tubeCounts[k]; i++) s->SerializeInt(&m_foreTube[i])` etc. (gameinfo.cpp:5831-5852); g_CampaignMode is read from the stream (:5813) and immediately indexes `m_comps[g_CampaignMode]` (:5818-5822); and `for (j = m_comps[...][i].m_count; j < 15; j++) m_compCrew[i][j] = -1;` starts at -1 for compartments basic.cfg does not define (m_count = -1), storing into m_compCrew[i][-1] = m_compCrew[i-1][14] on every save and load.
- **Trigger:** a damaged or foreign save, or one from a mod with other tube counts (read part); the [-1] store happens with stock data on boats with undefined compartments, but only matters if compartment i-1 has 15 crew (not in stock).
- **Effect:** CGameInfo corruption from oversized counts; a lost 15th crew slot in the [-1] case.
- **Fix:** clamp the counts after reading to each table's size (consume and discard the extra values), range-check g_CampaignMode, start the -1 fill at `max(m_count, 0)`. Stock saves unchanged.
- **Test:** crafted save stream with m_tubeCounts[0] = 50; native test of the compartment loop with m_count = -1.
- **Notes:** none.

<a id="sim-214"></a>
### SIM-214: The per-class lists read from Patrols.cfg are not bounded

- **Verdict:** confirmed
- **Cause:** UpdateRenownInPatrol stores the real per-class warship kill counts in m_088[14] (gameinfo.cpp:1630-1645) with no cap, SavePatrolsSection writes `WarShipsSide%d_%d` for `j < count` (:614-620, reading past m_0c0[i][20]), and ReadPatrolsFile writes `m_0c0[i][j]` / `m_classNameWarShips[i][j]` for `j < warSunk[i]` (:2967-2973) into [14][20] tables; the merchant [4][20] and aircraft [7][20] lists and `m_kills` against m_sunkShips[100] (:3002-3008) are read the same way.
- **Trigger:** stock-reachable but rare: more than 20 warships of one class sunk in one patrol (e.g. many patrol craft); otherwise an edited Patrols.cfg. The merchant and aircraft counts are only ever set from the file (the game never fills them), so they need an edited file.
- **Effect:** the next class rows, then the following SPatrol fields (and in the last row the name tables) are overwritten when the career is loaded.
- **Fix:** clamp every count to 20 (100 for the sunk list) when storing and when reading. Careers below the limits are unchanged.
- **Test:** crafted Patrols.cfg with PatrolCraftSunkNb=25 and the matching keys; native test of ReadPatrolsFile.
- **Notes:** related SIM-213.

<a id="sim-218"></a>
### SIM-218: LoadCrewHeads overflows the SHeadSet tables and leaks find handles

- **Verdict:** confirmed
- **Cause:** FindHeadModels / CollectTgaFiles / ScanHeadFolder / LoadCrewHeads (game/gameinfo.cpp:1810-2011) write `m_headDat[n]`, `m_headTga[n][m_nHeadTga[n]]`, `names[*count]` with no test against 20 folders / 10 textures (SHeadSet, gameinfo.h:306-321), and `sprintf` paths of any length into 100-byte slots. FindHeadModels never calls `_findclose(h)` on its success path and returns with the cwd left in the kind folder when `_findfirst` fails.
- **Trigger:** crew mods with more than 20 head folders, more than 10 textures in one, or long folder/file names. Stock: 3 OFF and a few POS head folders with one texture each (in bounds). The handle leak happens with stock data on every start (one handle per call).
- **Effect:** overwrites of the next SHeadSet tables (helmet/headphone names, m_dat/m_nTga, the next set): wrong or crashing crew figures; a few leaked find handles per start.
- **Fix:** stop at the array sizes, `_snprintf` with a terminator, `_findclose(h)` before returning, and memset the set before scanning. Stock data gives the same tables.
- **Test:** crafted data/Crew/Head tree with 25 folders in a test data folder; native test of the scanners.
- **Notes:** new finding next to it: the crew record fix-up `g_crew[i].m_head % m_headSets[k].m_nNations` and `% m_nHeadTga[...]` (gameinfo.cpp:969-973, 985-989) divides by zero when a head set has no folders or a folder has no texture (empty/broken crew mod): integer divide by zero, CTD at career load.

<a id="sim-222"></a>
### SIM-222: The near-plane horizon list m_horizon[32] has no bound; an overflow overwrites m_horizonCount

- **Verdict:** confirmed (latent)
- **Cause:** CLIP_EDGE in CWaterObject::ComputeHorizon (game/WaterObject.cpp:459-467, 517-576) does `float *o = m_horizon[m_horizonCount++]` for every edge crossing the near plane, up to 2 points per triangle for 5x5 quads x 2 triangles; only pairs off to the side or below the screen are dropped again. Entry 32 is m_horizonCount itself (WaterObject.h:63-64), then m_updateBump.
- **Trigger:** more than 16 kept triangles crossing the near plane in one frame. The kept crossings lie along the near plane's visible width (about 2 x zNear x tan(fov/2)), so it needs sea grid cells much smaller than that width: small wave tiles from Env data or a much wider FOV (Modernization FOV options). Not shown to happen with stock settings.
- **Effect:** after the first overflow the count holds float bits; the next stores and RenderHorizon's loop write/read far outside the object: memory corruption or a crash.
- **Fix:** before the three CLIP_EDGE of a triangle, `if (m_horizonCount > 30) continue;` (keep pairs complete). Frames with <= 32 points are unchanged.
- **Test:** native test of ComputeHorizon with a camera at the waterline and a tiny tile scale; check m_horizonCount <= 32.
- **Notes:** the uninitialised d[2] in Action (as in sh3.exe) is harmless.

<a id="sim-224"></a>
### SIM-224: The terrain type raster is indexed without a bound against its file size

- **Verdict:** confirmed (mod data only)
- **Cause:** CTerrainTypes::GetType (game/Env.cpp:115-123) returns `m_idx[m_map[col - row * w]]` with col/row from the position and the Terrain.cfg dimensions, never compared with the size of TerrainTypes.raw; LoadFilePart (game/TerUtils.cpp:206-225) returns 0 for a missing file (m_map then NULL) and does not test fopen.
- **Trigger:** a terrain mod with a smaller raster, mismatched TypeImageDimX/Y, or a missing raw file.
- **Effect:** out-of-bounds or NULL read: CTD or a garbage terrain type.
- **Fix:** after loading, require size >= dimX * dimY (else use a constant default type), clamp col/row to the raster, and test fopen. Stock data unchanged.
- **Test:** crafted Terrain.cfg with doubled dimensions; native test of GetType with a small buffer.
- **Notes:** none.

<a id="ga-07"></a>
### GA-07: Torpedo page network/save form: counts and slot types read from the stream are used unchecked

- **Verdict:** confirmed
- **Cause:** CTorpedoNet::Serialize (SH3/Pages/PageTorpedo.cpp:1799-1814) reads all 39 slot types m_28[] and the eight counts m_c4[0..2], m_d0, m_d4, m_dc, m_e0, m_e4 from the stream as they are; these counts later bound loops over m_2c4[12] / m_2f4[23] / m_350[4] / m_pos*[] (HitSlot/HomeHit*, Action :1002-1007, the drop handler `m_2f4[m_d0 - 1]`), and a type >= 11 makes InitRoom show "Wrong torpedo configuration" and exit(0).
- **Trigger:** a damaged in-mission save, or one made with another mod's boat configuration (counts larger than this install's tables), or a bad network message. InstantSave posts the object (PageTorpedo.h:81-86), so saves carry it.
- **Effect:** out-of-bounds reads/writes of MenuItem pointers (CTD), or a silent game exit.
- **Fix:** after reading, clamp each count to its table size (or recompute them from g_subAmmoCfg) and map types outside 0..10 to 13 (empty). Saves from the same configuration read unchanged.
- **Test:** crafted stream with m_d0 = 40 fed to Serialize in read mode; native test.
- **Notes:** none.

<a id="ga-08"></a>
### GA-08: Recognition manual: "previous class" on a side whose first list entry is not a warship reads m_items[-1]

- **Verdict:** confirmed
- **Cause:** LastUnit mode 0 (SH3/Pages/PageRecognitionManual.cpp:477-488) does `for (i = 0; i < n; i++) if (t < 0 || t > 13) break; *desc = side->m_lists[0].m_items[i - 1]->m_desc;`: when entry 0 is not a warship, i = 0 and the code reads `m_items[-1]` (the word before the heap array) and dereferences it. PrevUnit case 0 (:580-589) falls into LastUnit(0) when stepping back past index 0 (m_118 = -1 after FirstUnit(0) found no warship).
- **Trigger:** a side/nation whose list 0 starts with a non-warship (a side with merchants but no warships), then "previous class" on the warship list. Depends on the roster (stock not checked; plausible for neutral sides, and in mods).
- **Effect:** read through a garbage pointer: CTD or a garbage class page.
- **Fix:** `if (i == 0) return -1;` before using i - 1 (and the caller keeps its "nothing to show" path). Sides with warships first are unchanged.
- **Test:** native test of LastUnit with a one-entry merchant list.
- **Notes:** none.

<a id="ui-04"></a>
### UI-04: KeyCmd::LoadConfig checks the key-table bound once per command, not once per key

- **Verdict:** confirmed (mods only)
- **Cause:** KeyCmd::LoadConfig (sh3commands/InOutCmd/KeyCmd.cpp:33-82) allocates `new KeyCommand[maxKeys]` (MaxKeyCommandsNb, default 0) and tests `if (m_nbKeys + 1 == maxKeys) return;` only before each command. The inner loop (up to 10 KeyN entries) does `m_keys[m_nbKeys++] = ...` with no test. When a command's keys go past maxKeys - 1, the write goes past the array, and because the test is `==`, it never fires again, so every later key also writes out of bounds. With maxKeys = 0 (key missing), the first key already overflows.
- **Trigger:** stock Commands_en/de.cfg have MaxKeyCommandsNb=170 and 159 keys, so they are safe. Reachable with key-binding mods that add keys without raising MaxKeyCommandsNb, or with a cfg that lacks the key. Language reload runs it again.
- **Effect:** heap corruption: each overflowing KeyCommand (cmd, key, mods, name) overwrites the next heap blocks at start-up. That gives a CTD at start-up or later.
- **Fix:** keep the existing per-command test, and also put `if (m_nbKeys >= maxKeys) { WriteMessage(...); return; }` at the top of the inner key loop. Return early when `maxKeys <= 0`. All configurations that do not overflow load exactly the same keys.
- **Test:** a native unit test or an emucheck harness on 0x00516210 with a stub CIniFile: maxKeys 5, two commands of 3 keys each. The original writes m_keys[5]; the fixed version stops at 5.
- **Notes:** the "GWX: 183 of 216" figure in the audit was not re-checked here (GWX is not on disk). Stock data is safe.

<a id="ui-05"></a>
### UI-05: MenuListBox::InsertItem shifts one slot past the end of the item array

- **Verdict:** confirmed (latent with stock data)
- **Cause:** InsertItem (menubase/menucontrols.cpp:2812-2842) grows only when `m_numItems >= m_maxItems`, then shifts with `for (i = m_numItems + 1; i > pos; i--) m_items[i] = m_items[i - 1]`. The first iteration writes `m_items[m_numItems + 1]`. When `m_numItems == m_maxItems - 1`, that is `m_items[m_maxItems]`, one past the EngAlloc'd pointer array. For type 1 it is `strncpy(m_items[m_maxItems], ...)` through whatever pointer follows the array.
- **Trigger:** the only caller is the U-boat page torpedo list (SH3/Pages/PageUboat.cpp:1463, list 0x700000a, MaxNumItems=20 in stock menu_1024_768.ini, type 0). It does a replace (InsertItem at sel, then RemoveItem(sel + 1)) when a torpedo type's count changes. It overflows only when the list holds exactly 19 entries, which no stock list does (fewer torpedo types). Mods with many torpedo or mine types could reach it.
- **Effect:** type 0/2: a 4-byte pointer is written past the heap block (heap corruption). Type 1: a wild strncpy of up to itemLen bytes.
- **Fix:** start the loop at `i = m_numItems`. The extra iteration only copied into an unused slot (always 0 for type 0/2 after RemoveItem/Clear), so the visible list is unchanged. Optionally reject `pos < 0`.
- **Test:** a native unit test or an emucheck harness on 0x004d2620: a type-0 list with maxItems 4 and 3 items, insert at 0, and check that the 4 bytes after the EngAlloc block are unchanged.
- **Notes:** the audit's other points (cannot insert at the end or into an empty list) are behaviour and must be kept as they are.

<a id="ui-07"></a>
### UI-07: Ease() indexes g_MenuEaseKeys far out of bounds after a long frame

- **Verdict:** confirmed (an out-of-bounds read inside .data; the visible effect is a misplaced item)
- **Cause:** MenuItem::Action (menubase/menubase.cpp:505-517) does `m_moveT -= dt * m_moveSpeed` and calls `Ease(m_moveT)` without a clamp. Ease (29-44) rounds with the 2^23 trick: `r = t*4 + 0.499f + 8388608.0f; k = *(unsigned char*)&r - 1`. Once `t*4 + 0.499 < -0.25` (t below about -0.187), r drops below 2^23, its exponent changes, and the low mantissa byte is 0xF8..0xFF, so k is 247..254 (ClampMin only catches -1). GetDefBezierTangents and GetBezierCoefs then read `g_MenuEaseKeys[k..k+1]` (a 5-entry table at 0x53d224), about 1 KB further into .data.
- **Trigger:** a menu move (MoveTo with time > 0, the button-column slides of about 0.24 s) whose last frame overshoots the end by more than about 19% of the move time. Any hitch (a load, alt-tab) can cause it, so it is reachable with stock data and occasional.
- **Effect:** no crash (the read stays inside the sh3.exe image). The move ends with `e` computed from unrelated floats (possibly NaN), so the item's final x/y/z/w/h are wrong. Because m_moveT is now <= 0, the block never runs again: the item stays misplaced or invisible until the next MoveTo.
- **Fix:** in Ease, after `r += 8388608.0f`, add `if (r < 8388608.0f) return 0.0f;` (the value at the end of the move, so the item lands on m_to). This changes the result only when k would be garbage. Every t that gives a valid k, including the small negative overshoots, keeps the original value.
- **Test:** a native unit test of Ease against the original 0x004cc270 in an emucheck harness for t in [-0.18, 1]: identical results. For t = -0.5 the fixed version returns 0.
- **Notes:** the fix changes what is drawn only in the glitch case (the item lands where it should). Clamping m_moveT to 0, the audit's idea, would also move items by a small amount after normal small overshoots, so use the guard inside Ease instead.

<a id="ui-19"></a>
### UI-19: CCameraManager: camera index from cameras.dat unbounded; two off-by-one reads past the camera table

- **Verdict:** confirmed (the write needs mods; the off-by-one read happens in stock play)
- **Cause:** InitCameraBehaviors (camera/CameraManager.cpp:179-187) only tests `data->m_nCamera > -1`, then reads and writes `m_pCameras[data->m_nCamera].m_pBehavior` (array `new sCameraEntry[MAX_CAMERAS = 28]`). Message 0xCE48E008 tests `(int)p1 > m_nCameras` instead of `>=`, so p1 == 28 returns entry 28. Message 0xCE48E004 (deactivate and re-activate the previous camera) searches with `for (i = m_nCameras; i > -1; i--)`, so its first iteration reads `m_pCameras[28].m_pBehavior`, one entry past the array.
- **Trigger:** the write: a cameras.dat (mod) whose CamUserData Camera value is 28 or more. The stock enum ends at Cam_ObsPeriscope = 27. The 0xCE48E004 read: every "back to the previous camera" deactivation with a previous camera (stock play). 0xCE48E008 with 28: only a caller that passes an index out of range.
- **Effect:** the write corrupts the heap at mission load (a cloned object pointer is stored past the array, and its refcount is incremented through whatever was there). The reads take a word from the next heap block. If it ever equalled `prev`, ActivateCamera(28) would follow, which is very unlikely. Usually there is no effect.
- **Fix:** in InitCameraBehaviors, require `data->m_nCamera < m_nCameras`. In 0xCE48E008, test `>= m_nCameras`. In 0xCE48E004, start the loop at `m_nCameras - 1`. Valid indices behave the same, and entry 28 could never legitimately match.
- **Test:** an emucheck harness on CAMERAMANAGER 0x10001a00 (msg 0xCE48E004) with a canary after the 28 entries, and on 0x10001530 with a fake library whose tag has m_nCamera = 30.
- **Notes:** none.

<a id="ui-24"></a>
### UI-24: CMapGrid::GetName reads g_gridBandsA[-3..-1] for bands 72-74

- **Verdict:** confirmed (as reclassified: A, a harmless read)
- **Cause:** GetName (Menu/MapGrid.cpp:1776-1795) sends every n in 72..98 that fails the AppendSubSquare tests to `AppendSub_49ca80(n, lon)`, which indexes `g_gridBandsA[square - 0x4b]`, row -3..-1 for n = 72..74. The 24-row table starts at row 0, so the read lands in the preceding .rdata (0x526ef0-0x52706f).
- **Trigger:** the navigation map cursor in that latitude band (26.7-29.4 N) on the side that fails `lon > 0`. Stock data, occasional.
- **Effect:** none. The read stays in .rdata. GAMEPLAY_FIXES verified that with sh3.exe's bytes the result is still "NO GRID" (row tops 0.0, ids not in the switch).
- **Fix:** before the AppendSub_49ca80 arm add `else if (n < 75) ; /* keep "NO GRID" */`. The result is identical (NO GRID), without the stray read.
- **Test:** a native unit test of GetName for y in the band against the original 0x0049f980 (emucheck): the same "NO GRID".
- **Notes:** the audit text says "west of 0" and GAMEPLAY_FIXES says "east of Greenwich": the sign convention (lon = -x) explains it, and both describe the same failing `lon > 0` arm.

<a id="ui-27"></a>
### UI-27: SoundSM speech actions: NULL speech controller, short names and unbounded value index

- **Verdict:** confirmed (mods only)
- **Cause:** SetSoundVariant (Menu/SoundSM.cpp:142-176) does `strcpy(s_name, name)` with no NULL test (CPlayNumberAction::Execute, 279-299, calls it with `file = GetStringParam(2)` before its own `if (!var)` test), and `s_name[strlen(name) - 2] = 'K'/'S'/'P'`, which writes before the static buffer for names shorter than 2 characters (and strcpy into s_name[MAX_PATH] has no bound). PlayExtMsg (179-200) indexes `rec->m_ogg[i][rec->m_val[i]]` (7x7 table) with the message value, checked against neither m_param[i] nor 7. The speech controller `unit->subObjects->FindByID(0, SPEECH_CTL_ID, 0)` is used without a NULL test (`->PlayNumber`, `ctl->Play`).
- **Trigger:** a modded crew AI state-machine graph (missing or short arguments), a crew unit without a speech controller, or a message value outside 0..6 (Message_XX.cfg mods). Stock graphs and configs pass valid data.
- **Effect:** CTD (NULL strcpy or NULL controller), a write of one byte into .bss before s_name, or a garbage file name (a read past the m_ogg rows) that fails to play or crashes in strcat.
- **Fix:** return early for a NULL name or `strlen(name) < 2` (no variant letter), use a bounded copy into s_name, NULL-test the controller, and in PlayExtMsg skip the parameter when `m_val[i] < 0 || m_val[i] >= 7`. Valid data behaves the same.
- **Test:** a native unit test of SetSoundVariant(""), SetSoundVariant(NULL), and an emucheck harness on 0x004945c0 with m_val = 9.
- **Notes:** none.

<a id="ui-41"></a>
### UI-41: Gun sight: m_items indexed by the gun's ammo index without a bound

- **Verdict:** worse than the entry (a write through a garbage pointer, not only a read)
- **Cause:** CGunSight::Select (Menu/GunSight.cpp:91-108) bounds only the `ammo` argument against m_count (4). The gun's own `m_curAmmo` (CGun has `m_ammo[7]`) is used unbounded: `int cur = gun->m_curAmmo; if (m_items[cur]) ((MenuStatBmpArray*)m_items[cur])->m_current = 2;`. m_items is a 4-pointer heap array, so for cur 4..6 the code reads a word past it and, if that is non-zero, stores 2 at `garbage + offsetof(m_current)`. With `ammo == -1` the call also takes `ammo = gun->m_curAmmo`, which skips the m_count test.
- **Trigger:** a gun (mod) with more than 4 ammo types whose current ammo index is 4 or more. Stock guns have at most 4 ammo types.
- **Effect:** a wild 4-byte write (heap or random memory corruption) or a CTD each time the gun sight selects ammo.
- **Fix:** `if (cur >= 0 && cur < m_count && m_items[cur])`, and for `ammo < 0` apply the `ammo >= m_count` test after taking m_curAmmo (return false). Stock guns behave the same.
- **Test:** a native unit test: a fake CGun with m_curAmmo = 5, m_items followed by a canary word.
- **Notes:** Init (69-80) also uses the FindByID results unchecked (menu-ini mods, GB-15 class).

<a id="ui-42"></a>
### UI-42: Map icons indexed by the contact's size class, which can be -1 or come raw from a save

- **Verdict:** milder than the entry (the crash path is a damaged save)
- **Cause:** DrawContacts/DrawUnits (Menu/NavMap.cpp:1935, 1953, 2465) use `g_mapIcons[GetUnitCategory(c->m_type)][c->m_nSizeClass]` (g_mapIcons[5][4]) unbounded. m_nSizeClass is -1 from sUnitContact::Init (Mission/MisContacts.cpp:453) and read raw from the save (943: `SerializeBlock(&m_nSizeClass, 4)`).
- **Trigger:** the contact-report path that sets the flags a contact needs to be drawn also sets `m_nSizeClass = GetSizeClass(count)` (0..3, MisContacts.cpp:356), so a live contact drawn with -1 is unlikely. If it happens, -1 reads the previous row's [3] entry (a valid material or NULL, so a wrong icon) for categories 1-4, and the word before the array for category 0. A damaged or foreign save can give any value.
- **Effect:** for -1: a wrong icon (category 0: whatever global precedes 0x5543f0). For a bad saved value: a wild sMaterial*, which DrawSymbol dereferences (`mat->textures[0]`), so a CTD on the map.
- **Fix:** clamp at use (`sc = (unsigned)sc < 4 ? sc : 0`), or clamp after Serialize on load. Valid values are unchanged.
- **Test:** a crafted save with m_nSizeClass = 1000. Or a native test of the draw helper.
- **Notes:** none.

<a id="gb-02"></a>
### GB-02: LAN lobby: realism preset and session type from the remote host's description index 4- and 2-entry tables

- **Verdict:** confirmed (multiplayer peers)
- **Cause:** CNetLobbyModel::FormatRow (SH3/Pages/PageNetLobby.cpp:278-279) does `s_198Str[s->m_198]` (4 ints at 0x5250a0) and `s_gameTypeStr[s->m_gameType]` (2 ints at 0x525098). The indices are the `%d %d` values that CPageRecord::Parse (Multiplayer/Replay.cpp:970-996) takes from the remote session description, unbounded. GetString then bounds the id it reads (it returns NULL, which sprintf prints as "(null)"), so the only crash is the table read itself at a far address.
- **Trigger:** a LAN session announced by a host with a non-stock or damaged description, including SH3A-04 (a long g_LastMission strcpy over the host's m_194/m_198). FormatRow runs every frame for the visible rows.
- **Effect:** for large values, a read from an unmapped address, so a CTD of every client that shows the lobby list. For small out-of-range values, "(null)" or a wrong label.
- **Fix:** clamp both indices before the lookup (`(unsigned)v < 4 ? v : 0`, `< 2`), or show the row as "?" when they are out of range. Valid sessions look the same.
- **Test:** a native unit test of FormatRow with m_198 = 0x7fffffff.
- **Notes:** Parse also does `strcpy(buf[0x400], m_szDesc)` and unbounded strcpys into m_sz173/m_sz133 from the same remote string (Multiplayer.act). That is outside this list, but in the same place.

<a id="gb-03"></a>
### GB-03: Clients load the realism preset with the host's byte unchecked; other settings bytes index short tables

- **Verdict:** confirmed (multiplayer peers)
- **Cause:** CNetSettings::Serialize (SH3/Game.cpp:2232-2240) reads m_40[0..4] from the host's type 0 message without a range check. StartGame (PageNetSession.cpp:497) calls `LoadDefaultSettings((EDefaultSettings)m_40[0])`, which does `LoadSettings(s_szDifficulty[which], ...)` (Utils/GameplaySettings.cpp:94-97): a 4-entry `char*` table, so an index of 4 or more gives a wild section-name pointer. UpdateInfo (411-415) indexes `s_acStr[net->m_40[0]]` (a signed char, so up to 128 entries before the table), `s_a4Str[(uchar)m_40[1]]` and `s_yesNoStr[(uchar)m_40[4]]`. CNetSessionModel::FormatRow (878) does `s_sideStr[p->m_side]` (signed char, 3 entries; m_side comes from GB-01's type 2 message).
- **Trigger:** a non-stock, damaged or hostile host message. Stock hosts send 0..3 / 0..1 (CListBinder).
- **Effect:** a CTD of the clients at game start (a wild string pointer in LoadSettings). Before that, wrong or "(null)" settings and side text in the room.
- **Fix:** after Serialize reads, clamp m_40[0] to 0..3, m_40[1]/m_40[4] to their table sizes, and m_side to 0..2 (in the type 2 read). Stock values pass through unchanged.
- **Test:** a native unit test: Serialize from a crafted buffer with m_40[0] = 200, then check the clamp.
- **Notes:** new related finding (not in the audit as far as I can see): CNetText::Serialize (Game.cpp:2226-2230, message type 4) reads `len` as an int from the packet and calls `SerializeBytes(m_text, len)` into `char m_text[1000]` (NetSettings.h:36) with no bound, a peer-controlled heap overflow of g_pGame->m_net. Worth its own entry. The fix is to clamp len to 1000 and terminate.

<a id="sh3b-01"></a>
### SH3B-01: Save page writes past the object when SingleMissions holds more than 50 saves

- **Verdict:** confirmed (scope narrower than the entry: only SingleMissions, the Replays arm is dead)
- **Cause:** `CPageSaveInGame::ScanDir` (PageSaveInGame.cpp:62-75, 0x46f320) does `strcpy(m_names[n], base); m_list->AddItem(m_names[n]); n++;` for every non-directory match of `<dir>\*.sav`, with no `n < 50` test. `m_names[50][0x100]` is the last member (+0xa38) and the object is exactly 0x3c38 bytes (size check at line 489), so the 51st name is written 0x100 bytes past the end of the heap object. Secondary: `strncpy(base /*0x100*/, fd.name, dot - fd.name)` can copy up to 258 bytes plus the terminator, a 3-byte stack overrun for a 259-character file name, and a 0x100+ name spills into the next `m_names` slot (or, for the 50th, past the object).
- **Trigger:** FillList is only ever called with "sav" (lines 385 and 401), and ScanDir only runs outside career modes 1/7, i.e. the save page of a single mission (the `\Replays` branch of FillList is unreachable). Needs 51+ `*.sav` files in `<data>\SingleMissions`. Plausible for long-time single-mission players; careers use the GetSavedFilesPerPatrol path instead. On NTFS with 8.3 names, `*.sav` also matches `x.save` and similar, which raises the count.
- **Effect:** heap corruption: 0x100 bytes of a file name (plus 0x100 per further file) overwrite the heap header and data of the next heap block; a later CTD in an unrelated free/alloc, or random behaviour. The list box keeps pointers into `m_names`, so overflowed entries also point outside the object.
- **Fix:** stop the loop at `n == 50` (`if (n >= 50) break;` before the strcpy) and bound the base copy to `sizeof(base) - 1` and `sizeof(m_names[0]) - 1`. With 50 or fewer saves of normal length nothing changes. (Showing more than 50 needs a dynamic array; not required for the fix.)
- **Test:** native unit test or emucheck harness on 0x46f320 with a temp directory of 51 `*.sav` files and a canary after a 0x3c38-byte object; the fixed version must leave the canary intact and list 50 entries.
- **Notes:** the entry's "(or the replay save)" is wrong: no caller passes another extension. The save name typed in the edit box is limited to 10 characters, so long names only come from files created outside the game.

<a id="sh3b-05"></a>
### SH3B-05: Load-career list overflows m_saveLines[patrol][50] above 50 saves per patrol

- **Verdict:** confirmed
- **Cause:** `CPageLoadCareer::FillList` (PageLoadCareer.cpp:283-297 and 358-373, 0x4693e0) runs `for (j < m_patrols[career][i].m_nSaves) sprintf(m_saveLines[i][j], LOADCAREER_SAVE_FORMAT, ...)` into `char m_saveLines[100][50][0x100]` (PageLoadCareer.h:41) with no `j < 50` test. `m_nSaves` is the count set by `CGameInfo::GetSavedFilesPerPatrol` (gameinfo.cpp:4630), which counts every `*.cfg` (in practice `crew_config_<save>.cfg`) in the patrol folder, itself without a bound (its array is `m_saves[100]`).
- **Trigger:** 51 or more saves in one patrol folder. Uncommon but plausible for players who save very often on long patrols; stock data.
- **Effect:** for patrol i < 99, lines 50+ are written into `m_saveLines[i+1][0..]`. The list items keep pointers to these buffers (list type 0 stores the pointer, MenuListBox::AddItem menucontrols.cpp:2790), and patrol i+1's loop (or the current-patrol loop at 358-373) rewrites them, so rows of patrol i show patrol i+1's labels. Selecting still works: the CCareerEntry stores `(i, 3, j)`, so Load/Delete act on the right save; only the label is wrong. Only for patrol index 99 does the write leave the array: `m_saveLines[99][50]` is exactly +0x145118, i.e. `m_145118` (Load button pointer), `m_infoText` and the later control pointers: CTD on the next use.
- **Fix:** give the per-save lines their own heap storage sized from `m_nSaves` (e.g. a text buffer in each CCareerEntry, or a copying list type), so all saves keep their own labels. Clamping j to 50 would hide saves 51+ from the list, a visible change: do not do that. Enlarging the array moves `m_145118` and later members; acceptable only if nothing outside the TU uses those offsets.
- **Test:** crafted career with 51 crew_config_*.cfg + .sav in one patrol folder and another patrol after it; check the labels of rows 50+ (in-game) or a native test of the new line storage.
- **Notes:** depends on the unbounded `GetSavedFilesPerPatrol` (gameinfo module; it overflows `m_saves[100]` at 101 files, separate ID). Each line is an unbounded `sprintf` into 0x100 bytes; it fits with stock strings, see SH3B-06 for the garbage-date case.

<a id="sh3b-13"></a>
### SH3B-13: U-boat aces page writes the player row past the ace tables when UboatAces.cfg has 40 entries

- **Verdict:** confirmed (mods only)
- **Cause:** `CPageUboatAces::FillList` (PageUboatAces.cpp:137, 0x465130) stores the player in the slot after the last ace: `strcpy(AcesUA()->m_name[AcesLastUA()], g_PlayerName)` with `AcesLastUA() == m_nAces`, and sums the player's tonnage into `tons[m_nAces]`. The table is `m_name[40][0x100]` (CGameInfo +0x1da48c), and `LoadAces` (gameinfo.cpp:875) reads `Nb` without a bound. With Nb = 40 the name goes into `m_aceNbVal[0..]` (+0x1dcc8c, the per-ace entry counts).
- **Trigger:** a UboatAces.cfg with Nb = 40 (stock Nb = 32; GWX 32). Nb > 40 already overflows inside LoadAces (gameinfo module: m_aceName, m_aceNbVal and the 100-wide date/tonnage rows, then the career object), and NbVal > 100 likewise; stock NbVal max 52.
- **Effect:** the player name (up to 48 characters plus terminator) overwrites `m_aceNbVal[0..12]`. On the next FillList `m_count[0]` is a huge number made of name bytes, and the inner loop reads `m_year[0][j]` far past the tables until a date compares >= the career date: garbage tonnage on the page, or an access violation past the career object.
- **Fix:** clamp `m_nAces` to 39 in LoadAces (and `m_aceNbVal[i]` to 100), so the player slot always exists; or keep the player's name and tonnage outside the table. Stock data unchanged.
- **Test:** crafted UboatAces.cfg with Nb=40 and an emucheck/native run of FillList twice; check that `m_aceNbVal[0]` is unchanged.
- **Notes:** the line numbers in the entry (342-344, 360) are stale; the code is at PageUboatAces.cpp:114-157. The real fix belongs in LoadAces (gameinfo); coordinate with that module's ID.

<a id="sh3b-16"></a>
### SH3B-16: Museum: changing the side keeps category 0 without matching it to the list; sides without warships/merchants index an empty list

- **Verdict:** confirmed (mods only; the "list 0 shown while another category is highlighted" half is unreachable, as GAMEPLAY_FIXES says)
- **Cause:** on a side change `CPageMuseum::Message` (PageMuseum.cpp:622-633, 0x4683c0) sets `m_category = 0; m_unit = 0`, refills the lists and calls `FillYears()` and `ShowUnit()`, which read `m_sides[m_curSide]->m_lists[m_category].m_items[m_unit]` (`FillYears` line 530, `ShowUnit` line 430) with no test that list 0 has any item. `FillCategories` (187-228) puts list 0's categories first and sets `m_subs` from the first one added, so when list 0 has U-boats or surface ships the category 0 line does match list 0; when list 0 is empty, `m_items` is NULL (or a stale pointer) and `m_items[0]` is dereferenced. The page's open path (ResetAlpha, line 563-567) does the same for side 0.
- **Trigger:** a side (nation) in the unit library whose list 0 (types 0..13 and 100..104) is empty, e.g. a mod nation with only aircraft or only land units. All 21 stock and 46 GWX Roster nations have list-0 units (GAMEPLAY_FIXES check), so stock data never reaches it.
- **Effect:** NULL (or wild) pointer read in FillYears: CTD when that nation is chosen in the museum.
- **Fix:** after FillCategories set `m_category = GetCategory(...)` from the first category line, and return from FillYears/ShowUnit (and skip LoadDescription) when the selected list has no item or `m_classes->m_numItems == 0`. With stock data the first category is list 0 and nothing changes.
- **Test:** emucheck/native test of the side-change arm with a side whose `m_lists[0].m_count == 0`; or a crafted Roster nation with one aircraft (in-game).
- **Notes:** a list 0 that holds only types outside 0..13/100..104 (e.g. 105) gives an empty class list but no crash (m_items[0] exists).

<a id="sh3b-20"></a>
### SH3B-20: Transfer page: more than 8 flotillas overflow m_ids[8] into the icon pointers

- **Verdict:** confirmed (mods only)
- **Cause:** `CPageTransfer::FillFlotillas` (PageTransfer.cpp:105-158, 0x466080) writes `m_ids[n] = m_flotillas[i].m_id` for every flotilla active at the date (n up to `m_nFlotillas`), and then `for (j = n; j < m_nFlotillas; j++) m_ids[j] = -1;`. Both index `int m_ids[8]` (+0x108) by the total flotilla count, so index 8+ overwrites `m_icons[0..]` (+0x128), then `m_marks`, `m_buttons`. The display loop (`for i < 8`) then does `m_icons[i]->m_current = ...` through the overwritten pointer (value -1 or a string id).
- **Trigger:** Flotilla.cfg with NbFlotilla > 8. Stock has 8 (checked: `NbFlotilla=8`); GWX and GWX KC Alternative Flotillas also 8 (entry). Mods with more flotillas.
- **Effect:** write through 0xffffffff or through a small integer: CTD when Logs > Transfer opens.
- **Fix:** bound both loops by `min(m_nFlotillas, 8)` (`if (n < 8) m_ids[n++] = ...`). With 8 or fewer flotillas the result is identical. Showing more than 8 needs more page controls (not part of the fix).
- **Test:** emucheck harness of 0x466080 with a CCareer mock holding 9 active flotillas and a canary at +0x128.
- **Notes:** the outer `for (k = 0; k < 8; k++)` repeats the whole fill eight times (original, harmless).

<a id="sh3b-22"></a>
### SH3B-22: Transfer with no flotilla checked sets m_flotSel = -1

- **Verdict:** confirmed
- **Cause:** the check-box handler (Message 0xaaaa0005, PageTransfer.cpp:236-254) does `m_sel = m_buttons[i]->m_checked ? i : -1;` and still sets `m_transfer->m_focusable = 1` whenever `i != m_flotSel`. MenuCheckBox::Action (menucontrols.cpp:2034-2036) toggles `m_checked` on every mouse click, so clicking the selected box again unchecks it. The Transfer arm (201-226) then, when `CanTransfer()` passes, does `m_flotSel = m_sel` (-1), `UpdateFlotillaBase()`, `f = m_ids[-1] - 0x386` (reads +0x104, the last word of the MenuPage base) and walks `m_flotillas[f]`, copying `m_names[years][month][mode][r]` with strcpy.
- **Trigger:** on Logs > Transfer, click another flotilla, click it again (unchecked), press Transfer, with CanTransfer true (rank 13, the 0x14f medal, or enough patrols in the current flotilla). Stock data, possible by accident.
- **Effect:** the transfer days are spent (`AdvanceCareerDays`), the career's flotilla index becomes -1 (saved), and the period loop reads `m_flotillas[garbage]`: CTD or a garbage base/base name (`m_base`, `m_baseName`, `m_1d9e60` written from out-of-range memory). On the next FillFlotillas `m_flotSel == -1` is reset to 0, so the career quietly ends up in the first listed flotilla.
- **Fix:** in the Transfer arm, return without action when `m_sel == -1` (and in 0xaaaa0005 set `m_transfer->m_focusable = 0` when `m_sel == -1`). A normal transfer is unchanged.
- **Test:** in-game (click twice, press Transfer); or emucheck of 0x4664f0 with `m_sel = -1` and CanTransfer forced true.
- **Notes:** the entry left open whether a click can uncheck the box; it can (MenuCheckBox toggles; only the radio-group code clears others on check).

<a id="sh3b-25"></a>
### SH3B-25: ResetCrewSlots writes m_compCrew[-1][-1] when the paired crew station is missing

- **Verdict:** confirmed (mods only)
- **Cause:** `CPageUboat::ResetCrewSlots` (PageUboat.cpp:660-694, 0x4587a0): after a checked `FindCrewValue(&a, &b, 4)` (resp. `6`), the partner lookup `FindCrewValue(&a, &b, 0x2b)` (resp. `3`) is used without the `-1` test: `GIU()->m_compCrew[a][b] = ...`. `FindCrewValue` (592-603) searches the static compartment table `m_comps[g_CampaignMode]` (Basic.cfg SUBMARINEn `Comp%d/Subs%d%d`) and returns `a = b = -1` when the station id is absent, so the write goes to `m_compCrew[-1][-1]` = +0x1da0c8 - 16*4 = +0x1da088, a career field.
- **Trigger:** a Basic.cfg in which a boat family has the hydrophone station (4) without Hydrophones_Receivers (43), or the radar (6) without RadarAntenna (3). Checked: all four stock SUBMARINE sections have all four ids (script audit/comp_check.py). Mods that rework compartments.
- **Effect:** a 4-byte write (-1, a negative default, or the station id) into the career object 64 bytes before `m_compCrew`, at every career start / boat change; the overwritten field is saved with the career. Silent data corruption.
- **Fix:** repeat `if (a != -1 && b != -1)` before both partner writes. Stock behaviour unchanged.
- **Test:** emucheck of 0x4587a0 with an `m_comps` table lacking station 43 and a canary at +0x1da088.
- **Notes:** which field lives at +0x1da088 is not named in GameShared.h; the effect on gameplay of the corrupted value is unknown.

<a id="sh3b-26"></a>
### SH3B-26: Boat config lookups not found: g_subAmmoCfg[-1] / [12]

- **Verdict:** confirmed (mods only)
- **Cause:** `FindRoomCfg` (PageUboat.cpp:521-531, 0x458280) returns -1 when no `g_subAmmoCfg[12]` entry matches `(g_CampaignMode, g_subVersion)`, and none of its callers (UpdateBoatType 544, FillTypeList 574, ResetEquipDefaults 619, ResetCrewSlots 648, line 2019) tests it; the inline 12-entry loops (SetCampaign 1523-1530, SetupBoat 2369, SelectBoat 2550, SwitchCampaign 2598-2723, CPageTorpedo::InitRoom 477-480, PageShell OnOpen 191-194) leave `i == 12` (one past the table) instead. The year row `year - m_year[0]` is also used without a test against the table's number of years.
- **Trigger:** a boat family/version without a SUBMARINE_AMMO entry (more than 12 boat versions, or a mod that adds a version without its ammo block), or a career date outside the table's years (careers extended past 1945, e.g. GWX XXI's 1946 row). Stock has 11 versions, all present.
- **Effect:** reads of `g_subAmmoCfg[-1]` (memory before 0x566a70) or `[12]` (after the table) and of rows past the year table: garbage boat type, guns, upgrades, prices and torpedo loadout written into the career; a large garbage index can fault (CTD).
- **Fix:** on "not found" skip the boat setup (keep the current values) and log; clamp the year row to `[0, nbYears - 1]`. Stock lookups always succeed, so no change.
- **Test:** emucheck of 0x458280's callers with `g_CampaignMode/g_subVersion` set to an absent pair; native test of the clamp.
- **Notes:** side finding: FillTypeList (574) indexes `m_guns[m_boatDefs[i].m_year - 1939]`, i.e. by absolute year instead of `year - m_year[0]` used everywhere else; for families whose table does not start in 1939 this selects a different default line at career start (behaviour, not memory safety; B if fixed).

<a id="sh3b-31"></a>
### SH3B-31: Loading a torpedo into an empty slot returns "type 13" to the stock

- **Verdict:** confirmed (mods only; unreachable with stock and GWX tables)
- **Cause:** `CPageUboat::LoadTorpedo` (PageUboat.cpp:1420-1483, 0x45b2c0) takes `old` from the slot bitmap's frame (`m_current`), which is 13 for an empty slot and -1 for a missing key, and when no stock line has that type runs `sprintf(m_itemLines[old], ..., MenuString(m_torpInfo[old].m_type + 0x3d4))` and `new CUboatItem(m_torpInfo[old].m_type, 1)`. `m_torpInfo` has 10 entries, so index 13 reads past it into the boat definitions; `m_itemLines` is `[0x10][0x32]` (+0x224), so 13 is inside it but -1 writes 0x32 bytes before it (+0x1f2, other page members).
- **Trigger:** a port loadout with an empty or missing slot. GAMEPLAY_FIXES checked that every stock and GWX SUBMARINE_AMMO slot key is present and none is 13 or -1; the in-port drag code only swaps; the at-sea clearing code is inside TorpInGame(). Mods only.
- **Effect:** a bogus stock line with a garbage name and a garbage torpedo type (later used as an index for renown cost); with -1 a heap write over page members (CTD later).
- **Fix:** skip the return-to-stock step when `old` is not in 0..9. No change for stock tables.
- **Test:** emucheck of 0x45b2c0 with a slot bitmap frame of 13 and of -1.
- **Notes:** the -1 case (missing key) is the worse one and was not in the original entry.

<a id="sh3b-36"></a>
### SH3B-36: InitRoom stores the fore extra reserve torpedoes at the wrong index

- **Verdict:** confirmed (no effect with stock and GWX tables)
- **Cause:** `CPageTorpedo::InitRoom` (PageTorpedo.cpp:496-506, 0x40c4b0): for i from ForeResIntern to ForeResIntern+ForeResExtra-1 it writes `m_career->m_foreResExtra[i] = m_28[12 + i]` instead of `m_foreResExtra[i - m_tubeCounts[2]]` (UpdateRoom 0x40ac20 does it right). With i >= 2 the writes leave `m_foreResExtra[2]` and land in `m_aftResExtern[0..]` (+0x1d9e2c), and with ForeResIntern >= 8 in `m_flotSel` (+0x1d9e3c) and +0x1d9e40.
- **Trigger:** every patrol start in a VII or IX (stock ForeResIntern=4, ForeResExtra=2; GWX IXD2 4+4). The aft-external loop right after rewrites the clobbered `m_aftResExtern` slots that the boat uses; no stock/GWX boat has ForeResIntern >= 8 with extras (XXI 17+0).
- **Effect:** stock/GWX: nothing visible (`m_foreResExtra[0..1]` keep their career value, which UpdateRoom keeps correct). Mod tables with ForeResIntern >= 8 and extras: the career's flotilla index and the field after it are overwritten with torpedo type ids (saved).
- **Fix:** `m_foreResExtra[i - m_tubeCounts[2]] = m_28[12 + i];`. No change for stock tables except that `m_foreResExtra[0..1]` is refreshed at patrol start with the same values UpdateRoom would store.
- **Test:** emucheck of 0x40c4b0 with ForeResIntern=8, ForeResExtra=2 and a canary at +0x1d9e3c.
- **Notes:** GAMEPLAY_FIXES suggests a switch; since the stored values equal the ones UpdateRoom writes, a plain fix is gameplay-neutral.

<a id="gd-11"></a>
### GD-11: AxisRotation: "Axe" is clamped with `> 3`, so Axe = 3 indexes past the 3-float arrays (one of them a stack write)

- **Verdict:** confirmed (mods only)
- **Cause:** `CAxisRotation::Action` (AxisRotation.cpp:188-189) clamps with `if (m_nAxe > 3) m_nAxe = 0;`, so 3 (and any negative value) survives; `v[m_nAxe]` (211), `m_vInput[m_nAxe]` (216) and `a[m_nAxe] = m_fAngle` (242, a local `float a[3]`) then index past the arrays. `Reset` (279) uses `m_nAxe` before Action has clamped it at all.
- **Trigger:** a camera file with Axe >= 3 or negative (the property is an enum X/Y/Z). Stock values are 0..2 (Cameras.dat and the two NSS *_CR.cam files use AxisRotation; values not decoded, but a wrong value would show as a broken camera). Mods/configurators.
- **Effect:** a 4-byte stack write past `a[3]` in Action (the next local or saved register: corruption or CTD), and wrong angles from reads past the arrays.
- **Fix:** `if (m_nAxe < 0 || m_nAxe > 2) m_nAxe = 0;` in Action and the same clamp in Reset (or at Load). Valid values unchanged.
- **Test:** emucheck of 0x10001c00 with `m_nAxe = 3` and a stack canary.
- **Notes:** none.

<a id="gd-18"></a>
### GD-18: DrawAttackView writes the spread fan into `float pts[6][3]` for every selected tube, without a bound

- **Verdict:** confirmed (mods only)
- **Cause:** `CAttackMapView::DrawAttackView` (Menu/NavMap.cpp:2014-2017, 2064-2081, 0x4a7190): `n = tdc->CountSelected()` counts every selected tube below `m_nTubes` (Mission/MisTDC.cpp:42-49); in spread mode (`m_bManualSpeed && n > 1`) the loop `for (i = 0; i < n; i++) pts[i] = ...` writes into `float pts[6][3]` on the stack, which holds 6.
- **Trigger:** a modded boat with 7 or more tubes, a salvo/spread of 7+ selected tubes, attack map open. Stock boats have at most 6 bow+stern tubes per selection.
- **Effect:** 12 bytes per extra tube written past `pts` into the frame (locals, saved registers, return address): CTD or corrupted caller state.
- **Fix:** `n = min(n, 6)` for the fan (or size `pts` from `m_nTubes` with a heap buffer). Stock unchanged.
- **Test:** emucheck of 0x4a7190 with a TDC mock of 8 selected tubes and a stack canary.
- **Notes:** the later reads at 2151/2182 use the same n; clamp once before both.

<a id="sh3a-02"></a>
### SH3A-02: SetCampaignDate writes m_compCrew[-1][-1] when the boat has no station for qualification 0x2b or 3

- **Verdict:** milder than the entry
- **Cause:** in `SetCampaignDate` (0x00445b60) the second lookups `FindCrewSlotForQual(&comp, &slot, 0x2b)` and `(.., 3)` are followed by `GIC()->m_compCrew[comp][slot] = upg[2] < 0 ? upg[2] : 0x2b;` (and the qual-3 twin) without the `comp != -1 && slot != -1` test the first lookup has. Not found gives `m_compCrew[-1][-1]` = 16 ints before +0x1da0c8 = CCareer+0x1da088, which is byte 0xc0 of `m_e0[1]` (the E02 emblem path, +0x1d9fc8, 0x100 bytes).
- **Trigger:** mods only. Stock Basic.cfg: all four [SUBMARINE0..3] list RadarAntenna=3, Hydrophone=4, Radar=6 and Hydrophones_Receivers=43, so both second lookups always succeed. Needs a modded boat layout with the hydrophone (4) or radar (6) station but without the receivers (43) / radar antenna (3) station.
- **Effect:** 4 bytes (the upgrade level or 0x2b/3) written at offset 192 of the E02 path string. E02 paths are short, so the bytes land after its terminator and are invisible unless the path is longer than 192 characters (then it is cut/garbled and saved to Careers.cfg). No crash, no corruption of other members.
- **Fix:** wrap both stores in `if (comp != -1 && slot != -1)`. Stock data never takes the new branch.
- **Test:** emucheck harness on 0x00445b60 with a crafted m_comps table lacking slot 43; watch the write at CCareer+0x1da088.
- **Notes:** the audit's "silent corruption of the CCareer field before m_compCrew" is right in mechanism but the field is the unused tail of the E02 string.

<a id="sh3a-06"></a>
### SH3A-06: PageFinal::ResetAlpha indexes titles[8] with any end state

- **Verdict:** milder than the entry (only a damaged save can supply an out-of-range state)
- **Cause:** `CPageFinal::ResetAlpha` (0x00455f60) reads `titles[st - 0x4e]` with `st = m_career->m_1fea58`; the single-mission branch tests only `st == 0x4d`, the career branch only `st > 0x4d`, no upper bound 0x55.
- **Trigger:** the page is opened only when `m_1fea58 >= 0x4d` (PageGame.cpp:275). Every writer keeps it in 0x4d..0x55: Game.cpp:1490/1493 and PageSaveInGame (0x4d / 0x55), UpdateReports (0x52, 0x4d), Classify (`2*a + 0x4e/0x4f` with a = atSurface 0/1, 0x53, 0x54, default 0x55). The only other source is `SerializeInt(&m_1fea58)` (gameinfo.cpp:5747): a damaged / edited save with a value > 0x55 opens the page with a wild index. No script path sets it.
- **Effect:** a stack read past `titles[]` used as a string id; GetString of a garbage id can return NULL or a wrong text, and a NULL into the title can crash when drawn.
- **Fix:** `if (st < 0x4e || st > 0x55)` use a neutral title (e.g. string 0x239) instead of indexing. Never taken with valid states.
- **Test:** emucheck on 0x00455f60 with m_1fea58 = 0x60; native unit test of the clamped index.
- **Notes:** the audit's "mission ending through a script event before UpdateReports set an end state" is not possible: the page is only entered with a state >= 0x4d.

<a id="sh3a-12"></a>
### SH3A-12: InitQualificationFlags writes a byte at an offset taken from the crew file

- **Verdict:** confirmed (edited / damaged crew files only)
- **Cause:** `InitQualificationFlags` (0x0043ebb0) does `g_crew[i].m_da[g_crew[i].list[j]] = false;` (officers, j < count < 3) and `crew[j].m_da[crew[j].list[0]] = false;` (petty officers). `list[]` (+0x6c) is `m_qual[]`, loaded from "Qualification%d" (gameinfo.cpp:958/4744) with no range check; `m_da` is a 9-entry mask at +0xda of the 0xe4-byte SCrewRec. The index is a raw int, so the written byte is `&rec + 0xda + q`.
- **Trigger:** a crew file whose Qualification value is outside 0..8 (hand edits, crew tools, mods that add qualifications). The game itself only stores qualification ids 0..8. Runs at the end of every career patrol (`StartNewPatrol`).
- **Effect:** q in -0xda..-1: a byte of the same record cleared (quals[], m_d0, m_cc, head/face ...); q >= 9: bytes of the following records cleared (q = 10..19 is the record's own pad / next record's name); huge values: AV (CTD). The cleared bytes are saved with the next crew file.
- **Fix:** `int q = list[j]; if (q >= 0 && q < 9) m_da[q] = false;` at both sites. Valid files unchanged.
- **Test:** emucheck on 0x0043ebb0 with g_crew[0].list[0] = 20 and a byte watch on record 1; native unit test.
- **Notes:** NrQual itself is unbounded at load (writes `m_qual[k]` for k < NrQual into the following fields); that is the known NrQual consumer issue, not this entry. Related SH3A-46 (Grad / Index).

<a id="sh3a-13"></a>
### SH3A-13: CGame::SetupSlot indexes stack tables with the crew file's grade and medal values

- **Verdict:** milder than the entry
- **Cause:** `CGame::SetupSlot` (0x00403580): `int modes[9][2]; int a = modes[mode][0];` with `mode = g_crew[..].grade` ("Grad", unbounded), and `int map[9]; ctl->DrawRank(map[part], arg)` with `part = list[4 + j]`, where only -1 is skipped. Out-of-range values read neighbouring stack words.
- **Trigger:** crew file with Grad outside 0..8 or a model-part/medal index outside -1..8 (edits, mods with more ranks). Not reachable with game-written files.
- **Effect:** `CCrewFigure::DrawRank` (ConfigureMan.cpp:38) only formats `"RANK %d"` and looks it up in the ranks ini: a garbage rank number normally has no section and draws nothing; a small garbage value draws a wrong badge. An access violation needs a huge index (stack read far past the frame, |mode| in the millions). So the realistic effect is a missing or wrong insignia, not a CTD.
- **Fix:** `if (mode < 0 || mode > 8) mode = 0;` (or skip the rank badge) and `if (part < 0 || part > 8) continue;`. Valid data unchanged.
- **Test:** emucheck on 0x00403580 with grade = 12 and list[4] = 20 and a stub DrawRank recording its arguments.
- **Notes:** same class as SH3A-46 (barracks) - best fixed once at crew-file load by clamping Grad, plus local guards. DrawRank's `u[rot % 4]` with a negative "Rot" in the ranks ini is a separate data-side read.

<a id="sh3a-23"></a>
### SH3A-23: Career tables: patrol and career slot counts assumed equal; Size=0 from a truncated Patrols.cfg

- **Verdict:** confirmed (damaged / mismatched career files; out-of-memory part is real but needs very long careers)
- **Cause:** `CGameInfo` init (gameinfo.cpp:438-451) sizes `m_patrols[111][m_nPatrols]` from Patrols.cfg [INIT] Size and `m_careers[111][m_nCareerSlots]` from Careers.cfg [INIT] Size, each defaulting to 75 only when the file is missing and to 0 when the file exists without the key. `StartNewPatrol` (0x004434a0) grows both only when `m_curPatrol >= m_nPatrols` and copies `GIC()->m_nPatrols * sizeof(SCareer)` out of career buffers that hold `m_nCareerSlots` records; `RECS` / `PATS` (`m_careers[career][patrol]`, `m_patrols[career][i]`) are bounded only by m_nPatrols. EngAlloc results are not tested before memcpy.
- **Trigger:** a Patrols.cfg or Careers.cfg truncated by the in-place SaveFile (KNOWN) or restored from another state, so Size differs or is 0. Out of memory: SPatrol is 0x6dd8 bytes, so the tables already take 111 x 75 x 0x6dd8 = ~234 MB at start, and the first growth holds tmp (100 slots) + new (100 slots) = ~595 MB of patrol records at its peak (in a 2 GB non-LAA process together with the game's other memory); this happens at the 75th patrol of the profile.
- **Effect:** Size mismatch: heap over-read in the memcpy and heap overflow on every career-record write past m_nCareerSlots (CTD, corrupted Careers.cfg); Size=0: a zero-length table (EngAlloc(0) gives NULL), the first patrol access faults. Allocation failure: memcpy to NULL, CTD at patrol end.
- **Fix:** at load `if (Size <= 0) Size = 75;` and use `max(m_nPatrols, m_nCareerSlots)` for both tables; in StartNewPatrol copy each table with its own old count, test every EngAlloc and grow directly (alloc new, copy, free old - no tmp round trip) to halve the peak. Matching files behave as before.
- **Test:** crafted profile with Patrols.cfg Size=100 and Careers.cfg Size=75 (or no Size key); native/emucheck run of StartNewPatrol at m_curPatrol = 75.
- **Notes:** the audit's ~575 MB used 0x73a8 as the record size; sizeof(SPatrol) is 0x6dd8 (GameShared.h:75), sizeof(SCareer) 0x5d0, and the peak is tmp + new (200 slots), ~595 MB. The double copy through `tmp` is what doubles the peak.

<a id="sh3a-27"></a>
### SH3A-27: Attack map tube names: fixed 6 entries, loop bound is the boat's tube count

- **Verdict:** confirmed (mods only)
- **Cause:** `CPageAttackMap::UpdateTubeNames` (0x00474550): `for (i = 0; i < tdc->GetTubeCount(); i++) sprintf(m_tubeNames[i], ...)` with `char m_tubeNames[6][0x40]` at +0x150; GetTubeCount returns `m_pTubes->m_nTubes` (fore + aft tubes from Basic.cfg [SUBMARINE_AMMO]; the cfg tables allow 10 fore + 2 aft).
- **Trigger:** a modded boat with 7 or more tubes, every frame while the attack map is open. Stock boats have at most 6.
- **Effect:** the 7th name overwrites `m_marker` (+0x2d0) with text; the next `UpdateMarker` dereferences it: CTD. The 8th and later names write past the page object into the heap.
- **Fix:** loop to `min(tdc->GetTubeCount(), 6)`. Boats with <= 6 tubes unchanged (names past 6 are never displayed anyway).
- **Test:** emucheck on 0x00474550 with a stub TDC reporting 8 tubes; check the bytes at +0x2d0.
- **Notes:** none.

<a id="sh3a-28"></a>
### SH3A-28: PageAwards indexes m_medals[medal - 1] with any value from Careers.cfg

- **Verdict:** milder than the entry
- **Cause:** `CPageAwards::ShowAwards` (0x00464a60): for each `g_PlayerMedals[k] != -1`, values >= 6 set `m_medals[5]->m_current = v - 6` and `SetLabelString(v + 0x6c6)`, other values do `m_medals[v - 1]->m_state = 1` with no lower bound. `m_medals[6]` is at +0x110, preceded by `m_date` (+0x10c), `m_108` (+0x108) and the MenuPage base.
- **Trigger:** g_PlayerMedals comes from Careers.cfg "Medal%d" (default -1 when the key is missing, gameinfo.cpp:3216/3354) and from the career records. 0 only from a hand-edited / tool-written file (the all-zero initial array is replaced when the career is loaded, before this career page can open). Values >= 6 are the legitimate higher medal steps; very large ones need edits.
- **Effect:** 0 -> `m_date->m_state = 1`, -2 -> `m_108->m_state = 1`: both valid MenuItems, so only a stray visible control, no corruption. <= -3: `m_state` written through a base-class field taken as a pointer (memory write / AV). Very large values: `m_current` far past the bitmap frames, read out of bounds when drawn, and a wrong label id.
- **Fix:** accept only 1..5 for `m_medals[v-1]` and the frame range of m_medals[5] for >= 6; skip others. Valid data unchanged.
- **Test:** emucheck on 0x00464a60 with g_PlayerMedals[0] = -5 and = 1000.
- **Notes:** the audit's "0 writes through an arbitrary member pointer" is wrong for 0 and -2 (valid MenuItem pointers).

<a id="sh3a-36"></a>
### SH3A-36: Several menu flotilla tables hold 8 entries while the data allow 10 (or any number)

- **Verdict:** worse than the entry (9-10 flotillas also reach past the page object), mods only
- **Cause:** Flotilla.cfg [Flotilla] NbFlotilla is read unbounded (gameinfo.cpp:3933) into `m_nbFlotilla` / `m_nbFlotilla2`, while `SFlotillaCfg m_flotillas[10]` (+0x236358) and `m_flotList[10]` (+0x1fe9dc) have 10 entries and CPageCareerMain's `m_248[8]`, `m_268[8]`, `m_288[8]`, `m_2b0[8]` are indexed with `id - 0x386` (PlaceFlotilla 0x44f060, HideDuplicateFlotillas 0x44ee70, UpdateFlotillas 0x44f700). `UpdateCareerAfterDays` writes `m_flotList[n]` and `m_flotList[i] = -1` up to m_nFlotillas.
- **Trigger:** a flotilla mod with NbFlotilla >= 9 (stock and GWX have 8), on the career-start page and on every career date update.
- **Effect:** flotilla index 8/9: `m_268[8..9]` alias `m_288[0..1]`, `m_288[8..9]` are `m_2a8` / `m_2ac`, `m_248[8..9]` alias `m_268[0..1]` (wrong buttons moved / retexted), and `m_2b0[8..9]` read past the end of the 0x2d0-byte page object: a heap word used as a MenuItem pointer and written (`m_state = 1`, MoveTo): heap corruption or CTD. NbFlotilla >= 11: the loader writes `m_flotillas[10+]` and `m_flotList[10+]` over the following CGameInfo fields.
- **Fix:** clamp NbFlotilla to 8 at load (the page has 8 button sets; also 10 for the data tables), with a log line; or give the page 10 entries per array and bound every index (`idx < 8`). With 8 flotillas nothing changes.
- **Test:** crafted Flotilla.cfg with NbFlotilla=10 in a test data folder; emucheck of PlaceFlotilla with id 0x38f checking writes stay inside the object.
- **Notes:** reconstruction view: SH3/GameShared.h:424 declares `int m_flotList[8]` while gameinfo.h:571 (and the loops `i < 10`) use 10; the extra two ints fall in `_pad_1fe9fc`, so the matched build is right but the view should be `[10]` (same class as SH3A-61).

<a id="sh3a-38"></a>
### SH3A-38: RecoverCrew overflows its list[25] stack array into the return address (CTD)

- **Verdict:** confirmed
- **Cause:** `CPageBarracks::RecoverCrew` (0x00427bc0) collects into `int list[25]` (esp+0x18, so list[25] is the return address): the fit members of `g_CrewRanges[cat]` (up to the hard-coded quota, gameinfo.cpp:6024-6028), the category's officer (`OfficerSlot`), for cat 2 two more officers, and, when `g_541c6c == cat`, the damage-control records `0x6d .. 0x6d + quota[11]` plus post 11. No count limit. Hard-coded quotas (cat6 / DC): Type II 14 / 8 -> max 14+1+8+1 = 24 (fits); VII and IX 16 / 10 -> 28; XXI cat 6 and 7 = 16, DC 12 -> 30.
- **Trigger:** Type VII, IX or XXI with the damage-control team working in a crew-quarters compartment (cat 6, or 7 on XXI) while that compartment's bunks and the DC team are (nearly) full and fit, and the compartment takes casualties (UpdateCompartment -> RecoverCrew). Needs 26+ fit men in the list: plausible in a full late-war crew during heavy damage; normal play, low frequency.
- **Effect:** list[25] = a record index (e.g. 11 or 0x6d+k) overwrites the return address; `ret 8` jumps to a tiny address: CTD. list[26..27] overwrite the arguments (unused after).
- **Fix:** `int list[64];` (13 + 16 + 3 + 12 + 1 < 64 for every boat), or `if (count < 25)` before each store. Without overflow the selection is identical.
- **Test:** emucheck on 0x00427bc0 with a crafted g_Crew (16 fit men in cat 6, 10 fit DC, g_541c6c = 6, g_CampaignMode = 1) and n = 1: the original faults at ret, the fix returns.
- **Notes:** the DC loop's wrong start 0x6d instead of g_CrewRanges[11].first is SH3A-39 (B); with the fix both stay as they are. The audit's 26/28 vs 28/30 counts: with the hard-coded quotas the maxima are 28 (VII/IX) and 30 (XXI).

<a id="sh3a-46"></a>
### SH3A-46: Crew-file Grad and officer Index used unchecked as table indices in the barracks

- **Verdict:** confirmed (edited / damaged crew files only)
- **Cause:** `grade` ("Grad", gameinfo.cpp:942) indexes the 9-entry g_CrewData float tables (`g_56f1b4[grade]`, `g_56f244[grade]`, the Train factors) and `MenuStr(grade + 0xa0)` in ClampFatigue, Train, ShowWatchCrew, CrewSkill, ShowQualPage, ShowCrewDetails, ResetCrewStats; `m_34` ("Index", gameinfo.cpp:939) indexes `g_OfficerFaces[52][256]` in `LoadOfficerFaces` (0x00413710) for all 13 posts, also empty ones (`m_91c[i] = g_Crew[i].m_34` without an id test).
- **Trigger:** a crew file with Grad outside 0..8 or an officer Index outside 0..51 (hand edits, tools, mods with more ranks or more faces). The game writes only valid values; empty posts keep the Index of their last occupant (valid).
- **Effect:** mildly out of range: wrong morale/fatigue limits (reads neighbouring floats) and a wrong face path (reads the next .data strings); large or negative: access violation (CTD) when the barracks open; `sprintf("%s", g_OfficerFaces[huge])` faults.
- **Fix:** clamp at crew-file load (`grade` to 0..8, `m_34` to 0..51), plus a guard in LoadOfficerFaces. Valid files unchanged.
- **Test:** crafted crew .cfg with Grad=20 and Index=500; emucheck on 0x00413710.
- **Notes:** same class as SH3A-13 (Game.cpp SetupSlot); one load-time clamp fixes both. The portrait frame count (faces >= 32) is SH3A-48 (B).

<a id="sh3a-49"></a>
### SH3A-49: DistributeRecruits can call MoveToCategory(-1): wild pointer write (CTD)

- **Verdict:** confirmed (mods with larger crews only)
- **Cause:** `DistributeRecruits` (0x0042e4b0) tries `cats[11] = {6,7,5,3, 0|8, 1,2, -1|9, 10,11, -1}` with `t < 11`, so after every real category refused it calls `MoveToCategory(-1, i, true)` (t = 10; t = 7 on boat classes 0 and 3). MoveToCategory (0x00428140) then reads `g_CrewLimits[-1 + mode*12]` and `g_CrewRanges[-1]`, may copy the man into that "range" and set his record id -1, writes `m_30[-1]` and dereferences `m_1300[-1]` (the float m_12e4[6] used as a pointer).
- **Trigger:** MoveToCategory fails only when the category is at its quota or has no free record (CanUseSlot never refuses cats 6/7/5/3). Quotas are hard-coded (gameinfo.cpp:6024-6028), e.g. VII: 16+8+14+8+6+2+3+3+4+10 = 74 non-bridge slots against a stock maximum of 46 PO+seamen (Basic.cfg NrMaxPO 16 + NrMaxSeamen 30); II: 41 against 23. So stock crews can never fill them; a mod that raises NrMax* above the quotas can.
- **Effect:** crew member lost and a write through a garbage pointer: CTD when manning / clearing the bridge or guns (ClickCategory, drops).
- **Fix:** `if (cats[t] < 0) continue;` in the loop (and `if (cat < 0) return false;` at the top of MoveToCategory). Stock behaviour unchanged.
- **Test:** emucheck on 0x0042e4b0 with all categories at quota; native unit test of MoveToCategory(-1).
- **Notes:** none.

<a id="sh3a-58"></a>
### SH3A-58: Indices past their tables in UpdateCrew / RefreshPage / ResetCrewState

- **Verdict:** confirmed (zone part mods only; touched[11] harmless in the matched build)
- **Cause:** (1) `UpdateCrew` (0x00435b30) reads `g_566898[type]` (g_reportIdx[200]) before the `type < 200` test; for type >= 200 that reads `g_566960[type - 200]` (the table starts right after), and the value (up to 43) is then used as category index into `m_2714[19]`, `m_2760[11]`, `m_74[]`, `g_officerTrainTime[11]` and career +0x1da43c. (2) `RefreshPage` (0x00438c10) sets `m_35d8 = 12` when no `g_subAmmoCfg` entry matches; `ShowCategoryInfo` (0x0042e800, line 7380) reads `g_subAmmoCfg[12].m_foreTubes` (past the 12-entry array). (3) `ResetCrewState`: `bool touched[11]` written at index 11 (MapRankIndex of posts 11/12, GetCategoryUsed of DC records), and `ApplySkill` never runs for category 11.
- **Trigger:** (1) a Zones.cfg with zone ids >= 200 (stock ids end at 191). (2) a boat type/version without a [SUBMARINE_AMMO] entry (mods; same root as SH3A-20). (3) every port reset with a DC officer or DC records lost.
- **Effect:** (1) gauge / icon writes through wrong controls or past arrays (corruption, possible CTD); (2) a garbage tube number in the damage text (read only); (3) one byte past the array, in frame padding in sh3.exe (no effect); in a rebuild with another layout a neighbour byte.
- **Fix:** test `type >= 200` first (skip the zone); clamp m_35d8 (skip the tube text when 12); `bool touched[12]` (leave the ApplySkill loop at 11 to keep behaviour). Stock unchanged.
- **Test:** crafted Zones.cfg with a zone 205 in a test data folder; emucheck on 0x00435b30.
- **Notes:** (3) is latent like SH3A-61.

<a id="ge-01"></a>
### GE-01: LowRender pushes local lights into sCamera::lights[20] without a bound

- **Verdict:** confirmed (needs a light-heavy scene; not seen in stock)
- **Cause:** `sCamera::LowRender` (KERNEL 0x10012c90): `if ((obj->_unk_0xae & 1) && obj->IsKindOf(0xb)) { lights[nLights] = (sLight *)obj; nLights++; }` with `sLight *lights[20]` at +0x10C directly followed by `int nLights` at +0x15C. The global lights (Message(1000)) can already fill all 20. Lights without flag 0xae&2 are popped after their own subtree (`nLights != firstLight`), flag-2 lights stay for all following siblings and are popped only at `!--RenderDepth || (flags & 2)`, so the stack holds global + path + earlier flag-2 sibling lights.
- **Trigger:** more than 20 simultaneously stacked lights: many local/flag-2 lights in one sibling chain (harbour/city lights, flares, searchlights, light-heavy mod models) on top of the global lights. Stock scenes evidently stay below (no known crash report), so mods are the realistic source.
- **Effect:** the 21st push writes the light pointer into `nLights`; `nLights++` makes it pointer+1, and the light loop `for (i < nLights)` and the pops (`LIGHT_OFF(lights[nLights])`) read far out of bounds: CTD, or LightSlots writes through garbage.
- **Fix:** `if (nLights < 20)` around the push. The pops compare against `firstLight` (taken before the push), so a skipped push needs no matching change. Scenes with <= 20 lights are rendered identically (lights past 20 are just not applied).
- **Test:** native harness on LowRender with a scene of 25 flagged sLight siblings (or emucheck of 0x10012c90 with a stub hierarchy), checking nLights stays <= 20.
- **Notes:** `firstLight` is an `unsigned char` copy of nLights, fine with the bound.

<a id="ge-22"></a>
### GE-22: SetStageState reads past ArgSource[5] for argument codes 5..15

- **Verdict:** confirmed (no stock material known to use codes > 4)
- **Cause:** `SetStageState` (KERNEL 0x10011710): `ArgModifier[v >> ArgShift[i]] | ArgSource[v & 0xf]` indexes the 5-entry `ArgSource` (texture, tfactor, diffuse, current, specular) with a 4-bit field of the material's stage word (+0x60). Codes 5..15 read the following .data: `sCamera::MaxColor` (0x3f800000), `nCullMode`, `bZWriteEnabled`, `LineColor`, `FuncMap[]` ... as D3DTA_ values.
- **Trigger:** a material (.dat) whose stage combiner uses a source code above 4: hand-made or tool-made mod materials. Read only.
- **Effect:** an undefined texture-stage argument (wrong colours / black, or the device rejects the state). No crash.
- **Fix:** map `(v & 0xf) > 4` to D3DTA_CURRENT (or clamp to 4). Codes 0..4 unchanged.
- **Test:** native unit test of the argument mapping for codes 0..15.
- **Notes:** `ArgModifier[v >> ArgShift[i]]` has the same kind of unchecked index; check its table size when fixing.

<a id="krn-05"></a>
### KRN-05: scene chunk counts are not bounded by the chunk size

- **Verdict:** confirmed (needs damaged or modded data)
- **Cause:** Kernel/Load.cpp: (1) Answer case 4 loops `for (k = 0; k < (int)d[10]; k++)` over material IDs and then `d += 11 + d[10] * 2; d += *d + 1;` with no test against `size`; (2) the sector case tests only the start `(char *)d < data + size` and then loops `k < (int)d[-1]` visible-sector IDs; (3) sGeometry::Load takes `numVertices = *(int *)(data + 9)` and `numFaces = *(int *)data` and memcpy's/loops them with no relation to `size`, and the face vertex indices `s[0..2]` are stored unchecked and later used as `vertices[faceIndices[i][k]]` (ComputeNormals, draw lists, collisions); (4) sObject::Load computes `n = min(*c, numVertices)` but then copies `for (i = 0; i < geometry->numVertices; i++, c++)`, ignoring n, so a colour count smaller than the vertex count reads past the chunk.
- **Trigger:** corrupted or hand-edited .dat/.sim/.zon files, or exporters writing inconsistent counts. Stock data is consistent; mod tools (S3D) occasionally produce mismatched vertex colour counts.
- **Effect:** heap over-reads (CTD when they hit an unmapped page, else garbage colours/geometry); a face index >= numVertices gives wild reads in normals and draw-list building; a huge count can make the `new` allocation fail -> NULL (KRN-10) -> CTD. Writes go only into blocks sized from the same counts, so no direct overwrite except through the material loop which writes pointers in place into the chunk buffer (d[11+k]) past its end when d[10] is too large: that is a heap overwrite.
- **Fix:** pass `size` down and validate each count against the remaining bytes (reject the chunk, return 0); in sObject::Load loop to `n` (identical result whenever the counts agree, which is the stock case); clamp/reject face indices >= numVertices in sGeometry::Load.
- **Test:** crafted .dat files (one per count) loaded through an emucheck harness on Answer / sGeometry::Load (0x10009d60) / sObject::Load (0x10009600) with a guard page after the chunk buffer; stock files must load byte-identically (compare the built geometry).
- **Notes:** the material loop overwrite (point 1) is worse than "over-read" in the audit. K-TMAP is the same class in the TMAP block. Related KRN-14 (stale chunk data).

<a id="krn-08"></a>
### KRN-08: sKeyController::Action key search runs below key 0; equal key times divide by zero

- **Verdict:** milder than the entry (no hang from a NaN time; below key 0 is usually a short over-read)
- **Cause:** Kernel/Kernel.cpp sKeyController::Action (0x10004690): `int k = KMAX(0, KMIN(last, lastKey)); for (;;) { if (k < last && keyTimes[k] <= dt) { if (keyTimes[k + 1] >= dt) break; k++; } else k--; }` has no lower bound. When the clamped time `dt` is below `keyTimes[0]` (first key not at t=0), k becomes -1 and the test reads `keyTimes[-1]` (the heap block header read as a float); it stops there if that float <= dt (keyTimes[0] >= dt holds), else keeps going down. Then `ComputeValue(k, (dt - keyTimes[k]) / (keyTimes[k + 1] - keyTimes[k]))` uses that k. Second defect: the divisor is 0 for two keys with the same time when dt equals that time (typically a duplicated last key with dt clamped to len): 0/0 = NaN.
- **Trigger:** animation data from mods/exporters whose first key is after t=0, or with duplicate key times (a duplicated end key is common in exported tracks). Stock tracks are expected to start at 0; not verified for every file.
- **Effect:** k = -1 (usual case): ComputeValue reads `keyValues[-1]` (and `cache[-4]` for sQuatController), i.e. an over-read before the blocks, and writes a garbage value to the target for times before the first key. A longer walk (header float NaN or > dt) can read far below and fault (CTD). The 0/0 case writes NaN into the animated value (object vanishes, NaN transform propagation). The audit's "a NaN time walks memory until it faults" is wrong: `KMIN(NaN, len)` gives len and `KMAX(0, len)` gives len (all compares with NaN are false), so a NaN time is clamped to the end.
- **Fix:** before the loop clamp k to 0 when `dt <= keyTimes[0]` and never decrement below 0 (key 0's value, t = 0); compute `span = keyTimes[k+1] - keyTimes[k]; t = span > 0 ? (dt - keyTimes[k]) / span : 1.0f`. Tracks starting at 0 with strictly increasing times are unaffected.
- **Test:** native unit test of Action with a sFloatController with keys {0.5:1, 1.0:2} at time 0.1, and {0:1, 1:2, 1:3} at time 1; emucheck on 0x10004690 with the same data to confirm the original's k = -1 path.
- **Notes:** related KRN-09 (same controllers) and K-Controllers (NaN from equal values in ComputeValue).

<a id="krn-09"></a>
### KRN-09: key controllers with 0 or 1 keys read past their keys; sQuatController's cache is NULL

- **Verdict:** confirmed
- **Cause:** Kernel/Kernel.cpp sQuatController::Load (0x10004dc0): `cache = new float[(keyCount - 1) * 4]`. keyCount 1 gives EngAlloc(0), which returns NULL (Object.cpp: `if (size) ...; return p` with p = 0). sQuatController::Reset (0x10004f50) then calls `ComputeValue(0, 0)`, which reads `c[3]` with `c = cache` = NULL and `q[1]` past the single key; with `flags & 0x80` it also reads `q[1]` and calls `InitCacheData(0)`, writing into the NULL cache. keyCount 0 gives `(0 - 1) * 4` = -4 floats, a 0xFFFFFFF0-byte request, malloc failure, then KRN-10. Every other key controller's Reset ends with `ComputeValue(0, 0)`, which reads key index 1 (`keyValues[1]`) with a single key: heap over-read.
- **Trigger:** a rotation track with one key (a static pose exported as a track) in a .dat; a 0-key track already crashes in Load. Reset is not called at load (key controllers are class 0x12 and Answer returns before Reset); it comes from a later controller Reset (game Reset message, re-arming an animation). Mods: plausible; stock: not checked.
- **Effect:** NULL read, CTD at reset for quaternion controllers; NULL write with flag 0x80. Other controllers read 4-16 bytes past keyValues and compute `0 * garbage + 1 * key0` with t = 0 (correct unless the garbage is inf/NaN, then NaN).
- **Fix:** in Load allocate the cache only when `keyCount >= 2` (reject keyCount 0); in each Reset/ComputeValue use key 0 directly when `keyCount < 2` (Action already returns for keyCount < 2). Controllers with 2+ keys unchanged.
- **Test:** native unit test: sQuatController loaded from a crafted 1-key record, then Reset(); emucheck on 0x10004f50 with the same object (the original faults reading NULL+0xc).
- **Notes:** depends on KRN-10 (EngAlloc(0) = NULL). Related KRN-08, K-Controllers.

<a id="krn-45"></a>
### KRN-45: SdMusic indexes music states and tracks without bounds or NULL tests

- **Verdict:** confirmed (only with a modified or missing music.cfg)
- **Cause:** SH3Sound/SdMusic.cpp: Action (0x10004850) reads `States` (`m_nStates = ini.GetPrivateProfileInt("STATES", "States", 0)`) and allocates `m_pStates` only when > 0; it then does `if (m_nOldState < 0) { m_nState = 0; ... StartLoad(); }` regardless. StartLoad (0x10004540) and Switch (0x10004160) use `m_pStates[m_nState].m_nTracks` / `.m_pTracks[m_nTrack]` unchecked: NULL m_pStates when States=0/missing; `m_nState = m_nNewState` from GetState, which returns state indices up to 7 (state 8 "JOY" index 7, state 6/7 ...) with no test against m_nStates; a state with `Tracks=0` has `m_pTracks = 0` and m_nTrack = 0, then `strcmp(..., m_pTracks[0])` / `strcpy(m_Load.m_szFile, m_pTracks[0])` read NULL.
- **Trigger:** a music.cfg removed, emptied, cut to fewer than 8 states, or with a state set to Tracks=0 (a common way to disable music in mods). Stock music.cfg has States=8 and every state has tracks (checked: [BEGIN] 3, [NORMAL] 5, [BATTLE] 6, ...), so stock is safe.
- **Effect:** CTD in the first 3D frame (NULL m_pStates) or when the game situation maps to a missing state; heap over-read for an index >= m_nStates.
- **Fix:** in Action/StartLoad/Switch return when `!m_pStates || m_nState >= m_nStates || m_pStates[m_nState].m_nTracks <= 0` (keep the current track); clamp GetState's result. Stock config unaffected.
- **Test:** crafted music.cfg variants (missing, States=0, States=3, Tracks=0) with a native harness of SdMusic::Action/StartLoad; in-game: disable music via such a config and enter a mission.
- **Notes:** the "disable music" use case is the realistic trigger; the in-game "Music" option (message 0xB0B19459) does not avoid it because StartLoad runs regardless.

<a id="k-tmap"></a>
### K-TMAP: sGeometry::Load TMAP chunk: signed texture-set number only tested `< 4`

- **Verdict:** confirmed
- **Cause:** Kernel/Load.cpp sGeometry::Load (0x10009d60), 'TMAP' block: `int k = *data++ - 1; if (k < 4) { if (!GEO_TEXIDX(this, k)) GEO_TEXIDX(this, k) = new ...[numFaces * 6]; for (...) *(sTri16 *)GEO_TEXIDX(this, k)[GEO_ORDER(this)[i]] = *(sTri16 *)data; }`. `*data` is a signed char, so a set byte of 0 gives k = -1 and 0x80..0xff give k = -129..-2: all pass `k < 4` and index the GEO_TEXIDX array (sGeometry fields before `_unk_0x48`) out of bounds. Also `sets = data[4]` (signed) and the block length is not checked against `size`.
- **Trigger:** a damaged or mis-exported model with a TMAP set number 0 or >= 0x80 (valid files use 1..4; stock files are consistent).
- **Effect:** k = -1..-n reads a neighbouring sGeometry field as a pointer: if non-zero (e.g. a vertex array pointer), 6-byte index triples are written over that array (memory corruption); if zero, a new array is stored into that field (field corruption, leak). Large negative k reads/writes outside the object (heap corruption, CTD).
- **Fix:** `if (k >= 0 && k < 4)` (k >= 1 would also be fine since set 1 is the base set, check the file format; keep k = 0 as today) else skip the block (`data += numFaces * 6`), plus a bound against `size`. Valid sets unchanged.
- **Test:** crafted .dat with a TMAP set byte 0 and 0x90 loaded through an emucheck harness of 0x10009d60 (watch writes outside the sGeometry/its arrays).
- **Notes:** K2. Same class as KRN-05.

<a id="k-glireadtga"></a>
### K-gliReadTGA: no bounds checks of header sizes / RLE runs; palette index not checked; colour-map offset bug

- **Verdict:** milder than the entry (over-reads only; the writes are bounded)
- **Cause:** Kernel/tga.cpp gliReadTGA (0x1001bf50) receives only `char *data` (no size): it trusts idLength, width x height, colour-map index/length, and reads rows with std_read (`memcpy(buf, *src, datasize * nelems)`) or rle_read (`count = *(*src)++` etc.) with no end-of-buffer test. The colour map is `memset(cmap, 0, index * 3); memcpy(cmap, data, length * 3)` (copied to offset 0 instead of `index`, and the BGR swap loop runs `j = index .. length*3`), i.e. misplaced colours, Kilgard's original bug. TEXMGR_dx.CPP sTexture::Load case 3 then reads `img->cmap + img->pixels[i] * 3` with no test that the index < cmapEntries. All writes go to blocks sized from the same header (pixels = outbytes*w*h, statebuf = 128*datasize, cmap = (index+length)*3), so I found no out-of-bounds write.
- **Trigger:** a truncated or malformed .tga texture (damaged mod files, bad converters); a paletted TGA whose pixels use indices beyond the map length.
- **Effect:** heap over-read past the file buffer (CTD if it crosses into unmapped memory, otherwise garbage pixels); wrong colours for maps with a first index > 0.
- **Fix:** pass the buffer size from sTexture::Load (dataSize / the file size held by the caller) and check header + idLength + colour map + pixel data (std) or each packet (RLE) against it, returning 0 on overrun; clamp palette indices to cmapEntries - 1. Leave the colour-map offset bug and the dead `bpp != 15` (15-bit TGAs rejected) as they are, since fixing them changes how existing textures look (B).
- **Test:** emucheck on 0x1001bf50 with crafted TGAs (short file, RLE run past the end, palette index 255 with a 16-entry map) placed before a guard page; regression on all stock .tga files: identical decoded pixels.
- **Notes:** K5. The table's "out-of-bounds reads/writes" overstates the writes.

<a id="a2-exe-05"></a>
### A2-EXE-05: The save list still wrote past its 100 slots at the 100th save

- **Verdict:** ours: the stage-2 fix GW-GetSavedFilesPerPatrol was incomplete; the overflow itself is the original's (found by audit 2, confirmed by reading; corruption, low likelihood).
- **Cause:** `CGameInfo::GetSavedFilesPerPatrol` (game/gameinfo.cpp) lists the saves of a patrol into `m_saves`, 100 slots of 32 bytes. The stage-2 check let a file name of up to 47 characters through, and the next statement still copied the whole `crew_config_<name>.cfg` into the 32-byte slot before the shortened name replaced it. For slots 0..98 the extra bytes land in the next slot (harmless, overwritten). For slot 99 up to 16 bytes go past the array.
- **Trigger:** 100 or more saves in one patrol folder, the 100th listed having a save name of 16 to 31 characters.
- **Effect:** the bytes behind the array are overwritten: the event count (rewritten after the loop), the "rank changed" and "days in base" values of the patrol data, and 4 bytes of the next record or of the heap.
- **Fix:** with the fixes on, the name is cut from the found file name (`fd.name + 12`) into a local with `StabCopy` and stored from there (gameinfo.cpp:4836); the slot never holds the long name. The stored name is the same as before. Enabled=0: the two original `strcpy`.
- **Test:** by reading. The existing FileManager / Stability native tests do not cover this function; not run in the game.
- **Notes:** part of the save-list entry GW-GetSavedFilesPerPatrol (GROUNDWORK.md section 4, [FIX_STATUS.md](FIX_STATUS.md)).

<a id="a2-exe-13"></a>
### A2-EXE-13: The ammunition page still wrote past its table for a gun id of 11 or more

- **Verdict:** original 1.4b bug; the stage-2 fix SH3B-39 bounded only the lower side (found by audit 2, CONFIRMED, nit).
- **Cause:** the ammunition page (SH3/Pages/PageShell.cpp) adds each mount's shells into a table of 11 rows indexed by the gun's type id. SH3B-39 guarded the index only with `>= 0` (the "no gun" value -1).
- **Trigger:** a mod gun with an id above 10. Stock ids are 0..10.
- **Effect:** a write past the table: id 11 lands in the member behind it, ids of 20 and more reach a pointer array of the page.
- **Fix:** the six guards are `(unsigned)m_288[k].m_type < sizeof(m_300) / sizeof(m_300[0])` (PageShell.cpp:514, 521, 528, 535, 542, 549). Under [Stability] Enabled; Enabled=0 runs the unguarded original.
- **Test:** by reading. Not run in the game (needs mod data).
- **Notes:** parent entry: [SH3B-39](#sh3b-39).

<a id="a2-exe-14"></a>
### A2-EXE-14: The boat price shown on the U-boat page read past the boat table (sibling of SH3B-26)

- **Verdict:** original 1.4b bug; a sibling site that the stage-2 fix SH3B-26 left (found by audit 2, CONFIRMED, nit).
- **Cause:** `ShowCampaign` (SH3/Pages/PageUboat.cpp) does the same lookup as `SetCampaign`: the boat's renown price for the career year from the `SUBMARINE_AMMO` table. The search can end with index 12 (no entry for the boat) and the year row is not limited. `SetCampaign` got the bound with SH3B-26, this site did not.
- **Trigger:** a boat without a `SUBMARINE_AMMO` entry in Basic.cfg, or a career year outside the boat's year rows. Mods only.
- **Effect:** a read past the table; a garbage price is shown. No write.
- **Fix:** the same expression as `SetCampaign`: with an entry (n < 12) the price of the year row clamped to the table's years, formatted with `StabFmtCut`; without an entry an empty price (PageUboat.cpp:2872). Under [Stability] Enabled; Enabled=0 runs the original `sprintf`.
- **Test:** by reading. Not run in the game (needs mod data).
- **Notes:** parent entry: [SH3B-26](#sh3b-26).

<a id="a2-exe-18"></a>
### A2-EXE-18: The terrain mask decoder read its count before the length test

- **Verdict:** ours: the stage-2 fix SIM-204 tested too late (found by audit 2, CONFIRMED, nit).
- **Cause:** `RleDecode16` (game/TerUtils.cpp) had `short n = *(short *)src; STAB_RETV(len < 2, -1)`: with one byte left the two-byte read came before the test.
- **Trigger:** a compressed mask stream that ends in the middle of a count (a damaged or cut data file).
- **Effect:** a read of one byte past the source block before the function returned its error; a fault only if that byte is not readable.
- **Fix:** the length test comes first (TerUtils.cpp:44). Under [Stability] Enabled.
- **Test:** by reading. Not run.
- **Notes:** parent entry: [SIM-204](#sim-204).

<a id="a2-sim-01"></a>
### A2-SIM-01: COL-08 was incomplete: a hit without zone properties still faulted, and zones of type -1 read in front of the type table

- **Verdict:** original 1.4b bugs that the stage-2 fix COL-08 did not cover completely (found by audit 2, code paths confirmed by reading). Part 2 was first held back, then redone after the sites were traced (audit2/README.md, "Zone type -1").
- **Cause:** (1) Without zone properties (`m_pZonesProps` null: a missing Zones.cfg or an empty `[Zones List]`) `ApplyDamage` (SH3Collisions/ColisionableObject.cpp) set the hit's zone type to 0 and then still called `GetArmor` and `HitDamage`, which read fields of the zone type. COL-08 had guarded the other paths, so the mission loaded and the fault came at the first hit. (2) A zone's type index is -1 by default ("no type"). Eleven sites formed `&m_pTypes[-1]` and read fields of it, i.e. the heap in front of the type array.
- **Trigger:** (1) no zone properties and a shell or torpedo hits a ship that has a zones controller. (2) In the game: none from loaded data. About 16700 stock / GWX zones have type -1 (465 .zon files scanned), but `CZonesCtrl::Load` removes every type -1 sphere and box after the collision data is built, so they collide but get no damage state. Only the editor mode (the zones "set mode" message with remove = false) keeps them.
- **Effect:** (1) a crash at the first hit. (2) For a kept type -1 zone the original read the array's element count as the damage factor (a denormal float, about 1e-43: no zone damage, deterministic) and arbitrary heap bytes for the other fields; starting an effect on such a zone would dereference the heap block header (a crash).
- **Fix:** (1) `STAB_DO(if (!props) hit->m_pZone = 0)` after the `nozone:` label (ColisionableObject.cpp:965): the hit counts as zoneless, `GetArmor` and the direct-hit branch of `HitDamage` are skipped. (2) the macro `STAB_ZONETYPE(types, type)` (ColisionableObject.cpp:61-67, DamageEffects.cpp:65-71) gives, with the fixes on and a type below 0, the static record of `StabNoZoneType()` (SH3ZonesProps.cpp:200): damage factor 0, flotability 0, not critical, not destructible, cargo 0, no effects. It is used at all eleven sites (ColisionableObject.cpp:195, 198, 626, 960, 963; DamageEffects.cpp:345, 773, 1044, 1067, 1077, 1199). Enabled=0 gives the original index.
- **Test:** by reading: the eleven sites were traced one by one (field read, reachable or not for a type -1 zone). Not run in the game. Part 1 can be checked with an empty `[Zones List]` and a gun hit on a ship.
- **Notes:** the first version of part 2 used the type's constructor defaults (damage factor 0.01), which would have made untyped zones take damage; it was disabled and replaced by the neutral record. No change for loaded data either way. The static adds 0x44 bytes to the plugin's data. `LinkTo` and `LinkZones` already tested `type < 0`. Parent entry: [COL-08](#col-08). Lesson recorded in [WRITING_FIXES.md](WRITING_FIXES.md): data that looks invalid may be normal.

<a id="a2-sim-06"></a>
### A2-SIM-06: With FixSensorStationCount off, copying a used sensor could count past the six sensor counters

- **Verdict:** original 1.4b bug; the category B fix COL-60 replaced the counting only with its switch on, and nothing bounded the switch-off path (found by audit 2, CONFIRMED, latent).
- **Cause:** the copy constructor of the sensor data controller (SH3Controllers/SensorData.cpp) does `g_nSensors[m_nSensorType]++` on a 6-entry array. After a sensor's first update its type member holds the mask `1 << type`, so the copy of a used sensor of type 3..5 increments entry 8, 16 or 32.
- **Trigger:** `[Stability] FixSensorStationCount=0` (the default is 1) with the fixes on, and a sensor that already ran is cloned. No stock path that clones a used sensor was found (broken ships use pre-made halves).
- **Effect:** an integer behind the counter array is incremented (memory corruption; since the free link the neighbours are not the original's).
- **Fix:** `else if (!StabOn() || (unsigned)m_nSensorType < 6) g_nSensors[m_nSensorType]++;` (SensorData.cpp:211). In-bounds values count exactly as the original; Enabled=0 is the original statement. The B switch is unchanged.
- **Test:** by reading. Not run in the game.
- **Notes:** player-visible part: [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-60). A2-SIM-07 (the simulation-changing B switches are per-machine settings) led to no code change: the verification found an asymmetry between players, no diverging shared state and no save effect. A2-EXE-03 (the related sh3.exe finding) holds for MIS-18, MIS-28 and MIS-31 only; the user set those three defaults to 0 (see GAMEPLAY_FIXES.md, "Default changes after the second audit").

<a id="a2-cpk-04"></a>
### A2-CPK-04: The texture-coordinate count of a geometry chunk is not checked against the chunk size

- **Verdict:** confirmed (audit 2 verification): an original 1.4b bug left at a sibling site of the stage-2 fix KRN-05, which bounded `numVertices`, `numFaces`, the TMAP sets and the NORM block.
- **Cause:** `sGeometry::Load` (Kernel/Load.cpp) reads `numTexCoords` from the chunk, then does `new char[numTexCoords * 8]` and `memcpy(texCoords, data, numTexCoords * 8)` without comparing the count with what is left of the chunk. The TMAP / NORM tag test `*(int *)data` also reads 4 bytes when fewer than 4 remain.
- **Trigger:** a malformed geometry chunk in a mod's `.dat` file. Stock files are not affected.
- **Effect:** a read past the chunk for a large count; a failed allocation or copy for a negative one: a crash while a model loads.
- **Fix:** Kernel/Load.cpp:735-739: with the fixes on, a count below 0 or larger than `(size - (texcoords start - p)) / 8` gives `numTexCoords = 0`; no TEXIDX block or coordinate copy follows and the TMAP / NORM loop is skipped (a TMAP set would index the missing coordinates). The geometry keeps its faces, normals and bounding box. :763 / :765: the block loop ends when fewer than 4 bytes are left for a tag, or fewer than 5 for TMAP's set count. The verifier's `return 0` was not used: `ComputeNormals` and `ComputeBoundingBox` would then never run for the geometry. Gated by [Stability] Enabled.
- **Test:** by reading. Not run; a test needs a hand-damaged `.dat`.
- **Notes:** related: [KRN-05](#krn-05).

<a id="gw-getsavedfilesperpatrol"></a>
### GW-GetSavedFilesPerPatrol: The list of a patrol's saves has no limit and copies file names into 32-byte slots

- **Verdict:** confirmed (original 1.4b bug, GROUNDWORK.md section 4).
- **Cause:** `CGameInfo::GetSavedFilesPerPatrol` (0x4f8f80) fills `m_saves[100][0x20]` of the patrol record from the `*.cfg` files of the patrol folder: no bound on the number, `strcpy` of the name, and the `crew_config_` prefix and `.cfg` suffix are assumed, not tested. It also leaves the working directory changed when the folder search finds nothing.
- **Trigger:** the 101st save of a patrol; a long or foreign `.cfg` file in the folder (a backup copy, another tool's file).
- **Effect:** a write past the patrol record (memory corruption); a foreign file listed as a phantom save; a write before the buffer for names shorter than 16 characters.
- **Fix:** game/gameinfo.cpp: with the fixes on at most 100 saves are listed, only names of the form `crew_config_<name>.cfg` that fit a slot (the game writes only such names); the working directory is restored. Gated by [Stability] Enabled. No format change.
- **Test:** by reading (SAVE_COMPAT_REVIEW.md). Not run in the game.
- **Notes:** audit 2 found the first version's length filter too wide (A2-EXE-05: names up to 47 characters passed and were first copied whole into a 32-byte slot); see that entry for the correction. `SortSavesByDate`'s uninitialised dates for a missing `.sav` are a separate entry.

<a id="gw-savecareergame"></a>
### GW-SaveCareerGame: The 101st in-mission save of a patrol writes past the patrol's save list

- **Verdict:** confirmed (original 1.4b bug, GROUNDWORK.md section 4).
- **Cause:** `CPageSaveInGame::SaveCareerGame` (0x4700f0) appends the new save's name to `m_saves[100]` without a bound.
- **Trigger:** 100 saves in one patrol and one more under a new name.
- **Effect:** a write past the array into the following data of the patrol record (memory corruption, later written to Patrols.cfg).
- **Fix:** SH3/Pages/PageSaveInGame.cpp:419: with the fixes on the 101st save is refused and a message box is shown. Saving over an existing name still works. Changes only a faulting case. Gated by [Stability] Enabled.
- **Test:** by reading. Not run in the game.
- **Notes:** the "save recorded before the save command succeeds" part (phantom saves) is handled by `StabCleanSaveLeftovers` and SH3B-49.

<a id="gw-loadcrewfile"></a>
### GW-LoadCrewFile: Crew-file values index tables without a bound and can divide by zero

- **Verdict:** confirmed (original 1.4b bug, GROUNDWORK.md section 4).
- **Cause:** `CGameInfo::LoadCrewFile` (0x4e0770; the same code in `LoadCrewConfig`) reads `NrQual` without a bound against `m_qual[3]`, uses `BodyIdx` as an index, and reduces the head and texture indices with `%` by model counts that can be 0; negative values stay negative.
- **Trigger:** a damaged crew file or a crew mod with such values. Files the game writes are in range.
- **Effect:** writes past a crew record (memory corruption); a divide-by-zero crash.
- **Fix:** game/gameinfo.cpp: with the fixes on NrQual is clamped to 0..3, BodyIdx to 0..1, and the head / texture indices are wrapped by `StabWrap` (no division by zero, no negative result). In-range values are unchanged. Gated by [Stability] Enabled. No format change.
- **Test:** by reading (SAVE_COMPAT_REVIEW.md: H.sie uses none of these keys). Not run in the game.
- **Notes:** audit 2 found that a related clamp of `Grad` in LoadCrewConfig also hit crew record 1, where H.sie's patch stores its own data (A2-EXE-02); see that entry.

<a id="gw-cmsglist"></a>
### GW-CMsgList::Load: The saved message lists are read with unbounded parameter counts

- **Verdict:** confirmed (original 1.4b bug, GROUNDWORK.md section 4).
- **Cause:** `CMsgList::Load` (0x4e46b0) reads `NbParam` and `Param%d` from a save's message-list file and uses them as counts and indices for `m_param` / `m_val` / `m_ogg`, which hold 7 entries.
- **Trigger:** a damaged or hand-edited message-list side file of an in-mission save.
- **Effect:** writes and reads past the record (memory corruption or a crash while loading).
- **Fix:** game/gameinfo.cpp:2295, :2298: both values are clamped to 0..7 with the fixes on. `CMsgList::Save` is unchanged. Changes only a faulting case. Gated by [Stability] Enabled.
- **Test:** by reading. Not run in the game.
- **Notes:** the id in the code comments is `GW-CMsgList::Load`.

<a id="a3-g1-07"></a>
### A3-G1-07: Salvo captions cut at index -2 when empty; the captain's log copies a page number before it is set

- **Verdict:** confirmed, harmless (original 1.4b bug, found by audit 3; verifier: CONFIRMED, severity none, but the first part happens with stock data)
- **Cause:** two unrelated sites under one id. (1) SH3/Pages/PageTDC.cpp LoadSalvos: `m_salvo[i - 1][strlen(m_salvo[i - 1]) - 2] = 0;` removes the trailing ", " of a salvo caption without testing that the caption has any text. For an empty caption the store goes to index -2. The layout is `int m_auto; char m_174; char m_salvo[8][0x20];` (PageTDC.h:32-34). (2) SH3/Pages/PageCaptainLog.cpp:50, the constructor: `m_pages = m_10c = m_page;` runs before anything has stored `m_page`. Two leads of the same slice are fixed with it: (3) SH3/Pages/MenuUtils.cpp ParseIntList calls `atoi`, which accepts a sign, but then only steps over digits and blanks, so on "+2" or "-1" the pointer never moves; (4) LoadSalvos computes `1 << (tube - 1)` for any number in the list.
- **Trigger:** (1) a [Salvo] section of the boat's .cfg with fewer than 8 keys: stock Type IIA / IID have 4, VIIB / VIIC have 7, so every Type II and VII boat takes the path each time the TDC page loads the boat. (2) every time the captain's log page is created. (3) and (4): a hand-edited or mod [Salvo] value with a sign or a tube number outside 1..32; stock and GWX values are digits and commas only.
- **Effect:** (1) with stock data the byte cleared is byte 30 of the previous caption, which is never used (captions are cut to 29 characters): no effect. If key 1 were missing (not in stock) it would clear the top byte of `m_auto`, which is 0 already. (2) an uninitialised value is copied into two members that are set properly before use: latent undefined behaviour only. (3) an endless loop when the TDC page loads the boat (hang), mod data only. (4) a shift by a negative or huge count, mod data only.
- **Fix:** (1) PageTDC.cpp:170: the cut is done only when the caption has 2 or more characters. (2) PageCaptainLog.cpp:50: `m_page = 0` first. (3) MenuUtils.cpp:333-338: ParseIntList steps over leading blanks and one '+' / '-'. (4) PageTDC.cpp:164: a tube number outside 1..32 ends the list. All gated by [Stability] Enabled.
- **Test:** code reading; the stock [Salvo] key counts were listed per boat by the verifier. Not run in the game.
- **Notes:** verification.md proposed 1..10 as the valid tube range; the fix keeps every value that does not fault (1..32). The lead's "stop when the pointer did not advance" was not added: with the sign stepped over, any other junk ends the loop because `atoi` returns 0.

<a id="a3-g1-18"></a>
### A3-G1-18: Crew name/face pool holds 121 pairs, the head tables allow 200

- **Verdict:** confirmed for the code, latent (original 1.4b bug, found by audit 3; the trigger does not occur with stock or GWX data)
- **Cause:** SH3/Pages/PageBarracks.cpp FillNamePool fills `struct SCrewNamePool { int first[121]; int last[121]; int n; }` with one pair per (head folder, texture) and has no bound. The source table (the career's SHeadSet, game/gameinfo.h) allows 20 folders of 10 textures. 121 is the number of crew records, an unrelated size.
- **Trigger:** a head mod with more than 121 (folder, texture) pairs in data\Crew\Head\OFF or POS. Stock: 3 folders in OFF and 5 in POS with one skin each (3 and 5 pairs).
- **Effect:** the 122nd pair is written past both arrays: `first[121]` is `last[0]` and `last[121]` is the count `n` itself, so the pool corrupts itself (wrong faces, a wrong count). The writes stay inside the structure at first.
- **Fix:** PageBarracks.cpp:242: `STAB_RET(pool->n >= 121)` inside the inner loop: the pool stops at 121 pairs. Gated by [Stability] Enabled.
- **Test:** code reading and the stock folder counts. Not run in the game.
- **Notes:** not checked: whether the texture scan also counts `_B` textures (it does not change the result).

<a id="a3-g1-20"></a>
### A3-G1-20: Automatic crew balancing keeps scanning with category -1 after it emptied a source compartment

- **Verdict:** confirmed in the source and in the original code at 0x00428e63 (original 1.4b bug, found by audit 3)
- **Cause:** SH3/Pages/PageBarracks.cpp BalanceGive loops `for (i = g_CrewRanges[cats[c]].first; i < g_CrewRanges[cats[c]].last; i++)`. When a move empties the source category it sets `cats[c] = -1` and leaves only the inner loop. The outer loop's bound is reloaded each pass, so it now reads `g_CrewRanges[-1].last`, which is the neighbouring table entry `g_CrewRanges2[11].last`.
- **Trigger:** the automatic rotation takes the last man out of a source compartment. The neighbouring value is 0 (the loop ends at once, no effect) until `ArrangeCrewForSide` has run, which happens only on a change of boat type on the U-boat page; after that it is 107 + the damage-control quota.
- **Effect:** in a session in which the boat type was changed: the scan runs on over records that do not belong to the category, every further pass does `counts[-1]--` (an int of the caller's stack frame below the array) and tests category -1. Wrong crew moves are possible and one stack value is corrupted per extra move. Otherwise latent.
- **Fix:** PageBarracks.cpp:5979-5980: with the fixes on the record loop is left as soon as `cats[c] == -1`. The cases that work today (neighbour value 0) are unchanged. Gated by [Stability] Enabled.
- **Test:** code reading and the original disassembly (the reload of `cats[c]` in the loop tail). Not run in the game.
- **Notes:** not checked: which local of the caller sits below `counts[]` (irrelevant once the scan stops).

<a id="a3-g1-43"></a>
### A3-G1-43: Torpedo page stores the aft tubes at the overall tube number, over two fore-reserve values

- **Verdict:** confirmed (original 1.4b bug, found by audit 3)
- **Cause:** SH3/Pages/PageTorpedo.cpp InitRoom: in the aft arm of the tube loop `m_career->m_aftTubes[i] = ...` uses `i`, the overall tube number, instead of the aft tube's own number. The career record has `int m_foreTube[10]; int m_aftTubes[2]; int m_foreResIntern[17];` (SH3/GameShared.h), so with 4 fore tubes the store goes to `m_aftTubes[4]`, which is `m_foreResIntern[2]` (and `[3]` for a second aft tube). The sibling UpdateRoom uses the right index.
- **Trigger:** every set-up of the port torpedo page for a boat with aft tubes.
- **Effect:** two values of the career record are overwritten after the fore-room loop of the same function had filled them correctly, and the aft tube entries themselves are not written: "ForeResIntern2/3" and "AftTubes0/1" in Careers.cfg and in the in-mission save hold wrong torpedo types. Latent: nothing reads these values back into play in 1.4b (the page keeps its own state, see A3-G1-39).
- **Fix:** PageTorpedo.cpp:745-751: with the fixes on the store uses the aft tube's own number (and only for `aft < 2`); with Enabled=0 the original store runs. Gated by [Stability] Enabled. This changes the content of four existing keys of the career file and the in-mission save (they now hold the real loadout), not the format; such a file loads in the original game.
- **Test:** code reading; the review of the third fix round and fixes_saveset.md confirm the store. Not run in the game.
- **Notes:** required before the port loadout fix [A3-G1-39](GAMEPLAY_FIXES.md#a3-g1-39) (`FixPortTorpedoLoadout`). Not followed: external tools that read these keys. Related: SH3B-36.

<a id="a3-g1-45"></a>
### A3-G1-45: Equipment leader lines: the point count is not bounded and the last point reads the next row

- **Verdict:** confirmed, latent with stock data (original 1.4b bug, found by audit 3)
- **Cause:** SH3/Pages/PageUboat.cpp LoadEquipCfg reads `NbPct` points per equipment button into `float m_pctA[8][5]; float m_pctB[8][5];` without a bound. DrawSlots tests `m_pctA[i][j + 1] < 0` as the end marker for j up to 4, so for the fifth point it reads the first value of the next button's row (or, for the last button, the next member).
- **Trigger:** data\Menu\cfg\menu\equip_0..3.cfg with `NbPct=5` or more. Stock: 2 (16 times) and 3 (16 times).
- **Effect:** mod data only. With 5 points the end of the line is not recognised (a line drawn on into the next button's points); from 6 points the neighbouring rows and then the members behind the arrays are overwritten.
- **Fix:** PageUboat.cpp:1053: the count is capped at 5; :1074 / :1084 / :1094: point 4 is treated as the last without reading the next row. Gated by [Stability] Enabled.
- **Test:** code reading and the stock NbPct values. Not run in the game.
- **Notes:** none.

<a id="a3-g2-02"></a>
### A3-G2-02: Page Down on an empty list box selects row -1 and reports a selection

- **Verdict:** confirmed for the -1 selection and the message; the crash is plausible, not proven (original 1.4b bug, found by audit 3)
- **Cause:** menubase/menucontrols.cpp, the list box's Page Down arm: `m_sel = m_visible + m_top - 1; if (m_sel > m_numItems - 1) m_sel = m_numItems - 1; m_top = m_sel;` and then the "selection changed" message to the page. With no items both become -1. Up, Down and Page Up are guarded.
- **Trigger:** an empty list box under the mouse (the focus follows the mouse) and the Page Down key. The in-mission save page's list is empty for a patrol without saves.
- **Effect:** the page that owns the list reads item -1. The save page does `strcpy(m_name, m_list->GetItem(m_list->m_sel))`: `m_items[-1]` is part of the heap block's header, so the copy source is a garbage pointer: a crash, or a garbage save name that can also overrun the 256-byte name buffer. The other eleven users of the message index with the selection the same way (not read one by one).
- **Fix:** menubase/menucontrols.cpp:3131-3139: with the fixes on the arm's body is skipped for an empty list (no state change, no message; the key release is still consumed as before). Gated by [Stability] Enabled.
- **Test:** code reading. Not run in the game.
- **Notes:** `GetItem(-1)` itself is not guarded (the header is included by many files; the only producer of -1 is closed).

<a id="a3-side-02"></a>
### A3-SIDE-02: Hit marks: the COL-26 limits were tighter than the engine's and a refused mark changed the random sequence

- **Verdict:** ours: defect of the stage-2 fix COL-26. Audit 3 verdict: CONFIRMED (bounds and draw position); cosmetic plus determinism.
- **Cause:** COL-26 refused a new damage decal when the decal object had 255 materials or its vertex count would pass 32767. The Kernel reads the texture-coordinate index as `unsigned short` (valid up to 65535) and the material index as a byte (255 is valid). The refusal returned before the three `Random32()` calls the accepted path makes.
- **Trigger:** a long-lived ship collecting many hits, or a mesh with many texture coordinates. Stock: the largest unit mesh has 7847. GWX: `NCVE_Bogue`, `NCVE_Casablanca` and `NCVE_Attacker` have meshes with about 64000; if such a mesh carries visual damage, the old test refused every decal on it from the first hit, where 1.4b drew them (which of them has a VisualDamage controller was not looked up).
- **Effect:** missing hit marks the original would have drawn; and from the first refusal on, three fewer numbers were taken from the Kernel's shared random generator per hit than in 1.4b or on a peer with `Enabled=0`.
- **Fix:** under `[Stability] Enabled`, EnvSim/VisualDamage.cpp:186: refuse at `numMaterials >= 256` or a vertex sum above 65536, and call `Random32()` three times before the refusal returns.
- **Test:** the texture-coordinate counts of all 736 stock and 1921 GWX .dat files were parsed; every Kernel read of the index goes through the unsigned-short accessor (no other 16-bit limit found). The review checked the limits and the draws. Not run.
- **Notes:** not changed: the hit's own vertex counter (`unsigned short`) still wraps for a hull with more than 65535 used vertices (in the original too; no stock or GWX mesh has that many). Related: COL-26.

<a id="a3-rev-05"></a>
### A3-REV-05: The "torpedo left the tube" message's tube number was used without a range check

- **Verdict:** confirmed by reading (original 1.4b code; found by the review of the third fix round). Not new, but [A3-SIM-01](#a3-sim-01) made the byte a real index again.
- **Cause:** `CSimSubTorpedoNet::OnNetMessage` indexes the tube array with the byte of the message. The 0x978 and 0x979 arms have the SIM-106 bound; the 0x97A (end fire tube) arm had none.
- **Trigger:** a 0x97A message with a tube number the receiving boat does not have (a malformed message, or peers with different data). Before A3-SIM-01 our own sender could only put 0 or 1 there.
- **Effect:** a read and write outside the tube array.
- **Fix:** under `[Stability] Enabled`, SH3Sim/SubTorpedoSys.cpp:1101: the message is ignored (`STAB_RETV(..., 1)`) when the index is negative or not below the number of tubes.
- **Test:** by reading. Not run.
- **Notes:** related: SIM-106, A3-SIM-01, A3-REV-09 (the index is kept in a `bool` member; stage 3).

## String and format copies into fixed buffers (53)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [COL-09](#col-09) | SH3Collisions / EnvSim / controllers | CZonesCtrl::Load's report of removed zones overflows two fixed buffers | a zone file with many zones removed by Validate (type -1 without collision, or out-of-range coordinates): abou... |
| [COL-72](#col-72) | SH3Collisions / EnvSim / controllers | CPropertyProp / CInstanceProp: unterminated names and leaked pending references | overread: a damaged file. Leak: data that references objects which are never created (mods that remove objects... |
| [COL-80](#col-80) | SH3Collisions / EnvSim / controllers | InteriorSMProxy copies compartment names into a 64-byte static | an interior state-machine condition with a compartment argument of 64 or more characters (mod graphs). Stock n... |
| [COL-97](#col-97) | SH3Collisions / EnvSim / controllers | AnimationObjectClass::Load and Play's record walk trust the data | a damaged or hand-edited animation block in a model file. Files written by the tools are consistent. |
| [MIS-25](#mis-25) | Mission / SimData / StateMachine | Fixed-size path/name buffers filled with unbounded data strings | a folder name of about 120+ characters under Data\Sea/Air/... (overflows `path` even though no cfg could exist... |
| [MIS-27](#mis-27) | Mission / SimData / StateMachine | Localized menu string used as a printf format | only 8 ids reach it (712, 714, 4520-4525, the deck-gun/flak messages from MisTargeting.cpp); in stock en_menu.... |
| [MIS-41](#mis-41) | Mission / SimData / StateMachine | CMemInStream::ReadString writes one byte out of bounds at both ends | a graph string of 261+ characters, or a blob truncated right before or inside a string. Stock: longest argumen... |
| [MIS-44](#mis-44) | Mission / SimData / StateMachine | PlayAnim: strcpy of the animation name into the wrapper's 64-byte m_szState (and into CQueuedAnim::m_szName[64]) | a graph with a PlayAnim argument of 64+ characters (77+ to reach m_nDebugKey). Stock: longest PlayAnim/PlayAni... |
| [MIS-49](#mis-49) | Mission / SimData / StateMachine | SayNumber: strncpy of the prefix without a terminator, then writes after strlen into name[64] | SoundSM's PlayNumber action (sh3.exe Menu/SoundSM.cpp:300) with a long file prefix in a sound graph. Stock: 80... |
| [MP-01](#mp-01) | Multiplayer (saves) / MessageNet / Sensors | CPageRecord::Parse copies the `$host$text$` fields of a LAN session description into 16- and 64-byte members unbounded | LAN only: browsing the session list (PageNetSession PollConnecting, state 1) while any LAN host answers the se... |
| [MP-02](#mp-02) | Multiplayer (saves) / MessageNet / Sensors | PollConnecting: session name copy into the 0x21-byte record field; no bound on the session count | only if a library field were left unterminated (not possible through CopyName) or the FITTED layout view is wr... |
| [MP-103](#mp-103) | Multiplayer (saves) / MessageNet / Sensors | CMPStream::ReadString writes up to 256 bytes into fixed fields, including a save-file header field | MP: a 0x65 message with a long player name (peer). SP: a damaged save header whose first byte (the tag length)... |
| [MP-110](#mp-110) | Multiplayer (saves) / MessageNet / Sensors | File chunk receive writes `len` bytes even when the read failed | MP: a truncated or damaged file chunk. |
| [MP-117](#mp-117) | Multiplayer (saves) / MessageNet / Sensors | Unbounded strcpy of library or server strings into fixed client fields | MP: a session info block without a 0 byte (malicious host), or a 16-character ubi.com user name. |
| [MP-201](#mp-201) | Multiplayer (saves) / MessageNet / Sensors | The server log formats its already formatted text again (format-string crash) | MP host: a player whose name contains '%' (e.g. "%s%s%s") connects and disconnects, or a session name contains... |
| [SIM-204](#sim-204) | SH3Sim / Sim / game | The RLE decoders of the terrain tiles have no output bound, and the -128 / -32768 count goes negative | a corrupt or hand-made tile file (mods, a damaged BFI). Stock tiles decode exactly to TILE_HEIGHT_SIZE / TILE_... |
| [SIM-213](#sim-213) | SH3Sim / Sim / game | UpdateRenownInPatrol has no bound on the sunk-ship list and copies names with strcpy | a unit or class name of 30+ characters (mission editor / mod missions or ship lists), or more than 100 ships s... |
| [SIM-215](#sim-215) | SH3Sim / Sim / game | g_szLoadErrors (1 KB) is appended to without a bound; the load-progress pointer sits behind it | a mod with roughly 40+ distinct missing files/objects in one load (or accumulated); likely only with broken mo... |
| [GA-05](#ga-05) | sh3.exe pages (gap pass) | Torpedo slot texts: 50-byte rows overflowed by the "no crew" reload text and by fore-rack rows 18/19 | (2) is stock-reachable: stock basic.cfg [SUBMARINE_AMMO9] (Type IXD2) has ForeResExtern=8, so every frame of a... |
| [GA-12](#ga-12) | sh3.exe pages (gap pass) | Net game settings: mission path built in path[MAX_PATH] from a 259-character folder setting and two list items that may be unterminated | a multiplayer mission folder name of more than ~115 characters (or a long MultiMissions path in Localization.c... |
| [UI-08](#ui-08) | Menu / camera / commands / movies | MenuEditBox::SetText/SetTextID/SetTextEx/SetTextIDEx leave the text unterminated | a source string at least as long as the edit box's limit: a localised or modded default text (SetTextID), a ca... |
| [UI-09](#ui-09) | Menu / camera / commands / movies | Captain's log edit box: m_maxLen is forced to 1014 whatever buffer the menu ini allocated | stock menu_1024_768.ini item 0x35010002 has TextMaxLen=1014, so the sizes agree. A menu mod that omits TextMax... |
| [UI-10](#ui-10) | Menu / camera / commands / movies | DrawScrambledText's 52-byte stack buffer and the 64-byte unterminated type-1 list items | (a) none. (b) a type-1 list entry of 64 characters or more (a long localised or modded string, a long file or ... |
| [UI-12](#ui-12) | Menu / camera / commands / movies | Localised menu strings used as printf formats, unchecked for NULL and for the arguments they consume | a community translation or menu-text mod with a smaller MaxStrings, a changed or added specifier, or very long... |
| [UI-23](#ui-23) | Menu / camera / commands / movies | Map mark labels: sprintf of the localised "Mark %d" into m_label[0x14] | string 2254 (0x8ce): stock en "Mark %d" and de "Markierung %d" fit (at most 19 characters up to 99999 marks). ... |
| [UI-29](#ui-29) | Menu / camera / commands / movies | SendContactReport appends one line per contact into text[0x2000] without a bound | about 100 matching contacts. Vanilla keeps only enemy warship/sub-class contacts reported in the last 300 s (`... |
| [UI-43](#ui-43) | Menu / camera / commands / movies | LoadMapMaterials: unbounded %s into tga[260], and stale values when a key is missing | a Maps.cfg (mod) path of 260 characters or more. The stock lines are at most 140 characters, and all of Mat0..... |
| [UI-44](#ui-44) | Menu / camera / commands / movies | Loading page: strcpy of the mission path into path[0x200]; briefing copy unterminated | g_LastMission is built from GetDataPath() + "/mission.mis" or from a mission path. A path over 511 characters ... |
| [UI-46](#ui-46) | Menu / camera / commands / movies | Command and context names copied into fixed buffers without a bound | a cfg value or AI-graph argument of 128 or more alphanumeric characters (mods). Stock names are short. |
| [GB-01](#gb-01) | sh3.exe net pages | Session room: a peer's boat name is read into the 16-byte player record with ReadString (up to 255 bytes) | a peer whose boat-class string is 16 characters or longer (a modded boat class, see SH3B-46's sender-side strc... |
| [SH3B-12](#sh3b-12) | sh3.exe pages F-Z | Patrol list label sprintf into 28 bytes from a localized format | stock strings are "Patrol %3d" (en) and "Feindfahrt %3d" (de), 10 and 14 characters of output: no overflow. A ... |
| [SH3B-14](#sh3b-14) | sh3.exe pages F-Z | Career-folder list: no count bound, and folder names strcpy'd into 0x32 / 0x34 / 0x31-byte buffers | a career folder name of 50+ characters (49+ for g_PlayerName, 52+ for m_oldName). The entry's example "Kretsch... |
| [SH3B-15](#sh3b-15) | sh3.exe pages F-Z | ListCareers: getcwd into a smaller buffer; cwd not restored on one path | the current directory is the game folder; Windows limits it to MAX_PATH - 2 (258) characters, so the overrun n... |
| [SH3B-19](#sh3b-19) | sh3.exe pages F-Z | Museum GetCategory strcpy of a localized string into 20 bytes | stock texts are at most 14 characters ("Handelsschiffe"); a translation or mod with a category name of 20 or m... |
| [SH3B-44](#sh3b-44) | sh3.exe pages F-Z | Multiplayer chat: text from peers can overflow the 64 KB join buffer | a peer sending about 240 lines of 255 characters that do not expire (time 0 or NaN), or faster than they expir... |
| [SH3B-46](#sh3b-46) | sh3.exe pages F-Z | Net session: FindPlayer result used unchecked; boat name strcpy into 16 bytes | a settings message for the local player arriving before the local player record exists, or after it was remove... |
| [GD-21](#gd-21) | camera behaviours / map / GameService | movietex NO_PRELOAD modes give the texture the raw decoded frame buffer, which can be smaller than the texture (over-read) and has a different row pitch | a material with a "movietex" controller in PlayMode NO_PRELOAD_LOOP/NO_PRELOAD_SEQUENTIAL and a movie whose he... |
| [SH3A-03](#sh3a-03) | sh3.exe core / careers | CNetText::Serialize reads an unbounded length from the network into m_text[1000] | multiplayer peers only: a client receiving the briefing message from a host with a different build, a damaged ... |
| [SH3A-04](#sh3a-04) | sh3.exe core / careers | CNetSettings::FillSession overflows the session description (mission path into 0x40 bytes) | hosting a session (`StartNetGame`) while `g_LastMission` (main.cfg [PLAYER] LastMission, or `<data path>/missi... |
| [SH3A-05](#sh3a-05) | sh3.exe core / careers | PageFinal::FillResults appends objective lines into two 200-byte buffers without a bound | stock data: the English academy Navigation exam (4 primary objectives, names 24+28+47+45 chars) needs 205 byte... |
| [SH3A-17](#sh3a-17) | sh3.exe core / careers | CMenuProgressBar copies its caption into a fixed 0x19-byte buffer; NULL text leaves the pointer uninitialised | callers pass "M" (Game.cpp:1682/1972, plus SetText("?")), "" (PageBarracks m_1300) and MenuStr(0x249)/(0x24a),... |
| [SH3A-18](#sh3a-18) | sh3.exe core / careers | Log file paths built in 0x100-byte stack buffers from the user path and player name | `GetUserPath()` is `<My Documents>\SH3` (FileManager/UserPath.cpp). Normal paths are 30-70 characters; reachin... |
| [SH3A-29](#sh3a-29) | sh3.exe core / careers | PageComMain reads user.dat records with strcpy (no terminator guaranteed) | a `<data path>/user.dat` of exactly 0x23 bytes that the game did not write. The file is only written after a s... |
| [SH3A-37](#sh3a-37) | sh3.exe core / careers | Captain's-log edit text and small text buffers (minor) | (a) the callers are MapTools rulers/protractor (km distances, degrees; decimals from CP [Tycho] ToolDecimals, ... |
| [GE-04](#ge-04) | Kernel render / math / sound | the sound library reader copies a 16-bit record length into a 16000-byte stack buffer | a Data/Sound/SH3.sdl (SHSound.cpp:231) record longer than 16000 bytes: corruption, truncation in the middle of... |
| [GE-05](#ge-05) | Kernel render / math / sound | unbounded path copies for sound files | the folder comes from the fixed name "Data/Sound/SH3.sdl" (11 characters "Data/Sound/"), so only a WaveName of... |
| [KRN-03](#krn-03) | Kernel / FileManager / Utils / sound / our code | sGeometry copy constructor allocates texCoords * 8 but copies * 12 | only when `sharedFlags & 2`, i.e. a controller of the source geometry targets `o.texCoords` (a UV-animation sF... |
| [A2-EXE-12](#a2-exe-12) | sh3commands / StabFmt | The format check did not know the size prefixes `w`, `N`, `F` and repeated prefixes | a mod's menu string with e.g. `%Ns` or `%lld` where the game passes a number |
| [A2-EXE-20](#a2-exe-20) | sh3.exe / multiplayer chat | An over-long chat text from a peer left its remaining bytes in the message stream | a peer sending a chat text length above 1000 (a broken or hostile client) |
| [UI-10a](#ui-10a) | menubase / list boxes | Part (a) of UI-10: the scrambled-text draw copy is cut to its 52-byte buffer (dead code in sh3.exe) | none in sh3.exe (no code sets the scramble state) |
| [UI-10b](#ui-10b) | menubase / list boxes | Part (b) of UI-10: text items of type-1 lists are always terminated | a list entry as long as the item buffer or longer (64 characters for the standard list box) |
| [A2-CPK-10](#a2-cpk-10) | StateMachine | MIS-41 kept the last character of an unterminated last string, which the original cuts | a state-machine file whose last string ends at the end of the stream without a NUL |
| [GW-SetPrivateProfileString](#gw-setprivateprofilestring) | FileManager / ini files | Setting an over-long section, key or value overflows a stack buffer | a caller that sets a value of about 11000 characters or a section name that long |

<a id="col-09"></a>
### COL-09: CZonesCtrl::Load's report of removed zones overflows two fixed buffers

- **Verdict:** worse than the entry (the collector overflow corrupts its own counter)
- **Cause:** CZoneCollector (SH3ZonesCtrl.h:118-127) stores into `m_nBoxIdx[m_nBoxes]` / `m_nSphereIdx[m_nSpheres]` (Report, SH3ZonesCtrl.cpp:540-548) with no bound; element 64 of m_nBoxIdx is m_nBoxes itself, so the 65th report overwrites the counter with an index value and later writes go to arbitrary stack offsets. CZonesCtrl::Load (:638-654) then builds `char text[256]` with `sprintf(text, "On object %s were removed", obj->name)` and an unbounded `sprintf(text + strlen(text), "%d, ", ...)` per zone. The path runs in game: Validate is called whenever `CZonesCtrlClass::s_bEnabled` is false, which is its default (SH3ZonesCtrl.cpp:35).
- **Trigger:** a zone file with many zones removed by Validate (type -1 without collision, or out-of-range coordinates): about 50 entries (fewer with a long object name) overflow text; 65+ of one kind overflow the collector. Stock: not known to occur; mods with bad .zon edits: plausible.
- **Effect:** stack buffer overflow in Load (return address / locals): CTD at model load.
- **Fix:** in Report count always but store only while the count < 64; in Load build the text with _snprintf and a running remaining length (truncate). The log text for short lists is unchanged.
- **Test:** native unit test of the collector + text building with 100 bad zones; emucheck on Load (0x1000fa30) with a crafted zone block.
- **Notes:** the stored index is `zone - base + count` (it compensates for zones already removed); keep that formula. Related: COL-10.

<a id="col-72"></a>
### COL-72: CPropertyProp / CInstanceProp: unterminated names and leaked pending references

- **Verdict:** confirmed (the overread needs damaged data; the leak is small)
- **Cause:** CPropertyProp::LoadValue (property.cpp:647-669) takes `char *name = ref->cur + 4` with only `ref->size > 4` checked and does `strlen(name)` / `strcpy(*addr, name)`: an unterminated name reads (and copies) past the EngAlloc'd copy of the reference data. CInstanceProp::LoadValue (:473-503) allocates an sInstRef and a copy of the nested data for every reference with an ID and hands them to `inst->Bind(..., SolvedReference, ref)`; they are freed only in SolvedReference. Kernel's SolveLateBindings (Kernel/Runtime.cpp:178-197) calls the callback only once the target is found (or when the same slot is re-bound, Runtime.cpp:154-161), so a reference to an object that never exists keeps its sBind, sInstRef and data copy for the rest of the session.
- **Trigger:** overread: a damaged file. Leak: data that references objects which are never created (mods that remove objects a file still references; possibly stock references to optional objects); a few dozen bytes per reference per load.
- **Effect:** a read past a heap block (garbage name, rarely a CTD); a small permanent leak per unresolved reference per load.
- **Fix:** bound the name by the copied size (`memchr(name, 0, ref->size - 4)`; ignore the name when there is no terminator); for the leak, free the sInstRef/data of bindings that are still pending when their owner instance is destroyed (or at the end of a mission load, when SolveLateBindings has run), calling SolvedReference with a NULL target as the no-ID path already does. Resolved references are unaffected.
- **Test:** native unit test of CPropertyProp::LoadValue with an unterminated name; a leak count test (Bind to an ID that never appears, then clear).
- **Notes:** freeing pending binds at owner destruction also removes a potential use-after-free (a late resolution writing into a deleted owner) that was not part of the entry; check sRuntimeInstance's destructor for bindhash cleanup before relying on it.

<a id="col-80"></a>
### COL-80: InteriorSMProxy copies compartment names into a 64-byte static

- **Verdict:** confirmed (mods only)
- **Cause:** CompName (EffectManagers/InteriorSMProxy.cpp:86-94), inlined into HasFloodIn / HasDamageOn / NoFloodIn / NoDamageOn: `strcpy(s_szComp, args)` into `char s_szComp[0x40]` with no length check (and no NULL test of args).
- **Trigger:** an interior state-machine condition with a compartment argument of 64 or more characters (mod graphs). Stock names are short (Command_Room, Engines_Room, Compressor, Batteries).
- **Effect:** overwrites the .data/.bss that follows s_szComp in EffectManagers.act (other statics, e.g. s_pDamageState / s_pSubState pointers): wrong behaviour or CTD later.
- **Fix:** `strncpy(s_szComp, args, sizeof(s_szComp) - 1); s_szComp[sizeof(s_szComp) - 1] = 0;` (and return "" for NULL args). Short names unchanged.
- **Test:** native unit test of CompName with a 100-character argument.
- **Notes:** a truncated name then fails as an unknown compartment (COL-15's fix logs it).

<a id="col-97"></a>
### COL-97: AnimationObjectClass::Load and Play's record walk trust the data

- **Verdict:** confirmed (damaged data only)
- **Cause:** AnimationObjectClass::Load (anim/Anim.cpp:25-35) copies the block and does `strlen(obj->m_pData + 4)` / strcpy without testing size >= 5 or a terminator (size 0 gives EngAlloc(0) = NULL and a read at NULL + 4); Play's record loop (:79-82) only tests `p < end` at the top and then reads the 8-byte ID and `strlen(p + 8)` of a record that may extend past the block.
- **Trigger:** a damaged or hand-edited animation block in a model file. Files written by the tools are consistent.
- **Effect:** reads past the heap block (garbage names, a CTD if it runs off the mapping, or a NULL read for an empty block).
- **Fix:** in Load require size >= 5 and a terminator within the block (else store an empty name); in Play stop when `p + 8 >= end` or no terminator before end. Valid data unchanged.
- **Test:** native unit tests with truncated buffers.
- **Notes:** none.

<a id="mis-25"></a>
### MIS-25: Fixed-size path/name buffers filled with unbounded data strings

- **Verdict:** confirmed
- **Cause:** LoadPlatforms (Platforms.cpp:842-851) builds `path` (256) = dir + name + "\\" + name and `file` (256) = path + ".cfg" with strcpy/strcat, the folder name appearing twice, for every sub-folder before testing anything; CPlatform::Load (:717/734) sprintf's m_szFile + ".eqp"/".sns" into 256 bytes; CCountry::Load / LoadRoster (UnitsRoster.cpp:606-661) strcpy/strcat country/folder/file names into 256 bytes; SPlatformInfo's ctor (PlatformsInfo.cpp:13-14) sprintf's `"%s_shp.tga"` of the platform's icon name into 256; GetUnitAvailableName (UnitNames.cpp:244) sprintf's DisplayName + "#n" into the static 512-byte s_szName.
- **Trigger:** a folder name of about 120+ characters under Data\Sea|Air|... (overflows `path` even though no cfg could exist inside it within MAX_PATH), or a roster DisplayName / platform icon name of 500+ / 245+ characters (a cfg value may be up to 0x2b0a characters). Stock: far below. Very unlikely, damaged or odd mod installs only.
- **Effect:** stack overwrite of the adjacent local buffers (and the return address for long overflows) = CTD at start-up; for DisplayName, overwrite of the static data after s_szName when the first unit of that class is named.
- **Fix:** use `_snprintf(buf, sizeof buf - 1, ...)` with an explicit terminator and skip entries whose name does not fit (log once). Truncation never happens for names that fit today.
- **Test:** native unit test of the path building with a 200-character name.
- **Notes:** none.

<a id="mis-27"></a>
### MIS-27: Localized menu string used as a printf format

- **Verdict:** confirmed
- **Cause:** ShowGameMessage (UnitUtils.cpp:355-360) does `sprintf(text, GetMenuString(id));` into `char text[512]`: the translated string is the format, so '%' sequences read non-existent varargs (and %n writes), and a string over 511 characters overflows the stack buffer. GetMessageBox() (returns 0 when SH3Commands::s_pSH3Commands is 0) is dereferenced unchecked.
- **Trigger:** only 8 ids reach it (712, 714, 4520-4525, the deck-gun/flak messages from MisTargeting.cpp); in stock en_menu.txt and de_menu.txt none contains '%' and all are short. A translation or mod text with '%' or > 511 characters for one of these ids.
- **Effect:** garbage text or a CTD (%s/%n) when the gun message is shown; stack overflow for a long text.
- **Fix:** `_snprintf(text, sizeof text - 1, "%s", GetMenuString(id)); text[sizeof text - 1] = 0;` and `SMessageBox* mb = GetMessageBox(); if (!mb) return;`. Identical output for every string without '%'.
- **Test:** native unit test with a "100%s" string.
- **Notes:** none.

<a id="mis-41"></a>
### MIS-41: CMemInStream::ReadString writes one byte out of bounds at both ends

- **Verdict:** confirmed
- **Cause:** CMemInStream::ReadString (StateMachine.cpp:66-94) loops `for (n = 0; n <= max; n++) dst[n] = *m_pCur++;`, so a string of max+1 or more characters stores dst[max]; the overflow branch then writes the terminator at `dst[n - 1]` = dst[max] again, one byte past `char name[260]` / `args[260]` in Load, and leaves nothing inside the buffer terminated; the rest of the string is parsed as the next fields. When a string starts exactly at end-of-data (n == 0, m_pCur == end), `dst[n - 1] = 0` writes dst[-1]. A string cut off by end-of-data also loses its last character (dst[n-1] overwritten).
- **Trigger:** a graph string of 261+ characters, or a blob truncated right before or inside a string. Stock: longest argument 57 characters, state names 64. Mods/corrupt files.
- **Effect:** one stray zero byte on the neighbouring local of Load (args/name/an int), an unterminated `name` that SetName/AddTransition strlen past its end, misparsed graph; CTD possible.
- **Fix:** loop while `n < max - 1`, always write the terminator inside the buffer (`dst[n] = 0`), skip the rest of an over-long string up to its NUL, and return 0 without writing when n == 0 at end-of-data.
- **Test:** native unit test of ReadString with a 300-character string and with an empty stream (guard bytes around dst).
- **Notes:** feeds MIS-42 (b) and MIS-44 with long strings.

<a id="mis-44"></a>
### MIS-44: PlayAnim: strcpy of the animation name into the wrapper's 64-byte m_szState (and into CQueuedAnim::m_szName[64])

- **Verdict:** confirmed
- **Cause:** SMActionInst::PlayAnim (SMActionInst.cpp:144) does `strcpy(wrapper->m_szState, name);` into `char m_szState[0x40]` at +0x90 (StateMachineCtl.h:108), followed by m_nDebugLines (+0xD0), m_pDebugObj (+0xD8), m_nDebugKey (+0xDC); CQueuedAnim's ctor (:39) does `strcpy(m_szName, name)` into `char m_szName[0x40]` at +0x0C of a 0x54-byte node. `name` is the PlayAnim/PlayAnimIntr argument string from the graph (up to ~259 characters).
- **Trigger:** a graph with a PlayAnim argument of 64+ characters (77+ to reach m_nDebugKey). Stock: longest PlayAnim/PlayAnimIntr argument 20 characters. Mods only.
- **Effect:** names of 77+ characters put text bytes into m_nDebugKey, and StateMachineWrapper::Action then reads `sInput::Input->keys[m_nDebugKey]` with an index of ~0x6x6x6x6x = access violation next frame; 84+ characters overrun the heap block. A queued animation overruns the 0x54-byte node (heap corruption).
- **Fix:** `strncpy(dst, name, 0x3F); dst[0x3F] = 0;` in both places (the debug text and the queued name; the full name is still passed to the animation control for playing, so a long name still plays as today).
- **Test:** native unit test of PlayAnim with a 100-character name and guard values in the following members.
- **Notes:** the queued name is used to play the animation later (WaitForAnim -> PlayAnim(q->m_szName)), so truncating it changes which animation a 64+ character name resolves to; acceptable because today that case corrupts the heap.

<a id="mis-49"></a>
### MIS-49: SayNumber: strncpy of the prefix without a terminator, then writes after strlen into name[64]

- **Verdict:** confirmed
- **Cause:** ::SayNumber (StateMachineCtl.cpp:49-68) does `strncpy(name, prefix, 0x40); len = strlen(name);` with `char name[64]`: a prefix of 64+ characters leaves name unterminated so strlen runs into the neighbouring stack; then `name[len] = c; name[len + 1] = 0; strcat(name, "_end")` writes past name[63] for any prefix of 59+ characters (up to len + 5 bytes).
- **Trigger:** SoundSM's PlayNumber action (sh3.exe Menu/SoundSM.cpp:300) with a long file prefix in a sound graph. Stock: 80 PlayNumber uses, longest argument 21 characters. Mods only.
- **Effect:** stack corruption in the speech path (overwrites `digits` / saved registers / return address), possible CTD.
- **Fix:** `strncpy(name, prefix, 0x40 - 6); name[0x40 - 6] = 0;` (room for one digit and "_end"); prefixes up to 58 characters are unchanged.
- **Test:** native unit test with a 70-character prefix and stack guards.
- **Notes:** none.

<a id="mp-01"></a>
### MP-01: CPageRecord::Parse copies the `$host$text$` fields of a LAN session description into 16- and 64-byte members unbounded

- **Verdict:** confirmed
- **Cause:** Multiplayer/Replay.cpp:993-994 `strcpy(m_sz173 /*char[0x10] at +0x173*/, p); strcpy(m_sz133 /*char[0x40] at +0x133*/, q);` where p/q are the two `$`-delimited fields of m_szDesc. The description string comes from the game-service library, which bounds it to its own 0x80-byte field (GSString.cpp CopyName = strncpy + terminator), so p can be up to ~0x78 characters: `+0x173 + 0x79` ends at about +0x1EC, past the end of the 0x1A8-byte heap CPageRecord (overflow up to ~0x44 bytes into the next heap block). q (up to ~0x78 into 0x40) runs over m_sz173 and the ints m_b183..m_n19C. The 0x400-byte `buf` copy is safe.
- **Trigger:** LAN only: browsing the session list (PageNetSession PollConnecting, state 1) while any LAN host answers the seek with a version field "SH3PC1.4" and a long description. Real SH3 hosts build the string with Format from 15/63-character fields and cannot trigger it; needs a crafted or foreign packet. Unlikely in practice.
- **Effect:** heap corruption (the next heap block's header/data), CTD later at an unrelated free/alloc.
- **Fix:** copy with a bounded copy sized to each field (`_snprintf(m_sz173, sizeof m_sz173, "%s", p)` plus terminator; or `strncpy`+0), and return false (session marked bad, m_b183) when a field is longer than its member. Normal hosts unchanged.
- **Test:** native unit test of CPageRecord::Parse (or an emucheck harness on 0x1000bf70) with m_szDesc = "0 0 0 $<0x70 x 'A'>$x$" and a guard area after a 0x1A8-byte allocation.
- **Notes:** none.

<a id="mp-02"></a>
### MP-02: PollConnecting: session name copy into the 0x21-byte record field; no bound on the session count

- **Verdict:** milder than the entry (most likely not a bug)
- **Cause:** PageNetSession.cpp:577 `strcpy(r->m_szName /*0x21*/, ls->m_szName)`. The page's view names the source field `m_szName[0x31]`, but the bytes at +4 of the lobby session are the session name (SessionInfo.cpp CSession::m_Name[0x21] followed by m_Game[0x10]); the library fills its name with CopyName(dst, src, 0x21) (terminated at 0x20 characters). So the string copied is at most 32 characters and fits. The "list[0x1000] without bound" part is unreachable: CLobby::OnSessionNew (Lobby.cpp:315) caps the list at LOBBY_MAX_SESSIONS = 64, and GetSessionCount returns that count.
- **Trigger:** only if a library field were left unterminated (not possible through CopyName) or the FITTED layout view is wrong.
- **Effect:** none found.
- **Fix:** optional hardening: `strncpy(r->m_szName, ls->m_szName, 0x20); r->m_szName[0x20] = 0;` and `if (n > PAGE_MAX_SESSIONS) n = PAGE_MAX_SESSIONS;`. No behaviour change.
- **Test:** none needed beyond a unit test of the bounded copy.
- **Notes:** the audit's "0x31-byte lobby name" comes from the page view's field size, not from the real data. The overflow of m_szDesc by the name (described in the audit) cannot happen with library data.

<a id="mp-103"></a>
### MP-103: CMPStream::ReadString writes up to 256 bytes into fixed fields, including a save-file header field

- **Verdict:** worse than the entry (the replay/save header path is new)
- **Cause:** FileTransfer.cpp:301-309 `len = buffer[pos]; ReadBytes(s, len); s[len] = 0;` takes no destination size. Its callers go through CMPStream::SerializeString (MPStream.h:69-74): - SPlayerId::Serialize (SessionInfo.cpp:73, m_Name[0x11]), reached from OnStartGame (stack local); - CFileMessage::Serialize case 1 (FileTransfer.cpp:373, m_Name[0x100]; 255 + 1 bytes fit); - SReplayFileHead::Serialize (Replay.cpp:601, m_szTag[0x20]), reached from CReplayReader::Open (Replay.cpp:635) on the header of every `.sav`/`.isf`/`.rep`, with the stack locals `head`/`ref`.
- **Trigger:** MP: a 0x65 message with a long player name (peer). SP: a damaged save header whose first byte (the tag length) is > 31, read when the save is loaded.
- **Effect:** stack overflow in OnStartGame (CTD or hijack). In Open, up to 224 bytes written over `head`, `ref` and the frame: CTD while loading a damaged save.
- **Fix:** give ReadString a size parameter (`ReadString(char *s, unsigned size)`; fail and set the error when len >= size) and pass sizeof at each caller. Valid data has short strings, so nothing changes.
- **Test:** a crafted `.sav` whose first byte is 0xFF must be rejected without a crash; native test of ReadString.
- **Notes:** the save-header path is SP-reachable and belongs with the save/load fixes.

<a id="mp-110"></a>
### MP-110: File chunk receive writes `len` bytes even when the read failed

- **Verdict:** confirmed (the overflow part is unlikely)
- **Cause:** FileTransfer.cpp:397-404 `SerializeShort(&n); len = n; SerializeBytes(s, buf, len); WriteBinaryFile(m_Path, buf, len, true);` ignores the read result. When len is more than the bytes left in the packet, ReadBytes fails without copying, and `len` bytes of uninitialised stack (up to 64 KB, past buf[0x400] into the caller frames) are appended to the file. A successful read is bounded by the packet, which is at most ~0x400 bytes (MessageNet streams are 0x3FF), so overflowing buf needs a bigger transport packet.
- **Trigger:** MP: a truncated or damaged file chunk.
- **Effect:** a corrupt PlayerSettings<n>.cfg / themap.map (garbage appended), possibly a fault from the stack over-read; a buf overflow only with oversized packets.
- **Fix:** write only when the read succeeded and `len <= sizeof(buf)`; otherwise mark the transfer as failed.
- **Test:** native unit test with a chunk header that announces 0x200 bytes when only 10 are present.
- **Notes:** none.

<a id="mp-117"></a>
### MP-117: Unbounded strcpy of library or server strings into fixed client fields

- **Verdict:** milder than the entry
- **Cause:** the unbounded copies are: - Client.cpp:720-722 OnConnect: the name into m_Players[0].m_Name[0x11], the session name into m_Session.m_Name; - :739 OnReceive_NewPlayer; - :812 OnReceive_SessionInfo: `strcpy(m_Session.m_Packed /*0x80*/, data)`; - LobbyRemote.cpp:608-611 and :621-622 OnSession; - Login's `strncpy(m_szUser, user, 0x10)`, which leaves no terminator. The game-service library copies its own strings with CopyName (strncpy plus a terminator, sized to the field: player names 0x11, session names 0x21), so most of these fit. Three real risks remain: - the packed session info is binary data (length bytes plus text) copied with strcpy into a 0x80 field: it stops at the first 0 byte, and can run past 0x80 if the library's 0x80 block holds no 0; - OnSession's SDK strings (ubi.com only); - m_szUser is left unterminated when the user name has 16 characters.
- **Trigger:** MP: a session info block without a 0 byte (malicious host), or a 16-character ubi.com user name.
- **Effect:** overwrite of the following CSessionDesc members (m_Text, m_Title), or an unterminated name read by later string functions.
- **Fix:** `memcpy(m_Session.m_Packed, data, 0x80)` (the field is a fixed block) or a bounded copy; bounded copies with terminators everywhere else.
- **Test:** native unit test of OnReceive_SessionInfo with a 0x100-byte block that contains no 0.
- **Notes:** none.

<a id="mp-201"></a>
### MP-201: The server log formats its already formatted text again (format-string crash)

- **Verdict:** confirmed
- **Cause:** GameServer.cpp:226-237 CGameServer::Log does `vsprintf(buf, fmt, args)` and then, for error = true (almost every call site), `s->m_Trace.Error(buf)`. GSTrace.cpp:85-91 STraceLog::Error then does `vsprintf(m_Buf, fmt /*= buf*/, args /*empty*/)` and `GSLog(m_Buf)` (a third format), while Print uses `GSLog("%s", m_Buf)`. User text reaches it: the player name `p->m_Name` (ServerPlayer.cpp:91 `CopyName(m_Name, name, 0x10)`, from the join) in "Deleting %s", "Connection closed from (%s)" etc., and the session name/info in the result log (:496-507).
- **Trigger:** MP host: a player whose name contains '%' (e.g. "%s%s%s") connects and disconnects, or a session name contains '%'. Whether the SH3 name edit box accepts '%' was not checked.
- **Effect:** vsprintf reads garbage varargs in the host process (`%s` -> wild pointer read, CTD; `%n` -> memory write).
- **Fix:** `s->m_Trace.Error("%s", buf)` in Log and `GSLog("%s", m_Buf)` in Error. The log text is unchanged for normal names.
- **Test:** native unit test of CGameServer::Log with a "%s%s%s%n" argument.
- **Notes:** none.

<a id="sim-204"></a>
### SIM-204: The RLE decoders of the terrain tiles have no output bound, and the -128 / -32768 count goes negative

- **Verdict:** confirmed
- **Cause:** RleDecode8 / RleDecode16 (TerUtils.cpp:14-62) write `n` bytes per run into dst with no capacity argument (LoadTile checks the size only after decoding), read the source past `len` (no test before `*src++` / memcpy), and for `n == -128` (char) / `-32768` (short) `n = -n` stays negative, so `memcpy(dst, src, n)` gets a length of about 4 GB.
- **Trigger:** a corrupt or hand-made tile file (mods, a damaged BFI). Stock tiles decode exactly to TILE_HEIGHT_SIZE / TILE_MASK_SIZE.
- **Effect:** heap overflow of the tile buffer, or an access violation inside memcpy, when the player sails into the tile.
- **Fix:** pass the capacity, stop (and return an error size) when a run would exceed it or exceed `len`; treat -128 / -32768 as an error. Valid files decode identically.
- **Test:** native unit test of both decoders on stock tiles (byte-identical output) and on crafted inputs (0x80 count, overlong runs).
- **Notes:** none.

<a id="sim-213"></a>
### SIM-213: UpdateRenownInPatrol has no bound on the sunk-ship list and copies names with strcpy

- **Verdict:** confirmed
- **Cause:** `strcpy(m_patrols[career][patrol].m_sunkShips[n].m_name, u->m_name)` / `.m_class` (game/gameinfo.cpp:1597-1598) into 0x1e-byte fields (SSunkShip, gameinfo.h:98-103), and `n++` with no bound against m_sunkShips[100]; `m_sideRenown[u->m_side]` (3 entries) is indexed unchecked.
- **Trigger:** a unit or class name of 30+ characters (mission editor / mod missions or ship lists), or more than 100 ships sunk in one patrol (huge mod missions). Stock names are shorter.
- **Effect:** the next record (or, for the last one, m_5f00.. dead/wounded counters, hull, renown) is overwritten and written to Patrols.cfg.
- **Fix:** bound n by 100, copy with `strncpy(dst, src, 0x1d); dst[0x1d] = 0`, and skip `m_side` outside 0..2. Stock careers unchanged.
- **Test:** native test with a fake sunk-unit list of 101 entries and a 40-character name.
- **Notes:** the readers of Patrols.cfg already cut names to 0x1d characters, so truncation keeps the file format.

<a id="sim-215"></a>
### SIM-215: g_szLoadErrors (1 KB) is appended to without a bound; the load-progress pointer sits behind it

- **Verdict:** confirmed
- **Cause:** AddLoadError (game/scene.cpp:459-467) does `strcat(g_szLoading, ","); strcat(g_szLoadErrors, g_szLoading);` once per distinct failing name, with no length check; g_szLoadErrors[0x400] is followed by g_bNoLighting, g_bHideParticles and `g_loadProgress` (scene.cpp:284-289), a pointer CSceneLoader::Answer calls for every chunk. The list is cleared only by a report; errors added outside LoadScene/LoadMuseumScene/library loads (g_bLoadErrors is reset at their start, :637/:805/:1131, but the text is not) accumulate across loads. `strcat(g_szLoading, ",")` overflows g_szLoading[0x80] for a 127-character name.
- **Trigger:** a mod with roughly 40+ distinct missing files/objects in one load (or accumulated); likely only with broken mod installs.
- **Effect:** g_bNoLighting / g_bHideParticles set from text bytes, then g_loadProgress overwritten: the next chunk load calls through a garbage vtable (CTD while loading).
- **Fix:** append only while `strlen(list) + strlen(name) + 2 < sizeof list` (else set a "...more" flag), bound the "," append, and test `strlen > 0` before writing the '.'. Fewer errors give the identical text.
- **Test:** native test calling AddLoadError with 60 distinct 30-character names and checking the following globals.
- **Notes:** correction: in sh3.exe WriteMessage is always set (IgnoreMessage, SH3/Main.cpp:243), so ReportLoadErrors never takes its early return and the "grows across loads because WriteMessage is null" path does not exist; the index -1 store needs g_bLoadErrors set with an empty list, which the reset points make unlikely.

<a id="ga-05"></a>
### GA-05: Torpedo slot texts: 50-byte rows overflowed by the "no crew" reload text and by fore-rack rows 18/19

- **Verdict:** worse than the entry
- **Cause:** (1) FormatReloadTime (SH3/Pages/PageTorpedo.cpp:859-871) writes `sprintf(m_370[slot], "%s %s", GetString(0x224), buf)` into a 0x32-byte row when the compartment factor `m_30[type]` is 0; stock English gives "N/A. Not enough crew in Bow Torpedo compartment; efficiency" (59 characters + NUL), and SetSlotText (:877-892) then sprintf's "Loading in %s" (string 27) around it into buf[256] and strcpy's it back into the row (about 71 bytes). (2) The fore external rack slots use row `idx + 8` with `idx = 4 + j` (UpdateGroupSlot case 0, :922-924, called from Action :979), so fore containers 7 and 8 (j = 6, 7) use rows 18 and 19, which start at +0x6f4 (m_6f4 drag flag, m_6f8, m_6fc, m_700, m_704) and +0x726 (inside m_pos1, the rack home positions); 0x370 + 18 x 0x32 = 0x6f4.
- **Trigger:** (2) is stock-reachable: stock basic.cfg [SUBMARINE_AMMO9] (Type IXD2) has ForeResExtern=8, so every frame of a running transfer from fore containers 7/8 writes "mm:ss" and then "Loading in mm:ss" over the drag state and two rack home positions. (1) any transfer/reload while that torpedo compartment has no crew (factor 0), stock-reachable; for rows 0-16 it overflows only into the next row's text, for row 17 (IXC/IXC40 with 6 fore containers, and IXD2) into the drag state.
- **Effect:** the drag flag reads true (no drag can start until a drop), m_6f8/m_6fc hold text bytes, and dropped or returned rack containers move to garbage home positions; no crash found (the drop switch ignores unknown groups).
- **Fix:** give rows 18 and 19 their own storage (the bytes after +0x6f4 are in use, so keep rows 0-17 in place and put two extra rows in a new member or a static per-page buffer, selected by a row accessor), and write every row with `_snprintf(row, 0x31, ...)` plus a terminator. Text that fits is unchanged.
- **Test:** in-game: IXD2 at sea, transfer a torpedo from fore external container 7 or 8, then try to drag; native test of FormatReloadTime / SetSlotText with a canary after the row.
- **Notes:** correction: the audit's "stock tables stop at 6" is wrong; the stock IXD2 has 8 fore and 4 aft external containers.

<a id="ga-12"></a>
### GA-12: Net game settings: mission path built in path[MAX_PATH] from a 259-character folder setting and two list items that may be unterminated

- **Verdict:** confirmed
- **Cause:** UpdateMission (SH3/Pages/PageNetGameSettings.cpp:71-72) does `sprintf(path, "%s%s/%s.mis", m_dir, SelText(), SelText())` into `char path[MAX_PATH]` (the folder name twice), and Message (:123, :134) the same into path[1024] plus `strncpy(m_net.m_45, GetSelText(), 0x104)` (no terminator for 0x104+ characters); type-1 list items are 64-byte copies without a terminator for 64+ character names (UI-10).
- **Trigger:** a multiplayer mission folder name of more than ~115 characters (or a long MultiMissions path in Localization.cfg), or a 64+ character name (unterminated item, sel runs into the next heap block). Rare.
- **Effect:** stack overrun of the 260-byte buffer (no /GS): CTD or a corrupted return address.
- **Fix:** `_snprintf(path, sizeof path - 1, ...)` with a terminator (skip the mission if it does not fit), terminate m_45 and the type-1 items. Normal names unchanged.
- **Test:** crafted mission folder with a 120-character name in a test data folder; native test of the formatting.
- **Notes:** related UI-10.

<a id="ui-08"></a>
### UI-08: MenuEditBox::SetText/SetTextID/SetTextEx/SetTextIDEx leave the text unterminated

- **Verdict:** confirmed
- **Cause:** all four setters (menubase/menucontrols.cpp:2333-2365) do `strncpy(m_text, text, m_maxLen)`. An owned buffer is `EngAlloc(maxLen + 1)` with only `[0]` zeroed (2295-2296), so a source of m_maxLen characters or more leaves `m_text[m_maxLen]` as uninitialised heap. For a SetBuffer buffer (PageComMain/PageNetMain/PageNetSessionSettings, maxLen 3..0x81) there is no spare byte at all. Draw, Action (`strlen(m_text)` in the cursor, Delete, Backspace and insert loops) and the pages (for example `strcpy(m_title, m_nameEdit->m_text)`) then run past the buffer. The Delete and Backspace loops `m_text[i-1] = m_text[i]` up to `strlen` then shift bytes outside it.
- **Trigger:** a source string at least as long as the edit box's limit: a localised or modded default text (SetTextID), a captain or career name from a damaged save, or a long net or account string. Typing itself is limited to m_maxLen - 1 characters, so stock data usually does not reach it.
- **Effect:** garbage after the text, and reads past the heap block. Editing shifts or writes bytes in the next heap block (heap corruption). A strcpy of m_text into a fixed buffer (for example m_title) can overflow it.
- **Fix:** after each strncpy add `m_text[m_maxLen - 1] = 0;`. That is the same maximum length that typing allows (at most m_maxLen - 1 characters), it stays inside SetBuffer buffers of m_maxLen bytes, and texts shorter than m_maxLen - 1 are unchanged.
- **Test:** a native unit test: an owned box (maxLen 0x14) with a debug-filled buffer, SetText of a 30-character string, and check that strlen <= 0x13. The original has no terminator inside the block.
- **Notes:** the audit's `m_text[m_maxLen] = 0` would write one byte past every SetBuffer buffer whose size equals maxLen (for example m_lanName with 0x10), so use `m_maxLen - 1`. Check each SetBuffer buffer size when implementing.

<a id="ui-09"></a>
### UI-09: Captain's log edit box: m_maxLen is forced to 1014 whatever buffer the menu ini allocated

- **Verdict:** confirmed (menu-ini mods only)
- **Cause:** CPageCaptainLog init (SH3/Pages/PageCaptainLog.cpp:82-83) does `m_edit->m_maxLen = 0x3f6;` as a raw store. The buffer was allocated by `SetMaxLength(GetPrivateProfileInt(section, "TextMaxLen", 0x20))` (SH3/Game.cpp:1829) with TextMaxLen + 1 bytes. MenuEditBox::Action's insert path then allows `strlen(m_text) < m_maxLen - 1`, that is 1013 characters, whatever the real buffer size.
- **Trigger:** stock menu_1024_768.ini item 0x35010002 has TextMaxLen=1014, so the sizes agree. A menu mod that omits TextMaxLen (default 0x20) or lowers it gets an overflow once the player types past the real size.
- **Effect:** heap overflow of up to about 980 bytes of typed text into the blocks after the edit buffer.
- **Fix:** `m_edit->SetMaxLength(0x3f6);` instead of the raw store. With the stock ini m_maxLen is already 0x3f6, and SetMaxLength does nothing when the length is unchanged, so stock behaviour is identical.
- **Test:** in-game only with a modded ini (TextMaxLen=32), or a native test that runs SetMaxLength(0x20), the raw store and 100 inserted characters.
- **Notes:** none.

<a id="ui-10"></a>
### UI-10: DrawScrambledText's 52-byte stack buffer and the 64-byte unterminated type-1 list items

- **Verdict:** milder than the entry (the stack part cannot be reached)
- **Cause:** (a) DrawScrambledText (menubase/menucontrols.cpp:505-545) copies `strlen(text)` characters plus a NUL into `unsigned char buf[52]` with no bound. Its only caller is MenuHorizListBox::Draw (3644), and only `if (m_128 > 0)`. m_128 is set to 0 in the ctor (2661) and only copied in the copy ctor (2716). No code in sh3.exe ever stores a non-zero scramble state, so (a) is dead code. (b) For type-1 lists, AddItem/SetItem/InsertItem do `strncpy(m_items[i], text, m_itemLen)` into an m_itemLen-byte buffer, which is unterminated for texts of m_itemLen characters or more (0x40 for CreateMenuListBox). Draw, SelectItem and the comparisons then strlen past the item.
- **Trigger:** (a) none. (b) a type-1 list entry of 64 characters or more (a long localised or modded string, a long file or mission name).
- **Effect:** (b) the text is drawn with garbage appended, and reads go into the next heap block. Writes happen only through the InsertItem/RemoveItem shifts, which are bounded by m_itemLen.
- **Fix:** (b) after each type-1 strncpy (AddItem, SetItem, InsertItem, the RemoveItem/InsertItem shifts) add `m_items[i][m_itemLen - 1] = 0;`. (a) Optionally bound the copy to 51 characters. That costs nothing and stays harmless if a mod ever sets the state.
- **Test:** a native unit test: a type-1 list with itemLen 8, AddItem("0123456789"), and check that strlen is 7.
- **Notes:** the audit's "a decrypting item longer than 51 characters overflows the stack" cannot happen in sh3.exe. Long strings (b) change only from garbage to a cut text.

<a id="ui-12"></a>
### UI-12: Localised menu strings used as printf formats, unchecked for NULL and for the arguments they consume

- **Verdict:** confirmed (translations and mods only)
- **Cause:** SubCmd::ShowMessage/ShowMessageText/ShowMessage2f/ShowMessageValue (sh3commands/InOutCmd/SubCmd.cpp:337, 361, 369, 377) and the RadioReports and MisCmd sites do `sprintf(text[512], g_MenuStrings.GetString(id), args)`. CMenuStrings::GetString (menubase/menumanagers.cpp:656-661) returns 0 for `i >= m_count` (m_count is the first loaded file's MaxStrings). A missing key inside the range returns "" (default), not NULL. With a NULL format the VC7.1 CRT `_output` dereferences it. A specifier in the text that does not match the arguments (for example `%s` where an int or double is passed, or `%d` given to ShowMessage2f's doubles) reads or dereferences the wrong stack slots. Formats whose `%s` takes another string (ShowMessageText, ReportContact, OnMissionStart) have no bound on the 512-byte or `strlen + 0x400` buffers.
- **Trigger:** a community translation or menu-text mod with a smaller MaxStrings, a changed or added specifier, or very long substituted strings. Stock en/de texts match the code.
- **Effect:** CTD (NULL format or a `%s` on an int) the first time that crew or radio line is posted. A stack buffer overflow with long strings.
- **Fix:** one helper, `FormatMenuString(buf, size, id, ...)`: map a NULL format to "", format with `_vsnprintf(buf, size - 1, ...)` and set `buf[size - 1] = 0`. Optionally check the format's conversions against the expected argument kinds and fall back to the plain text when they do not match. Stock strings produce exactly the same text.
- **Test:** a native unit test of the helper with NULL, a `%s` given an int (it must fall back), and an over-long `%s`. In-game only for the real call sites.
- **Notes:** NULL comes only from ids >= MaxStrings, not from gaps inside the table.

<a id="ui-23"></a>
### UI-23: Map mark labels: sprintf of the localised "Mark %d" into m_label[0x14]

- **Verdict:** confirmed (translations and mods only)
- **Cause:** CMapLabelPoint ctor (Menu/MapTools.cpp:1411-1417) does `sprintf(m_label, g_MenuStrings.GetString(0x8ce), ++g_mapToolCount)` into `char m_label[0x14]` (MapTools.h:20). There is no length bound, the format is not checked for NULL, and the code assumes one `%d`.
- **Trigger:** string 2254 (0x8ce): stock en "Mark %d" and de "Markierung %d" fit (at most 19 characters up to 99999 marks). A translation or mod of 15 or more characters plus digits overflows. A NULL (MaxStrings too small) or a `%s` crashes.
- **Effect:** the bytes past the 20-byte label overwrite the rest of the CMapLabelPoint and the next heap block. That is heap corruption when the player places a mark.
- **Fix:** `_snprintf(m_label, sizeof(m_label) - 1, fmt ? fmt : "%d", g_mapToolCount); m_label[sizeof(m_label) - 1] = 0;`. Stock labels are identical.
- **Test:** a native unit test with a 30-character format.
- **Notes:** related to UI-12 (one shared safe-format helper).

<a id="ui-29"></a>
### UI-29: SendContactReport appends one line per contact into text[0x2000] without a bound

- **Verdict:** confirmed (practically only with the community-patch option)
- **Cause:** CRadioReports::SendContactReport (Menu/RadioReports.cpp:913-962) builds `char text[0x2000]` with `strcat(text, "\n"); strcat(text, line);` for every contact in `contacts`, with no length test. Each line is one of strings 0x106a/0x106b ("Convoy sighted.|Estimated speed %d knots.|Estimated course %d degrees.", about 78 characters).
- **Trigger:** about 100 matching contacts. Vanilla keeps only enemy warship/sub-class contacts reported in the last 300 s (`CP_RADIO_FRESH((c->m_flags & 1) && now - c->m_time <= 300)`), which never adds up to 100. With the community-patch WolfpackKeepAllContacts option (every contact kept) and big GWX convoys it becomes possible.
- **Effect:** stack buffer overflow in SendContactReport (it overwrites the frame, line/header, and the return address), so a CTD or corruption when the report is sent.
- **Fix:** before each append, stop the loop if `strlen(text) + strlen(line) + 2 > sizeof(text)`. Reports that fit are unchanged.
- **Test:** a native unit test with a stubbed contact list of 200 entries. In-game only for the full path.
- **Notes:** the [HSie] relation is as in the audit, and the bound needs no switch.

<a id="ui-43"></a>
### UI-43: LoadMapMaterials: unbounded %s into tga[260], and stale values when a key is missing

- **Verdict:** confirmed for the overflow (mods only); the stale-value part is behaviour, not A
- **Cause:** LoadMapMaterials (Menu/NavMap.cpp:2329-2362) does `sscanf(str, "0x%x,0x%x,%s", &w, &h, tga)` with `char tga[260]` and no width. In the MatSymb loop, w, h and tga are not reset, so a missing key reuses the previous entry (a duplicate icon).
- **Trigger:** a Maps.cfg (mod) path of 260 characters or more. The stock lines are at most 140 characters, and all of Mat0..8 and MatSymb00..43 are present.
- **Effect:** a stack overflow in LoadMapMaterials at mission start.
- **Fix:** use `%259s` in both sscanf calls. Keep the stale-value behaviour (a mod with a missing key relies on seeing the duplicate icon today; changing it would change what is shown).
- **Test:** a native test with a crafted Maps.cfg line of 400 characters.
- **Notes:** the audit's "reset tga" idea is a visible change for incomplete mod configs, so leave it out of A.

<a id="ui-44"></a>
### UI-44: Loading page: strcpy of the mission path into path[0x200]; briefing copy unterminated

- **Verdict:** milder than the entry (practically unreachable)
- **Cause:** CLoadingPage::Start (Menu/PageLoading.cpp:412-445) does `strcpy(path[0x200], g_LastMission)` (g_LastMission[1024]) and `strcpy(path, g_customMission)`, then `strcpy(path + sep + 1, "media.cfg")`. The career arm does `strncpy(m_text[10000], m_patrols[cur][patrol].m_desc, 10000)`, but m_desc is a 0x200-byte field (SH3/GameShared.h:69), so the 10000-character case cannot happen. It would only read on if m_desc were unterminated, and m_text would still be terminated by the padding.
- **Trigger:** g_LastMission is built from GetDataPath() + "/mission.mis" or from a mission path. A path over 511 characters is beyond the ANSI MAX_PATH (260) that every file API in this code uses, so such a mission could not load anyway.
- **Effect:** in theory a stack overflow. Not reachable with working paths.
- **Fix:** `lstrcpyn(path, g_LastMission, sizeof(path))` (and the same for g_customMission), and test `sep + 10 < sizeof(path)` before the media.cfg append. Cheap, and no change for real paths.
- **Test:** a native unit test with a 700-character g_LastMission.
- **Notes:** the briefing sub-claim is wrong (the source buffer is 512 bytes).

<a id="ui-46"></a>
### UI-46: Command and context names copied into fixed buffers without a bound

- **Verdict:** confirmed (mods only)
- **Cause:** GetCrewGroup (sh3commands/SH3Commands.cpp:35-46) does `strcpy(buf[128], name)`. SH3Commands::GetCommandID (205-226) copies characters into `buf[128]` until the first character that is not alphanumeric or a space, with no length limit. Callers pass cfg values (Commands_<lang>.cfg Name, Dials.cfg Cmd, Patterns.cfg Command, menu cfg) and state-machine action arguments.
- **Trigger:** a cfg value or AI-graph argument of 128 or more alphanumeric characters (mods). Stock names are short.
- **Effect:** a stack overflow (the return address of GetCommandID or GetCrewGroup), so a CTD at load.
- **Fix:** stop the copy at 127 characters in both functions (`p < buf + sizeof(buf) - 1`, `lstrcpyn`). A name longer than any command never matched anyway.
- **Test:** a native unit test with a 300-character name.
- **Notes:** `isalnum(*p)` on a negative char (non-ASCII) is undefined in the VC7.1 CRT (table read before the start). Cast to unsigned char in the same fix.

<a id="gb-01"></a>
### GB-01: Session room: a peer's boat name is read into the 16-byte player record with ReadString (up to 255 bytes)

- **Verdict:** confirmed (multiplayer peers)
- **Cause:** CGameSettingsMessage::Serialize type 2 (SH3/Pages/PageNetSession.cpp:660-668) does `p = NetStateS()->FindPlayer(m_value, 0); st->SerializeString(p->m_10); ...`. CNetStream::ReadString (SH3/Pages/NetStream.h:93-107) reads a length byte (0..255) from the packet and writes `len` bytes plus a NUL into `s`, with no capacity argument. CNetPlayerInfo::m_10 is `char[0x10]` at +0x10 of a 0x30-byte record (NetSettings.h:158-172), so a length of 16 or more overwrites m_side, m_ready, m_joined, m_ping and m_id, and from 32 up the memory after the record (Multiplayer.act's heap). m_value (the target player id) also comes from the packet.
- **Trigger:** a peer whose boat-class string is 16 characters or longer (a modded boat class, see SH3B-46's sender-side strcpy), another build, or a damaged or hostile packet. Stock boat names are shorter.
- **Effect:** every receiver corrupts its player list (wrong id, side or ready state), and with 32+ bytes the heap after the record, so a CTD later, often in Multiplayer.act.
- **Fix:** read into a local `char tmp[256]` with ReadString, then `lstrcpyn(p->m_10, tmp, sizeof(p->m_10))`. Optionally ignore a type 2 message whose m_value is not the sender's id. The wire format and all stock exchanges are unchanged.
- **Test:** a native unit test of Serialize (read mode) with a crafted CNetStream buffer (type 2, a 40-character string), checking a canary after the record.
- **Notes:** the record is 0x30 bytes in our header (the audit says 0x34, SPagePlayer). Either way the overflow passes its end.

<a id="sh3b-12"></a>
### SH3B-12: Patrol list label sprintf into 28 bytes from a localized format

- **Verdict:** confirmed (mods only)
- **Cause:** `CPagePatrolHist::FillPatrolList` (PagePatrolHist.cpp:257-262, 0x463760): `char buf[28]; sprintf(buf, MenuStr(0x5f), m_number + 1);` with a format from the menu string table.
- **Trigger:** stock strings are "Patrol %3d" (en) and "Feindfahrt %3d" (de), 10 and 14 characters of output: no overflow. A translation or mod whose string 95 produces 28 or more characters; or a NULL string (id missing from a truncated file: sprintf with a NULL format crashes).
- **Effect:** stack overwrite in FillPatrolList (saved registers / return address): CTD when Logs > patrol report opens.
- **Fix:** `_snprintf(buf, sizeof(buf) - 1, fmt ? fmt : "%d", n); buf[sizeof(buf) - 1] = 0;` (or a larger buffer; the list box copies or keeps the pointer as now, check the list type before shrinking lifetime). Same text for stock strings.
- **Test:** native unit test with a 40-character format; or emucheck of 0x463760 with a patched string table.
- **Notes:** AddItem(buf) of a stack buffer only works if this list box copies its items (type 1/2); if it is type 0 the rows would point to a dead buffer. Not a crash in practice since the list shows correct text, so the list copies; keep that.

<a id="sh3b-14"></a>
### SH3B-14: Career-folder list: no count bound, and folder names strcpy'd into 0x32 / 0x34 / 0x31-byte buffers

- **Verdict:** milder than the entry (the length threshold is higher than the example suggests)
- **Cause:** `CPageSetPlayerName::ListCareers` (PageSetPlayerName.cpp:70-105, 0x4527f0) does `strcpy(m_names[n++], fd.name)` for every subfolder of `<user>\data\Cfg\Careers` into `char m_names[100][0x32]` (+0x128), with no `n < 100` test and no length test (names up to 259 characters). Selecting a row (Message 0xaaaa000e, line 216-220) then runs `strcpy(m_oldName /*0x34, +0x14b0*/, item)` and `strcpy(g_PlayerName /*0x31*/, m_oldName)`; the delete button (line 196-202) copies into both as well.
- **Trigger:** a career folder name of 50+ characters (49+ for g_PlayerName, 52+ for m_oldName). The entry's example "Kretschmer backup before patrol 7" (33 characters) does not overflow anything; names copied by players as backups can still reach 50 characters ("Kretschmer - backup before patrol 7 - 1941-05-03 GWX" is 52). 100+ folders: very unlikely.
- **Effect:** a long name in slot k < 99 runs into slot k+1, which the next strcpy then overwrites, so the row shows the long name's first 50 bytes followed by the next folder's name (no corruption outside the array). Selecting that row copies the merged string: past `m_oldName` it overwrites `m_back`, `m_highlight`, `m_14ec` (+0x14e4..0x14ef; `m_14ec->SetText` on the next line then calls through a text pointer: CTD), and past `g_PlayerName` (0x5f5f60) the globals that follow it (g_startYear 0x5f5fb4 and others for names over 84 characters). In slot 99, or with 101+ folders, the write goes past `m_names` into `m_oldName` and the pointers.
- **Fix:** skip folder names of 0x31 or more characters (they cannot be career names: the name edit box allows 17) and stop at 100 entries. Every name the game can create is listed as before.
- **Test:** native unit test or emucheck of 0x4527f0 with a temp Careers folder holding a 60-character folder name and 101 folders; check the canary at +0x14b0.
- **Notes:** SH3B-15 is the same function's cwd buffer.

<a id="sh3b-15"></a>
### SH3B-15: ListCareers: getcwd into a smaller buffer; cwd not restored on one path

- **Verdict:** milder than the entry (the stack overrun needs a 256-259 character current directory; the cwd leak is unreachable)
- **Cause:** `char cwd[0x100]; getcwd(cwd, 0x104);` (PageSetPlayerName.cpp:72-76): getcwd is told the buffer has 0x104 bytes, so a current directory of 256..259 characters writes up to 4 bytes past `cwd` (the next frame slot). The `h == -1` return (line 88-91) skips `chdir(cwd)`, but it cannot happen: if the chdir into Careers worked, "*" matches "."; if it failed, the search runs in the unchanged cwd, which also matches ".", and nothing needs restoring.
- **Trigger:** the current directory is the game folder; Windows limits it to MAX_PATH - 2 (258) characters, so the overrun needs a game installed at a path 256-258 characters long. Practically never.
- **Effect:** up to 4 bytes of the path's tail overwrite the adjacent local (`path[]` or the frame's saved data, depending on the original layout): wrong path or a CTD when the career list is built.
- **Fix:** declare `char cwd[MAX_PATH]` (or pass `sizeof(cwd)`), and restore the cwd on every exit (harmless). No behaviour change.
- **Test:** native unit test only (needs a deep directory); or an emucheck of 0x4527f0 with a mocked getcwd result of 259 characters and a canary.
- **Notes:** in our build the frame layout must stay as in sh3.exe (0x624) for the match; the fix can be gated in the fix build.

<a id="sh3b-19"></a>
### SH3B-19: Museum GetCategory strcpy of a localized string into 20 bytes

- **Verdict:** confirmed (translations/mods only)
- **Cause:** `CPageMuseum::GetCategory` (PageMuseum.cpp:150-166, 0x467380): `char name[20]; strcpy(name, ListItem(m_categories, m_categories->m_sel));`; the items are menu strings 0x59b..0x59e (ids 1435-1438).
- **Trigger:** stock texts are at most 14 characters ("Handelsschiffe"); a translation or mod with a category name of 20 or more characters ("Navires de commerce" is 19, so French-style translations are close). Also `ListItem` with `m_sel == -1` if that can happen (not traced).
- **Effect:** stack overwrite in GetCategory (return address within a few bytes): CTD when the category list is clicked.
- **Fix:** compare the list item directly (`const char* name = ListItem(...)`, then the same strcmpi chain) without copying. Identical results.
- **Test:** native unit test with a 40-character category string.
- **Notes:** none.

<a id="sh3b-44"></a>
### SH3B-44: Multiplayer chat: text from peers can overflow the 64 KB join buffer

- **Verdict:** confirmed (multiplayer peers)
- **Cause:** `CPageNetSync::Action` (PageNetSync.cpp:304-313, 0x485ec0) rebuilds `m_text` (`new char[0x10000]`) with `strcat(m_text, "\n"); strcat(m_text, l->m_text);` over all lines, without a bound. Lines come from `HandleMessage` (382-391): `sprintf(buf, "(%s): %s", name, msg->m_text); AddLine(buf, msg->m_time);`, where the text is up to 255 bytes (ReadStr length byte) and the display time comes from the network; `AddLine` keeps 0 as "forever" (184-187) and Action only expires lines with `m_time != 0` (296-302); a NaN time never satisfies `<= 0`.
- **Trigger:** a peer sending about 240 lines of 255 characters that do not expire (time 0 or NaN), or faster than they expire. A stock client sends a fixed display time and a human cannot type that fast, so it needs a modified client or a bot. LAN/direct multiplayer only.
- **Effect:** heap overflow past the 64 KB buffer on every receiver: heap corruption, CTD.
- **Fix:** cap the number of lines (drop the oldest above e.g. 64), clamp the received time to (0, 60] (NaN and <= 0 to a default), and build the text with a bounded append. Normal chat unchanged.
- **Test:** native test of AddLine/Action with 300 lines of 255 characters and time 0.
- **Notes:** SH3B-45 covers the player lookup in the same function.

<a id="sh3b-46"></a>
### SH3B-46: Net session: FindPlayer result used unchecked; boat name strcpy into 16 bytes

- **Verdict:** milder than the entry
- **Cause:** in `CPageNetSession::HandleMessage` case 2 (PageNetSession.cpp:559-565) the code runs only when `msg->m_value == GetLocalID(0)`, so `src = FindPlayer(msg->m_value, 0)` looks up the local player itself and is NULL only while the local player is not in the list (join/teardown); then `strcpy(dst->m_10, src->m_10)`. In Message 0xaaaa000e (699-702) `strcpy(GetLocalPlayer()->m_10 /*char[0x10]*/, GetSelText())` copies the selected boat-class list text without a bound (NetSettings.h:160-163: `m_side` at +0x20, `m_ready` at +0x22, so 16 characters still fit and a 17+ character text overruns into `_pad`/`m_side`/`m_ready`).
- **Trigger:** a settings message for the local player arriving before the local player record exists, or after it was removed (narrow window); a boat-class list entry of 17+ characters (mods with long class display names). Stock class names are short.
- **Effect:** NULL read (CTD); with a long class text the local player's side/ready bytes are overwritten and then sent to the other players (wrong side or ready state shown).
- **Fix:** `if (!src) return true;`; copy with `strncpy(dst, text, 15); dst[15] = 0;`. Stock behaviour unchanged.
- **Test:** native test of the copy with a 30-character text; emucheck of 0x4830a0 with FindPlayer returning NULL.
- **Notes:** the entry's "a player who has just left" does not fit: the message is about the local player.

<a id="gd-21"></a>
### GD-21: movietex NO_PRELOAD modes give the texture the raw decoded frame buffer, which can be smaller than the texture (over-read) and has a different row pitch

- **Verdict:** confirmed (code); unreachable with stock data
- **Cause:** in the NO_PRELOAD modes movietex creates the texture as `m_nWidth x texHeight` (movietex.cpp:208-219: width rounded down to a power of two, height rounded down and then doubled when not a power of two, e.g. 512x300 -> 512x512, 640x300 -> 512x512), but each frame does `(*m_ppTexture)->SetData((char *)m_pBinkBuffer, 0)` (284-297) with a buffer of `Width * Height * 4` bytes (199) and the decoder's row pitch (`Width * 4`). An upload of the full texture reads `(texW*texH - W*H) * 4` bytes past the buffer (512x300: 0x6a000 = 434 KB) and, for a width that is not a power of two, uses the wrong pitch. The AVI branch passes `AVIStreamGetFrame(...) + 1` the same way.
- **Trigger:** a material with a "movietex" controller in PlayMode NO_PRELOAD_LOOP/NO_PRELOAD_SEQUENTIAL and a movie whose height is not a power of two. No "movietex" controller occurs in stock data (text search; the only .bik references are the menu's own movies in menu_1024_768.ini), so mods only.
- **Effect:** heap over-read on upload (CTD if it crosses into unmapped memory) and skewed or garbage rows.
- **Fix:** decode into `m_pBuffer` (texture-sized) with the texture pitch, as the PRELOAD path already does, and pass `m_pBuffer` to SetData. Whether the renderer copies `pixels` at full size was not traced; the fix is safe either way.
- **Test:** native test with a 512x300 Bink file and a guard page after the frame buffer (or emucheck of 0x10001c30 with a mocked SetData that reads texW*texH*4 bytes).
- **Notes:** the negative-pitch question in the audit entry (bottom-up copy start address) stays open; it only affects image orientation.

<a id="sh3a-03"></a>
### SH3A-03: CNetText::Serialize reads an unbounded length from the network into m_text[1000]

- **Verdict:** confirmed
- **Cause:** `CNetText::Serialize` (0x004093c0): on read, `s->ReadInt(&len); return s->SerializeBytes(m_text, len);` - `len` comes from the peer and is never compared with `sizeof(m_text)` (1000). `SerializeBytes` stops only at the end of the received packet (sticky `error` in ReadByte), so the copy length is the attacker-controlled min(len, bytes left in packet). No terminator is forced after the read.
- **Trigger:** multiplayer peers only: a client receiving the briefing message from a host with a different build, a damaged packet or a malicious host. Two stock SH3 1.4b peers always send `strlen + 1 <= 1000`. Low likelihood (LAN MP is rare).
- **Effect:** bytes past `CGame::m_net.m_text.m_text` (CGame+0x164, end +0x54c) overwrite `m_3f0`, the rest of CNetSettings (to +0x65c) and the CGame members after it (page / sim pointers): CTD later. An unterminated text (len bytes without a 0) is read past its end by strlen/draw.
- **Fix:** read `len` into a temporary; if `len > sizeof(m_text)` fail the message (return false, leave m_text unchanged) or read the first 1000 bytes and skip the rest; after the read set `m_text[sizeof(m_text) - 1] = 0` (and `m_text[len-1]` for short ones). Valid packets are unchanged.
- **Test:** native unit test of CNetText::Serialize with a CNetStream over a crafted buffer (len = 5000, 5000 payload bytes; and len = 10 without a 0); or emucheck on 0x004093c0 checking writes stay inside +0x08..+0x3f0.
- **Notes:** related KNOWN ReadString/ReadStr (NetStream.h) unbounded 256-byte writes.

<a id="sh3a-04"></a>
### SH3A-04: CNetSettings::FillSession overflows the session description (mission path into 0x40 bytes)

- **Verdict:** confirmed
- **Cause:** `CNetSettings::FillSession` (0x00409ab0) does `strcpy(desc->m_133, g_LastMission)` (char[1024] path into a 0x40 field at +0x133) and `strcpy(desc->m_122, m_25)` (0x13 source into a 0x11 field). The store order is m_198, m_194 first, then m_133: a path longer than 0x61 (97) characters overwrites the already stored session type m_194 / realism preset m_198 (+0x194/+0x198); m_173, name, m_122, m_maxPlayers, m_184, m_port, m_seed are rewritten afterwards, `_190` is not; a path of 0x6d (109) or more characters runs past the 0x1a0-byte struct into Multiplayer.act's state object (desc comes from `state->GetDesc()`). m_25 of 17-18 characters writes its tail and terminator into the first bytes of m_133.
- **Trigger:** hosting a session (`StartNetGame`) while `g_LastMission` (main.cfg [PLAYER] LastMission, or `<data path>/mission.mis` from PageLoadInMission/PageReplay, or `<data path>/themap.map`) is 64+ characters. With a Documents-based data path this is common (`C:\Users\<name>\Documents\SH3\data\...` + file easily exceeds 63; > 97 is plausible with OneDrive/long names).
- **Effect:** 64..97: only the announced mission name field is cut/unterminated (the description's strings run into each other); 98..108: wrong session type / realism preset announced; 109+: heap corruption of Multiplayer.act state, CTD later.
- **Fix:** bounded copies `strncpy(dst, src, sizeof(dst) - 1); dst[sizeof(dst)-1] = 0;` for m_133, m_173, name and m_122, and store m_194/m_198 after the strings. Hosts with short paths announce the same data as before.
- **Test:** emucheck harness on 0x00409ab0 with a 200-character g_LastMission and a 0x1a0-byte desc in a guarded buffer; check m_194/m_198 and the bytes after +0x1a0.
- **Notes:** what clients do with a truncated m_133 (it is only a mission name hint) is not established; the truncation itself has no gameplay effect for LAN games because the mission is sent separately.

<a id="sh3a-05"></a>
### SH3A-05: PageFinal::FillResults appends objective lines into two 200-byte buffers without a bound

- **Verdict:** confirmed (stock data already overflows box 0 by a few bytes, but harmlessly; the damaging cases need mods)
- **Cause:** `CPageFinal::FillResults` (0x00455df0) does `sprintf(m_results[k] + strlen(m_results[k]), "%s -> %s\n", o->m_name, MenuStr(o->m_result + 0x243))` for every objective of type k (ObjType 0 = box 0, 1 = box 1) with no size check; `m_results[2][0xc8]` at +0x4338, followed by `m_timeStopFrames` (+0x44c8), `m_44cc[0x34]` and the end of the 0x4500-byte object. Overflow of box 0 runs into box 1, and box 1's later `strlen` then starts after box 0's tail. `MenuText::SetText` only stores the pointer, so the boxes show whatever the buffers hold.
- **Trigger:** stock data: the English academy Navigation exam (4 primary objectives, names 24+28+47+45 chars) needs 205 bytes when all are "Incomplete" (579), 5 bytes into box 1; the German Navigation exam needs ~270 bytes (70 into box 1). Neither has secondary objectives, so nothing visible. Corruption of `m_timeStopFrames`/`m_44cc` needs > 0x190 bytes (both are rewritten right after FillResults in ResetAlpha: `strcpy(m_44cc, ...)`, `m_timeStopFrames = 2`, so even that is mostly repaired); heap corruption past the object needs > 0x1c8 bytes in total: user/GWX single missions with ~8+ long objectives or long translations.
- **Effect:** stock: none visible (box 1 unused). With secondaries: box 1 starts with box 0's tail. > 456 bytes: heap corruption after the page object, CTD later.
- **Fix:** `_snprintf(m_results[k] + len, sizeof(m_results[k]) - len, ...)` with a terminator (lines that do not fit are dropped), or enlarge the buffers (e.g. 0x800 each, which changes the layout of a reconstructed class: fine for the rebuild, not for an in-place patch). Texts that fit are unchanged; the stock German Navigation text would be cut with the bounded copy, so prefer larger buffers to keep it visible in full.
- **Test:** emucheck on 0x00455df0 with a crafted objective list (10 objectives x 60 chars) and a guarded object end; plus the stock German Navigation exam as a regression case.
- **Notes:** the audit's "about four lines" estimate is right; the stock academy exam already reaches the boundary.

<a id="sh3a-17"></a>
### SH3A-17: CMenuProgressBar copies its caption into a fixed 0x19-byte buffer; NULL text leaves the pointer uninitialised

- **Verdict:** milder than the entry (no stock or plausible caption reaches 25 characters)
- **Cause:** ctor (0x00449fe0), copy ctor (0x0044a1a0) and `SetText` (0x0044a270) do `m_charText = new char[0x19]; strcpy(m_charText, text);`. The ctor and copy ctor set `m_charText` only `if (text)` / `if (src.m_charText)`, otherwise it is left as allocated (garbage unless the allocator zeroes), and the copy ctor does not copy `m_border`.
- **Trigger:** callers pass "M" (Game.cpp:1682/1972, plus SetText("?")), "" (PageBarracks m_1300) and MenuStr(0x249)/(0x24a), which are "M"/"F" (en) and "M"/"E" (de): single letters drawn in an 8-pixel bar. Overflow needs a language mod that puts 25+ characters there; NULL text needs a menu-string file that lacks 0x249/0x24a (MenuStr returning NULL). The copy ctor is used only by CloneItem (menu editor).
- **Effect:** heap overflow of the 25-byte block (CTD later); with NULL text, the destructor deletes and Draw measures an uninitialised pointer (CTD); clones draw the border with garbage width.
- **Fix:** allocate `strlen(text) + 1` (all three sites), set `m_charText = NULL` in both ctors' else paths and handle NULL in SetText, copy `m_border` in the copy ctor. Captions that fit are drawn identically.
- **Test:** native unit test (construct with a 40-char caption and with NULL under a debug heap); emucheck on 0x0044a270 with a guarded heap block.
- **Notes:** none.

<a id="sh3a-18"></a>
### SH3A-18: Log file paths built in 0x100-byte stack buffers from the user path and player name

- **Verdict:** milder than the entry (needs a user path of ~180+ characters)
- **Cause:** `CPageCaptainLog::ResetAlpha` (0x00475ff0) and `CPageFinal::Message` (0x00455480) use `char path[0x100]; sprintf(path, "%s\data\cfg\Careers\%s\Log_%d.cfg", GetUserPath(), g_PlayerName, n);`. The fixed parts are 18 + 5 + 4 characters plus up to 3 digits; g_PlayerName is up to 0x30, so the buffer overflows when strlen(user path) + strlen(name) > ~226, i.e. a user path above ~178 characters with a 48-character name. All other career paths use 0x400 buffers.
- **Trigger:** `GetUserPath()` is `<My Documents>\SH3` (FileManager/UserPath.cpp). Normal paths are 30-70 characters; reaching 180+ needs deep folder redirection. A path that long also exceeds MAX_PATH for the resulting file, so file I/O would fail anyway. Very rare.
- **Effect:** a stack overflow of up to ~78 bytes (return address / saved registers): CTD at patrol end or when opening the captain's log. Secondary: `BuildLogText` (MenuMovie.cpp:562) `strcat`s title + text into `m_pageText` (0x237e bytes) unbounded; typed entries are limited to 0x3f6 characters, so only a hand-edited Log_%d.cfg with a > 9 KB entry overflows it.
- **Fix:** `char path[0x400]` (or `_snprintf(path, sizeof(path), ...)` + terminator) at both sites; bound BuildLogText by the buffer size (`strncat` with remaining space). Normal paths unchanged.
- **Test:** native test with a crafted 200-char user path (GetUserPath stub) through emucheck of 0x00475ff0; unit test of BuildLogText with a 10 KB text.
- **Notes:** none.

<a id="sh3a-29"></a>
### SH3A-29: PageComMain reads user.dat records with strcpy (no terminator guaranteed)

- **Verdict:** confirmed (damaged / foreign user.dat only; effect small)
- **Cause:** `CPageComMain::LoadSave` (menu load, via SaveScrollOrigin 0x00488cb0) copies the 0x11-byte name record and the 0x12-byte password record of a 0x23-byte user.dat into stack structs, then `DecodeField` (0x004884a0) does `strcpy(out, in + 1)` into `m_acc.m_name[0x10]` / `m_password[0x11]`. Nothing forces a zero inside the record, so the copy continues through neighbouring stack bytes until a zero. The game writes at most 15/16 characters + terminator (EncodeField; the cipher maps only 0 to 0), so its own files are safe.
- **Trigger:** a `<data path>/user.dat` of exactly 0x23 bytes that the game did not write. The file is only written after a successful Ubi.com login (service gone), so it exists only in old installs. Very rare.
- **Effect:** m_name overflow runs into m_password (rewritten right after); m_password overflow into m_email and further CPageComMain members, as far as the stack garbage has no zero (normally a few bytes). Page state corruption, possible CTD later.
- **Fix:** give DecodeField the destination size and copy `strncpy(out, in + 1, size - 1); out[size - 1] = 0;`. Game-written files decode identically.
- **Test:** native unit test of DecodeField with an all-0xff record; crafted user.dat.
- **Notes:** none.

<a id="sh3a-37"></a>
### SH3A-37: Captain's-log edit text and small text buffers (minor)

- **Verdict:** milder than the entry
- **Cause:** (a) `DrawValue` (0x00448830): `char buf[32]; sprintf(buf, "%.*f%s", precision, value, suffix)` - only a finite value above ~1e24 with 1 decimal (or a long suffix) exceeds 31 characters. (b) `DrawClock` (0x00448900): `strcpy(buf, GetString(0x7fe))` into 32 bytes. (c) `CPageConsole::ResetAlpha` (0x00478dd0) creates a new "GameConsole" runtime object under `g_pGame->subObjects` on every opening and never deletes the previous one; `Refresh` (0x00478ed0) always `PopContext()`s although ResetAlpha enters "Console" only when it is not already active.
- **Trigger:** (a) the callers are MapTools rulers/protractor (km distances, degrees; decimals from CP [Tycho] ToolDecimals, clamped 0..3) and the range display: map distances are at most a few 10^4 km, so no stock path reaches 32 characters; a NaN/inf prints as "1.#QNAN0"/"1.#INF00" (8 chars). (b) string 0x7fe is "N/A;not available" (en) / "N. v.;nicht verfügbar" (de), under 32; only a translation longer than 31 characters overflows. (c) every opening of the developer console page (needs the console key binding).
- **Effect:** (a)/(b) stack overflow (CTD) only with absurd values / long translations; (c) one runtime object leaked per console opening (small), and when the console was already in the context stack an extra pop removes another page's command context (keys of that page stop working until it is re-entered).
- **Fix:** `_snprintf(buf, sizeof(buf) - 1, ...)` + terminator in DrawValue/DrawClock; in PageConsole keep the created instance in a member and reuse it (create only when NULL), and remember whether ResetAlpha pushed the context, popping only then. Normal displays unchanged.
- **Test:** native unit tests of DrawValue's formatting with 1e30f and a 40-char string id; in-game console open/close cycle with a memory counter.
- **Notes:** the entry title mentions the captain's-log edit text, but no captain's-log buffer is involved in these sites; the log buffers are covered in SH3A-18.

<a id="ge-04"></a>
### GE-04: the sound library reader copies a 16-bit record length into a 16000-byte stack buffer

- **Verdict:** confirmed (damaged / tool-made SH3.sdl only)
- **Cause:** `SoundDataLib::Serialize` (SOUND 0x10008bf0): `int n = len[1]*256 + len[0];` (0..65535) then `fread(buf, n, 1, f)` into `char buf[16000]` with no `n <= sizeof(buf)` test. A second Load appends to `pData` without freeing the old list.
- **Trigger:** a Data/Sound/SH3.sdl (SHSound.cpp:231) record longer than 16000 bytes: corruption, truncation in the middle of a length field, or a broken editor. Stock records are small.
- **Effect:** stack overflow of up to ~49 KB at sound start-up (before the menu), overwriting the return address: CTD.
- **Fix:** `if (n > sizeof(buf)) { fseek(f, n, SEEK_CUR); continue; }` (or stop loading with a log line). Valid libraries load identically.
- **Test:** crafted .sdl with one record length 0xFFFF; native unit test of Serialize.
- **Notes:** the reload-append part is harmless in the game (loaded once).

<a id="ge-05"></a>
### GE-05: unbounded path copies for sound files

- **Verdict:** milder than the entry
- **Cause:** `SoundSourceCtl::Create` (SOUND 0x10007d80): `char path[256] = ""; strcpy(path, SoundDataLib::szFolder); strcat(path, file);` with `waveName[0x100]` (up to 255 chars) appended to the library folder; `Serialize` `strcpy(szFolder, file)`; `CSSource` ctor `strcpy(m_szFile, file)` into 0x104.
- **Trigger:** the folder comes from the fixed name "Data/Sound/SH3.sdl" (11 characters "Data/Sound/"), so only a WaveName of 245+ characters (library record or "File" property of a mod) overflows `path`; the szFolder copy cannot overflow; m_szFile (0x104) gets at most the 256-byte path. Very unlikely.
- **Effect:** stack overflow in Create: CTD when the sound is created.
- **Fix:** `_snprintf(path, sizeof(path) - 1, "%s%s", folder, file); path[sizeof(path)-1] = 0;` (a too-long name then fails to open, as a missing file does). Normal names unchanged.
- **Test:** native unit test of Create with a 300-character file name.
- **Notes:** none.

<a id="krn-03"></a>
### KRN-03: sGeometry copy constructor allocates texCoords * 8 but copies * 12

- **Verdict:** confirmed
- **Cause:** Kernel/Object.cpp sGeometry::sGeometry(sGeometry &) (0x1000c9b0): `texCoords = new char[numTexCoords * 8]; memcpy(texCoords, o.texCoords, numTexCoords * 12);`. A texture coordinate is 2 floats (sGeometry::Load allocates and copies `numTexCoords * 8`), so the 12 is wrong: the memcpy writes `numTexCoords * 4` bytes past the new heap block and reads as many past the source block. Verified in the vanilla binary per the audit (`shl eax,3` alloc vs `lea ecx,[eax+eax*2]; shl ecx,2` copy).
- **Trigger:** only when `sharedFlags & 2`, i.e. a controller of the source geometry targets `o.texCoords` (a UV-animation sFloatArrayController, Answer chunk 10 category 6), and the geometry is cloned (Answer case 4 when the geometry is already referenced, the CloneGeometry binding, sObject/utl::CloneObject). Needs a model with scrolling/animated UVs that is instanced more than once. Stock use not settled here; plausible in mods (animated water, flags, screens).
- **Effect:** heap overflow of numTexCoords*4 bytes into the next heap block (allocator header and whatever follows), surfacing later as a random CTD or corrupted object; plus a harmless-but-UB over-read.
- **Fix:** `memcpy(texCoords, o.texCoords, numTexCoords * 8);`. The copied values are identical (the extra 4 bytes per coordinate were garbage past the end), so no visible change.
- **Test:** native unit test: build a sGeometry with numTexCoords = N and a controller whose target is texCoords, clone it under a guarded allocator (page heap / canary after the block) and check no write past 8*N. Emucheck of 0x1000c9b0 with a crafted source object can show the 12*N memcpy length.
- **Notes:** none; the audit entry is accurate.

<a id="a2-exe-12"></a>
### A2-EXE-12: The format check did not know the size prefixes `w`, `N`, `F` and repeated prefixes

- **Verdict:** ours: defect of the stage-2 fix UI-12 (the check `StabFmtNeed`). Found by audit 2; CONFIRMED, the CRT part checked in the tool set's `output.c` (crash with deliberately odd format strings only).
- **Cause:** `StabFmtNeed` (sh3commands/StabFmt.h) checks a localised menu string before it is used as a printf format. It handled the size prefixes `h`, `l`, `L`, `I`. The VC7.1 printf also takes `w`, `N` and `F` as size prefixes, and prefixes may repeat (`%lld`, `%hhs`). The check read `%N`, `%F`, `%w` and the second letter of a repeated prefix as "not a conversion", counted no argument for it and took the following conversion letter as text.
- **Trigger:** a mod's menu string with `%Ns` where the call passes an integer: the check passed and `sprintf` used the number as a string pointer. After a `%lld` every later argument was checked against the wrong slot. No stock string uses these prefixes.
- **Effect:** a crash, or an output longer than counted, with such a string.
- **Fix:** a loop over the prefixes (StabFmt.h:63-76): `h`, `N`, `F` are skipped, `l` and `w` mark the conversion as wide (a wide `%s` is refused), `L` and `I` are refused, repeated prefixes are consumed. A refused format is printed as plain text. Every stock string still passes.
- **Test:** native tests in src/tests/sh3commands/test_commands.cpp (`StabFmtNeed("%Ns", "d", 0) == 0`, `StabFmtNeed("%ws", "s", 5) == 0`).
- **Notes:** stage 3: the VS2022 CRT reads `ll`, `z`, `j`, `t` as sizes (`ll` takes two slots) and `%F` / `%a` as conversions; the check follows the VC7.1 rules and must be revisited with the tool set change. Parent entry: [UI-12](#ui-12).

<a id="a2-exe-20"></a>
### A2-EXE-20: An over-long chat text from a peer left its remaining bytes in the message stream

- **Verdict:** ours: a loose end of the stage-2 fix SH3A-03. The verification rated it CONFIRMED-DIFFERENT: harmless in practice, because the messenger repositions the stream after every message; the finding's second half is not a bug.
- **Cause:** SH3A-03 cut a peer's text length to the 1000-byte buffer of `CNetText` (SH3/Game.cpp) and read only that many bytes. The rest of the over-long text stayed unread in the stream.
- **Trigger:** a peer that sends a text length above 1000 (a broken or hostile client). Multiplayer only.
- **Effect:** none found: the messenger sets the stream position to the end of each message itself. The fix makes the function correct on its own.
- **Fix:** after the first 1000 bytes the rest is skipped (`pos += full - len`); when the rest would pass the end of the stream, the stream's error is set and the call fails, as the full read would have (Game.cpp:2240). Under [Stability] Enabled.
- **Test:** by reading. Not run in a multiplayer session.
- **Notes:** the second half of the finding ("the terminator cuts a text of exactly 1000 characters") is NOT A BUG: a sender's text has at most 999 characters plus the NUL. Unchanged. Parent entry: [SH3A-03](#sh3a-03).

<a id="ui-10a"></a>
### UI-10a: Part (a) of UI-10: the scrambled-text draw copy is cut to its 52-byte buffer (dead code in sh3.exe)

- **Verdict:** sub-part of [UI-10](#ui-10) (original 1.4b code; unreachable in sh3.exe). The id UI-10a is the code's name for part (a) of that entry.
- **Cause:** `DrawScrambledText` (menubase/menucontrols.cpp) copies the whole text plus a NUL into a 52-byte stack buffer without a bound.
- **Trigger:** none: its only caller runs it when a list's scramble state is non-zero, and no code in sh3.exe ever sets that state. A mod or plugin that set it could reach it with a text longer than 51 characters.
- **Effect:** would be a stack overflow; not reachable today.
- **Fix:** `STAB_DO(if (len > 51) len = 51)` (menucontrols.cpp:525). Under [Stability] Enabled.
- **Test:** by reading (audit 2 reviewed UI-10a/b without a finding).
- **Notes:** full description in [UI-10](#ui-10).

<a id="ui-10b"></a>
### UI-10b: Part (b) of UI-10: text items of type-1 lists are always terminated

- **Verdict:** sub-part of [UI-10](#ui-10) (original 1.4b bug, confirmed there). The id UI-10b is the code's name for part (b) of that entry.
- **Cause:** for type-1 lists `AddItem`, `SetItem`, `InsertItem` and the shifts in `InsertItem` / `RemoveItem` (menubase/menucontrols.cpp) copy with `strncpy(item, text, m_itemLen)` into a buffer of `m_itemLen` bytes, which leaves a text of that length or more without a terminator.
- **Trigger:** a list entry of 64 characters or more in a standard list box (a long localised or modded string, a long file or mission name).
- **Effect:** the entry is drawn with garbage appended, and reads run into the next heap block. No write past the item.
- **Fix:** after each of these copies the last byte of the item is set to 0 (menucontrols.cpp:2770, 2796, 2827, 2832, 2862). Under [Stability] Enabled. A long entry changes from garbage to a text cut at `m_itemLen - 1` characters.
- **Test:** by reading (audit 2 reviewed UI-10a/b without a finding); the native test proposed in UI-10 (a list with item length 8 and a 10-character text) was not checked for.
- **Notes:** full description in [UI-10](#ui-10).

<a id="a2-cpk-10"></a>
### A2-CPK-10: MIS-41 kept the last character of an unterminated last string, which the original cuts

- **Verdict:** ours: defect of the stage-2 fix MIS-41 (a category A fix changed a result that was not a fault); confirmed (nit) by the audit 2 verification.
- **Cause:** `ReadString` terminates a string that ends at the end of the stream. The original writes `dst[n - 1] = 0`, which cuts the last character for n >= 1 and writes before the buffer only for n = 0. MIS-41 wrote `dst[n] = 0`, which keeps the character.
- **Trigger:** a state-machine file whose last string is unterminated.
- **Effect:** a string one character longer than in the original. No fault.
- **Fix:** StateMachine/StateMachine.cpp:83: `dst[n ? n - 1 : 0] = 0` with the fixes on. Only the n = 0 write (`dst[-1]`) differs from the original now.
- **Test:** by reading.
- **Notes:** related: [MIS-41](#mis-41).

<a id="gw-setprivateprofilestring"></a>
### GW-SetPrivateProfileString: Setting an over-long section, key or value overflows a stack buffer

- **Verdict:** confirmed (original 1.4b bug, GROUNDWORK.md section 4).
- **Cause:** `CIniFile::SetPrivateProfileString` (0x10006090) builds `[section]` and `key=value` with `sprintf` in a 0x2b0c-byte stack buffer without a length test.
- **Trigger:** key + value + 2 above 11020 characters, or a section name of 11017 or more. Such a value would also overflow `value[0x2800]` in SaveFileAs. Not reachable with normal game data.
- **Effect:** a stack overflow (crash).
- **Fix:** FileManager/IniFile.cpp:816: the call returns false for such input. Changes only a faulting case. Gated by [Stability] Enabled.
- **Test:** FileManager native tests with `--stability`.
- **Notes:** related: [GW-SaveFileAs](#gw-savefileas).

## Null pointer dereferences (112)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [COL-01](#col-01) | SH3Collisions / EnvSim / controllers | A received ammunition-damage message crashes when the shooter is gone or the ship has no zones or body | multiplayer only (0x50 is the replicated ammo hit). The shooter's projectile is often already gone on the rece... |
| [COL-02](#col-02) | SH3Collisions / EnvSim / controllers | SH3ColManager::Explode can pass a null AmmoDamageInfo or a null shooter into ApplyDamage | stock callers: Shell/DepthCharge/Torpedo pass the sim projectile (stock ammo .sim files carry an AmmoDamageInf... |
| [COL-19](#col-19) | SH3Collisions / EnvSim / controllers | Explossive::Explode can call RemoveObject on a static object without a grid | an explosive part of a static object hit before the static object has run its first Action (spawn-time explosi... |
| [COL-21](#col-21) | SH3Collisions / EnvSim / controllers | SinkingEffects caches the debris count and can walk off the debris list | a debris template deleted (library unload/reload) while a ship is still sinking with a cached count. In normal... |
| [COL-25](#col-25) | SH3Collisions / EnvSim / controllers | VisualDamage::OnHit before the first Action dereferences a null decal | a ship hit before its VisualDamage controller has run once: a unit spawned and hit in the same frame (area exp... |
| [COL-28](#col-28) | SH3Collisions / EnvSim / controllers | EnvSim network messages: GetMultiplayerMaster() is unchecked and creates an instance per call; m_pMgr is not initialised (suspicious) | these messages arrive only in MP, which needs Multiplayer.act loaded (so the class exists); a 0 from message 0... |
| [COL-50](#col-50) | SH3Collisions / EnvSim / controllers | BirdCtrl dereferences a NULL followed unit once that unit is deleted | stock (scene.dat has BirdCtrl, Library\Pescarus.dat exists). Mode 2 starts when FindBirdUnit picks a unit with... |
| [COL-51](#col-51) | SH3Collisions / EnvSim / controllers | BirdCtrl origin-shift message dereferences the 10 bird pointers unchecked | the world-origin move: CGameSim::Message case 12 (game/scene.cpp:1388-1402) runs whenever the player passes 20... |
| [COL-53](#col-53) | SH3Collisions / EnvSim / controllers | BirdCtrl uses the player unit and its contact list without NULL tests | the flock controller running while the game root has no player unit, or the player unit lacks the 0x2DD7AA04 c... |
| [COL-54](#col-54) | SH3Collisions / EnvSim / controllers | AnimationControl::FindAnim dereferences the lookup result before testing it; ExtAnimCtl reaches it with an unknown AnimName | any ExtAnimCtl whose AnimName has no matching AnimationObject in the loaded data (mod typo, a gun model whose ... |
| [COL-55](#col-55) | SH3Collisions / EnvSim / controllers | AnimationControl::Play links a controller into a NULL geometry's list (and moves the template) | an animation clip with a vertex (type 5) or texture-coordinate (type 6) track whose node name matches a sub-ob... |
| [COL-64](#col-64) | SH3Collisions / EnvSim / controllers | CRadarView::Init / Update / NextRange without ranges or profile | a radar screen object (mod) with no Ranges entries, or a Border of at least half the texture size. Stock: TexD... |
| [COL-68](#col-68) | SH3Collisions / EnvSim / controllers | Particle generators end without parent / owner checks | a generator created with id0 = 0 or attached to a parentless object. Stock generators come from data loaded un... |
| [COL-73](#col-73) | SH3Collisions / EnvSim / controllers | MeshAnimation assumes a cloned geometry with normals | a MeshAnimation on a clone of a geometry without normals. Loaded meshes get normals at load (Load.cpp:782 Comp... |
| [COL-74](#col-74) | SH3Collisions / EnvSim / controllers | Caustics loads caustics.tga with no checks (plugin start-up) | a replaced caustics.tga that is not 8-bit grey/colour-mapped, smaller than 512x256, truncated or empty. Also a... |
| [COL-75](#col-75) | SH3Collisions / EnvSim / controllers | Flag uses the shared flag geometry without a NULL test | flags after the root flag geometry was freed while other flags with built draw lists survive, or the first fla... |
| [COL-77](#col-77) | SH3Collisions / EnvSim / controllers | WaterInteraction: NULL parent paths and an inconsistent crossing height | NULL part: shells, depth charges or debris with WaterInteraction outside a sector hierarchy or detached from t... |
| [COL-78](#col-78) | SH3Collisions / EnvSim / controllers | WaterReflection frustum walk and stage-2 texture reset | walk: a reflected object (FrustumTest set) outside a sector hierarchy; stock reflected objects are under secto... |
| [COL-79](#col-79) | SH3Collisions / EnvSim / controllers | Various controllers dereference creation ids / parents / owners unchecked | the controller's object detached from its hierarchy (parent deleted, ChangeParent(NULL)), creation by code wit... |
| [COL-96](#col-96) | SH3Collisions / EnvSim / controllers | ExtAnim name handling and links | incomplete MngExtAnim/ExtAnimCtl data (mods); MinValue == MaxValue on a MngExtAnim; deletion of a part carryin... |
| [MIS-04](#mis-04) | Mission / SimData / StateMachine | Air group referencing an aircraft class not in the library: CTD at start-up | a ship/land .cfg with `[AirGroup n] SquadronkClass=` naming an aircraft ClassName that is not in Data\Air (mis... |
| [MIS-05](#mis-05) | Mission / SimData / StateMachine | Mission start dereferences missing platforms / countries / roster links | a mission/campaign/save naming a class or country the installed data lacks, or a roster .cfg whose ClassName h... |
| [MIS-06](#mis-06) | Mission / SimData / StateMachine | Missing string keys in data files give null-pointer CTDs (platforms/rosters/sides) | a data file missing a required key: platform cfg without ClassName, .sns entry without NodeName/LinkName, .eqp... |
| [MIS-07](#mis-07) | Mission / SimData / StateMachine | Missing name keys in mission files: null strcmp in name lookups and kill handlers | hand-edited or tool-damaged .mis files only (stock missions have all names). Low. |
| [MIS-08](#mis-08) | Mission / SimData / StateMachine | Groups without a leader are dereferenced in many places (load, quick mission, save) | (data) a group whose CommandUnitName matches none of its units (mod typo): CTD when a career patrol or quick m... |
| [MIS-09](#mis-09) | Mission / SimData / StateMachine | Destroyed-names list keeps a null roster and dereferences it when saving | SaveDestroyedNames runs only from CMission::Save / SaveLayer, i.e. Serialize / SerializeLayer. The only sh3.ex... |
| [MIS-15](#mis-15) | Mission / SimData / StateMachine | Air bases whose platform is missing crash the air-strike logic and the quick-mission generator | an air base (types 400..408 with an air group) or carrier whose class is not in the platform library. In a run... |
| [MIS-16](#mis-16) | Mission / SimData / StateMachine | Quick-mission generator: unchecked roster/country lookups | a saved quick-mission setup naming a submarine class/country the installed data lacks, or a campaign layer uni... |
| [MIS-26](#mis-26) | Mission / SimData / StateMachine | Mission/ MP load messages dereference unresolved network IDs | loading a save whose instant-save stream names an object the reloaded mission does not have (ID allocation dif... |
| [MIS-34](#mis-34) | Mission / SimData / StateMachine | FindContactInSector reads the own contact before the null tests | the "IsContactTarget" condition (22 uses in the stock watch-officer graphs, e.g. Library/POSW.dat, POSWR.dat, ... |
| [MIS-57](#mis-57) | Mission / SimData / StateMachine | UpdateContact dereferences a leaderless group's null m_pLeader | a group whose leader is 0 (MIS-08: CommandUnitName not resolving in mod data, or RemoveUnitFromGroup taking th... |
| [MIS-64](#mis-64) | Mission / SimData / StateMachine | Selection holder FindByID results are used unchecked for every unit object, every frame | any unit object whose node lacks the 0xa667529f selection-holder controller or has no sub-object list: a mod u... |
| [MIS-65](#mis-65) | Mission / SimData / StateMachine | CSubTargeting::Init can leave the TDC, selection and gun helpers null; every user dereferences them | a player unit without the expected 0x2e7a6593 sub-object (bad mod .sim/.eqp for a submarine). Stock boats have... |
| [MIS-66](#mis-66) | Mission / SimData / StateMachine | Null test, then dereference anyway: `v->m_pPlayer` in four crew target pickers | a crew target order (0xe5-0xe8, 0xf2-0xf5) processed while SH3Commands::s_pSH3Commands or its view is not set.... |
| [MIS-67](#mis-67) | Mission / SimData / StateMachine | g_pOwnContact is dereferenced unchecked by the contact-creation and closest-contact paths | a contact created on the first simulated frame of a mission (before the first targeting update), or whenever M... |
| [MIS-77](#mis-77) | Mission / SimData / StateMachine | Other unchecked engine lookups in the crew AI (lower likelihood) | a player boat whose 3D/sim tree lacks an expected node (bad mod data). Stock boats are complete. |
| [MP-23](#mp-23) | Multiplayer (saves) / MessageNet / Sensors | CSensorsCtl::UpdateSensors dereferences the unit pointer without the null test UpdateOmniscient has | while the player boat's sensors run, a scene object in the units list that has a unit controller but no missio... |
| [MP-24](#mp-24) | Multiplayer (saves) / MessageNet / Sensors | CSensorsCtl::Action and UpdateSensorStates do not test m_pSub, m_pRootUnit or m_pCrew | mod data: a sensors controller on an object without the unit controller, or under a root that is not a unit ob... |
| [MP-28](#mp-28) | Multiplayer (saves) / MessageNet / Sensors | Missing null tests in the session page's failure paths | MP only, rare: the client object is released while the page is in state 2 (QueryConnection returns 0); leaving... |
| [GC-07](#gc-07) | EnvSim (gap pass) | UpdateWaves calls m_pClouds unchecked; the sun and moon objects found by name are used without tests | an environment or sky mod (or a damaged scene.dat) without the Clouds child; any other object named "Sun"/"Moo... |
| [GC-11](#gc-11) | EnvSim (gap pass) | EnvColors lookups dereference an empty weather list | an EnvColors data block without WeatherTypes, or with a type without Colors (a broken or partial environment m... |
| [SIM-04](#sim-04) | SH3Sim / Sim / game | Leader() can return NULL; three callers use it unchecked | a formation leader whose commander object is destroyed without going through Leave (unit/controller removed by... |
| [SIM-05](#sim-05) | SH3Sim / Sim / game | cmdr_AIShip::LeaveFormation hands its orders to a ship that may not be in a group | stock data: an escort leading a formation (convoy/task force with a destroyer as leader) is on a role-1 attack... |
| [SIM-102](#sim-102) | SH3Sim / Sim / game | Firing a tube without an external door dereferences a null door controller | a boat whose tube has no (or an unresolvable) ext_door and that has the +0x344 sound object, i.e. the player's... |
| [SIM-109](#sim-109) | SH3Sim / Sim / game | A pending bomb dereferences its carrier link without a null test | the airplane's controller deleted while the pending bomb (a child of the airplane object) still updates. I fou... |
| [SIM-115](#sim-115) | SH3Sim / Sim / game | Spawned ammunition / model parts used without null tests (mod-data CTDs) | a mod gun/rack/torpedo whose "shell"/"bomb"/"type" object has no matching controller, or whose model has a dum... |
| [SIM-117](#sim-117) | SH3Sim / Sim / game | Hedgehog fires a spigot pair after testing only its first bomb | a save / state stream in which only the second bomb of a pair is gone. Normal saves write both bits of a fired... |
| [SIM-202](#sim-202) | SH3Sim / Sim / game | LoadSceneFile and CForest dereference a null object when the file loads nothing | a Locations.cfg FileName or Terrain.cfg ForestName naming a missing or broken .dat (terrain/harbour mods); sto... |
| [SIM-203](#sim-203) | SH3Sim / Sim / game | Terrain height lookups use the tile cache result without a null check | a terrain mod with a missing tile, a damaged TerrainData.BFI, or forests/locations of a sector at the 180 deg ... |
| [SIM-205](#sim-205) | SH3Sim / Sim / game | CTerrainSector::Build uses the result of CTerrainTypes::Find without a null check | a Terrain.cfg whose DefaultTerrType has no TerrainTypeDef, or an IdxConversion entry mapping to an undefined t... |
| [SIM-216](#sim-216) | SH3Sim / Sim / game | CSceneLoader::Answer dereferences a null object / ID-conflict lookup | a broken object chunk, or a material/object chunk that the base loader rejects (so the head keeps another ID),... |
| [SIM-217](#sim-217) | SH3Sim / Sim / game | Building a crew figure dereferences missing models and parts | crew face/body mods with a missing file, a renamed dummy or a one-part head model. Stock models have both part... |
| [SIM-223](#sim-223) | SH3Sim / Sim / game | The sky/sun objects are used without null checks | environment/sky mods whose scene.dat lacks the Sky/Sun objects or the sun's material. Stock scenes have them. |
| [SIM-225](#sim-225) | SH3Sim / Sim / game | Mine and net placement assumes that the library objects exist | a data/Library mod that drops or renames these objects. Stock library has them. |
| [GA-06](#ga-06) | sh3.exe pages (gap pass) | Torpedo page Action derefs the torpedo room found in network games without a NULL test | a network game where the player's unit has no torpedo controller when the page is shown (unit being built or r... |
| [GA-11](#ga-11) | sh3.exe pages (gap pass) | Chat range tests dereference g_pOwnContact without a NULL test | a chat line sent or received in a multiplayer game while the own contact does not exist (just after the start,... |
| [GA-15](#ga-15) | sh3.exe pages (gap pass) | Menu items found by ID dereferenced without a test where sibling code tests them | a UI mod that drops or renumbers one of these items. Stock menu files have them. |
| [UI-02](#ui-02) | Menu / camera / commands / movies | movietex with a .bik movie in a PRELOAD play mode (the default) writes through NULL every frame | a material with a movietex controller whose AVIFileName ends in ".bik" and whose PlayMode is 0 or 1. Stock SH3... |
| [UI-06](#ui-06) | Menu / camera / commands / movies | Menu cursor: missing Mouse.cfg or cursor bitmap makes DrawCursor read m_cursor[-1] or a NULL texture; unknown cursor names overflow msg[64] | a missing or edited data/Menu/MouseCurs/Mouse.cfg, or a missing cursor .tga. Stock files are complete (16 curs... |
| [UI-14](#ui-14) | Menu / camera / commands / movies | UpdateMenuTooltip dereferences a NULL label text | a menu ini ToolTipText id (mod) beyond the loaded language file's MaxStrings, or a translation with fewer stri... |
| [UI-21](#ui-21) | Menu / camera / commands / movies | Ruler and range tools crash on an odd number of points (corrupt or edited .map file) | a `<save>.map` whose [Ruler] or [Range] PointsNb is odd (hand-edited or truncated). Points made in the game al... |
| [UI-26](#ui-26) | Menu / camera / commands / movies | Unchecked engine lookups in the command handlers | Multiplayer.act missing or not registered (stripped installs, our DLL rebuild in progress), or a boat or sub c... |
| [UI-33](#ui-33) | Menu / camera / commands / movies | Periscope overlay: unchecked menu lookups (m_bar, stern group, handles, recognition page) | a menu_1024_768.ini mod that lacks item 0x140000 (gauge bar), the stern lamp group (page id + 0x110000) or one... |
| [UI-35](#ui-35) | Menu / camera / commands / movies | Page navigation: FindByID results unchecked; Navigate can spin forever | a menu ini or page mod with a missing previous-page id, or nav links that form such a cycle (an asymmetric cha... |
| [UI-36](#ui-36) | Menu / camera / commands / movies | Terrain palette: Terrain.act used unchecked | a missing or short data/Terrain/Pal/Terrain.act (stock: 768 bytes) or a texture creation failure. |
| [GB-04](#gb-04) | sh3.exe net pages | Session room Action uses GetLocalPlayer() without the NULL test it makes a few lines earlier | a frame in which the session's player list lacks the local id: after being kicked or after the host left (the ... |
| [GB-05](#gb-05) | sh3.exe net pages | Net results page: FindPlayer result used unchecked in FormatRow (every frame) and Compare | the results page after a multiplayer game whose mission-state slot ids and the started-game roster differ (a l... |
| [GB-08](#gb-08) | sh3.exe net pages | StartGame uses the boat-list entry and the local player unchecked | a boat list with no entries (CSubTypeList::Fill finds no playable boat: data mods) when the game starts, or GB... |
| [GB-09](#gb-09) | sh3.exe net pages | LAN lobby Action dereferences the session state right after finding it NULL | the LAN lobby shown while the multiplayer master has no state object (Multiplayer.act missing or failed to cre... |
| [GB-10](#gb-10) | sh3.exe net pages | Navigation map page uses GetMapView(0x23) without a NULL test (attack map: the same with 0x25) | a Maps.cfg (mod) without the Navigation_map / Attack_map view (see UI-20). Stock has both. |
| [GB-14](#gb-14) | sh3.exe net pages | Multiplayer master tested after (or never before) its use | Multiplayer.act missing or its class not registered (stripped installs, our DLL rebuild in progress). Note tha... |
| [GB-15](#gb-15) | sh3.exe net pages | Unchecked control lookups and list models in the pages of this pass (menu-ini mods) | a menu_1024_768.ini (mods or other layouts) that lacks one of these ids. The stock ini has them. |
| [SH3B-11](#sh3b-11) | sh3.exe pages F-Z | Patrol report crashes on an equipment path without '/' | `m_e0[0]` is the conning-tower emblem file. The game only ever writes it as `"data/emblems/subemblems/flotilla... |
| [SH3B-17](#sh3b-17) | sh3.exe pages F-Z | Museum ShowUnit dereferences unchecked platform and template unit | a library/roster unit whose platform is not found, or a replaced data/Museum/Museum.mis without one of the two... |
| [SH3B-34](#sh3b-34) | sh3.exe pages F-Z | ScanEmblems: NULL strrchr on the flotilla emblem path, ext[5] overflow, no flotilla emblem with an empty folder | Flotilla.cfg `Emblem%d` without '/' or without '.' (all stock entries are "data/Emblems/SubEmblems/Flotillas/<... |
| [SH3B-45](#sh3b-45) | sh3.exe pages F-Z | Net sync page: unchecked player list and network unit index | a chat message processed while the session's local object is already gone (teardown), or a peer announcing a u... |
| [SH3B-47](#sh3b-47) | sh3.exe pages F-Z | Crew bar text builder: unaccounted strcats and strlen of a possibly NULL string | the only caller (line 830) passes `lines = 4`, so at most four groups (each `m_count >= 1`) are formatted, and... |
| [SH3B-48](#sh3b-48) | sh3.exe pages F-Z | Interior screens: strcpy into the finder object before its NULL test; command name not checked | "Focusable3DObj" is a class registered by the engine, so Create does not fail in a normal install (the NULL-be... |
| [SH3B-50](#sh3b-50) | sh3.exe pages F-Z | Single mission page: unit entry used without a NULL test | a single mission (user-made or from a mod) whose unit list for the player has no selectable entry, while the u... |
| [SH3B-52](#sh3b-52) | sh3.exe pages F-Z | Menu strings used with strcpy/strlen without NULL handling | a menu text file with fewer entries than the ids used (truncated, or an old translation for a newer data set),... |
| [GD-06](#gd-06) | camera behaviours / map / GameService | CReportCamera::Message strcmp's a NULL EscapeEventName on any follow-path event | a ReportCamera without EscapeEventName on an object whose FollowPath fires a waypoint event. ReportCamera is n... |
| [GD-10](#gd-10) | camera behaviours / map / GameService | SphericalMove::Action's guard dereferences a NULL parent | a SphericalMove on a camera object without a parent. In stock Cameras.dat the SphericalMove cameras are childr... |
| [GD-16](#gd-16) | camera behaviours / map / GameService | FreeMove: jump-to-object reads the reference object's geometry unchecked and keeps it as a raw pointer | the stock sender of 0xCE48E007 is CUnitPicker::Pick (Menu/UnitPicker.cpp:345: the clicked unit's object `m_4->... |
| [GD-19](#gd-19) | camera behaviours / map / GameService | Map materials are used without NULL tests (missing Maps.cfg entries or unloadable TGAs crash the map) | a modded data/menu/cfg/Maps.cfg missing Mat3/Mat5/Mat6, or a TGA that fails to load (missing or unsupported fo... |
| [SH3A-07](#sh3a-07) | sh3.exe core / careers | Career history page crashes on an emblem path without '/' or shorter than 4 characters | the game itself always writes `data/emblems/subemblems[/flotillas]/<name>.tga` (PageUboat.cpp:1380/1382) or "N... |
| [SH3A-14](#sh3a-14) | sh3.exe core / careers | Crew figure placement dereferences missing objects (NULL model, missing dummy) | crew / figure mods: a body model without DMY_Binocular01/02 (stock Body01.dat has DMY_Binocular01, body2.dat D... |
| [SH3A-15](#sh3a-15) | sh3.exe core / careers | CGame::Action calls the multiplayer session without a NULL test every frame | Multiplayer.act missing / failing to load, or skipped with `[General] SkipActs` in the community-patch build (... |
| [SH3A-16](#sh3a-16) | sh3.exe core / careers | WM_CLOSE before CGame exists dereferences g_pGame (NULL) | Alt+F4 (or a close from the taskbar) queued during Init3DEngine / right after the intro, dispatched by that fi... |
| [SH3A-60](#sh3a-60) | sh3.exe core / careers | Unchecked lookups in the barracks page | a player boat model without the damage controller 0x2e7a6593 (custom boats), a menu set without page 0x6200000... |
| [GE-03](#ge-03) | Kernel render / math / sound | SdPlaylist::Enable / Select index m_ppSounds without testing it (reached every frame from SdSubCtl) | an interior model whose DepthCranks playlist has no files (mods), at the first environment change outside the ... |
| [GE-11](#ge-11) | Kernel render / math / sound | MenuSound dereferences a failed CreateSoundSource | Sound.act not loaded (missing file, or skipped through the community-patch SkipActs option) while SH3Sound.act... |
| [GE-13](#ge-13) | Kernel render / math / sound | SdAmbient's local rain test uses the player unit without a NULL test | camera above water (g_nAmbientEnv == 1), the sky's rain flag (+0x404) set, and no player unit at CGameSim+0x7F... |
| [GE-20](#ge-20) | Kernel render / math / sound | vertex/pixel shader Load dereferences the error buffer that D3DXAssembleShader may not create | every shader is a string compiled into the DLLs (ShipWakeRender, SunHalo, Terrain, WaterObject, FastParticleGe... |
| [KRN-02](#krn-02) | Kernel / FileManager / Utils / sound / our code | texture-data chunk tests `pendingTex` instead of `*pendingTex` after NewTexture | TexFormat 12 is not a compressed (DXT) format as the audit says: TEXMGR_dx.CPP:159 and MakeActive (`(texFormat... |
| [KRN-06](#krn-06) | Kernel / FileManager / Utils / sound / our code | Answer case 10 sub-object controllers: Create() result used unchecked | a plugin (.act/.dll) runtime class of a sub-object category whose CreateInstance returns 0. CreateInstance imp... |
| [KRN-07](#krn-07) | Kernel / FileManager / Utils / sound / our code | unchecked D3D resource creation (render targets, screen copies, draw-list buffers) | E_OUTOFMEMORY / D3DERR_OUTOFVIDEOMEMORY / INVALIDCALL on creation: VRAM exhaustion (high-resolution texture mo... |
| [KRN-10](#krn-10) | Kernel / FileManager / Utils / sound / our code | EngAlloc crashes on allocation failure and returns NULL for size 0 | out of memory / address-space exhaustion in a long session (32-bit process, large texture mods); size 0 from d... |
| [KRN-12](#krn-12) | Kernel / FileManager / Utils / sound / our code | geometry stripped to its draw list keeps numFaces with faceIndices/faces = NULL | the only caller is SH3Collisions RestrictMovement::Push (RestrictMovement.cpp:121), on `m_pModel->geometry`, t... |
| [KRN-21](#krn-21) | Kernel / FileManager / Utils / sound / our code | DeleteSection leaves a nameless node in the list; FindSection's successor shortcut runs strcmp(NULL) | DeleteSection("X"), then a lookup that makes the section just before the dead node the current one, then a loo... |
| [KRN-32](#krn-32) | Kernel / FileManager / Utils / sound / our code | utl::CString(const char *) with NULL calls strcpy(buf, NULL) | any caller constructing a utl::CString from a NULL char pointer (e.g. a missing ini value or a GetString looku... |
| [KRN-42](#krn-42) | Kernel / FileManager / Utils / sound / our code | CPlaylist calls through track slots that can be 0, -1, or without a loaded sound | (1) mode 1, or OOM; (2) mode 2 with no audio device / sound disabled; (3) mode 2 with an unreadable or unsuppo... |
| [KRN-50](#krn-50) | Kernel / FileManager / Utils / sound / our code | LipsSync drops morph set 0 when it has fewer than 2 neutral targets but keeps m_pCurrent; Play then dereferences NULL | a head whose "SpeechNormal" (set 0) morph controller has fewer than 2 neutral targets (m_nNeutral = m_nTargets... |
| [K-SetRenderTarget](#k-setrendertarget) | Kernel (K1-K7 review) | sCamera::SetRenderTarget dereferences `t->data` before the null test | callers pass material texture slots that can be NULL: scene.cpp:995 `RenderReflection(m_water.geometry->materi... |
| [K-ComputeNormals](#k-computenormals) | Kernel (K1-K7 review) | sGeometry::ComputeNormals writes `normals` without the memset's null test | a geometry with numVertices > 0, faces, and `normals == NULL` and a call with vertexNormals = true. Every load... |
| [A2-EXE-04](#a2-exe-04) | sh3.exe / patrol results page | The results page faulted on a mission objective without a name | mod / custom mission data: an objective without an `ObjName` key reaches the final page in state 0 or 1 |
| [A2-EXE-08](#a2-exe-08) | Mission / on-screen messages | A game message with a missing menu string still faulted, and `%%` was shown doubled | a shortened `*_menu.txt` (string id past the table); or a message string containing `%%` |
| [A2-EXE-15](#a2-exe-15) | sh3.exe / TDC page | The TDC page's null guard came after the first use of the pointer | no targeting helper or TDC object while the TDC page is active |
| [A2-EXE-17](#a2-exe-17) | sh3.exe / multiplayer session page | Unguarded pointers left in the multiplayer session page (Start button, chat list) | the session page without a net state, local player, sync object or chat list (the GB-04 / GB-15 conditions) |
| [A2-B-06](#a2-b-06) | sh3.exe / port docking, snorkel refit | Two string compares added by category B fixes had no test for a missing menu string | a mod's Flotilla.cfg naming a base without a menu string (FixFlotillaBaseDocking=1), or a menu file without string 1262 |
| [A2-CPK-02](#a2-cpk-02) | Kernel / textures | A texture whose creation failed stays marked as a render target; the next update calls through NULL | a texture the game updates (a screen copy, a dynamic texture) fails to be created: out of video memory, or the frames after a failed device reset |
| [A2-CPK-03](#a2-cpk-03) | StateMachineCtl | PlayAnim calls through the state machine class that MIS-47 set to NULL | a state machine class is deleted while one of its instances still gets a PlayAnim action (teardown order) |
| [A2-CPK-16](#a2-cpk-16) | Kernel / Particles | Three unchecked results in the fallback code of earlier fixes | a second failure in a row: a failed allocation or vertex-buffer lock right after the failure the fallback is for |

<a id="col-01"></a>
### COL-01: A received ammunition-damage message crashes when the shooter is gone or the ship has no zones or body

- **Verdict:** confirmed
- **Cause:** SH3Collisions/ColisionableObject.cpp:1076-1081, HandleMessage case 0x50: `s_NetHit.m_pSource = m_pBody->FindShooter(msg->m_nShooter); if (!s_NetHit.m_pSource) s_NetHit.m_pAmmo = 0;` and the AmmoDamageInfo lookup can also return 0; ApplyDamage (:919) then runs `ammo->Randomize()` unconditionally, which writes m_fEF/m_fFactor through NULL. In addition `((CZonesCtrl *)m_pZones)->FindNearest(...)` (:1065) is called with no test of m_pZones; FindNearest with obj == 0 reads `this->m_n30` (NULL+0x30), and with m_n30 == 0 it does `VectorInverseTransform(lp, obj->world, ...)` on NULL. `m_pBody->FindShooter` has no test of m_pBody (Start only logs "no hydro controller", :519-521).
- **Trigger:** multiplayer only (0x50 is the replicated ammo hit). The shooter's projectile is often already gone on the receiving machine (it exploded locally before the packet arrived), so FindShooter == 0 is a realistic case on lagged connections; a ship without zones or hydro needs odd/mod data. Likely in MP, impossible in SP.
- **Effect:** CTD of the receiving machine (write to NULL+offset in Randomize, or read at NULL+0x30).
- **Fix:** in case 0x50, if m_pBody == 0 skip the message; if the shooter or its AmmoDamageInfo is missing, replay with a default AmmoDamageInfo (or drop the hit); test m_pZones before FindNearest and treat it as "no zone" (the existing `obj = 0` path). Normal-play hits (shooter present) are unchanged.
- **Test:** emucheck harness on HandleMessage (0x100041e0) with a crafted CAmmoDamageMessage and a body stub whose FindShooter returns 0: original faults in Randomize, fixed returns true; native unit test of the same.
- **Notes:** dropping the hit vs. replaying it with a default ammo is a design choice: dropping loses damage the sender already applied locally (a desync that already exists when the shooter is gone). Recommend a default info so both sides still damage; it only applies on the path that crashes today. Related: COL-02 (same Randomize on NULL).

<a id="col-02"></a>
### COL-02: SH3ColManager::Explode can pass a null AmmoDamageInfo or a null shooter into ApplyDamage

- **Verdict:** confirmed (mods only; stock callers are safe), plus one extra null-deref
- **Cause:** SH3ColManager.cpp:1061-1113. `info` stays 0 when the ammo is a sim projectile (0x3689B344) whose object has no AmmoDamageInfo (0x368B14FE), or is of neither class (`goto noinfo`); both `target->ApplyDamage(info, ...)` and the area loop then reach `ammo->Randomize()` on NULL. When the ammo is a plain AmmoDamageInfo (expl == 0) whose m_n34 != 1, ApplyDamage keeps `net == true` and does `expl->m_pCrew` / `expl->GetNetID()` on NULL. Extra: in the area loop `float rr = radius + obj->geometry->radius;` runs before the `if (!obj->geometry) continue;` test when a direct target exists.
- **Trigger:** stock callers: Shell/DepthCharge/Torpedo pass the sim projectile (stock ammo .sim files carry an AmmoDamageInfo); CExplossive (class 0x5AAF21C3, derived from sAmmoDamageInfo, m_n34 = 1) and DamageEffects' cargo s_Info (m_n34 = 1, DamageEffects.cpp:338) take the "plain AmmoDamageInfo" branch but have m_n34 == 1, so net is false. So only a modded projectile without AmmoDamageInfo, or another DLL calling Explode with a bare AmmoDamageInfo with m_n34 != 1, reaches it. The geometry case needs a ColisionableObject on a geometry-less object (unlikely).
- **Effect:** CTD at the moment of the explosion.
- **Fix:** at the top of ApplyDamage `if (!ammo) return 0;`; in the net block test `expl` (`if (net && expl)`); in Explode move the `!obj->geometry` test above the radius use. No change when info and expl exist.
- **Test:** native unit test / emucheck on Explode (0x1000d2a0) with a projectile stub lacking AmmoDamageInfo, and on ApplyDamage with expl = 0, m_n34 = 0.
- **Notes:** the local name EXPLOSSIVE_CLASSID (0x3689B344) in SH3ColManager.cpp is wrong (it is the sim ammo class; the real CExplossive is 0x5AAF21C3, Explossive.cpp:10). CExplossive therefore enters via the AMMOINFO branch, which is why its own blast never crashes.

<a id="col-19"></a>
### COL-19: Explossive::Explode can call RemoveObject on a static object without a grid

- **Verdict:** confirmed (rare)
- **Cause:** Explossive.cpp:193-195: `(*(CCellGrid **)((char *)so + 0x4C))->RemoveObject(obj)` with `so` the first StaticObject controller found for obj; m_pGrid (+0x4C) is 0 until that controller's first Action (StaticObject.cpp:611-620, BuildGrid). RemoveObject (:245) tests obj but not `this`, and GetRange/m_nWidth read through NULL. Explode also reads `obj->parent->world.t` (:150) before its `if (obj->parent)` test.
- **Trigger:** an explosive part of a static object hit before the static object has run its first Action (spawn-time explosion, the first frame of a mission); a StaticObject not under the game root deletes itself and is then not found at all. Rare.
- **Effect:** CTD (NULL read).
- **Fix:** `if (so && grid) grid->RemoveObject(obj);` (the later BuildGrid does not see the removed child anyway, so nothing is lost); move the parent test before the `obj->parent->world.t` read (skip the push without a parent).
- **Test:** native unit test of CExplossive::Explode with a StaticObject stub whose grid is 0.
- **Notes:** related COL-03 (same function).

<a id="col-21"></a>
### COL-21: SinkingEffects caches the debris count and can walk off the debris list

- **Verdict:** milder than the entry (latent: the template list does not shrink during a mission)
- **Cause:** CSinkingEffects::Action (SinkingEffects.cpp:112-114) counts g_DebrisList once (m_nDebris) on its first tick; later `k = rand * m_nDebris; for (d = g_DebrisList; k > 0 && d; d = d->next) k--;` and then `((TListNodeV *)d)->owner->target` with no test of d (:156-163). Only Debris objects created through the class constructor link themselves (Debris.cpp:146-149); clones (copy constructor :168-176) do not, so the list holds only the library templates.
- **Trigger:** a debris template deleted (library unload/reload) while a ship is still sinking with a cached count. In normal play the templates live as long as the scene library; not found in stock flow.
- **Effect:** (if reached) NULL-deref CTD while a ship sinks.
- **Fix:** test `d` (skip the spawn when NULL), or recount the list when picking. No change while the list is unchanged.
- **Test:** native unit test with a list shortened after the first tick.
- **Notes:** none.

<a id="col-25"></a>
### COL-25: VisualDamage::OnHit before the first Action dereferences a null decal

- **Verdict:** confirmed (rare)
- **Cause:** EnvSim/VisualDamage.cpp: OnHit (0x10012a20) does `sGeometry *dst = m_pDecal->geometry;` (:186) with m_pDecal created only in Action's `if (!m_bLoaded)` block (:436-473). VisualDamageManager::OnEvent (VisualDamageManager.cpp:22-41) calls OnHit for any hit on a target with a VisualDamage controller, without testing that it has run. OnHit also reads `((sObject *)target)->geometry->vertices` without testing the geometry, and uses src->normals / faceIndices / the face planes unchecked.
- **Trigger:** a ship hit before its VisualDamage controller has run once: a unit spawned and hit in the same frame (area explosion at spawn, a collision at spawn), or a controller with running == false. Rare in stock.
- **Effect:** NULL-deref CTD.
- **Fix:** at the top of OnHit `if (!m_bLoaded || !m_pDecal || !target || !((sObject *)target)->geometry) return false;` and return false when src->normals or src->faceIndices is NULL. A hit in that first frame then leaves no scorch decal (it would have crashed).
- **Test:** native unit test of OnHit on a fresh VisualDamage; emucheck on 0x10012a20 with a stub target.
- **Notes:** none.

<a id="col-28"></a>
### COL-28: EnvSim network messages: GetMultiplayerMaster() is unchecked and creates an instance per call; m_pMgr is not initialised (suspicious)

- **Verdict:** milder than the entry (no leak; the null case and the m_pMgr case are not reached by the protocol)
- **Cause:** the three OnReceive (SEnvMgr.cpp:2048, 2064, 2081) call `GetMultiplayerMaster()->GetMode()` without a null test, and GetMultiplayerMaster (SEnvMgr.h:46-53) returns 0 when "Multiplayer.Master" is missing or its message 0xAB0220BA answers 0. There is no leak: MasterClass::CreateInstance returns a function-local static singleton (Multiplayer/Master.cpp:348-352). m_pMgr is set only by SEnvMgr for its own three messages, but those messages register a net ID in their constructor and are posted ID-addressed (`m_To = m_ID`), and MessageNet delivers ID-addressed packets into the registered object (MessageNet/Message.cpp:735-751), so the receiving instance is SEnvMgr's own with m_pMgr set; a type-created copy (kind 0) would have m_pMgr uninitialised, but these messages are not sent that way.
- **Trigger:** these messages arrive only in MP, which needs Multiplayer.act loaded (so the class exists); a 0 from message 0xAB0220BA (no session object) or a type-addressed packet from a non-stock peer.
- **Effect:** (if reached) NULL-deref or wild-pointer CTD on receipt.
- **Fix:** cache the IEnvMPSession pointer and test it (`IEnvMPSession *s = GetMultiplayerMaster(); if (s && s->GetMode() == 3)`); initialise m_pMgr = 0 in the message constructors and return true at once in OnReceive when it is 0. Stock MP behaviour unchanged.
- **Test:** native unit test of OnReceive with GetRuntimeClass returning 0 and with m_pMgr = 0.
- **Notes:** the entry's "creates an instance per call / leak" is wrong (singleton).

<a id="col-50"></a>
### COL-50: BirdCtrl dereferences a NULL followed unit once that unit is deleted

- **Verdict:** confirmed
- **Cause:** BirdCtrl::Action, case 2 (SH3Controllers/BirdCtrl.cpp:479-493): `sObject *u = m_pUnit = (sObject *)m_Target.Get(); if (u) { ... lost = d2 > 25600; } if (m_fModeTime > 150.0f || lost) {...} else VecCopy(m_Goal, u->local.t);`. m_Target is an sAutoPointer, so it reads NULL once the followed unit is deleted; `lost` then stays false and the else branch reads `u->local.t` through NULL.
- **Trigger:** stock (scene.dat has BirdCtrl, Library\Pescarus.dat exists). Mode 2 starts when FindBirdUnit picks a unit within 80 m of the player; the flock follows it for up to 150 s. If that unit is removed from the scene in that window (sunk and removed, or despawned) the next Action faults. Plausible when the player sinks a ship at close range; how often the 150 s window is hit is not measured.
- **Effect:** NULL read: CTD.
- **Fix:** treat a NULL unit as lost: `if (!u || d2 > 25600.0f) lost = true;` (compute d2 only when u). With a live unit nothing changes.
- **Test:** native unit test of the case-2 branch with m_Target cleared; emucheck on Action (0x10002960) with a stub root/player and nMode = 2.
- **Notes:** none.

<a id="col-51"></a>
### COL-51: BirdCtrl origin-shift message dereferences the 10 bird pointers unchecked

- **Verdict:** confirmed
- **Cause:** BirdCtrl::Message (BirdCtrl.cpp:65-80) handles MSG_ORIGIN_SHIFT (0x4A342CBD) with `sObject *o = m_pBirdObj[i]; o->local.t[...] -= d[...]` for all 10 birds without a test. Action sets all 10 to 0 when the "Pescarus" template is missing (:385-387), and the constructor (:340-354) never initialises m_pBirdObj, so before the first Action they are heap garbage.
- **Trigger:** the world-origin move: CGameSim::Message case 12 (game/scene.cpp:1388-1402) runs whenever the player passes 20 water tiles from the origin and sweeps 0x4a342cbd over every object and its sub-objects (cases 3/4). (a) A mod that removes Library\Pescarus.dat (or renames the object): CTD at the first origin shift, i.e. on every longer voyage. (b) A BirdCtrl created in the frame of a shift, before its first Action: wild writes. Stock data has Pescarus, so (a) is mod-only and (b) is rare.
- **Effect:** NULL-deref CTD (a), or writes through garbage pointers (b).
- **Fix:** zero m_pBirdObj[] in the constructor (and copy constructor, see COL-52) and skip NULL entries in Message. Valid birds are shifted as now.
- **Test:** native unit test: Message(0x4A342CBD) on a fresh BirdCtrl and on one whose Pescarus lookup failed.
- **Notes:** whether the render-controller list is reached by SweepSubObjects is assumed from the entry (the particle generators handle the same message); the NULL case (a) needs it too, so check once with a breakpoint-free emucheck of the sweep if in doubt.

<a id="col-53"></a>
### COL-53: BirdCtrl uses the player unit and its contact list without NULL tests

- **Verdict:** confirmed (rare state)
- **Cause:** BIRD_PLAYER() is `FLD(sObject *, g_pBirdRoot, 0x7F8)` (BirdCtrl.cpp:47), used without a test in Action (e.g. `BIRD_PLAYER()->local.t` in modes 0-2 and the !m_bGroup branch), FindBirdGroup (:262-282, also `FLD(BirdUnitGrid *, g_pBirdRoot, 0x79C)` unchecked) and FindBirdUnit/UpdateFlock (`BIRD_PLAYER()->controllers->FindBypID(pid, 3)` then `((BirdUnitList *)l)->First()` with l unchecked).
- **Trigger:** the flock controller running while the game root has no player unit, or the player unit lacks the 0x2DD7AA04 controller: a scene loaded without a player (museum/editor-like scenes), the frames between the player's removal and the end of the mission. Stock: no crash is known there, so these states are probably not reached with stock flow; mods that load scene.dat in other contexts could reach it.
- **Effect:** NULL-deref CTD (a NULL virtual call for the list).
- **Fix:** at the top of the active part of Action, and in FindBirdGroup/FindBirdUnit/UpdateFlock, return (flock inactive / nothing found) when BIRD_PLAYER() or the list or the grid is NULL. No change while a player exists.
- **Test:** native unit test with g_pBirdRoot + 0x7F8 = 0.
- **Notes:** none.

<a id="col-54"></a>
### COL-54: AnimationControl::FindAnim dereferences the lookup result before testing it; ExtAnimCtl reaches it with an unknown AnimName

- **Verdict:** confirmed
- **Cause:** anim/Anim.cpp:194-207: `Animation *a = (Animation *)m_pAnims->FindByName(animName); if (playing) *playing = a->m_pNodes != NULL; if (a && !a->m_pNodes) return NULL;`, the NULL test comes after the dereference. ExtAnimCtl::Action (anim/ExtAnim.cpp:91-95) calls `Play(m_pszAnimName, 2, 1)`, which returns 0 without creating an Animation when no AnimationObject has that name (Anim.cpp:76-77), then `FindAnim(m_pszAnimName, &playing)` with a non-NULL `playing`.
- **Trigger:** any ExtAnimCtl whose AnimName has no matching AnimationObject in the loaded data (mod typo, a gun model whose clip was removed). Stock gun/instrument data is consistent (no known crash). Mod: likely for broken packs.
- **Effect:** NULL read in FindAnim: CTD on the controller's first Action (when the model appears).
- **Fix:** `if (playing) *playing = a && a->m_pNodes != NULL;`; ExtAnimCtl's existing `if (!m_pAnim) Stop();` then handles it. Found animations behave as now.
- **Test:** native unit test of FindAnim with an unknown name and a non-NULL `playing`; emucheck on 0x10001140.
- **Notes:** the original comment at Anim.cpp:192 documents the order; the fix keeps the `*playing = true` default for the animName == NULL case.

<a id="col-55"></a>
### COL-55: AnimationControl::Play links a controller into a NULL geometry's list (and moves the template)

- **Verdict:** confirmed (data-dependent)
- **Cause:** Play (Anim.cpp:120-134): `case 5: if (o->geometry) { c = Clone(); ... } break;` (same for 6) leaves `c` as the template controller when the node has no geometry and continues to the node creation: `dst = o->geometry` (NULL), `n->m_pTarget = dst; n->m_pCtl = c; c->Link(&dst->controllers);` writes through NULL + offset; Link would also unlink the template from the AnimationObject's own controller list.
- **Trigger:** an animation clip with a vertex (type 5) or texture-coordinate (type 6) track whose node name matches a sub-object without a mesh (a dummy/helper node) in that model. Stock: not observed; modded crew/animated models: possible.
- **Effect:** NULL write: CTD when the clip is first played.
- **Fix:** `case 5: case 6: if (!o->geometry) continue;` before cloning (the same as an unknown type). Tracks on meshes behave as now.
- **Test:** native unit test of Play with a stub AnimationObject (one type-5 record) and a target node without geometry.
- **Notes:** none.

<a id="col-64"></a>
### COL-64: CRadarView::Init / Update / NextRange without ranges or profile

- **Verdict:** confirmed (mods only)
- **Cause:** Init always ends with `Update(1.0f, 5.0f)` (RadarView.cpp:298). Update (:217-236) reads `m_pRanges[m_nRange].Step` and `.Min` with m_pRanges NULL when the "Ranges" list is empty, and its loop `for (i = 0; i <= m_nProfile; i++) m_pProfile[i] = ...` writes `m_pProfile[0]` even when m_nProfile < 1 left m_pProfile NULL (Border >= TexDim / 2). NextRange(false) with 0 ranges sets m_nRange = -1 and InRange then reads m_pRanges[-1] (RadarView.h:58-79).
- **Trigger:** a radar screen object (mod) with no Ranges entries, or a Border of at least half the texture size. Stock: TexDim 256, Border 10, ranges present.
- **Effect:** NULL read/write: CTD at the screen's first Action.
- **Fix:** in Update return when `!m_pRanges || !m_nRanges || !m_pProfile`; in NextRange do nothing when m_nRanges == 0; InRange returns 0 without ranges. Valid screens are unchanged.
- **Test:** native unit test of Init/Update with m_nRanges = 0 and with Border = 128.
- **Notes:** none.

<a id="col-68"></a>
### COL-68: Particle generators end without parent / owner checks

- **Verdict:** milder than the entry (latent: no creator with owner 0 and no root-level generator found)
- **Cause:** ParticleGenerator::Action (Particles/ParticleGenerator.cpp:408) calls `m_pOwner->Message(0xc, 0, 0)` every frame with m_pOwner = CreateInstance's id0 (:229), unchecked; at the end of life (:474-480) `obj->parent->RemoveChild(obj, true, true)` has no parent test, and the NoDeleteChildren loop passes `obj->parent` to ChangeParent. FastParticleGenerator has the same at :622 (Action), :733 (end of life) and :864 (BeforeRender: `m_pOwner->Message(0xc, 0, 0)`).
- **Trigger:** a generator created with id0 = 0 or attached to a parentless object. Stock generators come from data loaded under the game root (id0 = the root) and live under sectors/units; the only code reference outside Particles (EnvSim/SEnvMgr.cpp:2419) just looks up the class. Only third-party plugin code could reach it.
- **Effect:** (if reached) NULL virtual call, CTD on the first frame or at the end of life.
- **Fix:** treat a NULL m_pOwner as "not hidden" (`m_pOwner && m_pOwner->Message(...)`), and at the end of life delete a parentless generator through the deferred flag (`obj->_unk_0xae |= 0x18`, what RemoveChild(later) sets) instead of dereferencing obj->parent. No change for parented generators.
- **Test:** native unit test with m_pOwner = 0 and a parentless target.
- **Notes:** none.

<a id="col-73"></a>
### COL-73: MeshAnimation assumes a cloned geometry with normals

- **Verdict:** milder than the entry (an original, non-cloned geometry is safe)
- **Cause:** MeshAnimation::Action (SH3Controllers/MeshAnimation.cpp:59-63) copies `g->source->faces / vertices / normals` when `!(g->sharedFlags & 1)`. The entry assumed that a non-cloned geometry takes this path with source == NULL, but a geometry built by the constructor has `sharedFlags = 3` (Kernel/Object.cpp:40), so it skips the block; only the sGeometry copy constructor clears the flag (bit 0 stays 0 unless the source has a vertex controller, :56-62), and a copy always has a source. What remains is a clone whose source has no normals (or no faces): `memcpy(..., g->source->normals, n * 12)` from NULL, and ComputeNormals' memset on NULL normals.
- **Trigger:** a MeshAnimation on a clone of a geometry without normals. Loaded meshes get normals at load (Load.cpp:782 ComputeNormals), so only a code-built geometry (LocalGeometry) could; no stock case.
- **Effect:** (if reached) NULL read, CTD on the first frame.
- **Fix:** skip the private copy (and return) when g->source is NULL or g->source->normals / faces is NULL; in ComputeNormals return when geo->normals is NULL. No change for normal meshes.
- **Test:** native unit test with a cloned LocalGeometry without normals.
- **Notes:** low priority.

<a id="col-74"></a>
### COL-74: Caustics loads caustics.tga with no checks (plugin start-up)

- **Verdict:** confirmed (damaged or modded file only; stock data/Misc/caustics.tga is a 512x256 8-bit grey TGA, the expected format)
- **Cause:** CausticsClass::CausticsClass (SH3Controllers/Caustics.cpp:36-52), a static constructor that runs when SH3Controllers.act is loaded: `fopen("data/misc/caustics.tga")`, `ftell` and `fread` unchecked; `gliGenericImage *img = gliReadTGA(m_pData)` returns 0 for any unsupported type/depth (Kernel/tga.cpp:110-145), and the code then reads `FLD(int, img, 4) * FLD(int, img, 0)` and `FLD(void *, img, 0x14)` through NULL; a 0-byte file makes `new char[0]` return NULL (EngAlloc(0)) and gliReadTGA reads the header from NULL; gliReadTGA itself has no size bound. The texture animation (Caustics::Action, :145) then reads 64x64 tiles at offsets up to (448, 192) with a 512-byte pitch from m_pData whatever the image size was, and only width*height bytes are copied even for 24/32-bit images.
- **Trigger:** a replaced caustics.tga that is not 8-bit grey/colour-mapped, smaller than 512x256, truncated or empty. Also a working directory that is not the game folder makes fopen fail (then caustics are simply off: no crash).
- **Effect:** CTD while the plugin DLL initialises (game start), or out-of-bounds reads during underwater rendering.
- **Fix:** test fread's result, test img (free m_pData and leave it NULL), and accept the image only when it is 8 bits per pixel and at least 512x256; otherwise leave m_pData NULL (Action already skips when m_pData is NULL). The stock file passes the test.
- **Test:** native unit test of the constructor logic with crafted TGA buffers (type 2 24-bit, 64x64, 0 bytes).
- **Notes:** none.

<a id="col-75"></a>
### COL-75: Flag uses the shared flag geometry without a NULL test

- **Verdict:** confirmed (rare) for the NULL part; the "second flag model frozen" part should be B
- **Cause:** Flag::Action (SH3Controllers/Flag.cpp:20-97) sets g_pFlagGeom only inside `if (!g->_unk_0xa0)` (the first flag whose geometry has no draw list) by linking the root geometry into the `g_pFlagGeom` list head (`root->Link((sAutoList **)&g_pFlagGeom)`), then calls `g_pFlagGeom->Action(dt)` unconditionally. When that root geometry is freed its sAutoList unlink sets the head to its next (NULL), and a flag whose geometry already has a draw list (created by an earlier flag over the same source) never re-enters the block: NULL virtual call. Only one root is ever stored, so flags over a second, different root geometry are never animated.
- **Trigger:** flags after the root flag geometry was freed while other flags with built draw lists survive, or the first flag to run already having a draw list (shared models), e.g. around mission unload/reload order changes. Not observed in stock play.
- **Effect:** NULL-deref CTD; second flag model frozen (visible, original behaviour). - Fix (A part): `if (g_pFlagGeom && g_nFlagFrame != sObject::sFrame)`, and re-register the root when g_pFlagGeom is NULL (move the `if (!g_pFlagGeom)` root registration out of the draw-list block). Animating more than one flag model is a visible change and belongs to a B entry.
- **Test:** native unit test with g_pFlagGeom = 0 and a geometry with a draw list.
- **Notes:** the missing refcount++ on the private LocalGeometry (SynchroMesh does it) was not shown to cause a double free (DeleteMe deletes at <= 0 either way); left out.

<a id="col-77"></a>
### COL-77: WaterInteraction: NULL parent paths and an inconsistent crossing height

- **Verdict:** confirmed (the NULL part is latent); the Depth part should be B (as the entry says)
- **Cause:** WaterInteraction::Action (SH3Controllers/WaterInteraction.cpp:33-66): `obj->parent->world.flag` / `obj->parent->world.m` (:41-43) and `obj->parent->RemoveChild` (:63) have no parent test; with WorldLink, `while (m_bWorldLink && p->parent && !p->parent->IsKindOf(9)) p = p->parent; o->ChangeParent(p->parent, false);` leaves the clone parentless when no ancestor is a sector, and `VectorInverseTransform(o->local.t, o->parent->world, ...)` dereferences NULL; the Clone() result `o` is not tested. Separately, y is `world height - m_fDepth` on the recompute path but the plain world height on the other path, so `y * m_fLastY < 0` can flip without a real crossing when Depth != 0.
- **Trigger:** NULL part: shells, depth charges or debris with WaterInteraction outside a sector hierarchy or detached from their parent; in stock play these objects live under sectors, so not observed. Depth part: an object with Depth != 0 that alternates between moved and unmoved frames.
- **Effect:** NULL-deref CTD (latent); spurious splash clones and early self-deletion (visible, B). - Fix (A part): return when obj->parent is NULL; when no sector ancestor exists use the object's own parent for the clone (or skip the clone); skip when Clone() returns NULL. The Depth consistency fix goes to a B entry with a switch.
- **Test:** native unit test with a parentless target and with WorldLink and no kind-9 ancestor.
- **Notes:** the GWX "depth-charge self-destruction CTD" link stays unproven; nothing here is reached in stock hierarchies.

<a id="col-78"></a>
### COL-78: WaterReflection frustum walk and stage-2 texture reset

- **Verdict:** confirmed (latent) for the walk; the texture part should be B (as the entry says)
- **Cause:** WaterReflection::Action (SH3Controllers/WaterReflection.cpp:68-70): `for (sObject **p = &obj->parent; !(*p)->IsKindOf(9); p = &obj->parent) obj = *p;` dereferences NULL when no ancestor is of kind 9. AfterRender (:80-89) clears `textures[2]` and `_unk_0xa7` on every material of the object after a reflection pass, also removing a stage-2 texture another controller installed (ClipPlane).
- **Trigger:** walk: a reflected object (FrustumTest set) outside a sector hierarchy; stock reflected objects are under sectors. Texture: an object with both ClipPlane and WaterReflection (visible effect, B).
- **Effect:** NULL-deref CTD (latent); lost clipping (visible). - Fix (A part): stop the walk at NULL (`while (*p && !(*p)->IsKindOf(9))`) and treat "no sector" as visible. The texture restore is B.
- **Test:** native unit test of the walk with a parentless object.
- **Notes:** none.

<a id="col-79"></a>
### COL-79: Various controllers dereference creation ids / parents / owners unchecked

- **Verdict:** confirmed (latent: all need detached hierarchies, id0 = 0 or script arguments missing)
- **Cause:** spot-checked: AimCannon (:41, :56-58 `obj->parent->world` unchecked), GenHeightControl (GenControl.cpp:91 `obj->parent->parent->world`), CityLights (`FLD(sObject *, m_pOwner, 0x30)->HFindByID(...)` :42 with m_pOwner unchecked, and `m_fScale = 255.0f / (m_fNight - m_fDay)` :46: inf/NaN alpha for equal values), WatchMan init walk (WatchMan.cpp:327-330 `o = o->parent; if (o->IsKindOf(9))` without a NULL test), InteriorSMProxy HullIntegrity (`s_pDamageState->m_pHull->m_fCurrent / ...->m_fMax`: m_pHull NULL when the boat has no collision object, m_fMax 0 gives inf/NaN, the compare then is false) and PlayLightEffect (`if (*args)` with args possibly NULL, while the other actions test args). The other listed sites (EffectChoices, MoveCannon, FollowParent, InteriorLight, VisibleUnderWater, ClipPlane) follow the same pattern per the entry.
- **Trigger:** the controller's object detached from its hierarchy (parent deleted, ChangeParent(NULL)), creation by code with id0 = 0, a script action without arguments, CityLights with NightIntensity == DayIntensity (mods). Stock: no known case.
- **Effect:** NULL-deref CTD; NaN alpha for CityLights.
- **Fix:** early returns on NULL at each site; CityLights: if Night == Day use a step (alpha 255 when L >= Day). Normal hierarchies unchanged.
- **Test:** native unit tests per controller with a parentless target / id0 = 0 / NULL args.
- **Notes:** a batch fix; low priority individually.

<a id="col-96"></a>
### COL-96: ExtAnim name handling and links

- **Verdict:** confirmed for the NULL tests and the dangling links; the zero-range part should be B
- **Cause:** MngExtAnim::Message EXTANIM_SWEEP (anim/ExtAnim.cpp:313) does `strcmp(m_ppNames[i], ctl->m_pszAnimName)` with either pointer possibly NULL (CAllocStrProp leaves NULL for an empty value); the copy constructor (:171-189) does `strlen(other.m_ppNames[i])` on a NULL entry; MngExtAnim::SetValue (:340-356) divides by `m_fMax - m_fMin` with no empty-range default (ExtAnimCtl has `if (m_fMin == m_fMax) m_fMax = m_fMin + 10.0f;`), giving NaN for every linked controller (ExtAnimCtl::SetValue's clamps do not catch NaN); ExtAnimLink (ExtAnim.h:81-85) holds raw ExtAnimCtl pointers, so a deleted ExtAnimCtl is still called by SetValue.
- **Trigger:** incomplete MngExtAnim/ExtAnimCtl data (mods); MinValue == MaxValue on a MngExtAnim; deletion of a part carrying an ExtAnimCtl while its MngExtAnim lives (a destroyed gun part removed as debris while the mount survives: plausible with the stock Damage_* gun libraries, not verified).
- **Effect:** NULL-deref CTD at the first sweep or when cloning; frozen/NaN instrument or gun animation for an empty range; use-after-free (CTD) for a deleted linked controller. - Fix (A part): test both names in the sweep and the copy constructor (copy NULL as NULL); hold the linked controllers through sAutoPointers (or have ~ExtAnimCtl unregister) and skip dead links in SetValue. The empty-range default changes what the player sees for such data and belongs in B.
- **Test:** native unit tests: sweep with a NULL AnimName; copy with a NULL list entry; SetValue after deleting a linked ExtAnimCtl (debug heap).
- **Notes:** the dangling-link case may be the most relevant one in stock; worth an in-game check with a gun destroyed by gunfire.

<a id="mis-04"></a>
### MIS-04: Air group referencing an aircraft class not in the library: CTD at start-up

- **Verdict:** confirmed
- **Cause:** CAirGroup::Load (Equipment.cpp:300-310) keeps a squadron whose `FindPlatformByName(m_szClass)` returned 0 (it only calls WriteMessage) and then computes `m_fMaxRadius = __max(m_fMaxRadius, m_squadrons[i]->m_pPlatform->m_fMaxRadius)` for every squadron, dereferencing the null m_pPlatform.
- **Trigger:** a ship/land .cfg with `[AirGroup n] SquadronkClass=` naming an aircraft ClassName that is not in Data\Air (missing or misspelled mod folder). Air is loaded first (Platforms.cpp:912), so the stock order is fine; stock classes all resolve. Plausible with half-installed mods.
- **Effect:** null read = CTD while the platform library loads, before the main menu.
- **Fix:** in the radius loop, `if (m_squadrons[i]->m_pPlatform) ...`. The later users (UpdateAirStrikes / CreateAirStrike in MisFight.cpp, which read the squadron's platform/def) also need `if (!sq->m_pPlatform) continue;`, otherwise the CTD only moves to the first air session.
- **Test:** emucheck on CAirGroup::Load with a crafted CIniFile naming an unknown class; native unit test.
- **Notes:** the message buffer `char msg[256]` is filled with `sprintf(..., cls)`, an overflow for a class name > ~190 characters (same family as MIS-25).

<a id="mis-05"></a>
### MIS-05: Mission start dereferences missing platforms / countries / roster links

- **Verdict:** confirmed
- **Cause:** CMisUnitsConfig::RegisterUsedNames (MisUnitsConfig.cpp:246-285) does `plat = FindPlatform(unit); g_pSim->LoadUnit(unit->m_pszClass, plat->m_pszTexture, ...)` for every unit, group member and classed RndUnit with no null test; for class-less RndUnits it does `country = FindCountryByName(def->m_pszCountry); country->FindClassRosterByType(...)` unchecked, and for each roster class reads `cls->m_pNames->m_pszNames` where m_pNames is CClassRoster+0x1c = the linked CPlatform, which LinkClassesToPlatforms leaves 0 (message only) when no platform has that ClassName. The nation loop (:276-283) and RegisterNationNames (:615, `n = u->m_pNames; n->m_pszCountry`) read the same link for every roster class.
- **Trigger:** a mission/campaign/save naming a class or country the installed data lacks, or a roster .cfg whose ClassName has no Data\<kind>\ platform (mod mismatch, half-uninstalled mod). Stock: every roster ClassName has a platform (100 of 100). This is the realistic "CTD while loading a patrol after changing mods".
- **Effect:** null read = CTD during mission load.
- **Fix:** `if (!plat) continue;`, `if (!country) continue;` and `if (!cls->m_pNames) continue;` in RegisterUsedNames and RegisterNationNames (optionally log the class name). These loops only preload models; skipping a missing one changes nothing for valid data.
- **Test:** emucheck on RegisterUsedNames with a stub mission containing one unit whose class is unknown; in game with a mission file naming a missing class.
- **Notes:** the same missing platform then reaches SetupUnit / CreateUnitObject when the unit spawns, so this fix only moves the problem unless spawning also skips units without a platform. Related MIS-15, MIS-16.

<a id="mis-06"></a>
### MIS-06: Missing string keys in data files give null-pointer CTDs (platforms/rosters/sides)

- **Verdict:** confirmed
- **Cause:** the Load functions store `StrDup(GetPrivateProfileStringPtr(sec, key, 0))`, i.e. 0 for a missing key, and the users do not test it. HashName (SimExternalData.h:59, `while (*s)`) and HashCountryName (Sides.cpp:25) dereference their argument; callers include CPlatform::Load (Platforms.cpp:692 `HashName(m_szClassName)`), FindClassRosterByName / FindCountryByName (UnitsRoster.cpp:285/368 `HashName(name)`), GetCountryDefSide (Sides.cpp:91, called by CMission::UpdateSides with the RndUnit's `m_szOrigin`, Mission.cpp:628). CAir::Load (:791) does `tolower(*s->m_szNodeName)` and `*(long*)s->m_szLinkName`; GetEquipment/GetSensor do `strncmp(e->m_szNodeName, node, 3)`. sNameInfo's ctor tests the wrong pointer: `m_nClassHash = m_szName ? HashName(cls) : 0`.
- **Trigger:** a data file missing a required key: platform cfg without ClassName, .sns entry without NodeName/LinkName, .eqp entry without NodeName, [RndUnit] without Origin, [DestroyedUnit n] without Class/Country. Stock: none (every stock RndUnit has Origin). Mods/hand edits only.
- **Effect:** null read = CTD at platform load (before the menu), at mission start and each in-game midnight (UpdateSides), when a model is equipped, or when loading names.
- **Fix:** make HashName / HashCountryName return 0 for a null pointer and make the lookups treat a null name as "no match" (`if (!name) return 0;`); in CAir::Load, GetEquipment and GetSensor skip entries whose m_szNodeName (or m_szLinkName) is 0; in sNameInfo use `cls ? HashName(cls) : 0`. Valid data never has these nulls, so behaviour is unchanged.
- **Test:** native unit tests of HashName(0) and the lookups; emucheck on CPlatform::Load with an ini lacking ClassName.
- **Notes:** `*(long*)s->m_szLinkName` also reads 4 bytes of a 1-3 byte string (heap over-read, harmless in practice).

<a id="mis-07"></a>
### MIS-07: Missing name keys in mission files: null strcmp in name lookups and kill handlers

- **Verdict:** confirmed
- **Cause:** the FIND_BY_NAME lookups (Mission.cpp:518-540: FindMapZoneByName, FindTriggerByName, FindObjectiveByName, FindEventByName, ...) test only the searched name `n` and then `strcmp(vec[i]->m_szName, n)`, which faults for an element loaded without its name key. FindGroupByName (:469) tests neither side; FindUnitByName's loose-unit loop compares `m_pszName` unchecked. CUnitGroup::UpdateUnitsReferences (Units.cpp:448) does `strcmp(u->m_pszName, m_pszLeaderName)` with a missing CommandUnitName (0). The kill handlers CheckNameTrigger / CheckGroupTrigger / UpdateNamedObjective (MisEvTrigObj.cpp:74/85/342) do `strcmp(ev->m_pszGroup or ev->m_pszName, (const char*)trig->m_nArg)` with m_nArg 0 when the trigger/objective has no ClassName/UnitName.
- **Trigger:** hand-edited or tool-damaged .mis files only (stock missions have all names). Low.
- **Effect:** null read in strcmp = CTD at mission load (UpdateUnitsReferences), at the first logic step (UpdateEventTriggers -> FindTriggerByName) or at the first kill.
- **Fix:** in each lookup skip elements whose name is 0 (`if (name && !strcmp(name, n))`); in UpdateUnitsReferences skip the compare when m_pszLeaderName is 0 (the leader stays 0, see MIS-08); in the kill handlers `if (!trig->m_nArg || !ev->m_pszGroup) return;` (no count, as a non-matching name gives today).
- **Test:** native unit tests of the lookups with a nameless element; crafted .mis in game.
- **Notes:** none.

<a id="mis-08"></a>
### MIS-08: Groups without a leader are dereferenced in many places (load, quick mission, save)

- **Verdict:** confirmed
- **Cause:** CUnitGroup::m_pLeader is 0 when UpdateUnitsReferences finds no unit named CommandUnitName (Units.cpp:443-452) and, at run time, after CMisUnitsConfig::RemoveUnitFromGroup removes the leader from a group that still has units (MisUnits.cpp:328-333: `group->m_pLeader = 0;`, no new leader). These users read it unchecked: FilterByDate case 0x20001001 (SimData.cpp:92 `u->m_nEntryDate`), DoInitialEvolve (MissionEngine.cpp:502 `unit->UpdateRandomWaypoints()`), PickTargetGroup (MissionGenerator.cpp:805 `group->m_pLeader->m_nSide`, :827), CUnitGroup::Save (Units.cpp:387 `m_pLeader->m_pszName`), SaveLayer case 4 (Mission.cpp:1332), CMisUnitsConfig::InstantSave (MisNet.cpp:862/864 `group->m_pLeader->m_dReportTime`, `->m_bPersistent`).
- **Trigger:** (data) a group whose CommandUnitName matches none of its units (mod typo): CTD when a career patrol or quick mission is built or the mission starts. Stock data is consistent. (run time) RemoveUnitFromGroup on the leader is reached from OnUnitRemoved (slot 10), DetachFromGroup (slot 8) and the MP detach message; whether the engine re-elects a leader through SetGroupLeader (slot 9, callers outside sh3.exe) after a convoy leader is removed was not settled, so the "CTD on save after the convoy leader is gone" path stays unconfirmed.
- **Effect:** null read = CTD (load, generator, or InstantSave on game save).
- **Fix:** null tests only: FilterByDate returns false for a leaderless group; DoInitialEvolve and PickTargetGroup skip it; Save/SaveLayer write CommandUnitName only when m_pLeader is set; InstantSave skips the report-time and 3D messages of a leaderless group. Do NOT elect m_units[0] as the new leader as the audit suggests: EvolveGroup does nothing for a leaderless group today, so a new leader would make such a group move again (a gameplay change, category B).
- **Test:** emucheck on FilterByDate / InstantSave with a crafted leaderless group; crafted .mis with a wrong CommandUnitName in game.
- **Notes:** correction to the audit's fix idea (leader election is B). Related MIS-57 (UpdateContact reads the same null leader).

<a id="mis-09"></a>
### MIS-09: Destroyed-names list keeps a null roster and dereferences it when saving

- **Verdict:** milder than the entry
- **Cause:** LoadDestroyedNames (Mission.cpp:100) and CMisUnitsConfig::RegisterKill (MisUnits.cpp:558) store the result of `FindUnitRoster(...)`, which may be 0, in sNameInfo::m_pRoster; CMission::SaveDestroyedNames (Mission.cpp:1226) writes `info->m_pRoster->m_pCountry->m_szName` unchecked. CUsedNamesMap::FillFromMissionWithOrdnance (UnitNames.cpp:305) reads `roster->m_szClassName` for an unknown ordnance class.
- **Trigger:** SaveDestroyedNames runs only from CMission::Save / SaveLayer, i.e. Serialize / SerializeLayer. The only sh3.exe caller is CMissionGenerator::Generate (MissionGenerator.cpp:767), which serialises a fresh mission built from the campaign layers; its destroyed list holds only [DestroyedUnit] sections of those layer files (none in stock). The live mission that RegisterKill fills is never serialised by sh3.exe. FillFromMissionWithOrdnance has no caller in the reconstructed sources (editor export).
- **Effect:** null read = CTD only in the mission editor/tools, or in the quick-mission generator if a mod's campaign layer carries a [DestroyedUnit] with an unknown class/country.
- **Fix:** in SaveDestroyedNames write Country only when `info->m_pRoster` is set (else skip the key); in FillFromMissionWithOrdnance `if (!roster) continue;`.
- **Test:** native unit test of SaveDestroyedNames with a null-roster entry.
- **Notes:** the in-game "CTD on save" reading of the audit does not apply.

<a id="mis-15"></a>
### MIS-15: Air bases whose platform is missing crash the air-strike logic and the quick-mission generator

- **Verdict:** confirmed
- **Cause:** UpdateAirStrikes (MisFight.cpp:172-176), CreateAirStrike (:256-261) and CMissionGenerator::PickTargetGroup (MissionGenerator.cpp:814-817) do `CPlatform* plat = FindPlatform(base);` and immediately `((CLand*)plat)->GetAirGroup(date)` / `((CSea*)plat)->GetAirGroup(date)`, which reads `plat->m_airGroups`, with no null test.
- **Trigger:** an air base (types 400..408 with an air group) or carrier whose class is not in the platform library. In a running mission this is normally masked: the same unit already crashes mission load in RegisterUsedNames (MIS-05), so it becomes reachable once MIS-05 is fixed; the quick-mission generator reaches it directly from the campaign layers. Stock: all classes present.
- **Effect:** null read = CTD at the next air session (every m_nStepsBetweenSessions logic steps) or during quick-mission generation.
- **Fix:** `if (!plat) continue;` in UpdateAirStrikes and PickTargetGroup, `if (!plat) return;` in CreateAirStrike. Also skip squadrons whose platform is 0 (MIS-04: `sq->m_pDef` is read as `def->m_nFrom`, `def->m_fRange` in the squadron loop).
- **Test:** emucheck on CreateAirStrike with a base whose class is unknown.
- **Notes:** must be fixed together with MIS-04 and MIS-05, otherwise fixing those only moves the CTD here.

<a id="mis-16"></a>
### MIS-16: Quick-mission generator: unchecked roster/country lookups

- **Verdict:** confirmed
- **Cause:** AddPlayerSubs (MissionGenerator.cpp:541-550) does `roster = FindUnitRoster(m_szCountry, m_szSubClass); side = GetCountryDefSide(roster->m_pCountry->m_szName, date);` and builds the sub from `roster->m_eType` etc.; AddEscorts (:430-452) passes `FindUnitRoster(unit)` to GetNextAvailableName, which reads `roster->m_nAppearanceDate` at once (UnitNames.cpp:257); IsDefAvailable (:184-190) reads `r->m_nFrom` of a FindUnitRoster result and `c->m_nCount` of a FindCountryByName result, both unchecked.
- **Trigger:** a saved quick-mission setup naming a submarine class/country the installed data lacks, or a campaign layer unit/RndUnit whose class or country has no roster entry (mod mismatch). Stock: consistent. Multiplayer quick-mission generation only.
- **Effect:** null read = CTD when "generate" is pressed.
- **Fix:** in AddPlayerSubs `if (!roster) return false;` and let Generate fail cleanly (it already returns false when no target is found; free the mission, see MIS-23); in AddEscorts skip the copy when the roster is 0 (delete the new CUnit); in IsDefAvailable treat a null roster/country as "not available".
- **Test:** emucheck on IsDefAvailable with an unknown class; in game with a crafted setup.
- **Notes:** CMission::CreateRndGroupInst (Mission.cpp:1113) has the same unchecked `FindUnitRoster(group->m_pLeader)`; GetNextAvailableName itself could test roster instead of each caller.

<a id="mis-26"></a>
### MIS-26: Mission/ MP load messages dereference unresolved network IDs

- **Verdict:** confirmed
- **Cause:** CUnitsReportTimeISMsg::OnReceive (MisNet.cpp:520-534) does `obj = FindSimObject(m_unit); switch (obj->GetTypeID())`; CEventsStateISMsg::OnReceive (:540) writes `ev->m_bActive` / `ev->m_bDone` through `FindSimObject(m_event)`; C3DUnitsDataMsg::OnReceive (:549-556) writes through `obj` and, for a group, through `obj->m_pLeader + 0x34` (null for a leaderless group, MIS-08); CMissLogicSaveMsg::OnReceive/OnSend (:445/487) use `FindObject(id)` unchecked. HandleMessage case 0x74 (:960-962) passes `unit->m_pGroup` without a test, and RemoveUnitFromGroup then reads `group->...`; case 0x75 (ApplyGroupLeader, MisUnits.cpp:181) does `unit->m_pGroup->SetLeader(unit)` without a test. The other HandleMessage cases test their lookup.
- **Trigger:** loading a save whose instant-save stream names an object the reloaded mission does not have (ID allocation differs, a random-group instance already converted, data changed by a mod), or in multiplayer a duplicated/late detach or set-leader message for a unit no longer in a group. Not seen with stock data; reachability of the save case not settled.
- **Effect:** null read/write = CTD while loading the save, or on an MP client.
- **Fix:** `if (!obj) return true;` (consume the message) in each OnReceive; `if (unit && unit->m_pGroup)` in cases 0x74 and 0x75; in C3DUnitsDataMsg's group case test `obj->m_pLeader`.
- **Test:** emucheck on CEventsStateISMsg::OnReceive (0x4c5b50) with an unknown ID (FindSimObject stub returning 0).
- **Notes:** added case 0x75 and the C3DUnitsDataMsg group/leader write to the entry.

<a id="mis-34"></a>
### MIS-34: FindContactInSector reads the own contact before the null tests

- **Verdict:** confirmed
- **Cause:** FindContactInSector (SM_Mission.cpp:59-64) does `sUnitContact* own = g_pOwnContact; int enemy = own->m_side == 1 ? ...` before `if (!g_pContactsMgr) return false;`, and nothing tests `own`. g_pOwnContact is 0 until the first CSubTargeting::Update -> UpdatePlayerContact (MisContacts.cpp:415) and again after ~CContactsManager (:489).
- **Trigger:** the "IsContactTarget" condition (22 uses in the stock watch-officer graphs, e.g. Library/POSW.dat, POSWR.dat, UZO.dat) evaluated while g_pOwnContact is 0: the first simulated frame of a mission before the targeting update, or during teardown. Not observed in stock play (the graphs evidently do not reach it in that window), so likelihood is low but the path exists in stock data.
- **Effect:** null read = CTD.
- **Fix:** at the top, `if (!g_pContactsMgr || !g_pOwnContact) return false;` (the function returns false whenever m_newFlags & 1 is clear, which is the normal state at those moments).
- **Test:** emucheck on FindContactInSector (0x4c9c60) with g_pOwnContact = 0.
- **Notes:** related MIS-67 (same global, other users).

<a id="mis-57"></a>
### MIS-57: UpdateContact dereferences a leaderless group's null m_pLeader

- **Verdict:** confirmed
- **Cause:** CContactsManager::UpdateContact (MisContacts.cpp:390-395): for a unit that belongs to a group (`c->m_kind == CONTACT_SENSOR`, which really means "unit has m_pGroup", see MIS-74) and whose group has no contact yet, it does `SContactUnitData* d = unit->m_pReporter->m_pData;` (CUnit::m_pGroup -> CUnitGroup::m_pLeader) and reads `d->m_pos`, `d->m_fSpeed`, `d->m_nType`, `d->m_nSide` with no null test.
- **Trigger:** a group whose leader is 0 (MIS-08: CommandUnitName not resolving in mod data, or RemoveUnitFromGroup taking the leader out at run time) while one of its remaining members is reported (sensor or radio) before the group itself has a contact. Not seen with stock data.
- **Effect:** null read = CTD at the first report of such a group.
- **Fix:** `if (d) { ...recursive UpdateContact... }` (no group contact for a leaderless group, as today a leaderless group has no position of its own).
- **Test:** emucheck on UpdateContact (0x4b3710) with a stub unit whose group's leader is 0.
- **Notes:** same root as MIS-08.

<a id="mis-64"></a>
### MIS-64: Selection holder FindByID results are used unchecked for every unit object, every frame

- **Verdict:** confirmed
- **Cause:** CSubTargeting::Init (MisTargeting.cpp:438-445) and CSubTargeting::Update (:850-859) do, for every scene entry of class 0x2dd99997, `SContactHolder* oh = obj->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0); if (!oh->m_pTarget) oh->m_pTarget = new SelTarget;` with no null test of `oh` (the own-boat case at :431 has one) and no test of `obj->subObjects`.
- **Trigger:** any unit object whose node lacks the 0xa667529f selection-holder controller or has no sub-object list: a mod unit model/.sim without it, or a unit object half torn down. Stock units carry it.
- **Effect:** null read (and write) = CTD on the next frame after such a unit enters the scene.
- **Fix:** `if (obj->subObjects && (oh = ...FindByID(...)) != 0)` in both places.
- **Test:** emucheck on Update (0x4b4fc0) with a stub scene entry whose FindByID returns 0.
- **Notes:** plausible mechanism behind GWX's data-side "Contact CTD Fix" (not verified).

<a id="mis-65"></a>
### MIS-65: CSubTargeting::Init can leave the TDC, selection and gun helpers null; every user dereferences them

- **Verdict:** confirmed
- **Cause:** CSubTargeting::Init (MisTargeting.cpp:412-418) returns before `new CTDC`, `new CMisSelection`, `new CGunTargeting`, `new CWeaponStations` when the scene has no 0x2e7a6593 sub-object; the members stay null while g_pSubWeapon is set, and the users test only g_pSubWeapon: Update (:838-877, `m_pSelection->m_pView->m_pOwnUnit`, `m_pTDC->m_bLocked`, `m_pGuns->Update`, `m_pStations->Update`), UpdateTDC (:744-751), SetObservedBearing/SetObsBearing (:481-490), TargetWithDeckGun/AAGun (:615/647), CSpeedTask::OnMessage/Execute and SelectAttackTarget (CrewAI.cpp:143, 2301, 4490 `g_pSubWeapon->m_pCtl`).
- **Trigger:** a player unit without the expected 0x2e7a6593 sub-object (bad mod .sim/.eqp for a submarine). Stock boats have it.
- **Effect:** null read = CTD on the first frame of the mission.
- **Fix:** early return from Update/UpdateTDC/the bearing setters and the crew users when m_pTDC / m_pSelection / m_pGuns / m_pStations is null.
- **Test:** emucheck on Update with m_pSelection = 0.
- **Notes:** none.

<a id="mis-66"></a>
### MIS-66: Null test, then dereference anyway: `v->m_pPlayer` in four crew target pickers

- **Verdict:** confirmed
- **Cause:** CTargetTask::SelectNearestEnemy (CrewAI.cpp:1302-1304), CGunCrewTask::SelectNearestEnemyForGuns (:1313-1315), SelectTargetInSights (:1704) and SelectAttackTarget (:2438ff.) compute `SGameView* v = SH3Commands::s_pSH3Commands ? ...->m_pView : 0;` and then compare with `v->m_pPlayer` without testing v (or m_pView).
- **Trigger:** a crew target order (0xe5-0xe8, 0xf2-0xf5) processed while SH3Commands::s_pSH3Commands or its view is not set. In a running mission both exist, so only teardown/startup windows qualify. Very low likelihood.
- **Effect:** null read = CTD.
- **Fix:** `if (!v || ...) return;` (the comparison with a null player would fail anyway, so returning is the same outcome).
- **Test:** emucheck on SelectNearestEnemy (0x4c29b0) with s_pSH3Commands = 0.
- **Notes:** none.

<a id="mis-67"></a>
### MIS-67: g_pOwnContact is dereferenced unchecked by the contact-creation and closest-contact paths

- **Verdict:** confirmed
- **Cause:** the own contact is created only by CSubTargeting::Update -> UpdatePlayerContact (MisContacts.cpp:410-418), which PageGame (SH3/Pages/PageGame.cpp:268-274) runs after `g_pGame->m_sim->Action`, where sensors and radio reports call UpdateContact. UpdateContact tests g_pOwnContact for its own distance test (:376) but then calls `g_pRadioReports->AddContact(c)` for every new contact (:397-398), and CRadioReports::AddContact (Menu/RadioReports.cpp:711-718) uses `(char*)g_pOwnContact + 0x38` as the own position unchecked. UpdateClosest (:753) reads `own->m_side` unchecked.
- **Trigger:** a contact created on the first simulated frame of a mission (before the first targeting update), or whenever MIS-65 leaves Update unable to run. Whether a sensor or radio report fires on that first step was not confirmed; with stock data no crash is known.
- **Effect:** null read (address 0x38) = CTD.
- **Fix:** `if (!g_pOwnContact) return;` at the top of CRadioReports::AddContact and in UpdateClosest's loop (skip). Once the own contact exists, nothing changes.
- **Test:** emucheck on AddContact (0x491f70) with g_pOwnContact = 0.
- **Notes:** related MIS-34.

<a id="mis-77"></a>
### MIS-77: Other unchecked engine lookups in the crew AI (lower likelihood)

- **Verdict:** confirmed
- **Cause:** CCrewAI::Dispatch (CrewAI.cpp:212-214) dereferences `...->m_pNode->m_pParts` and `m_pNode->m_pSubObjects` of the handler's unit without null tests; CAlertTask::FollowCourse (:440-446) reads `m_pOwner->m_p128->m_pUnit` unchecked (OnMessage tests it); the CWeaponStations ctor (:652-658) uses `((char**)unit)[0xa0/4]` and `utl::FindCtl(m_pUnit, 0x2dd99997, true)` (`*(int*)(m_pCtl + 0x130)`) unchecked; CAttackTask::CanAttack (:1140-1151) reads `m_pCompartments[i].m_pNode->m_pDamage` and `*m_ppFlooding[i]` unchecked and divides `1.0f / m_nCompartments` (0 compartments: inf, NaN averages, the attack is allowed).
- **Trigger:** a player boat whose 3D/sim tree lacks an expected node (bad mod data). Stock boats are complete.
- **Effect:** null read = CTD on the first crew order or frame; for 0 compartments no crash (NaN, attack allowed).
- **Fix:** null tests with early returns at each site; in CanAttack treat 0 compartments as flooding = damage = 0 (the same "attack allowed" result as today's NaN path, without NaN).
- **Test:** emucheck per function with stub objects missing the node.
- **Notes:** none.

<a id="mp-23"></a>
### MP-23: CSensorsCtl::UpdateSensors dereferences the unit pointer without the null test UpdateOmniscient has

- **Verdict:** confirmed (trigger unproven)
- **Cause:** Sensors/Sensors.cpp:810-815: `CUnit* u = h->m_pUnit; if (u == (CUnit*)m_pUnit) continue; if (u->m_eType == 105 ...` has no `!u` test, and `h->m_pObjData` goes to Detect untested. UpdateOmniscient (:836-838) does test `!u`. Action (:892-894) itself expects the sub controller's m_pUnit to be null at times (it retries the initialisation until it is set), so unit controllers without a CUnit exist, at least while an object is being set up.
- **Trigger:** while the player boat's sensors run, a scene object in the units list that has a unit controller but no mission unit (mod objects spawned outside the mission tables, or a unit listed before its CUnit is bound). Not seen in stock play.
- **Effect:** null read, CTD (every frame while the entry exists).
- **Fix:** `if (!u || !h->m_pObjData) continue;` at the top of the loop. Units with a CUnit are unaffected.
- **Test:** emucheck harness on 0x00519730 with a units list containing a holder whose +0xa4 is 0.
- **Notes:** none.

<a id="mp-24"></a>
### MP-24: CSensorsCtl::Action and UpdateSensorStates do not test m_pSub, m_pRootUnit or m_pCrew

- **Verdict:** confirmed (mods only)
- **Cause:** Sensors.cpp:891-892 `m_pSub = FindCtl(target, 0x2dd99997, true); m_pUnit = m_pSub->m_pUnit;` never tests m_pSub. Sensors.cpp:890 sets `m_pRootUnit = IsKindOf(0x775abc28) ? root : 0`, and every frame then reads `m_pRootUnit->m_fVisibility` and `->m_water.GetHeight` (:906-908, :350), `->m_pCrew->...` (:368-382) and `->m_pTerrain->Intersect` (Detect).
- **Trigger:** mod data: a sensors controller on an object without the unit controller, or under a root that is not a unit object, or on a unit without crew data. Stock data always pairs them.
- **Effect:** CTD at the first Action (m_pSub) or in the first frame after initialisation.
- **Fix:** in the init branch, stay uninitialised and return when m_pSub or m_pRootUnit is null. In UpdateSensorStates, skip the efficiency update (keep 1.0) when m_pCrew is null.
- **Test:** emucheck harness on 0x00519a10 with a target whose FindCtl fails.
- **Notes:** none.

<a id="mp-28"></a>
### MP-28: Missing null tests in the session page's failure paths

- **Verdict:** confirmed
- **Cause:**  - PageNetSession.cpp:226-228 `if (!cn || !cn->IsConnected() || !pl) { cn->GetDisconnectReason(&code, 0); ...`: the branch is entered exactly when cn may be 0. - Leave case 7 calls `l->Refresh(1)` untested (case 8 tests `if (l)`); case 9 calls `GetLobby(m)->Refresh(1)`. - Request5 calls `r->GetState()` with `r = m ? m->GetRemoteLobby() : 0` (:843). - Request6 calls `pl->GetDesc()` with `pl = QueryPlayers()` untested (:931). - CPageBase::GetMaster (Pages.h) does not test `QueryPlayers()`.
- **Trigger:** MP only, rare: the client object is released while the page is in state 2 (QueryConnection returns 0); leaving after the LAN lobby failed to be created; Request5 (ubi.com hosting, chosen only when the remote lobby reports a status, NetSettings.cpp:285) after the remote lobby was released.
- **Effect:** null read, CTD instead of the "connection lost" message.
- **Fix:** add the tests. In PollLobby use code 0x1393 when cn is 0; treat a null lobby, remote lobby or players view as a failure (SetB(0x29b), return false). No change when the objects exist.
- **Test:** native unit test of the page with a master returning 0 for the client or lobby.
- **Notes:** none.

<a id="gc-07"></a>
### GC-07: UpdateWaves calls m_pClouds unchecked; the sun and moon objects found by name are used without tests

- **Verdict:** confirmed (mods or damaged scenes only)
- **Cause:**  - EnvSim/SEnvMgr.cpp:1564 and 1572 `m_pClouds->GetFresnel()` / `GetReflectionIntensity()` in UpdateWaves (called by Init and Animate). Every other user tests m_pClouds (:1312, 1336, 1415, 2099, 2119, 2383), except UpdateWaves and the state message fill (:1618-1628, `m_pMsg->... = m_pClouds->...`, also unchecked). - m_pClouds is set only if the environment has a child with the Clouds controller (:2328). - :2243-2244 takes m_pSunObj/m_pMoonObj as the first objects named "Sun"/"Moon" in the global object list. UpdateSun (:1403) reads `sun->geometry + 0x80` without a test. - UpdateMoonPhase (:1467-1489) takes the 4 UV pairs at `geometry + 0x60` without testing the geometry or its texture-coordinate count.
- **Trigger:** an environment or sky mod (or a damaged scene.dat) without the Clouds child; any other object named "Sun"/"Moon" without geometry that is loaded earlier; a moon mesh with fewer than 4 UVs.
- **Effect:** CTD at the first EnvSim update (Clouds) or every sky update (Sun/Moon geometry); out-of-bounds writes of 8 floats with a short moon mesh.
- **Fix:** `float f = m_pClouds ? m_pClouds->GetFresnel() : 1.0f` (the same for the reflection; skip the message fields); test `sun->geometry` and `geom && numTexCoords >= 4`. Finding the sun and moon among the environment's children would change which object is used, so do that only when the global lookup fails.
- **Test:** native unit test of UpdateWaves with m_pClouds = 0; a crafted scene without Clouds (in-game).
- **Notes:** the unchecked message fill at :1618 is an addition to the audit.

<a id="gc-11"></a>
### GC-11: EnvColors lookups dereference an empty weather list

- **Verdict:** confirmed (mods only)
- **Cause:** EnvSim/EnvColors.cpp:169 and 182 `if (!m_pWeatherTypes->count)` dereferences m_pWeatherTypes even when m_nWeatherTypes is 0 and m_pWeatherTypes == 0 (constructor and copy constructor, EnvColors.h:26-27). It also tests only the first type. For a type with count 0, GetFloatAt/GetColorAt (:118-164) compute `last = -1`, `lo = ClampIndex(-1, -1)` and read `sets[0..]` from that type's (empty or null) colors block. With m_nWeatherTypes == 0, FindWeather also produces indices from ClampIndex(x, -1).
- **Trigger:** an EnvColors data block without WeatherTypes, or with a type without Colors (a broken or partial environment mod); a cloned EnvColors (Clone gives m_pWeatherTypes = 0).
- **Effect:** null or out-of-bounds read: CTD at the first sun/colour update.
- **Fix:** `if (m_nWeatherTypes <= 0 || !m_pWeatherTypes) return 0;` in GetFloat/GetColor, and in GetFloatAt/GetColorAt `if (type->count <= 0 || !type->colors) return 0;`. Stock data has all types filled.
- **Test:** native unit test with 0 types and with one empty type.
- **Notes:** none.

<a id="sim-04"></a>
### SIM-04: Leader() can return NULL; three callers use it unchecked

- **Verdict:** confirmed
- **Cause:** `cmdr_AIUnit::Leader()` (Sim/AICmdr.h:223) returns `f->m_pLeader->m_pCmdr` without testing it. The leader group's m_pCmdr becomes 0 without a formation hand-over in ~cmdr_AIUnit (AIUnit.cpp:61, reached by the SIMMSG_LINKDELETED path when the unit's controller is deleted directly) and in Leave on a non-master copy (Leave runs LeaveFormation only `if (m_bMaster)`, AIUnit.cpp:174-181). vf35 (AIShip.cpp:1119) then calls `((cmdr_AIFight *)Leader())->vf32(p)`, vf32 (AIShip.cpp:839-840) tests `f->m_pLeader->m_pCmdr != this` (true for 0) and calls `Leader()->vf32`, and vf37 (AIShip.cpp:1481) passes `l = m_pCmdr` (0) to SimAIShipKeep, which reads `l->m_nF8`.
- **Trigger:** a formation leader whose commander object is destroyed without going through Leave (unit/controller removed by the engine or a mission, a non-master copy in MP) while follower commanders still run. The normal sink path (vf39 -> LeaveFormation / Leave) hands the formation over first, so it is rare in stock play.
- **Effect:** NULL read (vtable call through 0 or `0->m_nF8`): CTD on the next contact (vf35) or steering step (vf37) of any follower.
- **Fix:** test at the three sites, not inside Leader(): vf32 `if (f && f->m_pLeader && f->m_pLeader != m_pGroup && f->m_pLeader->m_pCmdr && f->m_pLeader->m_pCmdr != this)`, vf37 add `|| !(l = ...)` to the "I lead" branch, vf35 skip the share when `Leader()` is 0. Non-zero leaders behave exactly as before.
- **Test:** emucheck on 0x1001aae0 and 0x1001cab0 with a fake formation whose leader group has m_pCmdr = 0; expect no fault and the "own steering" branch.
- **Notes:** the audit's "commander that failed Init" case is right, by a longer route: cmdr_AIUnit::Init sets `m_pGroup->m_pCmdr = this` (AIUnit.cpp:121), cmdr_AIFight::Init (AIFight.cpp:270) / cmdr_AIShip::Init (AIShip.cpp:416) then return 1, CSimController::Action (Sim.cpp:207-210) deletes the commander and its destructor zeroes m_pCmdr, with no formation hand-over. So a leader unit without an armament interface (or not a unit_Ship for cmdr_AIShip) whose group leads a formation gives NULL from the start of the mission. Do NOT make Leader() return `this` for a NULL m_pCmdr: vf32's own test would then recurse into `this->vf32` forever (stack overflow). Related SIM-16.

<a id="sim-05"></a>
### SIM-05: cmdr_AIShip::LeaveFormation hands its orders to a ship that may not be in a group

- **Verdict:** confirmed (order 3 only; order 6 is never created)
- **Cause:** LeaveFormation (AIShip.cpp:618-625) appends the whole m_p14C order list to `best`, which is chosen among members with `m_nKind != 2` (AIShip.cpp:590), i.e. never an escort and so normally never in a hunt group (`m_p164 == 0`). The candidate list of vf32 (AIShip.cpp:888-892) includes a kind-2 leader itself, so an escort leader can join a role-1 group (SimAIShipJoin sets its m_p164) and get a CAIShipTurn (type 3) order. After the transfer, vf37 case 3 (AIShip.cpp:1542) calls SimAIShipAttack for `best`, which dereferences `((CAIShipGroup *)me->m_p164)->m_Link` (AIShip.cpp:1398/1402) with m_p164 = 0.
- **Trigger:** stock data: an escort leading a formation (convoy/task force with a destroyer as leader) is on a role-1 attack run against the player and takes its first damage (vf39 -> LeaveFormation, AIShip.cpp:1799) or leaves; the new leader (a merchant) has a contact (m_nFC with a target, set by vf35 for every AI ship). Plausible in convoy attacks where the player torpedoes or shells the hunting escort leader.
- **Effect:** read at 0x14+ (NULL group) in SimAIShipAttack once the merchant is more than 600 m from the contact or 50-500 m ahead of it: CTD.
- **Fix:** in SimAIShipAttack, test `g` (m_p164) before both group-link branches and skip the link logic when it is 0 (same in SimAIShipFollow for robustness). This keeps every non-faulting path identical; dropping type-3 orders in the transfer would also work but changes what the new leader does in the window before it would have crashed.
- **Test:** emucheck on 0x1001bfa0 with me->m_p164 = 0 and a contact 1 km away (faults in the original, not after the fix); in-game: torpedo the escort leader of a convoy while it is hunting.
- **Notes:** correction: no code creates a type-6 order (no `m_nType = 6` in SH3Sim), so the SimAIShipFollow half of the entry is unreachable. Type 4 (CAIShipWait, role 2) is also unreachable (SIM-08).

<a id="sim-102"></a>
### SIM-102: Firing a tube without an external door dereferences a null door controller

- **Verdict:** confirmed (mod data only)
- **Cause:** Init resolves each tube's "ext_door" name to a door controller and stores 0 when the named object is missing or has no class-0x12 controller (`(&t->m_p18)[k] = (char *)(o ? SimDoorCtl(o) : 0)`, SubTorpedoSys.cpp:385-387). The fire path vf32 then reads `((sController *)t->m_p1C)->target` (SubTorpedoSys.cpp:712) with no test, whenever the unit has the sound object at +0x344. OnNetMessage (:1079) and the state reader (:1158) do test the pointer.
- **Trigger:** a boat whose tube has no (or an unresolvable) ext_door and that has the +0x344 sound object, i.e. the player's boat. Stock boats fire without crashing, so all stock player tubes must resolve; reachable with mod boats or a renamed door node.
- **Effect:** read at [0 + offsetof(target)]: CTD at the moment of launch.
- **Fix:** `if (snd && t->m_p1C && (at = ...) != 0)`; a tube without a door just skips the door sound. Tubes with doors are unaffected.
- **Test:** emucheck on 0x10012e10 with a tube whose +0x1C is 0 and a non-null +0x344.
- **Notes:** the audit's "stock tubes without the ext_door entry" is unlikely for the player boat (stock launches work); keep it as mod-only.

<a id="sim-109"></a>
### SIM-109: A pending bomb dereferences its carrier link without a null test

- **Verdict:** unsettled
- **Cause:** amun_Bomb::Update (Bomb.cpp:94-96) does `plane = (CSimUnitBase *)m_Link.m_pTarget; ...ChangeParent(((sObject *)plane->target)->parent, true); SimScale(m_vVel, plane->m_vV, ...)` when the delay runs out; Release (:81) and CSimBombNet::OnNetMessage (SimNetEx.cpp:66) do the same. CSimLink::DeleteMe (Sim.cpp:525-531) sets m_pTarget = 0 when the airplane controller dies.
- **Trigger:** the airplane's controller deleted while the pending bomb (a child of the airplane object) still updates. I found no path that deletes an airplane controller and leaves its object and children alive; when the object is deleted the bomb controller goes with it. So reachability is not shown.
- **Effect:** if reached, NULL read: CTD.
- **Fix:** in Update, `if (!plane) { parent to the world at the current position (or DeleteMe); }` and test the link in Release / OnNetMessage. No effect while the link is set.
- **Test:** emucheck on 0x1001f210 with m_Link.m_pTarget = 0 and m_fDelay = 0.01.
- **Notes:** cheap guard; keep it even if unreachable.

<a id="sim-115"></a>
### SIM-115: Spawned ammunition / model parts used without null tests (mod-data CTDs)

- **Verdict:** confirmed (mod data only)
- **Cause:** the controller of a spawned copy is used without a test: wpn_Cannon::Shoot `sh = SimFindCtl(o, 0x2F9CF7DC, 0)` then writes at sh+0xC0.. (Cannon.cpp:895-901); DCRack Update and KGun Update `dc = SimFindCtl(o, 0x30022BA9, 0)` then `dc->m_vE0` (DCRack.cpp:307, KGun.cpp:266); geometry is read through `obj->geometry` with no test where the root node has no geometry (Torpedo.cpp:526 `+0x94`, SubTorpedoSys.cpp:533 `+0x84`, :924 `+0x78`, KGun.cpp:179 `+0xA8`, Hedgehog.cpp:157); DCRack Init reads `KT[KN - 1] - KT[KN - 2]` (DCRack.cpp:196-221) for a track with fewer than 2 keys (index -1/-2: wrong values, no fault usually).
- **Trigger:** a mod gun/rack/torpedo whose "shell"/"bomb"/"type" object has no matching controller, or whose model has a dummy root node without geometry. Stock data works, so stock is not affected.
- **Effect:** NULL (or small-offset) access: CTD on the first shot, launch or load.
- **Fix:** test each result and skip the shot / fail Init (return 1); use the SimRadius-style child fallback for geometry; require `KN >= 2` before the key reads. Valid data is unaffected.
- **Test:** emucheck per function with a fake object lacking the controller / geometry.
- **Notes:** a long list; implement as one sweep.

<a id="sim-117"></a>
### SIM-117: Hedgehog fires a spigot pair after testing only its first bomb

- **Verdict:** confirmed (damaged saves only)
- **Cause:** wpn_Hedgehog::Update tests `if (!slot[0]) continue;` and then dereferences both entries of the pair, `((sObject *)c->target)` for `*q` = slot[0] and slot[1] (Hedgehog.cpp:311-345). CSimHedgehogNet::SerializeState (read) removes charges per bit, one slot at a time (Hedgehog.cpp:430-442).
- **Trigger:** a save / state stream in which only the second bomb of a pair is gone. Normal saves write both bits of a fired pair as 0 together (Update clears both), and vf26 fills both slots from clones of the same object (both null or both set), so only damaged / hand-made streams reach it.
- **Effect:** NULL read at launch: CTD.
- **Fix:** `if (!slot[0] || !slot[1]) continue;` (or test each `*q` inside the k loop). Intact pairs unchanged.
- **Test:** emucheck on 0x1000fe20 with m_nD0[1] = 0 and m_nD0[0] set.
- **Notes:** none.

<a id="sim-202"></a>
### SIM-202: LoadSceneFile and CForest dereference a null object when the file loads nothing

- **Verdict:** confirmed
- **Cause:** LoadSceneFile (game/Terrain.cpp:88-99) starts with `obj = 0`, sets it only `if (loader->World()->child != last)`, and then calls `obj->parent->RemoveChild(obj, false, false)` unconditionally; CForest::CForest (Terrain.cpp:347-357) repeats the pattern and then does `m_object->refcount++`. When the file produced no object this is a NULL read. PlaceLocations' `if (!o) continue;` shows the intended contract but is never reached. `memcpy(strrchr(file, '.'), ".dsd", 4)` also has no test for a name without a dot.
- **Trigger:** a Locations.cfg FileName or Terrain.cfg ForestName naming a missing or broken .dat (terrain/harbour mods); stock data is complete. Reached when the player comes within the sector window of that cell.
- **Effect:** NULL read: CTD at sea when approaching the area.
- **Fix:** `if (!obj) return 0;` before RemoveChild; CForest keeps m_object = 0 (AddForestObjects already tests it); test strrchr's result. Valid files unchanged.
- **Test:** crafted Locations.cfg entry naming a non-existent .dat in a test data folder, or emucheck on 0x5081b0 with a loader stub that adds nothing.
- **Notes:** none.

<a id="sim-203"></a>
### SIM-203: Terrain height lookups use the tile cache result without a null check

- **Verdict:** confirmed
- **Cause:** CTerrainTiles::GetTile (game/TerUtils.cpp:697-727) returns 0 when LoadTile fails (missing RS.RL/MK.RL2 in the big file, wrong unpacked size, no memory, RLE size mismatch; TerUtils.cpp:555-603), only logging through WriteMessage. GetHeight / GetCorners (TerUtils.cpp:734-765) then index `((unsigned char *)tile->m_data)[m_sizeX * sz + sx]`, and GetMapSquare maps x near +21,600 km to lon 180 (an "E180" tile that does not exist). CTerrainMap::ReadData uses the same unchecked result.
- **Trigger:** a terrain mod with a missing tile, a damaged TerrainData.BFI, or forests/locations of a sector at the 180 deg meridian (stock: only far outside the playable area).
- **Effect:** NULL read: CTD while the sector window moves.
- **Fix:** when GetTile returns 0, return the sea-floor height (and an all-water raster in ReadData); wrap lon 180 to -180. Existing tiles give identical heights.
- **Test:** native test of GetHeight with a tile cache stub returning 0; emucheck on 0x507f70.
- **Notes:** in sh3.exe WriteMessage is always IgnoreMessage (SH3/Main.cpp:243), so no message box appears before the crash, contrary to the audit's "the WriteMessage box appears first".

<a id="sim-205"></a>
### SIM-205: CTerrainSector::Build uses the result of CTerrainTypes::Find without a null check

- **Verdict:** confirmed
- **Cause:** Find (game/Env.cpp:155-172) returns 0 when no TerrainTypeDef matches the sector's type and date and none has the DefaultTerrType; Build does `m_terrain->FindForest(def->m_forest)` and `new CForest(def, ...)` (Terrain.cpp:880-882) unconditionally.
- **Trigger:** a Terrain.cfg whose DefaultTerrType has no TerrainTypeDef, or an IdxConversion entry mapping to an undefined type with no default (mods). Stock data defines the default.
- **Effect:** NULL read: CTD on the first sector build of that type.
- **Fix:** fall back to the first type (`m_types[0]`) when Find returns 0, or skip the forest for the sector. Valid configurations unchanged.
- **Test:** crafted Terrain.cfg without the default type; or native test of Find + Build with an empty type list.
- **Notes:** none.

<a id="sim-216"></a>
### SIM-216: CSceneLoader::Answer dereferences a null object / ID-conflict lookup

- **Verdict:** confirmed (mod data only)
- **Cause:** case 4 (game/scene.cpp:1671-1687): after the base loader, `if (!obj || !memcmp(obj->ID, id, 8)) { if (g_bObjectUnlit && obj->geometry) ...; if (!g_bObjectFlag2 && obj->geometry ...` dereferences obj exactly when it is 0. The conflict log `((sRefTarget *)obj->FindBypID(id, 0))->name` and case 2's `(*materialList)->FindBypID(id, 0))->name` (:1722-1725) dereference the lookup result, which is 0 when the load failed and the list head is an older object/material with another ID.
- **Trigger:** a broken object chunk, or a material/object chunk that the base loader rejects (so the head keeps another ID), in mod files.
- **Effect:** NULL read while loading: CTD instead of the "already loaded (or ID conflict)" log line.
- **Fix:** change the success test to `if (obj && !memcmp(...))` with a separate `!obj` branch that logs and returns, and print "?" when FindBypID returns 0. Valid files unchanged.
- **Test:** crafted .dat with an object chunk the loader rejects; emucheck on 0x4da190 with a loader stub.
- **Notes:** none.

<a id="sim-217"></a>
### SIM-217: Building a crew figure dereferences missing models and parts

- **Verdict:** confirmed (mod data only)
- **Cause:** CGameSim::CreateFigure (game/scene.cpp:399-453) uses `FindOrLoadUnit(this, bodyFile)->Clone()`, `fig->m_body->geometry` after a search for "Body" that may end with m_body = 0, `dummy->child` / `dummy->AddChild` after the "DMY_Head" search, `hat->AddChild` and `FindOrLoadUnit(..., extraFile)->Clone()` with no tests; CCrewFigure::SetLight (ConfigureMan.cpp:19-35) reads `m_headPart1->_unk_0xa0` / `m_headPart2->_unk_0xa0`, which stay 0 when the head model has fewer than two children.
- **Trigger:** crew face/body mods with a missing file, a renamed dummy or a one-part head model. Stock models have both parts and dummies.
- **Effect:** NULL read: CTD in the barracks / crew management / interior views.
- **Fix:** test each lookup and skip the figure or the part (return 0 / no extra), and test the part pointers in SetLight. Stock figures unchanged.
- **Test:** crafted body .dat without "DMY_Head" in a test data folder; native test of SetLight with m_headPart2 = 0.
- **Notes:** the m_dat clearing is part of SIM-218.

<a id="sim-223"></a>
### SIM-223: The sky/sun objects are used without null checks

- **Verdict:** confirmed (mod data only)
- **Cause:** SetupSky (game/scene.cpp:1294-1310) leaves m_lights 0 when the scene has no "Sky" and m_sunHalo 0 when Sky has no "Sun" child; DrawMuseum uses `RemoveChild(m_lights) / AddChild(m_lights)` (:957-960) and `m_sunHalo->Update/Render` (:1062-1063) unconditionally; CSunHalo::Update reads `m_sun->geometry->materials[0]->alpha` without the test Render has (SunHalo.cpp:111-115), and Render leaves `color` uninitialised when the sun has no material (:69-77).
- **Trigger:** environment/sky mods whose scene.dat lacks the Sky/Sun objects or the sun's material. Stock scenes have them.
- **Effect:** NULL read every frame: CTD; garbage halo colour.
- **Fix:** test m_lights / m_sunHalo before use, test the sun's geometry/material in Update (intensity 0), initialise color to white. Stock scenes unchanged.
- **Test:** crafted scene without "Sun" in a test data folder; native test of CSunHalo::Update with a geometry-less sun.
- **Notes:** none.

<a id="sim-225"></a>
### SIM-225: Mine and net placement assumes that the library objects exist

- **Verdict:** confirmed (mod data only)
- **Cause:** CTerrainSector::PlaceMines / PlaceNets (game/Terrain.cpp:678-681, 712-715) call `m_libObjects->FindByName("Dummy")->Clone()` / `FindByName("AntiSubNetDummy")->Clone()` without a test, for every sector built; "NavalMine" / "Col_AntiSubNet" are passed unchecked to Place (proto->Clone()).
- **Trigger:** a data/Library mod that drops or renames these objects. Stock library has them.
- **Effect:** NULL call on the first sector build: CTD at mission start.
- **Fix:** look the four objects up once and skip mines/nets when one is missing. Stock data unchanged.
- **Test:** native test with a library stub lacking "Dummy".
- **Notes:** none.

<a id="ga-06"></a>
### GA-06: Torpedo page Action derefs the torpedo room found in network games without a NULL test

- **Verdict:** confirmed
- **Cause:** in CPageTorpedo::Action (SH3/Pages/PageTorpedo.cpp:955-993), for game modes 4-7 `m_848 = FindSubObjectByID(0, 0x372026e5, 0)` on the player's unit and the code then uses `m_848->m_groups`, `m_848->m_racks`, `m_848->m_tubes`, `m_848->Update(-1, -1)` without testing the result; InitRoom (:483-487) exits with a message instead. The same block sets `m_8c4 = i` with i = 12 when no g_subAmmoCfg entry matches (one past the 12-entry table).
- **Trigger:** a network game where the player's unit has no torpedo controller when the page is shown (unit being built or replaced). Single player relies on InitRoom.
- **Effect:** NULL read: CTD of that client.
- **Fix:** `if (!m_848) return;` after the lookup (try again next frame), and treat i == 12 as "no configuration". Normal frames unchanged.
- **Test:** emucheck/native: Action with g_gameMode = 6 and a unit without the controller.
- **Notes:** none.

<a id="ga-11"></a>
### GA-11: Chat range tests dereference g_pOwnContact without a NULL test

- **Verdict:** confirmed
- **Cause:** IsOutOfRangeA / IsOutOfRangeB (SH3/Pages/PageNetSync.cpp:225-243) read `(*g_pOwnContact->m_114)->m_80` / `->_f[0x1c]` whenever the boat's 0x2e7a6593 controller exists, with no test of g_pOwnContact or m_114 (PageLayout tests it, :938).
- **Trigger:** a chat line sent or received in a multiplayer game while the own contact does not exist (just after the start, or while the own unit is replaced), with the range option active.
- **Effect:** NULL read: CTD of the receiving/sending client.
- **Fix:** return "in range" (no filtering) when g_pOwnContact or its m_114 is NULL. Normal chat unchanged.
- **Test:** native test with g_pOwnContact = 0.
- **Notes:** which value to return is a choice; "in range" keeps the message, which is the less surprising outcome.

<a id="ga-15"></a>
### GA-15: Menu items found by ID dereferenced without a test where sibling code tests them

- **Verdict:** confirmed (mod data only)
- **Cause:** FindByID returns NULL for an ID missing from data/menu/menu_*.ini, and these sites use the result directly: e.g. CPageBinocular::ResetAlpha `m_dial->m_alpha = 0; m_cross->m_alpha = 0;` (PageBinocular.cpp:63-64), GroupComStatus::Action `*(float *)((char *)m_spinner + 0x128) += ...` (GroupComStatus.cpp:76), CPageLayout::Update47ce20 `m_598[0]->m_parent->m_state` (PageLayout.cpp:843), CPageInterior::ResetAlpha `m_gunGroup->Refresh()` (PageInterior.cpp:315), CPageNetGameSettings::SaveScrollOrigin `FindByID(0x58000006/4)->SetText` (:48-49), plus the PageEventCamera, PageTorpedo, PageTDC, PageNetSync and PageRecognitionManual sites listed in the audit.
- **Trigger:** a UI mod that drops or renumbers one of these items. Stock menu files have them.
- **Effect:** NULL read on opening the page (or every frame for Action/Update): CTD.
- **Fix:** the same NULL tests the sibling code already has. Stock menus unchanged.
- **Test:** crafted menu ini without one item per site (test data folder).
- **Notes:** I re-read four of the ten sites; the others follow the same pattern per the audit.

<a id="ui-02"></a>
### UI-02: movietex with a .bik movie in a PRELOAD play mode (the default) writes through NULL every frame

- **Verdict:** confirmed (reachable by mods only)
- **Cause:** In movietex::Action(0) (movietex.cpp:224-268) the preload block runs only `if (m_nPlayMode != NO_PRELOAD_LOOP && m_nPlayMode != NO_PRELOAD_SEQUENTIAL && !bBink)`. For a Bink file in PRELOAD_PLAY_LOOP (0, the ctor default) or PRELOAD_PLAY_REVERSE, the else arm runs, `delete[] m_pBuffer; m_pBuffer = NULL;`, and m_pFrames is never allocated. m_hBink stays open, so every later Action(dt) gets past `if (!m_pGetFrame && !m_hBink) return;` and reaches the "preloaded: expand" branch: `src = m_pFrames + ...` (NULL base) is read and `*dst` with `dst = m_pBuffer` (NULL) is written. The texture was also created on m_pBuffer, which was then freed.
- **Trigger:** a material with a movietex controller whose AVIFileName ends in ".bik" and whose PlayMode is 0 or 1. Stock SH3 1.4b data has no movietex controller at all (no "movietex" string in any data file; the only .bik, Movies/BackGrnd/Back1.bik, is played by the menu code). Mods only.
- **Effect:** CTD on the first frame after load in which the texture's +0x51 flag is set. The Bink handle also leaks, because the destructor closes it only in the NO_PRELOAD modes.
- **Fix:** in Action(0), when bBink is true and the mode is a PRELOAD mode, set `m_nPlayMode = NO_PRELOAD_LOOP` before the texture is sized, so the Bink streaming path is used. Optionally guard the expand branch with `if (m_pFrames && m_pBuffer)`.
- **Test:** an emucheck harness on MOVIETEX 0x10001c30 with stubbed Bink and Tex imports: Action(0) and then Action(0.1) with PlayMode 0 and "x.bik". The original faults on a NULL read; the fixed version calls SetData from the Bink buffer.
- **Notes:** the AVI PRELOAD path and all NO_PRELOAD paths are unchanged by the fix.

<a id="ui-06"></a>
### UI-06: Menu cursor: missing Mouse.cfg or cursor bitmap makes DrawCursor read m_cursor[-1] or a NULL texture; unknown cursor names overflow msg[64]

- **Verdict:** confirmed (damaged or modded files only)
- **Cause:** LoadCursors (menubase/menumanagers.cpp:73-112) creates m_cursor[i] only for names it knows, and SetCursor(0) sets m_curCursor only if m_cursor[0] exists. Without Mouse.cfg or a valid "Default" entry, m_curCursor stays -1. DrawCursor (290-301) then does `mat = m_cursor[m_curCursor]` (index -1 = the last float of m_repeat[]) and reads `mat + 0x50` with no checks. If <Name>.tga is missing, LoadTgaTexture returns NULL and DrawCursor reads `tex + 0x28`. `sprintf(msg[64], "Cursor %s (in mouse.cfg file) has no correspondant in code!", cfgName)` has 57 fixed characters, so an unknown name of 7 or more characters overflows msg. `sprintf(file[256], "DATA/Menu/MouseCurs/%s.tga", cfgName)` has no bound either.
- **Trigger:** a missing or edited data/Menu/MouseCurs/Mouse.cfg, or a missing cursor .tga. Stock files are complete (16 cursors, all .tga present).
- **Effect:** CTD when the menu cursor is drawn. A stack overwrite in LoadCursors for an unknown name of 7 or more characters. With m_curCursor at -1, Update also re-parses Mouse.cfg every frame (slow, not a crash).
- **Fix:** in DrawCursor, return if `m_curCursor < 0`, the material is NULL or its texture is NULL. Use `_snprintf` with sizeof(msg)/sizeof(file) and terminate.
- **Test:** an emucheck harness on 0x004ca1f0 with m_curCursor = -1 or a material whose texture is NULL. A native test of LoadCursors with a crafted Mouse.cfg (a 30-character unknown name).
- **Notes:** correction: msg overflows for names longer than 6 characters, not 9.

<a id="ui-14"></a>
### UI-14: UpdateMenuTooltip dereferences a NULL label text

- **Verdict:** confirmed (translations and mods only)
- **Cause:** UpdateMenuTooltip (menubase/menucontrols.cpp:3377) tests `if (focus && focus->m_label.left && *focus->m_label.text)`. The tooltip items are set only together with `SetLabelString(tip)` (Game.cpp:1803-1816, for `ToolTipText > 0`), so label.left is set exactly when a tooltip id was given. SetLabelString stores `GetString(tip)`, which is NULL when the id is >= MaxStrings. The test then reads `*NULL`.
- **Trigger:** a menu ini ToolTipText id (mod) beyond the loaded language file's MaxStrings, or a translation with fewer strings. Stock ids are in range.
- **Effect:** CTD as soon as that control gets the focus (mouse over it).
- **Fix:** `if (focus && focus->m_label.left && focus->m_label.text && *focus->m_label.text)`.
- **Test:** an emucheck harness on 0x004d6220 with a focus whose label.left is set and label.text is NULL.
- **Notes:** none.

<a id="ui-21"></a>
### UI-21: Ruler and range tools crash on an odd number of points (corrupt or edited .map file)

- **Verdict:** confirmed (damaged or edited files only)
- **Cause:** CMapRuler::Draw and CMapRange::Draw (Menu/MapTools.cpp:1145, 1211) loop `for (p = m_points; p; p = p->next->next) { q = p->next; ... q->m_obj ... }` and assume the points come in pairs. CMapTool::Load (339-347) adds exactly `PointsNb` points (a missing PtN key still adds a point from ""), with no evenness check.
- **Trigger:** a `<save>.map` whose [Ruler] or [Range] PointsNb is odd (hand-edited or truncated). Points made in the game always come in pairs.
- **Effect:** CTD (a read through `q = NULL`, then `p->next->next` on NULL) the first time the navigation map draws that tool after the load.
- **Fix:** in CMapTool::Load for the Ruler and Range tools (or in their Load overrides) use `n &= ~1`, and in both Draw loops test `p->next` (`for (p = m_points; p && p->next; ...)`). Even counts behave the same.
- **Test:** in-game, or a native test that loads a crafted .map with `[Ruler] PointsNb=3` and runs Draw on a dummy camera.
- **Notes:** none.

<a id="ui-26"></a>
### UI-26: Unchecked engine lookups in the command handlers

- **Verdict:** confirmed (needs missing plugins or modded sub configurations)
- **Cause:** SubCmd::Reset (SubCmd.cpp:311-314): `IMultiplayer *mp = !inst ? 0 : ...; int mode = mp->GetMode();` dereferences NULL when the "Multiplayer.Master" class is absent. SubCmd::ExecuteCmd (1195-1205): CMD_Radar_toggle_on_off / toggle_sweep_focus / toggle_range / rotate call `g_pSubWeapon->m_stations->...` without the NULL test the four cases just above make. Same pattern: CameraCmd::Update (`m_camera->Message`, while Execute tests m_camera), SoundCmd (m_listener from FindSubObjectByID, `g_pSubWeapon->GetSelectionB()`), MenuCmd Final_page (`m_interface->IsActive()`), OrdersQueue::Execute (`gi->m_msgBox`).
- **Trigger:** Multiplayer.act missing or not registered (stripped installs, our DLL rebuild in progress), or a boat or sub configuration without a stations object, camera or listener. In stock SH3 all these objects exist.
- **Effect:** CTD at mission start (Reset) or on the radar or camera command.
- **Fix:** NULL-test each pointer exactly as the neighbouring code does, and treat a missing master as mode 0 in Reset. No change when the objects exist.
- **Test:** a native unit test of SubCmd::Reset with GetRuntimeClass("Multiplayer.Master") returning NULL. For the rest, emucheck with g_pSubWeapon->m_stations = 0.
- **Notes:** overlaps GB-14 (master NULL in the pages).

<a id="ui-33"></a>
### UI-33: Periscope overlay: unchecked menu lookups (m_bar, stern group, handles, recognition page)

- **Verdict:** confirmed (menu-ini mods only)
- **Cause:** CPeriscopeKeys::Draw (Menu/PeriscopeView.cpp:1009-1023) tests `m_bar` only inside the reload-factor condition, then does `m_bar->m_state = 1; ... m_bar->Draw(cam);` and `m_bar->m_state = 0;` unconditionally. CPeriscopeView::OnOpen (306-330) does `group = m_page->FindByID(id + 0x110000, ...)` and `group->m_children` without a test, then `m_recog->ResetAlpha()`. The CanRaise/CanZoomOut and Refresh/OnClose/ResetAlpha/Action sites use m_6c, m_70, m_recog, m_1f4 and m_compass the same way. These are all FindByID results, NULL when the item is absent.
- **Trigger:** a menu_1024_768.ini mod that lacks item 0x140000 (gauge bar), the stern lamp group (page id + 0x110000) or one of the other ids. The stock ini has them.
- **Effect:** CTD every frame on the periscope, attack periscope or UZO page (after the "Menu ID not found" box).
- **Fix:** NULL tests at each use (in Draw: `if (!m_bar) return;` before the store, in OnOpen: `if (group)`, `if (m_recog)`). No change when the items exist.
- **Test:** an emucheck harness on 0x004b2340 with m_bar = 0. In-game with an ini that has the item removed.
- **Notes:** same class as GB-15.

<a id="ui-35"></a>
### UI-35: Page navigation: FindByID results unchecked; Navigate can spin forever

- **Verdict:** confirmed (menu-ini mods only)
- **Cause:** MenuPage::Open and MenuPage::Back (menubase/menucontrols.cpp:1047-1074) do `((MenuPage*)...FindByID(prevPage, 0, 0))->m_delay` without a NULL test. MenuControl::Navigate (607-633) follows `t->m_nav[k]` while the target is disabled (`m_state != 1`) and stops only on a NULL target, on the focus itself, or on an enabled target. A cycle of disabled controls that does not contain the focus never ends. It also casts every target to MenuControl to read m_nav, even when the item is a plain MenuItem.
- **Trigger:** a menu ini or page mod with a missing previous-page id, or nav links that form such a cycle (an asymmetric chain whose members are all disabled). Stock LinkMenuItems chains are symmetric and include the focus.
- **Effect:** CTD (NULL m_delay) on page change, or a hang when an arrow key is pressed.
- **Fix:** NULL-test the FindByID results in Open/Back. Bound Navigate to, for example, 64 steps (return without a focus change after that), and stop if `t` is not a MenuControl (IsKindOf(MCID_CONTROL)). Valid chains end long before 64 steps.
- **Test:** a native unit test: three controls with nav links A->B->C->B, B and C disabled, Navigate from A must return.
- **Notes:** none.

<a id="ui-36"></a>
### UI-36: Terrain palette: Terrain.act used unchecked

- **Verdict:** confirmed (damaged or missing file only)
- **Cause:** CTerrainPal ctor (Menu/TerrainPal.cpp:42) stores `m_palette = (unsigned char*)LoadFilePart("Data/Terrain/Pal/Terrain.act", 0)` without a NULL or size test. Update (75-86) indexes `m_palette[(unsigned char)sample * 3 + 0..2]`, so it needs 768 bytes. The ctor also passes `new char[w * h * 4]` to Tex.AddTexture, and that buffer leaks if AddTexture returns NULL (m_material stays 0, so the dtor does not free it).
- **Trigger:** a missing or short data/Terrain/Pal/Terrain.act (stock: 768 bytes) or a texture creation failure.
- **Effect:** CTD the first time the navigation map is drawn (NULL or a read past a short block). A w*h*4-byte leak (4 MB at 1024x1024) on texture failure.
- **Fix:** if the palette is NULL or shorter than 768 bytes, use a built-in grey ramp (or skip Update), and free the pixel buffer when AddTexture fails. The stock file gives the same colours.
- **Test:** a native unit test with a stub LoadFilePart returning NULL or 100 bytes, then Update.
- **Notes:** none.

<a id="gb-04"></a>
### GB-04: Session room Action uses GetLocalPlayer() without the NULL test it makes a few lines earlier

- **Verdict:** confirmed (multiplayer, rare state)
- **Cause:** CPageNetSession::Action (SH3/Pages/PageNetSession.cpp:757-850) tests `me = NetStateS()->GetLocalPlayer(); if (me && ...)` in the client arm (800-801), but the host arm (`p->m_id != NetStateS()->GetLocalPlayer()->m_id`, 817) and the common tail (`NetStateS()->GetLocalPlayer()->m_ready` / `->m_side`, 830-836) dereference it directly every frame. After the default status case (`ShowNetError(...); Open(m_escPage, 0); break;`, 792-795) Action does not return, so it reaches those lines in exactly the frame where the session is failing. SendSettings (520-535) and StartGame (496) have the same unchecked use.
- **Trigger:** a frame in which the session's player list lacks the local id: after being kicked or after the host left (the error status case), or a join whose first player list does not yet hold the own entry. It needs a multiplayer session, and the timing is plausible.
- **Effect:** CTD in the session room.
- **Fix:** at the top of the post-switch code, `CNetPlayerInfo* me = NetStateS()->GetLocalPlayer(); if (!me) return;`, and use `me` below. Return after `Open(m_escPage, 0)` in the default case. Do the same in SendSettings and StartGame. Normal frames are unchanged.
- **Test:** a native harness with a stub INetState whose GetLocalPlayer returns NULL and GetStatus returns 3.
- **Notes:** `sync->Stop(0)` (848) also uses GetLocalObject(0xab0440ba) unchecked (GB-14/15 class).

<a id="gb-05"></a>
### GB-05: Net results page: FindPlayer result used unchecked in FormatRow (every frame) and Compare

- **Verdict:** confirmed (multiplayer, rare state)
- **Cause:** CNetResultsModel::FormatRow (SH3/Pages/PageNetResults.cpp:123-140) does `state->FindPlayer(e->m_player, 1)->m_name` and `->m_10`. `state` (NetStateM()) is also not tested. Compare (cols 0/1, 100-118) dereferences pa/pb unchecked. CNetClassModel::FormatRow (PageNetClassament.cpp:127-129) has the same pattern. The rows come from the mission state's player slots, not from the roster that FindPlayer(.., 1) searches.
- **Trigger:** the results page after a multiplayer game whose mission-state slot ids and the started-game roster differ (a loaded multiplayer save, a roster rebuilt while the page is reachable). How often that happens in practice could not be settled.
- **Effect:** CTD as soon as the row is drawn (CListModelCtl calls FormatRow for the visible rows every frame).
- **Fix:** `CNetPlayerInfo* pl = state ? state->FindPlayer(e->m_player, 1) : 0;` and print "?" for a NULL pl. The same in Compare (treat NULL as less-than). Normal rows are unchanged.
- **Test:** a native unit test of FormatRow with a stub state whose FindPlayer returns NULL.
- **Notes:** none.

<a id="gb-08"></a>
### GB-08: StartGame uses the boat-list entry and the local player unchecked

- **Verdict:** confirmed (mods / rare state)
- **Cause:** StartGame (PageNetSession.cpp:484-507) does `e = m_lines.Get(sel); g_CampaignMode = g_subAmmoCfg[e->m_campaign].m_type;`. CChatLines::Get (478) returns NULL for an empty list or `sel >= m_count`, and e->m_campaign also indexes g_subAmmoCfg unbounded. `NetStateS()->GetLocalPlayer()->m_side` and `((INetSyncS*)GetLocalObject(0xab0440ba))->Start()` are not tested either. A g_CampaignMode outside 0..3 then leaves `path` uninitialised in CGameInfo::SetCrewConfig (game/gameinfo.cpp:4526-4535: a switch with no default before `CreateIniData(path)`).
- **Trigger:** a boat list with no entries (CSubTypeList::Fill finds no playable boat: data mods) when the game starts, or GB-04's missing local player.
- **Effect:** CTD on the starting machine, or a crew config loaded from a garbage path.
- **Fix:** if `!e` (or m_campaign is out of range), show the error box and return. Test GetLocalPlayer and GetLocalObject. In SetCrewConfig, add a `default: return;`. Normal starts are unchanged.
- **Test:** a native harness with an empty m_lines.
- **Notes:** none.

<a id="gb-09"></a>
### GB-09: LAN lobby Action dereferences the session state right after finding it NULL

- **Verdict:** confirmed (needs Multiplayer.act problems)
- **Cause:** CPageNetLobby::Action (SH3/Pages/PageNetLobby.cpp:168-186): `INetState* state = NetStateH(); if (!state) Open(m_escPage, 0); switch (state->GetStatus())`. There is no return after Open.
- **Trigger:** the LAN lobby shown while the multiplayer master has no state object (Multiplayer.act missing or failed to create its page).
- **Effect:** CTD instead of going back.
- **Fix:** `if (!state) { Open(m_escPage, 0); return; }`.
- **Test:** a native harness with NetStateH returning NULL.
- **Notes:** the line numbers are 168-186 in the current source (the audit says 196-214).

<a id="gb-10"></a>
### GB-10: Navigation map page uses GetMapView(0x23) without a NULL test (attack map: the same with 0x25)

- **Verdict:** confirmed (mods only)
- **Cause:** CPageNavigationMap::ResetAlpha (SH3/Pages/PageNavigationMap.cpp:55-65) does `m_map = GetMapView(0x23); ... m_map->Reset(); m_map->Show();`, and Action (240-250) and the Message handlers call `m_map->ResetView/Track/Action` and the zoom or tool calls unchecked. GetMapView (Menu/NavMap.cpp:731-744) returns 0 when no view with that id exists. Draw and Refresh do test m_map. PageAttackMap has the same pattern with 0x25.
- **Trigger:** a Maps.cfg (mod) without the Navigation_map / Attack_map view (see UI-20). Stock has both.
- **Effect:** CTD when the player opens the navigation map (F5) or the attack map.
- **Fix:** in ResetAlpha, `if (!m_map) return;` after MenuPage::ResetAlpha/Show, and return early from Action and Message when m_map is NULL.
- **Test:** a native harness with GetMapView returning NULL, or in-game with a crafted Maps.cfg.
- **Notes:** none.

<a id="gb-14"></a>
### GB-14: Multiplayer master tested after (or never before) its use

- **Verdict:** confirmed (needs a missing Multiplayer.act)
- **Cause:** GetMultiplayerMaster/NetStateS return NULL without the Multiplayer.Master class, and these sites call through the result unchecked, often next to a test of the same pointer: PageNetMain::ResetAlpha (`if (master) {...} master->SetHost(1);`, PageNetMain.cpp:189-195) and Refresh (`GetMultiplayerMaster()->Shutdown()`, 212). PageNetSession::ResetAlpha (`if (inst) inst = ...CreateInstance(...); inst->Update(0);`, 596-599), Action (765) and Refresh (`state->GetStatus()`, 430-431). PageNetFinal ResetAlpha, PageNetLobby join (SetHost) and PageIngameOptions ResetAlpha are as listed in the audit.
- **Trigger:** Multiplayer.act missing or its class not registered (stripped installs, our DLL rebuild in progress). Note that single-player PageGame::ResetAlpha (PageGame.cpp:507, 584) also calls `GetMultiplayerMaster()->GetMode()` unchecked, so without Multiplayer.act the game already crashes at mission start: these pages are not the first failure.
- **Effect:** CTD when the in-game options page or a net page opens.
- **Fix:** return early (or treat the mode as 0) on NULL at each site, including PageGame and SubCmd::Reset (UI-26), if running without Multiplayer.act is a goal. Otherwise this is only hardening.
- **Test:** a native harness with GetRuntimeClass("Multiplayer.Master") returning NULL.
- **Notes:** overlaps UI-26.

<a id="gb-15"></a>
### GB-15: Unchecked control lookups and list models in the pages of this pass (menu-ini mods)

- **Verdict:** confirmed (menu-ini mods only)
- **Cause:** FindByID results stored and dereferenced without a test, for example CPageSettingsMenu::SaveScrollOrigin (PageSettingsMenu.cpp:20-32: `m_highlight->m_state = 0`, `((MenuButton*)m_gameplay)->m_124 = 13`). CPageRadioMessages::Action (PageRadioMessages.cpp:174-184) uses m_weatherButton, m_forecastButton, m_list1 and m_list2 and only tests them a few lines later (186-206). The other sites are as the audit lists them (PageSettings, PageNetSessionSettings, PageNetLogin, PageNetFinal, PageNetSession, PageNetClassament/Results/Lobby m_model when the list box is missing, PageIngameOptions).
- **Trigger:** a menu_1024_768.ini (mods or other layouts) that lacks one of these ids. The stock ini has them.
- **Effect:** CTD when the page is built (SaveScrollOrigin at start-up) or opened.
- **Fix:** test each pointer at use (or in SaveScrollOrigin, disable the page and log the missing id). No change with a complete ini.
- **Test:** a native harness per page with FindByID returning NULL, or in-game with a stripped ini.
- **Notes:** same class as UI-33, UI-35 and UI-41 (Init).

<a id="sh3b-11"></a>
### SH3B-11: Patrol report crashes on an equipment path without '/'

- **Verdict:** milder than the entry
- **Cause:** `CPagePatrolHist::ShowPatrol` (PagePatrolHist.cpp:164-169, 0x462500) does `sprintf(name, "%s", strrchr(PH_REC(index).m_e0[0], '/') + 1); name[strlen(name) - 4] = 0;` for any value other than "NULL" (case-insensitive). With no '/' strrchr returns NULL and `%s` is given address 1 (AV in sprintf); with a remaining name shorter than 4 characters `name[-1..-4]` is written (stack, before `name[0x800]`).
- **Trigger:** `m_e0[0]` is the conning-tower emblem file. The game only ever writes it as `"data/emblems/subemblems/flotillas/%s.tga"` or `"data/emblems/subemblems/%s.tga"` (PageUboat.cpp:1380-1382) or "NULL", and stores it in Careers.cfg as `E01`; the Flotilla.cfg path does not reach it directly (ScanEmblems strips it to a base name). So only a hand- or tool-edited career file (an E01 value with backslashes, without '/', or empty-but-not-"NULL", which the ini reader would return as "") reaches it. Stock data: unreachable. An empty E01 value: `strcmpi("", "NULL") != 0`, strrchr gives NULL: CTD.
- **Effect:** CTD when the patrol is shown in the logs (patrol report) page; the stack write case only for a name like "a/b".
- **Fix:** `const char* s = strrchr(v, '/'); if (!s) s = strrchr(v, '\\'); s = s ? s + 1 : v;` then strip the extension only if `strlen >= 4` (or at the last '.'). Same output for every game-written value.
- **Test:** native unit test of the name extraction with "x.tga", "", "a\\b.tga", "data/emblems/subemblems/U.tga"; or emucheck of 0x462500 with a crafted record.
- **Notes:** the same pattern is in PageCareerHist.cpp:137-141 (career history page), not in this list; fix both together.

<a id="sh3b-17"></a>
### SH3B-17: Museum ShowUnit dereferences unchecked platform and template unit

- **Verdict:** confirmed (mods only)
- **Cause:** `CPageMuseum::ShowUnit` (PageMuseum.cpp:427-464, 0x467b40): `plat = platforms->FindPlatform(unit->m_name, type)` is followed by `int t = plat->m_eType` with no NULL test; the template search keeps `sea` (types 0..105 and 200..203) and `air` (300..306, the names are swapped in the source) at NULL when the museum mission has no non-commander unit of that kind, and `new CUnit(sea)` / `new CUnit(air)` copy-constructs from NULL.
- **Trigger:** a library/roster unit whose platform is not found, or a replaced data/Museum/Museum.mis without one of the two template kinds. Stock Museum.mis has both (Unit 2 type 301, Unit 3 type 102, both Commander=0), so stock data is fine.
- **Effect:** NULL read: CTD when such a class is shown.
- **Fix:** `if (!plat) return;` and `if (!src) return;` before `new CUnit(src)`. The stock path is unchanged.
- **Test:** emucheck of 0x467b40 with a mission object lacking a land template; or a crafted Museum.mis (in-game).
- **Notes:** none.

<a id="sh3b-34"></a>
### SH3B-34: ScanEmblems: NULL strrchr on the flotilla emblem path, ext[5] overflow, no flotilla emblem with an empty folder

- **Verdict:** confirmed (mods / user files only)
- **Cause:** `CPageUboat::ScanEmblems` (PageUboat.cpp:1126-1156, 0x45a320): `strcpy(name /*52*/, strrchr(FLOTEMBLEM, '/'))` and `strcpy(ext /*5*/, strrchr(FLOTEMBLEM, '.'))` copy from an unchecked strrchr result; in the scan loop `strcpy(ext, strrchr(fd.name, '.'))` copies any extension, which can be longer than 4 characters because `*.tga` also matches long names through their 8.3 alias (e.g. "x.tgabak"); and `CUboatEquip` copies the name into `m_name[0x48]` (PageUboat.h:35-41) unbounded. When `data/emblems/subemblems/*.tga` finds nothing, `if (h == -1) return;` skips the flotilla emblem as well.
- **Trigger:** Flotilla.cfg `Emblem%d` without '/' or without '.' (all stock entries are "data/Emblems/SubEmblems/Flotillas/<n> flotilla.tga"); a user file in subemblems with a 5+ character extension that starts with "tga", or a name of 72+ characters; an empty subemblems folder (stock has 43 files). Only reached at the renown ranks that unlock emblems.
- **Effect:** NULL read in strcpy: CTD on the emblem tab; small stack overrun of `ext` (a few bytes into the adjacent locals); heap overrun of a 0x58-byte CUboatEquip for very long file names; with an empty folder the flotilla emblem is not offered (no crash: the list is empty, so InstallEquip's "last entry" has nothing to misread).
- **Fix:** test both strrchr results (fall back to the whole string / no extension), bound the copies (`_snprintf` into `ext`, `name` and `m_name`), and only skip the folder scan, not the flotilla entry, when nothing is found. Stock behaviour unchanged except that an empty folder now still offers the flotilla emblem (only in that broken state).
- **Test:** emucheck of 0x45a320 with a crafted flotilla emblem string ("x" and "a\\b.tga") and a temp folder holding "x.tgabak"; native unit test of the name split.
- **Notes:** the entry's "picks a normal emblem" for the empty-folder case is wrong: there are no normal emblems then; the flotilla emblem is just missing.

<a id="sh3b-45"></a>
### SH3B-45: Net sync page: unchecked player list and network unit index

- **Verdict:** confirmed (low likelihood)
- **Cause:** `HandleMessage` (PageNetSync.cpp:381-384): `players = GetNetPlayers(); p = players->GetPlayer(msg->m_world);` with no test, although GetNetPlayers (371-378) returns 0 when there is no master or local object. `Action` (322-330): `((CSyncMission*)m_7ec)->m_units[p->m_unit]` with `p->m_unit` from the session's player info and no range check.
- **Trigger:** a chat message processed while the session's local object is already gone (teardown), or a peer announcing a unit index outside the mission's units (modified client, or mismatched missions). Rare.
- **Effect:** NULL read (CTD) or an out-of-range read of a unit pointer, then a call through it (CTD).
- **Fix:** `if (!players) return true;` and `if (p->m_unit < 0 || p->m_unit >= unitCount) continue;`. No change in normal play.
- **Test:** emucheck of 0x486270 with GetMultiplayerMaster returning no local object; native test of the range check.
- **Notes:** none.

<a id="sh3b-47"></a>
### SH3B-47: Crew bar text builder: unaccounted strcats and strlen of a possibly NULL string

- **Verdict:** milder than the entry (overflow unreachable; the NULL case needs a truncated string file)
- **Cause:** `CPageLayout::UpdateCrewBar` (PageLayout.cpp:494-530, 0x47bb50) budgets `m_190[0x400]` with `left`, does not count `" `T68`"` and keeps appending `": "` and `" `T68`"` after `left` is used up; `strlen(g_MenuStrings.GetString(id + 0x816))` faults when the id is past the string table (`GetString` returns 0, menumanagers.cpp:656-661).
- **Trigger:** the only caller (line 830) passes `lines = 4`, so at most four groups (each `m_count >= 1`) are formatted, and every counted append is over-counted (16 for a 13-byte colour code, 16 for the 6-byte tab, 17 for the 1-byte newline), which more than covers the 6 uncounted bytes per group. Overflowing 1 KB would need group names of about 200 characters. The NULL string needs an order id with no `0x816 + id` entry, i.e. a menu text file with fewer strings than the game expects (truncated or old translation).
- **Effect:** NULL `strlen`: CTD in the HUD crew bar; no realistic overflow.
- **Fix:** treat a NULL string as "" (shared helper, see SH3B-52) and count every append in `left` (or use a bounded append). Text unchanged for stock data.
- **Test:** native test with a string table of fewer entries; emucheck of 0x47bb50 with long names to show the bound holds.
- **Notes:** if a group with `m_count == 0` existed the loop would run over all groups; not seen.

<a id="sh3b-48"></a>
### SH3B-48: Interior screens: strcpy into the finder object before its NULL test; command name not checked

- **Verdict:** milder than the entry
- **Cause:** `CPageInterior::SetupScreen` (PageInterior.cpp:108-120, 0x4747a0): `finder = sRuntimeClass::Create("Focusable3DObj", ...); strcpy((char*)finder + 0x44, SH3Commands::GetCommandName(view->GetCommand())); ... if (finder) delete finder;`. `GetCommandName` (sh3commands 241-244) is `return s_cmdNames[CMD_ID(cmd)];` with no range test.
- **Trigger:** "Focusable3DObj" is a class registered by the engine, so Create does not fail in a normal install (the NULL-before-test is theoretical). A map view whose command id is not a defined command (modded data/menu/cfg/Maps.cfg) gives an out-of-range `s_cmdNames` read, which can be NULL or garbage.
- **Effect:** strcpy from NULL/garbage: CTD when entering an interior station that has that map screen.
- **Fix:** test `finder`, and bound `CMD_ID(cmd)` in GetCommandName (return "" or NULL and skip the screen). Stock unchanged.
- **Test:** emucheck of 0x4747a0 with a view returning an invalid command id.
- **Notes:** none.

<a id="sh3b-50"></a>
### SH3B-50: Single mission page: unit entry used without a NULL test

- **Verdict:** confirmed (user-made missions only)
- **Cause:** `CPageSingleMission::LoadMission` (PageSingleMission.cpp:145-148, 0x4547f0) and `Message` (213-215, 0x454900): `e = m_unitList.Get(m_units->m_sel); GetYearPeriod(e->m_year, e->m_cfg)`; `CReplayList::Get` returns NULL for an empty list or `sel = -1`.
- **Trigger:** a single mission (user-made or from a mod) whose unit list for the player has no selectable entry, while the unit list control is visible (`m_units->m_state`). Stock missions all have a player boat.
- **Effect:** NULL read: CTD when the mission is selected.
- **Fix:** `if (e) ...` around both uses (leave the period text unchanged when there is no entry). Stock unchanged.
- **Test:** emucheck of 0x4547f0 with an empty unit list.
- **Notes:** none.

<a id="sh3b-52"></a>
### SH3B-52: Menu strings used with strcpy/strlen without NULL handling

- **Verdict:** confirmed (damaged/old string files or out-of-range ids only)
- **Cause:** `CMenuStrings::GetString` (menumanagers.cpp:656-661) returns 0 for `i >= m_count`; ids inside the range never give NULL (Load fills every slot with `GetPrivateProfileStringPtr(..., "")`). The listed sites pass the result to `strcpy`/`strlen` (PageNavalAcademy.cpp:101 `strcpy(m_courseNames[i], MenuStr(score + 0x582))`, PageTransfer.cpp FillFlotillas/Message `strcpy(..., MenuStr(m_ids[i]))`, PageLayout.cpp:514, PageMain.cpp:258), while `sprintf("%s", NULL)` elsewhere prints "(null)" in msvcrt.
- **Trigger:** a menu text file with fewer entries than the ids used (truncated, or an old translation for a newer data set), or ids past the table (flotilla string ids from a modded Flotilla.cfg, exam grades outside the expected range). Stock files: all ids exist.
- **Effect:** NULL read in strcpy/strlen: CTD on the academy, transfer, main page or HUD.
- **Fix:** a `MenuStrSafe(id)` helper that returns "" for NULL, used at these sites. Stock text unchanged.
- **Test:** native unit test of the helper; emucheck of 0x466f00 with a short string table.
- **Notes:** the same sites `strcpy` localized strings into fixed buffers (e.g. `m_courseNames`, `m_names[8][50]`); long translations are a separate overflow class (compare SH3B-12/19).

<a id="gd-06"></a>
### GD-06: CReportCamera::Message strcmp's a NULL EscapeEventName on any follow-path event

- **Verdict:** confirmed (code); unreachable with stock data
- **Cause:** `CReportCamera::Message` (ReportCamera.cpp:93-102, 0x10008830): `if (!strcmp(m_szEscapeEvent, (char *)p1)) StartEscape();`; `p1` is tested, `m_szEscapeEvent` (0 from the constructor, line 71, until the EscapeEventName property is loaded) is not.
- **Trigger:** a ReportCamera without EscapeEventName on an object whose FollowPath fires a waypoint event. ReportCamera is not used by stock data (see GD-05); mods only.
- **Effect:** NULL read in strcmp: CTD.
- **Fix:** `if (m_szEscapeEvent && !strcmp(m_szEscapeEvent, (char *)p1))`. Behaviour-neutral.
- **Test:** emucheck of 0x10008830 with `m_szEscapeEvent = 0`.
- **Notes:** none.

<a id="gd-10"></a>
### GD-10: SphericalMove::Action's guard dereferences a NULL parent

- **Verdict:** confirmed (practically unreachable)
- **Cause:** `CSphericalMove::Action` (Spherical.cpp:84, 0x1000a6a0): `if (!obj || (!obj->parent && obj->parent->geometry)) return;` reads `obj->parent->geometry` exactly when `obj->parent` is NULL; when a parent exists the second term is always false, so the guard never returns for a parent without geometry.
- **Trigger:** a SphericalMove on a camera object without a parent. In stock Cameras.dat the SphericalMove cameras are children of the camera hierarchy, so the object always has a parent.
- **Effect:** NULL read: CTD (if reached).
- **Fix:** `if (!obj || !obj->parent) return;`. Do NOT use the "intended" `!obj->parent || !obj->parent->geometry`: it would change today's behaviour for a parent without geometry (the code currently runs on), i.e. a gameplay-visible camera change.
- **Test:** emucheck of 0x1000a6a0 with `target->parent == 0`.
- **Notes:** none.

<a id="gd-16"></a>
### GD-16: FreeMove: jump-to-object reads the reference object's geometry unchecked and keeps it as a raw pointer

- **Verdict:** unsettled
- **Cause:** `CFreeMove::Initialize` (FreeMove.cpp:100-108, 0x10006e70): `m_vPos[1] = FM_MAX(1.0f, FLD(float, m_pRef->geometry, 0x80) + ...)` with no test of `m_pRef->geometry`; `m_pRef` is stored raw by 0xCE48E007 (140-142) and reused by every later 0xCE48E005 with p1 != 0.
- **Trigger:** the stock sender of 0xCE48E007 is CUnitPicker::Pick (Menu/UnitPicker.cpp:345: the clicked unit's object `m_4->m_2c`, or 0); FreeMove is in stock Cameras.dat. Whether a pickable unit's object can lack geometry, and whether the picker re-sends 0 before a unit object is deleted, was not established.
- **Effect:** if reached: NULL read (CTD) when the free camera jumps to an object without geometry, or a read of a deleted object on re-activation.
- **Fix:** test `m_pRef->geometry` (use the object position alone when missing); hold `m_pRef` through an sAutoPointer that clears it when the object dies. Normal jumps unchanged.
- **Test:** emucheck of 0x10006e70 with a reference object without geometry; in-game: free camera on a sunk ship that is then removed.
- **Notes:** shares the target-lifetime question with GD-24 (same sender).

<a id="gd-19"></a>
### GD-19: Map materials are used without NULL tests (missing Maps.cfg entries or unloadable TGAs crash the map)

- **Verdict:** confirmed (mods / missing files)
- **Cause:** LoadMapMaterials leaves `g_pMapBackground[i]` NULL for a missing key, and `LoadMapMaterial` (NavMap.cpp:1568) wraps a failed `LoadTgaTexture` in a material with `textures[0] = NULL`. DrawSymbol (947, `g_pMapBackground[5]->textures[0]->width`), DrawMarker (992, `[6]`), DrawScale (1011, `[3]`), DrawRuler (1667, `[3]`) and AddMask (1658, `mat->textures[0]->width`) read through both without tests.
- **Trigger:** a modded data/menu/cfg/Maps.cfg missing Mat3/Mat5/Mat6, or a TGA that fails to load (missing or unsupported format). Stock Maps.cfg defines Mat0..Mat8 with existing files.
- **Effect:** NULL read: CTD when the map is drawn.
- **Fix:** substitute a 1x1 white texture/material at load time when the key or file is missing (one place), or test material and texture in each draw function and skip the element. Stock unchanged.
- **Test:** emucheck of the draw functions with `g_pMapBackground[5] = 0`; crafted Maps.cfg without Mat5.
- **Notes:** related UI-43 (the same loader's sscanf).

<a id="sh3a-07"></a>
### SH3A-07: Career history page crashes on an emblem path without '/' or shorter than 4 characters

- **Verdict:** confirmed (damaged / hand-edited Careers.cfg only)
- **Cause:** `CPageCareerHist::FillText` (0x00463c00) and the same code in PagePatrolHist: `sprintf(name, "%s", strrchr(m_e0[0], '/') + 1); name[strlen(name) - 4] = 0;` - a value without '/' makes the source pointer `(char *)1`; a tail shorter than 4 characters makes `strlen(name) - 4` negative and writes a 0 before `name[0x100]` on the stack. Only the exact string "NULL" (case-insensitive) is special-cased.
- **Trigger:** the game itself always writes `data/emblems/subemblems[/flotillas]/<name>.tga` (PageUboat.cpp:1380/1382) or "NULL"; a missing key reads as "NULL". Reached only by `E01=` (empty), a backslash path, or a short value from hand edits, tools, or a file truncated by the in-place SaveFile (KNOWN). Low likelihood.
- **Effect:** access violation at address 1 when the career summary / patrol history opens (CTD); short value: one zero byte written up to 3 bytes before `name` (stack, usually harmless).
- **Fix:** `const char *p = max(strrchr(s, '/'), strrchr(s, '\')); p = p ? p + 1 : s;` then cut the extension only if `strlen >= 4` (or at the last '.'). Every game-written path gives the same name as before.
- **Test:** native unit test of the name extraction with "", "abc", "a\b.tga", "data/x.tga"; or emucheck on 0x00463c00 with a crafted m_e0[0].
- **Notes:** same fix in PagePatrolHist.cpp:164-168.

<a id="sh3a-14"></a>
### SH3A-14: Crew figure placement dereferences missing objects (NULL model, missing dummy)

- **Verdict:** milder than the entry (partly mis-located; mods only)
- **Cause:** (1) `CGame::AttachToSlots` (0x00403020): `if (!obj) WriteMessage("NO OBJECT!!!\n");` then `strncmp(obj->name, ...)` - but its only caller `CGame::Message` forwards objects the model library delivers, never NULL in practice. (2) `CGame::AttachModel` (0x00403490): `dummy = slots[index].object->HierarchySweep(<DMY_Binocular01/02>)` is used as `dummy->AddChild(copy)` untested. (3) `CGameSim::CreateFigure` (scene.cpp:399) never returns NULL: the real faults are inside it - `FindOrLoadUnit(...)->Clone()` on a missing head/body file, `fig->m_body->geometry` when no child named "Body", `dummy->child` when no "DMY_Head", `hat->AddChild` with no hat dummy. (4) SetupSlot(active): `slots[index].dummy.Get()->subObjects` untested (the slot's dummy is bound before figures are attached, so normally set).
- **Trigger:** crew / figure mods: a body model without DMY_Binocular01/02 (stock Body01.dat has DMY_Binocular01, body2.dat DMY_Binocular02), without "Body" / "DMY_Head" children, or a missing head/body/extra file. Stock data does not trigger it.
- **Effect:** NULL read, CTD when entering the boat / after barracks changes.
- **Fix:** test `dummy` in AttachModel (skip the binocular); in CreateFigure return NULL when a FindOrLoadUnit result, the Body child or DMY_Head is missing (cleaning up the partial clone), and in AttachSlotModel skip the slot when CreateFigure returns NULL; return early in AttachToSlots when `!obj`. All guards are no-ops for stock models.
- **Test:** in-game only (crafted mod body without DMY_Binocular01), or emucheck on 0x00403490 with a stub HierarchySweep returning NULL.
- **Notes:** the audit's "AttachSlotModel uses the CreateFigure result at once" is not the faulting site; CreateFigure itself must get the checks.

<a id="sh3a-15"></a>
### SH3A-15: CGame::Action calls the multiplayer session without a NULL test every frame

- **Verdict:** confirmed (unreachable in a stock install; reachable through the community-patch SkipActs option) - and wider than the entry
- **Cause:** `CGame::Action` (0x004040f0): `GetMultiplayerMaster()->GetMode() == 1 && GetMultiplayerState()->GetStatus() == 9`. `GetMultiplayerMaster` (MPMaster.h:37) returns NULL when the "Multiplayer.Master" runtime class is not registered (Multiplayer.act not loaded); the `->GetMode()` call then reads the vtable through NULL. `GetMultiplayerState()` is only evaluated after `GetMode() == 1`, i.e. with a live session, so the second NULL is practically unreachable. The MPMaster.h comment "NULL in single player" is wrong: the master exists in single player whenever the act is loaded (otherwise every single-player frame would crash).
- **Trigger:** Multiplayer.act missing / failing to load, or skipped with `[General] SkipActs` in the community-patch build (CP_LOAD_ACT). Stock install: always present.
- **Effect:** CTD on the first menu frame. Note there are 32 unguarded `GetMultiplayerMaster()->` uses (PageGame.cpp x8, PageSaveInGame.cpp x5, SEnvMgr.cpp x4, MisUnits.cpp x3, ...), so guarding only CGame::Action and NetSettings moves the crash elsewhere.
- **Fix:** make one helper `int MPMode() { IMultiplayerSession *s = GetMultiplayerMaster(); return s ? s->GetMode() : 0; }` and use it at every site (and test GetMultiplayerState / GetNetState for NULL in CNetListener ctor/dtor and StartNetGame); or simply refuse to skip Multiplayer.act in SkipActs. With the act loaded the results are identical.
- **Test:** native test in the CP build with Multiplayer.act in SkipActs (game reaches the main menu); emucheck of 0x004040f0 with GetRuntimeClass stubbed to return NULL.
- **Notes:** the decision "SkipActs must not list Multiplayer.act" is the cheapest fix; the full guard set is needed only if skipping it should be supported.

<a id="sh3a-16"></a>
### SH3A-16: WM_CLOSE before CGame exists dereferences g_pGame (NULL)

- **Verdict:** confirmed
- **Cause:** `MainWndProc` (0x00401830): `case WM_CLOSE: if (g_pGame->CanClose()) ...` without the NULL test that WM_ACTIVATEAPP in the same switch has. Main.cpp:275 pumps one `DoFrame()` (message dispatch) before `new CGame` (line 276); Alt+F4 is turned into WM_CLOSE by `DefWindowProcA` in the WM_SYSKEYDOWN/VK_F4 branch. After a successful close `g_Window` is deleted but not set to NULL.
- **Trigger:** Alt+F4 (or a close from the taskbar) queued during Init3DEngine / right after the intro, dispatched by that first DoFrame. Rare (impatient users).
- **Effect:** NULL `this` call in CanClose: CTD instead of a clean exit.
- **Fix:** `if (!g_pGame || g_pGame->CanClose())` (with g_pGame NULL just Close3DEngine / destroy the window), and `g_Window = NULL` after delete. No change once the game runs.
- **Test:** in-game only (Alt+F4 during start-up), or a native harness calling MainWndProc(WM_CLOSE) with g_pGame = NULL.
- **Notes:** none.

<a id="sh3a-60"></a>
### SH3A-60: Unchecked lookups in the barracks page

- **Verdict:** confirmed (menu / boat mods only)
- **Cause:** `UpdateCrew` caches `FindSubObjectByID(0, 0x2e7a6593)` of the player unit at +0x288c and dereferences `->m_damage` untested; `RefreshPage` does `*(int*)(*(char**)(HFindByID(0, 0x2e7a6593, 3, 0) + 0x130) + 0x5c)` untested; `ResetAlpha` (0x00439860) `FindGameObjectB(0x62000000) + 0x108` untested; `UpdateCompartment` calls `g_pSubWeapon->GetSelectionA()` without the test that UpdateWatch (10096) has; `SaveScrollOrigin` (0x43c010) uses every FindByID result untested.
- **Trigger:** a player boat model without the damage controller 0x2e7a6593 (custom boats), a menu set without page 0x62000000 or without one of the barracks control ids (menu mods), or g_pSubWeapon not yet created. Stock data always provides them.
- **Effect:** NULL read: CTD when the barracks page opens or ticks.
- **Fix:** NULL tests with an early return (skip the update / control) at each site. Stock unchanged.
- **Test:** emucheck of each site with the lookup stubbed to NULL; in-game with a menu ini lacking one control.
- **Notes:** the +0x288c cache is cleared when leaving the game (line 11273), so it does not dangle across missions.

<a id="ge-03"></a>
### GE-03: SdPlaylist::Enable / Select index m_ppSounds without testing it (reached every frame from SdSubCtl)

- **Verdict:** confirmed (empty-playlist mods; the update-order case unproven)
- **Cause:** `SdPlaylist::Enable` (SOUND 0x10003c40): `if (!play && m_ppSounds[m_nCurrent])` while `m_ppSounds` is NULL until the first Action has built it and stays NULL forever when `m_nFiles == 0` (Action sets m_bInit and skips the allocation). Message(2) and Action test `m_ppSounds`; Enable does not. `SdSubCtl::Action` (SH3SOUND 0x10007460) calls `m_pInterior->vf16(0)` (Enable(false)) on the "DepthCranks" playlist whenever `m_nFrame != g_nSoundFrame` and the environment is not the interior. Select(-2) gives `(0 - 1) % n = -1`, read as `m_ppSounds[-1]` by the next Action (no caller of Select(-2) exists).
- **Trigger:** an interior model whose DepthCranks playlist has no files (mods), at the first environment change outside the interior; or (unproven) SdSubCtl running before the playlist's first Action. "SoundSource" missing is not possible here because SdPlaylist and SoundSource live in the same Sound.act.
- **Effect:** NULL read, CTD.
- **Fix:** `if (!play && m_ppSounds && m_ppSounds[m_nCurrent])` in Enable; `(m_nNext - 1 + n) % n` in Select(-2). Valid playlists unchanged.
- **Test:** native unit test: SdPlaylist with m_nFiles = 0, Action once, Enable(false).
- **Notes:** the "SoundSource not registered" trigger in the entry cannot happen (same module).

<a id="ge-11"></a>
### GE-11: MenuSound dereferences a failed CreateSoundSource

- **Verdict:** confirmed (unreachable in a stock install)
- **Cause:** `SdMenu::Action` (SH3SOUND 0x10003710): `s = CreateSoundSource(...); if (i == 0) { FLD(bool, s, 0x29A) = false; ... } s->Action(-1.0f);` without a NULL test; `CreateSoundSource` (SHSound.cpp:19) returns 0 when the "SoundSource" class is not registered or CreateInstance fails.
- **Trigger:** Sound.act not loaded (missing file, or skipped through the community-patch SkipActs option) while SH3Sound.act is loaded. Stock: both always present.
- **Effect:** NULL write at the first menu frame: CTD instead of a silent game.
- **Fix:** `if (!s) continue;` (m_pSound[i] stays NULL, which every later user already tests). No change when the sound DLL is present.
- **Test:** native test with GetRuntimeClass("SoundSource") stubbed to NULL.
- **Notes:** same SkipActs exposure as SH3A-15; the cleaner policy is to not allow skipping Sound.act while SH3Sound.act is loaded.

<a id="ge-13"></a>
### GE-13: SdAmbient's local rain test uses the player unit without a NULL test

- **Verdict:** milder than the entry (no stock scene known to reach it)
- **Cause:** `SdAmbient::Action` (SH3SOUND 0x10002330): `InRainArea(camera pos, FLD(sObject *, owner, 0x7F8))`; `InRainArea` (0x10001e20) reads `area->geometry` first. SHSound tests the same field before use (SHSound.cpp:205/248).
- **Trigger:** camera above water (g_nAmbientEnv == 1), the sky's rain flag (+0x404) set, and no player unit at CGameSim+0x7F8. Every mission and career scene has a player unit; the museum has none but its Museum.mis has Precip=0 / PrecipRand=0. So only special/mod scenes without a player boat but with rain, or a frame during teardown.
- **Effect:** NULL read, CTD.
- **Fix:** `sObject *p = FLD(sObject *, owner, 0x7F8); if (p) rain = InRainArea(..., p);`. No change when a player unit exists.
- **Test:** native unit test of SdAmbient::Action with owner+0x7F8 = NULL and a raining sky stub.
- **Notes:** none.

<a id="ge-20"></a>
### GE-20: vertex/pixel shader Load dereferences the error buffer that D3DXAssembleShader may not create

- **Verdict:** milder than the entry
- **Cause:** `sVertexProgram::Load` (KERNEL 0x10016c60) and `sPixelShader::Load` (0x10016fd0): on a failed `D3DXAssembleShader`, `strlen((char *)errors->GetBufferPointer())` with `errors` possibly NULL (D3DX leaves it NULL for D3DERR_INVALIDCALL / E_OUTOFMEMORY).
- **Trigger:** every shader is a string compiled into the DLLs (ShipWakeRender, SunHalo, Terrain, WaterObject, FastParticleGenerator, BumpMap), not a data file, so "a missing or empty shader file in a mod" cannot happen. Only an out-of-memory failure inside D3DX, or a binary-patched DLL with broken shader text that fails without an error buffer.
- **Effect:** NULL read, CTD at device/scene set-up.
- **Fix:** `if (errors) { copy } else { copy a fixed "D3DXAssembleShader failed" text }`. No change when assembly succeeds or reports errors.
- **Test:** native unit test with D3DXAssembleShader hooked to return E_OUTOFMEMORY without errors.
- **Notes:** none.

<a id="krn-02"></a>
### KRN-02: texture-data chunk tests `pendingTex` instead of `*pendingTex` after NewTexture

- **Verdict:** milder than the entry
- **Cause:** Kernel/Load.cpp cEngAnswer::Answer case 3: `*pendingTex = NewTexture(...); if (!pendingTex) break; (*pendingTex)->refcount++;`. pendingTex is a slot pointer (`&m->textures[n]` or `&NullTextureSlot`) and is never 0 here (case 3 breaks earlier when it is), so the test is dead; when NewTexture returns 0, `(*pendingTex)->refcount` dereferences NULL. NewTexture (KernelImpl_Load.h:29) returns 0 only for `tf == 12` when `CheckDeviceFormat(..., D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_TEXTURE, AutoDepthStencilFormat)` fails.
- **Trigger:** TexFormat 12 is not a compressed (DXT) format as the audit says: TEXMGR_dx.CPP:159 and MakeActive (`(texFormat & 0x3f) == 12` -> `d->depthTex`) show it is a depth texture. So the path needs a material/layer chunk whose format word (`d[5]` / `d[7]`, `>> 8`) is 12 with embedded texture data, on a device that cannot create the depth format as a texture. No exporter writes embedded pixel data for a depth texture; reachable only with a damaged or deliberately odd .dat. Very unlikely in stock or common mods.
- **Effect:** CTD while loading the model (NULL+refcount offset write).
- **Fix:** `if (!*pendingTex) { pendingTex = 0; break; }` (also clears NullTextureSlot use). Non-faulting cases unchanged.
- **Test:** emucheck harness on Answer (0x100078a0) case 3 with a crafted material chunk (format 12 << 8) followed by a type-3 chunk and a stubbed pD3D->CheckDeviceFormat returning failure; original faults, fixed returns normally.
- **Notes:** the audit's "device refuses DXT" trigger is wrong; it is the depth-texture capability test. Related KRN-04 (same texture path).

<a id="krn-06"></a>
### KRN-06: Answer case 10 sub-object controllers: Create() result used unchecked

- **Verdict:** milder than the entry
- **Cause:** Kernel/Load.cpp Answer chunk 10, `case 1002: case 1007..1011` (sub-objects): `c = sRuntimeClass::Create(data + 0x11, list, (unsigned int)world, 0); memcpy(c->ID, data, 8);` with no `if (!c)`; the 1001 and "any" branches have `if (!c) return 0;`. GetRuntimeClass already succeeded for this name (`n > 7` maps `n = rc->category`), so Create (Runtime.cpp:90) can only return 0 when the class's `CreateInstance` returns 0.
- **Trigger:** a plugin (.act/.dll) runtime class of a sub-object category whose CreateInstance returns 0. CreateInstance implementations are `new X(list)`; they return 0 only on allocation failure (and then EngAlloc usually faults first, KRN-10). So practically only out of memory or a buggy third-party plugin.
- **Effect:** CTD (write to NULL + ID offset) while loading the scene.
- **Fix:** `if (!c) return 0;` before the memcpy, as in the sibling cases. No effect when c is valid.
- **Test:** emucheck harness on Answer (0x100078a0) with a registered stub runtime class whose CreateInstance returns 0 and a crafted chunk-10 record of that class.
- **Notes:** the trigger is narrower than the audit implies; cheap hardening, keep it in the batch.

<a id="krn-07"></a>
### KRN-07: unchecked D3D resource creation (render targets, screen copies, draw-list buffers)

- **Verdict:** confirmed
- **Cause:** Kernel/TEXMGR_dx.CPP sTexture::Load (0x10019910), DataFormat 6: `pD3DDevice->CreateTexture(..., D3DPOOL_DEFAULT, (IDirect3DTexture9 **)&d->tex, 0); ((IDirect3DTexture9 *)d->tex)->GetSurfaceLevel(0, &s);` (and the cube variant), then `s->GetDesc(&desc); s->Release();` with `IDirect3DSurface9 *s;` uninitialised and no HRESULT test; the format `f` from ChooseFormat can be 0 and is passed on. OTLENG_dx.CPP ResetDevice and sGeometry::CreateDrawList / sPointSpriteGeometry::CreateDrawList do `CreateVertexBuffer/CreateIndexBuffer(..., &dl->vb, 0); dl->vb->Lock(...)` unchecked.
- **Trigger:** E_OUTOFMEMORY / D3DERR_OUTOFVIDEOMEMORY / INVALIDCALL on creation: VRAM exhaustion (high-resolution texture mods, the modernization build's larger back buffer and MSAA), a format the driver refuses for render targets, creation while the device is lost. Hardware/driver dependent, uncommon on modern GPUs, but DEFAULT-pool targets are re-created at every reset.
- **Effect:** CTD: a call through NULL `d->tex` (D3D clears the out pointer on failure), then through the uninitialised `s`; for buffers a Lock through NULL.
- **Fix:** test each HRESULT; on failure keep `d->tex = 0` / `dl->vb = 0`, set `dataSize = 0`, skip GetSurfaceLevel/GetDesc/Lock and return false (MakeActive already tolerates a NULL texture; the draw-list draw path needs a `dl->vb` test). Initialise `s = 0`. Successful creates behave as before.
- **Test:** native unit test with a fake device whose CreateTexture/CreateVertexBuffer fail; emucheck of 0x10019910 with a stub device returning E_OUTOFMEMORY (the original calls through 0).
- **Notes:** related KRN-01 (same reset path) and K-SetRenderTarget (a target with a NULL texture then reaches SetRenderTarget). Our MultiSample module should get the same checks.

<a id="krn-10"></a>
### KRN-10: EngAlloc crashes on allocation failure and returns NULL for size 0

- **Verdict:** confirmed (the exact failure mode of `_msize(NULL)` is unsettled, it is a crash either way)
- **Cause:** Kernel/Object.cpp EngAlloc (0x1000c5b0): `void *p = 0; if (size) allocsize += _msize(p = malloc(size)); return p;`. When malloc returns NULL, `_msize(NULL)` is called (msvcr71: HeapSize on NULL: an access violation in ntdll or (SIZE_T)-1 added to allocsize, depending on the heap). Size 0 returns NULL instead of a unique pointer. All Kernel `new`/`new[]`, and the plain operator new that d3dx9 code uses, go through it.
- **Trigger:** out of memory / address-space exhaustion in a long session (32-bit process, large texture mods); size 0 from data with zero counts (KRN-09, empty geometry arrays).
- **Effect:** OOM: a fault inside the allocator, or a NULL return that unchecked callers dereference; CTD in both cases, with a misleading crash site. Size 0: a NULL that callers use as a block (KRN-09).
- **Fix:** `void *p = malloc(size ? size : 1); if (p) allocsize += _msize(p); return p;`. Non-OOM, non-zero allocations are identical; size 0 now returns a 1-byte block that callers never index for count 0.
- **Test:** native unit test: EngAlloc(0) != NULL; EngAlloc(0xFFFFFFF0) returns NULL without faulting; emucheck of the original with malloc stubbed to NULL shows the _msize call.
- **Notes:** does not by itself prevent OOM crashes (callers still do not test) but moves the fault to the real caller in dumps. Check that EngFree's allocsize accounting tolerates NULL.

<a id="krn-12"></a>
### KRN-12: geometry stripped to its draw list keeps numFaces with faceIndices/faces = NULL

- **Verdict:** confirmed (reachability depends on the collision model data)
- **Cause:** Kernel/Load.cpp sObject::Load (0x10009600), the `(GEO_FLAGS(geometry) & 3) == 3 && geometry->_unk_0xa0 && !geometry->source` branch deletes vertices, normals, faceIndices, faces, texCoords etc. and sets `numTexCoords = 0; numVertices = 0;` but not `numFaces = 0` (faceFlags is kept). Utils/Geometry.cpp IntersectSphereMesh (0x100051a0) loops `for (i = 0; i < geom->numFaces; i++)` and calls FaceOutside (which reads `geom->faceIndices[i][k]`) and `int *f = geom->faceIndices[i]` without testing faceIndices; sGeometry::RayIntersect does test it.
- **Trigger:** the only caller is SH3Collisions RestrictMovement::Push (RestrictMovement.cpp:121), on `m_pModel->geometry`, the collision model named by the controller's "Model" property. It crashes only if that model's geometry was loaded with flags 3 (draw-list only, no source). A collision mesh is normally a separate, non-optimised geometry; a mod that points RestrictMovement at a render mesh (or exports the collision mesh with the draw-list flags) reaches it. Stock: not settled (needs the flags of every RestrictMovement model).
- **Effect:** CTD: NULL read in FaceOutside (`faceIndices[i]` with faceIndices = NULL) on the first collision test.
- **Fix:** set `geometry->numFaces = 0` in the strip branch only if no other code needs it; safer: keep numFaces (sObject::Load of a second instance reads `faceFlags[numFaces - 1]`) and add `if (!geom->faceIndices || !geom->vertices) return false;` at the top of IntersectSphereMesh (and FaceOutside's callers). Stock geometry with face data is unaffected.
- **Test:** native unit test: IntersectSphereMesh on a sGeometry with numFaces = 10, faceIndices = NULL returns false; emucheck on UTILS 0x100051a0 with the same object shows the original fault.
- **Notes:** setting numFaces = 0 as the audit suggests would change sObject::Load for later instances sharing the geometry (the `geometry->numFaces` test skips the material set-up), i.e. could change rendering: prefer the test in IntersectSphereMesh.

<a id="krn-21"></a>
### KRN-21: DeleteSection leaves a nameless node in the list; FindSection's successor shortcut runs strcmp(NULL)

- **Verdict:** confirmed (the crash needs a specific lookup order; the dead-node pile-up is certain)
- **Cause:** FileManager/IniFile.cpp DeleteSection (0x10005a80) erases the map entry and frees `name`, entries and comment, setting `s->name = 0`, but leaves the node, with its old `hash`, linked in `m_pSections`. FindSection's second fast path `s = m_pLastSection->next; if (s && s->hash == h && !strcmp(s->name, buf))` lacks the `s->name &&` test the first path has.
- **Trigger:** DeleteSection("X"), then a lookup that makes the section just before the dead node the current one, then a lookup of "X" (or any name with X's hash): strcmp(NULL, buf). Callers: CampaignUtils.cpp:354 LoadPlayerSubmarine (deletes and immediately re-creates PLAYER_SUBMARINE; the re-created node is appended at the end, the dead node stays where the old one was) and PageLoadCareer.cpp:75-97, 529-595 (deleting careers/patrol sections from careers.cfg, patrols, sub files). Reaching the crash needs a section before the dead node to be looked up immediately before X; with LoadPlayerSubmarine the file has to contain another section before PLAYER_SUBMARINE. Possible, not common.
- **Effect:** CTD (strcmp on NULL). Independently, each DeleteSection leaves a 0x14-byte node that SaveFileAs writes out as an empty "[]" or blank line (depending on SaveFileAs's NULL handling), so files grow blank lines on every delete.
- **Fix:** in DeleteSection unlink the node from `m_pSections` (keep a prev pointer) and free it; add `s->name &&` to the successor test (one-line guard, sufficient alone against the crash). Non-deleted sections behave identically.
- **Test:** native unit test: file "[A]\n[X]\n", DeleteSection("X"), SetPrivateProfileString("X", ...), GetPrivateProfileString("A", ...), GetPrivateProfileString("X", ...): original faults in strcmp; then SaveFile and compare the output (no blank section with the fix).
- **Notes:** check what SaveFileAs writes for a nameless node before deciding whether the saved files change (if they contain an empty line today, the fix removes it: no gameplay effect). Related KRN-20, KRN-22.

<a id="krn-32"></a>
### KRN-32: utl::CString(const char *) with NULL calls strcpy(buf, NULL)

- **Verdict:** confirmed (code); no NULL-passing caller identified
- **Cause:** Utils/CString.cpp CString::CString(char const *) (0x10003ab0): `m_nSize = s ? strlen(s) + 1 : 1; ... m_pBuf = EngAlloc(m_nSize); if (m_pBuf) strcpy(m_pBuf, s);`: the size handles NULL, the copy does not.
- **Trigger:** any caller constructing a utl::CString from a NULL char pointer (e.g. a missing ini value or a GetString lookup that returned NULL). Not traced exhaustively; rare.
- **Effect:** CTD in strcpy (read from NULL).
- **Fix:** `if (s) strcpy(m_pBuf, s); else m_pBuf[0] = 0;`. Non-NULL behaviour unchanged.
- **Test:** native unit test `utl::CString c(NULL);` gives "" (original faults).
- **Notes:** the same pattern may exist in CString::operator=(const char *) and Append; check them in the same change.

<a id="krn-42"></a>
### KRN-42: CPlaylist calls through track slots that can be 0, -1, or without a loaded sound

- **Verdict:** confirmed (the mode-2 paths are reached in stock by SH3Sound's gramophone playlist)
- **Cause:** Sound/Playlist.cpp: (1) Message case 5 (0x10002970) runs `snd[m_nCurrent]->IsEnded()` with no slot test; the slot is -1 or 0 while a mode-1 thread has not finished, or 0 after PrepareSound failed (`m_pSoundClass->New` returned 0). (2) IsLoaded (0x10001cb0) and WaitLoaded (0x10001d60) in mode 2 read `s->m_pSound->m_n178` with no `m_pSound` test; m_pSound is 0 only when the sound system is off (`!g_bSoundOK`, SSource.cpp:397-401). (3) Action's 0x80 branch and Decode (mode 2) call `s->m_pSound->m_pStream->GetPlayed()/Decode()` when `!m_bStreamed`; a track whose file could not be opened or whose buffer creation failed has `m_pStream = 0` (Sound.cpp:534-540, 583-587) and `m_bStreamed = false`. Update does test `s->m_pSound`.
- **Trigger:** (1) mode 1, or OOM; (2) mode 2 with no audio device / sound disabled; (3) mode 2 with an unreadable or unsupported track file (radio/gramophone mods using Directory playlists). Stock data files: PreloadMode is always 0 and WaitMode 0 (scan of all .dsd/.dat/.sim files). BUT SH3Sound/SdMusic.cpp Action creates the gramophone as a SoundPlaylist2 in code with `FLD(int, g, 0x348) = 2` (PreloadMode = CPL_UPDATE), `0x34C = 1` (WaitMode = CPL_WAIT_FOR_SONG), Directory "Gramophone" (data\Sound\Gramophone, one mp3 in stock, many in music mods): so paths (2) and (3) are live in every stock game. A gramophone mp3/ogg that cannot be opened or decoded (bad header, unsupported bitrate, a non-audio file dropped in the folder) or a buffer creation failure crashes the first time the gramophone reaches that track; a PC with no audio device crashes in IsLoaded. Shuffle (PlayMode 2) is used in stock but the "same track again" case is safe in mode 0 (Switch deletes and Prepare recreates it synchronously).
- **Effect:** CTD (call through 0 or 0xFFFFFFFF, or NULL m_pStream).
- **Fix:** a helper `Ready(i)` = slot not 0/-1, `m_pSound` and (for decode/position calls) `m_pSound->m_pStream` non-NULL, used in Message case 5, IsLoaded, WaitLoaded, the Action 0x80 branch and Decode. In mode 0 with valid tracks nothing changes.
- **Test:** native unit test of CPlaylist in mode 2 with one missing file in the list and with g_bSoundOK = false; message 5 with a slot 0.
- **Notes:** the audit's "status 4 calls Update after a failed Play" is not a crash: Update dereferences the slot, but a failed Play only happens when WaitLoaded returned 0, i.e. slot 0/-1, which again needs mode 1/2 or OOM.

<a id="krn-50"></a>
### KRN-50: LipsSync drops morph set 0 when it has fewer than 2 neutral targets but keeps m_pCurrent; Play then dereferences NULL

- **Verdict:** confirmed
- **Cause:** LipsSync/LipsSync.cpp Action (0x100033fe): for `i == 0` it sets `m_nNeutral = m_ppMorphs[0]->m_nNeutral; ... m_pCurrent = c;` and then `if (m_nNeutral < 2 || m_nNeutral != m_ppMorphs[i]->m_nNeutral) { m->Release(); delete m; m_ppMorphs[i] = 0; }`. Set 0's CMorph is not owned (`new CMorph(ctl, i != 0)`), so Release does not delete the controller and m_pCurrent stays valid, but `m_ppMorphs[0]` is NULL; `if (!m_pCurrent) return;` passes and the init is considered done. Play (0x100022e4) then runs `m_ppMorphs[0]->Resize(n)` with no test.
- **Trigger:** a head whose "SpeechNormal" (set 0) morph controller has fewer than 2 neutral targets (m_nNeutral = m_nTargets, minus 1 when the controller's flag is set): custom crew head meshes with a minimal morph. Stock heads have full morph sets (not file-checked here).
- **Effect:** CTD on the first lip-synced voice line of that crew member (NULL->Resize).
- **Fix:** when set 0 is dropped also clear m_pCurrent (and unlink c from the geometry's controllers, or leave it stopped), so LipsSync stays inactive for that head; and test `m_ppMorphs && m_ppMorphs[0]` in Play/ChangeSet. Heads with valid morphs unchanged.
- **Test:** native unit test of LipsSync::Action/Play with a stub MorphCtl of 1 target; or a crafted head .dat in-game.
- **Notes:** clearing m_pCurrent means Action re-runs the set-up every frame for that head (cheap, but consider a "failed" flag).

<a id="k-setrendertarget"></a>
### K-SetRenderTarget: sCamera::SetRenderTarget dereferences `t->data` before the null test

- **Verdict:** confirmed
- **Cause:** Kernel/OTLENG_dx.CPP sCamera::SetRenderTarget (0x100156d0): the stage loop `for (i < NumTMU) if (TextureStages[i].tex == ((sTexData *)t->data)->tex && ...)` reads `t->data` and then `->tex` before `if (t && TEX_KIND(t) == 6)`. NumTMU is always >= 1, so a NULL `t` (or a texture whose `data` is NULL: sTexture with dep 0) faults at once. In the kind-6 branch `d->tex` is also used unchecked (`GetSurfaceLevel` on a NULL texture after a failed creation, KRN-07).
- **Trigger:** callers pass material texture slots that can be NULL: scene.cpp:995 `RenderReflection(m_water.geometry->materials[0]->textures[1], ...)` (a modded water material without a second texture), WaterObject.cpp:305, SH3Controllers Lod.cpp:127 (`m_Mat.textures[0]`), RadarView.cpp:254 (`m_pScreen->textures[0]`), PageInterior.cpp:142/349 (`m_screenTex`). AddTexture/NewTexture return 0 when render targets are unsupported (`ChooseFormat(R5G6B5, RENDERTARGET)` fails) or for DataFormat 3 with MSAA; scene.cpp:999-1007 tests its own texture, the others do not. Rare with stock data on a working GPU; reachable with mods, odd drivers, or a render-target creation failure.
- **Effect:** CTD (NULL read at t+data offset, or a call through a NULL IDirect3DTexture9).
- **Fix:** `if (!t || !t->data) return;` at the top (the function already does nothing for non-kind-6 textures), and in the kind-6 branch `if (!d->tex) return;` before GetSurfaceLevel. Valid targets unchanged.
- **Test:** emucheck on 0x100156d0 with t = NULL and with a kind-6 texture whose d->tex = 0 (original faults, fix returns with no device calls); native unit test with a fake device.
- **Notes:** K4 in KERNEL_ASSESSMENT 9.5. Pair with KRN-07; ReleaseRenderTarget already tests pRenderTargetSurface.

<a id="k-computenormals"></a>
### K-ComputeNormals: sGeometry::ComputeNormals writes `normals` without the memset's null test

- **Verdict:** confirmed (reachability unsettled)
- **Cause:** Kernel/Object.cpp sGeometry::ComputeNormals (0x1000d2d0): `if (vertexNormals && normals) memset(normals, 0, ...)` tests normals, but the face loop then does `VectorAdd(normals[faceIndices[i][k]], ...)` for `vertexNormals` without the test, and the normalise loop likewise.
- **Trigger:** a geometry with numVertices > 0, faces, and `normals == NULL` and a call with vertexNormals = true. Every loader path allocates normals (sGeometry::Load, the copy constructor shares or copies them); the strip path frees normals but also sets numVertices = 0 (early return). So it needs a geometry built by code (an exported constructor/plugin, CreateGeometry-style APIs) without normals. Not found in our sources.
- **Effect:** CTD (writes to low addresses from NULL + index * 12).
- **Fix:** test `normals` together with `vertexNormals` in the loop and the normalise pass (`bool vn = vertexNormals && normals`). Geometries with normals unchanged.
- **Test:** native unit test: ComputeNormals(true, true, true) on a geometry with normals = NULL returns without fault; existing K3 emucheck stays green.
- **Notes:** K3. The "shared-flag walk tests this geometry's bit at every step" quirk (same function) only affects which source gets the flag cleared; no crash.

<a id="a2-exe-04"></a>
### A2-EXE-04: The results page faulted on a mission objective without a name

- **Verdict:** ours: defect of the stage-2 fix SH3A-05, a regression (found by audit 2, the NULL dereference confirmed by reading).
- **Cause:** the bound that SH3A-05 added to `FillResults` (SH3/Pages/PageFinal.cpp) computed `strlen(o->m_name)` without a NULL test, while the same expression already counted a missing menu string as 6. An objective without an `ObjName` key has a NULL name (`CObjective::Load` stores `StrDup(NULL)`). The original `sprintf("%s -> %s\n", NULL, ...)` printed "(null)" and did not fault.
- **Trigger:** a mission objective without `ObjName` (mod or hand-made mission data) in state 0 or 1 when the final page fills its results. Whether such an objective reaches the page without faulting earlier was judged plausible, not proven.
- **Effect:** a crash on the results page that the original game did not have.
- **Fix:** `(o->m_name ? strlen(o->m_name) : 6)` in both tests (PageFinal.cpp:411 and :416): a NULL name counts as the 6 characters `sprintf` prints. Under [Stability] Enabled (inside the STAB_SEL of SH3A-05); Enabled=0 runs the original.
- **Test:** by reading. Not run in the game.
- **Notes:** parent entry: [SH3A-05](#sh3a-05).

<a id="a2-exe-08"></a>
### A2-EXE-08: A game message with a missing menu string still faulted, and `%%` was shown doubled

- **Verdict:** the NULL fault is an original 1.4b bug that the stage-2 fix MIS-27 left in; the `%%` output change was ours (defect of MIS-27). Found by audit 2, CONFIRMED (nit).
- **Cause:** MIS-27 replaced `sprintf(text, GetMenuString(id))` in `ShowGameMessage` (Mission/UnitUtils.cpp) by a bounded copy, `StabCopy(text, GetMenuString(id), ...)`. `GetMenuString` returns NULL for an id outside the string table and `StabCopy` reads its source without a NULL test, so the fault of the original stayed. Also, the original `sprintf` turned `%%` in the string into `%`; the plain copy showed `%%`.
- **Trigger:** `ShowGameMessage` with a string id at or past the string count (a shortened menu text file of a mod or language pack); the eight ids used are fixed. The `%%` difference needs a string that contains `%%`.
- **Effect:** a crash (as in the original) for the missing string; a doubled percent sign for the second case (new with MIS-27).
- **Fix:** a local helper `StabCopyMsgText` (UnitUtils.cpp:354-366) copies the menu string as text the way `sprintf` prints a string without conversions: NULL gives an empty text, `%%` gives `%`, the result is cut to the 512-byte buffer. Used at :372 under [Stability] Enabled; Enabled=0 runs the original `sprintf`.
- **Test:** by reading. Not run in the game.
- **Notes:** parent entry: [MIS-27](#mis-27).

<a id="a2-exe-15"></a>
### A2-EXE-15: The TDC page's null guard came after the first use of the pointer

- **Verdict:** ours: the stage-2 fix GA-15 was placed too late; the fault itself is the original's (found by audit 2, CONFIRMED, nit).
- **Cause:** in `UpdateMode` (SH3/Pages/PageTDC.cpp) the GA-15 guard `STAB_RET(!g_pSubWeapon || !g_pSubWeapon->m_pTDC)` stood below the first `g_pSubWeapon->m_pTDC->IsManualSpeed()`.
- **Trigger:** no targeting helper or no TDC object while the TDC page is active (the GA-15 condition).
- **Effect:** the null dereference GA-15 was meant to remove remained at the earlier line.
- **Fix:** the guard is the first statement of the function (PageTDC.cpp:219); the later copy is removed. Under [Stability] Enabled.
- **Test:** by reading. Not run in the game.
- **Notes:** parent entry: [GA-15](#ga-15).

<a id="a2-exe-17"></a>
### A2-EXE-17: Unguarded pointers left in the multiplayer session page (Start button, chat list)

- **Verdict:** original 1.4b bugs; the stage-2 fixes GB-04 / GB-15 were incomplete (found by audit 2, CONFIRMED, nit: faults only where the original faulted).
- **Cause:** in SH3/Pages/PageNetSession.cpp the Start button arm still used the net state's player count, the local player's id, the session's sync object and a button pointer without a test, and `ResetAlpha` guarded the chat list's focus flag but then passed the same pointer on to the list fill.
- **Trigger:** the session page while one of these objects is missing (a session that is closing or was never fully set up); the same conditions as GB-04 and GB-15. Multiplayer only.
- **Effect:** a crash, as in the original.
- **Fix:** the chat list is filled only when it exists (PageNetSession.cpp:625); the Start arm returns when the net state, the local player or the sync object is missing (:739); the button's focus flag is set only when the button exists (:749). Under [Stability] Enabled; Enabled=0 runs the original statements.
- **Test:** by reading. Not run in a multiplayer session.
- **Notes:** parent entries: [GB-04](#gb-04), [GB-15](#gb-15).

<a id="a2-b-06"></a>
### A2-B-06: Two string compares added by category B fixes had no test for a missing menu string

- **Verdict:** ours: defect of the category B fixes SH3A-35 (`FixFlotillaBaseDocking`, default 0) and SH3B-32 (`SnorkelRefitTime`, default 1). Found by the B-fix audit of audit 2, confirmed by reading (nit, mod data).
- **Cause:** the menu string lookup returns NULL for an id outside the string table. SH3A-35 compares the docking base's name with the string of every base of the flotilla; SH3B-32 compares each equipment item's name with string 0x4ee (1262, the snorkel). Neither tested the string before `strcmpi` / `strcmp`. The original has the same call for the home base only, and for 0x4ee in one branch only.
- **Trigger:** SH3A-35: `FixFlotillaBaseDocking=1` and a mod whose Flotilla.cfg names a base id without a menu string. SH3B-32: a menu text file without string 1262 (unlikely).
- **Effect:** a crash (compare with a NULL string) at the end of a patrol, or when the refit time is computed.
- **Fix:** a base id without a menu string is no match (SH3/Pages/PageFinal.cpp:281); no compare when string 0x4ee is missing (SH3/Pages/PageUboat.cpp:2318). Both are inside their B switch, so with the switch off the code is v1.3's.
- **Test:** by reading. Not run in the game.
- **Notes:** the player-visible fixes are in [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-35) and [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-32); nothing changes there for correct data.

<a id="a2-cpk-02"></a>
### A2-CPK-02: A texture whose creation failed stays marked as a render target; the next update calls through NULL

- **Verdict:** ours: defect of the stage-2 fix KRN-07 (it moved the original crash by one call); confirmed (verified by the reviewing session of audit 2).
- **Cause:** with the fixes on, a failed `CreateTexture` / `CreateCubeTexture` in `sTexture::Load` jumps to `done` with `d->tex == 0` and returns false, but `renderTarget` was already set to true and `done:` sets `d->autoMip` from the flags. `sTexture::Update` tests only `renderTarget` and then calls `GetSurfaceLevel` on `data->tex`; `UpdateMipMap` calls `GenerateMipSubLevels` on it. `SetRenderTarget` was guarded (K-SetRenderTarget), these two were not.
- **Trigger:** a texture that the game updates (a DataFormat 3 screen copy such as "SunBackBuffer", or any dynamic texture) whose creation fails: out of video memory, or the frames between a failed `ResetDevice` and the next one. Whether D3D9 fails the creation on a not-reset device was not tested.
- **Effect:** a NULL call (crash) one call later than in the original.
- **Fix:** Kernel/TEXMGR_dx.CPP: a new static `StabLoadFailed` (:112) runs on both failure exits of `sTexture::Load` (:180 render target, :321 texture / screen copy). It releases whatever was created (`tex`, `depthSurf`, `depthTex`) and sets `renderTarget = false`, so `Update` calls `Load` again instead of `GetSurfaceLevel` on NULL. `done:` clears `autoMip` when there is no texture (:382). NULL tests in `Update` (:394) and `UpdateMipMap` (:414). A texture whose creation keeps failing is tried again on every `Update` / `SetActive`, as v1.3 does after a failed reset. Gated by [Stability] Enabled.
- **Test:** by reading (audit 2; audit 3 fix_round.md re-read it). Not run in the game.
- **Notes:** related: [KRN-07](#krn-07), [KRN-01](#krn-01), [A2-CPK-01](#a2-cpk-01), [A2-CPK-16](#a2-cpk-16).

<a id="a2-cpk-03"></a>
### A2-CPK-03: PlayAnim calls through the state machine class that MIS-47 set to NULL

- **Verdict:** ours: defect of the stage-2 fix MIS-47 (the original's use after free became a NULL call; not a new crash case); confirmed by the audit 2 verification.
- **Cause:** after `~CStateMachineClass` the surviving instances see `*m_ppClass == NULL` (MIS-47). `Reset` and `Update` test for that. `SMActionInst::PlayAnim` did `cls = m_pMachine->GetClass(); cls->GetStateData(state)` without a test. `PlayAnim` is also reached outside `Process` (`PlayAnimIntr`).
- **Trigger:** a state machine class deleted while one of its instances still gets a PlayAnim action. Plausible, not demonstrated.
- **Effect:** a NULL call instead of the original's call into freed memory: a crash either way.
- **Fix:** StateMachineCtl/SMActionInst.cpp:148: `STAB_RETV(!cls, true)` after `GetClass()`. The animation has started by then; only the WaitForAnim transition is not added. Gated by [Stability] Enabled.
- **Test:** by reading. Not run in the game.
- **Notes:** related: [MIS-47](#mis-47). A2-CPK-11 (MIS-46: a condition that reallocates the transition list and returns false) was judged not a bug: no registered condition inserts a transition and returns false; no code change.

<a id="a2-cpk-16"></a>
### A2-CPK-16: Three unchecked results in the fallback code of earlier fixes

- **Verdict:** ours: defects of the stage-2 fixes KRN-01, KRN-07 and COL-69; confirmed (nit) by the audit 2 verification.
- **Cause:** (1) Kernel/OTLENG_dx.CPP: the scratch block KRN-01 uses when the primitive vertex buffer cannot be locked was `malloc`ed without a test. (2) `sPointSpriteGeometry::UpdateDrawList` tested the vertex buffer but not the `Lock` result (`sGeometry::UpdateDrawList` tests both). (3) Particles/ParticleGenerator.cpp: the one-element fallback `EngAlloc` of COL-69 was not tested.
- **Trigger:** each needs a second failure in a row (out of memory, or a lost device at the wrong moment).
- **Effect:** a write through NULL or an uninitialised pointer (crash).
- **Fix:** (1) the scratch block is a function-scope static allocated on the first batch with the fixes on (while memory is plentiful), and a failed malloc is retried on the next batch. The about 15 vertex writers still have no NULL path, so a malloc that fails on every batch since start-up still faults (that needs a 960 KB allocation to fail at the first draw). (2) a failed `Lock` returns. (3) when the fallback allocation also fails the pool is empty (`m_nFree = -1`, `count = 0`) and the list-end write is skipped. Gated by [Stability] Enabled.
- **Test:** by reading. Not run.
- **Notes:** related: [KRN-01](#krn-01), [KRN-07](#krn-07), [COL-69](#col-69), [A2-CPK-02](#a2-cpk-02). A2-CPK-18 (limits of build_exe.py's alignment check) is a note about a build tool: no code change.

## Uninitialised data (24)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [COL-52](#col-52) | SH3Collisions / EnvSim / controllers | BirdCtrl copy constructor copies m_bInit but not the bird objects | cloning an object whose BirdCtrl has already run (a mod placing the flock controller on a cloned unit). No sto... |
| [COL-61](#col-61) | SH3Collisions / EnvSim / controllers | CSensorStation copy constructor does not copy SensorType | stock data uses SensorStation only in Interior\NSS_Uboat7/9/21\*_RR.sim (radio room). Whether those objects ar... |
| [COL-63](#col-63) | SH3Collisions / EnvSim / controllers | CRadarView copy constructor leaves three members uninitialised (destructor frees one) | a cloned radar A-scope model (radio room of the Type VII/IX/XXI interiors) destroyed before or without a succe... |
| [COL-98](#col-98) | SH3Collisions / EnvSim / controllers | FastParticleGenerator vertex-program constants partly uninitialised | stock, every frame with fast particles; it only matters when the garbage happens to be NaN/inf (0 * NaN = NaN ... |
| [MIS-29](#mis-29) | Mission / SimData / StateMachine | Invalid dates make the date helpers use an uninitialised FILETIME | a mission/campaign with an invalid GameEntryDate/GameExitDate/GameEntryTime, or an invalid mission start date.... |
| [MIS-69](#mis-69) | Mission / SimData / StateMachine | sUnitContact::Serialize read uses an unterminated stack buffer after a short read | a truncated or damaged save stream (or a broken network packet) cut inside a contact record. |
| [MP-113](#mp-113) | Multiplayer (saves) / MessageNet / Sensors | CLobbyLan leaves m_nSocket uninitialised when Init or Login fails | ubi.com hosting (StartLan) when the router connection or the login fails, which is always the case today (the ... |
| [GC-03](#gc-03) | EnvSim (gap pass) | RayTracedHalo::m_pLight is uninitialised until the first Action; BeforeRender writes through it | a halo (m_bHalo = true) object rendered before its first Action, i.e. an object created or attached during the... |
| [GC-12](#gc-12) | EnvSim (gap pass) | The EnvSim controllers' copy constructors copy nothing: every member of a Clone is heap garbage | cloning an object that carries one of these controllers (sCloneRequest, the loader's `proto->Clone()`, utl::Cl... |
| [UI-15](#ui-15) | Menu / camera / commands / movies | CDial::Load uses uninitialised locals when Dials.cfg keys are missing, and overflows snd[128] | a Dials.cfg mod with an incomplete section or a sound name of 128 characters or more. The stock data/Menu/cfg/... |
| [UI-20](#ui-20) | Menu / camera / commands / movies | Map views: an unknown MapID leaves g_mapViews[i] uninitialised; m_zooms[0] uninitialised without ZoomLevels | a Maps.cfg (mods) with MapsNb above 2, or a mistyped MapID, or a Map section without ZoomLevels. The stock dat... |
| [UI-30](#ui-30) | Menu / camera / commands / movies | Save messages: payload fields not initialised before a read that can fail | a truncated or damaged save, or a save message from another build with a shorter payload. Saves written by the... |
| [SH3B-06](#sh3b-06) | sh3.exe pages F-Z | A missing .sav file gives uninitialised dates: garbage list text and random deletion of saves | a `crew_config_<name>.cfg` without its `<name>.sav` in a patrol folder (the list is built from the .cfg names)... |
| [SH3B-39](#sh3b-39) | sh3.exe pages F-Z | Shell page indexes past m_288[4] and m_300[-1] | (b) every boat on which mount slot 3 has no gun of its own, stock data: the result is `m_270[3]->m_current = g... |
| [GD-05](#gd-05) | camera behaviours / map / GameService | CReportCamera copy constructor leaves every member uninitialised; the destructor deletes m_pMat and frees m_szEscapeEvent | cloning an object hierarchy that carries a ReportCamera (sObject copy constructor -> controller Clone, Kernel/... |
| [SH3A-26](#sh3a-26) | sh3.exe core / careers | PageCredits uses an uninitialised file name for text languages other than 0..2 | TextsLanguage >= 3 or negative (hand-edited main.cfg, other localized releases or translation mods that add a ... |
| [SH3A-32](#sh3a-32) | sh3.exe core / careers | SendGameMessage leaves *result uninitialised when the page is missing | the only caller that passes `result` is `MisCmd::CheckClosestContacts` (0x005139f0) with id 0x3f000000 (the pa... |
| [SH3A-45](#sh3a-45) | sh3.exe core / careers | m_2624 (torpedo hits at the last morale update) never initialised or reset | the first morale update after the page is created (menu load; malloc'd, so m_2624 is whatever the heap held, o... |
| [A2-EXE-07](#a2-exe-07) | sh3.exe / transfer page | "No flotilla active": the transfer page kept a stale or uninitialised flotilla id | modded Flotilla.cfg: no flotilla active at date + 28 days while the career's flotilla index is not 0 |
| [A2-EXE-16](#a2-exe-16) | sh3.exe / load career page | Loading an older save could delete every other save of the patrol when the save's date could not be read | the selected `.sav` cannot be opened at that moment (another program holds it) |
| [GW-NewSection](#gw-newsection) | FileManager / ini files | A comment-only section gets a random hash, so other sections can be found or missed at random | an ini file with a comment block that forms a section without a name |
| [A3-G1-32](#a3-g1-32) | sh3.exe / barracks | Station check-box widths uninitialised for a text language outside 0..2 | main.cfg [SETTINGS] TextsLanguage hand-edited to a value below 0 or above 2 |
| [A3-G2-11](#a3-g2-11) | game / crew reports | A repeated crew report re-dates the waiting one with an uninitialised date and time | the same crew report is queued again while its first copy still waits to be spoken |
| [A3-SIDE-13](#a3-side-13) | Kernel.dll | A model with fewer vertex colours than vertices got random colours for the rest | a .dat geometry chunk with a short colour list; none in stock or GWX data |

<a id="col-52"></a>
### COL-52: BirdCtrl copy constructor copies m_bInit but not the bird objects

- **Verdict:** confirmed (latent: the stock BirdCtrl lives on a scene.dat object that is not cloned)
- **Cause:** BirdCtrl::BirdCtrl(BirdCtrl &) (BirdCtrl.cpp:358-366) copies running, m_b598, m_fTime, m_bInit, m_bActive and resets m_Target, but leaves m_pBirdObj[], m_pSound, m_nMode, m_fModeTime, m_fGroupTime, m_bGroup, m_pUnit uninitialised and m_Tr without its rotation. A clone of a controller that already ran has m_bInit == true, skips the init block and uses the garbage pointers (`if (!m_pBirdObj[0]) return;` only catches a 0).
- **Trigger:** cloning an object whose BirdCtrl has already run (a mod placing the flock controller on a cloned unit). No stock case found.
- **Effect:** wild pointer reads/writes in Action/UpdateFlock: CTD or heap corruption.
- **Fix:** in the copy constructor set m_bInit = false, zero m_pBirdObj[], m_pSound, m_pUnit, m_nMode, m_fModeTime, m_fGroupTime, m_bGroup, and call m_Tr.SetRotation as the main constructor does. The clone then builds its own flock on its first Action.
- **Test:** native unit test: copy an initialised BirdCtrl and check the clone's fields.
- **Notes:** a clone with m_bInit = false creates 10 more bird objects (correct, its own flock).

<a id="col-61"></a>
### COL-61: CSensorStation copy constructor does not copy SensorType

- **Verdict:** confirmed (code); reachability unsettled (depends on whether the radio-room objects are instantiated by cloning)
- **Cause:** SH3Controllers/SensorData.cpp:412 `CSensorStation(CSensorStation &other) : SensorStationBase(other) {}` leaves m_nSensorType (+0x48) as uninitialised malloc memory (EngAlloc is plain malloc, Kernel/Object.cpp:16-21). CSensorStation::Action then reads `g_nSensors[m_nSensorType]` (int g_nSensors[6]).
- **Trigger:** stock data uses SensorStation only in Interior\NSS_Uboat7/9/21\*_RR.sim (radio room). Whether those objects are cloned when the interior is built was not established; if they are, every boat is affected.
- **Effect:** an out-of-bounds read with a garbage index (CTD for a large value, an unmapped page) or a random keep/remove decision for the station model (visible: radio-room equipment present or missing at random).
- **Fix:** `m_nSensorType = other.m_nSensorType;` in the copy constructor.
- **Test:** native unit test: clone a CSensorStation and compare the field; emucheck on Clone (0x100101e0).
- **Notes:** if cloning does happen in stock, the fix makes the station decision deterministic, and the result then depends on COL-60's (category B) counter drift; review together with COL-60.

<a id="col-63"></a>
### COL-63: CRadarView copy constructor leaves three members uninitialised (destructor frees one)

- **Verdict:** confirmed (code); reachability depends on cloning, as COL-61
- **Cause:** CRadarView::CRadarView(CRadarView &) (SH3Controllers/RadarView.cpp:180-201) does not set m_nRangeSteps, m_nProfile or m_pProfile (malloc garbage). Init (:262-299) then allocates `EngAlloc(m_nRangeSteps * sizeof(float))` from the garbage count and writes that many floats, and replaces m_pProfile only when it reaches that point and m_nProfile >= 1; if Init fails early (no geometry/material, `return false`) the destructor (:204-215) does `EngFree(m_pProfile)` on garbage.
- **Trigger:** a cloned radar A-scope model (radio room of the Type VII/IX/XXI interiors) destroyed before or without a successful Init, or any clone (garbage step count). Whether stock clones it is not established.
- **Effect:** an oversized or failed allocation with an out-of-bounds write loop, or free() of a wild pointer: heap corruption, CTD.
- **Fix:** copy m_nRangeSteps from `other`, and set m_nProfile = 0, m_pProfile = 0 in the copy constructor.
- **Test:** native unit test: copy a CRadarView, destroy the copy without Init (debug heap).
- **Notes:** related COL-64.

<a id="col-98"></a>
### COL-98: FastParticleGenerator vertex-program constants partly uninitialised

- **Verdict:** confirmed
- **Cause:** FastParticleGenerator::BeforeRender (Particles/FastParticleGenerator.cpp:852 `float c[44][4]`) fills the colour keys c[20..24], the size keys c[26..30].y, c[13], c[15..19], c[32..36], c[38..39] etc., and uploads all 44 rows (`LoadVParameters(..., 0, 44, c)` :1066). Rows such as c[25] and c[31] (and the unused components of others) keep stack garbage, and the colour/size interpolation in the shader reads `c[a0.x + 21]` and `c[a0.x + 27].y` with weight 0 once the particle age is past the last key, i.e. row 25 / 31.
- **Trigger:** stock, every frame with fast particles; it only matters when the garbage happens to be NaN/inf (0 * NaN = NaN on the GPU).
- **Effect:** occasional black or invisible point sprites at the end of a particle's life, depending on stack contents; no crash.
- **Fix:** `memset(c, 0, sizeof(c))` at the start of BeforeRender. Rows that are written are unchanged; the 0-weighted terms become exactly 0.
- **Test:** emucheck of BeforeRender capturing the uploaded constants (check rows 25 and 31 are 0 after the fix); in-game visual check only for the effect.
- **Notes:** the visible difference exists only when the original produced garbage, so A.

<a id="mis-29"></a>
### MIS-29: Invalid dates make the date helpers use an uninitialised FILETIME

- **Verdict:** confirmed
- **Cause:** AddMinutesToDateAndTime / MinutesBetweenDates / SubstractMinutesFromDateAndTime (SimData.cpp:229-278) and CMissionEngine::AdvanceTime (MissionEngine.cpp:125-127) call `SystemTimeToFileTime(&st, &ft)` without testing the result. For an invalid SYSTEMTIME (month 0 or > 12, day 0 or past the month's end, hour > 23 (e.g. time 2400), minute > 59, year < 1601) the call fails and leaves the stack `ft` uninitialised, and that garbage is turned back into a date or a minute count.
- **Trigger:** a mission/campaign with an invalid GameEntryDate/GameExitDate/GameEntryTime, or an invalid mission start date. Stock: all dates and times valid (scan). Mods/hand edits only.
- **Effect:** random entry/exit decisions, spawn counts from garbage minute differences (EvolveRandomGroup can then try to spawn a huge number of instances in one step: a long stall and a large allocation), random clock values. No direct crash.
- **Fix:** test the return value; on failure return the input date/time unchanged (Add/Substract) or 0 (MinutesBetweenDates), and in AdvanceTime keep m_stCurrent. Valid dates take the unchanged path.
- **Test:** native unit test of the three helpers with date 19400001 and time 2400.
- **Notes:** the mass-spawn stall is worth noting next to MIS-01.

<a id="mis-69"></a>
### MIS-69: sUnitContact::Serialize read uses an unterminated stack buffer after a short read

- **Verdict:** milder than the entry
- **Cause:** sUnitContact::Serialize read branch (MisContacts.cpp:948-954): `char name[256]; ar->ReadStr(name); m_pInfo = name[0] ? Find(name) : 0; ar->SerializeName(name); ...`. ReadStr (SH3/Pages/NetStream.h:185-194) returns false without writing (length byte missing) or after a partial copy without the terminator; the result is ignored, so Find strcmp's uninitialised or unterminated stack bytes. The length is a byte and the buffer 256, so there is no overflow.
- **Trigger:** a truncated or damaged save stream (or a broken network packet) cut inside a contact record.
- **Effect:** a wrong or null platform info for that contact (strcmp only reads, within the mapped stack); no crash in practice. The rest of the record also stays at its defaults because every later read fails once the stream is in error.
- **Fix:** `name[0] = 0;` before each read, and `if (!ar->ReadStr(name)) name[0] = 0;`.
- **Test:** native unit test of Serialize on a stream cut after the samples.
- **Notes:** none.

<a id="mp-113"></a>
### MP-113: CLobbyLan leaves m_nSocket uninitialised when Init or Login fails

- **Verdict:** worse than the entry (Process uses the socket before the delete)
- **Cause:** LobbyLan.cpp:185-197: the 5004/5005 returns happen before `m_nSocket = socket(...)`, so m_nSocket holds heap garbage (operator new). CLobbyRemote::Action (LobbyRemote.cpp:455-460) first calls `m_pLan->Process(dt)`, which does `if (m_nSocket != -1) recvfrom(m_nSocket, ...)` on the garbage value, and then deletes the helper, whose ~CLobbyLan does `closesocket(m_nSocket)`.
- **Trigger:** ubi.com hosting (StartLan) when the router connection or the login fails, which is always the case today (the servers are gone).
- **Effect:** recvfrom/closesocket on a random handle value. If it matches a live socket (one of the game's own UDP/TCP sockets), a packet is stolen or the socket closed; otherwise a harmless WSAENOTSOCK.
- **Fix:** `m_nSocket = -1;` first in the constructor.
- **Test:** native unit test of the constructor with a failing Init.
- **Notes:** none.

<a id="gc-03"></a>
### GC-03: RayTracedHalo::m_pLight is uninitialised until the first Action; BeforeRender writes through it

- **Verdict:** confirmed (trigger unproven)
- **Cause:** SH3Controllers/RayTracedHalo.cpp:27-35: the constructor sets m_pSea, m_bInit, m_bHalo, m_n48 and m_b4C but not m_pLight (+0x40) or m_n50. The copy constructor (RayTracedHalo.h, used by Clone) sets only m_bHalo and m_bInit. m_pLight is assigned only in the first Action (:39-50, when m_bHalo). EngAlloc is a plain malloc, so the field holds old heap data. BeforeRender (:130-137) tests `if (m_pLight)`, then does `FLD(bool, m_pLight, 0x3C) = ...` and calls `m_pLight->Reset()/Stop()`.
- **Trigger:** a halo (m_bHalo = true) object rendered before its first Action, i.e. an object created or attached during the frame after the Action pass has passed its place (sObject::AddChild prepends), while it is in view and its ray hits. RayTracedHalo is in stock data (crew heads as obstacles, light halos), but a render before the first Action is not proven to happen.
- **Effect:** a byte write and a virtual call through a stale pointer: heap corruption or CTD.
- **Fix:** `m_pLight = 0; m_n50 = 0;` in the constructor, and copy or zero m_pLight/m_n48/m_b4C/m_n50/m_pSea in the copy constructor (m_pLight = 0; Action finds it again). Before the first Action the halo then simply does not toggle its light, as after an Action without a light.
- **Test:** emucheck harness on BeforeRender (0x1000d4e0) with m_pLight = 0xDEADBEEF and m_bInit = false; native unit test of the constructors.
- **Notes:** none.

<a id="gc-12"></a>
### GC-12: The EnvSim controllers' copy constructors copy nothing: every member of a Clone is heap garbage

- **Verdict:** confirmed (code); unreachable with stock data as far as known
- **Cause:** Clouds.h:30, Rain.h:25, Sky.h:22, Sun.h:22, Moon.h:19, Flash.h:27, ShipWakeRender.h:16, DisableTransparentSorting.h:17 and RangeFog.h:14 all have `X(X &other) : base(other) {}`, and Clone is `new X(*this)`. The original is the same: e.g. Flash::Clone 0x10003580 is `EngAlloc(0x68); base copy ctor; set vftable; ret`. EngAlloc does not zero, so all derived members (properties, texture pointers, m_bInit, counters) are garbage. The destructors then free garbage: Sky/Clouds `DeleteMe` on texture pointers (Sky.h:23), Flash `EngFree(m_pEffectNames)`, ShipWakeRender `DeleteMe` on m_pTexture[]. Rain loops over a garbage m_nDrops, and Sun/Moon/DisableTransparentSorting skip their set-up when the garbage m_bInit is non-zero.
- **Trigger:** cloning an object that carries one of these controllers (sCloneRequest, the loader's `proto->Clone()`, utl::CloneObject). Stock environment objects are singletons; a mod that clones a sky, rain, flash or wake object would trigger it.
- **Effect:** CTD at the clone's destruction or first use, or heap corruption.
- **Fix:** in each copy constructor, copy the property members from `other` and zero the runtime members (pointers, m_bInit, counters), as the normal constructor does. Clones currently never occur in stock play, so there is no behaviour change.
- **Test:** native unit test: Clone each controller and destroy it under a debug heap filled with 0xCD.
- **Notes:** the same pattern as the known VisualDamageManager clone bug.

<a id="ui-15"></a>
### UI-15: CDial::Load uses uninitialised locals when Dials.cfg keys are missing, and overflows snd[128]

- **Verdict:** confirmed (mods only)
- **Cause:** CDial::Load (Menu/Gui/Dials.cpp:39-91) declares `float dialMin, dialMax, realMin, realMax;` and `unsigned int dial, crt, nw;` and fills them only through `sscanf(..., "%f,%f")` / `sscanf(s, "0x%X", ...)`. A missing or malformed DialVal/RealVal/Dial/CrtVal/NewVal key leaves the stack contents, which is in practice the previous dial's values in the same frame. The SndList parser does `snd[k++] = p[-1]` until ',' or the end of the string, with no `k < 127` bound.
- **Trigger:** a Dials.cfg mod with an incomplete section or a sound name of 128 characters or more. The stock data/Menu/cfg/Dials.cfg has every key in every Dial section.
- **Effect:** a dial bound to another dial's menu items (FindByID with an old id, or a "Menu ID not found" box), garbage or NaN needle scaling, and for a long sound name a stack overwrite in CDial::Load.
- **Fix:** initialise `dial = crt = nw = 0`, `dialMin = realMin = 0`, `dialMax = realMax = 1` (or skip the dial when sscanf returns < 2), and stop the copy at `k < sizeof(snd) - 1`. Complete sections (all stock ones) give the same values.
- **Test:** a native test of CDial::Load with a stub CIniFile: a section without DialVal after a complete one, and a 200-character sound name.
- **Notes:** none.

<a id="ui-20"></a>
### UI-20: Map views: an unknown MapID leaves g_mapViews[i] uninitialised; m_zooms[0] uninitialised without ZoomLevels

- **Verdict:** confirmed (mods only)
- **Cause:** CreateMapViews (Menu/NavMap.cpp:2491-2516) does `g_mapViews = new CMapView*[g_nMapViews]` without zeroing, and its switch stores only for MapID 0x23/0x25. Any other entry keeps heap garbage, which DestroyMapViews (`if (g_mapViews[i]) delete g_mapViews[i]`), GetMapView (`g_mapViews[i]->m_id`) and the broadcasts then use as an object pointer. The CMapView ctor (2271) does `m_nZooms = 1; m_zooms = (int*)EngAlloc(4, 0, 0);` and never writes m_zooms[0]. LoadConfig (1482-1513) replaces it only when ZoomLevels parses to at least one value.
- **Trigger:** a Maps.cfg (mods) with MapsNb above 2, or a mistyped MapID, or a Map section without ZoomLevels. The stock data/Menu/cfg/Maps.cfg has MapsNb=2 (Navigation_map, Attack_map) with ZoomLevels in both.
- **Effect:** a CTD on the first map lookup (every GetMapView call walks the array) or a wild delete at mission exit. A garbage zoom scale (division by a random int or by 0) makes the map coordinates inf or NaN.
- **Fix:** `memset(g_mapViews, 0, g_nMapViews * sizeof(CMapView*))` after the new. In the ctor set `m_zooms[0] = 1`. Stock configurations are unchanged.
- **Test:** a native test of CreateMapViews with a crafted Maps.cfg (MapsNb=3, Map2 MapID=Foo) under a debug heap. In-game: open the navigation map.
- **Notes:** GB-10 covers the pages that then get a NULL view.

<a id="ui-30"></a>
### UI-30: Save messages: payload fields not initialised before a read that can fail

- **Verdict:** confirmed (damaged or foreign saves only)
- **Cause:** the receive ctors CSaveDifficultySettingsMsg(bool) and CSaveAIOfficersSettingsMsg(bool) (Menu/SaveMsgs.cpp:342-356) set only m_Flags. Serialize (440-471) reads through CSaveStream::ReadInt / SerializeBlock, which on `pos + 4 > size` set `error` and return without writing (398-428). OnReceive (218-258) then copies all 17 `m_switch[i]` into GetGameplaySettings()->m_bSwitch, and m_28..m_74 into the AI officer settings, whether they were read or not.
- **Trigger:** a truncated or damaged save, or a save message from another build with a shorter payload. Saves written by the game are complete.
- **Effect:** heap garbage becomes the realism switches and officer orders. It persists into the next save. No crash.
- **Fix:** record the stream error in Serialize (`m_bad = s->error`) and return from OnReceive without changes when it is set (keep the current settings). Zero the payload in the ctors as a second safeguard. Complete saves are unchanged.
- **Test:** a native unit test: Serialize from a 10-byte buffer, then OnReceive, and check that the settings are unchanged. Or a crafted truncated save.
- **Notes:** zeroing alone would turn garbage into all-switches-off, which is still a silent change, so prefer skipping OnReceive.

<a id="sh3b-06"></a>
### SH3B-06: A missing .sav file gives uninitialised dates: garbage list text and random deletion of saves

- **Verdict:** confirmed for the delete path; milder than the entry for the load path
- **Cause:** `GetFileWriteTime` (CareerUtils.cpp:1058-1073, 0x4415e0) returns false when `GetFileTime` fails (handle INVALID_HANDLE_VALUE because `<save>.sav` does not exist) without writing `out`, `*date` or `*time`, and no caller tests the result. In the delete-save arm of `CPageLoadCareer::Message` (PageLoadCareer.cpp:483-506) `long date1, time1;` of the selected save and `date2, time2` of each other save are then compared uninitialised: `if (date2 > date1 || (date2 == date1 && time2 >= time1))` removes `crew_config_<j>.cfg` and calls `DeleteSaveFiles(dirB, save j)`. In FillList the 0x100-byte `char date[]` is printed with `%s` (lines 296, 371): for the first missing file it is uninitialised stack, later it still holds the previous save's date.
- **Trigger:** a `crew_config_<name>.cfg` without its `<name>.sav` in a patrol folder (the list is built from the .cfg names): the "phantom save" left by a failed save, or a .sav removed by hand or by antivirus. Rare but real.
- **Effect:** delete path: deleting a phantom save compares all other saves of the patrol against a garbage `date1`, so any number of real saves can be deleted (data loss) or kept, at random; a phantom `j` only gets a random decision about its own files. Load path (669-688): command 0xc9 runs first and fails for a missing selected .sav (`break` before the loop), so `date1` is always valid there; phantom `j` entries only get a random decision about their own, already broken, files. No data loss on load. FillList: wrong date text, and an unterminated uninitialised buffer lets `%s` read on through the stack so the line can overrun its 0x100 slot into the next one (inside the object). `SortSavesByDate` (gameinfo.cpp:4669) reads the same unwritten `dates[i]/times[i]`, so the list order is random for phantoms.
- **Fix:** in `GetFileWriteTime`, on failure set `out[0] = 0` and `*date = *time = 0` when the pointers are given. In the delete arm, if the selected save's date cannot be read, delete only the selected save (skip the loop); skip any `j` whose date cannot be read. With every .sav present nothing changes.
- **Test:** native unit test of GetFileWriteTime with INVALID_HANDLE_VALUE (outputs zeroed); crafted career folder with a phantom crew_config: delete it in-game and check that the other saves survive.
- **Notes:** the intended behaviour "deleting or loading a save also removes the newer saves of that patrol" is original and kept; only the unreadable-date case changes.

<a id="sh3b-39"></a>
### SH3B-39: Shell page indexes past m_288[4] and m_300[-1]

- **Verdict:** confirmed, but partly ours (header) and milder than the entry
- **Cause:** (a) mount types 4 and 5 store `m_288[4]`/`m_288[5]`: in sh3.exe this is the 0x28 bytes at +0x2d8..0x2ff, exactly two more CShellStock entries; our header declares `m_288[4]` plus `_pad_2d8`, so this part is a naming issue of the reconstruction, not an original overflow. (b) After the `for (i = 1; i < 3; i++)` loop, the code at PageShell.cpp:571-586 uses `i == 3` and reads `m_288[6].m_type` (+0x310) = `m_300[0]._10[0]`, which nothing ever writes (the page is malloc'd by EngAlloc, not zeroed). `m_288[4..5].m_type` are also not reset by OnOpen (only `m_count[]` of [0..3]), so on a boat without mount 4/5 they keep values from an earlier boat or are uninitialised. (c) A gun model not found in `m_equipCats` keeps `id = -1`, and `m_300[-1].m_count[j] +=` (+0x2e4..0x2f3) adds into `m_288[4].m_count[3]`, `m_288[4].m_type` and `m_288[5].m_count[0..1]`.
- **Trigger:** (b) every boat on which mount slot 3 has no gun of its own, stock data: the result is `m_270[3]->m_current = garbage - 2`. (c) modded gun models not listed in the equipment categories.
- **Effect:** (b) a wrong picture (or none) on the stock button of mount 3 when the garbage happens to be >= 2; a frame index far out of range may make MenuStatBmpArray read past its frame table (not traced). (c) wrong counts and possibly a garbage `m_288[4].m_type` used as an `m_300` index on the next frame (write inside or past the object).
- **Fix:** rename the header member to `CShellStock m_288[6]` (no layout change) plus one spare, reset all `m_type` to -1 and counts to 0 in OnOpen, read slot 6 as -1 (or skip that tail), and skip guns with `id < 0`. Initialising to -1 is what the visible path already assumes for "no gun", so a stock boat shows the same picture as when the memory happened to hold a negative value.
- **Test:** emucheck of 0x4119a0 with the page memory filled with 0x7f bytes before OnOpen; compare `m_270[3]->m_current` with and without the fix.
- **Notes:** the visible result of (b) in stock depends on heap contents; if players never reported a wrong mount-3 picture the memory is probably zero or negative there in practice.

<a id="gd-05"></a>
### GD-05: CReportCamera copy constructor leaves every member uninitialised; the destructor deletes m_pMat and frees m_szEscapeEvent

- **Verdict:** confirmed (code); unreachable with stock data
- **Cause:** `CReportCamera(CReportCamera &other) : sRenderController(other) {}` (ReportCamera.h:35, used by `Clone`, 0x10008a30 MATCH) copies only the base; `m_pMat`, `m_szEscapeEvent`, `m_pFlags`, `m_bStarted`, `m_bEscape`, times and `m_pOwner` are heap garbage. `~CReportCamera` does `delete m_pMat; if (m_szEscapeEvent) EngFree(m_szEscapeEvent);`, Render uses `m_pMat`, Message strcmp's `m_szEscapeEvent`.
- **Trigger:** cloning an object hierarchy that carries a ReportCamera (sObject copy constructor -> controller Clone, Kernel/Object.cpp:590). No "ReportCamera" occurs in any stock data file (checked with a text search over data/ and the game folder outside the binaries), and no code creates one, so only mod data can reach it.
- **Effect:** deleting (or rendering) the clone frees/uses garbage pointers: heap corruption or CTD.
- **Fix:** write a real copy constructor: copy the properties (EscapeKey, times, a strdup of EscapeEventName), create a new CReportMaterial, zero the run state, fetch `m_pFlags` from the library as the normal constructor does.
- **Test:** native test: construct, Clone, delete both under a debug heap.
- **Notes:** same pattern as the VisualDamageManager clone bug (other part).

<a id="sh3a-26"></a>
### SH3A-26: PageCredits uses an uninitialised file name for text languages other than 0..2

- **Verdict:** milder than the entry (the decode-length part is not a bug)
- **Cause:** `CPageCredits::LoadCredits` (0x004725d0): `char name[MAX_PATH]; switch (GetLanguage(0)) { case 0/1/2: strcpy(name, ...); }` with no default, then `sprintf(path, "%s.crd", name)`. `GetLanguage(0)` returns main.cfg [SETTINGS] TextsLanguage unclamped (Game.cpp:246, Language.cpp:95). For other values `name` is stack garbage with no guaranteed terminator, so the sprintf into `path[MAX_PATH]` can run past it.
- **Trigger:** TextsLanguage >= 3 or negative (hand-edited main.cfg, other localized releases or translation mods that add a language index), then opening the credits. Stock: TextsLanguage=0; stock Localization.cfg lists 2 languages.
- **Effect:** usually a failed open of a random name (no credits shown); if the garbage has no zero within ~260 bytes, a stack overflow of `path` (CTD).
- **Fix:** add `default: strcpy(name, "DATA/Menu/credits"); break;`. Languages 0..2 unchanged.
- **Test:** emucheck on 0x004725d0 with GetLanguage stubbed to 5 and a poisoned stack; native unit test.
- **Notes:** the audit's second point is wrong: `CStdFile::Open(path, 1, data, 0x7d00)` reads at most 0x7d00 bytes and `GetSize()` returns `m_Blocks[0].size`, the bytes actually read (StdFile.cpp:59/159), so `DecodeVector(data + 2, GetSize() - 2)` never passes the buffer; a larger file is just cut. (credits_fr does not exist in the Steam install; language 2 shows no credits.)

<a id="sh3a-32"></a>
### SH3A-32: SendGameMessage leaves *result uninitialised when the page is missing

- **Verdict:** confirmed (latent: the page is always present in stock menus)
- **Cause:** `SendGameMessage` (0x00402b50): `int r; if (obj) r = obj->Message(...); if (result) *result = r;` - when `FindGameObject(id)` fails, the caller receives stack garbage.
- **Trigger:** the only caller that passes `result` is `MisCmd::CheckClosestContacts` (0x005139f0) with id 0x3f000000 (the panel page), once per new closest contact. That page is part of every in-game menu set, so stock never misses it; a menu mod that removes or renumbers it would.
- **Effect:** `if (sent) g_pContactsMgr->ClearClosest(i)` decides on garbage: the closest-contact entry is cleared (or kept and re-signalled every frame, with time compression forced to 1 each time). No crash.
- **Fix:** `int r = 0;`. Identical whenever the page exists.
- **Test:** emucheck on 0x00402b50 with FindGameObject returning NULL and a poisoned stack.
- **Notes:** the other callers (PeriscopePage, RadioReports) pass result = 0.

<a id="sh3a-45"></a>
### SH3A-45: m_2624 (torpedo hits at the last morale update) never initialised or reset

- **Verdict:** milder than the entry
- **Cause:** the CPageBarracks ctor (0x0041fee0) and the mission resets (ResetCrewState / InitCrewCounts, lines 9597 / 9615) clear `m_2620` (ships sunk at the last update) but never `m_2624`. `Train` (inlined in TrainAll) adds `(c - m_2624) * g_56f2d4[grade]` to morale when `c > m_2624`, c = `m_1feaa0` (torpedo hits of the patrol, reset per patrol and saved). After the first update `m_2624 = v` (line 11150).
- **Trigger:** the first morale update after the page is created (menu load; malloc'd, so m_2624 is whatever the heap held, often 0 for a fresh large block), and the first update of every later mission (then m_2624 is the previous mission's count). In a new patrol c starts at 0, so `c > m_2624` is false for any non-negative old value: no effect. It matters only for a mid-patrol save loaded with c > m_2624 (hits re-applied) or a negative heap garbage value (morale jumps to the grade maximum once).
- **Effect:** one-off morale bump (clamped to the grade range) on the first tick; corrects itself. No crash.
- **Fix:** `m_2624 = 0;` in the constructor only (deterministic start, equal to the common fresh-heap case). Also resetting it at mission start (as m_2620 is) would change the loaded-save case (hits re-applied in full, like ships sunk already are): a small, visible morale change, so keep that part out of A or put it behind a switch.
- **Test:** native unit test of TrainAll with m_2624 poisoned to INT_MIN vs 0.
- **Notes:** the "torpedo hits applied again after loading" effect also exists by design for ships sunk (m_2620 reset to 0), so it is not unique to the missing reset.

<a id="a2-exe-07"></a>
### A2-EXE-07: "No flotilla active": the transfer page kept a stale or uninitialised flotilla id

- **Verdict:** ours: defect of the stage-2 fix SH3B-21 (the stale read is the original's, but the original quit at that point; the fix started to use the value). Found by audit 2, CONFIRMED by the verification (wrong behaviour / wild index, mod data only).
- **Cause:** `FillFlotillas` (SH3/Pages/PageTransfer.cpp) reads the "current flotilla" as `m_ids[m_flotSel]` inside its loop over the list rows. On the first pass only `m_ids[0]` has been refreshed, and the constructor does not set `m_ids`, so with a flotilla index other than 0 the value is what an earlier call left, or uninitialised memory. The original called `exit(0)` in the "no flotilla active" case; SH3B-21 replaced the exit with `m_ids[0] = cur` and so kept the bad value.
- **Trigger:** no flotilla active at the career date + 28 days while the career's flotilla index is not 0 on entry. Only with a modded Flotilla.cfg (the same condition as [SH3B-21](#sh3b-21)).
- **Effect:** the flotilla icon showed frame `garbage - 0x386`, and a later transfer indexed the flotilla table with that value (a wild read).
- **Fix:** with the fixes on, the career's current flotilla is taken once before the loop, `m_flotList[m_flotSel]` (index 0 when `m_flotSel` is -1 or outside 0..9), the value `UpdateCareerAfterDays` uses, and SH3B-21 stores that (PageTransfer.cpp:109-110, :136). Enabled=0 still calls `exit(0)` as the original.
- **Test:** by reading. Not run in the game (needs mod data).
- **Notes:** the audit also noted that CareerUtils.cpp still has an unconditional `exit(0)` for the same condition in `UpdateCareerAfterDays` (the SH3A-10 path, see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-10)). A2-EXE-10 (no code change): SH3B-23 on the same page stores the new base's departure longitude and latitude under the master switch, so Careers.cfg differs from v1.3's between a transfer and the next patrol start; the values are recomputed at patrol start, the verification asked only for a row in SAVE_COMPAT_REVIEW.md.

<a id="a2-exe-16"></a>
### A2-EXE-16: Loading an older save could delete every other save of the patrol when the save's date could not be read

- **Verdict:** ours: a side effect of the stage-2 fix SH3B-06 at a caller it did not cover; v1.3 compared against uninitialised values here. Found by audit 2, CONFIRMED (data loss in a rare fault).
- **Cause:** loading an in-patrol save removes the saves that are newer than it. The page (SH3/Pages/PageLoadCareer.cpp, Load arm, save type 3) reads the selected save's date with `GetFileWriteTime` and ignored a failure. SH3B-06 made a failed read return 0 instead of leaving the outputs uninitialised. With date 0 every other readable save of the patrol is "newer".
- **Trigger:** the selected `.sav` cannot be opened for reading at that moment, e.g. another program holds it exclusively, right after the load command succeeded. Rare.
- **Effect:** the crew files and save files of all other saves of that patrol were deleted. (The original compared against random stack values, so it could delete some, all or none.)
- **Fix:** the Load arm does what the delete arm of the same page already did: on a failed read `date1 = time1 = 0x7fffffff`, so no save is newer and nothing is deleted (PageLoadCareer.cpp:679). Under [Stability] Enabled; Enabled=0 runs the original call.
- **Test:** by reading. Not run in the game.
- **Notes:** parent entry: [SH3B-06](#sh3b-06).

<a id="gw-newsection"></a>
### GW-NewSection: A comment-only section gets a random hash, so other sections can be found or missed at random

- **Verdict:** confirmed (original 1.4b bug, GROUNDWORK.md section 4). GWX's patched FileManager.dll fixes the same bug (`gwx.filemanager_newsection_fix`).
- **Cause:** `CIniFile::NewSection` (0x10005c50) leaves `hash` uninitialised for a section that has only a comment. The hash is the key of the section map.
- **Trigger:** an ini file with a comment-only section; the value is whatever the heap held.
- **Effect:** lookups of other sections can hit the wrong section or miss, at random.
- **Fix:** FileManager/IniFile.cpp, CIniFile::NewSection: the hash is always 0 (as the GWX fix), **without a switch** (the user, 2026-11-29: not even `[Stability] Enabled=0` brings 1.4b's random hash back). Changes only a faulting case. History: in v2.0 it was gated by [Stability] Enabled (and the community-patch option `[GWX] IniNewSectionFix` zeroed the same hash independently); on 2026-11-29 it was briefly part of `[Stability] IniParserFix`. With Enabled=1, KRN-20 (the name checked among equal hashes) had hidden the fault anyway.
- **Test:** FileManager native tests (test_fm_inifile_parser TestNewSection, and TestSectionCollision: a stale hash of a real section in reused memory made 1.4b's lookup miss that section; now found in every setting; plain and `--stability`).

<a id="a3-g1-32"></a>
### A3-G1-32: Station check-box widths uninitialised for a text language outside 0..2

- **Verdict:** confirmed for the code, latent (original 1.4b bug, found by audit 3; trigger only by a hand-edited main.cfg)
- **Cause:** SH3/Pages/PageBarracks.cpp SetCampaignMode: `float widths[11]; switch (GetLanguage(0)) { case 0: ... case 1: ... case 2: ... }` has no default arm, and the widths are then used to place the eleven station check boxes. The language number comes unclamped from main.cfg [SETTINGS] TextsLanguage, while the text loader maps any value outside 0..2 to "en", so such a value otherwise works.
- **Trigger:** TextsLanguage below 0 or above 2 in main.cfg. Stock and the localised releases use 0..2.
- **Effect:** the check boxes of the crew station list get random widths (stack garbage): wrong click areas or layout. No memory fault.
- **Fix:** PageBarracks.cpp:10541-10542: with the fixes on the widths are set to the English set before the switch. Gated by [Stability] Enabled.
- **Test:** code reading. Not run in the game.
- **Notes:** not followed: whether the settings page can ever store a value above 2.

<a id="a3-g2-11"></a>
### A3-G2-11: A repeated crew report re-dates the waiting one with an uninitialised date and time

- **Verdict:** confirmed (original 1.4b bug, found by audit 3; minor, non-deterministic, no memory fault)
- **Cause:** game/gameinfo.cpp CMsgList::Insert: when a record with the same id already waits, it copies `rec->m_date` and `rec->m_time` into the waiting record and deletes `rec`. On the QueueMessage path those two members of the new record are not set yet (the constructor sets only priority and timeout; the block comes from malloc); the date and time are the function's arguments.
- **Trigger:** the same crew report template is queued a second time while the first still waits (a busy speech queue). How often this happens was not measured.
- **Effect:** the waiting report gets a garbage time. The time-out test compares it with the current time: a garbage value of 0 or below drops the report at once, a large value keeps it until it is spoken. The garbage is also written to the save's message file as CrtDate / CrtTime. The loading path (`CMsgList::Load`) is not affected.
- **Fix:** game/gameinfo.cpp:2259-2262: with the fixes on the waiting record gets the `date` and `time` arguments (the evidently intended re-date). Gated by [Stability] Enabled.
- **Test:** code reading; the review checked that the arguments are right on both callers. Not run in the game.
- **Notes:** related: A3-G2-12 (`FixCrewReportTimeout`, the time-out arithmetic itself, category B).

<a id="a3-side-13"></a>
### A3-SIDE-13: A model with fewer vertex colours than vertices got random colours for the rest

- **Verdict:** ours: side effect of the stage-2 fix KRN-05. Audit 3 verdict: CONFIRMED by reading; cosmetic and latent.
- **Cause:** KRN-05 stops the loader from reading past a colour chunk that is shorter than the vertex count. The array is allocated for all vertices, so the entries past the chunk kept the allocator's content (the original read on past the chunk instead).
- **Trigger:** a geometry chunk with 0 < colours < vertices. Of 10641 stock and 25750 GWX object chunks, 63 and 60 have vertex colours and every one has exactly as many as vertices.
- **Effect:** colours on such a mesh that differ from run to run.
- **Fix:** under `[Stability] Enabled`, Kernel/Load.cpp:650-655: the rest of a newly allocated array is set to opaque white (0xffffffff). An array that already existed keeps its old entries, as KRN-05 left it.
- **Test:** the chunk survey above; read by the review. Not run.
- **Notes:** related: KRN-05.

## Integer errors: divide by zero, overflow, sign (14)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [COL-05](#col-05) | SH3Collisions / EnvSim / controllers | The per-zone network buffer is sized with an 8-bit count | a ship model with 256 or more damage zones (big modded ships; stock models are believed to stay well below thi... |
| [COL-26](#col-26) | SH3Collisions / EnvSim / controllers | VisualDamage decals grow without bound, and their 8- and 16-bit indices wrap | many hits on one ship that stays afloat (long gun actions against a big ship; AI convoy battles). 256 hits on ... |
| [COL-69](#col-69) | SH3Collisions / EnvSim / controllers | ParticleGenerator pool sizing can produce 0 elements and write before the block | malformed particle data: a negative Life, creation Value, scale or OverLife scale (so x <= -4.5), or a huge pr... |
| [COL-71](#col-71) | SH3Collisions / EnvSim / controllers | CStrProp::LoadValue copies 4 GB for an empty value | a damaged property block with a zero-length string value. StoreValue always writes at least the terminator, so... |
| [MIS-01](#mis-01) | Mission / SimData / StateMachine | Random group with DelayMinInterv=0 divides by zero when it enters the mission | mod or hand-made mission with `DelayMinInterv=0` on a [RndGroup] that enters later than the mission start. Sto... |
| [MIS-02](#mis-02) | Mission / SimData / StateMachine | Formation code divides by zero (ColumnsNo=0, or fewer convoy ships than columns) | (a) ColumnsNo=0 in a [RndGroup]; (b) a convoy RndGroup whose rolls (SpawnProbability < 100 on merchant entries... |
| [MIS-51](#mis-51) | Mission / SimData / StateMachine | AddStates: the state count from the file is unbounded (uncaught length_error or bad_alloc) | a corrupt or truncated graph blob (with MIS-39's uninitialised `n` on a short read). Mods/damaged files only. |
| [MP-204](#mp-204) | Multiplayer (saves) / MessageNet / Sensors | LAN session replies with absurd player counts pass the check | MP LAN: any host's (or foreign program's) reply to the session seek. |
| [GC-10](#gc-10) | EnvSim (gap pass) | Sky::BeforeRender divides by zero for a sky texture narrower than 128 pixels, and needs both textures | a sky mod with a small atlas (main or reflection texture), or a sky mesh whose material has only one texture. |
| [SH3B-38](#sh3b-38) | sh3.exe pages F-Z | Shell page divides by MaxAmmoPerSlot (0 when the key is missing) | a Basic.cfg without one of the four `[SUBMARINE_AMMOLIMITSn] MaxAmmoPerSlot` keys, or with 0. Stock has all fo... |
| [GE-15](#ge-15) | Kernel render / math / sound | the MP3 frame reader can move its read position past the valid data (memmove underflow) | streaming an MP3 (music) with garbage / 0xFF runs near a buffer boundary (damaged or oddly padded files from m... |
| [GE-21](#ge-21) | Kernel render / math / sound | OptimizeIndices records face numbers as 16-bit values | one material batch with more than 65535 triangles in a model loaded through Load.cpp:662 (optimize = true): hi... |
| [GE-24](#ge-24) | Kernel render / math / sound | gliReadTGA: integer overflow of the pixel allocation, unchecked allocations, NULL pixels for empty images | the only caller is `Caustics` (SH3Controllers/Caustics.cpp:47) reading data/misc/caustics.tga (stock: 8-bit gr... |
| [K-CreateDrawList16](#k-createdrawlist16) | Kernel (K1-K7 review) | sGeometry::CreateDrawList only warns at 0xffff vertices, then wraps 16-bit indices | a geometry whose de-duplicated vertex count (position + normal + colours + all texture coordinates) exceeds 65... |

<a id="col-05"></a>
### COL-05: The per-zone network buffer is sized with an 8-bit count

- **Verdict:** confirmed (only models with 256-383, 512-639, ... zones)
- **Cause:** DamageEffects.cpp:846 `SetStates((unsigned char)n)` allocates `(n & 0xFF) * 3` bytes (SetStates :513-519), but Flood (:788-791) writes `m_pStates[(i & 0xFF) * 3]` and `[+2]` for every zone with `(unsigned char)i <= 0x7F`, i.e. up to byte 383. When `n & 0xFF < 128` while n >= 256 the writes pass the end of the block; for n = 256, 512, ... EngAlloc(0) returns NULL (Kernel/Object.cpp:16-21 allocates nothing for size 0) and the writes go to NULL + 0..383. The cargo-explosion message also sends `msg->m_nType = (unsigned char)i` (:775), so zone i >= 256 is reported as zone i & 0xFF.
- **Trigger:** a ship model with 256 or more damage zones (big modded ships; stock models are believed to stay well below this, not counted). The write runs on the master machine every 5 s (m_fSendTimer), so in single player too, not only in MP.
- **Effect:** heap overflow of up to 384 bytes past a small block, every send period: heap corruption, a later CTD (an immediate NULL-write CTD for n = 256, 512, ...). In MP the wrong zone also explodes on the other machines.
- **Fix:** keep the wire format (m_nStates = (unsigned char)n) but allocate at least 128 * 3 bytes (e.g. a capacity of `max(n & 0xFF, 128)` states in Action's SetStates call), so Flood's writes always land inside the block. The 0x52 wrap is a protocol limit: leave it, or skip posting for i > 255.
- **Test:** native unit test of SetStates + the Flood packing loop with n = 256 under a heap checker; emucheck on Flood with a stub zones controller of 300 zones.
- **Notes:** the overflow also recurs at 512..639 etc. Zones 128+ are never replicated even for n < 256 (an original protocol limit, kept). Related: COL-06.

<a id="col-26"></a>
### COL-26: VisualDamage decals grow without bound, and their 8- and 16-bit indices wrap

- **Verdict:** confirmed
- **Cause:** VisualDamage::OnHit appends per hit a cloned material (`dst->numMaterials = mat + 1`, Clone of the previous) and reallocates and copies every vertex/normal/texcoord/face array (EngAlloc of old + new, copy, EngFree), and nothing is ever removed. The face flags take the material index as a byte (`memset(flags + f0, mat, nf)`), wrapping after 256 materials; the face texcoord indices are shorts (`verts[...].index + (short)v0 + (short)src->numTexCoords`), wrapping at 32767 decal vertices; the per-hit vertex counter `unsigned short nVerts` wraps for a hull of more than 65535 used vertices.
- **Trigger:** many hits on one ship that stays afloat (long gun actions against a big ship; AI convoy battles). 256 hits on one hull is unusual but possible with mods (stronger ships, more guns); the growth itself happens in every gun action.
- **Effect:** memory and per-hit copy time grow quadratically with the hits on a ship (freed when the ship goes); after 256 hits decals take another hit's material/alpha; past 32767 decal vertices negative texcoord indices make the renderer read before its array (possible CTD).
- **Fix:** stop adding decals to a ship when mat would reach 255 or v0 + nVerts would pass 32767 (return false). Ships under these limits look exactly as now; above them the original was already wrong.
- **Test:** native unit test calling OnHit 300 times on a stub mesh, checking the counters stop at the limits; in-game for the look.
- **Notes:** the cap is visible in the extreme case (no new scorch marks after the cap); acceptable as A because the original's output there is corrupt. Recycling the oldest decal would be a feature, not a fix.

<a id="col-69"></a>
### COL-69: ParticleGenerator pool sizing can produce 0 elements and write before the block

- **Verdict:** worse than the entry (EngAlloc(0) returns NULL, so the stray write is a NULL-relative write)
- **Cause:** ParticleGenerator::CreateParticles (ParticleGenerator.cpp:310-324): `x = Life * Value * DensityScale * LifeScale * max(OverLife.Scale)`, `count = FtoB(x + 5.0f)` with FtoB the "add 2^23 and take the mantissa" conversion (:220), valid only for 0 <= v < 2^23. For x + 5 in (-0.5, 0.5) count is 0; for x + 5 < -0.5 it is a garbage value up to ~8.4 million; for x + 5 >= 2^23 it wraps. MaxParticles > 0 clamps only a too large count. Then `d->m_pParticles = EngAlloc(count * size)` (EngAlloc(0) returns NULL, Kernel/Object.cpp:16-21; a huge size can also fail and return NULL, unchecked), the free-list loop runs for i < count, and `*(int *)(pool + (i - 1) * size) = -1` with i == 0 writes at NULL - size.
- **Trigger:** malformed particle data: a negative Life, creation Value, scale or OverLife scale (so x <= -4.5), or a huge product. Stock: not observed.
- **Effect:** a write to an invalid address (NULL - size): CTD at the generator's first frame; or an 8M-element allocation (hundreds of MB) and a long initialisation, or a NULL pool.
- **Fix:** clamp x to [0, 2^22] before FtoB, force count >= 1, and test the EngAlloc result (stop the generator when NULL). Positive data gives the same count as before.
- **Test:** native unit test of the sizing with Life = -10 and with x = 1e9; emucheck on 0x10008380 with a crafted description.
- **Notes:** the entry says "writes before the allocation"; with Kernel's EngAlloc a 0-byte request returns NULL, so it is a fault at a near-top-of-address-space pointer rather than heap corruption.

<a id="col-71"></a>
### COL-71: CStrProp::LoadValue copies 4 GB for an empty value

- **Verdict:** confirmed (damaged files only)
- **Cause:** CStrProp::LoadValue (property.cpp:384-392): `n = min(m_nSize, size); l = n - 1; memcpy(dst, data, l); dst[l] = 0;` For size == 0 (CProperty::Load passes `l < n ? n - l : 0`, i.e. 0 for a record that holds only the name) l is 0xFFFFFFFF; a property with m_nSize == 0 does the same.
- **Trigger:** a damaged property block with a zero-length string value. StoreValue always writes at least the terminator, so the game never produces one.
- **Effect:** memcpy of ~4 GB: access violation, CTD at load.
- **Fix:** `if (!n) { if (m_nSize) dst[0] = 0; return; }` before the copy. Non-empty values are unchanged.
- **Test:** native unit test with size 0; emucheck on 0x10002140.
- **Notes:** none.

<a id="mis-01"></a>
### MIS-01: Random group with DelayMinInterv=0 divides by zero when it enters the mission

- **Verdict:** confirmed
- **Cause:** CMissionEngine::EvolveRandomGroup (MissionEngine.cpp:439) computes `long last = minutes / group->m_nSpawnInterval;` with no test. m_nSpawnInterval is `DelayMinInterv` read raw in CRandomUnitGroup::Load (RandomUnits.cpp:349, default 1440). The only guard, `if (group->m_nSpawnInterval == 0) group->m_nSpawnInterval = 1;` in DoInitialEvolve (MissionEngine.cpp:527), runs only for groups that are inside their entry/exit window at mission start; a group whose GameEntryDate lies after the start reaches the idiv unguarded at the first logic step after its entry time.
- **Trigger:** mod or hand-made mission with `DelayMinInterv=0` on a [RndGroup] that enters later than the mission start. Stock data: none (all values >= 120). The quick-mission generator evolves the campaign layers too, so a bad campaign RND hits it there as well. Likelihood low.
- **Effect:** integer divide-by-zero exception in MissionEngine.dll = CTD.
- **Fix:** in EvolveRandomGroup, `if (group->m_nSpawnInterval == 0) group->m_nSpawnInterval = 1;` before the division (exactly what DoInitialEvolve already does). Do not map negative values to 1: a negative interval does not fault today (last <= 0, no spawns) and mapping it would start spawning.
- **Test:** emucheck harness on EvolveRandomGroup with a crafted CRandomUnitGroup (interval 0, entry before current date, outside the initial window); original faults on the idiv, fixed version returns with interval 1.
- **Notes:** the audit's "negative value giving 0 after a save" is not a real path (in-mission saves keep the original mission file); only exact 0 faults.

<a id="mis-02"></a>
### MIS-02: Formation code divides by zero (ColumnsNo=0, or fewer convoy ships than columns)

- **Verdict:** confirmed
- **Cause:** CUnitGroup::ArrangeGroupUnits(special, convoy, cols, spacing) (Units.cpp:663-760) has no lower bound on `cols`: column groups (category 1/2) compute `i % cols` and `i / cols`; convoys (category 0) compute `int rows = convoy.m_names.size() / cols;` and then `int col = i / rows; int row = i % rows;` for every convoy ship that is not the leader. Only the 2-argument overload clamps `cols = __max(cols, 1)`; CMission::CreateRndGroupInst (Mission.cpp:1129) calls the 4-argument overload with the raw `rg->m_nColumns` (ColumnsNo). So ColumnsNo=0 faults, and a convoy list with fewer entries than columns (rows == 0) faults on its first non-leader ship.
- **Trigger:** (a) ColumnsNo=0 in a [RndGroup]; (b) a convoy RndGroup whose rolls (SpawnProbability < 100 on merchant entries) or exhausted name pools give 2..ColumnsNo-1 escorted ships; (c) AutoArrangeGroupUnits (Units.cpp:809) counts aircraft (types 300..306) in `n` but puts them in `special`, so a category 0 group with e.g. 2 merchants + 2 aircraft gets cols 3, rows 0. Stock data: none of the 1716 stock RndGroups (all Category=0) can roll fewer escorted ships than ColumnsNo (scan_convoy.py: every merchant entry that could fall short has SpawnProbability 100), and the stock groups with aircraft are category 1 (U505 "Scramble 1"), so (c) does not occur either. Only name-pool exhaustion could reach (b) in stock. Mods: plausible (convoy with ColumnsNo larger than its guaranteed merchants).
- **Effect:** integer divide-by-zero in SimData.dll = CTD when the group is instantiated (player within range, or quick-mission generation) or re-arranged on despawn.
- **Fix:** in the 4-argument overload, `if (cols < 1) cols = 1;` at the top, and in the convoy branch `if (rows < 1) rows = 1;` after computing it. With rows >= 1 the existing overflow branch (`i >= rows * cols`) places the extra ships; every case that does not fault today has cols >= 1 and rows >= 1 and is unchanged.
- **Test:** emucheck harness on ArrangeGroupUnits (0x10018ed0) with a category 0 group of 2 merchant names and cols 3, and with cols 0; original faults, fixed returns. Native unit test of the clamped version.
- **Notes:** CreateRndGroupInst also dereferences `FindUnitRoster(group->m_pLeader)` unchecked (Mission.cpp:1113), same family as MIS-16.

<a id="mis-51"></a>
### MIS-51: AddStates: the state count from the file is unbounded (uncaught length_error or bad_alloc)

- **Verdict:** confirmed
- **Cause:** CStateMachineClass::AddStates (StateMachine.cpp:968-981) does `m_states.reserve(m_states.size() + count)` and `new CState` `count` times with `count` read from the file (TAG_STATES, Load :732-737); only count < 1 is rejected. A huge count throws std::length_error / bad_alloc (no handler, terminate()), a merely large one allocates hundreds of MB.
- **Trigger:** a corrupt or truncated graph blob (with MIS-39's uninitialised `n` on a short read). Mods/damaged files only.
- **Effect:** abort (terminate) or a long stall and huge allocation while loading.
- **Fix:** reject `count > 65536` (or more than the remaining blob size allows) and test the Read result.
- **Test:** native unit test of AddStates(0x7fffffff) returning -1.
- **Notes:** none.

<a id="mp-204"></a>
### MP-204: LAN session replies with absurd player counts pass the check

- **Verdict:** confirmed (display only)
- **Cause:** GSSession.cpp:113-115 `int n = m_nCountA + m_nCountB; if (n > GS_SESSION_PLAYERS) return -3;` adds two network uint32s: A = 5, B = 0xFFFFFFFF gives 4 and passes, and a negative sum skips the player loop. The stored counts stay huge.
- **Trigger:** MP LAN: any host's (or foreign program's) reply to the session seek.
- **Effect:** absurd player counts in the lobby list; the return size `(A + B) * size + 0xe1` also wraps. No out-of-bounds use found (the loop uses the checked n).
- **Fix:** `if (m_nCountA > 8 || m_nCountB > 8 || m_nCountA + m_nCountB > 8) return -3;`.
- **Test:** native unit test of CGSSession::Pack (read) with A = 5, B = 0xFFFFFFFF.
- **Notes:** none.

<a id="gc-10"></a>
### GC-10: Sky::BeforeRender divides by zero for a sky texture narrower than 128 pixels, and needs both textures

- **Verdict:** confirmed (mods only)
- **Cause:** EnvSim/Sky.cpp:120-124, 136-137: `int perRow = tex->width / 128; int x0 = m_nTile0 % perRow; ...`. perRow is 0 for a width below 128, and the integer `%`/`/` raise EXCEPTION_INT_DIVIDE_BY_ZERO (not masked like x87 exceptions). Sky::Action (:57-58) stores `m_pReflTexture = mat->textures[1]` without a test, and BeforeRender uses it for every non-main camera (reflections): `tex->width` with tex == NULL.
- **Trigger:** a sky mod with a small atlas (main or reflection texture), or a sky mesh whose material has only one texture.
- **Effect:** CTD at the first render (reflection camera, or the main camera for a small main atlas).
- **Fix:** `if (!tex || tex->width < 128 || tex->height == 0) return false;` (do not draw the sky with that camera). Stock textures (>= 128 px, two textures) are unaffected.
- **Test:** emucheck harness on 0x10011d50 with a texture width of 64 and with textures[1] = 0.
- **Notes:** none.

<a id="sh3b-38"></a>
### SH3B-38: Shell page divides by MaxAmmoPerSlot (0 when the key is missing)

- **Verdict:** confirmed (mods only)
- **Cause:** `CPageShell::Action` (PageShell.cpp:610-613, 0x4119a0) computes `n = m_300[i].m_count[j] / m_300[i].m_max; rem = ... % m_300[i].m_max;` for all 11 gun rows every frame. `m_max` comes from `g_maxAmmoPerSlot[0..3]` (OnOpen 202-208), read in gameinfo.cpp:4425 as `GetPrivateProfileInt("SUBMARINE_AMMOLIMITS%d", "MaxAmmoPerSlot", 0)`: default 0.
- **Trigger:** a Basic.cfg without one of the four `[SUBMARINE_AMMOLIMITSn] MaxAmmoPerSlot` keys, or with 0. Stock has all four (20, 40, 400, 1000).
- **Effect:** integer divide-by-zero exception: CTD as soon as the deck-gun/flak ammunition page is shown in a mission (the division runs even for rows with count 0).
- **Fix:** skip the row (or use 1) when `m_max <= 0`; better also clamp at load time with a log line. Stock values unchanged.
- **Test:** emucheck of 0x4119a0 with `m_300[i].m_max = 0` (must not fault); crafted Basic.cfg.
- **Notes:** none.

<a id="ge-15"></a>
### GE-15: the MP3 frame reader can move its read position past the valid data (memmove underflow)

- **Verdict:** confirmed (damaged / oddly padded MP3s only)
- **Cause:** `Mp3Stream::NextFrame` (SOUND 0x100011d0) does `m_nPos++; goto next;` after a failed `decode_header`, straight into `Sync` (0x100010e0), whose first 4-byte read at `m_nPos` has no `m_nPos + 4 <= m_nLen` test; if those (stale) bytes look like a sync word, Sync returns at once. A run of sync-like but undecodable stale bytes (e.g. 0xFF padding from a previous fill) walks `m_nPos` past `m_nLen`. The next `Fill` (0x10001060) does `memmove(m_buf, m_buf + m_nPos, m_nLen - m_nPos)` with an unsigned underflow (and `m_nLen -= m_nPos` wraps). The stale read can also touch up to 3 bytes past `m_buf[0x8000]`.
- **Trigger:** streaming an MP3 (music) with garbage / 0xFF runs near a buffer boundary (damaged or oddly padded files from mods). Stock music files are clean.
- **Effect:** access violation in memmove: CTD while music plays.
- **Fix:** in Sync, `if (m_nPos + 4 > m_nLen) { if (Fill()) return 1; if (m_nPos + 4 > m_nLen) return 1; }` before the first read; in Fill, `if (m_nPos > m_nLen) m_nPos = m_nLen;`. Valid streams decode identically.
- **Test:** native unit test feeding Mp3Stream a crafted file (valid frames, then 0xFF padding across the 32 KB boundary).
- **Notes:** none.

<a id="ge-21"></a>
### GE-21: OptimizeIndices records face numbers as 16-bit values

- **Verdict:** worse than the entry (heap overflow, not only holes)
- **Cause:** `OptimizeIndices` (KERNEL 0x10015ac0) stores `CacheVerts[v].face[n] = i / 3` into `unsigned short face[16]`. For face numbers >= 65536 the stored id is truncated, so `AddFace` (0x100159a0) neither removes the real face from the lists (`face[j] == face` compares the truncated value with the full one) nor tests FaceDone: the truncated id emits face - 65536 again and the real face can be emitted twice. Each emission decrements `remaining`; the inner `while (CacheVerts[..].count) AddFace(...)` does not check it, so `remaining` can step from 1 to -1. `while (remaining)` then never ends: the outer scan finds no undone face (`j == nFaces`) and calls `AddFace(indices, nFaces)`, which writes `FaceDone[nFaces]` and `*OutTri++` past `OutBuf[count]` on every turn.
- **Trigger:** one material batch with more than 65535 triangles in a model loaded through Load.cpp:662 (optimize = true): high-poly mod models. Stock models are far below that.
- **Effect:** wrong / duplicated / missing triangles at least; when `remaining` overshoots, a heap overflow loop (OutBuf, FaceDone, reads past `indices`) ending in a crash at load.
- **Fix:** skip the optimisation when `count / 3 > 65535` (simplest, keeps every stock mesh identical), or widen `face[]` to `unsigned int` and add `if (FaceDone[face]) return;` in AddFace plus `while (remaining > 0)`.
- **Test:** native unit test of OptimizeIndices with a synthetic 70000-triangle list (check output is a permutation of the input).
- **Notes:** below 65536 faces the 16-entry cap of face[] only drops list entries and cannot duplicate, so the stock output is unchanged by the fix.

<a id="ge-24"></a>
### GE-24: gliReadTGA: integer overflow of the pixel allocation, unchecked allocations, NULL pixels for empty images

- **Verdict:** milder than the entry (only caller is the caustics loader)
- **Cause:** `gliReadTGA` (KERNEL 0x1001bf50): `new unsigned char[outbytes * height * width]` in int (4 * 65535 * 65535 wraps to a small block), then `height` rows of `width` pixels are written into it; neither the pixel block nor the colour map is tested; EngAlloc(0) returns NULL, so a 0-width/height image yields `pixels = NULL`. The colour-map code also memcpy's to `cmap` instead of `cmap + index * pelbytes` and swaps over `j < length * pelbytes` from `index` (mixed units) - wrong colours only.
- **Trigger:** the only caller is `Caustics` (SH3Controllers/Caustics.cpp:47) reading data/misc/caustics.tga (stock: 8-bit greyscale 512x256). Needs a damaged or replaced caustics.tga.
- **Effect:** heap overflow (CTD) for huge dimensions; a NULL `pixels` makes Caustics' `memcpy(m_pData, img->pixels, w*h)` fault; an unsupported TGA type returns 0 and Caustics then reads `img->width` through NULL (Caustics-side bug).
- **Fix:** reject width/height of 0 or above 8192 (or compute the size in 64 bits and cap it), test both allocations, return 0 on failure; in Caustics test `img` and `img->pixels` (keep the old texture / skip caustics). The stock file loads identically.
- **Test:** native unit test of gliReadTGA with crafted headers (0x0, 65535x65535, type 1 with a colour map); crafted caustics.tga in a test data folder.
- **Notes:** Caustics also leaks the image's pixel block (`delete img` without freeing pixels?) - check gliGenericImage's destructor when fixing. GE-25 is the same function.

<a id="k-createdrawlist16"></a>
### K-CreateDrawList16: sGeometry::CreateDrawList only warns at 0xffff vertices, then wraps 16-bit indices

- **Verdict:** confirmed (fix is visible only for meshes that render broken today)
- **Cause:** Kernel/OTLENG_dx.CPP sGeometry::CreateDrawList (0x10015e50): the unique vertices of all batches share one vertex buffer counted by `nv`; indices are stored as `indices[i * 3 + k] = (unsigned short)idx;` and the dedupe hash as `hashTab[h][slot] = (unsigned short)idx;`. At `nv == 0xffff` it only prints "Fatal Error: Geometry too big." and continues, so vertex numbers >= 65536 wrap.
- **Trigger:** a geometry whose de-duplicated vertex count (position + normal + colours + all texture coordinates) exceeds 65535: high-poly mod models (ships, interiors, terrain pieces exported as one mesh). Stock models are far below.
- **Effect:** wrapped indices still point inside the buffer (wrapped value < nv), so no memory corruption: triangles connect wrong vertices (spikes/garbage geometry); the wrapped dedupe entries can merge distinct vertices. Also OptimizeIndices gets inconsistent counts (no out-of-range write found: its tables are sized by the batch vertex count, worth a check).
- **Fix:** when nv would exceed 0xffff, start a new vertex buffer per batch (base vertex per batch) or, if `DeviceCaps.MaxVertexIndex > 0xffff`, build a D3DFMT_INDEX32 buffer; otherwise reject the geometry with a log. Meshes below 65536 vertices unchanged bit for bit.
- **Test:** native unit test with a synthetic 70000-vertex mesh: indices all < nv and equal to the vertex they came from; in-game with a known high-poly mod model.
- **Notes:** K4. Strictly this is a rendering-correctness fix, not a crash: it changes what the player sees only for meshes that are broken today, so it fits A.

## Floating point: NaN, infinity, domain errors (12)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [COL-11](#col-11) | SH3Collisions / EnvSim / controllers | Bad Zones.cfg values produce inf/NaN damage and accept invalid fathers | a modded Zones.cfg with HitPoints=0, FloodingTime=0 or Father < -1. Stock: 193 HitPoints entries, FloodingTime... |
| [COL-90](#col-90) | SH3Collisions / EnvSim / controllers | FadeObject with Time 0, and its "children rendered" bit | a mod using FadeObject with Time 0, or with DeleteMe off. |
| [COL-100](#col-100) | SH3Collisions / EnvSim / controllers | BezierWP numeric/NULL edge cases | an event-camera path with coincident waypoints, a waypoint object at the root, a short data block (damaged fil... |
| [MIS-33](#mis-33) | Mission / SimData / StateMachine | Air strike placement divides by the base-target distance | base and target at exactly the same 3D position. The target must be an enemy of the base, so in practice only ... |
| [SIM-02](#sim-02) | SH3Sim / Sim / game | _SimMan::WaveHeight indexes the 65x65 sea grid from unclamped float bits | any obj_Hydro unit whose position became non-finite (SIM-03, zero box/drag data in mods) calls it every sub-st... |
| [SIM-03](#sim-03) | SH3Sim / Sim / game | unit_Airplane autopilot divides by the forward speed (NaN at zero speed) | an airplane whose velocity is exactly zero while the autopilot speed order (m_n3D8) is set, e.g. one placed wi... |
| [GD-04](#gd-04) | camera behaviours / map / GameService | FollowPath: a zero tangent makes the curve parameter infinite/NaN and the camera position NaN for good | an event-camera path segment whose Bezier tangent is zero at the evaluated parameter (coincident control point... |
| [GD-14](#gd-14) | camera behaviours / map / GameService | Optical: message 0xCE48E01F sets the zoom unclamped; a zero zoom divides the field of view by 0 | the only stock sender is CPageDeckgun::Action (PageDeckgun.cpp:116, 137), which sends 1.0 or the value it just... |
| [GD-25](#gd-25) | camera behaviours / map / GameService | RotSpring normalises a zero vector when the target point is at the camera position | the target point (`m_vPoint` in the target's frame) coincides with the camera position, e.g. a camera placed e... |
| [GE-12](#ge-12) | Kernel render / math / sound | Map() divides by zero when an engine reports a zero maximum speed | a unit whose propulsion has "eng_rpm" 0 or a zero StdByMaxRpm in its sound settings, with the engine on (mods ... |
| [GE-27](#ge-27) | Kernel render / math / sound | QuatToColor turns NaN components into a set top bit of the packed colour | a NaN colour or alpha reaching the packer (e.g. the 0/0 transparency case noted in the audit). Rare, data/stat... |
| [GE-28](#ge-28) | Kernel render / math / sound | numeric edges of the Math helpers (NaN or untouched outputs) | (1) data with non-uniformly scaled / mirrored node matrices converted to quaternions; (2) a zero sun / moon / ... |

<a id="col-11"></a>
### COL-11: Bad Zones.cfg values produce inf/NaN damage and accept invalid fathers

- **Verdict:** confirmed (mods only; stock Zones.cfg has no such values)
- **Cause:** SH3ZonesProps.cpp ~402-451: `t->m_fDamageFactor = 1.0f / hp` (HitPoints 0 -> +inf; a 0-damage hit gives 0 * inf = NaN and m_fLevel stays NaN, every compare false) and `t->m_fFloodRate = 1.0f / FloodingTime` (0 -> inf; `m_fFloodRate * m_fWater * dt` is NaN when m_fWater is 0, and CZoneState::Update's `f > 1` / `f < 0` clamps do not catch NaN, so m_fFlood becomes NaN). Father is only tested `> m_nTypes - 1`, so values < -1 are kept and later used as indices.
- **Trigger:** a modded Zones.cfg with HitPoints=0, FloodingTime=0 or Father < -1. Stock: 193 HitPoints entries, FloodingTime values 6..120, Father values 30..42: none bad.
- **Effect:** NaN zone levels/flooding: the zone's effect restarts every tick (`m_pLevels[i] != NaN`), the replicated byte is (int)NaN, NaN flooding reaches the hydro/buoyancy code (possible NaN ship state); a negative father is an out-of-bounds index.
- **Fix:** keep the modder-visible meaning of 0 ("destroyed by any damage" / "floods at once") without NaN: use FLT_MAX instead of inf (`hp > 0 ? 1.0f / hp : FLT_MAX`, same for FloodingTime), so 0 * factor = 0 and any positive amount still saturates at 1; set Father < -1 to -1 with the existing log line.
- **Test:** native unit test of the parse and of CZoneState::Update with HP 0 / FloodingTime 0 (no NaN); a crafted Zones.cfg in a scratch data copy.
- **Notes:** clamping HitPoints to >= 1 (the entry's idea) would change modded behaviour (hits below 1 HP would no longer destroy such a zone); FLT_MAX avoids that.

<a id="col-90"></a>
### COL-90: FadeObject with Time 0, and its "children rendered" bit

- **Verdict:** confirmed (not player-visible: FadeObject is unused in stock; see GAMEPLAY_FIXES)
- **Cause:** FadeObject::Action (FadeObject.cpp:29-50): with Time <= 0, `m_fLeft = m_fTime` is 0 (or negative); `if (m_fLeft > 0) m_fLeft -= dt; if (m_fLeft < 0) {...}`: for exactly 0 neither test fires, so the fade never ends. BeforeRender (:55-68) sets `SetGlobalTransparencyFactor(m_fLeft / m_fTime)` = 0/0 = NaN every frame; it clears bit 0 of +0xB1, renders, and then sets it unconditionally (`|= 1`), so after a fade with DeleteMe off the object keeps bit 0 set whatever it was before (the camera then skips its children, OTLENG_dx.CPP:1485).
- **Trigger:** a mod using FadeObject with Time 0, or with DeleteMe off.
- **Effect:** a permanently NaN-blended object; children no longer drawn.
- **Fix:** treat Time <= 0 as an immediate end (take the m_fLeft < 0 branch); save bit 0 of +0xB1 before LowRender and restore it after.
- **Test:** native unit test of Action/BeforeRender with Time 0 (no NaN factor, controller ends) and with the bit initially clear.
- **Notes:** reclassified from B. Related COL-76.

<a id="col-100"></a>
### COL-100: BezierWP numeric/NULL edge cases

- **Verdict:** confirmed (mods / damaged data)
- **Cause:** BezierWaypoint.cpp: UpdateBezier (:110-114) normalises `next->world.t - this->world.t` when the next waypoint has a zero tangent; for two waypoints at the same position that is a zero vector (NaN tangent); :126 and :132 `obj->parent->world.m` without a parent test; Load (:291-306) reads `data + 8` as a string and 24 bytes of the old record with no size test; GetEventCoef / GetEventName (:276-278) index m_pEvents with no bound.
- **Trigger:** an event-camera path with coincident waypoints, a waypoint object at the root, a short data block (damaged file), or a caller passing a bad event index.
- **Effect:** NaN camera path (camera vanishes / NaN view), NULL-deref CTD, reads past the block.
- **Fix:** skip the normalisation (use a zero tangent) when the offset length is below an epsilon; use identity rotation without a parent; require size >= 24 (and a terminator for the name test) in Load; bound the event index (return 0 / NULL). Valid paths unchanged.
- **Test:** native unit tests per case.
- **Notes:** none.

<a id="mis-33"></a>
### MIS-33: Air strike placement divides by the base-target distance

- **Verdict:** confirmed
- **Cause:** CreateAirStrike (MisFight.cpp:288-293) computes `dist = sqrt(dy*dy + dz*dz + dx*dx)` between `from` (base) and `to` (target) and then `offX = offX / dist * 41000.0; offZ = offZ / dist * 41000.0;` with no zero test; dist == 0 gives 0/0 = NaN.
- **Trigger:** base and target at exactly the same 3D position. The target must be an enemy of the base, so in practice only a crafted mission, or a multiplayer client receiving a CCreateAirStrikeMsg with equal from/to coordinates. Practically unreachable in normal play.
- **Effect:** aircraft created at NaN coordinates; NaN then spreads into the mission engine, contacts and rendering of those units (erratic behaviour, possible later crash).
- **Fix:** `if (dist == 0.0) { offX = 41000.0; offZ = 0.0; } else { ...existing... }` (exact zero only, so every non-faulting case is bit-identical).
- **Test:** native unit test of the placement math with from == to.
- **Notes:** none.

<a id="sim-02"></a>
### SIM-02: _SimMan::WaveHeight indexes the 65x65 sea grid from unclamped float bits

- **Verdict:** confirmed
- **Cause:** `i = (*(int*)&fz & 0x7fffff) * 65 + (*(int*)&fx & 0x7fffff)` (Sim.cpp:378) relies on fx/fz being in [2^23, 2^23+64]. For a NaN/inf x or z (or a zero sea scale at CGameSim +0x36C/+0x374, giving x/0) fx is NaN and the masked mantissa is 0x400000 or more, so `i` is ~2.7e8 and `vertices[i*3+1]` / `s_aWaves[i]` read far outside the grid.
- **Trigger:** any obj_Hydro unit whose position became non-finite (SIM-03, zero box/drag data in mods) calls it every sub-step; also a broken environment with a zero sea period. Stock data: not reachable without an upstream NaN.
- **Effect:** access violation in SH3Sim (CTD); this is the sink where physics NaNs turn into crashes.
- **Fix:** before the index, `if (!(fx >= 8388608.0f && fx <= 8388672.0f) || !(fz ...)) return 0 (and *v = 0)`, or clamp both indices to 0..64. Finite inputs give the same index as now.
- **Test:** emucheck on 0x100018c0 with x = NaN / inf and a fake CGameSim; native unit test of the index formula over random finite inputs (unchanged result).
- **Notes:** fixing the sink hides the upstream NaN; keep the upstream fixes (SIM-03) too.

<a id="sim-03"></a>
### SIM-03: unit_Airplane autopilot divides by the forward speed (NaN at zero speed)

- **Verdict:** confirmed
- **Cause:** `roll = m_v2A0.v[0] / m_v2A0.v[2] * 10.0f - ...` (SH3Sim/Airplane.cpp:328). m_v2A0 is the body-frame velocity computed in obj_Hydro::vf35 (Hydro.cpp:351) from m_vV; with m_vV = 0 the quotient is 0/0 = NaN, and the clamp `roll < -1 ? -1 : (roll > 1 ? 1 : roll)` passes NaN (a +-inf from vz = 0, vx != 0 is clamped correctly). The wing messages then set NaN angles.
- **Trigger:** an airplane whose velocity is exactly zero while the autopilot speed order (m_n3D8) is set, e.g. one placed with speed 0 in a mission (editor/mods): the first autopilot step after spawn. In flight v[2] is never exactly 0. Rare.
- **Effect:** NaN wing angles -> NaN forces -> NaN position; the next WaveHeight call reads out of bounds (SIM-02): CTD, or the aircraft vanishes.
- **Fix:** compute `roll` with a guarded divisor: `float vz = m_v2A0.v[2]; if (fabs(vz) < 0.1f) vz = vz < 0 ? -0.1f : 0.1f;` (or `roll = 0` when vz == 0 and vx == 0). The value is clamped to +-1 anyway, so in flight (|vz| >> 0.1) the result is unchanged.
- **Test:** emucheck on 0x10003990 with m_vV = 0 and m_n3D8 != 0; check the roll argument passed to Message(1, ...) is finite.
- **Notes:** the safest minimal fix is `if (roll != roll) roll = 0;` after the clamp (bit-identical in every finite case).

<a id="gd-04"></a>
### GD-04: FollowPath: a zero tangent makes the curve parameter infinite/NaN and the camera position NaN for good

- **Verdict:** confirmed (data dependent)
- **Cause:** `CFollowPath::ActionMove` (FollowPath.cpp:170-200, 0x10005be0): `step = v / FP_Length(tan) * 0.1f` (lines 183 and 194) with no zero test. A zero tangent gives step = +inf; `m_fT += step * dt` is inf (or NaN when dt == 0, which Initialize's `Action(0)` passes); inside the loop `dt = m_fT / step` is inf/inf = NaN and `m_fT = step * dt` NaN, which ends the loop (NaN >= 1 is false: no hang, checked). From then on m_fT stays NaN, so GetPoint gives a NaN position every frame; on the way, `CheckForEvents(from, 1.0f, ...)` fires the rest of the segment's events at once.
- **Trigger:** an event-camera path segment whose Bezier tangent is zero at the evaluated parameter (coincident control points / zero waypoint tangents). Stock EventCamera.dat paths were not decoded; mods with hand-made paths are the likely source.
- **Effect:** the event camera (and its CameraTarget#) sits at NaN: black or garbage view until the event ends; NaN positions may reach the sound listener and culling for that time. No crash found.
- **Fix:** if `FP_Length(tan) < 1e-6f`, use the chord length to the next waypoint (or skip to the next segment), and reset `m_fT` to 0 if it is not finite. Normal paths unchanged.
- **Test:** native test of ActionMove with a Bezier of four equal points; m_fT must stay finite.
- **Notes:** none.

<a id="gd-14"></a>
### GD-14: Optical: message 0xCE48E01F sets the zoom unclamped; a zero zoom divides the field of view by 0

- **Verdict:** milder than the entry
- **Cause:** `COptical::Message` 0xCE48E01F (Optical.cpp:162-164) does `SetZoom(m_fZoom = p1)` without the [MinZoom, MaxZoom] clamp used by E020/E021; `SetZoom` (95-103) computes `m_fFov / zoom` and `zoom * m_fNear * 0.5f` and applies them to `sCamera::camlist` without checking `m_bActive`.
- **Trigger:** the only stock sender is CPageDeckgun::Action (PageDeckgun.cpp:116, 137), which sends 1.0 or the value it just read back with 0xCE48E01E. A zero arrives only if E01E returns 0 (no Optical answered) while E01F reaches some Optical, which depends on the camera manager's routing (not traced), or from mods/scripts.
- **Effect:** zoom 0: infinite field of view and zero near plane (broken projection) until the next zoom change; a negative zoom mirrors the view. No crash found.
- **Fix:** clamp p1 to [m_fMinZoom, m_fMaxZoom] in E01F (treat <= 0 as 1), and ignore SetZoom while `!m_bActive`. Stock values (1.0 and the read-back zoom, already inside the range) are unchanged; the `m_bActive` check should be confirmed in-game first because it changes which camera a forwarded zoom affects.
- **Test:** emucheck of 0x100081f0 with p1 = 0.0f; check the camera parameters.
- **Notes:** if the m_bActive part turns out to change the deck-gun view, keep only the clamp.

<a id="gd-25"></a>
### GD-25: RotSpring normalises a zero vector when the target point is at the camera position

- **Verdict:** confirmed (rare state)
- **Cause:** `CRotSpring::Action` (Springs.cpp:157-162): `SprSub(m_vTarget, target, obj->world.t); Normalize(m_vTarget, m_vTarget);` with no length test; a zero difference gives NaN, which CSpring::Action integrates into `m_vOut`, and `asin`/`atan2` turn into a NaN rotation that persists through the spring state.
- **Trigger:** the target point (`m_vPoint` in the target's frame) coincides with the camera position, e.g. a camera placed exactly at the locked object's target point. Rare in stock play (the camera orbits at a distance), possible with mods or degenerate zoom/limits.
- **Effect:** NaN view (black or garbage) for the rest of the lock; no crash found.
- **Fix:** skip the spring update for that frame when the length is below a small epsilon (keep the previous m_vTarget). Normal views unchanged.
- **Test:** native test of Action with target point == camera position; the rotation must stay finite.
- **Notes:** none.

<a id="ge-12"></a>
### GE-12: Map() divides by zero when an engine reports a zero maximum speed

- **Verdict:** milder than the entry
- **Cause:** `Map` (SH3SOUND 0x100011c0) computes `(x - x1) / (x2 - x1)` / `(x - x0) / (x1 - x0)` without a zero test. Callers (SdShipCtl 0x10005c90, SdAirplane 0x100013e0) pass x0 = 0, x1 = m_fMaxRpm, x2 = 2 * m_fMaxRpm, where `m_fMaxRpm = eng_rpm (+0x314) * StdByMaxRpm * 9.549` (recomputed while 0). With m_fMaxRpm = 0 and rpm = x >= 0 the else branch gives `x / 0`: +inf for x > 0, which `Clamp` turns into y2 (max pitch, max volume); NaN only for x == 0 exactly, and only the pitch (the volume path uses `m_fRpm > 2.0f ? Map(...) : 0`).
- **Trigger:** a unit whose propulsion has "eng_rpm" 0 or a zero StdByMaxRpm in its sound settings, with the engine on (mods / broken entries).
- **Effect:** the engine sound plays at the top pitch whenever it turns; at exactly 0 rpm a NaN pitch goes to SetFrequency (DirectSound rejects it or the buffer plays at an undefined rate) while the volume is 0. No crash.
- **Fix:** in Map return y1 when `x1 == x0` or `x2 == x1`; make Clamp NaN-safe (`!(v >= lo)` -> lo). Normal engines unchanged.
- **Test:** native unit test of Map(0.66, 1, 1.3, 0, 0, 0, x) for x = 0 and 5.
- **Notes:** the audit's "NaN at rpm 0, inf otherwise, pitch and volume become NaN" overstates it: inf is clamped, the volume is never NaN.

<a id="ge-27"></a>
### GE-27: QuatToColor turns NaN components into a set top bit of the packed colour

- **Verdict:** confirmed (mechanism and effect differ from the entry)
- **Cause:** `QuatToColor` (KERNEL 0x1000aea0) uses `COLORBYTE(x, sh) = x < 0 ? 0 : x > 1 ? 0xff << sh : FastFtoi(x * 255) << sh`; both tests are false for NaN. `FastFtoi` (KernelImpl.h:76) is the magic-number conversion `(f + 8388608.0f)` bits `& 0x7fffff`, not fistp: for the x87 default NaN (0xffc00000) it returns 0x400000 (other NaNs: their payload). Shifted: red (<<24) and green (<<16) lose it (0), blue (<<8) sets bit 30 (red byte 0x40), alpha (<<0) sets bit 22 (green byte 0x40) and leaves the alpha byte 0.
- **Trigger:** a NaN colour or alpha reaching the packer (e.g. the 0/0 transparency case noted in the audit). Rare, data/state dependent.
- **Effect:** a NaN alpha gives a fully transparent colour with a green tint bit; a NaN blue adds 0x40 to red; NaN red/green give 0. Wrong colours only, no crash.
- **Fix:** treat `!(x >= 0.0f)` as 0 in COLORBYTE (NaN -> 0). Non-NaN inputs unchanged; NaN colours keep alpha 0 and lose the stray bits.
- **Test:** native unit test of QuatToColor with NaN in each component.
- **Notes:** the audit's "FastFtoi(NaN * 255) = 0x80000000 ... sets the top bit of red" assumed a fistp conversion; the real helper gives 0x400000.

<a id="ge-28"></a>
### GE-28: numeric edges of the Math helpers (NaN or untouched outputs)

- **Verdict:** milder than the entry
- **Cause:** (1) `MatrixToQuat` (KERNEL 0x1000b990), trace <= 0 branch: `sqrt(m[i][i] - m[j][j] - m[k][k] + 1)`. For a rotation scaled uniformly by s > 0 with i the largest diagonal this equals s(4v_i^2 - 1) + 1 >= 1 (trace <= 0 implies v_i^2 >= 1/4), so uniform scale cannot make it negative; only non-uniform scale, shear or a reflection can. (2) `FastNormalize` (0x1000acc0) leaves `r` unwritten when `|v|^2 <= 1e-37`; callers with r != v: SEnvMgr.cpp:1865 (moon), Sky.cpp:97, Sun.cpp:102. (3) `PointProjectionOnLine` (0x1000b450) divides by `|b - a|^2` without a test.
- **Trigger:** (1) data with non-uniformly scaled / mirrored node matrices converted to quaternions; (2) a zero sun / moon / sky vector (object at the origin, uninitialised position); (3) a == b from a caller (none found outside Kernel). All rare.
- **Effect:** (1) NaN rotation (object vanishes / jitters); (2) the previous or uninitialised direction is used; (3) inf/NaN projection.
- **Fix:** clamp the sqrt argument at 0 (`max(0, ...)`), set r to a default (0,0,1) or zeros in FastNormalize's else branch, return 0 when the divisor is 0. Valid inputs unchanged. Do not add a Newton step to FastNormalize: its ~3.4 % error is by design and changing it would alter rendering (B).
- **Test:** native unit tests with a mirrored matrix, a zero vector and a == b.
- **Notes:** the audit's "a scaled or slightly non-orthonormal matrix" overstates (1): uniform scale and rounding noise keep the argument >= ~1.

## Hangs: loops and waits that never end (29)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [COL-20](#col-20) | SH3Collisions / EnvSim / controllers | RestrictMovement hangs with a zero or negative radius | a RestrictMovement controller (mod camera/interior object) with a bad Radius or without geometry. A grep of th... |
| [COL-62](#col-62) | SH3Collisions / EnvSim / controllers | CSensorData sweep loops forever when SweepPeriod is 0 | a sensor definition (mod .sim) with bearing sectors and SweepPeriod 0 or missing. Stock: 22 SweepPeriod values... |
| [COL-70](#col-70) | SH3Collisions / EnvSim / controllers | property.dll record parsing trusts the record sizes (hang and overflow) | a damaged or hand-edited .dat/.sim/.cam/.val controller block (the property records of any object), or a save ... |
| [MIS-10](#mis-10) | Mission / SimData / StateMachine | Mission event "remove group" loop: use-after-free or endless loop | an [Event] of type UpdInst with `Cmd` bit 2 (remove) naming a spawned (persistent) group. Stock data: Cmd valu... |
| [MIS-11](#mis-11) | Mission / SimData / StateMachine | Waypoint loop to itself (or a loop of coincident waypoints) hangs the mission engine | mod / hand-edited mission or campaign waypoint with `Loop=<own index>` (or a loop cycle of coincident waypoint... |
| [MIS-35](#mis-35) | Mission / SimData / StateMachine | Log book load/save show a modal MessageBox per unknown entry | a damaged or hand-edited .clg/.rms/.rmr/.crp file with unknown Type values (load). The save path is unreachabl... |
| [MP-09](#mp-09) | Multiplayer (saves) / MessageNet / Sensors | CReplayMux::Write trusts the message length words: length 0 hangs; a 2-byte chunk uses an uninitialised length; lengths are not clamped to the chunk | the Read path (Replay.cpp:157-166) parses every chunk the reader delivers, i.e. a damaged `.sav`/`.isf` during... |
| [MP-10](#mp-10) | Multiplayer (saves) / MessageNet / Sensors | A NaN chunk time in a save makes the load's fast-forward (Sync) loop forever | a damaged `.sav` or `.isf` (bit rot, truncated copy merged with other data, a hand-edited file). Not reachable... |
| [MP-106](#mp-106) | Multiplayer (saves) / MessageNet / Sensors | Barrier waits: the release depends on self-delivery and a valid clock, and there is no timeout | MP load. A disconnect ends the wait (Disconnect clears the barriers, and IsBarrierSet requires m_bConnected). ... |
| [MP-203](#mp-203) | Multiplayer (saves) / MessageNet / Sensors | A bad TCP length word stalls the client forever and suppresses its own timeout | MP: a corrupt or hostile TCP stream from the server, or a desynchronised decrypt. |
| [MP-206](#mp-206) | Multiplayer (saves) / MessageNet / Sensors | Joining a LAN session blocks the game thread in connect() | MP: joining a listed session whose host no longer answers (a firewall that drops SYNs, or a host that vanished... |
| [GC-08](#gc-08) | EnvSim (gap pass) | UpdateTime hangs when UpdateTime is 0, negative or too small for the time of day | an environment mod with UpdateTime = 0 ("every frame") or a negative or tiny value. Stock data uses a sane val... |
| [SIM-104](#sim-104) | SH3Sim / Sim / game | CSimAIFightNet::SerializeState read loop never ends on a short stream | loading an in-mission save, or a join state, whose AI-fight block is truncated or damaged. Not reached with in... |
| [SIM-105](#sim-105) | SH3Sim / Sim / game | CSimManNet::SerializeState read: zero/stale block size hangs, ammo slot index unbounded | loading an in-mission save or a join state with a damaged flying-ammunition block (any shell or depth charge i... |
| [SIM-114](#sim-114) | SH3Sim / Sim / game | wpn_Cannon ballistics: degree clamp applied to radians, unbounded bisection | mod gun data with "angle" >= 90 deg (wrong drag only) or shell_speed 0 with a range group (hang as soon as the... |
| [GA-14](#ga-14) | sh3.exe pages (gap pass) | GetCompassName can loop forever on a huge negative or -infinite heading | a contact whose heading (c->m_heading, Menu/NavMap.cpp:1424, RadioReports.cpp:823) is -inf or absurdly negativ... |
| [UI-25](#ui-25) | Menu / camera / commands / movies | SubCmd::NextGunCamera can loop forever; m_gunCamera is not set by the constructor | m_gunCamera is written only by Reset (305, -1), ReleaseSelection (173, -1) and SelectGunCompartment (389), who... |
| [UI-40](#ui-40) | Menu / camera / commands / movies | Intro movie: a graph error or abort never ends the playback loop; COM not uninitialised on the no-VMR9 path | a broken intro movie file, a missing or failing codec, or a device loss during the intro (hardware or driver).... |
| [GB-07](#gb-07) | sh3.exe net pages | Host start: StartGame is re-run every frame while the game info says "starting" and Command(6) fails | a failing mission load at start (a missing or corrupt mission on one machine), if Multiplayer.act keeps m_star... |
| [SH3B-42](#sh3b-42) | sh3.exe pages F-Z | Multiplayer start barrier waits forever | the Client handles a peer that leaves: `CClient::OnReceive_PlayerLeft` (Multiplayer/Client.cpp:748-775) remove... |
| [GD-15](#gd-15) | camera behaviours / map / GameService | CommandForward can recurse without end when a forwarding chain loops | two cameras forwarding to each other (or one forwarding to itself). No "CommandForward" in stock data; camera ... |
| [GD-17](#gd-17) | camera behaviours / map / GameService | NavMap: a zoom level below 1 (or PixPerUnit 0) makes the fine grid loop forever | a modded data/menu/cfg/Maps.cfg with a fractional zoom level or PixPerUnit=0. Stock: PixPerUnit=50, ZoomLevels... |
| [SH3A-01](#sh3a-01) | sh3.exe core / careers | Log paging loops never end when one message is taller than the text box (hang) | a single log message (title + text) taller than the text box: a long captain's-log entry (up to 0x3f6 typed ch... |
| [SH3A-40](#sh3a-40) | sh3.exe core / careers | RecoverCrew can loop forever with fractional hit points | a non-integer m_a0. Stock: Basic.cfg [CREW_n] Hp = 10..15 and [MEDALS_CREW] HpStep = 5 / HpStep1stClass = 10 a... |
| [KRN-46](#krn-46) | Kernel / FileManager / Utils / sound / our code | SdMusic: an unchecked CreateThread means an endless wait; "loaded" is published before "owned" | CreateThread failure: out of address space for the thread stack or a thread-count limit (long sessions near th... |
| [A2-EXE-11](#a2-exe-11) | sh3.exe / crew casualties | The fix for the endless casualty loop changed the random draws in cases that did not hang | fractional crew hit points (modded Basic.cfg or an edited crew file) with a mix of values |
| [A2-SIM-03](#a2-sim-03) | SH3Sim / torpedo room state | A corrupt save froze the game for seconds in the torpedo room reader | a cut or corrupt in-mission save or state message with a huge count in a torpedo bank or reserve record |
| [A2-CPK-07](#a2-cpk-07) | SH3Sound / music | The music object's destructor waited 30 s and was then still freed under its loader thread | the music loader thread is still reading a file when the scene is unloaded or the game exits |
| [A3-FIX-03](#a3-fix-03) | SH3Sound.act | The music object's wait for its loader thread had no time limit | not reachable as read: needs a music file read that blocks for good while the object is destroyed |

<a id="col-20"></a>
### COL-20: RestrictMovement hangs with a zero or negative radius

- **Verdict:** confirmed (mods only: no stock data file uses RestrictMovement)
- **Cause:** RestrictMovement::Action (RestrictMovement.cpp:144-185): `sphere[3] = m_fRadius == 0.0f ? obj->geometry->radius : m_fRadius; float step = sphere[3] * 0.5f; float s = step; if (s < len) do { ...; s += step; } while (s < len);` With step <= 0 (Radius < 0, or Radius 0 and a geometry radius of 0) and the object moved (len > 0), s never reaches len. Radius 0 with no geometry dereferences NULL. Push uses `m_pModel->geometry` unchecked, and m_pModel is a raw pointer found once and kept (also copied by the copy constructor).
- **Trigger:** a RestrictMovement controller (mod camera/interior object) with a bad Radius or without geometry. A grep of the stock data folder finds no use of the class.
- **Effect:** infinite loop (game freeze) the first time the object moves; NULL-deref CTD without geometry; use-after-free if the model object is deleted.
- **Fix:** if `!(step > 1e-4f)` skip the stepping loop (do only the final Push); return early when the needed geometry (own or m_pModel's) is NULL; hold m_pModel through an sAutoPointer or re-find it when the sweep result dies. Valid radii behave the same.
- **Test:** native unit test of Action with Radius = -1 and a moved object (terminates).
- **Notes:** a very small positive radius with a long jump (teleport) also gives len / step Push calls in one frame; an iteration cap (e.g. 1000) would bound that, but changes the result only in that pathological case.

<a id="col-62"></a>
### COL-62: CSensorData sweep loops forever when SweepPeriod is 0

- **Verdict:** worse than the entry (it hangs with or without SkipSweep)
- **Cause:** Rotate (SensorData.cpp:236-251) and RotateToTarget (:322-331) compute `step = m_fTotalArc / m_fSweepPeriod * dt`; SweepPeriod defaults to 0 and is not validated, so with any bearing sector (m_fTotalArc > 0) step = +inf. Then either Sweep's `while (step > 0.0f) { ...; step -= d; }` (inf - d stays inf) or WrapAngle's `while (r > 360.0f) r -= 360.0f;` (:19-27, inf stays inf) never ends; WrapAngle is used on the non-SkipSweep path too (`m_fAngle = WrapAngle(m_fAngle, step)`). WrapAngle also never ends for finite |r| beyond about 2^32 (r - 360 == r in float).
- **Trigger:** a sensor definition (mod .sim) with bearing sectors and SweepPeriod 0 or missing. Stock: 22 SweepPeriod values found in the data, all 5-30 s.
- **Effect:** infinite loop (game freeze) the first time the sensor rotates.
- **Fix:** in CSensorData::Action (start-up) treat `m_fSweepPeriod <= 0` as "no sweep" (step = 0) or clamp it to a minimum (e.g. 0.01 s); in WrapAngle replace the loops by fmod for |r| > 720. Valid data is unchanged (fmod gives the same result for the small values that occur).
- **Test:** native unit test of Rotate with SweepPeriod 0 and one sector (terminates); WrapAngle(1e12, 0).
- **Notes:** with no sectors m_fTotalArc is 0 and 0/0 gives NaN angles instead of a hang; the same guard fixes that.

<a id="col-70"></a>
### COL-70: property.dll record parsing trusts the record sizes (hang and overflow)

- **Verdict:** confirmed (damaged or hand-made files only)
- **Cause:** CProperty::Load (property/property.cpp:153-168) tests `if (n + 4 > size) return;` in 32-bit unsigned arithmetic: n = 0xFFFFFFFC gives n + 4 == 0, the test passes, and `size -= n + 4; data += n + 4;` add 0, so the loop never ends (0xFFFFFFFD..F advance by 1..3 bytes and misalign the walk); strcmp(data + 4, name) also reads an unterminated name past the record. CAllocListProp::LoadValue (:296-327) counts with `for (m_nCount = 0; p < end; m_nCount++) p += *(unsigned int *)p + 4;`, which never advances for 0xFFFFFFFC (hang), reads a size field that may straddle `end`, and allocates `m_nElemSize * m_nCount` without overflow check. CArrayProp::LoadValue (:263-273) passes `*(unsigned int *)p` as the child's size without comparing it with the bytes left, so the child parses past the block.
- **Trigger:** a damaged or hand-edited .dat/.sim/.cam/.val controller block (the property records of any object), or a save that carries property data. Files written by the game/editor are always consistent.
- **Effect:** a hang at load (infinite loop), or reads past the data buffer (garbage values, a CTD if it runs off the mapping).
- **Fix:** in every record walk test `n > size - 4` (with size >= 4 known) instead of `n + 4 > size`; in CAllocListProp stop counting when `*(unsigned *)p > end - p - 4`; in CArrayProp pass `min(*(unsigned *)p, data + size - p - 4)`. Valid files parse exactly as now.
- **Test:** native unit tests of the three functions with crafted buffers (n = 0xFFFFFFFC, a size larger than the block); emucheck on 0x10001840 with the same buffer (must return).
- **Notes:** related COL-71, COL-72 (same file, same class of input).
- **Follow-up COL-70b (2026-11-28):** CArrayProp's loop still stepped over an element whose size ran past the array: `p += size + 4` could wrap below `data`, the `p + 4 >= end` test then passed, and the next size was read from the wrapped pointer. Real data does this: GWX's and OneAlex's `data\Library\particles.dat`, effect `Oil_spot` (the oil slick), where the third key of the 6-key `Color` array says 10 bytes instead of 8 (a hex-edit slip next to the retuned colour bytes); the next size is the float -71.5 (0xC28F0000). The original and our build read on from wherever the pointer lands: garbage colour keys 4-6 when that memory is mapped, a crash at start-up when it is not (seen with OneAlex, dump sh3.exe.19656.dmp: property.dll CArrayProp::LoadValue `mov ecx,[esi]`, esi 0x016a4c6c). Fix: an element size past the array's end ends the array (keys 4-6 of that effect keep their defaults). Stock data has no such record (scan of stock, GWX and OneAlex: 1 bad record each in GWX and OneAlex).
- **Follow-up COL-70c (2026-11-28):** the full audit (MALFORMED_PROPERTY_DATA.md) found that COL-70's CAllocListProp count stopped *before* a record whose size runs past the list, where the original counted it and loaded it: OneAlex's `Library\TheDarkWraith_Pilot_Ejection_Particles.dat` lost its only object particle. Now that record is counted, then the count stops; CArrayProp loads it bounded and ends the list. The audit found no other case HEAD does not handle safely.

<a id="mis-10"></a>
### MIS-10: Mission event "remove group" loop: use-after-free or endless loop

- **Verdict:** confirmed
- **Cause:** DoUnitEntryEvent (MisEvTrigObj.cpp:169-171), for a persistent group: `while (group->m_units.m_size) mgr->m_pRemover->RemoveUnit(group->m_units.m_data[0]);`. The call is vtable +0x2c of the CMisUnitsConfig (verified: sh3.exe 0x4b5c63 `call [edx+0x2c]`; vtable 0x52a284 +0x2c = 0x4ba4d0 = ResetUnitObject). ResetUnitObject only destroys the 3D object (`m_pClass->Destroy(obj, m_bServer, 1)`, then `unit->m_pObject = 0` on the server) and never removes the unit from the group. The loop ends only if Destroy synchronously reaches OnUnitRemoved -> RemoveUnitFromGroup; then the last removal DeleteGroup()s the group and the loop condition reads `group->m_units.m_size` from freed memory. If not (deferred destruction, a member with m_pObject == 0, or a client where m_pObject is not cleared), m_units[0] never changes and the loop spins forever.
- **Trigger:** an [Event] of type UpdInst with `Cmd` bit 2 (remove) naming a spawned (persistent) group. Stock data: Cmd values are only 1, 4 and 5 (no bit 2), so it is unreachable in stock; mods/custom missions only.
- **Effect:** freeze of the game, or a use-after-free read of the deleted group (a crash only with an unlucky heap).
- **Fix:** copy the unit pointers first and call RemoveUnit once per copied unit; afterwards look the group up by pointer in m_pMission->m_groups, and if it still exists with units, finish with m_pMission->DeleteGroup (the non-persistent branch). Every 3D object is then removed exactly once, as the loop intends.
- **Test:** in game only, with a crafted mission whose event removes a spawned group (Destroy is engine code, not practical in emucheck).
- **Notes:** whether Destroy is synchronous was not settled; both outcomes are faults, so the fix is needed either way.

<a id="mis-11"></a>
### MIS-11: Waypoint loop to itself (or a loop of coincident waypoints) hangs the mission engine

- **Verdict:** confirmed
- **Cause:** EvolveUnit (MissionEngine.cpp:211-295) and EvolveRandomGroupInstance (:303-346) loop `while (dt > 0.0 && speed != 0.0f)`. Reaching a waypoint subtracts `time = dist / (speed * 0.515)`; after the unit is moved onto a waypoint, a jump (`wp->m_nJumpTo`, taken when `RandomInt(100) < wp->m_nJumpChance`) back to the same waypoint (or to another at the same position) has dist == 0, so time == 0 and dt never decreases. With LoopProbability 100 (the default) and a non-zero Speed on that waypoint the loop never exits. A negative waypoint Speed makes time negative, so dt grows, and a looping route then also never ends.
- **Trigger:** mod / hand-edited mission or campaign waypoint with `Loop=<own index>` (or a loop cycle of coincident waypoints) and LoopProbability 100, or negative Speed on a looping route. Stock data: no self-loop. Low likelihood, editor typo class.
- **Effect:** the game freezes (100% CPU in MissionEngine.dll) at mission start (DoInitialEvolve) or at the next 91 s logic step.
- **Fix:** count waypoint transitions in one call and break when it exceeds e.g. 2 * waypoint count + 2 (leave the remaining dt unused, unit stays on the waypoint). Valid routes never take more than one lap per step unless dt covers more than a lap; to keep that case identical, only count transitions that consumed `time <= 0` (zero/negative-length legs).
- **Test:** emucheck harness on EvolveUnit with a crafted unit (2 waypoints, waypoint 1 Loop=0 at the unit position, Speed 5); original does not return within an instruction budget, fixed version returns.
- **Notes:** the "zero-time only" counter keeps every real route bit-identical.

<a id="mis-35"></a>
### MIS-35: Log book load/save show a modal MessageBox per unknown entry

- **Verdict:** confirmed
- **Cause:** CLogbook::Load (Logging.cpp:90) calls `MessageBox(0, "Don't know how to load this log entry!!", ...)` for every entry whose Type is unknown, and CLogbook::Save (:128) for every entry whose class is not LOG_TEXT. A modal box with no owner window, raised from the full-screen D3D game, is usually hidden behind the game window and blocks the game thread until it is dismissed, once per entry.
- **Trigger:** a damaged or hand-edited .clg/.rms/.rmr/.crp file with unknown Type values (load). The save path is unreachable in practice: CLogText is the only entry class the game creates.
- **Effect:** the game appears frozen (apparent hang; pressing Enter blindly dismisses each box).
- **Fix:** replace the MessageBox calls with a log line (WriteLog) and skip the entry; behaviour for valid files is unchanged.
- **Test:** crafted .clg with one unknown Type, loaded in game (or a native test of Load with the MessageBox stubbed).
- **Notes:** none.

<a id="mp-09"></a>
### MP-09: CReplayMux::Write trusts the message length words: length 0 hangs; a 2-byte chunk uses an uninitialised length; lengths are not clamped to the chunk

- **Verdict:** confirmed
- **Cause:** Replay.cpp:241-276: `for (i = 1; i < size; ) { ... len = w & 0x3ff; ... if (len) i += len; }`. A header word whose low 10 bits are 0 never advances i (endless loop; a legitimate MessageNet length always includes the 2-byte header, Message.cpp:552 `end - start`). `w` is uninitialised (Replay.cpp:227) and the read fails on the first word when size == 2 (`pos + 2 > size`), so its garbage length is used. After a failed read the stream stays in error and `w` keeps the previous value. `i + len` is never compared with size, so SerializeBytes copies up to 1023 bytes past the end of the chunk buffer (`new char[m_nSize]`, Replay.cpp:614) into streams B/C.
- **Trigger:** the Read path (Replay.cpp:157-166) parses every chunk the reader delivers, i.e. a damaged `.sav`/`.isf` during a load (CPageModeB::Sync). The Post path gets well-formed packets from CMessenger::Send. Network packets reach it only in MP (source A = client).
- **Effect:** a hang of the load screen (game must be killed) for a zero length; a heap over-read for a long length (CTD only if it crosses the end of the heap region; on load sources B/C are null, so the copied garbage is not written anywhere).
- **Fix:** stop the loop when the 2-byte read fails or `len < 2`, and clamp `len` to `size - i` (break when it does not fit). Well-formed chunks are parsed exactly as now.
- **Test:** emucheck harness on CReplayMux::Write (0x1000adb0) with a chunk {machine, 0x00, 0x00} (must return), {machine, 0x01} (size 2) and a word with length 0x3FF in a 6-byte chunk; or a crafted `.sav` with such a chunk.
- **Notes:** MessageNet's own Update loop has the same zero-length hang (`in.m_pos = start + header`, Message.cpp:766) - the KNOWN entry; both must be fixed for a damaged save to stop hanging.

<a id="mp-10"></a>
### MP-10: A NaN chunk time in a save makes the load's fast-forward (Sync) loop forever

- **Verdict:** confirmed
- **Cause:** PageModes.cpp:253-270 loops `while (r->GetChunkTime(&a, &b))` and relies on the messenger's Update consuming the head chunk; CReplayReader::GetChunk (Replay.cpp:524) only hands it out when `m_fStart <= m_Timer.m_fOffset`. Sync sets the offset to a = the chunk's m_fStart. If m_fStart is NaN (raw file float), the compare is false, the chunk is never consumed and GetChunkTime keeps returning true. (+inf passes: inf <= inf.)
- **Trigger:** a damaged `.sav` or `.isf` (bit rot, truncated copy merged with other data, a hand-edited file). Not reachable from a correctly written save.
- **Effect:** hang of the load screen.
- **Fix:** in Sync, if `!_finite(a)` drop the head chunk (or stop and fail the load), and break when an Update left the same chunk at the head (no progress). Valid saves take exactly the same path.
- **Test:** crafted `.sav` with one chunk whose time field is 0x7FC00000; emucheck harness on CPageModeB::Sync with a fake reader.
- **Notes:** none.

<a id="mp-106"></a>
### MP-106: Barrier waits: the release depends on self-delivery and a valid clock, and there is no timeout

- **Verdict:** unsettled
- **Cause:**  - The host counts itself only by receiving its own 0x66 broadcast (OnSetBarrier), and its m_bSet is cleared only by its own 0x67. - The release time `GetTimeMs() + 1500` (OnTimeout) is compared with m_nTime, which is 0 when `GetTime()` fails (Action :1332). - PageGame.cpp:563-566 `while (barrier->Wait(1)) mp->Action(0);` has no timeout and no cancel. - Whether the library delivers a client's own broadcast to itself is library behaviour that our sources do not show.
- **Trigger:** MP load. A disconnect ends the wait (Disconnect clears the barriers, and IsBarrierSet requires m_bConnected). A freeze therefore needs a peer that stays connected but never sets the barrier, or a broken self-delivery or clock.
- **Effect:** the load screen hangs, until a peer times out (~120 s) or forever.
- **Fix:** put a total wait limit (e.g. 60 s) in the PageGame loop, then leave the session with an error. Counting the host locally changes the protocol; do that only once the self-delivery question is settled.
- **Test:** in-game only (two machines), or a native test with a fake client.
- **Notes:** none.

<a id="mp-203"></a>
### MP-203: A bad TCP length word stalls the client forever and suppresses its own timeout

- **Verdict:** confirmed
- **Cause:** GSMessage.cpp:141-147 ReadMsg runs `if (len > size) return 0;` ("wait for more data") before `if (len > 0x1000) return -3;`, so a length word above the FIFO capacity always means "wait". Poll_ReadTCPMessages (GameClient.cpp:1215-1218) then fails `m_Fifo.Write` once the FIFO is full and returns GSERR_NOMEM every frame (the received bytes are dropped). Process (:1290-1295) returns before Poll_ReadUDPMessages, PollPing and PollTimeout.
- **Trigger:** MP: a corrupt or hostile TCP stream from the server, or a desynchronised decrypt.
- **Effect:** the session freezes for this client, and it never disconnects (no timeout).
- **Fix:** in ReadMsg, test `len > 0x1000` and `len < GS_MSG_HEADER` before `len > size`. On a FIFO overflow in Poll_ReadTCPMessages, Disconnect and call OnDisconnected.
- **Test:** native unit test feeding a header with length 0xFFFF.
- **Notes:** Poll_ReadTCPMessages runs ProcessMessage (the callbacks) and then `m_Fifo.Read(0, n)` on `this`, which is the second use of the freed client in MP-101.

<a id="mp-206"></a>
### MP-206: Joining a LAN session blocks the game thread in connect()

- **Verdict:** confirmed
- **Cause:** GameClient.cpp:616-640 CGameClient::Connect calls `a.Lookup(addr, port)` (which may resolve a name) and `m_Tcp.Connect(&a)`, a plain blocking `connect()` (GSSocket.cpp:256). The socket is only switched to non-blocking afterwards (`SetOption(1, 0)`).
- **Trigger:** MP: joining a listed session whose host no longer answers (a firewall that drops SYNs, or a host that vanished within the 3 s list expiry).
- **Effect:** the game freezes for the TCP connect timeout (about 21 s on Windows), then reports the error.
- **Fix:** set the socket non-blocking before connect and poll for completion (select with a timeout) in the client's Process; or run the connect on the master's worker thread.
- **Test:** in-game only (join an unreachable address).
- **Notes:** none.

<a id="gc-08"></a>
### GC-08: UpdateTime hangs when UpdateTime is 0, negative or too small for the time of day

- **Verdict:** confirmed (mods only)
- **Cause:** EnvSim/SEnvMgr.cpp:1376-1377 `while (m_fLastUpdate <= m_fTime) m_fLastUpdate += m_fUpdateTime;`. m_fUpdateTime is the "UpdateTime" property (default 60 s, :1208) and is not bounded. If it is <= 0, or smaller than half an ulp of m_fLastUpdate (about 0.004 s once the time of day passes 65536 s = 18:12), the addition does not move the value and the loop never ends.
- **Trigger:** an environment mod with UpdateTime = 0 ("every frame") or a negative or tiny value. Stock data uses a sane value (the game does not hang).
- **Effect:** the game freezes at the first sky update (mission load), or at 18:12 for tiny values.
- **Fix:** clamp m_fUpdateTime to >= 1 s after loading the properties, or replace the loop with `m_fLastUpdate += m_fUpdateTime * (floor((m_fTime - m_fLastUpdate) / m_fUpdateTime) + 1)` guarded for <= 0. For UpdateTime >= 1 s the result is the same as the loop.
- **Test:** native unit test of UpdateTime with m_fUpdateTime = 0 and 0.001 at m_fTime = 70000.
- **Notes:** none.

<a id="sim-104"></a>
### SIM-104: CSimAIFightNet::SerializeState read loop never ends on a short stream

- **Verdict:** confirmed
- **Cause:** the reader does `SimReadInt(s, &end); end = end - 4 + s->pos; while (s->pos < end) { CAIPoint *p = f->NewPoint(); ... }` (SH3Sim/SimNetEx.cpp:341-388). Every read helper returns without moving `s->pos` once `s->error` is set (Sim/SimSer.h:145-160), and the loop never tests `s->error`. If `end` lies beyond the bytes actually present (a truncated block, a bad length, or `end` uninitialised when the first read already failed) pos stops short of end.
- **Trigger:** loading an in-mission save, or a join state, whose AI-fight block is truncated or damaged. Not reached with intact stock saves.
- **Effect:** endless loop; each turn takes a CAIPoint (free list or `new`) and links it into m_pE8: the game freezes and memory grows until it dies.
- **Fix:** `while (!s->error && s->pos < end)`, and before the loop clamp `end` to `s->size` (or set error when `end > s->size`). Intact streams take exactly the same path.
- **Test:** emucheck on 0x10024760 with a crafted stream whose length word exceeds the buffer; it must return.
- **Notes:** a point allocated in the last turn after the error is half-filled; drop it (or accept the stale fields, as the original already does).

<a id="sim-105"></a>
### SIM-105: CSimManNet::SerializeState read: zero/stale block size hangs, ammo slot index unbounded

- **Verdict:** confirmed
- **Cause:** per block `SimGetIntI(s, &size); ... pos += size; s->pos = pos; } while (pos < len);` (SH3Sim/SimNet.cpp:485-576): a size of 0 never advances pos (endless loop); `size` is a fresh uninitialised local per turn, so after a stream error the loop runs on stack garbage. `slot` goes straight into `Get44988(slot)` = `s_ap44988[slot]` (Sim/Sim.h:174, 1024 entries) and the result's vftable is called (`a->GetClassID()`); the spawned copy's controller from `SimFindCtl(o, SHELL/DEPTHCHARGE_CLASSID, 0)` is written through unchecked.
- **Trigger:** loading an in-mission save or a join state with a damaged flying-ammunition block (any shell or depth charge in flight at save time); a slot >= 1024 or a slot that now holds a non-ammo object needs damaged or foreign data. Rare.
- **Effect:** hang (size 0), or CTD through a wild vftable / NULL controller.
- **Fix:** stop the loop when `s->error || size < 8 || size > len - pos`; reject `slot >= 1024`; skip the block when the found controller is 0. Valid blocks (size >= 8, inside len) are processed exactly as now.
- **Test:** emucheck on 0x1002d5e0 with crafted streams: size 0, slot 5000, truncated block.
- **Notes:** slot 1024 itself is SIM-110.

<a id="sim-114"></a>
### SIM-114: wpn_Cannon ballistics: degree clamp applied to radians, unbounded bisection

- **Verdict:** confirmed (mod data only)
- **Cause:** (1) `a = m_f1C0 * 0.017453292f; a = a < 0 ? 0 : (a > 85.0f ? 85.0f : a);` (Cannon.cpp:384-385) clamps radians against 85, so any angle up to ~4870 deg passes; at >= 90 deg cos(a) <= 0, `u = range / (cos(a) * v)` is huge/negative, the drag bisection is skipped and m_f1C0 keeps the angle as the drag coefficient. (2) vf34 (Cannon.cpp:536-561) loops `while (!(fabs(f) < 5.0f))` without an iteration limit; with shell speed 0 and a non-zero range and angle, Init leaves `hi = 0` (h = 1/inf = 0) and m_f1C0 = a != 0, so vf34 gets `hi = 0`, `ih = 1/0 = inf`, `t = 0`, `f = NaN` forever (t stays 0).
- **Trigger:** mod gun data with "angle" >= 90 deg (wrong drag only) or shell_speed 0 with a range group (hang as soon as the AI or the player's gun asks for a range). Stock guns use sane values (not scanned).
- **Effect:** (1) guns that cannot reach anything; (2) the game freezes.
- **Fix:** clamp to 1.4835299f rad (85 deg; no change for any angle below 85 deg); in vf34 return 0 when `!(hi > 0)` and cap the loop at e.g. 100 iterations (normal data converges in far fewer, so the result is unchanged).
- **Test:** emucheck on 0x1000d9b0 with m_f1BC = 0, m_f1C0 = 0.7: original does not return within N steps, fixed returns 0; random sane inputs give identical results.
- **Notes:** (1) only changes behaviour for data >= 85 deg, which is already broken; acceptable as A.

<a id="ga-14"></a>
### GA-14: GetCompassName can loop forever on a huge negative or -infinite heading

- **Verdict:** unsettled
- **Cause:** `while (heading < 0) heading += 360.0f;` (SH3/Pages/MenuUtils.cpp:640-646): for -inf, or any value below about -8.6e9 (where 360 is less than half an ulp), the addition no longer changes the value. NaN and positive values do not loop.
- **Trigger:** a contact whose heading (c->m_heading, Menu/NavMap.cpp:1424, RadioReports.cpp:823) is -inf or absurdly negative. No producer of such a heading was found; contact headings come from finite angles.
- **Effect:** if reached, the game freezes when the map label or contact report is formatted.
- **Fix:** `if (!(heading > -1e7f && heading < 1e7f)) heading = 0; heading = fmodf(heading, 360.0f); if (heading < 0) heading += 360.0f;`. Same result for every finite heading of normal magnitude.
- **Test:** native test of GetCompassName over -720..720 (identical strings) and with -INFINITY (returns).
- **Notes:** cheap guard; keep it.

<a id="ui-25"></a>
### UI-25: SubCmd::NextGunCamera can loop forever; m_gunCamera is not set by the constructor

- **Verdict:** milder than the entry (probably unreachable)
- **Cause:** NextGunCamera (sh3commands/InOutCmd/SubCmd.cpp:759-787) runs `do { if (FindTubeSystem(...gun)) break; gun = next(gun) in 9->10->11->9 } while (gun != m_gunCamera);`. It ends only when it finds a gun or comes back to m_gunCamera. Only the values -1 and 7 are first replaced by the start gun (770-771), so any m_gunCamera outside {-1, 7, 9, 10, 11} on a boat without guns 9-11 never ends. The ctor (271-279) does not set m_gunCamera.
- **Trigger:** m_gunCamera is written only by Reset (305, -1), ReleaseSelection (173, -1) and SelectGunCompartment (389), whose callers pass only 7, 9, 10 and 11 (SubCmd.cpp:928-940). SH3Commands::Reset (SH3Commands.cpp:79-89) calls Reset on every handler, so the uninitialised value would only be seen if Cycle_flak_cam (1104) ran before the first Reset. I found no such path.
- **Effect:** if reached, the game hangs (an endless loop in the command thread).
- **Fix:** `m_gunCamera = -1;` in the ctor, and bound the loop to 3 iterations (`for (int n = 0; n < 3 && gun != m_gunCamera; n++)`). For every value the code assigns, the loop already ends within 3 steps, so behaviour is unchanged.
- **Test:** a native unit test or an emucheck harness on 0x00512470 with m_gunCamera = 0 and a stub FindTubeSystem that always returns NULL. The original never returns.
- **Notes:** the hang is real only for a garbage start value, which current call orders do not produce.

<a id="ui-40"></a>
### UI-40: Intro movie: a graph error or abort never ends the playback loop; COM not uninitialised on the no-VMR9 path

- **Verdict:** confirmed
- **Cause:** PlayMovieInWindow (Intro/Windowless.cpp:140-153) loops `while (g_bPlaying)`, and only CloseClip (247-275) clears g_bPlaying. HandleGraphEvent (415-438) calls CloseClip only for `EC_COMPLETE`. EC_ERRORABORT / EC_USERABORT / EC_ERROR_STILLPLAYING are freed and ignored, so after a stream error the graph stops but the loop keeps sleeping and pumping messages. Only ESC, Space or a click (WndMainProc 478-491) ends it. PlayIntroMovie (595-631) returns on the `!VerifyVMR9()` path without the `CoUninitialize()` that matches its successful CoInitializeEx.
- **Trigger:** a broken intro movie file, a missing or failing codec, or a device loss during the intro (hardware or driver). Rare, but stock-reachable.
- **Effect:** a black screen until the player presses a key or clicks. If the window lost focus it looks like a hang. A COM init count off by one on systems without VMR9 (harmless).
- **Fix:** in HandleGraphEvent, also call CloseClip (and break) for EC_ERRORABORT, EC_USERABORT and EC_ERROR_STILLPLAYING. Call CoUninitialize before the VerifyVMR9 failure return. A normal playback ends the same way.
- **Test:** in-game only with a truncated intro file, or a native harness feeding HandleGraphEvent a fake IMediaEventEx that returns EC_ERRORABORT.
- **Notes:** none.

<a id="gb-07"></a>
### GB-07: Host start: StartGame is re-run every frame while the game info says "starting" and Command(6) fails

- **Verdict:** unsettled
- **Cause:** CPageNetSession::Action (PageNetSession.cpp:839-847) calls StartGame whenever `info->m_starting` (CNetGameInfoS +0x1b8, owned by Multiplayer.act), and first closes a running message box (`m_done = true`). StartGame (484-507) on `!NetStateS()->Command(6, mission)` shows an error box and returns without changing m_open, m_netID or any start flag. Nothing in sh3.exe clears m_starting. It is never written in the reconstructed sh3.exe source, and I could not find where Multiplayer.act resets it.
- **Trigger:** a failing mission load at start (a missing or corrupt mission on one machine), if Multiplayer.act keeps m_starting set or the status at 5.
- **Effect:** each frame SetCampaignDate, SetCrewConfig (a crew_config_*.cfg reload), LoadDefaultSettings and sync Start run again, and the box is shown again. A flickering error box, and the room cannot be left normally.
- **Fix:** a member flag `m_startFailed` set on the failure path. Skip StartGame while it is set and leave the session (Command(0)) after the first failure. A successful start is unchanged.
- **Test:** a native harness with a stub INetState whose Command(6) fails: count StartGame calls over 10 frames.
- **Notes:** needs a look at Multiplayer.act's handling of a failed Command(6) to settle it.

<a id="sh3b-42"></a>
### SH3B-42: Multiplayer start barrier waits forever

- **Verdict:** milder than the entry
- **Cause:** `CPageGame::ResetAlpha` (PageGame.cpp:562-569, 0x44ce80): `barrier->Enter(1); while ((barrier = GetBarrier()) != NULL && barrier->Wait(1)) mp->Action(0);` has no timeout and no window message pump (DoFrame is not called; `mp->Action` only services the network).
- **Trigger:** the Client handles a peer that leaves: `CClient::OnReceive_PlayerLeft` (Multiplayer/Client.cpp:748-775) removes it from every barrier's sources and decrements `m_nPlayers`, so the host releases the barrier (`OnTimeout` 1249: `m_nSources >= m_nPlayers`), and a lost host disconnects the client (`IsBarrierSet` returns false when `!m_bConnected`). The wait is endless only when a peer stays connected but never reaches the barrier (it hangs while loading), or when the transport never reports the drop. Multiplayer only, rare.
- **Effect:** the loading screen stays forever and Windows marks the window "not responding" (no message pump); the game must be killed. No corruption.
- **Fix:** pump messages (PeekMessage loop) and add a timeout (e.g. 120 s) after which the session is left with the existing "connection lost" message. Normal loads end long before the timeout, so no change.
- **Test:** in-game only (two machines, suspend one during load); or a native test with a mock barrier that never releases.
- **Notes:** the entry's "peer that crashes or drops" is handled by the player-left path whenever the transport notices the drop.

<a id="gd-15"></a>
### GD-15: CommandForward can recurse without end when a forwarding chain loops

- **Verdict:** confirmed (mods only)
- **Cause:** `CCommandForward::Message` (CommandForward.cpp:66-78, 0x10004130) sweeps every message over the ToCamera camera's behaviour hierarchy (`utl::FullHSweep::Sweep(cam, &sweep, 0, 0x19)`) with no re-entrancy guard; a CommandForward reached by that sweep that points back sends it again.
- **Trigger:** two cameras forwarding to each other (or one forwarding to itself). No "CommandForward" in stock data; camera mods only.
- **Effect:** unbounded recursion: stack overflow, CTD on the first camera command.
- **Fix:** a static depth counter (return when already inside Message for the same message). Non-looping chains unchanged.
- **Test:** native test with two CommandForwards pointing at each other.
- **Notes:** class should arguably be "crash (stack overflow)"; filed under hang (loop) as the nearest class.

<a id="gd-17"></a>
### GD-17: NavMap: a zoom level below 1 (or PixPerUnit 0) makes the fine grid loop forever

- **Verdict:** confirmed (mods only)
- **Cause:** `CMapView::LoadConfig` (Menu/NavMap.cpp:1482-1511) accepts a ZoomLevels entry when `atof(p) != 0.0` but stores `m_zooms[i] = atol(p)`, so "0.5" becomes 0. `GetRange` (1283-1292) returns `m_zooms[m_zoom] * m_width` = 0 (also with PixPerUnit 0), and `DrawGrid(range 0)` (1035-1085) runs `while (x < m_mapRight) { ...; x += range; }` with `x = x0 * 0 = 0`, which never advances while `m_mapRight > 0`. The same zero is a divisor in DrawShape (`2.0f / m_zooms[m_zoom]`), DrawRuler and DrawSensorArcs.
- **Trigger:** a modded data/menu/cfg/Maps.cfg with a fractional zoom level or PixPerUnit=0. Stock: PixPerUnit=50, ZoomLevels are integers >= 1.
- **Effect:** the game freezes when the map is drawn at that zoom; float divisions give inf elsewhere.
- **Fix:** in LoadConfig reject (skip) zoom levels whose `atol` is < 1 and PixPerUnit <= 0 (fall back to the defaults); in DrawGrid return when `range < 1`. Stock configs unchanged.
- **Test:** native test of LoadConfig with "0.5,1,2"; emucheck of DrawGrid (0x4a4620) with range 0 must return.
- **Notes:** the UI-20 uninitialised `m_zooms` case (other part) leads to the same loop.

<a id="sh3a-01"></a>
### SH3A-01: Log paging loops never end when one message is taller than the text box (hang)

- **Verdict:** confirmed
- **Cause:** `CountLogPages` (0x00449850) and `CMenuTextImg::CountPages` (0x004496a0) only advance `msg` in the "fits" branch `if (msg->m_lines + used < lines)`; the else branch resets `used = 0` and counts a page without advancing. When `msg->m_lines >= lines` the else branch repeats with `used == 0` forever. `m_lines` comes from `CFontBase::ComputeLines` (game/font.cpp:200), which caps only at FONT_MAX_LINES, not at the box height. Second defect in the same loops: `if (!msg->IsValid(0)) msg = msg->m_next;` is followed by `msg->m_lines` without a NULL test (invalid last message = NULL read) and does not loop over several invalid messages.
- **Trigger:** a single log message (title + text) taller than the text box: a long captain's-log entry (up to 0x3f6 typed characters), a long mod/translated log or academy page, or a box shorter than one line (`lines == 0` hangs on any message). Stock texts: unlikely; player-written long entries: plausible.
- **Effect:** the UI thread spins at 100 % CPU when the page opens (log page per frame, academy manual); only killing the process ends it. Invalid last message: NULL read, CTD.
- **Fix:** in the else branch, if `used == 0` count the message as a page of its own and advance (`(*pages)++; msg = msg->m_next;`); skip invalid messages in a `while (msg && !msg->IsValid(0))` loop and `break` on NULL. Apply the same rule in `DrawPage`/`DrawLogText` (draw a tall message alone, clipped) so page counts and drawing agree. Messages that fit are paged exactly as before.
- **Test:** emucheck harness on 0x00449850 with a crafted CLogMessage list (one message with m_lines > lines; and an invalid message last) and a stub font returning a fixed GetLinesFit; the original hangs (step limit) / faults, the fix returns.
- **Notes:** DrawPage's skip loop does not hang (it breaks on `++skipped == page`) but would stall on the tall message; covered by the same fix.

<a id="sh3a-40"></a>
### SH3A-40: RecoverCrew can loop forever with fractional hit points

- **Verdict:** confirmed (mods / edited crew files only)
- **Cause:** in `RecoverCrew` both loops only make progress on members with `m_a0 >= 0`: `while (count <= n) { for (...) if (m_a0 >= 0) { TickRecovery; if (m_a0 <= -1) remove; n -= 1; } }` and `while (n > 0) { k = random; if (m_a0 >= 0) {...; n -= 1;} }`. `TickRecovery` (0x00427af0) subtracts 1; a member whose m_a0 lands in (-1, 0) (wounded) stays in `list[]` but is skipped. When every remaining entry is in (-1, 0), neither `count` nor `n` changes: endless loop.
- **Trigger:** a non-integer m_a0. Stock: Basic.cfg [CREW_n] Hp = 10..15 and [MEDALS_CREW] HpStep = 5 / HpStep1stClass = 10 are integers, and all in-game changes are +-1 / +2 / reset to Hp, so stock never produces fractions. Reached by a mod with fractional Hp / HpStep, or a crew file with a fractional HitPoints (loaded into m_a0, PageBarracks.cpp:155), then enough hits in one tick to wound everyone in the list.
- **Effect:** the game freezes (100 % CPU) during combat.
- **Fix:** remove the entry once `m_a0 < 0` (not only `<= -1`) in both loops, or `break` when a full pass changed nothing. With integer hit points the same members are hit in the same order (an entry with m_a0 in (-1,0) cannot exist), so stock play is unchanged.
- **Test:** emucheck on 0x00427bc0 with two members at m_a0 = 0.5 and n = 5 (step limit hit by the original); native unit test.
- **Notes:** related SH3A-54 (B: equality test for recovery).

<a id="krn-46"></a>
### KRN-46: SdMusic: an unchecked CreateThread means an endless wait; "loaded" is published before "owned"

- **Verdict:** confirmed (CreateThread failure is very rare; the ordering race is harmless in effect)
- **Cause:** SH3Sound/SdMusic.cpp StartLoad (0x10004540): `m_bLoaded = false; HANDLE h = CreateThread(0, 0, MusicLoadThread, this, 0, &id); SetThreadPriority(h, ...); CloseHandle(h);` with no test of h; on failure nobody sets m_bLoaded again, and the next StartLoad/Switch spins `while (!m_bLoaded) Sleep(15);` forever. Load (0x100039d0) stores `m_bLoaded = true;` before `if (m_Load.m_pData) m_Load.m_bOwned = true;`; Switch reads `while (!m_bLoaded) ...; if (!m_Load.m_bOwned) return;`, so it can see loaded-but-not-owned and return after it already deleted the current track (`m_bNewTrack` path), leaving m_pTrack NULL.
- **Trigger:** CreateThread failure: out of address space for the thread stack or a thread-count limit (long sessions near the 2 GB limit). The race: a window of a few instructions on multi-core CPUs at each track load.
- **Effect:** CreateThread failure: the game freezes at the next music change (main-thread spin). Race: the music stops until the next state change; no crash.
- **Fix:** on `!h` set `m_bLoaded = true` (no track; Switch then returns as for a missing file); in Load store `m_bOwned` first and publish `m_bLoaded` last with InterlockedExchange (and read it with a volatile/Interlocked read). No change in the normal case.
- **Test:** native unit test with CreateThread stubbed to fail: StartLoad then Switch returns. The race: in-game only (or a stress test calling Load/Switch in two threads).
- **Notes:** combine with KRN-44 (keep the handle, wait on it).

<a id="a2-exe-11"></a>
### A2-EXE-11: The fix for the endless casualty loop changed the random draws in cases that did not hang

- **Verdict:** ours: defect of the stage-2 fix SH3A-40 (a category A fix that changed a non-faulting case). Found by audit 2, CONFIRMED (nit, mod data only).
- **Cause:** `RecoverCrew` (SH3/Pages/PageBarracks.cpp) hangs in the original when every remaining man of its list has a hit-point value between -1 and 0. SH3A-40 changed the removal test from `<= -1` to `< 0`. That also removed such men in runs where the original finishes (a mix of values), which changed the number of rounds and of `Random32()` draws.
- **Trigger:** fractional hit points: a modded Basic.cfg or an edited crew file. Stock data uses whole numbers and cannot reach it.
- **Effect:** with such data, who is hurt differed from the original although nothing hung. No crash.
- **Fix:** the removal test is the original `<= -1.0f` in both modes. With the fixes on, the first loop returns after a pass that ticked nobody, and the second returns before a draw when no listed man has a value of 0 or more (PageBarracks.cpp:5656-5676). These are exactly the cases in which the original looped forever; every finishing case runs as the original, with the same count and the same draws.
- **Test:** by reading. Not run in the game.
- **Notes:** replaces the fix text of [SH3A-40](#sh3a-40) ("a ticked member leaves the list once m_a0 < 0").

<a id="a2-sim-03"></a>
### A2-SIM-03: A corrupt save froze the game for seconds in the torpedo room reader

- **Verdict:** ours: defect of the stage-2 fix SIM-106, which traded the original's crash for a stall (found by audit 2, CONFIRMED; hang of seconds, corrupt stream only).
- **Cause:** the fixed reader of the torpedo banks and reserves (SH3Sim/SubTorpedoSys.cpp) loops over a count read from the save or net stream. The count was checked against the allocated size for the stores, but not for the loop, and once the stream is in error each read returns at once.
- **Trigger:** a cut or corrupt in-mission save, or a state message, with a count such as 0x7FFFFFFF in a bank or reserve record.
- **Effect:** up to 2^31 empty iterations, four times (two banks, two reserves): a freeze of several seconds (estimated, not measured), then loading goes on with garbage. The original overran its array and crashed.
- **Fix:** both loops are `for (x = 0; x < n && !s->error; x++)` (SubTorpedoSys.cpp:1185, :1210): a failed read ends the loop. Inside the existing SIM-106 `STAB_DO`, so under [Stability] Enabled.
- **Test:** by reading. Not run.
- **Notes:** a corrupt count that the stream can still serve (enough bytes left) is read and dropped as before. Parent entry: [SIM-106](#sim-106). A2-SIM-04 (the SIM-105 reader leaves the stream inside the block list) was rated NOT A BUG: nothing reads the stream after the list.

<a id="a2-cpk-07"></a>
### A2-CPK-07: The music object's destructor waited 30 s and was then still freed under its loader thread

- **Verdict:** ours: defect of the stage-2 fix KRN-44 (Enabled=1 only); confirmed by the audit 2 verification. Not a regression in outcome: the original gives up after 3 s and the loader then writes to the freed object.
- **Cause:** KRN-44 made `SdMusic::~SdMusic` sleep up to 2000 x 15 ms (the original: 200 x 15 ms) and then return without freeing the buffers. The return does not stop the deleting destructor from freeing the `SdMusic` object, and the loader thread's last statement writes `m_bLoaded` and `m_Load` into it. FIX_STATUS said "no 3 s cut-off"; the code had a 30 s one.
- **Trigger:** the music loader thread still running when a music object is destroyed (a slow or stalled file read).
- **Effect:** a freeze of up to 30 s on the main thread, then the original's write to freed memory.
- **Fix:** SH3Sound/SdMusic.cpp:283-300. The destructor waits until the loader has set `m_bLoaded` (with KRN-46 that store is the loader's last access to the object). It also stops when the object's own loader thread has ended without setting it (at process exit Windows terminates the thread before the DLLs' destructors run; a terminated thread's handle is signalled) or when the object has no loader thread (a copy made during a load). The handle is kept per object (`m_StabLoad`, set where the thread is created, :522) and closed in the destructor. `WaitForSingleObject` is a new import of SH3Sound.dll, allowed by the user for this fix. Audit 3 (A3-FIX-03) put the 30 s cut-off back as a safety limit, so a loader stuck in its read cannot hang the shutdown for ever; leaving with a live loader after 30 s is the original's behaviour after 3 s. Enabled=0 keeps the original 3 s loop.
- **Test:** by reading (audit 3 fix_round.md and review.md re-read the destructor). Not run in the game.
- **Notes:** related: [KRN-44](#krn-44), [KRN-46](#krn-46), A3-FIX-03 (the cut-off and the per-object handle). audit2/fixes_cp_kernel.md still describes the first version (a wait without a cut-off and without the handle); the code and this entry are the current state.

<a id="a3-fix-03"></a>
### A3-FIX-03: The music object's wait for its loader thread had no time limit

- **Verdict:** ours: limitation of the stage-2 fix A2-CPK-07 (KRN-44). Audit 3 verdict: CONFIRMED-DIFFERENT: the code limitation is real, but neither trigger is reachable in the game as read.
- **Cause:** with the fixes on, `~SdMusic` waited for the loader thread without an end; the early exit "the thread has ended" used one static handle and owner, so it covered only the music object that started the last load.
- **Trigger:** a loader thread blocked for good in its file read, or a second music object (the game creates one; a second would only be leaked, never destroyed). The destructor is called from game code, not from a DLL unload.
- **Effect:** a hang at exit, where 1.4b went on after 3 s into a use of the freed object by the loader.
- **Fix:** under `[Stability] Enabled`, SH3Sound/SdMusic.cpp: the handle is a member of the object (a small struct whose copy gives 0, so a cloned object does not share it); the destructor's wait ends when the load is done, when this object's loader thread has ended, when the object has no loader thread, or after 2000 x 15 ms = 30 s. `Enabled=0`: 200 x 15 ms as the original.
- **Test:** read by the review (off: the original's 200 x 15 ms and handle handling; on: handle per object, closed once, 30 s cut-off). Not run.
- **Notes:** risk kept on purpose: when the cut-off fires with a live loader, the loader later writes to the freed object (the original's behaviour after 3 s). The verifier advised against a cut-off for that reason; it needs a file read blocked for 30 s. Not settled: whether `SHSound::Action` can create the music object twice (it would only leak). Related ids without a code change: A3-FIX-04 and A3-FIX-05 (table "Third round: items without an entry").

## Threads and races (5)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [MP-14](#mp-14) | Multiplayer (saves) / MessageNet / Sensors | Master::StopThread gives up after 2 s and then closes the mutex the worker still uses | MP only: StopThread at the end of the MP load (PageGame, session->_v14 after LoadGame) or ~Master at exit whil... |
| [MP-107](#mp-107) | Multiplayer (saves) / MessageNet / Sensors | The client's message queue and the game-service library are used from two threads | only if the game thread runs a messenger Update or Flush during LoadGame (between StartThread and StopThread i... |
| [KRN-41](#krn-41) | Kernel / FileManager / Utils / sound / our code | CPlaylist destructor races the CPL_THREAD preload thread | a playlist with PreloadMode = CPL_THREAD (1) destroyed shortly after it prepares a track (scene/menu change). ... |
| [KRN-43](#krn-43) | Kernel / FileManager / Utils / sound / our code | playlist preload thread creates sounds while the main thread uses the same unsynchronised lists | PreloadMode = CPL_THREAD (1) only; never set in stock data (see KRN-41). Mods only; more likely on multi-core ... |
| [A2-MP-10](#a2-mp-10) | Multiplayer.act / network worker thread | After a timed-out StopThread the next StartThread started no worker | a worker action longer than 2 s at StopThread (a blocking connect or download), then a load |

<a id="mp-14"></a>
### MP-14: Master::StopThread gives up after 2 s and then closes the mutex the worker still uses

- **Verdict:** confirmed (low likelihood)
- **Cause:** Master.cpp:451-455 `WaitForSingleObject(m_hThread, 2000);` ignores WAIT_TIMEOUT, then `CloseHandle(m_hThread); CloseHandle(m_hMutex); m_hMutex = 0`. A worker (ThreadProc :424-431, Sleep 150 then Action) still inside Action (blocked in a game-service call, e.g. MP-206's blocking connect or the WinINet download of MP-114) continues after the stop; its ReleaseMutex / next WaitForSingleObject run on a closed (possibly reused) handle. The game thread's own Master::Action then calls `WaitForSingleObject(0)`, which fails immediately, so from then on there is no exclusion at all; ~Master deletes client/server/recorder while the worker may still use them; a new StartThread can create a second worker.
- **Trigger:** MP only: StopThread at the end of the MP load (PageGame, session->_v14 after LoadGame) or ~Master at exit while a worker Action takes > 2 s. Rare.
- **Effect:** use-after-free / data race in the client and library objects; CTD.
- **Fix:** wait without timeout (`INFINITE`, or loop with a message pump and a long overall limit), and close the mutex / allow deleting the objects only after the thread really ended; make m_nStop volatile. No change when the thread ends in time (always, in normal play).
- **Test:** native test with a fake Action that blocks 3 s: StopThread must not return before the thread ended.
- **Notes:** related MP-107 (client used from two threads).

<a id="mp-107"></a>
### MP-107: The client's message queue and the game-service library are used from two threads

- **Verdict:** unsettled
- **Cause:** during the MP load, Master::StartThread's worker runs Master::Action under m_hMutex (Client Action -> Process -> callbacks -> AddMessage, Client.cpp:1076-1093, a singly linked list). Meanwhile the game thread uses the same CClient as the messenger's transport without the mutex: OnData/Receive (:927-983) unlink from the same list, and OnSend goes to the library's send.
- **Trigger:** only if the game thread runs a messenger Update or Flush during LoadGame (between StartThread and StopThread in PageGame::ResetAlpha). Only a Post on a full queue does that, or something in LoadGame that pumps the messenger; none found.
- **Effect:** if it happens: corrupted list links or library buffers; CTD or lost messages.
- **Fix:** take the master's mutex in CClient::OnData, OnSend, Receive and AddMessage. The worker re-entering is fine: Win32 mutexes are recursive for their owner.
- **Test:** in-game only, or a stress test with two threads.
- **Notes:** related MP-14.

<a id="krn-41"></a>
### KRN-41: CPlaylist destructor races the CPL_THREAD preload thread

- **Verdict:** milder than the entry (not reachable with stock data)
- **Cause:** Sound/Playlist.cpp Prepare (0x10002490) with PreloadMode 1 starts `CreateThread(0, 0, PrepareThread, a, 0, &id)` (a = {this, i}), lowers its priority and closes the handle; nothing tracks it. Until the thread runs PrepareSound, `m_ppSounds[i]` is still 0 (the -1 marker is set by the thread). ~CPlaylist (0x100023e0) frees `m_pFiles` first, then waits only for slots equal to -1, then frees `m_ppSounds`; the object itself is freed afterwards. A thread that has not started yet, or one between `m_ppSounds[i] = -1` and `strcpy(s->waveName, m_pFiles[i])`, then reads the freed playlist (`a->pl`), m_pFiles, and stores a new SoundSource into the freed array.
- **Trigger:** a playlist with PreloadMode = CPL_THREAD (1) destroyed shortly after it prepares a track (scene/menu change). A scan of the stock data (all .dsd/.dat/.sim/... files) finds PreloadMode only with value 0 (19 occurrences; the other playlists use the default 0), so only mods that set PreloadMode 1 reach it.
- **Effect:** use-after-free writes into freed heap blocks (heap corruption, later random CTD) and a leaked SoundSource.
- **Fix:** keep the thread handles (or an in-flight counter decremented by the thread) and wait for them in the destructor before freeing anything; free m_pFiles after the wait. Mode 0 and 2 unchanged.
- **Test:** native unit test with a playlist in mode 1 whose thread is held at a barrier, destroy the playlist, release the barrier: with the fix the destructor blocks until the thread finished; run under page heap.
- **Notes:** related KRN-42, KRN-43 (all mode-1/2 issues); simplest overall fix for the three: treat CPL_THREAD as CPL_IMMEDIATELY (no visible difference except a load hitch), behind no switch since stock never uses it.

<a id="krn-43"></a>
### KRN-43: playlist preload thread creates sounds while the main thread uses the same unsynchronised lists

- **Verdict:** milder than the entry (not reachable with stock data)
- **Cause:** PrepareSound (0x10001ae0) on the PrepareThread worker creates a SoundSourceCtl and plays it (CSSource ctor: `g_SoundList.Add`, the sHolderList link into g_pSourceList, FindLoaded, the MemoryFileCache g_FileCache), all plain linked lists/arrays without a lock, while the main thread iterates and modifies them (SoundList::DisableAll/EnableAll, ~CSSource Remove, Play/Stop).
- **Trigger:** PreloadMode = CPL_THREAD (1) only; never set in stock data (see KRN-41). Mods only; more likely on multi-core CPUs.
- **Effect:** rare list corruption, lost or duplicated sounds, CTD.
- **Fix:** run CPL_THREAD synchronously (as CPL_IMMEDIATELY) or guard the sound lists with one critical section. With stock data nothing changes.
- **Test:** in-game only (race); a native stress test with mode-1 playlists created and destroyed in a loop under a page heap can show it.
- **Notes:** fix together with KRN-41/42.

<a id="a2-mp-10"></a>
### A2-MP-10: After a timed-out StopThread the next StartThread started no worker

- **Verdict:** ours: defect of the stage-2 fix MP-14; confirmed by the audit 2 verification (by reading).
- **Cause:** after a timeout, MP-14's `StopThread` kept the thread handle and left the stop flag set. A `StartThread` that came before the old worker had left its action saw a live handle, started nothing and did not clear the flag; the old worker then exited. The original started a second worker here (the MP-14 bug).
- **Trigger:** a worker action longer than 2 s at `StopThread`, then a load.
- **Effect:** no worker thread until the next `StartThread`: the network is not served during that load (multiplayer).
- **Fix:** Multiplayer/Master.cpp: a stop generation instead of a flag. The worker gets {master, generation} and runs while its generation is current; `StopThread` raises the generation and, on a timeout, keeps the worker as `m_hStabOld` and the mutex open; `StartThread` closes a left worker's handle once it has ended and starts a worker of the current generation whenever none runs. Enabled=0 runs the original code.
- **Test:** by reading (audit 3 fix_round.md: found correct; its A3-FIX-05 notes that a left worker's handle and the mutex are not released when the master is deleted, a nit). Not run.
- **Notes:** related: [MP-14](#mp-14), A3-FIX-05.

## Leaks (15)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [COL-81](#col-81) | SH3Collisions / EnvSim / controllers | Label never finds its cached entry (leak and repeated ini parsing) | stock: every labelled object's first Action (units spawned during a patrol). |
| [MIS-20](#mis-20) | Mission / SimData / StateMachine | Unresolvable trigger names make an event's trigger list grow every logic step | a mission event naming a trigger that does not exist. Stock: all 80 stock events resolve every trigger name. M... |
| [MIS-23](#mis-23) | Mission / SimData / StateMachine | Failed quick-mission generation leaks the whole campaign and its network IDs | a multiplayer quick-mission setup for which PickTargetGroup finds no target in the 186-day search window; each... |
| [MIS-71](#mis-71) | Mission / SimData / StateMachine | HandleMessage replaces g_pOwnContact without deleting the old one; any received "local" contact becomes the own boat | a normal save load: the manager is fresh and g_pOwnContact is 0 when the stream is delivered, so nothing leaks... |
| [MP-115](#mp-115) | Multiplayer (saves) / MessageNet / Sensors | StartLan overwrites m_pLan without releasing the previous helper lobby | ubi.com: hosting a second time while the first helper still runs. No path found that does this in the same fra... |
| [MP-118](#mp-118) | Multiplayer (saves) / MessageNet / Sensors | Received 0x64 messages pile up without limit while no transport drains the client | MP: peers send game messages while this machine's messenger does not use the client as its transport (lobby, o... |
| [SIM-227](#sim-227) | SH3Sim / Sim / game | PurgeForests skips the forest after each one it frees | stock: every hourly purge (Update, 3600 s accumulated) that frees two adjacent unused forests. |
| [UI-11](#ui-11) | Menu / camera / commands / movies | MenuListBox: RemoveItem leaks type-2 strings; Grow(0) leaks and lists of 0-1 slots never grow; AddItem(NULL) crashes | type-2 lists with RemoveItem (dynamic lists): a few bytes per removed line, with stock data. Grow(0): no stock... |
| [UI-37](#ui-37) | Menu / camera / commands / movies | movietex setup: NULL file names, unbounded name copy, leaked AVI stream, NULL frame | stock 1.4b data has no movietex controller at all, so mods only: a second movietex without a file name, a name... |
| [GB-11](#gb-11) | sh3.exe net pages | Session page registers itself as a MessageNet object on every open and never releases the id | every visit of the session room (stock multiplayer). |
| [GB-13](#gb-13) | sh3.exe net pages | Multiplayer main page: a failed Ubi.com connect leaves m_shutdown false | any Ubi.com login attempt today (the service is gone, so every attempt fails), then Back. |
| [SH3B-18](#sh3b-18) | sh3.exe pages F-Z | Museum leaks the side table on every visit | every museum visit, stock data. |
| [GD-01](#gd-01) | camera behaviours / map / GameService | FollowPath's target object "CameraTarget#" is never deleted: a hidden object, its FollowPath and its message monitor leak for every event-camera event | the event camera (EventCamera.cpp:411-418) creates a FollowPath with a target waypoint name for every camera e... |
| [GD-02](#gd-02) | camera behaviours / map / GameService | FollowPath re-initialisation adds another CFollowPathMsgMonitor each time | a FollowPath with a target that is stopped and restarted (camera deactivate/reactivate via 0xCE48E004/E005, Sc... |
| [A3-G1-44](#a3-g1-44) | sh3.exe / U-boat page | Emblem list never closes its file search | every fill of the emblem tab of the U-boat page once the personal-emblem rank is reached |

<a id="col-81"></a>
### COL-81: Label never finds its cached entry (leak and repeated ini parsing)

- **Verdict:** confirmed
- **Cause:** Label::FindLabel (SH3Controllers/Label.cpp:74-106) looks the cache up with `g_pLabels->FindByName(name)`, but the LabelEntry it creates (Label.h:50-53) never gets a name, and sStdNameFinder skips unnamed entries (Kernel.h:1843-1847). So every call builds a new entry, re-reads the section from Label.cfg (CIniFile lookups per AddN/CheckN key) and allocates a LabelItem per key; the entries are freed only when the last Label instance dies.
- **Trigger:** stock: every labelled object's first Action (units spawned during a patrol).
- **Effect:** memory growth of one LabelEntry plus a few LabelItems per labelled object created, freed at the end; repeated ini parsing cost. No visible change.
- **Fix:** give the entry the section name: `e->name = new char[strlen(m_szLabel) + 1]; strcpy(e->name, m_szLabel);` and look it up by the same string (the code reads m_szLabel, not `name`, so use m_szLabel for both). The items built are identical, so behaviour is unchanged.
- **Test:** native unit test: two FindLabel calls with the same label return the same entry; count allocations.
- **Notes:** check that `name` and m_szLabel are always equal at the call sites; if not, the cache key must be m_szLabel.

<a id="mis-20"></a>
### MIS-20: Unresolvable trigger names make an event's trigger list grow every logic step

- **Verdict:** milder than the entry
- **Cause:** CMisUnitsConfig::UpdateEventTriggers (MisEvTrigObj.cpp:259-265) re-resolves the names whenever `ev->m_triggerNames.m_size != ev->m_triggers.m_size` and push_backs every found trigger again without clearing m_triggers first. With one name that FindTriggerByName cannot resolve (misspelt, or a missing Trigger<n> key: CEvent::Load pushes a null name, which FIND_BY_NAME returns 0 for), the sizes never match and every logic step appends all resolvable triggers once more. CEvent::Load (MissionObjects.cpp:1436-1441) also loops `TriggersNo` times with no cap.
- **Trigger:** a mission event naming a trigger that does not exist. Stock: all 80 stock events resolve every trigger name. Mods/hand edits only.
- **Effect:** the vector grows by (found triggers x 4 bytes) per 91 s logic step per bad event: about 4-12 KB per in-game day for a typical event, plus a FindTriggerByName pass over the trigger list each step. Not a practical memory problem; a huge TriggersNo gives a long load loop and a large allocation instead.
- **Fix:** clear m_triggers before re-resolving (`ev->m_triggers.m_size = 0;` then the existing loop). This keeps today's semantics exactly (an unresolvable name is ignored; the AND over the resolved triggers is unchanged) and stops the growth. Optionally cap TriggersNo (e.g. 1024) in CEvent::Load.
- **Test:** native/emucheck test of UpdateEventTriggers with one good and one bad name, called 10 times: size stays 1.
- **Notes:** the audit's side note (an event whose only trigger name is wrong fires at once) is existing behaviour and must be kept by the A fix; changing it would be B.

<a id="mis-23"></a>
### MIS-23: Failed quick-mission generation leaks the whole campaign and its network IDs

- **Verdict:** confirmed
- **Cause:** CMissionGenerator::Generate (MissionGenerator.cpp:745-746): `if (!target) { m_nMissionType = savedType; return false; }` returns without the cleanup the success path does at :769-771 (`engine->~CMissionEngine(); EngFree(engine); delete mission;`). The mission holds the three campaign layers (thousands of units, groups, waypoints, triggers), and every such CMissObjID holds an ID of SimData's ID manager (0x8000 IDs, SimData.cpp:337) that only its destructor releases.
- **Trigger:** a multiplayer quick-mission setup for which PickTargetGroup finds no target in the 186-day search window; each failed attempt leaks again. Uncommon but user-repeatable.
- **Effect:** tens of MB and thousands of IDs per failed attempt; after several attempts the ID pool runs out and later missions fail to register objects (or memory runs out).
- **Fix:** on the failure path, run the same cleanup as the success path: `engine->~CMissionEngine(); EngFree(engine); delete mission;` before `return false`.
- **Test:** native/in-game check of the ID manager's free count before and after a failing Generate.
- **Notes:** none.

<a id="mis-71"></a>
### MIS-71: HandleMessage replaces g_pOwnContact without deleting the old one; any received "local" contact becomes the own boat

- **Verdict:** unsettled
- **Cause:** CContactsManager::HandleMessage (MisContacts.cpp:632-643): `if (c->m_bLocal) { g_pOwnContact = c; return true; }` overwrites an existing own contact without deleting it; InstantSave (:616-629) posts the sender's own contact with `m_bLocal = true`.
- **Trigger:** a normal save load: the manager is fresh and g_pOwnContact is 0 when the stream is delivered, so nothing leaks. Only if this ISaveLoad stream is also sent to a joining multiplayer peer that already has an own contact would the peer leak one contact and adopt the host's boat as its own (wrong bearing/range reference). Whether CSimManNet sends it to joiners was not settled.
- **Effect:** in the normal case none; in the MP case a one-object leak (a few hundred bytes) plus wrong own-boat reference on the peer.
- **Fix:** `if (g_pOwnContact && g_pOwnContact != c) delete g_pOwnContact;` before the assignment (A part). Ignoring m_bLocal contacts that do not come from a save is a behaviour change for MP and belongs to B.
- **Test:** native unit test: HandleMessage with a local contact while one exists.
- **Notes:** none.

<a id="mp-115"></a>
### MP-115: StartLan overwrites m_pLan without releasing the previous helper lobby

- **Verdict:** confirmed (trigger unlikely)
- **Cause:** LobbyRemote.cpp:371 `m_pLan = new CLobbyLan(...)` does not check for an existing helper. A failed helper (state 0) is deleted by the next Action, but a running one (hosting, waiting for the session) stays until LeaveSession or Action ends it.
- **Trigger:** ubi.com: hosting a second time while the first helper still runs. No path found that does this in the same frame, or without leaving first. With the servers gone every helper fails at once.
- **Effect:** the old helper leaks (memory, its router connection and its UDP socket on port-3), and the new helper's bind fails.
- **Fix:** `if (m_pLan) { m_pLan->Stop(); delete m_pLan; }` before the new.
- **Test:** native unit test.
- **Notes:** low priority.

<a id="mp-118"></a>
### MP-118: Received 0x64 messages pile up without limit while no transport drains the client

- **Verdict:** confirmed (low impact)
- **Cause:** Client.cpp:1076-1093 AddMessage queues a heap copy of every user message. Only Receive/OnData (the messenger's transport read) remove them, and there is no cap. Disconnect frees the queue.
- **Trigger:** MP: peers send game messages while this machine's messenger does not use the client as its transport (lobby, or loading before StartRecording).
- **Effect:** memory grows with the traffic of that phase (small in practice, since game traffic starts with the game).
- **Fix:** while no transport is set, cap the queue (e.g. 4096 messages, dropping the oldest with a Trace).
- **Test:** native unit test.
- **Notes:** none.

<a id="sim-227"></a>
### SIM-227: PurgeForests skips the forest after each one it frees

- **Verdict:** confirmed
- **Cause:** `for (int i = 0; i < m_forests.size(); i++) { ... delete f; m_forests.erase(i); }` (game/Terrain.cpp:416-438): after the erase the next forest moves to index i and the loop's `i++` skips it.
- **Trigger:** stock: every hourly purge (Update, 3600 s accumulated) that frees two adjacent unused forests.
- **Effect:** the skipped forest's textures and object stay until a later purge: slightly higher memory use, no corruption.
- **Fix:** do not advance i after an erase (e.g. `m_forests.erase(i); i--;`) or iterate backwards. No visible change (the forests are unused by definition).
- **Test:** native test with a forest vector of 3 unused entries: all freed in one call.
- **Notes:** none.

<a id="ui-11"></a>
### UI-11: MenuListBox: RemoveItem leaks type-2 strings; Grow(0) leaks and lists of 0-1 slots never grow; AddItem(NULL) crashes

- **Verdict:** confirmed (as reclassified: A, not player-visible)
- **Cause:** RemoveItem (menucontrols.cpp:2851-2868) shifts `m_items[i] = m_items[i + 1]` from idx, so for type 2 the EngAlloc'd copy of the removed entry is lost without `EngFree`. Grow (2888-2913) calls `EngAlloc(sz * 4)` before `if (!items || n <= 0) return;`, so `Grow(m_maxItems / 2)` with maxItems 0 or 1 leaks the block and does not grow, and AddItem then returns -1. AddItem/SetItem/InsertItem with a NULL text (from `GetString(badId)` in AddItemID and the others) pass NULL to strlen or strncpy for types 1 and 2.
- **Trigger:** type-2 lists with RemoveItem (dynamic lists): a few bytes per removed line, with stock data. Grow(0): no stock or GWX list has 0-1 slots (GAMEPLAY_FIXES). NULL text: a menu-string table with fewer entries (translation or mod).
- **Effect:** a slow leak of string copies, a 0-4 byte leak per failed Grow, and a CTD (NULL read) for a missing string.
- **Fix:** in RemoveItem, for type 2 `EngFree(m_items[idx])` before the shift. In Grow, test `n <= 0` before EngAlloc. In the Add/Set/Insert functions, map NULL text to "". Keep `Grow(m_maxItems / 2)` as it is (no growth for tiny lists) so that no list starts to show more items. The audit's `max(1, ...)` would be a behaviour change, even if no stock list is affected.
- **Test:** a native unit test with an EngAlloc counter: add and remove 100 type-2 items, check that the balance is 0, and check that AddItem(NULL) does not fault.
- **Notes:** see GAMEPLAY_FIXES UI-11.

<a id="ui-37"></a>
### UI-37: movietex setup: NULL file names, unbounded name copy, leaked AVI stream, NULL frame

- **Verdict:** milder than the entry (mods only; one sub-claim is wrong)
- **Cause:** in movietex::Action(0) (movietex/movietex.cpp): the share loop (151-163) does `strcmp(other->m_pszFileName, m_pszFileName)` where another movietex controller may have no AVIFileName (it only logs and returns at 146-149, keeping NULL). `strcat(name[256], m_pszFileName)` (167) has no bound. The PAVISTREAM from `AVIStreamOpenFromFile(&pStream, ...)` (176) is never AVIStreamRelease'd (no release call in the file): one stream and its file handle leak per AVI movietex instance per load. `AVIStreamGetFrame` results (238-239, 289, 299) are used without a NULL test.
- **Trigger:** stock 1.4b data has no movietex controller at all, so mods only: a second movietex without a file name, a name of 250 or more characters, any AVI movietex (the leak), or a decode error (NULL frame).
- **Effect:** CTD (strcmp(NULL), a NULL frame) or a stack overflow (name). A handle and memory leak per load with AVI movies.
- **Fix:** skip `other` when `other->m_pszFileName` is NULL, use `_snprintf(name, sizeof(name) - 5, ...)`, call `AVIStreamRelease(pStream)` after AVIStreamGetFrameOpen (the GetFrame object keeps its own reference), and skip the frame when AVIStreamGetFrame returns NULL.
- **Test:** an emucheck harness on MOVIETEX 0x10001c30 with stubbed AVIFile functions that count Open and Release.
- **Notes:** correction: `m->controllers->FindByID(...)` on a material without controllers is safe, because sRuntimeInstance::FindByID -> Sweep loops `for (p = this; p; ...)` and returns 0 for a NULL list. The texture refcount question stays open (it needs AddTexture's copy semantics). Related: UI-02.

<a id="gb-11"></a>
### GB-11: Session page registers itself as a MessageNet object on every open and never releases the id

- **Verdict:** confirmed (a small leak; the fix needs a multiplayer compatibility check)
- **Cause:** CPageNetSession::ResetAlpha (PageNetSession.cpp:616-620) does `m_netID = idm->RegisterObject(this)` (world 0) on each open, overwriting the previous id without `ReleaseID`. Refresh (428-449) does not release it, and StartGame (505) only does `m_netID.SetNil()`. CIDManager::RegisterObject (MessageNet/IDManager.cpp:286-313) takes a new free slot each time, and the old slots keep pointing at the page.
- **Trigger:** every visit of the session room (stock multiplayer).
- **Effect:** one world-0 id slot per visit (a few bytes, and the table grows by a factor of 1.4 when full). Messages addressed to an old id are still delivered to the page, including while it is closed (HandleMessage case 1 then posts replies). No crash found.
- **Fix:** `idm->ReleaseID(m_netID)` in Refresh and before re-registering in ResetAlpha. Caution: m_netID is the message address used across machines (`msg->m_To = m_netID`, and peers answer to it). If the hosts and clients rely on getting the same world-0 slot, changing the allocation sequence (released slots are reused) could break matching with unpatched peers. Check the free-list order (InitFreeList / ReleaseID) and test with a mixed patched and unpatched session before shipping.
- **Test:** a native unit test of CIDManager: register, release and register again, and check which slot comes back. Then an in-game mixed-version LAN test.
- **Notes:** if the compatibility check fails, keep the leak (it is tiny) and only drop deliveries to a closed page (test m_open in HandleMessage).

<a id="gb-13"></a>
### GB-13: Multiplayer main page: a failed Ubi.com connect leaves m_shutdown false

- **Verdict:** milder than the entry (no growth; the listener is reused)
- **Cause:** CPageNetMain::Message (SH3/Pages/PageNetMain.cpp:84-89) sets `m_shutdown = false` before the connect. In Action (126-160), a `Connect < 0` result (not -1101) only shows an error, and a status other than 2 calls `master->Shutdown()`, but neither path sets m_shutdown back to true. Refresh (210-219) then skips the Shutdown and the `delete s_listener` when the player backs out to the main menu. The -1101 retry opens the Ubi.com page on `Connect >= 0` without the status-2 test.
- **Trigger:** any Ubi.com login attempt today (the service is gone, so every attempt fails), then Back.
- **Effect:** s_listener (one CNetListener) and the session's half-initialised state survive into the single-player menus until the multiplayer menu is entered again. ResetAlpha shuts down again and reuses `s_listener` (`if (!s_listener)`), so there is no cumulative leak and no crash found.
- **Fix:** set `m_shutdown = true` on both failure paths, and test `GetStatus() == 2` after the retry. The visible flow is unchanged (the same error boxes, the same pages).
- **Test:** in-game only (click Ubi.com, then Back), or a native harness with a stub master whose Connect fails.
- **Notes:** none.

<a id="sh3b-18"></a>
### SH3B-18: Museum leaks the side table on every visit

- **Verdict:** confirmed
- **Cause:** `LoadSides` (PageMuseum.cpp:170-182, 0x467480), called from every `ResetAlpha` (line 563), does `m_sides = (SMuseumSide**)EngAlloc(n * 4, ...)` without freeing the previous table; `Refresh` (52-65) only sets `m_nSides = 0`. The table is freed only in the destructor (607-609).
- **Trigger:** every museum visit, stock data.
- **Effect:** a leak of 4 bytes per library side (about 22 sides, about 90 bytes) per visit. Harmless in practice.
- **Fix:** `if (m_sides) EngFree(m_sides);` before the EngAlloc (or allocate once). No visible change.
- **Test:** native test counting EngAlloc/EngFree over two ResetAlpha/Refresh cycles; or a heap-count check in an emucheck harness.
- **Notes:** none.

<a id="gd-01"></a>
### GD-01: FollowPath's target object "CameraTarget#" is never deleted: a hidden object, its FollowPath and its message monitor leak for every event-camera event

- **Verdict:** confirmed
- **Cause:** `CFollowPath::Initialize` (camera/CameraBehavior/FollowPath.cpp:113-145, CAMERABEHAVIOR 0x10005880) creates `m_pTarget = new CCameraTarget(p)`; the sObject constructor calls `p->AddChild(this)` (Kernel/Object.cpp:545-546), which does `o->refcount++` (Object.cpp:674), and Initialize then adds `m_pTarget->refcount++` (refcount 2). The destructor (line 46) only calls `m_pTarget->DeleteMe()` (`if (--refcount <= 0) delete this`, Kernel.h:462), leaving refcount 1 and the object linked under its parent, with the target's own FollowPath (render-controller list) and the CFollowPathMsgMonitor (controller list) still attached.
- **Trigger:** the event camera (EventCamera.cpp:411-418) creates a FollowPath with a target waypoint name for every camera event (torpedo hit, sinking, depth charges...) and deletes it at the end of the event (356-358). Stock data with the event camera enabled; every such event.
- **Effect:** per event one hidden "CameraTarget#" object (14-byte name, sObject) plus a FollowPath and a monitor stay in the scene until the mission's scene is torn down; the orphan FollowPath keeps running in sObject::Action while it still moves along its chain, and its monitor relays the orphan's waypoint events to the camera object's controllers (which then belong to later events). Memory and per-frame work grow slowly over a long patrol; no crash.
- **Fix:** in `~CFollowPath`, detach and release the target properly: `if (m_pTarget) { if (m_pTarget->parent) m_pTarget->parent->RemoveChild(m_pTarget, false, true); else m_pTarget->DeleteMe(); }` (RemoveChild with del drops the parent's reference; the extra reference must also go), so the target's controllers are destroyed with it. Camera motion during an event is unchanged.
- **Test:** native/emucheck test: create and delete a CFollowPath with a target name under a root sObject and count the root's children (must return to the start count); in-game memory counter over many events.
- **Notes:** GD-02 and GD-07 depend on this lifetime. The relayed orphan events (above) may themselves cause odd effects (an EscapeEvent reaching a later camera); not observed.

<a id="gd-02"></a>
### GD-02: FollowPath re-initialisation adds another CFollowPathMsgMonitor each time

- **Verdict:** confirmed
- **Cause:** `Stop()` (FollowPath.cpp:76-81) clears `m_bInit`, so the next Action runs Initialize again. With `m_pTarget` already set, the existing target FollowPath is reused, but `new CFollowPathMsgMonitor(&m_pTarget->controllers, m_pRoot)` (line 143) runs unconditionally, so every restart adds one more monitor relaying the same events.
- **Trigger:** a FollowPath with a target that is stopped and restarted (camera deactivate/reactivate via 0xCE48E004/E005, Scroll Lock in CommandForward, EventCamera message -91). Stock: event camera paths; how often a running event path is restarted was not measured.
- **Effect:** a small leak per restart and duplicated FOLLOWPATH_EVENT messages to the camera object's controllers (handlers that are not idempotent would act twice; the stock ones store the event or start an escape that guards itself).
- **Fix:** create the monitor only when the target FollowPath is created (inside `if (!fp)`). No visible change.
- **Test:** native test: Initialize, Stop, Initialize, then count the monitors on the target's controller list (must be 1).
- **Notes:** related GD-01.

<a id="a3-g1-44"></a>
### A3-G1-44: Emblem list never closes its file search

- **Verdict:** confirmed (original 1.4b bug, found by audit 3)
- **Cause:** SH3/Pages/PageUboat.cpp ScanEmblems: `long h = _findfirst(...); ... do { ... } while (_findnext(h, &fd) == 0);` with no `_findclose(h)` after the loop.
- **Trigger:** every fill of tab 5 (emblems) of the U-boat page; the search runs only when the player's experience has reached the second rank threshold.
- **Effect:** one leaked find handle per click on the tab. No visible effect.
- **Fix:** PageUboat.cpp:1190: `STAB_DO(_findclose(h))` after the loop. Gated by [Stability] Enabled.
- **Test:** code reading. Not run in the game.
- **Notes:** the `_findclose(-1)` on the failure path and the early return that skips the flotilla emblem belong to SH3B-34.

## Struct, vtable and view layout mismatches (2)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [SIM-16](#sim-16) | SH3Sim / Sim / game | cmdr_AIFight::vf31 treats another unit's leader as a fight commander without a class test | a formation led by a unit whose commander is a plain cmdr_AIUnit. Stock data: the icebergs (data/Sea/Iceberg*.... |
| [SH3B-35](#sh3b-35) | sh3.exe pages F-Z | m_bac[7] is the same memory as m_be4[0] (equipment group 7 and coating group 0 share a list) | every U-boat page visit, stock data. |

<a id="sim-16"></a>
### SIM-16: cmdr_AIFight::vf31 treats another unit's leader as a fight commander without a class test

- **Verdict:** confirmed (mission-editor data only)
- **Cause:** in vf31 (SH3Sim/AIFight.cpp:617-635) `o` is checked with `IsKindOf(AIFIGHT_CLASSID)` but `ol = o->Leader()` is cast to cmdr_AIFight and its `m_pE8` (+0xE8, past the 0xD8-byte cmdr_AIUnit), NewPoint/Activate and vf32 (slot 32, past cmdr_AIUnit's table) are used. vf35/vf32 cast `Leader()` the same way.
- **Trigger:** a formation led by a unit whose commander is a plain cmdr_AIUnit. Stock data: the icebergs (data/Sea/Iceberg*.sim) use cmdr_AIUnit as their only commander, so a mission that puts an iceberg at the head of a ship formation would reach it; stock campaign/missions do not do that. Very rare.
- **Effect:** heap read past the object and a call through a slot beyond the vftable: CTD.
- **Fix:** after `ol = o->Leader()`, `if (!ol->IsKindOf(AIFIGHT_CLASSID)) continue;` (and the same test in vf35/vf32 before the cast). Fight-commander leaders are unaffected.
- **Test:** emucheck on 0x10017e80 with a fake commander list whose leader is a cmdr_AIUnit-sized object.
- **Notes:** related SIM-04 (same Leader() casts).

<a id="sh3b-35"></a>
### SH3B-35: m_bac[7] is the same memory as m_be4[0] (equipment group 7 and coating group 0 share a list)

- **Verdict:** confirmed (no visible effect found)
- **Cause:** `TNodeList<CUboatEquip> m_bac[7]` (+0xbac, PageUboat.h:234) is indexed 0..7 by FillEquipLists (0x45d0a0, `g < 8`), FillEquipGroup (0x45df60), UpdateEquipButton (0x4598b0) and LoadState (0x457610), so `m_bac[7]` aliases `m_be4[0]` (+0xbe4, the first hull-coating list). FillEquipLists' `g = 7` pass also reads `m_equipCfg[7]` past the 7-entry `[EQUIP%d]` table (GameShared.h:447).
- **Trigger:** every U-boat page visit, stock data.
- **Effect:** none visible: each tab change runs LoadState, which clears `m_be4[0..2]` and `m_bac[0..6]` before the new tab fills only its own lists, so the shared list is empty whenever the other tab inspects it (GAMEPLAY_FIXES). The `m_equipCfg[7]` read adds items only if the memory after the table holds a non-zero count (stock: no snorkel items appear wrongly).
- **Fix:** in our build give `m_bac` 8 entries (moves `m_be4` and every later member; only acceptable after checking that no other TU or plugin relies on the CPageUboat offsets), and stop the `g = 7` pass of FillEquipLists at the table size. Alternatively leave it; it is harmless with the current tab logic.
- **Test:** native test: fill tab 4 and tab 5 lists in both orders and compare counts.
- **Notes:** low priority; keep the layout in the byte-matching build.

## Wrong tests and wrong variables (no gameplay effect) (58)

| ID | Area | Title | Trigger |
|---|---|---|---|
| [COL-10](#col-10) | SH3Collisions / EnvSim / controllers | Validate's bad-box report reads the sphere array out of bounds (crash consequence of a KNOWN bug) | a box zone with a coordinate beyond +-1e6 (typical of a corrupted or hand-edited .zon) on a model with no or f... |
| [COL-15](#col-15) | SH3Collisions / EnvSim / controllers | An unknown compartment name matches the uncategorised zones | an interior state-machine graph (mod) naming a compartment that does not exist. Stock names (Command Room, Eng... |
| [COL-17](#col-17) | SH3Collisions / EnvSim / controllers | A ship that breaks during the collision pass ends the pass for that frame | a breakable ship broken by a hard ramming or grounding (damage >= 10 below the waterline); vanilla and mods, S... |
| [COL-56](#col-56) | SH3Collisions / EnvSim / controllers | InteriorEffectsManager::PlayEffect leaves its static recursion root set on the error path | StartEffect/StopEffect/PlayRandomEffects on an effect object with no parent (an unresolved or root-level "Obje... |
| [COL-82](#col-82) | SH3Collisions / EnvSim / controllers | Focusable3DObj command names match regardless of their letters | MSG_FIND_COMMAND, sent only by CPageInterior::SetupScreen to find the interior object that shows a map view (N... |
| [COL-84](#col-84) | SH3Collisions / EnvSim / controllers | AnimationControl::SetSpeed tests the controller's own name | the "ChangeAnimSpeed" state-machine action (StateMachineCtl/AnimActions.cpp:212); no stock graph uses it. Mods... |
| [COL-86](#col-86) | SH3Collisions / EnvSim / controllers | WatchMan ignores target bearings <= 0 | ContactBearing is a measured 0..360 value (Menu/RadioReports.cpp:227 via Mission/SM_Mission.cpp:89/110), so ex... |
| [COL-87](#col-87) | SH3Collisions / EnvSim / controllers | GenSpeedControl: clone re-applies the range, saved parameters bound by list position | a mod that uses GenSpeedControl (not FastGenSpeedControl) on an object that is cloned while running or whose r... |
| [COL-88](#col-88) | SH3Collisions / EnvSim / controllers | FollowParent / UnitMark / ParticleGenerator re-convert their data when cloned after their first Action | only clones of instances that already ran; stock effects are cloned from library templates that never run, and... |
| [COL-92](#col-92) | SH3Collisions / EnvSim / controllers | ShellCounter decrements a counter it did not increment | stock (player shells from other launcher classes; how often not measured). |
| [COL-95](#col-95) | SH3Collisions / EnvSim / controllers | SearchLightEffect attenuation ramp comes from the first searchlight only | searchlights with different Range/A/B (mods). Stock: Search_Lights.dat and LCD_SearchLight.dat all use Range 2... |
| [MIS-30](#mis-30) | Mission / SimData / StateMachine | CRandomUnitGroup / CUnitNamesMap name bookkeeping matches by hash only | a hash collision between two ship names in use at the same time (no collision search was done on stock rosters... |
| [MIS-48](#mis-48) | Mission / SimData / StateMachine | The SMActionInst gets the machine pointer only once; a graph loaded late leaves the character without animation | a character whose graph is loaded after its first frame. Stock: graphs come from Library .dat files loaded wit... |
| [MP-06](#mp-06) | Multiplayer (saves) / MessageNet / Sensors | When CPageModeB::Run fails, the mission continues in master mode 3 with a dead reader as clock | loading a save whose `.isf` is missing or unreadable while `.sav`/`.rsf`/`.psc` exist (after MP-05, a half-cop... |
| [MP-07](#mp-07) | Multiplayer (saves) / MessageNet / Sensors | The replay recorder's source B is never attached: replay.tmp, `.rep` and `.rsf` hold only the file header | any load of a save whose `.rsf` was deleted or not copied (users copying saves by hand copy `.sav`/`.isf` and ... |
| [MP-13](#mp-13) | Multiplayer (saves) / MessageNet / Sensors | Messages dispatched during the save window go into the `.isf` and are missing from save.tmp | a message handler that posts an undelayed remote message in reaction to a message delivered during the save Up... |
| [MP-16](#mp-16) | Multiplayer (saves) / MessageNet / Sensors | CIDManager::ReleaseID accepts free, already released, stale or out-of-range ids | an object destroyed twice, or destroyed after the messenger/ID manager was reset (end of mission or load: CPag... |
| [MP-18](#mp-18) | Multiplayer (saves) / MessageNet / Sensors | CMessenger::Update drops whole received packets while the queue holds m_maxQueue (10000) messages | 10000 queued messages: timed or repeating messages piling up in a very large mission, or a fast-forward in Syn... |
| [MP-20](#mp-20) | Multiplayer (saves) / MessageNet / Sensors | A message bigger than an empty 0x3FF-byte stream is silently dropped | an InstantSave or network message with a large state (long lists). Which message classes can exceed ~1 KB was ... |
| [MP-205](#mp-205) | Multiplayer (saves) / MessageNet / Sensors | When the LAN list is full, a 65th session is announced again on every seek reply | more than 64 LAN sessions visible. |
| [MP-208](#mp-208) | Multiplayer (saves) / MessageNet / Sensors | The link service reports a disconnect twice and treats a short send as a disconnect (ubi.com path) | the ubi.com lobby link with a full send buffer, or a send error. |
| [GC-05](#gc-05) | EnvSim (gap pass) | FastGenSpeedControl pairs saved parameters with the wrong generator when one is stopped | an object whose generators are partly stopped. Stock objects with a speed control also have a FastGenHeightCon... |
| [GC-13](#gc-13) | EnvSim (gap pass) | ShiftTexture's copy constructor resets TexUnit to 0 | a cloned object (effects, units from templates) whose ShiftTexture scrolls texture stage 1 or 2. No stock data... |
| [GC-14](#gc-14) | EnvSim (gap pass) | ShipWakeRender leaves depth test, blend and alpha state changed when its vertex program failed | a driver on which `vs.1.1` fails to assemble or create (all D3D9 hardware supports vs_1_1, so practically none). |
| [SIM-108](#sim-108) | SH3Sim / Sim / game | Saving the bomb's state releases it again (bomb-bay count decremented twice) | an in-mission save (InstantSave walk) or an MP state send while an aircraft's bomb is in its release delay (a ... |
| [SIM-220](#sim-220) | SH3Sim / Sim / game | Rank decorations leave the render target set, and the null check of the WriteMessage call is misplaced | DrawRank(-1, -1) has one caller (SH3/Game.cpp:998), which always calls DrawRank(a, ...) right after it. Kernel... |
| [GA-16](#ga-16) | sh3.exe pages (gap pass) | Torpedo page: closing it during a drag can leave the drag flag set | stock: close the page with a key while dragging and the cursor is not over a slot. |
| [UI-16](#ui-16) | Menu / camera / commands / movies | Vertical MenuSlider: the Down key clears VK_UP instead of VK_DOWN | a vertical slider (stock: 0x3F040003 message-log scroll bar and the barracks crew-list bar 0x67000006) with ke... |
| [UI-32](#ui-32) | Menu / camera / commands / movies | MenuItem::HitTest uses the focused item's position, not its own | none in stock play. The three callers (PageAudioSettings.cpp:153 on the knob that sent BUTTON_PRESSED, Dials.c... |
| [UI-45](#ui-45) | Menu / camera / commands / movies | A crew order that is not accepted is re-posted without its second and third parameters | none with stock data. Every CMDF_CREW post found passes p2 = p3 = 0 (GAMEPLAY_FIXES UI-45: CameraCmd, SubCmd, ... |
| [SH3B-02](#sh3b-02) | sh3.exe pages F-Z | Deleting a replay leaves stale list entries: the next delete or play hits the wrong replay | on the Replays page, delete a replay that is not the last one, then without leaving the page delete or play a ... |
| [SH3B-04](#sh3b-04) | sh3.exe pages F-Z | Replay Play switches the multiplayer master to replay mode before steps that can fail | a replay whose .dte is missing or unreadable, a .msf that the writer rejects, or a load command that fails (da... |
| [SH3B-08](#sh3b-08) | sh3.exe pages F-Z | Loading a career save changes career state and game mode before the load can fail | any failing load command: a missing or damaged .sav (or its companion files) of the selected save, including t... |
| [SH3B-09](#sh3b-09) | sh3.exe pages F-Z | Deleting a completed patrol leaves the save files of the later patrols | delete a completed patrol record at least two patrols back after having saved during the later patrols (stock ... |
| [SH3B-21](#sh3b-21) | sh3.exe pages F-Z | Transfer page quits the game with exit(0) when no flotilla is active at the date | stock Flotilla.cfg: the last ranges end 1945-05 (flotillas 2 and 4) and 1945-06 (flotilla 7, "Date7_0_1=1945, ... |
| [SH3B-23](#sh3b-23) | sh3.exe pages F-Z | Transfer stores both departure coordinates into DeparturePointLong (wrong element, latitude never updated) | every transfer, stock data. |
| [SH3B-41](#sh3b-41) | sh3.exe pages F-Z | A nested message box makes the outer one invisible but still modal (hang until Escape) | code reached through the modal loop's DoFrame that calls Ask/ShowOK while a box is open. CGame::Action freezes... |
| [SH3B-49](#sh3b-49) | sh3.exe pages F-Z | Single-mission load list: unbounded file name copy, and ".sav" matched anywhere in the name | backup copies like "Mission1.sav.bak" or "x.save" in `<data>\SingleMissions` (users do this), or a very long f... |
| [SH3A-50](#sh3a-50) | sh3.exe core / careers | ResetCrewState / SetCampaignMode delete crew members that could not be placed in port | ResetCrewState: 6+7+5+3+4 quotas are 54 (VII) / 64 (XXI) slots, above the whole stock crew, so it cannot fail ... |
| [SH3A-51](#sh3a-51) | sh3.exe core / careers | FillSecondOfficer overwrites the hurt officer of post 2 when the first move is refused | in a mission (Action, every frame) while officer 2 is wounded and the first empty post of the list lies in a c... |
| [GE-06](#ge-06) | Kernel render / math / sound | with no usable sound device every SoundSource retries DirectSound creation every frame | a PC without a usable audio output (no device, disabled, exclusively held, broken driver) - hardware/driver st... |
| [GE-25](#ge-25) | Kernel render / math / sound | 16-bit TGAs lose their 1-bit alpha | a 16-bit caustics.tga (the only gliReadTGA caller); stock caustics.tga is 8-bit. All stock 16-bit textures go ... |
| [KRN-20](#krn-20) | Kernel / FileManager / Utils / sound / our code | CIniFile::FindSection returns a section with a different name on a hash collision | a lookup of a section name that does not exist (or exists later in the multimap) and collides with one that ex... |
| [KRN-23](#krn-23) | Kernel / FileManager / Utils / sound / our code | big-file index keyed only by name hash: lookups can return another file | the only archive the game opens is Data/Terrain/Data/TerrainData.BFI (game/Terrain.cpp:387; read through FileR... |
| [KRN-30](#krn-30) | Kernel / FileManager / Utils / sound / our code | CVarSet::Test checks `v >= hi` instead of `v <= hi` (state-machine "...VarBetween") | a state machine (crew/animation .sm data embedded in .dat files) using IsGlobalVarBetween/IsLocalVarBetween. P... |
| [A2-SIM-02](#a2-sim-02) | SH3Collisions / collision manager | When the next ship in the list broke apart, the ships after it missed that frame's collision tests | a collision or explosion breaks the list successor of the ship being tested |
| [A2-CPK-05](#a2-cpk-05) | Sound | A sound that ran once without a sound device stays silent after the device appears | the sound device is unavailable at the first init (held by another program, unplugged) and available later in the same run |
| [A2-CPK-06](#a2-cpk-06) | BezierWaypoint | The size check of COL-100 rejected a property-format waypoint block shorter than 24 bytes | a hand-made BezierWP block of 17 to 23 bytes; nothing the engine writes is that short |
| [A2-MP-09](#a2-mp-09) | MessageNet / diagnostics | The MP-13 diagnostic counted send passes, so it logged on ordinary saves | probably any save with a unit of more than about 22 damage zones (a message that splits itself) |
| [A2-MP-14](#a2-mp-14) | MessageNet / Multiplayer.act | The two readers of MP-20's extended length treated a damaged length differently | a damaged packet or save chunk with an extended length below 4 or past the packet |
| [A3-G1-06](#a3-g1-06) | sh3.exe / career hub | Career hub writes the month and the year into the day text | opening the career hub when the shown month or year differs from the career date; visible for at most 0.1 s |
| [A3-G1-14](#a3-g1-14) | sh3.exe / start-up and exit | Windows screen saver stays switched off after the game leaves through exit(0) | any `exit(0)` path of the game (see V-01, SH3A-10); also any crash (not covered) |
| [A3-G1-19](#a3-g1-19) | sh3.exe / barracks | Recruit pool list tests the wrong control for "no specialisation" | every fill of the barracks pool list; no visible effect |
| [A3-G1-30](#a3-g1-30) | sh3.exe / barracks | A petty officer promoted to officer keeps his "can be promoted" mark | dragging a promotion onto a petty officer who becomes an officer |
| [A3-G1-31](#a3-g1-31) | sh3.exe / barracks, crew file | Crew swaps by drag and drop store the wrong compartment number for the man who comes back | swapping two men (or two officers) by drag and drop in the crew management |
| [A3-G2-17](#a3-g2-17) | game / career files | Days in base of a patrol record are read from the submarine file instead of Patrols.cfg | every read of the patrol records (ReadPatrolsFile); no visible effect shown |
| [A3-G2-19](#a3-g2-19) | game / career files | A profile without Patrols.cfg keeps the previous profile's patrol record in memory | start-up scan of the other players' career folders when one has no Patrols.cfg |
| [V-01](#v-01) | sh3.exe careers | At sea when the last flotilla's period ends, the game quits to the desktop without a message | a career patrol still running on 1 July 1945 (stock data) or 31 May 1945 (GWX); not confirmed by a run |

<a id="col-10"></a>
### COL-10: Validate's bad-box report reads the sphere array out of bounds (crash consequence of a KNOWN bug)

- **Verdict:** confirmed
- **Cause:** CZonesMesh::Validate (SH3ZonesCtrl.cpp:141-145) reports an out-of-range box as `report->Report(&m_pSpheres[i])` with i the box index. CZoneCollector::Report reads `zone->m_nShape` from that address: NULL + i * sizeof(CSphereZone) when the mesh has no spheres (a fault), past the sphere array when it has fewer than i + 1 spheres, or a real sphere (wrong log index) otherwise.
- **Trigger:** a box zone with a coordinate beyond +-1e6 (typical of a corrupted or hand-edited .zon) on a model with no or few sphere zones; Validate runs in game (see COL-09). Stock: not observed.
- **Effect:** CTD at model load (NULL read), or a garbage index in the log.
- **Fix:** `report->Report(&m_pBoxes[i])`. The log then names the right box; nothing else changes.
- **Test:** native unit test of Validate with a mesh of 0 spheres and 1 bad box; emucheck on 0x1000e260.
- **Notes:** none.

<a id="col-15"></a>
### COL-15: An unknown compartment name matches the uncategorised zones

- **Verdict:** confirmed (mods only; stock interior graphs use valid names, see GAMEPLAY_FIXES)
- **Cause:** HasFloodIn/HasDamageOn (ShipDamageState.cpp:219-262) call `FindCompartment(g_pZonesProps->GetCompartment(name))`; GetCompartment returns -1 for an unknown name, and FindCompartment(-1) collects every zone whose `GetProps()->m_nCompartment == -1` (all uncategorised zones). If there is none it inserts (-1, -1) and returns that entry, so FindCompartment never returns end() and the "Invalid compartiment name" trace is dead code.
- **Trigger:** an interior state-machine graph (mod) naming a compartment that does not exist. Stock names (Command Room, Engines Room, Compressor, Batteries) are all valid.
- **Effect:** wrong boolean answers (from unrelated zones); no crash.
- **Fix:** in both functions, `if (id == -1) { Trace("ERORR: Invalid compartiment name ..."); return false; }` before FindCompartment. Valid names are unaffected.
- **Test:** native unit test with a stub zones list containing uncategorised flooded zones and the name "Foo".
- **Notes:** reclassified from B (not player-visible in stock).

<a id="col-17"></a>
### COL-17: A ship that breaks during the collision pass ends the pass for that frame

- **Verdict:** confirmed (not player-visible; see GAMEPLAY_FIXES)
- **Cause:** SH3ColManager::Action's grounding loop and pair loop (SH3ColManager.cpp ~1151-1298) advance with `n = n->next` / `m = m->next` after the listener calls. When a listener's damage breaks the ship (OnImpact/OnCollision -> HitDamage -> CanBreak -> Break), Break (ColisionableObject.cpp:403) does `m_Node.Remove()`, which sets next = 0 (Kernel/Runtime.cpp:46-54), so the loop ends. After Break the grounding loop also calls `col->UpdateCenter()` on the broken ship, and Break ends with `parent->RemoveChild(obj, m_bBreakable, true)`, which deletes at once when m_bBreakable is false.
- **Trigger:** a breakable ship broken by a hard ramming or grounding (damage >= 10 below the waterline); vanilla and mods, SP and MP; rare.
- **Effect:** the remaining ships get no grounding/collision test for one frame (invisible); a theoretical use-after-free if a non-breakable object were removed immediately inside the loop.
- **Fix:** take `next` before the listener calls and skip entries whose node is no longer linked (node->pprev == 0); in the pair loop re-check that the outer node is still linked before continuing the inner loop. Results for frames without a break are identical.
- **Test:** native unit test of the loop with a stub listener that removes the current node.
- **Notes:** saving `next` alone is not enough if the listener also unlinks the saved node (both ships of a pair can break); hence the "still linked" test.

<a id="col-56"></a>
### COL-56: InteriorEffectsManager::PlayEffect leaves its static recursion root set on the error path

- **Verdict:** confirmed (rare)
- **Cause:** EffectManagers/InteriorEffectsManager.cpp:144-151: `if (!s_pPlaying && !(s_pPlaying = obj)->parent) { Trace(...); return false; }` assigns the static root and returns without clearing it. Every later top-level call then runs as a child-level call: it also recurses into the effect's siblings (`s_pPlaying != obj && obj->sibling`), never resets s_pPlaying (unless it is called with that same object again), and at the end reads `s_pPlaying->parent` (:189) of an object that may have been deleted since.
- **Trigger:** StartEffect/StopEffect/PlayRandomEffects on an effect object with no parent (an unresolved or root-level "Objects" reference, an effect object detached by a reparent). StopEffects tests the parent first, the others do not. Stock: no known case; mods: possible.
- **Effect:** afterwards starting/stopping one interior effect also starts/stops its siblings (visible, wrong); a texture-changer effect then reads a dangling pointer (CTD if the stuck object was freed).
- **Fix:** test the parent before assigning: `if (!s_pPlaying) { if (!obj->parent) { Trace(...); return false; } s_pPlaying = obj; }`. Valid effects behave exactly as now.
- **Test:** native unit test: PlayEffect on a parentless object, then on a normal effect with siblings; check that siblings are not touched.
- **Notes:** the fix only removes the post-error misbehaviour; it is A even though the stuck state was visible.

<a id="col-82"></a>
### COL-82: Focusable3DObj command names match regardless of their letters

- **Verdict:** confirmed (not player-visible in stock; see GAMEPLAY_FIXES)
- **Cause:** CmdMatch (SH3Controllers/Focusable3DObj.cpp:75-90): `if (tolower(*a) != tolower(*b)) { sa = sep(*a); sb = sep(*b); if (sa != sb) return false; }`. When both characters are different non-separators, sa == sb == 0 and the loop goes on, so any two names of the same length with blanks/underscores at the same places match.
- **Trigger:** MSG_FIND_COMMAND, sent only by CPageInterior::SetupScreen to find the interior object that shows a map view (Navigation_map, Attack_map, ...). Stock interiors have no look-alike names (57 command names compared in the review); mods could.
- **Effect:** a map view drawn on the wrong interior item (mods); nothing in stock.
- **Fix:** `if (!(sa && sb)) return false;` (a mismatch is allowed only between ' ' and '_'). Stock lookups find the same objects.
- **Test:** native unit test: CmdMatch("Attack_map", "Attack_mop") must be false, ("Attack map", "attack_map") true.
- **Notes:** reclassified from B. Correction to the entry (from the review): the use is the map-screen lookup, not highlighting.

<a id="col-84"></a>
### COL-84: AnimationControl::SetSpeed tests the controller's own name

- **Verdict:** confirmed (not player-visible in stock; see GAMEPLAY_FIXES)
- **Cause:** SetSpeed (anim/Anim.cpp:283-303) tests `if (!name)` (the controller's own sRefTarget name) instead of `!animName`. An unnamed AnimationControl applies the speed to every running animation whatever animName says; a named one calls `m_pAnims->FindByName(NULL)` for the "all" form, and sStdNameFinder does `strcmp(entry->name, NULL)` (Kernel.h:1845) as soon as an Animation has a name: CTD.
- **Trigger:** the "ChangeAnimSpeed" state-machine action (StateMachineCtl/AnimActions.cpp:212); no stock graph uses it. Mods only.
- **Effect:** wrong speed scope (usually invisible: one animation plays at a time); a CTD in the named-controller case.
- **Fix:** test `animName` instead of `name`. Note that the "all" form then also works for named controllers.
- **Test:** native unit test with a named controller and animName NULL / "x".
- **Notes:** reclassified from B.

<a id="col-86"></a>
### COL-86: WatchMan ignores target bearings <= 0

- **Verdict:** confirmed (not player-visible; see GAMEPLAY_FIXES)
- **Cause:** WatchMan::Turn (SH3Controllers/WatchMan.cpp:293) and Action (:311) test `if (m_fTarget > 0.0f)` while the "no target" sentinel is -1, so a bearing of exactly 0.0 (or below) is treated as no target, m_fTarget keeps that value and IsWatchActive (`m_fTarget != -1`) stays true; the turn uses the raw difference (no wrap).
- **Trigger:** ContactBearing is a measured 0..360 value (Menu/RadioReports.cpp:227 via Mission/SM_Mission.cpp:89/110), so exactly 0.0 practically never occurs; each lookout only turns inside his 90-degree sector, so the missing wrap does not matter.
- **Effect:** none observable.
- **Fix:** test `m_fTarget != -1.0f` (keep the unwrapped turn; the wrap would only matter for sectors crossing 0, which stock lookouts do not have).
- **Test:** native unit test of Turn with target 0.0.
- **Notes:** reclassified from B; the wrap part is left out on purpose (it could change turning direction near north for modded sectors).

<a id="col-87"></a>
### COL-87: GenSpeedControl: clone re-applies the range, saved parameters bound by list position

- **Verdict:** confirmed (not player-visible: no stock object uses the slow GenSpeedControl; see GAMEPLAY_FIXES)
- **Cause:** GenSpeedControl::Action (SH3Controllers/GenControl.cpp:283-360) replaces m_fMax by Max - Min on its first call (:292-294); the copy constructor (GenControl.h:79) copies that converted m_fMax with m_bInit = false, so a clone of a running controller subtracts Min again. The seven saved parameters are indexed by the position of each generator in the render-controller list (first six only), and controllers that move themselves to the head of that list later (TextureChanger, MeshAnimation) shift the positions.
- **Trigger:** a mod that uses GenSpeedControl (not FastGenSpeedControl) on an object that is cloned while running or whose render list is reordered.
- **Effect:** wrong spray size/velocity scaling (mods only).
- **Fix:** keep the unconverted Max in its own member (convert into a separate range field); key the saved parameters by generator pointer instead of list position.
- **Test:** native unit test: clone after the first Action and compare ranges.
- **Notes:** reclassified from B. The fast variant's similar issues are GC-04/GC-05 (other part).

<a id="col-88"></a>
### COL-88: FollowParent / UnitMark / ParticleGenerator re-convert their data when cloned after their first Action

- **Verdict:** confirmed (not player-visible in stock; see GAMEPLAY_FIXES)
- **Cause:** the first Action converts a property in place (FollowParent.cpp:63-64 `m_fDefault[i] *= 0.017453292f` for i = 3..5; UnitMark.cpp:64-66 `m_fDepth *= 0.1f; m_fXDim *= 0.05f; m_fYDim *= 0.05f`; ParticleGenerator.cpp:338-340 InitialRot degrees replaced by its matrix), and the copy constructor copies the converted value while clearing the "initialised" flag (FollowParent.cpp:37-42 `m_bInit = false`; UnitMark.cpp:88-98; ParticleGenerator.cpp:242), so a clone of a running instance converts again.
- **Trigger:** only clones of instances that already ran; stock effects are cloned from library templates that never run, and the player's unit mark is not cloned from a live one.
- **Effect:** none in stock; with mods: lost default rotation, 10x/20x smaller unit marks, particles without their initial rotation.
- **Fix:** convert into separate members (keep the property values in degrees/units untouched) so a clone converts from the original values.
- **Test:** native unit tests: clone after the first Action and compare the converted values with the original instance's.
- **Notes:** reclassified from B.

<a id="col-92"></a>
### COL-92: ShellCounter decrements a counter it did not increment

- **Verdict:** confirmed (not player-visible: the counter is never read; see GAMEPLAY_FIXES)
- **Cause:** ShellCounter::Action (SH3Controllers/ShellCounter.cpp:42-71) stores `m_nUnitId` for every shell before the class test, but increments the counter at stats +0x1FEA7C only for player shells from class 0x2F9CF7DC launchers; the destructor (:21-27) decrements it for every shell with `m_nUnitId == player id`. A player shell from another launcher class takes the gun branch, keeps m_nUnitId and decrements in its destructor without having incremented.
- **Trigger:** stock (player shells from other launcher classes; how often not measured).
- **Effect:** the "player shells in flight" counter drifts below its true value / negative; nothing reads it (it is only serialised into a multiplayer state message, gameinfo.cpp:5799). The entry's link to the 0x4E limit is wrong (that is the patrol/report state at +0x1FEA58).
- **Fix:** remember in the instance whether it incremented (a bool) and decrement only then.
- **Test:** native unit test of Action + destructor with a stub launcher of another class.
- **Notes:** reclassified from B.

<a id="col-95"></a>
### COL-95: SearchLightEffect attenuation ramp comes from the first searchlight only

- **Verdict:** confirmed (not player-visible: all stock searchlights use the same Range/A/B; see GAMEPLAY_FIXES)
- **Cause:** SearchLightEffect::Action (SH3Controllers/SearchLightEffect.cpp:108-129) builds the shared material g_pSpotTexture and its "LightAtenuation" ramp once, from the first instance's `m_fA` and `k = m_fB * m_fRange`; later instances reuse it (`if (!g_pSpotTexture)`, `Tex.GetTexture("LightAtenuation")`) while their texture coordinate uses their own range.
- **Trigger:** searchlights with different Range/A/B (mods). Stock: Search_Lights.dat and LCD_SearchLight.dat all use Range 200, A 5, B 1.
- **Effect:** modded searchlights light the water with the first one's falloff.
- **Fix:** one ramp texture (and material) per distinct (A, B * Range) set, named by its parameters; the stock set gives exactly the current ramp.
- **Test:** native unit test of the ramp builder for two parameter sets.
- **Notes:** reclassified from B.

<a id="mis-30"></a>
### MIS-30: CRandomUnitGroup / CUnitNamesMap name bookkeeping matches by hash only

- **Verdict:** milder than the entry
- **Cause:** CUnitNamesMap::RemoveUnit (UnitNames.cpp:211-221) does `it = m_pMap->find(HashName(name))` and deletes/erases that entry without comparing `info->m_szName` with `name`; IsUnitInList (:201-208) likewise answers true for any entry with the same hash. TNamesMap is a std::multimap<long, sNameInfo*> (UnitNames.cpp:16), so identical names are separate entries and removing one copy of an identical name is correct; only two different names with the same `h = h * 33 + c` hash are confused.
- **Trigger:** a hash collision between two ship names in use at the same time (no collision search was done on stock rosters; very unlikely with real names).
- **Effect:** the wrong name is freed (and its sNameInfo deleted) or a free name is reported as used: a duplicate or skipped ship name later. No crash.
- **Fix:** walk `equal_range(h)` and erase/answer only the entry whose m_szName equals `name` (strcmp). For non-colliding names the first equal-hash entry is already the right one, so nothing changes.
- **Test:** native unit test with two colliding strings (construct a pair for h*33+c).
- **Notes:** the audit's duplicate-names case ("NULL", same name in two layers) is not a bug (GAMEPLAY_FIXES.md MIS-30).

<a id="mis-48"></a>
### MIS-48: The SMActionInst gets the machine pointer only once; a graph loaded late leaves the character without animation

- **Verdict:** confirmed
- **Cause:** StateMachineCtl::Action (StateMachineCtl.cpp:96-106) calls `m_pWrapper->Load()` once and then `m_pInst->Set(m_pObj, m_pWrapper->GetMachine())`; if the graph was not found yet, GetMachine() is NULL and Set is never repeated (OnChildChanged only Resets/Inits). StateMachineWrapper::Action retries Load while m_nRetries > 0 (StateMachineWrapper.cpp:250-264) and may succeed later, but SMActionInst::PlayAnim returns false while `!m_pMachine`. After 4 failed attempts the wrapper gives up permanently.
- **Trigger:** a character whose graph is loaded after its first frame. Stock: graphs come from Library .dat files loaded with the scene before characters run; no stock case (GAMEPLAY_FIXES.md MIS-48). Mods only.
- **Effect:** the character stands still without scripted animations; no crash.
- **Fix:** in StateMachineCtl::Action (later frames), `if (m_pInst && !m_pInst->m_pMachine && m_pWrapper->GetMachine()) m_pInst->Set(m_pObj, m_pWrapper->GetMachine());`. Stock characters already have the machine on frame 1, so nothing changes for them.
- **Test:** in game only with a mod character whose graph loads late (or a native test with stub wrapper/inst).
- **Notes:** GAMEPLAY_FIXES suggests a switch ([Stability] FixLateGraphBinding=1) although the verdict is A; no switch is needed for stock play.

<a id="mp-06"></a>
### MP-06: When CPageModeB::Run fails, the mission continues in master mode 3 with a dead reader as clock

- **Verdict:** worse than the entry
- **Cause:** PageModes.cpp:347 `if (!r->Open(name /*.isf*/)) return false;` (and :342/:349 Sync, :371 writer B open, :378 writer C open) return before or without `SetMode(0)` / source C set-up, and PageGame.cpp:574 ignores the result of `Command(0xcb, 0)`. In the `.isf` case: page B stays in state 2, master mode stays 3, the recorder keeps the reader as source A, and CReplayReader::Open has just called Close(), which resets the reader's timer to 0 (Replay.cpp:494). The messenger's clock is CReplayMux::GetTime -> reader GetTime -> m_Timer.m_fTime, so it restarts at 0 (advanced by Master::Action), while everything queued by the first Sync has dispatch times near the loaded mission time t.
- **Trigger:** loading a save whose `.isf` is missing or unreadable while `.sav`/`.rsf`/`.psc` exist (after MP-05, a half-copied save, or files copied by hand). Writer B/C open failures here need an unwritable data folder. Rare but player-reachable.
- **Effect:** wrong behaviour, game state: units created afterwards stay inactive (MisUnits.cpp:390, mode 3), MisNet OnUnitSpawned treats no unit as local, ConfigObject(0) is never sent, timed and repeating messages stall for t seconds of game time (clock restarted at 0), nothing is recorded, and every in-mission save fails (`GetMode() != 0`, PageModes.cpp:481). No crash found.
- **Fix:** in Run, on any failure: Reset() (detach messenger, release recorder/reader/writers), SetC(0), SetMode(0), return false; and make PageGame react to the false return (show the load error and go back to the menu instead of starting the mission). A missing `.isf` should be checked already in CPageModeB::Start (fopen test) so the load is refused before the mission starts.
- **Test:** crafted save set without its `.isf`: the load must be refused with the load error. In-game only for the PageGame part; the Start check is unit-testable.
- **Notes:** the audit missed the clock reset. The same "mode 3 left set" situation exists when Command 0xC9 itself fails (PageLoadInMission.cpp:220 / PageLoadCareer.cpp:662 call SetHost(3) before it and only show the error); that is harmless only as long as no mission is started afterwards in mode 3.

<a id="mp-07"></a>
### MP-07: The replay recorder's source B is never attached: replay.tmp, `.rep` and `.rsf` hold only the file header

- **Verdict:** confirmed (not player-visible, as the behaviour review says)
- **Cause:** every opener of writer B follows it with `rec->SetSourceB(0)` (PageModes.cpp:202, 311, 375, 451; PageNetSession.cpp:537), so CReplayMux::Write's `ps[k + 1]` (Replay.cpp:282) is always null. The only real defect for players is CPageModeB::Start's hard requirement of the useless `.rsf` (PageModes.cpp:297-300: ConvertFile returns 1 when the source is missing -> load fails).
- **Trigger:** any load of a save whose `.rsf` was deleted or not copied (users copying saves by hand copy `.sav`/`.isf` and often miss it). Recording itself: every mission (file stays header-only).
- **Effect:** a save without `.rsf` does not load ("load error"), although the file carries no data.
- **Fix:** in Start, treat a missing `.rsf` as success (create an empty replay.tmp with the header, or skip the copy). Do not re-enable source B (feature, not a fix).
- **Test:** crafted save set without `.rsf`: must load and play identically to the same set with it.
- **Notes:** GAMEPLAY_FIXES.md (MP-07): no stock menu path reaches replays (no main-menu item 0x63000008, SaveReplay needs m_934 == 3 which is never set). That also makes MP-08 and MP-12 unreachable with stock menus.

<a id="mp-13"></a>
### MP-13: Messages dispatched during the save window go into the `.isf` and are missing from save.tmp

- **Verdict:** milder than the entry
- **Cause:** between PageModes.cpp:507 (writer C switched to `<n>.isf`) and :521 (back to save.tmp), the loop calls `msg->vf05()` (CMessenger::Update) once per world; Update sends every due remote message, not only the InstantSave ones, and all of them go to the `.isf`. However the window is narrow: the Update at :503 has just flushed everything due, the clock does not move during the save (no Master::Action; writer C's time is set back to t), and repeating messages are rescheduled to the next period by Dequeue. What can land in the `.isf` instead of save.tmp is therefore only zero-delay messages posted while the save runs: by InstantSave itself (intended) or by handlers of messages delivered locally in those Updates (follow-ups).
- **Trigger:** a message handler that posts an undelayed remote message in reaction to a message delivered during the save Updates. None identified; not proven to occur.
- **Effect:** if it occurs: such a message is in the `.isf` of this save but not in save.tmp, so a later save's `.sav` lacks it (state drift after save -> play -> save -> load).
- **Fix:** during the window, route only the messages posted from InstantSave to writer C (e.g. mark the InstantSave pass and queue other new messages until after `Open(cur)`), or record non-save traffic to both writers. Needs care; first instrument which messages are sent in the window.
- **Test:** in-game only (Trace the message types sent between the two Opens on a few saves).
- **Notes:** low priority unless instrumentation finds non-InstantSave traffic.

<a id="mp-16"></a>
### MP-16: CIDManager::ReleaseID accepts free, already released, stale or out-of-range ids

- **Verdict:** confirmed (the mechanism differs slightly from the entry)
- **Cause:** IDManager.cpp:183-197 tests only nil and `m_worlds[world].empty` (true only between a ResetWorld and the first RegisterObject), then appends the slot to the tail of the free list and does `count--`. It never checks `world < m_worlds.size()` (an out-of-range world indexes past m_worlds/m_tables), `id < table size`, or that the slot is in use (`next == 0xFFFE`). A second release of an id that is still free relinks it at the tail and sets its `next = 0xFFFF`. That cuts off every free slot that followed it (they are lost, not a cycle). Releasing a stale id whose slot has meanwhile gone to a new object (after a ResetWorld and new registrations) frees that live object's slot. RegisterObject later hands the same id to a second object, and the table then points to the newer one.
- **Trigger:** an object destroyed twice, or destroyed after the messenger/ID manager was reset (end of mission or load: CPageModeB::Start/CPageModeC::Save call `idm->vf08()` = Reset while objects of the previous mission may still release ids later). Not proven to occur in stock play.
- **Effect:** messages addressed by id go to the wrong object or are dropped (FindObject returns the other object, or 0); free-list slots leak (the table grows); count underflows. With an out-of-range world: a heap write outside the vectors.
- **Fix:** return unless `world < m_tables.size() && id.id < m_tables[world]->size() && (*m_tables[world])[id.id].next == 0xFFFE`. Valid releases are unchanged.
- **Test:** native unit test: register A, release A twice, register B and C. The ids must differ and the free list must keep all slots. Add a stale-id test across ResetWorld.
- **Notes:** the audit said the double release "makes a cycle". It does not: it truncates the free list.

<a id="mp-18"></a>
### MP-18: CMessenger::Update drops whole received packets while the queue holds m_maxQueue (10000) messages

- **Verdict:** confirmed (rare)
- **Cause:** Message.cpp:715-773: `while (buf && size > 0) { if (m_queue.size() < m_maxQueue) { parse } m_transport->Receive(&buf, ...); }`. With a full queue the packet is taken from the transport and thrown away without a trace. During a load every Receive is CReplayMux::Read -> the reader's GetChunk, which removes the chunk from the reader, so a dropped chunk is lost for good.
- **Trigger:** 10000 queued messages: timed or repeating messages piling up in a very large mission, or a fast-forward in Sync that queues delayed messages faster than they come due. Not observed.
- **Effect:** wrong data on load: the lost messages' state changes are missing after the load; in MP, network messages are lost.
- **Fix:** when the queue is full, stop the receive loop and leave the remaining packets with the transport (for the replay reader: do not call Receive until there is room). Normal play never reaches the 10000 limit, so nothing changes there.
- **Test:** native unit test with a fake transport and m_maxQueue lowered to 2.
- **Notes:** related MP-19 (the other full-queue path).

<a id="mp-20"></a>
### MP-20: A message bigger than an empty 0x3FF-byte stream is silently dropped

- **Verdict:** confirmed
- **Cause:** Message.cpp:536-563: on a serialisation error in the second pass (`first == false`: the stream was already flushed and restarted), the code rolls back (`s->End()`), sets no flag and returns (unless 0x800 is set). Write streams are 0x3FF bytes (Reset :892-894), so a message whose body plus its 2-4 header bytes exceeds 0x3FE bytes (after the machine byte) can never be sent, and nothing logs it.
- **Trigger:** an InstantSave or network message with a large state (long lists). Which message classes can exceed ~1 KB was not checked class by class; the ones known to be large split with 0x800 (CSimManNet, the damage messages).
- **Effect:** wrong data saved: the message is missing from the `.sav`/`.isf` (its state is lost on reload), with no message.
- **Fix:** in the second-pass failure branch, Trace the message type and size; then audit the InstantSave messages' maximum sizes and split the ones that can exceed the limit. The Trace itself has no gameplay effect.
- **Test:** native unit test with a 2000-byte message, which must be reported; an in-game Trace over a large save.
- **Notes:** after the flush, the 0x800 path writes the message once more (see the Message.cpp comment). That is a separate oddity, not part of this list.

<a id="mp-205"></a>
### MP-205: When the LAN list is full, a 65th session is announced again on every seek reply

- **Verdict:** milder than the entry (no pile-up; log spam only)
- **Cause:** GameLobbyLan.cpp:192-201 calls `NotifyNew(&m_Session)` before `list->Add(&m_Session)`, and Add fails at GS_SESSIONS = 64 (GSSessionList.cpp:43). The session is then never found again, so every reply gives it a new id and another NotifyNew. But the consumer, CLobby::OnSessionNew (Lobby.cpp:313-317), has its own LOBBY_MAX_SESSIONS = 64 cap and holds the same 64 sessions, so it ignores the announcement ("too many sessions!" Trace). The page's list is rebuilt from CLobby and gets no duplicates.
- **Trigger:** more than 64 LAN sessions visible.
- **Effect:** a Trace line and a used-up session id per reply; nothing visible.
- **Fix:** Add first, and NotifyNew only when Add succeeded.
- **Test:** native unit test.
- **Notes:** the audit's "duplicate entries pile up in m_Sessions" does not happen.

<a id="mp-208"></a>
### MP-208: The link service reports a disconnect twice and treats a short send as a disconnect (ubi.com path)

- **Verdict:** confirmed (unreachable today: the ubi.com servers are gone)
- **Cause:** GSLink.cpp:239-243: when `n != m_Link.Send(...)`, Send itself calls `OnDisconnect` and `Disconnect`. KeepAlive (:278-282) then calls `OnDisconnect` and `Disconnect` again. The `n != sent` test also treats WSAEWOULDBLOCK (-1) and partial TCP sends as a broken link.
- **Trigger:** the ubi.com lobby link with a full send buffer, or a send error.
- **Effect:** two disconnect callbacks (the state handlers run twice); spurious disconnects under load.
- **Fix:** in KeepAlive, just return after a failed Send. In Send, keep unsent bytes queued on WSAEWOULDBLOCK or a partial send.
- **Test:** native unit test with a fake link.
- **Notes:** none.

<a id="gc-05"></a>
### GC-05: FastGenSpeedControl pairs saved parameters with the wrong generator when one is stopped

- **Verdict:** confirmed (not player-visible with stock data, see GAMEPLAY_FIXES)
- **Cause:** EnvSim/GeneratorControl.cpp:229-269: m_pSaved[i] was filled counting every FastParticleGenerator of the object (:195-222), but the per-frame loop does `if (!IsKindOf(...) || g->stopped) continue;` without `i++`. Every following generator therefore reads the previous one's saved velocity/weight/size/opacity/life/density/wind, and the `i != 1` LocalWind2 choice moves with it. The `i < m_nSaved` bound keeps the index in range, so there is no memory error.
- **Trigger:** an object whose generators are partly stopped. Stock objects with a speed control also have a FastGenHeightControl, which stops or starts all of them together, so the mix never happens with stock data.
- **Effect:** wrong effect parameters (visual only); no corruption.
- **Fix:** in the loop, count i for every FastParticleGenerator (`if (!IsKindOf) continue; if (stopped) { i++; continue; }`). Identical whenever all generators share the same stopped state.
- **Test:** native unit test with three generators, the middle one stopped.
- **Notes:** none.

<a id="gc-13"></a>
### GC-13: ShiftTexture's copy constructor resets TexUnit to 0

- **Verdict:** confirmed (not player-visible: no stock object uses ShiftTexture, GAMEPLAY_FIXES)
- **Cause:** SH3Controllers/ShiftTexture.h:21-22: the copy constructor copies m_fUSpeed/m_fVSpeed/m_f4C and zeroes the offsets and times, but sets `m_nTexUnit = 0` instead of `other.m_nTexUnit`.
- **Trigger:** a cloned object (effects, units from templates) whose ShiftTexture scrolls texture stage 1 or 2. No stock data uses ShiftTexture.
- **Effect:** the clone scrolls stage 0 (visual only).
- **Fix:** `m_nTexUnit = other.m_nTexUnit;`.
- **Test:** native unit test of the copy constructor.
- **Notes:** none.

<a id="gc-14"></a>
### GC-14: ShipWakeRender leaves depth test, blend and alpha state changed when its vertex program failed

- **Verdict:** unsettled (the described difference to the success path does not exist; trigger negligible)
- **Cause:** EnvSim/ShipWakeRender.cpp:137 sets `m_bSkip = true`, :168-175 calls SetBlendFunction(7, 8), SetAlphaFunc(6), EnableDepthTest(false) and Enable(), and returns false if `g_ShipWakeProgram.errorText` is set. AfterRender (:252-257) returns without restoring anything while m_bSkip is set. But the success path also ends with m_bSkip still true: the original is the same (0x100113ab `mov byte [esi+0xa4], 1`, no reset before the success `ret` at 0x10011885). So the restore code in AfterRender runs only when AfterRender follows a BeforeRender that took the early `if (m_bSkip) return true;` branch. sObject::Render/AfterRender (Kernel/Object.cpp:647-667) pair them 1:1. Either the wake object is rendered twice per frame (pass 1 sets the states, pass 2 restores them), or the states leak in both paths and the renderer resets them per material. In both cases the failed program does not change the restore behaviour; it only returns false, which also stops the BeforeRender loop for the object's later controllers.
- **Trigger:** a driver on which `vs.1.1` fails to assemble or create (all D3D9 hardware supports vs_1_1, so practically none).
- **Effect:** possibly wrong render state for the rest of the pass, plus the error text drawn every frame. Not shown to happen. - Fix (if wanted): test errorText before changing any state and return false before `m_bSkip = true`. This is identical whenever the program compiled.
- **Test:** in-game only, or an emucheck harness of the Before/After pair with errorText set, recording the sCamera state calls.
- **Notes:** the audit assumed that the success path clears m_bSkip; it does not.

<a id="sim-108"></a>
### SIM-108: Saving the bomb's state releases it again (bomb-bay count decremented twice)

- **Verdict:** confirmed
- **Cause:** CSimBombNet::SerializeState (SH3Sim/SimNetEx.cpp:100-122) runs `if (b->running) { if (b->m_fDelay >= 0) { b->Release(b->m_fDelay); return; } ...` in both directions. On the writing side the bomb has already been released, and amun_Bomb::Release (Bomb.cpp:76-82) does `m_List.Remove()` (no-op) and `((SSimBombBay *)m_Link.m_pTarget)->m_nBombs--` again; nothing tests `s->writing`.
- **Trigger:** an in-mission save (InstantSave walk) or an MP state send while an aircraft's bomb is in its release delay (a stick release, AIAirplane.cpp:211-219, delays of >= 0.25 s each). Uncommon but stock-reachable.
- **Effect:** the airplane's bomb count drops by one extra per pending bomb (can go negative); AIAirplane uses it for the drop tolerance, so the plane's later attack logic sees too few bombs. No crash (except via SIM-109 if the link is gone).
- **Fix:** call Release only when `!s->writing` (the writer keeps its early return so the stream layout is unchanged). Reading a save is unchanged.
- **Test:** emucheck on 0x10023bc0 in write mode with running = 1, m_fDelay = 0.3 and a fake bomb bay count of 4: stays 4 after the fix.
- **Notes:** the visible effect (a bomber that saved mid-stick behaves as if lighter) is only after a save, which players cannot tell from normal play; category A is right.

<a id="sim-220"></a>
### SIM-220: Rank decorations leave the render target set, and the null check of the WriteMessage call is misplaced

- **Verdict:** milder than the entry
- **Cause:** CCrewFigure::DrawRank (game/ConfigureMan.cpp:40-87) returns on `rank == -1` after `cam.SetRenderTarget(m_rankTex, ...)` without `cam.ReleaseRenderTarget()`; InitRanks tests `tex->width != 256 || tex->height != 128 && WriteMessage` (:111); `u[rot % 4]` reads before the array for a negative Rot.
- **Trigger:** DrawRank(-1, -1) has one caller (SH3/Game.cpp:998), which always calls DrawRank(a, ...) right after it. Kernel's SetRenderTarget returns at once while a target is set (`if (pRenderTargetSurface) return;`, Kernel/OTLENG_dx.CPP:2290), so the second call draws into the still-set rank target and its ReleaseRenderTarget restores the saved back buffer: nothing is drawn with the wrong target. WriteMessage is never null in sh3.exe (IgnoreMessage, SH3/Main.cpp:243), so the precedence slip never calls through null. Stock Ranks.ini has Rot=3 only.
- **Effect:** none in stock play; a negative Rot in a mod gives garbage UVs (stack read, no fault).
- **Fix:** call `cam.ReleaseRenderTarget()` before the early return, write `(tex->width != 256 || tex->height != 128) && WriteMessage`, and use `((rot % 4) + 4) % 4`. No visible change.
- **Test:** native test of the rot index; in-game only for the render target.
- **Notes:** the "black or corrupted UI frame" effect of the audit does not happen with the existing caller.

<a id="ga-16"></a>
### GA-16: Torpedo page: closing it during a drag can leave the drag flag set

- **Verdict:** confirmed
- **Cause:** CPageTorpedo::Refresh (SH3/Pages/PageTorpedo.cpp:1769-1786) ends a drag with `Message(0xaaaa001d, 0, 0)`, but the drop handler breaks out before `m_6f4 = false` when `g_MenuFocus_p3` is not a stat bitmap array (:1201-1206); Refresh then sets m_6f8 = m_6fc = -1 and leaves m_6f4 true.
- **Trigger:** stock: close the page with a key while dragging and the cursor is not over a slot.
- **Effect:** on the next opening no drag starts (0xaaaa001e breaks on m_6f4) until one drop runs; that drop, in port, calls `ShowInfo(m_258[-1], m_2f4[-1], ...)` (:1721), i.e. m_228[11] / m_2c4[11] (valid pointers, wrong info box). No crash.
- **Fix:** in Refresh clear m_6f4 and return the dragged control home directly instead of relying on the drop message. UI only; the stuck state disappears.
- **Test:** in-game: start a drag, press the close key with the cursor off the slots, reopen and drag.
- **Notes:** the visible change is only the removal of a stuck UI state; A is fine.

<a id="ui-16"></a>
### UI-16: Vertical MenuSlider: the Down key clears VK_UP instead of VK_DOWN

- **Verdict:** confirmed (as reclassified: A, not player-visible)
- **Cause:** MenuSlider::Action (menubase/menucontrols.cpp:2226-2230): in the `m_pressed[VK_DOWN]` arm the code calls `g_MenuInput.ClearPressed(VK_UP)`. VK_DOWN stays pressed, so MenuControl::Action at the end (636-648) navigates to `m_nav[1]` if one is set, and every later item this frame still sees Down.
- **Trigger:** a vertical slider (stock: 0x3F040003 message-log scroll bar and the barracks crew-list bar 0x67000006) with keyboard focus and Down pressed. Neither has a down neighbour, so stock play shows no effect (GAMEPLAY_FIXES).
- **Effect:** with a down neighbour (mods), the value decreases and the focus jumps away. No memory fault.
- **Fix:** `g_MenuInput.ClearPressed(VK_DOWN)`.
- **Test:** a native unit test: a vertical slider with m_nav[1] set, Down pressed, and the focus must not change.
- **Notes:** this is not a stability bug (no crash or corruption). It is a behaviour fix that players cannot see, which is why it is in A.

<a id="ui-32"></a>
### UI-32: MenuItem::HitTest uses the focused item's position, not its own

- **Verdict:** confirmed (as reclassified: A, latent)
- **Cause:** MenuItem::HitTest (menubase/menubase.cpp:467-489) calls `g_MenuFocus_p3->GetAbsPos(&px, &py)` but uses `this`'s m_w/m_h. That is wrong for any item that is not the focus, and a NULL dereference when nothing has the focus.
- **Trigger:** none in stock play. The three callers (PageAudioSettings.cpp:153 on the knob that sent BUTTON_PRESSED, Dials.cpp:117 after `m_dial->ID[0] == g_MenuFocus_p3->ID[0]`, and PeriscopePage.cpp:376 on g_MenuFocus_p3 itself) always test the focused item with a non-NULL focus (GAMEPLAY_FIXES).
- **Effect:** none today.
- **Fix:** `GetAbsPos(&px, &py);` (on `this`). It gives the same result for every existing call.
- **Test:** a native unit test of HitTest on an unfocused item, and on the focused item against the original 0x004cb8f0 (identical).
- **Notes:** none.

<a id="ui-45"></a>
### UI-45: A crew order that is not accepted is re-posted without its second and third parameters

- **Verdict:** confirmed (as reclassified: A, no effect in stock play)
- **Cause:** OrdersQueue::Execute (sh3commands/InOutCmd/AI_SM_Actions.cpp:175-184) does `if (!IsCrewOrderAccepted(cmd, member)) { SH3Commands::PostCommand(cmd, p1, 0, 0); return; }`, so p2 and p3 are replaced by 0 on the direct path. "Not accepted" is the normal idle path; a busy station queues the order with all parameters.
- **Trigger:** none with stock data. Every CMDF_CREW post found passes p2 = p3 = 0 (GAMEPLAY_FIXES UI-45: CameraCmd, SubCmd, VoiceCmd, KeyCmd, Dials, PageLayout). The one post with p2 != 0 (UnitPicker.cpp:343) has no CMDF_CREW.
- **Effect:** none today. A future or modded crew order with extra parameters would lose them.
- **Fix:** `SH3Commands::PostCommand(cmd, p1, p2, p3);`. With p2 = p3 = 0 it is the same call.
- **Test:** a native unit test with a stub PostCommand recording its arguments.
- **Notes:** not a stability bug. It is in A only because the fix cannot be seen by players. In the same function, `gi->m_msgBox` is used without testing `gi` (UI-26).

<a id="sh3b-02"></a>
### SH3B-02: Deleting a replay leaves stale list entries: the next delete or play hits the wrong replay

- **Verdict:** confirmed
- **Cause:** the delete arm of `CPageReplay::Message` (PageReplay.cpp:157-164, 0x470e10) calls `DeleteSaveFiles(e->m_dir, e->m_name); LoadList();`, and `LoadList` (103-112, 0x470cb0) clears only `m_listBox`, while `ScanDir` appends fresh `CReplayEntry`s to `m_entries` with `e->Link(GetListTail(...)); m_entries.m_count++`. `m_entries.Clear()` is called only in `Refresh` (line 129). After deleting row N the list holds the K old entries followed by the K-1 new ones, and `m_entries.Get(m_listBox->m_sel)` (`CReplayList::Get`, 0x471420, walks from the head) returns old entries: row N gives the already-deleted entry, every row > N gives the old entry `sel`, which is the replay shown one row above the selected one.
- **Trigger:** on the Replays page, delete a replay that is not the last one, then without leaving the page delete or play a replay below it. Stock data, normal UI use; likely for anyone tidying their replays.
- **Effect:** data loss (the replay above the selected one is deleted) or the wrong replay is played; deleting row N again does nothing (`DeleteSaveFiles` finds no files). Each delete also leaks K entries (0x510 bytes each) until the page closes (Refresh frees them all, so not a lasting leak).
- **Fix:** call `m_entries.Clear()` at the start of `LoadList`, before `m_listBox->Clear()`'s rescan. ResetAlpha's first LoadList runs after Refresh has already cleared, so the normal open path is unchanged.
- **Test:** emucheck harness or native test: build the list from a temp directory with three .rep files, run the delete arm on row 0, then check that `Get(0)` names the file shown in row 0. In-game: delete the first of three replays and delete the (new) first; the right file must go.
- **Notes:** compare PageLoadInMission.cpp:192-193, which removes the entry. The long-name copy mentioned under SH3B-49 (`strcpy(m_name /*0x100*/, name)` in CReplayEntry, line 52) is harmless here: m_name ends at +0x50c, and the worst overrun (259 bytes) only reaches `m_type` (+0x50c..0x50f), which the constructor writes right after; the object is 0x510 bytes.

<a id="sh3b-04"></a>
### SH3B-04: Replay Play switches the multiplayer master to replay mode before steps that can fail

- **Verdict:** milder than the entry
- **Cause:** in the Play arm of `CPageReplay::Message` (PageReplay.cpp:174-195, 0x470e10) `mp->SetHost(2)` runs before `date.Load(path)` (type 1), `w->Write(path, g_LastMission)` (type 0) and `st->Command(0x65, &args)`. Each failure just `break`s with no message, leaving the host at 2; `g_gameMode = 5` (type 1) or `4` (type 0) is also already set before `Command(0x65)` can fail.
- **Trigger:** a replay whose .dte is missing or unreadable, a .msf that the writer rejects, or a load command that fails (damaged replay files). Rare.
- **Effect:** the click silently does nothing and the master stays in host mode 2, the game mode at 4 or 5. Every main-menu entry that starts something sets them again (PageMain.cpp:150-230: career, load, multiplayer, museum, single mission and quick mission call `SetHost`, and set `g_gameMode` where they need it); only Settings, Credits and Replays do not, and none of those starts a game (Replays sets host 2 itself on Play). No crash or saved-data effect was found.
- **Fix:** remember the previous host and game mode and restore them on the three failure paths (or move `SetHost(2)` to just before `Command(0x65)` and restore only on that failure). Optionally show the existing load-error box. Success path unchanged.
- **Test:** in-game only (a replay with a deleted .dte); or a native test of the reordered arm with a mock master.
- **Notes:** the entry's "the menus that follow run with the master in replay mode" is true but has no observable consequence in the menus traced. Low priority.

<a id="sh3b-08"></a>
### SH3B-08: Loading a career save changes career state and game mode before the load can fail

- **Verdict:** worse than the entry
- **Cause:** the Load arm for a save (PageLoadCareer.cpp:647-665, 0x46a400) runs `LoadCareer(e->m_patrol, e->m_10 /*3*/); InitBoat(); LoadCrewFile(0, sav); g_gameMode = 7; mp->SetHost(3);` and only then `if (!Command(0xc9, &args)) { ShowLoadError(); break; }`. `CGameInfo::LoadCareer` (gameinfo.cpp:2198) is not only an in-memory switch: for mode 3 it calls `DeleteFolder` on every later patrol folder (`i != idx && mode == 3`), resets their patrol and career records, sets `m_curPatrol = idx` and writes `Patrols INIT` to Patrols.cfg (`SaveFile(true)`).
- **Trigger:** any failing load command: a missing or damaged .sav (or its companion files) of the selected save, including the phantom-save state of SH3B-06. Rare, but it does happen (antivirus, failed save, full disk).
- **Effect:** after "load failed" the career on disk is already rolled back to that patrol: later patrol folders and their saves are deleted and Patrols.cfg says the career is at that patrol (permanent data loss when the save is in an older patrol). In memory the crew is the save's crew, the boat is re-initialised from that patrol, `g_gameMode = 7`, host 3; the next Start from the career menu uses that mixed state.
- **Fix:** before LoadCareer, check that the files the 0xc9 command needs exist and can be opened (at least `<name>.sav` and the crew cfg); if not, ShowLoadError without touching the career. A file that exists but is damaged would need LoadCareer to run after a successful parse (larger change); the pre-check covers the practical case. Successful loads unchanged.
- **Test:** crafted career with a crew_config_X.cfg but no X.sav in an older patrol: load it (in-game, or a native test of the pre-check) and check that the later patrol folders and Patrols.cfg are untouched.
- **Notes:** the entry missed that LoadCareer itself deletes folders and rewrites Patrols.cfg. Related: SH3B-06, SH3B-09.

<a id="sh3b-09"></a>
### SH3B-09: Deleting a completed patrol leaves the save files of the later patrols

- **Verdict:** confirmed
- **Cause:** the completed-patrol arm of the delete button (PageLoadCareer.cpp:552-556, `else if (m_list->m_sel >= 1)`, reached for entry types 0/2/6) deletes `for (i = e->m_patrol + 1; i < m_curPatrol - 1; i++) DeleteFiles(<player>\<i>, 0)`, so folders `m_curPatrol - 1` (the last completed patrol) and `m_curPatrol` (saves of an unfinished next patrol) survive. Then `m_curPatrol = e->m_patrol` and the records are reset; no `DeletePatrolFolders` follows. The in-progress arm (line 479) uses `i < m_curPatrol`, and the load paths call `DeletePatrolFolders(m_curPatrol + 1)`.
- **Trigger:** delete a completed patrol record at least two patrols back after having saved during the later patrols (stock data, normal UI; the prompt says the later patrols are removed).
- **Effect:** the folders of patrols `m_curPatrol - 1` and `m_curPatrol` keep their `crew_config_*.cfg` and .sav files. When the career reaches those patrol numbers again, `GetSavedFilesPerPatrol` lists the old timeline's saves in the load list, and loading one brings the deleted timeline's crew, boat and mission state into the new career.
- **Fix:** delete up to and including `m_curPatrol` (`i <= m_curPatrol`), or call `DeletePatrolFolders(e->m_patrol + 1)` after the loop as the load path does. Whether folder `e->m_patrol` (which becomes the current patrol) should be emptied is a design question; the minimal fix leaves it. The only visible difference: stale saves of the deleted timeline no longer show up later.
- **Test:** crafted career with 4 completed patrols and saves in folders 2..4; delete patrol 1's record (in-game, or native test of the arm) and check that folders 2..4 are gone.
- **Notes:** the `if (e->m_10 == 3)` block inside this arm (557-561) is dead, because the arm is only reached for types 0/2/6.

<a id="sh3b-21"></a>
### SH3B-21: Transfer page quits the game with exit(0) when no flotilla is active at the date

- **Verdict:** milder than the entry (stock data does not reach it; the InitRoom exits are deliberate diagnostics)
- **Cause:** FillFlotillas (PageTransfer.cpp:130-134): `if (m_ids[m_flotSel] == -1) { m_flotSel = 0; if (m_ids[0] == -1) exit(0); }` runs when no flotilla's range `[start-01, end-of-last-period-31)` contains career date + 0x9d80 minutes (28 days). `CPageTorpedo::InitRoom` (PageTorpedo.cpp:483-540, 0x40c4b0) shows a MessageBox and calls `exit(0)` when the torpedo room object is missing or any slot type is >= 11.
- **Trigger:** stock Flotilla.cfg: the last ranges end 1945-05 (flotillas 2 and 4) and 1945-06 (flotilla 7, "Date7_0_1=1945, Month7_0_1=6", so its end test is 19450631), and the career ends in May 1945, so date + 28 days is always inside flotilla 7's range; stock is safe. Only mods whose last flotilla ends earlier than the campaign end (or a career date edited past it) reach the Transfer exit. InitRoom: torpedo mods with type ids >= 11, or broken data.
- **Effect:** the game process ends without saving (exit(0) runs atexit handlers but no game save); the InitRoom MessageBox may be hidden behind the full-screen device, so the user sees a "CTD".
- **Fix:** Transfer: when no flotilla is active, keep the current one (do not exit): fill the list with the current flotilla only or show the "transfer not possible" message and leave the page. InitRoom: clamp a bad type to an empty slot (or the first valid type) and write the message to the log instead of exiting. No change for valid data.
- **Test:** emucheck of 0x466080 with a career date after every flotilla's end (must return, not call exit); crafted Basic.cfg torpedo type 11 for InitRoom.
- **Notes:** the InitRoom exits are intentional config checks by the developers; changing them is a robustness choice, not a defect fix. Keep the message text.

<a id="sh3b-23"></a>
### SH3B-23: Transfer stores both departure coordinates into DeparturePointLong (wrong element, latitude never updated)

- **Verdict:** confirmed (no visible effect: overwritten before use)
- **Cause:** PageTransfer.cpp:219-220: `for (k < 2) CareerI()->m_1d9e50 = m_flotillas[f].m_departurePoint[j][k];` writes both values to `m_1d9e50` (DeparturePointLong, +0x1d9e50) and never `m_departurePointLat` (+0x1d9e58). `m_departurePoint` is a `double[2][10]` view of `Long[10], Lat[10]`, so `[j][k]` reads element `j*10+k`: Long[1] for period 0, Lat[1] for period 1, and memory past the Lat array (`m_1690`, inside the flotilla record) for later periods.
- **Trigger:** every transfer, stock data.
- **Effect:** none visible. "Start patrol" (PageCareerMenu.cpp:102) calls LoadPlayerSubmarine, which for `m_base != -1` recomputes `m_1d9e50` and `m_departurePointLat` from the new base (CampaignUtils.cpp:454-464) before the patrol record or the player sub's position use them (GAMEPLAY_FIXES).
- **Fix:** `m_1d9e50 = m_flotillas[f].m_departurePointLong[j]; m_departurePointLat = m_flotillas[f].m_departurePointLat[j];` (better: the base index found as in CampaignUtils.cpp:460-462). No visible change.
- **Test:** emucheck of the Transfer arm checking +0x1d9e50/+0x1d9e58 against the flotilla table.
- **Notes:** data hygiene only; low priority.

<a id="sh3b-41"></a>
### SH3B-41: A nested message box makes the outer one invisible but still modal (hang until Escape)

- **Verdict:** milder than the entry (no hang; the outer prompt is cancelled)
- **Cause:** `CPageMessage::Run` (PageMessage.cpp:43-94) sets `m_running = false` before `ResetAlpha()` and `Action()`, so a second Run while the first loop is active does not "return at once": it replaces `m_result`, the texts and buttons, and runs its own nested loop. When the nested box is closed it sets `m_done = true` and its Refresh sets `m_state = 0`; control returns into the outer `while (!m_done)` loop, which ends immediately. The outer `*result` was never written, so the outer `Ask` returns its default (`def`, normally 1 = No/cancel) and its question was never visible after the nested box replaced the text.
- **Trigger:** code reached through the modal loop's DoFrame that calls Ask/ShowOK while a box is open. CGame::Action freezes the other menus while the box runs (comment at 123-127), which makes most page-driven nesting impossible; the multiplayer "connection lost" path named in the entry was not confirmed to run then. Rare at most.
- **Effect:** the first question is answered "No" (or the default) without the player choosing; `g_MenuInput.RestoreModal()` runs twice (harmless unless the modal state is a stack, not traced). No hang.
- **Fix:** in Run, if `m_running` is already set, queue the text (or show it after the outer loop ends) instead of re-entering; or save and restore the outer box's state around the nested loop and clear `m_done` after it. No change when boxes are not nested.
- **Test:** native test: call ShowOK from inside an Ask's loop and check that Ask still waits for its own answer.
- **Notes:** the entry's mechanism ("returns at once because m_running is set") does not match Run, which clears m_running.

<a id="sh3b-49"></a>
### SH3B-49: Single-mission load list: unbounded file name copy, and ".sav" matched anywhere in the name

- **Verdict:** confirmed (and a related, worse stock-reachable defect found in DeleteFiles)
- **Cause:** `CPageLoadInMission::ScanSaves` (PageLoadInMission.cpp:112-133, 0x4714d0) accepts any file with `strstr(fd.name, ".sav")`, then `strcpy(name /*0x100*/, fd.name /*up to 259*/); name[strlen(name) - 4] = 0;`, so "Mission1.sav.bak" becomes entry "Mission1.sav" and a 256+ character name overruns `name` by up to 4 bytes on the stack. The delete arm (186-193) then calls `DeleteFiles(e->m_dir, e->m_name)`, which removes every file whose name contains `"<name>."` (gameinfo.cpp:1481-1483, `strstr`).
- **Trigger:** backup copies like "Mission1.sav.bak" or "x.save" in `<data>\SingleMissions` (users do this), or a very long file name. The related defect needs only stock use: because DeleteFiles matches substrings, deleting save "1" also deletes every file containing "1." (e.g. "11.sav", "21.msf"), and deleting "a" deletes files of "Ba", "Ka"... Single-mission save names are free text (10 characters), so this is reachable.
- **Effect:** a bogus list entry; deleting it removes the backup file itself (and anything else containing "Mission1.sav."), loading it fails. Stack overrun of a few bytes for very long names. Related: data loss of other single-mission saves whose names end with the deleted name.
- **Fix:** accept only names whose last 4 characters are exactly ".sav" (`_stricmp(name + len - 4, ".sav") == 0`), bound the copy, and delete with the exact-match `DeleteSaveFiles` (NetSettings.cpp:55, which requires `strlen(fd.name) == strlen(name) + 4`) instead of DeleteFiles. Normal saves behave as before.
- **Test:** native test of the filter; crafted SingleMissions folder with "1.sav", "11.sav", "x.sav.bak": delete "1" and check that "11.*" survives.
- **Notes:** the DeleteFiles substring match also affects every other DeleteFiles(dir, name) caller (gameinfo module); flag it to the owner of that module. The CReplayEntry copy mentioned here is harmless (see SH3B-02 notes).

<a id="sh3a-50"></a>
### SH3A-50: ResetCrewState / SetCampaignMode delete crew members that could not be placed in port

- **Verdict:** confirmed (the SetCampaignMode part; the ResetCrewState part is unreachable with stock crew sizes)
- **Cause:** `ResetCrewState` (0x00435300) loops records 111..120, tries `MoveToCategory` into 6/7/5/3/4 and then sets `crew[i].id = -1` unconditionally: a man whose move failed is deleted (message 0x196 "Not enough room!"). In port, `SetCampaignMode` (0x004378a0) sets `crew[i + 13].id = -1` for the whole DC range `m_2100 .. m_2100 + quota[11]` (records 107..116 on VII), deleting whoever `PlaceSpecialists` (6000-6045: moves DC men to 6, 7, 1, then officer posts 0/3/4/5) could not place. Neither lowers the class counters until the next recount.
- **Trigger:** ResetCrewState: 6+7+5+3+4 quotas are 54 (VII) / 64 (XXI) slots, above the whole stock crew, so it cannot fail in stock. SetCampaignMode: returning to port with the DC team still manned while quarters 6 and 7, category 1 and the officer posts are full (VII: 24 + 2 bunk/engine slots + 4 posts) - possible with a large crew, rare.
- **Effect:** DC men vanish from the career (saved with the next crew file); counts drift until recount.
- **Fix:** in ResetCrewState drop the unconditional `crew[i].id = -1` (a successful MoveToCategory already empties the source record; a failed one should leave the man where he is, or move him to the recruit pool); in SetCampaignMode skip records that are still occupied, or try every category (and the pool) before clearing. In the non-faulting case (everyone placed) nothing changes.
- **Test:** crafted career (full quarters, full DC team) entering port; native harness on 0x004378a0 counting g_crew records before/after.
- **Notes:** keeping a man in a DC record in port needs a check that the port barracks view tolerates an occupied DC range (it hides category 11 there); otherwise move him to the recruit pool. Related SH3A-39 (range 111..120 vs 107..118).

<a id="sh3a-51"></a>
### SH3A-51: FillSecondOfficer overwrites the hurt officer of post 2 when the first move is refused

- **Verdict:** confirmed
- **Cause:** `FillSecondOfficer` (0x0042aea0): the first loop calls `AssignOfficer(2, slots[i], true)` for the first empty post of `{8,9,5,6,7,10,11,3,4,0}` and `break`s; `AssignOfficer` (0x00428370) silently returns when `m_38[MapRankIndex(b)] >= 0.99f` (destroyed compartment). Since `i != 10`, the second loop then runs `AssignOfficer(slots[j], 2, true)`, i.e. `crew[2] = crew[slots[j]]` while post 2 still holds the hurt officer. Also `m_30[slots[i]] = GetSkill(slots[i], ...)` uses a post number as category index.
- **Trigger:** in a mission (Action, every frame) while officer 2 is wounded and the first empty post of the list lies in a compartment at level >= 0.99, with another fit officer on board. Heavy damage, normal play; not frequent.
- **Effect:** the wounded second officer is overwritten (lost from the career); skill bars of the wrong category recomputed, the changed ones stale until the next 600 s tick.
- **Fix:** run the second loop only if the first move succeeded (`if (crew[2].id == -1)`), or test `m_38[MapRankIndex(slots[i])] < 0.99f` when picking the empty post. The first variant keeps every non-faulting case identical. Replacing `GetSkill(slots[i])` by `UpdateRankSkill` changes the skill values shown in normal play, so that part is a B change.
- **Test:** emucheck on 0x0042aea0 with crew[2] wounded, post 8 empty and m_38[MapRankIndex(8)] = 1.0, post 9 fit; check crew[2] after.
- **Notes:** none.

<a id="ge-06"></a>
### GE-06: with no usable sound device every SoundSource retries DirectSound creation every frame

- **Verdict:** confirmed
- **Cause:** `SoundSourceCtl::Action` (SOUND 0x100084d0) calls `Create` while `m_pSound == NULL` and returns without setting `m_b2EC` when creation failed; `Create` constructs a `CSSource` whose ctor runs `SoundSystemInit` (Sound.cpp:301): `g_nDSRef++`, and with `!g_bSoundOK` `CoInitialize(0)` + `DirectSoundCreate8`, plus on a SetCooperativeLevel failure a device create/release; then Create deletes the CSSource again. Every frame, for every sound controller, with a "SND: ERROR ... sound not created" Trace each time. CoInitialize is never balanced.
- **Trigger:** a PC without a usable audio output (no device, disabled, exclusively held, broken driver) - hardware/driver state, uncommon but real (headless / remote sessions).
- **Effect:** heavy per-frame CPU cost in 3D scenes (hundreds of sound controllers), a quickly growing log, COM init count growing without limit. No crash.
- **Fix:** remember a failed device init in SoundSystemInit (a static "failed" flag; retry only on an explicit SoundMgr refresh), and in SoundSourceCtl::Action mark a failed creation (e.g. `m_b2EC = true` with m_pSound NULL, which the later `if (!s || !g_bSoundOK)` test already handles). With a working device nothing changes (no sound either way without one).
- **Test:** native test with DirectSoundCreate8 hooked to fail, counting calls per frame; in-game with the audio device disabled.
- **Notes:** none.

<a id="ge-25"></a>
### GE-25: 16-bit TGAs lose their 1-bit alpha

- **Verdict:** confirmed (not player-visible, as the behaviour review found)
- **Cause:** `gliReadTGA` (Kernel/tga.cpp:207-212) expands 1555 pixels as `0xff000000 + ((v & 0x1f) << 19) + ((v & 0x3e0) << 6) + ((v >> 7) & 0xf8)`, ignoring bit 15 (alpha), so every pixel is opaque.
- **Trigger:** a 16-bit caustics.tga (the only gliReadTGA caller); stock caustics.tga is 8-bit. All stock 16-bit textures go through the regular texture loader.
- **Effect:** none visible: Caustics copies one byte per pixel anyway.
- **Fix:** `((v & 0x8000) ? 0xff000000 : 0) + ...`. No visible change.
- **Test:** native unit test of the 1555 expansion.
- **Notes:** confirms the GAMEPLAY_FIXES reclassification to A.

<a id="krn-20"></a>
### KRN-20: CIniFile::FindSection returns a section with a different name on a hash collision

- **Verdict:** confirmed (collision needs particular names; rare)
- **Cause:** FileManager/IniFile.cpp FindSection (0x10005760), hash path: `it = SECTION_MAP->find(h); if (it == end || it->first != h) return 0; s = it->second; if (s->name && !strcmp(s->name, buf)) m_pLastSection = s; return s;`. The name compare only decides whether to cache; `s` is returned even when the names differ, and the other multimap entries with the same hash are never examined. IniHash (IniFileData.h:45) is `h = h * 33 + *s++` on signed chars, so two names that differ by +1 in one character and -33 in the next collide (e.g. "x1b"/"x2A", "Unit1b"/"Unit2A"); for crypted files the hash is over the encoded bytes.
- **Trigger:** a lookup of a section name that does not exist (or exists later in the multimap) and collides with one that exists. Normal SH3 section names (UNITn, CREWn, EQUIPn, ...) differ in digits and rarely produce the 33-pattern; crypted career files hash scrambled bytes, where a collision is a ~2^-32 event per pair, but the 33-structure survives in short names. Rare in practice; not found in stock files (not exhaustively checked).
- **Effect:** Get* returns the other section's values; Set* writes keys into the other section instead of creating the new one; SaveFile then stores the merged section in the config/career file (persistent data corruption). A SectionExists() test answers true wrongly.
- **Fix:** walk `equal_range(h)` and return the first entry whose `name` matches `buf` exactly; return 0 if none. Non-colliding lookups are identical (one entry, same compare).
- **Test:** native unit test on CIniFile with sections "x1b" present and lookup "x2A" (original returns "x1b", fix returns 0); also two colliding sections both present, each found by its own name.
- **Notes:** the same weakness in KRN-23 (BigFile) and in FindEntry if it uses the same pattern (check FindEntry/FindSectionEntry when fixing).

<a id="krn-23"></a>
### KRN-23: big-file index keyed only by name hash: lookups can return another file

- **Verdict:** milder than the entry (not reachable with stock data)
- **Cause:** FileManager/BigFile.cpp: `typedef std::map<unsigned long, SBigFileEntry *> TBigFileMap;` keyed by `BigFileHash` (`h = h * 33 + c` over the lower-cased, '/'-normalised path); FindFile (0x10001ff0) returns `m_Files.find(h)->second` without comparing `e->name`, and OpenBigFile's `m_Files.insert` silently keeps the first entry of a colliding pair.
- **Trigger:** the only archive the game opens is Data/Terrain/Data/TerrainData.BFI (game/Terrain.cpp:387; read through FileRead in TerUtils.cpp). A scan of the stock index (129600 names, MK.RL2 and RS.RL for all 64800 1-degree tiles) finds no hash collision among its names, and since every tile name exists, no absent tile name can collide either. Only a mod that ships its own .BFI with other names, or a future use of the big-file manager, can hit it.
- **Effect:** (if hit) FileExists true for a missing file and FileRead returning another file's bytes: wrong terrain/mask data, possibly a crash in the terrain parser on mismatched sizes.
- **Fix:** change to a multimap (or keep the map and chain) and compare the normalised name in FindFile. Identical results for all stock lookups.
- **Test:** native unit test with a crafted two-entry .BFI whose names collide ("a1b", "a2a" pattern) plus lookups of each; regression: all 129600 stock names resolve to the same entries before/after.
- **Notes:** scan script used: scratchpad audit/bfi.py (read-only).

<a id="krn-30"></a>
### KRN-30: CVarSet::Test checks `v >= hi` instead of `v <= hi` (state-machine "...VarBetween")

- **Verdict:** confirmed (not visible in vanilla; changes behaviour for mods that use the actions)
- **Cause:** Utils/VarSet.cpp CVarSet::Test (0x10007350): `return it != m_map.end() && lo <= it->second && it->second >= hi;`. The second comparison is reversed, so the test is true only for `v >= max(lo, hi)` instead of `lo <= v <= hi`. Only callers: StateMachineCtl/VarActions.cpp:52 and :95 (IsGlobalVarBetween / IsLocalVarBetween).
- **Trigger:** a state machine (crew/animation .sm data embedded in .dat files) using IsGlobalVarBetween/IsLocalVarBetween. Per GAMEPLAY_FIXES (grep -a over the whole stock install), none of the variable actions occur in stock data, only in StateMachineCtl.act itself. Mods: possible.
- **Effect:** no crash; the condition fires at the wrong values in mods that use it. Nothing in vanilla.
- **Fix:** `lo <= v && v <= hi` behind [Stability] FixStateMachineVarBetween (default 0, as GAMEPLAY_FIXES recommends), because a mod may have been tuned to the actual behaviour. With the default the original behaviour is kept bit for bit.
- **Test:** native unit test of CVarSet::Test(name, 1, 3) with v = 2 (original false, fixed true) and v = 5 (original true, fixed false); behaviour with the switch at 0 identical to the original (emucheck on 0x10007350).
- **Notes:** strictly this is not a stability fix (no crash/UB); it belongs in A only because vanilla shows no difference. For modded data it is a B-type change, hence the default-off switch. Keep it out of the "always on" fix batch.

<a id="a2-sim-02"></a>
### A2-SIM-02: When the next ship in the list broke apart, the ships after it missed that frame's collision tests

- **Verdict:** ours: defect of the stage-2 fix COL-17 (found by audit 2, CONFIRMED; wrong behaviour for one frame, low).
- **Cause:** COL-17 made the collision manager's two loops (SH3Collisions/SH3ColManager.cpp) save the next ship before the body runs, so that a ship that breaks during its own turn does not end the pass. It did not cover the case that the saved next ship is the one that breaks: `Break` unlinks that ship's node and clears its `next`, the loop stepped onto the unlinked ship and ended there.
- **Trigger:** pair loop: ship a collides with its list successor b and the collision breaks b. Grounding loop: an exploding object breaks the successor of the grounded ship.
- **Effect:** every ship behind b in the list got no grounding or pair test in that frame. In this case v1.3 was better (its outer loop went on from a's successor). No use after free: the removal of a broken ship is deferred.
- **Fix:** `StabColStep(n, saved)` (SH3ColManager.cpp:1135-1144) returns the current node's successor when the saved successor has been unlinked and the current node is still linked, otherwise the saved one. Both outer loops use it in their step expression (:1162, :1237), so it also applies after the `continue`s. Enabled=0 steps with `n->next` as the original. The inner pair loop is unchanged (its listener can only break a or b, and a is handled).
- **Test:** by reading. Not run in the game.
- **Notes:** parent entry: [COL-17](#col-17).

<a id="a2-cpk-05"></a>
### A2-CPK-05: A sound that ran once without a sound device stays silent after the device appears

- **Verdict:** ours: defect of the stage-2 fix GE-06 (Enabled=1 only); confirmed by the audit 2 verification.
- **Cause:** with no device (`!g_bSoundOK`) GE-06 sets `m_b2EC = true` ("created") although `m_pSound` is NULL, so the controller never calls `Create` again. The original retried every frame. `SoundSystemInit` is reference counted and tries `DirectSoundCreate8` again on every later call while `g_bSoundOK` is false, so the device can appear later in the same run.
- **Trigger:** no sound device at the first init, a device at a later `SoundSystemInit`. Every `SoundSourceCtl` that had an Action in between (the menu sounds live for the whole session) was affected. Plausible, not tested.
- **Effect:** those sounds never play; in the original they start to play. No crash.
- **Fix:** Sound/SSource.cpp:719: `STAB_DO(if (m_b2EC && !m_pSound && g_bSoundOK) m_b2EC = false)` at the top of `Action`: one more `Create` when the device has appeared. Without a device there is still no retry every frame (GE-06's purpose). `m_b2EC && !m_pSound` arises only on GE-06's path. Gated by [Stability] Enabled.
- **Test:** by reading. Not run.
- **Notes:** related: [GE-06](#ge-06).

<a id="a2-cpk-06"></a>
### A2-CPK-06: The size check of COL-100 rejected a property-format waypoint block shorter than 24 bytes

- **Verdict:** ours: defect of the stage-2 fix COL-100; confirmed-different by the audit 2 verification (theoretical: no writer produces such a block).
- **Cause:** `BezierWP::Load` ran `STAB_RETV(size < 24, 0)` before the format test. 24 is the size of the old fixed record. A property-format block can be valid from 17 bytes on (8 bytes + `"BezierWP\0"`) for the original, which compares the name and then calls `GetRuntimeClass()->Load`.
- **Trigger:** a property block of 17 to 23 bytes. `CProperty::Store` writes every declared property (Link, Tangent, Speed, WaitTime, Flags, Events), so every block the engine writes is far above 24 bytes. Only a hand-made block is that short, and it would set no property.
- **Effect:** such a waypoint was dropped with the fixes on and loaded by the original. No known file is affected.
- **Fix:** BezierWaypoint/BezierWaypoint.cpp:295: the limit before the name test is 17; the 24-byte limit moved to the old-record path (:300). Gated by [Stability] Enabled.
- **Test:** by reading. Not run.
- **Notes:** related: [COL-100](#col-100).

<a id="a2-mp-09"></a>
### A2-MP-09: The MP-13 diagnostic counted send passes, so it logged on ordinary saves

- **Verdict:** ours: defect of the stage-2 diagnostic of MP-13 (it runs with Enabled=1, not behind the switch); confirmed (nit, arithmetic from the code, not run).
- **Cause:** the diagnostic compared the growth of the send counter with the growth of the queue. `Send` raises its counter once per successful pass, and a message that splits itself (flag 0x800: CSaveDamageMessage at about 22 zones, CSimManNet) is posted once and sent in two or more passes.
- **Trigger:** an ordinary save with such a message.
- **Effect:** the line "MP-13: ... messages written to the .isf" in MPStability.log although nothing foreign went into the `.isf`; it also used up the 200-line limit that the MP-20 and MP-106 lines share. No effect on the game or the save.
- **Fix:** a new counter raised once per message in `Send` (also for a large message), read through GetStat 6; the diagnostic uses it. `m_sendStats` is unchanged (the network monitor shows it). An original MessageNet answers 0, so the line never fires with one. Gated by [Stability] Enabled.
- **Test:** `src/tests/Stability/test_msgnet_save.cpp` (a 0x800 message: two passes, one message).
- **Notes:** related: MP-13 ([GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mp-13)).

<a id="a2-mp-14"></a>
### A2-MP-14: The two readers of MP-20's extended length treated a damaged length differently

- **Verdict:** ours: inconsistency in the stage-2 fix MP-20 (nit, no effect: both readers stayed in bounds); confirmed.
- **Cause:** `CMessenger::Update` dropped the rest of the packet for an extended length below 4 but did not compare it with the packet size; the replay mux accepted 2 and 3 and stopped only when the length passed the chunk.
- **Trigger:** damaged data only. Well-formed packets parse the same in both.
- **Effect:** none known.
- **Fix:** both readers apply both tests (Message.cpp:847, Replay.cpp:268). Gated by [Stability] Enabled; the extended length is read only with the fixes on.
- **Test:** `src/tests/Stability/test_msgnet_save.cpp` (an escape past the packet).
- **Notes:** related: MP-20 ([GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mp-20)); A2-MP-03 (large messages always go on the reliable stream) and A2-MP-04 (held messages go into this save's `.isf` and the running log) are described there and under MP-13. A2-MP-05 (MP-16: ignoring a double id release changes later object ids compared with the original) is unsettled: no double release that a save's replay reproduces is known; it needs a count of such releases in a running game, and no code was changed.

<a id="a3-g1-06"></a>
### A3-G1-06: Career hub writes the month and the year into the day text

- **Verdict:** confirmed, a nit (original 1.4b bug, found by audit 3; verifier: CONFIRMED, cosmetic, at most 0.1 s)
- **Cause:** SH3/Pages/PageCareerMenu.cpp (v1.3 lines 150-159): `if (m_month != g_startMonth) sprintf(m_dayText, "%d", m_month);` and `if (m_year != g_startYear) sprintf(m_dayText, "%d", m_year);`. Both arms print into the day text (a copy-paste slip). The month arm also prints a number although the month text is a name everywhere else.
- **Trigger:** the career hub is set up while its shown month or year differs from the career date.
- **Effect:** cosmetic only. The calendar's day field can hold the month or year number until `Action` rewrites all the texts: on the next frame, or at the first 0.1 s tick of the calendar animation. No memory fault.
- **Fix:** PageCareerMenu.cpp:161-168: with the fixes on, the three texts are filled from `m_day` / `m_month` / `m_year` the way `Action` fills them (the month name only for months 1..12). Gated by [Stability] Enabled; Enabled=0 runs the original two arms only.
- **Test:** code reading (audit 3 verification and the review of the fix round, review.md "sh3.exe pages"). Not run in the game.
- **Notes:** the intended targets of the original two lines are not certain; the fix writes what the next frame would write anyway. Related: SH3A-11 (the same calendar on 29 February).

<a id="a3-g1-14"></a>
### A3-G1-14: Windows screen saver stays switched off after the game leaves through exit(0)

- **Verdict:** confirmed, a nit (original 1.4b bug, found by audit 3; verifier: CONFIRMED, cosmetic, outside the game)
- **Cause:** SH3/Main.cpp WinMain reads the screen-saver setting and switches it off for the whole system (`SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, FALSE, ...)`), and restores it only at its own end. Every exit that does not return through WinMain skips the restore.
- **Trigger:** the game leaving through `exit(0)` (the "no flotilla" exits in CareerUtils.cpp, see V-01 and SH3A-10) or through a crash.
- **Effect:** outside the game: the Windows screen saver stays off until the user logs off or something sets it again (the user profile is not rewritten, so it is not permanent). Nothing in the game.
- **Fix:** Main.cpp:31-42, :212, :336: with the fixes on, the restore is registered once with `atexit` when the screen saver is switched off; the normal end of WinMain restores it as before and clears the flag, so the handler does nothing a second time. Gated by [Stability] Enabled.
- **Test:** code reading; the review of the fix round checked that there is one `atexit` and no double restore. Not run in the game.
- **Notes:** partly fixed: the unhandled-exception filter (Utils/MiniDumper.cpp) is not hooked, so a crash still leaves the screen saver off until logoff. The alternative (not changing the system setting at all and swallowing SC_SCREENSAVE in the window procedure) was not taken.

<a id="a3-g1-19"></a>
### A3-G1-19: Recruit pool list tests the wrong control for "no specialisation"

- **Verdict:** confirmed, no visible effect (original 1.4b bug, found by audit 3; a nit)
- **Cause:** SH3/Pages/PageBarracks.cpp ShowPoolList sets the grade icon `m_95c[i]->m_current` and the specialisation icon `m_9dc[i]->m_current` (-1 for "none"), then tests `m_95c[i]->m_current == -1` to decide whether the specialisation icon is switched off. The sibling functions test `m_9dc[k]->m_current`.
- **Trigger:** every fill of the pool list.
- **Effect:** none seen: a specialisation icon with frame -1 keeps its "shown" state, but the control only draws frames >= 0. Control state only.
- **Fix:** PageBarracks.cpp:1332: with the fixes on the test reads the specialisation icon's own frame (`STAB_SEL(m_9dc[i]->m_current, m_95c[i]->m_current)`). Gated by [Stability] Enabled.
- **Test:** code reading. Not run in the game.
- **Notes:** not checked: whether a shown control with frame -1 takes mouse hits; the fix removes the case.

<a id="a3-g1-30"></a>
### A3-G1-30: A petty officer promoted to officer keeps his "can be promoted" mark

- **Verdict:** confirmed, cosmetic (original 1.4b bug, found by audit 3). Not a pure category A fix: it sits inside the category B switch `[Stability] FixPromotedOfficerPost` of [SH3A-56](GAMEPLAY_FIXES.md#sh3a-56).
- **Cause:** SH3/Pages/PageBarracks.cpp, the promotion drop: the man's record is copied to his new officer slot (`*d = *r`), then the promotion flag `m_d0` is cleared on the vacated record `r` only. The copy keeps the flag. The other two promotion arms clear the promoted man's own flag. Nothing else clears it: `ResetCrewStats` does not touch it and `MarkPromotions` only sets it.
- **Trigger:** promoting a petty officer to officer in the barracks.
- **Effect:** cosmetic: the new officer keeps the "can be promoted" highlight until he is promoted again. A promotion dropped on him is still refused by the experience test.
- **Fix:** PageBarracks.cpp:8318: `d->m_d0 = false` in the block that also corrects his station tag. It is active with `FixPromotedOfficerPost=1` (the default) and [Stability] Enabled; with the switch at 0 the original behaviour stays.
- **Test:** code reading. Not run in the game.
- **Notes:** the verifier called it "A/B borderline (display only)" and proposed this switch because the line is in the same block. No key for the flag was found in the crew section of the save code; whether it is saved was not followed further.

<a id="a3-g1-31"></a>
### A3-G1-31: Crew swaps by drag and drop store the wrong compartment number for the man who comes back

- **Verdict:** confirmed for the value; no visible effect found (original 1.4b bug, found by audit 3; verifier's confidence: medium)
- **Cause:** SH3/Pages/PageBarracks.cpp, the two drag-and-drop swap paths. Crew swap: the man who goes back to the source slot gets `id = dst` (the target's category) instead of the source category. Officer swap: the swapped officer keeps the `id` of the temporary copy, which is the target post's category. `SwapCrew` (the automatic mover) keeps each slot's own category.
- **Trigger:** dropping a man on an occupied slot of another compartment, so the two swap places.
- **Effect:** the record's `id` is saved as "NrComp" in the crew file, so a wrong compartment number is written for that man. The only reader of the value in the exe is `RefreshCrew`, which uses it to detach a killed man's figure for categories 0 / 1 / 2 / 9 / 10: that detach may be skipped. Nothing else was found.
- **Fix:** PageBarracks.cpp:8745 (crew): the man who comes back gets the source category; :8526 (officer): his tag is his new post's category. Gated by [Stability] Enabled. This changes the value of "NrComp" written for that man (to his real compartment), not the file format; a crew file written with the fix loads in the original game and the other way round.
- **Test:** code reading. Not run in the game.
- **Notes:** not followed: Game.cpp's own removal of dead crew figures, and whether external tools read NrComp.

<a id="a3-g2-17"></a>
### A3-G2-17: Days in base of a patrol record are read from the submarine file instead of Patrols.cfg

- **Verdict:** confirmed, but different: the wrong object is confirmed, the claimed visible effect could not be shown (original 1.4b bug, found by audit 3)
- **Cause:** game/gameinfo.cpp ReadPatrolsFile reads "NbDaysInBase" of a patrol section through the ini object of the submarine file (`g_subIni_8`) in the middle of reads from the Patrols.cfg object. The submarine file has no such section, so the member is always 0. A copy slip from LoadCareer.
- **Trigger:** every ReadPatrolsFile.
- **Effect:** latent / cosmetic. The member is written back only by SavePatrolsSection; the code that decides the stay in port reads the ini key itself, not the member. At most a 0 is written back for the last patrol on the career-test (debug) path of the campaign page; whether a normal-play path does so was not traced.
- **Fix:** game/gameinfo.cpp:3198-3200: with the fixes on the key is read from Patrols.cfg like its neighbours. Same key, no format change: the value that is in the file is kept instead of 0. Gated by [Stability] Enabled.
- **Test:** code reading. Not run in the game.
- **Notes:** formally category B if the written value ever changed a later port stay; no such path was found.

<a id="a3-g2-19"></a>
### A3-G2-19: A profile without Patrols.cfg keeps the previous profile's patrol record in memory

- **Verdict:** confirmed, latent (original 1.4b bug, found by audit 3; a nit; verifier's confidence: medium)
- **Cause:** game/gameinfo.cpp ReInitPatrolsFile, the "no Patrols.cfg" branch: `ResetCareerRecord(career, m_curPatrol); m_curPatrol = 0;`, the same statement as ReInitCareerFile's branch. The patrol record is not reset, and the index used is still the previous profile's patrol count.
- **Trigger:** the career-list scan at start-up (and the new-career and change-player pages) reading a profile folder that has no Patrols.cfg, i.e. a player without a finished patrol.
- **Effect:** a stale patrol record of the profile read before stays in memory for that slot. No reader was found that uses it while the patrol count is 0. A side effect of the original statement (it also clears the medal globals) is part of [A3-G2-18](GAMEPLAY_FIXES.md#a3-g2-18).
- **Fix:** game/gameinfo.cpp:2820-2823: with the fixes on, a named-profile call also resets patrol record 0 (`ResetPatrol(career, 0)`), which is the state after a program start for a first-patrol career. The original statement is kept. Gated by [Stability] Enabled.
- **Test:** code reading; the review of the fix round checked the callers. Not run in the game.
- **Notes:** deliberately not applied to the in-career call (`player == 0`, a running career whose Patrols.cfg is missing): it could not be shown that record 0 holds nothing the following code still needs, so that path is the original.

<a id="v-01"></a>
### V-01: At sea when the last flotilla's period ends, the game quits to the desktop without a message

- **Verdict:** confirmed (original 1.4b bug), found during the verification of audit 3 (not in the audit reports). Code path read by the lead; not run. Category A: exit to the desktop, the patrol is lost.
- **Cause:** the career date is updated every 10 seconds at sea (`game/gameinfo.cpp` -> `UpdateCareerDate` -> `UpdateCareerAfterDays`, SH3/Pages/CareerUtils.cpp). When no flotilla is available at the date, `UpdateCareerAfterDays` calls `exit(0)` without a message. Two ways in: (1) the date is past the selected flotilla's end, the list is cleared and no other flotilla is found; (2) on day 31 of the last month `UpdateCareerDate` accepts the day (`<=`) while the list builder drops the flotilla (`<`). [SH3A-10](GAMEPLAY_FIXES.md#sh3a-10)'s fix (FixLateWarQuit) guards only "Start patrol" and the patrol end.
- **Trigger:** a career patrol whose date reaches the end of the last flotilla. Stock Flotilla.cfg: 1 July 1945 for a boat of flotilla 909 (way 1). GWX: 31 May 1945 for every boat (way 2). The other callers of `UpdateCareerAfterDays` (career load, port days) reach the same exit in port. Not settled: whether the simulation time really passes these dates in a running patrol (nothing in the sources ends a patrol at the war's end; it needs a run).
- **Effect:** the game closes without a word; everything since the last save is lost.
- **Fix:** under `[Stability] Enabled`: `UpdateCareerAfterDays` (CareerUtils.cpp:1269-1281), when the list is empty, makes the flotilla selected before (or, if that is no known id, the one that ends last) the only list entry and returns; `exit(0)` remains only with `Enabled=0` or without any flotilla data. `UpdateCareerDate` (:1315-1318) does not clear the list when no flotilla is available at the date: no transfer, no message, the boat keeps its flotilla and base. The patrol end then closes the career through the existing "war over" test (date on or after 8 May 1945: true for both data sets).
- **Test:** by reading (fix log fixes_game.md; the review lists it under "checked and found correct"). Not run. PLAYTEST.md section 5: a long career to the war's end at sea.
- **Notes:** with mod data whose last flotilla ends before 8 May 1945 the career goes on with the ended flotilla (the original left the game there). The second exit of the function (after the "No more flotillas available" box) is no longer reachable with the fixes on and was left. Related: [SH3A-10](GAMEPLAY_FIXES.md#sh3a-10), [SH3B-21](#sh3b-21), A3-G1-09 (FixFlotillaLastDay shares the helper `StabFlotillaAt`).

## Reconstruction corrections (7)

These are not bugs of the original game. They are places where our source reconstruction did something else than the original 1.4b binaries; the third audit (docs/stability/audit3/, the DLL comparisons and verification.md) found them by comparing our code with the original images, and the original behaviour was restored. They have no switch (the one exception is noted in its entry) and do not depend on `[Stability] Enabled`, unless an entry says otherwise. Each entry says what the original does, what our reconstruction did, what a player could have seen, and how the correction was verified.

| ID | Module | Title | Effect |
|---|---|---|---|
| [A3-KES-03](#a3-kes-03) | Sound.act | Sound playlists never advanced past their first track (end-of-sound test) | seagulls, harbour ship sirens and the gramophone played one track and stopped (expected at the game's 64-bit x87 precision; not confirmed by a run) |
| [A3-KES-01](#a3-kes-01) | Sound.act | Playlist tracks: the "decode the first buffer now" flag was taken from the track number | none with stock data; with two or more gramophone tracks (GWX ships 29) every track but the first started about 1 s early |
| [A3-COL-01](#a3-col-01) | SH3Collisions.act | Grounding damage: parts that break off were pushed in a random direction | after grounding damage the break-off impulse came from leftover stack values (non-deterministic, NaN possible, also sent to multiplayer peers) |
| [A3-SIM-01](#a3-sim-01) | SH3Sim.act | Multiplayer: torpedo tube messages carried "yes/no" instead of the tube number | other players saw tubes 3 to 6 of a firing boat act as tube 2 (wrong door, wrong launch point and direction for the first moments) |
| [A3-COL-02](#a3-col-02) | SH3Collisions.act | Cargo explosions: Zones.cfg's force multipliers were read although the original never reads them | with stock data magazine explosions had twice the force (2.8 times the radius) and fuel explosions half the force of 1.4b |
| [A3-COL-08](#a3-col-08) | SH3Collisions.act | ApplyDamage passed an uninitialised pointer on one path | none today (the argument is not read for this damage type); latent |
| [V-02](#v-02) | SH3Collisions.act | Zone damage: the returned excess was "not a number" for an invalid sum where the original returns 0 | none for finite numbers; NaN input only (latent) |

<a id="a3-kes-03"></a>
### A3-KES-03: Sound playlists never advanced past their first track (end-of-sound test)

- **Verdict:** ours: reconstruction error (present since the reconstruction, also in v1.3's Sound.act). Audit 3 verdict: CONFIRMED-DIFFERENT, "much worse than reported"; code difference checked by the lead on both disassemblies. Ranked first of the findings to act on.
- **What the original does:** `SoundSourceCtl::IsEnded` (Sound.act 0x10008170) calls GetPlayPos and GetPlaySize, stores both results as 32-bit floats (`fstp dword [esp+4]`, `fstp dword [esp+8]`) and compares the stored bit patterns (`cmp ecx,edx / sete al`). At the end of a sound both functions return the same quotient (bytes / bytes per second), so the two stored floats are equal and the result is true.
- **What our reconstruction did:** `float pos = ...; float size = ...; return pos == size;` compiled (no /Op) to a compare of the rounded position with the length still unrounded on the x87 stack. That is true only when the length in seconds is exactly representable as a float.
- **Effect:** the game sets 64-bit x87 precision at the top of every frame (`SH3/Main.cpp` DoFrame, `_controlfp(_PC_64, _MCW_PC)`, the same in the original sh3.exe; verification.md section 2). At that precision IsEnded stayed false at the end of almost every sound: of the 211 stock .wav files 5 have a float-exact length, and none of the 12 playlist files (Seagull_0..6, ShipSiren_01..05). `CPlaylist::Update` then never reaches PlayNext: a playlist plays its first track and never advances (seagulls: one cry; harbour ship sirens: one; gramophone: no next track, no repeat). The NaN / +0 against -0 difference the audit report named is real too but irrelevant.
- **Fix:** Sound/SSource.cpp:498-507: both results go to `float` locals whose bytes are copied to `unsigned int` with `memcpy` and compared (no pointer aliasing). The result is the original's at every precision. Not gated by `[Stability] Enabled`: it restores the original behaviour.
- **How it was verified:** the original and our old function disassembled by the sub-reader and again by the lead (0x1000818c-ab against 0x10008088-9b), plus the original GetPlayPos tail. After the fix the changed TU was compiled alone and the object code read: `fstp dword [esp+4]` after GetPlayPos, `fstp dword [esp+8]` after GetPlaySize, `mov / mov / xor eax,eax / cmp / sete al`, the original's sequence (67 bytes). The fix-round review re-read it against the original image. Not run in the game: the audible symptom was derived from the arithmetic, the precision in force inside the call was not measured. A listening test (seagulls in a harbour, a gramophone folder with two tracks) is still open.
- **Notes:** callers of IsEnded: only `CPlaylist::Update` and `CPlaylist::Message` case 5 (no call outside Sound/ in the sources of the 27 images). The earlier checks judged the compare by its form, not by the rounding of its operands; the spot-check of 13 more float-compare rows in the Kernel / EnvSim / Sound report found no second case. See also [A3-KES-01](#a3-kes-01).

<a id="a3-kes-01"></a>
### A3-KES-01: Playlist tracks: the "decode the first buffer now" flag was taken from the track number

- **Verdict:** ours: reconstruction error. Audit 3 verdict: CONFIRMED-DIFFERENT (the code difference is real; the report's description of the effect was wrong in mechanism and overstated). The store was confirmed by the lead in the original; the effect and the data survey are one sub-reader's.
- **What the original does:** `CPlaylist::PrepareSound` (Sound.act 0x10001ae0) stores its second argument at sound +0x2b0 (`mov eax,[esp+0x18]` / `mov [esi+0x2b0],eax`). The three callers pass 1 (thread preload and immediate preload) or 0 (preload mode 2, "update"). The value is the CSSource constructor's prefill flag. It matters only for files longer than 16 s (shorter files are always prefilled): a long track that is not prefilled starts on a cleared 2-second buffer, which gives about 1 s of silence before the track.
- **What our reconstruction did:** `void CPlaylist::PrepareSound(int i, int)` with `s->m_n2B0 = i;`: the track index was stored, and the second argument was documented as unread.
- **Effect:** none with stock data: the 19 stock playlists (seagulls, harbour ship sirens) use files under 16 s, and the stock Gramophone folder holds one file (track 0, mode 2: flag 0 on both sides). With two or more tracks in the Gramophone folder (the usual way players add music; GWX ships 28 .ogg files plus the mp3) every track but the first started without the original's roughly 1 s silent lead-in, and its first 2 s were decoded inside Prepare on the main thread. A mod playlist with preload mode 0 or 1 and a first file longer than 16 s would have had a 1 s lead-in the original does not have (none in stock or GWX data). The audio content is the same.
- **Fix:** Sound/Playlist.cpp:54 `PrepareSound(int i, int prefill)`, :80 `s->m_n2B0 = prefill;`; the comments in Playlist.h:128 and Playlist.cpp:533, re/docs/sound.md and docs/dll-rebuild/P11.md corrected. Not gated.
- **How it was verified:** the original's store and the three callers' pushes were read in the disassembly (0x10001bf7, 0x10001c07; 0x10001e5a, 0x100024b2, 0x100025bf); all .dsd / .dat / .sim / .zon / .cam / .val files under the stock and GWX data were scanned for PreloadMode. After the fix the TU was compiled alone and the store read in the object code (`mov edx,[esp+0x18]` / `mov [esi+0x2b0],edx`); the review re-read it against the original. Not run. The "1 s silent lead-in" is derived from the original's Restart and constructor disassembly; `Rewind` 0x10004730 and `Clear` were not disassembled.
- **Notes:** barely audible. The header's old parameter name "threaded" was misleading: it is the prefill flag. Related: [A3-KES-03](#a3-kes-03), KRN-41 (with the fixes on, preload mode 1 takes the immediate path, still with 1).

<a id="a3-col-01"></a>
### A3-COL-01: Grounding damage: parts that break off were pushed in a random direction

- **Verdict:** ours: reconstruction error (in v1.3 too). Audit 3 verdict: CONFIRMED; the stores were confirmed by the lead in the original.
- **What the original does:** `SH3CollisionEffects::OnImpact` (SH3Collisions.act 0x10009eb0) copies the terrain hit's normal into the ray-hit record's direction field `m_vDir` (h+0x24..0x2c). `ZoneDamage` reads that field: the debris impulse is normal * 100 * the ammunition's EF value. The sibling OnCollision zeroes `m_vDir`. Nothing on the path reads `m_vNormal`.
- **What our reconstruction did:** `h.m_vNormal[i] = hit->m_vNormal[i];` (h+0x18). `m_vDir` was never written, so `ZoneDamage` read three uninitialised stack values.
- **Effect:** after damage from running aground, a damaged zone's effect object got a garbage direction. `DamageEffects::Action` passes it to `Sink` as part of the break-off impulse and puts it into the network message, so multiplayer peers got the same garbage. Mostly small values; finite garbage is capped at length 6000; a NaN passes the cap and reaches the debris rigid body. Different from run to run.
- **Fix:** SH3Collisions/SH3CollisionEffects.cpp:325-327: `h.m_vDir[0..2] = hit->m_vNormal[0..2];`. `m_vNormal` stays unset as in the original. Not gated.
- **How it was verified:** both functions disassembled (original stores to esp+0x38 / 0x3c / 0x40, ours to esp+0x2c / 0x30 / 0x34 in the same frame); the reader traced in the original's ZoneDamage (0x10002bd0, `fmul [ebx+0x24]` ...). After the fix the TU was compiled alone: the stores go to `[esp+0x38]`, `[esp+0x3c]`, `[esp+0x40]`. The review re-read it against the original (0x10009f05-21). Not run in the game.
- **Notes:** visible only as the direction in which debris flies after a grounding.

<a id="a3-sim-01"></a>
### A3-SIM-01: Multiplayer: torpedo tube messages carried "yes/no" instead of the tube number

- **Verdict:** ours: reconstruction error (identical at v1.3). Audit 3 verdict: CONFIRMED; the original's stores confirmed by the lead.
- **What the original does:** `CSimSubTorpedoNet::SendNetMessage` (SH3Sim.act 0x1002b770) stores the low byte of the tube index in the message (+0x38) for the three tube messages: 0x978 (door opens / closes), 0x979 (launch starts), 0x97A (torpedo leaves the boat). The receiver on the other machines uses the byte as an index into the tube array.
- **What our reconstruction did:** `x->m_b38 = (bool)(char)p1;`: the index was converted to a bool, so 0 stayed 0 and every other tube became 1.
- **Effect:** multiplayer only, on the machines that mirror the firing boat, for tube index 2 and above (tubes 3 to 6). The mirror opened or closed the outer door of tube 2, loaded and launched a torpedo from tube 2 (a stern shot left the bow on the mirror), and the real tube stayed loaded there. The torpedo's own position messages then corrected its track, and hits are decided by the firing machine, so the outcome of a shot was not changed. The wrong tube states on a mirror stayed until the next full state transfer (a joining machine or a save; nothing sends it periodically). The firing player's own game and single player were not affected. Our build as host sent the wrong byte to original clients as well.
- **Fix:** SH3Sim/SubTorpedoSys.cpp:1034, 1039, 1055: `*(char *)&x->m_b38 = (char)p1;` (the form KGun.cpp already uses). Not gated.
- **How it was verified:** the three stores read in the original (`mov al,[esp+0x10]` / `mov [esi+0x38],al`) and in our old build (`setne cl`); wire format and receiver read on both sides. After the fix the TU was compiled alone: three plain byte stores (the remaining `setne` is the real bool `m_b39`, as in the original). The review re-read it against the original. Not run in a multiplayer session.
- **Notes:** the review added the missing bound in the third receiver ([A3-REV-05](#a3-rev-05)). A tube index kept in a `bool` member is undefined in C++ and may be normalised by a newer compiler: the member becomes a `signed char` in stage 3 (A3-REV-09, docs/modernization/STAGE3_PLAN.md).

<a id="a3-col-02"></a>
### A3-COL-02: Cargo explosions: Zones.cfg's force multipliers were read although the original never reads them

- **Verdict:** ours: reconstruction error (in v1.3 too). Audit 3 verdict: CONFIRMED-DIFFERENT (the code difference as reported; the effect with stock data is the opposite of the report's headline, which had GWX data only). Checked by the lead: format string, pushed argument, the cargo table and both Zones.cfg files.
- **What the original does:** `CZonesPropsData`'s loader (SH3Collisions.act 0x100115c0) builds the key for each cargo type with `sprintf(buf, "%sForceMultiplyer", ...)` but passes the float factor (widened to double) where the cargo name belongs. The low half of the doubles 2.0 and 1.0 is 0, so `%s` gets a null pointer and the C runtime prints "(null)": the key is `(null)ForceMultiplyer` for all three cargo types. No Zones.cfg has that key, so the built-in factors always stay: Ammo 2.0, Fuel 1.0, Custom 1.0. In effect the original never reads `AmmoForceMultiplyer`, `FuelForceMultiplyer` or `CustomForceMultiplyer`.
- **What our reconstruction did:** it formatted the key with the cargo name and so honoured the file's values: stock Zones.cfg has Ammo 4.0 and Fuel 0.5, GWX 1.5 and 0.5 (neither has a Custom key).
- **Effect:** the explosion force of a cargo zone scales with the factor and its radius with factor^1.5 (the exponent is the sub-reader's derivation, not re-derived by the lead). Against 1.4b: stock data, ammunition x2.0 force and x2.83 radius, fuel x0.5 and x0.35; GWX data, ammunition x0.75 and x0.65, fuel x0.5 and x0.35. Stock zone types: 18 with ammunition cargo, 9 fuel, 4 custom.
- **Fix:** SH3Collisions/SH3ZonesProps.cpp:477-489. Without the switch the key that is read is the literal `"(null)ForceMultiplyer"` with the current factor as the default: the original's result for every file, without its undefined `sprintf`. Not gated by `[Stability] Enabled`. Honouring the file is a gameplay change and is offered as the category B switch `[Stability] FixZonesForceMultiplier`, default 0 (the shipped game and GWX were balanced against 2 / 1 / 1, and stock and GWX disagree on the direction); its player-facing entry is [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#a3-col-02).
- **How it was verified:** both disassemblies (original `fld dword [eax+esi+0x14] / fstp qword [esp] / push "%sForceMultiplyer"`, ours `lea ecx,[eax+esi+4] / push ecx`); the table bytes at 0x10020150; both Zones.cfg files read (stock lines 2698 / 2700, GWX 3007 / 3009; no `(null)` key). The string "(null)" is in the original msvcr71.dll; that the runtime prints it for a null `%s` was not run. The review re-read the fix against the original (0x10011ca9-bd). Not run in the game.
- **Notes:** `SaveConfig` writes the factors in memory under the real key names; nothing in any image sends its message (the zones editor's), so it was left unchanged. docs/mechanics/sh3collisions.md:72 still described the key as honoured when the fix log was written (not re-checked here).

<a id="a3-col-08"></a>
### A3-COL-08: ApplyDamage passed an uninitialised pointer on one path

- **Verdict:** ours: reconstruction error, latent. Audit 3 verdict: CONFIRMED (one sub-reader).
- **What the original does:** `ApplyDamage` (SH3Collisions.act 0x10003d60) zeroes the local `zones` before its branches (`xor ebp,ebp` ... `mov [esp+0x68],ebp`) and passes it to HitDamage as the second argument.
- **What our reconstruction did:** `CZonesCtrl *zones;` without a value. On the path where the hit already names its zone the variable was never written, and the stack slot's old content (the incoming hit pointer) was passed.
- **Effect:** none found: HitDamage reads that argument only for damage type 3, and ApplyDamage passes type 1. A wrong pointer would be used as soon as that changed.
- **Fix:** SH3Collisions/ColisionableObject.cpp:933 `CZonesCtrl *zones = 0;`. Not gated (it is the original's behaviour).
- **How it was verified:** both disassemblies read by the sub-reader; the review re-read the original (0x10003d6a). Not run.
- **Notes:** none.

<a id="v-02"></a>
### V-02: Zone damage: the returned excess was "not a number" for an invalid sum where the original returns 0

- **Verdict:** ours: reconstruction error, NaN only. Found during the verification of audit 3 (an addendum to A3-COL-07, not in the audit report); one sub-reader.
- **What the original does:** `CZoneState::SetDamage` (SH3Collisions.act 0x10007120), queued path: `rest = (l + damage > 1) ? l + damage - 1 : 0` (`fcom 1.0 / test ah,0x41 / jne` to the 0.0 load). A NaN sum gives 0.
- **What our reconstruction did:** `if (l + damage <= 1.0f) rest = 0.0f; else rest = l + damage - 1.0f;`: a NaN sum took the else arm and NaN was returned.
- **Effect:** none for finite input. With a NaN damage value the excess passed on to the caller was NaN instead of 0.
- **Fix:** SH3Collisions/DamageEffects.cpp:1029-1032: the test is written in the original's sense. Not gated.
- **How it was verified:** both disassemblies read (the spot-check of the "codegen-only" rows of the collisions report found it: the one miss among 17 rows); the review re-read the original (0x10007255-6c, NaN included). Not run.
- **Notes:** same class as the NaN-only compare forms of A3-COL-07, which were left (table "Confirmed but not restored" below). `CSinkSweep::Message` 0x10001ad0 has a confirmed NaN-only difference of the same kind, also left.

### Differences confirmed but not restored

| ID | Difference | Why left / status |
|---|---|---|
| A3-COL-03 | SH3Collisions: the "no explosion effect" log line prints the effect text instead of the key, and uses one buffer instead of three | cosmetic (log text only); no action suggested |
| A3-COL-04 | `CZonesCtrl::FindNearest`: the box-distance sum is added in another order | last bit only |
| A3-COL-05 | `CSinkingEffects::Action`: association of two terms (the report's "low not rounded" half is not a difference) | last bit only |
| A3-COL-06 | `SH3ColManager::Action`: grouping in the second inlined UpdateCenter | 1 ulp, transient |
| A3-COL-07 | compare forms that differ only for NaN (5 of 6 disassembled); `CSinkSweep::Message` 0x10001ad0 is one of them | NaN only; none for finite input. The one further instance found, `CZoneState::SetDamage`, was restored ([V-02](#v-02)) |
| A3-COL-09 | `CTerrainCollider::Collide`: another (unread) pointer passed as SphereObjectHit's point; a sum of squares in another order (the compiler reorders the source's order) | the pointer: not observable. The sum of squares, the ellipsoid's inverse square root and the static-object push's rounding **restored 2026-11-30** ([FLOAT_RESTORE.md](FLOAT_RESTORE.md) section 3); the rest of its precision difference is left (see "Collisions precision exceptions") |
| A3-KES-04 | Kernel `sObject::RecCloneSubHierarchy` sums the child translation in another order | last bit only |
| A3-KES-05 | Kernel `sCamera::LowRender` sums the mirror determinant in another order | last bit only |
| A3-KES-06 | precision-only differences in EnvSim | 1 ulp at the game's 64-bit precision; accepted. `SEnvMgr::RandomWeather`'s year flip **restored 2026-11-29** ([FLOAT_RESTORE.md](FLOAT_RESTORE.md)) |
| A3-KES-07 | compare forms that differ only for NaN (Kernel / EnvSim / Sound) | NaN only |
| A3-DLL-01 | SH3Sound `SonarCtl::Action` compares the rounded m_fDot, the original the unrounded value | **restored 2026-11-29** ([FLOAT_RESTORE.md](FLOAT_RESTORE.md)): the beam tests on the unrounded value again |
| A3-DLL-02 | Particles `ParticleGenerator::BeforeRender`, rotated camera-facing quads: another x87 spill pattern (the report measured 61 of 300 results differing at 64-bit; not re-measured) | render only, last bit |
| A3-DLL-03 | LipsSync `LipsSync::Action` reads the queue head after Play(), the original before | latent, no behaviour difference today |
| A3-DLL-04 | the question which x87 precision the game logic runs at | settled by the lead (verification.md section 2): 64-bit, set at the top of every frame. The documents' claim "exact at the game's 24-bit precision" was corrected to "1-ulp differences, live at the game's 64-bit precision; accepted" (docs/dll-rebuild/); no code change |
| SH3Sim precision rows | seven precision-only rows of the SH3Sim table (`unit_Airplane::vf35` can in theory take another branch at an exact float tie) | 1 ulp; accepted. `unit_Airplane::vf35` (the branch at the tie included) **restored 2026-11-30** ([FLOAT_RESTORE.md](FLOAT_RESTORE.md) section 2: 4000 random states and 3000 constructed ties, 0 different at the three precisions) |
| Collisions precision exceptions | eight functions (Constrain, Push, ImpulseOnSurface, ImpulseBetween, CollidePair, RayCollide, CTerrainCollider::Collide, SweptSphere) differ by up to 1 ulp above 24-bit precision | known before the audit; live at 64-bit, accepted. Not run at 64-bit by the collisions sub-reader (section 2 of verification.md is the lead's measurement). **SweptSphere, CollidePair, ImpulseBetween and ImpulseOnSurface restored 2026-11-30** (0 different at the three precisions, [FLOAT_RESTORE.md](FLOAT_RESTORE.md) section 2); CTerrainCollider::Collide reduced (26.8 % -> 12.6 % of the cases, section 3); Constrain, Push and RayCollide left: no cheap exact form (section 3) |
| KNOWN-1, KNOWN-2 | Kernel `sCamera::LoadModelViewMatrix` texgen translation sum order; `sTransform3DController::Action` calls ActionComposeOriginal | known before the audit, confirmed; left |
| V-04 | Kernel `ActionComposeOriginal` spills partial sums to doubles: not strictly bit-identical at 64-bit (rare 1 ulp) | found during verification; accepted with the other 1-ulp rows |
| V-05 | SH3Sim table row `CSimSubTorpedoNet::SerializeState` 0x1002bae0 says "see notes" and the report has no note | UNSETTLED: nobody read that function against the original |
| SH3Controllers fitted rounding points | BirdCtrl::UpdateFlock, BumpMap::Action, SearchLightEffect::AfterRender | not re-checked in the verification |

## Found or moved to category B during this review

These need an ini switch, so they are documented in [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#krn-70), section
"Moved to category B by the cause review", and not fixed as part of the category A work:

* **KRN-70 (new):** a successful graphics device reset (alt-tab back into full screen) makes sh3.exe quit.
  WinMain quits when `CGame::Idle()` returns 2, and 2 is `ResetDevice`'s success value. Found while reviewing
  [KRN-01](#krn-01); the KRN-01 fix (checking the vertex buffer creation and locks after a reset) is a
  prerequisite for fixing KRN-70.
* **Moved from A:** SIM-207, SH3A-31, SH3A-47 and K-Controllers (whole entries), and the gameplay parts of
  COL-75, COL-77, COL-78 and COL-96 (their category A parts stay in this document).

## Not fixed: not a bug, unreachable, or moved to category B

<a id="col-24"></a>
### COL-24: CZonesCtrl(list = 0, flag = true) leaves m_pMesh uninitialised (suspicious)

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** CZonesCtrl::CZonesCtrl (SH3ZonesCtrl.cpp:553-577) sets `m_pMesh = &m_Mesh` only when `list` is non-null or `!flag`; CreateInstance(0, id0, id1 != 0) leaves it as heap garbage, used by GetZoneCount/Message/Load.
- **Trigger:** no caller found with list == 0 and id1 != 0: the class is created only through its CreateInstance with an object's list (model load, Debris.cpp:158 via sRuntimeClass with a list) or cloned (copy constructor).
- **Notes:** harmless hardening; lowest priority.

<a id="col-57"></a>
### COL-57: InteriorEffectsManager::PlayRandom out-of-bounds writes for large counts

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** PlayRandom (InteriorEffectsManager.cpp:68-100): (1) `if (left > 30) m_pCategories[i].m_nToPlay = 30;` with i == m_nCategories writes one element past the category array (NULL + 8 with no categories) and does not limit `left`; (2) then `for (j = 0; j < left; j++) p = &idx[RandomInt(30 - j)]` takes negative indices for j >= 30 and `*p = idx[30 - j - 1]` reads/writes before the 30-entry stack array; (3) `idx[j] = j` for j < m_nObjects overflows idx[30] when a category lists more than 30 objects.
- **Trigger:** no caller: PlayRandom is virtual slot 16 of the manager, but nothing in the reconstructed tree (sh3.exe and the DLLs) calls it, and m_nTotalToPlay ("TotalToPlay") is read nowhere. Only a third-party plugin calling slot 16 could reach it.
- **Notes:** the source comment (:64-66) already documents the stray store as original.

<a id="col-67"></a>
### COL-67: AnimationControl Message 3 frees animations but leaves their cloned controllers linked

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** AnimationControl::Message case 3 (anim/Anim.cpp:320-335) does `while (m_pAnims) delete m_pAnims;`, and ~Animation (:375) only does `while (m_pNodes) delete m_pNodes;`: the AnimNode objects go, but the key controllers Play cloned and linked into the sub-objects' and geometries' controller lists (:105-134) stay linked and running. A later Play builds and links a second set; ExtAnimCtl keeps `m_pAnim` (ExtAnim.cpp:95) and steps it in Update (`m_pAnimCtl->Step(m_pAnim, ...)`), i.e. a freed Animation.
- **Trigger:** nothing sends message 3 to an AnimationControl in the reconstructed tree (sh3.exe and the DLLs; see GAMEPLAY_FIXES: the Message(3) calls found go to sub and sound objects). Only a third-party plugin could.
- **Notes:** reclassified from B. The FindAnim order bug mentioned in the GAMEPLAY note is COL-54.

<a id="mis-19"></a>
### MIS-19: Tonnage objective saves its target as the current tonnage

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** CObjTonnage::Save (MissionObjects.cpp:229-230) writes `if (m_nCurTonnage) SetPrivateProfileInt(sec, "CurrentTonnage", m_nTonnage, 0);`, i.e. the target instead of the progress; the CTrigTonnage copy constructor (MissionObjects.cpp:972) sets `m_nCurTonnage = o->m_nTonnage`.
- **Trigger:** none in sh3.exe. CMission::Save is reached only through Serialize, whose only sh3.exe caller is the quick-mission generator, and it writes fresh objectives with m_nCurTonnage == 0, so the faulty line never runs. The CMission/CTrigTonnage copy constructors are not imported by sh3.exe (GAMEPLAY_FIXES.md MIS-19). In-mission saves keep the original mission file plus separate state. Only the mission editor or tools using SimData.dll are affected.
- **Notes:** correct as a defect; no game effect. Low priority.

<a id="mis-22"></a>
### MIS-22: CMisUnitsConfig::Reset deletes the radio list without clearing the pointer

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** CMisUnitsConfig::Reset (MisUnits.cpp:128-129) does `if (m_pRadio) delete m_pRadio;` and leaves m_pRadio set. A second Reset without an Init in between would delete it again.
- **Trigger:** none today: both scene loaders (game/scene.cpp:664-679 and :832-847) call `m_units->Reset(); ... m_units->Init(seed);` in straight-line code, and Init always replaces m_pRadio (MisUnits.cpp:536); the destructor's Reset (:479) then frees the current list once. The constructor sets m_pRadio = 0 (:469). Only an exception or a future early return between Reset and Init would reach the double free.
- **Notes:** Reset deletes only when `g_pSim && g_pSim->m_pMission`; if the mission were gone first at teardown the list would leak (not observed).

<a id="mis-36"></a>
### MIS-36: Latent: side-change dates record the end date twice, never the start date

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** CDefaultSideList::Load (Sides.cpp:166-172): the second block tests `m_dates[j] == e->m_nStartDate` but pushes `e->m_nEndDate`, so start dates are never recorded in m_dates.
- **Trigger:** m_dates (SideChangedDate) is consulted only by CMission::UpdateSides(date, false); both callers (MissionEngine.cpp:562/577) pass force = true, so the list is never read in 1.4b.
- **Notes:** keep for correctness; no runtime effect.

<a id="mis-37"></a>
### MIS-37: Editor-side SimData copies and saves (not used by sh3.exe in normal play)

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** CMission::CMission(CMission*) (Mission.cpp:732) does not call Clear(), leaving m_n08 (MissionDataType) uninitialised and m_editorParams uncopied, and pushes a null pointer for an objective/trigger/event of an unlisted type id; CEvent::CEvent(CEvent*) (MissionObjects.cpp:1398-1410) writes `m_triggers[j] = ...` into an empty vector without push_back (size stays 0; beyond 64 entries it overflows the initial buffer); CTrigObjective's copy ctor (:920) drops m_nObjState; CSea::Save / CLand::Save (Platforms.cpp:206-215) loop over `m_loadouts.size()` but index `m_airGroups[i]`; CWaypointList::DeleteWaypoint (:763-781) erases without deleting the CWaypoint and may leave m_nCurWaypoint past the end; AddWaypoint (:1361) accepts a negative index (insert(-1) memmoves before the buffer).
- **Trigger:** none in sh3.exe: it does not import the CMission copy constructor (no `??0CMission@@QAE@PAV0@@Z` in sh3.exe), has no CSimData::Serialize caller, and its AddWaypoint calls use `m_waypoints.m_size` (MisFight.cpp). Mission editor / tools only.
- **Notes:** mixed classes (uninitialised, bounds, leak); listed under the main one. Lowest priority for the game.

<a id="mis-52"></a>
### MIS-52: PlayAnimIntr: skipping a non-interruptible queue head breaks the list (use after free / double free, leak)

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** SMActionInst::PlayAnimIntr (SMActionInst.cpp:173-178): `while (m_pQueue) { if (head->m_bInterruptible) delete m_pQueue; else m_pQueue = m_pQueue->next; }`. Advancing the head does not update the new head's `pprev` (still `&skipped->next`), so deleting it unlinks through `skipped->next` and m_pQueue keeps pointing at the freed node; the loop then reads it again (use after free, possible double free). Skipped nodes are orphaned (leaked).
- **Trigger:** needs a non-interruptible queued animation. Every caller passes interruptible = true (PlayAnimAction, PlayAnimIntr, WaitForAnim's re-queue), and no other module calls slot 13, so it cannot happen today.
- **Notes:** relevant only if a community patch adds non-interruptible PlayAnim.

<a id="mis-53"></a>
### MIS-53: WaitUntilElapsed is registered as an action, uses wall-clock time and gets stuck when GetTickCount wraps

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** AnimActions.cpp:211 registers "WaitUntilElapsed" with EActionType 1 (an execution action), so its true/false result is ignored and it can never gate a transition. SMActionInst::WaitUntilElapsed (SMActionInst.cpp:312-323) uses `GetTickCount() * 0.001f` (real time, float); after the 49.7-day wrap `now - m_fWaitStart` is negative and the timer never re-arms.
- **Trigger:** no stock graph uses WaitUntilElapsed (scan of all stock graphs and GAMEPLAY_FIXES.md MIS-53). Even when used, its only effect is on its own timer field.
- **Notes:** nothing to do for stock play.

<a id="mis-54"></a>
### MIS-54: CArgsParser::IsString calls strcmp on a NULL parameter

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** CArgsParser::IsString (StateMachine.cpp:592-595): `return s ? !strcmp(GetStringParam(index), s) : false;` while GetStringParam returns NULL for an index outside 1..m_nParams.
- **Trigger:** none: no reconstructed module calls it, and no shipped binary imports `IsString@CArgsParser` (only StateMachine.dll contains the name, as its export).
- **Notes:** none.

<a id="mis-55"></a>
### MIS-55: After a CActionRegister scope ends, its names stay in the registry and block re-registration

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** CActionRegister::~CActionRegister (StateMachine.cpp:629-644) DeleteMe()s its actions and NULLs their entries but does not erase their names (unlike UnRegisterAction/UnRegisterActions); a later RegisterAction of the same name hits the stale name and refuses (and deletes) the new action.
- **Trigger:** only if a plugin that registers actions is unloaded and loaded again in one process. Kernel.dll and the plugins do not import FreeLibrary; sh3.exe's only FreeLibrary is the voice DLL (VoiceCmd.cpp:96). So .act plugins stay loaded for the whole run and the scope destructors run only at exit.
- **Notes:** none.

<a id="mp-08"></a>
### MP-08: CPageModeA::Abort does not Reset: the `.rep` stays open and the recorder stays the messenger's transport

- **Verdict:** unreachable (dead code / no caller) with stock menus; code confirmed
- **Cause:** Pages.h CPageModeA::Abort case 1 only does `SetC(0)`; CPageModeB/C::Abort call Reset() (detach the messenger, release recorder/reader/writers). The reader (Master::m_pWriter) keeps `<name>.rep` open and stays source A of the recorder, which stays the messenger's transport.
- **Trigger:** leaving a replay (PageGame.cpp:167 `Command(0, 0)`). Replays are only reachable through page 0x1b000000 (PageReplay), which no stock menu opens (GAMEPLAY_FIXES MP-07).
- **Notes:** lower priority; only matters if the replay page is ever exposed.

<a id="mp-11"></a>
### MP-11: CReplayReader::GetChunkTime returns the chunk's offset for both outputs

- **Verdict:** not a bug (latent; no effect in 1.4b)
- **Cause:** Replay.cpp:405-407 `*a = m_pChunk->m_Data.m_fStart; *b = m_pChunk->m_Data.m_fStart;`; the second is very likely meant to be m_fEnd (the time). In SP the writers' time and offset are always equal: both advance together in Advance, Open resets both, and CPageModeC::Load/CPageModeB::Run set both to the same t. Only MP readers get a separate time (Master::Action sets it from the client).
- **Trigger:** none in SP; MP saves do not exist (page C is SP only).
- **Notes:** keep as a code-quality fix only.

<a id="mp-12"></a>
### MP-12: The player count read from the `.nop` file is not bounded (and the fopen is unchecked)

- **Verdict:** unreachable (dead code / no caller) with stock menus; code confirmed
- **Cause:** PageModes.cpp:174-194: `FILE *f = fopen(name, "rb"); if (fread(&n, 4, 1, f) != 1)` - no null test, and n is used as read: n < 0 skips the copy loop and is stored in `info->m_nPlayers`; a large n copies `.p%d` files until one is missing (then fails). Only n == 0 is mapped to 1.
- **Trigger:** playing a network replay (Command 0x65, PageReplay), which no stock menu reaches (GAMEPLAY_FIXES MP-07).
- **Notes:** low priority.

<a id="mp-27"></a>
### MP-27: Detect reports 0 as the contact speed for every target that is not a submarine

- **Verdict:** not a bug (no reader found; dead data as far as the sources show)
- **Cause:** Sensors.cpp:485-489 `float speed = 0.0f; if (targetSub) { ... speed = GetSpeedKnots(...); }` is passed as the 6th UpdateContact argument (:794-799). Per GAMEPLAY_FIXES MP-27, that argument lands in ContactSample +0x38 (named m_fRange), and the only readers found are for the own contact.
- **Trigger:** every sensor contact of a ship or aircraft.
- **Notes:** keep as documentation only.

<a id="gc-15"></a>
### GC-15: EnvDate::JulianDay changes the FPU control word on every call

- **Verdict:** not a bug (intended or harmless; a fix would change numerics, see GAMEPLAY_FIXES GC-15)
- **Cause:** EnvSim/SEnvMgr.cpp:976-978 `_clearfp(); _controlfp(0, 0x300); _controlfp(0, 0x30000);` = round to nearest, 64-bit x87 precision for the calling thread (the main thread), after the date part has been computed in the current precision. sh3.exe itself sets _PC_64 at start-up (Main.cpp:153); D3D, created without FPU_PRESERVE, sets 24-bit on device creation/reset. So from the first sky update on the game runs at 64-bit precision until D3D lowers it again.
- **Trigger:** every sun/moon/star update.
- **Notes:** the class "float" is chosen for the precision side effect; there is no defect to fix in 1.4b.

<a id="sim-17"></a>
### SIM-17: cmdr_AIUnit::Init links m_List into s_p45988 without unlinking

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** `m_List.Link(&s_p45988)` (AIUnit.cpp:122) has no Remove first, but Init is only called from CSimController::Action while `!m_bStarted` (Sim.cpp:196-211). Every Init in the hierarchy returns 0 or 1 after the link (cmdr_AIFight :270, cmdr_AIShip :416, AIHumanSub, AICostalDefense): 0 sets m_bStarted (no second Init), 1 deletes the commander and ~sAutoList removes the node (Kernel.h:317). The copy constructor leaves m_List unlinked (SSimAutoList() : sAutoList(0)), so a clone's first Init is safe too.
- **Trigger:** none found.
- **Notes:** the "if (!unit)" branch in Init handles a clone whose link is already set, not a re-Init.

<a id="sim-103"></a>
### SIM-103: wpn_SubTorpedoSys::vf27 bounds are off by one (and m_p8 may be null)

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** `if (side > 2) return 11;` lets side 2 index m_Pairs[2] (one past `STorpPair m_Pairs[2]`, SubTorpedoSys.cpp:77), and `else if (k <= n)` lets k == n write `f[n] = 0`, or read/write through a null m_p8 when n == 0 (SubTorpedoSys.cpp:495-518). The code defect is real.
- **Trigger:** none. The only external caller is sh3.exe CPageTorpedo::Action, `m_848->Update(-1, -1)` (SH3/Pages/PageTorpedo.cpp:993, slot +0x6C = vf27), which takes the side < 0 loop over sides 0 and 1 and, for each, the k < 0 loop `for (j = 0; j < n; j++) if (f[j] != 0) vf27(side, j)`: always in bounds, and with n == 0 the null m_p8 is never read. No SH3Sim code calls vf27 with other arguments.
- **Notes:** the audit's "the exe's stop transfer call with side 2 / k == count" does not exist; sh3.exe only passes (-1, -1).

<a id="sim-111"></a>
### SIM-111: amun_Torpedo::Init clamps the speed index to m_nSpeeds instead of m_nSpeeds - 1

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** `m_nC8 = m_nC8 < 0 ? 0 : (m_nC8 > m_nSpeeds ? m_nSpeeds : m_nC8);` (SH3Sim/Torpedo.cpp:383) allows index m_nSpeeds, one past the "Speeds" block. The clamp is wrong, but m_nC8 never reaches m_nSpeeds: it has no data property (Torpedo.cpp:115-125 lists none at +0xC8), the constructor sets 0, the copy constructor copies it, and the only writer is sh3.exe CTDC::SetTorpRunSpeed (Mission/MisTDC.cpp:705-718), which stores `idx` from FindSpeedIndex (0..n-1 or 0, MisTDC.cpp:387-399) after clamping it to `torp->m_nSpeeds - 1` for every tube's torpedo. Init removes torpedoes with m_nSpeeds <= 0 before the index.
- **Trigger:** none in the game.
- **Notes:** the audit's "torpedo type with fewer speed entries than the UI offers" is handled by SetTorpRunSpeed's clamp.

<a id="sim-118"></a>
### SIM-118: a searchlight aims through a raw pointer into a recyclable contact record

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** wpn_Searchlight keeps `m_n134 = &CAIPoint::m_f74` (SimLightSweep, Searchlight.cpp:145-152; set at AIFight.cpp:854). A dropped point goes to the free list m_pEC and can be reused by NewPoint. But cmdr_AIShip::Update runs vf30 (detection, recycling; sets m_bDD) and then vf31 and vf33 in the same call (AIShip.cpp:474-477); vf33 (AIFight.cpp:690-855) re-aims every light from the live list or SimLightSweep(l, 0) whenever m_bDD is set. ReleaseUnits/ClearPoints also clear the aim. No light Update runs between the recycle and the re-aim.
- **Trigger:** none found (agrees with GAMEPLAY_FIXES.md).
- **Notes:** vf31 can take a point from another commander's free list, but that commander re-aimed its lights in its own Update before the point was freed.

<a id="sim-207"></a>
### SIM-207: CMsgList::Insert decrements m_count twice: message nodes leak and survive a reload

- **Verdict:** should be B
- **Cause:** `if (++m_count > 20) { RemoveAt(m_count - 1); m_count--; }` (game/gameinfo.cpp:2153-2156) while RemoveAt already decrements: after the first overflow the list holds one node more than m_count, and the gap grows by one per two further overflows. RemoveAll (`for (i = m_count - 1; i >= 0; i--) RemoveAt(i)`, :2229) and ~CMsgList free only m_count nodes. The hidden tail nodes are never shown or timed out (GetActive stops at m_count), but Insert's same-id scan walks them and merges a new message with a hidden node (`delete rec; return;`).
- **Trigger:** stock: any message category that ever holds more than 20 queued messages; then later messages whose id matches a hidden node are swallowed for the rest of the session, and after a load (ResetMessages -> RemoveAll) the hidden nodes survive.
- **Notes:** the audit already calls it "leak / wrong behaviour"; the behaviour part is what makes it B.

<a id="sim-219"></a>
### SIM-219: The cloned torpedo controller is not counted but is uncounted

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** CGameInfoTorpedo::Init (game/GameInfoSensor.cpp:40-55) does `m_1fea68++; m_1fea6c++`, the copy constructor (:58-64) copies `m_counted` and counts nothing, and the destructor (:213-227) always does `m_1fea68--` and `m_1fea6c--` when m_counted is set. A clone would therefore be uncounted twice.
- **Trigger:** none in stock play. The controller is created only by sRuntimeClass::Create at launch (sh3commands SubCmd.cpp:656/720) and by the network constructor, both through Init; no data file names the class, so the copy constructor runs only if an object that already carries the controller is cloned (agrees with GAMEPLAY_FIXES.md).
- **Notes:** none.

<a id="ui-18"></a>
### UI-18: CListModelCtl::Action tests `!list && !m_model` instead of `||`

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** Menu/ListModelCtl.cpp:64 `if (!list && !m_model) return;`, so with only one of them NULL the code goes on to `m_model->GetVersion()` or `list->Clear()`.
- **Trigger:** none in sh3.exe. All five creators (PageComLobby:366-368, PageNetClassament:221-223, PageNetLobby:294-296, PageNetResults:261-263, PageNetSession:898-900) create the controller only inside `if (list)` and with a freshly `new`ed model. The controller lives in the list's controller chain, so target cannot go NULL while it runs.
- **Notes:** the audit's "created before its model, or detached from it" does not occur. The row-pointer lifetime point it mentions belongs to GB-06/GB-16.

<a id="ui-31"></a>
### UI-31: MenuMaterials copy constructor leaves an entry uninitialised when the source entry is NULL

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** MenuMaterials(const MenuMaterials&) (menubase/menubase.cpp:54-66) does `m_mats = new MenuMaterial*[m_count]` (not zeroed), then `if (src.m_mats[i]) m_mats[i] = new sMaterial(...); if (m_mats[i]) m_mats[i]->refcount++;`. For a NULL source slot this tests and increments heap garbage.
- **Trigger:** only the MenuItem copy ctor (menubase.cpp:745) uses it, through CloneItem. CloneItem is called only from MenuItem::CopyTo (407-416) and from the copy ctor's child loop (758). Nothing in the reconstructed sh3.exe calls CopyTo, and CGame::CloneItem returns 0.
- **Notes:** harmless and cheap to fix. No player-visible effect.

<a id="sh3b-40"></a>
### SH3B-40: A modal message box swallows WM_QUIT: closing the window while a prompt is open leaves the process running

- **Verdict:** not a bug
- **Cause:** the modal loop of `CPageMessage::Action` (PageMessage.cpp:129-141) does ignore `DoFrame()`'s false return (WM_QUIT). But WM_QUIT is only posted from WM_DESTROY (Main.cpp:116), and the window is only destroyed in MainWndProc's WM_CLOSE when `g_pGame->CanClose()` is true; CanClose (Game.cpp:754-761) returns false and sets `m_done = true` when the (only) message box `g_pExitPrompt_r3` is running (`g_pMessageBox` is the same object, PagesC_ext.h:95). So Alt+F4 or the close button during a prompt closes the prompt (as Escape would) and the window stays open; no WM_QUIT reaches the modal loop.
- **Trigger:** none found. A system shutdown sends WM_QUERYENDSESSION/WM_ENDSESSION (DefWindowProc), not WM_QUIT.
- **Notes:** the audit entry missed CGame::CanClose.

<a id="sh3b-43"></a>
### SH3B-43: CPageGame::Refresh calls ClosePage through m_108 without a NULL test

- **Verdict:** unreachable (dead code / no caller) in practice
- **Cause:** `((MenuCmd*)m_108)->ClosePage()` (PageGame.cpp:151) reads `this->m_page` (sh3commands/InOutCmd/MenuCmd.cpp:41-47); `m_108` is 0 from the constructor (line 35) until ResetAlpha sets it to `g_pGame->m_panel ? Query(0x736dc21a) : 0` (line 576). Draw (597) tests it; Refresh does not.
- **Trigger:** `m_panel` is created at game start (Game.cpp:251) and only cleared at shutdown (355), and SH3Commands always answers that query; Refresh of the game page before its first ResetAlpha did not show up in any traced path (it would crash every start). Only an odd teardown order could reach it.
- **Notes:** cheap guard; keep it in the fix list as defence in depth.

<a id="gd-03"></a>
### GD-03: CFollowPath::Action dereferences its target before the NULL test

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** `CFollowPath::Action` (FollowPath.cpp:205-213, 0x10005ed0): `sObject *obj = target; if (!m_bInit) { Initialize(); if (!obj->geometry) obj->geometry = new AxisRenderGeom; ... } if (!obj || !m_nWPClassID) return;` - the `!obj` test comes after `obj->geometry` (and Initialize also walks `target`).
- **Trigger:** a FollowPath whose Action runs before Assign. The only code creator (EventCamera.cpp:411-418) assigns before Action; the target FollowPath is assigned before its Action (FollowPath.cpp:134); stock data contains no FollowPath controllers (no "FollowPath" string in data/), and loader-created ones are assigned by the loader.
- **Notes:** cheap guard; keep it as defence in depth.

<a id="gd-22"></a>
### GD-22: ubi.com lobby: session names are cut to 15 characters on arrival but looked up with the full name

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** `GetSessionNew` (Multiplayer/GameService/Source/GSLobbyMsgs.cpp:55-58) reads the name with `GetText(0, name, 0x21)` and stores it with `SetName(name)` -> `CopyName(m_Name /*0x10*/)` (GSItem.cpp:30-33), so 16-32 character names are truncated; OnSessionRemoved/PlayerNew/PlayerRemoved/MasterChanged/SessionLocked/SessionInfo (GameLobbyRemote.cpp:219-330) look sessions up with the full name and never match.
- **Trigger:** the ubi.com remote lobby only. That service is gone and our GameServiceSDK stub never delivers lobby messages; LAN multiplayer uses another path (GAMEPLAY_FIXES).
- **Notes:** confirmed in code, kept only for completeness.

<a id="gd-23"></a>
### GD-23: GameLobbyRemote::OnMessage stops the link from inside the link's own message callback

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** on a message error `GameLobbyRemote::OnMessage` (GameLobbyRemote.cpp:424-429, 0x10039ca0) calls `OnDisconnect(&m_Link); m_Link.Disconnect(); m_Link.Stop();` from inside m_Link's Process loop, which continues with its socket and buffers after the callback returns.
- **Trigger:** a malformed message from the ubi.com lobby server; the service is gone and the stub never delivers lobby messages.
- **Notes:** none.

<a id="sh3a-31"></a>
### SH3A-31: Media keys 0xB0 / 0xB1 land in the mouse-look slots of keys[]

- **Verdict:** should be B
- **Cause:** `MainWndProc` (0x00401830) stores every WM_KEYDOWN/WM_SYSKEYDOWN as `g_GameInput.SetKey(wParam, 1.0f)`. `keys[0xb0]` / `keys[0xb1]` are the synthetic mouse-look deltas written by `CGameInput::Update` (input.cpp:213-214) only while the mouse is captured, but 0xB0 / 0xB1 are also VK_MEDIA_NEXT_TRACK / VK_MEDIA_PREV_TRACK, which Windows delivers as WM_KEYDOWN before generating WM_APPCOMMAND.
- **Trigger:** pressing Next Track / Previous Track on a keyboard with media keys while the mouse is not captured. The reader is now established: stock Commands_en.cfg binds 0xb0 to To_right / To_right_fast / To_right_slow (Cmd83-85) and Strafe_right (Cmd98-99), and 0xb1 to To_down (Cmd89-91) and Strafe_down (Cmd102-103), contexts 1,2,3,5,6,9 (camera / periscope / binoculars / free camera).
- **Notes:** the audit said "not established which code reads them uncaptured": the command bindings above do.

<a id="sh3a-47"></a>
### SH3A-47: Barracks pool list views index m_614[32] and the pool arrays past their ends

- **Verdict:** should be B (UI only, and it shows in normal play)
- **Cause:** `m_614[32]` (+0x614) is followed by `m_694[32]` (+0x694). `PoolPageUp` (0x00426e20) and the others index `m_614[m_1330[0] + i]` with i up to 20 (PoolPageUp's 12..20 loop), so with a scroll origin above 11 the indices 32..40 address `m_694[0..8]` (valid MenuStatBmpArray pointers) and change their state / frame / position. `UpdateSlider` (0x00417210) reads `g_CrewPools[sel].e[m_1330[list] + b + k]` with b = 32 / 62, past pool list A/B, into the next pool's records (read only).
- **Trigger:** more than ~23 officer candidates in the pool and scrolling down/up (officers returned to the pool, long careers). Normal play, uncommon.
- **Notes:** none.

<a id="ge-02"></a>
### GE-02: a 3D sound dereferences SMicrophone::primary when only secondary microphones are left

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** `SoundSourceCtl::Action` (SOUND 0x100084d0): `if (best && best->m_bSecondary && best->target && SMicrophone::primary->target)` without testing `primary`, which `~SMicrophone` sets to 0 when the primary dies; secondaries are never promoted.
- **Trigger:** the only microphones are SHSound's two "Receiver" controllers (SHSound.cpp:234/238): the camera receiver is created first (primary), the interior receiver second (secondary). Both live on SHSound member objects; at teardown `m_Listener2` (secondary) is destroyed before `m_Listener` (primary, declared first), and no SoundSource Action runs during the destructor. No stock data creates other receivers (no "Receiver" in stock .sim/.dat/.cam). So a live secondary without a primary never occurs.
- **Notes:** keep as a hardening item for camera mods that create receivers.

<a id="ge-09"></a>
### GE-09: an airplane's siren never stops when the airplane has no damage controller

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** `SdAirplane::Message(0x177C9549)` (SH3SOUND 0x10001240) starts the siren as a loop and sets `m_fSirenTime = 10`; the countdown and stop in `Action` (0x100013e0) sit inside `if (m_pDamage && m_nState < 3)`. `m_pDamage` is `FindSubObjectByID(0, 0x393F8A7E, 2)` = AIAIRPLANE_CLASSID, the airplane's AI controller.
- **Trigger:** the message is sent only by that AI controller (AIAirplane.cpp:164/179), so whenever the siren starts m_pDamage exists. Only the Ju 87 has a "Siren" sound in stock. A mod would need a siren sound and a plane whose AI is not found at depth 2 but still sends the message.
- **Notes:** confirms the GAMEPLAY_FIXES review (moved to A; the case cannot occur).

<a id="ge-14"></a>
### GE-14: scene-start (dt == 0) re-creation does not free the previous controllers (unsettled)

- **Verdict:** not a bug
- **Cause:** `SHSound::Action` (0x10008170) creates a SonarCtl on the player, `m_pMusic` and `m_pBlur` on `dt == 0`; `SdAmbient::Action` (0x10002330) creates its 7 loops on `!m_bFlag || dt == 0`. They would leak/double if dt == 0 reached the same live instance twice.
- **Trigger:** checked all dt == 0 sources: the main loop clamps dt to (0, 1/6] (Main.cpp:168, `dt <= 0` -> 1/60), time-stopped frames use 0.001; `m_sound->Action(0)` and `m_sim->Action(0)` run once per scene load (PageGame::LoadGame 0x44ccc0, PageMuseum), and the scene teardown sends `m_sound->Message(1)` (Game.cpp:486), which deletes m_pMusic / m_pBlur first. SonarCtl and SdAmbient live on scene objects that are rebuilt per load. No second dt == 0 per scene was found.
- **Notes:** resolves the entry's open point; reopen only if a path that calls Action(0) twice per scene is found (e.g. a restart path that skips Message(1)).

<a id="ge-19"></a>
### GE-19: utl::IntersectBBwithBB uses B's local centre in place of A's world centre (latent)

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** `utl::IntersectBBwithBB` (UTILS 0x10004850): `kD = cB - c` with `cB = trB(c)` and `c` = B's local centre, where the separating-axis test needs `cB - trA(centre of bbA)`; trA.t and bbA's centre are never used.
- **Trigger:** no caller in any reconstructed module; among the vanilla binaries only Utils.dll itself contains the name (export), no importer.
- **Notes:** none.

<a id="ge-23"></a>
### GE-23: SetColorMask enables alpha writes for mask bit 2 (blue)

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** `sCamera::SetColorMask` (KERNEL 0x10012270): `if (mask & 3) d3d |= 8;` (alpha) should be `mask & 1`; bit 1 is blue (`mask & 2 -> 4`).
- **Trigger:** callers pass only 0, 1 and 0xF (Sun.cpp:73/81, SunHalo.cpp:141/158, WaterObject.cpp:604/625) and restore `ColorMask` (OTLENG_dx.CPP:3195); for these masks `& 3` and `& 1` give the same result.
- **Notes:** none.

<a id="ge-26"></a>
### GE-26: CDrawing's constructor leaves the render offset uninitialised (latent)

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** `CDrawing::CDrawing` (DRAWLIB 0x100010a0) sets only `m_pLayers = NULL`; `m_fOffsetX/Y` stay as malloc left them until SetOffset; `Render(sCamera *)` (0x10001180) uses them.
- **Trigger:** the only user (Menu/NavMap.cpp) renders layers directly with offset 0 and never calls Render(cam) or SetOffset.
- **Notes:** none.

<a id="krn-11"></a>
### KRN-11: sBiCubicEvaluator::ComputeMeshNormals iterates without an iteration cap

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** Kernel/Math.cpp sBiCubicEvaluator::ComputeMeshNormals (0x1000c050): the relaxation `do { maxd = 0; ... if (!(maxd > d)) maxd = d; } while (maxd > tol2);` has no iteration limit, so a mesh whose normals oscillate instead of converging never leaves the loop. A NaN only ends the loop if it is the last vertex's d (a later finite d replaces it). The same function also trusts the face indices (`nv` = max index + 1) and caps adjacency at 16 faces per vertex silently.
- **Trigger:** none found. It is an exported static (Kernel.h:1969) with no caller in our source tree, and a grep -a over the whole stock install finds the name only in Kernel.dll itself (no importer among the .exe/.dll/.act files). Only a third-party plugin importing it could reach it.
- **Notes:** the audit missed that there is no caller; keep it in the list only as hardening of an export.

<a id="krn-31"></a>
### KRN-31: CDatRead::ReadString writes dst[-1] at the end of the stream

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** Utils/DatStream.cpp CDatRead::ReadString (0x10001090): on entry with `m_pCur == m_pData + m_nSize`, the first test breaks out with `i == 0` and the tail `dst[i - 1] = 0;` writes dst[-1]. Also: the loop `do { ... dst[i] = *m_pCur; i++; } while (i <= max);` stores up to dst[max] (max + 1 bytes) and then `dst[max] = 0`, so a caller passing its buffer size as `max` gets an off-by-one write, and at the end of a non-empty stream the last character is overwritten by the terminator.
- **Trigger:** none. The only way in is IDatRead from the exported factory `CDatRead::NewDatStream`, and a grep -a over every stock .exe/.dll/.act finds that name only in Utils.dll itself; no source module calls it.
- **Notes:** the audit noted "no caller found"; confirmed also for the plugins and exes.

<a id="krn-33"></a>
### KRN-33: CObjectLibrary::Remove uses `delete`, while Add and the destructor use DeleteMe

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** Utils/ObjectLibrary.cpp Remove (0x10006040): `delete it->second; m_map.erase(it);` destroys the sRefTarget regardless of its refcount, while ~CObjectLibrary uses `it->second->DeleteMe()`. A holder of a raw pointer (e.g. CReportCamera::m_pFlags, ReportCamera.cpp:75-86) would dangle.
- **Trigger:** none: the library is reached only through GetLibrary (importers: sh3.exe, testapp.exe, CameraBehavior.act); our sources call only Get (gameinfo.cpp:5122, PageGame.cpp:253, ReportCamera.cpp) and Add (scene.cpp LoadObjectLibrary); IObjectLibrary::Remove is never called.
- **Notes:** none.

<a id="krn-34"></a>
### KRN-34: TimeCompr: listeners notified while iterating the std::list; negative SetCompr index

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** Utils/TimeCompr.cpp vf11 (0x10006930) iterates `m_listeners` and calls `OnTimeStop()/OnTimeResume()`; a listener that called vf13 (`m_listeners.remove`) from inside the callback would invalidate the iterator. SetCompr/GetCompr test only `index < NUM_COMPR`, so a negative index writes before `m_aCompr`.
- **Trigger:** none in the game: the only listener is CGame (Game.cpp:297 vf12, removed in ~CGame, Game.cpp:339, not from a callback); the only SetCompr caller is CGameSim::LoadTimeCompression (scene.cpp:1481) with i = 0..14. GetTimeComprManager is imported by sh3.exe only (grep -a over the plugins finds it only in Utils.dll).
- **Notes:** keep as hardening only.

<a id="krn-47"></a>
### KRN-47: SdSpeechCtl copies the 0x104-byte voice path into a 0x100 field

- **Verdict:** not a bug (the overflow is confined to the object's own padding and has no effect)
- **Cause:** SH3Sound/SdSpeechCtl.cpp Action (0x100062d0): `strcpy(m_szBaseFolder /*0x100 at +0x48*/, GetVoiceShortPath() /*s_szVoicePath[0x104]*/)`. A 256-259 character string writes at most 4 bytes past the field: +0x148 `m_bInit` (immediately set to true by the next statement) and the padding +0x149..+0x14B; `m_nCur` at +0x14C is never reached (0x48 + 0x104 = 0x14C).
- **Trigger:** a [Speech] path in data/cfg/Localization.cfg of 256-259 characters.
- **Notes:** the audit's "corruption" claim is overstated; keep only as tidy-up.

<a id="krn-55"></a>
### KRN-55: CDrawingObject destructor does not free its children

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** DrawLib/DrawingObjects.cpp ~CDrawingObject (0x100026b0) frees only `m_pName`; children linked with AddChild (0x10001c30) into `m_pChildren` stay allocated (~CDrawingLayer deletes only its top-level list).
- **Trigger:** none: no source module calls CDrawingObject::AddChild (all AddChild hits are sObject's), and a grep -a over the stock .exe/.dll/.act finds the decorated name only in DrawLib.dll. Without children there is nothing to leak.
- **Notes:** low priority.

<a id="k-dataformat7"></a>
### K-DataFormat7: WriteSurface / UploadSurface: DataFormat 7 uses uninitialised colours

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** Kernel/TEXMGR_dx.CPP WriteSurface (0x1001b6f0): the source switch has cases 0, 4, 5, 1 only; for fmt 7 (UploadSurface maps it to D3DFMT_A32B32G32R32F, 16 bytes) `r, g, b, a` stay uninitialised and `src` is not advanced, and the destination switch then stores those values; UploadSurface tries WriteSurface first, so the float path never uploads the data.
- **Trigger:** a texture created with DataFormat 7. No source module creates one (`(DataFormat)7` does not occur); a plugin could only pass it as a number (not greppable), none is known.
- **Notes:** K5.

<a id="k-hashclean"></a>
### K-HashClean: sHashTable::Clean (key mode 0) stores through the entry's ID[1]

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** Kernel/Runtime.cpp sHashTable::Clean (0x10018ee0): `((sRuntimeInstance *)table[i]->ID[1])->bindings = 0;` for every entry. Only mode 2/3 entries hold the instance pointer in ID[1] (Add, 0x10018f30); mode 0 leaves ID[1] = 0 (NULL write) and mode 1 stores `id[1]` (an ID word) there, so Clean writes to an arbitrary address.
- **Trigger:** none: the only sHashTable is Runtime.cpp:21 `static sHashTable bindhash(10, 3)` (mode 3); the class is not used by any other module (the name occurs only in Kernel.dll in the stock install).
- **Notes:** K7.

<a id="k-hashfind"></a>
### K-HashFind: sHashTable::Find (modes 0-2) calls FindByID on a null bucket head

- **Verdict:** unreachable (dead code / no caller)
- **Cause:** Kernel/Runtime.cpp sHashTable::Find (0x10018fe0): `e = table[HashFunc(*id)]; case 0: return e->FindByID(...)` with e possibly NULL; it works only because sAutoList::FindByID (Sweep) tests `this`. Mode 3, the only one used, walks with `for (; e; ...)`.
- **Trigger:** none (see K-HashClean: only a mode-3 table exists).
- **Notes:** K7. Not a bug in effect; listed for completeness.

<a id="k-copyoverlap"></a>
### K-copyoverlap: copyoverlap is a forward `rep movsb`

- **Verdict:** not a bug
- **Cause:** Kernel/Math.cpp copyoverlap (exported): a forward byte copy, so with `dst > src` overlapping, the first `dst - src` bytes repeat over the destination. Its only caller, sObject::Load (Load.cpp:636) `copyoverlap(geometry->materials + geometry->numMaterials, geometry->materials, (n - geometry->numMaterials) * 4)`, relies on exactly that: it fills the material slots beyond those given in the chunk by repeating the given materials cyclically. A memmove would copy the uninitialised tail of the fresh `new sMaterial *[n]` block for `n > 2 * numMaterials` and the following `materials[i]->refcount++` would crash.
- **Trigger:** every object whose geometry has more material indices than the chunk lists materials.
- **Notes:** K7 listed it as a bug; it is the caller's intended behaviour. Correction to GROUNDWORK.md table 1.

<a id="k-controllers"></a>
### K-Controllers: missing interpolation cases, NaN from equal values, wrong sub-controller, `y + w`

- **Verdict:** should be B (no crash; the NaN case is harmless in effect)
- **Cause:** Kernel/Kernel.cpp: (1) sFloatController/sVectorController::ComputeValue have no case for interpolation modes 1 (step) and 3: the target is not written and the function returns true (Bezier with 2 keys falls back to linear). (2) sFloatArrayController::Reset (0x10005ab0, Kernel.cpp:843): when all selected values are equal, `scale = (hi - lo) / 65534 = 0`, `inv = 1 / 0 = +inf`, `(v - mid) * inv` = 0 * inf = NaN, stored as a short. (3) sTransform3DController::Action sets `self` on the second sub-controller when there is one, else on the first. (4) OTLENG_dx.CPP SetSwapTarget/SetSwapSource: `SetRect(&rect, x, y, w + x, y + w)`: the bottom uses w instead of h.
- **Trigger:** (1) tracks exported with step/mode-3 interpolation; (2) a float-array animation (vertex/UV) whose selected values are all equal in the reset frame; (3) Transform3D controllers with two sub-controllers; (4) SetSwapTarget/SetSwapSource with a source/target type that uses the rect (no caller in our sources; SH3Collisions imports both, Placeholder1.cpp, no call seen).
- **Notes:** K1, K4. Only (2) is an undefined-value case and it has no effect; the rest are behaviour bugs: not category A.
