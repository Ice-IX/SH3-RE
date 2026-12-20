# Gameplay-changing fixes: what each bug does today and what its fix changes

Status: review of 2026-11-26 (read-only); implemented 2026-11-27 (see below). Source of the list: the category B entries of [BUG_AUDIT.md](BUG_AUDIT.md) (bugs whose fix a player could notice). Every entry was re-checked in the source and, where it decides the outcome, against the stock Steam 1.4b data. No GWX data was available, so GWX statements are inferred from the code. Nothing was tested in game; entries marked "unsettled" need an in-game check.

This is the reference for the `[Stability]` switches of `communitypatches.ini` (and the three `[Stiebler]` fix options): one entry per fix that a player can notice.

**How to read an entry.** "Where it shows" names the screen or situation and whether the stock game, GWX or only mods are affected. "Today (bugged)" is what the original game 1.4b does, and what you get with the switch at 0. "With the fix" is what you get with the switch at 1. "Side effects / risks" ends with what the fix means for **saves** (career files and in-mission saves) and for **multiplayer**. "Switch" gives the key name and the default in the code and in the shipped ini; the defaults are the user's decisions: 1 where the fix is uncontroversial, 0 where it changes balance, long-accepted behaviour or what a save contains, or where the effect was not checked in the game. "Developer notes" holds the code details and is not needed to use the switch. `[Stability] Enabled=0` turns every fix of this document off, whatever its own switch says.

**Second and third audits (2026-11-27).** The second audit (docs/stability/audit2/) re-checked the fixes and changed a few of them; the entries concerned are updated and the changes are listed by audit id [at the end](#after-the-second-audits-fix-round-2026-11-27). The third audit (docs/stability/audit3/) compared the whole source with the original game again and found 41 more bugs of the original game that a player can notice; each has a switch and a full entry in the thematic sections below (ids `A3-...`; list: [Third audit switches](#third-audit-switches-2026-11-27)).

**Re-check against the original binaries (2026-11-30).** All 148 category B entries were re-checked against the original 1.4b binaries (after SIM-112, which turned out to be a reconstruction error): 144 confirmed, GD-20's switch-off path differs only in the garbage values it reads, MIS-70 and GE-16 stay unsettled, and SIM-15's description of 1.4b was corrected (the searchlight beam test is reversed). Wording corrected in KRN-70, COL-86, SH3A-47, SH3A-25, SH3B-32, GA-04, A3-G1-08, SIM-101, SIM-221, GE-08, COL-85, COL-60 and SH3A-41/42/52 (and the MIS-21 source comment); no code changed. Category A (STABILITY_FIXES.md) was not re-checked.

**Implemented 2026-11-27** (category B round, agents B1-B6): every switch of the summary table is in the code
(`STAB_SWITCH(Name, default)`, Stability/Stability.h) and in `dist/communitypatches.ini`. The **Default column is the
user's decision** and is what the code and the ini use; each entry's "Switch" bullet repeats it. Notes from the implementation are in
[Implementation notes](#implementation-notes-2026-11-27) below. Nothing was tested in the game yet
([PLAYTEST.md](PLAYTEST.md) section 4).

| Result | Count |
|---|---|
| Visible bug, fix with a switch (confirmed, milder, worse, or unsettled) | 89 |
| Kept as is (not a bug, or probably intended) | 11 |
| Not visible to players: moved to category A (fixed without a switch) | 37 |
| **Total reviewed** (with the 3 moved back to B, counted below) | **140** |
| Added later: moved from A by the cause review, plus KRN-70 (device reset); COL-95, COL-86 and KRN-30 moved back by the fix rounds | 12 |
| Added by the third audit: bugs of the original game, each with a switch (ids A3-...) | 41 |

SIM-06 (the AI gives up a ship after a solid hit) was withdrawn before this review as probably intended.

## Summary of the visible fixes

| ID | Title | Verdict | Switch | Default |
|---|---|---|---|---|
| [SH3A-08](#sh3a-08) | Career summary shows a wrong (usually empty) list of ships sunk by class | confirmed | `[Stability] FixCareerSummaryShips` | 1 |
| [SH3A-09](#sh3a-09) | Career summary can miss the flotilla you just joined (from the 15th patrol on) | milder than the entry | `[Stability] FixCareerFlotillaList` | 1 |
| [SH3A-10](#sh3a-10) | Late-war career: pressing "Start patrol" quits the game to the desktop | confirmed | `[Stability] FixLateWarQuit` | 1 |
| [SH3A-11](#sh3a-11) | Career hub calendar spins forever on 29 February | confirmed | `[Stability] FixCalendarLeapDay` | 1 |
| [SH3A-19](#sh3a-19) | Mods: wrong patrol start position when the home base is missing from the flotilla's base list | milder than the entry | `[Stability] FixDepartureBaseLookup` | 1 |
| [SH3A-20](#sh3a-20) | Mods: boat equipment and guns become random when Basic.cfg has no equipment table for the boat or year | confirmed | none since cleanup C9b: always on (was `FixMissingAmmoTable`) | - |
| [SH3A-21](#sh3a-21) | Mods: wrong radar (or none that works) fitted when the radar's entry does not list the boat type | confirmed | `[Stability] FixRadarModelLookup` | 1 |
| [SH3A-22](#sh3a-22) | Mods: a new career starts with the date, renown or boat of another starting entry than the one shown | confirmed | `[Stability] FixCareerStartEntry` | 1 |
| [SH3A-25](#sh3a-25) | Seamen and petty officers rarely show the "can be promoted" mark | milder than the entry | `[Stability] FixPromotionMarks` | 1 |
| [SH3A-33](#sh3a-33) | Menu mods: a progress bar defined in a page's own file ignores its direction ("Dir") setting | confirmed | `[Stability] FixMenuBarDir` | 1 |
| [SH3A-34](#sh3a-34) | Late war: an upgrade whose refit days are refused ("The war ended!") still counts those days and can skip the port stay | confirmed | `[Stability] FixRefusedPortDays` | 0 |
| [SH3A-35](#sh3a-35) | Docking at another base of your own flotilla counts as a foreign port | unsettled | `[Stability] FixFlotillaBaseDocking` | 0 |
| [SH3A-39](#sh3a-39) | The first two damage control men cannot be hurt in their compartment | confirmed | `[Stability] FixDamageControlCasualties` | 0 |
| [SH3A-41](#sh3a-41) | First watch-plan button: replacing tired or hurt men is refused or allowed at random, and hurt men can be put on flak guns that are not fitted | confirmed | `[Stability] FixWatchPlanFlakCheck` | 1 |
| [SH3A-42](#sh3a-42) | Watch-plan buttons and automatic crew moves leave some hurt men in place and apply "no wounded in damage control" to the wrong positions | confirmed | `[Stability] FixSwapCrewCategory` | 1 |
| [SH3A-43](#sh3a-43) | Dismissing a crewman can make him vanish and put a stale entry at the top of the recruit list | confirmed | `[Stability] FixDismissToPool` | 1 |
| [SH3A-44](#sh3a-44) | Returning an officer to a full pool loses him | confirmed | `[Stability] FixReturnOfficerFull` | 1 |
| [SH3A-48](#sh3a-48) | Barracks display glitches: wrong portraits, course marks and equipment pictures, a missing message, the wrong name hidden while dragging a recruit | confirmed | `[Stability] FixBarracksDisplay` | 1 |
| [SH3A-52](#sh3a-52) | At high time compression, wounded men are moved to the bunks only by chance | confirmed | `[Stability] FixWoundedToBunks` | 1 |
| [SH3A-53](#sh3a-53) | Dragging an officer to a new post checks the wrong compartment for "Compartment destroyed!" | confirmed | `[Stability] FixOfficerDropCompartment` | 1 |
| [SH3A-54](#sh3a-54) | The extra hit points that medals give are lost before the patrol starts | confirmed | `[Stability] FixMedalHitPoints` | 1 |
| [SH3A-55](#sh3a-55) | Hiring crew is free once renown is zero or negative | confirmed | `[Stability] FixFreeHiring` | 1 |
| [SH3A-56](#sh3a-56) | A petty officer promoted to officer keeps his old station tag and his "can be promoted" mark | milder than the entry | `[Stability] FixPromotedOfficerPost` | 1 |
| [SH3A-57](#sh3a-57) | Men stay highlighted for a medal they already hold | confirmed | `[Stability] FixMedalHighlight` | 1 |
| [SH3A-59](#sh3a-59) | Repairing the second of two identical items is shown and logged as the first one | milder than the entry | `[Stability] FixDuplicateItemRepair` | 1 |
| [GB-12](#gb-12) | Multiplayer clients see an empty "Mission:" line for a host's generated mission | confirmed | `[Stability] FixNetMissionLine` | 1 |
| [SH3B-03](#sh3b-03) | Replays saved during a career cannot be played | confirmed | `[Stability] CareerReplayPlayback` | 0 |
| [SH3B-10](#sh3b-10) | Deleting a save: the warning "all later saves will be deleted" is shown even when there are none | milder than the entry | `[Stability] DeleteWarningText` | 1 |
| [SH3B-27](#sh3b-27) | Conning-tower tab highlights the wrong tower at career start | confirmed | `[Stability] TowerListHighlight` | 1 |
| [SH3B-28](#sh3b-28) | Loading a career again before its first patrol gives a bought conning tower the wrong guns | confirmed | `[Stability] TowerDefaultGuns` | 1 |
| [SH3B-29](#sh3b-29) | Buying a flak gun that goes on both flak mounts can push renown below zero | confirmed | `[Stability] FlakPairRenownCheck` | 1 |
| [SH3B-30](#sh3b-30) | The boat's emblem is changed even when its purchase is refused for lack of renown | confirmed | `[Stability] EmblemRenownCheck` | 1 |
| [SH3B-32](#sh3b-32) | Fitting the snorkel takes no refit time instead of the engine group's days | milder than the entry | `[Stability] SnorkelRefitTime` | 1 |
| [SH3B-33](#sh3b-33) | The boat-class info box shows the VIIC's name, data and price for VIIC/41 and VIIC/42 | confirmed | `[Stability] BoatInfoVariant` | 1 |
| [SH3B-37](#sh3b-37) | Torpedo page "extra reserves" caption disappears after viewing a Type II | milder than the entry | `[Stability] ExtraReservesCaption` | 1 |
| [GA-01](#ga-01) | The default action "Engage target!" for a spotted contact never makes the gun crew engage | confirmed | `[Stability] AutoEngageDefault` | 1 |
| [GA-02](#ga-02) | Port torpedo loadout: some drag-and-drop swaps start the patrol with other torpedoes than the screen shows | worse than the entry | `[Stability] PortTorpedoSwapRecord` | 1 |
| [GA-03](#ga-03) | At sea, dragging an aft reserve torpedo into a Type IX aft tube can load the other reserve | confirmed | `[Stability] AftReloadDragSlot` | 1 |
| [GA-04](#ga-04) | Damaged torpedo room: the tube pictures do not switch to "damaged" on Type II, VII and IX | confirmed | `[Stability] DamagedRoomTubeIcons` | 0 |
| [UI-34](#ui-34) | Mods: a ship name of 32 or more characters is garbled on the periscope | confirmed | `[Stability] PeriscopeNameLength` | 1 |
| [UI-39](#ui-39) | Single missions: the boat list preselects the wrong VIIC / IXC variant; double spaces in boat names | worse than the entry | `[Stability] MissionBoatPreselect` | 1 |
| [SIM-07](#sim-07) | Escorts fire a new star shell although one is still burning over the same spot | confirmed | `[Stability] FixStarShellFlareCheck` | 0 |
| [SIM-08](#sim-08) | Escort groups never use the "one ship stops and listens while the others attack" tactic | confirmed | `[Stability] FixAswWaitAndListen` | 0 |
| [SIM-14](#sim-14) | Icebergs jitter and bob too hard in a seaway | milder than the entry | `[Stability] FixSinglePointBuoyancy` | 1 |
| [SIM-15](#sim-15) | Searchlights light a unit almost wherever they point, and lights hardly fade with distance (kept as 1.4b) | 1.4b's beam test is reversed (corrected 2026-11-30); distance part milder than the entry | not applied: kept as 1.4b (user decision 2026-11-30) | - |
| [SIM-101](#sim-101) | Multiplayer: other players see the shells of multi-barrel guns fly the wrong way | confirmed | `[Stability] FixNetMultiBarrelShots` | 1 |
| [SIM-112](#sim-112) | Magnetic torpedoes explode or fail depending on the compass course they run on | not a bug of 1.4b (a reconstruction error, fixed without a switch 2026-11-30) | none (removed) | - |
| [SIM-113](#sim-113) | A dud torpedo sliding along a hull repeats its "dud" clang and effect many times | milder than the entry | `[Stability] FixDudEffectRepeat` | 1 |
| [SIM-208](#sim-208) | Saving during a mission loses crew reports that were still waiting to be spoken | milder than the entry | `[Stability] FixSavedCrewReports` | 1 |
| [SIM-209](#sim-209) | Submerged near an enemy: the tense "hunter" music and the time-compression limit start even when the boat is undamaged | unsettled | `[Stability] FixDangerStateTest` | 0 |
| [SIM-221](#sim-221) | Very long one-line texts are not drawn or are cut short; text in a too narrow box is not drawn | confirmed | `[Stability] FixLongOneLineText` | 1 |
| [SIM-226](#sim-226) | Navigation map (mods): zooming shows the wrong map when TerMaps.cfg lists its zoom levels smallest first | confirmed | `[Stability] FixMapZoomSort` | 1 |
| [MIS-17](#mis-17) | Multiplayer generated missions never offer the scripted campaign convoys and task forces as targets | confirmed | `[Stability] FixMpGeneratorScriptedLayer` | 1 |
| [MIS-18](#mis-18) | A mission's timed event ("after N minutes") fires at once when its time falls on the next day | confirmed | `[Stability] FixMissionTimeTrigger` | 0 |
| [MIS-21](#mis-21) | The last campaign radio message can appear twice (German version) | milder than the entry | `[Stability] FixRadioFileLastLine` | 1 |
| [MIS-28](#mis-28) | Campaign traffic: when a ship or convoy is removed, the next one in the list falls behind (and at patrol start may sit at the start of its route) | confirmed | `[Stability] FixTrafficSkipAfterRemoval` | 0 |
| [MIS-31](#mis-31) | Career radio messages that were held back arrive about 1.5 game minutes apart instead of together | confirmed | `[Stability] FixRadioQueueSkip` | 0 |
| [MIS-38](#mis-38) | Multiplayer generated missions: a convoy whose escort class enters or leaves service exactly on the mission date is never offered | confirmed | `[Stability] FixMpGeneratorServiceDates` | 1 |
| [MIS-61](#mis-61) | Gun crews on "fire at will" also shoot at friendly and neutral ships and aircraft | confirmed | `[Stability] FixGunCrewFriendlyTargets` | 1 |
| [MIS-62](#mis-62) | "Lock guns target" (Space) on an aircraft gives it to the deck gun crew, never to the flak crew | confirmed | `[Stability] FixGunLockKeepsType` | 1 |
| [MIS-63](#mis-63) | External camera "next/previous unit" also stops on units you only know from radio reports | confirmed | `[Stability] FixCameraCycleSensorOnly` | 0 |
| [MIS-70](#mis-70) | Contacts might disappear right after loading a save (suspected, not reproduced, nothing changed) | unsettled | not applied: needs an in-game repro | - |
| [MIS-72](#mis-72) | TDC dials can show nonsense while an empty or reloading tube is selected | confirmed | `[Stability] FixTdcEmptyTubeSpeed` | 1 |
| [MIS-73](#mis-73) | The automatic time-compression drop for shallow water ahead looks in the wrong direction on many courses | confirmed | `[Stability] FixShallowWaterLookAhead` | 1 |
| [COL-13](#col-13) | Crew and interior do not react when the boat collides or runs aground | confirmed | `[Stability] FixCollisionCrewReaction` | 0 |
| [COL-14](#col-14) | The control-room pipe leak that should spray while the boat is flooding never appears | confirmed | `[Stability] FixAnyCompartmentFlooding` | 1 |
| [COL-23](#col-23) | Guns and masts may vanish from the halves when a ship breaks in two (suspected, not confirmed) | unsettled | `[Stability] FixZoneLinkRelink` | 0 |
| [COL-29](#col-29) | Stiebler's foggy storms: storms in rain fog are cut short because the 72-hour window is measured wrongly | worse than the entry | `[Stiebler] FixFoggyStormsMonthWrap` 1, `[Stiebler] FixFoggyStormsRainTime` 0 | 1 / 0 |
| [COL-60](#col-60) | Radio room: the radar and sonar sets can be shown or hidden wrongly after several missions in one session (not confirmed) | unsettled | `[Stability] FixSensorStationCount` | 1 |
| [COL-83](#col-83) | Mods: a crew member can freeze when one of his animations matches no part of his model | milder than the entry | `[Stability] FixAnimationEndDetection` | 1 |
| [COL-85](#col-85) | Conning tower lookouts can turn their heads extremely slowly after a boat is loaded (not confirmed) | unsettled | `[Stability] FixLookoutSweepSpeed` | 1 |
| [COL-89](#col-89) | The marker shown over your submerged boat in the external view floats in the air after rough weather | confirmed | `[Stability] FixSubMarkerHeight` | 0 |
| [COL-91](#col-91) | Control room: the changed look of some items (a "broken" or "lit" texture) can stay on instead of following its damage effect (not confirmed) | unsettled | `[Stability] FixInteriorTextureEffects` | 0 |
| [COL-93](#col-93) | Mods: interior indicator lamps can go dead after an interior part is rebuilt during a mission | milder than the entry | `[Stability] FixIndicatorLamps` | 1 |
| [GC-02](#gc-02) | Smoke and fire never drift with the wind | confirmed | `[Stability] FixGlobalWindOnEffects` | 1 |
| [GC-04](#gc-04) | Bow spray and wake reach full strength at too low a speed | confirmed | `[Stability] FixSpraySpeedRamp` | 1 |
| [GC-06](#gc-06) | The sun is slightly too low in summer and too high in winter | confirmed | `[Stability] FixSunDeclination` | 1 |
| [GC-16](#gc-16) | After loading a save, the sky (moon, stars, the sun's seasonal height) is that of the day the mission or patrol began | confirmed in the original binaries; not yet tried in the game | `[Stability] FixEnvDateAfterLoad` | 1 |
| [MP-25](#mp-25) | In fog at night, far targets can be easier to detect than near ones (H.sie night vision with a low factor) | milder than the entry | `[Stability] FixSensorDivisions` | 1 |
| [MP-26](#mp-26) | Mods: a sensor arc written across north (for example 340 to 20 degrees) makes the sensor blind in that sector | milder than the entry | `[Stability] FixSensorArcWrap` | 1 |
| [KRN-61](#krn-61) | Stiebler's smoke / torpedo speech lines fail for voice numbers 10 and above | milder than the entry | `[Stiebler] FixSpeechVoicePrefix` | 1 |
| [INI-PARSER](#ini-parser) | Data-file values padded with spaces or tabs are misread (GWX's crew-efficiency sensors, Zones.cfg critical zones, names not found) | confirmed (added 2026-11-29) | `[Stability] IniParserFix` | 1 |
| [CAREER-STATUS](#career-status) | An ended career's history page never shows how it ended ("Deceased" / "The war ended!") | confirmed (added 2026-11-29) | `[Stability] FixCareerStatusText` | 1 |
| [BROKEN-FILES](#broken-files) | Broken files load silently: a cut crew file, a cut / garbled / missing .mis, a replay file with a cut last chunk, a save date out of range, invalid gameplay settings | confirmed (added 2026-12-16, TEST_DECISIONS item 12) | `[Stability] CheckBrokenFiles` | 1 |
| [GD-08](#gd-08) | Interior views that sway with the boat may swing too far and too slowly (rough seas) | unsettled | `[Stability] FixInteriorSwayInit` | 0 |
| [GD-12](#gd-12) | Control room view may turn around the wrong point (rare, not seen in practice) | unsettled | `[Stability] FixAxisRotationReset` | 1 |
| [GD-13](#gd-13) | Safety limit for the camera zoom steps (no visible effect in the stock game) | milder than the entry | `[Stability] ClampCameraZoom` | 1 |
| [GD-13](#gd-13) | Switching stations while the mouse is on a crew member leaves the new station's view one zoom step too wide | confirmed (the station-switch part) | `[Stability] FixCrewHoverZoom` | 1 |
| [GD-20](#gd-20) | Wrong or garbage grid-square numbers (for example "AO 12") in thin strips at the edges of the naval grid | confirmed | `[Stability] FixGridSquareNumbers` | 1 |
| [GE-07](#ge-07) | A sinking ship's propeller keeps sounding on the hydrophone | confirmed | `[Stability] FixSinkingShipHydrophone` | 1 |
| [GE-08](#ge-08) | You can be pinged by an escort without hearing it, because escorts that lost contact still count as "pinging" | confirmed | `[Stability] FixSonarPingRanking` | 1 |
| [GE-16](#ge-16) | The interior free camera can slip through a wall at a faulty spot of the room's collision shape (not confirmed for stock boats) | unsettled | `[Stability] FixDegenerateCollisionFaces` | 0 |
| [GE-17](#ge-17) | Museum and object view: the camera may circle a point beside the model | milder than the entry | `[Stability] FixOrbitCameraCentre` | 1 |
| [GE-18](#ge-18) | The free camera can dip into the corners of slanted ship parts | milder than the entry | `[Stability] FixCollisionBoxRotation` | 1 |
| [KRN-70](#krn-70) | After alt-tab or a screen saver the game can run on with a black or frozen picture | corrected (the entry's premise was wrong) | `[Stability] FixDeviceResetRetry` | 0 |
| [COL-75](#col-75) | Mods: flags of a second flag model hang frozen while the first model's flags wave | confirmed (rare) | `[Stability] FixAllFlagModels` | 1 |
| [COL-77](#col-77) | Mods: objects that react to crossing the water surface can splash or disappear without touching the water | confirmed | `[Stability] FixWaterCrossingDepth` | 1 |
| [COL-78](#col-78) | Mods: an object that is both cut off at a plane and mirrored in the water loses the cut after its first reflection | confirmed | `[Stability] FixReflectionClipRestore` | 0 |
| [COL-96](#col-96) | Mods: a gauge or moving part driven by an animation group with an empty value range does not move | confirmed | `[Stability] FixExtAnimEmptyRange` | 1 |
| [SIM-207](#sim-207) | After many crew or radio messages have queued up, some later messages never appear | should be B | `[Stability] FixMessageQueueOverflow` | 1 |
| [SH3A-31](#sh3a-31) | The media keys "Next track" and "Previous track" turn the view right or down | should be B | `[Stability] FixMediaKeyMouseLook` | 1 |
| [SH3A-47](#sh3a-47) | Barracks: scrolling a long list of officer candidates moves or hides the grade badges | should be B | `[Stability] FixPoolListBounds` | 1 |
| [K-Controllers](#k-controllers) | Mods: animations made with "step" keys do not step (the part stays where it was) | confirmed; category B (part 2 fixed in category A, part 3 not done) | `[Stability] FixKernelControllers` | 1 |
| [COL-95](#col-95) | GWX and mods: every searchlight's patch of light on the water fades like the first searchlight's | confirmed (GWX) | `[Stability] FixSearchlightFalloff` | 1 |
| [COL-86](#col-86) | Lookouts ignore a contact exactly dead ahead | confirmed | `[Stability] FixLookoutDeadAhead` | 1 |
| [KRN-30](#krn-30) | Mods: a crew-animation condition "variable between A and B" is only true at or above the upper value | confirmed (mods only) | `[Stability] FixStateMachineVarBetween` | 1 |
| [MP-20](#mp-20) | A game object with a very large state is silently left out of a save (and of multiplayer updates) | confirmed; changes saves | `[Stability] FixLargeMessages` | 0 |
| [MP-13](#mp-13) | Messages that arrive while a save is being written can be missing from the next save | milder than the entry; changes saves | `[Stability] FixSaveWindowMessages` | 0 |
| [A3-G1-01](#a3-g1-01) | After one "Save and exit", losing the boat later in the same session does not end the patrol or the career | confirmed (audit 3) | `[Stability] FixSaveExitFlag` | 1 |
| [A3-G1-02](#a3-g1-02) | Load career list: a career that ended with the war is shown as if it were still in progress | confirmed (audit 3) | `[Stability] FixWarOverCareerInfo` | 1 |
| [A3-G1-03](#a3-g1-03) | Answering "No" to "New career" still wipes the current career's experience, rank and emblem | confirmed, worse than reported (audit 3) | `[Stability] FixNewCareerCancel` | 1 |
| [A3-G1-04](#a3-g1-04) | New career: after changing the start year the boat type can come from the previous year's flotilla (GWX: wrong boat for 1945) | confirmed; no effect with stock data (audit 3) | `[Stability] FixStartYearBoatType` | 1 |
| [A3-G1-05](#a3-g1-05) | Patrol report names your current rank for a promotion that happened on an earlier patrol | confirmed (audit 3) | `[Stability] FixPatrolReportRank` | 1 |
| [A3-G1-08](#a3-g1-08) | Realism page: Escape keeps the changes that "Back" throws away | confirmed (audit 3) | `[Stability] FixRealismEscape` | 1 |
| [A3-G1-09](#a3-g1-09) | On the 31st of a flotilla's last month you are moved to the next flotilla a day early and without the transfer message | confirmed against the original binary (audit 3) | `[Stability] FixFlotillaLastDay` | 1 |
| [A3-G1-10](#a3-g1-10) | The second of two quick mouse clicks on the same spot is ignored | confirmed; the fix is not tried in game (audit 3) | `[Stability] FixFastSecondClick` | 0 |
| [A3-G1-11](#a3-g1-11) | Very short clicks and key presses are lost when the game runs slowly | confirmed; how often is unsettled (audit 3) | `[Stability] FixOneFrameClick` | 1 |
| [A3-G1-15](#a3-g1-15) | A wounded man who dies with his compartment while recovering is still counted as wounded for the rest of the patrol | confirmed (audit 3) | `[Stability] FixWoundedCounter` | 1 |
| [A3-G1-16](#a3-g1-16) | The "needs rest" mark never appears for petty officers and officers whose morale is at the bottom | confirmed; the intended formula is inferred (audit 3) | `[Stability] FixRestMarkMorale` | 1 |
| [A3-G1-17](#a3-g1-17) | The crew never gains morale from a torpedo hit although Basic.cfg defines the gain | confirmed against the original binary and the stock data (audit 3) | `[Stability] FixTorpedoHitMorale` | 1 |
| [A3-G1-21](#a3-g1-21) | Type VII and IX: the crew in the aft torpedo room is never hurt by damage to that room | confirmed (audit 3) | `[Stability] FixAftRoomCasualties` | 1 |
| [A3-G1-22](#a3-g1-22) | Diving with a destroyed compartment: the bridge officer stays on the bridge and "Compartment destroyed!" pops up at every dive | confirmed by reading; rare (audit 3) | `[Stability] FixDiveOfficerPost` | 1 |
| [A3-G1-23](#a3-g1-23) | Barracks: the "Hire" button does nothing for an officer although officer posts are free | confirmed (audit 3) | `[Stability] FixHireOfficerPost` | 1 |
| [A3-G1-27](#a3-g1-27) | Wounded badge refused with "Crewman not wounded during last patrol" for a man who was wounded, and never given to a holder of another medal | confirmed (audit 3) | `[Stability] FixWoundedBadge` | 1 |
| [A3-G1-29](#a3-g1-29) | Crew management: double-clicking a man to send him to the bridge does nothing while a gun is manned | confirmed for the wrong variable; the intended rule is inferred (audit 3) | `[Stability] FixBridgeDoubleClick` | 1 |
| [A3-G1-31](#a3-g1-31) | Crew swaps by drag and drop give the man who comes back the wrong compartment, so a killed man's figure can stay on the boat | confirmed (moved from category A 2026-11-30) | `[Stability] FixCrewSwapCompartment` | 1 |
| [A3-G1-35](#a3-g1-35) | U-boat page: hull coatings show a price that is not the price charged, and the wrong coating is highlighted | confirmed (stock data, from 1944) | `[Stability] FixCoatingDisplay` | 1 |
| [A3-G1-36](#a3-g1-36) | U-boat page: the base's torpedo stock is rolled again every time the torpedo tab is clicked | confirmed; a known exploit, fix off by default | `[Stability] FixTorpedoStockReroll` | 0 |
| [A3-G1-37](#a3-g1-37) | U-boat page: a line of the base's torpedo stock can show another torpedo type's name and count | confirmed (stock data) | `[Stability] FixTorpedoStockLines` | 1 |
| [A3-G1-38](#a3-g1-38) | Equipment bought before the first patrol is lost when the career is loaded again, but the renown stays spent | confirmed, different from the report (the game warns about it) | `[Stability] KeepPrePatrolPurchases` | 1 |
| [A3-G1-39](#a3-g1-39) | In port, the torpedo arrangement you bought is lost after a restart, a museum visit or a year change (the fix adds one key to the career file) | confirmed, different from the report; changes the career file | `[Stability] FixPortTorpedoLoadout` | 0 |
| [A3-G1-40](#a3-g1-40) | Port torpedo loadout: after dragging a torpedo, the frame and description show another slot, and the next purchase goes to the old slot | confirmed | `[Stability] FixPortDropSelection` | 1 |
| [A3-G1-42](#a3-g1-42) | U-boat page: a fitted snorkel is never drawn on the boat picture | confirmed (stock data); the picture's position was not checked in game | `[Stability] FixSnorkelPicture` | 0 |
| [A3-G1-46](#a3-g1-46) | HUD clock: the hour is local time but the date beside it is not, so the date is a day off for a few hours around midnight | confirmed as code; arguably not a bug | `[Stability] FixHudClockDate` | 0 |
| [A3-G2-03](#a3-g2-03) | Player medals come far too early: they are counted on the sum of all patrols' running experience totals | confirmed; mods are tuned to the bug, fix off by default | `[Stability] FixMedalExperienceSum` | 0 |
| [A3-G2-04](#a3-g2-04) | Your rank drops when you spend renown, and the fourth rank is never given | confirmed | `[Stability] FixPlayerRankEvolution` | 1 |
| [A3-G2-05](#a3-g2-05) | Mines lie half a depth band deeper than the mission file says | confirmed; changes every minefield, fix off by default | `[Stability] FixMineDepthBand` | 0 |
| [A3-G2-06](#a3-g2-06) | Contact reports say "Moving away!" for a ship that shows you its port side | confirmed (the visible effect identified by the verifier) | `[Stability] FixContactAspectStern` | 1 |
| [A3-G2-09](#a3-g2-09) | Generated multiplayer missions: the shallow-water check looks 10-20 km away from the chosen spot | confirmed | `[Stability] FixMpGeneratorShallowTest` | 1 |
| [A3-G2-12](#a3-g2-12) | A crew report that has to wait is dropped too early across a full hour, or never across midnight | confirmed (new in audit 3) | `[Stability] FixCrewReportTimeout` | 1 |
| [A3-G2-13](#a3-g2-13) | Saving before the navigation map was drawn can lose the plotted course or its first waypoint | confirmed; rarer in the stock game than first reported (new in audit 3) | `[Stability] FixSaveKeepsCourse` | 1 |
| [A3-G2-14](#a3-g2-14) | Periscope and UZO: the arrow pointing to a selected target outside the view is on the wrong side or missing | confirmed in two of three points, the third only for an offset view (new in audit 3) | `[Stability] FixScopeTargetPointer` | 1 |
| [A3-G2-15](#a3-g2-15) | Navigation map: the dark vertical grid lines slide with the screen instead of staying on the map | confirmed (new in audit 3) | `[Stability] FixMapGridDarkLines` | 1 |
| [A3-G2-16](#a3-g2-16) | Map: the range shown for a contact held by active sonar becomes almost exact after a few pings | confirmed (new in audit 3) | `[Stability] FixContactRangeNoise` | 0 |
| [A3-G2-18](#a3-g2-18) | A player profile without a finished patrol shows another profile's rank after the game starts | confirmed for the rank; medals only in one case (new in audit 3) | `[Stability] FixProfileScanKeepsRank` | 1 |
| [A3-G2-21](#a3-g2-21) | The dive alarm rings for a crash dive order that the boat ignores | confirmed (cosmetic; new in audit 3) | `[Stability] FixCrashDiveAlarm` | 1 |
| [A3-G2-22](#a3-g2-22) | Tool tips pop up mostly opaque instead of fading in | confirmed (cosmetic; new in audit 3) | `[Stability] FixToolTipFadeIn` | 1 |
| [A3-G2-23](#a3-g2-23) | Navigation map scrolls at a slightly different speed in each key direction | confirmed (cosmetic; new in audit 3) | `[Stability] FixMapKeyScrollSpeed` | 1 |
| [A3-G2-25](#a3-g2-25) | Crew speech: one alert state is missing from the list that picks the voice variant | confirmed (sound only; new in audit 3) | `[Stability] FixCrewSoundVariant6` | 1 |
| [A3-COL-02](#a3-col-02) | Option: use the cargo explosion strengths written in Zones.cfg (the original game ignores them) | not a bug fix: optional behaviour on top of a reconstruction correction (new in audit 3) | `[Stability] FixZonesForceMultiplier` | 0 |
| [AI-01](#ai-01) | After loading a save, the ships and aircraft near where the mission or patrol began (career: the home port) sail on blindly, and shore batteries never fire | confirmed by reading the source and the original binary; not yet tried in the game | `[Stability] FixAIAfterLoad` | 1 |
| [AI-02](#ai-02) | A ship you sank is afloat and under way again when you come back to it (a wreck in shallow water, for example in a harbour): still credited to you, and worth nothing when sunk again | confirmed by reading the source; not yet tried in the game | `[Stability] FixSunkShipsReturn` | 1 |
| [AI-03](#ai-03) | A ship you hit before saving that sinks only after you load the save is credited to nobody (the fix adds entries to the in-mission save) | confirmed by reading the source and the original binary; not yet tried in the game; changes saves | `[Stability] FixSaveLastAttacker` | 0 |
| [TD-09](#td-09) | A damaged in-mission save or a malicious multiplayer peer can overrun the stack through the map tools' name | confirmed in the original binary (test round decision 9, 2026-12-16) | `[Stability] FixMapToolsNameRead` | 1 |
| [TD-10](#td-10) | Multiplayer: a ship's ordered shaft speeds do not reach a machine whose copy of the order message holds fewer shafts | confirmed in the original binary (test round decision 10, 2026-12-16) | `[Stability] FixShipCmdShafts` | 1 |
| [FA-sim-1](#fa-sim-1) | Career radio messages: a line without a text shows the end of an earlier, longer line | confirmed in the original binary (test round decision 11, 2026-12-16) | `[Stability] FixRadioLineNoText` | 1 |
| [TD-13](#td-13) | Contacts in saves and multiplayer messages carry a raw pointer of the program (blocks loading x86 saves in the x64 build) | confirmed in the original binary (test round decision 13, 2026-12-16) | `[Stability] FixContactSampleFields` | 1 |
| [KRN-71](#krn-71) | Loading a mission, a save or the museum takes long; part of it is the scene loader searching the whole world once per unresolved reference | a speed change, not a bug (load times, 2026-12-17) | `[Stability] FixLateBindingIndex` | 1 |
| [GC-17](#gc-17) | The clouds drift toward the direction the wind comes from, and a weather change's front moves against the wind | confirmed in the original binary (2026-12-18); not yet tried in the game | `[Stability] FixCloudDriftDirection` | 1 |
| [GC-18](#gc-18) | With the wind steady at its strongest or weakest, the sea's ripples, the rain and the flags stop turning with the wind | confirmed in the original binary (2026-12-18); not yet tried in the game | `[Stability] FixSeaWindDirection` | 1 |
| [UI-50](#ui-50) | With a Direct3D 9 wrapper such as DXVK, the intro movies play in a separate window | cause from the user's DXVK log (2026-12-19); not yet tried in the game | `[Stability] FixIntroVideoWindow` | 1 |

## Implementation notes (2026-11-27)

Not applied: **SIM-15** (the intended light falloff is undefined; no switch; the re-check of 2026-11-30 found 1.4b's
searchlight beam test reversed, kept as 1.4b (the user's decision, 2026-11-30)) and **MIS-70** (the case is not
reproduced; a save-compatible rebase from the own-boat contact's sample time is possible but its load order was not
checked). Their rows above say "not applied".

**New switches for the entries marked `?`** (the user set all eight to 1, 2026-11-27; the agents' reasons):

| ID | Switch | Recommended | Why |
|---|---|---|---|
| SH3A-31 | FixMediaKeyMouseLook | 1 | the 0xB0/0xB1 slots are synthetic mouse-look deltas, no real key binding is lost |
| SH3A-47 | FixPoolListBounds | 1 | display only: grade badges no longer moved or hidden when scrolling a long officer pool |
| SIM-207 | FixMessageQueueOverflow | 1 | restores intended behaviour: messages no longer swallowed after the queue overflowed |
| COL-75 | FixAllFlagModels | 1 | only animates flags that are frozen today, by the same mechanism as the first model |
| COL-77 | FixWaterCrossingDepth | 1 | only matters with Depth != 0: no false splashes, no early self-deletion |
| COL-78 | FixReflectionClipRestore | 0 | restores the ClipPlane clipping such objects are meant to have (default 0 since the third audit, A3-SIDE-03: corrected; mods only) |
| COL-96 | FixExtAnimEmptyRange | 1 | today the result is NaN; matches ExtAnimCtl's own rule (mods only) |
| K-Controllers | FixKernelControllers | 1 | step-keyed tracks step (none in stock 1.4b) and the swap rectangle height; part 3 not done |

Category A parts fixed without a switch (under `Enabled`): SH3A-47 (pool record reads past the pool), SIM-207
(~CMsgList frees its nodes), MIS-63 (NULL contact), COL-96 (dead ExtAnimLink controllers), K-Controllers (NaN to
short), GD-20 (text buffers); see [FIX_STATUS.md](FIX_STATUS.md).

Where the implementation differs from the entry:

- **KRN-70:** the entry's premise is wrong. `RequestQuit` (SH3/Game.cpp:650) does not quit: it forces one scene
  refresh after a successful device reset (terrain draw lists, interior screens). The switch does what the entry
  wanted instead: a failed reset is retried every 100 ms (the game waits); after 10 s of failures or any other device
  error the game closes normally with a message box. Renamed FixDeviceResetRetry (was FixAltTabQuit; user,
  2026-11-27); the entry below is rewritten.
- **SH3A-10:** a career already past the war's end gets the "The war ended!" box. A mod whose flotilla periods end
  before May 1945 can still reach the original silent exit.
- **SH3A-20:** with no ammo table the current equipment values are kept (on a new career: what is in memory).
- **SH3A-48:** officer portraits use frame = face, as the pool candidates do (no 84-frame redesign).
- **SH3A-54:** the medal bonus is recomputed from the medals held (nothing new saved); a wounded man is fit at `>=`
  his full value.
- **SH3B-03:** the replay's `.dte` is written next to it in the Replays folder (a new file, no format change).
- **SH3B-32:** the snorkel item is also found by its name (string 0x4ee); the "third item" guess is the fallback.
- **GA-02:** a read past m_2c4[12] in the HomeHitTubeAft(0x11, ...) call is left (category A material, open).
- **GB-12:** a host with no mission picked yet also shows "Generated".
- **GD-13:** the crew-hover glitch on a station switch: fixed 2026-11-27 behind `[Stability] FixCrewHoverZoom`, default 1 (the user).
- **COL-13:** also reacts to groundings of the own boat, with a 3 s cooldown and an energy threshold (the dust
  threshold, untested).
- **COL-29:** the month-wrap part, and (2026-11-27) the rain-fog start time as its own option `[Stiebler] FixFoggyStormsRainTime`, default 0 (the user).
- **COL-86:** a separate "target set" marker: only a true dead-ahead contact changes.
- **COL-95:** one spot material and ramp texture per distinct B x Range / A, reference-counted.
- **SIM-08:** the waiting ship's 600 is a station range of about 600 m, not 600 s.
- **MIS-31:** the suspected use-after-free does not exist (`TVector::erase` frees nothing).
- **MP-26:** also applied to the aspect (elevation) arcs.

Multiplayer: nothing new goes over the wire. MIS-17 / MIS-38 run on the host only (the clients get the map). The
AI, torpedo and dud fixes run on the unit's owner. Peers compute **MIS-18, MIS-28 and GC-06** themselves: all players
of a session should use the same values (the ini says so).

## Careers, crew and the barracks

<a id="sh3a-08"></a>
### SH3A-08: Career summary shows a wrong (usually empty) list of ships sunk by class

- **Verdict:** confirmed
- **Where it shows:** Career summary page (from the Captain's log in the career hub, and the page shown when a career ends). Vanilla and GWX, single player, every career, every time the page opens.
- **Today (bugged):** The list of ships sunk per class (battleships, destroyers, corvettes ...) is taken from the wrong place. For a player with one career it is usually empty, or it shows the totals of another career or another patrol. The other lines (renown, patrol count, dates, flotillas, crew losses) are correct.
- **With the fix:** The list shows the career's real totals per ship class up to the last patrol. The page has room for about 1000 characters of text: when the real list makes the summary longer than that (roughly four or more ship classes sunk, fewer with three flotillas or long translated texts), the end of the text is cut off instead of all of it being shown.
- **Side effects / risks:** Display only. Since the second audit (A2-B-01) the longer text is cut to the page's text space: before that change the real totals of a normal long career overran that space and could crash the page. Saves: no change; nothing is written differently. Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixCareerSummaryShips`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageCareerHist.cpp FillText: CH_SHIPS = m_careers[last][i], where i is the flotilla loop's final value (= m_nTransfers), so it reads career slot "patrol count - 1", record "number of flotillas". The fix is m_careers[career][last]. ResetCareerRecord does not clear the class counters (+0x20..+0x54), so an empty slot can show leftover values rather than zeros. The flot[0x200] overflow is not reachable with vanilla data (8 flotillas, about 60 bytes per line, so at most about 480 bytes). It needs 9 or more distinct flotillas (GWX or mods), and that part is category A. Second audit, A2-B-01: the real counts made the unbounded sprintf into m_textBuf[0x400] overflow (the fixed part is about 820-920 bytes, each class line about 50), reaching the control pointers m_510 / m_514 behind the buffer. With the fixes on, every ship and flotilla line is formatted with StabFmtCut and appended with StabCat (ships[0x400], flot[0x200]) and the final text is cut to m_textBuf (PageCareerHist.cpp:76-199, sh3commands/StabFmt.h); when the text fits, the output is byte for byte the old sprintf's. Enabled=0 runs the original sprintf calls.

<a id="sh3a-09"></a>
### SH3A-09: Career summary can miss the flotilla you just joined (from the 15th patrol on)

- **Verdict:** milder than the entry
- **Where it shows:** The "flotillas served in" list of the career summary, and the flotilla list stored in the career file (Careers.cfg, keys NbFlot / Flotilla). Vanilla and GWX, single player, only from the 15th patrol on, and only right after the first patrol in a new flotilla.
- **Today (bugged):** From the 15th patrol on, if the patrol just finished was your first one in a new flotilla, that flotilla is missing from the career record's list of flotillas served in. After the next patrol the list is correct again. It stays wrong only if the career ends on that patrol.
- **With the fix:** The newly joined flotilla is always listed.
- **Side effects / risks:** Display and record only. The record is rebuilt from the patrol records after every patrol, so old careers are not harmed. Saves: the flotilla list written to Careers.cfg (NbFlot / Flotilla values) now includes the new flotilla; same keys, the original game reads it. Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixCareerFlotillaList`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** CareerUtils.cpp ReloadCareerState: the scan "for (j = 0; j < i; j++)" runs past m_transfers[10]. j=13 lands on m_164 (CrtFlotilla), which is set only in the last iteration, before the scan, so only the last patrol's flotilla can be dropped. The record is rebuilt from scratch every time, so the loss is temporary (corrects the entry's implied permanence). j=10..12 overlap m_name and StartDay, which cannot plausibly equal a flotilla string id. The over-10 write (n++) needs more than 10 distinct flotillas, which is impossible with vanilla data (NbFlotilla=8) and possible only with mods.

<a id="sh3a-10"></a>
### SH3A-10: Late-war career: pressing "Start patrol" quits the game to the desktop

- **Verdict:** confirmed
- **Where it shows:** Career hub, Start patrol, when the career's date is past the end of the war. Single player. Three cases: (1) a patrol that ended on the 1st to 7th of a month after the last flotilla's period (vanilla: 1-7 July 1945 or later in 1945; mods whose flotillas end in May 1945: already 1-7 June 1945): the game quits; (2) vanilla, a boat of the last flotilla (Flensburg, which runs to June 1945) that docked on 1-7 June 1945: the original let the career go on for one more patrol; (3) a career that stands in port after 8 May 1945 for another reason (refit days that reached 8 or 9 May, or a save made by the original game in case 2). Rare in vanilla, more likely with mods that shorten flotilla periods.
- **Today (bugged):** The game decides "the war is over" by looking at the day and the month separately (month May or later and day 8 or later), so a career dated e.g. 3 June or 3 July 1945 is not treated as over when the patrol ends, and Start patrol is allowed. In case 1 the game then finds no flotilla for that date and closes at once to the desktop with no message. Progress up to the end of the last patrol is already saved, but the career cannot go on: every Start patrol quits again. In case 2 the career simply continues after the war's end. In case 3 Start patrol only shows "The war ended!" every time and the career is never closed.
- **With the fix:** The war is over from 8 May 1945 on, whatever the day of the month. A patrol that ends after that date ends the career normally as "war over" (career summary, then the main menu) instead of the game closing; this includes the vanilla 1-7 June dockings of case 2, which no longer get one more patrol. A career that already stands in port past the war's end shows "The war ended!" on Start patrol and is then closed as "war over" with its career summary (if it has at least one finished patrol; a career without one only gets the message). Switch off: the original behaviour in all three cases.
- **Side effects / risks:** No balance change apart from case 2 (one possible extra patrol in June 1945 is gone; third audit, A3-SIDE-06). A career that is stuck today becomes a finished one. A mod whose flotilla periods end before May 1945 can still reach the original silent exit. Saves: the career is marked finished / war over in Careers.cfg (the existing keys "Finished" and "WarOver", as at any other war end); the original game shows it as a finished career. Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixLateWarQuit`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Exit path: PageCampaign.cpp Start (test "g_startMonth < 5 || g_startDay < 8"), then UpdateCareerDate. The current flotilla is out of range, so the else branch calls UpdateCareerAfterDays with flotList cleared, and that function calls exit(0) silently (no MessageBox there). PageFinal's WAR_OVER has the same per-field test (month >= 5 && day >= 8), so the patrol end does not catch it either. Vanilla Flotilla.cfg: latest period end is flotilla 7 (Flensburg) 1945/06, so availability is "< 19450631". AdvanceCareerDays refuses dates after 19450509, so port days can bring a career to 8 or 9 May in port but not further. The fix makes both war-end tests real date comparisons (year * 10000 + month * 100 + day >= 19450508; PageFinal.cpp:95-97, PageCampaign.cpp:246-247). Third audit, A3-SIDE-06: the date comparison also covers the vanilla dates 1-7 June 1945 that the original allowed (stock Flotilla.cfg Date7_0_1=1945 / Month7_0_1=6), and a career standing in port past the war's end only got the 0x79d box; PageCampaign.cpp:259-274 now closes it as PageFinal does (m_5c8 / m_5c9 of the last patrol's record, SaveCareer, summary page 0x9000000 with m_escPage 0x63000000), only with m_curPatrol > 0. A3-REV-02: ReInitCareerFile(NULL) runs before that SaveCareer, as in PageFinal, so "Finished" reaches Careers.cfg even when g_careersIni was left without a file name. ReloadCareerState is not called there (it would rebuild the finished record and award medals again). The at-sea case (the last flotilla ends while the boat is on patrol: exit(0) from the 10-second tick, noted in audit3/verification.md under A3-G1-09) is not part of this switch; CareerUtils.cpp keeps the last flotilla there under [Stability] Enabled (StabLastFlotilla / StabAnyFlotillaAt). Not run in the game.

<a id="sh3a-11"></a>
### SH3A-11: Career hub calendar spins forever on 29 February

- **Verdict:** confirmed
- **Where it shows:** Career hub calendar animation, when the career date is 29 Feb 1940 or 29 Feb 1944 (a patrol ending on that day). Vanilla and GWX, single player, rare.
- **Today (bugged):** The calendar counts the days up to the career date but knows no leap years. On 29 February it keeps cycling 1 to 28 February every tenth of a second and never shows the real date while you stay on the hub.
- **With the fix:** The calendar stops on 29 February.
- **Side effects / risks:** Display only. Saves: no change. Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixCalendarLeapDay`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageCareerMenu.cpp Action: days[12] = {31, 28, ...}. When m_day == 1 in the right month and year nothing advances. m_1d9cf7 is never cleared by the animation (it just stops changing once converged). The "shown date later than the career date" case needs the date to go backwards, which only the debug Notepad path or a new career can do. New and loaded careers clear the flag, so that case is practically unreachable.

<a id="sh3a-19"></a>
### SH3A-19: Mods: wrong patrol start position when the home base is missing from the flotilla's base list

- **Verdict:** milder than the entry
- **Where it shows:** Start of a career patrol. Not reachable with vanilla Flotilla.cfg (the base moves keep the current base in the flotilla's list). Mods with inconsistent flotilla/base tables only. Single player.
- **Today (bugged):** When the current home base is not one of the flotilla's bases, the game cannot find the base, so it writes no new departure point: the boat starts where the previous patrol started (on a new career: wherever the player submarine file last pointed). Meaningless coordinates are stored in the career record, but they are overwritten before they are ever used.
- **With the fix:** The departure point stored in the career (set by the last successful base lookup, by docking at a foreign port, or read from the career file) is written back unchanged, as the game already does when the boat has no base. If no point was ever stored (a new career), nothing is written and the boat starts where the previous patrol started, exactly as without the fix. The career record keeps valid numbers. For a running career the visible start position is the same in practice.
- **Side effects / risks:** None for vanilla. Known remainder (second audit, A2-B-03; accepted by the user, mods only): if another career was loaded earlier in the same game session, its departure point can still be in memory and be used for a new career with such mod data, so the boat could start at that other career's port. Saves: with such mod data the departure point in the player submarine file and the base values of the career can differ from the original's; same keys, no format change. Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixDepartureBaseLookup`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** CareerUtils.cpp UpdateCareerRank: b == 10 reads m_bases[10] (= m_date0[0], a year such as 1939), and menu string 1939 does not exist, so FindUnitByName fails and nothing is written to [PLAYER_SUBMARINE]. CampaignUtils.cpp LoadPlayerSubmarine: b == m_nPeriods reads an unset base slot, same result. Only CCareer m_1d9e50/m_departurePointLat/m_1d9e60 get garbage. They are used only when m_base == -1, and docking at a foreign port overwrites them first. The entry's "starts at another base or 0,0" is therefore overstated. Second audit, A2-B-03: the first version of the fix wrote these members to DeparturePoint* also when they were never set (0 / 0 on a new career: a start at 0 N 0 E). Now (CampaignUtils.cpp:472-480, CareerUtils.cpp:1024-1028) the stored point is written back only when it was ever set (m_1d9e50 != 0 || m_departurePointLat != 0); the no-base (m_base == -1) branch of UpdateCareerRank writes as before. Not covered: a non-zero point left by a previously loaded career; telling that apart needs a "valid" flag set by every writer of these members (the lookups, PageFinal's foreign-port docking, the Careers.cfg load, SH3B-23's transfer).

<a id="sh3a-20"></a>
### SH3A-20: Mods: boat equipment and guns become random when Basic.cfg has no equipment table for the boat or year

- **Verdict:** confirmed
- **Where it shows:** Career start, boat change and patrol start; also the start of a single mission or a multiplayer game with such data, and a mission dated before the first year of the boat's table. Mods only: vanilla Basic.cfg covers all 11 boat type/versions, and every boat's table starts no later than the year it becomes available.
- **Today (bugged):** With a boat type/version missing from the [SUBMARINE_AMMO] tables of Basic.cfg, or a year outside the boat's year rows, the game reads meaningless values from beyond its tables. The boat can get random upgrade levels, a wrong conning tower or guns, or missing equipment, and in a career these are saved.
- **With the fix:** Nothing random is read any more: the equipment the game currently holds is kept. In a running career that is the boat's previous fit. On a boat change, a new career, a single mission or a multiplayer start it is the fit of the previous boat or the previous session, so the boat can still carry the conning tower and guns of another class, but the same ones every time.
- **Side effects / risks:** No effect on vanilla or correctly built mods. With broken mod data the boat keeps an old fit instead of getting random items; it is not given a sensible default (second audit, A2-B-07; kept as it is by the user's decision, because which default to use is a gameplay choice). Saves: with such mod data the kept equipment is saved with the career (values only, no format change). Multiplayer: with such mod data each player's own boat is set up on his own machine from his own previous fit; whether the other players then see the same guns was not checked.
- **Switch:** none since cleanup C9b (2026-12-14): always on, as 0 read past the table (was `[Stability] FixMissingAmmoTable`, default 1, the user's decision of 2026-11-27).
- **Developer notes:** CampaignUtils.cpp SetCampaignDate idx == 12 / yi unchecked, and LoadPlayerSubmarine (SNK_MASK from g_subAmmoCfg[12]). Checked vanilla Year0 per entry: IIA/IID/VIIB/VIIC/IXB 1939, IXC 1940, IXC/40 1941, VIIC/41 1942, IXD2 1942, VIIC/42 1943, XXI 1943(+). Rows past NbYears but under 10 are zero-filled, so they give level 0 rather than garbage. Second audit, A2-B-07 (CampaignUtils.cpp:574-587, :636-638): with no table row the engine, hull, equipment, tower type and mounts in CCareer are kept; the callers PageSingleMission.cpp:193, PageMain.cpp:207 and PageNetSession.cpp:502 reach the same code, and a row index below 0 (a date before Year0) is covered too. No minimal neutral default exists (for idx 12 there is no table row to take a tower from); left as documented.

<a id="sh3a-21"></a>
### SH3A-21: Mods: wrong radar (or none that works) fitted when the radar's entry does not list the boat type

- **Verdict:** confirmed
- **Where it shows:** Patrol start (player submarine file). Mods only: vanilla never fits a radar on a boat type the radar does not list (purchases are filtered and the year tables only give listed radars). Single player.
- **Today (bugged):** If the entry of the owned radar in Basic.cfg ([EQUIP4]) does not list the boat's type, the game takes the third model name of that entry (usually empty) as the boat's radar. The boat sails without a working radar model, or with another boat type's.
- **With the fix:** No radar model is written in that case, the same rule the hydrophone already uses.
- **Side effects / risks:** None for vanilla. With such mod data the boat simply has no radar, instead of an empty or meaningless model name. Saves: with such mod data the radar line (R01) of the player submarine file stays "NULL"; no format change. Multiplayer: not applicable (career patrol start).
- **Switch:** `[Stability] FixRadarModelLookup`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** CampaignUtils.cpp LoadPlayerSubmarine R01 block: no "if (i != 2)". The lookup also ignores Vers (FuMO64/391 are listed as Sub=1 Vers=3), but that cannot misfire with vanilla data.

<a id="sh3a-22"></a>
### SH3A-22: Mods: a new career starts with the date, renown or boat of another starting entry than the one shown

- **Verdict:** confirmed
- **Where it shows:** New career, Start button. Mods only: in vanilla every flotilla's starting dates are one per consecutive year from its first, so the year offset and the matching entry coincide. Single player.
- **Today (bugged):** With a Flotilla.cfg whose starting dates skip a year, the career starts with the month, year and starting renown of another entry than the one shown. If the data are inconsistent, the boat type can also be garbage.
- **With the fix:** The career uses the same entry the menu shows (the one matching the chosen year).
- **Side effects / risks:** None for vanilla data. If no starting entry matches the chosen year, the original choice is used. Saves: with such mod data the new career's start date and renown differ from the original's (values only). Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixCareerStartEntry`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageCareerMain.cpp Start: y = year - m_startYear (m_startYear is m_date[0]). Vanilla dates checked: flotillas 0-5 all consecutive (1939.. / 1940.. / 1942.. / 1941..). UpdateSubType's fall-off (i == m_nbDate) is unreachable as long as the year was offered, because the offer requires a starting-date match and the search covers all dates.

<a id="sh3a-25"></a>
### SH3A-25: Seamen and petty officers rarely show the "can be promoted" mark

- **Verdict:** milder than the entry
- **Where it shows:** Barracks, promotions view, after a career patrol. Vanilla and GWX, single player, every patrol.
- **Today (bugged):** A seaman ready to become a petty officer is marked only when the boat has at most one seaman more than its minimum (also when it is below the minimum). A petty officer ready to become an officer is practically never marked. The player can still drag a promotion onto these men (the drop applies the correct limits), and the number of promotions awarded is rarely affected, because other eligible men usually fill the count.
- **With the fix:** The marks follow the real rules: room under the maximum, and enough men left over the minimum (the petty officer minimum for PO to officer).
- **Side effects / risks:** Mostly cosmetic. In thin crews the number of promotions awarded after a patrol can change by one or so, because the marks cap that number. Saves: only through that count (crew ranks); no format change. Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixPromotionMarks`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** CareerUtils.cpp MarkPromotions and PageBarracks.cpp ShowQualPage carry the same inverted tests, and both must be fixed. The seaman mark is given whenever nSeamen - 1 <= NrMinSeamen (0x0043eb24..0x0043eb31, `jg` skips; re-checked in the binary 2026-11-30), so also below the minimum. The actual promotion drop (Message, around 8077-8150) does not check m_d0 and uses NrMaxPO / NrMinSeamen / NrMaxOff / NrMinPO correctly. That is why the entry's "players see few PO/officer promotions" is overstated. The m_d0 flags also cap PATS.m_5f38 (StartNewPatrol), but n counts all grades, so the cap rarely binds. Vanilla limits: VIIC NrMinSeamen 20 / NrMaxSeamen 30, NrMinOff 3, NrMinPO 9.

<a id="sh3a-33"></a>
### SH3A-33: Menu mods: a progress bar defined in a page's own file ignores its direction ("Dir") setting

- **Verdict:** confirmed
- **Where it shows:** Menu mods only. Every vanilla progress bar is in menu_1024_768.ini with Dir=false. Single player and multiplayer menus.
- **Today (bugged):** A progress bar defined in a page's own File=... ini takes its direction from the main menu ini (normally "not set"), so a mod's Dir=true is ignored.
- **With the fix:** The bar reads Dir from its own file like every other key.
- **Side effects / risks:** None for vanilla or GWX menus. Saves: no change. Multiplayer: display on your own machine only.
- **Switch:** `[Stability] FixMenuBarDir`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Game.cpp LoadMenus 1765. Checked: Dir= appears only in menu_1024_768.ini, always false. The uninitialised pos[4] part is category A.

<a id="sh3a-34"></a>
### SH3A-34: Late war: an upgrade whose refit days are refused ("The war ended!") still counts those days and can skip the port stay

- **Verdict:** confirmed
- **Where it shows:** Career hub in the last weeks of the war (after roughly 10 April 1945), buying an upgrade, a new boat or a transfer whose days would pass 9 May 1945. Single player, rare.
- **Today (bugged):** The game shows "The war ended!" and does not move the date, but the upgrade is still installed, the renown still paid, and the days are still counted as spent in port. If those days reach the normal port stay (28 days in vanilla), the mandatory stay is no longer added, and the next patrol can start straight away, earlier than it should.
- **With the fix:** Refused days are not counted, so the normal port stay still applies before the next patrol (which usually means "war over" for it). The upgrade is still installed and paid for, as before.
- **Side effects / risks:** Small late-war balance change: removes a way to squeeze in one more patrol. Saves: the days-in-base count of the career, and through it the date of the next patrol, differ (values only; no format change). Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixRefusedPortDays`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** CampaignUtils.cpp AdvanceCareerDays. UpdatePortDate (and PageCampaign Start) re-date the patrol to end + NbDaysInBase only while g_daysAtBase < m_1d9904 (NbDaysInBase=28). The callers (PageUboat 1335/1398/2285/2516/2730, PageTransfer 210) apply the purchase regardless, because AdvanceCareerDays returns nothing. The entry's effect is correct, but the visible consequence is this one.

<a id="sh3a-35"></a>
### SH3A-35: Docking at another base of your own flotilla counts as a foreign port

- **Verdict:** unsettled
- **Where it shows:** End of a career patrol, docking at a friendly base within 25 km that belongs to your flotilla but is not its current home base (vanilla example: the 1st or 2nd Flotilla's former German base after the 1940 move to France). Single player, occasional.
- **Today (bugged):** Only the current home base counts as home. Any other friendly base, even one on your own flotilla's list, is treated as a foreign port, and the next patrol starts from that port.
- **With the fix:** Docking at any base of your flotilla counts as returning home, and the next patrol starts from the flotilla's current home base.
- **Side effects / risks:** A gameplay change players have long accepted (starting the next patrol from where you docked). Making old bases "home" moves the boat back to the current base, and patrol orders are given again after such a docking. Saves: the career's base / port record after such a docking differs (values only; no format change). Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixFlotillaBaseDocking`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageFinal.cpp Message 257-279: the loop variable i is unused. The intent (m_bases[i]) is likely but not certain, and even then the home branch sets m_base = m_1d9e48 (the current base), not the docked one. In the foreign-port branch m_base = -1, so UpdateCareerRank writes no new PatrolArea (baseName "NULL"). The fix would therefore also restore patrol orders after such a docking. Worth a user decision. Second audit, A2-B-06: a flotilla base id without a menu string (mod data) is no match; the fix's new compare is skipped instead of calling strcmpi with a NULL string (PageFinal.cpp:275-281).

<a id="sh3a-39"></a>
### SH3A-39: The first two damage control men cannot be hurt in their compartment

- **Verdict:** confirmed
- **Where it shows:** In a patrol, when the compartment the damage control team works in is hit, destroyed or flooded. Vanilla and GWX, single player, any boat.
- **Today (bugged):** Hits in the compartment the damage control team works in never wound or kill the first two men of the team. If the compartment is destroyed or flooded, those two survive while everybody else there is lost.
- **With the fix:** All damage control men share the casualties like everyone else.
- **Side effects / risks:** Slightly more crew casualties under damage (two more men exposed). Because up to two more men share the hits, the game draws a different number of random numbers, so later random events of the same session differ from a run with the switch off (second audit, A2-B-05). Saves: who is hurt or lost is saved with the crew as always (values only; no format change). Multiplayer: single player only according to the second audit; not checked further.
- **Switch:** `[Stability] FixDamageControlCasualties`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp RecoverCrew 5505 and UpdateCompartment 6425 both start at 0x6d (109). The DC range is 107 .. 107 + quota (vanilla quota 8/10/10/12). Records 109+quota-2 .. +quota-1 lie past the range and are normally empty (skipped). Both sites use g_CrewRanges[11] with the fix. A2-B-05: the casualty split ("one hit for everybody", the rest to random members; Random32 at PageBarracks.cpp:5652) draws from the kernel's global Random32, which the mission code shares. Default 0 (the user).

<a id="sh3a-41"></a>
### SH3A-41: First watch-plan button: replacing tired or hurt men is refused or allowed at random, and hurt men can be put on flak guns that are not fitted

- **Verdict:** confirmed
- **Where it shows:** In a patrol, crew management, the first watch-plan button (the one that sends flak, deck and quarters crew to the stations). Vanilla and GWX, single player, every use.
- **Today (bugged):** For one of the stations the button fills, the check works on a meaningless value, so replacing tired or hurt men there with fresh seamen is refused or allowed unpredictably. When the replacement comes from the flak crew, the check that would keep a hurt man out of a flak position without a gun is skipped.
- **With the fix:** Replacements follow the intended rule: no hurt man goes to a flak slot whose gun is missing or unusable, and other swaps are not blocked at random.
- **Side effects / risks:** None beyond the intended behaviour. Saves: only the crew positions the button produces (values in the patrol's crew file); no format change. Multiplayer: not applicable (your own crew management screen).
- **Switch:** `[Stability] FixWatchPlanFlakCheck`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp BalanceTake 5856: cats[k] with k the target index. Button 0 sets cats[3] = 10 (line 8960), so at k == 3 every seaman source j gives GetSpecialType(j - 20) with j far past the 6-entry t[] (stack read). Only the "low" (seaman) branch is affected. 1.4b reads uninitialised stack values here; the switch-0 path makes the same reads, but from this build's own stack frames, so 1.4b's exact outcome cannot be reproduced (inherent; re-checked in the binary 2026-11-30).

<a id="sh3a-42"></a>
### SH3A-42: Watch-plan buttons and automatic crew moves leave some hurt men in place and apply "no wounded in damage control" to the wrong positions

- **Verdict:** confirmed
- **Where it shows:** In a patrol, watch-plan buttons and automatic rebalancing. Vanilla and GWX, single player.
- **Today (bugged):** The rule "no wounded men in the damage control team" is applied to the wrong positions. A hurt man is silently left where he is when his replacement or the free bunk is among the last five bunks of the aft quarters or the first positions of the aft torpedo room, yet the game counts the move as done. For the real damage control positions the rule works or fails unpredictably. Moving men by hand (drag and drop) is not affected.
- **With the fix:** Wounded men are kept out of damage control only, and moves to the aft slots work.
- **Side effects / risks:** None beyond the intended behaviour. Saves: only the crew positions the automatic moves produce (values in the patrol's crew file); no format change. Multiplayer: not applicable (your own crew management screen).
- **Switch:** `[Stability] FixSwapCrewCategory`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp SwapCrew 1942 passes a record index to GetCategoryUsed (which wants record - 13). Records 94..105 report category 11 (refused for kind != 0). Records 106 and up return -1 without writing cat, so the local is uninitialised. All three SwapCrew callers are automatic (5760, 5858, 5866), so manual drag and drop is unaffected. In BalanceTake's !low branch, counts[] is updated even when the swap was refused. 1.4b reads uninitialised stack values here; the switch-0 path makes the same reads, but from this build's own stack frames, so 1.4b's exact outcome cannot be reproduced (inherent; re-checked in the binary 2026-11-30).

<a id="sh3a-43"></a>
### SH3A-43: Dismissing a crewman can make him vanish and put a stale entry at the top of the recruit list

- **Verdict:** confirmed
- **Where it shows:** Barracks in port, sending a seaman or petty officer back to the pool when the pool list is empty or every man in it outranks him (common for a green seaman). Vanilla and GWX, single player.
- **Today (bugged):** The dismissed man does not appear in the pool. Instead a copy of an unrelated pool slot appears at the top of the list (an old record, possibly a duplicate of a petty officer, or a blank one), and it can be hired. With a full petty officer list, dismissing a seaman overwrites the 30th petty officer.
- **With the fix:** The dismissed man is added at the bottom of the list, and nothing else changes.
- **Side effects / risks:** Removes a way to get odd or duplicated recruits. Saves: the pool is saved with the career, so the dismissed man is now saved in it and no stale copy is added; a stale entry already in an old career stays until it is hired. No format change. Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixDismissToPool`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp MoveToCareer: with pos = -1 the shift loop copies e[31] (officer slot 31) or e[61] (list A slot 29) into the first list slot and stores the man at e[31] / e[61]. FindCareerCrew returns -1 whenever no entry has a lower grade, or the same grade with m_3c <= his. That is more frequent than the entry's "H" suggests.

<a id="sh3a-44"></a>
### SH3A-44: Returning an officer to a full pool loses him

- **Verdict:** confirmed
- **Where it shows:** Barracks in port, dragging an officer back to the pool when the pool already holds 32 officer candidates. Vanilla and GWX, single player, rare.
- **Today (bugged):** The "too many officers" message appears, but the officer has already left his post and is not in the pool. The officer count still includes him, so hiring officers can be wrongly refused.
- **With the fix:** The message appears and the officer stays at his post.
- **Side effects / risks:** None. Saves: the officer stays in the crew that is saved (before, he was lost). Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixReturnOfficerFull`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp ReturnOfficer: id = -1 and m_1d38[..]->m_state = 1 run before "++m_134c > 32". g_5fcdfc is not decremented on that path.

<a id="sh3a-48"></a>
<a id="a3-g1-26"></a>
### SH3A-48: Barracks display glitches: wrong portraits, course marks and equipment pictures, a missing message, the wrong name hidden while dragging a recruit

- **Verdict:** confirmed
- **Where it shows:** Barracks / crew management screens. Vanilla and GWX, single player. The portrait glitch needs an officer whose face number is 32 or higher, the gun picture needs a boat with no deck gun and both flak mounts empty, the equipment pictures need a boat without that equipment, and the name glitch needs the recruit list to be scrolled.
- **Today (bugged):** Some officer portraits are wrong or blank. An officer who already has a course can be marked as lacking it (only his last qualification is compared). The damage screen can show hydrophone, sonar, radar, radar-warning or decoy pictures (or stale or blank ones) on boats without them. A wrong gun picture appears when the deck gun and both flak mounts are absent. The "officer already set!" message is never shown. While you drag a recruit out of a scrolled pool list, the name line of another row (or none) is hidden instead of his.
- **With the fix:** Portraits (the same picture the recruit list shows for that face), course marks and equipment pictures match the crew and the boat, the message appears when you drop an officer on an occupied post, and the name line of the dragged recruit is the one that is hidden.
- **Side effects / risks:** Display only. Saves: no change. Multiplayer: not applicable (your own crew screens).
- **Switch:** `[Stability] FixBarracksDisplay`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Re-checked ShowCourseIcons 2565-2575 (the frame is overwritten per qualification, so the last one wins), BuildQualPage 880-902 (m_state = 1 after the NameIdx loop, regardless of a match), 767-775 (m_guns[4 + extra] up to [7] of m_guns[6]), and FillOfficer 5710 ("cat < 2 && cat > 4", string 104 "Officer already set!"). The portrait frame ranges were not re-verified here (taken from the entry). The equipment control without a match keeps its previous or unset material, so "shows the picture" may be "shows a stale or blank picture". As implemented: officer portraits use frame = face at all four sites, as the pool candidates do (no 84-frame redesign); the equipment pictures start hidden; the new message appears only on manual drops (second audit: ok). Third audit, A3-G1-26 (same switch): Message hid name line "row - m_1330[1]" (a scroll origin, always list 1's, subtracted from the visible row) although line i belongs to visible row i (m_5e0[3] / m_5ec[3], filled for i < 3 in every list); with the switch on line k is hidden for k < 3 (PageBarracks.cpp:7990-7995). Why there are only three name lines for twelve rows was not checked in the layout file.

<a id="sh3a-52"></a>
### SH3A-52: At high time compression, wounded men are moved to the bunks only by chance

- **Verdict:** confirmed
- **Where it shows:** In a patrol, at time compression above the watch threshold. Vanilla and GWX, single player, continuously while compressed.
- **Today (bugged):** The automatic transfer of wounded men from their stations to the quarters (where they heal) does not know how many bunks are taken: it works on meaningless numbers. Wounded men are sometimes moved, more often left at their stations; which of the two cannot be predicted.
- **With the fix:** Wounded men are sent to free bunks whenever there is room, as the other automatic crew functions do.
- **Side effects / risks:** Stations lose wounded men during long compression (they heal in the bunks instead), which can lower a station's manning until the player re-arranges. This is the designed behaviour. Saves: only the crew positions that result (values in the patrol's crew file); no format change. Multiplayer: not applicable (your own crew management).
- **Switch:** `[Stability] FixWoundedToBunks`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp UpdateWatch 10140-10145: counts[12] is never filled. MoveCrew tests "counts[cat] < g_CrewLimits[..]" and increments garbage. No memory overrun (FindEmpty2). What players see today cannot be pinned down without running the game. 1.4b reads uninitialised stack values here; the switch-0 path makes the same reads, but from this build's own stack frames, so 1.4b's exact outcome cannot be reproduced (inherent; re-checked in the binary 2026-11-30).

<a id="sh3a-53"></a>
### SH3A-53: Dragging an officer to a new post checks the wrong compartment for "Compartment destroyed!"

- **Verdict:** confirmed
- **Where it shows:** In a patrol, crew management, dragging an officer to another post while some compartment is destroyed or flooded. Vanilla and GWX, single player, rare (needs heavy damage).
- **Today (bugged):** For most posts the game checks the wrong compartment. An officer can be moved into a destroyed compartment, or refused ("Compartment destroyed!") for an intact one.
- **With the fix:** The check uses the compartment of the target post.
- **Side effects / risks:** None. Saves: only the crew positions that result (values); no format change. Multiplayer: not applicable (your own crew management screen).
- **Switch:** `[Stability] FixOfficerDropCompartment`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp Message 8239-8255: m_38[dst] and GetOfficerSlot(dst) use a post index (0..12) as a category. Post to category map {0,1,2,2,2,3,4,5,6,7,8,11,11}, so posts 0..2 are right by accident. m_38[12] reads m_68[0].

<a id="sh3a-54"></a>
### SH3A-54: The extra hit points that medals give are lost before the patrol starts

- **Verdict:** confirmed
- **Where it shows:** Barracks, awarding the medals that give extra hit points (vanilla Basic.cfg HpStep=5, HpStep1stClass=10). Vanilla and GWX, single player, every award.
- **Today (bugged):** The extra hit points are lost before the boat sails: every man is set back to the normal hit points of his rank when the patrol starts (and when the barracks opens in port), and a man resting in the bunks is set back at every watch change. The medal's toughness bonus never reaches a patrol. With a mod that uses hit point values with fractions, wounded men can never heal.
- **With the fix:** Decorated men keep their extra hit points for as long as they hold the medal (they take more hits before being wounded), and a wounded man counts as recovered once he reaches or passes his full value.
- **Side effects / risks:** Balance change: decorated crew become noticeably tougher (+5 / +10 on 10-15 base hit points in vanilla). Saves: the hit point values saved for decorated men are higher; nothing new is stored (the bonus is worked out from the medals a man holds), and the original game loads such a crew file. Multiplayer: not applicable (your own crew; not part of the simulation).
- **Switch:** `[Stability] FixMedalHitPoints`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Bonus added in Message 7999 (k == 1, +0x1d9934) and 8026 (k == 4, +0x1d9930). It is wiped by ResetCrewState 9574 (called from PageCampaign Start patrol, line 244) and clamped by TickCategory 6833-6843. The heal test "m_a0 == g_56f244[grade]" only matters for non-integer Hp (mods) or a non-integer bonus. As implemented: the bonus is recomputed from the medals held (list[5] / list[10]) and added to the clamp target and to the reset, nothing new is saved, no double bonus; a wounded man is fit at >= his full value; undecorated men heal on the same tick as before (second audit: ok). Default 1 (the user; the entry first suggested 0).

<a id="sh3a-55"></a>
### SH3A-55: Hiring crew is free once renown is zero or negative

- **Verdict:** confirmed
- **Where it shows:** Barracks in port, hiring from the pool. Vanilla and GWX, single player.
- **Today (bugged):** The "not enough renown" check is skipped when renown is 0 or below, but the cost is still taken off. After spending exactly down to 0 (or starting at 0), every further hire is free and renown goes ever more negative. This can be used to fill the boat with veterans.
- **With the fix:** A recruit who costs renown is refused whenever your renown is below his cost, also at zero or negative renown. Recruits who cost nothing (in the stock pool: the officers, the petty officers and most seamen) can always be hired, as in the original, so a boat below its minimum crew can still be filled.
- **Side effects / risks:** Closes an exploit some players may use. Careers already in negative renown cannot hire men who cost renown until they earn it back; free recruits stay available (second audit, A2-B-02: the first version of the fix refused them too, which could leave a career unable to sail). Saves: renown and crew differ only because paid hires are refused (values; no format change). Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixFreeHiring`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp HireFromPoolAsk, HireCrewAsk (two sites) and the seaman drop: the original test is "g_5f5fac > 0 && g_5f5fac < cost" (g_5f5fac = g_PlayerRenown). HireFromPool always subtracts. Equipment purchases (PageUboat) use a plain "renown < cost" test, so negative renown blocks upgrades. Second audit, A2-B-02: with the first version (renown < cost whenever the switch was on) a zero-cost recruit was refused at negative renown (-x < 0), and CheckCareerStart (CampaignUtils.cpp:160-173) refuses the patrol below NrMinSeamen / NrMinPO / NrMinOff. Now all four sites (PageBarracks.cpp:6853, 6924, 6934, 8529) test "(g_5f5fac > 0.0f || (STAB_FIX(FixFreeHiring) && cost > 0.0f)) && g_5f5fac < cost". Zero-cost recruits: m_34 = 0.0f at :4225 (officers), :4321 (petty officers), :4376 (three quarters of the seamen).

<a id="sh3a-56"></a>
### SH3A-56: A petty officer promoted to officer keeps his old station tag and his "can be promoted" mark

- **Verdict:** milder than the entry
- **Where it shows:** Barracks in port, promoting a petty officer to officer. Vanilla and GWX, single player.
- **Today (bugged):** The new officer keeps the station tag of his old compartment instead of his new post, and he keeps the "can be promoted" highlight although a promotion dropped on him is refused. The tag itself is not visible in the menus. If he is later killed in action, his 3D figure may not be removed from the command room or bridge (or a wrong figure is removed). The wrong tag is saved in the crew file.
- **With the fix:** The new officer gets his post's tag, as when hiring or moving an officer, and his promotion highlight is cleared.
- **Side effects / risks:** None. Saves: the officer's station tag in the crew file is his post's (a value; no format change); a wrong tag already saved in an old career stays. Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixPromotedOfficerPost`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp 8092-8101: "*d = *r; r->id = -1;" without d->id = MapRankIndex(s). The only officer consumer of id found is RefreshCrew's detach (3449-3460), which also requires i to match g_TypesCH/RA/UZO12. The "vacated category's skill not recomputed" part is covered by the UpdateSkill call at the end of the branch (only the target is updated), which is minor. Third audit, A3-G1-30 (same switch): the copy kept m_d0 (the promotion mark; only the vacated record's was cleared, and MarkPromotions only ever sets it), so the new officer stayed highlighted (PB_HIGHLIGHT tests m_d0 without the experience test); "d->m_d0 = false" added in the same block (PageBarracks.cpp:8316-8319). m_d0 has no key in the crew file section of gameinfo.cpp; not followed further.

<a id="sh3a-57"></a>
### SH3A-57: Men stay highlighted for a medal they already hold

- **Verdict:** confirmed
- **Where it shows:** Barracks in port, medals view, after awarding a medal. Vanilla and GWX, single player.
- **Today (bugged):** After awarding a medal, the man is still highlighted as eligible for it, and dropping the same medal on him again is refused. For the fourth medal an unrelated flag is cleared instead.
- **With the fix:** The highlight for that medal goes away when it is awarded (the next medal of the series still lights up as before).
- **Side effects / risks:** Display only in effect. Saves: the "eligible" flag of the awarded medal is saved cleared (a value in the crew file; no format change). Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FixMedalHighlight`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp 8002-8007. Setting quals[k+1] for k < 3 looks intended (it opens the next graded medal, matching CountNewSkill's chain rule), so the fix should only add the clear of quals[k] (k <= 3) and drop the quals[k + 2] clear for k == 3.

<a id="sh3a-59"></a>
### SH3A-59: Repairing the second of two identical items is shown and logged as the first one

- **Verdict:** milder than the entry
- **Where it shows:** In a patrol, damage control repairing the second of a pair of identical items (the two units that share one equipment id). Vanilla and GWX, single player, during repairs.
- **Today (bugged):** At each repair step of the second unit, the damage shown for the first unit takes the second unit's value for a moment (at most one frame). When the second unit is repaired, the log names the first unit.
- **With the fix:** Each unit's repair updates only its own value, and the log names the right unit.
- **Side effects / risks:** None. Saves: only the text of the log entry (it names the right unit). Multiplayer: not applicable (your own damage control screen).
- **Switch:** `[Stability] FixDuplicateItemRepair`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp UpdateCrew 9878-9888 and TrainItem 6309-6317: TryTrainItem gets c->m_type->m_id, not the remapped k (0x12 / 0x14). UpdateCrew rewrites g_5fd860[first] from the first unit's own pass every frame, so the wrong value lasts at most one frame per repair tick. The log text is the main visible part.

<a id="gb-12"></a>
### GB-12: Multiplayer clients see an empty "Mission:" line for a host's generated mission

- **Verdict:** confirmed
- **Where it shows:** Multiplayer session room, session settings text, on clients (not the host). Vanilla and GWX. Every session with a generated mission, or after the client has hosted a generated session himself in the same run.
- **Today (bugged):** A client shows an empty mission line when the host plays a generated mission. If the client earlier hosted a generated session, it shows "Generated" even when the host plays a mission from the list.
- **With the fix:** Clients show the mission file name, or "Generated" when the host sends no file name.
- **Side effects / risks:** Display only. A host who has not picked a mission yet also shows as "Generated". Nothing is added to what is sent over the network (that would break play with unpatched players), so the fix works on its own machine whatever the others use. Saves: no change. Multiplayer: display on your own machine only; every player can set the switch as he likes.
- **Switch:** `[Stability] FixNetMissionLine`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageNetSession.cpp UpdateInfo 404-409 and Game.cpp CNetSettings::Serialize (m_40[0..4] and m_45 only, not m_3c). m_3c is set only on the host's session settings page (reset to 0 there, list binder s_sessionType). The generated path clears m_45 (PageNetMissionSettings 171). Strings 3061 "Normal" and 3062 "Generated". The fix is local: an empty file name means generated; the session type is not added to the network message.

<a id="a3-g1-01"></a>
<a id="a3-fixsaveexitflag"></a>
### A3-G1-01: After one "Save and exit", losing the boat later in the same session does not end the patrol or the career

- **Verdict:** confirmed against the original binary (audit 3 verification: the flag has two writers and three readers in sh3.exe and nothing ever clears it); new in audit 3. The second defect (the game quits after a refused overwrite) is confirmed by reading.
- **Where it shows:** Career, at sea, the Escape menu's save page. Vanilla and GWX, single player. Case 1: you click "Save and exit" once, then stay in the game (for example you cancel the name box, or load a save without closing the game) and later lose the boat. Case 2: you click "Save and exit", type the name of an existing save and answer "No" to "Overwrite game save?".
- **Today (bugged):** Case 1: the game remembers the "Save and exit" click for the rest of the session. When the boat is later sunk, the end page shows "Exit To Menu" and simply returns to the menu: no patrol end, no career end, the captain's death is not recorded and the career stays "in patrol". Case 2: the game leaves to the menu although nothing was saved, so the progress since the last save is lost.
- **With the fix:** A lost boat ends the patrol and the career as in a fresh session, whatever was clicked earlier. "Save and exit" leaves the game only after the save was really written: after "No" to the overwrite question the name box stays open, and after a failed save the game goes on.
- **Side effects / risks:** The old behaviour worked in the player's favour (a dead captain's career stayed open); since any earlier save can be loaded after a death anyway, the practical change is small. Not run in the game. Saves: nothing is written differently; saves made with the switch on or off load in either setting and in the original game. Multiplayer: not applicable (career only).
- **Switch:** `[Stability] FixSaveExitFlag`, default 1 (the user's decision; the verifier suggested 1: "a death is a death", and the second part only prevents an exit without a save). 1 = a later loss of the boat ends the career and "Save and exit" needs a successful save; 0 = the original behaviour.
- **Developer notes:** The flag is CCareer::m_1da37c. Writers in the original: CPageSaveInGame::Message, button 0x1a010003 "Exit Patrol" (false) and 0x1a010004 "Save and exit" (true, set on the click before any name or save); readers: three in PageFinal (original 0x455588, 0x455b4e, 0x4562e7), the first in front of the whole patrol end. A death reaches the final page through PageGame (m_1fea58 >= 0x4d, command 0x1b), not through 0x1a010003. Fix: PageFinal.cpp:93-98 `SAVE_AND_QUIT()` honours the flag unless the end state m_1fea58 is above 0x4d (0x4d is what QuitGame sets; the fix log could not show the state stays exactly 0x4d, so "worse than 0x4d" is used, the same test PageFinal uses to end the career); PageSaveInGame.cpp clears the flag on "Save" (0x1a010001), "Continue" (0x1a010002) and "Back" (0x1a010005); Escape (Game.cpp) does not clear it, the PageFinal test covers that. `SaveCareerGame` records its result in a file static (0 saved, 1 overwrite refused, 2 not saved) and the caller skips QuitGame unless it is 0. Not checked: whether the flag is part of the `.sav` (a loaded save could then start with it set; the PageFinal test covers that too). Sources: audit3/game_sh3.md, verification.md 4.2, fixes_sh3.md, review.md ("checked and found correct").

<a id="a3-g1-02"></a>
<a id="a3-fixwarovercareerinfo"></a>
### A3-G1-02: Load career list: a career that ended with the war is shown as if it were still in progress

- **Verdict:** confirmed by reading the v1.3 source (= the original); new in audit 3. Display only, rare.
- **Where it shows:** Main menu, Career, "Load career" page, when you select a career that reached the end of the war. Vanilla and GWX, single player.
- **Today (bugged):** For such a career the information panel shows the values of a career in progress: the start date printed twice, 0 ships and 0.0 tons sunk, and the buttons that open the career record and the last patrol report cannot be used. A career that ended with the captain's death or retirement is shown correctly.
- **With the fix:** A career that ended with the war shows its real record (last patrol, ships and tonnage sunk, status "The war ended!") and its record and patrol report can be opened, like any other finished career.
- **Side effects / risks:** Display only. Not run in the game. Saves: nothing is written differently. Multiplayer: not applicable (career only).
- **Switch:** `[Stability] FixWarOverCareerInfo`, default 1 (the user's decision; the verifier suggested 1). 1 = the finished career's record is shown; 0 = the original "in progress" values.
- **Developer notes:** PageLoadCareer.cpp: the list type is 0 / 2 / 6 (`rec->m_5c8 ? (rec->m_5c9 != 0) * 4 + 2 : 0`; m_5c9 = war over, set by PageFinal). Three places tested `m_10 == 0 || m_10 == 2` and sent type 6 into the Patrols_0.cfg ("in progress") arm, although the else arm computes status `m_5c9 ? 6 : 2` and string 0x6b5+6 (en_menu 1723 "The war ended!") exists. Fix: `LC_FINISHED` also accepts 6 at :163, :448, :633. The load handler (:647, box 0x7a5) and the delete handler already knew type 6 and are unchanged. Sources: audit3/game_sh3.md, verification.md 4.2, fixes_sh3.md.

<a id="a3-g1-03"></a>
<a id="a3-fixnewcareercancel"></a>
### A3-G1-03: Answering "No" to "New career" still wipes the current career's experience, rank and emblem

- **Verdict:** confirmed by reading the v1.3 source (= the original); the verifier found the effect worse and longer lasting than the first report (permanent, not "until the next patrol"); new in audit 3.
- **Where it shows:** Career menu, "New career", when a career with that name already exists and the game asks "Career name already used. Overwrite it?". Also when you switch to another existing player and continue his career. Vanilla and GWX, single player.
- **Today (bugged):** The game sets your experience to zero, your rank to the lowest one and removes the emblem before it asks the question. If you answer "No" and continue the old career, rank and emblem come back but the experience stays zero, and the zero is saved into the career. The experience earned so far is lost for good: emblems that need experience are locked again and the player medals that depend on experience come later. After a change of player the continued career can also start with the previous player's experience.
- **With the fix:** Nothing is reset until you have answered "Yes". "Continue" always takes the experience from the career's own record, also after a change of player.
- **Side effects / risks:** None known; the correct value was always in the career file, the game only failed to read it back. A career whose experience was already zeroed by the bug is not repaired. Not run in the game. Saves: no format change (the same "Experience" key); with the fix the correct value keeps being written instead of 0. Careers load in either setting and in the original game. Multiplayer: not applicable (career only).
- **Switch:** `[Stability] FixNewCareerCancel`, default 1 (the user's decision; the verifier suggested 1). 1 = "No" changes nothing; 0 = the original behaviour.
- **Developer notes:** PageCareerNew.cpp (original :73-81): `g_daysAtBase`, `g_playerExperience = 0`, `g_PlayerRank = 10` and the emblem "NULL" were set in front of `Ask(MenuStr(0x20))`. "Continue" calls `LoadCareer(m_curPatrol, saves > 0 ? 3 : 1)`; mode 1 restored rank, emblem and renown but skipped the experience (`if (mode != 1)`), and `SaveCareer()` (`RECS.m_experience = g_playerExperience`) then wrote the zero into the current record when the career menu was left, at "Start patrol" or from the U-boat page. Consumers: emblem thresholds (PageUboat, Basic.cfg FirstRankRenown / SecondRankRenown) and PlayerAwardMedals (medals 4..10). Fix part (a): the four resets run after the answer, still in front of `DeleteCurrentCareer` (PageCareerNew.cpp:75-99). Part (b): `CGameInfo::LoadCareer` mode 1 sets `g_playerExperience` from the record when Careers_0.cfg existed and the record was read in this call (gameinfo.cpp:2402, :2443-2449; `stabRecRead`); this also covers the player switch (PageSetPlayerName.cpp). The call-site line PageCareerNew.cpp:122-125 repeats it. The switch is declared in both files with the same default. Not changed: mode 3 with record 0 still sets the experience to 0 (an original quirk outside this finding). Sources: audit3/game_sh3.md, verification.md 4.2, fixes_sh3.md, fixes_saveset.md.

<a id="a3-g1-04"></a>
<a id="a3-fixstartyearboattype"></a>
### A3-G1-04: New career: after changing the start year the boat type can come from the previous year's flotilla (GWX: wrong boat for 1945)

- **Verdict:** confirmed in the code; not reachable with the stock Flotilla.cfg, reachable with GWX's (checked against both data sets); new in audit 3.
- **Where it shows:** New career page, when you change the start year and then start without clicking a flotilla. GWX and other mods whose first flotilla differs between start years; nothing changes in vanilla (the 1st Flotilla is first in every stock year). Single player.
- **Today (bugged):** When the year changes, the game picks the boat type before it has rebuilt the flotilla list for the new year, so it uses the first flotilla of the year shown before. With GWX: choosing 1945 takes the boat from the 1st Flotilla, which has no 1945 entry (an undefined boat type); going back from 1945 to 1939 or 1940 gives a VIIB instead of the 1st Flotilla's Type II.
- **With the fix:** The boat type always comes from the first flotilla of the year you selected, the same as when the page is first opened.
- **Side effects / risks:** None for vanilla. With GWX a career started this way gets the boat the page shows for that year's flotilla. Not run in the game. Saves: no format change; only which boat a new career starts with. Multiplayer: not applicable (career only).
- **Switch:** `[Stability] FixStartYearBoatType`, default 1 (the user's decision; the verifier suggested 1). 1 = boat type from the selected year's list; 0 = the original order.
- **Developer notes:** PageCareerMain.cpp, year list handler (case 0x64000009): the original order is `m_flotSel = 0; UpdateSubType(); UpdateFlotillas(true); UpdateBase();`, while ResetAlpha uses UpdateFlotillas, UpdateBase, UpdateSubType. UpdateSubType reads `m_flotList[m_flotSel]` and falls off to `m_subs[m_nbDate]` when that flotilla has no entry for the year. Stock: entry 0 is flotilla 902 in every start year (1939-1943). GWX: start years 1939-1945, the 1945 list is [904, 905, 906, 909] and 902 has six Date entries (1939-1944), so 1945 read `m_subs[6]` (never loaded). Fix: with the switch on UpdateSubType() is called after the other two (:409-416). Open suspicion (review.md, not verified): a start year without any flotilla would index the flotilla table out of range; UpdateBase and ResetAlpha have the same exposure in the original; stock and GWX have flotillas for every start year. Sources: audit3/game_sh3.md, verification.md 4.2, fixes_sh3.md.

<a id="a3-g1-05"></a>
<a id="a3-fixpatrolreportrank"></a>
### A3-G1-05: Patrol report names your current rank for a promotion that happened on an earlier patrol

- **Verdict:** confirmed by reading the v1.3 source (= the original); cosmetic and narrow; new in audit 3.
- **Where it shows:** Captain's log, the report of an old patrol on which you were promoted, read after a later promotion. Vanilla and GWX, single player.
- **Today (bugged):** The line "promoted to ..." of an old patrol report always names the rank you hold now. The report of the patrol that gave you your first promotion therefore shows your latest rank once you have been promoted again.
- **With the fix:** The report names the rank that this patrol's promotion gave.
- **Side effects / risks:** Display only. Not run in the game. Saves: nothing is written differently. Multiplayer: not applicable (career only).
- **Switch:** `[Stability] FixPatrolReportRank`, default 1 (the user's decision; the verifier suggested 1). 1 = the rank given on that patrol; 0 = the current rank.
- **Developer notes:** PagePatrolHist.cpp: `sprintf(..., MenuStr(0x7a2), MenuStr(g_PlayerRank + 0xa0))` for a patrol whose promotion flag (+0x6dd0) is set. EvolvePlayerRank stores the new rank in the promotion patrol's career record (`m_rank`, key "PlayerRank", read for every record with default 10). Fix: the record's rank when it is 10..13, else `g_PlayerRank`. Note from the fix log: `SaveCareerSection` overwrites `m_rank` of the record it saves with the current rank, so a record re-saved later could carry a newer rank; no caller that re-saves an old patrol's record was found. Sources: audit3/game_sh3.md, verification.md 4.2, fixes_sh3.md.

<a id="a3-g1-09"></a>
<a id="a3-fixflotillalastday"></a>
### A3-G1-09: On the 31st of a flotilla's last month you are moved to the next flotilla a day early and without the transfer message

- **Verdict:** confirmed against the original binary (the two date tests at 0x442846 and 0x442b1e differ); with stock data milder than the first report, with GWX data a wrong flotilla for one case; new in audit 3.
- **Where it shows:** Career, on the 31st day of the month in which your flotilla is disbanded, when that month has 31 days. Stock: 29th and 12th Flotilla on 31 August 1944, 7th and 11th Flotilla (stock numbering 904 / 906) on 31 May 1945. GWX: the flotillas that end in August 1944. Single player.
- **Today (bugged):** The game uses two slightly different date tests. On that 31st one of them already treats the flotilla as gone, so you are moved to another flotilla silently. In vanilla it is the same flotilla the normal transfer picks on the 1st, but one day early and without the message "Flotilla is disbanded. You are transferred to ...". With GWX a boat of the 2nd Flotilla lands in the 10th Flotilla instead of the 7th that the normal transfer would choose.
- **With the fix:** The flotilla stays valid on the 31st. The normal transfer, with its message, runs on the 1st of the next month.
- **Side effects / risks:** With GWX the 2nd Flotilla boat goes to a different flotilla than today (the one the regular transfer picks). The same list feeds the transfer page, so on that one day the old flotilla is still offered. Not run in the game. Saves: no format change; a career played through that date records the flotilla the fix picks. Multiplayer: not applicable (career only).
- **Switch:** `[Stability] FixFlotillaLastDay`, default 1 (the user's decision; the verifier suggested 1). 1 = the flotilla is valid up to and including day 31; 0 = the original early, silent change.
- **Developer notes:** CareerUtils.cpp: `UpdateCareerAfterDays` and `UpdateAvailableFlotillas` test `date < end` while `UpdateCareerDate` tests `date <= end`, with `end = (endYear * 100 + endMonth) * 100 + 31`; they differ only on a real 31st. At sea the date is the game clock (gameinfo.cpp, every 10 s). Stock Flotilla.cfg last periods: 902 / 903 / 905 1944-09, 904 / 906 1945-05, 907 / 908 1944-08, 909 1945-06. On the 31st the old flotilla index is -1 in the rebuilt list and index 0 is taken; the message 0x39 (en_menu 57) is skipped and only 0x2d ("The base was changed to") appears. GWX: 902, 903, 907, 908 end 1944-08; a 903 boat gets `m_flotList[1]` = 905. Fix: `<=` with the switch in the two builders and in the helper `StabFlotillaAt` used by V-01's pre-test; the other seven `* 100 + 31` sites already use `<=`. The stale `flot` local of UpdateCareerDate was not changed. Related: V-01 (category A: at sea when the last flotilla ends the original exits to the desktop; see STABILITY_FIXES.md). Sources: audit3/game_sh3.md, verification.md 4.2, fixes_game.md.

<a id="a3-g1-15"></a>
<a id="a3-fixwoundedcounter"></a>
### A3-G1-15: A wounded man who dies with his compartment while recovering is still counted as wounded for the rest of the patrol

- **Verdict:** confirmed by reading the v1.3 source (= the original); rare; new in audit 3.
- **Where it shows:** At sea, crew management, after heavy damage: a wounded man who is already being healed (a medic is treating him) is in a compartment that is then destroyed, and the boat survives. Vanilla and GWX, single player.
- **Today (bugged):** The man is counted among the dead, but he is not taken off the count of wounded men. For the rest of the patrol the game believes one more man is wounded than there is: the "wounded crew" message keeps coming back, and the test "too few fit men left to run the boat" counts one man too few.
- **With the fix:** A wounded man who is lost leaves the wounded count, whatever his state of recovery. Nothing else changes with the stock or GWX data: there a freshly wounded man has health exactly 0 (Hp and HpStep are whole numbers, a hit takes 1), and 1.4b already loses him and takes him off the count. Only with a mod that gives fractional hit points can a man be wounded with health between -1 and 0: 1.4b leaves such a man alone when his compartment is destroyed, with the fix he is lost.
- **Side effects / risks:** Pure bookkeeping; with fractional hit points (mods only, see above) one more man is lost than today. Not run in the game. Saves: the wounded count is part of an in-mission save; no format change, the saved number is simply right. Saves load in either setting and in the original game. Multiplayer: not checked (the crew management of each player runs on his own machine; nothing is sent).
- **Switch:** `[Stability] FixWoundedCounter`, default 1 (the user's decision; the verifier suggested 1). 1 = the count is corrected; 0 = the original counting.
- **Developer notes:** PageBarracks.cpp `RefreshCrewIfDue` (original 0x0041da30): `if (m_a0 > 0) RefreshCrew(i); else if (m_a0 == 0) { --m_28; RefreshCrew(i); }`. A man of kind 1 (wounded) has health >= 1 between the first healing tick (TickCategory: `m_a0 += 1`) and the last, so he took the first arm: lost (m_2c++) without `--m_28`. The sibling path in TickRecovery decrements, which shows the intent. Stock Basic.cfg Hp=10 for seamen, so the window is about ten ticks. Consumers of the counter m_28 / g_5fd30c: gameinfo.cpp (crew below the minimum: end state 0x52) and the repeated crew message. 1.4b's third case, `m_a0 < 0`: nothing (0x41da6f); for kind 1 only TickRecovery (0x427af0) can leave health in (-1, 0), from a fractional value below 1; with whole-number health a wounded man has 0 or >= 1. Fix: with the switch, wounded = `kind == 1`: counter down and lost; otherwise lost when `kind != 2 && m_a0 >= 0`; the three written-out copies (RefreshAll twice, UpdateCompartment for record 11) call the function. Not checked: how often TickCategory runs; the 0x52 state was read, not run. Sources: audit3/game_sh3.md, verification.md 4.3, fixes_sh3.md.

<a id="a3-g1-16"></a>
<a id="a3-fixrestmarkmorale"></a>
### A3-G1-16: The "needs rest" mark never appears for petty officers and officers whose morale is at the bottom

- **Verdict:** confirmed in the code and with the stock values; which formula the developers meant is an inference; new in audit 3.
- **Where it shows:** Crew management at sea: the exclamation mark on a tired or demoralised man, and the automatic watch rotation, which uses the same mark to choose whom to replace. Vanilla and GWX (same values), single player. Only visible when morale has dropped to its floor, which needs many casualties.
- **Today (bugged):** A man is marked when he is very tired or when his morale is very low. For seamen both halves work. For petty officers and officers the morale limit is computed in a way that puts it below the lowest morale they can ever have, so low morale never marks them. A seaman who holds the morale medal is never marked for morale either. The fatigue half works for everyone.
- **With the fix:** The morale limit is the rank's minimum morale plus one tenth, for every rank (0.33 / 0.44 / 0.55 with stock data; the seamen's value is unchanged). Petty officers and officers at the bottom of their morale get the mark and are considered by the watch rotation.
- **Side effects / risks:** Slightly more men are marked and rotated when morale is at its floor. Nothing else reads the mark. Not run in the game. Saves: nothing is written differently. Multiplayer: not applicable to other players (your own crew screen).
- **Switch:** `[Stability] FixRestMarkMorale`, default 1 (the user's decision; the verifier suggested 1: small, and it matches what players already see for seamen). 1 = low morale counts for every rank; 0 = the original limit.
- **Developer notes:** PageBarracks.cpp (v1.3 :2834): `t = (MoraleMax - MoraleMin) * 1.1f; if (morale <= t || fatigue >= fat * 0.9f) ok = 1;`. Stock Basic.cfg: CREW_0..2 MoraleMin 0.30 / Max 0.60 (t = 0.33, reachable); CREW_3..5 0.40 / 0.70 (t = 0.33 < 0.40); CREW_6..8 0.50 / 0.80 (t = 0.33 < 0.50); morale is clamped to [min, max]. The morale medal raises a seaman's minimum to 0.33 (t = 0.297). Fix: `t = low * 1.1f` (the mirror of `fat * 0.9f`). Readers of the mark m_ac: the rest icons and the watch rotation (FindBusy, BalanceGive / BalanceTake); no other effect (checked by the fix round). Sources: audit3/game_sh3.md, verification.md 4.3, fixes_sh3.md.

<a id="a3-g1-17"></a>
<a id="a3-fixtorpedohitmorale"></a>
### A3-G1-17: The crew never gains morale from a torpedo hit although Basic.cfg defines the gain

- **Verdict:** confirmed against the original binary and the stock and GWX data (sh3.exe contains only the key name "TorpedoImpact"; Basic.cfg has only "TorpedoHit"); new in audit 3. A real gameplay change: players have lived with a gain of 0 since release.
- **Where it shows:** At sea, crew morale, every patrol. Vanilla and GWX, single player. The gain is paid at the moment the crew reports "Torpedo Impact!".
- **Today (bugged):** Basic.cfg gives every crew rank a morale gain per torpedo hit (TorpedoHit=0.05 in stock). The game looks for the value under another name (TorpedoImpact), which no file contains, so the gain is always 0. Nothing visible is missing; morale just never rises from a hit.
- **With the fix:** Every torpedo hit raises the morale of the crew by the Basic.cfg value. A mod that already supplies a TorpedoImpact key keeps its own value.
- **Side effects / risks:** Morale is easier to keep up: with stock values 0.05 per hit is large against a seaman's range of 0.30 to 0.60 (one hit offsets one dead crewman's morale loss). Whether hits by the deck gun also count was not settled by reading (the gain follows the "Torpedo Impact!" report). After loading a save only hits made after the load count. Not run in the game. Saves: no format change (the saved hit counter is unchanged); morale values in a save are simply higher. Saves load in either setting and in the original game. Multiplayer: not checked: should the game stream this counter to a client, hits arriving that way are not counted for morale there (the fix round's own note); nothing new is sent.
- **Switch:** `[Stability] FixTorpedoHitMorale`, default 1 (the user's decision; the verifier recommended 1 if the shipped data is to be honoured, provided a loaded save gives no morale jump, which the fix handles). 1 = the Basic.cfg gain is applied; 0 = no gain, as in 1.4b.
- **Developer notes:** gameinfo.cpp: `g_crewTorpedoImpact[i] = ini.GetPrivateProfileFloat("CREW_n", "TorpedoImpact", 0)` on data\cfg\basic.cfg; in the original the string sits in the [CREW_%d] key block in front of "SunkShips", "Dead"; "TorpedoHit" does not occur in sh3.exe. Stock Basic.cfg: TorpedoHit=0.05 in all nine [CREW_0..8] sections; GWX also uses TorpedoHit. Consumer: PageBarracks morale update `if (c > m_2624) morale += (c - m_2624) * g_56f2d4[grade]`, c = CGameInfo::m_1feaa0 (incremented in OnEvent together with crew report 0x255). Fix: the loader reads "TorpedoImpact" with the "TorpedoHit" value as its default (:4269). The page's `m_2624` is neither saved nor reset while m_1feaa0 is saved, so a load would give one jump; the sync is done on the counter side: `GetValue1feaa0` returns `m_1feaa0 - s_stabHitBase` with the switch on; `s_stabHitBase` (a file static) is set when Serialize reads a value that differs from memory and cleared in ResetPatrolState. Not covered: the same kind of jump that exists for "SunkShips" (the original's behaviour). The review traced the hit base for load / reload and found it correct. Sources: audit3/game_sh3.md, verification.md 4.3 and 3.2, fixes_game.md, review.md.

<a id="a3-g1-21"></a>
<a id="a3-fixaftroomcasualties"></a>
### A3-G1-21: Type VII and IX: the crew in the aft torpedo room is never hurt by damage to that room

- **Verdict:** confirmed by reading the v1.3 source (= the original) and the stock Basic.cfg; new in audit 3.
- **Where it shows:** At sea on Type VII and Type IX boats, when the aft (stern) torpedo room is damaged. Type II and XXI have no such compartment. Vanilla and GWX, single player.
- **Today (bugged):** Damage to any other closed compartment can wound or kill the men in it. The aft torpedo room is left out of that rule by a counting slip: its crew is immune until the room is completely destroyed.
- **With the fix:** Damage to the aft torpedo room can wound or kill its crew with the same chance as in every other closed compartment.
- **Side effects / risks:** The game becomes slightly harder on Type VII and IX boats: more casualties aft. Not run in the game. Saves: nothing is written differently (casualties are saved as always). Multiplayer: affects only your own boat's crew; nothing is sent.
- **Switch:** `[Stability] FixAftRoomCasualties`, default 1 (the user's decision; the verifier suggested 1 and flagged it as a user decision because it makes the game slightly harder). 1 = the aft torpedo room behaves like the other compartments; 0 = its crew is immune, as in 1.4b.
- **Developer notes:** PageBarracks.cpp UpdateCompartment (v1.3 :6453): `if (cat >= 1 && cat < 8 || cat == 11) RecoverCrew(... m_enclosedComp ...)`; category 8 matched no arm and category 11 never arrives (the zone-type table in gameinfo.cpp maps type 37 to 8 and nothing to 11). A sibling in the same file uses `>= 1 && <= 8` for the enclosed compartments. Stock Basic.cfg: `Comp8=8; SternTorpedo` in [SUBMARINE1] (VII) and [SUBMARINE2] (IX); [DAMAGE] EnclosedComp=0.1. Fix: `cat < STAB_FIX_SEL(FixAftRoomCasualties, 9, 8)`. Sources: audit3/game_sh3.md, verification.md 4.3 and 3.2, fixes_sh3.md.

<a id="a3-g1-22"></a>
<a id="a3-fixdiveofficerpost"></a>
### A3-G1-22: Diving with a destroyed compartment: the bridge officer stays on the bridge and "Compartment destroyed!" pops up at every dive

- **Verdict:** confirmed by reading the v1.3 source (= the original); rare; new in audit 3.
- **Where it shows:** At sea, every time the boat submerges, when the first free officer post below deck is in a compartment that was destroyed and the boat survived. Vanilla and GWX, single player.
- **Today (bugged):** When the boat dives, the watch officer is sent from the bridge to the first free officer post. If that post is in a destroyed compartment, the move is refused with the message "Compartment destroyed!", the officer stays at his bridge post, and the game does not try another post. This repeats at every dive.
- **With the fix:** A post in a destroyed compartment is skipped and the officer takes the next free post. No message.
- **Side effects / risks:** None known. How often a compartment is destroyed on a boat that survives was not measured. Not run in the game. Saves: nothing is written differently. Multiplayer: affects only your own crew screen.
- **Switch:** `[Stability] FixDiveOfficerPost`, default 1 (the user's decision; the verifier suggested 1). 1 = the next free post is used; 0 = the original behaviour.
- **Developer notes:** PageBarracks.cpp DistributeSailors: the post order is `{ 8, 9, 7, 10, 2, 3, 4, 6, 5, 11, 12 }`; the first post with `id == -1` gets `FillOfficer(0, k)` and the loop breaks. FillOfficer calls `AssignOfficer(a, cat, 0)`, which refuses with ShowOK(0x1a0) (en_menu 416) when the compartment damage `m_38[MapRankIndex(b)] >= 0.99f`, and returns true regardless. Callers: UpdateWatch and Action at each change to "submerged". Fix: with the switch a free post with that damage is skipped in the loop. The same pattern as SH3A-51. FillOfficer also drops GetSkill's result; DistributeSailors refreshes the skills of the touched categories afterwards. Sources: audit3/game_sh3.md, verification.md 4.3, fixes_sh3.md.

<a id="a3-g1-23"></a>
<a id="a3-fixhireofficerpost"></a>
### A3-G1-23: Barracks: the "Hire" button does nothing for an officer although officer posts are free

- **Verdict:** confirmed by reading the v1.3 source (= the original; the function is byte-matched); new in audit 3.
- **Where it shows:** Barracks in port, hiring an officer from the pool with the "Hire" button or a double click, when the boat already has three officers at three particular posts and more officer posts are free. Stock boats allow 4 to 6 officers. Vanilla and GWX, single player.
- **Today (bugged):** "Hire" only tries three of the officer posts. When those three are taken, the button does nothing and shows no message, although the boat has room for more officers. Dragging the officer onto a free post still works.
- **With the fix:** "Hire" puts the officer on the first free officer post that the boat has.
- **Side effects / risks:** None known. Not run in the game. Saves: nothing is written differently (the hired officer is saved as after a drag and drop). Multiplayer: not applicable (career only).
- **Switch:** `[Stability] FixHireOfficerPost`, default 1 (the user's decision; the verifier suggested 1). 1 = any free officer post; 0 = the original three posts.
- **Developer notes:** PageBarracks.cpp HireFromPoolAsk (original 0x0042c770, v1.3 :6666): post 8, then 9, then a do-while whose body runs for i = 0 only (`while (i != 1)`), although its bound is `i >= 11`; with k == -1 the page is redrawn without a message. Stock NrMaxOff = 4 / 5 / 5 / 6. Fix: with the switch the search continues over posts 0..10 that are free and that the boat class shows (`g_crewSlotPos[g_CampaignMode][MapRankIndex(i)].x != 0`, the test the promotion code uses). Sources: audit3/game_sh3.md, verification.md 4.3, fixes_sh3.md.

<a id="a3-g1-27"></a>
<a id="a3-g1-28"></a>
<a id="a3-fixwoundedbadge"></a>
### A3-G1-27: Wounded badge refused with "Crewman not wounded during last patrol" for a man who was wounded, and never given to a holder of another medal

- **Verdict:** confirmed by reading the v1.3 source (= the original), both parts (A3-G1-27 and A3-G1-28); new in audit 3.
- **Where it shows:** Barracks in port after a patrol, awarding the wounded badge. Vanilla and GWX, single player, every patrol with wounded men.
- **Today (bugged):** Two separate faults. (1) The game remembers who was wounded on the last patrol only until the barracks page has been shown once. The second time the page is shown (opening the barracks and then pressing "Awards" is already the second time) the memory is wiped, and the badge is refused with "Crewman not wounded during last patrol" for every man. (2) A man who holds one particular other crew medal (the one that gives extra hit points; the audit calls it the front clasp, the name was not looked up in the game) is highlighted as eligible for the wounded badge but is always refused with "Already have the medal".
- **With the fix:** (1) A man wounded on the last patrol stays eligible until the next patrol starts, however often the barracks is opened, also after saving and reloading in port. (2) Only the wounded badge itself blocks a second wounded badge.
- **Side effects / risks:** None for play. Not run in the game. Saves: no format change, but a value changes: the crew file's "WasWounded" entry stays "yes" until the next mission start instead of turning to "no" at the second showing of the barracks. The original game and the switch-off setting read such a file normally (and then wipe the flag as before). Multiplayer: not applicable (career only).
- **Switch:** `[Stability] FixWoundedBadge`, default 1 (the user's decision; the verifier suggested 1). 1 = both corrections; 0 = the original behaviour.
- **Developer notes:** A3-G1-27: PageBarracks.cpp ResetCrewState (v1.3 :9576) `crew[i].m_5c = crew[i].kind == 1; crew[i].kind = 0;` for every living man with no "already done" guard; it runs on every showing of the port barracks (ResetAlpha, also called by the "Awards" button) and from PageCampaign, so the second run computes m_5c from the kind the first one cleared. Consumer: the medal drop (`k != 6 || m_5c`, else message 0x6e0, en_menu 1760). Fix: `m_5c = STAB_FIX(FixWoundedBadge) && m_5c || kind == 1`; InitCrewCounts clears m_5c at the next mission start, so it does not leak into the next patrol. m_5c is the crew-file key "WasWounded" (gameinfo.cpp). A3-G1-28: the drop test (v1.3 :7970) `list[k + 4] != k && list[k + 6] != k + 2` and the refusal (message 0x6e4, en_menu 1764); medals k <= 3 are stored as `list[k + 4] = k`, k >= 4 as `list[k + 6] = k + 2`. For the wounded badge (k = 6) the first half reads `list[10] != 6`, and list[10] == 6 is medal k = 4 (the hit-point medal). The eligibility count (CareerUtils.cpp) uses the right slot, hence the highlight. Fix: with the switch only the medal's own slot is tested in both places. Sources: audit3/game_sh3.md, verification.md 4.3 and 3.2, fixes_sh3.md.

<a id="a3-g1-29"></a>
<a id="a3-fixbridgedoubleclick"></a>
### A3-G1-29: Crew management: double-clicking a man to send him to the bridge does nothing while a gun is manned

- **Verdict:** confirmed for the wrong variable (by reading the v1.3 source = the original); the intended rule is inferred from the sibling code; new in audit 3. Low value.
- **Where it shows:** Crew management screen with the bridge selected as the target, double-clicking a single crew member, while the deck gun or the flak gun is manned. Vanilla and GWX, single player.
- **Today (bugged):** The game limits who may go to the bridge while guns are manned (a man from one gun crew may go when the other gun has at most one man; other men only when both guns are empty). For a double click on a single man it applies this rule to the wrong number: his position in the crew list instead of his station. The result is that almost nobody can be double-clicked to the bridge while a gun is manned, gun crews included, and nothing tells you why. Double-clicking a whole compartment follows the rule correctly, and dragging has no such rule.
- **With the fix:** The double click on a man uses his real station and the same rule as the double click on a compartment.
- **Side effects / risks:** Some double clicks that did nothing now move the man; two fixed list positions that slipped through the wrong test now follow the rule. Not run in the game. Saves: nothing is written differently. Multiplayer: affects only your own crew screen.
- **Switch:** `[Stability] FixBridgeDoubleClick`, default 1 (the user's decision; the verifier suggested 1). 1 = the rule follows the man's station; 0 = the original test.
- **Developer notes:** PageBarracks.cpp Message case 0xaaaa001f, crew arm (k = slot 0..107): `if (m_261c == 0) { if (k == 9) { if (CountCategory(k) > 1) break; } else if (k == 10) { ... } else if (CountCategory(9) != 0 || CountCategory(10) != 0) break; }`; the category arm (k = source category) tests `k == 9` against CountCategory(10) and `k == 10` against CountCategory(9). In the crew arm slots 9 / 10 are two flak men's records, tested against their own gun's count. Fix: with the switch the man's category comes from GetCategoryUsed and the category version's tests are used (:9118-9132). CountCategory(9 / 10) is called only by the two double-click arms and the watch-plan helpers; the drop handlers do not call it (checked by the fix round). Sources: audit3/game_sh3.md, verification.md 4.3, fixes_sh3.md.

<a id="a3-g1-31"></a>
<a id="a3-fixcrewswapcompartment"></a>
### A3-G1-31: Crew swaps by drag and drop give the man who comes back the wrong compartment, so a killed man's figure can stay on the boat

- **Verdict:** confirmed, an original 1.4b bug (audit 3; checked in the original sh3.exe 2026-11-30: the crew swap 0x432126..0x43215b stores the target category for both men). Moved from category A (STABILITY_FIXES.md A3-G1-31) on 2026-11-30: there is no crash or corruption behind it, only a wrong value, so it gets its own switch.
- **Where it shows:** Crew management, dragging a man (or an officer) onto an occupied slot of another compartment, so the two swap places; seen later, when that man is killed. Single player and career.
- **Today (bugged):** both men get the target compartment's number (for an officer swap, the officer keeps a temporary copy's number). The number is saved in the crew file as "NrComp". RefreshCrew (0x41d950), its only reader in the exe, uses it to take a killed man's 3D figure off his post (bridge watch / UZO, radio room, hydrophone station), so with the wrong number the wrong figure or none is removed: a dead man can stay at his post.
- **With the fix:** each man keeps his real compartment number, and a killed man's figure is removed.
- **Side effects / risks:** the "NrComp" value written for a swapped man changes (to the right one); the file format does not, and crew files load in either direction. Not run in the game. Multiplayer: your own crew only.
- **Switch:** `[Stability] FixCrewSwapCompartment`, default 1 (the user's decision, 2026-11-30). 1 = the fix, 0 = 1.4b.
- **Developer notes:** SH3/Pages/PageBarracks.cpp: crew swap (:8745) `STAB_FIX_SEL(FixCrewSwapCompartment, srcCat, dst)`; officer swap (:8526) `if (STAB_FIX(FixCrewSwapCompartment)) pk->id = mk`. STAB_SWITCH on the comment line before `#line 26`.

<a id="a3-g2-03"></a>
<a id="a3-fixmedalexperiencesum"></a>
### A3-G2-03: Player medals come far too early: they are counted on the sum of all patrols' running experience totals

- **Verdict:** confirmed in the source of the original (audit 3 verification); new in audit 3. A real bug, but it has set the pace of every career since 2005 and mods have tuned their numbers to it. Implemented, off by default.
- **Where it shows:** Career, the commander's own medals awarded after a patrol (the seven medals whose thresholds are `MedalScore0..6` in `[PLAYER_RENOWN]` of Basic.cfg). Vanilla, GWX and every mod; single player; every career.
- **Today (bugged):** After each patrol the game should compare your career experience with the medal thresholds. Instead it adds up the experience total as it stood after patrol 1, after patrol 2, after patrol 3 and so on. Each of those is already a running total, so the result grows much faster than your real experience. Example with the stock numbers (500 at the start, about 1500 gained per patrol): the game counts 2000, 5500, 10500, 17000, 25000, 34500 after patrols 1 to 6, and you hold all seven medals (the last needs 30000) after the sixth patrol. Counted properly you would need about 20 patrols.
- **With the fix:** Medals are awarded on your actual career experience. With the stock thresholds they come roughly three times later. With GWX's thresholds (up to 80000, apparently raised to slow the bug down) the highest medals become practically unreachable. If you switch the fix on in a running career, medals that the old counting had already given are taken back at the next patrol end and return when your real experience reaches the threshold.
- **Side effects / risks:** A large change of career pacing; only sensible together with stock-like or re-tuned MedalScore values. Saves: no format change, careers load in the original game and with the switch off; the medals are worked out again at every patrol end, so the list of medals held follows whichever setting is active (see above). Multiplayer: not applicable (career, single player only).
- **Switch:** `[Stability] FixMedalExperienceSum`, default 0 (the user's decision, as the verifier suggested: GWX's MedalScore thresholds look tuned to the bug, and every player and mod has had this pacing since 2005). 1 = medals on the real career experience; 0 = the original counting on the sum of the running totals.
- **Developer notes:** game/gameinfo.cpp PlayerAwardMedals: `for (i = 0; i < m_curPatrol; i++) renown += m_careers[career][i].m_41c; for (i = 0; i < 7; i++) if (renown >= m_medalRenown[i]) ...m_420[i] = 4 + i;` (medal ids 4..10). m_41c ("Experience") of a patrol record is already cumulative (set from g_playerExperience at patrol start, updated by UpdateRenownInPatrol, written again by ReloadCareerState before PlayerAwardMedals); g_playerExperience is never reset between patrols. Fix (:3241-3246): `renown = m_careers[career][last].m_41c` when `last >= 0`. m_420 / g_PlayerMedals are recomputed from scratch for the last patrol record at each patrol end, so no stored data changes. Stock MedalScore = 3000, 6000, 10000, 15000, 20000, 25000, 30000; GWX = 3000, 7000, 15000, 25000, 37000, 50000, 80000. `MedalSettings0..2` is read but never applied (not touched). UpdateRenownForTest (the career test page) is a different path, not touched. Not run in the game.

<a id="a3-g2-04"></a>
<a id="a3-fixplayerrankevolution"></a>
### A3-G2-04: Your rank drops when you spend renown, and the fourth rank is never given

- **Verdict:** confirmed in the source of the original (audit 3 verification); new in audit 3.
- **Where it shows:** Career, the commander's rank after a patrol (the promotion notice, the rank shown in the career screens). Vanilla, GWX and mods; single player; every career that earns enough renown. The limits are `RankLevel1..3` in Basic.cfg (stock 5000 / 15000 / 25000; GWX 1499 / 7999 / 14999).
- **Today (bugged):** Two things. First, the rank is worked out from the renown you currently have unspent, not from what you earned. If you were promoted to the third rank and then buy a new boat or expensive equipment, your balance falls back below the limit and after the next patrol you are demoted to the second rank (the game even reports a "rank change"). Second, the game has four rank names (in the English texts Lieutenant Jr., Lieutenant Sr., Lieutenant Commander, Commander), but nothing ever gives the fourth: above RankLevel3 the rank simply stops changing.
- **With the fix:** A rank once reached is never taken away, whatever you spend. A renown balance above RankLevel3 at the end of a patrol gives the fourth rank. The fourth rank (Commander; 1.4b never got above Lieutenant Commander) also switches on a rule that was waiting for it in the original code: a Commander may ask for a transfer to another flotilla at any time, without the usual patrol and transfer-count conditions, exactly as a holder of the Knight's Cross with Oak Leaves and Swords already could. Only the end-of-war date check still applies (checked in CPageTransfer::CanTransfer).
- **Side effects / risks:** Promotions still depend on the unspent balance at the end of a patrol (spending before a limit is reached still delays the promotion); only the demotion is gone. The free transfer at the fourth rank is a small gameplay change. Every place that uses the rank was checked: it is only used to pick the rank's name and for the transfer test, so the new value cannot break a table. Saves: no format change; the rank is stored as a number as before (the fourth rank is the value 13, which the files already allow). A career that reached the fourth rank and is then loaded in the original game or with the switch off shows that rank (its name exists in the text files) until the old rule next assigns the second or third rank, or keeps it if the balance stays above RankLevel3. Multiplayer: not applicable (career, single player only).
- **Switch:** `[Stability] FixPlayerRankEvolution`, default 1 (the user's decision; the verifier suggested 1 for "no demotion" and left the fourth rank, with its free transfers, to the user, after checking every reader of the rank). 1 = no demotion and the fourth rank exists; 0 = the original rule (rank follows the unspent renown, never above the third).
- **Developer notes:** game/gameinfo.cpp EvolvePlayerRank: the original has two window tests on g_PlayerRenown (the spendable balance): `> m_rankRenown[0] && <= m_rankRenown[1]` -> 11, `> [1] && <= [2]` -> 12, each setting ChangedRank (`m_patrols[career][patrol].m_6dd0`) when the rank differs; nothing above m_rankRenown[2]. g_PlayerRank is otherwise only 10 (new player) or copied from records / main.cfg. Fix (:1869-1885): rank = 13 / 12 / 11 by the same limits, applied only if greater than g_PlayerRank, with ChangedRank on a promotion. `SH3/Pages/PageTransfer.cpp:69` `if (g_PlayerRank == 13) return true;` (dead in the original) becomes live. Readers of g_PlayerRank / the record's m_rank checked by the fix agent (fixes_game.md): only `MenuStr(rank + 0xa0)` (strings 170-173; 173 exists in stock and GWX, 174 too), main.cfg / Careers.cfg / academy file I/O, and the PageTransfer test; no array is indexed by it. The academy path (`inCareer == false`) still writes the flag into m_patrols[0][0] as before (minor, untouched). Not run in the game.

<a id="a3-g2-18"></a>
<a id="a3-fixprofilescankeepsrank"></a>
### A3-G2-18: A player profile without a finished patrol shows another profile's rank after the game starts

- **Verdict:** confirmed for the rank; for the medals it is milder than reported (in the main case they are reset to "none", not taken from another profile). Audit 3 verification, confidence high for the rank; new in audit 3.
- **Where it shows:** Main menu and the other pages that print your rank next to your name, right after starting the game. Only when there are several player profiles and the active one has no finished career patrol (a fresh profile, or one used only for single missions). Vanilla and GWX.
- **Today (bugged):** At start-up the game reads the careers of all other profiles to build the career list, and while doing so leaves the rank of the last profile it read as "your" rank. Your name then appears with that other player's rank, and the wrong rank is also written to the game's settings file. If your profile has a career file but no finished patrol, the other profile's medals are taken over as well. It lasts until you start a career or switch the player. No career data is damaged.
- **With the fix:** Your profile keeps its own rank (the one stored in the settings), and its medals start as "none" until your own career files are read.
- **Side effects / risks:** Display only. The start-up still reads every profile's career files (the reading itself was not removed; it is a point for the later load-time work). Saves: no career or save file is written differently; only the rank value in the settings file is no longer the wrong one. Multiplayer: the rank shown with your own name on your machine; whether other players are shown this rank was not checked.
- **Switch:** `[Stability] FixProfileScanKeepsRank`, default 1 (the user's decision, 2026-11-27; the verifier suggested 1). 1 = the profile scan leaves your rank and medals alone; 0 = original.
- **Developer notes:** game/gameinfo.cpp CGameInfo::LoadCareerList. Init sets `g_PlayerRank` from main.cfg [PLAYER] Rank, then LoadCareerList runs `ReInitPatrolsFile(names[i]); ReInitCareerFile(names[i])` for every other folder; ReadCareerFile copies each profile's `m_rank` into `g_PlayerRank` and its medals into `g_PlayerMedals`. For the current profile without Patrols.cfg / Careers.cfg, ResetCareerRecord sets the medals to -1 but not the rank; with a career file and `m_curPatrol == 0` nothing resets either. Fix: `keepRank` saved before the loop, restored after it, medals set to -1, then the player's own two calls. SaveSettings writes the rank to main.cfg; PageCareerNew and PageSetPlayerName set it to 10, which ends the wrong state in the original. Not done from the proposal: skipping `LoadCrewFile` for the other profiles (it reads the current player's folder with the other profile's patrol index; with a missing file it resets the crew globals, and it could not be shown that a careerless profile does not rely on that reset).

## Menus, torpedo room and other screens

<a id="sh3b-03"></a>
### SH3B-03: Replays saved during a career cannot be played

- **Verdict:** confirmed
- **Where it shows:** The in-mission "save replay" during a career patrol, then Main menu > Replays. Vanilla and GWX (GWX hides the replay page, so in effect vanilla only); single player; every career replay.
- **Today (bugged):** The replay is listed on the Replays page, but pressing Play does nothing. The replay is stored without the mission copy that the Replays page needs, and its start-date file is written into the patrol's save folder, where the Replays page never looks.
- **With the fix:** The start-date file is stored next to the replay and the Replays page recognises it as a career replay, so Play starts it.
- **Side effects / risks:** Playback of career replays has never worked in the released game, so whether a career replay then plays back correctly (start date, boat, career state) is untested; that is why the switch is off by default. Replays saved before the fix, or with the switch off, stay unplayable (their date file is in the patrol folder). Saves: no save game is touched; the replay gets one more file (name.dte) in the Replays folder instead of the patrol folder, no format change. Multiplayer: not applicable (career replays).
- **Switch:** `[Stability] CareerReplayPlayback`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageSaveInGame.cpp:421-431 (career arm calls SaveReplay(false): command 0x130 writes .rep/.psc/.nop into <data>/Replays, no .msf; the .dte goes to m_saveDir = <player>/<patrol>). PageReplay LoadList: data/Replays entries are type 0 (need <name>.msf); type 1 (.dte) is only searched in GetPlayerPath() and in subfolders matching "*.rep". Type 0 Play: IMissionWriter::Write(<name>.msf, mission.mis) is the multiplayer DLL's file copy (CReplayConverter::ConvertFile, Replay.cpp:866), which returns 1 for a missing source, so Play just breaks (and leaves the master in replay mode, SH3B-04). This settles the entry's open question: Play does nothing.

<a id="sh3b-10"></a>
### SH3B-10: Deleting a save: the warning "all later saves will be deleted" is shown even when there are none

- **Verdict:** milder than the entry
- **Where it shows:** Load career page > Delete. Vanilla and GWX; single player; every delete except in a career whose list has only one line.
- **Today (bugged):** The stronger warning "Deleting this game save will delete all saves related with it, after this entry" is shown for almost every delete, including the last save or patrol in the list, where nothing after it is removed. The plain "Delete game save?" question practically never appears. The player is never warned too little.
- **With the fix:** The plain question is shown when the selected line is the last one; the strong warning remains for all other lines.
- **Side effects / risks:** Text only; what is deleted does not change. Saves: no change. Multiplayer: not applicable (career page).
- **Switch:** `[Stability] DeleteWarningText`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageLoadCareer.cpp:459 compares e->m_patrol with m_list->m_numItems - 1. With Patrols_0.cfg present (every started career) the list has at least two lines per patrol plus the save lines, so m_patrol < numItems - 1 is true for every line but the single-line case. Strings 1778 (0x6f2) and 1959 (0x7a7) in en_menu.txt. The entry's "player is not warned" is the reverse of what happens. The delete code removes every list line after the selected one, so "is there a line after m_sel" is the right test.

<a id="sh3b-27"></a>
### SH3B-27: Conning-tower tab highlights the wrong tower at career start

- **Verdict:** confirmed
- **Where it shows:** U-boat page > conning tower tab, before the first patrol of a career (until a tower is bought or the boat class is changed). Vanilla and GWX; career.
- **Today (bugged):** The highlighted line is often not the tower the boat really has. Stock examples: VIIC starting 1944-45 highlights tower 6 while tower 7 is fitted; IXB 1944-45 highlights 9 instead of 10; IXC/40 1942-43 highlights 11 instead of 10; VIIC/41, VIIC/42, IXD2/42 and XXI starts highlight nothing (or an arbitrary line).
- **With the fix:** The fitted tower is highlighted.
- **Side effects / risks:** Display only; the fitted tower and its guns are not affected. Saves: no change. Multiplayer: not applicable (career page).
- **Switch:** `[Stability] TowerListHighlight`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageUboat.cpp:574 compares g_subAmmoCfg[cfg].m_guns[towerYear - 1939][0] with each tower. It uses each tower's own introduction year, not the career year, so the entry's fix idea (base m_year[0] instead of 1939) is wrong: simulated with stock and GWX Basic.cfg, it still misses VIIC 1944-45 and IXB 1944-45 and adds negative row indexes (VIIC/41 tower 5, IXC/40 tower 9). Correct fix: highlight GIU()->m_boatType, which SetCampaignDate/UpdateBoatType already set to the year's default (CampaignUtils.cpp:596). Script: scratchpad audit/beh2/tower.py.

<a id="sh3b-28"></a>
### SH3B-28: Loading a career again before its first patrol gives a bought conning tower the wrong guns

- **Verdict:** confirmed
- **Where it shows:** U-boat page and the boat at sea, before the first patrol of a career, when the fitted tower is not the start year's default (a tower bought before the first patrol, then the career is loaded again). Vanilla and GWX; career.
- **Today (bugged):** When the career is loaded again, the gun mounts and their guns are taken from an unrelated tower (picked by the boat's type number instead of the tower). For example, a VIIC with tower 8 (no deck gun) gets the VIIB tower's deck gun and a single 20 mm, and loses its 37 mm and twin 20 mm mounts. A Type IX can get the VII's deck gun.
- **With the fix:** The guns and mounts of the fitted tower are used, as when the tower was bought.
- **Side effects / risks:** None known; it only applies before the first patrol. Saves: the mounts and guns saved with the career before its first patrol are the fitted tower's (values; no format change). Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] TowerDefaultGuns`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** ResetGuns PageUboat.cpp:2026-2029 and SetupBoat 2376-2385 index m_boatDefs[cfg] (cfg = g_subAmmoCfg index 0..10) instead of [GIU()->m_boatType] (BuyBoat 2524). The branch runs only when m_boatType != the year's default and m_curPatrol == 0. A new career gets the default tower from SetCampaignDate, so the trigger is InitBoat on load-career/continue of a career that has not sailed yet (PageCareerNew.cpp:105-121, PageLoadCareer.cpp:648-715) after a tower purchase.

<a id="sh3b-29"></a>
### SH3B-29: Buying a flak gun that goes on both flak mounts can push renown below zero

- **Verdict:** confirmed
- **Where it shows:** U-boat page > guns tab, buying a flak gun for the first flak mount when the tower has a second flak mount. Vanilla and GWX; career.
- **Today (bugged):** The gun goes on both flak mounts and is paid twice, but the game only checks that you can pay once. With too little renown the purchase still goes through and the renown goes negative.
- **With the fix:** The purchase is refused ("not enough renown") unless you can pay for both guns.
- **Side effects / risks:** The double charge itself (two guns, two prices) looks intended and stays. Saves: nothing changes in old careers (negative renown from earlier purchases stays); a refused purchase simply leaves renown and guns as they were. Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] FlakPairRenownCheck`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageUboat.cpp:1328-1343 InstallGun: one test against cost, then two deductions when slot == 2 and m_equip[3] >= -1. An explicit purchase for slot 3 (A02) installs and charges once. Docs: uboat-upgrades-equipment.md tab 2.

<a id="sh3b-30"></a>
### SH3B-30: The boat's emblem is changed even when its purchase is refused for lack of renown

- **Verdict:** confirmed
- **Where it shows:** U-boat page > coatings/emblem tab. Vanilla and GWX; career.
- **Today (bugged):** After confirming an emblem purchase without enough renown, the game says "not enough renown", but the new emblem is already set. It shows on the page, on the boat at sea, and is saved with the career. No renown is taken.
- **With the fix:** The renown is checked first; a refused purchase leaves the old emblem.
- **Side effects / risks:** Closes a free-emblem exploit. Saves: a refused purchase no longer changes the emblem saved with the career; emblems already changed this way stay. No format change. Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] EmblemRenownCheck`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** InstallEquip PageUboat.cpp:1378-1388: sprintf into GIU()->m_e0[0] and ShowEmblem before the renown test. m_e0[0] is written to PLAYER_SUBMARINE E01 (CampaignUtils.cpp:375) and into the career record (CareerUtils.cpp:1137). m_1d9eb8[2] (the list's "installed" mark) is not updated, so the list still marks the old emblem.

<a id="sh3b-32"></a>
### SH3B-32: Fitting the snorkel takes no refit time instead of the engine group's days

- **Verdict:** milder than the entry
- **Where it shows:** U-boat page > equipment tab, buying the snorkel. Vanilla and GWX; career.
- **Today (bugged):** The snorkel itself is installed correctly with stock and GWX data. Its refit time, however, is read from the wrong place (an equipment group that does not exist), so it is not the 3 days that the engine group defines; the value is not defined, probably 0 days (the snorkel is fitted at once).
- **With the fix:** The snorkel takes the engine group's refit time (3 days in stock and GWX). The snorkel item is also recognised by its name, which only matters for mods with more engine items.
- **Side effects / risks:** The snorkel refit becomes a few days slower than players are used to. Saves: the career date moves on by those refit days (a value; no format change). Multiplayer: not applicable (careers are single player).
- **Switch:** `[Stability] SnorkelRefitTime`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** EQUIP0 order is GW, MAN, Snorkel (stock: VII/IX get all three, XXI only the snorkel, so index 2 or the index-0 fallback); GWX: VII [GW, SNK], IX/XXI [MAN, SNK], so the index-1 fallback hits. BuyEquip PageUboat.cpp:2285 uses m_equipCfg[7].m_daysSpent, but m_equipCfg has 7 entries (GameShared.h:447; gameinfo.cpp:4429 loads cnt < 7), so it reads past the table (career +0x21aaec, BuyEquip 0x0045e662, re-checked in the binary 2026-11-30; an earlier version said +0x21a9ec), in the gap after m_equipCfg that sh3.exe never writes: value unknown, probably 0. The price comes correctly from group 0. As implemented: the snorkel item is also found by its name (string 0x4ee); the "third item" guess is the fallback. Second audit, A2-B-06: no compare when string 0x4ee is missing from the menu file (PageUboat.cpp:2318).

<a id="sh3b-33"></a>
### SH3B-33: The boat-class info box shows the VIIC's name, data and price for VIIC/41 and VIIC/42

- **Verdict:** confirmed
- **Where it shows:** U-boat page > boat class tab, clicking VIIC/41 or VIIC/42. Vanilla and GWX (late-war careers); career.
- **Today (bugged):** The info box shows the VIIC's name, specification text and price for VIIC/41 and VIIC/42. Buying uses the right class and price.
- **With the fix:** The info box shows the real VIIC/41 and VIIC/42 name, specifications (759 t / 999 t) and price.
- **Side effects / risks:** Display only. Saves: no change. Multiplayer: not applicable (career page).
- **Switch:** `[Stability] BoatInfoVariant`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** PageUboat.cpp:3165-3174 compares the first four characters ("VIIC") with "C/41"/"C/42"; SwitchCampaign compares at +3. The IX branch is right (+2). Strings 853/854/855 differ. Class names Name0..3 "VIIB, VIIC, VIIC/41, VIIC/42" in both Basic.cfg files.

<a id="sh3b-37"></a>
### SH3B-37: Torpedo page "extra reserves" caption disappears after viewing a Type II

- **Verdict:** milder than the entry
- **Where it shows:** Torpedo loadout page (in port and at sea), after a Type II (or XXI) boat has been shown once since the game was started, e.g. a career that moves from a Type II to a VII. Vanilla and GWX.
- **Today (bugged):** The "extra reserves" caption above the two extra fore reserve slots stays hidden on later VII/IX boats until the game is restarted. The slots themselves are shown normally.
- **With the fix:** The caption reappears on boats with extra reserves.
- **Side effects / risks:** Display only. Saves: no change. Multiplayer: display on your own machine only.
- **Switch:** `[Stability] ExtraReservesCaption`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** m_210[5] = item 0x40040020 "extra reserves" (static text, string 621, menu_1024_768.ini). The stray m_210[6] write hides m_228[0] (aft external slot frame 0), but the aft-external loop right after sets it visible again on every stock boat with extras (VII 1, IX 1-4 aft externals), so the entry's "slot frame 0 hidden" does not show.

<a id="ga-01"></a>
### GA-01: The default action "Engage target!" for a spotted contact never makes the gun crew engage

- **Verdict:** confirmed
- **Where it shows:** The crew's "WARSHIP/MERCHANT/SUBMARINE/AIRCRAFT SPOTTED!" prompt at sea, when "Set as default action" is ticked together with "Engage target!". Vanilla and GWX; single player and multiplayer; every later contact of that type.
- **Today (bugged):** From then on the prompt no longer appears for that contact type (the default is taken), but the default "engage" does nothing: the deck or flak crew is not ordered to man the gun and fire. Choosing "Engage target!" by hand each time works, and so do the "Dive" and "Maintain orders" defaults.
- **With the fix:** The default engage order is given for the new contact, as when it is chosen by hand: the matching gun crew mans the gun, fires at will and aims at that contact.
- **Side effects / risks:** Players who ticked the default long ago (it is stored in the gameplay settings) will suddenly see their gun crews engage every contact of that type, including warships and aircraft, which can give the boat away. It does what the option says. Saves: no change (the default action was already stored in the settings). Multiplayer: it gives the same order to your own boat's gun crew that the button gives by hand; nothing new is sent; each player can set the switch as he likes (not tested in a session).
- **Switch:** `[Stability] AutoEngageDefault`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** OpenCrewMenu PageLayout.cpp:1192-1194 calls OnCrewEvent(m_nAutoTargeting[cat]) before m_5c8 = unit; OnCrewEvent(2) sends 0x20111 (CMD_WA_Engage_target) with m_5c8 == 0 (cleared by CloseCrewMenu), and SubCmd::ManGun(NULL) returns at once. Button texts: 2670 "Engage target!", 2671 "Maintain current orders!", 2672 "Dive to periscope depth!", 2678 "Set as default action".

<a id="ga-02"></a>
### GA-02: Port torpedo loadout: some drag-and-drop swaps start the patrol with other torpedoes than the screen shows

- **Verdict:** worse than the entry
- **Where it shows:** U-boat page > torpedo tab in port, Type VII and IX (boats with external containers). Vanilla and GWX; career only (not at sea, not single missions).
- **Today (bugged):** The screen always shows the swap correctly, but in some cases the game records it for the wrong slot. The patrol then starts with a loadout that differs from the screen: a fore-room torpedo changes type, one type is duplicated and another lost. This happens when you: - drag a fore external container torpedo onto a fore external container, including dropping it back on its own place; - drag a fore external container torpedo onto an aft external container; - drag an aft external container torpedo onto an aft external container (again including its own place), onto a fore external container, or onto a fore-room slot or fore tube; - drag an aft-room reserve or an aft tube torpedo onto a fore external container. In each case a fore-room slot (counted from the first one) silently takes the moved type, and the container keeps its old type for the patrol.
- **With the fix:** Every swap is recorded where it is shown; the patrol starts with exactly the loadout on screen.
- **Side effects / risks:** None for balance; the loadout simply matches the screen. Saves: the torpedo loadout stored with the career now equals the screen (values; no format change). Multiplayer: not applicable (career only).
- **Switch:** `[Stability] PortTorpedoSwapRecord`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** checked every listed branch against sh3.exe 0x40e610 with capstone (m_28 = esi+0x130, so m_28[x+12] is +0x160, [x+4] +0x140, [x+35] +0x1bc; m_2c4 +0x2c4, m_2c4[h+4] +0x2d4): - :1258 (rack k 4..11 -> m_2c4[h+4], HomeHitTubeAft(0, m_d0)): 0x40f97f / 0x40fa71, stores m_28[h+12]. Confirmed. - :1286 (k 4..11 -> m_2c4[h], HomeHitTube(0, m_dc)): 0x40fa5d / 0x40fa71. Confirmed. - :1317-1318 (k 0..3 -> m_2c4[h]): 0x40fccd [k+12], then 0x40fa64 -> 0x40fa71 [h+12]. Confirmed. - :1331-1332 (k 0..3 -> m_2c4[h+4]): 0x40fd66 [k+12], 0x40fa71 [h+12]. Confirmed. - :1346 (k 0..3 -> m_2f4[h]): 0x40fdf5 [h+12] (right), 0x40fe09 [k+12] (wrong). Confirmed. - :1497-1504 (fore tube -> m_2c4[h+4], second HomeHitTubeAft): present at 0x40f57a / 0x40f5fd, but it repeats the earlier identical test HomeHitTubeAft(0, m_d0) (0x40f519, which stores [h+4] correctly at 0x40f2e4), so it is DEAD code: never reached. - :1602 (aft reserve k 2..3 -> m_2c4[h+4], HomeHitTubeAft(0, m_d0)): 0x40ec30 -> 0x40efb3 -> 0x40ece4 / 0x40ecea [h+12]. Confirmed. - :1693 (aft tube k 0..1 -> m_2c4[h+4], HomeHitTubeAft(0, 0x11)): 0x40ef8e -> 0x40ece4 / 0x40ecea [h+12]. Confirmed. Why "worse": the chain for a fore external (k 4..11) tests HomeHitTubeAft(0, m_d0), whose range covers the fore external homes (h + 4 = 4..9), so a drop on the container's own home is a "swap with itself" that writes the container's type into fore-room slot k - 4 (VII: slot 0). The same holds for an aft external dropped on its own home (HomeHitTube(0, m_dc) -> m_28[k+12]). Not verified whether a plain click without mouse movement already sends the drag-start message 0xaaaa001e. InitRoom reads m_28 at patrol start (UpdateRoom returns early while boat and year are unchanged). Type II and XXI have no external containers and are not affected.

<a id="ga-03"></a>
### GA-03: At sea, dragging an aft reserve torpedo into a Type IX aft tube can load the other reserve

- **Verdict:** confirmed
- **Where it shows:** Torpedo page at sea, manual reloading of the aft tubes on a Type IX (2 aft tubes, 2 aft reserves). Vanilla and GWX; single player and multiplayer. Type VII (1 + 1) is not affected; II and XXI have no aft tubes.
- **Today (bugged):** The game loads the reserve that has the same number as the target tube, not the reserve you dragged. Dragging the second reserve into the second tube works by coincidence. Dragging it into the first tube loads the first reserve instead; if that one is empty, nothing happens. With two different torpedo types in the aft room, the wrong type goes into the tube.
- **With the fix:** The dragged reserve goes into the tube it was dropped on.
- **Side effects / risks:** None. Saves: no change. Multiplayer: the reload order for your own boat names the reserve you dragged; it is an ordinary order like any other, nothing new is sent, and each player can set the switch as he likes.
- **Switch:** `[Stability] AftReloadDragSlot`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Checked in sh3.exe 0x40eb38-0x40eb9c: HitReserveAt(x, y, 0, m_d4), then LoadTube(m_e4 + h, h) (vf 0x78). wpn_SubTorpedoSys::vf30 (SubTorpedoSys.cpp:603) takes the second argument as the bank slot; the fore case passes m_6f8 (the dragged slot). The m_d4 vs m_e0 bound is equal on every stock and GWX boat (VII 1/1, IX 2/2), so it only matters for mods. In the page's numbering the tubes and reserves are 0 and 1 ("tube 0" = the first aft tube). Second audit: ok (m_6f8 - 2 is 0..1 in this branch; the tube test is bounded by m_e0); the LoadTube order is an ordinary logged command in single player and multiplayer.

<a id="ga-04"></a>
### GA-04: Damaged torpedo room: the tube pictures do not switch to "damaged" on Type II, VII and IX

- **Verdict:** confirmed
- **Where it shows:** Torpedo page at sea, while a torpedo room is more than 60% damaged. Type II, VII and IX; vanilla and GWX; rare.
- **Today (bugged):** On the Type II, VII and IX the fore tube pictures are not changed to the "damaged" placeholder at all. The aft tube pictures switch to a placeholder, but its variant is chosen from an unused fore-room slot instead of the tube's own torpedo. It works fully only on the Type XXI.
- **With the fix:** Fore and aft tubes show the placeholder that belongs to their own torpedo, on every boat. This is not only a picture: while the fore room of a II / VII / IX is more than 60% damaged, an empty fore tube shows the placeholder too, you cannot drag a reserve torpedo into it, and the page lets you drag the empty tube's picture out (an "unload" of an empty tube). The aft tubes, and all tubes of the XXI, have always behaved like this.
- **Side effects / risks:** Changes manual reloading, not only the display (second audit, A2-B-04). In the original, a reload you order by hand for a II / VII / IX fore tube while the room is damaged is accepted and simply waits until the damage is repaired below 60%; with the fix the page refuses it and you must give the order again after the repair. Because of that the switch is off by default (the user, 2026-11-27) until it is decided whether the page should block reloads on every boat or only change the pictures. Saves: no change. Multiplayer: your own torpedo page only; nothing new is sent.
- **Switch:** `[Stability] DamagedRoomTubeIcons`, default 0 (the user's decision, 2026-11-27, until the open question of this entry is decided). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Checked sh3.exe 0x40e2ac-0x40e348: the fore loop is ecx = 0x11 .. [esi+0x1d0] (m_c4[1] = ForeResIntern + Extra + ForeTubes = 5 on IIA/IID, 10 on VII/IX, 23 on XXI; so the Type II fore tubes are affected too, re-checked 2026-11-30); the aft loop reads [esi + (m_c4[1] + i)*4 + 0x160] = m_28[m_c4[1] + i + 12]. Condition: the room's +0x50 flag and *m_groups[n].m_14 > 0.6; m_14 is the bank's "room damage" pointer (SubTorpedoSys.cpp:270-276). Second audit, A2-B-04 (PageTorpedo.cpp:1012-1013 the fix, :1378 "m_2f4[h]->m_current == 13", :731-739 IsFull): the page uses the icon frame as the tube state (13 = empty); the fix sets every fore tube icon to the placeholder frame 11 / 12 each frame, also for an empty tube (no "!= 13" test, unlike the rack loops above it), so LoadTube (needs frame 13) is not sent and IsFull is false for the empty tube (UnloadTube can be sent for it). The simulation is less strict: SH3Sim accepts a load order in a damaged room (SubTorpedoSys.cpp vf30 has no damage test) and pauses its progress while the damage is above 0.6 (Reload). Open question for the user: the page's reload block on every boat, or display only (keep frame 13 for empty tubes, the simulation's rule).

<a id="ui-34"></a>
### UI-34: Mods: a ship name of 32 or more characters is garbled on the periscope

- **Verdict:** confirmed
- **Where it shows:** The target's name in the periscope / UZO view. Mods only (ship classes whose display name is 32 characters or longer); single player and multiplayer.
- **Today (bugged):** With stock and GWX names nothing happens (the longest is 25 characters). A mod name of 32 or more characters shows as its first 32 characters followed by the range text, or spills into the range field.
- **With the fix:** Long names are cut at 31 characters.
- **Side effects / risks:** None. Saves: no change. Multiplayer: display on your own machine only.
- **Switch:** `[Stability] PeriscopeNameLength`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** checked all DisplayName= values in the stock and GWX Roster: maximum 25, none >= 32. UpdateDisplay PeriscopeView.cpp:600; which neighbour slots get rewritten depends on m_1c4 (edit mode).

<a id="ui-39"></a>
### UI-39: Single missions: the boat list preselects the wrong VIIC / IXC variant; double spaces in boat names

- **Verdict:** worse than the entry
- **Where it shows:** The boat list of the Single Missions page (vanilla and GWX; the preselected boat is the one you sail if you do not change it). The multiplayer session's boat list has no preselection, only the double spaces.
- **Today (bugged):** A mission written for a Type VIIC preselects the VIIC/41 (1942) or VIIC/42 (1943 on) entry, and an IXC mission preselects IXC/40 from that boat's first year on. Pressing Start without looking plays the mission in that variant. From the second year on, the entries for IIA, IID, IXB, IXC, IXC/40 and XXI read with a double space ("IIA  (1940)").
- **With the fix:** The boat named in the mission is preselected, and all names have single spaces.
- **Side effects / risks:** Changes which boat a stock VIIC / IXC single mission starts with by default (back to what the mission names). GWX's own VIIC/41 class already matches correctly. Saves: no change. Multiplayer: only the double spaces in your own boat list; nothing else changes.
- **Switch:** `[Stability] MissionBoatPreselect`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** MapTools.cpp:142-182 CSubTypeList::Fill: strncmp(unit class, "SSType<name>", strlen(unit class)) with last-match-wins. Stock player boat classes: SSTypeIIA/IID/IXB/IXC/IXD2/VIIB/VIIC/XXI (no separate /41, /42, /40); GWX adds SSTypeVIIC/41. PageNetSession.cpp:617 calls Fill(list, 0), so the unit is NULL and there is no MP preselection. PageSingleMission.cpp:145/185-190 takes the boat from the selected entry. A plain strcmpi fix also needs the name cut fixed: after the cut, 3-letter names keep a trailing space ("SSTypeIIA ").

<a id="a3-g1-08"></a>
<a id="a3-fixrealismescape"></a>
### A3-G1-08: Realism page: Escape keeps the changes that "Back" throws away

- **Verdict:** confirmed by reading the v1.3 source (= the original); new in audit 3.
- **Where it shows:** The realism (gameplay settings) page opened from the career office or the single-mission page, when you change options and leave with the Escape key. Vanilla and GWX, single player.
- **Today (bugged):** The page has "Accept" (asks "Are you sure?" and saves) and "Back" (discards). Escape leaves the page like "Back", but the options you ticked stay in force for the next mission, and they count for the renown percentage, although they were never confirmed and are not written to the settings file. After a restart the old settings are back.
- **With the fix:** Escape discards unconfirmed changes exactly as "Back" does.
- **Side effects / risks:** A player who used Escape as a quick "apply for this session" must now press "Accept". Not run in the game. Saves: nothing is written differently. Multiplayer: no effect on other players (the page is opened from the career and single-mission screens; the multiplayer settings path is unchanged).
- **Switch:** `[Stability] FixRealismEscape`, default 1 (the user's decision; the verifier suggested 1). 1 = Escape discards; 0 = Escape keeps the changes for the session.
- **Developer notes:** PageGameplaySettings.cpp: the check boxes write `GameplayC()->m_switch[]` live (0xaaaa0005); "Back" calls `LoadCurrentSettings()` then `Open(m_escPage)`; Escape is handled in `MenuPage::Action` (menubase/menucontrols.cpp: `Open(m_escPage, 0)`) with no call into the page. Fix: `CPageGameplaySettings::Action` notes `m_escPage && m_released[VK_ESCAPE]` before calling `MenuPage::Action` and reloads the settings after it only when the base class really took the Escape branch (MenuPage::Action cleared the released-Escape flag `m_released[VK_ESCAPE]`; it does not while `m_delay` runs; an earlier version said "m_escPage was cleared", same effect). `PostEvent(1, 0x15)` only reaches the event sink (sounds / log). Open suspicion (review.md): a child control that consumed Escape without leaving the page would also trigger the revert; none was found on this page. Sources: audit3/game_sh3.md, verification.md 4.2, fixes_sh3.md.

<a id="a3-g1-10"></a>
<a id="a3-fixfastsecondclick"></a>
### A3-G1-10: The second of two quick mouse clicks on the same spot is ignored

- **Verdict:** confirmed (the mechanism, by reading; sh3.exe was byte-identical at v1.3); partly intended: the double click is a designed gesture on some controls; new in audit 3. The fix has never been tried in the game.
- **Where it shows:** Every menu and in-game screen: buttons, dials, the navigation map. Vanilla and GWX, single and multiplayer, always, when you click twice quickly on the same spot (within the Windows double-click time).
- **Today (bugged):** Windows reports the second click of a fast pair as a "double click", and the game uses that only for a few special gestures (double-clicking a crew slot in the barracks, double-clicking a line in the U-boat page's equipment lists). Everywhere else the second click is simply lost: clicking a "+" button or a dial twice quickly acts once. Players know this as "click slowly".
- **With the fix:** A second quick click that no control used as a double click counts as a normal click, one frame later. The barracks and U-boat page double clicks work as before.
- **Side effects / risks:** A double click on a tick box now toggles it twice. A double click on a button that closes a box puts the second click on whatever lies under the mouse afterwards. Controls that listen for a double click on other pages also get the second click. Known open defect (A3-REV-03): with this switch and FixOneFrameClick both on, a double click that falls entirely into one very long frame still gives only one click (better than the original, which gives none). Saves: nothing is written differently. Multiplayer: affects only your own mouse input.
- **Switch:** `[Stability] FixFastSecondClick`, default 0 (the user's decision, following the verifier: on only after the barracks and U-boat pages have been tried by hand, because the double click is a designed gesture there; the fix round had set 1, corrected to 0). 1 = the second quick click counts; 0 = the original behaviour.
- **Developer notes:** Window.cpp registers the class with CS_DBLCLKS; Main.cpp maps WM_LBUTTONDBLCLK to `SetKey(6, 1.0f)` only, and the only source of menu clicks is a rising `keys[1]` (menubase/menumanagers.cpp). Readers of the double-click slot `keys[6]`: four, all in menubase/menucontrols.cpp, three through the raw offset `sInput::Input + 0x41c`: MenuStatBmpArray with m_wheel (barracks crew slots) and MenuCheckBox with m_134 and MenuListBox with m_158, all sending 0xaaaa0023 (handled only by PageBarracks and PageUboat), and MenuHorizListBox (its arrows take the double click as a click already). Fix (not the form verification.md proposed, which needed a menubase change): input.cpp remembers the WM_LBUTTONDBLCLK (`s_stabDblPending`); the two pages' 0xaaaa0023 handlers and a horizontal list under the mouse (Game.cpp:1409) call `StabDoubleClickConsumed()`; otherwise `StabInputFrameStart` (Main.cpp:170) starts the next frame with a left press, released one frame later unless the button is still held. `StabInputReset` on a focus change. CS_DBLCLKS and menubase are untouched. A3-REV-03 (review.md, confirmed by reading, not fixed in the code as of this writing): the pending double click sets `keys[1]` in the same call that applies FixOneFrameClick's deferred release, after the prevKeys copy, so the frame sees no edge. Sources: audit3/game_sh3.md, verification.md 4.2 and 3.2, fixes_sh3.md (line 352: default 0), review.md.

<a id="a3-g1-11"></a>
<a id="a3-fixoneframeclick"></a>
### A3-G1-11: Very short clicks and key presses are lost when the game runs slowly

- **Verdict:** confirmed for the mechanism (by reading); how often it happens is unsettled (needs a run at a low frame rate); new in audit 3.
- **Where it shows:** Everywhere, mouse buttons and keyboard, when one frame takes longer than your click or key press: roughly below 12 frames per second, for example at high time compression or during a loading hitch. Vanilla and GWX, single and multiplayer.
- **Today (bugged):** The game looks at the mouse buttons and keys once per frame. If you press and release within the same frame, the game sees nothing and the click or key press does nothing. Players know this as "hold the key down at high time compression".
- **With the fix:** A press is kept until the game has seen it; the release follows one frame later. Short clicks and key presses always register.
- **Side effects / risks:** The release of a key can be seen one frame late (when its auto-repeat falls into the same frame). Nothing else changes; at normal frame rates there is no difference. The loss rate of the original was not measured. See A3-G1-10 for a known gap when both switches are on. Saves: nothing is written differently. Multiplayer: affects only your own input.
- **Switch:** `[Stability] FixOneFrameClick`, default 1 (the user's decision; the verifier suggested 1). 1 = short presses are kept for one frame; 0 = the original sampling.
- **Developer notes:** Main.cpp DoFrame copies `keys` to `prevKeys` and then pumps the messages; MainWndProc writes `keys[]` directly (SetKey is a plain store) and every consumer samples the level once per frame (CMenuInput::Update, Game.cpp, Main.cpp); there is no other input source (no DirectInput; GetAsyncKeyState only for the Alt keys). Fix in input.cpp: `SetKey(key, 1)` marks the key (`s_stabDown`); a `SetKey(key, 0)` for a marked key is deferred (`s_stabUp`) and applied by `StabInputFrameStart` at the start of the next frame, after the prevKeys copy, so both edges are seen; a new press cancels a waiting release; nothing is marked with the switches off. Sources: audit3/game_sh3.md, verification.md 4.2, fixes_sh3.md, review.md (A3-REV-03).

<a id="a3-g1-35"></a>
<a id="a3-g1-41"></a>
<a id="a3-fixcoatingdisplay"></a>
### A3-G1-35: U-boat page: hull coatings show a price that is not the price charged, and the wrong coating is highlighted

- **Verdict:** confirmed in the source of the original (audit 3 verification); new in audit 3. Two display slips of the same list, fixed by one switch (A3-G1-35: the price; A3-G1-41: the highlighted row). Both show with the stock data.
- **Where it shows:** Career, in port, U-boat page, the special equipment tab with the hull coatings (Alberich, Alberich improved, Tarnmatte). Vanilla and GWX, single player. The price part from January 1944 on, the highlight part from February 1944 on (before that only one coating is on offer and it is shown correctly).
- **Today (bugged):** The renown price written under a coating is taken from the wrong place in the price table. With the stock data "Alberich improved" is shown at 1500 but costs 2000, and "Tarnmatte" is shown at 2000 but costs 1500. The amount taken from your renown is the correct one from Basic.cfg; only the number on the screen is wrong. Also, when you open the coating list, the highlighted line (and the description beside it) is not the coating your boat has: with "Alberich improved" fitted the list highlights plain "Alberich", and the line can also follow whichever emblem you last chose.
- **With the fix:** The price shown is the price you pay. The list opens with the fitted coating highlighted and described.
- **Side effects / risks:** Display only. What is charged, what can be bought and the "already installed" test are unchanged. Saves: no change; nothing is written differently and careers load the same with the switch on or off and in the original game. Multiplayer: not applicable (career, in port, single player only).
- **Switch:** `[Stability] FixCoatingDisplay`, default 1 (the user's decision, following the verifier's suggestion: a pure display correction). 1 = the charged price is shown and the fitted coating is highlighted; 0 = the original display (swapped prices, highlight from the emblem index).
- **Developer notes:** SH3/Pages/PageUboat.cpp. A3-G1-35: ShowEquipInfo(group, i) printed `GIU()->m_special[i].m_renown[group]`; InstallEquip charges `m_special[g].m_renown[sel]` and the loader (game/gameinfo.cpp, `[SPECIAL<n>] Renown<i>`) fills `[group].m_renown[item]`, so the display had the indices swapped; fixed at :1232-1233. Stock Basic.cfg: [SPECIAL0] Renown0=1000 (Alberich, 1941-08), Renown1=2000 (AlberichImproved, 1944-02); [SPECIAL1] Renown0=1500 (Tarnmatte, 1944-01). A3-G1-41: the list fill did `m_list2->SetSelection(GIU()->m_1d9eb8[2])` (the emblem index) for every group; for the coating groups (sel < 2) the fix selects the row whose `m_be4[sel]` item type equals the installed type id `m_1d9eb8[sel]` (:3495-3501); when none matches the original choice stays; the emblem group is unchanged. Verified by reading the v1.3 source (byte-identical to 1.4b) and the stock data; not run in the game.

<a id="a3-g1-36"></a>
<a id="a3-fixtorpedostockreroll"></a>
### A3-G1-36: U-boat page: the base's torpedo stock is rolled again every time the torpedo tab is clicked

- **Verdict:** confirmed in the source of the original (audit 3 verification); new in audit 3. The fix exists but is off by default.
- **Where it shows:** Career, in port, U-boat page, torpedo tab: the list of torpedo types the base has in store, with how many of each. Vanilla and GWX, single player, every stay in port.
- **Today (bugged):** The base's stock is random within limits set per flotilla and year (Flotilla.cfg, for example 0 to 5 of a rare type). The game draws these numbers again every time you click the torpedo tab. A type that was sold out, or not there at all, can be there after you click another tab and come back; the amount you already bought is forgotten. So the supply limit does not limit anything: you can click until the base "has" the torpedoes you want. Many players know this and use it.
- **With the fix:** The stock is drawn once per stay in port. It is drawn again only when a new patrol number, a transfer to another flotilla or a new month begins (so torpedo types that come into service during a long refit still appear). What you buy stays deducted. The stock is not stored in the career: after a restart of the game or after loading the career it is drawn fresh once, as before.
- **Side effects / risks:** With the fix on, rare torpedoes are as scarce as Flotilla.cfg says; this makes the game harder for players who rely on re-clicking, which is why it is off by default. Saves: no change; nothing is written to the career, and a career can be moved freely between the switch on, off and the original game. Multiplayer: not applicable (career, in port, single player only).
- **Switch:** `[Stability] FixTorpedoStockReroll`, default 0 (the user's decision, 2026-11-27: players know and use this exploit; the verifier had suggested 1). 1 = one draw per stay in port; 0 = the original behaviour, a new draw at every click on the torpedo tab.
- **Developer notes:** SH3/Pages/PageUboat.cpp. Message, tab 3, called `FillTorpedoStock(); FillItemList();` on every tab click; FillTorpedoStock clears m_items and draws `(int)RandomRange(m_t[0][t], m_t[1][t])` per type (types drawn at 0 are left out). The counts live only in m_items (decremented in LoadTorpedo); no career field holds them. Fix: `s_stabStockKey[3]` = (m_curPatrol, current flotilla id, year * 12 + month), set in FillTorpedoStock (:1876-1878); tab 3 (:2942-2948) calls FillTorpedoStock only when the key differs, else only FillItemList. InitBoat (career start / load) still draws. The verifier suggested keying on the patrol number only; the fix agent added flotilla and month (fixes_sh3.md). Stock Flotilla.cfg: 422 `T<n>_` lines, all real ranges. Not run in the game.

<a id="a3-g1-37"></a>
<a id="a3-fixtorpedostocklines"></a>
### A3-G1-37: U-boat page: a line of the base's torpedo stock can show another torpedo type's name and count

- **Verdict:** confirmed in the source of the original, and the stock data triggers it (audit 3 verification); new in audit 3. The verifier called it "category A in substance" (text only); it has its own switch because the visible text changes.
- **Where it shows:** Career, in port, U-boat page, torpedo tab: the stock list of the base, right after you load a torpedo from it. Vanilla and GWX, single player. It needs a stock list in which a torpedo type is missing in the middle (a type not yet in service or drawn at zero): with the stock data for example June to September 1942, and later whenever a type comes up with zero pieces.
- **Today (bugged):** After you take a torpedo from the stock, the line of a different type can change its text to the name and remaining count of the type you just took (for example the "T III" line then reads "T II 3"). The stock itself is still right: clicking the mislabelled line buys, and charges for, the type that line really stands for, not the type its text names. The labels are right again when the list is rebuilt (leave the tab and come back).
- **With the fix:** Every stock line keeps its own type's name and count after a purchase.
- **Side effects / risks:** Display only; what is bought and charged does not change. Saves: no change. Multiplayer: not applicable (career, in port, single player only).
- **Switch:** `[Stability] FixTorpedoStockLines`, default 1 (the user's decision; the fix agent gave it its own switch instead of treating it as category A). 1 = each line keeps its own text; 0 = the original behaviour.
- **Developer notes:** SH3/Pages/PageUboat.cpp. The list box (control 0x700000a, menu ini `AllocationType=0`) stores the pointer it is given, not a copy. FillItemList wrote the line of row i into `m_itemLines[i]` (index = row), LoadTorpedo rewrites `m_itemLines[e->m_str]` (index = torpedo type). When rows and types differ (a gap in the list), LoadTorpedo overwrites the buffer another row points at. Fix (:1856-1860): FillItemList indexes by torpedo type as well (types 0..15, the buffer has 16 rows). Stock trigger traced in verification.md 4.4: rows T I / T II / T III are buffers 0 / 1 / 2 for types 0 / 2 / 3. Not run in the game.

<a id="a3-g1-38"></a>
<a id="a3-keepprepatrolpurchases"></a>
### A3-G1-38: Equipment bought before the first patrol is lost when the career is loaded again, but the renown stays spent

- **Verdict:** confirmed, but different from the report (audit 3 verification): the developers knew that changes made before the first patrol are not kept, and the game asks "Must start a patrol for saving your changes. You want to quit?". What the game does not say is that the renown you paid stays spent. New in audit 3.
- **Where it shows:** A new career, in port before the first patrol. You buy equipment, guns or a conning tower with your starting renown (500 in the stock game), leave the career (main menu or quit) and later continue or load it. Vanilla and GWX, single player.
- **Today (bugged):** When the career is loaded again, the boat is reset to the standard fit of its year: everything you bought before the first patrol is gone. Your renown is not reset: it is still the reduced amount. You have paid and have nothing for it. Crew changes are kept.
- **With the fix:** A career loaded before its first patrol comes back with the equipment, guns and tower you bought, and with the renown you had left. The game's question on leaving ("Must start a patrol for saving your changes") still appears; it is then only true for the torpedo loadout (see A3-G1-39).
- **Side effects / risks:** A brand-new career still starts with the standard fit; only loading an existing career is changed. Saves: the files are written exactly as before, but a career saved before its first patrol now LOADS differently: with the equipment stored in it instead of the year's defaults. This also holds for such careers saved by the original game, and for an in-mission save of the first patrol. With the switch off, or in the original game, the same files load the old way (defaults, renown spent). Multiplayer: not applicable (career, single player only).
- **Switch:** `[Stability] KeepPrePatrolPurchases`, default 1 (the user's decision; the user also accepted that an old save loads differently, which the fix rules otherwise forbid). 1 = purchases made before the first patrol are kept on load; 0 = the original behaviour (boat reset to the defaults, renown not refunded).
- **Developer notes:** SH3/Pages/PageUboat.cpp InitBoat: `if (GIU()->m_curPatrol <= 0) { UpdateBoatType(false); ResetCrewSlots(); ResetEquipDefaults(); ResetGuns(); }` ran on every call, also behind LoadCareer, and overwrote m_upgrades[0..11] / m_equip[1..6] that LoadCareer had just restored from record 0 (SaveCareer stores them and the reduced renown). Fix (option 1 of verification.md 4.4): new `InitBoatLoaded()` (:2538-2548, no original) sets `s_stabBoatLoaded` around InitBoat; with the switch on the three resets are skipped then (:2557-2563; UpdateBoatType(false) still runs, it resets nothing). Only the two callers that follow a LoadCareer use it: PageCareerNew.cpp:126 (continue), PageLoadCareer.cpp:656. The other five InitBoat callers (new career etc.) are unchanged. Checked by the fix agent: crew changes survive in both cases (mode 1 loads Crew_Career_<n>0.cfg written by the same SaveCareer); LoadCareer rebuilds m_compCrew itself (gameinfo.cpp). Not followed: on which exits question 1973 (string 0x7b5) appears; the `patrol - 1 == -1` lead at PageCareerNew.cpp. A3-REV-10 (the FUNCTION address annotation sat on the wrapper) is corrected in the comment at :2538. Not run in the game.

<a id="a3-g1-39"></a>
<a id="a3-fixporttorpedoloadout"></a>
### A3-G1-39: In port, the torpedo arrangement you bought is lost after a restart, a museum visit or a year change (the fix adds one key to the career file)

- **Verdict:** confirmed, but different from the report (audit 3 verification): the loss is real, yet the original never writes the in-port arrangement to the career file, so it cannot be fixed without storing something new. New in audit 3. Implemented behind a switch that is off by default because it changes the career file.
- **Where it shows:** Career, in port, the torpedo loadout screen of the U-boat page: which torpedo sits in which tube and reserve place, including torpedoes you bought with renown. Vanilla and GWX, single player.
- **Today (bugged):** The arrangement you make in port lives only in the running program. It is thrown away, and the boat shows the standard loadout of its year again, when you quit and restart the game, when you visit the museum, or when the calendar year changes while you are in port (for example through a refit). The renown you paid for special torpedoes stays spent. Within one session without those events the arrangement survives, also across a trip to the main menu. (Getting the standard loadout after every patrol is normal and stays.)
- **With the fix:** The arrangement of the current stay in port is stored with the career and put back after a restart, a museum visit or a year change. It is put back only when it belongs to the same patrol number and the same boat, and the renown in the career is the amount it was stored with; otherwise you get the standard loadout as before. A change of boat gives the new boat's standard loadout. It is stored whenever the game saves the career (as the renown is): quitting the program straight from the port without leaving the career menu loses both, as before. With the switch on, loading a career always rebuilds the torpedo room; the original could carry an arrangement over from another career of the same boat type and year played in the same session.
- **Side effects / risks:** Not tried in the game. Known inexactness (A3-REV-04, open, no effect found): with the switch on, the forced rebuild after a load can write the year's default loadout into the existing keys `ForeTube..`, `AftTubes..`, `ForeResIntern..` of the career record where a switch-off session would have kept the previous patrol's values; nothing reads those keys back into play (the patrol start overwrites them) and the original does the same after a program start. Saves: THIS FIX CHANGES THE CAREER FILE. With the switch on, one extra key `PortTorpedoLoadout=...` is written into the current patrol's `[CAREER nnn]` section of `data\cfg\Careers\<player>\Careers_0.cfg` every time the career is saved. No other file changes (Careers.cfg, Patrols files, crew files and in-mission saves are as before). The original 1.4b / GWX game, and this build with the switch off, load such a career normally: they ignore the key, keep it in the file when they save, but never update it. A key left stale that way is normally rejected later (other patrol, boat or renown); in a rare case (you rearranged without buying anything in the other game, or the renown happens to match) an older arrangement can come back. Back up your careers before switching this on. Multiplayer: no effect (the fix acts only in a career in port; network games neither write nor read the key).
- **Switch:** `[Stability] FixPortTorpedoLoadout`, default 0 (the user's decision: every fix that changes what a save or career file contains is off by default, like FixLargeMessages and FixSaveWindowMessages; the verifier also suggested off until the save question was decided). 1 = the port arrangement is saved in the career file and restored; 0 = the original behaviour, no extra key is written or read.
- **Developer notes:** Mechanism (verification.md 4.4): the loadout is page state (`m_28[39]` and the slot controls of CPageTorpedo). UpdateRoom rebuilds it from the g_subAmmoCfg defaults whenever `m_8c8` was reset to -1 (constructor, OnClose at LeaveGame, ResetDrag from PageMuseum, new career) or the year index changed. Port edits (CPageUboat::LoadTorpedo, the drop handlers) never write the career arrays m_foreTube / m_aftTubes / m_foreRes* / m_aftRes*, so SaveCareer stores defaults or the previous patrol's start loadout, and no code copies the career arrays back into the page. Fix (fixes_saveset.md), not the verifier's proposal (mirroring into the existing keys would need A3-G1-43 and SH3B-36 and change the values of existing keys): a separate key. SH3/Pages/PageTorpedo.cpp:24-170: a remembered "port arrangement of patrol N" (boat type, version, six slot counts, 39 slot types), StabPortCapture / StabPortApply, StabPortLoadoutGet / Loaded / Reset; UpdateRoom (:308-322, :477-483) acts only for `g_gameMode == 1`; InitRoom (:656-661) remembers what goes to sea. game/gameinfo.cpp: LoadCareer (:2402-2419) parses the key (StabPortParse, :39-87) and hands it to the page; SaveCareerSection (:3040-3054) writes it only for `flag == 0 && idx == m_curPatrol` (the one caller is ::SaveCareer, Careers_0.cfg); SetCrewConfig (:4705) and DeleteCurrentCareer (:5794) forget it. Key form: `PortTorpedoLoadout=1,<renown>,<boat type>,<version>,<aft ext>,<fore ext>,<fore room>,<fore tubes>,<aft tubes>,<aft room>,<39 slot types>` (first value = form number; renown rounded; slot order 0..3 aft external, 4..11 fore external, 12..28 fore room, 29..34 fore tubes, 35..36 aft tubes, 37..38 aft room; -1 = slot not on this boat) or `PortTorpedoLoadout=0` (no arrangement known). Accepted on load only in exactly this form, renown equal to the record's (+-1), same boat type, version and six counts, every used slot a type 0..10. In-mission saves are untouched (CTorpedoNet::Serialize / CGameInfo::Serialize unchanged; a load in game mode 6 / 7 does not call InitRoom). With `PortTorpedoSwapRecord=0` (GA-02 off) the restored page shows m_28, which can differ from what the page showed after some swaps. Review (review.md "FixPortTorpedoLoadout"): off = v1.3 statement for statement; buffers and index ranges checked; A3-REV-04 is the one inexact claim and is not fixed in the code.

<a id="a3-g1-40"></a>
<a id="a3-fixportdropselection"></a>
### A3-G1-40: Port torpedo loadout: after dragging a torpedo, the frame and description show another slot, and the next purchase goes to the old slot

- **Verdict:** confirmed in the source of the original (audit 3 verification); new in audit 3. Minor.
- **Where it shows:** Career, in port, the torpedo loadout screen, right after you drag a torpedo from one place to another. Vanilla and GWX, single player.
- **Today (bugged):** After a drag and drop, the selection frame and the torpedo description are taken from the forward torpedo room whatever you dragged, so they can sit on a different slot than the one you moved (or nothing is shown at all). The slot the game treats as "selected" is still the one you clicked before the drag. If you then buy a torpedo from the base's stock without clicking a slot first, it is loaded into that earlier slot, not the one the frame suggests.
- **With the fix:** After a drag and drop the dragged slot is the selected one: the frame and the description are on it, and a purchase made next goes into it.
- **Side effects / risks:** Only the selection after a drop changes. Players used to buying into the previously clicked slot after a drag must click that slot again. Saves: no change. Multiplayer: not applicable (career, in port, single player only).
- **Switch:** `[Stability] FixPortDropSelection`, default 1 (the user's decision, following the verifier's suggestion). 1 = the dragged slot becomes the selected slot; 0 = the original behaviour.
- **Developer notes:** SH3/Pages/PageTorpedo.cpp, end of case 0xaaaa001d: `ShowInfo(m_258[m_6f8], m_2f4[m_6fc], m_2f4[m_6fc]->m_current)` used the fore room's frame array m_258 and control array m_2f4 for every group, with the group number m_6fc as the control index (m_6f8 = index inside its own group). The selection m_704 / m_708 (read by CPageUboat::LoadTorpedo as TORP()->m_sel / m_group) is set only in case 0xaaaa0004, which MenuStatBmpArray::Action sends after a drop only if the mouse is still over the control; after a real drag it is not. Fix (:1919 ff.): frames m_228 / m_258 / m_2b4 and controls m_2c4 / m_2f4 / m_350 by group, index m_6f8, and `m_704 = m_6f8; m_708 = m_6fc`, bounded 12 / 23 / 4 (guard for m_6f8 < 0, GA-16). With the switch off the original arm keeps its unguarded `m_258[m_6f8]` (noted in fixes_sh3.md). The message order on a tiny drag was read, not run.

<a id="a3-g1-42"></a>
<a id="a3-fixsnorkelpicture"></a>
### A3-G1-42: U-boat page: a fitted snorkel is never drawn on the boat picture

- **Verdict:** confirmed for the stock data (audit 3 verification); new in audit 3. Looks like an unfinished feature. The fix is implemented but off by default: nobody has looked at the result in the game.
- **Where it shows:** Career, in port, U-boat page: the side drawing of your boat, on which fitted equipment such as the radar antenna and the radar warning antenna is drawn. Vanilla and GWX, single player, late war (boats with a snorkel).
- **Today (bugged):** A snorkel you have fitted never appears on the drawing. The game looks for the snorkel's picture settings under names with a number in them, and the data files (the `[Snorkel]` section of `data/menu/cfg/game/damage_<n>.cfg`) have them without a number (`Pos`, `Mat 0`, `Crop 0`), so nothing is ever found. Nothing else is affected: the snorkel itself works.
- **With the fix:** The game also reads the names the files really use, and the snorkel picture is drawn on the boat. Where exactly it lands is NOT checked: the stock files give the same position for all four boat families although their drawings differ, and on three conning towers the snorkel rectangle overlaps the radar warning antenna's. It may look misplaced. GWX's files use a different rectangle.
- **Side effects / risks:** Cosmetic only; possibly a misplaced or overlapping picture (see above). Saves: no change. Multiplayer: not applicable (career, in port, single player only).
- **Switch:** `[Stability] FixSnorkelPicture`, default 0 (the verifier's suggestion, kept by the fix agent and the user: switch it on only after someone has looked at the picture in the game; the data argue against the position). 1 = the snorkel is drawn on the boat picture; 0 = the original behaviour, no snorkel picture.
- **Developer notes:** SH3/Pages/PageUboat.cpp :416 ff.: `k = m_upgrades[7] - EQFIRST(GIU(), 3)`, keys `"Pos%d"`, `"Mat%d %d"`, `"Crop%d %d"` in `[Snorkel]`; stock damage_0..3.cfg have `Pos=554,628,15,22`, `Materials=1`, `Mat 0=data/menu/data/damage/coning.tga`, `Crop 0=...`, so a `%d` key never matches. In the original `sscanf("")` then left `pos[4]` unset and the control (no bitmap, so nothing drawn) was moved to a garbage rectangle: that part is category A and fixed under [Stability] Enabled without a switch (UB_NOPOS at :37, used at :368, :402, :442 for the radar antenna, the radar warning receiver and the snorkel: a missing "Pos" hides the control and returns). B part (:434-441, :446-451): with FixSnorkelPicture the un-numbered keys are read when the numbered ones are missing. `EQFIRST(.., 3)` reads m_equipCfg[7], an unloaded slot of a 10-slot array (in-object, no fault). Position evidence (fixes_sh3.md): the radar warning antenna moves with the tower (`conning_barracks_<n>.cfg` Pos0 x 509..549, y 623..638) while `[Snorkel] Pos` is the same in all four files; towers 5, 6, 7 have the antenna at 549,633,12,27, overlapping; GWX uses `585,646,14,79`. SetBitmapChecked with an empty name: draws nothing (checked by the fix agent). Not run in the game.

<a id="a3-g1-46"></a>
<a id="a3-fixhudclockdate"></a>
### A3-G1-46: HUD clock: the hour is local time but the date beside it is not, so the date is a day off for a few hours around midnight

- **Verdict:** confirmed as code (audit 3 verification); whether it is a bug is a judgement: the local hour is deliberate, leaving the date on the game's own clock may be an oversight or a simplification. New in audit 3. Implemented, off by default.
- **Where it shows:** At sea, the clock with date on the game screen. Vanilla and GWX; any mission, far east or west of the zero meridian. The further from it you are, the longer it lasts: about one hour per 15 degrees of longitude (3 hours per day at 45 degrees West).
- **Today (bugged):** The clock shows the hour in local time for the boat's longitude, but the date next to it is the date of the game's base clock. For some hours around midnight the two do not fit: for example in the western Atlantic the clock shows 22:00 while the date has already moved on to the next day.
- **With the fix:** The date shown follows the local hour shown: it changes when the displayed clock passes midnight.
- **Side effects / risks:** Display only. The captain's log, radio messages and save names keep using the game's base date, so near midnight the HUD date then differs from them by one day (the reason it is off by default). Where the game's zero longitude lies was assumed (Greenwich), not checked. Saves: no change. Multiplayer: display on your own machine only; no effect on other players.
- **Switch:** `[Stability] FixHudClockDate`, default 0 (the verifier suggested 0 or leaving it alone: arguably not a bug and of low value; the fix agent had built it with 1, and the default was set to 0 in the code and the ini before the round was closed). 1 = the HUD date follows the local time shown; 0 = the original behaviour, local hour with the base clock's date.
- **Developer notes:** SH3/Pages/PageLayout.cpp: `hour += (int)ceil((float)(x * 5.555555555555555e-07) - 0.5f)` (world x of the boat; 1 hour per 15 degrees), wrapped into 0..23, then `FormatDate(t->wDay, t->wMonth, t->wYear, m_5cc)` with the unshifted date. Fix (:951-975, :979): when the hour wraps, day +/- 1 with month and year carry (StabDaysInMonth) before FormatDate. FormatDate (Menu/MenuUtils.cpp) takes the three numbers as given. fixes_sh3.md lists default 1 for this switch; the code (:937) and the ini have 0 (review.md A3-REV-12). Not run in the game.

<a id="a3-g2-13"></a>
<a id="v-03"></a>
<a id="a3-fixsavekeepscourse"></a>
### A3-G2-13: Saving before the navigation map was drawn can lose the plotted course or its first waypoint

- **Verdict:** confirmed in the code (audit 3 verification, traced fully); the fix round then found that the stock game normally draws the map once by itself after a load, so with stock boats the loss is not the normal case. New in audit 3. V-03 is the second variant (first waypoint lost), found by the verifier. Not seen in a running game.
- **Where it shows:** At sea, when you load a saved game that has a plotted course and save again before the navigation map has been drawn. In the stock game the chart on the command room's table counts as a draw and happens right after the load, so the case is left for: a boat without an interior, a modded interior without the chart-table object (`Navigation_map`), or a machine where that chart picture cannot be created. Vanilla, GWX and mods; single player and multiplayer saves.
- **Today (bugged):** Two things can happen to the course you plotted. (1) If the boat has already passed a waypoint since the load, saving wipes the whole course: the boat stops following it at that moment, and the save holds only one point. (2) If no waypoint was passed yet, the save looks fine, but the next time it is loaded the first remaining waypoint is missing and the boat steers straight for the second one.
- **With the fix:** Saving first does what the first look at the map would have done, so the course stays as plotted in the running game and in the save.
- **Side effects / risks:** None known: the save does earlier what the map does anyway on its first draw. Saves: the course file inside the save keeps its normal form (boat position, then the waypoints), nothing new is written; saves load in both directions. A save that already lost its course cannot be repaired. Multiplayer: your own machine and your own boat's course only.
- **Switch:** `[Stability] FixSaveKeepsCourse`, default 1 (the user's decision, 2026-11-27; the verifier suggested 1 because it only prevents a loss). 1 = the course survives such a save; 0 = original behaviour. A related crash guard (saving while the course tool has no points at all) is always on with `[Stability] Enabled`.
- **Developer notes:** Menu/MapTools.cpp CMapWaypoint::Save (0x004ace40). Draw calls `Attach` and tests `m_points` before `DropReached`; Save did neither. After `CMapWaypoint::Load` the list holds unshared copies W1'..Wn' without the boat-position head. Variant 1: `unit->m_nCurWaypoint > 0`: `DropReached` compares `p->m_obj` with the unit's own waypoint, never matches a copy, deletes every point; `WriteUnit` then clears the unit's waypoint vector. Variant 2 (V-03): `m_nCurWaypoint == 0`: `CMapTool::Save` writes W1'..Wn' without the head, and the next Load's `delete m_points` drops W1'. Fix: `if (STAB_FIX(FixSaveKeepsCourse)) Attach(*m_40);` then `if (m_points || !StabOn()) DropReached(...)` (the second condition is the category A part: no `m_points->next` through NULL when a mission gives the boat waypoints and the tool was never attached). Why stock is mostly safe (fixes_game.md): CPageGame::ResetAlpha -> the interior page's SetupScreen renders every map view once into the chart-table texture, which runs CMapWaypoint::Draw -> Attach; it needs the `Navigation_map` Focusable3DObj (present in the command room .cam of all four stock boats). Not traced: that the player boat's waypoint index is advanced by cmdr_AIUnit::NextWaypoint (the fix does not depend on it). `CMapTools::Save` (the .map writer of A3-FIX-01) is untouched.

<a id="a3-g2-14"></a>
<a id="a3-fixscopetargetpointer"></a>
### A3-G2-14: Periscope and UZO: the arrow pointing to a selected target outside the view is on the wrong side or missing

- **Verdict:** confirmed in the source that matches the original (audit 3 verification, confidence medium); new in audit 3. Not seen in a running game.
- **Where it shows:** Periscope and UZO view with automatic target identification (the realism option for manual recognition off), when the selected contact is outside what the scope shows. Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** A small triangle at the edge of the view should tell you which way to turn the scope to find the selected target. For a target to the left it works. For a target to the right, the triangle is drawn just outside the left edge, pointing right, so it is missing or looks like a "turn left" hint. For a target behind you, the side is chosen from whether the target is above or below the view line instead of left or right.
- **With the fix:** The triangle appears at the right edge for a target to the right and at the left edge for a target to the left; for a target behind you, on the side to which the shorter turn goes.
- **Side effects / risks:** Display only. The exact place of the scope picture on the stock screen was not looked up; if it starts at the left screen edge, the third correction (the edge comparison) changes nothing. Saves: no effect. Multiplayer: display on your own machine only.
- **Switch:** `[Stability] FixScopeTargetPointer`, default 1 (the user's decision, 2026-11-27; the verifier suggested 1). 1 = corrected pointer; 0 = the original drawing.
- **Developer notes:** Menu/PeriscopeView.cpp :698-721 (the original lines were :686-725 at v1.3). Three points: (1) when `ProjectToViewport` fails (contact outside the depth range) the side came from `Sign(v[1])`, the camera-space vertical; fixed: `v[0]`. (2) Right case: `out[0] = 1` then `x = out[0] + m_cx - m_hw` = left edge + 1 with dir 1; `DrawMarker` (SH3/Pages/MenuUtils.cpp) draws dir 1 with its tip at x and the base 2 * size to the left; fixed: `m_cx + m_hw + 1`, the mirror of the left pointer. (3) The edge tests compared the viewport-relative x (0..width) with the absolute edges `m_cx -+ m_hw`; fixed: against 0 and `2 * m_hw` (differs only when the viewport's left edge is not 0). Only drawn when `!g_bRealismRecognition`.

<a id="a3-g2-15"></a>
<a id="a3-fixmapgriddarklines"></a>
### A3-G2-15: Navigation map: the dark vertical grid lines slide with the screen instead of staying on the map

- **Verdict:** confirmed (audit 3 verification; the arithmetic is certain, the picture was not seen in a running game); new in audit 3.
- **Where it shows:** Navigation map, zoomed in far enough that the fine grid is drawn. Vanilla and GWX, single player and multiplayer, always.
- **Today (bugged):** The fine grid has a darker line at regular steps. The dark horizontal lines stay at fixed places of the map when you scroll. The dark vertical lines do not: they are counted from the left edge of the screen, so the first vertical line of the picture is always the dark one and the pattern slides over the map as you scroll left or right.
- **With the fix:** The dark vertical lines are fixed to the map like the horizontal ones and move with it when you scroll.
- **Side effects / risks:** Display only. One small difference to the horizontal lines remains: the horizontal loop also darkens the first line of each picture (normally at or below the bottom edge; inside the view south of the equator); the fix does not copy that and leaves the horizontal lines as they are. Saves: no effect. Multiplayer: display on your own machine only.
- **Switch:** `[Stability] FixMapGridDarkLines`, default 1 (the user's decision, 2026-11-27; the verifier suggested 1). 1 = dark vertical lines anchored to the map; 0 = original.
- **Developer notes:** Menu/NavMap.cpp :1041-1054. Original: `int x0 = (int)l; int n = (int)(sx - ((int)(l / sx * sx) - x0) - 1.0f);`: `(int)(l / sx * sx)` is x0 again, so n is always `sx - 1` and the first line of every frame is dark. The y form (`:1058`) uses `(int)(x0 / sx) * ny` and is map-anchored. Fixed: line k is dark when `x0 + k` is a multiple of `sx`, with a mathematical modulo so negative map x (west of Greenwich) works.

<a id="a3-g2-22"></a>
<a id="a3-fixtooltipfadein"></a>
### A3-G2-22: Tool tips pop up mostly opaque instead of fading in

- **Verdict:** confirmed (audit 3 verification, confidence high); cosmetic; new in audit 3.
- **Where it shows:** Every tool tip (the small text box that appears when the mouse rests on a button), in all menus and in the game. Vanilla and GWX, always.
- **Today (bugged):** After the half-second wait a tool tip appears at once at about 71 % opacity and only the last part of the fade-in is seen. The fade-out at the end is smooth.
- **With the fix:** The tool tip fades in from fully transparent to fully visible over the same 0.2 seconds, the mirror image of its fade-out.
- **Side effects / risks:** Display only; the tip is fully readable a fraction of a second later than before (it starts from 0 instead of 71 %). Saves: no effect. Multiplayer: display on your own machine only.
- **Switch:** `[Stability] FixToolTipFadeIn`, default 1 (the user's decision, 2026-11-27; the verifier suggested 1, low value). 1 = smooth fade-in; 0 = original.
- **Developer notes:** menubase/menucontrols.cpp :549-558. `g_MenuTipDelay = 0.5f`, `g_MenuTipFade = 0.2f`. Original fade-in arm: `timer / (fade + delay)` = 0.714..1.0 over the fade time. Fixed: `(timer - delay) / fade` = 0..1, as the fade-out arm `(end - timer) / fade`.

<a id="a3-g2-23"></a>
<a id="a3-fixmapkeyscrollspeed"></a>
### A3-G2-23: Navigation map scrolls at a slightly different speed in each key direction

- **Verdict:** confirmed (audit 3 verification, confidence high); cosmetic, the verifier's remark was "nobody notices"; new in audit 3.
- **Where it shows:** Navigation map, scrolling with the keyboard. Vanilla and GWX, always.
- **Today (bugged):** The map moves at 375, 390, 405 and 420 screen points per second for left, right, up and down: the speed was accidentally derived from the internal number of each key command. The difference between the slowest and the fastest direction is 12 %.
- **With the fix:** 400 points per second in all four directions.
- **Side effects / risks:** Left and right become slightly faster, up and down slightly slower. Nothing else. Saves: no effect. Multiplayer: your own machine only.
- **Switch:** `[Stability] FixMapKeyScrollSpeed`, default 1 (the user's decision, 2026-11-27; the verifier said no fix was needed, or one constant). 1 = one speed; 0 = the original four speeds.
- **Developer notes:** Menu/NavMap.cpp :693-698: `float v = cmd * 5.0f; switch (cmd) { case 0x4b: ...` (command ids 0x4b..0x54 give 375 / 390 / 405 / 420). Fixed: `STAB_FIX(FixMapKeyScrollSpeed) ? 400.0f : cmd * 5.0f`.

## AI, weapons and missions

<a id="sim-07"></a>
### SIM-07: Escorts fire a new star shell although one is still burning over the same spot

- **Verdict:** confirmed (radius corrected: about 1 km, not 100 m)
- **Where it shows:** Night surface encounters with escorts or warships that carry star shells (convoy attacks, being hunted on the surface at night). Vanilla and GWX, single player and multiplayer. Each time an AI ship decides to light up a contact or a suspected position.
- **Today (bugged):** An AI ship is supposed to hold back a new star shell while a flare is already burning within about 1 km of the point it wants to light. The check compares the wrong coordinates (the aim point's east-west position against the flare's north-south position), so it almost never blocks a shell. Escorts therefore fire star shells next to ones that are still burning. Very rarely the reverse happens: a shell is held back because of a flare that is nowhere near.
- **With the fix:** While a flare already burns near the aim point, the escort does not fire another one there. There are fewer redundant star shells and slightly less light over the U-boat at night.
- **Side effects / risks:** Small balance change in the player's favour for night surface attacks (fewer illumination rounds). GWX and mods that add star shells to more ships make the difference larger. Saves: nothing is saved differently; a save made with either setting loads with the other and in the original game. Multiplayer: nothing new is sent; the decision is made by the machine that controls the escort (normally the host), so only that machine's setting counts and players with different values do not go out of step.
- **Switch:** `[Stability] FixStarShellFlareCheck`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** AIFight.cpp:876-877 cmdr_AIFight::Engage. sObject::world.t is at +0x90/+0x94/+0x98 (Transform3D world at +0x6C, t at +0x24), so +0x98 is the light's world z and the *x* operand is the wrong one (the entry assumed z was wrong; it is the other way round, and the fix is `l[0] - t->world.t[0]`, i.e. +0x90 for x). Class 0xF is the point light (Kernel Lights.cpp: 0xF = D3DLIGHT_POINT). l = pos * 0.1 (metres to 10 m scene units), so x*x + z*z < 10000 is a radius of 100 scene units = about 1000 m, not 100 m. Callers: AIShip.cpp:555 (contact at night, light < 0.21), 1179 (random illumination near a group's contact, about every 600 s), 1539 (order type 2), SimRefs.cpp:48 (script). Second audit (A2-SIM-07, verified): frame-time code, computed once by the machine that owns the AI ship and not recomputed at a load.

<a id="sim-08"></a>
### SIM-08: Escort groups never use the "one ship stops and listens while the others attack" tactic

- **Verdict:** confirmed
- **Where it shows:** Escort groups hunting a submerged U-boat they have a firm contact on (2 or more escorts available). Vanilla and GWX, single player and multiplayer, every ASW hunt.
- **Today (bugged):** When escorts organise an attack on a good contact, the AI can choose between several group tactics. The tactic "one ship stays behind and listens, the others run in" is prepared but then switched off by mistake, so it is never chosen. Escorts only use the other tactics (all run in together, a single ship investigates, or a night run-in with star shells).
- **With the fix:** With two or more escorts on a firm contact, the AI sometimes leaves one ship behind as a listener, holding station near the contact (within about 600 m of its post), while the others make their depth-charge runs. When only this tactic and the plain group attack are possible, each is chosen about half the time.
- **Side effects / risks:** Changes ASW difficulty: a listening escort that does not run its own engines hard is harder to slip away from, so hunts become harder. Interacts with GWX and mod sensor tuning. Not tested in the game. Saves: nothing is saved differently; saves are interchangeable between both settings and with the original game. Multiplayer: nothing new is sent; the tactic is chosen by the machine that controls the escorts (normally the host), so only its setting counts.
- **Switch:** `[Stability] FixAswWaitAndListen`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** AIShip.cpp:951-966 cmdr_AIShip::vf32 case 1 (k = 2): `w[k] = 1`, roles filled, empty `for (e = list; e; e = e->next);`, then `w[k] = 0`. The choice loop requires w != 0. Role 2 consequences: AIShip.cpp:1027-1032 (first member gets CAIShipWait, m_f10 = 600 s, the rest SimAIShipTurnAway) and vf36 case 2. Its conditions are m_nC >= 2 and n >= 2 (1.4b 0x1001af9b / 0x1001afa9); role 1 needs only m_nC >= 2 (0x1001aef2), so with the fix the random pick (SimRandomI(0, w)) gives roles 1 and 2 roughly even chances when only they qualify. Origin original (FUNC-EQ per the entry); not re-run. Implementation (2026-11-27): the fix only skips the `w[k] = 0` (AIShip.cpp:966-969). The waiting ship's 600 (CAIShipWait m_f10) is a station range of about 600 m, not 600 s as first read. Second audit (A2-SIM-07, verified): frame-time code on the AI's owner, not replayed at a load.

<a id="sim-14"></a>
### SIM-14: Icebergs jitter and bob too hard in a seaway

- **Verdict:** milder than the entry
- **Where it shows:** Icebergs (vanilla Iceberg* units, Arctic/North Atlantic), and any mod object that uses the plain floating controller. Ships, U-boats, aircraft and decoys are not affected. Single player and multiplayer.
- **Today (bugged):** An iceberg should be pushed up more strongly the deeper a wave presses it under, with a smooth change in between. That smooth change is skipped: as soon as a wave pushes the iceberg a little deeper than its normal floating depth it gets the full upward push at once, so it is thrown up hard and can jitter or bob in a sea.
- **With the fix:** Buoyancy rises gradually with depth as it does for multi-point objects, so icebergs ride the waves more calmly.
- **Side effects / risks:** Cosmetic. It might change how an iceberg settles at mission start. No balance impact. Saves: nothing is saved differently; saves are interchangeable. Multiplayer: nothing new is sent; the motion is computed by the machine that owns the object and the others follow its position updates, so different values do not put players out of step.
- **Switch:** `[Stability] FixSinglePointBuoyancy`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Hydro.cpp:257-261 obj_Hydro::Init: the n == 1 branch leaves HYD_PT(0)[0] = 0 (memset), so vf35's `h < q[0]` blend branch is never taken. Correction: amun_Bold (decoy) sets m_n294 = 4 (Bold.cpp:146), unit_Airplane 4, unit_Ship 6, so they all take the n > 1 branch. Only a plain obj_Hydro controller has n = 1. In vanilla data the Sea/Iceberg* .sim files are the only units whose controller list is just cmdr_AIUnit + obj_Hydro (the other 70 files containing "obj_Hydro" are ships/aircraft whose own classes derive from it). The technical statement: for an object with a single buoyancy point the blend of buoyancy between its "surfaced" and "fully submerged" draught is skipped. Second audit (A2-SIM-07, verified): frame-time code on the owner; a remote copy is corrected by the owner's state messages.

<a id="sim-15"></a>
### SIM-15: Searchlights light a unit almost wherever they point, and lights hardly fade with distance (kept as 1.4b)

- **Verdict:** 1.4b's test is reversed; kept as 1.4b (the user's decision, 2026-11-30: no switch). Corrected 2026-11-30 by the re-check against the original binaries: the earlier text said the beam test was correct. The distance part is milder than the entry, as before.
- **Where it shows:** AI visual detection at night of units lit by searchlights, flares (star shells) or other point lights. Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** This concerns how well the AI sees a unit at night that is lit by a searchlight, a star shell or another lamp. The searchlight beam test is reversed: a switched-on searchlight lights every unit within its range wherever it points, except in a narrow cone (the beam's half-angle) directly behind the lamp. So where an escort points its searchlight makes almost no difference to its spotting. Star shells and other point lights have no beam and are not affected by this part. Distance hardly matters either: the light a unit receives is almost full strength anywhere inside the light's range and gets weaker only very close to the lamp (within a few tens of metres). The audit's suspicion that light "gets brighter with distance" is not true in any way that matters.
- **With the fix:** Nothing was changed and there is no switch: this build does what 1.4b does. A fix of the beam test would make a searchlight light only the units it points at, which would noticeably weaken AI night spotting with searchlights; whether to offer it as a switch is the user's decision. The distance formula the audit suggested would make light fall off steeply (to about 5 % at 100 m), which would make searchlights and star shells nearly useless for AI spotting.
- **Side effects / risks:** Any change here strongly affects night detection balance. The current behaviour is long accepted and GWX's sensor tuning assumes it. Saves: no effect (nothing changed). Multiplayer: no effect (nothing changed).
- **Switch:** none: not applied, kept as 1.4b (the user's decision, 2026-11-30: searchlights keep lighting every unit in range, as the game has always been balanced; the intended light falloff is undefined; see the Implementation notes).
- **Developer notes:** SimUnit.cpp:474-485 CSimUnit::GetLight (= the original). Original SH3Sim CSimUnit::GetLight 0x100314c0, spot light (class 0x10): c = n . column 1 of the light's matrix (n = unit vector from the light to the unit; 0x100315df-0x10031609), then v = 0 when c > cos(half-angle) (`fld [+0xe8]; fmul 0.01745; fcos; fcompp; test ah,5; jp keep`, 0x1003160b-0x10031624). The original Kernel's ActivateLight 0x10006c80 points the D3D spot along MINUS column 1 (`fchs` x3 at 0x10006f0b-0x10006f1b; Lights.cpp: D3D Direction = -(world column 1); sConicLight::Affect requires the object at p[1] < 0), so c = -cos(angle to the beam axis) and the test zeroes only the backward cone. The earlier note "inside the beam n.y = -1 < cos(cone), so `if (c > cos) v = 0` zeroes only the outside: correct" checked only the inside case and was wrong. The intended test would be `-c < cos(half-angle)` -> 0. Distance: q is in scene units (10 m), v = in / (2 inv + 1) = in * d / (d + 2), i.e. 50 % at 20 m, 83 % at 100 m, 98 % at 1 km, then 0 beyond the range (+0xE4). It is "near-flat", not "brighter farther" in practice. The fix idea (in / (2d + 1)) would be a big balance change. Treat the distance term as probably intended; the cone part is a 1.4b bug whose fix is a balance decision.

<a id="sim-101"></a>
### SIM-101: Multiplayer: other players see the shells of multi-barrel guns fly the wrong way

- **Verdict:** confirmed
- **Where it shows:** Multiplayer only (clients watching guns simulated on another machine, e.g. AI escorts' twin/quad guns or another player's twin/quad flak). Shots from a barrel that fires without the barrels before it (for example the second barrel alone).
- **Today (bugged):** One shot message can carry several barrels. The receiving machine reads their shell directions in slot order without skipping the barrels that did not fire, so a barrel fired without the lower-numbered barrels in the same message (for example the second barrel alone) takes a lower barrel's slot: that barrel's last direction (stale aim), or, before that barrel has fired once on that machine, no velocity at all (the shell drops at the gun). Barrels fired together from the first one up are right. What a client sees differs from what the host simulates.
- **With the fix:** Each barrel's shell uses its own direction on every machine, so tracers and splashes match the host.
- **Side effects / risks:** Visual consistency in multiplayer. If clients compute hits from their own shell copies, hit results on clients change too (which machine decides the damage was not traced). Saves: no effect. Multiplayer: this is a multiplayer-only fix on the receiving side; the data sent is unchanged, so a player with the fix can play with players without it (each sees the shells according to his own setting).
- **Switch:** `[Stability] FixNetMultiBarrelShots`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Cannon.cpp:959-980 CSimCannonNet::OnNetMessage walks `d` densely (`d += 3` per set bit) while the sender (926-946) and sCannonFireMsg::Serialize (SimMessages.cpp:173-195) store/read at m_Data + barrel*12 (sparse). The sender ORs each barrel's bit into the queued message (SH3Sim 0x10029e7e), so one message can carry several barrels; the k-th set bit reads slot k (receiver 0x10029f00, `add ebx,0xc` only for a set bit at 0x10029f8c), wrong only for a barrel whose lower-numbered barrels are not in the same message (re-checked in the binary 2026-11-30; an earlier version said every barrel reads the first slot). Fix: `d = (float*)m_Fire.m_Data + i*3`. Also seen: the mask is shifted as signed char; harmless because the loop is capped at 8.

<a id="sim-112"></a>
### SIM-112: Magnetic torpedoes explode or fail depending on the compass course they run on

- **Verdict:** reconstruction error, not a 1.4b bug (found 2026-11-30): 1.4b reads the vertical component. At SH3Sim 0x10022ca9 `fld [esp+0x24]` runs while FastNormalize's two arguments are still pushed, so it reads d+4 = d[1]; the DLL rebuild (v1.3 .. v2.0) wrote `d[2]`, and the audit took that source for the original. The switch's 1 was the original behaviour, its 0 (and `[Stability] Enabled=0`) the reconstruction error. The switch was removed: the code reads d[1] always (emulation: 300 magnetic cases equal to 1.4b; the switch at 0 differed in 107).
- **Where it showed:** our builds v1.3 to v2.0 with `[Stability] Enabled=0` or `FixMagneticPistolAxis=0`: magnetic torpedoes reacted to a hull north or south of them instead of overhead. With the default (1) the builds already behaved as 1.4b.
- **Now:** always as 1.4b: the pistol reacts to the hull overhead. Remove `FixMagneticPistolAxis` from an older communitypatches.ini (it is no longer read).
- **Switch:** none (removed 2026-11-30, the user's decision).
- **Developer notes:** SH3Sim/Torpedo.cpp amun_Torpedo::Update (SH3SIM 0x10021fc0), the sphere query `mgr->Trace(0, pos, 0.2f, this)` and `c = fabs(d[1])`. The measurement: %TEMP%\claudepmeasure\RESULTS.md.

<a id="sim-113"></a>
### SIM-113: A dud torpedo sliding along a hull repeats its "dud" clang and effect many times

- **Verdict:** milder than the entry
- **Where it shows:** Duds and glancing torpedo hits (shallow impact angle, or an unarmed torpedo). Vanilla and GWX (all torpedoes in Library/Torpedo.sim have a dud_effect), single player and multiplayer. Fairly common in the early-war dud period.
- **Today (bugged):** For as long as the torpedo touches the hull, the game starts another dud effect twenty times a second, so a torpedo that slides along the side, or sinks alongside the ship after a hard dud, gives a burst of repeated dud effects (clangs and sparks) instead of one.
- **With the fix:** One dud effect per torpedo, as for the splash and explosion effects.
- **Side effects / risks:** Cosmetic and audio only. If the dud effect has no end of its own, the fix also stops effect objects piling up, but there is no sign that the stock effect lacks one. No balance impact. Saves: no effect. Multiplayer: nothing new is sent; the effect is started by the machine that owns the torpedo.
- **Switch:** `[Stability] FixDudEffectRepeat`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Torpedo.cpp:568-569: `if (m_pDud) SimSpawn(m_pDud, ...)` and m_pDud is never cleared, unlike m_pSplash/m_pWaterExpl, which are zeroed after use. A hard impact (k > 0.0515) calls Dud(): the engine stops and the torpedo sinks. The reflected normal speed is about 0.3 of the impact speed, so repeated contacts come mostly from glancing slides and from sinking along a curved hull. Effect lifetime not checked. The repeat is once per simulation sub-step (0.05 s).

<a id="sim-208"></a>
### SIM-208: Saving during a mission loses crew reports that were still waiting to be spoken

- **Verdict:** milder than the entry
- **Where it shows:** In-mission save while a crew report is queued (helm, navigation, weapons, radio, sonar, watch messages). Vanilla and GWX, single player. Practically unnoticeable.
- **Today (bugged):** The save writes the first queued report of each station once per queued report. On load, the copies merge into one, so only that first report comes back and the others are lost. If the first report had already timed out, the save can lose all of that station's queued reports.
- **With the fix:** All still-valid queued reports are saved and restored.
- **Side effects / risks:** None worth noting. The queue holds reports for at most 20 s of game time (Timeout=20 or 5 in Message_*.cfg), so at most a report or two is involved. Saves: the format of the save's report files is unchanged, but with the fix they list each waiting report once instead of the first one several times; such a save loads in the original game and with the switch off, and an old save loads as before (its lost reports stay lost). Multiplayer: not applicable (single-player saves; the report queue is local to the player's machine).
- **Switch:** `[Stability] FixSavedCrewReports`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** gameinfo.cpp:265-297 CMsgList::Save calls GetActive(sim, 0) in the i loop. GetActive deletes a timed-out head and m_count shrinks, so with a dropped head Msg0 is missing and CMsgList::Load (2162) stops at once (nothing loaded). Fix: iterate the list itself (or GetActive(i) without advancing i after a drop). Written by CGameInfo::InstantSave (0x4db7f0) as <save>.hlm/.nav/.wea/.rad/.son/.wat.

<a id="sim-209"></a>
### SIM-209: Submerged near an enemy: the tense "hunter" music and the time-compression limit start even when the boat is undamaged

- **Verdict:** unsettled (the entry's description of the effect is wrong; the bugged behaviour may be what the music/voice states were tuned to)
- **Where it shows:** The boat's "situation", which chooses the background music and ambience (the calmer "Contact" set or the tense "Hunter" set), the tone of the crew's voices, and one of the automatic time-compression limits. Vanilla and GWX, single player, whenever the boat is submerged with an enemy in sight or within 1 km.
- **Today (bugged):** While submerged, any enemy that is seen (at any range) or detected within 1 km puts the boat into the "hunter" situation: the "Hunter" music plays and time compression is limited, instead of the calmer "Contact" situation. This happens whether or not the boat is damaged, although the code looks as if damage or flooding was meant to be a condition. Having a target selected has the same effect. Damage reports themselves are only given when the boat really is damaged, so the first audit's "damage reports instead of contact reports" is not what happens.
- **With the fix:** The condition is applied as the code appears to intend: an undamaged submerged boat almost never enters the "hunter" situation. It stays in "Contact", with the calmer music and voices and without that time-compression limit; only damage or flooding raises it to "hunter". Whether this is what the designers wanted is not settled.
- **Side effects / risks:** Changes long-accepted music, crew voices and time-compression behaviour during every submerged attack, and may remove the "hunter" music from periscope attacks that players know. It is not established that the two sums the fix tests really are damage values. For these reasons the switch is off by default. Saves: no effect. Multiplayer: no effect on other players (music, voices and time compression of your own machine).
- **Switch:** `[Stability] FixDangerStateTest`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. Reviewer's note before the decision: recommend not offering it until the intent of CountDamage's sums is established.
- **Developer notes:** gameinfo.cpp:1376-1400 CheckShipsInRange and 1414-1431 CheckContactDistance test `dmgA`/`dmgB` (pointers; original per the entry's 0x4e2070 check). The parameter named `flood` is UpdateMonitoring's `side`, which is atSurface (UpdateReports: atSurface = depth <= 0.1). CountDamage sums only while submerged, and the danger branch is also only taken submerged. Outcome in UpdateMonitoring (5040-5075): CheckShipsInRange false gives a3+4 (4..6). True gives base 7 (submerged) or base 4 (surfaced with m_1fead1), +variant, and 0xc if TakeAlarmFlags. State use: SoundSM.cpp music states (4-6 "Contact", 7-21 "Hunter", 57-61 "Prey" = the 0x39 damage states), SetSoundVariant K/S/P letters, and UpdateReports' SetTimeCompr(8) for states 7..0x1f. The early-out `!*dmgA && *dmgB` also looks inverted. State numbers: "hunter" = states 7..11 (up to 0x1f for the time-compression test), "Contact" = 4..6. The sums are CountDamage's. Implemented at gameinfo.cpp:1484-1517 (the values, not the pointers, are tested). Second audit (b_fixes.md): no simulation result changes, tested per contact per update.

<a id="sim-221"></a>
### SIM-221: Very long one-line texts are not drawn or are cut short; text in a too narrow box is not drawn

- **Verdict:** confirmed (mods/translations only)
- **Where it shows:** Menu and interface texts drawn as single-line labels, when the text has more than 127 visible characters; and wrapped text in a box narrower than one character. Not seen with stock English/German texts; possible with translations and mods. Single player and multiplayer.
- **Today (bugged):** A single-line label is drawn only when its length modulo 256 is below 128: one with 128 to 255 visible characters is not drawn at all, and a longer one is drawn only with its first (length modulo 256) characters, or not at all when that remainder is 128 or more. Wrapped text in a box that is narrower than its first character is not drawn either (internally the game produces 1024 empty lines; no crash was seen).
- **With the fix:** Long single-line labels are drawn in full (clipped by their box as usual). Text in a box narrower than one character is now drawn with one character per line.
- **Side effects / risks:** Display only. A label that was invisible before may now show and overflow its intended area in a badly sized mod layout; a mod that hides a text by giving its box no width would now show a column of single characters (third audit, A3-SIDE-11; no stock or GWX layout was checked for such a box). Saves: no effect. Multiplayer: no effect on other players (display on your own machine only).
- **Switch:** `[Stability] FixLongOneLineText`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** font.cpp:55-66 CTextCursor::GetLength returns char; verified in the original: ComputeLines does `movsx ecx, al` (0x50e2f2) after `call 0x50d960`, so the last index is (signed char)len - 1 and a label is drawn only when len mod 256 < 128 (re-checked 2026-11-30). For FONT_ONELINE (0x20), m_lineEnds[0] = GetLength() - 1, and Render loops `i <= m_lineEnds[0]`. Line overflow: the loop breaks at m_lineCount > 1023, then `m_lineEnds[m_lineCount]` (index 1024) is m_lineCount itself (font.h:114-115). A glyph wider than the box makes the non-NOCLIP char-wrap branch re-break on the same character (c.Prev() then c.Next()) until the cap. Third audit A3-SIDE-11 (verified by reading, font.cpp:244-252): the original branch repeats on the same glyph until the line limit; with the fix `(fixLines && cx == x)` takes the glyph (`cx += m_spacing + gw`), so each glyph gets its own line. The line table closes at index 1023 (second audit, b_fixes.md).

<a id="sim-226"></a>
### SIM-226: Navigation map (mods): zooming shows the wrong map when TerMaps.cfg lists its zoom levels smallest first

- **Verdict:** confirmed (mods only; the vanilla file is not affected)
- **Where it shows:** Navigation map zooming, only with a modded data/Terrain/TerMaps.cfg whose first ZoomLevels entry is not the largest. Vanilla (40000 first) is fine.
- **Today (bugged):** The zoom levels are sorted with the first one read never moved, so if a later level is larger than the first, the list is out of order and some zoom steps use the wrong map or zoom level.
- **With the fix:** The levels are always sorted largest first, whatever order the config lists them in.
- **Side effects / risks:** None for vanilla data (the sorted list is identical). Saves: no effect. Multiplayer: no effect on other players (your own map display).
- **Switch:** `[Stability] FixMapZoomSort`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** TerrainMaps.cpp:260-273, `for (j = m_zoomsNo - 1; j > 0; j--)` never compares with m_zooms[0]. Vanilla TerMaps.cfg: Map1 40000,20000,10000; Map2 4000..500; Map3 200..1. The first read level is the maximum, so the array comes out descending.

<a id="mis-17"></a>
### MIS-17: Multiplayer generated missions never offer the scripted campaign convoys and task forces as targets

- **Verdict:** confirmed (multiplayer only)
- **Where it shows:** Multiplayer, host's mission settings page, "generate mission". Not single player: the generator is used only by that page. Vanilla and GWX.
- **Today (bugged):** The generator loads the random and land campaign layers but asks for the scripted layer under a misspelled name ("Campaign_SRC.mis" instead of "Campaign_SCR.mis"). The scripted convoys and task forces are therefore never candidates for a generated mission's target.
- **With the fix:** Scripted groups that are at sea on the generated date can be picked as the mission's target group, so there is more variety (and some special groups) in generated missions.
- **Side effects / risks:** Changes which targets generated missions offer. Generation reads one more file (large in GWX), so it takes a little longer. Saves: no effect. Multiplayer: only the host's setting counts; the host generates the mission and every player loads the mission file the host made.
- **Switch:** `[Stability] FixMpGeneratorScriptedLayer`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** MissionGenerator.cpp:10-14 s_aszCampaignLayers[2] = "/Campaign_SRC.mis". The vanilla folder has Campaign_SCR.mis, and gameinfo.cpp:2030 loads the right name for careers. Only caller of CMissionGenerator::Generate: SH3/Pages/PageNetMissionSettings.cpp:159. The entry's "quick missions" means these MP generated missions. ClearMission(mission, target) then strips everything but the target, so loading SCR only adds candidates.

<a id="mis-18"></a>
### MIS-18: A mission's timed event ("after N minutes") fires at once when its time falls on the next day

- **Verdict:** confirmed (vanilla missions unaffected); default 0 since the second audit because it changes replayed mission logic
- **Where it shows:** Single missions and academy missions whose time trigger ("after N minutes") lands on a later calendar day than the current game date (e.g. started at 23:00, trigger after 2 hours). Custom and mod missions. The only vanilla time trigger (Malta, 5 minutes after 05:45) is unaffected. Single player and multiplayer missions.
- **Today (bugged):** A time trigger whose target time is on a later day fires at the first mission-logic check (within about 1.5 minutes of game time), so "reinforcements after 2 hours" can arrive immediately when the mission starts late in the evening. A same-day trigger works. One that is missed exactly at midnight never fires.
- **With the fix:** Time triggers fire when their time is reached, whatever the day.
- **Side effects / risks:** Missions built around the early firing (unlikely to be intentional) would change. No balance change for vanilla content. Saves: the save files keep their format, but an in-mission load replays the mission's logic from the start, so a save made with one value of this switch (or by the original game, GWX or another build) and loaded with the other value can replay differently in a mission that has such a trigger: the event comes at another time than in the saved game. Keep the value you saved with; this is why the default is 0. Career patrols use no triggers and are not affected. Multiplayer: every machine works the triggers out for itself, so all players of a session must use the same value, or their games go out of step.
- **Switch:** `[Stability] FixMissionTimeTrigger`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** MisEvTrigObj.cpp:105 `trig->m_nDate > date || ...` should be `date > trig->m_nDate`. The target date is derived from the mission start plus m_nMinutes (MinutesFromStartToSystemTime). Checked by UpdateTriggers each logic step (MisUnits.cpp:785, not for career patrols, m_n08). Vanilla scan (SingleMissions, NavalAcademy): one Type=1 trigger, Malta "AirTrigger" Time=5, start 05:45. Careers use no triggers. Second audit A2-EXE-03 (verification.md): UpdateTriggers runs inside the lockstep logic update on every machine and is re-run from the save log at a load; `m_bTriggered` is not in the .isf (the event states are). The entry's earlier "no save impact" was wrong; default changed to 0 (the user, 2026-11-27). Implemented at MisEvTrigObj.cpp:106-113.

<a id="mis-21"></a>
### MIS-21: The last campaign radio message can appear twice (German version)

- **Verdict:** milder than the entry
- **Where it shows:** Career radio messages (data/Campaigns/Campaign/messages_*.txt). Vanilla German only (English ends with blank lines, so no duplicate), and only if the career reaches 9 May 1945. GWX/mod files that end with a newline after the last message also get it.
- **Today (bugged):** The last line of the message file is read twice, so the final message (Dönitz's farewell, 9 May 1945, in the vanilla German file) is in the list twice and is shown twice when due. A read error on the file would hang mission start (not seen in practice).
- **With the fix:** Each message is listed once, and a read error ends the loading.
- **Side effects / risks:** None. Saves: no effect (the message list is read from the data file at each start and is not saved). Multiplayer: not applicable (career radio messages, single player).
- **Switch:** `[Stability] FixRadioFileLastLine`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** CampaignRadioMessages.cpp:229-230, `while (!(fp->_flag & _IOEOF)) { fgets(...) ...` ignores fgets' result. messages_en.txt ends with tab-only lines: the repeated buffer is whitespace and sscanf gives -1, so it is skipped. messages_de.txt ends "...Großadmiral Dönitz\r\n" directly after the last record (19450509 ... 1100 1 100 20). The last record's dates are 19450509-19450513.

<a id="mis-28"></a>
### MIS-28: Campaign traffic: when a ship or convoy is removed, the next one in the list falls behind (and at patrol start may sit at the start of its route)

- **Verdict:** confirmed; default 0 since the second audit because it changes replayed mission logic
- **Where it shows:** The background traffic of the campaign and of missions (ships and convoys that are not yet in the 3D world around you), whenever a unit, group or random group is removed because its exit date is reached or it arrived at the end of a route that deletes it. Vanilla and GWX, all game modes. You do not see it directly; it shifts where ships are when you meet them.
- **Today (bugged):** When a ship or group is removed, the next one in the list is skipped for that step (about 1.5 minutes of game time) and falls behind its schedule by that much. At mission or patrol start, if a unit or group reaches the end of its route during the initial fast-forward and is removed, the next one is neither randomised nor fast-forwarded. It starts from its editor start position as if it had just left, even though its route began long ago.
- **With the fix:** Every unit moves every step, and every unit is placed along its route at mission start as designed.
- **Side effects / risks:** Changes where some campaign traffic is at the start of a patrol and later, compared with today; the game's random sequence also shifts, so other random traffic decisions come out differently. It is closer to the designed behaviour and not a balance change as such. Saves: the save files keep their format, but an in-mission load rebuilds the traffic by replaying the mission from its start, so a save made with one value of this switch (or by the original game, GWX or another build) and loaded with the other value replays with ships in other places, and convoys can appear or be missing compared with the saved game. Keep the value you saved with; this is why the default is 0. Multiplayer: every machine computes the traffic for itself, so all players of a session must use the same value, or their games go out of step.
- **Switch:** `[Stability] FixTrafficSkipAfterRemoval`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** MissionEngine.cpp:475-480 EvolveObjects, 412-413 EvolveRandomGroup instance loop (DeleteRandomInst at last WP, :329-334), 491-531 DoInitialEvolve. EvolveUnit deletes at exit (:190-207) or at the last waypoint (:255-271). In DoInitialEvolve only the m_units/m_groups loops can hit it (InPeriod excludes exited units; deletion at the last waypoint during the fast-forward). The random-group loop there spawns and evolves new instances directly, and the existing-instance loop is empty at start. Second audit A2-EXE-03 (verification.md): the three loops of EvolveObjects and the instance loop of EvolveRandomGroup now evolve the entry that slid into a removed entry's place (MIS28_STEP_BACK), where the original skipped it for that 91 s step; in DoInitialEvolve the entry after a removed one additionally gets UpdateRandomWaypoints / RandomizeWithDistance, which moves the seeded random sequence, later spawn decisions (RandomInt(100) < m_nSpawnChance) and with them the net ids that logged messages refer to. Runs on every machine and is replayed at a load; not in the .isf. Not established: how often a removal with a following entry occurs before a typical save. The entry's earlier "No save-format change" was misleading; default changed to 0 (the user, 2026-11-27).

<a id="mis-31"></a>
### MIS-31: Career radio messages that were held back arrive about 1.5 game minutes apart instead of together

- **Verdict:** confirmed (very minor); default 0 since the second audit because it changes replayed mission logic
- **Where it shows:** Career radio messages that were held back while radio reports were off (or that expire), when several are queued. Vanilla and GWX, single player.
- **Today (bugged):** When a queued message is shown or expires and is removed, the one after it is skipped for that check and handled at the next check, about 1.5 minutes of game time later.
- **With the fix:** All due queued messages are handled in the same check.
- **Side effects / risks:** Several messages may then pop up at once (each also drops time compression). Some may prefer the staggering. Saves: the save files keep their format, but the radio queue is part of the mission logic that an in-mission load replays, so a save made with one value and loaded with the other shows a held-back message one logic step (about 1.5 game minutes) earlier or later than in the saved game. The difference is small, but for the same reason as MIS-18 and MIS-28 the default is 0. Multiplayer: computed by every machine; players of a session should use the same value.
- **Switch:** `[Stability] FixRadioQueueSkip`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** CampaignRadioMessages.cpp:420-441 CRadioMessageList::Update, `m_played.erase(i)` without `i--` (both the expiry erase and the shown erase). Called once per mission-logic step (MisUnits.cpp:791). Also: after the expiry erase, the loop still reads m (AddMinutesToDateAndTime(m->m_n24, ...)). If TVector::erase deletes the element that is a use-after-free (category A, not checked). Implementation (2026-11-27): the suspected use-after-free after the expiry erase does not exist (`TVector::erase` frees nothing). Second audit A2-EXE-03: `m_pRadio->Update` runs in ApplyLogicUpdate on every machine and is replayed at a load ("real, small"); the entry's earlier "No save impact" was wrong; default changed to 0 (the user, 2026-11-27). Implemented at CampaignRadioMessages.cpp:434-449.

<a id="mis-38"></a>
### MIS-38: Multiplayer generated missions: a convoy whose escort class enters or leaves service exactly on the mission date is never offered

- **Verdict:** confirmed (multiplayer only, edge case)
- **Where it shows:** Multiplayer generated missions (host's mission settings page). The generator always uses the 1st of the chosen month, and the ship rosters often give the 1st of a month as a class's first or last day of service (for example 1 January 1939 or 1943), so the case is hit more often than a random day would suggest. Vanilla and GWX.
- **Today (bugged):** A random group whose named escort class enters (or leaves) service exactly on the mission date is not offered as a target group. Groups with type-only escorts are offered.
- **With the fix:** Classes in service on the mission date count as available, as for type-only escorts.
- **Side effects / risks:** Slightly more variety in missions generated for such months. Saves: no effect. Multiplayer: only the host's setting counts (the host generates the mission; every player loads the file the host made).
- **Switch:** `[Stability] FixMpGeneratorServiceDates`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** MissionGenerator.cpp:185 `r->m_nFrom < year && r->m_nTo > year` vs `<=`/`>=` in the type-only branch; `year` is the yyyymmdd engine date (call at :878). Only caller of the generator: PageNetMissionSettings.cpp:159 (multiplayer). Vanilla British Sea roster: AppearanceDate mostly 19380101/19390101, some 19430101.

<a id="mis-61"></a>
### MIS-61: Gun crews on "fire at will" also shoot at friendly and neutral ships and aircraft

- **Verdict:** confirmed for the deck gun and the flak (fixed); the sonar man's similar behaviour is probably intended and is left as it is
- **Where it shows:** Surfaced, after the player orders the deck gun and/or flak crew to "Fire at will" (the default after mission start or load is "Hold fire"). Vanilla and GWX, single player and multiplayer. It happens whenever the nearest suitable visual contact is not an enemy: Luftwaffe aircraft (Ju 88, Fw 200, BV 138, Ar 196 and many more in GWX), other U-boats, German or Italian ships, and neutral ships. It is most likely near home ports, in the Bay of Biscay and Norway, and in wolfpack or convoy areas.
- **Today (bugged):** With "Fire at will", a crew that has no target picks the nearest contact your boat currently sees, of any side, that its guns can bear on. The AA guns take any aircraft within their selection range (by default any type, approaching or not; "Aim fighters/bombers" and "Closing targets" narrow the type and heading but not the side). The deck gun takes any warship, submarine or merchant. The crew marks it as the gun target (you see the target selection) and shoots at it, so flak gunners fire on friendly aircraft and the deck gun can open fire on a friendly U-boat, a German ship or a neutral. Neutral ships count: shooting one makes their side hostile to you for 24 h. Targets you assign yourself (Space / lock guns target) are not affected. The sonar man's "Follow nearest sound contact" / "Follow nearest warship" orders also follow the nearest sound contact of any side, but a sound contact's side is usually unknown anyway.
- **With the fix:** On "Fire at will" the gun crews choose only enemy contacts (Allied units for a German boat); friendly and neutral ships and aircraft are left alone unless you assign them yourself. The sonar man's orders are not changed: a contact that is only heard has no known side, so a side test there would make "follow nearest sound contact" ignore almost every contact.
- **Side effects / risks:** Changes long-standing gun-crew behaviour, though clearly in the intended direction (every other target choice of the crew tests the side). Removes the risk of the crew sinking neutrals and friends by accident. The crew uses the side it has seen (a contact seen by eye always carries its real side), so no hidden information is given away. Saves: nothing is saved differently; saves are interchangeable (the crew's choice is made on your machine and its shots are ordinary recorded events). Multiplayer: nothing new is sent; each player's gun crews follow his own setting, and players with different values do not go out of step.
- **Switch:** `[Stability] FixGunCrewFriendlyTargets`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** MisContacts.cpp:817-838 FindNearestEx: verified in the original (0x4b3270-0x4b3344: the side argument [esp+0x0c] is never loaded; only +0x110, +0x11c, +0x100 flags, +0xf0, filter(+0xfc), accept). Callers: CrewAI.cpp:1787 DeckGunAim (flags 1, IsSeaUnitClass, CanDeckGunsAim), 1887-1913 AAGunAim (flags 1, IsLandType 300-306 / IsAAGunType 301-303 / IsCannonType 300,304,305, then CanAAGunsAim or IsAircraftApproaching), 2304 CSpeedTask::Execute (flags 8 = hydrophone, IsSurfaceType / IsSeaUnitClass, IsRecentContact). The accept callbacks test only freshness and gun arcs. m_n124 = OppositeSide(own side) = 1 for the German boat, so a test `c->m_side == side` also excludes neutrals (side 0). Mode: SGunSettings::Init sets m_nMode = 1 (Hold fire, MisFight.h:203); orders 0xf6/0x100 set mode 0 (Commands_en.cfg DGuns_/AAGuns_Fire_at_will). Auto-pick only in mode 0 (CrewAI.cpp:1773, 1881), and in mode 1 the guns aim but do not fire (1978, 2240). Side storage: UpdateContact (MisContacts.cpp:347-353) stores side only when flags & 0x41, so visual contacts carry the real side, and pure hydrophone contacts keep side -1 (sUnitContact ctor :452). CSensorsCtl reports every unit of any side (sensors.md "Detection pass"). Sonar orders: 0x125 Follow_nearest_sound_contact, 0x126 Follow_nearest_warship_sound_contact. H.sie's hydrophone patch hooks CSpeedTask::Update (CP_CREWAI_SPEEDTASK), so leaving the sonar path untouched also avoids interaction. Suggested code: in the two gun callers (or a FindNearestEx flag) skip `c->m_side != side`. Implemented in the two gun callers only (CrewAI.cpp:1715-1722 IsCrewEnemy, :1794 CanDeckGunsAimEnemy, :1840-1904 the AA accept tests with the side test in front); the sonar path is untouched. Second audit A2-EXE-03 (verified): CGunCrewTask runs from CCrewAI::Update(dt) on the boat's own machine, is not replayed at a load, and its shots are logged messages: "not a replay or sync issue".

<a id="mis-62"></a>
### MIS-62: "Lock guns target" (Space) on an aircraft gives it to the deck gun crew, never to the flak crew

- **Verdict:** confirmed
- **Where it shows:** Surfaced, using "Lock guns target" (Space) on an aircraft from the view where that key works. Also any target locked through the view with no contact highlighted. Vanilla and GWX, single player and multiplayer, every time.
- **Today (bugged):** Picking a unit through the view wipes its known type and side for a moment. The "lock guns target" command then sees "not an aircraft" and always hands the target to the deck gun. Designating a plane for the flak crew therefore does not work: the deck gun crew gets it instead. Until the next sensor report the contact also counts as side "unknown", so the crew's other target choices skip it, and the map briefly shows it in the unknown colour.
- **With the fix:** The picked contact keeps its type and side. Aircraft go to the flak crew, ships to the deck gun.
- **Side effects / risks:** Restores the obviously intended behaviour. Players who learned to live with it may notice that the flak crew now responds. Saves: no effect. Multiplayer: nothing new is sent; the choice is made on the player's own machine (second audit, A2-EXE-03).
- **Switch:** `[Stability] FixGunLockKeepsType`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** MisTargeting.cpp:797-801 PickContact: UpdateContact(..., flags 1, type -1, side -1, 1). Verified in the original at 0x4b4ee9-0x4b4f07 (push 1 / -1 / -1 / 1, call 0x4b3710). Flag 1 counts as identified (flags & 0x41), so m_type = m_side = -1. FireGunsInView (820-831) tests 300 <= type <= 306 right after, so TargetWithAAGun is unreachable for types 300-305 (306 is excluded from tracking, so it does reach the AA). CameraCmd.cpp:171-173: CMD_Lock_guns_target only when m_lastCamera == 6 (Commands_en.cfg Cmd139 Key0 = Space). LockTargetInView (Toggle_lock_target "L") calls PickContact only when nothing is highlighted.

<a id="mis-63"></a>
### MIS-63: External camera "next/previous unit" also stops on units you only know from radio reports

- **Verdict:** confirmed (minor)
- **Where it shows:** External camera unit cycling (Camera_on_next_unit / prev), only with the external camera allowed in the realism settings. Vanilla and GWX, single player.
- **Today (bugged):** The cycling is meant to visit only contacts your boat has from its own sensors (visual, radar, sonar, hydrophone), but the test is always true. It also stops on units known only from radio or map reports, as long as they exist in the 3D world near you. In rare cases (more than 100 unusable entries in a row, e.g. many sunk-ship markers) it returns an unsuitable contact.
- **With the fix:** Cycling visits only contacts that your own sensors detect at that moment. If there is none, the camera stays where it is.
- **Side effects / risks:** Slightly less "free information" from the external camera; players who use the external view to find ships known from radio reports will see it as a loss, which is why the switch is off by default. Saves: no effect. Multiplayer: no effect on other players (your own camera).
- **Switch:** `[Stability] FixCameraCycleSensorOnly`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** MisTargeting.cpp:467-472 `(c->m_flags | 0xf)`: verified in the original at 0x4b44d1-0x4b44da (`or edx, 0xf; jne`). Caller CameraCmd.cpp:386-394, gated by GPS_NO_EXTERNAL_CAMS. Also :474 dereferences c, which is null when current == 0 and g_pOwnContact == 0 (category A part). The null read at :474 (no current object and no own-boat contact) is fixed separately as category A under [Stability] Enabled (`STAB_RETV(!c, 0)`), whatever this switch says. The fixed loop is bounded and stays on `current` when nothing qualifies (second audit, b_fixes.md).

<a id="mis-70"></a>
### MIS-70: Contacts might disappear right after loading a save (suspected, not reproduced, nothing changed)

- **Verdict:** unsettled (probably not a bug in the normal case)
- **Where it shows:** Possibly the contacts you had (map marks, gun and sonar targets) right after loading an in-mission save. Single player. Nobody has shown that it happens.
- **Today (bugged):** For the normal save and load we could not find the error the audit suspected. The save keeps the original mission file, and the clock that contact ages are measured against is rebuilt from that same file (and the career's PlayerSettings.cfg), so restored contacts keep their correct ages. Only if the mission start date differed between saving and loading would every restored contact expire within about 7 seconds of the load, which would look like "contacts gone after loading".
- **With the fix:** Nothing was changed and there is no switch. A fix would only matter if the start date can change between save and load.
- **Side effects / risks:** None known. No switch until the case is reproduced in the game. Saves: no effect (nothing changed). Multiplayer: no effect (nothing changed).
- **Switch:** none: not applied until the case is reproduced in the game (see the Implementation notes).
- **Developer notes:** PageSaveInGame.cpp:311-323 SaveGame writes g_LastMission (the mission file used at start) into <save>.msf. PageLoadInMission.cpp writes it back to data/mission.mis. scene.cpp:665-672/833-840 LoadMission then CMisUnitsConfig::SetupPlayerUnit, which overrides the start date with PlayerSettings.cfg CrtYear..CrtMin (MisUnitsConfig.cpp:40-44), then g_StartDate from the mission (MisUnits.cpp:517-523). The risk case is that PlayerSettings.cfg differs between save and load (e.g. another career or mission played in between, or a different PlayerSettings in the save folder). CrtYear is written by UpdatePortDate (CareerUtils.cpp:953-958, in port), not during a patrol. Contacts are saved by CContactsManager::InstantSave with raw m_time. Not run. UNSETTLED (re-check 2026-11-30 against the original binaries; nothing changed). Confirmed in sh3.exe: CMisUnitsConfig::Init (0x4bac10) rebuilds g_StartDate (0x554a8c) from the mission's start fields at every mission load (0x4badb5-0x4bae24); CContactsManager::Action (0x4b2920) takes now = seconds from g_StartDate to the sim time (call 0x4b83b0 at 0x4b2956) and drops a contact when the unsigned `now - m_samples[0].m_time` (contact +0x34) exceeds its lifetime (+0x124) (`jbe` at 0x4b29a0), so a restored m_time later than now expires at the next sweep; sUnitContact::Serialize (0x4b3c10) restores the samples unchanged. Not shown: that the start date can differ between save and load. Evidence that would settle it: load an in-mission save and log, in Action after 0x4b2956, `now` and each contact's m_time (+0x34): any m_time greater than now is the case; or log g_StartDate (0x554a8c) when saving and again after loading the save, together with PlayerSettings.cfg CrtYear..CrtMin at both moments.

<a id="mis-72"></a>
### MIS-72: TDC dials can show nonsense while an empty or reloading tube is selected

- **Verdict:** confirmed; not only cosmetic: in one rare salvo sequence it also changes a launch setting (third audit, A3-SIDE-04)
- **Where it shows:** Attack screens with the automatic TDC updating a locked target, when you switch to a tube that is empty or reloading (and then switch again). Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** Selecting an empty tube sets the TDC's torpedo speed to 0. The next firing solution then divides by zero and stores an invalid gyro angle. After the next tube switch the gyro dial, the fire-angle readout and the solution line on the attack map can show nonsense (or nothing) while an empty tube is selected. Selecting a loaded tube puts it right at the next update. A single shot is not affected (an empty tube cannot fire). A salvo can be: if the first tube of the salvo is the empty one and you fire the other tubes, the torpedoes leave with the two zero values as their settings.
- **With the fix:** For an empty tube the TDC keeps the usual default values (the same ones the game uses elsewhere: 3 and 30) instead of zero, so the dials stay meaningful. In the rare salvo case above the torpedoes are launched with these defaults instead of zeros. What exactly the two values do inside the torpedo was only partly traced: probably the running depth (about 1 m in the original, 3 m with the fix).
- **Side effects / risks:** Mostly display. One real difference from the original: a salvo fired while the first selected tube is empty or reloading uses the default values instead of zeros (see above; the user accepted this, the default stays 1). Also, in that state choosing torpedo speed setting 3.0 on the dial does nothing, because the TDC already holds that value. Saves: no effect. Multiplayer: nothing new is sent; the TDC is computed on the player's own machine and a launch is sent as usual, so players do not go out of step.
- **Switch:** `[Stability] FixTdcEmptyTubeSpeed`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** MisTDC.cpp:543-548 SelectTube sets m_fTorpSpeed/m_fTorpRunSpeed = 0 (UpdateTorpedoSpeed uses 3 / 30). CTDC::Solve (405-425) passes run speed * 0.515 to ComputeFiringSolution (UnitUtils.cpp:265), then CTubeSystem::Solve, then SH3Sim SimTdcSolve (SubTorpedoSys.cpp:767): `T = 10.0f / w->m_f11C`, `k = 95.0f / m_f11C`, so inf/NaN. ComputeFiringSolution writes *gyro/*gyro2 before CTDC::Solve's `if (!m_nSolution) return false`, so m_fGyro holds NaN but m_fFireAngle is not updated there. SelectTube copies m_fGyro into m_fFireAngle at the next switch, which is what the dials (Dials.cpp:365) and the map (NavMap.cpp:2030) show. Third audit A3-SIDE-04 (verification.md 4.1, data flow confirmed): MisTDC.cpp:549-550 `m_fTorpSpeed = torp ? torp->m_fSpeed : STAB_FIX_SEL(FixTdcEmptyTubeSpeed, 3.0f, 0.0f)` (and 30.0f / 0.0f), taken from the FIRST selected tube. The salvo loop (sh3commands/InOutCmd/SubCmd.cpp:695-720) fires every selected ready tube with `AimGun(m_sub, i, *(int *)&tdc->m_fTorpRunSpeed, *(int *)&tdc->m_fTorpSpeed, ...)`, and AimGun (:158-159) does `SetFlags(target); m_type = mode`. The single-shot branch (:631-655) fires only the first selected tube, which must be ready, so the difference exists only in salvo mode with the first selected tube empty, a later selected tube ready, and a SelectTube call in that state. `SetTorpSpeed` (:220) returns early when the dial equals the field. In the torpedo, m_type (+0xFC, amun_Torpedo::m_vFC[0]) is overwritten by Init from the torpedo's own speed table; the SetFlags word presumably becomes the running depth (SetBC, clamped 1..25 m): 0 -> 1 m in 1.4b, 3 m here (an inference, not checked). The earlier "Display only / firing is not affected" was wrong for that case. An exact-1.4b alternative (keep 0 / 0 in the fields, substitute 3 / 30 only in CTDC::Solve's call) was not taken. Runs on the player's machine (A2-EXE-03).

<a id="mis-73"></a>
### MIS-73: The automatic time-compression drop for shallow water ahead looks in the wrong direction on many courses

- **Verdict:** confirmed (settled: the check uses the world velocity, so the worse reading applies)
- **Where it shows:** Time compression near coasts and shoals. Vanilla and GWX, single player, any time the boat runs at compression near land.
- **Today (bugged):** The early warning that drops time compression when the seabed rises ahead looks only as far as the boat's northward speed allows. On east-west courses it checks little more than the boat's own position, so the stop comes very late. On southerly courses it checks the mirrored direction (east and west swapped: heading south-east checks south-west), so it may stop for land beside you and miss land ahead. On northerly courses it works as intended.
- **With the fix:** The check looks straight ahead along the boat's course, with a reach that depends on speed, as intended.
- **Side effects / risks:** More (and earlier) time-compression drops when heading east, west or south towards land; fewer false drops caused by land beside the course. This is the intended behaviour, but players will notice the extra stops. Saves: no effect. Multiplayer: no effect on other players (the check runs on the player's own machine; second audit, A2-EXE-03).
- **Switch:** `[Stability] FixShallowWaterLookAhead`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** MisTargeting.cpp:678-705 IsAreaVisible, called every 0.78 s with range 200 (Update :866). The own contact is filled at :843 with dir = m_pSelection->m_pView->m_dir (+0xF4 of the unit), i.e. CSimUnit::m_vV, "velocity (m/s, world frame)" (Sim/SimUnit.h:83), and the m_fSpeed slot = own->m_fHeading (degrees). World z is north (heading 0 = +Z, x = sin, z = cos). So angle = sign(v_north) * heading and limit = |v_north| * 200 + 200 m, probed in 200 m steps from the boat's position. Test: terrain >= own Y - 5 m, then SetTimeCompr(5). Fix: angle = heading, limit = |v| * range + 200.

<a id="a3-g2-05"></a>
<a id="a3-rev-06"></a>
<a id="a3-fixminedepthband"></a>
### A3-G2-05: Mines lie half a depth band deeper than the mission file says

- **Verdict:** confirmed in the source of the original (audit 3 verification); new in audit 3. A copying slip, but it has been the game's minefield difficulty since release, and campaigns were laid out against it. Implemented, off by default.
- **Where it shows:** Every minefield, in the campaign and in missions. Vanilla, GWX and mods. A minefield in a mission file has a depth band, `HeightIntervalMin` to `HeightIntervalMax` (for example 30 m to 15 m deep), and its mines should be spread at random inside that band.
- **Today (bugged):** The mines are spread over a band of the right height but shifted down by half of it. A stock field set to 30-15 m has its mines between 37.5 m and 22.5 m: the upper half of the configured band is empty and the lower half of the mines lies below it. In water shallower than that, those mines are under the sea bed and harmless. In practice minefields are less dangerous to shallow-running boats and to surface ships than their author intended.
- **With the fix:** Mines lie inside the configured band. Every field moves up by half its band height (7.5 to 12.5 m in the stock campaign). With the stock data that brings mines into the depth of a boat running at 15-25 m, and in four stock fields (set to 30-5 m) into the draught of surface ships. GWX's fields are set much shallower (many at 8-4 m or 12-8 m): with the fix on, its mines rise into the draught of surface ships and of a surfaced U-boat. The horizontal positions of the mines do not change.
- **Side effects / risks:** Makes every minefield more dangerous than the game has ever been; mod campaigns were laid by trial against the current behaviour. The mine's trigger radius was not looked up. Saves: no change; mines are not saved: they are placed whenever a map sector loads around your boat (game/Terrain.cpp, also after an in-mission load), with the setting in force then. The fix makes the same number of random draws as 1.4b, so nothing else in the game is shifted. Multiplayer: there is no network message for mines; each machine places the mines of the sectors it loads itself, and a boat's mine hits are computed on its own machine, so a player with another value has the mines at other depths for his own boat. Use the same value on every machine.
- **Switch:** `[Stability] FixMineDepthBand`, default 0 (the user's decision, as the verifier suggested: a known difficulty level; the fix changes every minefield, and GWX's data make it worse). 1 = mines inside the configured band; 0 = the original placement, half a band deeper.
- **Developer notes:** game/MineFields.cpp CMineItem::Place: `pos.m_fY = RANDOM_PERCENT() * depthRange * 0.01 + minDepth` with RANDOM_PERCENT() in [-50, 50) (the centred jitter used for x / z), minDepth = HeightIntervalMin, depthRange = Max - Min (SimData/OrdnanceUnit.cpp). Fix (:117-124): `(RANDOM_PERCENT() + 50.0f) * depthRange * 0.01 + minDepth`; same number of random draws, so x / z stay. Stock Campaign_SCR.mis: 78 minefields, -30/-15 (25), -30/-12 (19), -30/-13 (6), -30/-5 (4), ... ; GWX Campaign_SCR.mis: 575 intervals, 251 of them -1/0 (surface objects), then -30/-15 (32), -12/-8 (22), -8/-4 (19), -15/-6 (18) ... (fixes_game.md). A3-REV-06 (review nit, sub-part of this entry): the first version stored the draw in a float before testing the switch, which rounded it once more than the original and moved a share of the mines by one unit in the last place even with the switch off; corrected, the off arm is now the original single expression (comment at :120). Not run in the game.

<a id="a3-g2-09"></a>
<a id="a3-fixmpgeneratorshallowtest"></a>
### A3-G2-09: Generated multiplayer missions: the shallow-water check looks 10-20 km away from the chosen spot

- **Verdict:** confirmed in the source of the original (audit 3 verification); new in audit 3.
- **Where it shows:** Multiplayer, when the host lets the game generate the mission (the quick-mission generator that picks a convoy or task force from the campaign). Vanilla and GWX. It matters near coasts and banks.
- **Today (bugged):** Before it accepts a target group, the generator checks that the water around the meeting point is deep enough. It checks the wrong patch of sea: a square that starts 10 km to the north and ends at the point's western side, and does not contain the point itself. So a mission can be set in shallows where the boats cannot dive, because the patch to the north-west happened to be deep; or a good spot is rejected because that other patch is shallow.
- **With the fix:** The generator checks the 20 km square centred on the meeting point (the same number of depth samples, spaced 400 m instead of 200 m).
- **Side effects / risks:** Only which randomly chosen groups are accepted changes; with the same random numbers the generated mission can differ from the one the original would have built. No tuning depends on it. Saves: no change. Multiplayer: the generator runs on the host only and the clients receive the finished mission, so only the host's setting matters.
- **Switch:** `[Stability] FixMpGeneratorShallowTest`, default 1 (the user's decision, following the verifier's suggestion). 1 = the depth check is made around the chosen point; 0 = the original check of the square to the north-west.
- **Developer notes:** Mission/MissionGenerator.cpp (the only depth test of the generator; callers in PickTargetGroup): `c.m_dX = center.m_dX - 10000.0; c.m_dZ = center.m_dZ + 10000.0;`, snapped to the 200 m grid (x down, z up), then loops `x = j + c.m_dX; z = di + c.m_dZ` for 0..9800: x in [cx - 10 km, cx - 0.2 km], z in [cz + 10 km, cz + 19.8 km], z positive to the north. The corner offset shows a 20 km square centred on the point was meant. Fix (:304-327): from the same snapped corner, east and south, 50 x 50 samples at 400 m (2500 height samples, as before). CTerrainTiles::GetHeight uses the same GetMapSquare(x, z) convention (game/TerUtils.cpp; checked by the fix agent). Sits next to the two existing generator switches (MIS-17 FixMpGeneratorScriptedLayer, MIS-38 FixMpGeneratorServiceDates). The related finding A3-G2-10 (start time shifted by longitude) is not fixed: the right direction is unsettled. Not run in the game.

<a id="ai-01"></a>
### AI-01: After loading a save, the ships and aircraft near where the mission or patrol began (career: the home port) sail on blindly, and shore batteries never fire

- **Verdict:** confirmed by reading the source and the original binary (the full analysis is [AI_AFTER_LOAD.md](AI_AFTER_LOAD.md)); not yet tried in the game.
- **Where it shows:** After loading any save made during a mission or patrol. Vanilla and GWX, single player. A load first rebuilds the mission as it was at its start, with your boat at its start position, and then replays the save. It hits the computer-controlled ships and aircraft of that start scene, that is everything within 34 km of the place where the mission or patrol began: in a single mission usually the convoy or task force the mission is about; in a career the ships in and around the port you left from (docked ships, harbour traffic, the escort that leads you out). They stay hit for as long as your boat has never been more than 36 km away from them since the start, so in a career it shows in saves made in or just outside the home port at the beginning of a patrol. Ships met later (a convoy at sea and its escorts, and also the home port's ships when you come back at the end of the patrol) are not hit. It also hits every shore battery that exists when the save is loaded, wherever the save was made. Ships that come into range after the load are not affected (AI_AFTER_LOAD.md section 10).
- **Today (bugged):** The affected ships have no captain any more. They keep the rudder and engine setting they had when the game was saved: they run straight on for ever or turn in circles. They do not look out, do not zigzag when a torpedo comes, do not fire their guns, and escorts do not hunt you or drop depth charges. A sinking ship is never given up by its crew. Aircraft fly on in the same way. Shore batteries never open fire after a load. Loading again does not help: the same units are hit at every load. In addition, the ships of a convoy that were created by the load have their own copy of the route lying exactly on the leader's route, not beside it at their place in the formation.
- **With the fix:** After a load every ship, aircraft and shore battery is controlled again, as in a mission played without loading. Ships that have drifted off in an older session turn back to their route. Escorts start their search again from the contacts stored in the save (what they were doing at the moment of the save, for example a depth-charge run, is not stored, so they begin that again; this is how units created later always behaved). The ships of a convoy get their route copies moved sideways to their place in the formation, as in a mission played without loading.
- **Side effects / risks:** Loaded games become harder, because the enemy near you works again: escorts hunt, armed ships and shore batteries shoot, merchants evade. That is the behaviour of a mission played without loading. Not tried in the game yet (PLAYTEST.md section 6). Saves: nothing is saved differently and no save is read differently; the stopped state was never stored, it was produced again at every load. Saves of the original game and of earlier builds load correctly with the fix, and saves made with the fix load in the original game (where the bug shows again). Multiplayer: nothing new is sent. A unit is only woken on the machine that controls it; the copies of the host's units on a client stay passive as before. Multiplayer games cannot be saved and loaded, so the fix has nothing to do there. **Kill credit:** in the original, a ship of the start scene that you sink after a load is usually never booked (its stopped commander is what books a sinking), so you get no tonnage, log entry, renown or mission objective for it unless the hull breaks or reaches 500 m; with the fix it is booked when it founders, as in a game never loaded. Nothing is booked twice, and the credit goes to the last attacker as before (audit4/KILL_CREDIT.md). A ship hit before the save and not yet booked is credited to nobody after a load unless you hit it again: the last attacker is not saved (the original's behaviour for every ship; with the fix it now also applies to start-scene ships). [AI-03](#ai-03) (`FixSaveLastAttacker`, off by default) stores it in the save.
- **Switch:** `[Stability] FixAIAfterLoad`, default 1 (the user's decision, 2026-11-28). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Cause (AI_AFTER_LOAD.md sections 3 and 5): a load replays the save with every unit a slave (mode 3, Mission/MisNet.cpp OnUnitSpawned); `cmdr_AIUnit::Update` (SH3Sim/AIUnit.cpp:267) clears `running` on a slave; the end of the load makes every net object master (Multiplayer/PageModes.cpp `ConfigObject(0)` -> SIMMSG_SETNET -> `Refresh`), but `CSimAIShipNet::Refresh` (Sim/AICmdr.h, original 0x1002D580: `mov [ecx+0x84],0; ret`) lacks the base's `running = true`; `unit_CostalDefense::CreateNet` is empty, so the battery's unit has no net object, stays a slave and its commander stops itself on the next frame. Three parts, all behind the one switch. (1) and (2) SH3Sim/AIShip.cpp `SimAIAfterLoadRefresh(c)`, called at the end of `CSimAIFightNet::Refresh` and `CSimAIShipNet::Refresh` (Sim/AICmdr.h): only for a started commander that is master and still drives its unit (the unit's live record, asked with SIMMSG_QUERYKIND 0x4B911073, is the commander's `m_pGroup` and its `m_pCmdr` is the commander; `Leave` clears that pointer, so a commander that has left a sinking or removed unit stays stopped): a unit controller without a net object gets `m_bMaster = true`, and `running = true`. A slave commander is not touched, so a client's copies and a replay (mode 2) are as before. The SH3Sim variant was chosen for the batteries over an sh3.exe sweep with `ShowUnitObject(obj, true, true)` after request 0xCB: the sweep would send SIMMSG_SETNET a second time to every controller of every unit (also the collision controllers, which use the same message id), run every `Refresh` twice and call `CreateNet` on any controller that has no net object, with the ID manager's current world not set up for it; the SH3Sim variant changes one flag of the one controller class concerned. (3) Mission/MisUnits.cpp `CMisUnitsConfig::SetupGroup`: in mode 3, after `CopyWPOnAllUnits`, the new message SIMMSG_AI_RESHIFT (0xA1F7E501) is swept over each non-leader unit's object; `cmdr_AIShip::Message` answers it with `ReshiftWaypoints()` (the waypoint loop of `cmdr_AIShip::Init` with the stored station offset `m_f16C`; the leader record and world origin are still those `Init` saw, because nothing runs between `SetupUnit` and the copy). `Init` itself is unchanged. The message is only sent in mode 3 (set only by the two load pages), so never in a multiplayer session. Not settled by reading (AI_AFTER_LOAD.md section 7): whether units created by the replay are hit in the game as well (the fix does not depend on it: it restarts every stopped commander that still drives its unit when it becomes master), and the exact look. A commander that left its unit before the save is not stopped again by anything the save stores; as in the original it comes back running for units created during the replay and gives the ship up again at its next damage check (`vf39`). Settled by reading (AI_AFTER_LOAD.md section 10): a career load builds the scene at the patrol's start, the home port (the .psc copy, MisUnitsConfig SetupPlayerUnit), so the units hit are the ones SpawnUnits(true) makes there: the base, harbour and shore units and the escort out; units met later come back through the replay's message 0x72 with one slave update and keep working (no spawn bubble in mode 3: m_bServer is false, MisUnits.cpp:511). Shore batteries are hit at every load. A unit already booked as sunk (`CUnit::m_nFlags & 1`) is not restarted, so its captain stays gone after a load with `FixSunkShipsReturn` on or off (review 2026-11-28). The player boat's own `cmdr_AIHumanSub` is a `CSimAIShipNet` too and is restarted the same way; its update only keeps the hostility timer, the terrain height under the boat and the group leash, as in a game that was never loaded.

<a id="ai-02"></a>
### AI-02: A ship you sank is afloat and under way again when you come back to it (a wreck in shallow water, for example in a harbour): still credited to you, and worth nothing when sunk again

- **Verdict:** confirmed by reading the source (the analyses are [SUNK_SHIPS_AFTER_LOAD.md](SUNK_SHIPS_AFTER_LOAD.md) and [HARBOUR_AND_RESPAWN.md](HARBOUR_AND_RESPAWN.md)); not yet tried in the game.
- **Where it shows:** Vanilla and GWX, single missions and careers, with or without loading a save. The game only keeps ships as 3D objects while your boat is within about 36 km; farther away a ship is only a dot that moves along its route, and it is built again when you come back within 34 km. A sunk ship is normally removed for good: when it has gone below 500 m, when it has lain on the sea bed completely under water for 30 seconds, or when it breaks in two. Where none of that happens the wreck stays in the game: in shallow water with part of the ship above the surface (a harbour, an anchorage, a coast), or when you leave while the ship is still on its way down. Such a wreck is what the bug brings back. Players mostly notice it after loading a save, because a load is often followed by sailing away and coming back, but a load is not needed.
- **Today (bugged):** That a ship was sunk is remembered in one place only, a mark that stops the game from crediting the same ship twice. Nothing else looks at it. When you move more than 36 km away from the wreck, the game throws the wreck away with all its damage and keeps the ship as a dot on its old route, moving on at its old speed. When you are within 34 km of that dot again, the game builds the ship new from its undamaged model: it is afloat, under way, armed and manned. Its tonnage stays in your log, and sinking it a second time gives nothing (no message, no tonnage, no renown), so it only costs torpedoes. A harbour whose ships you sank at their berths looks restocked when you return on the same patrol. The dots of sunk ships are also still reported by radio as contacts. And after loading a save, a ship that was counted as sunk without really going down (the game counts a ship as sunk when it lists or trims more than 60 degrees, and some ships right themselves afterwards) gets a working captain again and steams and fights on.
- **With the fix:** Three things, all for ships the game has counted as sunk. (1) Such a ship is never built again: when you come back, its berth or its place at sea is empty. Everything you did not sink is there as before. (2) It is no longer reported as a radio contact, and it is not counted in the size of a reported group. (3) At the end of a load, every ship that is in the game and already counted as sunk has its captain taken off at once, so it stops its engines and does not sail or shoot again; a real wreck is not affected by this, it lies where it lay.
- **Side effects / risks:** *It lasts for the running patrol only.* The game builds the whole campaign new from its files at the start of every patrol, and the mark is not stored anywhere outside the running mission, so on your next patrol the harbours are full again, exactly as in the original; nothing can be emptied for the rest of a career. *The wreck does not stay either:* after you have been more than 36 km away there is neither ship nor wreck at the place (the original throws the wreck away as well; the fix only stops the intact copy from appearing). *What still comes back:* a ship that goes down so slowly and upright that the game never counts it as sunk (no "ship sunk" entry, no tonnage) is still an ordinary member of its convoy; if the convoy sails more than 36 km away from you while she is sinking, she vanishes and is back in formation, intact, when you meet the convoy again. That case was looked at and left as it is (the user's decision). *Ships sunk by others:* a ship that sank without a recorded attacker (a collision, a grounding) or by another ship's or aircraft's fire is counted as sunk by the game too, only credited to nobody, so it does not come back either. (The analysis papers say such a ship is not marked; the code shows it is, see the developer notes.) A human player's boat in multiplayer is not touched by any of this. Not tried in the game yet (PLAYTEST.md section 7). Saves: nothing is saved differently and no save is read differently. A save made with the fix loads in the original game (it simply contains no rebuilt copy of a sunk ship), and saves of the original game and of earlier builds load with the fix. If such an older save already contains a sunk ship that had come back, she is there again after the load, because a load repeats what the session did; with the fix she then lies stopped without a captain, and she is gone for good once you have been 36 km away. Multiplayer: nothing new is sent. Only the host decides which ships are built, and the clients build what the host tells them, so the host's setting is the one that counts for the ships; the radio contacts are worked out on each machine from the same data, by that machine's setting. Multiplayer games cannot be saved and loaded, so part 3 has nothing to do there.
- **Switch:** `[Stability] FixSunkShipsReturn`, default 1 (the user's decision, 2026-11-28). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** The mark is `CUnit::m_nFlags & 1`, set only by `CMisUnitsConfig::RegisterKill` (Mission/MisUnits.cpp; called by `OnUnitDestroyed` on the server and by the handler of the logged message 0x77 in Mission/MisNet.cpp, so a load and a client set it too) and read in the original only by `OnUnitDestroyed` against double booking. `OnUnitDestroyed` returns without booking only when the unit's own object has no `ColisionableObject` controller (0x3420F55B); with the controller and no attacker (`m_nAttacker` -1, a nil id) it posts 0x77 and `RegisterKill` sets the bit with no killer. Despawn: `ReleaseDistantUnits` / `ReleaseUnit` destroy the object and keep the unit; respawn: `SpawnUnits` / `UpdateUnits` -> `SetupUnit` clone the model, no test of the bit. The mission is rebuilt from the campaign files at every `CGameSim::LoadScene`, which is why the bit lives for one patrol. Three parts behind the one switch. (1) Mission/MisUnits.cpp `UpdateUnits` (and the `!force` path of `SpawnUnits`, which has no caller: both calls in game/scene.cpp pass `true`, at a scene start, when every bit is clear): a loose unit with the bit is skipped before the create message 0x72 is posted (`MisUnitIsSunk`; units with `Commander` 1 or 2, human boats, are left to the original code). These loops run only with `m_bServer` (false while a save is replayed: `Init`, mode 3), so a replayed or received 0x72 is obeyed as before (MisNet.cpp `HandleMessage`, unchanged). Groups: a booked unit is always loose in a normal game, because the master commander's `Leave` (SH3Sim/AIUnit.cpp) hands the formation over (0x75), detaches the unit (0x74) and only then books it (0x77), and units join groups only when a mission or a random group instance is built. As a guard, `DetachSunkMembers` runs on the server when a group is about to be spawned: members with the bit are taken out with the same two original messages (a sunk leader hands over to the first living member with `SetGroupLeader` first, so the group is never left leaderless; when nobody is alive every member is detached and `RemoveUnitFromGroup` deletes the group), then the loop looks at the same index again. So `SetupGroup`, `CopyWPOnAllUnits`, the leader distance test of `ReleaseDistantUnits` and the report timers never see a sunk leader, and client and replay follow through 0x74 / 0x75. Skipping members inside `SetupGroup` was rejected: the replay of an older save would then build fewer objects than the session that wrote it did. (2) Mission/CampaignRadioMessages.cpp `ReportUnit` returns for a unit with the bit (this covers `ReportContacts` and the timer path `UpdateRadioReports`; the random draws of the timer path are made as before, so the random sequence is unchanged); `ReportGroup` counts only members without the bit and reports from the first living member when the leader has the bit, or not at all when none is left (a guard, as above). (3) `CMisUnitsConfig::ReleaseSunkCommanders` (Mission/MisUnits.cpp), called from `CPageGame::ResetAlpha` (SH3/Pages/PageGame.cpp) right after request 0xCB, i.e. after `CPageModeB::Run` (Multiplayer/PageModes.cpp) has replayed the save, applied the `.isf` and run the `ConfigObject(0)` loop, in which AI-01's `SimAIAfterLoadRefresh` restarts the commanders; no frame runs in between. For every spawned unit with the bit (not a human boat) it sends the commander the leave message 0x2DD7AA02 with p1 0, the same call as `obj_Hydro::Destroy` makes; the commander is found as that function finds it, at +0x04 of the unit record (`CTypeID::m_lTypeID` of the `CUnit`, SH3Sim's `SAIGroup::m_pCmdr`: set by `cmdr_AIUnit::Init`, cleared by `Leave` and by the commander's destructor). `Leave` unlinks the commander, clears that pointer and stops the ship; `OnUnitDestroyed` returns at the bit, so nothing is booked twice. Order with AI-01: the release comes after the restart, and `SimAIAfterLoadRefresh` does not restart a commander whose unit record no longer points at it, so the ship stays released. It does nothing with the switch off, or when the load failed before the objects were made master (`m_bServer` is then still false); a load that fails after that point (replay.tmp / save.tmp not opened) still releases them, which is harmless. Not done, on the user's decision: keeping a group spawned while a sinking member is near (SUNK_SHIPS_AFTER_LOAD.md 11.2). Not run in the game.

<a id="ai-03"></a>
### AI-03: A ship you hit before saving that sinks only after you load the save is credited to nobody (the fix adds entries to the in-mission save)

- **Verdict:** confirmed by reading the source and the original binary (the analysis is [audit4/KILL_CREDIT.md](audit4/KILL_CREDIT.md), finding D1); not yet tried in the game. The fix changes what an in-mission save contains, so it is off by default.
- **Where it shows:** Vanilla and GWX, single missions and careers, after loading a save made during a mission or patrol. The game credits a sinking to the last unit whose weapon hit the ship, at the moment the ship is counted as sunk (when it has taken on most of the water it can carry or lists beyond 60 degrees, which can be minutes after the hit; otherwise when it breaks in two or passes 500 m). The case: you torpedo a ship, it settles slowly, you save before the "ship sunk" entry appears, and later you load that save.
- **Today (bugged):** Who hit a ship last is not stored in a save. After a load every ship has "nobody" as its last attacker until it is hit again. A ship that was hit before the save and goes down after the load without a new hit is counted as sunk for nobody: no tonnage, no entry in the captain's log, no renown, no progress of a "sink ..." objective. Once it is counted it can never be credited again, so shooting at the wreck afterwards does not help. Only a new hit of yours before the ship founders gives you the credit.
- **With the fix:** With the switch on, a save also records, for every ship that has been hit and is not yet counted as sunk, who hit it last. After loading such a save the ship has its last attacker back before the game runs on, and its sinking is credited as in a game that was never loaded: to you when the last hit was yours, to nobody of consequence when it was another ship's, an aircraft's or a shore battery's (their kills are counted, but only yours feed the log, the tonnage and the objectives). A hit after the load replaces the stored attacker as usual. A ship that was only damaged by a collision or by running aground has no attacker and gets none.
- **Side effects / risks:** **Save compatibility.** With the switch on, an in-mission save gets extra entries in its `.isf` file (the file with the state of every object): one small record of a new kind per ship that has an attacker. The other twelve files of a save are unchanged, and the career file is not touched. The three ways such a save can be loaded: (a) *this build, switch on:* the attackers are put back. (b) *this build, switch off* (`[Stability] Enabled=1`): the entries are still read and the attackers put back; the next save made with the switch off contains no entries again. (c) *the original game, GWX's exe, or this build with `[Stability] Enabled=0`:* by the code they load the save normally and skip the entries, because the game's reader passes over any record whose type it does not know by the record's stored length (checked in the original MessageNet.dll); the sinking is then credited to nobody, as always there. Case (c) has **not been tried in the game**: treat saves made with the switch on as not save-compatible until it has, and back up your saves before switching it on. *Older saves and saves made with the switch off* contain no entries and load exactly as before, with the switch on or off; a ship hit before such a save still needs a new hit. *What is not restored:* an attacker that no longer exists when the game is saved (it was sunk and removed) is not stored; a game that was never loaded credits such a sinking to nobody as well. If a stored attacker other than you cannot be found again as the same kind of unit after the load, the ship is left without an attacker (the original behaviour) rather than credited to somebody else; your own hits do not depend on that, they are stored as "the player's boat". A ship of the start scene (AI-01) is covered like any other. Multiplayer: nothing changes; multiplayer games cannot be saved during a mission, the entries are written in single player only and are never sent over the network. Not tried in the game yet (PLAYTEST.md section 9).
- **Switch:** `[Stability] FixSaveLastAttacker`, default 0 (the user's decision, 2026-11-28: a fix that changes what a save contains is off by default, like FixLargeMessages, FixSaveWindowMessages and FixPortTorpedoLoadout). 1 = saves record the last attackers, 0 = saves are the original's. The switch decides only what is written; an entry that is in a save is used whenever `[Stability] Enabled=1`.
- **Developer notes:** The attacker is `ColisionableObject::m_nAttacker` (SH3Collisions, +0x174), written by `ApplyDamage` from the shooter's crew link: the mission unit id (`CUnit` +0x3C, SimData's own id manager, 0x8000 ids) of the unit whose weapon hit; `CMisUnitsConfig::OnUnitDestroyed` (Mission/MisUnits.cpp) reads it from the dying ship's own controller and resolves it with SimData's `FindObject`. It is neither in `ColisionableObject::Serialize` (state, hit points, sink timer) nor in the log (the hit message 0x50 has destination 5). **The entry:** a message of its own, net type 0x7E (`CUnitAttackerISMsg`, Mission/MisUnits.cpp, written out there instead of instantiating MisNet.h's message templates so that MisNet.obj keeps its reference layout; the format and its helpers are in Mission/LastAttacker.h), physical destination 2 (the save file only), posted by `CMisUnitsConfig::InstantSave` (Mission/MisNet.cpp, the call of `PostLastAttackers`) behind the mission's original `.isf` messages (0x7B-0x7D, 0x7A), one per spawned, unbooked unit whose attacker is not -1: header word (length 28), type word, the mission's net id, then 22 bytes: magic "LATK", version 1, victim id, attacker id, kind (1 another unit, 2 the player's boat), a hash of the victim's class name and unit type, the same of the attacker, an FNV-1a checksum. Why a message of its own and not a fourth value in `ColisionableObject::Serialize`: the collision DLL cannot tell which unit is the player, and a new type is skipped by a reader that does not know it (`CMessenger::Update`: no creator for the type, `in.m_pos = start + header`; original MessageNet.dll 0x1000473e -> 0x100049c0), while Multiplayer's replay mux copies messages by destination and length only. The reader accepts a record only when the message has exactly the record's length (the stream's message length, `CNetStream::m_length`), the magic, the version, a valid checksum, a known kind and no nil id; anything else is ignored and the following messages are read as usual. **Identity across the load:** ids of this id manager are what the save already relies on everywhere (the create message 0x72, the kill message 0x77 with victim and killer, the per-unit `.isf` messages 0x7B / 0x7D all carry them), so a unit alive at save time has the same id after the replay; the entry does not depend on that for the player: kind 2 is resolved to `m_pPlayerUnit`'s id as it is after the load. Kind 1 is taken back only when the id names a unit of the same class and type again and is not the player's; the victim is checked the same way (`LastAttackerResolve`). The id-order concern of SUNK_SHIPS_AFTER_LOAD.md section 8 is about MessageNet's default id manager (the 3D objects' controllers), which this entry does not use. **Order at the end of a load** (`CPageGame::ResetAlpha`, SH3/Pages/PageGame.cpp): `ClearLastAttackers`; request 0xCB (`CPageModeB::Run`: the rest of the log, the `.isf` with the entries, whose `OnReceive` only stores them while the master's mode is 3, then mode 0 and `ConfigObject(0)` with AI-01's commander restart); `RestoreLastAttackers` (a unit that is booked, has no object or already has an attacker is left alone); AI-02's `ReleaseSunkCommanders`. No frame runs in between, so no commander's damage check can book a ship before its attacker is back. With `[Stability] Enabled=0` the message is consumed and nothing is restored. Tests: src/tests/Stability/test_last_attacker.cpp and test_last_attacker_off.cpp (the format through MessageNet's real messenger: written only with the switch on, read with it on and off, an older save, a reader without the type, damaged entries, the resolve rules).

## Damage, environment and effects

<a id="col-13"></a>
### COL-13: Crew and interior do not react when the boat collides or runs aground

- **Verdict:** confirmed
- **Where it shows:** Inside the submarine (control room, conning tower, radio room). Vanilla and GWX, single player and multiplayer, every time the boat rams a ship, is rammed, or hits the sea bed or a harbour wall.
- **Today (bugged):** The interior's "on collision" reactions never happen. The stock data asks for them in 32 places: the men at their stations (navigator, helmsmen, sonar and radio men, watch officer, pump man, chief) are meant to make an angry face, say an angry line and stumble when the boat collides, and two interior effects are meant to start (sparks from the ceiling fuses, and a leaking pipe flange that sprays for 5 seconds). None of this happens. The same reactions do happen for strong hits (depth charges, shells), so players only ever see them after explosions.
- **With the fix:** A real collision of your own boat with another ship, or a hard grounding, makes the crew stumble and react the way they already do for a heavy hit, and the fuse sparks and the flange leak show in the control room. A light scrape, or resting on the sea bed, does not count, and the reaction can repeat at most every 3 seconds.
- **Side effects / risks:** The strength a contact needs before the crew reacts was set by reading the code (the same level at which the game raises its dust cloud for a grounding) and has not been tried in the game: the crew might react too often or too seldom. That is why the switch is off by default. No effect on damage. Saves: no effect. Multiplayer: no effect on other players (the interior of your own boat on your own machine).
- **Switch:** `[Stability] FixCollisionCrewReaction`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** ShipDamageState registers only with the ColisionableObject's own listener list (MSG_COL_LISTENERS, ColisionableObject.cpp:573). That list gets OnHit (ApplyDamage :1004) and OnImpact (NotifyImpact :1213, called by SH3CollisionEffects::OnImpact for groundings). CShipDamageState does not override OnImpact, and its OnCollision (built for SColPair: m_fEnergyA + m_fEnergyB at +0x40/+0x44) is only ever called from SH3ColManager's own list (SH3ColManager.cpp:1296), which it never joins. So both groundings and ship collisions are lost, not only ship-ship (the entry mentions only OnCollision). Stock users: OnCollision in CH/CH2/HELMA/HELMF/NAV/POSW/POSWR/PUMP/RA/SN/SN2/UZO/UZOR/WO.dat (states Prey_Idle / ReadyForShake_Idle / Hunter...: LipsChangeSet SpeechAngry, FacialChangeSet ExpressionAngry, PlayAnimIntr *_shk1, the same block used for OnHitGreaterThan 15), GraphCelling_Sig.dat (StartTimer Sig,3 + $Gen_Sigurante) and GraphFl_03.dat (StartTimer Fl_03,5 + $Gen_Flansha_03). A fix: handle OnImpact (filter hit->m_pObject == own colobject) and register an extra listener with SH3ColManager filtered on pair.m_pA/m_pB, with a minimum energy. Implementation (2026-11-27, ShipDamageState.cpp:215-218, 336-372): with the switch on the state also registers with the scene's SH3ColManager listeners (m_pMgrRegistry; unregistered in the destructor) and overrides OnImpact. OnCollision counts only pairs with the own ColisionableObject; OnImpact only STerrainHits whose object (+0x34) is the own one (energy at +0x2C). ReportCollision is the filter: the contact counts only when 10 x energy > 1e5 (the level of SH3CollisionEffects' dust effect; untested) and at most once every 3 s (m_fCollCool). With the switch off OnCollision keeps the original statement.

<a id="col-14"></a>
### COL-14: The control-room pipe leak that should spray while the boat is flooding never appears

- **Verdict:** confirmed
- **Where it shows:** Control room of every U-boat type, vanilla and GWX, single player and multiplayer, whenever any compartment takes water.
- **Today (bugged):** The interior asks "is any compartment flooding?" and always gets "no". In the stock data this question drives one effect: a leaking pipe flange (a water spray) in the control room that should start while the boat floods and stop when the flooding ends. It never starts from flooding (its other trigger, a collision, is dead too, see COL-13), so in practice this effect is never seen.
- **With the fix:** The flange leak sprays while any compartment is flooding and stops when the flooding stops. The fix also closes a possible crash in the same test (a boat without damage-zone data, or the very first moment after the interior is created).
- **Side effects / risks:** Purely cosmetic; the effect only shows inside the boat. Mods that edited the effect (GraphFl_03) may see it for the first time. Saves: no effect. Multiplayer: no effect on other players (the interior of your own boat).
- **Switch:** `[Stability] FixAnyCompartmentFlooding`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** ShipDamageState.cpp:143-151 `if (m_pZones) return false;`. IDamageState slot 15 (HasFlood/NoFlood conditions, InteriorSMProxy.cpp:124/160) maps to CShipDamageState::HasFlooding. Stock users: only GraphFl_03.dat (State_Normal: HasFlood -> StartEffect $Gen_Flansha_03; State_Damaged_Flood: NoFlood -> StopEffect). NoFlood is today always true (so "stop" is always allowed). Crash window: ShipDamageState is created by InteriorSMProxy (no stock data contains it) and its m_pZones is 0 until its first Action; the graph only runs while the interior is rendered, which is why this has not been seen. Separate, already known: NoFloodIn tests damage, not flooding (GraphFl_02 Engines_Room spray stops only when the engine room damage is repaired). The effect is "Flansha_03"; the latent crash is a null m_pZones dereference in the same test.

<a id="col-23"></a>
### COL-23: Guns and masts may vanish from the halves when a ship breaks in two (suspected, not confirmed)

- **Verdict:** unsettled
- **Where it shows:** If it is real: at the moment a ship breaks in half (torpedoes, gunfire, ramming). Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** A ship's damage zones can be linked to a part of the ship (a gun, a mast). When the zones are set up a second time, the game deletes the linked part instead of finding it again. One way this can happen was found by reading the code: a ship sets up the zones of its two hidden halves when it is created, and the halves set them up again when the ship breaks, so a part linked to a zone of a half would be deleted at the moment of the break. Whether any stock ship has such linked zones on its halves was not established, so it is not known whether anyone sees this.
- **With the fix:** The linked part is looked up again and stays on its half of the ship.
- **Side effects / risks:** If the deletion is deliberate (cleaning up parts that the break moved elsewhere), the fix could leave duplicate or floating parts. It needs a look at a breaking ship in the game, which is why the switch is off by default. Saves: no effect. Multiplayer: nothing new is sent; each machine sets up its own copy of the ship, so players with different values could see different parts on a wreck, nothing more.
- **Switch:** `[Stability] FixZoneLinkRelink`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** DamageEffects.cpp:1074-1090 (FindLinkObject). UpdateZones (SH3ZonesCtrl.cpp:687-719) recurses into all children and siblings, so the ship's ColisionableObject::Start (ColisionableObject.cpp:510) already runs FindLinkObject on the halves' zones; Break (:351-420) then Reset()+Action(0)s each half's ColisionableObject, whose Start runs UpdateZones(half) again, now with m_pLinkObj set -> RemoveChild(linked, true, true). Debris::Start (Debris.cpp:205) is a second entry. To settle: check whether stock half objects (<ship>xx children) carry zones with LinkTo, or test in game. Implemented at DamageEffects.cpp:1088-1099: with the switch on a second set-up looks the part up under the new root (utl::FindSubObjectByInstance) and keeps the old link when it is not found there.

<a id="col-29"></a>
### COL-29: Stiebler's foggy storms: storms in rain fog are cut short because the 72-hour window is measured wrongly

- **Verdict:** worse than the entry
- **Where it shows:** Only with the community patch option FoggyStormsWeather (Stiebler's weather, on by default to match GWX). Single player, and in multiplayer on the host, who makes the weather. It acts at weather changes when the wind would exceed its maximum.
- **Today (bugged):** Stiebler's rule is: a storm may keep blowing instead of dropping to a light wind (3 m/s) if rain fog began within the last 72 game hours. Two things are wrong. First, the date is stored in a way that breaks at a month end: a rain fog that began late in a month always counts as "old" during the first three days of the next month (and likewise at New Year), so the storm drops instead of continuing. Second (not in the first audit), the "rain fog began" time is not the time it began: it is the time of the last earlier storm check, which can be hours or days old. The 72-hour window is therefore often already used up, and storms in fog drop to 3 m/s (and the fog clears) more often than the rule intends.
- **With the fix:** There are two separate keys. FixFoggyStormsMonthWrap (default 1) measures real game hours, which removes the month-end and year-end failures (a few days a month). FixFoggyStormsRainTime (default 0) records the real time at which the rain fog began; with it, long storms in fog become noticeably more frequent.
- **Side effects / risks:** Both parts differ from GWX's original behaviour. The month fix alone is a small, rare change. The rain-time fix changes how often long foggy storms happen (visibility, air cover, wave heights), a balance change, so it is a separate key and off by default (the user, 2026-11-27). Saves: no effect (this weather state is not saved; it starts fresh with the program). Multiplayer: the host's values count, because the host makes the weather for everybody.
- **Switch:** `[Stiebler] FixFoggyStormsMonthWrap`, default 1, and, separately, `[Stiebler] FixFoggyStormsRainTime`, default 0 (the user's decisions, 2026-11-27). The second one stamps the start of the rain fog with the current game time (developers: CPEnvSim.cpp, the tail of CPEnvSim_StieblerWind). 1 = the fix, 0 = the behaviour of the original patch.
- **Developer notes:** CPEnvSim.cpp:147-188. d.now is assigned only at :167 (inside the over-maximum branch); the tail :185-186 stores `rainStart = d.now`. Initial state {0,2,0,0,0}: the first test after process start always resets. 0x99999999 (no rain) is a negative int, so `now - 72 > rainStart` is true and resets. Year packing ((year - 1938) << 24) wraps the same way at New Year. Also note the fog value seen by this cave is the previous period's target (the fog for this period is rolled later in Animate). The m_pRoot + 0x82C read is not tested for a CGameSim (also in the entry). The second key is implemented in the tail of CPEnvSim_StieblerWind (CPEnvSim.cpp). Second audit A2-SIM-05: the per-field size tests of the options block in CPEnvSimInit (see the STABILITY_FIXES.md entry).

<a id="col-60"></a>
### COL-60: Radio room: the radar and sonar sets can be shown or hidden wrongly after several missions in one session (not confirmed)

- **Verdict:** unsettled
- **Where it shows:** Radio room of the Type VII, IX and XXI (the radar set and the sonar set you see there). Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** The game shows the radar and sonar sets in the radio room only if a sensor of that kind exists. It keeps a count per kind of sensor, but the counting is unbalanced: when certain internal sensor templates are destroyed they are subtracted from the wrong kind (a sonar from the radar count, a radar warning receiver from the sonar count), and the counts are never reset. If that happens at each mission end, the counts go wrong over a long session without restarting the game, and from then on a set can stay visible although no radar is fitted, or be missing although one is. Whether the templates really are destroyed between missions was not established.
- **With the fix:** the counts stay balanced, so the equipment models follow the sensors that exist.
- **Side effects / risks:** Even with correct counts the rule is "any sensor of that kind exists in the scene" (enemy radars included), not "fitted on my boat"; the fix does not change that. Cosmetic only. Saves: no effect. Multiplayer: no effect on other players (the interior of your own boat).
- **Switch:** `[Stability] FixSensorStationCount`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour (with `[Stability] Enabled=1` a crash-safety bound of the counters stays active; see the developer notes).
- **Developer notes:** SensorData.cpp:190 (copy ctor `g_nSensors[m_nSensorType]++` with the raw type for clones of templates), :196-201 (destructor decrements index i where type == 1 << i), :224 (Action turns the type into a mask), :467 (SensorStation tests g_nSensors[raw]). Stock: Sensors.dat has SensorType 0, 1, 2, 3, 4 templates (2 Visual, 6 Radar, 2 Sonar, 8 Hydrophone, 4 RadarWarning instances by my count); SensorStation in NSS_Uboat7/9/21_RR.sim with types 1 (Radar) and 2 (Sonar). A destroyed never-run template of raw type 2 decrements the radar counter, raw 4 the sonar counter. To settle: find out when the Library\Sensors.dat templates are freed. Second audit A2-SIM-06 (fixed, category A under Enabled): with FixSensorStationCount=0 the original `g_nSensors[m_nSensorType]++` of the copy constructor ran with the mask of a run sensor (8, 16, 32) as index, past the 6 counters; now `else if (!StabOn() || (unsigned)m_nSensorType < 6)` (SensorData.cpp:211). So with `Enabled=1` and the switch at 0 that bounds guard stays active (the out-of-range writes are skipped); only `Enabled=0` is exactly 1.4b (re-checked 2026-11-30). With the switch on the raw type is counted (SensorData.cpp:195-220).

<a id="col-83"></a>
### COL-83: Mods: a crew member can freeze when one of his animations matches no part of his model

- **Verdict:** milder than the entry
- **Where it shows:** Nowhere with vanilla data. Mods that add crew animations containing parameter tracks ("!name!") or tracks that match no part of the character's model.
- **Today (bugged):** once such an animation exists for a character, the game believes that character is always animating, so his queued animations never play and states that wait for the animation end never leave (a frozen crew member). The stock .anm files have no "!name!" tracks and the stock clips match their models, so this does not happen in the vanilla game.
- **With the fix:** empty animations are ignored when asking whether a character is still animating.
- **Side effects / risks:** None for stock data; helps modders. Saves: no effect. Multiplayer: no effect on other players (crew animation on your own machine).
- **Switch:** `[Stability] FixAnimationEndDetection`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Anim.cpp:208-216; created node-less at :79-104 (also when every record fails FindNode). Checked Data\Animations\*.anm for `!...!\0` records: none. Consumers: SMActionInst::IsAnimating / WaitForAnim / PlayAnim (StateMachineCtl/SMActionInst.cpp:99-153).

<a id="col-85"></a>
### COL-85: Conning tower lookouts can turn their heads extremely slowly after a boat is loaded (not confirmed)

- **Verdict:** unsettled
- **Where it shows:** The lookouts on the conning tower (all tower models of the Type II, VII, IX and the XXI), vanilla and GWX. If it happens, it happens right after a boat is loaded.
- **Today (bugged):** A lookout's sweep speed and sector are converted from degrees to the game's internal unit once, the first time he becomes active. The crew scripts, however, give him his sweep speed in degrees, and the order that starts him converts it when it is stored. If a script starts or stops the lookout before that first moment, the scripted speed is converted a second time and he sweeps about 57 times too slowly (0.1 degrees per second instead of 6) until the script gives its next start order. Whether the stock scripts ever come first was not established; once a lookout has run, later orders work normally.
- **With the fix:** the conversion happens exactly once, so lookouts always sweep at the scripted speed.
- **Side effects / risks:** None expected; the fix restores the scripted behaviour. Only the look of the lookouts is concerned (what they detect is computed elsewhere). Saves: no effect. Multiplayer: no effect on other players.
- **Switch:** `[Stability] FixLookoutSweepSpeed`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** WatchMan.cpp:55-76 (SetSector / StartRotate store radians: the scripts give degrees and StartRotate 0x100124a0 converts them, re-checked 2026-11-30), :318-323 (init block multiplies RotSpeed, Left, Right, IniAngle by 0.01745; only reached while m_bActive and Left != Right). Stock: Turm*_hd.dat WatchMan Active = 1, sectors 0-90 / 90-180 / 180-270 / 270-360 (and 0-360), RotSpeed 4-7; graphs POSW/POSWR/UZO/UZOR.dat use StartRotate 6,0 / StopRotate / RotateToTarget / RotateToRest; no stock SetSector. The copy constructor resets WATCH_REF, so a clone of a running lookout converts again (templates never run, so not seen). Implemented with a per-lookout mask m_nRadMask (WatchMan.h:53; 1 RotSpeed, 2 Left/Right, 4 IniAngle = already in radians), so the init block converts only what SetSector / StartRotate did not set (WatchMan.cpp:344-346). The statement that detection is computed elsewhere rests on the sensors documentation (the visual sensor, not WatchMan, reports contacts); not re-checked here.

<a id="col-89"></a>
### COL-89: The marker shown over your submerged boat in the external view floats in the air after rough weather

- **Verdict:** confirmed
- **Where it shows:** External camera, while your own submarine is submerged deeper than the marker depth (all U-boat types, vanilla and GWX; the marker is switched by a key in the game). Most visible after a storm has calmed down.
- **Today (bugged):** the marker drawn on the sea over the submerged boat sits at the highest wave crest ever measured under the boat in this mission. After rough weather it hangs metres above a calm sea, and in a heavy sea it floats over every trough.
- **With the fix:** The marker follows the sea of the last few seconds: its height is the highest recent wave crest and sinks back by half a metre per second, so passing waves do not cover it and it no longer hangs in the air after the sea has calmed.
- **Side effects / risks:** Cosmetic, external view only. Off by default (the user's decision; not looked at in the game yet). Saves: no effect. Multiplayer: no effect on other players (your own view).
- **Switch:** `[Stability] FixSubMarkerHeight`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** UnitMark.cpp:106-107 (`h = __max(m_fWaterY, GetHeight(x, z)); m_fWaterY = h;`), m_fWaterY starts at 0 and is copied by the copy constructor. Stock: UnitMark in NSS_Uboat2A/2D/7b/7c/9b/9c/9d2/21.cam. The fade-out near the camera also uses this stale height. Implemented as a decaying maximum (UnitMark.cpp:79-83: `m_fWaterY -= 0.05f * dt`, 0.05 units = 0.5 m per second; BeforeRender still takes the larger of it and the current height).

<a id="col-91"></a>
### COL-91: Control room: the changed look of some items (a "broken" or "lit" texture) can stay on instead of following its damage effect (not confirmed)

- **Verdict:** unsettled
- **Where it shows:** Control room of every U-boat type (each has 11 to 13 such switchable textures), vanilla and GWX.
- **Today (bugged):** Some interior items change their look with a damage effect: a different part of their texture is shown to mark the item as "broken" or "lit" while the effect plays. After the first moment of a mission the game no longer finds these items when an effect starts or stops, so the changed look is never switched with its effect again. Depending on an order of events that was not established, the changed look is either shown all the time from the start, or appears the first time its effect plays and never goes away. Which items this concerns, and how it looks, could not be established from the data.
- **With the fix:** The changed look comes and goes with its effect, as designed.
- **Side effects / risks:** If players are used to some item always looking "changed", it will look different. It needs a look in the game, which is why the switch is off by default. Saves: no effect. Multiplayer: no effect on other players (the interior of your own boat).
- **Switch:** `[Stability] FixInteriorTextureEffects`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** InteriorEffectsManager.cpp:168-190 (PlayEffect scans obj->controllers only; `changer = c->IsKindOf(...)` is reassigned by every non-0x17 controller), TextureChanger.cpp:12-26 (Remove + Link to +0xA0 on the first Action). Render controllers draw while `running` (Kernel Object.cpp:651-653), so a changer that is never stopped keeps its offset. Init (Action :256-266) stops the effects with mode 2 on the manager's first frame. The items are TextureChanger controllers under the InteriorEffectsManager; "the first moment" is the changer's first Action, in which it moves itself from the controller list to the render controller list (+0xA0). Implemented at InteriorEffectsManager.cpp:179, 194-205: with the switch on PlayEffect also scans the +0xA0 list (Reset for mode 0, Stop for modes 1 and 2) and `changer` stays set once one is found.

<a id="col-93"></a>
### COL-93: Mods: interior indicator lamps can go dead after an interior part is rebuilt during a mission

- **Verdict:** milder than the entry
- **Where it shows:** Indicator lamps in the control room and conning tower (tube ready, battery, recharge, auto target). Not seen with vanilla data; only a mod that removes or rebuilds interior parts during a mission can get it.
- **Today (bugged):** All lamps share one table that tells them which game value each lamp shows. The table is handed out once, when the gauges of a mission are created, and it is thrown away as soon as any single lamp is destroyed. In the stock interiors no lamp is destroyed at a moment where this matters, so the lamps work. A mod that rebuilds interior parts during a mission would get new lamps that stay dead. Separately, a lamp whose value has no matching colour in its list would show a wrong colour.
- **With the fix:** The shared table is kept as long as any lamp exists, so lamps keep working after a rebuild; a value without its own colour takes the nearest colour of the list.
- **Side effects / risks:** None for stock data. Saves: no effect. Multiplayer: no effect on other players (the interior of your own boat).
- **Switch:** `[Stability] FixIndicatorLamps`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** SelfColor.h:26 (destructor clears s_pVariables), SelfColor.cpp:94-106. The only SetVariables caller is CGuiDials::CGuiDials (Menu/Gui/Dials.cpp:531-549), via FindCtl on the game root. Stock SelfColor only in Interior\*\*_CR.sim / _CT.sim; SensorStation (which removes models) is only in the _RR files, which have no SelfColor. Implemented behind `[Stability] FixIndicatorLamps` (default 1), SelfColor.cpp:8-15 (a live count s_nLive; the table is cleared only when the last lamp goes) and :55 (nearest colour entry).

<a id="gc-02"></a>
### GC-02: Smoke and fire never drift with the wind

- **Verdict:** confirmed
- **Where it shows:** Funnel smoke of ships, the smoke of burning ships (big and small), burning oil and its smoke on the water, and star shells. Vanilla and GWX (the same effect library unless a mod replaced it), single player and multiplayer, all the time.
- **Today (bugged):** These effects are set up to be blown by the weather's wind, but the wind never reaches them. Smoke drifts only by its own built-in push (for funnel smoke, backwards from the funnel), whatever the real wind direction and strength, so a smoke column looks the same in a calm and in a gale.
- **With the fix:** These smokes and fires lean and drift downwind, more in strong wind (at the strongest wind, 15 m/s, the added drift is roughly 10 m/s).
- **Side effects / risks:** A clearly visible change of a 20-year-old look. The built-in push stays, so the result is that push plus the wind; with a strong tail wind the smoke may look stretched. Two effects in the stock library have their own fixed wind value, which the weather's wind now replaces. Cosmetic: smoke is not used for detection. Saves: no effect. Multiplayer: no effect on other players (drawn on each machine by its own setting; players with different values just see the smoke differently).
- **Switch:** `[Stability] FixGlobalWindOnEffects`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** GlobalWind.cpp:38 `GetClassID() == 0xB056FA34` (the base class ID); the concrete generators return 0x39EEEBA5 / 0x2D4176A5. Stock data: 8 GlobalWind controllers, all in Library\particles.dat, on #Smoke_big, #Smoke_small, #Burnning_oil_smoke, #Burnning_oil_smoke_small, #Burnning_oil_fire, #Burnning_oil_fire_small, #funnel_smoke and the star shell. Authored values: GlobalWind (0,0,0) on 819 generators, (0.45,0,0) and (0.15,0,0) once each; LocalWind mostly (0,0,-0.3..-1.5) or (0,0.3..0.6,-0.3..-0.8); WindCoef 1.0 on 1286 particle types, 0 on 21. The generators read +0x70 (m_GlobalWind) in Action (FastParticleGenerator.cpp:629-632, ParticleGenerator.cpp:414-415). GlobalWind walks the object's render list (+0xA0), where the generators live. The added drift is the wind direction times wind speed / 15, i.e. up to about one scene unit per second at the 15 m/s maximum. Implemented as an IsKindOf test of the wind receiver class family (GlobalWind.cpp:41-44); second audit (sim.md): every class of the 0xB056FA34 family has m_GlobalWind at +0x70.

<a id="gc-04"></a>
### GC-04: Bow spray and wake reach full strength at too low a speed

- **Verdict:** confirmed
- **Where it shows:** Bow waves, bow spray and wake foam of every ship and of the player's U-boat (hull and conning tower), vanilla and GWX, single player and multiplayer, at low and medium speeds.
- **Today (bugged):** These effects are meant to grow with speed, from a start speed to a "full" speed set for each ship. The growth ends too early and is too steep, on every ship: U-boats reach full spray at about 6 knots instead of about 10; most merchants and escorts at about 5 instead of 8 knots; battleships and cruisers at about 15 instead of 19 knots; the conning tower's spray at about 6 instead of 10 knots. (The first audit's case of spray that never shows does not occur with the stock values.)
- **With the fix:** spray and foam grow evenly from the start speed to the intended full speed, so slow and medium speeds look calmer and full spray only appears near the authored top speed.
- **Side effects / risks:** The stock values were tuned by eye with the bug in place, so with the fix the spray at cruising speed is weaker than what players know. Cosmetic only (spray is not used for detection). Saves: no effect. Multiplayer: no effect on other players (drawn on each machine by its own setting).
- **Switch:** `[Stability] FixSpraySpeedRamp`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** GeneratorControl.cpp:183 (`m_fMax -= m_fMin`) and :243 (`/ (m_fMax - m_fMin)`): full at Max - Min, ramp width Max - 2 Min. Stock values (FastGenSpeedControl Min, Max; 198 instances in Sea, Submarine, Objects .val/.dat): (0.25, 1.0) x75, (0.15, 0.4) x66, (0.2, 0.5) x27 (U-boats, Flower, trawler), (0.18, 0.5) x15 (Turm*_hd), (0.25, 2.0) x6 and (0.25, 2.5) x2 (PT boats), (0.15, 0.5) x2, (0.3, 1.0) x2 and (0.3, 0.8) x1 (XXI). None has Max <= 2 Min. Speed is the generator's smoothed world velocity (+0xC0), in scene units per second; the knot figures assume about 10 m per unit (EnvSim: z * 8.3333e-5 degrees) and are approximate. Stock ramps in scene units per second: U-boats start 0.2, full 0.5 (roughly 4 and 10 knots); most merchants and escorts 0.15 to 0.4; battleships and cruisers 0.25 to 1.0; conning tower effects 0.18 to 0.5. Every stock speed control has a non-zero start speed, so all are affected.

<a id="gc-16"></a>
### GC-16: After loading a save, the sky (moon, stars, the sun's seasonal height) is that of the day the mission or patrol began

- **Verdict:** confirmed by reading the original binaries (2026-12-01, the audit's item 23); not yet tried in the game.
- **Where it shows:** After loading any save made during a mission or patrol, vanilla and GWX (GWX's / Stiebler's and H.sie's EnvSim.act do not change the code concerned), single player. It grows with the time between the start of the mission or patrol and the save: nothing on the first day, the full effect weeks into a patrol.
- **Today (bugged):** A load restores the time of day and the weather of the sky, but not its date: sun, moon and stars are computed for the day the mission or patrol began (in a career the date you left port), and that date then counts on from there. So after loading a save made three weeks into a patrol the moon has the phase and position of three weeks earlier (a dark new-moon night can become a bright one and the other way round, and it changes back and forth between a session played through and a loaded one), the stars are those of the earlier date, and the sun has the seasonal height of the earlier date (sunrise and sunset shift by the change of day length over that time, up to about an hour per month in spring and autumn at high latitudes). The game's own clock, the log and the calendar are right; only the sky is behind.
- **With the fix:** the sky gets the saved date at the first frame after the load, and sun and moon are computed for the loaded date and time on the next frame (1.4b computes them again only up to one sky-update period later, the scene's `UpdateTime`).
- **Side effects / risks:** Night brightness and the hours of darkness after a load change to what they were when the game was saved, so what the AI and your crew can see at night after a load is the same as in a session played without loading. Saves: nothing is saved differently; the date was always in the save (1.4b writes it and never reads it on the machine that loads), so old saves get the right sky too, and saves made with the fix load in the original game. Multiplayer: not affected (the fix acts only on the first frame after an in-mission load, which multiplayer does not have; a client takes the host's date as before).
- **Switch:** `[Stability] FixEnvDateAfterLoad`, default 1 (the user's decision, 2026-12-01). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Evidence, original binaries. (1) EnvSim.act: `SEnvMgr::SetTime` 0x10009c40 tests m_bMaster (+0x4db) first; the saved date is read only in the branch for a machine that is not the master (0x10009cd2 `mov al,[esi+0x4da]`, 0x10009cdc m_nNetDate +0x4d0 -> SplitDate 0x100081a0, 0x10009d0e clears the flag). A scan of the whole .text finds no other reader of +0x4d0 / +0x4da (writers: `CNSEnvMgrDateTimeMsg::OnReceive` 0x1000c289-0x1000c2a3, Init 0x1000d7a4). `ConfigObject` 0x10009d50: cfg 0 sets +0x4db = 1. (2) The load: sh3.exe `CPageGame::LoadGame` 0x44cd65-0x44cd6f calls the sim's Action(0), whose `sObject::Action` call (0x4d7495) reaches `EnvSim::Action` 0x1000e790: first-time `Init` 0x1000cdf0 with the mission's date (root +0x7E4 -> +0x2790..+0x2798; in session mode 3 and with the ID manager a client, Init leaves m_bMaster 0). Then request 0xCB, Multiplayer.act `CPageModeB::Run` 0x1000f610, in one call: Sync of the .sav (0x1000f678), open and Sync of the .isf (0x1000f6c0, 0x1000f6da; the messages set m_bNetDateTime, m_bNetWeather and, because the mode is 3, m_bMPMode3 +0x4dc), SetMode(0) (0x1000f6fd), then ConfigObject(0) on every object (0x1000f7ab). So at the first frame (`EnvSim::Action`: SetTime 0x1000e824, UpdateTime 0x1000e839, Animate) the manager is the master: SetTime skips the date; `Animate` 0x1000d8c0 (m_bMPMode3: m_bMaster off for this one call, 0x1000d8f0-0x1000d909) takes the weather message with its hour / minute / second. (3) The date Init gets: the mission's start date, which `CMisUnitsConfig::SetupPlayerUnit` 0x4b8de0 reads from `PlayerSettings.cfg` `[PLAYER_SUBMARINE] CrtYear / CrtMonth / CrtDay` (0x4b8e43-0x4b8e6c); the load has put the save's `.psc` there. The only writer of these keys is `UpdatePortDate` 0x440d00 (0x440e41, in base: the date of leaving port); nothing writes them during a patrol (the other `CrtYear` writer, 0x4e4e6e, is the career file's patrol section). (4) GWX's EnvSim.act (= the Stiebler kit's, same file) differs from 1.4b's .text only at 0x10003c06, 0x1000dc16, 0x1000dc9e, 0x1000ddbe; the H.sie supplement's at 0x10003c06, 0x1000dc9e, 0x1000dd4d, 0x1000dec5: none in SetTime, ConfigObject, Init or the messages. Not shown from the binary: that the scene's EnvSim object is already in the tree at LoadGame's Action(0) (it must be: the save's messages are addressed to the three message objects Init creates). Fix: EnvSim/SEnvMgr.cpp, `SEnvMgr::Animate`, where the received hour / minute / second are taken: with the switch on, m_bMPMode3 and m_bNetDateTime set, the year / month / day of m_nNetDate go into m_date (ignored unless month 1..12 and day 1..31), and m_fLastUpdate is put back by m_fUpdateTime so that the next UpdateTime recomputes sun and moon. m_bNetDateTime is left as 1.4b leaves it. Switch off: the block is skipped (one test of the switch static).

<a id="gc-06"></a>
### GC-06: The sun is slightly too low in summer and too high in winter

- **Verdict:** confirmed
- **Where it shows:** The whole outdoor world (sun position, light level, dawn and dusk), vanilla and GWX, single player and multiplayer, all the time except near the equinoxes (March and September).
- **Today (bugged):** The sun's path over the year is slightly wrong (by up to 0.65 degrees, most at midsummer and midwinter). Summer days are shorter and winter days longer than in reality: at 50 degrees north by about 8 minutes a day at midsummer or midwinter (4 minutes at each end of the day), at 60 degrees by about 16 minutes, at 65 degrees by about 33 minutes; near the Arctic Circle the midnight sun can dip below the horizon. Dawn and dusk light, and with it the night conditions the AI uses, shift by the same few minutes.
- **With the fix:** sunrise, sunset and the sun's height match the real astronomy for the date and place.
- **Side effects / risks:** A small shift of when night begins and ends (detection by night, star shells, searchlights, air strikes at night), so a tiny balance change in the direction of realism. Saves: no effect; the sun is computed anew from the date and is not replayed from a save (second audit, A2-SIM-07). Multiplayer: every machine computes the sun for itself, so all players of a session should use the same value; otherwise their light levels differ by a few minutes at dawn and dusk, and each machine judges night-time spotting for the units it controls by its own light. The shared game state does not go out of step.
- **Switch:** `[Stability] FixSunDeclination`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** SEnvMgr.cpp:984-995 (SunEquatorial returns sin(eps) sin(L)), :1077-1090 (SunHorizontal passes it as dec), :1021-1036 (HorizontalCoords uses tan(dec), sin(dec), cos(dec)). Error delta - sin(delta) = 0.0113 rad at 23.44 degrees. Day-length figures are geometric (altitude 0, no refraction), computed with cos H0 = -tan(lat) tan(dec). "The sun's path" = the declination. Second audit A2-SIM-07 (verification.md): SunHorizontal is frame-time code; the one mission-logic user of darkness, UpdateAirStrikes, is server-only; different values give an asymmetry between players, not diverging shared state, and no save effect (the audit README's "FixSunDeclination ... replay differently" was withdrawn).

<a id="a3-col-02"></a>
<a id="a3-fixzonesforcemultiplier"></a>
### A3-COL-02: Option: use the cargo explosion strengths written in Zones.cfg (the original game ignores them)

- **Verdict:** confirmed against the original binary (audit 3 verification, both code listings, the built-in table and both Zones.cfg files read); new in audit 3. The bug that was fixed was ours: before the third audit our rebuilt game read these values although the original 1.4b never does. That correction has no switch and is described in STABILITY_FIXES.md, section "Reconstruction corrections" (A3-COL-02). This entry is only about the optional switch.
- **Where it shows:** Ships (and other targets) whose damage zones carry ammunition or fuel: the secondary explosion when a magazine or fuel bunker goes up. Vanilla, GWX and any mod with its own `data/Zones.cfg`; single player and multiplayer.
- **Today (bugged):** `data/Zones.cfg` has the settings `AmmoForceMultiplyer`, `FuelForceMultiplyer` and (possible, in no shipped file) `CustomForceMultiplyer` in its `[Global Params]` section. The original game never reads them because of a slip in the program: it always uses 2 for ammunition, 1 for fuel and 1 for custom cargo. The stock file says 4.0 and 0.5, GWX's says 1.5 and 0.5; these numbers have never had any effect, and the game and GWX were balanced with 2 / 1 / 1. With the switch off (default) our build behaves exactly like that.
- **With the fix:** With the switch on, the values from Zones.cfg are used. The explosion force grows in proportion to the value and the blast radius faster (value to the power 1.5). Compared with the original game: stock data: ammunition explosions twice as strong with about 2.8 times the radius, fuel explosions half as strong with about a third of the radius. GWX data: ammunition explosions three quarters as strong with about two thirds of the radius, fuel as with stock. Custom cargo: unchanged (no file sets it).
- **Side effects / risks:** A real balance change: with stock data a magazine hit damages a much larger part of the ship (and anything near it), fuel hits much less. Meant for modders who want to tune these values; a mod's Zones.cfg values were never tested by its authors because they did nothing. Saves: nothing is written differently; a save can be loaded with either setting (damage already done stays, later explosions follow the current setting). Multiplayer: explosion damage is part of the simulation, so all players of a session should use the same value; what exactly diverges with different values was not checked.
- **Switch:** `[Stability] FixZonesForceMultiplier`, default 0 (the user's decision, 2026-11-27; the verifier suggested off because the shipped game and GWX were balanced against 2 / 1 / 1 and stock's 4.0 nearly triples the magazine blast radius). 1 = the Zones.cfg values are used; 0 = the original game's fixed 2 / 1 / 1. Like every fix switch it needs `[Stability] Enabled=1`.
- **Developer notes:** SH3Collisions/SH3ZonesProps.cpp CZonesPropsData config load (original 0x100115c0, the read at 0x10011ca9). The original does `sprintf(buf, "%sForceMultiplyer", m_fFactor)`: the float is pushed as a double for `%s`; the low dword of (double)2.0 / 1.0 is 0, msvcr71 prints "(null)", so the key read is "(null)ForceMultiplyer" for all three cargo types and the built-in table (image data 0x10020150: None 0, Ammo 2.0, Fuel 1.0, Custom 1.0) stays. Our reconstruction had `sprintf(buf, "%sForceMultiplyer", m_szName)`. Now: `STAB_FIX(FixZonesForceMultiplier)` -> the name form; else `strcpy(buf, "(null)ForceMultiplyer")` (the original's effective key without its undefined sprintf). Use: DamageEffects.cpp `EF = volume * 1000 * factor * 0.5`, `MaxRadius = range * factor * ~sqrt(EF * 0.01)`. Data: stock Zones.cfg :2698 `AmmoForceMultiplyer=4.0`, :2700 `FuelForceMultiplyer=0.5`; GWX :3007 1.5, :3009 0.5; no Custom key in either; stock zone types: 18 Ammo, 9 Fuel, 4 Custom, 162 None. SaveConfig (message 7001, the zones editor's; no image sends it) would write the factors in memory under the real key names. Not run: msvcr71 printing "(null)" (the string is in the DLL). docs/mechanics/sh3collisions.md:72 still describes the key as honoured.

## Sound, cameras, sensors and multiplayer

<a id="mp-25"></a>
### MP-25: In fog at night, far targets can be easier to detect than near ones (H.sie night vision with a low factor)

- **Verdict:** milder than the entry (the degenerate cases are not reached with stock data); one plausible trigger exists with the H.sie night-vision option
- **Where it shows:** How well you and the AI units detect each other by eye in fog. Vanilla and GWX settings: never. It can only happen at night with [HSie] NightVisionFix=1 and NightVisionInExe=1 and a NightVisionFactor well below the default 0.5 (below about 0.25). Single player and multiplayer.
- **Today (bugged):** With stock settings nothing is wrong. With the low night-vision factor the fog rule turns upside down at night: beyond the distance where fog starts, the farther away a target is, the easier it is to see. Two other suspected cases (a target seen exactly head-on becoming invisible, a division by zero in fog) do not occur with stock data.
- **With the fix:** No change with stock settings. With the low night-vision factor, fog at night acts as a hard edge: nothing is seen beyond the distance where fog starts, instead of far targets being seen better than near ones. Switch off: the original formula.
- **Side effects / risks:** None for vanilla / GWX defaults (NightVisionFactor 0.5 keeps the normal order). Developers: do not "skip the aspect term" when the area is 0, that would make a target easier to see, while today's result (unseen) is the correct limit of a very thin target; the fix clamps the width instead. Saves: no change to any save file; a save loads the same with the switch on or off. Multiplayer: nothing new is sent; detection is computed on the machine that owns the unit, so with the low night-vision factor all players should use the same value (no difference with stock settings).
- **Switch:** `[Stability] FixSensorDivisions`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Sensors/Sensors.cpp 476-478 (width clamped to obj+0x124 = CSimUnit box size x; +0x12c = box length; +0x94/+0xac are orientation-matrix entries, not velocity), 632-634 (fog), 655-661 (aspect). g_fSensorLight / g_fSensorMoon are visibility * scene fog start/end (game/scene.h +0x7a8 m_fogAbove.start/.end, set from env fog7a8/fog7ac in scene.cpp:1338), not "light"/"moon". CP_SENSORS_NIGHT_FOG (CPHsieSensors.cpp SensorNightFog) scales only the end value; the ini allows NightVisionFactor 0.2..1. Defaults from EnvSim/Fog.cpp FogTable (near 0.5, far 2.0); I did not check whether per-weather data overrides them. Stock Sensors.cfg: Visual aspect 0.9, Radar aspect 1, Sonar aspect 1, fog factor only for Visual. Range 0 needs two units at the same point; a sweep period of 0 is not in the stock data I looked at.

<a id="mp-26"></a>
### MP-26: Mods: a sensor arc written across north (for example 340 to 20 degrees) makes the sensor blind in that sector

- **Verdict:** milder than the entry (stock data never uses wrapping arcs, so no effect today)
- **Where it shows:** only with modded sensor data (data/Library/Sensors.dat or a mod's equivalent) that writes an arc as e.g. 340..20. Vanilla: no effect. GWX: not checked, presumably split like stock.
- **Today (bugged):** stock data always splits arcs that cross north into two pieces (for example bearings 0..20 plus 340..360, or 0..170 plus 190..360 for the hydrophone's rear blind sector), so every sensor works. A mod that writes one crossing arc gets a sensor that is blind in that whole sector.
- **With the fix:** An arc written with "from" larger than "to" is read the short way round the dial across north, so the sensor works in that sector. Arcs written in two pieces behave exactly as before. Switch off: such an arc stays blind.
- **Side effects / risks:** None for stock data (same result for every arc with from <= to, end points included). A mod that relies on a crossing arc being blind would change, which is unlikely to be intended. Saves: no change. Multiplayer: nothing new is sent; detection is computed on the machine that owns the unit, so with such mod data all players should use the same value (no difference with stock data).
- **Switch:** `[Stability] FixSensorArcWrap`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** confirmed Sensors.cpp 556-584 uses Menu/RadioReports.cpp IsAngleOutside (`a >= from && a <= to`); IsAngleBetween (0x490890) wraps only when to < from, otherwise it is the same test. Parsed Sensors.dat: 34 BearingMin/Max pairs, all with from <= to (0/360, 0/20 + 340/360, 0/170 + 190/360, 0/160 + 200/360, 10/150 + 210/350, 0/120 + 240/360, 0/140 + 220/360); ElevationMin/Max 0/180 everywhere. The doc wording in docs/mechanics/sensors.md:109-110 ("outside ... blind arcs") is wrong and should say "inside at least one of the sensor's arcs".

<a id="krn-61"></a>
### KRN-61: Stiebler's smoke / torpedo speech lines fail for voice numbers 10 and above

- **Verdict:** milder than the entry (stock voices are 1 to 9, where it works)
- **Where it shows:** The two spoken lines of the Stiebler options SmokeOnHorizon ("smoke on the horizon" instead of "ship spotted") and AirTorpedoFido (the sonar man's torpedo warning). Only with mods that add crew voice folders numbered 10 or higher; vanilla has the voice folders 1 to 9 (data/Sound/Speech/1..9), where the lines work.
- **Today (bugged):** with stock voices the substitution works: the watch officer says "smoke on the horizon" instead of "ship spotted", and the sonar man warns of an incoming torpedo. With a voice folder of two or more digits the test misses and the normal line plays.
- **With the fix:** Crew voices 10 and above get the substituted lines too. Switch off: Stiebler's original behaviour (voices 1 to 9 only). In both settings a very short phrase name can no longer be read past its end.
- **Side effects / risks:** None for stock voices (same result). The substituted sound files are needed, as today. Saves: no change. Multiplayer: sound on your own machine only.
- **Switch:** `[Stiebler] FixSpeechVoicePrefix`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the behaviour of the original patch.
- **Developer notes:** SH3Sound/CPSound.cpp 37-58 (`file[2]`, `file + 8`). The prefix comes from LipsSync::Say (LipsSync.cpp:184-190): itoa(variant) + "\" + phrase, variant clamped to 0..100 (else 1); the variant is CCrewFigure::m_index (FIGURE_MSG_INDEX), set from the crew record (SH3/Game.cpp SetupSlot `m_34 = g_crew[..].m_cc`). Note also that the substitute names ("WaO_K_SmokeHorizon", "SoM_K_IncomingTorpedo") are returned without a voice folder, as in Stiebler's cave.

<a id="ini-parser"></a>
### INI-PARSER: Data-file values padded with spaces or tabs are misread (GWX's crew-efficiency sensors, Zones.cfg critical zones, names not found)

- **Verdict:** confirmed (original 1.4b bug of FileManager.dll, checked by disassembly and emulation of the original DLL; added 2026-11-29)
- **Where it shows:** every game data file read through FileManager's ini reader whose values are padded. A value runs from after the last `=` to the first `;` or the line end, spaces and tabs included, and no reader trims it. Stock 1.4b, GWX and OneAlex data all have such values; the visible ones: Sensors.cfg `<type> uses crew efficiency=true<tabs>;[true or false]` (stock 3 sensor types, GWX / OneAlex 6) reads as false, so the crew-efficiency multiplier (0.5 to 1.0) of those sensors never works; Zones.cfg `[NKeel] Critical=Yes<24 spaces>` (GWX / OneAlex) reads as No; Terrain/Locations.cfg OnLand (GWX / OneAlex, 10 locations); Menu/cfg/Dials.cfg `RelativeDrag=Yes ;added` (GWX dials 3-5); names that are looked up and not found: Zones.cfg `Category=Engines Room<spaces>` ([NEEngineRoom], [AISEngineRoom]), OneAlex's `CargoType=None ` ([NFlotUpper]), Sea/CargoDef.cfg NodeName with a tab before the comment (GWX / OneAlex), OneAlex's AFB_Beaufighter.eqp `LinkName=Rocket_rack1 `, a GWX multiplayer mission's `Class=BBRevenge `, OneAlex's Commands_en.cfg `Name=Rise_UZO<tab>;...` / `Name=Lower_whole_UZO<tab>;...`. Numbers read with atoi / atof tolerate the padding, but a number padded to 32 characters or more (64 for doubles) falls back to the default. 1.4b also leaves the lookup key of a section line that holds only a comment uninitialised (GW-NewSection, which GWX's patched FileManager.dll fixed).
- **Today (bugged):** the padded values above read as false / No, the padded names find nothing (the zone has no compartment, the equipment is not mounted, the unit class or command is missing). (A comment-only section line could also make other sections of its file be found or missed at random: GW-NewSection, now always fixed without a switch.)
- **With the fix:** the spaces and tabs in front of an inline `;` comment are not part of the value; the number, yes/no and true/false keys ignore leading and trailing blanks (their length limit applies to the trimmed text); the names above are looked up without their blanks (the value in memory stays as it is). Values without a comment keep their blanks exactly (menu and message texts use leading and trailing spaces, e.g. en_menu.txt `33= Mission completed`). So in GWX and OneAlex the radar, sonar, hydrophone and the other sensors marked "uses crew efficiency" now depend on the crew's efficiency as their data says, and the GWX keel zone is critical.
- **Side effects / risks:** the game plays as its data was written: GWX's and OneAlex's sensors get weaker with a tired or unskilled crew (efficiency 0.5 to 1.0), stock 1.4b's three affected sensor types likewise. A file the game writes back (SaveFileAs) loses the padding in front of a comment: `x=true<tabs>;c` is saved as `x=true;c`; no value text or comment is lost. Saves: no format change. Multiplayer: every player should use the same setting (sensor results differ).
- **Switch:** `[Stability] IniParserFix`, default 1 (the user's decision, 2026-11-29). 1 = the fix, 0 = 1.4b's parser; like every switch of this list it needs `[Stability] Enabled=1`, so `Enabled=0` gives 1.4b's parser too. A missing key takes the default, also without communitypatches.ini. History: until 2026-11-29 this was the community-patch option `[GWX] IniNewSectionFix` (only the GW-NewSection part), briefly `[GWX] IniParserFix`; a file without `[Stability] IniParserFix` reads the old `IniNewSectionFix` from `[Misc]`, then from `[GWX]` (the old name of `[Misc]`), so an older file keeps its setting. The GW-NewSection part ([STABILITY_FIXES.md](STABILITY_FIXES.md#gw-newsection)) is **not** under this switch: the hash of a comment-only section is always zeroed, also with the switch 0 and with `Enabled=0` (FileManager/IniFile.cpp `CIniFile::NewSection`, `s->hash = 0` outside every gate; the user, 2026-11-29). It was part of this switch only briefly on 2026-11-29, and a category A fix of `Enabled` before.
- **Developer notes:** `STAB_SWITCH(IniParserFix, 1)` in each file that uses it (Stability/Stability.h): FileManager/IniFile.cpp (CreateIniData: the padding before the comment, the comment moved left; GetTypedText for Get...Int / Float / Double / YesNo / Bool; ), the DLL asking the exe's `SH3_StabilitySwitch` export. Name lookups (Stability.h StabTrimBlanks / StabTrimCopy): SH3Collisions/SH3ZonesProps.cpp (Category, CargoType), SimData Equipment.cpp (CEquipment / CSensorCfg NodeName, LinkName), OrdnanceUnit.cpp and RandomUnits.cpp (Class) through SIMDATA_INI_NAME (SimData.h; the switch and SimData_IniName at the end of Equipment.cpp), and in the exe sh3commands/SH3Commands.cpp GetCommandID (CMD_INI_NAME_TRIM: every command name the exe looks up, also Menu.cpp's and Dials.cpp's). Without STAB_ENABLED (the byte-level builds) everything compiles to 1.4b's code. Sensors.cfg is read by a static constructor before WinMain (g_SensorsConfig, Sensors/SensorParams.cpp); the exe's SH3_StabilitySwitch reads communitypatches.ini next to sh3.exe at each request and needs nothing that WinMain sets up, so that first read already has the switch (no second read of the file). The old key: Stability/Stability.cpp kOldNames. The CPPluginOptions byte the community-patch option used is now `_reservedFm` (always 0; the layout stays). Tests: src/tests/FileManager test_fm_inifile_parser (with `--stability` the test exe links Stability.cpp as the exe and runs once per communitypatches.ini setting: the read in a static constructor, Enabled=0, IniParserFix=0 / 1, the old key in [Misc] and [GWX]; plain: 1.4b), src/tests/Stability test_stab_exe_switch (the old-key reads of SH3_StabilitySwitch).

<a id="career-status"></a>
### CAREER-STATUS: An ended career's history page never shows how it ended ("Deceased" / "The war ended!")

- **Verdict:** confirmed, an original 1.4b bug (checked in the original sh3.exe, 2026-11-29: CPageCareerHist::FillText 0x463c00 passes the program's pooled empty string 0x51da7c as the format of both sprintf calls; GWX's and H.sie's exes have the same bytes).
- **Where it shows:** the career history page (from the Captain's log, and the page shown when a career ends), for a career that has ended (the career file's "Finished" mark: the boat lost, renown below the campaign's end limit, the war over, or at 100% realism no friendly base in range at the end of a patrol).
- **Today (bugged):** the status line under "Career Name: <name> <rank>" stays empty: the page has a blank line there. In addition, CGameInfo::Init (0x4f0c60) reads the career's "WarOver" mark from the "Finished" key at start-up (0x4f2231), so in that copy of the data every ended career looks like one that ended with the war (the history page normally reads the career file again, with the right key, through ReadCareerFile).
- **With the fix:** the line shows the game's own text in orange: "Deceased" (menu string 153), or "The war ended!" (1949) when the war is over, as the code clearly meant (the second replaces the first). "Deceased" is the original's word for every other ending, also for low renown or being stranded at 100% realism. The WarOver mark is read from its own key. Careers in progress are unchanged.
- **Side effects / risks:** display only; no save or career file is written differently. Multiplayer: not applicable.
- **Switch:** `[Stability] FixCareerStatusText`, default 1 (the user's decision, 2026-11-29: the two original texts). 1 = the fix, 0 = 1.4b (both parts).
- **Developer notes:** SH3/Pages/PageCareerHist.cpp FillText (the two sprintf formats, STAB_FIX_SEL "%s" / ""); game/gameinfo.cpp CGameInfo::Init (the key name, STAB_FIX_SEL "WarOver" / "Finished"). STAB_SWITCH(FixCareerStatusText, 1) in both files. The status is the 4th string argument of the page's text format 0x522880 (an orange line of its own, without a tab, under the name line).

<a id="broken-files"></a>
### BROKEN-FILES: Broken files load silently: a cut crew file, a cut / garbled / missing .mis, a replay file with a cut last chunk, a save date out of range, invalid gameplay settings

- **Verdict:** confirmed, original 1.4b behaviour (found by the T5 format tests, src/tests/formats; the user's decision 2026-12-16, TEST_DECISIONS.md item 12: fix now). Checked in the original binaries: SimData CMission::Deserialize (0x10006ff0) loads whatever the CIniFile holds and returns 1 (0x10007070) for any file, missing ones included; sh3.exe SSaveDate::Load (0x4aa340) returns the result of the five freads (0x4aa240), no range test; Multiplayer CReplayReader::Open (0x1000b620) checks only the header (tag, version 1) and returns 1 (0x1000b72d), the reader then drops a chunk it cannot read whole (ReadChunk); sh3.exe CGameInfo::LoadCrewFile (0x4e0770) parses the file (0x51d170 CreateIniData) and fills all 121 records with the key defaults where keys are missing; Utils GameplaySettings::LoadSettings (0x10001410) reads each realism switch with GetPrivateProfileBool (anything but "true" is false), LoadMiscSettings (0x100016f0) takes the player's AlwaysAutotargeting text when it is not empty and runs atoi over it five times (a short list gives 0s).
- **Where it shows:** only with a damaged file: a crash or a full disk while a save was written (crew file, replay file), a hand-edited or tool-edited file, a file cut by a copy. Stock, GWX and OneAlex files are whole (the tests load every stock file with the fix, and every one of the 45 stock, 238 GWX and 22 OneAlex .mis files has the [Mission] and [EditorParams] sections the check looks for).
- **Today (bugged):** a crew file cut short (crew_config_<save>.cfg of an in-mission save, Crew_Career_<n>.cfg of a career) loads without a word: the records it lacks become empty posts and the crew members are gone at the next save. A .mis cut short loads its first half (units missing), random bytes or a missing .mis load as an empty mission. A save whose replay file (.sav, .isf) ends inside its last chunk loads with that chunk dropped (one message less is replayed). A save date file (.dte, replays of a career patrol) with month 13 or hour 25 sets that date. GameplaySettings.cfg: a realism switch other than true / false ("yes", "1") reads as off; an AlwaysAutotargeting list of fewer than five numbers fills the rest with 0. Nothing is reported anywhere.
- **With the fix:** a broken file is detected and not taken, and SH3Stability.log in the game folder gets one line naming the file and the problem (the file is written only then; at most 100 lines per source file and run, started anew above 1 MB):
  - crew file: whole means all 121 sections [CREW_MEMBER_0] .. [CREW_MEMBER_120], the last one ending with its last key Qual8 (every writer of the game writes them so). Loading an in-mission save (career or single mission) or a patrol start whose crew file is cut short shows the game's load error before anything is loaded, as for a missing save file (the existing paths of CPageLoadCareer / CPageLoadInMission, SH3B-08). Where the game loads a crew file without a page check (entering a career, restarting it at a patrol), the file is not loaded and the crew records keep what they held. A missing crew file is left to the game as before.
  - .mis: whole means a [Mission] section and the [EditorParams] section every mission file ends with. A broken or missing .mis is read as 1.4b reads a missing one (header defaults, no units: nothing of the broken file is taken), and Deserialize returns false (no caller tests it).
  - replay file: the chunk heads are walked from the header to the end of the file (11 bytes each, plus the data size they give); a file that ends inside a chunk is refused by CReplayReader::Open, so loading the save shows the game's load error (the path of a missing .sav). A file that ends after a whole chunk is whole.
  - .dte: the five values must be a date and a time (a four-digit year, month 1-12, a day of that month with 29 February in leap years, hour 0-23, minute 0-59); otherwise Load fails as for a missing file and the replay does not start (as 1.4b does without the file).
  - GameplaySettings.cfg: an invalid value keeps the default (the rule of communitypatches.ini, TEST_DECISIONS items 1 and 3): a realism switch other than true / false (any case, blanks around it allowed) keeps its default, false, which is also what 1.4b reads, so only the log line is new; an AlwaysAutotargeting list of the player's file that is not five integers separated by commas gives way to the list of data\Cfg\GameplaySettings.cfg (what 1.4b does for an empty one); if that list is invalid too, it is read as 1.4b reads it, with a log line.
- **Side effects / risks:** a file that 1.4b took in part is not taken at all: the in-mission save or patrol whose crew or replay file is cut does not load (the player sees the load error instead of a save that silently lost crew or a message); load an earlier save. A crew file written by another tool without the 121 sections or without Qual8 in the last one is refused (no such tool is known); a .mis written by a tool without [EditorParams] is read as missing (no such file is known; set the switch to 0 for it). No file format changes: nothing is written differently, saves of this build load in 1.4b and the other way round. Multiplayer: the replay check applies to the local save files only.
- **Switch:** `[Stability] CheckBrokenFiles`, default 1 (the user's decision, 2026-12-16: fix now). 1 = the checks, 0 = 1.4b; `Enabled=0` gives 1.4b too. A missing key takes the default.
- **Not done (USER decided 2026-12-16: left for the snapshot save system (stage 3b), which replaces this format; no side file):** a checksum for replay files. 1.4b's format has none, so a changed byte inside a chunk goes unseen. Adding one changes the file format: a trailing chunk would be handed by 1.4b's reader to the message stream as game messages, so only a side file (`<save>.chk`: size, write time and a CRC of the .sav / .isf) would keep old and 1.4b saves loading; it needs the save writers (CPageModeC::Load's commit, the save set of StabFile.h) to write it and a rule for a stale side file (a save overwritten by 1.4b). See the report of 2026-12-16.
- **Developer notes:** STAB_SWITCH(CheckBrokenFiles, 1) in game/gameinfo.cpp (StabCrewFileOk, LoadCrewFile), SH3/Pages/PageLoadCareer.cpp (types 1 and 3 before LoadCareer), SH3/Pages/PageLoadInMission.cpp (before LoadCrewFile), Menu/MapTools.cpp (StabSaveDateOk in SSaveDate::Load), SimData/Mission.cpp (StabMissionFileOk in CMission::Deserialize), Multiplayer/Replay.cpp (StabReplayChunksOk in CReplayReader::Open; also checks the .isf through MP-06's StabReplayFileOk), Utils/GameplaySettings.cpp (StabCheckSwitch in LoadSettings, StabAutoTargetingOk in LoadMiscSettings). The log: Stability/StabLog.h (StabBrokenFileLog: C runtime only, the current folder, no new imported DLL). Tests: src/tests/formats (run_tests.py): fmt_crew, fmt_mission, fmt_replay, fmt_files (.dte), fmt_gameplay check 1.4b's silent load in the plain build; their `_stab` builds (fmt_stab.h: the test is the exe, run once per setting) check the refusal / default and the log line with the switch on, 1.4b with CheckBrokenFiles=0 and with Enabled=0, and that the shipped .mis, presets and autotargeting list and every file the game's writers wrote load without a line.

<a id="gd-08"></a>
### GD-08: Interior views that sway with the boat may swing too far and too slowly (rough seas)

- **Verdict:** unsettled (the code path is confirmed; whether it happens depends on update order at mission start)
- **Where it shows:** The interior views that sway with the boat's motion: control room (fore and aft view), radio room, conning tower and the conning-tower periscope view. Vanilla and GWX, single player and multiplayer. It can happen only if the view's sway starts before the boat's own motion has started, for example on the very first frame of a mission; whether that ever happens in the game is not settled.
- **Today (bugged):** If the case occurs, the sway runs with unconverted settings for the whole mission: a much softer spring, half the damping and practically no angle limit. The view then swings more slowly and further than intended. Otherwise the sway is normal.
- **With the fix:** The sway always uses the intended settings (stiffer, better damped, limited to the 30 to 90 degrees of the stock data). Switch off (the default): the original behaviour.
- **Side effects / risks:** If the bugged case is in fact what players get at every mission start, the fix changes the familiar interior motion in rough seas. That has to be checked in the game before the default is changed. Saves: no change. Multiplayer: the view on your own machine only.
- **Switch:** `[Stability] FixInteriorSwayInit`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Data: the MechShocksPendulum controllers in data/Library/Cameras.dat. Raw against converted values: spring 1 instead of 9.81, damping 0.7 instead of 1.4, and the 45 degree limit read as 45 radians. Confirmed camera/CameraBehavior/ElasticPendulum.cpp:204 (early return while CBMech +0x40 is false) and ShocksCollision.cpp:325 (`m_bInit = true` regardless). CBMech is CSimUnitBase (0x2DD74AF8); +0x40 is CSimController::m_bStarted, set on its first Action when Init returns 0 (SH3Sim/Sim.cpp:196-212). Stock values: Elasticity 1, Dumper 0.7/0.8, MaxAngle 45/90/30, Coef 0.5 (the audit's "k 10, damping 0.8" are the class defaults, not the data). Not settled: the order of the camera behaviour Actions vs. the boat sim's first Action. Implemented in ShocksCollision.cpp (m_bConvPending: the conversion is done once the boat's controller has started).

<a id="gd-12"></a>
### GD-12: Control room view may turn around the wrong point (rare, not seen in practice)

- **Verdict:** unsettled; probably not triggered with stock data
- **Where it shows:** The two control room views (fore and aft), which turn around a pivot a short distance from the camera. Only if such a view is switched to before it has been updated once; nobody seems to have reported it, so it probably never happens with stock data.
- **Today (bugged):** If it happens, the view is placed about 5 m from where it belongs, and that wrong place stays its pivot for the rest of the mission.
- **With the fix:** Nothing changes in the normal case. In the rare case the view starts at its proper place. Switch off: the original behaviour.
- **Side effects / risks:** None in the normal case (the fix only skips the reset before the view's first update). Saves: no change. Multiplayer: the view on your own machine only.
- **Switch:** `[Stability] FixAxisRotationReset`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Cameras: AxisRotation controllers with a radius (_Dummy_Cam_InteriorFore and _Dummy_Cam_InteriorAft, radius 0.5 in Cameras.dat). AxisRotation.cpp:272-290 confirmed (m_Tr is identity and m_fRadius unscaled before the first Action, which does `m_fRadius *= 0.1` and `m_Tr = obj->local`). Reset reaches it via the 0xCE48E005 sweep in CameraManager::ActivateCamera (CameraManager.cpp:244-256; AxisRotation is category 1000, so the category-1006 Reset loop does not hit it).

<a id="gd-13"></a>
### GD-13: Station views: pointing at a crew member zooms in slightly; switching stations meanwhile leaves the new view too wide

- **Verdict:** milder than the entry: in the shipped game the steps always come in pairs, so the field of view cannot run away
- **Where it shows:** Station views inside the boat and on the bridge: when the mouse pointer rests on a crew member you can select, the view zooms in by one small step, and zooms back out when the pointer leaves him. Vanilla and GWX. The keyboard and mouse-wheel zoom are something else and are not affected.
- **Today (bugged):** The in and out steps normally alternate, so the zoom never builds up (the suspected "zoom runs away to zero" cannot happen in the stock game). One small real glitch: if you switch stations while a crew member is highlighted, the "zoom back out" step is applied to the new station's view, which then stays one step wider than normal (about 53 instead of 39 degrees with the stock view) until you switch to that view again.
- **With the fix:** Two switches. ClampCameraZoom keeps the zoom inside sane limits; it never engages in the stock game, so nothing visible changes (protection for mods). FixCrewHoverZoom removes the glitch: the "zoom back out" step is only given to the view that got the "zoom in" step, so the new station opens at its normal width. Switches off: the original behaviour.
- **Side effects / risks:** None known. Saves: no change. Multiplayer: the view on your own machine only.
- **Switch:** `[Stability] ClampCameraZoom`, default 1 (no visible effect in the stock game), and `[Stability] FixCrewHoverZoom`, default 1 (the user's decisions, 2026-11-27). 1 = the fix, 0 = the original behaviour. Developers, FixCrewHoverZoom: Menu/UnitPicker.cpp CUnitPicker::Pick remembers the camera object (camera manager query 0xce48e009) that got the zoom-in step and sends the zoom-out only while that camera is still the active one (a camera switched away from has reset its zoom itself).
- **Developer notes:** CameraParams.cpp:159-164 (E023 +0.15, E024 -0.15), Action 111-134 (m_fZoom > 0 narrows); ClampCameraZoom limits tan(fov/2) to 0.05..3. The only sender is Menu/UnitPicker.cpp:333 through CGame+0xe4 (m_cameraManager), whose default case broadcasts to the active camera (CameraManager.cpp:357-363); `was != is` makes them alternate. Keyboard zoom: sh3commands CameraCmd.cpp uses 0xce48e020/21/22 (Optical). Activation (E005) and deactivation (E004) set m_fZoom = 0 and restore the saved FOV. FixCrewHoverZoom (2026-11-27): CUnitPicker::Pick remembers the camera object (camera manager query 0xce48e009) that got the zoom-in step and sends the zoom-out only while that camera is still the active one (a camera switched away from has reset its zoom itself). A2-EXE-19 (second audit): the active-camera query runs only while a zoom-out is pending or just before a zoom-in, not on every call.

<a id="gd-20"></a>
### GD-20: Wrong or garbage grid-square numbers (for example "AO 12") in thin strips at the edges of the naval grid

- **Verdict:** confirmed (effect milder: the long strips lie mostly over land)
- **Where it shows:** Everywhere the game names a naval grid square: the map readout, contact and radio reports, the log, and the test "have you reached your patrol grid" of a career patrol. Vanilla and GWX. Only inside thin strips at the edges of some irregular large squares, plus a few wider strips at the eastern end of the grid (about 21-30 degrees East, 45-59 degrees North: mostly inland eastern Europe and the eastern Baltic coast).
- **Today (bugged):** Inside those strips the small-square number is wrong: a plausible number belonging to a neighbouring square, a garbage number, or none. A patrol grid order is compared with that wrong name, so while the boat is inside such a strip the game may not count it as being in the ordered grid (or count it in the wrong one). In rare cases a garbage number could also damage memory (not seen, but possible).
- **With the fix:** Inside the strips the last valid number of the square is shown (or no number), never garbage, and the patrol grid test uses that name. Everywhere else nothing changes. Switch off: the original lookup; the memory protection stays on in both settings.
- **Side effects / risks:** Grid names change only where they were wrong. The patrol-grid features of the community patches read the same names and are only helped. Whether any campaign patrol grid lies in such a strip was not checked. Saves: no format change; the "patrol grid reached / time in grid" state saved with a patrol can differ if the boat was inside such a strip. Multiplayer: nothing new is sent; the names are computed on each machine.
- **Switch:** `[Stability] FixGridSquareNumbers`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** spot-checked BH (AppendSub_499640, called from AppendSub_49ca80 with square - 0x2d): bands A rows 18-23 (n = 93..98) have BH (id 19) from lon -11.3 to -30 (d up to 18.7, step 1.5 -> index 12) and bands B rows 0-2 (n = 99..101) from -6.5 to -30 (index 15), against tables of 4-11 entries. So the audit's computation holds. GetName (0x49f980): lon = -x in degrees West, y in degrees North (120000 map units per degree, docs/mechanics/terrain.md), n = (lat + 38.1) / 0.9. I did not re-check every thin strip or what lies next to each table on the original stack. buf[5] in 0x499280, 0x49a4b0, 0x49aa00 confirmed. A3-SIDE-05 (third audit): the same name feeds the patrol objective: Mission/UnitUtils.cpp GetGridName -> g_pMapGrid->GetName, compared in Mission/MisEvTrigObj.cpp:328-333 (`m_bReached`, `m_fTimeInGrid += 91`, done at 86400 s). With Enabled=0 the original out-of-bounds read sees this build's memory layout, so 1.4b's exact wrong numbers are not reproducible in either setting. Implemented in Menu/MapGrid.cpp GridSubPick (the table index is clamped).

<a id="ge-07"></a>
### GE-07: A sinking ship's propeller keeps sounding on the hydrophone

- **Verdict:** confirmed (the crash/use-after-free part is not reachable with stock data)
- **Where it shows:** hydrophone station, when you listen to a ship as it sinks. Vanilla and GWX, SP and MP. Common: 49 of the 59 stock ship classes (warships and merchants) carry a separate hydrophone propeller sound.
- **Today (bugged):** when a ship starts to go under, its normal hydrophone sounds are replaced by the sinking sound, but its hydrophone propeller loop is cut loose instead of being removed. If you were hearing it at that moment, the propeller keeps turning on the hydrophone at its last volume, from any bearing, until the wreck is removed from the game. If you were not listening to it, it stays silent.
- **With the fix:** the propeller sound of a sinking ship stops when it starts to sink, as the code intends; you hear the sinking noises only.
- **Side effects / risks:** None for balance (a sound cue only). Saves: no change. Multiplayer: sound on your own machine only.
- **Switch:** `[Stability] FixSinkingShipHydrophone`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** SdShipCtl.cpp:179-188 confirmed: the test reads FLD(m_pHydro, 0x88) of the freshly created "Sink_hyd" SonarTarget (0 until its first Action), so the "hyd_propeller" SoundSource is never deleted while its SonarTarget is; SonarTarget::Action (SonarCtl.cpp:60-85) is the only thing that calls Play(0) on a loop. The dangling-pointer case needs an AmbientVolume listing "hyd" on the ship: no stock ship .dsd has AmbientVolume (only shells, torpedoes, particles, terrain locations, scene). The NULL+0x88 read needs CreateController("SonarTarget") to fail. Fix: test m_pHydroProp's sound, stop it (Message(1,0,0)) before deleting it, and do the same for the "hyd" sound.

<a id="ge-08"></a>
### GE-08: You can be pinged by an escort without hearing it, because escorts that lost contact still count as "pinging"

- **Verdict:** confirmed (H: the meaning of two of the ranked values is not fully established)
- **Where it shows:** interior and hydrophone, in convoy or hunter-group battles with several escorts that pinged you earlier. Vanilla and GWX, SP and MP.
- **Today (bugged):** the game plays the pings of only the one or two most relevant pinging escorts. Escorts that lose contact keep their last "active, close" ranking, so two such escorts can push the escort that is pinging you right now out of the ranking, and its pings are not played. You can be under active sonar search and not hear it.
- **With the fix:** only escorts that are tracking you now are ranked, so the current pinger is heard.
- **Side effects / risks:** You may hear pings more often in long battles (closer to what the code intends). It is information for the player, not a new mechanic: the escorts behave the same. Saves: no change. Multiplayer: sound on your own machine only.
- **Switch:** `[Stability] FixSonarPingRanking`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** SdDetect.cpp:107-148 confirmed: only m_fTimer = 1000 and m_nCount = -1 are reset when tracking stops; m_bActive, m_fSpeed and m_fDist stay. Ranking for an active pinger: another active entry with speed > 0 and a smaller stored distance counts; when our speed <= 0, every active entry that moves counts, and a non-moving one at a smaller or equal distance (SH3Sound 0x10003402-0x1000342d, re-checked 2026-11-30; an earlier version said "any active entry"); pings play only with m_nCount <= 1. g_pDetectList keeps every SdDetect for its life (the CListLink from the constructor), so the stale entries stay for the whole engagement. A fix should count only entries with m_nCount >= 0 (tracking this frame) or clear m_bActive/m_fSpeed when tracking stops.

<a id="ge-16"></a>
### GE-16: The interior free camera can slip through a wall at a faulty spot of the room's collision shape (not confirmed for stock boats)

- **Verdict:** unsettled (code confirmed; whether stock restriction meshes contain zero-area faces was not checked)
- **Where it shows:** Moving the camera freely inside the boat. Vanilla and GWX. Only at a spot where the invisible shape that keeps the camera inside the room has a faulty (zero-size) face; whether the stock interiors have such faces was not checked.
- **Today (bugged):** Near such a faulty face the push-back that normally stops the camera does nothing, so the camera can slip through the wall at that place.
- **With the fix:** Faulty faces are ignored and the real walls stop the camera. Switch off (the default): the original behaviour.
- **Side effects / risks:** None expected; camera only. Saves: no change. Multiplayer: the view on your own machine only.
- **Switch:** `[Stability] FixDegenerateCollisionFaces`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Camera movement: RestrictMovement against the room's restriction mesh. Utils/Geometry.cpp GetDistance (185-318): for collinear vertices every region projection gives u = 0, so region 0 and |plane . p| = 0 with the zero plane from geom->faces. IntersectSphereMesh (526-562) keeps the smallest distance. I did not parse the interior .dat meshes for zero-area faces; that would settle it. Re-check 2026-11-30 (original binaries): still UNSETTLED. Confirmed: Utils IntersectSphereMesh 0x100051a0 accepts a face through `fcomp [dist]; test ah,1; je skip` (d < dist, or NaN), the same as our `!(d >= dist)`, and GetDistance 0x10004290 gives the same results as ours with the switch off (emulation, 600/600 equal); the only caller is RestrictMovement's Push. Open: whether stock restriction meshes contain zero-area faces. Evidence that would settle it: parse the meshes that RestrictMovement uses in the stock interiors for faces with a zero cross product or a zero plane in geom->faces; or, in game, with FixDegenerateCollisionFaces = 1, log the object name and face index each time the skip at Utils/Geometry.cpp:568 fires while moving the free camera through every stock boat interior.

<a id="ge-17"></a>
### GE-17: Museum and object view: the camera may circle a point beside the model

- **Verdict:** milder than the entry (only the museum and object-view cameras use it, and their target always has geometry of its own)
- **Where it shows:** The museum and the object view (the recognition-manual style 3D view), the only two cameras that circle a model. Only for models in which a large sub-part that is shifted or rotated encloses the main part completely. Vanilla and GWX; how many models are affected was not counted.
- **Today (bugged):** For such a model the camera circles a point beside the model, and starts at a wrong distance.
- **With the fix:** The camera circles the model itself. Switch off: the original behaviour.
- **Side effects / risks:** None (viewer camera only). Saves: no change. Multiplayer: not applicable (your own view).
- **Switch:** `[Stability] FixOrbitCameraCentre`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Cameras: _Dummy_Cam_Museum1 and Dummy_Cam_ObjectView1, the only SphericalMove cameras in Cameras.dat. Case: a child part's bounding sphere fully contains the main part's sphere and that child is offset or rotated; the centre and start distance are then taken in the child's own frame. Utils/Geometry.cpp:586-613 confirmed (memcpy of sph instead of the transformed v). Correction: Spherical.cpp:42-52 walks up to the nearest object WITH geometry, so the root's own sphere is merged first (and copying it is correct). The "roots without geometry make it the usual case" remark does not apply to this caller. The other callers (SH3Collisions/Placeholder3.cpp, EnvSim/Placeholder4.cpp) are FITTED link placeholders, not real users.

<a id="ge-18"></a>
### GE-18: The free camera can dip into the corners of slanted ship parts

- **Verdict:** milder than the entry (the box is used only to keep the free camera out of ships)
- **Where it shows:** The external free camera close to a ship whose model has sub-parts turned by an angle that is not a multiple of 90 degrees. Vanilla and GWX.
- **Today (bugged):** the box around such a part is slightly too small, so the camera can dip into the corners of those parts. Ship-to-ship and weapon collisions do not use this box.
- **With the fix:** The invisible box that keeps the camera out covers slanted parts fully; the camera is held off them. Switch off: the original, slightly too small box.
- **Side effects / risks:** The camera may be kept a little further from some ships. No gameplay effect: collisions between ships and weapon hits do not use this box. Saves: no change. Multiplayer: the view on your own machine only.
- **Switch:** `[Stability] FixCollisionBoxRotation`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Geometry.cpp:100-114 confirmed (two corners only; for 90-degree multiples the two opposite corners still bound the box). m_vBox (ColisionableObject.cpp:845) is read only by SH3Collisions/TerrainCollider.cpp:272-276 (the mask-4 ellipsoid push against colisionable objects), and TerrainCollider occurs only in Cameras.dat.

<a id="a3-g2-06"></a>
<a id="a3-fixcontactaspectstern"></a>
### A3-G2-06: Contact reports say "Moving away!" for a ship that shows you its port side

- **Verdict:** confirmed in the source of the original; the verifier corrected what the player sees (it is the "Closing / Moving away" word of the report, not a "stern aspect" text). New in audit 3. Minor.
- **Where it shows:** At sea, the last word of a contact report from the watch officer or the sound man ("Closing!", "Constant distance!", "Moving away!"), as text and as speech. Vanilla and GWX, single player and multiplayer, in about one of six positions of a contact relative to your boat.
- **Today (bugged):** The game picks the word from the way the contact is turned towards you: bow towards you = "Closing!", stern towards you = "Moving away!", side towards you = "Constant distance!". The "stern" range is too wide on one side: a ship that shows you its port side (it is passing from your right to your left) is also reported as "Moving away!", while the same ship showing its starboard side is correctly "Constant distance!".
- **With the fix:** "Moving away!" is reported only when the contact really shows its stern (within 60 degrees either side of dead astern). A ship showing its port side is "Constant distance!", as for starboard.
- **Side effects / risks:** Report wording only; no effect on detection, the map or the AI. The word is still an estimate from the contact's heading alone. Saves: no change. Multiplayer: affects only the reports on your own machine; players may use different values.
- **Switch:** `[Stability] FixContactAspectStern`, default 1 (the user's decision, following the verifier's suggestion: pure report wording, no balance effect). 1 = "Moving away!" only for a stern aspect; 0 = the original behaviour (also for the port side).
- **Developer notes:** Menu/RadioReports.cpp: the bow test is `IsAngleBetween(b, 360 - limit, limit)` and the stern test was `IsAngleBetween(b, 180.0f - limit, limit)` with limit = 60 (callers pass 120, halved). IsAngleBetween with `to < from` wraps, so the stern arm accepted 120..420, i.e. after the bow test 120..300 instead of 120..240. Fix (:248-251): `to = 180.0f + limit`. Callers: RadioReports.cpp (two report builders) and sh3commands/InOutCmd/MisCmd.cpp; the aspect value 0 / 1 / 2 selects string 0x348 + aspect (840 "Constant distance!", 841 "Closing!", 842 "Moving away!") and is the same out-parameter used for the speech, so text and speech stay in step (checked by the fix agent). Not run in the game.

<a id="a3-g2-12"></a>
<a id="a3-fixcrewreporttimeout"></a>
### A3-G2-12: A crew report that has to wait is dropped too early across a full hour, or never across midnight

- **Verdict:** confirmed in the source that matches the original 1.4b (audit 3 verification, confidence high); new in audit 3. Not run in the game.
- **Where it shows:** At sea, when a crew report (a spoken and written message from an officer) cannot be given at once because other reports are still being spoken, or because time compression is running. Vanilla and GWX, single player and multiplayer. Only matters while a report waits, so it is seldom noticed.
- **Today (bugged):** Each kind of report has a waiting limit in `data/Cfg/Message_*.cfg` (`Timeout`, stock: 20 minutes for most, 5 for three of them). The game measures the wait by subtracting clock readings written as numbers (10:45 as 1045, 11:00 as 1100), so every change of the hour counts as 40 extra minutes. A report queued at 10:45 with a limit of 20 minutes is thrown away at 11:00 instead of 11:05. A report queued shortly before midnight is never thrown away the next day, because the date is ignored: it can still be spoken long after it has become stale.
- **With the fix:** The wait is counted in real game minutes, date included. A report is dropped exactly when its `Timeout` has passed, at any time of day.
- **Side effects / risks:** A few waiting reports are now spoken that used to be dropped early at the full hour, and stale reports from before midnight are dropped instead of spoken. No other change. Saves: nothing is written differently (the date and time of a waiting report were already saved); saves load in both directions. A waiting report in an old save that has no date stored keeps the old rule. Multiplayer: your own machine only (your crew's reports); nothing is sent to other players.
- **Switch:** `[Stability] FixCrewReportTimeout`, default 1 (the user's decision, 2026-11-27; the verifier suggested 1). 1 = the waiting limit is measured in minutes of game time, date included; 0 = the original clock-number subtraction.
- **Developer notes:** game/gameinfo.cpp CMsgList::GetActive (:328-343). Original: `if ((float)(time - p->m_time) <= p->m_timeout) return p;` with `time = wHour * 100 + wMinute` (SimData/SimData.cpp GetDateTimeFromSystemTime); `date` was unused. Fixed: `MinutesBetweenDates(p->m_date, p->m_time, date, time) <= p->m_timeout` when `m_date > 0 && 0 <= m_time < 2400`, else the original test (a record with date 0 from an old message file). Same class of slip as MIS-18. Stock data: `Timeout=20` in 31 entries, `Timeout=5` in 3. CrtDate / CrtTime are already in the saved [Msg%d] sections, so no format change.

<a id="a3-g2-16"></a>
<a id="a3-fixcontactrangenoise"></a>
### A3-G2-16: Map: the range shown for a contact held by active sonar becomes almost exact after a few pings

- **Verdict:** confirmed in the source that matches the original (audit 3 verification, confidence high for the code); new in audit 3. Not seen in a running game.
- **Where it shows:** Navigation map, for a contact that your crew holds only by sensors (not by sight) and that the active sonar reports repeatedly; the contact is drawn with a bearing line. Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** A sensor-only contact gets a range error of up to 10 % so the line on the map does not end exactly on the ship. For the active sonar (ASDIC: sensor type 0x04 in Sensors.h; the hydrophone is 0x08 and is not halved) this error was meant to be half as big (up to 5 %). The game halves it again at every sonar report, so after a few reports the error is practically zero and the line ends on the ship's true position. About every 150 reports a new error is drawn and the line jumps once, then shrinks again. The player gets more exact ranges than designed.
- **With the fix:** The error is drawn once per contact and halved once if the active sonar found it, then kept: the line stays up to 5 % short or long. A contact first found by another imprecise sensor keeps its up to 10 % also when the sonar pings it later.
- **Side effects / risks:** Makes the map slightly less exact than players are used to, which is why it is off by default. Saves: no format change (the error value was already saved with the contact); saves load in both directions, a loaded contact keeps the value it had. Multiplayer: each player's own map only; nothing is sent, the values need not match.
- **Switch:** `[Stability] FixContactRangeNoise`, default 0 (the user's decision, 2026-11-27, as the verifier suggested: the fix takes information away from the player; the fix round first set 1 and the user changed it to 0). 1 = the designed, lasting range error; 0 = the original, where sonar ranges become exact.
- **Developer notes:** Mission/MisContacts.cpp :320-337. Original: `if (c->m_fNoise == 0.0f) c->m_fNoise = RandomFloat(-0.1f, 0.1f); if (flags & 4) c->m_fNoise *= 0.5f;` on every report with only imprecise-sensor flags (`(flags & 0x3c) && !(flags & 0xffffffc3)`); the value underflows to 0 after about 146 halvings and is drawn again. Fixed: the halving is inside the `== 0.0f` branch. Flag letters V R S H W D M (MisContacts.cpp:260-262): 0x04 = S, the active sonar (Sensors/Sensors.cpp:808 passes the sensor's own bit). Reader: the field (+0x120) is the `ext` of CMapView::DrawVector (Menu/NavMap.cpp: the line runs to (1 + ext) times the distance). Saved at MisContacts.cpp:973. No per-contact state was added.

<a id="a3-g2-21"></a>
<a id="a3-fixcrashdivealarm"></a>
### A3-G2-21: The dive alarm rings for a crash dive order that the boat ignores

- **Verdict:** confirmed for the two command handlers that were read (audit 3 verification); cosmetic; new in audit 3.
- **Where it shows:** At sea, when you order a crash dive while the boat is already deeper than the crash-dive depth (the order then does nothing: no new depth, no flank speed). Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** The alarm bell rings although the boat does not react to the order.
- **With the fix:** No alarm when the order is ignored. A crash dive that the boat carries out rings as before.
- **Side effects / risks:** Sound only. The crew's own reaction to the order (speech, animation) was not examined and is unchanged. Saves: no effect. Multiplayer: the sound on your own machine only.
- **Switch:** `[Stability] FixCrashDiveAlarm`, default 1 (the user's decision, 2026-11-27; the verifier rated it harmless and of low value). 1 = no alarm for an ignored order; 0 = the alarm always rings.
- **Developer notes:** sh3commands/InOutCmd/SoundCmd.cpp SoundCmd::ExecuteCmd, case CMD_Crash_dive: originally `sound->Message(SNDMSG_DIVE_ALARM, 1, 0)` without a test. SubCmd's case (SubCmd.cpp) acts only `if (p1 > m_sub->m_keelDepth - m_sub->m_depth)` with p1 = the boat's crash depth (or 70). The helper `StabCrashDiveRefused()` (SubCmd.cpp:1228-1238) repeats that test for the same boat and settings, so the result does not depend on which handler runs first. Other handlers of CMD_Crash_dive (CrewAI::OnSubCommand, menu) were not read.

<a id="a3-g2-25"></a>
<a id="a3-fixcrewsoundvariant6"></a>
### A3-G2-25: Crew speech: one alert state is missing from the list that picks the voice variant

- **Verdict:** confirmed, and the missing state does occur in play (audit 3 verification, confidence high for the list); new in audit 3. How different the variants sound was not looked up.
- **Where it shows:** Spoken crew reports at sea. The speech files come in three variants per line (the files with `_K_`, `_S_` and `_P_` in their names under `data/Sound/Speech/<voice>/`); which one is played depends on the boat's current alert state. Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** The list that maps the alert state to a variant contains state 4 twice and state 6 not at all. In state 6 (the "contact" situation at its highest of three levels) the game does not choose a variant, and the line is played in whatever variant the calling code happened to name.
- **With the fix:** State 6 uses the K variant, as the pattern of its neighbours in the list shows was meant.
- **Side effects / risks:** Sound only: in that one state some lines may be spoken in another tone than before. Saves: no effect. Multiplayer: the sound on your own machine only.
- **Switch:** `[Stability] FixCrewSoundVariant6`, default 1 (the user's decision, 2026-11-27; the verifier suggested 1, low value). 1 = state 6 handled; 0 = the original list.
- **Developer notes:** Menu/SoundSM.cpp SetSoundVariant: `int types[20] = { 1, 3, 4, 4, 7, 8, 11, ... }` (K), S = { 58, 61, 63, 66 }, P = { 2, 5, 9, 10, 14, ... }; the three lists cover 1..66 except 6. The value is CGameInfo::m_1fea58, the monitoring state (not a boat type, as an older comment said): game/gameinfo.cpp `*msg = a3 + 1` (1-3) / `a3 + 4` (4-6), a3 = 0..2. Pattern: 1 K, 2 P, 3 K; 4 K, 5 P; from 6 on K K K P P per block of five (7, 8 K / 9, 10 P), so 6 = K ("4, 6" was meant for "4, 4").

## Moved to category B by the cause review

The category A cause review ([STABILITY_FIXES.md](STABILITY_FIXES.md)) found that these fixes (or part of them) change what a player sees, so they have a switch like the entries above. All are implemented; the switch names and defaults are those of the summary table (the user's decisions, 2026-11-27). Where an entry has a crash part as well, that part is fixed without a switch (category A, under `[Stability] Enabled`). KRN-70 is new (found during the cause review).

<a id="krn-70"></a>
### KRN-70: After alt-tab or a screen saver the game can run on with a black or frozen picture

- **Verdict:** corrected 2026-11-27 by the category B round: the first version of this entry ("a successful reset quits the game") was wrong
- **Where it shows:** Full-screen play, vanilla and GWX: alt-tab out and back in, a screen saver, a display mode change, a Windows security (UAC) prompt, or anything else that takes the graphics device away from the game for a moment.
- **Today:** The game waits while the graphics device is gone and then tries to get it back when Windows allows it. Normally that works and the picture returns. If it fails, the game tries again once per frame while it keeps running unseen (time passes, sounds play): the picture returns as soon as one attempt works; if none ever works, it stays black or frozen and you have to end the game from outside. In the unmodified 1.4b the second attempt crashes the game to the desktop (KRN-01); this build's crash fix makes the repeated attempts safe.
- **With the fix:** A failed attempt is repeated every tenth of a second while the game waits (nothing happens in the game meanwhile). As soon as one works, play continues. If the picture cannot be restored within 10 seconds, the game closes in the normal way and a message box says why. Switch off (the default): the original behaviour.
- **Side effects / risks:** Not tested in the game. Whether everything on screen is rebuilt correctly after a restored device depends on the graphics driver (KRN-01 lists the known gaps), and GWX's d3d9 proxy may behave differently; that is why the default is 0. When the game closes after the 10 seconds, progress since the last save is lost, as it would be when ending the picture-less game from outside. Saves: no change. Multiplayer: your own machine only; while your game waits, the other players see you as not responding.
- **Switch:** `[Stability] FixDeviceResetRetry`, default 0 until it is tested on several graphics drivers (the user's decision, 2026-11-27). 1 = a failed reset is retried, 0 = the original behaviour.
- **Developer notes:** Original flow: a successful reset returns 2, and sh3.exe's `RequestQuit` then refreshes the scene once (it does **not** quit: it sets the scene-dirty and "quit game" flags, which force one scene update, `SetupAllSlots`, the terrain draw lists and `PageInterior::SetupScreens(true)`; the flag is cleared every frame); a failed reset returned 0, and since PresentFrame (Kernel 0x100115c0) runs every frame and the device is still not reset, the next frame calls ResetDevice again: 1.4b retries once per frame while the game runs on unseen (re-checked in the binary 2026-11-30; an earlier version said "not retried"). In unmodified 1.4b that second call crashes on the NULL PrimVB at 0x10011382 (KRN-01); with `Enabled=1` the KRN-01 fix makes it safe, so the switch-off path of this build retries every frame. The first version of this entry ("a successful reset quits the game") was wrong. Fix: retry every 100 ms with the messages pumped; if the device is lost again meanwhile it waits again and the 10 s count restarts; after 10 s of failed resets, or any other device error, RecoverDevice returns 3 and WinMain posts WM_CLOSE, then shows the message box once the window is gone. Also: a WM_QUIT taken during the lost-device wait is put back instead of swallowed, and a handled message that closed the engine no longer leads to a call through a NULL device. Kernel/OTLENG_dx.CPP RecoverDevice (called from PresentFrame; an original exe ignores the 3), SH3/Main.cpp WinMain. New Kernel imports Sleep, PeekMessageA, PostQuitMessage (allowed in re/tools/check_dll.py). Related: KRN-01, the GetMessage loop that swallows WM_QUIT while the device is lost (GROUNDWORK section 3). Renamed from FixAltTabQuit (the user, 2026-11-27).

<a id="col-75"></a>
### COL-75: Mods: flags of a second flag model hang frozen while the first model's flags wave

- **Verdict:** confirmed (rare). The frozen second flag model is the category B part (this entry); a crash in the same code is category A and fixed without a switch
- **Where it shows:** Flags on ships and in harbours, when the loaded models use more than one flag model (different flag shapes; mods, possibly GWX: not checked). With a single flag model, as far as known the stock case, nothing changes.
- **Today (bugged):** Only the flag model that is animated first waves. Flags built from any other flag model never move for the whole mission.
- **With the fix:** Every flag model waves. Switch off: only the first one does, as in the original.
- **Side effects / risks:** Flags that were frozen start to move, by the same animation as the first model; nothing else changes. Saves: no change. Multiplayer: display on your own machine only.
- **Switch:** `[Stability] FixAllFlagModels`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. The category A part of this fix has no switch (STABILITY_FIXES.md).
- **Developer notes:** Flag::Action (SH3Controllers/Flag.cpp:20-97) sets g_pFlagGeom only inside `if (!g->_unk_0xa0)` (the first flag whose geometry has no draw list) by linking the root geometry into the `g_pFlagGeom` list head (`root->Link((sAutoList **)&g_pFlagGeom)`), then calls `g_pFlagGeom->Action(dt)` unconditionally. When that root geometry is freed its sAutoList unlink sets the head to its next (NULL), and a flag whose geometry already has a draw list (created by an earlier flag over the same source) never re-enters the block: NULL virtual call. Only one root is ever stored, so flags over a second, different root geometry are never animated. Category A part (no switch, under Enabled): `if (g_pFlagGeom && g_nFlagFrame != sObject::sFrame)` and the root is registered again when g_pFlagGeom is NULL (a freed root left a NULL head: a NULL virtual call, a crash to the desktop, not observed in stock play; it needs the root flag geometry freed while other flags with built draw lists survive, e.g. around mission unload / reload). B part (FixAllFlagModels, SH3Controllers/Flag.cpp:92): every flag's own root geometry is linked into the g_pFlagGeom list and every registered root is stepped once per frame.

<a id="col-77"></a>
### COL-77: Mods: objects that react to crossing the water surface can splash or disappear without touching the water

- **Verdict:** confirmed. The false splashes are the category B part (this entry); a latent crash in the same code is category A and fixed without a switch
- **Where it shows:** Shells, bombs, depth charges and debris: objects that make a splash, stop their smoke or remove themselves when they cross the water surface. Only when the object's data sets a "Depth" other than 0 for that reaction; whether stock or GWX objects do was not checked.
- **Today (bugged):** For such an object the game measures the crossing in two different ways from frame to frame (once with the Depth, once without). It can therefore "see" a crossing that did not happen: a splash effect appears in the air or under water, or the object removes itself early.
- **With the fix:** The crossing is always measured with the Depth, so the splash and the removal happen only at a real crossing. Switch off: the original behaviour.
- **Side effects / risks:** No effect on objects with Depth 0. For the others, fewer false splashes; an object that removed itself early now lives until it really crosses. Saves: no change. Multiplayer: nothing new is sent; the effect is computed on each machine.
- **Switch:** `[Stability] FixWaterCrossingDepth`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. The category A part of this fix has no switch (STABILITY_FIXES.md).
- **Developer notes:** WaterInteraction::Action (SH3Controllers/WaterInteraction.cpp:33-66): `obj->parent->world.flag` / `obj->parent->world.m` (:41-43) and `obj->parent->RemoveChild` (:63) have no parent test; with WorldLink, `while (m_bWorldLink && p->parent && !p->parent->IsKindOf(9)) p = p->parent; o->ChangeParent(p->parent, false);` leaves the clone parentless when no ancestor is a sector, and `VectorInverseTransform(o->local.t, o->parent->world, ...)` dereferences NULL; the Clone() result `o` is not tested. Separately, y is `world height - m_fDepth` on the recompute path but the plain world height on the other path, so `y * m_fLastY < 0` can flip without a real crossing when Depth != 0. Category A part (no switch, under Enabled): return when obj->parent is NULL; when no sector ancestor exists the object's own parent is used for the clone (or the clone is skipped); a NULL Clone() result is skipped (a latent NULL dereference for objects outside a sector hierarchy; stock objects live under sectors). B part (FixWaterCrossingDepth, SH3Controllers/WaterInteraction.cpp:51): `y = obj->world.t[1] - m_fDepth` on the unmoved-frame path too.

<a id="col-78"></a>
<a id="a3-side-03"></a>
### COL-78: Mods: an object that is both cut off at a plane and mirrored in the water loses the cut after its first reflection

- **Verdict:** confirmed, mods only. The lost clipping is the category B part (this entry, corrected by the third audit, A3-SIDE-03); a latent crash in the same code is category A and fixed without a switch
- **Where it shows:** Only mods whose models combine two controllers on one object: ClipPlane (the object is cut off at a plane) and WaterReflection (it is mirrored in the water). No stock and no GWX data file uses a ClipPlane controller at all (searched by name in both data trees), so nothing changes there.
- **Today (bugged):** After the first time such an object is drawn as a reflection, it is no longer cut off at its plane: the part that should stay hidden is drawn.
- **With the fix:** The object keeps its cut after reflections. Everything else is drawn exactly as in the original. Switch off (the default): the original behaviour.
- **Side effects / risks:** None for stock and GWX data. The first version of this fix (until the third audit) did something else by mistake: it changed the transparency test of reflected objects and did not restore the cut; that is corrected. Not tested in the game with a mod that uses both controllers, hence default 0. Saves: no change. Multiplayer: display on your own machine only.
- **Switch:** `[Stability] FixReflectionClipRestore`, default 0 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. The category A part of this fix has no switch (STABILITY_FIXES.md).
- **Developer notes:** WaterReflection::Action (SH3Controllers/WaterReflection.cpp:68-70): `for (sObject **p = &obj->parent; !(*p)->IsKindOf(9); p = &obj->parent) obj = *p;` dereferences NULL when no ancestor is of kind 9. AfterRender (:80-89) clears `textures[2]` and `_unk_0xa7` on every material of the object after a reflection pass, also removing a stage-2 texture another controller installed (ClipPlane). Category A part (no switch, under Enabled): the walk stops at NULL (`while (*p && !(*p)->IsKindOf(9))`) and "no sector" counts as visible. B part after A3-SIDE-03 (audit3/verification.md 4.1, fixes_dlls.md): both controllers call Tex.AddTexture("ClipPlane", ...) and get the same texture object, so the first version (save / restore of `{textures[2], _unk_0xa7}` when `textures[2] != m_pTexture`) saved nothing in the documented case and instead kept the alpha-test flag of other materials (1.4b: cleared after the first clipped reflection pass). Now BeforeRender records per material whether stage 2 holds the "ClipPlane" texture (new member m_bStage2Ours, WaterReflection.h:25-32) and AfterRender restores only those; every other material is written 0 / false as the original does. SH3Controllers/WaterReflection.cpp:6 (default 0), :88-100, :190-214. Default 0: the user, 2026-11-27.

<a id="col-96"></a>
### COL-96: Mods: a gauge or moving part driven by an animation group with an empty value range does not move

- **Verdict:** confirmed. The empty-range part is category B (this entry); the crash parts (missing names, deleted linked parts) are category A and fixed without a switch
- **Where it shows:** Instruments, gun parts and other parts that are moved together by one "MngExtAnim" animation group. Only when the group's data gives the same number for MinValue and MaxValue (an empty range): mod data; none known in stock.
- **Today (bugged):** All parts driven by such a group get an invalid position: they freeze or disappear instead of following the value.
- **With the fix:** An empty range is treated as a range of 10 (the rule the single-part animation already uses), so the parts move. Switch off: the original behaviour.
- **Side effects / risks:** None for data with a proper range. Saves: no change. Multiplayer: display on your own machine only.
- **Switch:** `[Stability] FixExtAnimEmptyRange`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. The category A part of this fix has no switch (STABILITY_FIXES.md).
- **Developer notes:** MngExtAnim::Message EXTANIM_SWEEP (anim/ExtAnim.cpp:313) does `strcmp(m_ppNames[i], ctl->m_pszAnimName)` with either pointer possibly NULL (CAllocStrProp leaves NULL for an empty value); the copy constructor (:171-189) does `strlen(other.m_ppNames[i])` on a NULL entry; MngExtAnim::SetValue (:340-356) divides by `m_fMax - m_fMin` with no empty-range default (ExtAnimCtl has `if (m_fMin == m_fMax) m_fMax = m_fMin + 10.0f;`), giving NaN for every linked controller (ExtAnimCtl::SetValue's clamps do not catch NaN); ExtAnimLink (ExtAnim.h:81-85) holds raw ExtAnimCtl pointers, so a deleted ExtAnimCtl is still called by SetValue. Category A parts (no switch, under Enabled): both names tested in the sweep and in the copy constructor (NULL copied as NULL); dead ExtAnimLink controllers are skipped in SetValue (a deleted part carrying an ExtAnimCtl while its MngExtAnim lives, e.g. a destroyed gun part removed as debris: plausible with the stock Damage_* gun libraries, not verified). B part (FixExtAnimEmptyRange, anim/ExtAnim.cpp:332): `if (m_fMin == m_fMax) m_fMax = m_fMin + 10.0f` after the first sweep.

<a id="sim-207"></a>
### SIM-207: After many crew or radio messages have queued up, some later messages never appear

- **Verdict:** confirmed; moved to category B because the fix makes messages appear that are swallowed today (the leak part is category A and fixed without a switch)
- **Where it shows:** The crew reports and radio messages shown at sea. Vanilla and GWX, single player and multiplayer. It starts once more than 20 messages of one kind have been waiting at the same time (long patrols, busy convoy battles, high time compression) and lasts until the game is restarted; loading a save does not clear it.
- **Today (bugged):** When the waiting list overflows, an old message is pushed out of sight but not really removed. From then on a new message of the same kind as a hidden one is merged into the hidden one and never shown: reports silently stop appearing.
- **With the fix:** The overflow removes the oldest message completely, so later messages of that kind appear as normal. Switch off: the original behaviour.
- **Side effects / risks:** You may see reports that the original game swallowed. Saves: no format change; the message lists stored with an in-mission save simply contain what was really waiting. Multiplayer: the lists are kept on each player's own machine; nothing else is affected (second audit, A2-EXE-03 table).
- **Switch:** `[Stability] FixMessageQueueOverflow`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. The category A part of this fix has no switch (STABILITY_FIXES.md).
- **Developer notes:** `if (++m_count > 20) { RemoveAt(m_count - 1); m_count--; }` (game/gameinfo.cpp:2153-2156) while RemoveAt already decrements: after the first overflow the list holds one node more than m_count, and the gap grows by one per two further overflows. RemoveAll (`for (i = m_count - 1; i >= 0; i--) RemoveAt(i)`, :2229) and ~CMsgList free only m_count nodes. The hidden tail nodes are never shown or timed out (GetActive stops at m_count), but Insert's same-id scan walks them and merges a new message with a hidden node (`delete rec; return;`). Fix: the extra `m_count--` is skipped behind FixMessageQueueOverflow (game/gameinfo.cpp:2275). Category A part (no switch): ~CMsgList frees all nodes at teardown (the leak of one CMsgRecord per two overflows).

<a id="sh3a-31"></a>
### SH3A-31: The media keys "Next track" and "Previous track" turn the view right or down

- **Verdict:** confirmed; category B (it removes something a player can see)
- **Where it shows:** Any view you can look around in (free camera, periscope, UZO, binoculars, station views), when you hold the Next Track or Previous Track key of a multimedia keyboard while the mouse is not steering the view. Vanilla and GWX.
- **Today (bugged):** While Next Track is held the view turns right, while Previous Track is held it turns down, as if the mouse were moved; it stops when the key is released. No crash.
- **With the fix:** The game ignores these two media keys; your music player still gets them. Switch off: the original behaviour.
- **Side effects / risks:** None: the two key codes cannot be bound to a game command of their own (the game uses their slots internally for the mouse movement). Saves: no change. Multiplayer: your own machine only.
- **Switch:** `[Stability] FixMediaKeyMouseLook`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. The category A part of this fix has no switch (STABILITY_FIXES.md).
- **Developer notes:** `MainWndProc` (0x00401830) stores every WM_KEYDOWN/WM_SYSKEYDOWN as `g_GameInput.SetKey(wParam, 1.0f)`. `keys[0xb0]` / `keys[0xb1]` are the synthetic mouse-look deltas written by `CGameInput::Update` (input.cpp:213-214) only while the mouse is captured, but 0xB0 / 0xB1 are also VK_MEDIA_NEXT_TRACK / VK_MEDIA_PREV_TRACK, which Windows delivers as WM_KEYDOWN before generating WM_APPCOMMAND. Readers of the slots: stock Commands_en.cfg binds 0xb0 to To_right / To_right_fast / To_right_slow (Cmd83-85) and Strafe_right (Cmd98-99), and 0xb1 to To_down (Cmd89-91) and Strafe_down (Cmd102-103), contexts 1,2,3,5,6,9. With the mouse captured the slot is overwritten each frame, so nothing happens. Implemented in CGameInput::SetKey (SH3/input.cpp:218; MainWndProc is the only caller for these codes): keys 0xb0 / 0xb1 are ignored behind FixMediaKeyMouseLook.

<a id="sh3a-47"></a>
### SH3A-47: Barracks: scrolling a long list of officer candidates moves or hides the grade badges

- **Verdict:** confirmed; category B (display only, and it shows in normal play)
- **Where it shows:** Barracks in port, the list of men you can hire, when it holds more than about 14 officer candidates and you page up through it (badges hidden or wrong), or more than about 23 when you scroll it (badges moved) (long careers, officers sent back to the pool). Vanilla and GWX, uncommon.
- **Today (bugged):** While scrolling, the grade badges and progress bars of the list jump to wrong rows, disappear or show a wrong grade. Nothing is lost and nothing crashes; it only looks wrong.
- **With the fix:** The badges stay with their rows. Switch off: the original display.
- **Side effects / risks:** Display only. Saves: no change. Multiplayer: not applicable (career only).
- **Switch:** `[Stability] FixPoolListBounds`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. The category A part of this fix has no switch (STABILITY_FIXES.md).
- **Developer notes:** `m_614[32]` (+0x614) is followed by `m_694[32]` (+0x694). `PoolPageUp` (0x00426e20) and the others index `m_614[m_1330[0] + i]` with i up to 20 (PoolPageUp's 12..20 loop), so with a scroll origin above 11 (the 12..20 loop at 0x004271f8, re-checked in the binary 2026-11-30: from about 15 candidates; the 0..11 loops only from origin 21, about 24 candidates) the indices 32..40 address `m_694[0..8]` (valid MenuStatBmpArray pointers) and change their state / frame / position. `UpdateSlider` (0x00417210) reads `g_CrewPools[sel].e[m_1330[list] + b + k]` with b = 32 / 62, past pool list A/B, into the next pool's records (read only). Implemented in SH3/Pages/PageBarracks.cpp: (B, FixPoolListBounds) PB_POOL_ICON_OK(j): the six scrolled `m_614[]` sites touch only indices below 32; (A, under Enabled, no switch) PB_POOL_REC: the record reads of the hidden rows are clamped to e[120]. Checked by the second audit (b_fixes.md: Save no, determinism no).

<a id="k-controllers"></a>
### K-Controllers: Mods: animations made with "step" keys do not step (the part stays where it was)

- **Verdict:** confirmed; category B (no crash; nothing changes with stock data)
- **Where it shows:** Animated parts of 3D models whose animation track was exported with "step" keys (the value should jump from key to key instead of gliding). No stock 1.4b file has such a track; mods may. A second, internal part concerns the rectangle the picture is copied to the screen with; no code of the game is known to use it.
- **Today (bugged):** A part animated with step keys does not move at all: it keeps the position it had before.
- **With the fix:** The part jumps from key to key at the key times, as the modeller intended. Switch off: the original behaviour.
- **Side effects / risks:** None for stock data. A mod that looked right only because its step track was ignored would now animate. Two further cases of the original finding are not changed: the looping of models with two sub-animations (not done: stock data could change) and a harmless invalid number in vertex animations (fixed in category A without a visible change). Saves: no change. Multiplayer: display on your own machine only.
- **Switch:** `[Stability] FixKernelControllers`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. The category A part of this fix has no switch (STABILITY_FIXES.md).
- **Developer notes:** Kernel/Kernel.cpp: (1) sFloatController/sVectorController::ComputeValue have no case for interpolation modes 1 (step) and 3: the target is not written and the function returns true (Bezier with 2 keys falls back to linear). (2) sFloatArrayController::Reset (0x10005ab0, Kernel.cpp:843): when all selected values are equal, `scale = (hi - lo) / 65534 = 0`, `inv = 1 / 0 = +inf`, `(v - mid) * inv` = 0 * inf = NaN, converted to short through _ftol2 (1.4b 0x10047844), which gives 0. (3) sTransform3DController::Action sets `self` on the second sub-controller when there is one, else on the first. (4) OTLENG_dx.CPP SetSwapTarget/SetSwapSource: `SetRect(&rect, x, y, w + x, y + w)`: the bottom uses w instead of h. Implemented behind FixKernelControllers: (1) Kernel/Kernel.cpp:387 and :484, interpolation mode 1 (step) holds the key's value and takes the next key's at its time (mode 3 is still not handled); (4) Kernel/OTLENG_dx.CPP:649 / :656 SetSwapTarget / SetSwapSource use y + h. (2) is the category A part (FaInvScale, under Enabled; no visible change, the short was 0 in 1.4b too). (3) is not done.

<a id="mp-20"></a>
### MP-20: A game object with a very large state is silently left out of a save (and of multiplayer updates)

- **Verdict:** confirmed (category A in STABILITY_FIXES.md; listed here because its fix changes saves and has its own switch, 2026-11-27)
- **Where it shows:** In-mission saves (single player and multiplayer) and multiplayer sessions. Only for an object whose state message is larger than about 1 KB; the known large kinds split themselves, and no case is known in the game. MPStability.log reports each one (`MP-20` lines), so you can see whether it ever happens to you.
- **Today:** Such a message is dropped without notice: the object's state is missing from the save and the object comes back without it after loading; in multiplayer the other players do not get the update.
- **With the fix:** Messages up to about 3.5 KB are saved and sent, in a new, longer form that the original game does not know. Even bigger ones are still dropped and reported. Switch off (the default): dropped as in the original.
- **Side effects / risks:** **Save compatibility**: a save that contains such a long message cannot be read correctly by the original game, by GWX's exe, or by this build with `[Stability] Enabled=0` (they misread the long form and lose the rest of that packet). This build reads it also with the switch off, as long as `Enabled=1`. Saves that contain no such message are unchanged. Back up your saves before switching it on. Saves: see above. Multiplayer: every player must use the same value and this build (an original peer misreads the long form); a long message is always sent on the reliable channel (second audit, A2-MP-03), so it may arrive before or after smaller messages in a different order than otherwise.
- **Switch:** `[Stability] FixLargeMessages`, default 0 (the user's decision, 2026-11-27: a fix that changes what a save contains is off by default). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Wire form: a message up to 0xE00 = 3584 bytes is sent as a packet of its own with an extended length: the header's 10-bit length field holds 0x3FF, a value the original format never uses, and a 16-bit length follows. MessageNet/Message.cpp StabSendLarge (called from CMessenger::Send's second-pass failure), the reader in CMessenger::Update; Multiplayer/Replay.cpp CReplayMux::Write (the mux splits packets by message, so it reads the escape too). Limit 0xE00: the mux copies a packet into 0x1000-byte streams. A2-MP-03 (second audit): GameService's UDP buffers are 0x400 bytes (GameServer.cpp, GameClient.cpp), so an unreliable large message never arrived; StabSendLarge now sends with reliable = true whatever flag 0x100 says. The save log is unchanged by that (the replay mux does not store the reliable bit). Test: src/tests/Stability/test_msgnet_save.cpp.

<a id="mp-13"></a>
### MP-13: Messages that arrive while a save is being written can be missing from the next save

- **Verdict:** milder than the entry (category A in STABILITY_FIXES.md; listed here because its fix changes what a save contains, 2026-11-27)
- **Where it shows:** In-mission saves, single player and multiplayer. Only when something in the game reacts with a new message during the short moment the save is written, or (multiplayer) a network message arrives then. No such case is known; MPStability.log reports it (`MP-13` lines).
- **Today:** Such a message is stored only in the save being written and not in the game's running record. A later save of the same mission then lacks it, so after "save, play on, save again, load" a detail of the game state can differ from what you played.
- **With the fix:** Such messages are held until the save is written, then stored in that save (as the original does) and also in the running record, so every later save has them too. They take effect at the same game time; the clock does not move during a save. Network messages are read right after the save instead of during it. Switch off (the default): the original behaviour.
- **Side effects / risks:** **Save compatibility**: the save format is unchanged, but later saves contain messages the original game would have left out; such saves were not tested with the original game, so treat them as not save-compatible until tested, and back up your saves before switching it on. Without such a message (the normal case) saves are identical. Saves: see above. Multiplayer: nothing new is sent; each machine holds its own messages. Not tested in a multiplayer session.
- **Switch:** `[Stability] FixSaveWindowMessages`, default 0 (the user's decision, 2026-11-27: a fix that changes what a save contains is off by default). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Original: while CPageModeC::Load writes the save, the save writer points at the save's `.isf`; MessageNet's Update calls then send every message, not only the InstantSave ones, so a follow-up a handler posts and a packet received then land in the `.isf` and are missing from save.tmp. Fix: MessageNet/Message.cpp (GetStat 0x1301 / 0x1300 open and close the window; Post holds remote messages posted from inside Update, Update skips Receive, CancelMessage and Reset know the held list); Multiplayer/PageModes.cpp CPageModeC::Load opens the window after switching the writer to the `.isf` and closes it after the InstantSave loop. A2-MP-04 (second audit: in the first version a held follow-up was in neither file of the save being written): when closing the window returns held messages, one more Update runs while the writer is still the `.isf`, and the writer keeps a copy of those chunks (Replay.cpp StabCapture, new slot 15); after the running log is reopened the copy is appended to save.tmp. Local follow-up messages are delivered one Update later (same game time). An original MessageNet answers 0 to both GetStat values (no effect).

<a id="col-95"></a>
### COL-95: GWX and mods: every searchlight's patch of light on the water fades like the first searchlight's

- **Verdict:** confirmed; visible with GWX (moved back to category B by the fix round, 2026-11-27)
- **Where it shows:** GWX (and other mods) whose searchlights have different settings: Search_Lights2.dat, Search_Lights.dat, NSHs.dat, ALAS_USNKShip.dat use Range 100 to 500, A 4 or 5, B 1 or 1.2 (e.g. 200/5/1, 280/5/1, 200/4/1.2, 500/4/1.2). Stock 1.4b uses 200/5/1 for every searchlight, so nothing changes there.
- **Today (bugged):** the lit patch a searchlight draws on the water fades with distance by a curve baked into one shared texture, built by whichever searchlight initialises first, from its own settings. Every other searchlight reads that curve over its own range. Example: if a 200 m light (A 5, B 1) came first, a 500 m light (A 4, B 1.2) shows about 0.20 instead of 0.063 at 50 m and 0.048 instead of 0.013 at 250 m: its far patch is about three times too bright; the other way round the 200 m lights are about three times too dim. Which light comes first depends on spawn order, so the look can change from mission to mission. Only the water patch is affected; each light's cone lighting of ships and objects uses its own settings.
- **With the fix:** Every searchlight's patch on the water follows its own Range / A / B settings, as the mod's data says. GWX searchlights can look different from what GWX players are used to (some patches dimmer in the distance, some brighter), and the look no longer changes from mission to mission. Switch off: the original shared fade.
- **Side effects / risks:** A visual change for GWX and other mods with mixed searchlights; none in stock 1.4b. Only the patch on the water changes, not what the searchlight detects. Saves: no change. Multiplayer: display on your own machine only.
- **Switch:** `[Stability] FixSearchlightFalloff`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. Reviewer's note before the decision: a visual change for GWX; no effect in stock.
- **Developer notes:** SH3Controllers/SearchLightEffect.cpp:112-129: the "LightAtenuation" ramp, v(i) = 1 / (1 + i * (B * Range / A) / 128), is created once into the shared g_pSpotTexture material; `m_Spot[i].su = t / m_fRange` (:188) reads it per light. Fix: one ramp texture per distinct B * Range / A (named after it), or the attenuation through the texture coordinate. Implemented behind FixSearchlightFalloff (SH3Controllers/SearchLightEffect.cpp:211): one spot material and ramp texture per distinct B x Range / A, reference-counted. Default 1 in the code and the ini (the user's decision; the first suggestion was 0).

<a id="col-86"></a>
### COL-86: Lookouts ignore a contact exactly dead ahead

- **Verdict:** confirmed; the fix changes stock behaviour (moved back to category B by the fix round, 2026-11-27)
- **Where it shows:** The lookouts on the bridge. A contact at a bearing of exactly 0 (straight over the bow, to the last fraction of a degree) is very rare.
- **Today (bugged):** A lookout ordered to turn to a contact exactly dead ahead does not turn to it: the game takes "bearing 0" for "no target", so he stops and stands still, facing wherever he was looking, until he gets a new order.
- **With the fix:** He turns to the contact dead ahead like to any other. Nothing else changes: a lookout returning to a rest position that points straight ahead behaves as before (the first proposal would have changed that on every stock boat and was not used). Switch off: the original behaviour.
- **Side effects / risks:** None known; the case is very rare. Saves: no change. Multiplayer: nothing new is sent; the lookout figures are animated on each machine.
- **Switch:** `[Stability] FixLookoutDeadAhead`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. The fix uses a separate "target set" marker, so only a contact truly dead ahead changes.
- **Developer notes:** SH3Controllers/WatchMan.cpp:293/311 (`m_fTarget > 0.0f`); RotateToRest sets m_fTarget = m_fRest, and m_fRest is exactly 0 for an unrotated chain (ToRadAngles). RotateToTarget (0x100124f0) also clears the active flag (+0x54, re-checked in the binary 2026-11-30), so for bearing 0 Action takes the inactive branch, the target test fails and Turn(0) leaves the angle unchanged: the lookout stands still (an earlier version said he keeps sweeping). Round 1 report P7. Implemented with a separate marker (m_bTargetSet, set by RotateToTarget): `WatchHasTarget = m_fTarget > 0 || (m_bTargetSet && FixLookoutDeadAhead)` (WatchMan.cpp:302); RotateToRest keeps the original bearing test. Since 2026-12-01 the marker itself is computed only with the switch on (WatchMan.cpp:99): before, RotateToTarget called `IsEqual("ContactBearing", 0)` for a bearing of exactly 0 in every setting (a pure lookup in Utils.dll 0x100072e0, no effect; audit F-01). Default 1 in the code and the ini (the user's decision; the first suggestion was 0, for the proposal that would have changed the rest behaviour).

<a id="krn-30"></a>
### KRN-30: Mods: a crew-animation condition "variable between A and B" is only true at or above the upper value

- **Verdict:** confirmed; no effect in stock data, a behaviour change for mods (category B)
- **Where it shows:** Only mods whose crew or animation scripts (state machines inside the .dat files) use the conditions "IsGlobalVarBetween" or "IsLocalVarBetween". Vanilla data uses none of them. GWX data not checked.
- **Today (bugged):** a condition "variable between A and B" is true only when the value is at or above the larger of A and B, so branches meant for the range run at the wrong time or never.
- **With the fix:** The condition means what its name says: true when A <= value <= B. Switch off: the original meaning (true at or above the larger of A and B).
- **Side effects / risks:** None for vanilla. A mod that was tuned to the wrong meaning would behave differently; such a mod should set the switch to 0. Saves: no change. Multiplayer: nothing new is sent; crew animations run on each machine.
- **Switch:** `[Stability] FixStateMachineVarBetween`, default 1 (the user's decision, 2026-11-27). 1 = the fix, 0 = the original behaviour. Reviewer's note before the decision: no vanilla effect, and mods may rely on the old meaning.
- **Developer notes:** Utils/VarSet.cpp:53-60 `lo <= v && v >= hi` (the source comment already says so); callers StateMachineCtl/VarActions.cpp:52 and :95. Implemented in Utils/VarSet.cpp:64 behind FixStateMachineVarBetween. Default 1 in the code and the ini (the user's decision, 2026-11-27); the first suggestion was 0.

## Kept as is: not a bug, or probably intended

These stay unchanged. They are listed so that the documentation can answer "is this a bug?".

<a id="sh3a-24"></a>
### SH3A-24: Boat change to type II / XXI moves the officer of post 10 into a free officer post

- **Verdict:** not a bug
- **Where it shows:** Changing boats to type II or type XXI in a career (vanilla and GWX).
- **Today (bugged):** Nothing harmful. The game moves the officer of post 10 (a post these boats do not have) into the first empty officer post the boat does have.
- **With the fix:** (no fix needed)
- **Switch:** none (drop the [HSie] FixRecord1Swap key)
- **Developer notes:** CampaignUtils.cpp ArrangeCrewForSide: the swap condition is QUOTAZ(s12, r, 0) = g_crewSlotPos[side][r].x (the officer count per category). g_crewSlotPosDefault (gameinfo.cpp, copied at init and never changed) has x = 0 for category 1 on all four sides, and for category 8 (post 10) on sides 0 and 3. So i = 1 never qualifies, and the loop re-packs post 10's officer: the first swap moves him, later swaps exchange empty records. The entry's premise (record 1 swapped with record 10) is wrong.

<a id="sh3b-07"></a>
### SH3B-07: Load-career page awards (no real error)

- **Verdict:** not a bug
- **Where it shows:** Load career page > Awards; vanilla and GWX; single player.
- **Today (bugged):** nothing wrong is visible. The page loads the medals of the last completed patrol, which is what it means to do.
- **With the fix:** no visible change.
- **Switch:** none (code clean-up only)
- **Developer notes:** FillList does SetSelection(m_curPatrol - 1) and then uses m_list->m_sel as the patrol index. SetSelection stores the number unchanged (menucontrols.cpp:3032), so sel == m_curPatrol - 1 = the last completed patrol, the intended record. The list row with that number is a different row, but only the number is used. ResetAlpha then selects the last row anyway. Also, the Awards page (PageAwards.cpp:69-101) rebuilds the medals from every patrol record up to the current one and only uses g_PlayerMedals as a fallback, so even a wrong copy would hardly show.

<a id="sh3b-24"></a>
### SH3B-24: Transfer page: holders of the Knight's Cross with Oak Leaves and Swords get no free transfer (kept as is)

- **Verdict:** not a bug
- **Where it shows:** Logs > Transfer; vanilla and GWX; career.
- **Today (bugged):** The suspected error (the game looks at 9 of the 10 medal slots) changes nothing: the tenth slot can only hold a medal that has nothing to do with transfers. Something else is real but kept: the rule "a holder of the Knight's Cross with Oak Leaves and Swords may always ask for a transfer" never applies, because the game compares the medal with a wrong number. Today only the highest rank and the normal transfer rules allow a transfer.
- **With the fix:** Looking at all 10 slots would change nothing, so nothing is changed. Making the medal rule work would be a new gameplay rule; it is not implemented (no switch exists).
- **Switch:** none for the slot count. If wanted, a separate [Stability] TransferMedalExemption=0 for the exemption.
- **Developer notes:** medal values are 1..10 (CGameInfo::PlayerAwardMedals, gameinfo.cpp:3058-3121: slots 0..6 = 4..10 by renown, slot 7 = 1, slot 8 = 2, slot 9 = 3). PageTransfer.cpp:71 tests == 0x14f (335). Menu string 335 = "Knights Cross Oak Leaves and Swords", and medal value 8 has label 0x6c6 + 8 = 1742 "Knight's Cross With Oak Leaves And Swords". So the intent was most likely "value 8"; only rank 13 and the normal transfer rules allow transfers today.

<a id="sh3b-51"></a>
### SH3B-51: Radio message list (no mismatch possible)

- **Verdict:** not a bug
- **Where it shows:** radio messages page; vanilla and GWX.
- **Today (bugged):** nothing wrong. Every entry of both radio logs passes the list's filter, so rows and messages always match.
- **With the fix:** no change.
- **Switch:** none
- **Developer notes:** the only entries ever added to these logbooks are CLogText (RadioReports.cpp:449, 859, 956; CPStieblerCmd uses the same ShowRadioMessage), and Logging Load only creates LOG_TEXT. CLogText::IsKindOf(0) returns true (Logging.h:35), so IsValid(0) is always true and the filtered and unfiltered indexes agree.

<a id="ui-17"></a>
### UI-17: Periscope speed measurement across north (no error)

- **Verdict:** not a bug
- **Where it shows:** manual targeting, timing a target's speed while its bearing passes 0/360; vanilla and GWX.
- **Today (bugged):** the speed result is right. The unwrapped bearing change is off by exactly 360 degrees, and the formula only uses sine and cosine, which give the same values.
- **With the fix:** no change.
- **Switch:** none
- **Developer notes:** CanZoomOut PeriscopeView.cpp:834-845: b enters only through cos(b) and sin(c - b) (both 2*pi periodic); the guard fabs(c - b) > 0.0001 is shifted by 2*pi, but that only differs in the degenerate case (c - b within 0.0001 rad of 0), where the result is meaningless either way.

<a id="ui-28"></a>
### UI-28: Patrol log port name at mission start (indexes are right)

- **Verdict:** not a bug
- **Where it shows:** patrol log entry at mission start; vanilla and GWX; career.
- **Today (bugged):** the right port is named. After docking at a foreign base the previous patrol's record holds the port name, which is exactly the record read.
- **With the fix:** no change.
- **Switch:** none
- **Developer notes:** PageFinal.cpp:265-278 writes the foreign port into the just-finished patrol's record (REC.m_portName) and sets m_base = -1. UpdateCareerStatus (CareerUtils.cpp:1030-1037) uses the same [cur - 1] record for m_base == -1. A new career sets m_base = 0 (PageCareerMain.cpp:339), so m_base == -1 with patrol 0 does not occur in normal play.

<a id="ui-47"></a>
### UI-47: TDC dials: the lamp for pattern-running torpedoes and the tube loops (work as intended)

- **Verdict:** not a bug
- **Where it shows:** TDC / attack-map dials at sea; vanilla and GWX.
- **Today (bugged):** Nothing wrong with stock boats. The lamp for a pattern-running torpedo works, and the dials read the first selected tube, as intended. No stock or GWX player boat has more than 6 tubes, which is all the dial code can handle.
- **With the fix:** no visible change; mod boats with 7+ tubes would no longer overwrite other dial values.
- **Switch:** none (the 7+ tube bound is category A)
- **Developer notes:** CTDC::GetTorpedo(-1) -> GetNextTube(-1) = the first tube set in m_nSelected (MisTDC.cpp:127-133, 384). CTDC::IsWireGuided(t) is the pattern-torpedo class test 0xb383d103 (the same class whose run length / legs fill values 20..23). Tube counts: VII 5, IX 6, XXI 6, II 3.

<a id="mis-75"></a>
### MIS-75: Deck gun and flak accuracy settings swapped?

- **Verdict:** not a bug (our field names were swapped; the code uses the right values)
- **Where it shows:** Nowhere.
- **Today (bugged):** Nothing wrong. The deck gun's aim error uses the deck gun crew's efficiency and the flak's aim error uses the flak crew's efficiency, as intended.
- **With the fix:** No gameplay change; rename the fields in the source.
- **Switch:** none (rename m_fAAAccuracy/m_fGunAccuracy)
- **Developer notes:** The struct at m_pSim+0x83c is CGameInfo (scene.h:175), not a realism-settings block. +0x98/+0x9c are CCareer::m_74[9] and m_74[10] (float m_74[12] at +0x74, GameShared.h:327), the crew skill fractions per compartment from the barracks (PageBarracks.cpp UpdateRankSkill: GetSkill(k, &m_74[k])). Basic.cfg: Comp9 = DeckGun, Comp10 = FlakGun, and index 9 is computed only for boat types with a deck gun (g_CampaignMode 1/2). CrewAI.cpp:1262-1273 therefore loads m_fb0 = +0x9c = flak efficiency (used by RandomizeAimError, AA) and m_fb4 = +0x98 = deck-gun efficiency (used by ComputeDeckGunAim), both clamped to >= 0.5. Rename SSimSettings (CrewAI.cpp:1244) fields: +0x98 deck-gun crew efficiency, +0x9c flak crew efficiency. Note also that the CGunCrewTask::Update comment "from the realism settings" is wrong.

<a id="gc-01"></a>
### GC-01: Single-player weather follows the season, not the mission's variation settings

- **Verdict:** probably intended
- **Where it shows:** The weather in every single mission and every career patrol, vanilla and GWX; in multiplayer on the host.
- **Today (bugged):** The mission file decides the weather at the start (clouds, rain, fog, wind). How the weather changes afterwards, however, does not follow the mission's "how much may it change" settings but the season: a change every 96 hours in midwinter down to about 10 hours in midsummer (less seasonal near the equator), wind between 0.45 and 15 m/s (at least 7.5 m/s beyond 60 degrees latitude), lightning in rain only in the summer half of the year. So a single mission authored as "weather never changes" still changes. This is kept because the career depends on it: the stock career patrol files have all change settings at 0 (clear sky, no fog, 5 m/s wind), so without the seasonal rule career weather would never change and single player would never see lightning.
- **With the fix:** Not made. The fix proposed in the audit (seasonal weather only in multiplayer) would leave every career patrol clear and calm from start to end. A narrow variant could respect the mission's change settings in hand-made single missions only; that would be a new option, not a fix.
- **Switch:** none (kept as is; at most a later opt-in for hand-made single missions)
- **Developer notes:** m_bMaster = IsServer() || !GetMode(): true in SP (SEnvMgr.cpp:2439); the 1e38 reset before the distance test (:2482-2507) makes RandomWeather (:1648-1700) run every frame. Start weather: SEnvMgr Init (:2349-2400) reads root+0x7E4 (CGameSim::m_mission) Clouds / Precip / Fog / WindHeading / WindSpeed before the first Animate, sets m_fWeatherTimer = 0, m_f3d8 = 0, min/max wind 0.45/15; the mission's m_nClouds/m_nPrecipitation are only read there, so the overwrite does not touch the starting weather of the running mission. Lightning: Update (:2105) needs m_f3d8 > 0.5, and m_f3d8 is only set by RandomWeather (w = season position, > 0.5 roughly April-September in the north). Stock data: Campaign_RND/SCR/LND.mis: Fog 0, Clouds 0, Precip 0, all *Rand 0, WindSpeed 5, WindHeading 0, WeatherRndInterval 5; career patrols (gameinfo.cpp:2038-2048) take them unchanged (no code writes the weather fields except the quick-mission generator). Single missions use *Rand 0-2 and intervals 2-8 h (e.g. Bismarck CloudsRand 2, Narvik all 0). Open question: CMission::Save writes Clouds/CloudsRand/WeatherRndInterval etc. from this same object, so if the save writer (.msf, not in this tree) uses it, a loaded save would start with the seasonal cloud/rain level rather than the weather that was on screen; not verified. docs/mechanics/envsim.md and PLAYER_GUIDE.md call the seasonal weather multiplayer-only: wrong for SP too.

<a id="ge-10"></a>
### GE-10: No rain-on-deck sound for the player's boat

- **Verdict:** not a bug (unfinished feature with no data behind it)
- **Where it shows:** surfaced in rain. Vanilla and GWX.
- **Today (bugged):** the boat's own rain slot is never filled, so it stays silent. Rain is still heard, through the general ambient rain sounds (Ambient.Rain / Ambient.RainLocal).
- **With the fix:** adding a name to the lookup table does nothing with stock data: no submarine model has a rain sound source (stock U-boat sounds are DiveIn, ToSurface, WaveLap, SplashWave, DieselEx, DieselUw, ElectricEx, Propeller, Shipwake, TorpDoor1/2). It would need a new sound in the boat models.
- **Switch:** none (a feature for a later sound mod, not a fix).
- **Developer notes:** SdSubCtl.cpp:150-163 (no index 9), 247-256 (slot 9 switched with the Sky rain flag). Checked the strings of data/Submarine/NSS_Uboat7b/*.dsd and the sound library (Sh3.sdl: only Ambient.Rain, Ambient.RainLocal).

<a id="ge-25"></a>
### GE-25: 16-bit TGA textures lose their transparency

- **Verdict:** kept as is: the "fix" would break textures (fix round, 2026-11-27)
- **Where it shows:** Mods that use 16-bit TGA pictures as textures and expect their one-bit transparency to work.
- **Today:** Such textures are drawn fully opaque: the transparency bit of the file is ignored.
- **Why kept:** Reading the bit would break existing textures: most 16-bit TGA files have the bit at 0 everywhere and would become fully invisible. (Developers: the reader is not only Caustics', as the review assumed: sTexture::Load, Kernel/TEXMGR_dx.CPP:179, DataFormat 2, format 0, uses its 32-bit output with alpha for 16-bit TGA textures.)
- **Developer notes:** Kernel/tga.cpp:207-212. Round 1 report P5.

## Not visible to players (moved to category A)

Real defects that stock data never shows, or whose effect cannot be seen. They are fixed without an ini switch, like the other category A fixes (some only matter with mods). Ten of them are NOT fixed at all (no code of the tree names them; STABILITY_FIXES.md lists them under "Not fixed": unreachable or not a bug): COL-67, MIS-19, MIS-53, MP-27, GC-15, SIM-118, SIM-219, GD-22, GE-09, and COL-17 (its fix was removed 2026-11-30); for these the "With the fix" text describes what a fix would do.

<a id="sh3b-16"></a>
### SH3B-16: Museum crash for a nation without ships

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Museum, choosing a nation; mods only; single player.
- **Today (bugged):** with stock and GWX data nothing happens. Every nation in both rosters has warships or merchants, so the first category is always one the class list can show, and the class list and the category highlight agree. A mod nation with only aircraft (or only U-boats) would crash the game when chosen.
- **With the fix:** such a mod nation shows its first category correctly instead of crashing.
- **Switch:** none (category A crash guard)
- **Developer notes:** checked all 21 stock and 46 GWX Roster nations: each has list-0 units (types 0..13 or 100..104). FillCategories adds list 0's categories first and sets m_subs to match the first one added, and m_category = 0 then matches the first category line, so the "class list shows list 0 while another category is highlighted" case cannot happen when list 0 has matching units. The crash needs list 0 to be empty (FillYears/ShowUnit read m_items[0]).

<a id="sh3b-23"></a>
### SH3B-23: Transfer writes the wrong departure point (overwritten before use)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Logs > Transfer; vanilla and GWX; career.
- **Today (bugged):** nothing visible. The departure point written by the transfer is wrong, but the patrol start recomputes it from the new home base before it is used or shown. Exception: with FixDepartureBaseLookup=1 ([SH3A-19](#sh3a-19), default 1) and a home base that is not in the flotilla's base list (mods), the stored point is written to the player sub file (CampaignUtils.cpp:471-479) and becomes the patrol start position.
- **With the fix:** no visible change, except in that SH3A-19 case: the patrol starts at the transfer's departure point instead of Long[1] / Lat[1] or data past the Lat array.
- **Switch:** none (category A data clean-up)
- **Developer notes:** transfer sets m_base to the new flotilla base (never -1). "Start patrol" (PageCareerMenu.cpp:102) calls LoadPlayerSubmarine, which for m_base != -1 sets m_1d9e50/m_departurePointLat from the flotilla table (CampaignUtils.cpp:458-464) and writes the player sub's DeparturePointLong/Lat from the base unit in Campaign_LND.mis. UpdateCareerStatus (the patrol description and record) runs after that (PageCampaign UpdateDescription). Index detail: m_departurePoint[j][k] reads Long[j*10+k], so the stored value is Long[1] for period 0, Lat[1] for period 1, and data past the Lat array for later periods.

<a id="sh3b-31"></a>
### SH3B-31: Loading a torpedo into an empty slot (not reachable with stock data)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** U-boat page > torpedo tab; mods only (a loadout table that leaves a slot empty); career.
- **Today (bugged):** with stock and GWX tables every slot of the port loadout holds a torpedo, so an empty slot cannot be selected in port and nothing happens. With a mod table that leaves a slot empty, the stock list could gain a bogus line and the price would be garbage.
- **With the fix:** an empty slot no longer returns a torpedo to the stock.
- **Switch:** none (category A guard)
- **Developer notes:** the port room is built from the SUBMARINE_AMMO tables (UpdateRoom; the page's OnClose resets m_8c8, so it is rebuilt after a mission). All slot keys are present and none is 13 or -1 in stock or GWX Basic.cfg for every row used (script audit/beh2/keys.py; only GWX XXI's 1946 row is missing keys, never used). The in-port drag code only swaps, so it cannot create empties. The at-sea code that clears an empty selection (Action :1009-1036) is inside TorpInGame(). A missing key would give -1 (not 13) and then read m_torpInfo[-1].

<a id="sh3b-35"></a>
### SH3B-35: Snorkel group and first coating group share one list (no visible effect)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** U-boat page, equipment / coatings tabs; vanilla and GWX.
- **Today (bugged):** nothing visible was found. Every tab change empties all equipment and coating lists and each tab refills only its own, so the shared list is empty whenever the other tab looks at it.
- **With the fix:** no visible change expected.
- **Switch:** none (category A layout clean-up). Being a member-layout change it is in effect in every setting, also with `[Stability] Enabled=0`: the class has 8 lists where 1.4b has 7 (1.4b's vector destructor at 0x45a1fa runs over 7, ours over 8; the object is 0xc58 bytes, 1.4b 0xc50), so equipment group 7 and coating group 0 are never the same list (audit 2026-11-30).
- **Developer notes:** Message 0xaaaa0007 calls LoadState (clears m_be4[0..2] and m_bac[0..6]) before filling the new tab (PageUboat.cpp:2826, 300-311). FillEquipLists only puts snorkel items into m_bac[0] (group 0, the 0x4ee item); its g = 7 pass reads m_equipCfg[7] past the 7-entry table, so it adds something only if that memory holds a non-zero count. FillEquipGroup(7) and UpdateEquipButton(…, 7) run on tab 4, when m_be4[0] is empty.

<a id="sh3b-36"></a>
### SH3B-36: Torpedo-room extra reserves stored at the wrong place (no effect with stock tables)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** every patrol start in a Type VII or IX; vanilla and GWX; career.
- **Today (bugged):** nothing visible with stock or GWX tables. The two stray values are overwritten right away or never read.
- **With the fix:** no visible change with stock or GWX tables. With mod tables that have 8 or more internal fore reserves plus extra reserves, the fix prevents the career's flotilla from being changed by the torpedo loadout.
- **Switch:** none (category A; NOT fixed yet: InitRoom, PageTorpedo.cpp:686, still stores at the wrong index in both modes, re-check 2026-11-30; the review had suggested `[Stability] ForeExtraReserveIndex=1 (or treat as category A)`)
- **Developer notes:** confirmed the merged re-trace (InitRoom PageTorpedo.cpp:496-506). GWX IXD2 has ForeResExtra=4 / AftResExtern=4: the four stray writes land in m_aftResExtern[0..3], which the aft external loop rewrites right after. No stock or GWX boat has ForeResIntern >= 8 with extras (XXI: 17 + 0).
- **Implemented (premod-kind4, 2026-11-30):** as category A, only the out-of-bounds store (i >= 2) dropped; the documented `m_foreResExtra[i - intern]` is not applied (it would also change the two in-bounds values 1.4b keeps, which go into the patrol records: category B, no switch made).

<a id="ui-11"></a>
### UI-11: List box leaks and tiny-list growth (no list affected)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** menus in general; vanilla and GWX.
- **Today (bugged):** no visible effect. No list in the stock or GWX menus has room for only 0 or 1 entries (the GWX one with 0 is the replay list, which GWX hides). The leak is a few bytes per removed line. A missing menu string (mod or translation) would crash.
- **With the fix:** no visible change; small memory savings; a missing string no longer crashes.
- **Switch:** none (category A)
- **Developer notes:** menu_1024_768.ini: 25 stock list boxes (Type 1037), all with MaxNumItems > 1. In GWX 49 lists, only G1B I4 (0x1B000004, the replay list) has no MaxNumItems, and GWX stripped its position and graphics (page disabled). Code-created lists use 0x14, 0x80, 10.

<a id="ui-16"></a>
### UI-16: Vertical slider: Down key (no neighbour to jump to)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** the two vertical sliders (in-game message log scroll bar, barracks crew list scroll bar) when they have keyboard focus; vanilla and GWX.
- **Today (bugged):** no visible effect found. Down lowers the value by one, as it should. The focus jump needs a "down" neighbour, and neither vertical slider has one.
- **With the fix:** no visible change.
- **Switch:** none (category A)
- **Developer notes:** Vertical=true only on 0x3F040003 (MsgSlider) and 0x67000006 (barracks, created in code, PageBarracks.cpp:4525); no SetNavigation/LinkMenuItems for either, and MenuControl::Action only navigates when m_nav[1] is set (menucontrols.cpp:644).

<a id="ui-24"></a>
### UI-24: Map grid name in the 26.7-29.4 N band east of Greenwich (no visible effect)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** navigation map cursor grid text, 26.7-29.4 N, east of 0 degrees (North African desert, Gulf of Suez / northern Red Sea); vanilla and GWX.
- **Today (bugged):** the map shows "NO GRID" there. The out-of-table read happens, but with the bytes that precede the table in sh3.exe it never finds a valid square.
- **With the fix:** still "NO GRID" (the entry's first fix idea), without the stray read.
- **Switch:** none (category A)
- **Developer notes:** read sh3.exe .rdata 0x526ef0-0x52706f (rows -3..-1 of g_gridBandsA): row[0].top = 0.0 for all three, so the early return does not fire for lon <= 0. Row -3 finds id -1002393563 and rows -2/-1 find nothing; neither id is in the 0x11..0x1f switch, so m_name stays "NO GRID".

<a id="ui-32"></a>
### UI-32: Audio settings knobs hit test (only ever called on the focused knob)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Options > Audio volume knobs; vanilla and GWX.
- **Today (bugged):** the knobs work correctly. The page only tests the knob that sent the "pressed" message, which is the focused item, so "the focused item's position" is the knob's own position.
- **With the fix:** no visible change.
- **Switch:** none (category A robustness)
- **Developer notes:** PageAudioSettings.cpp:146-158: m_knobs[i] = FindByID(0x6d010001 + i*0x10000), the same id as the BUTTON_PRESSED sender. No caller hit-tests an unfocused item, so the NULL-focus crash is unreachable too.

<a id="ui-45"></a>
### UI-45: Crew orders lose extra parameters (none are ever sent)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** crew orders at sea; vanilla and GWX.
- **Today (bugged):** no effect. The direct path (crew station not busy) drops the second and third parameters, but every crew-flagged order the game sends has them at zero.
- **With the fix:** no visible change.
- **Switch:** none (category A)
- **Developer notes:** all CMDF_CREW posts found (CameraCmd.cpp:423, SubCmd.cpp:845/872/1088/1139/1160, VoiceCmd, KeyCmd.cpp:100-104, Dials.cpp:125, PageLayout.cpp:284/287/1075) pass p2 = p3 = 0. The only p2 != 0 post (UnitPicker.cpp:343, p2 = 1) uses GetCommandID, which never adds CMDF_CREW (except for the name "Crew"), so it bypasses OrdersQueue::Execute. Note: IsCrewOrderAccepted is true when the station is busy (the order is then queued with all parameters); "not accepted" is the normal idle path.

<a id="sim-118"></a>
### SIM-118: Searchlight aim through a recycled contact record

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Nowhere in practice.
- **Today (bugged):** No visible effect found. The searchlight keeps a pointer into the AI's contact record, but the same AI update that recycles a record re-aims (or switches off) every searchlight in the same frame, before the light updates again.
- **With the fix:** No visible change; only robustness.
- **Switch:** none (category A robustness fix)
- **Developer notes:** cmdr_AIShip::Update calls vf30 (detection, recycles points to m_pEC and sets m_bDD = had || m_pE8 at a detection step) and then vf33 (AIFight.cpp:690-855) in the same call. vf33 re-aims every light in m_pD8->m_pLights from the live m_pE8 list, or calls SimLightSweep(l, 0) when there is none. Whenever a point was recycled, m_bDD is true at that step, so vf33 runs. Between detection steps no point is recycled. wpn_Searchlight::Update therefore never reads a recycled point. An open window would need an Update of the light between vf30 and vf33, and there is none.

<a id="sim-219"></a>
### SIM-219: Torpedo-in-water counters and cloned torpedo controllers

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Nowhere in stock play.
- **Today (bugged):** No visible effect. The player's launched torpedoes get their tracking controller created directly at launch (which counts them correctly), not by copying, so the uncounted copy path is not used.
- **With the fix:** No visible change; only robustness if some mod or engine path ever clones a running torpedo.
- **Switch:** none (category A)
- **Developer notes:** The only creators of "GameInfoTorpedo" are sh3commands/InOutCmd/SubCmd.cpp:656 and 720 (sRuntimeClass::Create on the fired tube's torpedo after AimGun returns 0, i.e. the list constructor, so Init counts it) and the network creator (CGameInfoTorpedo(false), also Init). No vanilla data file names the class. The copy constructor (0x500cb0) is reached only through Clone of an object that already carries the controller. A fix can still count in the copy constructor for safety.

<a id="mis-19"></a>
### MIS-19: Tonnage objective progress saved as the target value

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Nowhere in the game itself; only in tools (e.g. the mission editor) that save a mission with partial tonnage progress, or copy one.
- **Today (bugged):** No in-game effect. The game never writes a mission file with progress in it (saves store the original mission file plus separate state), and the only mission writer in sh3.exe is the multiplayer generator, which writes fresh objectives.
- **With the fix:** (not implemented) No visible change in game. Tools that use a fixed SimData.dll would save and copy tonnage progress correctly.
- **Switch:** none. Not fixed (unreachable in the game: STABILITY_FIXES.md MIS-19, "Not fixed"); SimData/MissionObjects.cpp:229-230 still writes m_nTonnage as CurrentTonnage.
- **Developer notes:** MissionObjects.cpp:229-230 CObjTonnage::Save and :972 CTrigTonnage copy ctor (m_nCurTonnage = o->m_nTonnage). sh3.exe imports only ??0CMission@@QAE@XZ and Serialize/Deserialize (no copy constructor; the CMission copy ctor at Mission.cpp:731 with the CTrigTonnage copy is unreachable from sh3.exe). Serialize's only caller is MissionGenerator::Generate. In-mission saves (PageSaveInGame.cpp:311-323) copy g_LastMission into the .msf and save the state through ISaveLoad.

<a id="mis-30"></a>
### MIS-30: Ship-name bookkeeping matches names by hash only

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Practically never.
- **Today (bugged):** Names are looked up and removed by a 32-bit hash without comparing the text. Only two different names with the same hash would be confused, which is very unlikely with real ship names. Identical names (e.g. the same name in two layers) are handled correctly: removing one copy leaves the other.
- **With the fix:** No visible change in practice.
- **Switch:** none (category A)
- **Developer notes:** UnitNames.cpp:201-221. TNamesMap is std::multimap<long, sNameInfo*> (UnitNames.cpp:16), so duplicates are kept and RemoveUnit erases one of the equal entries, which is the correct count semantics for identical names. The entry's "duplicate names ('NULL', identical names from two layers)" case is therefore not a bug; only true hash collisions (h = h*33 + c) are, and none were looked for in data.

<a id="mis-48"></a>
### MIS-48: A crew member whose behaviour graph loads late would stand still

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Not with stock data; vanilla crew animate normally. Only possible with mods that add characters whose graph is loaded after the character, or a graph name that is not found.
- **Today (bugged):** If a character's behaviour graph is not available on its first frame, it never gets its animations even if the graph loads later. After 4 failed tries it stops looking. The character stands still, with no error.
- **With the fix:** The character picks up the graph as soon as it is available.
- **Switch:** none (category A: fixed without a switch; the review had suggested `[Stability] FixLateGraphBinding=1`)
- **Developer notes:** StateMachineCtl.cpp:96-106 calls m_pInst->Set(m_pObj, GetMachine()) once. StateMachineWrapper::Action retries Load while m_nRetries > 0 (StateMachineWrapper.cpp:250-264), but Set is not repeated. Graph instances come from the Library/Graph*.dat and character .dat files loaded with the scene, before the characters run. No stock case found; not run in game.

<a id="mis-53"></a>
### MIS-53: The behaviour-graph command "WaitUntilElapsed" does nothing useful

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Nowhere in stock data: no vanilla graph uses WaitUntilElapsed. Mods only.
- **Today (bugged):** The command is registered as an action, so its "not yet" result is ignored and it cannot delay anything. It uses real time, not game time, and breaks after 49.7 days of Windows uptime.
- **With the fix:** (not implemented) Mods could use it as a working delay condition (in game time).
- **Switch:** none. Not fixed (no stock graph uses the action: STABILITY_FIXES.md MIS-53, "Not fixed"); StateMachineCtl/SMActionInst.cpp:310-323 still uses GetTickCount. The review had suggested `[Stability] FixWaitUntilElapsed=1`.
- **Developer notes:** AnimActions.cpp:211 registers it with EActionType 1. SMActionInst.cpp:312-323 uses GetTickCount()*0.001f. grep of data/ for "WaitUntilElapsed": no hit, while other action names (PlayAnim, WaitForAnim) do appear in Library/CH.dat, CH2.dat, HELMA.dat.

<a id="col-15"></a>
### COL-15: A misspelt compartment name answers from unrelated parts of the boat

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data; only mods whose interior graphs name a compartment that does not exist.
- **Today (bugged):** with stock data nothing. The four compartment names the stock interior uses (Command Room, Engines Room, Compressor, Batteries) are all valid. A modded graph with a wrong name would get "flooding"/"damaged" answers from every part of the boat that has no compartment assigned, instead of a "no" and an error line in the log.
- **With the fix:** an unknown name answers "no" and logs the "Invalid compartiment name" line, so modders can find the typo.
- **Switch:** none (category A, fix always on); if a key is wanted: [Stability] FixUnknownCompartmentName=1
- **Developer notes:** GetCompartment returns -1 for an unknown name and FindCompartment(-1) collects the zones with category -1. Stock uses checked: HasDamageOn Compressor/Command_Room/Batteries, NoDamageOn, HasFloodIn/NoFloodIn Engines_Room (GraphAburi, GraphFl_01/02, GraphWall_Sig); '_' becomes ' ' (InteriorSMProxy CompName) and all match s_szCompartments in SH3ZonesProps.cpp.

<a id="col-17"></a>
### COL-17: A ship breaking in two skips the rest of that frame's collision checks

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** the frame in which a ship breaks in half because of a ramming or grounding; vanilla and GWX, SP and MP; rare.
- **Today (bugged):** for the rest of that single frame (about 1/30 s) the other ships get no grounding or ship-to-ship test. Nothing visible: at 15 m/s a ship moves about half a metre in one frame, and the tests resume on the next frame.
- **With the fix:** the checks continue for the remaining ships in the same frame.
- **Switch:** none (category A)
- **Developer notes:** confirmed path: SH3CollisionEffects::OnCollision/OnImpact -> HitDamage -> CanBreak -> AddBreak -> Break (synchronous) -> m_Node.Remove() sets next = 0 (Runtime.cpp:46-54), so `n = n->next` ends the loop. CanBreak needs damage >= 10, a hit below the waterline and a ship with two halves, so only breakable ships rammed hard. After Break the grounding loop also calls col->UpdateCenter() and the pair loop reads b's node: if RemoveChild deleted the object, that is a use-after-free (the real reason to fix it).

<a id="col-65"></a>
### COL-65: More than ten radar echoes in one sweep

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** radar A-scope in the radio room (Type VII, IX, XXI) with more than ten contacts in range (a convoy).
- **Today (bugged):** the contact count can reach 11, never more: the next contact then compares against the bytes that follow the ten-entry table (a pointer and a mode value) and is refused. The extra 11th entry has an almost zero distance and height, so at most one pixel after the tenth echo gets a zero-height spike. So with more than eleven contacts the later ones (even nearer ones) are not shown in that sweep. No read leaves the object. The entry's "a long pause could walk into an unmapped page" does not happen.
- **With the fix:** the count stops at 10. With more than ten echoes in one sweep the scope shows the ten nearest (in the original every echo after the eleventh of that sweep is refused); with ten or fewer it looks the same.
- **Switch:** none (category A)
- **Developer notes:** RadarView.cpp:140-156. With m_nContacts == 11 the loop starts at m_Contacts[10] = {m_pSteps as float, m_nMode}, a tiny positive (or NaN) float, so `!(dist < that)` breaks at i = 11 and returns -1. Update (:224-226) reads m_Contacts[10] once: dist ~1e-33, val ~0.

<a id="col-67"></a>
### COL-67: Deleting a character's animations leaves their controllers running

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere found: nothing in the rebuilt game or DLLs sends the "delete all animations" message to the animation controller.
- **Today (bugged):** no effect in the game as rebuilt. If a mod or a not-yet-found code path sent the message, the old animation channels would keep running alongside new ones (doubled animation) and the gun-animation controller (ExtAnimCtl) could use a freed animation.
- **With the fix:** nothing changes for players.
- **Switch:** none. Not fixed (unreachable: STABILITY_FIXES.md COL-67, "Not fixed"); anim/Anim.cpp's Message 3 is the original's code.
- **Developer notes:** Anim.cpp:320-335 (Message 3), :374 (~Animation deletes only the AnimNodes). Searched for Message(3, ...) on AnimationControl and for message-3 hierarchy sweeps (CMsgSender) in the whole tree: none (the Message(3) calls in SubCmd.cpp / Game.cpp / SH3Sound go to the sub and sound objects). Also noted: FindAnim (:195-207) dereferences `a` before its NULL test.

<a id="col-82"></a>
### COL-82: Interior map screens could be bound to the wrong object

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data; mods that add clickable interior items whose command name has the same length and the same blank/underscore positions as a map view command.
- **Today (bugged):** the name compare treats any two letters as equal, so "same length, separators in the same places" counts as a match. In the game this compare is only used to find the object in the interior on which a map view (navigation map, attack map) is drawn. In stock interiors no clickable item has a look-alike name (I compared all 57 command names in the Type II, VII, IX and XXI interiors), so the right object is always found. A mod could get the map drawn onto, and the texture replaced on, a different item.
- **With the fix:** names must really match (case and blank/underscore still ignored).
- **Behaviour change (kept, the user's decision of 2026-12-16, docs/modernization/TEST_DECISIONS.md item 7, finding FA-2 of the T7 tests):** this is not only a crash fix. What 1.4b does (SH3Controllers.dll CmdMatch 0x10008340, proven on the emulated original by src/tests/Stability/t7cases_fixa.py CmdMatch): any two command names of the same length match when their blanks and underscores are at the same places, whatever their letters ("Attack_map" matches "Attack_mop", and also "Xyzabc_def"), so the map view can be bound to another object with such a name. With the fix only names with the same letters match (case, and blank against underscore, still ignored). Stock interiors find the same objects as 1.4b; only a mod with look-alike names sees a difference, and there 1.4b's pick was the wrong object. With `[Stability] Enabled=0` the 1.4b compare is used.
- **Switch:** none (category A); if a key is wanted: [Stability] FixInteriorCommandMatch=1
- **Developer notes:** correction to the entry: MSG_FIND_COMMAND is not "items with the same command" for highlighting; its only sender is CPageInterior::SetupScreen (PageInterior.cpp:109-117), via HierarchySweep with a template Focusable3DObj carrying the map view's command name (Navigation_map, Attack_map, ...; commands in Interior\*\*.cam and .sim).

<a id="col-84"></a>
### COL-84: Changing one crew animation's speed changes all of them

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data: no stock state machine uses the "ChangeAnimSpeed" action.
- **Today (bugged):** for mods that use ChangeAnimSpeed with an animation name, the speed of every animation the character is playing changes (usually only one plays at a time, so it looks the same). If the controller had a name, the "all animations" form would crash.
- **With the fix:** only the named animation changes speed.
- **Switch:** none (category A)
- **Developer notes:** Anim.cpp:283-302 tests `name` (the controller's own) instead of animName. Searched Data\Library for ChangeAnimSpeed / AnimSpeed: no hits. Registered in StateMachineCtl/AnimActions.cpp:212.

<a id="col-87"></a>
### COL-87: Slow particle speed control copies and parameter binding

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data: no stock object uses the (slow) GenSpeedControl; ships use FastGenSpeedControl (see GC-04 / GC-05).
- **Today (bugged):** nothing in the vanilla game. A mod using GenSpeedControl on an object whose clone is made from a running copy, or whose render list is reordered, would get wrong spray sizes.
- **With the fix:** nothing changes for vanilla players.
- **Switch:** none (category A)
- **Developer notes:** GenControl.cpp:283-360 confirmed as described (Max replaced by Max - Min, seven values per list position, first six controllers). Searched all data folders for a `GenSpeedControl\0` not preceded by "Fast": none.

<a id="col-88"></a>
### COL-88: Cloned effects lose their rotation or shrink their marks

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere found with vanilla data.
- **Today (bugged):** only a copy made from an object that is already running would convert its angles or sizes a second time. Effects are copied from library templates (particles.dat, Cameras.dat, EventCamera.dat, Materials.dat), which never run, and the player's own submarine mark is not copied from a live one. I found no stock case.
- **With the fix:** nothing changes for vanilla players.
- **Switch:** none (category A)
- **Developer notes:** FollowParent.cpp:38-42 / :55-64, UnitMark.cpp:88-98 / :64-66, ParticleGenerator.cpp:236-246 / :338-340 confirmed as described. Stock FollowParent users: Cameras.dat, EventCamera.dat, Materials.dat, particles.dat; UnitMark only in Submarine\*\*.cam.

<a id="col-90"></a>
### COL-90: Fade-out with a zero time

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data: no stock object uses FadeObject and no code creates one.
- **Today (bugged):** nothing in the vanilla game. A mod using Time 0 would leave a permanently broken (NaN-blended) object, and with DeleteMe off the object's children would stop being drawn.
- **With the fix:** nothing changes for vanilla players.
- **Switch:** none (category A)
- **Developer notes:** FadeObject.cpp:30-68 confirmed. Searched data and source for "FadeObject": only its own class.

<a id="col-92"></a>
### COL-92: A gunfire statistics counter drifts

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere: the counter is never read.
- **Today (bugged):** the "player shells in flight" counter can go out of step, but nothing in the game reads it (it is only copied into a multiplayer state message). The entry's link to the 0x4E limit is wrong: that limit is a different value (the patrol/report state, where 0x4E means boat lost), not this counter.
- **With the fix:** no visible change.
- **Switch:** none (category A)
- **Developer notes:** ShellCounter.cpp:21-71. CGameInfo m_1fea7c is written here and by gameinfo.cpp:510 (reset) and only serialised (gameinfo.cpp:5799); no reader in the tree. m_1fea58 (game/gameinfo.h:574) is the report/patrol state.

<a id="col-94"></a>
### COL-94: Re-linked camera path waypoints keep the old route

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere in the game: nothing calls SetLink / ClearLink at run time (editor interface only).
- **Today (bugged):** event camera paths (EventCamera.dat) are never re-linked during play, so they follow their authored routes.
- **With the fix:** no visible change.
- **Switch:** none (category A)
- **Developer notes:** BezierWaypoint.cpp:145-178 confirmed; the only references to SetLink/ClearLink are the interface declarations (BezierWaypoint.h, camera/CameraBehavior/FollowPath.h).

<a id="gc-05"></a>
### GC-05: Spray parameters shift to the wrong generator when one has stopped

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data.
- **Today (bugged):** the mix-up needs an object on which some spray generators are stopped and others running. On every stock object with a speed control there is also a height control, which stops or starts all generators of the object together every frame, so the stopped state is never mixed.
- **With the fix:** no visible change in vanilla; mods with mixed generators would keep each generator's own values.
- **Switch:** none (category A)
- **Developer notes:** GeneratorControl.cpp:229-269 confirmed (`continue` without i++). FastGenHeightControl (:46-64) writes +0x8D for every FastParticleGenerator of the object each frame, which also overrides a RUN_STOP generator's own stopped flag. In every stock file the FastGenSpeedControl count equals the FastGenHeightControl count.

<a id="gc-13"></a>
### GC-13: Copied scrolling textures scroll the wrong texture layer

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data: no stock object uses ShiftTexture.
- **Today (bugged):** nothing in the vanilla game. A mod with a scrolling texture on layer 1 or 2 of an object that is copied (effects, units from templates) would see the base texture slide instead.
- **With the fix:** no visible change in vanilla; such mods would scroll the intended layer.
- **Switch:** none (category A); if a key is wanted for mods: [Stability] FixShiftTextureCopy=1
- **Developer notes:** ShiftTexture.h:21-22 confirmed. Searched all data folders for "ShiftTexture": no hits.

<a id="gc-15"></a>
### GC-15: The sky calculation changes the processor's number precision

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere visible.
- **Today (bugged):** every time the date is converted for the sun, moon or stars, the main thread is switched to the processor's highest floating-point precision (the same mode sh3.exe itself sets at start-up, before Direct3D lowers it). So the game mostly runs at high precision after the first sky update. Nothing visible results; every machine does the same, so multiplayer is not affected either.
- **With the fix:** restoring the previous mode would put the game back on Direct3D's low precision for much of the time, which risks real problems (jittering positions far from the origin, accumulated timing errors) that the game has never been tested with.
- **Switch:** none (keep the original behaviour)
- **Developer notes:** SEnvMgr.cpp:976-978 `_clearfp(); _controlfp(0, 0x300); _controlfp(0, 0x30000);` = round to nearest, 64-bit precision. sh3.exe Main.cpp:153 sets _PC_64 itself; the device is created without D3DCREATE_FPU_PRESERVE (dll-rebuild/K1.md, K4.md), so D3D sets 24-bit. The remark in the dll-rebuild notes that "the game runs at 24-bit" is therefore only true until the first sky update (or until D3D sets the word again).

<a id="mp-07"></a>
### MP-07: Replays record nothing (the replay feature is switched off)

- **Verdict:** not player-visible (should be category A); probably intended (a feature Ubisoft disabled)
- **Where it shows:** nowhere in the shipped game. Vanilla and GWX menus have no way to reach replays: the main menu has no "Replays" button (item 0x63000008 is absent from data/Menu/menu_1024_768.ini) and the in-game save page never enters its "save replay" mode. SP and MP alike.
- **Today (bugged):** the game keeps a replay file while you play, but it only ever contains its header. Nobody can see this, because there is no menu to save or play a replay. Every saved game also gets an empty .rsf file next to it, and a save loads only if that file is present.
- **With the fix:** if recording were switched on, replays would hold the game's message stream. Nothing in the menus would use it, and the temporary replay file would grow for the whole mission.
- **Switch:** none. Make the .rsf optional on load as a plain robustness fix (category A). Re-enabling replays would be a feature, not a fix.
- **Developer notes:** confirmed in Multiplayer/PageModes.cpp (CPageModeA::Load 202, CPageModeB::Start 311, Run 375, CPageModeC::Save 451) and PageNetSession.cpp:537: SetSourceB(0) every time, so the CReplayMux::Write `ps[k+1]` branch never runs. PageSaveInGame::SaveReplay (0x46fed0) needs m_934 == 3, which nothing sets (only 1 and 2 are assigned). PageMain.cpp:226 opens 0x1b000000 for item 0x63000008, which the stock ini does not define. The audit's "replays saved in SP or MP show nothing" is right about the files, but no player can reach the replay feature.

<a id="mp-27"></a>
### MP-27: Sensor contacts of ships and aircraft carry a speed of 0

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** no reader found; vanilla and GWX exe.
- **Today (bugged):** the sensor report stores 0 as the "speed" of every surface ship and aircraft it detects (only submarine targets get their real speed). As far as the exe source shows, nothing reads that value for sensor contacts, so the player sees no difference.
- **With the fix:** the real speed would be stored. No visible change unless some plugin or external DLL reads it.
- **Switch:** none (leave as is, or fix silently as category A).
- **Developer notes:** the field names in ContactSample are swapped: UpdateContact's 5th argument (`speed`, sample +0x34 m_fSpeed) receives target->m_fHeading and is read as a heading (MisTargeting.cpp:682, SM_Mission.cpp:77/99); the 6th (`range`, +0x38 m_fRange) receives Detect's speed. The only reader of +0x38 I found is for the OWN contact (g_pOwnContact + 0x68: PeriscopeView.cpp:843, CPHsieSensors.cpp:38), not for sensor contacts. Searched for m_samples[..].m_fRange and raw +0x68/+0xa4/+0xe0 offsets on contacts.

<a id="krn-13"></a>
### KRN-13: Antialiasing: occlusion-query table can mix up queries (our code)

- **Status (2026-12-02):** superseded. The scale table is gone: a query now draws into the back buffer, which is not multisampled, so no count needs scaling (Kernel/MultiSample.cpp, `MS_QueryBegin`). The halo now has the same brightness at every `AntiAliasing` setting. (It does not make the "golf ball sun" bigger: see `[Display] SunHaloBrightness`.)
- **Verdict:** not player-visible (should be category A)
- **Where it shows:** only with [Display] AntiAliasing on, and only if more than 32 occlusion queries were alive at once. In the game only the sun halo (game/SunHalo.cpp) creates occlusion queries: one per SunHalo object, so far below 32. No .act plugin source creates one.
- **Today (bugged):** nothing visible. The sun glare is measured correctly with antialiasing on.
- **With the fix:** no change in the game; the code would stay correct if a future feature or mod used many queries.
- **Switch:** none. Fix it in code (store the "begun on the multisampled target" flag per query object or use a larger table).
- **Developer notes:** Kernel/MultiSample.cpp 381-411, hooks KernelImpl_D3D.h:159-160. grep for sOcclusionQuery over E:\SH3\src: only SunHalo.cpp:14 creates one (Kernel.cpp has the class). GWX's binary DLLs were not checked, but stock EnvSim etc. do not create queries.

<a id="krn-65"></a>
### KRN-65: Widescreen view fix remembers only one camera (our code)

- **Verdict:** not player-visible (should be category A): only one camera ever goes through the hook
- **Where it shows:** nowhere today. The only caller is the scene's own camera (game/scene.cpp:969, m_camera).
- **Today (bugged):** nothing visible; the single remembered camera is always the one passed.
- **With the fix:** no change; the code would stay safe if a second camera were routed through the hook later.
- **Switch:** none. Fix in code (a small per-camera table) or leave.
- **Developer notes:** Modernization.cpp 781-815; MOD_CAM_SETPARAMS is used only at scene.cpp:969. The sx read back from the camera (m_camera._unk_0xe4) is already undone by the `sx == g.vapp.sx` test. The l/t/r/b come from scene's own camParams, not read back. If anything is changed, use [Display].

<a id="krn-66"></a>
### KRN-66: Widescreen layout bracket keeps a single saved state (our code)

- **Verdict:** not player-visible (should be category A): every bracket in the game is matched and none is nested
- **Where it shows:** nowhere today.
- **Today (bugged):** nothing visible. Each "enter layout" is followed by its own "leave" for the same camera in the same function.
- **With the fix:** no change.
- **Switch:** none. Optionally ignore an Enter while one is open (one line) as a guard; no switch.
- **Developer notes:** Modernization.cpp 829-877. MOD_VIEW_ENTER_LAYOUT is used at PeriscopeView.cpp 434, 687, 771, 856 and PageBinocular.cpp:135, each followed by MOD_UI_REAPPLY (Mod_UiResume -> LeaveLayout) on the same camera with no return in between and only projection calls inside. PageGuiEventCamera.cpp:78 calls Resume without Enter, which LeaveLayout ignores (g.ecam null).

<a id="gd-22"></a>
### GD-22: ubi.com lobby: sessions with long names are never updated or removed

- **Verdict:** not player-visible (should be category A): unreachable
- **Where it shows:** nowhere. Only the ubi.com online lobby used this code. That service is gone, and our GameServiceSDK stub never delivers lobby messages. LAN multiplayer uses a different path.
- **Today (bugged):** nothing (the code cannot run).
- **With the fix:** nothing.
- **Switch:** none.
- **Developer notes:** confirmed GSLobbyMsgs.cpp:55-58 (GetText 0x21 into SetName -> CopyName(m_Name, 0x10), GSItem.cpp:30-33); the later lookups use the full name. Fix only if the remote lobby is ever revived.

<a id="ge-09"></a>
### GE-09: Stuka dive siren never stops on aircraft without a "damage controller"

- **Verdict:** not player-visible (should be category A): the case cannot occur
- **Where it shows:** nowhere. Only the Ju 87 Stuka has a siren in stock data, and the "damage controller" in the entry is the airplane's AI controller, the same object that starts the siren.
- **Today (bugged):** nothing: the siren plays for 10 seconds per dive and stops, as intended.
- **With the fix:** no change.
- **Switch:** none (moving the countdown out of the block is harmless and can be done as a code clean-up).
- **Developer notes:** SdAirplane.cpp:90 looks up id 0x393F8A7E = AIAIRPLANE_CLASSID (SH3Sim/AIAirplane.cpp:24), the AI controller whose m_p340 sends 0x177C9549 (AIAirplane.cpp:164, 179). If it sends the message, it exists, so m_pDamage is found (depth 2 on the same object). "Siren" occurs only in data/Air/ADB_JU87Stuka. A mod would need a siren sound plus a plane without AI to hit it.

## Default changes after the second audit (2026-11-27)

MIS-18 (`FixMissionTimeTrigger`), MIS-28 (`FixTrafficSkipAfterRemoval`) and MIS-31 (`FixRadioQueueSkip`) default to 0 (the user). They change the mission logic, which every machine runs in lockstep from the server's 0x6f tick and which an in-mission load replays from the log (docs/stability/audit2/verification.md, A2-EXE-03): a save made by another build or with another value replays differently, and multiplayer players with different values diverge. Their entries say so.

## After the second audit's fix round (2026-11-27)

The second audit changed what some switches do. The entries above describe the current behaviour; this is the list by audit id.

<a id="a2-mp-03"></a>
- **A2-MP-03**, [MP-20](#mp-20) (`FixLargeMessages`): an extended-length message always goes on the reliable stream.

<a id="a2-mp-04"></a>
- **A2-MP-04**, [MP-13](#mp-13) (`FixSaveWindowMessages`): held messages go into this save's .isf and into the running log.

<a id="a2-b-01"></a>
- **A2-B-01**, [SH3A-08](#sh3a-08) (`FixCareerSummaryShips`): the career summary text is cut to its buffer (the real counts overflowed it); output unchanged when it fits.

<a id="a2-b-02"></a>
- **A2-B-02**, [SH3A-55](#sh3a-55) (`FixFreeHiring`): a recruit is refused only when it costs more than 0 and the renown is below the cost.

<a id="a2-b-03"></a>
- **A2-B-03**, [SH3A-19](#sh3a-19) (`FixDepartureBaseLookup`): a departure point never set (0/0) is not written; a stale point of an earlier career still can be (mods only; accepted).

<a id="a2-b-04"></a>
- **A2-B-04**, [GA-04](#ga-04) (`DamagedRoomTubeIcons`): see the entry; the switch stays off by default.

- **A2-B-07**, [SH3A-20](#sh3a-20) (`FixMissingAmmoTable`): kept as it is (the user): without a table row the previous boat's tower, guns and equipment stay, also on a boat change, in a single mission, at a multiplayer start and before the boat's Year0.

<a id="a2-cpk-13"></a>
### A2-CPK-13: Which values in the ini turn a switch off

- **Verdict:** confirmed (a nit in our own switch code, found by the second audit; fixed)
- **Where it shows:** `communitypatches.ini`, every key of `[Stability]` including `Enabled`, for anyone who edits the file by hand.
- **Today (bugged):** Before the second audit's fix round only the exact value `0` turned a switch off. `FixSomething=0 ; my note`, `off`, `false` and `no` all counted as on, so a fix could run although the player believed he had turned it off.
- **With the fix:** A switch is on for `1`, `on`, `true` and `yes` and off for `0`, `off`, `false` and `no`, in capitals or small letters, with blanks around the word and a `;` comment after it ignored. A missing key, an empty value and every other value (`zzz`, `2`, `00`) give the switch its default, as communitypatches.ini.md section 1 says for a malformed value. (From the second audit until 2026-12-16 every other value meant on; the user's decision of 2026-12-16, docs/modernization/TEST_DECISIONS.md item 1, made it keep the default. The `[Debug]` switches and SimData's reading of `MessageLog` follow the same rules, item 2.)
- **Side effects / risks:** None known. Saves: no effect. Multiplayer: no effect by itself; it only decides which fixes run on your machine.
- **Switch:** none (this is how every switch is read).
- **Developer notes:** Stability/IniValue.h StabSwitchValue (the one word of the value is compared; GetPrivateProfileString keeps an inline comment, hence the `;` case), Stability/Stability.cpp ReadSwitch for `Enabled` and every switch. Tests: src/tests/Stability/test_stab_switch.cpp, src/tests/CommunityPatches/run_ini_fallback.py (every key: garbage, `2`, `00`, `on`, `YES` ...). Finding: docs/stability/audit2/cp_kernel_rest.md; fix: audit2/fixes_cp_kernel.md.

## Third audit switches (2026-11-27)

The third audit added 41 switches for bugs of the original game (findings, verification and fix logs: docs/stability/audit3/). Their entries are in the thematic sections above; the defaults are the user's decisions.

| ID | Switch | Default | Title |
|---|---|---|---|
| [A3-G1-01](#a3-g1-01) | `FixSaveExitFlag` | 1 | After one "Save and exit", losing the boat later in the same session does not end the patrol or the career |
| [A3-G1-02](#a3-g1-02) | `FixWarOverCareerInfo` | 1 | Load career list: a career that ended with the war is shown as if it were still in progress |
| [A3-G1-03](#a3-g1-03) | `FixNewCareerCancel` | 1 | Answering "No" to "New career" still wipes the current career's experience, rank and emblem |
| [A3-G1-04](#a3-g1-04) | `FixStartYearBoatType` | 1 | New career: after changing the start year the boat type can come from the previous year's flotilla (GWX: wrong boat for 1945) |
| [A3-G1-05](#a3-g1-05) | `FixPatrolReportRank` | 1 | Patrol report names your current rank for a promotion that happened on an earlier patrol |
| [A3-G1-08](#a3-g1-08) | `FixRealismEscape` | 1 | Realism page: Escape keeps the changes that "Back" throws away |
| [A3-G1-09](#a3-g1-09) | `FixFlotillaLastDay` | 1 | On the 31st of a flotilla's last month you are moved to the next flotilla a day early and without the transfer message |
| [A3-G1-10](#a3-g1-10) | `FixFastSecondClick` | 0 | The second of two quick mouse clicks on the same spot is ignored |
| [A3-G1-11](#a3-g1-11) | `FixOneFrameClick` | 1 | Very short clicks and key presses are lost when the game runs slowly |
| [A3-G1-15](#a3-g1-15) | `FixWoundedCounter` | 1 | A wounded man who dies with his compartment while recovering is still counted as wounded for the rest of the patrol |
| [A3-G1-16](#a3-g1-16) | `FixRestMarkMorale` | 1 | The "needs rest" mark never appears for petty officers and officers whose morale is at the bottom |
| [A3-G1-17](#a3-g1-17) | `FixTorpedoHitMorale` | 1 | The crew never gains morale from a torpedo hit although Basic.cfg defines the gain |
| [A3-G1-21](#a3-g1-21) | `FixAftRoomCasualties` | 1 | Type VII and IX: the crew in the aft torpedo room is never hurt by damage to that room |
| [A3-G1-22](#a3-g1-22) | `FixDiveOfficerPost` | 1 | Diving with a destroyed compartment: the bridge officer stays on the bridge and "Compartment destroyed!" pops up at every dive |
| [A3-G1-23](#a3-g1-23) | `FixHireOfficerPost` | 1 | Barracks: the "Hire" button does nothing for an officer although officer posts are free |
| [A3-G1-27](#a3-g1-27) | `FixWoundedBadge` | 1 | Wounded badge refused with "Crewman not wounded during last patrol" for a man who was wounded, and never given to a holder of another medal |
| [A3-G1-29](#a3-g1-29) | `FixBridgeDoubleClick` | 1 | Crew management: double-clicking a man to send him to the bridge does nothing while a gun is manned |
| [A3-G1-31](#a3-g1-31) | `FixCrewSwapCompartment` | 1 | Crew swaps by drag and drop give the man who comes back the wrong compartment, so a killed man's figure can stay on the boat |
| [A3-G1-35](#a3-g1-35) | `FixCoatingDisplay` | 1 | U-boat page: hull coatings show a price that is not the price charged, and the wrong coating is highlighted |
| [A3-G1-36](#a3-g1-36) | `FixTorpedoStockReroll` | 0 | U-boat page: the base's torpedo stock is rolled again every time the torpedo tab is clicked |
| [A3-G1-37](#a3-g1-37) | `FixTorpedoStockLines` | 1 | U-boat page: a line of the base's torpedo stock can show another torpedo type's name and count |
| [A3-G1-38](#a3-g1-38) | `KeepPrePatrolPurchases` | 1 | Equipment bought before the first patrol is lost when the career is loaded again, but the renown stays spent |
| [A3-G1-39](#a3-g1-39) | `FixPortTorpedoLoadout` | 0 | In port, the torpedo arrangement you bought is lost after a restart, a museum visit or a year change (the fix adds one key to the career file) |
| [A3-G1-40](#a3-g1-40) | `FixPortDropSelection` | 1 | Port torpedo loadout: after dragging a torpedo, the frame and description show another slot, and the next purchase goes to the old slot |
| [A3-G1-42](#a3-g1-42) | `FixSnorkelPicture` | 0 | U-boat page: a fitted snorkel is never drawn on the boat picture |
| [A3-G1-46](#a3-g1-46) | `FixHudClockDate` | 0 | HUD clock: the hour is local time but the date beside it is not, so the date is a day off for a few hours around midnight |
| [A3-G2-03](#a3-g2-03) | `FixMedalExperienceSum` | 0 | Player medals come far too early: they are counted on the sum of all patrols' running experience totals |
| [A3-G2-04](#a3-g2-04) | `FixPlayerRankEvolution` | 1 | Your rank drops when you spend renown, and the fourth rank is never given |
| [A3-G2-05](#a3-g2-05) | `FixMineDepthBand` | 0 | Mines lie half a depth band deeper than the mission file says |
| [A3-G2-06](#a3-g2-06) | `FixContactAspectStern` | 1 | Contact reports say "Moving away!" for a ship that shows you its port side |
| [A3-G2-09](#a3-g2-09) | `FixMpGeneratorShallowTest` | 1 | Generated multiplayer missions: the shallow-water check looks 10-20 km away from the chosen spot |
| [A3-G2-12](#a3-g2-12) | `FixCrewReportTimeout` | 1 | A crew report that has to wait is dropped too early across a full hour, or never across midnight |
| [A3-G2-13](#a3-g2-13) | `FixSaveKeepsCourse` | 1 | Saving before the navigation map was drawn can lose the plotted course or its first waypoint |
| [A3-G2-14](#a3-g2-14) | `FixScopeTargetPointer` | 1 | Periscope and UZO: the arrow pointing to a selected target outside the view is on the wrong side or missing |
| [A3-G2-15](#a3-g2-15) | `FixMapGridDarkLines` | 1 | Navigation map: the dark vertical grid lines slide with the screen instead of staying on the map |
| [A3-G2-16](#a3-g2-16) | `FixContactRangeNoise` | 0 | Map: the range shown for a contact held by active sonar becomes almost exact after a few pings |
| [A3-G2-18](#a3-g2-18) | `FixProfileScanKeepsRank` | 1 | A player profile without a finished patrol shows another profile's rank after the game starts |
| [A3-G2-21](#a3-g2-21) | `FixCrashDiveAlarm` | 1 | The dive alarm rings for a crash dive order that the boat ignores |
| [A3-G2-22](#a3-g2-22) | `FixToolTipFadeIn` | 1 | Tool tips pop up mostly opaque instead of fading in |
| [A3-G2-23](#a3-g2-23) | `FixMapKeyScrollSpeed` | 1 | Navigation map scrolls at a slightly different speed in each key direction |
| [A3-G2-25](#a3-g2-25) | `FixCrewSoundVariant6` | 1 | Crew speech: one alert state is missing from the list that picks the voice variant |
| [A3-COL-02](#a3-col-02) | `FixZonesForceMultiplier` | 0 | Option: use the cargo explosion strengths written in Zones.cfg (the original game ignores them) |

Two more results of the third audit concern switches of this document: the default of [COL-78](#col-78) `FixReflectionClipRestore` changed to 0 (A3-SIDE-03), and [A3-COL-02](#a3-col-02) `FixZonesForceMultiplier` is the option on top of a reconstruction correction ([STABILITY_FIXES.md](STABILITY_FIXES.md#a3-col-02)).

## Test round decisions (2026-12-16)

Four bugs of the original game that the test rounds 1-3 found (docs/modernization/TEST_DECISIONS.md, items 9, 10, 11 and 13); the user decided to fix each now, with a switch, default 1. Each was checked in the original binaries; the tests are named in each entry.

<a id="td-09"></a>
### TD-09: A damaged in-mission save or a malicious multiplayer peer can overrun the stack through the map tools' name

- **Verdict:** confirmed in the original binary (sh3.exe 0x4ac7c0: `sub esp,8`, the name "MapTool" copied into the 8 bytes, then ReadString 0x4096f0 with that buffer, which reads a length byte and up to 255 characters with no bound and appends a zero).
- **Where it shows:** Only with a damaged in-mission save (the `.isf` holds the map tools' message) or a multiplayer peer that sends a longer name on purpose: the game's own writer always sends "MapTool". Not seen in normal play.
- **Today (bugged):** A name of 8 characters or more is written past the 8-byte stack buffer into the saved registers and the return address of CMapTools::Serialize: a crash, or a jump to an address taken from the save or the packet.
- **With the fix:** At most 7 characters are read. A longer name is refused: its characters are skipped (so the rest of the save or packet is read in step, and a stream that ends inside them sets the stream's error flag as 1.4b's read does), nothing is stored, and the message does nothing (CMapTools::OnReceive does not reload the `.map` marks). The stream's error flag is not set for the refused name, because MessageNet keeps it for the rest of the packet and the messages after this one would then be read as garbage.
- **Side effects / risks:** None in normal play (the name is always "MapTool"). Saves: nothing written changes; a save with a bad name loads without its map marks instead of crashing. Multiplayer: nothing sent changes.
- **Switch:** `[Stability] FixMapToolsNameRead`, default 1 (the user's decision, 2026-12-16). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Menu/MapTools.cpp CMapTools::Serialize (StabReadMapToolsName) and OnReceive (g_stabMapToolsRefused, cleared by OnReceive and by a write). Tests: run_t7_fixa.py case "CMapTools::Serialize (TD-09)" and "CMapTools::OnReceive (TD-09)" (off = the emulated 1.4b on names of 0..7 characters, both directions, and a short stream; on: names of 8, 20 and 255 characters are skipped with the stream in step and nothing written past the buffer, where 1.4b overruns its frame and does not return for 20 and 255; OnReceive of a refused message loads nothing).

<a id="td-10"></a>
### TD-10: Multiplayer: a ship's ordered shaft speeds do not reach a machine whose copy of the order message holds fewer shafts

- **Verdict:** confirmed in the original binary (SH3Sim.act sShipCmdMsg::Serialize 0x10025980: the post time and the rudder order (two big-endian dwords, 0x1002598f / 0x10025999), the declutch byte (0x100259a3), then as many big-endian dwords of m_Data as the count byte at +0x44 says (read at 0x100259a8 and 0x10025a44, the IMessage sub-object's +0x40); the count itself is never written. A ship with 2 shafts sends 9 + 2 x 4 = 17 bytes).
- **Where it shows:** Multiplayer only, on the machines that do not simulate a ship (they apply its orders). The receiving message object is the receiver's own copy, whose count CSimShipNet::Refresh sets to the ship's record count on that machine; a copy whose count is 0 or smaller than the sender's (a message object made by its creator; a ship whose records were not there yet when Refresh ran; data that differs between the machines) reads fewer shaft speeds than were sent, and the rest of the message is skipped by MessageNet.
- **Today (bugged):** The shaft speeds the receiver did not read keep their old values: the remote copy of the ship runs its propellers at stale speeds until the next position update corrects it.
- **With the fix:** The receiver takes the number of shaft speeds from the length of the message as MessageNet framed it (CNetStream::m_length, the stream's first member, set by CMessenger::Update around the call; the message's 2-byte header and 2-byte object id come before the body) and reads every speed the sender wrote, at most 8. Where the length gives no whole number of 0..8 dwords (no framing, as in a test stream; another header form; a damaged message) the receiver keeps 1.4b's count, capped at 8.
- **Side effects / risks:** Multiplayer only. What is sent does not change, so a 1.4b sender (or a build with the switch off) works with a fixed receiver. Saves: nothing written changes.
- **Switch:** `[Stability] FixShipCmdShafts`, default 1 (the user's decision, 2026-12-16). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** SH3Sim/SimMessages.cpp sShipCmdMsg::Serialize, StabShipCmdShafts. Tests: run_t7_fixa.py case "sShipCmdMsg::Serialize (TD-10)" (off = the emulated 1.4b reader and writer; on: a receiver with count 0 reads the 2 shafts of a framed 17-byte message); src/tests/formats/test_fmt_msgstream.cpp still checks the 1.4b form (the format programs are built without the fixes).

<a id="fa-sim-1"></a>
### FA-sim-1: Career radio messages: a line without a text shows the end of an earlier, longer line

- **Verdict:** confirmed in the original binary (sh3.exe CRadioMessageList::Load 0x4c8940; the emulated original gives the second of the lines `1940 5 3 12 0 100 0 Same date, later in the file` and `1941 1 1 0 0 100 0` the text at g_szRadioLine+25, "later in the file").
- **Where it shows:** Career radio messages (data/Campaigns/Campaign/messages_*.txt), only for a line of 7 numbers without a text after a longer line. The stock (de, en), GWX (de, en, fr) and OneAlex (en) files have no such line (checked 2026-12-16); a mod's file can.
- **Today (bugged):** The search for the text (the 8th token) does not stop at the end of the line: it runs past the line's newline and its terminating zero into what is left of an earlier, longer line in the 64 KB line buffer, and the message shows that leftover. When nothing is left over (the buffer holds zeros there) 1.4b finds no text and skips the line.
- **With the fix:** The search stops at the line's terminating zero: such a line has no text and is skipped, as 1.4b skips it when nothing is left over.
- **Side effects / risks:** Only lines without a text change (they are no longer shown with a stray text). Saves: no effect. Multiplayer: no effect.
- **Switch:** `[Stability] FixRadioLineNoText`, default 1 (the user's decision, 2026-12-16). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Mission/CampaignRadioMessages.cpp CRadioMessageList::Load, the token loop. Tests: src/tests/Stability/test_fixa_radio.cpp (native, both toolchains: off takes the leftover, on skips the line) and run_t7_fixa.py case "CRadioMessageList::Load leftover text (FA-sim-1)" (off = the emulated 1.4b; on: no message for the line).

<a id="td-13"></a>
### TD-13: Contacts in saves and multiplayer messages carry a raw pointer of the program (blocks loading x86 saves in the x64 build)

- **Verdict:** confirmed in the original binary (sh3.exe sUnitContact::Serialize 0x4b3c10: `push 0xc0` / `lea eax,[edi+0x20]` and WriteBytes 0x4856b0 or ReadBytes 0x4b36b0 at 0x4b3c41 / 0x4b3c48: the three ContactSample records of the contact as one raw block, each with CEarthCoords' vftable pointer at +0x08; the inline CEarthCoords constructor 0x4ab2b0 stores the vftable 0x529470 at +0).
- **Where it shows:** Every in-mission save (the contacts manager saves each contact as this message) and multiplayer contact updates. A save or message of another build puts that build's vftable address into the contact's positions; the x64 build (stage 3c) could not read an x86 block at all (its ContactSample is 0x48 bytes, the pointer 8 bytes).
- **Today (bugged):** The vftable address of the writing build is stored and loaded back into the object. Within one build it is the same address and nothing shows; across builds the contact positions get a foreign vftable.
- **With the fix:** The samples are written field by field in exactly 1.4b's x86 block form (0x40 bytes per sample: hour, minute, mission time, the vftable slot, the position's type id, x, z, y, the heading vector, heading, speed, with the two 4-byte paddings at +0x24 and +0x3c); the x86 build writes the object's own vftable pointer into the vftable slot, as 1.4b does, the x64 build writes 0 there, and the paddings are written as 0; a load reads the fields and ignores the vftable slot and the paddings, so the object keeps its own vftable. The x86 and x64 builds read each other's blocks. A block cut short by the end of the stream leaves the samples as they were. Every build reads the field form whatever the switch says (the user's decision, 2026-12-16: the switch only chooses how an x86 build writes), and the x64 build also writes it whatever the switch says (it has no raw x86 form).
- **Side effects / risks:** Saves: the block keeps its size and layout, and an x86 build writes the same bytes as 1.4b except the paddings (which 1.4b fills with whatever the memory held; now 0). A save written with the switch on therefore loads with the switch at 0 or `[Stability] Enabled=0` in the same build exactly as today, and a save written with it at 0 loads with it at 1. A save written by the x64 build has 0 in the vftable slot; every build ignores the slot on load, so it loads in the x86 build whatever the switch. Multiplayer: the same block goes over the network; a receiver ignores the sender's slot whatever its switch, and a 1.4b peer copies it as before.
- **Switch:** `[Stability] FixContactSampleFields`, default 1 (the user's decision, 2026-12-16: fix it now, not in the snapshot save work). 1 = the fix, 0 = the original raw block when writing (x86 only; loading always uses the field form).
- **Developer notes:** Mission/MisContacts.cpp sUnitContact::Serialize, StabSerializeSamples (noinline: inlined, it changed cl's inlining of the stream helpers in the rest of Serialize) with StabPackSample / StabUnpackSample (the only place a ContactSample, or anything that holds one, goes through SerializeBlock or a raw copy: the samples are otherwise copied member by member in memory). Tests: run_t7.py-style emulated case "sUnitContact::Serialize (TD-13)" in run_t7_fixa.py (off = the emulated 1.4b block when writing; on: the block bytes equal 1.4b's but for the paddings, which are 0; a load keeps the object's vftable with the switch on and off) ; the layout checklist row of ContactSample (src/tests/invariants/status/layout.tsv) is now `test`: the stream form no longer depends on the in-memory layout (src/tests/layout/run_tests.py still checks the x86 offsets the field form copies).

## Load times (2026-12-17)

Changes that make loads shorter without changing what is loaded ([LOAD_TIMES.md](LOAD_TIMES.md); GROUNDWORK.md section 5.3a). Each has a switch; nothing a player sees in the game should change.

<a id="krn-71"></a>
### KRN-71: Loading a mission, a save or the museum takes long; part of it is the scene loader searching the whole world once per unresolved reference

- **Verdict:** a speed change, not a bug. Checked in the original Kernel.dll (1.4b): `sRuntimeInstance::SolveLateBindings` (0x10018720) runs at the end of every scene file (`cEngAnswer::Answer` 0x10007a08, `push 0`) and from `Bind` (0x1001870b, `push 1`, the first pending binding only); per pending binding it searches a list (`FindByID` 0x10018850 with `sStdIDFinder::Message` 0x100187b0, mode 0) or `GlobalFind` (0x1000c870: the object, geometry, material and instance lists with every sub-object, mode 1), from the start, every pass. A binding whose object is not loaded yet stays pending and is searched for again at the end of every later file.
- **Where it shows:** Every load of a scene: a mission or patrol start, an in-mission save, the museum. How much of the load time it costs is not measured yet: `[Debug] LoadTimeLog` (LOAD_TIMES.md) shows it per load.
- **Today:** The loader's time grows with (pending references) x (objects in the world), per scene file.
- **With the fix:** Each pass builds an index of the searched lists (an ID gives its object) in the order the search visits them and keeps the first object of every ID, so it finds exactly the object the search finds. The world is the same after the load as without the switch.
- **Side effects / risks:** None intended: the same objects are bound, in the same order, with the same callbacks. The proof is the native test (src/tests/Kernel/run_lb_tests.py) and, in the game, `[Debug] LateBindingCheck=1`, which makes every lookup both ways and writes any difference to LoadTimes.log. The index rests on three assumptions that the test cannot prove for the game's own data (LOAD_TIMES.md section 3): no class overrides `sObject::AddChild` (true for this project's sources), the slot a found pointer is written to is never part of a searched list's structure, and the property callbacks of other DLLs are treated as changing anything (the index is rebuilt after them). Saves: no change. Multiplayer: no change (each machine loads its own scene). Memory: the index uses a private heap (16 bytes per slot, at most half full: a few MB for a large world), kept and reused by the next pass.
- **Switch:** `[Stability] FixLateBindingIndex`, default 1 (the user, 2026-12-17, after the measurements: a patrol start 14.6 -> 12.5 s, the game start 17.3 -> 16.5 s, the late-binding passes 2.07 -> 0.42 s, the same references resolved, and a LateBindingCheck run with no difference). 1 = the index, 0 = the original search.
- **Developer notes:** Kernel/Runtime.cpp SolveLateBindings hands full passes to Kernel/LateBindIndex.cpp KrnSolveLateBindings (also with LoadTimeLog on, for the counters). The index is built per pass and per list, lazily: a list from its third lookup since the last build (with LateBindingCheck from the first). After a binding's callback the indexes are dropped, except after Kernel's AssignBinding and AddVisibleSector and after a CloneGeometry that cloned nothing. Nested passes and Bind's single solves use the search. The traversal is the search's own (`Sweep` / `SweepSubObjects` with a collecting finder), so the order is the original's by construction; first-found wins for a duplicate ID, the ordinal gives the exact number of objects the search would have visited. Test: run_lb_tests.py (both toolchains, three seeds: the traces with the switch off, on, with the log, with the check must be equal; teeth: a deliberately wrong index that keeps the last object of an ID changes the trace, and LateBindingCheck reports it).

## Weather and wind (2026-12-18)

Two bugs of the original game in how the weather follows the wind, found by reading the EnvSim code and checked in the original EnvSim.act (1.4b; GWX's / Stiebler's and H.sie's EnvSim.act do not change the code concerned). The user decided to fix both, each with a switch, default 1.

<a id="gc-17"></a>
### GC-17: The clouds drift toward the direction the wind comes from, and a weather change's front moves against the wind

- **Verdict:** confirmed in the original binary (2026-12-18); not yet tried in the game.
- **Where it shows:** The cloud layer, whenever there is wind (it scrolls at time compression x wind speed, so it is easiest to see at high time compression), and every weather change of the clouds (clear, overcast, rain clouds). Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** The clouds move toward the direction the wind comes FROM (175 to 180 degrees off), while the sea's ripples, the rain, the flags and (with GC-02) the smoke go downwind. When the clouds change, the new clouds first appear on the downwind side of the sky and their edge sweeps across against the wind.
- **With the fix:** The clouds drift downwind at the same speed, and a new weather comes in from the upwind side with its edge moving downwind, as the clouds do.
- **Side effects / risks:** A visible change of the sky's motion; nothing else (the clouds are drawn only, they are not used for detection or anything simulated). Saves: no effect (the scroll position in an in-mission save is a position in a repeating texture and loads with either setting; the stored angle of the change front keeps 1.4b's value). Multiplayer: the scroll position and the front's angle are sent as before; players with different settings see the clouds move differently, nothing goes out of step.
- **Switch:** `[Stability] FixCloudDriftDirection`, default 1 (the user's decision, 2026-12-18). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Evidence, original EnvSim.act. `Clouds::SetWindHeading` 0x10001650 stores (sin, cos) of (heading + 180) degrees at +0x58 / +0x5c (the downwind vector as east, north; heading = where the wind comes from, 0 = north, as GlobalWind::SetWind 0x10004c00), and +0x164 = heading + 90 degrees in radians. `Clouds::Action` 0x100017f0: 0x10001a4f-0x10001a6d `U += dir.x * d` (`fadd [ebp+0x148]`), `V -= dir.y * d` (`fsubr [ebp+0x14c]`), with d = time scale x wind speed x 0.0005 x dt and dir the downwind vector turned by +0x150 (0 unless a weather message sets it); the wrap that follows brings both U and V back into [0, 1) from either side (0x10001a75-0x10001b3b: x >= 1 and x < 0 each subtract floor(x)). `Clouds::BeforeRender` 0x10001cb0 loads the vertex shader constants c4 = (T cos s, T sin s, 0, U), c5 = (-T sin s, T cos s, 0, V) (T the tiling factor, s +0x150) and, during a change, c6 = (cos a, sin a, 0, m_fTransition), c7 = (-sin a, cos a, 0, 0) with a = +0x164 (0x10001fd8-0x1000207a); the shader (Clouds.cpp, `dp4 oT0.x, v2, c4` ...) gives oT0 = T R(s) uv + (U, V), oT1.x = cos a u + sin a v + m_fTransition. The dome (scene.dat's "Clouds" object, GWX and Steam: its only texture-coordinate map: 967 coordinates in a disc of radius 0.988 around 0) has u ~ +x / 4400 (east) and v ~ -z / 4400 (south) over its 2100-unit radius. So the picture moves by -(U, V) / T in (u, v): 1.4b's U += east, V -= north moves it west for an east wind, i.e. upwind. The front of the transition texture is a line of constant oT1.x; (cos a, sin a) = (-sin h, cos h) is the downwind direction in (u, v), and m_fTransition grows (-0.5 to 1.5), so the front moves by -(cos a, sin a): upwind, and the new weather (high oT1.x) appears on the downwind side first. Fix: Clouds.cpp, `Clouds::Action` scrolls by -d (U -= east, V += north), and `Clouds::BeforeRender` turns c6 / c7 by 180 degrees (a = heading - 90: cos and sin negated), so the front moves downwind and the new weather comes from upwind; because the texture coordinates are a disc around 0 (point symmetric), the turned front sweeps the same range of the transition texture in the same time. m_fWindAngle is not changed, so the weather message and saves carry 1.4b's value. Switch off: one test of the switch static in each function. Tests: run_t7.py cases "Clouds::Action" and "Clouds::BeforeRender" (off = the emulated 1.4b functions; on: the scroll moves the picture downwind for eight headings, with the wrap; the front's direction c6 points upwind, so the front moves downwind).

<a id="gc-18"></a>
### GC-18: With the wind steady at its strongest or weakest, the sea's ripples, the rain and the flags stop turning with the wind

- **Verdict:** confirmed in the original binary (2026-12-18); not yet tried in the game.
- **Where it shows:** At sea while the wind speed has reached its target and sits at the limit: the strongest wind (15 m/s, a storm, or Stiebler's foggy-storm wind) or the weakest (0.45 m/s, 7.5 m/s beyond 60 degrees latitude). Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** The wind keeps turning toward its new direction (the weather report, the clouds and, with GC-02, the smoke follow it), but the sea's surface ripples, the rain and the flags keep the direction the wind had when its speed last changed, so they can blow at a large angle to the rest. They catch up as soon as the speed changes again. (At any other speed the speed is always slightly changing, so they follow.)
- **With the fix:** The sea's ripples, the rain and the flags turn with the wind at every speed. The large swell still takes a new direction only when the wave surface is rebuilt (when the wind speed changes the wave harmonics enough), as in 1.4b.
- **Side effects / risks:** Cosmetic (the sea's wind direction moves the ripple texture, the rain streaks and the flags; the large waves are not changed). Saves: no effect (the direction is recomputed from the wind). Multiplayer: every machine computes it from the shared wind, as before; players with different settings see the ripples, rain and flags differently, nothing goes out of step.
- **Switch:** `[Stability] FixSeaWindDirection`, default 1 (the user's decision, 2026-12-18). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Evidence, original EnvSim.act. `SEnvMgr::Animate` 0x1000d8c0: the heading branch (`fabs(end - start) > dt * WindHeadingChangeSpeed || changed`, 0x1000e52f) turns +0x3c8 and calls `Clouds::SetWindHeading` (0x1000e631); the speed branch (`fabs(end speed - speed) > 0 || changed`, 0x1000e636-0x1000e657) is the only caller of `SEnvMgr::UpdateWaves` 0x10009150 in Animate (0x1000e6e4); GlobalWind::SetWind gets the heading every frame (0x1000e759). UpdateWaves writes the sea's wind direction (sin, 0, cos) of (heading + 180) degrees into the game root's sea at +0x3e8 / +0x3ec / +0x3f0 (0x10009520-0x10009564). The speed moves by a fixed step each frame without snapping to its target, so it differs from the target at any speed except where it is clamped to MinWind (+0x3dc) / MaxWind (+0x3e0) with the target at the same limit; there the speed branch does not run. Readers of the direction: Rain::Action 0x10005a20 (the drops' wind, Rain.cpp), SH3Controllers' flag (Flag.cpp, the wind on the cloth), the water's bump scroll (game/WaterObject.cpp) and the large-wave spectrum when it is rebuilt (game/Sea.cpp CSeaWaves::Init, only on UpdateWaves' harmonics test, :1571-1574, left as it is). Fix: SEnvMgr.cpp, the heading branch of Animate writes the direction with UpdateWaves' own expressions after SetWindHeading; nothing else of UpdateWaves runs, so the bump-scale steps, the wave rebuilds and their timing stay 1.4b's (UpdateWaves draws no random numbers). Switch off: one test of the switch static. Test: run_t7.py case "SEnvMgr::Animate" (off = the emulated 1.4b function on frames with the heading and / or the speed changing; on: with the speed at MaxWind the sea's direction is written as the downwind vector of the new heading, and UpdateWaves is called exactly as often as with the switch off).

## Intro movies (2026-12-19)

<a id="ui-50"></a>
### UI-50: With a Direct3D 9 wrapper such as DXVK, the intro movies play in a separate window

- **Verdict:** cause found from the user's DXVK log (2026-12-19); not yet tried in the game.
- **Where it shows:** The two intro movies at the game's start (data/Movies/Intro, .wmv), when a Direct3D 9 wrapper that has no DirectX Video Acceleration is used (DXVK; the user's log). Vanilla and GWX, x86 and x64. Without a wrapper the movies play inside the game window as before.
- **Today (bugged):** The movie opens in its own window ("ActiveMovie Window") next to the game window.
- **With the fix:** The movie plays inside the game window, filling its client area; ESC, SPACE or a click end it as before.
- **Side effects / risks:** Only when the movie player's own renderer did not get the video; otherwise nothing changes. The fallback renderer's picture fills the window (stretched, as the VMR9 path also stretches it). Saves, multiplayer: no effect.
- **Switch:** `[Stability] FixIntroVideoWindow`, default 1 (the user's decision, 2026-12-19). 1 = the fix, 0 = the original behaviour.
- **Developer notes:** Intro.dll is the DirectX 9 SDK sample VMR9\Windowless cut down (Intro/Windowless.cpp). It adds a VMR9 in windowless mode with the game window as its clipping window, then builds the .wmv graph with `RenderFile` (vmrutil.h RenderFileToVMR9), which uses the VMR9 when it can connect. The VMR9 draws through d3d9.dll, i.e. the wrapper loaded for the whole process; the user's DXVK log shows four 8 x 8 windowed devices created during the intros and a query for `IID_IDirect3DVideoDevice9` (694036ac-542a-4a3a-9a32-53bc20002c1b, dxva.h) that DXVK does not have. DirectShow then completes the graph with a windowed video renderer, and the player, written for windowless mode, never sets its owner. Fix (Windowless.cpp, StabAdoptVideoWindow after RenderFileToVMR9): when no input pin of the VMR9 is connected and the graph answers IVideoWindow, the window gets the game window as owner, WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, the game window as message drain (keys and clicks reach the subclassed window procedure), the client rectangle (also on WM_MOVE / WM_SIZE), and is shown; CloseInterfaces hides it and clears the owner and drain before the graph is released. Test: none in the emulator (DirectShow and a window are needed); the user's run with DXVK, and one without it (the VMR9 path: no change).
