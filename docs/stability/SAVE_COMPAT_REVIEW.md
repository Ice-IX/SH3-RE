# Stage 2 save compatibility review

Date: 2026-11-27. Base: tag `v1.3` against the SH3-Premodernization working tree (all stage-2 fixes, each gated by
`communitypatches.ini [Stability] Enabled`, default 1). Read-only review: no build, no game run.

What was reviewed:

* the 264 hunks that `python re\archive\tools\savefmt_review.py` lists (save/load functions, ini Get/Set/SaveFile, fread/fwrite,
  stream operators), each read in `git diff v1.3` and in the current file, with its STABILITY_FIXES.md entry;
* whole-file diffs of the save writers and readers the script does not see by name: FileManager/IniFile.cpp (the ini writer
  every save uses), Stability/StabFile.h, Multiplayer/PageModes.cpp and Replay.cpp (`.sav .rsf .psc .isf`),
  game/gameinfo.cpp (crew, career, patrol files, CMsgList side files, DeleteFiles, the CGameInfo stream), Menu/MapTools.cpp
  (`.map`), Mission/Logging.cpp (logbook), PageSaveInGame / PageLoadCareer / PageLoadInMission / CareerUtils / PageCampaign,
  MessageNet (the message log that an in-mission save is), the InstantSave/SerializeState code (Mission, EnvSim, SH3Sim,
  SH3Collisions, PageTorpedo), SimData mission load/save, and the CommunityPatches changes (H.sie state, GROUNDWORK.md 2.5);
* one compiled object, `build/nat2/dlls/multiplayer/obj/PageModes.obj` (objdump), to settle an evaluation-order question
  (MP-04 below).

Criteria. A fix changes save compatibility when (a) a save written by the fixed build (fixes on) would be read differently
or not at all by the original 1.4b game, or (b) a save written by the original, or by GWX's patched game including H.sie's
state in crew record 1 (GROUNDWORK.md 2.5), is loaded differently by the fixed build in a case where the original did not
fault. "Faulting" here means a crash, a hang (endless loop), an out-of-bounds or uninitialised memory access, a use after
free, or a forced process exit. Silent data loss without such a fault counts as non-faulting. A fix that only refuses or
repairs data that would have faulted is "changes only a faulting case". Writing the same bytes through a temporary file and
a rename is "no format change" when the final names, contents and set of files are the same.

Format of the ini writer: `CIniFile::SaveFileAs` (IniFile.cpp:87-166) still writes `\n[name]`, `;comment`, `key=value`
with newlines as `|`, sections and entries in list order; SetPrivateProfileInt/Float/Double and the number formatting have
no diff. Only the copy into the stack buffers changed (StabCopy cuts where the original strcpy overflowed) and the target is
now `<file>.tmp` replaced by MoveFileExA (StabFile.h:37-46).

## Resolution (2026-11-27, after the review)

* **SH3A-46 / SH3A-13 fixed:** the load-time Grad clamp skips crew record 1 (gameinfo.cpp:943), so H.sie's BdU tonnage
  loads and saves as in the original. Record 1 now behaves exactly as in the original for this field.
* **The long-path refusals fixed:** `CIniFile::SaveFileAs` (IniFile.cpp:92-99) has room for the `.tmp` suffix and
  writes in place, as the original did, when the temporary name would not fit MAX_PATH; names of 256+ characters, which
  overflowed the original's buffer, are still refused. MP-04's save set (PageModes.cpp:482) uses the `.tmp` files only
  when the longest temporary name fits MAX_PATH, else writes in place as the original did.
* **The MP-04 call order fixed:** the writer is reopened first, then the set is committed, as separate statements
  (PageModes.cpp:524-526), no longer through an unsequenced `&`.
* **Kept (user decision, 2026-11-27)** (behaviour changes on saves, not format changes): MP-06 (a save set without `.isf`
  is refused instead of loading a broken mission), MP-07 (a set without `.rsf` now loads), SIM-206 (a stray career
  folder no longer replaces a real career's name), MP-18 (unsure: load chunks no longer dropped at 10000 queued
  messages). See the rows below.
* **The leftovers of an interrupted save fixed:** StabCleanSaveLeftovers (Stability/StabFile.h) runs before a save
  folder is listed (GetSavedFilesPerPatrol, ScanSaves): a `.bak` without its file is put back, other `.bak` / `.tmp`
  files with a save extension are removed; the crew-file list requires the `.cfg` ending.

