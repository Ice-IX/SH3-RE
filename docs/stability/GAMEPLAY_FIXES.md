# Gameplay-changing fixes: what each bug does today and what its fix changes

Status: review of 2026-11-26 (read-only); implemented 2026-11-27 (see below). Source of the list: the category B entries of [BUG_AUDIT.md](BUG_AUDIT.md) (bugs whose fix a player could notice). Every entry was re-checked in the source and, where it decides the outcome, against the stock Steam 1.4b data. No GWX data was available, so GWX statements are inferred from the code. Nothing was tested in game; entries marked "unsettled" need an in-game check.

This is the basis for the user documentation of the `communitypatches.ini` switches. Switch names and defaults are suggestions: default 1 where the fix is uncontroversial, default 0 where it changes balance or long-accepted behaviour, or the intent is unclear.

**Implemented 2026-11-27** (category B round, agents B1-B6): every switch of the summary table is in the code
(`STAB_SWITCH(Name, default)`, Stability/Stability.h) and in `dist/communitypatches.ini`. The **Default column is the
user's decision** and is what the code and the ini use; where an entry's own "Suggested switch" line gives a
different default, the table wins. Notes from the implementation are in
[Implementation notes](#implementation-notes-2026-11-27) below. Nothing was tested in the game yet
([PLAYTEST.md](PLAYTEST.md) section 4).

| Result | Count |
|---|---|
| Visible bug, fix with a switch (confirmed, milder, worse, or unsettled) | 89 |
| Kept as is (not a bug, or probably intended) | 11 |
| Not visible to players: moved to category A (fixed without a switch) | 37 |
| **Total reviewed** (with the 3 moved back to B, counted below) | **140** |
| Added later: moved from A by the cause review, plus KRN-70 (device reset); COL-95, COL-86 and KRN-30 moved back by the fix rounds | 12 |

SIM-06 (the AI gives up a ship after a solid hit) was withdrawn before this review as probably intended.

## Summary of the visible fixes

| ID | Title | Verdict | Suggested switch | Default |
|---|---|---|---|---|
| [SH3A-08](#sh3a-08) | Career summary lists the wrong "ships sunk" breakdown | confirmed | `[Stability] FixCareerSummaryShips` | 1 |
| [SH3A-09](#sh3a-09) | Career record can miss the flotilla you just joined (long careers) | milder than the entry | `[Stability] FixCareerFlotillaList` | 1 |
| [SH3A-10](#sh3a-10) | Late-war career: pressing "Start patrol" quits the game to the desktop | confirmed | `[Stability] FixLateWarQuit` | 1 |
| [SH3A-11](#sh3a-11) | Career hub calendar spins forever on 29 February | confirmed | `[Stability] FixCalendarLeapDay` | 1 |
| [SH3A-19](#sh3a-19) | Patrol can start from the previous departure point when the home base is not in the flotilla's base list | milder than the entry | `[Stability] FixDepartureBaseLookup` | 1 |
| [SH3A-20](#sh3a-20) | Boat equipment and guns become random when Basic.cfg has no ammo table for the boat or year | confirmed | `[Stability] FixMissingAmmoTable` | 1 |
| [SH3A-21](#sh3a-21) | Radar of the wrong boat type (or none) fitted when the radar's entry does not list the boat | confirmed | `[Stability] FixRadarModelLookup` | 1 |
| [SH3A-22](#sh3a-22) | New career starts on a different date, renown or boat than the selected starting entry | confirmed | `[Stability] FixCareerStartEntry` | 1 |
| [SH3A-25](#sh3a-25) | Seamen and petty officers rarely show the "can be promoted" mark | milder than the entry | `[Stability] FixPromotionMarks` | 1 |
| [SH3A-33](#sh3a-33) | Menu mods: a progress bar in a page file ignores its "Dir" setting | confirmed | `[Stability] FixMenuBarDir` | 1 |
| [SH3A-34](#sh3a-34) | Late-war refit refused by the calendar still counts its days and can skip the port stay | confirmed | `[Stability] FixRefusedPortDays` | 0 |
| [SH3A-35](#sh3a-35) | Docking at another base of your own flotilla counts as a foreign port | unsettled | `[Stability] FixFlotillaBaseDocking` | 0 |
| [SH3A-39](#sh3a-39) | The first two damage control men cannot be hurt in their compartment | confirmed | `[Stability] FixDamageControlCasualties` | 0 |
| [SH3A-41](#sh3a-41) | First watch-plan button: some swaps refused or allowed at random, hurt men put on flak guns that are not fitted | confirmed | `[Stability] FixWatchPlanFlakCheck` | 1 |
| [SH3A-42](#sh3a-42) | Automatic crew moves skip some aft slots and do not enforce "no wounded in damage control" | confirmed | `[Stability] FixSwapCrewCategory` | 1 |
| [SH3A-43](#sh3a-43) | Dismissing a crewman can make him vanish and put a stale entry at the top of the recruit list | confirmed | `[Stability] FixDismissToPool` | 1 |
| [SH3A-44](#sh3a-44) | Returning an officer to a full pool loses him | confirmed | `[Stability] FixReturnOfficerFull` | 1 |
| [SH3A-48](#sh3a-48) | Barracks display glitches (portraits, course marks, equipment pictures, missing message) | confirmed | `[Stability] FixBarracksDisplay` | 1 |
| [SH3A-52](#sh3a-52) | At high time compression, moving wounded men to the bunks depends on random data | confirmed | `[Stability] FixWoundedToBunks` | 1 |
| [SH3A-53](#sh3a-53) | Dragging an officer checks the wrong compartment for "compartment destroyed" | confirmed | `[Stability] FixOfficerDropCompartment` | 1 |
| [SH3A-54](#sh3a-54) | Medal hit-point bonuses do nothing | confirmed | `[Stability] FixMedalHitPoints` | 1 |
| [SH3A-55](#sh3a-55) | Hiring crew is free once renown is zero or negative | confirmed | `[Stability] FixFreeHiring` | 1 |
| [SH3A-56](#sh3a-56) | A petty officer promoted to officer keeps his old station tag | milder than the entry | `[Stability] FixPromotedOfficerPost` | 1 |
| [SH3A-57](#sh3a-57) | Men stay highlighted for a medal they already hold | confirmed | `[Stability] FixMedalHighlight` | 1 |
| [SH3A-59](#sh3a-59) | Repairing the second of two identical units briefly reports it as the first unit | milder than the entry | `[Stability] FixDuplicateItemRepair` | 1 |
| [GB-12](#gb-12) | Multiplayer clients see an empty "Mission:" line for a host's generated mission | confirmed | `[Stability] FixNetMissionLine` | 1 |
| [SH3B-03](#sh3b-03) | Replays saved during a career cannot be played | confirmed | `[Stability] CareerReplayPlayback` | 0 |
| [SH3B-10](#sh3b-10) | Delete warning always says "all later saves will be deleted" | milder than the entry | `[Stability] DeleteWarningText` | 1 |
| [SH3B-27](#sh3b-27) | Conning-tower tab highlights the wrong tower at career start | confirmed | `[Stability] TowerListHighlight` | 1 |
| [SH3B-28](#sh3b-28) | Reloading a career before the first patrol gives a non-default tower the wrong guns | confirmed | `[Stability] TowerDefaultGuns` | 1 |
| [SH3B-29](#sh3b-29) | Buying a flak gun for the paired mount can push renown below zero | confirmed | `[Stability] FlakPairRenownCheck` | 1 |
| [SH3B-30](#sh3b-30) | Emblem is changed even when the purchase is refused | confirmed | `[Stability] EmblemRenownCheck` | 1 |
| [SH3B-32](#sh3b-32) | Snorkel fitting takes the wrong refit time | milder than the entry | `[Stability] SnorkelRefitTime` | 1 |
| [SH3B-33](#sh3b-33) | Boat-class info box shows VIIC data for VIIC/41 and VIIC/42 | confirmed | `[Stability] BoatInfoVariant` | 1 |
| [SH3B-37](#sh3b-37) | Torpedo page "extra reserves" caption disappears after viewing a Type II | milder than the entry | `[Stability] ExtraReservesCaption` | 1 |
| [GA-01](#ga-01) | "Engage" with "Set as default action" never engages | confirmed | `[Stability] AutoEngageDefault` | 1 |
| [GA-02](#ga-02) | Port torpedo loadout: some drag-and-drop swaps start the patrol with different torpedoes than shown | worse than the entry | `[Stability] PortTorpedoSwapRecord` | 1 |
| [GA-03](#ga-03) | At sea, dragging an aft reserve into a Type IX aft tube can load the other reserve | confirmed | `[Stability] AftReloadDragSlot` | 1 |
| [GA-04](#ga-04) | Damaged torpedo room: tube pictures not switched on VII/IX | confirmed | `[Stability] DamagedRoomTubeIcons` | 0 |
| [UI-34](#ui-34) | Long ship names garbled on the periscope | confirmed | `[Stability] PeriscopeNameLength` | 1 |
| [UI-39](#ui-39) | Single-mission boat list preselects the wrong VIIC/IXC variant; double spaces in boat names | worse than the entry | `[Stability] MissionBoatPreselect` | 1 |
| [SIM-07](#sim-07) | Escorts ignore an already burning star shell when deciding to fire another | confirmed | `[Stability] FixStarShellFlareCheck` | 0 |
| [SIM-08](#sim-08) | The ASW "one escort waits and listens while the others attack" tactic never happens | confirmed | `[Stability] FixAswWaitAndListen` | 0 |
| [SIM-14](#sim-14) | Icebergs (single-point floating objects) bob unrealistically | milder than the entry | `[Stability] FixSinglePointBuoyancy` | 1 |
| [SIM-15](#sim-15) | Searchlights/flares: light strength vs distance looks odd (spot cone is fine) | milder than the entry | not applied: intended falloff undefined | - |
| [SIM-101](#sim-101) | Multiplayer: other players see the shells of multi-barrel guns fly the wrong way | confirmed | `[Stability] FixNetMultiBarrelShots` | 1 |
| [SIM-112](#sim-112) | Magnetic torpedoes trigger depending on their compass course | confirmed | `[Stability] FixMagneticPistolAxis` | 1 |
| [SIM-113](#sim-113) | A dud torpedo scraping along a hull spawns its dud effect over and over | milder than the entry | `[Stability] FixDudEffectRepeat` | 1 |
| [SIM-208](#sim-208) | Saving drops or duplicates crew reports that were waiting to be spoken | milder than the entry | `[Stability] FixSavedCrewReports` | 1 |
| [SIM-209](#sim-209) | Submerged near enemies, the boat's "situation" goes to "hunter" without the intended damage condition | unsettled | `[Stability] FixDangerStateTest` | 0 |
| [SIM-221](#sim-221) | Long one-line texts vanish or are cut; very narrow text boxes misbehave | confirmed | `[Stability] FixLongOneLineText` | 1 |
| [SIM-226](#sim-226) | Navigation map zoom picks the wrong map if the zoom levels are listed in ascending order | confirmed | `[Stability] FixMapZoomSort` | 1 |
| [MIS-17](#mis-17) | Multiplayer generated missions never use the scripted campaign groups | confirmed | `[Stability] FixMpGeneratorScriptedLayer` | 1 |
| [MIS-18](#mis-18) | Mission time triggers that fall on the next day fire at once | confirmed | `[Stability] FixMissionTimeTrigger` | 0 |
| [MIS-21](#mis-21) | The last campaign radio message can appear twice (German version) | milder than the entry | `[Stability] FixRadioFileLastLine` | 1 |
| [MIS-28](#mis-28) | Campaign traffic: the unit after a removed one skips a move (and at patrol start may sit at its route start) | confirmed | `[Stability] FixTrafficSkipAfterRemoval` | 0 |
| [MIS-31](#mis-31) | Queued campaign radio messages come out one logic step apart | confirmed | `[Stability] FixRadioQueueSkip` | 0 |
| [MIS-38](#mis-38) | Multiplayer generated missions: an escort class entering or leaving service on the mission date is not used | confirmed | `[Stability] FixMpGeneratorServiceDates` | 1 |
| [MIS-61](#mis-61) | Gun crews on "fire at will" (and the sonar man on "follow nearest") pick friendly and neutral targets | confirmed | `[Stability] FixGunCrewFriendlyTargets` | 1 |
| [MIS-62](#mis-62) | Space-key gun targeting sends aircraft to the deck gun, never to the flak | confirmed | `[Stability] FixGunLockKeepsType` | 1 |
| [MIS-63](#mis-63) | External camera "next/previous unit" also stops on units you only know from radio reports | confirmed | `[Stability] FixCameraCycleSensorOnly` | 0 |
| [MIS-70](#mis-70) | Contact ages after loading a save | unsettled | not applied: needs an in-game repro | - |
| [MIS-72](#mis-72) | TDC gyro reading can show garbage while an empty or reloading tube is selected | confirmed | `[Stability] FixTdcEmptyTubeSpeed` | 1 |
| [MIS-73](#mis-73) | The "shallow water ahead" time-compression stop looks in the wrong place on many courses | confirmed | `[Stability] FixShallowWaterLookAhead` | 1 |
| [COL-13](#col-13) | Crew and interior never react to collisions or groundings | confirmed | `[Stability] FixCollisionCrewReaction` | 0 |
| [COL-14](#col-14) | The "any compartment flooding" interior effect never starts | confirmed | `[Stability] FixAnyCompartmentFlooding` | 1 |
| [COL-23](#col-23) | Deck parts may vanish when a ship breaks in two (suspicious) | unsettled | `[Stability] FixZoneLinkRelink` | 0 |
| [COL-29](#col-29) | Stiebler foggy storms: the 72-hour rain-fog window is measured wrongly | worse than the entry | `[Stiebler] FixFoggyStormsMonthWrap` 1, `[Stiebler] FixFoggyStormsRainTime` 0 | 1 / 0 |
| [COL-60](#col-60) | The "is this sensor fitted" counts used for the radio room equipment drift | unsettled | `[Stability] FixSensorStationCount` | 1 |
| [COL-83](#col-83) | A crew member can freeze if one of his animations has no parts | milder than the entry | `[Stability] FixAnimationEndDetection` | 1 |
| [COL-85](#col-85) | Conning tower lookouts can sweep extremely slowly | unsettled | `[Stability] FixLookoutSweepSpeed` | 1 |
| [COL-89](#col-89) | The underwater position marker of your submarine floats in the air | confirmed | `[Stability] FixSubMarkerHeight` | 0 |
| [COL-91](#col-91) | Interior texture changes of damage effects can stick | unsettled | `[Stability] FixInteriorTextureEffects` | 0 |
| [COL-93](#col-93) | Interior indicator lamps after an interior part is rebuilt | milder than the entry | `[Stability] FixIndicatorLamps` | 1 |
| [GC-02](#gc-02) | Smoke and fire never drift with the wind | confirmed | `[Stability] FixGlobalWindOnEffects` | 1 |
| [GC-04](#gc-04) | Bow spray and wake reach full strength well below the intended speed | confirmed | `[Stability] FixSpraySpeedRamp` | 1 |
| [GC-06](#gc-06) | The sun is slightly too low in summer and too high in winter | confirmed | `[Stability] FixSunDeclination` | 1 |
| [MP-25](#mp-25) | Sensor formula divisions can become infinite (detection on/off by accident) | milder than the entry | `[Stability] FixSensorDivisions` | 1 |
| [MP-26](#mp-26) | Sensor arcs that cross north (0/360) never match | milder than the entry | `[Stability] FixSensorArcWrap` | 1 |
| [KRN-61](#krn-61) | Stiebler's smoke / torpedo speech lines fail for voice numbers 10 and above | milder than the entry | `[Stiebler] FixSpeechVoicePrefix` | 1 |
| [GD-08](#gd-08) | Interior camera sway may run with unconverted settings | unsettled | `[Stability] FixInteriorSwayInit` | 0 |
| [GD-12](#gd-12) | Orbiting station camera may start around the wrong point | unsettled | `[Stability] FixAxisRotationReset` | 1 |
| [GD-13](#gd-13) | Camera zoom steps are not limited (field of view could reach zero) | milder than the entry: in the shipped ga | `[Stability] ClampCameraZoom` | 1 |
| [GD-13](#gd-13) | Crew hover zoom: switching stations while a crew member is highlighted leaves the new station one zoom step wider | confirmed (the station-switch part) | `[Stability] FixCrewHoverZoom` | 1 |
| [GD-20](#gd-20) | Wrong or garbage grid-square numbers at the eastern edges of the naval grid | confirmed | `[Stability] FixGridSquareNumbers` | 1 |
| [GE-07](#ge-07) | A sinking ship's propeller keeps sounding on the hydrophone | confirmed | `[Stability] FixSinkingShipHydrophone` | 1 |
| [GE-08](#ge-08) | An escort's sonar pings can go unheard because of escorts that stopped tracking you | confirmed | `[Stability] FixSonarPingRanking` | 1 |
| [GE-16](#ge-16) | Degenerate collision faces can let the interior camera pass through walls | unsettled | `[Stability] FixDegenerateCollisionFaces` | 0 |
| [GE-17](#ge-17) | Museum / object-view orbit camera may centre on the wrong point | milder than the entry | `[Stability] FixOrbitCameraCentre` | 1 |
| [GE-18](#ge-18) | Collision box ignores the rotation of rotated sub-parts | milder than the entry | `[Stability] FixCollisionBoxRotation` | 1 |
| [KRN-70](#krn-70) | A graphics device reset that fails (alt-tab, screen saver) is not retried | corrected (the entry's premise was wrong) | `[Stability] FixDeviceResetRetry` | 0 |
| [COL-75](#col-75) | Second flag model frozen (shared flag geometry) | confirmed (rare) | `[Stability] FixAllFlagModels` | 1 |
| [COL-77](#col-77) | Water splash clones / early self-deletion with Depth set | confirmed | `[Stability] FixWaterCrossingDepth` | 1 |
| [COL-78](#col-78) | Water reflection loses clipping with ClipPlane | confirmed | `[Stability] FixReflectionClipRestore` | 0 |
| [COL-96](#col-96) | ExtAnim name handling and links | confirmed | `[Stability] FixExtAnimEmptyRange` | 1 |
| [SIM-207](#sim-207) | Message list nodes leak and survive a reload | should be B | `[Stability] FixMessageQueueOverflow` | 1 |
| [SH3A-31](#sh3a-31) | Media keys land in the mouse-look slots | should be B | `[Stability] FixMediaKeyMouseLook` | 1 |
| [SH3A-47](#sh3a-47) | Barracks pool list views run past their arrays | should be B | `[Stability] FixPoolListBounds` | 1 |
| [K-Controllers](#k-controllers) | Animation controllers: missing interpolation cases, NaN | should be B | `[Stability] FixKernelControllers` | 1 |
| [COL-95](#col-95) | All searchlights light the water with the first one's falloff | confirmed (GWX) | `[Stability] FixSearchlightFalloff` | 1 |
| [COL-86](#col-86) | Lookouts ignore a contact exactly dead ahead | confirmed | `[Stability] FixLookoutDeadAhead` | 1 |
| [KRN-30](#krn-30) | State-machine "is variable between" test | confirmed (mods only) | `[Stability] FixStateMachineVarBetween` | 1 |
| [MP-20](#mp-20) | A message bigger than the 1 KB send stream is dropped (its object reloads without its state) | confirmed; changes saves | `[Stability] FixLargeMessages` | 0 |
| [MP-13](#mp-13) | Messages sent while a save is written go to its `.isf` instead of the running log | milder than the entry; changes saves | `[Stability] FixSaveWindowMessages` | 0 |


| [A3-G1-21](#a3-fixaftroomcasualties) | Type VII / IX: damage to the aft torpedo room can wound its crew like any other compartment (A3-G1-21). | third audit | `[Stability] FixAftRoomCasualties` | 1 |
| [A3-G1-29](#a3-fixbridgedoubleclick) | Barracks: double-clicking a man to the bridge follows the gun-crew rule by his station, not his slot number (A3-G1-29). | third audit | `[Stability] FixBridgeDoubleClick` | 1 |
| [A3-G1-35](#a3-fixcoatingdisplay) | U-boat page: coatings show the price that is charged and highlight the installed one (A3-G1-35, -41). | third audit | `[Stability] FixCoatingDisplay` | 1 |
| [A3-G2-06](#a3-fixcontactaspectstern) | "Moving away!" only for a contact showing its stern (120-240 deg), not also its port beam (1.4b: 120-300) | third audit | `[Stability] FixContactAspectStern` | 1 |
| [A3-G2-16](#a3-fixcontactrangenoise) | a sonar contact's range error is halved once, not again on every report (1.4b: the map line ended on the true position after a few reports) | third audit | `[Stability] FixContactRangeNoise` | 0 |
| [A3-G2-21](#a3-fixcrashdivealarm) | no dive alarm for a crash dive order the boat ignores (already below the crash depth) | third audit | `[Stability] FixCrashDiveAlarm` | 1 |
| [A3-G2-12](#a3-fixcrewreporttimeout) | a waiting crew report times out after its Timeout in real minutes (1.4b: HHMM numbers subtracted, wrong across the hour and midnight) | third audit | `[Stability] FixCrewReportTimeout` | 1 |
| [A3-G2-25](#a3-fixcrewsoundvariant6) | crew speech variant for monitoring state 6 (missing from 1.4b's list: the name kept the caller's variant letter) | third audit | `[Stability] FixCrewSoundVariant6` | 1 |
| [A3-G1-22](#a3-fixdiveofficerpost) | Diving: the bridge officer takes the next free post when the first one is in a destroyed compartment (A3-G1-22). | third audit | `[Stability] FixDiveOfficerPost` | 1 |
| [A3-G1-10](#a3-fixfastsecondclick) | The second click of a fast pair is no longer lost (double clicks on crew slots and equipment lists work as before) (A3-G1-10). | third audit | `[Stability] FixFastSecondClick` | 0 |
| [A3-G1-09](#a3-fixflotillalastday) | a flotilla stays available on day 31 of its last month, so the transfer runs on the 1st with its message (1.4b: silent change a day early) | third audit | `[Stability] FixFlotillaLastDay` | 1 |
| [A3-G1-23](#a3-fixhireofficerpost) | Barracks: "Hire" finds any free officer post, not only three of them (A3-G1-23). | third audit | `[Stability] FixHireOfficerPost` | 1 |
| [A3-G1-46](#a3-fixhudclockdate) | HUD clock: the date follows the local time shown (A3-G1-46). | third audit | `[Stability] FixHudClockDate` | 0 |
| [A3-G2-15](#a3-fixmapgriddarklines) | the dark vertical lines of the map's fine grid stay on the map instead of following the screen edge | third audit | `[Stability] FixMapGridDarkLines` | 1 |
| [A3-G2-23](#a3-fixmapkeyscrollspeed) | the map scrolls at the same speed in all four key directions (1.4b: 375 / 390 / 405 / 420 px/s) | third audit | `[Stability] FixMapKeyScrollSpeed` | 1 |
| [A3-G2-03](#a3-fixmedalexperiencesum) | medals 4-10 on the career experience itself instead of the sum of the per-patrol running totals (off: MedalScore values, GWX's too, are tuned to the sum) | third audit | `[Stability] FixMedalExperienceSum` | 0 |
| [A3-G2-05](#a3-fixminedepthband) | mines inside HeightIntervalMin..Max (1.4b: half an interval deeper); off: makes every minefield more dangerous | third audit | `[Stability] FixMineDepthBand` | 0 |
| [A3-G2-09](#a3-fixmpgeneratorshallowtest) | the quick-mission generator tests the water depth around the chosen point (1.4b: a square 10-20 km to the north-west) | third audit | `[Stability] FixMpGeneratorShallowTest` | 1 |
| [A3-G1-03](#a3-fixnewcareercancel) | "New career" answered with "No" no longer resets rank, experience and emblem of the current career (A3-G1-03). | third audit | `[Stability] FixNewCareerCancel` | 1 |
| [A3-G1-11](#a3-fixoneframeclick) | A click or key press shorter than one frame is no longer lost at low frame rates (A3-G1-11). | third audit | `[Stability] FixOneFrameClick` | 1 |
| [A3-G1-05](#a3-fixpatrolreportrank) | Patrol report: a promotion shows the rank given on that patrol, not the current one (A3-G1-05). | third audit | `[Stability] FixPatrolReportRank` | 1 |
| [A3-G2-04](#a3-fixplayerrankevolution) | the fourth rank is given above RankLevel3 and the rank no longer drops when renown is spent (1.4b: rank followed the unspent renown, never above the third) | third audit | `[Stability] FixPlayerRankEvolution` | 1 |
| [A3-G1-40](#a3-fixportdropselection) | Port torpedo loadout: after a drag and drop the dragged slot is the selected one (A3-G1-40). | third audit | `[Stability] FixPortDropSelection` | 1 |
| [A3-G1-39](#a3-fixporttorpedoloadout) | In port, the bought torpedo arrangement survives a restart, a museum visit and a year change (CHANGES THE CAREER FILE: one extra key) | third audit | `[Stability] FixPortTorpedoLoadout` | 0 |
| [A3-G2-18](#a3-fixprofilescankeepsrank) | reading the other players' careers at start-up no longer leaves their rank / medals on a player without a finished patrol | third audit | `[Stability] FixProfileScanKeepsRank` | 1 |
| [A3-G1-08](#a3-fixrealismescape) | Realism page: Escape discards unconfirmed changes as "Back" does (A3-G1-08). | third audit | `[Stability] FixRealismEscape` | 1 |
| [A3-G1-16](#a3-fixrestmarkmorale) | "Needs rest" mark: low morale also counts for petty officers and officers (A3-G1-16). | third audit | `[Stability] FixRestMarkMorale` | 1 |
| [A3-G1-01](#a3-fixsaveexitflag) | "Save and exit": a later loss of the boat ends the patrol and career as usual; no exit after a refused or failed save (A3-G1-01). | third audit | `[Stability] FixSaveExitFlag` | 1 |
| [A3-G2-13](#a3-fixsavekeepscourse) | a save made before the navigation map was drawn keeps the plotted course (1.4b: the course, or its first waypoint, was lost) | third audit | `[Stability] FixSaveKeepsCourse` | 1 |
| [A3-G2-14](#a3-fixscopetargetpointer) | the periscope / UZO edge pointer to a selected contact outside the view is on the correct side | third audit | `[Stability] FixScopeTargetPointer` | 1 |
| [A3-G1-42](#a3-fixsnorkelpicture) | U-boat page: the fitted snorkel is drawn on the boat picture (position not checked in game) (A3-G1-42). | third audit | `[Stability] FixSnorkelPicture` | 0 |
| [A3-G1-04](#a3-fixstartyearboattype) | New career: changing the start year takes the boat type from that year's flotilla list (A3-G1-04). | third audit | `[Stability] FixStartYearBoatType` | 1 |
| [A3-G2-22](#a3-fixtooltipfadein) | tool tips fade in from transparent (1.4b: started at about 71 % opacity) | third audit | `[Stability] FixToolTipFadeIn` | 1 |
| [A3-G1-17](#a3-fixtorpedohitmorale) | Basic.cfg's TorpedoHit morale gain per torpedo hit is applied (1.4b read the key "TorpedoImpact", which no file has: always 0) | third audit | `[Stability] FixTorpedoHitMorale` | 1 |
| [A3-G1-37](#a3-fixtorpedostocklines) | U-boat page: a torpedo stock line keeps its own text when another type is loaded (A3-G1-37). | third audit | `[Stability] FixTorpedoStockLines` | 1 |
| [A3-G1-36](#a3-fixtorpedostockreroll) | U-boat page: the base's torpedo stock is drawn once per stay, not at every click on the torpedo tab (A3-G1-36). | third audit | `[Stability] FixTorpedoStockReroll` | 0 |
| [A3-G1-02](#a3-fixwarovercareerinfo) | Load career: a career that ended with the war shows its record and patrol report instead of "in progress" values (A3-G1-02). | third audit | `[Stability] FixWarOverCareerInfo` | 1 |
| [A3-G1-27](#a3-fixwoundedbadge) | Wounded badge: can be awarded after the barracks was opened twice, and to a holder of the front clasp (A3-G1-27, -28). | third audit | `[Stability] FixWoundedBadge` | 1 |
| [A3-G1-15](#a3-fixwoundedcounter) | A healing wounded man lost with his compartment leaves the wounded count (A3-G1-15). | third audit | `[Stability] FixWoundedCounter` | 1 |
| [A3-COL-02](#a3-fixzonesforcemultiplier) | Honour Zones.cfg's AmmoForceMultiplyer / FuelForceMultiplyer / CustomForceMultiplyer (1.4b never reads them and always uses Ammo 2, Fuel 1, Custom 1; stock has  | third audit | `[Stability] FixZonesForceMultiplier` | 0 |
| [A3-G1-38](#a3-keepprepatrolpurchases) | Equipment bought before the first patrol is kept when the career is loaded again (A3-G1-38). | third audit | `[Stability] KeepPrePatrolPurchases` | 1 |
## Implementation notes (2026-11-27)

Not applied: **SIM-15** (the intended light falloff is undefined; no switch) and **MIS-70** (the case is not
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
### SH3A-08: Career summary lists the wrong "ships sunk" breakdown

- **Verdict:** confirmed
- **Where it shows:** Career summary page (from the Captain's log in the career hub, and the page shown when a career ends). Vanilla and GWX, single player, every career, every time the page opens.
- **Today (bugged):** The per-class list of ships sunk (battleships, destroyers, corvettes ...) is read from the wrong record. For a player with one career it is usually empty, or shows another career's (or another patrol's) totals. The other lines (renown, patrol count, dates, flotillas, crew losses) are correct.
- **With the fix:** The per-class list shows the career's real running totals up to the last patrol.
- **Side effects / risks:** Display only; nothing is saved differently. No balance or save impact.
- **Suggested switch:** [Stability] FixCareerSummaryShips=1
- **Developer notes:** PageCareerHist.cpp FillText: CH_SHIPS = m_careers[last][i], where i is the flotilla loop's final value (= m_nTransfers), so it reads career slot "patrol count - 1", record "number of flotillas". The fix is m_careers[career][last]. ResetCareerRecord does not clear the class counters (+0x20..+0x54), so an empty slot can show leftover values rather than zeros. The flot[0x200] overflow is not reachable with vanilla data (8 flotillas, about 60 bytes per line, so at most about 480 bytes). It needs 9 or more distinct flotillas (GWX or mods), and that part is category A.

<a id="sh3a-09"></a>
### SH3A-09: Career record can miss the flotilla you just joined (long careers)

- **Verdict:** milder than the entry
- **Where it shows:** Career summary "flotillas served in" and Careers.cfg NbFlot/Flotilla%d. Vanilla and GWX, single player, only from the 15th patrol on, and only right after the first patrol in a new flotilla.
- **Today (bugged):** From the 15th patrol on, if the patrol just finished was your first one in a new flotilla, that flotilla is missing from the career record's list of flotillas served in. After the next patrol the list is correct again. It stays wrong only if the career ends on that patrol.
- **With the fix:** The newly joined flotilla is always listed.
- **Side effects / risks:** Display and record only. The record is rebuilt from the patrol records after every patrol, so old saves are not harmed.
- **Suggested switch:** [Stability] FixCareerFlotillaList=1
- **Developer notes:** CareerUtils.cpp ReloadCareerState: the scan "for (j = 0; j < i; j++)" runs past m_transfers[10]. j=13 lands on m_164 (CrtFlotilla), which is set only in the last iteration, before the scan, so only the last patrol's flotilla can be dropped. The record is rebuilt from scratch every time, so the loss is temporary (corrects the entry's implied permanence). j=10..12 overlap m_name and StartDay, which cannot plausibly equal a flotilla string id. The over-10 write (n++) needs more than 10 distinct flotillas, which is impossible with vanilla data (NbFlotilla=8) and possible only with mods.

<a id="sh3a-10"></a>
### SH3A-10: Late-war career: pressing "Start patrol" quits the game to the desktop

- **Verdict:** confirmed
- **Where it shows:** Career hub, Start patrol, after a patrol that ended on the 1st to 7th of a month after the last flotilla's period (vanilla: 1-7 July 1945 or later in 1945; with mods whose flotillas end in May 1945, already 1-7 June 1945). Single player. Rare in vanilla, more likely with mods that shorten flotilla periods.
- **Today (bugged):** The war-end checks compare day and month separately, so a career dated e.g. 3 July 1945 is not treated as "war over" when the patrol ends, and Start patrol is allowed. The game then finds no flotilla for that date and closes at once with no message (the "No more flotillas available" box is practically unreachable). Progress up to the end of the last patrol is already saved, but the career cannot go on: every Start patrol quits again.
- **With the fix:** The career ends normally as "war over" (career summary, then the main menu) instead of the game closing.
- **Side effects / risks:** No balance change. The career files are marked Finished/WarOver as at any other war end, so a career that is stuck today becomes a finished one.
- **Suggested switch:** [Stability] FixLateWarQuit=1
- **Developer notes:** Exit path: PageCampaign.cpp Start (test "g_startMonth < 5 || g_startDay < 8"), then UpdateCareerDate. The current flotilla is out of range, so the else branch calls UpdateCareerAfterDays with flotList cleared, and that function calls exit(0) silently (no MessageBox there). PageFinal's WAR_OVER has the same per-field test (month >= 5 && day >= 8), so the patrol end does not catch it either. Vanilla Flotilla.cfg: latest period end is flotilla 7 (Flensburg) 1945/06, so availability is "< 19450631". AdvanceCareerDays refuses dates after 19450509, so port days cannot trigger it in vanilla. The fix should also make both war-end tests real date comparisons.

<a id="sh3a-11"></a>
### SH3A-11: Career hub calendar spins forever on 29 February

- **Verdict:** confirmed
- **Where it shows:** Career hub calendar animation, when the career date is 29 Feb 1940 or 29 Feb 1944 (a patrol ending on that day). Vanilla and GWX, single player, rare.
- **Today (bugged):** The calendar counts the days up to the career date but knows no leap years. On 29 February it keeps cycling 1 to 28 February every tenth of a second and never shows the real date while you stay on the hub.
- **With the fix:** The calendar stops on 29 February.
- **Side effects / risks:** Display only.
- **Suggested switch:** [Stability] FixCalendarLeapDay=1
- **Developer notes:** PageCareerMenu.cpp Action: days[12] = {31, 28, ...}. When m_day == 1 in the right month and year nothing advances. m_1d9cf7 is never cleared by the animation (it just stops changing once converged). The "shown date later than the career date" case needs the date to go backwards, which only the debug Notepad path or a new career can do. New and loaded careers clear the flag, so that case is practically unreachable.

<a id="sh3a-19"></a>
### SH3A-19: Patrol can start from the previous departure point when the home base is not in the flotilla's base list

- **Verdict:** milder than the entry
- **Where it shows:** Start of a career patrol. Not reachable with vanilla Flotilla.cfg (the base moves keep the current base in the flotilla's list). Mods with inconsistent flotilla/base tables only. Single player.
- **Today (bugged):** When the current home base is not one of the flotilla's bases, the base-name lookup fails, so the submarine file keeps its old departure point: the boat starts where the previous patrol started. Wrong (garbage) coordinates are stored in the career record, but they are overwritten before they are ever used.
- **With the fix:** The stored departure point is kept and written back unchanged, as in the "no base" case. The visible start position is the same in practice, and the career record keeps valid numbers.
- **Side effects / risks:** None for vanilla. Mod setups that currently "work" by accident behave the same.
- **Suggested switch:** [Stability] FixDepartureBaseLookup=1
- **Developer notes:** CareerUtils.cpp UpdateCareerRank: b == 10 reads m_bases[10] (= m_date0[0], a year such as 1939), and menu string 1939 does not exist, so FindUnitByName fails and nothing is written to [PLAYER_SUBMARINE]. CampaignUtils.cpp LoadPlayerSubmarine: b == m_nPeriods reads an unset base slot, same result. Only CCareer m_1d9e50/m_departurePointLat/m_1d9e60 get garbage. They are used only when m_base == -1, and docking at a foreign port overwrites them first. The entry's "starts at another base or 0,0" is therefore overstated.

<a id="sh3a-20"></a>
### SH3A-20: Boat equipment and guns become random when Basic.cfg has no ammo table for the boat or year

- **Verdict:** confirmed
- **Where it shows:** Career start, boat change, and patrol start. Mods only: vanilla Basic.cfg covers all 11 boat type/versions, and every boat's table starts no later than the year it becomes available. Single player.
- **Today (bugged):** With a boat type/version missing from [SUBMARINE_AMMO%d], or a career year outside the boat's year rows, the game reads past its tables. The boat can get random upgrade levels, a wrong conning tower or guns, or missing equipment, and these are saved into the career.
- **With the fix:** The previous equipment is kept when there is no matching table entry or year.
- **Side effects / risks:** No effect on vanilla or correctly built mods. With broken mod data the boat keeps its old fit instead of getting random items.
- **Suggested switch:** [Stability] FixMissingAmmoTable=1
- **Developer notes:** CampaignUtils.cpp SetCampaignDate idx == 12 / yi unchecked, and LoadPlayerSubmarine (SNK_MASK from g_subAmmoCfg[12]). Checked vanilla Year0 per entry: IIA/IID/VIIB/VIIC/IXB 1939, IXC 1940, IXC/40 1941, VIIC/41 1942, IXD2 1942, VIIC/42 1943, XXI 1943(+). Rows past NbYears but under 10 are zero-filled, so they give level 0 rather than garbage.

<a id="sh3a-21"></a>
### SH3A-21: Radar of the wrong boat type (or none) fitted when the radar's entry does not list the boat

- **Verdict:** confirmed
- **Where it shows:** Patrol start (player submarine file). Mods only: vanilla never fits a radar on a boat type the radar does not list (purchases are filtered and the year tables only give listed radars). Single player.
- **Today (bugged):** If the owned radar's [EQUIP4] entry does not list the boat's type, the game writes the radar entry's third model name (usually empty) for R01. The boat sails without a working radar model, or with another one.
- **With the fix:** No radar model is written in that case, the same rule the hydrophone already uses.
- **Side effects / risks:** None for vanilla. With such mod data the boat simply has no radar, instead of an empty or garbage name.
- **Suggested switch:** [Stability] FixRadarModelLookup=1
- **Developer notes:** CampaignUtils.cpp LoadPlayerSubmarine R01 block: no "if (i != 2)". The lookup also ignores Vers (FuMO64/391 are listed as Sub=1 Vers=3), but that cannot misfire with vanilla data.

<a id="sh3a-22"></a>
### SH3A-22: New career starts on a different date, renown or boat than the selected starting entry

- **Verdict:** confirmed
- **Where it shows:** New career, Start button. Mods only: in vanilla every flotilla's starting dates are one per consecutive year from its first, so the year offset and the matching entry coincide. Single player.
- **Today (bugged):** With a Flotilla.cfg whose starting dates skip a year, the career starts with the month, year and starting renown of another entry than the one shown. If the data are inconsistent, the boat type can also be garbage.
- **With the fix:** The career uses the same entry the menu shows (the one matching the chosen year).
- **Side effects / risks:** None for vanilla data.
- **Suggested switch:** [Stability] FixCareerStartEntry=1
- **Developer notes:** PageCareerMain.cpp Start: y = year - m_startYear (m_startYear is m_date[0]). Vanilla dates checked: flotillas 0-5 all consecutive (1939.. / 1940.. / 1942.. / 1941..). UpdateSubType's fall-off (i == m_nbDate) is unreachable as long as the year was offered, because the offer requires a starting-date match and the search covers all dates.

<a id="sh3a-25"></a>
### SH3A-25: Seamen and petty officers rarely show the "can be promoted" mark

- **Verdict:** milder than the entry
- **Where it shows:** Barracks, promotions view, after a career patrol. Vanilla and GWX, single player, every patrol.
- **Today (bugged):** A seaman ready to become a petty officer is marked only when the boat is already at (or one above) its minimum number of seamen. A petty officer ready to become an officer is practically never marked. The player can still drag a promotion onto these men (the drop applies the correct limits), and the number of promotions awarded is rarely affected, because other eligible men usually fill the count.
- **With the fix:** The marks follow the real rules: room under the maximum, and enough men left over the minimum (the petty officer minimum for PO to officer).
- **Side effects / risks:** Mostly cosmetic. In thin crews the promotion count can change by one or so.
- **Suggested switch:** [Stability] FixPromotionMarks=1
- **Developer notes:** CareerUtils.cpp MarkPromotions and PageBarracks.cpp ShowQualPage carry the same inverted tests, and both must be fixed. The actual promotion drop (Message, around 8077-8150) does not check m_d0 and uses NrMaxPO / NrMinSeamen / NrMaxOff / NrMinPO correctly. That is why the entry's "players see few PO/officer promotions" is overstated. The m_d0 flags also cap PATS.m_5f38 (StartNewPatrol), but n counts all grades, so the cap rarely binds. Vanilla limits: VIIC NrMinSeamen 20 / NrMaxSeamen 30, NrMinOff 3, NrMinPO 9.

<a id="sh3a-33"></a>
### SH3A-33: Menu mods: a progress bar in a page file ignores its "Dir" setting

- **Verdict:** confirmed
- **Where it shows:** Menu mods only. Every vanilla progress bar is in menu_1024_768.ini with Dir=false. Single player and multiplayer menus.
- **Today (bugged):** A progress bar defined in a page's own File=... ini takes its direction from the main menu ini (normally "not set"), so a mod's Dir=true is ignored.
- **With the fix:** The bar reads Dir from its own file like every other key.
- **Side effects / risks:** None for vanilla or GWX menus.
- **Suggested switch:** [Stability] FixMenuBarDir=1
- **Developer notes:** Game.cpp LoadMenus 1765. Checked: Dir= appears only in menu_1024_768.ini, always false. The uninitialised pos[4] part is category A.

<a id="sh3a-34"></a>
### SH3A-34: Late-war refit refused by the calendar still counts its days and can skip the port stay

- **Verdict:** confirmed
- **Where it shows:** Career hub in the last weeks of the war (after roughly 10 April 1945), buying an upgrade, a new boat or a transfer whose days would pass 9 May 1945. Single player, rare.
- **Today (bugged):** The game shows "The war ended!" and does not move the date, but the upgrade is still installed, the renown still paid, and the days are still counted as spent in port. If those days reach the normal port stay (28 days in vanilla), the mandatory stay is no longer added, and the next patrol can start straight away, earlier than it should.
- **With the fix:** Refused days are not counted, so the normal port stay still applies (which usually means "war over" for the next patrol).
- **Side effects / risks:** Small late-war balance change: removes a way to squeeze in one more patrol. Saves unaffected.
- **Suggested switch:** [Stability] FixRefusedPortDays=1
- **Developer notes:** CampaignUtils.cpp AdvanceCareerDays. UpdatePortDate (and PageCampaign Start) re-date the patrol to end + NbDaysInBase only while g_daysAtBase < m_1d9904 (NbDaysInBase=28). The callers (PageUboat 1335/1398/2285/2516/2730, PageTransfer 210) apply the purchase regardless, because AdvanceCareerDays returns nothing. The entry's effect is correct, but the visible consequence is this one.

<a id="sh3a-35"></a>
### SH3A-35: Docking at another base of your own flotilla counts as a foreign port

- **Verdict:** unsettled
- **Where it shows:** End of a career patrol, docking at a friendly base within 25 km that belongs to your flotilla but is not its current home base (vanilla example: the 1st or 2nd Flotilla's former German base after the 1940 move to France). Single player, occasional.
- **Today (bugged):** Only the current home base counts as home. Any other friendly base, even one on your own flotilla's list, is treated as a foreign port, and the next patrol starts from that port.
- **With the fix:** Docking at any base of your flotilla counts as returning home, and the next patrol starts from the flotilla's current home base.
- **Side effects / risks:** A gameplay change players have long accepted (starting the next patrol from where you docked). Making old bases "home" moves the boat back to the current base.
- **Suggested switch:** [Stability] FixFlotillaBaseDocking=0
- **Developer notes:** PageFinal.cpp Message 257-279: the loop variable i is unused. The intent (m_bases[i]) is likely but not certain, and even then the home branch sets m_base = m_1d9e48 (the current base), not the docked one. In the foreign-port branch m_base = -1, so UpdateCareerRank writes no new PatrolArea (baseName "NULL"). The fix would therefore also restore patrol orders after such a docking. Worth a user decision.

<a id="sh3a-39"></a>
### SH3A-39: The first two damage control men cannot be hurt in their compartment

- **Verdict:** confirmed
- **Where it shows:** In a patrol, when the compartment the damage control team works in is hit, destroyed or flooded. Vanilla and GWX, single player, any boat.
- **Today (bugged):** Hits in the damage control team's compartment never wound or kill the first two men of the team. If the compartment is destroyed or flooded, those two survive while everybody else there is lost.
- **With the fix:** All damage control men share the casualties like everyone else.
- **Side effects / risks:** Slightly more crew casualties under damage (two more men exposed). No save impact.
- **Suggested switch:** [Stability] FixDamageControlCasualties=1
- **Developer notes:** PageBarracks.cpp RecoverCrew 5505 and UpdateCompartment 6425 both start at 0x6d (109). The DC range is 107 .. 107 + quota (vanilla quota 8/10/10/12). Records 109+quota-2 .. +quota-1 lie past the range and are normally empty (skipped). The default could be 0 if the user prefers no casualty change.

<a id="sh3a-41"></a>
### SH3A-41: First watch-plan button: some swaps refused or allowed at random, hurt men put on flak guns that are not fitted

- **Verdict:** confirmed
- **Where it shows:** In a patrol, crew management, the first watch-plan button (the one that sends flak, deck and quarters crew to the stations). Vanilla and GWX, single player, every use.
- **Today (bugged):** For one of the target stations the check reads a random value, so replacing tired or hurt men there with fresh seamen is refused or allowed unpredictably. When the replacement comes from the flak crew, the check that would keep a hurt man out of a flak slot without a gun is skipped.
- **With the fix:** Replacements follow the intended rule: no hurt man goes to a flak slot whose gun is missing or unusable, and other swaps are not blocked at random.
- **Side effects / risks:** None beyond the intended behaviour. No save impact.
- **Suggested switch:** [Stability] FixWatchPlanFlakCheck=1
- **Developer notes:** PageBarracks.cpp BalanceTake 5856: cats[k] with k the target index. Button 0 sets cats[3] = 10 (line 8960), so at k == 3 every seaman source j gives GetSpecialType(j - 20) with j far past the 6-entry t[] (stack read). Only the "low" (seaman) branch is affected.

<a id="sh3a-42"></a>
### SH3A-42: Automatic crew moves skip some aft slots and do not enforce "no wounded in damage control"

- **Verdict:** confirmed
- **Where it shows:** In a patrol, watch-plan buttons and automatic rebalancing. Vanilla and GWX, single player.
- **Today (bugged):** The check meant to keep wounded men out of the damage control team looks at the wrong slot. A hurt man is silently not moved when the replacement or free bunk is among the last five aft-quarters bunks or the first aft torpedo room slots, yet the game counts the move as done. Real damage control slots are checked against random data.
- **With the fix:** Wounded men are kept out of damage control only, and moves to the aft slots work.
- **Side effects / risks:** None beyond the intended behaviour.
- **Suggested switch:** [Stability] FixSwapCrewCategory=1
- **Developer notes:** PageBarracks.cpp SwapCrew 1942 passes a record index to GetCategoryUsed (which wants record - 13). Records 94..105 report category 11 (refused for kind != 0). Records 106 and up return -1 without writing cat, so the local is uninitialised. All three SwapCrew callers are automatic (5760, 5858, 5866), so manual drag and drop is unaffected. In BalanceTake's !low branch, counts[] is updated even when the swap was refused.

<a id="sh3a-43"></a>
### SH3A-43: Dismissing a crewman can make him vanish and put a stale entry at the top of the recruit list

- **Verdict:** confirmed
- **Where it shows:** Barracks in port, sending a seaman or petty officer back to the pool when the pool list is empty or every man in it outranks him (common for a green seaman). Vanilla and GWX, single player.
- **Today (bugged):** The dismissed man does not appear in the pool. Instead a copy of an unrelated pool slot appears at the top of the list (an old record, possibly a duplicate of a petty officer, or a blank one), and it can be hired. With a full petty officer list, dismissing a seaman overwrites the 30th petty officer.
- **With the fix:** The dismissed man is added at the bottom of the list, and nothing else changes.
- **Side effects / risks:** Removes a way to get odd or duplicated recruits. The pool is saved with the career, so a stale entry already there stays until hired.
- **Suggested switch:** [Stability] FixDismissToPool=1
- **Developer notes:** PageBarracks.cpp MoveToCareer: with pos = -1 the shift loop copies e[31] (officer slot 31) or e[61] (list A slot 29) into the first list slot and stores the man at e[31] / e[61]. FindCareerCrew returns -1 whenever no entry has a lower grade, or the same grade with m_3c <= his. That is more frequent than the entry's "H" suggests.

<a id="sh3a-44"></a>
### SH3A-44: Returning an officer to a full pool loses him

- **Verdict:** confirmed
- **Where it shows:** Barracks in port, dragging an officer back to the pool when the pool already holds 32 officer candidates. Vanilla and GWX, single player, rare.
- **Today (bugged):** The "too many officers" message appears, but the officer has already left his post and is not in the pool. The officer count still includes him, so hiring officers can be wrongly refused.
- **With the fix:** The message appears and the officer stays at his post.
- **Side effects / risks:** None.
- **Suggested switch:** [Stability] FixReturnOfficerFull=1
- **Developer notes:** PageBarracks.cpp ReturnOfficer: id = -1 and m_1d38[..]->m_state = 1 run before "++m_134c > 32". g_5fcdfc is not decremented on that path.

<a id="sh3a-48"></a>
### SH3A-48: Barracks display glitches (portraits, course marks, equipment pictures, missing message)

- **Verdict:** confirmed
- **Where it shows:** Barracks / crew management screens. Vanilla and GWX, single player. Portraits need face numbers of 32 or more, the gun picture needs a boat with deck gun and both flak mounts empty, and the equipment pictures need a boat without that equipment.
- **Today (bugged):** Some officer portraits are wrong or blank. An officer who already has a course can be marked as lacking it (only his last qualification is compared). The damage screen can show hydrophone, sonar, radar, radar-warning or decoy pictures on boats without them. A wrong gun picture appears when the deck gun and both flak mounts are absent. The "officer already set!" message is never shown.
- **With the fix:** Portraits, course marks and equipment pictures match the crew and the boat, and the message appears when an officer is dropped on an occupied post.
- **Side effects / risks:** Display only.
- **Suggested switch:** [Stability] FixBarracksDisplay=1
- **Developer notes:** Re-checked ShowCourseIcons 2565-2575 (the frame is overwritten per qualification, so the last one wins), BuildQualPage 880-902 (m_state = 1 after the NameIdx loop, regardless of a match), 767-775 (m_guns[4 + extra] up to [7] of m_guns[6]), and FillOfficer 5710 ("cat < 2 && cat > 4", string 104 "Officer already set!"). The portrait frame ranges were not re-verified here (taken from the entry). The equipment control without a match keeps its previous or unset material, so "shows the picture" may be "shows a stale or blank picture".

<a id="sh3a-52"></a>
### SH3A-52: At high time compression, moving wounded men to the bunks depends on random data

- **Verdict:** confirmed
- **Where it shows:** In a patrol, at time compression above the watch threshold. Vanilla and GWX, single player, continuously while compressed.
- **Today (bugged):** The automatic transfer of wounded men from their stations to the quarters (where they heal) uses a table of random values for the bunk occupancy. Depending on the stack, wounded men are moved, or more often left at their stations.
- **With the fix:** Wounded men are sent to free bunks whenever there is room, as the other automatic crew functions do.
- **Side effects / risks:** Stations lose wounded men during long compression (they heal in the bunks instead), which can lower a station's manning until the player re-arranges. This is the designed behaviour.
- **Suggested switch:** [Stability] FixWoundedToBunks=1
- **Developer notes:** PageBarracks.cpp UpdateWatch 10140-10145: counts[12] is never filled. MoveCrew tests "counts[cat] < g_CrewLimits[..]" and increments garbage. No memory overrun (FindEmpty2). What players see today cannot be pinned down without running the game.

<a id="sh3a-53"></a>
### SH3A-53: Dragging an officer checks the wrong compartment for "compartment destroyed"

- **Verdict:** confirmed
- **Where it shows:** In a patrol, crew management, dragging an officer to another post while some compartment is destroyed or flooded. Vanilla and GWX, single player, rare (needs heavy damage).
- **Today (bugged):** For most posts the game checks the wrong compartment. An officer can be moved into a destroyed compartment, or refused ("Compartment destroyed!") for an intact one.
- **With the fix:** The check uses the compartment of the target post.
- **Side effects / risks:** None.
- **Suggested switch:** [Stability] FixOfficerDropCompartment=1
- **Developer notes:** PageBarracks.cpp Message 8239-8255: m_38[dst] and GetOfficerSlot(dst) use a post index (0..12) as a category. Post to category map {0,1,2,2,2,3,4,5,6,7,8,11,11}, so posts 0..2 are right by accident. m_38[12] reads m_68[0].

<a id="sh3a-54"></a>
### SH3A-54: Medal hit-point bonuses do nothing

- **Verdict:** confirmed
- **Where it shows:** Barracks, awarding the medals that give extra hit points (vanilla Basic.cfg HpStep=5, HpStep1stClass=10). Vanilla and GWX, single player, every award.
- **Today (bugged):** The extra hit points are lost before the boat sails: the crew state is reset to the grade's normal hit points when the barracks reset runs at patrol start (and when the page opens in port), and in the bunks it is clamped back every watch. The medal's toughness bonus never reaches a patrol. With a mod that uses non-whole hit point values, wounded men can never heal.
- **With the fix:** Decorated men keep their extra hit points (they take more hits before being wounded), and wounded men recover once they reach their full value.
- **Side effects / risks:** Balance change: decorated crew become noticeably tougher (+5 / +10 on 10-15 base hit points). Saves unaffected (hit points are not carried across port resets anyway).
- **Suggested switch:** [Stability] FixMedalHitPoints=0
- **Developer notes:** Bonus added in Message 7999 (k == 1, +0x1d9934) and 8026 (k == 4, +0x1d9930). It is wiped by ResetCrewState 9574 (called from PageCampaign Start patrol, line 244) and clamped by TickCategory 6833-6843. The heal test "m_a0 == g_56f244[grade]" only matters for non-integer Hp (mods) or a non-integer bonus. A fix must add the bonus to the clamp target and to the reset, which needs the bonus stored per man (or recomputed from his medals list[]).

<a id="sh3a-55"></a>
### SH3A-55: Hiring crew is free once renown is zero or negative

- **Verdict:** confirmed
- **Where it shows:** Barracks in port, hiring from the pool. Vanilla and GWX, single player.
- **Today (bugged):** The "not enough renown" check is skipped when renown is 0 or below, but the cost is still deducted. After spending exactly down to 0 (or starting at 0), every further hire is free and renown goes ever more negative. This can be used to fill the boat with veterans.
- **With the fix:** Hiring is refused whenever renown is below the recruit's cost.
- **Side effects / risks:** Closes an exploit some players may use. Careers already in negative renown cannot hire until they earn renown back.
- **Suggested switch:** [Stability] FixFreeHiring=1
- **Developer notes:** PageBarracks.cpp HireFromPoolAsk 6687, HireCrewAsk 6758/6768, seaman drop 8349: "g_5f5fac > 0 && g_5f5fac < cost" (g_5f5fac = g_PlayerRenown). HireFromPool 5414 always subtracts. Equipment purchases (PageUboat) use a plain "renown < cost" test, so negative renown blocks upgrades.

<a id="sh3a-56"></a>
### SH3A-56: A petty officer promoted to officer keeps his old station tag

- **Verdict:** milder than the entry
- **Where it shows:** Barracks in port, promoting a petty officer to officer. Vanilla and GWX, single player.
- **Today (bugged):** The new officer keeps the station tag of his old compartment instead of his new post. Nothing visible happens in the menus. If he is later killed in action, his 3D figure may not be removed from (or a wrong figure removed from) the command room or bridge. The wrong tag is saved in the crew file.
- **With the fix:** The new officer gets his post's tag, as when hiring or moving an officer.
- **Side effects / risks:** None.
- **Suggested switch:** [Stability] FixPromotedOfficerPost=1
- **Developer notes:** PageBarracks.cpp 8092-8101: "*d = *r; r->id = -1;" without d->id = MapRankIndex(s). The only officer consumer of id found is RefreshCrew's detach (3449-3460), which also requires i to match g_TypesCH/RA/UZO12. The "vacated category's skill not recomputed" part is covered by the UpdateSkill call at the end of the branch (only the target is updated), which is minor.

<a id="sh3a-57"></a>
### SH3A-57: Men stay highlighted for a medal they already hold

- **Verdict:** confirmed
- **Where it shows:** Barracks in port, medals view, after awarding a medal. Vanilla and GWX, single player.
- **Today (bugged):** After awarding a medal, the man is still highlighted as eligible for it, and dropping the same medal on him again is refused. For the fourth medal an unrelated flag is cleared instead.
- **With the fix:** The highlight for that medal goes away when it is awarded (the next medal of the series still lights up as before).
- **Side effects / risks:** Display only.
- **Suggested switch:** [Stability] FixMedalHighlight=1
- **Developer notes:** PageBarracks.cpp 8002-8007. Setting quals[k+1] for k < 3 looks intended (it opens the next graded medal, matching CountNewSkill's chain rule), so the fix should only add the clear of quals[k] (k <= 3) and drop the quals[k + 2] clear for k == 3.

<a id="sh3a-59"></a>
### SH3A-59: Repairing the second of two identical units briefly reports it as the first unit

- **Verdict:** milder than the entry
- **Where it shows:** In a patrol, damage control repairing the second of a pair of identical items (the two units that share one equipment id). Vanilla and GWX, single player, during repairs.
- **Today (bugged):** On each repair step of the second unit, the first unit's published damage takes the second unit's value until the next frame. When the second unit is repaired, the log names the first unit.
- **With the fix:** Each unit's repair updates only its own value, and the log names the right unit.
- **Side effects / risks:** None.
- **Suggested switch:** [Stability] FixDuplicateItemRepair=1
- **Developer notes:** PageBarracks.cpp UpdateCrew 9878-9888 and TrainItem 6309-6317: TryTrainItem gets c->m_type->m_id, not the remapped k (0x12 / 0x14). UpdateCrew rewrites g_5fd860[first] from the first unit's own pass every frame, so the wrong value lasts at most one frame per repair tick. The log text is the main visible part.

<a id="gb-12"></a>
### GB-12: Multiplayer clients see an empty "Mission:" line for a host's generated mission

- **Verdict:** confirmed
- **Where it shows:** Multiplayer session room, session settings text, on clients (not the host). Vanilla and GWX. Every session with a generated mission, or after the client has hosted a generated session himself in the same run.
- **Today (bugged):** A client shows an empty mission line when the host plays a generated mission. If the client earlier hosted a generated session, it shows "Generated" even when the host plays a mission from the list.
- **With the fix:** Clients show the mission file name, or "Generated" when the host sends no file name.
- **Side effects / risks:** Display only. Use the local fix (an empty file name means generated). Adding the session type to the network message would break compatibility with unpatched players.
- **Suggested switch:** [Stability] FixNetMissionLine=1
- **Developer notes:** PageNetSession.cpp UpdateInfo 404-409 and Game.cpp CNetSettings::Serialize (m_40[0..4] and m_45 only, not m_3c). m_3c is set only on the host's session settings page (reset to 0 there, list binder s_sessionType). The generated path clears m_45 (PageNetMissionSettings 171). Strings 3061 "Normal" and 3062 "Generated".

## Menus, torpedo room and other screens

<a id="sh3b-03"></a>
### SH3B-03: Replays saved during a career cannot be played

- **Verdict:** confirmed
- **Where it shows:** in-mission "save replay" during a career patrol, then Main menu > Replays; vanilla and GWX (GWX hides the replay page, so effectively vanilla only); single player; every career replay.
- **Today (bugged):** the replay is listed on the Replays page, but pressing Play does nothing. The replay is stored without the mission copy that the Replays page needs, and its start-date file is written into the patrol's save folder, where the Replays page never looks.
- **With the fix:** the start-date file is stored next to the replay and the Replays page recognises it as a career replay, so Play starts it.
- **Side effects / risks:** playback of career replays has never worked in the released game, so whether a career replay then plays back correctly (start date, boat, career state) is untested. Replays saved before the fix stay unplayable (their date file is in the patrol folder). No save-game impact.
- **Suggested switch:** [Stability] CareerReplayPlayback=0
- **Developer notes:** PageSaveInGame.cpp:421-431 (career arm calls SaveReplay(false): command 0x130 writes .rep/.psc/.nop into <data>/Replays, no .msf; the .dte goes to m_saveDir = <player>/<patrol>). PageReplay LoadList: data/Replays entries are type 0 (need <name>.msf); type 1 (.dte) is only searched in GetPlayerPath() and in subfolders matching "*.rep". Type 0 Play: IMissionWriter::Write(<name>.msf, mission.mis) is the multiplayer DLL's file copy (CReplayConverter::ConvertFile, Replay.cpp:866), which returns 1 for a missing source, so Play just breaks (and leaves the master in replay mode, SH3B-04). This settles the entry's open question: Play does nothing.

<a id="sh3b-10"></a>
### SH3B-10: Delete warning always says "all later saves will be deleted"

- **Verdict:** milder than the entry
- **Where it shows:** Load career page > Delete; vanilla and GWX; single player; every delete except a career with only one list line.
- **Today (bugged):** the stronger warning "Deleting this game save will delete all saves related with it, after this entry" is shown for almost every delete, including the last save or patrol in the list, where nothing after it is removed. The plain "Delete game save?" question practically never appears. The player is never under-warned.
- **With the fix:** the plain question is shown when the selected line is the last one; the strong warning remains for all other lines.
- **Side effects / risks:** text only.
- **Suggested switch:** [Stability] DeleteWarningText=1
- **Developer notes:** PageLoadCareer.cpp:459 compares e->m_patrol with m_list->m_numItems - 1. With Patrols_0.cfg present (every started career) the list has at least two lines per patrol plus the save lines, so m_patrol < numItems - 1 is true for every line but the single-line case. Strings 1778 (0x6f2) and 1959 (0x7a7) in en_menu.txt. The entry's "player is not warned" is the reverse of what happens. The delete code removes every list line after the selected one, so "is there a line after m_sel" is the right test.

<a id="sh3b-27"></a>
### SH3B-27: Conning-tower tab highlights the wrong tower at career start

- **Verdict:** confirmed
- **Where it shows:** U-boat page > conning tower tab, before the first patrol (until a tower is bought or the boat class is changed); vanilla and GWX; career.
- **Today (bugged):** the highlighted line is often not the tower the boat really has. Stock examples: VIIC starting 1944-45 highlights tower 6 while tower 7 is fitted; IXB 1944-45 highlights 9 instead of 10; IXC/40 1942-43 highlights 11 instead of 10; VIIC/41, VIIC/42, IXD2/42 and XXI starts highlight nothing (or a line picked from unrelated memory).
- **With the fix:** the fitted tower is highlighted.
- **Side effects / risks:** display only; the fitted tower and its guns are not affected.
- **Suggested switch:** [Stability] TowerListHighlight=1
- **Developer notes:** PageUboat.cpp:574 compares g_subAmmoCfg[cfg].m_guns[towerYear - 1939][0] with each tower. It uses each tower's own introduction year, not the career year, so the entry's fix idea (base m_year[0] instead of 1939) is wrong: simulated with stock and GWX Basic.cfg, it still misses VIIC 1944-45 and IXB 1944-45 and adds negative row indexes (VIIC/41 tower 5, IXC/40 tower 9). Correct fix: highlight GIU()->m_boatType, which SetCampaignDate/UpdateBoatType already set to the year's default (CampaignUtils.cpp:596). Script: scratchpad audit/beh2/tower.py.

<a id="sh3b-28"></a>
### SH3B-28: Reloading a career before the first patrol gives a non-default tower the wrong guns

- **Verdict:** confirmed
- **Where it shows:** U-boat page and the boat at sea, before the first patrol of a career, when the fitted tower is not the start year's default (a tower bought before the first patrol, then the career is loaded again); vanilla and GWX; career.
- **Today (bugged):** when the career is set up again, the gun mounts and their guns come from an unrelated tower definition (picked by the boat type number instead of the tower). For example, a VIIC with tower 8 (no deck gun) gets the VIIB tower's deck gun and a single 20 mm, and loses its 37 mm and twin 20 mm mounts. A Type IX can get the VII's deck gun.
- **With the fix:** the guns and mounts of the fitted tower are used, as when the tower was bought.
- **Side effects / risks:** none known; it only applies before the first patrol.
- **Suggested switch:** [Stability] TowerDefaultGuns=1
- **Developer notes:** ResetGuns PageUboat.cpp:2026-2029 and SetupBoat 2376-2385 index m_boatDefs[cfg] (cfg = g_subAmmoCfg index 0..10) instead of [GIU()->m_boatType] (BuyBoat 2524). The branch runs only when m_boatType != the year's default and m_curPatrol == 0. A new career gets the default tower from SetCampaignDate, so the trigger is InitBoat on load-career/continue of a career that has not sailed yet (PageCareerNew.cpp:105-121, PageLoadCareer.cpp:648-715) after a tower purchase.

<a id="sh3b-29"></a>
### SH3B-29: Buying a flak gun for the paired mount can push renown below zero

- **Verdict:** confirmed
- **Where it shows:** U-boat page > guns tab, buying a flak gun for the first flak mount when the tower has a second flak mount; vanilla and GWX; career.
- **Today (bugged):** the gun goes on both flak mounts and is paid twice, but the game only checked that the player could pay once. With too little renown the purchase still goes through and the renown goes negative.
- **With the fix:** the purchase is refused ("not enough renown") unless the player can pay for both guns.
- **Side effects / risks:** the double charge itself (two guns, two prices) looks intended and stays. Negative renown from earlier purchases stays in existing saves.
- **Suggested switch:** [Stability] FlakPairRenownCheck=1
- **Developer notes:** PageUboat.cpp:1328-1343 InstallGun: one test against cost, then two deductions when slot == 2 and m_equip[3] >= -1. An explicit purchase for slot 3 (A02) installs and charges once. Docs: uboat-upgrades-equipment.md tab 2.

<a id="sh3b-30"></a>
### SH3B-30: Emblem is changed even when the purchase is refused

- **Verdict:** confirmed
- **Where it shows:** U-boat page > coatings/emblem tab; vanilla and GWX; career.
- **Today (bugged):** after confirming an emblem purchase without enough renown, the game says "not enough renown", but the new emblem is already set. It shows on the page, on the boat at sea, and is saved with the career. No renown is taken.
- **With the fix:** the renown test comes first; a refused purchase leaves the old emblem.
- **Side effects / risks:** closes a free-emblem exploit; no save impact (already-changed emblems stay).
- **Suggested switch:** [Stability] EmblemRenownCheck=1
- **Developer notes:** InstallEquip PageUboat.cpp:1378-1388: sprintf into GIU()->m_e0[0] and ShowEmblem before the renown test. m_e0[0] is written to PLAYER_SUBMARINE E01 (CampaignUtils.cpp:375) and into the career record (CareerUtils.cpp:1137). m_1d9eb8[2] (the list's "installed" mark) is not updated, so the list still marks the old emblem.

<a id="sh3b-32"></a>
### SH3B-32: Snorkel fitting takes the wrong refit time

- **Verdict:** milder than the entry
- **Where it shows:** U-boat page > equipment tab, buying the snorkel; vanilla and GWX; career.
- **Today (bugged):** the snorkel itself is installed correctly with stock and GWX data (the "third item" guess finds it in both). The refit time, however, is read from a nonexistent eighth equipment group, so it does not use the 3 days the engine group defines (probably 0 days, i.e. instant).
- **With the fix:** the snorkel takes the engine group's refit time (3 days in stock and GWX).
- **Side effects / risks:** the snorkel refit becomes a few days slower than players are used to. The item search only matters for mods with more engine items.
- **Suggested switch:** [Stability] SnorkelRefitTime=1
- **Developer notes:** EQUIP0 order is GW, MAN, Snorkel (stock: VII/IX get all three, XXI only the snorkel, so index 2 or the index-0 fallback); GWX: VII [GW, SNK], IX/XXI [MAN, SNK], so the index-1 fallback hits. BuyEquip PageUboat.cpp:2285 uses m_equipCfg[7].m_daysSpent, but m_equipCfg has 7 entries (GameShared.h:447; gameinfo.cpp:4429 loads cnt < 7), so it reads past the table (+0x21a9ec): value unknown, probably 0. The price comes correctly from group 0.

<a id="sh3b-33"></a>
### SH3B-33: Boat-class info box shows VIIC data for VIIC/41 and VIIC/42

- **Verdict:** confirmed
- **Where it shows:** U-boat page > boat class tab, clicking VIIC/41 or VIIC/42; vanilla and GWX (late-war careers); career.
- **Today (bugged):** the info box shows the VIIC's name, specification text and price for VIIC/41 and VIIC/42. Buying uses the right class and price.
- **With the fix:** the info box shows the real VIIC/41 and VIIC/42 name, specifications (759 t / 999 t) and price.
- **Side effects / risks:** display only.
- **Suggested switch:** [Stability] BoatInfoVariant=1
- **Developer notes:** PageUboat.cpp:3165-3174 compares the first four characters ("VIIC") with "C/41"/"C/42"; SwitchCampaign compares at +3. The IX branch is right (+2). Strings 853/854/855 differ. Class names Name0..3 "VIIB, VIIC, VIIC/41, VIIC/42" in both Basic.cfg files.

<a id="sh3b-37"></a>
### SH3B-37: Torpedo page "extra reserves" caption disappears after viewing a Type II

- **Verdict:** milder than the entry
- **Where it shows:** torpedo loadout page (port and sea), after a Type II (or XXI) boat has been shown once in the same game session, e.g. a career that moves from a Type II to a VII; vanilla and GWX.
- **Today (bugged):** the "extra reserves" caption above the two extra fore reserve slots stays hidden on later VII/IX boats until the game is restarted. The slots themselves are shown normally.
- **With the fix:** the caption reappears on boats with extra reserves.
- **Side effects / risks:** display only.
- **Suggested switch:** [Stability] ExtraReservesCaption=1
- **Developer notes:** m_210[5] = item 0x40040020 "extra reserves" (static text, string 621, menu_1024_768.ini). The stray m_210[6] write hides m_228[0] (aft external slot frame 0), but the aft-external loop right after sets it visible again on every stock boat with extras (VII 1, IX 1-4 aft externals), so the entry's "slot frame 0 hidden" does not show.

<a id="ga-01"></a>
### GA-01: "Engage" with "Set as default action" never engages

- **Verdict:** confirmed
- **Where it shows:** the crew's "WARSHIP/MERCHANT/SUBMARINE/AIRCRAFT SPOTTED!" prompt at sea when "Set as default action" is ticked with "Engage target!"; vanilla and GWX; single player and multiplayer; every later contact of that type.
- **Today (bugged):** from then on the prompt no longer appears for that contact type (the default is taken), but the default "engage" does nothing: the deck or flak crew is not ordered to man the gun and fire. Choosing "Engage target!" by hand each time works, and so do the "Dive" and "Maintain orders" defaults.
- **With the fix:** the default engage order is given for the new contact, as when it is chosen by hand: the matching gun crew mans the gun, fires at will and aims at that contact.
- **Side effects / risks:** players who ticked the default long ago (it is stored in the gameplay settings) will suddenly see their gun crews engage every contact of that type, including warships and aircraft, which can give the boat away. It does what the option says.
- **Suggested switch:** [Stability] AutoEngageDefault=1
- **Developer notes:** OpenCrewMenu PageLayout.cpp:1192-1194 calls OnCrewEvent(m_nAutoTargeting[cat]) before m_5c8 = unit; OnCrewEvent(2) sends 0x20111 (CMD_WA_Engage_target) with m_5c8 == 0 (cleared by CloseCrewMenu), and SubCmd::ManGun(NULL) returns at once. Button texts: 2670 "Engage target!", 2671 "Maintain current orders!", 2672 "Dive to periscope depth!", 2678 "Set as default action".

<a id="ga-02"></a>
### GA-02: Port torpedo loadout: some drag-and-drop swaps start the patrol with different torpedoes than shown

- **Verdict:** worse than the entry
- **Where it shows:** U-boat page > torpedo tab in port, Type VII and IX (boats with external containers); vanilla and GWX; career only (not at sea, not single missions).
- **Today (bugged):** the screen always shows the swap correctly, but in some cases the game records it into the wrong slot. The patrol then starts with a loadout that differs from the screen: a fore-room torpedo changes type, one type is duplicated and another lost. This happens when you: - drag a fore external container torpedo onto a fore external container, including dropping it back on its own place; - drag a fore external container torpedo onto an aft external container; - drag an aft external container torpedo onto an aft external container (again including its own place), onto a fore external container, or onto a fore-room slot or fore tube; - drag an aft-room reserve or an aft tube torpedo onto a fore external container. In each case a fore-room slot (counted from the first one) silently takes the moved type, and the container keeps its old type for the patrol.
- **With the fix:** every swap is recorded where it is shown; the patrol starts with exactly the loadout on screen.
- **Side effects / risks:** none for balance; the loadout simply matches the screen. No save-format change.
- **Suggested switch:** [Stability] PortTorpedoSwapRecord=1
- **Developer notes:** checked every listed branch against sh3.exe 0x40e610 with capstone (m_28 = esi+0x130, so m_28[x+12] is +0x160, [x+4] +0x140, [x+35] +0x1bc; m_2c4 +0x2c4, m_2c4[h+4] +0x2d4): - :1258 (rack k 4..11 -> m_2c4[h+4], HomeHitTubeAft(0, m_d0)): 0x40f97f / 0x40fa71, stores m_28[h+12]. Confirmed. - :1286 (k 4..11 -> m_2c4[h], HomeHitTube(0, m_dc)): 0x40fa5d / 0x40fa71. Confirmed. - :1317-1318 (k 0..3 -> m_2c4[h]): 0x40fccd [k+12], then 0x40fa64 -> 0x40fa71 [h+12]. Confirmed. - :1331-1332 (k 0..3 -> m_2c4[h+4]): 0x40fd66 [k+12], 0x40fa71 [h+12]. Confirmed. - :1346 (k 0..3 -> m_2f4[h]): 0x40fdf5 [h+12] (right), 0x40fe09 [k+12] (wrong). Confirmed. - :1497-1504 (fore tube -> m_2c4[h+4], second HomeHitTubeAft): present at 0x40f57a / 0x40f5fd, but it repeats the earlier identical test HomeHitTubeAft(0, m_d0) (0x40f519, which stores [h+4] correctly at 0x40f2e4), so it is DEAD code: never reached. - :1602 (aft reserve k 2..3 -> m_2c4[h+4], HomeHitTubeAft(0, m_d0)): 0x40ec30 -> 0x40efb3 -> 0x40ece4 / 0x40ecea [h+12]. Confirmed. - :1693 (aft tube k 0..1 -> m_2c4[h+4], HomeHitTubeAft(0, 0x11)): 0x40ef8e -> 0x40ece4 / 0x40ecea [h+12]. Confirmed. Why "worse": the chain for a fore external (k 4..11) tests HomeHitTubeAft(0, m_d0), whose range covers the fore external homes (h + 4 = 4..9), so a drop on the container's own home is a "swap with itself" that writes the container's type into fore-room slot k - 4 (VII: slot 0). The same holds for an aft external dropped on its own home (HomeHitTube(0, m_dc) -> m_28[k+12]). Not verified whether a plain click without mouse movement already sends the drag-start message 0xaaaa001e. InitRoom reads m_28 at patrol start (UpdateRoom returns early while boat and year are unchanged). Type II and XXI have no external containers and are not affected.

<a id="ga-03"></a>
### GA-03: At sea, dragging an aft reserve into a Type IX aft tube can load the other reserve

- **Verdict:** confirmed
- **Where it shows:** torpedo page at sea, manual reloading of the aft tubes on a Type IX (2 aft tubes, 2 aft reserves); vanilla and GWX; single player and multiplayer. Type VII (1 + 1) is not affected; II and XXI have no aft tubes.
- **Today (bugged):** the game loads the reserve numbered like the target tube, not the reserve you dragged. Dragging the second reserve into tube 1 works by coincidence. Dragging it into tube 0 loads the first reserve instead. If that one is empty, nothing happens. With two different torpedo types in the aft room, the wrong type goes into the tube.
- **With the fix:** the dragged reserve goes into the tube it was dropped on.
- **Side effects / risks:** none.
- **Suggested switch:** [Stability] AftReloadDragSlot=1
- **Developer notes:** checked in sh3.exe 0x40eb38-0x40eb9c: HitReserveAt(x, y, 0, m_d4), then LoadTube(m_e4 + h, h) (vf 0x78). wpn_SubTorpedoSys::vf30 (SubTorpedoSys.cpp:603) takes the second argument as the bank slot; the fore case passes m_6f8 (the dragged slot). The m_d4 vs m_e0 bound is equal on every stock and GWX boat (VII 1/1, IX 2/2), so it only matters for mods.

<a id="ga-04"></a>
### GA-04: Damaged torpedo room: tube pictures not switched on VII/IX

- **Verdict:** confirmed
- **Where it shows:** torpedo page at sea, when a torpedo room is more than 60% damaged; Type VII and IX; vanilla and GWX; rare.
- **Today (bugged):** on VII and IX the fore tube pictures are not changed to the "damaged" placeholder at all. The aft tube pictures switch to a placeholder whose variant is chosen from an unused fore-room slot instead of the tube's own torpedo. It works only on the Type XXI.
- **With the fix:** fore and aft tubes show the placeholder chosen from their own torpedo, on every boat.
- **Side effects / risks:** not display only (second audit, A2-B-04): the page uses the icon frame as the tube state (13 = empty), so while the fore room is more than 60% damaged an empty fore tube of a VII / IX shows the placeholder, a reserve cannot be dragged into it and its icon can be dragged out (an unload of an empty tube). The original behaves like that for the aft tubes and the XXI. The simulation itself is less strict: SH3Sim accepts a load order in a damaged room (SubTorpedoSys.cpp vf30 has no damage test) and pauses its progress while the damage is above 0.6 (Reload), so in the original a VII / IX fore tube reload queued during the damage completes after repairs; with the fix it is refused and must be given again. Open question (the user, 2026-11-27: off for now): the page's reload block on every boat, or display only (keep frame 13 for empty tubes, the simulation's rule).
- **Switch:** [Stability] DamagedRoomTubeIcons, default 0 (the user, 2026-11-27, until that is decided)
- **Developer notes:** checked sh3.exe 0x40e2ac-0x40e348: the fore loop is ecx = 0x11 .. [esi+0x1d0] (m_c4[1] = ForeResIntern + Extra + ForeTubes = 10 on VII/IX, 23 on XXI); the aft loop reads [esi + (m_c4[1] + i)*4 + 0x160] = m_28[m_c4[1] + i + 12]. Condition: the room's +0x50 flag and *m_groups[n].m_14 > 0.6; m_14 is the bank's "room damage" pointer (SubTorpedoSys.cpp:270-276).

<a id="ui-34"></a>
### UI-34: Long ship names garbled on the periscope

- **Verdict:** confirmed
- **Where it shows:** periscope / UZO target name; mods only (ship classes whose display name is 32 characters or longer); single player and multiplayer.
- **Today (bugged):** with stock and GWX names nothing happens (the longest is 25 characters). A mod name of 32+ characters shows as its first 32 characters followed by the range text, or spills into the range field.
- **With the fix:** long names are cut at 31 characters.
- **Side effects / risks:** none.
- **Suggested switch:** [Stability] PeriscopeNameLength=1
- **Developer notes:** checked all DisplayName= values in the stock and GWX Roster: maximum 25, none >= 32. UpdateDisplay PeriscopeView.cpp:600; which neighbour slots get rewritten depends on m_1c4 (edit mode).

<a id="ui-39"></a>
### UI-39: Single-mission boat list preselects the wrong VIIC/IXC variant; double spaces in boat names

- **Verdict:** worse than the entry
- **Where it shows:** Single Missions page boat list (vanilla and GWX; the preselection decides the boat you sail if you do not change it). The multiplayer session list has no preselection, only the double spaces.
- **Today (bugged):** a mission written for a Type VIIC preselects the VIIC/41 (1942) or VIIC/42 (1943 on) entry, and an IXC mission preselects IXC/40 from its first year on. Pressing Start without looking plays the mission in that variant. From the second year on, entries for IIA, IID, IXB, IXC, IXC/40 and XXI read with a double space ("IIA  (1940)").
- **With the fix:** the boat named in the mission is preselected, and all names have single spaces.
- **Side effects / risks:** changes which boat a stock VIIC/IXC single mission starts with by default (back to what the mission names). GWX's own SSTypeVIIC/41 class already matches correctly.
- **Suggested switch:** [Stability] MissionBoatPreselect=1
- **Developer notes:** MapTools.cpp:142-182 CSubTypeList::Fill: strncmp(unit class, "SSType<name>", strlen(unit class)) with last-match-wins. Stock player boat classes: SSTypeIIA/IID/IXB/IXC/IXD2/VIIB/VIIC/XXI (no separate /41, /42, /40); GWX adds SSTypeVIIC/41. PageNetSession.cpp:617 calls Fill(list, 0), so the unit is NULL and there is no MP preselection. PageSingleMission.cpp:145/185-190 takes the boat from the selected entry. A plain strcmpi fix also needs the name cut fixed: after the cut, 3-letter names keep a trailing space ("SSTypeIIA ").

## AI, weapons and missions

<a id="sim-07"></a>
### SIM-07: Escorts ignore an already burning star shell when deciding to fire another

- **Verdict:** confirmed (radius corrected: about 1 km, not 100 m)
- **Where it shows:** Night surface encounters with escorts or warships that carry star shells (convoy attacks, being hunted on the surface at night). Vanilla and GWX, single player and multiplayer. Each time an AI ship decides to light up a contact or a suspected position.
- **Today (bugged):** An AI ship is supposed to hold back a new star shell while a flare is already burning within about 1 km of the point it wants to light. The check compares the wrong coordinates (the aim point's east-west position against the flare's north-south position), so it almost never blocks a shell. Escorts therefore fire star shells next to ones that are still burning. Very rarely the reverse happens: a shell is held back because of a flare that is nowhere near.
- **With the fix:** While a flare already burns near the aim point, the escort does not fire another one there. There are fewer redundant star shells and slightly less light over the U-boat at night.
- **Side effects / risks:** Small balance change in the player's favour for night surface attacks (fewer illumination rounds). No save impact. GWX/mods that add star shells to more ships make the difference larger.
- **Suggested switch:** [Stability] FixStarShellFlareCheck=0
- **Developer notes:** AIFight.cpp:876-877 cmdr_AIFight::Engage. sObject::world.t is at +0x90/+0x94/+0x98 (Transform3D world at +0x6C, t at +0x24), so +0x98 is the light's world z and the *x* operand is the wrong one (the entry assumed z was wrong; it is the other way round, and the fix is `l[0] - t->world.t[0]`, i.e. +0x90 for x). Class 0xF is the point light (Kernel Lights.cpp: 0xF = D3DLIGHT_POINT). l = pos * 0.1 (metres to 10 m scene units), so x*x + z*z < 10000 is a radius of 100 scene units = about 1000 m, not 100 m. Callers: AIShip.cpp:555 (contact at night, light < 0.21), 1179 (random illumination near a group's contact, about every 600 s), 1539 (order type 2), SimRefs.cpp:48 (script).

<a id="sim-08"></a>
### SIM-08: The ASW "one escort waits and listens while the others attack" tactic never happens

- **Verdict:** confirmed
- **Where it shows:** Escort groups hunting a submerged U-boat they have a firm contact on (2 or more escorts available). Vanilla and GWX, single player and multiplayer, every ASW hunt.
- **Today (bugged):** When escorts organise an attack on a good contact, the AI can choose between several group tactics. The tactic "one ship stops and listens, the others run in" is built but its weight is set to zero right after it is prepared, so it is never chosen. Escorts only use the other tactics (all run in together, a single ship investigates, or a night run-in with star shells).
- **With the fix:** With two or more escorts on a firm contact, the AI sometimes leaves one ship hovering (holding station for up to 10 minutes) as a listener while the others make their runs.
- **Side effects / risks:** Changes ASW difficulty; a stationary listening escort is harder to slip away from, so hunts become harder. Interacts with GWX/mod sensor tuning. No save impact.
- **Suggested switch:** [Stability] FixAswWaitAndListen=0
- **Developer notes:** AIShip.cpp:951-966 cmdr_AIShip::vf32 case 1 (k = 2): `w[k] = 1`, roles filled, empty `for (e = list; e; e = e->next);`, then `w[k] = 0`. The choice loop requires w != 0. Role 2 consequences: AIShip.cpp:1027-1032 (first member gets CAIShipWait, m_f10 = 600 s, the rest SimAIShipTurnAway) and vf36 case 2. Conditions are the same as role 1 (m_nC >= 2 and n >= 2), so with the fix the random pick (SimRandomI(0, w)) gives roles 1 and 2 roughly even chances when only they qualify. Origin original (FUNC-EQ per the entry); not re-run.

<a id="sim-14"></a>
### SIM-14: Icebergs (single-point floating objects) bob unrealistically

- **Verdict:** milder than the entry
- **Where it shows:** Icebergs (vanilla Iceberg* units, Arctic/North Atlantic), and any mod object that uses the plain floating controller. Ships, U-boats, aircraft and decoys are not affected. Single player and multiplayer.
- **Today (bugged):** For an object with a single buoyancy point, the smooth increase of buoyancy between its "surfaced" and "fully submerged" draught is skipped. As soon as a wave pushes it deeper than the surfaced draught it gets the full submerged buoyancy at once, so it is pushed up hard and can jitter or bob in a sea.
- **With the fix:** Buoyancy rises gradually with depth as it does for multi-point objects, so icebergs ride the waves more calmly.
- **Side effects / risks:** Cosmetic. It might change how an iceberg settles at mission start. No balance or save impact.
- **Suggested switch:** [Stability] FixSinglePointBuoyancy=1
- **Developer notes:** Hydro.cpp:257-261 obj_Hydro::Init: the n == 1 branch leaves HYD_PT(0)[0] = 0 (memset), so vf35's `h < q[0]` blend branch is never taken. Correction: amun_Bold (decoy) sets m_n294 = 4 (Bold.cpp:146), unit_Airplane 4, unit_Ship 6, so they all take the n > 1 branch. Only a plain obj_Hydro controller has n = 1. In vanilla data the Sea/Iceberg* .sim files are the only units whose controller list is just cmdr_AIUnit + obj_Hydro (the other 70 files containing "obj_Hydro" are ships/aircraft whose own classes derive from it).

<a id="sim-15"></a>
### SIM-15: Searchlights/flares: light strength vs distance looks odd (spot cone is fine)

- **Verdict:** milder than the entry
- **Where it shows:** AI visual detection at night of units lit by searchlights, flares (star shells) or other point lights. Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** The cone test is correct: a unit inside a searchlight's beam is lit and one outside is not. The distance term is unusual: the light received is almost full strength anywhere inside the light's range and drops only very close to the light (within a few tens of metres). It does not "brighten with distance" in any way that matters.
- **With the fix:** (Not recommended as written.) The audit's suggested formula would make light fall off steeply (to about 5 % at 100 m), which would make searchlights and star shells nearly useless for AI spotting.
- **Side effects / risks:** Any change here strongly affects night detection balance. The current behaviour is long accepted and GWX's sensor tuning assumes it.
- **Suggested switch:** [Stability] FixLightFalloff=0 (better: no switch until someone defines what the intended falloff is)
- **Developer notes:** SimUnit.cpp:474-485 CSimUnit::GetLight. Kernel settles the axis question: the spot beam points along the light's local -Y (Lights.cpp: D3D Direction = -(world column 1); sConicLight::Affect requires the object at p[1] < 0). With n = unit direction from the light, inside the beam n.y = -1 < cos(cone), so `if (c > cos) v = 0` zeroes only the outside: correct. Distance: q is in scene units (10 m), v = in * d / (d + 2), i.e. 50 % at 20 m, 83 % at 100 m, 98 % at 1 km, then 0 beyond the range (+0xE4). It is "near-flat", not "brighter farther" in practice. The fix idea (in / (2d + 1)) would be a big balance change. Treat the distance term as probably intended and the cone part as not a bug.

<a id="sim-101"></a>
### SIM-101: Multiplayer: other players see the shells of multi-barrel guns fly the wrong way

- **Verdict:** confirmed
- **Where it shows:** Multiplayer only (clients watching guns simulated on another machine, e.g. AI escorts' twin/quad guns or another player's twin/quad flak). Every shot from a barrel other than the first.
- **Today (bugged):** For guns with several barrels, the receiving machine takes every barrel's shell direction from the first barrel's slot. Shells from the second and later barrels therefore fly along the first barrel's last direction (stale aim). Before the first barrel has fired once on that machine they have no velocity and drop at the gun. What a client sees differs from what the host simulates.
- **With the fix:** Each barrel's shell uses its own direction on every machine, so tracers and splashes match the host.
- **Side effects / risks:** Visual consistency in multiplayer. If clients compute hits from their own shell copies, hit results on clients change too (we did not trace which machine decides damage). The wire format is unchanged, so a fixed receiver works with an unfixed sender. No save impact.
- **Suggested switch:** [Stability] FixNetMultiBarrelShots=1
- **Developer notes:** Cannon.cpp:959-980 CSimCannonNet::OnNetMessage walks `d` densely (`d += 3` per set bit) while the sender (926-946) and sCannonFireMsg::Serialize (SimMessages.cpp:173-195) store/read at m_Data + barrel*12 (sparse). Fix: `d = (float*)m_Fire.m_Data + i*3`. Also seen: the mask is shifted as signed char; harmless because the loop is capped at 8.

<a id="sim-112"></a>
### SIM-112: Magnetic torpedoes trigger depending on their compass course

- **Verdict:** confirmed (code level; needs an in-game test before shipping)
- **Where it shows:** Torpedoes fired with the magnetic pistol, running under a target. Vanilla and GWX, single player and multiplayer, every magnetic shot.
- **Today (bugged):** The magnetic pistol should react to the hull being above the torpedo. Instead it reacts to the hull being north or south of it. A torpedo running roughly north or south under a hull gets a signal as it passes under the side and detonates. One running roughly east or west gets almost no signal and can pass under the ship without exploding. Duds and misses therefore depend on the torpedo's compass course, which players cannot see or reason about.
- **With the fix:** The signal depends on how much of the hull is overhead, so a magnetic torpedo set to run under the keel detonates under it whatever its course.
- **Side effects / risks:** Large balance change: magnetic shots become more reliable on east-west courses and behave differently on north-south ones. The separate early-war dud tables still apply. Should be tested in game before it is offered, and defaulted off.
- **Suggested switch:** [Stability] FixMagneticPistolAxis=0
- **Developer notes:** Torpedo.cpp:597-608: `hit = mgr->Trace(0, pos, 0.2f, this)` is the sphere query of SH3ColManager::RayCollide (from == 0): a 0.2 scene unit (about 2 m) sphere at the torpedo, with m_vPoint returned in world coordinates (TransformPoint with the hit object's world matrix). The torpedo is parented to the world. The scene is y-up with z = north (heading 0 = +Z in MissionEngine, contact X/Z doubles and Y float), so `fabs(d[2])` is the north-south component. Detonation is "signal + 0.05 < peak" (after the peak), so the pistol fires once the signal starts to fall. The same code also needs the hull within about 2 m (the sphere radius), which limits magnetic shots to running depths just under the keel. Fix idea: fabs(d[1]).

<a id="sim-113"></a>
### SIM-113: A dud torpedo scraping along a hull spawns its dud effect over and over

- **Verdict:** milder than the entry
- **Where it shows:** Duds and glancing torpedo hits (shallow impact angle, or an unarmed torpedo). Vanilla and GWX (all torpedoes in Library/Torpedo.sim have a dud_effect), single player and multiplayer. Fairly common in the early-war dud period.
- **Today (bugged):** Every simulation sub-step (0.05 s) in which the torpedo touches the hull spawns another dud effect, so a torpedo that slides along the side, or sinks alongside it after a hard dud, gives a burst of repeated dud effects (clangs/sparks) instead of one.
- **With the fix:** One dud effect per torpedo, as for the splash and explosion effects.
- **Side effects / risks:** Cosmetic and audio. If the dud effect has no own end of life, the fix also stops effect objects piling up, but we found no sign that the stock effect lacks one. No balance or save impact.
- **Suggested switch:** [Stability] FixDudEffectRepeat=1
- **Developer notes:** Torpedo.cpp:568-569: `if (m_pDud) SimSpawn(m_pDud, ...)` and m_pDud is never cleared, unlike m_pSplash/m_pWaterExpl, which are zeroed after use. A hard impact (k > 0.0515) calls Dud(): the engine stops and the torpedo sinks. The reflected normal speed is about 0.3 of the impact speed, so repeated contacts come mostly from glancing slides and from sinking along a curved hull. Effect lifetime not checked.

<a id="sim-208"></a>
### SIM-208: Saving drops or duplicates crew reports that were waiting to be spoken

- **Verdict:** milder than the entry
- **Where it shows:** In-mission save while a crew report is queued (helm, navigation, weapons, radio, sonar, watch messages). Vanilla and GWX, single player. Practically unnoticeable.
- **Today (bugged):** The save writes the first queued report of each station once per queued report. On load, the copies merge into one, so only that first report comes back and the others are lost. If the first report had already timed out, the save can lose all of that station's queued reports.
- **With the fix:** All still-valid queued reports are saved and restored.
- **Side effects / risks:** None worth noting. The queue holds reports for at most 20 s of game time (Timeout=20 or 5 in Message_*.cfg), so at most a report or two is involved. Save files are unchanged in format.
- **Suggested switch:** [Stability] FixSavedCrewReports=1
- **Developer notes:** gameinfo.cpp:265-297 CMsgList::Save calls GetActive(sim, 0) in the i loop. GetActive deletes a timed-out head and m_count shrinks, so with a dropped head Msg0 is missing and CMsgList::Load (2162) stops at once (nothing loaded). Fix: iterate the list itself (or GetActive(i) without advancing i after a drop). Written by CGameInfo::InstantSave (0x4db7f0) as <save>.hlm/.nav/.wea/.rad/.son/.wat.

<a id="sim-209"></a>
### SIM-209: Submerged near enemies, the boat's "situation" goes to "hunter" without the intended damage condition

- **Verdict:** unsettled (the entry's description of the effect is wrong; the bugged behaviour may be what the music/voice states were tuned to)
- **Where it shows:** The crew report / situation state that drives the dynamic music and ambience ("Contact" vs "Hunter"), the crew voice variant, and a time-compression stop. Vanilla and GWX, single player, whenever the boat is submerged with an enemy in sight or within 1 km.
- **Today (bugged):** While submerged, any enemy contact seen visually (any range) or detected within 1 km puts the boat into the "hunter" state (states 7..11). This plays the "Hunter" music set and limits time compression, instead of the calmer "Contact" state (4..6). It happens whether or not the boat is damaged. A selected target has the same effect on the alarm sub-test. Damage reports are chosen only when the boat really is damaged, so the entry's "damage reports instead of contact reports" is not what happens.
- **With the fix:** (as written in the code's apparent intent) The undamaged submerged boat would almost never enter the "hunter" state. It would stay in "Contact", with different music and voice variant and no time-compression stop for that reason. Only damage or flooding would raise it.
- **Side effects / risks:** Changes long-accepted music, crew voice and time-compression behaviour during every submerged attack. It is not clear that the "damage" sums (CountDamage) are really damage values. The fix may break the designed "hunter" music during periscope attacks.
- **Suggested switch:** [Stability] FixDangerStateTest=0 (recommend not offering it until the intent of CountDamage's sums is established)
- **Developer notes:** gameinfo.cpp:1376-1400 CheckShipsInRange and 1414-1431 CheckContactDistance test `dmgA`/`dmgB` (pointers; original per the entry's 0x4e2070 check). The parameter named `flood` is UpdateMonitoring's `side`, which is atSurface (UpdateReports: atSurface = depth <= 0.1). CountDamage sums only while submerged, and the danger branch is also only taken submerged. Outcome in UpdateMonitoring (5040-5075): CheckShipsInRange false gives a3+4 (4..6). True gives base 7 (submerged) or base 4 (surfaced with m_1fead1), +variant, and 0xc if TakeAlarmFlags. State use: SoundSM.cpp music states (4-6 "Contact", 7-21 "Hunter", 57-61 "Prey" = the 0x39 damage states), SetSoundVariant K/S/P letters, and UpdateReports' SetTimeCompr(8) for states 7..0x1f. The early-out `!*dmgA && *dmgB` also looks inverted.

<a id="sim-221"></a>
### SIM-221: Long one-line texts vanish or are cut; very narrow text boxes misbehave

- **Verdict:** confirmed (mods/translations only)
- **Where it shows:** Menu and interface texts drawn as single-line labels, when the text has more than 127 visible characters; and wrapped text in a box narrower than one character. Not seen with stock English/German texts; possible with translations and mods. Single player and multiplayer.
- **Today (bugged):** A single-line label with 128-255 visible characters is not drawn at all. Longer ones are drawn only up to (length mod 256) characters. A text box narrower than one glyph produces 1024 empty lines and a corrupted line count (wrong drawing, no crash seen).
- **With the fix:** Long single-line labels are drawn in full (clipped by their box as usual), and the line table stops one line early so it stays in range.
- **Side effects / risks:** Display only. A label that was invisible before may now show and overflow its intended area in a badly sized mod layout.
- **Suggested switch:** [Stability] FixLongOneLineText=1
- **Developer notes:** font.cpp:55-66 CTextCursor::GetLength returns char; verified in the original: ComputeLines does `movsx ecx, al` after `call 0x50d960`. For FONT_ONELINE (0x20), m_lineEnds[0] = GetLength() - 1, and Render loops `i <= m_lineEnds[0]`. Line overflow: the loop breaks at m_lineCount > 1023, then `m_lineEnds[m_lineCount]` (index 1024) is m_lineCount itself (font.h:114-115). A glyph wider than the box makes the non-NOCLIP char-wrap branch re-break on the same character (c.Prev() then c.Next()) until the cap.

<a id="sim-226"></a>
### SIM-226: Navigation map zoom picks the wrong map if the zoom levels are listed in ascending order

- **Verdict:** confirmed (mods only; the vanilla file is not affected)
- **Where it shows:** Navigation map zooming, only with a modded data/Terrain/TerMaps.cfg whose first ZoomLevels entry is not the largest. Vanilla (40000 first) is fine.
- **Today (bugged):** The zoom levels are sorted with the first one read never moved, so if a later level is larger than the first, the list is out of order and some zoom steps use the wrong map or zoom level.
- **With the fix:** The levels are always sorted largest first, whatever order the config lists them in.
- **Side effects / risks:** None for vanilla data (the sort result is identical).
- **Suggested switch:** [Stability] FixMapZoomSort=1
- **Developer notes:** TerrainMaps.cpp:260-273, `for (j = m_zoomsNo - 1; j > 0; j--)` never compares with m_zooms[0]. Vanilla TerMaps.cfg: Map1 40000,20000,10000; Map2 4000..500; Map3 200..1. The first read level is the maximum, so the array comes out descending.

<a id="mis-17"></a>
### MIS-17: Multiplayer generated missions never use the scripted campaign groups

- **Verdict:** confirmed (multiplayer only)
- **Where it shows:** Multiplayer, host's mission settings page, "generate mission". Not single player: the generator is used only by that page. Vanilla and GWX.
- **Today (bugged):** The generator loads the random and land campaign layers but asks for the scripted layer under a misspelled name ("Campaign_SRC.mis" instead of "Campaign_SCR.mis"). The scripted convoys and task forces are therefore never candidates for a generated mission's target.
- **With the fix:** Scripted groups that are at sea on the generated date can be picked as the mission's target group, so there is more variety (and some special groups) in generated missions.
- **Side effects / risks:** Changes which targets generated missions offer. Generation reads one more (in GWX, large) file. Every player in the session must use the same host-generated mission anyway, so only the host needs the fix. No save impact.
- **Suggested switch:** [Stability] FixMpGeneratorScriptedLayer=0
- **Developer notes:** MissionGenerator.cpp:10-14 s_aszCampaignLayers[2] = "/Campaign_SRC.mis". The vanilla folder has Campaign_SCR.mis, and gameinfo.cpp:2030 loads the right name for careers. Only caller of CMissionGenerator::Generate: SH3/Pages/PageNetMissionSettings.cpp:159. The entry's "quick missions" means these MP generated missions. ClearMission(mission, target) then strips everything but the target, so loading SCR only adds candidates.

<a id="mis-18"></a>
### MIS-18: Mission time triggers that fall on the next day fire at once

- **Verdict:** confirmed (vanilla missions unaffected)
- **Where it shows:** Single missions and academy missions whose time trigger ("after N minutes") lands on a later calendar day than the current game date (e.g. started at 23:00, trigger after 2 hours). Custom and mod missions. The only vanilla time trigger (Malta, 5 minutes after 05:45) is unaffected. Single player and multiplayer missions.
- **Today (bugged):** A time trigger whose target time is on a later day fires at the first mission-logic check (within about 1.5 minutes of game time), so "reinforcements after 2 hours" can arrive immediately when the mission starts late in the evening. A same-day trigger works. One that is missed exactly at midnight never fires.
- **With the fix:** Time triggers fire when their time is reached, whatever the day.
- **Side effects / risks:** Missions built around the early firing (unlikely to be intentional) would change. No balance change for vanilla content, no save impact.
- **Suggested switch:** [Stability] FixMissionTimeTrigger=1
- **Developer notes:** MisEvTrigObj.cpp:105 `trig->m_nDate > date || ...` should be `date > trig->m_nDate`. The target date is derived from the mission start plus m_nMinutes (MinutesFromStartToSystemTime). Checked by UpdateTriggers each logic step (MisUnits.cpp:785, not for career patrols, m_n08). Vanilla scan (SingleMissions, NavalAcademy): one Type=1 trigger, Malta "AirTrigger" Time=5, start 05:45. Careers use no triggers.

<a id="mis-21"></a>
### MIS-21: The last campaign radio message can appear twice (German version)

- **Verdict:** milder than the entry
- **Where it shows:** Career radio messages (data/Campaigns/Campaign/messages_*.txt). Vanilla German only (English ends with blank lines, so no duplicate), and only if the career reaches 9 May 1945. GWX/mod files that end with a newline after the last message also get it.
- **Today (bugged):** The last line of the message file is read twice, so the final message (Dönitz's farewell, 9 May 1945, in the vanilla German file) is in the list twice and is shown twice when due. A read error on the file would hang mission start (not seen in practice).
- **With the fix:** Each message is listed once, and a read error ends the loading.
- **Side effects / risks:** None.
- **Suggested switch:** [Stability] FixRadioFileLastLine=1
- **Developer notes:** CampaignRadioMessages.cpp:229-230, `while (!(fp->_flag & _IOEOF)) { fgets(...) ...` ignores fgets' result. messages_en.txt ends with tab-only lines: the repeated buffer is whitespace and sscanf gives -1, so it is skipped. messages_de.txt ends "...Großadmiral Dönitz\r\n" directly after the last record (19450509 ... 1100 1 100 20). The last record's dates are 19450509-19450513.

<a id="mis-28"></a>
### MIS-28: Campaign traffic: the unit after a removed one skips a move (and at patrol start may sit at its route start)

- **Verdict:** confirmed
- **Where it shows:** The campaign/mission traffic simulation (units and groups not yet in the player's 3D area), whenever a unit, group or random-group instance is removed (exit date reached, or end of route with "delete at last waypoint"). Vanilla and GWX, all game modes. Not directly visible; it shifts where ships are.
- **Today (bugged):** When a ship or group is removed, the next one in the list is skipped for that step (about 1.5 minutes of game time) and falls behind its schedule by that much. At mission or patrol start, if a unit or group reaches the end of its route during the initial fast-forward and is removed, the next one is neither randomised nor fast-forwarded. It starts from its editor start position as if it had just left, even though its route began long ago.
- **With the fix:** Every unit moves every step, and every unit is placed along its route at mission start as designed.
- **Side effects / risks:** Changes where some campaign traffic is at the start of a patrol, compared with today (the random sequence also shifts). It is closer to the designed behaviour and not a balance change as such. No save-format change.
- **Suggested switch:** [Stability] FixTrafficSkipAfterRemoval=1
- **Developer notes:** MissionEngine.cpp:475-480 EvolveObjects, 412-413 EvolveRandomGroup instance loop (DeleteRandomInst at last WP, :329-334), 491-531 DoInitialEvolve. EvolveUnit deletes at exit (:190-207) or at the last waypoint (:255-271). In DoInitialEvolve only the m_units/m_groups loops can hit it (InPeriod excludes exited units; deletion at the last waypoint during the fast-forward). The random-group loop there spawns and evolves new instances directly, and the existing-instance loop is empty at start.

<a id="mis-31"></a>
### MIS-31: Queued campaign radio messages come out one logic step apart

- **Verdict:** confirmed (very minor)
- **Where it shows:** Career radio messages that were held back while radio reports were off (or that expire), when several are queued. Vanilla and GWX, single player.
- **Today (bugged):** When a queued message is shown or expires and is removed, the one after it is skipped for that check and handled at the next check, about 1.5 minutes of game time later.
- **With the fix:** All due queued messages are handled in the same check.
- **Side effects / risks:** Several messages may then pop up at once (each also drops time compression). Some may prefer the staggering. No save impact.
- **Suggested switch:** [Stability] FixRadioQueueSkip=1
- **Developer notes:** CampaignRadioMessages.cpp:420-441 CRadioMessageList::Update, `m_played.erase(i)` without `i--` (both the expiry erase and the shown erase). Called once per mission-logic step (MisUnits.cpp:791). Also: after the expiry erase, the loop still reads m (AddMinutesToDateAndTime(m->m_n24, ...)). If TVector::erase deletes the element that is a use-after-free (category A, not checked).

<a id="mis-38"></a>
### MIS-38: Multiplayer generated missions: an escort class entering or leaving service on the mission date is not used

- **Verdict:** confirmed (multiplayer only, edge case)
- **Where it shows:** Multiplayer generated missions (host's mission settings page). The generator starts on the 1st of the chosen month and roster dates are often the 1st of a month (e.g. 19390101, 19430101), so the edge is hit a little more often than a random day would suggest. Vanilla and GWX.
- **Today (bugged):** A random group whose named escort class enters (or leaves) service exactly on the mission date is not offered as a target group. Groups with type-only escorts are offered.
- **With the fix:** Classes in service on the mission date count as available, as for type-only escorts.
- **Side effects / risks:** Slightly more variety on month-start dates. Host-side only. No save impact.
- **Suggested switch:** [Stability] FixMpGeneratorServiceDates=1
- **Developer notes:** MissionGenerator.cpp:185 `r->m_nFrom < year && r->m_nTo > year` vs `<=`/`>=` in the type-only branch; `year` is the yyyymmdd engine date (call at :878). Only caller of the generator: PageNetMissionSettings.cpp:159 (multiplayer). Vanilla British Sea roster: AppearanceDate mostly 19380101/19390101, some 19430101.

<a id="mis-61"></a>
### MIS-61: Gun crews on "fire at will" (and the sonar man on "follow nearest") pick friendly and neutral targets

- **Verdict:** confirmed (deck gun and flak: as the entry says; sonar part: probably intended, and the entry's fix would break it)
- **Where it shows:** Surfaced, after the player orders the deck gun and/or flak crew to "Fire at will" (the default after mission start or load is "Hold fire"). Vanilla and GWX, single player and multiplayer. It happens whenever the nearest suitable visual contact is not an enemy: Luftwaffe aircraft (Ju 88, Fw 200, BV 138, Ar 196 and many more in GWX), other U-boats, German or Italian ships, and neutral ships. It is most likely near home ports, in the Bay of Biscay and Norway, and in wolfpack or convoy areas.
- **Today (bugged):** With "Fire at will", a crew that has no target picks the nearest contact your boat currently sees, of any side, that its guns can bear on. The AA guns take any aircraft within their selection range (by default any type, approaching or not; "Aim fighters/bombers" and "Closing targets" narrow the type and heading but not the side). The deck gun takes any warship, submarine or merchant. The crew marks it as the gun target (you see the target selection) and shoots at it, so flak gunners fire on friendly aircraft and the deck gun can open fire on a friendly U-boat, a German ship or a neutral. Neutral ships count: shooting one makes their side hostile to you for 24 h. Targets you assign yourself (Space / lock guns target) are not affected. The sonar man's "Follow nearest sound contact" / "Follow nearest warship" orders also follow the nearest sound contact of any side, but a sound contact's side is usually unknown anyway.
- **With the fix:** On "Fire at will" the gun crews choose only enemy contacts (allied side for a German boat); friendly and neutral ships and aircraft are left alone unless you assign them yourself. The sonar part should stay as it is: a hydrophone-only contact's side is "unknown", so adding the side test there would make "follow nearest sound contact" ignore almost every sound contact.
- **Side effects / risks:** Changes long-standing gun-crew behaviour, though clearly in the intended direction (every other target-selection function in the same code tests the side). Removes the risk of accidental neutral and friendly kills by the crew. The crew uses the side it has seen (contacts seen visually always carry their real side), so it does not leak hidden information. No save impact. Apply the side test only for the two gun crews, not the sonar order.
- **Suggested switch:** [Stability] FixGunCrewFriendlyTargets=1
- **Developer notes:** MisContacts.cpp:817-838 FindNearestEx: verified in the original (0x4b3270-0x4b3344: the side argument [esp+0x0c] is never loaded; only +0x110, +0x11c, +0x100 flags, +0xf0, filter(+0xfc), accept). Callers: CrewAI.cpp:1787 DeckGunAim (flags 1, IsSeaUnitClass, CanDeckGunsAim), 1887-1913 AAGunAim (flags 1, IsLandType 300-306 / IsAAGunType 301-303 / IsCannonType 300,304,305, then CanAAGunsAim or IsAircraftApproaching), 2304 CSpeedTask::Execute (flags 8 = hydrophone, IsSurfaceType / IsSeaUnitClass, IsRecentContact). The accept callbacks test only freshness and gun arcs. m_n124 = OppositeSide(own side) = 1 for the German boat, so a test `c->m_side == side` also excludes neutrals (side 0). Mode: SGunSettings::Init sets m_nMode = 1 (Hold fire, MisFight.h:203); orders 0xf6/0x100 set mode 0 (Commands_en.cfg DGuns_/AAGuns_Fire_at_will). Auto-pick only in mode 0 (CrewAI.cpp:1773, 1881), and in mode 1 the guns aim but do not fire (1978, 2240). Side storage: UpdateContact (MisContacts.cpp:347-353) stores side only when flags & 0x41, so visual contacts carry the real side, and pure hydrophone contacts keep side -1 (sUnitContact ctor :452). CSensorsCtl reports every unit of any side (sensors.md "Detection pass"). Sonar orders: 0x125 Follow_nearest_sound_contact, 0x126 Follow_nearest_warship_sound_contact. H.sie's hydrophone patch hooks CSpeedTask::Update (CP_CREWAI_SPEEDTASK), so leaving the sonar path untouched also avoids interaction. Suggested code: in the two gun callers (or a FindNearestEx flag) skip `c->m_side != side`.

<a id="mis-62"></a>
### MIS-62: Space-key gun targeting sends aircraft to the deck gun, never to the flak

- **Verdict:** confirmed
- **Where it shows:** Surfaced, using "Lock guns target" (Space) on an aircraft from the view where that key works. Also any target locked through the view with no contact highlighted. Vanilla and GWX, single player and multiplayer, every time.
- **Today (bugged):** Picking a unit through the view wipes its known type and side for a moment. The "lock guns target" command then sees "not an aircraft" and always hands the target to the deck gun. Designating a plane for the flak crew therefore does not work: the deck gun crew gets it instead. Until the next sensor report the contact also counts as side "unknown", so the crew's other target choices skip it, and the map briefly shows it in the unknown colour.
- **With the fix:** The picked contact keeps its type and side. Aircraft go to the flak crew, ships to the deck gun.
- **Side effects / risks:** Restores the obviously intended behaviour. Players who learned to live with it may notice the flak now responds. No save impact.
- **Suggested switch:** [Stability] FixGunLockKeepsType=1
- **Developer notes:** MisTargeting.cpp:797-801 PickContact: UpdateContact(..., flags 1, type -1, side -1, 1). Verified in the original at 0x4b4ee9-0x4b4f07 (push 1 / -1 / -1 / 1, call 0x4b3710). Flag 1 counts as identified (flags & 0x41), so m_type = m_side = -1. FireGunsInView (820-831) tests 300 <= type <= 306 right after, so TargetWithAAGun is unreachable for types 300-305 (306 is excluded from tracking, so it does reach the AA). CameraCmd.cpp:171-173: CMD_Lock_guns_target only when m_lastCamera == 6 (Commands_en.cfg Cmd139 Key0 = Space). LockTargetInView (Toggle_lock_target "L") calls PickContact only when nothing is highlighted.

<a id="mis-63"></a>
### MIS-63: External camera "next/previous unit" also stops on units you only know from radio reports

- **Verdict:** confirmed (minor)
- **Where it shows:** External camera unit cycling (Camera_on_next_unit / prev), only with the external camera allowed in the realism settings. Vanilla and GWX, single player.
- **Today (bugged):** The cycling is meant to visit only contacts your boat has from its own sensors (visual, radar, sonar, hydrophone), but the test is always true. It also stops on units known only from radio or map reports, as long as they exist in the 3D world near you. In rare cases (more than 100 unusable entries in a row, e.g. many sunk-ship markers) it returns an unsuitable contact.
- **With the fix:** Cycling visits only contacts currently detected by your own sensors. If none qualifies it stays where it is, and an empty own-boat contact no longer reads through a null pointer.
- **Side effects / risks:** Slightly less "free information" from the external camera. Could be seen as a change by players who use the external view to find reported ships. No save impact.
- **Suggested switch:** [Stability] FixCameraCycleSensorOnly=1
- **Developer notes:** MisTargeting.cpp:467-472 `(c->m_flags | 0xf)`: verified in the original at 0x4b44d1-0x4b44da (`or edx, 0xf; jne`). Caller CameraCmd.cpp:386-394, gated by GPS_NO_EXTERNAL_CAMS. Also :474 dereferences c, which is null when current == 0 and g_pOwnContact == 0 (category A part).

<a id="mis-70"></a>
### MIS-70: Contact ages after loading a save

- **Verdict:** unsettled (probably not a bug in the normal case)
- **Where it shows:** Possibly contacts (map marks, gun and sonar targets) after loading an in-mission save. Single player.
- **Today (bugged):** For the normal save/load path we could not find the shift the entry suspects. The save stores the original mission file unchanged, and the mission start used for the contact clock is rebuilt from that same file (and the career's PlayerSettings.cfg). The restored contacts keep consistent ages. If the start date did change between save and load, every restored contact would expire at the first contact sweep (about 7 s), which would explain "contacts gone after loading".
- **With the fix:** Only matters if the start date can change. Rebasing would keep the restored contacts.
- **Side effects / risks:** None known. Do not ship a switch until the case is reproduced.
- **Suggested switch:** none until reproduced (if needed later: [Stability] FixContactAgesOnLoad=1)
- **Developer notes:** PageSaveInGame.cpp:311-323 SaveGame writes g_LastMission (the mission file used at start) into <save>.msf. PageLoadInMission.cpp writes it back to data/mission.mis. scene.cpp:665-672/833-840 LoadMission then CMisUnitsConfig::SetupPlayerUnit, which overrides the start date with PlayerSettings.cfg CrtYear..CrtMin (MisUnitsConfig.cpp:40-44), then g_StartDate from the mission (MisUnits.cpp:517-523). The risk case is that PlayerSettings.cfg differs between save and load (e.g. another career or mission played in between, or a different PlayerSettings in the save folder). CrtYear is written by UpdatePortDate (CareerUtils.cpp:953-958, in port), not during a patrol. Contacts are saved by CContactsManager::InstantSave with raw m_time. Not run.

<a id="mis-72"></a>
### MIS-72: TDC gyro reading can show garbage while an empty or reloading tube is selected

- **Verdict:** confirmed (cosmetic)
- **Where it shows:** Attack screens with the automatic TDC updating a locked target, when you switch to a tube that is empty or reloading (and then switch again). Vanilla and GWX, single player and multiplayer.
- **Today (bugged):** Selecting an empty tube sets the TDC's torpedo speed to 0. The next solution then divides by zero and stores an invalid gyro angle. After the next tube switch the gyro dial, the fire-angle readout and the attack-map solution line can show nonsense (or nothing) while an empty tube is selected. Selecting a loaded tube fixes it at the next update. Firing is not affected (an empty tube cannot fire).
- **With the fix:** The TDC keeps a sensible default speed for an empty tube, so the dials stay meaningful.
- **Side effects / risks:** Display only. No balance or save impact.
- **Suggested switch:** [Stability] FixTdcEmptyTubeSpeed=1
- **Developer notes:** MisTDC.cpp:543-548 SelectTube sets m_fTorpSpeed/m_fTorpRunSpeed = 0 (UpdateTorpedoSpeed uses 3 / 30). CTDC::Solve (405-425) passes run speed * 0.515 to ComputeFiringSolution (UnitUtils.cpp:265), then CTubeSystem::Solve, then SH3Sim SimTdcSolve (SubTorpedoSys.cpp:767): `T = 10.0f / w->m_f11C`, `k = 95.0f / m_f11C`, so inf/NaN. ComputeFiringSolution writes *gyro/*gyro2 before CTDC::Solve's `if (!m_nSolution) return false`, so m_fGyro holds NaN but m_fFireAngle is not updated there. SelectTube copies m_fGyro into m_fFireAngle at the next switch, which is what the dials (Dials.cpp:365) and the map (NavMap.cpp:2030) show.

<a id="mis-73"></a>
### MIS-73: The "shallow water ahead" time-compression stop looks in the wrong place on many courses

- **Verdict:** confirmed (settled: the check uses the world velocity, so the worse reading applies)
- **Where it shows:** Time compression near coasts and shoals. Vanilla and GWX, single player, any time the boat runs at compression near land.
- **Today (bugged):** The early warning that drops time compression when the seabed rises ahead looks only as far as the boat's northward speed allows. On east-west courses it checks little more than the boat's own position, so the stop comes very late. On southerly courses it checks the mirrored direction (east and west swapped: heading south-east checks south-west), so it may stop for land beside you and miss land ahead. On northerly courses it works as intended.
- **With the fix:** The check looks straight ahead along the boat's course, with a reach that depends on speed, as intended.
- **Side effects / risks:** More (and earlier) time-compression stops when heading east, west or south towards land; fewer false stops from land beside the course. Arguably intended behaviour, but players will notice the extra stops. No save impact.
- **Suggested switch:** [Stability] FixShallowWaterLookAhead=1
- **Developer notes:** MisTargeting.cpp:678-705 IsAreaVisible, called every 0.78 s with range 200 (Update :866). The own contact is filled at :843 with dir = m_pSelection->m_pView->m_dir (+0xF4 of the unit), i.e. CSimUnit::m_vV, "velocity (m/s, world frame)" (Sim/SimUnit.h:83), and the m_fSpeed slot = own->m_fHeading (degrees). World z is north (heading 0 = +Z, x = sin, z = cos). So angle = sign(v_north) * heading and limit = |v_north| * 200 + 200 m, probed in 200 m steps from the boat's position. Test: terrain >= own Y - 5 m, then SetTimeCompr(5). Fix: angle = heading, limit = |v| * range + 200.

## Damage, environment and effects

<a id="col-13"></a>
### COL-13: Crew and interior never react to collisions or groundings

- **Verdict:** confirmed
- **Where it shows:** inside the submarine (control room, conning tower, radio room), vanilla and GWX, SP and MP, every time the boat rams a ship, is rammed, or hits the sea bed or a harbour.
- **Today (bugged):** the interior "on collision" reactions never happen. Stock data uses them in 32 places: the crew at the stations (navigator, helmsmen, sonar and radio men, watch officer, pump man, chief) are meant to make an angry face, an angry line and play their "shake" stumble animation when the boat collides, and two interior effects are meant to start (sparks from the ceiling fuses, and a leaking flange spray for 5 seconds). None of this fires. The same reactions do fire for strong hits (depth charges, shells), so players only ever see them after explosions.
- **With the fix:** a collision with another ship or with the ground makes the crew stumble and react the way they already do for a heavy hit, and the fuse sparks and the flange leak show in the control room.
- **Side effects / risks:** the collision value is "any contact energy this frame", with no threshold. A boat scraping along another hull, or resting on the sea bed (the ground contact is reported every frame while touching), would restart the crew's shake animation continuously. The fix needs an energy threshold and must only count contacts of the player's own boat (the ship-against-ship list reports every pair in the scene). No save impact.
- **Suggested switch:** [Stability] FixCollisionCrewReaction=0
- **Developer notes:** ShipDamageState registers only with the ColisionableObject's own listener list (MSG_COL_LISTENERS, ColisionableObject.cpp:573). That list gets OnHit (ApplyDamage :1004) and OnImpact (NotifyImpact :1213, called by SH3CollisionEffects::OnImpact for groundings). CShipDamageState does not override OnImpact, and its OnCollision (built for SColPair: m_fEnergyA + m_fEnergyB at +0x40/+0x44) is only ever called from SH3ColManager's own list (SH3ColManager.cpp:1296), which it never joins. So both groundings and ship collisions are lost, not only ship-ship (the entry mentions only OnCollision). Stock users: OnCollision in CH/CH2/HELMA/HELMF/NAV/POSW/POSWR/PUMP/RA/SN/SN2/UZO/UZOR/WO.dat (states Prey_Idle / ReadyForShake_Idle / Hunter...: LipsChangeSet SpeechAngry, FacialChangeSet ExpressionAngry, PlayAnimIntr *_shk1, the same block used for OnHitGreaterThan 15), GraphCelling_Sig.dat (StartTimer Sig,3 + $Gen_Sigurante) and GraphFl_03.dat (StartTimer Fl_03,5 + $Gen_Flansha_03). A fix: handle OnImpact (filter hit->m_pObject == own colobject) and register an extra listener with SH3ColManager filtered on pair.m_pA/m_pB, with a minimum energy.

<a id="col-14"></a>
### COL-14: The "any compartment flooding" interior effect never starts

- **Verdict:** confirmed
- **Where it shows:** control room of every U-boat type, vanilla and GWX, SP and MP, whenever any compartment takes water.
- **Today (bugged):** the interior asks "is any compartment flooding?" and always gets "no". In stock data this question drives one effect: a leaking pipe flange (water spray, "Flansha_03") in the control room that should start while the boat floods and stop when the flooding ends. It never starts from flooding (and its other trigger, a collision, is dead too, see COL-13), so in practice this effect is never seen.
- **With the fix:** the flange leak spray appears while any compartment is flooding and stops when the flooding stops. The fix also removes a latent crash (the same test dereferences a null pointer when the boat has no damage-zone data, or before the damage state has started).
- **Side effects / risks:** purely cosmetic; the effect only shows inside the boat. Mods that edited GraphFl_03 may see it for the first time. No save impact.
- **Suggested switch:** [Stability] FixAnyCompartmentFlooding=1
- **Developer notes:** ShipDamageState.cpp:143-151 `if (m_pZones) return false;`. IDamageState slot 15 (HasFlood/NoFlood conditions, InteriorSMProxy.cpp:124/160) maps to CShipDamageState::HasFlooding. Stock users: only GraphFl_03.dat (State_Normal: HasFlood -> StartEffect $Gen_Flansha_03; State_Damaged_Flood: NoFlood -> StopEffect). NoFlood is today always true (so "stop" is always allowed). Crash window: ShipDamageState is created by InteriorSMProxy (no stock data contains it) and its m_pZones is 0 until its first Action; the graph only runs while the interior is rendered, which is why this has not been seen. Separate, already known: NoFloodIn tests damage, not flooding (GraphFl_02 Engines_Room spray stops only when the engine room damage is repaired).

<a id="col-23"></a>
### COL-23: Deck parts may vanish when a ship breaks in two (suspicious)

- **Verdict:** unsettled
- **Where it shows:** if real, when a breakable ship breaks in half (torpedoes, gunfire, ramming); vanilla and GWX, SP and MP.
- **Today (bugged):** the code that links a damage zone to a part (gun, mast) deletes that part instead of finding it again when the zone list is set up a second time. I found one concrete path where that happens: the ship's setup also sets up the zones of its two hidden halves, and the halves set their zones up again when the ship breaks. Parts linked to zones of a half would then be deleted at the moment of the break. Whether stock ships have such linked zones on their halves is not established.
- **With the fix:** the linked part would be looked up again and stay on the half.
- **Side effects / risks:** if the deletion is deliberate (cleaning up parts that the break moved), the fix could leave duplicate or floating parts. Needs a test with a breaking ship before it gets a default of 1.
- **Suggested switch:** [Stability] FixZoneLinkRelink=0
- **Developer notes:** DamageEffects.cpp:1074-1090 (FindLinkObject). UpdateZones (SH3ZonesCtrl.cpp:687-719) recurses into all children and siblings, so the ship's ColisionableObject::Start (ColisionableObject.cpp:510) already runs FindLinkObject on the halves' zones; Break (:351-420) then Reset()+Action(0)s each half's ColisionableObject, whose Start runs UpdateZones(half) again, now with m_pLinkObj set -> RemoveChild(linked, true, true). Debris::Start (Debris.cpp:205) is a second entry. To settle: check whether stock half objects (<ship>xx children) carry zones with LinkTo, or test in game.

<a id="col-29"></a>
### COL-29: Stiebler foggy storms: the 72-hour rain-fog window is measured wrongly

- **Verdict:** worse than the entry
- **Where it shows:** only with the community patch option FoggyStormsWeather (Stiebler's weather, on by default to match GWX); master/single player; at weather changes when the wind would exceed its maximum.
- **Today (bugged):** the rule is "a storm may keep blowing (wrap) instead of dropping to 3 m/s if rain fog began within the last 72 game hours". Two things are wrong. First, as the entry says, the time stamp packs the month into high bits, so a rain fog that began late in a month always counts as old during the first three days of the next month, and the storm drops instead of continuing. Second (not in the entry), the "rain fog began" time is not the current time: the stamp is only refreshed when the wind goes over its maximum, so the rain-fog start is recorded with the time of the last earlier over-maximum check, which can be hours or days old. The 72-hour window is therefore often already used up, and storms in fog drop to 3 m/s (and clear the fog) more often than the rule intends.
- **With the fix:** comparing real game hours removes the month-edge failures (a few days a month). Recording the real current time for the rain-fog start would make storm continuations in fog noticeably more frequent.
- **Side effects / risks:** both parts change GWX parity. The month fix alone is a small, rare change. The time-stamp fix changes how often long foggy storms happen (balance: visibility, air cover, wave heights), so it should be a separate key, default off. State is process-wide and not saved, so no save impact either way.
- **Switch:** [Stiebler] FixFoggyStormsMonthWrap=1 and, separately (2026-11-27), [Stiebler] FixFoggyStormsRainTime=0: the rain-fog start stamped with the current game time (CPEnvSim.cpp, the tail of CPEnvSim_StieblerWind)
- **Developer notes:** CPEnvSim.cpp:147-188. d.now is assigned only at :167 (inside the over-maximum branch); the tail :185-186 stores `rainStart = d.now`. Initial state {0,2,0,0,0}: the first test after process start always resets. 0x99999999 (no rain) is a negative int, so `now - 72 > rainStart` is true and resets. Year packing ((year - 1938) << 24) wraps the same way at New Year. Also note the fog value seen by this cave is the previous period's target (the fog for this period is rolled later in Animate). The m_pRoot + 0x82C read is not tested for a CGameSim (also in the entry).

<a id="col-60"></a>
### COL-60: The "is this sensor fitted" counts used for the radio room equipment drift

- **Verdict:** unsettled
- **Where it shows:** radio room of the Type VII, IX and XXI (the radar set and sonar set models); vanilla and GWX; SP and MP.
- **Today (bugged):** the game shows the radar and sonar equipment models in the radio room only if a sensor of that type exists. The count is kept per type, but the template copies of the sensors, when destroyed, subtract from the wrong types (a sonar template from the radar count, a radar-warning template from the sonar count), and the counts are never reset. If templates are destroyed at each mission end, the radar and sonar counts go negative over a session, and from then on the models are kept when no radar is fitted, or removed although one is fitted. Whether the templates really are destroyed between missions is not established.
- **With the fix:** the counts stay balanced, so the equipment models follow the sensors that exist.
- **Side effects / risks:** even with correct counts the rule is "any sensor of that type in the scene" (enemy radars included), not "fitted on my boat"; the fix does not change that. Cosmetic only.
- **Suggested switch:** [Stability] FixSensorStationCount=1
- **Developer notes:** SensorData.cpp:190 (copy ctor `g_nSensors[m_nSensorType]++` with the raw type for clones of templates), :196-201 (destructor decrements index i where type == 1 << i), :224 (Action turns the type into a mask), :467 (SensorStation tests g_nSensors[raw]). Stock: Sensors.dat has SensorType 0, 1, 2, 3, 4 templates (2 Visual, 6 Radar, 2 Sonar, 8 Hydrophone, 4 RadarWarning instances by my count); SensorStation in NSS_Uboat7/9/21_RR.sim with types 1 (Radar) and 2 (Sonar). A destroyed never-run template of raw type 2 decrements the radar counter, raw 4 the sonar counter. To settle: find out when the Library\Sensors.dat templates are freed.

<a id="col-83"></a>
### COL-83: A crew member can freeze if one of his animations has no parts

- **Verdict:** milder than the entry
- **Where it shows:** nowhere with vanilla data; mods that add crew animations with parameter tracks ("!name!") or with tracks that match no part of the model.
- **Today (bugged):** once such an animation exists for a character, the game believes that character is always animating, so his queued animations never play and states that wait for the animation end never leave (a frozen crew member). The stock .anm files have no "!name!" tracks and the stock clips match their models, so this does not happen in the vanilla game.
- **With the fix:** empty animations are ignored when asking whether a character is still animating.
- **Side effects / risks:** none for stock data; helps modders.
- **Suggested switch:** [Stability] FixAnimationEndDetection=1
- **Developer notes:** Anim.cpp:208-216; created node-less at :79-104 (also when every record fails FindNode). Checked Data\Animations\*.anm for `!...!\0` records: none. Consumers: SMActionInst::IsAnimating / WaitForAnim / PlayAnim (StateMachineCtl/SMActionInst.cpp:99-153).

<a id="col-85"></a>
### COL-85: Conning tower lookouts can sweep extremely slowly

- **Verdict:** unsettled
- **Where it shows:** the lookouts on the conning tower (Turm2A/2D/7b/7c/9c and the XXI), vanilla and GWX; would happen right after a boat is loaded, depending on update order.
- **Today (bugged):** the lookout's sweep speed and sector are converted from degrees once, on the lookout's first active update. The crew graphs set the sweep speed ("StartRotate 6,0") already in radians. If a graph stops the lookout or starts him before his first active update, the speed set by the graph is converted a second time, and the lookout turns about 57 times too slowly (0.1 degrees per second instead of 6) until the graph sends the next start command. Whether stock graphs ever run first is not established; once a lookout has run, later commands work normally.
- **With the fix:** the conversion happens exactly once, so lookouts always sweep at the scripted speed.
- **Side effects / risks:** none expected; the fix restores the scripted behaviour. No save impact.
- **Suggested switch:** [Stability] FixLookoutSweepSpeed=1
- **Developer notes:** WatchMan.cpp:55-76 (SetSector / StartRotate store radians), :318-323 (init block multiplies RotSpeed, Left, Right, IniAngle by 0.01745; only reached while m_bActive and Left != Right). Stock: Turm*_hd.dat WatchMan Active = 1, sectors 0-90 / 90-180 / 180-270 / 270-360 (and 0-360), RotSpeed 4-7; graphs POSW/POSWR/UZO/UZOR.dat use StartRotate 6,0 / StopRotate / RotateToTarget / RotateToRest; no stock SetSector. The copy constructor resets WATCH_REF, so a clone of a running lookout converts again (templates never run, so not seen).

<a id="col-89"></a>
### COL-89: The underwater position marker of your submarine floats in the air

- **Verdict:** confirmed
- **Where it shows:** external camera, while your own submarine is submerged deeper than the marker depth (all U-boat types, vanilla and GWX; toggled by a key in game); most visible after a storm has calmed down.
- **Today (bugged):** the marker drawn on the sea over the submerged boat sits at the highest wave crest ever measured under the boat in this mission. After rough weather it hangs metres above a calm sea, and in a heavy sea it floats over every trough.
- **With the fix:** the marker follows the current sea surface (preferably the highest crest of the last few seconds, so passing waves do not hide it).
- **Side effects / risks:** cosmetic, external view only. A plain "current height" could let wave crests cover the marker; a slowly decaying maximum avoids that. No save impact.
- **Suggested switch:** [Stability] FixSubMarkerHeight=1
- **Developer notes:** UnitMark.cpp:106-107 (`h = __max(m_fWaterY, GetHeight(x, z)); m_fWaterY = h;`), m_fWaterY starts at 0 and is copied by the copy constructor. Stock: UnitMark in NSS_Uboat2A/2D/7b/7c/9b/9c/9d2/21.cam. The fade-out near the camera also uses this stale height.

<a id="col-91"></a>
### COL-91: Interior texture changes of damage effects can stick

- **Verdict:** unsettled
- **Where it shows:** control room of every U-boat type (InteriorEffectsManager with 11-13 TextureChangers per control room), vanilla and GWX.
- **Today (bugged):** a texture changer (a fixed texture shift that marks an item as "broken" or "lit") moves itself to the drawing list on its first frame, and the effect manager only looks for it in the other list. After that it is never switched on or off with its effect. Depending on which runs first in the first frame, the changed texture is either shown all the time from the start, or shown from the first time its effect plays and never removed. Which interior items this concerns, and how it looks, I could not establish from the data.
- **With the fix:** the texture changes would come and go with their effects (and the item would be moved with the effect as designed).
- **Side effects / risks:** if players are used to some item always looking "changed", it would look different. Needs an in-game look before defaulting on.
- **Suggested switch:** [Stability] FixInteriorTextureEffects=0
- **Developer notes:** InteriorEffectsManager.cpp:168-190 (PlayEffect scans obj->controllers only; `changer = c->IsKindOf(...)` is reassigned by every non-0x17 controller), TextureChanger.cpp:12-26 (Remove + Link to +0xA0 on the first Action). Render controllers draw while `running` (Kernel Object.cpp:651-653), so a changer that is never stopped keeps its offset. Init (Action :256-266) stops the effects with mode 2 on the manager's first frame.

<a id="col-93"></a>
### COL-93: Interior indicator lamps after an interior part is rebuilt

- **Verdict:** milder than the entry
- **Where it shows:** indicator lamps in the control room and conning tower (tube ready, battery, recharge, auto target); not seen with vanilla data.
- **Today (bugged):** the lamp table is handed to the lamps once, when the gauges of a mission are created; destroying any lamp clears it. Lamps that are already set up keep working, and in stock interiors no lamp is destroyed between the table hand-over and the lamps' first frame, so lamps work. Only a mod that rebuilds interior parts during a mission would get dead lamps; a lamp value without a matching colour entry would read a wrong colour.
- **With the fix:** lamps would keep working after a rebuild; out-of-range values would be clamped.
- **Side effects / risks:** none for stock data.
- **Suggested switch:** none (category A); if a key is wanted: [Stability] FixIndicatorLamps=1
- **Developer notes:** SelfColor.h:26 (destructor clears s_pVariables), SelfColor.cpp:94-106. The only SetVariables caller is CGuiDials::CGuiDials (Menu/Gui/Dials.cpp:531-549), via FindCtl on the game root. Stock SelfColor only in Interior\*\*_CR.sim / _CT.sim; SensorStation (which removes models) is only in the _RR files, which have no SelfColor.

<a id="gc-02"></a>
### GC-02: Smoke and fire never drift with the wind

- **Verdict:** confirmed
- **Where it shows:** funnel smoke of ships, burning ship smoke (big and small), burning oil fire and smoke on the water, and star shells; vanilla and GWX (same effect library unless a mod replaced it); SP and MP; all the time.
- **Today (bugged):** these effects carry a "global wind" controller that is meant to blow them with the weather's wind, but it never reaches the particle generators. Smoke drifts only by its built-in local push (for funnel smoke, backwards relative to the funnel), whatever the real wind direction and strength, so a smoke column looks the same in a calm and in a gale.
- **With the fix:** these smokes and fires lean and drift downwind, more in strong wind (the added drift is the wind direction times wind speed / 15, i.e. up to about one scene unit per second, roughly 10 m/s, at the 15 m/s maximum).
- **Side effects / risks:** a clearly visible change of a 20-year-old look. The authored local wind stays, so the result is local push plus wind; with a strong tail wind the smoke may look stretched. The two generators that have an authored global wind value (0.45 and 0.15) would have it replaced. Cosmetic: smoke is not used for detection. No save impact.
- **Suggested switch:** [Stability] FixGlobalWindOnEffects=1
- **Developer notes:** GlobalWind.cpp:38 `GetClassID() == 0xB056FA34` (the base class ID); the concrete generators return 0x39EEEBA5 / 0x2D4176A5. Stock data: 8 GlobalWind controllers, all in Library\particles.dat, on #Smoke_big, #Smoke_small, #Burnning_oil_smoke, #Burnning_oil_smoke_small, #Burnning_oil_fire, #Burnning_oil_fire_small, #funnel_smoke and the star shell. Authored values: GlobalWind (0,0,0) on 819 generators, (0.45,0,0) and (0.15,0,0) once each; LocalWind mostly (0,0,-0.3..-1.5) or (0,0.3..0.6,-0.3..-0.8); WindCoef 1.0 on 1286 particle types, 0 on 21. The generators read +0x70 (m_GlobalWind) in Action (FastParticleGenerator.cpp:629-632, ParticleGenerator.cpp:414-415). GlobalWind walks the object's render list (+0xA0), where the generators live.

<a id="gc-04"></a>
### GC-04: Bow spray and wake reach full strength well below the intended speed

- **Verdict:** confirmed
- **Where it shows:** bow waves, bow spray and wake foam of every ship and of the player's U-boat (hull and conning tower effects), vanilla and GWX, SP and MP, at low and medium speeds.
- **Today (bugged):** the speed ramp of these effects ends too early and is too steep. Every stock speed control has a non-zero start speed, so all of them are affected: U-boats (start 0.2, full 0.5 units/s, roughly 4 and 10 knots) reach full spray at about 6 knots; most merchants and escorts (0.15 to 0.4) at about 5 instead of 8 knots; battleships and cruisers (0.25 to 1.0) at about 15 instead of 19 knots; conning tower effects (0.18 to 0.5) at about 6 instead of 10 knots. The "never shows" case of the entry does not occur with stock values.
- **With the fix:** spray and foam grow evenly from the start speed to the intended full speed, so slow and medium speeds look calmer and full spray only appears near the authored top speed.
- **Side effects / risks:** the stock values were tuned by eye with the bug in place, so the fixed look at cruise speed is weaker than what players know. Cosmetic only (spray is not used by detection). No save impact.
- **Suggested switch:** [Stability] FixSpraySpeedRamp=0
- **Developer notes:** GeneratorControl.cpp:183 (`m_fMax -= m_fMin`) and :243 (`/ (m_fMax - m_fMin)`): full at Max - Min, ramp width Max - 2 Min. Stock values (FastGenSpeedControl Min, Max; 198 instances in Sea, Submarine, Objects .val/.dat): (0.25, 1.0) x75, (0.15, 0.4) x66, (0.2, 0.5) x27 (U-boats, Flower, trawler), (0.18, 0.5) x15 (Turm*_hd), (0.25, 2.0) x6 and (0.25, 2.5) x2 (PT boats), (0.15, 0.5) x2, (0.3, 1.0) x2 and (0.3, 0.8) x1 (XXI). None has Max <= 2 Min. Speed is the generator's smoothed world velocity (+0xC0), in scene units per second; the knot figures assume about 10 m per unit (EnvSim: z * 8.3333e-5 degrees) and are approximate.

<a id="gc-06"></a>
### GC-06: The sun is slightly too low in summer and too high in winter

- **Verdict:** confirmed
- **Where it shows:** the whole outdoor world (sun position, light level, dawn and dusk), vanilla and GWX, SP and MP, all the time except near the equinoxes.
- **Today (bugged):** the sun's declination is off by up to 0.65 degrees towards the equator (largest at midsummer and midwinter). Summer days are shorter and winter days longer than real: at 50 degrees north by about 8 minutes a day at the solstice (4 minutes at each end), at 60 degrees by about 16 minutes, at 65 degrees by about 33 minutes; near the Arctic Circle the midnight sun can dip below the horizon. Dawn and dusk light, and with it the night conditions the AI uses, shift by the same few minutes.
- **With the fix:** sunrise, sunset and the sun's height match the real astronomy for the date and place.
- **Side effects / risks:** a small shift of when night begins and ends (detection by night, star shells, searchlights, air strikes at night), so a tiny balance change in the direction of realism. In multiplayer both machines should run the same setting, or their light levels differ by a few minutes at dusk. No save impact.
- **Suggested switch:** [Stability] FixSunDeclination=1
- **Developer notes:** SEnvMgr.cpp:984-995 (SunEquatorial returns sin(eps) sin(L)), :1077-1090 (SunHorizontal passes it as dec), :1021-1036 (HorizontalCoords uses tan(dec), sin(dec), cos(dec)). Error delta - sin(delta) = 0.0113 rad at 23.44 degrees. Day-length figures are geometric (altitude 0, no refraction), computed with cos H0 = -tan(lat) tan(dec).

## Sound, cameras, sensors and multiplayer

<a id="mp-25"></a>
### MP-25: Sensor formula divisions can become infinite (detection on/off by accident)

- **Verdict:** milder than the entry (the degenerate cases are not reached with stock data); one plausible trigger exists with the H.sie night-vision option
- **Where it shows:** the detection model of the player's boat and the other units that use CSensorsCtl. Vanilla and GWX data: practically never. Possible with [HSie] NightVisionFix=1 + NightVisionInExe=1 and a low NightVisionFactor, at night.
- **Today (bugged):** with stock data none of the bad cases occurs. Fog: the clear distance is always shorter than the full-fog distance, and since the term only applies beyond the clear distance, equal values would not give 0/0 but a hard visibility edge (nothing seen past it), which is a sensible limit anyway. Aspect: the visible width never drops below the unit's beam (the "minimum width" is the hull box width, never 0), so no target becomes invisible head-on. One case is reachable: the night-vision option shortens only the full-fog distance. With a factor below about 0.25 (if the weather keeps the default fog values, near 0.5 and far 2.0) the full-fog distance falls below the clear distance at night. Then the fog term turns upside down: past the clear distance, the farther a target is, the easier it is to see.
- **With the fix:** no change with stock settings. With the inverted night fog, distant targets in fog are no longer detected better than near ones; the fog edge acts as a hard cut-off instead.
- **Side effects / risks:** none for vanilla/GWX defaults (NightVisionFactor 0.5 keeps the order). Do not "skip the aspect term" when the area is 0: that would make a target easier to see, while today's result (unseen) is the correct limit of a very thin target. Clamp the width instead.
- **Suggested switch:** [Stability] FixSensorDivisions=1
- **Developer notes:** Sensors/Sensors.cpp 476-478 (width clamped to obj+0x124 = CSimUnit box size x; +0x12c = box length; +0x94/+0xac are orientation-matrix entries, not velocity), 632-634 (fog), 655-661 (aspect). g_fSensorLight / g_fSensorMoon are visibility * scene fog start/end (game/scene.h +0x7a8 m_fogAbove.start/.end, set from env fog7a8/fog7ac in scene.cpp:1338), not "light"/"moon". CP_SENSORS_NIGHT_FOG (CPHsieSensors.cpp SensorNightFog) scales only the end value; the ini allows NightVisionFactor 0.2..1. Defaults from EnvSim/Fog.cpp FogTable (near 0.5, far 2.0); I did not check whether per-weather data overrides them. Stock Sensors.cfg: Visual aspect 0.9, Radar aspect 1, Sonar aspect 1, fog factor only for Visual. Range 0 needs two units at the same point; a sweep period of 0 is not in the stock data I looked at.

<a id="mp-26"></a>
### MP-26: Sensor arcs that cross north (0/360) never match

- **Verdict:** milder than the entry (stock data never uses wrapping arcs, so no effect today)
- **Where it shows:** only with modded sensor data (data/Library/Sensors.dat or a mod's equivalent) that writes an arc as e.g. 340..20. Vanilla: no effect. GWX: not checked, presumably split like stock.
- **Today (bugged):** stock data always splits arcs that cross north into two pieces (for example bearings 0..20 plus 340..360, or 0..170 plus 190..360 for the hydrophone's rear blind sector), so every sensor works. A mod that writes one crossing arc gets a sensor that is blind in that whole sector.
- **With the fix:** arcs written as "from > to" are read the way round the dial, as the sweep arc test already does. Split arcs behave exactly as before.
- **Side effects / risks:** none for stock data (the wrap-aware test gives the same result for from <= to, including the end points). Mods that rely on a crossing arc being blind would change, which is unlikely to be intended.
- **Suggested switch:** [Stability] FixSensorArcWrap=1
- **Developer notes:** confirmed Sensors.cpp 556-584 uses Menu/RadioReports.cpp IsAngleOutside (`a >= from && a <= to`); IsAngleBetween (0x490890) wraps only when to < from, otherwise it is the same test. Parsed Sensors.dat: 34 BearingMin/Max pairs, all with from <= to (0/360, 0/20 + 340/360, 0/170 + 190/360, 0/160 + 200/360, 10/150 + 210/350, 0/120 + 240/360, 0/140 + 220/360); ElevationMin/Max 0/180 everywhere. The doc wording in docs/mechanics/sensors.md:109-110 ("outside ... blind arcs") is wrong and should say "inside at least one of the sensor's arcs".

<a id="krn-61"></a>
### KRN-61: Stiebler's smoke / torpedo speech lines fail for voice numbers 10 and above

- **Verdict:** milder than the entry (stock voices are 1 to 9, where it works)
- **Where it shows:** [Stiebler] SmokeOnHorizon / AirTorpedoFido speech, only with crew voice numbers 10-100 (mods that add voice folders). Vanilla data has voice folders 1-9 only (data/Sound/Speech/1..9).
- **Today (bugged):** with stock voices the substitution works: the watch officer says "smoke on the horizon" instead of "ship spotted", and the sonar man warns of an incoming torpedo. With a voice folder of two or more digits the test misses and the normal line plays.
- **With the fix:** the phrase is matched after the voice folder, so voices 10+ get the substituted lines too. A very short phrase name can no longer be read past its end (that part is fixed in both settings).
- **Side effects / risks:** none for stock voices (same result). Needs the substituted files, as today.
- **Suggested switch:** [Stiebler] FixSpeechVoicePrefix=1
- **Developer notes:** SH3Sound/CPSound.cpp 37-58 (`file[2]`, `file + 8`). The prefix comes from LipsSync::Say (LipsSync.cpp:184-190): itoa(variant) + "\" + phrase, variant clamped to 0..100 (else 1); the variant is CCrewFigure::m_index (FIGURE_MSG_INDEX), set from the crew record (SH3/Game.cpp SetupSlot `m_34 = g_crew[..].m_cc`). Note also that the substitute names ("WaO_K_SmokeHorizon", "SoM_K_IncomingTorpedo") are returned without a voice folder, as in Stiebler's cave.

<a id="gd-08"></a>
### GD-08: Interior camera sway may run with unconverted settings

- **Verdict:** unsettled (the code path is confirmed; whether it happens depends on update order at mission start)
- **Where it shows:** interior station cameras that sway with the boat (control room fore/aft, radio room, conning tower, conning-tower periscope view: MechShocksPendulum in data/Library/Cameras.dat). Vanilla and GWX, SP and MP. It happens only if the camera's controllers run before the boat's physics has started (its first update), for example on the first frame of a mission.
- **Today (bugged):** if the case occurs, the sway uses the raw settings: spring 1 instead of 9.81, damping 0.7 instead of 1.4, and the 45 degree limit is read as 45 radians, i.e. no limit. The view then swings more slowly and further, and with no angle limit, for the whole mission. Otherwise the sway is normal.
- **With the fix:** the sway would always use the converted settings (stiffer, better damped, limited to the stock 30-90 degrees).
- **Side effects / risks:** if the bugged case is in fact what players get at every mission start, the fix changes the familiar interior motion in rough seas. That has to be checked in game before the fix is enabled.
- **Suggested switch:** [Stability] FixInteriorSwayInit=0
- **Developer notes:** confirmed camera/CameraBehavior/ElasticPendulum.cpp:204 (early return while CBMech +0x40 is false) and ShocksCollision.cpp:325 (`m_bInit = true` regardless). CBMech is CSimUnitBase (0x2DD74AF8); +0x40 is CSimController::m_bStarted, set on its first Action when Init returns 0 (SH3Sim/Sim.cpp:196-212). Stock values: Elasticity 1, Dumper 0.7/0.8, MaxAngle 45/90/30, Coef 0.5 (the audit's "k 10, damping 0.8" are the class defaults, not the data). Not settled: the order of the camera behaviour Actions vs. the boat sim's first Action.

<a id="gd-12"></a>
### GD-12: Orbiting station camera may start around the wrong point

- **Verdict:** unsettled; probably not triggered with stock data
- **Where it shows:** station cameras that turn around a pivot (AxisRotation with a radius: _Dummy_Cam_InteriorFore and _Dummy_Cam_InteriorAft, radius 0.5 in Cameras.dat), only if the camera is switched on before its controller has run once.
- **Today (bugged):** if it happens, the camera is put about 5 m from its parent's origin instead of its proper place, and that wrong position becomes its pivot for the rest of the mission. Nobody seems to have reported a misplaced control-room view, so in practice the controller probably always runs before the first activation.
- **With the fix:** nothing changes in the normal case. In the rare case the camera starts at its proper place.
- **Side effects / risks:** none in the normal case (the fix only skips the reset before the controller's first run).
- **Suggested switch:** [Stability] FixAxisRotationReset=1
- **Developer notes:** AxisRotation.cpp:272-290 confirmed (m_Tr is identity and m_fRadius unscaled before the first Action, which does `m_fRadius *= 0.1` and `m_Tr = obj->local`). Reset reaches it via the 0xCE48E005 sweep in CameraManager::ActivateCamera (CameraManager.cpp:244-256; AxisRotation is category 1000, so the category-1006 Reset loop does not hit it).

<a id="gd-13"></a>
### GD-13: Camera zoom steps are not limited (field of view could reach zero)

- **Verdict:** milder than the entry: in the shipped game the steps always come in pairs, so the field of view cannot run away
- **Where it shows:** the only sender of these zoom steps is the crew picker: when the mouse starts hovering a selectable crew member in a station view, the camera narrows by one small step, and widens back when the hover ends. Vanilla and GWX. The keyboard and wheel zoom use other messages and are not affected.
- **Today (bugged):** the hover steps alternate (in, out, in, out), so the zoom never builds up and cannot reach 0 or go negative. There is one small real glitch: if you switch stations while a crew member is highlighted, the "widen" step lands on the new station's camera, which then stays one step wider than normal (about 39 to 53 degrees with the stock 39 degree view) until that camera is switched to again.
- **With the fix:** the proposed clamp (tan(fov/2) in 0.05..3) never engages in the stock game, so nothing changes. The station-switch glitch is not fixed by the clamp. That would need the pending step dropped or the picker's hover state reset when the camera changes.
- **Side effects / risks:** none for the clamp.
- **Switch:** [Stability] ClampCameraZoom=1 (no visible effect in stock), and for the hover glitch (2026-11-27, the user: default 1) [Stability] FixCrewHoverZoom=1: Menu/UnitPicker.cpp CUnitPicker::Pick remembers the camera object (camera manager query 0xce48e009) that got the zoom-in step and sends the zoom-out only while that camera is still the active one (a camera switched away from has reset its zoom itself). Off: the original behaviour.
- **Developer notes:** CameraParams.cpp:159-164 (E023 +0.15, E024 -0.15), Action 111-134 (m_fZoom > 0 narrows). The only sender is Menu/UnitPicker.cpp:333 through CGame+0xe4 (m_cameraManager), whose default case broadcasts to the active camera (CameraManager.cpp:357-363); `was != is` makes them alternate. Keyboard zoom: sh3commands CameraCmd.cpp uses 0xce48e020/21/22 (Optical). Activation (E005) and deactivation (E004) set m_fZoom = 0 and restore the saved FOV.

<a id="gd-20"></a>
### GD-20: Wrong or garbage grid-square numbers at the eastern edges of the naval grid

- **Verdict:** confirmed (effect milder: the long strips lie mostly over land)
- **Where it shows:** the naval grid name ("AO 12..") in the map readout and in texts that quote a grid square (contact/radio reports, logs). Vanilla and GWX. It affects thin strips at the edges of some irregular large squares, plus a few wider strips at the eastern end of the grid (about 21-30 degrees East, 45-59 degrees North: mostly inland eastern Europe and the eastern Baltic coast).
- **Today (bugged):** in those strips the square's number is read from beyond its table: a wrong but plausible number from a neighbouring table, a garbage number, or no number. In three of the functions a large garbage value could write past a 5-byte text buffer (not seen, but possible).
- **With the fix:** positions beyond a table give the last valid number (or no number), never garbage; the buffer is made large enough.
- **Side effects / risks:** grid names change only where they were wrong. The patrol-grid community patch features read the same names and are only helped. No save impact.
- **Suggested switch:** [Stability] FixGridSquareNumbers=1
- **Developer notes:** spot-checked BH (AppendSub_499640, called from AppendSub_49ca80 with square - 0x2d): bands A rows 18-23 (n = 93..98) have BH (id 19) from lon -11.3 to -30 (d up to 18.7, step 1.5 -> index 12) and bands B rows 0-2 (n = 99..101) from -6.5 to -30 (index 15), against tables of 4-11 entries. So the audit's computation holds. GetName (0x49f980): lon = -x in degrees West, y in degrees North (120000 map units per degree, docs/mechanics/terrain.md), n = (lat + 38.1) / 0.9. I did not re-check every thin strip or what lies next to each table on the original stack. buf[5] in 0x499280, 0x49a4b0, 0x49aa00 confirmed.

<a id="ge-07"></a>
### GE-07: A sinking ship's propeller keeps sounding on the hydrophone

- **Verdict:** confirmed (the crash/use-after-free part is not reachable with stock data)
- **Where it shows:** hydrophone station, when you listen to a ship as it sinks. Vanilla and GWX, SP and MP. Common: 49 of the 59 stock ship classes (warships and merchants) carry a separate hydrophone propeller sound.
- **Today (bugged):** when a ship starts to go under, its normal hydrophone sounds are replaced by the sinking sound, but its hydrophone propeller loop is cut loose instead of being removed. If you were hearing it at that moment, the propeller keeps turning on the hydrophone at its last volume, from any bearing, until the wreck is removed from the game. If you were not listening to it, it stays silent.
- **With the fix:** the propeller sound of a sinking ship stops when it starts to sink, as the code intends; you hear the sinking noises only.
- **Side effects / risks:** none for balance (an audio cue only). No save impact.
- **Suggested switch:** [Stability] FixSinkingShipHydrophone=1
- **Developer notes:** SdShipCtl.cpp:179-188 confirmed: the test reads FLD(m_pHydro, 0x88) of the freshly created "Sink_hyd" SonarTarget (0 until its first Action), so the "hyd_propeller" SoundSource is never deleted while its SonarTarget is; SonarTarget::Action (SonarCtl.cpp:60-85) is the only thing that calls Play(0) on a loop. The dangling-pointer case needs an AmbientVolume listing "hyd" on the ship: no stock ship .dsd has AmbientVolume (only shells, torpedoes, particles, terrain locations, scene). The NULL+0x88 read needs CreateController("SonarTarget") to fail. Fix: test m_pHydroProp's sound, stop it (Message(1,0,0)) before deleting it, and do the same for the "hyd" sound.

<a id="ge-08"></a>
### GE-08: An escort's sonar pings can go unheard because of escorts that stopped tracking you

- **Verdict:** confirmed (H: the meaning of two of the ranked values is not fully established)
- **Where it shows:** interior and hydrophone, in convoy or hunter-group battles with several escorts that pinged you earlier. Vanilla and GWX, SP and MP.
- **Today (bugged):** the game plays the pings of only the one or two most relevant pinging escorts. Escorts that lose contact keep their last "active, close" ranking, so two such escorts can push the escort that is pinging you right now out of the ranking, and its pings are not played. You can be under active sonar search and not hear it.
- **With the fix:** only escorts that are tracking you now are ranked, so the current pinger is heard.
- **Side effects / risks:** you may hear pings more often in long battles (closer to what the code intends). It is information for the player, but it is not a new mechanic. No save impact.
- **Suggested switch:** [Stability] FixSonarPingRanking=1
- **Developer notes:** SdDetect.cpp:107-148 confirmed: only m_fTimer = 1000 and m_nCount = -1 are reset when tracking stops; m_bActive, m_fSpeed and m_fDist stay. Ranking for an active pinger: another active entry with speed > 0 and a smaller stored distance counts, as does any active entry when our speed <= 0; pings play only with m_nCount <= 1. g_pDetectList keeps every SdDetect for its life (the CListLink from the constructor), so the stale entries stay for the whole engagement. A fix should count only entries with m_nCount >= 0 (tracking this frame) or clear m_bActive/m_fSpeed when tracking stops.

<a id="ge-16"></a>
### GE-16: Degenerate collision faces can let the interior camera pass through walls

- **Verdict:** unsettled (code confirmed; whether stock restriction meshes contain zero-area faces was not checked)
- **Where it shows:** interior camera movement inside the boat (RestrictMovement), near a zero-area face of the room's restriction mesh. Vanilla and GWX.
- **Today (bugged):** if the restriction mesh has a degenerate (zero-area) face nearby, it counts as the closest "hit" with no direction, so the push-back does nothing and the camera can slip through the wall at that place.
- **With the fix:** such faces are ignored and the real walls stop the camera.
- **Side effects / risks:** none expected; camera only, no gameplay or save effect.
- **Suggested switch:** [Stability] FixDegenerateCollisionFaces=1
- **Developer notes:** Utils/Geometry.cpp GetDistance (185-318): for collinear vertices every region projection gives u = 0, so region 0 and |plane . p| = 0 with the zero plane from geom->faces. IntersectSphereMesh (526-562) keeps the smallest distance. I did not parse the interior .dat meshes for zero-area faces; that would settle it.

<a id="ge-17"></a>
### GE-17: Museum / object-view orbit camera may centre on the wrong point

- **Verdict:** milder than the entry (only the museum and object-view cameras use it, and their target always has geometry of its own)
- **Where it shows:** the museum (_Dummy_Cam_Museum1) and the object view (Dummy_Cam_ObjectView1), the only SphericalMove cameras in Cameras.dat. Only for models where a child part's bounding sphere fully contains the main part's sphere and that child is offset or rotated.
- **Today (bugged):** for such a model the orbit centre (and the start distance) is taken from the child part's own frame, so the camera circles a point offset from the model.
- **With the fix:** the centre is computed in the model's frame, so the camera circles the model.
- **Side effects / risks:** none (viewer camera only).
- **Suggested switch:** [Stability] FixOrbitCameraCentre=1
- **Developer notes:** Utils/Geometry.cpp:586-613 confirmed (memcpy of sph instead of the transformed v). Correction: Spherical.cpp:42-52 walks up to the nearest object WITH geometry, so the root's own sphere is merged first (and copying it is correct). The "roots without geometry make it the usual case" remark does not apply to this caller. The other callers (SH3Collisions/Placeholder3.cpp, EnvSim/Placeholder4.cpp) are FITTED link placeholders, not real users.

<a id="ge-18"></a>
### GE-18: Collision box ignores the rotation of rotated sub-parts

- **Verdict:** milder than the entry (the box is used only to keep the free camera out of ships)
- **Where it shows:** the external/free camera close to a ship whose model has sub-parts rotated by angles that are not multiples of 90 degrees. Vanilla and GWX.
- **Today (bugged):** the box around such a part is slightly too small, so the camera can dip into the corners of those parts. Ship-to-ship and weapon collisions do not use this box.
- **With the fix:** the box covers rotated parts fully; the camera is held off them.
- **Side effects / risks:** the camera may be kept a little further from some ships. No gameplay effect.
- **Suggested switch:** [Stability] FixCollisionBoxRotation=1
- **Developer notes:** Geometry.cpp:100-114 confirmed (two corners only; for 90-degree multiples the two opposite corners still bound the box). m_vBox (ColisionableObject.cpp:845) is read only by SH3Collisions/TerrainCollider.cpp:272-276 (the mask-4 ellipsoid push against colisionable objects), and TerrainCollider occurs only in Cameras.dat.

## Moved to category B by the cause review

The category A cause review ([STABILITY_FIXES.md](STABILITY_FIXES.md)) found that these fixes (or part of them) change what a player sees, so they need a switch like the entries above. Their texts are the cause review's, not yet rewritten for players; the switch names and defaults are still to be decided. KRN-70 is new (found during the cause review).

<a id="krn-70"></a>
### KRN-70: A graphics device reset that fails (alt-tab, screen saver) is not retried

- **Verdict:** corrected 2026-11-27 by the category B round: the first version of this entry ("a successful reset quits the game") was wrong
- **Where it shows:** full-screen play, vanilla and GWX: alt-tab out and back in, or anything else that loses the Direct3D device (screen saver, display change, UAC prompt).
- **Today:** when the device is lost, the frame loop waits; once Windows gives the device back, Kernel resets it. A successful reset returns 2, and sh3.exe's `RequestQuit` then refreshes the scene once (it does **not** quit: it sets the scene-dirty and "quit game" flags, which force one scene update, `SetupAllSlots`, the terrain draw lists and `PageInterior::SetupScreens(true)`; the flag is cleared every frame). A **failed** reset is not retried: the game runs on with a device it cannot draw with.
- **With the fix:** a failed reset is retried every 100 ms with the messages pumped (the game waits). If the device is lost again meanwhile it waits again, and the 10 s count restarts. After 10 s of failed resets, or any other device error, the game gives up and closes normally (WM_CLOSE) with a message box. Also: a WM_QUIT taken during the lost-device wait is put back instead of swallowed, and a handled message that closed the engine no longer leads to a call through a NULL device.
- **Side effects / risks:** whether every D3DPOOL_DEFAULT resource is recreated correctly after a reset is unknown on some drivers (KRN-01 lists the known gaps). Needs in-game testing on several drivers; GWX's d3d9 proxy may behave differently.
- **Switch:** `[Stability] FixDeviceResetRetry`, default 0 until tested.
- **Developer notes:** Kernel/OTLENG_dx.CPP RecoverDevice (called from PresentFrame; returns 3 once it gives up, which an original exe ignores), SH3/Main.cpp WinMain (3 -> WM_CLOSE, then the message box once the window is gone). New Kernel imports Sleep, PeekMessageA, PostQuitMessage (allowed in re/tools/check_dll.py). Related: KRN-01, the GetMessage loop that swallows WM_QUIT while the device is lost (GROUNDWORK section 3).

<a id="col-75"></a>
### COL-75: Flag uses the shared flag geometry without a NULL test

- **Verdict:** confirmed (rare) for the NULL part; the "second flag model frozen" part should be B
- **Where it shows:** flags after the root flag geometry was freed while other flags with built draw lists survive, or the first flag to run already having a draw list (shared models), e.g. around mission unload/reload order changes. Not observed in stock play.
- **Today (bugged):** NULL-deref CTD; second flag model frozen (visible, original behaviour). - Fix (A part): `if (g_pFlagGeom && g_nFlagFrame != sObject::sFrame)`, and re-register the root when g_pFlagGeom is NULL (move the `if (!g_pFlagGeom)` root registration out of the draw-list block). Animating more than one flag model is a visible change and belongs to a B entry.
- **Developer notes:** Flag::Action (SH3Controllers/Flag.cpp:20-97) sets g_pFlagGeom only inside `if (!g->_unk_0xa0)` (the first flag whose geometry has no draw list) by linking the root geometry into the `g_pFlagGeom` list head (`root->Link((sAutoList **)&g_pFlagGeom)`), then calls `g_pFlagGeom->Action(dt)` unconditionally. When that root geometry is freed its sAutoList unlink sets the head to its next (NULL), and a flag whose geometry already has a draw list (created by an earlier flag over the same source) never re-enters the block: NULL virtual call. Only one root is ever stored, so flags over a second, different root geometry are never animated.
- **Suggested switch:** to decide (the category A part of the fix ships without a switch, see STABILITY_FIXES.md)

<a id="col-77"></a>
### COL-77: WaterInteraction: NULL parent paths and an inconsistent crossing height

- **Verdict:** confirmed (the NULL part is latent); the Depth part should be B (as the entry says)
- **Where it shows:** NULL part: shells, depth charges or debris with WaterInteraction outside a sector hierarchy or detached from their parent; in stock play these objects live under sectors, so not observed. Depth part: an object with Depth != 0 that alternates between moved and unmoved frames.
- **Today (bugged):** NULL-deref CTD (latent); spurious splash clones and early self-deletion (visible, B). - Fix (A part): return when obj->parent is NULL; when no sector ancestor exists use the object's own parent for the clone (or skip the clone); skip when Clone() returns NULL. The Depth consistency fix goes to a B entry with a switch.
- **Developer notes:** WaterInteraction::Action (SH3Controllers/WaterInteraction.cpp:33-66): `obj->parent->world.flag` / `obj->parent->world.m` (:41-43) and `obj->parent->RemoveChild` (:63) have no parent test; with WorldLink, `while (m_bWorldLink && p->parent && !p->parent->IsKindOf(9)) p = p->parent; o->ChangeParent(p->parent, false);` leaves the clone parentless when no ancestor is a sector, and `VectorInverseTransform(o->local.t, o->parent->world, ...)` dereferences NULL; the Clone() result `o` is not tested. Separately, y is `world height - m_fDepth` on the recompute path but the plain world height on the other path, so `y * m_fLastY < 0` can flip without a real crossing when Depth != 0.
- **Suggested switch:** to decide (the category A part of the fix ships without a switch, see STABILITY_FIXES.md)

<a id="col-78"></a>
### COL-78: WaterReflection frustum walk and stage-2 texture reset

- **Verdict:** confirmed (latent) for the walk; the texture part should be B (as the entry says)
- **Where it shows:** walk: a reflected object (FrustumTest set) outside a sector hierarchy; stock reflected objects are under sectors. Texture: an object with both ClipPlane and WaterReflection (visible effect, B).
- **Today (bugged):** NULL-deref CTD (latent); lost clipping (visible). - Fix (A part): stop the walk at NULL (`while (*p && !(*p)->IsKindOf(9))`) and treat "no sector" as visible. The texture restore is B.
- **Developer notes:** WaterReflection::Action (SH3Controllers/WaterReflection.cpp:68-70): `for (sObject **p = &obj->parent; !(*p)->IsKindOf(9); p = &obj->parent) obj = *p;` dereferences NULL when no ancestor is of kind 9. AfterRender (:80-89) clears `textures[2]` and `_unk_0xa7` on every material of the object after a reflection pass, also removing a stage-2 texture another controller installed (ClipPlane).
- **Suggested switch:** to decide (the category A part of the fix ships without a switch, see STABILITY_FIXES.md)

<a id="col-96"></a>
### COL-96: ExtAnim name handling and links

- **Verdict:** confirmed for the NULL tests and the dangling links; the zero-range part should be B
- **Where it shows:** incomplete MngExtAnim/ExtAnimCtl data (mods); MinValue == MaxValue on a MngExtAnim; deletion of a part carrying an ExtAnimCtl while its MngExtAnim lives (a destroyed gun part removed as debris while the mount survives: plausible with the stock Damage_* gun libraries, not verified).
- **Today (bugged):** NULL-deref CTD at the first sweep or when cloning; frozen/NaN instrument or gun animation for an empty range; use-after-free (CTD) for a deleted linked controller. - Fix (A part): test both names in the sweep and the copy constructor (copy NULL as NULL); hold the linked controllers through sAutoPointers (or have ~ExtAnimCtl unregister) and skip dead links in SetValue. The empty-range default changes what the player sees for such data and belongs in B.
- **Developer notes:** MngExtAnim::Message EXTANIM_SWEEP (anim/ExtAnim.cpp:313) does `strcmp(m_ppNames[i], ctl->m_pszAnimName)` with either pointer possibly NULL (CAllocStrProp leaves NULL for an empty value); the copy constructor (:171-189) does `strlen(other.m_ppNames[i])` on a NULL entry; MngExtAnim::SetValue (:340-356) divides by `m_fMax - m_fMin` with no empty-range default (ExtAnimCtl has `if (m_fMin == m_fMax) m_fMax = m_fMin + 10.0f;`), giving NaN for every linked controller (ExtAnimCtl::SetValue's clamps do not catch NaN); ExtAnimLink (ExtAnim.h:81-85) holds raw ExtAnimCtl pointers, so a deleted ExtAnimCtl is still called by SetValue.
- **Suggested switch:** to decide (the category A part of the fix ships without a switch, see STABILITY_FIXES.md)

<a id="sim-207"></a>
### SIM-207: CMsgList::Insert decrements m_count twice: message nodes leak and survive a reload

- **Verdict:** should be B
- **Where it shows:** stock: any message category that ever holds more than 20 queued messages; then later messages whose id matches a hidden node are swallowed for the rest of the session, and after a load (ResetMessages -> RemoveAll) the hidden nodes survive.
- **Today (bugged):** small leak (one CMsgRecord per two overflows) and crew/radio messages that silently stop appearing.
- **With the fix:** drop the extra `m_count--` and let RemoveAll/~CMsgList free nodes until m_head is 0. This makes swallowed messages appear again, which players notice, so it needs the category-B treatment (switch). The leak-only part (free all nodes in ~CMsgList at teardown) is pure A.
- **Developer notes:** `if (++m_count > 20) { RemoveAt(m_count - 1); m_count--; }` (game/gameinfo.cpp:2153-2156) while RemoveAt already decrements: after the first overflow the list holds one node more than m_count, and the gap grows by one per two further overflows. RemoveAll (`for (i = m_count - 1; i >= 0; i--) RemoveAt(i)`, :2229) and ~CMsgList free only m_count nodes. The hidden tail nodes are never shown or timed out (GetActive stops at m_count), but Insert's same-id scan walks them and merges a new message with a hidden node (`delete rec; return;`).
- **Suggested switch:** to decide (the category A part of the fix ships without a switch, see STABILITY_FIXES.md)

<a id="sh3a-31"></a>
### SH3A-31: Media keys 0xB0 / 0xB1 land in the mouse-look slots of keys[]

- **Verdict:** should be B
- **Where it shows:** pressing Next Track / Previous Track on a keyboard with media keys while the mouse is not captured. The reader is now established: stock Commands_en.cfg binds 0xb0 to To_right / To_right_fast / To_right_slow (Cmd83-85) and Strafe_right (Cmd98-99), and 0xb1 to To_down (Cmd89-91) and Strafe_down (Cmd102-103), contexts 1,2,3,5,6,9 (camera / periscope / binoculars / free camera).
- **Today (bugged):** while the media key is held the view (camera, periscope, UZO, binoculars) turns right or down as if the mouse moved; it stops on key-up. With the mouse captured the slot is overwritten each frame, so nothing happens. No crash.
- **With the fix:** in MainWndProc ignore WM_KEYDOWN/WM_KEYUP for VK_MEDIA_NEXT_TRACK / VK_MEDIA_PREV_TRACK (they cannot be real game keys because the slots are synthetic). This removes a player-visible (if unintended) input effect, so it belongs to category B with a switch or at least a behaviour note.
- **Developer notes:** `MainWndProc` (0x00401830) stores every WM_KEYDOWN/WM_SYSKEYDOWN as `g_GameInput.SetKey(wParam, 1.0f)`. `keys[0xb0]` / `keys[0xb1]` are the synthetic mouse-look deltas written by `CGameInput::Update` (input.cpp:213-214) only while the mouse is captured, but 0xB0 / 0xB1 are also VK_MEDIA_NEXT_TRACK / VK_MEDIA_PREV_TRACK, which Windows delivers as WM_KEYDOWN before generating WM_APPCOMMAND.
- **Suggested switch:** to decide (the category A part of the fix ships without a switch, see STABILITY_FIXES.md)

<a id="sh3a-47"></a>
### SH3A-47: Barracks pool list views index m_614[32] and the pool arrays past their ends

- **Verdict:** should be B (UI only, and it shows in normal play)
- **Where it shows:** more than ~23 officer candidates in the pool and scrolling down/up (officers returned to the pool, long careers). Normal play, uncommon.
- **Today (bugged):** grade badges / progress bars of the pool list are hidden, shown or moved wrongly; wrong grade frame for list B from stale records. No memory corruption (the aliased slots hold valid pointers), no crash.
- **With the fix:** bound the loops by `min(n - m_1330[0], 32 - m_1330[0])` and the pool reads by the list size. Because the glitch is visible today, the fix changes what the player sees (correct list), so it belongs with the UI fixes of category B (SH3A-48).
- **Developer notes:** `m_614[32]` (+0x614) is followed by `m_694[32]` (+0x694). `PoolPageUp` (0x00426e20) and the others index `m_614[m_1330[0] + i]` with i up to 20 (PoolPageUp's 12..20 loop), so with a scroll origin above 11 the indices 32..40 address `m_694[0..8]` (valid MenuStatBmpArray pointers) and change their state / frame / position. `UpdateSlider` (0x00417210) reads `g_CrewPools[sel].e[m_1330[list] + b + k]` with b = 32 / 62, past pool list A/B, into the next pool's records (read only).
- **Suggested switch:** to decide (the category A part of the fix ships without a switch, see STABILITY_FIXES.md)

<a id="k-controllers"></a>
### K-Controllers: missing interpolation cases, NaN from equal values, wrong sub-controller, `y + w`

- **Verdict:** should be B (no crash; the NaN case is harmless in effect)
- **Where it shows:** (1) tracks exported with step/mode-3 interpolation; (2) a float-array animation (vertex/UV) whose selected values are all equal in the reset frame; (3) Transform3D controllers with two sub-controllers; (4) SetSwapTarget/SetSwapSource with a source/target type that uses the rect (no caller in our sources; SH3Collisions imports both, Placeholder1.cpp, no call seen).
- **Today (bugged):** (1) the animated value stays at its previous value (a step track that does not step); (2) none: with scale 0 the decoded value is `mid + short * 0 = mid` whatever the short is (the x87 store of NaN gives 0x8000), so the result is correct; (3) the looping/end behaviour of the wrong sub-controller (visible animation difference, not a crash); (4) a wrong present rectangle (visible).
- **With the fix:** (2) guard `hi == lo` (store 0, inv 0) for tidiness, no visible change. (1), (3), (4) change visible animation/presentation for data that uses them: put them behind a [Stability]/[Display] switch default off, or leave them, after checking whether stock data uses step/mode-3 tracks and two-sub Transform3D controllers.
- **Developer notes:** Kernel/Kernel.cpp: (1) sFloatController/sVectorController::ComputeValue have no case for interpolation modes 1 (step) and 3: the target is not written and the function returns true (Bezier with 2 keys falls back to linear). (2) sFloatArrayController::Reset (0x10005ab0, Kernel.cpp:843): when all selected values are equal, `scale = (hi - lo) / 65534 = 0`, `inv = 1 / 0 = +inf`, `(v - mid) * inv` = 0 * inf = NaN, stored as a short. (3) sTransform3DController::Action sets `self` on the second sub-controller when there is one, else on the first. (4) OTLENG_dx.CPP SetSwapTarget/SetSwapSource: `SetRect(&rect, x, y, w + x, y + w)`: the bottom uses w instead of h.
- **Suggested switch:** to decide (the category A part of the fix ships without a switch, see STABILITY_FIXES.md)

<a id="mp-20"></a>
### MP-20: A message bigger than the 1 KB send stream is silently dropped

- **Verdict:** confirmed (category A in STABILITY_FIXES.md; listed here because its fix changes saves and has its own switch, 2026-11-27)
- **Where it shows:** in-mission saves (single player and multiplayer) and multiplayer sessions: an object whose message (an InstantSave state with long lists, or a network update) is larger than about 1 KB. The known large message types split themselves; which others can get that large is not known.
- **Today:** the message is dropped without a word; the object's state is missing from the save and it reloads without it. MPStability.log reports each drop (`MP-20` lines).
- **With the fix:** such a message (up to 0xE00 = 3584 bytes) is sent as a packet of its own with an extended length: the wire header's 10-bit length field holds 0x3FF, a value the original format never uses, and a 16-bit length follows. Bigger ones are still dropped and reported.
- **Side effects / risks:** **save compatibility**: a save that contains such a message cannot be read by the original game, by GWX's exe, or by this build with `Enabled=0` (they take 0x3FF as the length and lose the rest of that packet). This build reads it with the switch off as long as `Enabled=1`. Multiplayer: every player must use the same value (an original peer misreads the packet).
- **Switch:** `[Stability] FixLargeMessages`, default 0 (the user, 2026-11-27).
- **Developer notes:** MessageNet/Message.cpp StabSendLarge (called from CMessenger::Send's second-pass failure), the reader in CMessenger::Update; Multiplayer/Replay.cpp CReplayMux::Write (the mux splits packets by message, so it reads the escape too). Limit 0xE00: the mux copies a packet into 0x1000-byte streams and a network packet is at most 0x1000 bytes.

<a id="mp-13"></a>
### MP-13: Messages dispatched during the save window go into the `.isf` and are missing from save.tmp

- **Verdict:** milder than the entry (category A in STABILITY_FIXES.md; listed here because its fix changes what a save contains, 2026-11-27)
- **Where it shows:** in-mission saves. While CPageModeC::Load writes the save, the save writer points at the save's `.isf`; MessageNet's Update calls then send every message, not only the InstantSave ones.
- **Today:** a message a handler posts in reaction to a message delivered during the save, and (multiplayer) a network packet received then, are recorded in this save's `.isf` instead of the running log, so a later save lacks them (state drift after save, play, save, load). None is known to occur; MPStability.log reports it (`MP-13` lines).
- **With the fix:** while the save is written, MessageNet holds back remote messages posted from inside Update and does not read the network; when the save is done they are queued and go to the running log with the next Update, at the same game time (the clock does not move during a save).
- **Side effects / risks:** **save compatibility**: the save format is unchanged, but messages end up in other files of the save set than the original game puts them; not tested with the original game, so treat such saves as not save-compatible until tested. Local follow-up messages are delivered one Update later (same game time).
- **Switch:** `[Stability] FixSaveWindowMessages`, default 0 (the user, 2026-11-27).
- **Developer notes:** MessageNet/Message.cpp (GetStat 0x1301 / 0x1300 open and close the window; Post holds, Update skips Receive, CancelMessage and Reset know the held list); Multiplayer/PageModes.cpp CPageModeC::Load opens it after switching the writer to the `.isf` and closes it after the InstantSave loop. An original MessageNet answers 0 to both GetStat values (no effect).

<a id="col-95"></a>
### COL-95: All searchlights light the water with the first searchlight's falloff

- **Verdict:** confirmed; visible with GWX (moved back to category B by the fix round, 2026-11-27)
- **Where it shows:** GWX (and other mods) whose searchlights have different settings: Search_Lights2.dat, Search_Lights.dat, NSHs.dat, ALAS_USNKShip.dat use Range 100 to 500, A 4 or 5, B 1 or 1.2 (e.g. 200/5/1, 280/5/1, 200/4/1.2, 500/4/1.2). Stock 1.4b uses 200/5/1 for every searchlight, so nothing changes there.
- **Today (bugged):** the lit patch a searchlight draws on the water fades with distance by a curve baked into one shared texture, built by whichever searchlight initialises first, from its own settings. Every other searchlight reads that curve over its own range. Example: if a 200 m light (A 5, B 1) came first, a 500 m light (A 4, B 1.2) shows about 0.20 instead of 0.063 at 50 m and 0.048 instead of 0.013 at 250 m: its far patch is about three times too bright; the other way round the 200 m lights are about three times too dim. Which light comes first depends on spawn order, so the look can change from mission to mission. Only the water patch is affected; each light's cone lighting of ships and objects uses its own settings.
- **With the fix:** every searchlight's water patch follows its own Range / A / B (one curve per set of settings), as the mod's data specifies; GWX searchlights would look different from what GWX players are used to.
- **Suggested switch:** `[Stability] FixSearchlightFalloff`, default 0 (a visual change for GWX; no effect in stock).
- **Developer notes:** SH3Controllers/SearchLightEffect.cpp:112-129: the "LightAtenuation" ramp, v(i) = 1 / (1 + i * (B * Range / A) / 128), is created once into the shared g_pSpotTexture material; `m_Spot[i].su = t / m_fRange` (:188) reads it per light. Fix: one ramp texture per distinct B * Range / A (named after it), or the attenuation through the texture coordinate.

<a id="col-86"></a>
### COL-86: Lookouts ignore a contact exactly dead ahead

- **Verdict:** confirmed; the fix changes stock behaviour (moved back to category B by the fix round, 2026-11-27)
- **Where it shows:** a contact at a bearing of exactly 0 is very rare, but the fix's test also catches a lookout returning to a rest heading of exactly 0 (straight ahead), which is common.
- **Today (bugged):** a target bearing of 0 is treated as "no target". When a lookout whose rest heading is straight ahead is told to return to rest, his target becomes 0, so he keeps sweeping his sector and stays "watching".
- **With the fix (as proposed):** he would turn to 0 and end his watch (no longer counted as watching), a visible change in every stock boat.
- **Suggested switch:** `[Stability] FixLookoutDeadAhead`, default 0; a correct fix needs a separate "no target" marker instead of testing the bearing (then only the true dead-ahead contact changes).
- **Developer notes:** SH3Controllers/WatchMan.cpp:293/311 (`m_fTarget > 0.0f`); RotateToRest sets m_fTarget = m_fRest, and m_fRest is exactly 0 for an unrotated chain (ToRadAngles). Round 1 report P7.

<a id="krn-30"></a>
### KRN-30: State-machine "is variable between" test only fires at or above the upper bound

- **Verdict:** confirmed; no effect in stock data, a behaviour change for mods (category B)
- **Where it shows:** only mods whose crew/animation state machines use IsGlobalVarBetween or IsLocalVarBetween. Vanilla data uses none of the variable actions (they appear only in StateMachineCtl.act itself). GWX data not checked.
- **Today (bugged):** a condition "variable between A and B" is true only when the value is at or above the larger of A and B, so branches meant for the range run at the wrong time or never.
- **With the fix:** the test means what its name says (A <= value <= B).
- **Suggested switch:** `[Stability] FixStateMachineVarBetween`, default 0 (no vanilla effect, and mods may rely on the old meaning).
- **Developer notes:** Utils/VarSet.cpp:53-60 `lo <= v && v >= hi` (the source comment already says so); callers StateMachineCtl/VarActions.cpp:52 and :95.

## Kept as is: not a bug, or probably intended

These stay unchanged. They are listed so that the documentation can answer "is this a bug?".

<a id="sh3a-24"></a>
### SH3A-24: Boat change to type II / XXI moves the officer of post 10 into a free officer post

- **Verdict:** not a bug
- **Where it shows:** Changing boats to type II or type XXI in a career (vanilla and GWX).
- **Today (bugged):** Nothing harmful. The game moves the officer of post 10 (a post these boats do not have) into the first empty officer post the boat does have.
- **With the fix:** (no fix needed)
- **Suggested switch:** none (drop the [HSie] FixRecord1Swap key)
- **Developer notes:** CampaignUtils.cpp ArrangeCrewForSide: the swap condition is QUOTAZ(s12, r, 0) = g_crewSlotPos[side][r].x (the officer count per category). g_crewSlotPosDefault (gameinfo.cpp, copied at init and never changed) has x = 0 for category 1 on all four sides, and for category 8 (post 10) on sides 0 and 3. So i = 1 never qualifies, and the loop re-packs post 10's officer: the first swap moves him, later swaps exchange empty records. The entry's premise (record 1 swapped with record 10) is wrong.

<a id="sh3b-07"></a>
### SH3B-07: Load-career page awards (no real error)

- **Verdict:** not a bug
- **Where it shows:** Load career page > Awards; vanilla and GWX; single player.
- **Today (bugged):** nothing wrong is visible. The page loads the medals of the last completed patrol, which is what it means to do.
- **With the fix:** no visible change.
- **Suggested switch:** none (code clean-up only)
- **Developer notes:** FillList does SetSelection(m_curPatrol - 1) and then uses m_list->m_sel as the patrol index. SetSelection stores the number unchanged (menucontrols.cpp:3032), so sel == m_curPatrol - 1 = the last completed patrol, the intended record. The list row with that number is a different row, but only the number is used. ResetAlpha then selects the last row anyway. Also, the Awards page (PageAwards.cpp:69-101) rebuilds the medals from every patrol record up to the current one and only uses g_PlayerMedals as a fallback, so even a wrong copy would hardly show.

<a id="sh3b-24"></a>
### SH3B-24: Knight's Cross transfer exemption (slot count harmless; the exemption never works)

- **Verdict:** not a bug
- **Where it shows:** Logs > Transfer; vanilla and GWX; career.
- **Today (bugged):** the 9-of-10 slot loop changes nothing: the tenth medal slot can only hold the "4 patrols, no damage, no losses" medal. A different problem is real: the medal exemption ("holders of this medal may always transfer") never applies, because the code compares the medal number with a text-string number (string 335, "Knights Cross Oak Leaves and Swords") that no medal number can equal.
- **With the fix:** extending the loop to 10 slots has no visible effect.
- **Suggested switch:** none for the slot count. If wanted, a separate [Stability] TransferMedalExemption=0 for the exemption.
- **Developer notes:** medal values are 1..10 (CGameInfo::PlayerAwardMedals, gameinfo.cpp:3058-3121: slots 0..6 = 4..10 by renown, slot 7 = 1, slot 8 = 2, slot 9 = 3). PageTransfer.cpp:71 tests == 0x14f (335). Menu string 335 = "Knights Cross Oak Leaves and Swords", and medal value 8 has label 0x6c6 + 8 = 1742 "Knight's Cross With Oak Leaves And Swords". So the intent was most likely "value 8"; only rank 13 and the normal transfer rules allow transfers today.

<a id="sh3b-51"></a>
### SH3B-51: Radio message list (no mismatch possible)

- **Verdict:** not a bug
- **Where it shows:** radio messages page; vanilla and GWX.
- **Today (bugged):** nothing wrong. Every entry of both radio logs passes the list's filter, so rows and messages always match.
- **With the fix:** no change.
- **Suggested switch:** none
- **Developer notes:** the only entries ever added to these logbooks are CLogText (RadioReports.cpp:449, 859, 956; CPStieblerCmd uses the same ShowRadioMessage), and Logging Load only creates LOG_TEXT. CLogText::IsKindOf(0) returns true (Logging.h:35), so IsValid(0) is always true and the filtered and unfiltered indexes agree.

<a id="ui-17"></a>
### UI-17: Periscope speed measurement across north (no error)

- **Verdict:** not a bug
- **Where it shows:** manual targeting, timing a target's speed while its bearing passes 0/360; vanilla and GWX.
- **Today (bugged):** the speed result is right. The unwrapped bearing change is off by exactly 360 degrees, and the formula only uses sine and cosine, which give the same values.
- **With the fix:** no change.
- **Suggested switch:** none
- **Developer notes:** CanZoomOut PeriscopeView.cpp:834-845: b enters only through cos(b) and sin(c - b) (both 2*pi periodic); the guard fabs(c - b) > 0.0001 is shifted by 2*pi, but that only differs in the degenerate case (c - b within 0.0001 rad of 0), where the result is meaningless either way.

<a id="ui-28"></a>
### UI-28: Patrol log port name at mission start (indexes are right)

- **Verdict:** not a bug
- **Where it shows:** patrol log entry at mission start; vanilla and GWX; career.
- **Today (bugged):** the right port is named. After docking at a foreign base the previous patrol's record holds the port name, which is exactly the record read.
- **With the fix:** no change.
- **Suggested switch:** none
- **Developer notes:** PageFinal.cpp:265-278 writes the foreign port into the just-finished patrol's record (REC.m_portName) and sets m_base = -1. UpdateCareerStatus (CareerUtils.cpp:1030-1037) uses the same [cur - 1] record for m_base == -1. A new career sets m_base = 0 (PageCareerMain.cpp:339), so m_base == -1 with patrol 0 does not occur in normal play.

<a id="ui-47"></a>
### UI-47: Dials: wire-guided lamp (works) and tube loops

- **Verdict:** not a bug
- **Where it shows:** TDC / attack-map dials at sea; vanilla and GWX.
- **Today (bugged):** the lamp for a pattern-running torpedo with automatic speed works. "Tube -1" means "the first selected tube" to the routine it calls, which is exactly the tube the dead selection loop was meant to find. No stock or GWX player boat has more than 6 tubes, so the unbounded loops stay in range.
- **With the fix:** no visible change; mod boats with 7+ tubes would no longer overwrite other dial values.
- **Suggested switch:** none (the 7+ tube bound is category A)
- **Developer notes:** CTDC::GetTorpedo(-1) -> GetNextTube(-1) = the first tube set in m_nSelected (MisTDC.cpp:127-133, 384). CTDC::IsWireGuided(t) is the pattern-torpedo class test 0xb383d103 (the same class whose run length / legs fill values 20..23). Tube counts: VII 5, IX 6, XXI 6, II 3.

<a id="mis-75"></a>
### MIS-75: Deck gun and flak accuracy settings swapped?

- **Verdict:** not a bug (our field names were swapped; the code uses the right values)
- **Where it shows:** Nowhere.
- **Today (bugged):** Nothing wrong. The deck gun's aim error uses the deck gun crew's efficiency and the flak's aim error uses the flak crew's efficiency, as intended.
- **With the fix:** No gameplay change; rename the fields in the source.
- **Suggested switch:** none (rename m_fAAAccuracy/m_fGunAccuracy)
- **Developer notes:** The struct at m_pSim+0x83c is CGameInfo (scene.h:175), not a realism-settings block. +0x98/+0x9c are CCareer::m_74[9] and m_74[10] (float m_74[12] at +0x74, GameShared.h:327), the crew skill fractions per compartment from the barracks (PageBarracks.cpp UpdateRankSkill: GetSkill(k, &m_74[k])). Basic.cfg: Comp9 = DeckGun, Comp10 = FlakGun, and index 9 is computed only for boat types with a deck gun (g_CampaignMode 1/2). CrewAI.cpp:1262-1273 therefore loads m_fb0 = +0x9c = flak efficiency (used by RandomizeAimError, AA) and m_fb4 = +0x98 = deck-gun efficiency (used by ComputeDeckGunAim), both clamped to >= 0.5. Rename SSimSettings (CrewAI.cpp:1244) fields: +0x98 deck-gun crew efficiency, +0x9c flak crew efficiency. Note also that the CGunCrewTask::Update comment "from the realism settings" is wrong.

<a id="gc-01"></a>
### GC-01: Single-player weather follows the season, not the mission's variation settings

- **Verdict:** probably intended (probably intended)
- **Where it shows:** every single mission and every career patrol, vanilla and GWX (UseCotrollersWeatherData is false in stock); the host in multiplayer.
- **Today (bugged):** the mission file decides the weather you see when the mission starts: cloud type, rain (only under rain clouds), fog (clamped to what the clouds allow, heavy while raining) and the wind speed and direction. From the first frame on, however, the game replaces the mission's "how much may it change" settings and change interval by seasonal ones: full variation for wind, clouds, rain and fog; a change every 96 hours in midwinter down to about 10 hours in midsummer (5 hours minimum, less seasonal near the equator); wind between 0.45 and 15 m/s (at least 7.5 m/s beyond 60 degrees latitude); and lightning in rain only in the summer half of the year. So a single mission authored as "no change" still changes. This is not a single-player slip, though: the stock career patrol files have all variation settings at 0 (and clear sky, no fog, 5 m/s wind), so without this seasonal override the career weather would never change at all, and lightning would never appear in single player. The "every frame" part is invisible: the result only depends on the date and position.
- **With the fix:** as proposed in the entry (seasonal weather only in multiplayer), career weather would stay clear and calm for the whole patrol and storms/lightning would disappear from single player. That fix must not be made. A narrow variant could honour the mission's variation and interval in single missions only (not the career), keeping the seasonal storm factor for lightning.
- **Suggested switch:** none (kept as is; at most a later opt-in for hand-made single missions)
- **Developer notes:** m_bMaster = IsServer() || !GetMode(): true in SP (SEnvMgr.cpp:2439); the 1e38 reset before the distance test (:2482-2507) makes RandomWeather (:1648-1700) run every frame. Start weather: SEnvMgr Init (:2349-2400) reads root+0x7E4 (CGameSim::m_mission) Clouds / Precip / Fog / WindHeading / WindSpeed before the first Animate, sets m_fWeatherTimer = 0, m_f3d8 = 0, min/max wind 0.45/15; the mission's m_nClouds/m_nPrecipitation are only read there, so the overwrite does not touch the starting weather of the running mission. Lightning: Update (:2105) needs m_f3d8 > 0.5, and m_f3d8 is only set by RandomWeather (w = season position, > 0.5 roughly April-September in the north). Stock data: Campaign_RND/SCR/LND.mis: Fog 0, Clouds 0, Precip 0, all *Rand 0, WindSpeed 5, WindHeading 0, WeatherRndInterval 5; career patrols (gameinfo.cpp:2038-2048) take them unchanged (no code writes the weather fields except the quick-mission generator). Single missions use *Rand 0-2 and intervals 2-8 h (e.g. Bismarck CloudsRand 2, Narvik all 0). Open question: CMission::Save writes Clouds/CloudsRand/WeatherRndInterval etc. from this same object, so if the save writer (.msf, not in this tree) uses it, a loaded save would start with the seasonal cloud/rain level rather than the weather that was on screen; not verified. docs/mechanics/envsim.md and PLAYER_GUIDE.md call the seasonal weather multiplayer-only: wrong for SP too.

<a id="ge-10"></a>
### GE-10: No rain-on-deck sound for the player's boat

- **Verdict:** not a bug (unfinished feature with no data behind it)
- **Where it shows:** surfaced in rain. Vanilla and GWX.
- **Today (bugged):** the boat's own rain slot is never filled, so it stays silent. Rain is still heard, through the general ambient rain sounds (Ambient.Rain / Ambient.RainLocal).
- **With the fix:** adding a name to the lookup table does nothing with stock data: no submarine model has a rain sound source (stock U-boat sounds are DiveIn, ToSurface, WaveLap, SplashWave, DieselEx, DieselUw, ElectricEx, Propeller, Shipwake, TorpDoor1/2). It would need a new sound in the boat models.
- **Suggested switch:** none (a feature for a later sound mod, not a fix).
- **Developer notes:** SdSubCtl.cpp:150-163 (no index 9), 247-256 (slot 9 switched with the Sky rain flag). Checked the strings of data/Submarine/NSS_Uboat7b/*.dsd and the sound library (Sh3.sdl: only Ambient.Rain, Ambient.RainLocal).

<a id="ge-25"></a>
### GE-25: 16-bit TGA textures lose their transparency

- **Verdict:** kept as is: the "fix" would break textures (fix round, 2026-11-27)
- **Where it shows:** the TGA reader ignores the 1555 alpha bit of 16-bit TGA images.
- **Today:** 16-bit TGA textures loaded through this reader are opaque.
- **Why kept:** the reader is not only Caustics' (the review's assumption): sTexture::Load (Kernel/TEXMGR_dx.CPP:179, DataFormat 2, format 0) uses its 32-bit output with alpha for 16-bit TGA textures. Taking bit 15 as alpha would make every 16-bit TGA texture whose attribute bit is 0 fully transparent, which is most of them.
- **Developer notes:** Kernel/tga.cpp:207-212. Round 1 report P5.

## Not visible to players (moved to category A)

Real defects that stock data never shows, or whose effect cannot be seen. They are fixed without an ini switch, like the other category A fixes (some only matter with mods).

<a id="sh3b-16"></a>
### SH3B-16: Museum crash for a nation without ships

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Museum, choosing a nation; mods only; single player.
- **Today (bugged):** with stock and GWX data nothing happens. Every nation in both rosters has warships or merchants, so the first category is always one the class list can show, and the class list and the category highlight agree. A mod nation with only aircraft (or only U-boats) would crash the game when chosen.
- **With the fix:** such a mod nation shows its first category correctly instead of crashing.
- **Suggested switch:** none (category A crash guard)
- **Developer notes:** checked all 21 stock and 46 GWX Roster nations: each has list-0 units (types 0..13 or 100..104). FillCategories adds list 0's categories first and sets m_subs to match the first one added, and m_category = 0 then matches the first category line, so the "class list shows list 0 while another category is highlighted" case cannot happen when list 0 has matching units. The crash needs list 0 to be empty (FillYears/ShowUnit read m_items[0]).

<a id="sh3b-23"></a>
### SH3B-23: Transfer writes the wrong departure point (overwritten before use)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Logs > Transfer; vanilla and GWX; career.
- **Today (bugged):** nothing visible. The departure point written by the transfer is wrong, but the patrol start recomputes it from the new home base before it is used or shown.
- **With the fix:** no visible change.
- **Suggested switch:** none (category A data clean-up)
- **Developer notes:** transfer sets m_base to the new flotilla base (never -1). "Start patrol" (PageCareerMenu.cpp:102) calls LoadPlayerSubmarine, which for m_base != -1 sets m_1d9e50/m_departurePointLat from the flotilla table (CampaignUtils.cpp:458-464) and writes the player sub's DeparturePointLong/Lat from the base unit in Campaign_LND.mis. UpdateCareerStatus (the patrol description and record) runs after that (PageCampaign UpdateDescription). Index detail: m_departurePoint[j][k] reads Long[j*10+k], so the stored value is Long[1] for period 0, Lat[1] for period 1, and data past the Lat array for later periods.

<a id="sh3b-31"></a>
### SH3B-31: Loading a torpedo into an empty slot (not reachable with stock data)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** U-boat page > torpedo tab; mods only (a loadout table that leaves a slot empty); career.
- **Today (bugged):** with stock and GWX tables every slot of the port loadout holds a torpedo, so an empty slot cannot be selected in port and nothing happens. With a mod table that leaves a slot empty, the stock list could gain a bogus line and the price would be garbage.
- **With the fix:** an empty slot no longer returns a torpedo to the stock.
- **Suggested switch:** none (category A guard)
- **Developer notes:** the port room is built from the SUBMARINE_AMMO tables (UpdateRoom; the page's OnClose resets m_8c8, so it is rebuilt after a mission). All slot keys are present and none is 13 or -1 in stock or GWX Basic.cfg for every row used (script audit/beh2/keys.py; only GWX XXI's 1946 row is missing keys, never used). The in-port drag code only swaps, so it cannot create empties. The at-sea code that clears an empty selection (Action :1009-1036) is inside TorpInGame(). A missing key would give -1 (not 13) and then read m_torpInfo[-1].

<a id="sh3b-35"></a>
### SH3B-35: Snorkel group and first coating group share one list (no visible effect)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** U-boat page, equipment / coatings tabs; vanilla and GWX.
- **Today (bugged):** nothing visible was found. Every tab change empties all equipment and coating lists and each tab refills only its own, so the shared list is empty whenever the other tab looks at it.
- **With the fix:** no visible change expected.
- **Suggested switch:** none (category A layout clean-up)
- **Developer notes:** Message 0xaaaa0007 calls LoadState (clears m_be4[0..2] and m_bac[0..6]) before filling the new tab (PageUboat.cpp:2826, 300-311). FillEquipLists only puts snorkel items into m_bac[0] (group 0, the 0x4ee item); its g = 7 pass reads m_equipCfg[7] past the 7-entry table, so it adds something only if that memory holds a non-zero count. FillEquipGroup(7) and UpdateEquipButton(…, 7) run on tab 4, when m_be4[0] is empty.

<a id="sh3b-36"></a>
### SH3B-36: Torpedo-room extra reserves stored at the wrong place (no effect with stock tables)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** every patrol start in a Type VII or IX; vanilla and GWX; career.
- **Today (bugged):** nothing visible with stock or GWX tables. The two stray values are overwritten right away or never read.
- **With the fix:** no visible change with stock or GWX tables. With mod tables that have 8 or more internal fore reserves plus extra reserves, the fix prevents the career's flotilla from being changed by the torpedo loadout.
- **Suggested switch:** [Stability] ForeExtraReserveIndex=1 (or treat as category A)
- **Developer notes:** confirmed the merged re-trace (InitRoom PageTorpedo.cpp:496-506). GWX IXD2 has ForeResExtra=4 / AftResExtern=4: the four stray writes land in m_aftResExtern[0..3], which the aft external loop rewrites right after. No stock or GWX boat has ForeResIntern >= 8 with extras (XXI: 17 + 0).

<a id="ui-11"></a>
### UI-11: List box leaks and tiny-list growth (no list affected)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** menus in general; vanilla and GWX.
- **Today (bugged):** no visible effect. No list in the stock or GWX menus has room for only 0 or 1 entries (the GWX one with 0 is the replay list, which GWX hides). The leak is a few bytes per removed line. A missing menu string (mod or translation) would crash.
- **With the fix:** no visible change; small memory savings; a missing string no longer crashes.
- **Suggested switch:** none (category A)
- **Developer notes:** menu_1024_768.ini: 25 stock list boxes (Type 1037), all with MaxNumItems > 1. In GWX 49 lists, only G1B I4 (0x1B000004, the replay list) has no MaxNumItems, and GWX stripped its position and graphics (page disabled). Code-created lists use 0x14, 0x80, 10.

<a id="ui-16"></a>
### UI-16: Vertical slider: Down key (no neighbour to jump to)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** the two vertical sliders (in-game message log scroll bar, barracks crew list scroll bar) when they have keyboard focus; vanilla and GWX.
- **Today (bugged):** no visible effect found. Down lowers the value by one, as it should. The focus jump needs a "down" neighbour, and neither vertical slider has one.
- **With the fix:** no visible change.
- **Suggested switch:** none (category A)
- **Developer notes:** Vertical=true only on 0x3F040003 (MsgSlider) and 0x67000006 (barracks, created in code, PageBarracks.cpp:4525); no SetNavigation/LinkMenuItems for either, and MenuControl::Action only navigates when m_nav[1] is set (menucontrols.cpp:644).

<a id="ui-24"></a>
### UI-24: Map grid name in the 26.7-29.4 N band east of Greenwich (no visible effect)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** navigation map cursor grid text, 26.7-29.4 N, east of 0 degrees (North African desert, Gulf of Suez / northern Red Sea); vanilla and GWX.
- **Today (bugged):** the map shows "NO GRID" there. The out-of-table read happens, but with the bytes that precede the table in sh3.exe it never finds a valid square.
- **With the fix:** still "NO GRID" (the entry's first fix idea), without the stray read.
- **Suggested switch:** none (category A)
- **Developer notes:** read sh3.exe .rdata 0x526ef0-0x52706f (rows -3..-1 of g_gridBandsA): row[0].top = 0.0 for all three, so the early return does not fire for lon <= 0. Row -3 finds id -1002393563 and rows -2/-1 find nothing; neither id is in the 0x11..0x1f switch, so m_name stays "NO GRID".

<a id="ui-32"></a>
### UI-32: Audio settings knobs hit test (only ever called on the focused knob)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Options > Audio volume knobs; vanilla and GWX.
- **Today (bugged):** the knobs work correctly. The page only tests the knob that sent the "pressed" message, which is the focused item, so "the focused item's position" is the knob's own position.
- **With the fix:** no visible change.
- **Suggested switch:** none (category A robustness)
- **Developer notes:** PageAudioSettings.cpp:146-158: m_knobs[i] = FindByID(0x6d010001 + i*0x10000), the same id as the BUTTON_PRESSED sender. No caller hit-tests an unfocused item, so the NULL-focus crash is unreachable too.

<a id="ui-45"></a>
### UI-45: Crew orders lose extra parameters (none are ever sent)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** crew orders at sea; vanilla and GWX.
- **Today (bugged):** no effect. The direct path (crew station not busy) drops the second and third parameters, but every crew-flagged order the game sends has them at zero.
- **With the fix:** no visible change.
- **Suggested switch:** none (category A)
- **Developer notes:** all CMDF_CREW posts found (CameraCmd.cpp:423, SubCmd.cpp:845/872/1088/1139/1160, VoiceCmd, KeyCmd.cpp:100-104, Dials.cpp:125, PageLayout.cpp:284/287/1075) pass p2 = p3 = 0. The only p2 != 0 post (UnitPicker.cpp:343, p2 = 1) uses GetCommandID, which never adds CMDF_CREW (except for the name "Crew"), so it bypasses OrdersQueue::Execute. Note: IsCrewOrderAccepted is true when the station is busy (the order is then queued with all parameters); "not accepted" is the normal idle path.

<a id="sim-118"></a>
### SIM-118: Searchlight aim through a recycled contact record

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Nowhere in practice.
- **Today (bugged):** No visible effect found. The searchlight keeps a pointer into the AI's contact record, but the same AI update that recycles a record re-aims (or switches off) every searchlight in the same frame, before the light updates again.
- **With the fix:** No visible change; only robustness.
- **Suggested switch:** none (category A robustness fix)
- **Developer notes:** cmdr_AIShip::Update calls vf30 (detection, recycles points to m_pEC and sets m_bDD = had || m_pE8 at a detection step) and then vf33 (AIFight.cpp:690-855) in the same call. vf33 re-aims every light in m_pD8->m_pLights from the live m_pE8 list, or calls SimLightSweep(l, 0) when there is none. Whenever a point was recycled, m_bDD is true at that step, so vf33 runs. Between detection steps no point is recycled. wpn_Searchlight::Update therefore never reads a recycled point. An open window would need an Update of the light between vf30 and vf33, and there is none.

<a id="sim-219"></a>
### SIM-219: Torpedo-in-water counters and cloned torpedo controllers

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Nowhere in stock play.
- **Today (bugged):** No visible effect. The player's launched torpedoes get their tracking controller created directly at launch (which counts them correctly), not by copying, so the uncounted copy path is not used.
- **With the fix:** No visible change; only robustness if some mod or engine path ever clones a running torpedo.
- **Suggested switch:** none (category A)
- **Developer notes:** The only creators of "GameInfoTorpedo" are sh3commands/InOutCmd/SubCmd.cpp:656 and 720 (sRuntimeClass::Create on the fired tube's torpedo after AimGun returns 0, i.e. the list constructor, so Init counts it) and the network creator (CGameInfoTorpedo(false), also Init). No vanilla data file names the class. The copy constructor (0x500cb0) is reached only through Clone of an object that already carries the controller. A fix can still count in the copy constructor for safety.

<a id="mis-19"></a>
### MIS-19: Tonnage objective progress saved as the target value

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Nowhere in the game itself; only in tools (e.g. the mission editor) that save a mission with partial tonnage progress, or copy one.
- **Today (bugged):** No in-game effect. The game never writes a mission file with progress in it (saves store the original mission file plus separate state), and the only mission writer in sh3.exe is the multiplayer generator, which writes fresh objectives.
- **With the fix:** No visible change in game. Tools that use the fixed SimData.dll save and copy tonnage progress correctly.
- **Suggested switch:** none (category A)
- **Developer notes:** MissionObjects.cpp:229-230 CObjTonnage::Save and :972 CTrigTonnage copy ctor (m_nCurTonnage = o->m_nTonnage). sh3.exe imports only ??0CMission@@QAE@XZ and Serialize/Deserialize (no copy constructor; the CMission copy ctor at Mission.cpp:731 with the CTrigTonnage copy is unreachable from sh3.exe). Serialize's only caller is MissionGenerator::Generate. In-mission saves (PageSaveInGame.cpp:311-323) copy g_LastMission into the .msf and save the state through ISaveLoad.

<a id="mis-30"></a>
### MIS-30: Ship-name bookkeeping matches names by hash only

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Practically never.
- **Today (bugged):** Names are looked up and removed by a 32-bit hash without comparing the text. Only two different names with the same hash would be confused, which is very unlikely with real ship names. Identical names (e.g. the same name in two layers) are handled correctly: removing one copy leaves the other.
- **With the fix:** No visible change in practice.
- **Suggested switch:** none (category A)
- **Developer notes:** UnitNames.cpp:201-221. TNamesMap is std::multimap<long, sNameInfo*> (UnitNames.cpp:16), so duplicates are kept and RemoveUnit erases one of the equal entries, which is the correct count semantics for identical names. The entry's "duplicate names ('NULL', identical names from two layers)" case is therefore not a bug; only true hash collisions (h = h*33 + c) are, and none were looked for in data.

<a id="mis-48"></a>
### MIS-48: A crew member whose behaviour graph loads late would stand still

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Not with stock data; vanilla crew animate normally. Only possible with mods that add characters whose graph is loaded after the character, or a graph name that is not found.
- **Today (bugged):** If a character's behaviour graph is not available on its first frame, it never gets its animations even if the graph loads later. After 4 failed tries it stops looking. The character stands still, with no error.
- **With the fix:** The character picks up the graph as soon as it is available.
- **Suggested switch:** [Stability] FixLateGraphBinding=1
- **Developer notes:** StateMachineCtl.cpp:96-106 calls m_pInst->Set(m_pObj, GetMachine()) once. StateMachineWrapper::Action retries Load while m_nRetries > 0 (StateMachineWrapper.cpp:250-264), but Set is not repeated. Graph instances come from the Library/Graph*.dat and character .dat files loaded with the scene, before the characters run. No stock case found; not run in game.

<a id="mis-53"></a>
### MIS-53: The behaviour-graph command "WaitUntilElapsed" does nothing useful

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** Nowhere in stock data: no vanilla graph uses WaitUntilElapsed. Mods only.
- **Today (bugged):** The command is registered as an action, so its "not yet" result is ignored and it cannot delay anything. It uses real time, not game time, and breaks after 49.7 days of Windows uptime.
- **With the fix:** Mods could use it as a working delay condition (in game time).
- **Suggested switch:** [Stability] FixWaitUntilElapsed=1
- **Developer notes:** AnimActions.cpp:211 registers it with EActionType 1. SMActionInst.cpp:312-323 uses GetTickCount()*0.001f. grep of data/ for "WaitUntilElapsed": no hit, while other action names (PlayAnim, WaitForAnim) do appear in Library/CH.dat, CH2.dat, HELMA.dat.

<a id="col-15"></a>
### COL-15: A misspelt compartment name answers from unrelated parts of the boat

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data; only mods whose interior graphs name a compartment that does not exist.
- **Today (bugged):** with stock data nothing. The four compartment names the stock interior uses (Command Room, Engines Room, Compressor, Batteries) are all valid. A modded graph with a wrong name would get "flooding"/"damaged" answers from every part of the boat that has no compartment assigned, instead of a "no" and an error line in the log.
- **With the fix:** an unknown name answers "no" and logs the "Invalid compartiment name" line, so modders can find the typo.
- **Suggested switch:** none (category A, fix always on); if a key is wanted: [Stability] FixUnknownCompartmentName=1
- **Developer notes:** GetCompartment returns -1 for an unknown name and FindCompartment(-1) collects the zones with category -1. Stock uses checked: HasDamageOn Compressor/Command_Room/Batteries, NoDamageOn, HasFloodIn/NoFloodIn Engines_Room (GraphAburi, GraphFl_01/02, GraphWall_Sig); '_' becomes ' ' (InteriorSMProxy CompName) and all match s_szCompartments in SH3ZonesProps.cpp.

<a id="col-17"></a>
### COL-17: A ship breaking in two skips the rest of that frame's collision checks

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** the frame in which a ship breaks in half because of a ramming or grounding; vanilla and GWX, SP and MP; rare.
- **Today (bugged):** for the rest of that single frame (about 1/30 s) the other ships get no grounding or ship-to-ship test. Nothing visible: at 15 m/s a ship moves about half a metre in one frame, and the tests resume on the next frame.
- **With the fix:** the checks continue for the remaining ships in the same frame.
- **Suggested switch:** none (category A)
- **Developer notes:** confirmed path: SH3CollisionEffects::OnCollision/OnImpact -> HitDamage -> CanBreak -> AddBreak -> Break (synchronous) -> m_Node.Remove() sets next = 0 (Runtime.cpp:46-54), so `n = n->next` ends the loop. CanBreak needs damage >= 10, a hit below the waterline and a ship with two halves, so only breakable ships rammed hard. After Break the grounding loop also calls col->UpdateCenter() and the pair loop reads b's node: if RemoveChild deleted the object, that is a use-after-free (the real reason to fix it).

<a id="col-65"></a>
### COL-65: More than ten radar echoes in one sweep

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** radar A-scope in the radio room (Type VII, IX, XXI) with more than ten contacts in range (a convoy).
- **Today (bugged):** the contact count can reach 11, never more: the next contact then compares against the bytes that follow the ten-entry table (a pointer and a mode value) and is refused. The extra 11th entry has an almost zero distance and height, so at most one pixel after the tenth echo gets a zero-height spike. Nothing visible, and no read leaves the object. The entry's "a long pause could walk into an unmapped page" does not happen.
- **With the fix:** the count stops at 10; the scope looks the same.
- **Suggested switch:** none (category A)
- **Developer notes:** RadarView.cpp:140-156. With m_nContacts == 11 the loop starts at m_Contacts[10] = {m_pSteps as float, m_nMode}, a tiny positive (or NaN) float, so `!(dist < that)` breaks at i = 11 and returns -1. Update (:224-226) reads m_Contacts[10] once: dist ~1e-33, val ~0.

<a id="col-67"></a>
### COL-67: Deleting a character's animations leaves their controllers running

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere found: nothing in the rebuilt game or DLLs sends the "delete all animations" message to the animation controller.
- **Today (bugged):** no effect in the game as rebuilt. If a mod or a not-yet-found code path sent the message, the old animation channels would keep running alongside new ones (doubled animation) and the gun-animation controller (ExtAnimCtl) could use a freed animation.
- **With the fix:** nothing changes for players.
- **Suggested switch:** none (category A)
- **Developer notes:** Anim.cpp:320-335 (Message 3), :374 (~Animation deletes only the AnimNodes). Searched for Message(3, ...) on AnimationControl and for message-3 hierarchy sweeps (CMsgSender) in the whole tree: none (the Message(3) calls in SubCmd.cpp / Game.cpp / SH3Sound go to the sub and sound objects). Also noted: FindAnim (:195-207) dereferences `a` before its NULL test.

<a id="col-82"></a>
### COL-82: Interior map screens could be bound to the wrong object

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data; mods that add clickable interior items whose command name has the same length and the same blank/underscore positions as a map view command.
- **Today (bugged):** the name compare treats any two letters as equal, so "same length, separators in the same places" counts as a match. In the game this compare is only used to find the object in the interior on which a map view (navigation map, attack map) is drawn. In stock interiors no clickable item has a look-alike name (I compared all 57 command names in the Type II, VII, IX and XXI interiors), so the right object is always found. A mod could get the map drawn onto, and the texture replaced on, a different item.
- **With the fix:** names must really match (case and blank/underscore still ignored).
- **Suggested switch:** none (category A); if a key is wanted: [Stability] FixInteriorCommandMatch=1
- **Developer notes:** correction to the entry: MSG_FIND_COMMAND is not "items with the same command" for highlighting; its only sender is CPageInterior::SetupScreen (PageInterior.cpp:109-117), via HierarchySweep with a template Focusable3DObj carrying the map view's command name (Navigation_map, Attack_map, ...; commands in Interior\*\*.cam and .sim).

<a id="col-84"></a>
### COL-84: Changing one crew animation's speed changes all of them

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data: no stock state machine uses the "ChangeAnimSpeed" action.
- **Today (bugged):** for mods that use ChangeAnimSpeed with an animation name, the speed of every animation the character is playing changes (usually only one plays at a time, so it looks the same). If the controller had a name, the "all animations" form would crash.
- **With the fix:** only the named animation changes speed.
- **Suggested switch:** none (category A)
- **Developer notes:** Anim.cpp:283-302 tests `name` (the controller's own) instead of animName. Searched Data\Library for ChangeAnimSpeed / AnimSpeed: no hits. Registered in StateMachineCtl/AnimActions.cpp:212.

<a id="col-87"></a>
### COL-87: Slow particle speed control copies and parameter binding

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data: no stock object uses the (slow) GenSpeedControl; ships use FastGenSpeedControl (see GC-04 / GC-05).
- **Today (bugged):** nothing in the vanilla game. A mod using GenSpeedControl on an object whose clone is made from a running copy, or whose render list is reordered, would get wrong spray sizes.
- **With the fix:** nothing changes for vanilla players.
- **Suggested switch:** none (category A)
- **Developer notes:** GenControl.cpp:283-360 confirmed as described (Max replaced by Max - Min, seven values per list position, first six controllers). Searched all data folders for a `GenSpeedControl\0` not preceded by "Fast": none.

<a id="col-88"></a>
### COL-88: Cloned effects lose their rotation or shrink their marks

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere found with vanilla data.
- **Today (bugged):** only a copy made from an object that is already running would convert its angles or sizes a second time. Effects are copied from library templates (particles.dat, Cameras.dat, EventCamera.dat, Materials.dat), which never run, and the player's own submarine mark is not copied from a live one. I found no stock case.
- **With the fix:** nothing changes for vanilla players.
- **Suggested switch:** none (category A)
- **Developer notes:** FollowParent.cpp:38-42 / :55-64, UnitMark.cpp:88-98 / :64-66, ParticleGenerator.cpp:236-246 / :338-340 confirmed as described. Stock FollowParent users: Cameras.dat, EventCamera.dat, Materials.dat, particles.dat; UnitMark only in Submarine\*\*.cam.

<a id="col-90"></a>
### COL-90: Fade-out with a zero time

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data: no stock object uses FadeObject and no code creates one.
- **Today (bugged):** nothing in the vanilla game. A mod using Time 0 would leave a permanently broken (NaN-blended) object, and with DeleteMe off the object's children would stop being drawn.
- **With the fix:** nothing changes for vanilla players.
- **Suggested switch:** none (category A)
- **Developer notes:** FadeObject.cpp:30-68 confirmed. Searched data and source for "FadeObject": only its own class.

<a id="col-92"></a>
### COL-92: A gunfire statistics counter drifts

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere: the counter is never read.
- **Today (bugged):** the "player shells in flight" counter can go out of step, but nothing in the game reads it (it is only copied into a multiplayer state message). The entry's link to the 0x4E limit is wrong: that limit is a different value (the patrol/report state, where 0x4E means boat lost), not this counter.
- **With the fix:** no visible change.
- **Suggested switch:** none (category A)
- **Developer notes:** ShellCounter.cpp:21-71. CGameInfo m_1fea7c is written here and by gameinfo.cpp:510 (reset) and only serialised (gameinfo.cpp:5799); no reader in the tree. m_1fea58 (game/gameinfo.h:574) is the report/patrol state.

<a id="col-94"></a>
### COL-94: Re-linked camera path waypoints keep the old route

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere in the game: nothing calls SetLink / ClearLink at run time (editor interface only).
- **Today (bugged):** event camera paths (EventCamera.dat) are never re-linked during play, so they follow their authored routes.
- **With the fix:** no visible change.
- **Suggested switch:** none (category A)
- **Developer notes:** BezierWaypoint.cpp:145-178 confirmed; the only references to SetLink/ClearLink are the interface declarations (BezierWaypoint.h, camera/CameraBehavior/FollowPath.h).

<a id="gc-05"></a>
### GC-05: Spray parameters shift to the wrong generator when one has stopped

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data.
- **Today (bugged):** the mix-up needs an object on which some spray generators are stopped and others running. On every stock object with a speed control there is also a height control, which stops or starts all generators of the object together every frame, so the stopped state is never mixed.
- **With the fix:** no visible change in vanilla; mods with mixed generators would keep each generator's own values.
- **Suggested switch:** none (category A)
- **Developer notes:** GeneratorControl.cpp:229-269 confirmed (`continue` without i++). FastGenHeightControl (:46-64) writes +0x8D for every FastParticleGenerator of the object each frame, which also overrides a RUN_STOP generator's own stopped flag. In every stock file the FastGenSpeedControl count equals the FastGenHeightControl count.

<a id="gc-13"></a>
### GC-13: Copied scrolling textures scroll the wrong texture layer

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere with vanilla data: no stock object uses ShiftTexture.
- **Today (bugged):** nothing in the vanilla game. A mod with a scrolling texture on layer 1 or 2 of an object that is copied (effects, units from templates) would see the base texture slide instead.
- **With the fix:** no visible change in vanilla; such mods would scroll the intended layer.
- **Suggested switch:** none (category A); if a key is wanted for mods: [Stability] FixShiftTextureCopy=1
- **Developer notes:** ShiftTexture.h:21-22 confirmed. Searched all data folders for "ShiftTexture": no hits.

<a id="gc-15"></a>
### GC-15: The sky calculation changes the processor's number precision

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** nowhere visible.
- **Today (bugged):** every time the date is converted for the sun, moon or stars, the main thread is switched to the processor's highest floating-point precision (the same mode sh3.exe itself sets at start-up, before Direct3D lowers it). So the game mostly runs at high precision after the first sky update. Nothing visible results; every machine does the same, so multiplayer is not affected either.
- **With the fix:** restoring the previous mode would put the game back on Direct3D's low precision for much of the time, which risks real problems (jittering positions far from the origin, accumulated timing errors) that the game has never been tested with.
- **Suggested switch:** none (keep the original behaviour)
- **Developer notes:** SEnvMgr.cpp:976-978 `_clearfp(); _controlfp(0, 0x300); _controlfp(0, 0x30000);` = round to nearest, 64-bit precision. sh3.exe Main.cpp:153 sets _PC_64 itself; the device is created without D3DCREATE_FPU_PRESERVE (dll-rebuild/K1.md, K4.md), so D3D sets 24-bit. The remark in the dll-rebuild notes that "the game runs at 24-bit" is therefore only true until the first sky update (or until D3D sets the word again).

<a id="mp-07"></a>
### MP-07: Replays record nothing (the replay feature is switched off)

- **Verdict:** not player-visible (should be category A); probably intended (a feature Ubisoft disabled)
- **Where it shows:** nowhere in the shipped game. Vanilla and GWX menus have no way to reach replays: the main menu has no "Replays" button (item 0x63000008 is absent from data/Menu/menu_1024_768.ini) and the in-game save page never enters its "save replay" mode. SP and MP alike.
- **Today (bugged):** the game keeps a replay file while you play, but it only ever contains its header. Nobody can see this, because there is no menu to save or play a replay. Every saved game also gets an empty .rsf file next to it, and a save loads only if that file is present.
- **With the fix:** if recording were switched on, replays would hold the game's message stream. Nothing in the menus would use it, and the temporary replay file would grow for the whole mission.
- **Suggested switch:** none. Make the .rsf optional on load as a plain robustness fix (category A). Re-enabling replays would be a feature, not a fix.
- **Developer notes:** confirmed in Multiplayer/PageModes.cpp (CPageModeA::Load 202, CPageModeB::Start 311, Run 375, CPageModeC::Save 451) and PageNetSession.cpp:537: SetSourceB(0) every time, so the CReplayMux::Write `ps[k+1]` branch never runs. PageSaveInGame::SaveReplay (0x46fed0) needs m_934 == 3, which nothing sets (only 1 and 2 are assigned). PageMain.cpp:226 opens 0x1b000000 for item 0x63000008, which the stock ini does not define. The audit's "replays saved in SP or MP show nothing" is right about the files, but no player can reach the replay feature.

<a id="mp-27"></a>
### MP-27: Sensor contacts of ships and aircraft carry a speed of 0

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** no reader found; vanilla and GWX exe.
- **Today (bugged):** the sensor report stores 0 as the "speed" of every surface ship and aircraft it detects (only submarine targets get their real speed). As far as the exe source shows, nothing reads that value for sensor contacts, so the player sees no difference.
- **With the fix:** the real speed would be stored. No visible change unless some plugin or external DLL reads it.
- **Suggested switch:** none (leave as is, or fix silently as category A).
- **Developer notes:** the field names in ContactSample are swapped: UpdateContact's 5th argument (`speed`, sample +0x34 m_fSpeed) receives target->m_fHeading and is read as a heading (MisTargeting.cpp:682, SM_Mission.cpp:77/99); the 6th (`range`, +0x38 m_fRange) receives Detect's speed. The only reader of +0x38 I found is for the OWN contact (g_pOwnContact + 0x68: PeriscopeView.cpp:843, CPHsieSensors.cpp:38), not for sensor contacts. Searched for m_samples[..].m_fRange and raw +0x68/+0xa4/+0xe0 offsets on contacts.

<a id="krn-13"></a>
### KRN-13: Antialiasing: occlusion-query table can mix up queries (our code)

- **Verdict:** not player-visible (should be category A)
- **Where it shows:** only with [Display] AntiAliasing on, and only if more than 32 occlusion queries were alive at once. In the game only the sun halo (game/SunHalo.cpp) creates occlusion queries: one per SunHalo object, so far below 32. No .act plugin source creates one.
- **Today (bugged):** nothing visible. The sun glare is measured correctly with antialiasing on.
- **With the fix:** no change in the game; the code would stay correct if a future feature or mod used many queries.
- **Suggested switch:** none. Fix it in code (store the "begun on the multisampled target" flag per query object or use a larger table).
- **Developer notes:** Kernel/MultiSample.cpp 381-411, hooks KernelImpl_D3D.h:159-160. grep for sOcclusionQuery over E:\SH3\src: only SunHalo.cpp:14 creates one (Kernel.cpp has the class). GWX's binary DLLs were not checked, but stock EnvSim etc. do not create queries.

<a id="krn-65"></a>
### KRN-65: Widescreen view fix remembers only one camera (our code)

- **Verdict:** not player-visible (should be category A): only one camera ever goes through the hook
- **Where it shows:** nowhere today. The only caller is the scene's own camera (game/scene.cpp:969, m_camera).
- **Today (bugged):** nothing visible; the single remembered camera is always the one passed.
- **With the fix:** no change; the code would stay safe if a second camera were routed through the hook later.
- **Suggested switch:** none. Fix in code (a small per-camera table) or leave.
- **Developer notes:** Modernization.cpp 781-815; MOD_CAM_SETPARAMS is used only at scene.cpp:969. The sx read back from the camera (m_camera._unk_0xe4) is already undone by the `sx == g.vapp.sx` test. The l/t/r/b come from scene's own camParams, not read back. If anything is changed, use [Display].

<a id="krn-66"></a>
### KRN-66: Widescreen layout bracket keeps a single saved state (our code)

- **Verdict:** not player-visible (should be category A): every bracket in the game is matched and none is nested
- **Where it shows:** nowhere today.
- **Today (bugged):** nothing visible. Each "enter layout" is followed by its own "leave" for the same camera in the same function.
- **With the fix:** no change.
- **Suggested switch:** none. Optionally ignore an Enter while one is open (one line) as a guard; no switch.
- **Developer notes:** Modernization.cpp 829-877. MOD_VIEW_ENTER_LAYOUT is used at PeriscopeView.cpp 434, 687, 771, 856 and PageBinocular.cpp:135, each followed by MOD_UI_REAPPLY (Mod_UiResume -> LeaveLayout) on the same camera with no return in between and only projection calls inside. PageGuiEventCamera.cpp:78 calls Resume without Enter, which LeaveLayout ignores (g.ecam null).

<a id="gd-22"></a>
### GD-22: ubi.com lobby: sessions with long names are never updated or removed

- **Verdict:** not player-visible (should be category A): unreachable
- **Where it shows:** nowhere. Only the ubi.com online lobby used this code. That service is gone, and our GameServiceSDK stub never delivers lobby messages. LAN multiplayer uses a different path.
- **Today (bugged):** nothing (the code cannot run).
- **With the fix:** nothing.
- **Suggested switch:** none.
- **Developer notes:** confirmed GSLobbyMsgs.cpp:55-58 (GetText 0x21 into SetName -> CopyName(m_Name, 0x10), GSItem.cpp:30-33); the later lookups use the full name. Fix only if the remote lobby is ever revived.

<a id="ge-09"></a>
### GE-09: Stuka dive siren never stops on aircraft without a "damage controller"

- **Verdict:** not player-visible (should be category A): the case cannot occur
- **Where it shows:** nowhere. Only the Ju 87 Stuka has a siren in stock data, and the "damage controller" in the entry is the airplane's AI controller, the same object that starts the siren.
- **Today (bugged):** nothing: the siren plays for 10 seconds per dive and stops, as intended.
- **With the fix:** no change.
- **Suggested switch:** none (moving the countdown out of the block is harmless and can be done as a code clean-up).
- **Developer notes:** SdAirplane.cpp:90 looks up id 0x393F8A7E = AIAIRPLANE_CLASSID (SH3Sim/AIAirplane.cpp:24), the AI controller whose m_p340 sends 0x177C9549 (AIAirplane.cpp:164, 179). If it sends the message, it exists, so m_pDamage is found (depth 2 on the same object). "Siren" occurs only in data/Air/ADB_JU87Stuka. A mod would need a siren sound plus a plane without AI to hit it.



## Default changes after the second audit (2026-11-27)

MIS-18 (`FixMissionTimeTrigger`), MIS-28 (`FixTrafficSkipAfterRemoval`) and MIS-31 (`FixRadioQueueSkip`) default to 0 (the user). They change the mission logic, which every machine runs in lockstep from the server's 0x6f tick and which an in-mission load replays from the log (docs/stability/audit2/verification.md, A2-EXE-03): a save made by another build or with another value replays differently, and multiplayer players with different values diverge. Their entries' "no save impact" was wrong for MIS-18 and MIS-28.

## After the second audit's fix round (2026-11-27)

- MP-20 (`FixLargeMessages`): an extended-length message always goes on the reliable stream (A2-MP-03).
- MP-13 (`FixSaveWindowMessages`): held messages go into this save's .isf and into the running log (A2-MP-04).
- SH3A-08 (`FixCareerSummaryShips`): the career summary text is cut to its buffer (A2-B-01: the real counts overflowed it); output unchanged when it fits.
- SH3A-55 (`FixFreeHiring`): a recruit is refused only when it costs more than 0 and the renown is below the cost (A2-B-02).
- SH3A-20 (`FixMissingAmmoTable`): kept as it is (the user): without a table row the previous boat's tower, guns and equipment stay, also on a boat change, in a single mission, at a multiplayer start and before the boat's Year0 (A2-B-07).
- SH3A-19 (`FixDepartureBaseLookup`): a departure point never set (0/0) is not written; a stale point of an earlier career still can be (mods only; accepted, A2-B-03).
- A `[Stability]` switch is off for `0`, `0 ; comment`, `off`, `false`, `no` (A2-CPK-13).

## Third audit switches (2026-11-27)

New category B switches from the third audit (docs/stability/audit3/); defaults are the user's decisions.

<a id="a3-fixaftroomcasualties"></a>
- **`FixAftRoomCasualties`** (default 1; A3-G1-21): Type VII / IX: damage to the aft torpedo room can wound its crew like any other compartment (A3-G1-21). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixbridgedoubleclick"></a>
- **`FixBridgeDoubleClick`** (default 1; A3-G1-29): Barracks: double-clicking a man to the bridge follows the gun-crew rule by his station, not his slot number (A3-G1-29). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixcoatingdisplay"></a>
- **`FixCoatingDisplay`** (default 1; A3-G1-35, -41): U-boat page: coatings show the price that is charged and highlight the installed one (A3-G1-35, -41). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixcontactaspectstern"></a>
- **`FixContactAspectStern`** (default 1; A3-G2-06): "Moving away!" only for a contact showing its stern (120-240 deg), not also its port beam (1.4b: 120-300) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixcontactrangenoise"></a>
- **`FixContactRangeNoise`** (default 0; A3-G2-16): a sonar contact's range error is halved once, not again on every report (1.4b: the map line ended on the true position after a few reports) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixcrashdivealarm"></a>
- **`FixCrashDiveAlarm`** (default 1; A3-G2-21): no dive alarm for a crash dive order the boat ignores (already below the crash depth) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixcrewreporttimeout"></a>
- **`FixCrewReportTimeout`** (default 1; A3-G2-12): a waiting crew report times out after its Timeout in real minutes (1.4b: HHMM numbers subtracted, wrong across the hour and midnight) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixcrewsoundvariant6"></a>
- **`FixCrewSoundVariant6`** (default 1; A3-G2-25): crew speech variant for monitoring state 6 (missing from 1.4b's list: the name kept the caller's variant letter) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixdiveofficerpost"></a>
- **`FixDiveOfficerPost`** (default 1; A3-G1-22): Diving: the bridge officer takes the next free post when the first one is in a destroyed compartment (A3-G1-22). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixfastsecondclick"></a>
- **`FixFastSecondClick`** (default 0; A3-G1-10): The second click of a fast pair is no longer lost (double clicks on crew slots and equipment lists work as before) (A3-G1-10). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixflotillalastday"></a>
- **`FixFlotillaLastDay`** (default 1; A3-G1-09): a flotilla stays available on day 31 of its last month, so the transfer runs on the 1st with its message (1.4b: silent change a day early) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixhireofficerpost"></a>
- **`FixHireOfficerPost`** (default 1; A3-G1-23): Barracks: "Hire" finds any free officer post, not only three of them (A3-G1-23). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixhudclockdate"></a>
- **`FixHudClockDate`** (default 0; A3-G1-46): HUD clock: the date follows the local time shown (A3-G1-46). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixmapgriddarklines"></a>
- **`FixMapGridDarkLines`** (default 1; A3-G2-15): the dark vertical lines of the map's fine grid stay on the map instead of following the screen edge Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixmapkeyscrollspeed"></a>
- **`FixMapKeyScrollSpeed`** (default 1; A3-G2-23): the map scrolls at the same speed in all four key directions (1.4b: 375 / 390 / 405 / 420 px/s) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixmedalexperiencesum"></a>
- **`FixMedalExperienceSum`** (default 0; A3-G2-03): medals 4-10 on the career experience itself instead of the sum of the per-patrol running totals (off: MedalScore values, GWX's too, are tuned to the sum) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixminedepthband"></a>
- **`FixMineDepthBand`** (default 0; A3-G2-05): mines inside HeightIntervalMin..Max (1.4b: half an interval deeper); off: makes every minefield more dangerous Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixmpgeneratorshallowtest"></a>
- **`FixMpGeneratorShallowTest`** (default 1; A3-G2-09): the quick-mission generator tests the water depth around the chosen point (1.4b: a square 10-20 km to the north-west) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixnewcareercancel"></a>
- **`FixNewCareerCancel`** (default 1; A3-G1-03): "New career" answered with "No" no longer resets rank, experience and emblem of the current career (A3-G1-03). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixoneframeclick"></a>
- **`FixOneFrameClick`** (default 1; A3-G1-11): A click or key press shorter than one frame is no longer lost at low frame rates (A3-G1-11). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixpatrolreportrank"></a>
- **`FixPatrolReportRank`** (default 1; A3-G1-05): Patrol report: a promotion shows the rank given on that patrol, not the current one (A3-G1-05). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixplayerrankevolution"></a>
- **`FixPlayerRankEvolution`** (default 1; A3-G2-04): the fourth rank is given above RankLevel3 and the rank no longer drops when renown is spent (1.4b: rank followed the unspent renown, never above the third) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixportdropselection"></a>
- **`FixPortDropSelection`** (default 1; A3-G1-40): Port torpedo loadout: after a drag and drop the dragged slot is the selected one (A3-G1-40). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixporttorpedoloadout"></a>
- **`FixPortTorpedoLoadout`** (default 0; A3-G1-39): in port, the torpedo arrangement you bought (which torpedo in which tube and reserve slot) is kept across a program restart, a museum visit and a year change (1.4b reset it while the renown stayed spent). It writes one extra key, PortTorpedoLoadout, into the current patrol\'s [CAREER nnn] section of Careers_0.cfg; the original game and builds with the switch off ignore it. With the switch on the career\'s tube and reserve arrays are also rewritten from the rebuilt room after each load (A3-REV-04), with no functional effect found. Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixprofilescankeepsrank"></a>
- **`FixProfileScanKeepsRank`** (default 1; A3-G2-18): reading the other players' careers at start-up no longer leaves their rank / medals on a player without a finished patrol Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixrealismescape"></a>
- **`FixRealismEscape`** (default 1; A3-G1-08): Realism page: Escape discards unconfirmed changes as "Back" does (A3-G1-08). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixrestmarkmorale"></a>
- **`FixRestMarkMorale`** (default 1; A3-G1-16): "Needs rest" mark: low morale also counts for petty officers and officers (A3-G1-16). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixsaveexitflag"></a>
- **`FixSaveExitFlag`** (default 1; A3-G1-01): "Save and exit": a later loss of the boat ends the patrol and career as usual; no exit after a refused or failed save (A3-G1-01). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixsavekeepscourse"></a>
- **`FixSaveKeepsCourse`** (default 1; A3-G2-13, V-03): a save made before the navigation map was drawn keeps the plotted course (1.4b: the course, or its first waypoint, was lost) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixscopetargetpointer"></a>
- **`FixScopeTargetPointer`** (default 1; A3-G2-14): the periscope / UZO edge pointer to a selected contact outside the view is on the correct side Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixsnorkelpicture"></a>
- **`FixSnorkelPicture`** (default 0; A3-G1-42 (B part)): U-boat page: the fitted snorkel is drawn on the boat picture (position not checked in game) (A3-G1-42). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixstartyearboattype"></a>
- **`FixStartYearBoatType`** (default 1; A3-G1-04): New career: changing the start year takes the boat type from that year's flotilla list (A3-G1-04). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixtooltipfadein"></a>
- **`FixToolTipFadeIn`** (default 1; A3-G2-22): tool tips fade in from transparent (1.4b: started at about 71 % opacity) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixtorpedohitmorale"></a>
- **`FixTorpedoHitMorale`** (default 1; A3-G1-17): Basic.cfg's TorpedoHit morale gain per torpedo hit is applied (1.4b read the key "TorpedoImpact", which no file has: always 0) Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixtorpedostocklines"></a>
- **`FixTorpedoStockLines`** (default 1; A3-G1-37): U-boat page: a torpedo stock line keeps its own text when another type is loaded (A3-G1-37). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixtorpedostockreroll"></a>
- **`FixTorpedoStockReroll`** (default 0; A3-G1-36): U-boat page: the base's torpedo stock is drawn once per stay, not at every click on the torpedo tab (A3-G1-36). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixwarovercareerinfo"></a>
- **`FixWarOverCareerInfo`** (default 1; A3-G1-02): Load career: a career that ended with the war shows its record and patrol report instead of "in progress" values (A3-G1-02). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixwoundedbadge"></a>
- **`FixWoundedBadge`** (default 1; A3-G1-27, -28): Wounded badge: can be awarded after the barracks was opened twice, and to a holder of the front clasp (A3-G1-27, -28). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixwoundedcounter"></a>
- **`FixWoundedCounter`** (default 1; A3-G1-15): A healing wounded man lost with his compartment leaves the wounded count (A3-G1-15). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-fixzonesforcemultiplier"></a>
- **`FixZonesForceMultiplier`** (default 0; A3-COL-02): Honour Zones.cfg's AmmoForceMultiplyer / FuelForceMultiplyer / CustomForceMultiplyer (1.4b never reads them and always uses Ammo 2, Fuel 1, Custom 1; stock has 4.0 / 0.5, GWX 1.5 / 0.5). Changes cargo explosion force and radius. Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).

<a id="a3-keepprepatrolpurchases"></a>
- **`KeepPrePatrolPurchases`** (default 1; A3-G1-38): Equipment bought before the first patrol is kept when the career is loaded again (A3-G1-38). Details: docs/stability/audit3/ (the finding, verification.md, fixes_*.md).
