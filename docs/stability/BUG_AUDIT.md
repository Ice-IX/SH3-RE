# Stage 2 bug audit: crashes, corruption and bugs found by reading the source

Status: read-only audit, 2026-11-26. No source was changed. This is the list stage 2 works from, together with [GROUNDWORK.md](GROUNDWORK.md) section 4 (bugs found earlier; those are not repeated here except as one-line references at the end).

## How this was made

* Eight parallel read-only reviews covered every module under `src/silenthunter_root/silenthunter3/src/` (about 290,000 lines). Each finding was traced in the code to a caller or data source. "Coverage gaps" at the end lists what was only skimmed. A second pass (IDs GA, GB, GC, GD, GE) then read every skimmed or grep-only file line by line; its additions to earlier entries are in "Addenda". After that pass every file is read in full.
* Almost all functions are byte-identical or FUNC-EQ to the original, so almost every finding is an **original game bug**, kept on purpose so far. Findings in our own code (CommunityPatches, Modernization, reconstruction views) are marked and listed separately in "Our own code".
* Several reviewers checked key claims against the original binaries with read-only disassembly (noted in the entries). In the merge, the following were re-read in the source and confirmed: UI-01, MIS-61, SH3B-36, SIM-201, KRN-30. SH3B-36 and SIM-06 were re-traced further at the user's question and their effect descriptions corrected (both milder than first written).
* Confidence: **E** = the faulty path is shown in the code; **H** = plausible, depends on data or state not confirmed. Many E entries still need unusual data (mods, damaged files) or a rare state to trigger.

Categories (the user's split for planning the fixes):

* **A, gameplay-neutral:** the fix only removes a crash, hang, corruption, leak or undefined behaviour (initialise a field, null/bounds check, close a handle, safe file write). Normal play is unchanged.
* **B, gameplay effect:** the fix changes something a player could notice (AI targeting, damage, mission logic, career data, UI), even when it is clearly a bug. These need switches and individual decisions.

Kinds: crash, hang, corruption (memory, save or career data), leak, wrong (wrong behaviour).

## Counts

| Area | IDs | A | B | crash | hang | corruption | leak | wrong |
|---|---|---|---|---|---|---|---|---|
| sh3.exe: core, careers, pages A-F | SH3A | 38 | 26 | 17 | 3 | 23 | 0 | 21 |
| sh3.exe: pages F-Z | SH3B | 35 | 17 | 18 | 3 | 14 | 1 | 16 |
| SH3Sim / Sim / game | SIM | 49 | 14 | 33 | 2 | 14 | 3 | 11 |
| Mission / SimData / StateMachine | MIS | 62 | 17 | 47 | 3 | 5 | 3 | 21 |
| Multiplayer (saves) / MessageNet / Sensors | MP | 52 | 4 | 18 | 5 | 20 | 5 | 8 |
| SH3Collisions / EnvSim / controllers | COL | 58 | 23 | 41 | 4 | 15 | 2 | 19 |
| Menu / camera / commands / movies | UI | 39 | 10 | 19 | 3 | 17 | 2 | 8 |
| Kernel / FileManager / Utils / sound / our patches | KRN | 34 | 5 | 20 | 2 | 10 | 2 | 5 |
| gap pass: sh3.exe partly read pages | GA | 13 | 4 | 8 | 1 | 4 | 0 | 4 |
| gap pass: sh3.exe grep-only pages | GB | 17 | 1 | 12 | 1 | 2 | 2 | 1 |
| gap pass: EnvSim / controller headers / particles | GC | 8 | 7 | 5 | 1 | 1 | 0 | 8 |
| gap pass: camera behaviours / map drawing / GameService | GD | 20 | 5 | 13 | 1 | 2 | 2 | 7 |
| gap pass: Kernel render states / math / sound | GE | 21 | 8 | 11 | 0 | 1 | 2 | 15 |
| **total** | | **446** | **141**  (140 after SIM-06 was withdrawn) | 262 | 29 | 128 | 24 | 144 |

Kinds are counted by the first kind an entry names; entries are ordered by kind, then confidence, then ID.

## Our own code (fix first, regardless of category)

| ID | Kind | Conf | Area | Title |
|---|---|---|---|---|
| [MP-22](#mp-22) | crash | H | MP | SIDNet::IsNil has different meanings in the client header and in the DLL (reconstruction hazard) |
| [SH3A-61](#sh3a-61) | corruption | E | SH3A | Reconstruction views smaller than their real use (latent, ours) |
| [KRN-60](#krn-60) | corruption | H | KRN | wolfpack marker list keeps raw CUnit pointers for the whole scene; PlaceOne writes through them |
| [KRN-62](#krn-62) | corruption | H | KRN | fixed-length compares on strings that may be shorter |
| [MIS-74](#mis-74) | wrong | E | MIS | Reconstruction naming errors in MisContacts.h and the docs (ours, no code effect) |
| [COL-29](#col-29) | wrong | E | COL | Stiebler weather: the 72-hour rain-fog window is wrong across a month boundary |
| [KRN-13](#krn-13) | wrong | H | KRN | MSAA query-scale table is 32 slots round-robin (wrong occlusion counts) |
| [KRN-61](#krn-61) | wrong | H | KRN | Smoke/Fido speech substitution assumes a one-digit voice prefix |
| [KRN-65](#krn-65) | wrong | H | KRN | Mod_SceneSetParameters remembers only one camera (possible compounding remap) |
| [KRN-66](#krn-66) | wrong | H | KRN | Mod_ViewEnterLayout overwrites its single saved state on nested or unmatched brackets |

## Community-patch related (go into the [HSie] / [Stiebler] Fix blocks)

Bugs in the H.sie / Stiebler patch code we reproduce, or original bugs whose damage depends on a patch. Patch bugs follow the ini rule: a `Fix...` key, default 1 (fixed), 0 restores the patch's behaviour. Each entry has a "Patch block" line.

| ID | Block | Kind | Title |
|---|---|---|---|
| [KRN-60](#krn-60) | [HSie] | corruption (memory) | wolfpack marker list keeps raw CUnit pointers for the whole scene; PlaceOne writes through them |
| [UI-29](#ui-29) | [HSie] related | corruption (stack) | SendContactReport appends one line per contact into text[0x2000] without a bound |
| [COL-29](#col-29) | [Stiebler] | wrong behaviour | Stiebler weather: the 72-hour rain-fog window is wrong across a month boundary |
| [KRN-61](#krn-61) | [Stiebler] | wrong behaviour | Smoke/Fido speech substitution assumes a one-digit voice prefix |
| [KRN-62](#krn-62) | [HSie] / [Stiebler] | corruption (read) / wrong behaviour | fixed-length compares on strings that may be shorter |

**Planned after the stage-2 bug fixes (user decision, 2026-11-26):** a new opt-in option that stores H.sie's and Stiebler's persistent career state in its own separate area instead of crew record 1 (GROUNDWORK.md 2.5). Off by default, so careers stay compatible with GWX's own exe; on, it removes the whole record-1 class of hazards (the record movers in GROUNDWORK 2.5). The record-1 fixes above are still needed for the default layout.

Interacts but stays outside the blocks: [GC-01](#gc-01) (single-player weather overwrite, original, kept as probably intended: the stock career missions rely on it; Stiebler's FoggyStormsWeather and H.sie's BadWeatherFix / RandomFirstWeatherPeriod were tuned on top of it), [SH3A-12](#sh3a-12) (bad qualification values; H.sie record-1 data is one possible source). Already handled in our patch code: GROUNDWORK.md section 4, community-patch table.

## Category A: fixes without gameplay effect

The cause, trigger, fix and test of every entry are in [STABILITY_FIXES.md](STABILITY_FIXES.md), grouped by cause class: 440 are fixed, 48 are not (not a bug, unreachable, or moved to B). Each entry carries a "Cause review" line.

### A: crash (255)

| ID | Kind | Conf | Area | Title |
|---|---|---|---|---|
| [SH3A-07](#sh3a-07) | crash | E | SH3A | Career history page crashes on an emblem path without '/' or shorter than 4 characters |
| [SH3A-13](#sh3a-13) | crash | E | SH3A | CGame::SetupSlot indexes stack tables with the crew file's grade and medal values |
| [SH3A-14](#sh3a-14) | crash | E | SH3A | Crew figure placement dereferences missing objects (NULL model, missing dummy) |
| [SH3A-15](#sh3a-15) | crash | E | SH3A | CGame::Action calls the multiplayer session without a NULL test every frame |
| [SH3A-18](#sh3a-18) | crash | E | SH3A | Log file paths built in 0x100-byte stack buffers from the user path and player name |
| [SH3A-23](#sh3a-23) | crash | E | SH3A | Career tables: patrol and career slot counts assumed equal; Size=0 from a truncated Patrols.cfg |
| [SH3A-26](#sh3a-26) | crash | E | SH3A | PageCredits uses an uninitialised file name for text languages other than 0..2 |
| [SH3A-28](#sh3a-28) | crash | E | SH3A | PageAwards indexes m_medals[medal - 1] with any value from Careers.cfg |
| [SH3A-38](#sh3a-38) | crash | E | SH3A | RecoverCrew overflows its list[25] stack array into the return address (CTD) |
| [SH3B-01](#sh3b-01) | crash | E | SH3B | Save page writes past the object when SingleMissions/Replays holds more than 50 saves |
| [SH3B-11](#sh3b-11) | crash | E | SH3B | Patrol report crashes on an equipment path without '/' |
| [SH3B-14](#sh3b-14) | crash | E | SH3B | Career-folder list: no count bound, and folder names strcpy'd into 0x32 / 0x34 / 0x31-byte buffers |
| [SH3B-21](#sh3b-21) | crash | E | SH3B | Transfer page quits the game with exit(0) when no flotilla is active at the date |
| [SH3B-48](#sh3b-48) | crash | E | SH3B | Interior screens: strcpy into the finder object before its NULL test; command name not checked |
| [SIM-01](#sim-01) | crash | E | SIM | _SimMan collects scene lights into m_aLights[50] without a bound |
| [SIM-02](#sim-02) | crash | E | SIM | _SimMan::WaveHeight indexes the 65x65 sea grid from unclamped float bits (NaN/inf position = wild read) |
| [SIM-03](#sim-03) | crash | E | SIM | unit_Airplane autopilot divides by the forward speed (NaN at zero speed) |
| [SIM-04](#sim-04) | crash | E | SIM | Leader() can return NULL; three callers use it unchecked |
| [SIM-11](#sim-11) | crash | E | SIM | unit_Submarine assumes two propellers (SetEngines writes m_pRecs[1], Vent reads it) |
| [SIM-12](#sim-12) | crash | E | SIM | obj_Funnel binds its smoke to m_p8[-1] or to a NULL array for a ship without propellers |
| [SIM-102](#sim-102) | crash | E | SIM | Firing a tube without an external door dereferences a null door controller |
| [SIM-103](#sim-103) | crash | E | SIM | wpn_SubTorpedoSys::vf27 bounds are off by one (and m_p8 may be null) |
| [SIM-105](#sim-105) | crash | E | SIM | CSimManNet::SerializeState read: zero/stale block size hangs, ammo slot index unbounded |
| [SIM-106](#sim-106) | crash | E | SIM | Torpedo room state reader trusts counts and indices from the stream |
| [SIM-107](#sim-107) | crash | E | SIM | Weapon net/state readers index arrays with values from the stream |
| [SIM-115](#sim-115) | crash | E | SIM | Spawned ammunition / model parts used without null tests (mod-data CTDs) |
| [SIM-201](#sim-201) | crash | E | SIM | The patrol/career tables grow, but m_nPatrols / m_nCareerSlots are never updated, and the careers reset loop uses the patrol count |
| [SIM-202](#sim-202) | crash | E | SIM | LoadSceneFile and CForest dereference a null object when the file loads nothing |
| [SIM-203](#sim-203) | crash | E | SIM | Terrain height lookups use the tile cache result without a null check |
| [SIM-204](#sim-204) | crash | E | SIM | The RLE decoders of the terrain tiles have no output bound, and the -128 / -32768 count goes negative |
| [SIM-205](#sim-205) | crash | E | SIM | CTerrainSector::Build uses the result of CTerrainTypes::Find without a null check |
| [SIM-206](#sim-206) | crash | E | SIM | LoadCareerList indexes names[-1], overflows names[100], and can recurse without end |
| [SIM-215](#sim-215) | crash | E | SIM | g_szLoadErrors (1 KB) is appended to without a bound; the load-progress pointer sits behind it |
| [SIM-217](#sim-217) | crash | E | SIM | Building a crew figure dereferences missing models and parts |
| [MIS-01](#mis-01) | crash | E | MIS | Random group with DelayMinInterv=0 divides by zero when it enters the mission |
| [MIS-02](#mis-02) | crash | E | MIS | Formation code divides by zero (ColumnsNo=0, or fewer convoy ships than columns) |
| [MIS-03](#mis-03) | crash | E | MIS | RndGroup CommandEntry is used as an index without a bound |
| [MIS-04](#mis-04) | crash | E | MIS | Air group referencing an aircraft class not in the library: CTD at start-up |
| [MIS-05](#mis-05) | crash | E | MIS | Mission start dereferences missing platforms / countries / roster links |
| [MIS-06](#mis-06) | crash | E | MIS | Missing string keys in data files give null-pointer CTDs (platforms/rosters/sides) |
| [MIS-07](#mis-07) | crash | E | MIS | Missing name keys in mission files: null strcmp in name lookups and kill handlers |
| [MIS-08](#mis-08) | crash | E | MIS | Groups without a leader are dereferenced in many places (load, quick mission, save) |
| [MIS-09](#mis-09) | crash | E | MIS | Destroyed-names list keeps a null roster and dereferences it when saving |
| [MIS-12](#mis-12) | crash | E | MIS | Negative NextWP from a file indexes before the waypoint array |
| [MIS-15](#mis-15) | crash | E | MIS | Air bases whose platform is missing crash the air-strike logic and the quick-mission generator |
| [MIS-16](#mis-16) | crash | E | MIS | Quick-mission generator: unchecked roster/country lookups |
| [MIS-24](#mis-24) | crash | E | MIS | Directory scans: uninitialised _finddata_t on a missing folder; find handles never closed |
| [MIS-27](#mis-27) | crash | E | MIS | Localized menu string used as a printf format |
| [MIS-39](#mis-39) | crash | E | MIS | Graph loader: the state index of TAG_STATENAME is not bounds-checked |
| [MIS-40](#mis-40) | crash | E | MIS | AddAction does not check for a negative state or transition (OOB read, then a heap write through a garbage pointer) |
| [MIS-41](#mis-41) | crash | E | MIS | CMemInStream::ReadString writes one byte out of bounds at both ends |
| [MIS-42](#mis-42) | crash | E | MIS | CArgsParser::Assign: no limit on 40 parameters (overwrites m_nParams, then wild writes) and a 256-byte static buffer filled by strcpy |
| [MIS-43](#mis-43) | crash | E | MIS | Console "reload": the detached class's freed name is used as a map key |
| [MIS-44](#mis-44) | crash | E | MIS | PlayAnim: strcpy of the animation name into the wrapper's 64-byte m_szState (and into CQueuedAnim::m_szName[64]) |
| [MIS-51](#mis-51) | crash | E | MIS | AddStates: the state count from the file is unbounded (uncaught length_error or bad_alloc) |
| [MIS-54](#mis-54) | crash | E | MIS | CArgsParser::IsString calls strcmp on a NULL parameter |
| [MIS-66](#mis-66) | crash | E | MIS | Null test, then dereference anyway: `v->m_pPlayer` in four crew target pickers |
| [MP-15](#mp-15) | crash | E | MP | CIDManager::FindObject indexes the tables with unchecked world and id values |
| [MP-23](#mp-23) | crash | E | MP | CSensorsCtl::UpdateSensors dereferences the unit pointer without the null test UpdateOmniscient has |
| [MP-28](#mp-28) | crash | E | MP | Missing null tests in the session page's failure paths |
| [MP-101](#mp-101) | crash | E | MP | OnReceive_PlayerLeft frees the library client from inside the library's own callback |
| [MP-102](#mp-102) | crash | E | MP | The start-of-game player count from the network is not bounded (stack and heap overflow) |
| [MP-103](#mp-103) | crash | E | MP | CMPStream::ReadString writes up to 256 bytes into the 17-byte player name |
| [MP-109](#mp-109) | crash | E | MP | BuildPath walks before the name when it has no '.' |
| [MP-110](#mp-110) | crash | E | MP | File chunk receive writes `len` bytes even when the read failed; possible overflow of buf[0x400] |
| [MP-114](#mp-114) | crash | E | MP | CLobbyRemote: uninitialised socket on early exits, unchecked fopen, leaked WinINet handle, synchronous download |
| [MP-201](#mp-201) | crash | E | MP | The server log formats user text three times (format-string crash) |
| [COL-01](#col-01) | crash | E | COL | A received ammunition-damage message crashes when the shooter is gone or the ship has no zones or body |
| [COL-08](#col-08) | crash | E | COL | Zone type indices and the shared zone properties are used without checks (Zones.cfg / .zon data) |
| [COL-09](#col-09) | crash | E | COL | CZonesCtrl::Load's report of removed zones overflows two fixed buffers |
| [COL-10](#col-10) | crash | E | COL | Validate's bad-box report reads the sphere array out of bounds (crash consequence of a KNOWN bug) |
| [COL-22](#col-22) | crash | E | COL | Sphere queries can return a stale m_pHit (dangling object) |
| [COL-27](#col-27) | crash | E | COL | Received multiplayer weather is applied without range checks or null tests |
| [COL-50](#col-50) | crash | E | COL | BirdCtrl dereferences a NULL followed unit once that unit is deleted |
| [COL-51](#col-51) | crash | E | COL | BirdCtrl origin-shift message dereferences the 10 bird pointers unchecked |
| [COL-52](#col-52) | crash | E | COL | BirdCtrl copy constructor copies m_bInit but not the bird objects |
| [COL-54](#col-54) | crash | E | COL | AnimationControl::FindAnim dereferences the lookup result before testing it; ExtAnimCtl reaches it with an unknown AnimName |
| [COL-55](#col-55) | crash | E | COL | AnimationControl::Play links a controller into a NULL geometry's list (and moves the template) |
| [COL-56](#col-56) | crash | E | COL | InteriorEffectsManager::PlayEffect leaves its static recursion root set on the error path |
| [COL-61](#col-61) | crash | E | COL | CSensorStation copy constructor does not copy SensorType |
| [COL-63](#col-63) | crash | E | COL | CRadarView copy constructor leaves three members uninitialised (destructor frees one) |
| [COL-64](#col-64) | crash | E | COL | CRadarView::Init / Update / NextRange without ranges or profile |
| [COL-66](#col-66) | crash | E | COL | ParticleGenerator destructor reads the bitmap list for object-particle reports |
| [COL-71](#col-71) | crash | E | COL | CStrProp::LoadValue copies 4 GB for an empty value |
| [COL-73](#col-73) | crash | E | COL | MeshAnimation assumes a cloned geometry with normals |
| [COL-74](#col-74) | crash | E | COL | Caustics loads caustics.tga with no checks (plugin start-up) |
| [COL-77](#col-77) | crash | E | COL | WaterInteraction: NULL parent paths and an inconsistent crossing height |
| [COL-78](#col-78) | crash | E | COL | WaterReflection frustum walk and stage-2 texture reset |
| [UI-02](#ui-02) | crash | E | UI | movietex with a .bik movie in a PRELOAD play mode (the default PlayMode) writes through NULL every frame |
| [UI-06](#ui-06) | crash | E | UI | Menu cursor: a missing Mouse.cfg or cursor bitmap makes DrawCursor read m_cursor[-1] or a NULL texture; long cursor names overflow msg[64] |
| [UI-18](#ui-18) | crash | E | UI | CListModelCtl::Action tests `!list && !m_model` instead of `\|\|` |
| [UI-20](#ui-20) | crash | E | UI | Map views: an unknown MapID leaves g_mapViews[i] uninitialised (deleted later); m_zooms[0] uninitialised without ZoomLevels |
| [UI-21](#ui-21) | crash | E | UI | Ruler and range tools crash on an odd number of points (corrupt or edited .map file) |
| [UI-27](#ui-27) | crash | E | UI | SoundSM speech actions: NULL speech controller, short names and unbounded value index |
| [UI-31](#ui-31) | crash | E | UI | MenuMaterials copy constructor leaves an entry uninitialised when the source entry is NULL |
| [UI-37](#ui-37) | crash | E | UI | movietex setup: NULL file names, unbounded name copy, leaked AVI stream, NULL frame |
| [KRN-01](#krn-01) | crash | E | KRN | ResetDevice failure leaves PrimVB NULL and the draw-list VBs released but not nulled (CTD / double Release) |
| [KRN-02](#krn-02) | crash | E | KRN | texture-data chunk tests `pendingTex` instead of `*pendingTex` after NewTexture (NULL deref) |
| [KRN-04](#krn-04) | crash | E | KRN | cEngAnswer::CreateTexture: fopen unchecked after _stat; unbounded strcpy/strcat into path[0x200]; the texture keeps a pointer to a freed buffer |
| [KRN-05](#krn-05) | crash | E | KRN | scene chunk counts are not bounded by the chunk size (heap over-reads) |
| [KRN-07](#krn-07) | crash | E | KRN | unchecked D3D resource creation (render targets, screen copies, draw-list buffers) |
| [KRN-21](#krn-21) | crash | E | KRN | DeleteSection leaves a nameless node in the list; FindSection's successor shortcut runs strcmp(NULL) |
| [KRN-32](#krn-32) | crash | E | KRN | utl::CString(const char *) with NULL calls strcpy(buf, NULL) |
| [KRN-33](#krn-33) | crash | E | KRN | CObjectLibrary::Remove uses `delete`, while Add and the destructor use DeleteMe |
| [KRN-40](#krn-40) | crash | E | KRN | CSSource: a failed CreateSoundBuffer removes the list entry but keeps the pointer; the destructor removes it again |
| [KRN-41](#krn-41) | crash | E | KRN | CPlaylist destructor races the CPL_THREAD preload thread (use-after-free) |
| [KRN-42](#krn-42) | crash | E | KRN | CPlaylist calls through track slots that can be 0, -1, or without a loaded sound |
| [KRN-45](#krn-45) | crash | E | KRN | SdMusic indexes music states and tracks without bounds or NULL tests |
| [KRN-50](#krn-50) | crash | E | KRN | LipsSync drops morph set 0 when it has fewer than 2 neutral targets but keeps m_pCurrent; Play then dereferences NULL |
| [GA-08](#ga-08) | crash | E | GA | Recognition manual: "previous class" on a side whose first list entry is not a warship reads m_items[-1] |
| [GA-12](#ga-12) | crash | E | GA | Net game settings: mission path built in path[MAX_PATH] from a 259-character folder setting and two list items that may be unterminated |
| [GA-15](#ga-15) | crash | E | GA | Menu items found by ID dereferenced without a test where sibling code tests them (crash on a modded menu ini) |
| [GB-02](#gb-02) | crash | E | GB | LAN lobby: realism preset and session type from the remote host's description index 4- and 2-entry tables |
| [GB-03](#gb-03) | crash | E | GB | Clients load the realism preset with the host's byte unchecked (s_szDifficulty[m_40[0]]); other settings bytes index short tables |
| [GB-04](#gb-04) | crash | E | GB | Session room Action uses GetLocalPlayer() without the NULL test it makes three lines earlier |
| [GB-08](#gb-08) | crash | E | GB | StartGame uses the boat-list entry and the local player unchecked |
| [GB-09](#gb-09) | crash | E | GB | LAN lobby Action dereferences the session state right after finding it NULL |
| [GB-10](#gb-10) | crash | E | GB | Navigation map page uses GetMapView(0x23) without a NULL test (attack map: same with 0x25) |
| [GB-14](#gb-14) | crash | E | GB | Multiplayer master tested after (or never before) its use |
| [GB-15](#gb-15) | crash | E | GB | Unchecked control lookups and list models in the pages of this pass (menu-ini mods) |
| [GC-07](#gc-07) | crash | E | GC | UpdateWaves calls m_pClouds unchecked; the sun and moon objects found by name are used without tests |
| [GC-10](#gc-10) | crash | E | GC | Sky::BeforeRender divides by zero for a sky texture narrower than 128 pixels, and needs both textures |
| [GC-12](#gc-12) | crash | E | GC | The EnvSim controllers' Clone copies nothing: every member is heap garbage |
| [GD-03](#gd-03) | crash | E | GD | CFollowPath::Action dereferences its target before the NULL test |
| [GD-04](#gd-04) | crash | E | GD | FollowPath: a zero tangent makes the curve parameter infinite/NaN and the camera position NaN for good |
| [GD-05](#gd-05) | crash | E | GD | CReportCamera copy constructor leaves every member uninitialised; the destructor deletes m_pMat and frees m_szEscapeEvent |
| [GD-06](#gd-06) | crash | E | GD | CReportCamera::Message strcmp's a NULL EscapeEventName on any follow-path event |
| [GD-10](#gd-10) | crash | E | GD | SphericalMove::Action's guard dereferences a NULL parent |
| [GE-01](#ge-01) | crash | E | GE | LowRender pushes local lights into sCamera::lights[20] without a bound |
| [GE-02](#ge-02) | crash | E | GE | a 3D sound dereferences SMicrophone::primary when only secondary microphones are left |
| [GE-03](#ge-03) | crash | E | GE | SdPlaylist::Enable / Select index m_ppSounds without testing it (reached every frame from SdSubCtl) |
| [GE-04](#ge-04) | crash | E | GE | the sound library reader copies a 16-bit record length into a 16000-byte stack buffer |
| [SH3A-06](#sh3a-06) | crash | H | SH3A | PageFinal::ResetAlpha indexes titles[8] with any end state |
| [SH3A-16](#sh3a-16) | crash | H | SH3A | WM_CLOSE before CGame exists dereferences g_pGame (NULL) |
| [SH3A-46](#sh3a-46) | crash | H | SH3A | Crew-file Grad and officer Index used unchecked as table indices in the barracks |
| [SH3A-49](#sh3a-49) | crash | H | SH3A | DistributeRecruits can call MoveToCategory(-1): wild pointer write (CTD) |
| [SH3A-58](#sh3a-58) | crash | H | SH3A | Indices past their tables in UpdateCrew / RefreshPage / ResetCrewState |
| [SH3A-60](#sh3a-60) | crash | H | SH3A | Unchecked lookups in the barracks page |
| [SH3B-17](#sh3b-17) | crash | H | SH3B | Museum ShowUnit dereferences unchecked platform and template unit |
| [SH3B-20](#sh3b-20) | crash | H | SH3B | Transfer page: more than 8 flotillas overflow m_ids[8] into the icon pointers |
| [SH3B-22](#sh3b-22) | crash | H | SH3B | Transfer with no flotilla checked sets m_flotSel = -1 |
| [SH3B-34](#sh3b-34) | crash | H | SH3B | ScanEmblems: NULL strrchr on the flotilla emblem path, ext[5] overflow, no flotilla emblem with an empty folder |
| [SH3B-38](#sh3b-38) | crash | H | SH3B | Shell page divides by MaxAmmoPerSlot (0 when the key is missing) |
| [SH3B-43](#sh3b-43) | crash | H | SH3B | CPageGame::Refresh calls ClosePage through m_108 without a NULL test |
| [SH3B-44](#sh3b-44) | crash | H | SH3B | Multiplayer chat: text from peers can overflow the 64 KB join buffer |
| [SH3B-45](#sh3b-45) | crash | H | SH3B | Net sync page: unchecked player list and network unit index |
| [SH3B-46](#sh3b-46) | crash | H | SH3B | Net session: FindPlayer result used unchecked; boat name strcpy into 16 bytes |
| [SH3B-47](#sh3b-47) | crash | H | SH3B | Crew bar text builder: unaccounted strcats and strlen of a possibly NULL string |
| [SH3B-50](#sh3b-50) | crash | H | SH3B | Single mission page: unit entry used without a NULL test |
| [SH3B-52](#sh3b-52) | crash | H | SH3B | Menu strings used with strcpy/strlen without NULL handling |
| [SIM-05](#sim-05) | crash | H | SIM | cmdr_AIShip::LeaveFormation hands its orders to a ship that may not be in a group (order 3/6 then dereference m_p164 = NULL) |
| [SIM-16](#sim-16) | crash | H | SIM | cmdr_AIFight::vf31 treats another unit's leader as a fight commander without a class test (suspicious) |
| [SIM-109](#sim-109) | crash | H | SIM | A pending bomb dereferences its carrier link without a null test |
| [SIM-116](#sim-116) | crash | H | SIM | Weapons keep a pointer to the fight commander's skill after it is gone |
| [SIM-117](#sim-117) | crash | H | SIM | Hedgehog fires a spigot pair after testing only its first bomb |
| [SIM-212](#sim-212) | crash | H | SIM | ~CGameInfo frees new[] arrays with delete and never removes itself as a game event listener |
| [SIM-216](#sim-216) | crash | H | SIM | CSceneLoader::Answer dereferences a null object / ID-conflict lookup |
| [SIM-220](#sim-220) | crash | H | SIM | Rank decorations leave the render target set, and the null check of the WriteMessage call is misplaced |
| [SIM-222](#sim-222) | crash | H | SIM | The near-plane horizon list m_horizon[32] has no bound; an overflow overwrites m_horizonCount |
| [SIM-223](#sim-223) | crash | H | SIM | The sky/sun objects are used without null checks |
| [SIM-224](#sim-224) | crash | H | SIM | The terrain type raster is indexed without a bound against its file size |
| [SIM-225](#sim-225) | crash | H | SIM | Mine and net placement assumes that the library objects exist |
| [SIM-228](#sim-228) | crash | H | SIM | The per-frame object loop keeps a raw `next` pointer while objects act |
| [MIS-10](#mis-10) | crash | H | MIS | Mission event "remove group" loop: use-after-free or endless loop |
| [MIS-13](#mis-13) | crash | H | MIS | Cargo texture key "K" indexes the cargo list with CargoExt = -1 |
| [MIS-22](#mis-22) | crash | H | MIS | CMisUnitsConfig::Reset deletes the radio list without clearing the pointer |
| [MIS-25](#mis-25) | crash | H | MIS | Fixed-size path/name buffers filled with unbounded data strings |
| [MIS-26](#mis-26) | crash | H | MIS | Mission/ MP load messages dereference unresolved network IDs |
| [MIS-34](#mis-34) | crash | H | MIS | FindContactInSector reads the own contact before the null tests |
| [MIS-46](#mis-46) | crash | H | MIS | A condition can insert a transition into the state vector that Process is iterating |
| [MIS-47](#mis-47) | crash | H | MIS | Instances keep a pointer to the class's handle cell, and ~CStateMachineClass frees it |
| [MIS-50](#mis-50) | crash | H | MIS | Key codes from data index sInput::keys[256] without a bound |
| [MIS-52](#mis-52) | crash | H | MIS | PlayAnimIntr: skipping a non-interruptible queue head breaks the list (use after free / double free, leak) |
| [MIS-56](#mis-56) | crash | H | MIS | At DLL unload, CActionsCleanup calls DeleteMe on actions whose code may already be unloaded |
| [MIS-57](#mis-57) | crash | H | MIS | UpdateContact dereferences a leaderless group's null m_pLeader |
| [MIS-58](#mis-58) | crash | H | MIS | g_pHighlighted is never cleared when its contact is deleted (dangling contact into the selection slots) |
| [MIS-59](#mis-59) | crash | H | MIS | m_pClosest[] keeps deleted contacts; MisCmd posts the pointer to the UI |
| [MIS-60](#mis-60) | crash | H | MIS | The sonar-tracking target (CGunTargeting::m_n1c) is a raw contact pointer that deletion does not clear |
| [MIS-64](#mis-64) | crash | H | MIS | Selection holder FindByID results are used unchecked for every unit object, every frame |
| [MIS-65](#mis-65) | crash | H | MIS | CSubTargeting::Init can leave the TDC, selection and gun helpers null; every user dereferences them |
| [MIS-67](#mis-67) | crash | H | MIS | g_pOwnContact is dereferenced unchecked by the contact-creation and closest-contact paths |
| [MIS-68](#mis-68) | crash | H | MIS | Contacts hold raw unit / 3D-holder pointers; their validity rests on every deletion path calling ForgetUnit/RemoveContact |
| [MIS-69](#mis-69) | crash | H | MIS | sUnitContact::Serialize read uses an unterminated stack buffer after a short read |
| [MIS-76](#mis-76) | crash | H | MIS | GetTube/SelectTube can index m_pTubes[-1] when no selected bit is inside the tube count |
| [MIS-77](#mis-77) | crash | H | MIS | Other unchecked engine lookups in the crew AI (lower likelihood) |
| [MP-14](#mp-14) | crash | H | MP | Master::StopThread gives up after 2 s and closes the mutex while the worker thread may still be in Action |
| [MP-17](#mp-17) | crash | H | MP | CMessenger::Send indexes m_streams with an unchecked destination machine |
| [MP-19](#mp-19) | crash | H | MP | Post() re-enters Update() when the queue is full, inside the outer Update's queue walk |
| [MP-21](#mp-21) | crash | H | MP | Exit teardown: ~CMessenger deletes the still-queued messages through vtables of already detached plugins |
| [MP-22](#mp-22) | crash | H | MP | SIDNet::IsNil has different meanings in the client header and in the DLL (reconstruction hazard) |
| [MP-24](#mp-24) | crash | H | MP | CSensorsCtl::Action and UpdateSensorStates do not test m_pSub, m_pRootUnit or m_pCrew |
| [MP-107](#mp-107) | crash | H | MP | The client's message queue and the game-service library are used from two threads without the mutex |
| [MP-112](#mp-112) | crash | H | MP | The download manager is found by ID and cast without a type check; its released ID can be reused |
| [COL-02](#col-02) | crash | H | COL | SH3ColManager::Explode can pass a null AmmoDamageInfo or a null shooter into ApplyDamage |
| [COL-03](#col-03) | crash | H | COL | An Explossive object deletes itself immediately, inside the scene traversal (possible chain-explosion CTD) |
| [COL-07](#col-07) | crash | H | COL | DamageEffects can delete itself inside Action(0), and three callers keep using `this` |
| [COL-12](#col-12) | crash | H | COL | ShipDamageState registers as a hit listener and never unregisters |
| [COL-16](#col-16) | crash | H | COL | CHitListeners::OnHit iterates the live vector |
| [COL-19](#col-19) | crash | H | COL | Explossive::Explode can call RemoveObject on a static object without a grid |
| [COL-21](#col-21) | crash | H | COL | SinkingEffects caches the debris count and can walk off the debris list |
| [COL-24](#col-24) | crash | H | COL | CZonesCtrl(list = 0, flag = true) leaves m_pMesh uninitialised (suspicious) |
| [COL-25](#col-25) | crash | H | COL | VisualDamage::OnHit before the first Action dereferences a null decal |
| [COL-28](#col-28) | crash | H | COL | EnvSim network messages: GetMultiplayerMaster() is unchecked and creates an instance per call; m_pMgr is not initialised (suspicious) |
| [COL-53](#col-53) | crash | H | COL | BirdCtrl uses the player unit and its contact list without NULL tests |
| [COL-58](#col-58) | crash | H | COL | InteriorEffectsManager::PlayRandomEffects trusts the category number and the object pointers |
| [COL-68](#col-68) | crash | H | COL | Particle generators end without parent / owner checks |
| [COL-75](#col-75) | crash | H | COL | Flag uses the shared flag geometry without a NULL test |
| [COL-76](#col-76) | crash | H | COL | FadeObject deletes a parentless object from inside that object's render-controller loop |
| [COL-79](#col-79) | crash | H | COL | Various controllers dereference creation ids / parents / owners unchecked |
| [COL-96](#col-96) | crash | H | COL | ExtAnim name handling and links |
| [COL-100](#col-100) | crash | H | COL | BezierWP numeric/NULL edge cases |
| [UI-12](#ui-12) | crash | H | UI | Localised menu strings are used as printf formats, unchecked for NULL and for the arguments they consume |
| [UI-13](#ui-13) | crash | H | UI | Deleting a menu item leaves dangling global pointers to it (modal item, hover item, tooltip owner) |
| [UI-14](#ui-14) | crash | H | UI | UpdateMenuTooltip dereferences a NULL label text |
| [UI-26](#ui-26) | crash | H | UI | Unchecked engine lookups in the command handlers (crash if the object is absent) |
| [UI-33](#ui-33) | crash | H | UI | Periscope overlay: unchecked menu lookups (m_bar, stern group, handles, recognition page) |
| [UI-35](#ui-35) | crash | H | UI | Page navigation: FindByID results unchecked; Navigate can spin forever |
| [UI-36](#ui-36) | crash | H | UI | Terrain palette: Terrain.act is used unchecked |
| [UI-38](#ui-38) | crash | H | UI | Event camera listener and detector pointers are not cleared on destruction |
| [UI-41](#ui-41) | crash | H | UI | Gun sight: m_items indexed by the gun's ammo index without a bound |
| [UI-42](#ui-42) | crash | H | UI | Map icons indexed by the contact's size class, which can be -1 or come raw from a save |
| [KRN-06](#krn-06) | crash | H | KRN | Answer case 10 sub-object controllers: Create() result used unchecked |
| [KRN-08](#krn-08) | crash | H | KRN | sKeyController::Action key search runs below key 0; equal key times divide by zero |
| [KRN-09](#krn-09) | crash | H | KRN | quaternion and other key controllers with 0 or 1 keys read past their keys; quat cache is NULL |
| [KRN-10](#krn-10) | crash | H | KRN | EngAlloc crashes on allocation failure and returns NULL for size 0 |
| [KRN-12](#krn-12) | crash | H | KRN | geometry stripped to its draw list keeps numFaces with faceIndices/faces = NULL |
| [KRN-34](#krn-34) | crash | H | KRN | TimeCompr: listeners notified while iterating the std::list; negative SetCompr index |
| [KRN-43](#krn-43) | crash | H | KRN | playlist preload thread creates sounds while the main thread uses the same unsynchronised lists |
| [GA-06](#ga-06) | crash | H | GA | Torpedo page Action derefs the torpedo room found in network games without a NULL test |
| [GA-07](#ga-07) | crash | H | GA | Torpedo page network/save form: counts and slot types read from the stream are used unchecked as loop bounds and indices |
| [GA-09](#ga-09) | crash | H | GA | Crew order prompt keeps the raw contact pointer while it is open; closing it reads and posts the pointer |
| [GA-11](#ga-11) | crash | H | GA | Chat range tests dereference g_pOwnContact without a NULL test |
| [GA-17](#ga-17) | crash | H | GA | Interior page keeps its map-view pointer after the page closes; a later ReleaseScreen can call into a deleted view |
| [GB-05](#gb-05) | crash | H | GB | Net results page: FindPlayer result used unchecked in FormatRow (every frame) and Compare |
| [GB-06](#gb-06) | crash | H | GB | Classament/results pages sort row pointers into the vector Fill has just cleared and refilled |
| [GB-17](#gb-17) | crash | H | GB | UZO page keeps a raw pointer into the selected UZO object's data; g_pSubWeapon used unchecked |
| [GB-18](#gb-18) | crash | H | GB | Help text item keeps a pointer to a section freed by a language reload; NULL sections when the help file is missing |
| [GC-03](#gc-03) | crash | H | GC | RayTracedHalo::m_pLight is uninitialised until the first Action; BeforeRender writes through it |
| [GC-11](#gc-11) | crash | H | GC | EnvColors lookups dereference an empty weather list |
| [GD-07](#gd-07) | crash | H | GD | CFollowPathMonitor keeps a raw IFollowPath pointer; Freeze/GoNow may call a deleted FollowPath |
| [GD-09](#gd-09) | crash | H | GD | MechShocksPendulum / ShocksCollision keep raw pointers to the boat's mechanics and collision manager; the unregister can be skipped |
| [GD-15](#gd-15) | crash | H | GD | CommandForward can recurse without end when a forwarding chain loops |
| [GD-16](#gd-16) | crash | H | GD | FreeMove: jump-to-object reads the reference object's geometry unchecked and keeps it as a raw pointer |
| [GD-19](#gd-19) | crash | H | GD | Map materials are used without NULL tests (missing Maps.cfg entries or unloadable TGAs crash the map) |
| [GD-21](#gd-21) | crash | H | GD | movietex NO_PRELOAD modes give the texture the raw decoded frame buffer, which can be smaller than the texture (over-read) and has a different row pitch |
| [GD-23](#gd-23) | crash | H | GD | GameLobbyRemote::OnMessage stops the link from inside the link's own message callback |
| [GD-24](#gd-24) | crash | H | GD | RotSpring keeps a raw pointer to its target object across frames |
| [GE-11](#ge-11) | crash | H | GE | MenuSound dereferences a failed CreateSoundSource |
| [GE-13](#ge-13) | crash | H | GE | SdAmbient's local rain test uses the player unit without a NULL test |
| [GE-15](#ge-15) | crash | H | GE | the MP3 frame reader can move its read position past the valid data (memmove underflow) |
| [GE-20](#ge-20) | crash | H | GE | vertex/pixel shader Load dereferences the error buffer that D3DXAssembleShader may not create |
| [GE-24](#ge-24) | crash | H | GE | gliReadTGA: integer overflow of the pixel allocation, unchecked allocations, NULL pixels for empty images |
| [GE-29](#ge-29) | crash | H | GE | A ship's hydrophone target keeps a raw pointer to a child effect's sound (SonarTarget) |
| [MIS-78](#mis-78) | crash | E | MIS | The hydrophone station keeps a raw pointer to its last target unit after the unit is deleted |
| [MIS-79](#mis-79) | crash | E | MIS | The hydrophone station reads SonarCtl::m_pBest after the sonar target it points to was freed in the same frame |

### A: hang (27)

| ID | Kind | Conf | Area | Title |
|---|---|---|---|---|
| [SH3A-01](#sh3a-01) | hang | E | SH3A | Log paging loops never end when one message is taller than the text box (hang) |
| [SH3B-40](#sh3b-40) | hang | E | SH3B | A modal message box swallows WM_QUIT: closing the window while a prompt is open leaves the process running |
| [SH3B-42](#sh3b-42) | hang | E | SH3B | Multiplayer start barrier waits forever |
| [SIM-104](#sim-104) | hang | E | SIM | CSimAIFightNet::SerializeState read loop never ends on a short stream (hang + allocation per turn) |
| [SIM-114](#sim-114) | hang | E | SIM | wpn_Cannon ballistics: degree clamp applied to radians, unbounded bisection |
| [MIS-11](#mis-11) | hang | E | MIS | Waypoint loop to itself (or a loop of coincident waypoints) hangs the mission engine |
| [MP-09](#mp-09) | hang | E | MP | CReplayMux::Write trusts the message length words: a zero length hangs; a short packet uses an uninitialised length |
| [MP-10](#mp-10) | hang | E | MP | A NaN chunk time in a save makes the load's fast-forward (Sync) loop forever |
| [COL-20](#col-20) | hang | E | COL | RestrictMovement hangs with a zero or negative radius |
| [COL-30](#col-30) | hang | E | COL | Rain's DropsNumber is not bounded against the fixed 2000-drop array |
| [COL-62](#col-62) | hang | E | COL | CSensorData sweep loops forever when SweepPeriod is 0 |
| [COL-70](#col-70) | hang | E | COL | property.dll record parsing trusts the record sizes (hang and overflow) |
| [UI-01](#ui-01) | hang | E | UI | CNetChat::Action hangs (or reads freed memory) once the chat text reaches 64 KB |
| [KRN-46](#krn-46) | hang | E | KRN | SdMusic: an unchecked CreateThread means an endless wait; "loaded" is published before "owned" |
| [GC-08](#gc-08) | hang | E | GC | UpdateTime hangs when UpdateTime is 0, negative or too small for the time of day |
| [GD-17](#gd-17) | hang | E | GD | NavMap: a zoom level below 1 (or PixPerUnit 0) makes the fine grid loop forever |
| [SH3A-40](#sh3a-40) | hang | H | SH3A | RecoverCrew can loop forever with fractional hit points |
| [SH3B-41](#sh3b-41) | hang | H | SH3B | A nested message box makes the outer one invisible but still modal (hang until Escape) |
| [MIS-35](#mis-35) | hang | H | MIS | Log book load/save show a modal MessageBox per unknown entry |
| [MP-106](#mp-106) | hang | H | MP | Barrier waits: release depends on self-delivery and a valid clock; no timeout (could not settle) |
| [MP-203](#mp-203) | hang | H | MP | A bad TCP length word stalls the client forever and suppresses its own timeout |
| [MP-206](#mp-206) | hang | H | MP | Joining a LAN session blocks the game thread in connect() |
| [UI-25](#ui-25) | hang | H | UI | SubCmd::NextGunCamera can loop forever; m_gunCamera is not set by the constructor |
| [UI-40](#ui-40) | hang | H | UI | Intro movie: a graph error or abort never ends the playback loop; COM is not uninitialised on the no-VMR9 path |
| [KRN-11](#krn-11) | hang | H | KRN | sBiCubicEvaluator::ComputeMeshNormals iterates without an iteration cap |
| [GA-14](#ga-14) | hang | H | GA | GetCompassName can loop forever on a huge negative or -infinite heading |
| [GB-07](#gb-07) | hang | H | GB | Host start: StartGame is re-run every frame while the game info says "starting" and Command(6) fails |

### A: corruption (112)

| ID | Kind | Conf | Area | Title |
|---|---|---|---|---|
| [SH3A-02](#sh3a-02) | corruption | E | SH3A | SetCampaignDate writes m_compCrew[-1][-1] when the boat has no station for qualification 0x2b or 3 |
| [SH3A-03](#sh3a-03) | corruption | E | SH3A | CNetText::Serialize reads an unbounded length from the network into m_text[1000] |
| [SH3A-04](#sh3a-04) | corruption | E | SH3A | CNetSettings::FillSession overflows the session description (mission path into 0x40 bytes) |
| [SH3A-05](#sh3a-05) | corruption | E | SH3A | PageFinal::FillResults appends objective lines into two 200-byte buffers without a bound |
| [SH3A-12](#sh3a-12) | corruption | E | SH3A | InitQualificationFlags writes a byte at an offset taken from the crew file |
| [SH3A-17](#sh3a-17) | corruption | E | SH3A | CMenuProgressBar copies its caption into a fixed 0x19-byte buffer; NULL text leaves the pointer uninitialised |
| [SH3A-27](#sh3a-27) | corruption | E | SH3A | Attack map tube names: fixed 6 entries, loop bound is the boat's tube count |
| [SH3A-29](#sh3a-29) | corruption | E | SH3A | PageComMain reads user.dat records with strcpy (no terminator guaranteed) |
| [SH3A-36](#sh3a-36) | corruption | E | SH3A | Several menu flotilla tables hold 8 entries while the data allow 10 (or any number) |
| [SH3A-50](#sh3a-50) | corruption | E | SH3A | ResetCrewState / SetCampaignMode delete crew members that could not be placed in port |
| [SH3A-51](#sh3a-51) | corruption | E | SH3A | FillSecondOfficer overwrites the hurt officer of post 2 when the first move is refused |
| [SH3A-61](#sh3a-61) | corruption | E | SH3A | Reconstruction views smaller than their real use (latent, ours) |
| [SH3B-02](#sh3b-02) | corruption | E | SH3B | Deleting a replay leaves stale list entries: the next delete or play hits the wrong replay |
| [SH3B-05](#sh3b-05) | corruption | E | SH3B | Load-career list overflows m_saveLines[patrol][50] above 50 saves per patrol |
| [SH3B-08](#sh3b-08) | corruption | E | SH3B | Loading a career save changes career state and game mode before the load can fail |
| [SH3B-15](#sh3b-15) | corruption | E | SH3B | ListCareers: getcwd into a smaller buffer; cwd not restored on one path |
| [SH3B-25](#sh3b-25) | corruption | E | SH3B | ResetCrewSlots writes m_compCrew[-1][-1] when the paired crew station is missing |
| [SH3B-39](#sh3b-39) | corruption | E | SH3B | Shell page indexes past m_288[4] and m_300[-1] |
| [SH3B-49](#sh3b-49) | corruption | E | SH3B | Single-mission load list: unbounded file name copy, and ".sav" matched anywhere in the name |
| [SIM-09](#sim-09) | corruption | E | SIM | obj_Extensible / obj_Snorkel register at sub+0x4A0 + type*4 with the data's type unbounded |
| [SIM-10](#sim-10) | corruption | E | SIM | obj_Sensor registers at m_apSensors[Type] with the data's type unbounded |
| [SIM-108](#sim-108) | corruption | E | SIM | Saving the bomb's state releases it again (bomb-bay count decremented twice) |
| [SIM-110](#sim-110) | corruption | E | SIM | The ammunition slot table has no overflow handling (slot 1024 aliases the next global) |
| [SIM-111](#sim-111) | corruption | E | SIM | amun_Torpedo::Init clamps the speed index to m_nSpeeds instead of m_nSpeeds - 1 |
| [SIM-210](#sim-210) | corruption | E | SIM | Counts read from data files (mods) are not bounded against the fixed CGameInfo tables |
| [SIM-211](#sim-211) | corruption | E | SIM | CGameInfo::Serialize trusts the tube counts and the boat type in the save; unused compartments write index -1 |
| [SIM-213](#sim-213) | corruption | E | SIM | UpdateRenownInPatrol has no bound on the sunk-ship list and copies names with strcpy |
| [SIM-214](#sim-214) | corruption | E | SIM | The per-class lists read from Patrols.cfg are not bounded |
| [SIM-218](#sim-218) | corruption | E | SIM | LoadCrewHeads overflows the SHeadSet tables and leaks find handles |
| [MIS-14](#mis-14) | corruption | E | MIS | Side values outside 0..2 write past 3-element arrays |
| [MIS-37](#mis-37) | corruption | E | MIS | Editor-side SimData copies and saves (not used by sh3.exe in normal play) |
| [MIS-45](#mis-45) | corruption | E | MIS | FakeActionCtl: a refused registration leaves a deleted action in the local map, and the next entry of the same name writes into it |
| [MIS-49](#mis-49) | corruption | E | MIS | SayNumber: strncpy of the prefix without a terminator, then writes after strlen into name[64] |
| [MP-01](#mp-01) | corruption | E | MP | CPageRecord::Parse copies network strings into 16- and 64-byte fields without bounds (heap overflow) |
| [MP-02](#mp-02) | corruption | E | MP | PollConnecting copies the 0x31-byte lobby session name into a 0x21-byte field; the session count has no bound |
| [MP-03](#mp-03) | corruption | E | MP | CReplayWriter::Save reports success when no file is open, so a later save writes an empty .sav over the old one |
| [MP-04](#mp-04) | corruption | E | MP | Saves are written in place and in pieces: a failure leaves a destroyed or mixed save set |
| [MP-05](#mp-05) | corruption | E | MP | A failed .isf open, a failed save.tmp reopen, or a failed save.tmp create silently ends the mission's recording |
| [MP-06](#mp-06) | corruption | E | MP | When CPageModeB::Run fails, the mission runs on in "load" mode 3 (units inactive, saves impossible) |
| [MP-104](#mp-104) | corruption | E | MP | OnDeleteBarrier clears m_Barriers[id] with an unchecked or uninitialised id on a bad message |
| [MP-105](#mp-105) | corruption | E | MP | OnReceive_PlayerPing stores through m_Players[-1] for an unknown id |
| [MP-108](#mp-108) | corruption | E | MP | CFileMessage::OnReceive uses the peer-supplied file name as a path (traversal, delete/overwrite) |
| [MP-111](#mp-111) | corruption | E | MP | OnFile/SetStatus index the per-file slot vector with an unchecked machine number |
| [MP-113](#mp-113) | corruption | E | MP | CLobbyLan leaves m_nSocket uninitialised when Init or Login fails; the destructor closes a random handle |
| [MP-202](#mp-202) | corruption | E | MP | Off-by-one bounds in the server's player table and result list (latent) |
| [COL-04](#col-04) | corruption | E | COL | Loading a save made with other zone data overflows the zone-state array |
| [COL-05](#col-05) | corruption | E | COL | The per-zone network buffer is sized with an 8-bit count |
| [COL-18](#col-18) | corruption | E | COL | The static-object grid builder writes one entry past its array when it fills up |
| [COL-26](#col-26) | corruption | E | COL | VisualDamage decals grow without bound, and their 8- and 16-bit indices wrap |
| [COL-57](#col-57) | corruption | E | COL | InteriorEffectsManager::PlayRandom out-of-bounds writes for large counts |
| [COL-59](#col-59) | corruption | E | COL | FastParticleGenerator writes vertex index -1 when MaxParticles <= 0 |
| [COL-80](#col-80) | corruption | E | COL | InteriorSMProxy copies compartment names into a 64-byte static |
| [UI-03](#ui-03) | corruption | E | UI | CCamUserData::Action links its list node into a local variable; the destructor later writes into a dead stack slot |
| [UI-04](#ui-04) | corruption | E | UI | KeyCmd::LoadConfig checks the key table bound once per command, not once per key |
| [UI-05](#ui-05) | corruption | E | UI | MenuListBox::InsertItem shifts one slot past the end of the item array |
| [UI-08](#ui-08) | corruption | E | UI | MenuEditBox::SetText/SetTextID/SetTextEx/SetTextIDEx leave the text unterminated |
| [UI-09](#ui-09) | corruption | E | UI | Captain's log edit box: m_maxLen is forced to 1014 whatever buffer the menu ini allocated |
| [UI-10](#ui-10) | corruption | E | UI | DrawScrambledText's 52-byte stack buffer and the 64-byte, unterminated horizontal list items |
| [UI-15](#ui-15) | corruption | E | UI | CDial::Load uses uninitialised locals when Dials.cfg keys are missing, and overflows snd[128] |
| [UI-19](#ui-19) | corruption | E | UI | CCameraManager: camera index from cameras.dat unbounded; two off-by-one reads past the camera table |
| [KRN-03](#krn-03) | corruption | E | KRN | sGeometry copy constructor allocates texCoords * 8 but copies * 12 (heap overflow) |
| [KRN-20](#krn-20) | corruption | E | KRN | CIniFile::FindSection returns a section with a different name on a hash collision |
| [KRN-22](#krn-22) | corruption | E | KRN | CreateIniData returns early without fclose, and leaves an empty file object that SaveFile writes back |
| [KRN-31](#krn-31) | corruption | E | KRN | CDatRead::ReadString writes dst[-1] at the end of the stream |
| [KRN-44](#krn-44) | corruption | E | KRN | SdMusic destructor waits at most 3 s for the loader thread, then frees what the thread writes |
| [GA-05](#ga-05) | corruption | E | GA | Torpedo slot texts: 50-byte rows overflowed by the "no crew" reload text and by fore-rack rows 18/19 |
| [GA-13](#ga-13) | corruption | E | GA | Net game settings OK: themap.map write result ignored; a mission with 0 human slots sets the session maximum to "0" |
| [GB-01](#gb-01) | corruption | E | GB | Session room: a peer's boat name is read into the 16-byte player record with ReadString (up to 255 bytes) |
| [GC-09](#gc-09) | corruption | E | GC | FindSkyTextures / FindSkyEntries can return hi = 13 (one past the 13-entry Sky table) |
| [GD-18](#gd-18) | corruption | E | GD | DrawAttackView writes the spread fan into `float pts[6][3]` for every selected tube, without a bound |
| [SH3A-37](#sh3a-37) | corruption | H | SH3A | Captain's-log edit text and small text buffers (minor) |
| [SH3A-47](#sh3a-47) | corruption | H | SH3A | Barracks pool list views index m_614[32] and the pool arrays past their ends |
| [SH3B-06](#sh3b-06) | corruption | H | SH3B | A missing .sav file gives uninitialised dates: garbage list text and random deletion of saves |
| [SH3B-09](#sh3b-09) | corruption | H | SH3B | Deleting a completed patrol leaves the save files of the later patrols |
| [SH3B-12](#sh3b-12) | corruption | H | SH3B | Patrol list label sprintf into 28 bytes from a localized format |
| [SH3B-13](#sh3b-13) | corruption | H | SH3B | U-boat aces page writes the player row past the ace tables when UboatAces.cfg has 40 entries |
| [SH3B-19](#sh3b-19) | corruption | H | SH3B | Museum GetCategory strcpy of a localized string into 20 bytes |
| [SH3B-26](#sh3b-26) | corruption | H | SH3B | Boat config lookups not found: g_subAmmoCfg[-1] / [12] |
| [SIM-13](#sim-13) | corruption | H | SIM | unit_Ship / unit_Submarine copy constructors share the engines' owned arrays (double free if a started unit is cloned) |
| [SIM-17](#sim-17) | corruption | H | SIM | cmdr_AIUnit::Init links m_List into s_p45988 without unlinking (suspicious) |
| [MP-12](#mp-12) | corruption | H | MP | The player count read from the .nop file has no bounds |
| [MP-13](#mp-13) | corruption | H | MP | Normal game messages dispatched during a save go into the .isf and are missing from save.tmp from then on |
| [MP-16](#mp-16) | corruption | H | MP | CIDManager::ReleaseID accepts unused, already released or out-of-range ids (free-list corruption, duplicate ids) |
| [MP-18](#mp-18) | corruption | H | MP | CMessenger::Update throws away whole received packets while the queue holds 10000 messages |
| [MP-20](#mp-20) | corruption | H | MP | Messages bigger than an empty 0x3FF-byte stream are silently dropped |
| [MP-116](#mp-116) | corruption | H | MP | OnSetBarrier: m_Sources[8] has no bound on m_nSources |
| [MP-117](#mp-117) | corruption | H | MP | Unbounded strcpy of library or server strings into fixed client fields |
| [MP-207](#mp-207) | corruption | H | MP | CGSSocket::Open keeps a closed handle after a bind failure |
| [COL-06](#col-06) | corruption | H | COL | A received damage-state message can be read into a buffer sized for the local zone count |
| [COL-69](#col-69) | corruption | H | COL | ParticleGenerator pool sizing can produce 0 elements and write before the block |
| [COL-72](#col-72) | corruption | H | COL | CPropertyProp / CInstanceProp: unterminated names and leaked pending references |
| [COL-97](#col-97) | corruption | H | COL | AnimationObjectClass::Load and Play's record walk trust the data |
| [COL-99](#col-99) | corruption | H | COL | Dial value table index and zero ranges |
| [UI-22](#ui-22) | corruption | H | UI | CMapWaypoint::Load appends to the points ReadUnit already shares with the unit; CopyToUnit then frees waypoints those points still use (unsettled) |
| [UI-23](#ui-23) | corruption | H | UI | Map mark labels: sprintf of the localised "Mark %d" into m_label[0x14] |
| [UI-29](#ui-29) | corruption | H | UI | SendContactReport appends one line per contact into text[0x2000] without a bound |
| [UI-30](#ui-30) | corruption | H | UI | Save messages: payload fields not initialised before a read that can fail |
| [UI-43](#ui-43) | corruption | H | UI | LoadMapMaterials: unbounded %s into tga[260], and stale values when a key is missing |
| [UI-44](#ui-44) | corruption | H | UI | Loading page: strcpy of the mission path into path[0x200]; briefing copy unterminated |
| [UI-46](#ui-46) | corruption | H | UI | Command and context names copied into fixed buffers without a bound |
| [KRN-14](#krn-14) | corruption | H | KRN | cAnswer::Load passes the previous chunk's data to Answer for a 0-size chunk |
| [KRN-23](#krn-23) | corruption | H | KRN | big-file index keyed only by name hash: lookups can return another file |
| [KRN-47](#krn-47) | corruption | H | KRN | SdSpeechCtl copies the 0x104-byte voice path into a 0x100 field |
| [KRN-60](#krn-60) | corruption | H | KRN | wolfpack marker list keeps raw CUnit pointers for the whole scene; PlaceOne writes through them |
| [KRN-62](#krn-62) | corruption | H | KRN | fixed-length compares on strings that may be shorter |
| [GA-10](#ga-10) | corruption | H | GA | Net sync page releases its MessageNet ID on every Refresh without marking it nil (double release corrupts the ID free list) |
| [GB-16](#gb-16) | corruption | H | GB | Session room and LAN lobby read player/session records the master has just freed |
| [GD-11](#gd-11) | corruption | H | GD | AxisRotation: "Axe" is clamped with `> 3`, so Axe = 3 indexes past the 3-float arrays (one of them a stack write) |
| [GE-05](#ge-05) | corruption | H | GE | unbounded path copies for sound files |
| [SH3A-62](#sh3a-62) | corruption | E | SH3A | A career save at sea in the first patrol shows the departure point of the memory before the career records |
| [SH3A-63](#sh3a-63) | corruption | E | SH3A | CGameInfo never initialises the departure point; career records and Careers.cfg get heap garbage |
| [SH3A-64](#sh3a-64) | corruption | E | SH3A | CGameInfo leaves more members uninitialised: crew flags 22-65 (saved to the .sav), the career-change and quit-after-save flags, the current port |

### A: leak (21)

| ID | Kind | Conf | Area | Title |
|---|---|---|---|---|
| [SH3B-18](#sh3b-18) | leak | E | SH3B | Museum leaks the side table on every visit |
| [SIM-207](#sim-207) | leak | E | SIM | CMsgList::Insert decrements m_count twice: message nodes leak and survive a reload |
| [SIM-227](#sim-227) | leak | E | SIM | PurgeForests skips the forest after each one it frees |
| [MIS-20](#mis-20) | leak | E | MIS | Unresolvable trigger names make an event's trigger list grow every logic step |
| [MIS-23](#mis-23) | leak | E | MIS | Failed quick-mission generation leaks the whole campaign and its network IDs |
| [MP-08](#mp-08) | leak | E | MP | CPageModeA::Abort does not Reset: the .rep stays open and the recorder stays the messenger's transport |
| [MP-115](#mp-115) | leak | E | MP | StartLan overwrites m_pLan without releasing the previous helper lobby |
| [COL-81](#col-81) | leak | E | COL | Label never finds its cached entry (leak and repeated ini parsing) |
| [KRN-55](#krn-55) | leak | E | KRN | CDrawingObject destructor does not free its children |
| [GD-01](#gd-01) | leak | E | GD | FollowPath's target object "CameraTarget#" is never deleted: a hidden object, its FollowPath and its message monitor leak for every event-camera event |
| [GD-02](#gd-02) | leak | E | GD | FollowPath re-initialisation adds another CFollowPathMsgMonitor each time |
| [GE-06](#ge-06) | leak | E | GE | with no usable sound device every SoundSource retries DirectSound creation every frame |
| [MIS-71](#mis-71) | leak | H | MIS | HandleMessage replaces g_pOwnContact without deleting the old one; any received "local" contact becomes the own boat |
| [MP-118](#mp-118) | leak | H | MP | Received 0x64 messages pile up without limit while the messenger does not pump the client |
| [MP-205](#mp-205) | leak | H | MP | When the LAN list is full, a 65th session is re-announced every second |
| [GB-11](#gb-11) | leak | H | GB | Session page registers itself as a MessageNet object on every open and never releases the id |
| [GB-13](#gb-13) | leak | H | GB | Multiplayer main page: a failed Ubi.com connect leaves m_shutdown false (session and listener kept after Back) |
| [GE-14](#ge-14) | leak | H | GE | scene-start (dt == 0) re-creation does not free the previous controllers (unsettled) |
| [MP-119](#mp-119) | leak | E | MP | CMessenger::Post leaks a message it refuses because the queue stays full |
| [UI-49](#ui-49) | leak | E | UI | ShowRadioMessage leaks its text buffer when there is no player unit |
| [A4-CPK-01](#a4-cpk-01) | leak | E | KRN | Stiebler patrol grid: a short patrol order is replaced without freeing the old string (ours) |

### A: wrong (31)

| ID | Kind | Conf | Area | Title |
|---|---|---|---|---|
| [SH3A-30](#sh3a-30) | wrong | E | SH3A | SaveScreenshot writes BMP rows without the 4-byte row padding |
| [SH3A-32](#sh3a-32) | wrong | E | SH3A | SendGameMessage leaves *result uninitialised when the page is missing |
| [MIS-29](#mis-29) | wrong | E | MIS | Invalid dates make the date helpers use an uninitialised FILETIME |
| [MIS-32](#mis-32) | wrong | E | MIS | Air strike crew modifier indexed by an unbounded crew rating |
| [MIS-36](#mis-36) | wrong | E | MIS | Latent: side-change dates record the end date twice, never the start date |
| [MIS-74](#mis-74) | wrong | E | MIS | Reconstruction naming errors in MisContacts.h and the docs (ours, no code effect) |
| [MP-11](#mp-11) | wrong | E | MP | CReplayReader::GetChunkTime returns the offset for both outputs (no effect today) |
| [COL-11](#col-11) | wrong | E | COL | Bad Zones.cfg values produce inf/NaN damage and accept invalid fathers |
| [UI-07](#ui-07) | wrong | E | UI | Ease() indexes g_MenuEaseKeys far out of bounds after a long frame |
| [GA-16](#ga-16) | wrong | E | GA | Torpedo page: closing it during a drag can leave the drag flag set |
| [GC-14](#gc-14) | wrong | E | GC | ShipWakeRender leaves depth test, blend and alpha state changed when its vertex program failed |
| [GE-19](#ge-19) | wrong | E | GE | utl::IntersectBBwithBB uses B's local centre in place of A's world centre (latent) |
| [GE-23](#ge-23) | wrong | E | GE | SetColorMask enables alpha writes for mask bit 2 (blue) |
| [GE-26](#ge-26) | wrong | E | GE | CDrawing's constructor leaves the render offset uninitialised (latent) |
| [GE-27](#ge-27) | wrong | E | GE | QuatToColor turns NaN components into a set top bit of the packed colour |
| [SH3A-31](#sh3a-31) | wrong | H | SH3A | Media keys 0xB0 / 0xB1 land in the mouse-look slots of keys[] |
| [SH3A-45](#sh3a-45) | wrong | H | SH3A | m_2624 (torpedo hits at the last morale update) never initialised or reset |
| [SH3B-04](#sh3b-04) | wrong | H | SH3B | Replay Play switches the multiplayer master to replay mode before steps that can fail |
| [MIS-33](#mis-33) | wrong | H | MIS | Air strike placement divides by the base-target distance |
| [MIS-55](#mis-55) | wrong | H | MIS | After a CActionRegister scope ends, its names stay in the registry and block re-registration |
| [MP-204](#mp-204) | wrong | H | MP | LAN session replies with absurd player counts pass the check |
| [MP-208](#mp-208) | wrong | H | MP | The link service reports a disconnect twice and treats a full send buffer as a disconnect (ubi.com path) |
| [COL-98](#col-98) | wrong | H | COL | FastParticleGenerator vertex-program constants partly uninitialised |
| [UI-48](#ui-48) | wrong | H | UI | CMenuStrings language reload compares old text pointers into a freed ini |
| [GD-14](#gd-14) | wrong | H | GD | Optical: message 0xCE48E01F sets the zoom unclamped; a zero zoom divides the field of view by 0 |
| [GD-25](#gd-25) | wrong | H | GD | RotSpring normalises a zero vector when the target point is at the camera position |
| [GE-12](#ge-12) | wrong | H | GE | Map() divides by zero when an engine reports a zero maximum speed |
| [GE-21](#ge-21) | wrong | H | GE | OptimizeIndices records face numbers as 16-bit values |
| [GE-22](#ge-22) | wrong | H | GE | SetStageState reads past ArgSource[5] for argument codes 5..15 |
| [GE-28](#ge-28) | wrong | H | GE | numeric edges of the Math helpers (NaN or untouched outputs) |

## Category B: fixes with gameplay effect

The behaviour review of these entries is [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md): 89 stay visible fixes with a switch, 10 are kept as is (not a bug / probably intended), 41 are not player-visible and are fixed as category A. Each entry carries a "Behaviour review" line.

### B: crash (7)

| ID | Kind | Conf | Area | Title |
|---|---|---|---|---|
| [SH3A-10](#sh3a-10) | crash | E | SH3A | No flotilla available at the career date ends the game with exit(0) (silent quit, nothing saved) |
| [SH3A-20](#sh3a-20) | crash | E | SH3A | g_subAmmoCfg lookup result and the year row used without checks |
| [COL-14](#col-14) | crash | E | COL | CShipDamageState::HasFlooding has an inverted null test |
| [COL-84](#col-84) | crash | E | COL | AnimationControl::SetSpeed tests the controller's own name |
| [UI-32](#ui-32) | crash | E | UI | MenuItem::HitTest uses the focused item's position, not its own |
| [GE-07](#ge-07) | crash | E | GE | a sinking ship's hydrophone clean-up tests the wrong SonarTarget (orphaned propeller loop) and frees a sound others may still hold |
| [SH3B-16](#sh3b-16) | crash | H | SH3B | Museum: changing the side keeps category 0 without matching it to the list; sides without warships/merchants index an empty list |

### B: hang (2)

| ID | Kind | Conf | Area | Title |
|---|---|---|---|---|
| [SH3A-54](#sh3a-54) | hang | E | SH3A | Medal hit-point bonus wiped by the quarters clamp; recovery needs exact float equality |
| [MIS-21](#mis-21) | hang | E | MIS | Radio message file: last line read twice; endless loop on a read error |

### B: corruption (16)

| ID | Kind | Conf | Area | Title |
|---|---|---|---|---|
| [SH3A-08](#sh3a-08) | corruption | E | SH3A | Career history shows the sunk ships of the wrong record; flotilla list buffer can overflow |
| [SH3A-09](#sh3a-09) | corruption | E | SH3A | ReloadCareerState scans m_transfers past its 10 entries; the newest flotilla can be dropped |
| [SH3A-19](#sh3a-19) | corruption | E | SH3A | Departure point taken from past the end of the flotilla's base table |
| [SH3A-24](#sh3a-24) | corruption | E | SH3A | ArrangeCrewForSide swaps empty officer records with record 10 (moves H.sie record-1 state) |
| [SH3A-43](#sh3a-43) | corruption | E | SH3A | MoveToCareer mishandles "append at end" (pos = -1): the dismissed man lands in the wrong pool slot |
| [SH3A-44](#sh3a-44) | corruption | E | SH3A | ReturnOfficer empties the officer post before the "pool full" check |
| [SH3B-36](#sh3b-36) | corruption | E | SH3B | InitRoom stores the fore extra reserve torpedoes at the wrong index (harmless with stock tables; corrupts the flotilla index with some mod tables) |
| [SIM-208](#sim-208) | corruption | E | SIM | CMsgList::Save writes the first pending message for every index |
| [SIM-221](#sim-221) | corruption | E | SIM | One-line text is limited to 127 characters (char length), and the line table can overflow |
| [MIS-19](#mis-19) | corruption | E | MIS | Tonnage objective saves its target as the current tonnage |
| [COL-60](#col-60) | corruption | E | COL | SensorData type counters go out of step and out of bounds |
| [COL-65](#col-65) | corruption | E | COL | CRadarView::AddContact lets the contact count pass 10 |
| [COL-92](#col-92) | corruption | E | COL | ShellCounter decrements a counter it did not increment |
| [UI-34](#ui-34) | corruption | E | UI | Periscope target name sprintf'd into a 32-byte text slot |
| [UI-47](#ui-47) | corruption | E | UI | Gui dials: tube loops not bounded to the six tube slots; the wire-guided test always uses tube -1 |
| [GA-02](#ga-02) | corruption | E | GA | Torpedo room in port: several drag/drop swaps write to the wrong m_28 entry, so the patrol starts with a different loadout than the one shown |

### B: leak (3)

| ID | Kind | Conf | Area | Title |
|---|---|---|---|---|
| [SIM-113](#sim-113) | leak | E | SIM | The dud effect is spawned on every sub-step while the torpedo touches a hull |
| [UI-11](#ui-11) | leak | E | UI | MenuListBox: RemoveItem leaks type-2 strings; Grow(0) leaks and lists of 0-1 slots never grow; AddItem(NULL) crashes |
| [COL-67](#col-67) | leak | H | COL | AnimationControl Message 3 frees animations but leaves their cloned controllers linked |

### B: wrong (113)

| ID | Kind | Conf | Area | Title |
|---|---|---|---|---|
| [KRN-70](#krn-70) | wrong | E | KRN | A successful device reset makes sh3.exe quit (alt-tab in full screen) |
| [SH3A-11](#sh3a-11) | wrong | E | SH3A | Career menu calendar animation never reaches 29 February |
| [SH3A-21](#sh3a-21) | wrong | E | SH3A | R01 radar name read without the "found" test that H01 has |
| [SH3A-22](#sh3a-22) | wrong | E | SH3A | Start-of-career date, renown and boat taken from the wrong starting-date entry |
| [SH3A-25](#sh3a-25) | wrong | E | SH3A | MarkPromotions crew-class limits look inverted (and use NrMinOff for petty officers) |
| [SH3A-33](#sh3a-33) | wrong | E | SH3A | LoadMenus reads the progress bar's "Dir" from the main menu ini, not the page's file |
| [SH3A-34](#sh3a-34) | wrong | E | SH3A | AdvanceCareerDays counts port days that were refused |
| [SH3A-39](#sh3a-39) | wrong | E | SH3A | RecoverCrew's DC loop starts at record 109 instead of 107 |
| [SH3A-41](#sh3a-41) | wrong | E | SH3A | BalanceTake tests cats[k] (target index) instead of the source category |
| [SH3A-42](#sh3a-42) | wrong | E | SH3A | SwapCrew passes a record index where GetCategoryUsed expects a slot index |
| [SH3A-48](#sh3a-48) | wrong | E | SH3A | Barracks UI quirks (portrait frames, course icons, RWR picture, m_guns[6..7], dead message) |
| [SH3A-52](#sh3a-52) | wrong | E | SH3A | UpdateWatch passes an uninitialised counts[12] to RebalanceRecovering |
| [SH3A-53](#sh3a-53) | wrong | E | SH3A | Officer drag and drop tests the post index as a compartment index |
| [SH3A-55](#sh3a-55) | wrong | E | SH3A | Hiring is free once renown is 0 or negative |
| [SH3A-56](#sh3a-56) | wrong | E | SH3A | Promotion PO -> officer leaves the old station in the new officer record's id |
| [SH3A-59](#sh3a-59) | wrong | E | SH3A | Repair of the second unit of duplicate equipment writes the first unit's slot |
| [SH3B-07](#sh3b-07) | wrong | E | SH3B | Load-career page copies the medals of the wrong patrol (list row used as patrol index) |
| [SH3B-10](#sh3b-10) | wrong | E | SH3B | Delete confirmation text chosen by comparing a patrol index with the row count |
| [SH3B-23](#sh3b-23) | wrong | E | SH3B | Transfer stores both departure coordinates into DeparturePointLong (wrong element, latitude never updated) |
| [SH3B-27](#sh3b-27) | wrong | E | SH3B | Default conning tower at career start is looked up with a 1939-based row |
| [SH3B-29](#sh3b-29) | wrong | E | SH3B | Buying a flak gun for slot 2 mounts and charges it twice, after a single renown check |
| [SH3B-30](#sh3b-30) | wrong | E | SH3B | Emblem is changed before the renown test: a refused purchase still gives the emblem |
| [SH3B-33](#sh3b-33) | wrong | E | SH3B | Boat-class info box decodes VIIC/41 and VIIC/42 from the wrong characters |
| [SH3B-37](#sh3b-37) | wrong | E | SH3B | Torpedo room hides slot frame m_228[0] instead of showing the fore extra-reserve group |
<!-- | [SIM-06](#sim-06) | wrong | E | SIM | cmdr_AIShip::vf39 gives up the ship when wet zones total 80% Flotability, however little water each holds | (withdrawn: probably intended) -->
| [SIM-07](#sim-07) | wrong | E | SIM | cmdr_AIFight::Engage tests the flare distance with the x coordinate twice |
| [SIM-08](#sim-08) | wrong | E | SIM | cmdr_AIShip::vf32 role 2 ("hunt with a waiting leader") can never be chosen |
| [SIM-14](#sim-14) | wrong | E | SIM | obj_Hydro with one hydro point has no "point height" (q[0] = 0): buoyancy jumps from surfaced to submerged |
| [SIM-101](#sim-101) | wrong | E | SIM | Cannon fire message: the client takes every muzzle's direction from slot 0 |
| [SIM-209](#sim-209) | wrong | E | SIM | CheckShipsInRange / CheckContactDistance test the damage pointers instead of the damage values |
| [SIM-226](#sim-226) | wrong | E | SIM | The navigation-map zoom levels are not sorted correctly |
| [MIS-17](#mis-17) | wrong | E | MIS | Quick-mission generation never loads the scripted campaign layer (file name typo) |
| [MIS-18](#mis-18) | wrong | E | MIS | Mission time triggers on a later day fire at once, past ones never |
| [MIS-28](#mis-28) | wrong | E | MIS | Mission engine skips the object after one it deleted (and the initial fast-forward of the next group) |
| [MIS-30](#mis-30) | wrong | E | MIS | CRandomUnitGroup / CUnitNamesMap name bookkeeping matches by hash only |
| [MIS-31](#mis-31) | wrong | E | MIS | Radio message queue skips the entry after an erased one |
| [MIS-38](#mis-38) | wrong | E | MIS | Quick-mission generator: availability test uses strict dates for named classes |
| [MIS-48](#mis-48) | wrong | E | MIS | The SMActionInst gets the machine pointer only once; a graph loaded late leaves the character without animation |
| [MIS-53](#mis-53) | wrong | E | MIS | WaitUntilElapsed is registered as an action, uses wall-clock time and gets stuck when GetTickCount wraps |
| [MIS-61](#mis-61) | wrong | E | MIS | FindNearestEx ignores the side: crew gun / AA / sonar auto-targeting picks non-enemy contacts |
| [MIS-62](#mis-62) | wrong | E | MIS | Picking a unit through the sights resets its contact's type and side to -1 |
| [MIS-63](#mis-63) | wrong | E | MIS | CycleTarget's flag test `(c->m_flags \| 0xf)` is always true |
| [MP-07](#mp-07) | wrong | E | MP | The replay recorder's source B is never attached: every replay (.rep) and .rsf holds only the file header |
| [MP-26](#mp-26) | wrong | E | MP | The bearing and elevation arcs are plain [from, to] tests: an arc that crosses 0/360 never matches; the doc calls them blind arcs |
| [COL-15](#col-15) | wrong | E | COL | An unknown compartment name matches the uncategorised zones |
| [COL-17](#col-17) | wrong | E | COL | A ship that breaks during the collision pass ends the pass for that frame |
| [COL-29](#col-29) | wrong | E | COL | Stiebler weather: the 72-hour rain-fog window is wrong across a month boundary |
| [COL-82](#col-82) | wrong | E | COL | Focusable3DObj command names match regardless of their letters |
| [COL-83](#col-83) | wrong | E | COL | AnimationControl::IsPlaying stays true for animations without nodes |
| [COL-85](#col-85) | wrong | E | COL | WatchMan converts degrees to radians twice |
| [COL-87](#col-87) | wrong | E | COL | GenSpeedControl: clone re-applies the range, saved parameters bound by list position |
| [COL-88](#col-88) | wrong | E | COL | FollowParent / UnitMark / ParticleGenerator re-convert their data when cloned after their first Action |
| [COL-89](#col-89) | wrong | E | COL | UnitMark water height only ever rises |
| [COL-90](#col-90) | wrong | E | COL | FadeObject with Time 0, and its "children rendered" bit |
| [COL-91](#col-91) | wrong | E | COL | InteriorEffectsManager texture-changer detection is overwritten and blind after the first frame |
| [COL-93](#col-93) | wrong | E | COL | SelfColor shares one table pointer that any destructor clears, and indexes it unchecked |
| [COL-94](#col-94) | wrong | E | COL | BezierWP ClearLink / SetLink keep the old resolved next waypoint |
| [COL-95](#col-95) | wrong | E | COL | SearchLightEffect attenuation ramp comes from the first searchlight only |
| [UI-16](#ui-16) | wrong | E | UI | Vertical MenuSlider: the Down key clears VK_UP instead of VK_DOWN, so it also moves the focus |
| [UI-17](#ui-17) | wrong | E | UI | Periscope speed measurement: the bearing change is only wrapped one way |
| [UI-24](#ui-24) | wrong | E | UI | CMapGrid::GetName reads g_gridBandsA[-3..-1] for bands 72-74 west of 0 |
| [UI-39](#ui-39) | wrong | E | UI | Multiplayer boat list: prefix match picks VIIC/41, VIIC/42 or IXC/40 for a VIIC or IXC boat; 3-letter types get double spaces |
| [KRN-30](#krn-30) | wrong | E | KRN | CVarSet::Test checks `v >= hi` instead of `v <= hi` (state-machine "...VarBetween" actions) |
| [GA-01](#ga-01) | wrong | E | GA | "Always" answer to the crew's engage prompt never engages (the command gets a NULL contact) |
| [GA-03](#ga-03) | wrong | E | GA | At sea, dragging an aft reserve torpedo into an empty aft tube loads the reserve slot numbered like the tube, not the one dragged |
| [GA-04](#ga-04) | wrong | E | GA | Torpedo room: the "placeholder frames" loops use m_c4[1] as a bound and offset, which is right only for Type XXI |
| [GC-01](#gc-01) | wrong | E | GC | Single player: RandomWeather runs every frame and overwrites the mission's weather variation and interval |
| [GC-02](#gc-02) | wrong | E | GC | GlobalWind never reaches a particle generator (GetClassID compared with the base-class ID) |
| [GC-04](#gc-04) | wrong | E | GC | FastGenSpeedControl subtracts Min twice from Max (spray/foam reaches full strength too early, or never) |
| [GC-05](#gc-05) | wrong | E | GC | FastGenSpeedControl pairs saved parameters with the wrong generator when one is stopped |
| [GC-06](#gc-06) | wrong | E | GC | The sun's declination is used as its sine (sun up to 0.65 degrees off) |
| [GC-13](#gc-13) | wrong | E | GC | ShiftTexture's copy constructor resets TexUnit to 0 |
| [GD-08](#gd-08) | wrong | E | GD | CMechShocksPendulum skips the pendulum's unit conversion when the mechanical controller is inactive at the first frame |
| [GD-20](#gd-20) | wrong | E | GD | MapGrid AppendSub_* table lookups run past their tables in several areas: wrong grid-square numbers, buf[5] at risk |
| [GD-22](#gd-22) | wrong | E | GD | ubi.com lobby: session names are cut to 15 characters on arrival but looked up with the full name |
| [GE-09](#ge-09) | wrong | E | GE | an airplane's siren never stops when the airplane has no damage controller |
| [GE-10](#ge-10) | wrong | E | GE | the submarine's rain-on-deck sound is never looked up (dead feature) |
| [GE-17](#ge-17) | wrong | E | GE | ComputeBoundingSphere copies a sub-object's sphere in the sub-object's own frame |
| [GE-18](#ge-18) | wrong | E | GE | ComputeBoundingBox grows the box by only two transformed corners per sub-object |
| [GE-25](#ge-25) | wrong | E | GE | 16-bit TGAs lose their 1-bit alpha |
| [SH3A-35](#sh3a-35) | wrong | H | SH3A | Docking check compares the same base name ten times |
| [SH3A-57](#sh3a-57) | wrong | H | SH3A | Medal award clears the wrong eligibility flag |
| [SH3B-03](#sh3b-03) | wrong | H | SH3B | Replays saved during a career cannot be played back normally (.dte and .msf in the wrong place) |
| [SH3B-24](#sh3b-24) | wrong | H | SH3B | CanTransfer checks only 9 of the 10 medal slots (suspicious) |
| [SH3B-28](#sh3b-28) | wrong | H | SH3B | Non-default tower: guns taken from m_boatDefs[cfg] (boat config index) instead of the tower's own entry |
| [SH3B-31](#sh3b-31) | wrong | H | SH3B | Loading a torpedo into an empty slot returns "type 13" to the stock |
| [SH3B-32](#sh3b-32) | wrong | H | SH3B | Snorkel purchase uses m_bac[0] item 2 (fixed index) and the wrong group's refit days |
| [SH3B-35](#sh3b-35) | wrong | H | SH3B | m_bac[7] is the same memory as m_be4[0] (equipment group 7 and coating group 0 share a list) |
| [SH3B-51](#sh3b-51) | wrong | H | SH3B | Radio message list may map rows to the wrong messages (suspicious) |
| [SIM-15](#sim-15) | wrong | H | SIM | CSimUnit::GetLight: point lights brighten with distance, and a spot light's cone gives zero light (suspicious, not settled) |
| [SIM-112](#sim-112) | wrong | H | SIM | the magnetic pistol's proximity signal uses the world z component (not a 1.4b bug: a reconstruction error, fixed 2026-11-30) |
| [SIM-118](#sim-118) | wrong | H | SIM | a searchlight aims through a raw pointer into a recyclable contact record (minor) |
| [SIM-219](#sim-219) | wrong | H | SIM | The cloned torpedo controller is not counted but is uncounted |
| [MIS-70](#mis-70) | wrong | H | MIS | Contact timestamps are not rebased when a save is loaded (unverified dependency) |
| [MIS-72](#mis-72) | wrong | H | MIS | Selecting an empty tube sets the TDC's torpedo speed to 0, which goes into the firing solution |
| [MIS-73](#mis-73) | wrong | H | MIS | The shallow-water/terrain look-ahead mirrors the heading for southbound or reversing courses |
| [MIS-75](#mis-75) | wrong | H | MIS | Deck-gun and AA aim errors use each other's accuracy setting (or the field names are swapped) |
| [MP-25](#mp-25) | wrong | H | MP | Detect has divisions that become inf or NaN and silently switch detection on or off |
| [MP-27](#mp-27) | wrong | H | MP | Detect reports 0 as the contact's speed for every target that is not a submarine (could not settle the effect) |
| [COL-13](#col-13) | wrong | H | COL | ShipDamageState's collision level is never set (HasCollision is always 0) |
| [COL-23](#col-23) | wrong | H | COL | A zone state can delete its linked object when the zones are updated again (suspicious) |
| [COL-86](#col-86) | wrong | H | COL | WatchMan ignores target bearings <= 0 |
| [UI-28](#ui-28) | wrong | H | UI | GetPatrolPortName reads m_careers[cur][patrol-1] for patrol 0 when m_base == -1 |
| [UI-45](#ui-45) | wrong | H | UI | Crew order that is not accepted is re-posted without its second and third parameters |
| [KRN-13](#krn-13) | wrong | H | KRN | MSAA query-scale table is 32 slots round-robin (wrong occlusion counts) |
| [KRN-61](#krn-61) | wrong | H | KRN | Smoke/Fido speech substitution assumes a one-digit voice prefix |
| [KRN-65](#krn-65) | wrong | H | KRN | Mod_SceneSetParameters remembers only one camera (possible compounding remap) |
| [KRN-66](#krn-66) | wrong | H | KRN | Mod_ViewEnterLayout overwrites its single saved state on nested or unmatched brackets |
| [GB-12](#gb-12) | wrong | H | GB | Clients show the session's mission line from their own session type, which is not transmitted |
| [GC-15](#gc-15) | wrong | H | GC | EnvDate::JulianDay changes the FPU control word on every call (suspicious, not settled) |
| [GD-12](#gd-12) | wrong | H | GD | AxisRotation::Reset before the first Action moves a Radius camera to the parent's origin |
| [GD-13](#gd-13) | wrong | H | GD | CameraParams zoom steps have no lower bound: the field of view can reach 0 or go negative |
| [GE-08](#ge-08) | wrong | H | GE | active-sonar ping ranking uses stale state of escorts that no longer track the player |
| [GE-16](#ge-16) | wrong | H | GE | degenerate (zero-area) faces are "hit" at distance 0 with a zero normal in sphere/mesh tests |
| [MP-120](#mp-120) | wrong | E | MP | Master::Action waits on and releases a NULL mutex every frame outside a multiplayer session |

## Entries

### sh3.exe: core, careers, pages A-F (SH3A)

<a id="sh3a-01"></a>
#### SH3A-01: Log paging loops never end when one message is taller than the text box (hang)

- Where: Pages/MenuMovie.cpp:589-608, `CountLogPages` (SH3 0x00449850); same loop in Pages/MenuMovie.cpp:484-503, `CMenuTextImg::CountPages` (SH3 0x004496a0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-01)
- Kind: hang
- Confidence: E (loop), H (how often a message is that long)
- What: `while (msg) { ... if (msg->m_lines + used < lines) { used += ...; msg = msg->m_next; } else { used = 0; (*pages)++; } }`. When a single message has `m_lines >= lines` (lines = `GetLinesFit(item->m_h)`), the else branch runs with `used == 0` forever without advancing `msg`: `*pages` counts up endlessly, the frame never returns. `m_lines` comes from `CFontBase::ComputeLines` (game/font.cpp:200), which does not cap at the box height. Also: an invalid message followed by NULL makes the next line read `msg->m_lines` through NULL (CTD); two invalid messages in a row are not skipped.
- Trigger/effect: Captain's log page (PageCaptainLog.cpp:128 `InitLogText`, :166 per frame) on the mission log or a saved `Log_<n>.cfg`: a player entry may be 0x3f6 characters (PageCaptainLog.cpp:83) plus the date title; a long radio/mod log text or a translated text does the same. Academy course manual pages (PageAcademy.cpp:341) with a translated page longer than the box. The game freezes (100% CPU, no input) when the page opens; the only way out is killing the process. A box shorter than one line (`lines == 0`) hangs on any message.
- Fix idea: when `used == 0` and the message does not fit, count it as one page and advance (`msg = msg->m_next`); skip invalid messages in a loop with a NULL test.

<a id="sh3a-02"></a>
#### SH3A-02: SetCampaignDate writes m_compCrew[-1][-1] when the boat has no station for qualification 0x2b or 3

- Where: Pages/CampaignUtils.cpp:575-576 and :589-590, `SetCampaignDate` (SH3 0x00445b60)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-02)
- Kind: corruption (memory)
- Confidence: E (code), H (data: needs a boat / mod layout without that station)
- What: after the tested `FindCrewSlotForQual(&comp, &slot, 4)` / `(.., 6)` branch, a second lookup is used unchecked: `FindCrewSlotForQual(&comp, &slot, 0x2b); GIC()->m_compCrew[comp][slot] = upg[2] < 0 ? upg[2] : 0x2b;` (same for qual 3). Not found gives comp = slot = -1, i.e. a store 16 ints before `m_compCrew` (CCareer +0x1da088).
- Trigger/effect: every career start / new patrol date / academy exam (`StartExam` -> `SetCampaignDate`) with a basic.cfg compartment layout that has the qual-4 (hydrophone) or qual-6 (radar) station but no qual-0x2b / qual-3 slot (custom boats, compartment mods). Silent corruption of the CCareer field before m_compCrew; the value written is the upgrade level or 0x2b/3.
- Fix idea: test `comp != -1 && slot != -1` before both stores, as the first lookup does.

<a id="sh3a-03"></a>
#### SH3A-03: CNetText::Serialize reads an unbounded length from the network into m_text[1000]

- Where: Game.cpp:2226-2231, `CNetText::Serialize` (SH3 0x004093c0); buffer Pages/NetSettings.h:36
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-03)
- Kind: corruption (memory)
- Confidence: E
- What: `if (s->writing) s->WriteInt(n); else s->ReadInt(&len); return s->SerializeBytes(m_text, len);` - `len` is taken from the peer's packet and not compared with `sizeof(m_text)` (1000); the read side also never forces a terminator.
- Trigger/effect: a client receiving session settings message type 4 (the mission briefing, PageNetSession) from a host whose packet carries a length > 1000 (damaged packet, other build, malicious host) writes up to the packet size past `CGame::m_net.m_text` into the rest of `CGame` (pointers to pages, sim, panel): CTD later. An unterminated text is read past its end when drawn.
- Fix idea: reject / clamp `len > sizeof(m_text)` and terminate `m_text[len - 1]`.

<a id="sh3a-04"></a>
#### SH3A-04: CNetSettings::FillSession overflows the session description (mission path into 0x40 bytes)

- Where: Pages/NetSettings.cpp:118-130, `CNetSettings::FillSession` (SH3 0x00409ab0); layout Pages/NetSettings.h:91-103
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-04)
- Kind: corruption (memory)
- Confidence: E (code), H (path lengths)
- What: `strcpy(desc->m_133, g_LastMission)` copies a 1024-byte path (game/gameinfo.cpp:6101) into a 0x40 field; `strcpy(desc->m_122, m_25)` copies a 0x13 field into 0x11. The overflow of m_133 runs over m_173 (rewritten next), m_184, m_maxPlayers, m_seed (rewritten after) but also `m_194` / `m_198` (session type, realism preset), which were stored BEFORE the strcpy, and past the 0x1a0-byte struct, which belongs to Multiplayer.act's state object.
- Trigger/effect: hosting a session (`StartNetGame`) after a mission whose path is longer than 63 characters (`g_LastMission` is often `<user data path>/mission.mis`, PageLoadInMission.cpp:215 / PageReplay.cpp:191, or a mission file path): > 97 chars clobber the announced session type, > 109 chars corrupt Multiplayer.act memory. A server text of 17-18 characters overwrites the first bytes of the mission name.
- Fix idea: bounded copies (`strncpy` + terminator) for all four strings; store m_194/m_198 last.

<a id="sh3a-05"></a>
#### SH3A-05: PageFinal::FillResults appends objective lines into two 200-byte buffers without a bound

- Where: Pages/PageFinal.cpp:369-391, `CPageFinal::FillResults` (SH3 0x00455df0); buffers Pages/PageFinal.h:30 `m_results[2][0xc8]`
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-05)
- Kind: corruption (memory)
- Confidence: E (code), H (needs about 4-5 objectives per box)
- What: `sprintf(m_results[0] + strlen(m_results[0]), "%s -> %s\n", o->m_name, MenuStr(o->m_result + 0x243))` for every objective; names come from the mission file. 0xc8 bytes hold about four lines. Box 0 overflows into box 1, box 1 into `m_timeStopFrames` and the button text `m_44cc`, then past the page object (heap).
- Trigger/effect: end of a single mission or academy exam (g_gameMode 0/6/2, ResetAlpha line 424) with many or long-named objectives (user / GWX single missions, translations): garbage button text, the time-stop counter overwritten (time not stopped / stopped forever), heap corruption, CTD later.
- Fix idea: `_snprintf` with the remaining size; or larger buffers.

<a id="sh3a-06"></a>
#### SH3A-06: PageFinal::ResetAlpha indexes titles[8] with any end state

- Where: Pages/PageFinal.cpp:425-433 and :452-455, `CPageFinal::ResetAlpha` (SH3 0x00455f60)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-06)
- Kind: crash
- Confidence: H
- What: `int id = titles[st - 0x4e]` with `st = m_1fea58`. In single missions / academy the only test is `st == 0x4d`; any other value below 0x4e or above 0x55 reads outside the 8-entry stack array and passes the garbage as a string id to `GetString`.
- Trigger/effect: the final page opened while the report state is not one of 0x4d..0x55 (e.g. a mission ending through a script event before UpdateReports set an end state). Wrong or NULL title text; a NULL from GetString passed to SetText can crash.
- Fix idea: bound `st` to 0x4e..0x55 and fall back to a neutral title.

<a id="sh3a-07"></a>
#### SH3A-07: Career history page crashes on an emblem path without '/' or shorter than 4 characters

- Where: Pages/PageCareerHist.cpp:137-142, `CPageCareerHist::FillText` (SH3 0x00463c00); same code Pages/PagePatrolHist.cpp:164-168 (outside this range)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-07)
- Kind: crash
- Confidence: E (code), H (data)
- What: `sprintf(name, "%s", strrchr(CH_GIC->m_e0[0], '/') + 1); name[strlen(name) - 4] = 0;` - strrchr NULL gives the pointer 1 (access violation); a result shorter than 4 characters writes before `name` on the stack.
- Trigger/effect: `E01` in Careers.cfg holding a path with backslashes, an empty value (a truncated / hand-edited / tool-written Careers.cfg; anything that is not exactly "NULL"), or a very short name. Opening the career summary (logs page, or continuing a finished career) is a CTD.
- Fix idea: test the strrchr result (also accept '\\'), and the length before cutting the extension.

<a id="sh3a-08"></a>
#### SH3A-08: Career history shows the sunk ships of the wrong record; flotilla list buffer can overflow

- Where: Pages/PageCareerHist.cpp:72 (`CH_SHIPS = m_careers[last][i]`), :92-101 (`flot[0x200]`), `CPageCareerHist::FillText` (SH3 0x00463c00)
- Origin: original (the index swap is noted in the code as a kept quirk, but not in a bug list)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-08)
- Kind: wrong behaviour (+ corruption for the buffer)
- Confidence: E
- What: the per-class sunk counts read `m_careers[last][i]` (career = patrol number, patrol = flotilla loop counter) instead of `m_careers[career][last]`; with 111 or more patrols `m_careers[last]` is outside the 111-pointer array. Each flotilla line is ~33 characters of tags plus the name, so 10 transfer entries (or more, SH3A-09) pass 0x200 bytes of `flot`.
- Trigger/effect: the "ships sunk" list of the career summary shows another career's (or another patrol's) totals, usually zeros. Stack overflow only with many transfers.
- Fix idea: use `m_careers[career][last]`; bound the flotilla text.

<a id="sh3a-09"></a>
#### SH3A-09: ReloadCareerState scans m_transfers past its 10 entries; the newest flotilla can be dropped

- Where: Pages/CareerUtils.cpp:458-466, `ReloadCareerState` (SH3 0x0043eca0)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-09)
- Kind: wrong behaviour / corruption (memory)
- Confidence: E
- What: the "already listed?" scan is `for (j = 0; j < i; j++) if (RECS.m_transfers[j].m_flotilla == PATS(i).m_flotilla) break;` - bounded by the patrol index i instead of the transfer count n (and the array size 10). For i > 10 it compares against the following SCareer fields; `m_transfers[13].m_flotilla` is exactly `m_164` (CrtFlotilla), which the same loop set to the last patrol's flotilla just before (line 431). The add `RECS.m_transfers[n] = ...; n++` has no bound either.
- Trigger/effect: from the 15th patrol on, when the current patrol is the first one in a new flotilla, that flotilla is not added to "flotillas served in" of the career record (Careers.cfg NbFlot / Flotilla%d, career history page). More than 10 distinct flotillas would write over m_name, m_rank and the dates of the record.
- Fix idea: scan `j < n`, and stop adding at 10.

<a id="sh3a-10"></a>
#### SH3A-10: No flotilla available at the career date ends the game with exit(0) (silent quit, nothing saved)

- Where: Pages/CareerUtils.cpp:1196-1200, `UpdateCareerAfterDays` (SH3 0x00442760); Pages/CareerUtils.cpp:1254-1260, `UpdateCareerDate` (STUB, SH3 0x00442a80); reached from CampaignUtils.cpp:503 `AdvanceCareerDays`, PageCampaign.cpp:246 (start patrol), PageCampaign.cpp:215
- Origin: original (UpdateCareerDate is STUB, logic believed equal)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-10)
- Kind: crash (exit to desktop)
- Confidence: E (code), H (data)
- What: `if (GIC()->m_flotList[GIC()->m_flotSel] == -1) { ...; if (... == -1) exit(0); }` and `MessageBoxA(NULL, "No more flotillas available", ...); exit(0);`. The career date can leave every flotilla's period: the start-patrol war-end test in PageCampaign.cpp:242 is per field (`g_startMonth < 5 || g_startDay < 8` lets e.g. 3 June 1945 pass), long port stays move the date, and mods change the periods. Inconsistency: UpdateCareerAfterDays uses `date < end`, UpdateCareerDate `date <= end`, and the latter only looks at flotillas with `m_nbDate > 0`, so it can leave `m_flotSel = -1` (then `m_flotList[-1]` is read by later code).
- Trigger/effect: the game disappears (no error in UpdateCareerAfterDays, an "Engine Message" box in UpdateCareerDate); the career is not saved past the last ini write. Reported by players as "CTD when starting a patrol late in the war".
- Fix idea: end the career gracefully (career summary, "Finished"/"WarOver") instead of exit(0); make the war-end test a date comparison.

<a id="sh3a-11"></a>
#### SH3A-11: Career menu calendar animation never reaches 29 February

- Where: Pages/PageCareerMenu.cpp:224-236, `CPageCareerMenu::Action` (SH3 0x00451a00)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-11)
- Kind: wrong behaviour
- Confidence: E
- What: the shown date steps through `int days[12] = { 31, 28, ... }` (no leap years) until it equals the career date. A career date of 29 Feb (1940, 1944) is never reached: in the right month the day runs 1..28 and wraps to 1 forever. A shown date later than the career date (year compare `m_year != g_startYear`, then `m_year++`) also never converges.
- Trigger/effect: after a patrol ending (or port days) that lands on 29 Feb 1940/1944, the career hub calendar spins endlessly and shows wrong dates; the flag m_1d9cf7 stays set.
- Fix idea: leap-year aware table, and stop when the shown date is >= the career date.

<a id="sh3a-12"></a>
#### SH3A-12: InitQualificationFlags writes a byte at an offset taken from the crew file

- Where: Pages/CareerUtils.cpp:347-361, `InitQualificationFlags` (SH3 0x0043ebb0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-12)
- Kind: corruption (save/data/memory)
- Confidence: E (code), H (data)
- What: `g_crew[i].m_da[g_crew[i].list[j]] = false;` and `crew[j].m_da[crew[j].list[0]] = false;` - `list[]` is `m_qual[]` ("Qualification%d", game/gameinfo.cpp:957), read unbounded; m_da is the 9-entry m_qualFlag at +0xda. Any value outside 0..8 clears a byte elsewhere in this or another crew record (negative values reach the medals, large ones the next records).
- Trigger/effect: end of every career patrol (`StartNewPatrol` line 1520) with a crew file holding a bad qualification (hand edits, tools, mods, H.sie record 1 data). Random crew fields of other men are zeroed and saved with the next crew file.
- Fix idea: skip `list[j]` outside 0..8.

<a id="sh3a-13"></a>
#### SH3A-13: CGame::SetupSlot indexes stack tables with the crew file's grade and medal values

- Where: Game.cpp:1001-1014, `CGame::SetupSlot` (SH3 0x00403580)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-13)
- Kind: crash / wrong behaviour
- Confidence: E (code), H (data)
- What: `int modes[9][2] = {...}; int a = modes[mode][0];` with `mode = g_crew[..].grade` ("Grad", unbounded), and `int map[9]; ctl->DrawRank(map[part], arg)` with `part = list[4 + j]` ("MedalsInx%d", only -1 is skipped). Out-of-range values read beyond the stack arrays; huge values fault.
- Trigger/effect: entering the 3D game or changing the crew with a crew file whose grade is not 0..8 (mods with more ranks, edited files) or a medal index >= 9 / < -1: wrong rank insignia on the 3D figures; a large value is an access violation.
- Fix idea: clamp grade to 0..8 and skip medal indices outside 0..8.

<a id="sh3a-14"></a>
#### SH3A-14: Crew figure placement dereferences missing objects (NULL model, missing dummy)

- Where: Game.cpp:838-842, `CGame::AttachToSlots` (SH3 0x00403020); Game.cpp:949-958, `CGame::AttachModel` (SH3 0x00403490); Game.cpp:2052-2080, `CGame::AttachSlotModel` (SH3 0x00406530); Game.cpp:981-982, `CGame::SetupSlot` (SH3 0x00403580)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-14)
- Kind: crash
- Confidence: E (code), H (data)
- What: AttachToSlots: `if (!obj) WriteMessage("NO OBJECT!!!\n");` and then `strncmp(obj->name, ...)` anyway. AttachModel: `dummy = slots[index].object->HierarchySweep(...)` is used as `dummy->AddChild(copy)` without a test (a figure model without `<DMY_Binocular01/02>`). AttachSlotModel: the `CreateFigure` result is used at once (`slots[index].object->local.Init`). SetupSlot(active): `slots[index].dummy.Get()->subObjects` without a test.
- Trigger/effect: a crew / figure mod lacking a dummy or a model file (missing head/body .dat) gives a CTD when entering the boat or after barracks changes.
- Fix idea: NULL tests with an early return at each site.

<a id="sh3a-15"></a>
#### SH3A-15: CGame::Action calls the multiplayer session without a NULL test every frame

- Where: Game.cpp:1385-1392, `CGame::Action` (SH3 0x004040f0); also Pages/NetSettings.cpp:89/95 (`CNetListener` ctor/dtor 0x409970 / 0x4099e0), :270-271 (`StartNetGame` 0x40a480)
- Origin: original
- Category: A
- Decision (user, 2026-11-27): left as is. Only reachable by listing Multiplayer.act in [General] SkipActs (or deleting the file); communitypatches.ini warns against it.
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-15)
- Kind: crash
- Confidence: E
- What: `if (GetMultiplayerMaster()->GetMode() == 1 && GetMultiplayerState()->GetStatus() == 9)` - both results may be NULL (MPMaster.h:66 "NULL in single player"; GetMultiplayerState returns NULL without a state); every other user in Game.cpp tests the session first (StopTime, ReturnToGame).
- Trigger/effect: Multiplayer.act missing or not loaded: the first frame after the menus load crashes. In the community-patch build `[General] SkipActs` (input.h:271 `CP_LOAD_ACT`) lets the user skip it, so this becomes a user-reachable CTD there.
- Fix idea: fetch the session once, test it and its state for NULL.

<a id="sh3a-16"></a>
#### SH3A-16: WM_CLOSE before CGame exists dereferences g_pGame (NULL)

- Where: Main.cpp:113-115, `MainWndProc` (SH3 0x00401830)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-16). Re-check 2026-11-30 against the original binary: not a bug (CanClose 0x402d70 never reads `this`; the close before CGame exists exits cleanly); the fix was removed, see STABILITY_FIXES.md (Not fixed)
- Kind: crash
- Confidence: H
- What: `case WM_CLOSE: if (g_pGame->CanClose()) {...}` - no NULL test, while WM_ACTIVATEAPP in the same function tests g_pGame. Messages are dispatched by the first `DoFrame()` (Main.cpp:275) before `new CGame` (line 276). The intro's window procedure swallows WM_CLOSE (Intro/Windowless.cpp:497), but Alt+F4 pressed during `Init3DEngine` / after the intro is queued and is turned into WM_CLOSE by DefWindowProc (line 123) in that first DoFrame. After a successful close `g_Window` is deleted but not cleared.
- Trigger/effect: impatient Alt+F4 during start-up: CTD instead of a clean exit.
- Fix idea: `if (!g_pGame || g_pGame->CanClose())`, and set `g_Window = NULL` after delete.

<a id="sh3a-17"></a>
#### SH3A-17: CMenuProgressBar copies its caption into a fixed 0x19-byte buffer; NULL text leaves the pointer uninitialised

- Where: Pages/MenuMovie.cpp:303-306 (ctor, SH3 0x00449fe0), :322-325 (copy ctor, SH3 0x0044a1a0), :336-337 (`SetText`, SH3 0x0044a270)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-17)
- Kind: corruption (memory)
- Confidence: E (code), H (text lengths)
- What: `m_charText = new char[0x19]; strcpy(m_charText, text);` - callers pass localized menu strings (PageBarracks.cpp:4517/4521/4679/4684 `MenuStr(0x249)`, `MenuStr(0x24a)`); a translation of 25+ characters overflows the heap block. With `text == NULL` m_charText is never set (the destructor deletes it, Draw measures it). The copy constructor (CloneItem) does not copy `m_border` (drawn with garbage) and leaves m_charText unset when the source has none.
- Trigger/effect: a language mod with long "fatigue/morale"-style captions: heap corruption when the barracks page is built (menu load), CTD later.
- Fix idea: allocate `strlen(text) + 1` (or truncate), initialise m_charText = NULL and copy m_border.

<a id="sh3a-18"></a>
#### SH3A-18: Log file paths built in 0x100-byte stack buffers from the user path and player name

- Where: Pages/PageCaptainLog.cpp:117-119, `CPageCaptainLog::ResetAlpha` (SH3 0x00475ff0); Pages/PageFinal.cpp:242-244, `CPageFinal::Message` (SH3 0x00455480)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-18)
- Kind: crash / corruption (memory)
- Confidence: E (code), H (path length)
- What: `char path[0x100]; sprintf(path, "%s\\data\\cfg\\Careers\\%s\\Log_%d.cfg", GetUserPath(), g_PlayerName, n);` - every other career path in these files uses 0x400 buffers. User path (up to 0xff) + 19 + player name (up to 0x30) + 12 can exceed 256.
- Trigger/effect: long Documents paths (OneDrive redirection, long user names) with a long captain name: stack overflow when ending a patrol (PageFinal: right before the career is saved) or opening the captain's log from the menus. Also `BuildLogText` (MenuMovie.cpp:562) `strcat`s title + text of each entry into `m_pageText` (0x237e bytes) without a bound: a log entry longer than that from an edited Log_%d.cfg overflows the page object.
- Fix idea: 0x400 buffers / `_snprintf`; bound BuildLogText.

<a id="sh3a-19"></a>
#### SH3A-19: Departure point taken from past the end of the flotilla's base table

- Where: Pages/CareerUtils.cpp:986-1003, `UpdateCareerRank` (SH3 0x00440f10); Pages/CampaignUtils.cpp:457-465, `LoadPlayerSubmarine` (SH3 0x00444e80)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-19)
- Kind: wrong behaviour / corruption (save data)
- Confidence: E (code), H (reachability)
- What: `for (b = 0; b < 10; b++) if (m_bases[b] == m_1d9e48 + 750) break;` then `m_departurePointLong[b]`, `m_departurePointLat[b]`, `m_heading[b]` and `m_bases[b]` are used even when nothing matched (b == 10, which reads Lat[0] as Long, the heading floats as a double, `m_nbUboats` as heading). LoadPlayerSubmarine has the same search bounded by `m_nPeriods`. The garbage goes into CCareer and from there into the career records (SaveCareer `RECS.m_170..m_180`) and the player submarine file.
- Trigger/effect: the current base (m_1d9e48) not being one of the selected flotilla's bases (after a transfer, a base move message, mod flotilla tables): the boat starts the patrol at a wrong position (often lon/lat of another base or 0,0), and the wrong point is saved in the career.
- Fix idea: if no base matches, keep the stored departure point (as the m_base == -1 path does).

<a id="sh3a-20"></a>
#### SH3A-20: g_subAmmoCfg lookup result and the year row used without checks

- Where: Pages/CampaignUtils.cpp:538-548, :555-598, `SetCampaignDate` (SH3 0x00445b60); Pages/CampaignUtils.cpp:395-398, `LoadPlayerSubmarine` (SH3 0x00444e80)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-20)
- Kind: wrong behaviour / crash
- Confidence: E (code), H (data)
- What: `for (idx = 0; idx < 12; idx++) if (type/version match) break;` and then `g_subAmmoCfg[idx]` with idx == 12 (one past the 12-entry array, GameShared.h:633); `yi = year - g_subAmmoCfg[idx].m_year[0]` indexes `m_upgrades[yi]` / `m_guns[yi]` ([10] rows) without a range test.
- Trigger/effect: a boat type/version without a [SUBMARINE_AMMO%d] entry (mods) or a career year before the entry's first year / 10+ years after: random upgrade levels, conning tower and gun ids written into the career and the player submarine file (wrong boat, missing guns), possibly invalid string ids later.
- Fix idea: bail out (keep previous equipment) when idx == 12 or yi is outside 0..9.

<a id="sh3a-21"></a>
#### SH3A-21: R01 radar name read without the "found" test that H01 has

- Where: Pages/CampaignUtils.cpp:429-436, `LoadPlayerSubmarine` (SH3 0x00444e80)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-21)
- Kind: wrong behaviour
- Confidence: E (code), H (effect)
- What: `for (i = 0; i < 2; i++) if (m_equipCfg[4].m_sub[..][i] == g_CampaignMode) break; SetPrivateProfileString(..."R01", m_equipCfg[4].m_name[..][i], ...)` - when the radar is not configured for this boat type, i == 2 and the third name of the row is written (H01/H02 above test `i != 3` / `i != 2`).
- Trigger/effect: a radar upgrade owned by a boat type that the radar's [EQUIP] entry does not list: the player submarine gets another radar model (or an empty/garbage name, which the scene loader then fails to find).
- Fix idea: `if (i != 2)` as for H02.

<a id="sh3a-22"></a>
#### SH3A-22: Start-of-career date, renown and boat taken from the wrong starting-date entry

- Where: Pages/PageCareerMain.cpp:336-359, `CPageCareerMain::Message` "Start" (SH3 0x0044fe50); Pages/PageCareerMain.cpp:85-93, `UpdateSubType` (SH3 0x0044ed30)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-22)
- Kind: wrong behaviour
- Confidence: E (code), H (data: vanilla/GWX starting dates are consecutive years)
- What: `y = g_startYear - m_startYear; g_startMonth = m_month[y]; g_startYear = m_date[y]; g_PlayerRenown = m_playerStartRenown[y]` indexes the starting-date table by year offset, while UpdateBase / UpdateFlotillas search the matching entry d. UpdateSubType falls off its search (`i == m_nbDate`) and then reads `m_subs[m_nbDate]`.
- Trigger/effect: a Flotilla.cfg whose starting dates are not one per consecutive year (a flotilla formed in 1941 after one in 1939, a mod skipping a year): the career starts in another year/month with another renown than shown; a year missing for the flotilla gives a garbage boat type (g_CampaignMode out of 0..3 indexes every per-boat table).
- Fix idea: use the index found by the same search as UpdateBase; leave the boat unchanged when no entry matches.

<a id="sh3a-23"></a>
#### SH3A-23: Career tables: patrol and career slot counts assumed equal; Size=0 from a truncated Patrols.cfg

- Where: Pages/CareerUtils.cpp:1368-1403, `StartNewPatrol` (SH3 0x004434a0); Pages/CareerUtils.cpp:1085-1167, `SaveCareer` (SH3 0x004416c0); sizes from game/gameinfo.cpp:438-451
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-23)
- Kind: corruption (memory) / crash
- Confidence: E (code), H (data)
- What: `m_nPatrols` comes from Patrols.cfg [INIT] Size and `m_nCareerSlots` from Careers.cfg [INIT] Size (75 when a file is missing; 0 when the file exists but the key is gone). StartNewPatrol grows both tables when `m_curPatrol >= m_nPatrols` and copies `m_nPatrols * sizeof(SCareer)` from career buffers that hold only `m_nCareerSlots` records; all career-record writes (`RECS`, `m_careers[career][patrol]`) are bounded only by m_nPatrols. With Size=0 every `m_patrols[c][patrol]` access is past a zero-length allocation. EngAlloc results are not tested; at 75 slots the growth needs ~575 MB at peak (111 x (75+100) x 0x73a8 bytes) in a non-LAA process.
- Trigger/effect: a Patrols.cfg or Careers.cfg truncated by the in-place write (KNOWN above), or the two files from different states (one restored from backup): heap overflow on the next patrol start/end, CTD or corrupted career files. Very long careers (75+ patrols) can hit out-of-memory -> NULL memcpy.
- Fix idea: treat Size <= 0 as 75, use max(m_nPatrols, m_nCareerSlots) for both tables, test allocations.

<a id="sh3a-24"></a>
#### SH3A-24: ArrangeCrewForSide swaps empty officer records with record 10 (moves H.sie record-1 state)

- Where: Pages/CampaignUtils.cpp:228-237, `ArrangeCrewForSide` (SH3 0x004448b0)
- Origin: original (hazard for the GWX/H.sie layout)
- Patch block: none. Withdrawn by the behaviour review: record 1 is never swapped (post 1 has no officer quota on any boat), so H.sie's state is safe; no FixRecord1Swap key
- Category: B
- Behaviour review: kept as is (not a bug); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-24)
- Kind: corruption (save data)
- Confidence: E (code), H (whether H.sie's record 1 has id -1 there)
- What: for boat types 0 and 3, `for (i = 0; i < 12; i++) if (g_crew[i].id == -1 && QUOTAZ(s12, r, 0)) { swap(g_crew[i], g_crew[10]); }` - every empty officer record (record 1 included) is swapped with record 10, in sequence.
- Trigger/effect: a GWX career changing to a boat of type 0/3: H.sie's persistent BdU / wolfpack / oxygen state kept in record 1 (GROUNDWORK 2.5) moves to record 10 and back, ending in another record; the next crew file saves it there.
- Fix idea: in the community-patch build keep record 1 out of the swap (or migrate the H.sie state explicitly).

<a id="sh3a-25"></a>
#### SH3A-25: MarkPromotions crew-class limits look inverted (and use NrMinOff for petty officers)

- Where: Pages/CareerUtils.cpp:319-331, `MarkPromotions` (SH3 0x0043ea60)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-25)
- Kind: wrong behaviour
- Confidence: E (code), H (intended rule)
- What: seaman -> petty officer is skipped when `g_nSeamen - 1 > m_nrMinSeamen` (i.e. when enough seamen remain); petty officer -> officer is skipped when `g_nPettyOfficers - 1 > m_nrMinOff` (petty officers compared with the officers' minimum, and again inverted). The function comment and docs/mechanics/career-campaign.md:179 describe "the limits must allow the change".
- Trigger/effect: promotions across a crew class are only offered when the lower class is already at (or near) its minimum; with a normal crew they are almost never offered, with a thin crew they strip the minimum. Players see few PO/officer promotions.
- Fix idea: `g_nSeamen - 1 < NrMinSeamen` and `g_nPettyOfficers - 1 < NrMinPO` (switchable: it changes career balance).

<a id="sh3a-26"></a>
#### SH3A-26: PageCredits uses an uninitialised file name for text languages other than 0..2

- Where: Pages/PageCredits.cpp:84-112, `CPageCredits::LoadCredits` (SH3 0x004725d0)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-26)
- Kind: crash
- Confidence: E (code), H (language values)
- What: `char name[MAX_PATH]; switch (GetLanguage(0)) { case 0/1/2: strcpy(name, ...); }` and then `sprintf(path, "%s.crd", name)` - for any other language index `name` is stack garbage (no terminator guaranteed: `path[MAX_PATH]` overflow). Also `crypt.DecodeVector(data + 2, file.GetSize() - 2)` uses the file size although only 0x7d00 bytes were read into `data`.
- Trigger/effect: main.cfg [SETTINGS] TextsLanguage = 3 or more (other localized releases / translation mods) and opening the credits: stack overflow or a random file name. A .crd file larger than 32000 bytes overruns the stack buffer when decoded.
- Fix idea: default branch to the English name; bound the decode length by the bytes read.

<a id="sh3a-27"></a>
#### SH3A-27: Attack map tube names: fixed 6 entries, loop bound is the boat's tube count

- Where: Pages/PageAttackMap.cpp:190-200, `CPageAttackMap::UpdateTubeNames` (SH3 0x00474550); array Pages/PageAttackMap.cpp:27
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-27)
- Kind: corruption (memory)
- Confidence: E (code), H (needs a boat with more than 6 tubes)
- What: `char m_tubeNames[6][0x40]; for (i = 0; i < tdc->GetTubeCount(); i++) sprintf(m_tubeNames[i], ...)` - every frame while the attack map is open.
- Trigger/effect: a mod boat with 7+ tubes: the 7th name overwrites `m_marker` (the next member) with text, CTD in UpdateMarker.
- Fix idea: `min(GetTubeCount(), 6)`.

<a id="sh3a-28"></a>
#### SH3A-28: PageAwards indexes m_medals[medal - 1] with any value from Careers.cfg

- Where: Pages/PageAwards.cpp:89-97, `CPageAwards::ShowAwards` (SH3 0x00464a60)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-28)
- Kind: corruption (memory) / crash
- Confidence: E (code), H (data)
- What: `if (g_PlayerMedals[k] != -1) { if (>= 6) m_medals[5]...->m_current = v - 6; else m_medals[v - 1]->m_state = 1; }` - 0 or another negative value indexes before the array (m_date, then other members, then the object header); a large value sets `m_current` far beyond the bitmap array. `g_PlayerMedals` starts as all zeros (game/gameinfo.cpp:6089).
- Trigger/effect: a Careers.cfg Medal%d of 0 / -2 (tool-edited, truncated) or the page opened before any career record set the medals: writes `m_state = 1` through an arbitrary member pointer.
- Fix idea: accept only 1..10.

<a id="sh3a-29"></a>
#### SH3A-29: PageComMain reads user.dat records with strcpy (no terminator guaranteed)

- Where: Pages/PageComMain.cpp:176-187, `DecodeField` (SH3 0x004884a0); `CPageComMain::LoadSave` (called from SaveScrollOrigin at menu load)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-29)
- Kind: corruption (memory)
- Confidence: E (code), H (needs a damaged 0x23-byte user.dat)
- What: `strcpy(out, in + 1)` from a 0x11 / 0x12-byte record copied out of the file into `m_acc.m_name[0x10]` / `m_password[0x11]`; nothing ensures a zero inside the record, so the copy runs on through the stack copies and past the account fields.
- Trigger/effect: a damaged / foreign `<data path>/user.dat` of exactly 0x23 bytes corrupts the page object at every game start (the file is read when the menus load, even though Ubi.com is gone).
- Fix idea: copy at most size-1 characters and terminate.

<a id="sh3a-30"></a>
#### SH3A-30: SaveScreenshot writes BMP rows without the 4-byte row padding

- Where: Main.cpp:85-101, `SaveScreenshot` (SH3 0x004016f0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-30)
- Kind: wrong behaviour (corrupt output file)
- Confidence: E
- What: `fwrite(data, width, height * 3, f)` writes tightly packed 24-bit rows; BMP requires each row padded to a multiple of 4 bytes. `bfSize` is also 2 bytes too large (noted in code). fwrite/fclose results are unchecked.
- Trigger/effect: any width that is not a multiple of 4 (e.g. 1366, 1366x768 in the modernization build's native resolutions; windowed sizes clipped to odd desktops): skewed / unreadable screenshots and sequence captures.
- Fix idea: write row by row with padding (or 32-bit BMP).

<a id="sh3a-31"></a>
#### SH3A-31: Media keys 0xB0 / 0xB1 land in the mouse-look slots of keys[]

- Where: Main.cpp:117-119 (`SetKey(wParam, 1.0f)`, `MainWndProc` SH3 0x00401830); input.cpp:213-214 (`CGameInput::Update` SH3 0x004013d0)
- Origin: original
- Category: A
- Cause review: should be b; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-31)
- Kind: wrong behaviour
- Confidence: H
- What: keys[0xb0] / keys[0xb1] are the synthetic mouse-look deltas, but they are also VK_MEDIA_NEXT_TRACK / VK_MEDIA_PREV_TRACK; WM_KEYDOWN of those keys stores 1.0 there. While the mouse is not captured nothing resets them until the key-up.
- Trigger/effect: pressing a media key on a modern keyboard reads as a mouse-look movement of 1.0 for whatever polls these slots outside capture (camera code); not established which code reads them uncaptured.
- Fix idea: ignore WM_KEYDOWN/UP for 0xB0/0xB1 (they are synthetic slots).

<a id="sh3a-32"></a>
#### SH3A-32: SendGameMessage leaves *result uninitialised when the page is missing

- Where: Game.cpp:687-696, `SendGameMessage` (SH3 0x00402b50); user sh3commands/InOutCmd/MisCmd.cpp:105-108
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-32)
- Kind: wrong behaviour
- Confidence: E (code), H (page 0x3f000000 normally exists)
- What: `int r; if (obj) r = obj->Message(...); if (result) *result = r;`
- Trigger/effect: `MisCmd::CheckClosestContacts` clears a closest-contact slot depending on that garbage when the panel page is not there.
- Fix idea: `int r = 0;`.

<a id="sh3a-33"></a>
#### SH3A-33: LoadMenus reads the progress bar's "Dir" from the main menu ini, not the page's file

- Where: Game.cpp:1765, `CGame::LoadMenus` (STUB, SH3 0x004047b0); also :1616-1619 / :1697-1700 (`pos[4]` used when "Pos" is missing)
- Origin: unclear (the function is STUB; its note says the code shape matches, so probably original)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-33)
- Kind: wrong behaviour
- Confidence: E
- What: every other key of the item uses `ini` (the page's own File=... ini when the page has one), but `bar->m_dir = m_menuIni.GetPrivateProfileBool(section, "Dir", false)`. `pos[4]` is uninitialised when the Pos key is missing or short.
- Trigger/effect: a progress bar defined in a page file (menu mods) ignores its Dir key; an item without Pos gets garbage geometry.
- Fix idea: use `ini`; initialise pos to 0.

<a id="sh3a-34"></a>
#### SH3A-34: AdvanceCareerDays counts port days that were refused

- Where: Pages/CampaignUtils.cpp:488-497, `AdvanceCareerDays` (SH3 0x00445a60)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-34)
- Kind: wrong behaviour
- Confidence: E
- What: `g_daysAtBase += days;` happens before the "past 9 May 1945" refusal returns, so the refused days still count as spent in port.
- Trigger/effect: late-war careers: the port-stay bookkeeping (UpdatePortDate's `g_daysAtBase < m_1d9904` test) is off; the next patrol date is not moved on as expected.
- Fix idea: add the days only after the date check passed.

<a id="sh3a-35"></a>
#### SH3A-35: Docking check compares the same base name ten times

- Where: Pages/PageFinal.cpp:257-279, `CPageFinal::Message` (SH3 0x00455480)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (unsettled); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-35)
- Kind: wrong behaviour
- Confidence: H (intent)
- What: `for (int i = 0; i < 10; i++) { int id = m_1d9e48 + 0x2ee; if (!strcmpi(base->m_name, GetString(id))) {...} }` - `i` is unused; the comment (and the loop) suggest the flotilla's ten bases (`m_bases[i]`) were meant.
- Trigger/effect: docking at another base of the own flotilla (e.g. its next period's base) is handled as a foreign port: m_base = -1, departure from that port, the career's home base logic is skipped.
- Fix idea: compare with the flotilla's `m_bases[i] - 750` strings (switchable: gameplay change).

<a id="sh3a-36"></a>
#### SH3A-36: Several menu flotilla tables hold 8 entries while the data allow 10 (or any number)

- Where: Pages/PageCareerMain.cpp:100-169 / :224-268 (`HideDuplicateFlotillas` 0x44ee70, `PlaceFlotilla` 0x44f060, `UpdateFlotillas` 0x44f700: `m_268/m_288/m_248/m_2b0[id - 0x386]`, 8 entries); Pages/CareerUtils.cpp:1184-1195 (`UpdateCareerAfterDays` 0x442760: `m_flotList[n]` up to m_nFlotillas, array of 10); count from Flotilla.cfg NbFlotilla unbounded (game/gameinfo.cpp:3933)
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-36)
- Kind: corruption (memory)
- Confidence: E (code), H (needs a mod with 9+ flotillas; GWX has 8)
- What: the career-start page indexes its 8-entry control arrays with the flotilla index (0..NbFlotilla-1); m_flotList has 10 entries, the flotilla table 10.
- Trigger/effect: a flotilla mod with 9-10 flotillas: buttons of flotilla 9/10 alias other members (wrong page behaviour, possible CTD); 11+ corrupts CGameInfo.
- Fix idea: bound NbFlotilla to the smallest table (8) at load, or size the tables consistently.

<a id="sh3a-37"></a>
#### SH3A-37: Captain's-log edit text and small text buffers (minor)

- Where: Pages/MenuUtils.cpp:594-597 (`DrawValue` 0x448830, `char buf[32]` with `"%.*f%s"`), :612-621 (`DrawClock` 0x448900, strcpy of string 0x7fe into 32 bytes); Pages/PageConsole.cpp:66-99 (`ResetAlpha` 0x478dd0 creates a new "GameConsole" instance on every opening, `Refresh` 0x478ed0 pops a command context even when the page did not open)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-37)
- Kind: corruption (memory) / leak
- Confidence: H
- What: a huge finite value or a long translated string overflows the 32-byte stack buffers; the console leaks one runtime object per opening and can pop another page's context.
- Trigger/effect: rare (bad gauge values, translations, the developer console plugin).
- Fix idea: `_snprintf`; reuse the console instance; pop only what was pushed.

<a id="sh3a-38"></a>
#### SH3A-38: RecoverCrew overflows its list[25] stack array into the return address (CTD)

- Where: Pages/PageBarracks.cpp:5481-5512, `CPageBarracks::RecoverCrew` (SH3 0x00427bc0)
- Origin: original (frame checked: list at esp+0x18, list[25] is the return address)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-38)
- Kind: crash
- Confidence: E (overflow path), H (frequency)
- What: `int list[25]` collects the category's crew with m_a0 >= 0 (up to 16), the officer post, the damage-control records `0x6d .. 0x6d + limit[11]` when `g_541c6c == cat`, and post 11: Type VII/IX quarters (cat 6) 16+1+8+1 = 26 entries, Type XXI (cat 6/7) 28. list[25] gets record index 11, so `ret 8` jumps to 0xb; list[26..27] overwrite the arguments.
- Trigger/effect: the DC team assigned to a full crew-quarters compartment (icons 0x27a60001, sets g_541c6c) with a full DC team; damage there runs UpdateCompartment -> RecoverCrew (line 6454): crash to desktop.
- Fix idea: 121-entry list, or bound the count before each store.

<a id="sh3a-39"></a>
#### SH3A-39: RecoverCrew's DC loop starts at record 109 instead of 107

- Where: Pages/PageBarracks.cpp:5505-5510, `CPageBarracks::RecoverCrew` (SH3 0x00427bc0)
- Origin: original (`mov ecx, 0x6d` at 0x427de3)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-39)
- Kind: wrong behaviour
- Confidence: E
- What: `i = 0x6d; last = g_CrewLimits[mode*12+11].first + i;` while the DC range is g_CrewRanges[11] = 107 .. 107+limit (UpdateCrewRanges, line 2631).
- Also: the same `0x6d` start in `CPageBarracks::UpdateCompartment` PageBarracks.cpp:6425 (SH3 0x0042a770): `for (i = 0x6d; i < limit + 0x6d; i++) RefreshCrewIfDue(i);`
- Trigger/effect: the first two DC men (records 107, 108) never take casualties in the hit compartment and survive (stay assigned) when the DC team's compartment is destroyed or flooded; two records past the range are scanned.
- Fix idea: loop over g_CrewRanges[11].first .. last.

<a id="sh3a-40"></a>
#### SH3A-40: RecoverCrew can loop forever with fractional hit points

- Where: Pages/PageBarracks.cpp:5516-5542, `CPageBarracks::RecoverCrew` (SH3 0x00427bc0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-40)
- Kind: hang
- Confidence: H (stock Basic.cfg Hp values are whole numbers)
- What: members with m_a0 in (-1, 0) stay in list[] (only m_a0 <= -1 removes them) but are skipped by the `m_a0 >= 0` test, so n is not decremented: `while (count <= n)` / `while (n > 0)` spin.
- Trigger/effect: fractional Hp from a mod's Basic.cfg, a crew file HitPoints value, or the medal hit-point bonuses (lines 7999/8026), then enough hits in one tick: the game freezes.
- Fix idea: drop an entry once m_a0 < 0, or break when a pass changed nothing.

<a id="sh3a-41"></a>
#### SH3A-41: BalanceTake tests cats[k] (target index) instead of the source category

- Where: Pages/PageBarracks.cpp:5856-5857, `CPageBarracks::BalanceTake` (SH3 0x00428eb0); `GetSpecialType` line 1811 (SH3 0x00418e30)
- Origin: original (0x42903f `cmp [k*4 + cats], 0xa`)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-41)
- Kind: wrong behaviour (+ out-of-bounds read)
- Confidence: E
- What: `(cats[k] != 10 || !m_1da481[GetSpecialType(j - g_CrewRanges[10].first)])`. With the watch-plan button (line 8960: cats[3] = 10) every source seaman j gives GetSpecialType(47..62), which reads `t[6]` far out of bounds on the caller's stack and indexes career m_1da481[] with it; a real flak source with cats[k] != 10 skips the mount check.
- Trigger/effect: watch rotation buttons: swaps refused or allowed at random, hurt crew moved into flak slots whose mount is not fitted; a large stack value can fault.
- Fix idea: test `cat != 10`.

<a id="sh3a-42"></a>
#### SH3A-42: SwapCrew passes a record index where GetCategoryUsed expects a slot index

- Where: Pages/PageBarracks.cpp:1942, `CPageBarracks::SwapCrew` (SH3 0x00419420); `GetCategoryUsed` line 1351 (SH3 0x00417f60)
- Origin: original (0x41943d pushes the raw b)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-42)
- Kind: wrong behaviour (uninitialised read)
- Confidence: E
- What: `GetCategoryUsed(b, &cnt, &cat)` looks at record b+13. For b 94..105 it reports cat 11, so a hurt man is silently not swapped there (BalanceTake still sets `done` / `*changed`); for b >= 106 it returns -1 without setting `cat`, and the test reads an uninitialised local. Real DC slots are never protected.
- Trigger/effect: automatic watch / rebalance: hurt crew not replaced from the aft quarters tail or aft torpedo room; behaviour for DC slots depends on stack garbage.
- Fix idea: `GetCategoryUsed(b - 13, ...)`.

<a id="sh3a-43"></a>
#### SH3A-43: MoveToCareer mishandles "append at end" (pos = -1): the dismissed man lands in the wrong pool slot

- Where: Pages/PageBarracks.cpp:5047-5076, `CPageBarracks::MoveToCareer` (STUB, logic checked against 0x42609f..0x426101, SH3 0x00426010); `FindCareerCrew` line 271 (SH3 0x00412e60)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-43)
- Kind: corruption (recruit pool data)
- Confidence: E (path), H (frequency)
- What: with pos = -1, `for (i = n-1; i > pos; i--) e[32+i] = e[31+i];` also copies e[31] into e[32] and `e[32+pos] = r[13]` stores the man in e[31] (seaman branch: e[61] / e[62], the 30th petty officer of list A).
- Trigger/effect: dismissing a crew member when his pool list is empty or every entry outranks him: he vanishes, a stale or garbage record appears at the top of the list and can be hired (renown cost from its m_3c); with list A full the 30th petty officer is overwritten.
- Fix idea: `if (pos < 0) pos = n - 1;` before shifting.

<a id="sh3a-44"></a>
#### SH3A-44: ReturnOfficer empties the officer post before the "pool full" check

- Where: Pages/PageBarracks.cpp:5103-5116, `CPageBarracks::ReturnOfficer` (SH3 0x00426300)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-44)
- Kind: corruption (crew data)
- Confidence: E (path), H (needs 32 officer candidates)
- What: `g_Crew[m_133c].id = -1; m_1d38[..]->m_state = 1;` runs before `if (++m_134c > 32) { ShowOK; m_134c--; return; }`.
- Trigger/effect: on the "full" message the officer is gone from the boat and not in the pool; the officer count g_5fcdfc is not decremented and his icon stays, so the class limits drift.
- Fix idea: check capacity first.

<a id="sh3a-45"></a>
#### SH3A-45: m_2624 (torpedo hits at the last morale update) never initialised or reset

- Where: Pages/PageBarracks.cpp:4351 (ctor, SH3 0x0041fee0, clears only m_2620), ~9597/9615 (mission resets); used in Train line 1590 and Action line 11141
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-45)
- Kind: wrong behaviour (uninitialised member)
- Confidence: H
- What: `(c - m_2624) * g_56f2d4[grade]` uses heap garbage on the first morale tick; neither field is serialised.
- Trigger/effect: crew morale jumps to a clamp limit on the first tick after page creation; after loading a mid-patrol save the counted torpedo hits are applied again. Corrects itself after one tick.
- Fix idea: zero m_2624 with m_2620.

<a id="sh3a-46"></a>
#### SH3A-46: Crew-file Grad and officer Index used unchecked as table indices in the barracks

- Where: Pages/PageBarracks.cpp: ClampFatigue 1562, Train 1585-1597, ShowWatchCrew 1698, CrewSkill 2871, ShowQualPage 2647, ShowCrewDetails 3225/3234/3269, ResetCrewStats 2446; LoadOfficerFaces 420-422 (SH3 0x00413710)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-46)
- Kind: crash (invalid read)
- Confidence: H (edited / damaged crew file)
- What: grade indexes the 9/10-entry g_CrewData float tables and MenuStr(grade + 0xa0); officer m_34 ("Index") indexes g_OfficerFaces[52][256] for all 13 posts without an id test. (Same class as SH3A-13 in Game.cpp.)
- Trigger/effect: a large or negative value: CTD opening the barracks; mildly out of range: wrong morale/fatigue, wrong face file.
- Fix idea: clamp Grad to 0..8 and Index to 0..51 when loading.

<a id="sh3a-47"></a>
#### SH3A-47: Barracks pool list views index m_614[32] and the pool arrays past their ends

- Where: Pages/PageBarracks.cpp: UpdateSlider 1193-1207 (SH3 0x00417210), PoolPageDown 1297 (SH3 0x00417a30), PoolPageUp 5270-5277 (SH3 0x00426e20), ShowPoolRange 3360 (SH3 0x0041d4a0), ReturnOfficer 5161
- Origin: original
- Category: A
- Cause review: should be b; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-47)
- Kind: corruption (UI controls)
- Confidence: H
- What: `m_614[m_1330[0] + k]` (k up to 11, 20 in PoolPageUp) passes index 31 into m_694[] once the officer list exceeds about 20 (12 for PoolPageUp); `e[m_1330[list] + b + k]` (line 1207) reaches index 129 for list B (past pool 1).
- Trigger/effect: many officers returned to the pool: scrolling moves / hides other controls (grade badges, progress bars). No crash (m_694 holds valid pointers).
- Fix idea: bound by n and 32.

<a id="sh3a-48"></a>
#### SH3A-48: Barracks UI quirks (portrait frames, course icons, RWR picture, m_guns[6..7], dead message)

- Where: Pages/PageBarracks.cpp: portrait control m_1160 frames 417/422/4650/5130/5192 (pool frame = face, officer frame = face+32, 77 frames for faces up to 51); `ShowCourseIcons` 2570-2574 (SH3 0x0041b260, frame set from the last qualification only); `BuildQualPage` 758/902 (STUB, SH3 0x00414450: `m_state = 1` outside the NameIdx match, confirmed at 0x414f9c) and 767-775 (`m_guns[4 + extra++]` reads m_guns[6]/[7] of a [6] array); `FillOfficer` 5710 (SH3 0x00428710: `if (cat < 2 && cat > 4)` never true)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-48)
- Kind: wrong behaviour (UI)
- Confidence: E (code), H (portrait frames need faces >= 32)
- What / Trigger/effect: wrong or blank officer portraits; officers who have a course shown as lacking it; damage view shows RWR / hydrophone / sonar / radar / decoy pictures on boats without them; a wrong gun picture when M01, A01, A02 are all -100; no "post taken" message.
- Fix idea: 84 portrait frames with a separate pool range; compute "has course" over all qualifications; set m_state only on a match; stop at m_guns[5]; probably `cat < 2 || cat > 4`.

Lines 5887-11741 (from BalanceAll 0x4291a0 to SaveScrollOrigin 0x43c010, including Serialize 0x42b060, where nothing new was found). The second read-through found the RecoverCrew overflow (SH3A-38) independently; it counts up to 28 (VII/IX) / 30 (XXI) entries with q11 = 10/12, while the part-1 count (26/28) came from the default limits and was checked against the binary frame. Either way list[25] overflows. Already known in this range: course drop `r->count == 3` then `list[count]` (Message 7920/7938, NrQual consumer); unbounded `grade` into the 9-entry tables in TickCategory 6816-6843, ResetCrewState 9570-9574 and the promotion drop 8077 (same class as SH3A-46); DropCrew memmove 7074 (GROUNDWORK 2.5).

<a id="sh3a-49"></a>
#### SH3A-49: DistributeRecruits can call MoveToCategory(-1): wild pointer write (CTD)

- Where: Pages/PageBarracks.cpp:7270-7277, `CPageBarracks::DistributeRecruits` (SH3 0x0042e4b0); Pages/PageBarracks.cpp:5575-5591, `MoveToCategory` (SH3 0x00428140)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-49)
- Kind: crash / corruption
- Confidence: H (needs every earlier category full; vanilla quotas exceed the crew maximum, so modded limits)
- What: `cats[11] = {6,7,5,3,0|8,1,2,-1|9,10,11,-1}` is tried with `t < 11`, so `cats[10] = -1` is always tried last (on boat classes 0 and 3 `cats[7] = -1` too). MoveToCategory(-1) reads `g_CrewRanges[-1]` (= g_CrewRanges2[11]) and `g_CrewLimits[mode*12-1]`, copies the man there and sets `id = -1` (he vanishes), writes `m_30[-1]`, and dereferences `m_1300[-1]` (the float `m_12e4[6]` taken as a pointer).
- Trigger/effect: manning / clearing the guns or the bridge (ClickCategory 7494, drops 8548 / 8928) with the stations below full: CTD.
- Fix idea: skip `cats[t] == -1`, or return in MoveToCategory when `cat < 0`.

<a id="sh3a-50"></a>
#### SH3A-50: ResetCrewState / SetCampaignMode delete crew members that could not be placed in port

- Where: Pages/PageBarracks.cpp:9543-9552, `CPageBarracks::ResetCrewState` (SH3 0x00435300); Pages/PageBarracks.cpp:10406-10407, `SetCampaignMode` port branch (STUB, SH3 0x004378a0); leftovers from `PlaceSpecialists` 6042-6043 (SH3 0x00429490)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-50)
- Kind: corruption (crew loss)
- Confidence: E (code), H (needs categories 6, 7, 5, 3, 4 all full)
- What: ResetCrewState moves records 111..120 into 6/7/5/3/4 and then sets `crew[i].id = -1` unconditionally, so a man whose move failed is deleted (only message 0x196). 111..120 is also not the DC range 107..118 (SH3A-39). In port, SetCampaignMode clears every record left in the DC range. The class counters are not lowered until the next recount.
- Trigger/effect: opening the barracks in port after a patrol with full quarters / stations: DC men who could not be placed are lost from the career.
- Fix idea: delete only on a successful move (or keep them); use g_CrewRanges[11].

<a id="sh3a-51"></a>
#### SH3A-51: FillSecondOfficer overwrites the hurt officer of post 2 when the first move is refused

- Where: Pages/PageBarracks.cpp:6537-6556, `CPageBarracks::FillSecondOfficer` (SH3 0x0042aea0); the refusal in `AssignOfficer` 5633 (SH3 0x00428370)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-51)
- Kind: corruption (crew data)
- Confidence: E (path), H (frequency)
- What: the first loop calls `AssignOfficer(2, slots[i], true)` for the first empty post and `break`s even when AssignOfficer silently refused (`m_38[MapRankIndex(b)] >= 0.99`); the second loop then runs `AssignOfficer(slots[j], 2, true)`, i.e. `crew[2] = crew[a]` while post 2 still holds the hurt officer. Also line 6551 recomputes `m_30[slots[i]] = GetSkill(slots[i], ...)` with a post index as category (should go through MapRankIndex / UpdateRankSkill); the category actually changed is not recomputed.
- Trigger/effect: every mission frame (Action 11033) while officer 2 is unfit and the first empty post in {8,9,5,6,7,10,11,3,4,0} lies in a destroyed compartment: the second officer disappears; skill bars stale until the next 600 s tick.
- Fix idea: skip posts of destroyed compartments, or run the second loop only when `crew[2].id == -1`; call UpdateRankSkill for both posts.

<a id="sh3a-52"></a>
#### SH3A-52: UpdateWatch passes an uninitialised counts[12] to RebalanceRecovering

- Where: Pages/PageBarracks.cpp:10140-10145, `CPageBarracks::UpdateWatch` (SH3 0x00436f40); used by `RebalanceRecovering` 7149-7152 (SH3 0x0042dd50) via MoveCrew 1848
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-52)
- Kind: wrong behaviour
- Confidence: E
- What: `int counts[12];` is never filled (every other caller runs the CountUsed loop); MoveCrew tests `counts[cat] < g_CrewLimits[...]` on stack garbage. No overrun (MoveCrew uses FindEmpty2).
- Trigger/effect: at time compression above the watch-tick level, wounded crew are moved to the quarters (medic healing) or not depending on garbage; often never.
- Fix idea: `for (c = 0; c < 12; c++) counts[c] = CountUsed(c);` before the call.

<a id="sh3a-53"></a>
#### SH3A-53: Officer drag and drop tests the post index as a compartment index

- Where: Pages/PageBarracks.cpp:8239-8255, `CPageBarracks::Message` officer drop (SH3 0x0042f3e0)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-53)
- Kind: wrong behaviour (+ small out-of-bounds read)
- Confidence: E
- What: `dst = HitOfficer(true)` is a post 0..12; the code tests `m_38[dst] >= 0.99f || m_38[mk] >= 0.99f && g_Crew[GetOfficerSlot(dst)].id != -1` (AssignOfficer uses `m_38[MapRankIndex(dst)]` and `g_Crew[dst]`). `m_38[12]` reads `m_68[0]`.
- Trigger/effect: for posts 3..12 the "compartment destroyed" check (0x1a0) looks at the wrong compartment: officers can be dragged into destroyed compartments or refused for intact ones.
- Fix idea: `m_38[MapRankIndex(dst)]` and `g_Crew[dst]`.

<a id="sh3a-54"></a>
#### SH3A-54: Medal hit-point bonus wiped by the quarters clamp; recovery needs exact float equality

- Where: Pages/PageBarracks.cpp:7999 / 8026 (`Message` 0x0042f3e0, `m_a0 += HpStep1stClass / HpStep`); 6816 / 6825 / 6833-6843 (`TickCategory` 0x0042cdc0); 9574 (`ResetCrewState` 0x00435300)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-54)
- Kind: wrong behaviour (hang-like for wounded crew with modded data)
- Confidence: E (clamp), H (equality, data-dependent)
- What: TickCategory clamps fit men in quarters 6/7 back to `g_56f244[grade]` every watch tick, and ResetCrewState sets m_a0 to it whenever the page opens in port, so the medal bonus is lost. A wounded man becomes fit only when `m_a0 == g_56f244[grade]` after +1 steps.
- Trigger/effect: HpStep medals have no lasting effect; with a non-integer Hp in a modded Basic.cfg wounded crew never recover and m_a0 grows without limit.
- Fix idea: clamp to grade value + bonus; test `>=`.

<a id="sh3a-55"></a>
#### SH3A-55: Hiring is free once renown is 0 or negative

- Where: Pages/PageBarracks.cpp:6687 (`HireFromPoolAsk` 0x0042c770), 6758 / 6768 (`HireCrewAsk` 0x0042c960), 8349 (seaman drop in `Message` 0x0042f3e0); cost deducted at 5414 (`HireFromPool` 0x00427860)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-55)
- Kind: wrong behaviour (exploit)
- Confidence: E
- What: every check is `g_5f5fac > 0.0f && g_5f5fac < cost`, while HireFromPool always subtracts the cost.
- Trigger/effect: hire a recruit costing exactly the remaining renown (or start with 0): every later hire is free and renown goes ever more negative.
- Fix idea: refuse when `g_5f5fac < cost`.

<a id="sh3a-56"></a>
#### SH3A-56: Promotion PO -> officer leaves the old station in the new officer record's id

- Where: Pages/PageBarracks.cpp:8092-8101, promotion drop in `Message` (SH3 0x0042f3e0)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-56)
- Kind: wrong behaviour
- Confidence: E (code), H (effect)
- What: `*d = *r; r->id = -1;` without `d->id = MapRankIndex(s)` (HireOfficer, AssignOfficer, PlaceSpecialists all set it); the vacated category's skill is not recomputed, m_308 not set.
- Trigger/effect: the promoted officer's record keeps e.g. id 6; RefreshCrew's dummy-slot detach (3449-3460) branches on it and the value is saved as his compartment.
- Fix idea: set `d->id`, recompute the source category.

<a id="sh3a-57"></a>
#### SH3A-57: Medal award clears the wrong eligibility flag

- Where: Pages/PageBarracks.cpp:8002-8007, medal drop in `Message` (SH3 0x0042f3e0)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-57)
- Kind: wrong behaviour (UI)
- Confidence: H (meaning of `quals[]` inferred from PB_HIGHLIGHT 7522: medal k -> quals[k < 4 ? k : k + 2])
- What: for k < 3 the code sets `quals[k+1]` but never clears `quals[k]`; for k == 3 it clears `quals[5]` instead of `quals[3]`; the `k >= 4` arm inside `k <= 3` is dead.
- Trigger/effect: men stay highlighted as eligible for a medal they hold; the drop is then refused ("already has", 0x6e4).
- Fix idea: clear `quals[k]` on award.

<a id="sh3a-58"></a>
#### SH3A-58: Indices past their tables in UpdateCrew / RefreshPage / ResetCrewState

- Where: Pages/PageBarracks.cpp:9850-9860 (`UpdateCrew` 0x00435b30: `g_566898[type]` read before the `type < 200` guard; for type >= 200 `g_566960[type-200]` (values up to 43) indexes m_2714[19], m_2760[11], m_74[], g_officerTrainTime[11], career 0x1da43c + cat); 10564-10567 (`RefreshPage` 0x00438c10: m_35d8 = 12 when no g_subAmmoCfg entry matches, read at 7380 `ShowCategoryInfo` 0x0042e800, same class as SH3A-20); 9540 / 9587-9591 (`ResetCrewState`: `bool touched[11]` written at index 11 for posts 11/12 and records 107..118; category 11 never refreshed)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-58)
- Kind: crash / corruption
- Confidence: H (zone types >= 200, mod boats), E for touched[11] (one byte, probably frame padding)
- Fix idea: skip zones with type >= 200 first; clamp the ammo index; `bool touched[12]`.

<a id="sh3a-59"></a>
#### SH3A-59: Repair of the second unit of duplicate equipment writes the first unit's slot

- Where: Pages/PageBarracks.cpp:9878-9888, `UpdateCrew` (SH3 0x00435b30) -> `TrainItem` 6309-6317 (SH3 0x0042a130)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3a-59)
- Kind: wrong behaviour (minor)
- Confidence: E
- What: the second unit of item 2 / 0xf is remapped to 0x12 / 0x14 but `TryTrainItem(&c->m_damage, c->m_type->m_id, ...)` gets the original id, so `g_5fd860[g_566960[id]]` and the "repaired" log entry refer to the first unit.
- Trigger/effect: on repair ticks the first unit's published damage (read by the sim) briefly takes the second unit's value; the log names the wrong unit.
- Fix idea: pass the remapped index.

<a id="sh3a-60"></a>
#### SH3A-60: Unchecked lookups in the barracks page

- Where: Pages/PageBarracks.cpp:9777-9784 (`UpdateCrew`: cached FindSubObjectByID(0, 0x2e7a6593) -> m_damage), 10464-10465 (`RefreshPage`: HFindByID +0x130 -> +0x5c), 10683 (`ResetAlpha` 0x00439860: FindGameObjectB(0x62000000) +0x108), 6444 (`UpdateCompartment`: `g_pSubWeapon->GetSelectionA()`, while UpdateWatch 10096 tests g_pSubWeapon); every FindByID of SaveScrollOrigin 0x43c010 (menu mods)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-60)
- Kind: crash
- Confidence: H
- Fix idea: NULL tests with an early return.

<a id="sh3a-61"></a>
#### SH3A-61: Reconstruction views smaller than their real use (latent, ours)

- Where: SH3/CrewData.h `f_5fd860[16]` (indexed up to 43: PageBarracks.cpp 9888, 6353, loops `< 44` at 10850 / 11060); Pages/PageBarracks.h:312 `m_694[32]` (SaveScrollOrigin 11457 writes [35]); Pages/PageBarracks.h:436 `m_2760[11]` (index 11 = m_278c, used 10500-10502, 10634, 9984); SH3/GameShared.h:410 `m_1da452[17]` (Action 11043 clears `i < 44`)
- Origin: ours (reconstruction)
- Category: A
- Cause review: ours; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-61)
- Kind: corruption (latent)
- Confidence: E
- What: the accesses land in the following pads / members at the original offsets, so the matched build is correct, but a rebuild with other layouts, bounds checking or a new compiler (VS2022, x64) would corrupt neighbours.
- Fix idea: size the views to their real extent (f_5fd860[46], m_694[36], m_2760[12], m_1da452 up to 0x42 bytes).

<a id="sh3a-62"></a>
#### SH3A-62: A career save at sea in the first patrol shows the departure point of the memory before the career records

- Where: SH3/Pages/CareerUtils.cpp UpdateCareerStatus (SH3 0x004412d0: `m_careers[career][cur - 1]` for m_crtPort -1); game/gameinfo.cpp CGameInfo::LoadCareer (0x004fe8d0: m_crtPort -1 for a save at sea, record cur - 1 filled only for cur > 0)
- Origin: original (reported 2026-12-19; added after the audits)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-62)
- Kind: corruption (read past the start of an array)
- Confidence: E
- What: the loading screen's patrol description of a first-patrol save at sea takes the departure point, heading and port name from record -1.
- Trigger/effect: zeros (x86) or garbage (x64) in "Departure Point ..., Heading ..." on GWX's loading screen.
- Fix idea: use record 0 when cur is 0.

#### SH3A-63: CGameInfo never initialises the departure point; career records and Careers.cfg get heap garbage

- Where: game/gameinfo.cpp CGameInfo::CGameInfo (the three members are not set); SH3/Pages/CareerUtils.cpp UpdateCareerStatus / SaveCareer and CGameInfo::LoadCareer copy them into career records
- Origin: original (found 2026-12-19; added after the audits)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-63)
- Kind: corruption (uninitialised data written to career saves)
- Confidence: E
- What: the departure point copied into career records and Careers.cfg is uninitialised heap memory when no setter ran in that session.
- Trigger/effect: garbage departure point in Careers.cfg and on the loading screen (0xC0 values under page heap).
- Fix idea: zero the three members in the constructor.

#### SH3A-64: CGameInfo leaves more members uninitialised: crew flags 22-65 (saved to the .sav), the career-change and quit-after-save flags, the current port

- Where: game/gameinfo.cpp CGameInfo::CGameInfo; readers CGameInfo::Serialize, SH3/Pages/PageFinal.cpp, the event reports
- Origin: original (found 2026-12-19 by the uninitialised-data sweep)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3a-64)
- Kind: corruption (uninitialised data written to saves / deciding career-file writes)
- Confidence: E
- What: m_crewFlags[22..65], m_careerChangePending, m_quitAfterSave and m_crtPort are read before any setter on some paths.
- Trigger/effect: latent on a normal heap (fresh zeroed pages); garbage under page heap.
- Fix idea: zero them in the constructor.

### sh3.exe: pages F-Z (SH3B)

<a id="sh3b-01"></a>
#### SH3B-01: Save page writes past the object when SingleMissions/Replays holds more than 50 saves

- Where: PageSaveInGame.cpp:50-78 (line 71), `CPageSaveInGame::ScanDir` (SH3 0x46f320), called from `FillList` 0x46f4c0 (line 100).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-01)
- Kind: crash / memory corruption
- Confidence: E
- What: `strcpy(m_names[n], base); ... n++` runs for every `*.sav` (or replay) file in the folder, with no test against `m_names[50][0x100]` (PageSaveInGame.h). `m_names` is the last member (+0xa38) and `sizeof == 0x3c38` ends exactly at `m_names[50]`. The 51st file is therefore copied into the next heap block.
- Trigger/effect: open the in-mission save page in a single mission (or the replay save) once `<data>\SingleMissions` holds 51 or more saves. This corrupts the heap: a later CTD or random behaviour.
- Fix idea: stop at 50, or make `m_names` dynamic. The list box can take more.

<a id="sh3b-02"></a>
#### SH3B-02: Deleting a replay leaves stale list entries: the next delete or play hits the wrong replay

- Where: PageReplay.cpp:103-112 `CPageReplay::LoadList` (0x470cb0), and 157-164 / 166-168 `CPageReplay::Message` (0x470e10).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-02)
- Kind: corruption (data loss)
- Confidence: E
- What: delete calls `DeleteSaveFiles(e->m_dir, e->m_name); LoadList();`. LoadList clears only the list box (`m_listBox->Clear()`). `ScanDir` then appends new `CReplayEntry`s to `m_entries`, which is never cleared, so the list box and `m_entries` no longer correspond. `m_entries.Get(sel)` keeps returning the old entries: the deleted one at the old index, and for every later row the entry one row above.
- Trigger/effect: delete replay N, then (without leaving the page) delete or play a replay further down the list. The replay above the one selected is deleted (data loss) or played. The leak grows with each delete. Compare PageLoadInMission.cpp:192-193, which removes the entry properly.
- Fix idea: `m_entries.Clear()` at the start of LoadList (Refresh already does it).

<a id="sh3b-03"></a>
#### SH3B-03: Replays saved during a career cannot be played back normally (.dte and .msf in the wrong place)

- Where: PageSaveInGame.cpp:421-431 (`CPageSaveInGame::Message` 0x470310, `m_934 == 3` career arm), with `SaveReplay` 0x46fed0, and PageReplay.cpp:107-109 / 177-195 (`LoadList` 0x470cb0, `Message` 0x470e10).
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-03)
- Kind: wrong behaviour
- Confidence: H
- What: in a career the replay goes through `SaveReplay(false)`: command 0x130 writes `<name>.rep` into `m_replayDir = <data>/Replays`, and no `.msf` is written. The start date is written as `sprintf(buf, "%s/%s.dte", m_saveDir, ...)`, i.e. into the patrol save folder, not beside the .rep. The replay page lists data/Replays entries as type 0, and type 0 needs `<name>.msf`. Type 1 (.dte) is only looked up in `GetPlayerPath()` and in subfolders whose name matches `*.rep`, so a patrol folder `<player>\<n>` is never scanned.
- Trigger/effect: save a replay during a career, then try to play it from the main menu. Whether `IMissionWriter::Write` fails on a missing .msf was not checked. If it does, Play does nothing; if not, the start date is wrong.
- Fix idea: write the .dte next to the .rep (`m_replayDir`), and in PageReplay take type 1 when `<name>.dte` exists.

<a id="sh3b-04"></a>
#### SH3B-04: Replay Play switches the multiplayer master to replay mode before steps that can fail

- Where: PageReplay.cpp:174-195, `CPageReplay::Message` (0x470e10).
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-04)
- Kind: wrong behaviour
- Confidence: H
- What: `mp->SetHost(2)` comes first. A failing `date.Load`, `w->Write` or `Command(0x65)` then just `break`s, and the host stays 2.
- Trigger/effect: a missing or damaged .dte/.msf. The menus that follow run with the master in replay mode (the main menu sets the host again for most buttons, but not for Settings/Replays).
- Fix idea: restore the previous host on the failure paths.

<a id="sh3b-05"></a>
#### SH3B-05: Load-career list overflows m_saveLines[patrol][50] above 50 saves per patrol

- Where: PageLoadCareer.cpp:283-297 and 358-373, `CPageLoadCareer::FillList` (SH3 0x4693e0, STUB: structure matched, logic audited). Header PageLoadCareer.h: `m_saveLines[100][50][0x100]`.
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-05)
- Kind: memory corruption / wrong display
- Confidence: E (code), H (effect)
- What: `for (j < m_patrols[career][i].m_nSaves) sprintf(m_saveLines[i][j], ...)`. `m_nSaves` can be up to 100 (and more, see the known `GetSavedFilesPerPatrol` bug), but the inner dimension is 50.
- Trigger/effect: a patrol with 51+ saves, which is plausible in long patrols for players who save often. Lines 50+ of patrol i are written into patrol i+1's buffers, and patrol i+1's loop then overwrites them, so the list shows wrong labels (the list keeps pointers). For the last array row (patrol index 99) the overflow reaches `m_145118`/`m_infoText` and the control pointers (CTD).
- Fix idea: size `m_saveLines` like `m_saves` (100), or clamp j.

<a id="sh3b-06"></a>
#### SH3B-06: A missing .sav file gives uninitialised dates: garbage list text and random deletion of saves

- Where: CareerUtils.cpp:1058-1071 `GetFileWriteTime` (0x4415e0). Callers: PageLoadCareer.cpp:287-296 / 362-372 (FillList 0x4693e0), 487-507 (Message 0x46a400, delete) and 669-688 (load).
- Origin: original
- Category: A
- Cause review: confirmed for the delete path; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-06)
- Kind: corruption (save loss) / memory
- Confidence: H
- What: when `GetFileTime` fails (the handle is INVALID_HANDLE_VALUE because `<save>.sav` is missing), the function returns false without writing `out`, `*date` or `*time`, and no caller checks the result.
  - FillList prints the uninitialised `char date[0x100]` with `%s` into a 0x100-byte line. That is a read past the buffer, and the line can overflow.
  - Delete and load compare `date2 > date1 || (date2 == date1 && time2 >= time1)` on uninitialised locals and then call `DeleteSaveFiles` and remove `crew_config_*.cfg`.
- Trigger/effect: the save list is built from `crew_config_<name>.cfg` names, so this happens whenever a crew file exists without its .sav. That is exactly the "phantom save" state of the known SaveCareerGame bug, or a .sav removed by hand or by antivirus. Loading or deleting a save in that patrol can then delete arbitrary other saves of the patrol.
- Fix idea: initialise `out` to "" and the dates to 0 when GetFileTime fails. In the delete loops, skip saves whose date could not be read.

<a id="sh3b-07"></a>
#### SH3B-07: Load-career page copies the medals of the wrong patrol (list row used as patrol index)

- Where: PageLoadCareer.cpp:319-328, `CPageLoadCareer::FillList` (0x4693e0).
- Origin: original
- Category: B
- Behaviour review: kept as is (not a bug); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-07)
- Kind: wrong behaviour
- Confidence: E
- What: `m_list->SetSelection(m_curPatrol - 1); sel = m_list->m_sel; ... g_PlayerMedals[m] = m_careers[career][sel].m_medals[m];`. List rows include in-progress lines and save lines, so row `sel` is not patrol `sel`. The selection handler (line 441-446) does it right through `e->m_patrol`.
- Trigger/effect: open Load career with saves listed and press Awards before changing the selection: the awards page shows another patrol's medals.
- Fix idea: take the CCareerEntry of `sel` and use its `m_patrol`.

<a id="sh3b-08"></a>
#### SH3B-08: Loading a career save changes career state and game mode before the load can fail

- Where: PageLoadCareer.cpp:647-665, `CPageLoadCareer::Message` (0x46a400, STUB, logic audited).
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-08)
- Kind: corruption (state) / wrong behaviour
- Confidence: E
- What: `LoadCareer(e->m_patrol, e->m_10); InitBoat(); LoadCrewFile(0, sav); g_gameMode = 7; mp->SetHost(3); if (!Command(0xc9)) { ShowLoadError(); break; }`. On failure the career is left switched to that patrol, the crew is replaced by the save's crew, the mode is 7 and the host is 3. The player then starts the patrol from the menu with mixed state.
- Trigger/effect: a damaged or missing .sav/.isf (GROUNDWORK 2.4). After "load failed" the career menu shows the save's crew and boat, and the next Start uses them.
- Fix idea: run the 0xc9 command (or a file check) first, or restore the career with LoadCareer of the previous patrol on failure.

<a id="sh3b-09"></a>
#### SH3B-09: Deleting a completed patrol leaves the save files of the later patrols

- Where: PageLoadCareer.cpp:552-556 and 611, `CPageLoadCareer::Message` (0x46a400).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-09)
- Kind: corruption (stale saves)
- Confidence: H
- What: the "roll back to completed patrol" arm deletes `for (i = e->m_patrol + 1; i < m_curPatrol - 1; i++) DeleteFiles(<player>\<i>, 0)`, so it skips folders `m_curPatrol - 1` and `m_curPatrol`. The type-1/3 arm (line 479) uses `i < m_curPatrol`. No DeletePatrolFolders call follows here (the load path does call it).
- Trigger/effect: after rolling back, the folders of the removed patrols still hold their `crew_config_*.cfg` and .sav files. When the player reaches that patrol number again, `GetSavedFilesPerPatrol` lists the old timeline's saves, and loading one mixes careers.
- Fix idea: delete up to `m_curPatrol` inclusive, or call DeletePatrolFolders(e->m_patrol + 1).

<a id="sh3b-10"></a>
#### SH3B-10: Delete confirmation text chosen by comparing a patrol index with the row count

- Where: PageLoadCareer.cpp:459, `CPageLoadCareer::Message` (0x46a400).
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-10)
- Kind: wrong behaviour
- Confidence: E
- What: `if (e->m_patrol < list->m_numItems - 1)` picks between "delete this and all later" (0x6f2) and the plain delete prompt (0x7a7). It compares a patrol number with a list-row count, so the wrong warning is shown when saves are listed.
- Trigger/effect: the player is not warned that later patrols and saves will be deleted.
- Fix idea: compare with the last entry's patrol, or test whether entries follow `m_sel`.

<a id="sh3b-11"></a>
#### SH3B-11: Patrol report crashes on an equipment path without '/'

- Where: PagePatrolHist.cpp:164-169, `CPagePatrolHist::ShowPatrol` (0x462500).
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-11)
- Kind: crash
- Confidence: E (code), H (data)
- What: `sprintf(name, "%s", strrchr(PH_REC(index).m_e0[0], '/') + 1); name[strlen(name) - 4] = 0;`. With no '/' in the string, strrchr returns NULL and the code reads address 1. With a name shorter than 4 characters it writes before `name`.
- Trigger/effect: the E01 path comes from Careers.cfg. A hand- or tool-edited career, a backslash path (`data\..`), or an empty value other than "NULL" crashes the logs page.
- Fix idea: test the strrchr result, and test `strlen >= 4`.

<a id="sh3b-12"></a>
#### SH3B-12: Patrol list label sprintf into 28 bytes from a localized format

- Where: PagePatrolHist.cpp:257-262, `CPagePatrolHist::FillPatrolList` (0x463760).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-12)
- Kind: memory corruption
- Confidence: H
- What: `char buf[28]; sprintf(buf, MenuStr(0x5f), number + 1);`. A translated "Patrol %d" longer than about 22 characters overflows the stack buffer.
- Trigger/effect: community translations or modded menu strings; a CTD when the patrol report page opens.
- Fix idea: `_snprintf` into a larger buffer.

<a id="sh3b-13"></a>
#### SH3B-13: U-boat aces page writes the player row past the ace tables when UboatAces.cfg has 40 entries

- Where: PageUboatAces.cpp:342-344 and 360, `CPageUboatAces::FillList` (0x465130).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-13)
- Kind: memory corruption
- Confidence: H
- What: the player is stored in slot `m_nAces`: `strcpy(AcesUA()->m_name[AcesLastUA()], g_PlayerName)`. The tables are `[40]` (`m_name[40][0x100]`, `m_count[40]`). With exactly `Nb=40` (no overflow in LoadAces) the name lands on `m_count[0..]`, and the next FillList reads `m_year[0][huge]`, an out-of-bounds read. Stock/GWX have Nb=32. LoadAces itself (game/gameinfo.cpp:875) has no bound either; that function belongs to the gameinfo module.
- Trigger/effect: an aces mod with 40 entries: garbage or a crash on the second visit to the page.
- Fix idea: clamp `m_nAces` to 39 in LoadAces, or keep the player row outside the table.

<a id="sh3b-14"></a>
#### SH3B-14: Career-folder list: no count bound, and folder names strcpy'd into 0x32 / 0x34 / 0x31-byte buffers

- Where: PageSetPlayerName.cpp:70-105, `CPageSetPlayerName::ListCareers` (0x4527f0), and lines 196, 202, 216, 220 (`Message` 0x452a20).
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-14)
- Kind: crash / memory corruption
- Confidence: E (code), H (data)
- What: every subfolder of `<user>\data\Cfg\Careers` is `strcpy`'d into `m_names[n++]` (`char m_names[100][0x32]`), with no bound on n and with names up to 259 characters. Selecting a row then does `strcpy(m_oldName /*0x34*/, item)` and `strcpy(g_PlayerName /*0x31, 0x5f5f60*/, ...)`.
- Trigger/effect: players often keep backup copies of career folders with long names (e.g. "Kretschmer backup before patrol 7"). A name of 0x32+ characters overruns into the next slot; on the last slot, or through m_oldName, it overwrites `m_back`/`m_highlight`/`m_14ec` (CTD on the next hover). Selecting such a folder overflows `g_PlayerName` into the globals after it (g_startYear 0x5f5fb4 and others). 100+ folders overflow the page object.
- Fix idea: skip names of 0x31+ characters (they cannot be career names: the edit box allows 17), and stop at 100.

<a id="sh3b-15"></a>
#### SH3B-15: ListCareers: getcwd into a smaller buffer; cwd not restored on one path

- Where: PageSetPlayerName.cpp:72-101, `CPageSetPlayerName::ListCareers` (0x4527f0).
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-15)
- Kind: memory corruption / wrong behaviour
- Confidence: E
- What: `char cwd[0x100]; getcwd(cwd, 0x104)` can overrun by 4 bytes with a deep game path. The `h == -1` early return skips `chdir(cwd)`, leaving the process in the Careers folder, so later relative `data\...` paths fail. (The return is nearly unreachable because "*" always matches ".".)
- Trigger/effect: a game installed under a path of 256-259 characters: stack corruption at career start.
- Fix idea: size the buffer MAX_PATH and restore the cwd on every exit.

<a id="sh3b-16"></a>
#### SH3B-16: Museum: changing the side keeps category 0 without matching it to the list; sides without warships/merchants index an empty list

- Where: PageMuseum.cpp:622-633, `CPageMuseum::Message` (0x4683c0), then `FillYears` 0x468060 (line 530) and `ShowUnit` 0x467b40 (line 430).
- Origin: original
- Category: B (the classes shown change)
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-16)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-16)
- Kind: crash / wrong behaviour
- Confidence: H
- What: on a side change the code sets `m_category = 0; m_unit = 0`, refills the category list (whose first item may be aircraft or ground units), and never calls `GetCategory`. If the side has no units in `m_lists[0]`, `FillClasses` adds nothing, and `FillYears`/`ShowUnit` read `m_lists[0].m_items[0]` (NULL or garbage), giving a CTD. If it has some, the class list shows list 0 while the category list highlights another category.
- Trigger/effect: choose a nation with only aircraft or land units in the museum (mods with extra nations; stock data not checked).
- Fix idea: after FillCategories, set `m_category = GetCategory(...)`, and return early when the selected list has no matching unit.

<a id="sh3b-17"></a>
#### SH3B-17: Museum ShowUnit dereferences unchecked platform and template unit

- Where: PageMuseum.cpp:433-464, `CPageMuseum::ShowUnit` (0x467b40).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-17)
- Kind: crash
- Confidence: H
- What: `plat = FindPlatform(unit->m_name, type)` is used as `plat->m_eType` with no NULL test. `sea`/`air` stay NULL when the museum mission has no template unit of that kind, and `new CUnit(NULL)` copies from NULL.
- Trigger/effect: a unit library entry without a platform, or a museum mission without a land template (mods): CTD when that class is selected.
- Fix idea: return when `plat`, `sea` or `air` is NULL.

<a id="sh3b-18"></a>
#### SH3B-18: Museum leaks the side table on every visit

- Where: PageMuseum.cpp:170-182 `LoadSides` (0x467480), with ResetAlpha 0x4680f0 and Refresh 0x467150.
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-18)
- Kind: leak
- Confidence: E
- What: each ResetAlpha calls LoadSides, which `EngAlloc`s `m_sides` again. Refresh only resets `m_nSides`. The table is freed only in the destructor.
- Trigger/effect: a small leak per museum visit.
- Fix idea: free `m_sides` in Refresh, or allocate once.

<a id="sh3b-19"></a>
#### SH3B-19: Museum GetCategory strcpy of a localized string into 20 bytes

- Where: PageMuseum.cpp:152-153, `CPageMuseum::GetCategory` (0x467380).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-19)
- Kind: memory corruption
- Confidence: H
- What: `char name[20]; strcpy(name, ListItem(m_categories, sel));` where the items are menu strings 0x59b..0x59e.
- Trigger/effect: a translation with a category name of 20+ characters: stack overflow when the category list is clicked.
- Fix idea: compare the item pointer or text directly, without the copy.

<a id="sh3b-20"></a>
#### SH3B-20: Transfer page: more than 8 flotillas overflow m_ids[8] into the icon pointers

- Where: PageTransfer.cpp:118-129 and 136-141, `CPageTransfer::FillFlotillas` (0x466080).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-20)
- Kind: crash
- Confidence: H (data)
- What: `m_ids[n] = ...` for every flotilla active at the date, and `for (j = n; j < m_nFlotillas; j++) m_ids[j] = -1;`. Both index `int m_ids[8]` (+0x108) by the total flotilla count. Index 8 and up overwrite `m_icons[]` (+0x128), and `m_icons[i]->m_current = ...` then dereferences 0xffffffff.
- Trigger/effect: Flotilla.cfg with NbFlotilla > 8 (stock and GWX use 8, GWX KC Alternative Flotillas too). Opening Logs > Transfer gives a CTD.
- Fix idea: clamp to 8.

<a id="sh3b-21"></a>
#### SH3B-21: Transfer page quits the game with exit(0) when no flotilla is active at the date

- Where: PageTransfer.cpp:130-133, `CPageTransfer::FillFlotillas` (0x466080). The same pattern is in PageTorpedo.cpp:484-486/498-501/... `CPageTorpedo::InitRoom` (0x40c4b0): "No CSubTorpedoCtrl*" or a torpedo type >= 11 gives a MessageBox and `exit(0)`.
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-21)
- Kind: crash (silent exit to desktop)
- Confidence: E (code), H (trigger)
- What: `if (m_ids[m_flotSel] == -1) { m_flotSel = 0; if (m_ids[0] == -1) exit(0); }`. This happens when no flotilla's date range contains career date + 28 days (0x9d80 min). InitRoom shows a MessageBox (likely invisible behind a full-screen device) and exits on a bad torpedo configuration.
- Trigger/effect: late-war careers (e.g. April/May 1945 when the flotillas' end dates come earlier, or mods with different end dates) opening the Transfer page; torpedo mods with type ids >= 11. The game vanishes without saving, a classic "CTD" report.
- Fix idea: show "no flotilla available" and leave the page; for the torpedo room, clamp or skip the bad entry and log it.

<a id="sh3b-22"></a>
#### SH3B-22: Transfer with no flotilla checked sets m_flotSel = -1

- Where: PageTransfer.cpp:236-252 (0xaaaa0005) and 201-226 (0xaaaa0004), `CPageTransfer::Message` (0x4664f0, STUB, logic audited).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-22)
- Kind: crash / corruption
- Confidence: H
- What: unchecking the selected box sets `m_sel = -1`. `m_transfer->m_focusable = 1` is still set whenever `i != m_flotSel`. Pressing Transfer, if `CanTransfer()` passes (rank 13, or the 0x14f medal, or the transfer rules), runs `m_flotSel = m_sel (-1); ... f = m_ids[-1] - 0x386; m_flotillas[f]...`. That reads the field before `m_ids` and indexes the flotilla table with garbage, and stores the -1 selection into the career (saved).
- Trigger/effect: check another flotilla, uncheck it, press Transfer. Whether a click can uncheck a box depends on MenuCheckBox (not verified).
- Fix idea: refuse Transfer when `m_sel == -1`, and clear `m_focusable` on uncheck.

<a id="sh3b-23"></a>
#### SH3B-23: Transfer stores both departure coordinates into DeparturePointLong (wrong element, latitude never updated)

- Where: PageTransfer.cpp:219-220, `CPageTransfer::Message` (0x4664f0). The comment there states sh3.exe does the same.
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-23)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-23)
- Kind: wrong behaviour
- Confidence: E (code), H (whether it is later overwritten)
- What: `for (k < 2) CareerI()->m_1d9e50 = m_flotillas[f].m_departurePoint[j][k];` writes both values to `m_departurePointLong` (+0x1d9e50); `m_departurePointLat` (+0x1d9e58) is never set. The source index `(j*10 + k)` also reads longitudes of bases j*10 and j*10+1, not the long/lat pair of base j (`CampaignUtils.cpp:463-464` and `CareerUtils.cpp:1001-1002` read `m_departurePointLong[b]` / `m_departurePointLat[b]`).
- Trigger/effect: after a transfer the career record (CareerUtils.cpp:1026) and `PLAYER_SUBMARINE DeparturePointLong/Lat` can hold a mixed position (new longitude, old latitude) until the career code recomputes them from `m_base`. A wrong start position is possible.
- Fix idea: `m_departurePointLong = ...Long[j]; m_departurePointLat = ...Lat[j];`, as CampaignUtils does.

<a id="sh3b-24"></a>
#### SH3B-24: CanTransfer checks only 9 of the 10 medal slots (suspicious)

- Where: PageTransfer.cpp:70-72, `CPageTransfer::CanTransfer` (0x465da0).
- Origin: original
- Category: B
- Behaviour review: kept as is (not a bug); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-24)
- Kind: wrong behaviour
- Confidence: H
- What: `for (m = 0; m < 9; m++) if (g_PlayerMedals[m] == 0x14f) return true;`. `g_PlayerMedals` has 10 entries (CareerUtils.cpp `[10]`, PageLoadCareer `m < 10`). A Knight's Cross stored in slot 9 does not unlock free transfers. Whether slot 9 can hold 0x14f was not settled.
- Trigger/effect: a transfer is refused although the player holds the medal.
- Fix idea: `m < 10`.

<a id="sh3b-25"></a>
#### SH3B-25: ResetCrewSlots writes m_compCrew[-1][-1] when the paired crew station is missing

- Where: PageUboat.cpp:669-670 and 693-694, `CPageUboat::ResetCrewSlots` (0x4587a0).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-25)
- Kind: memory corruption
- Confidence: E (code), H (data)
- What: after a checked `FindCrewValue(4)` (or `6`), the second lookup `FindCrewValue(&a, &b, 0x2b)` (or `3`) is used without the -1 test: `GIU()->m_compCrew[a][b] = ...`. When the boat's compartment table lacks station 0x2b (or 3), this writes `m_compCrew[-1][-1]`, 64 bytes before the table (a career field).
- Trigger/effect: a crew/compartment mod in which a boat has the hydrophone or radar station without its partner. This happens at career start or on a boat change, and the career data is silently corrupted.
- Fix idea: test `a != -1 && b != -1` again.

<a id="sh3b-26"></a>
#### SH3B-26: Boat config lookups not found: g_subAmmoCfg[-1] / [12]

- Where: PageUboat.cpp:522-531 `FindRoomCfg` (0x458280), used unchecked at lines 544, 574, 619, 648, 2019. The 12-entry loops at 1523-1530 (`SetCampaign` 0x45b780), 2369-2373 (`SetupBoat` 0x45e6a0), 2550-2554 (`SelectBoat` 0x45f760) and 2598-2723 (`SwitchCampaign` 0x45f880) use `i == 12`. Also PageShell.cpp:191-194 (`OnOpen` 0x411030, loop to 11).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-26)
- Kind: memory corruption (out-of-bounds read/write source)
- Confidence: H
- What: no caller tests for "not found". The indexes into `m_guns[year - m_year[0]]`, `m_upgrades[...]` and `m_renown[...]` are also unbounded when the career year is outside the boat's NbYears.
- Trigger/effect: a boat type/version without a SUBMARINE_AMMO entry, or a career date past the table (mods), produces garbage boat types, guns and prices.
- Fix idea: return or skip when the index is not found, and clamp the year row to `m_nbYears - 1`.

<a id="sh3b-27"></a>
#### SH3B-27: Default conning tower at career start is looked up with a 1939-based row

- Where: PageUboat.cpp:574, `CPageUboat::FillTypeList` (0x458370).
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-27)
- Kind: wrong behaviour
- Confidence: E
- What: `g_subAmmoCfg[cfg].m_guns[m_boatDefs[i].m_year - 1939][0]`. Everywhere else the row is `year - g_subAmmoCfg[cfg].m_year[0]` (UpdateBoatType line 544, ResetGuns 2019). For boats whose table starts after 1939 (IXD2, XXI, VIIC/41 ...) the wrong row is read, possibly past NbYears.
- Trigger/effect: on the tower tab before the first patrol, the default tower is not highlighted (or a wrong one is).
- Fix idea: use `m_boatDefs[i].m_year - g_subAmmoCfg[cfg].m_year[0]`.

<a id="sh3b-28"></a>
#### SH3B-28: Non-default tower: guns taken from m_boatDefs[cfg] (boat config index) instead of the tower's own entry

- Where: PageUboat.cpp:2026-2029 `CPageUboat::ResetGuns` (0x45d7c0), and 2376-2385 `CPageUboat::SetupBoat` (0x45e6a0).
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-28)
- Kind: wrong behaviour
- Confidence: H
- What: `GIU()->m_equip[i] = UCareer()->m_boatDefs[cfg].m_guns[i - 1]`, where `cfg` is the g_subAmmoCfg index (0..11). BuyBoat (line 2524) indexes the same table by tower type (`m_boatDefs[GIU()->m_boatType]`).
- Trigger/effect: at career start with a tower other than the year's default, the gun mounts and their availability come from an unrelated tower definition (slots shown or hidden wrongly, a gun on a mount the tower lacks).
- Fix idea: index by `GIU()->m_boatType`.

<a id="sh3b-29"></a>
#### SH3B-29: Buying a flak gun for slot 2 mounts and charges it twice, after a single renown check

- Where: PageUboat.cpp:1328-1343, `CPageUboat::InstallGun` (0x45ac10).
- Origin: original (noted in the source comment, not in the bug lists)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-29)
- Kind: wrong behaviour
- Confidence: E
- What: `if (g_PlayerRenown < cost) refuse; ... g_PlayerRenown -= cost; if (slot == 2 && m_equip[3] >= -1) { m_equip[3] = type; g_PlayerRenown -= cost; }`. The second charge is not checked against the remaining renown.
- Trigger/effect: renown goes negative; the player pays double for one twin mount.
- Fix idea: check `2 * cost` when slot 3 will be filled, or charge once.

<a id="sh3b-30"></a>
#### SH3B-30: Emblem is changed before the renown test: a refused purchase still gives the emblem

- Where: PageUboat.cpp:1378-1388, `CPageUboat::InstallEquip` (0x45afb0).
- Origin: original (the comment says "the emblem shown changes"; in fact the career's emblem field changes)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-30)
- Kind: wrong behaviour
- Confidence: E
- What: `sprintf(GIU()->m_e0[0], "data/emblems/subemblems/...%s.tga", ...)` and ShowEmblem run before `if (g_PlayerRenown < m_emblemCost) return;`. `m_e0[0]` is the career's emblem and is saved. The sprintf also takes a file name of up to 255 characters plus a 40-character prefix into `m_e0[0]` (size not checked here).
- Trigger/effect: the player gets the emblem for free after "not enough renown".
- Fix idea: test the renown first.

<a id="sh3b-31"></a>
#### SH3B-31: Loading a torpedo into an empty slot returns "type 13" to the stock

- Where: PageUboat.cpp:1426-1484, `CPageUboat::LoadTorpedo` (0x45b2c0).
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-31)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-31)
- Kind: memory (out-of-bounds read) / wrong behaviour
- Confidence: H
- What: `old` is the slot's bitmap frame. An empty slot is frame 13 (PageTorpedo.cpp:630/702/726 `m_current == 13`). With no stock line of type 13, the code runs `sprintf(m_itemLines[13], ..., MenuString(m_torpInfo[13].m_type + 0x3d4))` and `new CUboatItem(m_torpInfo[13].m_type, 1)`. `m_torpInfo` has 10 entries, so +0x1feb3c + 13*0x18 reads the boat definitions.
- Trigger/effect: if an empty slot can be selected in port (to be confirmed in-game), the stock gains a bogus torpedo line, and loading it costs garbage renown.
- Fix idea: skip the return-to-stock step when `old` is 13 (or not in 0..9).

<a id="sh3b-32"></a>
#### SH3B-32: Snorkel purchase uses m_bac[0] item 2 (fixed index) and the wrong group's refit days

- Where: PageUboat.cpp:2249-2255 and 2284-2285, `CPageUboat::BuyEquip` (0x45e380).
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-32)
- Kind: wrong behaviour
- Confidence: H
- What: for g == 7, `e = m_bac[0].Get(2)` (else 1, else 0), not the item named 0x4ee. The price comes from `m_equipCfg[0]`, but the time from `m_equipCfg[g].m_daysSpent` with g = 7.
- Trigger/effect: with more than three engine-group items available (mods, later years), "buy snorkel" installs whatever is third in the list into the snorkel slot, and the refit time comes from another group.
- Fix idea: search m_bac[0] for the 0x4ee item, and use `m_equipCfg[0].m_daysSpent` for group 7.

<a id="sh3b-33"></a>
#### SH3B-33: Boat-class info box decodes VIIC/41 and VIIC/42 from the wrong characters

- Where: PageUboat.cpp:3165-3174, `CPageUboat::Message` 0xaaaa000e tab 0 (0x4602e0).
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-33)
- Kind: wrong behaviour (display)
- Confidence: E
- What: `*(int*)m_list->GetItem(p) == '14/C'` compares the first 4 characters ("VIIC") instead of `GetItem(p) + 3`, as SwitchCampaign does (line 2592/2594). The /41 and /42 lines are therefore always shown as VIIC (version 1).
- Trigger/effect: the player sees the VIIC description and price when selecting VIIC/41 or VIIC/42; the purchase itself uses the right version.
- Fix idea: `+ 3`, as in SwitchCampaign.

<a id="sh3b-34"></a>
#### SH3B-34: ScanEmblems: NULL strrchr on the flotilla emblem path, ext[5] overflow, no flotilla emblem with an empty folder

- Where: PageUboat.cpp:1131-1155, `CPageUboat::ScanEmblems` (0x45a320).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-34)
- Kind: crash / memory corruption
- Confidence: H
- What:
  - `strcpy(name /*52*/, strrchr(FLOTEMBLEM, '/'))` and `strcpy(ext /*5*/, strrchr(..., '.'))` are not NULL-checked; a long name overflows `name`.
  - For files found with `*.tga`, a longer extension (".tga.bak" is matched through the 8.3 alias) overflows `ext[5]`.
  - When `data/emblems/subemblems` has no .tga, the function returns before adding the flotilla emblem, so InstallEquip's "last entry = flotilla" rule picks a normal emblem.
- Trigger/effect: Flotilla.cfg `Emblem%d` with a backslash path or no extension gives a CTD on the coatings/emblem tab.
- Fix idea: test the strrchr results, use `_snprintf`, and skip only the scan (not the flotilla entry) when nothing is found.

<a id="sh3b-35"></a>
#### SH3B-35: m_bac[7] is the same memory as m_be4[0] (equipment group 7 and coating group 0 share a list)

- Where: PageUboat.h:232-235; used by FillEquipLists 0x45d0a0 (`g < 8`), FillEquipGroup 0x45df60, UpdateEquipButton 0x4598b0 and LoadState 0x457610.
- Origin: original (layout kept on purpose)
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-35)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-35)
- Kind: wrong behaviour
- Confidence: H
- What: `TNodeList m_bac[7]` is indexed 0..7. Group 7's candidates go into `m_be4[0]` (the first hull-coating list), and the snorkel button's visibility depends on the coating list's count and the reverse.
- Trigger/effect: snorkel and coating buttons are shown or hidden depending on the other tab's data.
- Fix idea: in our builds, give m_bac 8 entries (this changes the object layout; check users first).

<a id="sh3b-36"></a>
#### SH3B-36: InitRoom stores the fore extra reserve torpedoes at the wrong index (harmless with stock tables; corrupts the flotilla index with some mod tables)

- Where: PageTorpedo.cpp:496-506, `CPageTorpedo::InitRoom` (0x40c4b0).
- Origin: original
- Category: B (the stored loadout changes)
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-36)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-36)
- Kind: corruption (career data)
- Confidence: E
- What: for `i` from ForeResIntern to ForeResIntern+ForeResExtra-1 the code writes `m_foreResExtra[i] = m_28[12 + i]`. `UpdateRoom` 0x40ac20 (line 261) does it right: `m_foreResExtra[i - m_foreResIntern]`. With GWX type VII/IX (ForeResIntern=4, Extra=2) this writes `m_foreResExtra[4..5]`, i.e. `m_aftResExtern[0..1]` (+0x1d9e2c) (and `m_aftResIntern` for Intern=2), while `m_foreResExtra[0..1]` keep old values. With ForeResIntern >= 8 and Extra > 0 (mods) it reaches `m_flotSel` (+0x1d9e3c) and `m_1d9e40`.
- Trigger/effect: every patrol start (LoadGame, via GetObj40000000_40c4b0) in a VII or IX (stock Basic.cfg: ForeResIntern=4, ForeResExtra=2). **Re-checked in the merge (2026-11-26): no visible effect with the stock tables.** The two stray writes land in `m_aftResExtern[0..1]`, and InitRoom's own aft-external loop, which runs right after, rewrites slot 0 (VII: 1 slot) or slots 0-1 (IX: 2 slots); slot 1 of a VII is never read. `m_foreResExtra[0..1]` (the career's record of the two extra fore reserves, copied into the patrol record by CareerUtils.cpp:271/1158) is not refreshed at patrol start, but `UpdateRoom` writes it correctly whenever the loadout is changed on the torpedo page, and otherwise it still holds the value loaded from the career, which is what the page started from. The real hazard is mod tables with ForeResIntern >= 8 and ForeResExtra > 0 (none in the stock tables; type XXI is 17 + 0): the writes then reach `m_flotillaIdx` (+0x1d9e3c) and +0x1d9e40, i.e. the career's flotilla changes. Category stays B only because the stored record would change; with stock data the fix is gameplay-neutral.
- Fix idea: subtract `m_foreResIntern`, as UpdateRoom does.

<a id="sh3b-37"></a>
#### SH3B-37: Torpedo room hides slot frame m_228[0] instead of showing the fore extra-reserve group

- Where: PageTorpedo.cpp:207-210, `CPageTorpedo::UpdateRoom` (0x40ac20). The source has the comment "sic: the original writes m_228[0]".
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-37)
- Kind: wrong behaviour (UI)
- Confidence: E
- What: `if (foreResExtra == 0) m_210[5]->m_state = 0; else m_210[6]->m_state = 0;`. `m_210` has 6 entries, so `[6]` is `m_228[0]`, the first external reserve slot frame. The extra group is never switched back on.
- Trigger/effect: after viewing a boat without extra reserves (Type II) and then one with them, the extra reserve group stays hidden, and slot frame 0 is hidden on boats that have extras.
- Fix idea: `m_210[5]->m_state = 1`.

<a id="sh3b-38"></a>
#### SH3B-38: Shell page divides by MaxAmmoPerSlot (0 when the key is missing)

- Where: PageShell.cpp:610-613, `CPageShell::Action` (0x4119a0, STUB, 15 bytes register difference); values set in `OnOpen` 0x411030 (line 202-208) from `g_maxAmmoPerSlot` (game/gameinfo.cpp:6047).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-38)
- Kind: crash (integer divide by zero)
- Confidence: H (data)
- What: `int n = m_300[i].m_count[j] / m_300[i].m_max; int rem = ... % m_300[i].m_max;` runs for all 11 gun ids every frame.
- Trigger/effect: a Basic.cfg (mods) without `MaxAmmoPerSlot`, or with 0, gives a CTD as soon as the deck-gun ammunition page is shown in game.
- Fix idea: treat `m_max <= 0` as 1, or skip the row.

<a id="sh3b-39"></a>
#### SH3B-39: Shell page indexes past m_288[4] and m_300[-1]

- Where: PageShell.cpp:505-551 and 592-593, `CPageShell::Action` (0x4119a0); header PageShell.h:60 `CShellStock m_288[4]`.
- Origin: original
- Category: A
- Cause review: confirmed, but partly ours; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-39)
- Kind: memory corruption (within the object) / uninitialised read
- Confidence: E
- What:
  - Mount types 4 and 5 store `m_288[4]`/`m_288[5]` (they land in the padding at +0x2d8..0x2ff).
  - The last stock button reads `m_288[6].m_type` = `m_300[0]._10[0]`, never written (uninitialised object memory).
  - A gun model whose name is not in `m_equipCats` keeps `id = -1`, and `m_300[-1].m_count[j] +=` writes into m_288[4]/[5].
- Trigger/effect: the stock button for mount 3 shows a garbage picture on boats where mount 3 is empty; modded gun models give wrong counts.
- Fix idea: size m_288 at 7, and skip guns with `id < 0`.

<a id="sh3b-40"></a>
#### SH3B-40: A modal message box swallows WM_QUIT: closing the window while a prompt is open leaves the process running

- Where: PageMessage.cpp:129-141, `CPageMessage::Action` (0x43d7c0); `DoFrame` Main.cpp:149-157.
- Origin: original
- Category: A
- Cause review: not a bug; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-40)
- Kind: hang
- Confidence: E
- What: the modal loop calls `DoFrame()` and ignores its result. DoFrame returns false when it removes WM_QUIT from the queue. The loop goes on until a button or Escape is pressed, and the main loop never sees WM_QUIT. `RequestQuit` only sets flags.
- Trigger/effect: Alt+F4, the window close button or a system shutdown while any Ask/ShowOK box is up (e.g. "exit game?", "save failed"). The window is gone, but the process stays alive, invisible, until it is killed (a "hang on exit").
- Fix idea: when DoFrame returns false, set `m_done`, re-post WM_QUIT (`PostQuitMessage(0)`) and return.

<a id="sh3b-41"></a>
#### SH3B-41: A nested message box makes the outer one invisible but still modal (hang until Escape)

- Where: PageMessage.cpp:43-94 `CPageMessage::Run` (0x43d460) and 123-143 `Action` (0x43d7c0).
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-41)
- Kind: hang
- Confidence: H
- What: a second Run while the loop is running (from code reached through DoFrame) replaces `m_result`/texts, returns at once because `m_running` is set, and its `Refresh` sets `m_state = 0`. The outer loop keeps running with the box hidden: `Message` returns at once when `!m_state`, so no button can end it, and only Escape does.
- Trigger/effect: a game event that shows ShowOK (e.g. the multiplayer "connection lost" path in PageGame::Action) while another prompt is open. The player sees no box, but input is blocked.
- Fix idea: queue nested boxes, or let Run detect `m_running` and show the text after the outer box closes.

<a id="sh3b-42"></a>
#### SH3B-42: Multiplayer start barrier waits forever

- Where: PageGame.cpp:562-569, `CPageGame::ResetAlpha` (0x44ce80).
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-42)
- Kind: hang
- Confidence: E (code), H (trigger)
- What: `barrier->Enter(1); while ((barrier = GetBarrier()) != NULL && barrier->Wait(1)) mp->Action(0);` has no timeout and no message pump (DoFrame is not called).
- Trigger/effect: a peer that crashes or drops during the mission load. The host and the other clients sit at the loading screen forever, "not responding".
- Fix idea: add a timeout and pump messages; on timeout leave the session with a message.

<a id="sh3b-43"></a>
#### SH3B-43: CPageGame::Refresh calls ClosePage through m_108 without a NULL test

- Where: PageGame.cpp:151, `CPageGame::Refresh` (0x44c1e0); m_108 is set in ResetAlpha line 576 (`m_panel ? Query(...) : 0`).
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-43)
- Kind: crash
- Confidence: H
- What: `((MenuCmd*)m_108)->ClosePage()` reads `this->m_page` (sh3commands MenuCmd.cpp:41), which faults when m_108 is 0.
- Trigger/effect: leaving the game page when the panel object was missing at entry, or Refresh before the first ResetAlpha.
- Fix idea: `if (m_108)`.

<a id="sh3b-44"></a>
#### SH3B-44: Multiplayer chat: text from peers can overflow the 64 KB join buffer

- Where: PageNetSync.cpp:303-313, `CPageNetSync::Action` (0x485ec0); lines come from `HandleMessage` 0x486270 (line 391, `AddLine(buf, msg->m_time)`).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-44)
- Kind: crash / memory corruption (remote)
- Confidence: H
- What: all lines are `strcat`'d into `m_text = new char[0x10000]` without a bound. The display time comes from the network (`m_time`). 0 means "forever", and NaN never reaches `<= 0`, so such lines never expire.
- Trigger/effect: a peer (modified client, or a version mismatch) sending about 250 lines of 255 characters with time 0 overflows the heap of every receiver.
- Fix idea: cap the line count, clamp `m_time` to (0, 60] on receive, and use a bounded concatenation.

<a id="sh3b-45"></a>
#### SH3B-45: Net sync page: unchecked player list and network unit index

- Where: PageNetSync.cpp:382-385 `HandleMessage` (0x486270), and 322-330 `Action` (0x485ec0).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-45)
- Kind: crash
- Confidence: H
- What: `players = GetNetPlayers(); players->GetPlayer(...)` has no NULL test (GetNetPlayers returns 0 without a local object). `((CSyncMission*)m_7ec)->m_units[p->m_unit]` takes an unbounded index from the session data.
- Trigger/effect: a chat message arriving while the session tears down, or a bad unit index from a peer, gives a CTD.
- Fix idea: add the NULL test and a range check against the unit count.

<a id="sh3b-46"></a>
#### SH3B-46: Net session: FindPlayer result used unchecked; boat name strcpy into 16 bytes

- Where: PageNetSession.cpp:560-565 `CPageNetSession::HandleMessage` (0x4830a0), and 699-702 `Message` (0x483910).
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-46)
- Kind: crash / memory corruption
- Confidence: H
- What: `src = FindPlayer(msg->m_value, 0); strcpy(dst->m_10, src->m_10)` has no test of `src`. Line 701 runs `strcpy(GetLocalPlayer()->m_10 /*0x10*/, list text)` on the boat-class list text.
- Trigger/effect: a settings message for a player who has just left gives a CTD; a modded boat class name of 16+ characters overruns `m_side`/`m_ready` in the player record.
- Fix idea: test for NULL, and use `strncpy` with a terminator.

<a id="sh3b-47"></a>
#### SH3B-47: Crew bar text builder: unaccounted strcats and strlen of a possibly NULL string

- Where: PageLayout.cpp:496-530, `CPageLayout::UpdateCrewBar` (0x47bb50).
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-47)
- Kind: memory corruption / crash
- Confidence: H
- What: the budget `left` does not count the `": "` and `" `T68`"` strcats, which run even after the budget is used up. `strlen(g_MenuStrings.GetString(id + 0x816))` is NULL for an order id past the string table (GetString returns 0 out of range, menumanagers.cpp:656).
- Trigger/effect: many groups with long names can overflow `m_190[0x400]` into `m_590`/`m_598[]`. A modded order id gives a CTD in the HUD.
- Fix idea: count every append, and skip NULL strings.

<a id="sh3b-48"></a>
#### SH3B-48: Interior screens: strcpy into the finder object before its NULL test; command name not checked

- Where: PageInterior.cpp:115-120, `CPageInterior::SetupScreen` (0x4747a0).
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-48)
- Kind: crash
- Confidence: E (pattern), H (trigger)
- What: `finder = sRuntimeClass::Create("Focusable3DObj", ...); strcpy((char*)finder + 0x44, SH3Commands::GetCommandName(...)); ... if (finder) delete finder;` uses the pointer before testing it, and GetCommandName may return NULL for an unknown command.
- Trigger/effect: a missing class registration or an unknown map-view command (modded Maps.cfg) gives a CTD when entering an interior station.
- Fix idea: test `finder` and the name first.

<a id="sh3b-49"></a>
#### SH3B-49: Single-mission load list: unbounded file name copy, and ".sav" matched anywhere in the name

- Where: PageLoadInMission.cpp:112-133, `CPageLoadInMission::ScanSaves` (0x4714d0).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-49)
- Kind: memory corruption / wrong behaviour
- Confidence: E (code), H (trigger)
- What: `strstr(fd.name, ".sav")` also matches "x.save", "a.sav.bak" and "b.sav2". Then `name[strlen(name) - 4] = 0` cuts the wrong four characters, and loading or deleting that entry acts on a wrong base name (with DeleteFiles' substring match, other saves too). `strcpy(name /*0x100*/, fd.name /*up to 259*/)` overflows the stack for long names. CPageReplay::ScanDir (PageReplay.cpp:86-94) and CReplayEntry (line 52, `m_name[0x100]` from a MAX_PATH name) have the same long-name copy.
- Trigger/effect: backup copies such as "Mission1.sav.bak" in the SingleMissions folder.
- Fix idea: test that the extension is exactly ".sav", and bound the copies.

<a id="sh3b-50"></a>
#### SH3B-50: Single mission page: unit entry used without a NULL test

- Where: PageSingleMission.cpp:146-148 `LoadMission` (0x4547f0), and 213-215 `Message` (0x454900).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-50)
- Kind: crash
- Confidence: H
- What: `e = m_unitList.Get(m_units->m_sel); GetYearPeriod(e->m_year, e->m_cfg)` runs with no NULL test. Get returns NULL for an empty list (a mission without a selectable player unit) or for `sel = -1`.
- Trigger/effect: a user-made single mission without a player boat entry gives a CTD when it is selected in the list.
- Fix idea: test `e`.

<a id="sh3b-51"></a>
#### SH3B-51: Radio message list may map rows to the wrong messages (suspicious)

- Where: PageRadioMessages.cpp:91-112, `CPageRadioMessages::FillList` (0x477610) and `ShowMessage` (0x477660).
- Origin: original
- Category: B
- Behaviour review: kept as is (not a bug); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sh3b-51)
- Kind: wrong behaviour
- Confidence: H
- What: FillList adds only entries with `IsValid(0)` (vtable slot 2, which is IsKindOf in sVirtual-derived classes). ShowMessage takes `log->GetEntry(index)` (Mission/Logging.cpp:152), which counts every entry. If any entry fails the test, every later row shows the message after it (or nothing). FillList also only appends (`n >= m_numItems`) and never refreshes changed titles. It was not settled whether IsValid(0) can be false.
- Trigger/effect: clicking a radio message shows another message's text.
- Fix idea: map rows to entries with the same filter.

<a id="sh3b-52"></a>
#### SH3B-52: Menu strings used with strcpy/strlen without NULL handling

- Where: PageNavalAcademy.cpp:101 (`FillCourseNames` 0x466f00), PageTransfer.cpp:139/144/150/208/231/244/248 (FillFlotillas 0x466080, Message 0x4664f0), PageLayout.cpp:514 (UpdateCrewBar 0x47bb50), PageMain.cpp:258 (`ResetAlpha` 0x44bdc0).
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sh3b-52)
- Kind: crash
- Confidence: H
- What: `CMenuStrings::GetString` returns 0 for an id out of range (menumanagers.cpp:656), and these sites `strcpy`/`strlen` the result. `sprintf("%s", NULL)` elsewhere prints "(null)", so only these sites crash.
- Trigger/effect: a truncated or modded menu string file (fewer strings), or flotilla ids or grades outside the table, gives a CTD in the academy, transfer or main pages.
- Fix idea: a helper that returns "" for NULL.


### SH3Sim / Sim / game (SIM)

<a id="sim-01"></a>
#### SIM-01: _SimMan collects scene lights into m_aLights[50] without a bound

- Where: SH3Sim/Sim.cpp:476, _SimMan::Message (SH3SIM 0x10001db0); m_aLights declared Sim/Sim.h:224
- Origin: original (FUNC-EQ)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-01)
- Kind: corruption (memory) / crash
- Confidence: E (missing bound); H (how many lights a real scene has)
- What: every light that is not the ambient (0xD) or "SunLight" goes to `m_aLights[m_nLights++].Set(light)`. Nothing tests m_nLights < 50. Update (0x10001a10) resets it to 2 and re-sweeps the world whenever sCamera::dLightState changes.
- Trigger/effect: a scene with more than 48 other lights (searchlights of a big convoy at night, star shells, flares, burning ships, mod light sources). Slot 50 is m_fLight / m_fDB0 / m_fDB4 / m_fWaves (+0xDAC..), then the end of the _SimMan heap block. CSimLink::Set links the overflowing "link" into the light's subObjects list, so the next heap block gets corrupted and the light's own lists point into it. The likely result is a delayed CTD (heap corruption) in busy night battles. Readers (Engage AIFight.cpp:873, CSimUnit::GetLight SimUnit.cpp:457, Update) also run past the array.
- Fix idea: `if (m_nLights < 50)` before the store (drop the extra lights from the AI light sum), or a growable array.

<a id="sim-02"></a>
#### SIM-02: _SimMan::WaveHeight indexes the 65x65 sea grid from unclamped float bits (NaN/inf position = wild read)

- Where: SH3Sim/Sim.cpp:374-383, _SimMan::WaveHeight (SH3SIM 0x100018c0)
- Origin: original (MATCH)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-02)
- Kind: crash
- Confidence: E (the index arithmetic); H (a NaN position reaching it)
- What: `i = (*(int*)&fz & 0x7fffff) * 65 + (*(int*)&fx & 0x7fffff)` with fx = (x - round(x) + 0.5) * 64 + 2^23. For a finite x the index is 0..4224. For a NaN or inf x/z (or a zero sea period at +0x36C/+0x374), the masked mantissa is up to 0x7fffff, so `i` can be ~5.4e8 and the vertex read `[i*3+1]` (and `s_aWaves[i]`) faults.
- Trigger/effect: any hydro unit whose position turned NaN (see SIM-03; also zero box sizes in SetBox, or zero drag/power data) calls WaveHeight from obj_Hydro::vf35 every sub-step. The NaN becomes an access violation in SH3Sim. So this is where many "physics NaN" bugs end up crashing.
- Fix idea: clamp the two indices to 0..64 (or return 0 for a non-finite x/z) before the array reads.

<a id="sim-03"></a>
#### SIM-03: unit_Airplane autopilot divides by the forward speed (NaN at zero speed)

- Where: SH3Sim/Airplane.cpp:328, unit_Airplane::vf35 (SH3SIM 0x10003990)
- Origin: original (FUNC-EQ)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-03)
- Kind: crash (via SIM-02) / wrong behaviour
- Confidence: E (division); H (an airplane at exactly zero forward speed with the autopilot on)
- What: `roll = m_v2A0.v[0] / m_v2A0.v[2] * 10 - ...`. With the body velocity zero (an aircraft placed with speed 0 in the mission record, so m_vP stays 0 in obj_Hydro::Init, or one at rest on the water) this is 0/0 = NaN. The `<` / `>` clamps let NaN through, so `Message(1, 0/1, NaN)` sets the wing angles to NaN. SAirWing::Act then propagates NaN into the forces, the momentum and the position.
- Trigger/effect: the airplane vanishes or freezes. On its next obj_Hydro::vf35 sub-step WaveHeight reads out of bounds (SIM-02): CTD.
- Fix idea: use `v[2]` clamped away from 0 (e.g. sign * max(|v2|, 0.1)) as unit_Ship::vf42 does for the thrust.

<a id="sim-04"></a>
#### SIM-04: Leader() can return NULL; three callers use it unchecked

- Where: Sim/AICmdr.h:223 cmdr_AIUnit::Leader (SH3SIM 0x1001e360); callers SH3Sim/AIShip.cpp:1119 cmdr_AIShip::vf35 (0x1001a2b0), AIShip.cpp:839-840 cmdr_AIShip::vf32 (0x1001aae0), AIShip.cpp:1481/1491 cmdr_AIShip::vf37 (0x1001cab0) -> SimAIShipKeep (0x1001c6b0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-04)
- Kind: crash
- Confidence: E (path in code); H (a formation leader record whose m_pCmdr is 0 while members still run)
- What: Leader() returns `f->m_pLeader->m_pCmdr` when the formation has another leader. That pointer is set to 0 by ~cmdr_AIUnit (AIUnit.cpp:61) and by Leave (AIUnit.cpp:181). It also stays 0 when the leader unit's commander failed Init (cmdr_AIFight::Init returns 1 without an armament interface). vf35 then calls `((cmdr_AIFight *)Leader())->vf32(p)`. vf32 tests `f->m_pLeader->m_pCmdr != this` (true for 0) and calls `Leader()->vf32`. vf37 takes `l = m_pCmdr` (0 != this) into SimAIShipKeep, which reads `lead->m_nF8`. Each one dereferences NULL. vf31 and cmdr_AIUnit::Update do test for 0.
- Trigger/effect: a formation leader removed without its formation hand-over (deleted object / unit removed by the engine, a commander that never started, a non-master copy), while the followers are still on the master. The first member that gets a contact (vf35) or steers (vf37) crashes.
- Fix idea: treat a NULL m_pCmdr as "no leader" in Leader() (return this) or test it at the three sites.

<a id="sim-05"></a>
#### SIM-05: cmdr_AIShip::LeaveFormation hands its orders to a ship that may not be in a group (order 3/6 then dereference m_p164 = NULL)

- Where: SH3Sim/AIShip.cpp:618-625, cmdr_AIShip::LeaveFormation (SH3SIM 0x10019df0); consumers SimAIShipAttack AIShip.cpp:1396-1408 (0x1001bfa0) and SimAIShipFollow AIShip.cpp:1279 (0x1001c930)
- Origin: original (FUNC-EQ)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-05)
- Kind: crash
- Confidence: H
- What: the leaving leader's whole order list (m_p14C) is appended to `best`, the new leader (a free member of kind != 2). Orders 3 (attack run, CAIShipTurn) and 6 (follow) assume that the ship is a member of a hunt group: SimAIShipAttack reads `((CAIShipGroup *)me->m_p164)->m_Link` without a test in both of its branches, and SimAIShipFollow reads `m_p164->m_Link.m_pTarget` first. vf32 gives the leader order 3 itself when the leader is kind 2 and not yet in a group: the candidate loop runs over all formation groups, the leader's own included. `best` (kind != 2) normally has m_p164 = 0.
- Trigger/effect: an escort-led formation (leader kind 2, e.g. a destroyer leading merchants) on an attack run against the player. The leader is damaged (vf39 calls LeaveFormation on the first damage) or leaves. The new leader runs the inherited order 3 as soon as it holds a contact with a target: CTD.
- Fix idea: transfer only orders 1, 2, 4, 5 (or none), or skip 3/6 in vf37 when m_p164 is 0.

<a id="sim-06"></a>
#### SIM-06: (withdrawn) AI gives up a ship when its wet zones total 80% Flotability

*Withdrawn (2026-11-26): probably intended, kept as is. The "give up the ship" rule reads as a deliberate "ship knocked out of the fight" design, and players see it as normal; the share test may be a shortcut, but changing it would alter gameplay a lot. At most a future opt-in switch, never a default.*

<!--
#### SIM-06: cmdr_AIShip::vf39 gives up the ship when wet zones total 80% Flotability, however little water each holds

- Where: SH3Sim/AIShip.cpp:1786-1808, cmdr_AIShip::vf39 (SH3SIM 0x1001da20)
- Origin: original (P10: "the flooding weight, as the original (not d)")
- Category: B
- Kind: wrong behaviour
- Confidence: E (code); H (that it is unintended)
- What: `w` sums the share `c+0xC` of every compartment whose flood level is non-zero, regardless of the level. Then `*dmg += w` (the weight is added to the damage, not the flooding) and `if (w >= 0.8f || capsized) Leave(0)`. m_n190 (the weighted flooding) is computed and not used in the test.
- Trigger/effect: **re-checked in the merge (2026-11-26).** The share is not a compartment count: it is the zone type's `Flotability` from data/Zones.cfg x 0.01 (obj_Hydro init, Hydro.cpp:275-303), one entry per damage zone of the ship with a non-zero Flotability (stock values e.g. Keel 50, EngineRoom 25, cargo holds 20, FloodF/FloodB 40, upper flotation 3.5-10). The test fires when the zones that hold any water at all add up to 0.8: in practice a torpedo hit that breaches the keel plus the engine room or a hold. Then `Leave(0)`: the ship stops dead, drops its orders and followers, and its commander stops fighting it, even though the zones may hold only a little water and the ship could stay afloat for a long time. This is very likely the familiar "a torpedoed ship stops dead and waits to sink" behaviour, so players see it as normal; a fix would make damaged ships keep steaming, evading and firing much longer (a large gameplay change). In the other direction, a large ship whose wet zones stay under 0.8 never gives up. The damage value (+0x18C, used for "first damage leaves the formation" and the group rules) is inflated by the shares. Whether the designers meant the share test is unknown (H).
- Fix idea: test the weighted flood level (`*flood >= 0.8f`, or flood / total weight), and add `*flood` instead of `w` to the damage (switchable).
-->

<a id="sim-07"></a>
#### SIM-07: cmdr_AIFight::Engage tests the flare distance with the x coordinate twice

- Where: SH3Sim/AIFight.cpp:876-877, cmdr_AIFight::Engage (SH3SIM 0x10018af0)
- Origin: original (checked in the original binary: both operands are `fsub dword ptr [esi+0x98]` at 0x10018b6d/0x10018b77)
- Category: B
- Behaviour review: visible, gets a switch (confirmed (radius corrected: about 1 km, not 100 m)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-07)
- Kind: wrong behaviour
- Confidence: E
- What: `x = l[0] - t[+0x98]; z = l[2] - t[+0x98];`. The light's x position is subtracted from the wanted z too (+0xA0 is the likely z).
- Trigger/effect: the rule "no star shell within 100 m of a burning flare" compares the wrong point. Escorts fire star shells next to a burning one (wasting rounds, more light), or refuse a needed one because some flare's x happens to be near the target's z. This affects night attacks on convoys.
- Fix idea: use +0xA0 for z (check the sLight/sObject layout first).

<a id="sim-08"></a>
#### SIM-08: cmdr_AIShip::vf32 role 2 ("hunt with a waiting leader") can never be chosen

- Where: SH3Sim/AIShip.cpp:951-966, cmdr_AIShip::vf32 (SH3SIM 0x1001aae0)
- Origin: original (FUNC-EQ, 184 emucheck runs)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-08)
- Kind: wrong behaviour
- Confidence: E
- What: case 1 (k = 2) sets `w[k] = 1`, fills roles[k], runs an empty `for (e = list; e; e = e->next) ;` and then sets `w[k] = 0`. The choice loop skips w == 0, so groups of type 2 (the CAIShipWait + turn-away orders of vf32 case 2, the vf36 case 2 rule) never form. The empty loop looks like a dropped count.
- Trigger/effect: the ASW AI uses only roles 1, 3, 4. The "one escort waits and listens while the others run in" tactic in the code never happens.
- Fix idea: (gameplay) let w[2] stay 1 when the role list holds at least 2 ships. Keep it optional: it changes ASW difficulty.

<a id="sim-09"></a>
#### SIM-09: obj_Extensible / obj_Snorkel register at sub+0x4A0 + type*4 with the data's type unbounded

- Where: SH3Sim/Extensible.cpp:184 obj_Extensible::Init (SH3SIM 0x1002e960), :265 obj_Snorkel::Init (0x1002ecd0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-09)
- Kind: corruption (memory)
- Confidence: E (code); H (data with a bad type)
- What: `m_ppSelf = sub + 0x4A0 + m_nType * 4; *m_ppSelf = this;`. m_nType is the "type" property (enum of 6) read from the .sim file and never checked. unit_Submarine has exactly 6 slots (+0x4A0..+0x4B7); type 6 writes over m_f4B8 (the noise), 7 over m_b4BC, and higher values or negatives go past the 0x4C0-byte object. The part's destructor later zeroes the same wrong address (CSimAttached::~CSimAttached).
- Trigger/effect: a mod mast with a wrong type causes heap corruption. Type 6 sets the player's hydrophone noise term to a pointer value (being heard from far away).
- Fix idea: reject m_nType outside 0..5 in Init (return 1).

<a id="sim-10"></a>
#### SIM-10: obj_Sensor registers at m_apSensors[Type] with the data's type unbounded

- Where: SH3Sim/Sensor.cpp:82-84, obj_Sensor::Init (SH3SIM 0x1002ff40)
- Origin: original (MATCH)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-10)
- Kind: corruption (memory)
- Confidence: E (code); H (data)
- What: `a->m_apSensors[m_nType] = this` with m_nType straight from the "Type" property (enum of 4). On a ship the four slots are SShipBase2::m_2C4 (+0x2C4..+0x2D3). Type 4 overwrites m_2D4.m_pNames[0], which after Init is the rudder part pointer. It is used each sub-step by SAirWing::Act (`*m_pObjects[0]->m_pA4`), and the root's destructor EngFrees it. Detect also indexes g_SimDetection[s->m_nType] and m_afRate[s->m_nType] (AIFight.cpp:349, 364) with the same value.
- Trigger/effect: a sensor with Type >= 4 in mod data corrupts the unit (the rudder reads a sensor as a part, so garbage forces) and crashes later.
- Fix idea: return 1 from Init for a type outside 0..3.

<a id="sim-11"></a>
#### SIM-11: unit_Submarine assumes two propellers (SetEngines writes m_pRecs[1], Vent reads it)

- Where: SH3Sim/Submarine.cpp:605 unit_Submarine::SetEngines (SH3SIM 0x10009d70), :847-848 unit_Submarine::Vent (0x1000a830); also vf35 :943/:949 and vf40 dereference m_pRecs without a count test
- Origin: original (MATCH)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-11)
- Kind: corruption (memory) / crash
- Confidence: E (code); H (a 1-screw or 0-screw submarine in data)
- What: `m_pRecs[1].m_n0 = m_pRecs[0].m_n0;` with m_pRecs an EngAlloc of m_nRecs * 0x20 bytes. Vent reads `m_pRecs[1].m_pOwner` / `.m_n8`. vf35 reads `m_pRecs->m_pOwner` every step (NULL with no propellers).
- Trigger/effect: a submarine model with one "Propellers" entry (mod boats, e.g. a single-screw type) writes 4 bytes past its block on every diesel/electric switch (heap corruption), and Vent's blow rate uses garbage. With no entry it crashes on the first step.
- Fix idea: guard with `m_nRecs > 1` (copy the order to every record instead) and `m_nRecs > 0` in vf35 / Vent.

<a id="sim-12"></a>
#### SIM-12: obj_Funnel binds its smoke to m_p8[-1] or to a NULL array for a ship without propellers

- Where: SH3Sim/Funnel.cpp:165-173, obj_Funnel::Init (SH3SIM 0x1002f980)
- Origin: original (FUNC-EQ)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-12)
- Kind: crash
- Confidence: E (code); H (a ship with a funnel and no propellers)
- What: `n = m_nRecs - 1; if (i < 0) i = 0; else if (i > n) i = n;` gives i = -1 for m_nRecs = 0. SShip300::m_p8 (ship +0x308) is allocated only when m_nRecs != 0, so the emitter value pointer handed to the smoke controller (slot 14 Attach) is `0 + i*4`, NULL or -4. The smoke controller reads it every frame.
- Trigger/effect: a static or derelict ship model with a funnel but no "Propellers" list (mods, harbour units) causes a CTD once the smoke effect runs.
- Fix idea: return 1 (no smoke binding) or bind a constant when m_nRecs == 0 or m_p8 == 0.

<a id="sim-13"></a>
#### SIM-13: unit_Ship / unit_Submarine copy constructors share the engines' owned arrays (double free if a started unit is cloned)

- Where: SH3Sim/Ship.cpp:112 unit_Ship::unit_Ship(unit_Ship&) (SH3SIM 0x10006d00), Submarine.cpp:181-189 (0x10008f80); owner ~SShip300 Sim/Hydro.h:109, ~unit_Submarine Submarine.cpp:215
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-13)
- Kind: corruption (double free)
- Confidence: H (needs a clone of a unit after its Init)
- What: `m_300(other.m_300)` and `m_370 = other.m_370` copy SShip300 / SSub370 by value, including the owned m_p8 / m_pC arrays (EngAlloc in SShip300::Init). ~SShip300 and ~unit_Submarine EngFree them, so both copies free the same blocks. obj_Hydro's copy also keeps m_p298 entries that point into the source object (the submarine's tank levels at +0x424/+0x438/+0x44C, the source's value records).
- Trigger/effect: harmless for the usual template -> instance clone (templates never ran Init, so the arrays are 0). Any code path that clones a live unit (object clones of a started ship) double-frees at the second destruction (heap corruption at mission end), and the clone floods by the original's tanks.
- Fix idea: in the copy constructors, zero m_p8/m_pC (Init allocates them) and rebuild the m_p298 pointers in Init.

<a id="sim-14"></a>
#### SIM-14: obj_Hydro with one hydro point has no "point height" (q[0] = 0): buoyancy jumps from surfaced to submerged

- Where: SH3Sim/Hydro.cpp:257-261 obj_Hydro::Init (SH3SIM 0x100051e0), used at :391 obj_Hydro::vf35 (0x10005b00)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-14)
- Kind: wrong behaviour
- Confidence: E
- What: the n > 1 branch sets `q[0] = m_Coef[1].m_f4` for every point. The n == 1 branch (obj_Hydro's default, m_n294 = 1) sets q[1..4] only, so q[0] stays 0 (memset). In vf35 the blend `h < q[0]` is never taken: past the surfaced draught the point uses the full submerged displacement and drag at once.
- Trigger/effect: one-point floating objects (plain obj_Hydro users, e.g. amun_Bold decoys or other floats in the data) bob: buoyancy steps up when the draught is exceeded. No crash.
- Fix idea: set `HYD_PT(0)[0] = m_Coef[1].m_f4` in the n == 1 branch (gameplay-visible, minor).

<a id="sim-15"></a>
#### SIM-15: CSimUnit::GetLight: point lights brighten with distance, and a spot light's cone gives zero light (suspicious, not settled)

- Where: SH3Sim/SimUnit.cpp:474-485, CSimUnit::GetLight (SH3SIM 0x100314c0)
- Origin: original (FUNC-EQ)
- Category: B
- Behaviour review: not applied, no switch (distance part milder than the entry; beam test reversed in 1.4b, kept as 1.4b (the user's decision, 2026-11-30)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-15)
- Kind: wrong behaviour
- Confidence: H
- What: `inv` = 1/distance (scene units); `v = in / (inv + inv + 1)` = in * d / (d + 2), so a unit gets MORE light from a point/spot light the farther away it is, up to the range (+0xE4), where it drops to 0. For a spot (0x10), `if (dot(dir_to_unit, light's y axis) > cos(cone)) v = 0`: inside the cone gives no light, outside gives light. That holds unless the engine's spot axis is -y. I could not confirm the sLight axis convention.
- Trigger/effect: the AI's visual detection (Detect, "Light factor") of a target lit by a searchlight or flare would be weakest when the target is in the beam and close. That could explain lit targets being missed by the AI.
- Fix idea: check sLight's spot direction in Kernel. If the beam is +y, invert the test and use in / (2*d + 1) (switchable).
- Re-check 2026-11-30 (original binaries): the beam is -y (Kernel ActivateLight 0x10006c80, `fchs` x3 at 0x10006f0b-0x10006f1b), so c = -cos(angle to the beam axis) and `c > cos(half-angle)` (SH3Sim 0x1003160b-0x10031624) zeroes only a cone behind the lamp: a lit searchlight lights every unit in range wherever it points. Not "inside the cone gives no light". Kept as 1.4b, the user's decision 2026-11-30 (GAMEPLAY_FIXES.md#sim-15).

<a id="sim-16"></a>
#### SIM-16: cmdr_AIFight::vf31 treats another unit's leader as a fight commander without a class test (suspicious)

- Where: SH3Sim/AIFight.cpp:617-635, cmdr_AIFight::vf31 (SH3SIM 0x10017e80)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-16)
- Kind: crash
- Confidence: H
- What: `o` is tested with IsKindOf(AIFIGHT_CLASSID), but its leader `ol = o->Leader()` is cast to cmdr_AIFight and its m_pE8 (+0xE8), NewPoint (slot 28) and vf32 (slot 32) are used. A plain cmdr_AIUnit (exported class, 0xd8 bytes, 28 slots) has neither. The same unchecked cast is in vf35 / vf32 (`(cmdr_AIFight *)Leader()`).
- Trigger/effect: a formation whose leader runs a plain cmdr_AIUnit (if any data uses that class) causes a heap read past the object and a call through a slot beyond the vftable when a contact is shared: CTD. No stock data with this mix was confirmed.
- Fix idea: `ol->IsKindOf(AIFIGHT_CLASSID)` before the cast.

<a id="sim-17"></a>
#### SIM-17: cmdr_AIUnit::Init links m_List into s_p45988 without unlinking (suspicious)

- Where: SH3Sim/AIUnit.cpp:122, cmdr_AIUnit::Init (SH3SIM 0x1001e040)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-17)
- Kind: corruption (list)
- Confidence: H
- What: `m_List.Link(&s_p45988)` every Init. Only Leave removes it. A second Init of the same commander while it is listed (the code path through `if (!unit)` skips the group lookup when m_Link is already set, so a re-Init is anticipated) would link the node twice and corrupt the commander list that every AI scan walks.
- Trigger/effect: only if a started commander is Init'ed again (Reset/restart paths). Not seen in stock flow.
- Fix idea: `m_List.Remove()` before Link.

KNOWN (already documented, not re-reported):
- KNOWN: unit_Airplane::vf40 / unit_Submarine::vf40 read the first propeller record without testing m_nRecs - docs/dll-rebuild/P8.md "Original bugs"
- KNOWN: unit_Ship copy constructor writes through a NULL record array when records are missing - P8.md
- KNOWN: the CSimProbeCtl vs CSimProbeMgr argument-count bug in cmdr_AIShip::vf38 (fixed) - CRASH_2026-11-26.md

Notes (checked, no bug):
- unit_Submarine::Message 3 calls slot 29 of the masts at +0x4A0 through a CSimUnitBase::ApplyImpulse view (Submarine.cpp:1045). The masts are obj_Extensible, whose slot 29 is SetHeight(float, bool). Both take two dwords (callee pops 8), so the code is ABI-equal to the original. Only the FITTED name and comment ("an impulse, p2 float[3]") are wrong: message 3 sets mast p1 to the height in p2's float bits. Rename before anyone "fixes" it.
- The other FITTED views of my files (CSimShipView::Stop slot 41, CSimShip41::vf41, CSimAIWpn::Fire/Launch, CSimAIKGun::Fire 4 args, CSimBombView::Release slot 27, CSimSubPart::Top slot 28 = obj_Extensible::GetHeight, SSimAirplaneView +0x3D0/+0x3D4 = Amun.h's bomb bay = unit_Airplane m_n3D0/m_p3D4) are consistent with the real classes' slot counts and layouts.
- Airplane.cpp names +0x3D4 "an outside record whose +8 is cleared": it is the bomb bay list head. The destructor clears the first bomb's back-link, which is correct, not a bug.
- cmdr_AIShip::m_n148 (the spotted torpedo) is a raw pointer but only compared, never dereferenced.

<a id="sim-101"></a>
#### SIM-101: Cannon fire message: the client takes every muzzle's direction from slot 0

- Where: SH3Sim/Cannon.cpp:959-980, CSimCannonNet::OnNetMessage (SH3SIM 0x10029f00); writer Cannon.cpp:926-946 SendNetMessage (0x10029e40); wire SimMessages.cpp:173-195 sCannonFireMsg::Serialize (0x10025c00)
- Origin: original (both sides FUNC-EQ)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-101)
- Kind: wrong behaviour
- Confidence: E
- What: the master stores the shot's direction at `m_Data + m_n1A4*12` (sparse, by barrel) and ORs the barrel's bit into the queued message's mask (0x10029e7e; CMessenger::Post refuses a second post while it is queued, and Serialize clears the mask), so one message can carry several barrels. Serialize keeps the sparse layout (`v += 3` for every bit). The receiver walks `d` densely: `d = m_Data; ... if (bit) { Shoot(i, ..., d, ...); d += 3; }`, so the k-th set bit reads slot k: a barrel fired without the lower-numbered barrels in the same message reads a lower barrel's slot, which holds whatever an earlier message left (or zeros: the ctor memsets m_Data). Barrels fired together from 0 up are right. (Re-checked in the binary 2026-11-30; an earlier version said one message per shell, every barrel reading slot 0.)
- Trigger/effect: multiplayer (and any replay that applies these as remote messages): a shell of a muzzle fired without the lower muzzles in the same message flies along a lower muzzle's last direction on the clients (e.g. muzzle 1 alone along muzzle 0's); for an AA gun that cycles muzzles, a stale aim, and a zero velocity (shell drops at the gun) until that lower muzzle has fired once on that machine. Client-side shell paths differ from the master's.
- Fix idea: in OnNetMessage use `d = m_Data + i*3` (advance per bit index, not per set bit).

<a id="sim-102"></a>
#### SIM-102: Firing a tube without an external door dereferences a null door controller

- Where: SH3Sim/SubTorpedoSys.cpp:710-713, wpn_SubTorpedoSys::vf32 (SH3SIM 0x10012e10)
- Origin: original (MATCH)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-102)
- Kind: crash
- Confidence: E (path); H (data: depends on a boat whose tube lacks "ext_door")
- What: `if (snd && (at = (char *)((sController *)t->m_p1C)->target) != 0)`: m_p1C is the "ext_door" controller, which Init sets to 0 when the tube has no external door (the property says "if any"); it is read without a null test whenever the boat has the sound object at +0x344.
- Trigger/effect: firing a torpedo from such a tube (mod boats, or stock tubes without the ext_door entry) - access violation at [0 + target offset], CTD at launch.
- Fix idea: test `t->m_p1C` before reading its target (skip the sound).

<a id="sim-103"></a>
#### SIM-103: wpn_SubTorpedoSys::vf27 bounds are off by one (and m_p8 may be null)

- Where: SH3Sim/SubTorpedoSys.cpp:495-518, wpn_SubTorpedoSys::vf27 (SH3SIM 0x10012770)
- Origin: original (MATCH)
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-103)
- Kind: crash / corruption (memory)
- Confidence: E (code); H (whether sh3.exe ever passes these values)
- What: `if (side > 2) return 11;` lets side == 2 index m_Pairs[2], which is the TDC input m_n10C (bearing/range/course float bits used as count and pointers). `else if (k <= n)` lets k == n write `f[n] = 0` one past the transfer-timer array, and with an empty reserve (m_n0 == 0, m_p8 == 0: boats without external torpedo storage) `k = 0` reads/writes through a null pointer. vf26 next to it tests `k < p->m_n0` correctly.
- Trigger/effect: the exe's "stop transfer" call with side 2, k == count, or k = 0 on a boat without deck reserves: CTD or a heap write.
- Fix idea: `side >= 2` -> 11, `k < n` and `f != 0`.

<a id="sim-104"></a>
#### SIM-104: CSimAIFightNet::SerializeState read loop never ends on a short stream (hang + allocation per turn)

- Where: SH3Sim/SimNetEx.cpp:341-388, CSimAIFightNet::SerializeState (SH3SIM 0x10024760)
- Origin: original (FUNC-EQ)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-104)
- Kind: hang / leak
- Confidence: E (code); H (needs a truncated or inconsistent state block)
- What: `SimReadInt(s, &end); end = end - 4 + s->pos; while (s->pos < end) { CAIPoint *p = f->NewPoint(); ...reads... }`. Every helper does nothing once `s->error` is set, so `s->pos` stops moving; if `end` (from the stream, or uninitialised when the first read already failed) lies beyond the data actually present, the loop spins forever and allocates a new CAIPoint per turn (NewPoint takes m_pEC or `new`), then relinks it into m_pE8.
- Trigger/effect: loading an in-mission save (`.isf`) or receiving a join state whose AI-fight block is damaged / truncated: the game freezes with memory growing until it dies.
- Fix idea: break out of the loop when `s->error` is set (and when the block length is larger than `s->size - pos`).

<a id="sim-105"></a>
#### SIM-105: CSimManNet::SerializeState read: zero/stale block size hangs, ammo slot index unbounded

- Where: SH3Sim/SimNet.cpp:478-577, CSimManNet::SerializeState (SH3SIM 0x1002d5e0); Sim/Sim.h:174 Get44988
- Origin: original (FUNC-EQ)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-105)
- Kind: hang / crash
- Confidence: E (code); H (bad data)
- What: per block `SimGetIntI(s, &size); ... pos += size; s->pos = pos; } while (pos < len);` - a size of 0 (or the uninitialised `size` local when the read fails on the first block, or the stale value when the stream is in error) never advances `pos` -> infinite loop. `slot` from the stream goes straight into `s_ap44988[slot]` (1024 entries, no test) and the result's vftable is called (`a->GetClassID()`). The spawned copy's controller (`SimFindCtl(o, SHELL/DEPTHCHARGE_CLASSID)`) is used unchecked.
- Trigger/effect: loading a save / joining with a damaged flying-ammunition block: hang, or CTD on a wild vftable.
- Fix idea: stop on `s->error`, `size < 8`, `pos + size > len`; bound `slot < 1024`; null-test the found controller.

<a id="sim-106"></a>
#### SIM-106: Torpedo room state reader trusts counts and indices from the stream

- Where: SH3Sim/SubTorpedoSys.cpp:1182-1221 CSimSubTorpedoNet::SerializeState (SH3SIM 0x1002bae0); 1069-1111 OnNetMessage (0x1002b8f0)
- Origin: original (FUNC-EQ)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-106)
- Kind: corruption (memory) / crash
- Confidence: E (code); H (needs a save/state from a boat with different storage, or bad data)
- What: (a) `SimSerIntI(s, &k->m_n0); for (u = 0; u < k->m_n0; u++) ((amun_Torpedo **)k->m_p4)[u] = ...` - the bank's and the reserve's place counts are overwritten from the stream and then written into the existing m_p4 / m_p8 blocks without reallocating: a larger count overflows the heap block. (b) `k->m_n18 = u < 0 ? 0 : (int)&w->m_pTubes[u]` with u unbounded: Reload later writes through it. (c) OnNetMessage indexes `m_pTubes[(signed char)m_b38]` without a bound; for 0x979 `vf34` may leave no torpedo (type >= 11 or no prototype g_apSimTorpedoes[type]) and `tp->m_vFC[0] = ...` then writes through null.
- Trigger/effect: loading an in-mission save after a mod changed the boat's torpedo storage (GROUNDWORK 2.1: saves depend on data files), a damaged save, or an MP peer with other data: heap corruption (later random CTD) or an immediate null write.
- Fix idea: read the count into a local and clamp it to the allocated count; bound the tube index; null-test m_pTorpedo after vf34.

<a id="sim-107"></a>
#### SIM-107: Weapon net/state readers index arrays with values from the stream

- Where: Cannon.cpp:996-1024 CSimCannonNet::SerializeState (0x10029fe0) + Update/Shoot (m_n1A0, m_n1A4), Cannon.cpp:968-970 OnNetMessage (type byte, barrel i up to 7 vs m_nAmmo); Cannon.cpp:933-934 SendNetMessage (`1 << m_n1A4` into a byte, `m_Data + m_n1A4*12` with m_Data 8 slots); KGun.cpp:343 CSimKGunNet::OnNetMessage (0x1002ae40) `m_pRecs[(signed char)m_b38]`; KGun.cpp:403 / DCRack.cpp:434 SerializeState (m_fE0 record index); SimNet.cpp:745/762 CSimShipNet::Refresh/Action (m_nRecs dwords into sShipCmdMsg::m_Data[8], 8 bits in m_b45)
- Origin: original (FUNC-EQ)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-107)
- Kind: corruption (memory) / crash
- Confidence: E (code); H (bad data, or data with > 8 muzzles / propeller records)
- What: the receiving side uses the ammo type (`m_n138[type*2]`, read and `m_n138[type*2+1]--` written), the barrel (`m_pAmmo[barrel]`), the record (`m_pRecs[rec]`) exactly as received. On the sending side a gun with more than 8 "Muzzles" writes past sCannonFireMsg::m_Data (0x60 bytes, the message ends at 0xA8) and a ship with more than 8 records writes past sShipCmdMsg::m_Data[8].
- Trigger/effect: damaged save / MP peer with different unit data: shell prototype taken from garbage (Clone on a wild pointer, CTD), heap writes; mods with many-barrel mounts: heap overflow in MP / save recording.
- Fix idea: clamp type to 0..3, barrel to m_nAmmo, rec to m_nRecs on receipt; cap muzzles/records at 8 in the senders (or widen the messages in a versioned format).

<a id="sim-108"></a>
#### SIM-108: Saving the bomb's state releases it again (bomb-bay count decremented twice)

- Where: SH3Sim/SimNetEx.cpp:100-122, CSimBombNet::SerializeState (SH3SIM 0x10023bc0); Bomb.cpp:312-318 amun_Bomb::Release (0x1001f1e0)
- Origin: original (FUNC-EQ)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-108)
- Kind: corruption (game state)
- Confidence: E
- What: `if (b->running) { if (b->m_fDelay >= 0) { b->Release(b->m_fDelay); return; } ...` runs in both directions. On the writing (master) side the bomb has already been released, so Release does `m_List.Remove()` (no-op) and `((SSimBombBay *)m_Link.m_pTarget)->m_nBombs--` a second time.
- Trigger/effect: an in-mission save (InstantSave walk) or an MP state send while an aircraft's bomb is in its release delay: the airplane's bomb count goes too low / negative (AIAirplane uses it for the drop tolerance; AIAirplane.cpp:211). Also: no null test of the link (see SIM-109).
- Fix idea: call Release only when `!s->writing`.

<a id="sim-109"></a>
#### SIM-109: A pending bomb dereferences its carrier link without a null test

- Where: SH3Sim/Bomb.cpp:324-337 amun_Bomb::Update (SH3SIM 0x1001f210), Bomb.cpp:317 Release, SimNetEx.cpp:66 CSimBombNet::OnNetMessage (0x10023aa0)
- Origin: original (MATCH / FUNC-EQ)
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-109)
- Kind: crash
- Confidence: H
- What: `CSimUnitBase *plane = (CSimUnitBase *)m_Link.m_pTarget; ...ChangeParent(((sObject *)plane->target)->parent, true)`. CSimLink::DeleteMe (Sim.cpp:525) sets m_pTarget = 0 when the carrier's controller dies. Bombs released with a delay stay under the airplane for up to several seconds (AIAirplane.cpp:213-219: a stick accumulates delays of >= 0.25 s each).
- Trigger/effect: the airplane's controller removed while its object (and the pending bombs below it) lives on - e.g. shot down during a stick release, if its controller goes before the object: null read, CTD. Not settled whether the game ever deletes the controller without the object.
- Fix idea: if the link is null, drop the bomb from its current parent (or destroy it).

<a id="sim-110"></a>
#### SIM-110: The ammunition slot table has no overflow handling (slot 1024 aliases the next global)

- Where: SH3Sim/Bold.cpp:42-52 CSimAmmo::CSimAmmo (SH3SIM 0x1001e760); Sim/Amun.h:106-112 ~CSimAmmo; SimNet.cpp:443/493 GetSlot / Get44988
- Origin: original (MATCH)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-110)
- Kind: corruption (memory)
- Confidence: E (code); H (needs > 1024 live ammunition prototypes)
- What: the ctor leaves `m_nSlot == 1024` when all 1024 slots are taken; the dtor then does `s_ap44988[1024] = 0` (one past the end; by the naming the next .bss global at 0x10045988 is s_p45988, the list of all AI commanders), and CSimManNet writes GetSlot() = 1024 into the save, which a load resolves with `Get44988(1024)` and treats as a CSimAmmo.
- Trigger/effect: only roots (CreateInstance) take slots, clones copy the slot; with very large missions / mods loading more than 1024 shell, charge and torpedo prototypes: the AI commander list head is cleared when one of the unregistered prototypes is destroyed (AI stops reacting), or a CTD on load.
- Fix idea: a separate "no slot" value (-1) tested in the dtor and in SerializeState.

<a id="sim-111"></a>
#### SIM-111: amun_Torpedo::Init clamps the speed index to m_nSpeeds instead of m_nSpeeds - 1

- Where: SH3Sim/Torpedo.cpp:383-404, amun_Torpedo::Init (SH3SIM 0x10021d80)
- Origin: original (MATCH)
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-111)
- Kind: corruption (wrong values from out-of-bounds read)
- Confidence: E (code); H (needs an out-of-range speed selection from sh3.exe or the save)
- What: `m_nC8 = m_nC8 < 0 ? 0 : (m_nC8 > m_nSpeeds ? m_nSpeeds : m_nC8);` then `m_pSpeeds[m_nC8]` (speed, range) and `m_pSteer->m_f2C *= speed / range`. Index m_nSpeeds is one past the EngAlloc'd "Speeds" block.
- Trigger/effect: a torpedo whose selected speed index equals the count (e.g. a torpedo type with fewer speed entries than the UI offers, mods): speed and range read from heap garbage - a torpedo with a random speed/run length, NaN/inf premature rate.
- Fix idea: clamp to `m_nSpeeds - 1`.

<a id="sim-112"></a>
#### SIM-112: the magnetic pistol's proximity signal uses the world z component (unsettled)

**Update 2026-11-30:** reconstruction error, not a 1.4b bug (found 2026-11-30): 1.4b reads the vertical component. At SH3Sim 0x10022ca9 `fld [esp+0x24]` runs while FastNormalize's two arguments are still pushed, so it reads d+4 = d[1]; the DLL rebuild (v1.3 .. v2.0) wrote `d[2]`, and the audit took that source for the original. The switch's 1 was the original behaviour, its 0 (and `[Stability] Enabled=0`) the reconstruction error. The switch was removed: the code reads d[1] always (emulation: 300 magnetic cases equal to 1.4b; the switch at 0 differed in 107).

- Where: SH3Sim/Torpedo.cpp:597-608, amun_Torpedo::Update (SH3SIM 0x10021fc0)
- Origin: original (MATCH)
- Category: B
- Behaviour review: visible, gets a switch (confirmed (code level); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-112)
- Kind: wrong behaviour
- Confidence: H (suspicious, not settled)
- What: `d = hit->m_vAt - pos; FastNormalize(d, d); float c = fabs(d[2]); chance = c > 0.7f ? c : 0;`. The scene is y-up (y > 0 above the sea, Torpedo.cpp:471, Amun.h header), the torpedo is parented to the world, and SH3ColManager::RayCollide (from == 0) returns m_vPoint in world coordinates (SH3ColManager.cpp:893). So the signal is the hull's north/south direction from the torpedo, not "hull overhead" as a magnetic (under-keel) pistol would need (d[1]).
- Trigger/effect: magnetic detonations depend on the target's compass bearing from the torpedo: a torpedo passing under a keel triggers only when the closest hull point lies roughly north or south of it; dud/miss rates of magnetic shots vary with geometry in a way players cannot reason about.
- Fix idea: if confirmed in-game, use `fabs(d[1])` (or the torpedo-frame vertical) behind a switch.

<a id="sim-113"></a>
#### SIM-113: The dud effect is spawned on every sub-step while the torpedo touches a hull

- Where: SH3Sim/Torpedo.cpp:568-569, amun_Torpedo::Update (SH3SIM 0x10021fc0)
- Origin: original (MATCH)
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-113)
- Kind: leak (effect objects) / wrong behaviour
- Confidence: E (code); H (effect objects' own lifetime)
- What: `if (m_pDud) SimSpawn(m_pDud, obj->parent, hit->m_vAt);` - unlike every other effect of the round (splash, explosions, all set to 0 after one use, header line 290) m_pDud is never cleared, and an unarmed or soft-impact torpedo stays in contact for several 0.05 s sub-steps while it is deflected along the hull.
- Trigger/effect: a dud scraping along a ship spawns one dud effect hierarchy per 0.05 s (a cluster of dud effects; if the effect has no own end, objects accumulate in the world for the rest of the mission).
- Fix idea: spawn it once (clear m_pDud after use, as the other effects).

<a id="sim-114"></a>
#### SIM-114: wpn_Cannon ballistics: degree clamp applied to radians, unbounded bisection

- Where: SH3Sim/Cannon.cpp:384-407 wpn_Cannon::Init (SH3SIM 0x1000d100); Cannon.cpp:536-561 vf34 (0x1000d9b0)
- Origin: original (MATCH)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-114)
- Kind: wrong behaviour / hang (data)
- Confidence: E (code); H (data outside stock values)
- What: `a = m_f1C0 * 0.017453292f; a = a < 0 ? 0 : (a > 85.0f ? 85.0f : a);` clamps radians against 85 (meant 85 deg), so "Range/angle" >= 90 deg passes: cos(a) ~ 0, `u = range / (cos(a)*v)` huge, `hi - lo <= 0.0001` skips the bisection and m_f1C0 keeps the ANGLE (1.57) as the drag coefficient. vf34's `while (!(fabs(f) < 5.0f))` has no iteration limit: with a NaN f (shell_speed 0 with a Range group: hi = 0, ih = inf, t*ih = NaN) it never ends.
- Trigger/effect: mod gun data with angle >= 90 deg or shell_speed 0: absurd shell drag (guns that cannot reach anything) or a hang when the AI asks for the range.
- Fix idea: clamp to 1.4835 rad; cap the bisection iterations.

<a id="sim-115"></a>
#### SIM-115: Spawned ammunition / model parts used without null tests (mod-data CTDs)

- Where: Cannon.cpp:895-907 wpn_Cannon::Shoot (0x1000dd10) `sh = SimFindCtl(o, SHELL)` then writes; DCRack.cpp:307-322 Update (0x1000f1d0) and KGun.cpp:266-288 Update (0x10010a60), KGun.cpp:373-385 CSimKGunNet::OnNetMessage `dc` unchecked; Torpedo.cpp:526 Update and SubTorpedoSys.cpp:533 LoadTube (0x10012830) `obj->geometry + 0x94/+0x84`; KGun.cpp:179 Init `o->geometry + 0xA8`; Hedgehog.cpp:157/205 Init/vf26 `m_nAC->geometry`; SubTorpedoSys.cpp:924 Launch `o->geometry + 0x78`; DCRack.cpp:196-221 Init `KT[KN - 2]` with KN < 2
- Origin: original (MATCH / FUNC-EQ)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-115)
- Kind: crash
- Confidence: E (code); H (data: stock data presumably always has them)
- What: the "shell"/"type"/"bomb" prototypes are only typed in the property ("object->amun_Shell"); the copy's controller is not tested. Models whose geometry sits on a child node (SimRadius in Amun.h handles that case for depth charges, these sites do not), and animation tracks with a single key, are read through null / at index -1.
- Trigger/effect: a mod gun/rack/torpedo with a wrong ammunition object or a dummy root node: CTD on first shot / load.
- Fix idea: null tests (skip the shot / fail Init), SimRadius-style child fallback, KN >= 2 test.

<a id="sim-116"></a>
#### SIM-116: Weapons keep a pointer to the fight commander's skill after it is gone

- Where: SH3Sim/AIFight.cpp:276-277 cmdr_AIFight::Init (`w->m_pA8 = &m_fSkill`), never restored by ReleaseUnits (AIFight.cpp:642) or ~cmdr_AIFight (AIFight.cpp:156); read by Cannon.cpp:420/757, KGun.cpp:233, Hedgehog.cpp:275 every frame
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-116)
- Kind: crash / wrong behaviour (use after free read)
- Confidence: H
- What: CSimAttached::m_pA8 (default &g_fSim108) is redirected to a member of the commander; when the commander is deleted while the unit and its weapons live on, the weapons read freed memory as their crew factor (reload speed, "no crew" test).
- Trigger/effect: only if a commander can die before its unit (not found in these files: on unit death both go through the same link sweep). A reload running at a random rate, or a read fault after heap reuse.
- Fix idea: ReleaseUnits / the dtor reset m_pA8 to &g_fSim108 for every weapon of m_pD8.

<a id="sim-117"></a>
#### SIM-117: Hedgehog fires a spigot pair after testing only its first bomb

- Where: SH3Sim/Hedgehog.cpp:311-345, wpn_Hedgehog::Update (SH3SIM 0x1000fe20); bits cleared one by one in CSimHedgehogNet::SerializeState Hedgehog.cpp:432-442 (0x1002b5e0)
- Origin: original (MATCH / FUNC-EQ)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-117)
- Kind: crash
- Confidence: H
- What: `if (!slot[0]) continue;` then both `*q` (slot[0], slot[1]) are dereferenced (`c->target`). The state reader removes charges per bit, and vf26 stores SimFindCtlHere results that are null when the bomb object has no amun_DepthCharge controller.
- Trigger/effect: a save / MP state where only the second bomb of a pair is gone, or a bad bomb object: null read at launch, CTD.
- Fix idea: test each `*q` before use.

<a id="sim-118"></a>
#### SIM-118: a searchlight aims through a raw pointer into a recyclable contact record (minor)

- Where: SH3Sim/Searchlight.cpp:145-152 SimLightSweep (0x10011160) and 169-203 Update (0x10011280); set from AIFight.cpp:854 (`&best->m_f74`)
- Origin: original
- Category: B
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-118)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-118)
- Kind: wrong behaviour
- Confidence: H
- What: m_n134 keeps `&CAIPoint::m_f74` across frames. A lost contact's point is moved to the free list m_pEC (AIFight.cpp:540-547) and reused by NewPoint for the next detection candidate; until the next sweep update the light tracks whatever that recycled point holds. (ClearPoints, which frees points, is always followed by ReleaseUnits, which clears the pointer, so no freed-memory read was found.)
- Trigger/effect: at night a searchlight may briefly swing to another (candidate) position after its contact is dropped.
- Fix idea: store the position by value or clear the light's aim when the point is recycled.

<a id="sim-201"></a>
#### SIM-201: The patrol/career tables grow, but m_nPatrols / m_nCareerSlots are never updated, and the careers reset loop uses the patrol count

- Where: gameinfo.cpp:2601-2620 CGameInfo::ReInitCareerFile (SH3 0x4f02c0); gameinfo.cpp:2656-2675 ReInitPatrolsFile (0x4f05c0); gameinfo.cpp:3612-3626 / 3793-3821 CGameInfo::Init (0x4f0c60); gameinfo.cpp:5611-5614 DeleteCurrentCareer (0x4efe80)
- Origin: original (0x4f05c0 checked: m_nPatrols at +0x1d9b04 is only read, and `add eax,0x19` feeds the allocation and the Size key)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-201)
- Kind: crash / corruption (memory)
- Confidence: E (code path); H (how often it is triggered)
- What: When m_curPatrol >= size, all 111 arrays are reallocated with size+25 records, and `[INIT] Size = size+25` is written to the file. The in-memory size is not changed, though. The career branch then resets records `j = m_nPatrols .. m_nPatrols+25` in arrays of `m_nCareerSlots+25` records (`for (int j = m_nPatrols; ...) ResetCareerRecord(i, j)`, marked "(sic: m_nPatrols)" in Init). DeleteCurrentCareer also loops `j < m_nPatrols` over m_careers.
- Trigger/effect: (a) Careers.cfg exists but has no or a zero `[INIT] Size`, for example after the known truncating CIniFile save, while Patrols.cfg is intact. Then m_nCareerSlots = 0, the arrays grow to 25 records, and ResetCareerRecord writes records 75..99 (25 x 0x5d0 bytes) past each of the 111 heap blocks. This happens in the constructor on every start, so the game crashes on every launch until the file is deleted. (b) LoadCareerList re-reads the Patrols.cfg of every other player against the current player's size. A profile with more than size+25 patrols makes ReadPatrolsFile write records past the arrays (0x6dd8 bytes each). (c) Within one session the size never grows past the original value +25.
- Fix idea: Set m_nPatrols / m_nCareerSlots after growing, grow to max(needed, size+25), and reset only the new records of each table using its own count. Clamp the Size read from a file to >= the stored count.

<a id="sim-202"></a>
#### SIM-202: LoadSceneFile and CForest dereference a null object when the file loads nothing

- Where: Terrain.cpp:88-99 LoadSceneFile (SH3 0x5081b0); Terrain.cpp:347-357 CForest::CForest (0x508d90); caller Terrain.cpp:632-634 CTerrainSector::PlaceLocations (0x509a00)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-202)
- Kind: crash
- Confidence: E
- What: `obj = 0; ... if (child != last) obj = child; obj->parent->RemoveChild(obj, ...)` runs with obj == 0 whenever the .dat/.dsd pair produced no object. PlaceLocations' `if (!o) continue;` shows the intended contract, but it can never be reached. `memcpy(strrchr(file, '.'), ".dsd", 4)` also has no NUL check.
- Trigger/effect: A Locations.cfg `FileName` or a Terrain.cfg `ForestName` that names a missing or broken .dat (common with terrain/harbour mods) crashes the game to desktop when the player comes within 3 sectors (15 km) of the cell.
- Fix idea: Return 0 before the RemoveChild when obj is 0, and make CForest leave m_object 0 in that case (AddForestObjects already tests m_object).

<a id="sim-203"></a>
#### SIM-203: Terrain height lookups use the tile cache result without a null check

- Where: TerUtils.cpp:734-765 CTerrainTiles::GetHeight / GetCorners / GetSample (SH3 0x507f70 / 0x5080b0 / 0x508170); TerrainMaps.cpp:143-155 CTerrainMap::ReadData (0x506330)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-203)
- Kind: crash
- Confidence: E (path); H (data)
- What: GetTile returns 0 when LoadTile fails (missing or corrupt RS.RL / MK.RL2, wrong unpacked size, out of memory) and only logs it. The callers then read `tile->m_data[...]`. GetHeight has no range check on x/z: AddForestObjects / PlaceLocations add model offsets to the sector origin, and a sector next to the date line can ask for lon 180 (an "E180" tile). IsFlat checks the range, GetHeight does not.
- Trigger/effect: A terrain mod with a missing tile, a damaged TerrainData.BFI, or a coastal sector at the 180 deg meridian crashes the game. The WriteMessage box appears first, then the CTD.
- Fix idea: Return a sea-floor height (and an all-water raster in ReadData) when GetTile returns 0, and wrap lon to -180..179.

<a id="sim-204"></a>
#### SIM-204: The RLE decoders of the terrain tiles have no output bound, and the -128 / -32768 count goes negative

- Where: TerUtils.cpp:14-62 RleDecode8 / RleDecode16 (SH3 0x506cf0 / 0x506da0); caller LoadTile TerUtils.cpp:594/651 (0x507ac0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-204)
- Kind: corruption (heap) / crash
- Confidence: E (code); H (data)
- What: The decoders write any amount into the fixed TILE_HEIGHT_SIZE / TILE_MASK_SIZE buffer. LoadTile compares the size only after decoding. `n = -n` for n == -128 (char) / -32768 (short) stays negative, so `memcpy(dst, src, n)` gets a length of about 4 GB. The source is read past `len` too.
- Trigger/effect: A corrupt or hand-made tile overflows the heap, or crashes inside memcpy, while the player sails into the tile.
- Fix idea: Pass the output capacity, stop at it, treat -128 / -32768 as 128 / 32768 literals (or reject them), and check `len` before every read.

<a id="sim-205"></a>
#### SIM-205: CTerrainSector::Build uses the result of CTerrainTypes::Find without a null check

- Where: Terrain.cpp:880-882 CTerrainSector::Build (SH3 0x50a6c0); Env.cpp:155-172 CTerrainTypes::Find (0x50b240)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-205)
- Kind: crash
- Confidence: E (path); H (data)
- What: Find returns 0 when no TerrainTypeDef has the sector's type with a matching date and none has DefaultTerrType. `def->m_forest` is then a null dereference, and later m_forest->... in AddForestObjects / UpdateNormals.
- Trigger/effect: A Terrain.cfg whose DefaultTerrType has no TerrainTypeDef, or a type raster byte mapped through IdxConversion to an undefined type, crashes the game when the sector window moves.
- Fix idea: Fall back to the first type (or to a dummy CForest without textures) when Find returns 0.

<a id="sim-206"></a>
#### SIM-206: LoadCareerList indexes names[-1], overflows names[100], and can recurse without end

- Where: gameinfo.cpp:2687-2756 CGameInfo::LoadCareerList (SH3 0x4f0920); gameinfo.cpp:138-152 CountCareerFiles (0x4db680)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-206)
- Kind: corruption (stack) / crash / hang
- Confidence: E
- What: `last` starts at -1 and is incremented only for folders that contain a Careers_0.cfg. Then `strcpy(names[last], fd.name)` runs for every folder, so a first folder without Careers_0.cfg writes 50 bytes before the stack array, and every such folder overwrites the previous name. The array is `char names[100][50]`, but the cleanup only starts above 110 careers. The cleanup deletes folders without "Careers.cfg" (a different test from the counting one) and then calls LoadCareerList again: when nothing is deleted, the recursion never ends. FindCareerSlot / NewCareerSlot index m_careers[i] (111 entries) by g_nbCareer.
- Trigger/effect: A player who created a name but never finished a first patrol (no Careers_0.cfg) and sorts first in the folder listing corrupts the stack at every start. The neighbouring locals are dir and cwd, and cwd is used for the chdir back, so later relative data paths can go wrong. Profiles are also re-initialised under the wrong career index. With more than 100 counted careers the stack array overflows, and with more than 110 that all have Careers.cfg the game hangs and dies of a stack overflow.
- Fix idea: Keep a separate folder counter, bound it to 100/110, use the same file test for counting and deleting, and stop the recursion when nothing was deleted.

<a id="sim-207"></a>
#### SIM-207: CMsgList::Insert decrements m_count twice: message nodes leak and survive a reload

- Where: gameinfo.cpp:2154-2157 CMsgList::Insert (SH3 0x4e45e0); RemoveAll 2229 (0x4dba00); ~CMsgList 239
- Origin: original (the source comment says sh3.exe does the same)
- Category: A
- Cause review: should be b; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-207)
- Kind: leak / wrong behaviour
- Confidence: E
- What: `if (++m_count > 20) { RemoveAt(m_count - 1); m_count--; }`, and RemoveAt already decrements. Each overflow leaves one more node in the list than m_count, so the list keeps growing by about one node per two overflows. RemoveAll and the destructor delete only m_count nodes, so after ResetMessages (load) m_head still holds the old nodes. Insert's same-id check then finds those stale nodes and only re-dates them, so freshly loaded or queued messages with that id are dropped. GetActive never shows nodes past m_count.
- Trigger/effect: Long patrols with busy crew reports leak memory slowly. After loading a save, some crew messages do not appear.
- Fix idea: Drop the extra `m_count--`, and let RemoveAll free nodes until m_head is 0.

<a id="sim-208"></a>
#### SIM-208: CMsgList::Save writes the first pending message for every index

- Where: gameinfo.cpp:265-297 CMsgList::Save (SH3 0x4dbae0), called by CGameInfo::InstantSave 0x4db7f0
- Origin: original (the source comment says so)
- Category: B (the restored crew messages change)
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-208)
- Kind: corruption (save data) / wrong behaviour
- Confidence: E
- What: `rec = ...GetActive(sim, 0)` is called inside `for (i < m_count)`, so every [Msg%d] section is a copy of message 0. When message 0 has timed out, GetActive deletes it, returns 0 and leaves a gap. CMsgList::Load stops at the first missing MsgId.
- Trigger/effect: After loading a save, the queued crew/radio messages are N copies of the first one (Insert then merges them by id), and the others are lost.
- Fix idea: Pass `i`. This keeps the timeout drop, but the index must then not advance when an entry is dropped.

<a id="sim-209"></a>
#### SIM-209: CheckShipsInRange / CheckContactDistance test the damage pointers instead of the damage values

- Where: gameinfo.cpp:1380/1391 CGameInfo::CheckShipsInRange (SH3 0x4e1f00); gameinfo.cpp:1422/1426/1428 CheckContactDistance (0x4e2070); caller UpdateMonitoring 5052-5056 (0x4fa5c0)
- Origin: original (0x4e2070 checked: `test edi,edi` / `test ebx,ebx` on the argument pointers)
- Category: B (crew report and alarm behaviour changes)
- Behaviour review: visible, gets a switch (unsettled (the entry's description of the effect is wrong); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-209)
- Kind: wrong behaviour
- Confidence: E
- What: `(dmgA && (c->m_flags & 1)) || (dmgB && dist < 1000)`, `if (dmgA) return true`, and `!dmgA && dmgB` are written with int*, and the pointers are always non-null. The early-out in CheckShipsInRange is `!*dmgA && *dmgB`, which looks inverted.
- Trigger/effect: With any visually spotted enemy contact (or any selected target) and no flooding, the "in danger" branch is taken whether or not the boat is damaged. The crew report state machine therefore picks the damage/danger reports (0x39.., CheckDamageReports) when it should pick the contact ones. This is part of the over-eager watch-officer chatter.
- Fix idea: Dereference the pointers (`*dmgA`, `*dmgB`) and check the intended early-out. Put it behind a switch, since it changes the reports.

<a id="sim-210"></a>
#### SIM-210: Counts read from data files (mods) are not bounded against the fixed CGameInfo tables

- Where: gameinfo.cpp CGameInfo::Init (SH3 0x4f0c60): Flotilla.cfg 3938-4019, basic.cfg 4055-4060, 4144, 4163-4177, 4201-4231, 4306, 4341-4400, 4434-4497; LoadAces 875 (0x4e0510); LoadMessageTemplates 300-333 (0x4dbd70) and QueueMessage 5504 (0x4ef9e0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-210)
- Kind: corruption (memory)
- Confidence: E (code); H (depends on the mod data)
- What: Each of these counts indexes a fixed table without a bound check:
  - Flotilla.cfg: NbFlotilla (m_flotillas[10]), NbBases / NbDate (10), iNbName (50), NbUboats (m_uboat[4]).
  - Flotilla.cfg `Date%d%d`: `y = date - 1939` indexes m_flotillasByYear[10][11] with no range check, so a date before 1939 or after 1948 is a negative or too-large index, and an 11th starting flotilla in one year writes into the next row.
  - basic.cfg: NbComp (15), Nb%d (15 slots), NbVersion, NbYears and the tube counts (g_subAmmoCfg), SubNb (20), NbGuns (20), EQUIP/SPECIAL Nb (20) and NbSub (10), NAVAL_ACADEMY Nb (m_examLimits[5]).
  - UboatAces.cfg: Nb (40), NbVal (100).
  - Message_XX.cfg: Param%d (7 ogg names, also copied by QueueMessage's strcpy loop).
- Trigger/effect: Campaign/flotilla mods with more flotillas, bases or dates overwrite other members of the 2.6 MB CGameInfo or of the globals. The effect is wrong career data or crashes far from the cause.
- Fix idea: Clamp every count to its array size (and y to 0..9), with one log line per clamped key.

<a id="sim-211"></a>
#### SIM-211: CGameInfo::Serialize trusts the tube counts and the boat type in the save; unused compartments write index -1

- Where: gameinfo.cpp:5813-5852 CGameInfo::Serialize (SH3 0x4fb440)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-211)
- Kind: corruption (save/memory)
- Confidence: E (path); H (needs a damaged or foreign save for the first part)
- What: On read, m_tubeCounts[0..6] come from the stream and the loops then write m_foreTube[10], m_aftTubes[2] and the other tube lists with no bound. g_CampaignMode is read from the same stream and used immediately as the m_comps[4] index. The compartment loop runs `for (j = m_count; j < 15; j++) m_compCrew[i][j] = -1;`, and m_count is -1 for compartments that basic.cfg does not define (Init sets -1). That stores -1 into m_compCrew[i][-1], which is m_compCrew[i-1][14], or for i = 0 the last 4 bytes of m_e0[1].
- Trigger/effect: A damaged save, or one from a mod with other tube counts, corrupts CGameInfo. The [-1] write runs on every save and load, but it is harmless unless a boat has a 15-man compartment in front of an undefined one.
- Fix idea: Clamp the counts after reading, range-check g_CampaignMode, and start the -1 fill at max(m_count, 0).

<a id="sim-212"></a>
#### SIM-212: ~CGameInfo frees new[] arrays with delete and never removes itself as a game event listener

- Where: gameinfo.cpp:2126-2135 CGameInfo::~CGameInfo (SH3 0x4e4460); constructor 479-484 (0x4fdda0)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-212). Re-check 2026-11-30 against the original binary: not a bug (both forms are the same single free in 1.4b 0x4e449b); see STABILITY_FIXES.md (Not fixed)
- Kind: crash (possible) / UB
- Confidence: H
- What: `delete m_patrols[i]` / `delete m_careers[i]` free memory allocated with `new SPatrol[n]`. The types are POD and use the engine allocator, so this is benign in practice. The constructor's `src->AddListener(this)` has no matching removal. The event source is a controller in CGameSim's sub-objects, and CGameSim deletes m_gameInfo before its sObject base destroys them.
- Trigger/effect: If the source sends an event, or touches its listeners, during the CGameSim teardown, it calls into freed memory (a CTD on exit). Not confirmed.
- Fix idea: Use delete[], and remove the listener in the destructor (if the source has a remove slot), or clear the pointer.

<a id="sim-213"></a>
#### SIM-213: UpdateRenownInPatrol has no bound on the sunk-ship list and copies names with strcpy

- Where: gameinfo.cpp:1592-1631 CGameInfo::UpdateRenownInPatrol (SH3 0x4e25f0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-213)
- Kind: corruption (memory/career data)
- Confidence: E (code); H (trigger)
- What: `m_sunkShips[n]` (100 entries) is filled with no bound. `strcpy(m_name[0x1e], u->m_name)` / `strcpy(m_class[0x1e], u->m_class)` copy names of any length. `m_sideRenown[u->m_side]` (3 entries) is indexed unchecked. The list is walked `m_sunkCount` times with no test for a null `u->next`.
- Trigger/effect: A unit or class name of 30 characters or more (mission editor or mods) overwrites the next record. The last record runs into m_5f00..m_5f48 (dead/wounded counters, hull, renown) of the patrol written to Patrols.cfg. More than 100 ship kills in one patrol overwrite the medals, the description and the save names.
- Fix idea: Bound n by 100, use strncpy with a terminator, and range-check m_side.

<a id="sim-214"></a>
#### SIM-214: The per-class lists read from Patrols.cfg are not bounded

- Where: gameinfo.cpp:2967-3011 CGameInfo::ReadPatrolsFile (SH3 0x4e7090); Init 3870-3910; SavePatrolsSection 614-649 (0x4dbfa0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-214)
- Kind: corruption (memory)
- Confidence: E (code); H (trigger)
- What: The warship class counts m_088[i] are set by UpdateRenownInPatrol from the real kills, and SavePatrolsSection writes `WarShipsSide%d_%d` for j < count. On reading, these keys fill m_0c0[14][20] / m_classNameWarShips[14][20][30] with no bound. The same holds for the merchant [4][20] and aircraft [7][20] lists, and for ShipsSunkNb against m_sunkShips[100].
- Trigger/effect: More than 20 sinkings of one class in a patrol, or an edited Patrols.cfg, writes into the next class rows and then past the padding. With large counts the overflow runs into the following SPatrol fields and records.
- Fix idea: Clamp every count to 20 (100 for the sunk list) on read and on write.

<a id="sim-215"></a>
#### SIM-215: g_szLoadErrors (1 KB) is appended to without a bound; the load-progress pointer sits behind it

- Where: scene.cpp:459-467 AddLoadError (SH3 0x4d6a30); ReportLoadErrors 472-482 (0x4d6aa0); LoadScene 767-775 (0x4d7fe0); data at scene.cpp:284-289
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-215)
- Kind: corruption / crash
- Confidence: E (code); H (trigger)
- What: `strcat(g_szLoadErrors, g_szLoading)` runs once per distinct failing file name, with no length check. Behind the 0x400 bytes lie g_bNoLighting, g_bHideParticles and `g_loadProgress`, a pointer that CSceneLoader::Answer calls (`g_loadProgress->Message(...)`) for every chunk. The list is cleared only by ReportLoadErrors, which returns early when WriteMessage is null, so the list also grows across loads. `g_szLoadErrors[strlen(...) - 1] = '.'` writes index -1 when g_bLoadErrors is set but the list is empty.
- Trigger/effect: A mod with many missing equipment objects, textures or files ("Equipment ... not found", "Object(equipment) ... not found"), roughly 40 or more names, overwrites g_loadProgress, and the next chunk load jumps through a garbage vtable (CTD while loading a mission).
- Fix idea: Append only while it fits (or count the omitted ones), and check strlen > 0 before writing the '.'.

<a id="sim-216"></a>
#### SIM-216: CSceneLoader::Answer dereferences a null object / ID-conflict lookup

- Where: scene.cpp:1671-1687 CSceneLoader::Answer case 4 (SH3 0x4da190); case 2 1722-1725
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-216)
- Kind: crash
- Confidence: H
- What: `if (!obj || !memcmp(obj->ID, id, 8)) { if (g_bObjectUnlit && obj->geometry) ...; if (!g_bObjectFlag2 && obj->geometry ...` dereferences obj when the base loader created no object. The conflict log `((sRefTarget *)obj->FindBypID(id, 0))->name` (and the material version `(*materialList)->FindBypID(id, 0))->name`) dereferences the lookup result even when nothing has that ID.
- Trigger/effect: A broken object chunk, or an object/material ID conflict whose other object is not found by ID (mods that duplicate IDs), crashes the game while loading, instead of writing the "already loaded (or ID conflict)" log line.
- Fix idea: Test obj first, and print "?" when FindBypID returns 0.

<a id="sim-217"></a>
#### SIM-217: Building a crew figure dereferences missing models and parts

- Where: scene.cpp:399-453 CGameSim::CreateFigure (SH3 0x4d7ce0); ConfigureMan.cpp:19-35 CCrewFigure::SetLight (0x5003a0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-217)
- Kind: crash
- Confidence: E (path); H (data)
- What: These are all used without a check:
  - FindOrLoadUnit's result: `src->Clone()` and `FindOrLoadUnit(...extraFile)->Clone()`.
  - the "Body" child: `fig->m_body->geometry`.
  - the "DMY_Head" dummy: `dummy->child` / `dummy->AddChild`.
  - the hat dummy `hat`.

  SetLight dereferences m_headPart1 / m_headPart2, which stay 0 when the head model has fewer than two children. The body file names come from SHeadSet::m_dat, which LoadCrewHeads never clears (only ScanHeadFolder writes it when it finds a .dat).
- Trigger/effect: Crew-face/body mods with a missing file, a renamed dummy or a head model with one sub-part crash the game in the barracks, crew management or interior views.
- Fix idea: Check each lookup, skip the figure or part when it fails, and memset m_dat / m_tga in LoadCrewHeads.

<a id="sim-218"></a>
#### SIM-218: LoadCrewHeads overflows the SHeadSet tables and leaks find handles

- Where: gameinfo.cpp:1813-2011 FindHeadModels / FindHeadFiles / CollectTgaFiles / ScanHeadFolder / LoadCrewHeads (SH3 0x4e3460 / 0x4e3640 / 0x4e3760 / 0x4e3860 / 0x4e3a30)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-218)
- Kind: corruption (memory) / leak
- Confidence: E (code); H (trigger)
- What: These have no bounds:
  - m_nNations (20 rows).
  - m_nHeadTga[n] (10 textures per nation): `m_headTga[n][m_nHeadTga[n]]`.
  - the body textures `names[*count]` (m_tga[kind][10]).
  - `sprintf` of "data/Crew/Head/OFF/<nation>/<kind>/<file>" into 100-byte slots.

  FindHeadModels never calls _findclose(h). When `_findfirst` fails inside a nation folder, the function returns with the cwd left in that folder (normally unreachable, because "." always matches).
- Trigger/effect: Crew mods with more than 10 head textures per nation, more than 20 nations or long file names overwrite the next tables inside CGameInfo (the helmet/headphone names, m_dat/m_nTga, and the next SHeadSet). Each game start also leaks one find handle per nation's Helmet/HPhones folder.
- Fix idea: Stop at the array sizes, use _snprintf with a terminator, and close the handle.

<a id="sim-219"></a>
#### SIM-219: The cloned torpedo controller is not counted but is uncounted

- Where: GameInfoSensor.cpp:58-64 CGameInfoTorpedo copy constructor (SH3 0x500cb0, used by Clone 0x501140); destructor 213-227 (0x5012a0); Init 41-55 (0x500c40)
- Origin: original (unclear whether the in-game torpedoes are clones)
- Category: B (crew torpedo reports)
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-219)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-219)
- Kind: wrong behaviour
- Confidence: H
- What: Init (the list and network constructors) does `m_1fea68++`, `m_1fea6c++`. The copy constructor copies m_counted and does neither. The destructor always does `m_1fea68--`, and `m_1fea6c--` when m_counted is set.
- Trigger/effect: If launched torpedoes get their GameInfoTorpedo controller through Clone (the hierarchy clone of the weapon model), the "torpedoes in the water" / "running at a target" counters go negative. UpdateReports and GetHullMessage then misjudge the torpedo-hit report states.
- Fix idea: Count in the copy constructor as Init does, after checking how the controller reaches a launched torpedo.

<a id="sim-220"></a>
#### SIM-220: Rank decorations leave the render target set, and the null check of the WriteMessage call is misplaced

- Where: ConfigureMan.cpp:44-50 and 74-80 CCrewFigure::DrawRank (SH3 0x5004d0); ConfigureMan.cpp:111 InitRanks (0x500a50)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-220)
- Kind: wrong behaviour / crash
- Confidence: H
- What: `if (rank == -1) return;` leaves after `cam.SetRenderTarget(m_rankTex, ...)` without `cam.ReleaseRenderTarget()`. `if (tex->width != 256 || tex->height != 128 && WriteMessage)` calls WriteMessage even when it is null, whenever the width is wrong. `u[rot % 4]` with a negative Rot from Ranks.ini reads before the array.
- Trigger/effect: Clearing a figure's rank (rank -1) can leave the device rendering into the 256x32 rank texture until something resets the target. The result is a black or corrupted UI frame. A rank texture mod with the wrong width crashes the game when no message handler is installed.
- Fix idea: Release the target before the return, fix the precedence, and use `((rot % 4) + 4) % 4`.

<a id="sim-221"></a>
#### SIM-221: One-line text is limited to 127 characters (char length), and the line table can overflow

- Where: font.cpp:55-66 CTextCursor::GetLength (SH3 0x50d960), used in font.cpp:211 CFontBase::ComputeLines (0x50e280); font.cpp:219 / 262 (m_lineEnds[FONT_MAX_LINES], font.h:114)
- Origin: original
- Category: B (visible text changes)
- Behaviour review: visible, gets a switch (confirmed (mods/translations only)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-221)
- Kind: wrong behaviour / corruption
- Confidence: E
- What: GetLength returns `char`, so for FONT_ONELINE `m_lineEnds[0] = GetLength() - 1` is wrong for any text with more than 127 visible characters: 128..255 give a negative end (nothing is drawn), and longer texts draw their first (length mod 256) characters when that remainder is below 128, nothing otherwise (`movsx ecx,al` at 0x50e2f2). In ComputeLines the loop breaks only at m_lineCount == 0x400 and then writes `m_lineEnds[m_lineCount]`, i.e. into m_lineCount itself. A box narrower than one glyph puts one character per line, so a text of more than 1024 characters reaches this.
- Trigger/effect: Long one-line labels or tooltips (translations, mods) are cut or disappear. The line-table overflow resets the line count to a wrong value (wrong drawing, no crash seen).
- Fix idea: Return int, and break at FONT_MAX_LINES - 1 so the final store stays in bounds.

<a id="sim-222"></a>
#### SIM-222: The near-plane horizon list m_horizon[32] has no bound; an overflow overwrites m_horizonCount

- Where: WaterObject.cpp:459-467 / 517-576 CWaterObject::ComputeHorizon (SH3 0x502930); WaterObject.h:63-64
- Origin: original (more likely with our Modernization FOV changes)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-222)
- Kind: corruption / crash
- Confidence: H
- What: CLIP_EDGE does `m_horizon[m_horizonCount++]` up to twice per triangle for 5x5 quads x 2 triangles (up to 100 points). Only points off to the side or below the screen are dropped again. Entry 32 is m_horizonCount itself, followed by m_updateBump and then the next CGameSim member. After the first overflow the count holds float bits (~10^9), so the next store and RenderHorizon's loop run far outside the object.
- Trigger/effect: The camera at the waterline (bridge or periscope cam in heavy seas) with small wave tiles (Env data) or a wider horizontal FOV keeps more crossing triangles. This can corrupt memory, or crash in RenderHorizon.
- Fix idea: Stop adding at 32 points (or at 30, so that pairs stay complete). Related, harmless: Action adds the uninitialised `d[2]` to m_bumpScroll[2] (WaterObject.cpp:233-239, as in sh3.exe); only .xy are used.

<a id="sim-223"></a>
#### SIM-223: The sky/sun objects are used without null checks

- Where: scene.cpp:957-963 / 1060-1064 CGameSim::DrawMuseum (SH3 0x4d90f0); SetupSky 1294-1371 (0x4d6dd0); SunHalo.cpp:111-115 CSunHalo::Update (0x503ce0), 69-77 Render (0x503940)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-223)
- Kind: crash / UB
- Confidence: H
- What: These are used without checks:
  - m_lights, which is 0 when the scene has no "Sky": `RemoveChild(m_lights)`, `m_lights->_unk_0xa0`.
  - m_sunHalo, which is 0 when the Sky has no "Sun" child: `m_sunHalo->Update/Render`.
  - `m_sun->geometry->materials[0]->alpha` in Update (Render checks it).

  Render also leaves `color` uninitialised when the sun has no material.
- Trigger/effect: Environment or sky mods (EnvColors / SkyColors .dat or scene.dat) without the expected objects crash the game every frame.
- Fix idea: Check the pointers, and initialise color to white.

<a id="sim-224"></a>
#### SIM-224: The terrain type raster is indexed without a bound against its file size

- Where: Env.cpp:115-123 CTerrainTypes::GetType (SH3 0x50b020); Env.cpp:214-220 constructor (0x50b2b0); TerUtils.cpp:206-225 LoadFilePart (0x506e40)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-224)
- Kind: crash (out-of-bounds read)
- Confidence: H
- What: `m_map[col - row * w]` is used with no range check. m_map is whatever TerrainTypes.raw holds, and its size is never compared with TypeImageDimX * TypeImageDimY from Terrain.cfg. LoadFilePart does not check the result of fopen (fseek/fread on NULL) when GetFileSize succeeded.
- Trigger/effect: A terrain mod with a smaller raster, or Terrain.cfg dimensions that do not match it, reads past the buffer (CTD or a garbage terrain type).
- Fix idea: Check the size after loading (else use the default raster), clamp col/row, and check fopen.

<a id="sim-225"></a>
#### SIM-225: Mine and net placement assumes that the library objects exist

- Where: Terrain.cpp:678-681 CTerrainSector::PlaceMines (SH3 0x509db0); Terrain.cpp:712-715 PlaceNets (0x509fc0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-225)
- Kind: crash
- Confidence: H
- What: `m_libObjects->FindByName("Dummy")->Clone()` / `FindByName("AntiSubNetDummy")->Clone()` are called with no check. "NavalMine" / "Col_AntiSubNet" are passed on unchecked to Place (proto->Clone()). PlaceMines/PlaceNets run for every sector built, even one with no mines.
- Trigger/effect: A data/Library mod that drops or renames these objects crashes the game on the first sector build of every mission.
- Fix idea: Look the four objects up once and skip mines/nets when one is missing.

<a id="sim-226"></a>
#### SIM-226: The navigation-map zoom levels are not sorted correctly

- Where: TerrainMaps.cpp:260-273 CTerrainMaps::LoadConfig (SH3 0x5068c0); FindZoom TerrainMaps.h:93-100
- Origin: original
- Category: B (map zoom behaviour)
- Behaviour review: visible, gets a switch (confirmed (mods only); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#sim-226)
- Kind: wrong behaviour
- Confidence: E
- What: The insertion loop `for (j = m_zoomsNo - 1; j > 0; j--)` never compares with m_zooms[0]. A second level larger than the first is stored behind it, so the array is not in descending order, which FindZoom assumes.
- Trigger/effect: A TerMaps.cfg with ascending ZoomLevels (or maps in that order) makes some zoom steps pick the wrong map or level. The vanilla order presumably hides this.
- Fix idea: Use `j >= 0`.

<a id="sim-227"></a>
#### SIM-227: PurgeForests skips the forest after each one it frees

- Where: Terrain.cpp:416-438 CTerrain::PurgeForests (SH3 0x5090d0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-227)
- Kind: leak (mild)
- Confidence: E
- What: After `m_forests.erase(i)` the loop's `i++` steps over the next element, which therefore escapes the hourly purge.
- Trigger/effect: On long voyages unused forest textures and objects are freed later than intended. Memory grows a little between purges.
- Fix idea: Decrement i after erase (or loop backwards).

<a id="sim-228"></a>
#### SIM-228: The per-frame object loop keeps a raw `next` pointer while objects act

- Where: scene.cpp:1420-1425 CGameSim::Action (SH3 0x4d7190)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#sim-228)
- Kind: crash (use-after-free)
- Confidence: H (not traced into the unit code)
- What: `for (o = m_814->sibling; o; o = next) { next = o->sibling; o->Action(step); }`. If an object's Action removes or deletes its own next sibling, `next` is dangling. m_814 is also 0 between the start of a scene load (Answer type 0 / sub 0) and LoadScene's `new CSiblingSwitch`.
- Trigger/effect: A unit destroyed or despawned by its neighbour in the same step could crash the game. This needs confirmation in the SimData/unit code.
- Fix idea: Use an iteration guard (or deferred deletion), and test m_814.

### Mission / SimData / StateMachine (MIS)

<a id="mis-01"></a>
#### MIS-01: Random group with DelayMinInterv=0 divides by zero when it enters the mission

- Where: MissionEngine/MissionEngine.cpp:439, CMissionEngine::EvolveRandomGroup (MISSIONENGINE 0x10001a90, idiv at 0x10001b49)
- Origin: original (verified in the GWX MissionEngine.dll: `idiv dword ptr [esi+0x7c]`, no test)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-01)
- Kind: crash
- Confidence: E (code path); the trigger is a data value
- What: `long last = minutes / group->m_nSpawnInterval;` m_nSpawnInterval is `DelayMinInterv` from the mission file (RandomUnits.cpp:351, no clamp). DoInitialEvolve (MissionEngine.cpp:527) turns 0 into 1 only for groups that are already inside their entry/exit window at mission start.
- Trigger/effect: a [RndGroup] with `DelayMinInterv=0` (or a negative value giving 0 after a save) whose GameEntryDate is after the mission start: the first Evolve after its entry time raises an integer divide-by-zero = CTD. Also hits the quick-mission generator (MissionGenerator.cpp:752 evolves the campaign layers).
- Fix idea: treat m_nSpawnInterval <= 0 as 1 in EvolveRandomGroup (or clamp in CRandomUnitGroup::Load).

<a id="mis-02"></a>
#### MIS-02: Formation code divides by zero (ColumnsNo=0, or fewer convoy ships than columns)

- Where: SimData/Units.cpp:676/687/710, CUnitGroup::ArrangeGroupUnits(CUnitNamesList&, CUnitNamesList&, int, int) (SIMDATA 0x10018ed0, idiv at 0x10018f50/0x10018fb0/0x1001907b); caller SimData/Mission.cpp:1129 CMission::CreateRndGroupInst (SIMDATA 0x1000a610); also Units.cpp:809 AutoArrangeGroupUnits (SIMDATA 0x100193a0)
- Origin: original (unguarded `idiv` verified in the GWX SimData.dll)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-02)
- Kind: crash
- Confidence: E (code path); H for how often stock/mod data reaches it
- What: column groups use `i % cols`; convoys compute `rows = convoy.size() / cols` and then `col = i / rows` for every non-leader convoy ship. CreateRndGroupInst passes `rg->m_nColumns` raw (only the 2-argument overload clamps cols >= 1). rows is 0 whenever the convoy list has fewer ships than columns.
- Trigger/effect: (a) `ColumnsNo=0` in any RndGroup of category 0/1/2 -> CTD when the group is instantiated (player within 45 km, MisUnits.cpp:292, or quick-mission generation). (b) A convoy RndGroup with ColumnsNo=N whose spawn rolls (SpawnProbability) produce 2..N-1 merchants -> CTD at instantiation. (c) AutoArrangeGroupUnits (run on every despawn, MisUnits.cpp:432/623, and by AddPlayerSubs) derives cols from a count that includes aircraft (types 300..306) although aircraft are not in the convoy list, so a convoy group with aircraft can also get rows = 0.
- Fix idea: `cols = max(cols, 1)` in the 4-argument overload and `rows = max(rows, 1)` (or `rows = ceil(size / cols)`).

<a id="mis-03"></a>
#### MIS-03: RndGroup CommandEntry is used as an index without a bound

- Where: SimData/Mission.cpp:1110 CMission::CreateRndGroupInst (SIMDATA 0x1000a610); Mission/MissionGenerator.cpp:868 CMissionGenerator::PickTargetGroup (SH3 0x4bdc30); Mission/CampaignRadioMessages.cpp:537 CMisUnitsConfig::ReportRandomGroup (SH3 0x4c9280)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-03)
- Kind: crash
- Confidence: E
- What: `rg->m_units[rg->m_nCommandEntry]` / `group->m_ppDefs[group->m_nLeaderDef]`; m_nCommandEntry comes from `CommandEntry` (RandomUnits.cpp:348, default 0) and is never compared with the number of [RndGroup n.RndUnit m] sections. TVector::operator[] is unchecked.
- Trigger/effect: CommandEntry >= number of RndUnit entries, or negative, in a mod's Campaign_RND.mis / single mission: a wild CRandomUnit* is dereferenced (CTD or garbage leader) when the group is instantiated, reported by radio, or considered by the quick-mission generator.
- Fix idea: clamp/validate in CRandomUnitGroup::Load (fall back to entry 0, drop the group if it has no RndUnit).

<a id="mis-04"></a>
#### MIS-04: Air group referencing an aircraft class not in the library: CTD at start-up

- Where: SimData/Equipment.cpp:310, CAirGroup::Load (SIMDATA 0x10005c60)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-04)
- Kind: crash
- Confidence: E
- What: the squadron loop reports a missing class (`WriteMessage("The air entry of class %s not found...")`) and keeps the squadron with `m_pPlatform == 0`, then `m_fMaxRadius = __max(m_fMaxRadius, m_squadrons[i]->m_pPlatform->m_fMaxRadius)` dereferences it.
- Trigger/effect: any carrier/airfield .cfg (`[AirGroup n] SquadronkClass=`) naming an aircraft folder that is missing or misspelled (a typical half-installed mod): CTD while CSimData::Deserialize loads the platforms, before the main menu.
- Fix idea: skip the radius for null platforms (and let UpdateAirStrikes/CreateAirStrike skip such squadrons: MisFight.cpp reads `sq->m_pDef->m_fRange`).

<a id="mis-05"></a>
#### MIS-05: Mission start dereferences missing platforms / countries / roster links

- Where: Mission/MisUnitsConfig.cpp:246-285, CMisUnitsConfig::RegisterUsedNames (SH3 0x4b95f0); Mission/MisUnitsConfig.cpp:615, RegisterNationNames (SH3 0x4b9970)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-05)
- Kind: crash
- Confidence: E
- What: `plat = FindPlatform(unit); g_pSim->LoadUnit(unit->m_pszClass, plat->m_pszTexture, ...)` with no null test (units, group members, RndUnits with a Class); `country = FindCountryByName(def->m_pszCountry); country->FindClassRosterByType(...)` unchecked; and for every roster class `cls->m_pNames` is CClassRoster+0x1c = m_pPlatform (SRosterClass/SNameEntry views), which LinkClassesToPlatforms leaves 0 when the class has no platform (it only prints a message).
- Trigger/effect: a mission/campaign/save that names a class or country the installed data lacks, or a roster entry Data\Roster\<country>\<kind>\X.cfg without Data\<kind>\X\X.cfg (mod mismatch): CTD while the mission loads (scene.cpp:750). This is the classic "CTD on loading the patrol after changing mods".
- Fix idea: test plat / country / m_pPlatform and skip the LoadUnit (log the class name).

<a id="mis-06"></a>
#### MIS-06: Missing string keys in data files give null-pointer CTDs (platforms/rosters/sides)

- Where: SimData/Platforms.cpp:692 CPlatform::Load (SIMDATA 0x1000efb0) `HashName(m_szClassName)`; Platforms.cpp:791 CAir::Load (0x1000f6a0) `*s->m_szNodeName`, `*(long*)s->m_szLinkName`; Platforms.cpp:102/122 CPlatform::GetEquipment/GetSensor (0x1000d830/0x1000d8d0) `strncmp(e->m_szNodeName, ...)`; Sides.cpp:91 GetCountryDefSide (0x10004eb0) `HashCountryName(country)`; UnitsRoster.cpp:285/368 FindClassRosterByName/FindCountryByName (0x10011eb0/0x10012420) `HashName(name)`; UnitNames.cpp:85 sNameInfo ctor (0x1000baa0) `m_nClassHash = m_szName ? HashName(cls) : 0` (tests the wrong pointer)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-06)
- Kind: crash
- Confidence: E
- What: every Load stores `StrDup(GetPrivateProfileStringPtr(sec, key, 0))`, i.e. 0 for a missing key, and these functions hash/compare/dereference the result without a test. GetCountryDefSide is called for RndUnits with `unit->m_szOrigin` (no default) from CMission::UpdateSides every in-game day.
- Trigger/effect: a platform cfg without ClassName, an .sns sensor of an aircraft without NodeName/LinkName, an .eqp entry without NodeName (CTD when the 3D model is equipped), a [RndUnit] without Origin (CTD at mission start and at each midnight), a [DestroyedUnit n] without Class/Country (CTD while a career save loads: LoadDestroyedNames -> FindUnitRoster -> HashName(0) / sNameInfo).
- Fix idea: null-safe HashName/strcmp helpers (treat 0 as "" or as no match); skip such entries at load with a log line.

<a id="mis-07"></a>
#### MIS-07: Missing name keys in mission files: null strcmp in name lookups and kill handlers

- Where: SimData/Mission.cpp:518-540 FIND_BY_NAME (FindTriggerByName 0x10007b80, FindObjectiveByName 0x10007c10, FindMapZoneByName 0x100079d0, FindEventByName 0x10007ca0 ...), Mission.cpp:469 FindGroupByName (0x100077e0); SimData/Units.cpp:448 CUnitGroup::UpdateUnitsReferences (0x100185d0) `strcmp(u->m_pszName, m_pszLeaderName)`; Mission/MisEvTrigObj.cpp:74/85/342 CheckNameTrigger/CheckGroupTrigger/UpdateNamedObjective (SH3 0x4b5580/0x4b55e0/0x4b5900)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-07)
- Kind: crash
- Confidence: E
- What: the lookups test the searched name but compare it with `vec[i]->m_szName`, which is 0 for an object loaded without TrigName/ObjName/EventName/Name/GroupName; UpdateUnitsReferences compares with a missing CommandUnitName (0); the kill handlers `strcmp(ev->m_pszGroup, (char*)trig->m_nArg)` with a Trigger/Objective that has no ClassName/UnitName.
- Trigger/effect: a hand-edited or editor-damaged .mis: CTD at load (Deserialize -> UpdateUnitsReferences), at the first logic step (UpdateEventTriggers -> FindTriggerByName), or at the first kill.
- Fix idea: skip entries whose name is 0 in the lookups and handlers (or give them "" at load).

<a id="mis-08"></a>
#### MIS-08: Groups without a leader are dereferenced in many places (load, quick mission, save)

- Where: SimData/SimData.cpp:92 FilterByDate (SIMDATA 0x10013a20, via CMission::FilterMissionByDates 0x10008280, called by gameinfo.cpp:2036/2047 and MissionGenerator.cpp:275); MissionEngine/MissionEngine.cpp:502-504 DoInitialEvolve (MISSIONENGINE 0x10001db0); Mission/MissionGenerator.cpp:805/827 PickTargetGroup (SH3 0x4bdc30); SimData/Units.cpp:387 CUnitGroup::Save (0x10018390); SimData/Mission.cpp:1332 SaveLayer case 4 (0x1000b000); Mission/MisNet.cpp:862/864 CMisUnitsConfig::InstantSave (SH3 0x4c78e0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-08)
- Kind: crash
- Confidence: E for the code; H for the run-time source
- What: m_pLeader is 0 when CommandUnitName matches none of the group's units (UpdateUnitsReferences), and at run time after CMisUnitsConfig::RemoveUnitFromGroup (MisUnits.cpp:328, SH3 0x4ba340) removes the leader from a non-empty group (it also frees m_pszLeaderName through the m_pWaypoints alias). Only SpawnUnits/UpdateUnits/ReleaseDistantUnits/ReportContacts/UpdateAirStrikes test for it. No code in sh3.exe elects a new leader except the virtual SetGroupLeader (slot 9), whose callers (if any) are outside sh3.exe.
- Trigger/effect: (data) a campaign layer group with a wrong CommandUnitName: CTD when a career patrol or quick mission is built (FilterMissionByDates) or the mission starts (DoInitialEvolve). (run time, H) a convoy whose leader was sunk/removed/detached and not replaced: saving the game reads `group->m_pLeader->m_dReportTime` (InstantSave) = CTD on save.
- Fix idea: in UpdateUnitsReferences and RemoveUnitFromGroup fall back to m_units[0] as leader (SetLeader); null tests in the listed functions.

<a id="mis-09"></a>
#### MIS-09: Destroyed-names list keeps a null roster and dereferences it when saving

- Where: SimData/Mission.cpp:1226 CMission::SaveDestroyedNames (SIMDATA 0x1000ac90) `info->m_pRoster->m_pCountry->m_szName`; filled by Mission.cpp:100 LoadDestroyedNames (0x100064c0) and Mission/MisUnits.cpp:558 CMisUnitsConfig::RegisterKill (SH3 0x4baf60); also SimData/UnitNames.cpp:305 FillFromMissionWithOrdnance (0x1000ccf0) `roster->m_szClassName`
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-09)
- Kind: crash
- Confidence: E (code); H for reachability of the save path (CMission::Save is reached through Serialize/SerializeLayer; no sh3.exe caller of CMission::Save was found, so in the game it matters for the mission editor and any tool/plugin that serialises the mission)
- What: `FindUnitRoster(country, cls)` may return 0 (class/country not in the roster, e.g. a sunk unit whose class a mod removed, or a unit type that has no roster entry); AddUnit stores the 0 and the save path dereferences it.
- Trigger/effect: serialising a mission that contains such a destroyed name: CTD. FillFromMissionWithOrdnance: CTD for an ordnance unit whose class is not in the roster.
- Fix idea: write Country from the stored class/country strings instead of the roster; skip null rosters.

<a id="mis-10"></a>
#### MIS-10: Mission event "remove group" loop: use-after-free or endless loop

- Where: Mission/MisEvTrigObj.cpp:169-171, CMisUnitsConfig::DoUnitEntryEvent (SH3 0x4b5bb0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-10)
- Kind: crash | hang
- Confidence: H (which of the two happens depends on what the object destruction does synchronously)
- What: `while (group->m_units.m_size) mgr->m_pRemover->RemoveUnit(group->m_units.m_data[0]);` calls vtable slot 11 = CMisUnitsConfig::ResetUnitObject (MisUnits.cpp:370), which does not remove the unit from the group. The loop only ends if destroying the 3D object synchronously runs ~CUnitInstance -> OnUnitRemoved -> RemoveUnitFromGroup; the last such call DeleteGroup()s the group, and the loop condition then reads the freed group. If a member has no 3D object (m_pObject == 0, e.g. its model failed to load) or the destruction is deferred, nothing changes and the loop never ends. The persistence test uses only the leader's m_bPersistent.
- Trigger/effect: an Event of type 2 (UpdInst) with Cmd bit 2 (remove) on a group that is in 3D: either reads freed memory (crash with an unlucky heap) or freezes the game.
- Fix idea: iterate over a copy of the unit list (or index from the end) and stop when the group pointer is no longer in m_groups; delete units without 3D directly.

<a id="mis-11"></a>
#### MIS-11: Waypoint loop to itself (or a loop of coincident waypoints) hangs the mission engine

- Where: MissionEngine/MissionEngine.cpp:211-295 EvolveUnit (MISSIONENGINE 0x10001460) and :303-346 EvolveRandomGroupInstance (0x10001810)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-11)
- Kind: hang
- Confidence: E (code); trigger is data
- What: `while (dt > 0.0 && speed != 0.0f)`: reaching a waypoint subtracts `time = dist / speed`; with dist == 0 the time is 0, dt is unchanged and the next waypoint is `m_nJumpTo` (Loop, LoopProbability). A waypoint with `Loop=<its own index>` (or a Loop cycle whose waypoints are all at the same point) and a non-zero Speed therefore spins forever. A negative Speed has the same effect (time < 0 makes dt grow) on a looping route.
- Trigger/effect: the game freezes on the first Evolve (mission start or any 91 s logic step) for such a mission file.
- Fix idea: cap the number of waypoint transitions per call (e.g. 2 * waypoint count) and/or ignore Loop when the target waypoint is within 1 m.

<a id="mis-12"></a>
#### MIS-12: Negative NextWP from a file indexes before the waypoint array

- Where: SimData/MissionObjects.cpp:1346 CWaypointList::Load (SIMDATA 0x10004360); used at MissionEngine/MissionEngine.cpp:213/225 and :305/312; Mission/MissionGenerator.cpp:852/885 (SH3 0x4bdc30)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-12)
- Kind: crash
- Confidence: E
- What: `m_nCurWaypoint = GetPrivateProfileInt(sec, "NextWP", 0)` without a bound; the engine only tests `m_nCurWaypoint >= size`, so a negative value reads `m_waypoints[-1]`. (Values >= size are handled: the unit sails on its heading.)
- Trigger/effect: a damaged/hand-edited save or mission with `NextWP=-1`: wild CWaypoint* dereferenced at the first Evolve -> CTD.
- Fix idea: clamp NextWP to [0, size] at load.

<a id="mis-13"></a>
#### MIS-13: Cargo texture key "K" indexes the cargo list with CargoExt = -1

- Where: Mission/MisUnitsConfig.cpp:144-148, CMisUnitsConfig::GetUnitTexture (SH3 0x4b9260; signed `cmp edi,[eax+0x38]; jge` at 0x4b95c7 verified)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-13)
- Kind: crash | wrong behaviour
- Confidence: H (needs a merchant model with a `cfg#K...` node and CargoExt < 0, which is the default of CUnit/CRandomUnit)
- What: `int flotilla = unit->m_n64; if (flotilla < sd->m_nFlotillas) { f = sd->m_ppFlotillas[flotilla]; ... f->m_nIndex ... f->m_pszTexture }`. The view names are misleading: m_n64 is CargoExt and the list is CSimData::m_cargo (CEquipment entries of Data\Sea\CargoDef.cfg). Only the upper bound is tested; CargoExt defaults to -1 (Units.cpp:24, RandomUnits.cpp:22).
- Trigger/effect: a merchant (types 100..104) with a cargo node and no CargoExt: reads the 4 bytes before the cargo array (heap header) as a CEquipment* -> CTD or a garbage texture name when the unit spawns.
- Fix idea: `if (flotilla >= 0 && flotilla < count)`.

<a id="mis-14"></a>
#### MIS-14: Side values outside 0..2 write past 3-element arrays

- Where: Mission/MisUnitsDestroyed.cpp:14/62, CDestroyedUnits::Add (SH3 0x4c8200 / 0x4c83b0) `m_nTonnage[category]`, `m_nUnits[category]` with category = unit->m_nSide (MisUnits.cpp:572/578); Mission/MisFight.cpp (UpdateAirStrikes, SH3 0x4bf4d0) `nearestSub[u->m_nSide]`, `sideCount[u->m_nSide]`, `sideShare[base->m_nSide]`
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-14)
- Kind: corruption (memory)
- Confidence: E (code); H (needs a Side value other than 0/1/2 in mission/DefSide data)
- What: Side is read from mission files (`Side=`) and Data\Roster\DefSide.cfg without a range check; CDestroyedUnits is 0x20 bytes with m_nUnits[3] last, so side 3 increments the next object's vftable pointer (m_destroyed is followed by m_playerDestroyed[0] in CMisUnitsConfig); the air-strike arrays are on the stack.
- Trigger/effect: killing a unit with side >= 3 (or < 0): later virtual call through a corrupted vptr = CTD; air sessions with such a base/target corrupt the stack.
- Fix idea: clamp side to 0..2 where it is used as an index (or at load).

<a id="mis-15"></a>
#### MIS-15: Air bases whose platform is missing crash the air-strike logic and the quick-mission generator

- Where: Mission/MisFight.cpp (UpdateAirStrikes, SH3 0x4bf4d0) `((CLand*)plat)->GetAirGroup(...)`; MisFight.cpp CreateAirStrike (SH3 0x4bee70); Mission/MissionGenerator.cpp:814-817 PickTargetGroup (SH3 0x4bdc30)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-15)
- Kind: crash
- Confidence: E
- What: `CPlatform* plat = FindPlatform(base);` is used without a test (GetAirGroup reads plat->m_airGroups).
- Trigger/effect: a type 406 / carrier unit (types 8, 9) whose class is missing from the platform library: CTD at the next air session (every 10 logic steps by default) or during quick-mission generation.
- Fix idea: `if (!plat) continue;`.

<a id="mis-16"></a>
#### MIS-16: Quick-mission generator: unchecked roster/country lookups

- Where: Mission/MissionGenerator.cpp:541-543/550 AddPlayerSubs (SH3 0x4bd4c0); :430-431/451-452 AddEscorts (SH3 0x4bcd60); :184-190 IsDefAvailable (SH3 0x4bc730)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-16)
- Kind: crash
- Confidence: E
- What: `roster = FindUnitRoster(m_szCountry, m_szSubClass); ... roster->m_pCountry->m_szName` (AddPlayerSubs); `GetNextAvailableName(FindUnitRoster(unit), date)` dereferences a null roster (AddEscorts, UsedNames.cpp:257); IsDefAvailable dereferences `FindUnitRoster(...)` and `FindCountryByName(...)` results.
- Trigger/effect: a saved quick-mission setup naming a boat class the current mod lacks, or a campaign RND/LND unit whose class/country is not in the roster: CTD when "Quick mission" is generated.
- Fix idea: null tests, fail Generate() cleanly (it already returns false when no target is found).

<a id="mis-17"></a>
#### MIS-17: Quick-mission generation never loads the scripted campaign layer (file name typo)

- Where: Mission/MissionGenerator.cpp:13, s_aszCampaignLayers (used by CMissionGenerator::Generate, SH3 0x4be820)
- Origin: original (sh3.exe.vanilla contains the literal "Campaign_SRC"; the file and the career loader, gameinfo.cpp:2030/2042, use "Campaign_SCR.mis")
- Category: B
- Behaviour review: visible, gets a switch (confirmed (multiplayer only)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-17)
- Kind: wrong behaviour
- Confidence: E
- What: `"/Campaign_SRC.mis"`; CIniFile of a missing file is just empty, so nothing is reported.
- Trigger/effect: the groups of Campaign_SCR.mis (scripted convoys, task forces) are never candidates for random quick missions. Fixing it changes which targets can be generated.
- Fix idea: "/Campaign_SCR.mis" (switchable).

<a id="mis-18"></a>
#### MIS-18: Mission time triggers on a later day fire at once, past ones never

- Where: Mission/MisEvTrigObj.cpp:105, CMisUnitsConfig::CheckTimeTrigger (SH3 0x4b5a30; `cmp eax,edi; jg` at 0x4b5acf verified)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed (vanilla missions unaffected)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-18)
- Kind: wrong behaviour
- Confidence: E
- What: `if (trig->m_nDate > date || trig->m_nDate == date && time >= trig->m_nTime) trig->m_bTriggered = true;` the date test is inverted (should be `date > trig->m_nDate`).
- Trigger/effect: a [Trigger] of Type 1 (Time) whose target time falls on a later calendar day than the current game date fires at the first 91 s logic step after mission start (e.g. "reinforcements after 2 days" arrive immediately); a time trigger whose day has already passed without it firing never fires. Same-day triggers work.
- Fix idea: `if (date > trig->m_nDate || date == trig->m_nDate && time >= trig->m_nTime)` (gameplay change, switchable).

<a id="mis-19"></a>
#### MIS-19: Tonnage objective saves its target as the current tonnage

- Where: SimData/MissionObjects.cpp:229-230, CObjTonnage::Save (SIMDATA 0x10001610) (the "(sic)" comment is ours); also CTrigTonnage copy ctor MissionObjects.cpp:972 (0x10003160)
- Origin: original
- Category: B
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-19)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-19)
- Kind: corruption (data) | wrong behaviour
- Confidence: E for the code; H for the effect in game (no sh3.exe caller of CMission::Save/Serialize other than the quick-mission generator was found; the generator writes fresh objectives, where m_nCurTonnage is 0 and nothing is written)
- What: `if (m_nCurTonnage) SetPrivateProfileInt(sec, "CurrentTonnage", m_nTonnage, 0);` writes the required tonnage instead of the progress; the trigger copy constructor sets `m_nCurTonnage = o->m_nTonnage` likewise.
- Trigger/effect: a mission serialised after partial progress (editor, tool, any future save path) reloads with CurrentTonnage = target: the next qualifying kill completes the objective.
- Fix idea: write m_nCurTonnage; copy m_nCurTonnage.

<a id="mis-20"></a>
#### MIS-20: Unresolvable trigger names make an event's trigger list grow every logic step

- Where: Mission/MisEvTrigObj.cpp:259-265, CMisUnitsConfig::UpdateEventTriggers (SH3 0x4b5f50); SimData/MissionObjects.cpp:1436-1441 CEvent::Load (SIMDATA 0x100048d0)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-20)
- Kind: leak
- Confidence: E
- What: the names are re-resolved whenever `m_triggerNames.size != m_triggers.size`, appending every found trigger again; with one misspelled/missing name the sizes never match, so each 91 s step pushes all found triggers once more (and runs FindTriggerByName over the whole list). TriggersNo is unbounded; missing Trigger<n> keys push null names. (Also: an event whose only trigger name is wrong fires as soon as its other triggers are set, and one with no resolvable trigger fires at once.)
- Trigger/effect: slow memory/CPU growth over a long patrol; with a huge TriggersNo a long load loop and a huge allocation.
- Fix idea: resolve once (clear m_triggers before re-resolving, or mark resolved); cap TriggersNo.

<a id="mis-21"></a>
#### MIS-21: Radio message file: last line read twice; endless loop on a read error

- Where: Mission/CampaignRadioMessages.cpp:229-230, CRadioMessageList::Load (SH3 0x4c8940)
- Origin: original
- Category: B (the duplicate is visible)
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-21)
- Kind: wrong behaviour | hang
- Confidence: E (duplicate); H (hang needs a read error)
- What: `while (!(fp->_flag & _IOEOF)) { fgets(g_szRadioLine, 0xffff, fp); ...` the fgets return value is ignored: after the last line (with a trailing newline) the next fgets fails, sets EOF and leaves the previous line in the buffer, which is parsed and inserted again. A read error sets _IOERR, not _IOEOF, so the loop never ends.
- Trigger/effect: the last campaign radio message of messages_en.txt/messages_de.txt is in the list twice (shown twice when due); a file on a failing medium hangs mission start.
- Fix idea: `while (fgets(...))`.

<a id="mis-22"></a>
#### MIS-22: CMisUnitsConfig::Reset deletes the radio list without clearing the pointer

- Where: Mission/MisUnits.cpp:128-129, CMisUnitsConfig::Reset (SH3 0x4b9a70); also called by ~CMisUnitsConfig (MisUnits.cpp:479)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-22)
- Kind: corruption (memory) / crash
- Confidence: H (needs two Resets without an Init in between)
- What: `if (m_pRadio) delete m_pRadio;` with no `m_pRadio = 0`. Init (MisUnits.cpp:536) replaces it, but if a mission load stops between Reset and Init (game/scene.cpp:664-679, or a future early return) the destructor's Reset deletes it again; ApplyLogicUpdate would use the dangling pointer.
- Trigger/effect: double free (heap corruption, CTD on exit or on the next load).
- Fix idea: null the pointer after delete.

<a id="mis-23"></a>
#### MIS-23: Failed quick-mission generation leaks the whole campaign and its network IDs

- Where: Mission/MissionGenerator.cpp:754-755, CMissionGenerator::Generate (SH3 0x4be820)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-23)
- Kind: leak
- Confidence: E
- What: `if (!target) { m_nMissionType = savedType; return false; }` returns without deleting `mission` (three campaign layers: thousands of units, groups, waypoints) or `engine`. Every CUnit/CUnitGroup/CTrigger/... registered an ID with SimData's ID manager (CMissObjID ctor, SimData.cpp:322; the manager is created with 0x8000 IDs, SimData.cpp:337) which is released only by ~CMissObjID.
- Trigger/effect: each unsuccessful "generate" (settings with no matching target in 186 days) leaks tens of MB and thousands of IDs; repeated attempts exhaust memory or the ID pool (then RegisterObject fails for later missions).
- Fix idea: delete engine and mission on the failure path.

<a id="mis-24"></a>
#### MIS-24: Directory scans: uninitialised _finddata_t on a missing folder; find handles never closed

- Where: SimData/Platforms.cpp:839-904 CPlatformsLibrary::LoadPlatforms (SIMDATA 0x1000f830); SimData/UnitsRoster.cpp:612-636 CCountry::LoadRoster (0x10012ef0)
- Origin: original (the comment at Platforms.cpp:828 notes it)
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-24)
- Kind: crash | leak
- Confidence: E
- What: LoadPlatforms: `if (h == -1) _findclose(h);` then falls into the do/while with `fd` uninitialised (attrib/name are stack garbage, then strcat into 256-byte buffers) and `_findnext(-1)`. Both functions never `_findclose(h)` on the normal path.
- Trigger/effect: a missing Data\Air\ (Sea, Submarine, Land, Ordnance) folder, e.g. a stripped mod install: garbage path processing, possible stack overflow from the unterminated name; 5 + 5 x countries find handles leak at start-up.
- Fix idea: return after a failed _findfirst; _findclose at the end.

<a id="mis-25"></a>
#### MIS-25: Fixed-size path/name buffers filled with unbounded data strings

- Where: SimData/UnitsRoster.cpp:606-624 LoadRoster and :642-661 CCountry::Load (256-byte `strcpy/strcat` of the country folder and file names); SimData/Platforms.cpp:833-851 LoadPlatforms (256: dir + name + "\\" + name + ".cfg"), Platforms.cpp:717/734 (256: m_szFile + ".eqp/.sns"); Mission/PlatformsInfo.cpp:13-14 SPlatformInfo ctor (SH3 0x4b5200, 256: `%s_shp.tga`); SimData/UnitNames.cpp:244 GetUnitAvailableName (static 512: DisplayName + "#n")
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-25)
- Kind: crash (stack/static overflow)
- Confidence: H (needs folder names of ~115+ characters or a DisplayName of ~500+ characters)
- What: strcpy/strcat/sprintf without length checks on names that come from the file system or roster cfg values (a cfg line may be up to 0x2b0a characters).
- Trigger/effect: a mod with very long unit folder names or a corrupted DisplayName: stack overflow (CTD) at start-up or at the first random unit of that class.
- Fix idea: _snprintf with the buffer size, skip over-long names.

<a id="mis-26"></a>
#### MIS-26: Mission/ MP load messages dereference unresolved network IDs

- Where: Mission/MisNet.cpp:522 CUnitsReportTimeISMsg::OnReceive (SH3 0x4c5ae0), :540 CEventsStateISMsg::OnReceive (0x4c5b50), :549 C3DUnitsDataMsg::OnReceive (0x4c5b80), :445/487 CMissLogicSaveMsg::OnReceive/OnSend (0x4c57e0/0x4c5970); :962 HandleMessage case 0x74 (0x4c7530)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-26)
- Kind: crash
- Confidence: H (depends on whether an instant-save stream can reference an object that no longer exists / was not recreated)
- What: `FindSimObject(id)` / `FindObject(id)` results are used without the null test the other HandleMessage cases have. Case 0x74 (detach from group) passes `unit->m_pGroup` without testing it; RemoveUnitFromGroup then dereferences the null group (`group->m_pLeader`).
- Trigger/effect: loading a save whose instant-save messages name a unit/event/instance that the reloaded mission does not have (e.g. a random-group instance already turned into a group, data changed by a mod): CTD while loading. In multiplayer a duplicated/late detach message for a unit already detached: CTD on the client.
- Fix idea: null tests.

<a id="mis-27"></a>
#### MIS-27: Localized menu string used as a printf format

- Where: Mission/UnitUtils.cpp:358, ShowGameMessage (SH3 0x4b8490)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-27)
- Kind: crash
- Confidence: E (code); trigger is localisation data
- What: `sprintf(text, GetMenuString(id));` the string from the menu text file is the format; a '%' in a translation (e.g. "100%") reads non-existent arguments; there is no length bound for the 512-byte buffer. GetMessageBox() (s_pSH3Commands may be 0) is dereferenced unchecked.
- Trigger/effect: a translation/mod text with "%s"/"%n" or > 511 characters: CTD when the message is shown.
- Fix idea: `_snprintf(text, sizeof text - 1, "%s", GetMenuString(id))`.

<a id="mis-28"></a>
#### MIS-28: Mission engine skips the object after one it deleted (and the initial fast-forward of the next group)

- Where: MissionEngine/MissionEngine.cpp:475-480 EvolveObjects (MISSIONENGINE 0x10001cf0), :422-423 EvolveRandomGroup instance loop (0x10001a90), :491-531 DoInitialEvolve (0x10001db0)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-28)
- Kind: wrong behaviour
- Confidence: E
- What: `for (i = 0; i < size; i++) EvolveUnit(m_units[i], dt);` EvolveUnit/EvolveGroup/EvolveRandomGroup(Instance) may DeleteUnit/DeleteGroup/DeleteRandomGroup/DeleteRandomInst the current element (exit date, last waypoint), which erases it from the vector; `i++` then skips the element that moved into slot i.
- Trigger/effect: the next unit/group/instance does not move during that 91 s step; in DoInitialEvolve the next unit/group is neither randomised (UpdateRandomWaypoints, RandomizeWithDistance) nor fast-forwarded from its entry date, so it starts at its unmoved editor position.
- Fix idea: re-test the slot after a deletion (have the evolve functions return "deleted").

<a id="mis-29"></a>
#### MIS-29: Invalid dates make the date helpers use an uninitialised FILETIME

- Where: SimData/SimData.cpp:229-278 AddMinutesToDateAndTime / MinutesBetweenDates / SubstractMinutesFromDateAndTime (SIMDATA 0x10013d80/0x10013e90/0x10014000); MissionEngine/MissionEngine.cpp:126 AdvanceTime (0x10001240)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-29)
- Kind: wrong behaviour (garbage values)
- Confidence: E (code); trigger is data
- What: SystemTimeToFileTime's result is not tested; for an invalid SYSTEMTIME (month 0/13, day 0/32, year < 1601, e.g. `Month=0` or `GameEntryDate=0` in a mission) it fails and leaves `ft` uninitialised, and the stack garbage is turned back into a date.
- Trigger/effect: random entry/exit dates, spawn schedules and clock values for such data (units appearing/disappearing at random, random-group spawn counts from garbage minutes).
- Fix idea: test the return value and keep the input date (or clamp the fields) on failure.

<a id="mis-30"></a>
#### MIS-30: CRandomUnitGroup / CUnitNamesMap name bookkeeping matches by hash only

- Where: SimData/UnitNames.cpp:211-221 CUnitNamesMap::RemoveUnit (SIMDATA 0x1000c7d0), :201-208 IsUnitInList (0x1000c780)
- Origin: original
- Category: B
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-30)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-30)
- Kind: wrong behaviour
- Confidence: E
- What: `m_pMap->find(HashName(name))` takes the first entry with that 33-multiplier hash and deletes it without comparing the string (the list version RemoveUnit does compare). Duplicate names ("NULL", identical names from two layers) and hash collisions remove the wrong entry.
- Trigger/effect: a name of a still-present unit becomes "free" again and can be given to a newly generated unit (duplicate ship names in a patrol).
- Fix idea: walk equal_range(hash) and compare the string.

<a id="mis-31"></a>
#### MIS-31: Radio message queue skips the entry after an erased one

- Where: Mission/CampaignRadioMessages.cpp:420-441, CRadioMessageList::Update (SH3 0x4c8e10)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed (very minor)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-31)
- Kind: wrong behaviour
- Confidence: E
- What: `m_played.erase(i)` inside `for (i = 0; i < m_played.m_size; i++)` without `i--`.
- Trigger/effect: with radio reports turned off and several queued repeat messages, the one after an expired/played message waits one more logic step (91 s game time).
- Fix idea: decrement i after erase.

<a id="mis-32"></a>
#### MIS-32: Air strike crew modifier indexed by an unbounded crew rating

- Where: Mission/MisFight.cpp (UpdateAirStrikes, SH3 0x4bf4d0) `(&g_AirStrike.m_fPoorAirbase)[base->m_nCrewRating]`
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-32)
- Kind: wrong behaviour (out-of-bounds read)
- Confidence: E (code); trigger is data
- What: the 5 modifiers Poor..Elite are indexed by CrewRating from the mission file (no clamp; Units.cpp:206).
- Trigger/effect: CrewRating outside 0..4 on an air base reads the following globals (Night modifier, probabilities) or memory before the struct as the modifier: wildly wrong strike odds/sizes (including huge plane counts, limited only by the squadron size).
- Fix idea: clamp to 0..4.

<a id="mis-33"></a>
#### MIS-33: Air strike placement divides by the base-target distance

- Where: Mission/MisFight.cpp (CreateAirStrike, SH3 0x4bee70) `offX = offX / dist * 41000.0`
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-33)
- Kind: wrong behaviour (NaN)
- Confidence: H (needs an enemy base exactly at the target position, or a client receiving equal from/to)
- What: no test for dist == 0.
- Trigger/effect: aircraft spawned at NaN coordinates (NaN spreads into the contacts and render code).
- Fix idea: use a default direction when dist < 1 m.

<a id="mis-34"></a>
#### MIS-34: FindContactInSector reads the own contact before the null tests

- Where: Mission/SM_Mission.cpp:62-64, FindContactInSector (SH3 0x4c9c60) called by the state-machine action "IsContactTarget" (0x4c9e90)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-34)
- Kind: crash
- Confidence: H (needs an AI script running IsContactTarget while g_pOwnContact is 0)
- What: `int enemy = own->m_side == 1 ? ...` with `own = g_pOwnContact` before `if (!g_pContactsMgr) return false;`; nothing tests own.
- Trigger/effect: a unit's state machine evaluating IsContactTarget before the player's own contact exists (mission start, museum/editor-like scenes): null read = CTD.
- Fix idea: `if (!own) return false;` first.

<a id="mis-35"></a>
#### MIS-35: Log book load/save show a modal MessageBox per unknown entry

- Where: Mission/Logging.cpp:90 CLogbook::Load (SH3 0x4b7a80), :128 CLogbook::Save (0x4b7ca0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-35)
- Kind: hang (apparent)
- Confidence: H
- What: `MessageBox(0, "Don't know how to load this log entry!!", ...)` once per bad entry, from the full-screen D3D game.
- Trigger/effect: a damaged .clg/.rms/.rmr/.crp file with unknown Type values: a hidden modal box per entry behind the full-screen window; the game appears frozen.
- Fix idea: log and skip.

<a id="mis-36"></a>
#### MIS-36: Latent: side-change dates record the end date twice, never the start date

- Where: SimData/Sides.cpp:166-172, CDefaultSideList::Load (SIMDATA 0x10005130)
- Origin: original (the "(sic)" comment is ours)
- Category: A (no effect today)
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-36)
- Kind: wrong behaviour (latent)
- Confidence: E
- What: the second block tests the start date but pushes `e->m_nEndDate`. SideChangedDate is consulted only by UpdateSides(date, false); all callers (MissionEngine.cpp:562/577) pass force = true, so it has no effect in 1.4b.
- Trigger/effect: none now; any future non-forced UpdateSides would miss every side change that starts on a date which is not also some entry's end date.
- Fix idea: push m_nStartDate.

<a id="mis-37"></a>
#### MIS-37: Editor-side SimData copies and saves (not used by sh3.exe in normal play)

- Where: SimData/Mission.cpp:732 CMission::CMission(CMission*) (SIMDATA 0x10008730); MissionObjects.cpp:1398-1410 CEvent::CEvent(CEvent*) (0x100046a0); MissionObjects.cpp:920 CTrigObjective(CTrigObjective*) (0x10002fb0); Platforms.cpp:206-215 CSea::Save / CLand::Save (0x1000dc50); MissionObjects.cpp:763-781 CWaypointList::DeleteWaypoint (0x10002ab0), :1361 AddWaypoint (0x10004490)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-37)
- Kind: corruption (memory) | leak | wrong behaviour
- Confidence: E (code); reachability: exported for the mission editor, no sh3.exe caller found
- What: the CMission copy constructor does not call Clear(): m_n08 (MissionDataType) stays uninitialised and m_editorParams is not copied; an objective/trigger/event of an unlisted type id pushes a null pointer. CEvent's copy writes `m_triggers[j] = ...` into the empty vector without push_back (overflows the 64-slot buffer for > 64, size stays 0). CTrigObjective's copy drops m_nObjState (uninitialised). CSea/CLand::Save loop over m_loadouts.size() but index m_airGroups (out of bounds when there are more loadouts than air groups). DeleteWaypoint erases without deleting the CWaypoint (leak) and leaves m_nCurWaypoint possibly past the end; AddWaypoint does not reject a negative index (insert(-1) memmoves before the buffer).
- Trigger/effect: crashes/garbage in the mission editor or any tool that uses these exports; CSimData::Serialize (platform save) can write garbage or crash.
- Fix idea: initialise/copy all members, push_back in CEvent's copy, loop over m_airGroups.size(), delete the erased waypoint and clamp m_nCurWaypoint.

<a id="mis-38"></a>
#### MIS-38: Quick-mission generator: availability test uses strict dates for named classes

- Where: Mission/MissionGenerator.cpp:185, CMissionGenerator::IsDefAvailable (SH3 0x4bc730)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed (multiplayer only, edge case)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-38)
- Kind: wrong behaviour
- Confidence: E
- What: `if (r->m_nFrom < year && r->m_nTo > year)` for RndUnits with a Class, `<=`/`>=` for type-only RndUnits (the parameter named `year` is the yyyymmdd date).
- Trigger/effect: a random group whose escort class enters or leaves service exactly on the generated date is not offered (one-day edge only).
- Fix idea: use inclusive bounds in both branches.

<a id="mis-39"></a>
#### MIS-39: Graph loader: the state index of TAG_STATENAME is not bounds-checked

- Where: StateMachine/StateMachine.cpp:724-731, SME::CStateMachineClass::Load (STATEMACHINE 0x10002030)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-39)
- Kind: crash
- Confidence: E
- What: `s->Read(&n, 4); s->ReadString(name, 260); m_states[n]->SetName(name);` has no check on `n`.
  Every other indexed setter checks the range (SetInitialState, AddTransition, SetStateData), but this one
  does not. If `n` is out of range, or the chunk comes before TAG_STATES (the vector is empty and
  `begin()` is NULL), the code reads a garbage `CState*` and makes a virtual call (SetName, slot 2)
  through it. If the file is truncated, `Read` returns 0 and leaves `n` uninitialised.
- Trigger/effect: a malformed, truncated or hand-edited graph file (mods), loaded at graph-file load.
  The result is a CTD inside StateMachine.dll.
- Fix idea: `if (n >= 0 && n < (int)m_states.size()) m_states[n]->SetName(name);`. Also test every
  `Read(&x,4)` for a result of 4 and stop parsing on a short read.

<a id="mis-40"></a>
#### MIS-40: AddAction does not check for a negative state or transition (OOB read, then a heap write through a garbage pointer)

- Where: StateMachine/StateMachine.cpp:1040-1057, SME::CStateMachineClass::AddAction (STATEMACHINE 0x10004250); also SetTransitionTarget :667 (0x10001fb0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-40)
- Kind: crash / corruption (memory)
- Confidence: E
- What: `if (state >= (int)m_states.size()) return false;` has no `state < 0` test, and
  `if (transition >= (int)s->m_transitions.size()) return false;` has no `transition < 0` test.
  A negative state reads `m_states[-k]`. A negative transition reads `s->m_transitions[-k]`, a pointer
  taken from heap memory in front of the vector buffer, and then `tr->m_actions.push_back(call)` writes a
  new element through that pointer. SetTransitionTarget has the same missing `transition < 0` test.
  AddTransition does check both bounds, so AddAction is the odd one out.
- Trigger/effect: a TAG_ACTION chunk (0x7e03767b) with a negative state or transition index (a corrupt
  or mod graph file). The result is a CTD, or silent heap corruption that crashes later somewhere else.
  SetTransitionTarget has no callers in the reconstructed source, so for that function this is latent.
- Fix idea: add `state < 0 ||` and `transition < 0 ||` to the guards.

<a id="mis-41"></a>
#### MIS-41: CMemInStream::ReadString writes one byte out of bounds at both ends

- Where: StateMachine/StateMachine.cpp:67-94, CMemInStream::ReadString (STATEMACHINE 0x10001060); callers in Load :708-745 (`char name[260], args[260]` on the stack)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-41)
- Kind: corruption (memory: stack) / crash
- Confidence: E
- What: the loop is `for (n = 0; n <= max; n++) dst[n] = *m_pCur...`, so a string of 261 or more
  characters stores `dst[260]`. The terminator then goes to `dst[n-1] = dst[260]` as well, one past
  `name[260]`/`args[260]`, and nothing inside the 260-byte buffer is a terminator. The unread rest of the
  string is then parsed as the next field or tag, which misaligns the stream. A second case: a string
  that starts exactly at end-of-data has `n == 0` and `m_pCur == end`, so `dst[n-1] = dst[-1] = 0`
  writes one byte in front of the buffer. A string cut off by end-of-data also loses its last character.
- Trigger/effect: a graph file with a name or argument string of 261 or more characters, or a file
  truncated right before a string. The stray byte lands on the neighbouring local (args/name/an int), and
  the unterminated `name` is then strlen'd, read past its end, by SetName/AddTransition. Results:
  garbage names, misparsed graphs, and possibly a CTD.
- Fix idea: loop `n < max - 1`, always terminate inside the buffer, and on overflow skip to the NUL.
  Return 0 / do nothing if `n == 0` at EOF.

<a id="mis-42"></a>
#### MIS-42: CArgsParser::Assign: no limit on 40 parameters (overwrites m_nParams, then wild writes) and a 256-byte static buffer filled by strcpy

- Where: StateMachine/StateMachine.cpp:538-575, SME::CArgsParser::Assign (STATEMACHINE 0x10001450)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-42)
- Kind: crash / corruption (memory)
- Confidence: E
- What: (a) `m_apParams[m_nParams++] = p;` has no `m_nParams < 40` test. The 41st word is written
  to `m_apParams[40]`, which is `m_nParams` itself (+0xA0, ENG_ASSERT_SIZE 0xA4). The count becomes a
  pointer value (about 0x10010dxx), and the next word is stored at `this + 4*that`, a wild write that
  normally gives an access violation. Forty-one words need only about 82 characters ("a,b,c,...").
  (b) `strcpy(s_argsBuffer, args)` copies into `static char s_argsBuffer[256]`. Argument strings from
  Load can reach 260 or more characters (MIS-41), and strcpy then overruns the .bss variables after it.
- Trigger/effect: any action or condition that parses its arguments with CArgsParser:
  StateMachineCtl's g_VarArgs (VarActions.cpp: Set/IsGlobal/LocalVar...), and sh3.exe's InteriorActions,
  SoundSM and AI actions. A graph whose argument string has more than 40 words separated by spaces or
  commas crashes the game the first time that transition is tried (CTD in StateMachine.dll).
- Fix idea: stop splitting at 40 (`if (m_nParams == 40) break;`), and use
  `strncpy(s_argsBuffer, args, 255); s_argsBuffer[255] = 0;`.

<a id="mis-43"></a>
#### MIS-43: Console "reload": the detached class's freed name is used as a map key

- Where: StateMachineCtl/StateMachineWrapper.cpp:369-375, CReloadCmd::Execute (STATEMACHINECTL 0x10004d90)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-43)
- Kind: crash (use after free)
- Confidence: E
- What: `name = found->m_pClass->GetName()` points into the class's heap name (CGraphElem::m_pName).
  Then `found->Remove(); delete found;` (~StateMachineClassInst -> m_pClass->DeleteMe() -> ~CGraphElem
  `delete[] m_pName`), and after that `handles.find(name)` / `handles.insert(...(name, handle))` build
  std::strings from the freed buffer. The Windows heap may already have overwritten the first bytes with
  its free-list links.
- Trigger/effect: the developer console command `reload <file.grf> <graph>...` (only if the GameConsole
  exists in retail). Usually the result is a garbled map key: harmless, because re-attachment compares
  the handle's own copied name. It can CTD if the freed block was decommitted. Related: handles that do
  not find a new class of the same name are never attached or freed, so those characters stay frozen
  (their `m_pState` keeps pointing into the deleted class).
- Fix idea: copy the name into a std::string before `delete found`, or use the handle's own name
  (`((CGraphElem*)handle)->GetName()`).

<a id="mis-44"></a>
#### MIS-44: PlayAnim: strcpy of the animation name into the wrapper's 64-byte m_szState (and into CQueuedAnim::m_szName[64])

- Where: StateMachineCtl/SMActionInst.cpp:144, SMActionInst::PlayAnim (STATEMACHINECTL 0x10002ee0); SMActionInst.cpp:39, CQueuedAnim::CQueuedAnim (0x10002cf0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-44)
- Kind: corruption (memory) / crash
- Confidence: E (path); H (needs a name of 64 or more characters in a graph)
- What: `strcpy(wrapper->m_szState, name);`. `name` is the PlayAnim/PlayAnimIntr argument string taken
  straight from the graph (up to about 259 characters). m_szState is `char[0x40]` at +0x90, and after it
  come m_nDebugLines (+0xD0), m_pDebugObj (+0xD8), **m_nDebugKey (+0xDC)**, m_bDebugDefault and the
  flags, and the object ends at 0xE4. A name of 77 or more characters puts text bytes into m_nDebugKey.
  StateMachineWrapper::Action then reads `sInput::Input->keys[m_nDebugKey]` (StateMachineWrapper.cpp:268)
  with an index of about 0x6x6x6x6x, an access violation. Names of 84 or more characters overrun the
  heap block. A queued animation does the same into `CQueuedAnim::m_szName[0x40]` (a heap overrun
  of the 0x54-byte node).
- Trigger/effect: a mod graph with a long animation name (or a whole argument string such as
  "anim, extra, words", because the full m_pArgs is passed as the name). The result is a CTD on the next
  frame of that character's wrapper, or heap corruption.
- Fix idea: `strncpy(..., 0x3F); [...][0x3F] = 0;` in both places.

<a id="mis-45"></a>
#### MIS-45: FakeActionCtl: a refused registration leaves a deleted action in the local map, and the next entry of the same name writes into it

- Where: StateMachineCtl/FakeActionCtl.cpp:164-179, FakeActionCtl::Action (STATEMACHINECTL 0x100021a0); SME::CAction::RegisterAction StateMachine.cpp:278-281 (0x10004680) deletes the refused action
- Origin: original (noted only in the source comment at FakeActionCtl.cpp:153-156, not in any doc)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-45)
- Kind: corruption (memory: write to freed heap)
- Confidence: E (path); H (reach: depends on data using FakeActionCtl)
- What: `action = new CFakeAction; actions[name] = action; ok = RegisterAction(name, action, 0);`.
  If the name is already registered, RegisterAction calls `action->DeleteMe()` and returns false, but the
  local map keeps the pointer. A later "Inputs" entry with the same InputName finds it, sets
  `ok = true`, and runs `new CFakeCond(..., &action->m_pConds)`. sAutoList::Link then writes `*list = this`
  and `pprev` into the freed CFakeAction.
- Trigger/effect: any FakeActionCtl whose Inputs list has two entries with one InputName (for example
  KeyDown and KeyUp for the same input), in a game where that name already exists. That is the case
  when a second object carries the same FakeActionCtl, or when the name equals a built-in condition
  such as "true" or "random". The result is heap corruption and later random CTDs.
- Fix idea: if RegisterAction fails, `actions.erase(name)` (or store NULL and skip entries whose action is NULL).

<a id="mis-46"></a>
#### MIS-46: A condition can insert a transition into the state vector that Process is iterating

- Where: StateMachine/StateMachine.cpp:858-878, SME::CStateMachineClass::Process (STATEMACHINE 0x10002d40); reached via SMActionInst::WaitForAnim -> PlayAnim -> AddTransition, SMActionInst.cpp:114 and :147-151 (0x10002ea0 / 0x10002ee0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-46)
- Kind: crash (use after free) / wrong behaviour
- Confidence: H
- What: Process loops `for (it = state->m_transitions.begin(); ...)`, sets `m_pNext` and calls the
  condition. The "WaitForAnim" condition, when nothing is playing and the queue is not empty, calls
  PlayAnim. PlayAnim inserts a WaitForAnim self-transition into the state `m_pNext` if that state's data
  is still 0 (`cls->AddTransition(state, state, "WaitForAnim", 0, 1, 10)`). When the transition being
  tried is a self-loop, m_pNext is the current state, and `m_transitions.insert` reallocates or shifts
  the vector under `it`. After the condition returns true, `(*it)->m_actions` is read through the stale
  iterator. A reallocated vector means freed memory. A shifted vector means the actions of a different
  transition run.
- Trigger/effect: a graph state with its own `WaitForAnim` self-loop, entered with queued animations,
  in which no PlayAnim has run yet (so its state data is 0). The animations would have been queued in
  an earlier state that was left through a transition with a key below 10. The result is a CTD or wrong
  crew actions. Not seen in stock data, but plausible in mod graphs.
- Fix idea: in Process, keep a copy of `CTransition *tr = *it` before calling the condition and use `tr`
  afterwards. Or let PlayAnim defer the AddTransition when called from within a condition.

<a id="mis-47"></a>
#### MIS-47: Instances keep a pointer to the class's handle cell, and ~CStateMachineClass frees it

- Where: StateMachine/StateMachine.cpp:820-826, SME::CStateMachineClass::~CStateMachineClass (STATEMACHINE 0x10002520); used by CStateMachine::Update :491-496 (0x100013c0), GetClass :462 (0x10001370)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-47)
- Kind: crash (use after free)
- Confidence: H
- What: CreateInstance hands every instance `m_ppHandle` (one `new CStateMachineClass*` cell). The class
  destructor does `delete m_ppHandle` without Detach. Any instance still alive (a StateMachineWrapper's
  `m_pMachine`, SMActionInst::m_pMachine) then has `m_ppClass` pointing at freed memory. The next
  Update/Reset/GetClass reads `*m_ppClass`. If that value is non-NULL, the code calls Process on a freed
  class, which walks freed states. Only the console reload detaches first.
- Trigger/effect: it depends on teardown order. A "StateMachineClass" instance (global list) deleted
  before the characters' wrappers stop running, for example a graph unloaded or reloaded at a mission or
  scene change while crew objects persist. This could not be settled from these modules: it needs the
  engine's global-list teardown order.
- Fix idea: in the dtor, `*m_ppHandle = NULL` and leave the cell to the instances (refcount it), or
  detach first. Instances then see a NULL class and stop updating.

<a id="mis-48"></a>
#### MIS-48: The SMActionInst gets the machine pointer only once; a graph loaded late leaves the character without animation

- Where: StateMachineCtl/StateMachineCtl.cpp:96-106, StateMachineCtl::Action (STATEMACHINECTL 0x10002510); StateMachineWrapper.cpp:250-264 / 287-306 (0x10004410 / 0x100044d0)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-48)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-48)
- Kind: wrong behaviour
- Confidence: E (code path); H (whether graphs are ever loaded after the characters)
- What: on its first frame StateMachineCtl calls `m_pWrapper->Load()` and then
  `m_pInst->Set(m_pObj, m_pWrapper->GetMachine())`. If the graph is not loaded yet, GetMachine() is NULL.
  The wrapper later retries Load and may succeed, but `Set` is never called again (OnChildChanged only
  calls Reset and Init). SMActionInst::PlayAnim returns false whenever `!m_pMachine`, so PlayAnim and
  PlayAnimIntr never play anything. In addition, after 4 failed attempts (4 frames, counting the call
  from StateMachineCtl) the wrapper gives up for good (`m_nRetries`, never restored by Reset).
- Trigger/effect: a character whose GraphName graph is loaded more than one frame after the character
  (or is not found within 4 frames). The crew member stands still with no scripted animations, and
  there is no error.
- Fix idea: in StateMachineCtl::Action, refresh `m_pInst->Set(m_pObj, m_pWrapper->GetMachine())` while
  the inst's machine is NULL. Optionally reset m_nRetries in Reset.

<a id="mis-49"></a>
#### MIS-49: SayNumber: strncpy of the prefix without a terminator, then writes after strlen into name[64]

- Where: StateMachineCtl/StateMachineCtl.cpp:49-68, ::SayNumber (STATEMACHINECTL 0x10002360); reached from SMActionInst::SayNumber (slot 18, 0x100031d0), called by sh3.exe Menu/SoundSM.cpp:300 (PlayNumber, prefix = the graph's 2nd argument)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-49)
- Kind: corruption (memory: stack)
- Confidence: E (path); H (needs a prefix of 59 or more characters)
- What: `strncpy(name, prefix, 0x40); len = strlen(name);`. A prefix of 64 or more characters leaves
  `name` unterminated, and strlen runs into `digits` and beyond. Then `name[len] = c; name[len+1] = 0;
  strcat(name, "_end")` writes past `name[64]` for any prefix of 59 or more characters (up to
  len+5 bytes).
- Trigger/effect: SoundSM's PlayNumber action with a long file prefix in a sound graph. The result is
  stack corruption in the speech path and a possible CTD.
- Fix idea: `strncpy(name, prefix, 0x40 - 6); name[0x40 - 6] = 0;` (room for a digit and "_end").

<a id="mis-50"></a>
#### MIS-50: Key codes from data index sInput::keys[256] without a bound

- Where: StateMachineCtl/FakeActionCtl.cpp:31-35, CFakeCond::IsActive (inlined in CFakeAction::Execute, STATEMACHINECTL 0x100010a0); StateMachineWrapper.cpp:268, StateMachineWrapper::Action (0x10004410)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-50)
- Kind: crash
- Confidence: H
- What: `sInput::Input->keys[m_nKey]` / `prevKeys[m_nKey]` (float[256] each, Kernel.h:1941-1942) are
  indexed with the "Key" / "ShowDebug" property ints straight from the object data, with no 0..255
  test. A large or negative value reads far outside sInput. MIS-44 can also feed m_nDebugKey with garbage.
- Trigger/effect: a mod .dat/.sim with a bad key code on a FakeActionCtl or StateMachineCtl. The read
  goes out of bounds every frame (a CTD if it leaves mapped memory). Values from 256 to about 511 only
  read the wrong data.
- Fix idea: `(unsigned)m_nKey < 256 ? ... : false`.

<a id="mis-51"></a>
#### MIS-51: AddStates: the state count from the file is unbounded (uncaught length_error or bad_alloc)

- Where: StateMachine/StateMachine.cpp:968-981, SME::CStateMachineClass::AddStates (STATEMACHINE 0x10003ca0); from Load TAG_STATES :732-737
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-51)
- Kind: crash
- Confidence: E (path); H (needs a bad file)
- What: `m_states.reserve(m_states.size() + count); for (...) new CState;` with `count` taken from the
  file. A huge count throws std::length_error (reserve beyond max_size) or bad_alloc (StateMachine.dll
  uses the static CRT new). No handler exists, so terminate() is called. A merely large count (millions)
  allocates hundreds of MB of empty states.
- Trigger/effect: a corrupt or truncated graph file (with an uninitialised `n` on a short read, see
  MIS-39). The game aborts while loading.
- Fix idea: reject `count` above a sane limit (for example 65536) and check the Read result.

<a id="mis-52"></a>
#### MIS-52: PlayAnimIntr: skipping a non-interruptible queue head breaks the list (use after free / double free, leak)

- Where: StateMachineCtl/SMActionInst.cpp:173-178, SMActionInst::PlayAnimIntr (STATEMACHINECTL 0x10003020)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-52)
- Kind: crash (use after free) / leak
- Confidence: H (latent: no current caller creates a non-interruptible entry)
- What: `while (m_pQueue) { if (head->m_bInterruptible) delete m_pQueue; else m_pQueue = m_pQueue->next; }`.
  Moving the head pointer does not update the new head's `pprev`, which still points to
  `&skipped->next` (sAutoList::Link/Remove, Kernel/Runtime.cpp:32-55). Deleting that entry unlinks it
  through `pprev`, so `m_pQueue` keeps pointing at the freed node. The loop then reads
  `m_bInterruptible` from freed memory and, if it still reads true, deletes the node again (a double
  free). Skipped entries are orphaned (leaked), and they are lost instead of kept.
- Trigger/effect: only with a queue [non-interruptible, interruptible...]. In this act every caller
  passes `interruptible = true` (PlayAnimAction, PlayAnimIntr, and WaitForAnim re-queuing true), and no
  other module calls slot 13, so this is latent today. It becomes live if a "non-interruptible PlayAnim"
  is ever added, for example in community patches.
- Fix idea: walk with a `sAutoList **pp = &m_pQueue` cursor: delete interruptible nodes and advance `pp`
  over the others.

<a id="mis-53"></a>
#### MIS-53: WaitUntilElapsed is registered as an action, uses wall-clock time and gets stuck when GetTickCount wraps

- Where: StateMachineCtl/AnimActions.cpp:211 (registration, 0x10003b00); SMActionInst.cpp:312-323, SMActionInst::WaitUntilElapsed (0x100033e0)
- Origin: original
- Category: B
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-53)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-53)
- Kind: wrong behaviour
- Confidence: E
- What: it is registered with EActionType 1 (an execution action), so its true/false result is ignored
  and it cannot gate a transition. Its only effect is to arm the timer in `m_fWaitStart`, and that one
  timer is shared by every use on the character. The time is `GetTickCount()*0.001f` (real time, not
  game time or compression), and when GetTickCount wraps after 49.7 days `now - m_fWaitStart` goes
  negative and the timer never re-arms. (mechanics/statemachine.md mentions the wall-clock and action
  points.)
- Trigger/effect: graphs that try `WaitUntilElapsed` as a delay get no delay. Registering it as a
  condition (type 0) would change crew timing, which is why this is B.
- Fix idea: also register it as condition type 0 under the same name (a separate map) and use game time.
  Low priority.

<a id="mis-54"></a>
#### MIS-54: CArgsParser::IsString calls strcmp on a NULL parameter

- Where: StateMachine/StateMachine.cpp:592-595, SME::CArgsParser::IsString (STATEMACHINE 0x10001520)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-54)
- Kind: crash
- Confidence: E (code); H (no caller found in the reconstructed sources: latent export)
- What: `return s ? !strcmp(GetStringParam(index), s) : false;`. GetStringParam returns NULL for an
  index outside 1..m_nParams (a missing argument), and strcmp dereferences it.
- Trigger/effect: any client that calls IsString on an optional argument. The result is a CTD.
- Fix idea: `char *p = GetStringParam(index); return s && p && !strcmp(p, s);`.

<a id="mis-55"></a>
#### MIS-55: After a CActionRegister scope ends, its names stay in the registry and block re-registration

- Where: StateMachine/StateMachine.cpp:629-644, SME::CActionRegister::~CActionRegister (STATEMACHINE 0x10001f00); RegisterAction :277-282 (0x10004680)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-55)
- Kind: wrong behaviour
- Confidence: H (needs a plugin to be unloaded and reloaded in one process)
- What: the scope destructor deletes its actions and sets the vector entries to NULL, but unlike
  UnRegisterAction/UnRegisterActions it does not call EraseActionName. If the same module registers
  again (a plugin DLL reloaded, so its static CActionRegister runs again), `names.find(name)` hits the
  stale entry, and RegisterAction deletes the new action and returns false. Every action of that plugin
  then stays unresolved (FindAction returns NULL, so conditions are false and actions are skipped).
- Trigger/effect: only if the engine FreeLibrary's and reloads .act/.dll plugins during one run
  (StateMachineCtl.act, InteriorActions, SoundSM...). I could not confirm that it does. If it does, crew
  animation and interior effects stop working with no message.
- Fix idea: in ~CActionRegister, call EraseActionName(names, it->first->m_nID) before DeleteMe, as
  UnRegisterActions does.

<a id="mis-56"></a>
#### MIS-56: At DLL unload, CActionsCleanup calls DeleteMe on actions whose code may already be unloaded

- Where: StateMachine/StateMachine.cpp:617-626, SME::CActionsCleanup::~CActionsCleanup (STATEMACHINE 0x10001eb0)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-56)
- Kind: crash (at exit)
- Confidence: H
- What: every entry that is still registered is deleted through its vtable. Actions registered with
  RegisterManual (FakeActionCtl's CFakeAction, CameraBehavior's CFollowPathMonitor actions) live in
  plugin modules that depend on StateMachine.dll, so those modules are unloaded first. If the owning
  controller was never destroyed (objects leaked at shutdown), `DeleteMe` jumps into an unloaded image.
- Trigger/effect: a crash on game exit, only if such controllers leak at shutdown. Not confirmed.
- Fix idea: skip the cleanup at process exit (DLL_PROCESS_DETACH with lpReserved != NULL), or let
  the owners unregister reliably.


<a id="mis-57"></a>
#### MIS-57: UpdateContact dereferences a leaderless group's null m_pLeader

- Where: MisContacts.cpp:390-395, CContactsManager::UpdateContact (SH3 0x4b3710)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-57)
- Kind: crash
- Confidence: H (the code path is E; it depends on a leaderless group existing when its first member is detected)
- What: for a unit in a group (`m_kind == CONTACT_SENSOR`, really "unit has m_pGroup") without a group contact,
  the group contact is created from `SContactUnitData* d = unit->m_pReporter->m_pData;`, which is
  `CUnitGroup::m_pLeader` (+0x34, SimData.h:1479). `d->m_pos`, `d->m_fSpeed`, `d->m_nType` and `d->m_nSide` are then
  read with no null test.
- Trigger/effect: `CMisUnitsConfig::RemoveUnitFromGroup` (MisUnits.cpp:329) sets `group->m_pLeader = 0` when the
  leader leaves (OnUnitRemoved, DetachFromGroup, MisNet) and picks no new leader. A group whose
  CommandUnitName does not resolve (mod data) also has no leader. The first sensor or radio report of any
  remaining member that comes before the group has a contact gives a null read and a CTD. The other agent's
  slice (MisUnits.cpp) decides whether a leaderless group with members can persist.
- Fix idea: `if (d)` around the recursive call, or fall back to the reporting unit's own position, type and side.

<a id="mis-58"></a>
#### MIS-58: g_pHighlighted is never cleared when its contact is deleted (dangling contact into the selection slots)

- Where: MisTargeting.cpp:536-580 FindContactInView (SH3 0x4b4530), 807-816 LockTargetInView (0x4b4f20);
  MisContacts.cpp:515-539 CContactsManager::Action (0x4b2920); the fix belongs in MisSelection.cpp:59
  Selection_OnContactRemoved (0x4b8650), which is in neither slice
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-58)
- Kind: crash / corruption (use after free)
- Confidence: H (the path is E; occurrence depends on timing)
- What: `g_pHighlighted` is a raw `sUnitContact*`. It is set by FindContactInView (called only while the periscope
  or binocular/UZO page is drawn) and by PickContact. When Action deletes an expired contact,
  Selection_OnContactRemoved clears source, aimed, deck and AA but not `g_pHighlighted`. PageBinocular::Draw never
  clears it when the page closes. PeriscopeView::Action (0x4b2430) clears it only for an inactive view.
- Trigger/effect: (a) Highlight a ship in the binoculars/UZO, leave the view, and wait past the contact lifetime
  (60 s precise). Then press the lock-target key (CameraCmd `CMD_Lock_target` → LockTargetInView). It skips
  PickContact because g_pHighlighted is non-null, and `Selection_Set(freed, 2)` makes `g_pAimedContact` a freed
  block. CSubTargeting::Update then reads `aimed->m_flags`/`m_samples` every frame, and Observe reads the source.
  The removal hook already ran, so nothing clears the slot again. The report-range command
  (SubCmd::ReportTargetRange 0x511840) also reads `g_pHighlighted->pos` when nothing is locked and writes the
  result into the TDC estimate. (b) At high time compression in the periscope view, one frame can age a contact
  that was fresh (≤ 3 s) at the last Draw past its lifetime. PeriscopeView::Action then calls
  `Selection_Set(g_pHighlighted, 1)` with the freed pointer. The effect is garbage TDC input or a CTD, depending on
  what reuses the block. The block is often another contact of the same size, which gives a silently wrong target.
- Fix idea: add `if (g_pHighlighted == c) g_pHighlighted = 0;` to Selection_OnContactRemoved, and clear it when
  the binocular page closes.

<a id="mis-59"></a>
#### MIS-59: m_pClosest[] keeps deleted contacts; MisCmd posts the pointer to the UI

- Where: MisContacts.cpp:602-611 GetClosest/ClearClosest (0x4b2b30/0x4b2b40), 738-771 UpdateClosest (0x4b2f80),
  515-539 Action; consumer sh3commands/InOutCmd/MisCmd.cpp:99-111 CheckClosestContacts (0x5139f0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-59)
- Kind: crash (use after free)
- Confidence: H
- What: UpdateClosest stores raw contact pointers in `m_pClosest[cls]`, and only ClearClosest (called after a
  successful `SendGameMessage(..., 0xaaaa1003, 0x200, (unsigned)c, &sent)`) removes them. Action and the manager do
  not clear `m_pClosest` when they delete a contact.
- Trigger/effect: if the message is not delivered (`sent == 0`, no receiver for it in the current view/state),
  the entry stays. After the contact expires, CheckClosestContacts keeps posting a freed pointer, and the receiver
  formats a "new contact" report from it. The result is a CTD or a bogus report. It also drops time compression
  every frame while the entry stays set.
- Fix idea: in Action (and RemoveContact), clear every `m_pClosest[k] == expired` before `delete expired`.

<a id="mis-60"></a>
#### MIS-60: The sonar-tracking target (CGunTargeting::m_n1c) is a raw contact pointer that deletion does not clear

- Where: CrewAI.cpp:2292-2343 CSpeedTask::Execute (0x4c3c40), 135-153 CSpeedTask::OnMessage (0x4c3be0);
  slot = CGunTargeting +0x1c (MisUnitsConfig.h:463, viewed as `SCrewTargetSlot::m_pTarget` /
  `SSubControls::m_nSpeedCmd`); also read by Menu/RadioReports.cpp:633 FormatContactReport (0x491d00)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-60)
- Kind: crash (use after free)
- Confidence: H (config dependent)
- What: Execute stores a contact in the slot and then calls `FindContact(t->m_pUnit)` through it every frame.
  The age check (`> 30 s` → lost) runs only once per 9.98 s of crew time. Neither Action's delete nor
  Selection_OnContactRemoved clears the slot, and `CSpeedTask::Reset` (order 0x124) leaves it set.
- Trigger/effect: with the stock decays (precise 60 s, imprecise 600 s) the 30 + 10 s check wins and the pointer
  is dropped before the contact is freed. With a Contacts.cfg that sets a decay under about 40 s (mods tune
  these), the contact can be freed while it is tracked. Then `t->m_pUnit` is read from freed memory, and
  PlayCrewSound(7/8) → FormatContactReport reads `t->m_heading/m_speed`. Expect a CTD or a wrong report.
- Fix idea: clear CGunTargeting::m_n1c in the contact-deletion path, or keep a unit pointer and look the contact up
  again.

<a id="mis-61"></a>
#### MIS-61: FindNearestEx ignores the side: crew gun / AA / sonar auto-targeting picks non-enemy contacts

- Where: MisContacts.cpp:817-838 CContactsManager::FindNearestEx (0x4b3270); callers CrewAI.cpp:1787
  DeckGunAim (0x4c2fb0), 1887-1913 AAGunAim (0x4c32d0), 2304 CSpeedTask::Execute
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed (deck gun and flak: as the entry says); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-61)
- Kind: wrong behaviour
- Confidence: E
- What: every caller passes the enemy side (`m_pOwner->m_n124`), but the function never reads it (as the
  reconstruction notes, "0x4b3271-0x4b3299 never read it"). It filters only by kind (any unit), flag,
  distance, type and the accept callback. CanDeckGunsAim, CanAAGunsAim and IsAircraftApproaching have no side
  test either. In contrast, FindNearest, SelectInSights, SelectAttack and UpdateClosest all test the side.
- Trigger/effect: with the deck gun / AA in the automatic-target mode (`m_nMode == 0`), the crew picks the nearest
  visual sea unit or aircraft of any side, including friendly or neutral ships and friendly aircraft. It selects
  it as the gun target (Selection_Set kind 3/4, so the player sees it) and fires. The sonar-tracking order follows
  friendly ships the same way. This matches the "AA gunners shoot friendly planes" behaviour players report.
- Fix idea: add `c->m_side != side` to FindNearestEx (switchable; it changes gun-crew behaviour).

<a id="mis-62"></a>
#### MIS-62: Picking a unit through the sights resets its contact's type and side to -1

- Where: MisTargeting.cpp:797-801 CSubTargeting::PickContact (0x4b4ce0); effect in 820-831 FireGunsInView (0x4b4f70);
  UpdateContact MisContacts.cpp:348-352
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-62)
- Kind: wrong behaviour
- Confidence: E (the code); H (how long the -1 lasts depends on the next sensor report)
- What: `UpdateContact(picked, ..., flags 1, type -1, side -1, 1)`. Flag 0x01 counts as "identified"
  (`flags & 0x41`), so UpdateContact stores `m_type = -1` and `m_side = -1`.
- Trigger/effect: FireGunsInView (`CMD_Lock_guns_target`) calls PickContact and then tests
  `c->m_type >= 300 && <= 306` on the same contact. The type is now -1, so the deck gun is always chosen, never
  the AA guns: aiming at an aircraft assigns it to the deck gun. Until the next V report, the contact also has
  side -1, so FindNearest (side), UpdateClosest, SelectAttack and SelectInSights skip it. NavMap shows it in the
  side -1 colour and category 1.
- Fix idea: pass `picked->m_eType` and `picked->m_nSide`, or have UpdateContact keep type/side when given -1.

<a id="mis-63"></a>
#### MIS-63: CycleTarget's flag test `(c->m_flags | 0xf)` is always true

- Where: MisTargeting.cpp:467-472 CContactsManager::CycleTarget (0x4b4430)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed (minor)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-63)
- Kind: wrong behaviour
- Confidence: E
- What: the intent is clearly `& 0xf` (contacts from V/R/S/H sensors), but `|` makes the test a no-op. The loop
  is also capped at 100 steps, and if none qualifies it returns whatever contact it stopped on (line 474). With
  many sunk-ship markers (removed contacts stay in the list for the map) that can be a non-qualifying contact.
  With `current == 0` and no own contact, `c` is null at line 474 (null read).
- Trigger/effect: the next/previous target camera keys (CameraCmd) also stop on contacts known only from radio or
  map reports, as long as they have a 3D object.
- Fix idea: `& 0xf`; return 0 when the loop finds nothing; null-test `c`.

<a id="mis-64"></a>
#### MIS-64: Selection holder FindByID results are used unchecked for every unit object, every frame

- Where: MisTargeting.cpp:440-443 CSubTargeting::Init (0x4b4200) and 850-855 CSubTargeting::Update (0x4b4fc0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-64)
- Kind: crash
- Confidence: H
- What: `SContactHolder* oh = obj->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0); if (!oh->m_pTarget) ...`, and
  the same for `h` in Update, have no null test (the own-boat case at line 431 has one). `obj->subObjects` is also
  unchecked.
- Trigger/effect: any scene object of class 0x2dd99997 whose node lacks the 0xa667529f controller (for example a
  mod unit or a unit object that is half torn down) is a null write, so a CTD, the next frame. This is a candidate
  mechanism for GWX's data-side "Contact CTD Fix".
- Fix idea: `if (oh)` / `if (h)` (and test `subObjects`).

<a id="mis-65"></a>
#### MIS-65: CSubTargeting::Init can leave the TDC, selection and gun helpers null; every user dereferences them

- Where: MisTargeting.cpp:412-418 Init (early returns), 838-877 Update, 744-751 UpdateTDC, 481-490 SetObservedBearing /
  SetObsBearing, 615/647 TargetWithDeckGun/AAGun; CrewAI.cpp:143 CSpeedTask::OnMessage, 2301 Execute,
  4490 SelectAttackTarget (`g_pSubWeapon->m_pTDC`, `->m_pCtl`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-65)
- Kind: crash
- Confidence: H
- What: Init returns before `new CTDC` / `new CMisSelection` / `new CGunTargeting` if the scene has no 0x2e7a6593
  sub-object. The constructor leaves them null, but `g_pSubWeapon` is set, and the callers test only
  `g_pSubWeapon`. `CTDC(CTubeSystem*)` itself tolerates null tubes. The `m_pSelection->m_pView->m_pOwnUnit`,
  `m_pGuns->Update` and `m_pStations->Update` chains in Update are unchecked as well.
- Trigger/effect: a player unit without the expected sub-object (bad mod/eqp) gives a CTD on the first frame,
  instead of a game without a TDC.
- Fix idea: return early from Update/UpdateTDC/the crew users when `m_pTDC`/`m_pSelection`/`m_pGuns` is null.

<a id="mis-66"></a>
#### MIS-66: Null test, then dereference anyway: `v->m_pPlayer` in four crew target pickers

- Where: CrewAI.cpp:1303-1304 CTargetTask::SelectNearestEnemy (0x4c29b0), 1314-1315 SelectNearestEnemyForGuns
  (0x4c2a30), 1704 SelectTargetInSights (0x4c2ab0), SelectAttackTarget (0x4c4490, end of the file)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-66)
- Kind: crash
- Confidence: E (the code) / H (that `SH3Commands::s_pSH3Commands` can be null at that point)
- What: `SGameView* v = SH3Commands::s_pSH3Commands ? ...->m_pView : 0; if (unit->m_2c == v->m_pPlayer)`.
  The null case is handled and then dereferenced anyway. `m_pView` itself is not tested either.
- Trigger/effect: a crew target order (0xe5-0xe8, 0xf2-0xf5) arriving while the command singleton or its view is
  not set (shutdown, mission teardown) is a null read, so a CTD.
- Fix idea: `if (!v || ...) return;`.

<a id="mis-67"></a>
#### MIS-67: g_pOwnContact is dereferenced unchecked by the contact-creation and closest-contact paths

- Where: MisContacts.cpp:397-398 UpdateContact → Menu/RadioReports.cpp:699-718 CRadioReports::AddContact (0x491f70);
  MisContacts.cpp:753 UpdateClosest (0x4b2f80)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-67)
- Kind: crash
- Confidence: H
- What: the own contact is created only in CSubTargeting::Update → UpdatePlayerContact. PageGame.cpp:271-275 runs
  `g_pGame->m_sim->Action` (sensors and radio reports → UpdateContact) before `g_pSubWeapon->Update`. UpdateContact
  tests `g_pOwnContact` for its own distance test (line 376), but the AddContact it calls for every new contact
  reads `(char*)g_pOwnContact + 0x38` unchecked. UpdateClosest reads `own->m_side` unchecked (it runs after
  Update, so it is safe only if Update created the contact).
- Trigger/effect: a contact reported on the first simulated frame of a mission, before the first CSubTargeting
  update (or with MIS-65's null m_pSelection), is a null read, so a CTD. Whether any sensor or radio report fires on
  that first step was not confirmed.
- Fix idea: `if (!g_pOwnContact) return;` in AddContact (Menu) and in UpdateClosest.

<a id="mis-68"></a>
#### MIS-68: Contacts hold raw unit / 3D-holder pointers; their validity rests on every deletion path calling ForgetUnit/RemoveContact

- Where: MisContacts.h:108-109 (`m_pUnit`, `m_pSubObj`); MisContacts.cpp:903-926 Serialize write (0x4b3c10,
  `m_pUnit->GetClassID()` virtual call), MisTargeting.cpp:561-573 FindContactInView (`m_pSubObj->m_pTarget->
  m_pObject`, `obj->m_pGeom`), CrewAI.cpp:997 TrackTargets
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-68)
- Kind: crash (dangling pointer, also on save)
- Confidence: H (it depends on the deletion paths in MisUnits.cpp / MisNet.cpp / MisEvTrigObj.cpp, the other slice)
- What: `m_pUnit` (a CUnit, CUnitGroup or CRandomUnitGroupInst) and `m_pSubObj` (a controller inside the unit's
  3D tree) are not reference-counted. Only ForgetUnit/RemoveContact zero them. The paths found that do call them
  are OnUnitRemoved, RemoveGroup, RemoveUnitFromGroup, RegisterKill, MisNet:921 and MisEvTrigObj:155-168. Any
  other path that deletes a unit, a group or its 3D object leaves the contact pointing at freed memory until it
  expires (up to 2 days of game time for radio contacts). Each save then makes a virtual call through it (Serialize
  writes `m_pUnit->GetClassID()`). `m_pSubObj` can also go stale while `m_pUnit` stays valid, when the 3D object is
  rebuilt without ForgetUnit.
- Trigger/effect: a CTD on save, or in the periscope/binocular view, after a unit despawns through an
  unhooked path. Worth checking during the MisUnits review: every `DeleteGroup`, `DeleteUnit` and 3D-instance
  destroy should be paired with ForgetUnit/RemoveContact.
- Fix idea: a central "unit deleted" hook into CContactsManager (SimData delete callback), or store net IDs and
  resolve them each use.

<a id="mis-69"></a>
#### MIS-69: sUnitContact::Serialize read uses an unterminated stack buffer after a short read

- Where: MisContacts.cpp:948-954 sUnitContact::Serialize (0x4b3c10), NetStream.h:185-194 ReadStr
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-69)
- Kind: crash / corruption (load of a damaged save or a broken network stream)
- Confidence: H
- What: `char name[256]; ar->ReadStr(name); m_pInfo = name[0] ? Find(name) : 0;`. ReadStr returns false without
  writing anything when the stream is short or flagged in error, and the return value is ignored. Then the
  uninitialised `name` goes to `CPlatformsInfo::Find`, which does strcmp over stack garbage. The second name does
  the same through SerializeName. (The bounds are fine: the length is a byte, and the buffer is 256.)
- Trigger/effect: a truncated `.sav`/network packet gives a wrong platform info or a read past the stack buffer.
- Fix idea: `name[0] = 0` before each read, and stop on `ar->error`.

<a id="mis-70"></a>
#### MIS-70: Contact timestamps are not rebased when a save is loaded (unverified dependency)

- Where: MisContacts.cpp:515-539 Action (`now - c->m_samples[0].m_time > c->m_lifetime`, unsigned),
  MisTargeting.cpp:557, 870; CrewAI.cpp:1710, 1754, 1806, 1844, 2158, 2319 (all `now - m_time` unsigned)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (unsettled (probably not a bug in the normal case)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-70)
- Kind: wrong behaviour
- Confidence: H (could not settle)
- What: sample times are seconds since `g_StartDate`, which is rebuilt from the mission file's start date at every
  mission load (MisUnits.cpp:517-523). Serialize restores `m_time` unchanged. If the mission saved with the game
  (`<save>.msf`) carries the save moment as its start date, every restored contact has `m_time > now`, so
  `now - m_time` wraps to about 4e9. All contacts then expire at the first 7.13 s sweep, and until then fail every
  "recent" test. Sunk-ship markers (m_bRemoved) are skipped by Action and survive.
- Trigger/effect: possibly the known "map contacts are gone after loading a save". Check what the mission writer
  stores as the start date.
- Fix idea: on load, shift the sample times by (old start - new start), or store absolute times.

<a id="mis-71"></a>
#### MIS-71: HandleMessage replaces g_pOwnContact without deleting the old one; any received "local" contact becomes the own boat

- Where: MisContacts.cpp:632-643 CContactsManager::HandleMessage (0x4b2be0), 616-629 InstantSave (0x4b2b50)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-71)
- Kind: leak / wrong behaviour
- Confidence: H (unclear whether InstantSave also serves multiplayer joins)
- What: `if (c->m_bLocal) { g_pOwnContact = c; return true; }`. An existing own contact (created by an
  UpdatePlayerContact that ran first) leaks. InstantSave posts the sender's own contact with `m_bLocal = true`. If
  this ISaveLoad stream is also sent to a joining multiplayer peer (CSimManNet::InstantSave), the peer adopts the
  host's boat as its own contact (bearing/range reports relative to the wrong boat), and all host contacts are
  linked into the peer's list. On a normal save/load the manager is fresh and this is harmless.
- Fix idea: delete the previous own contact; ignore `m_bLocal` contacts that do not come from a save.

<a id="mis-72"></a>
#### MIS-72: Selecting an empty tube sets the TDC's torpedo speed to 0, which goes into the firing solution

- Where: MisTDC.cpp:543-548 CTDC::SelectTube (0x4b6ff0), 405-425 Solve (0x4b63d0); compare 296-306
  UpdateTorpedoSpeed (0x4b6b90, defaults 3 / 30)
- Origin: original
- Category: B (TDC display)
- Behaviour review: visible, gets a switch (confirmed (cosmetic)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-72)
- Kind: wrong behaviour (possible NaN)
- Confidence: H (the solver is CTubeSystem::Solve in SH3Sim, not read)
- What: `m_fTorpRunSpeed = torp ? torp->m_pSpeeds[...] : 0.0f;`. The next Solve passes `0 * 0.515` as the
  torpedo speed to ComputeFiringSolution (UnitUtils.cpp:265) → `CTubeSystem::Solve`. UpdateTorpedoSpeed uses 30 kn
  for the same "no torpedo" case. If the solver divides by the torpedo speed, the gyro angles become inf/NaN and
  are stored in m_fGyro/m_fFireAngle, the dial values. The same applies to `m_fTorpSpeed = 0`.
- Trigger/effect: a NaN or garbage gyro on the TDC dials while an empty or reloading tube is selected. It is
  harmless once a loaded tube is selected, since Solve overwrites it.
- Fix idea: use UpdateTorpedoSpeed's defaults in SelectTube, or skip Solve when the run speed is 0.

<a id="mis-73"></a>
#### MIS-73: The shallow-water/terrain look-ahead mirrors the heading for southbound or reversing courses

- Where: MisTargeting.cpp:678-705 CSubTargeting::IsAreaVisible (0x4b49e0), called from Update:866 for the own boat
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed (settled: the check uses the world velocity, so the worse reading applies)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-73)
- Kind: wrong behaviour
- Confidence: H
- What: `angle = (dir[2] > 0 ? 1 : -1) * heading` (the sample's "m_fSpeed" slot is the heading, see MIS-74), and
  `limit = |dir[2]| * range + 200`. A negative `dir[2]` negates the heading (a mirror about north-south) instead of
  adding 180 degrees. The look-ahead length uses only that one velocity component. If `m_dir` is the world
  velocity, a southbound boat probes the mirrored bearing, east and west swapped (SE course → SW probe). If it is
  the local velocity, going astern probes a mirrored bearing ahead.
- Trigger/effect: the "shallow water ahead" time-compression drop (event 5) fires late, or for the wrong
  direction.
- Fix idea: probe along the actual velocity vector (atan2 of dir) with its full length.

<a id="mis-74"></a>
#### MIS-74: Reconstruction naming errors in MisContacts.h and the docs (ours, no code effect)

- Where: MisContacts.h:14-50 (SContactUnit / SContactUnitData), 62-70 (ContactSample), 87-92 (EContactKind);
  MisContacts.cpp:255-271 and 319-321, 375-382 (comments, `visual`); docs/mechanics/contacts-targeting.md:36-40
- Origin: ours (reconstruction)
- Category: A
- Cause review: ours; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-74)
- Kind: wrong behaviour (documentation and names only)
- Confidence: E
- What:
  * `ContactSample::m_fSpeed` (+0x34) is the heading and `m_fRange` (+0x38) is the speed. All callers pass
    (heading, speed) (Sensors.cpp:501/794, CampaignRadioMessages.cpp:500/522, MisTargeting.cpp:801, 843). The other
    views name +0x64/+0x68 m_fHeading/m_fSpeed (MisTDC STdcContact, ContactSettings/CrewAI SAttackContact).
    SM_Mission.cpp and IsAreaVisible use +0x34 as a heading.
  * `SContactUnit::m_pReporter` (+0x74) is `CUnit::m_pGroup`, and `m_pData` (+0x34) on a group is `m_pLeader`.
  * 0x20001001 is CUnitGroup, not "sensor-less report", and 0x20001102 is CRandomUnitGroupInst (SimData
    RandomUnits.cpp:465). So the kinds are really 0 = group, 1 = unit in a group, 2 = loose unit (MisUnits
    RemoveGroup sets 2 on dissolve), and 3 = random-group radio report. "Only SENSOR and REPORTED are targets" means
    "only units".
  * `visual = flags & 0x40` is the radio ("M") flag, so "a V report is ignored while...", "a new V contact within
    100 km drops time compression" and the docs are about radio reports.
- Trigger/effect: none at runtime. Stage-2 fixes written against these names (for example "the -1000 speed")
  would be wrong.
- Fix idea: rename the fields and kinds, and correct contacts-targeting.md.

<a id="mis-75"></a>
#### MIS-75: Deck-gun and AA aim errors use each other's accuracy setting (or the field names are swapped)

- Where: CrewAI.cpp:1262-1273 CGunCrewTask::Update (0x4c4780), 2036 ComputeDeckGunAim (0x4c1990), 2095-2101
  RandomizeAimError (0x4c1d60, AA)
- Origin: unclear
- Category: B
- Behaviour review: kept as is (not a bug (our field names were swapped); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mis-75)
- Kind: wrong behaviour
- Confidence: H (could not settle)
- What: `m_fb0 = settings+0x9c` (named m_fGunAccuracy) and `m_fb4 = settings+0x98` (named m_fAAAccuracy). The deck
  gun's spread uses `(1 - m_fb4)` (AA accuracy) and the AA aim error uses `(1 - m_fb0)` (gun accuracy). Either the
  +0x98/+0x9c names are swapped (ours), or the original applies them crosswise. No writer of the struct at
  `m_pSim+0x83c +0x98/+0x9c` was found to decide which.
- Trigger/effect: if the original is crosswise, the realism/difficulty "gun accuracy" setting changes the AA guns
  and vice versa.
- Fix idea: find the writer of +0x98/+0x9c (the realism settings page), then fix either the names or the code.

<a id="mis-76"></a>
#### MIS-76: GetTube/SelectTube can index m_pTubes[-1] when no selected bit is inside the tube count

- Where: MisTDC.cpp:119-124 GetTube (0x4b62e0), 543-548 SelectTube (0x4b6ff0), 553-574 SetTubeMask (0x4b71e0),
  593-599 SelectSalvo (0x4b7380)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-76)
- Kind: crash / wrong behaviour
- Confidence: H (needs a salvo mask with no bit inside the boat's tube count)
- What: SetTubeMask can clear every bit below `m_nTubes` (a salvo mask from SetTubeData whose bits are all at or
  above the count). Then GetNextTube(-1) returns -1, and SelectTube line 548 / GetTube read `m_pTubes->m_pTubes[-1]`.
  SelectTube line 545 guards `t == -1` but line 548 does not.
- Trigger/effect: a salvo set up on a boat with more tubes, carried over (the masks live in the TDC, which
  CSubTargeting::Init rebuilds, so this is unlikely in practice) gives a read before the tube array.
- Fix idea: guard `t == -1` in SelectTube/GetTube, and reject empty masks in SetTubeMask.

<a id="mis-77"></a>
#### MIS-77: Other unchecked engine lookups in the crew AI (lower likelihood)

- Where: CrewAI.cpp:212-214 CCrewAI::Dispatch (`m_pNode->m_pParts->FindByID`, `m_pNode`), 440-446
  CAlertTask::FollowCourse (0x4c2840, `m_p128->m_pUnit` unchecked although OnMessage 0x4c1670 tests it), 652-658
  CWeaponStations ctor (0x4c03f0, `utl::FindCtl` result and `unit+0xa0` used unchecked; `m_pWeapons` then
  dereferenced by FindSelectedWeapon), 1140-1151 CAttackTask::CanAttack (0x4c1480, `m_nCompartments == 0` → 1/0 →
  NaN → the attack is allowed; `m_pCompartments[i].m_pNode` and `m_ppFlooding[i]` unchecked)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-77)
- Kind: crash
- Confidence: H
- What/trigger: each needs a player boat whose 3D/sim tree lacks an expected node (bad mod data), and each gives a
  null read, so a CTD, on the first crew order or frame.
- Fix idea: null tests and early returns.


#### MIS-78: The hydrophone station keeps a raw pointer to its last target unit after the unit is deleted

- Where: Mission/SonarStation.h CSonarStation::m_pTarget; Mission/MisUnits.cpp UpdateTarget / ReportTarget; the deletion routes CMisUnitsConfig::OnUnitRemoved and OnEngineUnitRemoved
- Origin: original (found 2026-12-19 by the use-after-free sweep)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-78)
- Kind: crash (use after free)
- Confidence: E
- What: the station keeps the last locked unit; the unit can be deleted while the station is closed.
- Trigger/effect: lock a ship on the hydrophone, leave the station (or the target leaves the list); the unit is deleted (sunk ship breaking up, traffic at its last waypoint, mission engine despawn); then a range estimate, sonar ping or the interior station button: ReportTarget reads the freed unit (crash).
- Fix idea: clear m_pTarget in ForgetUnit.

#### MIS-79: The hydrophone station reads SonarCtl::m_pBest after the sonar target it points to was freed in the same frame

- Where: SH3Sound/SonarCtl.cpp SonarCtl::Action (m_pBest); Mission/MisUnits.cpp CSonarStation::UpdateTarget
- Origin: original (found 2026-12-19 by the use-after-free sweep)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mis-79)
- Kind: crash (use after free: page heap; a one-frame wrong lock otherwise)
- Confidence: E
- What: SonarCtl::m_pBest (SH3Sound/SonarCtl.h, +0x74) is reset only at the top of SonarCtl::Action, which runs once per frame inside CGameSim::Action's scene walk (World's children, newest first). Units added before the player boat are actioned after it in the same pass; SdShipCtl::Action deletes the hydrophone sound targets in the frame the ship starts sinking, and deferred removals end the ship's Action. PageGame::Action then calls CSonarStation::UpdateTarget (Mission/MisUnits.cpp, SH3 0x004bc120), which reads m_pBest->target.
- Trigger/effect: the player at the hydrophone while the loudest heard target is freed after SonarCtl::Action in the same frame: a ship (spawned before the player boat) starting to sink, its 30 s removal, or an explosion effect with a "hyd" sound under it ending: one read from a freed SonarTarget compared with a unit's object: on a normal heap at worst a wrong lock for one frame; under page heap / AppVerifier an access violation.
- Fix idea: use m_pBest only when it is still in g_pSonarList.

### Multiplayer (saves) / MessageNet / Sensors (MP)

<a id="mp-01"></a>
#### MP-01: CPageRecord::Parse copies network strings into 16- and 64-byte fields without bounds (heap overflow)

- Where: Multiplayer/Replay.cpp:970-996, CPageRecord::Parse (MULTIPLAYER 0x1000bf70). Caller: Multiplayer/PageNetSession.cpp:578-587, CPageNetSession::PollConnecting (0x1000d8f0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-01)
- Kind: corruption (memory)
- Confidence: E
- What: `strcpy(m_sz173 /*char[0x10]*/, p); strcpy(m_sz133 /*char[0x40]*/, q);`. p and q are the `$...$` fields of m_szDesc (0x80 bytes). m_szDesc comes from every LAN host's session description (`strcpy(r->m_szDesc, ls->m_szDesc)`). A 0x70-character host field runs past the end of the 0x1a8-byte heap record. The `buf[0x400]` copy itself is safe.
- Trigger/effect: browsing the LAN session list (state 1) while a non-standard or damaged host announces a long description. Real SH3 hosts send at most 15/63 characters, because Format builds the string from the same fields. Effect: heap corruption, then a CTD later.
- Fix idea: copy with `_snprintf`/strncpy plus a terminator, sized to the field. Mark the session as bad when a field is too long.

<a id="mp-02"></a>
#### MP-02: PollConnecting copies the 0x31-byte lobby session name into a 0x21-byte field; the session count has no bound

- Where: Multiplayer/PageNetSession.cpp:559-580, CPageNetSession::PollConnecting (0x1000d8f0)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-02)
- Kind: corruption (memory)
- Confidence: E for the code, H for the trigger
- What: `strcpy(r->m_szName /*0x21*/, ls->m_szName /*0x31*/)` overwrites the first 0x10 bytes of the m_szDesc that was just copied, and Parse then works on the broken string. Separately, `CPageRecord *list[0x1000]` on the stack is filled with `n = l->GetSessionCount()` entries without a bound, and the m_Sessions[0x1000] member later gets the same count.
- Trigger/effect: a LAN session name longer than 32 characters (another program, or a modified host) gives a wrong or "bad" entry in the list. More than 4096 sessions (not realistic) would overflow the stack.
- Fix idea: bounded copy; stop the loop at PAGE_MAX_SESSIONS.

<a id="mp-03"></a>
#### MP-03: CReplayWriter::Save reports success when no file is open, so a later save writes an empty .sav over the old one

- Where: Multiplayer/Replay.cpp:756-762, CReplayWriter::Save (0x1000b980); 698-708 SaveAs (0x1000b880). Caller: Multiplayer/PageModes.cpp:492-531, CPageModeC::Load (0x1000fc40) = the in-mission save (Command 0x12f, SH3/Pages/PageSaveInGame.cpp:324/366)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-03)
- Kind: corruption (save)
- Confidence: E (the path; it needs an earlier failure that closed writer C, see MP-05)
- What: SaveAs does `fopen(name, "wb")` (which truncates the target), then `Save(f)`: `if (!m_pFile) return true;`. Once writer C is closed (Open failed, or the "ab" reopen failed), every in-mission save does the following:
  1. truncates `<name>.sav` to 0 bytes and counts that as success;
  2. writes `.rsf`, `.psc` and `.isf`;
  3. fails only at the end, on `w->Open(cur /* "" */, 0, true)`.
- Trigger/effect: after the recording has stopped, the player saves over an existing save (the UI offers overwrite: PageSaveInGame.cpp SaveCareerGame). The old save is destroyed, and the new one does not load (the reader rejects the empty .sav). The player sees "save failed", but the old save is already gone.
- Fix idea: `if (!m_pFile) return false;` (or never call SaveAs while IsClosed()). Write to `<name>.sav.tmp` and rename it (MP-04).

<a id="mp-04"></a>
#### MP-04: Saves are written in place and in pieces: a failure leaves a destroyed or mixed save set

- Where: Multiplayer/Replay.cpp:698-708 SaveAs (0x1000b880), 866-881 CReplayConverter::ConvertFile (0x1000bd10); Multiplayer/PageModes.cpp:492-520 CPageModeC::Load (0x1000fc40); Multiplayer/Pages.cpp:139-170 CPageBase::StartGame (0x1000c2a0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-04)
- Kind: corruption (save)
- Confidence: E
- What:
  - Each file is opened "wb" on its final name, so it is truncated before it is copied.
  - ConvertFile ignores the result of `fclose(out)`, which is where the buffered tail is written, so a full disk still returns 0 = success.
  - The four files of a save are written one after another: `.sav`, then `.rsf`, then `.psc`, then `.isf`. A failure after `.sav` returns "failed", but leaves the new `.sav` next to the previous save's `.psc`/`.isf`.
- Trigger/effect: disk full, an antivirus lock, or a crash during an in-mission save that overwrites an existing name. Either the old save is lost, or a load replays the new message log and then applies the old instant state: inconsistent objects, wrong positions, and possibly CTDs in later messages that address objects which do not exist.
- Fix idea: write all files to temporary names, check fwrite/fflush/fclose, then rename them in one pass (MoveFileEx with MOVEFILE_REPLACE_EXISTING). Write `.isf` before `.sav` is committed.

<a id="mp-05"></a>
#### MP-05: A failed .isf open, a failed save.tmp reopen, or a failed save.tmp create silently ends the mission's recording

- Where: Multiplayer/PageModes.cpp:504-523 CPageModeC::Load (0x1000fc40); 426-460 CPageModeC::Save (0x1000fad0); Multiplayer/Replay.cpp:799-817 CReplayWriter::Open (0x1000bb20)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-05)
- Kind: corruption (save)
- Confidence: E
- What:
  - Saving: `if (!w->Open(name /*.isf*/, 0, false)) goto fail;`. Open() first calls Close(), which closes save.tmp and clears m_Name. On this failure path nothing reopens save.tmp.
  - Saving, last step: `ok = w->Open(cur, 0, true)` also closes the writer for good when it fails.
  - Mission start: CPageModeC::Save ignores both `Open(replay.tmp / save.tmp)` results.
  - In every case CReplayWriter::SendNetChunk then drops each chunk (`!m_pFile`) and nothing reports it.
- Trigger/effect: a save name or path the .isf cannot be created with, e.g. a full or read-only disk, a too-long path, or a data folder that cannot be written (Program Files on Vista+). From then on every save of that mission fails or destroys the slot (MP-03). The player only notices when a later load fails.
- Fix idea: on the failure path, reopen `cur` before returning. Make CPageModeC::Save fail, or at least log, when save.tmp cannot be created. Expose IsClosed() to the save page.

<a id="mp-06"></a>
#### MP-06: When CPageModeB::Run fails, the mission runs on in "load" mode 3 (units inactive, saves impossible)

- Where: Multiplayer/PageModes.cpp:336-384, CPageModeB::Run (0x1000f610). Caller: SH3/Pages/PageGame.cpp:572-574 (`session->GetState()->Command(0xcb, 0)`, result ignored)
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-06)
- Kind: wrong behaviour / corruption (game state)
- Confidence: E for the path, H for how often
- What: three early exits return false while master mode 3 and page B state 2 are still set (SetMode(0) comes later, or is never reached):
  - `if (!r->Open(name /*.isf*/)) return false;`
  - `if (!w->Open(replay.tmp...)) return false;`
  - `if (!w->Open(save.tmp...)) return false;` (here after SetMode(0), but with no save writer)
  
  In mode 3:
  - Mission/MisUnits.cpp:390 deactivates every non-player unit created afterwards;
  - MisNet.cpp:567 and OnUnitSpawned treat no unit as local;
  - CPageModeC::Load refuses to save (`GetMode() != 0`).
- Trigger/effect: loading a save whose `.isf` is missing or unreadable (e.g. after MP-05, or with files copied by hand). The mission starts, but later spawns are inert, and every in-mission save fails with "save failed".
- Fix idea: on failure, abort the load explicitly: Reset(), SetMode(0), and report it so PageGame returns to the menu. Treat a missing .isf as "message log only" and continue properly in mode 0.

<a id="mp-07"></a>
#### MP-07: The replay recorder's source B is never attached: every replay (.rep) and .rsf holds only the file header

- Where: Multiplayer/PageModes.cpp:449-452 CPageModeC::Save (0x1000fad0), 370-375 CPageModeB::Run (0x1000f610); Multiplayer/PageNetSession.cpp:531-538 StartRecording (0x1000d810); Multiplayer/Replay.cpp:270-283 CReplayMux::Write (0x1000adb0)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-07)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mp-07)
- Kind: wrong behaviour
- Confidence: E
- What:
  - Every path that opens writer B (`<data>/replay.tmp`) follows it with `rec->SetSourceB(0)`, so CReplayMux::Write never sends stream B anywhere: the `ps[k+1]` source is null.
  - replay.tmp therefore holds only "SH3/REP/FLE", version and seed.
  - "Save replay" (PageSaveInGame::SaveReplay = Command 0x130 = CPageBase::StartGame) copies it to `.rep`, and the in-mission save copies it to `.rsf`.
  - Page A (PageReplay, Command 0x65) then plays an empty message log.
  - Loading requires the `.rsf` (CPageModeB::Start returns false when the copy fails), although it is never read.
- Trigger/effect: replays saved in single player or multiplayer show nothing of the recorded game, and a save without its (useless) `.rsf` does not load. This may have been a feature Ubisoft disabled on purpose.
- Fix idea: if replays are wanted, `rec->SetSourceB(writerB)` in the three places. In any case, make the `.rsf` copy optional in Start.

<a id="mp-08"></a>
#### MP-08: CPageModeA::Abort does not Reset: the .rep stays open and the recorder stays the messenger's transport

- Where: Multiplayer/Pages.h:527-537, CPageModeA::Abort (inline in OnMessage 0x1000f120 and in ~CPageModeA 0x1000f170). Compare CPageModeB::Abort / CPageModeC::Abort (Pages.h:553-593), which call Reset()
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-08)
- Kind: leak / wrong behaviour
- Confidence: E for the code, H for the effect
- What: in state 1, Abort only does `SetC(0)`. The messenger keeps CReplayMux as its transport, with the reader (open on `<name>.rep`) as source A. The reader, the recorder and the file handle stay alive until the next game mode replaces them.
- Trigger/effect: leaving a replay (PageGame.cpp:167, `Command(0, 0)`). The .rep stays locked, so it cannot be deleted or overwritten from the game until another game starts. Any messenger Update in between keeps feeding replay messages into the menu-time object world.
- Fix idea: call Reset() in state 1, as the other two pages do.

<a id="mp-09"></a>
#### MP-09: CReplayMux::Write trusts the message length words: a zero length hangs; a short packet uses an uninitialised length

- Where: Multiplayer/Replay.cpp:241-276, CReplayMux::Write (0x1000adb0). Callers: CReplayMux::Read (0x1000ac90, every incoming chunk, also from the save reader) and Post (0x1000ac60)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-09)
- Kind: hang / corruption (memory)
- Confidence: E
- What:
  - `for (i = 1; i < size; ) { ... unsigned short len = w & 0x3ff; ... if (len) i += len; }`: a message word whose length is 0 never advances i, so the loop never ends. This happens in the mux, before MessageNet's own (KNOWN) loop.
  - When the 2-byte read fails (a packet of size 2, or an odd trailing byte on the first word), the local `w` is uninitialised. Its garbage length makes SerializeBytes read up to 1023 bytes past the packet.
- Trigger/effect: a damaged `.sav`/`.isf` (Read path) or network packet. Loading the save freezes the game (it has to be killed), or the game reads out of bounds.
- Fix idea: stop on a failed read or `len < 2`; clamp len to `size - i`.

<a id="mp-10"></a>
#### MP-10: A NaN chunk time in a save makes the load's fast-forward (Sync) loop forever

- Where: Multiplayer/PageModes.cpp:250-272 CPageModeB::Sync (0x1000f230); Multiplayer/Replay.cpp:517-542 CReplayReader::GetChunk (0x1000b2d0), 399-409 GetChunkTime (0x1000b0f0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-10)
- Kind: hang
- Confidence: E
- What: Sync loops `while (r->GetChunkTime(&a, &b))` and sets the reader's offset to `a` (the chunk's time). It relies on the messenger's Update consuming that chunk through GetChunk's test `m_fStart <= m_fOffset`. With a NaN time stamp the test is false, the chunk is never consumed, and GetChunkTime keeps returning true.
- Trigger/effect: a damaged `.sav`/`.isf` (the float is raw file data) hangs the load screen.
- Fix idea: in Sync, consume or skip a chunk whose time is not finite, and stop when an Update made no progress.

<a id="mp-11"></a>
#### MP-11: CReplayReader::GetChunkTime returns the offset for both outputs (no effect today)

- Where: Multiplayer/Replay.cpp:399-409, CReplayReader::GetChunkTime (0x1000b0f0)
- Origin: original
- Category: A
- Cause review: not a bug; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-11)
- Kind: wrong behaviour
- Confidence: E
- What: `*a = m_fStart; *b = m_fStart;`. The second output is very likely meant to be m_fEnd (the recorded time). Sync uses `b` for SetTime. In mode 0/3 the time and the offset of the single-player writers are always equal (both advance by dt and are set together), so nothing changes today. With MP recordings (Master::Action sets the writers' time to the session clock) they differ.
- Trigger/effect: none in 1.4b. It matters if MP saves or replays get fixed (MP-07).
- Fix idea: `*b = m_fEnd`.

<a id="mp-12"></a>
#### MP-12: The player count read from the .nop file has no bounds

- Where: Multiplayer/PageModes.cpp:174-196, CPageModeA::Load (0x1000ee60)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-12)
- Kind: corruption (memory)
- Confidence: H (depends on how the caller uses SLoadInfo::m_nPlayers)
- What: `n` comes straight from the file (in addition to the KNOWN unchecked fopen). A negative n skips the loop and is stored as `info->m_nPlayers = n`. A large n copies `.p%d` files until one is missing. The caller (SH3/Pages/PageReplay.cpp) gets a count that is outside 1..8.
- Trigger/effect: a damaged `.nop`. Depending on the consumer, an out-of-range player index while the replay starts.
- Fix idea: clamp n to 1..8 (0 means 1, as now).

<a id="mp-13"></a>
#### MP-13: Normal game messages dispatched during a save go into the .isf and are missing from save.tmp from then on

- Where: Multiplayer/PageModes.cpp:503-523, CPageModeC::Load (0x1000fc40)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-13)
- Kind: corruption (save)
- Confidence: H
- What: after writer C has been switched to `<name>.isf`, the loop calls `msg->vf05()` (CMessenger::Update) once per world. Update sends every due message, not only the InstantSave messages: repeating 0x400 messages, sim traffic, and messages delivered by handlers that post more. Those chunks are written into the `.isf`. They never reach save.tmp, so the log that later saves copy to `.sav` has a hole at every save point.
- Trigger/effect: drift between the message log and the real state, for objects whose state is carried only by the log (no InstantSave). This shows up after save, more play, save again, load. Not proven in a game.
- Fix idea: during the save window, send the InstantSave messages to C and everything else to save.tmp: queue them, or record the non-save traffic to both.

<a id="mp-14"></a>
#### MP-14: Master::StopThread gives up after 2 s and closes the mutex while the worker thread may still be in Action

- Where: Multiplayer/Master.cpp:447-457 StopThread (0x10008130), 424-432 ThreadProc (0x10008090), 688-704 ~Master (0x100085f0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-14)
- Kind: crash
- Confidence: H
- What:
  - `WaitForSingleObject(m_hThread, 2000)` ignores the timeout result, then `CloseHandle(m_hMutex)` and `m_hThread = 0`. A worker that is still inside Action (blocked in the game-service library, or doing its one extra Action after Sleep) then runs on with a closed mutex. ReleaseMutex on a reused handle value is possible.
  - ~Master then deletes the client, server and recorder under it.
  - A new StartThread can create a second worker while the first is still alive.
  - The game thread itself never takes the mutex for the page, Create and Release calls (the client side is MP-107).
- Trigger/effect: MP loading with a slow network call when StopThread runs (PageGame.cpp:561), or quitting the game during MP. CTD on the use-after-free.
- Fix idea: wait with INFINITE (or loop with a message pump), or keep the objects alive until the thread has ended; make m_nStop volatile.

<a id="mp-15"></a>
#### MP-15: CIDManager::FindObject indexes the tables with unchecked world and id values

- Where: MessageNet/IDManager.cpp, CIDManager::FindObject (MESSAGENET 0x10001ea0); also GetNumIDs (0x10001f80) and GetMaxID (0x10001ee0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-15)
- Kind: crash
- Confidence: E
- What: `if (id.IsNil()) return 0; return (*m_tables[id.machine])[id.id].obj;`. There is no `machine < m_tables.size()` and no `id < table size` check (GetNextID has both). CMessenger::Update calls it with ids read from packets: addressing kind 4/8/0xC, `in.Serialize(id.id)`, world byte. The pages' and plugins' FindObject calls pass stored ids. GetNumIDs and GetMaxID with world 0xFF use m_crtWorld, which is 0xFF before SetCrtWorld or after an invalid one, so they read `m_worlds[255]` / `m_tables[255]`.
- Trigger/effect: a damaged save chunk or network packet with an id above the table size (initially 0x1000) or a machine >= 8: a wild read and a virtual call on garbage, i.e. CTD. With FileTransfer's peer-supplied owner ids (MP-112) this is reachable from the network.
- Fix idea: bounds-check both indices in FindObject, GetNumIDs and GetMaxID (return 0 / 0xFFFF).

<a id="mp-16"></a>
#### MP-16: CIDManager::ReleaseID accepts unused, already released or out-of-range ids (free-list corruption, duplicate ids)

- Where: MessageNet/IDManager.cpp, CIDManager::ReleaseID (0x10001df0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-16)
- Kind: corruption (memory / object table)
- Confidence: H (occurrence depends on callers releasing twice or keeping stale ids)
- What: only nil and an "empty world" are tested. A second release of the same id appends the slot to the free list again, which makes a cycle, and `count--` underflows. A stale id from before a ResetWorld, released after new objects registered (empty == false again), frees a slot that now belongs to another object. RegisterObject then gives one id to two objects, and messages addressed to one are delivered to the other.
- Trigger/effect: objects destroyed after a messenger or ID manager reset (end of mission, load). The table entry of a live object is cleared, so FindObject returns 0 or the wrong object, and network or save messages go to the wrong unit.
- Fix idea: release only when `slot.next == 0xFFFE` (in use), and preferably when `obj` matches. Bounds-check world and id.

<a id="mp-17"></a>
#### MP-17: CMessenger::Send indexes m_streams with an unchecked destination machine

- Where: MessageNet/Message.cpp:507-518, CMessenger::Send (0x10003770)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-17)
- Kind: crash
- Confidence: H
- What: `known` (`Get_ToMacID() < m_numMachines`) is only tested for the broadcast class 3. For classes 0 and 1, `dest = msg->Get_To().machine` is used as given unless it is 0xFF: `m_streams[dest + (!reliable ? m_numMachines : 0)]`. A machine number >= 8 (the game makes 8 worlds, game/scene.cpp:94) indexes past the 16-entry array.
- Trigger/effect: a message whose target id is corrupt or stale (e.g. received from a peer, or set from a dead object). The send pass calls through a wild CNetStream* pointer and the game CTDs.
- Fix idea: `if (dest >= m_numMachines) dest = 0` (or drop the message).

<a id="mp-18"></a>
#### MP-18: CMessenger::Update throws away whole received packets while the queue holds 10000 messages

- Where: MessageNet/Message.cpp:711-773, CMessenger::Update (0x100045a0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-18)
- Kind: corruption (save / network state)
- Confidence: H
- What: `if (m_queue.size() < m_maxQueue) { parse } ... Receive(next)`: when the queue is full, the packet is consumed and dropped without any trace. During a load, every dropped chunk is a lost part of the `.sav`/`.isf` log.
- Trigger/effect: long missions with many queued timed or repeating messages, or a big save being fast-forwarded by Sync. Some objects then come back with missing state. Not observed.
- Fix idea: stop receiving (leave the packet with the transport) until the queue drains, or raise the limit during Sync.

<a id="mp-19"></a>
#### MP-19: Post() re-enters Update() when the queue is full, inside the outer Update's queue walk

- Where: MessageNet/Message.cpp:833, CMessenger::Post (0x10004a90); 776-811, Update (0x100045a0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-19)
- Kind: crash
- Confidence: H
- What: `if (m_queue.size() >= m_maxQueue && (unsigned)Update() >= m_maxQueue) return false;`. A handler that runs from Deliver inside Update and posts a message while the queue is full starts a nested Update. The nested call:
  - resets the write streams (BeginBuffers), losing the outer pass's unsent data;
  - dispatches and erases queue entries, which can include the element the outer `it` points to.
  
  The outer loop then calls `Dequeue(it)` on an erased list node.
- Trigger/effect: only at 10000 queued messages, i.e. heavy scenes or long fast-forwards. The result is a use-after-free in std::list and a CTD.
- Fix idea: guard Update against re-entry (return the queue size without dispatching while already inside it).

<a id="mp-20"></a>
#### MP-20: Messages bigger than an empty 0x3FF-byte stream are silently dropped

- Where: MessageNet/Message.cpp:519-563, CMessenger::Send (0x10003770)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-20)
- Kind: corruption (save / network state)
- Confidence: H
- What: on the second pass (`first == false`), a serialisation error rolls back and returns without sending, logging or setting a flag. The message is lost. The continuation flag 0x800 (used by CSimManNet and the damage messages to split their state) is the only way to send more than 0x3FE bytes. Any other ISaveLoad message that grows past that is simply missing from the `.isf`.
- Trigger/effect: objects with large instant-save state, e.g. long contact or sample lists, reload without it. Not checked per message class.
- Fix idea: log the drop (Trace) and audit the InstantSave messages for their maximum size. Split large ones with 0x800.

<a id="mp-21"></a>
#### MP-21: Exit teardown: ~CMessenger deletes the still-queued messages through vtables of already detached plugins

- Where: MessageNet/MessageNetImpl.h:30-34 (~CDefaultMessenger), Message.cpp:876-904 (CMessenger::Reset / ~CMessenger 0x100057a0)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-21)
- Kind: crash
- Confidence: H
- What: MessageNet.dll is detached after the .act plugins and SimData that it outlives. Its static destructor deletes the messenger, whose Reset calls `msg->ResetFlags()` / `msg->DeleteMe()` for every queued message. These are virtual calls into message classes of sh3.exe and the plugins. Their destructors call IIDManager::ReleaseID, Kernel EngFree, and so on, and their statics have already been destroyed. The ID manager (destroyed after the messenger) is still alive, but the plugins' own globals are not. This is a concrete candidate for GROUNDWORK.md 3's "CTD on exit: MessageNet/ID manager teardown" [F].
- Trigger/effect: quitting the game with messages still queued (e.g. from the main menu after a mission). CTD on exit, sometimes.
- Fix idea: have WinMain clear the default messenger's queue (Reset with the ID manager still set) before returning, or leak the messenger at exit.

<a id="mp-22"></a>
#### MP-22: SIDNet::IsNil has different meanings in the client header and in the DLL (reconstruction hazard)

- Where: MessageNet/IMessageNet.h:66-70 (client inline body `id == 0xFFFF && machine == 0xFF`) vs IDManager.cpp, SIDNet::IsNil (0x100017b0, `id == 0xFFFF || machine == 0xFF`)
- Origin: ours (reconstruction)
- Category: A
- Cause review: ours; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-22)
- Kind: crash (latent)
- Confidence: H
- What: the header's `__declspec(noinline)` in-class bodies exist only to shape the call sites. Today they are calls through `__imp_` (the DLL, OR semantics), so nothing is wrong. Any build that compiles the body instead (a static or non-dllimport build, the planned VS2022 or x86_64 port, a TU with MESSAGENET_EXPORTS confusion) gets AND semantics. Then `{k, 0xFF}` is no longer nil, and FindObject indexes `m_tables[255]` (MP-15).
- Trigger/effect: none in the current builds. A future port would CTD on ids with world 0xFF (RegisterObject returns {0xFFFF, 0xFF}, but SetCrtWorld(invalid) makes {n, 0xFF} possible through user code).
- Fix idea: make the header body `||` (identical to the DLL), or remove the body.

<a id="mp-23"></a>
#### MP-23: CSensorsCtl::UpdateSensors dereferences the unit pointer without the null test UpdateOmniscient has

- Where: Sensors/Sensors.cpp:809-821, CSensorsCtl::UpdateSensors (SH3 0x00519730); compare UpdateOmniscient 0x00519820 (line 837, `if (!u || ...)`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-23)
- Kind: crash
- Confidence: E for the code, H for the trigger
- What: `CUnit* u = h->m_pUnit; if (u == m_pUnit) continue; if (u->m_eType == 105 ...)`. There is no `!u` test, and `h->m_pObjData` (Detect's `obj`) is not tested either. The sibling function does test for null, which suggests that unit entries without a CUnit exist.
- Trigger/effect: a scene unit entry whose holder has no mission record (objects spawned outside the mission tables, mods). CTD every frame for the player's unit while it exists.
- Fix idea: `if (!u || !h->m_pObjData) continue;`.

<a id="mp-24"></a>
#### MP-24: CSensorsCtl::Action and UpdateSensorStates do not test m_pSub, m_pRootUnit or m_pCrew

- Where: Sensors/Sensors.cpp:881-910 Action (0x00519a10); 350-382 UpdateSensorStates (0x005181f0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-24)
- Kind: crash
- Confidence: H (needs a unit hierarchy the stock data does not produce)
- What:
  - `m_pSub = FindCtl(target, 0x2dd99997, true); m_pUnit = m_pSub->m_pUnit;` does not test m_pSub.
  - `m_pRootUnit = IsKindOf(0x775abc28) ? root : 0`, and then every frame reads `m_pRootUnit->m_fVisibility`, `->m_water`, `->m_pCrew->...` and `->m_pTerrain->Intersect`.
- Trigger/effect: a sensors controller on an object that is not under a unit root, or a unit without the sub controller or crew object. This happens with mods that add the controller to ships or aircraft, and causes a CTD when the unit spawns.
- Fix idea: skip the frame (and stay uninitialised) when any of the three is null.

<a id="mp-25"></a>
#### MP-25: Detect has divisions that become inf or NaN and silently switch detection on or off

- Where: Sensors/Sensors.cpp:459 (Normalize of dir), 607-609, 632-634, 655-661, CSensorsCtl::Detect (0x00518700)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry (the degenerate cases are not reached with stock data)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mp-25)
- Kind: wrong behaviour
- Confidence: H (data and weather dependent)
- What:
  - Fog: `/(g_fSensorMoon - g_fSensorLight)` is 0 when the two distances are equal (visibility 0 gives 0/0). It is negative if light +7ac < +7a8: then the factor grows with distance instead of shrinking, and far targets become easier to see.
  - Aspect: `m_fAspect / area * need` with `area = w * top * 0.5`. `w` is 0 for a target heading straight at or away from us when the sim's min width is 0, so the result is -inf and the target is never seen.
  - Range 0 (same position): Normalize(0) gives NaN for dir and bearing.
  - `1.0f / m_fSweepPeriod` with a period of 0 in the data gives always / never.
- Trigger/effect: targets invisible at certain aspects or in dense fog. With the inverted fog interval, distant targets in fog are detected too well. A wrong sensor result, not a crash (x87 exceptions are masked).
- Fix idea: guard each denominator (skip the term when it is <= 0), and clamp w to a small positive minimum.

<a id="mp-26"></a>
#### MP-26: The bearing and elevation arcs are plain [from, to] tests: an arc that crosses 0/360 never matches; the doc calls them blind arcs

- Where: Sensors/Sensors.cpp:556-584, CSensorsCtl::Detect (0x00518700); Menu/RadioReports.cpp:45-49 IsAngleOutside (0x00490860) = `a >= from && a <= to`
- Origin: original (code); the doc docs/mechanics/sensors.md:109-110 is ours
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry (stock data never uses wrapping arcs, so no effect today)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mp-26)
- Kind: wrong behaviour
- Confidence: E for the code, H for the effect (depends on the .sim arc data)
- What:
  - Detect needs the target's elevation and bearing to be *inside* at least one of the sensor's arcs. The function name "IsAngleOutside" is misleading, and the doc copied it ("outside at least one of the sensor's blind ... arcs").
  - The test has no wrap-around, unlike IsAngleBetween. An arc given as from > to (e.g. 270..90 through the bow), or an elevation arc around 0° expressed as 350..10, never matches.
  - A sensor with no arcs never detects (`if (nAspect <= 0) continue;`).
- Trigger/effect: a sensor whose data uses wrapping arcs is blind in that whole sector. Stock data presumably splits them; mods may not.
- Fix idea: use IsAngleBetween (wrap-aware) for the arcs. Correct the doc wording.

<a id="mp-27"></a>
#### MP-27: Detect reports 0 as the contact's speed for every target that is not a submarine (could not settle the effect)

- Where: Sensors/Sensors.cpp:485-496 and 794-799, CSensorsCtl::Detect (0x00518700); compare UpdateOmniscient (0x00519820, `u->m_fSpeed`) and Mission/CampaignRadioMessages.cpp:500/522
- Origin: original
- Category: B
- Cause review: not a bug; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-27)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#mp-27)
- Kind: wrong behaviour
- Confidence: H
- What: `speed` is only filled for `targetSub` (class 0x2dd99997). Ships and aircraft are reported with 0 in the 6th UpdateContact argument (stored as `m_samples[0].m_fRange` by MisContacts.cpp:342; the field names there look swapped). The other report paths pass the unit's real speed. Unrelated, but found next to it: CampaignRadioMessages.cpp:542 passes `(m_fSpeed, m_fHeading)` where lines 500 and 522 of the same file pass `(m_fHeading, m_fSpeed)` (Mission module, outside this assignment).
- Trigger/effect: whatever reads that sample field gets 0 for sensor-detected ships. I found no reader in the time available, so it may be dead data.
- Fix idea: find the readers of ContactSample +0x34/+0x38 first. If one exists, pass the unit speed for every target.

<a id="mp-28"></a>
#### MP-28: Missing null tests in the session page's failure paths

- Where: Multiplayer/PageNetSession.cpp:226-228 PollLobby (0x1000cad0: `if (!cn || ...) cn->GetDisconnectReason(...)`); 784 Leave case 7 (`l->Refresh(1)`), 817 Leave case 9 (`GetLobby(m)->Refresh(1)`) (0x1000df40); 845 Request5 (`r->GetState()` with r possibly 0, 0x1000e4b0); 931-932 Request6 (`pl->GetDesc()`, 0x1000e860); Pages.h:476-482 CPageBase::GetMaster (QueryPlayers() unchecked)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-28)
- Kind: crash
- Confidence: E for the code, H for reachability (normally the client and lobby exist in these states)
- What: each path dereferences a pointer whose null value the same function (or the neighbouring states) test elsewhere. PollLobby's failure branch is entered precisely when `cn` may be null.
- Trigger/effect: a client released, or a lobby that failed to be created, while the page is in that state. For example, hosting through ubi.com without a remote lobby object (our GameServiceSDK stub) reaches Request5's `r->GetState()`. The result is a CTD instead of returning to the menu.
- Fix idea: add the tests (treat null as "connection lost": SetB(0x1393) and leave).

<a id="mp-101"></a>
#### MP-101: OnReceive_PlayerLeft frees the library client from inside the library's own callback

- Where: Multiplayer/Client.cpp:759-760, CClient::OnReceive_PlayerLeft (MULTIPLAYER 0x10001920). Caller: GameService/Source/GameClient.cpp:398-406, CGameClient::OnPlayerLeft (0x10036280)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-101)
- Kind: crash
- Confidence: E (path), H (frequency)
- What: `if (m_Players[i].m_bMaster) Disconnect();` runs ReleaseGameClient(m_pClient) while the call is still inside CGameClient::OnPlayerLeft. That function then does `m_Players.RemoveById(id)` on the freed object, and Process() keeps reading TCP messages through `this`.
- Trigger/effect: the session host leaves (from the lobby, while loading, or in game). This is a use-after-free in every remaining client: CTD or heap corruption.
- Fix idea: in the callback, only set a "host left" flag; Disconnect() in CClient::Action after Process() returns.

<a id="mp-102"></a>
#### MP-102: The start-of-game player count from the network is not bounded (stack and heap overflow)

- Where: Multiplayer/Client.cpp:1105-1112 SStartInfo::Serialize (0x10002350); 1212-1238 CClient::OnStartGame (0x10002840)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-102)
- Kind: crash / corruption (memory)
- Confidence: E
- What: `for (i = 0; i < m_nPlayers; i++) m_Players[i].Serialize(s);`. m_nPlayers is 16 bits from the 0x65 message, and m_Players[8] is a stack local; only `size > 0x400` is checked, which allows about 30 entries. OnStartGame then copies into the client's m_Players[8]. If the local id is not in the list, k reaches n, so n == 8 writes m_Players[8] (over m_nPlayers).
- Trigger/effect: a damaged or malicious 0x65 message from the LAN host overflows the stack or the CClient object. CTD.
- Fix idea: reject m_nPlayers > 8; clamp k.

<a id="mp-103"></a>
#### MP-103: CMPStream::ReadString writes up to 256 bytes into the 17-byte player name

- Where: Multiplayer/FileTransfer.cpp:299-309, CMPStream::ReadString (0x10003960); reached from SessionInfo.cpp:66-74 SPlayerId::Serialize (0x1000a7b0) through OnStartGame
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-103)
- Kind: crash / corruption (memory)
- Confidence: E
- What: `len = buffer[pos]` (0..255), then `ReadBytes(s, len); s[len] = 0;`. There is no size parameter, and SPlayerId::m_Name is char[0x11]. This is the same defect as the KNOWN sh3.exe NetStream.h ReadString, but a separate function in Multiplayer.act.
- Trigger/effect: a 0x65 message with a long player name overflows the stack local SStartInfo. CTD or a hijacked stack.
- Fix idea: add a destination-size argument.

<a id="mp-104"></a>
#### MP-104: OnDeleteBarrier clears m_Barriers[id] with an unchecked or uninitialised id on a bad message

- Where: Multiplayer/Client.cpp:1288-1299, CClient::OnDeleteBarrier (0x10002bd0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-104)
- Kind: corruption (memory)
- Confidence: E
- What: on the read-failure path, the code runs `Trace(...); m_Barriers[id].Clear();` before the `id >= CLIENT_BARRIERS` test. `id` is uninitialised (first read failed) or any 32-bit peer value (second read failed).
- Trigger/effect: a short or damaged 0x67 message writes 0x2c zero bytes at an arbitrary offset. Heap corruption or CTD.
- Fix idea: test the range and the read success first; drop the Clear on the failure path.

<a id="mp-105"></a>
#### MP-105: OnReceive_PlayerPing stores through m_Players[-1] for an unknown id

- Where: Multiplayer/Client.cpp:825-832, CClient::OnReceive_PlayerPing (0x10001bd0)
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-105)
- Kind: corruption (memory)
- Confidence: E
- What: `if (i < 0) Trace(...); m_Players[i].m_nPing = ping;` has no return. Index -1 lands on CClient+0x98 = m_Barriers[1].m_nSources (1.4b 0x10001c1c).
- Trigger/effect: a ping for a player who already left overwrites barrier 1's source count with the ping value; the next source added to barrier 1 is then written that many slots in, past its 8-slot array (unbounded in 1.4b, 0x10002b74): object/heap corruption.
- Fix idea: return after the Trace.

<a id="mp-106"></a>
#### MP-106: Barrier waits: release depends on self-delivery and a valid clock; no timeout (could not settle)

- Where: Multiplayer/Client.cpp:988-1001 IsBarrierSet (0x10002040), 1161-1172 SetBarrier (0x10002600), 1244-1259 OnTimeout (0x100029b0), 1262-1285 OnSetBarrier (0x10002ab0). Caller: SH3/Pages/PageGame.cpp:563-566 (`while (barrier->Wait(1)) mp->Action(0);`)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-106)
- Kind: hang
- Confidence: H
- What:
  - The host does not count itself when it reaches a barrier. It relies on receiving its own 0x66 broadcast, and its m_bSet is only cleared by receiving its own 0x67.
  - The release time (`host clock + 1500`) is compared with m_nTime, which is 0 whenever GetTime() fails.
  - A peer that crashes is removed only by the library's 120 s silence timeout.
  - The PageGame loop has no timeout and no cancel.
- Trigger/effect: the MP load screen freezes, either indefinitely or for about 120 s.
- Fix idea: count the host locally, give up after N seconds, and treat a lost clock as released.

<a id="mp-107"></a>
#### MP-107: The client's message queue and the game-service library are used from two threads without the mutex

- Where: Multiplayer/Client.cpp:1076-1093 AddMessage (0x10002250), 927-968 Receive (0x10001eb0), 971-983 OnData (0x10001fd0), 597-603 OnSend (0x10001440), 1321-1336 Action (0x10002d30); Master.cpp ThreadProc/Action
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-107)
- Kind: crash / corruption (memory)
- Confidence: H
- What: during MP loading (StartThread/StopThread around LoadGame, PageGame.cpp:526-561), the worker thread runs Process() under the mutex. Meanwhile the game thread uses the same client through the messenger without the mutex: Update reads via OnData, Flush writes via OnSend. The page calls are unlocked too. Neither the singly linked queue nor the library is locked.
- Trigger/effect: a messenger pump or flush during the MP load (a Post on a full queue runs Update; barrier traffic) corrupts the queue links or the library buffers. CTD or lost messages.
- Fix idea: take the master's mutex in OnData/OnSend/Receive/AddMessage.

<a id="mp-108"></a>
#### MP-108: CFileMessage::OnReceive uses the peer-supplied file name as a path (traversal, delete/overwrite)

- Where: Multiplayer/FileTransfer.cpp:469-492 CFileMessage::OnReceive (0x10004780); 366-412 Serialize (0x10003f50)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-108)
- Kind: corruption (data)
- Confidence: E
- What: `sprintf(m_Path, "%s/%s", GetUserPath(), m_Name)` (or BuildPath), then RemoveFile(m_Path) and WriteBinaryFile(m_Path, ..., true). m_Name comes from the network, and `..\` and absolute names are not rejected.
- Trigger/effect: any LAN peer in the session can delete or replace any file the game can write.
- Fix idea: accept only the expected names (Data/Cfg/PlayerSettings.cfg, Data/Cfg/themap.map).

<a id="mp-109"></a>
#### MP-109: BuildPath walks before the name when it has no '.'

- Where: Multiplayer/FileTransfer.cpp:59-82, BuildPath (0x10002e20)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-109)
- Kind: crash
- Confidence: E
- What: `while (name[len] != '.') len--;` has no lower bound. For a name without a dot, len wraps around, the scan reads backwards through memory, and `strncpy` into s_Path[0x500] copies a huge length. The NULL return is not tested (`strcpy(m_Path, BuildPath(...))`).
- Trigger/effect: a file message with an extensionless (or empty) name crashes the receiver. The sub-agent could not settle whether ordinary data packets also take the "first packet" path with an empty name (that would crash every exchange, which evidently did not happen in 1.4b). It needs a runtime check.
- Fix idea: stop at index 0; test the result.

<a id="mp-110"></a>
#### MP-110: File chunk receive writes `len` bytes even when the read failed; possible overflow of buf[0x400]

- Where: Multiplayer/FileTransfer.cpp:397-404, CFileMessage::Serialize (receive branch)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-110)
- Kind: corruption (data) / crash
- Confidence: E (garbage write), H (overflow)
- What: `SerializeBytes(s, buf, len); WriteBinaryFile(m_Path, buf, len, true);`. The read result is ignored. len is 16 bits from the peer, and buf is 0x400 bytes, limited only by the packet size.
- Trigger/effect: a truncated packet makes PlayerSettings<n>.cfg / themap.map corrupt. A malicious peer can overflow the stack.
- Fix idea: clamp len to sizeof(buf) and to the bytes left; write only when the read succeeded.

<a id="mp-111"></a>
#### MP-111: OnFile/SetStatus index the per-file slot vector with an unchecked machine number

- Where: Multiplayer/FileTransfer.cpp:426-450 CGSDownload::OnFile (0x10004190), 415-421 SetStatus (0x10004100)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-111)
- Kind: corruption (memory)
- Confidence: E (code), H (trigger)
- What: `(*e)[msg->m_ID.machine]` and `SetStatus(m_Name, m_From.machine, ...)` are not checked against e->size(). An out-of-range world gives a nil id with machine 0xFF, so `(*e)[255]`.
- Trigger/effect: a bad machine byte, or a slot at or above the player count, writes past the vector. Heap corruption.
- Fix idea: bounds-check the slot.

<a id="mp-112"></a>
#### MP-112: The download manager is found by ID and cast without a type check; its released ID can be reused

- Where: Multiplayer/FileTransfer.cpp:453-464 OnSend (0x10004720), 469-492 OnReceive (0x10004780), 544-556 SendFile (0x10004b90), 630-640 ~CGSDownload (0x100050a0)
- Origin: unclear (the SendFile part may be ours; check against 0x10004b90)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-112)
- Kind: crash / corruption (memory)
- Confidence: H
- What:
  - `static_cast<CGSDownload *>(FindObject(m_Owner))` has no type check, and m_Owner can come from the network (see MP-15).
  - The manager is deleted (its ID released) while repeating file messages may still be queued.
  - SendFile does `msg->m_ID = RegisterObject(this)` with `this` = the manager, not the message. This registers an extra ID that dangles after ~CGSDownload.
- Trigger/effect: the manager is deleted while a transfer is queued (a peer left, the load was aborted), then another object reuses the slot. CTD on the next OnSend.
- Fix idea: check GetObjectType() == 0x1F6 before the cast; cancel the pending file messages in the destructor.

<a id="mp-113"></a>
#### MP-113: CLobbyLan leaves m_nSocket uninitialised when Init or Login fails; the destructor closes a random handle

- Where: Multiplayer/LobbyLan.cpp:185-197 CLobbyLan::CLobbyLan (0x10007430), 218-223 ~CLobbyLan (0x100075b0), 121-125 Process (0x10006e40)
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-113)
- Kind: corruption (handle)
- Confidence: E (code), H (effect)
- What: the 5004 and 5005 early returns happen before `m_nSocket = socket(...)`. Process then calls recvfrom on the stale value, and the destructor runs `closesocket(m_nSocket)` on heap garbage.
- Trigger/effect: hosting through ubi.com when the router login fails. That is now always the case, if the page gets that far with the stub. It can close an unrelated live socket.
- Fix idea: set `m_nSocket = -1` first.

<a id="mp-114"></a>
#### MP-114: CLobbyRemote: uninitialised socket on early exits, unchecked fopen, leaked WinINet handle, synchronous download

- Where: Multiplayer/LobbyRemote.cpp:515-551 CLobbyRemote::CLobbyRemote (0x10006510), 181-211 Download (0x10005460), 561-574 ~CLobbyRemote (0x10006810)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-114)
- Kind: crash / hang / leak
- Confidence: E
- What:
  - `ini == 0` and the error-5000 exit leave m_nSocket unset.
  - `FILE *f = fopen(path, "w")` is not checked before fwrite/fclose.
  - The InternetOpenUrlA handle is never closed.
  - The HTTP download to the defunct gsconnect.ubisoft.com runs synchronously on the game thread, with no timeout.
- Trigger/effect: opening the ubi.com page gives a CTD with an unwritable data folder, or a UI freeze for the WinINet timeout.
- Fix idea: initialise the socket, test fopen, close the handle; skip the download in the stub build.

<a id="mp-115"></a>
#### MP-115: StartLan overwrites m_pLan without releasing the previous helper lobby

- Where: Multiplayer/LobbyRemote.cpp:367-376, CLobbyRemote::StartLan (0x10005b00)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-115)
- Kind: leak
- Confidence: E (code), H (trigger)
- What: `m_pLan = new CLobbyLan(...)` does not check for an existing helper. The old one (its login, and its UDP socket on game port - 3) leaks, and the new bind fails.
- Trigger/effect: hosting again before Action has deleted the old helper. A socket and memory leak, and the second host's session cannot be pinged.
- Fix idea: delete the existing helper first.

<a id="mp-116"></a>
#### MP-116: OnSetBarrier: m_Sources[8] has no bound on m_nSources

- Where: Multiplayer/Client.cpp:1275-1283, CClient::OnSetBarrier (0x10002ab0)
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-116)
- Kind: corruption (memory)
- Confidence: H
- What: `m_Sources[m_nSources++] = from;` after only a duplicate test. Ids are not checked against the player list.
- Trigger/effect: players leaving and rejoining (new ids), or forged ids, overflow the barrier table. Early releases or hangs.
- Fix idea: ignore senders not in m_Players; cap at 8.

<a id="mp-117"></a>
#### MP-117: Unbounded strcpy of library or server strings into fixed client fields

- Where: Multiplayer/Client.cpp:718-728 OnConnect (0x10001810), 731-743 OnReceive_NewPlayer (0x10001890), 807-815 OnReceive_SessionInfo (0x10001b60); LobbyRemote.cpp:593-623 OnSession (0x10006a40), 218-219 Login
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-117)
- Kind: corruption (memory)
- Confidence: H (depends on the lengths GSPacker unpacks; the GameService review found its unpacking bounded per field, but the field sizes differ)
- What: strcpy into m_Name[0x11], m_Session.m_Name[0x21] and m_Packed[0x80], and in OnSession into rs.m_szName/m_szHost (0x24), m_szVersion (0x21) and m_szInfo (0x23). Login does `strncpy(m_szUser, user, 0x10)` with no terminator.
- Trigger/effect: long player or session names overflow into neighbouring members.
- Fix idea: bounded copies with termination.

<a id="mp-118"></a>
#### MP-118: Received 0x64 messages pile up without limit while the messenger does not pump the client

- Where: Multiplayer/Client.cpp:1076-1093, CClient::AddMessage (0x10002250)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-118)
- Kind: leak
- Confidence: H
- What: each user message is copied to the heap and queued. The queue is drained only by OnData, which runs only when the messenger's transport reads the client. There is no cap.
- Trigger/effect: memory grows during long lobby or loading phases while peers send traffic.
- Fix idea: cap the queue, or drop messages while no transport consumes them.

<a id="mp-201"></a>
#### MP-119: CMessenger::Post leaks a message it refuses because the queue stays full

- Where: MessageNet/Message.cpp CMessenger::Post (MESSAGENET 0x10004a90)
- Origin: original (found 2026-12-19 by the leak sweep)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-119)
- Kind: leak
- Confidence: E
- What: Post returns false without msg->DeleteMe() when the queue is still full after its nested Update; every caller posts `new X` and forgets the pointer. The `!m_transport` path just above does delete.
- Trigger/effect: the message queue still holding 10000 messages after Post's own Update (a stalled multiplayer session, the load fast-forward); 40-200 bytes per refused message while the queue is stalled.
- Fix idea: MessageNet/Message.cpp, gated by [Stability] Enabled: DeleteMe() before returning false (DeleteMe keeps static and 0x80-flagged messages).

#### MP-120: Master::Action waits on and releases a NULL mutex every frame outside a multiplayer session

- Where: Multiplayer/Master.cpp Master::Action (MULTIPLAYER 0x10007ee0)
- Origin: original (found 2026-12-19 from an Application Verifier stop in the user's x86 and x64 runs)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-120)
- Kind: wrong
- Confidence: E
- What: Action calls WaitForSingleObject(m_hMutex, INFINITE) and ReleaseMutex(m_hMutex) unconditionally (1.4b 0x10007ee4: `mov eax,[esi+0x2058]; push -1; push eax; call WaitForSingleObject`); the mutex is created only when a session starts, so outside one both calls get a NULL handle.
- Trigger/effect: every frame of every game outside a multiplayer session (single player, the menus); both calls fail with ERROR_INVALID_HANDLE and nothing else happens, but Application Verifier (Handles check) stops the process on the first frame (stop 0x303, NULL handle).
- Fix idea: Multiplayer/Master.cpp, gated by [Stability] Enabled: wait and release only when m_hMutex is set.

#### MP-201: The server log formats user text three times (format-string crash)

- Where: Multiplayer/GameService/Source/GameServer.cpp:226-236 CGameServer::Log (0x10039ea0); GSTrace.cpp:85-91 STraceLog::Error (0x10041510)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-201)
- Kind: crash
- Confidence: E (path), H (whether the game's text fields accept '%')
- What: Log does `vsprintf(buf, fmt, args)`, then `m_Trace.Error(buf)`. Error does `vsprintf(m_Buf, fmt)` with no arguments, then GSLog(m_Buf) formats it again. A '%' in a session name, description or player name is therefore read as a format directive. Error runs even when tracing is off.
- Trigger/effect: the host creates a session, or a player joins, with a name like "%s%s". The host CTDs ("%n" writes to memory).
- Fix idea: `Error("%s", buf)` and `GSLog("%s", m_Buf)`.

<a id="mp-202"></a>
#### MP-202: Off-by-one bounds in the server's player table and result list (latent)

- Where: Multiplayer/GameService/Source/GSRegistry.cpp:300-310 CGSPlayerTable::Add (0x100451a0); GameServer.cpp:49 TGSList<T>::Get (inline)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-202)
- Kind: corruption (memory)
- Confidence: E (defect), H (reachability)
- What: `if (m_nCount > 8) return 0;` then `m_Players[m_nCount]`. At count 8 this writes m_Players[8], which is CGameServer+0x187C (the lock flags). Get tests `i <= m_nCount`.
- Trigger/effect: only if the connection counter and the table count drift apart (the code logs such an assertion, so drift was expected). Lock-state corruption, then a crash.
- Fix idea: test `>= 8` in Add and `< m_nCount` in Get.

<a id="mp-203"></a>
#### MP-203: A bad TCP length word stalls the client forever and suppresses its own timeout

- Where: Multiplayer/GameService/Source/GameClient.cpp:1199-1238 Poll_ReadTCPMessages (0x10037ef0); GSMessage.cpp:142 CStaticMessage::ReadMsg (0x1003ed50); GameClient.cpp:1290 Process (0x10038140)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-203)
- Kind: hang
- Confidence: H
- What: ReadMsg's "wait for more data" test (`len > size`) runs before its `len > 0x1000` sanity check. With a length word above about 10000, the FIFO fills and every frame returns GSERR_NOMEM. Process then returns early: no UDP, no pings, no PollTimeout.
- Trigger/effect: a corrupt stream freezes the session, and the client never disconnects.
- Fix idea: run the sanity checks first; disconnect on FIFO overflow.

<a id="mp-204"></a>
#### MP-204: LAN session replies with absurd player counts pass the check

- Where: Multiplayer/GameService/Source/GSSession.cpp:111-122 CGSSession::Pack (read); GameLobbyLan.cpp:178 OnSession
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-204)
- Kind: wrong behaviour (possible out-of-bounds use further on)
- Confidence: H
- What: `int n = m_nCountA + m_nCountB; if (n > 8) return -3;` adds network uint32 values. For example A=5 and B=0xFFFFFFFF passes.
- Trigger/effect: any LAN reply can put player counts of about 4 billion into the lobby list and the UI.
- Fix idea: check each count against 8.

<a id="mp-205"></a>
#### MP-205: When the LAN list is full, a 65th session is re-announced every second

- Where: Multiplayer/GameService/Source/GameLobbyLan.cpp:192-201, GameLobbyLan::OnSession
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-205)
- Kind: leak / wrong behaviour
- Confidence: H
- What: NotifyNew runs before list->Add, which fails at 64 sessions. The session gets a new id on every seek reply.
- Trigger/effect: duplicate entries pile up in the page's m_Sessions.
- Fix idea: Add first, notify only on success.

<a id="mp-206"></a>
#### MP-206: Joining a LAN session blocks the game thread in connect()

- Where: Multiplayer/GameService/Source/GameClient.cpp:616-640 CGameClient::Connect (0x100368f0); GSAddress.cpp Resolve
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-206)
- Kind: hang (temporary)
- Confidence: H
- What: the socket is blocking during `connect()` and is set non-blocking only afterwards. gethostbyname may also block.
- Trigger/effect: joining a stale or unreachable entry freezes the game for about 21 s.
- Fix idea: set the socket non-blocking first and poll for completion.

<a id="mp-207"></a>
#### MP-207: CGSSocket::Open keeps a closed handle after a bind failure

- Where: Multiplayer/GameService/Source/GSSocket.cpp:241-245, CGSSocket::Open (0x1003e230)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-207)
- Kind: corruption (handle)
- Confidence: H (latent)
- What: `closesocket(s)` leaves `m_hSocket == s`. A later Close could close a reused handle number. Today's callers are gated on m_bOpen.
- Trigger/effect: latent.
- Fix idea: set INVALID_SOCKET after the close.

<a id="mp-208"></a>
#### MP-208: The link service reports a disconnect twice and treats a full send buffer as a disconnect (ubi.com path)

- Where: Multiplayer/GameService/Source/GSLink.cpp, CGSLinkService::KeepAlive / Send
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#mp-208)
- Kind: wrong behaviour
- Confidence: H (unreachable with the SDK stub)
- What: when Send fails it already calls OnDisconnect and Disconnect, and KeepAlive calls OnDisconnect again. WSAEWOULDBLOCK and partial sends are treated as a broken link.
- Trigger/effect: double disconnect callbacks; spurious disconnects.
- Fix idea: return after a failed Send; queue unsent data.

### SH3Collisions / EnvSim / controllers (COL)

<a id="col-01"></a>
#### COL-01: A received ammunition-damage message crashes when the shooter is gone or the ship has no zones or body

- Where: SH3Collisions/ColisionableObject.cpp:1065-1083, ColisionableObject::HandleMessage (SH3COLLISIONS 0x100041e0), into ApplyDamage (0x10003d60) line 919
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-01)
- Kind: crash
- Confidence: E (the path), H (how often the shooter is missing)
- What: for message 0x50, `s_NetHit.m_pSource = m_pBody->FindShooter(...)`; if the result is 0, `m_pAmmo = 0`, and the same happens when the shooter's object has no AmmoDamageInfo sub-object. ApplyDamage is then called with ammo == 0 and runs `ammo->Randomize()` first, writing through NULL. Also `m_pBody->FindShooter` has no test of m_pBody ("no hydro controller" is only logged in Start), and `((CZonesCtrl *)m_pZones)->FindNearest(...)` (line 1065) runs with m_pZones == 0 for a ship without SH3ZonesCtrl (FindNearest then reads this->m_n30), or with m_n30 still 0.
- Trigger/effect: multiplayer only. The hit is replayed on the receiving machine. If the shell or charge that fired it is already gone there (it exploded locally, or the latency is long), the receiving machine crashes to desktop.
- Fix idea: if m_pAmmo or m_pBody is null, ignore the message, or replay it with g_DefaultAmmoInfo. Test m_pZones before FindNearest, and m_n30 inside it.

<a id="col-02"></a>
#### COL-02: SH3ColManager::Explode can pass a null AmmoDamageInfo or a null shooter into ApplyDamage

- Where: SH3Collisions/SH3ColManager.cpp:1067-1083 and 1113, SH3ColManager::Explode (SH3COLLISIONS 0x1000d2a0); ColisionableObject.cpp:919 and 976-986, ApplyDamage (0x10003d60)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-02)
- Kind: crash
- Confidence: H
- What: `info` stays 0 in three cases: the ammo is a sim projectile (class 0x3689B344; the local name EXPLOSSIVE_CLASSID and its comment "Explossive.cpp" are wrong, Sim/Amun.h calls this class SIMAMMO_CLASSID) whose object has no AmmoDamageInfo; the ammo is of neither class (`goto noinfo`); or the AmmoDamageInfo lookup fails. Both `target->ApplyDamage(info, ...)` and the area loop then call `ammo->Randomize()` on NULL. Separately, when `ammo` is a plain AmmoDamageInfo (expl == 0) with m_n34 != 1, `net` stays true and ApplyDamage dereferences `expl->m_pCrew` and `expl->GetNetID()`.
- Trigger/effect: a modded shell, depth charge or torpedo without an AmmoDamageInfo, or another DLL that calls Explode with a bare AmmoDamageInfo, gives a CTD at the moment of the explosion.
- Fix idea: at the top of ApplyDamage, return if ammo is 0. Test expl before the `net` block.

<a id="col-03"></a>
#### COL-03: An Explossive object deletes itself immediately, inside the scene traversal (possible chain-explosion CTD)

- Where: SH3Collisions/Explossive.cpp:192-197, CExplossive::Explode (SH3COLLISIONS 0x10008290); called from OnHit/OnImpact (0x100085a0/0x100085d0), which come from SH3ColManager::Explode (SH3ColManager.cpp:1121) and SH3ColManager::Action (line 1218)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-03)
- Kind: crash
- Confidence: H
- What: `obj->parent->RemoveChild(obj, false, true)` removes and deletes the hit object now. Every other in-game removal in this module uses the deferred form (`RemoveChild(obj, true, true)`: DamageEffects, ColisionableObject, Debris). The call usually comes from a projectile's Action, and that runs inside the parent's child loop of sObject::Action (Kernel/Object.cpp:629-632), which keeps `next = o->sibling`. If the exploding object is that saved sibling, the loop then calls Action on freed memory. The deleted object also takes its CExplossive (the `this` of the running Explode) with it. Explode is also recursive through mgr->Explode, so one explosive's blast can delete several objects inside the same traversal.
- Trigger/effect: a shell or depth charge hits an explosive scene object (mine, barrel) that follows it in the parent's child list. The heap gets corrupted or the game crashes, depending on what reuses the block. This may be related to GWX's "depth charge self-destruction CTD", but I could not confirm that.
- Fix idea: use `RemoveChild(obj, true, true)`, which the Kernel applies after the traversal, and keep `RemoveObject` from the cell grid.

<a id="col-04"></a>
#### COL-04: Loading a save made with other zone data overflows the zone-state array

- Where: SH3Collisions/DamageMessages.cpp:202-239, CSaveDamageMessage::Serialize (SH3COLLISIONS 0x100161e0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-04)
- Kind: corruption (save/memory)
- Confidence: E (the code), H (how often the trigger happens)
- What: in read mode, `*cur` (the start zone) and then `count` are read from the stream, which replaces the locally computed `GetZoneCount() - *cur`. The loop then writes 9 ints per zone into `de->m_pZones->m_pStates[*cur]` for `i < count`, with no bound against the object's real zone count and no test of a negative start.
- Trigger/effect: a career save written before a mod changed a ship's .zon zones, or a damaged save, is loaded. The writes go past the CZoneState array (0x68 bytes each), which corrupts the heap and gives a crash or random damage states. This is a likely CTD for mod users who swap zone files between saves.
- Fix idea: when reading, clamp count to GetZoneCount() - *cur and skip the extra records. Reject *cur < 0 or *cur > GetZoneCount().

<a id="col-05"></a>
#### COL-05: The per-zone network buffer is sized with an 8-bit count

- Where: SH3Collisions/DamageEffects.cpp:846 (Action 0x10006b30: `SetStates((unsigned char)n)`), 788-791 (Flood 0x10006870), 775 (`msg->m_nType = (unsigned char)i`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-05)
- Kind: corruption (memory)
- Confidence: E (the code), H (whether any model has 256 or more zones)
- What: m_pStates gets `(n & 0xFF) * 3` bytes. Flood writes `m_pStates[(i & 0xFF) * 3]` whenever `(unsigned char)i <= 0x7F`, so for n = 256..383 the buffer is 0..381 bytes and the writes reach byte 383: a heap overflow (n = 256 allocates 0 bytes). The cargo-explosion message also sends `(unsigned char)i`, so on the other machines the wrong zone explodes when i > 255.
- Trigger/effect: a model with 256 or more damage zones (big modded ships). The damage state replication corrupts the heap.
- Fix idea: cap the replicated zones at 255 (or 128) and allocate for that cap. Never truncate n.

<a id="col-06"></a>
#### COL-06: A received damage-state message can be read into a buffer sized for the local zone count

- Where: SH3Collisions/DamageMessages.cpp:139-153, CDamageMessage::Serialize (SH3COLLISIONS 0x10015ea0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-06)
- Kind: corruption (memory)
- Confidence: H
- What: `SerializeByte(&m_nStates)` takes the sender's count, but the buffer is only (re)allocated when m_pStates is null. If the receiving object is the DamageEffects' own CDamageMessage base (its m_pStates was allocated in Action for the local count), a larger remote count writes past the buffer. I could not confirm from MessageNet whether incoming 0x4A messages land in the registered object or in a creator-made copy. OnReceive's `i < m_nStates` bound protects only the zones.
- Trigger/effect: multiplayer with different zone data on the two machines (mod mismatch). Heap corruption.
- Fix idea: if the received count differs from the allocated one, reallocate, or read the extra bytes into a scratch buffer.

<a id="col-07"></a>
#### COL-07: DamageEffects can delete itself inside Action(0), and three callers keep using `this`

- Where: SH3Collisions/DamageEffects.cpp:828-832 (Action 0x10006b30: `sAutoList::Remove(); sRefTarget::DeleteMe(); return;`); callers HandleMessage 0x100066c0 (lines 695-698 and then 724: `m_pZones->GetZoneCount()`), CDamageMessage::OnReceive 0x10005e60 (lines 529-533), and DamageMessages.cpp:197-207 CSaveDamageMessage::Serialize (`de->Action(0)`, then `de->m_pZones`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-07)
- Kind: crash
- Confidence: H
- What: on its first tick, Action deletes the controller when the object has no SH3ZonesCtrl, or when g_pZonesProps is null (Zones.cfg missing or empty). The network and save paths call Action(0) to start the controller and then read members of the freed object. CSaveDamageMessage::Serialize does test `m_bStarted` afterwards, but it reads that flag from the freed block.
- Trigger/effect: a damage or save message for an object whose DamageEffects cannot start: a missing Zones.cfg, or a part without zones (for example, created by Debris). Use-after-free.
- Fix idea: make Action return a status, or do the start-up checks before deleting and let the callers test them. Add a refcount around the call.

<a id="col-08"></a>
#### COL-08: Zone type indices and the shared zone properties are used without checks (Zones.cfg / .zon data)

- Where: SH3Collisions/DamageEffects.cpp:763, 1034, 1057, 1067, 1128, 1177, 1212 (Flood, GetTimeToSink, GetType, GetFlood, LinkTo, Update, LinkZones 0x100077f0); ColisionableObject.cpp:185-189 (CheckZone 0x100017b0), 617 (ZoneDamage 0x10002bd0), 951/954 (ApplyDamage); SH3ZonesCtrl.cpp:701-709 (UpdateZones 0x1000fda0); SH3CollisionEffects.cpp:257 (OnCollision 0x10009c60: `*(float *)((char *)g_pZonesProps + 0x44)`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-08)
- Kind: crash
- Confidence: E (the paths), H (the data)
- What: (a) `ZPROPS->m_pTypes[zone->m_nType]` is indexed directly everywhere. The only range check is UpdateZones' `max <= type` (line 702): negative types other than -1 pass it, and type -1 zones are removed only while CZonesCtrlClass is switched off. The check also runs only when g_pZonesProps exists, and only per zone inside the loop, after LinkZones (line 708) has already compared and indexed the types of the other zones (z->LinkTo -> m_pTypes[z type], DamageEffects.cpp:1128). (b) When Data\Zones.cfg is missing or its [Zones List] is empty, CZonesPropsData returns without creating g_pZonesProps (SH3ZonesProps.cpp:377). Then UpdateZones -> LinkZones dereferences ZPROPS (null) at load, OnCollision reads null+0x44 at the first ship collision, and CheckZone reads props->m_pTypes through a null m_pProps.
- Trigger/effect: a broken or edited Zones.cfg, or a .zon file with a bad type ID, crashes the game to desktop at mission load or at the first hit. GWX lists a "zone file correction CTD prevention"; this is the likely class of bug it covers.
- Fix idea: validate every zone type once after loading (0 <= type < m_nTypes, otherwise the Default type) before any linking. Test g_pZonesProps in UpdateZones/LinkZones/OnCollision.

<a id="col-09"></a>
#### COL-09: CZonesCtrl::Load's report of removed zones overflows two fixed buffers

- Where: SH3Collisions/SH3ZonesCtrl.h:120-128 (CZoneCollector: m_nBoxIdx[64], m_nSphereIdx[64]); SH3ZonesCtrl.cpp:539-548 (Report 0x1000f6f0), 638-654 (CZonesCtrl::Load 0x1000fa30)
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-09)
- Kind: crash (stack corruption)
- Confidence: E
- What: Report stores one index per bad zone with no bound (64 each). Load then builds the log line with `sprintf(text, "On object %s were removed", name)` and one `"%d, "` per zone into `char text[256]` with strcat/sprintf, again unbounded. With more than about 35 removed zones, or a long object name, it overflows the stack buffer. With more than 64 of either kind, the collector itself (a stack local) overflows.
- Trigger/effect: a model whose zone file has many zones without a type (a common result of a bad .zon edit) crashes at mission load while writing the log.
- Fix idea: bound the collector (count but stop storing at 64), and build the text with _snprintf and a running length.

<a id="col-10"></a>
#### COL-10: Validate's bad-box report reads the sphere array out of bounds (crash consequence of a KNOWN bug)

- Where: SH3Collisions/SH3ZonesCtrl.cpp:141-145, CZonesMesh::Validate (SH3COLLISIONS 0x1000e260) -> CZoneCollector::Report (0x1000f6f0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-10)
- Kind: crash
- Confidence: E
- What: a box with out-of-range coordinates is reported as `&m_pSpheres[i]` (i = the box index). Report then reads `zone->m_nShape` from that address and computes an index from it. When the model has fewer spheres than i (often none: m_pSpheres == NULL), this reads past the sphere array or at NULL + i*0x2C + 4.
- Trigger/effect: a zone file with a box coordinate beyond +-1e6 (a typical corrupt-edit value) on a model with few or no spheres crashes at load.
- Fix idea: report `&m_pBoxes[i]`.

<a id="col-11"></a>
#### COL-11: Bad Zones.cfg values produce inf/NaN damage and accept invalid fathers

- Where: SH3Collisions/SH3ZonesProps.cpp:402 (`1.0f / FloodingTime`), 406-408 (`1.0f / hp`), 447-451 (Father), CZonesPropsData ctor (SH3COLLISIONS 0x100115c0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-11)
- Kind: wrong behaviour (NaN propagation)
- Confidence: E
- What: HitPoints = 0 gives m_fDamageFactor = inf, and every hit then gives `damage * inf` (NaN for 0 damage), so m_fLevel becomes NaN and stays NaN (every comparison fails). DamageEffects::Flood then restarts the effect every tick (`m_pLevels[i] != NaN`), and the replicated byte is (int)NaN. FloodingTime = 0 gives an infinite flood rate. Father is only bounded above (values < -1 pass).
- Trigger/effect: a modded Zones.cfg with a 0 entry gives zones that never settle, effects respawning every frame, and possibly a NaN flooding/buoyancy state for the hydro code.
- Fix idea: clamp HitPoints >= 1 and FloodingTime > 0 when loading, and Father to -1..m_nTypes-1.

<a id="col-12"></a>
#### COL-12: ShipDamageState registers as a hit listener and never unregisters

- Where: SH3Collisions/ShipDamageState.cpp:184-188 (CShipDamageState::Action, SH3COLLISIONS 0x10012130); no destructor removes it
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-12)
- Kind: crash (dangling listener)
- Confidence: H
- What: `mgr->Register(this)` puts the controller's IExplosive into the ColisionableObject's CHitListeners. No destructor calls Unregister. A copy (the copy ctor clears m_bFlag through Base) registers again. If the controller is deleted while the ColisionableObject lives on, the next hit calls OnHit through a freed vtable (ColisionableObject.cpp:1004, CHitListeners::OnHit).
- Trigger/effect: whenever the player's ShipDamageState is destroyed or replaced on its own, without the boat (interior state machine reload, controller swaps). A CTD at the next hit. When the whole object is deleted the render list (with the ColisionableObject) goes first, so normal unloads are safe.
- Fix idea: unregister in a destructor, through MSG_GET_COLMGR (0x095BC8D4) on m_pColObject if it is still alive.

<a id="col-13"></a>
#### COL-13: ShipDamageState's collision level is never set (HasCollision is always 0)

- Where: SH3Collisions/ShipDamageState.cpp:278-283 (OnCollision 0x10012d40) and 184-188; ColisionableObject.cpp:1004 / 1213-1219 (the object's listeners get only OnHit and OnImpact)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-13)
- Kind: wrong behaviour
- Confidence: H
- What: the controller registers only with the ColisionableObject's own listener list. That list is only ever called with OnHit (ApplyDamage) and OnImpact (NotifyImpact), never OnCollision. Ship-ship OnCollision goes to SH3ColManager's list, which this controller does not join. So m_fCollision stays 0, and HasCollision (0x10011f10, used by the interior state machine through InteriorSMProxy) never reports a collision.
- Trigger/effect: the interior reactions to collisions (crew animations and sounds) never fire. Fixing it changes what the player sees and hears.
- Fix idea: also register with the scene's SH3ColManager listeners, or handle OnImpact, with filtering for the own boat.

<a id="col-14"></a>
#### COL-14: CShipDamageState::HasFlooding has an inverted null test

- Where: SH3Collisions/ShipDamageState.cpp:143-151 (SH3COLLISIONS 0x10011ec0)
- Origin: original (the source comment says so)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-14)
- Kind: wrong behaviour / crash
- Confidence: E
- What: `if (m_pZones) return false;` then the loop dereferences m_pZones. With zones it always answers false. Without zones (the "No zones information" case) it calls GetZoneCount through NULL.
- Trigger/effect: the interior "any compartment flooding" query never fires. On a boat without zones it crashes if the query is used.
- Fix idea: `if (!m_pZones) return false;`. This is gameplay-visible (B).

<a id="col-15"></a>
#### COL-15: An unknown compartment name matches the uncategorised zones

- Where: SH3Collisions/ShipDamageState.cpp:219-262 (HasFloodIn 0x10012b20, HasDamageOn 0x10012be0) with FindCompartment (0x10012a00)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-15)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-15)
- Kind: wrong behaviour
- Confidence: E
- What: GetCompartment returns -1 for a name it does not know. FindCompartment(-1) then collects every zone whose m_nCategory is -1 (all uncategorised zones), so the "Invalid compartiment name" trace never fires, and the answer reflects unrelated zones.
- Trigger/effect: a misspelt compartment name in the interior state machine gives random flood/damage answers instead of false.
- Fix idea: return false when id == -1.

<a id="col-16"></a>
#### COL-16: CHitListeners::OnHit iterates the live vector

- Where: SH3Collisions/ColisionableObject.cpp:819-823 (SH3COLLISIONS 0x100039f0); called from ApplyDamage (line 1004) and SH3ColManager::Explode (SH3ColManager.cpp:1119)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-16)
- Kind: crash (latent)
- Confidence: H
- What: the OnImpact/OnCollision sites copy the list first (ColisionableObject.cpp:1216, SH3ColManager.cpp:1219/1294), but OnHit walks `m_List` directly. A listener that registers (push_back can reallocate) or unregisters (erase) during its OnHit invalidates the iterator, so the loop skips a listener or runs past end().
- Trigger/effect: none of the listeners I found does this today (ShipDamageState, SH3CollisionEffects, ShocksCollision, VisualDamageManager), but a listener whose OnHit tears down an object (or a future native CP listener) would crash.
- Fix idea: copy the vector before iterating, as the other two sites do.

<a id="col-17"></a>
#### COL-17: A ship that breaks during the collision pass ends the pass for that frame

- Where: SH3Collisions/SH3ColManager.cpp:1151-1225 and 1226-1298, SH3ColManager::Action (SH3COLLISIONS 0x1000d5a0); ColisionableObject.cpp:403 (Break 0x10001e70: `m_Node.Remove()`)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-17). Re-check 2026-11-30 against the original binaries: not a bug (the live next step ends the pass; the break's removal is deferred, no use after free); the fix and A2-SIM-02 were removed, see STABILITY_FIXES.md (Not fixed)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-17)
- Kind: wrong behaviour
- Confidence: E
- What: the loops advance with `n = n->next` after the listener calls. When a listener's damage breaks the ship (OnImpact/OnCollision -> HitDamage -> CanBreak -> Break), its node is removed, and sAutoList::Remove sets next = 0 (Kernel/Runtime.cpp:54). The outer loop then stops, and the remaining ships get no grounding or collision test that frame. Explode's loop saves next first and is not affected.
- Trigger/effect: rare, one frame without collisions for the other ships (could let a fast ship tunnel one step).
- Fix idea: save `next` before the listener calls.

<a id="col-18"></a>
#### COL-18: The static-object grid builder writes one entry past its array when it fills up

- Where: SH3Collisions/StaticObject.cpp:340-371, CCellGrid::CCellGrid (SH3COLLISIONS 0x100143a0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-18)
- Kind: corruption (memory)
- Confidence: E
- What: `e = new SCellEntry[max]` with max = 6 * children. The overflow test `m_nFaces >= max` comes after `m_nFaces++`, but a first entry of a cell then sets `m_nFaces = i + 2`. So m_nFaces can be max at the test and still pass, and the next iteration writes `e[m_nFaces]` (= e[max]) and `e[s].m_nNext = max`, one entry past the array. Cell indices are also shorts, so more than 32767 entries would wrap.
- Trigger/effect: a static object (harbour, port) whose parts cover many grid cells (a small SquareLength or long parts). Heap corruption at load, an occasional crash later.
- Fix idea: test against max - 1 (room for the next entry and its terminator) before writing.

<a id="col-19"></a>
#### COL-19: Explossive::Explode can call RemoveObject on a static object without a grid

- Where: SH3Collisions/Explossive.cpp:193-195 (SH3COLLISIONS 0x10008290) -> StaticObject.cpp:245 (CCellGrid::RemoveObject 0x10013880)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-19)
- Kind: crash
- Confidence: H
- What: `(*(CCellGrid **)((char *)so + 0x4C))->RemoveObject(obj)` with so = the first StaticObject controller up the hierarchy. m_pGrid is 0 until that controller's first Action (BuildGrid), and also when it is not under the game root (then it deletes itself). RemoveObject reads this->m_nWidth etc. through NULL.
- Trigger/effect: an explosive part of a static object is hit before the static object's first tick (a spawn-time explosion). Crash.
- Fix idea: test the grid pointer.

<a id="col-20"></a>
#### COL-20: RestrictMovement hangs with a zero or negative radius

- Where: SH3Collisions/RestrictMovement.cpp, RestrictMovement::Action (the stepping loop `do { ... s += step; } while (s < len)`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-20)
- Kind: hang
- Confidence: E (the loop), H (the data)
- What: `sphere[3] = m_fRadius == 0 ? obj->geometry->radius : m_fRadius; step = sphere[3] * 0.5f`. With Radius 0 and a geometry radius of 0, or a negative Radius, step <= 0 and the loop never ends once the object has moved. With Radius 0 and no geometry it dereferences null. Push also uses m_pModel->geometry unchecked, and m_pModel is a raw pointer kept across frames.
- Trigger/effect: a camera or interior object with RestrictMovement and no or empty geometry, or a bad Radius value: the game freezes (infinite loop) the first time it moves.
- Fix idea: require step > a small epsilon (skip the stepping otherwise), and test geometry and m_pModel->geometry.

<a id="col-21"></a>
#### COL-21: SinkingEffects caches the debris count and can walk off the debris list

- Where: SH3Collisions/SinkingEffects.cpp, CSinkingEffects::Action (the `k` walk and `((TListNodeV *)d)->owner`)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-21)
- Kind: crash
- Confidence: H
- What: m_nDebris is counted once at the first tick. Later the code picks `k < m_nDebris` and walks g_DebrisList k steps with `&& d`. If the list has shrunk (a Debris template deleted after the count), d ends as NULL and `d->owner->target` is dereferenced.
- Trigger/effect: a ship sinking after debris templates were unloaded or changed (library reload). Crash.
- Fix idea: count the list at each use, or test d.

<a id="col-22"></a>
#### COL-22: Sphere queries can return a stale m_pHit (dangling object)

- Where: SH3Collisions/SH3ColManager.cpp:879-910 and 1007-1049, SH3ColManager::RayCollide (SH3COLLISIONS 0x1000c8b0)
- Origin: original
- Category: A
- Cause review: confirmed, with a real caller; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-22)
- Kind: crash (use-after-free)
- Confidence: E (stale), H (a caller using it)
- What: in the sphere form (from == 0), s_RayHit.m_pHit is written only for an object within its bounding radius. With no near ship, and the terrain path taken, the returned static record keeps m_pHit from an older query. The terrain path never clears it, and the tail clears m_pZone/m_pObject/m_pBody but not m_pHit. That object may have been deleted since.
- Trigger/effect: a caller that passes the record on to Explode, which runs FindExplosive(hit->m_pHit) and an IExplosive OnHit (which deletes it), or that reads m_pHit, uses a dead object.
- Fix idea: set s_RayHit.m_pHit = 0 at the start of RayCollide (and in the terrain branch).

<a id="col-23"></a>
#### COL-23: A zone state can delete its linked object when the zones are updated again (suspicious)

- Where: SH3Collisions/DamageEffects.cpp:1074-1090, CZoneState::FindLinkObject (SH3COLLISIONS 0x10007430), called per zone by UpdateZones (SH3ZonesCtrl.cpp:706)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (unsettled); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-23)
- Kind: wrong behaviour
- Confidence: H (unsettled)
- What: if m_pLinkObj is already set, FindLinkObject deletes the linked object (`parent->RemoveChild(obj, true, true)`) and clears the pointer, instead of finding it again. UpdateZones is called from ColisionableObject::Start and Debris::Start. A second Start of the same zones (Reset after Break: ColisionableObject.cpp:419-420; a debris piece made from a part with zones) would remove the linked part (gun, mast) from the scene.
- Trigger/effect: possibly the disappearing deck parts after a ship breaks. Not confirmed.
- Fix idea: confirm the intent in the original. If it is a toggle by accident, re-find the link instead of deleting it.

<a id="col-24"></a>
#### COL-24: CZonesCtrl(list = 0, flag = true) leaves m_pMesh uninitialised (suspicious)

- Where: SH3Collisions/SH3ZonesCtrl.cpp:553-577 (SH3COLLISIONS 0x1000f770)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-24)
- Kind: crash
- Confidence: H
- What: m_pMesh is set only when `list` is non-null, or when !flag. CreateInstance(0, id0, id1 != 0) leaves it as heap garbage, and GetZoneCount/Message/Load then dereference it. I found no in-module caller with list == 0 (Debris passes a list), so this may only be reachable from the editor or other DLLs.
- Fix idea: initialise m_pMesh = 0 (or &m_Mesh) first.

<a id="col-25"></a>
#### COL-25: VisualDamage::OnHit before the first Action dereferences a null decal

- Where: EnvSim/VisualDamage.cpp:186 (`sGeometry *dst = m_pDecal->geometry`), VisualDamage::OnHit (ENVSIM 0x10012a20); m_pDecal is created only in Action (0x10013820) on the first frame
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-25)
- Kind: crash
- Confidence: H
- What: VisualDamageManager::OnEvent calls OnHit for any hit on a ship with a VisualDamage controller. m_pDecal is 0 until the controller's first Action. The function also assumes src->normals, faceIndices and the face planes exist (line 373).
- Trigger/effect: a ship hit in the frame it is spawned (or while its render controller is stopped). Crash.
- Fix idea: `if (!m_bLoaded || !m_pDecal) return false;`, and test src->normals.

<a id="col-26"></a>
#### COL-26: VisualDamage decals grow without bound, and their 8- and 16-bit indices wrap

- Where: EnvSim/VisualDamage.cpp:186-410, VisualDamage::OnHit (ENVSIM 0x10012a20)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-26)
- Kind: leak / corruption (render data)
- Confidence: E (the code), H (the number of hits needed)
- What: every hit appends a new material (a Clone) and copies all vertex/normal/texcoord/face arrays into bigger ones. Nothing is ever removed. The face flags store the material index as a byte (`memset(flags + f0, mat, nf)`), which wraps after 255 hits, so later decals use another hit's material and alpha. The face texcoord indices are shorts (`(short)v0 + (short)src->numTexCoords`), which wrap at 32767 decal vertices and give negative indices into the texcoord array.
- Trigger/effect: long surface actions with many hits on one large ship: memory and per-hit copy cost keep growing, the decals look wrong after 255 hits, and once the decal mesh passes 32k vertices the renderer reads out of bounds (possible CTD).
- Fix idea: cap the decals per ship (stop adding, or recycle the oldest), and stop at 255 materials / 32767 vertices.

<a id="col-27"></a>
#### COL-27: Received multiplayer weather is applied without range checks or null tests

- Where: EnvSim/SEnvMgr.cpp:2638-2690 (the client branch of SEnvMgr::Animate's weather update), 1998-2050 (CNSEnvMgrMsg::OnReceive 0x1000bd90); used by Clouds.cpp:311, 362, 400, 406 (`m_pTextures[m_nCurrentWeather]`, `m_scene[m_nToWeather]`, 3 entries) and the fog table indices
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-27)
- Kind: crash
- Confidence: E (no checks), H (a bad packet)
- What: m_nCloudsCurrent / m_nCloudsFrom / m_nCloudsTo / m_nCloudsChange and m_nFogCurrent / m_nFogTarget come straight from the network (ints) and index 3-entry arrays. The client branch also writes `m_pRain->...` and `m_pClouds->...` without the `if (m_pRain)` test the master branch has.
- Trigger/effect: a version or mod mismatch between machines, a damaged packet, or a client scene without the rain/clouds objects: an out-of-bounds texture pointer or a null dereference, so a CTD on the client.
- Fix idea: clamp the received indices to 0..2 (clouds) and to the fog table range, and test m_pRain/m_pClouds.

<a id="col-28"></a>
#### COL-28: EnvSim network messages: GetMultiplayerMaster() is unchecked and creates an instance per call; m_pMgr is not initialised (suspicious)

- Where: EnvSim/SEnvMgr.h:46-53 (GetMultiplayerMaster), SEnvMgr.cpp:2048, 2064, 2081 (the three OnReceive), SEnvMgr.h:58 (ENVMGR_MSG: m_pMgr "set by the sender")
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-28)
- Kind: crash / leak
- Confidence: H
- What: every OnReceive calls `GetMultiplayerMaster()->GetMode()`. GetMultiplayerMaster returns 0 when the "Multiplayer.Master" class is missing, or when CreateInstance or the message returns 0. It also calls `cls->CreateInstance(0, 0, 0)` each time and never deletes the instance (a leak per weather/time message unless that CreateInstance returns a singleton). The constructors do not set m_pMgr. Only the three messages SEnvMgr creates (lines 2431-2435) get it, so an instance made by the TObjectCreator for an incoming packet would dereference garbage in OnReceive.
- Fix idea: test the master pointer, cache it, and initialise m_pMgr = 0 with a test in OnReceive.

<a id="col-29"></a>
#### COL-29: Stiebler weather: the 72-hour rain-fog window is wrong across a month boundary

- Where: EnvSim/CPEnvSim.cpp, GameHourStamp and CPEnvSim_StieblerWind (`(int)((unsigned)d.now - 72u) > d.rainStart`)
- Origin: community patch (reproduces GWX's cave)
- Patch block: [Stiebler]: a new Fix key (e.g. FixFoggyStormsMonthWrap), default 1 = compare real game hours; 0 = GWX parity. The behaviour review found a second defect: the rain-fog start time is only refreshed when the wind exceeds its maximum, so the window is measured from an older event; separate key FixFoggyStormsRainTime, default 0 (it changes how long foggy storms last)
- Category: B
- Behaviour review: visible, gets a switch (worse than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-29)
- Kind: wrong behaviour
- Confidence: E
- What: the stamp packs the year and month into the high bytes and day * 24 + hour into the low 16 bits, so "now - 72" is wrong when the month changes. Rain fog that began late in the previous month counts as more than 72 h old on the 1st..3rd of the next month (the high bytes differ by 1 << 16). The storm-wrap rule then resets instead of wrapping. It also reads m_pRoot + 0x82C without testing that m_pRoot is the CGameSim.
- Trigger/effect: a slightly different weather sequence around a month change. Kept on purpose for GWX parity; listed so that it is a conscious decision.
- Fix idea: if parity is not required, compare real game hours (for example, from the Julian day).

<a id="col-30"></a>
#### COL-30: Rain's DropsNumber is not bounded against the fixed 2000-drop array

- Where: EnvSim/Rain.h:9 and 58 (`RainDrop m_drops[RAIN_MAXDROPS]`, 2000), Rain.h:47 (m_nDrops = "DropsNumber", int property at +0x58); Rain.cpp:213 (Rain::Action: `for (unsigned short i = 0; i < m_nDrops; i++)`) and 233 (Rain::BeforeRender ENVSIM 0x10005510: `count = min(m_nDrops, m_nDrops * intensity)`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-30)
- Kind: corruption (memory) / hang
- Confidence: E
- What: InitDrops fills exactly 2000 drops, but Action updates m_nDrops drops and BeforeRender draws up to m_nDrops. Nothing clamps the property, so DropsNumber > 2000 reads and writes past m_drops (0x20 bytes each), past the end of the Rain controller, into the heap. Because the loop counter is an unsigned short, DropsNumber > 65535 never ends the loop (a hang as soon as it rains). Also, m_fHeight = 0 (HalfHeight 0) divides by zero in `pos[1] / m_fHeight`.
- Trigger/effect: a scene/environment mod that raises DropsNumber for denser rain. Heap corruption and random CTDs while it rains, or a freeze with a huge value.
- Fix idea: clamp m_nDrops to 0..RAIN_MAXDROPS after loading (or on first use), and require m_fHalfHeight > 0.

<a id="col-50"></a>
#### COL-50: BirdCtrl dereferences a NULL followed unit once that unit is deleted

- Where: SH3Controllers/BirdCtrl.cpp:479-493, BirdCtrl::Action, case 2 (SH3CONTROLLERS 0x10002960)
- Origin: original (Action is FUNC-EQ, P5)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-50). Re-check 2026-11-30 against the original binary: not a bug of 1.4b (0x10002eed `je 0x10002f33` sets lost for a NULL unit); a reconstruction error of our case 2, corrected without a switch (STABILITY_FIXES.md, Reconstruction corrections)
- Kind: crash
- Confidence: E
- What: `u = m_pUnit = m_Target.Get(); if (u) {... lost = dist > 160;} if (m_fModeTime > 150 || lost) {...} else VecCopy(m_Goal, u->local.t);` - when the sAutoPointer has been cleared (the unit died), `lost` stays false and the else branch reads `u->local.t` with u == NULL.
- Trigger/effect: the seagull flock picks a nearby unit (mode 2, FindBirdUnit, < 80 m) and follows it for up to 150 s; if that ship is sunk/removed in that window (the player torpedoes the ship the gulls follow) the next BirdCtrl::Action is a CTD.
- Fix idea: treat `!u` as lost (`if (!u || dist2 > 25600)`).

<a id="col-51"></a>
#### COL-51: BirdCtrl origin-shift message dereferences the 10 bird pointers unchecked

- Where: SH3Controllers/BirdCtrl.cpp:65-80, BirdCtrl::Message (0x100013a0, MATCH); m_pBirdObj set at :386-395 (Action) only
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-51)
- Kind: crash
- Confidence: E (deref) / H (how often the message reaches it)
- What: `MSG_ORIGIN_SHIFT` (0x4A342CBD) does `m_pBirdObj[i]->local.t[...] -= d[...]` for i = 0..9. Action sets all ten to 0 when the "Pescarus" template is not found (:385-387), and the constructor (:340) never initialises the array, so before the first Action it is heap garbage.
- Trigger/effect: the world-origin move (game/scene.cpp:1249/1268/1402 sends 0x4a342cbd; the particle generators handle the same message, so it reaches render controllers) with no seagull model (a mod that removes Pescarus for performance) or before the controller's first Action: CTD on a long voyage.
- Fix idea: zero m_pBirdObj in the constructor; skip NULL entries in Message.

<a id="col-52"></a>
#### COL-52: BirdCtrl copy constructor copies m_bInit but not the bird objects

- Where: SH3Controllers/BirdCtrl.cpp:358-366, BirdCtrl::BirdCtrl(BirdCtrl &) (0x10002760, MATCH)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-52)
- Kind: crash
- Confidence: E (code) / H (whether an initialised BirdCtrl is ever cloned)
- What: copies running, m_b598, m_fTime, m_bInit, m_bActive only; m_pBirdObj[], m_pSound, m_nMode, m_fModeTime, m_fGroupTime, m_bGroup, m_pUnit, m_Tr (constructed `m_Tr(false)`, no SetRotation) stay uninitialised. A clone of an initialised controller skips the init block (m_bInit true) and then tests `if (!m_pBirdObj[0])` on garbage.
- Trigger/effect: cloning an object whose BirdCtrl has already run: wild pointer writes in Action/UpdateFlock (CTD or heap corruption).
- Fix idea: set m_bInit = false and zero the pointers in the copy constructor.

<a id="col-53"></a>
#### COL-53: BirdCtrl uses the player unit and its contact list without NULL tests

- Where: SH3Controllers/BirdCtrl.cpp:167-168 UpdateFlock (0x10001680), :292-293 FindBirdUnit (0x10002110), :270-282 FindBirdGroup, and BIRD_PLAYER() uses in Action
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-53)
- Kind: crash
- Confidence: H
- What: `BIRD_PLAYER()->controllers->FindBypID(pid, 3)` and then `((BirdUnitList *)l)->First()` - a NULL player (root +0x7F8) or a missing 0x2DD7AA04 controller is a NULL virtual call. FindBirdGroup also reads `g_pBirdRoot+0x79C` unchecked.
- Trigger/effect: birds active while the player unit is gone/replaced (player sunk, end of mission, museum/editor scenes). CTD.
- Fix idea: return early when the player or the list is NULL.

<a id="col-54"></a>
#### COL-54: AnimationControl::FindAnim dereferences the lookup result before testing it; ExtAnimCtl reaches it with an unknown AnimName

- Where: anim/Anim.cpp:194-207, AnimationControl::FindAnim (ANIM 0x10001140); caller anim/ExtAnim.cpp:95, ExtAnimCtl::Action (0x10001ff0)
- Origin: original (the comment at Anim.cpp:192 notes the order)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-54)
- Kind: crash
- Confidence: E
- What: `Animation *a = m_pAnims->FindByName(animName); if (playing) *playing = a->m_pNodes != NULL;` before `if (a && ...)`. ExtAnimCtl::Action calls `Play(m_pszAnimName, 2, 1)`, which returns 0 without building anything when no AnimationObject has that name (Anim.cpp:76), then `FindAnim(m_pszAnimName, &playing)` with a non-NULL `playing`: NULL deref. The `if (!m_pAnim) Stop();` fallback right after is unreachable for that case.
- Trigger/effect: any ExtAnimCtl (crew/interior instrument animations) whose AnimName has no AnimationObject in the loaded model (mod typo, missing clip): CTD on its first Action.
- Fix idea: test `a` before writing `*playing`.

<a id="col-55"></a>
#### COL-55: AnimationControl::Play links a controller into a NULL geometry's list (and moves the template)

- Where: anim/Anim.cpp:120-134, AnimationControl::Play (0x10001760)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-55)
- Kind: crash
- Confidence: E (path) / H (data)
- What: for a record of type 5/6 (vertex / texture-coordinate animation) on a sub-object without geometry, `case 5: if (o->geometry) {clone...} break;` leaves `c` = the TEMPLATE controller and falls through to the node creation: `dst = o->geometry` (NULL), `c->Link(&dst->controllers)` writes through NULL+offset; the template itself would also be unlinked from the AnimationObject.
- Trigger/effect: an animation clip whose vertex/UV track names a node that has no mesh (a dummy node) in that model: CTD when the clip is first played.
- Fix idea: `continue` when the geometry is missing (as for unknown types).

<a id="col-56"></a>
#### COL-56: InteriorEffectsManager::PlayEffect leaves its static recursion root set on the error path

- Where: EffectManagers/InteriorEffectsManager.cpp:144-151, :185-192, PlayEffect (EFFECTMANAGERS 0x10001b70)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-56)
- Kind: crash / wrong behaviour
- Confidence: E (code) / H (trigger)
- What: `if (!s_pPlaying && !(s_pPlaying = obj)->parent) { Trace(...); return false; }` - s_pPlaying is assigned and never cleared on this return. Every later PlayEffect call then runs as a "child level" call: it also recurses into the effect's siblings (`s_pPlaying != obj && obj->sibling`), never resets s_pPlaying, and reads `s_pPlaying->parent` (:189) of an object that may have been deleted since.
- Trigger/effect: StartEffect/StopEffect/random play on a parentless object (a category "Objects" reference to a root object, or an effect detached by a texture-changer reparent): from then on starting one interior effect starts/stops its sibling effects too, and a later texture-changer effect reads a dangling pointer (CTD).
- Fix idea: assign s_pPlaying only after the parent test, or clear it before returning.

<a id="col-57"></a>
#### COL-57: InteriorEffectsManager::PlayRandom out-of-bounds writes for large counts

- Where: EffectManagers/InteriorEffectsManager.cpp:68-100, PlayRandom (0x100016c0)
- Origin: original (the comment at :64-66 notes the clamp target)
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-57)
- Kind: corruption (heap/stack)
- Confidence: E (code) / H (data)
- What: (1) `if (left > 30) m_pCategories[i].m_nToPlay = 30;` with i == m_nCategories writes one element past the category array (or to NULL+8 when there are no categories) and does not limit `left`; (2) the loop `for (j = 0; j < left; j++) p = &idx[RandomInt(30 - j)]` then takes negative/garbage indices into the 30-entry stack array and writes `*p`; (3) `idx[j] = j` for j < m_nObjects overflows idx[30] when a category lists more than 30 objects.
- Trigger/effect: PlayRandom(count) with count - sum(ToPlay) > 30 (TotalToPlay is data, default 10), or a category with > 30 objects: stack/heap corruption, CTD.
- Fix idea: clamp `left` to 30 and each category's m_nObjects to 30.

<a id="col-58"></a>
#### COL-58: InteriorEffectsManager::PlayRandomEffects trusts the category number and the object pointers

- Where: EffectManagers/InteriorEffectsManager.cpp:104-125 (0x10001890); action InteriorActions.cpp PlayRandomEffectsAction (0x10003730)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-58)
- Kind: crash / corruption
- Confidence: H
- What: only `category > m_nCategories` is rejected: category <= 0 (a missing script argument parses as 0) reads `m_pCategories[-1]`; `cat.m_pObjects[i]->refcount` dereferences unresolved (NULL) CInstanceProp references; `idx[n++]` overflows for > 30 objects.
- Trigger/effect: interior state-machine script "PlayRandomEffects" without/with a bad category, or a category whose object reference did not resolve: CTD.
- Fix idea: reject category < 1, skip NULL objects, bound n by 30.

<a id="col-59"></a>
#### COL-59: FastParticleGenerator writes vertex index -1 when MaxParticles <= 0

- Where: Particles/FastParticleGenerator.cpp:501-506 (pool size), :540-543 and :563-591 (ring), FastParticleGenerator::Update (PARTICLES 0x10003930)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-59)
- Kind: corruption (heap)
- Confidence: E (code) / H (data)
- What: the geometry reserves `m = MaxParticles > 0 ? MaxParticles : 1` vertices, but the ring wraps with `first = b->m_MaxParticles - 1` / `last = b->m_MaxParticles - 1`: with MaxParticles 0 that is -1, so `geo->vertices[m_nBase - 1]`, the colour array and both texcoord sets are written one element before this description's slot (before the whole array for the first description). Negative values go further.
- Trigger/effect: a .dat/.sim effect description with MaxParticles 0 or negative: heap corruption, later random CTD.
- Fix idea: use the clamped size `m` for the ring too (store it in the description).

<a id="col-60"></a>
#### COL-60: SensorData type counters go out of step and out of bounds

- Where: SH3Controllers/SensorData.cpp:190 (copy ctor `g_nSensors[m_nSensorType]++`, 0x1000ff50), :196-201 (~CSensorData, 0x100100d0), :218-222 (Action turns the type into `1 << type`), :467 (CSensorStation::Action)
- Origin: original (the comment at :407-409 notes the index mismatch)
- Category: B (a correct count changes which sensor station models are removed)
- Behaviour review: visible, gets a switch (unsettled); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-60)
- Kind: corruption (global data) / wrong behaviour
- Confidence: E
- What: the copy constructor increments `g_nSensors[m_nSensorType]` with whatever m_nSensorType holds: the raw enum (0..5) for a not-yet-run source, the bit mask (up to 32) for a source that already ran Action, which writes past `int g_nSensors[6]` into the next .data globals. The destructor decrements `g_nSensors[i]` where `m_nSensorType == 1 << i`: for an instance that never ran Action (templates) a raw type 1/2/4 decrements counters 0/1/2 that it never incremented; raw 0/3/5 never decrement. g_nSensors is never reset.
- Trigger/effect: each mission unload destroys the template SensorData objects and drifts counts 0..2 negative; across a career session SensorStation (which removes an interior station model when its count is 0) keeps or removes stations wrongly. A clone of a running sensor corrupts adjacent globals.
- Fix idea: count in Action (after the mask) and decrement only instances that counted themselves; index by the raw type everywhere; reset at mission load.

<a id="col-61"></a>
#### COL-61: CSensorStation copy constructor does not copy SensorType

- Where: SH3Controllers/SensorData.cpp:412 `CSensorStation(CSensorStation &other) : SensorStationBase(other) {}` (Clone 0x100101e0, MATCH); used at :467
- Origin: original (Clone is MATCH)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-61)
- Kind: crash / wrong behaviour
- Confidence: E (code) / H (heap contents)
- What: m_nSensorType of a clone is uninitialised heap memory; Action then reads `g_nSensors[m_nSensorType]`.
- Trigger/effect: every cloned station (stations on a boat model that is instantiated by cloning): an out-of-bounds read with a garbage index (CTD for a large value) or a random decision to delete the station's model.
- Fix idea: copy m_nSensorType.

<a id="col-62"></a>
#### COL-62: CSensorData sweep loops forever when SweepPeriod is 0

- Where: SH3Controllers/SensorData.cpp:238 (Rotate, 0x1000f660), :328 (RotateToTarget, 0x1000f9f0), :286-312 (Sweep, 0x1000f760); WrapAngle :19-27
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-62)
- Kind: hang
- Confidence: E (code) / H (data)
- What: `step = m_fTotalArc / m_fSweepPeriod * dt`; SweepPeriod defaults to 0 (constructor) and is not validated, so step = +inf with any bearing sector. Sweep's `while (step > 0) { ... step -= d; ... }` never ends (inf - d = inf). WrapAngle's `while (r > 360) r -= 360` also never ends for |r| above ~2^32.
- Trigger/effect: a sensor definition (mods) with bearing sectors but SweepPeriod 0 (or missing) and SkipSweep set: the game freezes the first time the sensor is rotated.
- Fix idea: treat SweepPeriod <= 0 as "no sweep" (or clamp to a minimum); bound the loops.

<a id="col-63"></a>
#### COL-63: CRadarView copy constructor leaves three members uninitialised (destructor frees one)

- Where: SH3Controllers/RadarView.cpp:180-201, CRadarView::CRadarView(CRadarView &) (0x1000cc40, FUNC-EQ); ~CRadarView :204-215; Init :262-299
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-63)
- Kind: crash / corruption
- Confidence: E (code) / H (trigger)
- What: m_nRangeSteps, m_nProfile and m_pProfile are not set. Init allocates m_pSteps from the garbage m_nRangeSteps (`EngAlloc(m_nRangeSteps * 4)`, then writes that many floats) and replaces m_pProfile only if it runs; if Init never succeeds (no geometry/material: `return false` at :266-268) the destructor does `EngFree(m_pProfile)` on garbage.
- Trigger/effect: a cloned radar screen model: oversized/failed allocation and overflow, or a free of a wild pointer when the clone is destroyed before its first successful Action (heap corruption, CTD).
- Fix idea: copy m_nRangeSteps, zero m_nProfile/m_pProfile in the copy constructor.

<a id="col-64"></a>
#### COL-64: CRadarView::Init / Update / NextRange without ranges or profile

- Where: SH3Controllers/RadarView.cpp:217-236 Update (0x1000cd70), :298 (Init calls Update), :293-297; NextRange / InRange RadarView.h:58-79
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-64)
- Kind: crash
- Confidence: E (code) / H (data)
- What: Init always ends with `Update(1, 5)`, which reads `m_pRanges[m_nRange].Step` - NULL when the "Ranges" list is empty - and writes `m_pProfile[0]` even when m_nProfile < 1 left m_pProfile NULL (Border >= Tex_dim / 2). NextRange(false) with 0 ranges sets m_nRange = -1 and InRange reads m_pRanges[-1].
- Trigger/effect: a radar screen object with no Ranges entries or a large Border: CTD on the first Action.
- Fix idea: skip Update when m_nRanges == 0 or m_pProfile == NULL; guard NextRange.

<a id="col-65"></a>
#### COL-65: CRadarView::AddContact lets the contact count pass 10

- Where: SH3Controllers/RadarView.cpp:140-156, AddContact (0x1000c9c0, MATCH); readers :145 and Update :224-226
- Origin: original
- Category: B (the radar A-scope shows different echoes once fixed)
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-65)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-65)
- Kind: corruption (out-of-bounds read) / wrong behaviour
- Confidence: E
- What: with 10 contacts stored, a nearer one shifts the array (dropping the last), is stored, and `m_nContacts++` makes it 11; the next call starts at `m_Contacts[m_nContacts - 1]` beyond the 10-entry array, and Update walks `m_Contacts[k]` for k < m_nContacts. The count only resets in Update, which runs only while time runs.
- Trigger/effect: more than ten radar contacts in one update (a convoy), or AddContact calls while paused: reads of m_pSteps/m_nMode/... and then of heap memory past the object are drawn as echoes; a very long pause could walk into an unmapped page.
- Fix idea: do not increment past 10.

<a id="col-66"></a>
#### COL-66: ParticleGenerator destructor reads the bitmap list for object-particle reports

- Where: Particles/ParticleGenerator.cpp:501-504, ~ParticleGenerator (PARTICLES 0x10006680)
- Origin: original (noted in the comment at :484-486; not in P4's list)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-66)
- Kind: crash (out-of-bounds read)
- Confidence: E (code) / H (data: needs Report set)
- What: in the object-particle loop, `sprintf(report, ..., m_pBitmapParticles[i].m_Name, m_pBitmapParticles[i].m_nMaxUsed)` indexes the bitmap array with the object index: past its end (or a zero-length block) when there are more object than bitmap descriptions; m_Name (16 bytes, not guaranteed terminated) goes to %s; `report[256]` also takes the object name unbounded.
- Trigger/effect: generators with Report set and object particles (a modder's debug flag): wild %s read, possible CTD at destruction.
- Fix idea: use m_pObjectParticles[i]; snprintf.

<a id="col-67"></a>
#### COL-67: AnimationControl Message 3 frees animations but leaves their cloned controllers linked

- Where: anim/Anim.cpp:320-335 Message case 3 (0x10001410); Animation::~Animation Anim.cpp:375 (`while (m_pNodes) delete m_pNodes;` deletes the AnimNode only)
- Origin: original
- Category: B (later Play would no longer double the controllers)
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-67)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-67)
- Kind: leak / wrong behaviour / dangling pointer
- Confidence: H
- What: the controllers Play cloned onto the sub-objects and geometries (Anim.cpp:105-134) are not deleted or unlinked when the Animation is deleted; the next Play builds and links a second set, so the old clones keep animating the same channels. ExtAnimCtl keeps `m_pAnim` (ExtAnim.cpp:95) and steps it later (Update :119): after Message 3 that Animation is freed.
- Trigger/effect: whoever sends Message 3 (not found in this source tree; sh3.exe crew code is a candidate): growing controller lists, doubled animation, and a use-after-free in ExtAnimCtl::Update.
- Fix idea: delete the node controllers in ~Animation; make ExtAnimCtl re-look-up its animation.

<a id="col-68"></a>
#### COL-68: Particle generators end without parent / owner checks

- Where: Particles/ParticleGenerator.cpp:408 (m_pOwner->Message) and :480 (`obj->parent->RemoveChild`), ParticleGenerator::Action (0x10008960); FastParticleGenerator.cpp:622, :864 and :733, Action (0x10003eb0) / BeforeRender (0x10002120)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-68)
- Kind: crash
- Confidence: H
- What: m_pOwner is CreateInstance's id0 and is called unconditionally every frame; at end of life `obj->parent->RemoveChild(obj, true, true)` has no parent test (the NoDeleteChildren loop can also pass a NULL parent to ChangeParent).
- Trigger/effect: a generator created with id0 = 0 (e.g. sRuntimeClass::Create from plugin code with owner 0) or attached to a root object: CTD on its first frame / at the end of its life.
- Fix idea: test m_pOwner and obj->parent.

<a id="col-69"></a>
#### COL-69: ParticleGenerator pool sizing can produce 0 elements and write before the block

- Where: Particles/ParticleGenerator.cpp:310-324, ParticleGenerator::CreateParticles (0x10008380)
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-69)
- Kind: corruption (heap)
- Confidence: H
- What: `count = FtoB(x + 5)` where x = Life * Rate * scales * max(OverLife): FtoB is only valid for 0 <= v < 2^23; a negative product (negative Life/Rate/Scale in data) gives 0 or a garbage count, then `*(int *)(pool + (i - 1) * size) = -1` with i == 0 writes before the allocation; a huge x wraps.
- Trigger/effect: malformed/modded particle data: heap corruption.
- Fix idea: clamp x to [0, cap] and count to >= 1.

<a id="col-70"></a>
#### COL-70: property.dll record parsing trusts the record sizes (hang and overflow)

- Where: property/property.cpp:153-168 CProperty::Load (PROPERTY 0x10001840); :296-327 CAllocListProp::LoadValue (0x10001ec0); :263-273 CArrayProp::LoadValue (0x10001db0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-70)
- Kind: hang / corruption
- Confidence: E (code) / H (data: only damaged/hand-made files)
- What: CProperty::Load tests `n + 4 > size` in 32-bit: n = 0xFFFFFFFC wraps to 0, passes, and `size -= 0; data += 0` loops forever. CAllocListProp counts records with `for (...; p < end; m_nCount++) p += *(unsigned *)p + 4;` - the same value never advances (infinite loop) and others overshoot `end`; the element block is `m_nElemSize * m_nCount` (overflow). CArrayProp passes `*(unsigned *)p` as the element size without testing it against the bytes left.
- Trigger/effect: a damaged .dat/.sim/.cam controller block (or a save carrying property data): game hangs at load, or reads/writes past the buffers.
- Fix idea: validate `n <= size - 4` without overflow in every record walk; cap counts.

<a id="col-71"></a>
#### COL-71: CStrProp::LoadValue copies 4 GB for an empty value

- Where: property/property.cpp:384-392, CStrProp::LoadValue (0x10002140); reached from CProperty::Load :161 (`l < n ? n - l : 0`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-71)
- Kind: crash
- Confidence: E (code) / H (data)
- What: `n = min(m_nSize, size); l = n - 1; memcpy(dst, data, l); dst[l] = 0;` - a record holding only the name (value size 0) gives l = 0xFFFFFFFF.
- Trigger/effect: a damaged property block with a zero-length string value (StoreValue never writes one, so only corrupt/edited files): CTD at load.
- Fix idea: return (or store "") when size == 0.

<a id="col-72"></a>
#### COL-72: CPropertyProp / CInstanceProp: unterminated names and leaked pending references

- Where: property/property.cpp:647-669 CPropertyProp::LoadValue (0x10002760); :473-503 CInstanceProp::LoadValue (0x10003510)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-72)
- Kind: corruption (read) / leak
- Confidence: H
- What: `strlen(name)` / `strcpy(*addr, name)` on `ref->cur + 4` with only `ref->size > 4` checked: an unterminated name reads past the copied block. A bind whose target never appears keeps its EngAlloc'd sInstRef and data copy for ever (freed only in SolvedReference).
- Trigger/effect: damaged data; references to objects that are never created (mods removing objects) leak a few dozen bytes each per load.
- Fix idea: bound the strlen by ref->size; free pending refs when the bind list is cleared.

<a id="col-73"></a>
#### COL-73: MeshAnimation assumes a cloned geometry with normals

- Where: SH3Controllers/MeshAnimation.cpp:59-63, Action (0x1000b480); ComputeNormals :10-40 (0x1000b2e0)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-73)
- Kind: crash
- Confidence: E (code) / H (data)
- What: `memcpy(..., g->source->faces, ...)` etc. when `!(g->sharedFlags & 1)` - g->source is NULL for a geometry that is not a clone; `g->source->normals` NULL makes the memcpy and ComputeNormals' memset fault (as Kernel K3).
- Trigger/effect: a MeshAnimation controller on an original (non-cloned) object or a mesh without normals: CTD on the first frame.
- Fix idea: skip the private copy when g->source is NULL; test normals.

<a id="col-74"></a>
#### COL-74: Caustics loads caustics.tga with no checks (plugin start-up)

- Where: SH3Controllers/Caustics.cpp:38-52, CausticsClass::CausticsClass (0x100047e0); texture update in Caustics::Action (`m_pTex->Update(..., frame % 8 * 0x40, frame / 8 * 0x40, 0x200, ...)`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-74)
- Kind: crash
- Confidence: E (code) / H (data)
- What: ftell/fread unchecked; `gliReadTGA(m_pData)` result used without a NULL test (`FLD(int, img, 4) * FLD(int, img, 0)`); the animation then reads 64x64 tiles at offsets up to (448, 192) with a 512-byte pitch from m_pData whatever the image size was.
- Trigger/effect: a modded/damaged data/misc/caustics.tga (unsupported TGA type, smaller image): CTD while SH3Controllers.act initialises (static constructor) or out-of-bounds reads during underwater rendering.
- Fix idea: test img and require 512x256 8-bit.

<a id="col-75"></a>
#### COL-75: Flag uses the shared flag geometry without a NULL test

- Where: SH3Controllers/Flag.cpp:92 (`g_pFlagGeom->Action(dt)`), Flag::Action (0x10007a60)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-75)
- Kind: crash / wrong behaviour
- Confidence: H
- What: g_pFlagGeom is only set inside `if (!g->_unk_0xa0)` (the first flag whose geometry has no draw list); if the first Flag to run finds a draw list already built (or after the root geometry was freed, which unlinks and NULLs the head), the unconditional `g_pFlagGeom->Action(dt)` is a NULL call. There is also only one shared root: a second flag model (different root geometry) is never animated. Flag's private geometry is created without `refcount++` (SynchroMesh at :153 does increment).
- Trigger/effect: flags whose geometry already has a draw list (shared models), or flags after a mission unload/reload order change: CTD; flags of a second model frozen.
- Fix idea: test g_pFlagGeom; keep one root per model; match SynchroMesh's refcount.

<a id="col-76"></a>
#### COL-76: FadeObject deletes a parentless object from inside that object's render-controller loop

- Where: SH3Controllers/FadeObject.cpp:41-48, FadeObject::Action (0x10007470, MATCH); caller Kernel Object.cpp:621-640 (sObject::Action)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-76)
- Kind: crash (use after free)
- Confidence: H (depends on DeleteMe freeing at refcount 1)
- What: FadeObject is a render controller (category 1001), so its Action runs from obj's own RCL loop. With a parent it uses the deferred `RemoveChild(obj, true, true)`; without one it calls `obj->DeleteMe()` directly, freeing obj and its controllers while sObject::Action still holds `n` (the next RCL controller) and goes on with `UpdateMatrix`, the children loop and the flag tests on the freed object.
- Trigger/effect: a FadeObject (DeleteMe set) on a root-level object: CTD when the fade ends.
- Fix idea: defer the delete (flag it, as RemoveChild(later) does).

<a id="col-77"></a>
#### COL-77: WaterInteraction: NULL parent paths and an inconsistent crossing height

- Where: SH3Controllers/WaterInteraction.cpp:33-66, WaterInteraction::Action (0x10012ef0)
- Origin: original (the Depth note is in the source comment; not in P5's list)
- Category: A for the NULL tests, B for the Depth fix
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-77)
- Kind: crash / wrong behaviour
- Confidence: E (code) / H (occurrence)
- What: (1) `obj->parent->world` (:41-43) and `obj->parent->RemoveChild` (:63) without a parent test; (2) with WorldLink, `while (p->parent && !p->parent->IsKindOf(9)) p = p->parent; o->ChangeParent(p->parent, false); ... o->parent->world` - with no kind-9 ancestor p->parent is NULL, the clone is left parentless and `o->parent->world` is a NULL deref (:57-59); the Clone() result is not tested; (3) y = world height - Depth on the recompute path but the plain world height otherwise, so `y * m_fLastY < 0` can flip between frames without a real crossing: repeated splash objects (CreateObject) and early DeleteMe.
- Trigger/effect: falling shells, depth charges and debris with WaterInteraction (GWX lists a "depth-charge self-destruction CTD"; this controller deletes its owner at the water and creates the splash, so it is a candidate - not proven): CTD when the hierarchy has no sector ancestor, spurious double splashes / premature self-deletion when Depth != 0.
- Fix idea: test the parents and the clone; subtract Depth on both paths.

<a id="col-78"></a>
#### COL-78: WaterReflection frustum walk and stage-2 texture reset

- Where: SH3Controllers/WaterReflection.cpp:69-70 Action (0x100132d0); :80-89 AfterRender (0x10013380)
- Origin: original
- Category: A (walk), B (texture)
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-78)
- Kind: crash / wrong behaviour
- Confidence: E (code) / H (data)
- What: `for (p = &obj->parent; !(*p)->IsKindOf(9); p = &obj->parent) obj = *p;` dereferences NULL when no ancestor is of kind 9. AfterRender sets `textures[2] = 0` (and _unk_0xa7 = 0) on every material of the object after a reflection pass, which also removes a stage-2 texture another controller installed permanently (ClipPlane puts its clip texture there once, ClipPlane.cpp:30-38).
- Trigger/effect: a reflected object outside a sector hierarchy: CTD; an object with both ClipPlane and WaterReflection loses its clipping after the first reflection pass (hull interior visible below the waterline).
- Fix idea: stop at NULL; restore the previous stage-2 texture instead of clearing it.

<a id="col-79"></a>
#### COL-79: Various controllers dereference creation ids / parents / owners unchecked

- Where (all original, H): EffectChoices.cpp:50 (`obj+0x2C` parent, 0x10006360); AimCannon.cpp:41-57 (`obj->parent`, barrel controller +0x84, 0x100010f0); MoveCannon.cpp Action (`obj->parent` at the LookAtHorizon branch; m_pSight is a raw FindCtl pointer kept across frames); GenControl.cpp GenHeightControl::Action (`obj->parent->parent->world`, 0x100094b0); FollowParent.cpp Action (`obj->parent` after init, 0x10009100); CityLights.cpp (`m_pOwner+0x30` parent, 0x10004b60; and `255 / (Night - Day)` with equal values gives inf/NaN alpha); InteriorLight.cpp Action (`m_pEnv`, env+0x80C sun); VisibleUnderWater.cpp and Caustics.cpp (`m_pOwner->Message(10)`); WatchMan.cpp:327-330 (init walk `o = o->parent; if (o->IsKindOf(9))` with no NULL test); ClipPlane.cpp:28 (`obj->geometry`); InteriorSMProxy.cpp:117 (`m_pHull`, `/ m_fMax`), :220 (`*args` without the NULL test the other actions have).
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-79)
- Kind: crash
- Confidence: H
- What: CreateInstance id0 (owner/sea/environment), object parents and helper results are used as non-NULL.
- Trigger/effect: these controllers on objects detached from their hierarchy (e.g. after a parent is deleted or a ChangeParent(NULL)), created by code that passes id0 = 0, or scripts without arguments: CTD.
- Fix idea: early returns on NULL.

<a id="col-80"></a>
#### COL-80: InteriorSMProxy copies compartment names into a 64-byte static

- Where: EffectManagers/InteriorSMProxy.cpp:86-94 CompName (inlined in HasFloodIn 0x10003cd0, HasDamageOn 0x10003d30, NoFloodIn 0x10003db0, NoDamageOn)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-80)
- Kind: corruption (static data)
- Confidence: E (code) / H (data)
- What: `strcpy(s_szComp, args)` into `char s_szComp[0x40]`.
- Trigger/effect: an interior state-machine condition with a compartment argument of 64+ characters (mods): overwrites the following .data/.bss of EffectManagers.act.
- Fix idea: bounded copy.

<a id="col-81"></a>
#### COL-81: Label never finds its cached entry (leak and repeated ini parsing)

- Where: SH3Controllers/Label.cpp:74-106 FindLabel (0x1000a470); LabelEntry Label.h:50-53
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-81)
- Kind: leak
- Confidence: E
- What: FindLabel looks the cache up with `g_pLabels->FindByName(name)`, but the LabelEntry it creates never gets a name, so every Label's first Action builds a new entry (plus a LabelItem per Add/Check key) and re-reads the section from Label.cfg; the entries are freed only when the last Label instance dies.
- Trigger/effect: memory grows with every labelled object created during a session (units spawned during a patrol) and each spawn re-parses the ini; no visible change.
- Fix idea: set e->name to a copy of m_szLabel.

<a id="col-82"></a>
#### COL-82: Focusable3DObj command names match regardless of their letters

- Where: SH3Controllers/Focusable3DObj.cpp:75-90, CmdMatch (0x10008340, MATCH); used by Message MSG_FIND_COMMAND (0x100083d0)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-82)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-82)
- Kind: wrong behaviour
- Confidence: E
- What: `if (tolower(*a) != tolower(*b)) { sa = sep(*a); sb = sep(*b); if (sa != sb) return false; }` - two different letters (both non-separators) do not return false, so any two names of the same length with blanks/underscores at the same places "match".
- Trigger/effect: the interior finds "other items with the same command" (MSG_FIND_COMMAND): unrelated clickable items with equally long command names are treated as the same command (wrong highlighting / wrong item driven). Fixing it changes which items are linked.
- Fix idea: `if (!(sa && sb)) return false;`.

<a id="col-83"></a>
#### COL-83: AnimationControl::IsPlaying stays true for animations without nodes

- Where: anim/Anim.cpp:208-217 IsPlaying (0x10001180); "!name!" sub-animations created at :85-104 get m_pMain but no nodes
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-83)
- Kind: wrong behaviour (stall)
- Confidence: E (code) / H (data)
- What: the loop breaks (returns true) on `!a->m_pNodes || ...`. Every "!name!" parameter animation (its nodes go to the parent animation, :101) and every clip whose records matched no sub-object is an Animation with no nodes, so once one exists IsPlaying() is true for ever.
- Trigger/effect: SMActionInst::IsAnimating / WaitForAnim (StateMachineCtl/SMActionInst.cpp:102-117) never sees the end of an animation: queued crew animations are never played, the "WaitForAnim" transition never fires (crew member frozen in a state).
- Fix idea: skip node-less animations (`if (a->m_pNodes && a->m_pNodes->m_pCtl->running)`).

<a id="col-84"></a>
#### COL-84: AnimationControl::SetSpeed tests the controller's own name

- Where: anim/Anim.cpp:283-303, SetSpeed (0x10001330)
- Origin: original (noted in the source comment)
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-84)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-84)
- Kind: wrong behaviour / crash
- Confidence: E (code) / H (whether controllers have names)
- What: `if (!name)` (this controller's name) instead of `!animName`: an unnamed AnimationControl applies SetSpeed("x") to every running animation; a named one calls `FindByName(NULL)`, whose finder does `strcmp(entry->name, NULL)` (Kernel.h:1845) - a CTD as soon as an Animation has a name.
- Trigger/effect: StateMachineCtl's speed changes (IAnimationControl slot 15) change all crew animations instead of one, or crash with a NULL name.
- Fix idea: test animName.

<a id="col-85"></a>
#### COL-85: WatchMan converts degrees to radians twice

- Where: SH3Controllers/WatchMan.cpp:63-76 SetSector/StartRotate (0x100123f0/0x10012400), :310-350 Action init block (0x10012a20), copy ctor :35-49 (0x10012310)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (unsettled); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-85)
- Kind: wrong behaviour
- Confidence: E (code) / H (script order)
- What: the init block (`if (!WATCH_REF)`, only reached while active with a non-empty sector) multiplies RotSpeed, Left/Right and IniAngle by 0.01745. SetSector and StartRotate store values already in radians, so calling them before that first active Action (e.g. a watch script that does SetSector + StartRotate on a watchman whose "Active" is false) converts them twice: sector ~1/57 wide, sweep ~57x slower. The copy constructor copies converted values and resets WATCH_REF (m_nA8 = 0), so a clone of a running watchman converts again.
- Trigger/effect: deck lookouts that barely turn or stare in one direction.
- Fix idea: keep a separate "converted" flag; store degrees in the setters until init.

<a id="col-86"></a>
#### COL-86: WatchMan ignores target bearings <= 0

- Where: SH3Controllers/WatchMan.cpp:293 and :311 (`if (m_fTarget > 0.0f)`), Turn (0x10012880) / Action
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-86)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-86)
- Kind: wrong behaviour
- Confidence: H (depends on the range of "ContactBearing")
- What: -1 is the "no target" sentinel but the test is `> 0`, so RotateToTarget with a bearing of 0 (dead ahead) or a negative bearing is treated as no target; m_fTarget then stays at that value and IsWatchActive() (`m_fTarget != -1`) stays true. The turn also never wraps (350 -> 10 goes the long way).
- Trigger/effect: lookouts do not turn to contacts dead ahead (or to port if bearings are signed) and the watch state machine may wait on IsWatchActive.
- Fix idea: test `!= -1` and turn by the wrapped difference.

<a id="col-87"></a>
#### COL-87: GenSpeedControl: clone re-applies the range, saved parameters bound by list position

- Where: SH3Controllers/GenControl.cpp:283-360 GenSpeedControl::Action (0x10009c00); copy ctor GenControl.h:59
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-87)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-87)
- Kind: wrong behaviour
- Confidence: E (code) / H (occurrence)
- What: the first Action replaces Max by Max - Min; the copy constructor copies that already-converted Max with m_bInit = false, so a clone of a running controller subtracts Min again. The seven saved parameters are indexed by the controller's POSITION in the render-controller list (`i++; s += 7` for every controller, first six only), and controllers that move themselves to the head of that list later (TextureChanger, MeshAnimation) shift the positions, so the saved values are written back to the wrong generators.
- Trigger/effect: bow-wave/wake generators with the wrong size/velocity/wind scaling (taken from another generator), or never shown for a generator past the sixth controller.
- Fix idea: key the saved values by generator pointer; copy the unconverted Max.

<a id="col-88"></a>
#### COL-88: FollowParent / UnitMark / ParticleGenerator re-convert their data when cloned after their first Action

- Where: SH3Controllers/FollowParent.cpp:37-42 copy ctor (0x10008fe0, MATCH) with :60-64 (`m_fDefault[i] *= 0.017453292f` in Action 0x10009100); UnitMark.cpp:88-98 copy ctor (0x10011a00, MATCH) with :64-66 (`m_fDepth *= 0.1f; m_fXDim *= 0.05f; m_fYDim *= 0.05f`); Particles/ParticleGenerator.cpp:242 copy ctor (0x100081f0) with :338-340 (InitialRot degrees replaced by its matrix)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-88)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-88)
- Kind: wrong behaviour
- Confidence: E (code) / H (only clones of already-running instances; units are normally cloned from templates that never ran)
- What: the first Action converts a property in place and the copy constructor copies the converted value while resetting the "initialised" flag, so the clone converts again: FollowParent's default rotation is multiplied by 0.01745 twice (no default rotation), UnitMark's depth / size shrink by 10x / 20x, ParticleGenerator treats the rotation matrix's first row as degrees (InitialRot lost, m_bRotate false).
- Trigger/effect: objects cloned from live objects (EffectLauncher / WaterInteraction / EffectChoices clone scene objects referenced by "Object"/"CreateObject"/"Alternative"; if those references point at live objects): wrong orientation, tiny unit marks, particles without their initial rotation.
- Fix idea: keep the source values and convert into separate members.

<a id="col-89"></a>
#### COL-89: UnitMark water height only ever rises

- Where: SH3Controllers/UnitMark.cpp:106-107, CUnitMark::BeforeRender (0x10011a90, MATCH)
- Origin: original (documented as "highest sea height seen")
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-89)
- Kind: wrong behaviour
- Confidence: E
- What: `h = __max(m_fWaterY, waves->GetHeight(x, z)); m_fWaterY = h;` - the mark sits at the highest crest ever seen under the unit, also after the sea calms or the unit moves on.
- Trigger/effect: the submerged-unit mark floats above the water in calm seas after a storm.
- Fix idea: use the current height (or a decaying maximum).

<a id="col-90"></a>
#### COL-90: FadeObject with Time 0, and its "children rendered" bit

- Where: SH3Controllers/FadeObject.cpp:35-48 Action (0x10007470) and :55-68 BeforeRender (0x100074f0), MATCH
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-90)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-90)
- Kind: wrong behaviour
- Confidence: E (code) / H (data)
- What: with Time <= 0 the fade never ends (`m_fLeft > 0` and `m_fLeft < 0` are both false at 0) and BeforeRender sets the transparency factor to 0/0 = NaN every frame; the object is never deleted. BeforeRender clears bit 0 of +0xB1, renders, then sets it unconditionally (`|= 1`), so when the controller removes itself (DeleteMe = false) the object keeps bit 0 set whatever it was before - and that bit makes the camera skip the object's children (OTLENG_dx.CPP:1485).
- Trigger/effect: a FadeObject with Time 0 leaves a permanent NaN-blended object; objects faded with DeleteMe off lose their children's rendering.
- Fix idea: treat Time <= 0 as immediate; save and restore bit 0.

<a id="col-91"></a>
#### COL-91: InteriorEffectsManager texture-changer detection is overwritten and blind after the first frame

- Where: EffectManagers/InteriorEffectsManager.cpp:169-190, PlayEffect (0x10001b70); TextureChanger.cpp CTextureChanger::Action (0x10004b60)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (unsettled); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-91)
- Kind: wrong behaviour
- Confidence: E (code) / H (data)
- What: `if (c->IsKindOf(0x17) || (changer = c->IsKindOf(TEXTURECHANGER)))` reassigns `changer` for every non-0x17 controller, so a texture changer followed by, e.g., a sound controller leaves changer false. In addition CTextureChanger moves itself to the render-controller list on its first Action, and PlayEffect only scans `obj->controllers` for it: after one frame it is never found, never reset/stopped and the reparent never happens.
- Trigger/effect: interior effects with texture changers (e.g. animated water/steam textures) do not start/stop with their effect and are not moved under the effect root.
- Fix idea: `changer |= ...`; scan the render list (+0xA0) as well.

<a id="col-92"></a>
#### COL-92: ShellCounter decrements a counter it did not increment

- Where: SH3Controllers/ShellCounter.cpp:21-27 (~ShellCounter, inlined in 0x10010540) and :42-71 Action (0x10010320)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-92)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-92)
- Kind: corruption (statistics) / wrong behaviour
- Confidence: E (path) / H (which shells take it)
- What: m_nUnitId is stored for every shell (:51) before the class test; the counter at stats+0x1FEA7C is incremented only for class 0x2F9CF7DC launchers (:52-55), but the destructor decrements it for every shell whose unit is the player. A player shell from another launcher class (and the path where `gun` is not found, which keeps m_pUnit set) drives the counter below its true value / negative.
- Trigger/effect: the "shells in flight" statistic of the player (meaning not established; used against the 0x4E limit at +0x1FEA58 by this controller and by the game) drifts during a patrol.
- Fix idea: remember whether this instance incremented and decrement only then.

<a id="col-93"></a>
#### COL-93: SelfColor shares one table pointer that any destructor clears, and indexes it unchecked

- Where: SH3Controllers/SelfColor.h:26 (~SelfColor `s_pVariables = 0`), SelfColor.cpp:35-36 BeforeRender, :46 Action
- Origin: original
- Category: B (lamps would keep updating), A for the bound
- Behaviour review: visible, gets a switch (milder than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-93)
- Kind: wrong behaviour / out-of-bounds read
- Confidence: E (code) / H (when SetVariables is called)
- What: destroying any SelfColor sets the shared s_pVariables to NULL, so SelfColors initialised afterwards stay unbound until the game calls SetVariables again; `m_pColors[*m_pVariable]` and `s_pVariables[m_nVariable]` have no range check (noted in the source).
- Trigger/effect: interior indicator lamps (tube ready, battery...) stop following the game state after an interior object is rebuilt; wrong colour or a wild read for an out-of-range variable value.
- Fix idea: do not clear the table in the destructor; clamp the indices.

<a id="col-94"></a>
#### COL-94: BezierWP ClearLink / SetLink keep the old resolved next waypoint

- Where: BezierWaypoint/BezierWaypoint.cpp:145-178, SetLink (BEZIERWAYPOINT 0x10001f70) / ClearLink (0x10002060); m_pNext resolved once in UpdateBezier :98-108 (0x10001d90)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-94)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-94)
- Kind: wrong behaviour / dangling pointer
- Confidence: E (code) / H (who calls them: editor/camera-path code)
- What: neither function resets m_pNext, and UpdateBezier only resolves the link `if (!m_pNext)`: after ClearLink the curve and GetNext() still go to the old waypoint; after SetLink to another waypoint they keep the first one. m_pNext is a raw pointer kept for the controller's life: a deleted next waypoint is used again (UAF).
- Trigger/effect: event-camera / bezier paths edited or relinked at run time follow the old route; a removed waypoint object leaves a dangling pointer.
- Fix idea: clear m_pNext in SetLink/ClearLink; hold it through an sAutoPointer.

<a id="col-95"></a>
#### COL-95: SearchLightEffect attenuation ramp comes from the first searchlight only

- Where: SH3Controllers/SearchLightEffect.cpp Action (texture "LightAtenuation" built once from m_fA, m_fB, m_fRange)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-95)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#col-95)
- Kind: wrong behaviour
- Confidence: E
- What: the shared spot material and its "LightAtenuation" texture are created by the first instance from ITS A/B/Range; later searchlights with other values reuse that ramp (Tex.GetTexture finds it) while their su coordinate uses their own range.
- Trigger/effect: searchlights with different ranges/attenuation light the water with the first one's falloff.
- Fix idea: one ramp per parameter set, or pass the attenuation through the texture coordinate.

<a id="col-96"></a>
#### COL-96: ExtAnim name handling and links

- Where: anim/ExtAnim.cpp:313 (MngExtAnim::Message EXTANIM_SWEEP, 0x10002650), :171-180 copy ctor (0x100024b0), :238-255 SetValue (0x10002790), ExtAnimLink (ExtAnim.h)
- Origin: original
- Category: A (NULL tests) / B (zero range)
- Cause review: confirmed for the null tests and the dangling links; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-96)
- Kind: crash / wrong behaviour
- Confidence: H
- What: `strcmp(m_ppNames[i], ctl->m_pszAnimName)` with an ExtAnimCtl that has no AnimName (CAllocStrProp leaves NULL for an empty value) or an empty AnimList entry; the copy constructor's `strlen(s)` on a NULL entry; SetValue divides by `m_fMax - m_fMin` without ExtAnimCtl's "empty range" fix (NaN to every linked controller); ExtAnimLink holds raw ExtAnimCtl pointers (a deleted ExtAnimCtl is used by SetValue).
- Trigger/effect: incomplete MngExtAnim/ExtAnimCtl data: CTD at the first sweep or when cloning; frozen/NaN instrument animation for MinValue == MaxValue.
- Fix idea: NULL tests; the same range default as ExtAnimCtl.

<a id="col-97"></a>
#### COL-97: AnimationObjectClass::Load and Play's record walk trust the data

- Where: anim/Anim.cpp:25-35 Load (0x10001690); Play's record loop :79-82
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-97)
- Kind: corruption (read)
- Confidence: H
- What: `strlen(m_pData + 4)` with size < 5 or no terminator; Play walks `p += len + 9` with `strlen(p + 8)` and no end test inside a record.
- Trigger/effect: damaged animation data in a model: reads past the block.
- Fix idea: bound the scans by m_nSize.

<a id="col-98"></a>
#### COL-98: FastParticleGenerator vertex-program constants partly uninitialised

- Where: Particles/FastParticleGenerator.cpp:852 (`float c[44][4]`), BeforeRender (0x10002120); shader reads `c[a0.x + 21]`, `c[a0.x + 27].y`
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-98)
- Kind: wrong behaviour (undefined values)
- Confidence: H
- What: c[25], c[31] (and other unused rows) are never written but uploaded (LoadVParameters 0..43); the colour/size interpolation reads `c[a0+21]` and `c[a0+27].y` with a weight of 0 when the age is past the last key, and 0 * NaN/inf from stack garbage is NaN on the GPU.
- Trigger/effect: occasional black/invisible point sprites at the end of a particle's life, depending on stack contents.
- Fix idea: zero c[] first.

<a id="col-99"></a>
#### COL-99: Dial value table index and zero ranges

- Where: SH3Controllers/Dial.cpp Setup (`g_pDialValues + m_nType`), CDial::GetValue / SetAngle (divisions by `m_valMax - m_valMin`, `m_max - m_min`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-99)
- Kind: corruption (read) / NaN
- Confidence: H
- What: Type is not bounded against the game's value table; equal display or real ranges give NaN needle angles / values.
- Trigger/effect: a modded dial with a Type beyond the table or equal min/max: wrong reading or NaN rotation of the needle (and a NaN value sent with the dial command).
- Fix idea: bound Type; guard zero ranges.

<a id="col-100"></a>
#### COL-100: BezierWP numeric/NULL edge cases

- Where: BezierWaypoint/BezierWaypoint.cpp:112-113 (Normalize of the offset to a coincident next waypoint), :126/:132 (`obj->parent->world`), :291-306 Load (24 bytes read and `strcmp(data + 8, ...)` with no size test), :276-278 GetEventCoef/GetEventName (no index check)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#col-100)
- Kind: crash / NaN
- Confidence: H
- What: as listed.
- Trigger/effect: two waypoints at the same place give a NaN tangent (camera path NaN); a waypoint at the root crashes; short data blocks read past the buffer.
- Fix idea: guard each case.

### Menu / camera / commands / movies (UI)

<a id="ui-01"></a>
#### UI-01: CNetChat::Action hangs (or reads freed memory) once the chat text reaches 64 KB

- Where: Menu/ListModelCtl.cpp:96-117, CNetChat::Action (SH3 0x004af420)
- Origin: original (the source comment says "the too-long arm has none [n = prev], as in sh3.exe")
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-01)
- Kind: hang (use-after-free)
- Confidence: E
- What: the loop walks the lines from newest to oldest. When `strlen(n->m_text)+len+1 >= 0x10000` it calls `RemoveLine(n->m_id)` but does not advance `n`. The next pass reads `n->m_prev` and `n->m_text` from the freed node. If the freed memory still holds the old bytes, the total is again >= 64 KB, and `RemoveLine` now finds no line with that id and returns false. The loop never ends.
- Trigger/effect: multiplayer chat (lobby or in game) where lines kept forever (time 0) add up to 64 KB. The game freezes, or crashes if the heap block was reused.
- Fix idea: `n = prev;` after the `RemoveLine` in the too-long arm.

<a id="ui-02"></a>
#### UI-02: movietex with a .bik movie in a PRELOAD play mode (the default PlayMode) writes through NULL every frame

- Where: movietex/movietex.cpp:225 and 269 (setup), 332-336 (per frame), movietex::Action (MOVIETEX 0x10001c30)
- Origin: original (FUNC-EQ, P1)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-02)
- Kind: crash
- Confidence: E (path), H (data: whether a shipped or modded .dat uses .bik with PlayMode 0/1)
- What: the preload block runs only `if (PlayMode != NO_PRELOAD_* && !bBink)`. For Bink in PRELOAD_PLAY_LOOP/REVERSE the else arm runs, `delete[] m_pBuffer; m_pBuffer = NULL`, and `m_pFrames` is never allocated. `m_hBink` stays open, so every later `Action(dt)` reaches the "preloaded: expand" branch: `src = m_pFrames + ...` (NULL) and `*dst = ...` with `dst = m_pBuffer` (NULL).
- Trigger/effect: any material with a movietex controller whose AVIFileName ends in `.bik` and whose PlayMode is not set (the default is PRELOAD_PLAY_LOOP). CTD on the first frame after load. The Bink handle is also never closed (the destructor closes it only in the NO_PRELOAD modes).
- Fix idea: for Bink, treat the PRELOAD modes as NO_PRELOAD_LOOP, or allocate m_pFrames for Bink too; NULL-check m_pFrames/m_pBuffer in the expand branch.

<a id="ui-03"></a>
#### UI-03: CCamUserData::Action links its list node into a local variable; the destructor later writes into a dead stack slot

- Where: camera/GameCameras.cpp:37-45, CCamUserData::Action (CAMERAMANAGER 0x10001fc0)
- Origin: original (MATCH)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-03)
- Kind: corruption (stack)
- Confidence: E (mechanism), H (whether the stray write hits a live frame)
- What: `sPtrList *p = g_pDummiesList; while (...) p = p->next; m_Dummy.Link((sAutoList **)&p);`. `sAutoList::Link` (Kernel/Runtime.cpp:32) stores `pprev = list`, which here is the address of the local `p`. `g_pDummiesList` itself is never written, so it stays NULL and the list is dead. `~sAutoList` calls `Remove()`, which does `*pprev = next`, a 4-byte write of 0 to the old stack address of `p`.
- Trigger/effect: every CamUserData tag in cameras.dat runs this once. When the tags (or their clones) are destroyed at mission unload or exit, one dword of whatever stack frame now occupies that address is zeroed. Possible random CTD or corruption on exit to menu.
- Fix idea: `m_Dummy.Link((sAutoList **)&CCameraManager::g_pDummiesList)`, or the proper insertion point (`p ? &p->...` style), or drop the link (nothing reads the list).

<a id="ui-04"></a>
#### UI-04: KeyCmd::LoadConfig checks the key table bound once per command, not once per key

- Where: sh3commands/InOutCmd/KeyCmd.cpp:52-82, KeyCmd::LoadConfig (SH3 0x00516210)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-04)
- Kind: corruption (heap)
- Confidence: E
- What: `if (m_nbKeys + 1 == maxKeys) return;` stands before the inner loop of up to 10 `KeyN` entries, and that loop does `m_keys[m_nbKeys++] = ...` with no test. A command whose keys cross the limit writes past `new KeyCommand[maxKeys]`. After that the `==` test never matches again, so every later key also goes out of bounds. If `MaxKeyCommandsNb` is missing (0), the very first key overflows a 0-element array.
- Trigger/effect: a key-binding mod with more bindings than MaxKeyCommandsNb (GWX: 183 of 216), or a Commands_<lang>.cfg without MaxKeyCommandsNb. The result is heap corruption at start-up or on a language change.
- Fix idea: test `m_nbKeys >= maxKeys - 1` inside the inner loop; treat maxKeys <= 0 as "no keys".

<a id="ui-05"></a>
#### UI-05: MenuListBox::InsertItem shifts one slot past the end of the item array

- Where: menubase/menucontrols.cpp:2814-2842, MenuListBox::InsertItem (SH3 0x004d2620)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-05)
- Kind: corruption (heap)
- Confidence: E
- What: the guard is `m_numItems < m_maxItems`, but the loop starts at `i = m_numItems + 1` and writes `m_items[m_numItems+1]`. With `m_numItems == m_maxItems-1` that is `m_items[m_maxItems]`, one past the EngAlloc'd array. For type 1 it calls `strncpy(m_items[m_maxItems], ...)` through a garbage pointer. Also, `pos >= m_numItems` returns silently, so you cannot insert into an empty list or at the end, and a negative `pos` is not rejected.
- Trigger/effect: any page that inserts into a list box that is one short of full. Heap corruption (type 0/2) or a wild write (type 1).
- Fix idea: start the loop at `m_numItems`; Grow when `m_numItems + 1 >= m_maxItems`; reject `pos < 0`.

<a id="ui-06"></a>
#### UI-06: Menu cursor: a missing Mouse.cfg or cursor bitmap makes DrawCursor read m_cursor[-1] or a NULL texture; long cursor names overflow msg[64]

- Where: menubase/menumanagers.cpp:73-112 (CMenuInput::LoadCursors, SH3 0x004caa00), 290-301 (DrawCursor, SH3 0x004ca1f0), 118 (Update, SH3 0x004cac30)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-06)
- Kind: crash
- Confidence: E (code), H (data)
- What: `SetCursor(0)` sets m_curCursor only if `m_cursor[0]` was created. Without Mouse.cfg (or without a valid "Cursor 1"), m_curCursor stays -1, and `DrawCursor` reads `m_cursor[-1]` (the bits of `m_repeat[255]`, 0x3e800000) as a material, then reads `+0x50` from it. If `<Name>.tga` is missing, `LoadTgaTexture` returns NULL and `DrawCursor` reads `tex+0x28`. Separately, `sprintf(msg[64], "Cursor %s (in mouse.cfg file) has no correspondant in code!", cfgName)` overflows for an unknown name longer than 9 characters, and `sprintf(file[256], ..., cfgName)` has no bound. With m_curCursor at -1, Update also reparses Mouse.cfg every frame.
- Trigger/effect: a broken or edited cursor setup crashes as soon as the menu cursor is drawn.
- Fix idea: in DrawCursor, NULL-check `m_curCursor >= 0`, the material and the texture; use `_snprintf`.

<a id="ui-07"></a>
#### UI-07: Ease() indexes g_MenuEaseKeys far out of bounds after a long frame

- Where: menubase/menubase.cpp:29-44 (Ease, SH3 0x004cc270), called from MenuItem::Action:505-517 (SH3 0x004cc640)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-07)
- Kind: wrong behaviour (out-of-bounds read)
- Confidence: E (index arithmetic), H (visible effect)
- What: `Action` does `m_moveT -= dt*m_moveSpeed` and then calls `Ease(m_moveT)` without clamping. For t < about -0.2, `r = t*4 + 0.499 + 8388608` falls below 2^23, so the low mantissa byte is about 0xF8-0xFF and `k` is 247..254. `GetDefBezierTangents` and `GetBezierCoefs` then read `g_MenuEaseKeys[k], [k+1]` (5-entry table) from unrelated .data.
- Trigger/effect: a menu move (MoveTo with time > 0; every button column or row slide is about 0.24 s) during a frame longer than about 1.2x the move time, for example a load hitch. The item's last position is computed from garbage and stays there until it moves again (an item displaced or off screen).
- Fix idea: clamp `m_moveT` to [0, 1] before calling Ease and snap to `m_to` when it reaches 0.

<a id="ui-08"></a>
#### UI-08: MenuEditBox::SetText/SetTextID/SetTextEx/SetTextIDEx leave the text unterminated

- Where: menubase/menucontrols.cpp:2344-2368 (SH3 0x004d1600, 0x004d1640, 0x004d1690, 0x004d16e0), buffer from the ctor at 2307 (SH3 0x004d5780) and 2325
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-08)
- Kind: corruption (heap)
- Confidence: E (when the source is longer than m_maxLen - 1)
- What: `strncpy(m_text, text, m_maxLen)` into a buffer of `m_maxLen+1` bytes, of which only `[0]` was zeroed (EngAlloc). A source of m_maxLen characters or more leaves `m_text[m_maxLen]` as uninitialised heap. Draw, Action and the pages then `strlen` past the end. The Delete and Backspace loops (`for (i=m_cursor; i<=strlen(m_text); i++) m_text[i-1]=m_text[i]`) then shift bytes beyond the buffer. Pages copy `m_text` out with strcpy (for example PageCareerMain.cpp:415 `strcpy(m_title, m_nameEdit->m_text)`).
- Trigger/effect: a default text of 20 characters or more in a CreateMenuEditBox (maxLen 0x14): career or captain name (`SetText(g_PlayerName)`), a 0x20-limit ini edit box, or the SetBuffer edit boxes of the net pages. The result is garbage after the name, and heap corruption on edit or copy.
- Fix idea: `m_text[m_maxLen] = 0` after each strncpy (and in the ctor).

<a id="ui-09"></a>
#### UI-09: Captain's log edit box: m_maxLen is forced to 1014 whatever buffer the menu ini allocated

- Where: SH3/Pages/PageCaptainLog.cpp:82-83 (page init, SH3 0x00475ea0; outside my modules, reported because it breaks the edit box), with MenuEditBox::Action insert at menubase/menucontrols.cpp:2528-2536 (SH3 0x004d1c80)
- Origin: original (bytes checked: 0x475f7e `mov [eax+0x108], 0x3f6`)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-09)
- Kind: corruption (heap)
- Confidence: E (code), H (data)
- What: the edit box buffer is `TextMaxLen+1` bytes (Game.cpp:1829 SetMaxLength from the menu ini; default 0x20). The page then writes `m_edit->m_maxLen = 0x3f6` directly, without reallocating. Typing is limited only by `strlen < m_maxLen-1`.
- Trigger/effect: vanilla and GWX menu_1024_768.ini have `TextMaxLen=1014`, so they are safe. A menu mod that drops or lowers TextMaxLen for item 0x35010002 gets a heap overflow once the captain types more than TextMaxLen characters in the log.
- Fix idea: `m_edit->SetMaxLength(0x3f6)` instead of the raw store.

<a id="ui-10"></a>
#### UI-10: DrawScrambledText's 52-byte stack buffer and the 64-byte, unterminated horizontal list items

- Where: menubase/menucontrols.cpp:507-545 (DrawScrambledText, SH3 0x004ce060), called from MenuHorizListBox::Draw:3644 (SH3 0x004d3eb0); items filled by MenuListBox::AddItem/SetItem/InsertItem type 1 (2768, 2794, 2829; SH3 0x004d2400/0x004d2500/0x004d2620); CreateMenuListBox gives itemLen 0x40 (Menu/MenuCtlFactory.cpp:359)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-10)
- Kind: corruption (stack and heap)
- Confidence: E (code), H (whether a page sets the scramble state m_128 on a list with long entries)
- What: `unsigned char buf[52]` is filled for `strlen(text)` characters plus a terminator. Type-1 items are `strncpy(item, text, m_itemLen)`, which is unterminated for texts of itemLen characters or more, so `strlen` can run past 64.
- Trigger/effect: a "decrypting" horizontal list item longer than 51 characters overflows the stack. Any type-1 list entry of 64 characters or more is unterminated and reads into the next heap block when drawn or compared (SelectItem).
- Fix idea: bound the scramble copy to `sizeof(buf)-1`; terminate after every type-1 strncpy (`item[m_itemLen-1] = 0`).

<a id="ui-11"></a>
#### UI-11: MenuListBox: RemoveItem leaks type-2 strings; Grow(0) leaks and lists of 0-1 slots never grow; AddItem(NULL) crashes

- Where: menubase/menucontrols.cpp:2851-2868 (RemoveItem, SH3 0x004d2790), 2888-2913 (Grow, SH3 0x004d2900), 2784-2806 (AddItem, SH3 0x004d2500)
- Origin: original
- Category: B (lists with 0-1 slots would then show items they drop today)
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-11)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ui-11)
- Kind: leak, wrong behaviour
- Confidence: E
- What: RemoveItem shifts the pointers without `EngFree(m_items[idx])` for type 2. `Grow(m_maxItems/2)` is 0 for maxItems <= 1. Grow then allocates, sees `n <= 0`, returns, and leaks the block, and AddItem returns -1 with the item silently dropped. `AddItem(GetString(badId))` passes NULL to strlen/strncpy (type 1/2).
- Trigger/effect: memory grows with list churn (save lists, crew lists, net lists). Lists created with maxItems 1 show only one entry.
- Fix idea: free in RemoveItem (type 2); allocate after the `n <= 0` test and grow by `max(1, m_maxItems/2)`; NULL-check text.

<a id="ui-12"></a>
#### UI-12: Localised menu strings are used as printf formats, unchecked for NULL and for the arguments they consume

- Where: sh3commands/InOutCmd/SubCmd.cpp:337, 361, 369, 377 (ShowMessage* SH3 0x005110c0, 0x005111a0, 0x00511270, 0x00511310); InOutCmd/AI_SM_Actions.cpp:170 (OrdersQueue::Report 0x00516b20); InOutCmd/MisCmd.cpp ReportContact/AnnounceWeather/CheckSpeed (`strcpy(buf, GetString(msgNone))` too); Menu/RadioReports.cpp OnMissionStart, ShowRadioMessage (508: `sprintf(msg, SIMSTR(0x1060), ...)`), AddContact (`sprintf(buf, SIMSTR(0x331))` with no arguments), PlayCrewSound
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-12)
- Kind: crash
- Confidence: H (depends on the string table)
- What: `sprintf(text[512], g_MenuStrings.GetString(id), value)`. GetString returns NULL for an id >= MaxStrings, and the CRT then faults on a NULL format. A `%s` in a translated or modded string where the code passes an int dereferences the int. Format strings with `%s` arguments taken from other entries (ShowMessageText, ReportContact, OnMissionStart's mission name, ShowRadioMessage's `strlen(text)+0x400` buffer) can exceed the fixed buffers.
- Trigger/effect: a community translation or a menu-text mod with fewer strings, or with a changed specifier, crashes the first time the crew says that line.
- Fix idea: one helper that maps NULL to "", checks the specifiers (or uses `%s` of the formatted value only), and uses `_snprintf` with the buffer size.

<a id="ui-13"></a>
#### UI-13: Deleting a menu item leaves dangling global pointers to it (modal item, hover item, tooltip owner)

- Where: menubase/menubase.cpp:796-803 (MenuItem::~MenuItem, SH3 0x004ccc80; clears only g_MenuFocus_p3); users: CMenuInput::AcceptsInput/IsMouseOverActive (menumanagers.cpp:323-346, m_modal->m_children), UpdateMenuTooltip (menucontrols.cpp:3363-3373, SH3 0x004d6220: `g_MenuTipControl_z5->m_label.left->SetText("")`)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-13)
- Kind: crash (use-after-free)
- Confidence: H (needs a control deleted while it is modal, hovered or the tooltip owner)
- What: `g_MenuInput.m_modal`/`m_prevModal` (set by edit boxes, buttons, sliders and bitmap arrays while pressed or edited), `g_MenuHover_m5` and `g_MenuTipControl_z5` are never cleared when their item dies. (MenuLabel's constructor zeroes g_MenuTipControl_z5, which hides the problem whenever a new control is built.)
- Trigger/effect: pages that build and delete controls at run time, such as message boxes or dynamic lists. The next frame dereferences freed memory.
- Fix idea: in ~MenuItem, clear each global that equals `this` (and RestoreModal if m_modal == this).

<a id="ui-14"></a>
#### UI-14: UpdateMenuTooltip dereferences a NULL label text

- Where: menubase/menucontrols.cpp:3377, UpdateMenuTooltip (SH3 0x004d6220)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-14)
- Kind: crash
- Confidence: H
- What: `if (focus && focus->m_label.left && *focus->m_label.text)`. The label text is 0 by default (MenuLabel ctor) and becomes 0 again when `SetLabelString(bad id)` gets NULL from GetString.
- Trigger/effect: a control with tooltip items (SetLabelItems) but no or invalid tooltip text crashes as soon as it gets the focus.
- Fix idea: add `focus->m_label.text &&` to the test.

<a id="ui-15"></a>
#### UI-15: CDial::Load uses uninitialised locals when Dials.cfg keys are missing, and overflows snd[128]

- Where: Menu/Gui/Dials.cpp:24-91, CDial::Load (SH3 0x004a1790)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-15)
- Kind: wrong behaviour, corruption (stack)
- Confidence: E (code), H (data)
- What: `unsigned int dial, crt, nw;` and `float dialMin, dialMax, realMin, realMax;` are written only by `sscanf`. A missing or non-"0x" Dial/CrtVal/NewVal/DialVal/RealVal key leaves stack garbage, which in practice is the previous dial's values in the same frame slot. The dial then binds another dial's needle (FindByID on garbage, with a "Menu ID not found" box when it fails) or scales with garbage, producing NaN needles. The SndList parser copies names into `char snd[128]` with `snd[k++]` and no bound.
- Trigger/effect: dial mods with incomplete sections. Wrong needles, a warning box, or stack corruption for a long sound name.
- Fix idea: initialise all of them to 0 (and the ranges to 0/1); bound k to 127.

<a id="ui-16"></a>
#### UI-16: Vertical MenuSlider: the Down key clears VK_UP instead of VK_DOWN, so it also moves the focus

- Where: menubase/menucontrols.cpp:2226-2230, MenuSlider::Action (SH3 0x004d10f0)
- Origin: original (copy-paste)
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-16)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ui-16)
- Kind: wrong behaviour
- Confidence: E
- What: `if (m_pressed[VK_DOWN]) { ... g_MenuInput.ClearPressed(VK_UP); ...}`. VK_DOWN stays pressed, and MenuControl::Action (called at the end) navigates to `m_nav[1]`.
- Trigger/effect: on a vertical slider with a down neighbour, Down lowers the value by one and also jumps the focus away.
- Fix idea: `ClearPressed(VK_DOWN)`.

<a id="ui-17"></a>
#### UI-17: Periscope speed measurement: the bearing change is only wrapped one way

- Where: Menu/PeriscopeView.cpp:834-836, CPeriscopeView::CanZoomOut (SH3 0x004b1970)
- Origin: original
- Category: B
- Behaviour review: kept as is (not a bug); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ui-17)
- Kind: wrong behaviour
- Confidence: E
- What: `b = (bearing_now - m_84) * deg2rad; if (b > 3.1415925f) b -= 2pi;` has no `if (b < -pi) b += 2pi`. A bearing that passes 360 -> 0 during the stopwatch run (for example from 355 to 3) gives b of about -352 degrees, and the triangle `e = r*sin(c)/sin(c-b)` then produces a wrong target speed.
- Trigger/effect: manual targeting, when the target crosses the bow (bearing 0) during the speed timing: the TDC is offered a wrong speed. Crossing in the other direction works.
- Fix idea: wrap b into [-pi, pi] both ways.

<a id="ui-18"></a>
#### UI-18: CListModelCtl::Action tests `!list && !m_model` instead of `||`

- Where: Menu/ListModelCtl.cpp:64, CListModelCtl::Action (SH3 0x004af2f0)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-18)
- Kind: crash
- Confidence: E (logic), H (whether a NULL model or target occurs; the constructor accepts model == 0)
- What: when only one of the two is NULL, the code goes on and calls `m_model->GetVersion()` or `list->Clear()` through it. In type-0 mode the list also keeps pointers to the model's row texts across frames; only the visible rows are refreshed.
- Trigger/effect: a model-bound list (net session and player lists) created before its model, or detached from it, crashes.
- Fix idea: `if (!list || !m_model) return;`.

<a id="ui-19"></a>
#### UI-19: CCameraManager: camera index from cameras.dat unbounded; two off-by-one reads past the camera table

- Where: camera/CameraManager.cpp:179-187 (InitCameraBehaviors, CAMERAMANAGER 0x10001530), 311 (Message 0xCE48E008), 331 (0xCE48E004: `for (i = m_nCameras; ...)`), Message at CAMERAMANAGER 0x10001a00
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-19)
- Kind: corruption (heap), out-of-bounds read
- Confidence: E
- What: `if (data && data->m_nCamera > -1) m_pCameras[data->m_nCamera].m_pBehavior = ...`. There is no `< MAX_CAMERAS (28)` test, so a CamUserData "Camera" value of 28 or more writes past `new sCameraEntry[28]`. Message 0xCE48E008 uses `p1 > m_nCameras`, which returns entry 28 (one past the end). The re-activate loop of 0xCE48E004 starts at `i = m_nCameras` and reads entry 28.
- Trigger/effect: a camera mod with a bad index corrupts the heap at mission load. The two reads are past the array but usually harmless.
- Fix idea: bound the index to `< m_nCameras`; use `>=` and start the loop at `m_nCameras - 1`.

<a id="ui-20"></a>
#### UI-20: Map views: an unknown MapID leaves g_mapViews[i] uninitialised (deleted later); m_zooms[0] uninitialised without ZoomLevels

- Where: Menu/NavMap.cpp:2491-2516 (CreateMapViews, SH3 0x004a8e40), 2317-2321 (DestroyMapViews), 2271 (CMapView ctor, SH3 0x004a81b0), 1482-1513 (LoadConfig)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-20)
- Kind: crash
- Confidence: E (code), H (data)
- What: `g_mapViews = new CMapView*[n]` is not zeroed, and the switch stores only for MapID 0x23/0x25. DestroyMapViews (`if (g_mapViews[i]) delete g_mapViews[i]`), GetMapView and BroadcastMenuCommand then use garbage pointers. The ctor's `m_zooms = EngAlloc(4)` is never written, so a Map section without ZoomLevels divides every coordinate by a garbage int (or 0).
- Trigger/effect: a Maps.cfg with a third map or a typo in MapID crashes on the map pages or at mission exit.
- Fix idea: zero the array; default m_zooms[0] to a sane value.

<a id="ui-21"></a>
#### UI-21: Ruler and range tools crash on an odd number of points (corrupt or edited .map file)

- Where: Menu/MapTools.cpp:1145 (CMapRuler::Draw, SH3 0x004ab710), 1211 (CMapRange::Draw, SH3 0x004abb80); points loaded by CMapTool::Load:339-347 (SH3 0x004aa540)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-21)
- Kind: crash
- Confidence: E (code), H (data)
- What: `for (p = m_points; p; p = p->next->next) { q = p->next; ... q->m_obj ... }` assumes points come in pairs. `PointsNb` from `<save>.map` is not checked to be even.
- Trigger/effect: loading a save whose .map has an odd "Ruler" or "Range" PointsNb (truncated or hand-edited) crashes the first time the navigation map is drawn.
- Fix idea: stop when `p->next` is NULL; drop a trailing odd point on Load.

<a id="ui-22"></a>
#### UI-22: CMapWaypoint::Load appends to the points ReadUnit already shares with the unit; CopyToUnit then frees waypoints those points still use (unsettled)

- Where: Menu/MapTools.cpp:684-690 (CMapWaypoint::Load, SH3 0x004aab00), 1467-1489 (CopyToUnit, SH3 0x004ac8a0), 1571-1589 (Attach), ctor at 1630 (Attach on construction)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-22)
- Kind: corruption (double free)
- Confidence: H (depends on whether OnReceive(Load) can run after the tool's first Attach; I could not settle the order between the save messages and CreateMapViews)
- What: Load calls `CMapTool::Load`, which appends through GetTail and does not clear existing points, then `delete m_points` (head only), then sets m_45. If the tool had already done ReadUnit (points sharing `unit->m_waypoints` objects), the next Attach calls CopyToUnit, which runs `delete unit->m_waypoints[i]` and then, for every point including those old shared ones, `new CWaypoint(p->m_obj->...)` (a read of freed memory) followed by `delete p->m_obj` (a double free). The course also comes out doubled.
- Trigger/effect: loading a save with a plotted course, if the order is as above.
- Fix idea: in CMapWaypoint::Load, delete all points before CMapTool::Load.

<a id="ui-23"></a>
#### UI-23: Map mark labels: sprintf of the localised "Mark %d" into m_label[0x14]

- Where: Menu/MapTools.cpp:1410-1417, CMapLabelPoint ctor (SH3 0x004ac6d0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-23)
- Kind: corruption (heap)
- Confidence: H (translation length)
- What: `sprintf(m_label, GetString(0x8ce), ++g_mapToolCount)` with a 20-byte label. Loaded labels are bounded (strncpy 0x14), new ones are not. A translation longer than about 15 characters plus digits overflows the point object.
- Trigger/effect: some languages and menu-text mods corrupt the heap when you place marks on the map.
- Fix idea: `_snprintf(m_label, 0x13, ...)` and terminate.

<a id="ui-24"></a>
#### UI-24: CMapGrid::GetName reads g_gridBandsA[-3..-1] for bands 72-74 west of 0

- Where: Menu/MapGrid.cpp:1776-1795 (GetName, SH3 0x0049f980) -> 1194-1210 (AppendSub_49ca80, STUB SH3 0x0049ca80; the original's unrolled code uses the same index)
- Origin: original
- Category: B (the grid name shown changes)
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-24)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ui-24)
- Kind: wrong behaviour (out-of-bounds read)
- Confidence: E
- What: for `n` in 72..74 that fails the AppendSubSquare tests (`n < 81 && lon > 0` is false for lon <= 0), the code calls AppendSub_49ca80(n), which indexes `g_gridBandsA[square - 0x4b]` with square - 75 in -3..-1. The table has 24 rows starting at index 0, so the read lands in the preceding .rdata, and its contents are treated as band tops and ids.
- Trigger/effect: the cursor grid name is wrong or missing in that latitude band. The read stays inside .rdata, so no crash.
- Fix idea: return "NO GRID", or route bands 72-74 to AppendSubSquare, when `n < 75`.

<a id="ui-25"></a>
#### UI-25: SubCmd::NextGunCamera can loop forever; m_gunCamera is not set by the constructor

- Where: sh3commands/InOutCmd/SubCmd.cpp:759-787 (NextGunCamera, SH3 0x00512470), ctor 271-279 (SH3 0x00510e90)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-25)
- Kind: hang
- Confidence: H
- What: `do { if (FindTubeSystem(...gun)) break; gun = next(gun) in 9,10,11 } while (gun != m_gunCamera);` ends only when it finds a gun or returns to m_gunCamera. A value outside {-1,7,9,10,11} combined with a boat that has none of guns 9-11 spins forever. The constructor leaves m_gunCamera uninitialised (only Reset and ReleaseSelection set it to -1).
- Trigger/effect: Cycle_flak_cam before the first Reset, on a boat without flak.
- Fix idea: set -1 in the ctor; bound the loop to 3 steps.

<a id="ui-26"></a>
#### UI-26: Unchecked engine lookups in the command handlers (crash if the object is absent)

- Where: SubCmd::Reset:311-314 (SH3 0x00510fd0, `mp->GetMode()` with mp NULL when "Multiplayer.Master" is missing); SubCmd::ExecuteCmd:1195-1205 (radar toggles dereference `g_pSubWeapon->m_stations`, which the neighbouring cases NULL-test); CameraCmd::Update (`m_camera->Message`, which Execute NULL-tests; SH3 0x00514de0); SoundCmd UpdateHydrophoneSound (`m_listener` from FindSubObjectByID) and IsStationActive (`g_pSubWeapon->GetSelectionB()`); MenuCmd HandleCommand Final_page (`m_interface->IsActive()`, SH3 0x0050fef0); OrdersQueue::Execute (`gi->m_msgBox` with gi possibly NULL)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-26)
- Kind: crash
- Confidence: H (in vanilla these objects exist; the asymmetric NULL tests show the authors thought some could be missing)
- What: see Where.
- Trigger/effect: a missing plugin DLL or class (Multiplayer.act), or a sub configuration without that object.
- Fix idea: NULL-test as in the neighbouring code.

<a id="ui-27"></a>
#### UI-27: SoundSM speech actions: NULL speech controller, short names and unbounded value index

- Where: Menu/SoundSM.cpp:142-176 (SetSoundVariant, SH3 0x00494300), 179-200 (PlayExtMsg, SH3 0x004945c0), PlayMsg, 279-299 (CPlayNumberAction::Execute, SH3 0x00494970)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-27)
- Kind: crash, corruption (.bss)
- Confidence: E (code), H (data: AI graphs and Message_XX.cfg)
- What: the speech controller from `unit->subObjects->FindByID(0, 0x375d0e3e, 0)` is used without a NULL test (`ctl->Play`, `->PlayNumber`). `GetStringParam(1/2)` can be NULL and goes straight into `strcpy(s_name, name)`. `s_name[strlen(name) - 2] = 'K'` writes before the static buffer for names shorter than 2 characters. PlayExtMsg indexes `rec->m_ogg[i][rec->m_val[i]]` (7x7 table) with the run-time value `m_val[i]`, checked against neither `m_param[i]` nor 7.
- Trigger/effect: a modded crew AI graph, a missing speech controller on a crew unit, or a message value outside 0..6 crashes or plays garbage file names.
- Fix idea: NULL checks; `if (len >= 3)`; clamp `m_val[i]` to `m_param[i]-1`.

<a id="ui-28"></a>
#### UI-28: GetPatrolPortName reads m_careers[cur][patrol-1] for patrol 0 when m_base == -1

- Where: Menu/RadioReports.cpp:276-287, GetPatrolPortName (SH3 0x00490b10)
- Origin: original
- Category: B
- Behaviour review: kept as is (not a bug); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ui-28)
- Kind: wrong behaviour (out-of-bounds read)
- Confidence: H (m_curPatrol is 0-based (shown +1), so patrol 0 gives index -1; the m_base == -1 state not confirmed)
- What: the first arm uses `[patrol - 1]`, the second arm `[patrol]`, for the same patrol. On the first patrol the first arm reads the previous record and copies its port name with strcpy into a 0x200 stack buffer.
- Trigger/effect: the patrol log entry at mission start names the wrong port (or garbage).
- Fix idea: guard `patrol > 0` and make the two arms use the same index.

<a id="ui-29"></a>
#### UI-29: SendContactReport appends one line per contact into text[0x2000] without a bound

- Where: Menu/RadioReports.cpp:913-962, CRadioReports::SendContactReport (SH3 0x00492a30)
- Origin: original (worse with the community-patch option CP_RADIO_FRESH -> WolfpackKeepAllContacts)
- Patch block: [HSie] related: the overflow becomes reachable with WolfpackKeepAllContacts; the bound itself is a plain stability fix (no switch needed)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-29)
- Kind: corruption (stack)
- Confidence: H
- What: `for (each fresh enemy warship) { sprintf(line, fmt, speed, course); strcat(text, "\n"); strcat(text, line); }`. Vanilla limits the list to contacts seen in the last 5 minutes. The CP option keeps every contact, so a large escort list can exceed 8 KB.
- Trigger/effect: a radio contact report with very many escorts (big GWX convoys plus the wolfpack option) overflows the stack.
- Fix idea: stop appending when `strlen(text) + strlen(line) + 2 >= sizeof(text)`.

<a id="ui-30"></a>
#### UI-30: Save messages: payload fields not initialised before a read that can fail

- Where: Menu/SaveMsgs.cpp:353-356 (CSaveAIOfficersSettingsMsg(bool) ctor, SH3 0x00495ad0), 342-345 (CSaveDifficultySettingsMsg), Serialize 440-471 (SH3 0x00495db0/0x00495e70), OnReceive 218-258 (SH3 0x00495440/0x004954a0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-30)
- Kind: corruption (save data)
- Confidence: H (stream truncation or a save from another build)
- What: the receive path builds the message with the bool constructor, which leaves m_28..m_40, m_6c..m_74 and m_switch[17] uninitialised. The stream helpers stop on an overrun and leave the rest untouched. OnReceive then copies heap garbage into the AI officer orders, the radar and hydrophone modes, and all 17 realism switches.
- Trigger/effect: loading a damaged or short save gives random realism settings and officer orders (they persist into the next save).
- Fix idea: zero the payload in the ctor; skip OnReceive when the stream has its error flag set.

<a id="ui-31"></a>
#### UI-31: MenuMaterials copy constructor leaves an entry uninitialised when the source entry is NULL

- Where: menubase/menubase.cpp:54-66, MenuMaterials::MenuMaterials(const&) (SH3 0x004cafb0)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-31)
- Kind: crash, corruption
- Confidence: E (code), H (reachability: needs a clone of an item with a sparse bitmap list)
- What: `m_mats = new MenuMaterial*[n]` is not zeroed. `if (src.m_mats[i]) m_mats[i] = new sMaterial(...); if (m_mats[i]) m_mats[i]->refcount++;` runs `refcount++` on heap garbage for each NULL source slot, and later Draw and ReleaseMat use it. Sparse slots exist: SetBitmap grows with zeros, and ReleaseMat zeroes freed slots.
- Trigger/effect: MenuItem::CopyTo or CloneItem of such an item (and of every child, since MenuItem's copy constructor clones all children).
- Fix idea: `m_mats[i] = 0` before the test.

<a id="ui-32"></a>
#### UI-32: MenuItem::HitTest uses the focused item's position, not its own

- Where: menubase/menubase.cpp:467-489, MenuItem::HitTest (SH3 0x004cb8f0)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-32)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ui-32)
- Kind: wrong behaviour, crash
- Confidence: E
- What: `g_MenuFocus_p3->GetAbsPos(&px, &py)` combined with `this`'s m_w and m_h. With no focus it is a NULL dereference. For callers that hit-test an item other than the focus, the result is wrong: SH3/Pages/PageAudioSettings.cpp:153 tests the volume knobs. Dials and the periscope page only call it on the focused item, where it works.
- Trigger/effect: the audio settings knobs react to the wrong area; a crash if a knob is tested while nothing has the focus.
- Fix idea: `GetAbsPos(&px, &py)` on `this`.

<a id="ui-33"></a>
#### UI-33: Periscope overlay: unchecked menu lookups (m_bar, stern group, handles, recognition page)

- Where: Menu/PeriscopeView.cpp:1009-1023 (CPeriscopeKeys::Draw, SH3 0x004b2340: m_bar is tested in the `if` and then dereferenced unconditionally), 306-325 (OnOpen, SH3 0x004b0630: `group->m_children` of FindByID(id+0x110000)), CanRaise/CanZoomOut (`m_6c`, `m_70`), Refresh/OnClose/ResetAlpha/Action (`m_recog`, `m_1f4`, `m_compass`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-33)
- Kind: crash
- Confidence: H (vanilla menus have these items)
- What: see Where.
- Trigger/effect: a menu layout mod without item 0x140000 (gauge bar) or another of these items: CTD every frame on the periscope, observation or UZO page (after a "Menu ID not found" box).
- Fix idea: NULL tests.

<a id="ui-34"></a>
#### UI-34: Periscope target name sprintf'd into a 32-byte text slot

- Where: Menu/PeriscopeView.cpp:600, CPeriscopeView::UpdateDisplay (SH3 0x004b1000): `sprintf(m_texts[0], "%s", name)`, m_texts[7][0x20]
- Origin: original
- Category: B (the displayed name changes)
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ui-34)
- Kind: corruption (in-object), wrong behaviour
- Confidence: E (for names of 32 characters or more)
- What: a long display name runs into m_texts[1..]. Those slots are rewritten later in the same call, so the name shows as its first 32 characters followed by the range text. Names over 224 characters overflow into m_digits, m_1c4 and the item pointers.
- Trigger/effect: mod ship classes with long display names show garbled names on the periscope.
- Fix idea: `_snprintf(m_texts[0], 0x1f, ...)` and terminate.

<a id="ui-35"></a>
#### UI-35: Page navigation: FindByID results unchecked; Navigate can spin forever

- Where: menubase/menucontrols.cpp:1047-1074 (MenuPage::Open SH3 0x004ceb80, MenuPage::Back SH3 0x004cebe0: `->m_delay` on the FindByID result), 607-633 (MenuControl::Navigate, SH3 0x004ce380)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-35)
- Kind: crash, hang
- Confidence: H
- What: a previous-page id that no longer exists dereferences NULL. Navigate follows nav ids while the targets are disabled (`m_state != 1`), and stops only on a NULL target, the focus itself, or an enabled one. A cycle of disabled controls that does not include the focus loops forever.
- Trigger/effect: menu-ini mods with nav links that form such a cycle. Pressing an arrow key freezes the game.
- Fix idea: NULL checks; bound Navigate to a fixed number of steps.

<a id="ui-36"></a>
#### UI-36: Terrain palette: Terrain.act is used unchecked

- Where: Menu/TerrainPal.cpp:42 (ctor SH3 0x004afde0), 75-86 (Update, SH3 0x004aff00)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-36)
- Kind: crash
- Confidence: H
- What: `m_palette = LoadFilePart(...)` is never NULL-tested, and its size is not checked against 768 bytes before `m_palette[sample * 3]`. If the texture is not created, the `new char[w*h*4]` passed to AddTexture leaks.
- Trigger/effect: a missing or short Data/Terrain/Pal/Terrain.act crashes when the navigation map is first drawn.
- Fix idea: NULL and size checks (fall back to grey).

<a id="ui-37"></a>
#### UI-37: movietex setup: NULL file names, unbounded name copy, leaked AVI stream, NULL frame

- Where: movietex/movietex.cpp, movietex::Action (MOVIETEX 0x10001c30): share loop 143-156, 159 `strcat(name[256], m_pszFileName)`, 168/187 `pStream` (never AVIStreamRelease'd), 222-223 `AVIStreamGetFrame` result used unchecked
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-37)
- Kind: crash, leak
- Confidence: E (leak), H (crashes, data)
- What: the share loop calls `m->controllers->FindByID(...)` on materials with no controllers, then `strcmp(other->m_pszFileName, m_pszFileName)`, where the other controller may have no file name (it only logs and returns). The PAVISTREAM opened by AVIStreamOpenFromFile is never released, so one AVI stream and file handle leaks per movietex instance per load. A NULL frame from AVIStreamGetFrame (decode error) is dereferenced. Suspicious, not settled: the controller adds a reference to the texture it creates (`refcount++`) that its destructor never drops, while the destructor frees m_pBuffer (the PRELOAD modes' texture pixels). This could keep a texture with freed pixels in `Tex`, and the next load's `if (Tex.GetTexture(name)) return;` would then skip the movie.
- Trigger/effect: long sessions leak handles. Broken movie data crashes.
- Fix idea: AVIStreamRelease after the decompressor is opened; NULL checks; release the texture reference in the destructor.

<a id="ui-38"></a>
#### UI-38: Event camera listener and detector pointers are not cleared on destruction

- Where: EventCamera/EventCamera.cpp:268-272 (~CEventCamera, EVENTCAMERA 0x10001710: `delete m_pListener` with no unregister; registration at 294-300 via the game's 0x095BC8D4 registry), EventCamera/EvLaunch.cpp:143-157 (~EvLaunchTorpedo, EVENTCAMERA 0x10002c90, sends a message through the cached `m_pEventCamera`), and the cached `m_pEventCamera`/`m_pTorpedo` of the other detectors
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-38)
- Kind: crash (use-after-free)
- Confidence: H (depends on unload order)
- What: the game keeps the CHitListener pointer after the event camera deletes it. The detectors hold raw CEventCamera pointers, and ~EvLaunchTorpedo calls `m_pEventCamera->Message(6..9)` from its destructor during teardown. If the event camera is freed first, these are calls through freed memory.
- Trigger/effect: crash on mission exit or load while torpedoes are running, or on a hit after a partial unload.
- Fix idea: unregister the listener; let the detectors hold an sAutoPointer (or re-find the camera each time).

<a id="ui-39"></a>
#### UI-39: Multiplayer boat list: prefix match picks VIIC/41, VIIC/42 or IXC/40 for a VIIC or IXC boat; 3-letter types get double spaces

- Where: Menu/MapTools.cpp:142-182, CSubTypeList::Fill (SH3 0x004a9d50)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (worse than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ui-39)
- Kind: wrong behaviour
- Confidence: E (strings), H (exact unit class names)
- What: `strncmp(unit->m_pszClass, "SSType<name>", strlen(unit->m_pszClass))` compares only as many characters as the unit's class name has, so "SSTypeVIIC" also matches "SSTypeVIIC/41" and "/42", and the last match wins. The name is cut with `names[j][4] = 0` after the first year, which leaves "IIA " (with a trailing space) for the 3-letter types, so later entries read "IIA  (1940)".
- Trigger/effect: the multiplayer boat selection preselects the wrong variant, and some labels have double spaces.
- Fix idea: compare the full strings (`!strcmpi`); cut at `strlen` of the base name.

<a id="ui-40"></a>
#### UI-40: Intro movie: a graph error or abort never ends the playback loop; COM is not uninitialised on the no-VMR9 path

- Where: Intro/Windowless.cpp HandleGraphEvent (INTRO 0x10001cc0; only EC_COMPLETE calls CloseClip), PlayMovieInWindow loop (INTRO 0x10002040), PlayIntroMovie (INTRO 0x100023d0; the VerifyVMR9 failure path returns without CoUninitialize)
- Origin: original (the DirectX SDK sample cut down)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-40)
- Kind: hang (until a key or click), leak
- Confidence: H
- What: EC_ERRORABORT and EC_USERABORT (codec failure, device loss) stop the graph, but `g_bPlaying` stays TRUE. The loop sleeps and pumps messages forever, and only ESC, Space or a click on the game window ends it.
- Trigger/effect: a broken intro movie or codec leaves a black screen until the player presses a key. If the window lost focus, it looks like a hang.
- Fix idea: call CloseClip on EC_ERRORABORT, EC_USERABORT and EC_ERROR_STILLPLAYING; CoUninitialize on every successful CoInitializeEx.

<a id="ui-41"></a>
#### UI-41: Gun sight: m_items indexed by the gun's ammo index without a bound

- Where: Menu/GunSight.cpp:91-108, CGunSight::Select (SH3 0x004aee10); Init 69-80 (FindByID results unchecked)
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-41)
- Kind: crash (out-of-bounds read)
- Confidence: H
- What: `int cur = gun->m_curAmmo; if (m_items[cur]) ...` with m_items[4] (m_count 4), while the gun has `m_ammo[7]`. A gun whose current ammo index is 4 or more reads past the array.
- Trigger/effect: gun mods with more than 4 ammo types.
- Fix idea: `if (cur >= 0 && cur < m_count && m_items[cur])`.

<a id="ui-42"></a>
#### UI-42: Map icons indexed by the contact's size class, which can be -1 or come raw from a save

- Where: Menu/NavMap.cpp:1935, 1953, 2465 (`g_mapIcons[GetUnitCategory(type)][c->m_nSizeClass]`; DrawContacts SH3 0x004a6c20 and DrawUnits); m_nSizeClass is -1 from sUnitContact::Init (Mission/MisContacts.cpp:453) and read raw from the save (MisContacts.cpp:943)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-42)
- Kind: crash (out-of-bounds read)
- Confidence: H
- What: g_mapIcons[5][4]. A size class of -1 reads the previous row's last entry, or for category 0 memory before the array, as an sMaterial*. DrawSymbol then dereferences `mat->textures[0]`. A size class of 4 or more from a damaged save reads past the array.
- Trigger/effect: a contact drawn before its first report sets the size class, or a damaged save.
- Fix idea: clamp the size class to 0..3 at use.

<a id="ui-43"></a>
#### UI-43: LoadMapMaterials: unbounded %s into tga[260], and stale values when a key is missing

- Where: Menu/NavMap.cpp:2330-2361, LoadMapMaterials (SH3 0x004a8400)
- Origin: original
- Category: A
- Cause review: confirmed for the overflow; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-43)
- Kind: corruption (stack), wrong behaviour
- Confidence: H
- What: `sscanf(str, "0x%x,0x%x,%s", &w, &h, tga)` has no width. In the MatSymb loop, w, h and tga are not reset, so a missing key reuses the previous icon.
- Trigger/effect: a Maps.cfg with long paths overflows the stack; a missing icon key shows a duplicate icon.
- Fix idea: `%259s`; reset tga to "" before each read.

<a id="ui-44"></a>
#### UI-44: Loading page: strcpy of the mission path into path[0x200]; briefing copy unterminated

- Where: Menu/PageLoading.cpp:395 onward, CLoadingPage::Start (SH3 0x00493ce0): `strcpy(path, g_LastMission)` (g_LastMission holds up to 0x400 bytes), `strncpy(m_text, ...m_desc, 10000)` into m_text[10000]
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-44)
- Kind: corruption (stack)
- Confidence: H (needs user or save paths longer than 511 characters, or a patrol description of 10000 characters or more)
- What: see Where.
- Trigger/effect: rare, but possible with a deep user folder.
- Fix idea: bounded copies with termination.

<a id="ui-45"></a>
#### UI-45: Crew order that is not accepted is re-posted without its second and third parameters

- Where: sh3commands/InOutCmd/AI_SM_Actions.cpp:175-184, OrdersQueue::Execute (SH3 0x00516be0)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-45)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ui-45)
- Kind: wrong behaviour
- Confidence: H (which crew-flagged commands carry p2/p3 in practice)
- What: `if (!IsCrewOrderAccepted(cmd, member)) { SH3Commands::PostCommand(cmd, p1, 0, 0); return; }`. Orders that use p2 (for example Set_depth's emergency flag) or p3 lose them on this path.
- Trigger/effect: orders given while no crew unit can take them run with default flags.
- Fix idea: pass p2 and p3 through.

<a id="ui-46"></a>
#### UI-46: Command and context names copied into fixed buffers without a bound

- Where: sh3commands/SH3Commands.cpp:205-226 (SH3Commands::GetCommandID, SH3 0x0050f1c0: copies into buf[128] until a non-alphanumeric character), 35-46 (GetCrewGroup, SH3 0x0050ed50: `strcpy(buf[128], name)`), called with cfg values (Commands_<lang>.cfg Name/GoBack, Dials.cfg Cmd, Patterns.cfg Command, menu cfg) and state-machine action arguments (OrdersQueue::PeekOrder)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-46)
- Kind: corruption (stack)
- Confidence: H (data)
- What: see Where.
- Trigger/effect: a name of 128 characters or more in a cfg or AI graph overflows the stack.
- Fix idea: bound the copies to 127 characters.

<a id="ui-47"></a>
#### UI-47: Gui dials: tube loops not bounded to the six tube slots; the wire-guided test always uses tube -1

- Where: Menu/Gui/Dials.cpp:311 onward, CGuiDials::Action (SH3 0x004a1c40): `m_values[48 + i]` and `DIALS_EXTRA[i]` for `i < GetTubeCount()`; `int sel = -1; ... if (sel != -1 && IsTubeSelected(i)) sel = i;` (never true) then `IsWireGuided(sel)`
- Origin: original (the source comment already says the sel test never fires)
- Category: B (the wire-guided lamp would start to work)
- Behaviour review: kept as is (not a bug); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ui-47)
- Kind: wrong behaviour, corruption (in-object for more than 6 tubes)
- Confidence: E
- What: boats with more than 6 tubes overwrite m_values[54..] and m_extra[6..] (most of which are rewritten afterwards); more than 12 tubes write past m_extra. The extra slot 6 (wire-guided tube with automatic speed) always tests tube -1.
- Trigger/effect: the wire-guided indicator never lights; mod boats with more than 6 tubes get wrong dial values.
- Fix idea: `sel == -1 && ...`; bound the loops to 6.

<a id="ui-48"></a>
#### UI-48: CMenuStrings language reload compares old text pointers into a freed ini

- Where: menubase/menumanagers.cpp:625-653 (CMenuStrings::Load, SH3 0x004ca680), menubase.cpp:246-254 (MenuText::RemapText) and menucontrols.cpp RemapText overrides
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-48)
- Kind: wrong behaviour
- Confidence: H (only on a run-time language change; any code that keeps a GetString pointer outside a MenuText dangles)
- What: `m_ini.Destroy()` frees all the old strings before RemapTexts compares the item pointers against `m_old[]`. Items whose texts were copied, or that keep GetString pointers in their own members (pages, list box type-0 entries outside the table, crew message caches), are not remapped and point into freed memory. The string count is fixed by the first file, so a second language with more entries is cut and one with fewer is padded with "".
- Trigger/effect: a language switch from the options page without a restart can show garbage or crash on stale pointers.
- Fix idea: destroy the old ini only after the remap, or reload the menus.


#### UI-49: ShowRadioMessage leaks its text buffer when there is no player unit

- Where: Menu/RadioReports.cpp CRadioReports::ShowRadioMessage (SH3 0x004917d0)
- Origin: original (found 2026-12-19 by the leak sweep)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ui-49)
- Kind: leak
- Confidence: E
- What: the buffer `new char[strlen(text) + 0x400]` is allocated before the player-unit test; the only delete[] is inside it.
- Trigger/effect: a radio message (campaign radio, mission event, BdU reply, Stiebler BdU radio) with no player unit: multiplayer, an observer state, a mission without a player boat; about 1 KB plus the text per such message.
- Fix idea: Menu/RadioReports.cpp, gated by [Stability] Enabled: delete[] when there is no player unit.

### Kernel / FileManager / Utils / sound / our patches (KRN)

<a id="krn-01"></a>
#### KRN-01: ResetDevice failure leaves PrimVB NULL and the draw-list VBs released but not nulled (CTD / double Release)

- Where: Kernel/OTLENG_dx.CPP:580-632, ResetDevice (KERNEL 0x10011350); PresentFrame 0x100115c0 (line 684); SetSwapInterval 0x10011520
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-01)
- Kind: crash
- Confidence: E (path); H (how often Reset fails)
- What: before `Reset`, the function runs `PrimVB->Release(); PrimVB = 0;` and `dl->vb->Release()` for every remap draw list, without setting `dl->vb = 0`. Only the success branch recreates them; the code that recreates PrimVB is in InitRenderStates. When `Reset` fails, the function returns 0 with PrimVB NULL and dangling dl->vb pointers.
- Trigger/effect: Reset fails, for example with D3DERR_DEVICELOST (lost again between the test and the Reset), OUTOFVIDEOMEMORY, or INVALIDCALL from a D3DPOOL_DEFAULT resource still alive (a d3d9 wrapper, or another plugin). Two crash paths follow:
  - The next primitive flush calls `PrimVB->Lock` (line 815) on NULL.
  - Every later PresentFrame sees DEVICENOTRESET again and runs ResetDevice again. That calls `PrimVB->Release()` on NULL and releases the stale draw-list VBs a second time.
  The result is a CTD after alt-tab or resume from sleep. Callers ignore the 0 return (Game.cpp:309, PageLoading.cpp).
- Fix idea: test PrimVB, null each `dl->vb` after Release, and make ResetDevice re-entrant: on failure, keep a "needs reset" state and skip rendering until Reset succeeds.

<a id="krn-02"></a>
#### KRN-02: texture-data chunk tests `pendingTex` instead of `*pendingTex` after NewTexture (NULL deref)

- Where: Kernel/Load.cpp:317-323, cEngAnswer::Answer case 3 (KERNEL 0x100078a0)
- Origin: original (FUNC-EQ)
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-02)
- Kind: crash
- Confidence: E
- What: the code is `*pendingTex = NewTexture(...); if (!pendingTex) break; (*pendingTex)->refcount++;`. NewTexture returns 0 when the device cannot take the compressed format (TexFormat 12, KernelImpl_Load.h:31). The test checks the slot pointer, which is never 0 here, so the next line dereferences NULL.
- Trigger/effect: a scene file with embedded DXT texture data, on a device or driver that refuses DXT for that use (some wrappers, software or remote renderers). The game crashes while loading the model.
- Fix idea: `if (!*pendingTex) { pendingTex = 0; break; }`.

<a id="krn-03"></a>
#### KRN-03: sGeometry copy constructor allocates texCoords * 8 but copies * 12 (heap overflow)

- Where: Kernel/Object.cpp:72-74, sGeometry::sGeometry(sGeometry &) (KERNEL 0x1000c9b0). Confirmed in the vanilla Kernel.dll: `shl eax,3` for the allocation at 0x1000cbde, `lea ecx,[eax+eax*2]; shl ecx,2` for the memcpy at 0x1000cc0b.
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-03)
- Kind: corruption (memory)
- Confidence: E
- What: when a controller animates the source's texture coordinates (`sharedFlags & 2`), the code runs `texCoords = new char[numTexCoords * 8]; memcpy(texCoords, o.texCoords, numTexCoords * 12);`. sGeometry::Load also allocates 8 bytes per coordinate. The copy writes numTexCoords*4 bytes past the new block and reads the same amount past the source block.
- Trigger/effect: cloning a geometry that has a UV-animation controller (Answer chunk 10 category 6 = sFloatArrayController on texCoords). Cloning happens through Answer case 4 when a geometry is shared, the CloneGeometry binding, sObject clones, and utl::CloneObject. The heap corruption shows up later as random CTDs (scrolling textures, animated water or flags in mods).
- Fix idea: use `numTexCoords * 8` for the memcpy.

<a id="krn-04"></a>
#### KRN-04: cEngAnswer::CreateTexture: fopen unchecked after _stat; unbounded strcpy/strcat into path[0x200]; the texture keeps a pointer to a freed buffer

- Where: Kernel/Load.cpp:74-100, cEngAnswer::CreateTexture (KERNEL 0x10007690); Load.cpp:298-317 (Answer case 3); sTexture ctor TEXMGR_dx.CPP:48
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-04)
- Kind: crash / corruption
- Confidence: E (fopen, strcat); H (dangling pixels)
- What: there are four defects:
  - After a successful `_stat`, the code runs `fopen(path,"rb")` and goes straight to fseek/ftell/fread/fclose with no NULL test. The open can fail with a sharing violation, missing rights, or a file being replaced.
  - `strcat(path, name)` takes `name` from the chunk without a length bound; `path` is 0x200 bytes (Kernel.h:2058).
  - In case 3 (!fromFile), when `fopen(path,"wb")` fails and WriteMessage is NULL, the code continues into `fwrite(...,NULL)`.
  - NewTexture stores `buf` (and in case 3 the stream's `data`) as `sTexture::pixels`. CreateTexture then deletes `buf`, and `data` is freed by the next chunk. sTexture::Update/Load re-read `pixels` when `renderTarget` is false: dataFormat 2 runs `gliReadTGA(pixels)`. I could not settle whether this is reached in the game.
- Trigger/effect: a model texture locked by another program gives a CTD while loading. An over-long texture name in a mod overflows the buffer.
- Fix idea: check fopen; bound the path with `_snprintf`/`StrCopyN`; null `pixels` after the upload when the caller frees the buffer.

<a id="krn-05"></a>
#### KRN-05: scene chunk counts are not bounded by the chunk size (heap over-reads)

- Where: Kernel/Load.cpp:186-197 (materials, Answer case 4), 207-210 (visible sectors), 645-654 (sObject::Load vertex colours, KERNEL 0x10009600), 703-785 (sGeometry::Load, KERNEL 0x10009d60)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-05)
- Kind: crash / corruption
- Confidence: E (code); H (needs damaged or modded data)
- What: none of these counts is checked against `size`:
  - Answer case 4: the material count `d[10]`.
  - The sector's `d[-1]` visible-sector count (only the start position is tested).
  - sGeometry::Load: `numVertices`, `numFaces`, and the face vertex indices are taken unchecked; the faces are later used as `vertices[faceIndices[i][k]]`.
  - sObject::Load computes `n = min(count, numVertices)` but then copies `for (i < geometry->numVertices)` colours, so a chunk with fewer colours than vertices reads past its data.
- Trigger/effect: a broken or modded .dat file gives out-of-bounds reads, wrong vertex colours or a CTD on load. The K2 TMAP finding is the same class.
- Fix idea: validate every count against the remaining chunk bytes; in sObject::Load, loop to `n`.

<a id="krn-06"></a>
#### KRN-06: Answer case 10 sub-object controllers: Create() result used unchecked

- Where: Kernel/Load.cpp:534-545, cEngAnswer::Answer (KERNEL 0x100078a0)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-06)
- Kind: crash
- Confidence: H
- What: the code runs `c = sRuntimeClass::Create(data + 0x11, list, ...); memcpy(c->ID, data, 8);` with no `if (!c)`. The 1001 and "any" cases do have the test. The class was found (n > 7 needs GetRuntimeClass), but a plugin's CreateInstance can return 0.
- Trigger/effect: a plugin class whose CreateInstance fails gives a CTD on scene load.
- Fix idea: `if (!c) return 0;`.

<a id="krn-07"></a>
#### KRN-07: unchecked D3D resource creation (render targets, screen copies, draw-list buffers)

- Where: Kernel/TEXMGR_dx.CPP:150-170 and 300-307, sTexture::Load (KERNEL 0x10019910); OTLENG_dx.CPP:2591-2613 (sGeometry::CreateDrawList 0x10015e50), 620-623 (ResetDevice), 2988-2994 (sPointSpriteGeometry::CreateDrawList 0x10017250)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-07)
- Kind: crash
- Confidence: E (path); H (needs VRAM exhaustion or a refused size or format)
- What: `CreateTexture`/`CreateCubeTexture` into `d->tex` are followed by `GetSurfaceLevel(0,&s)` on the result and `s->GetDesc` with `s` uninitialised. `CreateVertexBuffer`/`CreateIndexBuffer` are followed by `->Lock`. No HRESULT or NULL is tested anywhere.
- Trigger/effect: render-target and screen-copy textures are DEFAULT pool at back-buffer size. They get bigger with the modernization build's native resolution and with MSAA, and they are re-created at every device reset. Running out of video memory then gives a CTD instead of a missing effect.
- Fix idea: test every create, skip the effect or texture on failure, and keep `d->tex` NULL (MakeActive already tolerates a NULL texture).

<a id="krn-08"></a>
#### KRN-08: sKeyController::Action key search runs below key 0; equal key times divide by zero

- Where: Kernel/Kernel.cpp:294-306, sKeyController::Action (KERNEL 0x10004690)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-08)
- Kind: crash / hang / wrong behaviour
- Confidence: H
- What: the search is `for(;;){ if (k < last && keyTimes[k] <= dt) {...} else k--; }`. When the clamped time is below `keyTimes[0]` (a track whose first key is not at t=0), `k` goes negative and the loop reads `keyTimes[-1]`, `keyTimes[-2]` and so on. It stops only when garbage satisfies the test, and the garbage `k` then indexes keyValues. A NaN `time` never satisfies a compare, so the loop walks memory until it faults. Two consecutive keys with equal times give `(dt - t_k) / 0` = inf or NaN, written to the animated target.
- Trigger/effect: animation tracks from mods or exporters with a leading offset or duplicate keys give a CTD, a hang, or objects vanishing because of a NaN transform.
- Fix idea: clamp `k >= 0`; return the first key when `dt < keyTimes[0]`; guard a zero interval.

<a id="krn-09"></a>
#### KRN-09: quaternion and other key controllers with 0 or 1 keys read past their keys; quat cache is NULL

- Where: Kernel/Kernel.cpp:508-525 (sQuatController::Load 0x10004dc0), 528-546 (ComputeValue 0x10004ea0), 549-564 (Reset 0x10004f50); Object.cpp:16-20 (EngAlloc 0x1000c5b0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-09)
- Kind: crash / corruption
- Confidence: H (data dependent)
- What: Load allocates `cache = new float[(keyCount - 1) * 4]`:
  - With one key this is EngAlloc(0), which returns NULL. Reset then calls `ComputeValue(0,0)`, which reads `cache[3]` and `q[1]` from NULL, out of bounds.
  - With flag 0x80, Reset also runs `InitCacheData(0)` and writes into that NULL block.
  - With zero keys the allocation size is negative, so the allocation is huge or fails.
  The other controllers' `Reset` → `ComputeValue(0,0)` read key index 1 with a single key (heap over-read).
- Trigger/effect: a single-key rotation track (static pose) gives a CTD when the controller is reset (a game Reset message, or a loop restart).
- Fix idea: in Reset/ComputeValue, use key 0 directly when `keyCount < 2`; allocate the cache only for keyCount >= 2.

<a id="krn-10"></a>
#### KRN-10: EngAlloc crashes on allocation failure and returns NULL for size 0

- Where: Kernel/Object.cpp:16-21, EngAlloc (KERNEL 0x1000c5b0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-10)
- Kind: crash
- Confidence: H (what `_msize(NULL)` does in msvcr71)
- What: the code is `if (size) allocsize += _msize(p = malloc(size));`. When malloc fails, `_msize(NULL)` is called (HeapSize on NULL), so every caller's `if (!p)` test is dead and out of memory faults inside the allocator. Size 0 returns NULL, which callers such as KRN-09 dereference.
- Trigger/effect: the long-session out-of-memory case (the 2 GB address space of a 32-bit process with high-resolution mods) is a CTD inside EngAlloc.
- Fix idea: `p = malloc(size ? size : 1); if (p) allocsize += _msize(p);`.

<a id="krn-11"></a>
#### KRN-11: sBiCubicEvaluator::ComputeMeshNormals iterates without an iteration cap

- Where: Kernel/Math.cpp:818-910 (KERNEL 0x1000c050)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-11)
- Kind: hang
- Confidence: H
- What: the relaxation loop is `do { ... } while (maxd > tol2);` with no maximum count. Degenerate faces (`inv = -1/0`) give NaN, which ends the loop, but an oscillating, non-converging mesh never ends.
- Trigger/effect: a freeze while building a terrain or bicubic mesh from unusual data.
- Fix idea: cap the iterations (for example at 1000).

<a id="krn-12"></a>
#### KRN-12: geometry stripped to its draw list keeps numFaces with faceIndices/faces = NULL

- Where: Kernel/Load.cpp:663-694 (sObject::Load 0x10009600); used by Utils/Geometry.cpp:526-547 IntersectSphereMesh (UTILS 0x100051a0) and FaceOutside (0x10003ee0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-12)
- Kind: crash
- Confidence: H (needs a collision query on such a geometry)
- What: for `(flags & 3) == 3` the vertices, faces and faceIndices are freed and `numVertices = 0`, but `numFaces` is not reset. IntersectSphereMesh then loops `numFaces` and dereferences `geom->faceIndices[i]`, which is NULL. sGeometry::RayIntersect tests `faceIndices`; IntersectSphereMesh does not.
- Trigger/effect: a sphere/mesh collision test against a draw-list-only geometry gives a CTD.
- Fix idea: set `numFaces = 0` (or keep the face data) in the strip path; test `faceIndices` in IntersectSphereMesh.

<a id="krn-13"></a>
#### KRN-13: MSAA query-scale table is 32 slots round-robin (wrong occlusion counts)

- Where: Kernel/MultiSample.cpp:381-411, MS_QueryBegin / MS_QueryResult
- Origin: ours (modernization)
- Category: B (visual: sun glare and occlusion-driven effects)
- Cause review: ours; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-13)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#krn-13)
- Kind: wrong behaviour
- Confidence: H
- What: queries are keyed by object address in 32 slots that are reused in turn. With more than 32 live sOcclusionQuery objects, a query's slot is overwritten. Its result then comes back unscaled (counted in samples) or keeps a stale "on target" flag. A deleted query's address reused by a new query keeps the old flag until its next Begin. That is harmless only because Begin rewrites the flag.
- Trigger/effect: with AntiAliasing on, flare or halo visibility from a query can be N times too large.
- Fix idea: store the flag in the sOcclusionQuery object (a spare field) or use a larger hash table.

<a id="krn-14"></a>
#### KRN-14: cAnswer::Load passes the previous chunk's data to Answer for a 0-size chunk

- Where: Kernel/cServer/cServer.cpp:1257-1287 range, cAnswer::Load (KERNEL 0x10047270); source lines 213-234
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-14)
- Kind: wrong behaviour / corruption
- Confidence: H
- What: when `header[2] == 0`, `data` keeps the previous chunk's buffer while dataSize is 0. Answer cases that ignore `size` (4, 2, 13, 8, 10) parse the stale bytes as a new chunk.
- Trigger/effect: a damaged .dat file creates duplicate or garbage objects.
- Fix idea: skip, or EngFree and null `data`, for empty chunks.

<a id="krn-20"></a>
#### KRN-20: CIniFile::FindSection returns a section with a different name on a hash collision

- Where: FileManager/IniFile.cpp:629-636, CIniFile::FindSection (FILEMANAGER 0x10005760)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-20)
- Kind: corruption (save/config data)
- Confidence: E (code); H (collisions in real files)
- What: the code runs `it = SECTION_MAP->find(h); ... s = it->second; if (s->name && !strcmp(...)) m_pLastSection = s; return s;`. It returns `s` even when the names differ, and never walks the multimap's other entries with the same hash. The hash is `h*33+c` (IniFileData.h), which collides easily: 'A' and 'b' differ by 33, so "x1b" and "x2A" collide, and crypted files hash scrambled bytes.
- Trigger/effect: Get/SetPrivateProfileString on a missing section whose name collides with an existing one returns the other section's values, or writes into it. FindSectionEntry then runs in the wrong section, and SaveFile stores the result in configs or career files.
- Fix idea: iterate `equal_range(h)` and return only an exact name match (0 otherwise).

<a id="krn-21"></a>
#### KRN-21: DeleteSection leaves a nameless node in the list; FindSection's successor shortcut runs strcmp(NULL)

- Where: FileManager/IniFile.cpp:531-564 (DeleteSection 0x10005a80), 622-627 (FindSection 0x10005760); caller SH3/Pages/CampaignUtils.cpp:354 LoadPlayerSubmarine (delete and re-create "PLAYER_SUBMARINE")
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-21)
- Kind: crash / leak
- Confidence: E (path); H (order of lookups)
- What: DeleteSection frees `name` and the entries but keeps the node, with its old `hash`, in `m_pSections`. FindSection's second fast path is `s = m_pLastSection->next; if (s && s->hash == h && !strcmp(s->name, buf))`. It has no `s->name` test, unlike the first fast path.
- Trigger/effect: after DeleteSection("X") and the re-creation of X at the end of the list, the crash needs two lookups in a row:
  1. A lookup of the section just before the dead node, which sets m_pLastSection.
  2. A lookup of "X".
  The second lookup matches the dead node's hash and calls strcmp(NULL), which is a CTD. Dead nodes also pile up, one per call, and are written out as blank lines.
- Fix idea: unlink and free the node in DeleteSection; add `s->name &&` to the successor test.

<a id="krn-22"></a>
#### KRN-22: CreateIniData returns early without fclose, and leaves an empty file object that SaveFile writes back

- Where: FileManager/IniFile.cpp:715-737, CIniFile::CreateIniData (FILEMANAGER 0x10005dc0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-22)
- Kind: corruption (config/save) / leak
- Confidence: E
- What: `m_szFileName` is set and the file opened. Then a CIniFile created as crypted refuses a plain file (`return false`), or a crypted file of 1 byte returns false, both without `fclose(fp)`. The object stays empty but named after the file.
- Trigger/effect: the handle leaks. The caller ignores the failure (for example `g_MainCfg.CreateIniData`, PageLoadCareer's CreateIniData/SaveFile pairs), so the next SetPrivateProfile* + SaveFile(true) overwrites the user's file with only the new keys. A crypted career file edited by hand to plain text is wiped.
- Fix idea: fclose on every exit; clear m_szFileName on failure (SaveFileAs then refuses); return the failure to the callers.

<a id="krn-23"></a>
#### KRN-23: big-file index keyed only by name hash: lookups can return another file

- Where: FileManager/BigFile.cpp:171-224, CBigFileManager::FindFile (FILEMANAGER 0x10001ff0), OpenBigFile 0x10002390
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-23)
- Kind: wrong behaviour / corruption (data read)
- Confidence: H (needs big files in use and a colliding pair)
- What: `std::map<hash, entry>` with no name compare (the same h*33+c hash as KRN-20). FindFile returns the entry for any name with the same hash. FileExists is true for files that are not archived, and FileRead returns another file's bytes. The first archive that loaded a hash wins over the others.
- Trigger/effect: the wrong texture or data file is loaded.
- Fix idea: compare `e->name` in FindFile (multimap plus name check).

<a id="krn-30"></a>
#### KRN-30: CVarSet::Test checks `v >= hi` instead of `v <= hi` (state-machine "...VarBetween" actions)

- Where: Utils/VarSet.cpp:53-60, CVarSet::Test (UTILS 0x10007350); used by StateMachineCtl/VarActions.cpp:52, 95 (IsGlobalVarBetween / IsLocalVarBetween)
- Origin: original (the source comment notes it; it is not in the bug lists)
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-30)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A) for vanilla: no stock state machine uses these a); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#krn-30)
- Kind: wrong behaviour
- Confidence: E
- What: the test is `lo <= v && v >= hi`. A "between lo and hi" condition is true only when `v >= max(lo, hi)`.
- Trigger/effect: every .sm (crew and animation state machine) condition that uses IsGlobalVarBetween or IsLocalVarBetween fires only at or above the upper bound. Branches written for in-range values never run.
- Fix idea: `lo <= v && v <= hi`, behind a switch (it changes scripted behaviour).

<a id="krn-31"></a>
#### KRN-31: CDatRead::ReadString writes dst[-1] at the end of the stream

- Where: Utils/DatStream.cpp ReadString (UTILS 0x10001090)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-31)
- Kind: corruption (memory)
- Confidence: E (no caller found in this tree; the export is public)
- What: when `m_pCur == m_pData + m_nSize` on entry (i == 0), the loop breaks and runs `dst[i - 1] = 0`, which writes one byte before the caller's buffer.
- Trigger/effect: reading a string from an exhausted or empty stream corrupts the stack or heap by one byte.
- Fix idea: `if (i) dst[i-1] = 0; else dst[0] = 0;`.

<a id="krn-32"></a>
#### KRN-32: utl::CString(const char *) with NULL calls strcpy(buf, NULL)

- Where: Utils/CString.cpp CString::CString(char const *) (UTILS 0x10003ab0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-32)
- Kind: crash
- Confidence: E (code); H (callers passing NULL)
- What: `m_nSize = s ? strlen(s)+1 : 1;` allocates for NULL but then copies `s` with `strcpy(m_pBuf, s)`.
- Fix idea: `if (s) strcpy(...); else m_pBuf[0] = 0;`.

<a id="krn-33"></a>
#### KRN-33: CObjectLibrary::Remove uses `delete`, while Add and the destructor use DeleteMe

- Where: Utils/ObjectLibrary.cpp Remove (UTILS 0x10006040)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-33)
- Kind: crash (use-after-free)
- Confidence: E (code); no caller found in sh3.exe, CameraBehavior or gameinfo (they only Get/Add)
- What: refcounted sRefTargets are deleted regardless of their refcount. Holders such as CReportCamera::m_pFlags (camera/CameraBehavior/ReportCamera.cpp:75-86) keep raw pointers to them.
- Fix idea: `it->second->DeleteMe()`.

<a id="krn-34"></a>
#### KRN-34: TimeCompr: listeners notified while iterating the std::list; negative SetCompr index

- Where: Utils/TimeCompr.cpp vf11 (UTILS 0x10006930), SetCompr (0x100064b0) / GetCompr
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-34)
- Kind: crash / corruption
- Confidence: H
- What: vf11 calls `OnTimeStop`/`OnTimeResume` while iterating `m_listeners`. A listener that unregisters itself (vf13 → list::remove) invalidates the iterator. SetCompr/GetCompr test only `index < 15`, so a negative index writes before m_aCompr.
- Fix idea: iterate over a copy; test `index >= 0`.

<a id="krn-40"></a>
#### KRN-40: CSSource: a failed CreateSoundBuffer removes the list entry but keeps the pointer; the destructor removes it again

- Where: Sound/Sound.cpp:580-588, CSSource::CSSource (SOUND 0x10005130, FUNC-EQ); Sound.cpp:391-393 ~CSSource (0x10004d80); SoundList::Remove (Sound/SoundList.cpp)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-40)
- Kind: corruption (memory) → crash
- Confidence: E
- What: the failure path calls `g_SoundList.Remove(m_pEntry)` (which deletes the entry) and returns with `m_pEntry` still set. `~CSSource` runs `g_SoundList.Remove(m_pEntry)` before its `!m_bValid` return. That second Remove reads `prev`/`next` from freed memory, rewrites the list head or tail, and deletes the entry a second time.
- Trigger/effect: any sound whose DirectSound buffer cannot be created leaves the list and heap corrupted when its owner is destroyed. Examples: a stereo or unsupported-format file used as a 3D sound (DSBCAPS_CTRL3D needs mono), hardware buffers exhausted, out of memory. This is a classic modded-sound case, and later sounds crash or go silent at random.
- Fix idea: `m_pEntry = 0` after the Remove on the failure path.

<a id="krn-41"></a>
#### KRN-41: CPlaylist destructor races the CPL_THREAD preload thread (use-after-free)

- Where: Sound/Playlist.cpp:252-269 ~CPlaylist (SOUND 0x100023e0), 155-161 PrepareThread (0x10001e50), 542-556 Prepare (0x10002490)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-41)
- Kind: corruption (memory) → crash
- Confidence: E (path); H (playlists using PreloadMode CPL_THREAD)
- What: the thread is created at BELOW_NORMAL priority and is not joined. Until it runs, `m_ppSounds[i]` is still 0, not the -1 marker. The destructor:
  1. Frees `m_pFiles` first.
  2. Waits only for entries equal to -1.
  3. Frees `m_ppSounds`.
  A thread that starts after this, or one that is between `m_ppSounds[i] = -1` and `strcpy(s->waveName, m_pFiles[i])`, works on freed memory and stores a new SoundSource into the freed array.
- Trigger/effect: leaving a scene or menu right after a threaded playlist starts preloading gives heap corruption, then random CTDs.
- Fix idea: keep the thread handles and wait for them in the destructor (or a counter of threads not yet finished); free `m_pFiles` after the wait.

<a id="krn-42"></a>
#### KRN-42: CPlaylist calls through track slots that can be 0, -1, or without a loaded sound

- Where: Sound/Playlist.cpp:700 (Message case 5, 0x10002970), 753-760 (Action case 4 → Update after a failed Play, 0x10002b90 / 0x100032c0), 784-792 (Action's 0x80 branch `s->m_pSound->m_bStreamed`), 106-110 and 135-137 (IsLoaded 0x10001cb0 / WaitLoaded 0x10001d60: `snd->m_n178` with `m_pSound` NULL)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-42)
- Kind: crash
- Confidence: E (code); H (the playlist configurations that reach it)
- What: Update tests `s->m_pSound &&`, but IsLoaded, WaitLoaded and the Action 0x80 branch dereference `m_pSound` without a test, and `m_pSound` is NULL when a track file cannot be opened. `snd[m_nCurrent]->IsEnded()` in case 5 runs while the current slot can still be 0: Prepare on a worker thread sets nothing until the thread runs. Shuffle mode can draw the same track again; without preload, Switch then deletes it and prepares it again. Status 4 calls `Update(dt)` even when `Play` failed (slot 0).
- Trigger/effect: a missing or unreadable mp3/ogg/wav in a playlist directory (radio or gramophone mods), or shuffle with no delay, gives a CTD.
- Fix idea: test the slot (not 0 or -1) and `m_pSound` before every call; in case 4, call Update only after Play succeeded.

<a id="krn-43"></a>
#### KRN-43: playlist preload thread creates sounds while the main thread uses the same unsynchronised lists

- Where: Sound/Playlist.cpp:54-92 PrepareSound (SOUND 0x10001ae0) on PrepareThread; Sound/Sound.cpp CSSource ctor (g_SoundList.Add, the sHolderList link into g_pSourceList, FindLoaded), SoundFile.cpp g_FileCache
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-43)
- Kind: corruption (memory) / crash
- Confidence: H
- What: g_SoundList, g_pSourceList and the MemoryFileCache are linked lists and arrays with no locking. The worker thread appends to them (and reads them in FindLoaded) while the main thread plays, stops, removes or iterates them (SoundList::DisableAll/EnableAll, ~CSSource).
- Trigger/effect: rare list corruption or crashes with threaded playlists, more likely on multi-core CPUs than on the 2005 single-core target.
- Fix idea: drop CPL_THREAD (treat it as CPL_UPDATE) or guard the lists with a critical section.

<a id="krn-44"></a>
#### KRN-44: SdMusic destructor waits at most 3 s for the loader thread, then frees what the thread writes

- Where: SH3Sound/SdMusic.cpp:282-293 ~SdMusic (SH3SOUND 0x10003e30); Load 0x100039d0 / MusicLoadThread 0x10004530
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-44)
- Kind: corruption (memory)
- Confidence: E (path); H (a load longer than 3 s)
- What: `for (n < 200 && !m_bLoaded) Sleep(15);` then the object is freed. A loader thread still reading a large WAV track later writes `m_Load.m_nSize`, `m_pData`, `m_bLoaded` and `m_bOwned` into the freed object, and its buffer leaks.
- Trigger/effect: quitting a mission or the game while a music track loads from a slow disk (big WAVs, an HDD, or antivirus scanning) causes heap corruption and a crash on exit or in the next mission.
- Fix idea: keep the thread handle and WaitForSingleObject (INFINITE, or long with a cancel flag).

<a id="krn-45"></a>
#### KRN-45: SdMusic indexes music states and tracks without bounds or NULL tests

- Where: SH3Sound/SdMusic.cpp:489-503 StartLoad (SH3SOUND 0x10004540), 362 Switch (0x10004160), 182-188 / 296-323 Action / GetState
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-45)
- Kind: crash
- Confidence: E
- What: StartLoad uses `m_pStates[m_nState].m_nTracks` and `.m_pTracks[m_nTrack]`, and Switch does the same in its strcmp. There are three unguarded cases:
  - `m_pStates` is NULL when music.cfg is missing or has `States=0`; the first Action still calls StartLoad because `m_nOldState < 0`.
  - GetState returns indices up to 7, beyond `m_nStates` when a mod's music.cfg has fewer states.
  - A state with `Tracks=0` has `m_pTracks == NULL`, and `strcmp`/`strcpy` read it.
- Trigger/effect: removing or trimming music.cfg (a common way to "disable music") gives a CTD in the first 3D frame or menu.
- Fix idea: return when `m_nStates == 0`; clamp `m_nState < m_nStates`; skip states without tracks.

<a id="krn-46"></a>
#### KRN-46: SdMusic: an unchecked CreateThread means an endless wait; "loaded" is published before "owned"

- Where: SH3Sound/SdMusic.cpp:505-507 StartLoad (0x10004540), 474-476 Load (0x100039d0), 383-386 Switch (0x10004160)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-46)
- Kind: hang / wrong behaviour
- Confidence: E (CreateThread unchecked); H (the race)
- What: if CreateThread fails, `m_bLoaded` stays false and the next StartLoad/Switch spins `while (!m_bLoaded) Sleep(15);` forever. Load sets `m_bLoaded = true` before `m_bOwned = true`, with no barrier between the two stores. The main thread can see loaded but not owned, return from Switch after it already deleted the current track (m_bNewTrack path), and leave m_pTrack NULL. The end-of-track test needs m_pTrack, so the music stops until a state change.
- Fix idea: test the handle (set m_bLoaded = true on failure); set m_bOwned first, then m_bLoaded (with InterlockedExchange).

<a id="krn-47"></a>
#### KRN-47: SdSpeechCtl copies the 0x104-byte voice path into a 0x100 field

- Where: SH3Sound/SdSpeechCtl.cpp:25 (SH3SOUND 0x100062d0); Utils/Language.cpp s_szVoicePath[0x104]
- Origin: original
- Category: A
- Cause review: not a bug; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-47)
- Kind: corruption (memory)
- Confidence: H (needs a 256-259 character [Speech] path in Localization.cfg)
- What: `strcpy(m_szBaseFolder /*0x100*/, GetVoiceShortPath() /*up to 0x103 chars*/)`.
- Fix idea: StrCopyN with sizeof.

<a id="krn-50"></a>
#### KRN-50: LipsSync drops morph set 0 when it has fewer than 2 neutral targets but keeps m_pCurrent; Play then dereferences NULL

- Where: LipsSync/LipsSync.cpp:236-256 Action (LIPSSYNC 0x100033fe), 54 Play (0x100022e4)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-50)
- Kind: crash
- Confidence: E (path); H (data: a head whose "SpeechNormal" morph has < 2 targets)
- What: for i == 0 the code sets `m_pCurrent = c` and then `if (m_nNeutral < 2 ...) { m->Release(); delete m; m_ppMorphs[i] = 0; }`. m_pCurrent stays set, so the init succeeds. The next queued phrase calls `Play`, which runs `m_ppMorphs[0]->Resize(n)` on NULL.
- Trigger/effect: a custom crew head mesh with a minimal speech morph gives a CTD on the first crew voice line.
- Fix idea: when set 0 is dropped, clear m_pCurrent too (or test m_ppMorphs[0] in Play).

<a id="krn-55"></a>
#### KRN-55: CDrawingObject destructor does not free its children

- Where: DrawLib/DrawingObjects.cpp:25-28, ~CDrawingObject (DRAWLIB 0x100026b0)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-55)
- Kind: leak
- Confidence: E
- What: only `m_pName` is freed. Child objects added with AddChild stay allocated, while the layer destructor deletes only its top-level list.
- Trigger/effect: a small leak per destroyed drawing tree.
- Fix idea: `while (m_pChildren) delete m_pChildren;`.

<a id="krn-60"></a>
#### KRN-60: wolfpack marker list keeps raw CUnit pointers for the whole scene; PlaceOne writes through them

- Where: CommunityPatches/CPWolfpack.cpp:44-54 PlaceOne, CPHsieCoreCalc.cpp:94-116 MarkerStep, g_cps.hsie.markers
- Origin: community patch (H.sie V16B1 logic reproduced)
- Patch block: [HSie]: a new Fix key (e.g. FixWolfpackStaleUnits), default 1 = check the unit is still alive before PlaceOne; 0 = H.sie's behaviour
- Category: A
- Cause review: ours; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-60)
- Kind: corruption (memory)
- Confidence: H (needs a parked pack unit to be deleted during the scene)
- What: up to 12 `CUnit*` are collected in the first unit pass after LoadScene and used many hours of game time later. PlaceOne reads and writes `u->m_dX`/`m_dZ`. A unit that the campaign layer removed in between (destroyed, expired or recycled) leaves a dangling pointer. The X/Z test is done on freed memory, and a write follows when the bytes happen to match.
- Fix idea: before use, check that the pointer is still in CMisUnitsConfig's unit list (or store unit IDs).

<a id="krn-61"></a>
#### KRN-61: Smoke/Fido speech substitution assumes a one-digit voice prefix

- Where: SH3Sound/CPSound.cpp:37-58, CPSnd_SpeechName
- Origin: ours / community patch (GWX cave semantics)
- Patch block: [Stiebler]: a new Fix key (e.g. FixSpeechVoicePrefix), default 1 = match the phrase after the voice folder; 0 = the cave's one-digit test. The past-the-end read is fixed in both settings
- Category: B
- Behaviour review: visible, gets a switch (milder than the entry (stock voices are 1 to 9, where it works)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#krn-61)
- Kind: wrong behaviour
- Confidence: H
- What: the code tests `file[2] == 'W'` and `strcmp(file + 8, ...)` on names like "4\WaO_K_Ship_spotted". With voice variant 10-100 (LipsSync allows up to 100) the prefix is longer, so the substitution never fires. `file + 8` also reads past the end of short names such as "4\Wx".
- Fix idea: find the `\` and match after it; check `strlen(file) > 8` first.

<a id="krn-62"></a>
#### KRN-62: fixed-length compares on strings that may be shorter

- Where: CommunityPatches/CPHsieCrewCalc.cpp:180-183 UTankerDockTextOf (memcmp 11/14 bytes); CPPatrolGridCalc.cpp:71 PickGridOf (memcmp of `current`, 4 bytes); CPStieblerSimCalc.cpp:113-116 RadarTurmsOf (`key[4]`, `r[4]`)
- Origin: ours
- Patch block: [HSie] / [Stiebler]: our own over-reads (UTankerDockText, patrol grid, RadarOnTurms); fix in code, no switch (no behaviour change)
- Category: A
- Cause review: ours; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-62)
- Kind: corruption (read) / wrong behaviour
- Confidence: H
- What: these read past the terminator of a short button text, order string or equipment name, usually only by a few bytes into the same heap block.
- Fix idea: use strncmp, or test the lengths first.

<a id="krn-65"></a>
#### KRN-65: Mod_SceneSetParameters remembers only one camera (possible compounding remap)

- Where: Modernization/Modernization.cpp:781-815, Mod_SceneSetParameters (`g.vcam`, `g.vlog`, `g.vapp`)
- Origin: ours
- Category: B
- Cause review: ours; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-65)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A): only one camera ever goes through the hook); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#krn-65)
- Kind: wrong behaviour
- Confidence: H (unsettled: depends on whether two cameras alternate through the hook with values read back from the camera)
- What: the "start again from the logical view" undo works only when the same camera is passed again. When two cameras alternate (scene camera plus a periscope or TAI view) and a caller passes values read back from a camera, the second camera's values are remapped again every frame (Hor+ and Fit): the FOV or viewport drifts. Mod_SceneEnd also restores `sx` only for `g.vcam`.
- Fix idea: keep the logical/applied pair per camera (a small table), as loadCams does.

<a id="krn-66"></a>
#### KRN-66: Mod_ViewEnterLayout overwrites its single saved state on nested or unmatched brackets

- Where: Modernization/Modernization.cpp:829-877, Mod_ViewEnterLayout / LeaveLayout
- Origin: ours
- Category: B
- Cause review: ours; see [STABILITY_FIXES.md](STABILITY_FIXES.md#krn-66)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A): every bracket in the game is matched and none i); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#krn-66)
- Kind: wrong behaviour
- Confidence: H (unsettled: needs a bracket without Mod_UiResume, or two in a row)
- What: a second ViewEnterLayout before LeaveLayout saves the already-virtual fields into `esaved`. The later restore then writes the layout-pixel view back, and the camera keeps layout-pixel viewport fields: markers and reticles are offset until the next SetParameters. A resume for a different camera leaves `g.ecam` set.
- Fix idea: ignore an Enter while `g.ecam` is set, or keep a small per-camera stack.

<a id="krn-70"></a>
#### KRN-70: A successful device reset makes sh3.exe quit (alt-tab in full screen)

- Where: SH3/Main.cpp WinMain loop (`g_pGame->Idle() == 2` -> RequestQuit); SH3/Game.cpp CGame::Idle (SH3 0x004092c0); Kernel OTLENG_dx.CPP BufferSwap tail / ResetDevice (returns 2 on success)
- Origin: original
- Category: B
- Kind: wrong behaviour (quit to desktop)
- Confidence: E
- What: BufferSwap returns ResetDevice()'s result when the device needs a reset; ResetDevice returns 2 after a successful Reset; WinMain quits on 2.
- Trigger/effect: alt-tab out of full screen and back (any device loss): the game ends without saving as soon as the device is restored.
- Fix idea: continue on 2; quit (with a message) only on a failed reset. Switchable, default off until tested (GAMEPLAY_FIXES.md).
- Behaviour review: visible, gets a switch (found in the cause review, 2026-11-27); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#krn-70)

#### A4-CPK-01: Stiebler patrol grid: a short patrol order is replaced without freeing the old string (ours)

- Where: CommunityPatches/CPPatrolGrid.cpp (Stiebler 4C patrol grid, order id 2923)
- Origin: ours (found 2026-12-19 by the leak sweep)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#a4-cpk-01)
- Kind: leak
- Confidence: E
- What: a new 5-byte block replaces m_pszPatrolArea; CMisUnitsConfig::Reset frees only the current pointer, so the old StrDup / EngAlloc string was lost (our community-patch code).
- Trigger/effect: a patrol order string shorter than 4 characters when the grid patch picks a new grid; 1-4 bytes plus a heap block once per such patrol.
- Fix idea: CommunityPatches/CPPatrolGrid.cpp: the old string is freed (EngFree) before the new one is installed.

### gap pass: sh3.exe partly read pages (GA)

<a id="ga-01"></a>
#### GA-01: "Always" answer to the crew's engage prompt never engages (the command gets a NULL contact)

- Where: PageLayout.cpp:1192-1194 and 1198, `CPageLayout::OpenCrewMenu` (SH3 0x0047db50); PageLayout.cpp:279-289 `OnCrewEvent` (SH3 0x0047b410); receiver sh3commands/InOutCmd/SubCmd.cpp:1175-1176 / 208-211 `SubCmd::ManGun`
- Origin: original (checked in sh3.exe: `call 0x47b410` at 0x47dc65 comes before the `mov [esi+0x5c8], ebx` store at 0x47dc97; OnCrewEvent pushes `[ecx+0x5c8]` at 0x47b432)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ga-01)
- Kind: wrong behaviour
- Confidence: E
- What: when an "always" answer is stored for the unit category, OpenCrewMenu calls `OnCrewEvent(m_nAutoTargeting[cat])` and returns before `m_5c8 = (int)unit`. Answer 2 is `SendCommand(0x20111, m_5c8, 0, 0)` (CMD_WA_Engage_target), and m_5c8 is 0 at that point: CloseCrewMenu sets it to 0 and the constructor clears it. `ManGun(NULL)` returns at once.
- Trigger/effect: the player answers "engage" with "always" ticked on the new-contact prompt (MisCmd::CheckClosestContacts -> 0xaaaa1003/0x200). After that, every later contact of that category is answered automatically, but the deck or flak gun is never manned or aimed. Answer 3 (0x200a6, no unit argument) works. The manual answer works, because CloseCrewMenu runs while m_5c8 still holds the unit.
- Fix idea: pass `unit` to the auto order, for example by setting `m_5c8 = (int)unit` before `OnCrewEvent` and clearing it after.

<a id="ga-02"></a>
#### GA-02: Torpedo room in port: several drag/drop swaps write to the wrong m_28 entry, so the patrol starts with a different loadout than the one shown

- Where: PageTorpedo.cpp, `CPageTorpedo::Message` drop case 0xaaaa001d (SH3 0x0040e610, STUB): lines 1250-1258, 1278-1286, 1310-1318, 1324-1332, 1338-1346, 1497-1504, 1595-1602, 1686-1693. Consumer: `InitRoom` 0x40c4b0 (PageTorpedo.cpp:496-566) copies m_28 into the room and the career.
- Origin: original. The TU map (TU_MAP_409430-41fe00.md:86-90, 283-290) lists these as "kept original slips" checked against sh3.exe. The function is still STUB (92%), so confirm each line against 0x40e610 before fixing.
- Category: B
- Behaviour review: visible, gets a switch (worse than the entry); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ga-02)
- Kind: corruption (career loadout) / wrong behaviour
- Confidence: E (code); how often it is seen depends on which slot pairs the player swaps
- What: m_28 holds the loadout: [0..3] aft external, [4..11] fore external, [12..28] fore room, [29..34] fore tubes, [35..38] aft (UpdateRoom comment, :143-144). The listed branches swap the two frames correctly on screen, but they record the result in the wrong entries:
  - rack index k (0..3) is recorded as `m_28[k + 12]` instead of `m_28[k]` (1317, 1331, 1346);
  - fore rack target `m_2c4[h + 4]` is recorded as `m_28[h + 12]` instead of `m_28[h + 4]` (1258, 1332, 1504, 1602, 1693);
  - aft rack target `m_2c4[h]` is recorded as `m_28[h + 12]` instead of `m_28[h]` (1286, 1318).
  Some of the hit tests also use ranges for a different array: `HomeHitTubeAft(x, y, 0x11, m_e4 + 0x11)` reads m_2c4[17..22] and m_pos1[21..26], which are really m_2f4[5..10] and m_pos2. These are read-only and stay inside the object, because the three pointer arrays and the position arrays are contiguous.
- Trigger/effect: example, line 1338. The player drags the aft external container (k = 0) onto fore-room slot h. The screen shows the swap. m_28[12+h] gets the container's type (correct), but m_28[12] (fore-room slot 0) gets slot h's old type and m_28[0] (the container) is not updated. UpdateRoom returns early while the boat and year are unchanged (:160-170), so InitRoom at patrol start loads this m_28. At sea the external container and fore slot 0 hold other torpedo types than the player arranged. A G7a may turn into a G7e or the reverse, and one torpedo is duplicated while another is lost. No crash: the values stay 0..10.
- Fix idea: record each side of the swap in the index range of the array it belongs to (k / h for m_2c4[0..3], h+4 for m_2c4[h+4], h+12 for m_2f4, h+35 for m_350). Also correct the hit-test ranges.

<a id="ga-03"></a>
#### GA-03: At sea, dragging an aft reserve torpedo into an empty aft tube loads the reserve slot numbered like the tube, not the one dragged

- Where: PageTorpedo.cpp:1562-1566, `CPageTorpedo::Message` drop case 2, `!m_700` branch (SH3 0x0040e610)
- Origin: original (checked in sh3.exe 0x40eb38-0x40eb9c: `HitReserveAt(x, y, 0, [esi+0x1dc] = m_d4)`, then `push ebx (h); push m_e4 + h; call [eax+0x78]`)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ga-03)
- Kind: wrong behaviour
- Confidence: E
- What: `h = HitReserveAt(x, y, 0, m_d4)` finds the empty aft tube under the cursor, then `m_848->LoadTube(m_e4 + h, h)`. LoadTube's second argument is the storage slot (SubTorpedoSys.cpp:603-626 vf30: `a[k]` of the side's bank). The dragged reserve is `m_6f8 - 2` (m_350[2..3] = aft room, the room's group 1 slots 0..1, see Action :974). The tube search is also bounded by the aft reserve count m_d4 instead of the aft tube count m_e0.
- Trigger/effect: Type IX (2 aft tubes, 2 aft reserves). Dragging reserve 2 onto tube 1 loads reserve 2 (correct by coincidence). Dragging reserve 2 onto tube 0 loads reserve 1. If reserve 1 is empty, vf30 returns 8 and nothing happens. When the two aft reserves are different types, the wrong torpedo goes into the tube. Type VII (1 + 1) is always right. With mod tables where AftResIntern != AftTubes, some tubes cannot be reached, or `LoadTube` gets a tube index past the aft tubes (vf30 rejects it).
- Fix idea: `HitReserveAt(x, y, 0, m_e0)` and `LoadTube(m_e4 + h, m_6f8 - 2)`.

<a id="ga-04"></a>
#### GA-04: Torpedo room: the "placeholder frames" loops use m_c4[1] as a bound and offset, which is right only for Type XXI

- Where: PageTorpedo.cpp:1001-1008, `CPageTorpedo::Action` (SH3 0x0040de40)
- Origin: original (sh3.exe 0x40e2ce/0x40e2d4: `mov eax,[esi+0x1d0]` (m_c4[1]), `mov ecx,0x11`)
- Category: B (UI)
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ga-04)
- Kind: wrong behaviour
- Confidence: E
- What: `for (i = 0x11; i < m_c4[1]; i++) m_2f4[i]->m_current = ...` is meant for the fore tubes m_2f4[17..17+m_e4). But m_c4[1] = ForeResIntern + ForeResExtra + ForeTubes, which is 10 for a VII/IX (stock Basic.cfg) and 23 only for Type XXI (17+0+6). So the loop does not run on any boat except the XXI. The aft loop reads `m_28[m_c4[1] + i + 12]` for aft tube i, which is m_28[35 + i] only when m_c4[1] = 23. On other boats it takes the type from a fore-room slot.
- Trigger/effect: while the room's m_50 is set and the group's m_14 value is above 0.6 (meaning not settled; possibly damage or the "unknown type" display), fore-tube pictures are not switched to the placeholder on VII/IX/II, and the aft tubes show placeholder 11 or 12 chosen from the wrong slot's type. Display only.
- Fix idea: loop `i = 0x11 .. 0x11 + m_e4` with m_28[12 + i], and use m_28[35 + i] for the aft tubes.

<a id="ga-05"></a>
#### GA-05: Torpedo slot texts: 50-byte rows overflowed by the "no crew" reload text and by fore-rack rows 18/19

- Where: PageTorpedo.cpp:859-871 `FormatReloadTime` (SH3 0x0040d9e0), 877-892 `SetSlotText` (0x40daf0), 924 `UpdateGroupSlot` case 0 (inline in Action 0x40de40); buffer PageTorpedo.h:170 `char m_370[16][0x32]` followed by `_pad_690` and m_6f4 (drag flag), m_6f8, m_6fc, m_700, m_704, m_708, m_70c, m_pos1
- Origin: original (the reconstructed view m_370[16] is 2 rows short of the 18 rows the original uses, but the pad covers them, so this part is only naming)
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-05)
- Kind: corruption (memory)
- Confidence: E (code), H (trigger)
- What: (1) when the compartment factor `m_30[type]` is 0, FormatReloadTime writes `"%s %s"` of string 0x224 and the formatted 0x94 text into a 0x32-byte row. In English that is "N/A. Not enough crew in Bow Torpedo compartment; efficiency" (about 58 bytes), and in French about 90. SetSlotText then `sprintf`s "Loading in %s" (0x1b/0x1c/0x1a) around it into buf[256] and `strcpy`s the result back into the same 50-byte row (about 70 / 110 bytes). (2) Rack rows are `idx + 8`. With fore external containers 7-8 (the page has 8 fore rack controls; stock tables stop at 6), rows 18 and 19 start at +0x6f4 and +0x726, that is on the drag state and m_pos1.
- Trigger/effect: a container transfer or tube reload is running while that torpedo compartment has no crew (factor 0). The page then rewrites the overlong text every frame. On boats with 6 fore external containers (GWX IX types), row 17 overflows into m_6f4..m_70c (drag flag set, m_6f8/m_6fc/m_704/m_708 become text bytes). Dragging is then blocked until a drop, and the French text reaches m_pos1, so containers are returned to garbage positions. Rows 0-16 overflow only into the neighbouring row's text.
- Fix idea: `_snprintf` into the row with `sizeof row - 1`, and size the text table for 20 rows (or bound ForeResExtern).

<a id="ga-06"></a>
#### GA-06: Torpedo page Action derefs the torpedo room found in network games without a NULL test

- Where: PageTorpedo.cpp:958-985, `CPageTorpedo::Action` (SH3 0x0040de40)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-06)
- Kind: crash
- Confidence: H
- What: in game modes 4-7 `m_848 = FindSubObjectByID(0, 0x372026e5, 0)` on the player's unit, then `m_848->m_groups[i]` and `m_848->m_tubes` every frame without a test. InitRoom (:483-487) at least shows "No CSubTorpedoCtrl*" and exits; Action has no test at all. The single-player path relies on InitRoom having set it.
- Trigger/effect: a network game where the player's unit has no torpedo system yet (unit not built or being replaced when the page is open) crashes when the torpedo page is shown.
- Fix idea: return from the in-game block while `m_848` is NULL.

<a id="ga-07"></a>
#### GA-07: Torpedo page network/save form: counts and slot types read from the stream are used unchecked as loop bounds and indices

- Where: PageTorpedo.cpp:1800-1814, `CTorpedoNet::Serialize` (SH3 0x00410110); users: HitSlot/HomeHit* loops (`m_d0`, `m_d4`, `m_e0`, `m_e4`, `m_dc`), Action :1002-1007 (`m_c4[1]`, `m_e0`), drop handler `m_2f4[m_d0 - 1]` (:602), InitRoom (`m_28[...] >= 11` -> MessageBox + exit(0))
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-07)
- Kind: corruption (memory) / crash
- Confidence: H (I did not settle when a read into this object happens: InstantSave posts it with flags 0x104, presumably the multiplayer save/load path)
- What: in read mode all 39 slot types and the eight counts are taken from the stream as they are. The counts later bound loops over the fixed arrays m_2c4[12] / m_2f4[23] / m_350[4] / m_pos*[] and index m_28. A type >= 11 ends the game with "Wrong torpedo configuration" at the next InitRoom.
- Trigger/effect: a damaged or foreign save or network message carrying large counts gives out-of-bounds reads and writes of MenuItem pointers, and so a CTD. A bad type gives a silent exit(0).
- Fix idea: after reading, clamp the counts to the array sizes (or recompute them from g_subAmmoCfg) and replace types outside 0..10 by 13.

<a id="ga-08"></a>
#### GA-08: Recognition manual: "previous class" on a side whose first list entry is not a warship reads m_items[-1]

- Where: PageRecognitionManual.cpp:477-488, `LastUnit` mode 0 (SH3 0x0047a2e0); reached from `PrevUnit` (0x47a560, :580-589) via Message 0x25040003 (:768-781) or StepClass(3)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-08)
- Kind: crash
- Confidence: E (path), H (needs such a side)
- What: `for (i = 0; i < n; i++) if (type outside 0..13) break; *desc = side->m_lists[0].m_items[i - 1]->m_desc;`. If entry 0 is not a warship, i is 0 and the code dereferences `m_items[-1]`, the word in front of the heap array. FirstUnit(0) returns -1 for such a side, so `m_118` is -1. PrevUnit(-1) then goes to LastUnit.
- Trigger/effect: open the manual on a nation whose first list-0 unit is a merchant or another non-warship type (data or mod dependent), then press "previous class". The result is a read through a garbage pointer, then a CTD or a garbage class shown.
- Fix idea: `if (i == 0) return -1;` before using `i - 1`.

<a id="ga-09"></a>
#### GA-09: Crew order prompt keeps the raw contact pointer while it is open; closing it reads and posts the pointer

- Where: PageLayout.cpp:1198 (`m_5c8 = (int)unit`, OpenCrewMenu 0x47db50), 899-913 `CloseCrewMenu` (0x47d020: `*(int*)(m_5c8 + 0xfc)`), 284 `OnCrewEvent` (`SendCommand(0x20111, m_5c8)` -> SubCmd::ManGun -> TargetWithDeckGun/TargetWithAAGun)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-09)
- Kind: crash (use after free)
- Confidence: H (I could not confirm whether game time runs while the "ModalMsg" prompt is shown; the prompt does not stop time itself)
- What: the unit passed with 0xaaaa1003/0x200 is an `sUnitContact*` from the contacts manager (MisCmd::CheckClosestContacts). Nothing clears m_5c8 when that contact is deleted (Selection_OnContactRemoved does not know about it). When the player answers, CloseCrewMenu reads the type at +0xfc, and answer 2 posts the pointer to ManGun, which makes it the deck/flak gun target.
- Trigger/effect: the prompt stays open while the contact expires (contacts are deleted after their lifetime, see MIS-59). Answering "engage" then sets a freed contact as gun target (CTD in the gun crew code, or wild aiming). The category read is garbage but stays in 0..4 (GetUnitCategory).
- Fix idea: keep a contact handle (or test the pointer against the manager's list) before using it, or close the prompt from the contact-removal hook.

<a id="ga-10"></a>
#### GA-10: Net sync page releases its MessageNet ID on every Refresh without marking it nil (double release corrupts the ID free list)

- Where: PageNetSync.cpp:29-46, `CPageNetSync::Refresh` (SH3 0x00485420); MessageNet/IDManager.cpp:183-198 `CIDManager::ReleaseID`
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-10)
- Kind: corruption (network object table)
- Confidence: H (needs Refresh twice without ResetAlpha in between)
- What: `if (!m_id.IsNil()) { ... mgr->ReleaseID(m_id); ... }` and m_id keeps its value. ReleaseID appends the slot to the world's free list without checking whether it is already free, and decrements the count. The torpedo page's counterpart (`CTorpedoNet::Unregister`) calls SetNil.
- Trigger/effect: a second close of the chat page (for example a page reset at session end after it was already closed) appends the same ID again. That makes a cycle in the free list (`next` of the tail points back into the list) and lowers the count. Later RegisterObject calls can hand the same ID to two objects, so chat or unit messages go to the wrong object, or are lost when one of them releases it.
- Fix idea: `m_id.SetNil()` after ReleaseID.

<a id="ga-11"></a>
#### GA-11: Chat range tests dereference g_pOwnContact without a NULL test

- Where: PageNetSync.cpp:225-243, `IsOutOfRangeA` (SH3 0x00485c40) / `IsOutOfRangeB` (0x00485cb0); callers Message 0x485df0 (sending) and HandleMessage 0x486270 (every received line)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-11)
- Kind: crash
- Confidence: H
- What: `(*g_pOwnContact->m_114)->m_80` / `->_f[0x1c]` are read whenever the boat's 0x2e7a6593 controller exists. Other code tests g_pOwnContact (PageLayout UpdateClock :938).
- Trigger/effect: a chat line sent or received in a multiplayer game while the own contact is not (or no longer) there, for example right after the start or while the own unit is replaced, with the range option off (`m_40[1] == 0`). The result is a CTD of the receiving client.
- Fix idea: return "out of range" (or "in range") when g_pOwnContact or its m_114 is NULL.

<a id="ga-12"></a>
#### GA-12: Net game settings: mission path built in path[MAX_PATH] from a 259-character folder setting and two list items that may be unterminated

- Where: Pages/PageNetGameSettings.cpp:71-72, `UpdateMission` (SH3 0x00487560); 123 and 134 in `Message` (0x487680: path[1024], `strncpy(m_net.m_45, GetSelText(), 0x104)` into m_45[0x104]); list items: Menubase/menucontrols.cpp:2794 (type-1 items are `strncpy(item, text, m_itemLen = 64)`, see UI-10); m_dir from data/cfg/Localization.cfg [MultiMissions] (ResetAlpha :154, up to 0x103 chars)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-12)
- Kind: corruption (stack) / crash
- Confidence: E (code), H (trigger)
- What: `sprintf(path, "%s%s/%s.mis", m_dir, sel, sel)` with `char path[MAX_PATH]`. m_dir can be 259 characters, and the mission list (0x58000007, AllocationType=1, AllocationParameter=64 in menu_1024_768.ini) stores folder names in 64-byte items without a terminator for names of 64+ characters, so `sel` then runs on into the next heap block. The m_45 copy is unterminated for names of 0x104+ characters (and m_45 is then sent with SerializeString).
- Trigger/effect: a multiplayer mission folder with a name of more than about 115 characters, a 64+ character name (the item is unterminated), or a long absolute MultiMissions path in Localization.cfg. Opening "game settings" or selecting the mission overruns the 260-byte stack buffer. There is no /GS, so the result is a CTD or a corrupted return address.
- Fix idea: `_snprintf(path, sizeof path - 1, ...)` plus a terminator, terminate type-1 list items (UI-10), and terminate m_45.

<a id="ga-13"></a>
#### GA-13: Net game settings OK: themap.map write result ignored; a mission with 0 human slots sets the session maximum to "0"

- Where: Pages/PageNetGameSettings.cpp:116-136, `CPageNetGameSettings::Message` 0x58000003 (SH3 0x00487680)
- Origin: original
- Category: A (the write check); the 0-player clamp would be B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-13)
- Kind: wrong behaviour / corruption (stale file)
- Confidence: E (code), H (effect)
- What: `WriteBinaryFile(mapPath, data, size, false)` is not tested, and `StartNetGame()` runs anyway, so the clients get the previous themap.map. When `m_humanPlayers` (GetNumberOfHumanPlayers of the .mis) is 0 and the player accepts, `itoa(0, m_maxPlayers, 10)` gives a session with maximum 0 players (NetSettings.h says "1..8").
- Trigger/effect: a read-only or full data folder: the host plays the selected mission while clients load the old map file, which looks like a desync. A broken mission file without human slots: the session cannot be joined.
- Fix idea: test the write and show the 0xc14 message on failure; clamp the maximum to at least 1.

<a id="ga-14"></a>
#### GA-14: GetCompassName can loop forever on a huge negative or -infinite heading

- Where: Pages/MenuUtils.cpp:640-646, `GetCompassName` (SH3 0x00448a50); callers Menu/NavMap.cpp:1425 (contact label, `c->m_heading`), Menu/RadioReports.cpp:823 (contact report)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-14)
- Kind: hang
- Confidence: H (needs a non-finite or absurd heading estimate)
- What: `while (heading < 0) heading += 360.0f;`. For -inf, or for a value below about -2^32 where adding 360 no longer changes the float, the loop never ends. NaN does not loop.
- Trigger/effect: a contact whose estimated heading became -inf (for example a division by zero upstream) freezes the game when its map label or contact report is formatted.
- Fix idea: `heading = fmodf(heading, 360.0f); if (heading < 0) heading += 360.0f;` with a finite test first.

<a id="ga-15"></a>
#### GA-15: Menu items found by ID dereferenced without a test where sibling code tests them (crash on a modded menu ini)

- Where (all original, all called when the page opens or every frame):
  - PageBinocular.cpp:63-64 `ResetAlpha` 0x475920 (`m_dial`, `m_cross`; Draw tests m_cross, DrawDial tests the item)
  - PageEventCamera.cpp:97 `Action` 0x44d700 (`m_108->m_state`, item 0x23010000)
  - GroupComStatus.cpp:76 `Action` 0x48d3e0 (`m_spinner + 0x128`; ResetAlpha tests it)
  - PageTorpedo.cpp:795-810 `ResetAlpha` 0x40d610 and 825-831 `OnOpen` 0x40d7d0 (m_8c0, m_1f8, m_200, m_36c, m_8f4[0..6]; OnOpen tests m_8d0[])
  - PageLayout.cpp:843 `Update47ce20` 0x47ce20 (`m_598[0]->m_parent`; the rest of the function tests m_598[i])
  - PageTDC.cpp:234-240 `UpdateMode` 0x480140 (m_lock, m_lockLight[0..2], m_modeItem[]; UpdateTubes tests its items)
  - PageInterior.cpp:315 `ResetAlpha` 0x474e70 (`m_gunGroup->Refresh()`; UpdateGunInfo tests m_gunGroup)
  - PageNetSync.cpp:113-114 `SaveScrollOrigin` 0x485860 and 52-61 `DrawLines` 0x4854b0 (m_view)
  - PageNetGameSettings.cpp:48-49 `SaveScrollOrigin` 0x487490 (`FindByID(0x58000006/4)->SetText`)
  - PageRecognitionManual.cpp:747-749 `Message` 0x47aa80 (m_140)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-15)
- Kind: crash
- Confidence: E (code), H (needs a menu ini without the item; stock files have them)
- What: FindByID returns NULL for an ID missing from data/menu/menu_*.ini, and these sites use the result directly.
- Trigger/effect: a UI mod that drops or renumbers one of these items crashes on opening the page (or every frame for Action/Update).
- Fix idea: the same NULL tests the sibling code already has.

<a id="ga-16"></a>
#### GA-16: Torpedo page: closing it during a drag can leave the drag flag set

- Where: PageTorpedo.cpp:1769-1786 `CPageTorpedo::Refresh` (SH3 0x00410000) with the drop handler :1201-1206
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-16)
- Kind: wrong behaviour
- Confidence: E
- What: Refresh ends a drag with `Message(0xaaaa001d, 0, 0)`, but the drop handler returns before clearing m_6f4 when g_MenuFocus_p3 is not a stat bitmap array. Refresh then sets m_6f8 = m_6fc = -1 and leaves m_6f4 true.
- Trigger/effect: the page is closed by a key while the dragged item is not under the focus. On the next opening no drag can start (0xaaaa001e breaks on m_6f4) until one drop has run. That first drop runs with m_6fc = -1, and in port calls `ShowInfo(m_258[-1], m_2f4[-1], ...)`, which are m_228[11] / m_2c4[11] (valid pointers, wrong info box).
- Fix idea: clear m_6f4 (and return the dragged control home) in Refresh directly.

<a id="ga-17"></a>
#### GA-17: Interior page keeps its map-view pointer after the page closes; a later ReleaseScreen can call into a deleted view

- Where: PageInterior.cpp:103 `ReleaseScreen` (inline, SH3 0x00474760), 109-114 `SetupScreen` 0x4747a0, 167-180 Message 0xaaaa1005, 319-327 `Refresh` 0x474f60 (does not release); Menu/NavMap.cpp:2316-2324 `DestroyMapViews` (called from PageGame.cpp:166/409)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ga-17)
- Kind: crash (use after free)
- Confidence: H
- What: Message 0xaaaa1005 (station commands 0x0f/0x28/0x29) sets m_screen to a CMapView, and only another station change, a unit pick or the next ResetAlpha releases it. Refresh/OnClose keep it. DestroyMapViews deletes the views at mission end. In the next mission, ResetAlpha's first SetupScreen with a NULL view or library (SetupScreen :111-114), or a SetupScreen that does not find the screen object (:119-120, returns before replacing m_screen) followed by one, calls `m_screen->Release()` (virtual slot 6) on the deleted view.
- Trigger/effect: end a mission in the conning tower / navigator / weapons officer interior view, then load a mission where one of the two interior libraries (sim m_7fc, +0x804) is missing or lacks the screen object. The first opening of an interior view gives a CTD.
- Fix idea: call ReleaseScreen (or just zero m_screen/m_screenTex/m_screenObj without Release) in Refresh/OnClose.

### gap pass: sh3.exe grep-only pages (GB)

<a id="gb-01"></a>
#### GB-01: Session room: a peer's boat name is read into the 16-byte player record with ReadString (up to 255 bytes)

- Where: SH3/Pages/PageNetSession.cpp:660-668, CGameSettingsMessage::Serialize (SH3 0x004836d0); NetStream.h:93-107 ReadString; record NetSettings.h:156-172 (CNetPlayerInfo, = Multiplayer/Pages.h SPagePlayer, 0x34 bytes on the heap of Multiplayer.act)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-01)
- Kind: corruption (memory)
- Confidence: E (code), H (trigger)
- What: type 2 messages do `p = FindPlayer(m_value, 0); st->SerializeString(p->m_10); SerializeByte(&p->m_side); SerializeByte(&p->m_ready)`. On read, ReadString takes a length byte (0..255) from the packet and writes len+1 bytes into `m_10[0x10]`; it overruns m_side/m_ready/m_joined/m_ping/m_id/m_nOwner and runs past the 0x34-byte SPagePlayer into the next heap block. The id m_value also comes from the packet, so any peer can overwrite any player's record.
- Trigger/effect: a peer whose boat-class name is 16 characters or longer (a modded boat class: this is SH3B-46's sender-side strcpy, whose long string is then sent) or a damaged/hostile packet. Every receiver corrupts its player list (wrong id/side/ready; heap corruption, CTD later, often in Multiplayer.act).
- Fix idea: read the string into a local buffer and copy it bounded (15 chars + NUL); ignore type 2 for an id that is not the sender's.

<a id="gb-02"></a>
#### GB-02: LAN lobby: realism preset and session type from the remote host's description index 4- and 2-entry tables

- Where: SH3/Pages/PageNetLobby.cpp:302-314, CNetLobbyModel::FormatRow (SH3 0x00482220); data source Multiplayer/Replay.cpp:970-996 CPageRecord::Parse (`sscanf("%u%d%d")` -> m_n194 / m_n198), Multiplayer/PageNetSession.cpp:587 (PollConnecting)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-02)
- Kind: crash
- Confidence: E (code), H (trigger)
- What: `s_198Str[s->m_198]` (4 entries) and `s_gameTypeStr[s->m_gameType]` (2 entries) are indexed with any int parsed from the host's session description string; nothing bounds them. The id read from far outside .rdata is then passed to GetString. A host-side cause exists: SH3A-04's strcpy of g_LastMission over CNetSessionDesc::m_194/m_198 puts path bytes into exactly these two ints, and Format sends them as `%d`.
- Trigger/effect: browsing the LAN lobby (the list is formatted every frame) while a host with a long last-mission path (SH3A-04), another build, or a damaged/hostile description is announced: a read at a wild address, CTD of every client looking at the list. Small out-of-range values only give "(null)" or a wrong string.
- Fix idea: clamp both indices (0..3, 0..1) or mark the session as "info error" when Parse yields out-of-range values. Fix SH3A-04 on the host.

<a id="gb-03"></a>
#### GB-03: Clients load the realism preset with the host's byte unchecked (s_szDifficulty[m_40[0]]); other settings bytes index short tables

- Where: SH3/Pages/PageNetSession.cpp:497 CPageNetSession::StartGame (SH3 0x00482b10) -> Utils/GameplaySettings.cpp:94-97 LoadDefaultSettings (`LoadSettings(s_szDifficulty[which], ...)`); PageNetSession.cpp:411-415 UpdateInfo (SH3 0x004827c0: `s_acStr[net->m_40[0]]` with a signed char, `s_a4Str[(uchar)m_40[1]]`, `s_yesNoStr[(uchar)m_40[4]]`); 878 CNetSessionModel::FormatRow (SH3 0x004850d0: `s_sideStr[p->m_side]`, signed char, 3 entries); 496 SetCrewConfig(m_side + 1)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-03)
- Kind: crash / wrong behaviour
- Confidence: E (code), H (trigger)
- What: on a client, CNetSettings::m_40[0..4] are filled by CNetSettings::Serialize (Game.cpp:2232-2240) from the host's type 0 message, and CNetPlayerInfo::m_side by type 2 messages (GB-01), all without range checks. StartGame passes m_40[0] straight to LoadDefaultSettings, which reads a `char*` from s_szDifficulty[which]: an index >= 4 (or negative) gives a wild section-name pointer. UpdateInfo/FormatRow read string ids outside their tables (wrong or "(null)" text; with a signed index up to 512 bytes before the table).
- Trigger/effect: a non-standard or damaged host message: CTD of the clients when the game starts; wrong settings/side text in the room before that. Stock hosts send 0..3 / 0..1 (set through CListBinder).
- Fix idea: clamp the five option bytes and m_side after reading them (in Serialize).

<a id="gb-04"></a>
#### GB-04: Session room Action uses GetLocalPlayer() without the NULL test it makes three lines earlier

- Where: SH3/Pages/PageNetSession.cpp:822, 831, 835-836, CPageNetSession::Action (SH3 0x00483cf0); also 527-531 SendSettings (SH3 0x00482f10), 496 StartGame
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-04)
- Kind: crash
- Confidence: E (code), H (trigger)
- What: line 804 tests `me = GetLocalPlayer(); if (me && ...)`, but lines 822, 831 and 835 dereference `NetStateS()->GetLocalPlayer()` directly, every frame. GetLocalPlayer is INetState slot 14 = Multiplayer CPageNetSession::GetY (Multiplayer/Pages.h:448), i.e. m_nY, which ClearPlayers sets to 0 (Multiplayer/PageNetSession.cpp:492) and PollGame sets again only if the own id is in the new list (633-637). SendSettings(2) (called from 837) has the same unchecked use.
- Trigger/effect: a frame in which the session's player list does not (yet / any more) contain the local id: e.g. the update after being kicked or after the host left (Action does not return after `Open(m_escPage)` in the default status case, it goes on to these lines), or a join whose first player list lacks the own entry. CTD in the session room.
- Fix idea: fetch the local player once at the top of Action and return if it is NULL; same in SendSettings and StartGame.

<a id="gb-05"></a>
#### GB-05: Net results page: FindPlayer result used unchecked in FormatRow (every frame) and Compare

- Where: SH3/Pages/PageNetResults.cpp:153-157 CNetResultsModel::FormatRow (SH3 0x0048d980), 117-137 Compare (SH3 0x0048d760); also PageNetClassament.cpp:127-129 CNetClassModel::FormatRow (SH3 0x0048f2b0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-05)
- Kind: crash
- Confidence: H
- What: `state->FindPlayer(e->m_player, 1)->m_name` / `->m_10`. Results' Fill (0x48e3b0) takes the rows from the mission state's active player slots (`m_slots[i].m_active`), not from the session's roster, so a row can name a player id that FindPlayer(.., 1) (the started-game roster, Multiplayer/PageNetSession.cpp:112-125) does not know. Compare cols 0/1 also deref pa/pb unchecked (the classament's Compare tests them). CListModelCtl::Action (Menu/ListModelCtl.cpp:58-80) calls GetRowText -> FormatRow for the visible rows every frame. The classament only lists players FindPlayer found at Fill time, so it is exposed only if the roster changes while it is shown.
- Trigger/effect: the results page after a game whose mission-state slots and roster ids differ (a loaded multiplayer save, a roster rebuilt by a new CopyPlayers while the page is reachable): CTD as soon as the row is drawn.
- Fix idea: test the FindPlayer result and print a placeholder name.

<a id="gb-06"></a>
#### GB-06: Classament/results pages sort row pointers into the vector Fill has just cleared and refilled

- Where: SH3/Pages/PageNetClassament.cpp:215-223 ResetAlpha (SH3 0x0048ff30) with Fill 0x48fbb0; PageNetResults.cpp:248-256 ResetAlpha (SH3 0x0048e720) with Fill 0x48e3b0; ListModel.h:105-118 Sort
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-06)
- Kind: corruption (memory) / crash
- Confidence: H
- What: the models' rows hold `&m_entries[i]` (GetItem). ResetAlpha runs `Fill()` (in 1.4b, 0x48e3b0, it frees the old entry buffer on every call: EngFree at 0x48e3cf; corrected by the re-check of 2026-11-30) and then `Sort(col)` on the OLD m_rows, which still point into the old buffer; Rebuild only happens later in CListModelCtl::Action. Sort does work only when the sort column differs from the last one (the player clicked another header on an earlier visit). Results' Compare then reads `a->m_unit->m_name` through a pointer taken from freed memory.
- Trigger/effect: open results, sort by another column, leave, and open it again (any re-open, NetFinal -> classament/results): reads of freed heap; usually harmless garbage order, a CTD if the freed block was reused.
- Fix idea: call Rebuild (or clear m_rows) inside Fill before sorting.

<a id="gb-07"></a>
#### GB-07: Host start: StartGame is re-run every frame while the game info says "starting" and Command(6) fails

- Where: SH3/Pages/PageNetSession.cpp:839-847 CPageNetSession::Action (SH3 0x00483cf0), 484-507 StartGame (SH3 0x00482b10)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-07)
- Kind: hang (repeated modal error) / wrong behaviour
- Confidence: H
- What: Action calls StartGame whenever `info->m_starting` is set, and first closes any running message box (`m_done = true`). On `!Command(6, mission)` StartGame shows an error box and returns without clearing anything (m_open, m_netID stay). Nothing in this page resets m_starting, so (unless the session status leaves 5 on its own) the next frame closes the box, redoes SetCampaignDate, SetCrewConfig (reloads crew_config_*.cfg), LoadDefaultSettings and sync Start, and shows the box again.
- Trigger/effect: a failing mission load at start (missing/corrupt mission file on one machine): flickering error box, the room cannot be left normally. Not confirmed whether Multiplayer.act clears m_starting or changes the status after a failed Command(6).
- Fix idea: remember the failure (m_open = false or a flag) and leave the session after the first failed start.

<a id="gb-08"></a>
#### GB-08: StartGame uses the boat-list entry and the local player unchecked

- Where: SH3/Pages/PageNetSession.cpp:489-498, CPageNetSession::StartGame (SH3 0x00482b10)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-08)
- Kind: crash
- Confidence: E (code), H (trigger)
- What: `e = m_lines.Get(sel); g_CampaignMode = g_subAmmoCfg[e->m_campaign].m_type;` - Get (line 478) returns NULL for an empty list or sel >= count. `GetLocalPlayer()->m_side` and `((INetSyncS*)GetLocalObject(0xab0440ba))->Start()` are not tested either. g_CampaignMode outside 0..3 then leaves `path` uninitialised in CGameInfo::SetCrewConfig (game/gameinfo.cpp:4526-4535).
- Trigger/effect: a boat list without entries (CSubTypeList::Fill finds no playable boat in the data, mods) when the game starts: CTD on the starting machine.
- Fix idea: test e and the two objects; refuse to start with an error.

<a id="gb-09"></a>
#### GB-09: LAN lobby Action dereferences the session state right after finding it NULL

- Where: SH3/Pages/PageNetLobby.cpp:196-214, CPageNetLobby::Action (SH3 0x00481550)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-09)
- Kind: crash
- Confidence: E (code), H (trigger)
- What: `if (!state) Open(m_escPage, 0); switch (state->GetStatus())` - there is no return after Open, so a NULL state is dereferenced.
- Trigger/effect: the LAN lobby shown while the multiplayer master has no state object (Multiplayer.act missing / failed to create its page): CTD instead of going back.
- Fix idea: `return` after Open.

<a id="gb-10"></a>
#### GB-10: Navigation map page uses GetMapView(0x23) without a NULL test (attack map: same with 0x25)

- Where: SH3/Pages/PageNavigationMap.cpp:58-63 ResetAlpha (SH3 0x00473890), 128-170 Message (SH3 0x00473aa0), 243-248 Action (SH3 0x00473ec0); GetMapView Menu/NavMap.cpp:731-744. Same pattern (not in this assignment, read for comparison): PageAttackMap.cpp:51-61, 140-161, 186, 211-216.
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-10)
- Kind: crash
- Confidence: E (code), H (trigger)
- What: GetMapView returns 0 when no map view with that id exists, but ResetAlpha calls `m_map->Reset()` / `m_map->Show()`, the zoom keys and tool buttons call `m_map->...`, and Action calls `m_map->ResetView/Track/Action` unchecked, while Draw and Refresh do test `if (m_map)`.
- Trigger/effect: a Maps.cfg (mods) without the navigation-map view id (see UI-20 for unknown MapIDs leaving no view): CTD when the player opens the navigation map (F5).
- Fix idea: test m_map in ResetAlpha and return early from Message/Action when it is NULL.

<a id="gb-11"></a>
#### GB-11: Session page registers itself as a MessageNet object on every open and never releases the id

- Where: SH3/Pages/PageNetSession.cpp:618-625 ResetAlpha (SH3 0x004832d0), 505 StartGame (`m_netID.SetNil()`), 428-449 Refresh; MessageNet/IDManager.cpp:286-310 RegisterObject
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-11)
- Kind: leak / wrong behaviour
- Confidence: H
- What: each ResetAlpha does `m_netID = idm->RegisterObject(this)` (a new slot every time), overwriting the previous id without ReleaseID. Refresh does not release it; StartGame drops it with SetNil. The slots keep pointing at the page, so CGameSettingsMessages addressed to old ids are still delivered to HandleMessage while the page is closed.
- Trigger/effect: one leaked world-0 id per visit of the session room (long multiplayer evenings); stale deliveries to a closed page (HandleMessage case 1 then posts replies from a closed room). No crash shown.
- Fix idea: ReleaseID(m_netID) in Refresh and before SetNil / re-registering.

<a id="gb-12"></a>
#### GB-12: Clients show the session's mission line from their own session type, which is not transmitted

- Where: SH3/Pages/PageNetSession.cpp:404-409, CPageNetSession::UpdateInfo (SH3 0x004827c0); SH3/Game.cpp:2232-2240 CNetSettings::Serialize
- Origin: original
- Category: B (display only, but players see the change)
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gb-12)
- Kind: wrong behaviour
- Confidence: H
- What: `lan = net->m_3c ? GetString(s_gameTypeStr[net->m_3c]) : net->m_45`. Serialize sends m_40[0..4] and m_45 but not m_3c, so on a client m_3c is whatever that client last chose as a host in this run (0 by default). A client therefore shows the (empty, the mission page clears m_45) file name for a host's generated mission, or "generated mission" for a host's list mission if it hosted a generated one before.
- Trigger/effect: the "Mission:" line of the session settings text is wrong/empty on clients.
- Fix idea: send m_3c in the settings message, or derive the line from m_45 being empty.

<a id="gb-13"></a>
#### GB-13: Multiplayer main page: a failed Ubi.com connect leaves m_shutdown false (session and listener kept after Back)

- Where: SH3/Pages/PageNetMain.cpp:106-112 Message (SH3 0x004809e0), 154-177 Action (SH3 0x00480c00), 206-217 Refresh (SH3 0x00480e80)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-13)
- Kind: leak / wrong behaviour
- Confidence: H
- What: the Ubi.com button sets `m_shutdown = false` before connecting. When Connect returns < 0 (not -1101), only an error is shown; when the status is not 2, Shutdown is called but m_shutdown stays false. Backing out to the main menu then skips Shutdown and keeps s_listener (the net event listener) registered until the multiplayer menu is entered again. The -1101 retry path opens the Ubi.com page on `Connect >= 0` without the status-2 test of the first try.
- Trigger/effect: after a failed Ubi.com login (the service is gone today, so every attempt fails), the multiplayer session object stays half-initialised while the player is in single-player menus/careers.
- Fix idea: set m_shutdown back to true on every failure path; test the status after the retry too.

<a id="gb-14"></a>
#### GB-14: Multiplayer master tested after (or never before) its use

- Where: SH3/Pages/PageNetFinal.cpp:89 vs 98 ResetAlpha (SH3 0x00486620); PageNetMain.cpp:188-192 ResetAlpha (SH3 0x00480da0: `if (master) {...} master->SetHost(1)`), 209 Refresh; PageNetSession.cpp:595-598 ResetAlpha (`if (inst) inst = ...CreateInstance(); inst->Update(0)`), 765 Action, 430-431 Refresh (state); PageNetLobby.cpp:247-248 (join: SetHost without the test the create button makes); PageIngameOptions.cpp:82 ResetAlpha (SH3 0x004731e0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-14)
- Kind: crash
- Confidence: E (code), H (trigger: needs Multiplayer.act absent or its class not registered)
- What: GetMultiplayerMaster (MPMaster.h:37-43) and NetStateS return NULL without the Multiplayer.Master class; these sites call through the result unchecked, several right next to a test of the same pointer.
- Trigger/effect: a missing or failed-to-load Multiplayer.act (stripped installs, our DLL rebuild in progress): CTD when the in-game options or any net page opens.
- Fix idea: return early on NULL.

<a id="gb-15"></a>
#### GB-15: Unchecked control lookups and list models in the pages of this pass (menu-ini mods)

- Where: PageSettingsMenu.cpp:22-31 SaveScrollOrigin (SH3 0x00451cd0), 42-56 Message (0x451da0, also `FindGameObjectC(0x6d000000)` / `GetGameObject(0x1d000000)` cast and written unchecked), 79-90 ResetAlpha (0x451f90); PageSettings.cpp:47-67 SaveScrollOrigin (0x453420), 74-76 Refresh (0x453560); PageNetSessionSettings.cpp:77 and 105 SaveScrollOrigin (0x487020: the same ids are NULL-tested in between); PageNetLogin.cpp:44-46 SaveScrollOrigin (0x4869d0); PageNetFinal.cpp:101/103 ResetAlpha; PageNetSession.cpp:892 SaveScrollOrigin (0x485160), 606-610 ResetAlpha, 769-829 Action (m_114, m_118, m_120, m_12c, m_128, m_chatList, m_ready), 691-694 Message (chat edit box); PageNetClassament.cpp:188-200, PageNetResults.cpp:215-233, PageNetLobby.cpp:240/273-279, PageNetSession.cpp:717 (m_model NULL when the list box is missing; ResetAlpha tests m_model, Message does not); PageNetLobby.cpp:187-189 Refresh (login page); PageIngameOptions.cpp:63-64, 83-91; PageRadioMessages.cpp:175-183 Action (m_weatherButton / m_forecastButton / m_list1 / m_list2 dereferenced, then tested at 186-206), 141-147 Message (m_backHighlight)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-15)
- Kind: crash
- Confidence: E (code), H (trigger)
- What: FindByID results are used without a NULL test, often in the same function that tests them elsewhere. Same class as UI-35 (which covers MenuPage::Open/Back only).
- Trigger/effect: a menu ini (mods, other languages' layouts) that lacks one of these control ids: CTD when the page loads or opens.
- Fix idea: test each pointer, or check at SaveScrollOrigin and disable the page.

<a id="gb-16"></a>
#### GB-16: Session room and LAN lobby read player/session records the master has just freed

- Where: SH3/Pages/PageNetSession.cpp:816-818 Action and 717-722 Message (kick); PageNetLobby.cpp:240-260 Message (join); ListModel.h:98-103 GetSelectedItem; records freed in Multiplayer/PageNetSession.cpp:628 PollGame -> ClearPlayers (479-490) and 589 PollConnecting -> ClearSessions
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-16)
- Kind: corruption (read of freed memory)
- Confidence: H
- What: the models' rows hold the raw SPagePlayer / session-record pointers. Action calls the master's Update (765), which may rebuild the lists and delete the records of players/sessions that went away, and then reads `m_model->GetSelectedItem()->m_id` (816) before the bound list box's Rebuild (next frame's CListModelCtl::Action). A button press in that window does the same for Kick(p->m_id) / the join request (s->m_inProgress, m_locked, m_id, m_password).
- Trigger/effect: the selected player leaves (or a LAN session disappears) in the same frame: wrong kick-button state, Kick or join with a garbage id; a CTD only if the freed block was reused and holds a bad value.
- Fix idea: look the selection up by key (GetKey/FindPlayer) instead of keeping the pointer, or rebuild the model before use.

<a id="gb-17"></a>
#### GB-17: UZO page keeps a raw pointer into the selected UZO object's data; g_pSubWeapon used unchecked

- Where: SH3/Pages/PageUZO.cpp:43-44 ResetAlpha (SH3 0x004755f0), 62 Action (SH3 0x00475700)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-17)
- Kind: crash
- Confidence: H
- What: `sel = g_pSubWeapon->GetSelectionB(); m_wetness = (float*)(sel->GetData() + 0xdac)` is stored once on open and read every frame; g_pSubWeapon is not tested. If the selected object is destroyed or reselected while the UZO view is open, Action reads freed memory.
- Trigger/effect: the boat (or its UZO station object) being removed while the UZO view is up, e.g. at the end of a mission/sinking without leaving the view first. Not confirmed that the object can go away before the page closes.
- Fix idea: re-read the selection each frame and test both pointers.

<a id="gb-18"></a>
#### GB-18: Help text item keeps a pointer to a section freed by a language reload; NULL sections when the help file is missing

- Where: SH3/Pages/PageHelp.cpp:178-209 LoadHelp / RemapText (SH3 0x00473700 / 0x00473830), 67-75 ShowSection (0x4733e0); MenuText::SetText stores the pointer (Menubase/menubase.cpp:215-219)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gb-18)
- Kind: corruption (dangling pointer) / crash
- Confidence: H
- What: ShowSection gives the text item `m_sections[i]` by pointer. RemapText (text language change, CMenuStrings::RemapTexts over the whole menu tree) runs LoadHelp, which EngFree's every section and reads new ones, but does not call ShowSection: the item keeps the freed pointer until the next ResetAlpha. When `DATA/Menu/<lang>_help.txt` is missing the first LoadHelp returns with all sections NULL (a later reload keeps the old ones) and ShowSection passes NULL to SetText.
- Trigger/effect: in stock play the language can only be changed in the main-menu settings, and ResetAlpha refreshes the pointer at the next game start, so it is latent; a language reload while the help page is open would draw freed memory. A missing help file for the chosen text language shows an empty help (and a message box at every reload).
- Fix idea: call ShowSection for the current section at the end of LoadHelp.

### gap pass: EnvSim / controller headers / particles (GC)

<a id="gc-01"></a>
#### GC-01: Single player: RandomWeather runs every frame and overwrites the mission's weather variation and interval

- Where: EnvSim/SEnvMgr.cpp:2479-2511, SEnvMgr::Animate (ENVSIM 0x1000d8c0); RandomWeather :1648-1700 (0x100099e0); m_bMaster :2439 (Init 0x1000cdf0)
- Origin: original (checked in the binary: 0x1000d91e-0x1000d990 stores 1e38 into +0x4e0/+0x4e8, then computes the distance against the same 1e38 constant)
- Category: B
- Behaviour review: kept as is (probably intended (probably intended)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gc-01)
- Kind: wrong behaviour
- Confidence: E (code path), H (whether the seasonal SP weather was meant)
- What: `m_bMaster = IsServer() || !GetMultiplayerMaster()->GetMode()`. GetMode() is 0 outside a multiplayer game (SH3/MPMaster.h:32, "1 while a multiplayer game runs"), so m_bMaster is true in single player. The master block sets `m_dShipsX = m_dShipsZ = 1e+38` and only then computes `dist = sqrt((x - m_dShipsX)^2 + ...)`, so `dist > 1000` is always true (n ships also forces dist = 1001). The "only when the ships moved 10 km" test never holds: RandomWeather runs every frame. Each call writes `ENV_MISSION(m_nWindVar/m_nCloudsVar/m_nPrecipitationVar/m_nFogVar) = 2`, the season-based m_nClouds, m_nPrecipitation and m_nWeatherHours (5..96 h), m_fMinWindSpeed (0.45 / 7.5), m_fMaxWindSpeed (15) and m_f3d8 (the storm factor that enables lightning). (RandomSeed(Random32()) right before it is a no-op: Kernel's Random32 returns the new seed.)
- Trigger/effect: every single-player mission and campaign patrol with UseCotrollersWeatherData = false. The mission file's *Rand values (0..2) and WeatherRndInterval are ignored: the weather always varies at full strength, on a seasonal period. A single mission designed with fixed weather (Rand 0) still changes its weather. docs/mechanics/envsim.md says this is multiplayer-only; that is wrong. Fixing the distance test alone changes little (the first call already overwrites the mission values).
- Fix idea: decide on intent first. If the mission values should count, call RandomWeather only when `GetMode() == 1` (multiplayer master). Separately, keep m_dShipsX/Z from the previous call (do not reset them before the distance test).

<a id="gc-02"></a>
#### GC-02: GlobalWind never reaches a particle generator (GetClassID compared with the base-class ID)

- Where: EnvSim/GlobalWind.cpp:39-49, GlobalWind::Action (ENVSIM 0x10004c50); GlobalWind.h:9 (WINDRECEIVER_CLASSID 0xB056FA34)
- Origin: original (binary: `call [edx+4]; cmp eax, 0xb056fa34`)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gc-02)
- Kind: wrong behaviour
- Confidence: E (code), H (no other path sets the generators' GlobalWind)
- What: `if (ctl->GetClassID() == WINDRECEIVER_CLASSID)`. 0xB056FA34 is ParticleGeneratorBase's ID. The concrete controllers return their own IDs: FastParticleGenerator 0x39EEEBA5 and ParticleGenerator 0x2D4176A5 (Particles.act vftables 0x1000b990 and 0x1000c390 point at GetClassID 0x10002000 / 0x10006880). Other modules test this ID with IsKindOf (SH3Sim/Shell.cpp:162, DepthCharge.cpp:186, SH3Collisions/DamageMessages.cpp:27).
- Trigger/effect: a GlobalWind controller on an effect object never copies SEnvMgr's wind into the generators' m_GlobalWind (+0x70). Smoke and spray do not drift with the environment wind. They only use their authored LocalWind/GlobalWind.
- Fix idea: `ctl->IsKindOf(0xB056FA34)`. This changes the look of every wind-driven effect (B).

<a id="gc-03"></a>
#### GC-03: RayTracedHalo::m_pLight is uninitialised until the first Action; BeforeRender writes through it

- Where: SH3Controllers/RayTracedHalo.cpp:27-35 (ctor 0x1000d310), :39-50 Action (0x1000d3b0), :130-137 BeforeRender (0x1000d4e0); RayTracedHalo.h:24 (copy ctor)
- Origin: original (binary: the ctor stores +0x44, +0x45, +0x48, +0x4c, +0x54, never +0x40)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gc-03)
- Kind: crash / corruption (memory)
- Confidence: H
- What: m_pLight is set only in the first Action, and only when m_bHalo. BeforeRender tests `if (m_pLight)`, then does `FLD(bool, m_pLight, 0x3C) = ...` and calls `m_pLight->Reset()/Stop()`. EngAlloc is plain malloc (Kernel/Object.cpp:16), so the field holds old heap data. Any render before the first Action uses it, for example an object added to an already-visited parent during the Action pass: sObject::AddChild prepends, and Render and Action test the same `running` flag. The copy constructor (Clone) also leaves m_pLight, m_n48, m_b4C, m_n50 and m_pSea unset; m_bInit = false covers m_pLight only after an Action.
- Trigger/effect: a ship or harbour object with navigation-light halos that is spawned mid-frame and is in view. The halo test hits the halo, and the write and virtual call through a stale pointer give heap corruption or a CTD.
- Fix idea: `m_pLight = 0` in both constructors (and m_n48/m_b4C/m_n50/m_pSea in the copy).

<a id="gc-04"></a>
#### GC-04: FastGenSpeedControl subtracts Min twice from Max (spray/foam reaches full strength too early, or never)

- Where: EnvSim/GeneratorControl.cpp:183-185 (Init: `m_fMax -= m_fMin`) and :243 (`t = (m_f84 - m_fMin) / (m_fMax - m_fMin)`), FastGenSpeedControl::Action (ENVSIM 0x10004670); copy ctor :160-173 (0x100045f0)
- Origin: original (binary 0x10004695 `fld [esi+48]; fsub [esi+44]; fst [esi+48]`, then 0x100048b5-0x100048c1 `(f84 - [44]) / ([48] - [44])`)
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gc-04)
- Kind: wrong behaviour
- Confidence: E (code), H (how many ship .dat files use Min > 0)
- What: after Init, m_fMax holds Max - Min, and the interpolation divides by (Max - Min) - Min = Max - 2*Min. With Min > 0, t reaches 1 at speed Max - Min instead of Max. With Max < 2*Min the denominator is negative, t is clamped to 0, and the generators stay at MinParameters at every speed. Init returns without setting m_bInit while `m_fMax <= 0`, so for Max <= Min the subtraction repeats every frame (m_fMax drifts to -inf; the control never starts). The copy constructor copies the already-reduced m_fMax, so a clone of a running control subtracts Min once more.
- Trigger/effect: bow-wave/wake spray and smoke driven by a FastGenSpeedControl with Min > 0. The effect grows with speed at the wrong rate or not at all (visual).
- Fix idea: keep Max unchanged and divide by (Max - Min), or store the range separately and use `t = (v - Min) / range`.

<a id="gc-05"></a>
#### GC-05: FastGenSpeedControl pairs saved parameters with the wrong generator when one is stopped

- Where: EnvSim/GeneratorControl.cpp:229-269, FastGenSpeedControl::Action (ENVSIM 0x10004670)
- Origin: original
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gc-05)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gc-05)
- Kind: wrong behaviour
- Confidence: E (code), H (objects with mixed stopped/running generators)
- What: m_pSaved[i] was filled counting every FastParticleGenerator of the object (:195-222). The per-frame loop does `continue` for a stopped generator without `i++`, so each following generator gets the previous one's saved velocity/size/life/density/wind. The "second generator" LocalWind2 hack (`i != 1`) moves with it.
- Trigger/effect: an object whose generators are not all stopped or all running, e.g. a RUN_STOP generator that has finished next to looping ones. The remaining effects get another effect's sizes, life and wind (visual).
- Fix idea: count i for every FastParticleGenerator (stopped or not) and skip only the update.

<a id="gc-06"></a>
#### GC-06: The sun's declination is used as its sine (sun up to 0.65 degrees off)

- Where: EnvSim/SEnvMgr.cpp:984-995 SunEquatorial (ENVSIM 0x10007660, `*sinDec = sin(eps) * sin(L)`), :1077-1090 SunHorizontal (0x10007c10) passes it as `dec` to HorizontalCoords :1021-1036 (0x100078b0: tan(dec), sin(dec), cos(dec))
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gc-06)
- Kind: wrong behaviour
- Confidence: E
- What: SunEquatorial returns sin(delta) (Meeus 25.7) but nothing applies asin before HorizontalCoords. The error is delta - sin(delta): 0 at the equinoxes, 0.0113 rad (0.65 degrees) at the solstices, always towards the equator.
- Trigger/effect: the sun is up to 0.65 degrees too low in summer and too high in winter. Sunrise and sunset move by a few minutes at U-boat latitudes (shorter summer days, longer winter days), so the light level and visibility at dawn and dusk shift slightly.
- Fix idea: `HorizontalCoords(..., ra, asin(sinDec), ...)` (or return the declination itself).

<a id="gc-07"></a>
#### GC-07: UpdateWaves calls m_pClouds unchecked; the sun and moon objects found by name are used without tests

- Where: EnvSim/SEnvMgr.cpp:1564 and 1572 (`m_pClouds->GetFresnel()`, `GetReflectionIntensity()`), UpdateWaves (ENVSIM 0x10009150), called by Init :2406 and Animate :2737; UpdateSun :1403 (`sun->geometry` +0x80, 0x10008b60); UpdateMoonPhase :1467-1489 (4 UV pairs at geometry +0x60, 0x10008eb0); Init :2243-2244 (`globallist->FindByName("Sun"/"Moon")`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gc-07)
- Kind: crash
- Confidence: E (code), H (data)
- What: every other user tests m_pClouds, but UpdateWaves does not, and Init calls it unconditionally. m_pSunObj/m_pMoonObj are the first objects named "Sun"/"Moon" in the GLOBAL object list (not the environment's children). Their geometry is used without a test, and the moon mesh is assumed to have at least 4 texture coordinates.
- Trigger/effect: an environment/sky mod (or a damaged scene) without a "Clouds" child carrying the Clouds controller: CTD at the first EnvSim Action. Any other object named "Sun" without geometry loaded first, or a moon mesh with fewer than 4 UVs: CTD or out-of-bounds writes every sky update.
- Fix idea: `float f = m_pClouds ? m_pClouds->GetFresnel() : 1.0f` (same for the reflection), test geometry and numTexCoords >= 4, and look the sun and moon up among `obj`'s children.

<a id="gc-08"></a>
#### GC-08: UpdateTime hangs when UpdateTime is 0, negative or too small for the time of day

- Where: EnvSim/SEnvMgr.cpp:1374-1377, SEnvMgr::UpdateTime (ENVSIM 0x10008920): `while (m_fLastUpdate <= m_fTime) m_fLastUpdate += m_fUpdateTime;`
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gc-08)
- Kind: hang
- Confidence: E (code), H (data)
- What: m_fUpdateTime is the "UpdateTime" property (+0xB8, unbounded). If it is <= 0 the loop never ends. If it is below half a float ulp of m_fTime (about 0.004 s after 18:12, when m_fTime > 65536 s), `m_fLastUpdate += m_fUpdateTime` does not change the value, which also loops forever.
- Trigger/effect: an environment mod setting UpdateTime to 0 ("update every frame"): the game freezes at the first sky update (mission load).
- Fix idea: clamp m_fUpdateTime to >= 1 s at Init, or set `m_fLastUpdate = m_fTime + m_fUpdateTime` instead of looping.

<a id="gc-09"></a>
#### GC-09: FindSkyTextures / FindSkyEntries can return hi = 13 (one past the 13-entry Sky table)

- Where: EnvSim/SEnvMgr.cpp:1161-1189 (ENVSIM 0x10008280 / 0x100083b0); users UpdateSky :1503-1504 into Sky::SetBlend (Sky.cpp:81-86, 0x10011be0: `m_aTiles[tile1]`), UpdateSun :1432-1434 (`m_sky[hi].m_fSunRelativeSize`), EnvSim::BeforeRender :1984
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gc-09)
- Kind: corruption (read)
- Confidence: E (code), H (data)
- What: when no entry 1..12 has an angle below the sun altitude (the loop ends with i = 12), `*hi = i + 1 = 13`. That reads m_sky[13] (the next SEnvMgr member) and Sky::m_aTiles[13] (m_pTexture, a pointer used as a tile index). Equal adjacent SunAltitudeAngle values also divide by zero (t = NaN).
- Trigger/effect: a Sky table mod whose last entry is not at -90 degrees (or with duplicate angles), at night. A garbage sky tile offset (sky drawn from a random part of the atlas) and a garbage sun size. No crash expected (the reads stay inside the objects).
- Fix idea: clamp hi to 12 (and lo <= hi), and guard the zero denominator.

<a id="gc-10"></a>
#### GC-10: Sky::BeforeRender divides by zero for a sky texture narrower than 128 pixels, and needs both textures

- Where: EnvSim/Sky.cpp:120-124 and 136-137, Sky::BeforeRender (ENVSIM 0x10011d50): `int perRow = tex->width / 128; ... m_nTile0 % perRow`
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gc-10)
- Kind: crash
- Confidence: E (code), H (data)
- What: perRow is 0 for a width below 128, and the `%` and `/` raise an integer divide exception. Reflection cameras use texture 1 of the sky material (m_pReflTexture), with the same tile layout. If the sky material has no second texture, `tex->width` dereferences NULL.
- Trigger/effect: a sky mod with a small reflection atlas, or a sky mesh with one texture: CTD at the first reflection render (and on the main camera with a small main atlas).
- Fix idea: return false when tex is NULL or tex->width < 128.

<a id="gc-11"></a>
#### GC-11: EnvColors lookups dereference an empty weather list

- Where: EnvSim/EnvColors.cpp:167-189 GetFloat / GetColor (ENVSIM 0x10002f30 / 0x10002fc0): `if (!m_pWeatherTypes->count)`; GetColorAt / GetFloatAt :118-164 with `type->count == 0`
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gc-11)
- Kind: crash
- Confidence: H
- What: the test reads m_pWeatherTypes even when m_nWeatherTypes is 0 (m_pWeatherTypes = 0), and it only checks the first type. For a later weather type with an empty Colors list, ClampIndex(-1, -1) returns 0 and `sets[0]` is read from a NULL list. A Clone of EnvColors also starts with m_pWeatherTypes = 0 (EnvColors.h:27).
- Trigger/effect: an EnvColors user data with no WeatherTypes, or one type without Colors (a broken or partial environment mod): CTD on the first sun update.
- Fix idea: test `m_nWeatherTypes > 0` and each type's count.

<a id="gc-12"></a>
#### GC-12: The EnvSim controllers' Clone copies nothing: every member is heap garbage

- Where: EnvSim/Clouds.h:30 (Clone 0x10001730), Rain.h:25 (0x10005970), Sky.h:22 (0x10011c00), Sun.h:22 (0x10012090), Moon.h:19 (0x10004e10), Flash.h:27 (0x10003580), ShipWakeRender.h:16 (0x100118f0), DisableTransparentSorting.h:17 (0x100023a0), RangeFog.h:14
- Origin: original (each original Clone is `EngAlloc; base copy ctor; set vftable; ret`)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gc-12)
- Kind: crash / corruption (memory)
- Confidence: E (code), H (whether these objects are ever cloned)
- What: the same pattern as the known VisualDamageManager clone bug. Sky's and Clouds' destructors DeleteMe garbage texture pointers. Flash's destructor EngFrees a garbage m_pEffectNames. ShipWakeRender's destructor DeleteMes garbage m_pTexture[]. Rain runs a garbage m_nDrops loop over m_drops[2000]. Sun, Moon and DisableTransparentSorting skip their material set-up when the garbage m_bInit/m_bDone is non-zero.
- Trigger/effect: only when an object carrying one of them is cloned (an sCloneRequest record, the loader's `proto->Clone()`, utl::CloneObject, sObject's copy constructor via the RCL). The environment controllers are probably singletons in stock data; a mod that clones a sky/rain/wake object gets a CTD at its destruction.
- Fix idea: copy the properties and zero the runtime fields (pointers, m_bInit) in each copy constructor.

<a id="gc-13"></a>
#### GC-13: ShiftTexture's copy constructor resets TexUnit to 0

- Where: SH3Controllers/ShiftTexture.h:21-22 (inlined into Clone 0x10010e50); used ShiftTexture.cpp:53 and :65
- Origin: original (also noted in ShiftTexture.cpp:17)
- Category: B
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gc-13)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gc-13)
- Kind: wrong behaviour
- Confidence: E
- What: the copy copies USpeed/VSpeed/m_f4C and zeroes the offsets, but sets `m_nTexUnit = 0` instead of copying it.
- Trigger/effect: a cloned object (effects cloned by EffectLauncher / WaterInteraction / EffectChoices / Flash, units cloned from templates) whose ShiftTexture scrolls stage 1 or 2 scrolls stage 0 instead: the base texture slides and the intended layer stands still (visual).
- Fix idea: `m_nTexUnit = other.m_nTexUnit`.

<a id="gc-14"></a>
#### GC-14: ShipWakeRender leaves depth test, blend and alpha state changed when its vertex program failed

- Where: EnvSim/ShipWakeRender.cpp:137 and 168-175, BeforeRender (ENVSIM 0x10011370); AfterRender :252-257 (0x10011890)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gc-14)
- Kind: wrong behaviour (render state)
- Confidence: E (code), H (needs a failed shader)
- What: BeforeRender sets m_bSkip = true, then SetBlendFunction(7, 8), SetAlphaFunc(6), EnableDepthTest(false) and Enable(). If `g_ShipWakeProgram.errorText` is set, it returns false. sObject::Render still counts the controller, so AfterRender runs, sees m_bSkip, clears it and returns without restoring anything.
- Trigger/effect: on hardware or drivers where the vs.1.1 program does not compile, every visible wake disables the depth test for the rest of the frame (objects drawn through each other). The error text is also printed every frame.
- Fix idea: restore the states (or set them only after the errorText test) before returning false.

<a id="gc-15"></a>
#### GC-15: EnvDate::JulianDay changes the FPU control word on every call (suspicious, not settled)

- Where: EnvSim/SEnvMgr.cpp:976-978, EnvDate::JulianDay (ENVSIM 0x10007530): `_clearfp(); _controlfp(0, 0x300); _controlfp(0, 0x30000);`
- Origin: original
- Category: B
- Cause review: not a bug; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gc-15)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gc-15)
- Kind: wrong behaviour (global side effect)
- Confidence: H
- What: this sets round-to-nearest and 64-bit x87 precision for the calling (main) thread. Direct3D normally runs the game at 24-bit precision (no FPU_PRESERVE). After the first sun/moon update, all x87 float code in every DLL runs at 64-bit precision until D3D resets the control word. P4's harnesses test "24-bit and 53-bit" cases, which suggests the game really runs in both modes.
- Trigger/effect: results that depend on precision (rounding tricks, accumulated sums, multiplayer determinism between machines that update the sky at different moments) can differ during a session. I found no crash from it.
- Fix idea: save the control word and restore it before returning (it changes numerics, hence B; decide together with the precision policy of the rebuild).

### gap pass: camera behaviours / map drawing / GameService (GD)

<a id="gd-01"></a>
#### GD-01: FollowPath's target object "CameraTarget#" is never deleted: a hidden object, its FollowPath and its message monitor leak for every event-camera event

- Where: camera/CameraBehavior/FollowPath.cpp:119-123 and 133-144, CFollowPath::Initialize (CAMERABEHAVIOR 0x10005880); :46 ~CFollowPath (0x10005490); Kernel/Object.cpp:670-677 sObject::AddChild; Kernel.h:462 sRefTarget::DeleteMe
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-01)
- Kind: leak
- Confidence: E (refcount arithmetic); H for the size of the effect
- What: `m_pTarget = new CCameraTarget(p)` goes through `sObject(parent)` -> `p->AddChild(this)`, which does `refcount++` (1). Initialize then does `m_pTarget->refcount++` (2). The destructor only calls `m_pTarget->DeleteMe()` (`if (--refcount <= 0) delete this`), so the refcount drops to 1 and the object stays linked under its parent (the nearest IsKindOf(9) ancestor or m_pRoot), together with the FollowPath created on its render-controller list (line 133) and the CFollowPathMsgMonitor on its controller list (line 143). The orphaned FollowPath keeps running every frame (sObject::Action runs OBJ_RCL), and the monitor keeps relaying the orphan's waypoint events to the camera object's controllers.
- Trigger/effect: EventCamera.cpp:411-418 creates a new FollowPath with a Target_waypoint for every event (torpedo launch, impact, ship sinking, depth charge...) and deletes it at the end of the event (EventCamera.cpp:356-358). Each event therefore leaves one CameraTarget# object plus two controllers in the scene until the mission ends (the scene teardown then frees them). Memory and per-frame work grow over a long patrol with the event camera on; no visible effect otherwise.
- Fix idea: drop the extra `refcount++` (or call `m_pTarget->parent->RemoveChild(m_pTarget, false, true)` in the destructor); delete the monitor with the target.

<a id="gd-02"></a>
#### GD-02: FollowPath re-initialisation adds another CFollowPathMsgMonitor each time

- Where: camera/CameraBehavior/FollowPath.cpp:126-145, CFollowPath::Initialize (0x10005880); :77-82 Stop (0x100055e0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-02)
- Kind: leak / wrong behaviour (duplicated messages)
- Confidence: E (code); H (how often Stop + restart happens)
- What: Stop() clears m_bInit, so the next Action calls Initialize again. With m_pTarget already there, the target's FollowPath is found and reused, but `new CFollowPathMsgMonitor(&m_pTarget->controllers, ...)` (line 143) runs unconditionally, so every restart adds one more monitor and every target-path event is relayed once per monitor.
- Trigger/effect: a FollowPath that is stopped and restarted (ReportCamera::Action and StartEscape call Stop; CommandForward's Scroll Lock stops and resets the controllers after it; EventCamera message -91). Small leak, duplicated FOLLOWPATH_EVENT messages (a FollowPathMonitor just stores the same event again).
- Fix idea: create the monitor only when the target FollowPath is created (inside `if (!fp)`).

<a id="gd-03"></a>
#### GD-03: CFollowPath::Action dereferences its target before the NULL test

- Where: camera/CameraBehavior/FollowPath.cpp:205-213, CFollowPath::Action (0x10005ed0)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-03)
- Kind: crash
- Confidence: E (code); H (a FollowPath without target is not seen in stock data)
- What: `sObject *obj = target; if (!m_bInit) { Initialize(); if (!obj->geometry) obj->geometry = new AxisRenderGeom; ... } if (!obj || !m_nWPClassID) return;`. The `!obj` test comes after `obj->geometry`.
- Trigger/effect: a FollowPath created and run before Assign (EventCamera assigns before Action; data-created ones are assigned by the loader). CTD.
- Fix idea: move the `!obj` test to the top.

<a id="gd-04"></a>
#### GD-04: FollowPath: a zero tangent makes the curve parameter infinite/NaN and the camera position NaN for good

- Where: camera/CameraBehavior/FollowPath.cpp:180-199, CFollowPath::ActionMove (0x10005be0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-04)
- Kind: wrong behaviour (NaN camera), possible crash downstream
- Confidence: E (code); H (needs a Bezier with a zero tangent, i.e. coincident control points or zero waypoint tangents)
- What: `step = v / FP_Length(tan) * 0.1f` with no zero test (line 183 and 194). Length 0 gives step = +inf, m_fT = inf; in the loop `dt = m_fT / step` = inf/inf = NaN (or finite/inf = 0, then `m_fT = inf * 0` = NaN), `m_fT = step * dt` = NaN. The loop then ends (NaN >= 1 is false), GetPoint(NaN) gives a NaN position, and because m_fT stays NaN every later frame does too. Before that, the loop's CheckForEvents(from, 1.0f) fires the rest of the segment's events at once. (I checked: the NaN ends the loop, so this does not hang even on a circular waypoint chain.)
- Trigger/effect: a cut-scene/event camera path whose waypoints coincide or have zero tangents. The camera (and its CameraTarget#) is at NaN: black or garbage view until the path is restarted; NaN camera positions may reach the sound listener and the culling code.
- Fix idea: if the tangent length is below a small epsilon, use the chord length to the next waypoint (or skip the segment); reject NaN m_fT.

<a id="gd-05"></a>
#### GD-05: CReportCamera copy constructor leaves every member uninitialised; the destructor deletes m_pMat and frees m_szEscapeEvent

- Where: camera/CameraBehavior/ReportCamera.h:35 (copy ctor), 36-40 (destructor), 43-44 Clone (CAMERABEHAVIOR 0x10008a30, MATCH, so the original's body is this empty one)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-05)
- Kind: crash / corruption (heap)
- Confidence: E (code); H (whether a ReportCamera is ever cloned)
- What: `CReportCamera(CReportCamera &other) : sRenderController(other) {}`. m_pMat, m_szEscapeEvent, m_pFlags, m_bStarted, m_bDraw, m_fEscapeTime and the rest are heap garbage. The destructor does `delete m_pMat; if (m_szEscapeEvent) EngFree(m_szEscapeEvent);`; Render uses m_pMat; Message strcmp's m_szEscapeEvent. Same pattern as the VisualDamageManager clone bug.
- Trigger/effect: cloning an object hierarchy that carries a ReportCamera (sObject copy constructor -> controller Clone). Deleting the clone frees garbage pointers: heap corruption / CTD.
- Fix idea: copy the properties (EscapeKey, times, a strdup of EscapeEventName), create a new material, zero the state, re-fetch m_pFlags.

<a id="gd-06"></a>
#### GD-06: CReportCamera::Message strcmp's a NULL EscapeEventName on any follow-path event

- Where: camera/CameraBehavior/ReportCamera.cpp:93-102, CReportCamera::Message (0x10008830)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-06)
- Kind: crash
- Confidence: E (code); H (data: depends on an intro/report camera without EscapeEventName whose path has events)
- What: `if (!strcmp(m_szEscapeEvent, (char *)p1)) StartEscape();` p1 is tested, m_szEscapeEvent (a CAllocStrProp, 0 by default, ctor line 71) is not.
- Trigger/effect: a ReportCamera whose EscapeEventName is empty in the data, on an object whose FollowPath fires a waypoint event (FOLLOWPATH_EVENT reaches all controllers of the object). CTD in strcmp.
- Fix idea: `if (m_szEscapeEvent && !strcmp(...))`.

<a id="gd-07"></a>
#### GD-07: CFollowPathMonitor keeps a raw IFollowPath pointer; Freeze/GoNow may call a deleted FollowPath

- Where: camera/CameraBehavior/FollowPathMonitor.cpp:96-105 Message (0x100063e0) stores `m_pFP = (IFollowPath *)p2`; :20-38 CFPMFreezeAction/CFPMGoNowAction::Execute (0x10006230, 0x10006280) call `m_pMon->m_pFP->Freeze/GoNow`
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-07)
- Kind: crash (use after free)
- Confidence: H
- What: the sender of the last event is remembered without a reference. Events from the target path arrive through CFollowPathMsgMonitor with p2 = the target FollowPath's interface. When the FollowPath (or its CameraTarget#) is deleted (EventCamera deletes its FollowPath at the end of each event, GD-01) the pointer dangles, and a state-machine script calling the FreezeFuncName/GoNowFuncName action afterwards calls through it.
- Trigger/effect: a scripted camera (state machine using the monitor's actions) that freezes/releases a path after the path was replaced. CTD or a call into a freed vftable.
- Fix idea: hold the sender through an sAutoPointer on its controller, or clear m_pFP when the FollowPath is destroyed.

<a id="gd-08"></a>
#### GD-08: CMechShocksPendulum skips the pendulum's unit conversion when the mechanical controller is inactive at the first frame

- Where: camera/CameraBehavior/ShocksCollision.cpp:297-326, CMechShocksPendulum::Action (0x1000a280); camera/CameraBehavior/ElasticPendulum.cpp:203-211, CMechPendulum::Init (0x10004fe0); :77-85 CElasticPendulum::Init (0x10004a60)
- Origin: original
- Category: B (the fix changes how the interior camera sways in that case)
- Behaviour review: visible, gets a switch (unsettled (the code path is confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gd-08)
- Kind: wrong behaviour
- Confidence: E (code path); H (whether the mech controller's m_bActive is false on the first frame)
- What: CMechPendulum::Init returns early when the mechanical controller is found but `!m_bActive` (line 204), before it calls CElasticPendulum::Init (which sets m_bInit and converts Dumper -> 2*sqrt(k)*Dumper, Elasticity *= 9.81, MaxAngle deg -> rad). CMechShocksPendulum::Action does not look at that: it goes on, sets `m_bInit = true` itself (line 325), and CMechPendulum::Action / CElasticPendulum::Action then never call Init. The pendulum runs with the raw property values (defaults: k 10 instead of 98.1, damping 0.8 instead of about 5.06, a 180-"radian" limit, i.e. no limit), and m_vPos was never set (first-frame kick, clamped to length 1). Plain CMechPendulum is not affected (CElasticPendulum::Action calls the base Init).
- Trigger/effect: interior camera (MechShocksPendulum) whose boat mechanics are not active when the camera's controllers first run. The camera sways under-damped and without an angle limit for the whole mission.
- Fix idea: in CMechShocksPendulum::Action return while CMechPendulum::Init has not set m_bInit, or call CElasticPendulum::Init when m_bInit is set there.

<a id="gd-09"></a>
#### GD-09: MechShocksPendulum / ShocksCollision keep raw pointers to the boat's mechanics and collision manager; the unregister can be skipped

- Where: camera/CameraBehavior/ShocksCollision.cpp:287-294 ~CMechShocksPendulum (0x1000a220), 303-308 registration in Action; :54-62 ~CShocksCollision (0x10009a50), 119-134 Message (0x10009c60, `CollisionMgr(m_pMgr)` on a kept pointer); ElasticPendulum.h:80 m_pMech
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-09)
- Kind: crash (use after free / dangling listener)
- Confidence: H
- What: the pendulum registers itself (ICollisionListener) with the hit-listener registry of the player's boat (found through `m_pOwner+0x7F8`). The destructor unregisters only if `m_pOwner->+0x7F8` is still non-NULL and `m_pMech->target` is set, and it dereferences m_pMech, a raw pointer to a controller on the boat. If the camera's owner has already dropped the boat (0x7F8 NULL) the registry keeps a pointer to the destroyed pendulum (CHitListeners::OnHit then calls a freed object); if the boat's controller is gone first, the destructor reads freed memory. ShocksCollision's Message E004/E005 call through its kept m_pMgr in the same way.
- Trigger/effect: teardown orders where the camera hierarchy and the player's boat are destroyed or detached separately (mission end, player boat replaced). CTD on the next hit/collision or at teardown.
- Fix idea: keep the registry/mech through sAutoPointers; unregister from the registry pointer saved at registration, not one re-found through the owner.

<a id="gd-10"></a>
#### GD-10: SphericalMove::Action's guard dereferences a NULL parent

- Where: camera/CameraBehavior/Spherical.cpp:84, CSphericalMove::Action (0x1000a6a0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-10)
- Kind: crash
- Confidence: E (code); H (the camera objects normally have a parent)
- What: `if (!obj || (!obj->parent && obj->parent->geometry)) return;` The second term reads `obj->parent->geometry` exactly when obj->parent is NULL. The intended test was probably `!obj->parent || !obj->parent->geometry`. Init (line 45) handles a parentless object; Action crashes on it.
- Trigger/effect: a SphericalMove on an object without a parent. CTD.
- Fix idea: `if (!obj || !obj->parent) return;`.

<a id="gd-11"></a>
#### GD-11: AxisRotation: "Axe" is clamped with `> 3`, so Axe = 3 indexes past the 3-float arrays (one of them a stack write)

- Where: camera/CameraBehavior/AxisRotation.cpp:188 (`if (m_nAxe > 3) m_nAxe = 0;`), 211, 216, 242 (`a[m_nAxe] = m_fAngle;`), 279; CAxisRotation::Action (0x10001c00), Reset (0x10002050)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-11)
- Kind: corruption (stack)
- Confidence: H (the property is an enum X/Y/Z; 3 or more only from bad data or a configurator)
- What: valid values are 0..2. With 3, `v[3]`/`m_vInput[3]` are read past their arrays and `a[3] = m_fAngle` writes past the local `float a[3]` in Action. Reset uses m_nAxe before Action has clamped it at all (any value).
- Trigger/effect: a modded camera file with Axe 3 or more. Stack corruption in Action, a wrong angle in Reset.
- Fix idea: `if (m_nAxe > 2) m_nAxe = 0;`, and clamp in Reset too.

<a id="gd-12"></a>
#### GD-12: AxisRotation::Reset before the first Action moves a Radius camera to the parent's origin

- Where: camera/CameraBehavior/AxisRotation.cpp:272-290, CAxisRotation::Reset (0x10002050); camera/CameraManager.cpp:244-256 (ActivateCamera sends 0xCE48E005 -> Reset)
- Origin: original
- Category: B (the camera's start position changes)
- Behaviour review: visible, gets a switch (unsettled); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gd-12)
- Kind: wrong behaviour
- Confidence: H (needs Reset to arrive while m_bInit is false; whether the controller is running at the ActivateCamera Action(0) is not settled)
- What: with Radius != 0, Reset sets `obj->local.t = -Radius*fwd + m_Tr.t`. Before the first Action m_Tr is the identity (constructor) and m_fRadius is still in editor units (x10). The object is moved near its parent's origin by 10x the radius; the first Action then saves that wrong position as m_Tr and offsets it again.
- Trigger/effect: an AxisRotation camera with a Radius activated before its controller has had an Action. The camera orbits the wrong point.
- Fix idea: in Reset, do nothing to the position while `!m_bInit`.

<a id="gd-13"></a>
#### GD-13: CameraParams zoom steps have no lower bound: the field of view can reach 0 or go negative

- Where: camera/CameraBehavior/CameraParams.cpp:111-134 CCameraParams::Action (0x10003050), 159-164 Message 0xCE48E023/24 (0x10003130)
- Origin: original
- Category: B (a clamp changes how far the zoom goes)
- Behaviour review: visible, gets a switch (milder than the entry: in the shipped game the steps always come in pairs, so the field of); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gd-13)
- Kind: wrong behaviour (degenerate projection)
- Confidence: H (who sends E023/E024 to a CameraParams camera was not traced; UnitPicker uses the same IDs as game queries)
- What: each step adds +-0.15 to the pending zoom, applied to the camera's tan(fov/2) (`cam->_unk_0xe4 + step`) with no clamp. From the default 39 deg (tan 0.354), three zoom-in steps give a negative value; on the way, 0 gives a zero-width projection (division by zero in the projection matrix). Zooming out has no upper limit either.
- Trigger/effect: repeated zoom-in on a camera that uses CameraParams for zoom. Mirrored or degenerate view.
- Fix idea: clamp the resulting tan(fov/2) to e.g. [0.05, 3].

<a id="gd-14"></a>
#### GD-14: Optical: message 0xCE48E01F sets the zoom unclamped; a zero zoom divides the field of view by 0

- Where: camera/CameraBehavior/Optical.cpp:162-164 Message (0x100081f0), 96-104 SetZoom (0x10007f50)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-14)
- Kind: wrong behaviour (inf field of view, zero near plane)
- Confidence: H (depends on the sender's value)
- What: E020/E021 clamp to [MinZoom, MaxZoom]; E01F stores `m_fZoom = p1` as is. SetZoom then uses `m_fFov / zoom` and `zoom * m_fNear * 0.5f`: zoom 0 gives fov = inf and near = 0, a negative zoom a mirrored projection. SetZoom also does not check m_bActive, so zoom messages forwarded to an inactive Optical (CommandForward) apply its stale saved fov to whatever camera is active.
- Trigger/effect: a set-zoom message with 0 or a negative value (scripts/mods). Broken projection until the next zoom change.
- Fix idea: clamp in E01F as in E020; ignore SetZoom while !m_bActive.

<a id="gd-15"></a>
#### GD-15: CommandForward can recurse without end when a forwarding chain loops

- Where: camera/CameraBehavior/CommandForward.cpp:66-78, CCommandForward::Message (0x10004130)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-15)
- Kind: crash (stack overflow)
- Confidence: H (data: needs a ToCamera chain that loops)
- What: every message is swept again over the ToCamera camera's behaviour hierarchy. If that hierarchy contains a CommandForward pointing back (or ToCamera is its own camera type), the message bounces between them until the stack overflows. There is no re-entrancy guard.
- Trigger/effect: a camera mod with two cameras forwarding to each other. CTD on the first camera command.
- Fix idea: a static depth/re-entrancy flag in Message.

<a id="gd-16"></a>
#### GD-16: FreeMove: jump-to-object reads the reference object's geometry unchecked and keeps it as a raw pointer

- Where: camera/CameraBehavior/FreeMove.cpp:100-108 CFreeMove::Initialize (0x10006e70), 140-142 Message 0xCE48E007 (0x10006fe0)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-16)
- Kind: crash
- Confidence: H (the sender of 0xCE48E007 to the free camera was not traced)
- What: `m_vPos[1] = max(1, FLD(float, m_pRef->geometry, 0x80) + ...)`: no test of m_pRef->geometry (an object without geometry crashes). m_pRef is kept raw; a later 0xCE48E005 with p1 != 0 runs Initialize again on it, after the object (e.g. a sunk ship) may have been deleted.
- Trigger/effect: free camera sent to an object without geometry, or re-activated with "start from scratch" after its reference object was removed. CTD.
- Fix idea: test geometry; hold m_pRef in an sAutoPointer.

<a id="gd-17"></a>
#### GD-17: NavMap: a zoom level below 1 (or PixPerUnit 0) makes the fine grid loop forever

- Where: Menu/NavMap.cpp:1035-1085 CMapView::DrawGrid (SH3 0x004a4620), loops at 1044/1060; 1283-1292 GetRange (0x4a4ee0); 1482-1511 LoadConfig (0x004a5560): `if (atof(p) == 0.0) break; ... m_zooms[i] = atol(p);`
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-17)
- Kind: hang
- Confidence: E (code); H (needs such a Maps.cfg)
- What: LoadConfig accepts a ZoomLevels entry whose atof is not 0 but stores atol of it, so "0.5" becomes zoom 0. GetRange = `m_zooms[m_zoom] * m_width` is then 0 (also with PixPerUnit 0), CNavMapView::Draw calls DrawGrid(range 0) for zoom <= 4, and `while (x < m_mapRight) { ...; x += range; }` never advances: the game hangs. The same zero divides in DrawShape (`2.0f / m_zooms[m_zoom]`), DrawRuler and DrawSensorArcs.
- Trigger/effect: a modded data/Cfg/Maps.cfg with a fractional zoom level (or the uninitialised m_zooms of UI-20). Freeze on opening the navigation map at that zoom.
- Fix idea: reject zoom levels < 1 in LoadConfig; in DrawGrid return when range < 1.

<a id="gd-18"></a>
#### GD-18: DrawAttackView writes the spread fan into `float pts[6][3]` for every selected tube, without a bound

- Where: Menu/NavMap.cpp:2014-2017, 2066-2081 (and the reads at 2151, 2182), CAttackMapView::DrawAttackView (SH3 0x004a7190, STUB); Mission/MisTDC.cpp:42-49 CountSelected, 553-574 SetTubeMask
- Origin: original (the STUB keeps the original's frame layout)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-18)
- Kind: corruption (stack)
- Confidence: E (code); H (stock boats have at most 6 tubes)
- What: `n = tdc->CountSelected()` counts every selected tube below m_nTubes; in salvo mode with n > 1 the loop `for (i = 0; i < n; i++) pts[i] = ...` has room for 6. A salvo mask (SetTubeMask from m_nTubeData) can select more than 6 tubes on a boat that has them.
- Trigger/effect: a modded boat with 7 or more tubes, salvo of 7+ tubes, attack map open. Stack overwrite in DrawAttackView: CTD or corruption of the caller's frame.
- Fix idea: `n = min(n, 6)` for the fan (or size pts from m_nTubes).

<a id="gd-19"></a>
#### GD-19: Map materials are used without NULL tests (missing Maps.cfg entries or unloadable TGAs crash the map)

- Where: Menu/NavMap.cpp:947 DrawSymbol (`g_pMapBackground[5]->textures[0]`, SH3 0x004a3eb0), 992 DrawMarker (`[6]`, 0x004a4360), 1011 DrawScale (`[3]`, 0x004a4480), 1667 DrawRuler (`[3]`, 0x004a5f20), 1658 AddMask (`mat->textures[0]->width`, 0x004a5e60); LoadMapMaterial 1568 (creates the material even when LoadTgaTexture fails)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-19)
- Kind: crash
- Confidence: H (needs a missing or bad map material)
- What: LoadMapMaterials leaves g_pMapBackground[i] NULL for a missing key, and LoadMapMaterial wraps a failed TGA load in a material with textures[0] = NULL. These draw functions read `mat->textures[0]->width/height` directly. (DrawSymbol and DrawShape test their own `mat`, but not the selection sprite [5].) Related to UI-43 (the same loader's sscanf).
- Trigger/effect: a modded Maps.cfg missing Mat3/Mat5/Mat6, or a TGA that fails to load. CTD when the map is drawn.
- Fix idea: test the material and texture in each function (skip the element), or substitute a 1x1 texture at load time.

<a id="gd-20"></a>
#### GD-20: MapGrid AppendSub_* table lookups run past their tables in several areas: wrong grid-square numbers, buf[5] at risk

- Where: Menu/MapGrid.cpp:343-770, the AppendSub_* bodies (SH3 0x004979d0-0x0049af50) called from AppendSub_49ca80 (0x0049ca80) / AppendSub_49cd30 (0x0049cd30); index `-(int)(y / -step)` = (int)(d / step), d = band top - y
- Origin: original
- Category: B (correct numbers would change what the map shows for those strips)
- Behaviour review: visible, gets a switch (confirmed (effect milder: the long strips lie mostly over land)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gd-20)
- Kind: wrong behaviour; out-of-bounds read (stack/.rdata)
- Confidence: E (computed from the band tables and table sizes with a script over the source); H for what the over-read returns
- What: the tables carry their own count in element 0 ("first entry = count"), but the code never checks it. For each band row I compared the largest reachable index with the table size. Single-index overruns on thin edge strips (0.05-0.4 units) are common, e.g. AD (0x4979d0) for lon in (24.2, 24.25], (37.2, 37.3]; CJ (0x49aa00) tA..tJ for (-17.5, -17.3]. The wide ones:
  - BH (AppendSub_499640, rows n=93..101): index up to 15 against tables of 4-11 entries for lon in (-30, -23] (about 7 units wide),
  - AO (AppendSub_498c10, n=102..104): tB/tC/tD (7 entries) up to 13 for lon in (-30, -21.5]; n=105..107: g_sub3/4/5 index 11 for (-30, -27.5] (reads the next global table, so it shows a plausible but wrong number),
  - BG (AppendSub_499280) and CH/CJ (0x49a4b0/0x49aa00) strips of 0.1-0.4 units.
  The overrun reads neighbouring locals or frame data. If the value read is 0 or positive it is printed with `_itoa` into the local buffer. Three functions (0x499280, 0x49a4b0, 0x49aa00) use `char buf[5]`: a value of 10000 or more (e.g. a saved return address) would write past it. Which slot lies next to each table was not checked against the binary.
- Trigger/effect: the grid-square name (map cursor readout / labels) shows a wrong or garbage number in those areas. A buffer overflow is possible but not shown.
- Fix idea: clamp the index to `table[0] - 1` (the stored count) and append nothing past it; give buf 12 bytes.

<a id="gd-21"></a>
#### GD-21: movietex NO_PRELOAD modes give the texture the raw decoded frame buffer, which can be smaller than the texture (over-read) and has a different row pitch

- Where: movietex/movietex.cpp:199 (Bink buffer W*H*4), 210-219 (texture m_nWidth x texHeight: width rounded down, height doubled when not a power of two), 284-297 (`(*m_ppTexture)->SetData((char *)m_pBinkBuffer, 0)`), and the AVI branch `SetData(AVIStreamGetFrame(...) + 1)`; Kernel.h:784 SetData only stores the pointer; movietex::Action (MOVIETEX 0x10001c30)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-21)
- Kind: crash (heap over-read) / wrong behaviour (skewed image)
- Confidence: H (how the renderer uploads `pixels` was not traced; the sizes are shown in the code)
- What: in the NO_PRELOAD modes the texture is created as m_nWidth x texHeight (for a 512x300 movie: 512x512), but its pixel pointer is set to a frame buffer of W x H (512x300). An upload of the full texture reads 512*212*4 bytes past the Bink buffer. With a width that is not a power of two (640 -> 512) the rows are also read with the wrong pitch. Not settled either: BinkCopyToBuffer gets a negative pitch with the buffer's start address; whether this Bink version expects the last row's address with a negative pitch (as it does for bottom-up DIBs) was not checked. The reader at :234 assumes the image ends up bottom-up inside the buffer.
- Trigger/effect: a .bik/.avi movietex material in NO_PRELOAD_LOOP/SEQUENTIAL mode with a height that is not a power of two. Garbage rows or a CTD on upload.
- Fix idea: decode into m_pBuffer (texture-sized) with the texture pitch, as the PRELOAD path does.

<a id="gd-22"></a>
#### GD-22: ubi.com lobby: session names are cut to 15 characters on arrival but looked up with the full name

- Where: Multiplayer/GameService/Source/GSLobbyMsgs.cpp:55-58 GetSessionNew (MULTIPLAYER 0x10043cb0: `GetText(0, name, 0x21); info->SetName(name)` -> CGSItemBase::m_Name[0x10], GSItem.cpp:30-33); GameLobbyRemote.cpp:177 OnSessionNew (0x10039440) copies that name; 219-227, 241-244, 264-267, 284-287, 305-308, 327-330 (OnSessionRemoved/PlayerNew/PlayerRemoved/MasterChanged/SessionLocked/SessionInfo) Find by the 32-character name
- Origin: original
- Category: B
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-22)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A): unreachable); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#gd-22)
- Kind: wrong behaviour
- Confidence: E (code); not reachable in practice (ubi.com only; our GameServiceSDK stub)
- What: a session name of 16 to 32 characters is stored truncated (CopyName with 0x10). Every later message about that session carries the full name, so `m_List.Find(name, peer)` never matches. Such sessions are refreshed by a repeated LOBBYSESSIONNEW (that lookup uses the truncated name), but they are never removed, and player, master, lock and info updates are never applied to them.
- Trigger/effect: remote (ubi.com) lobby only. Stale sessions in the list.
- Fix idea: keep the session name in a 0x21 buffer (m_Info.m_Name is CGSItemBase's 16 bytes; use a separate field).

<a id="gd-23"></a>
#### GD-23: GameLobbyRemote::OnMessage stops the link from inside the link's own message callback

- Where: Multiplayer/GameService/Source/GameLobbyRemote.cpp:424-429, GameLobbyRemote::OnMessage (0x10039ca0)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-23)
- Kind: crash (use after close)
- Confidence: H; not reachable in practice (ubi.com only)
- What: on a message error the callback calls `OnDisconnect(&m_Link); m_Link.Disconnect(); m_Link.Stop();`. OnMessage is called from m_Link's Process loop, which continues with its socket and buffers after the callback returns.
- Trigger/effect: a malformed lobby message from the ubi.com lobby server. Possible CTD in the link loop.
- Fix idea: set a flag and disconnect after Process returns.

<a id="gd-24"></a>
#### GD-24: RotSpring keeps a raw pointer to its target object across frames

- Where: camera/CameraBehavior/Springs.cpp:150-175, CRotSpring::Action / Message (CAMERABEHAVIOR 0x1000ac90 / 0x1000ad70)
- Origin: original
- Category: A
- Cause review: unsettled; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-24)
- Kind: crash
- Confidence: H
- What: message 0xCE48E007 stores `m_pTarget = (sObject *)p1` with no reference count or deletion notice; every Action then reads `m_pTarget->world`.
- Trigger/effect: a camera locked on a target object (the sender is the camera code that targets a unit) whose object is deleted before the camera is retargeted or cleared, e.g. a ship removed while viewed: Action reads freed memory (wild view or CTD). Whether every sender clears the target before the object dies was not established.
- Fix idea: hold the target through a counted link or an ID and drop it when it is gone.

<a id="gd-25"></a>
#### GD-25: RotSpring normalises a zero vector when the target point is at the camera position

- Where: camera/CameraBehavior/Springs.cpp:157-162, CRotSpring::Action (CAMERABEHAVIOR 0x1000ac90)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#gd-25). Re-check 2026-11-30 against the original binary: not a bug (Kernel Normalize 0x1000ac60 keeps a zero vector at (0,0,0)); the fix was removed, see STABILITY_FIXES.md (Not fixed)
- Kind: wrong behaviour
- Confidence: H
- What: `Normalize(m_vTarget, target - camera)` with no length test; a zero difference gives NaN, which the spring integrates into m_vOut and `asin`/`atan2` turn into a NaN rotation.
- Trigger/effect: a Target_point that coincides with the camera's position: the view becomes NaN (black or garbage) for the rest of the lock.
- Fix idea: skip the step when the length is below a small epsilon.

### gap pass: Kernel render states / math / sound (GE)

<a id="ge-01"></a>
#### GE-01: LowRender pushes local lights into sCamera::lights[20] without a bound

- Where: Kernel/OTLENG_dx.CPP:1357-1360, sCamera::LowRender (KERNEL 0x10012c90); Kernel.h:1177-1178 (`lights[20]` at +0x10C, `nLights` at +0x15C right after it)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-01)
- Kind: crash / corruption (memory)
- Confidence: E (path); H (needs more than 20 lights on one stack)
- What: `if ((obj->_unk_0xae & 1) && obj->IsKindOf(0xb)) { lights[nLights] = (sLight *)obj; nLights++; }` has no limit. sCamera::Message(1000) (Object.cpp:1341) caps the global lights at 20, so LowRender can start with the array full. A light with flag 0xae&2 is not popped after its own subtree: it stays on the stack for all following siblings (popped only at `!--RenderDepth || (flags & 2)`). So the stack is: global lights + local lights on the path + every flag-2 light earlier in the same sibling chain.
- Trigger/effect: entry 20 overwrites `nLights` itself with a pointer. The next `lights[nLights]` store and the pop loops (`LIGHT_OFF(lights[nLights])`) then index far out of bounds, which gives a CTD or corrupts the heap. This needs a scene with many local lights in one sibling chain (harbour or city lights, flares, searchlights, modded light-heavy models).
- Fix idea: `if (nLights < 20)` before the push (and skip the matching pop), or make the array larger.

<a id="ge-02"></a>
#### GE-02: a 3D sound dereferences SMicrophone::primary when only secondary microphones are left

- Where: Sound/SSource.cpp:781-782, SoundSourceCtl::Action (SOUND 0x100084d0); Sound/SMicrophone.cpp:251-256 ~SMicrophone (0x10004090), 195-202 ctor (0x10003fe0)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-02)
- Kind: crash
- Confidence: E (path); H (the order of microphone deletion in practice)
- What: `if (best && best->m_bSecondary && best->target && SMicrophone::primary->target)` has no test of `primary`. When the primary microphone is destroyed, `~SMicrophone` sets `primary = 0`, but the other microphones keep `m_bSecondary = true` (none is promoted). SMicrophone::Action does test `primary &&` (line 294); SoundSourceCtl::Action does not.
- Trigger/effect: SHSound's camera receiver (the first one) is deleted while the interior receiver or another secondary one is still alive and enabled, and that secondary is the nearest microphone to a playing 3D sound. This gives a NULL read and a CTD, for example during scene teardown or with a camera mod that creates and removes receivers. 3D sounds also have no listener at all in that state.
- Fix idea: test `SMicrophone::primary` there, and promote the next microphone to primary (CreateListener) when the primary dies.

<a id="ge-03"></a>
#### GE-03: SdPlaylist::Enable / Select index m_ppSounds without testing it (reached every frame from SdSubCtl)

- Where: Sound/SdPlaylist.cpp:187-196 SdPlaylist::Enable (SOUND 0x10003c40), 216-237 Select (0x10003e10), 127-184 Action (0x10003980); caller SH3Sound/SdSubCtl.cpp:310-344 SdSubCtl::Action (SH3SOUND 0x10007460, `in->vf16(0)` / `vf17(i)`)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-03)
- Kind: crash
- Confidence: E (path); H (data / update order)
- What: `if (!play && m_ppSounds[m_nCurrent])` reads through `m_ppSounds`, which is NULL until the first Action has built it. It stays NULL for good when the playlist has no files (`m_nFiles == 0`: Action sets `m_bInit` and returns) or when "SoundSource" is not registered. Message(2) tests `m_ppSounds`; Enable does not. SdSubCtl calls `m_pInterior->vf16(0)` (Enable(false)) on the interior "DepthCranks" playlist at every environment change while not in the interior. Separately, Select(-2) gives `m_nNext = (0 - 1) % n = -1` (the source comment notes it), and the next Action then reads `m_ppSounds[-1]` (no caller found in sh3.exe/SH3Sound, so this part is latent).
- Trigger/effect: an interior model whose "DepthCranks" playlist has an empty Sounds list (mods), or a SdSubCtl update before the playlist's first Action, gives a CTD on the first camera environment change.
- Fix idea: `if (!play && m_ppSounds && m_ppSounds[m_nCurrent])`; wrap Select(-2) with `(m_nNext - 1 + n) % n`.

<a id="ge-04"></a>
#### GE-04: the sound library reader copies a 16-bit record length into a 16000-byte stack buffer

- Where: Sound/SSource.cpp:622 and 643-652, SoundDataLib::Serialize (SOUND 0x10008bf0, DIFF by block layout); loaded from Data/Sound/SH3.sdl (SH3Sound/SHSound.cpp:231)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-04)
- Kind: crash / corruption (memory)
- Confidence: E (path); H (needs a damaged or hand-edited .sdl)
- What: `n = len[1]*256 + len[0]` (0..65535), then `fread(buf, n, 1, f)` into `char buf[16000]` with no check. The save branch has the same buffer (`len = Save(&d->info, buf)` writes the record before its size is known to fit), but only an editor uses it. A second Load also appends to `pData` without freeing the old list (FindData then finds the newest record first).
- Trigger/effect: an SH3.sdl record longer than 16000 bytes (a broken mod tool or a truncated or corrupted file) overwrites the stack at startup, before the menu appears, which gives a CTD.
- Fix idea: reject `n > sizeof(buf)` (or skip that many bytes); free pData before a reload.

<a id="ge-05"></a>
#### GE-05: unbounded path copies for sound files

- Where: Sound/SSource.cpp:225-228 SoundSourceCtl::Create (SOUND 0x10007d80): `char path[256]; strcpy(path, szFolder); strcat(path, file);`; 632 Serialize `strcpy(szFolder, file)` into `szFolder[0x100]`; Sound.cpp:521 CSSource ctor `strcpy(m_szFile, file)` (m_szFile[0x104])
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-05)
- Kind: corruption (memory)
- Confidence: H
- What: the library folder plus a WaveName of up to 0xFF characters (from the library record or the "File" property) can exceed 255 bytes. The folder copy is not bounded either. The game's own paths are short, so only long mod paths reach it.
- Trigger/effect: a stack overflow in Create (a CTD when the sound is created).
- Fix idea: use `_snprintf` with sizeof(path) and terminate it; check the length in Serialize.

<a id="ge-06"></a>
#### GE-06: with no usable sound device every SoundSource retries DirectSound creation every frame

- Where: Sound/SSource.cpp:724-738 SoundSourceCtl::Action (SOUND 0x100084d0) and 397-402 Create (0x10007d80); Sound/Sound.cpp:301-324 SoundSystemInit, 507 (CSSource ctor calls it)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-06)
- Kind: wrong behaviour (performance) / leak (log)
- Confidence: E (path)
- What: when `g_bSoundOK` is false, Create deletes the new CSSource and leaves `m_pSound = 0`. Action then logs "SND: ERROR: [...] sound not created" and returns without setting `m_b2EC`, so the next frame does it again. Each try constructs a CSSource, and that runs SoundSystemInit: `CoInitialize(0)` plus `DirectSoundCreate8`, and on a SetCooperativeLevel failure also a create/release of the device. This happens per sound controller, per frame.
- Trigger/effect: a PC whose audio device is missing, disabled or exclusively held has heavy frame stutter in 3D scenes (hundreds of sound controllers) and a log that grows quickly.
- Fix idea: remember a failed creation (for example set `m_b2EC` or a "failed" flag) and retry only on SoundMgr's refresh; in SoundSystemInit, do not retry after a failure.

<a id="ge-07"></a>
#### GE-07: a sinking ship's hydrophone clean-up tests the wrong SonarTarget (orphaned propeller loop) and frees a sound others may still hold

- Where: SH3Sound/SdShipCtl.cpp:168-190, SdShipCtl::Action (SH3SOUND 0x10005c90); SonarCtl.cpp:142 and 204 (m_pBest), SonarTarget m_pSound (SonarCtl.h:16); SdAmbient.cpp:380-382 (SdAmbientVol m_ppSources)
- Origin: original
- Category: B (what the player hears on the hydrophone)
- Behaviour review: visible, gets a switch (confirmed (the crash/use-after-free part is not reachable with stock data)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ge-07)
- Kind: wrong behaviour / crash (use after free, H)
- Confidence: E (wrong test); H (the dangling holders)
- What: `if (m_pHydroProp) { if (FLD(sVirtual *, m_pHydro, 0x88)) { ... delete m_pHydroProp's sound } delete m_pHydroProp; }` tests `m_pHydro`, which was just replaced by a fresh "Sink_hyd" SonarTarget whose sound pointer (+0x88) is still 0. So the "hyd_propeller" SoundSource is never deleted while its SonarTarget is. If it was being heard (a looping sound started by SonarTarget::Action), nothing stops it again. If the new SonarTarget could not be created, the test reads NULL+0x88, which is a crash. The block also `delete`s the old "hyd" SoundSource. Any other raw holder of that sound (an AmbientVolume entry listing "hyd", which keeps it in m_ppSources and sends Message(2) to it on every environment change), and SonarCtl::m_pBest (the deleted SonarTarget, kept until SonarCtl's next Action), then dangle.
- Trigger/effect: the player listens on the hydrophone to a ship that sinks. The ship's propeller loop keeps playing at its last volume until the wreck object is deleted. An AmbientVolume that lists "hyd" turns into a use after free at the next environment change.
- Fix idea: test `FLD(sVirtual *, m_pHydroProp, 0x88)`. Stop the sounds (Message(1,0,0)) before deleting them, or keep them and only stop them.

<a id="ge-08"></a>
#### GE-08: active-sonar ping ranking uses stale state of escorts that no longer track the player

- Where: SH3Sound/SdDetect.cpp:107-148, SdDetect::Action (SH3SOUND 0x100031c0)
- Origin: original
- Category: B (the audible "pinged" warning)
- Behaviour review: visible, gets a switch (confirmed (H: the meaning of two of the ranked values is not fully established)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ge-08)
- Kind: wrong behaviour
- Confidence: H (the meaning of target +0x70 / flag 8 is not established)
- What: when a ship stops tracking the player, only `m_fTimer = 1000` (and `m_nCount = -1` while its sonar is still the current sensor) is reset. `m_bActive`, `m_fSpeed` and `m_fDist` keep their last values. The ranking loop over `g_pDetectList` counts every other SdDetect by those fields and never checks that the other one is tracking now (for example `o->m_nCount >= 0` or `o->m_fTimer <= 100`). A current pinger is played only with `m_nCount <= 1`.
- Trigger/effect: in a convoy battle where two or more escorts pinged earlier from closer, a different escort that now pings the player can be ranked behind those stale entries and its pings are not heard. The player loses the cue that he is being pinged.
- Fix idea: clear `m_bActive` / `m_fSpeed` (or set a "tracking" flag) when tracking stops, and count only tracking controllers.

<a id="ge-09"></a>
#### GE-09: an airplane's siren never stops when the airplane has no damage controller

- Where: SH3Sound/SdAirplane.cpp:64-72 Message 0x177C9549 (SH3SOUND 0x10001240), 124-151 Action (0x100013e0)
- Origin: original
- Category: B
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-09)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A): the case cannot occur); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ge-09)
- Kind: wrong behaviour
- Confidence: E (path); H (whether such airplanes get the message)
- What: the message starts the siren as a loop (`Message(1, 1, 1)`) for "10 seconds", but the countdown and the stop are inside `if (m_pDamage && m_nState < 3)`. Without a damage sub-object (id 0x393F8A7E) the siren loops for the life of the airplane.
- Trigger/effect: an endless dive siren on aircraft models without the damage controller (stock or modded).
- Fix idea: move the siren countdown out of the m_pDamage block.

<a id="ge-10"></a>
#### GE-10: the submarine's rain-on-deck sound is never looked up (dead feature)

- Where: SH3Sound/SdSubCtl.cpp:150-163, SdSubCtl::Init (SH3SOUND 0x10006fe0); used at 247-256 (Action 0x10007460)
- Origin: original (Init is FUNC-EQ)
- Category: B
- Behaviour review: kept as is (not a bug (unfinished feature with no data behind it)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ge-10)
- Kind: wrong behaviour
- Confidence: E
- What: Action switches `m_pSound[9]` (rain) on while raining above water, but the name table of Init has only indices 0-8, and nothing else writes slot 9. The pointer is always NULL.
- Trigger/effect: no rain sound on the player's deck (Ambient.RainLocal of SdAmbient still plays).
- Fix idea: add `{ 9, "<rain identifier>" }` to the table if the boat models carry such a sound (check the .sim files for the identifier first).

<a id="ge-11"></a>
#### GE-11: MenuSound dereferences a failed CreateSoundSource

- Where: SH3Sound/SdMenu.cpp:66-75, SdMenu::Action (SH3SOUND 0x10003710)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-11)
- Kind: crash
- Confidence: H (needs "SoundSource" missing, i.e. Sound.act not loaded, or an allocation failure)
- What: `s = CreateSoundSource(...); if (i == 0) { FLD(bool, s, 0x29A) = false; ... } s->Action(-1.0f);` has no NULL test. CreateSoundSource returns 0 when the runtime class is missing.
- Trigger/effect: a CTD at the first menu if Sound.act failed to load (instead of a silent game).
- Fix idea: `if (!s) continue;`.

<a id="ge-12"></a>
#### GE-12: Map() divides by zero when an engine reports a zero maximum speed

- Where: SH3Sound/SdAirplane.cpp:52-60 Map (SH3SOUND 0x100011c0); callers SdShipCtl.cpp:200-207 (0x10005c90), SdAirplane.cpp:113-120 (0x100013e0)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-12)
- Kind: wrong behaviour (NaN)
- Confidence: H (data: a propulsion object with +0x314 == 0)
- What: `m_fMaxRpm = max_speed * StdByMaxRpm * 9.55`. If that is 0, it stays 0 (it is recomputed every frame), and `Map(..., 0, m_fMaxRpm, 2*m_fMaxRpm, rpm)` evaluates `(x - 0) / (0 - 0)`: NaN at rpm 0, inf otherwise. Clamp does not catch NaN (both comparisons are false), so pitch and volume become NaN and go to DirectSound (SetFrequency / SetVolume from NaN).
- Trigger/effect: silent or wildly pitched engine sounds of a unit with a broken or zero engine entry (mods).
- Fix idea: return y1 when `x1 == x0` or `x2 == x1`; make Clamp NaN-safe.

<a id="ge-13"></a>
#### GE-13: SdAmbient's local rain test uses the player unit without a NULL test

- Where: SH3Sound/SdAmbient.cpp:267 SdAmbient::Action (SH3SOUND 0x10002330) -> InRainArea (0x10001e20) `area->geometry`
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-13)
- Kind: crash
- Confidence: H (needs rain, camera above water, and no player unit at +0x7F8)
- What: `InRainArea(sCamera::camlist->world.t, FLD(sObject *, owner, 0x7F8))`. InRainArea reads `area->geometry` first. SHSound tests the same field for NULL before using it (SHSound.cpp:205, 248).
- Trigger/effect: a CTD in a raining scene without a player boat object (scene start or teardown, or special missions).
- Fix idea: test the pointer before the call.

<a id="ge-14"></a>
#### GE-14: scene-start (dt == 0) re-creation does not free the previous controllers (unsettled)

- Where: SH3Sound/SHSound.cpp:245-268 SHSound::Action (SH3SOUND 0x10008170: SonarCtl on the player, `m_pMusic`, `m_pBlur` overwritten); SH3Sound/SdAmbient.cpp:208-216 SdAmbient::Action (0x10002330: 7 ambient loops created again on `dt == 0`)
- Origin: original
- Category: A
- Cause review: not a bug; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-14)
- Kind: leak / wrong behaviour (doubled loops)
- Confidence: H (unsettled: depends on whether dt == 0 reaches a live instance more than once per scene; Game.cpp:486 frees music and blur through Message(1) at scene end)
- What: on `dt == 0` both create new controllers and overwrite the pointers. SdAmbient's old loops stay in the target's controller list and keep playing at their last volume. Another SonarCtl is added to the player's boat each time.
- Trigger/effect: if the engine delivers dt == 0 to the same scene twice (a pause or load path), the ambient sounds are doubled and the memory grows.
- Fix idea: delete or reuse the existing controllers before creating new ones (keep the m_Snd pointers and only Reset them).

<a id="ge-15"></a>
#### GE-15: the MP3 frame reader can move its read position past the valid data (memmove underflow)

- Where: Sound/Mp3Stream.cpp:362-382 Mp3Stream::NextFrame (SOUND 0x100011d0), 324-338 Sync (0x100010e0), 311-321 Fill (0x10001060)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-15)
- Kind: crash
- Confidence: H (needs sync-looking stale bytes at the end of the buffer)
- What: after a failed `decode_header`, NextFrame does `m_nPos++; goto next;` straight into Sync. Sync reads 4 bytes at m_nPos and returns at once when they look like a sync word, without checking `m_nPos + 4 <= m_nLen`. Near the end of the valid data these bytes are stale. A few consecutive sync-like but invalid stale words push `m_nPos` above `m_nLen`. Fill then runs `memmove(m_buf, m_buf + m_nPos, m_nLen - m_nPos)` with an unsigned underflow, which gives an access violation.
- Trigger/effect: a CTD while streaming a damaged or oddly padded MP3 (0xFF padding at the end).
- Fix idea: in Sync, check `m_nPos + 4 > m_nLen` before the first read (Fill or return 1), and in Fill clamp when `m_nPos > m_nLen`.

<a id="ge-16"></a>
#### GE-16: degenerate (zero-area) faces are "hit" at distance 0 with a zero normal in sphere/mesh tests

- Where: Utils/Geometry.cpp:185-318 utl::GetDistance (triangle) (UTILS 0x10004290), 526-562 utl::IntersectSphereMesh (0x100051a0); used by SH3Collisions/RestrictMovement.cpp:121 RestrictMovement::Push (SH3COLLISIONS 0x10008c40)
- Origin: original
- Category: B
- Behaviour review: visible, gets a switch (unsettled (code confirmed); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ge-16)
- Kind: wrong behaviour
- Confidence: H (needs zero-area triangles in the restriction mesh, which are common in game meshes)
- What: a collinear or zero-area face has the plane (0,0,0,0) (ComputeFaceNormal normalises a zero cross product to 0). Its region tests give region 0, so the function returns `|dist| = 0`, `out = p` and `n = (0,0,0)`. IntersectSphereMesh keeps the smallest distance, so such a face beats every real penetrating face once the sphere overlaps its bounding box (FaceOutside). Push then moves the object by `n * k = 0` four times.
- Trigger/effect: the restricted object (the interior camera in RestrictMovement) passes through walls near a degenerate face. (Region 7 also returns 0 without setting out/n, but it cannot occur for a real triangle.)
- Fix idea: skip faces whose plane normal is zero (or whose area is below an epsilon) in IntersectSphereMesh.

<a id="ge-17"></a>
#### GE-17: ComputeBoundingSphere copies a sub-object's sphere in the sub-object's own frame

- Where: Utils/Geometry.cpp:586-613, CBSphereFinder::Message (UTILS 0x10005340); utl::ComputeBoundingSphere (0x10005460); caller camera/CameraBehavior/Spherical.cpp:52
- Origin: original
- Category: B (camera)
- Behaviour review: visible, gets a switch (milder than the entry (only the museum and object-view cameras use it, and their target al); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ge-17)
- Kind: wrong behaviour
- Confidence: E
- What: when the new sphere contains the running one (`d + m_r < sph[3]`), `memcpy(c, sph, 16)` stores the geometry's centre as given in its own object's space, not `v` (already transformed into the root's space). The root itself is unaffected; a child with an offset or rotation is not. Unit roots without geometry are common, which makes the first child the usual case: there m_r = 0, so the copy happens as soon as the child's sphere contains the root origin.
- Trigger/effect: the spherical (orbit) camera centres on a wrong point (offset by the child's local transform) for objects whose first or biggest geometry is a child node.
- Fix idea: copy the root-space centre (the transformed point before `-= c`) and the radius.

<a id="ge-18"></a>
#### GE-18: ComputeBoundingBox grows the box by only two transformed corners per sub-object

- Where: Utils/Geometry.cpp:100-114, CBBoxFinder::Message (UTILS 0x10003f70); caller SH3Collisions/ColisionableObject.cpp:845
- Origin: original
- Category: B (collision box)
- Behaviour review: visible, gets a switch (milder than the entry (the box is used only to keep the free camera out of ships)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ge-18)
- Kind: wrong behaviour
- Confidence: E (the code); H (how many sub-objects are rotated)
- What: only `bboxMin` and `bboxMax` are transformed into the root's space. For a sub-object rotated by an angle that is not a multiple of 90 degrees, those two points do not bound the rotated box.
- Trigger/effect: a collision box (m_vBox) smaller than the visible geometry for rotated parts, so collisions are missed at the corners.
- Fix idea: transform all 8 corners.

<a id="ge-19"></a>
#### GE-19: utl::IntersectBBwithBB uses B's local centre in place of A's world centre (latent)

- Where: Utils/Geometry.cpp:346-355, utl::IntersectBBwithBB (UTILS 0x10004850)
- Origin: original
- Category: A (no caller in any reconstructed module)
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-19)
- Kind: wrong behaviour
- Confidence: E
- What: `kD = trB(centreB_local) - centreB_local`, where the separating-axis test needs `centreB_world - centreA_world`. `trA.t` and bbA's centre are never used.
- Trigger/effect: none today (no caller found in sh3.exe or the plugins). A future user would get wrong box/box results.
- Fix idea: if it is ever used, compute `cA = trA(centre of bbA)` and `kD = cB - cA`.

<a id="ge-20"></a>
#### GE-20: vertex/pixel shader Load dereferences the error buffer that D3DXAssembleShader may not create

- Where: Kernel/OTLENG_dx.CPP:2761-2763 sVertexProgram::Load (KERNEL 0x10016c60), 2856-2858 sPixelShader::Load (0x10016fd0)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-20)
- Kind: crash
- Confidence: H (D3DX leaves `errors` NULL for D3DERR_INVALIDCALL / E_OUTOFMEMORY, e.g. empty or NULL code)
- What: on failure, `strlen((char *)errors->GetBufferPointer())` is called with `errors` possibly NULL.
- Trigger/effect: a CTD on a shader whose code failed to load (a missing or empty shader file in a mod) instead of the fixed-function fallback.
- Fix idea: `if (errors)` around the copy; otherwise store a fixed message.

<a id="ge-21"></a>
#### GE-21: OptimizeIndices records face numbers as 16-bit values

- Where: Kernel/OTLENG_dx.CPP:2343-2348 (sCacheVertex::face[16] unsigned short), 2392-2430 OptimizeIndices (KERNEL 0x10015ac0), 2359-2388 AddFace (0x100159a0)
- Origin: original
- Category: A
- Cause review: worse than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-21)
- Kind: wrong behaviour (rendering)
- Confidence: H (needs more than 65535 faces in one optimised index list)
- What: `face[...] = i / 3` is truncated to 16 bits, and AddFace has no FaceDone test. A list of more than 65535 triangles makes the cache walk emit wrong (duplicate) faces and drop others: `remaining` reaches 0 early.
- Trigger/effect: holes or duplicated triangles in very large optimised meshes (high-poly mods).
- Fix idea: use `unsigned int` face ids, or skip the optimisation above 65535 faces; test FaceDone in AddFace.

<a id="ge-22"></a>
#### GE-22: SetStageState reads past ArgSource[5] for argument codes 5..15

- Where: Kernel/OTLENG_dx.CPP:737-739, SetStageState (KERNEL 0x10011710); ArgSource at line 273
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-22)
- Kind: wrong behaviour
- Confidence: H (needs a material file whose stage combiner uses source codes > 4)
- What: `ArgModifier[...] | ArgSource[v & 0xf]` indexes a 5-entry table with a 4-bit field from the material's stage word (+0x60). Out-of-range codes read the following .data (sCamera::MaxColor, nCullMode, ...) as D3DTA_ values.
- Trigger/effect: undefined texture-stage arguments (wrong colours) for such materials. No crash.
- Fix idea: clamp the code to 0..4 (or map unknown codes to D3DTA_CURRENT).

<a id="ge-23"></a>
#### GE-23: SetColorMask enables alpha writes for mask bit 2 (blue)

- Where: Kernel/OTLENG_dx.CPP:1055, sCamera::SetColorMask (KERNEL 0x10012270)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-23)
- Kind: wrong behaviour
- Confidence: E (harmless with the masks the game uses: 0, 1, 0xF in Sun.cpp, SunHalo.cpp, WaterObject.cpp)
- What: `if (mask & 3) d3d |= 8;` should be `mask & 1`. A mask with blue but not alpha also writes alpha.
- Trigger/effect: none in the stock game; it matters only for a new caller.
- Fix idea: `mask & 1`.

<a id="ge-24"></a>
#### GE-24: gliReadTGA: integer overflow of the pixel allocation, unchecked allocations, NULL pixels for empty images

- Where: Kernel/tga.cpp:176 and 154, gliReadTGA (KERNEL 0x1001bf50)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-24)
- Kind: corruption (memory) / crash
- Confidence: H (damaged or huge TGA headers)
- What: `new unsigned char[outbytes * height * width]` is computed in int: 4 * 65535 * 65535 wraps, so a small block is allocated and the row loop writes `height` rows of `width` pixels past it. Neither the pixel block nor the colour map is tested. EngAlloc(0) returns NULL, so a 0-width or 0-height image returns `pixels = NULL`. K5 lists the missing checks on the source data and RLE runs; this is the output side.
- Trigger/effect: heap corruption or a CTD on a damaged TGA in a mod. A legitimate but large TGA can fail its allocation, which is a CTD.
- Fix idea: reject width/height of 0 or above the device's max texture size before the allocation, compute the size in 64 bits, test the results.

<a id="ge-25"></a>
#### GE-25: 16-bit TGAs lose their 1-bit alpha

- Where: Kernel/tga.cpp:207-212, gliReadTGA (KERNEL 0x1001bf50)
- Origin: original
- Category: B (visual)
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-25)
- Behaviour review: not player-visible, moved to category A (not player-visible (should be category A)); see [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md#ge-25)
- Kind: wrong behaviour
- Confidence: E
- What: the 1555 expansion writes `0xff000000 + ...` and ignores bit 15, so every pixel is opaque.
- Trigger/effect: cut-out (masked) 16-bit TGA textures show their transparent parts (relevant for mods that ship 16-bit TGAs).
- Fix idea: `(v & 0x8000) ? 0xff000000 : 0`.

<a id="ge-26"></a>
#### GE-26: CDrawing's constructor leaves the render offset uninitialised (latent)

- Where: DrawLib/DrawingBase.cpp:6-9, CDrawing::CDrawing (DRAWLIB 0x100010a0); used by Render(sCamera *) (0x10001180)
- Origin: original
- Category: A
- Cause review: unreachable; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-26)
- Kind: wrong behaviour
- Confidence: E (latent: the only user, Menu/NavMap.cpp, renders layers directly with offset 0 and never calls Render(cam) or SetOffset)
- What: only `m_pLayers` is set. `m_fOffsetX/Y` are heap garbage until SetOffset.
- Trigger/effect: none today.
- Fix idea: initialise both to 0.

<a id="ge-27"></a>
#### GE-27: QuatToColor turns NaN components into a set top bit of the packed colour

- Where: Kernel/Math.cpp:316-322, QuatToColor (KERNEL 0x1000aea0)
- Origin: original
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-27)
- Kind: wrong behaviour
- Confidence: E (the arithmetic); H (how often NaN colours reach it, e.g. the 0/0 transparency of BUG_AUDIT line ~5476)
- What: both clamps are false for NaN, so `FastFtoi(NaN * 255)` = 0x80000000 is shifted in. For alpha (shift 0) that sets bit 31 = the top bit of red, so a NaN alpha also corrupts red.
- Trigger/effect: wrong colours (red tint) on top of the transparency glitch when a NaN colour or alpha is drawn.
- Fix idea: treat `!(x >= 0)` as 0 in COLORBYTE.

<a id="ge-28"></a>
#### GE-28: numeric edges of the Math helpers (NaN or untouched outputs)

- Where: Kernel/Math.cpp:592 MatrixToQuat (KERNEL 0x1000b990); 256-265 FastNormalize (0x1000acc0); 417-430 PointProjectionOnLine (0x1000b450)
- Origin: original
- Category: A
- Cause review: milder than the entry; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-28)
- Kind: wrong behaviour (NaN / stale values)
- Confidence: H
- What: MatrixToQuat takes `sqrt(m[i][i] - m[j][j] - m[k][k] + 1)` with no clamp; a scaled or slightly non-orthonormal matrix with trace <= 0 can make it negative, which gives NaN. FastNormalize leaves `r` unwritten when `|v|^2 <= 1e-37` (callers with r != v: SEnvMgr.cpp:1865, Sky.cpp:97, Sun.cpp:102 then use stale or uninitialised data), and it has no Newton step (about 3.4 % error by design). PointProjectionOnLine divides by `|b - a|^2` without a test (no caller found outside Kernel). Normalize, ToRadAngles, QuatToVersorAngle and the acos/asin uses are guarded (SafeAcos/SafeAsin, zero-length tests), and sintab lookups are masked (no out-of-range index for any input).
- Trigger/effect: rare NaN rotations from data with scaled matrices; stale sun/moon/sky direction for a zero vector.
- Fix idea: clamp the sqrt argument at 0; set r = 0 (or a default axis) in FastNormalize's else branch.

<a id="ge-29"></a>
#### GE-29: A ship's hydrophone target keeps a raw pointer to a child effect's sound (SonarTarget)

- Where: SH3Sound/SonarCtl.cpp SonarTarget::Action (SH3SOUND 0x10009030: `m_pSound = FindSound(...)`, kept raw), FindSound (0x10008e60: the target and its children, depth first); the readers SonarCtl::Action (0x10009250), SdShipCtl::Action (0x10005c90), SdSubCtl::Action (0x10007460)
- Origin: original (found 2026-12-18 in a crash dump of the x64 build; added after the audits)
- Category: A
- Cause review: confirmed; see [STABILITY_FIXES.md](STABILITY_FIXES.md#ge-29)
- Kind: crash (use-after-free)
- Confidence: H (data- and timing-dependent)
- What: a ship model without its own "hyd" sound takes the "hyd" sound of a child effect (GWX's depth charge explosion); when the effect ends and is deleted, the SonarTarget and the ship / submarine sound controllers keep using the freed sound.
- Trigger/effect: CTD after loading a save near depth charge explosions, with a GWX ship that lacks "hyd".
- Fix idea: hold the sound in an sAutoPointer and refresh the raw pointer before use.

## Already documented elsewhere (re-listed by the reviews)

- KNOWN: `CNetStream::ReadString` / `ReadStr` write up to 256 bytes into an unsized buffer (Pages/NetStream.h:93, :185) - GROUNDWORK 4 / 2.4 item 4.
- KNOWN: `CGameInfo::LoadCrewFile` head / body indices only reduced with `%` (zero count = divide by zero, negatives unchecked); the consumers are `CGame::AttachSlotModel` (Game.cpp:2052-2076, 0x406530) `faces[head][face]`, `extras[special][extra]` - GROUNDWORK 2.4 item 4.
- KNOWN: H.sie crew-record-1 state moved by record moves (`MoveToCareer`, `DropCrew`) - GROUNDWORK 2.5. New mover in this range: SH3A-24 (`ArrangeCrewForSide`).
- KNOWN: `GetSavedFilesPerPatrol` unbounded `m_saves[100]` (called from PageCareerNew.cpp:102, :186, :194) - GROUNDWORK 4.
- KNOWN: in-place truncating `CIniFile::SaveFile` behind every career / patrol / crew / Log_%d.cfg / main.cfg write of CareerUtils.cpp (`SaveCareer` 0x4416c0), CampaignUtils.cpp:480-481, PageFinal.cpp:245 - GROUNDWORK 2.4 item 1.
- KNOWN: player text (captain's log entry, PageCaptainLog.cpp:228, saved by `CLogbook::Save` from PageFinal.cpp:245) is not escaped for the ini parser - GROUNDWORK 2.4 item 3.
- KNOWN (code comment only): the log paging helpers skip an invalid message without a NULL test of the next pointer (MenuMovie.cpp:482). Listed again inside SH3A-01 because the same loops also hang.
- KNOWN: `CPageSaveInGame::SaveCareerGame` 0x4700f0 (PageSaveInGame.cpp:354-358): no bound on `m_nSaves`, and the save is recorded before command 0x12f succeeds. See GROUNDWORK 2.4 items 4 and 6.
- KNOWN: `CGameInfo::DeleteFiles` strstr match, reached from PageLoadInMission.cpp:191, PageLoadCareer.cpp:481/555/560. See GROUNDWORK 2.4 item 7.
- KNOWN: `PageLoadInMission::Message` 0x471730 (PageLoadInMission.cpp:206) loads the crew file before command 0xc9 can fail. See GROUNDWORK 2.4 item 6. SH3B-08 is the same pattern in PageLoadCareer, which is new.
- KNOWN: `GetSavedFilesPerPatrol` has no bound and uses strcpy into 32 bytes. These pages call it: PageSaveInGame.cpp:87, PageLoadCareer.cpp:282/357/491/559/652/714, PageSetPlayerName.cpp:183. See GROUNDWORK section 4.
---
- KNOWN: wpn_KGun::Update `DeleteList(&c->controllers)` with c == 0 (same code in wpn_DCRack::Update DCRack.cpp:304, CSimKGunNet::OnNetMessage KGun.cpp:370) - P9.md "Original bugs kept"
- KNOWN: amun_AcousticTorpedo::vf29 steers by a half turn - P9.md
- KNOWN: SimSerShipRec `k` uninitialised on a failed read - P10.md
- KNOWN: SimSerPose angles uninitialised on a failed read - P10.md
- KNOWN: CSimBombNet / CSimTorpedoNet::SendNetMessage write through a failed EngAlloc - P10.md
- KNOWN: CSimManNet::InstantSave raw `sObject*` cursor m_n84 - GROUNDWORK.md section 4
- KNOWN: CGameInfo::LoadCrewFile 0x4e0770 (gameinfo.cpp:928): NrQual vs m_qual[3], `%` by a zero head/body count, unbounded BodyIdx. GROUNDWORK.md section 4. **The same code is in CGameInfo::LoadCrewConfig 0x4ef450 (gameinfo.cpp:4694)**, which reads data\cfg\crew_config_*.cfg (mods), so the fix has to go into both.
- KNOWN: CMsgList::Load 0x4e46b0 (gameinfo.cpp:2162): NbParam / Param%d unbounded. GROUNDWORK.md section 4.
- KNOWN: CGameInfo::GetSavedFilesPerPatrol 0x4f8f80 / SortSavesByDate 0x4ef240 (gameinfo.cpp:4630/4668). GROUNDWORK.md section 4. Extra detail: if PopEarliest does not pop an entry (its date was left uninitialised by the failed GetFileWriteTime), `names[i]` is copied uninitialised from the stack with strcpy into the 32-byte m_saves[i]. The source has no terminator, so this overflows as well as giving the wrong order.
- KNOWN: CGameInfo::DeleteFiles 0x4e2200 (gameinfo.cpp:1462): strstr match, chdir not restored on the _findfirst failure path. GROUNDWORK.md section 4.
- KNOWN (instance): CNetStream::ReadString (NetStream.h) as used by CGameInfo::Serialize 0x4fb440 (gameinfo.cpp:5815). `SerializeString(m_subClassName)` reads up to 255 bytes into the 0x19-byte m_subClassName. A damaged save then overwrites m_subUnitName, m_nFlotillas (+0x236350, the loop bound used by SH3/Pages/CareerUtils.cpp) and the start of m_flotillas[0].
- KNOWN: sUnitContact::Serialize m_nSamples read without a bound (array of 3) - GROUNDWORK.md section 2.4 item 4 / section 4 table
- KNOWN: sUnitContact::Serialize writes ContactSample raw (CEarthCoords vptr + padding) - GROUNDWORK.md 2.4 item 5 / section 4 table
- KNOWN: CPageModeA::Load 0x1000ee60 - fread on an unchecked fopen of `.nop` - GROUNDWORK.md section 4
- KNOWN: CReplayConverter::Convert 0x1000bd80 - `while (left)` with fread returning 0 hangs - GROUNDWORK.md section 4
- KNOWN: CReplayWriter::SendNetChunk 0x1000bc20 - one write error silently stops the recording - GROUNDWORK.md section 4 (MP-03/MP-05 below show what the following saves then do)
- KNOWN: CSimManNet::InstantSave 0x1002d590 (SH3Sim) - raw sObject* cursor kept across messages - GROUNDWORK.md section 4
- KNOWN: CMessenger::Update 0x100045a0 - a packet cut inside a header, or a zero/short length, hangs the receive loop - P1.md section 4. New trigger: in single player the packets come from the `.sav`/`.isf` chunks (CReplayReader), so a damaged save file hangs the load. See also MP-09.
- KNOWN: CMessenger::BeginBuffers 0x100036a0 - unsigned char loop counter (>= 128 machines) - P1.md section 4
- KNOWN: sh3.exe CNetStream::ReadString (NetStream.h) - GROUNDWORK.md section 4. Multiplayer.act has its own copy with the same defect: see MP-103.
- KNOWN: EnvSim VisualDamageManager copy ctor / Clone (0x10013d30), m_pOwner uninitialised - GROUNDWORK 4, CRASH_2026-11-26.md
- KNOWN: SH3Collisions CStaticObject::Collide2 (StaticObject.cpp:497), z0 never reset, only the first column is walked - EOS1_eosB_sh3collisions.md, EOS1_eosB.md
- KNOWN: CCellGrid::Locate (StaticObject.cpp:201) clamps z to m_nHeight - P6
- KNOWN: SweepZones (SH3ZonesCtrl.cpp:182) does not reset s_pSweepRoot on its early return - P6
- KNOWN: a received CDamageMessage never freed m_pStates - P6 (the source notes it was fixed by the 2026-11-24 callcheck)
- KNOWN: CZonesMesh::Validate (SH3ZonesCtrl.cpp:145) reports a bad box through &m_pSpheres[i] - P7 (a crash consequence is new, see COL-10)
- KNOWN: CZonesMesh::BuildCollision does not test its allocation - P7
- KNOWN: CZonesCtrl(list, owner, flag) reads (*list)->next before testing *list - P7
- KNOWN: SH3CollisionEffects::OnCollision tests a's body, then reads COL_MASS(b) - P7 (also the gameplay side: a's damage is gated by b's mass, SH3CollisionEffects.cpp:272)
- KNOWN: CDamageMessage::Serialize reads the state bytes on a full or failed stream - P7
- KNOWN: SH3ColManager::TerrainCollide wraps the z cell with the longitude rule (SH3ColManager.cpp:831) - P7
- KNOWN: SH3ColManager::Explode reads obj->geometry->radius before it tests obj->geometry (SH3ColManager.cpp:1092) - P7
- KNOWN: CSphereZone::Distance2 always returns 0 for a real sphere - P7
- KNOWN: SEnvMgr::Animate writes the received rain camera z into m_vCamPos[0] (SEnvMgr.cpp:2660) - P4
- KNOWN: SEnvMgr DeltaT's always-false `y < 948` test - P4
- KNOWN: AnimationControl::Play (anim 0x10001760), EngAlloc/new failure dereferenced - P1.md section 4
- KNOWN: NoFloodIn::Execute (EffectManagers 0x10003db0) tests damage, not flooding - P3.md section 6
- KNOWN: InteriorEffectsManager copy ctor (0x10003540) copies only TotalToPlay - P3.md section 6
- KNOWN: Lod::BeforeRender (SH3Controllers) extent computed and unused, y tested against x - P5.md
- KNOWN: SearchLightEffect::Action halo created whenever m_pSea is set (`m_pSea + 0x2a8` never null) - P5.md
- KNOWN: FastParticleGenerator::Update dead `strcmp(m_Name, "btf")` - P4.md / EOS1_eosA.md (harmless)
- KNOWN: Kernel K1-K7 list (SetRenderTarget t->data, TMAP set number, ComputeNormals null, CreateDrawList 0xffff wrap, gliReadTGA, WriteSurface fmt 7, sHashTable Clean/Find, copyoverlap, controller interpolation gaps, SetSwapTarget/Source `y + w`). See KERNEL_ASSESSMENT.md 9.5 and GROUNDWORK.md section 4.
- KNOWN: Kernel `PresentFrame` (OTLENG_dx.CPP:676): the device-lost loop blocks in GetMessage and swallows WM_QUIT. See GROUNDWORK.md section 4.
- KNOWN: FileManager `CIniFile::SaveFileAs`/`SaveFile`: truncating write, unchecked fwrite, fixed stack buffers. `CreateIniData`: a 0x2b0a-character line ends the parse. No escaping of `[ ] ; = |`. `NewSection`: uninitialised hash. See GROUNDWORK.md section 4 and P1.md.
- KNOWN: FileManager `SetUserPath`: uninitialised `path` without shfolder.dll. This also covers `path[strlen(path)-1]` on an empty string. See GROUNDWORK.md section 4.
- KNOWN: FileManager `CBigFileManager::OpenBigFile`: unchecked fopen, unbounded entries. See P1.md.
- KNOWN: Utils `MiniDumper` never installed. `InitMiniDumper` strcpy. `CString(int)` memset arguments swapped. See GROUNDWORK.md section 4 and P3.md.
- KNOWN: Sound `WaveReadFile` error code, mpglib `ispow[negative]`, MPEG-2 M/S gain. See P11.md.
- KNOWN: LipsSync `FacialExpression::Action` dereferences target without a test. AnimationControl/LipsSync new-then-deref. See P1.md.
- KNOWN: GWX `NewSection` fix, H.sie crew-record-1 store, Stiebler null-grid hazards, H.sie table indexes. See GROUNDWORK.md section 4 (community-patch table).
- KNOWN: Menu/MapGrid.cpp GetName -> AppendSub_49ca80 reads g_gridBandsA[-3..-1] - BUG_AUDIT UI-24
- KNOWN: Menu/NavMap.cpp LoadConfig: m_zooms uninitialised without ZoomLevels, unknown MapID - BUG_AUDIT UI-20 (GD-17 below adds a new way to get a zero zoom)
- KNOWN: Menu/NavMap.cpp g_mapIcons[..][m_nSizeClass] with size class -1 - BUG_AUDIT UI-42
- KNOWN: camera/CameraBehavior/ReportCamera.cpp m_pFlags raw pointer to a library object deleted regardless of refcount - BUG_AUDIT (entry at line ~6457)
- KNOWN: camera/CameraManager.cpp 0xCE48E008 off-by-one camera index - BUG_AUDIT UI-19 (CommandForward::Action calls it with ToCamera)
- KNOWN: gliReadTGA rejects 15-bit TGAs; colour map with first index > 0 misplaced; no source/RLE bounds checks - K5.md section 4 items 1-2.
- KNOWN: SetSwapTarget / SetSwapSource `y + w` (OTLENG_dx.CPP:646, 653) - KERNEL_ASSESSMENT.md 9.5 / GROUNDWORK.md section 4.
- KNOWN: sBiCubicEvaluator::ComputeMeshNormals without an iteration cap - KRN-11.
- KNOWN: IntersectSphereMesh with a draw-list-only geometry (faceIndices NULL) - KRN-12.
- KNOWN: sController-level `DeleteList(&c->controllers)` with c == 0 in KGun - P9.md (KGun.cpp beyond line 59, not re-read).

## Addenda to earlier entries (from the coverage-gap pass)

- ADDENDUM SH3A-03: the host side can produce an overlong CNetText too. `CPageNetGameSettings::UpdateMission` (PageNetGameSettings.cpp:75, 0x487560) does `strncpy(g_pGame->m_net.m_text.m_text, briefing, 999)` without a terminator, and the CNetText constructor clears only m_text[0]. With a briefing of 999+ characters, `strlen(m_text)` in CNetText::Serialize runs into m_3f0 and beyond, so the host sends n >= 1001, which is what SH3A-03's receiver overflows on. Fix together: `m_text[999] = 0`.
- ADDENDUM MIS-59: CPageLayout keeps the posted contact as m_5c8 for as long as the prompt is open (GA-09), a second holder of the same raw pointer. When OpenCrewMenu returns false (prompt or modal already up, PageLayout.cpp:1175-1176), `sent` is 0 and the closest slot stays set, which is the path MIS-59 describes.
- ADDENDUM SH3B-31 / SH3B-36: the in-port drag/drop bookkeeping errors (GA-02) are a third source of a wrong patrol-start loadout next to InitRoom's index slip, and GA-02's writes reach InitRoom unchanged because UpdateRoom does not rebuild m_28 for the same boat and year.
- ADDENDUM SH3A-03: the received briefing is also appended with `sprintf` into `CPageNetSession::m_info[0x800]` (PageNetSession.cpp:410-421, UpdateInfo 0x4827c0, together with m_45 up to 0x103 chars and localized labels). The normal maximum fits, but an unterminated `m_text` (the SH3A-03 read path) overruns m_info into the heap after the page. On the host, PageNetMissionSettings::Action (0x487f60, line 217 of the .cpp) copies the briefing with `strncpy(m_text, briefing, 999)`, which does not terminate a 999+ character briefing (m_text[999] keeps its old value).
- ADDENDUM SH3A-04: the host's m_194/m_198 that the m_133 strcpy overwrites are sent to every LAN client in the description (`"%u %d %d $...$"`, Multiplayer CPageRecord::Format) and become the unbounded table indices of GB-02 (CTD of the clients browsing the LAN lobby).
- ADDENDUM SH3B-46: the 16+ character boat name of line 701 is also sent to every peer (CGameSettingsMessage type 2), where ReadString writes up to 255 bytes into the same 16-byte field: GB-01. Line 699/701 also use `GetLocalPlayer()` unchecked (GB-04).
- ADDENDUM SH3B-51: CPageRadioMessages::Action (0x477a70, lines 181-184) compares `Log()->m_nCount` (all entries) with `m_numItems` (only the IsValid entries FillList added). If any entry fails IsValid, the counts never match and FillList walks the whole log every frame (no growth, only per-frame work). This supports reading SH3B-51 as "IsValid can be false" being the only case where the mismatch matters.
- ADDENDUM COL-28: `Multiplayer.Master`'s CreateInstance returns a function-local static singleton (Multiplayer/Master.cpp:348-352), so GetMultiplayerMaster() does not leak an instance per call. The unchecked `GetMultiplayerMaster()->GetMode()` also sits in SEnvMgr::Init (SEnvMgr.cpp:2439, 0x1000cdf0), so without Multiplayer.act (or its class) the game crashes at the first EnvSim Action in single player too.
- ADDENDUM COL-27: more unchecked environment pointers on the same paths. (1) The client time-scale branch, Animate SEnvMgr.cpp:2548-2550 (`m_pClouds->m_n54`, `m_pRain->m_n80`). (2) FillWeatherMsg :1608-1628 (0x100095a0) dereferences m_pRain and m_pClouds unconditionally, on every master weather change and in InstantSave :1737 (0x10009d70). (3) The master branch :2603-2604 tests m_pRain but then reads `clouds->m_nChangeToWeather` with `clouds == 0` when m_pClouds is missing. (4) The received date: SetTime :1716-1721 (0x10009c40) splits m_nNetDate with SplitDate and never checks the month, so EnvDate::DaysInMonth reads `g_nDaysInMonth[month - 1]` out of bounds for a month outside 1..12 (a garbage day count; NextDay/PrevDay then keep the bad date).
- ADDENDUM UI-20: besides the missing ZoomLevels key, LoadConfig stores `atol` of an entry it accepted with `atof != 0`, so a fractional level ("0.5") becomes a 0 zoom: a hang in DrawGrid and divisions by zero (GD-17).
- ADDENDUM UI-24: the AppendSub_* bodies behind the same dispatchers also read past their tables in several areas (GD-20).
- ADDENDUM KRN-01: InitRenderStates (OTLENG_dx.CPP:3292-3294, KERNEL 0x100177f0) does not check `CreateVertexBuffer`'s result either, so PrimVB can be NULL after a successful Reset when D3DPOOL_DEFAULT memory runs out. Every Lock result is unchecked: BeginPrimitives (line 815/817, 0x10011b30) leaves `PrimLock` at 0 (FlushPrimitives cleared it), and the batcher then writes vertices to NULL + offset. UpdateDrawList (line 2655, 0x10016970) writes through an uninitialised `p` after a failed Lock. Add these to the KRN-01 fix: no rendering while the VB is NULL or a Lock failed.
- ADDENDUM KRN-40 (context only): the CSSource failure path matters more because of GE-06. Without a sound device a CSSource is created and destroyed per sound per frame, so any destructor defect on that path runs thousands of times.

## Coverage gaps and reviewer notes

### sh3.exe: core, careers, pages A-F

**Coverage**

SH3 root (all read in full): Main.cpp, Game.cpp, Timer.cpp, Window.cpp, input.cpp; headers Game.h,
GameShared.h (inline code and the career/crew layouts used above), CrewData.h, MenuPages.h, MPMaster.h,
MessageFinder.h, Timer.h, Window.h, input.h, _pending_game_decls.h (declarations only).

SH3\Pages before "PageFore": CampaignUtils.cpp, CareerUtils.cpp (+ .h), GroupComStatus.cpp (+ .h),
GunSight.h, ListBinder.h, ListModel.h, MenuMovie.cpp (+ .h, _inl.h, _pch.cpp), MenuUtils.cpp (+ .h; read the
helpers with buffers / parsing, the drawing helpers skimmed), NetSettings.cpp (+ .h, _ext.h), NetStream.h,
Page20mmGun.cpp, Page37mmGun.cpp, PageAcademy.cpp (+ .h), PageAttackMap.cpp, PageAttackPeriscope.cpp,
PageAudioSettings.cpp (+ .h, _pch.cpp), PageAwards.cpp (+ .h), PageBackground.cpp (+ .h), PageBarracks.cpp
(+ .h, _ext.h; two delegated read-throughs, lines 1-5886 and 5887-11741, merged above), PageBinocular.cpp,
PageCampaign.cpp (+ .h), PageCaptainLog.cpp (+ _pch.cpp), PageCareer.cpp (+ .h), PageCareerHist.cpp (+ .h),
PageCareerMain.cpp (+ .h), PageCareerMenu.cpp (+ .h), PageCareerNew.cpp (+ .h), PageComLobby.cpp (+ .h),
PageComMain.cpp (+ .h, _pch), PageConsole.cpp, PageCredits.cpp, PageDeckgun.cpp, PageEffects.cpp (+ .h),
PageEventCamera.cpp (+ .h), PageExterior.cpp, PageFinal.cpp (+ .h).

Lighter passes (grep for buffers / indices / NULL use, then the hits read): Page20mmGun.cpp, Page37mmGun.cpp,
PageAttackPeriscope.cpp, PageBinocular.cpp, PageExterior.cpp, PageEffects.cpp, PageEventCamera.cpp (its debug
text path only), GroupComStatus.cpp, the ATL template part of PageComMain.cpp.


### sh3.exe: pages F-Z

**Coverage**

Read in full:
- PageSaveInGame.cpp/.h
- PageLoadCareer.cpp/.h
- PageLoadInMission.cpp
- PageReplay.cpp/.h
- PagePatrolHist.cpp
- PagePersFiles.cpp
- PageLogs.cpp
- PageUboatAces.cpp
- PageSetPlayerName.cpp/.h
- PageMuseum.cpp (+ header fields)
- PageNavalAcademy.cpp
- PageSelMission.cpp
- PageSingleMission.cpp (+ header fields)
- PageMissionOrder.cpp
- PageTransfer.cpp (+ header)
- PageGameplaySettings.cpp
- PageVideosettings.cpp
- PageUboat.cpp (all 3413 lines) (+ PageUboat.h fields)
- PageUboatUpgr.cpp
- PageFore.cpp
- PageObsPeriscope.cpp
- PeriscopeState.cpp
- PageSpectator.cpp
- PageStatus.cpp/.h
- PageGame.cpp
- PageMain.cpp
- PageMessage.cpp
- PageShell.cpp/.h
- PageHelp.cpp
- PageRadioMessages.cpp (to line 130)
- PageSettings.cpp (Message/Action/ResetAlpha)
- PageIngameOptions.cpp (Message/ResetAlpha)

Read in part (targeted functions plus a risky-pattern grep of the rest):
- PageTorpedo.cpp: lines 1-620 (UpdateRoom, InitRoom, the hit tests); the drag/drop handlers after line 620 only by grep
- PageLayout.cpp: lines 1-560 (FitCrewBar, SetStatus, UpdateFlash, UpdateCrewBar, Draw start); Message 0x47dd10 not read
- PageTDC.cpp: UpdateTubes, LoadSalvos, ResetAlpha
- PageInterior.cpp: SetupScreen, UpdateGunInfo
- PageRecognitionManual.cpp: to line 460 (LoadClasses, ResetAlpha, Action, DrawScale, ShowClass, FirstUnit)
- PageNetSync.cpp: SendText, AddLine, SetLineText, Action, RemoveLine, HandleMessage, Serialize
- PageNetSession.cpp: HandleMessage 0x4830a0, Message 0x483910 (part)
- PageNetGameSettings.cpp: ScanDir, Message (start)
- PagesF_ext.h, PagesI_ext.h, PagesL_ext.h, PageNetSync_ext.h, PageTorpedo.h: inline bodies only

Grep only (no finding from the grep; not reviewed line by line):
- PageNavigationMap.cpp
- PageUZO.cpp
- PageSettingsMenu.cpp
- PageGuiEventCamera.cpp
- PageGuiReplay.cpp
- PageNetClassament.cpp/.h
- PageNetFinal.cpp/.h
- PageNetLobby.cpp/.h
- PageNetLogin.cpp/.h
- PageNetMain.cpp/.h
- PageNetMissionSettings.cpp/.h
- PageNetResults.cpp/.h
- PageNetSessionSettings.cpp/.h
- PageNetSession_pch.*
- PageNetSync_pch.cpp
- PageShell_pch.cpp
- PageTDC_pch.cpp
- PageTransfer_pch.cpp
- PageFore_pch.cpp
- PageFore_inl.h
- PageFore.h
- PagesG_ext.h, PagesH_ext.h, PagesK_ext.h, PagesM_ext.h
- PeriscopePage.h
- StdAfx.cpp/.h

Not code (skipped): TU_MAP*.md, WORKER_RULES.md. There are no subfolders under Pages.


### SH3Sim / Sim / game

**Coverage**

Part 1 (reviewed in full): SH3Sim/AIShip.cpp, AIFight.cpp, AIUnit.cpp, AIAirplane.cpp, AIHumanSub.cpp, AICostalDefense.cpp, Sim.cpp, SimUnit.cpp, Ship.cpp, Submarine.cpp, Airplane.cpp, Hydro.cpp, Extensible.cpp, Funnel.cpp, Sensor.cpp, SimLabel.cpp, CostalDefense.cpp, SimRefs.cpp (placeholder), CPSim.cpp/.h (community patch: no new finding); Sim/AICmdr.h, Sim.h, SimUnit.h, Hydro.h, SimAttached.h, SimParts.h, Sensor.h, Extensible.h, SimMath.h.

Part 2:

Reviewed completely: SH3Sim/Cannon.cpp, SubTorpedoSys.cpp, Torpedo.cpp, FaTorpedo.cpp, LuTorpedo.cpp,
AcousticTorpedo.cpp, Hedgehog.cpp, DCRack.cpp, KGun.cpp, Turret.cpp, Searchlight.cpp, BoldsLauncher.cpp,
Bold.cpp, Bomb.cpp, DepthCharge.cpp, Shell.cpp, SimNet.cpp, SimNetEx.cpp, SimMessages.cpp, SimMessages.h;
Sim/Torpedo.h, Sim/Turret.h, Sim/SimSer.h, Sim/SimUnitNet.h, Sim/Amun.h. Read in support (not audited in
full): AIFight.cpp (ClearPoints, vf30, light selection, Init), AIAirplane.cpp (bomb release),
Sim.cpp (CSimLink, Destroy, SETNET), Hydro.cpp Init/Update, SH3Collisions/SH3ColManager.cpp RayCollide and
ColisionableObject.h SRayHit (to check the views).
KGun.cpp lines 1-59 (includes, net class macro, struct) only skimmed.

Part 3:

All files of src/game reviewed:
- gameinfo.cpp (all 155 functions), gameinfo.h, gameinfo_decls.h
- scene.cpp, scene.h, scene_decls.h
- font.cpp, font.h
- Terrain.cpp, Terrain.h, Terrain_decls.h
- TerUtils.cpp, TerUtils.h, TerHeights.h (table only)
- TerrainMaps.cpp, TerrainMaps.h
- WaterObject.cpp, WaterObject.h
- Sea.cpp, Sea.h, SeaFFT.cpp, SeaFoam.cpp
- SunHalo.cpp, SunHalo.h, SunHalo_pch.h/.cpp
- MineFields.cpp, Locations.cpp, Locations.h, Locations_decls.h
- GameInfoSensor.cpp, GameInfoSensor.h, GameInfoSensor_decls.h
- Env.cpp, Env.h, ConfigureMan.cpp, ConfigureMan.h
- build.json, TU_MAP.md (header part)

The STUB functions in the module are SeaFFT/SeaFFTInv (scalar, used only without SSE), UpsampleHeights and CheckContactsInRange. CheckContactsInRange was compared with the disassembly at 0x4efd50 and has the same logic. UpsampleHeights' 4x4 indexing was re-derived and stays in bounds. The views in gameinfo_decls.h (IGameEventSource, CLibFlagsObject, CUnitsConfigCalls) are only used by MATCH functions, so a slot or argument-count mismatch would have shown in the byte comparison.


### Mission / SimData / StateMachine

**Coverage**
All files of the slice were read in full:
- StateMachine/StateMachine.cpp, StateMachine/StateMachine.h, StateMachine/Placeholder.cpp
- StateMachineCtl/AnimActions.cpp, FakeActionCtl.cpp, ObjFind.cpp, Placeholder1.cpp, SMActionInst.cpp,
  StateMachineCtl.cpp, StateMachineCtl.h, StateMachineWrapper.cpp, VarActions.cpp, StdAfx.cpp, StdAfx.h
Supporting reads: Kernel sAutoList Link/Remove/Sweep and the sObject/sRefTarget controller loops,
sInput layout, property CAllocListProp allocation, Utils GetLocalVarsFrom/CVarSet, LipsSync and anim
interface headers, MisConsole.h, SoundSM.cpp speech view, every RegisterAction/RegisterManual caller.

**Coverage**
Reviewed in full:
* Mission/MisContacts.cpp (all functions 0x4b26b0-0x4b3c10, the creator, Serialize, ReadBytes)
* Mission/MisContacts.h
* Mission/MisTargeting.cpp (0x4b3f80-0x4b4fc0)
* Mission/MisTDC.cpp (0x4b6050-0x4b77d0)
* Mission/ContactSettings.cpp (Load, GetSizeClass, GetRangeClass, GetSpeedClass, and the view helpers SelectInSights /
  SelectAttack copies)
* Mission/CrewAI.cpp (all functions 0x4c03f0-0x4c48cf, including EvaluateTarget, the gun-crew, attack, alert, speed
  and target tasks, CCrewAIConfig)
* Mission/GunTargets.h
* Mission/MisFight.h (the CCrewTask / CCrewAI / CGunCrewTask / CWeaponStations / SWeaponSystem layouts only)

Read for context only (bugs there not reported unless they are the sink of a finding above): MisSelection.cpp
(Selection_OnContactRemoved), MisUnits.cpp (RemoveGroup, RemoveUnitFromGroup, RegisterKill, CGunTargeting),
MisUnitsConfig.h, PlatformsInfo.h, SimData.h (CUnit, CUnitGroup), UnitUtils.cpp (ComputeFiringSolution),
NetStream.h, PageGame.cpp, PeriscopeView.cpp, PeriscopePage.cpp, PageBinocular.cpp, CameraCmd.cpp, SubCmd.cpp,
MisCmd.cpp, RadioReports.cpp, NavMap.cpp, SM_Mission.cpp, game/scene.cpp.

Not reviewed: CTubeSystem::Solve (SH3Sim), so MIS-72's divide-by-zero is unconfirmed.

**Coverage**
All files of the five modules were reviewed.
- SimData: Mission.cpp, MissionObjects.cpp (+ MissionObjects_pins.inc), Units.cpp, RandomUnits.cpp, UnitNames.cpp, UnitsRoster.cpp, Platforms.cpp, Equipment.cpp, Sides.cpp, OrdnanceUnit.cpp, SimData.cpp, StdAfx.cpp/.h, Placeholder.cpp, SimData.h, SimExternalData.h (plus lib/include/TVector.h).
- MissionEngine: MissionEngine.cpp/.h, StdAfx, Placeholder.cpp.
- Mission (Part 1): MisUnits.cpp, MisUnitsConfig.cpp/.h, MissionGenerator.cpp/.h, MisEvTrigObj.cpp/.h, MisNet.cpp (+ MisNet.h views), MisFight.cpp (code part; the rest of the file is declarations for CrewAI/ContactSettings), CampaignRadioMessages.cpp/.h, UnitUtils.cpp, MisSelection.cpp, Logging.cpp, SM_Mission.cpp, MisConsole.cpp, MisUnitsDestroyed.cpp/.h, PlatformsInfo.cpp.
- Mission (Part 3): MisContacts.cpp/.h, MisTargeting.cpp, MisTDC.cpp, ContactSettings.cpp, CrewAI.cpp, GunTargets.h, MisFight.h (layouts).
- StateMachine / StateMachineCtl (Part 2): every file, see the Part 2 coverage list.
- Not settled: CTubeSystem::Solve (SH3Sim) for the divide-by-zero half of MIS-72; whether any plugin calls CMisUnitsConfig::SetGroupLeader (slot 9) to repair leaderless groups (MIS-08/MIS-57).
- Header headings inside Parts 2/3 ("#### Coverage", "#### Out of slice") are the sub-audits' own sections.


### Multiplayer (saves) / MessageNet / Sensors

**Coverage**
Reviewed in full by me:
- Multiplayer: Replay.cpp, PageModes.cpp, Pages.cpp, Pages.h, Master.cpp, PageNetSession.cpp, MPStream.h, MultiplayerShared.h, StdAfx.cpp
- MessageNet: Message.cpp, Messenger.h, IDManager.cpp, IDManager.h, DefaultIDManager.cpp, MessageNet.cpp, MessageNetImpl.h, NetStream.inl, IMessageNet.h, IMessengerDll.h, MessageNet.h, Placeholder2.cpp, StdAfx.h/.cpp
- Sensors: Sensors.cpp, Sensors.h, SensorParams.cpp, SensorsGlobals.c, TU_MAP.md

I checked that TU_MAP.md's note "0x519d00 has no caller / no dynamic initializer" is stale: the original's .CRT$XCU 0x53b29c points to 0x51bd80, which is `mov ecx, 0x631118; jmp 0x519d00`, so Sensors.cfg is read. That is not a bug, but the doc needs fixing.

Reviewed in full by a sub-agent (entries MP-101..118):
- Multiplayer: Client.cpp, FileTransfer.cpp, LobbyRemote.cpp, Lobby.cpp, LobbyLan.cpp, Lobbies.h, SessionInfo.cpp, NetworkTester.cpp, NetworkMonitor.cpp, IcfFolds.cpp, StdAfx.h
- No findings in: Lobby.cpp, NetworkTester.cpp, NetworkMonitor.cpp, IcfFolds.cpp

Reviewed by a sub-agent (entries MP-201..208), in GameService/Source:
- Read in full: GSSocket, GSBitStream, GSString, GSByteOrder, GSPacker, GSMessage, GSLink, GSLinkMsg, GSLinkPack, GameClient, ClientPlayerList, ClientPlayer, GSPlayerList, GameServer, ServerPlayer, GSRegistry, GSSession, GSSessionList, GameLobbyLan, GSLobby, GSConnect, GSAddress, GSResult, GSTrace, GSSelect, GSItem, GSTimerBase, SimpleCrypt (.cpp/.h)
- Read in part: GameService.h, GSItem.h, GSLobbyMsgs.cpp
- Skimmed only (ubi.com path): GSNames.cpp, GameLobbyRemote.cpp/.h, GSService.cpp/.h, GSLobbyInfo.cpp/.h, GSLobbySettings.cpp, GSTimer.cpp, GSTask.h, GSLobby.h, GameLobbyLan.h
- GameServiceSDK (our stub, brief): GSLobbyStub.cpp, GSIniFile.cpp, GSConfig.cpp, Placeholder.cpp, GSSdk.h, GSLobbyRemote.h. No problems found; GSParseSection has an unbounded `name` copy but no caller.

Not reviewed: the SH3Sim side of CSimManNet::InstantSave (outside the assignment; listed as KNOWN).


### SH3Collisions / EnvSim / controllers

**Coverage (part 1: SH3Collisions, EnvSim)**

All files below were read in full (the files of the second part are listed there):
- SH3Collisions: AmmoDamageInfo.cpp, AmmoDamageInfo.h (CP macros), CPCollisions.cpp, ColisionableObject.cpp, ColisionableObject.h, DamageEffects.cpp, DamageMessages.cpp, Debris.cpp, Explossive.cpp, ObjectRemains.cpp, Placeholder1-4.cpp (FITTED phantoms, nothing to report), RestrictMovement.cpp, ScalableParticleEffect.cpp, SH3ColManager.cpp, SH3ColMessages.h, SH3CollisionEffects.cpp, SH3CollisionsCommands.cpp, SH3ZonesCtrl.cpp, SH3ZonesCtrl.h, SH3ZonesProps.cpp, ShipDamageState.cpp, SinkingEffects.cpp, StaticObject.cpp, TerrainCollider.cpp.
- Cross-module vtable shapes checked: IExplosive (dtor, OnHit, OnCollision, OnImpact) against CameraBehavior's ICollisionListener (dtor, OnCollision, OnHit, OnExplosion; the names differ but the slots line up with the data each handler reads), EnvSim's CGameEventListener (4 slots, now fixed), IHitListeners as ShipDamageState and ShocksCollision see it (Register = slot 1), and the 0x36BAFC7F slot 14 (ScalableParticleEffect::Bind, 6 arguments) as DamageEffects and DamageMessages call it. No new slot mismatch found.
- EnvSim: read in full: VisualDamageManager.cpp/.h, VisualDamage.cpp/.h, GameEvents.h, CPEnvSim.cpp, the SEnvMgr.cpp network/messages part (lines 1990-2260), the weather/animate part (2590-2720), UpdateWaves, and the sky-table search. Partly (grep for buffers, allocation, indices and division, then reading the hits): the rest of SEnvMgr.cpp (astronomy), Clouds.cpp, Rain.cpp, ShipWake.cpp (constructor/destructor/first-frame setup read), GeneratorControl.cpp/.h. Only skimmed through the same grep, with nothing found: ShipWakeRender.cpp, EnvColors.cpp, Flash.cpp, Float.cpp, Sky.cpp, Sun.cpp, Moon.cpp, Fog.cpp, FogDistance.cpp, GlobalWind.cpp, DisableTransparentSorting.cpp, Placeholder1-2.cpp and the small headers. These were not read line by line.

**Part 2 - Coverage**

Read in full (all functions):
- BezierWaypoint: BezierWaypoint.cpp, BezierWaypoint.h, Placeholder.cpp
- anim: Anim.cpp, anim.h, ExtAnim.cpp, ExtAnim.h, Placeholder.cpp
- property: property.cpp, property.h (inline LoadValue/StoreValue/GetAddr parts), Placeholder.cpp
- EffectManagers: EffectManagers.h, EffectLauncher.cpp, InteriorEffectsManager.cpp, InteriorActions.cpp,
  InteriorSMProxy.cpp, LightEffect.cpp, TextureChanger.cpp, Timers.cpp, StdAfx.cpp, StdAfx.h
- Particles: ParticleGenerator.cpp, ParticleGenerator.h, FastParticleGenerator.cpp, FastParticleGenerator.h,
  Placeholder.cpp (the property-tree constructors were skimmed, not checked line by line)
- SH3Controllers .cpp (all 46): AimCannon, BirdCtrl, Blend, BumpMap, Caustics, CityLights, ClipPlane,
  ConfigureBumpMap, Dial, EffectChoices, EnvData, EnvMap, FadeObject, Flag, FloatingObject, Focusable3DObj,
  Fog, FollowParent, GenControl, InteriorLight, Label, Lod, LookAt, MeshAnimation, MipMapBias, MoveCannon,
  RadarView, RayTracedHalo, SM_WatchMan, SearchLightEffect, SelfColor, SensorData, ShellCounter,
  ShellManager, ShiftTexture, SpecularMask, UnderWaterObj, UnitMark, VisibleUnderWater, WatchMan,
  WaterInteraction, WaterReflection
- SH3Controllers headers read for their inline bodies/layouts: SH3CtlCommon.h, RadarView.h, WatchMan.h,
  SelfColor.h, Lod.h, UnitMark.h, GenControl.h, ShellManager.h, Label.h, BirdCtrl.h (members), FollowParent.h
  (dtor), Blend.h, LookAt.h, FloatingObject.h, InteriorLight.h, DialCore.h, Fog.h, Caustics.h, Flag.h.
  Not read line by line: the remaining SH3Controllers headers (AimCannon.h, BumpMap.h, CityLights.h,
  ClipPlane.h, ConfigureBumpMap.h, Dial.h, EffectChoices.h, EnvData.h, EnvMap.h, Environment.h, FadeObject.h,
  Focusable3DObj.h, MeshAnimation.h, MipMapBias.h, MoveCannon.h, RayTracedHalo.h, SearchLightEffect.h,
  ShellCounter.h, ShiftTexture.h, SpecularMask.h, UnderWaterObj.h, VisibleUnderWater.h, WaterInteraction.h,
  WaterReflection.h) - only declarations/inline trivial members expected, grep-checked for in-class bodies.
- Cross-checked in Kernel: the Action/RCL iteration (Runtime.cpp:328, Object.cpp:615-667, Kernel.cpp:678),
  RemoveChild/ChangeParent/AddChild (Object.cpp:670-737), FindByID/FindByName finders, the LowRender
  BeforeRender/AfterRender calls (OTLENG_dx.CPP:1477-1485).


### Menu / camera / commands / movies

**Coverage**

All .cpp and .h files of the seven modules were reviewed. Most were read in full; the others were read with a pattern search (sprintf, strcpy, arrays, new/delete, divides, loops) plus every function those hits led to:

- menubase: menubase.h, menuruntime.h, menucontrols.h, _pending_engine_decls.h, menubase.cpp (full), menumanagers.cpp (full), menucontrols.cpp (full except the blank padding blocks).
- Menu: Menu.cpp, MenuCtlFactory.cpp, SaveMsgs.cpp, RadioReports.cpp, PageLoading.cpp, SoundSM.cpp, UnitPicker.cpp, ListModelCtl.cpp (+ListModelCtl.h/_ext.h fields), GunSight.cpp, GunSightNames.cpp, MapQuad.cpp, TerrainPal.cpp, PeriscopePage.cpp, PeriscopeView.cpp, Gui/Dials.cpp, Gui/Dials.h (all full); MapTools.cpp (full); MapGrid.cpp (entry points, label and grid-name code, AppendSub dispatchers, bitmap output; the dozens of table-driven AppendSub_* and DrawPart_* bodies only skimmed); NavMap.cpp (config, materials, view lifetime, labels, location layer, DrawSymbol/DrawContacts icon indexing, Center; the drawing math of DrawAttackView/DrawTorpedoes only skimmed). Headers Periscope.h, MapTools.h, SaveDate.h, MenuStub.h, ListModelCtl.h, Gui/GuiDials.h: only the fields used above.
- sh3commands: SH3Commands.cpp/.h, Commands.h (count), CommandList.h (macros), InOutCmd/*.cpp in full (InOutCmd, KeyCmd, MenuCmd, SubCmd, MisCmd, VoiceCmd, SoundCmd, CameraCmd, AI_SM_Actions); the *_decls.h headers only where members were needed.
- camera: CameraManager.cpp/.h, GameCameras.cpp/.h (full); CameraBehavior/*.cpp: HideObj, FollowPath, FollowPathMonitor, Optical, Spherical and ShocksCollision init/registration read; AxisRotation, AxisRender, CameraEffects, CameraParams, CameraPositioner, CommandForward, EditObjPos, ElasticPendulum, FreeMove, ReportCamera, RestrictedRotation, SubFolow, CPCamera, FollowPathMsgMonitor only pattern-searched (divides, normalisations, arrays, string copies) without a line-by-line read. Nothing new found there beyond FollowPath's division by a zero tangent length (NaN camera, not reported separately).
- EventCamera: EventCamera.cpp, EvLaunch.cpp, EventCamera.h (fields) in full.
- Intro: Windowless.cpp, vmrutil.h, windowless.h, Intro.cpp/.h in full.
- movietex: movietex.cpp, movietex.h in full; bink.h not reviewed (declarations only).

Outside the assignment but used to judge triggers: SH3/Pages/PageCaptainLog.cpp (UI-09), PageCareerMain.cpp, Game.cpp edit-box creation, game/gameinfo.cpp CMsgList, Kernel Runtime.cpp (sAutoList::Link/Remove), TEXMGR_dx.CPP AddTexture, Mission/MisContacts.cpp (size class).


### Kernel / FileManager / Utils / sound / our patches

**Coverage**

Every file of the assignment was read, the small ones whole and the large ones function by function:

- Kernel: ActionOrder.cpp, EngOperators.h, Kernel.cpp, Kernel.h (layouts as needed), KernelImpl*.h, Lights.cpp (slot handling), Load.cpp, Math.cpp (ComputeMeshNormals and EngFree; other math only skimmed), MultiSample.cpp/.h, MultiSampleCalc.h, Object.cpp, OTLENG_dx.CPP (Init3DEngine, Close3DEngine, ResetDevice, PresentFrame, SetRenderTarget, CreateDrawList, queries, point sprites; the state-setting helpers only skimmed), Runtime.cpp, TEXMGR_dx.CPP (ctor, Load, Release, Update, AddTexture, UploadSurface, GrabScreen), tga.cpp (covered by K5, skimmed), tga.h, UserInput.cpp, cServer/cServer.cpp/.h.
- DrawLib: all files (DrawingObjects.cpp in full; DrawingBase and DrawingLayer skimmed).
- FileManager: all 14 files (IniFile.cpp, CfgCrypt.cpp, UserPath.cpp, StdFile.cpp, BigFile.cpp, Archive.cpp, LocalProto.cpp, FolderManager.cpp, fmutil.cpp, FileManager.cpp, CPFileManager.cpp, IniFileData.h, FileManager.h for layouts, Placeholder.cpp).
- Utils: all files. Geometry.cpp was read for buffers and divisions, not for numeric precision.
- Sound: Playlist.cpp, Sound.cpp, SoundFile.cpp (cache, Ogg, wave), SoundList.cpp, SSource.cpp (skimmed), SoundMgr/SMicrophone/SdPlaylist/Mp3Stream (grepped for buffers and locks). mpglib was not re-reviewed (P11 covered it).
- SH3Sound: SdMusic.cpp, SdSpeechCtl.cpp, CPSound.cpp read in full; SHSound, SdAmbient, SonarCtl, SdSubCtl, SdShipCtl, SdDetect, SdAirplane, SdMenu, SdProxyStop, SdSplashWave, SdAlgo grepped for string, index and alloc patterns only (no findings).
- LipsSync: all files.
- CommunityPatches: all 35 files read in full.
- Modernization: all 4 files read in full.

Not covered in depth: the numeric parts of Math.cpp and Utils/Geometry.cpp, OTLENG_dx.CPP's render-state and material setup code (about 1500 lines, skimmed), Kernel tga.cpp beyond K5, and the SH3Sound files listed as grepped only.


### gap pass: sh3.exe partly read pages

**Coverage**

- Page20mmGun.cpp: read in full (with Menu/GunSight.cpp Select/Init/Draw for the trace). No finding.
- Page37mmGun.cpp: read in full. No finding.
- PageAttackPeriscope.cpp: read in full (constructor only; behaviour is in Menu/PeriscopePage.cpp, not in scope).
- PageBinocular.cpp: read in full (GA-15; g_pHighlighted is already covered by the existing g_pHighlighted entry).
- PageExterior.cpp: read in full. No finding beyond pattern notes.
- PageEffects.cpp (+ PageEffects.h inline StartFade/dtor): read in full. No finding (scene.cpp resets m_900 each frame, so the post effect does not stick).
- PageEventCamera.cpp (+ .h): read in full, all functions, with EventCamera/EventCamera.cpp Message for the -0x5e/-0x5f/-0x62 contracts (GA-15).
- GroupComStatus.cpp (+ .h): read in full (GA-15). Ask() returns 0 for yes (PageMessage.h:19), so the cancel logic is right.
- PageComMain.cpp ATL template part (lines 1-175, 405-449): read; the CAtlArray specializations were compared with E:\tools\vs2003\atlmfc\include\atlcoll.h (identical bodies); the rest is ATL 7.1 library code listed by address only. No finding.
- MenuUtils.cpp drawing helpers (DrawLine .. DrawArrow, CThickLine, DrawDial, DrawRotatedSprite, DrawLabel/DrawValue/DrawClock, GetCompassName, FormatPosition, FormatDate/DateTime) and MenuUtils.h: read in full (GA-14; DrawValue/DrawClock buffers are SH3A-37). The loop steps of DrawCircle/DrawArc are constants at every caller, so there is no zero-step hang.
- PageTorpedo.cpp lines 600-1814: read in full (GA-02 .. GA-07, GA-15, GA-16). PageTorpedo.h read in full (inline CTorpStream / CTorpedoNet bodies: bounded stream helpers, no finding).
- PageLayout.cpp lines 540-1367: read in full, including Message 0x47dd10, OpenCrewMenu, CloseCrewMenu, OnLayoutButton/OPEN_BUTTON_MENU, UpdateClock, the Update47* functions (GA-01, GA-09, GA-15). The m_118..m_140 [8] buffers hold "%d" of a value below 2^23, or clock hours/minutes, so they fit.
- PageTDC.cpp: all functions except UpdateTubes, LoadSalvos, ResetAlpha read in full (constructor, SaveScrollOrigin, Refresh, Draw, OnTubeButton, OnOpen, UpdateMode, OnTubeCheck, Action, Message) (GA-15; the constructor's m_salvo[8][0] write lands in the class padding, as the header notes).
- PageInterior.cpp: all functions except SetupScreen and UpdateGunInfo read in full (GA-15, GA-17). SetupScreen was read only for the GA-17 trace.
- PageRecognitionManual.cpp lines 440-826: read in full (LastUnit, NextUnit, PrevUnit, dtor, Draw, StepClass, ShowContact, Message) (GA-08, GA-15).
- PageNetSync.cpp: Refresh, DrawLines, Draw, Clear, constructor/destructor, SaveScrollOrigin, ResetAlpha, AddText, IsOutOfRangeA/B, Message, CPNSTextMessage::Serialize, the inline stream helpers read in full (GA-10, GA-11, GA-15). PageNetSync_ext.h read in full (views only).
- PageNetGameSettings.cpp: read in full, all functions (GA-12, GA-13, GA-15, ADDENDUM SH3A-03).
- PagesF_ext.h, PagesI_ext.h, PagesL_ext.h: inline bodies read (CameraManager, GunTargeting, CareerI/CareerFiles, SimI, FindGameObjectI/L, ListItem, CListBoxH::ItemAt/SelText, ReadMissionDate). ListItem/ItemAt do not bound the index, but every caller passes m_sel, which Clear/SetSelection keep in range. No finding.
- Not covered: nothing in the assignment was left out. Outside it, I read only what the traces needed (GunSight.cpp, SubTorpedoSys.cpp vf26/vf30/vf31, IDManager.cpp ReleaseID, MenuListBox Clear/AddItem/Grow, NavMap Create/DestroyMapViews, SubCmd::ManGun) and did not audit it.


### gap pass: sh3.exe grep-only pages

**Coverage-gap pass GB: sh3.exe pages (navigation map, UZO, settings, GUI pages, network pages, help, radio)**

All paths relative to `E:\SH3\src\silenthunter_root\silenthunter3\src\`. All findings are in byte-identical / FUNC-EQ
code, so "original" unless stated. Checked against BUG_AUDIT.md (no duplicate of an existing entry; extensions are in
the Addenda section).

**Coverage**

All files under SH3/Pages/ unless noted. Every function body was read line by line; the STL / template instances
listed only as `// FUNCTION:` comments (std::vector, std::sort, TListModel members) have no source in these files and
were read in their template (ListModel.h, read in full).

- PageNavigationMap.cpp: read in full.
- PageUZO.cpp: read in full.
- PageSettingsMenu.cpp (+ PageSettingsMenu.h): read in full.
- PageGuiEventCamera.cpp: read in full (no finding: the letterbox math is safe).
- PageGuiReplay.cpp: read in full (no finding).
- PageNetClassament.cpp/.h: read in full.
- PageNetFinal.cpp/.h: read in full.
- PageNetLobby.cpp/.h: read in full.
- PageNetLogin.cpp/.h: read in full (no own finding besides GB-15).
- PageNetMain.cpp/.h: read in full.
- PageNetMissionSettings.cpp/.h: read in full (only the SH3A-03 addendum; the date clamp, list binders on long fields and the 1-based/0-based conversions are consistent).
- PageNetResults.cpp/.h: read in full.
- PageNetSessionSettings.cpp/.h: read in full (no own finding besides GB-15; the max-players value is re-checked in StartNetGame).
- PageNetSession.cpp (+ PageNetSession.h): everything except HandleMessage 0x4830a0 (read only for context); Message 0x483910 read in full.
- PageNetSession_pch.cpp (+ PageNetSession_pch.h), PageNetSync_pch.cpp, PageShell_pch.cpp, PageTDC_pch.cpp, PageTransfer_pch.cpp, PageFore_pch.cpp: read in full; they hold only includes and FITTED emission-order macros, no code and no finding.
- PageHelp.cpp: read in full (ReadSection's buffer bounds and the tab expansion are correct).
- PageRadioMessages.cpp: lines 130-230 (Message from the FOCUS case, ResetAlpha, Action, Draw, Log) read in full; the earlier part was re-read for context.
- PageSettings.cpp: constructor, SaveScrollOrigin, Refresh read in full (Message/Action/ResetAlpha were covered before; read for context only).
- PageIngameOptions.cpp: constructor, SaveScrollOrigin, Action, Refresh read in full; Message/ResetAlpha read for context only (their unchecked uses are listed in GB-14/GB-15 for completeness).

Supporting code read to trace findings (not part of the assignment): ListModel.h, Menu/ListModelCtl.cpp (CListModelCtl::Action), NetSettings.h, NetStream.h (ReadString/WriteString), PagesH_ext.h, PagesM_ext.h, Game.cpp CNetSettings::Serialize, Multiplayer/PageNetSession.cpp (FindPlayer, ClearPlayers, CopyPlayers, PollConnecting, PollGame, Request2), Multiplayer/Replay.cpp (CPageRecord Format/Parse), Multiplayer/Pages.h (IPage slots, SPagePlayer, CPageRecord), Menu/NavMap.cpp GetMapView, Utils/GameplaySettings.cpp LoadDefaultSettings, MessageNet/IDManager.cpp RegisterObject, Menubase MenuText::SetText / RemapText / MenuEditBox.


### gap pass: EnvSim / controller headers / particles

**Coverage-gap pass GC: EnvSim (rest), SH3Controllers headers, Particles property trees**

Source root: E:\SH3\src\silenthunter_root\silenthunter3\src\. Original-binary checks were done read-only with
capstone on E:\SH3\vanilla\steam\*.act (a script in the scratchpad that only reads the files).

**Coverage**

EnvSim:
- SEnvMgr.cpp: read in full except the excluded 1990-2260 and 2590-2720. That covers the date helpers, DeltaT, the moon series (checked as expressions, not term by term against Meeus), InitStarBrightness, DrawStars, zones, JulianDay, Sun/MoonEquatorial, Nutation, HorizontalCoords, StarPositions, Sun/MoonHorizontal, SplitDate, ColorToRGB, FindSky*, the SEnvMgr ctor/dtor, GetFogRange, Set/GetWeather, UpdateTime, UpdateSun, UpdateMoonPhase, UpdateSky, UpdateWaves, FillWeatherMsg, RandomWeather, SetTime, ConfigObject, InstantSave, the EnvSimClass property tree, EnvSim ctor/IsKindOf, UpdateMoon, EnvSim::BeforeRender, Init (2260-2446 plus its first lines), RandomRange, Animate 2467-2590 and 2720-2750, EnvSim::Action, and the binding list. I also read 2594-2715 for context only (the addendum above).
- Clouds.cpp/.h, Rain.cpp/.h, ShipWake.cpp/.h (all functions, including Action after the first frame and Message), GeneratorControl.cpp/.h, ShipWakeRender.cpp/.h, EnvColors.cpp/.h, Flash.cpp/.h, Float.cpp/.h, Sky.cpp/.h, Sun.cpp/.h, Moon.cpp/.h, Fog.cpp/.h, FogDistance.cpp/.h, GlobalWind.cpp/.h, DisableTransparentSorting.cpp/.h, Placeholder1.cpp, Placeholder2.cpp (FITTED phantoms, unreferenced, nothing to report): read in full.
- Small headers: EnvSim.h, SEnvMgrNet.h, SEnvMgr.h read in full; RangeFog.h read for its copy constructor only.
- Notes without an entry: ShipWake's m_bRemove path (ShipWake.cpp:596-597, it deletes its own object from inside Action) is dead because nothing sets m_bRemove. The wave-grid index in Float::GetHeight / ShipWake can reach 64 only for |u| < 3e-8 (negligible). Clouds' transition speed scales with the wind speed by design.

SH3Controllers headers: AimCannon.h, BumpMap.h, CityLights.h, ClipPlane.h, ConfigureBumpMap.h, Dial.h, EffectChoices.h, EnvData.h, EnvMap.h, Environment.h, FadeObject.h, Focusable3DObj.h, MeshAnimation.h, MipMapBias.h, MoveCannon.h, RayTracedHalo.h, SearchLightEffect.h, ShellCounter.h, ShiftTexture.h, SpecularMask.h, UnderWaterObj.h, VisibleUnderWater.h, WaterInteraction.h, WaterReflection.h: all read in full (inline constructors, copy constructors, destructors, Message/Choose bodies, layouts). New findings GC-03 and GC-13. The others were covered by existing COL entries (EffectChoices/WaterInteraction raw object pointers: COL entry at line 5453; ShellCounter; Dial COL-99) or are clean. RayTracedHalo.cpp was read to settle GC-03; CityLights.cpp and Dial.cpp were grepped to settle the m_fScale and g_pDialValues paths (no finding).

Particles: Placeholder.cpp is an empty TU (comment only). The property-tree constructors (ParticleGeneratorClass, ParticleGenerator.cpp:71-219; FastParticleGeneratorClass, FastParticleGenerator.cpp:333-409) were read line by line. Every offset and size was checked against ParticleGenerator.h / FastParticleGenerator.h (OverLife 6 x 8 / 5 x 8, Color 6 x 8 / 5 x 12, the 12- and 8-byte structs, Name 16 bytes, all inside their structs): no mismatch. The only issue is the unterminated 16-byte Name, already in COL entry at line 5184. Both constructors are MATCH in P4, so a reconstruction error is ruled out.


### gap pass: camera behaviours / map drawing / GameService

**Coverage**

- Springs.cpp/.h read in full in the merge (GD-24, GD-25); Placeholder1/2.cpp are dead-caller placeholders (no logic).


camera/CameraBehavior (read in full, every function):
- AxisRotation.cpp/.h, AxisRender.cpp/.h, CameraEffects.cpp/.h, CameraParams.cpp/.h, CameraPositioner.cpp/.h, CommandForward.cpp/.h, EditObjPos.cpp/.h, ElasticPendulum.cpp/.h, FreeMove.cpp/.h, ReportCamera.cpp/.h, RestrictedRotation.cpp/.h, SubFolow.cpp/.h, CPCamera.cpp, FollowPathMsgMonitor.cpp/.h, CBCommon.h.
- HideObj.cpp/.h, FollowPath.cpp/.h, FollowPathMonitor.cpp/.h, Optical.cpp/.h, Spherical.cpp/.h, ShocksCollision.cpp/.h: read in full, not only init/registration.
- Not in my assignment and not read: Springs.cpp/.h, Placeholder1/2.cpp.

Menu:
- MapGrid.cpp: every AppendSub_* body, DrawPart_*, DrawSubGrid, DrawRow*, DrawLabels_*, DrawSquareLabels and GetName read. The table bounds were checked by a read-only script over the band and sub tables (scratchpad audit\gd_grid.py). Draw/DrawGrid/DrawNames were already covered by the first pass.
- NavMap.cpp: the drawing math read in full: Track, Zoom*, MapToScreen/ScreenToMap, Action, DrawSymbol, DrawVector, DrawMarker, DrawScale, DrawGrid, DrawTorpedoes, CAttackMapView::Action/Recenter/Project/DrawAttackView/Draw, CNavMapView::Action/OnCommand/GetRange/Draw/DrawUnits, DrawCoarseGrid, GetSensor, GetContactLabels, SetCursor, AddBitmap, AddMask, DrawRuler, DrawShape, DrawTerrain, DrawSensorArcs, CreateMapViews. Not re-read: UpdateLayers and Center (first pass).
- movietex/bink.h: read in full. I also read the movietex.cpp Bink paths that use it (GD-21).

Multiplayer/GameService/Source (read in full): GSNames.cpp, GameLobbyRemote.cpp/.h, GSService.cpp/.h, GSLobbyInfo.cpp/.h, GSLobbySettings.cpp, GSTimer.cpp, GSTask.h, GSLobby.h, GameLobbyLan.h, GameService.h, GSItem.h, GSLobbyMsgs.cpp. Also GSConnect.cpp's Poll, for the remote lobby's connect loop.
- Which of these the LAN game reaches: the LAN path (Multiplayer/Lobby.cpp CLobby::Init without an address) uses GameLobbyLan on CGSLobby (GSLobby.h), CGSLobbySettings (type 1), and CGSHiResTimer (GSTimer.cpp; also in GameClient/GameServer). The LAN server's logs use GSNames.cpp. GameLobbyRemote.cpp, GSLobbyMsgs.cpp, GSLobbyInfo.cpp, CGSService (GSService.cpp, base of CGSLinkService/CGSConnectService) and GSTask.h are reached only through the ubi.com lobby (CLobby::Init with an address), which cannot connect with our GameServiceSDK stub. GD-22 and GD-23 are therefore not reachable today.


### gap pass: Kernel render states / math / sound

**Coverage**

- Kernel/OTLENG_dx.CPP: read in full except the functions assigned as already read (Init3DEngine 376-487, Close3DEngine, ResetDevice 580-631, PresentFrame 658-688, sCamera::SetRenderTarget (re-read only to check ReleaseRenderTarget), sGeometry::CreateDrawList 2433-2620, occlusion queries 2891-2939, point-sprite draw lists 2941-3062). Read: globals and tables (1-375), GetEngineCaps, SetViewport, GetViewport, SetSwapInterval/Target/Source, SetStageState, DrawBatch, Begin/FlushPrimitives, ActivateMaterial, every sCamera render-state setter, SetPointSpriteStates, EnableTexGen, LoadModelViewMatrix, LowRender, DrawFace, RenderStripList, SetActive, SetZRange, ClearViewport x2, ProjectToViewport, SetFog, EnableRangeFog, EnableSpecular, BeginDB, Begin/EndDrawPrimitive, the depth/blend/stencil/alpha/fill setters, SetLineStyle, SetDepthBufferBias, DrawBitmap, DrawPrimitive, Begin/EndLines, MoveTo/LineTo 2D/3D, ReleaseRenderTarget, AddFace, OptimizeIndices, DeleteDrawList, UpdateDrawList, SetDrawListRange, sVertexProgram (Load/Unload/Enable/Disable/LoadVParameters), sPixelShader (Load/Unload/LoadVParameters), sMaterial::SetBumpEnvParams/SetMaxMipMapLevel/MapTexCoord, InitRenderStates.
- Kernel/Math.cpp: read in full except ComputeMeshNormals and EngFree (assigned as read).
- Kernel/tga.cpp: read in full (std_read, rle_read, gliReadTGA).
- Utils/Geometry.cpp: read in full.
- DrawLib/DrawingBase.cpp and DrawingLayer.cpp: read in full (with DrawingBase.h; the start of DrawingObjects.cpp for ~CDrawingLayer).
- Sound/SSource.cpp, SoundMgr.cpp, SMicrophone.cpp, SdPlaylist.cpp, Mp3Stream.cpp: read in full. Sound.cpp was consulted only for CSSource's ctor and SoundSystemInit.
- SH3Sound/SHSound.cpp, SdAmbient.cpp, SonarCtl.cpp (+ .h), SdSubCtl.cpp, SdShipCtl.cpp (+ .h), SdDetect.cpp (+ .h), SdAirplane.cpp (+ .h), SdMenu.cpp, SdProxyStop.cpp (+ .h), SdSplashWave.cpp, SdAlgo.cpp, SdCommon.h: read in full.
- SH3Sim/KGun.cpp lines 1-59: read. Nothing beyond SimDupBlock's unchecked EngAlloc (OOM only, not listed as a finding). The FITTED view types m_fDC/m_fE0 (float, used as int) and m_nE8 (int, holds a float) have the right sizes, so no layout defect.