## Rows that are not "no format change" / "changes only a faulting case"

**SH3A-46 / SH3A-13 (changes save compatibility, GWX/H.sie saves, both directions).** `CGameInfo::LoadCrewFile`
(game/gameinfo.cpp:943) now clamps `Grad` of every `[CREW_MEMBER_n]` to 0..8, including record 1. H.sie keeps
`bduLastTonnage` (the tonnage at the last BdU patrol-report reply) in record 1's Grad (+0x48, CommunityPatchState.h:149).
Old save in the new game: `[CREW_MEMBER_1] Grad=<tonnage>` of a GWX `Crew_Career_<n>.cfg` or `crew_config_<save>.cfg`
loads as 8 (a negative value as 0). Our own H.sie code reads it there (CPHsieRadio.cpp:85 -> CPHsieRadioCalc.cpp:34-41,
`delta = ton - last` and the category of `last`), so the first BdU patrol-report answer after a load is chosen from a wrong
delta/category. With Stiebler's BdU improvement on, `last` is stored as 0 and is not affected. New save in the old game:
SaveCrewFile writes the clamped value back (`Grad=8`), so GWX's game loading a save our build re-saved also gets 8. The
officer/rating branch (`m_grade >= 6`, gameinfo.cpp:968) is the same before and after the clamp, and Type, HealthStatus,
Rank, Renown, Patrols and Name (H.sie's other fields) are not clamped. `LoadCrewConfig` (gameinfo.cpp:4710) has the same
clamp but reads the game's crew templates (`data\cfg\crew_config_*.cfg`, SetCrewConfig gameinfo.cpp:4526), not saves.
Vanilla 1.4b saves are not affected (the game writes Grad 0..8 only). A fix would exempt record 1 when H.sie's
savegame store is active, or clamp at the table reads (barracks, SetupSlot) instead of at load.

**MP-06 (changes save compatibility, old save set without `.isf` in the new game).** `CPageModeB::Start`
(Multiplayer/PageModes.cpp:291) refuses the load when `<name>.isf` cannot be opened. The original started the load, failed
in Run at the `.isf` open and then ran the mission in master mode 3 with a dead reader as clock (units inactive, nothing
recorded, every later save fails; no crash, STABILITY_FIXES.md MP-06). Such a set comes from an original save that failed
after the `.sav` step with no older `.isf` of that name, or from a partial hand copy. Complete sets load as before.

**MP-07 (changes save compatibility, old save set without `.rsf` in the new game).** PageModes.cpp:299 fails the load
only when ConvertFile returns 2 (a read/write error during the copy, Replay.cpp:893-895); return 1 (`.rsf` missing,
`replay.tmp` not creatable, or a failed fclose, Replay.cpp:866-881) is ignored. The original refused to load a set without
`.rsf`; the new build loads it, and `replay.tmp` keeps its previous content. Nothing reads `.rsf` (writer B's source is never
attached, MP-07), and both builds always write `.rsf`, so only hand-copied sets are concerned.

**SIM-206 (changes save compatibility, career folders in the new game).** `CGameInfo::LoadCareerList` (gameinfo.cpp:2706)
stores a folder name only when CountCareerFiles counted the folder. The original ran `strcpy(names[last], fd.name)` for every
subfolder of `Careers\`: a folder without `Careers_0.cfg` that sorts after a real career overwrote that career's name
(in bounds, no fault). The loop at gameinfo.cpp:2747-2753 then re-initialised the stray folder's tables instead of that
career's Patrols.cfg/Careers.cfg. Stock-reachable: ReInitPatrolsFile/ReInitCareerFile create the current player's folder
before any career exists. The new build reads the real career into its slot. The current player's own career is loaded
separately at gameinfo.cpp:2754-2755 and is the same in both builds. Not settled: which page shows the other players'
`m_patrols`/`m_careers` slots, i.e. how visible the difference is. Only a stray folder that sorts first faulted (names[-1]).

**MP-18 (unsure, old in-mission save in the new game).** `CMessenger::Update` (MessageNet/Message.cpp:712) now parses every
received packet. The original skipped a received packet (and lost it) while 10000 messages were queued. During a load every
Receive takes the next chunk of the `.sav`/`.isf` (CReplayMux::Read -> GetChunk), so an original load that reached 10000
queued messages dropped chunks and the new build applies them: the loaded state would differ. Whether any real save reaches
10000 queued messages during the fast-forward is not known ("not observed", MP-18). To settle it, log the maximum
`m_queue.size()` during CPageModeB::Sync while loading large saves (long patrols, big convoys).

## Behaviour differences that are not format changes

These change which files get written, kept or listed, not how a file is read.

* **GW-SaveFileAs path length.** IniFile.cpp:97 refuses `strlen(file) >= 252`, because `path[0x100]` must also hold `.tmp`.
  The original saved up to 255 characters (CreateIniData accepts up to 254). An ini file whose full path is 252-254
  characters still loads but no longer saves: SaveFile returns false, the old file stays and `m_bModified` stays set.
  SaveCrewFile ignores the result (gameinfo.cpp:1014), so `crew_config_<name>.cfg` can be missing or stale while the `.sav`
  set is written (the crew path is the longest in a save, 12 characters longer than `<name>.sav`). In the same way MP-04's
  `<name>.sav.tmp` is 4 characters longer than the original name, so a `.sav` path of 256-259 characters fails at fopen.
  Both cases need a user path of roughly 190 characters or more.
* **Leftovers of an interrupted save.** A crash or power loss in the window leaves `<file>.tmp` (ini), `<name>.<ext>.tmp`
  or `<name>.<ext>.bak` (StabReplaceFile, StabFile.h:15-31). The final names are unchanged, but the original's substring
  scans would show such files as saves: ScanSaves (`strstr ".sav"`) lists `x.sav.tmp` as `x.sav`, and GetSavedFilesPerPatrol
  lists `crew_config_x.cfg.tmp` as `x.cfg` in both builds. DeleteFiles removes them with the save (`<name>.` prefix).
* **MP-04 evaluation order.** PageModes.cpp:521 is `(StabCommitSaveSet(...) != 0) & w->Open(cur, 0, true)`, and C++ leaves
  the order of the two calls open. The commit must run after `Open(cur)`, because Open's Close is what closes `<name>.isf.tmp`.
  MSVC fopen does not share delete access, so renaming the open file fails. StabReplaceFile then restores the old `.isf`, and
  the loop still replaces the `.sav`, which gives a mixed set. The current object calls Open first (CPageModeC::Load +0x333
  `call [edx+0x14]`, then +0x340 StabCommitSaveSet), so today's build is correct. A recompile (the VS2022 port) may swap the
  order. Sequence the two calls explicitly.
* **GW-DeleteFiles** (gameinfo.cpp:1483) deletes only `<name>.*` and `crew_config_<name>.*`. The original also deleted other
  saves whose names contain `<name>.` (deleting `at1` removed `Sat1.*`). Every side file of a save is named `<name>.<ext>`
  (MisNet.cpp:465-475, gameinfo.cpp:180, MapTools.cpp:948), so nothing of the deleted save is left behind.
* **SH3B-09** (PageLoadCareer.cpp:553): deleting a completed patrol record now also deletes the folders of patrols
  `m_curPatrol - 1` and `m_curPatrol`, which the original kept and later listed as saves of the deleted timeline.
* **SH3B-08** (PageLoadCareer.cpp:647): a career in-mission save whose `.sav` or crew file is missing is refused before
  LoadCareer. The original first rolled the career back (deleted later patrol folders, rewrote Patrols.cfg) and then failed.
* **GW-GetSavedFilesPerPatrol** (gameinfo.cpp:4654) and **SH3B-49** (PageLoadInMission.cpp:123): the save lists ignore
  names the game never writes (a `*.cfg` without the `crew_config_` prefix, names not ending in `.sav`). The original listed
  such a foreign file as a phantom save, or wrote before the buffer for names shorter than 16 characters.
* **Replay determinism.** An in-mission save is a message log that is replayed on load (GROUNDWORK.md 2.1). The handlers
  reviewed here change only faulting cases, except MP-18. The roughly 400 simulation fixes outside save/load code were not
  re-checked for non-faulting behaviour changes during the fast-forward. Their entries state "valid data unchanged".
  SIM-108 changes the live bomb-bay count at save time in the original only (the stream bytes are unchanged). MIS-30
  (UnitNames.cpp:204/214, name bookkeeping by hash) differs only for two different ship names with the same `h*33+c` hash.

## Table

| ID | Files | Verdict | Evidence |
|---|---|---|---|
| SH3A-46 / SH3A-13 | game/gameinfo.cpp:943 (LoadCrewFile), :4710 (LoadCrewConfig: also the career file, at every barracks close) | changes save compatibility | Grad clamped to 0..8 for record 1 too, where H.sie stores bduLastTonnage (see above). |
| MP-06 | Multiplayer/PageModes.cpp:291 | changes save compatibility | A set without `.isf` is refused; the original loaded it into a broken mode-3 mission without crashing. |
| MP-07 | Multiplayer/PageModes.cpp:299 | changes save compatibility | A set without `.rsf` now loads; the original refused it (ConvertFile 1 now ignored, 2 still fails). |
| SIM-206 | game/gameinfo.cpp:2695-2708 | changes save compatibility | A stray career folder no longer overwrites the previous career's name, so that career's tables are read. |
| MP-18 | MessageNet/Message.cpp:712 | unsure | Packets are no longer dropped at 10000 queued messages during a load; reachability unknown. |
| GW-SaveFileAs | FileManager/IniFile.cpp:97-165, :178; Stability/StabFile.h:37-46 | no format change | Same bytes to `<file>.tmp`, then MoveFileExA over `<file>`; StabCopy cuts only where strcpy overflowed (name/key 0x100, comment 0x200, value 0x2800); a failed write keeps the old file; paths of 252-254 chars now fail (see above). |
| GW-CreateIniData | FileManager/IniFile.cpp:715, :746, :772 | no format change | A line of 11018+ characters is cut instead of ending the file; no SH3 writer can produce one (max key 255 + `=` + value 10239 + `;` + comment 511 = 11007, else SaveFileAs overflows); a path of 255+ characters overflowed m_szFileName[0xff]. |
| GW-SetPrivateProfileString | FileManager/IniFile.cpp:814 | changes only a faulting case | Refuses key+value+2 > 11020 or a section of 11017+ characters; such a value overflows `value[0x2800]` at SaveFileAs, and the section overflows `buf`. |
| GW-NewSection | FileManager/IniFile.cpp:658 | changes only a faulting case | A comment-only section's hash was uninitialised heap memory; it is now 0 (as the GWX FileManager fix). |
| KRN-20 | FileManager/IniFile.cpp:633 | no format change | Differs only when two section names in one file share the `h*33+c` hash; none collide in the game's save section families (CREW_MEMBER_0..120, PATROL/CAREER 000..999, Msg0..999, LogEntry0..4999, map tools, 134402 synthetic mission names: 0 collisions computed); save files are never crypted (no `CIniFile(..., true)` caller). |
| KRN-21 | FileManager/IniFile.cpp:624 | changes only a faulting case | Adds the `s->name` test before strcmp (strcmp(NULL) crash); DeleteSection and the written nameless nodes are unchanged. |
| KRN-22 | FileManager/IniFile.cpp:734, :737 | no format change | Closes the file on a rejected crypted read; the result is the same false. |
| MP-03 | Multiplayer/Replay.cpp:762 | no format change | A writer without its file now fails the save instead of leaving a 0-byte `.sav` reported as success. |
| MP-04 | Multiplayer/PageModes.cpp:492-525, Replay.cpp:706, :876, Stability/StabFile.h:15-31, :66-80 | no format change | `.sav .rsf .psc .isf` are written as `<name>.<ext>.tmp` with the same content (the `.isf` header carries no file name, Replay.cpp:799-812) and renamed onto the same four names; a failure keeps the old set; see the evaluation-order note. |
| MP-05 | Multiplayer/PageModes.cpp:478, :525 | no format change | After a failure, writer C is reopened on `save.tmp` (append) so recording continues; saves that succeed are unchanged. |
| MP-09 | Multiplayer/Replay.cpp:264 | changes only a faulting case | Stops the chunk walk on a failed read, a length < 2 or past the chunk (hang / heap over-read); well-formed MessageNet lengths are >= 2 and inside the chunk. |
| MP-10 | Multiplayer/PageModes.cpp:253 | changes only a faulting case | A NaN chunk time ended Sync never (hang); finite times are unchanged. |
| MP-103 | Multiplayer/Replay.cpp:601 (also SessionInfo.cpp:73, MP) | changes only a faulting case | A header tag length >= 32 overflowed `m_szTag[0x20]` on the stack; the game writes "SH3/REP/FLE" (11). |
| MP-15 / MP-16 / MP-17 / MP-19 | MessageNet/IDManager.cpp:188-237, Message.cpp:517, :704, :813 | changes only a faulting case | Out-of-range ids/worlds/machines and a nested Update (use after free) are refused; valid ids and the packet format are unchanged. |
| MP-22 | MessageNet/IMessageNet.h:73 | no format change | The header body (`||`) is not compiled into the current builds; the DLL body was already `||`. |
| GW-DeleteFiles | game/gameinfo.cpp:1474, :1483 | no format change | Deletes only the save's own files (see above) and restores the cwd. |
| GW-GetSavedFilesPerPatrol | game/gameinfo.cpp:4649-4654 | no format change | Lists at most 100 saves and only `crew_config_<name>.cfg` names that fit `m_saves[n][0x20]`; the game writes only such names. |
| GW-SaveCareerGame | SH3/Pages/PageSaveInGame.cpp:354 | changes only a faulting case | The 101st save of a patrol is refused; the original wrote past `m_saves[100]`. |
| GW-LoadCrewFile | game/gameinfo.cpp:955-995, :4741-4781 | changes only a faulting case | NrQual 0..3 (`m_qual[3]`), BodyIdx 0..1, head/texture indices wrapped (the original indexed out of range or divided by zero); in-range values are unchanged, and H.sie uses none of these keys. |
| GW-CMsgList::Load | game/gameinfo.cpp:2176, :2179 | changes only a faulting case | NbParam and Param%d clamped to 0..7 (`m_param/m_val/m_ogg[7]`) in the `.hlm .nav .wea .rad .son .wat` side files; CMsgList::Save is unchanged. |
| SIM-201 / SH3A-23 | game/gameinfo.cpp:440-452, :2605-2620, :2660-2675, :3614-3626; SH3/Pages/CareerUtils.cpp:1373-1404; PageCampaign.cpp:80-113 | changes only a faulting case | `[INIT] Size` 0/missing -> 75 (zero-length tables); career slots >= patrol slots; growth >= m_curPatrol+1. With equal sizes (all game-written files) the same records, and the same Size values are written. |
| SIM-214 | game/gameinfo.cpp:617-644, :2969-3005, :3871-3904 | changes only a faulting case | WarShips/Merchant/AircraftSide lists cut at 20 and the sunk list at 100; the counts themselves are still written. Above 20, the original wrote past `m_0c0[14][20]` (stock-reachable: 21+ warships of one class). |
| SIM-213 | game/gameinfo.cpp:1596-1627 | changes only a faulting case | Sunk ship name/class cut to the 0x1e fields, n < 100, side outside 0..2 gives no renown (out-of-range read). A 30+ character name was saved as name+class by the original; both builds read ShipSunkName back cut to 28 characters. |
| SIM-211 | game/gameinfo.cpp:5814-5854 | changes only a faulting case | CGameInfo stream (`.isf`): campaign mode > 3 -> 0, tube counts above the tables consumed into the last slot, the -1 fill starts at 0; same stream layout; stock saves unchanged. |
| SH3B-01 | SH3/Pages/PageSaveInGame.cpp:64 | changes only a faulting case | The save list stops at 50 (`m_names[50][0x100]`) and skips base names of 256+ characters. |
| SH3B-05 | SH3/Pages/PageLoadCareer.cpp:284, :359 | changes only a faulting case | Bounds `m_saveLines[100][50]`. |
| SH3B-06 | SH3/Pages/PageLoadCareer.cpp:489, :499, :680; CareerUtils.cpp:1064 | changes only a faulting case | An unreadable file date was uninitialised stack memory; it is now defined (never "newer"). |
| SH3B-08 | SH3/Pages/PageLoadCareer.cpp:647 | no format change | Refuses a load whose files are missing before LoadCareer rolls the career back. |
| SH3B-09 | SH3/Pages/PageLoadCareer.cpp:553 | no format change | Deletes the two later patrol folders that the original kept (see above). |
| SH3B-49 | SH3/Pages/PageLoadInMission.cpp:123 | no format change | Lists only names ending in `.sav` that fit `name[0x100]`. |
| SH3A-29 | SH3/Pages/PageComMain.cpp:407, :409 | changes only a faulting case | Net login file: the read records are terminated (the original decoded unterminated bytes); the writer is unchanged. |
| MIS-08 | Mission/MisNet.cpp:552, :858; SimData/Units.cpp:387; SimData/Mission.cpp:1332 | changes only a faulting case | A leaderless group gets no report-time/3D messages and no CommandUnitName; the original dereferenced the null leader (CTD). |
| MIS-09 | SimData/Mission.cpp:1226 | changes only a faulting case | `Country` is omitted when the roster/country is unknown (null deref). |
| MIS-26 | Mission/MisNet.cpp:445, :487, :522, :540, :549, :959, :965 | changes only a faulting case | Save/load messages naming an unknown id are consumed (null deref). |
| MIS-69 | Mission/MisContacts.cpp:950, :952 | changes only a faulting case | Contact name empty after a short read (unterminated stack buffer); same bytes consumed. |
| MIS-35 | Mission/Logging.cpp:90, :128 | no format change | Only the MessageBox is gone; the unknown log entry is skipped as before. |
| SH3A-18 | SH3/Pages/PageFinal.cpp:245 | no format change | The same `Log_<n>.cfg` path is built in a 0x400 buffer. |
| MIS-03 | SimData/RandomUnits.cpp:397; Mission/CampaignRadioMessages.cpp:537 | changes only a faulting case | CommandEntry outside the RndUnit list -> 0 (out-of-range index), checked after the list is loaded. |
| MIS-12 | SimData/MissionObjects.cpp:1346 | changes only a faulting case | NextWP < 0 -> 0 (`m_waypoints[-1]`). |
| MIS-14 | Mission/MisUnitsDestroyed.cpp:14, :62 | changes only a faulting case | A side outside 0..2 is listed but not tallied (write past the 3-entry arrays). |
| UI-21 | Menu/MapTools.cpp:351, :1155, :1221 | changes only a faulting case | `.map` Ruler/Range PointsNb made even; an odd count crashed Draw; the game makes pairs only. |
| UI-22 | Menu/MapTools.cpp:696 | changes only a faulting case | Loaded waypoints replace the list; with an empty list (the normal order) unchanged, otherwise the original double-freed. |
| UI-23 | Menu/MapTools.cpp:1426 | changes only a faulting case | The "Mark %d" label is checked and cut to `m_label[0x14]`. |
| UI-30 | Menu/SaveMsgs.cpp:453, :479 | changes only a faulting case | A short difficulty/officer payload keeps the current settings instead of uninitialised heap values. |
| COL-04 / COL-07 | SH3Collisions/DamageMessages.cpp:197, :216; DamageEffects.cpp:529 | changes only a faulting case | CSaveDamageMessage: bad zone indices read into scratch (stream stays in step); a non-startable target returns before Action(0) freed it. |
| COL-05 | SH3Collisions/DamageEffects.cpp:846 | changes only a faulting case | A larger state buffer; the wire count stays `(unsigned char)n`. |
| COL-06 | SH3Collisions/DamageMessages.cpp:142 | changes only a faulting case | A count larger than the local buffer goes to scratch bytes; equal counts unchanged. |
| COL-27 / GC-07 | EnvSim/SEnvMgr.cpp:1608-1628, :2549-2680 | changes only a faulting case | Weather message: null Rain/Clouds tested (crash when writing or applying); cloud indices clamped to 0..2 and fog indices to the table. |
| COL-28 | EnvSim/SEnvMgr.cpp:1999-2081 | changes only a faulting case | Env messages without a manager or session object return (wild/null pointer). |
| SIM-104 | SH3Sim/SimNetEx.cpp:345 | changes only a faulting case | The AI-fight read loop stops on a stream error (endless loop). |
| SIM-105 / SIM-110 | SH3Sim/SimNet.cpp:488-522 | changes only a faulting case | Flying-ammo blocks: size < 8 or past the stream, slot >= 1024 or a missing controller stop/skip (hang, wild vftable). |
| SIM-106 | SH3Sim/SubTorpedoSys.cpp:1184-1210, :1197 | changes only a faulting case | Bank/pair counts above the allocated places are consumed and dropped (heap overflow); same consumption, and `n <= m_n0` gives the original result. |
| SIM-107 | SH3Sim/Cannon.cpp:1012; DCRack.cpp:434; KGun.cpp:403 | changes only a faulting case | Read-side barrel/type/record indices bounded (read only, `!s->writing`). |
| SIM-108 | SH3Sim/SimNetEx.cpp:108 | no format change | The writer no longer calls Release again (bay count decremented twice); the stream layout and the reader are unchanged. |
| GA-07 | SH3/Pages/PageTorpedo.cpp:1813 | changes only a faulting case | CTorpedoNet (`.isf`) slot types outside -1..13 -> -1, counts clamped to the page tables; same-configuration saves unchanged. |

**Not a save file** (hunks from the review list): scene, model and texture data (BezierWaypoint.cpp 1, Kernel/Kernel.cpp 1,
Load.cpp 8, Math.cpp 1, OTLENG_dx.CPP 2, TEXMGR_dx.CPP 9 (incl. the KRN-04 texture cache), cServer.cpp 1, anim/Anim.cpp 1,
property.cpp 5, StateMachine.cpp 5, SH3ZonesCtrl.cpp 3, SH3ZonesProps.cpp 1, Caustics.cpp 1, game/scene.cpp 6, Terrain.cpp 1,
TerUtils.cpp 1); game data and configs (SimData Equipment.cpp 2, Platforms.cpp 5, UnitsRoster.cpp 4; gameinfo.cpp
LoadMessageTemplates 1, LoadAces 2, LoadCrewHeads 5, Init flotilla/MaxAmmoPerSlot 6; ConfigureMan.cpp 1; KeyCmd.cpp 2;
menumanagers.cpp 3; NavMap.cpp 5; Dials.cpp 3; Stability.cpp 1); sound (SdMusic.cpp 3, Playlist.cpp 4, SSource.cpp 1); menus and
UI (PageLoading.cpp 4, PageCaptainLog.cpp 1, PageCredits.cpp 1, PageHelp.cpp 1, PageMuseum.cpp 1, PageReplay.cpp 1,
PageSingleMission.cpp 1, PageUboat.cpp 1, PageBarracks.cpp 3 (face paths), PageSettings.cpp 2, PageSettingsMenu.cpp 3,
PageNetSessionSettings.cpp 2, PageNetLogin.cpp 1, PageNetSync.cpp 1, PageNetSession.cpp 1, PageNetGameSettings.cpp 1, MisTDC.cpp 1,
Modernization.cpp 1); multiplayer session protocol (Client.cpp 5, FileTransfer.cpp 3, SessionInfo.cpp 1 apart from the MP-103
reader, Game.cpp CNetText/CNetSettings 2, PageNetSession.cpp CGameSettingsMessage 1, PageNetGameSettings.cpp map transfer 1,
Cannon.cpp SendNetMessage 1, Replay.cpp CPageRecord::Parse MP-01); and screenshots (SH3/Main.cpp 3, SH3A-30: BMP rows are now
padded to 4 bytes and bfSize is correct, a changed but valid BMP for widths where `width * 3` is not a multiple of 4).


## Corrections after the second audit (2026-11-27)

- `LoadCrewConfig` does not read only templates: at a barracks close in a career it reads the career's crew file, so its Grad clamp hit record 1 (H.sie's bduLastTonnage). Fixed (A2-EXE-02): record 1 is skipped there too, as in LoadCrewFile.
- MIS-18, MIS-28 and MIS-31 change the mission logic a load replays (audit2/verification.md, A2-EXE-03): saves of another build or value replay differently. They default to 0 now (the user).
- A2-EXE-10 (SH3B-23): the career file's departure values can differ between a transfer and the next patrol start; they are recomputed at patrol start. No format change.
- The in-mission save set's temporaries are named `.sh3tmp` / `.sh3bak` (A2-EXE-06); the final files are unchanged.
- MP-16 (A2-MP-05): ignoring a double ReleaseID can give later objects other ids than the original; whether a replayed mission ever does a double release is unsettled (needs a multiplayer / long-session count).
